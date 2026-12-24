/* city_props.h -- the city's trees, lamps, power poles and wires, hydrants and bins, and the haze its towers stand in.
 *
 * Founder 2026-12-24, with a painting of it: houses on a hill, wires down the street, leafy trees, towers in a warm haze.
 * Drawing only, like city_look.h. A tree is a box of the level (material "bark": bigo_city.c put its trunk there, it stops a bullet and
 * BIG RIG can break it) and everything above the trunk is drawn here. The rest is bigo_city_props(): it is not in the level at all.
 * Everything goes into two arrays a frame, faces and lines, and out in two calls, which is what gl4es likes. */
#ifndef CITY_PROPS_H
#define CITY_PROPS_H
#include "../../../packages/world/bigo_props.h"

int bigo_prop_wires(void); int bigo_haze_far(int); int bigo_night_pm(int); int bigo_haze_pm(int); int bigo_haze_warm_pm(int);

/* ---- faces and lines, gathered ------------------------------------------------------------------------------------------------ */
typedef struct { float x, y, z; unsigned char c[4]; } PropVert;
#define PROP_VERTS 90000
#define PROP_LINES 12000
static PropVert g_prop_v[PROP_VERTS], g_prop_l[PROP_LINES];
static int g_prop_n, g_prop_ln;
static const CityLookLight *g_prop_light;
static float g_prop_cam[3];

static unsigned char prop_u8(float v) { return (unsigned char)(v < 0 ? 0 : v > 1 ? 255 : v * 255.0f); }
/* the light on a face that looks (nx, ny, nz), from the five the walls use */
static void prop_shade(float nx, float ny, float nz, const float rgb[3], float out[3]) {
    const float (*l)[3] = g_prop_light->lit;
    float ax = nx * nx, ay = ny * ny, az = nz * nz, up = ny > 0 ? ay : 0, dn = ny > 0 ? 0 : ay;
    for (int i = 0; i < 3; i++) out[i] = rgb[i] * (up * l[0][i] + dn * l[0][i] * 0.45f + ax * l[nx > 0 ? 4 : 3][i] + az * l[nz > 0 ? 1 : 2][i]);
}
static void prop_tri(const float a[3], const float b[3], const float c[3], const float ca[3], const float cb[3], const float cc[3]) {
    if (g_prop_n + 3 > PROP_VERTS) return;
    const float *p[3] = { a, b, c }, *k[3] = { ca, cb, cc };
    for (int i = 0; i < 3; i++) {
        PropVert *v = &g_prop_v[g_prop_n++];
        v->x = p[i][0]; v->y = p[i][1]; v->z = p[i][2]; v->c[0] = prop_u8(k[i][0]); v->c[1] = prop_u8(k[i][1]); v->c[2] = prop_u8(k[i][2]); v->c[3] = 255;
    }
}
static void prop_quad(const float a[3], const float b[3], const float c[3], const float d[3], const float rgb[3], int lit) {
    float u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, v[3] = { d[0] - a[0], d[1] - a[1], d[2] - a[2] }, k[3];
    float n[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] }, l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l < 1e-9f) return;
    if (lit) prop_shade(n[0] / l, n[1] / l, n[2] / l, rgb, k); else memcpy(k, rgb, sizeof k);
    prop_tri(a, b, c, k, k, k); prop_tri(a, c, d, k, k, k);
}
static void prop_line(float ax, float ay, float az, float bx, float by, float bz, const float rgb[3]) {
    if (g_prop_ln + 2 > PROP_LINES) return;
    PropVert *v = &g_prop_l[g_prop_ln]; g_prop_ln += 2;
    v[0].x = ax; v[0].y = ay; v[0].z = az; v[1].x = bx; v[1].y = by; v[1].z = bz;
    for (int i = 0; i < 2; i++) { v[i].c[0] = prop_u8(rgb[0]); v[i].c[1] = prop_u8(rgb[1]); v[i].c[2] = prop_u8(rgb[2]); v[i].c[3] = 255; }
}
/* a box turned about y: its middle, its size, (s, c) of the turn (0 = +z ahead) */
static void prop_box(float cx, float cy, float cz, float w, float h, float d, float s, float c, float r, float g, float b, int lit) {
    const float rgb[3] = { r, g, b }; float p[8][3];
    for (int i = 0; i < 8; i++) {
        float x = i & 1 ? w * 0.5f : -w * 0.5f, y = i & 2 ? h * 0.5f : -h * 0.5f, z = i & 4 ? d * 0.5f : -d * 0.5f;
        p[i][0] = cx + x * c + z * s; p[i][1] = cy + y; p[i][2] = cz - x * s + z * c;
    }
    prop_quad(p[4], p[5], p[7], p[6], rgb, lit); prop_quad(p[1], p[0], p[2], p[3], rgb, lit);
    prop_quad(p[0], p[4], p[6], p[2], rgb, lit); prop_quad(p[5], p[1], p[3], p[7], rgb, lit);
    prop_quad(p[6], p[7], p[3], p[2], rgb, lit); if (g_prop_cam[1] < cy) prop_quad(p[0], p[1], p[5], p[4], rgb, lit);
}
/* a post: n sides, r0 at its foot, r1 at its top */
static void prop_post(float x, float y0, float y1, float z, float r0, float r1, int n, float r, float g, float b) {
    const float rgb[3] = { r, g, b };
    for (int i = 0; i < n; i++) {
        float a = (float)i * 6.2831853f / (float)n, e = (float)(i + 1) * 6.2831853f / (float)n, ca = cosf(a), sa = sinf(a), cb = cosf(e), sb = sinf(e);
        float p[4][3] = { { x + cb * r0, y0, z + sb * r0 }, { x + ca * r0, y0, z + sa * r0 }, { x + ca * r1, y1, z + sa * r1 }, { x + cb * r1, y1, z + sb * r1 } };
        prop_quad(p[0], p[1], p[2], p[3], rgb, 1);
    }
}

