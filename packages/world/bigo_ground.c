/* bigo_ground.c -- see bigo_ground.h. */
#include "bigo_ground.h"
#include "bigo_lots.h"
#include "bigo_city_emit.h"
#include "bigo_hoods.h"
#include "bigo_offices.h"
#include "bigo_water.h"
#include "bigo_campus.h"

#include <math.h>
#include <string.h>

int bigo_zone_period(void); int bigo_city_district_period(void);
int bigo_hill_base(int); int bigo_hill_rough(int); int bigo_hill_period(void); int bigo_hill_step(void); int bigo_hill_keep_pm(int); int bigo_hill_bulge(void); int bigo_pad_margin(void); int bigo_street_bend(int); int bigo_highway_period(void); int bigo_highway_at(int); int bigo_highway_exit(void); int bigo_highway_deep(void);
int bigo_kind_hill_pm(int); int bigo_kind_keep_pm(int, int); int bigo_kind_step(int); int bigo_kind_thick(int, int); int bigo_kind_highway_pct(int); int bigo_kind_bend_pm(int);

int water_quay_cu(void); int water_inland_climb_u(void); int water_canal_quay_cu(void); int water_canal_deep_cu(void);

#define N BIGO_GROUND_N
#define CELL ((float)BIGO_GROUND_CELL)

