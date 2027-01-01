/* city_tall.h -- the city's rows of shops and its towers: windows, shop fronts, awnings, fire escapes, and what stands on the roofs.
 *
 * Founder 2026-12-24, with a painting: a neon store on the corner, brick and glass downtown, water tanks on legs. The boxes are
 * packages/world/bigo_lots.c's (rows) and bigo_city.c's (towers); this lays the windows over them, a storey every 12 units from the ground
 * up, whole bays from corner to corner, and lights some of them after dark. A wall that has been shot through keeps the windows that
 * are left. Drawing only, like city_look.h. */
#ifndef CITY_TALL_H
#define CITY_TALL_H

int bigo_roof_tank_pct(void);
#include "city_door.h"
#include "../../../packages/world/bigo_hoods.h"
char *bigo_shop_name(int); int bigo_shop_style(int);

/* one side of box b as part of `whole`, which stands on `foot`: u in bays from whole's corner, v in storeys from the foot */
static void tall_face(const Box *b, const Box *whole, int face, float foot, float from, float o, float bay) {
    float y0 = fmaxf(b->y - b->h * 0.5f, foot + from), y1 = b->y + b->h * 0.5f;
    if (y1 <= y0 + 0.05f) return;
    float len = face <= 2 ? whole->w : whole->d, a0 = face <= 2 ? b->x - b->w * 0.5f : b->z - b->d * 0.5f, a1 = face <= 2 ? b->x + b->w * 0.5f : b->z + b->d * 0.5f, c0 = face <= 2 ? whole->x - len * 0.5f : whole->z - len * 0.5f;
    float n = floorf(len / bay + 0.5f); if (n < 1) n = 1;
    float off = floorf((city_look_deal(whole, face, 77)) * 4.0f) * 0.25f, k = n / len * 0.25f, u0 = (a0 - c0) * k + off, u1 = (a1 - c0) * k + off, v0 = (y0 - foot - from) / 48.0f + off, v1 = (y1 - foot - from) / 48.0f + off;
    float x0 = b->x - b->w * 0.5f - o, x1 = b->x + b->w * 0.5f + o, z0 = b->z - b->d * 0.5f - o, z1 = b->z + b->d * 0.5f + o;
    if (face <= 2) { float z = face == 1 ? z1 : z0; glTexCoord2f(u0, v0); glVertex3f(x0 + o, y0, z); glTexCoord2f(u1, v0); glVertex3f(x1 - o, y0, z); glTexCoord2f(u1, v1); glVertex3f(x1 - o, y1, z); glTexCoord2f(u0, v1); glVertex3f(x0 + o, y1, z); }
    else { float x = face == 3 ? x0 : x1; glTexCoord2f(u0, v0); glVertex3f(x, y0, z0 + o); glTexCoord2f(u1, v0); glVertex3f(x, y0, z1 - o); glTexCoord2f(u1, v1); glVertex3f(x, y1, z1 - o); glTexCoord2f(u0, v1); glVertex3f(x, y1, z0 + o); }
}
typedef struct { Box b, whole; float foot, dist, from; short i; unsigned char kind, faces; } TallBox;
static TallBox g_tall[700];

/* a box that goes all round a wall: a cornice, a lintel band */
static void tall_band(const Box *b, float y0, float y1, float o, const float rgb[3], int lit) { prop_box(b->x, (y0 + y1) * 0.5f, b->z, b->w + 2 * o, y1 - y0, b->d + 2 * o, 0, 1, rgb[0], rgb[1], rgb[2], lit); }

