/* bigo_hoods.c -- see bigo_hoods.h. */
#include "bigo_hoods.h"
#include "bigo_ground.h"
#include "bigo_city_emit.h"

#include <math.h>
#include <string.h>

int bigo_row_wall_pm(int, int); int bigo_row_brick_pct(void); int bigo_plinth(void);

static void paint(BigoMass *q, unsigned h) {      /* bare brick, or a colour */
    int p = (int)((h >> 9) % 6u); q->brick = (int)(h % 100u) < bigo_row_brick_pct();
    q->r = q->brick ? 0.60f : (float)bigo_row_wall_pm(p, 0) * 0.001f; q->g = q->brick ? 0.42f : (float)bigo_row_wall_pm(p, 1) * 0.001f; q->b = q->brick ? 0.36f : (float)bigo_row_wall_pm(p, 2) * 0.001f;
}
int bigo_block_masses(const BigoCity *c, int bx, int bz, BigoMass *out) {
    int plan = bigo_block_plan_of(c, bx, bz), n = 0; unsigned hb = city_hash(c->seed, bx, bz, 0x400D5u); float su, sv;
    #define NEW(WHAT, F, U, V, W_, D_, H_) (memset(&out[n], 0, sizeof out[n]), out[n].what = (WHAT), out[n].at = (F), out[n].u = (U), out[n].v = (V), out[n].w = (W_), out[n].d = (D_), out[n].h = (H_), out[n].n = city_hash(c->seed, bx * 32 + n, bz, 0x400D6u), out[n].door = (U), &out[n++])
    if (plan == BIGO_PLAN_ROWHOUSES || plan == BIGO_PLAN_TRAILERS) {
        int along = bigo_highway(c, bx) || bigo_highway(c, bx + 1) ? 0 : bigo_street_first(c, bx, bz, (int)(hb & 1u)), row_colour = (int)((hb >> 4) & 1u);
        for (int row = 0; row < 2; row++) {
            BigoFrame f = bigo_block_front(c, bx, bz, along + 2 * row, &su, &sv);
            int per = (int)(su / (plan == BIGO_PLAN_TRAILERS ? 27.0f : 21.0f)); float w = su / (float)per; if (per > 9) per = 9;
            unsigned same = city_hash(c->seed, bx, bz, 0x400D7u + (unsigned)row); int floors = 3 + (int)((same >> 5) % 100u < 22u) - (int)((same >> 5) % 100u > 80u);
            for (int k = 0; k < per; k++) {
                float u = -su * 0.5f + w * ((float)k + 0.5f);
                if (plan == BIGO_PLAN_TRAILERS) {
                    unsigned h = city_hash(c->seed, bx * 32 + n, bz + 500, 0x400D8u); if (h % 100u < 18u) continue;      /* somebody has moved on */
                    int wide = (h >> 7) % 100u < 24u; BigoMass *q = NEW(BIGO_MASS_TRAILER, f, u + (wide ? 0.0f : (float)((int)(h >> 14 & 63u) % 5 - 2)), 9.0f + (float)((h >> 17) % 7u), wide ? 17.0f : 13.0f, 36.0f + (float)((h >> 20) % 6u), 10.0f);
                    q->storeys = 1; q->first = wide; q->door = q->v + q->d * 0.36f; q->at.oy = lots_lie(c, &f, q->u, q->v + q->d * 0.5f);
                    static const float SKIN[6][3] = { { 0.90f, 0.89f, 0.85f }, { 0.86f, 0.80f, 0.66f }, { 0.70f, 0.80f, 0.78f }, { 0.78f, 0.80f, 0.82f }, { 0.86f, 0.72f, 0.62f }, { 0.74f, 0.76f, 0.62f } };
                    const float *s = SKIN[(h >> 23) % 6u]; q->r = s[0]; q->g = s[1]; q->b = s[2];
                    continue;
                }
                BigoMass *q = NEW(BIGO_MASS_ROWHOUSE, f, u, 7.0f, w, 36.0f, 0); q->storeys = floors + ((q->n >> 21) % 100u < 12u); q->h = BIGO_STOOP + BIGO_FLOOR * (float)q->storeys + 2.0f;
                paint(q, row_colour ? same : q->n); if (row_colour) q->brick = 1, q->r = 0.60f, q->g = 0.42f, q->b = 0.36f;
                q->first = k == 0; q->last = k + 1 == per; q->door = u + (((q->n >> 3) & 1u) ? 0.27f : -0.27f) * w; q->at.oy = lots_lie(c, &f, u, 3.0f);
            }
        }
    } else if (plan == BIGO_PLAN_FLATS) {
        BigoFrame f = bigo_block_front(c, bx, bz, bigo_block_face(c, bx, bz, hb), &su, &sv); int kind = (int)((hb >> 6) % 3u), steep = 0, floors = 4 + (int)((hb >> 9) % 3u); float y = lots_lie(c, &f, 0, sv * 0.5f), H = BIGO_FLOOR * (float)floors + 2.0f;
        {   float a = lots_lie(c, &f, 0, 0), b = lots_lie(c, &f, 0, sv), l = lots_lie(c, &f, -su * 0.5f, sv * 0.5f), r = lots_lie(c, &f, su * 0.5f, sv * 0.5f); steep = fabsf(a - b) > 11.0f || fabsf(l - r) > 11.0f; if (steep) kind = 2; }      /* on a slope each stands on a step of its own */
        if (kind == 0) {             /* round three sides of a court */
            NEW(BIGO_MASS_FLATS, f, 0, sv - 42.0f, su, 40.0f, H); NEW(BIGO_MASS_FLATS, f, -su * 0.5f + 19.0f, 3.0f, 38.0f, sv - 45.0f, H); NEW(BIGO_MASS_FLATS, f, su * 0.5f - 19.0f, 3.0f, 38.0f, sv - 45.0f, H);
        } else if (kind == 1) {      /* two long ones, a lawn between them */
            NEW(BIGO_MASS_FLATS, f, -su * 0.5f + 23.0f, 6.0f, 44.0f, sv - 12.0f, H); NEW(BIGO_MASS_FLATS, f, su * 0.5f - 23.0f, 6.0f, 44.0f, sv - 12.0f, H + BIGO_FLOOR);
        } else for (int k = 0; k < 4; k++)      /* four, each on its own */
            NEW(BIGO_MASS_FLATS, f, (k & 1 ? 1.0f : -1.0f) * (su * 0.25f + 6.0f), k & 2 ? sv - 58.0f : 8.0f, su * 0.5f - 26.0f, 50.0f, H + (float)((hb >> (12 + k)) & 1u) * BIGO_FLOOR);
        for (int k = 0; k < n; k++) { paint(&out[k], hb >> 3); out[k].at.oy = steep ? lots_lie(c, &f, out[k].u, out[k].v + out[k].d * 0.5f) : y; out[k].storeys = (int)((out[k].h - 2.0f) / BIGO_FLOOR); }
    } else if (plan == BIGO_PLAN_STORAGE) {
        BigoFrame f = bigo_block_front(c, bx, bz, bigo_block_face(c, bx, bz, hb), &su, &sv); int rows = (int)((sv - 34.0f) / 37.0f);
        for (int k = 0; k < rows && k < 5; k++) { BigoMass *q = NEW(BIGO_MASS_STORAGE, f, 0, 34.0f + 37.0f * (float)k, su - 34.0f, 20.0f, 11.5f); q->at.oy = lots_lie(c, &f, 0, q->v + 10.0f); q->r = 0.80f; q->g = 0.78f; q->b = 0.72f; }
        BigoMass *q = NEW(BIGO_MASS_OFFICE, f, -su * 0.5f + 18.0f, 4.0f, 30.0f, 18.0f, 12.0f); q->at.oy = lots_lie(c, &f, q->u, q->v); q->r = 0.86f; q->g = 0.82f; q->b = 0.74f;
    } else if (plan == BIGO_PLAN_MOTEL) {
        BigoFrame f = bigo_block_front(c, bx, bz, bigo_block_face(c, bx, bz, hb), &su, &sv); float y = lots_lie(c, &f, 0, sv * 0.5f); int flip = (hb >> 5) & 1u ? 1 : -1; static const float WALL[4][3] = { { 0.93f, 0.86f, 0.72f }, { 0.86f, 0.62f, 0.52f }, { 0.60f, 0.78f, 0.76f }, { 0.90f, 0.72f, 0.74f } }; const float *w = WALL[(hb >> 8) & 3u];
        NEW(BIGO_MASS_MOTEL, f, 0, sv - 32.0f, su, 28.0f, 2.0f * BIGO_GALLERY + 1.5f);
        BigoFrame g = f; g.face = (f.face + (flip > 0 ? 1 : 3)) & 3; bigo_frame_at(&f, (float)flip * su * 0.5f, 0, &g.ox, &g.oz);      /* the other wing looks across the yard; its frame starts at the block's front corner */
        BigoMass *q = NEW(BIGO_MASS_MOTEL, g, 0, 0, sv - 74.0f, 28.0f, 2.0f * BIGO_GALLERY + 1.5f); q->u = (float)flip * -((sv - 74.0f) * 0.5f + 40.0f); q->v = -28.0f; q->door = q->u;
        NEW(BIGO_MASS_POOL, f, (float)flip * -su * 0.14f, sv * 0.40f, 40.0f, 22.0f, 0);
        NEW(BIGO_MASS_OFFICE, f, (float)flip * -(su * 0.5f - 20.0f), 5.0f, 34.0f, 22.0f, 13.0f);
        for (int k = 0; k < n; k++) { out[k].at.oy = y; out[k].storeys = 2; out[k].r = w[0]; out[k].g = w[1]; out[k].b = w[2]; }
    } else if (plan == BIGO_PLAN_GREEN) {
        BigoFrame f = bigo_block_front(c, bx, bz, bigo_block_face(c, bx, bz, hb), &su, &sv);
        if ((hb >> 6) % 100u < 55u) { BigoMass *q = NEW(BIGO_MASS_KIOSK, f, 0, sv * 0.5f - 12.0f, 24.0f, 24.0f, 14.0f); q->at.oy = lots_lie(c, &f, 0, sv * 0.5f); }
    }
    #undef NEW
    return n;
}

