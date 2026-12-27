/* city_water.h -- the water in BIG_O's cities, drawn: its surface, the white along the shore, what it looks like from below, spray, wakes,
 * the boats and the lighthouses.
 *
 * Founder 2026-12-25, with a prompt: "visible water rendering driven by packages/simulation/ocean.h". The surface is sampled from the same
 * function, at the same clock (g_bigo.sea.sec), as the hull and the swimmer (bigo_water.h bigo_wave_y): a crest you see is the crest that
 * lifts you. One tile is a block of the city, as in city_land.h: a height every eight units round you, every sixteen further off, coloured
 * by how deep it is there, and beyond the last tile a plain sheet to where the haze has everything. Plain arrays and two textures' worth of
 * fixed-function blending, which is what gl4es likes. The numbers are PARENA's (bigo_water_rules.prn, "what it looks like"). */
#ifndef CITY_WATER_H
#define CITY_WATER_H
#include "../../../packages/world/bigo_water.h"

int water_foam_cu(void); int water_deep_cu(void); int water_tint_pm(int, int, int); int water_murk_pm(int, int); int water_murk_alpha_pm(void);

static ProcTexture g_water_tex; static int g_water_ready;
/* a net of bright lines, as the sun makes on water: the edges between cells round scattered points, wrapped so that it tiles */
static void city_water_init(void) {
    if (g_water_ready) return;
    g_water_ready = -1; enum { W = 256, G = 7 };
    if (!proc_tex_create(&g_water_tex, W, W)) return;
    for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) {
        float u = (float)x / W, v = (float)y / W, a = u * 6.2831853f, b = v * 6.2831853f;
        float gx = (u + 0.018f * sinf(b * 2 + 1.0f) + 0.012f * sinf(a * 3 + b)) * G, gz = (v + 0.018f * sinf(a * 2) + 0.012f * cosf(b * 3 - a)) * G, d1 = 9, d2 = 9;
        for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
            int cx = (int)floorf(gx) + i, cz = (int)floorf(gz) + j; unsigned h = (unsigned)((cx % G + G) % G) * 73856093u ^ (unsigned)((cz % G + G) % G) * 19349663u ^ 0x3A7Eu; h ^= h >> 13; h *= 2654435761u; h ^= h >> 15;
            float px = (float)cx + 0.15f + 0.7f * (float)(h & 1023u) / 1023.0f, pz = (float)cz + 0.15f + 0.7f * (float)((h >> 10) & 1023u) / 1023.0f, d = hypotf(px - gx, pz - gz);
            if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
        }
        float e = 1.0f - (d2 - d1) / 0.20f; e = e < 0 ? 0 : e; e = e * e * (3 - 2 * e);
        unsigned char *q = &g_water_tex.pixels[(y * W + x) * 4]; q[0] = q[1] = q[2] = 255; q[3] = (unsigned char)(e * 255.0f);
    }
    proc_tex_upload(&g_water_tex); free(g_water_tex.pixels); g_water_tex.pixels = NULL; g_water_ready = 1;
}
static int city_water_here(void) { return city_here() && phys_scene_id == SCENE_CUSTOM_LEVEL && g_bigo_city.built && (g_bigo_city.coast || g_bigo_city.canal) && g_bigo.sea.on; }
static void city_water_eye(float cam[3]) {
    float mv[16]; glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    for (int i = 0; i < 3; i++) cam[i] = -(mv[i * 4] * mv[12] + mv[i * 4 + 1] * mv[13] + mv[i * 4 + 2] * mv[14]);
}
/* is the camera under it? How far; <= 0 no */
static float city_water_over(const float cam[3], int *where) { if (!city_water_here() || cam[1] > 2.0f || !bigo_water_at(&g_bigo_city, cam[0], cam[2], where)) return 0.0f; return bigo_wave_y(*where, cam[0], cam[2], g_bigo.sea.sec) - cam[1]; }

/* ---- from below: right after the haze has been set, before anything else is drawn ---------------------------------------------------------- */
static int g_water_under; static float g_water_murk[3];
static void city_water_murk(const SkyWeather *sky) {
    float cam[3]; int w = 0; city_water_eye(cam); float deep = city_water_over(cam, &w); g_water_under = deep > 0.0f; if (!g_water_under) return;
    float day = 1.0f - sky->night, k = (0.16f + 0.95f * (day < 0 ? 0 : day)) * (1.0f - 0.62f * (deep > 26.0f ? 1.0f : deep / 26.0f)) * (1.0f - 0.35f * sky->cover);
    for (int i = 0; i < 3; i++) g_water_murk[i] = (float)water_murk_pm(w, i) * 0.0016f * k;
    const float c[4] = { g_water_murk[0], g_water_murk[1], g_water_murk[2], 1.0f }; glFogfv(GL_FOG_COLOR, c); glFogf(GL_FOG_DENSITY, 1.98f / (w == BIGO_WATER_CANAL ? 62.0f : 105.0f));
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_FOG); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glColor4f(c[0], c[1], c[2], 1.0f); glBegin(GL_QUADS); glVertex3f(-1, -1, 0); glVertex3f(1, -1, 0); glVertex3f(1, 1, 0); glVertex3f(-1, 1, 0); glEnd();
    glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW); glPopMatrix(); glPopAttrib();
}

/* ---- the surface -------------------------------------------------------------------------------------------------------------------------------- */
#define WATER_N 27
typedef struct { unsigned key; int bx, bz, n, m, ok, where; float x0, z0, dx, dz; float bed[WATER_N * WATER_N]; } WaterTile;      /* n x m posts; the bed under each */
typedef struct { float x, y, z, u, v; unsigned char c[4]; } WaterVert;
static WaterTile g_water[64]; static WaterVert g_water_v[WATER_N * WATER_N]; static unsigned char g_water_c2[WATER_N * WATER_N][4]; static unsigned short g_water_i[(WATER_N - 1) * (WATER_N - 1) * 6];

