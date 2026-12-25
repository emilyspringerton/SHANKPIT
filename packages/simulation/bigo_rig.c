/* bigo_rig.c -- see bigo_rig.h. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "shield_packs.h"
#include "../world/bigo_ground.h"

#include <math.h>
#include <string.h>

/* PARENA, generated into bigo_rig_rules.c */
int rig_seek_m(void); int rig_forget_m(void); int rig_wake_m(void); int rig_leash_m(void); int rig_lose_m(void); int rig_lose_ms(void);
int rig_mend_after_ms(void); int rig_mend_permille(void); int rig_hp(int); int rig_mad(int, int); int rig_rise_ms(void);
int rig_step_ms(int); int rig_step_m(int); int rig_turn_deg(int); int rig_close_m(void); int rig_foot_dm(void); int rig_foot_damage(void); int rig_foot_hull(void);
int rig_stomp_wind_ms(int); int rig_stomp_lift_pct(void); int rig_stomp_reach_m(void); int rig_stomp_damage(void);
int rig_ring_m(int); int rig_ring_speed(void); int rig_ring_damage(int); int rig_ring_clear_dm(void);
int rig_gun_wind_ms(int); int rig_gun_ms(int); int rig_gun_gap_ms(void); int rig_gun_damage(void); int rig_gun_chase_m(int); int rig_gun_wide_dm(void); int rig_gun_m(void);
int rig_leap_wind_ms(void); int rig_leap_air_ms(void); int rig_leap_arc_m(void); int rig_leap_damage(void); int rig_leap_radius_m(void);
int rig_choose(int dist, int mad, int sees, int stomp_in, int gun_in, int leap_in); int rig_rest_ms(int kind, int mad);
int rig_ram_damage(int kmh); int rig_ram_hull(int kmh); int rig_ram_min_kmh(void);
int rig_xp(int need); int rig_flow(void); int rig_packs(void); int rig_wreck_ms(void); int rig_fall_ms(void);

#define RAD 0.0174533f
/* the shape of him, in metres. He is about fifty tall with his stacks */
#define HIP_W    6.2f     /* half of him, hip to hip */
#define HIP_UP   21.5f    /* his hips over the ground, standing */
#define HIP_DOWN 9.0f     /* and on his knees */
#define THIGH    12.6f
#define SHIN     12.0f
#define ANKLE    3.0f
#define STANCE   7.5f     /* a foot to the side of him */

static float len2(float x, float z) { return sqrtf(x * x + z * z); }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float ease(float u) { u = clampf(u, 0, 1); return u * u * (3.0f - 2.0f * u); }
static float wrap(float d) { while (d > 180.0f) d -= 360.0f; while (d < -180.0f) d += 360.0f; return d; }
static float toward(float v, float to, float step) { return v < to ? (v + step > to ? to : v + step) : (v - step < to ? to : v - step); }

const char *bigo_rig_name(void) { return "BIG RIG"; }
int bigo_rig_fighting(const BigoRig *g) { return g->state == BIGO_RIG_RISING || g->state == BIGO_RIG_FIGHT; }

/* ---- his joints ------------------------------------------------------------------------------------------------------------ */
static void at(float o[3], const float base[3], float yaw, float side, float up, float fwd) {   /* side = to his right */
    float s = sinf(yaw * RAD), c = cosf(yaw * RAD);
    o[0] = base[0] + s * fwd - c * side; o[1] = base[1] + up; o[2] = base[2] + c * fwd + s * side;
}
/* the joint between two bones from a to b: bent to the side of (bx, by, bz) */
static void bend(float o[3], const float a[3], const float b[3], float la, float lb, float bx, float by, float bz) {
    float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + 0.0001f;
    float cl = clampf(l, fabsf(la - lb) + 0.01f, la + lb - 0.01f), k = (la * la - lb * lb + cl * cl) / (2.0f * cl), h = la * la - k * k;
    h = h > 0.0f ? sqrtf(h) : 0.0f;
    for (int i = 0; i < 3; i++) d[i] /= l;
    float t = bx * d[0] + by * d[1] + bz * d[2], n[3] = { bx - t * d[0], by - t * d[1], bz - t * d[2] }, m = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 0.0001f;
    k *= l / cl;
    for (int i = 0; i < 3; i++) o[i] = a[i] + d[i] * k + n[i] / m * h;
}

void bigo_rig_pose(const BigoRig *g, BigoRigPose *p) {
    memset(p, 0, sizeof *p);
    p->yaw = g->yaw; p->top_yaw = g->yaw + g->twist; p->lean = g->lean;
    const float base[3] = { g->x, g->y, g->z };
    float up = HIP_UP + (HIP_DOWN - HIP_UP) * g->crouch, l = g->lean * RAD, fs = sinf(g->yaw * RAD), fc = cosf(g->yaw * RAD);
    at(p->hips, base, g->yaw, 0, up, -2.0f * g->crouch);
    at(p->chest, p->hips, p->top_yaw, 0, 10.5f * cosf(l), 10.5f * sinf(l) + 0.5f);
    at(p->cab, p->hips, p->top_yaw, 0, 19.0f * cosf(l), 19.0f * sinf(l) + 0.5f);
    for (int i = 0; i < 2; i++) {
        float side = i ? 1.0f : -1.0f;
        at(p->hip[i], p->hips, g->yaw, side * HIP_W, -1.0f, 0);
        p->ankle[i][0] = g->foot_x[i]; p->ankle[i][1] = g->foot_y[i] + ANKLE; p->ankle[i][2] = g->foot_z[i];
        bend(p->knee[i], p->hip[i], p->ankle[i], THIGH, SHIN, fs, 0.35f, fc);   /* knees forward */
        at(p->shoulder[i], p->hips, p->top_yaw, side * 12.8f, 16.2f * cosf(l), 16.2f * sinf(l));
    }
    /* the left arm swings against the legs; on his knees both fists are on the ground */
    float ss = sinf(p->top_yaw * RAD), sc = cosf(p->top_yaw * RAD);
    float swing = ((g->foot_x[1] - g->foot_x[0]) * fs + (g->foot_z[1] - g->foot_z[0]) * fc) * 0.42f;
    for (int i = 0; i < 2; i++) {
        float side = i ? 1.0f : -1.0f, sw = i ? -swing : swing, down = 14.5f - 2.0f * g->crouch, rest[3], aim[3];
        sw = clampf(sw, -9.0f, 9.0f);
        at(rest, p->shoulder[i], p->top_yaw, side * 3.4f, -down + fabsf(sw) * 0.18f, 3.0f + sw + 4.0f * g->crouch);
        float k = i ? g->arm : 0.0f, ap = g->aim_pitch * RAD;
        at(aim, p->shoulder[i], p->top_yaw, side * 1.0f, 15.0f * sinf(ap) - 2.0f, 15.0f * cosf(ap));
        for (int a = 0; a < 3; a++) p->hand[i][a] = rest[a] + (aim[a] - rest[a]) * k;
        bend(p->elbow[i], p->shoulder[i], p->hand[i], 9.0f, 9.0f, -ss + sc * -side * 0.7f, -0.5f, -sc - ss * -side * 0.7f);   /* elbows back and out */
    }
    float d[3] = { p->hand[1][0] - p->elbow[1][0], p->hand[1][1] - p->elbow[1][1], p->hand[1][2] - p->elbow[1][2] }, m = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + 0.001f;
    for (int a = 0; a < 3; a++) p->muzzle[a] = p->hand[1][a] + d[a] / m * 9.0f;
}

