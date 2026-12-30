/* bigo_heli.c -- see bigo_heli.h. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "shield_packs.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* PARENA, generated into bigo_heli_rules.c */
int heli_from(void); int heli_first_ms(int story); int heli_gap_ms(int story, int level); int heli_come_u(void); int heli_far_u(void); int heli_gone_u(void); int heli_hp(int story, int level, int secs); int heli_hit_cap(void);
int heli_rocket_pct(void); int heli_xp(int level); int heli_flow(void); int heli_cash(void); int heli_packs(void); int heli_speed(int what); int heli_accel(void); int heli_climb(void); int heli_turn(void); int heli_round_u(void);
int heli_round_deg(void); int heli_high_u(int n); int heli_clear_u(void); int heli_post_ms(void); int heli_sight_u(void); int heli_spot_u(void); int heli_spot_speed(void); int heli_choose(int n, int car); int heli_rest_ms(int level);
int heli_nose_deg(void); int heli_near_u(void); int heli_gun_wind_ms(int level); int heli_gun_ms(int level); int heli_gun_gap_ms(void); int heli_gun_damage(void); int heli_gun_chase(int level); int heli_gun_wide_dm(void);
int heli_gun_short_u(void); int heli_missiles(int level); int heli_missile_gap_ms(void); int heli_missile_ms(int dist); int heli_missile_u(void); int heli_missile_damage(int level); int heli_missile_lead(int i); int heli_missile_wide_u(int i);
int heli_fall_ms(void); int heli_fall_u(void); int heli_fall_damage(void); int heli_wreck_ms(void); int heli_spin(void);

#define RAD 0.0174533f
static HeliFeelFn g_feel = NULL;
void bigo_heli_feel(HeliFeelFn fn) { g_feel = fn; }

static float len2(float x, float z) { return sqrtf(x * x + z * z); }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float wrap(float a) { while (a > 180.0f) a -= 360.0f; while (a < -180.0f) a += 360.0f; return a; }
static int until(unsigned t, unsigned now) { return (int)(t - now); }
static unsigned h32(unsigned v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }
static float ground(const BigoCity *c, float x, float z) { return c && c->built ? bigo_city_ground_y(c, x, z) : 0.0f; }
static int blocked(float x, float y, float z, float dx, float dy, float dz, float *t) {      /* anything solid along the way */
    const float o[3] = { x, y, z }, d[3] = { dx, dy, dz }; float at = 1.0f, n[3]; if (!g_feel || !g_feel(o, d, &at, n)) return 0;
    if (t) *t = at;
    return 1;
}
int bigo_heli_up(const BigoHeli *g) { return g->state == HELI_COMES || g->state == HELI_FIGHTS || g->state == HELI_LEAVES; }

/* ---- its shape: a cabin, a nose of glass, a boom and a tail rotor, skids. Boxes in its own frame: x to its left, y up, z the nose ------------------- */
typedef struct { float x0, y0, z0, x1, y1, z1; int part; } HBox;
static const HBox SHAPE[] = { { -2.7f, -2.4f, -4.2f, 2.7f, 2.6f, 3.4f, 1 }, { -1.9f, -2.0f, 3.4f, 1.9f, 1.4f, 7.2f, 2 }, { -0.8f, -0.2f, -15.0f, 0.8f, 1.7f, -4.2f, 1 }, { -1.2f, 0.0f, -17.4f, 1.2f, 4.8f, -15.0f, 2 },
                              { -5.6f, -1.6f, -1.4f, 5.6f, -0.2f, 1.6f, 1 } };
