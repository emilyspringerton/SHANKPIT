/* bigo_lots.c -- see bigo_lots.h. */
#include "bigo_lots.h"
#include "bigo_ground.h"
#include "bigo_city_emit.h"
#include "bigo_campus.h"
#include "bigo_hoods.h"
#include "bigo_offices.h"
#include "bigo_water.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int bigo_block_plan(int, int, int); int bigo_kind_plan(int, int, int, int); int bigo_shop_style(int); int bigo_shop_pick(int, int); int bigo_shop_loot(int, int); int bigo_plaza_open(void); int bigo_plaza_diner_pct(void); int bigo_shop_wall_pm(int, int, int); int bigo_shops(void); int bigo_kind_house(int, int); int bigo_kind_siding(int, int); int bigo_kind_roof(int, int); int bigo_city_district_period(void); int bigo_houses_row(int); int bigo_house_storeys(int); int bigo_house_open_pct(void); int bigo_house_garage_pct(void);
int bigo_house_siding_pm(int, int); int bigo_house_roof_pm(int, int); int bigo_lot_car_pct(int); int bigo_lot_car_kind(int, int); int bigo_shop_loot_pct(int); int bigo_yard_tree_pct(void); int bigo_plinth(void); int bigo_office_story(int, int, int); int bigo_office_need_u(void);
int bigo_rows_units(int); int bigo_row_storeys(int, int); int bigo_row_wall_pm(int, int); int bigo_row_brick_pct(void);

#define ALLEY 10.0f
#define WALL 1.2f
#define STOREY 11.5f                     /* a room, floor to ceiling: people were 6.5 tall when it was built, and are 2.7 now (humanoid.h) */
#define DOOR_W 6.5f
#define DOOR_H 9.2f

int bigo_block_plan_of(const BigoCity *c, int bx, int bz) {
    if (bigo_sea_block(c, bx)) return BIGO_PLAN_SEA;
    if (bigo_campus_block(c, bx, bz)) return BIGO_PLAN_CAMPUS;
    int p = bigo_city_district_period(), cx = (int)floorf((float)bx / (float)p), cz = (int)floorf((float)bz / (float)p), n = p * p, place = 0;
    unsigned mine = city_hash(c->seed, bx, bz, 0x9147u);
    for (int i = 0; i < n; i++) {        /* its place among the blocks of its patch */
        int x = cx * p + i % p, z = cz * p + i / p; unsigned h = city_hash(c->seed, x, z, 0x9147u);
        place += h < mine || (h == mine && (z < bz || (z == bz && x < bx)));
    }
    int d = bigo_city_district_of(c, bx, bz), r = (int)(city_hash(c->seed, cx, cz, 0x9148u) % 100u);
    if (c->kind == BIGO_KIND_CLASSIC) return bigo_office_story((int)(c->seed & 0x7fffffffu), bx, bz) ? BIGO_PLAN_OFFICE : bigo_block_plan(d, place, r);
    { int ix, iz; if (bigo_city_icon(c, &ix, &iz) && bx == ix && bz == iz) return BIGO_PLAN_ICON; }
    int plan = bigo_kind_plan(d, place, bigo_street_tier(c, 0, bz) >= 3 || bigo_street_tier(c, 0, bz + 1) >= 3 || bigo_street_tier(c, 1, bx) >= 3 || bigo_street_tier(c, 1, bx + 1) >= 3, r);
    if (plan == BIGO_PLAN_OFFICE) {      /* it needs room */
        float in[4]; bigo_block_rect(c, bx, bz, 1, in); float need = (float)bigo_office_need_u();
        if (in[2] - in[0] < need || in[3] - in[1] < need) plan = BIGO_PLAN_LOTS;
    }
    return plan;
}

/* ---- frames -------------------------------------------------------------------------------------------------------------- */
static const float RX[4] = { -1, 0, 1, 0 }, RZ[4] = { 0, -1, 0, 1 }, IX[4] = { 0, -1, 0, 1 }, IZ[4] = { 1, 0, -1, 0 };   /* to the right, and in */
void bigo_frame_at(const BigoFrame *f, float u, float v, float *x, float *z) { *x = f->ox + RX[f->face] * u + IX[f->face] * v; *z = f->oz + RZ[f->face] * u + IZ[f->face] * v; }
float bigo_frame_in(int face, int axis) { return 20.0f * (axis ? IZ[face & 3] : IX[face & 3]); }
float bigo_frame_out(const BigoFrame *f) { static const float a[4] = { 180.0f, 90.0f, 0.0f, 270.0f }; return a[f->face]; }

BigoFrame bigo_block_front(const BigoCity *c, int bx, int bz, int face, float *su, float *sv) {
    float r[4]; bigo_block_rect(c, bx, bz, 1, r);
    BigoFrame f = { face == 1 ? r[2] : face == 3 ? r[0] : (r[0] + r[2]) * 0.5f, 0.0f, face == 0 ? r[1] : face == 2 ? r[3] : (r[1] + r[3]) * 0.5f, face };
    if (su) *su = face & 1 ? r[3] - r[1] : r[2] - r[0];
    if (sv) *sv = face & 1 ? r[2] - r[0] : r[3] - r[1];
    return f;       /* (its oy: each thing on it is levelled for itself) */
}
int bigo_block_face(const BigoCity *c, int bx, int bz, unsigned h) {
    int face = (int)(h & 3u);
    if (c->kind == BIGO_KIND_CLASSIC) { if (bigo_highway(c, face == 1 ? bx + 1 : face == 3 ? bx : -1)) face ^= 2; return face; }       /* not onto the highway */
    int best = -1, at = face;
    for (int k = 0; k < 4; k++) {
        int f = (face + k) & 3, line = f == 0 ? bz : f == 1 ? bx + 1 : f == 2 ? bz + 1 : bx, t = (f & 1) && bigo_highway(c, line) ? -1 : bigo_street_tier(c, f & 1, line);
        if (t > best) { best = t; at = f; }
    }
    return at;
}
/* the lie of the land at (u, v), before anything was built: what a house, a shop, a canopy is levelled to */
float lots_lie(const BigoCity *c, const BigoFrame *f, float u, float v) { float x, z; bigo_frame_at(f, u, v, &x, &z); return bigo_ground_shape(c, x, z); }
/* the same frame, on the ground as it is at (u, v) */
BigoFrame lots_down(const BigoCity *c, const BigoFrame *f, float u, float v) { BigoFrame o = *f; float x, z; bigo_frame_at(f, u, v, &x, &z); o.oy = bigo_city_ground_y(c, x, z); return o; }
static BigoFrame part_of(const BigoFrame *f, float u, float v) { BigoFrame o = *f; bigo_frame_at(f, u, v, &o.ox, &o.oz); return o; }

