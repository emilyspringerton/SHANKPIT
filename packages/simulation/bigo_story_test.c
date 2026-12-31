/* bigo_story_test.c -- `make test-bigo-story`: STORY, the open city, in the real city with the real street population.
 *   - home: the house is there, you can walk out of it into the street, your bed takes you to the evening and back;
 *   - no draft, no cards, no pack; the dead few by day and more by night;
 *   - heat: what makes it, how many stars, The Men come, lose you, and go home;
 *   - money: crates, fares, wallets, shops, guns; what you cannot pay for you do not get;
 *   - death: your own bed at eight, a tenth poorer;
 *   - saved and loaded: the same again; a spoiled file is a new story. */
#include "../world/bigo_lots.h"
#include "../world/bigo_ground.h"
#include "../common/physics.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include "zombie_values.h"
#include "shield_regen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

PlayerState *get_best_bot(void) { return NULL; }
void evolve_bot(PlayerState *a, PlayerState *b) { (void)a; (void)b; }
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

int story_city(void); int story_purse(void); int story_bill(int); int story_good_price(int); int story_crate_cash(void); int story_wallet_cash(int); int story_zombies(int, int); int story_star_at(int); int story_stars(int); int story_crime(int); int story_men_idle(int); int job_count(void); int job_num(int, int);

static CustomLevelData L;
static BigoCity C;
static ServerState S;
static BigoRun R;
#define T R.story
static PlayerState *const H = &S.players[0];
static unsigned t = 1000;
static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_street_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { return bigo_city_route(&C, fx, fy, fz, tx, 1e9f, tz, wx, wz); }

static void load(void) {
    static float f[12][LEVEL_BOXES_MAX];
    static int mi[LEVEL_BOXES_MAX];
    static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < L.count; i++) {
        const LevelBox *b = &L.boxes[i];
        const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z };
        for (int k = 0; k < 12; k++) f[k][i] = v[k];
        mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp;
    }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares);
    phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void hurt(ServerState *s, int slot, int amount, unsigned now) { (void)now; PlayerState *p = &s->players[slot]; p->health -= amount; if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; } }
static void fresh(const char *saved) {
    bigo_city_init_kind(&C, (unsigned)story_city(), BIGO_KIND_CLASSIC); bigo_city_build_at(&C, &L, -100.0f, -100.0f); load();
    memset(&S, 0, sizeof S);
    S.game_mode = MODE_ZOMBIES; S.scene_id = SCENE_CUSTOM_LEVEL;
    H->active = 1; H->state = STATE_ALIVE; H->health = 100; H->scene_id = SCENE_CUSTOM_LEVEL;
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    witness_ai_set_map_hook(map_cb);
    witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb);
    bigo_run_start(&R, (unsigned)story_city(), t, 0, hurt);
    bigo_story_start(&R, &S, &C, saved, t);
}
static void tick(void) {
    t += 16;
    if (bigo_city_needs_refresh(&C, H->x, H->z)) { bigo_city_build_at(&C, &L, H->x, H->z); load(); }
    witness_ai_zombies_tick(&S, t);
    bigo_run_tick(&R, &S, &C, t);
}
/* is this spot, as wide as a body, inside something? */
static int walled(float x, float y, float z) {
    for (int i = 0; i < L.count; i++) {
        const LevelBox *b = &L.boxes[i];
        if (b->rot_x || b->rot_y || b->rot_z || b->ramp) continue;
        if (fabsf(x - b->x) < b->w * 0.5f + 1.0f && fabsf(z - b->z) < b->d * 0.5f + 1.0f && y + 1.5f < b->y + b->h * 0.5f && y + 6.0f > b->y - b->h * 0.5f) return 1;
    }
    return 0;
}
/* n ticks, and nobody dies of them */
static void live(int n) { while (n-- > 0) { H->health = 100; H->state = STATE_ALIVE; tick(); } }
static int count(int kind) { int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += bigo_run_target_kind(&S, i) == kind; return n; }
static int somebody(int kind) { for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == kind) return i; return 0; }
static void hour(int h) { int m = day_night_clock_minute_of_day(&S.story_clock); day_night_clock_tick(&S.story_clock, (h * 60 - m + 1440) % 1440); }
/* the shop with this sign nearest to home: the middle of its floor */
static int want_what = -1;      /* one of those in a row */
static int find_shop(int sign, float *x, float *y, float *z) {
    float bd = 1e18f; int got = 0;
    for (int bx = -12; bx <= 12; bx++) for (int bz = -12; bz <= 12; bz++) {
        static BigoStrip q; static BigoRowUnit u[BIGO_ROWS_MAX]; const BigoShop *s[16]; int n = 0;
        if (bigo_block_strip(&C, bx, bz, &q)) for (int k = 0; k < q.shops; k++) s[n++] = &q.shop[k];
        int m = bigo_block_rows(&C, bx, bz, u); for (int k = 0; k < m; k++) if (u[k].open && n < 16) s[n++] = &u[k].s;
        for (int k = 0; k < n; k++) if (s[k]->sign == sign && (want_what < 0 || s[k]->what == want_what)) { float a, b; bigo_frame_at(&s[k]->at, s[k]->u, s[k]->v + 6.0f, &a, &b); float d = (a - T.home_x) * (a - T.home_x) + (b - T.home_z) * (b - T.home_z); if (d < bd) { bd = d; *x = a; *z = b; *y = s[k]->at.oy + 0.3f; got = 1; } }
    }
    return got;
}
static void stand(float x, float y, float z) { H->x = x; H->y = y; H->z = z; T.next_look_ms = 0; tick(); T.next_look_ms = 0; tick(); }

