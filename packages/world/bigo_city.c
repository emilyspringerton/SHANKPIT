/* bigo_city.c -- see bigo_city.h. Geometry only; every number and choice is PARENA (bigo_city_rules.prn). */
#include "bigo_city.h"
#include "bigo_prefabs_gen.h"
#include "bigo_city_emit.h"
#include "bigo_lots.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* PARENA, generated into packages/simulation/bigo_city_rules.c */
int bigo_city_block(void);
int bigo_city_street(void);
int bigo_city_sidewalk(void);
int bigo_city_alley(void);
int bigo_city_terrace(void);
int bigo_city_levels(void);
int bigo_city_noise_period(void);
int bigo_city_radius(void);
int bigo_city_refresh_m(void);
int bigo_city_slack_m(void);
int bigo_city_open_m(void);
int bigo_city_keep_m(void);
int bigo_city_core_size(void);
int bigo_city_facade_size(void);
int bigo_city_min_angle(void);
int bigo_city_zoned(int, int);
int bigo_zone_period(void);
int bigo_city_district_period(void);
int bigo_city_lots(int, int);
int bigo_city_height(int, int);
int bigo_city_landmark(int, int);
int bigo_city_crates(int, int);
int bigo_city_roof_shield_pct(int);
int bigo_city_roof_launcher_pct(int);
int bigo_city_prefab_scale_permille(void);

#define GROUND_BOTTOM (-30.0f)      /* every ground slab reaches down to here: no gaps under a terrace */
#define BOX_CAP (LEVEL_BOXES_MAX - 4)
#define STAIR_STRIP 10.0f           /* a switchback is two strips this wide ... */
#define STAIR_LANDING 10.0f         /* ... with a landing this deep at each end ... */
#define STAIR_RUN 40.0f             /* ... and a flight this long between them (one terrace up: a 1 in 3) */

/* ---- hashing and noise (integers in, deterministic out) ---------------------------------------------------------- */
static unsigned h32(unsigned x) {
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}
static unsigned hash4(unsigned seed, int a, int b, unsigned salt) {
    return h32(seed ^ h32((unsigned)a * 0x9E3779B1u ^ h32((unsigned)b * 0x85EBCA77u ^ salt * 0xC2B2AE3Du)));
}
static int roll100(unsigned seed, int a, int b, unsigned salt) { return (int)(hash4(seed, a, b, salt) % 100u); }
static int floordiv(int a, int b) { return (a >= 0) ? a / b : -((-a + b - 1) / b); }

/* smooth value noise on a lattice `period` intersections apart; lattice values in [lo, hi] */
static float lattice(unsigned seed, int a, int b, float lo, float hi) {
    return lo + (hi - lo) * (float)(hash4(seed, a, b, 0x51u) % 10000u) / 9999.0f;
}
static float smooth01(float t) { return t * t * (3.0f - 2.0f * t); }
static float value_noise(unsigned seed, int i, int j, int period, float lo, float hi) {
    int a = floordiv(i, period), b = floordiv(j, period);
    float fx = smooth01((float)(i - a * period) / (float)period);
    float fz = smooth01((float)(j - b * period) / (float)period);
    float v00 = lattice(seed, a, b, lo, hi), v10 = lattice(seed, a + 1, b, lo, hi);
    float v01 = lattice(seed, a, b + 1, lo, hi), v11 = lattice(seed, a + 1, b + 1, lo, hi);
    float v0 = v00 + (v10 - v00) * fx, v1 = v01 + (v11 - v01) * fx;
    return v0 + (v1 - v0) * fz;
}

int bigo_city_check_rules(void) {
    float span = (float)bigo_city_levels() + 0.5f;
    return bigo_city_noise_period() > 0 && 1.5f * span / (float)bigo_city_noise_period() < 1.0f;
}

int bigo_city_level(const BigoCity *c, int i, int j) {
    int levels = bigo_city_levels();
    /* the start intersection is always level 0, so a run begins on the city floor */
    float v = value_noise(c->seed, i, j, bigo_city_noise_period(), -0.25f, (float)levels + 0.25f);
    int l = (int)floorf(v + 0.5f);
    if (l < 0) l = 0;
    if (l > levels) l = levels;
    return l;
}

float bigo_city_intersection_y(const BigoCity *c, int i, int j) { return (float)(bigo_city_level(c, i, j) * c->terrace); }

static int patch_district(const BigoCity *c, int cx, int cz, unsigned again) {
    float thick = value_noise(c->seed ^ 0x2A0E5u, cx, cz, bigo_zone_period(), -12.0f, 112.0f);
    return bigo_city_zoned(thick < 0.0f ? 0 : thick > 99.0f ? 99 : (int)thick, roll100(c->seed, cx, cz, 0xD15u + again * 0x51u));
}
int bigo_city_district_of(const BigoCity *c, int bx, int bz) {
    int p = bigo_city_district_period(), cx = floordiv(bx, p), cz = floordiv(bz, p), d = patch_district(c, cx, cz, 0);
    if (((cx + cz) & 1) == 0) return d;
    for (unsigned again = 1; again <= 4; again++) {      /* every other patch asks its neighbours first: two alike make one dull one */
        if (d != patch_district(c, cx - 1, cz, 0) && d != patch_district(c, cx + 1, cz, 0) && d != patch_district(c, cx, cz - 1, 0) && d != patch_district(c, cx, cz + 1, 0)) break;
        d = patch_district(c, cx, cz, again);
    }
    return d;
}

const char *bigo_city_district_name(int d) {
    static const char *const n[BIGO_DISTRICTS] = { "DOWNTOWN", "LOFTS", "MARKET", "CIVIC", "PARK", "INDUSTRIAL", "SUBURBS" };
    return (d >= 0 && d < BIGO_DISTRICTS) ? n[d] : "?";
}

int bigo_city_block_of(const BigoCity *c, float v) {
    /* block b spans [b*pitch + street/2, (b+1)*pitch - street/2]; the street to its west/south counts as b's */
    return (int)floorf((v - (float)c->street * 0.5f) / (float)c->pitch);
}

int bigo_city_needs_refresh(const BigoCity *c, float x, float z) {
    if (!c->built) return 1;
    float dx = x - c->fx, dz = z - c->fz, r = (float)bigo_city_refresh_m();
    return dx * dx + dz * dz > r * r;
}

void bigo_city_spawn(const BigoCity *c, float *x, float *y, float *z) {
    *x = 0.0f; *z = 0.0f; *y = bigo_city_intersection_y(c, 0, 0) + 1.0f;
}

void bigo_city_init(BigoCity *c, unsigned seed) {
    memset(c, 0, sizeof *c);
    c->seed = seed ? seed : 1u;
    c->block = bigo_city_block(); c->street = bigo_city_street();
    c->pitch = c->block + c->street; c->terrace = bigo_city_terrace();
}