/* ---- houses ------------------------------------------------------------------------------------------------------------------ */
int bigo_houses_along(const BigoCity *c, int bx, int bz) {
    float p = (float)bigo_city_district_period(); int cx = (int)floorf((float)bx / p) * (int)p;
    if (bigo_highway(c, cx) || bigo_highway(c, cx + (int)p)) return bigo_block_plan_of(c, bx, bz) == BIGO_PLAN_HOUSES ? 0 : -1;      /* nobody's door is on the highway */
    if (bigo_block_plan_of(c, bx, bz) != BIGO_PLAN_HOUSES) return -1;
    int along = (int)(city_hash(c->seed, (int)floorf((float)bx / p), (int)floorf((float)bz / p), 0x4005Du) & 1u);      /* one way for a whole patch: long streets of them */
    return bigo_street_first(c, bx, bz, along);
}
int bigo_street_first(const BigoCity *c, int bx, int bz, int along) {      /* unless the doors would open on an alley, and the other way they would not */
    int no = (bigo_street_tier(c, 0, bz) == 0) + (bigo_street_tier(c, 0, bz + 1) == 0), nz = (bigo_street_tier(c, 1, bx) == 0) + (bigo_street_tier(c, 1, bx + 1) == 0);
    return along ? (nz > no ? 0 : 1) : (no > nz ? 1 : 0);
}
int bigo_block_houses(const BigoCity *c, int bx, int bz, BigoHouse *out) {
    int along = bigo_houses_along(c, bx, bz);
    if (along < 0) return 0;
    unsigned hb = city_hash(c->seed, bx, bz, 0x4005Eu);
    int style = bigo_kind_house(c->kind, bigo_city_district_of(c, bx, bz)), per = style == 1 ? 2 : style == 2 ? 5 : bigo_houses_row((int)((hb >> 3) % 100u)), n = 0;
    if (per > BIGO_HOUSES_MAX / 2) per = BIGO_HOUSES_MAX / 2;
    for (int row = 0; row < 2; row++) {
        float size, deep; BigoFrame f = bigo_block_front(c, bx, bz, along + 2 * row, &size, &deep); float lw = size / (float)per;
        int walked = bigo_street_tier(c, along, along ? (row ? bx : bx + 1) : (row ? bz + 1 : bz)) == 0;      /* its street is a footpath: no driveways */
        for (int k = 0; k < per; k++) {
            BigoHouse *q = &out[n];
            unsigned h = city_hash(c->seed, bx * 8 + n, bz, 0x4005Fu);
            #define R(shift, m) (int)((h >> (shift)) % (unsigned)(m))
            memset(q, 0, sizeof *q);
            n++;
            q->h = h; q->at = part_of(&f, -size * 0.5f + lw * ((float)k + 0.5f), 0.0f); q->lot_w = lw; q->lot_d = (deep - ALLEY) * 0.5f; q->style = style;
            int side = h & 1u ? 1 : -1, big = per == 3;
            q->w = big ? 31.0f + (float)R(1, 7) : 25.0f + (float)R(1, 4); q->d = 26.0f + (float)R(4, 6);
            q->v = 14.0f + (float)R(7, 5);
            q->storeys = bigo_house_storeys(R(9, 100)); q->eaves = q->storeys == 2 ? STOREY + 10.5f : STOREY + 0.8f;
            q->open = R(11, 100) < bigo_house_open_pct(); q->across = R(13, 100) < 42;
            q->ridge = q->eaves + 0.60f * ((q->across ? q->w : q->d) * 0.5f + 1.6f);
            if (c->kind) { q->siding = bigo_kind_siding(c->kind, R(15, 100)); q->roof = bigo_kind_roof(c->kind, R(17, 100)); } else { q->siding = R(15, 9); q->roof = R(17, 5); }
            if (style == 1) { q->storeys = 1; q->eaves = STOREY - 0.4f; q->across = 0; q->d = 27.0f + (float)R(4, 5); q->ridge = q->eaves + 0.36f * (q->d * 0.5f + 1.6f); }
            if (style == 2) { q->storeys = 2 + (R(9, 100) < 45); q->eaves = STOREY + 10.5f * (float)(q->storeys - 1); q->w = lw - 9.5f - (float)R(1, 2); q->d = 30.0f + (float)R(4, 5); q->v = 9.0f + (float)R(7, 3); q->across = 1; q->ridge = q->eaves + 0.92f * (q->w * 0.5f + 1.6f); }
            q->garage = (big || style == 1) && !walked && R(19, 100) < (style == 1 ? 92 : bigo_house_garage_pct()) ? side : 0;
            if (q->garage) q->w = 27.0f + (float)R(1, 6);          /* (room between it and the next for the ground to change its mind) */
            q->gw = 13.0f; q->gd = 20.0f; q->gh = 10.4f;
            if (style == 1) { q->w = 38.0f + (float)R(1, 7); q->gw = 22.0f; q->gd = 23.0f; q->v += 4.0f; }
            q->u = (float)side * (q->garage ? -q->gw * 0.5f : style == 2 ? 0.0f : big ? -4.0f : -2.0f);
            q->gu = q->u + (float)side * (q->w * 0.5f + (q->garage ? q->gw * 0.5f : big ? 6.0f : 5.0f)); q->gv = q->v + 3.5f;      /* (no garage: where the car stands) */
            q->door = q->u - (float)side * q->w * 0.20f; q->porch = R(21, 100) < 68; q->fence_side = side; q->walked = walked; q->kerb = bigo_street_walk(c, along, along ? (row ? bx : bx + 1) : (row ? bz + 1 : bz));
            {   /* the street may come nearer half way along it: everything moves back as far as it comes */
                float x, z, most = 0; for (int e = -1; e <= 1; e++) { bigo_frame_at(&q->at, (float)e * lw * 0.5f, 0, &x, &z); float p = bigo_block_push(c, bx, bz, q->at.face, x, z); if (p > most) most = p; }
                q->v += most; q->gv += most;
                bigo_frame_at(&q->at, q->door, 0, &x, &z); q->edge = bigo_block_push(c, bx, bz, q->at.face, x, z); bigo_frame_at(&q->at, q->gu, 0, &x, &z); q->edge_g = bigo_block_push(c, bx, bz, q->at.face, x, z);
            }
            q->at.oy = lots_lie(c, &q->at, q->door, q->v - 4.0f);
            #undef R
        }
    }
    return n;
}

/* a box in a frame: its middle at (u, v), its foot at y over the ground */
void lots_put(Emit *e, float reach, const BigoFrame *f, float u, float v, float y, float wu, float h, float wv, const float rgb[3], float k, int mat) {
    float x, z; bigo_frame_at(f, u, v, &x, &z);
    float w = f->face & 1 ? wv : wu, d = f->face & 1 ? wu : wv;
    if (reach > 0) city_detail(e, reach, x, f->oy + y + h * 0.5f, z, w, h, d, rgb[0] * k, rgb[1] * k, rgb[2] * k, mat, 0, 0.0f);
    else city_box(e, x, f->oy + y + h * 0.5f, z, w, h, d, rgb[0] * k, rgb[1] * k, rgb[2] * k, mat, 0, 0.0f);
}
/* a slope over u0..u1, v0..v1 that rises to the back (0), the front (1), the right (2) or the left (3) */
void lots_slope(Emit *e, float reach, const BigoFrame *f, float u0, float u1, float v0, float v1, float y, float rise, int to, const float rgb[3], int mat) {
    static const int back[4] = { 0, 3, 2, 1 }, right[4] = { 3, 2, 1, 0 };          /* world: 0 +z, 1 +x, 2 -z, 3 -x */
    int dir = to < 2 ? (back[f->face] + 2 * to) & 3 : (right[f->face] + 2 * (to - 2)) & 3;
    float x, z, across = to < 2 ? u1 - u0 : v1 - v0, up = to < 2 ? v1 - v0 : u1 - u0;
    bigo_frame_at(f, (u0 + u1) * 0.5f, (v0 + v1) * 0.5f, &x, &z);
    if (reach > 0) city_detail(e, reach, x, f->oy + y + rise * 0.5f, z, across, rise, up, rgb[0], rgb[1], rgb[2], mat, 1, (float)dir * 90.0f);
    else city_box(e, x, f->oy + y + rise * 0.5f, z, across, rise, up, rgb[0], rgb[1], rgb[2], mat, 1, (float)dir * 90.0f);
}
static void pm(int (*rule)(int, int), int i, float out[3]) { for (int k = 0; k < 3; k++) out[k] = (float)rule(i, k) * 0.001f; }

