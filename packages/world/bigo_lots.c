/* bigo_lots.c -- see bigo_lots.h. */
#include "bigo_lots.h"
#include "bigo_ground.h"
#include "bigo_city_emit.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int bigo_city_sidewalk(void); int bigo_block_plan(int, int, int); int bigo_city_district_period(void); int bigo_houses_row(int); int bigo_house_storeys(int); int bigo_house_open_pct(void); int bigo_house_garage_pct(void);
int bigo_house_siding_pm(int, int); int bigo_house_roof_pm(int, int); int bigo_lot_car_pct(int); int bigo_lot_car_kind(int, int); int bigo_shop_loot_pct(int); int bigo_yard_tree_pct(void); int bigo_plinth(void);
int bigo_rows_units(int); int bigo_row_storeys(int, int); int bigo_row_wall_pm(int, int); int bigo_row_brick_pct(void);

#define ALLEY 10.0f
#define WALL 1.2f
#define STOREY 11.5f                     /* a room, floor to ceiling: people are 6.5 tall */
#define DOOR_W 6.5f
#define DOOR_H 9.2f

int bigo_block_plan_of(const BigoCity *c, int bx, int bz) {
    int p = bigo_city_district_period(), cx = (int)floorf((float)bx / (float)p), cz = (int)floorf((float)bz / (float)p), n = p * p, place = 0;
    unsigned mine = city_hash(c->seed, bx, bz, 0x9147u);
    for (int i = 0; i < n; i++) {        /* its place among the blocks of its patch */
        int x = cx * p + i % p, z = cz * p + i / p; unsigned h = city_hash(c->seed, x, z, 0x9147u);
        place += h < mine || (h == mine && (z < bz || (z == bz && x < bx)));
    }
    return bigo_block_plan(bigo_city_district_of(c, bx, bz), place, (int)(city_hash(c->seed, cx, cz, 0x9148u) % 100u));
}

/* ---- frames -------------------------------------------------------------------------------------------------------------- */
static const float RX[4] = { -1, 0, 1, 0 }, RZ[4] = { 0, -1, 0, 1 }, IX[4] = { 0, -1, 0, 1 }, IZ[4] = { 1, 0, -1, 0 };   /* to the right, and in */
void bigo_frame_at(const BigoFrame *f, float u, float v, float *x, float *z) { *x = f->ox + RX[f->face] * u + IX[f->face] * v; *z = f->oz + RZ[f->face] * u + IZ[f->face] * v; }
float bigo_frame_out(const BigoFrame *f) { static const float a[4] = { 180.0f, 90.0f, 0.0f, 270.0f }; return a[f->face]; }

static BigoFrame block_front(const BigoCity *c, int bx, int bz, int face) {
    float in = (float)bigo_city_sidewalk(), h = (float)c->block * 0.5f, x = (float)(bx * c->pitch) + (float)c->street * 0.5f + h, z = (float)(bz * c->pitch) + (float)c->street * 0.5f + h;
    BigoFrame f = { x - IX[face] * (h - in), 0.0f, z - IZ[face] * (h - in), face };
    return f;       /* (its oy: each thing on it is levelled for itself) */
}
/* the lie of the land at (u, v), before anything was built: what a house, a shop, a canopy is levelled to */
static float lie(const BigoCity *c, const BigoFrame *f, float u, float v) { float x, z; bigo_frame_at(f, u, v, &x, &z); return bigo_ground_shape(c, x, z); }
/* the same frame, on the ground as it is at (u, v) */
static BigoFrame down(const BigoCity *c, const BigoFrame *f, float u, float v) { BigoFrame o = *f; float x, z; bigo_frame_at(f, u, v, &x, &z); o.oy = bigo_city_ground_y(c, x, z); return o; }
static BigoFrame part_of(const BigoFrame *f, float u, float v) { BigoFrame o = *f; bigo_frame_at(f, u, v, &o.ox, &o.oz); return o; }

