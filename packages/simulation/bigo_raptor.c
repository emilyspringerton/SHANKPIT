/* bigo_raptor.c -- see bigo_raptor.h. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "../world/bigo_water.h"
#include "bigo_feel.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

BIGO_FEEL(g_feel)
void bigo_raptors_feel(BigoFeelFn fn) { g_feel = fn; }

/* PARENA, generated into bigo_raptor_rules.c */
int raptor_scale_cu(void); int raptor_most(void); int raptor_first_ms(void); int raptor_gap_ms(int, int); int raptor_soon_ms(void); int raptor_pack(int, int); int raptor_come_u(void); int raptor_far_u(void);
int raptor_hp(int); int raptor_xp(int); int raptor_flow(void); int raptor_cash(void); int raptor_pace(int act, int left); int raptor_accel(void); int raptor_turn(int speed, int charging); int raptor_gravity(void);
int raptor_vault_cu(void); int raptor_climb_over_cu(void); int raptor_climb_us(void); int raptor_stalk_u(void); int raptor_gather_ms(void); int raptor_set_ms(int); int raptor_at_once(int); int raptor_station_deg(int);
int raptor_station_u(int); int raptor_circle_deg(void); int raptor_strike_gap_ms(int); int raptor_charge_ms(void); int raptor_sync_pct(void); int raptor_peel_u(void); int raptor_peel_ms(void); int raptor_break_ms(void);
int raptor_break_u(void); int raptor_lone_flees(int alive, int size); int raptor_gone_u(void); int raptor_dodge_ms(int); int raptor_dodge_pct(void); int raptor_dodge_cdeg(void); int raptor_dodge_us(void);
int raptor_leap_min_u(void); int raptor_leap_max_u(void); int raptor_leap_ms(int); int raptor_leap_bite(int); int raptor_bite(int); int raptor_bite_cu(void); int raptor_tears(int); int raptor_grip_ms(void); int raptor_grip_pct(void);
int raptor_other_bite(void); int raptor_part_pct(int); int raptor_reel_at(void); int raptor_wait_ms(void); int raptor_reel_ms(void); int raptor_cold_pct(void); int raptor_dead_ms(void); int raptor_call_gap_ms(void); int raptor_clip_ms(int);
int raptor_roam_first_ms(void); int raptor_roam_gap_ms(void); int raptor_roam_pack(int); int raptor_roam_ms(void); int raptor_roam_u(int); int raptor_roam_deg(int); int raptor_wary_u(int how); int raptor_notice_u(int how); int raptor_notice_ms(void);
int raptor_prey_u(void); int raptor_prey_ms(void); int raptor_feed_ms(void); int raptor_bored_ms(void);

#define WIDE 1.25f         /* half of it across, for walls */
#define TALL 4.0f
#define CHEST 1.9f         /* how high it feels for what is ahead */

float bigo_raptor_scale(void) { return cu(raptor_scale_cu()); }
int bigo_raptors_alive(const BigoRaptors *h) { int n = 0; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) n += h->one[k].state == BIGO_RAPTOR_LIVE; return n; }
BigoRaptor *bigo_raptor_of(BigoRaptors *h, int slot) { for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (slot > 0 && h->one[k].state == BIGO_RAPTOR_LIVE && h->one[k].slot == slot) return &h->one[k]; return NULL; }

/* that way, so far: 0 free, 1 something it goes over, 2 a wall, 3 the sea. at: how far; n: its face */
static int ahead(const BigoCity *c, const BigoRaptor *d, float deg, float m, float *at, float n[3]) {
    float dx = sinf(deg * RAD), dz = cosf(deg * RAD), q[3], up;
    if (wet_at(c, d->x + dx * m, d->z + dz * m) && !wet_at(c, d->x, d->z)) { if (at) *at = m; return 3; }
    if (!ray(d->x, d->y + CHEST, d->z, dx, 0, dz, m, at, n ? n : q) || fabsf((n ? n : q)[1]) > 0.45f) return 0;
    float over = cu(raptor_vault_cu()), a = at ? *at : m;
    if (ray(d->x, d->y + over, d->z, dx, 0, dz, a + 7.0f, &up, NULL)) return 2;
    return 1;
}

/* ---- its shape, for a shot -------------------------------------------------------------------------------------------------------------------- */
/* f ahead of its hips, u over its feet, s to its left; as it is pitched */
static void on(const BigoRaptor *d, float f, float u, float s, float p[3]) {
    float a = d->yaw * RAD, b = d->pitch * RAD, hip = 0.55f * bigo_raptor_scale(), h = u - hip, x = f * cosf(b) - h * sinf(b), y = f * sinf(b) + h * cosf(b);
    p[0] = d->x + sinf(a) * x + cosf(a) * s; p[1] = d->y + hip + y; p[2] = d->z + cosf(a) * x - sinf(a) * s;
}
int bigo_raptor_ray(const BigoRaptor *d, float ox, float oy, float oz, float dx, float dy, float dz, float most, float *dist) {
    if (d->state != BIGO_RAPTOR_LIVE) return 0;
    const float o[3] = { ox, oy, oz }, r[3] = { dx, dy, dz }, S = bigo_raptor_scale(); float a[3], b[3], at = most, mx = d->x - ox, my = d->y + 3.0f - oy, mz = d->z - oz, along = mx * dx + my * dy + mz * dz;
    if (along < -8.0f || mx * mx + my * my + mz * mz - along * along > 90.0f) return 0;      /* nowhere near */
    int climbs = d->move == RAPTOR_CLIMBS, low = d->clip == RAPTOR_CLIP_RUN || d->clip == RAPTOR_CLIP_SNEAK, hit = 0;
    if (climbs) {      /* upright, its belly to the wall */
        on(d, 0.05f * S, 0.45f * S, 0, a); on(d, 0.05f * S, 0.95f * S, 0, b); if (bar(a, b, 0.18f * S, o, r, &at)) hit = 1;
        on(d, 0.02f * S, 1.02f * S, 0, a); on(d, 0.10f * S, 1.16f * S, 0, b); if (bar(a, b, 0.11f * S, o, r, &at)) hit = 2;
    } else {
        float hy = low ? 0.66f : 0.86f, hz = low ? 0.68f : 0.58f;
        on(d, -0.16f * S, 0.57f * S, 0, a); on(d, 0.34f * S, 0.60f * S, 0, b); if (bar(a, b, 0.17f * S, o, r, &at)) hit = 1;
        on(d, 0.36f * S, 0.64f * S, 0, a); on(d, (hz - 0.06f) * S, (hy - 0.05f) * S, 0, b); if (bar(a, b, 0.09f * S, o, r, &at)) hit = 1;
        on(d, hz * S, hy * S, 0, a); on(d, (hz + 0.18f) * S, (hy - 0.02f) * S, 0, b); if (bar(a, b, 0.10f * S, o, r, &at)) hit = 2;
        on(d, -0.20f * S, 0.58f * S, 0, a); on(d, -1.02f * S, 0.60f * S, 0, b); if (bar(a, b, 0.065f * S, o, r, &at)) hit = 3;
        for (int s = -1; s <= 1; s += 2) { on(d, 0, 0.48f * S, 0.13f * S * (float)s, a); on(d, 0.02f * S, 0.05f * S, 0.13f * S * (float)s, b); if (bar(a, b, 0.065f * S, o, r, &at)) hit = 4; }
    }
    if (hit && dist) *dist = at;
    return hit;
}

