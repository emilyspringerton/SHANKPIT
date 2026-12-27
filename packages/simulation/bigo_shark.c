/* bigo_shark.c -- see bigo_shark.h. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "bigo_rivals.h"
#include "bigo_feel.h"
#include "../world/bigo_isles.h"
#include "../common/shared_movement.h"

#include <stdio.h>
#include <string.h>

BIGO_FEEL(g_feel)
void bigo_sharks_feel(BigoFeelFn fn) { g_feel = fn; }

/* PARENA, generated into bigo_shark_rules.c */
int shark_scale_cu(void); int shark_clip_ms(int); int shark_most(void); int shark_guards(void); int shark_with(int nth); int shark_breath_ms(void); int shark_tired_ms(void); int shark_tired_pct(void); int shark_hp(int n, int sea); int shark_xp(void); int shark_flow(void); int shark_cash(void);
int shark_pace(int act, int left, int blood); int shark_accel(void); int shark_turn(int speed); int shark_gravity(void); int shark_vault_cu(void); int shark_climb_over_cu(void); int shark_climb_us(void);
int shark_see_u(void); int shark_lose_u(void); int shark_far_u(void); int shark_heel_u(void); int shark_blood_pct(void);
int shark_move(int m, int off, int over, int roll, int kick); int shark_bite_run_u(void); int shark_lunge_u(void); int shark_claw_step_u(void); int shark_bite_dmg(void); int shark_claw_dmg(void); int shark_kick_dmg(int m); int shark_kick_ms(int m, int higher); int shark_kick_gap_ms(int wild); int shark_kick_lead_pct(int roll);
int shark_other_bite(void); int shark_rest_ms(int n, int wild); int shark_prowl_u(int n); int shark_again_pct(int wild, int hp_pct);
int shark_part_pct(int part); int shark_reel_at(void); int shark_reel_window_ms(void); int shark_reel_ms(void); int shark_reel_gap_ms(void); int shark_cold_pct(void); int shark_dead_ms(void);
int shark_sea_first_ms(int story); int shark_sea_gap_ms(int story, int dead); int shark_sea_come_u(void); int shark_sea_circle_u(int ms, int lasts); int shark_sea_circle_ms(int n); int shark_sea_dive_ms(void); int shark_sea_dive_cu(void);
int shark_sea_bite(void); int shark_sea_lose_ms(void); int shark_swim_cu(void); int shark_swim_pace(int act); int shark_swim_turn(void); int shark_beach_u(void); int shark_boat_slow_pct(void); int shark_ram(void);
int water_boat_top_mu(void);
int crater_sharks(void); int crater_keeper_hp(void); int crater_keeper_cash(void); int crater_come_u(void); int crater_gone_u(void); int crater_ring_u(void);

#define WIDE 1.5f          /* half of it across, for walls */
#define TALL 7.0f
#define CHEST 2.4f         /* how high it feels for what is ahead */
#define HIP 0.92f          /* metres of the model */
#define FIN 1.3f           /* the middle of it lies so far under the surface when its fin shows */
#define SECS(d) ((float)shark_clip_ms((d)->clip) * 0.001f)

float bigo_shark_scale(void) { return cu(shark_scale_cu()); }
int bigo_sharks_alive(const BigoSharks *h) { int n = 0; for (int k = 0; k < BIGO_SHARKS_MAX; k++) n += h->one[k].state == BIGO_SHARK_LIVE; return n; }
BigoShark *bigo_shark_of(BigoSharks *h, int slot) { for (int k = 0; k < BIGO_SHARKS_MAX; k++) if (slot > 0 && h->one[k].state == BIGO_SHARK_LIVE && h->one[k].slot == slot) return &h->one[k]; return NULL; }

/* ---- the world, by feel --------------------------------------------------------------------------------------------------------------------- */
static float top_at(const BigoRun *r, const BigoCity *c, float x, float z) { return c && c->built && r->sea.on ? bigo_sea_y(&r->sea, c, x, z) : -1e9f; }
/* how much water there is at (x, z); 0 = none */
static float deep_at(const BigoRun *r, const BigoCity *c, float x, float z) { float t = top_at(r, c, x, z); if (t < -1e8f) return 0.0f; t -= bigo_city_ground_y(c, x, z); return t > 0 ? t : 0.0f; }
/* what it stands on: in the water the bed, whatever a ray says (a level's flat ground plane lies about where the sea does); a pier is a pier */
static float stand_at(const BigoRun *r, const BigoCity *c, float x, float y, float z) {
    float f = floor_at(c, x, y, z), t = top_at(r, c, x, z), g; if (t < -1e8f || f > t + 0.8f) return f;
    g = bigo_city_ground_y(c, x, z); return f > g ? g : f;
}
/* that way, so far: 0 free, 1 something it goes over, 2 a wall. at: how far; n: its face */
static int ahead(const BigoShark *d, float deg, float m, float *at, float n[3]) {
    float dx = sinf(deg * RAD), dz = cosf(deg * RAD), q[3], up;
    if (!ray(d->x, d->y + CHEST, d->z, dx, 0, dz, m, at, n ? n : q) || fabsf((n ? n : q)[1]) > 0.45f) return 0;
    float over = cu(shark_vault_cu()), a = at ? *at : m;
    if (ray(d->x, d->y + over, d->z, dx, 0, dz, a + 7.0f, &up, NULL)) return 2;
    return 1;
}

/* ---- its shape, for a shot -------------------------------------------------------------------------------------------------------------------- */
/* f ahead of its hips, u over its feet, s to its left, metres of the model; as it is pitched, and as it lies in the water */
static void on(const BigoShark *d, float f, float u, float s, float p[3]) {
    float S = bigo_shark_scale(), a = d->yaw * RAD, b = (d->pitch - 90.0f * d->prone) * RAD, h = u - HIP, x = (f * cosf(b) - h * sinf(b)) * S, y = (f * sinf(b) + h * cosf(b)) * S; s *= S;
    p[0] = d->x + sinf(a) * x + cosf(a) * s; p[1] = d->y + HIP * S + y; p[2] = d->z + cosf(a) * x - sinf(a) * s;
}
/* where its head is in this clip: ahead of the hips, and over the feet */
static void head(const BigoShark *d, float *f, float *u) {
    *f = 0.20f; *u = 1.80f; if (d->prone > 0.5f) return;
    if (d->clip == SHARK_CLIP_RUN || d->clip == SHARK_CLIP_SNEAK) { *f = 0.40f; *u = 1.70f; }
    else if (d->clip == SHARK_CLIP_BITE) { float k = d->t < 0.26f ? 0.0f : d->t < 0.40f ? (d->t - 0.26f) / 0.14f : d->t < 0.66f ? 1.0f : clampf((1.0f - d->t) / 0.34f, 0, 1); *f += 0.70f * k; *u -= 0.72f * k; }      /* (and it bends down to you: bigo_shark_draw.c) */
    else if (d->clip == SHARK_CLIP_CLAWS) { *f = 0.46f; *u = 1.66f; }
    else if (d->clip == SHARK_CLIP_KICK) { int low = d->t < 0.34f || d->t > 0.92f; *f = low ? 0.46f : -0.05f; *u = low ? 1.52f : 1.95f; }
    else if (d->clip == SHARK_CLIP_CLIMB) { *f = 0.12f; *u = 1.95f; }
    else if (d->clip == SHARK_CLIP_FLIP) { *f = 0.0f; *u = 1.45f; }
}
int bigo_shark_ray(const BigoShark *d, float ox, float oy, float oz, float dx, float dy, float dz, float most, float *dist) {
    if (d->state != BIGO_SHARK_LIVE) return 0;
    const float o[3] = { ox, oy, oz }, r[3] = { dx, dy, dz }, S = bigo_shark_scale(); float a[3], b[3], at = most, mx = d->x - ox, my = d->y + 4.0f - oy, mz = d->z - oz, along = mx * dx + my * dy + mz * dz, f, u; int hit = 0;
    if (along < -8.0f || mx * mx + my * my + mz * mz - along * along > 110.0f) return 0;      /* nowhere near */
    head(d, &f, &u);
    on(d, 0.0f, 0.90f, 0, a); on(d, f * 0.55f, u - 0.42f, 0, b); if (bar(a, b, 0.23f * S, o, r, &at)) hit = 1;
    on(d, f * 0.4f - 0.13f, u - 0.62f, 0, a); on(d, f - 0.32f, u - 0.10f, 0, b); if (bar(a, b, 0.15f * S, o, r, &at)) hit = 6;       /* the fin and what it stands on */
    on(d, f - 0.04f, u - 0.02f, 0, a); on(d, f + 0.24f, u - 0.02f, 0, b); if (bar(a, b, 0.14f * S, o, r, &at)) hit = 2;
    on(d, -0.18f, 0.84f, 0, a); on(d, -0.98f, 0.74f, 0, b); if (d->prone < 0.5f && bar(a, b, 0.08f * S, o, r, &at)) hit = 5;
    for (int s = -1; s <= 1; s += 2) {
        float w = (float)s;
        on(d, 0, 0.80f, 0.13f * w, a); on(d, 0, 0.06f, 0.15f * w, b); if (bar(a, b, 0.09f * S, o, r, &at)) hit = 4;
        on(d, f * 0.5f, u - 0.40f, 0.30f * w, a); on(d, f * 0.5f + 0.06f, u - 0.88f, 0.42f * w, b); if (bar(a, b, 0.08f * S, o, r, &at)) hit = 4;
        on(d, f - 0.17f, u - 0.13f, 0.155f * w, a); on(d, f - 0.14f, u + 0.01f, 0.155f * w, b); if (bar(a, b, 0.095f * S, o, r, &at)) hit = 3;
    }
    if (hit == 1 && d->prone < 0.5f && sinf(d->yaw * RAD) * dx + cosf(d->yaw * RAD) * dz > 0.45f) hit = 6;      /* from behind */
    if (hit && dist) *dist = at;
    return hit;
}

