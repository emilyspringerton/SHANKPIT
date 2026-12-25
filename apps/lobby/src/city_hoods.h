/* city_hoods.h -- the shops of a strip mall, rowhouses, flats, trailers, motels, storage and greens, dressed: what bigo_lots.c and
 * bigo_hoods.c put boxes for, this draws the rest of.
 *
 * Founder 2026-12-24: "each time we spawn in a city I want it to feel unique". Doors, stoops' rails, bay windows, stripes, neon, the pool,
 * what is on the shelves. Drawing only; the same arrays as city_props.h, the same rectangles as city_lots.h. */
#ifndef CITY_HOODS_H
#define CITY_HOODS_H
#include "../../../packages/world/bigo_hoods.h"

char *bigo_shop_name(int); int bigo_shop_style(int);

static const float HOOD_NEON[6][3] = { { 0.20f, 0.95f, 1.0f }, { 1.0f, 0.30f, 0.70f }, { 1.0f, 0.80f, 0.25f }, { 0.45f, 1.0f, 0.45f }, { 1.0f, 0.36f, 0.22f }, { 0.98f, 0.96f, 0.90f } };
static const float HOOD_DARK[3] = { 0.11f, 0.14f, 0.17f }, HOOD_SKY[3] = { 0.34f, 0.44f, 0.50f }, HOOD_WARM[3] = { 1.0f, 0.86f, 0.60f }, HOOD_TRIM[3] = { 0.90f, 0.89f, 0.85f }, HOOD_STEEL[3] = { 0.62f, 0.64f, 0.66f };
/* the board over a shop's door: its own colour */
static const float *hood_board(const BigoShop *s) {
    static const float c[9][3] = { { 0.62f, 0.12f, 0.10f }, { 0.10f, 0.30f, 0.46f }, { 0.12f, 0.36f, 0.26f }, { 0.78f, 0.48f, 0.12f }, { 0.38f, 0.16f, 0.36f }, { 0.12f, 0.13f, 0.16f }, { 0.10f, 0.52f, 0.52f }, { 0.52f, 0.32f, 0.18f }, { 0.76f, 0.20f, 0.36f } };
    static const signed char own[32] = { [16] = 5, [20] = 0, [21] = 3, [22] = 5, [23] = 1, [24] = 6, [25] = 4, [26] = 2, [27] = 6, [31] = 1 };
    return c[s->what >= 0 && s->what < 32 && own[s->what] ? own[s->what] : (int)((s->h_ >> 3) % 9u)];
}
static const float *hood_neon(const BigoShop *s) { return HOOD_NEON[s->what == 24 || s->what == 27 ? 3 : (s->h_ >> 7) % 6u]; }

