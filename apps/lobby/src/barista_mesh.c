/* barista_mesh.c -- see barista_mesh.h. An arm of our own over a real one's bones: cream enamel, brass where it turns, black where it grips; its hand is its
 * face, one round eye between two fingers, and a bow tie under it, because it is at work. The machine it serves is brass and black with a dome. */
#include "barista_mesh.h"
#include "campus_build.h"

int barista_scale_cu(void); int barista_bar_cu(void); int barista_plate_cu(void); int barista_place(int, int);
static float S;      /* units a metre */
static const float CREAM[3] = { 0.90f, 0.85f, 0.73f }, CREAM_LOW[3] = { 0.78f, 0.72f, 0.60f }, BRASS_[3] = { 0.86f, 0.62f, 0.26f }, BLACK_[3] = { 0.085f, 0.085f, 0.10f }, CHROME[3] = { 0.74f, 0.77f, 0.80f }, RED[3] = { 0.66f, 0.07f, 0.10f }, CUP_[3] = { 0.95f, 0.94f, 0.90f }, WALNUT[3] = { 0.34f, 0.18f, 0.10f }, TEAL[3] = { 0.07f, 0.27f, 0.31f };
#define SHINY(G) (cb.day = (G))
/* x, y, z of its frame, metres */
static void rod(float ax, float ay, float az, float bx, float by, float bz, float r, int n, const float *c) { cb_rod(ay * S, az * S, ax * S, by * S, bz * S, bx * S, r * S, n, c); }
static void cap(float ax, float ay, float az, float r, float flat, int n, const float *c) { cb_ball(ay * S, az * S, ax * S, r * S, flat, n, c); }
static void block(float x0, float y0, float z0, float x1, float y1, float z1, const float *c) { cb_box(CTEX_PLAIN, y0 * S, z0 * S, x0 * S, y1 * S, z1 * S, x1 * S, c, 0); }
static void up(float x, float y, float z0, float z1, float r0, float r1, int n, const float *c, int caps) { cb_cyl(CTEX_PLAIN, y * S, x * S, z0 * S, z1 * S, r0 * S, r1 * S, n, c, caps); }
/* a round thing with an axle: a drum from a to b with its ends closed, a brass ring round each end */
static void disc(const float *o, const float *d, float r, int n, const float *c) {      /* facing along d */
    float e = fabsf(d[1]) < 0.9f ? 1 : 0, s[3] = { d[1] * 0 - d[2] * e, d[2] * (1 - e) - d[0] * 0, d[0] * e - d[1] * (1 - e) }, l = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]) + 1e-9f; for (int k = 0; k < 3; k++) s[k] /= l; const float t[3] = { d[1] * s[2] - d[2] * s[1], d[2] * s[0] - d[0] * s[2], d[0] * s[1] - d[1] * s[0] };
    int m = cb_vert(o[1] * S, o[2] * S, o[0] * S, 0, 0, c, d[1], d[2], d[0]), f = cb_n; for (int k = 0; k <= n; k++) { float a = 6.2831853f * (float)k / (float)n, x = cosf(a) * r, y = sinf(a) * r; cb_vert((o[1] + s[1] * x + t[1] * y) * S, (o[2] + s[2] * x + t[2] * y) * S, (o[0] + s[0] * x + t[0] * y) * S, 0, 0, c, d[1], d[2], d[0]); }
    for (int k = 0; k < n; k++) cb_tri(CTEX_PLAIN, m, f + k, f + k + 1);
}
static void drum(float ax, float ay, float az, float bx, float by, float bz, float r, int n, const float *c, const float *ring) {
    float a[3] = { ax, ay, az }, b[3] = { bx, by, bz }, d[3], l = 0; for (int k = 0; k < 3; k++) { d[k] = b[k] - a[k]; l += d[k] * d[k]; } l = sqrtf(l) + 1e-9f; for (int k = 0; k < 3; k++) d[k] /= l; const float w = 0.012f, back[3] = { -d[0], -d[1], -d[2] };
    rod(ax, ay, az, bx, by, bz, r, n, c); if (ring) { SHINY(0.9f); rod(ax + d[0] * w * 0.4f, ay + d[1] * w * 0.4f, az + d[2] * w * 0.4f, ax + d[0] * w * 1.4f, ay + d[1] * w * 1.4f, az + d[2] * w * 1.4f, r * 1.045f, n, ring); rod(bx - d[0] * w * 1.4f, by - d[1] * w * 1.4f, bz - d[2] * w * 1.4f, bx - d[0] * w * 0.4f, by - d[1] * w * 0.4f, bz - d[2] * w * 0.4f, r * 1.045f, n, ring); }
    SHINY(0.5f); disc(a, back, r, n, c); disc(b, d, r, n, c); float bo[3], ao[3]; for (int k = 0; k < 3; k++) { bo[k] = b[k] + d[k] * 0.003f; ao[k] = a[k] - d[k] * 0.003f; } SHINY(0.9f); disc(bo, d, r * 0.42f, n, ring ? ring : c); disc(ao, back, r * 0.42f, n, ring ? ring : c); SHINY(0.5f);
}
static void limb(float ax, float ay, float az, float bx, float by, float bz, float r0, float r1, const float *c) {      /* a tapered tube: in three pieces, a brass band where they meet */
    float m[2][3]; for (int k = 0; k < 2; k++) { float t = k ? 0.70f : 0.26f; m[k][0] = ax + (bx - ax) * t; m[k][1] = ay + (by - ay) * t; m[k][2] = az + (bz - az) * t; } float r = (r0 + r1) * 0.5f;
    rod(ax, ay, az, m[0][0], m[0][1], m[0][2], r0, 14, c); rod(m[0][0], m[0][1], m[0][2], m[1][0], m[1][1], m[1][2], r * 0.90f, 14, CREAM_LOW); rod(m[1][0], m[1][1], m[1][2], bx, by, bz, r1, 14, c); SHINY(0.9f);
    for (int k = 0; k < 2; k++) { float u = 0.006f; float dx = bx - ax, dy = by - ay, dz = bz - az, l = sqrtf(dx * dx + dy * dy + dz * dz); dx *= u / l; dy *= u / l; dz *= u / l; float q = k ? r1 : r0; q *= 1.05f; rod(m[k][0] - dx, m[k][1] - dy, m[k][2] - dz, m[k][0] + dx, m[k][1] + dy, m[k][2] + dz, q, 14, BRASS_); const float o[3] = { m[k][0] - dx, m[k][1] - dy, m[k][2] - dz }, p[3] = { m[k][0] + dx, m[k][1] + dy, m[k][2] + dz }, d[3] = { dx / u, dy / u, dz / u }, e[3] = { -dx / u, -dy / u, -dz / u }; disc(o, e, q, 14, BRASS_); disc(p, d, q, 14, BRASS_); }
    SHINY(0.5f);
}
static void arm_link(int k) {
    switch (k) {
    case 0: up(0, 0, -0.105f, -0.055f, 0.080f, 0.080f, 20, CREAM, 0); SHINY(0.9f); up(0, 0, -0.110f, -0.100f, 0.084f, 0.084f, 20, BRASS_, 3); SHINY(0.5f); up(0, 0, -0.055f, 0.052f, 0.080f, 0.070f, 20, CREAM, 0); cap(0, 0, 0.050f, 0.070f, 0.42f, 16, CREAM); drum(0, 0.068f, 0, 0, -0.066f, 0, 0.062f, 18, CREAM, BRASS_); break;
    case 1: drum(0, 0, 0.070f, 0, 0, 0.206f, 0.066f, 18, CREAM, BRASS_); limb(-0.05f, 0, 0.138f, -0.375f, 0, 0.138f, 0.056f, 0.050f, CREAM); drum(-0.425f, 0, 0.066f, -0.425f, 0, 0.200f, 0.058f, 18, CREAM, BRASS_); break;
    case 2: drum(0, 0, -0.058f, 0, 0, 0.060f, 0.054f, 18, CREAM, BRASS_); limb(-0.045f, 0, 0.007f, -0.350f, 0, 0.007f, 0.046f, 0.041f, CREAM); drum(-0.3922f, 0, -0.046f, -0.3922f, 0, 0.088f, 0.042f, 16, CREAM, BRASS_);
        SHINY(0.2f); { float p[12] = { 0.030f * S, 0.055f * S, -0.02f * S, 0.052f * S, 0.075f * S, -0.13f * S, 0.050f * S, 0.075f * S, -0.26f * S, 0.026f * S, 0.055f * S, -0.36f * S }; cb_tube(p, 4, 0, 0.010f * S, 6, BLACK_, NULL); } break;      /* a hose along it */
    case 3: drum(0, 0, -0.044f, 0, 0, 0.044f, 0.042f, 16, CREAM, BRASS_); rod(0, -0.02f, 0, 0, -0.062f, 0, 0.036f, 14, CREAM); break;
    case 4: drum(0, 0, -0.044f, 0, 0, 0.044f, 0.042f, 16, CREAM, BRASS_); rod(0, 0.02f, 0, 0, 0.062f, 0, 0.036f, 14, CREAM); break;
    default: {      /* the wrist's plate, and the hand */
        drum(0, 0, -0.046f, 0, 0, 0.004f, 0.036f, 16, CREAM, BRASS_); SHINY(0.35f); block(-0.030f, -0.044f, 0.004f, 0.030f, 0.044f, 0.030f, BLACK_); drum(-0.031f, 0, 0.052f, 0.031f, 0, 0.052f, 0.040f, 18, BLACK_, NULL); block(-0.026f, -0.052f, 0.030f, 0.026f, 0.052f, 0.082f, BLACK_);
        rod(0, 0, 0.070f, 0, 0, 0.0955f, 0.027f, 20, BLACK_); const float o[3] = { 0, 0, 0.0955f }, d[3] = { 0, 0, 1 }, q[3] = { 0, 0, 0.0965f }; SHINY(0.9f); disc(o, d, 0.027f, 20, BRASS_); SHINY(0.1f); disc(q, d, 0.0225f, 20, RGB(0.02f, 0.03f, 0.04f));      /* the eye's socket */
        SHINY(0.3f); block(-0.050f, -0.010f, 0.050f, -0.034f, 0.010f, 0.070f, RED); for (int e = -1; e <= 1; e += 2) { float f = (float)e;
            for (int face = 0; face < 2; face++) { float x = face ? -0.036f : -0.048f; const float p[4][3] = { { f * 0.009f * S, 0.054f * S, x * S }, { f * 0.054f * S, 0.036f * S, x * S }, { f * 0.054f * S, 0.084f * S, x * S }, { f * 0.009f * S, 0.066f * S, x * S } }; float n = face ? 1.0f : -1.0f; int v[4]; for (int i = 0; i < 4; i++) v[i] = cb_vert(p[i][0], p[i][1], p[i][2], 0, 0, RED, 0, 0, n); cb_tri(CTEX_PLAIN, v[0], v[1], v[2]); cb_tri(CTEX_PLAIN, v[0], v[2], v[3]); }
            block(-0.048f, f > 0 ? 0.050f : -0.054f, 0.036f, -0.036f, f > 0 ? 0.054f : -0.050f, 0.084f, RED); }      /* and its bow tie */
        for (int e = -1; e <= 1; e += 2) { SHINY(0.9f); rod(-0.029f, 0.040f * (float)e, 0.070f, 0.029f, 0.040f * (float)e, 0.070f, 0.009f, 10, BRASS_); } } break;
    }
}
static void finger(void) {      /* its inner face at y 0, itself on the +y side; from the knuckle to the tip */
    SHINY(0.7f); block(-0.013f, 0.004f, 0.078f, 0.013f, 0.013f, 0.128f, CHROME); block(-0.010f, 0.013f, 0.070f, 0.010f, 0.022f, 0.100f, BRASS_); SHINY(0.15f); block(-0.012f, 0, 0.112f, 0.012f, 0.006f, 0.1628f, BLACK_);
}
static void filter(void) {      /* in the hand: the handle along z to the basket 0.16 on; up is x */
    SHINY(0.4f); rod(0, 0, -0.052f, 0, 0, 0.078f, 0.0145f, 12, WALNUT); cap(0, 0, -0.052f, 0.0165f, 1, 10, WALNUT); SHINY(0.9f); rod(0, 0, 0.074f, 0, 0, 0.128f, 0.010f, 10, BRASS_);
    const float C[3] = { 0, 0, 0.16f }; rod(-0.022f, 0, C[2], 0.020f, 0, C[2], 0.036f, 20, CHROME); rod(0.014f, 0, C[2], 0.022f, 0, C[2], 0.040f, 20, BRASS_); const float lo[3] = { -0.022f, 0, 0.16f }, hi[3] = { 0.016f, 0, 0.16f }, dn[3] = { -1, 0, 0 }, u[3] = { 1, 0, 0 }; disc(lo, dn, 0.036f, 20, CHROME); SHINY(0.05f); disc(hi, u, 0.035f, 20, RGB(0.16f, 0.08f, 0.04f));
    SHINY(0.9f); for (int e = -1; e <= 1; e += 2) { rod(-0.020f, 0, 0.16f, -0.034f, 0.012f * (float)e, 0.16f, 0.006f, 8, CHROME); rod(-0.034f, 0.012f * (float)e, 0.16f, -0.046f, 0.012f * (float)e, 0.16f, 0.005f, 8, CHROME); }
}
static void cup(void) {      /* on its foot, up is z */
    SHINY(0.8f); up(0, 0, 0, 0.006f, 0.022f, 0.022f, 18, CUP_, 1); up(0, 0, 0.006f, 0.030f, 0.024f, 0.034f, 18, CUP_, 1); up(0, 0, 0.030f, 0.085f, 0.034f, 0.0415f, 18, CUP_, 0); up(0, 0, 0.0845f, 0.0850f, 0.0415f, 0.038f, 18, CUP_, 0); up(0, 0, 0.012f, 0.085f, 0.022f, 0.038f, 18, RGB(0.80f, 0.79f, 0.75f), 0);      /* (nobody minds which side of a wall is drawn) */
    up(0, 0, 0.050f, 0.056f, 0.0376f, 0.0384f, 18, RGB(0.10f, 0.34f, 0.40f), 0);
}
static void jug(void) {      /* in the hand by its handle; its body 0.075 on; up is x */
    SHINY(0.95f); const float z = 0.075f; const float R[5][2] = { { -0.058f, 0.040f }, { -0.045f, 0.047f }, { -0.010f, 0.044f }, { 0.028f, 0.034f }, { 0.052f, 0.040f } }; int n = 20, f = cb_n;
    for (int k = 0; k < 5; k++) for (int i = 0; i <= n; i++) { float a = 6.2831853f * (float)i / (float)n, lip = k == 4 && cosf(a) > 0.80f ? 0.020f * (cosf(a) - 0.80f) / 0.20f : 0, r = R[k][1] + lip; cb_vert(sinf(a) * r * S, (z + cosf(a) * r) * S, (R[k][0] + (lip > 0 ? 0.006f : 0)) * S, 0, 0, CHROME, sinf(a), cosf(a), 0.1f); }
    for (int k = 0; k < 4; k++) for (int i = 0; i < n; i++) { int p = f + k * (n + 1) + i; cb_tri(CTEX_PLAIN, p, p + 1, p + n + 2); cb_tri(CTEX_PLAIN, p, p + n + 2, p + n + 1); }
    const float lo[3] = { -0.058f, 0, z }, dn[3] = { -1, 0, 0 }, u[3] = { 1, 0, 0 }, mk[3] = { 0.022f, 0, z }; disc(lo, dn, 0.040f, n, CHROME); SHINY(0.2f); disc(mk, u, 0.035f, n, RGB(0.97f, 0.95f, 0.90f)); SHINY(0.95f);
    float h[15] = { 0, (z - 0.036f) * S, 0.036f * S, 0, 0.006f * S, 0.040f * S, 0, 0, 0.004f * S, 0, 0.006f * S, -0.034f * S, 0, (z - 0.044f) * S, -0.040f * S }; cb_tube(h, 5, 0, 0.0065f * S, 8, CHROME, NULL);
}
static void cloth(void) { SHINY(0.0f); block(-0.034f, -0.050f, -0.008f, 0.034f, 0.050f, 0.004f, RGB(0.86f, 0.88f, 0.86f)); block(-0.030f, -0.046f, -0.020f, 0.030f, 0.046f, -0.008f, RGB(0.30f, 0.52f, 0.62f)); for (int k = 0; k < 3; k++) block(-0.0345f, -0.030f + 0.024f * (float)k, -0.009f, 0.0345f, -0.020f + 0.024f * (float)k, 0.0045f, RGB(0.70f, 0.16f, 0.16f)); }

