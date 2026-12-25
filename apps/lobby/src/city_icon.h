/* city_icon.h -- the one thing of a city you see from everywhere (packages/world/bigo_hoods.c bigo_icon_parts says what of it is solid).
 *
 * Founder 2026-12-24: "I want each time we spawn in a city I want it to feel unique". PARENA's bigo-kind-icon deals it: a clock tower, a
 * water tower with the city's name on it, a radio mast, a ring on its edge, a power station, a glass house, a big wheel, a spire.
 * It stands past where the level ends, so it is drawn whole from far away, with less of the haze over it than what is round it. */
#ifndef CITY_ICON_H
#define CITY_ICON_H

static const float ICON_WHITE[3] = { 0.93f, 0.92f, 0.88f }, ICON_RED[3] = { 0.80f, 0.20f, 0.16f }, ICON_DARK[3] = { 0.12f, 0.13f, 0.15f }, ICON_LAMP[3] = { 1.0f, 0.88f, 0.58f }, ICON_HOT[3] = { 1.0f, 0.24f, 0.18f };

static void icon_cone(float x, float y0, float y1, float z, float r, int n, const float c[3]) {
    for (int i = 0; i < n; i++) { float a = 6.2831853f * ((float)i + 0.5f) / (float)n, b = 6.2831853f * ((float)i + 1.5f) / (float)n, p[3][3] = { { x + cosf(b) * r, y0, z + sinf(b) * r }, { x + cosf(a) * r, y0, z + sinf(a) * r }, { x, y1, z } }, k[3];
        float m = (a + b) * 0.5f, h = y1 - y0, l = sqrtf(h * h + r * r); prop_shade(cosf(m) * h / l, r / l, sinf(m) * h / l, c, k); prop_tri(p[0], p[1], p[2], k, k, k); }
}
/* a disc standing up, looking along (nx, nz) */
static void icon_disc(float x, float y, float z, float nx, float nz, float r, int n, const float c[3], int lit) {
    float k[3]; if (lit) prop_shade(nx, 0, nz, c, k); else memcpy(k, c, sizeof k);
    for (int i = 0; i < n; i++) { float a = 6.2831853f * (float)i / (float)n, b = 6.2831853f * (float)(i + 1) / (float)n, p[3][3] = { { x, y, z }, { x - nz * cosf(a) * r, y + sinf(a) * r, z + nx * cosf(a) * r }, { x - nz * cosf(b) * r, y + sinf(b) * r, z + nx * cosf(b) * r } }; prop_tri(p[0], p[1], p[2], k, k, k); }
}
static void icon_mix(float out[3], const float a[3], const float b[3], float t) { for (int i = 0; i < 3; i++) out[i] = a[i] + (b[i] - a[i]) * t; }