/* ---- the landmark ---------------------------------------------------------------------------------------------------------------------- */
int bigo_kind_icon(int, int);
int bigo_city_icon(const BigoCity *c, int *bx, int *bz) {
    static struct { unsigned key; int ok, icon, bx, bz; } kept;
    if (!kept.ok || kept.key != c->key) {
        static const signed char at[8][2] = { { 1, 2 }, { 2, -2 }, { -3, 1 }, { -2, -4 }, { 2, 1 }, { -3, -2 }, { 1, -3 }, { -2, 2 } };
        unsigned h = city_hash(c->seed, 17, 19, 0x1C07u); kept.key = c->key; kept.ok = 1; kept.icon = c->kind ? bigo_kind_icon(c->kind, (int)(h % 100u)) : 0; kept.bx = kept.bz = 1 << 20;
        for (int k = 0; k < 8 && kept.icon && kept.bx == 1 << 20; k++) {      /* not in BIG RIG's car park, and not on the highway */
            int x = at[(h / 128u + (unsigned)k) & 7u][0], z = at[(h / 128u + (unsigned)k) & 7u][1];
            if (bigo_city_district_of(c, x, z) != BIGO_DISTRICT_PARK && bigo_city_district_of(c, x, z) != BIGO_DISTRICT_CAMPUS && bigo_city_district_of(c, x, z) != BIGO_DISTRICT_HARBOR && !bigo_highway(c, x) && !bigo_highway(c, x + 1)) { kept.bx = x; kept.bz = z; }
        }
        if (kept.bx == 1 << 20) kept.icon = 0;
    }
    *bx = kept.bx; *bz = kept.bz; return kept.icon;
}
int bigo_icon_at(const BigoCity *c, float *x, float *y, float *z) {
    int bx, bz, icon = bigo_city_icon(c, &bx, &bz); float r[4]; if (!icon) return 0;
    bigo_block_rect(c, bx, bz, 1, r); *x = (r[0] + r[2]) * 0.5f; *z = (r[1] + r[3]) * 0.5f; *y = bigo_ground_shape(c, *x, *z); return icon;
}
int bigo_icon_parts(int icon, const BigoIconPart **out) {
    #define STONE_ 0.80f, 0.76f, 0.66f
    static const BigoIconPart clock_[] = { { 0, 0, -12, 38, 22, 38, STONE_, 1 }, { 0, 0, 10, 26, 98, 26, 0.60f, 0.42f, 0.36f, 0 }, { 0, 0, 108, 31, 26, 31, STONE_, 1 }, { 0, 0, 134, 22, 6, 22, STONE_, 1 } };
    static const BigoIconPart water[] = { { -17, -17, -6, 2.4f, 78, 2.4f, 0.70f, 0.72f, 0.72f, 3 }, { 17, -17, -6, 2.4f, 78, 2.4f, 0.70f, 0.72f, 0.72f, 3 }, { -17, 17, -6, 2.4f, 78, 2.4f, 0.70f, 0.72f, 0.72f, 3 }, { 17, 17, -6, 2.4f, 78, 2.4f, 0.70f, 0.72f, 0.72f, 3 }, { 0, 0, -6, 4.5f, 76, 4.5f, 0.70f, 0.72f, 0.72f, 3 }, { 0, 0, 70, 44, 1.6f, 44, 0.62f, 0.64f, 0.66f, 3 }, { 40, 36, -4, 18, 16, 14, 0.60f, 0.42f, 0.36f, 0 } };
    static const BigoIconPart mast[] = { { 0, 0, -4, 4.6f, 152, 4.6f, 0.86f, 0.84f, 0.82f, 3 }, { 24, 20, -6, 24, 18, 18, 0.72f, 0.70f, 0.64f, 1 }, { 0, 0, -6, 16, 8, 16, 0.56f, 0.56f, 0.56f, 4 } };
    static const BigoIconPart ring[] = { { -14, 0, -8, 22, 13, 22, STONE_, 4 }, { 14, 0, -8, 22, 13, 22, STONE_, 4 }, { 0, 0, -8, 40, 14, 16, STONE_, 4 }, { 0, 0, 4, 46, 8, 11, 0.86f, 0.24f, 0.18f, 3 }, { -38, 0, 11, 32, 11, 11, 0.86f, 0.24f, 0.18f, 3 }, { 38, 0, 11, 32, 11, 11, 0.86f, 0.24f, 0.18f, 3 }, { -78, 0, 56, 10, 60, 11, 0.86f, 0.24f, 0.18f, 3 }, { 78, 0, 56, 10, 60, 11, 0.86f, 0.24f, 0.18f, 3 } };
    static const BigoIconPart stacks[] = { { 0, 14, -12, 124, 50, 56, 0.60f, 0.42f, 0.36f, 0 }, { 0, -34, -12, 84, 28, 34, 0.46f, 0.48f, 0.50f, 1 }, { -40, 22, 30, 11, 124, 11, 0.62f, 0.40f, 0.32f, 1 }, { 0, 22, 30, 11, 124, 11, 0.62f, 0.40f, 0.32f, 1 }, { 40, 22, 30, 11, 124, 11, 0.62f, 0.40f, 0.32f, 1 } };
    static const BigoIconPart glass[] = { { -26, -44, 0, 36, 20, 1.6f, 0.55f, 0.76f, 0.72f, 2 }, { 26, -44, 0, 36, 20, 1.6f, 0.55f, 0.76f, 0.72f, 2 }, { -26, 44, 0, 36, 20, 1.6f, 0.55f, 0.76f, 0.72f, 2 }, { 26, 44, 0, 36, 20, 1.6f, 0.55f, 0.76f, 0.72f, 2 }, { -44, -26, 0, 1.6f, 20, 36, 0.55f, 0.76f, 0.72f, 2 }, { -44, 26, 0, 1.6f, 20, 36, 0.55f, 0.76f, 0.72f, 2 }, { 44, -26, 0, 1.6f, 20, 36, 0.55f, 0.76f, 0.72f, 2 }, { 44, 26, 0, 1.6f, 20, 36, 0.55f, 0.76f, 0.72f, 2 },
        { 0, -44, 13, 16, 7, 1.6f, 0.90f, 0.90f, 0.86f, 4 }, { 0, 44, 13, 16, 7, 1.6f, 0.90f, 0.90f, 0.86f, 4 }, { -44, 0, 13, 1.6f, 7, 16, 0.90f, 0.90f, 0.86f, 4 }, { 44, 0, 13, 1.6f, 7, 16, 0.90f, 0.90f, 0.86f, 4 } };
    static const BigoIconPart wheel[] = { { -11, 0, -6, 6, 70, 10, 0.88f, 0.86f, 0.82f, 3 }, { 11, 0, -6, 6, 70, 10, 0.88f, 0.86f, 0.82f, 3 }, { 0, -34, -6, 30, 18, 12, 0.76f, 0.22f, 0.34f, 1 }, { -11, 0, -6, 14, 8, 40, 0.60f, 0.58f, 0.56f, 4 }, { 11, 0, -6, 14, 8, 40, 0.60f, 0.58f, 0.56f, 4 } };
    static const BigoIconPart spire[] = { { 0, 0, -12, 116, 56, 104, STONE_, 1 }, { 0, 0, 44, 84, 60, 76, STONE_, 1 }, { 0, 0, 104, 60, 72, 56, STONE_, 1 }, { 0, 0, 176, 40, 44, 38, STONE_, 1 }, { 0, 0, 220, 24, 22, 22, STONE_, 1 } };
    #undef STONE_
    #define OUT(A) do { *out = (A); return (int)(sizeof (A) / sizeof (A)[0]); } while (0)
    switch (icon) { case BIGO_ICON_CLOCK: OUT(clock_); case BIGO_ICON_WATER: OUT(water); case BIGO_ICON_MAST: OUT(mast); case BIGO_ICON_RING: OUT(ring); case BIGO_ICON_STACKS: OUT(stacks); case BIGO_ICON_GLASS: OUT(glass); case BIGO_ICON_WHEEL: OUT(wheel); case BIGO_ICON_SPIRE: OUT(spire); default: *out = NULL; return 0; }
    #undef OUT
}
static void emit_icon(Emit *e, int bx, int bz) {
    static const float BARK[3] = { 0.40f, 0.28f, 0.18f }; BigoCity *c = e->c; float x, y, z; int icon = bigo_icon_at(c, &x, &y, &z); const BigoIconPart *p; int n = bigo_icon_parts(icon, &p);
    const int mats[5] = { e->mat_rowbrick, e->mat_rowplain, e->mat_glass, e->mat_metal, e->mat_deck };
    for (int k = 0; k < n; k++) city_box(e, x + p[k].x, y + p[k].y + p[k].h * 0.5f, z + p[k].z, p[k].w, p[k].h, p[k].d, p[k].r, p[k].g, p[k].b, mats[p[k].mat], 0, 0.0f);
    for (int k = 0; k < 8; k++) {      /* a square round it, with trees; under glass, inside */
        float a = icon == BIGO_ICON_GLASS ? 27.0f : 66.0f, tx = x + (k < 3 ? -a : k < 5 ? 0 : a), tz = z + (k == 0 || k == 3 || k == 5 ? -a : k == 1 || k == 6 ? 0 : a); if (icon == BIGO_ICON_GLASS && (k == 1 || k == 3 || k == 4 || k == 6)) continue;
        if (icon == BIGO_ICON_SPIRE || (icon == BIGO_ICON_STACKS && fabsf(tz - z) < 60.0f)) continue;
        city_box(e, tx, bigo_city_ground_y(c, tx, tz) + 5.0f, tz, 1.6f, 10.0f, 1.6f, BARK[0], BARK[1], BARK[2], e->mat_bark, 0, 0.0f);
    }
    float sx = icon == BIGO_ICON_GLASS ? 0.0f : 0.0f, sz = icon == BIGO_ICON_GLASS ? 0.0f : icon == BIGO_ICON_SPIRE ? -60.0f : icon == BIGO_ICON_STACKS ? -62.0f : -52.0f;      /* and a shrine, for whoever comes to look */
    city_pickup(c, bx, bz, 98, x + sx, bigo_city_ground_y(c, x + sx, z + sz) + 1.0f, z + sz, BIGO_PICKUP_SHRINE);
}

