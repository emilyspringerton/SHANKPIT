/* fleet_draw.h -- BIG_O's vessels on the screen (fleet_mesh.c has them as triangles, bigo_fleet.c says where they are). Included by city_water.h.
 *
 * One near you is a BuggyState. Further off along the coast, and at piers you have not come to yet, there is only its picture: the same mesh where the
 * clock and the seed say it is, so that nothing springs up as you come nearer. Their light is worked out here, a vessel at a time, and kept until it turns
 * or the day moves on. */
#ifndef FLEET_DRAW_H
#define FLEET_DRAW_H
#include "fleet_mesh.h"
#include "ink_model.h"
#include "gl_keep.h"
#include <stddef.h>

int fleet_far_u(void); int fleet_paint_pm(int, int, int); int street_paint_pm(int, int); char *fleet_ship_name(int); int fleet_slick_ms(void); int fleet_wind_swing_deg(void);
void draw_string(const char *str, float x, float y, float size);

static FleetMesh g_fleet_mesh[BIGO_BOATS][FLEET_PIECES];
/* colours of one vessel in one light */
#define FLEET_LIT 28
static struct { int kind, piece, paint, wreck, yaw, room; unsigned day, used; unsigned char (*c)[4]; unsigned gl; int fresh; } g_fleet_lit[FLEET_LIT]; static int g_fleet_at;      /* gl: the same on the card; fresh: not there yet */ static unsigned g_fleet_tick;
static unsigned fleet_day(float night) {      /* the light, as a number that changes when it does */
    unsigned h = (unsigned)(night * 24.0f); for (int f = 0; f < 5; f++) for (int i = 0; i < 3; i++) h = h * 31u + (unsigned)(g_prop_light->lit[f][i] * 48.0f); return h;
}
static const unsigned char (*fleet_colours(const FleetMesh *t, int kind, int piece, int paint, int wreck, float yaw, float night))[4] {
    int turn = (int)floorf(yaw * 0.4f + 0.5f), at = 0; unsigned day = fleet_day(night); g_fleet_tick++;
    for (int k = 0; k < FLEET_LIT; k++) { if (g_fleet_lit[k].c && g_fleet_lit[k].kind == kind && g_fleet_lit[k].piece == piece && g_fleet_lit[k].paint == paint && g_fleet_lit[k].wreck == wreck && g_fleet_lit[k].yaw == turn && g_fleet_lit[k].day == day) { g_fleet_lit[k].used = g_fleet_tick; g_fleet_at = k; return (const unsigned char (*)[4])g_fleet_lit[k].c; } if (g_fleet_lit[k].used < g_fleet_lit[at].used) at = k; }
    if (g_fleet_lit[at].room < t->nv) { free(g_fleet_lit[at].c); g_fleet_lit[at].c = malloc((size_t)t->nv * 4u); g_fleet_lit[at].room = g_fleet_lit[at].c ? t->nv : 0; if (!g_fleet_lit[at].c) return NULL; }
    g_fleet_lit[at].kind = kind; g_fleet_lit[at].piece = piece; g_fleet_lit[at].paint = paint; g_fleet_lit[at].wreck = wreck; g_fleet_lit[at].yaw = turn; g_fleet_lit[at].day = day; g_fleet_lit[at].used = g_fleet_tick; g_fleet_lit[at].fresh = 1; g_fleet_at = at;
    float tint[3][3], a = -yaw * 0.0174533f, sn = sinf(a), cs = cosf(a); int big = bigo_boat_decked(kind);
    for (int i = 0; i < 3; i++) { tint[0][i] = 1.0f; tint[1][i] = big ? (float)fleet_paint_pm(paint, 0, i) * 0.001f : (float)street_paint_pm(paint, i) * 0.001f; tint[2][i] = big ? (float)fleet_paint_pm(paint, 1, i) * 0.001f : 0.92f - 0.03f * (float)i; }
    const float (*l)[3] = g_prop_light->lit; unsigned char (*o)[4] = g_fleet_lit[at].c;
    for (int k = 0; k < t->nv; k++) {
        const FleetMore *m = &t->m[k]; float x = (float)m->n[0] / 120.0f, y = (float)m->n[1] / 120.0f, z = (float)m->n[2] / 120.0f, nx = cs * x + sn * z, nz = sn * x - cs * z, rgb[3], out[3]; for (int i = 0; i < 3; i++) rgb[i] = (float)m->rgb[i] / 255.0f * tint[m->ch][i] * (wreck ? 0.34f - 0.05f * (float)i : 1.0f);
        if (m->glow == 4 && !wreck) { for (int i = 0; i < 3; i++) out[i] = rgb[i] * (0.34f * l[0][i] + 0.42f * (nx > 0 ? l[4][i] : l[3][i]) * nx * nx + 0.42f * (nz > 0 ? l[1][i] : l[2][i]) * nz * nz + 0.24f * (nx * nx * (nx > 0 ? l[3][i] : l[4][i]) + nz * nz * (nz > 0 ? l[2][i] : l[1][i]))) * 1.15f; }      /* (the sun comes through canvas) */
        else prop_shade(nx, y, nz, rgb, out);
        if (m->glow && m->glow < 4 && !wreck) { static const float WARM[3] = { 1.0f, 0.84f, 0.52f }; float g = m->glow == 1 ? 0.85f : night; for (int i = 0; i < 3; i++) out[i] += ((m->glow == 2 ? WARM[i] * 0.95f : (float)m->rgb[i] / 255.0f) - out[i]) * g; }
        for (int i = 0; i < 3; i++) o[k][i] = prop_u8(out[i] * 1.25f); o[k][3] = 255;      /* (a sheet's 0.8 is "as asked") */
    }
    return (const unsigned char (*)[4])o;
}
typedef struct { int kind, paint, wreck, name; float x, y, z, yaw, pitch, roll, sail, steer; } FleetView;      /* y: its waterline's */
static void fleet_matrix(const FleetView *b, float m[16]) {
    float a = -b->yaw * 0.0174533f, p = b->pitch * 0.0174533f, r = b->roll * 0.0174533f, f0[3] = { sinf(a), 0, -cosf(a) }, r0[3] = { cosf(a), 0, sinf(a) }, u0[3] = { -f0[0] * sinf(p), cosf(p), -f0[2] * sinf(p) };
    for (int i = 0; i < 3; i++) { m[8 + i] = f0[i] * cosf(p) + (i == 1 ? sinf(p) : 0); m[i] = r0[i] * cosf(r) - u0[i] * sinf(r); m[4 + i] = u0[i] * cosf(r) + r0[i] * sinf(r); }
    m[3] = m[7] = m[11] = 0; m[12] = b->x; m[13] = b->y; m[14] = b->z; m[15] = 1;
}
static void fleet_piece(const FleetView *b, int piece, float yaw, float night, int fine, float ink) {
    FleetMesh *t = &g_fleet_mesh[b->kind][piece]; if (!t->ok) fleet_mesh(t, b->kind, piece); if (t->ok <= 0) return; const unsigned char (*c)[4] = fleet_colours(t, b->kind, piece, b->paint, b->wreck, yaw, night); if (!c) return;
    const char *base = (const char *)t->v; const void *col = c; int kept = cd_buffers();
    if (kept) {
        if (!t->gl[0]) { cd_gen(1 + FLEET_PARTS_N, t->gl); cd_bind(0x8892 /* GL_ARRAY_BUFFER */, t->gl[0]); cd_data(0x8892, (ptrdiff_t)((size_t)t->nv * sizeof *t->v), t->v, 0x88E4 /* GL_STATIC_DRAW */); for (int p = 0; p < FLEET_PARTS_N; p++) { cd_bind(0x8893 /* GL_ELEMENT_ARRAY_BUFFER */, t->gl[1 + p]); cd_data(0x8893, (ptrdiff_t)((size_t)(t->ni[p] ? t->ni[p] : 1) * sizeof(unsigned short)), t->i[p], 0x88E4); } }
        if (!g_fleet_lit[g_fleet_at].gl) cd_gen(1, &g_fleet_lit[g_fleet_at].gl); cd_bind(0x8892, g_fleet_lit[g_fleet_at].gl); if (g_fleet_lit[g_fleet_at].fresh) { cd_data(0x8892, (ptrdiff_t)((size_t)t->nv * 4u), c, 0x88E8 /* GL_DYNAMIC_DRAW */); g_fleet_lit[g_fleet_at].fresh = 0; } col = NULL;
    }
    glColorPointer(4, GL_UNSIGNED_BYTE, 4, col); if (kept) { cd_bind(0x8892, t->gl[0]); base = NULL; }
    glVertexPointer(3, GL_FLOAT, sizeof(FleetVert), base + offsetof(FleetVert, x)); glTexCoordPointer(2, GL_FLOAT, sizeof(FleetVert), base + offsetof(FleetVert, u));
    for (int p = 0; p <= fine && p < FLEET_PARTS_N; p++) if (t->ni[p]) { if (kept) cd_bind(0x8893, t->gl[1 + p]); glDrawElements(GL_TRIANGLES, t->ni[p], GL_UNSIGNED_SHORT, kept ? NULL : t->i[p]); }
    if (kept) { cd_bind(0x8892, 0); cd_bind(0x8893, 0); }
    if (ink > 0.02f && t->nl) { glDisable(GL_TEXTURE_2D); glDisable(GL_ALPHA_TEST); glEnable(GL_BLEND); glLineWidth(1.4f); glBegin(GL_LINES); for (int i = 0; i < t->nl; i++) { glColor4ub(t->lc[i][0], t->lc[i][1], t->lc[i][2], (unsigned char)(ink * 255.0f)); glVertex3fv(&t->l[i][0]); glVertex3fv(&t->l[i][3]); } glEnd(); glLineWidth(1.0f); glDisable(GL_BLEND); glEnable(GL_ALPHA_TEST); glEnable(GL_TEXTURE_2D); }
}
/* where her sails stand: how far the boom is out (radians) and to which side (+1 her right) */
static float fleet_trim(float yaw, float *side) { float off = bigo_wind_off(yaw, bigo_wind(&g_bigo_city, g_bigo.sea.sec)), a = fabsf(off); *side = off > 0 ? 1.0f : -1.0f; return (a < 30.0f ? 10.0f : a < 90.0f ? 10.0f + (a - 30.0f) * 0.55f : 43.0f + (a - 90.0f) * 0.40f) * 0.0174533f; }
static void fleet_sails(const FleetView *b, float night, int fine, float ink) {
    float side, trim = fleet_trim(b->yaw, &side), h = b->sail < 0 ? 0 : b->sail > 1 ? 1 : b->sail, off = fabsf(bigo_wind_off(b->yaw, bigo_wind(&g_bigo_city, g_bigo.sea.sec))), full = off < 28.0f ? 0.35f + 0.5f * sinf((float)fmod(g_bigo.sea.sec, 600.0) * 9.0f) : 1.0f;      /* (in the teeth of it they shake) */
    if (h < 0.12f || b->wreck) { fleet_piece(b, FLEET_BOOMS, b->yaw, night, fine, ink); return; }
    for (int k = 0; k < 2; k++) {
        float c = cosf(trim * (k ? 1.0f : 1.1f)), s = sinf(trim * (k ? 1.0f : 1.1f)), mz = k ? FLEET_MAINMAST : FLEET_FOREMAST; const float m[16] = { -side * c * full, 0, -s * full, 0, 0, h, 0, 0, -side * s, 0, c, 0, 0, 7.0f * (1.0f - h), mz, 1 };
        glPushMatrix(); glMultMatrixf(m); fleet_piece(b, k ? FLEET_MAINSAIL : FLEET_FORESAIL, b->yaw + side * trim * 57.3f, night, fine, ink); glPopMatrix();
    }
    const float m[16] = { -side * full, 0, 0, 0, 0, h, 0, 0, 0, 0, 1, 0, 0, 8.0f * (1.0f - h), 0, 1 }; glPushMatrix(); glMultMatrixf(m); fleet_piece(b, FLEET_JIB, b->yaw + side * 14.0f, night, fine, ink); glPopMatrix();
}
/* letters on it. at: their middle; out: which way they look, in its own directions (x, z) */
static void fleet_letters(const char *say, float x, float y, float z, float ox, float oz, float high, float wide) {
    float n = (float)strlen(say) * 6.0f - 1.0f, k = high / 7.0f; if (n * k > wide) k = wide / n;
    const float m[16] = { oz, 0, -ox, 0, 0, 1, 0, 0, ox, 0, oz, 0, x, y, z, 1 }, flip[16] = { -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }; glPushMatrix(); glMultMatrixf(m); glMultMatrixf(flip); draw_string(say, -n * k * 0.5f, -3.5f * k, k); glPopMatrix();      /* (its own directions are left-handed: the letters are turned back) */
}
static void fleet_view(const FleetView *b, const float *cam, float night) {
    const FleetKind *K = bigo_fleet_kind(b->kind); float dx = b->x - cam[0], dz = b->z - cam[2], d = sqrtf(dx * dx + dz * dz) - K->hl * 0.8f; if (d < 0) d = 0; if (!prop_seen(b->x, b->y + K->top * 0.3f, b->z, K->hl + 6.0f)) return; d = geometry_far(d);
    int fine = d < (K->big ? 210.0f : K->decked ? 150.0f : 110.0f); float ink = d < 90.0f ? 0.85f : d < 330.0f ? 0.85f * (330.0f - d) / 240.0f : 0; if (b->kind == BIGO_BOAT_SCHOONER && ink < 0.30f && d < 900.0f) ink = 0.30f;
    float m[16]; fleet_matrix(b, m);
    ink_begin(INK_SHEET_SEA, 1.0f); glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glPushMatrix(); glMultMatrixf(m);
    fleet_piece(b, FLEET_BODY, b->yaw, night, fine, ink); if (b->kind == BIGO_BOAT_SCHOONER) fleet_sails(b, night, fine, ink);
    if (b->kind == BIGO_BOAT_JETSKI) { float a = b->steer * 0.6f, c = cosf(a), s = sinf(a); const float t[16] = { c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 3.02f, 0.80f, 1 }; glPushMatrix(); glMultMatrixf(t); fleet_piece(b, FLEET_BARS, b->yaw, night, fine, 0); glPopMatrix(); }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY); ink_end();
    if (K->decked && b->name >= 0 && !b->wreck && d < (K->big ? 420.0f : 130.0f)) {      /* her name, on either side and across her stern */
        const char *say = fleet_ship_name(b->name); float l = 0.35f + 0.65f * g_prop_light->lit[3][0]; if (l > 1) l = 1; glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glLineWidth(d < 60.0f ? 2.6f : 1.6f); glColor3f(0.94f * l, 0.92f * l, 0.84f * l);
        float z = K->big ? K->hl * 0.55f : -K->hl * 0.42f, y = K->big ? K->deck - 3.2f : b->kind == BIGO_BOAT_TUG ? 1.5f : b->kind == BIGO_BOAT_SCHOONER ? 2.9f : 2.3f, h = K->big ? 2.6f : 0.95f, w = K->big ? 46.0f : 9.0f; for (int s = -1; s <= 1; s += 2) { float x = bigo_fleet_beam(K, z) + (K->big ? 0.10f : 0.12f); fleet_letters(say, (float)s * x, y, z, (float)s, 0, h, w); }
        fleet_letters(say, 0, K->big ? K->deck - 3.6f : b->kind == BIGO_BOAT_SCHOONER ? 3.0f : 2.7f, -K->hl - 0.14f, 0, -1.0f, h * 0.9f, K->hw * (K->big ? 1.1f : 0.9f)); glPopAttrib();
    }
    glPopMatrix();
    if (b->kind == BIGO_BOAT_SCHOONER && !b->wreck && d < 500.0f) {      /* a pennant at her truck: that is where the wind goes */
        float w = (bigo_wind(&g_bigo_city, g_bigo.sea.sec) + 180.0f) * 0.0174533f, dirx = -sinf(w), dirz = -cosf(w), t = (float)fmod(g_bigo.sea.sec, 600.0), p[3] = { m[4] * 50.2f + m[8] * -8.5f + b->x, m[5] * 50.2f + m[9] * -8.5f + b->y, m[6] * 50.2f + m[10] * -8.5f + b->z }; static const float R[3] = { 0.80f, 0.16f, 0.12f };
        for (int i = 0; i < 7; i++) { float u0 = (float)i / 7.0f, u1 = (float)(i + 1) / 7.0f, s0 = 0.9f * u0 * sinf(t * 7.0f - u0 * 7.0f), s1 = 0.9f * u1 * sinf(t * 7.0f - u1 * 7.0f), h0 = 0.75f * (1 - u0 * 0.8f), h1 = 0.75f * (1 - u1 * 0.8f), L = 7.5f; float A[3] = { p[0] + dirx * L * u0 - dirz * s0, p[1] - h0, p[2] + dirz * L * u0 + dirx * s0 }, B[3] = { p[0] + dirx * L * u1 - dirz * s1, p[1] - h1, p[2] + dirz * L * u1 + dirx * s1 }, C[3] = { B[0], p[1] + h1, B[2] }, D[3] = { A[0], p[1] + h0, A[2] }; prop_quad(A, B, C, D, R, 1); prop_quad(B, A, D, C, R, 1); }
    }
}