/* a tank on legs, and the other things people leave up there */
static void tall_roof(const BigoRoof *r, float dist, float night, unsigned now_ms) {
    static const float iron[3] = { 0.20f, 0.20f, 0.22f };
    float s = r->w < r->d ? r->w : r->d, cx = r->x + (r->h & 1u ? 0.27f : -0.27f) * r->w, cz = r->z + (r->h & 2u ? 0.27f : -0.27f) * r->d; int near_ = dist < 260.0f;
    if (r->kind == BIGO_ROOF_BRICK && s > 26.0f && (int)((r->h >> 8) % 100u) < bigo_roof_tank_pct()) {
        float y = r->y, legs = 7.0f, R = 4.4f, H = 9.5f;
        for (int k = 0; k < 4; k++) prop_box(cx + (k & 1 ? 2.8f : -2.8f), y + legs * 0.5f, cz + (k & 2 ? 2.8f : -2.8f), 0.5f, legs, 0.5f, 0, 1, iron[0], iron[1], iron[2], 1);
        if (near_) for (int k = 0; k < 4; k++) { float a = k & 1 ? 2.8f : -2.8f, b = k & 2 ? 2.8f : -2.8f; prop_line(cx + a, y + 0.4f, cz + b, cx - a, y + legs, cz + b, iron); prop_line(cx + a, y + 0.4f, cz + b, cx + a, y + legs, cz - b, iron); }
        prop_box(cx, y + legs, cz, 8.0f, 0.5f, 8.0f, 0, 1, 0.30f, 0.24f, 0.18f, 1);
        prop_post(cx, y + legs + 0.2f, y + legs + H, cz, R, R * 0.96f, near_ ? 14 : 8, 0.50f, 0.36f, 0.24f); prop_post(cx, y + legs + H, y + legs + H + 3.6f, cz, R * 1.10f, 0.15f, near_ ? 14 : 8, 0.30f, 0.24f, 0.22f);
        if (near_) for (int k = 0; k < 3; k++) prop_post(cx, y + legs + 1.4f + 3.2f * (float)k, y + legs + 1.8f + 3.2f * (float)k, cz, R * 1.02f, R * 1.02f, 14, 0.22f, 0.20f, 0.20f);
    } else if (dist < 420.0f) for (int k = 0; k < 2; k++) prop_box(r->x + (k ? 0.22f : -0.20f) * r->w, r->y + 1.7f, r->z + (k ? -0.18f : 0.24f) * r->d, 6.0f, 3.4f, 5.0f, 0, 1, 0.55f, 0.57f, 0.58f, 1);
    if (r->kind != BIGO_ROOF_BRICK) {      /* a mast, and the light on it that keeps the helicopters off */
        float tall = r->kind == BIGO_ROOF_STONE ? 26.0f : 15.0f, blink = ((now_ms + (r->h & 1023u)) / 700u) & 1u ? 1.0f : 0.35f;
        prop_post(r->x, r->y, r->y + tall * 0.45f, r->z, r->kind == BIGO_ROOF_STONE ? 2.2f : 0.5f, 0.5f, 6, 0.42f, 0.43f, 0.45f); prop_post(r->x, r->y + tall * 0.45f, r->y + tall, r->z, 0.45f, 0.18f, 5, 0.42f, 0.43f, 0.45f);
        prop_box(r->x, r->y + tall + 0.5f, r->z, 1.1f, 1.1f, 1.1f, 0, 1, 0.45f + 0.55f * blink, 0.06f, 0.05f, 0); (void)night;
    }
}
/* the back stairs: a landing at every floor, a ladder between them */
static void tall_escape(const BigoFrame *f, float u, float v, float top) {
    static const float iron[3] = { 0.13f, 0.13f, 0.14f };
    for (float y = 14.0f; y + 9.0f < top; y += BIGO_FLOOR) {
        float x, z, ax, az, bx, bz, cx, cz, dx, dz; bigo_frame_at(f, u, v + 1.9f, &x, &z);
        prop_box(x, f->oy + y, z, f->face & 1 ? 3.8f : 11.0f, 0.3f, f->face & 1 ? 11.0f : 3.8f, 0, 1, iron[0], iron[1], iron[2], 1);
        bigo_frame_at(f, u - 5.4f, v + 3.7f, &ax, &az); bigo_frame_at(f, u + 5.4f, v + 3.7f, &bx, &bz); bigo_frame_at(f, u - 5.4f, v, &cx, &cz); bigo_frame_at(f, u + 5.4f, v, &dx, &dz);
        for (int k = 1; k <= 3; k++) { float h = f->oy + y + 1.2f * (float)k; prop_line(ax, h, az, bx, h, bz, iron); prop_line(ax, h, az, cx, h, cz, iron); prop_line(bx, h, bz, dx, h, dz, iron); }
        for (int k = 0; k <= 6; k++) { float t = (float)k / 6.0f; prop_line(ax + (bx - ax) * t, f->oy + y, az + (bz - az) * t, ax + (bx - ax) * t, f->oy + y + 3.6f, az + (bz - az) * t, iron); }
        if (y + BIGO_FLOOR + 9.0f < top) {      /* up to the next: a flight, slanting */
            float ex, ez, gx, gz; int way = (int)(y / BIGO_FLOOR) & 1; bigo_frame_at(f, u + (way ? 4.4f : -4.4f), v + 2.6f, &ex, &ez); bigo_frame_at(f, u + (way ? -4.0f : 4.0f), v + 2.6f, &gx, &gz);
            prop_line(ex, f->oy + y + 0.2f, ez, gx, f->oy + y + BIGO_FLOOR, gz, iron); prop_line(ex, f->oy + y + 2.6f, ez, gx, f->oy + y + BIGO_FLOOR + 2.4f, gz, iron);
            for (int k = 1; k < 8; k++) { float t = (float)k / 8.0f, sx = ex + (gx - ex) * t, sz = ez + (gz - ez) * t, w = 0.7f, px = f->face & 1 ? w : 0, pz = f->face & 1 ? 0 : w; prop_line(sx - px, f->oy + y + BIGO_FLOOR * t, sz - pz, sx + px, f->oy + y + BIGO_FLOOR * t, sz + pz, iron); }
        }
    }
}