/* ---- being hit --------------------------------------------------------------------------------------------------------------- */
/* a ray against a bar with round ends */
static float ray_bar(const float o[3], const float d[3], const float a[3], const float b[3], float r) {
    float ba[3], oa[3], baba = 0, bard = 0, baoa = 0, rdoa = 0, oaoa = 0;
    for (int i = 0; i < 3; i++) { ba[i] = b[i] - a[i]; oa[i] = o[i] - a[i]; baba += ba[i] * ba[i]; bard += ba[i] * d[i]; baoa += ba[i] * oa[i]; rdoa += d[i] * oa[i]; oaoa += oa[i] * oa[i]; }
    float qa = baba - bard * bard, qb = baba * rdoa - baoa * bard, qc = baba * oaoa - baoa * baoa - r * r * baba, h = qb * qb - qa * qc;
    if (qa > 0.0001f && h >= 0.0f) {
        float t = (-qb - sqrtf(h)) / qa, y = baoa + t * bard;
        if (y > 0.0f && y < baba) return t;
    }
    float best = -1.0f;
    for (int e = 0; e < 2; e++) {
        float bb = 0, cc = -r * r;
        for (int i = 0; i < 3; i++) { float q = e ? o[i] - b[i] : oa[i]; bb += d[i] * q; cc += q * q; }
        float hh = bb * bb - cc;
        if (hh > 0.0f) { float t = -bb - sqrtf(hh); if (t > 0.0f && (best < 0.0f || t < best)) best = t; }
    }
    return best;
}
typedef struct { float a[3], b[3], r; int part; } Bar;
static int bars(const BigoRig *g, Bar *o) {
    BigoRigPose p; int n = 0;
    bigo_rig_pose(g, &p);
#define BAR(A, B, R, P) do { memcpy(o[n].a, A, sizeof o[n].a); memcpy(o[n].b, B, sizeof o[n].b); o[n].r = R; o[n].part = P; n++; } while (0)
    float l[3], r[3];
    at(l, p.cab, p.top_yaw, -4.6f, 2.6f, 5.4f); at(r, p.cab, p.top_yaw, 4.6f, 2.6f, 5.4f); BAR(l, r, 2.5f, 2);   /* the windscreen, before what it is set in */
    at(l, p.cab, p.top_yaw, -5.0f, 1.5f, 0.0f); at(r, p.cab, p.top_yaw, 5.0f, 1.5f, 0.0f); BAR(l, r, 4.6f, 1);
    at(l, p.chest, p.top_yaw, -4.2f, 0.0f, 1.0f); at(r, p.chest, p.top_yaw, 4.2f, 0.0f, 1.0f); BAR(l, r, 6.8f, 1);
    at(l, p.hips, p.yaw, -5.0f, 0.0f, 0.0f); at(r, p.hips, p.yaw, 5.0f, 0.0f, 0.0f); BAR(l, r, 3.8f, 1);
    for (int i = 0; i < 2; i++) {
        BAR(p.hip[i], p.knee[i], 3.2f, 1); BAR(p.knee[i], p.ankle[i], 3.8f, 1);
        at(l, p.ankle[i], p.yaw, 0, -0.5f, -3.0f); at(r, p.ankle[i], p.yaw, 0, -0.5f, 5.0f); BAR(l, r, 3.4f, 1);
        BAR(p.shoulder[i], p.elbow[i], 3.4f, 1); BAR(p.elbow[i], p.hand[i], 3.0f, 1);
    }
    BAR(p.hand[1], p.muzzle, 2.0f, 1);
#undef BAR
    return n;
}
int bigo_rig_ray(const BigoRig *g, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist) {
    if (g->state == BIGO_RIG_NONE || g->state == BIGO_RIG_DOWN) return 0;
    const float o[3] = { ox, oy, oz }, d[3] = { dx, dy, dz };
    Bar b[24]; int n = bars(g, b), part = 0;
    float best = max_dist;
    for (int i = 0; i < n; i++) {
        float t = ray_bar(o, d, b[i].a, b[i].b, b[i].r);
        if (t < 0.0f || t >= best) continue;
        best = t; part = b[i].part;
    }
    if (part && dist) *dist = best;
    return part;
}
static float point_bar(const float q[3], const Bar *b) {
    float ba[3], t = 0, l = 0.0001f, s = 0;
    for (int i = 0; i < 3; i++) { ba[i] = b->b[i] - b->a[i]; t += (q[i] - b->a[i]) * ba[i]; l += ba[i] * ba[i]; }
    t = clampf(t / l, 0, 1);
    for (int i = 0; i < 3; i++) { float e = q[i] - b->a[i] - ba[i] * t; s += e * e; }
    return sqrtf(s) - b->r;
}
int bigo_rig_splash(const BigoRig *g, float x, float y, float z, float radius, int damage) {
    if (g->state == BIGO_RIG_NONE || g->state == BIGO_RIG_DOWN || radius <= 0.0f) return 0;
    const float q[3] = { x, y, z };
    Bar b[24]; int n = bars(g, b); float near_m = 1e9f;
    for (int i = 0; i < n; i++) { float d = point_bar(q, &b[i]); if (d < near_m) near_m = d; }
    if (near_m > radius) return 0;
    if (near_m < 0.0f) near_m = 0.0f;
    return (int)((float)damage * (1.0f - near_m / radius * 0.6f));
}