/* ---- houses ------------------------------------------------------------------------------------------------------------------ */
int bigo_houses_along(const BigoCity *c, int bx, int bz) {
    float p = (float)bigo_city_district_period(); int cx = (int)floorf((float)bx / p) * (int)p;
    if (bigo_highway(c, cx) || bigo_highway(c, cx + (int)p)) return bigo_block_plan_of(c, bx, bz) == BIGO_PLAN_HOUSES ? 0 : -1;      /* nobody's door is on the highway */
    return bigo_block_plan_of(c, bx, bz) == BIGO_PLAN_HOUSES ? (int)(city_hash(c->seed, (int)floorf((float)bx / p), (int)floorf((float)bz / p), 0x4005Du) & 1u) : -1;      /* one way for a whole patch: long streets of them */
}
int bigo_block_houses(const BigoCity *c, int bx, int bz, BigoHouse *out) {
    int along = bigo_houses_along(c, bx, bz);
    if (along < 0) return 0;
    unsigned hb = city_hash(c->seed, bx, bz, 0x4005Eu);
    int per = bigo_houses_row((int)((hb >> 3) % 100u)), n = 0;
    float size = (float)(c->block - 2 * bigo_city_sidewalk()), lw = size / (float)per;
    if (per > BIGO_HOUSES_MAX / 2) per = BIGO_HOUSES_MAX / 2;
    for (int row = 0; row < 2; row++) {
        BigoFrame f = block_front(c, bx, bz, along + 2 * row);
        for (int k = 0; k < per; k++) {
            BigoHouse *q = &out[n];
            unsigned h = city_hash(c->seed, bx * 8 + n, bz, 0x4005Fu);
            #define R(shift, m) (int)((h >> (shift)) % (unsigned)(m))
            memset(q, 0, sizeof *q);
            n++;
            q->h = h; q->at = part_of(&f, -size * 0.5f + lw * ((float)k + 0.5f), 0.0f); q->lot_w = lw; q->lot_d = (size - ALLEY) * 0.5f;
            int side = h & 1u ? 1 : -1, big = per == 3;
            q->w = big ? 31.0f + (float)R(1, 7) : 25.0f + (float)R(1, 4); q->d = 26.0f + (float)R(4, 6);
            q->v = 14.0f + (float)R(7, 5);
            q->storeys = bigo_house_storeys(R(9, 100)); q->eaves = q->storeys == 2 ? STOREY + 10.5f : STOREY + 0.8f;
            q->open = R(11, 100) < bigo_house_open_pct(); q->across = R(13, 100) < 42;
            q->ridge = q->eaves + 0.60f * ((q->across ? q->w : q->d) * 0.5f + 1.6f);
            q->siding = R(15, 9); q->roof = R(17, 5);
            q->garage = big && R(19, 100) < bigo_house_garage_pct() ? side : 0;
            if (q->garage) q->w = 27.0f + (float)R(1, 6);          /* (room between it and the next for the ground to change its mind) */
            q->gw = 13.0f; q->gd = 20.0f; q->gh = 10.4f;
            q->u = (float)side * (q->garage ? -q->gw * 0.5f : big ? -4.0f : -2.0f);
            q->gu = q->u + (float)side * (q->w * 0.5f + (q->garage ? q->gw * 0.5f : big ? 6.0f : 5.0f)); q->gv = q->v + 3.5f;      /* (no garage: where the car stands) */
            q->door = q->u - (float)side * q->w * 0.20f; q->porch = R(21, 100) < 68; q->fence_side = side;
            {   /* the street may come nearer half way along it: everything moves back as far as it comes */
                float x, z, most = 0; for (int e = -1; e <= 1; e++) { bigo_frame_at(&q->at, (float)e * lw * 0.5f, 0, &x, &z); float p = bigo_block_push(c, bx, bz, q->at.face, x, z); if (p > most) most = p; }
                q->v += most; q->gv += most;
                bigo_frame_at(&q->at, q->door, 0, &x, &z); q->edge = bigo_block_push(c, bx, bz, q->at.face, x, z); bigo_frame_at(&q->at, q->gu, 0, &x, &z); q->edge_g = bigo_block_push(c, bx, bz, q->at.face, x, z);
            }
            q->at.oy = lie(c, &q->at, q->door, q->v - 4.0f);
            #undef R
        }
    }
    return n;
}

/* a box in a frame: its middle at (u, v), its foot at y over the ground */
static void put(Emit *e, float reach, const BigoFrame *f, float u, float v, float y, float wu, float h, float wv, const float rgb[3], float k, int mat) {
    float x, z; bigo_frame_at(f, u, v, &x, &z);
    float w = f->face & 1 ? wv : wu, d = f->face & 1 ? wu : wv;
    if (reach > 0) city_detail(e, reach, x, f->oy + y + h * 0.5f, z, w, h, d, rgb[0] * k, rgb[1] * k, rgb[2] * k, mat, 0, 0.0f);
    else city_box(e, x, f->oy + y + h * 0.5f, z, w, h, d, rgb[0] * k, rgb[1] * k, rgb[2] * k, mat, 0, 0.0f);
}
/* a slope over u0..u1, v0..v1 that rises to the back (0), the front (1), the right (2) or the left (3) */
static void slope(Emit *e, const BigoFrame *f, float u0, float u1, float v0, float v1, float y, float rise, int to, const float rgb[3], int mat) {
    static const int back[4] = { 0, 3, 2, 1 }, right[4] = { 3, 2, 1, 0 };          /* world: 0 +z, 1 +x, 2 -z, 3 -x */
    int dir = to < 2 ? (back[f->face] + 2 * to) & 3 : (right[f->face] + 2 * (to - 2)) & 3;
    float x, z, across = to < 2 ? u1 - u0 : v1 - v0, up = to < 2 ? v1 - v0 : u1 - u0;
    bigo_frame_at(f, (u0 + u1) * 0.5f, (v0 + v1) * 0.5f, &x, &z);
    city_box(e, x, f->oy + y + rise * 0.5f, z, across, rise, up, rgb[0], rgb[1], rgb[2], mat, 1, (float)dir * 90.0f);
}
static void pm(int (*rule)(int, int), int i, float out[3]) { for (int k = 0; k < 3; k++) out[k] = (float)rule(i, k) * 0.001f; }