static void water_tile(WaterTile *t, int bx, int bz, int where, int fine) {
    const float P = (float)g_bigo_city.pitch; t->key = g_bigo_city.key; t->bx = bx; t->bz = bz; t->where = where; t->ok = fine ? 2 : 1;
    if (where == BIGO_WATER_CANAL) { t->n = 5; t->m = fine ? 27 : 14; t->x0 = (float)bx * P - 14.2f; t->dx = 28.4f / 4.0f; t->z0 = (float)bz * P; t->dz = P / (float)(t->m - 1); }
    else { float from = bx == g_bigo_city.coast ? bigo_street_half(&g_bigo_city, 1, bx) + bigo_street_walk(&g_bigo_city, 1, bx) + 20.0f : 0.0f; t->n = t->m = fine ? 27 : 14; t->x0 = (float)bx * P + from; t->dx = (P - from) / (float)(t->n - 1); t->z0 = (float)bz * P; t->dz = P / (float)(t->m - 1); }
    for (int j = 0; j < t->m; j++) for (int i = 0; i < t->n; i++) t->bed[j * t->n + i] = where == BIGO_WATER_CANAL ? -9.0f : bigo_city_ground_y(&g_bigo_city, t->x0 + t->dx * (float)i, t->z0 + t->dz * (float)j);
}
static float g_water_zen[3];      /* what it mirrors straight up; low down it is the haze */
static void water_light(const CityLookLight *L, float top[3], float sky[3], float sun[3], float to[3], float *glint) {
    const RetroLightingState *l = L->l; for (int i = 0; i < 3; i++) top[i] = L->lit[0][i];
    float c[4]; glGetFloatv(GL_FOG_COLOR, c); for (int i = 0; i < 3; i++) { sky[i] = c[i]; g_water_zen[i] = c[i] * 0.35f + g_sky_weather.zen[i] * 0.70f; }
    float day = l->sun_intensity, k; const float s[3] = { l->sun_dir_x, l->sun_dir_y, l->sun_dir_z }, m[3] = { l->moon_dir_x, l->moon_dir_y, l->moon_dir_z }; const float *d = day > 0.06f ? s : m;
    k = 1.0f / sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2] + 1e-6f); if (d[1] < 0) k = -k; for (int i = 0; i < 3; i++) to[i] = d[i] * k;
    if (day > 0.06f) { sun[0] = 0.55f + 0.45f * l->sun_r; sun[1] = 0.50f + 0.45f * l->sun_g; sun[2] = 0.42f + 0.45f * l->sun_b; *glint = day > 1 ? 1 : day; } else { sun[0] = 0.62f; sun[1] = 0.70f; sun[2] = 0.86f; *glint = l->allow_moonlight ? 0.45f : 0.10f; }
}
static void water_draw_tile(const WaterTile *t, const float cam[3], const float top[3], const float sky[3], const float sun[3], const float to[3], float glint, int under) {
    const float foam = (float)water_foam_cu() * 0.01f, deep = (float)water_deep_cu() * 0.01f, sec = (float)fmod(g_bigo.sea.sec, 960.0); int n = t->n, m = t->m, N = 0, net = 0;
    float lo[3], hi[3]; for (int i = 0; i < 3; i++) { lo[i] = (float)water_tint_pm(t->where, 0, i) * 0.001f; hi[i] = (float)water_tint_pm(t->where, 1, i) * 0.001f; }
    static float y[WATER_N * WATER_N];
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) y[j * n + i] = bigo_wave_y(t->where, t->x0 + t->dx * (float)i, t->z0 + t->dz * (float)j, g_bigo.sea.sec);
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
        int k = j * n + i, i0 = i ? i - 1 : 0, i1 = i < n - 1 ? i + 1 : i, j0 = j ? j - 1 : 0, j1 = j < m - 1 ? j + 1 : j; WaterVert *v = &g_water_v[k]; unsigned char *c2 = g_water_c2[k];
        v->x = t->x0 + t->dx * (float)i; v->y = y[k]; v->z = t->z0 + t->dz * (float)j; v->u = v->x * (1.0f / 58.0f) - floorf(t->x0 * (1.0f / 58.0f)) + sec * 0.012f; v->v = v->z * (1.0f / 58.0f) - floorf(t->z0 * (1.0f / 58.0f)) + sec * 0.0083f;
        float nx = -(y[j * n + i1] - y[j * n + i0]) / (t->dx * (float)(i1 - i0)), nz = -(y[j1 * n + i] - y[j0 * n + i]) / (t->dz * (float)(j1 - j0)), l = 1.0f / sqrtf(nx * nx + 1.0f + nz * nz); nx *= l; nz *= l;
        float ex = cam[0] - v->x, ey = cam[1] - v->y, ez = cam[2] - v->z, d = sqrtf(ex * ex + ey * ey + ez * ez) + 0.001f; ex /= d; ey /= d; ez /= d;
        float see = fabsf(ex * nx + ey * l + ez * nz), sheen = 1.0f - see; sheen = sheen * sheen * sheen * (t->where == BIGO_WATER_CANAL ? 0.40f : 0.66f);      /* the flatter you look along it, the more of it is sky */
        float dp = y[k] - t->bed[k], q = dp <= 0 ? 0 : dp >= deep ? 1 : dp / deep; q = q * (2.0f - q);
        float r2 = 2.0f * (ex * nx + ey * l + ez * nz), spec = (r2 * nx - ex) * to[0] + (r2 * l - ey) * to[1] + (r2 * nz - ez) * to[2]; spec = spec > 0 ? spec * spec : 0; spec *= spec; spec *= spec; float wide = spec * spec * glint; spec *= spec; spec *= spec; spec = spec * spec * glint;
        float high = (r2 * l - ey) * 2.6f; high = high < 0 ? 0 : high > 1 ? 1 : high;
        float crest = nx * to[0] + nz * to[2], a = under ? 0.80f : dp <= 0 ? 0.0f : 0.30f + 0.66f * (q + sheen > 1 ? 1 : q + sheen); if (!under && dp < 0.5f && dp > 0) a *= dp * 2.0f; if (!under && dp > 0 && dp < foam && t->where == BIGO_WATER_SEA) { float w_ = 0.5f + 0.5f * sinf(sec * 0.9f + v->z * 0.05f + dp * 2.2f), f_ = (1.0f - dp / foam) * (0.35f + 0.65f * w_) * (dp < 0.25f ? dp * 4.0f : 1.0f); if (f_ > a) a = f_; }
        float wash = 0.5f + 0.5f * sinf(sec * 0.9f + v->z * 0.05f + dp * 2.2f);
        for (int e = 0; e < 3; e++) {
            float body = (lo[e] + (hi[e] - lo[e]) * q) * top[e] * (1.0f + crest * 2.4f), out = under ? g_water_murk[e] * 1.5f + sky[e] * 0.10f : body + (sky[e] + (g_water_zen[e] - sky[e]) * high - body) * sheen + sun[e] * spec * 0.55f;
            if (!under && dp > 0 && dp < foam && t->where == BIGO_WATER_SEA) { float k_ = (1.0f - dp / foam) * (0.45f + 0.55f * wash); out += ((float)water_tint_pm(t->where, 2, e) * 0.001f * top[e] - out) * k_ * 0.85f; }      /* the edge itself, that comes and goes */
            v->c[e] = prop_u8(out); c2[e] = prop_u8((0.62f * top[e] + 0.16f) + sun[e] * wide);
        }
        v->c[3] = prop_u8(a);
        /* the net of light on it, thicker where the sun is, thick where it breaks on the shore */
        float shore = dp > 0 && dp < foam * 1.7f && t->where == BIGO_WATER_SEA ? 1.0f - dp / (foam * 1.7f) : 0.0f, fade = d > 420.0f ? 0.0f : 1.0f - d / 420.0f;
        c2[3] = prop_u8(dp <= 0 && !under ? 0.0f : fade * (0.13f + 0.10f * (1.0f - q) + 0.5f * wide) + shore * (0.30f + 0.34f * wash)); if (under) c2[3] = prop_u8(0.30f * fade);
        if (c2[3] > net) net = c2[3];
        N++;
    }
    int I = 0; for (int j = 0; j + 1 < m; j++) for (int i = 0; i + 1 < n; i++) {
        int a = j * n + i, b = a + n; if (!under && y[a] < t->bed[a] && y[a + 1] < t->bed[a + 1] && y[b] < t->bed[b] && y[b + 1] < t->bed[b + 1]) continue;
        unsigned short *q = &g_water_i[I]; q[0] = (unsigned short)a; q[1] = (unsigned short)b; q[2] = (unsigned short)(b + 1); q[3] = (unsigned short)a; q[4] = (unsigned short)(b + 1); q[5] = (unsigned short)(a + 1); I += 6;
    }
    if (!I) return;
    glVertexPointer(3, GL_FLOAT, sizeof(WaterVert), &g_water_v[0].x); glTexCoordPointer(2, GL_FLOAT, sizeof(WaterVert), &g_water_v[0].u);
    glDisable(GL_TEXTURE_2D); glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(WaterVert), g_water_v[0].c); glDepthMask(GL_TRUE); glDrawElements(GL_TRIANGLES, I, GL_UNSIGNED_SHORT, g_water_i);
    if (net < 3) return;      /* (too far off for the lines on it) */
    glEnable(GL_TEXTURE_2D); glColorPointer(4, GL_UNSIGNED_BYTE, 4, g_water_c2); glDepthMask(GL_FALSE); glDepthFunc(GL_LEQUAL); glDrawElements(GL_TRIANGLES, I, GL_UNSIGNED_SHORT, g_water_i);
    if (t->ok == 2) {      /* a second net, smaller, going another way: together they never repeat */
        for (int k = 0; k < N; k++) { WaterVert *v = &g_water_v[k]; v->u = v->x * (1.0f / 27.0f) - floorf(t->x0 * (1.0f / 27.0f)) - sec * 0.021f; v->v = v->z * (1.0f / 27.0f) - floorf(t->z0 * (1.0f / 27.0f)) + sec * 0.017f; g_water_c2[k][3] = (unsigned char)(g_water_c2[k][3] * 0.55f); }
        glDrawElements(GL_TRIANGLES, I, GL_UNSIGNED_SHORT, g_water_i);
    }
    glDepthFunc(GL_LESS);
}
/* all of the sea that is not in the window: flat, and by then the haze's colour */
static void water_far(const float cam[3], const float top[3], const float sky[3]) {
    const BigoCity *c = &g_bigo_city; const float P = (float)c->pitch, F = 3200.0f; float x0 = (float)c->coast * P + 60.0f, wx0 = (float)(c->cbx - 3) * P, wx1 = (float)(c->cbx + 4) * P, wz0 = (float)(c->cbz - 3) * P, wz1 = (float)(c->cbz + 4) * P;
    if (x0 > cam[0] + F) return;
    if (wx0 > x0) x0 = wx0 > cam[0] - F ? (x0 > cam[0] - F ? x0 : cam[0] - F) : x0;
    float xm = wx1 > x0 ? wx1 : x0, near_[3], k[3]; for (int i = 0; i < 3; i++) { near_[i] = (float)water_tint_pm(0, 1, i) * 0.001f * top[i]; k[i] = near_[i] + (sky[i] * 0.7f + g_water_zen[i] * 0.3f - near_[i]) * 0.62f; }
    const float r[4][4] = { { x0, cam[2] - F, cam[0] + F, wz0 }, { x0, wz1, cam[0] + F, cam[2] + F }, { xm, wz0, cam[0] + F, wz1 }, { x0, wz0, wx0 > x0 ? wx0 : x0, wz1 } };
    glDisable(GL_TEXTURE_2D); glDepthMask(GL_TRUE); glColor4f(k[0], k[1], k[2], 1.0f);
    for (int q = 0; q < 4; q++) if (r[q][2] > r[q][0] + 1.0f && r[q][3] > r[q][1] + 1.0f) for (int a = 0; a < 6; a++) {      /* (in strips: the haze is worked out at the corners on some machines) */
        float z0 = r[q][1] + (r[q][3] - r[q][1]) * (float)a / 6.0f, z1 = r[q][1] + (r[q][3] - r[q][1]) * (float)(a + 1) / 6.0f;
        glBegin(GL_TRIANGLE_STRIP); for (int b = 0; b <= 8; b++) { float x = r[q][0] + (r[q][2] - r[q][0]) * (float)b / 8.0f; glVertex3f(x, -0.05f, z0); glVertex3f(x, -0.05f, z1); } glEnd();
    }
}