/* ---- his lot ------------------------------------------------------------------------------------------------------------------- */
static int floordiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
int bigo_city_district_period(void);
void bigo_rig_lot(const BigoCity *c, int cx, int cz, float *x0, float *z0, float *x1, float *z1) {
    int n = bigo_city_district_period();
    *x0 = (float)(cx * n * c->pitch) + bigo_street_half(c, 1, cx * n); *z0 = (float)(cz * n * c->pitch) + bigo_street_half(c, 0, cz * n);
    *x1 = (float)((cx + 1) * n * c->pitch) - bigo_street_half(c, 1, (cx + 1) * n); *z1 = (float)((cz + 1) * n * c->pitch) - bigo_street_half(c, 0, (cz + 1) * n);
}
static int is_lot(const BigoCity *c, int cx, int cz) {
    int n = bigo_city_district_period();
    return bigo_city_district_of(c, cx * n, cz * n) == BIGO_DISTRICT_PARK;
}
static int is_clear(const BigoRig *g, int cx, int cz) {
    for (int i = 0; i < g->clears && i < BIGO_RIG_LOTS; i++) if (g->cleared[i][0] == cx && g->cleared[i][1] == cz) return 1;
    return 0;
}
/* how far (x, z) is outside of a lot; 0 = in it */
static float outside(const BigoCity *c, int cx, int cz, float x, float z) {
    float x0, z0, x1, z1;
    bigo_rig_lot(c, cx, cz, &x0, &z0, &x1, &z1);
    float dx = x < x0 ? x0 - x : x > x1 ? x - x1 : 0.0f, dz = z < z0 ? z0 - z : z > z1 ? z - z1 : 0.0f;
    return len2(dx, dz);
}
static int nearest(const BigoRig *g, const BigoCity *c, float x, float z, float max_m, int *cx, int *cz) {
    int cell = bigo_city_district_period() * c->pitch, r = (int)(max_m / (float)cell) + 1;
    int mx = floordiv((int)floorf(x), cell), mz = floordiv((int)floorf(z), cell), found = 0;
    float best = max_m;
    for (int i = mx - r; i <= mx + r; i++) for (int j = mz - r; j <= mz + r; j++) {
        if (!is_lot(c, i, j) || is_clear(g, i, j)) continue;
        float d = outside(c, i, j, x, z);
        if (d > best || (found && d == best)) continue;
        best = d; *cx = i; *cz = j; found = 1;
    }
    return found;
}
int bigo_rig_nearest(const BigoRig *g, const BigoCity *c, float x, float z, float max_m, float *lx, float *lz) {
    int cx = 0, cz = 0; float x0, z0, x1, z1;
    if (!nearest(g, c, x, z, max_m, &cx, &cz)) return 0;
    bigo_rig_lot(c, cx, cz, &x0, &z0, &x1, &z1);
    *lx = (x0 + x1) * 0.5f; *lz = (z0 + z1) * 0.5f;
    return 1;
}
/* may his middle be there? In his lot, or a little way into the street round it, and never on somebody's building */
static int may_stand(const BigoRig *g, const BigoCity *c, float x, float z) {
    if (outside(c, g->cell_x, g->cell_z, x, z) > (float)rig_leash_m()) return 0;
    for (int k = 0; k < 4; k++) {
        float px = x + (k & 1 ? 10.0f : -10.0f), pz = z + (k & 2 ? 10.0f : -10.0f), y;
        int i = (int)floorf(px / (float)c->pitch + 0.5f), j = (int)floorf(pz / (float)c->pitch); if (fabsf(px - (float)(i * c->pitch)) < 17.0f && bigo_highway_sunk(c, i, j, pz - (float)(j * c->pitch)) > 1.0f) return 0;      /* the highway's cutting, and its bridges would not bear him */
        if (!bigo_city_street_y(c, px, pz, &y) && bigo_city_district_of(c, bigo_city_block_of(c, px), bigo_city_block_of(c, pz)) != BIGO_DISTRICT_PARK) return 0;
    }
    return 1;
}
static float ground(const BigoRig *g, const BigoCity *c, float x, float z) { return c ? bigo_city_ground_y(c, x, z) : g->y; }

/* ---- his weight on things ------------------------------------------------------------------------------------------------------------ */
static void shake(BigoRig *g, int force, unsigned now_ms) { g->shook = force; g->shook_ms = now_ms; }
static void hurt_hero(BigoRun *r, ServerState *s, int amount, float ax, float az, float up, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    int car = bigo_cars_driven(s);
    if (h->state == STATE_DEAD || amount <= 0) return;
    if (car >= 0) { s->buggies[car].health -= amount * 2; if (s->buggies[car].health < 0) s->buggies[car].health = 0; }
    if (now_ms < r->will_until_ms) return;                /* Unbreakable Will */
    witness_ai_hurt_hero(s, car >= 0 ? amount / 3 : amount, ax, az, now_ms);
    r->rig_hit_ms = now_ms;
    if (up > 0.0f && !h->in_vehicle) {                    /* thrown */
        float l = len2(ax, az) + 0.01f;
        h->vx += ax / l * up * 1.4f; h->vz += az / l * up * 1.4f; h->vy = up; h->on_ground = 0;
    }
}
/* everything within rad of (x, z) on the ground there: flat, whoever's it is. You take `amount` */
static void crush(BigoRun *r, ServerState *s, float x, float y, float z, float rad, int amount, unsigned now_ms) {
    BigoRig *g = &r->rig;
    PlayerState *h = &s->players[0];
    float dx = h->x - x, dz = h->z - z;
    if (len2(dx, dz) < rad + 1.0f && fabsf(h->y - y) < 9.0f && !h->in_vehicle) hurt_hero(r, s, amount, dx, dz, 0.55f, now_ms);
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &s->players[i];
        if (i == g->slot || !bigo_run_target_kind(s, i) || p->in_vehicle) continue;
        dx = p->x - x; dz = p->z - z;
        if (len2(dx, dz) < rad + 1.0f && fabsf(p->y - y) < 9.0f) witness_ai_npc_hit(s, i, 9999, dx, dz, now_ms);   /* (you led them there: it counts) */
    }
    for (int k = 0; k < BIGO_CLONES_MAX; k++) {
        BigoClone *q = &r->clones[k];
        if (q->active && len2(q->x - x, q->z - z) < rad + 1.0f) q->hp = 0;
    }
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k];
        if (!r->cars.mine[k] || !b->active || b->health <= 0 || len2(b->x - x, b->z - z) > rad + 4.0f || fabsf(b->y - y) > 10.0f) continue;
        b->health -= rig_foot_hull();
        if (b->health < 0) b->health = 0;
    }
}
/* a foot, or all of him, comes down: the ring starts */
static void slam(BigoRun *r, ServerState *s, int kind, float x, float y, float z, float rad, int amount, unsigned now_ms) {
    BigoRig *g = &r->rig;
    crush(r, s, x, y, z, rad, amount, now_ms);
    g->ring_x = x; g->ring_y = y; g->ring_z = z; g->ring_ms = now_ms ? now_ms : 1u; g->ring_m = (float)rig_ring_m(kind);
    g->ring_was = 0.0f; g->ring_hit = 0; g->kind_ring = kind;
    g->mark_ms = 0;
    shake(g, kind == BIGO_RIG_LEAP ? 1700 : 1000, now_ms);
    bigo_run_fx(r, BIGO_FX_SLAM, x, y, z, kind == BIGO_RIG_LEAP ? 2.6f : 1.8f, 0, 0, rad, now_ms, 700u);
}
static void ring(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoRig *g = &r->rig;
    if (!g->ring_ms) return;
    float at_m = (float)(now_ms - g->ring_ms) * 0.001f * (float)rig_ring_speed(), was = g->ring_was;
    PlayerState *h = &s->players[0];
    float dx = h->x - g->ring_x, dz = h->z - g->ring_z, d = len2(dx, dz);
    if (!g->ring_hit && d >= was - 2.0f && d < at_m && d < g->ring_m) {   /* it is under you now */
        g->ring_hit = 1;
        float up = h->y - (city ? bigo_city_ground_y(city, h->x, h->z) : g->ring_y);
        if (up < (float)rig_ring_clear_dm() * 0.1f) hurt_hero(r, s, rig_ring_damage(g->kind_ring), dx, dz, h->in_vehicle ? 0.0f : 0.45f, now_ms);
    }
    for (int i = 1; i < MAX_CLIENTS; i++) {               /* it takes the feet from under the rest of them */
        if (i == g->slot || !bigo_run_target_kind(s, i)) continue;
        const PlayerState *p = &s->players[i];
        float e = len2(p->x - g->ring_x, p->z - g->ring_z);
        if (e < was || e >= at_m || e > g->ring_m * 0.7f || p->in_vehicle) continue;
        if (bigo_run_target_kind(s, i) == 1) bigo_throw_floor(r, i, (p->x - g->ring_x) / (e + 0.01f), (p->z - g->ring_z) / (e + 0.01f), 9.0f, now_ms + 1100u);
    }
    for (int k = 0; k < BIGO_CLONES_MAX; k++) {
        const BigoClone *q = &r->clones[k];
        float e = len2(q->x - g->ring_x, q->z - g->ring_z);
        if (!q->active || e < was || e >= at_m || e > g->ring_m * 0.7f) continue;
        bigo_throw_floor(r, MAX_CLIENTS + k, (q->x - g->ring_x) / (e + 0.01f), (q->z - g->ring_z) / (e + 0.01f), 9.0f, now_ms + 1100u);
    }
    g->ring_was = at_m;
    if (at_m >= g->ring_m) g->ring_ms = 0;
}