/* ---- coming and going ------------------------------------------------------------------------------------------------------------------------- */
static void put_slot(const BigoRaptor *d, ServerState *s) {
    PlayerState *p = &s->players[d->slot];
    p->x = d->x; p->y = d->y; p->z = d->z; p->yaw = d->yaw; p->pitch = 0; p->vx = p->vy = p->vz = 0; p->in_fwd = p->in_strafe = 0; p->on_ground = 1; p->body_scale = -1.0f;
}
static void clip(BigoRaptor *d, int c) { if (d->clip == c) return; d->was_clip = d->clip; d->was_phase = d->phase; d->mix = 0.0f; d->clip = c; d->t = 0.0f; }
static int put_down(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, unsigned now) {
    BigoRaptors *h = &r->raptors; BigoRaptor *d = NULL;
    for (int pass = 0; pass < 2 && !d; pass++) for (int k = 0; k < BIGO_RAPTORS_MAX && !d; k++) if (h->one[k].state == (pass ? BIGO_RAPTOR_DEAD : BIGO_RAPTOR_NONE)) d = &h->one[k];
    if (!d) return 0;
    float y = floor_at(city, x, city && city->built ? bigo_city_ground_y(city, x, z) + 1.0f : s->players[0].y, z);
    int slot = witness_ai_spawn_raptor(s, x, y, z); if (slot <= 0) return 0;
    memset(d, 0, sizeof *d);
    unsigned v = h32(r->seed ^ now ^ (unsigned)slot * 977u); int n = h->packs > 0 ? h->packs - 1 : 0;
    d->state = BIGO_RAPTOR_LIVE; d->slot = slot; d->x = x; d->y = y; d->z = z; d->yaw = d->want = yaw; d->side = v & 1u ? 1 : -1; d->clip = d->was_clip = RAPTOR_CLIP_RUN; d->mix = 1.0f; d->swing = 1.0f;
    d->t = (float)(v % 500u) * 0.001f; d->hit_part = 0; d->stuck_ms = d->came_ms = d->act_ms = d->move_ms = now; d->stuck_x = x; d->stuck_z = z; d->dodge_ms = now + 900u; d->snarl_ms = now + 1500u + v % 2500u; d->n = n; d->v = 20.0f;
    PlayerState *p = &s->players[slot]; p->health = p->health_max = d->hp = d->max_hp = d->last_hp = raptor_hp(n); p->shield = 0;
    put_slot(d, s);
    return 1;
}
static void go(BigoRaptor *d, ServerState *s) { if (d->slot) witness_ai_despawn_body(s, d->slot); d->slot = 0; d->state = BIGO_RAPTOR_NONE; }
static void phase(BigoRaptors *h, int to, unsigned now) { h->phase = to; h->phase_ms = now; }
static void act(BigoRaptor *d, int to, unsigned now) { if (d->act == to || d->act == RAPTOR_FLEE) return;      /* (whoever runs for it, runs) */ d->act = to; d->act_ms = now; d->done = 0; d->look_ms = 0; if (to == RAPTOR_CHARGE) d->bitten = 0; }
static void move(BigoRaptor *d, int to, unsigned now) { d->move = to; d->move_ms = now; }
static void calls(BigoRaptor *d, unsigned now) { if (d->call_ms && now - d->call_ms < (unsigned)raptor_call_gap_ms()) return; d->call_ms = now ? now : 1u; d->calls++; }

static void falls(BigoRun *r, ServerState *s, const BigoCity *city, BigoRaptor *d, unsigned now) {
    BigoRaptors *h = &r->raptors; int yours = !witness_ai_killed_by_ai(d->slot) && !r->cars.not_yours[d->slot];
    for (int k = 0; k < 2; k++) bigo_run_lump(r, s, 2, 0, d->x + (float)(k * 3 - 1), d->y, d->z + (float)(k * 2 - 1), now);
    bigo_run_fx(r, BIGO_FX_SPLAT, d->x, d->y + 0.5f, d->z, 3.6f, 0, 0, 3.0f, now, 800u);
    if (yours) { h->by_you++; r->kills++; bigo_run_pay(r, raptor_xp(d->n), raptor_flow()); if (r->story.on) bigo_story_earn(r, raptor_cash(), now); }
    h->killed++; h->fell++;
    witness_ai_despawn_body(s, d->slot); d->slot = 0; d->state = BIGO_RAPTOR_DEAD; d->dead_ms = now ? now : 1u; d->hp = 0; d->move = RAPTOR_FEET; clip(d, RAPTOR_CLIP_DEATH);
    (void)city;
    int left = bigo_raptors_alive(h);
    if (left > 0) {
        phase(h, RAPTORS_BREAK, now);
        for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (h->one[k].state == BIGO_RAPTOR_LIVE) act(&h->one[k], RAPTOR_PEEL, now);
        if (raptor_lone_flees(left, h->size) && !h->due) for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (h->one[k].state == BIGO_RAPTOR_LIVE) { act(&h->one[k], RAPTOR_FLEE, now); h->one[k].call_ms = 0; calls(&h->one[k], now); if (!h->roam) bigo_run_toast(r, now, "THE LAST ONE IS GOING FOR MORE"); }
    }
}

/* from now on it is you they are after */
static void after_you(BigoRun *r, const BigoRaptor *d, unsigned now) {
    BigoRaptors *h = &r->raptors; float x = 0, z = 0; int n = 0; if (h->phase != RAPTORS_ROAM) return;
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (h->one[k].state == BIGO_RAPTOR_LIVE) { x += h->one[k].x; z += h->one[k].z; n++; h->one[k].wary = h->one[k].eats = 0; }
    h->come_deg = bearing(x / (float)(n ? n : 1) - r->raptors.way_x, z / (float)(n ? n : 1) - r->raptors.way_z); h->hunt_ms = now; h->mark = 0; h->feed_ms = 0; h->near_ms = 0; h->leaving = 0;
    phase(h, RAPTORS_GATHER, now); bigo_run_toast(r, now, "THE PACK HAS SEEN YOU"); if (d) calls((BigoRaptor *)d, now);
}

/* ---- what is done to it --------------------------------------------------------------------------------------------------------------------------- */
static void hits(BigoRun *r, ServerState *s, BigoRaptor *d, unsigned now) {
    PlayerState *p = &s->players[d->slot]; const PlayerState *h = &s->players[0]; int part = d->hit_part, took = d->last_hp - p->health; d->hit_part = 0;
    int thrown = p->vx * p->vx + p->vz * p->vz > 0.0004f || p->vy > 0.05f; float tx = p->vx, tz = p->vz;
    if (took <= 0 && !thrown) { d->last_hp = p->health; return; }
    if (took > 0) {
        int real = took * raptor_part_pct(part) / 100; if (real < 1) real = 1;
        p->health = d->last_hp - real; if (p->health > 0) p->state = STATE_ALIVE;
        d->hp = d->last_hp = p->health; d->hurt_ms = now ? now : 1u; d->hurts++;
        BigoRaptors *all = &r->raptors; if (part > 0 || len2(d->x - h->x, d->z - h->z) < 60.0f) { all->hunt_ms = now; if (all->phase == RAPTORS_ROAM) { all->way_x = h->x; all->way_z = h->z; after_you(r, d, now); } }
        if (all->phase == RAPTORS_GATHER) { phase(all, RAPTORS_SET, now); }      /* it has been seen: they do not wait any longer */
    }
    if ((took >= raptor_reel_at() || thrown) && d->move != RAPTOR_REELS && d->hp > 0) {
        float dx = d->x - h->x, dz = d->z - h->z, l = len2(dx, dz) + 0.01f;
        if (len2(tx, tz) > 0.02f) { dx = tx; dz = tz; l = len2(dx, dz); }
        move(d, RAPTOR_REELS, now); d->fx = dx / l; d->fz = dz / l; d->v = 26.0f; d->vy = 9.0f; d->pitch = 0; clip(d, RAPTOR_CLIP_HOP);
    }
}

/* ---- the pack -------------------------------------------------------------------------------------------------------------------------------------- */
typedef struct { float look, x, y, z; int there, wet, cover; float open; } Prey;       /* you, as they see you: the way you look; open: the side of you that no wall covers */
static float off_view(const Prey *q, const BigoRaptor *d) { return wrap(bearing(d->x - q->x, d->z - q->z) - q->look); }
static void station(BigoRaptor *d, const Prey *q, float deg, float m) {
    float a = q->look + deg; if (q->cover) { float e = wrap(a - q->open); a = q->open + clampf(e, -72.0f, 72.0f); }      /* behind a wall: they come at the side that is not */
    d->goal_x = q->x + sinf(a * RAD) * m; d->goal_z = q->z + cosf(a * RAD) * m;
}
static float left(const BigoRaptor *d) { return len2(d->goal_x - d->x, d->goal_z - d->z); }