#define SHAPES (int)(sizeof SHAPE / sizeof *SHAPE)
static void axes(const BigoHeli *g, float X[3], float Y[3], float Z[3]) {
    float sy = sinf(g->yaw * RAD), cy = cosf(g->yaw * RAD), sp = sinf(g->pitch * RAD), cp = cosf(g->pitch * RAD), sb = sinf(g->bank * RAD), cb = cosf(g->bank * RAD);
    Z[0] = sy * cp; Z[1] = -sp; Z[2] = cy * cp;
    const float l[3] = { cy, 0, -sy }, u[3] = { sy * sp, cp, cy * sp };      /* its left, and up, before it leans over */
    for (int i = 0; i < 3; i++) { X[i] = l[i] * cb + u[i] * sb; Y[i] = u[i] * cb - l[i] * sb; }
}
static void out_of(const BigoHeli *g, float x, float y, float z, float at[3]) { float X[3], Y[3], Z[3]; axes(g, X, Y, Z); at[0] = g->x + X[0] * x + Y[0] * y + Z[0] * z; at[1] = g->y + X[1] * x + Y[1] * y + Z[1] * z; at[2] = g->z + X[2] * x + Y[2] * y + Z[2] * z; }
void bigo_heli_muzzle(const BigoHeli *g, float at[3]) { out_of(g, 0, -2.9f, 5.4f, at); }
int bigo_heli_ray(const BigoHeli *g, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist) {
    if (g->state == HELI_NONE || g->state == HELI_WRECK) return 0;
    float X[3], Y[3], Z[3], px = ox - g->x, py = oy - g->y, pz = oz - g->z, best = max_dist; int part = 0; axes(g, X, Y, Z);
    const float o[3] = { px * X[0] + py * X[1] + pz * X[2], px * Y[0] + py * Y[1] + pz * Y[2], px * Z[0] + py * Z[1] + pz * Z[2] }, d[3] = { dx * X[0] + dy * X[1] + dz * X[2], dx * Y[0] + dy * Y[1] + dz * Y[2], dx * Z[0] + dy * Z[1] + dz * Z[2] };
    for (int i = 0; i < SHAPES; i++) {
        const float lo[3] = { SHAPE[i].x0, SHAPE[i].y0, SHAPE[i].z0 }, hi[3] = { SHAPE[i].x1, SHAPE[i].y1, SHAPE[i].z1 }; float a = 0, b = best; int in = 1;
        for (int k = 0; k < 3 && in; k++) {
            if (fabsf(d[k]) < 1e-6f) { in = o[k] >= lo[k] && o[k] <= hi[k]; continue; }
            float t0 = (lo[k] - o[k]) / d[k], t1 = (hi[k] - o[k]) / d[k]; if (t0 > t1) { float t = t0; t0 = t1; t1 = t; }
            a = t0 > a ? t0 : a; b = t1 < b ? t1 : b; in = a <= b;
        }
        if (in && a < best) { best = a; part = SHAPE[i].part; }
    }
    if (part && dist) *dist = best;
    return part;
}
int bigo_heli_splash(const BigoHeli *g, float x, float y, float z, float radius, int damage) {
    if (!bigo_heli_up(g) || radius <= 0) return 0;
    float X[3], Y[3], Z[3], px = x - g->x, py = y - g->y, pz = z - g->z, near_ = 1e9f; axes(g, X, Y, Z);
    const float o[3] = { px * X[0] + py * X[1] + pz * X[2], px * Y[0] + py * Y[1] + pz * Y[2], px * Z[0] + py * Z[1] + pz * Z[2] };
    for (int i = 0; i < SHAPES; i++) { float a = o[0] - clampf(o[0], SHAPE[i].x0, SHAPE[i].x1), b = o[1] - clampf(o[1], SHAPE[i].y0, SHAPE[i].y1), c = o[2] - clampf(o[2], SHAPE[i].z0, SHAPE[i].z1), d = sqrtf(a * a + b * b + c * c); if (d < near_) near_ = d; }
    if (near_ > radius) return 0;
    return (int)((float)damage * (float)heli_rocket_pct() * 0.01f * (1.0f - 0.6f * near_ / radius));
}