/* ---- all of them ------------------------------------------------------------------------------------------------------------------------------------- */
typedef struct { float x, z, yaw, v; int kind; } FleetWay;      /* those that make way without being BuggyStates or with a wake of their own: for city_water.h's foam */
static FleetWay g_fleet_way[24]; static int g_fleet_ways;
static int fleet_there(unsigned key) { for (int k = 0; k < MAX_BUGGIES; k++) if (local_state.buggies[k].active && local_state.buggies[k].boat && g_bigo.cars.home[k] == key) return 1; return 0; }
static void fleet_makes_way(float x, float z, float yaw, float v, int kind) { if (g_fleet_ways < 24) { FleetWay *w = &g_fleet_way[g_fleet_ways++]; w->x = x; w->z = z; w->yaw = yaw; w->v = v; w->kind = kind; } }
static void fleet_draw(const float *cam, float night) {
    const BigoCity *c = &g_bigo_city; double sec = g_bigo.sea.sec; g_fleet_ways = 0;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        const BuggyState *b = &local_state.buggies[k]; if (!b->active || b->boat <= BIGO_BOAT_SKIFF || b->boat >= BIGO_BOATS || b->scene_id != phys_scene_id) continue;
        int paint = bigo_cars_paint(b); FleetView v = { b->boat, paint < 0 ? 0 : paint, b->health <= 0, bigo_ship_key(g_bigo.cars.home[k]) || bigo_boat_decked(b->boat) ? bigo_ship_name(g_bigo.cars.home[k] ^ c->seed) : -1, b->x, b->y - 2.0f, b->z, b->yaw, b->pitch, b->roll, b->throttle, b->steer_wheel };
        fleet_view(&v, cam, night); if (bigo_boat_decked(b->boat) && b->health > 0) fleet_makes_way(b->x, b->z, b->yaw, hypotf(b->vx, b->vz) * 62.5f, b->boat);
    }
    int hx = bigo_city_block_of(c, cam[0]), hz = bigo_city_block_of(c, cam[2]);
    for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) {      /* those tied up where you are not yet */
        if (c->coast ? hx + i < c->coast : !c->canal) continue; BigoMooring m[BIGO_MOORINGS_MAX]; int n = bigo_moorings(c, hx + i, hz + j, m, BIGO_MOORINGS_MAX);
        for (int k = 0; k < n; k++) {
            float dx = m[k].x - cam[0], dz = m[k].z - cam[2], far_ = m[k].kind >= BIGO_BOAT_TRAWLER ? 640.0f : 380.0f; if (dx * dx + dz * dz > far_ * far_ || fleet_there(m[k].key)) continue; int spent = 0; for (int q = 0; q < BIGO_CARS_SPENT && !spent; q++) spent = g_bigo.cars.spent[q] == m[k].key && (int)(g_bigo.now_ms - g_bigo.cars.spent_until_ms[q]) < 0; if (spent || bigo_fleet_gone(&g_bigo.sea.fleet, m[k].key)) continue;
            int paint = (int)(m[k].key * 2654435761u >> 24) % 7; float y = bigo_wave_y(m[k].where, m[k].x, m[k].z, sec) * (bigo_boat_decked(m[k].kind) ? 0.5f : 0.9f);
            if (m[k].kind == BIGO_BOAT_SKIFF) { BuggyState b; memset(&b, 0, sizeof b); b.active = 1; b.boat = 1; b.health = 100; b.livery = 2 + paint; b.x = m[k].x; b.y = y + 1.25f; b.z = m[k].z; b.yaw = m[k].yaw; if (prop_seen(b.x, b.y, b.z, 8.0f)) water_boat(&b, sqrtf(dx * dx + dz * dz)); continue; }
            FleetView v = { m[k].kind, m[k].kind == BIGO_BOAT_PATROL ? 0 : paint, 0, bigo_boat_decked(m[k].kind) ? bigo_ship_name(m[k].key ^ c->seed) : -1, m[k].x, y, m[k].z, m[k].yaw, 0, 0, 0, 0 }; fleet_view(&v, cam, night);
        }
    }
    if (c->coast) {
        BigoShip s[24]; float far_ = (float)fleet_far_u(); if (cam[0] < (float)c->coast * (float)c->pitch - 700.0f) return; int n = bigo_ships(c, sec, cam[2], far_, s, 24);
        for (int k = 0; k < n; k++) {
            if (fleet_there(s[k].key) || bigo_fleet_gone(&g_bigo.sea.fleet, s[k].key)) continue; int calm = bigo_fleet_kind(s[k].kind)->big;
            FleetView v = { s[k].kind, s[k].paint, 0, s[k].name, s[k].x, calm ? 0 : bigo_wave_y(0, s[k].x, s[k].z, sec) * 0.55f, s[k].z, s[k].yaw, 0, 0, (float)s[k].sails, 0 }; fleet_view(&v, cam, night); if (s[k].sails) fleet_makes_way(s[k].x, s[k].z, s[k].yaw, 26.0f, s[k].kind);
        }
    }
}
/* ---- on the water, after it: the foam of whatever makes way, a pall over what burns, funnels ------------------------------------------------------------------ */
static void fleet_foam(const float top[3]) {      /* (the net texture is bound, and blending on) */
    double sec = g_bigo.sea.sec; const float r = 0.90f * top[0] + 0.06f, g = 0.95f * top[1] + 0.06f, b = 0.96f * top[2] + 0.06f;
    for (int k = 0; k < g_fleet_ways; k++) {
        const FleetWay *w = &g_fleet_way[k]; const FleetKind *K = bigo_fleet_kind(w->kind); float a = -w->yaw * 0.0174533f, fx = sinf(a), fz = -cosf(a), rx = cosf(a), rz = sinf(a), v = w->v / 30.0f; if (v < 0.08f) v = 0.08f; if (v > 1.3f) v = 1.3f; float run = K->hl * (0.8f + 1.6f * v);
        #define FOAM(U, V, AL) do { float x_ = w->x + rx * (U) + fx * (V), z_ = w->z + rz * (U) + fz * (V); glColor4f(r, g, b, (AL)); glTexCoord2f(x_ / 11.0f, z_ / 11.0f); glVertex3f(x_, bigo_wave_y(0, x_, z_, sec) + 0.16f, z_); } while (0)
        for (int s = -1; s <= 1; s += 2) {      /* along her side, and the arm that goes off it */
            glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 14; i++) { float t = (float)i / 14.0f, z = K->hl * (0.985f - 1.97f * t), h = bigo_fleet_beam(K, z) - 0.3f, o = (0.9f + 0.035f * K->hl * v) * (0.4f + sinf(t * 2.6f)); FOAM((float)s * h, z, 0.75f * (0.25f + v) * (1.0f - 0.45f * t)); FOAM((float)s * (h + o), z, 0.02f); } glEnd();
            if (w->v > 3.0f) { glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 16; i++) { float t = (float)i / 16.0f, z = K->hl * 0.96f - (2.0f * K->hl + run) * t, o = 0.6f + (K->hw + run * 0.20f) * powf(t, 0.8f) * 1.15f, e = 0.7f + (K->big ? 5.0f : 2.2f) * t; FOAM((float)s * (o - e), z, 0); FOAM((float)s * o, z, 0.62f * v * (1.0f - t)); FOAM((float)s * o, z, 0.62f * v * (1.0f - t)); FOAM((float)s * (o + e), z, 0); } glEnd(); }
        }
        if (w->v > 2.0f) { glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 14; i++) { float t = (float)i / 14.0f, z = -K->hl - run * t, h = K->hw * (0.55f + 0.5f * t); FOAM(-h, z, 0.0f); FOAM(0, z, 0.72f * v * (1.0f - t)); } glEnd(); glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 14; i++) { float t = (float)i / 14.0f, z = -K->hl - run * t, h = K->hw * (0.55f + 0.5f * t); FOAM(0, z, 0.72f * v * (1.0f - t)); FOAM(h, z, 0.0f); } glEnd(); }
        #undef FOAM
    }
}
static void fleet_puff(const float cam[3], float x, float y, float z, float r, float c0, float c1, float c2, float a) {
    float dx = cam[0] - x, dz = cam[2] - z, l = sqrtf(dx * dx + dz * dz) + 0.01f; dx /= l; dz /= l; glBegin(GL_TRIANGLES); for (int k = 0; k < 9; k++) { float p = 0.698f * (float)k, q = 0.698f * (float)(k + 1); glColor4f(c0, c1, c2, a); glVertex3f(x, y, z); glColor4f(c0, c1, c2, 0); glVertex3f(x - dz * cosf(p) * r, y + sinf(p) * r, z + dx * cosf(p) * r); glVertex3f(x - dz * cosf(q) * r, y + sinf(q) * r, z + dx * cosf(q) * r); } glEnd();
}
/* fire: tongues that face you, yellow at the root, gone at the tip */
static void fleet_flame(const float cam[3], float x, float y, float z, float size, float t, unsigned h) {
    float dx = cam[0] - x, dz = cam[2] - z, l = sqrtf(dx * dx + dz * dz) + 0.01f, rx = -dz / l, rz = dx / l; int n = l > 420.0f ? 4 : 8;
    for (int k = 0; k < n; k++) {
        float a = prop_deal(h, k), b = prop_deal(h, k + 20), c = prop_deal(h, k + 40), off = (a - 0.5f) * 2.3f * size, high = size * (1.1f + 1.7f * b) * (1.0f - 0.45f * fabsf(a - 0.5f) * 2.0f) * (0.72f + 0.28f * sinf(t * (7.0f + 5.0f * c) + 9.0f * a)), wide = size * (0.34f + 0.26f * c);
        glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 5; i++) { float u = (float)i / 5.0f, w = wide * (1.0f - u) * (0.75f + 1.5f * u * (1 - u)), s = off + u * u * size * 0.55f * sinf(t * (4.0f + 3.0f * b) - u * 4.0f + a * 20.0f), up = y - 0.4f + high * u; float g = u < 0.4f ? 0.86f - 0.95f * u : 0.48f - 0.62f * (u - 0.4f), bl = u < 0.4f ? 0.42f - 0.85f * u : 0.08f, al = u < 0.55f ? 0.92f : 0.92f * (1.0f - u) / 0.45f; glColor4f(1.0f - 0.25f * u, g, bl, al); glVertex3f(x + rx * (s - w), up, z + rz * (s - w)); glVertex3f(x + rx * (s + w), up, z + rz * (s + w)); } glEnd();
    }
}
static void fleet_smoke(const float cam[3], const float top[3]) {
    float t = (float)fmod(g_bigo.sea.sec, 3600.0), w = (bigo_wind(&g_bigo_city, g_bigo.sea.sec) + 180.0f) * 0.0174533f, wx = -sinf(w), wz = -cosf(w);
    for (int k = 0; k < g_fleet_ways; k++) {      /* what comes out of a funnel */
        const FleetWay *q = &g_fleet_way[k]; if (q->kind == BIGO_BOAT_SCHOONER || q->v < 2.0f) continue; const FleetKind *K = bigo_fleet_kind(q->kind); float big = K->big ? 1.0f : 0.36f, fy = K->big ? K->top + 1.0f : q->kind == BIGO_BOAT_TUG ? 17.0f : 16.8f, lz = K->big ? -K->hl * (q->kind == BIGO_BOAT_TANKER ? 0.835f : 0.765f) : q->kind == BIGO_BOAT_TUG ? -1.0f : 5.6f, a = -q->yaw * 0.0174533f, x = q->x + sinf(a) * lz, z = q->z - cosf(a) * lz; if (!prop_seen(x, fy + 10, z, 60.0f)) continue;
        for (int i = 0; i < 11; i++) { float g = t * 0.11f + (float)i / 11.0f, u = g - floorf(g), s = prop_deal(0x5A0u + (unsigned)k, i + (int)floorf(g) * 11 % 4096); fleet_puff(cam, x + (wx * 34.0f * u - sinf(a) * q->v * u * 2.2f) * big, fy + (3.0f + 17.0f * u) * big, z + (wz * 34.0f * u + cosf(a) * q->v * u * 2.2f) * big, (1.8f + 8.0f * u) * big * (0.8f + 0.5f * s), 0.20f * top[0], 0.20f * top[1], 0.22f * top[2], 0.30f * (1.0f - u)); }
    }
    for (int k = 0; k < MAX_BUGGIES; k++) {      /* and a wreck: a slick, and a pall you see from the hills */
        const BuggyState *b = &local_state.buggies[k]; if (!b->active || !bigo_boat_decked(b->boat) || b->health > 0 || !g_bigo.cars.wreck_ms[k]) continue; float s = (float)(int)(g_bigo.now_ms - g_bigo.cars.wreck_ms[k]) * 0.001f, R = bigo_fleet_slick(b->boat, s), big = bigo_fleet_kind(b->boat)->big ? 1.0f : 0.3f, left = b->boat == BIGO_BOAT_TANKER ? (float)fleet_slick_ms() * 0.001f : b->boat == BIGO_BOAT_BOXSHIP ? 48.0f : 16.0f;
        if (R > 0) { FleetAt f; bigo_fleet_at(b, &f); glBegin(GL_TRIANGLES); float L = bigo_fleet_kind(b->boat)->hl * 0.8f + R; for (int i = 0; i < 28; i++) { float p = 0.2244f * (float)i, q = 0.2244f * (float)(i + 1), o[3]; for (int e = 0; e < 3; e++) { float g = e == 1 ? p : q, r = e ? 1.0f + 0.10f * sinf(g * 5.0f + (float)k) : 0; bigo_fleet_spot(&f, cosf(g) * r * R, 0, sinf(g) * r * L, o); if (e) glColor4f(0.02f, 0.02f, 0.03f, 0.0f); else glColor4f(0.02f, 0.02f, 0.03f, 0.94f); glVertex3f(o[0], bigo_wave_y(0, o[0], o[2], g_bigo.sea.sec) + 0.10f, o[2]); } } glEnd(); }
        const FleetKind *K = bigo_fleet_kind(b->boat); FleetAt f; bigo_fleet_at(b, &f); float fade = (left - s) / 9.0f; fade = fade > 1 ? 1 : fade; if (s < 3.0f) fade *= s / 3.0f; if (fade <= 0 || !prop_seen(b->x, 90, b->z, 190.0f)) continue;
        for (int i = 0; i < 46; i++) { float g = t * 0.05f + (float)i / 46.0f, u = g - floorf(g), h = prop_deal(0x5A1u, i), e = prop_deal(0x5A2u, i), o[3], glow = u < 0.12f ? 1.0f - u / 0.12f : 0; bigo_fleet_spot(&f, (h - 0.5f) * K->hw * 1.6f, K->deck, (e - 0.5f) * K->hl * 1.3f, o); fleet_puff(cam, o[0] + wx * 150.0f * u * big, o[1] + (4.0f + 185.0f * u) * big, o[2] + wz * 150.0f * u * big, (11.0f + 58.0f * u) * big, 0.075f + 0.42f * glow, 0.07f + 0.17f * glow, 0.075f + 0.02f * glow, 0.72f * (1.0f - u * u) * fade * (u < 0.05f ? u / 0.05f : 1.0f)); }
        int n = K->big ? 46 : 12; for (int i = 0; i < n; i++) {      /* on her deck, and where the oil is */
            float h = prop_deal(0x511Cu, i), g = prop_deal(0x511Du, i), o[3], z = 0.5f + 0.5f * prop_deal(0x511Eu, i); int deck = i % 2 || R <= 0; if (deck) bigo_fleet_spot(&f, (h - 0.5f) * K->hw * 1.6f, K->deck, (g * 1.75f - 0.92f) * K->hl, o); else { float a = h * 6.2832f, q = sqrtf(g) * R; bigo_fleet_spot(&f, cosf(a) * q + (cosf(a) > 0 ? K->hw : -K->hw) * 0.9f, 0, sinf(a) * q + sinf(a * 2.0f) * K->hl * 0.7f, o); o[1] = bigo_wave_y(0, o[0], o[2], g_bigo.sea.sec); if (!bigo_water_at(&g_bigo_city, o[0], o[2], NULL)) continue; }
            if (o[1] < -0.6f) continue; fleet_flame(cam, o[0], o[1], o[2], (K->big ? (deck ? 9.5f : 7.0f) : 3.4f) * z * (0.3f + 0.7f * fade), t + h * 30.0f, 0x7F1Eu + (unsigned)i * 7u);
        }
    }
}
#endif