static void emit_house(Emit *e, int bx, int bz, int idx, const BigoHouse *q, int last) {
    static const float WHITE[3] = { 0.90f, 0.89f, 0.85f }, PLANK[3] = { 0.46f, 0.33f, 0.22f }, BRICK[3] = { 0.56f, 0.36f, 0.28f }, ROOM[3] = { 0.80f, 0.74f, 0.62f };
    const BigoFrame *f = &q->at;
    float side[3], roof[3], u0 = q->u - q->w * 0.5f, u1 = q->u + q->w * 0.5f, v0 = q->v, v1 = q->v + q->d, vm = (v0 + v1) * 0.5f, over = 1.6f, under = (float)bigo_plinth();
    pm(bigo_house_siding_pm, q->siding, side); pm(bigo_house_roof_pm, q->roof, roof);
    if (!q->open) lots_put(e, 0, f, q->u, vm, -under, q->w, q->eaves + under, q->d, side, 1, e->mat_boards);
    else {
        lots_put(e, 0, f, q->u, vm, -under, q->w, under + 0.1f, q->d, PLANK, 1.25f, e->mat_wood);                            /* floorboards, on what it stands on */
        float a = q->door - DOOR_W * 0.5f, b = q->door + DOOR_W * 0.5f, bd = q->u + (q->u - q->door), ba = bd - DOOR_W * 0.5f, bb = bd + DOOR_W * 0.5f;
        lots_put(e, 0, f, (u0 + a) * 0.5f, v0 + WALL * 0.5f, 0, a - u0, STOREY, WALL, side, 1, e->mat_boards); lots_put(e, 0, f, (b + u1) * 0.5f, v0 + WALL * 0.5f, 0, u1 - b, STOREY, WALL, side, 1, e->mat_boards);
        lots_put(e, 0, f, q->door, v0 + WALL * 0.5f, DOOR_H, DOOR_W, STOREY - DOOR_H, WALL, side, 1, e->mat_boards);
        lots_put(e, 0, f, (u0 + ba) * 0.5f, v1 - WALL * 0.5f, 0, ba - u0, STOREY, WALL, side, 1, e->mat_boards); lots_put(e, 0, f, (bb + u1) * 0.5f, v1 - WALL * 0.5f, 0, u1 - bb, STOREY, WALL, side, 1, e->mat_boards);
        lots_put(e, 0, f, bd, v1 - WALL * 0.5f, DOOR_H, DOOR_W, STOREY - DOOR_H, WALL, side, 1, e->mat_boards);
        lots_put(e, 0, f, u0 + WALL * 0.5f, vm, 0, WALL, STOREY, q->d - 2 * WALL, side, 1, e->mat_boards); lots_put(e, 0, f, u1 - WALL * 0.5f, vm, 0, WALL, STOREY, q->d - 2 * WALL, side, 1, e->mat_boards);
        lots_put(e, 0, f, q->u, vm, STOREY, q->w, q->eaves - STOREY, q->d, side, 1, e->mat_boards);                     /* upstairs, or the loft: nobody goes there */
        /* a wall half way across, and what they left */
        float in = q->u + (q->door > q->u ? -1.0f : 1.0f) * q->w * 0.10f, t = q->door > q->u ? -1.0f : 1.0f;
        lots_put(e, 100, f, in, v0 + q->d * 0.68f, 0, WALL, STOREY, q->d * 0.50f, ROOM, 1, e->mat_plaster);
        lots_put(e, 95, f, in + t * (q->w * 0.24f), v0 + 5.5f, 0, 8.0f, 2.6f, 3.4f, BRICK, 0.8f, e->mat_wood);            /* a sofa */
        lots_put(e, 95, f, in + t * (q->w * 0.24f), v0 + 13.0f, 0, 5.0f, 2.2f, 3.0f, PLANK, 1.2f, e->mat_wood);
        lots_put(e, 95, f, q->door, v0 + q->d * 0.66f, 0, 6.0f, 2.9f, 4.0f, PLANK, 1, e->mat_wood);                        /* the kitchen table */
        float x, z;
        if ((int)((q->h >> 5) % 100u) < bigo_shop_loot_pct(0)) { bigo_frame_at(f, in + t * q->w * 0.26f, v1 - 7.0f, &x, &z); city_pickup(e->c, bx, bz, 40 + idx, x, f->oy + 1.0f, z, BIGO_PICKUP_CRATE); }
        if ((int)((q->h >> 9) % 100u) < bigo_shop_loot_pct(1)) { bigo_frame_at(f, q->door - t * 1.0f, v1 - 6.0f, &x, &z); city_pickup(e->c, bx, bz, 50 + idx, x, f->oy + 1.0f, z, BIGO_PICKUP_SHIELD); }
    }
    if (q->across) {
        float half = q->w * 0.5f + over, rise = q->ridge - q->eaves;
        lots_slope(e, 0, f, q->u - half, q->u, v0 - over, v1 + over, q->eaves, rise, 2, roof, e->mat_shingle); lots_slope(e, 0, f, q->u, q->u + half, v0 - over, v1 + over, q->eaves, rise, 3, roof, e->mat_shingle);
    } else {
        float rise = q->ridge - q->eaves;
        lots_slope(e, 0, f, u0 - over, u1 + over, v0 - over, vm, q->eaves, rise, 0, roof, e->mat_shingle); lots_slope(e, 0, f, u0 - over, u1 + over, vm, v1 + over, q->eaves, rise, 1, roof, e->mat_shingle);
    }
    if (q->garage) {
        lots_put(e, 0, f, q->gu, q->gv + q->gd * 0.5f, -under, q->gw, q->gh + under, q->gd, side, 0.97f, e->mat_boards);
        lots_put(e, 260, f, q->gu, q->gv + q->gd * 0.5f, q->gh, q->gw + 1.4f, 0.9f, q->gd + 1.4f, roof, 1, e->mat_shingle);
    }
    float cs = q->garage ? -(float)q->garage : (float)q->fence_side;
    lots_put(e, 330, f, q->u + cs * (q->w * 0.5f - 4.0f), vm + 3.0f, q->eaves - 1.0f, 3.0f, q->ridge - q->eaves + 5.0f, 3.0f, BRICK, 1, e->mat_brick);      /* the chimney */
    if (q->porch) {
        float pw = q->w * 0.62f, pu = q->door + (q->u - q->door) * 0.5f;
        lots_put(e, 180, f, pu, v0 - 3.4f, 9.9f, pw, 0.8f, 6.8f, roof, 1, e->mat_shingle);
        for (int k = -1; k <= 1; k += 2) lots_put(e, 110, f, pu + (float)k * (pw * 0.5f - 0.6f), v0 - 6.2f, 0, 0.8f, 9.9f, 0.8f, WHITE, 1, e->mat_wood);
    }
    /* the yard: a fence between this one and the next, and along the alley, with a way through */
    float yard = vm, back = q->lot_d - 0.6f, fence = 5.4f, lw = q->lot_w * 0.5f;
    BigoCity *c = e->c; BigoFrame g;
    #define DOWN(U, V) (g = lots_down(c, f, (U), (V)), &g)
    for (int k = 0; k < 2; k++) {        /* in two lengths down the slope */
        float half = (back - yard) * 0.5f, v = yard + half * ((float)k + 0.5f);
        lots_put(e, 150, DOWN(lw - 0.3f, v), lw - 0.3f, v, -3.0f, 0.6f, fence + 3.0f, half, PLANK, 1, e->mat_wood);
        if (last) lots_put(e, 150, DOWN(-lw + 0.3f, v), -lw + 0.3f, v, -3.0f, 0.6f, fence + 3.0f, half, PLANK, 1, e->mat_wood);
    }
    float gate = (float)q->fence_side * lw * 0.45f;
    lots_put(e, 140, DOWN((-lw + gate - 4.0f) * 0.5f, back), (-lw + gate - 4.0f) * 0.5f, back, -4.0f, gate - 4.0f + lw, fence + 4.0f, 0.6f, PLANK, 0.95f, e->mat_wood);
    lots_put(e, 140, DOWN((gate + 4.0f + lw) * 0.5f, back), (gate + 4.0f + lw) * 0.5f, back, -4.0f, lw - gate - 4.0f, fence + 4.0f, 0.6f, PLANK, 0.95f, e->mat_wood);
    static const float BARK[3] = { 0.40f, 0.28f, 0.18f };
    if ((int)((q->h >> 6) % 100u) < bigo_yard_tree_pct()) lots_put(e, 0, DOWN(-(float)q->fence_side * (lw - 7.0f), 6.0f + fmaxf(q->edge, 0)), -(float)q->fence_side * (lw - 7.0f), 6.0f + fmaxf(q->edge, 0), 0, 1.5f, 8.0f + (float)(q->h % 5u), 1.5f, BARK, 1, e->mat_bark);
    if (q->style != 2 && (int)((q->h >> 14) % 100u) < bigo_yard_tree_pct()) lots_put(e, 0, DOWN((float)q->fence_side * (lw - 9.0f) * -0.8f, q->lot_d - 13.0f), (float)q->fence_side * (lw - 9.0f) * -0.8f, q->lot_d - 13.0f, 0, 1.7f, 10.0f + (float)((q->h >> 4) % 5u), 1.7f, BARK, 1, e->mat_bark);
}