/* a shop of a plaza, or the diner out by the road. open: its door is, and there are things inside */
static void hood_shop(const BigoShop *s, int open, int alone, float night) {
    const BigoFrame *f = &s->at; float d = lot_far(f, s->u, s->v), u0 = s->u - s->w * 0.5f, u1 = s->u + s->w * 0.5f, v = s->v - 0.12f, top = s->h; const float *board = hood_board(s), *neon = hood_neon(s); int style = bigo_shop_style(s->what), lit = open || (night > 0.35f && (s->h_ >> 5) % 5u < 3u);
    if (d > 520.0f) return;
    #define BAND(Y0, Y1, C, L) do { lot_rect(f, v - 0.1f, u0, u1, Y0, Y1, C, L); lot_rect_side(f, u1 + 0.1f, s->v, s->v + s->d, Y0, Y1, 1, C, L); lot_rect_side(f, u0 - 0.1f, s->v, s->v + s->d, Y0, Y1, 0, C, L); } while (0)
    if (alone && s->what == 21) {      /* a burger bar: a red roof that slopes, all round */
        static const float red[3] = { 0.70f, 0.15f, 0.11f }; float p[4][2][3]; const float cu[4] = { u0, u1, u1, u0 }, cv[4] = { s->v, s->v, s->v + s->d, s->v + s->d };
        for (int k = 0; k < 4; k++) { float su = k == 0 || k == 3 ? 1.0f : -1.0f, sv = k < 2 ? 1.0f : -1.0f; bigo_frame_at(f, cu[k] - su * 1.6f, cv[k] - sv * 1.6f, &p[k][0][0], &p[k][0][2]); p[k][0][1] = f->oy + top - 2.6f; bigo_frame_at(f, cu[k] + su * 3.4f, cv[k] + sv * 3.4f, &p[k][1][0], &p[k][1][2]); p[k][1][1] = f->oy + top + 4.0f; }
        for (int k = 0; k < 4; k++) { int n = (k + 1) & 3; prop_quad(p[n][0], p[k][0], p[k][1], p[n][1], red, 1); prop_quad(p[k][0], p[n][0], p[n][1], p[k][1], red, 1); }
    } else if (alone) {                /* a diner: chrome, and a stripe of neon round it */
        BAND(top - 3.2f, top + 0.5f, HOOD_STEEL, 1); BAND(top - 2.0f, top - 1.5f, neon, 0); BAND(top - 0.8f, top - 0.3f, board, 1); BAND(0.0f, 2.4f, HOOD_STEEL, 1); BAND(1.0f, 1.5f, board, 1);
    } else {
        lot_rect(f, v - 0.1f, u0 + 0.3f, u1 - 0.3f, 11.4f, top - 0.5f, board, 1); if (d < 330.0f) { lot_rect(f, v - 0.14f, u0 + 0.3f, u1 - 0.3f, top - 0.5f, top, HOOD_TRIM, 1); lot_rect(f, v - 0.14f, u0 + 0.3f, u1 - 0.3f, 11.2f, 11.6f, HOOD_TRIM, 1); }
        if (style == 4 || style == 7) { lot_rect(f, v - 0.2f, u0 + 0.8f, u1 - 0.8f, top - 1.0f, top - 0.6f, neon, 0); lot_rect(f, v - 0.2f, u0 + 0.8f, u1 - 0.8f, 11.9f, 12.2f, neon, 0); }
    }
    if (!open) {                       /* its windows, from outside */
        if (style == 3) { int n = s->w > 44.0f ? 3 : 2; float each = (s->w - 2.8f) / (float)n; for (int k = 0; k < n; k++) { float m = u0 + 1.4f + each * ((float)k + 0.5f), w = fminf(each - 4.0f, 14.0f) * 0.5f; lot_rect(f, v, m - w, m + w, 0, 10.6f, HOOD_STEEL, 1); if (d < 170.0f) for (int i = 1; i < 5; i++) lot_rect(f, v - 0.06f, m - w, m + w, 2.1f * (float)i, 2.1f * (float)i + 0.25f, HOOD_DARK, 1); } }
        else if (style == 7) {         /* no windows at all: triangles */
            static const float tri[3][3] = { { 0.10f, 0.62f, 0.66f }, { 0.86f, 0.26f, 0.50f }, { 0.94f, 0.72f, 0.20f } }; int n = (int)(s->w / 6.0f);
            for (int k = 0; k < n; k++) { float a = u0 + 1.0f + (s->w - 2.0f) * (float)k / (float)n, w = (s->w - 2.0f) / (float)n, y = 2.2f + 2.4f * (float)((s->h_ >> (k % 12)) & 1u); lot_rect(f, v, a + w * 0.15f, a + w * 0.85f, y, y + 1.0f, tri[k % 3], 1); lot_rect(f, v, a + w * 0.3f, a + w * 0.7f, y + 1.0f, y + 2.0f, tri[k % 3], 1); lot_rect(f, v, a + w * 0.43f, a + w * 0.57f, y + 2.0f, y + 3.0f, tri[k % 3], 1); }
            lot_rect(f, v - 0.05f, s->u - 4.0f, s->u + 4.0f, 0, 8.6f, HOOD_DARK, 1);
        } else {
            lot_rect(f, v, u0 + 1.6f, u1 - 1.6f, 0.4f, 9.6f, lit ? HOOD_WARM : HOOD_DARK, !lit);
            if (!lit && d < 300.0f) lot_rect(f, v - 0.05f, u0 + 3.0f, s->u - 3.0f, 5.4f, 9.0f, HOOD_SKY, 1);
        }
    }
    if (d < 260.0f && style != 3 && style != 7) {      /* the frames of the glass */
        int n = (int)(s->w / 7.0f); for (int k = 0; k <= n; k++) { float u = u0 + 1.4f + (s->w - 2.8f) * (float)k / (float)n; if (open && fabsf(u - s->u) < 4.2f) continue; lot_rect(f, v - 0.1f, u - 0.16f, u + 0.16f, open ? 1.6f : 0.4f, 9.6f, HOOD_TRIM, 1); }
        if (style == 1) lot_rect(f, v - 0.12f, u0 + 1.4f, s->u - 4.6f, 7.6f, 8.0f, neon, 0);
        if (style == 6 && d < 200.0f) for (int e = 0; e < 2; e++) { static const float green[3] = { 0.10f, 0.72f, 0.40f }; float u = e ? u1 - 5.0f : u0 + 5.0f; lot_rect(f, v - 0.2f, u - 1.8f, u + 1.8f, 5.4f, 6.8f, green, 0); lot_rect(f, v - 0.2f, u - 0.7f, u + 0.7f, 4.3f, 7.9f, green, 0); }
    }
    if (!open || d > 150.0f) return;
    /* inside, with the light on */
    static const float tube[3] = { 1.0f, 0.99f, 0.94f }, port[3] = { 0.16f, 0.20f, 0.26f }, rim[3] = { 0.78f, 0.80f, 0.82f }; float x, z, dd = s->d; int turned = f->face & 1;
    for (int k = 0; k < 4; k++) { bigo_frame_at(f, s->u + (k & 1 ? 0.25f : -0.25f) * s->w, s->v + dd * (k & 2 ? 0.70f : 0.32f), &x, &z); prop_box(x, f->oy + (s->h < 15.0f ? s->h : 14.5f) - 1.5f, z, turned ? 1.0f : 9.0f, 0.3f, turned ? 9.0f : 1.0f, 0, 1, tube[0], tube[1], tube[2], 0); }
    if (d > 110.0f) return;
    if (style == 1) for (int e = 0; e < 2; e++) {       /* the washers' round doors */
        float a = s->v + 1.4f + (dd - 2.8f) * 0.20f, b = s->v + 1.4f + (dd - 2.8f) * 0.90f, u = e ? u1 - 1.4f - 3.45f : u0 + 1.4f + 3.45f; int n = (int)((b - a) / 3.1f);
        for (int row = 0; row <= e; row++) for (int k = 0; k < n; k++) { float m = a + 3.1f * ((float)k + 0.5f), y = 2.3f + 4.0f * (float)row; lot_rect_side(f, u, m - 1.45f, m + 1.45f, y - 1.9f, y + 1.8f, !e, rim, 1); lot_rect_side(f, u + (e ? -0.05f : 0.05f), m - 1.0f, m + 1.0f, y - 0.7f, y + 0.7f, !e, port, 1); lot_rect_side(f, u + (e ? -0.05f : 0.05f), m - 0.7f, m + 0.7f, y - 1.0f, y + 1.0f, !e, port, 1); }
    }
    if (style == 4) for (int r = 0; r < 2; r++) for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 3; k++) {      /* what is on the machines' screens */
        float u = s->u + (float)e * (8.0f + 4.4f * (float)k), at = s->v + 1.4f + (dd - 2.8f) * (r ? 0.72f : 0.36f) - 1.75f; if (fabsf(u - s->u) > (s->w - 2.8f) * 0.5f - 2.5f) continue;
        const float *c = HOOD_NEON[(r * 3 + k + (e > 0 ? 2 : 0) + (int)(SDL_GetTicks() / 900u)) % 6]; lot_rect(f, at, u - 1.1f, u + 1.1f, 3.4f, 5.2f, c, 0); lot_rect(f, at, u - 1.2f, u + 1.2f, 5.5f, 6.2f, HOOD_NEON[(k + r) % 6], 0);
    }
    if (style == 0 || style == 5 || style == 6) for (int k = 0; k < 14; k++) {      /* boxes and bottles against the back wall */
        static const float goods[6][3] = { { 0.80f, 0.22f, 0.18f }, { 0.20f, 0.46f, 0.72f }, { 0.90f, 0.76f, 0.24f }, { 0.26f, 0.58f, 0.34f }, { 0.88f, 0.86f, 0.80f }, { 0.52f, 0.28f, 0.56f } };
        float u = s->u + ((float)k - 6.5f) * (s->w - 14.0f) / 14.0f, back = s->v + dd - 1.4f - (style == 0 ? 3.1f : 1.9f); for (int y = 0; y < 3; y++) lot_rect(f, back, u - 1.0f, u + 0.9f, 1.2f + 2.4f * (float)y, 2.7f + 2.4f * (float)y, goods[(s->h_ + (unsigned)(k * 5 + y * 3)) % 6u], 1);
    }
    #undef BAND
}
static void hood_shop_name(const BigoShop *s, int alone) {
    if (lot_far(&s->at, s->u, s->v) > 400.0f) return;
    const char *name = bigo_shop_name(s->what); const float *c = hood_neon(s); float size = alone ? 0.52f : 0.34f, most = (s->w - 5.0f) / ((float)strlen(name) * 6.0f), y; if (size > most) size = most;
    y = alone ? s->h + (s->what == 21 ? 0.7f : 2.6f) + size * 7.0f : (11.6f + s->h - 0.5f) * 0.5f + size * 3.5f;
    lot_sign(&s->at, s->u, s->v - (alone && s->what == 21 ? 2.2f : 0.45f), y, size, name, c[0], c[1], c[2]);
}
/* the plaza's sign, out by the road: everybody who rents there has a panel */
static void hood_pylon_at(const BigoStrip *q, BigoFrame *f, float *u, float *v) { *u = (q->diner >= 0 ? (q->shop[q->diner].u > 0 ? -1.0f : 1.0f) : (q->wing ? -(float)q->wing : 1.0f)) * (q->su * 0.5f - 12.0f); *v = 5.0f; *f = q->at; float x, z; bigo_frame_at(f, *u, *v, &x, &z); f->oy = bigo_city_ground_y(&g_bigo_city, x, z); }
static void hood_plaza(const BigoStrip *q, int near_, float night) {
    for (int i = 0; i < q->shops; i++) hood_shop(&q->shop[i], near_ && q->shop[i].open, i == q->diner, night);
    BigoFrame f; float u, v, x, z; hood_pylon_at(q, &f, &u, &v); if (lot_far(&f, u, v) > 520.0f) return;
    bigo_frame_at(&f, u, v, &x, &z); int n = q->shops - (q->diner >= 0), t = f.face & 1; float each = 3.4f, h = 9.0f + each * (float)n;
    for (int e = -1; e <= 1; e += 2) { float a, b; bigo_frame_at(&f, u + 6.0f * (float)e, v, &a, &b); prop_box(a, f.oy + (h + 4.0f) * 0.5f, b, 1.0f, h + 4.0f, 1.0f, 0, 1, 0.42f, 0.43f, 0.45f, 1); }
    for (int i = 0, k = 0; i < q->shops; i++) if (i != q->diner) { const float *c = hood_board(&q->shop[i]); prop_box(x, f.oy + 9.0f + each * ((float)k + 0.5f), z, t ? 1.0f : 13.6f, each - 0.4f, t ? 13.6f : 1.0f, 0, 1, c[0], c[1], c[2], 1); k++; }
    prop_box(x, f.oy + h + 3.0f, z, t ? 1.3f : 16.0f, 5.0f, t ? 16.0f : 1.3f, 0, 1, 0.93f, 0.91f, 0.84f, 1);
}
static void hood_plaza_names(const BigoStrip *q) {
    static const char *const NAMES[8] = { "VISTA PLAZA", "THE O CENTER", "FOUR CORNERS", "PALM COURT", "CROSSROADS", "PARK AND SHOP", "SIX MILE MALL", "SUNRISE PLAZA" };
    for (int i = 0; i < q->shops; i++) hood_shop_name(&q->shop[i], i == q->diner);
    BigoFrame f; float u, v; hood_pylon_at(q, &f, &u, &v); if (lot_far(&f, u, v) > 360.0f) return;
    int n = q->shops - (q->diner >= 0); float h = 9.0f + 3.4f * (float)n; const char *name = NAMES[(q->h >> 19) & 7u];
    lot_sign(&f, u, v - 0.8f, h + 4.0f, 14.0f / ((float)strlen(name) * 6.0f), name, 0.76f, 0.16f, 0.12f);
    for (int i = 0, k = 0; i < q->shops; i++) if (i != q->diner) { const char *s = bigo_shop_name(q->shop[i].what); float size = 12.0f / ((float)strlen(s) * 6.0f); if (size > 0.26f) size = 0.26f; lot_sign(&f, u, v - 0.6f, 9.0f + 3.4f * ((float)k + 0.5f) + size * 3.5f, size, s, 0.98f, 0.96f, 0.90f); k++; }
}

