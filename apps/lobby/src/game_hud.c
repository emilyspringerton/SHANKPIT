/* apps/lobby/src/game_hud.c -- see game_hud.h. Immediate-mode GL, no textures: every icon and face is a few shapes. */
#include "game_hud.h"
#include "../../../packages/world/bigo_ground.h"
#include "../../../packages/world/bigo_water.h"
#include "../../../packages/world/bigo_isles.h"
#include "hero_client.h"
#include "../../../packages/ui/lang.h"
#include <SDL2/SDL.h>
#include "game_clock.h"
#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

void draw_string(const char *str, float x, float y, float size);   /* main.c: the 5x7 turtle font, hung from its top left */

float gh_text_w(const char *s, float size) { return lang_width(tr(s), size); }
/* size, or as much of it as goes into w: a word is longer in some languages than in others */
float gh_fit(const char *s, float size, float w) { return lang_fit(tr(s), size, w); }
float gh_tall(float up) { return lang_letters_sheet() >= 0 ? up : 0.0f; }
void gh_text(const char *s, float x, float y, float size, float r, float g, float b) {
    s = tr(s); y += size * 7.0f;
    glColor4f(0, 0, 0, 1); draw_string(s, x + 1.0f, y - 1.0f, size);
    glColor4f(r, g, b, 1); draw_string(s, x, y, size);
}
void gh_text_c(const char *s, float cx, float y, float size, float r, float g, float b) { gh_text(s, cx - gh_text_w(s, size) * 0.5f, y, size, r, g, b); }
void gh_text_r(const char *s, float right, float y, float size, float r, float g, float b) { gh_text(s, right - gh_text_w(s, size), y, size, r, g, b); }
void gh_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a); glBegin(GL_QUADS); glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd();
}
static void grad(float x, float y, float w, float h, const float lo[4], const float hi[4]) {
    glBegin(GL_QUADS); glColor4fv(lo); glVertex2f(x, y); glVertex2f(x + w, y); glColor4fv(hi); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd();
}
static void line_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a); glBegin(GL_LINE_LOOP); glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd();
}
static void edge(float x, float y, float w, float h) {     /* bronze, with a dark line either side */
    glLineWidth(1.0f); line_rect(x - 2, y - 2, w + 4, h + 4, 0, 0, 0, 0.8f);
    line_rect(x - 1, y - 1, w + 2, h + 2, 0.62f, 0.50f, 0.28f, 1); line_rect(x, y, w, h, 0.25f, 0.19f, 0.10f, 1);
}
static void fan(float x, float y, float rad, float r, float g, float b, float a) {
    glColor4f(r, g, b, a); glBegin(GL_TRIANGLE_FAN); glVertex2f(x, y);
    for (int i = 0; i <= 32; i++) glVertex2f(x + cosf((float)i * 0.19635f) * rad, y + sinf((float)i * 0.19635f) * rad);
    glEnd();
}
static void hoop(float x, float y, float r0, float r1, float r, float g, float b, float a) {
    glColor4f(r, g, b, a); glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 40; i++) { float c = cosf((float)i * 0.15708f), s = sinf((float)i * 0.15708f); glVertex2f(x + c * r0, y + s * r0); glVertex2f(x + c * r1, y + s * r1); }
    glEnd();
}
static void tri(float x0, float y0, float x1, float y1, float x2, float y2) { glBegin(GL_TRIANGLES); glVertex2f(x0, y0); glVertex2f(x1, y1); glVertex2f(x2, y2); glEnd(); }

void gh_begin(void) {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1280, 0, 720, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
}
void gh_end(void) { glMatrixMode(GL_MODELVIEW); glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW); glPopAttrib(); }

void gh_panel(float x, float y, float w, float h) {
    const float lo[4] = { 0.03f, 0.03f, 0.05f, 0.80f }, hi[4] = { 0.10f, 0.09f, 0.10f, 0.72f };
    grad(x, y, w, h, lo, hi); edge(x, y, w, h);
}
void gh_bar(float x, float y, float w, float h, float f, float r, float g, float b, const char *label) {
    if (!(f > 0.0f)) f = 0.0f;
    if (f > 1.0f) f = 1.0f;
    const float lo[4] = { r * 0.45f, g * 0.45f, b * 0.45f, 1 }, hi[4] = { r, g, b, 1 };
    gh_rect(x, y, w, h, 0.02f, 0.02f, 0.03f, 0.85f);
    if (f > 0.0f) { grad(x, y, w * f, h, lo, hi); gh_rect(x, y + h * 0.62f, w * f, h * 0.2f, 1, 1, 1, 0.16f); }
    glLineWidth(1.0f); line_rect(x, y, w, h, 0, 0, 0, 0.9f);
    if (label && label[0]) { float size = gh_fit(label, h >= 14.0f ? 1.5f : 1.1f, w - 4.0f); gh_text_c(label, x + w * 0.5f, y + (h - size * 7.0f) * 0.5f, size, 1, 1, 1); }
}