/* ---- petrol, and the supermarket ------------------------------------------------------------------------------------------------ */
int bigo_block_strip(const BigoCity *c, int bx, int bz, BigoStrip *s) {
    memset(s, 0, sizeof *s);
    s->plan = bigo_block_plan_of(c, bx, bz);
    if (s->plan != BIGO_PLAN_PETROL && s->plan != BIGO_PLAN_MARKET && s->plan != BIGO_PLAN_PLAZA) return 0;
    s->diner = -1;
    s->h = city_hash(c->seed, bx, bz, 0x57819u);
    s->at = bigo_block_front(c, bx, bz, bigo_block_face(c, bx, bz, s->h), &s->su, &s->sv); s->ku = s->su / 164.0f; s->kv = s->sv / 164.0f;
    #define SHOP(U, V, W, D, H, SIGN, BR, R_, G_, B_) do { BigoShop *q = &s->shop[s->shops++]; q->at = s->at; q->u = (U) * s->ku; q->v = (V) * s->kv; q->w = (W) * s->ku; q->d = (D) * s->kv; q->h = (H); q->sign = (SIGN); q->brick = (BR); q->r = (R_); q->g = (G_); q->b = (B_); q->h_ = s->h ^ (unsigned)s->shops * 40503u; q->what = 28; q->open = 1; q->at.oy = lots_lie(c, &s->at, q->u, q->v); } while (0)
    #define BAY(U, V, BACK) do { if (s->bays < BIGO_BAYS_MAX) { s->bay[s->bays].u = (U) * s->ku; s->bay[s->bays].v = (V) * s->kv; s->bay[s->bays].back = (BACK); s->bays++; } } while (0)
    if (s->plan == BIGO_PLAN_PETROL) {
        s->cu = -34.0f * s->ku; s->cv = 38.0f * s->kv; s->cw = 60.0f; s->cd = 36.0f; s->ch = 14.6f;
        for (int k = 0; k < 4; k++) { s->pu[k] = s->cu + (k & 1 ? 15.0f : -15.0f); s->pv[k] = s->cv + (k & 2 ? 8.0f : -8.0f); }
        s->pumps = 4; s->canopy_y = lots_lie(c, &s->at, s->cu, s->cv);
        SHOP(-34.0f, 74.0f, 62.0f, 27.0f, 13.5f, BIGO_SIGN_PETROL, 0, 0.86f, 0.82f, 0.72f);
        SHOP(54.0f, 8.0f, 46.0f, 42.0f, 15.0f, BIGO_SIGN_PARTY, 1, 0.62f, 0.44f, 0.36f);
        s->row_u = 0; s->row_v = 134.0f * s->kv; s->row_w = 160.0f * s->ku; s->row_d = 28.0f * s->kv; s->row_h = 14.5f; s->row_n = 5; s->row_y = lots_lie(c, &s->at, 0, s->row_v);
        for (int k = 0; k < 9; k++) BAY(2.0f + 8.6f * (float)k, 122.0f, 0);
        for (int k = 0; k < 6; k++) BAY(26.0f + 8.6f * (float)k, 62.0f, 1);
    } else if (s->plan == BIGO_PLAN_PLAZA) {
        /* a row of shops along the back, behind the cars; round the corner more of them, or not; a diner of its own out by the road */
        float su = s->su, sv = s->sv, D = 40.0f; unsigned h = s->h; int first = (int)((h >> 9) % 97u), wing = (h >> 5) % 3u == 0 ? 0 : (h >> 7) & 1u ? 1 : -1, tint = (int)((h >> 17) % 3u);
        float a0 = -su * 0.5f + (wing < 0 ? D + 2.0f : 1.0f), a1 = su * 0.5f - (wing > 0 ? D + 2.0f : 1.0f); int back = wing ? 3 : 4; s->wing = wing;
        #define PLACE(F, U, V, W_, D_, H_) do { BigoShop *q = &s->shop[s->shops++]; q->at = (F); q->u = (U); q->v = (V); q->w = (W_); q->d = (D_); q->h = (H_); q->sign = BIGO_SIGN_PLAZA; q->brick = 0; \
            q->h_ = h ^ (unsigned)s->shops * 40503u; q->what = bigo_shop_pick(c->kind, first + 5 * (s->shops - 1)); q->r = (float)bigo_shop_wall_pm(c->kind, tint, 0) * 0.001f; q->g = (float)bigo_shop_wall_pm(c->kind, tint, 1) * 0.001f; q->b = (float)bigo_shop_wall_pm(c->kind, tint, 2) * 0.001f; q->at.oy = floor_; } while (0)
        float floor_ = lots_lie(c, &s->at, 0, sv * 0.62f);
        for (int k = 0; k < back; k++) {
            float w = (a1 - a0) / (float)back, u = a0 + w * ((float)k + 0.5f), tall = k == (int)((h >> 11) % (unsigned)back) ? 4.5f : 0.0f;      /* one of them pays for the car park, and is taller */
            PLACE(s->at, u, sv - 8.0f - D, w, D, 14.5f + tall);
        }
        if (wing) {
            BigoFrame g = s->at; g.face = (s->at.face + (wing > 0 ? 1 : 3)) & 3; bigo_frame_at(&s->at, (float)wing * su * 0.5f, 0, &g.ox, &g.oz); float from = 46.0f, w = (sv - 8.0f - D - 2.0f - from) * 0.5f;
            for (int k = 0; k < 2; k++) PLACE(g, (float)wing * -(from + w * ((float)k + 0.5f)), -D, w, D, 14.5f);
        }
        for (int k = 0; k < bigo_plaza_open(); k++) s->shop[(first + k * 2) % s->shops].open = 1;
        if ((int)((h >> 21) % 100u) < bigo_plaza_diner_pct()) {
            s->diner = s->shops; PLACE(s->at, (wing ? -(float)wing : (h >> 4) & 1u ? 1.0f : -1.0f) * (su * 0.5f - 23.0f), 8.0f, 38.0f, 25.0f, 12.5f);
            BigoShop *q = &s->shop[s->diner]; q->what = (h >> 13) % 100u < 55u ? 20 : 21; q->open = 1; q->at.oy = lots_lie(c, &s->at, q->u, 14.0f);
        }
        #undef PLACE
        static const float at[4] = { 0.18f, 0.27f, 0.43f, 0.52f };
        for (int r = 0; r < 4; r++) for (int k = 0; k < 17; k++) {
            float u = -su * 0.5f + 12.0f + 8.8f * (float)k, v = sv * at[r]; const BigoShop *q = s->diner >= 0 ? &s->shop[s->diner] : NULL;
            if (u > su * 0.5f - 12.0f || (wing && v > 34.0f && u * (float)wing > su * 0.5f - D - 14.0f) || (q && v < 50.0f && fabsf(u - q->u) < q->w * 0.5f + 14.0f)) continue;
            BAY(u / s->ku, v / s->kv, r & 1);
        }
    } else {
        SHOP(0.0f, 100.0f, 144.0f, 60.0f, 19.0f, BIGO_SIGN_FOOD, 0, 0.88f, 0.84f, 0.74f);
        static const float row[4] = { 16.0f, 30.0f, 58.0f, 72.0f };
        for (int r = 0; r < 4; r++) for (int k = 0; k < 10; k++) BAY(-68.0f + 8.6f * (float)k, row[r], r & 1);
    }
    #undef SHOP
    #undef BAY
    return 1;
}