static int taken_has(const BigoCity *c, unsigned id) {
    for (int i = 0; i < c->taken_count; i++) if (c->taken[i] == id) return 1;
    return 0;
}

void bigo_city_take(BigoCity *c, int k) {
    if (k < 0 || k >= c->pickup_count || c->pickups[k].taken) return;
    c->pickups[k].taken = 1;
    if (c->taken_count < BIGO_CITY_TAKEN_MAX && !taken_has(c, c->pickups[k].id)) c->taken[c->taken_count++] = c->pickups[k].id;
}

/* ---- the level being written ---------------------------------------------------------------------------------------- */
static int add_material(CustomLevelData *lvl, const char *name, const char *shader, float spec, float shin, float fric) {
    for (int i = 0; i < lvl->material_count; i++) if (!strcmp(lvl->materials[i].name, name)) return i;
    if (lvl->material_count >= LEVEL_BOXES_MAX_MATERIALS) return 0;
    LevelBoxMaterial *m = &lvl->materials[lvl->material_count];
    memset(m, 0, sizeof *m);
    snprintf(m->name, sizeof m->name, "%s", name);
    snprintf(m->shader_name, sizeof m->shader_name, "%s", shader);
    m->specular = spec; m->shininess = shin; m->friction = fric;
    return lvl->material_count++;
}