int main(void) {
    printf("== home ==\n");
    fresh(NULL);
    CHECK(R.phase == BIGO_PHASE_PLAY && T.on && T.money == story_purse() && T.day == 1, "a story begins: phase %d, $%d", R.phase, T.money);
    CHECK(day_night_clock_minute_of_day(&S.story_clock) == 480, "at eight: %d", day_night_clock_minute_of_day(&S.story_clock));
    CHECK(T.home_u1 - T.home_u0 > 20.0f && fabsf(H->x - T.home_x) + fabsf(H->z - T.home_z) < 0.1f, "in a house of yours, %.0f wide", T.home_u1 - T.home_u0);
    {   /* the floor holds you, and you can walk out of the door, to the street and round the block */
        PlayerState q = *H; float rad = T.home_yaw * 0.0174533f, y;
        for (int k = 0; k < 90; k++) { q.vy -= 0.05f; q.y += q.vy; resolve_collision(&q); }
        CHECK(fabsf(q.y - (T.home_y - 0.5f)) < 0.8f, "you stand on your floor: %.2f, it is at %.2f", q.y, T.home_y - 0.5f);
        int out = 0;
        for (int k = 0; k < 400 && !out; k++) { q.vx = -sinf(rad) * 0.45f; q.vz = -cosf(rad) * 0.45f; q.vy -= 0.05f; q.x += q.vx; q.y += q.vy; q.z += q.vz; resolve_collision(&q); out = bigo_city_street_y(&C, q.x, q.z, &y); }
        CHECK(out, "straight ahead is the street: got to %.0f %.0f %.0f", q.x, q.y, q.z);
    }
    tick();
    CHECK(T.at == BIGO_AT_BED, "there is a bed (%d)", T.at);
    CHECK(bigo_story_use(&R, &S, t) && day_night_clock_minute_of_day(&S.story_clock) == 1200 && T.day == 1, "it takes you to the evening");
    T.next_look_ms = 0; tick();
    CHECK(bigo_story_use(&R, &S, t) && day_night_clock_minute_of_day(&S.story_clock) == 480 && T.day == 2, "and to the morning of day %d", T.day);
    hour(23); tick(); { int d_ = T.day; day_night_clock_tick(&S.story_clock, 120); tick(); CHECK(T.day == d_ + 1, "up past midnight it is another day (%d)", T.day); stand(T.home_x, T.home_y, T.home_z); live(2);
      CHECK(T.at == BIGO_AT_BED && bigo_story_use(&R, &S, t) && T.day == d_ + 1 && day_night_clock_minute_of_day(&S.story_clock) == 480, "and only one: day %d, minute %d", T.day, day_night_clock_minute_of_day(&S.story_clock)); T.day = 2; }

    printf("== who is in the street ==\n");
    stand(0.0f, bigo_city_ground_y(&C, 0, 0) + 0.2f, 0.0f);
    CHECK(T.at == BIGO_AT_NOWHERE, "E is for nothing in the street");
    for (int k = 0; k < 60 * 25; k++) { H->health = 100; H->state = STATE_ALIVE; tick(); }
    int day_z = count(1), day_c = count(3);
    CHECK(R.phase == BIGO_PHASE_PLAY && !R.level && !R.xp && !R.flow, "nothing counts and nobody asks: level %d xp %d", R.level, R.xp);
    CHECK(R.shots[0] + R.shots[1] + R.shots[2] == 0, "no pack fires for you");
    CHECK(day_z <= story_zombies(1, 2) + 1 && day_c >= 5, "by day %d of the dead, %d of the living", day_z, day_c);
    CHECK(T.stars == 0 && R.men_level == 0 && count(4) == 0, "nobody is after you: %d stars, %d of The Men in the street", T.stars, count(4));
    hour(23);
    for (int k = 0; k < 60 * 30; k++) { H->health = 100; H->state = STATE_ALIVE; tick(); }
    CHECK(count(1) > day_z + 5, "by night %d of the dead", count(1));
    CHECK(R.phase == BIGO_PHASE_PLAY, "still nobody asks");
    printf("   by day %d dead, %d living; by night %d dead, %d living\n", day_z, day_c, count(1), count(3));

    printf("== heat ==\n");
    hour(10); R.men_shots = 0;
    int z = somebody(1); if (z) { hurt(&S, z, 9999, t); tick(); }
    CHECK(T.heat == 0, "the dead are nobody's business: heat %d", T.heat);
    for (int k = 0; k < 60 * 20 && !somebody(3); k++) { H->health = 100; tick(); }
    int c = somebody(3); CHECK(c > 0, "a citizen");
    hurt(&S, c, 9999, t); tick(); tick();
    CHECK(T.heat == story_crime(BIGO_CRIME_CITIZEN) && T.stars == 1 && R.men_level == 1, "a citizen killed: heat %d, %d stars", T.heat, T.stars);
    int came = 0, seen = 0;
    for (int k = 0; k < 60 * 30; k++) { H->health = 100; H->state = STATE_ALIVE; tick(); if (count(4)) came = 1; seen += witness_ai_men_watching(&S) > 0; T.heat = 130; }
    (void)seen; CHECK(came, "The Men come (%d squads)", R.men_squads);
    bigo_story_earn(&R, 1000, t); int before = T.money, had = T.heat, m = somebody(4), stars = T.stars;
    CHECK(m > 0, "one of The Men"); hurt(&S, m, 9999, t); tick(); tick();
    CHECK(T.heat > had && T.money == before + story_wallet_cash(stars), "his wallet: $%d, heat %d to %d", T.money - before, had, T.heat);
    /* somewhere else: they lose you, it cools, they go home */
    for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 4) { S.players[i].x += 900.0f; }
    int secs = 0, blind = 0, heat0 = T.heat;
    for (; secs < 240 && T.stars; secs++) for (int k = 0; k < 60; k++) {
        H->health = 100; H->state = STATE_ALIVE; tick(); blind |= T.blind;
        for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 4) { float dx = S.players[i].x - H->x, dz = S.players[i].z - H->z; if (dx * dx + dz * dz < 100.0f * 100.0f) { S.players[i].x += dx > 0 ? 60.0f : -60.0f; S.players[i].z += dz > 0 ? 60.0f : -60.0f; } }   /* (you are good at this) */
    }
    CHECK(T.stars == 0 && blind && secs > 5, "out of their sight for %d s and it is over (heat was %d)", secs, heat0);
    T.heat = 0; for (int k = 0; k < 5; k++) tick();
    CHECK(R.men_level == 0 && R.men_due == 0, "and nobody else is sent");
    for (int k = 1; k <= 5; k++) CHECK(story_stars(story_star_at(k)) == k && story_stars(story_star_at(k) - 1) == k - 1, "%d stars from %d on", k, story_star_at(k));

    printf("== his clothes ==\n");
    {   int was_day = T.day; char b[1024]; R.clothes.known = 0; R.men_due = 0;
        #define WANTED(STARS, AGO) do { bigo_story_wanted(&R, H->x, H->y, H->z, (STARS), t); T.stars = (STARS); T.seen_ms = t - (unsigned)(AGO); R.hounds.scent = 0; } while (0)
        bigo_clothes_tick(&R, 0, t); CHECK(R.clothes.on && !R.clothes.wears && !bigo_clothes_hunted(&R, t), "his own coat, and nobody is after him");
        bigo_clothes_tick(&R, 1, t); CHECK(R.clothes.wears == 1 && !R.clothes.known && !R.clothes.changed, "a suit: nobody minds");
        WANTED(3, 0); bigo_clothes_tick(&R, 1, t); CHECK(bigo_clothes_known(&R, 1) && bigo_clothes_would(&R, 2, t) == BIGO_CLOTHES_SEEN, "they see him in it");
        bigo_clothes_tick(&R, 2, t); CHECK(T.stars == 3 && bigo_clothes_known(&R, 2) && !strcmp(R.toast, "THEY SAW YOU CHANGE"), "a smock before their eyes: %d stars, \"%s\"", T.stars, R.toast);
        WANTED(3, 1500); CHECK(bigo_clothes_would(&R, 3, t) == BIGO_CLOTHES_SEEN, "a second and a half is not out of sight");
        WANTED(3, 2600); CHECK(bigo_clothes_would(&R, 1, t) == BIGO_CLOTHES_KNOWN && bigo_clothes_would(&R, 3, t) == BIGO_CLOTHES_LOSE, "the suit they know, the overalls they do not");
        bigo_clothes_tick(&R, 1, t); CHECK(T.stars == 3 && !strcmp(R.toast, "THEY KNOW THESE CLOTHES TOO"), "back into the suit: %d stars, \"%s\"", T.stars, R.toast);
        R.men_due = 4; bigo_clothes_tick(&R, 3, t); CHECK(!T.stars && !T.heat && !R.men_due && R.clothes.lost == 1 && !strcmp(R.toast, "THEY ARE LOOKING FOR SOMEBODY ELSE"), "into overalls round the corner: %d stars, \"%s\"", T.stars, R.toast);
        CHECK(R.clothes.wears == 3 && !bigo_clothes_known(&R, 3), "and those they do not know"); for (int k = 0; k < 30; k++) { bigo_clothes_tick(&R, 3, t); tick(); } CHECK(!T.stars && !R.men_level, "it stays that way (%d)", T.stars);
        CHECK(bigo_story_save(&R, &S, b, sizeof b) > 0 && strstr(b, "\nknown 6\n"), "it is in the save");
        WANTED(2, 0); bigo_clothes_tick(&R, 3, t); T.seen_ms = t - 2600u; bigo_clothes_tick(&R, 4, t); CHECK(!T.stars && R.clothes.known == 14u, "and field gear after that (%u)", R.clothes.known);
        WANTED(2, 0); bigo_clothes_tick(&R, 4, t); T.seen_ms = t - 9000u; bigo_clothes_tick(&R, 0, t); CHECK(!T.stars, "and his own coat"); WANTED(2, 0); bigo_clothes_tick(&R, 0, t); T.seen_ms = t - 9000u;
        for (int k = 1; k < 5; k++) CHECK(bigo_clothes_would(&R, k, t) == BIGO_CLOTHES_KNOWN, "then there is nothing left he can put on (%d)", k);
        T.day++; bigo_clothes_tick(&R, 0, t); CHECK(!bigo_clothes_known(&R, 4) && bigo_clothes_would(&R, 4, t) == BIGO_CLOTHES_LOSE, "tomorrow there is");
        T.day = was_day; T.heat = T.heat_c = T.stars = 0; R.clothes.known = 0; R.clothes.wears = 0; T.seen_ms = 0; for (int k = 0; k < 5; k++) tick(); }

    printf("== their cars ==\n");
    {   int cars = 0; float px = 0, pz = 0, yy = 0;
        for (int go = 0; go < 2; go++) {
            stand(0.0f, bigo_city_ground_y(&C, 0, 0) + 0.2f, 0.0f); T.blind = 0;
            for (int k = 0; k < 60 * 40 && !bigo_cars_foes(&R); k++) { T.heat = 1300; T.seen_ms = t; live(1); }
            cars = bigo_cars_foes(&R); CHECK(cars > 0, "they drive after you (%d)", cars);
            int f = 0; for (int k = 0; k < MAX_BUGGIES; k++) if (R.cars.foe[k]) f = k;
            int man = R.cars.foe[f]; px = S.buggies[f].x; pz = S.buggies[f].z; yy = S.buggies[f].yaw; (void)yy;
            T.heat = T.heat_c = 0;
            if (go) { H->health = 0; H->state = STATE_DEAD; tick(); bigo_story_wake(&R, &S, 1, t);
                CHECK(!bigo_cars_foes(&R) && !S.buggies[f].active && !(S.players[man].active && S.players[man].in_vehicle), "you wake up, and nobody drives to your bed");
            } else {
                H->yaw = atan2f(-(px - H->x), -(pz - H->z)) * 57.29578f;      /* you look at him: he does not vanish while you do, he drives off */
                live(2); CHECK(T.stars == 0, "they have lost you");
                S.players[man].in_drive_fwd = 0; live(2); CHECK(S.buggies[f].active && R.cars.foe[f] == man && S.players[man].in_drive_fwd != 0.0f, "he drives (%.1f)", S.players[man].in_drive_fwd);
                float hx = S.buggies[f].x - H->x, hz = S.buggies[f].z - H->z, l = sqrtf(hx * hx + hz * hz); S.buggies[f].x = H->x + hx / l * 240.0f; S.buggies[f].z = H->z + hz / l * 240.0f; live(2);
                CHECK(!R.cars.foe[f] && !S.buggies[f].active, "and is gone when he is far off");
                live(60 * 10); CHECK(!bigo_cars_foes(&R), "and no other comes");
            }
        }
        T.deaths = 0; T.day = 2; hour(10); tick();
    }

    printf("== money ==\n");
    T.money = 0; R.crates++; tick(); CHECK(T.money == story_crate_cash(), "a crate: $%d", T.money);
    R.taxi.done++; R.taxi.last_xp = 26; before = T.money; tick(); CHECK(T.money == before + 104 && T.fares == 1, "a fare: $%d", T.money - before);
    float x, y, z2;
    CHECK(find_shop(BIGO_SIGN_PARTY, &x, &y, &z2), "a party store near home");
    stand(x, y, z2);
    CHECK(T.at == BIGO_AT_SHOP && T.sign == BIGO_SIGN_PARTY, "you are in it (%d, %d)", T.at, T.sign);
    T.money = story_good_price(13);
    CHECK(bigo_story_use(&R, &S, t) && R.phase == BIGO_PHASE_SHOP && bigo_run_paused(&R), "its counter");
    CHECK(T.shelf[0] == BIGO_GOOD_GUN + WPN_SHOTGUN && T.shelf[1] == BIGO_GOOD_GUN + WPN_AR && T.shelf[2] == BIGO_GOOD_ARMOUR, "two guns and a vest: %d %d %d", T.shelf[0], T.shelf[1], T.shelf[2]);
    CHECK(!bigo_story_buy(&R, &S, 1, t) && !bigo_story_owns(&R, WPN_AR) && T.money == story_good_price(13), "not for that money");
    CHECK(bigo_story_buy(&R, &S, 0, t) && bigo_story_owns(&R, WPN_SHOTGUN) && T.money == 0 && H->current_weapon == WPN_SHOTGUN, "a shotgun, and you are broke");
    CHECK(T.shelf[0] == BIGO_GOOD_GUN + WPN_AR && T.shelf[1] == BIGO_GOOD_GUN + WPN_SNIPER, "the next one takes its place (%d %d)", T.shelf[0], T.shelf[1]);
    T.money = 99999; while (T.shelf[0] >= BIGO_GOOD_GUN) if (!bigo_story_buy(&R, &S, 0, t)) break;
    CHECK(R.launcher && T.shelf[0] == BIGO_GOOD_ARMOUR, "all of them: then armour (%d)", T.shelf[0]);
    bigo_story_leave_shop(&R, t); CHECK(R.phase == BIGO_PHASE_PLAY, "and out");
    CHECK(find_shop(BIGO_SIGN_FOOD, &x, &y, &z2), "a supermarket"); stand(x, y, z2); H->health = 20;
    before = T.money; CHECK(bigo_story_use(&R, &S, t) && T.shelf[0] == BIGO_GOOD_FOOD && bigo_story_buy(&R, &S, 0, t) && H->health == 100 && T.money == before - story_good_price(0), "something to eat");
    CHECK(!bigo_story_buy(&R, &S, 0, t) && T.money == before - story_good_price(0), "you are not hungry");
    bigo_story_leave_shop(&R, t); tick();

    printf("== the shops in a row ==\n");
    T.owns &= ~(1u << WPN_AR);
    want_what = 4; CHECK(find_shop(BIGO_SIGN_ROW, &x, &y, &z2), "a pawn shop"); stand(x, y, z2);
    CHECK(T.sign == BIGO_SIGN_ROW && T.what == 4 && bigo_story_use(&R, &S, t) && T.shelf[0] == BIGO_GOOD_GUN + WPN_AR && T.shelf[1] == BIGO_GOOD_FOOD && T.shelf[2] == BIGO_GOOD_ARMOUR, "sells the gun you have not got: %d %d %d", T.shelf[0], T.shelf[1], T.shelf[2]);
    CHECK(bigo_story_buy(&R, &S, 0, t) && bigo_story_owns(&R, WPN_AR) && T.shelf[0] == BIGO_GOOD_FOOD, "one of each"); bigo_story_leave_shop(&R, t);
    want_what = 19; CHECK(find_shop(BIGO_SIGN_ROW, &x, &y, &z2), "a hardware store"); stand(x, y, z2);
    { int k = bigo_cars_put(&R, &S, 0x51DEu, 1, 17, x + 40.0f, y, z2, 0.0f), was = 17, had = T.car, own = T.own_livery, money = T.money; CHECK(k >= 0 && S.buggies[k].active, "you came by car"); T.car = k + 1; R.cars.mine[k] = 1;
      T.heat = 700; tick(); CHECK(T.stars == 3 && bigo_story_use(&R, &S, t) && T.shelf[0] == BIGO_GOOD_PAINT && T.shelf[1] == BIGO_GOOD_REPAIR, "%d stars, and paint: %d %d", T.stars, T.shelf[0], T.shelf[1]);
      CHECK(bigo_story_buy(&R, &S, 0, t) && S.buggies[k].livery != was && S.buggies[k].livery >= 10 && T.money == money - story_good_price(BIGO_GOOD_PAINT), "another colour: %d, it was %d", S.buggies[k].livery, was);
      bigo_story_leave_shop(&R, t); tick(); CHECK(T.stars == 0, "and they have lost you (%d)", T.stars); S.buggies[k].active = 0; R.cars.mine[k] = 0; T.car = had; T.own_livery = own; }
    want_what = 0; CHECK(find_shop(BIGO_SIGN_ROW, &x, &y, &z2), "a laundry"); stand(x, y, z2); CHECK(bigo_story_use(&R, &S, t) && T.shelf[0] == BIGO_GOOD_FOOD && T.shelf[1] == BIGO_GOOD_ARMOUR && T.shelf[2] < 0, "a till and snacks"); bigo_story_leave_shop(&R, t); want_what = -1; tick();

    printf("== death, and a new morning ==\n");
    hour(23); T.money = 1000; T.heat = 900; int day = T.day; tick(); CHECK(T.stars == 4, "%d stars", T.stars);
    H->health = 0; H->state = STATE_DEAD; tick();
    CHECK(R.phase == BIGO_PHASE_DEAD, "you are dead");
    bigo_city_build_at(&C, &L, T.home_x, T.home_z); load(); int zz = witness_ai_spawn_zombie(&S, T.home_x + 20, T.home_y, T.home_z, t); CHECK(zz > 0 && bigo_run_target_kind(&S, zz) == 1, "somebody at the door"); before = R.kills;
    bigo_story_wake(&R, &S, 1, t); CHECK(!S.players[zz].active, "gone by the morning"); tick(); CHECK(R.kills == before, "and not of your doing");
    CHECK(R.phase == BIGO_PHASE_PLAY && H->health == 100 && T.at == BIGO_AT_BED && T.money == 1000 - story_bill(1000) && T.stars == 0 && T.heat == 0 && T.day == day + 1 && day_night_clock_minute_of_day(&S.story_clock) == 480,
          "at home at eight on day %d: phase %d hp %d $%d stars %d minute %d", T.day, R.phase, H->health, T.money, T.stars, day_night_clock_minute_of_day(&S.story_clock));

    printf("== your car ==\n");
    { int k = T.car - 1, d = bigo_cars_driven(&S); float dx = T.kerb_x - T.home_x, dz = T.kerb_z - T.home_z;
      CHECK(k >= 0 && S.buggies[k].active && S.buggies[k].street == 1 && S.buggies[k].livery == 17 && d < 0, "at the kerb in the morning");
      CHECK(dx * dx + dz * dz < 45.0f * 45.0f && fabsf(bigo_city_ground_y(&C, T.kerb_x, T.kerb_z) - T.kerb_y) < 3.0f, "before the house, %.0f from the bed", sqrtf(dx * dx + dz * dz));
      for (int q = 0; q < 60; q++) tick();
      CHECK(S.buggies[k].active && fabsf(S.buggies[k].x - T.kerb_x) < 1.5f && fabsf(S.buggies[k].z - T.kerb_z) < 1.5f, "and it stays there");
      int o = bigo_cars_put(&R, &S, 77u, 5, 18, T.kerb_x + dz * 0.6f, T.kerb_y, T.kerb_z - dx * 0.6f, 0); T.car = o + 1; T.next_look_ms = 0; tick();
      CHECK(o >= 0 && T.own_kind == 5 && T.own_livery == 18, "what you left at your door is yours: %d %d, car %d of %d, %.0f %.0f from %.0f %.0f", T.own_kind, T.own_livery, T.car, o, S.buggies[o].x, S.buggies[o].z, T.home_x, T.home_z); }

    printf("== saved ==\n");
    char f[512], g[512]; T.money = 4321; hour(17); R.legend = 1;
    CHECK(bigo_story_save(&R, &S, f, sizeof f) > 0 && bigo_story_save(&R, &S, g, 10) == 0, "written");
    unsigned owns = T.owns; day = T.day; int fares = T.fares;
    fresh(f);
    CHECK(T.money == 4321 && T.owns == owns && T.day == day && T.fares == fares && T.own_kind == 5 && T.own_livery == 18 && S.buggies[T.car - 1].street == 5 && R.launcher && R.legend == 1 && day_night_clock_minute_of_day(&S.story_clock) == 1020, "and read: $%d day %d minute %d", T.money, T.day, day_night_clock_minute_of_day(&S.story_clock));
    const char *bad[] = { "", "\n\n\n", "money", "money -5\nday -3\nowns 4294967295\nlegend 77\nminute 99999", "gar\xff\xfe bage 12\nmoney 7\n", "money 99999999999999999999\n" };
    for (int k = 0; k < 6; k++) { fresh(bad[k]); tick(); CHECK(R.phase == BIGO_PHASE_PLAY && T.money >= 0 && T.day >= 1 && T.owns < (1u << MAX_WEAPONS) && R.legend < BIGO_BLADES, "a spoiled file %d: $%d day %d", k, T.money, T.day); }

    printf("== the black case ==\n");
    #define J R.story.job
    fresh(NULL); live(3); float x1 = J.who_x, z1 = J.who_z;
    CHECK(J.placed && J.next == 0 && J.who && J.state == 0 && !J.on && job_count() >= 1, "somebody waits: %d %d %d", J.placed, J.who, J.state);
    CHECK(!walled(J.who_x, J.who_y, J.who_z) && fabsf(J.who_x - T.home_x) + fabsf(J.who_z - T.home_z) < 110.0f, "on the pavement by your house: %.0f %.0f", J.who_x, J.who_z);
    { BigoFrame f; float u, v; CHECK(bigo_job_door(&C, &f, &u, &v) && fabsf(J.door_x - T.home_x) + fabsf(J.door_z - T.home_z) > 300.0f, "a door, and not next door"); }
    stand(x1 + 6.0f, J.who_y, z1); T.next_look_ms = 0; tick();
    CHECK(J.on && J.say_n == job_num(0, 1) && J.say == 0 && J.state == 1 && J.who, "she speaks, and you have it");
    live(60 * 14); CHECK(J.say_n == 0 && J.on && !J.sprung, "and is done");
    stand(x1 + 40.0f, J.who_y, z1); H->yaw = 270.0f; tick(); CHECK(!J.who, "you looked away");
    CHECK(!bigo_story_use(&R, &S, t) || T.at == BIGO_AT_BED, "no door here");
    float k7 = 0.62f; bigo_city_build_at(&C, &L, x1 + (J.door_x - x1) * k7, z1 + (J.door_z - z1) * k7); load();
    { float gx = x1 + (J.door_x - x1) * k7, gz = z1 + (J.door_z - z1) * k7; stand(gx, bigo_city_ground_y(&C, gx, gz), gz); }
    tick(); CHECK(J.sprung && J.say == job_num(0, 2) && T.heat > 0 && T.heat < story_star_at(job_num(0, 5) + 1), "They have been told: %d %d", J.sprung, T.heat); tick(); CHECK(T.stars == job_num(0, 5) && T.blind && J.state == 1, "%d wrenches, and They do not see you: %d", T.stars, T.blind);
    bigo_city_build_at(&C, &L, J.door_x, J.door_z); load(); stand(J.door_x, J.door_y, J.door_z); T.next_look_ms = 0; H->health = 100; tick();
    CHECK(!walled(J.door_x, J.door_y, J.door_z), "you can stand before it: %.0f %.0f %.0f", J.door_x, J.door_y, J.door_z);
    { float ax, az; bigo_frame_at(&J.door, J.door_u, J.door_v - 3.0f, &ax, &az); CHECK(walled(ax, J.door_y, az), "and there is a wall behind it"); }
    /* one of Them in the yard with you, looking: shut. He is round the corner: it opens, whatever They were told */
    { float ax, az; for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 4) witness_ai_despawn_body(&S, i);
      bigo_frame_at(&J.door, J.door_u, J.door_v + 22.0f, &ax, &az); int m1 = witness_ai_spawn_the_men(&S, 0, 85, 15, ax, bigo_city_ground_y(&C, ax, az), az, t);
      for (int k = 0; k < 40; k++) { S.players[m1].x = ax; S.players[m1].z = az; stand(J.door_x, J.door_y, J.door_z); H->health = 100; T.heat = 100; T.seen_ms = t + 16; tick(); }
      CHECK(!T.blind && J.state == 2 && T.at == BIGO_AT_JOB && bigo_story_use(&R, &S, t) && J.on && J.say == job_num(0, 6), "it stays shut with one of Them behind you: %d, at %d, blind %d", J.state, T.at, T.blind);
      S.players[m1].x += 400.0f; H->health = 100; tick(); CHECK(T.stars == 1 && J.state == 3 && T.at == BIGO_AT_JOB, "nobody behind you: %d %d", T.stars, J.state); }
    int purse = T.money; CHECK(bigo_story_use(&R, &S, t) && !J.on && J.end == BIGO_JOB_PAID && J.next == BIGO_LAB_JOB && T.money == purse + job_num(0, 9) && J.open_ms && J.say == job_num(0, 7) && !T.heat, "delivered: $%d, and it is seen to: %d", T.money - purse, T.heat);
    live(60 * 16); CHECK(J.say_n == 0 && J.state == -1 && !bigo_job_use(&R, t), "and that was that");
    { char b[512]; bigo_story_save(&R, &S, b, sizeof b); fresh(b); live(3); CHECK(J.next == BIGO_LAB_JOB && !J.who && J.state == -1, "she is not there again: %d %d", J.next, J.who); }
    /* looking */
    fresh(NULL); live(2); CHECK(!bigo_job_check(&R, &S, t), "nothing to look into");
    stand(J.who_x + 6.0f, J.who_y, J.who_z); tick(); CHECK(J.on, "again");
    CHECK(bigo_job_check(&R, &S, t) && J.on && J.ask_ms, "sure?"); live(300); CHECK(bigo_job_check(&R, &S, t) && J.on, "too late: asked again");
    CHECK(bigo_job_check(&R, &S, t) && !J.on && J.end == BIGO_JOB_CHECKED && J.next == 0 && J.say == job_num(0, 10), "you looked"); H->health = 100; tick(); H->health = 100; tick(); CHECK(T.stars == 4 && J.state == -1, "%d after you", T.stars);
    T.heat = 0; live(3); CHECK(J.state == -1, "not today"); T.day++; stand(T.home_x, T.home_y, T.home_z); live(3); CHECK(J.state == 0 && J.who, "tomorrow she is back: %d %d", J.state, J.who);
    /* dying with it */
    stand(J.who_x + 6.0f, J.who_y, J.who_z); tick(); CHECK(J.on, "and again"); H->health = 0; H->state = STATE_DEAD; tick(); bigo_story_wake(&R, &S, 1, t); live(3);
    CHECK(!J.on && J.end == BIGO_JOB_TAKEN && J.next == 0 && J.state == 0 && !J.say_n, "They took it: she waits");

    printf("== ARCADE is what it was ==\n");
    memset(&R, 0, sizeof R); bigo_run_start(&R, 5, t, 0, hurt);
    CHECK(R.phase == BIGO_PHASE_DRAFT && !T.on && bigo_story_has(&R, &S, BIGO_HAS_PACK) && !bigo_story_use(&R, &S, t), "a draft, and no story");
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