static void loot_in(Emit *e, int bx, int bz, int idx, int k, const BigoShop *q, int style, float along, float deep) {
    int what = bigo_shop_loot(style, (int)(city_hash(q->h_, k, idx, 0x100Eu) % 100u)); float x, z; if (!what) return;
    bigo_frame_at(&q->at, q->u + along * q->w, q->v + deep * q->d, &x, &z);
    city_pickup(e->c, bx, bz, 60 + idx * 12 + k, x, q->at.oy + 1.0f, z, what == 3 ? BIGO_PICKUP_LAUNCHER : what == 2 ? BIGO_PICKUP_SHIELD : BIGO_PICKUP_CRATE);
}
/* what a shop has on its floor between u0..u1 and v0..v1, which is empty down the middle: that is the way in, and out */
#define NOODLES 11      /* bigo-shop-name */
float bigo_noodle_stool_v(const BigoShop *q) { float T = 1.4f; return q->v + T + (q->d - 2.0f * T) * 0.66f - 1.2f - 1.9f; }      /* before the counter of style 2 */
int bigo_arcade_game(int row, int side, int k, int turn); int bigo_arcade_near(int across, int out); int bigo_arcade_opens(int seed, int kind, int bx, int bz, int unit); int bigo_arcade_map_blocks(void);
#define MACHINE_D 3.4f
int bigo_arcade_machines(const BigoShop *q, BigoMachine *out) {
    const float T = 1.4f, w = q->w - 2.0f * T, d = q->d - 2.0f * T; int n = 0;
    if ((q->sign != BIGO_SIGN_ROW && q->sign != BIGO_SIGN_PLAZA) || bigo_shop_style(q->what) != 4) return 0;
    for (int r = 0; r < 2; r++) for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; k++) {      /* back to back, and none in the way through */
        float across = 8.0f + 4.4f * (float)k; if (across > w * 0.5f - 2.5f) continue;
        out[n].u = q->u + (float)s * across; out[n].v = q->v + T + d * (r ? 0.72f : 0.36f) - MACHINE_D * 0.5f; out[n++].game = bigo_arcade_game(r, s > 0, k, (int)(q->h_ & 1023u));
    }
    return n;
}
static int machine_in(const BigoShop *q, float x, float y, float z, BigoShop *shop, BigoMachine *m) {
    BigoMachine a[BIGO_MACHINES_MAX]; int n = bigo_arcade_machines(q, a); if (!n || fabsf(y - q->at.oy) > 8.0f) return -1;
    for (int k = 0; k < n; k++) {
        float px, pz, ux, uz, vx, vz; bigo_frame_at(&q->at, a[k].u, a[k].v, &px, &pz); bigo_frame_at(&q->at, a[k].u + 1.0f, a[k].v, &ux, &uz); bigo_frame_at(&q->at, a[k].u, a[k].v - 1.0f, &vx, &vz);
        float dx = x - px, dz = z - pz; if (fabsf(dx) > 20.0f || fabsf(dz) > 20.0f) continue;
        if (!bigo_arcade_near((int)(100.0f * (dx * (ux - px) + dz * (uz - pz))), (int)(100.0f * (dx * (vx - px) + dz * (vz - pz))))) continue;
        if (shop) *shop = *q;
        if (m) *m = a[k];
        return a[k].game;
    }
    return -1;
}
int bigo_arcade_at(const BigoCity *c, float x, float y, float z, BigoShop *shop, BigoMachine *m) {
    int bx = bigo_city_block_of(c, x), bz = bigo_city_block_of(c, z), plan = bigo_block_plan_of(c, bx, bz), g = -1;
    if (plan == BIGO_PLAN_PLAZA) { BigoStrip s; if (bigo_block_strip(c, bx, bz, &s)) for (int k = 0; k < s.shops && g < 0; k++) if (s.shop[k].open) g = machine_in(&s.shop[k], x, y, z, shop, m); }
    if (plan == BIGO_PLAN_ROWS) { BigoRowUnit u[BIGO_ROWS_MAX]; int n = bigo_block_rows(c, bx, bz, u); for (int k = 0; k < n && g < 0; k++) if (u[k].open) g = machine_in(&u[k].s, x, y, z, shop, m); }
    return g;
}
int bigo_arcades_round(const BigoCity *c, int bx, int bz, BigoArcadeDoor *out, int max) {
    int n = 0;
    for (int far_ = 0; far_ <= 2 * bigo_arcade_map_blocks(); far_++) for (int i = -far_; i <= far_; i++) for (int side = -1; side <= 1; side += 2) {
        int j = far_ - (i < 0 ? -i : i), x = bx + i, z = bz + side * j, plan; if ((side > 0 && !j) || j > bigo_arcade_map_blocks() || i > bigo_arcade_map_blocks() || -i > bigo_arcade_map_blocks()) continue;
        static BigoStrip s; static BigoRowUnit u[BIGO_ROWS_MAX]; int m = 0; plan = bigo_block_plan_of(c, x, z);
        if (plan == BIGO_PLAN_PLAZA) m = bigo_block_strip(c, x, z, &s) ? s.shops : 0;
        else if (plan == BIGO_PLAN_ROWS) m = bigo_block_rows(c, x, z, u);
        for (int k = 0; k < m; k++) {
            const BigoShop *q = plan == BIGO_PLAN_PLAZA ? &s.shop[k] : &u[k].s;
            if (!q->open || bigo_shop_style(q->what) != 4) continue;
            if (n >= max) return n;
            bigo_frame_at(&q->at, q->u, q->v + 4.0f, &out[n].x, &out[n].z); out[n].bx = x; out[n++].bz = z;
        }
    }
    return n;
}
static void inside(Emit *e, const BigoShop *q, int style, float u0, float u1, float v0, float v1) {
    static const float WHITE[3] = { 0.90f, 0.91f, 0.92f }, STEEL[3] = { 0.62f, 0.64f, 0.66f }, WOOD[3] = { 0.48f, 0.34f, 0.22f }, SEAT[3] = { 0.74f, 0.20f, 0.18f }, BLACK[3] = { 0.10f, 0.10f, 0.13f }, GLASS[3] = { 0.55f, 0.72f, 0.80f };
    const BigoFrame *f = &q->at; float w = u1 - u0, d = v1 - v0, u = q->u;
    #define THING(U, V, Y, W_, H_, D_, C, K, M) lots_put(e, 115, f, (U), (V), (Y), (W_), (H_), (D_), (C), (K), (M))
    switch (style) {
    case 1: for (int s = -1; s <= 1; s += 2) {      /* washers down both walls, dryers over them on one side, a table to fold on */
            THING(s < 0 ? u0 + 1.7f : u1 - 1.7f, v0 + d * 0.55f, 0, 3.4f, s < 0 ? 4.2f : 8.2f, d * 0.74f, WHITE, 1, e->mat_pump);
            if (w > 26.0f) THING(u + (float)s * w * 0.22f, v0 + d * 0.62f, 0, 3.6f, 4.0f, d * 0.42f, s < 0 ? WHITE : STEEL, 1, e->mat_pump);
        } break;
    case 2:         /* a counter with the kitchen behind it, booths along the window */
        for (int s = -1; s <= 1; s += 2) THING(u + (float)s * (w * 0.25f + 2.0f), v0 + d * 0.66f, 0, w * 0.5f - 6.0f, 3.9f, 2.4f, SEAT, 0.8f, e->mat_pump);
        THING(u, v1 - 2.0f, 0, w - 8.0f, 7.0f, 3.0f, STEEL, 1.1f, e->mat_metal);
        if (q->what == NOODLES) for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 2; k++) THING(u + (float)s * (7.4f + 4.4f * (float)k), bigo_noodle_stool_v(q), 0, 1.7f, 1.62f, 1.7f, SEAT, 1.1f, e->mat_pump);      /* and stools at it, for noodles */
        for (int s = -1; s <= 1; s += 2) for (int k = 0; k < (w > 34.0f ? 2 : 1); k++) {
            float at = u + (float)s * (8.4f + 9.4f * (float)k); if (fabsf(at - u) > w * 0.5f - 3.5f) continue;
            THING(at, v0 + 5.0f, 0, 3.6f, 2.7f, 4.6f, WHITE, 0.95f, e->mat_pump); for (int b = -1; b <= 1; b += 2) THING(at + (float)b * 3.1f, v0 + 5.0f, 0, 1.4f, 3.8f, 4.6f, SEAT, 1, e->mat_pump);
        } break;
    case 4: {       /* the machines: what they are, and that they can be played, is city_arcade.h's */
            BigoMachine m[BIGO_MACHINES_MAX]; int n = bigo_arcade_machines(q, m);
            for (int k = 0; k < n; k++) THING(m[k].u, m[k].v + MACHINE_D * 0.5f, 0, 2.8f, 6.4f, MACHINE_D, BLACK, 1.0f + 0.5f * (float)(k & 1), e->mat_pump);
        } break;
    case 5: for (int s = -1; s <= 1; s += 2) { THING(s < 0 ? u0 + 5.4f : u1 - 5.4f, v0 + d * 0.52f, 0, 2.6f, 3.6f, d * 0.62f, GLASS, 0.9f, e->mat_pump); THING(s < 0 ? u0 + 0.9f : u1 - 0.9f, v0 + d * 0.52f, 0, 1.6f, 7.6f, d * 0.72f, WOOD, 1, e->mat_wood); }
        THING(u, v1 - 6.0f, 0, w * 0.5f, 3.6f, 2.6f, GLASS, 0.9f, e->mat_pump); THING(u, v1 - 1.0f, 0, w - 8.0f, 8.0f, 1.6f, WOOD, 1, e->mat_wood); break;
    case 6: for (int k = 0; k < 4; k++) { float at = u + ((float)k - 1.5f) * 8.0f; if (fabsf(at - u) < w * 0.5f - 3.0f) THING(at, v0 + d * 0.44f, 0, 2.2f, 5.4f, d * 0.40f, WHITE, 1, e->mat_pump); }
        THING(u, v1 - 7.0f, 0, w - 14.0f, 4.0f, 2.4f, WHITE, 0.95f, e->mat_pump); THING(u, v1 - 1.0f, 0, w - 4.0f, 8.4f, 1.8f, WHITE, 0.9f, e->mat_pump); break;
    case 7: THING(u, v1 - 1.2f, 0, w - 4.0f, 7.0f, 2.0f, BLACK, 1.4f, e->mat_pump); for (int s = -1; s <= 1; s += 2) { THING(u + (float)s * w * 0.24f, v0 + 8.0f, 0, w * 0.26f, 2.6f, 2.2f, SEAT, 1, e->mat_pump); THING(u + (float)s * w * 0.24f, v0 + 13.0f, 0, 3.0f, 2.8f, 5.0f, STEEL, 1, e->mat_pump); } break;
    default: for (int s = -1; s <= 1; s += 2) { THING(s < 0 ? u0 + 2.2f : u1 - 2.2f, v0 + d * 0.5f, 0, 2.8f, 3.2f, d * 0.60f, s < 0 ? SEAT : BLACK, 1, e->mat_pump); THING(s < 0 ? u0 + 0.5f : u1 - 0.5f, v0 + d * 0.5f, 3.6f, 0.5f, 4.6f, d * 0.60f, GLASS, 1.1f, e->mat_pump); }
        THING(u, v1 - 3.0f, 0, w * 0.4f, 3.8f, 2.4f, WOOD, 1, e->mat_wood); break;
    }
    #undef THING
}