/* the founder's palette, read off nextown: concrete grey-blue, sandstone, brick, timber, the HPS sodium yellow */
static void mat_color(const char *name, float *r, float *g, float *b) {
    struct { const char *n; float r, g, b; } t[] = {
        { "brick", 0.55f, 0.38f, 0.22f }, { "concrete", 0.60f, 0.60f, 0.65f }, { "glass", 0.55f, 0.72f, 0.80f },
        { "hps_light", 1.00f, 0.80f, 0.45f }, { "ips_light", 0.85f, 0.92f, 1.00f }, { "marble", 0.86f, 0.84f, 0.80f },
        { "metal", 0.45f, 0.48f, 0.52f }, { "plaster", 0.82f, 0.78f, 0.68f }, { "tile", 0.70f, 0.68f, 0.62f },
        { "wood", 0.55f, 0.40f, 0.26f }, { "wood_mahogany", 0.45f, 0.25f, 0.18f }, { "wood_oak", 0.62f, 0.48f, 0.30f },
        { "wood_pine", 0.72f, 0.58f, 0.38f },
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
        if (!strcmp(t[i].n, name)) { *r = t[i].r; *g = t[i].g; *b = t[i].b; return; }
    *r = *g = *b = 0.6f;
}

unsigned city_hash(unsigned seed, int bx, int bz, unsigned k) { return hash4(seed, bx, bz, k); }
int bigo_city_was_taken(const BigoCity *c, unsigned id) { return taken_has(c, id); }
void bigo_city_pump_gone(BigoCity *c, int k) {
    if (k < 0 || k >= c->pump_count || c->pumps[k].gone) return;
    c->pumps[k].gone = 1;
    if (c->taken_count < BIGO_CITY_TAKEN_MAX && !taken_has(c, c->pumps[k].id)) c->taken[c->taken_count++] = c->pumps[k].id;
    c->fx += 4.0f * (float)bigo_city_refresh_m();       /* bigo_city_needs_refresh: now */
}

static int box(Emit *e, float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, int mat,
               int ramp, float rot_y) {
    CustomLevelData *lvl = e->lvl;
    if (lvl->count >= BOX_CAP || w <= 0.01f || h <= 0.01f || d <= 0.01f) return -1;
    LevelBox *bx = &lvl->boxes[lvl->count];
    memset(bx, 0, sizeof *bx);
    bx->x = cx; bx->y = cy; bx->z = cz; bx->w = w; bx->h = h; bx->d = d;
    bx->r = r; bx->g = g; bx->b = b; bx->friction = 0.8f; bx->material_idx = mat;
    bx->ramp = ramp; bx->rot_y = rot_y;
    if (ramp) e->c->ramps++;
    return lvl->count++;
}
int city_box(Emit *e, float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, int mat, int ramp, float rot_y) { return box(e, cx, cy, cz, w, h, d, r, g, b, mat, ramp, rot_y); }
void city_detail(Emit *e, float reach, float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, int mat, int ramp, float rot_y) {
    float dx = fabsf(e->c->fx - cx) - w * 0.5f, dz = fabsf(e->c->fz - cz) - d * 0.5f;
    if (dx < 0.0f) dx = 0.0f;
    if (dz < 0.0f) dz = 0.0f;
    if (dx * dx + dz * dz > reach * reach || e->detail_count >= CITY_DETAILS_MAX || w <= 0.01f || h <= 0.01f || d <= 0.01f) return;
    CityDetail *q = &e->details[e->detail_count++];
    memset(q, 0, sizeof *q);
    q->reach = reach;
    q->b.x = cx; q->b.y = cy; q->b.z = cz; q->b.w = w; q->b.h = h; q->b.d = d; q->b.r = r; q->b.g = g; q->b.b = b;
    q->b.friction = 0.8f; q->b.material_idx = mat; q->b.ramp = ramp; q->b.rot_y = rot_y;
}
/* a slab from GROUND_BOTTOM up to `top` */
static void slab(Emit *e, float x0, float z0, float x1, float z1, float top, float r, float g, float b) {
    box(e, (x0 + x1) * 0.5f, (top + GROUND_BOTTOM) * 0.5f, (z0 + z1) * 0.5f, x1 - x0, top - GROUND_BOTTOM, z1 - z0,
        r, g, b, e->mat_concrete, 0, 0.0f);
}
/* a ramp occupying [x0,x1]x[z0,z1], from `y0` rising `rise` toward direction dir (0 +z, 1 +x, 2 -z, 3 -x). physics.h's
 * ramp rises toward its local +z; rot_y turns local +z to world -x at 90 (IDUNA's rotate_y90, the loft tool's convention). */
static void ramp(Emit *e, float x0, float z0, float x1, float z1, float y0, float rise, int dir, float r, float g, float b) {
    static const float rot[4] = { 0.0f, 90.0f, 180.0f, 270.0f };
    float along_x = (dir == 1 || dir == 3);
    float w = along_x ? (z1 - z0) : (x1 - x0);    /* local x: across the slope */
    float d = along_x ? (x1 - x0) : (z1 - z0);    /* local z: up the slope */
    box(e, (x0 + x1) * 0.5f, y0 + rise * 0.5f, (z0 + z1) * 0.5f, w, rise, d, r, g, b, e->mat_concrete, 1, rot[dir]);
}

static void add_pickup(BigoCity *c, int bx, int bz, int k, float x, float y, float z, int kind) {
    if (c->pickup_count >= BIGO_CITY_MAX_PICKUPS) return;
    BigoPickup *p = &c->pickups[c->pickup_count++];
    p->id = hash4(c->seed, bx, bz, 0x9100u + (unsigned)k);
    p->x = x; p->y = y; p->z = z; p->kind = kind;
    p->taken = taken_has(c, p->id);
}

void city_pickup(BigoCity *c, int bx, int bz, int k, float x, float y, float z, int kind) { add_pickup(c, bx, bz, k, x, y, z, kind); }

/* a shield pack or the rocket launcher on a roof, or nothing. way: how you get up (the PARENA rule) */
static void roof_loot(BigoCity *c, int bx, int bz, int k, float x, float y, float z, int way) {
    if (roll100(c->seed, bx, bz, 0x9001u + (unsigned)k) < bigo_city_roof_launcher_pct(way)) add_pickup(c, bx, bz, 110 + k, x, y, z, BIGO_PICKUP_LAUNCHER);
    else if (roll100(c->seed, bx, bz, 0x5111u + (unsigned)k) < bigo_city_roof_shield_pct(way)) add_pickup(c, bx, bz, 120 + k, x, y, z, BIGO_PICKUP_SHIELD);
}

/* ---- streets ------------------------------------------------------------------------------------------------------ */
#define ASPHALT 0.22f, 0.22f, 0.25f
#define PAVEMENT 0.52f, 0.52f, 0.55f
#define RAMP_RGB 0.30f, 0.29f, 0.31f

static void emit_intersection(Emit *e, int i, int j) {
    BigoCity *c = e->c;
    float s = (float)c->street * 0.5f, x = (float)(i * c->pitch), z = (float)(j * c->pitch);
    slab(e, x - s, z - s, x + s, z + s, bigo_city_intersection_y(c, i, j), ASPHALT);
}

/* the street from intersection (i,j) to its +x (axis 0) or +z (axis 1) neighbour */
static void emit_street(Emit *e, int i, int j, int axis) {
    BigoCity *c = e->c;
    float s = (float)c->street * 0.5f, B = (float)c->block, T = (float)c->terrace;
    int la = bigo_city_level(c, i, j), lb = axis ? bigo_city_level(c, i, j + 1) : bigo_city_level(c, i + 1, j);
    float a0 = (float)((axis ? j : i) * c->pitch) + s, a1 = a0 + B;      /* along the street */
    float c0 = (float)((axis ? i : j) * c->pitch) - s, c1 = c0 + 2.0f * s; /* across it */
#define RECT(p0, p1) if (axis) slab(e, c0, p0, c1, p1, top, ASPHALT); else slab(e, p0, c0, p1, c1, top, ASPHALT)
    if (la == lb) { float top = (float)la * T; RECT(a0, a1); return; }
    int lo = la < lb ? la : lb;
    float top = (float)lo * T;
    float q = B * 0.25f;
    RECT(a0, a1);                                     /* the whole street at the low level */
    float hi0 = la > lb ? a0 : a1 - q, hi1 = la > lb ? a0 + q : a1;
    top = (float)(lo + 1) * T;
    RECT(hi0, hi1);                                   /* the high landing */
#undef RECT
    float r0 = a0 + q, r1 = a1 - q;                   /* the ramp between the landings, rising toward the high end */
    int dir = axis ? (lb > la ? 0 : 2) : (lb > la ? 1 : 3);
    if (axis) ramp(e, c0, r0, c1, r1, (float)lo * T, T, dir, RAMP_RGB);
    else      ramp(e, r0, c0, r1, c1, (float)lo * T, T, dir, RAMP_RGB);
}

int bigo_city_street_y(const BigoCity *c, float x, float z, float *y) {
    float s = (float)c->street * 0.5f, B = (float)c->block, T = (float)c->terrace, P = (float)c->pitch;
    int i = (int)floorf(x / P + 0.5f), j = (int)floorf(z / P + 0.5f);
    float ox = x - (float)i * P, oz = z - (float)j * P;
    int on_x = fabsf(ox) <= s, on_z = fabsf(oz) <= s;   /* on_x: on the street along z at column i */
    if (on_x && on_z) { *y = (float)bigo_city_level(c, i, j) * T; return 1; }
    if (!on_x && !on_z) return 0;
    int axis = on_x;   /* 1: the street runs along z (i fixed); 0: along x (j fixed) */
    int k = axis ? (int)floorf(z / P) : (int)floorf(x / P);
    float a = (axis ? z : x) - (float)k * P;   /* along, from the crossing at k */
    int la = axis ? bigo_city_level(c, i, k) : bigo_city_level(c, k, j);
    int lb = axis ? bigo_city_level(c, i, k + 1) : bigo_city_level(c, k + 1, j);
    if (a < s || a > s + B) { *y = (float)(a < s ? la : lb) * T; return 1; }   /* (numerically on a crossing) */
    if (la == lb) { *y = (float)la * T; return 1; }
    int lo = la < lb ? la : lb;
    float a0 = s, a1 = s + B, q = B * 0.25f, r0 = a0 + q, r1 = a1 - q;
    float hi0 = la > lb ? a0 : a1 - q, hi1 = la > lb ? a0 + q : a1;
    if (a >= hi0 && a <= hi1) { *y = (float)(lo + 1) * T; return 1; }
    if (a > r0 && a < r1) {
        float f = (a - r0) / (r1 - r0);
        *y = ((float)lo + (lb > la ? f : 1.0f - f)) * T;
        return 1;
    }
    *y = (float)lo * T;
    return 1;
}

float bigo_city_ground_y(const BigoCity *c, float x, float z) {
    float y;
    if (bigo_city_street_y(c, x, z, &y)) return y;
    int bx = bigo_city_block_of(c, x), bz = bigo_city_block_of(c, z), m = bigo_city_level(c, bx, bz);
    for (int k = 1; k < 4; k++) { int l = bigo_city_level(c, bx + (k & 1), bz + (k >> 1)); if (l < m) m = l; }
    return (float)(m * c->terrace);   /* emit_block_ground's own rule: the lowest corner */
}

static int sgn(int v) { return (v > 0) - (v < 0); }
int bigo_city_route(const BigoCity *c, float fx, float fz, float tx, float tz, float *wx, float *wz) {
    float s = (float)c->street * 0.5f, P = (float)c->pitch;
    float dx = tx - fx, dz = tz - fz;
    if (dx * dx + dz * dz < 40.0f * 40.0f) return 0;                 /* close: straight in */
    int fi = (int)floorf(fx / P + 0.5f), fj = (int)floorf(fz / P + 0.5f);
    int on_x = fabsf(fx - (float)fi * P) <= s, on_z = fabsf(fz - (float)fj * P) <= s;
    if (!on_x && !on_z) return 0;                                    /* off the streets: straight */
    int ti = (int)floorf(tx / P + 0.5f), tj = (int)floorf(tz / P + 0.5f);
    int t_on_x = fabsf(tx - (float)ti * P) <= s, t_on_z = fabsf(tz - (float)tj * P) <= s;
    if (on_x && on_z) {                                              /* at a crossing: one block along an axis */
        int di = ti - fi, dj = tj - fj;
        if (di == 0 && dj == 0) return 0;
        if (di == 0 && t_on_x) { *wx = (float)fi * P; *wz = tz; return 1; }   /* the target is down this street */
        if (dj == 0 && t_on_z) { *wx = tx; *wz = (float)fj * P; return 1; }
        if (abs(di) >= abs(dj) && di) { *wx = (float)(fi + sgn(di)) * P; *wz = (float)fj * P; }
        else if (dj) { *wx = (float)fi * P; *wz = (float)(fj + sgn(dj)) * P; }
        else { *wx = (float)(fi + sgn(di)) * P; *wz = (float)fj * P; }
        return 1;
    }
    if (on_x) {                                                      /* on a street along z, column fi */
        if (ti == fi && t_on_x) { *wx = (float)fi * P; *wz = tz; return 1; }
        int jn = tz > fz ? (int)ceilf(fz / P) : (int)floorf(fz / P);
        *wx = (float)fi * P; *wz = (float)jn * P;
        return 1;
    }
    if (tj == fj && t_on_z) { *wx = tx; *wz = (float)fj * P; return 1; }   /* on a street along x, row fj */
    int in = tx > fx ? (int)ceilf(fx / P) : (int)floorf(fx / P);
    *wx = (float)in * P; *wz = (float)fj * P;
    return 1;
}

/* ---- buildings ------------------------------------------------------------------------------------------------------ */
typedef struct { float x0, z0, x1, z1; } Rect;

static void rotate_q(float x, float z, int q, float *ox, float *oz) {   /* IDUNA's rotate_y90, q quarter turns */
    switch (q & 3) {
    case 1: *ox = -z; *oz = x; break;
    case 2: *ox = -x; *oz = -z; break;
    case 3: *ox = z; *oz = -x; break;
    default: *ox = x; *oz = z; break;
    }
}

static int prefab_material(Emit *e, int k) {
    const char *n = BIGO_PREFAB_MATERIALS[k];
    const char *shader = (!strcmp(n, "glass") || !strcmp(n, "hps_light") || !strcmp(n, "ips_light")) ? n : "standard";
    return add_material(e->lvl, n, shader, 0.1f, 16.0f, 0.3f);
}

/* box k of the founder's building p, turned q quarter turns, scaled, the building standing on y = base at (cx, cz) */
static void emit_prefab_box(Emit *e, int p, int k, int q, float cx, float cz, float base, float scale) {
    const BigoPrefabBox *b = &BIGO_PREFAB_BOXES[BIGO_PREFABS[p].first + k];
    float x, z, w = b->w * scale, d = b->d * scale;
    rotate_q(b->x * scale, b->z * scale, q, &x, &z);
    float rot = (float)b->rot_y;
    /* a ramp keeps its extents and turns by rot_y; physics.h's rot_y = 90 sends local +z to world +x, while
       rotate_q (IDUNA's rotate_y90) sends +z to -x, so the ramp turns the other way round to stay with its stairs */
    if (b->ramp) rot = (float)((b->rot_y + 360 - 90 * (q & 3)) % 360);
    else if (q & 1) { float t = w; w = d; d = t; }
    float r, g, bl;
    mat_color(BIGO_PREFAB_MATERIALS[b->mat], &r, &g, &bl);
    box(e, cx + x, base + b->y * scale, cz + z, w, b->h * scale, d, r, g, bl, prefab_material(e, b->mat), b->ramp, rot);
}
static void emit_prefab(Emit *e, int p, int q, float cx, float cz, float base, float scale) {
    for (int k = 0; k < BIGO_PREFABS[p].count; k++) emit_prefab_box(e, p, k, q, cx, cz, base, scale);
}

int bigo_city_stamp_prefab(CustomLevelData *lvl, int prefab, int quarter_turns, float cx, float cz, float base) {
    static BigoCity scratch;
    Emit e = { .c = &scratch, .lvl = lvl };
    if (prefab < 0 || prefab >= BIGO_PREFAB_COUNT) return 0;
    e.mat_concrete = add_material(lvl, "concrete", "standard", 0.10f, 18.0f, 0.34f);
    emit_prefab(&e, prefab, quarter_turns, cx, cz, base, (float)bigo_city_prefab_scale_permille() / 1000.0f);
    return lvl->count;
}

/* which of the founder's buildings of this family fits the lot (any quarter turn), chosen by hash; -1 none */
static int pick_prefab(BigoCity *c, int family, Rect lot, float scale, unsigned h, int *q_out) {
    int fit[BIGO_PREFAB_COUNT], qs[BIGO_PREFAB_COUNT], n = 0;
    float lw = lot.x1 - lot.x0, ld = lot.z1 - lot.z0;
    (void)c;
    for (int p = 0; p < BIGO_PREFAB_COUNT; p++) {
        if (BIGO_PREFABS[p].family != family) continue;
        float w = BIGO_PREFABS[p].w * scale, d = BIGO_PREFABS[p].d * scale;
        int q0 = (w <= lw && d <= ld) ? 0 : -1, q1 = (d <= lw && w <= ld) ? 1 : -1;
        if (q0 < 0 && q1 < 0) continue;
        int q = q0 >= 0 && q1 >= 0 ? (int)(h >> 8) % 2 : (q0 >= 0 ? 0 : 1);
        qs[n] = q + 2 * (int)((h >> 12) & 1u);   /* and maybe the other way round */
        fit[n++] = p;
    }
    if (!n) return -1;
    int k = (int)(h % (unsigned)n);
    *q_out = qs[k];
    return fit[k];
}

/* A landmark: a tower of `levels` terraces on the lot's east part, a switchback of ramps up its west side. Records the
 * route for the test and puts a SHRINE on the roof. */
static void emit_landmark(Emit *e, int bx, int bz, Rect lot, float base, int levels, int district) {
    BigoCity *c = e->c;
    float T = (float)c->terrace, H = (float)levels * T;
    float x0 = lot.x0, zs = (lot.z0 + lot.z1) * 0.5f - (STAIR_LANDING + STAIR_RUN * 0.5f);
    float tx0 = x0 + 2.0f * STAIR_STRIP;
    float r = 0.42f, g = 0.46f, b = 0.55f;
    if (district == BIGO_DISTRICT_CIVIC) { r = 0.82f; g = 0.78f; b = 0.68f; }
    else if (district == BIGO_DISTRICT_LOFTS) { r = 0.55f; g = 0.38f; b = 0.22f; }
    else if (district == BIGO_DISTRICT_INDUSTRIAL) { r = 0.45f; g = 0.48f; b = 0.52f; }
    box(e, (tx0 + lot.x1) * 0.5f, base + H * 0.5f, (lot.z0 + lot.z1) * 0.5f, lot.x1 - tx0, H, lot.z1 - lot.z0, r, g, b,
        e->mat_concrete, 0, 0.0f);
    /* a lit crown so the high ground reads from the street */
    box(e, (tx0 + lot.x1) * 0.5f, base + H + 0.25f, (lot.z0 + lot.z1) * 0.5f, 4.0f, 0.5f, 4.0f, 1.0f, 0.8f, 0.45f,
        e->mat_light, 0, 0.0f);
    BigoRoute *rt = c->route_count < BIGO_CITY_MAX_LANDMARKS ? &c->routes[c->route_count++] : NULL;
#define WP(px, py, pz) do { if (rt && rt->n < BIGO_CITY_ROUTE_MAX) { rt->x[rt->n] = (px); rt->y[rt->n] = (py); rt->z[rt->n] = (pz); rt->n++; } } while (0)
    float ax = x0 + STAIR_STRIP * 0.5f, bxs = x0 + STAIR_STRIP * 1.5f;
    float e1 = zs + STAIR_LANDING * 0.5f, e2 = zs + STAIR_LANDING * 1.5f + STAIR_RUN;
    WP(ax, base, zs - 4.0f);
    for (int k = 0; k < levels; k++) {
        float y0 = base + (float)k * T, y1 = y0 + T;
        int even = (k & 1) == 0;
        float sx0 = even ? x0 : x0 + STAIR_STRIP;
        ramp(e, sx0, zs + STAIR_LANDING, sx0 + STAIR_STRIP, zs + STAIR_LANDING + STAIR_RUN, y0, T, even ? 0 : 2, 0.62f, 0.58f, 0.50f);
        float lz0 = even ? zs + STAIR_LANDING + STAIR_RUN : zs, lz1 = lz0 + STAIR_LANDING;
        box(e, x0 + STAIR_STRIP, y1 - 1.0f, (lz0 + lz1) * 0.5f, 2.0f * STAIR_STRIP, 2.0f, STAIR_LANDING, 0.62f, 0.58f, 0.50f,
            e->mat_concrete, 0, 0.0f);
        WP(even ? ax : bxs, y1, even ? e2 : e1);       /* top of this flight, on its landing */
        WP(even ? bxs : ax, y1, even ? e2 : e1);       /* across to the next flight's strip */
    }
    WP(tx0 + 12.0f, base + H, ((levels - 1) & 1) ? e1 : e2);   /* off the last landing onto the roof */
#undef WP
    if (rt) rt->roof_y = base + H;
    add_pickup(c, bx, bz, 99, (tx0 + lot.x1) * 0.5f, base + H + 1.0f, (lot.z0 + lot.z1) * 0.5f + 12.0f, BIGO_PICKUP_SHRINE);
    roof_loot(c, bx, bz, 9, (tx0 + lot.x1) * 0.5f, base + H + 1.0f, (lot.z0 + lot.z1) * 0.5f - 6.0f, 0);
    c->landmarks++;
}

/* A building that is not one of the founder's: shaped by its district. */
static void emit_generic(Emit *e, int district, Rect lot, float base, float h, unsigned hh) {
    float cx = (lot.x0 + lot.x1) * 0.5f, cz = (lot.z0 + lot.z1) * 0.5f, lw = lot.x1 - lot.x0, ld = lot.z1 - lot.z0;
    switch (district) {
    case BIGO_DISTRICT_DOWNTOWN: {
        float in = 4.0f, g = 0.40f + 0.12f * (float)(hh % 3u) / 2.0f;
        box(e, cx, base + h * 0.5f, cz, lw - 2 * in, h, ld - 2 * in, g, g + 0.04f, g + 0.12f, e->mat_glass, 0, 0.0f);
        if (hh & 1u) box(e, cx, base + h + h * 0.15f, cz, (lw - 2 * in) * 0.6f, h * 0.3f, (ld - 2 * in) * 0.6f,
                         g * 0.9f, g * 0.95f, g * 1.1f, e->mat_glass, 0, 0.0f);
        break;
    }
    case BIGO_DISTRICT_LOFTS:
        box(e, cx, base + h * 0.5f, cz, lw - 8.0f, h, ld - 8.0f, 0.55f, 0.38f, 0.22f, e->mat_brick, 0, 0.0f);
        break;
    case BIGO_DISTRICT_MARKET: {
        /* a shop set back from the pavement, an awning over its front, two stalls before it */
        float sw = lw - 14.0f, sd = ld - 18.0f;
        float rr = 0.55f + 0.3f * (float)(hh % 5u) / 4.0f, gg = 0.35f + 0.3f * (float)((hh >> 3) % 5u) / 4.0f;
        box(e, cx, base + h * 0.5f, cz + 4.0f, sw, h, sd, 0.82f, 0.78f, 0.68f, e->mat_plaster, 0, 0.0f);
        box(e, cx, base + 9.5f, cz + 4.0f - sd * 0.5f - 3.0f, sw, 0.5f, 6.0f, rr, gg, 0.2f, e->mat_wood, 0, 0.0f);
        box(e, cx - sw * 0.25f, base + 2.0f, lot.z0 + 3.0f, 6.0f, 4.0f, 3.0f, 0.55f, 0.40f, 0.26f, e->mat_wood, 0, 0.0f);
        box(e, cx + sw * 0.25f, base + 2.0f, lot.z0 + 3.0f, 6.0f, 4.0f, 3.0f, 0.55f, 0.40f, 0.26f, e->mat_wood, 0, 0.0f);
        break;
    }
    case BIGO_DISTRICT_CIVIC: {
        box(e, cx, base + h * 0.5f, cz + 6.0f, lw - 12.0f, h, ld - 24.0f, 0.82f, 0.78f, 0.68f, e->mat_plaster, 0, 0.0f);
        for (int k = 0; k < 4; k++)   /* a portico */
            box(e, lot.x0 + 12.0f + (float)k * (lw - 24.0f) / 3.0f, base + h * 0.4f, lot.z0 + 8.0f, 2.5f, h * 0.8f, 2.5f,
                0.86f, 0.84f, 0.80f, e->mat_plaster, 0, 0.0f);
        box(e, cx, base + h * 0.8f + 0.75f, lot.z0 + 12.0f, lw - 18.0f, 1.5f, 12.0f, 0.86f, 0.84f, 0.80f, e->mat_plaster, 0, 0.0f);
        break;
    }
    case BIGO_DISTRICT_PARK: {
        /* trees on a grid, the middle left open as a lawn */
        for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) {
            if ((a == 1 || a == 2) && (b == 1 || b == 2)) continue;
            unsigned t = h32(hh + (unsigned)(a * 7 + b));
            if (t % 3u == 0u) continue;
            float tx = lot.x0 + (0.5f + (float)a) * lw / 4.0f + (float)((int)(t % 9u) - 4);
            float tz = lot.z0 + (0.5f + (float)b) * ld / 4.0f + (float)((int)((t >> 4) % 9u) - 4);
            float th = 9.0f + (float)(t % 6u);
            box(e, tx, base + th * 0.5f, tz, 1.6f, th, 1.6f, 0.40f, 0.28f, 0.18f, e->mat_bark, 0, 0.0f);
        }
        break;
    }
    default: {   /* INDUSTRIAL: a warehouse, and a stack of containers you can jump up onto its roof */
        float ww = lw - 12.0f, wd = ld - 26.0f;
        box(e, cx, base + h * 0.5f, cz + 7.0f, ww, h, wd, 0.45f, 0.48f, 0.52f, e->mat_metal, 0, 0.0f);
        int steps = (int)(h / 7.0f);
        if (steps > 5) steps = 5;
        float front = cz + 7.0f - wd * 0.5f;     /* the warehouse's south face */
        for (int k = 0; k < steps; k++) {
            float ch = 7.0f * (float)(k + 1);
            if (k == steps - 1) ch = h;            /* the last stack is flush with the roof */
            float col[3][3] = { { 0.65f, 0.25f, 0.15f }, { 0.15f, 0.40f, 0.60f }, { 0.25f, 0.50f, 0.25f } };
            const float *cc = col[(hh + (unsigned)k) % 3u];
            box(e, lot.x0 + 10.0f + (float)k * 11.0f, base + ch * 0.5f, front - 6.0f + (k == steps - 1 ? 3.0f : 0.0f),
                11.0f, ch, 12.0f, cc[0], cc[1], cc[2], e->mat_metal, 0, 0.0f);
        }
        break;
    }
    }
}