static void emit_house(Emit *e, int bx, int bz, int idx, const BigoHouse *q, int last) {
    static const float WHITE[3] = { 0.90f, 0.89f, 0.85f }, PLANK[3] = { 0.46f, 0.33f, 0.22f }, BRICK[3] = { 0.56f, 0.36f, 0.28f }, ROOM[3] = { 0.80f, 0.74f, 0.62f };
    const BigoFrame *f = &q->at;
    float side[3], roof[3], u0 = q->u - q->w * 0.5f, u1 = q->u + q->w * 0.5f, v0 = q->v, v1 = q->v + q->d, vm = (v0 + v1) * 0.5f, over = 1.6f, under = (float)bigo_plinth();
    pm(bigo_house_siding_pm, q->siding, side); pm(bigo_house_roof_pm, q->roof, roof);
    if (!q->open) put(e, 0, f, q->u, vm, -under, q->w, q->eaves + under, q->d, side, 1, e->mat_boards);
    else {
        put(e, 0, f, q->u, vm, -under, q->w, under + 0.1f, q->d, PLANK, 1.25f, e->mat_wood);                            /* floorboards, on what it stands on */
        float a = q->door - DOOR_W * 0.5f, b = q->door + DOOR_W * 0.5f, bd = q->u + (q->u - q->door), ba = bd - DOOR_W * 0.5f, bb = bd + DOOR_W * 0.5f;
        put(e, 0, f, (u0 + a) * 0.5f, v0 + WALL * 0.5f, 0, a - u0, STOREY, WALL, side, 1, e->mat_boards); put(e, 0, f, (b + u1) * 0.5f, v0 + WALL * 0.5f, 0, u1 - b, STOREY, WALL, side, 1, e->mat_boards);
        put(e, 0, f, q->door, v0 + WALL * 0.5f, DOOR_H, DOOR_W, STOREY - DOOR_H, WALL, side, 1, e->mat_boards);
        put(e, 0, f, (u0 + ba) * 0.5f, v1 - WALL * 0.5f, 0, ba - u0, STOREY, WALL, side, 1, e->mat_boards); put(e, 0, f, (bb + u1) * 0.5f, v1 - WALL * 0.5f, 0, u1 - bb, STOREY, WALL, side, 1, e->mat_boards);
        put(e, 0, f, bd, v1 - WALL * 0.5f, DOOR_H, DOOR_W, STOREY - DOOR_H, WALL, side, 1, e->mat_boards);
        put(e, 0, f, u0 + WALL * 0.5f, vm, 0, WALL, STOREY, q->d - 2 * WALL, side, 1, e->mat_boards); put(e, 0, f, u1 - WALL * 0.5f, vm, 0, WALL, STOREY, q->d - 2 * WALL, side, 1, e->mat_boards);
        put(e, 0, f, q->u, vm, STOREY, q->w, q->eaves - STOREY, q->d, side, 1, e->mat_boards);                     /* upstairs, or the loft: nobody goes there */
        /* a wall half way across, and what they left */
        float in = q->u + (q->door > q->u ? -1.0f : 1.0f) * q->w * 0.10f, t = q->door > q->u ? -1.0f : 1.0f;
        put(e, 100, f, in, v0 + q->d * 0.68f, 0, WALL, STOREY, q->d * 0.50f, ROOM, 1, e->mat_plaster);
        put(e, 95, f, in + t * (q->w * 0.24f), v0 + 5.5f, 0, 8.0f, 2.6f, 3.4f, BRICK, 0.8f, e->mat_wood);            /* a sofa */
        put(e, 95, f, in + t * (q->w * 0.24f), v0 + 13.0f, 0, 5.0f, 2.2f, 3.0f, PLANK, 1.2f, e->mat_wood);
        put(e, 95, f, q->door, v0 + q->d * 0.66f, 0, 6.0f, 2.9f, 4.0f, PLANK, 1, e->mat_wood);                        /* the kitchen table */
        float x, z;
        if ((int)((q->h >> 5) % 100u) < bigo_shop_loot_pct(0)) { bigo_frame_at(f, in + t * q->w * 0.26f, v1 - 7.0f, &x, &z); city_pickup(e->c, bx, bz, 40 + idx, x, f->oy + 1.0f, z, BIGO_PICKUP_CRATE); }
        if ((int)((q->h >> 9) % 100u) < bigo_shop_loot_pct(1)) { bigo_frame_at(f, q->door - t * 1.0f, v1 - 6.0f, &x, &z); city_pickup(e->c, bx, bz, 50 + idx, x, f->oy + 1.0f, z, BIGO_PICKUP_SHIELD); }
    }
    if (q->across) {
        float half = q->w * 0.5f + over, rise = q->ridge - q->eaves;
        slope(e, f, q->u - half, q->u, v0 - over, v1 + over, q->eaves, rise, 2, roof, e->mat_shingle); slope(e, f, q->u, q->u + half, v0 - over, v1 + over, q->eaves, rise, 3, roof, e->mat_shingle);
    } else {
        float rise = q->ridge - q->eaves;
        slope(e, f, u0 - over, u1 + over, v0 - over, vm, q->eaves, rise, 0, roof, e->mat_shingle); slope(e, f, u0 - over, u1 + over, vm, v1 + over, q->eaves, rise, 1, roof, e->mat_shingle);
    }
    if (q->garage) {
        put(e, 0, f, q->gu, q->gv + q->gd * 0.5f, -under, q->gw, q->gh + under, q->gd, side, 0.97f, e->mat_boards);
        put(e, 260, f, q->gu, q->gv + q->gd * 0.5f, q->gh, q->gw + 1.4f, 0.9f, q->gd + 1.4f, roof, 1, e->mat_shingle);
    }
    float cs = q->garage ? -(float)q->garage : (float)q->fence_side;
    put(e, 330, f, q->u + cs * (q->w * 0.5f - 4.0f), vm + 3.0f, q->eaves - 1.0f, 3.0f, q->ridge - q->eaves + 5.0f, 3.0f, BRICK, 1, e->mat_brick);      /* the chimney */
    if (q->porch) {
        float pw = q->w * 0.62f, pu = q->door + (q->u - q->door) * 0.5f;
        put(e, 180, f, pu, v0 - 3.4f, 9.9f, pw, 0.8f, 6.8f, roof, 1, e->mat_shingle);
        for (int k = -1; k <= 1; k += 2) put(e, 110, f, pu + (float)k * (pw * 0.5f - 0.6f), v0 - 6.2f, 0, 0.8f, 9.9f, 0.8f, WHITE, 1, e->mat_wood);
    }
    /* the yard: a fence between this one and the next, and along the alley, with a way through */
    float yard = vm, back = q->lot_d - 0.6f, fence = 5.4f, lw = q->lot_w * 0.5f;
    BigoCity *c = e->c; BigoFrame g;
    #define DOWN(U, V) (g = down(c, f, (U), (V)), &g)
    for (int k = 0; k < 2; k++) {        /* in two lengths down the slope */
        float half = (back - yard) * 0.5f, v = yard + half * ((float)k + 0.5f);
        put(e, 150, DOWN(lw - 0.3f, v), lw - 0.3f, v, -3.0f, 0.6f, fence + 3.0f, half, PLANK, 1, e->mat_wood);
        if (last) put(e, 150, DOWN(-lw + 0.3f, v), -lw + 0.3f, v, -3.0f, 0.6f, fence + 3.0f, half, PLANK, 1, e->mat_wood);
    }
    float gate = (float)q->fence_side * lw * 0.45f;
    put(e, 140, DOWN((-lw + gate - 4.0f) * 0.5f, back), (-lw + gate - 4.0f) * 0.5f, back, -4.0f, gate - 4.0f + lw, fence + 4.0f, 0.6f, PLANK, 0.95f, e->mat_wood);
    put(e, 140, DOWN((gate + 4.0f + lw) * 0.5f, back), (gate + 4.0f + lw) * 0.5f, back, -4.0f, lw - gate - 4.0f, fence + 4.0f, 0.6f, PLANK, 0.95f, e->mat_wood);
    static const float BARK[3] = { 0.40f, 0.28f, 0.18f };
    if ((int)((q->h >> 6) % 100u) < bigo_yard_tree_pct()) put(e, 0, DOWN(-(float)q->fence_side * (lw - 7.0f), 6.0f + fmaxf(q->edge, 0)), -(float)q->fence_side * (lw - 7.0f), 6.0f + fmaxf(q->edge, 0), 0, 1.5f, 8.0f + (float)(q->h % 5u), 1.5f, BARK, 1, e->mat_bark);
    if ((int)((q->h >> 14) % 100u) < bigo_yard_tree_pct()) put(e, 0, DOWN((float)q->fence_side * (lw - 9.0f) * -0.8f, q->lot_d - 13.0f), (float)q->fence_side * (lw - 9.0f) * -0.8f, q->lot_d - 13.0f, 0, 1.7f, 10.0f + (float)((q->h >> 4) % 5u), 1.7f, BARK, 1, e->mat_bark);
}