/* ---- spray, wakes --------------------------------------------------------------------------------------------------------------------------------- */
#define WAKE_N 26
static struct { float x[WAKE_N], z[WAKE_N], dx[WAKE_N], dz[WAKE_N], v[WAKE_N]; double at[WAKE_N]; int n; } g_wake[MAX_BUGGIES];
static void fleet_foam(const float top[3]); static void fleet_smoke(const float cam[3], const float top[3]);
static void water_wakes(const float top[3]) {
    double now = g_bigo.sea.sec;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        const BuggyState *b = &local_state.buggies[k]; if (!b->active || !b->boat || bigo_boat_decked(b->boat)) { g_wake[k].n = 0; continue; }      /* (a ship's: fleet_draw.h) */
        const float aft = b->boat == BIGO_BOAT_SKIFF ? 3.2f : bigo_fleet_kind(b->boat)->hl * 0.92f, wide = bigo_fleet_kind(b->boat)->hw / 1.95f;
        float a = -b->yaw * 0.0174533f, fx = sinf(a), fz = -cosf(a), sx = b->x - fx * aft, sz = b->z - fz * aft, v = hypotf(b->vx, b->vz); int n = g_wake[k].n, last = n ? n - 1 : 0;
        if (n && (fabs(now - g_wake[k].at[last]) > 9.0 || now < g_wake[k].at[last])) n = g_wake[k].n = 0;
        if (v > 0.12f && (!n || hypotf(sx - g_wake[k].x[last], sz - g_wake[k].z[last]) > 5.0f)) {
            if (n == WAKE_N) { memmove(g_wake[k].x, g_wake[k].x + 1, sizeof(float) * (WAKE_N - 1)); memmove(g_wake[k].z, g_wake[k].z + 1, sizeof(float) * (WAKE_N - 1)); memmove(g_wake[k].dx, g_wake[k].dx + 1, sizeof(float) * (WAKE_N - 1)); memmove(g_wake[k].dz, g_wake[k].dz + 1, sizeof(float) * (WAKE_N - 1)); memmove(g_wake[k].v, g_wake[k].v + 1, sizeof(float) * (WAKE_N - 1)); memmove(g_wake[k].at, g_wake[k].at + 1, sizeof(double) * (WAKE_N - 1)); n--; }
            g_wake[k].x[n] = sx; g_wake[k].z[n] = sz; g_wake[k].dx[n] = cosf(a); g_wake[k].dz[n] = sinf(a); g_wake[k].v[n] = v; g_wake[k].at[n] = now; g_wake[k].n = ++n;
        }
        int w = 0; if (n < 2 || !bigo_water_at(&g_bigo_city, b->x, b->z, &w)) continue;
        for (int side = -1; side <= 1; side++) {      /* the two arms of it, and the churned middle */
            glBegin(GL_TRIANGLE_STRIP);
            for (int i = 0; i <= n; i++) {
                float x = i < n ? g_wake[k].x[i] : sx, z = i < n ? g_wake[k].z[i] : sz, dx = i < n ? g_wake[k].dx[i] : cosf(a), dz = i < n ? g_wake[k].dz[i] : sinf(a), sp = i < n ? g_wake[k].v[i] : v, age = i < n ? (float)(now - g_wake[k].at[i]) : 0.0f, al = (1.0f - age / 2.6f) * (sp > 0.9f ? 1 : sp / 0.9f); if (al < 0) al = 0;
                float out = side ? 1.5f * wide + age * 6.0f * (0.4f + sp) : 0.0f, half = side ? 0.5f + age * 0.9f : 1.5f * wide + age * 0.6f, c0 = (float)side * out - half, c1 = (float)side * out + half;
                glColor4f(0.90f * top[0] + 0.06f, 0.95f * top[1] + 0.06f, 0.96f * top[2] + 0.06f, al * (side ? 0.62f : 0.44f));
                glTexCoord2f((x + dx * c0) / 11.0f, (z + dz * c0) / 11.0f); glVertex3f(x + dx * c0, bigo_wave_y(w, x + dx * c0, z + dz * c0, now) + 0.14f, z + dz * c0);
                glTexCoord2f((x + dx * c1) / 11.0f, (z + dz * c1) / 11.0f); glVertex3f(x + dx * c1, bigo_wave_y(w, x + dx * c1, z + dz * c1, now) + 0.14f, z + dz * c1);
            }
            glEnd();
        }
    }
}
static void water_spray(const float cam[3], const float top[3], unsigned now_ms) {
    for (int k = 0; k < BIGO_SPLASHES; k++) {
        const BigoSplash *p = &g_bigo.sea.splash[k]; if (!p->ms || now_ms < p->ms) continue;
        float t = (float)(now_ms - p->ms) * 0.001f, s = p->size, y; int w = 0; if (t > 1.5f || !bigo_water_at(&g_bigo_city, p->x, p->z, &w)) continue;
        y = bigo_wave_y(w, p->x, p->z, g_bigo.sea.sec); const int shot = s < 0.3f;      /* a bullet's: a spit of water, gone at once */
        float r = shot ? 0.2f + t * 2.4f : (0.8f + t * 7.0f) * (0.5f + s), a = 1.0f - t / (shot ? 0.5f : 1.3f), off = sqrtf((p->x - cam[0]) * (p->x - cam[0]) + (y - cam[1]) * (y - cam[1]) + (p->z - cam[2]) * (p->z - cam[2])); if (a <= 0) continue;
        if (off < 9.0f) a *= 0.25f + 0.75f * off / 9.0f;      /* not a white sheet over your eyes when it is you who fell in */
        glColor4f(0.92f * top[0] + 0.06f, 0.96f * top[1] + 0.06f, 0.97f * top[2] + 0.06f, a * 0.8f);
        glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 20; i++) { float e = (float)i * 0.31415927f, c = cosf(e), q = sinf(e), r1 = r * 0.72f; glVertex3f(p->x + c * r1, y + 0.12f, p->z + q * r1); glVertex3f(p->x + c * r, y + 0.12f, p->z + q * r); } glEnd();
        glBegin(GL_QUADS);
        for (int i = 0; i < (shot ? 8 : 26); i++) {      /* drops: up, out and down again */
            float h0 = prop_deal((unsigned)k * 977u + p->ms, i), h1 = prop_deal((unsigned)k * 577u + p->ms, i + 40), e = h0 * 6.2831853f, up = (7.0f + 13.0f * h1) * (0.5f + 0.7f * s), h = up * t - 17.0f * t * t, out = (1.0f + 4.5f * h0) * s * t + 0.4f, z = (0.16f + 0.26f * h1) * (shot ? 0.3f : 0.6f + 0.6f * s); if (h < 0) continue;
            float x = p->x + cosf(e) * out, q = p->z + sinf(e) * out; glVertex3f(x - z, y + h, q); glVertex3f(x, y + h - z, q); glVertex3f(x + z, y + h, q); glVertex3f(x, y + h + z * 1.3f, q);
        }
        glEnd();
    }
}