static Rect inset(Rect r, float k) { Rect o = { r.x0 + k, r.z0 + k, r.x1 - k, r.z1 - k }; return o; }

/* the lots of a block: 1, 2 (split on the hashed axis) or 4 */
static int split_lots(Rect u, int n, float alley, unsigned h, Rect *out) {
    if (n <= 1) { out[0] = u; return 1; }
    float mx = (u.x0 + u.x1) * 0.5f, mz = (u.z0 + u.z1) * 0.5f, a = alley * 0.5f;
    if (n == 2) {
        if (h & 1u) { Rect l = { u.x0, u.z0, mx - a, u.z1 }, r = { mx + a, u.z0, u.x1, u.z1 }; out[0] = l; out[1] = r; }
        else        { Rect l = { u.x0, u.z0, u.x1, mz - a }, r = { u.x0, mz + a, u.x1, u.z1 }; out[0] = l; out[1] = r; }
        return 2;
    }
    Rect q[4] = { { u.x0, u.z0, mx - a, mz - a }, { mx + a, u.z0, u.x1, mz - a },
                  { u.x0, mz + a, mx - a, u.z1 }, { mx + a, mz + a, u.x1, u.z1 } };
    memcpy(out, q, sizeof q);
    return 4;
}

static void emit_block_ground(Emit *e, int bx, int bz) {
    BigoCity *c = e->c;
    int d = bigo_city_district_of(c, bx, bz);
    int m = bigo_city_level(c, bx, bz);
    int l1 = bigo_city_level(c, bx + 1, bz), l2 = bigo_city_level(c, bx, bz + 1), l3 = bigo_city_level(c, bx + 1, bz + 1);
    if (l1 < m) m = l1;
    if (l2 < m) m = l2;
    if (l3 < m) m = l3;
    float x0 = (float)(bx * c->pitch) + (float)c->street * 0.5f, z0 = (float)(bz * c->pitch) + (float)c->street * 0.5f;
    if (d == BIGO_DISTRICT_PARK || bigo_block_plan_of(c, bx, bz) == BIGO_PLAN_HOUSES) slab(e, x0, z0, x0 + (float)c->block, z0 + (float)c->block, (float)(m * c->terrace), 0.30f, 0.46f, 0.24f);
    else slab(e, x0, z0, x0 + (float)c->block, z0 + (float)c->block, (float)(m * c->terrace), PAVEMENT);
}

