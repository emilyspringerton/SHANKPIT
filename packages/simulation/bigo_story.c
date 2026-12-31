/* bigo_story.c -- STORY, the open city (bigo_story.h). Numbers: PARENA story_rules.prn -> story_rules.c */
#include "bigo_run.h"
#include "../world/bigo_lots.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include "shield_packs.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int story_home_block_x(void); int story_home_block_z(void); int story_home_house(void); int story_first_hour(void); int story_wake_hour(void); int story_sleep_to(int);
int story_has(int, int, int); int story_secs(int); int story_zombies(int, int); int story_citizens(int);
int story_crime(int); int story_heat_max(void); int story_nose(int, int); int story_men_eyes(int, int); int story_told_heat(int); int story_shot_excuse_u(void); int story_stars(int); int story_star_at(int); int story_cool(int); int story_cool_after_ms(void); int story_blind_after_ms(void);
int story_purse(void); int story_fare_cash(int); int story_crate_cash(void); int story_shrine_cash(void); int story_wallet_cash(int); int story_boss_cash(void); int story_bill(int); int story_owned(int);
int job_count(void); int story_good_price(int); int story_shelf(int, int); int story_shop_sells(int); int story_paint_next(int); int story_guns(void); int story_car_kind(void); int story_car_paint(void); int story_car_near(void); int traffic_parked(void); int street_car_kinds(void); int story_gun_order(int); int story_heal(void);

static int phase_of(const ServerState *s) { return (int)day_night_clock_phase(&s->story_clock); }
int bigo_story_has(const BigoRun *r, const ServerState *s, int what) { return !r->story.on || story_has(what, phase_of(s), r->story.day); }
int bigo_story_price(int good) { return story_good_price(good); }
int bigo_story_owns(const BigoRun *r, int w) { return !r->story.on ? w != WPN_MISSILE || r->launcher : w >= 0 && w < MAX_WEAPONS && (r->story.owns >> w & 1u); }
int bigo_story_sleep_to(const ServerState *s) { return story_sleep_to(day_night_clock_minute_of_day(&s->story_clock) / 60); }

void bigo_story_earn(BigoRun *r, int money, unsigned now_ms) {
    BigoStory *t = &r->story;
    if (!money) return;
    t->money += money; if (t->money < 0) t->money = 0; if (t->money > 99999999) t->money = 99999999;
    t->money_plus = t->money_ms && now_ms - t->money_ms < 1200u && (t->money_plus > 0) == (money > 0) ? t->money_plus + money : money;
    t->money_ms = now_ms ? now_ms : 1u;
}

