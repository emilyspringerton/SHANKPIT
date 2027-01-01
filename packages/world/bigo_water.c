/* bigo_water.c -- see bigo_water.h. */
#include "bigo_water.h"
#include "bigo_ground.h"
#include "bigo_isles.h"
#include "bigo_city_emit.h"
#include "../simulation/ocean.h"

#include <math.h>
#include <string.h>

int water_unit_mm(void); int water_sea_state(int); int water_shore_cu(int); int water_shore_len_u(void); int water_bed_cu(void); int water_shore_wander_cu(void); int water_steps_pct(void);
int water_pier_len_u(void); int water_pier_wide_u(void); int water_pier_deck_cu(void); int water_pier_every(void); int water_lighthouse_every(void); int water_hut_pct(void); int water_boats(int);
int water_canal_quay_cu(void); int water_canal_deep_cu(void); int water_sunk_crates(int); int water_sunk_shrine_pct(void);
int bigo_plinth(void); int fleet_berth(int, int, int, int); int fleet_isle_berth(int, int, int); int fleet_far_berth(int, int); int fleet_size(int, int);

static int mod(int a, int b) { int m = a % b; return m < 0 ? m + b : m; }
static int div_(int a, int b) { return (a - mod(a, b)) / b; }

int bigo_coast(const BigoCity *c) { return c->coast > 0 ? c->coast : BIGO_NO_COAST; }
int bigo_sea_block(const BigoCity *c, int bx) { return c->coast > 0 && bx >= c->coast; }
int bigo_canal(const BigoCity *c) { return c->canal; }

/* ---- the surface ------------------------------------------------------------------------------------------------------------------------ */
float bigo_wave_y(int where, float x, float z, double sec) {
    float U = 1000.0f / (float)water_unit_mm();
    return ocean_height_m(x / U, z / U, (float)sec, water_sea_state(where)) * U;
}
float bigo_wave_most(int where) { return (float)(ocean_amplitude_mm(water_sea_state(where)) / (double)water_unit_mm()); }
static float shore_from(const BigoCity *c) { return (float)c->coast * (float)c->pitch + bigo_street_half(c, 1, c->coast) + bigo_street_walk(c, 1, c->coast); }
int bigo_water_at(const BigoCity *c, float x, float z, int *where) {
    float P = (float)c->pitch;
    if (c->coast > 0 && x > shore_from(c)) {
        if (where) *where = BIGO_WATER_SEA;
        return bigo_shore_y(c, x, z) < bigo_wave_most(BIGO_WATER_SEA);
    }
    if (c->canal) {
        int i = (int)floorf(x / P + 0.5f);
        if (where) *where = BIGO_WATER_CANAL;
        return bigo_highway(c, i) && fabsf(x - (float)i * P) < BIGO_TRENCH + 2.0f;
    }
    return 0;
}
float bigo_water_y(const BigoCity *c, float x, float z, double sec) { int w; return bigo_water_at(c, x, z, &w) ? bigo_wave_y(w, x, z, sec) : -1e9f; }

/* ---- the shore ---------------------------------------------------------------------------------------------------------------------------- */
float bigo_shore_y(const BigoCity *c, float x, float z) {
    float d = x - shore_from(c), len = (float)water_shore_len_u();
    if (d <= 0.0f) return (float)water_shore_cu(0) * 0.01f;
    /* the waterline wanders: most of it over the beach, none at either end */
    float w = d < 30.0f ? d / 30.0f : d > len - 30.0f ? (len - d) / 30.0f : 1.0f;
    if (w > 0.0f) {
        float P = 74.0f; int k = (int)floorf(z / P); float t = z / P - (float)k; t = t * t * (3.0f - 2.0f * t);
        float a = (float)(city_hash(c->seed, 31, k, 0x5EA1u) % 201u) * 0.01f - 1.0f, b = (float)(city_hash(c->seed, 31, k + 1, 0x5EA1u) % 201u) * 0.01f - 1.0f;
        d += w * (float)water_shore_wander_cu() * 0.01f * (a + (b - a) * t);
    }
    if (d >= len) return c->isles ? bigo_isle_land(c, x, z) : (float)water_bed_cu() * 0.01f;
    int k = (int)floorf(d); float y0 = (float)water_shore_cu(k) * 0.01f, y1 = (float)water_shore_cu(k + 1) * 0.01f;
    return y0 + (y1 - y0) * (d - (float)k);
}