/* who goes next: the ones you are not looking at. Together they start so that they arrive together */
static void strike(BigoRun *r, const Prey *q, unsigned now) {
    BigoRaptors *h = &r->raptors; int alive = bigo_raptors_alive(h), most = raptor_at_once(alive), going = 0; BigoRaptor *caller = NULL;
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (h->one[k].state == BIGO_RAPTOR_LIVE) { going += h->one[k].act == RAPTOR_CHARGE && h->one[k].move != RAPTOR_TEARS; if (h->one[k].act == RAPTOR_BAIT) caller = &h->one[k]; }
    if (going) return;
    int want = alive - 1 < most ? alive - 1 : most, ready = 0;      /* wait for each other, and till you are looking somewhere else; but not for ever */
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) { const BigoRaptor *d = &h->one[k]; ready += d->state == BIGO_RAPTOR_LIVE && d->act == RAPTOR_FLANK && d->move == RAPTOR_FEET && fabsf(off_view(q, d)) > 70.0f && len2(d->x - q->x, d->z - q->z) < 75.0f; }
    if (ready < want && now - h->strike_ms < (unsigned)raptor_wait_ms()) return;
    if (ready) most = ready < most ? ready : most;
    for (int n = 0; n < most; n++) {
        BigoRaptor *best = NULL; float top = -1.0f;
        for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {
            BigoRaptor *d = &h->one[k]; if (d->state != BIGO_RAPTOR_LIVE || (d->act != RAPTOR_FLANK && d->act != RAPTOR_BAIT) || d->move != RAPTOR_FEET) continue;
            float m = len2(d->x - q->x, d->z - q->z), v = fabsf(off_view(q, d)) - m * 0.5f + (d->act == RAPTOR_BAIT && alive > 1 ? -300.0f : 0.0f); if (m > 75.0f) continue;
            if (v > top || !best) { top = v; best = d; }
        }
        if (!best) break;
        act(best, RAPTOR_CHARGE, now); if (!caller) caller = best; going++;
    }
    if (!going) return;
    h->strikes++; h->together = going; if (caller) calls(caller, now);
}
/* somebody else: the nearest to the one that leads, whom it can see */
static int slow_one(const ServerState *s, const BigoRaptor *d) {
    int best = 0; float least = (float)raptor_prey_u();
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i]; if (!p->active || p->in_vehicle || i == d->slot) continue;
        float dx = p->x - d->x, dy = p->y - d->y, dz = p->z - d->z, m = len2(dx, dz); if (m >= least || fabsf(dy) > 6.0f) continue;
        int kind = bigo_run_target_kind(s, i); if (kind != 1 && kind != 3 && kind != 4) continue;
        if (ray(d->x, d->y + CHEST, d->z, dx / (m + 0.01f), 0, dz / (m + 0.01f), m, NULL, NULL)) continue;
        least = m; best = i;
    }
    return best;
}
/* its way leads past you, not over you */
static void skirt(BigoRaptor *d, const Prey *q, float R) {
    float gx = d->goal_x - d->x, gz = d->goal_z - d->z, l = len2(gx, gz), ex = d->x - q->x, ez = d->z - q->z, m = len2(ex, ez); if (l < 1.0f || m < 0.1f || !q->there) return;
    float t = clampf(-(ex * gx + ez * gz) / (l * l), 0, 1), cx = ex + gx * t, cz = ez + gz * t; if (len2(cx, cz) >= R || t <= 0.0f) return;
    float a = bearing(ex, ez), b = wrap(bearing(d->goal_x - q->x, d->goal_z - q->z) - a), w = (a + (b >= 0 ? 48.0f : -48.0f)) * RAD, r = fmaxf(m < R ? R : m * 0.9f, R + 4.0f);
    d->goal_x = q->x + sinf(w) * r; d->goal_z = q->z + cosf(w) * r;
}
/* a pack that lives here: along the streets one behind the other, across your view, after whoever is slow. You it leaves alone, up to a point */
static void roams(BigoRun *r, ServerState *s, const BigoCity *city, const Prey *q, BigoRaptor **one, int alive, unsigned now) {
    BigoRaptors *h = &r->raptors; const PlayerState *me = &s->players[0]; BigoRaptor *lead = one[0], *near_ = NULL; int k, how = me->in_vehicle ? 2 : len2(me->vx, me->vz) * 62.5f > 48.0f; float least = 1e9f;
    for (k = 0; k < alive; k++) { float m = len2(one[k]->x - q->x, one[k]->z - q->z); if (m < least) { least = m; near_ = one[k]; } one[k]->wary = one[k]->eats = 0; }
    /* you: it stops and looks at you. Stand still and it goes its way; come nearer, and it is you they are after */
    int sees = q->there && !q->wet && fabsf(q->y - near_->y) < 9.0f && least < (float)raptor_wary_u(how) && !ray(near_->x, near_->y + CHEST + 1.0f, near_->z, (q->x - near_->x) / (least + 0.01f), 0, (q->z - near_->z) / (least + 0.01f), least, NULL, NULL);
    if (sees && least < (float)raptor_notice_u(how) && (least < 7.0f || len2(me->vx, me->vz) > 0.05f)) { if (!h->near_ms) h->near_ms = now ? now : 1u; if (now - h->near_ms > (unsigned)raptor_notice_ms()) { h->way_x = q->x; h->way_z = q->z; after_you(r, near_, now); return; } } else h->near_ms = 0;
    if (!h->leaving && now - h->roam_ms > (unsigned)raptor_roam_ms() && !h->mark) { h->leaving = 1; h->way_ms = 0; }

    if (h->mark) {
        const PlayerState *p = &s->players[h->mark];
        if (!bigo_run_target_kind(s, h->mark)) { h->mark = 0; h->fed++; h->feed_ms = now + (unsigned)raptor_feed_ms(); h->next_mark_ms = h->feed_ms + 4000u; h->way_ms = 0; }
        else if (now - h->mark_ms > (unsigned)raptor_prey_ms() || p->in_vehicle) { h->mark = 0; h->next_mark_ms = now + 5000u; h->way_ms = 0; }
        else { h->food_x = p->x; h->food_z = p->z; for (k = 0; k < alive; k++) { act(one[k], RAPTOR_PREY, now); one[k]->goal_x = p->x; one[k]->goal_z = p->z; } }
    }
    int eats = h->feed_ms && until(h->feed_ms, now) > 0; if (!eats) h->feed_ms = 0;
    if (!h->mark) for (k = 0; k < alive; k++) act(one[k], RAPTOR_ROAM, now);
    if (sees && !h->mark) {      /* a look, a while; then out of your way */
        if (!h->stare_ms) { h->stare_ms = now ? now : 1u; calls(near_, now); }
        near_->wary = now - h->stare_ms < 2600u; near_->goal_x = near_->x; near_->goal_z = near_->z;
        if (!near_->wary) { h->way_x = near_->x + (near_->x - q->x) / (least + 0.01f) * 45.0f; h->way_z = near_->z + (near_->z - q->z) / (least + 0.01f) * 45.0f; h->way_ms = now ? now : 1u; near_->goal_x = h->way_x; near_->goal_z = h->way_z; }
    } else if (!sees && least > (float)raptor_wary_u(how) + 6.0f) h->stare_ms = 0;
    if (h->mark) return;
    if (eats) {
        for (k = 0; k < alive; k++) if (!one[k]->wary) { float a = 6.2831853f * (float)k / (float)alive + 0.4f; one[k]->goal_x = h->food_x + sinf(a) * 5.0f; one[k]->goal_z = h->food_z + cosf(a) * 5.0f; one[k]->eats = left(one[k]) < 4.5f; }
        return;
    }
    if (!h->leaving && until(h->next_mark_ms, now) <= 0) { h->next_mark_ms = now + 600u; h->mark = slow_one(s, lead); if (h->mark) { h->mark_ms = now; calls(lead, now); return; } }
    if (!h->way_ms || len2(h->way_x - lead->x, h->way_z - lead->z) < 9.0f || now - h->way_ms > 8000u) {
        float side = h->way_n & 1 ? -1.0f : 1.0f, x, z; h->way_ms = now ? now : 1u;
        if (corner(s, city, r->seed ^ now, h->leaving ? q->look + 180.0f : q->look + side * (float)raptor_roam_deg(h->way_n), h->leaving ? (float)raptor_gone_u() + 30.0f : (float)raptor_roam_u(h->way_n), &x, &z)) { h->way_x = x; h->way_z = z; }
        h->way_n++;
    }
    if (!lead->wary) { lead->goal_x = h->way_x; lead->goal_z = h->way_z; }
    float a = lead->yaw * RAD, going = lead->v > 9.0f ? 1.0f : 0.0f;
    for (k = 1; k < alive; k++) if (!one[k]->wary) { float f = going > 0 ? 30.0f - 7.0f * (float)k : -7.0f * (float)k, w = (k & 1 ? 4.5f : -4.5f); one[k]->goal_x = lead->x + sinf(a) * f + cosf(a) * w; one[k]->goal_z = lead->z + cosf(a) * f - sinf(a) * w; }
    for (k = 0; k < alive; k++) if (!one[k]->wary) skirt(one[k], q, (float)raptor_wary_u(how) + 4.0f);
}
static void pack(BigoRun *r, ServerState *s, const BigoCity *city, const Prey *q, unsigned now) {
    BigoRaptors *h = &r->raptors; int alive = 0, near_ = 0, k, bait = -1; BigoRaptor *one[BIGO_RAPTORS_MAX];
    for (k = 0; k < BIGO_RAPTORS_MAX; k++) if (h->one[k].state == BIGO_RAPTOR_LIVE) one[alive++] = &h->one[k];
    if (!alive) { h->phase = RAPTORS_NONE; return; }
    if (h->phase == RAPTORS_NONE) { phase(h, h->roam ? RAPTORS_ROAM : RAPTORS_GATHER, now); h->roam_ms = now; h->way_ms = 0; h->mark = 0; h->feed_ms = 0; h->near_ms = 0; h->leaving = 0; h->next_mark_ms = now + 9000u; }
    if (h->phase == RAPTORS_ROAM) { roams(r, s, city, q, one, alive, now); return; }
    if (h->roam && until(r->raptor_hit_ms, h->hunt_ms) > 0) h->hunt_ms = r->raptor_hit_ms;
    if (h->roam && now - h->hunt_ms > (unsigned)raptor_bored_ms()) {      /* there are others who are slower than you */
        int busy = 0; for (k = 0; k < alive; k++) busy |= one[k]->move != RAPTOR_FEET || one[k]->act == RAPTOR_FLEE;
        if (!busy) { phase(h, RAPTORS_ROAM, now); h->leaving = 1; h->way_ms = 0; h->near_ms = 0; h->next_mark_ms = now + 6000u; for (k = 0; k < alive; k++) act(one[k], RAPTOR_ROAM, now); bigo_run_toast(r, now, "THEY HAVE LOST INTEREST"); return; }
    }
    unsigned since = now - h->phase_ms; int n = h->packs > 0 ? h->packs - 1 : 0;
    if (!q->there) { for (k = 0; k < alive; k++) { act(one[k], RAPTOR_STALK, now); station(one[k], q, 360.0f * (float)k / (float)alive, 9.0f); } h->phase = RAPTORS_GATHER; h->phase_ms = now; return; }
    if (q->wet) { for (k = 0; k < alive; k++) if (one[k]->act != RAPTOR_FLEE) { act(one[k], RAPTOR_SHORE, now); one[k]->goal_x = q->x; one[k]->goal_z = q->z; } h->phase = RAPTORS_SET; h->phase_ms = now; return; }
    if (h->phase == RAPTORS_GATHER) {
        for (k = 0; k < alive; k++) { act(one[k], RAPTOR_STALK, now); station(one[k], q, wrap(h->come_deg - q->look) + ((float)k - 0.5f * (float)(alive - 1)) * (alive > 1 ? 210.0f / (float)alive : 0.0f), (float)raptor_stalk_u()); near_ += left(one[k]) < 18.0f; }
        if ((near_ == alive && !h->due) || since > (unsigned)raptor_gather_ms() + (h->due ? 2500u : 0u)) phase(h, RAPTORS_SET, now);
        return;
    }
    if (h->phase == RAPTORS_BREAK) {
        for (k = 0; k < alive; k++) if (one[k]->act == RAPTOR_PEEL) { float a = bearing(one[k]->x - q->x, one[k]->z - q->z) * RAD, m = (float)raptor_break_u(); one[k]->goal_x = q->x + sinf(a) * m; one[k]->goal_z = q->z + cosf(a) * m; }
        if (since > (unsigned)raptor_break_ms()) phase(h, RAPTORS_SET, now);
        return;
    }
    /* somebody in front of you, and the others where you are not looking: the nearest to each side, so that nobody crosses */
    float least = 1e9f; for (k = 0; k < alive; k++) if (one[k]->act == RAPTOR_BAIT) bait = k;
    if (bait < 0 && (h->phase == RAPTORS_SET || alive > raptor_at_once(alive))) { for (k = 0; k < alive; k++) { float e = fabsf(off_view(q, one[k])) + (one[k]->act == RAPTOR_CHARGE || one[k]->act == RAPTOR_PEEL ? 400.0f : 0.0f); if (one[k]->act != RAPTOR_FLEE && e < least) { least = e; bait = k; } } if (alive == 1 || least > 300.0f) bait = -1; }
    int right = 0, lft = 0, all = 1;
    for (k = 0; k < alive; k++) {
        BigoRaptor *d = one[k]; if (d->act == RAPTOR_FLEE || d->act == RAPTOR_CHARGE) continue;
        if (d->act == RAPTOR_PEEL && h->phase == RAPTORS_STRIKE) {
            if (now - d->act_ms > (unsigned)raptor_peel_ms() || len2(d->x - q->x, d->z - q->z) > (float)raptor_peel_u()) act(d, RAPTOR_FLANK, now); else continue;
        }
        if (k == bait) { act(d, RAPTOR_BAIT, now); float e = off_view(q, d); station(d, q, fabsf(e) < 24.0f ? e + 14.0f * sinf((float)now * 0.0016f + (float)k) : e > 0 ? 16.0f : -16.0f, (float)raptor_station_u(0)); }
        else {
            float e = off_view(q, d); int sd = e >= 0 ? 1 : -1, rank = sd > 0 ? right++ : lft++; act(d, RAPTOR_FLANK, now);
            if (h->phase == RAPTORS_SET) { static const int as[4] = { 1, 4, 3, 6 }; d->station = as[rank > 3 ? 3 : rank]; station(d, q, (float)(raptor_station_deg(d->station) * sd), (float)raptor_station_u(d->station)); all &= left(d) < 13.0f; }
            else { d->side = d->side ? d->side : sd; float ang = e + (float)(raptor_circle_deg() * d->side); if (fabsf(wrap(ang)) < 62.0f && fabsf(e) > fabsf(wrap(ang))) d->side = -d->side; station(d, q, e + (float)(raptor_circle_deg() * d->side), (float)raptor_station_u(1 + k % 5)); }      /* round and round, and not across your sights */
        }
    }
    if (h->phase == RAPTORS_SET && (all || since > (unsigned)raptor_set_ms(n))) { phase(h, RAPTORS_STRIKE, now); h->strike_ms = now; }
    if (h->phase == RAPTORS_STRIKE) {
        int going = 0; float far_ = 0; for (k = 0; k < alive; k++) if (one[k]->act == RAPTOR_CHARGE && one[k]->move != RAPTOR_TEARS) { going++; float m = len2(one[k]->x - q->x, one[k]->z - q->z); if (m > far_) far_ = m; }
        for (k = 0; k < alive; k++) if (one[k]->act == RAPTOR_CHARGE) {      /* together */
            float m = len2(one[k]->x - q->x, one[k]->z - q->z), part = far_ > 1.0f ? m / far_ : 1.0f, lo = (float)raptor_sync_pct() * 0.01f; one[k]->stride = part < lo ? lo : part;
            if (now - one[k]->act_ms > (unsigned)raptor_charge_ms() && one[k]->move == RAPTOR_FEET) act(one[k], RAPTOR_PEEL, now);
        }
        if (going) h->strike_ms = now + (unsigned)raptor_strike_gap_ms(n);
        else if (until(h->strike_ms, now) <= 0) strike(r, q, now);
    }
}