/* ---- where you are ------------------------------------------------------------------------------------------------------------------ */
/* a place in a frame: bigo_frame_at the other way round */
static void in_frame(const BigoFrame *f, float x, float z, float *u, float *v) {
    float ox, oz, ux, uz, vx, vz;
    bigo_frame_at(f, 0, 0, &ox, &oz); bigo_frame_at(f, 1, 0, &ux, &uz); bigo_frame_at(f, 0, 1, &vx, &vz);
    *u = (x - ox) * (ux - ox) + (z - oz) * (uz - oz); *v = (x - ox) * (vx - ox) + (z - oz) * (vz - oz);
}
/* whoever was waiting on your street when you went to sleep has gone somewhere else by the time you open the door */
static void quiet_street(BigoRun *r, ServerState *s) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i];
        int k = bigo_run_target_kind(s, i);
        float dx = p->x - r->story.home_x, dz = p->z - r->story.home_z;
        if ((k != 1 && k != 4 && k != 8) || i == r->rig.slot || i == r->duck.slot || r->duck.whelp[i] || dx * dx + dz * dz > 100.0f * 100.0f) continue;
        witness_ai_despawn_body(s, i); r->alive[i] = 0; r->kind[i] = 0;
    }
    bigo_cars_foes_gone(r, s); bigo_hounds_home(r, s);      /* nor do they wait for you in a car, nor their dogs */
}
/* your car, at your kerb or in your driveway */
#define KERB_KEY 0xF00Du
static void park_yours(BigoRun *r, ServerState *s) {
    BigoStory *t = &r->story;
    if (t->home_u1 <= t->home_u0) return;
    int k = bigo_cars_put(r, s, t->kerb_key, t->own_kind, t->own_livery, t->kerb_x, t->kerb_y, t->kerb_z, t->kerb_yaw);
    if (k >= 0) t->car = k + 1;
}
/* the one you were last in, left by your door, is yours from then on */
static void take_yours(BigoRun *r, const ServerState *s, unsigned now_ms) {
    BigoStory *t = &r->story;
    if (t->car <= 0 || t->car > MAX_BUGGIES) return;
    const BuggyState *b = &s->buggies[t->car - 1]; float dx = b->x - t->home_x, dz = b->z - t->home_z, near_ = (float)story_car_near();
    if (!b->active || !r->cars.mine[t->car - 1] || b->occupant_player_id >= 0 || b->health <= 0 || b->livery == 1 || dx * dx + dz * dz > near_ * near_) return;
    if (b->street == t->own_kind && b->livery == t->own_livery) return;
    t->own_kind = b->street; t->own_livery = b->livery; bigo_run_toast(r, now_ms, "LEFT AT YOUR DOOR: THIS ONE IS YOURS NOW");
}
int bigo_story_house(const BigoCity *city, BigoHouse *h) {
    BigoHouse q[BIGO_HOUSES_MAX]; int n = bigo_block_houses(city, story_home_block_x(), story_home_block_z(), q), k = story_home_house();
    if (k >= n || !q[k].open) { for (k = 0; k < n && !q[k].open; k++) { } if (k >= n) return 0; }      /* (another city, in a test) */
    *h = q[k];
    return 1;
}
void bigo_story_home(const BigoCity *city, BigoStory *t) {
    BigoHouse h;
    if (!bigo_story_house(city, &h)) { bigo_city_spawn(city, &t->home_x, &t->home_y, &t->home_z); t->home_yaw = 0; t->home_u0 = t->home_u1 = 0; return; }
    bigo_frame_at(&h.at, h.door, h.v + 7.5f, &t->home_x, &t->home_z);      /* behind your own front door, looking out of it */
    t->home_y = h.at.oy + 0.6f; t->home_yaw = bigo_frame_out(&h.at) + 180.0f;
    {   /* the kerb by your path: out from the door to where the street begins */
        float v = h.v - 0.5f, u = h.door + 10.0f, y;
        while (v > h.v - 60.0f) { bigo_frame_at(&h.at, u, v, &t->kerb_x, &t->kerb_z); if (bigo_city_street_y(city, t->kerb_x, t->kerb_z, &y)) break; v -= 0.5f; }
        bigo_frame_at(&h.at, u, v - 4.0f, &t->kerb_x, &t->kerb_z);
        t->kerb_y = bigo_city_street_y(city, t->kerb_x, t->kerb_z, &y) ? y : t->home_y; t->kerb_yaw = bigo_frame_out(&h.at) + 90.0f; t->kerb_key = KERB_KEY;
        BigoCarSpot q[16]; int n = bigo_city_car_spots(city, story_home_block_x(), story_home_block_z(), q, 16); float best = 36.0f * 36.0f;      /* or your own driveway, if there is one */
        for (int k = 0; k < n; k++) {
            float dx = q[k].x - t->home_x, dz = q[k].z - t->home_z;
            if (dx * dx + dz * dz >= best) continue;
            best = dx * dx + dz * dz; t->kerb_x = q[k].x; t->kerb_y = q[k].y; t->kerb_z = q[k].z; t->kerb_yaw = q[k].yaw; t->kerb_key = q[k].key;
        }
    }
    t->home_u0 = h.u - h.w * 0.5f; t->home_u1 = h.u + h.w * 0.5f; t->home_v0 = h.v; t->home_v1 = h.v + h.d;
}
void bigo_story_stage(BigoRun *r, const BigoCity *city) { bigo_story_home(city, &r->story); bigo_job_stage(&r->story, city); bigo_counsel_stage(&r->story.counsel, city); }
static int inside_shop(const BigoShop *q, float x, float z) {
    float u, v; in_frame(&q->at, x, z, &u, &v);
    return fabsf(u - q->u) < q->w * 0.5f - 1.0f && v > q->v + 0.6f && v < q->v + q->d - 1.0f;
}
/* the shop whose floor this is: its sign, 0 none; and which one it is */
static int shop_here(const BigoCity *city, float x, float y, float z, int *what) {
    int bx = bigo_city_block_of(city, x), bz = bigo_city_block_of(city, z), plan = bigo_block_plan_of(city, bx, bz);
    if (plan == BIGO_PLAN_PETROL || plan == BIGO_PLAN_MARKET || plan == BIGO_PLAN_PLAZA) {
        static BigoStrip q; if (!bigo_block_strip(city, bx, bz, &q)) return 0;
        for (int k = 0; k < q.shops; k++) if (inside_shop(&q.shop[k], x, z) && fabsf(y - q.shop[k].at.oy) < 8.0f && (plan != BIGO_PLAN_PLAZA || q.shop[k].open)) { *what = q.shop[k].what; return plan == BIGO_PLAN_PLAZA ? BIGO_SIGN_ROW : q.shop[k].sign; }
    }
    if (plan == BIGO_PLAN_ROWS) {
        static BigoRowUnit u[BIGO_ROWS_MAX]; int n = bigo_block_rows(city, bx, bz, u);
        for (int k = 0; k < n; k++) if (u[k].open && inside_shop(&u[k].s, x, z) && fabsf(y - u[k].s.at.oy) < 8.0f) { *what = u[k].s.what; return BIGO_SIGN_ROW; }
    }
    return 0;
}
int bigo_shop_at(const BigoCity *city, float x, float y, float z, int *what) { return shop_here(city, x, y, z, what); }      /* (SNUGPIT sells there) */
static void stock(BigoRun *r, const ServerState *s) {
    BigoStory *t = &r->story; int n = 0;
    for (int k = 0; k < BIGO_SHELF; k++) t->shelf[k] = -1;
    if (t->sign == BIGO_SIGN_PARTY) {                  /* the next two guns you have not got, and something for a small purse */
        for (int k = 0; k < story_guns() && n < BIGO_SHELF - 1; k++) if (!bigo_story_owns(r, story_gun_order(k))) t->shelf[n++] = BIGO_GOOD_GUN + story_gun_order(k);
        if (n < BIGO_SHELF) t->shelf[n++] = BIGO_GOOD_ARMOUR;
        if (n < BIGO_SHELF) t->shelf[n++] = BIGO_GOOD_FOOD;
        return;
    }
    int sells = t->sign == BIGO_SIGN_ROW ? story_shop_sells(t->what) : 0;
    if (sells == 1) for (int k = 0; k < story_guns() && !n; k++) if (!bigo_story_owns(r, story_gun_order(k))) t->shelf[n++] = BIGO_GOOD_GUN + story_gun_order(k);
    for (int k = 0; k < BIGO_SHELF && n < BIGO_SHELF; k++) {
        int g = sells == 2 ? k == 0 ? BIGO_GOOD_PAINT : k == 1 ? BIGO_GOOD_REPAIR : BIGO_GOOD_ARMOUR : story_shelf(t->sign, k);
        if (g == BIGO_GOOD_REPAIR || g == BIGO_GOOD_PAINT) { const BuggyState *b = t->car > 0 && t->car <= MAX_BUGGIES ? &s->buggies[t->car - 1] : NULL; if (!b || !b->active || b->health <= 0 || !r->cars.mine[t->car - 1]) g = -1; }
        if (g >= 0) t->shelf[n++] = g;
    }
}