/* ---- after everything that is solid ----------------------------------------------------------------------------------------------------------------- */
static void city_water_draw(const RetroLightingState *lighting, unsigned now_ms) {
    if (!city_water_here() || g_city_look_ready != 1) return;
    city_water_init(); if (g_water_ready != 1) return;
    const BigoCity *c = &g_bigo_city; float cam[3], top[3], sky[3], sun[3], to[3], glint; int w = 0; city_water_eye(cam); int under = city_water_over(cam, &w) > 0.0f;
    CityLookLight L; L.l = lighting; city_look_light(&L); water_light(&L, top, sky, sun, to, &glint);
    float mv[16]; glGetFloatv(GL_MODELVIEW_MATRIX, mv); const float ahead[3] = { -mv[2], -mv[6], -mv[10] }, P = (float)c->pitch; int hx = (int)floorf(cam[0] / P), hz = (int)floorf(cam[2] / P);
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_POLYGON_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDisable(GL_ALPHA_TEST); glShadeModel(GL_SMOOTH);
    glBindTexture(GL_TEXTURE_2D, g_water_tex.tex_id); glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    if (c->coast && !under) water_far(cam, top, sky);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    for (int j = 0; j < 7; j++) for (int i = 0; i < 8; i++) {
        int bx = c->cbx - 3 + i, bz = c->cbz - 3 + j, where = c->coast ? BIGO_WATER_SEA : BIGO_WATER_CANAL, fine; if (where == BIGO_WATER_SEA ? i == 7 || !bigo_sea_block(c, bx) : !bigo_highway(c, bx)) continue;
        float cx = ((float)bx + (where ? 0.0f : 0.5f)) * P - cam[0], cz = ((float)bz + 0.5f) * P - cam[2]; if (cx * ahead[0] - cam[1] * ahead[1] + cz * ahead[2] < -160.0f) continue;
        fine = abs(bx - hx) <= 1 && abs(bz - hz) <= 1; WaterTile *t = &g_water[(bx & 7) * 8 + (bz & 7)];
        if (!t->ok || t->key != c->key || t->bx != bx || t->bz != bz || t->ok != 1 + fine) water_tile(t, bx, bz, where, fine);
        water_draw_tile(t, cam, top, sky, sun, to, glint, under);
    }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    glEnable(GL_TEXTURE_2D); glDepthMask(GL_FALSE); water_wakes(top); fleet_foam(top); glDisable(GL_TEXTURE_2D); fleet_smoke(cam, top); water_spray(cam, top, now_ms);
    if (under) {
        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity(); glDisable(GL_DEPTH_TEST); glDisable(GL_FOG);      /* all of it through the water */
        glColor4f(g_water_murk[0], g_water_murk[1], g_water_murk[2], (float)water_murk_alpha_pm() * 0.001f); glBegin(GL_QUADS); glVertex3f(-1, -1, 0); glVertex3f(1, -1, 0); glVertex3f(1, 1, 0); glVertex3f(-1, 1, 0); glEnd();
        glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW); glPopMatrix(); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG);
        /* specks that hang in it: without them nothing tells you that you move */
        glColor4f(g_water_murk[0] * 2.2f + 0.08f, g_water_murk[1] * 2.0f + 0.08f, g_water_murk[2] * 1.9f + 0.08f, 0.55f); glBegin(GL_QUADS);
        for (int k = 0; k < 90; k++) {
            float p[3]; for (int e = 0; e < 3; e++) { float at = prop_deal(0x5EA5u + (unsigned)e * 131u, k) * 44.0f + (e == 1 ? (float)fmod(g_bigo.sea.sec, 440.0) * 0.1f : 0.0f) - cam[e]; at -= floorf(at / 44.0f) * 44.0f; p[e] = cam[e] + at - 22.0f; }
            float s = 0.035f + 0.05f * prop_deal(0x77u, k); glVertex3f(p[0] - s * mv[0] - s * mv[1], p[1] - s * mv[4] - s * mv[5], p[2] - s * mv[8] - s * mv[9]); glVertex3f(p[0] + s * mv[0] - s * mv[1], p[1] + s * mv[4] - s * mv[5], p[2] + s * mv[8] - s * mv[9]);
            glVertex3f(p[0] + s * mv[0] + s * mv[1], p[1] + s * mv[4] + s * mv[5], p[2] + s * mv[8] + s * mv[9]); glVertex3f(p[0] - s * mv[0] + s * mv[1], p[1] - s * mv[4] + s * mv[5], p[2] - s * mv[8] + s * mv[9]);
        }
        glEnd();
    }
    glBindTexture(GL_TEXTURE_2D, 0); glPopAttrib();
}

