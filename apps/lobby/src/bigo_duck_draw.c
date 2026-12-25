/* bigo_duck_draw.c -- see bigo_duck_draw.h. */
#include "bigo_duck_draw.h"
#include "bigo_client.h"
#include "hero_client.h"
#include "ink_guns.h"
#include "../../../packages/common/protocol.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

int duck_quack_m(void); int duck_size_pct(void); int duck_yank_m(void); int duck_yank_wide_dm(void); int duck_yank_wind_ms(void); int duck_yank_lock_pct(void);
int duck_smoke_ms(void); int duck_smoke_cloud_ms(void); int duck_egg_crack_ms(void); int duck_egg_tread_dm(void); int duck_bow_ms(void); int whelp_breath_wind_ms(void); int duck_fear_bend(int, int);

#define RAD 0.0174533f
#define PI2 6.2831853f
static float clamp1(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float ease(float u) { u = clamp1(u); return u * u * (3.0f - 2.0f * u); }
static float noise(int k) { unsigned v = (unsigned)k * 2654435761u; v ^= v >> 15; v *= 0x85ebca6bu; v ^= v >> 13; return (float)(v & 0xffffu) / 65535.0f; }
void bigo_blade_rgb(int b, float *r, float *g, float *bl) {
    static const float C[BIGO_BLADES][3] = { { 0.25f, 0.95f, 1.0f }, { 1.0f, 0.86f, 0.42f }, { 1.0f, 0.10f, 0.16f }, { 0.66f, 0.78f, 1.0f } };
    const float *c = C[b > 0 && b < BIGO_BLADES ? b : 0];
    *r = c[0]; *g = c[1]; *bl = c[2];
}

/* ---- shapes: the heroes' own (hero_bodies.h), with a small stack of our own so the light falls right ----------------------------- */
static struct { float m[10][12]; int d; float light, grow; const float *flat; } K;     /* rows: x', y', z' of (x y z 1) */
static void top(const float a[12]) { memcpy(K.m[K.d], a, sizeof K.m[0]); }
static void mul(const float b[12]) {
    float o[12]; const float *a = K.m[K.d];
    for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) o[r * 4 + c] = a[r * 4] * b[c] + a[r * 4 + 1] * b[4 + c] + a[r * 4 + 2] * b[8 + c] + (c == 3 ? a[r * 4 + 3] : 0);
    top(o);
}
static void push(void) { if (K.d < 9) { memcpy(K.m[K.d + 1], K.m[K.d], sizeof K.m[0]); K.d++; } }
static void pop(void) { if (K.d) K.d--; }
static void at(float x, float y, float z) { const float b[12] = { 1, 0, 0, x, 0, 1, 0, y, 0, 0, 1, z }; mul(b); }
static void rx(float a) { float s = sinf(a * RAD), c = cosf(a * RAD); const float b[12] = { 1, 0, 0, 0, 0, c, -s, 0, 0, s, c, 0 }; mul(b); }
static void ry(float a) { float s = sinf(a * RAD), c = cosf(a * RAD); const float b[12] = { c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0 }; mul(b); }
static void rz(float a) { float s = sinf(a * RAD), c = cosf(a * RAD); const float b[12] = { c, -s, 0, 0, s, c, 0, 0, 0, 0, 1, 0 }; mul(b); }
static void begin_at(float x, float y, float z, float yaw, float scale, float light) {
    const float b[12] = { scale, 0, 0, x, 0, scale, 0, y, 0, 0, scale, z };
    K.d = 0; K.light = light; K.grow = 0; K.flat = NULL; top(b); ry(yaw);
}
static float shade(float nx, float ny, float nz) { float k = nx * -0.38f + ny * 0.74f + nz * 0.55f; return (0.74f + (k > 0 ? 0.34f : 0.26f) * k) * K.light; }
static void corner(const float p[3]) { const float *m = K.m[K.d]; glVertex3f(m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3], m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7], m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11]); }
static void face_colour(const float n[3], const float rgb[3], int glow) {
    if (K.flat) { glColor3fv(K.flat); return; }
    if (glow) { glColor3fv(rgb); return; }
    const float *m = K.m[K.d]; float w[3], l = 0;
    for (int r = 0; r < 3; r++) { w[r] = m[r * 4] * n[0] + m[r * 4 + 1] * n[1] + m[r * 4 + 2] * n[2]; l += w[r] * w[r]; }
    l = l > 1e-9f ? 1.0f / sqrtf(l) : 0;
    float k = shade(w[0] * l, w[1] * l, w[2] * l);
    glColor3f(rgb[0] * k, rgb[1] * k, rgb[2] * k);
}
static int g_open;      /* a whole dragon is one glBegin: a tablet minds the number of them more than their size */
static void tris(void) { if (!g_open) glBegin(GL_TRIANGLES); }
static void done(void) { if (!g_open) glEnd(); }
static void part(int shape, float x, float y, float z, float w, float h, float d, const float rgb[3], int glow) {
    const float *v; int n = hero_body_shape(shape, &v);
    float g = K.grow; float s[3] = { w + (w < 0 ? -g : g), h + (h < 0 ? -g : g), d + (d < 0 ? -g : g) };
    tris();
    for (int i = 0; i < n; i++, v += 6) {
        if (i % 3 == 0) { const float nn[3] = { v[3] / s[0], v[4] / s[1], v[5] / s[2] }; face_colour(nn, rgb, glow); }
        const float p[3] = { x + v[0] * s[0], y + v[1] * s[1], z + v[2] * s[2] };
        corner(p);
    }
    done();
}
static void tri(const float a[3], const float b[3], const float c[3], const float rgb[3]) {   /* seen from both sides */
    float u[3], v[3], n[3];
    for (int i = 0; i < 3; i++) { u[i] = b[i] - a[i]; v[i] = c[i] - a[i]; }
    n[0] = u[1] * v[2] - u[2] * v[1]; n[1] = u[2] * v[0] - u[0] * v[2]; n[2] = u[0] * v[1] - u[1] * v[0];
    if (n[1] < 0) for (int i = 0; i < 3; i++) n[i] = -n[i];
    tris(); face_colour(n, rgb, 0); corner(a); corner(b); corner(c); done();
}
static void solid_state(void) {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDepthMask(GL_TRUE);
}