int bigo_story_use(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoStory *t = &r->story;
    if (!t->on || r->phase != BIGO_PHASE_PLAY || t->at == BIGO_AT_NOWHERE || s->players[0].in_vehicle) return 0;
    if (t->at == BIGO_AT_JOB) return bigo_job_use(r, now_ms);
    if (t->at == BIGO_AT_SHOP) { stock(r, s); t->open = 1; t->no_ms = 0; r->phase = BIGO_PHASE_SHOP; return 1; }
    if (t->stars > 0) { bigo_run_toast(r, now_ms, "NOT WHILE THEY ARE LOOKING FOR YOU"); return 1; }
    int min = day_night_clock_minute_of_day(&s->story_clock), to = story_sleep_to(min / 60) * 60, gone = (to - min + 1440) % 1440;
    t->day += min + gone >= 1440;
    day_night_clock_tick(&s->story_clock, gone); t->min_was = to;
    s->players[0].health = r->max_hp; quiet_street(r, s); park_yours(r, s);
    bigo_run_toast(r, now_ms, "GAME SAVED"); t->did |= BIGO_DID_SLEPT; bigo_counsel_slept(r, s, now_ms);
    t->at = BIGO_AT_NOWHERE; t->next_look_ms = now_ms + 1500u;
    return 1;
}
void bigo_story_leave_shop(BigoRun *r, unsigned now_ms) {
    if (r->phase != BIGO_PHASE_SHOP) return;
    r->phase = BIGO_PHASE_PLAY; r->story.open = 0; r->last_tick_ms = now_ms;
}
int bigo_story_buy(BigoRun *r, ServerState *s, int k, unsigned now_ms) {
    BigoStory *t = &r->story; PlayerState *h = &s->players[0];
    if (r->phase != BIGO_PHASE_SHOP || k < 0 || k >= BIGO_SHELF || t->shelf[k] < 0) return 0;
    int g = t->shelf[k], price = story_good_price(g);
    if (t->money < price || (g == BIGO_GOOD_FOOD && h->health >= r->max_hp) || (g == BIGO_GOOD_ARMOUR && h->shield >= 100)) { t->no_ms_good = k; t->no_ms = now_ms ? now_ms : 1u; return 0; }
    if (g == BIGO_GOOD_FOOD) { h->health += story_heal(); if (h->health > r->max_hp) h->health = r->max_hp; r->hero_hp_last = h->health; }
    else if (g == BIGO_GOOD_ARMOUR) witness_ai_fill_hero_shield(s, now_ms);
    else if (g == BIGO_GOOD_PAINT) {                   /* nobody knows it now: they stop looking */
        BuggyState *b = &s->buggies[t->car - 1]; b->livery = 2 + story_paint_next(b->livery - 2);
        t->heat = 0; t->heat_c = 0;
    }
    else if (g == BIGO_GOOD_REPAIR) { BuggyState *b = &s->buggies[t->car - 1]; b->health = bigo_cars_hull(b); }
    else if (g >= BIGO_GOOD_GUN) {
        int w = g - BIGO_GOOD_GUN;
        t->did |= BIGO_DID_GUN; t->owns |= 1u << w; h->ammo[w] = WPN_STATS[w].ammo_max; h->current_weapon = w;
        if (w == WPN_MISSILE) r->launcher = 1;
    }
    bigo_story_earn(r, -price, now_ms);
    stock(r, s);
    return 1;
}