static void emit_block_buildings(Emit *e, int bx, int bz) {
    BigoCity *c = e->c;
    int d = bigo_city_district_of(c, bx, bz);
    c->district_count[d]++;
    int m = bigo_city_level(c, bx, bz);
    int l1 = bigo_city_level(c, bx + 1, bz), l2 = bigo_city_level(c, bx, bz + 1), l3 = bigo_city_level(c, bx + 1, bz + 1);
    if (l1 < m) m = l1;
    if (l2 < m) m = l2;
    if (l3 < m) m = l3;
    float base = (float)(m * c->terrace);
    float x0 = (float)(bx * c->pitch) + (float)c->street * 0.5f, z0 = (float)(bz * c->pitch) + (float)c->street * 0.5f;
    Rect blk = { x0, z0, x0 + (float)c->block, z0 + (float)c->block };
    Rect usable = inset(blk, (float)bigo_city_sidewalk());
    if (bigo_block_plan_of(c, bx, bz) != BIGO_PLAN_LOTS) { bigo_emit_lots(e, bx, bz, base); c->shell_buildings++; return; }
    Rect lots[4];
    unsigned hb = hash4(c->seed, bx, bz, 0xB10Cu);
    int n = split_lots(usable, bigo_city_lots(d, (int)(hb % 100u)), (float)bigo_city_alley(), hb >> 7, lots);
    float scale = (float)bigo_city_prefab_scale_permille() / 1000.0f;
    int landmark_lot = -1;
    if (bigo_city_landmark(d, roll100(c->seed, bx, bz, 0x1A4Du))) {
        for (int k = 0; k < n; k++)   /* the first lot big enough to hold a tower and its stairs */
            if (lots[k].x1 - lots[k].x0 >= 2.0f * STAIR_STRIP + 30.0f && lots[k].z1 - lots[k].z0 >= 2.0f * STAIR_LANDING + STAIR_RUN + 4.0f) { landmark_lot = k; break; }
    }
    for (int k = 0; k < n; k++) {
        unsigned hl = hash4(c->seed, bx * 4 + k, bz, 0x107u);
        if (k == landmark_lot) {
            int lv = (int)ceilf((float)bigo_city_height(d == BIGO_DISTRICT_PARK ? 0 : d, (int)(hl % 100u)) / (float)c->terrace);
            if (lv < 3) lv = 3;
            emit_landmark(e, bx, bz, lots[k], base, lv, d);
            continue;
        }
        if (d == BIGO_DISTRICT_LOFTS || d == BIGO_DISTRICT_CIVIC) {
            int q = 0, p = pick_prefab(c, d, lots[k], scale, hl, &q);
            if (p >= 0) {
                float cx = (lots[k].x0 + lots[k].x1) * 0.5f, cz = (lots[k].z0 + lots[k].z1) * 0.5f;
                if (e->founder_count < FOUNDERS_MAX) {
                    Founder *f = &e->founders[e->founder_count++];
                    f->id = hl; f->p = p; f->q = q; f->district = d; f->open = 0;
                    f->cx = cx; f->cz = cz; f->base = base;
                }
                continue;
            }
        }
        float h = (float)bigo_city_height(d, (int)(hl % 100u));
        emit_generic(e, d, lots[k], base, h, hl);
        if (d != BIGO_DISTRICT_PARK) {
            float top = d == BIGO_DISTRICT_DOWNTOWN && (hl & 1u) ? h * 1.3f : h;
            float back = d == BIGO_DISTRICT_MARKET ? 4.0f : d == BIGO_DISTRICT_CIVIC ? 6.0f : d == BIGO_DISTRICT_INDUSTRIAL ? 7.0f : 0.0f;
            roof_loot(c, bx, bz, k, (lots[k].x0 + lots[k].x1) * 0.5f, base + top + 1.0f, (lots[k].z0 + lots[k].z1) * 0.5f + back,
                      d == BIGO_DISTRICT_INDUSTRIAL ? 1 : 2);
        }
        c->shell_buildings++;
    }
    /* scrap crates in the alleys and along the pavement */
    int crates = bigo_city_crates(d, roll100(c->seed, bx, bz, 0xC4A7u));
    for (int k = 0; k < crates; k++) {
        unsigned hc = hash4(c->seed, bx, bz, 0xC0u + (unsigned)k);
        float t = (float)(hc % 1000u) / 1000.0f, sw = (float)bigo_city_sidewalk() * 0.5f;
        float px, pz;
        switch ((hc >> 10) & 3u) {
        case 0: px = blk.x0 + sw; pz = blk.z0 + t * (float)c->block; break;
        case 1: px = blk.x1 - sw; pz = blk.z0 + t * (float)c->block; break;
        case 2: px = blk.x0 + t * (float)c->block; pz = blk.z0 + sw; break;
        default: px = blk.x0 + t * (float)c->block; pz = blk.z1 - sw; break;
        }
        add_pickup(c, bx, bz, k, px, base + 1.0f, pz, BIGO_PICKUP_CRATE);
    }
}