/* ---- leaves ---------------------------------------------------------------------------------------------------------------------- */
static struct { float v[42][3]; unsigned char f[80][3], f0[20][3]; int ready; } g_ball;   /* a ball of 80 faces, and of 20 */
static void city_ball_init(void) {
    static const float t = 1.6180340f;
    static const float v0[12][3] = { { -1, 1.6180340f, 0 }, { 1, 1.6180340f, 0 }, { -1, -1.6180340f, 0 }, { 1, -1.6180340f, 0 }, { 0, -1, 1.6180340f }, { 0, 1, 1.6180340f }, { 0, -1, -1.6180340f }, { 0, 1, -1.6180340f }, { 1.6180340f, 0, -1 }, { 1.6180340f, 0, 1 }, { -1.6180340f, 0, -1 }, { -1.6180340f, 0, 1 } };
    static const unsigned char f0[20][3] = { { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 }, { 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 }, { 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 }, { 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 } };
    short mid[12][12]; int n = 12, m = 0;
    if (g_ball.ready) return;
    float l = sqrtf(1.0f + t * t);
    for (int i = 0; i < 12; i++) for (int k = 0; k < 3; k++) g_ball.v[i][k] = v0[i][k] / l;
    memcpy(g_ball.f0, f0, sizeof f0); memset(mid, -1, sizeof mid);
    for (int i = 0; i < 20; i++) {
        int e[3];
        for (int k = 0; k < 3; k++) {
            int a = f0[i][k], b = f0[i][(k + 1) % 3];
            if (mid[a][b] < 0) {
                float q[3], ll = 0;
                for (int j = 0; j < 3; j++) { q[j] = g_ball.v[a][j] + g_ball.v[b][j]; ll += q[j] * q[j]; }
                for (int j = 0; j < 3; j++) g_ball.v[n][j] = q[j] / sqrtf(ll);
                mid[a][b] = mid[b][a] = (short)n++;
            }
            e[k] = mid[a][b];
        }
        const unsigned char q[4][3] = { { f0[i][0], (unsigned char)e[0], (unsigned char)e[2] }, { f0[i][1], (unsigned char)e[1], (unsigned char)e[0] }, { f0[i][2], (unsigned char)e[2], (unsigned char)e[1] }, { (unsigned char)e[0], (unsigned char)e[1], (unsigned char)e[2] } };
        memcpy(g_ball.f[m], q, sizeof q); m += 4;
    }
    g_ball.ready = 1;
}
static float prop_deal(unsigned h, int k) { h ^= (unsigned)(k + 1) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (float)(h & 0xFFFFu) / 65535.0f; }
/* a clump: lumpy, bright where the sun is and dark underneath, each facet its own shade. hull > 0: its outline, that much fatter */
static void prop_clump(float x, float y, float z, float r, unsigned h, int fine, float hull, const float green[3]) {
    float p[42][3]; int nv = fine ? 42 : 12, nf = fine ? 80 : 20;
    for (int i = 0; i < nv; i++) {
        const float *v = g_ball.v[i]; float k = r * (0.86f + 0.28f * prop_deal(h, i)) + hull;
        p[i][0] = x + v[0] * k; p[i][1] = y + v[1] * k * 0.86f; p[i][2] = z + v[2] * k;
    }
    for (int i = 0; i < nf; i++) {
        const unsigned char *f = fine ? g_ball.f[i] : g_ball.f0[i];
        const float *a = p[f[0]], *b = p[f[1]], *c = p[f[2]];
        float mx = (a[0] + b[0] + c[0]) / 3 - x, my = (a[1] + b[1] + c[1]) / 3 - y, mz = (a[2] + b[2] + c[2]) / 3 - z, l = sqrtf(mx * mx + my * my + mz * mz);
        float see = mx * (g_prop_cam[0] - x - mx) + my * (g_prop_cam[1] - y - my) + mz * (g_prop_cam[2] - z - mz);
        if (hull > 0.0f) { static const float ink[3] = { 0.05f, 0.09f, 0.04f }; if (see < 0) prop_tri(a, c, b, ink, ink, ink); continue; }
        if (see < 0) continue;
        float k[3], tone = 0.66f + 0.34f * my / l + 0.26f * (prop_deal(h, 100 + i) - 0.5f), rgb[3] = { green[0] * tone * (0.92f + 0.12f * my / l), green[1] * tone, green[2] * tone };
        prop_shade(mx / l * 0.6f, 0.8f, mz / l * 0.6f, rgb, k);
        prop_tri(a, b, c, k, k, k);
    }
}
static void city_tree(const Box *b, float dist) {
    unsigned h = (unsigned)(int)floorf(b->x * 4.0f) * 73856093u ^ (unsigned)(int)floorf(b->z * 4.0f) * 19349663u;
    float foot = b->y - b->h * 0.5f, top = b->y + b->h * 0.5f, R = 5.2f + 2.6f * prop_deal(h, 60), y = top + R * 0.42f;
    static const float greens[4][3] = { { 0.62f, 0.80f, 0.26f }, { 0.52f, 0.74f, 0.28f }, { 0.74f, 0.82f, 0.28f }, { 0.46f, 0.70f, 0.32f } };
    const float *g = greens[(int)(prop_deal(h, 61) * 3.99f)];
    int near_ = dist < 150.0f, mid = dist < 420.0f;
    prop_post(b->x, foot, top + R * 0.3f, b->z, b->w * 0.62f, b->w * 0.34f, near_ ? 6 : 4, 0.40f, 0.29f, 0.19f);
    int n = near_ ? 4 : mid ? 3 : 1;
    for (int pass = near_ ? 0 : 1; pass < 2; pass++) for (int i = 0; i < n; i++) {
        float a = 6.2832f * (prop_deal(h, 62) + (float)i / 3.0f), o = i ? R * 0.62f : 0, r = i ? R * (0.62f + 0.16f * prop_deal(h, 70 + i)) : R * (n == 1 ? 1.15f : 0.92f);
        prop_clump(b->x + cosf(a) * o, y + (i ? R * (0.10f - 0.42f * prop_deal(h, 74 + i)) : R * 0.34f), b->z + sinf(a) * o, r, h + (unsigned)i * 977u, near_ && dist < 90.0f, pass ? 0.0f : 0.10f + dist * 0.0016f, g);
    }
}