static void bar(void) {
    const float top = (float)(barista_bar_cu() - barista_plate_cu()) * 0.01f / S, floor_ = -(float)barista_plate_cu() * 0.01f / S; float P[9][3]; for (int k = 0; k < 9; k++) for (int e = 0; e < 3; e++) P[k][e] = (float)barista_place(k, e) * 0.001f;
    /* what it stands on */
    SHINY(0.4f); up(0, 0, floor_, floor_ + 0.03f, 0.20f, 0.20f, 28, BLACK_, 2); up(0, 0, floor_ + 0.03f, -0.03f, 0.135f, 0.105f, 28, BLACK_, 0); SHINY(0.9f); up(0, 0, -0.03f, 0.0f, 0.125f, 0.125f, 28, BRASS_, 3); up(0, 0, floor_ + 0.03f, floor_ + 0.045f, 0.15f, 0.15f, 28, BRASS_, 2); SHINY(0.5f); up(0, 0, 0.0f, 0.055f, 0.092f, 0.086f, 24, CREAM, 0); for (int k = 0; k < 6; k++) { float a = 1.0472f * (float)k; up(0.108f * cosf(a), 0.108f * sinf(a), 0, 0.008f, 0.008f, 0.008f, 6, CHROME, 2); }
    /* the machine: black and brass, a dome with a finial, dials */
    SHINY(0.6f); block(-1.15f, -0.46f, top, -0.87f, 0.02f, top + 0.05f, BLACK_); block(-1.13f, -0.45f, top + 0.05f, -0.90f, 0.01f, 0.46f, TEAL); block(-1.15f, -0.46f, 0.46f, -0.86f, 0.02f, 0.60f, BLACK_); SHINY(0.95f); block(-1.155f, -0.465f, 0.450f, -0.855f, 0.025f, 0.462f, BRASS_); block(-1.155f, -0.465f, 0.596f, -0.855f, 0.025f, 0.610f, BRASS_); for (int e = 0; e < 4; e++) block(e & 1 ? -0.905f : -1.135f, e & 2 ? -0.005f : -0.455f, top + 0.05f, e & 1 ? -0.893f : -1.123f, e & 2 ? 0.012f : -0.443f, 0.46f, BRASS_);
    up(-1.00f, -0.22f, 0.61f, 0.70f, 0.115f, 0.115f, 28, BRASS_, 0); { float r = 0.115f, z = 0.70f; for (int k = 0; k < 6; k++) { float a0 = 0.2618f * (float)k, a1 = 0.2618f * (float)(k + 1); up(-1.00f, -0.22f, z + r * sinf(a0), z + r * sinf(a1), r * cosf(a0), r * cosf(a1), 28, BRASS_, 0); } } up(-1.00f, -0.22f, 0.70f, 0.708f, 0.120f, 0.120f, 28, BLACK_, 3); cap(-1.00f, -0.22f, 0.84f, 0.020f, 1, 12, BRASS_); rod(-1.0f, -0.22f, 0.80f, -1.0f, -0.22f, 0.83f, 0.008f, 8, BRASS_);
    for (int k = 0; k < 2; k++) { const float o[3] = { -0.852f, -0.38f + 0.32f * (float)k, 0.53f }, d[3] = { 1, 0, 0 }, f[3] = { -0.849f, o[1], 0.53f }; disc(o, d, 0.042f, 20, BRASS_); SHINY(0.3f); disc(f, d, 0.035f, 20, CUP_); SHINY(0.1f); rod(-0.846f, o[1], 0.53f, -0.846f, o[1] + (k ? 0.018f : -0.014f), 0.552f, 0.0022f, 4, BLACK_); SHINY(0.95f); }
    /* the group the portafilter locks into, and the tray under it */
    up(P[0][0], P[0][1], 0.452f, 0.520f, 0.046f, 0.050f, 24, CHROME, 3); up(P[0][0], P[0][1], 0.520f, 0.560f, 0.034f, 0.034f, 20, BRASS_, 2); rod(-0.86f, P[0][1], 0.530f, P[0][0], P[0][1], 0.530f, 0.030f, 16, BRASS_); SHINY(0.7f); block(-0.87f, -0.36f, top, -0.63f, -0.08f, top + 0.025f, BLACK_); SHINY(0.95f); for (int k = 0; k < 9; k++) block(-0.86f + 0.026f * (float)k, -0.35f, top + 0.025f, -0.848f + 0.026f * (float)k, -0.09f, P[1][2], CHROME);
    { float w[15] = { 0.04f * S, 0.50f * S, -0.87f * S, 0.075f * S, 0.51f * S, -0.80f * S, 0.078f * S, 0.47f * S, -0.735f * S, 0.068f * S, 0.38f * S, -0.728f * S, P[2][1] * S, P[2][2] * S, P[2][0] * S }; cb_tube(w, 5, 0, 0.0070f * S, 8, CHROME, NULL); SHINY(0.1f); rod(-0.734f, 0.076f, 0.44f, -0.729f, 0.070f, 0.40f, 0.011f, 8, BLACK_); SHINY(0.95f); }
    /* cups keeping warm on top of it, either side of the dome */
    SHINY(0.8f); for (int k = 0; k < 6; k++) up(-1.09f + 0.085f * (float)(k % 3), k < 3 ? -0.42f : -0.02f, 0.61f, 0.675f, 0.036f, 0.024f, 14, CUP_, 2);
    /* the grinder: beans in glass */
    SHINY(0.6f); block(-1.13f, -0.75f, top, -0.86f, -0.57f, top + 0.03f, BLACK_); up(-1.02f, -0.66f, top + 0.03f, 0.56f, 0.070f, 0.062f, 22, TEAL, 0); SHINY(0.95f); up(-1.02f, -0.66f, 0.56f, 0.58f, 0.076f, 0.076f, 22, BRASS_, 3); up(-1.02f, -0.66f, top + 0.03f, top + 0.045f, 0.076f, 0.076f, 22, BRASS_, 2); rod(-0.98f, -0.66f, 0.475f, P[3][0], P[3][1], 0.475f, 0.026f, 14, BLACK_); up(P[3][0], P[3][1], 0.425f, 0.500f, 0.018f, 0.028f, 14, BLACK_, 2); up(P[3][0], P[3][1], 0.500f, 0.506f, 0.030f, 0.030f, 14, BRASS_, 2);
    SHINY(0.25f); for (int k = 0; k < 70; k++) { float a = 2.399f * (float)k, h = (float)(k % 7) * 0.018f, r = (0.058f + h * 0.32f) * sqrtf((float)(k % 11 + 1) / 11.0f); cap(-1.02f + r * cosf(a), -0.66f + r * sinf(a), 0.592f + h, 0.0115f, 0.7f, 5, k % 3 ? RGB(0.23f, 0.12f, 0.06f) : RGB(0.30f, 0.17f, 0.09f)); }
    CB_GLASS(0.20f, { up(-1.02f, -0.66f, 0.58f, 0.77f, 0.070f, 0.108f, 22, RGB(0.80f, 0.90f, 0.92f), 0); }); SHINY(0.95f); up(-1.02f, -0.66f, 0.77f, 0.785f, 0.112f, 0.100f, 22, BRASS_, 3); cap(-1.02f, -0.66f, 0.80f, 0.014f, 1, 10, BRASS_);
    /* the rack: a walnut step, cups in rows behind the front one */
    SHINY(0.4f); block(-0.98f, 0.46f, top, -0.55f, 0.92f, P[4][2], WALNUT); SHINY(0.95f); block(-0.552f, 0.46f, top, -0.546f, 0.92f, P[4][2] + 0.002f, BRASS_); SHINY(0.8f); for (int k = 0; k < 14; k++) { float x = -0.72f - 0.095f * (float)(k % 3), y = 0.50f + 0.095f * (float)(k / 3); if (k == 12) x = -0.625f, y = 0.80f; if (k == 13) x = -0.625f, y = 0.885f; up(x, y, P[4][2], P[4][2] + 0.03f, 0.024f, 0.034f, 14, CUP_, 1); up(x, y, P[4][2] + 0.03f, P[4][2] + 0.085f, 0.034f, 0.0415f, 14, CUP_, 0); up(x, y, P[4][2] + 0.012f, P[4][2] + 0.085f, 0.022f, 0.038f, 14, RGB(0.70f, 0.69f, 0.65f), 0); up(x, y, P[4][2] + 0.05f, P[4][2] + 0.056f, 0.0376f, 0.0384f, 14, RGB(0.10f, 0.34f, 0.40f), 0); }
    /* mats: where the jug stands, where it puts your cup, and its cloth */
    SHINY(0.1f); up(P[5][0], P[5][1], top, top + 0.004f, 0.062f, 0.062f, 20, BLACK_, 2); block(0.47f, -0.09f, top, 0.90f, 0.09f, top + 0.0025f, BLACK_); SHINY(0.95f); block(0.47f, -0.095f, top, 0.90f, -0.09f, top + 0.004f, BRASS_); block(0.47f, 0.09f, top, 0.90f, 0.095f, top + 0.004f, BRASS_);
    /* shelves over it: beans in jars, on brass */
    for (int s = 0; s < 2; s++) { float z = 1.40f + 0.22f * (float)s; SHINY(0.4f); block(-1.245f, -1.15f, z, -1.06f, 0.95f, z + 0.018f, WALNUT); SHINY(0.95f); block(-1.062f, -1.15f, z, -1.056f, 0.95f, z + 0.018f, BRASS_); for (int k = 0; k < 13; k++) { float y = -1.07f + 0.16f * (float)k; unsigned h = cb_hash(k, s, 6, 6); const float *J = h % 4u == 0 ? RGB(0.23f, 0.12f, 0.06f) : h % 4u == 1 ? RGB(0.42f, 0.24f, 0.12f) : h % 4u == 2 ? RGB(0.12f, 0.30f, 0.32f) : RGB(0.62f, 0.14f, 0.12f); SHINY(0.7f); up(-1.15f, y, z + 0.018f, z + 0.11f + 0.03f * cb_deal(h, 1), 0.046f, 0.046f, 12, J, 2); SHINY(0.95f); up(-1.15f, y, z + 0.12f + 0.03f * cb_deal(h, 1) - 0.01f, z + 0.135f + 0.03f * cb_deal(h, 1), 0.048f, 0.048f, 12, BRASS_, 3); } }
    /* its board: the shop's own colours */
    { float hw = 7.4f, y0 = 0.96f * S, z = -1.21f * S, a = -0.10f * S; SHINY(0.2f); cb_box(CTEX_PLAIN, a - hw, y0, z - 0.12f, a + hw, y0 + 2.3f, z + 0.05f, RGB(0.20f, 0.12f, 0.08f), 0); SHINY(0.95f); cb_box(CTEX_PLAIN, a - hw - 0.1f, y0 - 0.12f, z - 0.12f, a + hw + 0.1f, y0, z + 0.1f, BRASS_, 0); cb_box(CTEX_PLAIN, a - hw - 0.1f, y0 + 2.3f, z - 0.12f, a + hw + 0.1f, y0 + 2.42f, z + 0.1f, BRASS_, 0); CB_GLOW({ cb_text("HALF-LIFE COFFEE", a, y0 + 1.02f, z + 0.07f, 0.95f, RGB(1.0f, 0.80f, 0.46f), 0); cb_text("SIX MAKES IT. NEVER CLOSED", a, y0 + 0.30f, z + 0.07f, 0.46f, RGB(0.62f, 0.94f, 1.0f), 0); }); }
    /* light under the edge of the back bar */
    CB_GLOW({ block(-0.330f, -1.60f, top - 0.075f, -0.322f, 1.62f, top - 0.065f, RGB(1.0f, 0.78f, 0.44f)); });
}
int barista_mesh(CampusMesh *t, int which) {
    S = (float)barista_scale_cu() * 0.01f; cb_begin(); cb.kind = 1; cb.part = CAMPUS_PART_ROOM; cb.lamp[0] = cb.lamp[1] = cb.lamp[2] = 0; cb.bright = 1; cb_at(0, 0, 0, 0); SHINY(0.5f);
    if (which == BMESH_BAR) bar(); else if (which < BMESH_FINGER) arm_link(which - BMESH_LINK); else if (which == BMESH_FINGER) finger(); else if (which == BMESH_FILTER) filter(); else if (which == BMESH_CUP) cup(); else if (which == BMESH_JUG) jug(); else cloth();
    return cb_end(t);
}