/* ---- the founder's buildings: detail where it shows ---------------------------------------------------------------
 * Every one starts as a shell. The near ones are OPEN: no shell, all their floors, walls and stairs. What is left of the
 * box cap goes to the single boxes that look biggest from the focus: the small things of open buildings, and the big
 * walls and windows of closed ones, worn over the shell (which stands a little inside them, so a wall that did not make
 * the cut reads as wall). So a building is never swapped in front of you: it is dressed as you come, big things first. */
#define SHELL_INSET 1.0f
#define SURE 82.0f                       /* what is this near goes in first, however small: nothing may come within 60 */
typedef struct { float score; int f, k; } DetailRef;

static float prefab_box_size(const BigoPrefabBox *b, float scale) {
    float a = b->w * b->h, t = b->w * b->d;
    if (t > a) a = t;
    t = b->h * b->d;
    if (t > a) a = t;
    return sqrtf(a) * scale;
}
static int is_core(const BigoPrefabBox *b, float scale) {   /* what an open building always has */
    return b->ramp || prefab_box_size(b, scale) >= (float)bigo_city_core_size();
}
static float rect_dist(float fx, float fz, float cx, float cz, float w, float d) {
    float dx = fabsf(fx - cx) - w * 0.5f, dz = fabsf(fz - cz) - d * 0.5f;
    if (dx < 0.0f) dx = 0.0f;
    if (dz < 0.0f) dz = 0.0f;
    return sqrtf(dx * dx + dz * dz);
}
static int cmp_founder(const void *a, const void *b) {
    const Founder *x = a, *y = b;
    if (x->dist != y->dist) return x->dist < y->dist ? -1 : 1;
    return x->id < y->id ? -1 : x->id > y->id;
}
static int cmp_detail(const void *a, const void *b) {
    const DetailRef *x = a, *y = b;
    if (x->score != y->score) return x->score > y->score ? -1 : 1;
    return x->f != y->f ? x->f - y->f : x->k - y->k;
}
static int was_open(const BigoCity *c, unsigned id) {
    for (int i = 0; i < c->open_count; i++) if (c->open[i] == id) return 1;
    return 0;
}