/* ---- its teeth ------------------------------------------------------------------------------------------------------------------------------------ */
static int teeth(BigoRun *r, ServerState *s, BigoRaptor *d, int amount, float shove, float reach, unsigned now) {
    PlayerState *h = &s->players[0]; float fx = sinf(d->yaw * RAD), fz = cosf(d->yaw * RAD), nx = d->x + fx * 4.0f, nz = d->z + fz * 4.0f, dx = h->x - nx, dz = h->z - nz;
    if (h->state == STATE_DEAD || h->health <= 0 || len2(dx, dz) > reach || h->y - d->y > 6.5f || d->y - h->y > 6.5f) return 0;
    d->bites++;
    if (r->will_until_ms && until(r->will_until_ms, now) > 0) return 1;
    if (h->in_vehicle) amount = (amount + 1) / 2;
    witness_ai_hurt_hero(s, amount, h->x - d->x, h->z - d->z, now); r->raptor_hit_ms = now;
    if (!h->in_vehicle) { h->vx += fx * shove; h->vz += fz * shove; }
    return 1;
}
/* whoever else is in the way */
static void others(BigoRun *r, ServerState *s, BigoRaptor *d, unsigned now) {
    if (until(d->other_ms, now) > 0) return;
    float nx = d->x + sinf(d->yaw * RAD) * 2.6f, nz = d->z + cosf(d->yaw * RAD) * 2.6f; d->other_ms = now + 220u;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) { BigoClone *c = &r->clones[k]; if (c->active && len2(c->x - nx, c->z - nz) < 3.6f && fabsf(c->y - d->y) < 5.0f) { c->hp -= raptor_other_bite(); d->bites++; d->other_ms = now + 700u; return; } }
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i]; if (!p->active || i == d->slot || p->in_vehicle || p->state == STATE_DEAD) continue;
        float dx = p->x - nx, dz = p->z - nz, m = dx * dx + dz * dz; int kind = m < 900.0f ? bigo_run_target_kind(s, i) : 0;
        if (kind == 3 && m < 900.0f) witness_ai_startle(s, i, d->x, d->z, now);
        if (m < 11.0f && fabsf(p->y - d->y) < 5.0f && (kind == 1 || kind == 3 || kind == 4)) { witness_ai_npc_hit(s, i, raptor_other_bite(), dx, dz, now); d->bites++; d->other_ms = now + 700u; return; }
    }
}