/* the front is glass with a way in through the middle of it. near_: you might go in; else one box */
static void emit_shop(Emit *e, int bx, int bz, int idx, const BigoShop *q, int near_) {
    const BigoFrame *f = &q->at;
    const float wall[3] = { q->r, q->g, q->b }, dark[3] = { 0.34f, 0.35f, 0.38f }, pane[3] = { 0.55f, 0.72f, 0.80f }, tile[3] = { 0.70f, 0.68f, 0.62f }, metal[3] = { 0.62f, 0.64f, 0.66f };
    int mat = q->brick == 1 ? e->mat_brick : q->brick == 2 ? e->mat_rowbrick : q->brick == 3 ? e->mat_rowplain : e->mat_stucco, style = q->sign == BIGO_SIGN_ROW || q->sign == BIGO_SIGN_PLAZA ? bigo_shop_style(q->what) : 0;
    float u0 = q->u - q->w * 0.5f, u1 = q->u + q->w * 0.5f, v0 = q->v, v1 = q->v + q->d, vm = (v0 + v1) * 0.5f, T = 1.4f, way = 9.0f, glass = 9.6f;
    float under = (float)bigo_plinth();
    if (!near_) { lots_put(e, 0, f, q->u, vm, -under, q->w, q->h + under, q->d, wall, 1, mat); return; }
    lots_put(e, 0, f, q->u, vm, -under, q->w, under + 0.1f, q->d, tile, 0.85f, e->mat_pump);                                  /* the floor, and what it stands on */
    lots_put(e, 0, f, q->u, v1 - T * 0.5f, 0, q->w, q->h, T, wall, 1, mat);
    lots_put(e, 0, f, u0 + T * 0.5f, vm, 0, T, q->h, q->d - T, wall, 1, mat); lots_put(e, 0, f, u1 - T * 0.5f, vm, 0, T, q->h, q->d - T, wall, 1, mat);
    lots_put(e, 0, f, q->u, vm, q->h - 1.2f, q->w - 2 * T, 1.0f, q->d - T, dark, 1, e->mat_concrete);
    if (style == 3) {       /* a workshop: two or three doors to drive in at, rolled up */
        static const float RED[3] = { 0.72f, 0.18f, 0.14f }, RUBBER[3] = { 0.09f, 0.09f, 0.10f }; int doors = q->w > 44.0f ? 3 : 2; float pitch = (q->w - 2 * T) / (float)doors, wide = pitch - 4.0f; if (wide > 14.0f) wide = 14.0f;
        lots_put(e, 0, f, q->u, v0 + T * 0.5f, 11.0f, q->w - 2 * T, q->h - 11.0f, T, wall, 0.97f, mat);
        for (int k = 0; k <= doors; k++) { float a = k ? u0 + T + pitch * ((float)k - 0.5f) + wide * 0.5f : u0 + T, b = k < doors ? u0 + T + pitch * ((float)k + 0.5f) - wide * 0.5f : u1 - T; lots_put(e, 0, f, (a + b) * 0.5f, v0 + T * 0.5f, 0, b - a, 11.0f, T, wall, 0.95f, mat); }
        for (int k = 0; k < doors; k++) {
            float u = u0 + T + pitch * ((float)k + 0.5f);
            for (int s = -1; s <= 1; s += 2) lots_put(e, 120, f, u + (float)s * 5.4f, vm + 2.0f, 0, 1.0f, 10.5f, 1.2f, RED, 1, e->mat_metal);      /* a lift */
            lots_put(e, 110, f, u - wide * 0.5f - 0.6f, v0 - 3.0f, 0, 3.0f, 2.0f + 1.4f * (float)((q->h_ >> k) & 3u), 3.0f, RUBBER, 1, e->mat_pump);     /* tyres */
        }
        lots_put(e, 120, f, q->u, v1 - T - 2.0f, 0, q->w - 10.0f, 4.2f, 3.2f, metal, 0.9f, e->mat_metal); lots_put(e, 110, f, u1 - 5.0f, vm + 6.0f, 0, 3.4f, 5.0f, 5.0f, RED, 1.05f, e->mat_metal);
        for (int k = 0; k < 2; k++) loot_in(e, bx, bz, idx, k, q, style, k ? -0.30f : 0.26f, k ? 0.55f : 0.72f);
        return;
    }
    lots_put(e, 0, f, q->u, v0 + T * 0.5f, glass, q->w - 2 * T, q->h - glass, T, wall, 0.97f, mat);
    float half = (q->w - 2 * T - way) * 0.5f;
    for (int k = -1; k <= 1; k += 2) {
        float mid = q->u + (float)k * (way + half) * 0.5f;
        lots_put(e, 0, f, mid, v0 + T * 0.5f, 0, half, 1.6f, T, wall, 0.9f, mat);
        lots_put(e, 0, f, mid, v0 + T * 0.5f, 1.6f, half, glass - 1.6f, 0.35f, pane, 1, e->mat_pane);
    }
    if (style) { inside(e, q, style, u0 + T, u1 - T, v0 + T, v1 - T); for (int k = 0; k < 3; k++) loot_in(e, bx, bz, idx, k, q, style, k == 0 ? 0.0f : k == 1 ? -0.33f : 0.33f, k ? 0.80f : 0.60f); return; }
    /* aisles, front to back; a counter by the door; cold cabinets along the back */
    int n = (int)((q->w - 12.0f) / 12.0f); float len = q->d - 22.0f;
    if (len > 8.0f) for (int k = 0; k < n && k < 11; k++) {
        float u = q->u + ((float)k - (float)(n - 1) * 0.5f) * 12.0f;
        lots_put(e, 120, f, u, v0 + 14.0f + len * 0.5f, 0, 2.4f, 5.8f, len, k & 1 ? metal : tile, 0.9f, k & 1 ? e->mat_metal : e->mat_wood);
        if ((k % 3) == (int)(q->h_ % 3u)) {
            float x, z; bigo_frame_at(f, u + 6.0f, v0 + 14.0f + len * (0.3f + 0.4f * (float)((q->h_ >> k) & 1u)), &x, &z);
            unsigned r = city_hash(q->h_, k, idx, 0x100Du);
            if ((int)(r % 100u) < bigo_shop_loot_pct(0)) city_pickup(e->c, bx, bz, 60 + idx * 12 + k, x, f->oy + 1.0f, z, BIGO_PICKUP_CRATE);
            else if ((int)((r >> 8) % 100u) < bigo_shop_loot_pct(1) * 2) city_pickup(e->c, bx, bz, 60 + idx * 12 + k, x, f->oy + 1.0f, z, BIGO_PICKUP_SHIELD);
        }
    }
    lots_put(e, 110, f, u0 + 7.5f, v0 + 6.0f, 0, 9.0f, 3.6f, 3.0f, wall, 0.6f, e->mat_wood);
    lots_put(e, 120, f, q->u, v1 - T - 1.6f, 0, q->w - 14.0f, 7.4f, 2.8f, metal, 1.1f, e->mat_metal);
}