/* ---- the rest ------------------------------------------------------------------------------------------------------------------------ */
#define POLE_TALL 27.0f
static void city_pole(const BigoProp *p, float dist, float night) {
    float s = sinf(p->yaw * 0.0174533f), c = cosf(p->yaw * 0.0174533f), lean = 0.25f * (prop_deal(p->h, 1) - 0.5f);
    const float wood[3] = { 0.36f, 0.26f, 0.18f }, wire[3] = { 0.05f, 0.05f, 0.06f };
    prop_post(p->x, p->y, p->y + POLE_TALL, p->z, 0.55f, 0.36f, dist < 160.0f ? 6 : 4, wood[0], wood[1], wood[2]);
    prop_box(p->x, p->y + POLE_TALL - 2.0f, p->z, 9.4f, 0.55f, 0.55f, s, c, wood[0] * 0.92f, wood[1] * 0.92f, wood[2] * 0.92f, 1);
    if (dist < 170.0f) {
        for (int i = -1; i <= 1; i++) prop_box(p->x + c * 4.0f * (float)i, p->y + POLE_TALL - 1.3f, p->z - s * 4.0f * (float)i, 0.30f, 0.8f, 0.30f, s, c, 0.50f, 0.62f, 0.58f, 1);
        if (p->h & 1u) prop_post(p->x + c * 1.4f, p->y + POLE_TALL - 8.4f, p->y + POLE_TALL - 4.8f, p->z - s * 1.4f, 0.95f, 0.95f, 6, 0.46f, 0.49f, 0.52f);   /* a transformer */
    }
    if (p->lamp) {
        float k = (float)p->lamp, hx = p->x + c * 6.6f * k, hz = p->z - s * 6.6f * k, y = p->y + POLE_TALL - 6.4f;
        prop_box((p->x + hx) * 0.5f, y, (p->z + hz) * 0.5f, 6.6f, 0.28f, 0.28f, s, c, 0.42f, 0.43f, 0.45f, 1);
        prop_box(hx, y - 0.1f, hz, 2.2f, 0.45f, 0.9f, s, c, 0.55f, 0.56f, 0.56f, 1);
        prop_box(hx, y - 0.4f, hz, 1.6f, 0.2f, 0.7f, s, c, 0.70f + 0.30f * night, 0.66f + 0.18f * night, 0.55f, night < 0.3f);
    }
    if (!p->wired || dist > 420.0f) return;
    int wires = bigo_prop_wires(), seg = dist < 200.0f ? 7 : 3;
    for (int w = 0; w < wires; w++) {
        float o = wires > 1 ? -4.0f + 8.0f * (float)w / (float)(wires - 1) : 0, ax = p->x + c * o, az = p->z - s * o, bx = p->nx + c * o, bz = p->nz - s * o;
        float ay = p->y + POLE_TALL - 0.9f, by = p->ny + POLE_TALL - 0.9f, sag = 2.6f + 1.2f * prop_deal(p->h, 5 + w) + lean, lx = ax, ly = ay, lz = az;
        for (int i = 1; i <= seg; i++) {
            float u = (float)i / (float)seg, x = ax + (bx - ax) * u, z = az + (bz - az) * u, y = ay + (by - ay) * u - sag * 4.0f * u * (1.0f - u);
            prop_line(lx, ly, lz, x, y, z, wire); lx = x; ly = y; lz = z;
        }
    }
}
static void city_lamp(const BigoProp *p, float dist, float night) {
    float s = sinf(p->yaw * 0.0174533f), c = cosf(p->yaw * 0.0174533f), top = p->y + 20.0f, hx = p->x + s * 5.4f, hz = p->z + c * 5.4f;
    prop_post(p->x, p->y, top, p->z, 0.42f, 0.24f, dist < 140.0f ? 6 : 4, 0.30f, 0.32f, 0.34f);
    if (dist < 140.0f) prop_post(p->x, p->y, p->y + 1.6f, p->z, 0.75f, 0.60f, 6, 0.26f, 0.28f, 0.30f);
    prop_box(p->x + s * 2.6f, top - 0.1f, p->z + c * 2.6f, 0.28f, 0.28f, 5.6f, s, c, 0.30f, 0.32f, 0.34f, 1);
    prop_box(hx, top - 0.1f, hz, 1.0f, 0.5f, 2.6f, s, c, 0.44f, 0.46f, 0.48f, 1);
    prop_box(hx, top - 0.45f, hz, 0.8f, 0.2f, 1.9f, s, c, 0.72f + 0.28f * night, 0.68f + 0.16f * night, 0.56f, night < 0.3f);
}
static void city_hydrant(const BigoProp *p) {
    float s = sinf(p->yaw * 0.0174533f), c = cosf(p->yaw * 0.0174533f);
    prop_post(p->x, p->y, p->y + 0.35f, p->z, 0.75f, 0.75f, 8, 0.60f, 0.14f, 0.10f); prop_post(p->x, p->y + 0.35f, p->y + 2.0f, p->z, 0.48f, 0.46f, 8, 0.80f, 0.20f, 0.13f);
    prop_post(p->x, p->y + 2.0f, p->y + 2.6f, p->z, 0.60f, 0.16f, 8, 0.86f, 0.24f, 0.15f); prop_box(p->x, p->y + 1.5f, p->z, 1.7f, 0.5f, 0.5f, s, c, 0.84f, 0.82f, 0.76f, 1);
}
static void city_bin(const BigoProp *p) {
    prop_post(p->x, p->y, p->y + 3.0f, p->z, 0.85f, 1.00f, 8, 0.20f, 0.24f, 0.22f); prop_post(p->x, p->y + 3.0f, p->y + 3.4f, p->z, 1.12f, 1.12f, 8, 0.14f, 0.17f, 0.16f);
    const float dark[3] = { 0.04f, 0.04f, 0.04f }, a[3] = { p->x - 0.8f, p->y + 3.42f, p->z + 0.8f }, b[3] = { p->x + 0.8f, p->y + 3.42f, p->z + 0.8f }, e[3] = { p->x + 0.8f, p->y + 3.42f, p->z - 0.8f }, d[3] = { p->x - 0.8f, p->y + 3.42f, p->z - 0.8f };
    prop_quad(a, b, e, d, dark, 0);
}