/* ---- faces ---- */
/* 0..7: a hero's own head (hero_client.c); 8: BIG_O's founder, drawn flat */
static void face(float x, float y, float s) {     /* s: the portrait's radius */
    static const float k[3] = { 0.42f, 0.55f, 0.40f };
    glColor3f(0.25f, 0.22f, 0.3f); glBegin(GL_TRIANGLE_FAN); glVertex2f(x, y - s * 0.95f);                /* shoulders, inside the ring */
    for (int i = 0; i <= 12; i++) { float a = 3.75f + 1.93f * (float)i / 12.0f; glVertex2f(x + cosf(a) * s * 0.97f, y + sinf(a) * s * 0.97f); }
    glVertex2f(x + s * 0.55f, y - s * 0.38f); glVertex2f(x - s * 0.55f, y - s * 0.38f); glEnd();
    fan(x, y + s * 0.10f, s * 0.44f, k[0], k[1], k[2], 1);
    fan(x - s * 0.17f, y + s * 0.16f, s * 0.07f, 1.0f, 0.3f, 0.1f, 1); fan(x + s * 0.17f, y + s * 0.16f, s * 0.07f, 1.0f, 0.3f, 0.1f, 1);
    gh_rect(x - s * 0.14f, y - s * 0.14f, s * 0.28f, s * 0.05f, k[0] * 0.45f, k[1] * 0.4f, k[2] * 0.4f, 1);
}

void gh_unit(const GhUnit *u, float x, float y) {
    float k = u->scale > 0 ? u->scale : 1.0f, r = 38.0f * k, cx = x + r, cy = y - r, bx = cx + r - 8.0f * k, w = 200.0f * k, bh = 17.0f * k, hf = (float)u->hp / (float)(u->hp_max > 0 ? u->hp_max : 1);
    int bars = u->third >= 0.0f ? 3 : 2; char b[48];
    gh_panel(bx, cy - 26.0f * k - (bars == 3 ? bh * 0.55f : 0), w + 14.0f * k, 58.0f * k + (bars == 3 ? bh * 0.55f : 0));
    gh_text(u->name, cx + r + 6.0f * k, cy + 17.0f * k, 1.5f * (k < 1 ? 0.9f : 1), 1.0f, 0.82f, 0.25f);
    float lx = cx + r + 4.0f * k, lw = bx + w + 8.0f * k - lx;
    snprintf(b, sizeof b, "%d / %d", u->hp > 0 ? u->hp : 0, u->hp_max);
    gh_bar(lx, cy - 4.0f * k, lw, bh, hf, hf > 0.35f ? 0.15f : 0.95f, hf > 0.35f ? 0.85f : 0.2f, 0.12f, b);
    if (u->shield_note && u->shield_note[0]) snprintf(b, sizeof b, "%s", u->shield_note); else snprintf(b, sizeof b, "%d / %d", u->shield, u->shield_max);
    gh_bar(lx, cy - 4.0f * k - bh - 1.0f, lw, bh, (float)u->shield / (float)(u->shield_max > 0 ? u->shield_max : 1), 0.2f, 0.5f, 1.0f, b);
    if (bars == 3) gh_bar(lx, cy - 4.0f * k - bh * 1.7f - 2.0f, lw, bh * 0.7f, u->third, 0.75f, 0.35f, 1.0f, u->third_note);
    fan(cx, cy, r, 0.09f, 0.09f, 0.13f, 1);
    if (u->face >= 0 && u->face < HB_COUNT) hero_client_portrait(u->face, cx, cy, r * 0.96f, u->ring, SDL_GetTicks(), u->hp <= 0);
    else face(cx, cy, r * 0.92f);
    if (u->hp <= 0) fan(cx, cy, r, 0.3f, 0.0f, 0.0f, 0.55f);
    hoop(cx, cy, r - 3.0f * k, r + 4.0f * k, 0, 0, 0, 0.9f); hoop(cx, cy, r - 2.0f * k, r + 3.0f * k, u->ring[0], u->ring[1], u->ring[2], 1);
    if (u->level > 0) {
        fan(cx - r * 0.72f, cy - r * 0.72f, 13.0f * k, 0.62f, 0.50f, 0.28f, 1); fan(cx - r * 0.72f, cy - r * 0.72f, 11.0f * k, 0.08f, 0.07f, 0.09f, 1);
        snprintf(b, sizeof b, "%d", u->level); gh_text_c(b, cx - r * 0.72f + 1, cy - r * 0.72f - 5.0f * k, 1.5f * k, 1.0f, 0.82f, 0.25f);
    }
}