#undef DOWN
#define DOWN(U, V) (g = lots_down(c, &s->at, (U), (V)), &g)
/* ---- rows of shops ------------------------------------------------------------------------------------------------------------- */
int bigo_block_rows(const BigoCity *c, int bx, int bz, BigoRowUnit *out) {
    if (bigo_block_plan_of(c, bx, bz) != BIGO_PLAN_ROWS) return 0;
    unsigned hb = city_hash(c->seed, bx, bz, 0x2085u); int n = 0, d = bigo_city_district_of(c, bx, bz);
    int along = bigo_highway(c, bx) || bigo_highway(c, bx + 1) ? 0 : (int)(hb & 1u); if (c->kind && !(bigo_highway(c, bx) || bigo_highway(c, bx + 1))) along = bigo_street_first(c, bx, bz, along);
    for (int row = 0; row < 2; row++) {
        float size; BigoFrame f = bigo_block_front(c, bx, bz, along + 2 * row, &size, NULL);
        int units = bigo_rows_units((int)((hb >> (3 + 7 * row)) % 100u)), way_in = (int)((hb >> (17 + 4 * row)) % (unsigned)units);
        float w = size / (float)units, at = -size * 0.5f;
        for (int k = 0; k < units && n < BIGO_ROWS_MAX; k++) {
            unsigned h = city_hash(c->seed, bx * 16 + n, bz, 0x2086u); BigoRowUnit *q = &out[n++]; memset(q, 0, sizeof *q);
            float to = k + 1 == units ? size * 0.5f : -size * 0.5f + w * (float)(k + 1) + (float)((int)(h % 9u) - 4);
            q->h = h; q->open = k == way_in || bigo_arcade_opens((int)c->seed, c->kind, bx, bz, n - 1); q->storeys = bigo_row_storeys(d, (int)((h >> 5) % 100u)); q->brick = (int)((h >> 12) % 100u) < bigo_row_brick_pct();
            q->s.at = f; q->s.u = (at + to) * 0.5f; q->s.w = to - at; q->s.v = 2.0f; q->s.d = 50.0f; q->s.h = 13.0f; q->s.sign = BIGO_SIGN_ROW; q->s.h_ = h >> 3; q->s.what = (int)((h >> 4) % 20u); q->s.open = q->open; q->s.brick = q->brick ? 2 : 3;
            q->H = q->s.h + BIGO_FLOOR * (float)(q->storeys - 1) + 2.0f; q->s.at.oy = lots_lie(c, &f, q->s.u, 0.0f);
            int p = (int)((h >> 19) % 6u); q->s.r = q->brick ? 0.60f : (float)bigo_row_wall_pm(p, 0) * 0.001f; q->s.g = q->brick ? 0.42f : (float)bigo_row_wall_pm(p, 1) * 0.001f; q->s.b = q->brick ? 0.36f : (float)bigo_row_wall_pm(p, 2) * 0.001f;
            at = to;
        }
    }
    return n;
}
static void emit_rows(Emit *e, int bx, int bz, const BigoRowUnit *q, int n, int near_) {
    static const float GREEN[3] = { 0.16f, 0.34f, 0.24f }, BARK[3] = { 0.40f, 0.28f, 0.18f };
    BigoCity *c = e->c; BigoFrame g; float under = (float)bigo_plinth(), x, z;
    for (int k = 0; k < n; k++) {
        const BigoShop *s = &q[k].s; const float wall[3] = { s->r, s->g, s->b }; int mat = q[k].brick ? e->mat_rowbrick : e->mat_rowplain;
        if (near_ && q[k].open) { emit_shop(e, bx, bz, 2 + k, s, 1); lots_put(e, 0, &s->at, s->u, s->v + s->d * 0.5f, s->h, s->w, q[k].H - s->h, s->d, wall, 1, mat); }
        else lots_put(e, 0, &s->at, s->u, s->v + s->d * 0.5f, -under, s->w, q[k].H + under, s->d, wall, 1, mat);
        bigo_frame_at(&s->at, s->u, s->v + s->d * 0.5f, &x, &z);
        city_roof(c, x, s->at.oy + q[k].H, z, s->at.face & 1 ? s->d : s->w, s->at.face & 1 ? s->w : s->d, BIGO_ROOF_BRICK, q[k].h);
    }
    /* the yard behind them */
    const BigoFrame *f = &q[0].s.at;
    #define HERE(U, V) (g = lots_down(c, f, (U), (V)), &g)
    for (int k = 0; k < 2; k++) { float u = k ? 58.0f : -40.0f, v = k ? 58.0f : 106.0f; lots_put(e, 130, HERE(u, v), u, v, 0, 8.0f, 4.8f, 5.0f, GREEN, 1, e->mat_pump); }
    lots_put(e, 0, HERE(-70.0f, 82.0f), -70.0f, 82.0f, 0, 1.6f, 11.0f, 1.6f, BARK, 1, e->mat_bark);
    #undef HERE
}