/* ---- petrol, and the supermarket ------------------------------------------------------------------------------------------------ */
int bigo_block_strip(const BigoCity *c, int bx, int bz, BigoStrip *s) {
    memset(s, 0, sizeof *s);
    s->plan = bigo_block_plan_of(c, bx, bz);
    if (s->plan != BIGO_PLAN_PETROL && s->plan != BIGO_PLAN_MARKET) return 0;
    s->h = city_hash(c->seed, bx, bz, 0x57819u);
    int face = (int)(s->h & 3u); if (bigo_highway(c, face == 1 ? bx + 1 : face == 3 ? bx : -1)) face ^= 2;       /* not onto the highway */
    s->at = block_front(c, bx, bz, face); s->size = (float)(c->block - 2 * bigo_city_sidewalk());
    #define SHOP(U, V, W, D, H, SIGN, BR, R_, G_, B_) do { BigoShop *q = &s->shop[s->shops++]; q->at = s->at; q->u = (U); q->v = (V); q->w = (W); q->d = (D); q->h = (H); q->sign = (SIGN); q->brick = (BR); q->r = (R_); q->g = (G_); q->b = (B_); q->h_ = s->h ^ (unsigned)s->shops * 40503u; q->at.oy = lie(c, &s->at, q->u, q->v); } while (0)
    #define BAY(U, V, BACK) do { if (s->bays < 40) { s->bay[s->bays].u = (U); s->bay[s->bays].v = (V); s->bay[s->bays].back = (BACK); s->bays++; } } while (0)
    if (s->plan == BIGO_PLAN_PETROL) {
        s->cu = -34.0f; s->cv = 38.0f; s->cw = 60.0f; s->cd = 36.0f; s->ch = 14.6f;
        for (int k = 0; k < 4; k++) { s->pu[k] = s->cu + (k & 1 ? 15.0f : -15.0f); s->pv[k] = s->cv + (k & 2 ? 8.0f : -8.0f); }
        s->pumps = 4; s->canopy_y = lie(c, &s->at, s->cu, s->cv);
        SHOP(-34.0f, 74.0f, 62.0f, 27.0f, 13.5f, BIGO_SIGN_PETROL, 0, 0.86f, 0.82f, 0.72f);
        SHOP(54.0f, 8.0f, 46.0f, 42.0f, 15.0f, BIGO_SIGN_PARTY, 1, 0.62f, 0.44f, 0.36f);
        s->row_u = 0; s->row_v = 134.0f; s->row_w = 160.0f; s->row_d = 28.0f; s->row_h = 14.5f; s->row_n = 5; s->row_y = lie(c, &s->at, 0, 134.0f);
        for (int k = 0; k < 9; k++) BAY(2.0f + 8.6f * (float)k, 122.0f, 0);
        for (int k = 0; k < 6; k++) BAY(26.0f + 8.6f * (float)k, 62.0f, 1);
    } else {
        SHOP(0.0f, 100.0f, 144.0f, 60.0f, 19.0f, BIGO_SIGN_FOOD, 0, 0.88f, 0.84f, 0.74f);
        static const float row[4] = { 16.0f, 30.0f, 58.0f, 72.0f };
        for (int r = 0; r < 4; r++) for (int k = 0; k < 10; k++) BAY(-68.0f + 8.6f * (float)k, row[r], r & 1);
    }
    #undef SHOP
    #undef BAY
    return 1;
}