/* ---- one of them, on the move ---------------------------------------------------------------------------------------------------------------------- */
/* the way to where it wants to be: straight, if it can; round what it cannot go over */
static float way(BigoRaptor *d, const BigoCity *c, float tx, float tz, float ty, unsigned now) {
    static const float turn[7] = { 0, 24, 46, 70, 96, 126, 158 }; float dx = tx - d->x, dz = tz - d->z, m = len2(dx, dz), wx, wz, at;
    if (until(d->look_ms, now) > 0) return d->want;
    d->look_ms = now + 90u;
    float want = bearing(dx, dz), probe = clampf(m, 4.0f, 12.0f); int up = ty > d->y + cu(raptor_climb_over_cu());
    if (m > 16.0f && !up && c && c->built && ahead(c, d, want, clampf(m, 10.0f, 40.0f), &at, NULL) >= 2 && bigo_city_route(c, d->x, d->y, d->z, tx, 1e9f, tz, &wx, &wz) && len2(wx - d->x, wz - d->z) > 4.0f) want = bearing(wx - d->x, wz - d->z);
    if (up && m < 30.0f) return want;                                    /* it is going up whatever that is */
    for (int t = 0; t < 7; t++) {
        if (ahead(c, d, want + turn[t] * (float)d->side, probe, &at, NULL) < 2) return want + turn[t] * (float)d->side;
        if (t && ahead(c, d, want - turn[t] * (float)d->side, probe, &at, NULL) < 2) return want - turn[t] * (float)d->side;
    }
    return want + 180.0f;
}
static void apart(BigoRaptors *h, BigoRaptor *d, float dt) {      /* they do not run into each other */
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {
        BigoRaptor *o = &h->one[k]; if (o == d || o->state != BIGO_RAPTOR_LIVE || o->move == RAPTOR_CLIMBS) continue;
        float dx = d->x - o->x, dz = d->z - o->z, m = len2(dx, dz); if (m > 5.5f || m < 0.01f || fabsf(o->y - d->y) > 4.0f) continue;
        float k_ = (5.5f - m) * 2.6f * dt / m; d->x += dx * k_; d->z += dz * k_;
    }
}
static void walls(BigoRaptor *d, const BigoCity *city, float x0, float z0) {
    float nx = 0, nz = 0, x = d->x, z = d->z;
    if (witness_ai_push_out(&x, d->y + 0.6f, &z, WIDE, TALL, &nx, &nz)) { d->x = x; d->z = z; float into = sinf(d->yaw * RAD) * nx + cosf(d->yaw * RAD) * nz; if (into < -0.3f && d->move == RAPTOR_FEET) d->v *= 1.0f + into * 0.25f; }
    if (wet_at(city, d->x, d->z) && !wet_at(city, x0, z0)) { d->x = x0; d->z = z0; d->v *= 0.5f; }
}
/* not through you: it stops where its teeth are, and it goes round you, not over your feet */
static void clear_of(BigoRaptor *d, const Prey *q, const PlayerState *h) {
    float dx = d->x - q->x, dz = d->z - q->z, m = len2(dx, dz), least = d->move == RAPTOR_TEARS || d->move == RAPTOR_LEAP ? 5.6f : 4.7f; if (!q->there || h->in_vehicle || m > least || fabsf(q->y - d->y) > 5.5f) return;
    if (m < 0.05f) { dx = -sinf(d->yaw * RAD); dz = -cosf(d->yaw * RAD); m = 1; }
    d->x = q->x + dx / m * least; d->z = q->z + dz / m * least;
}
static void springs(BigoRaptor *d, int how, float vx, float vz, float vy, int c, unsigned now) {
    float l = len2(vx, vz); move(d, how, now); d->fx = l > 0.01f ? vx / l : sinf(d->yaw * RAD); d->fz = l > 0.01f ? vz / l : cosf(d->yaw * RAD); d->v = l; d->vy = vy; clip(d, c);
}

