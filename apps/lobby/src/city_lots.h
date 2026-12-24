/* city_lots.h -- houses, the petrol station and the supermarket, dressed: what bigo_lots.c put boxes for, this draws the rest of.
 *
 * Founder 2026-12-24, with a painting. Lawns with a pavement round them, paths and driveways; windows, doors, gables and corner boards;
 * the canopy's stripe, the pumps' faces, neon over the shops, white lines on the tarmac. Drawing only: the boxes are the level's, and
 * when somebody has shot a wall of a house away its windows go with it. Same arrays as city_props.h. */
#ifndef CITY_LOTS_H
#define CITY_LOTS_H

int bigo_house_siding_pm(int, int);                                /* bigo_city_rules.prn */
void draw_string(const char *str, float x, float y, float size);   /* the 5x7 font */

typedef struct { int houses, strip; BigoHouse house[BIGO_HOUSES_MAX]; short body[BIGO_HOUSES_MAX]; BigoStrip lot; float x, z; } CityLot;   /* body: the box to watch */
static CityLot g_lot[49];

/* a flat thing on a wall or on the ground of a frame: u0..u1 along it. On the plane v (front or back wall), or on u (a side wall) */
static void lot_rect(const BigoFrame *f, float v, float u0, float u1, float y0, float y1, const float rgb[3], int lit) {
    float p[4][3];
    bigo_frame_at(f, u0, v, &p[0][0], &p[0][2]); bigo_frame_at(f, u1, v, &p[1][0], &p[1][2]);
    p[0][1] = p[1][1] = f->oy + y0; memcpy(p[2], p[1], sizeof p[2]); memcpy(p[3], p[0], sizeof p[3]); p[2][1] = p[3][1] = f->oy + y1;
    prop_quad(p[1], p[0], p[3], p[2], rgb, lit);
}
/* the same facing the back (away from the street), and facing the sides */
static void lot_rect_back(const BigoFrame *f, float v, float u0, float u1, float y0, float y1, const float rgb[3], int lit) {
    float p[4][3];
    bigo_frame_at(f, u0, v, &p[0][0], &p[0][2]); bigo_frame_at(f, u1, v, &p[1][0], &p[1][2]);
    p[0][1] = p[1][1] = f->oy + y0; memcpy(p[2], p[1], sizeof p[2]); memcpy(p[3], p[0], sizeof p[3]); p[2][1] = p[3][1] = f->oy + y1;
    prop_quad(p[0], p[1], p[2], p[3], rgb, lit);
}
static void lot_rect_side(const BigoFrame *f, float u, float v0, float v1, float y0, float y1, int right, const float rgb[3], int lit) {
    float p[4][3];
    bigo_frame_at(f, u, v0, &p[0][0], &p[0][2]); bigo_frame_at(f, u, v1, &p[1][0], &p[1][2]);
    p[0][1] = p[1][1] = f->oy + y0; memcpy(p[2], p[1], sizeof p[2]); memcpy(p[3], p[0], sizeof p[3]); p[2][1] = p[3][1] = f->oy + y1;
    if (right) prop_quad(p[1], p[0], p[3], p[2], rgb, lit); else prop_quad(p[0], p[1], p[2], p[3], rgb, lit);
}
static float lot_far(const BigoFrame *f, float u, float v) { float x, z; bigo_frame_at(f, u, v, &x, &z); x -= g_prop_cam[0]; z -= g_prop_cam[2]; return sqrtf(x * x + z * z); }

/* a house somebody has shot at: what is left of its walls. NULL = it is whole */
static short g_lot_left[700]; static int g_lot_left_n = -1;
static void lot_look_at(const BigoHouse *h) {
    float x, z, r = (h->w > h->d ? h->w : h->d) * 0.5f + 14.0f; int broken = 0;
    g_lot_left_n = -1;
    if (map_count <= g_custom_level_authored + 1) return;
    bigo_frame_at(&h->at, h->u, h->v + h->d * 0.5f, &x, &z);
    for (int i = 1; i <= g_custom_level_authored && !broken; i++) broken = g_custom_level_hidden[i] && fabsf(map_geo[i].x - x) < r && fabsf(map_geo[i].z - z) < r && map_geo[i].y > h->at.oy;
    if (!broken) return;
    g_lot_left_n = 0;
    for (int i = 1; i < map_count && i < CUSTOM_LEVEL_SLOT_CAP && g_lot_left_n < 700; i++)
        if (!g_custom_level_hidden[i] && fabsf(map_geo[i].x - x) < r && fabsf(map_geo[i].z - z) < r && map_geo[i].y > h->at.oy) g_lot_left[g_lot_left_n++] = (short)i;
}
/* is there still wall here? (u, v) on its face; in_u, in_v: the way in */
static int lot_wall(const BigoFrame *f, float u, float v, float y, float in_u, float in_v) {
    float x, z;
    if (g_lot_left_n < 0) return 1;
    bigo_frame_at(f, u + in_u * 0.35f, v + in_v * 0.35f, &x, &z);
    for (int k = 0; k < g_lot_left_n; k++) { const Box *b = &map_geo[g_lot_left[k]]; if (fabsf(x - b->x) <= b->w * 0.5f && fabsf(z - b->z) <= b->d * 0.5f && fabsf(f->oy + y - b->y) <= b->h * 0.5f) return 1; }
    return 0;
}