/* ---- the shop under the flats ----------------------------------------------------------------------------------------------------- */
static const float TALL_NEON[6][3] = { { 0.20f, 0.95f, 1.0f }, { 1.0f, 0.30f, 0.70f }, { 1.0f, 0.80f, 0.25f }, { 0.45f, 1.0f, 0.45f }, { 1.0f, 0.36f, 0.22f }, { 0.98f, 0.96f, 0.90f } };
static void tall_shop(const BigoRowUnit *q, int open, float night) {
    static const float dark[3] = { 0.11f, 0.14f, 0.17f }, sky[3] = { 0.32f, 0.42f, 0.48f }, warm[3] = { 0.98f, 0.82f, 0.52f }, board[5][3] = { { 0.13f, 0.17f, 0.15f }, { 0.36f, 0.09f, 0.08f }, { 0.10f, 0.16f, 0.27f }, { 0.12f, 0.11f, 0.12f }, { 0.30f, 0.20f, 0.12f } };
    static const float cloth[5][3] = { { 0.74f, 0.18f, 0.14f }, { 0.16f, 0.40f, 0.30f }, { 0.17f, 0.28f, 0.52f }, { 0.80f, 0.56f, 0.16f }, { 0.42f, 0.20f, 0.36f } }, cream[3] = { 0.92f, 0.89f, 0.80f }, trim[3] = { 0.80f, 0.77f, 0.69f };
    const BigoShop *s = &q->s; const BigoFrame *f = &s->at; float d = lot_far(f, s->u, s->v), u0 = s->u - s->w * 0.5f, u1 = s->u + s->w * 0.5f, v = s->v - 0.12f;
    if (d > 460.0f) return;
    const float *sign = board[(q->h >> 6) % 5u]; int in = night > 0.35f && (q->h >> 9) % 5u < 3u;
    lot_rect(f, v - 0.2f, u0 + 0.5f, u1 - 0.5f, 10.2f, 12.9f, sign, 1);                                                        /* the board over it */
    if (d < 320.0f) { lot_rect(f, v - 0.25f, u0 + 0.5f, u1 - 0.5f, 12.9f, 13.3f, trim, 1); lot_rect(f, v - 0.25f, u0 + 0.5f, u1 - 0.5f, 9.9f, 10.2f, trim, 1); for (int e = 0; e < 2; e++) { float u = e ? u1 - 1.3f : u0 + 0.2f; lot_rect(f, v - 0.22f, u, u + 1.1f, 0, 13.0f, trim, 1); } }
    if (!open) {
        int way = (q->h >> 11) & 1u; float dw = way ? u1 - 7.0f : u0 + 2.2f;
        lot_rect(f, v, u0 + (way ? 2.2f : 7.8f), u1 - (way ? 7.8f : 2.2f), 2.0f, 9.5f, in ? warm : dark, !in); lot_rect(f, v, dw, dw + 4.8f, 0.1f, 9.5f, in ? warm : dark, !in);
        if (d < 260.0f) {
            float a = u0 + (way ? 2.2f : 7.8f), b = u1 - (way ? 7.8f : 2.2f);
            if (!in) lot_rect(f, v - 0.05f, a + 0.6f, a + (b - a) * 0.62f, 5.6f, 9.0f, sky, 1);
            for (int k = 0; k <= 3; k++) { float u = a + (b - a) * (float)k / 3.0f; lot_rect(f, v - 0.09f, u - 0.18f, u + 0.18f, 2.0f, 9.5f, trim, 1); }
            lot_rect(f, v - 0.07f, a, b, 0.0f, 2.0f, sign, 1); lot_rect(f, v - 0.09f, dw, dw + 0.4f, 0, 9.5f, trim, 1); lot_rect(f, v - 0.09f, dw + 4.4f, dw + 4.8f, 0, 9.5f, trim, 1); lot_rect(f, v - 0.09f, dw, dw + 4.8f, 7.4f, 7.7f, trim, 1);
            if ((q->h >> 23) % 7u == 0) {      /* the shutter is down */
                static const float slat[2][3] = { { 0.46f, 0.47f, 0.48f }, { 0.31f, 0.32f, 0.34f } };
                lot_rect(f, v - 0.12f, a, b, 2.0f, 9.5f, slat[0], 1);
                if (d < 150.0f) for (int k = 0; k < 9; k++) lot_rect(f, v - 0.16f, a, b, 2.3f + 0.8f * (float)k, 2.5f + 0.8f * (float)k, slat[1], 1);
            }
        }
    }
    if ((q->h >> 15) % 5u < 3u && d < 420.0f) {      /* an awning, striped */
        const float *c = cloth[(q->h >> 17) % 5u]; int n = (int)(s->w / 2.6f);
        for (int k = 0; k < n; k++) {
            float a = u0 + 1.4f + (s->w - 2.8f) * (float)k / (float)n, b = u0 + 1.4f + (s->w - 2.8f) * (float)(k + 1) / (float)n, p[4][3], w[2][3]; const float *rgb = k & 1 ? cream : c;
            bigo_frame_at(f, a, v - 0.2f, &p[0][0], &p[0][2]); bigo_frame_at(f, b, v - 0.2f, &p[1][0], &p[1][2]); bigo_frame_at(f, b, v - 5.2f, &p[2][0], &p[2][2]); bigo_frame_at(f, a, v - 5.2f, &p[3][0], &p[3][2]);
            p[0][1] = p[1][1] = f->oy + 10.1f; p[2][1] = p[3][1] = f->oy + 8.3f; memcpy(w[0], p[2], sizeof w[0]); memcpy(w[1], p[3], sizeof w[1]); w[0][1] = w[1][1] = f->oy + 7.5f;
            prop_quad(p[0], p[1], p[2], p[3], rgb, 1); prop_quad(p[3], p[2], w[0], w[1], rgb, 1);
        }
    }
    if (d < 300.0f && (q->h >> 25) % 3u == 0) {      /* a blade sign, end on to the street */
        const float *c = TALL_NEON[(q->h >> 13) % 6u]; float u = u0 + 2.0f; lot_rect_side(f, u + 0.25f, v - 5.5f, v - 0.6f, 14.5f, 22.0f, 1, sign, 1); lot_rect_side(f, u - 0.25f, v - 5.5f, v - 0.6f, 14.5f, 22.0f, 0, sign, 1);
        for (int e = 0; e < 2; e++) { float w = u + (e ? 0.33f : -0.33f); lot_rect_side(f, w, v - 5.3f, v - 0.8f, 21.4f, 21.8f, e, c, 0); lot_rect_side(f, w, v - 5.3f, v - 0.8f, 14.7f, 15.1f, e, c, 0); lot_rect_side(f, w, v - 3.9f, v - 2.2f, 17.4f, 19.1f, e, c, 0); }
    }
    if (open && d < 110.0f && bigo_shop_style(s->what) == 4) lot_machines(s);
}
static void tall_name(const BigoRowUnit *q) {
    if (q->open) lot_machine_names(&q->s);
    const BigoShop *s = &q->s; if (lot_far(&s->at, s->u, s->v) > 330.0f) return;
    const char *name = bigo_shop_name(s->what); const float *c = TALL_NEON[(q->h >> 13) % 6u]; float size = 0.27f, most = (s->w - 6.0f) / ((float)strlen(name) * 6.0f); if (size > most) size = most;
    lot_sign(&s->at, s->u, s->v - 0.42f, 11.55f + size * 3.5f, size, name, c[0], c[1], c[2]);
}
/* on some roofs downtown, over the street, in letters as tall as a floor */
static void tall_hoarding(const BigoRoof *r, float dist, float night) {
    if (r->kind == BIGO_ROOF_BRICK || (r->h >> 20) % 4u || dist > 700.0f || r->w < 30.0f) return;
    static const char *const what[4] = { "BIG O", "GAS-O", "HOTEL O", "EAT MEAT" }; const char *s = what[(r->h >> 24) % 4u]; const float *c = TALL_NEON[(r->h >> 26) % 5u];
    float size = (r->w - 4.0f) / ((float)strlen(s) * 6.0f), hum = 0.8f + 0.2f * night; if (size > 1.5f) size = 1.5f;
    for (int e = 0; e < 2; e++) {
        glPushMatrix(); glTranslatef(r->x, r->y + 2.0f, r->z + (e ? 0.5f : -0.5f) * r->d); if (!e) glRotatef(180, 0, 1, 0);
        float w = ((float)strlen(s) * 6.0f - 1.0f) * size;
        glLineWidth(5.0f); glColor3f(0.10f, 0.10f, 0.11f); draw_string(s, -w * 0.5f + size * 0.4f, size * 6.6f, size); glTranslatef(0, 0, 0.3f); glLineWidth(3.0f); glColor3f(c[0] * hum, c[1] * hum, c[2] * hum); draw_string(s, -w * 0.5f, size * 7.0f, size);
        glPopMatrix();
    }
}