/* ---- heat ---------------------------------------------------------------------------------------------------------------------------- */
void bigo_story_crime(BigoRun *r, const ServerState *s, int what, unsigned now_ms) {
    BigoStory *t = &r->story; const PlayerState *h = &s->players[0];
    if (!t->on || r->phase == BIGO_PHASE_DEAD) return;
    t->heat += story_crime(what); if (t->heat > story_heat_max()) t->heat = story_heat_max();
    if (story_stars(t->heat) > 0) { t->seen_ms = now_ms; t->last_x = h->x; t->last_y = h->y; t->last_z = h->z; }      /* somebody rang, and said where */
}
void bigo_story_wanted(BigoRun *r, float x, float y, float z, int stars, unsigned now_ms) {
    BigoStory *t = &r->story; int at = story_star_at(stars);
    if (t->heat < at) t->heat = at;
    t->seen_ms = now_ms; t->last_x = x; t->last_y = y; t->last_z = z;
}
void bigo_story_told(BigoRun *r, float x, float y, float z, int stars, unsigned now_ms) {
    BigoStory *t = &r->story; int at = story_told_heat(stars);
    if (t->heat >= at) return;                                             /* they are after you already */
    t->heat = at; t->last_x = x; t->last_y = y; t->last_z = z;
    t->seen_ms = now_ms - (unsigned)story_blind_after_ms() - 1u;
}
static void noses(const BigoStory *t, int phase) {
    WitnessNoses n = { (float)story_nose(phase, 0), (float)story_nose(phase, 1), (float)story_nose(phase, 2), (float)story_nose(phase, 3), story_nose(phase, 4), (float)story_nose(phase, 5), story_nose(phase, 6), story_nose(phase, 7), story_nose(phase, 8), story_nose(phase, 9) };
    (void)t; witness_ai_set_noses(&n);
}
/* one of the dead near enough that nobody asks why you fired */
static int excused(const ServerState *s) {
    const PlayerState *h = &s->players[0]; float most = (float)story_shot_excuse_u();
    for (int i = 1; i < MAX_CLIENTS; i++) { int k = bigo_run_target_kind(s, i); float dx = s->players[i].x - h->x, dz = s->players[i].z - h->z; if (k != 0 && k != 3 && k != 4 && dx * dx + dz * dz < most * most) return 1; }
    return 0;
}
static void heat_tick(BigoRun *r, ServerState *s, unsigned now_ms, float dt) {
    BigoStory *t = &r->story; const PlayerState *h = &s->players[0];
    #define NEW(NOW, WAS, WHAT) for (; t->WAS < (NOW); t->WAS++) bigo_story_crime(r, s, WHAT, now_ms)
    int fell = r->men_killed - t->men_was;
    NEW(r->citizens_killed, citizens_was, BIGO_CRIME_CITIZEN); NEW(r->men_killed, men_was, BIGO_CRIME_MAN);
    for (; fell > 0; fell--) bigo_story_earn(r, story_wallet_cash(t->stars), now_ms);          /* what he had on him */
    NEW(r->cars.wrecked_yours, wrecked_was, BIGO_CRIME_CAR); NEW(r->pumps.yours, blown_was, BIGO_CRIME_PUMP);
    #undef NEW
    /* a gun, where somebody hears it */
    int w = h->current_weapon, gun = w == WPN_MAGNUM || w == WPN_AR || w == WPN_SHOTGUN || w == WPN_SNIPER || w == WPN_MISSILE;
    if (gun && h->is_shooting > 0 && !h->in_vehicle && now_ms - t->shot_ms > 700u && !excused(s))
        for (int i = 1; i < MAX_CLIENTS; i++) {
            int k = bigo_run_target_kind(s, i); float dx = s->players[i].x - h->x, dz = s->players[i].z - h->z;
            if ((k == 3 || k == 4) && dx * dx + dz * dz < 60.0f * 60.0f) { t->shot_ms = now_ms; bigo_story_crime(r, s, BIGO_CRIME_SHOT, now_ms); break; }
        }
    /* do they see you: on foot, or from a car */
    int seen = witness_ai_men_watching(s) > 0 && !r->sea.under;
    for (int k = 0; k < MAX_BUGGIES && !seen; k++) if (r->cars.foe[k]) {
        float dx = s->buggies[k].x - h->x, dz = s->buggies[k].z - h->z, far_ = t->blind ? (float)story_men_eyes(phase_of(s), 1) : 75.0f;
        seen = dx * dx + dz * dz < far_ * far_ && witness_ai_clear_between(&s->players[r->cars.foe[k]], h);
    }
    if (r->heli.sees && bigo_heli_up(&r->heli)) seen = 1;                               /* or it is over your head */
    if (r->hounds.scent) seen = 1;                                                      /* or their dogs smell you: neither the dark nor a wall is any help */
    if (seen && t->stars > 0) { t->seen_ms = now_ms; t->last_x = h->x; t->last_y = h->y; t->last_z = h->z; }
    unsigned lost = now_ms - t->seen_ms;
    t->blind = t->stars > 0 && lost > (unsigned)story_blind_after_ms();
    if (t->stars > 0 && bigo_rides_coming(r)) t->sent_ms = now_ms;                      /* somebody is on the way: it does not cool before they have been and seen */
    if (t->heat > 0 && lost > (unsigned)story_cool_after_ms() && (!t->sent_ms || now_ms - t->sent_ms > (unsigned)story_cool_after_ms())) {
        t->heat_c += (int)((float)story_cool(t->stars) * dt * 100.0f); t->heat -= t->heat_c / 100; t->heat_c %= 100;
        if (t->heat < 0) t->heat = 0;
    }
    int now = story_stars(t->heat);
    if (now != t->stars) {
        if (!now) { bigo_run_toast(r, now_ms, "THEY HAVE LOST YOU"); t->did |= BIGO_DID_LOST; }
        else if (now > t->stars) r->next_men_ms = now_ms;          /* more of them, now */
        t->stars = now; t->star_ms = now_ms;
        if (now > t->hunted) t->hunted = now;
    }
}