/* ---- the map ---- */
static float g_mx, g_mz, g_mk, g_myaw;
static void map_isles(const BigoCity *c, float reach);
void gh_map_begin(const BigoCity *c, float x, float z, float yaw, float reach) {
    g_mx = x; g_mz = z; g_mk = GH_MAP_R / reach; g_myaw = yaw;
    fan(GH_MAP_X, GH_MAP_Y, GH_MAP_R, 0.13f, 0.12f, 0.13f, 0.92f);
    if (!c || c->pitch <= 0) return;
    float pitch = (float)c->pitch, sea = 1e9f;
    if (c->coast) {      /* the sea: what of the circle is east of the waterline; a strip of sand before it */
        float X = (float)c->coast * pitch, sand = (X + 32.0f - x) * g_mk, R = GH_MAP_R; sea = (X + 24.0f - x) * g_mk;
        for (int k = 0; k < 2; k++) {
            float at = k ? (X + 78.0f - x) * g_mk : sand; if (at >= R) continue; if (at < -R) at = -R;
            if (k) glColor4f(0.13f, 0.34f, 0.50f, 0.97f); else glColor4f(0.60f, 0.53f, 0.38f, 0.95f);
            float a = acosf(at / R); glBegin(GL_TRIANGLE_FAN); for (int i = 0; i <= 28; i++) { float e = -a + 2.0f * a * (float)i / 28.0f; glVertex2f(GH_MAP_X + cosf(e) * R, GH_MAP_Y + sinf(e) * R); } glEnd();
        }
        if (c->isles) map_isles(c, reach);
        BigoPier p; for (int j = (int)floorf((z - reach) / pitch) - 1; (float)j * pitch < z + reach; j++) if (bigo_pier(c, j, &p)) {
            float u0 = (p.x0 - x) * g_mk, u1 = (p.x1 - x) * g_mk, v = -(p.z - z) * g_mk, h = p.wide * 0.5f * g_mk, m = R * R - (fabsf(v) + h) * (fabsf(v) + h); if (m <= 0) continue; m = sqrtf(m); if (u0 < -m) u0 = -m; if (u1 > m) u1 = m; if (u1 > u0) gh_rect(GH_MAP_X + u0, GH_MAP_Y + v - h, u1 - u0, 2 * h, 0.55f, 0.46f, 0.34f, 1);
        }
    }
    for (int axis = 0; axis < 2; axis++) {                 /* each street is the map's circle cut by a band */
        float me = axis ? z : x;
        for (int i = (int)floorf((me - reach) / pitch); (float)i * pitch < me + reach + 28.0f; i++) {
            if (!axis && c->coast && i > c->coast) break;
            float d = ((float)i * pitch - me) * g_mk, half = bigo_street_half(c, !axis, i) * g_mk; int tier = bigo_street_tier(c, !axis, i);
            if (!axis && bigo_highway(c, i)) glColor4f(c->canal ? 0.13f : 0.24f, c->canal ? 0.38f : 0.36f, c->canal ? 0.54f : 0.50f, 0.95f); else if (tier == 0) glColor4f(0.24f, 0.30f, 0.24f, 0.95f); else glColor4f(0.36f + 0.02f * (float)tier, 0.34f + 0.02f * (float)tier, 0.31f + 0.02f * (float)tier, 0.95f);      /* the highway, under the others */
            for (int e = 0; e < 6; e++) {                  /* in six strips, along which it may bend */
                glBegin(GL_TRIANGLE_STRIP);
                for (int k = 0; k <= 20; k++) for (int side = 0; side < 2; side++) {
                    float q = d - half + half * (float)(e + side) / 3.0f, h2 = GH_MAP_R * GH_MAP_R - q * q, h = h2 > 0 ? sqrtf(h2) : 0, u = h * ((float)k * 0.1f - 1.0f), v = q, w = (axis ? x : z) + u / g_mk;
                    int b = (int)floorf(w / pitch);
                    v += (axis ? bigo_street_off(c, b, i, 0, w - (float)b * pitch) : bigo_street_off(c, i, b, 1, w - (float)b * pitch)) * g_mk;
                    if (axis && u > sea) u = sea > -GH_MAP_R ? sea : -GH_MAP_R;      /* (none of them goes on into the sea) */
                    float l = sqrtf(u * u + v * v); if (l > GH_MAP_R) { u *= GH_MAP_R / l; v *= GH_MAP_R / l; }
                    if (axis) glVertex2f(GH_MAP_X + u, GH_MAP_Y - v); else glVertex2f(GH_MAP_X + v, GH_MAP_Y - u);
                }
                glEnd();
            }
        }
    }
}
void gh_map_x(float x, float z, float size, float r, float g, float b) {
    float dx = (x - g_mx) * g_mk, dy = -(z - g_mz) * g_mk, d = sqrtf(dx * dx + dy * dy), rim = GH_MAP_R - size - 1.0f; if (d > rim) { dx *= rim / d; dy *= rim / d; } dx += GH_MAP_X; dy += GH_MAP_Y;
    for (int p = 0; p < 2; p++) for (int s = -1; s <= 1; s += 2) { float w = p ? size * 0.22f : size * 0.42f, l = p ? size * 0.80f : size, e = (float)s; if (p) glColor4f(r, g, b, 1); else glColor4f(0, 0, 0, 0.85f); glBegin(GL_QUADS); glVertex2f(dx - l - w, dy - e * l + e * w); glVertex2f(dx - l + w, dy - e * l - e * w); glVertex2f(dx + l + w, dy + e * l - e * w); glVertex2f(dx + l - w, dy + e * l + e * w); glEnd(); }
}
/* a triangle of the map, as much of it as is inside the circle */
static void map_tri(const float t[3][2]) {
    float p[40][2], q[40][2]; int n = 3; memcpy(p, t, 3 * sizeof p[0]); const float R = GH_MAP_R - 0.5f;
    for (int k = 0; k < 28 && n > 2; k++) {
        float a = 0.2243995f * (float)k, cx = cosf(a), cy = sinf(a); int m = 0;
        for (int i = 0; i < n; i++) { const float *A = p[i], *B = p[(i + 1) % n]; float da = A[0] * cx + A[1] * cy - R, db = B[0] * cx + B[1] * cy - R; if (da <= 0 && m < 39) { q[m][0] = A[0]; q[m++][1] = A[1]; } if (da * db < 0 && m < 39) { float u = da / (da - db); q[m][0] = A[0] + (B[0] - A[0]) * u; q[m++][1] = A[1] + (B[1] - A[1]) * u; } }
        n = m; memcpy(p, q, (size_t)n * sizeof p[0]);
    }
    if (n < 3) return; glBegin(GL_TRIANGLE_FAN); for (int i = 0; i < n; i++) glVertex2f(GH_MAP_X + p[i][0], GH_MAP_Y + p[i][1]); glEnd();
}
static void map_isles(const BigoCity *c, float reach) {
    static const float GREEN[BIGO_ISLES][3] = { { 0.52f, 0.56f, 0.30f }, { 0.36f, 0.50f, 0.26f }, { 0.20f, 0.36f, 0.20f }, { 0.44f, 0.50f, 0.28f }, { 0.44f, 0.44f, 0.41f }, { 0.38f, 0.42f, 0.32f }, { 0.27f, 0.25f, 0.27f }, { 0.50f, 0.50f, 0.47f }, { 0.40f, 0.54f, 0.28f } };
    int a, b; bigo_isle_cell(c, g_mx, g_mz, &a, &b);
    for (int j = b - 1; j <= b + 1; j++) for (int i = a - 1; i <= a + 1; i++) {
        const BigoIsle *at = bigo_isle(c, i, j); if (!at) continue; BigoIsle q = *at; float dx = q.x - g_mx, dz = q.z - g_mz; if (dx * dx + dz * dz > (reach + q.reach) * (reach + q.reach)) continue;
        for (int pass = 0; pass < (q.kind == BIGO_ISLE_CRATER ? 3 : 2); pass++) {
            const float *g = GREEN[q.kind]; if (pass == 0) glColor4f(0.72f, 0.63f, 0.44f, 1); else if (pass == 1) glColor4f(g[0], g[1], g[2], 1); else glColor4f(0.13f, 0.34f, 0.50f, 1);
            for (int k = 0; k < 40; k++) { float t[3][2] = { { dx * g_mk, -dz * g_mk } }; for (int e = 0; e < 2; e++) { float w = 0.1570796f * (float)(k + e), cs = cosf(w), sn = sinf(w), r = pass == 2 ? q.r * 0.34f : bigo_isle_rim(&q, cs, sn) - (pass ? 26.0f : 0.0f); if (r < 0) r = 0; t[1 + e][0] = (dx + cs * r) * g_mk; t[1 + e][1] = -(dz + sn * r) * g_mk; } map_tri(t); }
        }
        if (q.kind == BIGO_ISLE_CRATER) { float w = 20.0f, R = q.r * 1.12f, sx = -q.gap_z * w, sz = q.gap_x * w, ex = dx + q.gap_x * R, ez = dz + q.gap_z * R, t[2][3][2] = { { { (dx + sx) * g_mk, -(dz + sz) * g_mk }, { (dx - sx) * g_mk, -(dz - sz) * g_mk }, { (ex + sx) * g_mk, -(ez + sz) * g_mk } }, { { (dx - sx) * g_mk, -(dz - sz) * g_mk }, { (ex - sx) * g_mk, -(ez - sz) * g_mk }, { (ex + sx) * g_mk, -(ez + sz) * g_mk } } }; map_tri(t[0]); map_tri(t[1]); }
        {   float x0 = (q.jx0 - g_mx) * g_mk, x1 = (q.jx1 - g_mx) * g_mk, y = -(q.jz - g_mz) * g_mk, h = q.jwide * 0.5f * g_mk; if (h < 1.0f) h = 1.0f; float t[2][3][2] = { { { x0, y - h }, { x1, y - h }, { x1, y + h } }, { { x0, y - h }, { x1, y + h }, { x0, y + h } } }; glColor4f(0.46f, 0.36f, 0.26f, 1); map_tri(t[0]); map_tri(t[1]); }
    }
}
void gh_map_dot(float x, float z, float size, float r, float g, float b, int clamp) {
    float dx = (x - g_mx) * g_mk, dy = -(z - g_mz) * g_mk, d = sqrtf(dx * dx + dy * dy), rim = GH_MAP_R - size - 1.0f;
    if (d > rim) { if (!clamp) return; dx *= rim / d; dy *= rim / d; }
    fan(GH_MAP_X + dx, GH_MAP_Y + dy, size + 1.0f, 0, 0, 0, 0.8f); fan(GH_MAP_X + dx, GH_MAP_Y + dy, size, r, g, b, 1);
}
void gh_map_cabinet(float x, float z, int clamp) {
    float dx = (x - g_mx) * g_mk, dy = -(z - g_mz) * g_mk, d = sqrtf(dx * dx + dy * dy), rim = GH_MAP_R - 9.0f;
    if (d > rim) { if (!clamp) return; dx *= rim / d; dy *= rim / d; }
    float cx = GH_MAP_X + dx, cy = GH_MAP_Y + dy;
    gh_rect(cx - 6.0f, cy - 8.0f, 12.0f, 16.0f, 0, 0, 0, 0.85f);
    gh_rect(cx - 5.0f, cy - 7.0f, 10.0f, 14.0f, 0.66f, 0.30f, 0.95f, 1);       /* the box, */
    gh_rect(cx - 3.6f, cy - 0.5f, 7.2f, 5.2f, 0.45f, 1.0f, 0.95f, 1);          /* its screen, */
    gh_rect(cx - 5.0f, cy - 3.6f, 10.0f, 1.8f, 1.0f, 0.82f, 0.25f, 1);         /* and the board with the buttons */
}
void gh_map_way(const float *x, const float *z, int n, float wide, float r, float g, float b) {
    float ax = 0, ay = 0, R = GH_MAP_R - 2.0f, h = wide * 0.5f;
    for (int k = 0; k < n; k++) {
        float bx = (x[k] - g_mx) * g_mk, by = -(z[k] - g_mz) * g_mk, dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy);
        if (l > 0.01f) {                                  /* the part of it inside the circle */
            dx /= l; dy /= l;
            float m = -(ax * dx + ay * dy), q = ax * ax + ay * ay - m * m, s = R * R - q;
            if (s > 0) {
                float w = sqrtf(s), t0 = m - w > 0 ? m - w : 0, t1 = m + w < l ? m + w : l;
                if (t1 > t0) {
                    float x0 = GH_MAP_X + ax + dx * t0, y0 = GH_MAP_Y + ay + dy * t0, x1 = GH_MAP_X + ax + dx * t1, y1 = GH_MAP_Y + ay + dy * t1;
                    glColor4f(r, g, b, 1); glBegin(GL_QUADS); glVertex2f(x0 - dy * h, y0 + dx * h); glVertex2f(x1 - dy * h, y1 + dx * h); glVertex2f(x1 + dy * h, y1 - dx * h); glVertex2f(x0 + dy * h, y0 - dx * h); glEnd();
                    if (t1 == l) fan(x1, y1, h, r, g, b, 1);
                }
            }
        }
        ax = bx; ay = by;
    }
}
void gh_map_look(float x, float z, float yaw, float half_deg, float reach, float r, float g, float b, float a) {
    float cx = (x - g_mx) * g_mk, cy = -(z - g_mz) * g_mk, w = reach * g_mk, R = GH_MAP_R - 1.0f;
    if (sqrtf(cx * cx + cy * cy) > R) return;
    glColor4f(r, g, b, a); glBegin(GL_TRIANGLE_FAN); glVertex2f(GH_MAP_X + cx, GH_MAP_Y + cy);
    for (int k = 0; k <= 24; k++) {
        float t = (yaw + half_deg * ((float)k / 12.0f - 1.0f)) * 0.0174533f, dx = sinf(t), dy = -cosf(t), m = cx * dx + cy * dy, l = sqrtf(m * m + R * R - cx * cx - cy * cy) - m;      /* as far as the rim */
        if (l > w) l = w;
        glVertex2f(GH_MAP_X + cx + dx * l, GH_MAP_Y + cy + dy * l);
    }
    glEnd();
}
void gh_map_end(const char *under) {
    float a = -g_myaw * 0.0174533f, dx = sinf(a), dy = cosf(a);
    glColor3f(0, 0, 0); tri(GH_MAP_X + dx * 11, GH_MAP_Y + dy * 11, GH_MAP_X - dx * 7 - dy * 8, GH_MAP_Y - dy * 7 + dx * 8, GH_MAP_X - dx * 7 + dy * 8, GH_MAP_Y - dy * 7 - dx * 8);
    glColor3f(1.0f, 0.95f, 0.7f); tri(GH_MAP_X + dx * 9, GH_MAP_Y + dy * 9, GH_MAP_X - dx * 5 - dy * 6, GH_MAP_Y - dy * 5 + dx * 6, GH_MAP_X - dx * 5 + dy * 6, GH_MAP_Y - dy * 5 - dx * 6);
    hoop(GH_MAP_X, GH_MAP_Y, GH_MAP_R - 1, GH_MAP_R + 7, 0, 0, 0, 0.9f); hoop(GH_MAP_X, GH_MAP_Y, GH_MAP_R, GH_MAP_R + 5, 0.62f, 0.50f, 0.28f, 1); hoop(GH_MAP_X, GH_MAP_Y, GH_MAP_R + 1.5f, GH_MAP_R + 3, 0.85f, 0.72f, 0.42f, 1);
    if (under && under[0]) gh_text_c(under, GH_MAP_X, GH_MAP_Y - GH_MAP_R - 22.0f, 1.4f, 1.0f, 0.82f, 0.25f);
}