/* ---- an egg: 3.4 tall, in scales ------------------------------------------------------------------------------------------------------ */
#define EGG_V 7
#define EGG_U 11
static void egg_shell(float grow, const float base[3], const float mark[3], const float *flat, int seed) {
    float ring[EGG_V + 1][2];
    for (int v = 0; v <= EGG_V; v++) {
        float a = 3.14159f * (float)v / EGG_V, y = (1.0f - cosf(a)) * 0.5f;
        ring[v][0] = sinf(a) * (1.40f - 0.42f * y) + (v && v < EGG_V ? grow : 0); ring[v][1] = 3.4f * y + (v == 0 ? -grow : v == EGG_V ? grow : 0);
    }
    glBegin(GL_TRIANGLES);
    for (int v = 0; v < EGG_V; v++) for (int u = 0; u < EGG_U; u++) {
        float a0 = PI2 * ((float)u + (v & 1 ? 0.5f : 0)) / EGG_U, a1 = PI2 * ((float)u + 1 + (v & 1 ? 0.5f : 0)) / EGG_U;
        float p[4][3] = { { sinf(a0) * ring[v][0], ring[v][1], cosf(a0) * ring[v][0] }, { sinf(a1) * ring[v][0], ring[v][1], cosf(a1) * ring[v][0] },
                          { sinf(a1) * ring[v + 1][0], ring[v + 1][1], cosf(a1) * ring[v + 1][0] }, { sinf(a0) * ring[v + 1][0], ring[v + 1][1], cosf(a0) * ring[v + 1][0] } };
        if (flat) glColor3fv(flat);
        else {   /* each scale its own shade; one in five is the other colour */
            const float *c = noise(seed * 97 + v * 31 + u) < 0.22f ? mark : base;
            float am = (a0 + a1) * 0.5f, tilt = (ring[v][0] - ring[v + 1][0]) / (ring[v + 1][1] - ring[v][1] + 0.01f), l = 1.0f / sqrtf(1 + tilt * tilt);
            float k = shade(sinf(am) * l, tilt * l, cosf(am) * l) * (0.84f + 0.30f * noise(seed * 13 + v * 7 + u * 3));
            glColor3f(c[0] * k, c[1] * k, c[2] * k);
        }
        corner(p[0]); corner(p[1]); corner(p[2]); corner(p[0]); corner(p[2]); corner(p[3]);
    }
    glEnd();
}
static const float EGG_C[4][2][3] = { { { 0.16f, 0.42f, 0.40f }, { 0.95f, 0.72f, 0.25f } }, { { 0.42f, 0.16f, 0.24f }, { 0.96f, 0.58f, 0.26f } },
                                      { { 0.24f, 0.22f, 0.46f }, { 0.55f, 0.88f, 0.95f } }, { { 0.20f, 0.36f, 0.18f }, { 0.90f, 0.88f, 0.45f } } };