/* on every bridge over the highway, to both sides: what is at the next way off it, and how far that is */
static void tall_gantry(int i, int j, int words) {
    static const float green[3] = { 0.05f, 0.36f, 0.20f }, white[3] = { 0.92f, 0.94f, 0.92f }, steel[3] = { 0.42f, 0.44f, 0.46f };
    float y, P = (float)g_bigo_city.pitch; if (!bigo_highway_bridge(&g_bigo_city, i, j) || !bigo_highway_deck(&g_bigo_city, (float)i * P, (float)j * P, &y) || g_bigo_city.canal) return;      /* (there is no way off a canal) */
    for (int way = 0; way < 2; way++) {
        BigoFrame f = { (float)i * P, y, (float)j * P, way ? 2 : 0 }; float dist = lot_far(&f, 0, -21.0f), v = -bigo_deck_z(&g_bigo_city, j) - 0.6f; int e = j;
        if (dist > 420.0f) continue;
        while (bigo_highway_bridge(&g_bigo_city, i, e)) e += way ? -1 : 1;
        const char *name = bigo_city_district_name(bigo_city_district_of(&g_bigo_city, way ? i : i - 1, way ? e - 1 : e)); char line[32];
        snprintf(line, sizeof line, "EXIT %d  %d M", 20 + e / 3, abs(e - j) * 100);
        if (words) { float size = 0.34f; lot_sign(&f, 0, v - 0.15f, 5.6f, size, name, white[0], white[1], white[2]); lot_sign(&f, 0, v - 0.15f, 1.9f, 0.24f, line, white[0], white[1], white[2]); continue; }
        for (int s = -1; s <= 1; s += 2) lot_rect(&f, v + 0.12f, (float)s * 8.0f - 0.4f, (float)s * 8.0f + 0.4f, -2.6f, 9.0f, steel, 1);
        lot_rect(&f, v, -12.0f, 12.0f, 0.0f, 9.4f, white, 1); lot_rect(&f, v - 0.06f, -11.7f, 11.7f, 0.3f, 9.1f, green, 1); lot_rect_back(&f, v + 0.10f, -12.0f, 12.0f, 0.0f, 9.4f, steel, 1);
    }
}