/* ---- coming and going ------------------------------------------------------------------------------------------------------------------------- */
static void put_slot(const BigoShark *d, ServerState *s) {
    PlayerState *p = &s->players[d->slot];
    p->x = d->x; p->y = d->y; p->z = d->z; p->yaw = d->yaw; p->pitch = 0; p->vx = p->vy = p->vz = 0; p->in_fwd = p->in_strafe = 0; p->on_ground = 1; p->body_scale = -1.0f;
}
static void clip(BigoShark *d, int c) { if (d->clip == c) return; d->was_clip = d->clip; d->was_phase = d->phase; d->mix = 0.0f; d->clip = c; d->t = 0.0f; }
static void act(BigoShark *d, int to, unsigned now) { if (d->act == to) return; d->act = to; d->act_ms = now; d->look_ms = 0; }
static void move(BigoShark *d, int to, unsigned now) { d->move = to; d->move_ms = now; d->done = 0; if (to != SHARK_KICKS && to != SHARK_AIR) d->ring_ms = d->land_ms = 0; }
static void go(BigoShark *d, ServerState *s) { if (d->slot) witness_ai_despawn_body(s, d->slot); d->slot = 0; d->state = BIGO_SHARK_NONE; }
static void roars(BigoShark *d, unsigned now) { if (d->roar_ms && now - d->roar_ms < 1800u) return; d->roar_ms = now ? now : 1u; d->roars++; }

static BigoShark *put_down(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, int sea, int seat, unsigned now) {
    BigoSharks *h = &r->sharks; BigoShark *d = NULL;
    for (int pass = 0; pass < 2 && !d; pass++) for (int k = 0; k < BIGO_SHARKS_MAX && !d; k++) if (h->one[k].state == (pass ? BIGO_SHARK_DEAD : BIGO_SHARK_NONE)) d = &h->one[k];
    if (!d) return NULL;
    float y = sea ? top_at(r, city, x, z) - 9.0f - HIP * bigo_shark_scale() : floor_at(city, x, city && city->built ? bigo_city_ground_y(city, x, z) + 1.0f : s->players[0].y, z);
    int slot = witness_ai_spawn_shark(s, x, y, z); if (slot <= 0) return NULL;
    memset(d, 0, sizeof *d);
    unsigned v = h32(r->seed ^ now ^ (unsigned)slot * 977u); int n = h->came - h->sea_came;
    d->state = BIGO_SHARK_LIVE; d->slot = slot; d->x = x; d->y = y; d->z = z; d->yaw = d->want = yaw; d->side = v & 1u ? 1 : -1; d->mix = d->swing = 1.0f; d->n = n > 0 ? n : 0; d->sea = sea; d->seat = seat;
    d->act_ms = d->move_ms = d->stuck_ms = d->came_ms = now; d->stuck_x = x; d->stuck_z = z; d->kick_ms = now + 1800u; d->snarl_ms = now + 2500u + v % 3000u; d->wet_x = x; d->wet_z = z; d->dry_ms = now;
    if (sea) { d->act = SHARK_COMES; d->move = SHARK_SWIMS; d->prone = 1.0f; d->under = 9.0f; d->v = 40.0f; }
    if (seat) d->maker_born = r->rivals[seat - 1].born_ms;
    PlayerState *p = &s->players[slot]; p->health = p->health_max = d->hp = d->max_hp = d->last_hp = shark_hp(d->n, sea); p->shield = 0;
    h->came++; h->sea_came += sea;
    put_slot(d, s);
    return d;
}
static BigoRival *maker(BigoRun *r, const ServerState *s, const BigoShark *d) {
    if (!d->seat) return NULL;
    BigoRival *v = &r->rivals[d->seat - 1]; const PlayerState *p = &s->players[v->slot > 0 ? v->slot : 0];
    return v->slot > 0 && !v->dead_ms && v->born_ms == d->maker_born && p->active && p->state != STATE_DEAD && p->health > 0 ? v : NULL;
}
static void falls(BigoRun *r, ServerState *s, BigoShark *d, unsigned now) {
    BigoSharks *h = &r->sharks; int yours = !witness_ai_killed_by_ai(d->slot) && !r->cars.not_yours[d->slot], wet = d->move == SHARK_SWIMS;
    if (!wet) for (int k = 0; k < 4; k++) bigo_run_lump(r, s, 2, 0, d->x + (float)(k * 2 - 3), d->y, d->z + (float)((k & 1) * 3 - 1), now);
    bigo_run_fx(r, BIGO_FX_SPLAT, d->x, wet ? d->y + HIP * bigo_shark_scale() : d->y + 0.5f, d->z, 4.6f, 0, 0, 4.0f, now, 900u);
    if (yours) { r->kills++; bigo_run_pay(r, shark_xp(), shark_flow()); if (r->story.on) bigo_story_earn(r, shark_cash(), now); }
    h->killed++; h->lived_s += (int)(now - d->came_ms) / 1000; if (d->sea) h->next_ms = now + (unsigned)shark_sea_gap_ms(r->story.on, 1);
    bigo_run_toast(r, now, "THE SHARK IS DEAD");
    witness_ai_despawn_body(s, d->slot); d->slot = 0; d->state = BIGO_SHARK_DEAD; d->dead_ms = now ? now : 1u; d->hp = 0; d->ring_ms = d->land_ms = 0; clip(d, wet ? SHARK_CLIP_IDLE : SHARK_CLIP_DEATH); if (!wet) d->move = SHARK_FEET;
}

/* ---- what is done to it --------------------------------------------------------------------------------------------------------------------------- */
static void hits(BigoRun *r, ServerState *s, BigoShark *d, unsigned now) {
    PlayerState *p = &s->players[d->slot]; const PlayerState *h = &s->players[0]; int part = d->hit_part, took = d->last_hp - p->health; d->hit_part = 0;
    int thrown = p->vx * p->vx + p->vz * p->vz > 0.0004f || p->vy > 0.05f; float tx = p->vx, tz = p->vz;
    if (took <= 0 && !thrown) { d->last_hp = p->health; return; }
    int real = 0;
    if (took > 0) {
        real = took * shark_part_pct(part) / 100; if (real < 1) real = 1;
        p->health = d->last_hp - real; if (p->health > 0) p->state = STATE_ALIVE;
        d->hp = d->last_hp = p->health; d->hurt_ms = now ? now : 1u; d->hurts++; d->soft += part == 3;
        if (now - d->hot_ms > (unsigned)shark_reel_window_ms()) { d->hot = 0; d->hot_ms = now; }
        d->hot += real;
        if (d->act == SHARK_HEEL && !witness_ai_killed_by_ai(d->slot) && len2(d->x - h->x, d->z - h->z) < 150.0f) { act(d, SHARK_CHARGE, now); roars(d, now); }      /* that hurt: it comes */
    }
    if (d->hp <= 0 || (d->hot < shark_reel_at() && !(thrown && took > 40)) || until(d->reel_ms, now) > 0) return;
    d->reel_ms = now + (unsigned)shark_reel_gap_ms(); d->hot = 0; d->reels++;
    if (d->move == SHARK_SWIMS) { act(d, SHARK_OFF, now); return; }
    if (d->move == SHARK_CLIMBS) { move(d, SHARK_AIR, now); d->fx = d->wall_nx; d->fz = d->wall_nz; d->v = 14.0f; d->vy = 2.0f; clip(d, SHARK_CLIP_JUMP); d->t = 0.5f; return; }
    float dx = d->x - h->x, dz = d->z - h->z, l = len2(dx, dz) + 0.01f; if (len2(tx, tz) > 0.02f) { dx = tx; dz = tz; l = len2(dx, dz); }
    move(d, SHARK_REELS, now); d->fx = dx / l; d->fz = dz / l; d->v = 20.0f; d->vy = 8.0f; d->pitch = 0; clip(d, SHARK_CLIP_HOP);
}