static void draw_egg(const BigoEgg *e, int k, unsigned now_ms, int risk) {
    float x, y, z, tilt = 0, u = 0, spin = noise(k * 5) * 360.0f;
    bigo_duck_egg_at(e, now_ms, &x, &y, &z);
    if (e->state == BIGO_EGG_CRACKS) { u = 1.0f - (float)(int)(e->end_ms - now_ms) / (float)duck_egg_crack_ms(); tilt = sinf((float)now_ms * 0.07f) * (6.0f + 16.0f * u); }
    else if (e->state == BIGO_EGG_SITS) { float q = (float)((now_ms + (unsigned)k * 731u) % 5200u); if (q < 260.0f) tilt = sinf(q * 0.06f) * 5.0f; }     /* now and then, something turns over in there */
    else { tilt = 14.0f; spin += (float)now_ms * 0.18f; }
    static const float COAL[2][3] = { { 0.075f, 0.07f, 0.095f }, { 0.30f, 0.26f, 0.42f } }, bone[3] = { 0.80f, 0.76f, 0.66f };      /* a black one, and the line round it */
    const float pen[3] = { 0.05f, 0.04f, 0.06f }, hot[3] = { 1.0f, 0.55f, 0.15f }, sky[3] = { 0.62f, 0.94f, 1.0f }, warn[3] = { 1.0f, 0.20f, 0.12f };
    solid_state();
    begin_at(x, y + 0.02f, z, spin, 1.0f, 1.0f); rz(tilt);
    glDepthMask(GL_FALSE); egg_shell(0.15f, NULL, NULL, e->state == BIGO_EGG_CRACKS ? hot : e->state == BIGO_EGG_FLIES ? sky : risk ? warn : e->black ? bone : pen, 0); glDepthMask(GL_TRUE);
    egg_shell(0.0f, e->black ? COAL[0] : EGG_C[k & 3][0], e->black ? COAL[1] : EGG_C[k & 3][1], NULL, k);
    if (e->state == BIGO_EGG_CRACKS) {                                    /* light through the cracks */
        glLineWidth(2.5f + 2.0f * u); glColor3f(1.0f, 0.85f - 0.2f * u, 0.35f);
        for (int c = 0; c < 5; c++) {
            float a = PI2 * (float)c / 5.0f + 0.4f;
            glBegin(GL_LINE_STRIP);
            for (int s = 0; s <= 4 && (float)s <= 1.0f + 4.0f * u; s++) { float q = 2.6f - 0.42f * (float)s, w = 1.32f - fabsf(q - 1.35f) * 0.38f, b = a + (s & 1 ? 0.18f : -0.12f); const float p[3] = { sinf(b) * w, q, cosf(b) * w }; corner(p); }
            glEnd();
        }
    }
    glPopAttrib();
}

/* ---- a baby dragon: about five tall, all head and belly ------------------------------------------------------------------------------------- */
static const float HIDE_C[4][3][3] = { { { 0.20f, 0.62f, 0.52f }, { 0.94f, 0.84f, 0.55f }, { 0.95f, 0.60f, 0.22f } }, { { 0.78f, 0.24f, 0.24f }, { 0.96f, 0.80f, 0.55f }, { 0.36f, 0.12f, 0.20f } },
                                       { { 0.40f, 0.38f, 0.80f }, { 0.86f, 0.90f, 0.98f }, { 0.45f, 0.88f, 0.96f } }, { { 0.45f, 0.62f, 0.22f }, { 0.95f, 0.92f, 0.60f }, { 0.75f, 0.35f, 0.20f } } };