/* ---- walking: he only goes anywhere when a foot does ----------------------------------------------------------------------------------- */
static void plant(BigoRig *g, const BigoCity *c) {   /* both feet under him */
    for (int i = 0; i < 2; i++) {
        float side = i ? STANCE : -STANCE;
        g->foot_x[i] = g->x - cosf(g->yaw * RAD) * side; g->foot_z[i] = g->z + sinf(g->yaw * RAD) * side;
        g->foot_y[i] = ground(g, c, g->foot_x[i], g->foot_z[i]);
    }
}
static void lift(BigoRig *g, int foot, float tx, float tz, float bx, float bz, float yaw, const BigoCity *c, unsigned now_ms, unsigned ms) {
    g->swing = foot; g->swing_ms = now_ms; g->swing_end_ms = now_ms + ms;
    g->fx0 = g->foot_x[foot]; g->fz0 = g->foot_z[foot]; g->fy0 = g->foot_y[foot];
    g->fx1 = tx; g->fz1 = tz; g->fy1 = ground(g, c, tx, tz);
    g->bx0 = g->x; g->bz0 = g->z; g->bx1 = bx; g->bz1 = bz; g->yaw0 = g->yaw; g->yaw1 = yaw;
}
/* the next step toward (x, z), stopping `stop` short of it, facing (lx, lz). 0 = there is nothing to step for */
static int step_to(BigoRig *g, const BigoCity *c, float x, float z, float stop, float lx, float lz, unsigned now_ms) {
    float dx = x - g->x, dz = z - g->z, d = len2(dx, dz), go = d - stop, most = (float)rig_step_m(g->mad) * 0.5f;
    float want = atan2f(lx - g->x, lz - g->z) * 57.29578f, turn = clampf(wrap(want - g->yaw), -(float)rig_turn_deg(g->mad), (float)rig_turn_deg(g->mad));
    if (len2(lx - g->x, lz - g->z) < 3.0f) turn = 0.0f;
    if (go < 0.0f) go = 0.0f;
    if (go > most) go = most;
    if (fabsf(wrap(atan2f(dx, dz) * 57.29578f - g->yaw)) > 100.0f) go *= 0.5f;    /* he does not walk backward: he turns */
    if (go < 2.0f && fabsf(turn) < 9.0f) return 0;
    float yaw = wrap(g->yaw + turn), nx = d > 0.1f ? g->x + dx / d * go : g->x, nz = d > 0.1f ? g->z + dz / d * go : g->z;
    if (c && !may_stand(g, c, nx, nz)) {                  /* the edge of his lot: along it */
        if (may_stand(g, c, nx, g->z)) nz = g->z; else if (may_stand(g, c, g->x, nz)) nx = g->x; else { nx = g->x; nz = g->z; if (fabsf(turn) < 9.0f) return 0; }
        if (len2(nx - g->x, nz - g->z) < 1.5f && fabsf(turn) < 9.0f) return 0;
    }
    /* the foot that is further behind where he is going to be */
    int foot = 0; float worst = -1.0f, tx[2], tz[2];
    for (int i = 0; i < 2; i++) {
        float side = i ? STANCE : -STANCE;
        tx[i] = nx - cosf(yaw * RAD) * side + (nx - g->x) * 0.5f; tz[i] = nz + sinf(yaw * RAD) * side + (nz - g->z) * 0.5f;   /* ahead of him: the other one passes it next */
        float e = len2(tx[i] - g->foot_x[i], tz[i] - g->foot_z[i]);
        if (e > worst) { worst = e; foot = i; }
    }
    lift(g, foot, tx[foot], tz[foot], nx, nz, yaw, c, now_ms, (unsigned)rig_step_ms(g->mad));
    return 1;
}
/* the foot in the air, and him over it. 1 on the tick it comes down */
static int swing(BigoRig *g, unsigned now_ms) {
    if (g->swing < 0) return 0;
    float all = (float)(g->swing_end_ms - g->swing_ms), u = all > 0.0f ? clampf((float)(now_ms - g->swing_ms) / all, 0, 1) : 1.0f, e = ease(u);
    int f = g->swing;
    g->foot_x[f] = g->fx0 + (g->fx1 - g->fx0) * e; g->foot_z[f] = g->fz0 + (g->fz1 - g->fz0) * e;
    /* up slowly, down like a truck */
    float arc = u < 0.7f ? sinf(u / 0.7f * 1.5708f) : 1.0f - (u - 0.7f) / 0.3f * ((u - 0.7f) / 0.3f);
    g->foot_y[f] = g->fy0 + (g->fy1 - g->fy0) * e + 6.5f * arc;
    g->x = g->bx0 + (g->bx1 - g->bx0) * e; g->z = g->bz0 + (g->bz1 - g->bz0) * e;
    g->yaw = wrap(g->yaw0 + wrap(g->yaw1 - g->yaw0) * e);
    if (u < 1.0f) return 0;
    g->foot_y[f] = g->fy1; g->swing = -1; g->land_ms = now_ms;
    return 1;
}
static void settle(BigoRig *g, const BigoCity *c, float dt) {   /* his height: over the lower foot, and a little of the higher */
    float a = ground(g, c, g->foot_x[0], g->foot_z[0]), b = ground(g, c, g->foot_x[1], g->foot_z[1]), lo = a < b ? a : b, hi = a < b ? b : a;
    g->y = toward(g->y, lo + (hi - lo) * 0.4f, 22.0f * dt);
}