static void emit_founders(Emit *e) {
    static DetailRef refs[FOUNDERS_MAX * 64 + CITY_DETAILS_MAX];
    BigoCity *c = e->c;
    const float scale = (float)bigo_city_prefab_scale_permille() / 1000.0f;
    const float facade = (float)bigo_city_facade_size(), min_angle = (float)bigo_city_min_angle() * 0.001f;
    const float open_m = (float)bigo_city_open_m(), keep_m = (float)bigo_city_keep_m();
    int n = e->founder_count, nref = 0;
    for (int i = 0; i < n; i++) {
        Founder *f = &e->founders[i];
        const BigoPrefab *pf = &BIGO_PREFABS[f->p];
        f->dist = rect_dist(c->fx, c->fz, f->cx, f->cz, (f->q & 1 ? pf->d : pf->w) * scale, (f->q & 1 ? pf->w : pf->d) * scale);
        if (was_open(c, f->id)) { f->open = 1; f->dist -= keep_m - open_m; }   /* (its place in the queue, too) */
    }
    qsort(e->founders, (size_t)n, sizeof *e->founders, cmp_founder);
    int left = BOX_CAP - e->lvl->count - n;   /* a shell each, whatever happens */
    int open_n = 0;
    for (int i = 0; i < n; i++) {   /* nearest first: open what is near and fits */
        Founder *f = &e->founders[i];
        const BigoPrefab *pf = &BIGO_PREFABS[f->p];
        int cores = 0;
        for (int k = 0; k < pf->count; k++) cores += is_core(&BIGO_PREFAB_BOXES[pf->first + k], scale);
        f->open = f->dist < open_m && cores <= left && open_n < BIGO_CITY_OPEN_MAX;
        if (f->open) { left -= cores; open_n++; }
    }
    c->open_count = 0;
    for (int i = 0; i < n; i++) {
        const Founder *f = &e->founders[i];
        const BigoPrefab *pf = &BIGO_PREFABS[f->p];
        float w = pf->w * scale - 2.0f * SHELL_INSET, d = pf->d * scale - 2.0f * SHELL_INSET, h = pf->h * scale - SHELL_INSET;
        if (f->q & 1) { float t = w; w = d; d = t; }
        if (f->open) { c->open[c->open_count++] = f->id; c->prefab_buildings++; }
        else {
            if (f->district == BIGO_DISTRICT_LOFTS) box(e, f->cx, f->base + h * 0.5f, f->cz, w, h, d, 0.55f, 0.38f, 0.22f, e->mat_brick, 0, 0.0f);
            else box(e, f->cx, f->base + h * 0.5f, f->cz, w, h, d, 0.82f, 0.78f, 0.68f, e->mat_plaster, 0, 0.0f);
            c->shell_buildings++;
        }
        for (int k = 0; k < pf->count; k++) {
            const BigoPrefabBox *b = &BIGO_PREFAB_BOXES[pf->first + k];
            float size = prefab_box_size(b, scale), x, z;
            if (f->open && is_core(b, scale)) { emit_prefab_box(e, f->p, k, f->q, f->cx, f->cz, f->base, scale); continue; }
            if (!f->open && size < facade) continue;
            rotate_q(b->x * scale, b->z * scale, f->q, &x, &z);
            float dist = rect_dist(c->fx, c->fz, f->cx + x, f->cz + z, (f->q & 1 ? b->d : b->w) * scale, (f->q & 1 ? b->w : b->d) * scale);
            float score = size / (dist > 1.0f ? dist : 1.0f);
            if (score < min_angle || nref >= (int)(sizeof refs / sizeof refs[0])) continue;
            refs[nref].score = score + (dist < SURE ? 100.0f : 0.0f); refs[nref].f = i; refs[nref].k = k; nref++;
        }
    }
    for (int i = 0; i < e->detail_count && nref < (int)(sizeof refs / sizeof refs[0]); i++) {   /* the houses' and the shops' own */
        const LevelBox *b = &e->details[i].b;
        float dist = rect_dist(c->fx, c->fz, b->x, b->z, b->w, b->d);
        refs[nref].score = min_angle * e->details[i].reach / (dist > 1.0f ? dist : 1.0f) + (dist < SURE ? 100.0f : 0.0f); refs[nref].f = -1; refs[nref].k = i; nref++;
    }
    qsort(refs, (size_t)nref, sizeof refs[0], cmp_detail);
    for (int r = 0; r < nref && e->lvl->count < BOX_CAP; r++) {
        if (refs[r].f < 0) { e->lvl->boxes[e->lvl->count++] = e->details[refs[r].k].b; continue; }
        const Founder *f = &e->founders[refs[r].f];
        emit_prefab_box(e, f->p, refs[r].k, f->q, f->cx, f->cz, f->base, scale);
    }
}