/* the front is glass with a way in through the middle of it. near_: you might go in; else one box */
static void emit_shop(Emit *e, int bx, int bz, int idx, const BigoShop *q, int near_) {
    const BigoFrame *f = &q->at;
    const float wall[3] = { q->r, q->g, q->b }, dark[3] = { 0.34f, 0.35f, 0.38f }, pane[3] = { 0.55f, 0.72f, 0.80f }, tile[3] = { 0.70f, 0.68f, 0.62f }, metal[3] = { 0.62f, 0.64f, 0.66f };
    int mat = q->brick == 1 ? e->mat_brick : q->brick == 2 ? e->mat_rowbrick : q->brick == 3 ? e->mat_rowplain : e->mat_stucco;
    float u0 = q->u - q->w * 0.5f, u1 = q->u + q->w * 0.5f, v0 = q->v, v1 = q->v + q->d, vm = (v0 + v1) * 0.5f, T = 1.4f, way = 9.0f, glass = 9.6f;
    float under = (float)bigo_plinth();
    if (!near_) { put(e, 0, f, q->u, vm, -under, q->w, q->h + under, q->d, wall, 1, mat); return; }
    put(e, 0, f, q->u, vm, -under, q->w, under + 0.1f, q->d, tile, 0.85f, e->mat_pump);                                  /* the floor, and what it stands on */
    put(e, 0, f, q->u, v1 - T * 0.5f, 0, q->w, q->h, T, wall, 1, mat);
    put(e, 0, f, u0 + T * 0.5f, vm, 0, T, q->h, q->d - T, wall, 1, mat); put(e, 0, f, u1 - T * 0.5f, vm, 0, T, q->h, q->d - T, wall, 1, mat);
    put(e, 0, f, q->u, vm, q->h - 1.2f, q->w - 2 * T, 1.0f, q->d - T, dark, 1, e->mat_concrete);
    put(e, 0, f, q->u, v0 + T * 0.5f, glass, q->w - 2 * T, q->h - glass, T, wall, 0.97f, mat);
    float half = (q->w - 2 * T - way) * 0.5f;
    for (int k = -1; k <= 1; k += 2) {
        float mid = q->u + (float)k * (way + half) * 0.5f;
        put(e, 0, f, mid, v0 + T * 0.5f, 0, half, 1.6f, T, wall, 0.9f, mat);
        put(e, 0, f, mid, v0 + T * 0.5f, 1.6f, half, glass - 1.6f, 0.35f, pane, 1, e->mat_glass);
    }
    /* aisles, front to back; a counter by the door; cold cabinets along the back */
    int n = (int)((q->w - 12.0f) / 12.0f); float len = q->d - 22.0f;
    if (len > 8.0f) for (int k = 0; k < n && k < 11; k++) {
        float u = q->u + ((float)k - (float)(n - 1) * 0.5f) * 12.0f;
        put(e, 120, f, u, v0 + 14.0f + len * 0.5f, 0, 2.4f, 5.8f, len, k & 1 ? metal : tile, 0.9f, k & 1 ? e->mat_metal : e->mat_wood);
        if ((k % 3) == (int)(q->h_ % 3u)) {
            float x, z; bigo_frame_at(f, u + 6.0f, v0 + 14.0f + len * (0.3f + 0.4f * (float)((q->h_ >> k) & 1u)), &x, &z);
            unsigned r = city_hash(q->h_, k, idx, 0x100Du);
            if ((int)(r % 100u) < bigo_shop_loot_pct(0)) city_pickup(e->c, bx, bz, 60 + idx * 12 + k, x, f->oy + 1.0f, z, BIGO_PICKUP_CRATE);
            else if ((int)((r >> 8) % 100u) < bigo_shop_loot_pct(1) * 2) city_pickup(e->c, bx, bz, 60 + idx * 12 + k, x, f->oy + 1.0f, z, BIGO_PICKUP_SHIELD);
        }
    }
    put(e, 110, f, u0 + 7.5f, v0 + 6.0f, 0, 9.0f, 3.6f, 3.0f, wall, 0.6f, e->mat_wood);
    put(e, 120, f, q->u, v1 - T - 1.6f, 0, q->w - 14.0f, 7.4f, 2.8f, metal, 1.1f, e->mat_metal);
}