/* ---- what he does ----------------------------------------------------------------------------------------------------------------------------- */
static void set_state(BigoRig *g, int state, unsigned now_ms) { g->state = state; g->state_ms = now_ms; g->act = BIGO_RIG_WALK; g->act_ms = now_ms; g->mark_ms = 0; }
static void act(BigoRig *g, int what, unsigned now_ms) { g->act = what; g->act_ms = now_ms; }
static void done(BigoRig *g, unsigned now_ms) {
    g->next_ms[g->act] = now_ms + (unsigned)rig_rest_ms(g->act, g->mad);
    act(g, BIGO_RIG_WALK, now_ms);
    g->mark_ms = 0;
}
static int since(unsigned now_ms, unsigned then) { return (int)(now_ms - then); }

static void wake(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoRig *g = &r->rig;
    if (g->state != BIGO_RIG_ASLEEP) return;
    set_state(g, BIGO_RIG_RISING, now_ms);
    g->max_hp = g->hp = g->last_hp = s->players[g->slot].health = rig_hp(bigo_run_secs(r, now_ms));
    g->mad = 0; g->horn_ms = now_ms; g->woken++;
    g->next_ms[1] = g->next_ms[2] = now_ms + (unsigned)rig_rise_ms() + 900u; g->next_ms[3] = now_ms;
    shake(g, 500, now_ms);
    bigo_run_toast(r, now_ms, "BIG RIG IS AWAKE");
}

static void stomp(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoRig *g = &r->rig;
    const PlayerState *h = &s->players[0];
    int t = since(now_ms, g->act_ms), wind = rig_stomp_wind_ms(g->mad), up = wind * rig_stomp_lift_pct() / 100;
    if (g->swing < 0) {   /* the foot nearer to you; the second time the other one */
        float d0 = len2(h->x - g->foot_x[0], h->z - g->foot_z[0]), d1 = len2(h->x - g->foot_x[1], h->z - g->foot_z[1]);
        g->stomper = g->again ? !g->stomper : d1 < d0;
        lift(g, g->stomper, g->x, g->z, g->x, g->z, g->yaw, city, now_ms, (unsigned)wind);
        g->mark_x = g->foot_x[g->swing]; g->mark_z = g->foot_z[g->swing]; g->mark_ms = now_ms + (unsigned)wind;
    }
    int f = g->swing;
    if (t < up * 3 / 4) {   /* it follows you until it is nearly up; then it is going there */
        float dx = h->x - g->x, dz = h->z - g->z, d = len2(dx, dz) + 0.01f, reach = (float)rig_stomp_reach_m();
        if (d > reach) { dx *= reach / d; dz *= reach / d; }
        g->mark_x += (g->x + dx - g->mark_x) * 0.12f; g->mark_z += (g->z + dz - g->mark_z) * 0.12f;
    }
    g->mark_y = ground(g, city, g->mark_x, g->mark_z);
    float u = clampf((float)t / (float)up, 0, 1), e = ease(u), high = 17.0f * e;
    g->foot_x[f] = g->fx0 + (g->mark_x - g->fx0) * e; g->foot_z[f] = g->fz0 + (g->mark_z - g->fz0) * e;
    float base = g->fy0 + (g->mark_y - g->fy0) * e;
    if (t > up) { float v = clampf((float)(t - up) / (float)(wind - up), 0, 1); high = 17.0f * (1.0f - v * v); }
    g->foot_y[f] = base + high;
    if (t < wind) return;
    g->foot_y[f] = g->mark_y; g->swing = -1; g->land_ms = now_ms; g->stomps++;
    slam(r, s, BIGO_RIG_STOMP, g->mark_x, g->mark_y, g->mark_z, (float)rig_foot_dm() * 0.1f, rig_stomp_damage(), now_ms);
    if (g->mad && !g->again) { g->again = 1; g->act_ms = now_ms + 250u; return; }   /* and the other */
    g->again = 0;
    done(g, now_ms);
}

static int clear_line(const BigoRigPose *p, const PlayerState *h) {
    PlayerState eye;
    memset(&eye, 0, sizeof eye);
    eye.x = p->muzzle[0]; eye.y = p->muzzle[1] - 2.6f; eye.z = p->muzzle[2]; eye.scene_id = h->scene_id; eye.active = 1;
    return witness_ai_clear_between(&eye, h);
}
static void gun(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt) {
    BigoRig *g = &r->rig;
    const PlayerState *h = &s->players[0];
    int t = since(now_ms, g->act_ms), wind = rig_gun_wind_ms(g->mad);
    BigoRigPose p;
    bigo_rig_pose(g, &p);
    if (t < wind) {   /* spinning up: it points a good way short of you, and that is where it will begin */
        float dx = h->x - g->x, dz = h->z - g->z, d = len2(dx, dz) + 0.01f, k = clampf((d - 26.0f) / d, 0.25f, 1.0f);
        g->aim_x = g->x + dx * k; g->aim_z = g->z + dz * k; g->aim_y = ground(g, city, g->aim_x, g->aim_z);
        g->shot_ms = now_ms;
        return;
    }
    {   /* its fire walks after you */
        float dx = h->x - g->aim_x, dz = h->z - g->aim_z, d = len2(dx, dz), step = (float)rig_gun_chase_m(g->mad) * dt;
        if (step > d) step = d;
        if (d > 0.01f) { g->aim_x += dx / d * step; g->aim_z += dz / d * step; }
        g->aim_y = ground(g, city, g->aim_x, g->aim_z);
    }
    while (since(now_ms, g->shot_ms) >= rig_gun_gap_ms()) {
        g->shot_ms += (unsigned)rig_gun_gap_ms();
        unsigned q = (unsigned)g->bursts * 7919u + (unsigned)t * 31u; q ^= q >> 7; q *= 2654435761u;
        float a = (float)(q >> 8 & 1023u) * 0.00614f, w = (float)(q >> 18 & 255u) / 255.0f * 3.0f, x = g->aim_x + sinf(a) * w, z = g->aim_z + cosf(a) * w;
        float dx = h->x - x, dz = h->z - z, wide = (float)rig_gun_wide_dm() * 0.1f, high = h->y > g->aim_y + 6.0f ? h->y + 1.0f : g->aim_y;   /* you are up on something, or in the air */
        int hit = len2(dx, dz) < wide && h->state != STATE_DEAD && g->sees;
        bigo_run_fx(r, BIGO_FX_SHOT, p.muzzle[0], p.muzzle[1], p.muzzle[2], x, high, z, (float)hit, now_ms, 120u);
        g->bursts++;
        if (hit) hurt_hero(r, s, rig_gun_damage(), h->x - g->x, h->z - g->z, 0.0f, now_ms);
        for (int i = 1; i < MAX_CLIENTS; i++) {   /* he does not mind who is standing there */
            if (i == g->slot || bigo_run_target_kind(s, i) != 1) continue;
            const PlayerState *z1 = &s->players[i];
            if (len2(z1->x - x, z1->z - z) < 3.0f) witness_ai_npc_hit(s, i, rig_gun_damage() * 6, dx, dz, now_ms);
        }
    }
    if (t >= wind + rig_gun_ms(g->mad) || h->state == STATE_DEAD) done(g, now_ms);
}