/* ---- the tracker ---- */
float gh_track_head(const char *s, const char *right, float y) {
    const float a[4] = { 0.05f, 0.04f, 0.04f, 0.75f }, b[4] = { 0.20f, 0.16f, 0.10f, 0.75f };
    grad(GH_TRACK_X, y - 4, GH_TRACK_W, 20, a, b); gh_rect(GH_TRACK_X, y - 5, GH_TRACK_W, 1, 0.62f, 0.50f, 0.28f, 1);
    gh_text(s, GH_TRACK_X + 6, y, gh_fit(s, 1.6f, GH_TRACK_W - 24 - (right ? gh_text_w(right, 1.6f) : 0)), 1.0f, 0.82f, 0.25f);
    if (right) gh_text_r(right, GH_TRACK_X + GH_TRACK_W - 6, y, 1.6f, 1, 1, 1);
    return y - 23.0f;
}
float gh_track_line(const char *s, const char *right, float y, float r, float g, float b) {
    gh_rect(GH_TRACK_X, y - 4, GH_TRACK_W, 19, 0, 0, 0, 0.38f);
    gh_text(s, GH_TRACK_X + 10, y, gh_fit(s, 1.4f, GH_TRACK_W - 24 - (right ? gh_text_w(right, 1.4f) : 0)), r, g, b);
    if (right) gh_text_r(right, GH_TRACK_X + GH_TRACK_W - 6, y, 1.4f, 0.92f, 0.92f, 0.95f);
    return y - 19.0f;
}
float gh_track_dna(const char *name, int have, int need, int marks, float y, float r, float g, float b) {
    char t[16] = "FULL";
    gh_rect(GH_TRACK_X, y - 4, GH_TRACK_W, 19, 0, 0, 0, 0.38f);
    gh_text(name, GH_TRACK_X + 10, y, gh_fit(name, 1.4f, 84), r, g, b);
    if (need > 0) snprintf(t, sizeof t, "%d/%d", have, need);
    gh_text(t, GH_TRACK_X + 100, y, gh_fit(t, 1.4f, 72), 0.92f, 0.92f, 0.95f);
    for (int i = 0; i < 3; i++) gh_rect(GH_TRACK_X + 176 + 17.0f * (float)i, y, 13, 10, i < marks ? r : 0.16f, i < marks ? g : 0.16f, i < marks ? b : 0.18f, 0.95f);
    return y - 19.0f;
}