/* 1 when it is dark enough for the lamps */
static float city_night(const CityLookLight *L) { (void)L; float k = (g_sky_weather.night - 0.12f) / 0.30f; return k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k; }

static void prop_begin(const CityLookLight *L, const float *cam) { g_prop_light = L; memcpy(g_prop_cam, cam, sizeof g_prop_cam); g_prop_n = g_prop_ln = 0; }
static void prop_flush(float line) {
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_LINE_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    if (g_prop_n) { glVertexPointer(3, GL_FLOAT, sizeof(PropVert), &g_prop_v[0].x); glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(PropVert), g_prop_v[0].c); glDrawArrays(GL_TRIANGLES, 0, g_prop_n); }
    if (g_prop_ln) { glLineWidth(line); glVertexPointer(3, GL_FLOAT, sizeof(PropVert), &g_prop_l[0].x); glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(PropVert), g_prop_l[0].c); glDrawArrays(GL_LINES, 0, g_prop_ln); }
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    glPopAttrib();
    g_prop_n = g_prop_ln = 0;
}

static void city_props_draw(const RetroLightingState *lighting, const float *cam) {
    static BigoProp props[49][BIGO_PROPS_MAX]; static short count[49]; static unsigned seed; static int cx = 1 << 30, cz;
    if (!g_bigo_active || g_city_look_ready != 1 || phys_scene_id != SCENE_CUSTOM_LEVEL || !g_bigo_city.built) return;
    city_ball_init();
    if (seed != g_bigo_city.seed || cx != g_bigo_city.cbx || cz != g_bigo_city.cbz) {
        seed = g_bigo_city.seed; cx = g_bigo_city.cbx; cz = g_bigo_city.cbz;
        for (int i = 0; i < 49; i++) count[i] = (short)bigo_city_props(&g_bigo_city, cx - 3 + i % 7, cz - 3 + i / 7, props[i], BIGO_PROPS_MAX);
    }
    CityLookLight L; L.l = lighting; city_look_light(&L);
    prop_begin(&L, cam);
    float night = city_night(&L);
    for (int i = 1; i < map_count && i <= g_custom_level_authored; i++) {
        if (g_custom_level_hidden[i] || !city_look_is_bark(i)) continue;
        const Box *b = &map_geo[i]; float dx = b->x - cam[0], dz = b->z - cam[2];
        city_tree(b, sqrtf(dx * dx + dz * dz));
    }
    for (int i = 0; i < 49; i++) for (int k = 0; k < count[i]; k++) {
        const BigoProp *p = &props[i][k];
        float dx = p->x - cam[0], dz = p->z - cam[2], d = sqrtf(dx * dx + dz * dz);
        if (p->kind == BIGO_PROP_POLE) { if (d < 620.0f) city_pole(p, d, night); }
        else if (p->kind == BIGO_PROP_LAMP) { if (d < 480.0f) city_lamp(p, d, night); }
        else if (d < 150.0f) { if (p->kind == BIGO_PROP_HYDRANT) city_hydrant(p); else city_bin(p); }
    }
    prop_flush(1.5f);
}