/* ---- its teeth ------------------------------------------------------------------------------------------------------------------------------------ */
typedef struct { float x, y, z, look; int there, wet, boat, blood; float open; int cover; } Prey;      /* you. wet: you swim; boat: 1 + the one you are in */
static void hurt(BigoRun *r, ServerState *s, const BigoShark *d, int amount, float shove, unsigned now) {
    PlayerState *h = &s->players[0]; float dx = h->x - d->x, dz = h->z - d->z, l = len2(dx, dz) + 0.01f;
    if (r->will_until_ms && until(r->will_until_ms, now) > 0) return;
    if (h->in_vehicle) amount = (amount + 1) / 2;
    r->sharks.cost += amount; witness_ai_hurt_hero(s, amount, dx, dz, now); r->shark_hit_ms = now ? now : 1u;
    if (!h->in_vehicle) { h->vx += dx / l * shove; h->vz += dz / l * shove; }
}
static int near_mouth(const BigoShark *d, const PlayerState *h, float reach) {
    float f, u, p[3]; head(d, &f, &u); on(d, f + 0.22f, u - 0.05f, 0, p); float dx = h->x - p[0], dz = h->z - p[2], y0 = h->y, y1 = h->y + (h->in_vehicle ? 5.0f : 5.2f), dy = p[1] < y0 ? y0 - p[1] : p[1] > y1 ? p[1] - y1 : 0.0f;
    return h->state != STATE_DEAD && h->health > 0 && dx * dx + dz * dz + dy * dy < reach * reach;
}
/* the wheels you are in: they are thrown about, and it costs them */
static void shoves(ServerState *s, float dx, float dz, float how, int hull) {
    PlayerState *h = &s->players[0]; if (!h->in_vehicle) return;
    for (int k = 0; k < MAX_BUGGIES; k++) { BuggyState *b = &s->buggies[k]; if (b->active && b->occupant_player_id == 0) { float l = len2(dx, dz) + 0.01f; b->vx += dx / l * how; b->vz += dz / l * how; b->health -= hull; b->roll += (dx * cosf(b->yaw * RAD) - dz * sinf(b->yaw * RAD) > 0 ? 9.0f : -9.0f); return; } }
}
/* where it comes down, everybody round that spot */
static void slam(BigoRun *r, ServerState *s, BigoShark *d, unsigned now) {
    PlayerState *h = &s->players[0]; float m = len2(h->x - d->x, h->z - d->z); int took = h->state != STATE_DEAD && fabsf(h->y - d->y) < 4.5f ? shark_kick_dmg((int)(m * 100.0f) - (h->in_vehicle ? 150 : 0)) : 0;
    d->slams++; bigo_run_fx(r, BIGO_FX_SLAM, d->x, d->y, d->z, 1.1f, 0, 0, 7.0f, now, 520u);
    if (took > 0) { hurt(r, s, d, took, 0.75f, now); shoves(s, h->x - d->x, h->z - d->z, 0.45f, 50); if (!h->in_vehicle) h->vy += 0.35f; }
    for (int k = 0; k < BIGO_CLONES_MAX; k++) { BigoClone *c = &r->clones[k]; if (c->active && len2(c->x - d->x, c->z - d->z) < 6.5f && fabsf(c->y - d->y) < 5.0f) c->hp -= shark_other_bite(); }
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i]; if (!p->active || i == d->slot || p->state == STATE_DEAD || p->in_vehicle || len2(p->x - d->x, p->z - d->z) > 6.5f || fabsf(p->y - d->y) > 5.0f) continue;
        int kind = bigo_run_target_kind(s, i); if (kind == 1 || kind == 3 || kind == 4) witness_ai_npc_hit(s, i, shark_other_bite(), p->x - d->x, p->z - d->z, now);
    }
}
/* whoever else is in the way. His own, while he lives, it leaves alone */
static void others(BigoRun *r, ServerState *s, BigoShark *d, unsigned now) {
    if (until(d->other_ms, now) > 0 || d->act == SHARK_HEEL) return;
    float nx = d->x + sinf(d->yaw * RAD) * 3.0f, nz = d->z + cosf(d->yaw * RAD) * 3.0f; d->other_ms = now + 220u;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) { BigoClone *c = &r->clones[k]; if (c->active && len2(c->x - nx, c->z - nz) < 3.8f && fabsf(c->y - d->y) < 5.0f) { c->hp -= shark_other_bite(); d->claws++; d->other_ms = now + 750u; return; } }
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i]; if (!p->active || i == d->slot || p->in_vehicle || p->state == STATE_DEAD) continue;
        float dx = p->x - nx, dz = p->z - nz, m = dx * dx + dz * dz; int kind = m < 900.0f ? bigo_run_target_kind(s, i) : 0;
        if (kind == 3 && m < 900.0f) witness_ai_startle(s, i, d->x, d->z, now);
        if (m < 13.0f && fabsf(p->y - d->y) < 5.0f && (kind == 1 || kind == 3 || kind == 4) && (d->wild || !d->seat || witness_ai_zombie_owner(i) != d->seat)) { witness_ai_npc_hit(s, i, shark_other_bite(), dx, dz, now); d->claws++; d->other_ms = now + 750u; return; }
    }
}

/* ---- on its feet ---------------------------------------------------------------------------------------------------------------------------------- */
/* the way to where it wants to be: straight, if it can; round what it cannot go over */
static int open_way(const void *d, float deg, float m) { float at; return ahead((const BigoShark *)d, deg, m, &at, NULL) < 2; }
static float way(BigoShark *d, const BigoCity *c, float tx, float tz, float ty, unsigned now) {
    float dx = tx - d->x, dz = tz - d->z, m = len2(dx, dz), at;
    if (until(d->look_ms, now) > 0) return d->want;
    d->look_ms = now + 90u;
    float want = bearing(dx, dz), probe = clampf(m, 4.0f, 12.0f); int up = ty > d->y + cu(shark_climb_over_cu());
    if (m > 16.0f && !up && ahead(d, want, clampf(m, 10.0f, 70.0f), &at, NULL) >= 2) by_street((BigoVia *)&d->via, c, d->x, d->y, d->z, tx, tz, now, &want); else d->via.until_ms = 0;
    if (up && m < 30.0f) return want;
    return round_it((BigoHug *)&d->hug, d, open_way, want, probe, d->side, now);
}
static void walls(BigoShark *d) {
    float nx = 0, nz = 0, x = d->x, z = d->z;
    if (witness_ai_push_out(&x, d->y + (d->move == SHARK_SWIMS ? HIP * bigo_shark_scale() - 1.0f : 0.6f), &z, WIDE, d->move == SHARK_SWIMS ? 2.0f : TALL, &nx, &nz)) { d->x = x; d->z = z; float into = sinf(d->yaw * RAD) * nx + cosf(d->yaw * RAD) * nz; if (into < -0.3f && d->move == SHARK_FEET) d->v *= 1.0f + into * 0.25f; }
}
static void clear_of(BigoShark *d, const Prey *q, const PlayerState *h) {      /* not through you */
    float dx = d->x - q->x, dz = d->z - q->z, m = len2(dx, dz), least = 4.4f; if (!q->there || h->in_vehicle || m > least || fabsf(q->y - d->y) > 7.0f) return;
    if (m < 0.05f) { dx = -sinf(d->yaw * RAD); dz = -cosf(d->yaw * RAD); m = 1; }
    d->x = q->x + dx / m * least; d->z = q->z + dz / m * least;
}
static void apart(const BigoSharks *h, BigoShark *d, float dt) {
    for (int k = 0; k < BIGO_SHARKS_MAX; k++) {
        const BigoShark *o = &h->one[k]; float dx = d->x - o->x, dz = d->z - o->z, m = len2(dx, dz); if (o == d || o->state != BIGO_SHARK_LIVE || m > 7.0f || m < 0.01f || fabsf(o->y - d->y) > 5.0f) continue;
        float k_ = (7.0f - m) * 2.4f * dt / m; d->x += dx * k_; d->z += dz * k_;
    }
}
/* into the air: there in T seconds */
static void springs(BigoShark *d, int how, float vx, float vz, float vy, int c, float t, unsigned now) {
    float l = len2(vx, vz); if (d->move != how) { unsigned ring = d->ring_ms, land = d->land_ms; move(d, how, now); if (how == SHARK_KICKS) { d->ring_ms = ring; d->land_ms = land; } }
    d->fx = l > 0.01f ? vx / l : sinf(d->yaw * RAD); d->fz = l > 0.01f ? vz / l : cosf(d->yaw * RAD); d->v = l; d->vy = vy; clip(d, c); d->t = t; d->pitch = 0; d->lean = 0;
}
/* nothing in the way of a jump from here to there that takes T */
static int clear_arc(const BigoShark *d, float x, float y, float z, float T) {
    float g = (float)shark_gravity(), vy = 0.5f * g * T + (y - d->y) / T, px = d->x, py = d->y + 4.0f, pz = d->z, at;
    for (int k = 1; k <= 9; k++) {
        float t = T * (float)k / 10.0f, nx = d->x + (x - d->x) * t / T, ny = d->y + 4.0f + vy * t - 0.5f * g * t * t, nz = d->z + (z - d->z) * t / T, dx = nx - px, dy = ny - py, dz = nz - pz, l = sqrtf(dx * dx + dy * dy + dz * dz);
        if (l > 0.05f && (ray(px, py, pz, dx / l, dy / l, dz / l, l + 1.4f, &at, NULL) || (k > 1 && ray(px, py - 4.6f, pz, dx / l, dy / l, dz / l, k < 9 ? l + 1.0f : l * 0.6f, &at, NULL)))) return 0;      /* its middle, and a little under its feet */
        px = nx; py = ny; pz = nz;
    }
    return 1;
}
static void rests(BigoShark *d, unsigned now) {
    move(d, SHARK_FEET, now); if (d->clip != SHARK_CLIP_KICK && (int)(h32(now * 7u ^ (unsigned)d->slot) % 100u) < shark_again_pct(d->wild || d->sea, d->hp * 100 / (d->max_hp > 0 ? d->max_hp : 1))) { d->think_ms = now; d->v = 0; act(d, SHARK_CHARGE, now); return; }
    act(d, SHARK_PROWL, now); d->act_ms = now; d->rest_ms = now + (unsigned)shark_rest_ms(d->n, d->wild || d->sea); d->attacks++; d->side = h32(now ^ (unsigned)d->slot) & 1u ? 1 : -1; d->v = 4.0f; d->kick_ms = until(d->kick_ms, now) > 0 ? d->kick_ms : now;
}