/* ---- coming and going ------------------------------------------------------------------------------------------------------------------------------- */
static void put_slot(const BigoHeli *g, ServerState *s) {
    if (!g->slot) return;
    PlayerState *p = &s->players[g->slot]; p->x = g->x; p->y = g->y - 3.0f; p->z = g->z; p->yaw = g->yaw; p->pitch = 0; p->vx = p->vy = p->vz = 0; p->in_fwd = p->in_strafe = 0; p->on_ground = 1; p->body_scale = -1.0f; p->shield = 0;
}
static void set(BigoHeli *g, int state, unsigned now) { g->state = state; g->state_ms = now ? now : 1u; }
static void act(BigoHeli *g, int to, unsigned now) { g->act = to; g->act_ms = now ? now : 1u; }
static void gone(BigoHeli *g, ServerState *s) { if (g->slot) witness_ai_despawn_body(s, g->slot); g->slot = 0; g->state = HELI_NONE; g->act = HELI_FLIES; g->lit = 0; }
static int comes(BigoRun *r, ServerState *s, const BigoCity *city, float x, float y, float z, int level, unsigned now) {
    BigoHeli *g = &r->heli, keep = *g; int slot = witness_ai_spawn_heli(s, x, y, z); if (slot <= 0) return 0;
    memset(g, 0, sizeof *g); memcpy(g->bolt, keep.bolt, sizeof g->bolt); g->came = keep.came + 1; g->killed = keep.killed; g->rounds = keep.rounds; g->launched = keep.launched; g->hits = keep.hits;
    const PlayerState *h = &s->players[0]; PlayerState *p = &s->players[slot];
    g->slot = slot; g->x = x; g->y = y; g->z = z; g->level = level; g->yaw = atan2f(h->x - x, h->z - z) / RAD; g->side = h32(r->seed ^ now) & 1u ? 1 : -1; g->goal_x = x; g->goal_y = y; g->goal_z = z; g->spot_x = h->x; g->spot_z = h->z; g->spot_y = h->y;
    p->health = p->health_max = g->hp = g->max_hp = g->last_hp = heli_hp(r->story.on, level, bigo_run_secs(r, now)); p->shield = 0;
    r->alive[slot] = 1; r->kind[slot] = 9; set(g, HELI_COMES, now); put_slot(g, s); (void)city;
    return 1;
}
static void falls(BigoRun *r, ServerState *s, unsigned now) {
    BigoHeli *g = &r->heli; int yours = !witness_ai_killed_by_ai(g->slot) && !r->cars.not_yours[g->slot];
    if (yours) { r->kills++; bigo_run_pay(r, heli_xp(g->level), heli_flow()); if (r->story.on) bigo_story_earn(r, heli_cash(), now); }
    g->killed++; g->hp = 0; g->dead_ms = now ? now : 1u; g->act = HELI_FLIES; g->lit = 0; g->sees = 0;
    witness_ai_despawn_body(s, g->slot); g->slot = 0; g->next_ms = now + (unsigned)heli_gap_ms(r->story.on, g->level); set(g, HELI_FALLS, now);
    bigo_run_toast(r, now, "THE HELICOPTER IS DOWN"); if (r->blast) r->blast(g->x, g->y, g->z, 10.0f, now);
}

/* ---- where to be -------------------------------------------------------------------------------------------------------------------------------------- */
typedef struct { float x, y, z, vx, vz; int there, known, car; } Mark;
static int line_to(float x, float y, float z, const Mark *q) { float dx = q->x - x, dy = q->y + HUMANOID_CHEST - y, dz = q->z - z; return !blocked(x, y, z, dx * 0.97f, dy * 0.97f, dz * 0.97f, NULL); }
/* is there anything over it, up to where the towers end? How high the top of that is. (Under a bridge, between two floors of a house that is being
 * built, or inside one that has just come into the world: nowhere for a helicopter) */
