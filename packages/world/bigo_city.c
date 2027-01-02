/* bigo_city.c -- see bigo_city.h. Geometry only; every number and choice is PARENA (bigo_city_rules.prn). */
#include "bigo_city.h"
#include "bigo_props.h"
#include "bigo_prefabs_gen.h"
#include "bigo_city_emit.h"
#include "bigo_lots.h"
#include "bigo_water.h"
#include "bigo_isles.h"
#include "bigo_ground.h"
#include "bigo_campus.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* PARENA, generated into packages/simulation/bigo_city_rules.c */
int bigo_city_block(void);
int bigo_city_street(void);
int bigo_city_sidewalk(void);
int bigo_city_alley(void);
int bigo_city_terrace(void); int bigo_plinth(void); int bigo_tower_style(int); int bigo_tower_pm(int, int, int);
int bigo_city_radius(void);
int bigo_city_refresh_m(void);
int bigo_city_slack_m(void);
int bigo_city_open_m(void);
int bigo_city_keep_m(void);
int bigo_city_core_size(void);
int bigo_city_facade_size(void);
int bigo_city_min_angle(void);
int bigo_city_zoned(int, int); int bigo_highway_exit(void); int bigo_shelter_pct(int); int bigo_dumpster_pct(int); int bigo_prop_lamp_gap(void); int bigo_highway_deep(void);
int bigo_zone_period(void);
int bigo_city_district_period(void);
int bigo_city_lots(int, int);
int bigo_city_height(int, int);
int bigo_city_landmark(int, int);
int bigo_city_crates(int, int);
int bigo_city_roof_shield_pct(int);
int bigo_city_roof_launcher_pct(int);
int bigo_city_prefab_scale_permille(void);
int bigo_kinds(void); int bigo_kind_pick(int); int bigo_kind_tier(int, int, int, int, int); int bigo_tier_half(int); int bigo_tier_walk(int); int bigo_kind_thick(int, int); int bigo_kind_zoned(int, int, int); int bigo_kind_start(int, int, int);
char *bigo_kind_label(int); char *bigo_name_first(int, int); char *bigo_name_last(int, int); int bigo_name_firsts(void); int bigo_name_lasts(void);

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
int water_coast_at(int, int); int water_canal_pct(int); int bigo_has_highway(const BigoCity *c);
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

float city_noise(unsigned seed, int i, int j, int period, float lo, float hi) { return value_noise(seed, i, j, period, lo, hi); }

static int patch_district(const BigoCity *c, int cx, int cz, unsigned again) {
    if (c->kind && cx >= -1 && cx <= 0 && cz >= -1 && cz <= 0) {      /* round where you arrive, which way round is the seed's */
        int d = bigo_kind_start(c->kind, ((cx + 1) * 2 + cz + 1 + (int)(hash4(c->seed, 1, 2, 0x57A7u) & 3u)) & 3, roll100(c->seed, cx, cz, 0x57A8u));
        if (d >= 0) return d;
    }
    float thick = value_noise(c->seed ^ 0x2A0E5u, cx, cz, bigo_zone_period(), (float)bigo_kind_thick(c->kind, 0), (float)bigo_kind_thick(c->kind, 1));
    return bigo_kind_zoned(c->kind, thick < 0.0f ? 0 : thick > 99.0f ? 99 : (int)thick, roll100(c->seed, cx, cz, 0xD15u + again * 0x51u));
}
int bigo_city_raw_district(const BigoCity *c, int cx, int cz) {      /* a patch's, whatever has been put there since */
    int d = patch_district(c, cx, cz, 0);
    if (((cx + cz) & 1) == 0) return d;
    for (unsigned again = 1; again <= 4; again++) {      /* every other patch asks its neighbours first: two alike make one dull one */
        if (d != patch_district(c, cx - 1, cz, 0) && d != patch_district(c, cx + 1, cz, 0) && d != patch_district(c, cx, cz - 1, 0) && d != patch_district(c, cx, cz + 1, 0)) break;
        d = patch_district(c, cx, cz, again);
    }
    return d;
}
int bigo_city_district_of(const BigoCity *c, int bx, int bz) {
    if (bigo_sea_block(c, bx)) return BIGO_DISTRICT_HARBOR;
    if (bigo_campus_block(c, bx, bz)) return BIGO_DISTRICT_CAMPUS;
    int p = bigo_city_district_period(); return bigo_city_raw_district(c, floordiv(bx, p), floordiv(bz, p));
}

const char *bigo_city_district_name(int d) {
    static const char *const n[BIGO_DISTRICTS] = { "DOWNTOWN", "LOFTS", "MARKET", "CIVIC", "PARK", "INDUSTRIAL", "SUBURBS", "RANCHES", "ROWHOUSES", "TRAILER PARK", "APARTMENTS", "THE STRIP", "THE GREEN", "THE HARBOR", "NEWELL UNIVERSITY" };
    return (d >= 0 && d < BIGO_DISTRICTS) ? n[d] : "?";
}

int bigo_city_block_of(const BigoCity *c, float v) {
    /* (most of) the street to a block's west and south counts as the one's before it; no kerb is nearer to the middle than an alley's */
    return (int)floorf((v - (c->kind ? 6.0f : (float)bigo_city_street() * 0.5f)) / (float)c->pitch);
}

int bigo_city_needs_refresh(const BigoCity *c, float x, float z) {
    if (!c->built) return 1;
    float dx = x - c->fx, dz = z - c->fz, r = (float)bigo_city_refresh_m();
    return dx * dx + dz * dz > r * r;
}

void bigo_city_spawn(const BigoCity *c, float *x, float *y, float *z) {
    *x = 0.0f; *z = 0.0f; *y = bigo_city_intersection_y(c, 0, 0) + 1.0f;
}