/* ---- where people live ------------------------------------------------------------------------------------------------------------- */
static void hood_rowhouse(const BigoMass *q, float night) {
    static const float doors[6][3] = { { 0.56f, 0.13f, 0.12f }, { 0.12f, 0.26f, 0.40f }, { 0.13f, 0.32f, 0.22f }, { 0.12f, 0.12f, 0.13f }, { 0.42f, 0.24f, 0.13f }, { 0.76f, 0.56f, 0.16f } }, stone[3] = { 0.76f, 0.71f, 0.62f }, iron[3] = { 0.09f, 0.09f, 0.10f }, glass[3] = { 0.30f, 0.38f, 0.42f };
    const BigoFrame *f = &q->at; float d = lot_far(f, q->u, q->v), v = q->v - 0.1f, u = q->door; if (d > 420.0f) return;
    int lamp = night > 0.3f && (q->n >> 6) % 3u;
    lot_rect(f, v - 0.06f, u - 3.4f, u + 3.4f, BIGO_STOOP, BIGO_STOOP + 11.2f, stone, 1); lot_rect(f, v - 0.16f, u - 2.2f, u + 2.2f, BIGO_STOOP, BIGO_STOOP + 8.0f, doors[(q->n >> 8) % 6u], 1); lot_rect(f, v - 0.16f, u - 2.2f, u + 2.2f, BIGO_STOOP + 8.3f, BIGO_STOOP + 10.2f, lamp ? HOOD_WARM : glass, !lamp);
    if (d > 260.0f) return;
    lot_rect(f, v - 0.22f, u - 1.4f, u + 1.4f, BIGO_STOOP + 4.6f, BIGO_STOOP + 7.3f, glass, 1);
    {   float x, z; bigo_frame_at(f, u, q->v - 1.1f, &x, &z); prop_box(x, f->oy + BIGO_STOOP + 11.6f, z, f->face & 1 ? 2.4f : 7.8f, 0.8f, f->face & 1 ? 7.8f : 2.4f, 0, 1, stone[0], stone[1], stone[2], 1); }      /* a hood over it */
    lot_rect(f, v - 0.05f, q->u - q->w * 0.5f, q->u + q->w * 0.5f, BIGO_STOOP - 0.7f, BIGO_STOOP - 0.1f, stone, 1);
    if (g_bigo_city.kind == BIGO_KIND_HILLS || (q->n >> 12) % 5u < 2u) {      /* a bay, on the side of the door that is not */
        float m = q->u - (u - q->u) * 0.95f, top = q->h - 3.0f, x, z; const float side[3] = { q->r * (q->brick ? 1.25f : 1.02f), q->g * (q->brick ? 1.35f : 1.02f), q->b * (q->brick ? 1.4f : 1.02f) }; bigo_frame_at(f, m, q->v - 1.1f, &x, &z);
        prop_box(x, f->oy + (top + 1.5f) * 0.5f, z, f->face & 1 ? 2.4f : 8.4f, top - 1.5f, f->face & 1 ? 8.4f : 2.4f, 0, 1, side[0], side[1], side[2], 1);
        for (int s = 0; s < q->storeys; s++) { float y = BIGO_STOOP + 2.6f + BIGO_FLOOR * (float)s; if (y + 7.0f > top) break; int on = night > 0.4f && prop_deal(q->n, 40 + s) < 0.45f; for (int e = -1; e <= 1; e += 2) { lot_rect(f, q->v - 2.4f, m + (float)e * 2.0f - 1.8f, m + (float)e * 2.0f + 1.8f, y - 0.3f, y + 6.5f, HOOD_TRIM, 1); lot_rect(f, q->v - 2.5f, m + (float)e * 2.0f - 1.4f, m + (float)e * 2.0f + 1.4f, y, y + 6.1f, on ? HOOD_WARM : HOOD_DARK, !on); } }
    }
    if (d < 150.0f) for (int e = -1; e <= 1; e += 2) {      /* the rails of the stoop */
        float w = u + 2.5f * (float)e, ax, az, bx, bz, cx, cz; bigo_frame_at(f, w, 0.8f, &ax, &az); bigo_frame_at(f, w, 5.0f, &bx, &bz); bigo_frame_at(f, w, q->v, &cx, &cz);
        prop_line(ax, f->oy + 3.0f, az, bx, f->oy + BIGO_STOOP + 3.0f, bz, iron); prop_line(bx, f->oy + BIGO_STOOP + 3.0f, bz, cx, f->oy + BIGO_STOOP + 3.0f, cz, iron); prop_line(ax, f->oy, az, ax, f->oy + 3.0f, az, iron); prop_line(bx, f->oy + BIGO_STOOP, bz, bx, f->oy + BIGO_STOOP + 3.0f, bz, iron);
    }
}
static void hood_flats(const BigoMass *q, unsigned hb, float night) {
    const BigoFrame *f = &q->at; float d = lot_far(f, q->u, q->v + q->d * 0.5f), mid = q->v + q->d * 0.5f; if (d > 460.0f) return;
    static const float iron[3] = { 0.16f, 0.16f, 0.18f }; int right = q->u < 0;      /* the side that looks at the court, or at the lawn */
    int back = fabsf(q->u) < 1.0f; float cloth[3] = { 0.16f + 0.4f * (float)(hb & 1u), 0.24f, 0.22f + 0.2f * (float)((hb >> 1) & 1u) }, x, z;
    if (back) { lot_rect(f, q->v - 0.15f, -4.0f, 4.0f, 0, 10.4f, HOOD_TRIM, 1); lot_rect(f, q->v - 0.25f, -3.2f, 3.2f, 0, 9.4f, night > 0.3f ? HOOD_WARM : HOOD_DARK, night <= 0.3f); bigo_frame_at(f, 0, q->v - 4.0f, &x, &z); }
    else { float u = q->u + (right ? 0.5f : -0.5f) * q->w, o = right ? 0.15f : -0.15f; lot_rect_side(f, u + o, mid - 4.0f, mid + 4.0f, 0, 10.4f, right, HOOD_TRIM, 1); lot_rect_side(f, u + o * 1.6f, mid - 3.2f, mid + 3.2f, 0, 9.4f, right, night > 0.3f ? HOOD_WARM : HOOD_DARK, night <= 0.3f); bigo_frame_at(f, u + (right ? 4.0f : -4.0f), mid, &x, &z); }
    prop_box(x, f->oy + 11.0f, z, 8.6f, 0.9f, 8.6f, 0, 1, cloth[0], cloth[1], cloth[2], 1);      /* an awning over the way in */
    if (d > 330.0f || back) return;
    for (int s = 1; s < q->storeys; s++) for (int k = -1; k <= 1; k += 2) {      /* balconies */
        float u = q->u + (right ? 0.5f : -0.5f) * q->w + (right ? 2.0f : -2.0f), at = mid + (float)k * fminf(q->d * 0.32f, 26.0f), y = f->oy + BIGO_FLOOR * (float)s + 0.6f, w = 9.0f; bigo_frame_at(f, u, at, &x, &z); int t = f->face & 1;
        prop_box(x, y, z, t ? w : 4.0f, 0.5f, t ? 4.0f : w, 0, 1, 0.62f, 0.61f, 0.58f, 1); if (d > 200.0f) continue;
        float o = right ? 2.0f : -2.0f, ax, az, bx, bz; bigo_frame_at(f, u + o, at - w * 0.5f, &ax, &az); bigo_frame_at(f, u + o, at + w * 0.5f, &bx, &bz); for (int r = 1; r <= 3; r++) prop_line(ax, y + 1.1f * (float)r, az, bx, y + 1.1f * (float)r, bz, iron); prop_line(ax, y, az, ax, y + 3.3f, az, iron); prop_line(bx, y, bz, bx, y + 3.3f, bz, iron);
    }
}
static void hood_trailer(const BigoMass *q, float night) {
    static const float band[5][3] = { { 0.22f, 0.44f, 0.60f }, { 0.66f, 0.26f, 0.20f }, { 0.28f, 0.50f, 0.36f }, { 0.80f, 0.58f, 0.20f }, { 0.44f, 0.36f, 0.30f } }, door[3] = { 0.86f, 0.85f, 0.80f };
    const BigoFrame *f = &q->at; float u0 = q->u - q->w * 0.5f, u1 = q->u + q->w * 0.5f, v0 = q->v, v1 = q->v + q->d, d = lot_far(f, q->u, q->v + q->d * 0.5f); const float *c = band[(q->n >> 4) % 5u]; if (d > 380.0f) return;
    for (int e = 0; e < 2; e++) lot_rect_side(f, e ? u1 + 0.08f : u0 - 0.08f, v0, v1, 3.4f, 4.5f, e, c, 1);
    lot_rect(f, v0 - 0.08f, u0, u1, 3.4f, 4.5f, c, 1); lot_rect_back(f, v1 + 0.08f, u0, u1, 3.4f, 4.5f, c, 1);
    lot_window(f, 0, v0, q->u, 5.0f, q->w * 0.55f, 3.6f, d, night, q->n);
    for (int k = 0; k < 4; k++) { float m = v0 + q->d * (0.13f + 0.245f * (float)k); lot_window(f, 3, u0, m, 5.0f, 4.6f, 3.4f, d, night, q->n + (unsigned)k * 13u); if (fabsf(m - q->door) > 4.0f) lot_window(f, 2, u1, m, 5.0f, 4.6f, 3.4f, d, night, q->n + (unsigned)k * 29u); }
    if (d > 230.0f) return;
    lot_rect_side(f, u1 + 0.14f, q->door - 1.9f, q->door + 1.9f, 1.5f, 9.0f, 1, door, 1); lot_rect_side(f, u1 + 0.2f, q->door - 0.9f, q->door + 0.9f, 5.6f, 8.0f, 1, HOOD_DARK, 1);
    if (d < 140.0f && (q->n >> 9) % 3u == 0) {      /* a chair and a tank of gas; somebody has a flamingo */
        float x, z, y; bigo_frame_at(f, u1 + 5.0f, q->door + 9.0f, &x, &z); y = bigo_city_ground_y(&g_bigo_city, x, z); prop_box(x, y + 1.4f, z, 2.2f, 0.3f, 2.2f, 0, 1, c[0], c[1], c[2], 1); prop_box(x, y + 2.6f, z + 1.0f, 2.2f, 2.4f, 0.3f, 0, 1, c[0], c[1], c[2], 1);
        bigo_frame_at(f, u0 + 2.0f, v0 - 4.0f, &x, &z); y = bigo_city_ground_y(&g_bigo_city, x, z); prop_box(x, y + 2.2f, z, 0.9f, 0.9f, 1.7f, 0, 1, 0.96f, 0.45f, 0.58f, 1); prop_box(x, y + 3.2f, z + 0.8f, 0.3f, 1.6f, 0.3f, 0, 1, 0.96f, 0.45f, 0.58f, 1); prop_box(x, y + 0.9f, z, 0.12f, 1.9f, 0.12f, 0, 1, 0.2f, 0.2f, 0.2f, 1);
    }
}
static void hood_storage(const BigoMass *q, unsigned hb) {
    static const float paint[4][3] = { { 0.90f, 0.42f, 0.10f }, { 0.12f, 0.34f, 0.62f }, { 0.16f, 0.48f, 0.30f }, { 0.76f, 0.16f, 0.14f } }; const float *c = paint[(hb >> 9) & 3u];
    const BigoFrame *f = &q->at; float d = lot_far(f, q->u, q->v), u0 = q->u - q->w * 0.5f, u1 = q->u + q->w * 0.5f; if (d > 460.0f) return;
    int n = (int)(q->w / 10.5f); float each = q->w / (float)n; const float seam[3] = { c[0] * 0.72f, c[1] * 0.72f, c[2] * 0.72f };
    for (int e = 0; e < 2; e++) { void (*r)(const BigoFrame *, float, float, float, float, float, const float *, int) = e ? lot_rect_back : lot_rect; float v = e ? q->v + q->d + 0.1f : q->v - 0.1f, o = e ? 0.06f : -0.06f;
        r(f, v, u0, u1, 9.9f, 11.4f, c, 1);
        for (int k = 0; k < n; k++) { float a = u0 + each * (float)k; r(f, v, a + 1.0f, a + each - 1.0f, 0, 9.0f, c, 1); if (d < 170.0f) for (int i = 1; i < 6; i++) r(f, v + o, a + 1.0f, a + each - 1.0f, 1.5f * (float)i, 1.5f * (float)i + 0.2f, seam, 1); } }
}
static void hood_office(const BigoMass *q, float night) {
    const BigoFrame *f = &q->at; float d = lot_far(f, q->u, q->v), u0 = q->u - q->w * 0.5f, u1 = q->u + q->w * 0.5f; if (d > 380.0f) return;
    int lit = night > 0.2f; lot_rect(f, q->v - 0.1f, u0 + 2, u1 - 9, 1.6f, 9.0f, lit ? HOOD_WARM : HOOD_DARK, !lit); if (!lit) lot_rect(f, q->v - 0.16f, u0 + 3.5f, u0 + q->w * 0.4f, 4.6f, 8.4f, HOOD_SKY, 1); lot_rect(f, q->v - 0.1f, u1 - 7, u1 - 2, 0, 9.0f, HOOD_TRIM, 1); lot_rect(f, q->v - 0.2f, u1 - 6.4f, u1 - 2.6f, 0, 8.5f, lit ? HOOD_WARM : HOOD_DARK, !lit);
}
static void hood_motel(const BigoMass *q, unsigned hb, float night) {
    static const float doors[4][3] = { { 0.10f, 0.52f, 0.54f }, { 0.80f, 0.30f, 0.24f }, { 0.88f, 0.62f, 0.18f }, { 0.52f, 0.22f, 0.44f } }, iron[3] = { 0.92f, 0.92f, 0.90f }; const float *c = doors[(hb >> 11) & 3u];
    const BigoFrame *f = &q->at; float d = lot_far(f, q->u, q->v), u0 = q->u - q->w * 0.5f, v = q->v - 0.1f; if (d > 460.0f) return;
    int n = (int)(q->w / 15.0f); float each = q->w / (float)n;
    for (int s = 0; s < 2; s++) for (int k = 0; k < n; k++) {
        float a = u0 + each * (float)k, y = s ? BIGO_GALLERY : 0; int on = night > 0.35f && prop_deal(q->n, k * 2 + s) < 0.4f;
        lot_rect(f, v, a + 1.2f, a + 5.6f, y, y + 8.4f, c, 1); lot_rect(f, v, a + 7.0f, a + each - 1.4f, y + 2.6f, y + 8.0f, HOOD_TRIM, 1); lot_rect(f, v - 0.08f, a + 7.5f, a + each - 1.9f, y + 3.1f, y + 7.5f, on ? HOOD_WARM : HOOD_DARK, !on);
        if (d < 170.0f) { static const float ac[3] = { 0.70f, 0.70f, 0.68f }; lot_rect(f, v - 0.1f, a + 8.2f, a + each - 2.6f, y + 0.8f, y + 2.3f, ac, 1); lot_rect(f, v - 0.12f, a + 2.8f, a + 4.0f, y + 6.0f, y + 6.9f, iron, 1); }
    }
    if (d < 230.0f) { float ax, az, bx, bz; bigo_frame_at(f, u0, q->v - 5.9f, &ax, &az); bigo_frame_at(f, u0 + q->w, q->v - 5.9f, &bx, &bz); for (int k = 1; k <= 3; k++) prop_line(ax, f->oy + BIGO_GALLERY + 1.2f * (float)k, az, bx, f->oy + BIGO_GALLERY + 1.2f * (float)k, bz, iron); int m = (int)(q->w / 4.0f); if (d < 120.0f) for (int k = 0; k <= m; k++) { float t = (float)k / (float)m, x = ax + (bx - ax) * t, z = az + (bz - az) * t; prop_line(x, f->oy + BIGO_GALLERY, z, x, f->oy + BIGO_GALLERY + 3.6f, z, iron); } }
}
static void hood_flat(const BigoFrame *f, float u0, float u1, float v0, float v1, float y, const float rgb[3], int lit) {      /* lying down */
    float p[4][3]; const float u[4] = { u0, u1, u1, u0 }, v[4] = { v0, v0, v1, v1 }; for (int k = 0; k < 4; k++) { bigo_frame_at(f, u[k], v[k], &p[k][0], &p[k][2]); p[k][1] = f->oy + y; }
    prop_quad(p[0], p[3], p[2], p[1], rgb, lit); prop_quad(p[0], p[1], p[2], p[3], rgb, lit);
}
static void hood_pool(const BigoMass *q, float night, unsigned now_ms) {
    const BigoFrame *f = &q->at; float d = lot_far(f, q->u, q->v), u0 = q->u - q->w * 0.5f, u1 = q->u + q->w * 0.5f, v0 = q->v, v1 = q->v + q->d; if (d > 380.0f) return;
    const float edge[3] = { 0.88f, 0.87f, 0.82f }, water[3] = { 0.16f + 0.10f * night, 0.62f, 0.74f + 0.10f * night }, shine[3] = { 0.50f, 0.86f, 0.92f };
    hood_flat(f, u0, u1, v0, v1, 0.16f, edge, 1); hood_flat(f, u0 + 2.5f, u1 - 2.5f, v0 + 2.5f, v1 - 2.5f, 0.24f, water, night < 0.3f);
    if (d < 220.0f) for (int k = 0; k < 7; k++) { float a = u0 + 5.0f + (q->w - 14.0f) * prop_deal(q->n, k), b = v0 + 4.0f + (q->d - 8.0f) * prop_deal(q->n, k + 20), s = 1.6f + sinf((float)now_ms * 0.0016f + (float)k * 1.7f); hood_flat(f, a, a + 2.0f + s, b, b + 0.3f, 0.30f, shine, 0); }
    if (d < 170.0f) for (int k = 0; k < 4; k++) { static const float seat[3] = { 0.94f, 0.92f, 0.86f }; float x, z; bigo_frame_at(f, u0 + 5.0f + 9.5f * (float)k, v1 + 3.5f, &x, &z); prop_box(x, f->oy + 1.0f, z, f->face & 1 ? 5.6f : 2.2f, 0.35f, f->face & 1 ? 2.2f : 5.6f, 0, 1, seat[0], seat[1], seat[2], 1); }
}
static void hood_kiosk(const BigoMass *q) {
    const BigoFrame *f = &q->at; float x, z, d = lot_far(f, q->u, q->v); if (d > 420.0f) return;
    bigo_frame_at(f, q->u, q->v + q->d * 0.5f, &x, &z); prop_post(x, f->oy + q->h + 1.2f, f->oy + q->h + 8.0f, z, 18.0f, 1.4f, 8, 0.26f, 0.42f, 0.36f); prop_post(x, f->oy + q->h + 8.0f, f->oy + q->h + 10.6f, z, 0.9f, 0.1f, 6, 0.80f, 0.66f, 0.28f);
}
static void hood_green(int bx, int bz, float x, float z, int kiosk) {      /* benches, flower beds, and when there is no bandstand a fountain */
    static const float bloom[4][3] = { { 0.90f, 0.30f, 0.34f }, { 0.96f, 0.80f, 0.26f }, { 0.72f, 0.42f, 0.80f }, { 0.96f, 0.94f, 0.90f } }; unsigned h = (unsigned)bx * 73856093u ^ (unsigned)bz * 19349663u; float dx = x - g_prop_cam[0], dz = z - g_prop_cam[2], d = sqrtf(dx * dx + dz * dz); if (d > 300.0f) return;
    for (int k = 0; k < 4; k++) {
        float a = x + (k & 1 ? 16.0f : -16.0f), b = z + (k & 2 ? 16.0f : -16.0f), y = bigo_city_ground_y(&g_bigo_city, a, b); prop_box(a, y + 1.7f, b, 6.0f, 0.4f, 1.8f, 0, 1, 0.50f, 0.36f, 0.24f, 1); prop_box(a, y + 3.0f, b + (k & 2 ? 0.9f : -0.9f), 6.0f, 1.6f, 0.3f, 0, 1, 0.50f, 0.36f, 0.24f, 1); for (int e = -1; e <= 1; e += 2) prop_box(a + 2.4f * (float)e, y + 0.8f, b, 0.4f, 1.6f, 1.6f, 0, 1, 0.14f, 0.15f, 0.15f, 1);
        a = x + (k & 1 ? 26.0f : -26.0f); b = z + (k & 2 ? 26.0f : -26.0f); y = bigo_city_ground_y(&g_bigo_city, a, b); prop_post(a, y, y + 0.9f, b, 6.0f, 5.6f, 10, 0.36f, 0.26f, 0.18f); if (d < 170.0f) for (int i = 0; i < 16; i++) { float t = 6.2832f * prop_deal(h, k * 40 + i), r = 5.0f * sqrtf(prop_deal(h, k * 40 + 20 + i)); const float *c = bloom[(h + (unsigned)(k + i / 6)) & 3u]; prop_box(a + cosf(t) * r, y + 1.4f, b + sinf(t) * r, 0.8f, 1.0f, 0.8f, 0, 1, c[0], c[1], c[2], 1); }
    }
    if (kiosk) return;
    float y = bigo_city_ground_y(&g_bigo_city, x, z), t = (float)SDL_GetTicks() * 0.004f; prop_post(x, y - 1.0f, y + 2.0f, z, 9.0f, 9.0f, 14, 0.66f, 0.63f, 0.58f); { BigoFrame f = { x, y, z, 0 }; static const float water[3] = { 0.30f, 0.56f, 0.64f }; hood_flat(&f, -7.4f, 7.4f, -7.4f, 7.4f, 1.6f, water, 1); }
    prop_post(x, y, y + 6.0f, z, 1.2f, 0.7f, 8, 0.70f, 0.67f, 0.62f); prop_post(x, y + 5.6f, y + 6.4f, z, 1.0f, 3.4f, 10, 0.70f, 0.67f, 0.62f); if (d < 200.0f) for (int k = 0; k < 10; k++) { static const float jet[3] = { 0.80f, 0.92f, 0.96f }; float a = 6.2832f * (float)k / 10.0f, p = t + (float)k; for (int i = 0; i < 4; i++) { float u = ((float)i + p - floorf(p)) * 0.25f, r = 4.6f * u; prop_box(x + cosf(a) * r, y + 7.0f + 5.0f * u - 11.0f * u * u, z + sinf(a) * r, 0.25f, 0.5f, 0.25f, 0, 1, jet[0], jet[1], jet[2], 0); } }
}