/* ---- every frame ------------------------------------------------------------------------------------------------------------------------ */
static void look(BigoRun *r, const ServerState *s, const BigoCity *city, unsigned now_ms);
void bigo_story_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms, float dt) {
    BigoStory *t = &r->story; PlayerState *h = &s->players[0];
    if (!t->on) return;
    {   int min = day_night_clock_minute_of_day(&s->story_clock); t->day += min < t->min_was; t->min_was = min; }      /* you were up past midnight */
    t->secs = story_secs(t->day);
    witness_ai_set_zombie_target(story_zombies(phase_of(s), t->day)); noses(t, phase_of(s));
    heat_tick(r, s, now_ms, dt);
    /* money */
    for (; t->crates_was < r->crates; t->crates_was++) bigo_story_earn(r, story_crate_cash(), now_ms);
    for (; t->shrines_was < r->shrines; t->shrines_was++) bigo_story_earn(r, story_shrine_cash(), now_ms);
    for (; t->fares_was < r->taxi.done; t->fares_was++) { t->fares++; t->did |= BIGO_DID_FARE; bigo_story_earn(r, story_fare_cash(r->taxi.last_xp), now_ms); }
    for (; t->rig_was < r->rig.killed; t->rig_was++) bigo_story_earn(r, story_boss_cash(), now_ms);
    for (; t->duck_was < r->duck.killed; t->duck_was++) bigo_story_earn(r, story_boss_cash(), now_ms);
    /* what you find is yours */
    if (r->launcher) t->owns |= 1u << WPN_MISSILE;
    if (r->legend) t->owns |= 1u << WPN_KATANA;
    if (!bigo_story_owns(r, h->current_weapon)) h->current_weapon = WPN_KNIFE;
    int car = bigo_cars_driven(s); if (car >= 0 && !s->buggies[car].boat) t->car = car + 1;
    look(r, s, city, now_ms);
    bigo_job_tick(r, s, city, now_ms);
    bigo_traffic_tick(r, s, city, now_ms);
}
/* where you are */
static void look(BigoRun *r, const ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoStory *t = &r->story; const PlayerState *h = &s->players[0];
    if (now_ms < t->next_look_ms || !city || !city->built) return;
    t->next_look_ms = now_ms + 150u;
    t->at = BIGO_AT_NOWHERE;
    if (h->in_vehicle || h->state == STATE_DEAD) return;
    take_yours(r, s, now_ms);
    BigoHouse q; float u, v;
    if (fabsf(h->x - t->home_x) < 60.0f && fabsf(h->z - t->home_z) < 60.0f && bigo_story_house(city, &q)) {
        in_frame(&q.at, h->x, h->z, &u, &v);
        if (u > t->home_u0 && u < t->home_u1 && v > t->home_v0 && v < t->home_v1 && fabsf(h->y - q.at.oy) < 8.0f) { t->at = BIGO_AT_BED; return; }
    }
    t->what = -1; t->sign = r->isles.at && r->isles.kind == BIGO_ISLE_HAVEN ? (bigo_isle_hall(bigo_isle(city, r->isles.a, r->isles.b), h->x, h->y, h->z) ? BIGO_SIGN_PARTY : 0) : shop_here(city, h->x, h->y, h->z, &t->what);
    if (t->sign) t->at = BIGO_AT_SHOP;
}