/* ---- piers and steps --------------------------------------------------------------------------------------------------------------------------- */
int bigo_pier(const BigoCity *c, int bz, BigoPier *p) {
    int every = water_pier_every(), at = mod((int)(city_hash(c->seed, 3, 7, 0x91E1u) & 1u) + (c->kind ? 0 : 1), every);
    if (c->coast <= 0 || mod(bz, every) != at) return 0;
    int n = div_(bz, every); unsigned h = city_hash(c->seed, 5, bz, 0x91E2u); float P = (float)c->pitch;
    p->h = h; p->x0 = shore_from(c) - 1.0f; p->x1 = p->x0 + (float)water_pier_len_u(); p->z = ((float)bz + 0.5f) * P + (float)((int)(h % 41u) - 20); p->wide = (float)water_pier_wide_u(); p->y = (float)water_pier_deck_cu() * 0.01f;
    p->way = h & 0x100u ? 1 : -1; p->sx0 = p->x0 + 84.0f; p->sx1 = p->sx0 + 16.0f;
    p->light = mod(n, water_lighthouse_every()) == 0; p->hut = !p->light && (int)((h >> 12) % 100u) < water_hut_pct();
    return 1;
}
int bigo_canal_steps(const BigoCity *c, int i, int j, BigoSteps *s) {
    if (!c->canal || !bigo_highway(c, i)) return 0;
    unsigned h = city_hash(c->seed, i, j, 0x57E9u);
    if (j != 0 && (int)(h % 100u) >= water_steps_pct()) return 0;
    float P = (float)c->pitch, x = (float)i * P;
    s->side = h & 0x200u ? 1 : -1; s->top = bigo_highway_top(c, i, j, P * 0.5f); s->bed = s->top - bigo_highway_sunk(c, i, j, P * 0.5f);
    float a = x + (float)s->side * 6.6f, b = x + (float)s->side * 11.8f; s->x0 = a < b ? a : b; s->x1 = a < b ? b : a;
    s->z0 = (float)j * P + 62.0f; s->z1 = s->z0 + (s->top - s->bed) * 1.7f;
    return 1;
}
int bigo_water_shut(const BigoCity *c, float x, float z) {
    if (bigo_city_ground_y(c, x, z) > 0.9f) return 1;
    float P = (float)c->pitch;
    if (c->canal) { BigoSteps s; int i = (int)floorf(x / P + 0.5f), j = (int)floorf(z / P); return bigo_canal_steps(c, i, j, &s) && x > s.x0 && x < s.x1 && z > s.z0 - 7.0f && z < s.z0 + (s.z1 - s.z0) * (s.top + 0.8f) / (s.top - s.bed); }
    BigoPier p; if (!bigo_pier(c, (int)floorf(z / P), &p)) return 0;
    float in = (z - p.z) * (float)p.way - p.wide * 0.5f; return x > p.sx0 && x < p.sx0 + 11.0f && in > 0.0f && in < 5.0f;
}
int isle_boats(int);
int bigo_moorings(const BigoCity *c, int bx, int bz, BigoMooring *out, int max) {
    int n = 0;
    #define KEY(K) (0xB0000000u | ((unsigned)(bx + 512) & 1023u) << 16 | ((unsigned)(bz + 512) & 1023u) << 6 | (unsigned)(K))
    if (c->coast > 0 && bx == c->coast) {
        BigoPier p; if (!bigo_pier(c, bz, &p)) return 0;
        float at = p.sx1 + 4.0f; for (int k = 0; k < water_boats(BIGO_WATER_SEA) && n < max; k++) { BigoMooring *m = &out[n]; float hl; m->key = KEY(k); m->where = BIGO_WATER_SEA; m->kind = fleet_berth(0, k, (int)((p.h >> (3 + 7 * k)) % 100u), bz == 0 || bz == 1); hl = (float)fleet_size(m->kind, 0) * 0.01f; m->x = at + hl; at += 2.0f * hl + 2.5f; m->z = p.z + (float)p.way * (p.wide * 0.5f + 4.6f); m->yaw = 270.0f; n++; }      /* noses out to sea */
        int big = fleet_far_berth((int)((p.h >> 4) % 100u), bz == 0 || bz == 1);      /* and across from them, where it is deep, one that is more than a boat */
        if (big && n < max) { BigoMooring *m = &out[n]; m->key = KEY(4); m->where = BIGO_WATER_SEA; m->kind = big; m->x = p.x1 - 22.0f; m->z = p.z - (float)p.way * (p.wide * 0.5f + (float)fleet_size(big, 1) * 0.01f + 0.7f); m->yaw = 270.0f; n++; }
    } else if (c->isles && bx > c->coast) {      /* at a jetty, noses out toward the city */
        int a, b; float P = (float)c->pitch; bigo_isle_cell(c, ((float)bx + 0.5f) * P, ((float)bz + 0.5f) * P, &a, &b); 
        for (int e = 0; e < 2; e++) {      /* (its jetty may reach into the cell before) */
        const BigoIsle *q = bigo_isle(c, a + e, a + e < 0 ? 0 : b); if (!q) continue;
        for (int k = 0; k < isle_boats(q->kind) && n < max; k++) {
            int kind = fleet_isle_berth(q->kind, k, (int)((q->h >> (2 + 5 * k)) % 100u)); float hl = (float)fleet_size(kind, 0) * 0.01f, x = q->jx0 + 3.0f + hl, z = q->jz + (float)(k & 1 ? -q->jway : q->jway) * (q->jwide * 0.5f + 4.6f), yaw = 90.0f;      /* one on either side of it, where it is deep */
            if (fleet_size(kind, 6)) { x = q->jx0 - (float)fleet_size(kind, 1) * 0.01f - 1.2f; z = q->jz; yaw = q->h & 64u ? 0.0f : 180.0f; }      /* (one that is more than a boat lies across the end of it) */
            if ((int)floorf(x / P) != bx || (int)floorf(z / P) != bz) continue;
            BigoMooring *m = &out[n]; m->key = KEY(16 + e * 8 + k); m->where = BIGO_WATER_SEA; m->x = x; m->z = z; m->yaw = yaw; m->kind = kind;
            n++;
        }
        }
    } else if (c->canal) for (int k = 0; k < 1; k++) {      /* the canal at this block's west side */
        BigoSteps s; if (!bigo_canal_steps(c, bx, bz, &s)) continue;
        for (int q = 0; q < water_boats(BIGO_WATER_CANAL) && n < max; q++) { BigoMooring *m = &out[n]; m->key = KEY(8 + q); m->where = BIGO_WATER_CANAL; m->x = (s.x0 + s.x1) * 0.5f - (float)s.side * 4.9f; m->z = s.z0 + (s.z1 - s.z0) * 0.55f + 12.0f * (float)q; m->yaw = city_hash(c->seed, bx, bz, 0xB0A7u) & 1u ? 0.0f : 180.0f; m->kind = fleet_berth(1, q, (int)((city_hash(c->seed, bx, bz, 0xB0A7u) >> 5) % 100u), 0); n++; }
    }
    #undef KEY
    return n;
}