static int under(float x, float y, float z, float *top) { float t = 1.0f; if (!blocked(x, y + 260.0f, z, 0, -260.0f, 0, &t) || t > 0.995f) return 0; if (top) *top = y + 260.0f * (1.0f - t); return 1; }
/* open air there: nothing within its rotor, up, down or to the sides */
static int open_air(float x, float y, float z) {
    float c = (float)heli_clear_u(); static const float D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, -0.7f, 0 }, { 0, 0.5f, 0 } };
    for (int i = 0; i < 6; i++) if (blocked(x, y, z, D[i][0] * c, D[i][1] * c, D[i][2] * c, NULL)) return 0;
    return 1;
}
static void post(BigoRun *r, const BigoCity *city, const Mark *q, unsigned now) {
    BigoHeli *g = &r->heli; float at = atan2f(g->x - q->x, g->z - q->z) / RAD, base = ground(city, q->x, q->z); if (q->y > base) base = q->y;
    g->post_ms = now + (unsigned)heli_post_ms(); if ((h32(now ^ 77u) & 3u) == 0u) g->side = -g->side;
    for (int i = 0; i < 30; i++) {      /* as low as it can, first where it was going anyway, then either way round */
        static const float TURN[6] = { 1, 0.5f, 1.6f, -1, 2.4f, 3.4f }; float a = (at + (float)(heli_round_deg() * g->side) * TURN[i % 6]) * RAD, m = (float)heli_round_u() * (i % 6 == 4 ? 0.75f : 1.0f), x = q->x + sinf(a) * m, z = q->z + cosf(a) * m, y = base + (float)heli_high_u(i / 6);
        if (!line_to(x, y, z, q) || !open_air(x, y, z) || under(x, y, z, NULL)) continue;
        g->goal_x = x; g->goal_y = y; g->goal_z = z; return;
    }
    float a = (at + (float)(heli_round_deg() * g->side)) * RAD; g->goal_x = q->x + sinf(a) * (float)heli_round_u(); g->goal_z = q->z + cosf(a) * (float)heli_round_u(); g->goal_y = base + (float)heli_high_u(3);      /* you are inside something: over it, and wait */
}
/* on its way: towards the goal, up over whatever is in the way, its nose at you when it is near */
static void flies(BigoHeli *g, const BigoCity *city, const Mark *q, float top, float dt) {
    float dx = g->goal_x - g->x, dy = g->goal_y - g->y, dz = g->goal_z - g->z, l = len2(dx, dz), slow = clampf(l / 26.0f, 0.0f, 1.0f), wx = l > 0.1f ? dx / l * top * slow : 0, wz = l > 0.1f ? dz / l * top * slow : 0, wy = clampf(dy * 1.4f, -(float)heli_climb() * 1.4f, (float)heli_climb()), roof;
    float v = len2(g->vx, g->vz), t = 1, near_ = 1; const float C = (float)heli_clear_u(); g->blocked = 0;
    /* what is ahead, along the way it goes and the way it wants to */
    float ax = v > 3.0f ? g->vx / v : l > 0.1f ? dx / l : 0, az = v > 3.0f ? g->vz / v : l > 0.1f ? dz / l : 0, far_ = C + v * 1.25f;
    for (int i = -1; i <= 1; i++) { float ox = az * 5.0f * (float)i, oz = -ax * 5.0f * (float)i; if (blocked(g->x + ox, g->y - 1.0f, g->z + oz, ax * far_, 0, az * far_, &t) && t < near_) near_ = t; }
    if (l > 4.0f && blocked(g->x, g->y - 1.0f, g->z, dx / l * C * 1.6f, 0, dz / l * C * 1.6f, &t) && t * C * 1.6f / far_ < near_) near_ = t * C * 1.6f / far_;
    if (v > 3.0f && under(g->x + g->vx * 0.7f, g->y - 2.0f, g->z + g->vz * 0.7f, NULL)) near_ = near_ < 0.35f ? near_ : 0.35f;
    if (near_ < 1.0f) { float room = near_ * far_ - C, k = clampf(room / (far_ - C + 0.01f), 0.0f, 1.0f); wx *= k; wz *= k; wy = (float)heli_climb(); g->blocked = 1; if (room < 1.0f) { wx = -ax * 10.0f; wz = -az * 10.0f; } }
    if (blocked(g->x, g->y, g->z, 0, -C, 0, &t)) { float up = (1.0f - t) * (float)heli_climb() * 1.6f; if (wy < up) wy = up; }
    float low = ground(city, g->x, g->z) + C; if (g->y < low && wy < 12.0f) wy = 12.0f;
    int in = under(g->x, g->y, g->z, &roof); if (in) { wx = wz = 0; wy = 60.0f; }      /* a house has come into the world round it: up and out */
    float ga = (float)heli_accel() * dt, gx = wx - g->vx, gz = wz - g->vz, gl = len2(gx, gz); if (gl > ga) { gx *= ga / gl; gz *= ga / gl; }
    float lat = dt > 1e-4f ? (gx * cosf(g->yaw * RAD) - gz * sinf(g->yaw * RAD)) / dt : 0, fwd = dt > 1e-4f ? (gx * sinf(g->yaw * RAD) + gz * cosf(g->yaw * RAD)) / dt : 0;
    g->vx += gx; g->vz += gz; g->vy += clampf(wy - g->vy, -36.0f * dt, (in ? 200.0f : 36.0f) * dt);
    if (!in && blocked(g->x, g->y, g->z, g->vx * dt + ax * 3.0f, 0, g->vz * dt + az * 3.0f, NULL)) { g->vx *= -0.2f; g->vz *= -0.2f; }      /* never into it */
    if (!in && g->vy < 0 && blocked(g->x, g->y, g->z, 0, g->vy * dt - 3.5f, 0, NULL)) g->vy = 0;
    g->x += g->vx * dt; g->y += g->vy * dt; g->z += g->vz * dt;
    float hx = q->x - g->x, hz = q->z - g->z, m = len2(hx, hz), look = (g->state == HELI_LEAVES || !q->known || m > (float)heli_far_u()) && v > 8.0f ? atan2f(g->vx, g->vz) / RAD : atan2f(hx, hz) / RAD, off = wrap(look - g->yaw), most = (float)heli_turn() * dt;
    g->yaw = wrap(g->yaw + clampf(off * clampf(dt * 5.0f, 0, 1), -most, most));
    float want_p = clampf(fwd * 0.42f + (g->vx * sinf(g->yaw * RAD) + g->vz * cosf(g->yaw * RAD)) * 0.20f, -14.0f, 24.0f), want_b = clampf(-lat * 0.55f - (g->vx * cosf(g->yaw * RAD) - g->vz * sinf(g->yaw * RAD)) * 0.16f, -26.0f, 26.0f);
    if (g->act == HELI_GUN) want_p += 6.0f;
    g->pitch += (want_p - g->pitch) * clampf(dt * 2.6f, 0, 1); g->bank += (want_b - g->bank) * clampf(dt * 2.6f, 0, 1);
}