/* a sash window: frame, glass with the sky in it, the bars. where: 0 front (at v), 1 back (at v), 2 the +u side (at u), 3 the -u side */
static void lot_window(const BigoFrame *f, int where, float at, float mid, float y, float w, float h, float dist, float night, unsigned hh) {
    static const float frame[3] = { 0.93f, 0.92f, 0.88f }, dark[3] = { 0.15f, 0.19f, 0.23f }, sky[3] = { 0.38f, 0.47f, 0.52f }, warm[3] = { 1.0f, 0.80f, 0.42f };
    float o = where == 1 || where == 2 ? 0.10f : -0.10f, lit = night > 0.4f && prop_deal(hh, 31) < 0.42f;
    for (int e = -1; e <= 1; e++) {       /* its middle and two corners */
        float s = mid + (float)e * w * 0.45f, h_ = y + h * (0.5f + 0.45f * (float)e);
        if (!(where < 2 ? lot_wall(f, s, at, h_, 0, where ? -1.0f : 1.0f) : lot_wall(f, at, s, h_, where == 2 ? -1.0f : 1.0f, 0))) return;
    }
    #define PANE(OUT, M, HW, Y0, Y1, C, L) do { if (where == 0) lot_rect(f, at + o * (OUT), (M) - (HW), (M) + (HW), Y0, Y1, C, L); else if (where == 1) lot_rect_back(f, at + o * (OUT), (M) - (HW), (M) + (HW), Y0, Y1, C, L); \
        else lot_rect_side(f, at + o * (OUT), (M) - (HW), (M) + (HW), Y0, Y1, where == 2, C, L); } while (0)
    if (dist < 260.0f) PANE(1.0f, mid, w * 0.5f + 0.45f, y - 0.45f, y + h + 0.45f, frame, 1);
    PANE(1.6f, mid, w * 0.5f, y, y + h, lit ? warm : dark, !lit);
    if (dist > 170.0f) return;
    if (!lit) PANE(2.0f, mid, w * 0.5f - 0.25f, y + h * 0.55f, y + h - 0.25f, sky, 1);
    PANE(2.4f, mid, w * 0.5f, y + h * 0.48f, y + h * 0.48f + 0.35f, frame, 1); PANE(2.4f, mid, 0.14f, y, y + h, frame, 1);
    if (dist < 120.0f) PANE(3.2f, mid, w * 0.5f + 0.8f, y - 0.95f, y - 0.45f, frame, 1);                       /* the sill */
    #undef PANE
}
static void lot_door(const BigoFrame *f, float v, float u, float w, float h, const float rgb[3], int back) {
    static const float frame[3] = { 0.93f, 0.92f, 0.88f }, brass[3] = { 0.80f, 0.64f, 0.24f }, glass[3] = { 0.20f, 0.26f, 0.30f };
    if (!lot_wall(f, u, v, h * 0.5f, 0, back ? -1.0f : 1.0f)) return;
    float o = back ? 0.1f : -0.1f; void (*r)(const BigoFrame *, float, float, float, float, float, const float *, int) = back ? lot_rect_back : lot_rect;
    r(f, v + o, u - w * 0.5f - 0.5f, u + w * 0.5f + 0.5f, 0, h + 0.5f, frame, 1); r(f, v + o * 1.7f, u - w * 0.5f, u + w * 0.5f, 0, h, rgb, 1);
    r(f, v + o * 2.3f, u - w * 0.28f, u + w * 0.28f, h * 0.62f, h * 0.90f, glass, 1); r(f, v + o * 2.6f, u + w * 0.32f, u + w * 0.42f, h * 0.42f, h * 0.48f, brass, 1);
}