/* ---- the beginning, and every morning after ------------------------------------------------------------------------------------------------ */
void bigo_story_wake(BigoRun *r, ServerState *s, int died, unsigned now_ms) {
    BigoStory *t = &r->story; PlayerState *h = &s->players[0];
    int min = day_night_clock_minute_of_day(&s->story_clock), gone = (story_wake_hour() * 60 - min + 1440) % 1440;
    if (died) {
        bigo_job_woke(r, now_ms);
        if (r->duck.state != BIGO_DUCK_NONE && r->duck.state != BIGO_DUCK_GONE) bigo_duck_again(r, s, now_ms + 90000u);      /* he does not wait in your garden */
        t->deaths++; t->day += min >= story_wake_hour() * 60;
        day_night_clock_tick(&s->story_clock, gone);
        bigo_story_earn(r, -story_bill(t->money), now_ms);
        t->heat = t->heat_c = t->stars = t->blind = 0;
    }
    h->state = STATE_ALIVE; h->health = r->max_hp = BIGO_HERO_MAX_HEALTH; h->shield = 0;
    h->in_vehicle = 0; h->vehicle_type = VEH_NONE; h->vx = h->vy = h->vz = 0;
    h->x = t->home_x; h->y = t->home_y; h->z = t->home_z; h->yaw = t->home_yaw;
    r->hero_hp_last = -1; r->phase = BIGO_PHASE_PLAY; r->last_tick_ms = 0; r->men_due = 0; r->men_squads = 0;
    r->frost_until_ms = r->rot_until_ms = 0; r->borrowed_until_ms = 0;
    quiet_street(r, s); bigo_raptors_clear(r, s); r->raptors.next_ms = 0; bigo_sharks_clear(r, s); r->sharks.next_ms = 0; bigo_heli_clear(r, s); park_yours(r, s);
    t->next_look_ms = 0; t->open = 0; t->min_was = day_night_clock_minute_of_day(&s->story_clock);
}