int bigo_city_kind_of(unsigned seed) { return bigo_kind_pick((int)(h32((seed ? seed : 1u) ^ 0xC17B1Du) >> 7 & 0xFFFFu)); }
void bigo_city_init_kind(BigoCity *c, unsigned seed, int kind) {
    memset(c, 0, sizeof *c);
    c->seed = seed ? seed : 1u;
    int dry = kind >= 0 && (kind & BIGO_KIND_DRY), bald = kind >= 0 && (kind & BIGO_KIND_NO_ISLES), bare = kind >= 0 && (kind & BIGO_KIND_BARE), plain = kind >= 0 && (kind & BIGO_KIND_NO_CAMPUS), slab = kind >= 0 && (kind & BIGO_KIND_SLAB), flat = kind >= 0 && (kind & BIGO_KIND_NO_PARK); if (dry || bald || bare || plain || slab || flat) kind = (kind & 0xFF) == 0xFF ? -1 : kind & 0xFF;
    c->kind = kind >= 0 && kind < bigo_kinds() ? kind : bigo_city_kind_of(seed);
    c->key = h32(c->seed) ^ (unsigned)c->kind * 0x9E3779B1u ^ (dry ? 0x0D21u : bald ? 0x0B1Du : bare ? 0x0BA3u : plain ? 0x0CA4u : flat ? 0x0DA5u : 0u) ^ (slab ? 0x51AB0u : 0u);
    c->campus = !(dry || bald || bare || plain);
    c->no_low = dry || bald || bare;
    c->slab = slab;
    if (!dry) c->coast = water_coast_at(c->kind, roll100(c->seed, 2, 3, 0xC0A5u));
    c->isles = c->coast > 0 && !bald;
    c->park = c->isles && !(bare || plain || flat);
    c->town = c->isles && slab;
    if (!dry && !c->coast) { c->canal = bigo_has_highway(c) && roll100(c->seed, 4, 1, 0xCA9Au) < water_canal_pct(c->kind); }
    c->pitch = bigo_city_block() + bigo_city_street(); c->terrace = bigo_city_terrace();
}
void bigo_city_init(BigoCity *c, unsigned seed) { bigo_city_init_kind(c, seed, -1); }
void bigo_city_name(const BigoCity *c, char *out, int size) { bigo_city_name_of(c->seed, c->kind, out, size); }
void bigo_city_name_of(unsigned seed, int kind, char *out, int size) {
    if (kind <= BIGO_KIND_CLASSIC || kind >= bigo_kinds()) { snprintf(out, (size_t)size, "%s", bigo_kind_label(0)); return; }
    unsigned h = hash4(seed ? seed : 1u, 3, 5, 0x4A3Eu);
    snprintf(out, (size_t)size, "%s %s", bigo_name_first(kind, (int)(h % (unsigned)bigo_name_firsts())), bigo_name_last(kind, (int)((h >> 8) % (unsigned)bigo_name_lasts())));
}
const char *bigo_city_kind_label(int kind) { return bigo_kind_label(kind); }