static void city_house(const BigoHouse *q, int whole, float night) {
    static const float trim[3] = { 0.93f, 0.92f, 0.88f }, door[5][3] = { { 0.62f, 0.16f, 0.14f }, { 0.14f, 0.30f, 0.44f }, { 0.20f, 0.36f, 0.24f }, { 0.36f, 0.24f, 0.16f }, { 0.80f, 0.62f, 0.20f } }, white[3] = { 0.88f, 0.87f, 0.84f };
    const BigoFrame *f = &q->at;
    float dist = lot_far(f, q->u, q->v + q->d * 0.5f), u0 = q->u - q->w * 0.5f, u1 = q->u + q->w * 0.5f, v0 = q->v, v1 = q->v + q->d, vm = (v0 + v1) * 0.5f, side[3], k[3];
    if (dist > 560.0f) return;
    for (int i = 0; i < 3; i++) side[i] = (float)bigo_house_siding_pm(q->siding, i) * 0.00094f;
    /* the gables: boards, where the roof's own sides would show shingles */
    for (int e = 0; e < 2; e++) {
        float a[3], b[3], c[3], rise = q->ridge - q->eaves - 0.9f; int swap;
        if (q->across) { float v = e ? v1 + 1.68f : v0 - 1.68f, x = q->w * 0.5f; bigo_frame_at(f, q->u - x, v, &a[0], &a[2]); bigo_frame_at(f, q->u + x, v, &b[0], &b[2]); bigo_frame_at(f, q->u, v, &c[0], &c[2]); swap = !e; }
        else { float u = e ? u1 + 1.68f : u0 - 1.68f, x = q->d * 0.5f; bigo_frame_at(f, u, vm - x, &a[0], &a[2]); bigo_frame_at(f, u, vm + x, &b[0], &b[2]); bigo_frame_at(f, u, vm, &c[0], &c[2]); swap = e; }
        a[1] = b[1] = f->oy + q->eaves + 0.05f; c[1] = f->oy + q->eaves + rise;
        float n[3] = { (b[1] - a[1]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[1] - a[1]), 0, (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) }, l = sqrtf(n[0] * n[0] + n[2] * n[2]);
        if (l < 1e-6f) continue;
        if (swap) { n[0] = -n[0]; n[2] = -n[2]; }
        prop_shade(n[0] / l, 0, n[2] / l, side, k); prop_tri(a, b, c, k, k, k);
        if (dist < 230.0f && q->ridge - q->eaves > 7.0f) {        /* a small round-topped window in it */
            static const float dark[3] = { 0.16f, 0.19f, 0.22f };
            if (q->across) { if (e) { lot_rect_back(f, v1 + 1.76f, q->u - 1.9f, q->u + 1.9f, q->eaves + 1.6f, q->eaves + 5.0f, trim, 1); lot_rect_back(f, v1 + 1.84f, q->u - 1.4f, q->u + 1.4f, q->eaves + 2.1f, q->eaves + 4.5f, dark, 1); }
                             else { lot_rect(f, v0 - 1.76f, q->u - 1.9f, q->u + 1.9f, q->eaves + 1.6f, q->eaves + 5.0f, trim, 1); lot_rect(f, v0 - 1.84f, q->u - 1.4f, q->u + 1.4f, q->eaves + 2.1f, q->eaves + 4.5f, dark, 1); } }
            else { lot_rect_side(f, e ? u1 + 1.76f : u0 - 1.76f, vm - 1.9f, vm + 1.9f, q->eaves + 1.6f, q->eaves + 5.0f, e, trim, 1); lot_rect_side(f, e ? u1 + 1.84f : u0 - 1.84f, vm - 1.4f, vm + 1.4f, q->eaves + 2.1f, q->eaves + 4.5f, e, dark, 1); }
        }
    }
    if (dist < 330.0f) {      /* the edge of the roof: a white board all round under it */
        float o = 1.66f, y0 = q->eaves - 0.35f, y1 = q->eaves + 0.55f;
        lot_rect(f, v0 - o, u0 - 1.6f, u1 + 1.6f, y0, y1, trim, 1); lot_rect_back(f, v1 + o, u0 - 1.6f, u1 + 1.6f, y0, y1, trim, 1);
        lot_rect_side(f, u1 + o, v0 - 1.6f, v1 + 1.6f, y0, y1, 1, trim, 1); lot_rect_side(f, u0 - o, v0 - 1.6f, v1 + 1.6f, y0, y1, 0, trim, 1);
    }
    if (!whole) return;
    lot_look_at(q);
    float ww = 4.4f, wh = 6.0f, cols = q->w > 29.0f ? 3.0f : 2.0f;
    for (int s = 0; s < q->storeys; s++) {
        float y = s ? 14.0f : 3.2f;
        for (int i = 0; i < (int)cols; i++) {
            float u = u0 + q->w * ((float)i + 0.5f) / cols; unsigned h = q->h + (unsigned)(s * 31 + i * 7);
            if (s || fabsf(u - q->door) > 5.8f) lot_window(f, 0, v0, u, y, ww, wh, dist, night, h);
            float back = q->u + (q->u - q->door);
            if (s || fabsf(u - back) > 5.8f) lot_window(f, 1, v1, u, y, ww, wh, dist, night, h + 90u);
        }
        for (int e = 0; e < 2; e++) for (int i = 0; i < 2; i++) {
            if (!s && q->garage == (e ? 1 : -1)) continue;
            lot_window(f, e ? 2 : 3, e ? u1 : u0, v0 + q->d * (0.28f + 0.44f * (float)i), y, ww * 0.9f, wh, dist, night, q->h + (unsigned)(s * 17 + i * 5 + e * 3 + 200));
        }
    }
    const float *dc = door[q->h % 5u];
    if (!q->open) { lot_door(f, v0, q->door, 4.6f, 8.6f, dc, 0); lot_door(f, v1, q->u + (q->u - q->door), 4.6f, 8.6f, dc, 1); }
    else if (dist < 200.0f) for (int e = 0; e < 2; e++) {      /* the doorway's frame; nobody shut the door */
        float u = e ? q->u + (q->u - q->door) : q->door; void (*r)(const BigoFrame *, float, float, float, float, float, const float *, int) = e ? lot_rect_back : lot_rect; float v = e ? v1 + 0.1f : v0 - 0.1f;
        r(f, v, u - 3.9f, u - 3.25f, 0, 9.9f, trim, 1); r(f, v, u + 3.25f, u + 3.9f, 0, 9.9f, trim, 1); r(f, v, u - 3.9f, u + 3.9f, 9.2f, 9.9f, trim, 1);
    }
    if (dist < 240.0f && g_lot_left_n < 0) for (int e = 0; e < 2; e++) {           /* corner boards */
        float u = e ? u1 : u0, in = e ? -0.9f : 0.9f;
        lot_rect(f, v0 - 0.08f, fminf(u, u + in), fmaxf(u, u + in), 0, q->eaves, trim, 1); lot_rect_back(f, v1 + 0.08f, fminf(u, u + in), fmaxf(u, u + in), 0, q->eaves, trim, 1);
        lot_rect_side(f, u + (e ? 0.08f : -0.08f), v0, v0 + 0.9f, 0, q->eaves, e, trim, 1); lot_rect_side(f, u + (e ? 0.08f : -0.08f), v1 - 0.9f, v1, 0, q->eaves, e, trim, 1);
    }
    if (q->garage && lot_wall(f, q->gu, q->gv, 4.0f, 0, 1.0f)) {
        lot_rect(f, q->gv - 0.1f, q->gu - 5.0f, q->gu + 5.0f, 0, 8.4f, trim, 1); lot_rect(f, q->gv - 0.18f, q->gu - 4.5f, q->gu + 4.5f, 0, 7.9f, white, 1);
        if (dist < 160.0f) { static const float seam[3] = { 0.60f, 0.60f, 0.58f }; for (int i = 1; i < 4; i++) lot_rect(f, q->gv - 0.24f, q->gu - 4.5f, q->gu + 4.5f, 1.97f * (float)i - 0.12f, 1.97f * (float)i + 0.08f, seam, 1); }
    }
    if (dist < 150.0f) {      /* the letter box, at the end of the path */
        float x, z, s = 0, c = 1; bigo_frame_at(f, q->door + 4.6f, 1.6f, &x, &z); if (f->face & 1) { s = 1; c = 0; }
        prop_box(x, f->oy + 1.7f, z, 0.35f, 3.4f, 0.35f, s, c, 0.45f, 0.33f, 0.22f, 1); prop_box(x, f->oy + 3.8f, z, 1.1f, 1.1f, 2.0f, s, c, 0.30f, 0.34f, 0.42f, 1);
    }
}