void bigo_story_start(BigoRun *r, ServerState *s, const BigoCity *city, const char *saved, unsigned now_ms) {
    BigoStory *t = &r->story;
    memset(t, 0, sizeof *t);
    t->on = 1; t->day = 1; t->money = story_purse(); t->own_kind = story_car_kind(); t->own_livery = 2 + story_car_paint(); r->cars.most = traffic_parked();
    for (int w = 0; w < MAX_WEAPONS; w++) if (story_owned(w)) t->owns |= 1u << w;
    r->part[BIGO_PART_LASER] = 0; r->choice_count = 0; r->ult = -1;
    int minutes = story_first_hour() * 60, jobs = -1;
    for (const char *p = saved; p && *p; ) {           /* lines of "word number"; what it does not know it passes over */
        char key[16]; int n = 0; unsigned v = 0;
        if (sscanf(p, "%15s %u%n", key, &v, &n) == 2) {
            int i = (int)(v & 0x7fffffffu);
            if (!strcmp(key, "money")) t->money = i > 99999999 ? 99999999 : i;
            else if (!strcmp(key, "owns")) t->owns |= v & ((1u << MAX_WEAPONS) - 1u);
            else if (!strcmp(key, "day")) t->day = i < 1 ? 1 : i > 99999 ? 99999 : i;
            else if (!strcmp(key, "minute")) minutes = i % 1440;
            else if (!strcmp(key, "fares")) t->fares = i;
            else if (!strcmp(key, "deaths")) t->deaths = i;
            else if (!strcmp(key, "hunted")) t->hunted = i > 5 ? 5 : i;
            else if (!strcmp(key, "did")) t->did = i & 255;
            else if (!strcmp(key, "gold")) t->gold = (unsigned)i & 63u;
            else if (!strcmp(key, "goldday")) t->gold_day = i;
            else if (!strcmp(key, "known")) r->clothes.known = (unsigned)i & 31u;      /* what The Men have seen him in, today */
            else if (!strcmp(key, "dug")) { if (r->isles.dug_n < BIGO_DUG_MAX) r->isles.dug[r->isles.dug_n++] = v; }
            else if (!strcmp(key, "job")) t->job.next = i < job_count() ? i : job_count();
            else if (!strcmp(key, "jobs")) jobs = i & ((1 << job_count()) - 1);
            else if (!strcmp(key, "jobday")) t->job.day = i > 99999 ? 0 : i;
            else if (!strcmp(key, "gunn")) t->counsel.stage = i >= BIGO_GUNN_WANTS && i < BIGO_GUNN_STAGES ? i : BIGO_GUNN_WAITS;
            else if (!strcmp(key, "lab")) { t->lab = i >> 3 & 1; r->lab.passes = (unsigned)i & 7u; }      /* the passes, and whether you have been asked */
            else if (!strcmp(key, "car")) t->own_kind = i < street_car_kinds() ? i : 0;
            else if (!strcmp(key, "paint")) t->own_livery = i == 1 || i > 40 ? 2 : i;
            else if (!strcmp(key, "raptors")) { r->raptors.loose = i > 0; r->raptors.packs = i > 0 ? (i > 1000 ? 999 : i - 1) : 0; }      /* THE DUCK is down, and what hatched is out there */
            else if (!strcmp(key, "legend")) r->legend = i < BIGO_BLADES ? i : 0;
        }
        p = strchr(p, '\n'); if (p) p++;
    }
    /* a save from before there was an order to them: they came by number. Whoever has begun with GUNN goes on with him */
    if (jobs >= 0) t->job.done = (unsigned)jobs; else { t->job.done = (1u << t->job.next) - 1u; if (t->job.next != BIGO_COUNSEL_JOB || t->counsel.stage < BIGO_GUNN_WANTS) bigo_job_pick(&t->job); }
    if (t->owns >> WPN_MISSILE & 1u) r->launcher = 1;
    r->clothes.day = t->day; r->clothes.deaths = t->deaths;
    int at = day_night_clock_minute_of_day(&s->story_clock);
    day_night_clock_tick(&s->story_clock, (minutes - at + 1440) % 1440);
    t->secs = story_secs(t->day); witness_ai_set_zombie_target(story_zombies(phase_of(s), t->day)); noses(t, phase_of(s));
    bigo_story_home(city, t);
    bigo_story_wake(r, s, 0, now_ms);
}