static void leap(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoRig *g = &r->rig;
    const PlayerState *h = &s->players[0];
    int t = since(now_ms, g->act_ms), wind = rig_leap_wind_ms(), air = rig_leap_air_ms();
    if (t < wind) {
        /* where you stand now, as near to it as his lot goes */
        float dx = h->x - g->x, dz = h->z - g->z, k = 1.0f;
        while (k > 0.05f && city && !may_stand(g, city, g->x + dx * k, g->z + dz * k)) k -= 0.05f;
        g->mark_x = g->x + dx * k; g->mark_z = g->z + dz * k; g->mark_y = ground(g, city, g->mark_x, g->mark_z);
        g->mark_ms = g->act_ms + (unsigned)(wind + air);
        g->bx0 = g->x; g->bz0 = g->z; g->fy0 = g->y;
        return;
    }
    float u = clampf((float)(t - wind) / (float)air, 0, 1);
    g->x = g->bx0 + (g->mark_x - g->bx0) * u; g->z = g->bz0 + (g->mark_z - g->bz0) * u;
    g->y = g->fy0 + (g->mark_y - g->fy0) * u + 4.0f * (float)rig_leap_arc_m() * u * (1.0f - u);
    float tuck = 9.0f * sinf(u * 3.14159f);
    for (int i = 0; i < 2; i++) {
        float side = i ? STANCE : -STANCE;
        g->foot_x[i] = g->x - cosf(g->yaw * RAD) * side; g->foot_z[i] = g->z + sinf(g->yaw * RAD) * side; g->foot_y[i] = g->y + tuck * (i ? 1.0f : 0.6f);
    }
    if (u < 1.0f) return;
    g->y = g->mark_y; plant(g, city); g->swing = -1; g->land_ms = now_ms; g->leaps++;
    float rad = (float)rig_leap_radius_m();
    slam(r, s, BIGO_RIG_LEAP, g->x, g->y, g->z, rad, rig_leap_damage(), now_ms);
    done(g, now_ms);
    if (g->next_ms[1] < now_ms + 1200u) g->next_ms[1] = now_ms + 1200u;
}