int bigo_shore_rock(const BigoCity *c, int bz, int k, float *x, float *y, float *z, float *size, unsigned *h) {
    unsigned q = city_hash(c->seed, c->coast * 16 + k, bz, 0x60C5u); BigoPier p; if (c->coast <= 0 || (q >> 25) % 3u == 0u) return 0;
    *x = shore_from(c) + 40.0f + (float)(q % 34u); *z = (float)bz * (float)c->pitch + 6.0f + (float)((q >> 7) % 196u); *size = 1.0f + (float)((q >> 16) % 30u) * 0.06f; *h = q;
    if (bigo_pier(c, bz, &p) && fabsf(*z - p.z) < p.wide) return 0;
    *y = bigo_shore_y(c, *x, *z); return 1;
}
/* ---- written into the level --------------------------------------------------------------------------------------------------------------------- */
static void plank(Emit *e, float reach, float x, float y, float z, float w, float h, float d, float k) {
    float r = 0.50f * k, g = 0.41f * k, b = 0.31f * k;
    if (reach > 0) city_detail(e, reach, x, y, z, w, h, d, r, g, b, e->mat_planks, 0, 0.0f); else city_box(e, x, y, z, w, h, d, r, g, b, e->mat_planks, 0, 0.0f);
}
/* a slope that rises toward dir (0 +z, 1 +x, 2 -z, 3 -x), as bigo_city.c's ramp */
static void slope(Emit *e, float x0, float z0, float x1, float z1, float y0, float rise, int dir, float r, float g, float b, int mat) {
    static const float rot[4] = { 0.0f, 90.0f, 180.0f, 270.0f }; int ax = dir == 1 || dir == 3;
    city_box(e, (x0 + x1) * 0.5f, y0 + rise * 0.5f, (z0 + z1) * 0.5f, ax ? z1 - z0 : x1 - x0, rise, ax ? x1 - x0 : z1 - z0, r, g, b, mat, 1, rot[dir]);
}
void bigo_emit_shore(Emit *e, int bx, int bz) {
    BigoCity *c = e->c; if (bx != c->coast) { if (c->isles) bigo_emit_isles(e, bx, bz); return; }
    BigoPier p;
    if (bigo_pier(c, bz, &p)) {
        float L = p.x1 - p.x0, hw = p.wide * 0.5f, T = 0.9f;
        plank(e, 0, (p.x0 + p.x1) * 0.5f, p.y - T * 0.5f, p.z, L, T, p.wide, 1.0f);                                 /* the deck; it begins under the pavement's edge */
        slope(e, p.x0 - 3.0f, p.z - hw, p.x0 + 3.0f, p.z + hw, p.y - 0.4f, 1.12f, 3, 0.50f, 0.41f, 0.31f, e->mat_planks);      /* down on to it */
        for (int s = -1; s <= 1; s += 2) plank(e, 260.0f, (p.x0 + p.x1) * 0.5f + 2.0f, p.y - T - 0.5f, p.z + (float)s * (hw - 1.6f), L - 6.0f, 1.0f, 0.9f, 0.72f);
        for (float x = p.x0 + 26.0f; x < p.x1; x += 24.0f) for (int s = -1; s <= 1; s += 2) {                                                /* what it stands on */
            float foot = bigo_shore_y(c, x, p.z) - 2.0f, top = p.y + ((int)((x - p.x0) / 24.0f) & 1 ? 1.9f : -0.2f);
            plank(e, 0, x, (foot + top) * 0.5f, p.z + (float)s * (hw + 0.2f), 1.3f, top - foot, 1.3f, 0.62f);
        }
        float s0 = p.way > 0 ? p.z + hw : p.z - hw - 5.0f, bed = -4.2f;                                                                               /* down into the water */
        slope(e, p.sx0, s0, p.sx1, s0 + 5.0f, bed, p.y - bed, 3, 0.46f, 0.38f, 0.29f, e->mat_planks);
        float mx = p.x1 - 9.0f;
        if (p.light) {
            city_box(e, mx, p.y + 2.2f, p.z, 14.0f, 4.4f, 13.0f, 0.62f, 0.61f, 0.59f, e->mat_deck, 0, 0.0f);
            city_box(e, mx, p.y + 27.0f, p.z, 8.6f, 46.0f, 8.6f, 0.90f, 0.89f, 0.86f, e->mat_pump, 0, 0.0f);      /* (its stripes, its lantern and its beam are drawn: city_water.h) */
        } else if (p.hut) {
            float k = 0.8f + 0.1f * (float)((p.h >> 20) % 4u);
            city_box(e, mx, p.y + 4.5f, p.z, 11.0f, 9.0f, 9.0f, 0.36f * k, 0.50f * k, 0.54f * k, e->mat_boards, 0, 0.0f);
            city_box(e, mx, p.y + 9.4f, p.z, 12.6f, 0.8f, 10.6f, 0.30f, 0.27f, 0.25f, e->mat_shingle, 0, 0.0f);
        }
        static const float at[4][3] = { { 40, 2.6f, 2.6f }, { 47, -3.0f, 2.2f }, { 116, 2.8f, 2.8f }, { 120, 2.4f, 1.9f } };      /* crates and nets left on it */
        for (int k = 0; k < 4; k++) if ((p.h >> (22 + k)) & 1u) plank(e, 200.0f, p.x0 + at[k][0], p.y + at[k][2] * 0.5f, p.z + at[k][1] * (float)p.way * -1.0f, at[k][2], at[k][2], at[k][2], 1.15f);
        /* what has gone over the side */
        int n = water_sunk_crates((int)((p.h >> 5) % 100u));
        for (int k = 0; k < n; k++) { unsigned h = city_hash(c->seed, bx * 8 + k, bz, 0x5C4Au); float x = p.x0 + 66.0f + (float)(h % 78u), z = p.z + ((h >> 8) & 1u ? 1.0f : -1.0f) * (14.0f + (float)((h >> 9) % 30u)); city_pickup(c, bx, bz, 30 + k, x, bigo_shore_y(c, x, z) + 1.0f, z, BIGO_PICKUP_CRATE); }
        if ((int)((p.h >> 9) % 100u) < water_sunk_shrine_pct()) { float x = p.x1 + 24.0f, z = p.z + 30.0f * (float)p.way; city_pickup(c, bx, bz, 40, x, bigo_shore_y(c, x, z) + 1.0f, z, BIGO_PICKUP_SHRINE); }
    }
}
/* a canal's own: the steps down to it. The parapet has a gap where they begin (bigo_city.c, emit_highway) */
void bigo_emit_canal(Emit *e, int i, int j) {
    BigoSteps s; if (!bigo_canal_steps(e->c, i, j, &s)) return;
    float out = s.side > 0 ? 17.0f : -17.0f, x = (float)i * (float)e->c->pitch, in = s.side > 0 ? s.x0 : s.x1, a = x + out, lo = a < in ? a : in, hi = a < in ? in : a;
    city_box(e, (lo + hi) * 0.5f, (s.top + s.bed) * 0.5f - 0.02f, s.z0 - 3.5f, hi - lo, s.top - s.bed, 7.0f, 0.66f, 0.65f, 0.62f, e->mat_deck, 0, 0.0f);      /* the landing */
    slope(e, s.x0, s.z0, s.x1, s.z1, s.bed, s.top - s.bed, 2, 0.66f, 0.65f, 0.62f, e->mat_deck);
}