int bigo_story_save(const BigoRun *r, const ServerState *s, char *out, int n) {
    const BigoStory *t = &r->story;
    int w = snprintf(out, (size_t)n, "story 1\nmoney %d\nowns %u\nday %d\nminute %d\nfares %d\ndeaths %d\nhunted %d\nlegend %d\ndid %d\ngold %u\ngoldday %d\ncar %d\npaint %d\njob %d\njobs %u\njobday %d\n", t->money, t->owns, t->day,
                     day_night_clock_minute_of_day(&s->story_clock), t->fares, t->deaths, t->hunted, r->legend, t->did, t->gold, t->gold_day, t->own_kind, t->own_livery, t->job.next, t->job.done, t->job.day);
    for (int k = 0; k < r->isles.dug_n && k < BIGO_DUG_MAX && w > 0 && w < n; k++) w += snprintf(out + w, (size_t)(n - w), "dug %u\n", r->isles.dug[k]);
    if (t->job.next == BIGO_COUNSEL_JOB && t->counsel.stage >= BIGO_GUNN_WANTS && w > 0 && w < n) w += snprintf(out + w, (size_t)(n - w), "gunn %d\n", t->counsel.stage);
    if ((r->lab.passes || t->lab) && w > 0 && w < n) w += snprintf(out + w, (size_t)(n - w), "lab %u\n", (r->lab.passes & 7u) | (t->lab ? 8u : 0u));
    if (r->clothes.known && w > 0 && w < n) w += snprintf(out + w, (size_t)(n - w), "known %u\n", r->clothes.known);
    if (r->raptors.loose && w > 0 && w < n) w += snprintf(out + w, (size_t)(n - w), "raptors %d\n", r->raptors.packs + 1);
    return w > 0 && w < n ? w : 0;
}