static void whelp_shape(int id, float pace, float throat, int dead, unsigned now_ms) {
    const float *hide = HIDE_C[id & 3][0], *belly = HIDE_C[id & 3][1], *wing = HIDE_C[id & 3][2];
    const float horn[3] = { 0.93f, 0.90f, 0.80f }, eye[3] = { 0.06f, 0.05f, 0.08f }, spark[3] = { 1, 1, 1 }, fire[3] = { 1.0f, 0.62f, 0.18f };
    float t = (float)now_ms * 0.001f + (float)id * 1.7f, step = sinf(t * 17.0f), hop = dead ? 0 : fabsf(step) * 0.22f * pace, flap = dead ? 74.0f : -8.0f + 34.0f * sinf(t * (7.0f + 9.0f * pace)), back = -20.0f * throat;
    if (dead) { at(0, 0.9f, 0); rz(86.0f); at(0, -1.7f, 0); }
    at(0, hop, 0);
    for (int i = 0; i < 2; i++) {                                            /* feet */
        float s = i ? -1.0f : 1.0f;
        push(); at(s * 0.62f, 0.75f, 0.05f); rx(dead ? 20.0f : s * step * 32.0f * pace);
        part(HB_TAPER, 0, -0.10f, 0, 0.62f, 0.95f, 0.72f, hide, 0); part(HB_BOX, 0, -0.62f, 0.22f, 0.66f, 0.26f, 0.95f, hide, 0);
        pop();
    }
    push(); at(0, 1.75f, 0); rx(8.0f + back * 0.4f + 10.0f * pace);
    part(HB_BALL, 0, 0, 0, 1.95f, 2.15f, 1.95f, hide, 0); part(HB_BALL, 0, -0.10f, 0.34f, 1.45f, 1.75f, 1.55f, belly, 0);
    for (int i = 0; i < 3; i++) part(HB_SPIKE, 0, 0.95f - 0.62f * (float)i, -0.72f - 0.22f * (float)(i == 1), 0.24f, 0.62f, 0.42f, wing, 0);   /* down his back */
    push(); at(0, -0.55f, -0.85f); ry(16.0f * sinf(t * 4.0f)); rx(-62.0f);                   /* the tail */
    part(HB_TAPER, 0, 0.62f, 0, 0.86f, 1.35f, 0.80f, hide, 0); at(0, 1.2f, 0); rx(22.0f); ry(14.0f * sinf(t * 4.0f - 0.8f)); part(HB_TAPER, 0, 0.55f, 0, 0.48f, 1.25f, 0.46f, hide, 0); at(0, 1.15f, 0); part(HB_SPIKE, 0, 0.35f, 0, 0.72f, 0.8f, 0.2f, wing, 0);
    pop();
    for (int i = 0; i < 2; i++) {                                            /* wings, too small to do him any good */
        float s = i ? -1.0f : 1.0f;
        push(); at(s * 0.72f, 0.62f, -0.40f); rz(s * flap); ry(s * 24.0f);
        const float r0[3] = { 0, 0, 0.1f }, r1[3] = { s * 1.35f, 0.72f, -0.05f }, r2[3] = { s * 2.35f, 0.10f, -0.55f }, r3[3] = { s * 1.45f, -0.42f, -0.62f }, r4[3] = { s * 0.45f, -0.72f, -0.35f };
        tri(r0, r1, r2, wing); tri(r0, r2, r3, wing); tri(r0, r3, r4, wing);
        push(); rz(s * -62.0f); part(HB_TAPER, 0, 0.72f, 0.02f, 0.17f, 1.5f, 0.17f, hide, 0); pop();
        pop();
        push(); at(s * 0.86f, 0.10f, 0.55f); rx(-58.0f + 12.0f * step * pace); part(HB_TAPER, 0, -0.32f, 0, 0.24f, -0.75f, 0.26f, hide, 0); pop();   /* and arms the same */
    }
    push(); at(0, 0.95f, 0.18f); rx(-6.0f + back); part(HB_TAPER, 0, 0.35f, 0, 0.92f, 0.95f, 0.88f, hide, 0);
    at(0, 1.05f, 0.10f); rz(7.0f * sinf(t * 2.3f)); rx(-4.0f + 14.0f * throat);               /* the head: most of him */
    part(HB_BALL, 0, 0.45f, 0, 1.70f, 1.45f, 1.65f, hide, 0);
    push(); at(0, 0.28f, 0.72f); rx(90.0f - 12.0f * throat); part(HB_TAPER, 0, 0.32f, -0.06f, 1.02f, 0.95f, 0.52f, hide, 0); pop();
    push(); at(0, 0.08f, 0.66f); rx(90.0f + 30.0f * throat); part(HB_TAPER, 0, 0.28f, 0, 0.82f, 0.80f, 0.24f, belly, 0); pop();
    if (throat > 0.02f && !dead) part(HB_BALL, 0, 0.14f, 1.0f, 0.42f + 0.40f * throat, 0.30f + 0.36f * throat, 0.5f, fire, 1);
    for (int i = 0; i < 2; i++) {
        float s = i ? -1.0f : 1.0f;
        push(); at(s * 0.52f, 0.68f, 0.62f); ry(s * 30.0f);
        if (dead) part(HB_BOX, 0, 0, 0.06f, 0.38f, 0.07f, 0.1f, eye, 1);
        else { part(HB_BALL, 0, 0, 0, 0.46f, 0.58f, 0.32f, eye, 1); part(HB_BALL, s * -0.07f, 0.13f, 0.14f, 0.15f, 0.17f, 0.10f, spark, 1); }
        pop();
        push(); at(s * 0.46f, 1.02f, -0.18f); rz(s * -20.0f); rx(-32.0f); part(HB_SPIKE, 0, 0.38f, 0, 0.27f, 0.85f, 0.27f, horn, 0); pop();
        push(); at(s * 0.86f, 0.45f, -0.15f); rz(s * -66.0f); part(HB_SPIKE, 0, 0.32f, 0, 0.52f, 0.75f, 0.13f, wing, 0); pop();
        push(); at(s * 0.20f, 0.52f, 1.52f); part(HB_BOX, 0, 0, 0, 0.12f, 0.08f, 0.08f, eye, 1); pop();
    }
    pop(); pop();
}
void bigo_whelp_draw(int id, float x, float y, float z, float yaw, float scale, float pace, float throat, int dead, const float rim[4], unsigned now_ms) {
    solid_state();
    if (rim && rim[3] > 0) { begin_at(x, y, z, yaw, scale, 1.0f); K.grow = 0.16f; K.flat = rim; glDepthMask(GL_FALSE); glBegin(GL_TRIANGLES); g_open = 1; whelp_shape(id, pace, throat, dead, now_ms); g_open = 0; glEnd(); glDepthMask(GL_TRUE); }
    begin_at(x, y, z, yaw, scale, 1.0f);
    glBegin(GL_TRIANGLES); g_open = 1; whelp_shape(id, pace, throat, dead, now_ms); g_open = 0; glEnd();
    glPopAttrib();
}
int bigo_duck_throat_permille(const BigoRun *r, int slot, unsigned now_ms) {
    if (slot <= 0 || slot >= MAX_CLIENTS || r->duck.whelp[slot] != 1) return 0;
    int in = (int)(r->duck.breath_ms[slot] - now_ms), wind = whelp_breath_wind_ms();
    return in > wind || in < -160 ? 0 : in <= 0 ? 1000 : (wind - in) * 1000 / wind;
}