#undef DOWN
#define DOWN(U, V) (g = down(c, &s->at, (U), (V)), &g)
/* ---- rows of shops ------------------------------------------------------------------------------------------------------------- */
int bigo_block_rows(const BigoCity *c, int bx, int bz, BigoRowUnit *out) {
    if (bigo_block_plan_of(c, bx, bz) != BIGO_PLAN_ROWS) return 0;
    unsigned hb = city_hash(c->seed, bx, bz, 0x2085u); int n = 0, d = bigo_city_district_of(c, bx, bz);
    float size = (float)(c->block - 2 * bigo_city_sidewalk());
    for (int row = 0; row < 2; row++) {
        BigoFrame f = block_front(c, bx, bz, (bigo_highway(c, bx) || bigo_highway(c, bx + 1) ? 0 : (int)(hb & 1u)) + 2 * row);
        int units = bigo_rows_units((int)((hb >> (3 + 7 * row)) % 100u)), way_in = (int)((hb >> (17 + 4 * row)) % (unsigned)units);
        float w = size / (float)units, at = -size * 0.5f;
        for (int k = 0; k < units && n < BIGO_ROWS_MAX; k++) {
            unsigned h = city_hash(c->seed, bx * 16 + n, bz, 0x2086u); BigoRowUnit *q = &out[n++]; memset(q, 0, sizeof *q);
            float to = k + 1 == units ? size * 0.5f : -size * 0.5f + w * (float)(k + 1) + (float)((int)(h % 9u) - 4);
            q->h = h; q->open = k == way_in; q->storeys = bigo_row_storeys(d, (int)((h >> 5) % 100u)); q->brick = (int)((h >> 12) % 100u) < bigo_row_brick_pct();
            q->s.at = f; q->s.u = (at + to) * 0.5f; q->s.w = to - at; q->s.v = 2.0f; q->s.d = 50.0f; q->s.h = 13.0f; q->s.sign = BIGO_SIGN_ROW; q->s.h_ = h >> 3; q->s.brick = q->brick ? 2 : 3;
            q->H = q->s.h + BIGO_FLOOR * (float)(q->storeys - 1) + 2.0f; q->s.at.oy = lie(c, &f, q->s.u, 0.0f);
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
        if (near_ && q[k].open) { emit_shop(e, bx, bz, 2 + k, s, 1); put(e, 0, &s->at, s->u, s->v + s->d * 0.5f, s->h, s->w, q[k].H - s->h, s->d, wall, 1, mat); }
        else put(e, 0, &s->at, s->u, s->v + s->d * 0.5f, -under, s->w, q[k].H + under, s->d, wall, 1, mat);
        bigo_frame_at(&s->at, s->u, s->v + s->d * 0.5f, &x, &z);
        city_roof(c, x, s->at.oy + q[k].H, z, s->at.face & 1 ? s->d : s->w, s->at.face & 1 ? s->w : s->d, BIGO_ROOF_BRICK, q[k].h);
    }
    /* the yard behind them */
    const BigoFrame *f = &q[0].s.at;
    #define HERE(U, V) (g = down(c, f, (U), (V)), &g)
    for (int k = 0; k < 2; k++) { float u = k ? 58.0f : -40.0f, v = k ? 58.0f : 106.0f; put(e, 130, HERE(u, v), u, v, 0, 8.0f, 4.8f, 5.0f, GREEN, 1, e->mat_pump); }
    put(e, 0, HERE(-70.0f, 82.0f), -70.0f, 82.0f, 0, 1.6f, 11.0f, 1.6f, BARK, 1, e->mat_bark);
    #undef HERE
}

static void emit_strip(Emit *e, int bx, int bz, const BigoStrip *s, int near_) {
    static const float WHITE[3] = { 0.92f, 0.91f, 0.87f }, RED[3] = { 0.78f, 0.20f, 0.14f }, BURNT[3] = { 0.08f, 0.07f, 0.07f }, GREEN[3] = { 0.16f, 0.34f, 0.24f }, YELLOW[3] = { 0.90f, 0.72f, 0.12f }, BARK[3] = { 0.40f, 0.28f, 0.18f }, SHOPS[3] = { 0.80f, 0.74f, 0.62f }, STEEL[3] = { 0.60f, 0.62f, 0.64f };
    BigoFrame under_canopy = s->at, back = s->at, g; const BigoFrame *f = &under_canopy; BigoCity *c = e->c; float x, z;
    under_canopy.oy = s->canopy_y; back.oy = s->row_y;
    if (s->plan == BIGO_PLAN_PETROL) {
        put(e, 0, f, s->cu, s->cv, s->ch, s->cw, 2.6f, s->cd, WHITE, 1, e->mat_stucco);
        for (int k = 0; k < 4; k++) put(e, 0, f, s->cu + (k & 1 ? 1.0f : -1.0f) * (s->cw * 0.5f - 6.0f), s->cv + (k & 2 ? 1.0f : -1.0f) * 1.0f * (s->cd * 0.5f - 18.0f + 9.0f), 0, 1.8f, s->ch, 1.8f, WHITE, 0.9f, e->mat_stucco);
        for (int k = 0; k < s->pumps; k++) {
            bigo_frame_at(f, s->pu[k], s->pv[k], &x, &z);
            int gone = 0;
            if (c->pump_count < BIGO_CITY_PUMPS_MAX) {
                BigoPump *p = &c->pumps[c->pump_count++];
                p->id = city_hash(c->seed, bx, bz, 0xF0E1u + (unsigned)k); p->x = x; p->y = f->oy; p->z = z; gone = p->gone = bigo_city_was_taken(c, p->id);
            }
            if (gone) put(e, 0, f, s->pu[k], s->pv[k], 0, 2.2f, 1.1f, 1.6f, BURNT, 1, e->mat_pump); else put(e, 0, f, s->pu[k], s->pv[k], 0, 2.6f, 5.6f, 1.8f, k & 1 ? RED : WHITE, 1, e->mat_pump);
            for (int b = -1; b <= 1; b += 2) put(e, 100, f, s->pu[k] + (float)b * 4.4f, s->pv[k], 0, 0.8f, 3.2f, 0.8f, YELLOW, 1, e->mat_pump);
        }
        put(e, 0, &back, s->row_u, s->row_v + s->row_d * 0.5f, -(float)bigo_plinth(), s->row_w, s->row_h + (float)bigo_plinth(), s->row_d, SHOPS, 1, e->mat_stucco);
        put(e, 200, &back, s->row_u, s->row_v - 2.6f, 10.2f, s->row_w, 0.6f, 5.2f, RED, 0.9f, e->mat_pump);                       /* one awning for all of them */
        put(e, 130, DOWN(76.0f, 100.0f), 76.0f, 100.0f, 0, 5.0f, 4.8f, 8.0f, GREEN, 1, e->mat_pump); put(e, 130, DOWN(76.0f, 90.0f), 76.0f, 90.0f, 0, 5.0f, 4.8f, 8.0f, GREEN, 0.9f, e->mat_pump);
        put(e, 105, DOWN(54.0f - 17.0f, 6.0f), 54.0f - 17.0f, 6.0f, 0, 6.0f, 4.6f, 3.0f, STEEL, 1.3f, e->mat_metal);                                    /* ice, by the door of the party shop */
        put(e, 0, DOWN(-78.0f, 5.0f), -78.0f, 5.0f, 0, 1.6f, 10.0f, 1.6f, BARK, 1, e->mat_bark); put(e, 0, DOWN(-78.0f, 66.0f), -78.0f, 66.0f, 0, 1.6f, 11.0f, 1.6f, BARK, 1, e->mat_bark);
    } else {
        for (int k = 0; k < 3; k++) put(e, 0, DOWN(34.0f + 20.0f * (float)k, 24.0f + 22.0f * (float)(k & 1)), 34.0f + 20.0f * (float)k, 24.0f + 22.0f * (float)(k & 1), 0, 1.6f, 9.0f + (float)k, 1.6f, BARK, 1, e->mat_bark);
        put(e, 110, DOWN(38.0f, 72.0f), 38.0f, 72.0f, 0, 0.5f, 3.2f, 18.0f, STEEL, 1, e->mat_metal); put(e, 110, DOWN(46.0f, 72.0f), 46.0f, 72.0f, 0, 0.5f, 3.2f, 18.0f, STEEL, 1, e->mat_metal);     /* where the trolleys go */
        put(e, 130, DOWN(77.0f, 88.0f), 77.0f, 88.0f, 0, 5.0f, 4.8f, 8.0f, GREEN, 1, e->mat_pump);
        for (int k = 0; k < 4; k++) put(e, 100, DOWN(-12.0f + 8.0f * (float)k, 95.0f), -12.0f + 8.0f * (float)k, 95.0f, 0, 0.9f, 3.4f, 0.9f, YELLOW, 1, e->mat_pump);
    }
    for (int k = 0; k < s->shops; k++) emit_shop(e, bx, bz, k, &s->shop[k], near_);
}

void bigo_emit_lots(Emit *e, int bx, int bz) {
    /* full or shut by the block, not by the unit: a block beside yours is never closer than a street and the next one never nearer than
       a whole block, so nothing opens in front of you */
    int near_ = abs(bx - e->c->cbx) <= 1 && abs(bz - e->c->cbz) <= 1;
    BigoHouse q[BIGO_HOUSES_MAX]; BigoStrip s;
    int n = bigo_block_houses(e->c, bx, bz, q);
    for (int k = 0; k < n; k++) { if (!near_) q[k].open = 0; emit_house(e, bx, bz, k, &q[k], k == 0 || k == n / 2); }
    BigoRowUnit r[BIGO_ROWS_MAX]; int m = n ? 0 : bigo_block_rows(e->c, bx, bz, r);
    if (m) emit_rows(e, bx, bz, r, m, near_);
    else if (!n && bigo_block_strip(e->c, bx, bz, &s)) emit_strip(e, bx, bz, &s, near_);
}

/* ---- cars that are not in the street ------------------------------------------------------------------------------------------------- */
int bigo_city_car_spots(const BigoCity *c, int bx, int bz, BigoCarSpot *out, int max) {
    int n = 0, plan = bigo_block_plan_of(c, bx, bz), pct = bigo_lot_car_pct(plan);
    #define SPOT(F, U, V, BACK, I) do { unsigned h_ = city_hash(c->seed, bx * 64 + (I), bz, 0xCA4u); if (n < max && (int)(h_ % 100u) < pct) { \
        BigoCarSpot *p = &out[n++]; float x_, z_; bigo_frame_at((F), (U), (V), &x_, &z_); p->x = x_; p->y = bigo_city_ground_y(c, x_, z_); p->z = z_; \
        float s_ = (BACK) ? -1.0f : 1.0f; p->yaw = atan2f(-IX[(F)->face] * s_, -IZ[(F)->face] * s_) * 57.29578f; \
        p->key = 0xC0000000u | ((unsigned)(bx + 512) & 1023u) << 16 | ((unsigned)(bz + 512) & 1023u) << 6 | (unsigned)(I); p->h = h_ >> 8; p->kind = bigo_lot_car_kind(plan, (int)((h_ >> 12) % 100u)); } } while (0)
    if (plan == BIGO_PLAN_HOUSES) {
        BigoHouse q[BIGO_HOUSES_MAX]; int k = bigo_block_houses(c, bx, bz, q);
        for (int i = 0; i < k; i++) SPOT(&q[i].at, q[i].gu, q[i].gv - (q[i].garage ? 8.0f : -4.0f), (q[i].h >> 20) & 1u, i);
    } else if (plan == BIGO_PLAN_ROWS) {      /* in the yard, against the backs of them */
        BigoRowUnit r[BIGO_ROWS_MAX]; if (bigo_block_rows(c, bx, bz, r)) for (int i = 0; i < 8; i++) SPOT(&r[0].s.at, -48.0f + 9.0f * (float)i + (i > 3 ? 24.0f : 0.0f), 66.0f, i & 1, i);
    } else {
        BigoStrip s;
        if (bigo_block_strip(c, bx, bz, &s)) for (int i = 0; i < s.bays && i < 63; i += 1 + (int)(city_hash(s.h, i, 0, 5u) % 6u)) SPOT(&s.at, s.bay[i].u, s.bay[i].v, s.bay[i].back, i);
    }
    #undef SPOT
    return n;
}