/* ---- buttons ---- */
static void icon(int k, float x, float y, float s) {       /* (x, y) the centre, s half a side; the colour is set */
    switch (k) {
    case GH_ICON_BOLT: glBegin(GL_TRIANGLE_STRIP); glVertex2f(x - s * 0.8f, y - s * 0.8f); glVertex2f(x + s * 0.35f, y + s * 0.55f); glVertex2f(x - s * 0.55f, y - s * 0.95f); glVertex2f(x + s * 0.6f, y + s * 0.3f); glEnd(); tri(x + s * 0.85f, y + s * 0.85f, x + s * 0.1f, y + s * 0.65f, x + s * 0.65f, y + s * 0.1f); break;
    case GH_ICON_DASH: for (int i = 0; i < 3; i++) { float q = x - s * 0.75f + s * 0.5f * (float)i; tri(q, y + s * 0.7f, q, y - s * 0.7f, q + s * 0.6f, y); } break;
    case GH_ICON_PULL: tri(x - s * 0.9f, y + s * 0.35f, x - s * 0.9f, y - s * 0.35f, x - s * 0.2f, y); tri(x + s * 0.9f, y + s * 0.35f, x + s * 0.9f, y - s * 0.35f, x + s * 0.2f, y); tri(x - s * 0.35f, y + s * 0.9f, x + s * 0.35f, y + s * 0.9f, x, y + s * 0.2f); tri(x - s * 0.35f, y - s * 0.9f, x + s * 0.35f, y - s * 0.9f, x, y - s * 0.2f); break;
    case GH_ICON_ZONE: glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 24; i++) { float a = (float)i * 0.2618f; glVertex2f(x + cosf(a) * s * 0.9f, y + sinf(a) * s * 0.5f); glVertex2f(x + cosf(a) * s * 0.65f, y + sinf(a) * s * 0.33f); } glEnd(); tri(x - s * 0.2f, y - s * 0.1f, x + s * 0.2f, y - s * 0.1f, x, y + s * 0.8f); break;
    case GH_ICON_BURST: for (int i = 0; i < 8; i++) { float a = (float)i * 0.7854f, c = cosf(a), q = sinf(a); tri(x - q * s * 0.22f, y + c * s * 0.22f, x + q * s * 0.22f, y - c * s * 0.22f, x + c * s * 0.95f, y + q * s * 0.95f); } break;
    case GH_ICON_HEAL: glRectf(x - s * 0.25f, y - s * 0.8f, x + s * 0.25f, y + s * 0.8f); glRectf(x - s * 0.8f, y - s * 0.25f, x + s * 0.8f, y + s * 0.25f); break;
    case GH_ICON_SHIELD: glBegin(GL_TRIANGLE_FAN); glVertex2f(x, y); glVertex2f(x - s * 0.7f, y + s * 0.6f); glVertex2f(x - s * 0.65f, y - s * 0.2f); glVertex2f(x, y - s * 0.9f); glVertex2f(x + s * 0.65f, y - s * 0.2f); glVertex2f(x + s * 0.7f, y + s * 0.6f); glVertex2f(x, y + s * 0.85f); glVertex2f(x - s * 0.7f, y + s * 0.6f); glEnd(); break;
    case GH_ICON_BLINK: tri(x - s * 0.6f, y - s * 0.1f, x + s * 0.6f, y - s * 0.1f, x, y + s * 0.9f); glRectf(x - s * 0.2f, y - s * 0.5f, x + s * 0.2f, y); glRectf(x - s * 0.6f, y - s * 0.85f, x + s * 0.6f, y - s * 0.65f); break;
    case GH_ICON_VEIL: glBegin(GL_TRIANGLE_FAN); glVertex2f(x, y); for (int i = 0; i <= 24; i++) { float a = (float)i * 0.2618f; glVertex2f(x + cosf(a) * s * 0.95f, y + sinf(a) * fabsf(sinf(a)) * s * 0.55f); } glEnd(); { float c[4]; glGetFloatv(GL_CURRENT_COLOR, c); glColor4f(0.05f, 0.05f, 0.08f, 1); glBegin(GL_TRIANGLE_STRIP); glVertex2f(x - s * 0.8f, y - s * 0.65f); glVertex2f(x - s * 0.6f, y - s * 0.85f); glVertex2f(x + s * 0.6f, y + s * 0.85f); glVertex2f(x + s * 0.8f, y + s * 0.65f); glEnd(); glColor4fv(c); } break;
    case GH_ICON_FUSE: glBegin(GL_TRIANGLE_FAN); glVertex2f(x - s * 0.1f, y - s * 0.2f); for (int i = 0; i <= 24; i++) { float a = (float)i * 0.2618f; glVertex2f(x - s * 0.1f + cosf(a) * s * 0.6f, y - s * 0.2f + sinf(a) * s * 0.6f); } glEnd(); glLineWidth(2); glBegin(GL_LINE_STRIP); glVertex2f(x + s * 0.25f, y + s * 0.3f); glVertex2f(x + s * 0.4f, y + s * 0.65f); glVertex2f(x + s * 0.75f, y + s * 0.6f); glEnd(); glColor3f(1, 0.9f, 0.3f); tri(x + s * 0.6f, y + s * 0.45f, x + s * 0.95f, y + s * 0.5f, x + s * 0.8f, y + s * 0.95f); break;
    case GH_ICON_ULT: for (int i = 0; i < 5; i++) { float a = 1.5708f + (float)i * 1.25664f; tri(x + cosf(a) * s * 0.95f, y + sinf(a) * s * 0.95f, x + cosf(a + 2.51327f) * s * 0.95f, y + sinf(a + 2.51327f) * s * 0.95f, x, y); } break;
    case GH_ICON_PHONE: glRectf(x - s * 0.52f, y - s * 0.95f, x + s * 0.52f, y + s * 0.95f); glColor4f(0.04f, 0.06f, 0.09f, 1.0f); glRectf(x - s * 0.40f, y - s * 0.62f, x + s * 0.40f, y + s * 0.78f); glRectf(x - s * 0.13f, y - s * 0.86f, x + s * 0.13f, y - s * 0.72f); break;
    case GH_ICON_CASE: glRectf(x - s * 0.92f, y - s * 0.72f, x + s * 0.92f, y + s * 0.40f); glRectf(x - s * 0.40f, y + s * 0.40f, x - s * 0.24f, y + s * 0.78f); glRectf(x + s * 0.24f, y + s * 0.40f, x + s * 0.40f, y + s * 0.78f); glRectf(x - s * 0.40f, y + s * 0.64f, x + s * 0.40f, y + s * 0.80f); glColor3f(0.05f, 0.04f, 0.07f); glRectf(x - s * 0.92f, y - s * 0.02f, x + s * 0.92f, y + s * 0.06f); glRectf(x - s * 0.16f, y - s * 0.16f, x + s * 0.16f, y + s * 0.18f); break;
    case GH_ICON_BOARD: glLineWidth(4); glBegin(GL_LINE_STRIP); glVertex2f(x - s * 0.98f, y + s * 0.42f); glVertex2f(x - s * 0.66f, y + s * 0.14f); glVertex2f(x + s * 0.66f, y + s * 0.14f); glVertex2f(x + s * 0.98f, y + s * 0.42f); glEnd(); for (int i = -1; i < 2; i += 2) { glBegin(GL_TRIANGLE_FAN); glVertex2f(x + s * 0.48f * (float)i, y - s * 0.20f); for (int j = 0; j <= 14; j++) { const float a = (float)j * 0.4488f; glVertex2f(x + s * 0.48f * (float)i + cosf(a) * s * 0.24f, y - s * 0.20f + sinf(a) * s * 0.24f); } glEnd(); } break;
    case GH_ICON_SCENT: glLineWidth(3); for (int i = -1; i < 2; i++) { glBegin(GL_LINE_STRIP); for (int j = 0; j <= 10; j++) glVertex2f(x + s * 0.5f * (float)i + sinf((float)j * 0.7f) * s * 0.16f, y - s * 0.8f + s * 0.16f * (float)j); glEnd(); } break;
    default: glRectf(x - s * 0.5f, y - s * 0.7f, x + s * 0.5f, y + s * 0.1f); for (int i = 0; i < 4; i++) glRectf(x - s * 0.5f + s * 0.27f * (float)i, y + s * 0.1f, x - s * 0.5f + s * 0.27f * (float)i + s * 0.2f, y + s * 0.8f); break;
    }
}
float gh_slots_x(int n) { return 640.0f - ((float)n * GH_SLOT + (float)(n - 1) * 8.0f) * 0.5f; }
void gh_slot(float x, float y, const char *key, int ic, float cd, float secs, int usable, float r, float g, float b) {
    const float s = GH_SLOT, lo[4] = { r * 0.10f, g * 0.10f, b * 0.12f, 0.95f }, hi[4] = { 0.08f + r * 0.36f, 0.08f + g * 0.36f, 0.08f + b * 0.36f, 0.95f };
    float cx = x + s * 0.5f, cy = y + s * 0.5f, k = usable ? 1.0f : 0.35f; char t[16];
    grad(x, y, s, s, lo, hi);
    glColor3f(r * k + 0.15f * k, g * k + 0.15f * k, b * k + 0.15f * k); icon(ic, cx, cy, s * 0.36f);
    if (cd > 0.0f) {                                       /* the sweep: what is left of the wait, clockwise from noon */
        if (cd > 1.0f) cd = 1.0f;
        glColor4f(0, 0, 0, 0.68f); glBegin(GL_TRIANGLE_FAN); glVertex2f(cx, cy);
        for (int i = 0; i <= 32; i++) {
            float a = 6.2831853f * (1.0f - cd + cd * (float)i / 32.0f), dx = sinf(a), dy = cosf(a), m = fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy);
            glVertex2f(cx + dx / m * s * 0.5f, cy + dy / m * s * 0.5f);
        }
        glEnd();
        if (secs > 0.0f) { snprintf(t, sizeof t, secs >= 9.95f ? "%.0f" : "%.1f", secs); gh_text_c(t, cx + 1, cy - 8, 2.2f, 1.0f, 0.9f, 0.35f); }
    }
    edge(x, y, s, s);
    if (usable && cd <= 0.0f) line_rect(x + 1, y + 1, s - 2, s - 2, r, g, b, 0.9f);
    gh_text_r(key, x + s - 2, y + s - 14, 1.5f, 1, 1, 1);
}
void gh_xp(float f) {
    gh_bar(362, 66, 556, 7, f, 0.55f, 0.25f, 0.85f, NULL);
    for (int i = 1; i < 10; i++) gh_rect(362.0f + 55.6f * (float)i, 66, 1, 7, 0, 0, 0, 0.8f);
}
void gh_ammo(const char *weapon, int rounds, int full, int reloading) {
    char b[16];
    gh_panel(932, 12, 118, 48);
    gh_text(weapon, 940, 45.0f + gh_tall(2.0f), gh_fit(weapon, 1.3f, 106), 1.0f, 0.82f, 0.25f);
    if (full <= 0) return;
    if (reloading) { gh_text("RELOADING", 940, 22, gh_fit("RELOADING", 1.7f, 106), 1.0f, 0.5f, 0.25f); return; }
    snprintf(b, sizeof b, "%d", rounds); gh_text(b, 940, 18, 3.2f, rounds * 4 <= full ? 1.0f : 1, rounds * 4 <= full ? 0.35f : 1, rounds * 4 <= full ? 0.25f : 1);
    float x = 940 + gh_text_w(b, 3.2f); snprintf(b, sizeof b, "/%d", full); gh_text(b, x, 18, 1.8f, 0.65f, 0.65f, 0.7f);
}