/* ---- the gun ------------------------------------------------------------------------------------------------------------------------------------------ */
static void hurt_hero(BigoRun *r, ServerState *s, int amount, float ax, float az, unsigned now) {
    PlayerState *h = &s->players[0]; int car = bigo_cars_driven(s); if (h->state == STATE_DEAD || amount <= 0) return;
    if (car >= 0) { s->buggies[car].health -= amount * 2; if (s->buggies[car].health < 0) s->buggies[car].health = 0; }
    if (now < r->will_until_ms) return;
    witness_ai_hurt_hero(s, car >= 0 ? amount / 3 : amount, ax, az, now); r->heli_hit_ms = now;
}
static void gun(BigoRun *r, ServerState *s, const BigoCity *city, const Mark *q, unsigned now, float dt) {
    BigoHeli *g = &r->heli; const PlayerState *h = &s->players[0]; int t = (int)(now - g->act_ms), wind = heli_gun_wind_ms(g->level); float mz[3]; bigo_heli_muzzle(g, mz);
    if (t < wind) {      /* the barrels turn, and the ring says where it will begin: short of you, on its side */
        float dx = q->x - g->x, dz = q->z - g->z, d = len2(dx, dz) + 0.01f, k = clampf((d - (float)heli_gun_short_u()) / d, 0.15f, 1.0f);
        g->aim_x = g->x + dx * k; g->aim_z = g->z + dz * k; g->aim_y = ground(city, g->aim_x, g->aim_z); g->shot_ms = now; return;
    }
    {   float dx = q->x - g->aim_x, dz = q->z - g->aim_z, d = len2(dx, dz), step = (float)heli_gun_chase(g->level) * dt; if (!g->sees) step *= 0.35f; if (step > d) step = d; if (d > 0.01f) { g->aim_x += dx / d * step; g->aim_z += dz / d * step; } g->aim_y = ground(city, g->aim_x, g->aim_z); }
    for (int n = 0; n < 8 && (int)(now - g->shot_ms) >= heli_gun_gap_ms(); n++) {
        g->shot_ms += (unsigned)heli_gun_gap_ms(); g->rounds++;
        unsigned v = h32((unsigned)g->rounds * 7919u); float a = (float)(v & 1023u) * 0.00614f, w = (float)(v >> 10 & 255u) / 255.0f * 2.8f, x = g->aim_x + sinf(a) * w, z = g->aim_z + cosf(a) * w, y = h->y > g->aim_y + 6.0f ? h->y + 1.0f : g->aim_y, at = 1.0f;
        float dx = x - mz[0], dy = y + 0.3f - mz[1], dz = z - mz[2]; if (blocked(mz[0], mz[1], mz[2], dx, dy, dz, &at) && at < 0.96f) { x = mz[0] + dx * at; y = mz[1] + dy * at; z = mz[2] + dz * at; }      /* a roof is in the way */
        else at = 1.0f;
        float ex = h->x - x, ez = h->z - z; int hit = at >= 1.0f && g->sees && len2(ex, ez) < (float)heli_gun_wide_dm() * 0.1f && h->state != STATE_DEAD && !(h->cover.on && h->cover.hidden);
        bigo_run_fx(r, BIGO_FX_SHOT, mz[0], mz[1], mz[2], x, y, z, (float)hit, now, 110u);
        if (hit) { hurt_hero(r, s, heli_gun_damage(), h->x - g->x, h->z - g->z, now); g->hits++; }
        for (int i = 1; at >= 1.0f && i < MAX_CLIENTS; i++) { int k = bigo_run_target_kind(s, i); if (k != 1 && k != 3) continue; const PlayerState *z1 = &s->players[i]; if (len2(z1->x - x, z1->z - z) < 2.6f && fabsf(z1->y - y) < 7.0f) witness_ai_npc_hit(s, i, heli_gun_damage() * 6, dx, dz, now); }
    }
    if (t > wind + heli_gun_ms(g->level) || h->state == STATE_DEAD) { act(g, HELI_FLIES, now); g->rest_ms = now + (unsigned)heli_rest_ms(g->level); }
}