static void runs(BigoRun *r, ServerState *s, const BigoCity *city, BigoShark *d, const Prey *q, float dt, unsigned now) {
    PlayerState *h = &s->players[0]; float dx = q->x - d->x, dz = q->z - d->z, m = len2(dx, dz), aim = wrap(bearing(dx, dz) - d->yaw), over = q->y - d->y, g = (float)shark_gravity(), n[3], at; int wild = d->wild || d->sea;
    switch (d->move) {
    case SHARK_AIR: case SHARK_LEAPS: case SHARK_REELS: {
        d->x += d->fx * d->v * dt; d->z += d->fz * d->v * dt; d->y += d->vy * dt - 0.5f * g * dt * dt; d->vy -= g * dt; clear_of(d, q, h); walls(d);
        float fy = stand_at(r, city, d->x, d->y, d->z); if (d->y < fy && d->vy > 0 && fy < d->y + 3.0f) d->y = fy;
        if (d->y > fy || d->vy > 0) return;
        d->y = fy; d->vy = 0;
        if (d->move == SHARK_REELS) { d->v *= 1.0f - fminf(1.0f, dt * 7.0f); if (now - d->move_ms < (unsigned)shark_reel_ms()) return; d->v = 0; roars(d, now); }
        if (d->move == SHARK_LEAPS) d->v = 6.0f;
        move(d, SHARK_FEET, now); return;
    }
    case SHARK_CLIMBS: {
        d->y += (float)shark_climb_us() * dt; d->pitch = 0; d->v = 0;
        if (!ray(d->x, d->y + 1.2f, d->z, -d->wall_nx, 0, -d->wall_nz, 5.0f, &at, n)) { d->yaw = bearing(-d->wall_nx, -d->wall_nz); springs(d, SHARK_AIR, -d->wall_nx * 16.0f, -d->wall_nz * 16.0f, 13.0f, SHARK_CLIP_JUMP, 0.45f, now); return; }      /* over the edge */
        d->x += -d->wall_nx * clampf(at - 2.0f, -8.0f * dt, 8.0f * dt); d->z += -d->wall_nz * clampf(at - 2.0f, -8.0f * dt, 8.0f * dt); d->yaw = bearing(-d->wall_nx, -d->wall_nz);
        if (ray(d->x, d->y + 5.0f, d->z, 0, 1, 0, 4.6f, &at, NULL) || now - d->move_ms > 7000u || q->y < d->y - 26.0f) { d->look_ms = now + 900u; d->want = bearing(d->wall_nx, d->wall_nz); springs(d, SHARK_AIR, d->wall_nx * 12.0f, d->wall_nz * 12.0f, 4.0f, SHARK_CLIP_JUMP, 0.45f, now); }
        return;
    }
    case SHARK_BITES: {      /* back, and then all of it at you */
        if (d->t < 0.24f) { d->yaw = wrap(d->yaw + clampf(aim, -260.0f * dt, 260.0f * dt)); d->v = clampf((m - 9.0f) * 6.0f, 0.0f, fminf(d->v, (float)shark_bite_run_u())); d->fx = sinf(d->yaw * RAD); d->fz = cosf(d->yaw * RAD); }
        else if (d->t < 0.46f) { if (!d->hot_v) { float away = fmaxf(0.0f, (h->vx * d->fx + h->vz * d->fz) * 62.5f); d->hot_v = clampf((m - 4.4f) / 0.19f + away, 1.0f, (float)shark_lunge_u()); } d->v = d->hot_v; }      /* as far as it takes, that way and no other */
        else d->v *= 1.0f - fminf(1.0f, dt * 12.0f);
        d->x += d->fx * d->v * dt; d->z += d->fz * d->v * dt; clear_of(d, q, h); walls(d); d->y += (stand_at(r, city, d->x, d->y, d->z) - d->y) * fminf(1.0f, dt * 22.0f);
        if (!d->done && d->t > 0.36f && d->t < 0.62f && q->there && near_mouth(d, h, 3.5f)) { d->done = 1; d->bites++; hurt(r, s, d, shark_bite_dmg(), 0.34f, now); shoves(s, dx, dz, 0.18f, 26); bigo_run_fx(r, BIGO_FX_BITE, q->x, q->y + 3.0f, q->z, 0, 0, 0, 1.6f, now, 260u); }
        if (!d->done && d->t > 0.62f) { d->done = 1; d->claws++; }      /* its jaws, on nothing */
        if (d->t > 0.84f) rests(d, now);
        return;
    }
    case SHARK_CLAWS: {
        if (d->t < 0.62f) d->yaw = wrap(d->yaw + clampf(aim, -170.0f * dt, 170.0f * dt));
        d->v = d->t < 0.68f && m > 5.0f ? clampf((m - 5.0f) * 9.0f, 0.0f, (float)shark_claw_step_u()) : 0.0f; d->x += sinf(d->yaw * RAD) * d->v * dt; d->z += cosf(d->yaw * RAD) * d->v * dt; clear_of(d, q, h); walls(d); d->y += (stand_at(r, city, d->x, d->y, d->z) - d->y) * fminf(1.0f, dt * 22.0f);
        if (d->done < 2 && d->t > (d->done ? 0.61f : 0.35f)) { d->done++; d->claws++; if (q->there && m < (h->in_vehicle ? 9.0f : 7.2f) && fabsf(aim) < 62.0f && over < 7.0f && over > -5.0f) { hurt(r, s, d, shark_claw_dmg(), 0.20f, now); shoves(s, dx, dz, 0.12f, 14); } }
        if (d->t > 0.98f) rests(d, now);
        return;
    }
    case SHARK_KICKS: {      /* down on its haunches, up, and down on the ring */
        if (!d->done) {
            d->v = 0; d->yaw = wrap(d->yaw + clampf(wrap(bearing(d->ring_x - d->x, d->ring_z - d->z) - d->yaw), -320.0f * dt, 320.0f * dt));
            if (d->t < 0.36f) return;
            float T = clampf((float)until(d->land_ms, now) * 0.001f, 0.35f, 1.9f), ex = d->ring_x - d->x, ez = d->ring_z - d->z; d->leaps++;
            springs(d, SHARK_KICKS, ex / T, ez / T, 0.5f * g * T + (d->ring_y - d->y) / T, SHARK_CLIP_KICK, 0.36f, now); d->done = 1; return;
        }
        if (d->done == 1) {
            d->x += d->fx * d->v * dt; d->z += d->fz * d->v * dt; d->y += d->vy * dt - 0.5f * g * dt * dt; d->vy -= g * dt; walls(d);
            float fy = stand_at(r, city, d->x, d->y, d->z); if (d->y > fy || d->vy > 0) return;
            d->y = fy; d->vy = 0; d->v = 0; d->done = 2; d->t = 0.92f; d->ring_ms = d->land_ms = 0; slam(r, s, d, now); clear_of(d, q, h); return;
        }
        if (d->t > 1.32f) { d->kick_ms = now + (unsigned)shark_kick_gap_ms(wild); rests(d, now); }
        return;
    }
    default: break;
    }

    /* on its feet */
    BigoRival *his = maker(r, s, d); float tx = d->goal_x, tz = d->goal_z, ty = d->y; int charging = d->act == SHARK_CHARGE;
    if (charging) { tx = q->x; tz = q->z; ty = q->y; }
    else if (d->act == SHARK_PROWL) { float a = bearing(d->x - q->x, d->z - q->z) + 38.0f * (float)d->side, w = (float)shark_prowl_u(d->attacks); tx = q->x + sinf(a * RAD) * w; tz = q->z + cosf(a * RAD) * w; if (m < 45.0f) ty = q->y; }
    float left = len2(tx - d->x, tz - d->z); d->want = way(d, city, tx, tz, ty, now);
    float pace = (float)shark_pace(d->act, (int)left, q->blood && !(his && d->act == SHARK_HEEL)), err = wrap(d->want - d->yaw), turn = (float)shark_turn((int)d->v) * dt;
    if (pace == 0 && q->there && m < 90.0f) err = aim;
    if (h->in_vehicle && charging && !q->boat) pace *= 1.2f;
    if (charging) { if (until(d->tired_ms, now) > 0) pace *= cu(shark_tired_pct()); else if ((d->run_s += dt) * 1000.0f > (float)shark_breath_ms()) { d->run_s = 0; d->tired_ms = now + (unsigned)shark_tired_ms(); } } else d->run_s = fmaxf(0, d->run_s - dt * 2.0f);
    if (fabsf(err) > 28.0f && left < 40.0f) { float arc = left * (float)shark_turn((int)d->v) * RAD * 0.42f; if (pace > arc) pace = arc < 6.0f ? 6.0f : arc; }      /* or it would run rings round what it wants */
    else if (fabsf(err) > 80.0f && d->v > 12.0f) pace *= 0.5f;
    d->yaw = wrap(d->yaw + clampf(err, -turn, turn)); d->lean += (clampf(err, -30.0f, 30.0f) * clampf(d->v / 60.0f, 0, 1) * 0.55f - d->lean) * fminf(1.0f, dt * 7.0f);
    float a = (float)shark_accel() * dt; d->v += clampf(pace - d->v, -a * 1.6f, a); if (charging && m < 6.0f) d->v = fminf(d->v, 14.0f);
    /* what is ahead: over it, or up it */
    float reach = 3.0f + d->v * 0.17f; int what = d->v > 3.0f || ty > d->y + cu(shark_climb_over_cu()) ? ahead(d, d->yaw, reach, &at, n) : 0;
    if (what == 1 && d->v > 10.0f) {
        float top = 0, up, fx = sinf(d->yaw * RAD), fz = cosf(d->yaw * RAD); if (ray(d->x + fx * (at + 0.7f), d->y + 7.4f, d->z + fz * (at + 0.7f), 0, -1, 0, 9.4f, &up, NULL)) top = d->y + 7.4f - up;
        float rise = clampf(top - d->y + 0.6f, 1.2f, 7.4f), v = d->v < 24.0f ? 24.0f : d->v; d->vaults++; springs(d, SHARK_AIR, fx * v, fz * v, sqrtf(2.0f * g * rise), rise > 3.4f ? SHARK_CLIP_FLIP : SHARK_CLIP_JUMP, 0.36f, now); return;
    }
    if (what == 2 && ty > d->y + cu(shark_climb_over_cu()) && at < 4.2f + d->v * 0.05f && fabsf(n[1]) < 0.3f) {
        float l = len2(n[0], n[2]); if (l > 0.5f) { d->wall_nx = n[0] / l; d->wall_nz = n[2] / l; d->climbs++; move(d, SHARK_CLIMBS, now); clip(d, SHARK_CLIP_CLIMB); d->lean = 0; return; }
    }
    d->x += sinf(d->yaw * RAD) * d->v * dt; d->z += cosf(d->yaw * RAD) * d->v * dt; apart(&r->sharks, d, dt); walls(d); clear_of(d, q, h);
    float fy = stand_at(r, city, d->x, d->y, d->z), slope = d->v > 1.0f ? (fy - d->y) / (d->v * dt + 0.02f) : 0.0f;
    if (fy < d->y - 2.4f) { springs(d, SHARK_AIR, sinf(d->yaw * RAD) * d->v, cosf(d->yaw * RAD) * d->v, 0.0f, SHARK_CLIP_JUMP, 0.6f, now); return; }
    d->y += (fy - d->y) * fminf(1.0f, dt * 22.0f); if (d->y < fy - 0.8f) d->y = fy - 0.8f;
    d->pitch += (clampf(atanf(slope) / RAD, -26.0f, 26.0f) * 0.4f - d->pitch) * fminf(1.0f, dt * 6.0f);
    if (now - d->stuck_ms > 1300u) { if (pace > 12.0f && len2(d->x - d->stuck_x, d->z - d->stuck_z) < 2.2f && !(charging && m < 8.0f)) { d->side = -d->side; d->want = d->yaw + 125.0f * (float)d->side; d->look_ms = now + 550u; } d->stuck_ms = now; d->stuck_x = d->x; d->stuck_z = d->z; }

    /* at you */
    if (!charging || !q->there || until(d->think_ms, now) > 0) return;
    d->think_ms = now + 110u;
    int kick = until(d->kick_ms, now) <= 0, roll = (int)(h32(now ^ (unsigned)d->slot * 31u) % 100u), what_ = shark_move((int)(m * 100.0f) - (h->in_vehicle ? 220 : 0), (int)fabsf(aim), (int)(over * 100.0f), roll, kick);
    if (what_ >= 1 && what_ <= 2 && (over < -5.0f || ahead(d, bearing(dx, dz), clampf(m - 2.0f, 2.0f, 15.0f), &at, NULL))) what_ = 0;      /* something stands between */
    if (what_ == 1) { move(d, SHARK_BITES, now); clip(d, SHARK_CLIP_BITE); d->hot_v = 0; roars(d, now); }
    else if (what_ == 2) { move(d, SHARK_CLAWS, now); clip(d, SHARK_CLIP_CLAWS); }
    else if (what_ == 3 || what_ == 4) {
        float T = (float)shark_kick_ms((int)m, 0) * 0.001f, lead = what_ == 3 ? (T + 0.44f) * 62.5f * (float)shark_kick_lead_pct((roll * 37 + 11) % 100) * 0.01f : 0.0f, wx = q->x + h->vx * lead, wz = q->z + h->vz * lead, wy = stand_at(r, city, wx, q->y + 1.0f, wz);
        if (what_ == 4) { float l = m > 0.1f ? m : 0.1f; wx = q->x - dx / l * 5.0f; wz = q->z - dz / l * 5.0f; wy = stand_at(r, city, wx, q->y + 1.5f, wz); }
        d->kick_ms = now + 700u;
        if (fabsf(wy - q->y) > 3.0f || deep_at(r, city, wx, wz) > 2.0f) return;
        int higher = 0; while (higher < 5 && !clear_arc(d, wx, wy, wz, T)) { higher++; T = (float)shark_kick_ms((int)m, higher) * 0.001f; }
        if (higher > 4) return;
        if (what_ == 4) { d->leaps++; springs(d, SHARK_LEAPS, (wx - d->x) / T, (wz - d->z) / T, 0.5f * g * T + (wy - d->y) / T, SHARK_CLIP_FLIP, 0.36f, now); d->kick_ms = now + 1500u; return; }
        move(d, SHARK_KICKS, now); clip(d, SHARK_CLIP_KICK); d->v = 0; d->ring_x = wx; d->ring_y = wy; d->ring_z = wz; d->ring_ms = now ? now : 1u; d->land_ms = now + 440u + (unsigned)(T * 1000.0f); roars(d, now);
    }
}