/* writing on a wall that looks out to the street: glowing, with the glow round it when it is dark */
static void lot_sign(const BigoFrame *f, float u, float v, float y, float size, const char *s, float r, float g, float b) {
    float w = (float)strlen(s) * 6.0f * size - size, x, z;
    bigo_frame_at(f, u, v, &x, &z);
    glPushMatrix();
    glTranslatef(x, f->oy + y, z); glRotatef(bigo_frame_out(f), 0, 1, 0);
    glLineWidth(3.0f); glColor3f(r * 0.30f, g * 0.30f, b * 0.30f); draw_string(s, -w * 0.5f + size * 0.5f, -size * 0.5f, size);
    glTranslatef(0, 0, 0.12f); glColor3f(r, g, b); draw_string(s, -w * 0.5f, 0, size);
    glPopMatrix();
}
static void city_strip(const BigoStrip *q, float night) {
    static const float red[3] = { 0.82f, 0.20f, 0.13f }, cream[3] = { 0.95f, 0.93f, 0.86f }, glow[3] = { 1.0f, 0.97f, 0.85f }, dark[3] = { 0.12f, 0.15f, 0.18f }, sky[3] = { 0.34f, 0.44f, 0.50f }, steel[3] = { 0.62f, 0.64f, 0.66f };
    static const float cyan[3] = { 0.20f, 0.95f, 1.0f }, pink[3] = { 1.0f, 0.25f, 0.70f };
    const BigoFrame *f = &q->at;
    if (q->plan == BIGO_PLAN_PETROL && lot_far(f, q->cu, q->cv) < 520.0f) {       /* the canopy: a red band round it, light under it */
        float u0 = q->cu - q->cw * 0.5f, u1 = q->cu + q->cw * 0.5f, v0 = q->cv - q->cd * 0.5f, v1 = q->cv + q->cd * 0.5f, y = q->ch;
        for (int i = 0; i < 2; i++) { const float *c = i ? red : cream; float a = y + (i ? 0.7f : -0.05f), b = y + (i ? 1.9f : 2.7f), o = i ? 0.16f : 0.08f;
            lot_rect(f, v0 - o, u0 - o, u1 + o, a, b, c, 1); lot_rect_back(f, v1 + o, u0 - o, u1 + o, a, b, c, 1); lot_rect_side(f, u1 + o, v0 - o, v1 + o, a, b, 1, c, 1); lot_rect_side(f, u0 - o, v0 - o, v1 + o, a, b, 0, c, 1); }
        for (int i = 0; i < 6; i++) { float u = u0 + q->cw * ((float)(i % 3) + 0.5f) / 3.0f, v = v0 + q->cd * ((float)(i / 3) + 0.5f) / 2.0f, x, z; bigo_frame_at(f, u, v, &x, &z); prop_box(x, f->oy + y - 0.15f, z, 4.5f, 0.3f, 4.5f, 0, 1, glow[0], glow[1], glow[2], 0); }
    }
    if (q->row_n && lot_far(f, q->row_u, q->row_v) < 420.0f) {                      /* the row at the back: five shop fronts, all shut */
        static const char *const names[8] = { "LAUNDRY", "VIDEO", "TACOS", "NAILS", "PAWN", "PIZZA", "RECORDS", "DONUTS" };
        float each = q->row_w / (float)q->row_n, v = q->row_v - 0.1f;
        for (int i = 0; i < q->row_n; i++) {
            float a = q->row_u - q->row_w * 0.5f + each * (float)i; unsigned h = q->h ^ (unsigned)i * 2654435761u;
            lot_rect(f, v, a + 2.0f, a + each - 2.0f, 1.2f, 9.2f, steel, 1); lot_rect(f, v - 0.1f, a + 2.5f, a + each * 0.62f, 1.7f, 8.7f, dark, 1); lot_rect(f, v - 0.1f, a + each * 0.66f, a + each - 2.5f, 0.2f, 8.7f, dark, 1);
            lot_rect(f, v - 0.2f, a + 3.2f, a + each * 0.58f, 5.6f, 8.2f, sky, 1); (void)h; (void)names;
        }
    }
    for (int i = 0; i < q->pumps && q->plan == BIGO_PLAN_PETROL; i++) {
        float d = lot_far(f, q->pu[i], q->pv[i]); if (d > 170.0f) continue;
        int gone = 0; float x, z; bigo_frame_at(f, q->pu[i], q->pv[i], &x, &z);
        for (int k = 0; k < g_bigo_city.pump_count; k++) if (fabsf(g_bigo_city.pumps[k].x - x) < 0.5f && fabsf(g_bigo_city.pumps[k].z - z) < 0.5f) gone = g_bigo_city.pumps[k].gone;
        if (gone) continue;
        for (int e = 0; e < 2; e++) {
            void (*r)(const BigoFrame *, float, float, float, float, float, const float *, int) = e ? lot_rect_back : lot_rect; float v = q->pv[i] + (e ? 1.0f : -1.0f), o = e ? 0.08f : -0.08f, u = q->pu[i];
            r(f, v, u - 1.0f, u + 1.0f, 3.3f, 4.9f, dark, 1); r(f, v + o, u - 0.8f, u + 0.8f, 4.0f, 4.7f, cyan, 0); r(f, v, u - 1.0f, u + 1.0f, 1.0f, 2.9f, i & 1 ? cream : red, 1);
        }
        static const float hose[3] = { 0.06f, 0.06f, 0.07f };
        for (int e = -1; e <= 1; e += 2) { float ax, az, bx, bz; bigo_frame_at(f, q->pu[i] + 1.4f * (float)e, q->pv[i], &ax, &az); bigo_frame_at(f, q->pu[i] + 2.1f * (float)e, q->pv[i] + 0.4f, &bx, &bz);
            prop_line(ax, f->oy + 4.6f, az, bx, f->oy + 1.2f, bz, hose); prop_line(bx, f->oy + 1.2f, bz, ax, f->oy + 2.8f, az, hose); }
    }
    for (int i = 0; i < q->shops; i++) {
        const BigoShop *s = &q->shop[i]; float d = lot_far(f, s->u, s->v), u0 = s->u - s->w * 0.5f, u1 = s->u + s->w * 0.5f;
        if (d > 520.0f) continue;
        int far_ = abs(bigo_city_block_of(&g_bigo_city, f->ox) - g_bigo_city.cbx) > 1 || abs(bigo_city_block_of(&g_bigo_city, f->oz) - g_bigo_city.cbz) > 1;
        if (far_) { lot_rect(f, s->v - 0.1f, u0 + 2, u1 - 2, 1.6f, 9.4f, dark, 1); lot_rect(f, s->v - 0.2f, u0 + 3, u1 - 3, 5.4f, 9.0f, sky, 1); }
        const float *band = s->sign == BIGO_SIGN_PARTY ? pink : s->sign == BIGO_SIGN_FOOD ? red : red;
        lot_rect(f, s->v - 0.12f, u0, u1, s->h - 1.5f, s->h - 0.4f, band, s->sign != BIGO_SIGN_PARTY); lot_rect_side(f, u1 + 0.12f, s->v, s->v + s->d, s->h - 1.5f, s->h - 0.4f, 1, band, 1); lot_rect_side(f, u0 - 0.12f, s->v, s->v + s->d, s->h - 1.5f, s->h - 0.4f, 0, band, 1);
        if (s->sign == BIGO_SIGN_PARTY) { lot_rect(f, s->v - 0.14f, u0, u1, 9.7f, 10.1f, cyan, 0); lot_rect(f, s->v - 0.14f, u0, u0 + 0.4f, 0, 10.0f, cyan, 0); lot_rect(f, s->v - 0.14f, u1 - 0.4f, u1, 0, 10.0f, cyan, 0); }
        if (s->sign == BIGO_SIGN_FOOD) lot_rect(f, s->v - 0.3f, s->u - 34, s->u + 34, 11.2f, 17.4f, cream, 1);
    }
    if (q->plan == BIGO_PLAN_PETROL) {        /* the price, on a pole by the street */
        float x, z, s = f->face & 1 ? 1.0f : 0.0f, c = f->face & 1 ? 0.0f : 1.0f; bigo_frame_at(f, -70.0f, 3.0f, &x, &z);
        prop_post(x, f->oy, f->oy + 22.0f, z, 0.6f, 0.6f, 6, 0.55f, 0.56f, 0.58f); prop_box(x, f->oy + 26.0f, z, 15.0f, 9.0f, 1.2f, s, c, red[0], red[1], red[2], 1); prop_box(x, f->oy + 19.4f, z, 12.0f, 4.0f, 1.0f, s, c, 0.10f, 0.10f, 0.12f, 1);
    }
    (void)night;
}
static void city_strip_signs(const BigoStrip *q) {
    const BigoFrame *f = &q->at;
    if (q->plan == BIGO_PLAN_PETROL) {
        lot_sign(f, -70.0f, 2.3f, 28.6f, 0.62f, "GAS-O", 1.0f, 0.95f, 0.80f); lot_sign(f, -70.0f, 2.4f, 20.6f, 0.36f, "2.19 9", 1.0f, 0.62f, 0.15f);
        if (lot_far(f, q->cu, 20.0f) < 330.0f) lot_sign(f, q->cu, q->cv - q->cd * 0.5f - 0.3f, q->ch + 1.75f, 0.20f, "GAS-O     GAS-O     GAS-O", 1, 1, 1);
        static const char *const names[8] = { "LAUNDRY", "VIDEO", "TACOS", "NAILS", "PAWN", "PIZZA", "RECORDS", "DONUTS" };
        static const float neon[4][3] = { { 0.20f, 0.95f, 1.0f }, { 1.0f, 0.30f, 0.70f }, { 1.0f, 0.80f, 0.25f }, { 0.45f, 1.0f, 0.45f } };
        float each = q->row_w / (float)q->row_n;
        for (int i = 0; i < q->row_n && lot_far(f, q->row_u, q->row_v) < 300.0f; i++) { unsigned h = (q->h >> 4) + (unsigned)i * 3u; const float *c = neon[(h + (unsigned)i) & 3u]; lot_sign(f, q->row_u - q->row_w * 0.5f + each * ((float)i + 0.5f), q->row_v - 5.4f, 13.6f, 0.36f, names[h % 8u], c[0], c[1], c[2]); }
    }
    for (int i = 0; i < q->shops; i++) {
        const BigoShop *s = &q->shop[i];
        if (lot_far(f, s->u, s->v) > 420.0f) continue;
        if (s->sign == BIGO_SIGN_PETROL) lot_sign(f, s->u, s->v - 0.3f, 11.6f, 0.26f, "O-MART   OPEN 24 HOURS", 0.80f, 0.16f, 0.10f);
        else if (s->sign == BIGO_SIGN_PARTY) { lot_sign(f, s->u, s->v - 0.4f, 13.1f, 0.42f, "PARTY O", 1.0f, 0.35f, 0.78f); lot_sign(f, s->u - 13.0f, s->v - 0.5f, 8.0f, 0.20f, "SNACKS  ICE", 0.25f, 0.95f, 1.0f); lot_sign(f, s->u + 13.0f, s->v - 0.5f, 8.0f, 0.24f, "OPEN", 1.0f, 0.30f, 0.30f); }
        else if (s->sign == BIGO_SIGN_FOOD) lot_sign(f, s->u, s->v - 0.5f, 16.6f, 0.62f, "BIG O FOODS", 0.80f, 0.16f, 0.10f);
    }
}