/* ---- the missiles --------------------------------------------------------------------------------------------------------------------------------------- */
static void leaves(BigoRun *r, const BigoCity *city, const Mark *q, int i, unsigned now) {
    BigoHeli *g = &r->heli; HeliBolt *b = NULL; for (int k = 0; k < HELI_BOLTS && !b; k++) if (!g->bolt[k].on) b = &g->bolt[k]; if (!b) return;
    float d = len2(q->x - g->x, q->z - g->z), at = 1.0f, o[3]; int ms = heli_missile_ms((int)d); unsigned v = h32((unsigned)g->launched * 40503u ^ r->seed); float lead = (float)heli_missile_lead(i) * 0.01f * (float)ms * 0.001f, a = (float)(v % 628u) * 0.01f, w = (float)heli_missile_wide_u(i);
    memset(b, 0, sizeof *b); out_of(g, i & 1 ? 4.6f : -4.6f, -1.2f, 1.6f, o); b->x = b->x0 = o[0]; b->y = b->y0 = o[1]; b->z = b->z0 = o[2];
    b->to_x = q->x + q->vx * lead + sinf(a) * w; b->to_z = q->z + q->vz * lead + cosf(a) * w; b->to_y = ground(city, b->to_x, b->to_z); if (q->y > b->to_y + 5.0f && lead == 0 && w == 0) b->to_y = q->y;      /* you stand on something */
    float dx = b->to_x - b->x0, dy = b->to_y + 0.6f - b->y0, dz = b->to_z - b->z0; if (blocked(b->x0, b->y0, b->z0, dx, dy, dz, &at) && at < 0.97f) { b->to_x = b->x0 + dx * at; b->to_y = b->y0 + dy * at; b->to_z = b->z0 + dz * at; ms = (int)((float)ms * (0.35f + 0.65f * at)); }
    b->on = 1; b->t0 = now; b->t1 = now + (unsigned)ms; g->launched++;
}
static void bolts(BigoRun *r, ServerState *s, unsigned now) {
    BigoHeli *g = &r->heli;
    for (int k = 0; k < HELI_BOLTS; k++) {
        HeliBolt *b = &g->bolt[k]; if (!b->on) continue;
        float u = clampf((float)(int)(now - b->t0) / (float)(int)(b->t1 - b->t0), 0, 1), e = u * (0.25f + 0.75f * u), sag = 9.0f * u * (1.0f - u);      /* it drops off the rail, and then it goes */
        b->x = b->x0 + (b->to_x - b->x0) * e; b->y = b->y0 + (b->to_y - b->y0) * e - sag; b->z = b->z0 + (b->to_z - b->z0) * e;
        if (until(b->t1, now) > 0) continue;
        int hp = s->players[0].health + s->players[0].shield; b->on = 0; bigo_squad_blast(r, s, b->to_x, b->to_y, b->to_z, (float)heli_missile_u(), heli_missile_damage(g->level ? g->level : 4), now); if (s->players[0].health + s->players[0].shield < hp) { g->hits++; r->heli_hit_ms = now; }
    }
}