/* you drive into his foot */
static void meets_cars(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoRig *g = &r->rig;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k];
        if (!r->cars.mine[k] || !b->active || b->health <= 0 || now_ms < g->crash_ms[k]) continue;
        int kmh = bigo_cars_kmh(b);
        if (kmh < rig_ram_min_kmh()) continue;
        for (int i = 0; i < 2; i++) {
            float dx = b->x - g->foot_x[i], dz = b->z - g->foot_z[i], d = len2(dx, dz) + 0.01f;
            if (d > 9.5f || fabsf(b->y - g->foot_y[i]) > 9.0f || dx * b->vx + dz * b->vz > 0.0f) continue;
            g->crash_ms[k] = now_ms + 900u;
            b->health -= rig_ram_hull(kmh);
            if (b->health < 0) b->health = 0;
            if (b->occupant_player_id == 0) bigo_run_hit(r, s, g->slot, rig_ram_damage(kmh), now_ms);
            b->vx = dx / d * 0.5f; b->vz = dz / d * 0.5f;
            r->cars.pvx[k] = b->vx; r->cars.pvz[k] = b->vz;   /* (it is paid for: not a crash as well) */
            break;
        }
    }
}
/* his feet are there: you go round them */
static void solid(BigoRig *g, PlayerState *h) {
    if (h->in_vehicle || h->state == STATE_DEAD) return;
    for (int i = 0; i < 2; i++) {
        float dx = h->x - g->foot_x[i], dz = h->z - g->foot_z[i], d = len2(dx, dz), rad = 6.2f;
        if (d >= rad || h->y < g->foot_y[i] - 4.0f || h->y > g->foot_y[i] + 12.0f) continue;
        if (d < 0.05f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
        h->x = g->foot_x[i] + dx / d * rad; h->z = g->foot_z[i] + dz / d * rad;
    }
}

static void put_slot(BigoRig *g, ServerState *s) {
    PlayerState *p = &s->players[g->slot];
    p->x = g->x; p->y = g->y; p->z = g->z; p->yaw = g->yaw; p->vx = p->vy = p->vz = 0.0f; p->in_fwd = p->in_strafe = 0.0f; p->on_ground = 1; p->body_scale = -1.0f;
}
static void gone(BigoRun *r, ServerState *s) {
    BigoRig *g = &r->rig;
    if (g->slot > 0) { r->alive[g->slot] = 0; r->kind[g->slot] = 0; witness_ai_despawn_body(s, g->slot); g->slot = 0; }
}

static void fell(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoRig *g = &r->rig;
    int q = g->clears++ % BIGO_RIG_LOTS;
    g->cleared[q][0] = g->cell_x; g->cleared[q][1] = g->cell_z;
    if (g->clears > BIGO_RIG_LOTS * 2) g->clears -= BIGO_RIG_LOTS;
    g->hp = 0; g->dead_ms = now_ms; g->killed++; g->ring_ms = 0;
    if (g->swing >= 0) { g->foot_x[g->swing] = g->fx0; g->foot_z[g->swing] = g->fz0; }
    g->swing = -1;
    for (int i = 0; i < 2; i++) g->foot_y[i] = ground(g, city, g->foot_x[i], g->foot_z[i]);
    set_state(g, BIGO_RIG_DOWN, now_ms);
    gone(r, s);
    r->kills++;
    shake(g, 900, now_ms);
    bigo_run_toast(r, now_ms, "BIG RIG IS SCRAP");
}
/* and when he has hit the ground */
static void pays(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoRig *g = &r->rig;
    const PlayerState *h = &s->players[0];
    g->paid = 1;
    bigo_run_pay(r, rig_xp(bigo_run_xp_needed(r)), rig_flow());
    r->pending_scrap++;                                    /* two powers beside a part */
    float dx = h->x - g->x, dz = h->z - g->z, d = len2(dx, dz) + 0.01f;
    for (int k = 0; k < rig_packs(); k++) {                /* on your side of him */
        float a = atan2f(dx, dz) + ((float)k - (float)(rig_packs() - 1) * 0.5f) * 0.5f, m = d < 30.0f ? 14.0f : 22.0f, x = g->x + sinf(a) * m, z = g->z + cosf(a) * m;
        shield_packs_drop(x, ground(g, city, x, z) + 1.0f, z, h->x, h->z);
        r->packs_dropped++;
    }
    if (!r->launcher && !r->launcher_drop.strain) {
        float x = g->x + dx / d * 28.0f, z = g->z + dz / d * 28.0f;
        r->launcher_drop = (BigoStrand){ 1, x, ground(g, city, x, z) + 1.0f, z, 0 };
    }
    (void)now_ms;
}

static void spawn(BigoRun *r, ServerState *s, const BigoCity *city, int cx, int cz, unsigned now_ms) {
    BigoRig *g = &r->rig, keep = *g;
    float x0, z0, x1, z1;
    bigo_rig_lot(city, cx, cz, &x0, &z0, &x1, &z1);
    float x = (x0 + x1) * 0.5f, z = (z0 + z1) * 0.5f, y = bigo_city_ground_y(city, x, z);
    int slot = witness_ai_spawn_rig(s, x, y, z);
    if (slot <= 0) return;                                 /* every seat is taken: next second */
    memset(g, 0, sizeof *g);
    memcpy(g->cleared, keep.cleared, sizeof g->cleared); g->clears = keep.clears; g->woken = keep.woken; g->killed = keep.killed;
    g->slot = slot; g->cell_x = cx; g->cell_z = cz; g->x = x; g->y = y; g->z = z; g->swing = -1;
    g->yaw = wrap(atan2f(s->players[0].x - x, s->players[0].z - z) * 57.29578f);
    g->crouch = 1.0f; g->lean = 26.0f;
    g->max_hp = g->hp = g->last_hp = rig_hp(bigo_run_secs(r, now_ms));
    s->players[slot].health = g->hp;
    plant(g, city);
    set_state(g, BIGO_RIG_ASLEEP, now_ms);
    r->alive[slot] = 1; r->kind[slot] = 6;
    put_slot(g, s);
}

void bigo_rig_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt) {
    BigoRig *g = &r->rig;
    PlayerState *h = &s->players[0];
    if (!city || !city->built) return;
    if (now_ms >= g->look_ms) {   /* once a second: which lot are you near */
        g->look_ms = now_ms + 1000u;
        int cx = 0, cz = 0, near_one = nearest(g, city, h->x, h->z, (float)rig_seek_m(), &cx, &cz), idle = g->state == BIGO_RIG_ASLEEP;
        if (g->state != BIGO_RIG_NONE && g->state != BIGO_RIG_DOWN && outside(city, g->cell_x, g->cell_z, h->x, h->z) > (float)rig_forget_m()) { gone(r, s); set_state(g, BIGO_RIG_NONE, now_ms); }
        if (g->state == BIGO_RIG_DOWN && since(now_ms, g->dead_ms) > rig_wreck_ms()) set_state(g, BIGO_RIG_NONE, now_ms);
        if (near_one && idle && (cx != g->cell_x || cz != g->cell_z)) { gone(r, s); set_state(g, BIGO_RIG_NONE, now_ms); }
        if (near_one && g->state == BIGO_RIG_NONE) spawn(r, s, city, cx, cz, now_ms);
    }
    ring(r, s, city, now_ms);
    if (g->state == BIGO_RIG_NONE) return;
    if (g->state == BIGO_RIG_DOWN) {   /* knees, then the rest of him */
        float t = (float)since(now_ms, g->dead_ms) * 0.001f;
        g->crouch = ease(t / 0.9f); g->arm = toward(g->arm, 0.0f, dt); g->lean = 12.0f + 58.0f * ease((t - 0.8f) / 0.9f) * ease((t - 0.8f) / 0.9f);
        if (t > 1.7f && since(now_ms, g->shook_ms) > 1000 && g->shook != 1400) {
            shake(g, 1400, now_ms);
            bigo_run_fx(r, BIGO_FX_SLAM, g->x + sinf(g->yaw * RAD) * 14.0f, g->y, g->z + cosf(g->yaw * RAD) * 14.0f, 2.8f, 0, 0, 16.0f, now_ms, 800u);
        }
        static const struct { int ms; float side, up, fwd; } boom[5] = { { 30, 3, 26, 5 }, { 480, -11, 24, 2 }, { 900, 5, 10, 6 }, { 1450, 0, 16, 9 }, { 2000, 0, 5, 15 } };
        if (g->booms < 5 && since(now_ms, g->dead_ms) >= boom[g->booms].ms) {   /* the host's fireball and bang; it hurts nobody */
            const float here[3] = { g->x, g->y, g->z }; float o[3];
            at(o, here, g->yaw, boom[g->booms].side, boom[g->booms].up, boom[g->booms].fwd);
            if (r->blast) r->blast(o[0], o[1], o[2], 16.0f, now_ms);
            g->booms++;
        }
        if (!g->paid && since(now_ms, g->dead_ms) >= rig_fall_ms()) pays(r, s, city, now_ms);
        return;
    }
    PlayerState *me = &s->players[g->slot];
    if (!me->active || witness_ai_role_for_player(g->slot) != WITNESS_AI_ROLE_RIG) { g->slot = 0; set_state(g, BIGO_RIG_NONE, now_ms); return; }   /* a reset */
    if (me->state == STATE_DEAD || me->health <= 0) { fell(r, s, city, now_ms); return; }
    if (me->health < g->last_hp) { g->hurt_ms = now_ms; if (g->state == BIGO_RIG_ASLEEP) wake(r, s, now_ms); }
    g->hp = g->last_hp = me->health;

    /* GLACIAL PRISON does not hold him, but it slows him: his clock runs at a third */
    if (r->freeze_until_ms && now_ms < r->freeze_until_ms && r->frozen[g->slot]) {
        unsigned hold = (unsigned)(dt * 667.0f);
        g->act_ms += hold; g->state_ms += hold; g->swing_ms += hold; g->swing_end_ms += hold; g->shot_ms += hold;
        if (g->mark_ms) g->mark_ms += hold;
    }
    float dx = h->x - g->x, dz = h->z - g->z, d = len2(dx, dz), out = outside(city, g->cell_x, g->cell_z, h->x, h->z);
    int you = h->state != STATE_DEAD;
    if (!g->mad && rig_mad(g->hp, g->max_hp) && g->state == BIGO_RIG_FIGHT) {
        g->mad = 1; g->horn_ms = now_ms; shake(g, 700, now_ms);
        g->next_ms[3] = now_ms + 700u;
        bigo_run_toast(r, now_ms, "BIG RIG IS MAD");
    }
    if (out <= (float)rig_lose_m()) g->lost_ms = now_ms;
    float want_crouch = 0.0f, want_lean = 6.0f, want_arm = 0.0f, want_twist = 0.0f;
    int landed = g->act != BIGO_RIG_STOMP && g->act != BIGO_RIG_LEAP ? swing(g, now_ms) : 0;
    if (landed) {   /* an ordinary step is still a truck coming down */
        g->steps++;
        shake(g, 330, now_ms);
        int f = g->foot_x[0] == g->fx1 && g->foot_z[0] == g->fz1 ? 0 : 1;
        crush(r, s, g->foot_x[f], g->foot_y[f], g->foot_z[f], (float)rig_foot_dm() * 0.1f, rig_foot_damage(), now_ms);
    }
    switch (g->state) {
    case BIGO_RIG_ASLEEP:
        want_crouch = 1.0f; want_lean = 26.0f;
        if (you && !g->noted && out <= 0.0f) { g->noted = 1; bigo_run_toast(r, now_ms, "SOMETHING BIG IS PARKED HERE"); }
        if (you && d < (float)rig_wake_m()) wake(r, s, now_ms);
        break;
    case BIGO_RIG_RISING: {
        float u = ease((float)since(now_ms, g->state_ms) / (float)rig_rise_ms());
        g->crouch = 1.0f - u; g->lean = 26.0f - 20.0f * u - 30.0f * u * sinf(3.14159f * u);   /* up, and back: he roars at the sky */
        want_crouch = g->crouch; want_lean = g->lean;
        if (since(now_ms, g->state_ms) >= rig_rise_ms()) set_state(g, BIGO_RIG_FIGHT, now_ms);
        break; }
    case BIGO_RIG_FIGHT:
        if (now_ms >= g->mend_ms) {   /* four times a second: can he see you */
            BigoRigPose p;
            g->mend_ms = now_ms + 250u;
            bigo_rig_pose(g, &p);
            g->sees = clear_line(&p, h);
        }
        if (!you || since(now_ms, g->lost_ms) > rig_lose_ms()) { if (g->act == BIGO_RIG_WALK && g->swing < 0) set_state(g, BIGO_RIG_HOME, now_ms); }
        if (g->act == BIGO_RIG_WALK && g->swing < 0 && g->state == BIGO_RIG_FIGHT && since(now_ms, g->land_ms) > 60) {
            int what = rig_choose((int)d, g->mad, g->sees, since(g->next_ms[1], now_ms), since(g->next_ms[2], now_ms), since(g->next_ms[3], now_ms));
            float facing = fabsf(wrap(atan2f(dx, dz) * 57.29578f - g->yaw));
            if (what == BIGO_RIG_GUN && facing > 80.0f) what = 0;     /* he has to turn first */
            if (what) { act(g, what, now_ms); g->again = 0; g->swing = -1; if (what == BIGO_RIG_LEAP) g->horn_ms = now_ms; }
            else step_to(g, city, h->x, h->z, (float)rig_close_m(), h->x, h->z, now_ms);
        }
        want_twist = clampf(wrap(atan2f(dx, dz) * 57.29578f - g->yaw), -62.0f, 62.0f);
        if (g->act == BIGO_RIG_STOMP) {
            if (since(now_ms, g->act_ms) >= 0) stomp(r, s, city, now_ms);
            want_lean = -8.0f;
        } else if (g->act == BIGO_RIG_GUN) {
            gun(r, s, city, now_ms, dt);
            want_arm = 1.0f; want_twist = clampf(wrap(atan2f(g->aim_x - g->x, g->aim_z - g->z) * 57.29578f - g->yaw), -80.0f, 80.0f);
            BigoRigPose p; bigo_rig_pose(g, &p);
            g->aim_pitch = atan2f(g->aim_y - p.shoulder[1][1], len2(g->aim_x - p.shoulder[1][0], g->aim_z - p.shoulder[1][2])) * 57.29578f;
        } else if (g->act == BIGO_RIG_LEAP) {
            leap(r, s, city, now_ms);
            want_crouch = since(now_ms, g->act_ms) < rig_leap_wind_ms() ? 0.62f : 0.1f; want_lean = 20.0f;
        }
        break;
    case BIGO_RIG_HOME: {
        float x0, z0, x1, z1;
        bigo_rig_lot(city, g->cell_x, g->cell_z, &x0, &z0, &x1, &z1);
        float mx = (x0 + x1) * 0.5f, mz = (z0 + z1) * 0.5f;
        if (you && (out < 12.0f || (since(now_ms, g->hurt_ms) < 500 && d < (float)rig_gun_m()))) { set_state(g, BIGO_RIG_FIGHT, now_ms); g->lost_ms = now_ms; break; }   /* back again, are you */
        if (g->swing < 0 && since(now_ms, g->land_ms) > 160 && !step_to(g, city, mx, mz, 1.0f, mx, mz, now_ms)) set_state(g, BIGO_RIG_KNEEL, now_ms);
        break; }
    case BIGO_RIG_KNEEL:
        want_crouch = 1.0f; want_lean = 26.0f;
        if (you && out < 1.0f && d < (float)rig_wake_m()) set_state(g, BIGO_RIG_RISING, now_ms);
        else if (since(now_ms, g->hurt_ms) < 500) set_state(g, BIGO_RIG_RISING, now_ms);
        break;
    default: break;
    }
    if ((g->state == BIGO_RIG_HOME || g->state == BIGO_RIG_KNEEL) && since(now_ms, g->hurt_ms) > rig_mend_after_ms() && g->hp < g->max_hp && now_ms >= g->mend_ms) {
        g->mend_ms = now_ms + 200u;
        g->hp += g->max_hp * rig_mend_permille() / 5000;
        if (g->hp >= g->max_hp) g->hp = g->max_hp;
        if (!rig_mad(g->hp, g->max_hp)) g->mad = 0;
        me->health = g->last_hp = g->hp;
    }
    if (g->act == BIGO_RIG_GUN) g->spin += dt * (since(now_ms, g->act_ms) < rig_gun_wind_ms(g->mad) ? 500.0f : 1100.0f);
    if (g->spin > 360.0f) g->spin -= 360.0f;
    if (g->state != BIGO_RIG_RISING) { g->crouch = toward(g->crouch, want_crouch, dt * (g->act == BIGO_RIG_LEAP ? 1.6f : 0.9f)); g->lean = toward(g->lean, want_lean, dt * 40.0f); }
    g->arm = toward(g->arm, want_arm, dt * 1.8f);
    g->twist = toward(g->twist, want_twist, dt * 85.0f);
    if (g->act != BIGO_RIG_LEAP) settle(g, city, dt);
    meets_cars(r, s, now_ms);
    solid(g, h);
    put_slot(g, s);
}