/* ---- what is written on the ground ----------------------------------------------------------------------------------------------------------- */
static void ring(float x, float y, float z, float r0, float r1, float r, float g, float b, float a0, float a1) {
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 64; i++) { float u = PI2 * (float)i / 64.0f; glColor4f(r, g, b, a0); glVertex3f(x + sinf(u) * r0, y + bigo_client_lie(x + sinf(u) * r0, z + cosf(u) * r0, x, z), z + cosf(u) * r0); glColor4f(r, g, b, a1); glVertex3f(x + sinf(u) * r1, y + bigo_client_lie(x + sinf(u) * r1, z + cosf(u) * r1, x, z), z + cosf(u) * r1); }
    glEnd();
}
static void strip(float x0, float z0, float x1, float z1, float y0, float y1, float w, float r, float g, float b, float a0, float a1) {
    float dx = x1 - x0, dz = z1 - z0, l = sqrtf(dx * dx + dz * dz) + 0.001f, px = -dz / l * w, pz = dx / l * w; int n = 1 + (int)(l / 4.0f);
    glBegin(GL_TRIANGLE_STRIP);       /* along the ground between the two ends, however it lies */
    for (int i = 0; i <= n; i++) {
        float u = (float)i / (float)n, x = x0 + dx * u, z = z0 + dz * u, off = (y1 - y0) - bigo_client_lie(x1, z1, x0, z0), y = y0 + bigo_client_lie(x, z, x0, z0) + off * u;
        glColor4f(r, g, b, a0 + (a1 - a0) * u); glVertex3f(x + px, y, z + pz); glVertex3f(x - px, y, z - pz);
    }
    glEnd();
}
/* is that egg where somebody running from (x, z) along (dx, dz) would step? */
static int in_the_way(const BigoEgg *e, float x, float z, float dx, float dz) {
    float ex = e->x - x, ez = e->z - z, along = ex * dx + ez * dz, off = fabsf(ex * dz - ez * dx);
    return e->state == BIGO_EGG_SITS && along > -1.0f && along < 60.0f && off < (float)duck_egg_tread_dm() * 0.1f + 0.4f;
}
static void puff(float x, float y, float z, float size, float r, float g, float b, float a) {   /* a square that faces you */
    float mv[16]; glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    float rx_ = mv[0] * size, ry_ = mv[4] * size, rz_ = mv[8] * size, ux = mv[1] * size, uy = mv[5] * size, uz = mv[9] * size, off = -(mv[2] * x + mv[6] * y + mv[10] * z + mv[14]);
    a *= clamp1((off - 1.5f) / 11.0f);      /* thin where it reaches your eye: twenty of these, that close, are a white screen */
    if (a < 0.004f) return;
    glBegin(GL_TRIANGLE_FAN); glColor4f(r, g, b, a); glVertex3f(x, y, z); glColor4f(r, g, b, 0);
    for (int i = 0; i <= 10; i++) { float u = PI2 * (float)i / 10.0f, c = cosf(u), s = sinf(u); glVertex3f(x + rx_ * c + ux * s, y + ry_ * c + uy * s, z + rz_ * c + uz * s); }
    glEnd();
}
static void clouds(const BigoDuck *d, unsigned now_ms) {
    float age = (float)(now_ms - d->smoke_ms), all = (float)duck_smoke_cloud_ms();
    if (!d->smoke_ms || age > all) return;
    float u = age / all, open = ease(age / 420.0f), a = (u < 0.35f ? 1.0f : 1.0f - (u - 0.35f) / 0.65f) * 0.62f;
    for (int i = 0; i < 34; i++) {
        float q = noise(i * 7 + 1) * PI2, m = (3.0f + 10.0f * noise(i * 11 + 3)) * open * (1.0f + 0.25f * u), h = (1.0f + 20.0f * noise(i * 13 + 5)) * (0.35f + 0.65f * open) + 3.0f * u, sh = 0.42f + 0.24f * noise(i * 3);
        puff(d->smoke_x + sinf(q + u * 0.8f) * m, d->smoke_y + h, d->smoke_z + cosf(q + u * 0.8f) * m, 4.5f + 4.0f * noise(i * 17) + 2.0f * u, sh, sh, sh + 0.05f, a);
    }
}
static void quack_fx(const BigoFx *f, float t) {
    float R = f->radius * ease(t * 1.15f), a = 1.0f - t;
    for (int i = 0; i < 3; i++) { float q = R - (float)i * 5.0f; if (q > 1) ring(f->x0, f->y1 + 0.5f + (float)i * 0.4f, f->z0, q - 3.4f, q, 0.72f, 0.45f, 1.0f, 0, a * (0.75f - 0.2f * (float)i)); }
    for (int i = 0; i < 18; i++) { float u = PI2 * (float)i / 18.0f; puff(f->x0 + sinf(u) * R, f->y1 + 2.5f, f->z0 + cosf(u) * R, 4.0f, 0.70f, 0.45f, 1.0f, a * 0.5f); }
}