static void emit_strip(Emit *e, int bx, int bz, const BigoStrip *s, int near_) {
    static const float WHITE[3] = { 0.92f, 0.91f, 0.87f }, RED[3] = { 0.78f, 0.20f, 0.14f }, BURNT[3] = { 0.08f, 0.07f, 0.07f }, GREEN[3] = { 0.16f, 0.34f, 0.24f }, YELLOW[3] = { 0.90f, 0.72f, 0.12f }, BARK[3] = { 0.40f, 0.28f, 0.18f }, SHOPS[3] = { 0.80f, 0.74f, 0.62f }, STEEL[3] = { 0.60f, 0.62f, 0.64f };
    BigoFrame under_canopy = s->at, back = s->at, g; const BigoFrame *f = &under_canopy; BigoCity *c = e->c; float x, z;
    under_canopy.oy = s->canopy_y; back.oy = s->row_y;
    if (s->plan == BIGO_PLAN_PETROL) {
        lots_put(e, 0, f, s->cu, s->cv, s->ch, s->cw, 2.6f, s->cd, WHITE, 1, e->mat_stucco);
        for (int k = 0; k < 4; k++) lots_put(e, 0, f, s->cu + (k & 1 ? 1.0f : -1.0f) * (s->cw * 0.5f - 6.0f), s->cv + (k & 2 ? 1.0f : -1.0f) * 1.0f * (s->cd * 0.5f - 18.0f + 9.0f), 0, 1.8f, s->ch, 1.8f, WHITE, 0.9f, e->mat_stucco);
        for (int k = 0; k < s->pumps; k++) {
            bigo_frame_at(f, s->pu[k], s->pv[k], &x, &z);
            int gone = 0;
            if (c->pump_count < BIGO_CITY_PUMPS_MAX) {
                BigoPump *p = &c->pumps[c->pump_count++];
                p->id = city_hash(c->seed, bx, bz, 0xF0E1u + (unsigned)k); p->x = x; p->y = f->oy; p->z = z; gone = p->gone = bigo_city_was_taken(c, p->id);
            }
            if (gone) lots_put(e, 0, f, s->pu[k], s->pv[k], 0, 2.2f, 1.1f, 1.6f, BURNT, 1, e->mat_pump); else lots_put(e, 0, f, s->pu[k], s->pv[k], 0, 2.6f, 5.6f, 1.8f, k & 1 ? RED : WHITE, 1, e->mat_pump);
            for (int b = -1; b <= 1; b += 2) lots_put(e, 100, f, s->pu[k] + (float)b * 4.4f, s->pv[k], 0, 0.8f, 3.2f, 0.8f, YELLOW, 1, e->mat_pump);
        }
        lots_put(e, 0, &back, s->row_u, s->row_v + s->row_d * 0.5f, -(float)bigo_plinth(), s->row_w, s->row_h + (float)bigo_plinth(), s->row_d, SHOPS, 1, e->mat_stucco);
        lots_put(e, 200, &back, s->row_u, s->row_v - 2.6f, 10.2f, s->row_w, 0.6f, 5.2f, RED, 0.9f, e->mat_pump);                       /* one awning for all of them */
        lots_put(e, 130, DOWN(76.0f * s->ku, 100.0f), 76.0f * s->ku, 100.0f, 0, 5.0f, 4.8f, 8.0f, GREEN, 1, e->mat_pump); lots_put(e, 130, DOWN(76.0f * s->ku, 90.0f), 76.0f * s->ku, 90.0f, 0, 5.0f, 4.8f, 8.0f, GREEN, 0.9f, e->mat_pump);
        lots_put(e, 105, DOWN((54.0f - 17.0f) * s->ku, 6.0f * s->kv), (54.0f - 17.0f) * s->ku, 6.0f * s->kv, 0, 6.0f, 4.6f, 3.0f, STEEL, 1.3f, e->mat_metal);                                    /* ice, by the door of the party shop */
        lots_put(e, 0, DOWN(-78.0f * s->ku, 5.0f), -78.0f * s->ku, 5.0f, 0, 1.6f, 10.0f, 1.6f, BARK, 1, e->mat_bark); lots_put(e, 0, DOWN(-78.0f * s->ku, 66.0f * s->kv), -78.0f * s->ku, 66.0f * s->kv, 0, 1.6f, 11.0f, 1.6f, BARK, 1, e->mat_bark);
    } else if (s->plan == BIGO_PLAN_PLAZA) {
        for (int k = 0; k < s->shops; k++) {        /* a roof over the pavement in front of them, on posts */
            const BigoShop *q = &s->shop[k]; if (k == s->diner) continue;
            lots_put(e, 230, &q->at, q->u, q->v - 3.4f, 10.4f, q->w, 0.9f, 6.8f, WHITE, 0.94f, e->mat_stucco);
            lots_put(e, 130, &q->at, q->u - q->w * 0.5f + 1.0f, q->v - 6.2f, 0, 1.0f, 10.4f, 1.0f, WHITE, 0.9f, e->mat_stucco);
        }
        float side = (float)(s->wing ? -s->wing : 1) * (s->su * 0.5f - 7.0f), top = s->sv - 4.0f;
        lots_put(e, 130, DOWN(side * 0.4f, top), side * 0.4f, top, 0, 8.0f, 4.8f, 5.0f, GREEN, 1, e->mat_pump); lots_put(e, 130, DOWN(side * 0.7f, top), side * 0.7f, top, 0, 8.0f, 4.8f, 5.0f, GREEN, 0.9f, e->mat_pump);
        for (int k = 0; k < 3; k++) { float u = -s->su * 0.5f + s->su * (0.32f + 0.18f * (float)k), v = s->sv * 0.225f; if (s->diner >= 0 && fabsf(u - s->shop[s->diner].u) < 34.0f) continue; lots_put(e, 0, DOWN(u, v), u, v, 0, 1.6f, 9.0f + (float)k, 1.6f, BARK, 1, e->mat_bark); }
    } else {
        for (int k = 0; k < 3; k++) lots_put(e, 0, DOWN((34.0f + 20.0f * (float)k) * s->ku, (24.0f + 22.0f * (float)(k & 1)) * s->kv), (34.0f + 20.0f * (float)k) * s->ku, (24.0f + 22.0f * (float)(k & 1)) * s->kv, 0, 1.6f, 9.0f + (float)k, 1.6f, BARK, 1, e->mat_bark);
        lots_put(e, 110, DOWN(38.0f * s->ku, 72.0f * s->kv), 38.0f * s->ku, 72.0f * s->kv, 0, 0.5f, 3.2f, 18.0f, STEEL, 1, e->mat_metal); lots_put(e, 110, DOWN(46.0f * s->ku, 72.0f * s->kv), 46.0f * s->ku, 72.0f * s->kv, 0, 0.5f, 3.2f, 18.0f, STEEL, 1, e->mat_metal);     /* where the trolleys go */
        lots_put(e, 130, DOWN(77.0f * s->ku, 88.0f * s->kv), 77.0f * s->ku, 88.0f * s->kv, 0, 5.0f, 4.8f, 8.0f, GREEN, 1, e->mat_pump);
        for (int k = 0; k < 4; k++) lots_put(e, 100, DOWN(-12.0f + 8.0f * (float)k, 95.0f * s->kv), -12.0f + 8.0f * (float)k, 95.0f * s->kv, 0, 0.9f, 3.4f, 0.9f, YELLOW, 1, e->mat_pump);
    }
    for (int k = 0; k < s->shops; k++) emit_shop(e, bx, bz, k, &s->shop[k], near_ && s->shop[k].open);
}

void bigo_emit_lots(Emit *e, int bx, int bz) {
    /* full or shut by the block, not by the unit: a block beside yours is never closer than a street and the next one never nearer than
       a whole block, so nothing opens in front of you */
    int near_ = abs(bx - e->c->cbx) <= 1 && abs(bz - e->c->cbz) <= 1;
    BigoHouse q[BIGO_HOUSES_MAX]; BigoStrip s;
    int plan = bigo_block_plan_of(e->c, bx, bz); if (plan == BIGO_PLAN_OFFICE) { bigo_emit_office(e, bx, bz, near_); return; }
    if (plan == BIGO_PLAN_TRAILERS || plan == BIGO_PLAN_FLATS || plan == BIGO_PLAN_GREEN || plan >= BIGO_PLAN_STORAGE) { bigo_emit_hood(e, bx, bz, near_); return; }
    int n = bigo_block_houses(e->c, bx, bz, q);
    for (int k = 0; k < n; k++) { if (!near_) q[k].open = 0; emit_house(e, bx, bz, k, &q[k], k == 0 || k == n / 2); }
    BigoRowUnit r[BIGO_ROWS_MAX]; int m = n ? 0 : bigo_block_rows(e->c, bx, bz, r);
    if (m) emit_rows(e, bx, bz, r, m, near_);
    else if (!n && bigo_block_strip(e->c, bx, bz, &s)) emit_strip(e, bx, bz, &s, near_);
}

/* ---- cars that are not in the street ------------------------------------------------------------------------------------------------- */
int bigo_city_car_spots(const BigoCity *c, int bx, int bz, BigoCarSpot *out, int max) {
    int n = 0, plan = bigo_block_plan_of(c, bx, bz), pct = bigo_lot_car_pct(plan); if (plan == BIGO_PLAN_SEA || plan == BIGO_PLAN_CAMPUS) return 0;
    #define SPOT(F, U, V, BACK, I) do { unsigned h_ = city_hash(c->seed, bx * 64 + (I), bz, 0xCA4u); if (n < max && (int)(h_ % 100u) < pct) { \
        BigoCarSpot *p = &out[n++]; float x_, z_; bigo_frame_at((F), (U), (V), &x_, &z_); p->x = x_; p->y = bigo_city_ground_y(c, x_, z_); p->z = z_; \
        float s_ = (BACK) ? -1.0f : 1.0f; p->yaw = atan2f(-IX[(F)->face] * s_, -IZ[(F)->face] * s_) * 57.29578f; \
        p->key = 0xC0000000u | ((unsigned)(bx + 512) & 1023u) << 16 | ((unsigned)(bz + 512) & 1023u) << 6 | (unsigned)(I); p->h = h_ >> 8; p->kind = bigo_lot_car_kind(plan, (int)((h_ >> 12) % 100u)); } } while (0)
    if (plan == BIGO_PLAN_HOUSES) {
        BigoHouse q[BIGO_HOUSES_MAX]; int k = bigo_block_houses(c, bx, bz, q);
        for (int i = 0; i < k; i++) if (!q[i].walked && !(q[i].style == 2 && q[i].fence_side < 0)) SPOT(&q[i].at, q[i].gu, q[i].gv - (q[i].garage ? 8.0f : -4.0f), (q[i].h >> 20) & 1u, i);
    } else if (plan == BIGO_PLAN_ROWS) {      /* in the yard, against the backs of them */
        BigoRowUnit r[BIGO_ROWS_MAX]; if (bigo_block_rows(c, bx, bz, r)) for (int i = 0; i < 8; i++) SPOT(&r[0].s.at, -48.0f + 9.0f * (float)i + (i > 3 ? 24.0f : 0.0f), 66.0f, i & 1, i);
    } else if (plan == BIGO_PLAN_OFFICE) {      /* noses to the building */
        BigoOffice o; if (bigo_block_office(c, bx, bz, &o)) for (int i = 0; i < bigo_office_bays(&o); i++) { float u, v; bigo_office_bay(&o, i, &u, &v); BigoFrame g = o.at; g.face = (g.face + 1) & 3; float wx, wz, lx, lz; bigo_frame_at(&o.at, u, v, &wx, &wz); g.ox = wx; g.oz = wz; (void)lx; (void)lz; SPOT(&g, 0, 0, 0, i); }
    } else {
        BigoStrip s;
        if (bigo_block_strip(c, bx, bz, &s)) for (int i = 0; i < s.bays && i < 63; i += 1 + (int)(city_hash(s.h, i, 0, 5u) % 6u)) SPOT(&s.at, s.bay[i].u, s.bay[i].v, s.bay[i].back, i);
    }
    #undef SPOT
    return n;
}