int bigo_city_build(BigoCity *c, CustomLevelData *lvl, int cbx, int cbz) {   /* stood on the block's near crossing */
    c->built = 0;
    int pitch = bigo_city_block() + bigo_city_street();
    c->cbx = cbx; c->cbz = cbz;
    return bigo_city_build_at(c, lvl, (float)(cbx * pitch), (float)(cbz * pitch));
}

int bigo_city_build_at(BigoCity *c, CustomLevelData *lvl, float fx, float fz) {
    int R = bigo_city_radius();
    memset(lvl, 0, sizeof *lvl);
    c->block = bigo_city_block(); c->street = bigo_city_street(); c->pitch = c->block + c->street; c->terrace = bigo_city_terrace();
    if (c->built && !c->pinned) {   /* the window moves when the focus is well out of its centre block */
        float half = (float)c->pitch * 0.5f, reach = half + (float)bigo_city_slack_m(), s = (float)c->street * 0.5f;
        if (fabsf(fx - ((float)(c->cbx * c->pitch) + s + half)) > reach) c->cbx = bigo_city_block_of(c, fx);
        if (fabsf(fz - ((float)(c->cbz * c->pitch) + s + half)) > reach) c->cbz = bigo_city_block_of(c, fz);
    }
    int cbx = c->cbx, cbz = c->cbz;
    c->fx = fx; c->fz = fz;
    snprintf(lvl->name, sizeof lvl->name, "bigo_%08x_%d_%d", c->seed, cbx, cbz);
    lvl->ground_plane_enabled = 1;
    lvl->ground_plane_squares = 400;
    c->boxes = c->prefab_buildings = c->shell_buildings = c->ramps = c->landmarks = 0;
    memset(c->district_count, 0, sizeof c->district_count);
    c->pickup_count = 0; c->route_count = 0; c->pump_count = 0;

    static Founder founders[FOUNDERS_MAX];
    static CityDetail details[CITY_DETAILS_MAX];
    Emit e = { .c = c, .lvl = lvl, .founders = founders, .details = details };
    e.mat_concrete = add_material(lvl, "concrete", "standard", 0.10f, 18.0f, 0.34f);
    e.mat_brick = add_material(lvl, "brick", "standard", 0.06f, 8.0f, 0.30f);
    e.mat_glass = add_material(lvl, "glass", "glass", 0.6f, 90.0f, 0.2f);
    e.mat_metal = add_material(lvl, "metal", "standard", 0.55f, 90.0f, 0.26f);
    e.mat_wood = add_material(lvl, "wood", "standard", 0.05f, 6.0f, 0.4f);
    e.mat_plaster = add_material(lvl, "plaster", "standard", 0.05f, 6.0f, 0.34f);
    e.mat_light = add_material(lvl, "hps_light", "hps_light", 0.1f, 8.0f, 0.3f);
    e.mat_boards = add_material(lvl, "clapboard", "standard", 0.05f, 6.0f, 0.34f);
    e.mat_shingle = add_material(lvl, "shingle", "standard", 0.05f, 6.0f, 0.4f);
    e.mat_stucco = add_material(lvl, "stucco", "standard", 0.05f, 6.0f, 0.34f);
    e.mat_pump = add_material(lvl, "pump", "standard", 0.4f, 40.0f, 0.3f);
    e.mat_bark = add_material(lvl, "bark", "standard", 0.05f, 6.0f, 0.4f);   /* a tree: this box is its trunk; the client draws the rest of it */

    /* 1. the ground: every intersection, every street, every block's floor -- the walkable network comes first */
    for (int i = cbx - R; i <= cbx + R + 1; i++)
        for (int j = cbz - R; j <= cbz + R + 1; j++) {
            emit_intersection(&e, i, j);
            if (i <= cbx + R) emit_street(&e, i, j, 0);
            if (j <= cbz + R) emit_street(&e, i, j, 1);
        }
    for (int bx = cbx - R; bx <= cbx + R; bx++)
        for (int bz = cbz - R; bz <= cbz + R; bz++) emit_block_ground(&e, bx, bz);

    /* 2. buildings; the founder's last, with every box that is left */
    for (int bx = cbx - R; bx <= cbx + R; bx++)
        for (int bz = cbz - R; bz <= cbz + R; bz++) emit_block_buildings(&e, bx, bz);
    emit_founders(&e);

    /* the run starts at intersection (0,0) */
    {
        float sx, sy, sz;
        bigo_city_spawn(c, &sx, &sy, &sz);
        lvl->spawner_count = 1;
        lvl->spawners[0].x = sx; lvl->spawners[0].y = sy; lvl->spawners[0].z = sz;
        lvl->spawners[0].team = -1; lvl->spawners[0].id = 1;
    }
    c->boxes = lvl->count;
    c->built = 1;
    return lvl->count;
}