/* ---- boats, lighthouses, and what is tied up at a pier ------------------------------------------------------------------------------------------------- */
typedef struct { float o[3], r[3], u[3], f[3]; } BoatFrame;      /* right, up, and the bow's way */
static void boat_at(const BoatFrame *b, float x, float y, float z, float out[3]) { for (int i = 0; i < 3; i++) out[i] = b->o[i] + b->r[i] * x + b->u[i] * y + b->f[i] * z; }
static void boat_quad(const BoatFrame *b, const float p[4][3], const float rgb[3]) { float q[4][3]; for (int i = 0; i < 4; i++) boat_at(b, p[i][0], p[i][1], p[i][2], q[i]); prop_quad(q[0], q[1], q[2], q[3], rgb, 1); }
static void boat_box(const BoatFrame *b, float x0, float x1, float y0, float y1, float z0, float z1, float r, float g, float bl) {
    const float c[3] = { r, g, bl };
    const float f[6][4][3] = { { { x0, y1, z1 }, { x1, y1, z1 }, { x1, y1, z0 }, { x0, y1, z0 } }, { { x0, y0, z1 }, { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 } }, { { x1, y0, z0 }, { x0, y0, z0 }, { x0, y1, z0 }, { x1, y1, z0 } }, { { x1, y0, z1 }, { x1, y0, z0 }, { x1, y1, z0 }, { x1, y1, z1 } }, { { x0, y0, z0 }, { x0, y0, z1 }, { x0, y1, z1 }, { x0, y1, z0 } }, { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y0, z1 }, { x0, y0, z1 } } };
    for (int i = 0; i < 6; i++) boat_quad(b, f[i], c);
}
static void boat_line(const BoatFrame *b, float ax, float ay, float az, float bx, float by, float bz) { static const float INK[3] = { 0.05f, 0.05f, 0.06f }; float p[3], q[3]; boat_at(b, ax, ay, az, p); boat_at(b, bx, by, bz, q); prop_line(p[0], p[1], p[2], q[0], q[1], q[2], INK); }
int street_paint_pm(int, int);
static void water_boat(const BuggyState *b, float d) {
    /* the hull in seven slices from the stern to the bow: how far along, half its beam at the top and at the chine, its rail, its chine, its keel */
    static const float S[7][6] = { { -4.6f, 1.75f, 1.45f, 2.05f, 0.42f, 0.10f }, { -2.4f, 1.92f, 1.58f, 2.05f, 0.42f, 0.02f }, { 0.0f, 1.95f, 1.52f, 2.12f, 0.48f, 0.0f }, { 1.9f, 1.72f, 1.20f, 2.26f, 0.64f, 0.06f }, { 3.4f, 1.18f, 0.70f, 2.46f, 0.98f, 0.26f }, { 4.5f, 0.52f, 0.26f, 2.64f, 1.52f, 0.86f }, { 5.2f, 0.05f, 0.04f, 2.76f, 2.10f, 1.70f } };
    BoatFrame q; float a = -b->yaw * 0.0174533f, p = b->pitch * 0.0174533f, r = b->roll * 0.0174533f, f0[3] = { sinf(a), 0, -cosf(a) }, r0[3] = { cosf(a), 0, sinf(a) };
    for (int i = 0; i < 3; i++) q.f[i] = f0[i] * cosf(p); q.f[1] = sinf(p); float u0[3] = { -f0[0] * sinf(p), cosf(p), -f0[2] * sinf(p) };
    for (int i = 0; i < 3; i++) { q.r[i] = r0[i] * cosf(r) - u0[i] * sinf(r); q.u[i] = u0[i] * cosf(r) + r0[i] * sinf(r); }
    q.o[0] = b->x; q.o[1] = b->y - 2.0f - 0.05f; q.o[2] = b->z;
    int paint = bigo_cars_paint(b), wreck = b->health <= 0; if (paint < 0) paint = 0;
    float hull[3], band[3] = { 0.90f, 0.88f, 0.82f }, under[3] = { 0.42f, 0.16f, 0.13f }, deck[3] = { 0.62f, 0.50f, 0.36f }, in[3] = { 0.80f, 0.79f, 0.74f }; for (int i = 0; i < 3; i++) { hull[i] = (float)street_paint_pm(paint, i) * 0.001f; if (wreck) { hull[i] *= 0.25f; band[i] *= 0.25f; under[i] *= 0.4f; deck[i] *= 0.3f; in[i] *= 0.25f; } }
    for (int k = 0; k < 6; k++) for (int s = -1; s <= 1; s += 2) {
        const float *A = S[k], *B = S[k + 1]; float e = (float)s, ya = A[4] + (A[3] - A[4]) * 0.68f, yb = B[4] + (B[3] - B[4]) * 0.68f, wa = A[2] + (A[1] - A[2]) * 0.68f, wb = B[2] + (B[1] - B[2]) * 0.68f;
        #define SIDE(Y0, W0, Y1, W1, Y2, W2, Y3, W3, C) do { const float v_[4][3] = { { e * (W0), Y0, A[0] }, { e * (W1), Y1, B[0] }, { e * (W2), Y2, B[0] }, { e * (W3), Y3, A[0] } }, w_[4][3] = { { e * (W1), Y1, B[0] }, { e * (W0), Y0, A[0] }, { e * (W3), Y3, A[0] }, { e * (W2), Y2, B[0] } }; if (s < 0) boat_quad(&q, v_, C); else boat_quad(&q, w_, C); } while (0)
        SIDE(A[5], 0.0f, B[5], 0.0f, B[4], B[2], A[4], A[2], under); SIDE(A[4], A[2], B[4], B[2], yb, wb, ya, wa, hull); SIDE(ya, wa, yb, wb, B[3], B[1], A[3], A[1], band);
        #undef SIDE
        float ia = A[1] - 0.22f, ib = B[1] - 0.22f > 0.02f ? B[1] - 0.22f : 0.02f, fl = 0.80f;      /* the rail, and the inside down to the floor */
        const float rail[2][4][3] = { { { e * A[1], A[3], A[0] }, { e * B[1], B[3], B[0] }, { e * ib, B[3], B[0] }, { e * ia, A[3], A[0] } }, { { e * B[1], B[3], B[0] }, { e * A[1], A[3], A[0] }, { e * ia, A[3], A[0] }, { e * ib, B[3], B[0] } } };
        const float wall[2][4][3] = { { { e * ia, fl, A[0] }, { e * ia, A[3], A[0] }, { e * ib, B[3], B[0] }, { e * ib, fl, B[0] } }, { { e * ib, fl, B[0] }, { e * ib, B[3], B[0] }, { e * ia, A[3], A[0] }, { e * ia, fl, A[0] } } };
        boat_quad(&q, rail[s < 0], deck); if (k < 4) boat_quad(&q, wall[s < 0], in);
        if (d < 130.0f) { boat_line(&q, e * A[1], A[3], A[0], e * B[1], B[3], B[0]); boat_line(&q, e * A[2], A[4], A[0], e * B[2], B[4], B[0]); }
    }
    { const float *A = S[0]; const float t[4][3] = { { A[1], A[3], A[0] }, { -A[1], A[3], A[0] }, { -A[2], A[4], A[0] }, { A[2], A[4], A[0] } }, t2[4][3] = { { A[2], A[4], A[0] }, { -A[2], A[4], A[0] }, { 0.01f, A[5], A[0] }, { 0, A[5], A[0] } }; boat_quad(&q, t, band); boat_quad(&q, t2, under); if (d < 130.0f) boat_line(&q, A[1], A[3], A[0], -A[1], A[3], A[0]); }
    { const float fl[4][3] = { { -1.62f, 0.80f, -4.5f }, { 1.62f, 0.80f, -4.5f }, { 1.5f, 0.80f, 1.9f }, { -1.5f, 0.80f, 1.9f } }, fb[4][3] = { { fl[3][0], fl[3][1], fl[3][2] }, { fl[2][0], fl[2][1], fl[2][2] }, { fl[1][0], fl[1][1], fl[1][2] }, { fl[0][0], fl[0][1], fl[0][2] } }; boat_quad(&q, fb, deck); }
    const float fore[4][3] = { { -1.50f, 2.24f, 1.9f }, { 1.50f, 2.24f, 1.9f }, { 0.34f, 2.62f, 4.5f }, { -0.34f, 2.62f, 4.5f } }, bulk[4][3] = { { 1.5f, 0.80f, 1.9f }, { -1.5f, 0.80f, 1.9f }, { -1.5f, 2.24f, 1.9f }, { 1.5f, 2.24f, 1.9f } }; const float fore2[4][3] = { { fore[3][0], fore[3][1], fore[3][2] }, { fore[2][0], fore[2][1], fore[2][2] }, { fore[1][0], fore[1][1], fore[1][2] }, { fore[0][0], fore[0][1], fore[0][2] } }; boat_quad(&q, fore2, deck); boat_quad(&q, bulk, in);
    float k = wreck ? 0.3f : 1.0f; boat_box(&q, -1.55f, 1.55f, 1.35f, 1.55f, -2.5f, -1.5f, 0.52f * k, 0.40f * k, 0.27f * k); boat_box(&q, -1.6f, 1.6f, 1.35f, 1.55f, -4.4f, -3.6f, 0.52f * k, 0.40f * k, 0.27f * k);      /* two benches */
    boat_box(&q, -0.95f, 0.95f, 0.80f, 2.55f, 0.75f, 1.35f, band[0], band[1], band[2]); boat_box(&q, -0.95f, 0.95f, 2.55f, 3.35f, 1.20f, 1.28f, 0.36f * k, 0.48f * k, 0.54f * k);      /* the console, its screen */
    boat_box(&q, -0.42f, 0.42f, 2.42f, 2.50f, 0.40f, 0.76f, 0.10f, 0.10f, 0.11f);
    float s = sinf(b->steer_wheel * 0.5f) * 0.9f; boat_box(&q, -0.52f - s * 0.2f, 0.52f - s * 0.2f, 1.75f, 3.05f, -5.85f, -4.75f, 0.15f, 0.16f, 0.18f); boat_box(&q, -0.54f - s * 0.2f, 0.54f - s * 0.2f, 2.52f, 2.72f, -5.90f, -4.72f, hull[0], hull[1], hull[2]); boat_box(&q, -0.17f - s * 0.4f, 0.17f - s * 0.4f, -0.45f, 1.75f, -5.55f, -5.05f, 0.18f, 0.19f, 0.21f);
}
static void water_lighthouse(const BigoPier *p, float night) {
    float x = p->x1 - 9.0f, z = p->z, y = p->y; static const float R[3] = { 0.72f, 0.16f, 0.12f };
    for (int k = 0; k < 3; k++) prop_post(x, y + 10.0f + 14.0f * (float)k, y + 17.0f + 14.0f * (float)k, z, 6.25f, 6.25f, 12, R[0], R[1], R[2]);
    prop_post(x, y + 4.0f, y + 49.0f, z, 6.15f, 6.15f, 12, 0.90f, 0.89f, 0.85f); prop_post(x, y + 49.0f, y + 50.4f, z, 8.2f, 8.2f, 12, 0.24f, 0.25f, 0.28f); prop_post(x, y + 50.4f, y + 50.5f, z, 8.2f, 0.1f, 12, 0.30f, 0.31f, 0.33f); prop_post(x, y + 50.4f, y + 56.0f, z, 3.6f, 3.6f, 8, 0.62f + 0.38f * night, 0.62f + 0.30f * night, 0.50f + 0.12f * night); prop_post(x, y + 56.0f, y + 60.5f, z, 5.2f, 0.2f, 12, R[0], R[1], R[2]);
}
/* what lives down there: weed that leans with the swell, and fish that go round together and do not care for you */
static void water_life(const float *cam) {
    const float P = (float)g_bigo_city.pitch, s = (float)fmod(g_bigo.sea.sec, 3600.0); if (cam[1] > 6.0f || cam[0] < (float)g_bigo_city.coast * P + 60.0f) return;      /* (from above the water hides it) */
    int gx = (int)floorf(cam[0] / 13.0f), gz = (int)floorf(cam[2] / 13.0f);
    for (int j = -6; j <= 6; j++) for (int i = -6; i <= 6; i++) {
        unsigned h = (unsigned)(gx + i) * 73856093u ^ (unsigned)(gz + j) * 19349663u ^ g_bigo_city.seed; h ^= h >> 13; h *= 2654435761u; h ^= h >> 15; if (h % 5u > 1u) continue;
        float x = ((float)(gx + i) + (float)((h >> 4) & 63u) / 64.0f) * 13.0f, z = ((float)(gz + j) + (float)((h >> 10) & 63u) / 64.0f) * 13.0f, y = bigo_city_ground_y(&g_bigo_city, x, z); if (y > -7.0f || !prop_seen(x, y + 4.0f, z, 6.0f)) continue;
        int n = 3 + (int)((h >> 16) % 3u); float tall = 3.0f + (float)((h >> 19) & 15u) * 0.42f; const float g[2][3] = { { 0.20f, 0.42f, 0.18f }, { 0.36f, 0.40f, 0.14f } };
        for (int k = 0; k < n; k++) {
            float a = (float)k * 2.1f + (float)(h & 7u), bx = x + cosf(a) * 0.7f, bz = z + sinf(a) * 0.7f, w = 0.34f, px = bx, py = y - 0.2f, pz = bz, t = tall * (0.7f + 0.3f * (float)((h >> k) & 3u) / 3.0f);
            for (int q = 1; q <= 4; q++) {
                float u = (float)q * 0.25f, sway = sinf(s * 0.9f + x * 0.11f - u * 1.6f + (float)k) * u * u * 1.5f, nx = bx + sway, ny = y + t * u, nz = bz + sway * 0.4f, r0 = w * (1.0f - (u - 0.25f) * 0.9f), r1 = w * (1.0f - u * 0.9f), c = cosf(a), e = sinf(a);
                float A[3] = { px - c * r0, py, pz - e * r0 }, B[3] = { px + c * r0, py, pz + e * r0 }, C[3] = { nx + c * r1, ny, nz + e * r1 }, D[3] = { nx - c * r1, ny, nz - e * r1 }; const float *col = g[h >> 30 & 1u]; float m[3] = { col[0] * (0.6f + 0.6f * u), col[1] * (0.6f + 0.6f * u), col[2] * (0.6f + 0.6f * u) };
                prop_quad(A, B, C, D, m, 0); prop_quad(B, A, D, C, m, 0); px = nx; py = ny; pz = nz;
            }
        }
    }
    int fx = (int)floorf(cam[0] / 96.0f), fz = (int)floorf(cam[2] / 96.0f);
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {      /* a school to every so much of the sea, each on a round of its own */
        unsigned h = (unsigned)(fx + i) * 83492791u ^ (unsigned)(fz + j) * 73856093u ^ g_bigo_city.seed * 31u; h ^= h >> 14; h *= 2246822519u; h ^= h >> 13; if (h % 4u == 0u) continue;
        float cx = ((float)(fx + i) + 0.5f) * 96.0f, cz = ((float)(fz + j) + 0.5f) * 96.0f, bed = bigo_city_ground_y(&g_bigo_city, cx, cz); if (bed > -9.0f) continue;
        float round = 14.0f + (float)((h >> 5) & 15u), way = h & 0x400u ? 1.0f : -1.0f, y0 = bed + (-3.0f - bed) * (0.3f + 0.5f * (float)((h >> 11) & 15u) / 15.0f); static const float C3[4][3] = { { 0.92f, 0.62f, 0.16f }, { 0.72f, 0.78f, 0.84f }, { 0.86f, 0.30f, 0.22f }, { 0.34f, 0.62f, 0.86f } }; const float *c = C3[(h >> 16) & 3u];
        for (int k = 0; k < 11; k++) {
            float lag = (float)k * 0.085f * (k & 1 ? 1.0f : 1.3f), a = way * (s * 3.4f / round - lag) + (float)(h & 255u), r = round + 2.2f * sinf((float)k * 2.3f), x = cx + cosf(a) * r, z = cz + sinf(a) * r, y = y0 + 1.5f * sinf((float)k * 1.7f) + 0.5f * sinf(s * 0.7f + (float)k), dx = -sinf(a) * way, dz = cosf(a) * way, z3 = 0.75f + 0.3f * (float)((h >> k) & 3u), wag = sinf(s * 9.0f + (float)k * 1.9f) * 0.35f;
            if (!prop_seen(x, y, z, 2.0f)) continue; float ex = -dz, ez = dx;
            float nose[3] = { x + dx * 1.1f * z3, y, z + dz * 1.1f * z3 }, top[3] = { x, y + 0.42f * z3, z }, bot[3] = { x, y - 0.36f * z3, z }, L_[3] = { x + ex * 0.2f * z3, y, z + ez * 0.2f * z3 }, R_[3] = { x - ex * 0.2f * z3, y, z - ez * 0.2f * z3 }, tail[3] = { x - dx * 0.9f * z3, y, z - dz * 0.9f * z3 }, f1[3] = { x - dx * 1.5f * z3 + ex * wag * z3, y + 0.42f * z3, z - dz * 1.5f * z3 + ez * wag * z3 }, f2[3] = { f1[0], y - 0.40f * z3, f1[2] };
            float hi_[3] = { c[0], c[1], c[2] }, lo_[3] = { c[0] * 0.62f + 0.12f, c[1] * 0.62f + 0.12f, c[2] * 0.62f + 0.12f };
            prop_tri(nose, top, L_, hi_, hi_, hi_); prop_tri(nose, R_, top, hi_, hi_, hi_); prop_tri(nose, L_, bot, lo_, lo_, lo_); prop_tri(nose, bot, R_, lo_, lo_, lo_); prop_tri(tail, L_, top, hi_, hi_, hi_); prop_tri(tail, top, R_, hi_, hi_, hi_); prop_tri(tail, bot, L_, lo_, lo_, lo_); prop_tri(tail, R_, bot, lo_, lo_, lo_);
            prop_tri(tail, f1, f2, hi_, lo_, lo_); prop_tri(tail, f2, f1, hi_, lo_, lo_);
        }
    }
}
#include "fleet_draw.h"
static BigoPier g_pier[9]; static int g_pier_n; static unsigned g_pier_key; static int g_pier_bz = 1 << 30;
static void city_water_things(const RetroLightingState *lighting, const float *cam) {
    if (!city_water_here() || g_city_look_ready != 1) return;
    CityLookLight L; L.l = lighting; city_look_light(&L); prop_begin(&L, cam); float night = city_night(&L);
    for (int k = 0; k < MAX_BUGGIES; k++) { const BuggyState *b = &local_state.buggies[k]; if (!b->active || b->boat != BIGO_BOAT_SKIFF || b->scene_id != phys_scene_id) continue; float d = hypotf(b->x - cam[0], b->z - cam[2]); if (d < 500.0f && prop_seen(b->x, b->y, b->z, 8.0f)) water_boat(b, d); }
    fleet_draw(cam, night);
    if (g_bigo_city.coast) {
        water_life(cam);
        if (g_pier_key != g_bigo_city.key || g_pier_bz != g_bigo_city.cbz) { g_pier_key = g_bigo_city.key; g_pier_bz = g_bigo_city.cbz; g_pier_n = 0; for (int bz = g_pier_bz - 4; bz <= g_pier_bz + 4; bz++) if (bigo_pier(&g_bigo_city, bz, &g_pier[g_pier_n])) g_pier_n++; }
        for (int bz = g_bigo_city.cbz - 2; bz <= g_bigo_city.cbz + 2; bz++) for (int k = 0; k < BIGO_ROCKS; k++) {
            float x, y, z, s; unsigned h; static const float STONE[2][3] = { { 0.40f, 0.39f, 0.37f }, { 0.33f, 0.34f, 0.35f } }; if (!bigo_shore_rock(&g_bigo_city, bz, k, &x, &y, &z, &s, &h) || !prop_seen(x, y, z, 6.0f)) continue;
            float d = hypotf(x - cam[0], z - cam[2]); if (d > 330.0f) continue; const float *c = STONE[h & 1u];
            prop_clump(x, y + s * 0.1f, z, s, h, d < 90.0f, 0, c); prop_clump(x + s * 0.9f, y - s * 0.1f, z + s * (h & 2u ? 0.7f : -0.7f), s * 0.62f, h ^ 0x55u, 0, 0, c);
        }
        for (int k = 0; k < g_pier_n; k++) {
            const BigoPier *p = &g_pier[k]; float d = hypotf(p->x1 - cam[0], p->z - cam[2]); if (p->light && d < 1500.0f) water_lighthouse(p, night);
            for (int e = 0; e < 2; e++) {      /* two buoys off the end of it */
                float x = p->x1 + 46.0f + 70.0f * (float)e, z = p->z + (e ? 40.0f : -46.0f), y = bigo_wave_y(0, x, z, g_bigo.sea.sec) - 0.4f, lean = bigo_wave_y(0, x + 3.0f, z, g_bigo.sea.sec) - bigo_wave_y(0, x - 3.0f, z, g_bigo.sea.sec); if (hypotf(x - cam[0], z - cam[2]) > 460.0f) continue;
                prop_post(x, y - 0.8f, y + 1.6f, z, 1.9f, 1.9f, 9, 0.80f, 0.24f, 0.13f); prop_post(x + lean * 0.4f, y + 1.6f, y + 4.8f, z, 1.5f, 0.35f, 9, 0.84f, 0.27f, 0.15f); prop_post(x + lean * 0.8f, y + 4.8f, y + 5.7f, z, 0.5f, 0.5f, 6, 0.90f, 0.88f, 0.70f);
            }
        }
    }
    prop_flush(1.5f);
}
/* the lighthouse's beam, by night, over everything */
static void city_water_beams(const RetroLightingState *lighting) {
    if (!city_water_here() || !g_bigo_city.coast || g_city_look_ready != 1) return;
    CityLookLight L; L.l = lighting; city_look_light(&L); float night = city_night(&L); if (night < 0.2f) return;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_FOG); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
    for (int k = 0; k < g_pier_n; k++) if (g_pier[k].light) {
        float x = g_pier[k].x1 - 9.0f, y = g_pier[k].y + 53.0f, z = g_pier[k].z, a = (float)fmod(g_bigo.sea.sec, 9.0) * 0.6981317f + (float)k;
        for (int e = 0; e < 2; e++) for (int f = 0; f < 2; f++) { float b = a + (float)e * 3.1415927f, c = cosf(b), s = sinf(b), w = 20.0f, F = 330.0f; glBegin(GL_TRIANGLES); glColor4f(1.0f, 0.92f, 0.66f, 0.20f * night); glVertex3f(x + c * 3.0f, y, z + s * 3.0f); glColor4f(1.0f, 0.92f, 0.66f, 0.0f); if (f) { glVertex3f(x + c * F, y - w * 0.5f, z + s * F); glVertex3f(x + c * F, y + w * 0.5f, z + s * F); } else { glVertex3f(x + c * F - s * w, y, z + s * F + c * w); glVertex3f(x + c * F + s * w, y, z + s * F - c * w); } glEnd(); }
    }
    glPopAttrib();
}
#endif