/* ---- the air ---------------------------------------------------------------------------------------------------------------------------- */
/* after sky_weather_fog_on: the city's haze over the weather's own, and the same colour low in the sky behind everything */
static void city_haze(const SkyWeather *sky, const float *cam) {
    float light = 1.0f - sky->night, pm[3]; int l = (int)((light < 0 ? 0 : light > 1 ? 1 : light) * 1000.0f);
    if (!g_bigo_active || phys_scene_id != SCENE_CUSTOM_LEVEL) return;
    float far_ = (float)bigo_haze_far(l), density = 1.98f / (far_ > 100.0f ? far_ : 100.0f), warm = (float)bigo_haze_warm_pm(l) * 0.001f * (1.0f - 0.8f * sky->cover * sky->cover);
    if (density < sky->fog_world_density) density = sky->fog_world_density;
    for (int i = 0; i < 3; i++) pm[i] = sky->fog[i] + ((float)bigo_haze_pm(i) * 0.001f - sky->fog[i]) * warm;
    const float c[4] = { pm[0], pm[1], pm[2], 1.0f };
    glFogfv(GL_FOG_COLOR, c); glFogf(GL_FOG_DENSITY, density);
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_FOG); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glShadeModel(GL_SMOOTH);
    static const float at[5] = { -0.35f, 0.05f, 0.18f, 0.38f, 0.75f }, a[5] = { 0.96f, 0.92f, 0.70f, 0.34f, 0.0f };   /* how high in the sky, how thick */
    for (int k = 0; k < 4; k++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= 32; i++) {
            float u = (float)i * 6.2831853f / 32.0f, x = cam[0] + cosf(u) * 1000.0f, z = cam[2] + sinf(u) * 1000.0f;
            glColor4f(pm[0], pm[1], pm[2], a[k]); glVertex3f(x, cam[1] + at[k] * 1000.0f, z);
            glColor4f(pm[0], pm[1], pm[2], a[k + 1]); glVertex3f(x, cam[1] + at[k + 1] * 1000.0f, z);
        }
        glEnd();
    }
    glPopAttrib();
}
#endif