typedef struct { int n, plan, bx, bz; BigoMass m[BIGO_MASSES_MAX]; unsigned hb; } HoodBlock;
static HoodBlock g_hood[49];
/* a motel's sign and a storage yard's, by the road */
static void hood_sign(const HoodBlock *b, int words, float night, unsigned now_ms) {
    if (b->plan != BIGO_PLAN_MOTEL && b->plan != BIGO_PLAN_STORAGE) return;
    float su, sv, x, z; BigoFrame f = bigo_block_front(&g_bigo_city, b->bx, b->bz, b->m[0].at.face, &su, &sv); int motel = b->plan == BIGO_PLAN_MOTEL; const BigoMass *o = &b->m[b->n - 1]; float u = o->what == BIGO_MASS_OFFICE && o->u > 0 ? su * 0.5f - 44.0f : -su * 0.5f + 44.0f, v = 4.0f; (void)sv;
    if (lot_far(&f, u, v) > 560.0f) return;
    bigo_frame_at(&f, u, v, &x, &z); f.oy = bigo_city_ground_y(&g_bigo_city, x, z); int t = f.face & 1; const float *c = HOOD_NEON[(b->hb >> 14) % 5u];
    static const char *const inn[8] = { "MOTEL O", "SANDS INN", "STARLITE", "THE NOMAD", "BLUE MOON", "HALF MOON", "SIX PALMS", "ROADRUNNER" }; const char *name = motel ? inn[(b->hb >> 17) & 7u] : "U STORE O";
    if (words) { lot_sign(&f, u, v - 0.9f, motel ? 31.5f : 21.0f, 17.0f / ((float)strlen(name) * 6.0f) * (motel ? 1.15f : 1.0f), name, c[0], c[1], c[2]); if (motel) { lot_sign(&f, u, v - 0.9f, 25.4f, 0.26f, (b->hb >> 21) & 1u ? "POOL  COLOR TV" : "WEEKLY RATES", 0.98f, 0.95f, 0.88f); if ((now_ms / 640u) & 1u || (b->hb >> 22) & 1u) lot_sign(&f, u, v - 0.9f, 20.2f, 0.36f, "VACANCY", 1.0f, 0.26f, 0.20f); } return; }
    if (!motel) { for (int e = -1; e <= 1; e += 2) { float a, d; bigo_frame_at(&f, u + 7.0f * (float)e, v, &a, &d); prop_box(a, f.oy + 9.0f, d, 0.9f, 18.0f, 0.9f, 0, 1, 0.45f, 0.46f, 0.48f, 1); } prop_box(x, f.oy + 19.0f, z, t ? 1.2f : 20.0f, 6.0f, t ? 20.0f : 1.2f, 0, 1, 0.14f, 0.15f, 0.18f, 1); return; }
    prop_box(x, f.oy + 9.0f, z, 1.4f, 18.0f, 1.4f, 0, 1, 0.30f, 0.31f, 0.34f, 1); prop_box(x, f.oy + 29.0f, z, t ? 1.4f : 22.0f, 9.0f, t ? 22.0f : 1.4f, 0, 1, 0.13f, 0.14f, 0.20f, 1); prop_box(x, f.oy + 22.4f, z, t ? 1.2f : 16.0f, 3.4f, t ? 16.0f : 1.2f, 0, 1, 0.42f, 0.12f, 0.16f, 1); prop_box(x, f.oy + 18.8f, z, t ? 1.2f : 13.0f, 3.2f, t ? 13.0f : 1.2f, 0, 1, 0.10f, 0.10f, 0.12f, 1);
    for (int k = 0; k < 16; k++) { float a = u - 10.6f + 21.2f * (float)k / 15.0f, on = ((now_ms / 130u + (unsigned)k) % 4u) ? 0.45f : 1.0f, bx, bz; bigo_frame_at(&f, a, v - 0.9f, &bx, &bz); prop_box(bx, f.oy + 34.0f, bz, 0.7f, 0.7f, 0.7f, 0, 1, c[0] * on, c[1] * on, c[2] * on, 0); prop_box(bx, f.oy + 24.4f, bz, 0.7f, 0.7f, 0.7f, 0, 1, c[0] * on, c[1] * on, c[2] * on, 0); }
    (void)night;
}
static void city_hoods_draw(const RetroLightingState *lighting, const float *cam) {
    static unsigned key; static int cx = 1 << 30, cz;
    if (!city_here() || g_city_look_ready != 1 || phys_scene_id != SCENE_CUSTOM_LEVEL || !g_bigo_city.built) return;
    if (key != g_bigo_city.key || cx != g_bigo_city.cbx || cz != g_bigo_city.cbz) {
        key = g_bigo_city.key; cx = g_bigo_city.cbx; cz = g_bigo_city.cbz;
        for (int i = 0; i < 49; i++) { HoodBlock *b = &g_hood[i]; b->bx = cx - 3 + i % 7; b->bz = cz - 3 + i / 7; b->plan = bigo_block_plan_of(&g_bigo_city, b->bx, b->bz); b->n = bigo_block_masses(&g_bigo_city, b->bx, b->bz, b->m); b->hb = b->n ? b->m[0].n : 0; }
    }
    CityLookLight L; L.l = lighting; city_look_light(&L); float night = city_night(&L); unsigned now_ms = SDL_GetTicks();
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_POLYGON_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D);
    prop_begin(&L, cam);
    for (int i = 0; i < 49; i++) {
        const HoodBlock *b = &g_hood[i]; int kiosk = 0; const float mid = (float)g_bigo_city.pitch * 0.5f, mx = (float)(b->bx * g_bigo_city.pitch) + mid, mz = (float)(b->bz * g_bigo_city.pitch) + mid;
        if (!prop_seen(mx, bigo_city_ground_y(&g_bigo_city, mx, mz) + 20.0f, mz, 160.0f)) continue;
        for (int k = 0; k < b->n; k++) { const BigoMass *q = &b->m[k]; switch (q->what) {
            case BIGO_MASS_ROWHOUSE: hood_rowhouse(q, night); break; case BIGO_MASS_FLATS: hood_flats(q, b->hb, night); break; case BIGO_MASS_TRAILER: hood_trailer(q, night); break;
            case BIGO_MASS_STORAGE: hood_storage(q, b->hb); break; case BIGO_MASS_OFFICE: hood_office(q, night); break; case BIGO_MASS_MOTEL: hood_motel(q, b->hb, night); break; case BIGO_MASS_POOL: hood_pool(q, night, now_ms); break; case BIGO_MASS_KIOSK: hood_kiosk(q); kiosk = 1; break; default: break; } }
        if (b->plan == BIGO_PLAN_GREEN) { float r[4]; bigo_block_rect(&g_bigo_city, b->bx, b->bz, 1, r); hood_green(b->bx, b->bz, (r[0] + r[2]) * 0.5f, (r[1] + r[3]) * 0.5f, kiosk); }
        hood_sign(b, 0, night, now_ms);
    }
    prop_flush(1.6f);
    for (int i = 0; i < 49; i++) hood_sign(&g_hood[i], 1, night, now_ms);
    glPopAttrib();
}
#endif