/* ---- every frame ------------------------------------------------------------------------------------------------------------------------------------------ */
void bigo_heli_tick(BigoRun *r, ServerState *s, const BigoCity *city, int hunt, int level, int blind, float last_x, float last_z, unsigned now, float dt) {
    BigoHeli *g = &r->heli; const PlayerState *h = &s->players[0]; Mark q; memset(&q, 0, sizeof q); if (dt > 0.1f) dt = 0.1f;
    int want = hunt && level >= heli_from() && g_feel != NULL, car = bigo_cars_driven(s);
    bolts(r, s, now);
    q.there = h->state != STATE_DEAD && h->health > 0; q.x = h->x; q.y = h->y; q.z = h->z; q.vx = h->vx * 62.5f; q.vz = h->vz * 62.5f; q.car = car >= 0; q.known = 1; if (car >= 0) { q.vx = s->buggies[car].vx * 62.5f; q.vz = s->buggies[car].vz * 62.5f; }
    if (g->state == HELI_NONE || g->state == HELI_WRECK) {
        if (g->state == HELI_WRECK && now - g->dead_ms > (unsigned)heli_wreck_ms()) g->state = HELI_NONE;
        if (!want) { if (!hunt || level < heli_from()) g->next_ms = 0; return; }
        if (!g->next_ms) g->next_ms = now + (unsigned)heli_first_ms(r->story.on);
        if (until(g->next_ms, now) > 0 || !q.there || bigo_rig_fighting(&r->rig) || bigo_duck_fighting(&r->duck) || (r->story.on && r->story.at == BIGO_AT_BED)) return;
        for (int t = 0; t < 8; t++) {
            float a = (float)(h32(r->seed ^ now ^ (unsigned)t * 91u) % 628u) * 0.01f, x = q.x + sinf(a) * (float)heli_come_u(), z = q.z + cosf(a) * (float)heli_come_u(), y = q.y + 235.0f; if (!open_air(x, y, z)) continue;
            if (comes(r, s, city, x, y, z, level, now)) { bigo_run_toast(r, now, "THEY HAVE A HELICOPTER"); bigo_squad_say(r, SAY_HELI, now); }
            break;
        }
        return;
    }
    if (g->state == HELI_FALLS) {      /* round and round, and down */
        g->spin += (float)heli_spin() * dt; g->yaw = wrap(g->yaw + g->spin * clampf((float)(now - g->state_ms) / 1200.0f, 0.2f, 1.0f) * dt); g->vy -= 24.0f * dt; g->vx *= 1.0f - 0.25f * dt; g->vz *= 1.0f - 0.25f * dt; g->pitch += (16.0f - g->pitch) * dt; g->bank += (22.0f - g->bank) * dt;
        float d[3] = { g->vx * dt, g->vy * dt, g->vz * dt }, t = 1, n[3], o[3] = { g->x, g->y, g->z }, reach = 1.0f + 3.0f / (sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + 0.01f); const float e[3] = { d[0] * reach, d[1] * reach, d[2] * reach }; int met = g_feel && g_feel(o, e, &t, n), side = met && n[1] < 0.5f;
        if (side) { g->vx = g->vz = 0; d[0] = d[2] = 0; }      /* along a wall it goes on down */
        g->x += d[0]; g->y += d[1]; g->z += d[2];
        if ((met && !side) || g->y < ground(city, g->x, g->z) + 2.6f || now - g->state_ms > (unsigned)heli_fall_ms()) {
            g->y = met && !side ? o[1] + e[1] * t + 2.2f : ground(city, g->x, g->z) + 2.2f; g->vx = g->vy = g->vz = 0; g->pitch = 7.0f; g->bank = 15.0f; set(g, HELI_WRECK, now); g->dead_ms = now;
            bigo_squad_blast(r, s, g->x, g->y - 1.5f, g->z, (float)heli_fall_u(), heli_fall_damage(), now); r->heli_hit_ms = now;
            float dx = h->x - g->x, dz = h->z - g->z, base = atan2f(dx, dz); for (int k = 0; k < heli_packs(); k++) { float a = base + ((float)k - 0.5f) * 0.7f, x = g->x + sinf(a) * 15.0f, z = g->z + cosf(a) * 15.0f; shield_packs_drop(x, ground(city, x, z) + 1.0f, z, h->x, h->z); r->packs_dropped++; }
            if (!r->launcher && !r->launcher_drop.strain) { float x = g->x + sinf(base) * 19.0f, z = g->z + cosf(base) * 19.0f; r->launcher_drop = (BigoStrand){ 1, x, ground(city, x, z) + 1.0f, z, 0 }; }
        }
        return;
    }
    PlayerState *p = &s->players[g->slot];
    if (!p->active || witness_ai_role_for_player(g->slot) != WITNESS_AI_ROLE_HELI) { g->slot = 0; g->state = HELI_NONE; return; }      /* a reset */
    if (p->health < g->last_hp) { int took = g->last_hp - p->health; if (took > heli_hit_cap()) { p->health = g->last_hp - heli_hit_cap(); if (p->health > 0) p->state = STATE_ALIVE; } g->hurt_ms = now ? now : 1u; }
    g->hp = g->last_hp = p->health;
    if (p->health <= 0 || p->state == STATE_DEAD) { falls(r, s, now); return; }
    float cold = until(r->z_chill_ms[g->slot], now) > 0 || until(r->z_frost_ms[g->slot], now) > 0 || (r->freeze_until_ms && until(r->freeze_until_ms, now) > 0) ? 0.6f : 1.0f;

    /* does it see you */
    if (now >= g->see_ms) {
        g->see_ms = now + 160u; float dx = q.x - g->x, dy = q.y - g->y, dz = q.z - g->z, d = sqrtf(dx * dx + dy * dy + dz * dz), sx = q.x - g->spot_x, sz = q.z - g->spot_z;
        g->sees = q.there && !r->sea.under && d < (float)heli_sight_u() && (!blind || len2(sx, sz) < (float)heli_spot_u()) && line_to(g->x, g->y - 2.5f, g->z, &q); if (g->sees) g->seen_ms = now;
    }
    if (blind && !g->sees) { q.known = 0; q.x = last_x; q.z = last_z; q.y = ground(city, last_x, last_z); q.vx = q.vz = 0; }
    {   /* the light: on you, or round and round where you were */
        float a = (float)(now % 9000u) / 9000.0f * 6.2832f, m = q.known ? 0.0f : 22.0f + 16.0f * sinf((float)now * 0.0007f), tx = q.x + sinf(a) * m, tz = q.z + cosf(a) * m, dx = tx - g->spot_x, dz = tz - g->spot_z, d = len2(dx, dz), step = (float)heli_spot_speed() * (q.known ? 2.2f : 1.0f) * dt;
        step = step > d ? d : step;
        if (d > 0.01f) { g->spot_x += dx / d * step; g->spot_z += dz / d * step; } g->spot_y = ground(city, g->spot_x, g->spot_z); g->lit = g->state == HELI_FIGHTS;
    }
    float m = len2(q.x - g->x, q.z - g->z);
    if (!want || !q.there) { if (g->state != HELI_LEAVES && (!hunt || level < heli_from())) { set(g, HELI_LEAVES, now); act(g, HELI_FLIES, now); g->lit = 0; } }
    else if (g->state == HELI_LEAVES) set(g, HELI_COMES, now);      /* you have done it again */
    if (g->state == HELI_LEAVES) {
        float dx = g->x - h->x, dz = g->z - h->z, d = len2(dx, dz) + 0.01f; g->goal_x = g->x + dx / d * 120.0f; g->goal_z = g->z + dz / d * 120.0f; g->goal_y = h->y + 235.0f;
        if (d > (float)heli_gone_u() || now - g->state_ms > 16000u) { gone(g, s); g->next_ms = 0; return; }
    } else {
        if (g->state == HELI_COMES && m < 95.0f) { set(g, HELI_FIGHTS, now); g->rest_ms = now + 900u; g->post_ms = 0; }
        if (g->state == HELI_FIGHTS && m > (float)heli_far_u() * 1.7f) set(g, HELI_COMES, now);
        if (g->state == HELI_COMES) { g->goal_x = q.x; g->goal_z = q.z; g->goal_y = q.y + (m > 125.0f ? 235.0f : 90.0f); }
        else {
            float ox = g->goal_x - q.x, oz = g->goal_z - q.z, off = len2(ox, oz); int lost = !g->sees && now - g->seen_ms > 900u && q.known;
            if (until(g->post_ms, now) <= 0 || off > (float)heli_round_u() * 1.6f || off < (float)heli_round_u() * 0.4f || (lost && until(g->post_ms, now) < heli_post_ms() - 1100)) post(r, city, &q, now);
        }
    }
    flies(g, city, &q, (float)heli_speed(g->state == HELI_COMES ? (m > (float)heli_far_u() ? 0 : 1) : g->state == HELI_LEAVES ? 3 : g->act == HELI_GUN ? 2 : m > (float)heli_far_u() * 0.8f ? 0 : 1) * cold, dt);
    put_slot(g, s);
    if (g->state != HELI_FIGHTS) return;
    if (g->act == HELI_GUN) gun(r, s, city, &q, now, dt);
    else if (g->act == HELI_MISSILES) {
        if ((int)(now - g->salvo_ms) >= heli_missile_gap_ms()) { leaves(r, city, &q, g->salvo, now); g->salvo++; g->salvo_ms = now; if (g->salvo >= heli_missiles(g->level)) { act(g, HELI_FLIES, now); g->rest_ms = now + (unsigned)heli_rest_ms(g->level) + 900u; } }
    } else if (g->sees && q.there && until(g->rest_ms, now) <= 0 && m > (float)heli_near_u() && fabsf(wrap(atan2f(q.x - g->x, q.z - g->z) / RAD - g->yaw)) < (float)heli_nose_deg()) {
        int what = heli_choose(g->acts++, q.car); act(g, what == 1 ? HELI_GUN : HELI_MISSILES, now); g->salvo = 0; g->salvo_ms = now - 100000u;
    }
}
void bigo_heli_clear(BigoRun *r, ServerState *s) { gone(&r->heli, s); memset(r->heli.bolt, 0, sizeof r->heli.bolt); r->heli.next_ms = 0; }
int bigo_heli_debug(BigoRun *r, ServerState *s, const BigoCity *city, float x, float y, float z, int level, unsigned now) { gone(&r->heli, s); return comes(r, s, city, x, y, z, level, now); }