/* the guns, side on, muzzle right: x0 y0 x1 y1 in eighths of a slot */
int gh_weapon_icon(int w, float x, float y, float size, float r, float g, float b) {
    static const signed char S[10][5][4] = {
        { { 1, 3, 3, 4 }, { 3, 3, 7, 4 } },                                       /* knife */
        { { 1, 1, 3, 4 }, { 2, 4, 7, 5 }, { 3, 3, 5, 4 } },                       /* magnum */
        { { 0, 3, 2, 5 }, { 2, 4, 5, 5 }, { 5, 4, 8, 5 }, { 3, 1, 4, 4 }, { 2, 2, 3, 4 } }, /* rifle */
        { { 0, 2, 2, 4 }, { 2, 3, 8, 4 }, { 4, 2, 6, 3 }, { 2, 4, 7, 5 } },       /* shotgun */
        { { 0, 2, 2, 4 }, { 2, 3, 5, 4 }, { 5, 3, 8, 4 }, { 2, 5, 5, 6 }, { 3, 4, 4, 5 } }, /* sniper */
        { { 0, 3, 2, 4 }, { 2, 2, 3, 5 }, { 3, 3, 8, 4 } },                       /* katana */
        { { 0, 3, 8, 5 }, { 2, 1, 3, 3 }, { 7, 2, 8, 6 }, { 4, 1, 5, 3 } },       /* launcher */
        { { 1, 3, 8, 4 }, { 5, 0, 6, 2 }, { 6, 2, 7, 5 }, { 5, 5, 6, 7 }, { 2, 1, 5, 2 } }, /* bow */
        { { 3, 0, 4, 5 }, { 1, 5, 6, 7 } },                                       /* hammer */
        { { 2, 1, 5, 5 }, { 3, 5, 4, 6 }, { 5, 5, 7, 6 } } };                     /* spray can */
    if (w < 0 || w > 9) return 0;
    float u = size / 8.0f;
    for (int i = 0; i < 5; i++) {
        const signed char *q = S[w][i];
        if (q[2] <= q[0]) continue;
        float lit = i == 0 ? 0.65f : 1.0f; glColor3f(r * lit, g * lit, b * lit);
        glRectf(x + u * (float)q[0], y + u * (float)q[1], x + u * (float)q[2], y + u * (float)q[3]);
    }
    return 1;
}