static void runs(BigoRun *r, ServerState *s, const BigoCity *city, BigoRaptor *d, const Prey *q, float dt, unsigned now) {
    PlayerState *h = &s->players[0]; BigoRaptors *all = &r->raptors; float dx = q->x - d->x, dz = q->z - d->z, m = len2(dx, dz), aim = wrap(bearing(dx, dz) - d->yaw), g = (float)raptor_gravity(), n[3], at, x0 = d->x, z0 = d->z;
    if (d->move == RAPTOR_AIR || d->move == RAPTOR_LEAP || d->move == RAPTOR_HOP || d->move == RAPTOR_REELS) {
        d->x += d->fx * d->v * dt; d->z += d->fz * d->v * dt; d->vy -= g * dt; d->y += d->vy * dt; clear_of(d, q, h); walls(d, city, x0, z0);
        float fy = floor_at(city, d->x, d->y, d->z); if (d->y < fy && d->vy > 0.0f && fy < d->y + 3.0f) d->y = fy;      /* up a slope */
        if (d->move == RAPTOR_LEAP) {
            d->pitch += (clampf(d->vy * 1.4f, -22.0f, 30.0f) - d->pitch) * fminf(1.0f, dt * 12.0f);
            if (!d->bitten && q->there && teeth(r, s, d, raptor_leap_bite(d->n), 0.42f, 3.5f, now)) { d->bitten = 1; d->landed++; all->grip_ms = now + (unsigned)raptor_grip_ms(); }
        } else if (d->move == RAPTOR_AIR && d->act == RAPTOR_CHARGE && !d->bitten && q->there && teeth(r, s, d, raptor_leap_bite(d->n), 0.42f, 3.5f, now)) { d->bitten = 1; d->landed++; all->grip_ms = now + (unsigned)raptor_grip_ms(); }      /* over a wall, and you were behind it */
        else d->pitch += (clampf(d->vy * 1.1f, -20.0f, 24.0f) * (d->move == RAPTOR_AIR ? 1.0f : 0.0f) - d->pitch) * fminf(1.0f, dt * 12.0f);
        if (d->y <= fy && d->vy <= 0.0f) {
            d->y = fy; d->vy = 0.0f;
            if (d->move == RAPTOR_REELS) { d->v *= 1.0f - fminf(1.0f, dt * 7.0f); if (now - d->move_ms < (unsigned)raptor_reel_ms()) return; d->v = 6.0f; act(d, RAPTOR_PEEL, now); }
            if (d->move == RAPTOR_HOP) d->v = 20.0f;
            if (d->move == RAPTOR_AIR && d->act == RAPTOR_CHARGE && d->bitten) act(d, RAPTOR_PEEL, now);
            if (d->move == RAPTOR_LEAP && d->act == RAPTOR_PREY) d->v = 8.0f;
            else if (d->move == RAPTOR_LEAP) {      /* down beside you: it stays for a bite, or is off */
                d->tears = d->bitten ? raptor_tears((int)(h32(now ^ (unsigned)d->slot) % 100u)) : 0;
                if (d->tears && m < cu(raptor_bite_cu()) + 1.5f) { move(d, RAPTOR_TEARS, now); d->v = 0; clip(d, RAPTOR_CLIP_SNAP); d->t = 0.15f; return; }
                act(d, RAPTOR_PEEL, now);
            }
            move(d, RAPTOR_FEET, now);
        } else if (now - d->move_ms > 4000u) move(d, RAPTOR_FEET, now);
        return;
    }
    if (d->move == RAPTOR_CLIMBS) {
        float up = (float)raptor_climb_us() * dt; d->y += up; d->pitch = 0; d->v = 0;
        if (!ray(d->x, d->y + 1.2f, d->z, -d->wall_nx, 0, -d->wall_nz, 5.0f, &at, n)) {      /* over the edge */
            d->yaw = bearing(-d->wall_nx, -d->wall_nz); springs(d, RAPTOR_AIR, -d->wall_nx * 17.0f, -d->wall_nz * 17.0f, 13.0f, RAPTOR_CLIP_JUMP, now); return;
        }
        d->x += -d->wall_nx * clampf(at - 2.3f, -8.0f * dt, 8.0f * dt); d->z += -d->wall_nz * clampf(at - 2.3f, -8.0f * dt, 8.0f * dt); d->yaw = bearing(-d->wall_nx, -d->wall_nz);
        if (ray(d->x, d->y + 3.0f, d->z, 0, 1, 0, 3.6f, &at, NULL) || now - d->move_ms > 6500u || q->y < d->y - 26.0f) { d->look_ms = now + 900u; d->want = bearing(d->wall_nx, d->wall_nz); springs(d, RAPTOR_AIR, d->wall_nx * 12.0f, d->wall_nz * 12.0f, 4.0f, RAPTOR_CLIP_JUMP, now); }
        return;
    }
    if (d->move == RAPTOR_TEARS) {
        float ms = (float)raptor_clip_ms(d->clip); d->yaw += clampf(aim, -420.0f * dt, 420.0f * dt); d->v = 0;
        if (m > 6.0f && m < 10.5f) { d->x += dx / m * fminf(m - 5.8f, 20.0f * dt); d->z += dz / m * fminf(m - 5.8f, 20.0f * dt); } clear_of(d, q, h); walls(d, city, x0, z0);
        if (!d->done && d->t * 1000.0f > ms * 0.40f) { d->done = 1; d->bite_ms = now; teeth(r, s, d, raptor_bite(d->n), 0.10f, 3.6f, now); }
        if (d->t * 1000.0f > ms * 0.72f) { d->done = 0; if (--d->tears > 0 && m < cu(raptor_bite_cu()) + 2.0f && q->there) { clip(d, d->clip == RAPTOR_CLIP_SNAP ? RAPTOR_CLIP_KICK : RAPTOR_CLIP_SNAP); } else { move(d, RAPTOR_FEET, now); act(d, RAPTOR_PEEL, now); } }
        return;
    }

    /* on its feet */
    float tx = d->goal_x, tz = d->goal_z, ty = d->act == RAPTOR_CHARGE || (d->act != RAPTOR_FLEE && d->act != RAPTOR_PEEL && d->act < RAPTOR_ROAM && m < 45.0f) ? q->y : d->y; int charging = d->act == RAPTOR_CHARGE;
    if (charging) { float lead = clampf(m / 66.0f, 0, 0.7f) * 62.5f; tx = q->x + (h->in_vehicle ? h->vx : h->vx) * lead; tz = q->z + h->vz * lead; }
    else if (d->act == RAPTOR_PEEL && all->phase != RAPTORS_BREAK) { tx = d->x + sinf(d->yaw * RAD) * 30.0f; tz = d->z + cosf(d->yaw * RAD) * 30.0f; if (fabsf(aim) < 70.0f && m < 30.0f) { float a = (bearing(dx, dz) + (aim > 0 ? -115.0f : 115.0f)) * RAD; tx = d->x + sinf(a) * 30.0f; tz = d->z + cosf(a) * 30.0f; } }
    else if (d->act == RAPTOR_FLEE) { tx = d->x - dx / (m + 0.01f) * 60.0f; tz = d->z - dz / (m + 0.01f) * 60.0f; }
    float far_ = len2(tx - d->x, tz - d->z); d->want = way(d, city, tx, tz, ty, now);
    float pace = (float)raptor_pace(d->act, (int)far_) * (charging && d->stride > 0 ? d->stride : 1.0f), err = wrap(d->want - d->yaw), turn = (float)raptor_turn((int)d->v, charging) * dt;
    if (h->in_vehicle && charging) pace *= 1.12f;
    if (d->act == RAPTOR_BAIT && far_ < 5.0f) { pace = 0; err = aim; }      /* it stands there and looks at you */
    if ((d->act == RAPTOR_STALK || d->act == RAPTOR_SHORE || d->wary) && pace == 0) err = aim;
    else if (d->eats) { pace = 0; err = wrap(bearing(all->food_x - d->x, all->food_z - d->z) - d->yaw); }
    if (fabsf(err) > 75.0f && d->v > 14.0f && !charging) pace *= 0.55f;
    d->yaw = wrap(d->yaw + clampf(err, -turn, turn)); d->lean += (clampf(err, -30.0f, 30.0f) * clampf(d->v / 60.0f, 0, 1) * 0.7f - d->lean) * fminf(1.0f, dt * 7.0f);
    float a = (float)raptor_accel() * dt; d->v += clampf(pace - d->v, -a * 1.5f, a);
    /* what is ahead: over it, or up it */
    float reach = 2.8f + d->v * 0.17f; int what = d->v > 3.0f || ty > d->y + cu(raptor_climb_over_cu()) ? ahead(city, d, d->yaw, reach, &at, n) : 0;
    if (what == 1 && d->v > 10.0f) {
        float top = 0, up; float fx = sinf(d->yaw * RAD), fz = cosf(d->yaw * RAD); if (ray(d->x + fx * (at + 0.7f), d->y + 7.0f, d->z + fz * (at + 0.7f), 0, -1, 0, 9.0f, &up, NULL)) top = d->y + 7.0f - up;
        float rise = clampf(top - d->y + 0.5f, 1.2f, 7.0f), v = d->v < 26.0f ? 26.0f : d->v; d->vaults++; springs(d, RAPTOR_AIR, fx * v, fz * v, sqrtf(2.0f * g * rise), RAPTOR_CLIP_JUMP, now); d->t = 0.45f; return;
    }
    if (what == 2 && ty > d->y + cu(raptor_climb_over_cu()) && at < 4.2f + d->v * 0.05f && fabsf(n[1]) < 0.3f) {
        float l = len2(n[0], n[2]); if (l > 0.5f) { d->wall_nx = n[0] / l; d->wall_nz = n[2] / l; d->climbs++; move(d, RAPTOR_CLIMBS, now); clip(d, RAPTOR_CLIP_CLIMB); d->lean = 0; return; }
    }
    d->x += sinf(d->yaw * RAD) * d->v * dt; d->z += cosf(d->yaw * RAD) * d->v * dt; apart(all, d, dt); walls(d, city, x0, z0);
    clear_of(d, q, h);
    float fy = floor_at(city, d->x, d->y, d->z), slope = d->v > 1.0f ? (fy - d->y) / (d->v * dt + 0.02f) : 0.0f;
    if (fy < d->y - 2.4f) { springs(d, RAPTOR_AIR, sinf(d->yaw * RAD) * d->v, cosf(d->yaw * RAD) * d->v, 0.0f, RAPTOR_CLIP_JUMP, now); d->t = 0.6f; return; }
    d->y += (fy - d->y) * fminf(1.0f, dt * 22.0f); if (d->y < fy - 0.8f) d->y = fy - 0.8f;
    d->pitch += (clampf(atanf(slope) / RAD, -26.0f, 26.0f) * 0.6f - d->pitch) * fminf(1.0f, dt * 6.0f);
    if (now - d->stuck_ms > 1300u) { if (pace > 12.0f && len2(d->x - d->stuck_x, d->z - d->stuck_z) < 2.2f) { d->side = -d->side; d->want = d->yaw + 125.0f * (float)d->side; d->look_ms = now + 550u; if (charging) act(d, RAPTOR_PEEL, now); } d->stuck_ms = now; d->stuck_x = d->x; d->stuck_z = d->z; }

    /* at you */
    if (charging && q->there) {
        float over = q->y - d->y;
        if (m > (float)raptor_leap_min_u() && m < (float)raptor_leap_max_u() && fabsf(aim) < 42.0f && over < 7.5f && over > -9.0f && d->v > 24.0f) {
            float T = (float)raptor_leap_ms((int)m) * 0.001f, ex = q->x + h->vx * 62.5f * T * 0.85f - d->x, ez = q->z + h->vz * 62.5f * T * 0.85f - d->z, l = len2(ex, ez), v = (l - 5.6f) / T;
            int shut = ahead(city, d, bearing(ex, ez), fmaxf(l - 3.0f, 2.0f), &at, NULL);
            if (v < 74.0f && v > 8.0f && shut != 2 && shut != 3) { d->leaps++; d->bitten = 0; d->yaw = bearing(ex, ez); springs(d, RAPTOR_LEAP, ex / l * v, ez / l * v, 0.5f * g * T + clampf(over, -4.0f, 7.0f) / T, RAPTOR_CLIP_KICK, now); d->t = 0.36f; return; }
        }
        if (m < cu(raptor_bite_cu()) && fabsf(aim) < 75.0f && fabsf(over) < 6.0f) { d->tears = raptor_tears((int)(h32(now ^ (unsigned)d->slot * 31u) % 100u)); d->done = 0; move(d, RAPTOR_TEARS, now); clip(d, RAPTOR_CLIP_SNAP); d->t = 0.12f; return; }
    }
    if (d->act == RAPTOR_PREY && far_ > 10.0f && far_ < 24.0f && d->v > 24.0f && fabsf(err) < 25.0f && now - d->act_ms > 500u) {      /* at somebody else */
        float T = (float)raptor_leap_ms((int)far_) * 0.001f, v = (far_ - 2.5f) / T;
        if (ahead(city, d, d->want, fmaxf(far_ - 3.0f, 2.0f), &at, NULL) == 0) { d->leaps++; d->bitten = 1; d->other_ms = now; d->act_ms = now + 900u; springs(d, RAPTOR_LEAP, (tx - d->x) / far_ * v, (tz - d->z) / far_ * v, 0.5f * g * T, RAPTOR_CLIP_KICK, now); d->t = 0.36f; return; }
    }
    /* your sights are on it */
    if (q->there && d->act < RAPTOR_ROAM && !h->in_vehicle && until(d->dodge_ms, now) <= 0 && m > 11.0f && m < 95.0f && h->current_weapon != WPN_KNIFE && h->current_weapon != WPN_KATANA && h->current_weapon != WPN_HAMMER) {
        float hy = h->yaw * RAD, hp = h->pitch * RAD, lx = -sinf(hy) * cosf(hp), ly = sinf(hp), lz = -cosf(hy) * cosf(hp), ex = d->x - h->x, ey = d->y + 3.0f - (h->y + 2.6f), ez = d->z - h->z, l = sqrtf(ex * ex + ey * ey + ez * ez) + 0.01f;
        float c = (lx * ex + ly * ey + lz * ez) / l;
        if (c > cosf((float)raptor_dodge_cdeg() * 0.01f * RAD)) {
            d->dodge_ms = now + (unsigned)raptor_dodge_ms(d->n); unsigned v = h32(now ^ (unsigned)d->slot * 131u);
            if ((int)(v % 100u) < raptor_dodge_pct()) {
                float sd = v & 256u ? 1.0f : -1.0f, px = ez / l * sd, pz = -ex / l * sd, w = (float)raptor_dodge_us(), keep = d->v * 0.8f; if (ahead(city, d, bearing(px, pz), 9.0f, &at, NULL) >= 2) { px = -px; pz = -pz; }
                d->dodges++; springs(d, RAPTOR_HOP, px * w + sinf(d->yaw * RAD) * keep, pz * w + cosf(d->yaw * RAD) * keep, 11.0f, RAPTOR_CLIP_HOP, now); d->t = 0.12f; return;
            }
        } 
    }
}
/* which clip, and on through it */
static void shows(BigoRaptor *d, const Prey *q, float dt, unsigned now) {
    const float S = bigo_raptor_scale(); float rate = 1.0f, was = d->t; int calling = d->call_ms && now - d->call_ms < 900u;
    if (d->state == BIGO_RAPTOR_DEAD) { clip(d, RAPTOR_CLIP_DEATH); d->swing = 1.0f; }
    else if (d->move == RAPTOR_FEET) {
        if (d->eats) { clip(d, RAPTOR_CLIP_SNAP); rate = 0.8f; }
        else if (d->v < 1.0f) clip(d, calling ? RAPTOR_CLIP_CALL : d->act == RAPTOR_STALK && ((now / 5000u + (unsigned)d->slot) % 3u) == 0u ? RAPTOR_CLIP_LOOK_BACK : RAPTOR_CLIP_IDLE);
        else if (d->act == RAPTOR_STALK && d->v < 11.0f) { clip(d, RAPTOR_CLIP_SNEAK); rate = d->v / (0.28f * S); }
        else if (d->v < 7.5f) { clip(d, d->act == RAPTOR_BAIT ? RAPTOR_CLIP_SNEAK_UP : RAPTOR_CLIP_WALK); rate = d->v / (0.30f * S); }
        else { clip(d, RAPTOR_CLIP_RUN); rate = 0.85f + d->v / 62.0f * 1.75f; }
        if (rate > 2.7f) rate = 2.7f;
        d->swing += (1.0f + (d->clip == RAPTOR_CLIP_RUN ? 0.55f * clampf(d->v / 62.0f, 0, 1.1f) : 0.0f) - d->swing) * fminf(1.0f, dt * 8.0f);
    } else { d->swing += (1.0f - d->swing) * fminf(1.0f, dt * 10.0f); rate = d->move == RAPTOR_TEARS ? 1.55f : d->move == RAPTOR_CLIMBS ? 1.7f : d->move == RAPTOR_LEAP ? 1.5f : 1.25f; d->lean *= 1.0f - fminf(1.0f, dt * 6.0f); }
    float long_ = (float)raptor_clip_ms(d->clip) * 0.001f; d->t += dt * rate; d->mix = fminf(1.0f, d->mix + dt / 0.13f);
    int loops = d->clip == RAPTOR_CLIP_IDLE || d->clip == RAPTOR_CLIP_WALK || d->clip == RAPTOR_CLIP_RUN || d->clip == RAPTOR_CLIP_CLIMB || d->clip == RAPTOR_CLIP_SNEAK || d->clip == RAPTOR_CLIP_SNEAK_UP || d->clip == RAPTOR_CLIP_LOOK_BACK || d->clip == RAPTOR_CLIP_CALL || (d->eats && d->clip == RAPTOR_CLIP_SNAP);
    if (d->move == RAPTOR_FEET && (d->clip == RAPTOR_CLIP_RUN || d->clip == RAPTOR_CLIP_WALK || d->clip == RAPTOR_CLIP_SNEAK) && ((int)(was / long_ * 2.0f) != (int)(d->t / long_ * 2.0f))) d->steps++;
    if (loops) { while (d->t >= long_) d->t -= long_; } else if (d->t > long_ - 0.034f) d->t = long_ - 0.034f;
    d->phase = d->t / long_ * 360.0f;
    float dx = q->x - d->x, dz = q->z - d->z, m = len2(dx, dz), aim = wrap(bearing(dx, dz) - d->yaw), look = d->state == BIGO_RAPTOR_LIVE && q->there && fabsf(aim) < 130.0f && d->act != RAPTOR_FLEE ? clampf(aim, -62, 62) : 0.0f, nod = look != 0.0f ? clampf(atan2f(q->y - d->y, m > 1 ? m : 1) / RAD, -25, 45) : 0.0f, k = fminf(1.0f, dt * 9.0f);
    if (d->move != RAPTOR_FEET && d->move != RAPTOR_HOP) look = nod = 0; if (d->clip == RAPTOR_CLIP_LOOK_BACK) look = nod = 0; if (d->eats) { look = 0; nod = -70.0f; } else if (d->act == RAPTOR_ROAM && m > 60.0f) look = nod = 0;
    d->look += (look - d->look) * k; d->nod += (nod - d->nod) * k;
}