static void city_tall_draw(const RetroLightingState *lighting, const float *cam) {
    if (!city_here() || g_city_look_ready != 1 || phys_scene_id != SCENE_CUSTOM_LEVEL || !g_bigo_city.built) return;
    CityLookLight L; L.l = lighting; city_look_light(&L); float night = city_night(&L); int n = 0;
    for (int i = 1; i < map_count && i < CUSTOM_LEVEL_SLOT_CAP && n < 700; i++) {
        const Box *b = &map_geo[i]; if (g_custom_level_hidden[i] || phys_box_orient(i)) continue;
        int mi = g_custom_level_material_idx[i]; const char *m = mi >= 0 && mi < g_custom_level_material_count ? g_custom_level_material_name[mi] : ""; int rows = m[0] == 'r' && (!strcmp(m, "rowbrick") || !strcmp(m, "rowplain"));
        if (!rows && (m[0] != 't' || strcmp(m, "tower"))) continue;
        TallBox *q = &g_tall[n]; q->b = q->whole = *b; q->i = (short)i; q->kind = rows ? 0 : 1; q->faces = 0x1E;
        if (i > g_custom_level_authored) {      /* a piece of one: only what is still its outside */
            int of = city_look_parent(i, b); if (!of) continue;
            Box w = g_custom_level_orig_geo[of]; q->whole = w; q->faces = 0;
            if (fabsf(b->z + b->d * 0.5f - w.z - w.d * 0.5f) < 0.05f) q->faces |= 1 << 1;
            if (fabsf(b->z - b->d * 0.5f - w.z + w.d * 0.5f) < 0.05f) q->faces |= 1 << 2;
            if (fabsf(b->x - b->w * 0.5f - w.x + w.w * 0.5f) < 0.05f) q->faces |= 1 << 3;
            if (fabsf(b->x + b->w * 0.5f - w.x - w.w * 0.5f) < 0.05f) q->faces |= 1 << 4;
        }
        if (q->whole.w < 14.0f || q->whole.d < 14.0f) continue;      /* a wall of a shop you can go into, not a building */
        q->foot = bigo_city_ground_y(&g_bigo_city, q->whole.x, q->whole.z);
        {   int plan = rows ? bigo_block_plan_of(&g_bigo_city, bigo_city_block_of(&g_bigo_city, q->whole.x), bigo_city_block_of(&g_bigo_city, q->whole.z)) : 0; q->from = plan == BIGO_PLAN_ROWS ? 13.0f : plan == BIGO_PLAN_ROWHOUSES ? BIGO_STOOP : 0.0f; }
        float dx = b->x - cam[0], dz = b->z - cam[2]; q->dist = sqrtf(dx * dx + dz * dz); n++;
    }
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_POLYGON_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_TEXTURE_2D); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f, -2.0f); glEnable(GL_BLEND);
    for (int pass = 0; pass < (night > 0.02f ? 4 : 2); pass++) {      /* windows, curtain walls; and then the lights in them */
        int kind = pass & 1, lights = pass >= 2;
        glBindTexture(GL_TEXTURE_2D, g_city_front_tex[kind * 2 + lights].tex_id);
        if (lights) glBlendFunc(GL_ONE, GL_ONE); else glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (lights) { glDisable(GL_FOG); glPolygonOffset(-2.0f, -4.0f); }
        glBegin(GL_QUADS);
        for (int k = 0; k < n; k++) {
            const TallBox *q = &g_tall[k]; if (q->kind != kind) continue;
            for (int f = 1; f <= 4; f++) if ((q->faces & (1 << f)) && city_look_faces(&q->b, f, cam)) {
                if (lights) { float a = night * (1.0f - 0.45f * fminf(q->dist / 900.0f, 1.0f)); glColor3f(a, a * 0.96f, a * 0.86f); }
                else { const float *t = kind ? (const float[3]){ g_custom_level_r[q->i], g_custom_level_g[q->i], g_custom_level_b[q->i] } : (const float[3]){ 1, 1, 1 }; float r = L.lit[f][0] * t[0] * 1.25f, g = L.lit[f][1] * t[1] * 1.25f, b = L.lit[f][2] * t[2] * 1.25f; retro_apply_fog_rgb(&r, &g, &b, L.l, q->dist); glColor4f(r, g, b, 1); }
                tall_face(&q->b, &q->whole, f, q->foot, q->from, 0.04f, kind ? 14.0f : 12.0f);
            }
        }
        glEnd();
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glPopAttrib(); glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_LINE_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    prop_begin(&L, cam);
    static const float stone[3] = { 0.74f, 0.70f, 0.62f };
    for (int k = 0; k < n; k++) if (g_tall[k].kind == 0 && g_tall[k].i <= g_custom_level_authored && g_tall[k].dist < 520.0f) { const Box *b = &g_tall[k].b; float top = b->y + b->h * 0.5f; tall_band(b, top - 1.5f, top + 0.15f, 0.7f, stone, 1); }      /* a cornice */
    unsigned now_ms = SDL_GetTicks();
    for (int k = 0; k < g_bigo_city.roof_count; k++) { const BigoRoof *r = &g_bigo_city.roofs[k]; float dx = r->x - cam[0], dz = r->z - cam[2]; tall_roof(r, geometry_far(sqrtf(dx * dx + dz * dz)), night, now_ms); }
    static BigoRowUnit row[49][BIGO_ROWS_MAX]; static int rows[49]; static unsigned key; static int cx = 1 << 30, cz;
    if (key != g_bigo_city.key || cx != g_bigo_city.cbx || cz != g_bigo_city.cbz) { key = g_bigo_city.key; cx = g_bigo_city.cbx; cz = g_bigo_city.cbz; for (int i = 0; i < 49; i++) rows[i] = bigo_block_rows(&g_bigo_city, cx - 3 + i % 7, cz - 3 + i / 7, row[i]); }
    for (int i = 0; i < 49; i++) for (int k = 0; k < rows[i]; k++) {
        const BigoRowUnit *q = &row[i][k];
        { float x, z; bigo_frame_at(&q->s.at, q->s.u, q->s.v + q->s.d * 0.5f, &x, &z); if (!prop_seen(x, q->s.at.oy + q->H * 0.5f, z, 50.0f + q->H * 0.5f)) continue; }
        tall_shop(q, q->open && abs(i % 7 - 3) <= 1 && abs(i / 7 - 3) <= 1, night);
        if (q->storeys >= 3 && (q->h >> 27) % 3u && lot_far(&q->s.at, q->s.u, q->s.v + q->s.d) < 330.0f) tall_escape(&q->s.at, q->s.u, q->s.v + q->s.d, q->H);
    }
    for (int k = 0; k < 64; k++) tall_gantry(g_bigo_city.cbx - 3 + (k & 7), g_bigo_city.cbz - 3 + (k >> 3), 0);
    city_door_boxes(night, now_ms);
    prop_flush(1.6f);
    for (int k = 0; k < 64; k++) tall_gantry(g_bigo_city.cbx - 3 + (k & 7), g_bigo_city.cbz - 3 + (k >> 3), 1);
    for (int i = 0; i < 49; i++) for (int k = 0; k < rows[i]; k++) tall_name(&row[i][k]);
    city_door_name(night, now_ms);
    for (int k = 0; k < g_bigo_city.roof_count; k++) { const BigoRoof *r = &g_bigo_city.roofs[k]; float dx = r->x - cam[0], dz = r->z - cam[2]; tall_hoarding(r, geometry_far(sqrtf(dx * dx + dz * dz)), night); }
    glPopAttrib();
}
#endif