static int cell_of(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
/* the cells from the middle of a street that are level across it */
static int road(const BigoCity *c, int axis, int line) { return ((int)bigo_street_half(c, axis, line) + 2) / BIGO_GROUND_CELL; }

/* ---- how high every crossing is ------------------------------------------------------------------------------------------------ */
typedef struct { unsigned key; int i, j; unsigned char raw_ok, set_ok, y_ok, level, bend_ok; float raw, set, y, bend[2]; } Cross;
static Cross g_cross[64][64];
static Cross *cross(const BigoCity *c, int i, int j) {
    Cross *q = &g_cross[i & 63][j & 63];
    if (q->key != c->key || q->i != i || q->j != j) { memset(q, 0, sizeof *q); q->key = c->key; q->i = i; q->j = j; }
    return q;
}
/* the hills on their own: low and gentle where the city is thick, high and rough where it is thin */
static float raw(const BigoCity *c, int i, int j) {
    Cross *q = cross(c, i, j);
    if (!q->raw_ok) {
        float t = city_noise(c->seed ^ 0x2A0E5u, i, j, bigo_zone_period() * bigo_city_district_period(), (float)bigo_kind_thick(c->kind, 0), (float)bigo_kind_thick(c->kind, 1));
        int thick = t < 0.0f ? 0 : t > 99.0f ? 99 : (int)t;
        q->raw = (float)bigo_hill_base(thick) + (float)(bigo_hill_rough(thick) * bigo_kind_hill_pm(c->kind)) / 1000.0f * city_noise(c->seed ^ 0x4111u, i, j, bigo_hill_period(), 0.0f, 1.0f);
        if (c->coast) {      /* the city comes down to the sea */
            float most = (float)water_quay_cu() * 0.01f + (float)(water_inland_climb_u() * (i < c->coast ? c->coast - i : 0));
            if (q->raw > most) q->raw = most;
        } else if (c->canal) {      /* and to its canals: there is one to every so many streets */
            int p = bigo_highway_period(), k = 0; while (k < p && !bigo_highway(c, i - k) && !bigo_highway(c, i + k)) k++;
            float quay = (float)water_canal_quay_cu() * 0.01f, most = quay + (float)(water_inland_climb_u() * k); if (q->raw > most) q->raw = most;
            if (q->raw < quay) q->raw = quay;
        }
        q->raw_ok = 1;
    }
    return q->raw;
}
/* the lowest ground in and round a patch of blocks: where something wide and flat is put */
static float low(const BigoCity *c, int cx, int cz) {
    static struct { unsigned key; int cx, cz, ok; float y; } kept[16][16];
    int p = bigo_city_district_period(); float y = 1e9f;
    if (kept[cx & 15][cz & 15].ok && kept[cx & 15][cz & 15].key == c->key && kept[cx & 15][cz & 15].cx == cx && kept[cx & 15][cz & 15].cz == cz) return kept[cx & 15][cz & 15].y;
    for (int i = cx * p - 2; i <= cx * p + p + 2; i++) for (int j = cz * p - 2; j <= cz * p + p + 2; j++) { float r = raw(c, i, j); if (r < y) y = r; }
    kept[cx & 15][cz & 15].key = c->key; kept[cx & 15][cz & 15].cx = cx; kept[cx & 15][cz & 15].cz = cz; kept[cx & 15][cz & 15].ok = 1; kept[cx & 15][cz & 15].y = y;
    return y;
}
/* the same for a car park, and any that touches it, corner to corner: they are one level */
static float low_park(const BigoCity *c, int cx, int cz) {
    int p = bigo_city_district_period(); float y = low(c, cx, cz);
    for (int k = 0; k < 9; k++) { int x = cx - 1 + k % 3, z = cz - 1 + k / 3; if (k != 4 && bigo_kind_keep_pm(c->kind, bigo_city_district_of(c, x * p, z * p)) == 0 && low(c, x, z) < y) y = low(c, x, z); }
    return y;
}
/* what the blocks round a crossing leave of the hill it is on: a car park nothing, houses all of it */
static Cross *settled(const BigoCity *c, int i, int j) {
    Cross *q = cross(c, i, j);
    if (!q->set_ok && ((c->coast && i >= c->coast) || (c->canal && bigo_highway(c, i)))) { q->set = (float)(c->coast ? water_quay_cu() : water_canal_quay_cu()) * 0.01f; q->level = 1; q->set_ok = 1; }      /* a quay is level */
    if (!q->set_ok) for (int k = 0; k < 4; k++) if (bigo_campus_block(c, i - (k & 1), j - (k >> 1))) { const BigoCampus *u = bigo_campus(c); q->set = low(c, u->cx, u->cz); q->level = 2; q->set_ok = 1; break; }      /* the university lies as low as it can, whatever is next to it */
    if (!q->set_ok) {
        int p = bigo_city_district_period(), keep = 1001; float y = raw(c, i, j), r = y;
        for (int k = 0; k < 4; k++) {
            int bx = i - (k & 1), bz = j - (k >> 1), pm = bigo_kind_keep_pm(c->kind, bigo_city_district_of(c, bx, bz));
            float l = pm >= 1000 ? r : pm ? low(c, cell_of(bx, p), cell_of(bz, p)) : low_park(c, cell_of(bx, p), cell_of(bz, p)), at = l + (r - l) * (float)pm * 0.001f;
            if (pm < keep || (pm == keep && at < y)) { keep = pm; y = at; }
        }
        q->set = y; q->level = keep == 0; q->set_ok = 1;
    }
    return q;
}
float bigo_city_intersection_y(const BigoCity *c, int i, int j) {
    Cross *q = cross(c, i, j);
    if (!q->y_ok) {
        /* no street is steeper than the step: come down to whatever is near and low, and then up to a car park that has to be level */
        float step = (float)(c->kind ? bigo_kind_step(c->kind) : bigo_hill_step()), y = 1e9f, up = -1e9f; int reach = 4;
        for (int di = -reach; di <= reach; di++) for (int dj = -reach; dj <= reach; dj++) {
            int d = (di < 0 ? -di : di) + (dj < 0 ? -dj : dj); if (d > reach) continue;
            const Cross *k = settled(c, i + di, j + dj); float s = k->set;
            if (s + step * (float)d < y) y = s + step * (float)d;
            if (k->level && s - step * (float)d > up) up = s - step * (float)d;
        }
        q = cross(c, i, j);
        q->y = y > up ? y : up; q->y_ok = 1;
        if (settled(c, i, j)->level == 2) { float set = settled(c, i, j)->set; q = cross(c, i, j); q->y = set; }
    }
    return q->y;
}

/* ---- the streets --------------------------------------------------------------------------------------------------------------------- */
/* the middle of the street from crossing (i, j) along +x (axis 0) or +z (axis 1), a units along it */
static float along(const BigoCity *c, int i, int j, int axis, float a) {
    float ya = bigo_city_intersection_y(c, i, j), yb = axis ? bigo_city_intersection_y(c, i, j + 1) : bigo_city_intersection_y(c, i + 1, j);
    float r0 = (float)road(c, !axis, axis ? j : i) * CELL, r1 = (float)road(c, !axis, axis ? j + 1 : i + 1) * CELL, t = (a - r0) / (N * CELL - r0 - r1);
    if (t <= 0.0f) return ya;
    if (t >= 1.0f) return yb;
    float s = t * t * (3.0f - 2.0f * t), hump = 16.0f * t * t * (1.0f - t) * (1.0f - t);
    float bulge = (float)bigo_hill_bulge() * ((float)(city_hash(c->seed, i * 2 + axis, j, 0xB0136u) % 201u) * 0.01f - 1.0f);
    if (settled(c, i, j)->level && (axis ? settled(c, i, j + 1) : settled(c, i + 1, j))->level) bulge = 0.0f;
    return ya + (yb - ya) * (0.5f * t + 0.5f * s) + bulge * hump;
}

/* ---- the highway ------------------------------------------------------------------------------------------------------------------- */
int bigo_has_highway(const BigoCity *c) { return (int)(city_hash(c->seed, 5, 13, 0x41641u) % 100u) < bigo_kind_highway_pct(c->kind); }
int bigo_highway(const BigoCity *c, int i) {
    if (c->coast && i >= c->coast - 5) return 0;      /* (its cutting would be lower than the sea) */
    int p = bigo_highway_period(), at = bigo_highway_at((int)(city_hash(c->seed, 7, 11, 0x41640u) % 100u));
    return i - cell_of(i, p) * p == at && bigo_has_highway(c);
}
int bigo_highway_bridge(const BigoCity *c, int i, int j) { int e = bigo_highway_exit(); return (c->canal || j - cell_of(j, e) * e != 0) && bigo_highway(c, i); }
float bigo_highway_sunk(const BigoCity *c, int i, int j, float a) {
    if (!bigo_highway(c, i)) return 0.0f;
    if (c->canal) return (float)(water_canal_quay_cu() + water_canal_deep_cu()) * 0.01f;      /* (it does not come up anywhere) */
    int e = bigo_highway_exit(), m = j - cell_of(j, e) * e; float t = 1.0f;
    if (m == 0) { float r = (float)road(c, 0, j) * CELL; t = (a - r) / (N * CELL - r - bigo_deck_z(c, j + 1) - CELL); }
    if (m == e - 1) { float r = (float)road(c, 0, j + 1) * CELL, back = (N * CELL - r - a) / (N * CELL - r - bigo_deck_z(c, j) - CELL); if (back < t) t = back; }
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return (float)bigo_highway_deep() * t * (0.5f + 0.5f * t * (3.0f - 2.0f * t));
}
float bigo_highway_top(const BigoCity *c, int i, int j, float a) { return along(c, i, j, 1, a); }
int bigo_highway_deck(const BigoCity *c, float x, float z, float *y) {
    float P = (float)c->pitch; int i = (int)floorf(x / P + 0.5f), j = (int)floorf(z / P + 0.5f);
    if (fabsf(x - (float)i * P) > BIGO_DECK_X || fabsf(z - (float)j * P) > bigo_deck_z(c, j) || !bigo_highway_bridge(c, i, j)) return 0;
    *y = bigo_city_intersection_y(c, i, j) - 0.2f;       /* (a hair under the street, or its edge is a step where the street falls away from it) */
    return 1;
}
int bigo_highway_down(const BigoCity *c, float x, float y, float z) {
    float P = (float)c->pitch, deck; int i = (int)floorf(x / P + 0.5f), j = (int)floorf(z / P);
    if (fabsf(x - (float)i * P) >= 14.0f || bigo_highway_sunk(c, i, j, z - (float)j * P) < BIGO_WALLED) return 0;
    return !bigo_highway_deck(c, x, z, &deck) || y < deck - 0.5f * (float)bigo_highway_deep();
}

void bigo_highway_keep(const BigoCity *c, float hx, float hy, float hz, float *x, float z) {
    float P = (float)c->pitch, mid = floorf(hx / P + 0.5f) * P, deck; int i = (int)floorf(hx / P + 0.5f);
    if (!bigo_highway(c, i)) return;
    if (bigo_highway_down(c, hx, hy, hz)) { if (*x > mid + 11.0f) *x = mid + 11.0f; else if (*x < mid - 11.0f) *x = mid - 11.0f; return; }
    int j = (int)floorf(z / P);
    if (bigo_highway_sunk(c, i, j, z - (float)j * P) < BIGO_WALLED || bigo_highway_deck(c, *x, z, &deck) || fabsf(hx - mid) < 14.0f) return;
    if (hx > mid && *x < mid + 18.0f) *x = mid + 18.0f;
    else if (hx < mid && *x > mid - 18.0f) *x = mid - 18.0f;
}

static float bend(const BigoCity *c, int i, int j, int axis) {
    Cross *q = cross(c, i, j);
    if (!q->bend_ok) {
        float b[2] = { 0, 0 };
        for (int a = 0; a < 2; a++) {      /* houses looking at it from both sides, or from one with a car park across the way */
            int nx = a ? i - 1 : i, nz = a ? j : j - 1;
            int here = bigo_houses_along(c, i, j), there = bigo_houses_along(c, nx, nz);
            if ((here == a || (here < 0 && bigo_city_district_of(c, i, j) == BIGO_DISTRICT_PARK)) && (there == a || (there < 0 && bigo_city_district_of(c, nx, nz) == BIGO_DISTRICT_PARK)) && (here == a || there == a)) b[a] = (float)bigo_street_bend((int)(city_hash(c->seed, i * 2 + a, j, 0xBE4Du) % 100u));
        }
        for (int a = 0; a < 2; a++) { float most = bigo_street_half(c, a, a ? i : j) - 3.0f; b[a] = b[a] * (float)bigo_kind_bend_pm(c->kind) / 1000.0f; b[a] = b[a] > most ? most : b[a] < -most ? -most : b[a]; }      /* whoever goes straight is still on the road */
        q = cross(c, i, j); q->bend[0] = b[0]; q->bend[1] = b[1]; q->bend_ok = 1;
    }
    return q->bend[axis];
}
float bigo_street_off(const BigoCity *c, int i, int j, int axis, float a) {
    float b = bend(c, i, j, axis); if (b == 0.0f) return 0.0f;
    float r0 = (float)road(c, !axis, axis ? j : i) * CELL, r1 = (float)road(c, !axis, axis ? j + 1 : i + 1) * CELL, t = (a - r0) / (N * CELL - r0 - r1);
    if (t <= 0.0f || t >= 1.0f) return 0.0f;
    return b * 16.0f * t * t * (1.0f - t) * (1.0f - t);
}
void bigo_street_bend_to(const BigoCity *c, float *x, float *z) {
    float P = (float)c->pitch, ox = *x, oz = *z; int i = (int)floorf(ox / P + 0.5f), j = (int)floorf(oz / P + 0.5f), bx = (int)floorf(ox / P), bz = (int)floorf(oz / P);
    float dx = fabsf(ox - (float)i * P), dz = fabsf(oz - (float)j * P), hx = bigo_street_half(c, 1, i) + 10.0f, hz = bigo_street_half(c, 0, j) + 10.0f, fx = dx < hx ? 1.0f : dx < hx + 40.0f ? (hx + 40.0f - dx) / 40.0f : 0.0f, fz = dz < hz ? 1.0f : dz < hz + 40.0f ? (hz + 40.0f - dz) / 40.0f : 0.0f;
    if (fx > 0.0f) *x += fx * bigo_street_off(c, i, bz, 1, oz - (float)bz * P);
    if (fz > 0.0f) *z += fz * bigo_street_off(c, bx, j, 0, ox - (float)bx * P);
}
float bigo_block_push(const BigoCity *c, int bx, int bz, int side, float x, float z) {
    float P = (float)c->pitch;
    switch (side) {
    case 0: return bigo_street_off(c, bx, bz, 0, x - (float)bx * P);
    case 2: return -bigo_street_off(c, bx, bz + 1, 0, x - (float)bx * P);
    case 3: return bigo_street_off(c, bx, bz, 1, z - (float)bz * P);
    default: return -bigo_street_off(c, bx + 1, bz, 1, z - (float)bz * P);
    }
}

/* the land inside a block hangs between its four streets (a Coons patch). u, v: 0..1 from street to street */
static float between(float s0, float s1, float w0, float w1, float c00, float c10, float c01, float c11, float u, float v) {
    return (1 - v) * s0 + v * s1 + (1 - u) * w0 + u * w1 - ((1 - u) * (1 - v) * c00 + u * (1 - v) * c10 + (1 - u) * v * c01 + u * v * c11);
}
float bigo_ground_shape(const BigoCity *c, float x, float z) {
    float P = (float)c->pitch; int i = (int)floorf(x / P), j = (int)floorf(z / P);
    if (bigo_sea_block(c, i)) return bigo_shore_y(c, x, z);
    float a = x - (float)i * P, b = z - (float)j * P;
    float x0 = (float)road(c, 1, i) * CELL + bigo_street_off(c, i, j, 1, b), x1 = P - (float)road(c, 1, i + 1) * CELL + bigo_street_off(c, i + 1, j, 1, b), z0 = (float)road(c, 0, j) * CELL + bigo_street_off(c, i, j, 0, a), z1 = P - (float)road(c, 0, j + 1) * CELL + bigo_street_off(c, i, j + 1, 0, a);
    int xl = a <= x0, xh = a >= x1, zl = b <= z0, zh = b >= z1;
    if ((xl || xh) && bigo_highway(c, i + xh)) {
        float d = xh ? P - a : a, side = (float)road(c, 1, i + xh) * CELL, in = d <= BIGO_TRENCH ? 1.0f : (side - d) / (side - BIGO_TRENCH);
        return along(c, i + xh, j, 1, b) - in * bigo_highway_sunk(c, i + xh, j, b);
    }
    if ((xl || xh) && (zl || zh)) return bigo_city_intersection_y(c, i + xh, j + zh);
    if (zl || zh) return along(c, i, j + zh, 0, a);
    if (xl || xh) return along(c, i + xh, j, 1, b);
    return between(along(c, i, j, 0, a), along(c, i, j + 1, 0, a), along(c, i, j, 1, b), along(c, i + 1, j, 1, b), bigo_city_intersection_y(c, i, j), bigo_city_intersection_y(c, i + 1, j),
                   bigo_city_intersection_y(c, i, j + 1), bigo_city_intersection_y(c, i + 1, j + 1), (a - x0) / (x1 - x0), (b - z0) / (z1 - z0));
}

/* ---- what is levelled ------------------------------------------------------------------------------------------------------------------- */
static void frame_pad(BigoPad *p, const BigoFrame *f, float u0, float u1, float v0, float v1, float y) {
    float ax, az, bx, bz; bigo_frame_at(f, u0, v0, &ax, &az); bigo_frame_at(f, u1, v1, &bx, &bz);
    p->x0 = ax < bx ? ax : bx; p->x1 = ax < bx ? bx : ax; p->z0 = az < bz ? az : bz; p->z1 = az < bz ? bz : az; p->y = y;
}
int bigo_block_pads(const BigoCity *c, int bx, int bz, BigoPad *out) {
    int plan = bigo_block_plan_of(c, bx, bz), n = 0;
    if (plan == BIGO_PLAN_SEA || plan == BIGO_PLAN_CAMPUS) return 0;
    if (plan == BIGO_PLAN_HOUSES) {
        BigoHouse q[BIGO_HOUSES_MAX]; int k = bigo_block_houses(c, bx, bz, q);
        for (int i = 0; i < k; i++) {
            float u0 = q[i].u - q[i].w * 0.5f, u1 = q[i].u + q[i].w * 0.5f, v0 = q[i].v - (q[i].porch ? 7.0f : 1.0f);
            if (q[i].garage) { if (q[i].gu - q[i].gw * 0.5f < u0) u0 = q[i].gu - q[i].gw * 0.5f; if (q[i].gu + q[i].gw * 0.5f > u1) u1 = q[i].gu + q[i].gw * 0.5f; }
            frame_pad(&out[n++], &q[i].at, u0, u1, v0, q[i].v + q[i].d, q[i].at.oy);
        }
    } else if (plan == BIGO_PLAN_ROWS) {      /* the open ones to their walls; the rest are solid, and only as much of them as leaves room for the ground to step */
        BigoRowUnit q[BIGO_ROWS_MAX]; int k = bigo_block_rows(c, bx, bz, q);
        for (int i = 0; i < k; i++) { const BigoShop *s = &q[i].s; float in = q[i].open ? 0.5f : 9.0f; frame_pad(&out[n++], &s->at, s->u - s->w * 0.5f + in, s->u + s->w * 0.5f - in, s->v - 1.0f, s->v + s->d, s->at.oy); }
    } else if (plan == BIGO_PLAN_OFFICE) {    /* it, the forecourt before it and the car park beside it, on one level; what is behind it by itself */
        BigoOffice o; if (!bigo_block_office(c, bx, bz, &o)) return 0;
        frame_pad(&out[n++], &o.at, o.cu - OFFICE_W * 0.5f - 0.5f, o.cu + OFFICE_W * 0.5f + 9.0f, o.v0 - 12.0f, o.v0 + OFFICE_D + 0.5f, o.at.oy);
        frame_pad(&out[n++], &o.at, -o.su * 0.42f, o.su * 0.22f, o.v0 + OFFICE_D + 23.0f, o.sv - 3.0f, lots_lie(c, &o.at, 0, o.v0 + OFFICE_D + 42.0f));
    } else if (plan == BIGO_PLAN_TRAILERS || plan == BIGO_PLAN_FLATS || plan == BIGO_PLAN_GREEN || plan >= BIGO_PLAN_STORAGE) {
        if (plan == BIGO_PLAN_ICON) { float x, y, z; if (bigo_icon_at(c, &x, &y, &z)) { BigoPad *p = &out[n++]; p->x0 = x - 64.0f; p->x1 = x + 64.0f; p->z0 = z - 56.0f; p->z1 = z + 56.0f; p->y = y; } }
        BigoMass q[BIGO_MASSES_MAX]; int k = bigo_block_masses(c, bx, bz, q);
        for (int i = 0; i < k; i++) { float in = q[i].what == BIGO_MASS_ROWHOUSE ? 8.0f : 0.0f; frame_pad(&out[n++], &q[i].at, q[i].u - q[i].w * 0.5f + in, q[i].u + q[i].w * 0.5f - in, q[i].v - (q[i].what == BIGO_MASS_MOTEL ? 11.0f : 1.0f), q[i].v + q[i].d, q[i].at.oy); }
    } else if (plan != BIGO_PLAN_LOTS) {
        BigoStrip s; if (!bigo_block_strip(c, bx, bz, &s)) return 0;
        for (int i = 0; i < s.shops; i++) frame_pad(&out[n++], &s.shop[i].at, s.shop[i].u - s.shop[i].w * 0.5f, s.shop[i].u + s.shop[i].w * 0.5f, s.shop[i].v - 5.0f, s.shop[i].v + s.shop[i].d, s.shop[i].at.oy);
        if (s.pumps) frame_pad(&out[n++], &s.at, s.cu - s.cw * 0.5f, s.cu + s.cw * 0.5f, s.cv - s.cd * 0.5f, s.cv + s.cd * 0.5f, s.canopy_y);
        if (s.row_n) frame_pad(&out[n++], &s.at, s.row_u - s.row_w * 0.5f, s.row_u + s.row_w * 0.5f, s.row_v - 5.0f, s.row_v + s.row_d, s.row_y);
    } else if (bigo_city_district_of(c, bx, bz) != BIGO_DISTRICT_PARK) {
        float r[4][5]; int k = bigo_block_lots(c, bx, bz, r);
        for (int i = 0; i < k; i++) { BigoPad *p = &out[n++]; p->x0 = r[i][0] + 1.0f; p->z0 = r[i][1] + 1.0f; p->x1 = r[i][2] - 1.0f; p->z1 = r[i][3] - 1.0f; p->y = r[i][4]; }
    }
    if (c->kind) {      /* none of it is the pavement's */
        float r[4]; bigo_block_rect(c, bx, bz, 1, r);
        for (int i = 0; i < n; i++) { BigoPad *p = &out[i]; p->x0 = fmaxf(p->x0, r[0] + 1.0f); p->z0 = fmaxf(p->z0, r[1] + 1.0f); p->x1 = fminf(p->x1, r[2] - 1.0f); p->z1 = fminf(p->z1, r[3] - 1.0f); }
    }
    return n;
}

/* ---- the field ----------------------------------------------------------------------------------------------------------------------------- */
typedef struct { unsigned key; int bx, bz, ok; float h[(N + 1) * (N + 1)]; } Tile;
static Tile g_tile[16][16];

const float *bigo_ground_tile(const BigoCity *c, int bx, int bz) {
    Tile *t = &g_tile[bx & 15][bz & 15];
    if (t->ok && t->key == c->key && t->bx == bx && t->bz == bz) return t->h;
    if (bigo_sea_block(c, bx)) {
        for (int gz = 0; gz <= N; gz++) for (int gx = 0; gx <= N; gx++) t->h[gz * (N + 1) + gx] = bigo_shore_y(c, (float)(bx * c->pitch) + (float)gx * CELL, (float)(bz * c->pitch) + (float)gz * CELL);
        t->key = c->key; t->bx = bx; t->bz = bz; t->ok = 1;
        return t->h;
    }
    const int rx0 = road(c, 1, bx), rx1 = road(c, 1, bx + 1), rz0 = road(c, 0, bz), rz1 = road(c, 0, bz + 1);
    BigoPad pad[BIGO_PADS_MAX]; int at[BIGO_PADS_MAX][4], n = bigo_block_pads(c, bx, bz, pad);
    float X = (float)(bx * c->pitch), Z = (float)(bz * c->pitch), s0[N + 1], s1[N + 1], w0[N + 1], w1[N + 1], es0[N + 1], es1[N + 1], ew0[N + 1], ew1[N + 1], margin = (float)bigo_pad_margin();
    float c00 = bigo_city_intersection_y(c, bx, bz), c10 = bigo_city_intersection_y(c, bx + 1, bz), c01 = bigo_city_intersection_y(c, bx, bz + 1), c11 = bigo_city_intersection_y(c, bx + 1, bz + 1);
    for (int k = 0; k <= N; k++) {
        float a = (float)k * CELL;
        s0[k] = along(c, bx, bz, 0, a); s1[k] = along(c, bx, bz + 1, 0, a); w0[k] = along(c, bx, bz, 1, a); w1[k] = along(c, bx + 1, bz, 1, a);
        es0[k] = (float)rz0 + bigo_street_off(c, bx, bz, 0, a) / CELL; es1[k] = (float)(N - rz1) + bigo_street_off(c, bx, bz + 1, 0, a) / CELL; ew0[k] = (float)rx0 + bigo_street_off(c, bx, bz, 1, a) / CELL; ew1[k] = (float)(N - rx1) + bigo_street_off(c, bx + 1, bz, 1, a) / CELL;     /* where the streets stop, in cells */
    }
    for (int k = 0; k < n; k++) {       /* the posts under it: every one of them level, none of them in the street */
        at[k][0] = (int)floorf((pad[k].x0 - X) / CELL); at[k][1] = (int)floorf((pad[k].z0 - Z) / CELL); at[k][2] = (int)ceilf((pad[k].x1 - X) / CELL); at[k][3] = (int)ceilf((pad[k].z1 - Z) / CELL);
        for (int e = 0; e < 4; e++) { int lo = (e & 1 ? rz0 : rx0) + 1, hi = N - (e & 1 ? rz1 : rx1) - 1; if (at[k][e] < lo) at[k][e] = lo; if (at[k][e] > hi) at[k][e] = hi; }
    }
    for (int gz = 0; gz <= N; gz++) for (int gx = 0; gx <= N; gx++) {
        int xl = (float)gx <= ew0[gz] + 0.01f, xh = (float)gx >= ew1[gz] - 0.01f, zl = (float)gz <= es0[gx] + 0.01f, zh = (float)gz >= es1[gx] - 0.01f; float y;
        if ((xl || xh) && (zl || zh)) y = xh ? (zh ? c11 : c10) : zh ? c01 : c00;
        else if (zl || zh) y = zh ? s1[gx] : s0[gx];
        else if (xl || xh) y = xh ? w1[gz] : w0[gz];
        else {
            float land = between(s0[gx], s1[gx], w0[gz], w1[gz], c00, c10, c01, c11, ((float)gx - ew0[gz]) / (ew1[gz] - ew0[gz]), ((float)gz - es0[gx]) / (es1[gx] - es0[gx])), sum = land, all = 1.0f; int on = -1;
            for (int k = 0; k < n; k++) {
                int dx = gx < at[k][0] ? at[k][0] - gx : gx > at[k][2] ? gx - at[k][2] : 0, dz = gz < at[k][1] ? at[k][1] - gz : gz > at[k][3] ? gz - at[k][3] : 0;
                if (!dx && !dz) { if (on < 0 || pad[k].y < pad[on].y) on = k; continue; }
                float w = 1.0f - sqrtf((float)(dx * dx + dz * dz)) * CELL / margin;
                if (w > 0.0f) { w = w / (1.001f - w); sum += w * pad[k].y; all += w; }
            }
            y = on >= 0 ? pad[on].y : sum / all;
        }
        t->h[gz * (N + 1) + gx] = y;
    }
    for (int side = 0; side < 2; side++) if (bigo_highway(c, bx + side)) for (int gz = 0; gz <= N; gz++) {      /* dig the highway: straight down, a cell wide */
        float down = bigo_highway_sunk(c, bx + side, bz, (float)gz * CELL);
        for (int k = 0; k * CELL <= BIGO_TRENCH; k++) t->h[gz * (N + 1) + (side ? N - k : k)] = (side ? w1[gz] : w0[gz]) - down;
    }
    if (bigo_campus_block(c, bx, bz)) {      /* the vault under the university, and its lake: straight down, a cell wide */
        const BigoCampus *q = bigo_campus(c); for (int gz = 0; gz <= N; gz++) for (int gx = 0; gx <= N; gx++) t->h[gz * (N + 1) + gx] -= bigo_campus_dug(q, X + (float)gx * CELL, Z + (float)gz * CELL);
    }
    t->key = c->key; t->bx = bx; t->bz = bz; t->ok = 1;
    return t->h;
}

float bigo_city_ground_y(const BigoCity *c, float x, float z) {
    float P = (float)c->pitch; int bx = (int)floorf(x / P), bz = (int)floorf(z / P);
    const float *h = bigo_ground_tile(c, bx, bz);
    float a = (x - (float)bx * P) / CELL, b = (z - (float)bz * P) / CELL; int gx = (int)a, gz = (int)b;
    if (gx < 0) gx = 0;
    if (gx > N - 1) gx = N - 1;
    if (gz < 0) gz = 0;
    if (gz > N - 1) gz = N - 1;
    a -= (float)gx; b -= (float)gz; h += gz * (N + 1) + gx;
    float y0 = h[0] + (h[1] - h[0]) * a, y1 = h[N + 1] + (h[N + 2] - h[N + 1]) * a;
    return y0 + (y1 - y0) * b;
}

const float *bigo_ground_field(const BigoCity *c, int cbx, int cbz, int *w, float *x0, float *z0) {
    static float field[(9 * N + 1) * (9 * N + 1)]; static unsigned key; static int at_x = 1 << 30, at_z, had;
    int R = bigo_city_radius(), side = 2 * R + 1, W;
    if (side > 9) side = 9;
    W = side * N + 1;
    *w = W; *x0 = (float)((cbx - R) * c->pitch); *z0 = (float)((cbz - R) * c->pitch);
    if (key == c->key && at_x == cbx && at_z == cbz && had == W) return field;
    for (int j = 0; j < side; j++) for (int i = 0; i < side; i++) {
        const float *h = bigo_ground_tile(c, cbx - R + i, cbz - R + j);
        for (int g = 0; g <= N; g++) memcpy(&field[(j * N + g) * W + i * N], &h[g * (N + 1)], (N + 1) * sizeof(float));
    }
    key = c->key; at_x = cbx; at_z = cbz; had = W;
    return field;
}