/* ---- every frame ------------------------------------------------------------------------------------------------------------------------------------ */
static void come(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now) {
    BigoRaptors *h = &r->raptors; PlayerState *me = &s->players[0]; float x, z; int alive = bigo_raptors_alive(h);
    if (!g_feel) return;                                                  /* nobody has told them what the world is */
    if (!h->loose && r->duck.killed > 0 && r->duck.state == BIGO_DUCK_GONE) { h->loose = 1; h->next_ms = now + (unsigned)raptor_first_ms(); }
    if (!h->loose && !r->story.on) return;
    if (!h->next_ms) h->next_ms = now + (unsigned)(!h->loose ? raptor_roam_first_ms() : r->story.on ? raptor_gap_ms(h->packs, 1) / 3 : raptor_first_ms());      /* (STORY: they were loose when you went to bed) */
    if (h->on && !alive && !h->due) {      /* that was the last of them */
        h->on = 0; h->next_ms = now + (unsigned)(!h->loose ? raptor_roam_gap_ms() : h->escaped ? raptor_soon_ms() : raptor_gap_ms(h->packs, r->story.on));
        if (!h->escaped && h->fell == h->size && h->by_you) bigo_run_toast(r, now, "THE PACK IS DEAD");
        h->escaped = 0;
    }
    if (!alive && !h->due && until(h->next_ms, now) <= 0 && me->state != STATE_DEAD && !bigo_duck_fighting(&r->duck) && !bigo_rig_fighting(&r->rig) && !r->isles.at && !(r->story.on && r->story.at == BIGO_AT_BED)) {
        h->roam = !h->loose; int n = h->roam ? raptor_roam_pack(h->roams) : raptor_pack(h->packs, r->story.on), most = raptor_most(); h->due = h->size = n > most ? most : n > BIGO_RAPTORS_MAX ? BIGO_RAPTORS_MAX : n; if (h->roam) h->roams++; else h->packs++; h->on = 1; h->fell = h->by_you = 0; h->came_ms = now; h->phase = RAPTORS_NONE;
        h->come_deg = (me->yaw + 180.0f) + 90.0f + (float)(h32(r->seed ^ now) % 180u);      /* from behind you, or from a side */
        if (h->roam) { h->come_deg = me->yaw + 180.0f + (h->roams & 1 ? 55.0f : -55.0f); if (h->roams == 1) bigo_run_toast(r, now, "SOMETHING FAST IS IN THE CITY"); }      /* these you are meant to see */
        else bigo_run_toast(r, now, h->packs == 1 ? "ONE OF HIS EGGS WAS NOT A DRAGON" : "A PACK IS HUNTING YOU");
    }
    if (h->due > 0 && bigo_raptors_alive(h) < raptor_most()) {
        if (corner(s, city, r->seed ^ now ^ (unsigned)h->due * 77u, h->come_deg + ((float)h->due - 0.5f * (float)h->size) * 22.0f, (float)raptor_come_u(), &x, &z) && put_down(r, s, city, x, z, bearing(me->x - x, me->z - z), now)) h->due--;
        else if (now - h->came_ms > 5000u) h->due = 0;      /* nowhere to come from: these are all */
    }
}
void bigo_raptors_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now, float dt) {
    BigoRaptors *h = &r->raptors; PlayerState *me = &s->players[0]; Prey q; memset(&q, 0, sizeof q);
    if (dt > 0.1f) dt = 0.1f;
    come(r, s, city, now);
    q.x = me->x; q.y = me->y; q.z = me->z; q.look = me->yaw + 180.0f; q.there = me->state != STATE_DEAD && me->health > 0;
    if (me->in_vehicle && me->vx * me->vx + me->vz * me->vz > 0.04f) q.look = bearing(me->vx, me->vz);
    q.wet = city && city->built && (r->sea.swims || (me->in_vehicle && me->vehicle_type == VEH_BUGGY && !bigo_sea_dry(city, me->x, me->z)));
    if (me->cover.on) { q.cover = 1; q.open = bearing(me->cover.nx, me->cover.nz); }
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {
        BigoRaptor *d = &h->one[k]; if (d->state != BIGO_RAPTOR_LIVE) continue;
        PlayerState *p = &s->players[d->slot];
        if (!p->active || witness_ai_role_for_player(d->slot) != WITNESS_AI_ROLE_RAPTOR) { d->slot = 0; d->state = BIGO_RAPTOR_NONE; continue; }      /* a reset */
        hits(r, s, d, now);
        if (p->health <= 0 || p->state == STATE_DEAD) falls(r, s, city, d, now);
    }
    pack(r, s, city, &q, now);
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {
        BigoRaptor *d = &h->one[k];
        if (d->state == BIGO_RAPTOR_LIVE) {
            float m = len2(d->x - me->x, d->z - me->z), step = dt;
            if (d->act == RAPTOR_FLEE && m > (float)raptor_gone_u()) { h->escaped = 1; go(d, s); continue; }
            if (d->act == RAPTOR_ROAM && h->leaving && m > (float)raptor_gone_u()) { go(d, s); continue; }
            if (m > (float)raptor_far_u() || d->y < -400.0f) { go(d, s); continue; }
            if (r->freeze_until_ms && until(r->freeze_until_ms, now) > 0 && r->frozen[d->slot]) continue;
            if (until(r->z_chill_ms[d->slot], now) > 0 || until(r->z_frost_ms[d->slot], now) > 0) step *= (float)raptor_cold_pct() * 0.01f;
            for (float left_ = step; left_ > 1e-5f && d->state == BIGO_RAPTOR_LIVE; left_ -= 0.017f) runs(r, s, city, d, &q, left_ < 0.017f ? left_ : 0.017f, now);
            shows(d, &q, step, now); others(r, s, d, now);
            if (until(d->snarl_ms, now) <= 0) { d->snarl_ms = now + 2200u + h32(now ^ (unsigned)d->slot) % 3400u; if (d->act != RAPTOR_STALK) d->snarls++; }
            put_slot(d, s);
        } else if (d->state == BIGO_RAPTOR_DEAD) {
            if (now - d->dead_ms > (unsigned)raptor_dead_ms()) { d->state = BIGO_RAPTOR_NONE; continue; }
            float x0 = d->x, z0 = d->z; d->v *= 1.0f - fminf(1.0f, dt * 3.2f); d->x += sinf(d->yaw * RAD) * d->v * dt; d->z += cosf(d->yaw * RAD) * d->v * dt; walls(d, city, x0, z0);
            float fy = floor_at(city, d->x, d->y, d->z); d->vy -= (float)raptor_gravity() * dt; d->y += d->vy * dt; if (d->y <= fy) { d->y = fy; d->vy = 0; }
            d->pitch *= 1.0f - fminf(1.0f, dt * 5.0f); d->lean = 0; shows(d, &q, dt, now);
        }
    }
}
/* somebody's car is about to have it (not yours): over the bonnet it goes. 1: it is one of them */
int bigo_raptor_over(BigoRun *r, int slot, unsigned now) {
    BigoRaptor *d = bigo_raptor_of(&r->raptors, slot); if (!d) return 0;
    if (d->move == RAPTOR_FEET) { float v = d->v < 26.0f ? 26.0f : d->v; d->vaults++; springs(d, RAPTOR_AIR, sinf(d->yaw * RAD) * v, cosf(d->yaw * RAD) * v, sqrtf(2.0f * (float)raptor_gravity() * 5.4f), RAPTOR_CLIP_JUMP, now); d->t = 0.45f; }
    return 1;
}
/* you, with one of them on you: how much of your stride is left */
float bigo_raptor_grip(const BigoRun *r, unsigned now) { return r->raptors.grip_ms && until(r->raptors.grip_ms, now) > 0 ? (float)raptor_grip_pct() * 0.01f : 1.0f; }
void bigo_raptors_clear(BigoRun *r, ServerState *s) { for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (r->raptors.one[k].state) go(&r->raptors.one[k], s); r->raptors.due = 0; r->raptors.on = 0; r->raptors.grip_ms = 0; r->raptors.phase = RAPTORS_NONE; }
int bigo_raptor_debug(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, unsigned now) { if (!r->raptors.packs) r->raptors.packs = 1; r->raptors.size = bigo_raptors_alive(&r->raptors) + 1; return put_down(r, s, city, x, z, yaw, now); }