/* ---- in the water --------------------------------------------------------------------------------------------------------------------------------- */
static void splash(BigoRun *r, BigoShark *d, float size) { d->splashes++; bigo_sea_splash(r, d->x, d->z, size); }
static void swims(BigoRun *r, ServerState *s, const BigoCity *city, BigoShark *d, const Prey *q, float dt, unsigned now) {
    PlayerState *h = &s->players[0]; const float S = bigo_shark_scale(), need = cu(shark_swim_cu()); float dx = q->x - d->x, dz = q->z - d->z, m = len2(dx, dz), aim = wrap(bearing(dx, dz) - d->yaw), top = top_at(r, city, d->x, d->z);
    float tx = d->goal_x, tz = d->goal_z, under = FIN, vert = 9.0f, pace; int ms = (int)(now - d->act_ms), hunts = q->there && (q->wet || q->boat) && (!d->pen || len2(q->x - d->pen_x, q->z - d->pen_z) < d->pen_r), lands = 0; BuggyState *b = q->boat ? &s->buggies[q->boat - 1] : NULL;
    if (hunts || (d->pen && len2(q->x - d->pen_x, q->z - d->pen_z) < d->pen_r)) d->dry_ms = now;
    if (d->act < SHARK_COMES) {      /* it came in off the land: after you, or on its way to him */
        if (d->act == SHARK_CHARGE && hunts) act(d, SHARK_COMES, now); else if (d->act == SHARK_HOME) act(d, SHARK_CIRCLES, now); else { if (d->act == SHARK_CHARGE || d->act == SHARK_PROWL) { tx = q->x; tz = q->z; } lands = 1; }
    } else if (!hunts && !d->sea) { act(d, SHARK_CHARGE, now); lands = 1; tx = q->x; tz = q->z; }
    pace = (float)shark_swim_pace(d->act >= SHARK_COMES ? d->act - SHARK_COMES : 9);
    if (d->act >= SHARK_COMES && !hunts) {      /* you got out. If you stand about on the beach it comes too */
        float up = h->y - top; tx = d->wet_x; tz = d->wet_z;
        if (d->act >= SHARK_DIVES) act(d, SHARK_CIRCLES, now);
        if (q->there && !h->in_vehicle && m < (float)shark_beach_u() + 24.0f && up < 9.0f && now - d->dry_ms < 9000u && (d->laps < 3 || d->pen)) { tx = q->x; tz = q->z; lands = 1; pace = 48.0f; }
        else if (d->pen) { float a = bearing(d->x - d->pen_x, d->z - d->pen_z) + 34.0f * (float)d->side; tx = d->pen_x + sinf(a * RAD) * (float)crater_ring_u(); tz = d->pen_z + cosf(a * RAD) * (float)crater_ring_u(); pace = 24.0f; }      /* round and round his rock */
        else { float a = (float)(now % 100000u) * 0.0005f; tx = q->x + sinf(a) * 40.0f; tz = q->z + cosf(a) * 40.0f; pace = 22.0f; }      /* up and down before the beach, its fin out */
    } else switch (d->act) {
    case SHARK_COMES: tx = q->x; tz = q->z; if (m < 44.0f) { act(d, q->boat ? SHARK_TRAILS : SHARK_CIRCLES, now); d->side = wrap(aim) > 0 ? -1 : 1; } break;
    case SHARK_CIRCLES: {
        int lasts = shark_sea_circle_ms(d->laps); float R = (float)shark_sea_circle_u(ms, lasts), a = (bearing(d->x - q->x, d->z - q->z) + (float)d->side * clampf(46.0f - (m - R), 12.0f, 70.0f)) * RAD; tx = q->x + sinf(a) * R; tz = q->z + cosf(a) * R;
        if (q->boat) act(d, SHARK_TRAILS, now); else if (ms > lasts && m < R + 9.0f) { act(d, SHARK_DIVES, now); d->dives++; splash(r, d, 0.35f); }
        break;
    }
    case SHARK_DIVES: { float a = (bearing(d->x - q->x, d->z - q->z) + 50.0f * (float)d->side) * RAD; tx = q->x + sinf(a) * 23.0f; tz = q->z + cosf(a) * 23.0f; } under = cu(shark_sea_dive_cu()); if (ms > shark_sea_dive_ms()) act(d, m < 38.0f ? SHARK_STRIKES : SHARK_CIRCLES, now); break;
    case SHARK_STRIKES: {
        tx = q->x; tz = q->z; under = clampf(top - (h->y + 1.6f), 0.4f, 12.0f); vert = 13.0f;
        if (b) {
            under = FIN; float ex = b->x - d->x, ez = b->z - d->z; tx = b->x; tz = b->z;
            if (len2(ex, ez) < 7.5f) { d->rams++; d->laps++; shoves(s, ex, ez, 0.62f, shark_ram()); hurt(r, s, d, 6, 0, now); splash(r, d, 1.0f); act(d, SHARK_OFF, now); break; }
        } else if (near_mouth(d, h, 3.6f)) {
            d->bites++; d->laps++; hurt(r, s, d, shark_sea_bite(), 0.25f, now); h->vy -= 0.30f; splash(r, d, 0.9f); bigo_run_fx(r, BIGO_FX_BITE, q->x, q->y + 2.0f, q->z, 0, 0, 0, 2.0f, now, 300u); act(d, SHARK_OFF, now); break;
        }
        if (ms > 1700) { d->laps++; act(d, SHARK_OFF, now); }
        break;
    }
    case SHARK_OFF: { float a = d->yaw * RAD; if (ms < 60) d->want = d->yaw + (float)d->side * 25.0f; a = d->want * RAD; tx = d->x + sinf(a) * 40.0f; tz = d->z + cosf(a) * 40.0f; if (ms > (q->boat ? 1100 : 1900)) act(d, q->boat ? SHARK_TRAILS : SHARK_CIRCLES, now); break; }
    case SHARK_TRAILS:
        if (!b) { act(d, SHARK_CIRCLES, now); break; }
        {   float v = len2(b->vx, b->vz), fast = (float)water_boat_top_mu() * 0.001f * (float)shark_boat_slow_pct() * 0.01f, a = v > 0.05f ? atan2f(b->vx, b->vz) : bearing(-dx, -dz) * RAD + 0.8f * (float)d->side; float back = v > 0.05f ? -1.0f : 1.0f;
            tx = b->x + (sinf(a) * 13.0f + cosf(a) * 9.0f * (float)d->side) * back; tz = b->z + (cosf(a) * 13.0f - sinf(a) * 9.0f * (float)d->side) * back;
            if (v > fast || m > 30.0f) d->slow_ms = now; else if (now - d->slow_ms > 1500u) { act(d, SHARK_STRIKES, now); d->slow_ms = now; d->dives++; }
        }
        break;
    default: break;
    }
    /* not up on the shore, unless that is what it wants */
    float want = bearing(tx - d->x, tz - d->z);
    if (!lands) {
        static const float turn[6] = { 0, 25, 55, 90, 130, 180 }; float ok = want; int found = 0;
        for (int t = 0; t < 6 && !found; t++) for (int sd = 1; sd >= -1 && !found; sd -= 2) { float w = want + turn[t] * (float)(sd * d->side), f = fminf(9.0f, 3.0f + d->v * 0.2f); if (deep_at(r, city, d->x + sinf(w * RAD) * f, d->z + cosf(w * RAD) * f) > need) { ok = w; found = 1; } }
        want = ok; if (!found) pace *= 0.4f;
    }
    float err = wrap(want - d->yaw), quick = (float)shark_swim_turn() * (d->act == SHARK_STRIKES ? 2.0f : 1.0f), turn = quick * dt, left = len2(tx - d->x, tz - d->z); if (fabsf(err) > 22.0f && d->act != SHARK_OFF) pace = fminf(pace, fmaxf(12.0f, left * quick * RAD * 0.45f)); d->yaw = wrap(d->yaw + clampf(err, -turn, turn));
    d->lean += (clampf(err, -40.0f, 40.0f) * 0.7f - d->lean) * fminf(1.0f, dt * 5.0f); d->v += clampf(pace - d->v, -90.0f * dt, 70.0f * dt);
    float x0 = d->x, z0 = d->z; d->x += sinf(d->yaw * RAD) * d->v * dt; d->z += cosf(d->yaw * RAD) * d->v * dt; walls(d);
    float deep = deep_at(r, city, d->x, d->z);
    if (deep < 3.0f) {
        if (!lands || deep <= 0.0f) { if (!lands) { d->x = x0; d->z = z0; d->yaw = wrap(d->yaw + 40.0f * (float)d->side); return; } }
        d->y = stand_at(r, city, d->x, top_at(r, city, d->x, d->z) + 2.0f, d->z); d->under = 0; d->pitch = 0; d->sea_x = -sinf(d->yaw * RAD); d->sea_z = -cosf(d->yaw * RAD); move(d, SHARK_FEET, now); clip(d, SHARK_CLIP_RUN); if (d->act >= SHARK_COMES) act(d, SHARK_CHARGE, now); splash(r, d, 0.8f); roars(d, now); return;
    }
    d->wet_x = x0; d->wet_z = z0; top = top_at(r, city, d->x, d->z);
    under = clampf(under, 0.4f, fmaxf(0.6f, deep - 1.6f)); float was = d->under; d->under += clampf(under - d->under, -vert * dt, vert * dt); d->y = top - d->under - HIP * S;
    d->pitch += (clampf((was - d->under) / (dt * fmaxf(d->v, 8.0f)) * 50.0f, -40.0f, 40.0f) - d->pitch) * fminf(1.0f, dt * 6.0f);
}