/* the ground, textured: pavements round the block, driveways, paths; and the white lines */
static void lot_flat(const BigoFrame *f, float u0, float u1, float v0, float v1, float up, float d) {
    float x[2], z[2]; bigo_frame_at(f, u0, v0, &x[0], &z[0]); bigo_frame_at(f, u1, v1, &x[1], &z[1]);
    city_look_flat(fminf(x[0], x[1]), fminf(z[0], z[1]), fmaxf(x[0], x[1]), fmaxf(z[0], z[1]), f->oy + up, d);
}
static void city_lot_ground(const CityLot *q, const CityLookLight *L, float half, float side) {
    float y = q->houses ? q->house[0].at.oy : q->lot.at.oy, x0 = q->x - half, x1 = q->x + half, z0 = q->z - half, z1 = q->z + half, d = 1.0f / 18.0f;
    glBindTexture(GL_TEXTURE_2D, g_city_pavement_tex.tex_id); glBegin(GL_QUADS);
    glColor3f(L->lit[0][0] * 0.98f, L->lit[0][1] * 0.97f, L->lit[0][2] * 0.95f);
    city_look_flat(x0, z0, x1, z0 + side, y + 0.03f, d); city_look_flat(x0, z1 - side, x1, z1, y + 0.03f, d); city_look_flat(x0, z0 + side, x0 + side, z1 - side, y + 0.03f, d); city_look_flat(x1 - side, z0 + side, x1, z1 - side, y + 0.03f, d);
    for (int i = 0; i < q->houses; i++) {
        const BigoHouse *h = &q->house[i];
        lot_flat(&h->at, h->door - 2.2f, h->door + 2.2f, 0, h->v, 0.05f, d);                                         /* the path to the door */
        if (h->porch) { float pw = h->w * 0.31f, pu = h->door + (h->u - h->door) * 0.5f; lot_flat(&h->at, pu - pw, pu + pw, h->v - 6.8f, h->v, 0.06f, d); }
        lot_flat(&h->at, h->gu - 5.4f, h->gu + 5.4f, -side, h->garage ? h->gv : h->v + 12.0f, 0.05f, d);               /* the driveway */
    }
    glEnd();
    if (q->houses) {                                /* the alley between the yards */
        const BigoFrame *f = &q->house[0].at; float a = q->house[0].lot_d;
        glBindTexture(GL_TEXTURE_2D, g_city_asphalt_tex.tex_id); glBegin(GL_QUADS); glColor3f(L->lit[0][0] * 0.95f, L->lit[0][1] * 0.95f, L->lit[0][2] * 0.95f);
        float o = -q->house[0].lot_w * 0.5f; lot_flat(f, o - side, o + 2.0f * half - side, a, a + 10.0f, 0.04f, 1.0f / 20.0f);
        glEnd();
    }
}
static void city_lot_paint(const BigoStrip *s, const CityLookLight *L) {
    const BigoFrame *f = &s->at; float k = 1.02f;
    glColor3f(L->lit[0][0] * k, L->lit[0][1] * k, L->lit[0][2] * k * 0.96f);
    for (int i = 0; i < s->bays; i++) {
        float u = s->bay[i].u, v = s->bay[i].v;
        if (lot_far(f, u, v) > 260.0f) continue;
        lot_flat(f, u - 4.4f, u - 4.1f, v - 7.0f, v + 7.0f, 0.05f, 1.0f / 9.0f); lot_flat(f, u + 4.1f, u + 4.4f, v - 7.0f, v + 7.0f, 0.05f, 1.0f / 9.0f);
    }
    if (s->plan == BIGO_PLAN_PETROL) for (int i = 0; i < 9; i++) lot_flat(f, s->cu - s->cw * 0.5f + 7.0f * (float)i, s->cu - s->cw * 0.5f + 7.0f * (float)i + 3.5f, s->cv - 0.5f, s->cv + 0.5f, 0.05f, 1.0f / 9.0f);
    else for (int i = 0; i < 9; i++) lot_flat(f, -14.0f + 3.6f * (float)i, -12.2f + 3.6f * (float)i, 86.0f, 93.0f, 0.05f, 1.0f / 9.0f);       /* across to the door */
    /* the wheel stops */
}