void bigo_duck_draw(const BigoRun *r, float hx, float hy, float hz, unsigned now_ms) {
    const BigoDuck *d = &r->duck;
    int quacking = d->state == BIGO_DUCK_FIGHT && d->act == BIGO_DUCK_QUACK, span = (int)(d->act_end_ms - d->act_ms);
    float u = span > 0 ? clamp1((float)(int)(now_ms - d->act_ms) / (float)span) : 1.0f;
    float dist = sqrtf((hx - d->x) * (hx - d->x) + (hz - d->z) * (hz - d->z));
    int within = quacking && dist < (float)duck_quack_m();
    if (d->state == BIGO_DUCK_NONE || d->state == BIGO_DUCK_COMING) return;
    for (int k = 0; k < BIGO_EGGS_MAX; k++) if (d->eggs[k].state) draw_egg(&d->eggs[k], k, now_ms, within && in_the_way(&d->eggs[k], hx, hz, d->would_dx, d->would_dz));
    /* himself */
    int hidden = d->act == BIGO_DUCK_SMOKE && u > 0.34f && u < 0.62f;
    if ((d->state == BIGO_DUCK_FIGHT && !hidden) || d->state == BIGO_DUCK_BOW) {
        static HeroWalk walk;
        HeroPose p; float s = (float)duck_size_pct() * 0.01f * (7.0f / 7.45f), rim[4] = { 1.0f, 0.12f, 0.08f, 1.0f }, sink = 0, nod = 0;
        memset(&p, 0, sizeof p);
        p.id = 3; p.now_ms = now_ms; p.walk = &walk; p.x = d->x / s; p.z = d->z / s; p.team[0] = 0.62f; p.team[1] = 0.10f; p.team[2] = 0.16f;
        if (d->state == BIGO_DUCK_BOW) { nod = 34.0f * sinf(3.14159f * clamp1((float)(now_ms - d->state_ms) / (float)duck_bow_ms())); rim[0] = 0.95f; rim[1] = 0.80f; rim[2] = 0.35f; }
        else {
            if (d->act == BIGO_DUCK_QUACK || d->act == BIGO_DUCK_LIFT) { p.act = HB_ACT_RAISE; p.act_t = 0.08f + 0.45f * u; }
            else if (d->act == BIGO_DUCK_YANK) { p.act = HB_ACT_PULL; p.act_t = 0.05f + 0.5f * u; }
            else if (d->act == BIGO_DUCK_PECK) { nod = u < 0.7f ? -16.0f * u / 0.7f : -16.0f + 62.0f * (u - 0.7f) / 0.3f; }
            else if (d->act == BIGO_DUCK_LAY) sink = 0.55f * sinf(3.14159f * u);
            if (now_ms - d->quacked_ms < 420u) { p.act = HB_ACT_RAISE; p.act_t = 0.55f + 0.45f * (float)(now_ms - d->quacked_ms) / 420.0f; }
            if (quacking) { rim[0] = 0.72f; rim[1] = 0.42f; rim[2] = 1.0f; }
            else if (now_ms - d->hurt_ms < 90u && now_ms % 420u < 90u) { rim[0] = rim[1] = rim[2] = 1.0f; }      /* hurt; twelve of yours at once would be one long flash */
        }
        glPushMatrix();
        glTranslatef(d->x, d->y - sink * s, d->z); glRotatef(d->yaw, 0, 1, 0); glRotatef(nod, 1, 0, 0); glScalef(s, s, s);
        hero_body_walk(HB_DUCK, &p);
        {   float near_m = clamp1((dist - 8.0f) / 60.0f); hero_client_rim(0.035f + 0.075f * near_m); }      /* a line, not a wall of red, when he is on top of you */
        hero_client_draw(HB_DUCK, &p, d->yaw, 1.0f, rim, NULL);
        hero_client_rim(0.13f);
        glPopMatrix();
    }
    /* the chair, and what is on it */
    float br, bg, bb; bigo_blade_rgb(d->blade, &br, &bg, &bb);
    if (d->state == BIGO_DUCK_GONE && (d->blade || now_ms - d->state_ms < 60000u)) {
        const float steel[3] = { 0.26f, 0.27f, 0.31f }, seat[3] = { 0.46f, 0.40f, 0.34f }, pen[3] = { 0.05f, 0.05f, 0.06f };
        for (int pass = 0; pass < 2; pass++) {
            solid_state();
            begin_at(d->chair_x, d->chair_y, d->chair_z, 24.0f, 1.25f, 1.0f);
            if (!pass) { K.grow = 0.13f; K.flat = pen; glDepthMask(GL_FALSE); }
            for (int i = 0; i < 2; i++) {
                float s = i ? -1.0f : 1.0f;
                push(); at(s * 0.95f, 0, 0); rx(20.0f); part(HB_BOX, 0, 1.75f, 0.25f, 0.13f, 3.9f, 0.13f, steel, 0); pop();
                push(); at(s * 0.95f, 0, 0); rx(-24.0f); part(HB_BOX, 0, 1.05f, 0.1f, 0.13f, 2.4f, 0.13f, steel, 0); pop();
            }
            part(HB_BOX, 0, 1.95f, 0.15f, 2.0f, 0.16f, 1.8f, seat, 0); push(); at(0, 3.0f, 1.35f); rx(20.0f); part(HB_BOX, 0, 0, 0, 2.0f, 0.95f, 0.12f, seat, 0); pop();
            part(HB_BOX, 0, 0.5f, 0.42f, 1.9f, 0.1f, 0.1f, steel, 0);
            glPopAttrib();
        }
        if (d->blade) {
            InkGunPose g; memset(&g, 0, sizeof g); g.light = 1.0f; g.legend = d->blade;
            glPushMatrix(); glTranslatef(d->chair_x, d->chair_y + 4.3f + 0.22f * sinf((float)now_ms * 0.0022f), d->chair_z); glRotatef((float)(now_ms % 9000u) * 0.04f, 0, 1, 0); glRotatef(-12.0f, 1, 0, 0); glTranslatef(0, 0, -1.2f); glScalef(1.7f, 1.7f, 1.7f);
            ink_gun_draw(WPN_KATANA, &g);
            glPopMatrix();
        }
    }
    /* light: nothing below writes depth */
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_LIGHTING_BIT | GL_LINE_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST); glEnable(GL_BLEND); glDepthMask(GL_FALSE); glShadeModel(GL_SMOOTH);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (quacking) {   /* how far it will carry, filling; and from where you stand, the way you will run */
        float R = (float)duck_quack_m(), y = d->y + 0.35f, blink = 0.75f + 0.25f * sinf((float)now_ms * 0.02f);
        ring(d->x, y, d->z, R - 1.4f, R, 0.75f, 0.42f, 1.0f, 0.75f * blink, 0.95f * blink); ring(d->x, y, d->z, 3.0f, 3.0f + (R - 3.0f) * u, 0.55f, 0.25f, 0.95f, 0.02f, 0.26f);
        if (within) {
            int bad = 0; for (int k = 0; k < BIGO_EGGS_MAX; k++) bad |= in_the_way(&d->eggs[k], hx, hz, d->would_dx, d->would_dz);
            float cr = bad ? 1.0f : 0.80f, cg = bad ? 0.22f : 0.70f, cb = bad ? 0.12f : 1.0f, w = (float)duck_egg_tread_dm() * 0.1f;
            strip(hx + d->would_dx * 2.5f, hz + d->would_dz * 2.5f, hx + d->would_dx * 50.0f, hz + d->would_dz * 50.0f, hy + 0.4f, hy + 0.4f, w, cr, cg, cb, 0.10f, 0.34f);
            for (int i = 0; i < 6; i++) {   /* arrows going that way */
                float q = 6.0f + 8.0f * ((float)i + (float)(now_ms % 500u) / 500.0f), px = hx + d->would_dx * q, pz = hz + d->would_dz * q, ax = -d->would_dz, az = d->would_dx;
                glBegin(GL_TRIANGLES); glColor4f(cr, cg, cb, 0.85f); glVertex3f(px + d->would_dx * 2.6f, hy + 0.5f, pz + d->would_dz * 2.6f); glVertex3f(px + ax * 1.7f, hy + 0.5f, pz + az * 1.7f); glVertex3f(px - ax * 1.7f, hy + 0.5f, pz - az * 1.7f); glEnd();
            }
        }
    }
    if (d->state == BIGO_DUCK_FIGHT && d->act == BIGO_DUCK_YANK) {
        float fx = d->line_x - d->x, fz = d->line_z - d->z, l = sqrtf(fx * fx + fz * fz) + 0.01f, m = (float)duck_yank_m(), locked = u * 100.0f >= (float)duck_yank_lock_pct() ? 1.0f : 0.0f;
        strip(d->x + fx / l * 4.0f, d->z + fz / l * 4.0f, d->x + fx / l * m, d->z + fz / l * m, d->y + 0.4f, hy + 0.4f, (float)duck_yank_wide_dm() * 0.1f, 0.45f + 0.5f * locked, 0.92f - 0.25f * locked, 1.0f, 0.30f + 0.28f * locked, 0.14f + 0.22f * locked);
    }
    for (int k = 0; k < BIGO_EGGS_MAX; k++) if (d->eggs[k].state == BIGO_EGG_FLIES) {   /* where it will be */
        const BigoEgg *e = &d->eggs[k]; ring(e->x, e->y + 0.35f, e->z, 1.2f, 2.4f, 0.62f, 0.94f, 1.0f, 0.1f, 0.75f);
    }
    clouds(d, now_ms);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    if (d->state == BIGO_DUCK_GONE && d->blade) {   /* you can see it from the end of the street */
        float q = 0.75f + 0.25f * sinf((float)now_ms * 0.004f);
        for (int i = 0; i < 3; i++) { float w = 0.6f + 0.9f * (float)i, a = (0.40f - 0.11f * (float)i) * q; for (int c = 0; c < 2; c++) { float ax = c ? w : 0, az = c ? 0 : w; glBegin(GL_QUADS); glColor4f(br, bg, bb, a); glVertex3f(d->chair_x - ax, d->chair_y, d->chair_z - az); glVertex3f(d->chair_x + ax, d->chair_y, d->chair_z + az); glColor4f(br, bg, bb, 0); glVertex3f(d->chair_x + ax, d->chair_y + 120.0f, d->chair_z + az); glVertex3f(d->chair_x - ax, d->chair_y + 120.0f, d->chair_z - az); glEnd(); } }
        ring(d->chair_x, d->chair_y + 0.35f, d->chair_z, 3.0f, 4.6f, br, bg, bb, 0.05f, 0.7f * q);
    }
    for (int k = 0; k < BIGO_SPITS_MAX; k++) if (d->spits[k].on) {      /* a ball of fire, and what it leaves behind it */
        const BigoSpit *b = &d->spits[k]; float l = sqrtf(b->vx * b->vx + b->vz * b->vz) + 0.01f, j = 0.85f + 0.15f * sinf((float)now_ms * 0.05f + (float)k);
        for (int i = 5; i >= 0; i--) { float q = (float)i * 1.0f; puff(b->x - b->vx / l * q, b->y + 0.12f * q, b->z - b->vz / l * q, (2.3f - 0.30f * (float)i) * j, 1.0f, 0.55f - 0.07f * (float)i, 0.12f, 0.85f - 0.13f * (float)i); }
        puff(b->x, b->y, b->z, 1.0f, 1.0f, 0.95f, 0.70f, 1.0f);
    }
    for (int k = 0; k < BIGO_FX_MAX; k++) {
        const BigoFx *f = &r->fx[k];
        if (!f->kind || now_ms < f->start_ms || now_ms >= f->end_ms) continue;
        float t = (float)(now_ms - f->start_ms) / (float)(f->end_ms - f->start_ms), a = 1.0f - t;
        if (f->kind == BIGO_FX_QUACK) quack_fx(f, t);
        else if (f->kind == BIGO_FX_FIRE) {
            for (int i = 0; i < 22; i++) {
                float born = noise(i * 5 + k) * 0.55f, q = (t - born) / 0.45f;
                if (q < 0 || q > 1) continue;
                float side = (noise(i * 9 + k) - 0.5f) * 5.0f * q, up = (noise(i * 11 + k) - 0.4f) * 3.0f * q, dx = f->x1 - f->x0, dz = f->z1 - f->z0, l = sqrtf(dx * dx + dz * dz) + 0.01f;
                puff(f->x0 + dx * q - dz / l * side, f->y0 + (f->y1 - f->y0) * q + up, f->z0 + dz * q + dx / l * side, 0.8f + 2.6f * q, 1.0f, 0.72f - 0.5f * q, 0.18f * (1 - q), (1 - q) * 0.9f);
            }
        } else if (f->kind == BIGO_FX_YANK) {
            for (int i = 0; i < 26; i++) { float q = (float)i / 26.0f, c = sinf(q * 26.0f + t * 20.0f) * 1.3f; puff(f->x0 + (f->x1 - f->x0) * q + c, f->y0 + (f->y1 - f->y0) * q + cosf(q * 26.0f + t * 20.0f) * 1.3f, f->z0 + (f->z1 - f->z0) * q, 1.5f, 0.55f, 0.92f, 1.0f, a * 0.8f); }
        } else if (f->kind == BIGO_FX_SPLAT) {      /* shell, and what was in it */
            static const float HOT[3] = { 1.0f, 0.62f, 0.16f };
            const float *c = f->x1 > 2.5f ? HOT : f->x1 > 1.5f ? HIDE_C[k & 3][1] : f->x1 > 0.5f ? HIDE_C[1][2] : EGG_C[k & 3][1];
            for (int i = 0; i < 20; i++) { float q = noise(i * 3 + k) * PI2, m = f->radius * (0.5f + 2.2f * noise(i * 7)) * ease(t * 1.4f), h = (2.0f + 7.0f * noise(i * 13)) * t * (1.6f - 1.7f * t); puff(f->x0 + sinf(q) * m, f->y0 + 1.2f + h * 1.6f, f->z0 + cosf(q) * m, 0.5f + 0.9f * noise(i * 17), c[0], c[1], c[2], a); }
        }
    }
    if (d->act == BIGO_DUCK_LIFT && d->state == BIGO_DUCK_FIGHT) ring(d->x, d->y + 0.4f, d->z, 4.0f, 7.0f + 3.0f * sinf((float)now_ms * 0.01f), 0.62f, 0.94f, 1.0f, 0.5f, 0.0f);
    glPopAttrib();
    (void)hy;
}