/* ---- every frame ------------------------------------------------------------------------------------------------------------------------------------ */
/* what it is about, on land */
static void mind(BigoRun *r, ServerState *s, const BigoCity *city, BigoShark *d, const Prey *q, unsigned now) {
    BigoSharks *h = &r->sharks; BigoRival *his = maker(r, s, d); float m = len2(q->x - d->x, q->z - d->z);
    if (d->seat && !his && !d->wild) { d->wild = 1; d->roar_ms = 0; roars(d, now); bigo_run_toast(r, now, "NOBODY HOLDS THE SHARK NOW"); if (d->move != SHARK_SWIMS) act(d, SHARK_CHARGE, now); }
    if (d->move == SHARK_SWIMS && d->act >= SHARK_COMES) return;
    if (d->act == SHARK_PROWL && (until(d->rest_ms, now) <= 0 || m > 34.0f)) act(d, SHARK_CHARGE, now);
    if (!q->there) { if (d->act != SHARK_HEEL && d->move == SHARK_FEET) act(d, SHARK_HEEL, now); d->goal_x = his ? his->x : d->x; d->goal_z = his ? his->z : d->z; return; }
    if (d->sea) {      /* after you up the beach, and back */
        if (d->move == SHARK_FEET && deep_at(r, city, d->x, d->z) > 0.2f) { d->wet_x = d->x; d->wet_z = d->z; }
        float out = len2(d->x - d->wet_x, d->z - d->wet_z); if (d->act != SHARK_HOME && (out > (float)shark_beach_u() || (now - d->dry_ms > (unsigned)shark_sea_lose_ms()))) act(d, SHARK_HOME, now);
        if (d->act == SHARK_HEEL) act(d, SHARK_CHARGE, now); if (d->act == SHARK_HOME) { d->goal_x = d->wet_x + d->sea_x * 60.0f; d->goal_z = d->wet_z + d->sea_z * 60.0f; }
        return;
    }
    if (!his) { if (d->act == SHARK_HEEL) act(d, SHARK_CHARGE, now); return; }
    float mx = q->x - his->x, mz = q->z - his->z, mm = len2(mx, mz) + 0.01f, heel = fminf((float)shark_heel_u(), mm * 0.5f), see = (float)shark_see_u();
    d->goal_x = his->x + mx / mm * heel; d->goal_z = his->z + mz / mm * heel;
    if (d->act == SHARK_HEEL && (m < see || mm < see) && mm < (float)shark_lose_u() - 10.0f) { act(d, SHARK_CHARGE, now); roars(d, now); if (!h->hinted) { h->hinted = 1; bigo_run_toast(r, now, "ITS GILLS ARE SOFT"); } }
    if ((d->act == SHARK_CHARGE || d->act == SHARK_PROWL) && mm > (float)shark_lose_u() && d->move == SHARK_FEET) act(d, SHARK_HEEL, now);
}
/* which clip, and on through it */
static void shows(BigoRun *r, BigoShark *d, const Prey *q, float dt, unsigned now) {
    const float S = bigo_shark_scale(); float rate = 1.0f, was = d->t, prone = d->move == SHARK_SWIMS ? 1.0f : 0.0f; int wild = d->wild || d->sea; (void)r;
    d->prone += clampf(prone - d->prone, -dt * 3.4f, dt * 3.4f);
    if (d->state == BIGO_SHARK_DEAD) d->swing = 1.0f;
    else if (d->move == SHARK_SWIMS) { clip(d, SHARK_CLIP_IDLE); d->swing = 1.0f; }
    else if (d->move == SHARK_FEET) {
        if (d->v < 1.0f) clip(d, d->act == SHARK_HEEL && ((now / 5000u + (unsigned)d->slot) % 4u) == 0u ? SHARK_CLIP_LOOK_BACK : SHARK_CLIP_IDLE);
        else if (d->act == SHARK_PROWL && d->v < 26.0f) { clip(d, SHARK_CLIP_SNEAK); rate = d->v / (0.55f * S); }
        else if (d->v < 13.0f) { clip(d, SHARK_CLIP_WALK); rate = d->v / (0.80f * S); }
        else { clip(d, SHARK_CLIP_RUN); rate = 0.75f + d->v / 60.0f * 1.15f; }
        if (rate > 2.4f) rate = 2.4f;
        d->swing += (1.0f + (d->clip == SHARK_CLIP_RUN ? 0.55f * clampf(d->v / 60.0f, 0, 1.1f) : d->clip == SHARK_CLIP_SNEAK ? 0.25f : 0.0f) - d->swing) * fminf(1.0f, dt * 8.0f);
    } else {
        d->swing += (1.0f - d->swing) * fminf(1.0f, dt * 10.0f); d->lean *= 1.0f - fminf(1.0f, dt * 6.0f); rate = d->move == SHARK_CLIMBS ? 1.6f : d->move == SHARK_REELS ? 0.8f : 1.0f;
        if (d->move == SHARK_BITES || d->move == SHARK_CLAWS) rate = wild ? 1.12f : 1.0f;
        if (d->move == SHARK_KICKS) rate = d->done == 0 ? 0.36f / 0.44f : d->done == 1 ? 0.52f / clampf((float)(int)(d->land_ms - d->move_ms) * 0.001f - 0.44f, 0.35f, 1.9f) : 0.62f;
    }
    d->t += dt * rate; d->mix = fminf(1.0f, d->mix + dt / 0.12f);
    if (d->move == SHARK_KICKS && d->done == 1 && d->t > 0.88f) d->t = 0.88f;
    float lasts = SECS(d); int loops = d->clip == SHARK_CLIP_IDLE || d->clip == SHARK_CLIP_WALK || d->clip == SHARK_CLIP_RUN || d->clip == SHARK_CLIP_CLIMB || d->clip == SHARK_CLIP_SNEAK || d->clip == SHARK_CLIP_LOOK_BACK;
    if (d->move == SHARK_FEET && (d->clip == SHARK_CLIP_RUN || d->clip == SHARK_CLIP_WALK || d->clip == SHARK_CLIP_SNEAK) && ((int)(was / lasts * 2.0f) != (int)(d->t / lasts * 2.0f))) d->steps++;
    if (loops) { while (d->t >= lasts) d->t -= lasts; } else if (d->t > lasts - 0.034f) d->t = lasts - 0.034f;
    d->phase = d->t / lasts * 360.0f;
    float dx = q->x - d->x, dz = q->z - d->z, m = len2(dx, dz), aim = wrap(bearing(dx, dz) - d->yaw), look = d->state == BIGO_SHARK_LIVE && q->there && m < 120.0f && fabsf(aim) < 140.0f ? clampf(aim, -72, 72) : 0.0f, nod = look != 0.0f ? clampf(atan2f(q->y + 3.0f - d->y - 7.0f, m > 1 ? m : 1) / RAD, -30, 45) : 0.0f, k = fminf(1.0f, dt * 9.0f);
    if ((d->move != SHARK_FEET && d->move != SHARK_SWIMS) || d->clip == SHARK_CLIP_LOOK_BACK) look = nod = 0; if (d->move == SHARK_SWIMS) { look *= 0.4f; nod = 0; }
    d->look += (look - d->look) * k; d->nod += (nod - d->nod) * k;
}
/* one with a scientist, and one in the sea */
static void come(BigoRun *r, ServerState *s, const BigoCity *city, const Prey *q, float dt, unsigned now) {
    BigoSharks *h = &r->sharks; const PlayerState *me = &s->players[0]; int guards = 0, sea = 0, dead = 0;
    if (!g_feel) return;
    for (int k = 0; k < BIGO_SHARKS_MAX; k++) { guards += h->one[k].state == BIGO_SHARK_LIVE && !h->one[k].sea; sea += h->one[k].state == BIGO_SHARK_LIVE && h->one[k].sea; dead += h->one[k].state == BIGO_SHARK_DEAD; }
    for (int k = 0; k < BIGO_RIVALS_MAX && k < 3; k++) {
        const BigoRival *v = &r->rivals[k]; if (!v->slot || v->dead_ms || v->home) { h->owes_ms[k] = 0; continue; }
        if (h->seen[k] != v->born_ms) { h->seen[k] = v->born_ms; h->owes_ms[k] = shark_with(r->rivals_came) && guards < shark_guards() ? now + 2600u : 0u; }
        if (!h->owes_ms[k] || until(h->owes_ms[k], now) > 0) continue;
        h->owes_ms[k] = 0; if (guards >= shark_guards()) continue;
        for (int t = 0; t < 12; t++) {
            float a = (float)t * 2.4f, x = v->x + sinf(a) * 7.0f, z = v->z + cosf(a) * 7.0f, y; if (city && city->built && (!bigo_city_stand_y(city, x, z, &y) || deep_at(r, city, x, z) > 0.5f)) continue;
            if (put_down(r, s, city, x, z, bearing(me->x - x, me->z - z), 0, k + 1, now)) { guards++; bigo_run_toast(r, now, "HE BROUGHT A SHARK"); }
            break;
        }
    }
    int deep = (q->wet || q->boat) && deep_at(r, city, q->x, q->z) > cu(shark_swim_cu()) + 1.5f; h->wet = clampf(h->wet + (deep ? dt : -dt * 0.5f), 0.0f, 60.0f);
    if (sea || !deep || (int)(h->wet * 1000.0f) < shark_sea_first_ms(r->story.on) || until(h->next_ms, now) > 0 || bigo_rig_fighting(&r->rig)) return;
    for (int t = 0; t < 24; t++) {
        float a = (float)(h32(r->seed ^ now ^ (unsigned)t * 97u) % 6283u) * 0.001f, m = (float)shark_sea_come_u() * (t < 14 ? 1.0f : 0.6f), x = q->x + sinf(a) * m, z = q->z + cosf(a) * m;
        if (deep_at(r, city, x, z) < cu(shark_swim_cu()) + 3.0f || deep_at(r, city, q->x + sinf(a) * m * 0.5f, q->z + cosf(a) * m * 0.5f) < cu(shark_swim_cu()) + 1.0f) continue;
        if (put_down(r, s, city, x, z, bearing(q->x - x, q->z - z), 1, 0, now)) bigo_run_toast(r, now, "SOMETHING IS IN THE WATER");
        return;
    }
}
/* THE CRATER: who lives there, when you come near it; and nobody when you have left */
void bigo_sharks_keeper_fell(BigoRun *r, int yours, unsigned now) {
    BigoSharks *h = &r->sharks; if (!h->crater) return;
    h->done[h->done_n++ % 8] = h->crater; if (yours && r->story.on) bigo_story_earn(r, crater_keeper_cash(), now);
}
static void crater(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now) {
    BigoSharks *h = &r->sharks; const PlayerState *me = &s->players[0]; int a, b;
    if (!g_feel || !city || !city->built || !city->isles || !r->sea.on || (h->look_ms && until(h->look_ms, now) > 0 && until(h->look_ms, now) < 1000)) return;
    h->look_ms = now + 350u;
    if (h->crater) {
        if (len2(me->x - h->crater_x, me->z - h->crater_z) < (float)crater_gone_u()) return;
        for (int k = 0; k < BIGO_SHARKS_MAX; k++) if (h->one[k].state && h->one[k].pen) go(&h->one[k], s);
        h->crater = 0; return;
    }
    bigo_isle_cell(city, me->x, me->z, &a, &b); if (a < 0) return;
    const BigoIsle *near_ = bigo_isle(city, a, b); if (!near_ || near_->kind != BIGO_ISLE_CRATER || len2(me->x - near_->x, me->z - near_->z) > near_->r + (float)crater_come_u()) return;
    BigoIsle q = *near_; for (int k = 0; k < h->done_n && k < 8; k++) if (h->done[k] == q.id) return;
    float x = q.x - q.gap_x * 4.5f, z = q.z - q.gap_z * 4.5f, y = bigo_city_ground_y(city, x, z);
    if (bigo_rival_settle(r, s, x, y + 0.3f, z, crater_keeper_hp(), now) <= 0) return;
    h->crater = q.id; h->crater_x = q.x; h->crater_z = q.z; int put = 0, want = crater_sharks();
    for (int t = 0; t < 24 && put < want; t++) {      /* on both sides of the rock */
        float e = atan2f(q.gap_x, q.gap_z) + 1.5708f + 3.14159f * (float)(put & 1) + 0.13f * (float)(t / 2) * (t & 1 ? 1.0f : -1.0f), m = (float)crater_ring_u(), px = q.x + sinf(e) * m, pz = q.z + cosf(e) * m; if (deep_at(r, city, px, pz) < cu(shark_swim_cu()) + 1.0f) continue;
        BigoShark *d = put_down(r, s, city, px, pz, e / RAD + 90.0f, 1, 0, now); if (!d) break;
        d->pen = 1; d->pen_x = q.x; d->pen_z = q.z; d->pen_r = q.r * 0.66f; d->side = 1; d->act = SHARK_CIRCLES; d->under = FIN; d->v = 20.0f; put++; h->sea_came--; h->came--;
    }
    bigo_run_toast(r, now, "THIS IS WHERE THEY ARE MADE");
}
void bigo_sharks_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now, float dt) {
    BigoSharks *h = &r->sharks; PlayerState *me = &s->players[0]; Prey q; memset(&q, 0, sizeof q); if (dt > 0.1f) dt = 0.1f;
    q.x = me->x; q.y = me->y; q.z = me->z; q.look = me->yaw + 180.0f; q.there = me->state != STATE_DEAD && me->health > 0; q.wet = r->sea.on && r->sea.swims == SHANKPIT_SWIMS && !me->in_vehicle;
    if (me->in_vehicle) for (int k = 0; k < MAX_BUGGIES; k++) if (s->buggies[k].active && s->buggies[k].boat && s->buggies[k].occupant_player_id == 0) { if (bigo_boat_decked(s->buggies[k].boat)) q.there = 0; else q.boat = k + 1; }      /* (it leaves a ship alone) */
    q.blood = me->health * 100 < shark_blood_pct() * (r->max_hp > 0 ? r->max_hp : 100);
    if (r->rivals_came || r->sea.on) { crater(r, s, city, now); come(r, s, city, &q, dt, now); }
    for (int k = 0; k < BIGO_SHARKS_MAX; k++) {
        BigoShark *d = &h->one[k];
        if (d->state == BIGO_SHARK_LIVE) {
            PlayerState *p = &s->players[d->slot];
            if (!p->active || witness_ai_role_for_player(d->slot) != WITNESS_AI_ROLE_SHARK) { d->slot = 0; d->state = BIGO_SHARK_NONE; continue; }      /* a reset */
            hits(r, s, d, now); if (p->health <= 0 || p->state == STATE_DEAD) { falls(r, s, d, now); continue; }
            mind(r, s, city, d, &q, now);
            float m = len2(d->x - me->x, d->z - me->z), step = dt; BigoRival *his = maker(r, s, d);
            if (his && len2(d->x - his->x, d->z - his->z) > (float)shark_lose_u() && m > 90.0f) { d->x = his->x + 5.0f; d->z = his->z; d->y = stand_at(r, city, d->x, his->y + 1.0f, d->z); d->under = d->prone = d->pitch = 0; move(d, SHARK_FEET, now); act(d, SHARK_HEEL, now); }      /* he is somewhere else, and so is it */
            if ((!his && m > (float)shark_far_u()) || d->y < -400.0f || (d->sea && !d->pen && d->move == SHARK_SWIMS && ((now - d->dry_ms > (unsigned)shark_sea_lose_ms() && m > 26.0f) || m > 210.0f))) { if (d->sea) h->next_ms = now + (unsigned)shark_sea_gap_ms(r->story.on, 0); go(d, s); continue; }
            if (r->freeze_until_ms && until(r->freeze_until_ms, now) > 0 && r->frozen[d->slot]) continue;
            if (until(r->z_chill_ms[d->slot], now) > 0 || until(r->z_frost_ms[d->slot], now) > 0) step *= cu(shark_cold_pct());
            for (float left = step; left > 1e-5f; left -= 0.017f) {
                float one = left < 0.017f ? left : 0.017f;
                if (d->move == SHARK_SWIMS) swims(r, s, city, d, &q, one, now);
                else {
                    runs(r, s, city, d, &q, one, now);
                    if ((d->move == SHARK_FEET || d->move == SHARK_AIR || d->move == SHARK_KICKS || d->move == SHARK_REELS || d->move == SHARK_LEAPS) && deep_at(r, city, d->x, d->z) > cu(shark_swim_cu())) {      /* in it goes */
                        float t = top_at(r, city, d->x, d->z); if (d->y < t - 3.4f) { d->under = clampf(t - d->y - HIP * bigo_shark_scale(), 0.4f, 9.0f); move(d, SHARK_SWIMS, now); splash(r, d, 1.0f); d->wet_x = d->x; d->wet_z = d->z; }
                    }
                }
            }
            shows(r, d, &q, step, now); if (d->move == SHARK_FEET) others(r, s, d, now);
            if (until(d->snarl_ms, now) <= 0) { d->snarl_ms = now + 3200u + h32(now ^ (unsigned)d->slot) % 4200u; if (d->act != SHARK_HEEL && d->move == SHARK_FEET) roars(d, now); }
            put_slot(d, s);
        } else if (d->state == BIGO_SHARK_DEAD) {
            if (now - d->dead_ms > (unsigned)shark_dead_ms()) { d->state = BIGO_SHARK_NONE; continue; }
            float x0 = d->x, z0 = d->z; d->v *= 1.0f - fminf(1.0f, dt * 3.0f); d->x += sinf(d->yaw * RAD) * d->v * dt; d->z += cosf(d->yaw * RAD) * d->v * dt; d->pitch *= 1.0f - fminf(1.0f, dt * 4.0f); d->lean *= 1.0f - fminf(1.0f, dt * 4.0f);
            if (d->move == SHARK_SWIMS) {      /* belly up */
                float t = top_at(r, city, d->x, d->z); if (t < -1e8f) { d->x = x0; d->z = z0; t = d->y; } d->roll = clampf(d->roll + dt * 110.0f, 0, 172.0f); d->under += (0.7f - d->under) * fminf(1.0f, dt * 1.6f); if (now - d->dead_ms > 10000u) d->under += 2.0f * dt * (float)(now - d->dead_ms - 10000u) * 0.002f;
                d->y = t - d->under - HIP * bigo_shark_scale();
            } else { walls(d); float fy = stand_at(r, city, d->x, d->y, d->z); d->vy -= (float)shark_gravity() * dt; d->y += d->vy * dt; if (d->y <= fy) { d->y = fy; d->vy = 0; } }
            shows(r, d, &q, dt, now);
        }
    }
}
void bigo_sharks_clear(BigoRun *r, ServerState *s) { BigoSharks *h = &r->sharks; for (int k = 0; k < BIGO_SHARKS_MAX; k++) if (h->one[k].state) go(&h->one[k], s); h->wet = 0; h->crater = 0; memset(h->owes_ms, 0, sizeof h->owes_ms); }
int bigo_shark_put(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, int sea, int seat, unsigned now) { BigoShark *d = put_down(r, s, city, x, z, yaw, sea, seat, now); return d ? d->slot : 0; }