/* ---- how wide the streets are ----------------------------------------------------------------------------------------- */
int bigo_street_tier(const BigoCity *c, int axis, int line) {
    static struct { unsigned key; int line; signed char ok, tier; } kept[2][128];
    int k = line & 127; axis = axis ? 1 : 0;
    if (kept[axis][k].ok && kept[axis][k].key == c->key && kept[axis][k].line == line) return kept[axis][k].tier;
    int n = floordiv(line, 3), t = bigo_kind_tier(c->kind, axis, line - n * 3, (n + (int)(hash4(c->seed, axis, 9, 0x71E4u) & 1u)) & 1, roll100(c->seed, line, axis, 0x71E5u));
    if (line == 0 && t < 2) t = 2;                        /* where a run starts: room for a car, and for what comes */
    if (axis && bigo_highway(c, line)) t = 2;             /* (the highway is as wide as it was dug) */
    if (axis && c->kind && c->coast == line && line) t = 3;       /* the promenade */
    { const BigoCampus *q = bigo_campus(c); int p = bigo_city_district_period(), a = q ? line - (axis ? q->cx : q->cz) * p : -1; if (a > 0 && a < p) t = 2; else if (q && (a == 0 || a == p)) t = t < 2 ? 2 : t > 3 ? 3 : t; }      /* the university's walks, and what goes round it */
    kept[axis][k].key = c->key; kept[axis][k].line = line; kept[axis][k].tier = (signed char)t; kept[axis][k].ok = 1;
    return t;
}
float bigo_street_half(const BigoCity *c, int axis, int line) { return (float)bigo_tier_half(bigo_street_tier(c, axis, line)); }
float bigo_street_walk(const BigoCity *c, int axis, int line) { return (float)bigo_tier_walk(bigo_street_tier(c, axis, line)); }
void bigo_block_rect(const BigoCity *c, int bx, int bz, int inner, float out[4]) {
    float P = (float)c->pitch;
    out[0] = (float)bx * P + bigo_street_half(c, 1, bx); out[1] = (float)bz * P + bigo_street_half(c, 0, bz);
    out[2] = (float)(bx + 1) * P - bigo_street_half(c, 1, bx + 1); out[3] = (float)(bz + 1) * P - bigo_street_half(c, 0, bz + 1);
    if (inner) { out[0] += bigo_street_walk(c, 1, bx); out[1] += bigo_street_walk(c, 0, bz); out[2] -= bigo_street_walk(c, 1, bx + 1); out[3] -= bigo_street_walk(c, 0, bz + 1); }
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

void city_roof(BigoCity *c, float x, float y, float z, float w, float d, int kind, unsigned h) {
    if (c->roof_count >= BIGO_CITY_ROOFS_MAX) return;
    BigoRoof *r = &c->roofs[c->roof_count++]; r->x = x; r->y = y; r->z = z; r->w = w; r->d = d; r->kind = kind; r->h = h;
}
unsigned city_hash(unsigned seed, int bx, int bz, unsigned k) { return hash4(seed, bx, bz, k); }
int bigo_city_was_taken(const BigoCity *c, unsigned id) { return taken_has(c, id); }
void bigo_city_pump_gone(BigoCity *c, int k) {
    if (k < 0 || k >= c->pump_count || c->pumps[k].gone) return;
    c->pumps[k].gone = 1;
    if (c->taken_count < BIGO_CITY_TAKEN_MAX && !taken_has(c, c->pumps[k].id)) c->taken[c->taken_count++] = c->pumps[k].id;
    c->fx += 4.0f * (float)bigo_city_refresh_m();       /* bigo_city_needs_refresh: now */
}

void bigo_city_house(BigoCity *c, int k, int stands) {
    if (k < 0 || k >= (int)sizeof c->house || c->house[k] == stands) return;
    c->house[k] = (unsigned char)stands; c->town_rev++; if (c->built) { c->fx += 4.0f * (float)bigo_city_refresh_m(); }
}

static int box(Emit *e, float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, int mat,
               int ramp, float rot_y) {
    CustomLevelData *lvl = e->lvl;
    if (lvl->count >= BOX_CAP) e->c->over++;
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
/* a building's own mass: h up from `base`, and its walls go on below that, where the ground falls away from it */
static void stand(Emit *e, float cx, float cz, float w, float h, float d, float base, float r, float g, float b, int mat) {
    float under = (float)bigo_plinth();
    box(e, cx, base + (h - under) * 0.5f, cz, w, h + under, d, r, g, b, mat, 0, 0.0f);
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
int bigo_city_street_y(const BigoCity *c, float x, float z, float *y) { return bigo_city_floor_y(c, x, z, 1e9f, y); }
int bigo_city_floor_y(const BigoCity *c, float x, float z, float near_y, float *y) {
    float P = (float)c->pitch;
    if (c->coast && x > (float)c->coast * P + bigo_street_half(c, 1, c->coast)) return 0;      /* the shore, and the sea */
    int i = (int)floorf(x / P + 0.5f), j = (int)floorf(z / P + 0.5f), bx = (int)floorf(x / P), bz = (int)floorf(z / P);
    float ox = x - (float)i * P, oz = z - (float)j * P, sx = bigo_street_half(c, 1, i), sz = bigo_street_half(c, 0, j);
    if (fabsf(ox) > sx + 12.0f && fabsf(oz) > sz + 12.0f) return 0;
    if (fabsf(ox - bigo_street_off(c, i, bz, 1, z - (float)bz * P)) > sx && fabsf(oz - bigo_street_off(c, bx, j, 0, x - (float)bx * P)) > sz) return 0;
    if (bigo_highway_deck(c, x, z, y) && near_y > *y - 0.5f * (float)bigo_highway_deep()) return 1;
    *y = bigo_city_ground_y(c, x, z);
    return 1;
}

static int sgn(int v) { return (v > 0) - (v < 0); }
/* does the straight line between the two run into the highway's cutting? */
static int cut_off(const BigoCity *c, float fx, float fz, float tx, float tz) {
    float P = (float)c->pitch, y; int i = (int)floorf((fx + tx) * 0.5f / P + 0.5f);
    if (!bigo_highway(c, i) || (fx - (float)i * P) * (tx - (float)i * P) >= 0.0f) return 0;
    float z = fz + (tz - fz) * ((float)i * P - fx) / (tx - fx); int j = (int)floorf(z / P);
    return bigo_highway_sunk(c, i, j, z - (float)j * P) > BIGO_WALLED && !bigo_highway_deck(c, (float)i * P, z, &y);
}
static int route(const BigoCity *c, float fx, float fy, float fz, float tx, float ty, float tz, float *wx, float *wz);
int bigo_city_route(const BigoCity *c, float fx, float fy, float fz, float tx, float ty, float tz, float *wx, float *wz) {
    if (c->campus) { int u = bigo_campus_route(c, fx, fy, fz, tx, ty, tz, wx, wz); if (u >= 0) return u; }      /* both of them at the university: it knows its own doors and stairs */
    if (c->canal) {
        if (bigo_highway_down(c, fx, fy, fz)) return 0;                       /* in it: they have other worries */
        if (bigo_highway_down(c, tx, ty, tz)) {                               /* nobody follows into a canal: to the edge of it, and there they stay */
            float K = floorf(tx / (float)c->pitch + 0.5f) * (float)c->pitch, ex = fx < K ? K - 18.0f : K + 18.0f;
            if (route(c, fx, fy, fz, ex, 1e9f, tz, wx, wz)) return 1;
            int there = fabsf(ex - fx) + fabsf(tz - fz) < 3.0f; *wx = there ? fx : ex; *wz = there ? fz : tz; return 1;
        }
    }
    return route(c, fx, fy, fz, tx, ty, tz, wx, wz);
}
/* the pier between (fx, fz) and (tx, tz), both on the shore, or the one that somebody at (fx, fz) is under */
static int pier_between(const BigoCity *c, float fz, float tz, BigoPier *p) {
    float P = (float)c->pitch; int a = (int)floorf((fz < tz ? fz : tz) / P) - 1, b = (int)floorf((fz < tz ? tz : fz) / P) + 1;
    for (int k = a; k <= b; k++) if (bigo_pier(c, k, p) && (fabsf(fz - p->z) < p->wide * 0.5f + 2.5f || (fz - p->z) * (tz - p->z) < 0.0f)) return 1;
    return 0;
}
static int route(const BigoCity *c, float fx, float fy, float fz, float tx, float ty, float tz, float *wx, float *wz) {
    if (c->coast) {      /* the shore: straight along it, straight up from it to the promenade, and straight down to it from there */
        float X = (float)(c->coast * c->pitch), half = bigo_street_half(c, 1, c->coast);
        if (fx > X + (float)c->pitch) return 0;                            /* out at sea, or on an island: nothing but straight on */
        if (fx > X + half) {
            BigoPier p; int pier = pier_between(c, fz, tz, &p);
            if (pier && fabsf(fz - p.z) < p.wide * 0.5f + 2.5f) {       /* on it: back the way they came. Beside it, where one does not get under it: out from there */
                if (fy > p.y - 0.8f && fx > p.x0) { if (tx > X + half && fabsf(tz - p.z) < p.wide * 0.5f) return 0; *wx = X; *wz = p.z; return 1; }
                if (fx > p.x0) { *wx = fx; *wz = p.z + (fz < p.z ? -1.0f : 1.0f) * (p.wide * 0.5f + 6.0f); return 1; }
            }
            if (tx > X - half && !pier) return 0;
            *wx = X; *wz = fz; return 1;                                    /* (from one side of a pier to the other: by the street) */
        }
        if (tx > X + half) { if (fabsf(fx - X) <= half && fabsf(tz - fz) < 40.0f) return 0; tx = X; ty = 0.0f; }
    }
    float P = (float)c->pitch, dx = tx - fx, dz = tz - fz;
    int fd = bigo_highway_down(c, fx, fy, fz), td = bigo_highway_down(c, tx, ty, tz), cut = !fd && !td && cut_off(c, fx, fz, tx, tz);
    if (fd == td && !cut && dx * dx + dz * dz < 40.0f * 40.0f) return 0;     /* close: straight in */
    int fi = (int)floorf(fx / P + 0.5f), fj = (int)floorf(fz / P + 0.5f);
    int on_x = fabsf(fx - (float)fi * P) <= bigo_street_half(c, 1, fi), on_z = fabsf(fz - (float)fj * P) <= bigo_street_half(c, 0, fj);
    int ti = (int)floorf(tx / P + 0.5f), tj = (int)floorf(tz / P + 0.5f);
    int t_on_x = fabsf(tx - (float)ti * P) <= bigo_street_half(c, 1, ti), t_on_z = fabsf(tz - (float)tj * P) <= bigo_street_half(c, 0, tj);
    /* the highway. Down in it there is only along: to them, or to where it comes up; and that is where to get in after somebody, too */
    if (!fd && on_x && bigo_highway_bridge(c, fi, fj)) on_z = 1;         /* (a bridge's pavement) */
    int along_it = (fd || (on_x && bigo_highway(c, fi) && !bigo_highway_bridge(c, fi, fj)));
    if (along_it && td && ti == fi) { *wx = (float)fi * P; *wz = tz; return 1; }
    if (fd || td) {
        float at = (fd ? fz : tz) / P, best = 1e9f; int e = bigo_highway_exit(), low = floordiv((int)floorf(at), e) * e, up = low;
        for (int k = low; k <= low + e; k += e) { float d = fabsf(fz - (float)k * P) + fabsf(tz - (float)k * P); if (d < best) { best = d; up = k; } }
        if (fd) { *wx = (float)fi * P; *wz = (float)up * P; return 1; }
        tj = up; tx = (float)ti * P; tz = (float)up * P; t_on_z = 1;
    } else if (along_it && !on_z) { *wx = (float)fi * P; *wz = (float)fj * P; return 1; }      /* on a ramp: up it */
    if (!on_x && !on_z) {                                            /* off the streets: straight, unless the cutting is in the way */
        if (!bigo_highway(c, fi) || fabsf(fx - (float)fi * P) > (cut || td ? 40.0f : 24.0f)) return 0;
        if (!cut && !td && ti == fi && fabsf(tx - fx) < 12.0f) return 0;      /* up the same pavement */
        float a = floorf(fz / P) * P, b = a + P;
        *wx = fx; *wz = fabsf(fz - a) + fabsf(tz - a) <= fabsf(fz - b) + fabsf(tz - b) ? a : b;
        return 1;
    }
    /* nobody walks along the highway's own street to somewhere beside it: they go to the next street on that side of it */
    int aim = ti; float ax = tx;                                     /* (ax: where along x that is) */
    if (bigo_highway(c, ti)) {
        t_on_x = 0;
        if (tj != fj) { aim = tx < (float)ti * P || (tx == (float)ti * P && fx < tx) ? ti - 1 : ti + 1; }
    }
    if (on_x && on_z) {                                              /* at a crossing: one block along an axis */
        int di = aim - fi, dj = tj - fj;
        if (bigo_highway(c, fi)) {                                   /* across it, whatever else */
            if (di == 0 && fabsf(tx - fx) < 6.0f) return 0;
            *wx = di ? (float)(fi + sgn(di)) * P : tx; *wz = (float)fj * P;
            return 1;
        }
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
        int jn = (ti == fi ? tz : (float)tj * P) > fz ? (int)ceilf(fz / P) : (int)floorf(fz / P);
        *wx = (float)fi * P; *wz = (float)jn * P;
        return 1;
    }
    if (tj == fj && t_on_z) { *wx = tx; *wz = (float)fj * P; return 1; }   /* on a street along x, row fj */
    if (tj != fj) ax = (float)aim * P;
    else if (bigo_highway(c, ti) && fabsf(tx - fx) < 6.0f) return 0;       /* on the pavement beside it: up that */
    int in = ax > fx ? (int)ceilf(fx / P) : (int)floorf(fx / P);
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
    stand(e, (tx0 + lot.x1) * 0.5f, (lot.z0 + lot.z1) * 0.5f, lot.x1 - tx0, H, lot.z1 - lot.z0, base, r, g, b, e->mat_concrete);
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
        box(e, x0 + STAIR_STRIP, y1 - 1.0f + (c->kind && k == levels - 1 ? 0.03f : 0.0f), (lz0 + lz1) * 0.5f, 2.0f * STAIR_STRIP, 2.0f, STAIR_LANDING, 0.62f, 0.58f, 0.50f,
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

/* A building that is not one of the founder's: shaped by its district. How high its roof is, in the middle */
static float emit_generic(Emit *e, int district, Rect lot, float base, float h, unsigned hh) {
    float cx = (lot.x0 + lot.x1) * 0.5f, cz = (lot.z0 + lot.z1) * 0.5f, lw = lot.x1 - lot.x0, ld = lot.z1 - lot.z0;
    switch (district) {
    case BIGO_DISTRICT_DOWNTOWN: {
        int style = bigo_tower_style((int)((hh >> 5) % 100u)), pick = (int)((hh >> 13) % 4u); float t[3], w = lw - 8.0f, d = ld - 8.0f, F = 12.0f;
        for (int k = 0; k < 3; k++) t[k] = (float)bigo_tower_pm(style, pick, k) * 0.001f;
        h = F * ceilf(h / F);
        if (style == 2) {        /* a brick block: broad, not so high, and a hut on the roof */
            h = F * ceilf(h * 0.55f / F);
            stand(e, cx, cz, w, h + 2.0f, d, base, 0.55f, 0.38f, 0.30f, e->mat_rowbrick);
            box(e, cx, base + h + 6.0f, cz - d * 0.22f, 13.0f, 8.0f, 11.0f, 0.50f, 0.36f, 0.30f, e->mat_brick, 0, 0.0f);
            city_roof(e->c, cx, base + h + 2.0f, cz, w, d, BIGO_ROOF_BRICK, hh);
            return h + 2.0f;
        }
        if (style == 0) {        /* glass: a stone foot, the shaft, and now and then a smaller one on top */
            float foot = F, top = h, k = 0.90f;
            stand(e, cx, cz, w, foot, d, base, 0.62f, 0.62f, 0.62f, e->mat_tower);
            box(e, cx, base + (foot + h) * 0.5f, cz, w * k, h - foot, d * k, t[0], t[1], t[2], e->mat_tower, 0, 0.0f);
            if (hh & 1u) { top = h + F * ceilf(h * 0.25f / F); box(e, cx, base + (h + top) * 0.5f, cz, w * 0.6f, top - h, d * 0.6f, t[0] * 0.95f, t[1] * 0.95f, t[2], e->mat_tower, 0, 0.0f); }
            city_roof(e->c, cx, base + top, cz, w * (hh & 1u ? 0.6f : k), d * (hh & 1u ? 0.6f : k), BIGO_ROOF_GLASS, hh);
            return top;
        }
        float a = F * ceilf(h * 0.45f / F), b = F * ceilf(h * 0.80f / F), top = h + 2.0f * F;      /* stone: three steps */
        stand(e, cx, cz, w, a, d, base, t[0], t[1], t[2], e->mat_rowplain);
        box(e, cx, base + (a + b) * 0.5f, cz, w * 0.76f, b - a, d * 0.76f, t[0], t[1], t[2], e->mat_rowplain, 0, 0.0f);
        box(e, cx, base + (b + top) * 0.5f, cz, w * 0.48f, top - b, d * 0.48f, t[0], t[1], t[2], e->mat_rowplain, 0, 0.0f);
        city_roof(e->c, cx, base + top, cz, w * 0.48f, d * 0.48f, BIGO_ROOF_STONE, hh);
        return top;
    }
    case BIGO_DISTRICT_LOFTS: case BIGO_DISTRICT_APARTMENTS:
        city_roof(e->c, cx, base + h, cz, lw - 8.0f, ld - 8.0f, BIGO_ROOF_BRICK, hh);
        stand(e, cx, cz, lw - 8.0f, h, ld - 8.0f, base, 0.55f, 0.38f, 0.22f, e->mat_brick);
        break;
    case BIGO_DISTRICT_MARKET: {
        /* a shop set back from the pavement, an awning over its front, two stalls before it */
        float sw = lw - 14.0f, sd = ld - 18.0f;
        float rr = 0.55f + 0.3f * (float)(hh % 5u) / 4.0f, gg = 0.35f + 0.3f * (float)((hh >> 3) % 5u) / 4.0f;
        stand(e, cx, cz + 4.0f, sw, h, sd, base, 0.82f, 0.78f, 0.68f, e->mat_plaster);
        box(e, cx, base + 9.5f, cz + 4.0f - sd * 0.5f - 3.0f, sw, 0.5f, 6.0f, rr, gg, 0.2f, e->mat_wood, 0, 0.0f);
        box(e, cx - sw * 0.25f, base + 2.0f, lot.z0 + 3.0f, 6.0f, 4.0f, 3.0f, 0.55f, 0.40f, 0.26f, e->mat_wood, 0, 0.0f);
        box(e, cx + sw * 0.25f, base + 2.0f, lot.z0 + 3.0f, 6.0f, 4.0f, 3.0f, 0.55f, 0.40f, 0.26f, e->mat_wood, 0, 0.0f);
        break;
    }
    case BIGO_DISTRICT_CIVIC: {
        stand(e, cx, cz + 6.0f, lw - 12.0f, h, ld - 24.0f, base, 0.82f, 0.78f, 0.68f, e->mat_plaster);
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
        stand(e, cx, cz + 7.0f, ww, h, wd, base, 0.45f, 0.48f, 0.52f, e->mat_metal);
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
    return h;
}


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

/* the lots of block (bx, bz): x0, z0, x1, z1 and the height each is levelled to (half way between its highest and its lowest side) */
int bigo_block_lots(const BigoCity *c, int bx, int bz, float out[4][5]) {
    float in[4]; bigo_block_rect(c, bx, bz, 1, in);
    Rect blk = { in[0], in[1], in[2], in[3] }, lots[4];
    unsigned hb = hash4(c->seed, bx, bz, 0xB10Cu);
    int n = split_lots(blk, bigo_city_lots(bigo_city_district_of(c, bx, bz), (int)(hb % 100u)), (float)bigo_city_alley(), hb >> 7, lots);
    for (int k = 0; k < n; k++) {
        const Rect *r = &lots[k]; float cx = (r->x0 + r->x1) * 0.5f, cz = (r->z0 + r->z1) * 0.5f, lo = 1e9f, hi = -1e9f;
        const float at[4][2] = { { r->x0, cz }, { r->x1, cz }, { cx, r->z0 }, { cx, r->z1 } };
        for (int e = 0; e < 4; e++) { float y = bigo_ground_shape(c, at[e][0], at[e][1]); if (y < lo) lo = y; if (y > hi) hi = y; }
        out[k][0] = r->x0; out[k][1] = r->z0; out[k][2] = r->x1; out[k][3] = r->z1; out[k][4] = (lo + hi) * 0.5f;
    }
    return n;
}

static void emit_block_buildings(Emit *e, int bx, int bz) {
    BigoCity *c = e->c;
    int d = bigo_city_district_of(c, bx, bz);
    c->district_count[d]++;
    if (bigo_sea_block(c, bx)) { bigo_emit_shore(e, bx, bz); return; }
    if (d == BIGO_DISTRICT_CAMPUS) { bigo_emit_campus(e, bx, bz); return; }
    float at[4]; bigo_block_rect(c, bx, bz, 0, at); Rect blk = { at[0], at[1], at[2], at[3] };
    if (bigo_block_plan_of(c, bx, bz) != BIGO_PLAN_LOTS) { bigo_emit_lots(e, bx, bz); c->shell_buildings++; return; }
    Rect lots[4]; float lot[4][5];
    int n = bigo_block_lots(c, bx, bz, lot);
    for (int k = 0; k < n; k++) { Rect r = { lot[k][0], lot[k][1], lot[k][2], lot[k][3] }; lots[k] = r; }
    float scale = (float)bigo_city_prefab_scale_permille() / 1000.0f;
    int landmark_lot = -1;
    if (bigo_city_landmark(d, roll100(c->seed, bx, bz, 0x1A4Du))) {
        for (int k = 0; k < n; k++)   /* the first lot big enough to hold a tower and its stairs */
            if (lots[k].x1 - lots[k].x0 >= 2.0f * STAIR_STRIP + 30.0f && lots[k].z1 - lots[k].z0 >= 2.0f * STAIR_LANDING + STAIR_RUN + 4.0f) { landmark_lot = k; break; }
    }
    for (int k = 0; k < n; k++) {
        unsigned hl = hash4(c->seed, bx * 4 + k, bz, 0x107u);
        float base = lot[k][4];
        if (k == landmark_lot) {
            int lv = (int)ceilf((float)bigo_city_height(d == BIGO_DISTRICT_PARK ? 0 : d, (int)(hl % 100u)) / (float)c->terrace);
            if (lv < 3) lv = 3;
            emit_landmark(e, bx, bz, lots[k], base, lv, d);
            continue;
        }
        if (d == BIGO_DISTRICT_LOFTS || d == BIGO_DISTRICT_CIVIC) {
            Rect room = lots[k];
            if (c->kind) {       /* a wide pavement has room for the founder's: they may stand a little way out on it */
                if (bigo_street_tier(c, 1, bx) >= 3 && lot[k][0] == lot[0][0]) room.x0 -= 4.0f;
                if (bigo_street_tier(c, 0, bz) >= 3 && lot[k][1] == lot[0][1]) room.z0 -= 4.0f;
                if (bigo_street_tier(c, 1, bx + 1) >= 3 && lot[k][2] == lot[n - 1][2]) room.x1 += 4.0f;
                if (bigo_street_tier(c, 0, bz + 1) >= 3 && lot[k][3] == lot[n - 1][3]) room.z1 += 4.0f;
            }
            int q = 0, p = pick_prefab(c, d, room, scale, hl, &q);
            if (p >= 0) {
                float cx = (room.x0 + room.x1) * 0.5f, cz = (room.z0 + room.z1) * 0.5f;
                if (e->founder_count < FOUNDERS_MAX) {
                    Founder *f = &e->founders[e->founder_count++];
                    f->id = hl; f->p = p; f->q = q; f->district = d; f->open = 0;
                    f->cx = cx; f->cz = cz; f->base = base;
                }
                continue;
            }
        }
        float h = (float)bigo_city_height(d, (int)(hl % 100u));
        float top = emit_generic(e, d, lots[k], base, h, hl);
        if (d != BIGO_DISTRICT_PARK) {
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
        float t = (float)(hc % 1000u) / 1000.0f, sw = 4.0f, bw = blk.x1 - blk.x0, bd = blk.z1 - blk.z0;
        float px, pz;
        switch ((hc >> 10) & 3u) {
        case 0: px = blk.x0 + sw; pz = blk.z0 + t * bd; break;
        case 1: px = blk.x1 - sw; pz = blk.z0 + t * bd; break;
        case 2: px = blk.x0 + t * bw; pz = blk.z0 + sw; break;
        default: px = blk.x0 + t * bw; pz = blk.z1 - sw; break;
        }
        add_pickup(c, bx, bz, k, px, bigo_city_ground_y(c, px, pz) + 1.0f, pz, BIGO_PICKUP_CRATE);
    }
}

/* ---- on the pavement and in the alleys: a bus shelter, a dumpster ------------------------------------------------------------------------ */
static void emit_street_things(Emit *e, int bx, int bz) {
    if (bigo_sea_block(e->c, bx)) return;
    const BigoCity *c = e->c; int d = bigo_city_district_of(c, bx, bz), plan = bigo_block_plan_of(c, bx, bz);
    float K[4]; bigo_block_rect(c, bx, bz, 0, K); float x0 = K[0], z0 = K[1];
    if ((plan == BIGO_PLAN_LOTS || plan == BIGO_PLAN_ROWS) && roll100(c->seed, bx, bz, 0xB05u) < bigo_shelter_pct(d)) {      /* half way between two lamps, its back to the buildings */
        int east = (int)(hash4(c->seed, bx, bz, 0xB06u) & 1u); float gap = (float)bigo_prop_lamp_gap(), at = gap * (east ? 1.25f : 1.0f), x = east ? K[2] - 5.2f : x0 + at, z = east ? z0 + at : K[3] - 5.2f;
        if (!(east && bigo_highway(c, bx + 1)) && bigo_street_tier(c, east ? 1 : 0, east ? bx + 1 : bz + 1) >= 2) {
            float y = bigo_city_ground_y(c, x, z), lo = y;        /* its feet go down to the lower end of the pavement */
            for (int k = -1; k <= 1; k += 2) { float q = bigo_city_ground_y(c, east ? x : x + (float)k * 7.0f, east ? z + (float)k * 7.0f : z); if (q > y) y = q; if (q < lo) lo = q; }
            #define PART(A, IN, UP, W, H, D, R, G, BL, M) city_detail(e, 230.0f, east ? x - (IN) : x + (A), y + (UP), east ? z + (A) : z - (IN), east ? (D) : (W), H, east ? (W) : (D), R, G, BL, M, 0, 0.0f)
            PART(0, 0.4f, 8.8f, 15.0f, 0.5f, 5.6f, 0.20f, 0.23f, 0.26f, e->mat_pump);                                     /* the roof */
            PART(0, 2.6f, 4.8f, 13.6f, 6.4f, 0.25f, 0.30f, 0.42f, 0.46f, e->mat_glass);                                    /* the back */
            PART(-6.9f, 0.6f, 4.8f, 0.25f, 6.4f, 3.8f, 0.30f, 0.42f, 0.46f, e->mat_glass);
            PART(6.9f, 0.6f, 4.3f, 0.5f, 8.5f, 3.8f, 0.86f, 0.32f, 0.20f, e->mat_pump);                                   /* a poster on the far end */
            PART(0, 1.7f, 1.8f, 11.0f, 0.35f, 1.4f, 0.55f, 0.40f, 0.26f, e->mat_wood);                                     /* a bench */
            for (int k = -1; k <= 1; k += 2) PART((float)k * 6.9f, 2.6f, (8.6f - (y - lo + 0.5f)) * 0.5f, 0.5f, 8.6f + y - lo + 0.5f, 0.5f, 0.20f, 0.23f, 0.26f, e->mat_pump);
            #undef PART
        }
    }
    float lot[4][5]; int n = plan == BIGO_PLAN_LOTS && d != BIGO_DISTRICT_PARK ? bigo_block_lots(c, bx, bz, lot) : 0;
    if (n >= 2 && roll100(c->seed, bx, bz, 0xD0Bu) < bigo_dumpster_pct(d)) {       /* in the mouth of the alley, or further in */
        int across = lot[0][2] < lot[1][0]; unsigned r = hash4(c->seed, bx, bz, 0xD0Cu); float in = 16.0f + (float)(r % 26u), x = across ? (lot[0][2] + lot[1][0]) * 0.5f : lot[0][0] + in, z = across ? lot[0][1] + in : (lot[0][3] + lot[1][1]) * 0.5f, y = bigo_city_ground_y(c, x, z);
        static const float paint[3][3] = { { 0.16f, 0.36f, 0.24f }, { 0.20f, 0.30f, 0.46f }, { 0.44f, 0.22f, 0.14f } }; const float *q = paint[(r >> 9) % 3u];
        city_detail(e, 200.0f, x, y + 1.6f, z, across ? 4.2f : 7.6f, 5.6f, across ? 7.6f : 4.2f, q[0], q[1], q[2], e->mat_pump, 0, 0.0f);
        city_detail(e, 200.0f, x, y + 4.6f, z, across ? 4.6f : 8.0f, 0.4f, across ? 8.0f : 4.6f, 0.13f, 0.13f, 0.14f, e->mat_pump, 0, 0.0f);
    }
}

/* ---- along the kerb: something to get behind (cover.h) -------------------------------------------------------------------------------------
 * Barriers, planters, crates, bricks: as high as a chest, so that a street has a place to run to that is not a car. Clear of the lamps, the trees and the
 * crossings, with the pavement open behind them. How many and what: PARENA bigo-low-* */
int bigo_low_most(int); int bigo_low_kind(int, int); int bigo_low_run(int); int bigo_low_in_cu(void); int bigo_low_clear_cu(void); int bigo_low_corner_cu(void); int bigo_low_leave_cu(void);
static void emit_low(Emit *e, int bx, int bz) {
    const BigoCity *c = e->c; int d = bigo_city_district_of(c, bx, bz), plan = bigo_block_plan_of(c, bx, bz), most = bigo_low_most(d);
    if (c->no_low || most <= 0 || (plan != BIGO_PLAN_LOTS && plan != BIGO_PLAN_ROWS) || bigo_sea_block(c, bx)) return;
    BigoProp near_[BIGO_PROPS_MAX]; int n = bigo_city_props(c, bx, bz, near_, BIGO_PROPS_MAX); float K[4], corner = (float)bigo_low_corner_cu() * 0.01f, clear = (float)bigo_low_clear_cu() * 0.01f; bigo_block_rect(c, bx, bz, 0, K);
    int shelter = roll100(c->seed, bx, bz, 0xB05u) < bigo_shelter_pct(d), stop = (int)(hash4(c->seed, bx, bz, 0xB06u) & 1u) ? 1 : 2; float stop_at = (float)bigo_prop_lamp_gap() * (stop == 1 ? 1.25f : 1.0f);      /* where people wait for a bus */
    float put[8][2]; int had = 0; if (most > 8) most = 8;
    for (int g = 0; g < most; g++) {
        unsigned r = hash4(c->seed, bx, bz, 0xC0F0u + (unsigned)g); int side = (int)(r & 3u), ew = side == 1 || side == 3, line = side == 1 ? bx + 1 : side == 3 ? bx : side == 2 ? bz + 1 : bz;      /* side 0 the -z edge, 1 +x, 2 +z, 3 -x */
        if (ew && bigo_highway(c, line)) continue;
        int kind = bigo_low_kind(d, (int)((r >> 4) % 100u)), run = bigo_low_run((int)((r >> 12) % 100u)), ok = 0; float walk = bigo_street_walk(c, ew ? 1 : 0, line), len = ew ? K[3] - K[1] : K[2] - K[0], x = 0, z = 0, deep = 0, off = (float)bigo_low_in_cu() * 0.01f, leave = (float)bigo_low_leave_cu() * 0.01f;
        if (kind && walk < off + (kind == 1 ? 3.0f : 3.6f) + leave) kind = 0;                  /* a narrow pavement has room for a barrier */
        if (kind) run = 1;
        for (int t = 0; t < 8 && !ok; t++) {                                                  /* a few places along it, and a shorter row of them */
            if (t > 2 && run > 1) run--;
            float wide = kind == 0 ? 7.6f * (float)run : kind == 1 ? 8.4f : 7.4f, room = len - 2.0f * corner - wide; deep = kind == 0 ? 1.9f : kind == 1 ? 3.0f : 3.6f; if (room <= 0 || walk < off + deep + leave) continue;
            float in = off + deep * 0.5f, at = corner + wide * 0.5f + room * (float)(hash4(r, g, t, 0xC0F1u) % 1000u) * 0.001f; if (shelter && side == stop && fabsf(at - stop_at) < wide * 0.5f + 10.0f) continue;
            x = side == 1 ? K[2] - in : side == 3 ? K[0] + in : K[0] + at; z = side == 0 ? K[1] + in : side == 2 ? K[3] - in : K[1] + at; ok = 1;
            for (int i = 0; i < n && ok; i++) { float a = (ew ? near_[i].z - z : near_[i].x - x), b = (ew ? near_[i].x - x : near_[i].z - z); if (fabsf(a) < wide * 0.5f + clear * 0.5f && fabsf(b) < deep * 0.5f + clear) ok = 0; }
            for (int i = 0; i < had && ok; i++) if (fabsf(put[i][0] - x) + fabsf(put[i][1] - z) < 26.0f) ok = 0;
            if (ok) { put[had][0] = x; put[had++][1] = z; }
        }
        if (!ok) continue;
        if (kind >= 2 && fabsf(bigo_city_ground_y(c, ew ? x - 3.0f : x, ew ? z : z - 3.0f) - bigo_city_ground_y(c, ew ? x + 3.0f : x, ew ? z : z + 3.0f)) > 1.2f) { kind = 0; deep = 1.9f; }      /* nobody stacks bricks on a slope */
        #define LOW(A, IN, Y0, Y1, W, D, R, G, B_, M) city_detail(e, 215.0f, ew ? x + (IN) : x + (A), ((Y0) + (Y1)) * 0.5f, ew ? z + (A) : z + (IN), ew ? (D) : (W), (Y1) - (Y0), ew ? (W) : (D), R, G, B_, M, 0, 0.0f)
        for (int k = 0; k < run; k++) {
            float a = ((float)k - 0.5f * (float)(run - 1)) * 7.6f, y0 = bigo_city_ground_y(c, ew ? x - (deep * 0.5f + 1.2f) : x + a, ew ? z + a : z - (deep * 0.5f + 1.2f)), y1 = bigo_city_ground_y(c, ew ? x + deep * 0.5f + 1.2f : x + a, ew ? z + a : z + deep * 0.5f + 1.2f), y = fmaxf(y0, y1), lo = fminf(y0, y1) - 0.8f /* chest-high from either side, its foot in the ground */, q = 0.94f + 0.06f * (float)((r >> (8 + k)) & 1u);
            if (kind == 0) {
                LOW(a, 0, lo, y + 1.1f, 7.56f, 1.55f, 0.70f * q, 0.69f * q, 0.66f * q, e->mat_deck); LOW(a, 0, y + 1.1f, y + 3.4f, 7.5f, 1.05f, 0.76f * q, 0.75f * q, 0.72f * q, e->mat_deck);
                if (run > 1 || (r >> 9 & 1u)) LOW(a, 0, y + 2.5f, y + 3.0f, 7.55f, 1.12f, 0.80f, 0.30f, 0.16f, e->mat_pump);
            } else if (kind == 1) {
                LOW(a, 0, lo, y + 2.35f, 8.4f, 3.0f, 0.68f, 0.66f, 0.62f, e->mat_deck); LOW(-2.5f, 0, y + 2.35f, y + 3.45f, 2.7f, 2.2f, 0.22f, 0.38f, 0.17f, e->mat_pump); LOW(0.1f, 0.05f, y + 2.35f, y + 3.85f, 2.6f, 2.4f, 0.27f, 0.44f, 0.19f, e->mat_pump); LOW(2.6f, -0.05f, y + 2.35f, y + 3.6f, 2.5f, 2.2f, 0.23f, 0.40f, 0.20f, e->mat_pump);
            } else if (kind == 2) {
                LOW(-1.95f, 0, lo, y + 3.5f, 3.6f, 3.5f, 0.62f * q, 0.46f * q, 0.28f * q, e->mat_wood); LOW(1.95f, 0.1f, lo, y + 3.1f, 3.2f, 3.2f, 0.56f, 0.41f, 0.25f, e->mat_wood);
                if (r >> 11 & 1u) LOW(-1.7f, -0.1f, y + 3.5f, y + 6.3f, 2.8f, 2.8f, 0.66f, 0.50f, 0.31f, e->mat_wood);
            } else { LOW(a, 0, lo, y + 0.5f, 6.6f, 3.6f, 0.50f, 0.38f, 0.24f, e->mat_wood); LOW(a, 0, y + 0.5f, y + 3.4f, 6.0f, 3.2f, 0.60f * q, 0.30f * q, 0.22f * q, e->mat_brick); }
        }
        #undef LOW
    }
}

/* ---- the highway's bridges, and the low walls along its edge (bigo_ground.c has dug it) ------------------------------------------------ */
static void emit_highway(Emit *e, int i, int j) {
    const BigoCity *c = e->c; float P = (float)c->pitch, x = (float)i * P, z = (float)j * P, y;
    if (!bigo_highway(c, i)) return;
    if (bigo_highway_bridge(c, i, j)) {
        bigo_highway_deck(c, x, z, &y);
        float dz = bigo_deck_z(c, j);
        box(e, x, y - 1.5f, z, 2.0f * BIGO_DECK_X, 3.0f, 2.0f * dz, 0.62f, 0.61f, 0.59f, e->mat_deck, 0, 0.0f);
        for (int k = -1; k <= 1; k += 2) box(e, x, y + 0.2f, z + (float)k * (dz - 0.4f), 2.0f * BIGO_DECK_X - 1.6f, 6.0f, 1.6f, 0.70f, 0.69f, 0.66f, e->mat_deck, 0, 0.0f);
    }
    BigoSteps st; int steps = bigo_canal_steps(c, i, j, &st); if (steps) bigo_emit_canal(e, i, j);
    float from = bigo_deck_z(c, j), each = (P - from - bigo_deck_z(c, j + 1)) / 8.0f;
    for (int k = 0; k < 8; k++) {           /* in steps, as the street beside it climbs */
        float a0 = from + each * (float)k, y0 = bigo_highway_top(c, i, j, a0), y1 = bigo_highway_top(c, i, j, a0 + each), hi = (y0 > y1 ? y0 : y1) + 3.2f, lo = (y0 < y1 ? y0 : y1) - 9.0f;
        if (bigo_highway_sunk(c, i, j, a0 + each * 0.5f) < BIGO_WALLED) continue;
        for (int side = -1; side <= 1; side += 2) if (!(steps && side == st.side && z + a0 < st.z0 + 0.5f && z + a0 + each > st.z0 - 7.5f)) city_detail(e, 190.0f, x + (float)side * 14.9f, (hi + lo) * 0.5f, z + a0 + each * 0.5f, 1.6f, hi - lo, each, 0.70f, 0.69f, 0.66f, e->mat_deck, 0, 0.0f);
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
        if (f->open) {
            float under = (float)bigo_plinth();
            box(e, f->cx, f->base - 0.1f - under * 0.5f, f->cz, w, under, d, 0.50f, 0.49f, 0.48f, e->mat_concrete, 0, 0.0f);     /* what it stands on */
            c->open[c->open_count++] = f->id; c->prefab_buildings++;
        }
        else {
            if (f->district == BIGO_DISTRICT_LOFTS) stand(e, f->cx, f->cz, w, h, d, f->base, 0.55f, 0.38f, 0.22f, e->mat_brick);
            else stand(e, f->cx, f->cz, w, h, d, f->base, 0.82f, 0.78f, 0.68f, e->mat_plaster);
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
    if (!c->pinned) {   /* the window moves when the focus is well out of its centre block (the first time too: STORY begins at home, not at the middle) */
        float half = (float)c->pitch * 0.5f, reach = half + (float)bigo_city_slack_m(), s = c->kind ? 6.0f : (float)bigo_city_street() * 0.5f;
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
    c->pickup_count = 0; c->route_count = 0; c->pump_count = 0; c->roof_count = 0;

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
    e.mat_rowbrick = add_material(lvl, "rowbrick", "standard", 0.05f, 6.0f, 0.34f);   /* brick, or paint, and somebody still minds the windows */
    e.mat_rowplain = add_material(lvl, "rowplain", "standard", 0.05f, 6.0f, 0.34f);
    e.mat_tower = add_material(lvl, "tower", "standard", 0.4f, 60.0f, 0.3f);
    e.mat_deck = add_material(lvl, "deck", "standard", 0.10f, 18.0f, 0.34f);          /* concrete that holds: a bridge does not break */
    e.mat_bark = add_material(lvl, "bark", "standard", 0.05f, 6.0f, 0.4f);   /* a tree: this box is its trunk; the client draws the rest of it */
    e.mat_pane = add_material(lvl, "pane", "glass", 0.6f, 90.0f, 0.2f);      /* clear: you look in through it */
    if (c->campus) e.mat_campus = add_material(lvl, "campus", "standard", 0.1f, 18.0f, 0.3f);      /* the client draws the university itself (campus_draw.h) */
    if (c->campus) e.mat_stained = add_material(lvl, "stained", "glass", 0.6f, 90.0f, 0.2f);      /* and of its box's own colour: the university's Glass Room */
    if (c->coast) e.mat_planks = add_material(lvl, "planks", "standard", 0.05f, 6.0f, 0.4f);      /* a pier: wood that nobody shoots to pieces */

    /* 1. the ground: a heightfield, not boxes (bigo_ground.c) */
    lvl->ground = bigo_ground_field(c, cbx, cbz, &lvl->ground_w, &lvl->ground_x, &lvl->ground_z);
    lvl->ground_h = lvl->ground_w; lvl->ground_cell = (float)BIGO_GROUND_CELL;

    /* 2. buildings; the founder's last, with every box that is left */
    c->over = 0;
    if (bigo_campus(c)) for (int ring = 0; ring <= R; ring++) {      /* nearest first: with the university open there may not be room for the last of the last ring */
        for (int bx = cbx - ring; bx <= cbx + ring; bx++) for (int bz = cbz - ring; bz <= cbz + ring; bz++) if (abs(bx - cbx) == ring || abs(bz - cbz) == ring) { emit_block_buildings(&e, bx, bz); emit_street_things(&e, bx, bz); emit_low(&e, bx, bz); }
    } else for (int bx = cbx - R; bx <= cbx + R; bx++)
        for (int bz = cbz - R; bz <= cbz + R; bz++) { emit_block_buildings(&e, bx, bz); emit_street_things(&e, bx, bz); emit_low(&e, bx, bz); }
    for (int i = cbx - R; i <= cbx + R + 1; i++) for (int j = cbz - R; j <= cbz + R; j++) emit_highway(&e, i, j);
    c->bare = lvl->count; c->wanted = e.detail_count;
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