static void icon_clock(float x, float y, float z, float night) {
    static const float slate[3] = { 0.26f, 0.32f, 0.36f }; float face[3], win[3], n4[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } }; icon_mix(face, ICON_WHITE, ICON_LAMP, night); icon_mix(win, ICON_DARK, ICON_LAMP, night * 0.8f);
    float s = 12.0f, p[4][3] = { { x - s, y + 140, z - s }, { x + s, y + 140, z - s }, { x + s, y + 140, z + s }, { x - s, y + 140, z + s } }, top[3] = { x, y + 178, z };
    for (int i = 0; i < 4; i++) { const float *a = p[i], *b = p[(i + 1) & 3]; float k[3]; prop_shade(n4[i][0] * 0.95f, 0.31f, n4[i][1] * 0.95f, slate, k); prop_tri(a, b, top, k, k, k); }
    prop_box(x, y + 182, z, 0.8f, 10, 0.8f, 0, 1, 0.85f, 0.70f, 0.30f, 1);
    int now = (int)(local_state.story_clock.start_minute) % 720; float hand[2] = { 6.2831853f * (float)now / 720.0f, 6.2831853f * (float)(SDL_GetTicks() / 1000u % 3600u) / 3600.0f };
    for (int i = 0; i < 4; i++) {
        float nx = n4[i][0], nz = n4[i][1], o = 15.75f, cx = x + nx * o, cz = z + nz * o, cy = y + 121;
        icon_disc(cx, cy, cz, nx, nz, 10.8f, 20, ICON_DARK, 1); icon_disc(cx + nx * 0.12f, cy, cz + nz * 0.12f, nx, nz, 9.6f, 20, face, night < 0.3f);
        for (int h = 0; h < 2; h++) { float a = hand[h], l = h ? 8.4f : 5.8f, w = h ? 0.45f : 0.7f, ux = -nz, uz = nx, sx = sinf(a), sy = cosf(a), q[4][3]; ux = nz; uz = -nx; ux = -ux; uz = -uz; for (int e = 0; e < 4; e++) { float along = e == 0 || e == 3 ? -1.2f : l, side = e < 2 ? -w : w, r = sx * along + sy * side, up = sy * along - sx * side; q[e][0] = cx + nx * 0.26f + ux * r; q[e][1] = cy + up; q[e][2] = cz + nz * 0.26f + uz * r; } prop_quad(q[0], q[1], q[2], q[3], ICON_DARK, 0); }
        for (int k = 0; k < 7; k++) for (int e = -1; e <= 1; e++) { float d = 13.12f, u = 7.0f * (float)e; prop_box(x + nx * d - nz * u, y + 18 + 12.5f * (float)k, z + nz * d + nx * u, nx != 0 ? 0.12f : 2.4f, 7.0f, nx != 0 ? 2.4f : 0.12f, 0, 1, win[0], win[1], win[2], night < 0.3f); }
    }
}
static void icon_water(float x, float y, float z, float dist) {
    static const float tank[3] = { 0.80f, 0.86f, 0.86f }, cap[3] = { 0.52f, 0.66f, 0.70f }; const float wire[3] = { 0.42f, 0.44f, 0.46f }; int n = dist < 400 ? 20 : 12;
    prop_post(x, y + 71, y + 78, z, 12, 21, n, tank[0] * 0.8f, tank[1] * 0.8f, tank[2] * 0.8f); prop_post(x, y + 78, y + 104, z, 21, 21, n, tank[0], tank[1], tank[2]); prop_post(x, y + 90, y + 91.2f, z, 21.2f, 21.2f, n, cap[0], cap[1], cap[2]); icon_cone(x, y + 104, y + 116, z, 22.4f, n, cap); prop_box(x, y + 118, z, 1.6f, 6, 1.6f, 0, 1, 0.6f, 0.6f, 0.6f, 1);
    for (int k = 0; k < 3; k++) { float a = y + 6 + 21.0f * (float)k, b = a + 21; for (int e = 0; e < 4; e++) { float s = e & 1 ? 17.0f : -17.0f; if (e < 2) { prop_line(x - 17, a, z + s, x + 17, b, z + s, wire); prop_line(x + 17, a, z + s, x - 17, b, z + s, wire); prop_line(x - 17, b, z + s, x + 17, b, z + s, wire); } else { prop_line(x + s, a, z - 17, x + s, b, z + 17, wire); prop_line(x + s, a, z + 17, x + s, b, z - 17, wire); prop_line(x + s, b, z - 17, x + s, b, z + 17, wire); } } }
    if (dist < 420) for (int k = 0; k < 20; k++) { float a = 6.2831853f * (float)k / 20, b = 6.2831853f * (float)(k + 1) / 20, r = 24; prop_line(x + cosf(a) * r, y + 72, z + sinf(a) * r, x + cosf(a) * r, y + 76, z + sinf(a) * r, wire); prop_line(x + cosf(a) * r, y + 76, z + sinf(a) * r, x + cosf(b) * r, y + 76, z + sinf(b) * r, wire); }
}
static void icon_mast(float x, float y, float z, float night, unsigned now_ms) {
    const float wire[3] = { 0.36f, 0.37f, 0.40f };
    for (int k = 0; k < 10; k++) { const float *c = k & 1 ? ICON_WHITE : ICON_RED; float w = 7.0f - 0.18f * (float)k; prop_box(x, y + 7.5f + 15.0f * (float)k, z, w, 15, w, 0, 1, c[0], c[1], c[2], 1); }
    prop_box(x, y + 166, z, 0.9f, 32, 0.9f, 0, 1, 0.85f, 0.85f, 0.85f, 1);
    for (int k = 0; k < 3; k++) for (int e = 0; e < 4; e++) { float a = 0.785f + 1.5708f * (float)e, r = 62, h = 50.0f + 48.0f * (float)k, gx = x + cosf(a) * r, gz = z + sinf(a) * r; prop_line(x, y + h, z, gx, bigo_city_ground_y(&g_bigo_city, gx, gz), gz, wire); }
    for (int k = 0; k < 4; k++) { float a = 1.1f + 1.7f * (float)k, h = 84.0f + 14.0f * (float)k, nx = cosf(a), nz = sinf(a); icon_disc(x + nx * 5, y + h, z + nz * 5, nx, nz, 4.2f, 12, ICON_WHITE, 1); }
    int on = (now_ms / 900u) & 1u; for (int k = 0; k < 3; k++) { float s = (k == 2 ? 3.4f : 2.4f) * (night > 0.2f ? 1.3f : 1.0f), h = k == 2 ? 183.0f : 52.0f + 50.0f * (float)k, c = on ? 1.0f : 0.35f; prop_box(x + (k < 2 ? 4.0f : 0), y + h, z, s, s, s, 0, 1, c, 0.14f * c, 0.10f * c, 0); }
}
static void icon_ring(float x, float y, float z, float night, unsigned now_ms, float dist) {
    static const float paint[3] = { 0.88f, 0.22f, 0.16f }; int n = dist < 700 ? 48 : 28, m = dist < 420 ? 10 : 6; float R = 78, cy = y + 86;
    for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) {
        float p[4][3], nn[3] = { 0, 0, 0 }, k[3]; for (int e = 0; e < 4; e++) { float a = 6.2831853f * (float)(i + (e == 1 || e == 2)) / (float)n, b = 6.2831853f * (float)(j + (e >= 2)) / (float)m, t = 7.6f, r = R + cosf(b) * t; p[e][0] = x + sinf(a) * r; p[e][1] = cy - cosf(a) * r; p[e][2] = z + sinf(b) * t; nn[0] += sinf(a) * cosf(b) * 0.25f; nn[1] -= cosf(a) * cosf(b) * 0.25f; nn[2] += sinf(b) * 0.25f; }
        prop_shade(nn[0], nn[1], nn[2], paint, k); prop_tri(p[0], p[1], p[2], k, k, k); prop_tri(p[0], p[2], p[3], k, k, k);
    }
    for (int i = 0; i < 40; i++) { float a = 6.2831853f * (float)i / 40, on = ((now_ms / 90u + (unsigned)i) % 10u) < 3 ? 1.0f : 0.25f + 0.45f * night; for (int e = -1; e <= 1; e += 2) prop_box(x + sinf(a) * R, cy - cosf(a) * R, z + 7.8f * (float)e, 1.7f, 1.7f, 0.6f, 0, 1, on, on * 0.92f, on * 0.70f, 0); }
}
static void icon_stacks(float x, float y, float z, float night, unsigned now_ms, float dist) {
    static const float brick[3] = { 0.60f, 0.36f, 0.28f }; float win[3]; icon_mix(win, HOOD_SKY, ICON_LAMP, night);
    for (int k = -1; k <= 1; k++) {
        float cx = x + 40.0f * (float)k, cz = z + 22, y0 = y + 38, r = 7.9f; int n = dist < 420 ? 14 : 8;
        prop_post(cx, y0, y + 154, cz, r + 1.2f, 6.6f, n, brick[0], brick[1], brick[2]);
        for (int b = 0; b < 3; b++) { const float *c = b & 1 ? ICON_RED : ICON_WHITE; float a = y + 122 + 11.0f * (float)b; prop_post(cx, a, a + 11, cz, 7.6f - 0.3f * (float)b, 7.4f - 0.3f * (float)b, n, c[0], c[1], c[2]); }
        prop_post(cx, y + 154, y + 156, cz, 7.6f, 7.6f, n, 0.3f, 0.3f, 0.32f); int on = (now_ms / 1100u + (unsigned)(k + 1)) & 1u; prop_box(cx, y + 158, cz, 2.0f, 2.0f, 2.0f, 0, 1, on ? 1.0f : 0.35f, 0.10f, 0.08f, 0);
        for (int i = 0; i < 9; i++) { float u = ((float)i + (float)(now_ms % 1400u) / 1400.0f) / 9.0f, s = 5.0f + 17.0f * u; float g = 0.60f + 0.26f * u; const float grey[3] = { g, g * 0.985f, g * 0.95f }; if (u > 0.93f) s *= (1.0f - u) / 0.07f; int id = i - (int)(now_ms / 1400u % 9u); prop_clump(cx + 92.0f * u * u + 26.0f * u, y + 158 + 62.0f * u, cz + 18.0f * u, s, (unsigned)((id + 18) % 9 + k * 31 + 77) * 2654435761u, 0, 0, grey); }
    }
    for (int e = 0; e < 2; e++) for (int k = 0; k < 9; k++) { float wz = e ? z + 42.1f : z - 14.1f; prop_box(x - 48 + 12.0f * (float)k, y + 25, wz, 6.5f, 20, 0.2f, 0, 1, win[0], win[1], win[2], night < 0.3f); }
}
static void icon_glass(float x, float y, float z, int pass) {
    static const float rib[3] = { 0.93f, 0.95f, 0.92f }; const int rows = 5, cols = 24; const float R = 44.0f, base = 20.0f;
    #define DOME(i, j, p) do { float t_ = 1.5707963f * (float)(j) / (float)rows, a_ = 6.2831853f * (float)(i) / (float)cols, c_ = cosf(a_), s_ = sinf(a_), k_ = 1.0f / fmaxf(fabsf(c_), fabsf(s_)), sq = k_ + (1.0f - k_) * fminf((float)(j) * 0.5f, 1.0f), r_ = R * cosf(t_) * sq; (p)[0] = x + c_ * r_; (p)[1] = y + base + 36.0f * sinf(t_); (p)[2] = z + s_ * r_; } while (0)
    if (pass) {      /* the panes: seen through */
        glBegin(GL_QUADS);
        for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++) { float p[4][3]; DOME(i, j, p[0]); DOME(i + 1, j, p[1]); DOME(i + 1, j + 1, p[2]); DOME(i, j + 1, p[3]); float k = 0.62f + 0.09f * (float)((i * 7 + j * 5) % 5); const float c[3] = { 0.62f * k, 0.90f * k, 0.86f * k }; float o[3]; prop_shade(0, 1, 0, c, o); glColor4f(fminf(o[0], 1), fminf(o[1], 1), fminf(o[2], 1), 0.42f); for (int e = 0; e < 4; e++) glVertex3fv(p[e]); }
        glEnd(); return;
    }
    for (int j = 0; j <= rows; j++) for (int i = 0; i < cols; i++) { float a[3], b[3], c[3]; DOME(i, j, a); DOME(i + 1, j, b); if (j < rows) { DOME(i, j + 1, c); prop_line(a[0], a[1], a[2], c[0], c[1], c[2], rib); } if (j < rows) prop_line(a[0], a[1], a[2], b[0], b[1], b[2], rib); }
    #undef DOME
    prop_post(x, y + 54, y + 62, z, 6, 6, 12, 0.93f, 0.95f, 0.92f); icon_cone(x, y + 62, y + 70, z, 7, 12, HOOD_TRIM); prop_box(x, y + 73, z, 0.7f, 8, 0.7f, 0, 1, 0.85f, 0.70f, 0.30f, 1);
}
static void icon_wheel(float x, float y, float z, float night, unsigned now_ms, float dist) {
    float cy = y + 64, turn = (float)(now_ms % 90000u) / 90000.0f * 6.2831853f; const int n = 32; const float steel[3] = { 0.92f, 0.91f, 0.88f };
    for (int e = -1; e <= 1; e += 2) for (int i = 0; i < n; i++) {
        float a = turn + 6.2831853f * (float)i / n, b = turn + 6.2831853f * (float)(i + 1) / n, X = x + 5.0f * (float)e; for (int q = 0; q < 2; q++) { float R = q ? 45.0f : 51.0f, w = q ? 0.5f : 1.1f, p[4][3] = { { X, cy + sinf(a) * (R - w), z + cosf(a) * (R - w) }, { X, cy + sinf(b) * (R - w), z + cosf(b) * (R - w) }, { X, cy + sinf(b) * (R + w), z + cosf(b) * (R + w) }, { X, cy + sinf(a) * (R + w), z + cosf(a) * (R + w) } }; prop_quad(p[0], p[1], p[2], p[3], steel, 1); }
        if (!(i & 1)) prop_line(X, cy, z, X, cy + sinf(a) * 51, z + cosf(a) * 51, steel);
        float on = ((now_ms / 160u + (unsigned)i) % 4u) ? 0.55f + 0.45f * night : 1.0f; const float *c = HOOD_NEON[(i / 4) % 4]; if (night > 0.05f || dist < 500) prop_box(X + 0.4f * (float)e, cy + sinf(a) * 51, z + cosf(a) * 51, 0.5f, 1.5f, 1.5f, 0, 1, c[0] * on, c[1] * on, c[2] * on, 0);
    }
    for (int i = 0; i < 16; i++) { float a = turn + 6.2831853f * (float)i / 16, gy = cy + sinf(a) * 51, gz = z + cosf(a) * 51; static const float paint[4][3] = { { 0.90f, 0.26f, 0.22f }, { 0.95f, 0.74f, 0.22f }, { 0.20f, 0.62f, 0.72f }, { 0.94f, 0.92f, 0.86f } }; const float *c = paint[i & 3]; prop_line(x - 5, gy, gz, x + 5, gy, gz, steel); prop_box(x, gy - 5.2f, gz, 6.0f, 3.0f, 6.0f, 0, 1, c[0], c[1], c[2], 1); prop_box(x, gy - 0.8f, gz, 6.6f, 0.8f, 6.6f, 0, 1, c[0], c[1], c[2], 1); if (dist < 420) for (int k = 0; k < 4; k++) prop_line(x + (k & 1 ? 2.8f : -2.8f), gy - 3.8f, gz + (k & 2 ? 2.8f : -2.8f), x + (k & 1 ? 2.8f : -2.8f), gy - 1.0f, gz + (k & 2 ? 2.8f : -2.8f), steel); }
    for (int e = -1; e <= 1; e += 2) for (int k = -1; k <= 1; k += 2) { float a[3] = { x + 11.0f * (float)e, cy, z - 2 }, b[3] = { x + 11.0f * (float)e, cy, z + 2 }, c[3] = { x + 13.0f * (float)e, y - 2, z + 30.0f * (float)k + 2 }, d[3] = { x + 13.0f * (float)e, y - 2, z + 30.0f * (float)k - 2 }; prop_quad(a, b, c, d, steel, 1); }
    prop_box(x, cy, z, 24, 5, 5, 0, 1, 0.80f, 0.24f, 0.22f, 1);
}
static void icon_spire(float x, float y, float z, float night, unsigned now_ms, float dist) {
    static const float gold[3] = { 0.80f, 0.68f, 0.40f }; float lit[3]; icon_mix(lit, gold, ICON_LAMP, night);
    static const float step[5][4] = { { 58, 52, 44, 0 }, { 42, 38, 104, 44 }, { 30, 28, 176, 104 }, { 20, 19, 220, 176 }, { 12, 11, 242, 220 } };
    for (int k = 0; k < 5; k++) {
        float hw = step[k][0], hd = step[k][1], top = y + step[k][2], lo = y + step[k][3]; prop_box(x, top - 0.6f, z, hw * 2 + 1.4f, 2.4f, hd * 2 + 1.4f, 0, 1, lit[0], lit[1], lit[2], night < 0.3f);
        if (k && dist < 900) for (int e = -1; e <= 1; e++) { prop_box(x + hw * 0.62f * (float)e, (lo + top) * 0.5f, z, 2.2f, top - lo, hd * 2 + 1.0f, 0, 1, 0.88f, 0.85f, 0.78f, 1); prop_box(x, (lo + top) * 0.5f, z + hd * 0.62f * (float)e, hw * 2 + 1.0f, top - lo, 2.2f, 0, 1, 0.88f, 0.85f, 0.78f, 1); }
    }
    prop_post(x, y + 242, y + 262, z, 11, 7, 8, lit[0], lit[1], lit[2]); prop_post(x, y + 262, y + 284, z, 6, 2.4f, 8, 0.88f, 0.85f, 0.78f); prop_post(x, y + 284, y + 326, z, 1.3f, 0.3f, 6, gold[0], gold[1], gold[2]);
    float on = (now_ms / 1000u) & 1u ? 1.0f : 0.35f; prop_box(x, y + 327, z, 2.6f, 2.6f, 2.6f, 0, 1, on, 0.14f * on, 0.10f * on, 0);
}
static void icon_words(int icon, float x, float y, float z, float dist) {
    char name[48]; bigo_city_name(&g_bigo_city, name, (int)sizeof name); if (dist > 900.0f) return;
    for (int k = 0; k < 4; k++) {
        BigoFrame f = { x, y, z, k }; float len = (float)strlen(name) * 6.0f;
        if (icon == BIGO_ICON_WATER) lot_sign(&f, 0, -21.6f, 95.0f, 30.0f / len, name, 0.16f, 0.22f, 0.30f);      /* the city's name, on its water */
        else if (icon == BIGO_ICON_RING && !(k & 1)) lot_sign(&f, 0, -8.4f, 3.2f, 0.42f, "BIG O", 0.98f, 0.94f, 0.84f);
        else if (icon == BIGO_ICON_STACKS && k == 0) lot_sign(&f, 0, -51.6f, 11.0f, 70.0f / len < 0.9f ? 70.0f / len : 0.9f, name, 0.95f, 0.92f, 0.82f);
        else if (icon == BIGO_ICON_WHEEL && k == 0) lot_sign(&f, 0, -40.4f, 9.4f, 26.0f / len, name, 1.0f, 0.86f, 0.40f);
        else if (icon == BIGO_ICON_CLOCK && k == 0) lot_sign(&f, 0, -19.4f, 7.0f, 30.0f / len, name, 0.30f, 0.26f, 0.20f);
    }
}
static void city_icon_draw(const RetroLightingState *lighting, const float *cam) {
    if (!city_here() || g_city_look_ready != 1 || phys_scene_id != SCENE_CUSTOM_LEVEL || !g_bigo_city.built) return;
    float x, y, z; int icon = bigo_icon_at(&g_bigo_city, &x, &y, &z); if (!icon) return;
    float dx = x - cam[0], dz = z - cam[2], dist = sqrtf(dx * dx + dz * dz); if (dist > 3200.0f) return;
    int bx, bz; bigo_city_icon(&g_bigo_city, &bx, &bz); int here = abs(bx - g_bigo_city.cbx) <= 3 && abs(bz - g_bigo_city.cbz) <= 3;
    CityLookLight L; L.l = lighting; city_look_light(&L); float night = city_night(&L), clear = 1.0f - 0.45f * fminf(fmaxf((dist - 260.0f) / 340.0f, 0.0f), 1.0f); unsigned now_ms = SDL_GetTicks();
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_POLYGON_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D); if (g_city_fog > 0.0f) glFogf(GL_FOG_DENSITY, g_city_fog * clear);
    city_ball_init(); prop_begin(&L, cam);
    if (!here || dist > 420.0f) {      /* what is solid of it, where the level does not reach or its walls would sink in the haze */
        const BigoIconPart *p; int n = bigo_icon_parts(icon, &p); for (int k = 0; k < n; k++) if (p[k].mat != 2) prop_box(x + p[k].x, y + p[k].y + p[k].h * 0.5f, z + p[k].z, p[k].w + 0.1f, p[k].h + 0.1f, p[k].d + 0.1f, 0, 1, p[k].r, p[k].g, p[k].b, 1);
    }
    switch (icon) {
        case BIGO_ICON_CLOCK: icon_clock(x, y, z, night); break; case BIGO_ICON_WATER: icon_water(x, y, z, dist); break; case BIGO_ICON_MAST: icon_mast(x, y, z, night, now_ms); break;
        case BIGO_ICON_RING: icon_ring(x, y, z, night, now_ms, dist); break; case BIGO_ICON_STACKS: icon_stacks(x, y, z, night, now_ms, dist); break; case BIGO_ICON_GLASS: icon_glass(x, y, z, 0); break;
        case BIGO_ICON_WHEEL: icon_wheel(x, y, z, night, now_ms, dist); break; case BIGO_ICON_SPIRE: icon_spire(x, y, z, night, now_ms, dist); break; default: break;
    }
    prop_flush(dist < 420.0f ? 2.2f : 1.4f); icon_words(icon, x, y, z, dist);
    if (icon == BIGO_ICON_GLASS) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); icon_glass(x, y, z, 1); glDepthMask(GL_TRUE); }
    if (g_city_fog > 0.0f) glFogf(GL_FOG_DENSITY, g_city_fog);
    glPopAttrib();
}
#endif