static void loot(Emit *e, int bx, int bz, int k, const BigoFrame *f, float u, float v, int kind) {
    float x, z; bigo_frame_at(f, u, v, &x, &z); city_pickup(e->c, bx, bz, 20 + k, x, bigo_city_ground_y(e->c, x, z) + 1.0f, z, kind);
}
#define GROUND(F, U, V) (g = lots_down(c, (F), (U), (V)), &g)
void bigo_emit_hood(Emit *e, int bx, int bz, int near_) {
    if (bigo_block_plan_of(e->c, bx, bz) == BIGO_PLAN_ICON) { emit_icon(e, bx, bz); return; }
    static const float BARK[3] = { 0.40f, 0.28f, 0.18f }, STONE[3] = { 0.66f, 0.62f, 0.56f }, PLANK[3] = { 0.46f, 0.33f, 0.22f }, WHITE[3] = { 0.90f, 0.89f, 0.85f }, STEEL[3] = { 0.52f, 0.54f, 0.56f }, SKIRT[3] = { 0.42f, 0.42f, 0.42f };
    BigoCity *c = e->c; BigoFrame g; BigoMass m[BIGO_MASSES_MAX]; int plan = bigo_block_plan_of(c, bx, bz), n = bigo_block_masses(c, bx, bz, m); float under = (float)bigo_plinth(), su, sv, x, z; unsigned hb = city_hash(c->seed, bx, bz, 0x400D9u);
    for (int k = 0; k < n; k++) {
        const BigoMass *q = &m[k]; const BigoFrame *f = &q->at; const float rgb[3] = { q->r, q->g, q->b }; float mid = q->v + q->d * 0.5f; int mat = q->brick ? e->mat_rowbrick : e->mat_rowplain;
        switch (q->what) {
        case BIGO_MASS_ROWHOUSE:
            lots_put(e, 0, f, q->u, mid, -under, q->w, q->h + under, q->d, rgb, 1, mat);
            lots_slope(e, 135, f, q->door - 2.6f, q->door + 2.6f, 0.6f, 5.0f, 0, BIGO_STOOP, 0, STONE, e->mat_concrete);                /* the stoop */
            lots_put(e, 135, f, q->door, 6.0f, 0, 5.2f, BIGO_STOOP, 2.0f, STONE, 1, e->mat_concrete);
            if (!q->last) lots_put(e, 120, GROUND(f, q->u + q->w * 0.5f, 54.0f), q->u + q->w * 0.5f, 54.0f, -3.0f, 0.5f, 8.2f, 18.0f, PLANK, 1, e->mat_wood);
            break;
        case BIGO_MASS_FLATS: {
            lots_put(e, 0, f, q->u, mid, -under, q->w, q->h + under, q->d, rgb, 1, mat);
            bigo_frame_at(f, q->u, mid, &x, &z); city_roof(c, x, f->oy + q->h, z, f->face & 1 ? q->d : q->w, f->face & 1 ? q->w : q->d, BIGO_ROOF_BRICK, q->n);
            break; }
        case BIGO_MASS_TRAILER:
            lots_put(e, 0, f, q->u, mid, 1.6f, q->w, q->h - 1.6f, q->d, rgb, 1, e->mat_stucco); lots_put(e, 0, f, q->u, mid, -4.0f, q->w - 0.8f, 5.6f, q->d - 0.8f, SKIRT, 1, e->mat_pump);
            lots_put(e, 120, f, q->u + q->w * 0.5f + 4.0f, q->door, 8.6f, 8.0f, 0.3f, 14.0f, STEEL, 1.2f, e->mat_pump);                    /* an awning along its side */
            for (int s = -1; s <= 1; s += 2) lots_put(e, 100, f, q->u + q->w * 0.5f + 7.7f, q->door + 6.6f * (float)s, 0, 0.4f, 8.6f, 0.4f, WHITE, 0.9f, e->mat_pump);
            lots_put(e, 100, f, q->u + q->w * 0.5f + 1.7f, q->door, 0, 3.4f, 1.4f, 4.4f, PLANK, 1.1f, e->mat_wood);
            break;
        case BIGO_MASS_STORAGE: case BIGO_MASS_OFFICE:
            lots_put(e, 0, f, q->u, mid, -under, q->w, q->h + under, q->d, rgb, 1, e->mat_stucco); break;
        case BIGO_MASS_MOTEL: {
            lots_put(e, 0, f, q->u, mid, -under, q->w, q->h + under, q->d, rgb, 1, e->mat_stucco);
            lots_put(e, 0, f, q->u, q->v - 3.0f, BIGO_GALLERY - 0.7f, q->w, 0.7f, 6.0f, WHITE, 0.92f, e->mat_deck);                       /* the gallery, and the roof over it */
            lots_put(e, 260, f, q->u, q->v - 3.0f, q->h - 1.2f, q->w, 0.8f, 6.4f, WHITE, 1, e->mat_stucco);
            for (float u = q->u - q->w * 0.5f + 2.0f; u <= q->u + q->w * 0.5f - 1.0f; u += 26.0f) lots_put(e, 130, f, u, q->v - 5.6f, 0, 0.7f, q->h - 1.0f, 0.7f, WHITE, 0.95f, e->mat_stucco);
            if (k == 0) { float a = q->u + ((q->n & 1u) ? 0.18f : -0.18f) * q->w; lots_slope(e, 0, f, a, a + 30.0f, q->v - 11.0f, q->v - 6.0f, 0, BIGO_GALLERY, 2, STONE, e->mat_concrete); lots_put(e, 0, f, a + 33.0f, q->v - 8.5f, BIGO_GALLERY - 0.7f, 6.0f, 0.7f, 5.0f, STONE, 1, e->mat_deck); }      /* up to it */
            loot(e, bx, bz, k, f, q->u + ((q->n >> 3) & 1u ? 0.3f : -0.3f) * q->w, q->v - 9.0f, BIGO_PICKUP_CRATE);
            break; }
        case BIGO_MASS_KIOSK:
            lots_put(e, 0, f, q->u, mid, q->h, q->w, 1.2f, q->d, STONE, 1.1f, e->mat_deck);
            for (int s = 0; s < 4; s++) lots_put(e, 0, f, q->u + (s & 1 ? 10.5f : -10.5f), mid + (s & 2 ? 10.5f : -10.5f), -3.0f, 1.2f, q->h + 3.0f, 1.2f, WHITE, 1, e->mat_plaster);
            loot(e, bx, bz, k, f, q->u, mid, hb & 1u ? BIGO_PICKUP_SHIELD : BIGO_PICKUP_CRATE);
            break;
        default: break;
        }
    }
    BigoFrame f = bigo_block_front(c, bx, bz, n ? m[0].at.face : 0, &su, &sv);
    #define TREE(U, V, TALL) lots_put(e, 0, GROUND(&f, (U), (V)), (U), (V), 0, 1.6f, (TALL), 1.6f, BARK, 1, e->mat_bark)
    if (plan == BIGO_PLAN_GREEN) for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) {
        unsigned t = city_hash(hb, a, b, 0x72EEu); if (t % 100u < 34u || (abs(a - 2) <= (n ? 1 : 0) && abs(b - 2) <= (n ? 1 : 0))) continue;
        TREE(-su * 0.5f + su * (0.1f + 0.2f * (float)a) + (float)((int)((t >> 8) % 15u) - 7), sv * (0.1f + 0.2f * (float)b) + (float)((int)((t >> 13) % 15u) - 7), 9.0f + (float)((t >> 18) % 6u));
    } else if (plan == BIGO_PLAN_FLATS) for (int k = 0; k < 4; k++) {
        float v = sv * (0.16f + 0.17f * (float)k), u = (k & 1 ? 11.0f : -11.0f); int in = 0; for (int i = 0; i < n; i++) in |= fabsf(u - m[i].u) < m[i].w * 0.5f + 5.0f && v > m[i].v - 5.0f && v < m[i].v + m[i].d + 5.0f; if (!in) TREE(u, v, 10.0f + (float)((hb >> (k * 3)) % 4u));
    } else if (plan == BIGO_PLAN_ROWHOUSES) for (int k = 0; k < 5; k++) TREE(-su * 0.5f + su * (0.12f + 0.19f * (float)k), sv * 0.5f + (float)((int)((hb >> (k * 3)) % 13u) - 6), 9.0f + (float)((hb >> k) % 5u));
    else if (plan == BIGO_PLAN_TRAILERS) { TREE(-su * 0.5f + 5.0f, sv * 0.5f, 11.0f); TREE(su * 0.5f - 9.0f, sv * 0.5f + 7.0f, 9.0f); }
    #undef TREE
    if (plan == BIGO_PLAN_TRAILERS || plan == BIGO_PLAN_STORAGE || plan == BIGO_PLAN_FLATS || plan == BIGO_PLAN_ROWHOUSES)
        for (int k = 0; k < 2; k++) loot(e, bx, bz, 24 + k, &f, su * (k ? 0.31f : -0.27f), plan == BIGO_PLAN_STORAGE ? 26.0f + 37.0f * (float)(1 + k) : sv * (plan == BIGO_PLAN_FLATS ? 0.22f + 0.3f * (float)k : 0.5f) , (hb >> (3 + k)) % 4u == 0 ? BIGO_PICKUP_SHIELD : BIGO_PICKUP_CRATE);
    (void)near_;
}