static void city_lots_draw(const RetroLightingState *lighting, const float *cam) {
    static unsigned seed; static int cx = 1 << 30, cz, seen = -1;
    if (!g_bigo_active || g_city_look_ready != 1 || phys_scene_id != SCENE_CUSTOM_LEVEL || !g_bigo_city.built) return;
    const float pitch = (float)g_bigo_city.pitch, half = (float)g_bigo_city.block * 0.5f, side = (half * 2.0f - (float)(g_bigo_city.block - 16)) * 0.5f;
    if (seed != g_bigo_city.seed || cx != g_bigo_city.cbx || cz != g_bigo_city.cbz) {
        seed = g_bigo_city.seed; cx = g_bigo_city.cbx; cz = g_bigo_city.cbz; seen = -1;
        for (int i = 0; i < 49; i++) {
            CityLot *q = &g_lot[i]; int bx = cx - 3 + i % 7, bz = cz - 3 + i / 7;
            q->houses = bigo_block_houses(&g_bigo_city, bx, bz, q->house); q->strip = q->houses ? 0 : bigo_block_strip(&g_bigo_city, bx, bz, &q->lot);
            q->x = (float)bx * pitch + (float)g_bigo_city.street * 0.5f + half; q->z = (float)bz * pitch + (float)g_bigo_city.street * 0.5f + half;
        }
    }
    if (seen != g_bigo_refreshes) {                  /* which box is each house's body: when it has been shot through, its windows go */
        seen = g_bigo_refreshes;
        for (int i = 0; i < 49; i++) for (int k = 0; k < g_lot[i].houses; k++) {
            const BigoHouse *h = &g_lot[i].house[k]; float x, z; g_lot[i].body[k] = 0;
            bigo_frame_at(&h->at, h->u, h->v + h->d * 0.5f, &x, &z);
            for (int j = 1; j <= g_custom_level_authored && !g_lot[i].body[k]; j++) { const Box *b = &map_geo[j]; if (fabsf(b->x - x) < 0.1f && fabsf(b->z - z) < 0.1f && b->h > 0.4f && b->w > 20.0f && b->d > 20.0f && b->y > h->at.oy) g_lot[i].body[k] = (short)j; }
        }
    }
    CityLookLight L; L.l = lighting; city_look_light(&L);
    float night = city_night(&L);
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_POLYGON_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.5f, -3.0f);
    for (int i = 0; i < 49; i++) if ((g_lot[i].houses || g_lot[i].strip) && fabsf(g_lot[i].x - cam[0]) < 520.0f && fabsf(g_lot[i].z - cam[2]) < 520.0f) city_lot_ground(&g_lot[i], &L, half, side);
    glBindTexture(GL_TEXTURE_2D, g_city_pavement_tex.tex_id); glPolygonOffset(-2.0f, -4.0f); glBegin(GL_QUADS);
    for (int i = 0; i < 49; i++) if (g_lot[i].strip) city_lot_paint(&g_lot[i].lot, &L);
    glEnd();
    glDisable(GL_POLYGON_OFFSET_FILL); glDisable(GL_TEXTURE_2D);
    prop_begin(&L, cam);
    for (int i = 0; i < 49; i++) {
        for (int k = 0; k < g_lot[i].houses; k++) {
            BigoHouse h = g_lot[i].house[k]; int j = g_lot[i].body[k];
            if (abs(i % 7 - 3) > 1 || abs(i / 7 - 3) > 1) h.open = 0;         /* as bigo_lots.c has it */
            city_house(&h, j, night);
        }
        if (g_lot[i].strip) city_strip(&g_lot[i].lot, night);
    }
    prop_flush(1.5f);
    for (int i = 0; i < 49; i++) if (g_lot[i].strip) city_strip_signs(&g_lot[i].lot);
    glPopAttrib();
}
#endif
