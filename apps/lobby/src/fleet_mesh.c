/* fleet_mesh.c -- see fleet_mesh.h. */
#include "fleet_mesh.h"
#include "ink_model.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int fleet_stack(int, int); int fleet_box_pm(int, int); int fleet_stack_dm(int);

#define MAXV 64000
#define MAXI 110000
#define MAXL 4000
static FleetVert *bv; static FleetMore *bm; static unsigned short *bi[FLEET_PARTS_N]; static float (*bl)[6]; static unsigned char (*blc)[3]; static int nv, ni[FLEET_PARTS_N], nl;
static int g_part, g_ch, g_glow, g_big;
typedef float P3[3];
#define C3(R, G, B) ((const float[3]){ (R), (G), (B) })
static const float WHITE[3] = { 0.90f, 0.89f, 0.86f }, BLACK[3] = { 0.10f, 0.10f, 0.11f }, STEEL[3] = { 0.52f, 0.54f, 0.56f }, DARK[3] = { 0.22f, 0.23f, 0.25f }, OXIDE[3] = { 0.50f, 0.24f, 0.18f }, TEAK[3] = { 0.66f, 0.50f, 0.33f }, WOOD[3] = { 0.46f, 0.29f, 0.17f }, ORANGE[3] = { 0.90f, 0.36f, 0.08f }, YELLOW[3] = { 0.88f, 0.66f, 0.12f },
    ONE[3] = { 1, 1, 1 }, GLASS[3] = { 0.40f, 0.52f, 0.60f }, ROPE[3] = { 0.62f, 0.54f, 0.38f }, CANVAS[3] = { 0.93f, 0.89f, 0.78f }, RED[3] = { 0.72f, 0.14f, 0.10f };

static void uv_of(int cell, float u, float v, float *a, float *b) { u = 0.006f + 0.988f * u; v = 0.006f + 0.988f * v; *a = ((float)(cell % 4) + u) * 0.25f; *b = ((float)(cell / 4) + v) * 0.25f; }
static unsigned char b8(float v) { return (unsigned char)(v < 0 ? 0 : v > 1 ? 255 : v * 255.0f + 0.5f); }
/* four corners, anticlockwise from where it is seen; the cell from (u0, v0) to (u1, v1) */
static void quad(const P3 a, const P3 b, const P3 c, const P3 d, int cell, float u0, float v0, float u1, float v1, const float rgb[3]) {
    float e[3], f[3], n[3], l; int part = g_part; for (int i = 0; i < 3; i++) { e[i] = c[i] - a[i]; f[i] = d[i] - b[i]; } n[0] = e[1] * f[2] - e[2] * f[1]; n[1] = e[2] * f[0] - e[0] * f[2]; n[2] = e[0] * f[1] - e[1] * f[0]; l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (l < 1e-7f) return;
    if (g_big && !g_glow && l * 0.5f < 2.6f) part = FLEET_PART_FINE;      /* (on a ship nobody sees that from the shore) */
    if (nv + 4 > MAXV || ni[part] + 6 > MAXI) return;
    const float *p[4] = { a, b, c, d }; const float us[4] = { u0, u1, u1, u0 }, vs[4] = { v0, v0, v1, v1 };
    for (int k = 0; k < 4; k++) {
        FleetVert *v = &bv[nv + k]; FleetMore *m = &bm[nv + k]; v->x = p[k][0]; v->y = p[k][1]; v->z = p[k][2]; uv_of(cell, us[k], vs[k], &v->u, &v->v); v->c[3] = 255;
        for (int i = 0; i < 3; i++) { m->n[i] = (signed char)(n[i] / l * 120.0f); m->rgb[i] = b8(rgb[i]); } m->ch = (unsigned char)g_ch; m->glow = (unsigned char)g_glow;
    }
    unsigned short *q = &bi[part][ni[part]]; q[0] = (unsigned short)nv; q[1] = (unsigned short)(nv + 1); q[2] = (unsigned short)(nv + 2); q[3] = (unsigned short)nv; q[4] = (unsigned short)(nv + 2); q[5] = (unsigned short)(nv + 3); ni[part] += 6; nv += 4;
}
/* a flat face from o, lu along eu and lv along ev (unit vectors; it looks along eu x ev), cut into panels of about pu by pv */
static void face(const P3 o, const P3 eu, const P3 ev, float lu, float lv, float pu, float pv, int cell, const float rgb[3]) {
    int nu = pu > 0 ? (int)ceilf(lu / pu - 0.25f) : 1, nw = pv > 0 ? (int)ceilf(lv / pv - 0.25f) : 1; if (nu < 1) nu = 1; if (nw < 1) nw = 1;
    for (int j = 0; j < nw; j++) for (int i = 0; i < nu; i++) {
        P3 q[4]; for (int k = 0; k < 4; k++) { float a = lu * (float)(i + (k == 1 || k == 2)) / (float)nu, b = lv * (float)(j + (k >= 2)) / (float)nw; for (int e = 0; e < 3; e++) q[k][e] = o[e] + eu[e] * a + ev[e] * b; }
        quad(q[0], q[1], q[2], q[3], cell, 0, 0, 1, 1, rgb);
    }
}
static const P3 XP = { 1, 0, 0 }, XN = { -1, 0, 0 }, YP = { 0, 1, 0 }, ZP = { 0, 0, 1 }, ZN = { 0, 0, -1 };
enum { NO_L = 1, NO_R = 2, NO_F = 4, NO_A = 8, NO_T = 16, WITH_B = 32 };      /* left -x, right +x, fore +z, aft -z, top; and its underside */
/* a box: its sides in one cell, its top in another. per: how big a panel is (0: once over) */
static void box2(float x0, float x1, float y0, float y1, float z0, float z1, int side, int top, float pu, float pv, const float rgb[3], const float up[3], int skip) {
    if (!(skip & NO_R)) face((P3){ x1, y0, z1 }, ZN, YP, z1 - z0, y1 - y0, pu, pv, side, rgb); if (!(skip & NO_L)) face((P3){ x0, y0, z0 }, ZP, YP, z1 - z0, y1 - y0, pu, pv, side, rgb);
    if (!(skip & NO_F)) face((P3){ x0, y0, z1 }, XP, YP, x1 - x0, y1 - y0, pu, pv, side, rgb); if (!(skip & NO_A)) face((P3){ x1, y0, z0 }, XN, YP, x1 - x0, y1 - y0, pu, pv, side, rgb);
    if (!(skip & NO_T)) face((P3){ x0, y1, z1 }, XP, ZN, x1 - x0, z1 - z0, pu, pu, top, up); if (skip & WITH_B) face((P3){ x0, y0, z0 }, XP, ZP, x1 - x0, z1 - z0, pu, pu, top, rgb);
}
static void box(float x0, float x1, float y0, float y1, float z0, float z1, const float rgb[3]) { box2(x0, x1, y0, y1, z0, z1, SEA_PLAIN, SEA_PLAIN, 0, 0, rgb, rgb, 0); }
static void slab(float x0, float x1, float y0, float y1, float z0, float z1, int cell, float per, const float rgb[3]) { box2(x0, x1, y0, y1, z0, z1, SEA_PLAIN, cell, per, 0, rgb, rgb, WITH_B); }
/* a rod from a to b */
static void rod2(const P3 a, const P3 b, float r0, float r1, int n, int cell, const float rgb[3], int caps) {
    float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + 1e-6f, p[3], q[3]; for (int i = 0; i < 3; i++) d[i] /= l;
    if (fabsf(d[1]) > 0.9f) { p[0] = 1; p[1] = 0; p[2] = 0; } else { p[0] = 0; p[1] = 1; p[2] = 0; } float k = p[0] * d[0] + p[1] * d[1] + p[2] * d[2]; for (int i = 0; i < 3; i++) p[i] -= d[i] * k; k = sqrtf(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]); for (int i = 0; i < 3; i++) p[i] /= k;
    q[0] = d[1] * p[2] - d[2] * p[1]; q[1] = d[2] * p[0] - d[0] * p[2]; q[2] = d[0] * p[1] - d[1] * p[0];
    for (int i = 0; i < n; i++) {
        float s = 6.2831853f * (float)i / (float)n, t = 6.2831853f * (float)(i + 1) / (float)n, cs = cosf(s), ss = sinf(s), ct = cosf(t), st = sinf(t); P3 v[4];
        for (int e = 0; e < 3; e++) { v[0][e] = a[e] + (p[e] * cs + q[e] * ss) * r0; v[1][e] = a[e] + (p[e] * ct + q[e] * st) * r0; v[2][e] = b[e] + (p[e] * ct + q[e] * st) * r1; v[3][e] = b[e] + (p[e] * cs + q[e] * ss) * r1; }
        quad(v[0], v[1], v[2], v[3], cell, (float)(i & 1) * 0.5f, 0, (float)(i & 1) * 0.5f + 0.5f, 1, rgb); if (caps) { quad(v[3], v[2], b, b, cell, 0.4f, 0.4f, 0.6f, 0.6f, rgb); }
    }
}
static void rod(float ax, float ay, float az, float bx, float by, float bz, float r, int n, const float rgb[3]) { rod2((P3){ ax, ay, az }, (P3){ bx, by, bz }, r, r, n, SEA_PLAIN, rgb, 0); }
static void post(float x, float z, float y0, float y1, float r0, float r1, int n, const float rgb[3]) { rod2((P3){ x, y0, z }, (P3){ x, y1, z }, r0, r1, n, SEA_PLAIN, rgb, 1); }
static void line(float ax, float ay, float az, float bx, float by, float bz, const float rgb[3]) { if (nl >= MAXL) return; const float v[6] = { ax, ay, az, bx, by, bz }; memcpy(bl[nl], v, sizeof v); for (int i = 0; i < 3; i++) blc[nl][i] = b8(rgb[i]); nl++; }
#define FINE(...) do { int p_ = g_part; g_part = FLEET_PART_FINE; __VA_ARGS__; g_part = p_; } while (0)
#define PAINT(CH, ...) do { int c_ = g_ch; g_ch = (CH); __VA_ARGS__; g_ch = c_; } while (0)
#define GLOWS(G, ...) do { int g_ = g_glow; g_glow = (G); __VA_ARGS__; g_glow = g_; } while (0)
static float ease(float a, float b, float x) { float t = (x - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

/* ---- a hull ------------------------------------------------------------------------------------------------------------------------------------- */
typedef struct {
    int n; float y[7], w[7]; int cell[6], ch[6]; const float *rgb[6];      /* its levels from the bottom up, how wide at each (of its outline), and what is between two of them */
    float flare, rake, srake, bowup, sternup, sflare; int open;             /* open: the last strip is a bulwark, and has the gap in the rail in it */
} Loft;
typedef struct { float z; int gap; } Station;
static void at_level(const FleetKind *K, const Loft *L, float z, int j, P3 o) {
    float s = z / K->hl, b = ease(0.42f, 1.0f, s), t = ease(0.55f, 1.0f, -s), top = L->y[L->n - 1], h = (L->y[j] - L->y[0]) / (top - L->y[0]), w = bigo_fleet_beam(K, z) * L->w[j] * (1.0f - L->flare * (1.0f - h) * b) * (1.0f - L->sflare * (1.0f - h) * t), up = L->y[j] > 0 ? L->y[j] / top : 0;
    o[0] = w; o[1] = L->y[j] + up * up * (L->bowup * b * b + L->sternup * t * t); o[2] = z - L->rake * (1.0f - h) * b * b + L->srake * (1.0f - h) * t * t;
}
static int stations(const FleetKind *K, const Loft *L, int n, Station *st) {
    int m = 0; for (int i = 0; i <= n; i++) { float a = (float)i / (float)n, s = -1.0f + 2.0f * (a + 0.10f * sinf(a * 3.14159f) * (a > 0.5f ? 1.0f : 0.3f)); if (i == n) s = 1.0f; st[m].z = s * K->hl; st[m++].gap = 0; }
    if (L->open) for (int g = 0; g < 2; g++) { float z = g ? K->gate1 : K->gate0; int k = 0; while (k < m && st[k].z < z) k++; if (k > 0 && z - st[k - 1].z < 0.25f) st[k - 1].z = z; else if (k < m && st[k].z - z < 0.25f) st[k].z = z; else { memmove(&st[k + 1], &st[k], (size_t)(m - k) * sizeof *st); st[k].z = z; m++; } }
    for (int i = 0; i + 1 < m; i++) st[i].gap = L->open && st[i].z >= K->gate0 - 0.01f && st[i + 1].z <= K->gate1 + 0.01f;
    return m;
}
static void hull(const FleetKind *K, const Loft *L, int n, float seam) {
    Station st[64]; int m = stations(K, L, n, st);
    for (int i = 0; i + 1 < m; i++) for (int j = 0; j + 1 < L->n; j++) {
        if (st[i].gap && j == L->n - 2) continue;
        P3 a, b, c, d; at_level(K, L, st[i + 1].z, j, a); at_level(K, L, st[i].z, j, b); at_level(K, L, st[i].z, j + 1, c); at_level(K, L, st[i + 1].z, j + 1, d); int cut = seam > 0 ? (int)ceilf((b[2] > a[2] ? b[2] - a[2] : a[2] - b[2]) / seam - 0.3f) : 1; if (cut < 1) cut = 1;
        PAINT(L->ch[j], for (int e = 0; e < cut; e++) {
            float s = (float)e / (float)cut, t = (float)(e + 1) / (float)cut; P3 q[4], r[4]; for (int k = 0; k < 3; k++) { q[0][k] = a[k] + (b[k] - a[k]) * s; q[1][k] = a[k] + (b[k] - a[k]) * t; q[2][k] = d[k] + (c[k] - d[k]) * t; q[3][k] = d[k] + (c[k] - d[k]) * s; }
            quad(q[0], q[1], q[2], q[3], L->cell[j], 0, 0, 1, 1, L->rgb[j]); for (int k = 0; k < 4; k++) { memcpy(r[k], q[k], sizeof(P3)); r[k][0] = -r[k][0]; } quad(r[1], r[0], r[3], r[2], L->cell[j], 0, 0, 1, 1, L->rgb[j]);
        });
    }
    for (int j = 0; j + 1 < L->n; j++) { P3 a, b; at_level(K, L, -K->hl, j, a); at_level(K, L, -K->hl, j + 1, b); PAINT(L->ch[j], quad(a, (P3){ -a[0], a[1], a[2] }, (P3){ -b[0], b[1], b[2] }, b, L->cell[j], 0, 0, 1, 1, L->rgb[j])); }      /* its transom */
    for (int j = 0; j + 1 < L->n; j++) { P3 a, b; at_level(K, L, K->hl, j, a); at_level(K, L, K->hl, j + 1, b); PAINT(L->ch[j], quad((P3){ -a[0], a[1], a[2] }, a, b, (P3){ -b[0], b[1], b[2] }, L->cell[j], 0, 0, 1, 1, L->rgb[j])); }      /* and its stem */
    /* the pen line along its edges */
    FINE(for (int i = 0; i + 1 < m; i++) for (int e = 0; e < 2; e++) { int j = e ? L->n - 1 - (st[i].gap != 0) : 1; P3 a, b; at_level(K, L, st[i].z, j, a); at_level(K, L, st[i + 1].z, j, b); line(a[0], a[1], a[2], b[0], b[1], b[2], BLACK); line(-a[0], a[1], a[2], -b[0], b[1], b[2], BLACK); });
}
/* the deck inside its outline from z0 to z1, y high, in panels */
static void deck(const FleetKind *K, float z0, float z1, float y, float in, float pu, float pv, int cell, const float rgb[3]) {
    int n = (int)ceilf((z1 - z0) / pv); for (int i = 0; i < n; i++) {
        float a = z0 + (z1 - z0) * (float)i / (float)n, b = z0 + (z1 - z0) * (float)(i + 1) / (float)n, wa = bigo_fleet_beam(K, a) - in, wb = bigo_fleet_beam(K, b) - in; if (wa < 0.01f) wa = 0.01f; if (wb < 0.01f) wb = 0.01f; int m = (int)ceilf(2.0f * (wa > wb ? wa : wb) / pu - 0.2f); if (m < 1) m = 1;
        for (int k = 0; k < m; k++) { float s = -1.0f + 2.0f * (float)k / (float)m, t = -1.0f + 2.0f * (float)(k + 1) / (float)m; quad((P3){ wb * s, y, b }, (P3){ wb * t, y, b }, (P3){ wa * t, y, a }, (P3){ wa * s, y, a }, cell, 0, 1, 1, 0, rgb); }
    }
}
/* inside of a bulwark, and the cap on it */
static void bulwark(const FleetKind *K, const Loft *L, int n, float y, float thick, const float cap[3], int cch) {
    Station st[64]; int m = stations(K, L, n, st), j = L->n - 1;
    for (int i = 0; i + 1 < m; i++) { if (st[i].gap) continue; P3 a, b; at_level(K, L, st[i].z, j, a); at_level(K, L, st[i + 1].z, j, b); float ia = a[0] - thick > 0.02f ? a[0] - thick : 0.02f, ib = b[0] - thick > 0.02f ? b[0] - thick : 0.02f;
        for (int s = -1; s <= 1; s += 2) { float e = (float)s; P3 q[4] = { { e * ia, y, st[i].z }, { e * ib, y, st[i + 1].z }, { e * ib, b[1], b[2] }, { e * ia, a[1], a[2] } }, c[4] = { { e * a[0], a[1], a[2] }, { e * b[0], b[1], b[2] }, { e * ib, b[1], b[2] }, { e * ia, a[1], a[2] } };
            PAINT(2, if (s > 0) quad(q[0], q[1], q[2], q[3], SEA_WALL, 0, 0, 1, 1, ONE); else quad(q[1], q[0], q[3], q[2], SEA_WALL, 0, 0, 1, 1, ONE)); for (int k = 0; k < 4; k++) c[k][1] += 0.06f; PAINT(cch, if (s < 0) quad(c[0], c[1], c[2], c[3], SEA_PLAIN, 0, 0, 1, 1, cap); else quad(c[1], c[0], c[3], c[2], SEA_PLAIN, 0, 0, 1, 1, cap)); }
    }
    P3 a; at_level(K, L, -K->hl, j, a); PAINT(2, quad((P3){ a[0], y, a[2] + thick }, (P3){ -a[0], y, a[2] + thick }, (P3){ -a[0], a[1], a[2] + thick }, (P3){ a[0], a[1], a[2] + thick }, SEA_WALL, 0, 0, 1, 1, ONE)); PAINT(cch, quad((P3){ -a[0], a[1] + 0.06f, a[2] + thick }, (P3){ a[0], a[1] + 0.06f, a[2] + thick }, (P3){ a[0], a[1] + 0.06f, a[2] }, (P3){ -a[0], a[1] + 0.06f, a[2] }, SEA_PLAIN, 0, 0, 1, 1, cap));
}
/* a rail along a line: posts, and three wires */
static void rail(float ax, float ay, float az, float bx, float by, float bz, float high, const float rgb[3]) {
    FINE({ float l = sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay) + (bz - az) * (bz - az)); int n = (int)ceilf(l / 4.6f); if (n < 1) n = 1; for (int i = 0; i <= n; i++) { float t = (float)i / (float)n, x = ax + (bx - ax) * t, y = ay + (by - ay) * t, z = az + (bz - az) * t; rod(x, y, z, x, y + high, z, 0.09f, 3, rgb); }
        rod(ax, ay + high, az, bx, by + high, bz, 0.10f, 4, rgb); for (int k = 1; k < 3; k++) line(ax, ay + high * (float)k / 3.0f, az, bx, by + high * (float)k / 3.0f, bz, rgb); });
}
static void hull_rail(const FleetKind *K, float z0, float z1, float y, float high, int n, const float rgb[3]) {      /* along both its sides, but for the gap */
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < n; i++) { float a = z0 + (z1 - z0) * (float)i / (float)n, b = z0 + (z1 - z0) * (float)(i + 1) / (float)n; if (b > K->gate0 && a < K->gate1) { if (a < K->gate0 - 0.6f) b = K->gate0; else if (b > K->gate1 + 0.6f) a = K->gate1; else continue; } rail((float)s * (bigo_fleet_beam(K, a) - 0.25f), y, a, (float)s * (bigo_fleet_beam(K, b) - 0.25f), y, b, high, rgb); }
}
/* the slopes and landings of its parts, as stairs */
static void stairs(const FleetKind *K) {
    for (int i = 0; i < K->parts; i++) {
        const FleetPart *q = &K->part[i];
        if (q->what == 'x' || q->what == 'z') {
            int along = q->what == 'z'; float run = along ? q->z1 - q->z0 : q->x1 - q->x0, rise = q->y1 - q->y0; int n = (int)ceilf(fabsf(rise) / 0.95f);
            for (int k = 0; k < n; k++) { float t = (float)k / (float)n, t1 = (float)(k + 1) / (float)n, y = q->y0 + rise * (rise > 0 ? t1 : t) - 0.12f; if (along) FINE(slab(q->x0, q->x1, y - 0.14f, y, q->z0 + run * t, q->z0 + run * t1 + 0.12f, SEA_PLAIN, 0, STEEL)); else FINE(slab(q->x0 + run * t, q->x0 + run * t1 + 0.12f, y - 0.14f, y, q->z0, q->z1, SEA_PLAIN, 0, STEEL)); }
            for (int s = 0; s < 2; s++) { float w = along ? (s ? q->x1 : q->x0) : (s ? q->z1 : q->z0); P3 a, b, c, d; if (along) { a[0] = b[0] = c[0] = d[0] = w; a[2] = d[2] = q->z0; b[2] = c[2] = q->z1; } else { a[2] = b[2] = c[2] = d[2] = w; a[0] = d[0] = q->x0; b[0] = c[0] = q->x1; } a[1] = q->y0 - 0.9f; b[1] = q->y1 - 0.9f; c[1] = q->y1 + 0.05f; d[1] = q->y0 + 0.05f;
                quad(a, b, c, d, SEA_PLAIN, 0, 0, 1, 1, STEEL); quad(b, a, d, c, SEA_PLAIN, 0, 0, 1, 1, STEEL); if (along) rail(w, q->y0, q->z0, w, q->y1, q->z1, 3.0f, STEEL); else rail(q->x0, q->y0, w, q->x1, q->y1, w, 3.0f, STEEL); }
        } else if (q->what == 'b' && q->y1 - q->y0 < 1.65f && q->y1 > K->deck - 0.01f && q->y1 - K->deck < 60.0f && (q->y0 > K->deck + 1.0f || fabsf(q->y1 - K->deck) < 0.01f)) { slab(q->x0, q->x1, q->y0, q->y1, q->z0, q->z1, SEA_DECK, 9.0f, STEEL); }
        else if (q->what == 'b' && q->y1 < 4.0f && K->big) { slab(q->x0, q->x1, 0.7f, q->y1, q->z0, q->z1, SEA_DECK, 5.0f, STEEL); for (int s = 0; s < 4; s++) post(s & 1 ? q->x0 + 0.5f : q->x1 - 0.5f, s & 2 ? q->z0 + 0.6f : q->z1 - 0.6f, -1.2f, 0.8f, 0.45f, 0.45f, 6, BLACK); float o = q->x0 > 0 ? q->x1 - 0.1f : q->x0 + 0.1f; rail(o, q->y1, q->z0, o, q->y1, q->z1, 2.6f, STEEL); FINE(for (int e = -1; e <= 1; e += 2) rod(q->x0 > 0 ? q->x0 + 0.2f : q->x1 - 0.2f, q->y1, (q->z0 + q->z1) * 0.5f + 3.6f * (float)e, q->x0 > 0 ? K->hw : -K->hw, K->deck + 3.0f, (q->z0 + q->z1) * 0.5f + 3.6f * (float)e, 0.10f, 3, DARK)); }
    }
}
/* the step in the gap of its rail, both sides */
static void sills(const FleetKind *K) { for (int s = -1; s <= 1; s += 2) { float w = fminf(bigo_fleet_beam(K, K->gate0), bigo_fleet_beam(K, K->gate1)), a = (float)s * (w - 1.6f), b = (float)s * (w + 0.25f); box2(a < b ? a : b, a < b ? b : a, K->deck, K->deck + 0.5f, K->gate0 + 0.1f, K->gate1 - 0.1f, SEA_STRAKE, SEA_PLANK, 0, 0, WOOD, TEAK, 0); } }
/* a window: a pane let into a wall that looks along +z, -z, +x or -x (way 0..3), its middle at (a, y), at depth d */
static void pane(int way, float a, float y, float d, float w, float h) {
    GLOWS(2, { float o = 0.05f; if (way == 0) quad((P3){ a - w, y - h, d + o }, (P3){ a + w, y - h, d + o }, (P3){ a + w, y + h, d + o }, (P3){ a - w, y + h, d + o }, SEA_GLASS, 0, 0, 1, 1, GLASS); else if (way == 1) quad((P3){ a + w, y - h, d - o }, (P3){ a - w, y - h, d - o }, (P3){ a - w, y + h, d - o }, (P3){ a + w, y + h, d - o }, SEA_GLASS, 0, 0, 1, 1, GLASS);
        else if (way == 2) quad((P3){ d + o, y - h, a + w }, (P3){ d + o, y - h, a - w }, (P3){ d + o, y + h, a - w }, (P3){ d + o, y + h, a + w }, SEA_GLASS, 0, 0, 1, 1, GLASS); else quad((P3){ d - o, y - h, a - w }, (P3){ d - o, y - h, a + w }, (P3){ d - o, y + h, a + w }, (P3){ d - o, y + h, a - w }, SEA_GLASS, 0, 0, 1, 1, GLASS); });
}
static void panes(float x0, float x1, float z0, float z1, float y, float h, int across, int along) {      /* a row of them round a house */
    for (int i = 0; i < across; i++) { float w = (x1 - x0) / (float)across, a = x0 + w * ((float)i + 0.5f); pane(0, a, y, z1, w * 0.42f, h); pane(1, a, y, z0, w * 0.42f, h); }
    for (int i = 0; i < along; i++) { float w = (z1 - z0) / (float)along, a = z0 + w * ((float)i + 0.5f); pane(2, a, y, x1, w * 0.42f, h); pane(3, a, y, x0, w * 0.42f, h); }
}
static void lamp(float x, float y, float z, const float rgb[3]) { GLOWS(3, box(x - 0.22f, x + 0.22f, y - 0.22f, y + 0.22f, z - 0.22f, z + 0.22f, rgb)); }
static void ring(float x, float y, float z, int way, float r) {      /* a lifebuoy, on something that looks along x (0) or z (1) */
    FINE(for (int i = 0; i < 10; i++) { float a = 0.62832f * (float)i, b = 0.62832f * (float)(i + 1); const float *c = i % 5 < 3 ? ORANGE : WHITE; if (way) rod(x + cosf(a) * r, y + sinf(a) * r, z, x + cosf(b) * r, y + sinf(b) * r, z, r * 0.27f, 4, c); else rod(x, y + sinf(a) * r, z + cosf(a) * r, x, y + sinf(b) * r, z + cosf(b) * r, r * 0.27f, 4, c); });
}
static void tyre(float x, float y, float z, float r) { for (int i = 0; i < 8; i++) { float a = 0.7854f * (float)i, b = 0.7854f * (float)(i + 1); rod(x, y + sinf(a) * r, z + cosf(a) * r, x, y + sinf(b) * r, z + cosf(b) * r, r * 0.36f, 4, BLACK); } }

/* ---- the two long ones ----------------------------------------------------------------------------------------------------------------------------- */
/* an accommodation block: floors of eight units, a bridge on top with its windows open to the wind */
static void house(const FleetKind *K, float hw, float z0, float z1, float wz0, float wz1, float wing0, float wing1, float funnel) {
    float y0 = K->deck, top = y0; int floors = K->kind == BIGO_BOAT_TANKER ? 4 : 5; top += 8.0f * (float)floors;
    PAINT(2, for (int f = 0; f < floors; f++) {
        float y = y0 + 8.0f * (float)f; face((P3){ -hw, y, z1 }, XP, YP, 2 * hw, 8, 8, 0, f ? SEA_PORTS : SEA_WALL, ONE); face((P3){ hw, y, z0 }, XN, YP, 2 * hw, 8, 8, 0, SEA_WALL, ONE); face((P3){ hw, y, z1 }, ZN, YP, z1 - z0, 8, 8, 0, SEA_PORTS, ONE); face((P3){ -hw, y, z0 }, ZP, YP, z1 - z0, 8, 8, 0, SEA_PORTS, ONE);
        if (f) slab(-hw - 0.5f, hw + 0.5f, y - 0.25f, y + 0.15f, z0 + 0.02f, z1 + 0.6f, SEA_PLAIN, 0, C3(0.92f, 0.92f, 0.92f));
    });
    face((P3){ -hw, top, z1 }, XP, ZN, 2 * hw, z1 - z0, 9, 9, SEA_DECK, C3(0.34f, 0.42f, 0.36f)); /* and who is still up: here and there one of its windows is lit at night */
    GLOWS(2, for (int f = 1; f < floors; f++) for (int w = 0; w < 3; w++) {
        float len = w ? z1 - z0 : 2 * hw, y = y0 + 8.0f * (float)f + 4.48f; int n = (int)ceilf(len / 8.0f - 0.25f); float pw = len / (float)n;
        for (int i = 0; i < 2 * n; i++) { unsigned h = (unsigned)(f * 7 + w * 31 + i * 13 + K->kind) * 2654435761u; if ((h >> 20) % 100u > 46u) continue; float a = pw * ((float)(i / 2) + (i & 1 ? 0.73f : 0.27f)), r = pw * 0.074f; const P3 c = { w == 0 ? -hw + a : w == 1 ? hw + 0.05f : -hw - 0.05f, y, w == 0 ? z1 + 0.05f : w == 1 ? z1 - a : z0 + a }; float ex = w == 0 ? r : 0, ez = w == 0 ? 0 : w == 1 ? -r : r;
            quad((P3){ c[0] - ex, y - 1.0f, c[2] - ez }, (P3){ c[0] + ex, y - 1.0f, c[2] + ez }, (P3){ c[0] + ex, y + 1.0f, c[2] + ez }, (P3){ c[0] - ex, y + 1.0f, c[2] - ez }, SEA_PLAIN, 0, 0, 1, 1, C3(0.12f, 0.15f, 0.18f)); }
    });
    /* its doors, on the main deck and up the stair */
    for (int f = 0; f < floors; f++) { float x = f & 1 ? 6.0f : -6.0f, y = y0 + 8.0f * (float)f; quad((P3){ x + 1.6f, y, z0 - 0.05f }, (P3){ x - 1.6f, y, z0 - 0.05f }, (P3){ x - 1.6f, y + 6.8f, z0 - 0.05f }, (P3){ x + 1.6f, y + 6.8f, z0 - 0.05f }, SEA_VENT, 0, 0, 1, 1, C3(0.30f, 0.36f, 0.40f)); }
    /* the bridge */
    float w = 14.0f, y = top; for (int s = 0; s < 2; s++) { float a = s ? 8.2f : 0.0f, b = s ? 10.0f : 3.0f; PAINT(2, { box2(-w, w, y + a, y + b, wz1 - 0.5f, wz1 + 0.5f, SEA_WALL, SEA_PLAIN, 9, 0, ONE, ONE, WITH_B); for (int e = -1; e <= 1; e += 2) box2(e > 0 ? w - 1 : -w, e > 0 ? w : 1 - w, y + a, y + b, wz0, wz1 - 0.5f, SEA_WALL, SEA_PLAIN, 9, 0, ONE, ONE, WITH_B); }); }
    PAINT(2, for (int e = -1; e <= 1; e += 2) box2(e > 0 ? 3.0f : -w, e > 0 ? w : -3.0f, y, y + 10.0f, wz0, wz0 + 1.0f, SEA_WALL, SEA_PLAIN, 6, 0, ONE, ONE, 0));
    PAINT(2, { for (int i = 0; i <= 8; i++) box(-w + 3.5f * (float)i - 0.2f, -w + 3.5f * (float)i + 0.2f, y + 3.0f, y + 8.2f, wz1 - 0.3f, wz1 + 0.3f, ONE); for (int e = -1; e <= 1; e += 2) for (int i = 0; i < 5; i++) { float z = wz0 + (wz1 - wz0) * (float)i / 5.0f; box((float)e * (w - 0.5f) - 0.3f, (float)e * (w - 0.5f) + 0.3f, y + 3.0f, y + 8.2f, z, z + 0.5f, ONE); } });
    PAINT(2, box2(-w - 1, w + 1, y + 10, y + 11, wz0 - 0.5f, wz1 + 1.0f, SEA_PLAIN, SEA_DECK, 10, 0, C3(0.94f, 0.94f, 0.94f), C3(0.5f, 0.5f, 0.5f), WITH_B)); face((P3){ -w + 1, y + 0.04f, wz1 }, XP, ZN, 2 * w - 2, wz1 - wz0 - 1, 7, 7, SEA_PLANK, C3(0.40f, 0.30f, 0.22f));
    /* what they steer it with: a desk, a wheel, charts */
    box2(-5.5f, 5.5f, y, y + 2.9f, wz1 - 3.0f, wz1 - 1.6f, SEA_WALL, SEA_PLAIN, 4, 0, DARK, C3(0.16f, 0.18f, 0.2f), 0); GLOWS(1, for (int i = 0; i < 4; i++) { float x = -4.2f + 2.8f * (float)i; quad((P3){ x + 0.9f, y + 2.95f, wz1 - 2.9f }, (P3){ x - 0.9f, y + 2.95f, wz1 - 2.9f }, (P3){ x - 0.9f, y + 4.1f, wz1 - 1.9f }, (P3){ x + 0.9f, y + 4.1f, wz1 - 1.9f }, SEA_PLAIN, 0, 0, 1, 1, i & 1 ? C3(0.16f, 0.50f, 0.34f) : C3(0.14f, 0.36f, 0.52f)); });
    post(0, wz1 - 3.8f, y, y + 2.6f, 0.3f, 0.3f, 6, DARK); for (int i = 0; i < 8; i++) { float a = 0.7854f * (float)i, b = 0.7854f * (float)(i + 1); rod(cosf(a) * 1.1f, y + 3.1f + sinf(a) * 1.1f, wz1 - 4.1f, cosf(b) * 1.1f, y + 3.1f + sinf(b) * 1.1f, wz1 - 4.1f, 0.14f, 4, WOOD); if (i < 4) rod(-cosf(a) * 1.4f, y + 3.1f - sinf(a) * 1.4f, wz1 - 4.1f, cosf(a) * 1.4f, y + 3.1f + sinf(a) * 1.4f, wz1 - 4.1f, 0.08f, 3, WOOD); }
    box2(8.5f, 12.5f, y, y + 2.8f, wz0 + 2, wz0 + 8, SEA_STRAKE, SEA_PLAIN, 0, 0, WOOD, C3(0.86f, 0.82f, 0.68f), 0); box2(-12.5f, -9.0f, y, y + 1.8f, wz0 + 2, wz0 + 10, SEA_PLAIN, SEA_PLAIN, 0, 0, C3(0.34f, 0.12f, 0.10f), C3(0.40f, 0.14f, 0.12f), 0); GLOWS(3, slab(-6, 6, y + 9.7f, y + 9.9f, wz0 + 6, wz0 + 7, SEA_PLAIN, 0, C3(1.0f, 0.90f, 0.70f)));
    /* its wings, and their lamps */
    for (int e = -1; e <= 1; e += 2) { float a = hw * (float)e, b = K->hw * (float)e, x0 = a < b ? a : b, x1 = a < b ? b : a; PAINT(2, { box2(x0, x1, y - 1.5f, y, wing0, wing1, SEA_PLAIN, SEA_DECK, 7, 0, ONE, C3(0.5f, 0.5f, 0.5f), WITH_B); box2(b - 0.6f * (float)(e > 0), b + 0.6f * (float)(e < 0), y, y + 3, wing0, wing1, SEA_WALL, SEA_PLAIN, 0, 0, ONE, ONE, 0); box2(x0, x1, y, y + 3, wing1 - 0.6f, wing1, SEA_WALL, SEA_PLAIN, 0, 0, ONE, ONE, 0); box2(x0, x1, y, y + 3, wing0, wing0 + 0.6f, SEA_WALL, SEA_PLAIN, 0, 0, ONE, ONE, 0); });
        rod(a, y - 9.0f, (wing0 + wing1) * 0.5f, b * 0.97f, y - 1.4f, (wing0 + wing1) * 0.5f, 0.35f, 5, WHITE); lamp(b * 1.01f, y + 1.4f, wing1 - 1.4f, e < 0 ? C3(1.0f, 0.12f, 0.08f) : C3(0.10f, 1.0f, 0.30f)); ring(a + 0.12f * (float)e, y0 + 4.0f, z1 - 6.0f, 0, 1.0f); }
    PAINT(2, for (int e = -1; e <= 1; e += 2) box2(e > 0 ? w : -hw, e > 0 ? hw : -w, y, y + 3, z1 - 0.6f, z1, SEA_WALL, SEA_PLAIN, 0, 0, ONE, ONE, 0));
    /* on the bridge's roof: radar, a dome, whips */
    float m = (wz0 + wz1) * 0.5f, r = y + 11.0f; post(0, m, r, r + 13, 0.8f, 0.45f, 8, WHITE); box(-4.2f, 4.2f, r + 8.0f, r + 8.7f, m + 0.7f, m + 1.3f, WHITE); box(-2.6f, 2.6f, r + 11.0f, r + 11.5f, m - 1.3f, m - 0.8f, WHITE); slab(-1.6f, 1.6f, r + 7.3f, r + 7.5f, m - 1.6f, m + 1.6f, SEA_PLAIN, 0, STEEL); lamp(0, r + 13.4f, m, C3(1, 1, 0.9f)); post(-9, m - 4, r, r + 2, 0.5f, 0.5f, 6, STEEL); for (int i = 0; i < 4; i++) rod2((P3){ -9, r + 2 + 0.7f * (float)i, m - 4 }, (P3){ -9, r + 2.7f + 0.7f * (float)i, m - 4 }, i == 0 ? 0.9f : i == 3 ? 1.1f : 1.5f, i == 3 ? 0.2f : i == 2 ? 1.1f : 1.5f, 9, SEA_PLAIN, WHITE, i == 3); FINE({ rod(9, r, m - 5, 9, r + 12, m - 5, 0.08f, 3, DARK); rod(11, r, m - 5, 11, r + 9, m - 5, 0.08f, 3, DARK); });
    /* its funnel */
    float f0 = funnel < 0 ? funnel : funnel, fa = z0 + 0.01f, fb = z0 + 5.5f; for (int s = 0; s < 3; s++) { float a = s == 0 ? 0 : s == 1 ? 12.0f : 16.0f, b = s == 0 ? 12.0f : s == 1 ? 16.0f : 21.0f; PAINT(s == 1 ? 0 : 1, box2(f0, f0 + 10, top + a, top + b, fa, fb, SEA_PLATE, SEA_PLAIN, 10, 0, s == 1 ? C3(0.86f, 0.80f, 0.30f) : ONE, BLACK, s < 2 ? NO_T : 0)); } for (int i = 0; i < 3; i++) post(f0 + 2.4f + 2.6f * (float)i, fa + 2.7f, top + 21, top + 23.5f, 0.7f, 0.7f, 8, BLACK);
    /* the boat nobody wants to have to use: orange, nose down over the stern */
    { float bz = -K->hl + 4.0f; const float y1 = K->deck + 9.0f; for (int s = -1; s <= 1; s += 2) { rod((float)s * 2.4f, K->deck, bz + 1, (float)s * 2.4f, y1 - 3.0f, bz + 1, 0.3f, 5, STEEL); rod((float)s * 2.4f, K->deck, bz + 9, (float)s * 2.4f, y1 + 2.4f, bz + 9, 0.3f, 5, STEEL); rod((float)s * 2.2f, y1 - 4.6f, bz - 3, (float)s * 2.2f, y1 + 3.0f, bz + 11, 0.28f, 4, STEEL); }
      if (K->kind == BIGO_BOAT_BOXSHIP || K->kind == BIGO_BOAT_TANKER) { P3 a = { 0, y1 - 1.6f, bz - 3.5f }, b = { 0, y1 - 0.2f, bz - 0.5f }, c = { 0, y1 + 3.6f, bz + 7.0f }, d = { 0, y1 + 4.8f, bz + 9.6f }; rod2(a, b, 0.5f, 2.1f, 10, SEA_GEL, ORANGE, 0); rod2(b, c, 2.1f, 2.2f, 10, SEA_GEL, ORANGE, 0); rod2(d, c, 1.0f, 2.2f, 10, SEA_GEL, ORANGE, 0); box(-1.0f, 1.0f, y1 + 4.8f, y1 + 6.4f, bz + 5.0f, bz + 7.4f, ORANGE); } }
}
static void tanker(const FleetKind *K) {
    const Loft L = { 6, { -5, 0.0f, 4.4f, 4.8f, 9.9f, 15 }, { 0.94f, 1, 1, 1, 1, 1 }, { SEA_RED, SEA_RED, SEA_PLAIN, SEA_PLATE, SEA_PLATE }, { 0, 0, 0, 1, 1 }, { C3(0.52f, 0.16f, 0.12f), C3(0.56f, 0.18f, 0.13f), WHITE, ONE, ONE }, 0.42f, 9.0f, 7.0f, 0, 0, 0.35f, 0 };
    hull(K, &L, 26, 13.0f); deck(K, -K->hl, 125.0f, K->deck, 0, 13.5f, 13.5f, SEA_DECK, OXIDE); hull_rail(K, -K->hl + 0.4f, 125.0f, K->deck, K->rail, 34, WHITE); rail(-bigo_fleet_beam(K, -K->hl) + 0.3f, K->deck, -K->hl + 0.3f, bigo_fleet_beam(K, -K->hl) - 0.3f, K->deck, -K->hl + 0.3f, K->rail, WHITE);
    /* the forecastle */
    { const float y = 19.0f; for (int i = 0; i < 9; i++) for (int s = -1; s <= 1; s += 2) { float a = 125.0f + 39.6f * (float)i / 9.0f, b = 125.0f + 39.6f * (float)(i + 1) / 9.0f, wa = bigo_fleet_beam(K, a) * (float)s, wb = bigo_fleet_beam(K, b) * (float)s, up = i > 3 ? 3.0f : 0; PAINT(1, { float ga = 1.0f + 0.02f * (float)i / 9.0f, gb = 1.0f + 0.02f * (float)(i + 1) / 9.0f, oa = 0.4f * (float)i / 9.0f, ob = 0.4f * (float)(i + 1) / 9.0f; if (s > 0) quad((P3){ wb, 15, b }, (P3){ wa, 15, a }, (P3){ wa * ga, y + up, a + oa }, (P3){ wb * gb, y + up, b + ob }, SEA_PLATE, 0, 0, 1, 0.5f, ONE); else quad((P3){ wa, 15, a }, (P3){ wb, 15, b }, (P3){ wb * gb, y + up, b + ob }, (P3){ wa * ga, y + up, a + oa }, SEA_PLATE, 0, 0, 1, 0.5f, ONE); }); if (up > 0) { float ia = wa * 0.985f, ib = wb * 0.97f; if (s < 0) quad((P3){ ib, y, b }, (P3){ ia, y, a }, (P3){ ia, y + up, a }, (P3){ ib, y + up, b }, SEA_WALL, 0, 0, 1, 1, WHITE); else quad((P3){ ia, y, a }, (P3){ ib, y, b }, (P3){ ib, y + up, b }, (P3){ ia, y + up, a }, SEA_WALL, 0, 0, 1, 1, WHITE); } else rail(wa * 0.985f, y, a, wb * 0.985f, y, b, 3.0f, WHITE); }
      { float w = bigo_fleet_beam(K, 164.6f) * 1.02f; PAINT(1, quad((P3){ -w, 15, 164.6f }, (P3){ w, 15, 164.6f }, (P3){ w, y + 3, 165.0f }, (P3){ -w, y + 3, 165.0f }, SEA_PLATE, 0, 0, 1, 0.5f, ONE)); quad((P3){ w, y, 164.4f }, (P3){ -w, y, 164.4f }, (P3){ -w, y + 3, 164.6f }, (P3){ w, y + 3, 164.6f }, SEA_WALL, 0, 0, 1, 1, WHITE); }
      deck(K, 125.0f, 164.6f, y, 0, 13.5f, 10.0f, SEA_DECK, OXIDE); float w = bigo_fleet_beam(K, 125.0f); face((P3){ w, 15, 125 }, XN, YP, 2 * w, 4, 9, 0, SEA_WALL, WHITE); for (int s = -1; s <= 1; s += 2) { float x = 8.0f * (float)s; box2(x - 2.2f, x + 2.2f, y, y + 2.4f, 136, 141, SEA_VENT, SEA_PLAIN, 0, 0, C3(0.30f, 0.44f, 0.36f), C3(0.30f, 0.44f, 0.36f), 0); rod2((P3){ x - 3.4f, y + 1.8f, 143 }, (P3){ x + 3.4f, y + 1.8f, 143 }, 1.2f, 1.2f, 9, SEA_NET, DARK, 1); rod(x, y + 1.4f, 144, x * 1.15f, y + 0.3f, 157, 0.35f, 5, BLACK); }
      post(0, 133, y, y + 26, 0.9f, 0.45f, 8, WHITE); box(-3, 3, y + 19, y + 19.6f, 132.6f, 133.4f, WHITE); lamp(0, y + 26.4f, 133, C3(1, 1, 0.9f)); GLOWS(3, { box(-2.8f, -2.0f, y + 18.2f, y + 18.9f, 132.2f, 132.7f, C3(1.0f, 0.86f, 0.60f)); box(2.0f, 2.8f, y + 18.2f, y + 18.9f, 132.2f, 132.7f, C3(1.0f, 0.86f, 0.60f)); }); }
    house(K, 20.0f, -140, -108, -133.0f, -111.0f, -124, -112, 4.0f); stairs(K);
    /* the pipes, down the middle and across */
    static const float PC[5][3] = { { 0.62f, 0.62f, 0.60f }, { 0.70f, 0.56f, 0.16f }, { 0.58f, 0.60f, 0.60f }, { 0.30f, 0.44f, 0.52f }, { 0.62f, 0.30f, 0.20f } };
    for (int i = 0; i < 5; i++) { float x = -2.4f + 1.2f * (float)i, y = i & 1 ? 17.0f : 17.75f; rod2((P3){ x, y, -100 }, (P3){ x, y, 108 }, 0.46f, 0.46f, 7, SEA_PLAIN, PC[i], 1); }
    for (int i = 0; i < 18; i++) { float z = -98.0f + 12.0f * (float)i; box(-3, 3, 15, 16.5f, z - 0.25f, z + 0.25f, DARK); for (int k = 0; k < 5; k++) { float x = -2.4f + 1.2f * (float)k, y = k & 1 ? 17.0f : 17.75f; FINE(rod2((P3){ x, y, z - 0.2f }, (P3){ x, y, z + 0.2f }, 0.68f, 0.68f, 7, SEA_PLAIN, PC[k], 1)); } }
    for (int i = 0; i < 5; i++) { float z = -2.4f + 1.2f * (float)i, y = i & 1 ? 17.3f : 18.1f; rod2((P3){ -21.5f, y, z }, (P3){ 21.5f, y, z }, 0.48f, 0.48f, 7, SEA_PLAIN, PC[(i + 2) % 5], 1); for (int s = -1; s <= 1; s += 2) FINE({ float x = 18.5f * (float)s; rod2((P3){ x - 0.25f, y, z }, (P3){ x + 0.25f, y, z }, 0.85f, 0.85f, 8, SEA_PLAIN, RED, 1); rod(x - 2.4f * (float)s, y, z, x - 2.4f * (float)s, y + 1.5f, z, 0.10f, 4, DARK); rod2((P3){ x - 2.4f * (float)s, y + 1.45f, z }, (P3){ x - 2.4f * (float)s, y + 1.6f, z }, 0.62f, 0.62f, 8, SEA_PLAIN, RED, 1); }); }
    for (int s = -1; s <= 1; s += 2) { float x = 20.0f * (float)s; box2(x - 1.5f, x + 1.5f, 15, 15.7f, -3, 3, SEA_PLAIN, SEA_NET, 0, 0, DARK, DARK, 0); float c = 10.1f * (float)s; post(c, 0, 15, 40, 1.2f, 0.9f, 9, YELLOW); rod(c, 39, 0, c + 3.0f * (float)s, 41.5f, 34, 0.5f, 6, YELLOW); rod(c, 27, 0.6f, c + 1.5f * (float)s, 40.2f, 17, 0.4f, 6, STEEL); FINE({ rod(c + 3.0f * (float)s, 41.3f, 33.6f, c + 3.0f * (float)s, 24.0f, 33.6f, 0.07f, 3, BLACK); box(c + 3.0f * (float)s - 0.5f, c + 3.0f * (float)s + 0.5f, 22.6f, 24.0f, 33.1f, 34.1f, YELLOW); }); slab(c - 1.8f, c + 1.8f, 30.0f, 30.3f, -1.8f, 1.8f, SEA_PLAIN, 0, STEEL); }
    for (int i = 0; i < K->parts; i++) { const FleetPart *q = &K->part[i]; if (q->what != 'b' || fabsf(q->y1 - 17.8f) > 0.02f || q->y0 != 15.0f) continue; float x = (q->x0 + q->x1) * 0.5f, z = (q->z0 + q->z1) * 0.5f; post(x, z, 15, 17.0f, 2.0f, 2.0f, 12, OXIDE); post(x, z, 17.0f, 17.4f, 2.25f, 2.25f, 12, C3(0.30f, 0.44f, 0.36f)); FINE(for (int k = 0; k < 6; k++) { float a = 1.0472f * (float)k; rod(x + cosf(a) * 0.9f, 17.7f, z + sinf(a) * 0.9f, x + cosf(a + 1.0472f) * 0.9f, 17.7f, z + sinf(a + 1.0472f) * 0.9f, 0.09f, 3, RED); }); }
    for (int i = 0; i < 6; i++) for (int s = -1; s <= 1; s += 2) { float x = 18.5f * (float)s, z = -84.0f + 36.0f * (float)i; post(x, z, 15, 21, 0.28f, 0.28f, 6, STEEL); post(x, z, 21, 21.8f, 0.55f, 0.3f, 6, RED); }
    /* DANGER: NO SMOKING, as a colour: a yellow band along the house's foot, and the lamps over the deck */
    face((P3){ -20, 15.05f, -107.92f }, XP, YP, 40, 1.4f, 6, 0, SEA_HAZARD, YELLOW); GLOWS(3, for (int s = -1; s <= 1; s += 2) box(12.0f * (float)s - 0.8f, 12.0f * (float)s + 0.8f, 45.4f, 46.4f, -108.0f, -107.2f, C3(1.0f, 0.86f, 0.60f)));
}
static void boxship(const FleetKind *K) {
    const Loft L = { 6, { -5, 0.0f, 3.2f, 3.6f, 9.0f, 14 }, { 0.92f, 1, 1, 1, 1, 1 }, { SEA_RED, SEA_RED, SEA_PLAIN, SEA_PLATE, SEA_PLATE }, { 0, 0, 0, 1, 1 }, { C3(0.52f, 0.16f, 0.12f), C3(0.56f, 0.18f, 0.13f), WHITE, ONE, ONE }, 0.66f, 14.0f, 10.0f, 0, 0, 0.45f, 0 };
    hull(K, &L, 26, 13.0f); deck(K, -K->hl, 113.0f, K->deck, 0, 12.5f, 13.0f, SEA_DECK, C3(0.36f, 0.42f, 0.40f)); hull_rail(K, -K->hl + 0.4f, 113.0f, K->deck, K->rail, 30, WHITE); rail(-bigo_fleet_beam(K, -K->hl) + 0.3f, K->deck, -K->hl + 0.3f, bigo_fleet_beam(K, -K->hl) - 0.3f, K->deck, -K->hl + 0.3f, K->rail, WHITE);
    { const float y = 17.5f; for (int i = 0; i < 9; i++) for (int s = -1; s <= 1; s += 2) { float a = 113.0f + 31.6f * (float)i / 9.0f, b = 113.0f + 31.6f * (float)(i + 1) / 9.0f, wa = bigo_fleet_beam(K, a) * (float)s, wb = bigo_fleet_beam(K, b) * (float)s; PAINT(1, { float ga = 1.0f + 0.04f * (float)i / 9.0f, gb = 1.0f + 0.04f * (float)(i + 1) / 9.0f, oa = 0.5f * (float)i / 9.0f, ob = 0.5f * (float)(i + 1) / 9.0f; if (s > 0) quad((P3){ wb, 14, b }, (P3){ wa, 14, a }, (P3){ wa * ga, y + 3, a + oa }, (P3){ wb * gb, y + 3, b + ob }, SEA_PLATE, 0, 0, 1, 0.5f, ONE); else quad((P3){ wa, 14, a }, (P3){ wb, 14, b }, (P3){ wb * gb, y + 3, b + ob }, (P3){ wa * ga, y + 3, a + oa }, SEA_PLATE, 0, 0, 1, 0.5f, ONE); }); float ia = wa * 0.98f, ib = wb * 0.96f; if (s < 0) quad((P3){ ib, y, b }, (P3){ ia, y, a }, (P3){ ia, y + 3, a }, (P3){ ib, y + 3, b }, SEA_WALL, 0, 0, 1, 1, WHITE); else quad((P3){ ia, y, a }, (P3){ ib, y, b }, (P3){ ib, y + 3, b }, (P3){ ia, y + 3, a }, SEA_WALL, 0, 0, 1, 1, WHITE); }
      { float w = bigo_fleet_beam(K, 144.6f); PAINT(1, quad((P3){ -w, 14, 144.6f }, (P3){ w, 14, 144.6f }, (P3){ w * 1.04f, y + 3, 145.1f }, (P3){ -w * 1.04f, y + 3, 145.1f }, SEA_PLATE, 0, 0, 1, 0.5f, ONE)); }
      deck(K, 113.0f, 144.6f, y, 0, 12.5f, 9.0f, SEA_DECK, C3(0.36f, 0.42f, 0.40f)); float w = bigo_fleet_beam(K, 113.0f); face((P3){ w, 14, 113 }, XN, YP, 2 * w, 3.5f, 9, 0, SEA_WALL, WHITE); for (int s = -1; s <= 1; s += 2) { float x = 5.0f * (float)s; box2(x - 1.8f, x + 1.8f, y, y + 2.4f, 119, 124, SEA_VENT, SEA_PLAIN, 0, 0, C3(0.36f, 0.42f, 0.44f), DARK, 0); rod(x, y + 1.2f, 126, x * 1.1f, y + 0.3f, 136, 0.35f, 5, BLACK); } post(0, 117, y, y + 24, 0.8f, 0.4f, 8, WHITE); box(-2.6f, 2.6f, y + 17, y + 17.6f, 116.6f, 117.4f, WHITE); lamp(0, y + 24.4f, 117, C3(1, 1, 0.9f)); }
    house(K, 19.0f, -113, -87, -106.5f, -90.0f, -100, -89, -14.0f); stairs(K);
    /* the load, every box of it: where another stands against it nobody looks */
    float W = (float)fleet_stack_dm(3) * 0.1f, H = (float)fleet_stack_dm(4) * 0.1f, LZ = (float)fleet_stack_dm(1) * 0.1f, D = (float)fleet_stack_dm(2) * 0.1f, Z = (float)fleet_stack_dm(0) * 0.1f;
    for (int bay = 0; bay < 8; bay++) {
        float z = Z + D * (float)bay;
        for (int row = 0; row < 5; row++) for (int t = 0; t < fleet_stack(bay, row); t++) {
            unsigned h = (unsigned)(bay * 131 + row * 37 + t * 17) * 2654435761u; int k = (int)((h >> 20) % 10u); const float c[3] = { (float)fleet_box_pm(k, 0) * 0.001f, (float)fleet_box_pm(k, 1) * 0.001f, (float)fleet_box_pm(k, 2) * 0.001f }; float x = ((float)row - 2.5f) * W, y = K->deck + H * (float)t; int skip = (t + 1 < fleet_stack(bay, row) ? NO_T : 0) | (row > 0 && fleet_stack(bay, row - 1) > t ? NO_L : 0) | (row < 4 && fleet_stack(bay, row + 1) > t ? NO_R : 0) | NO_F | NO_A;
            box2(x + 0.06f, x + W - 0.06f, y + 0.06f, y + H - 0.04f, z, z + LZ, SEA_BOX, SEA_BOX, 0, 0, c, c, skip); face((P3){ x + 0.06f, y + 0.06f, z + LZ }, XP, YP, W - 0.12f, H - 0.10f, 0, 0, h & 0x10000u ? SEA_BOXEND : SEA_BOX, c); face((P3){ x + W - 0.06f, y + 0.06f, z }, XN, YP, W - 0.12f, H - 0.10f, 0, 0, SEA_BOXEND, c);
        }
        for (int s = 0; s < 6; s++) FINE({ float x = ((float)s - 2.5f) * W; rod(x, K->deck, z + LZ + 2.0f, x, K->deck + H * 2.0f, z + LZ + 2.0f, 0.18f, 4, STEEL); }); FINE(for (int e = 1; e < 3; e++) slab(-W * 2.5f, W * 2.5f, K->deck + H * (float)e - 0.2f, K->deck + H * (float)e, z + LZ + 1.3f, z + LZ + 2.7f, SEA_PLAIN, 0, STEEL));
    }
    GLOWS(3, for (int s = -1; s <= 1; s += 2) box(11.0f * (float)s - 0.8f, 11.0f * (float)s + 0.8f, 52.4f, 53.4f, -87.0f, -86.2f, C3(1.0f, 0.86f, 0.60f)));
}

/* ---- those one can own ---------------------------------------------------------------------------------------------------------------------------------- */
static void trawler(const FleetKind *K) {
    const Loft L = { 7, { -2.3f, -0.4f, 0.35f, 0.75f, 2.2f, 3.3f, 4.7f }, { 0.55f, 0.90f, 0.95f, 0.96f, 0.99f, 1, 1 }, { SEA_RED, SEA_RED, SEA_PLAIN, SEA_PLATE, SEA_PLATE, SEA_PLATE }, { 0, 0, 0, 1, 1, 1 }, { C3(0.48f, 0.15f, 0.11f), C3(0.48f, 0.15f, 0.11f), WHITE, ONE, ONE, ONE }, 0.62f, 3.4f, 1.6f, 3.4f, 0.4f, 0.12f, 1 };
    sills(K);
    hull(K, &L, 18, 0); bulwark(K, &L, 18, K->deck, 0.3f, WHITE, 0); deck(K, -K->hl + 0.2f, K->hl - 1.0f, K->deck, 0.05f, 6, 6, SEA_DECK, C3(0.30f, 0.40f, 0.42f));
    /* the wheelhouse */
    PAINT(2, { box2(-4, 4, 3.3f, 13, 5, 14, SEA_WALL, SEA_PLAIN, 0, 0, ONE, ONE, 0); box2(-4.7f, 4.7f, 13, 13.6f, 4.2f, 15.2f, SEA_PLAIN, SEA_DECK, 0, 0, ONE, C3(0.6f, 0.6f, 0.6f), WITH_B); }); PAINT(1, { face((P3){ -4.03f, 5.6f, 14.03f }, XP, YP, 8.06f, 1.0f, 0, 0, SEA_PLAIN, ONE); face((P3){ 4.03f, 5.6f, 14.03f }, ZN, YP, 9.06f, 1.0f, 0, 0, SEA_PLAIN, ONE); face((P3){ -4.03f, 5.6f, 4.97f }, ZP, YP, 9.06f, 1.0f, 0, 0, SEA_PLAIN, ONE); }); panes(-4, 4, 5, 14, 10.2f, 1.35f, 4, 3);
    quad((P3){ 1.5f, 3.4f, 4.93f }, (P3){ -1.5f, 3.4f, 4.93f }, (P3){ -1.5f, 9.4f, 4.93f }, (P3){ 1.5f, 9.4f, 4.93f }, SEA_VENT, 0, 0, 1, 1, C3(0.36f, 0.30f, 0.22f)); ring(-4.12f, 7.8f, 6.6f, 0, 0.7f); ring(4.12f, 7.8f, 6.6f, 0, 0.7f);
    post(0, 7.5f, 13.6f, 23, 0.34f, 0.2f, 7, WHITE); box(-1.9f, 1.9f, 17.4f, 17.8f, 7.9f, 8.3f, WHITE); box(-0.9f, 0.9f, 20.2f, 20.4f, 7.2f, 7.8f, STEEL); lamp(0, 23.3f, 7.5f, C3(1, 1, 0.9f)); lamp(0, 19.4f, 7.9f, C3(0.2f, 1.0f, 0.4f)); post(2.6f, 5.6f, 13.6f, 16.6f, 0.5f, 0.45f, 7, BLACK);
    /* the gantry over the stern, the drum with the net on it, its doors */
    for (int s = -1; s <= 1; s += 2) { float x = 5.5f * (float)s; box(x - 0.5f, x + 0.5f, 3.3f, 15, -19, -18, YELLOW); rod(x, 12.0f, -18.0f, x * 0.8f, 3.4f, -11.0f, 0.24f, 5, YELLOW); box2(x * 0.72f - 0.14f, x * 0.72f + 0.14f, 5.2f, 9.6f, -20.4f, -17.4f, SEA_STRAKE, SEA_PLAIN, 0, 0, C3(0.60f, 0.30f, 0.14f), WOOD, 0); FINE(rod(x * 0.72f, 9.6f, -19.0f, x * 0.72f, 14.3f, -18.5f, 0.05f, 3, BLACK)); }
    box(-6, 6, 14.2f, 15.2f, -19, -18, YELLOW); rod2((P3){ -3.4f, 5.0f, -13 }, (P3){ 3.4f, 5.0f, -13 }, 1.35f, 1.35f, 12, SEA_NET, C3(0.20f, 0.44f, 0.36f), 1); for (int s = -1; s <= 1; s += 2) { rod2((P3){ 3.4f * (float)s, 5.0f, -13 }, (P3){ 3.65f * (float)s, 5.0f, -13 }, 1.9f, 1.9f, 12, SEA_PLAIN, STEEL, 1); box(3.7f * (float)s - 0.12f, 3.7f * (float)s + 0.12f, 3.3f, 5.6f, -13.8f, -12.2f, DARK); }
    { P3 a = { -2.6f, 6.1f, -13.6f }, b = { 2.6f, 6.1f, -13.6f }, c = { 3.8f, 14.2f, -18.6f }, d = { -3.8f, 14.2f, -18.6f }; quad(a, b, c, d, SEA_NET, 0, 0, 1, 1, C3(0.20f, 0.44f, 0.36f)); quad(b, a, d, c, SEA_NET, 0, 0, 1, 1, C3(0.20f, 0.44f, 0.36f)); }
    box2(-2.5f, 2.5f, 3.3f, 4.7f, -6, 0, SEA_WALL, SEA_PLANK, 0, 0, C3(0.60f, 0.62f, 0.60f), TEAK, 0); static const float K3[4][3] = { { 0.16f, 0.36f, 0.62f }, { 0.80f, 0.34f, 0.10f }, { 0.16f, 0.36f, 0.62f }, { 0.86f, 0.80f, 0.30f } }; for (int i = 0; i < 4; i++) box(3.0f + 0.1f * (float)(i & 1), 5.0f + 0.1f * (float)(i & 1), 3.3f + 0.95f * (float)(i > 1), 4.2f + 0.95f * (float)(i > 1), -9.6f + 1.7f * (float)(i % 2), -8.1f + 1.7f * (float)(i % 2), K3[i]);
    /* its two long arms, folded up */
    for (int s = -1; s <= 1; s += 2) { float x = (float)s; rod2((P3){ 4.2f * x, 5.4f, 3.0f }, (P3){ 12.5f * x, 24.0f, 2.0f }, 0.26f, 0.16f, 6, SEA_PLAIN, YELLOW, 1); FINE({ rod(12.4f * x, 23.8f, 2.0f, 0.4f * x, 21.0f, 7.5f, 0.05f, 3, BLACK); rod(8.0f * x, 14.0f, 2.5f, 5.0f * x, 14.8f, -18.0f, 0.05f, 3, BLACK); }); for (int i = 0; i < 4; i++) tyre(x * (bigo_fleet_beam(K, -14.0f + 7.6f * (float)i) + 0.16f), 2.2f, -14.0f + 7.6f * (float)i, 0.75f); lamp(x * 4.8f, 12.2f, 13.6f, s < 0 ? C3(1.0f, 0.12f, 0.08f) : C3(0.10f, 1.0f, 0.30f)); }
    box2(-1.4f, 1.4f, 3.3f, 5.2f, 16.4f, 18.0f, SEA_VENT, SEA_PLAIN, 0, 0, C3(0.36f, 0.42f, 0.36f), DARK, 0); GLOWS(3, { box(-3.4f, -2.6f, 13.7f, 14.3f, 4.2f, 4.8f, C3(1.0f, 0.88f, 0.62f)); box(2.0f, 2.8f, 13.7f, 14.3f, 14.4f, 15.0f, C3(1.0f, 0.88f, 0.62f)); });
}
static void tug(const FleetKind *K) {
    const Loft L = { 7, { -2.4f, -0.3f, 0.5f, 0.9f, 2.0f, 2.9f, 4.1f }, { 0.60f, 0.92f, 0.96f, 0.97f, 1, 1, 1 }, { SEA_RED, SEA_RED, SEA_PLAIN, SEA_PLATE, SEA_PLATE, SEA_PLATE }, { 0, 0, 0, 1, 1, 1 }, { C3(0.48f, 0.15f, 0.11f), C3(0.48f, 0.15f, 0.11f), WHITE, ONE, ONE, ONE }, 0.45f, 2.2f, 2.0f, 2.8f, 0.3f, 0.20f, 1 };
    sills(K);
    hull(K, &L, 18, 0); bulwark(K, &L, 18, K->deck, 0.35f, BLACK, 0); deck(K, -K->hl + 0.2f, K->hl - 0.8f, K->deck, 0.05f, 6, 6, SEA_DECK, C3(0.46f, 0.24f, 0.18f));
    /* rubber: all the way round, and what is left of a rope as thick as a man on its nose */
    for (int i = 0; i < 18; i++) for (int s = -1; s <= 1; s += 2) { float a = -K->hl + 2.0f * K->hl * (float)i / 18.0f, b = -K->hl + 2.0f * K->hl * (float)(i + 1) / 18.0f, ua = 2.9f + 2.0f * ease(0.42f, 1, a / K->hl) * ease(0.42f, 1, a / K->hl), ub = 2.9f + 2.0f * ease(0.42f, 1, b / K->hl) * ease(0.42f, 1, b / K->hl); rod((float)s * (bigo_fleet_beam(K, a) + 0.1f), ua - 0.4f, a, (float)s * (bigo_fleet_beam(K, b) + 0.1f), ub - 0.4f, b, 0.5f, 6, BLACK); }
    for (int i = 0; i < 5; i++) { float a = -1.0f + 0.5f * (float)i; rod2((P3){ a * 2.6f, 4.0f - 0.8f * fabsf(a), K->hl + 0.7f - 1.6f * a * a }, (P3){ (a + 0.5f) * 2.6f, 4.0f - 0.8f * fabsf(a + 0.5f), K->hl + 0.7f - 1.6f * (a + 0.5f) * (a + 0.5f) }, 1.0f, 1.0f, 8, SEA_NET, C3(0.26f, 0.24f, 0.21f), 0); if (i == 3) break; }
    PAINT(2, { box2(-4.6f, 4.6f, 2.9f, 10, -2, 11, SEA_PORTS, SEA_DECK, 6.5f, 0, ONE, C3(0.5f, 0.5f, 0.5f), 0); box2(-3.6f, 3.6f, 10, 17.2f, 1, 9, SEA_WALL, SEA_PLAIN, 0, 0, ONE, ONE, 0); box2(-4.4f, 4.4f, 17.2f, 17.9f, 0.2f, 10.2f, SEA_PLAIN, SEA_DECK, 0, 0, ONE, C3(0.5f, 0.5f, 0.5f), WITH_B); }); panes(-3.6f, 3.6f, 1, 9, 14.5f, 1.6f, 4, 4); PAINT(1, { face((P3){ -3.63f, 11.0f, 9.03f }, XP, YP, 7.26f, 0.9f, 0, 0, SEA_PLAIN, ONE); face((P3){ 3.63f, 11.0f, 9.03f }, ZN, YP, 8.06f, 0.9f, 0, 0, SEA_PLAIN, ONE); face((P3){ -3.63f, 11.0f, 0.97f }, ZP, YP, 8.06f, 0.9f, 0, 0, SEA_PLAIN, ONE); });
    for (int s = -1; s <= 1; s += 2) { float x = (float)s; rail(4.5f * x, 10, 10.9f, 4.5f * x, 10, 0.2f, 2.4f, WHITE); PAINT(1, box2(2.9f * x - 0.9f, 2.9f * x + 0.9f, 10, 13.6f, -2, 0, SEA_PLATE, SEA_PLAIN, 0, 0, ONE, BLACK, 0)); PAINT(1, box2(2.9f * x - 0.9f, 2.9f * x + 0.9f, 14.6f, 16, -2, 0, SEA_PLATE, SEA_PLAIN, 0, 0, ONE, BLACK, 0)); box(2.9f * x - 0.92f, 2.9f * x + 0.92f, 13.6f, 14.6f, -2.02f, 0.02f, WHITE); post(2.9f * x, -1, 16, 17.0f, 0.4f, 0.4f, 7, BLACK); post(2.9f * x, 7.5f, 17.9f, 19.2f, 0.3f, 0.3f, 6, RED); rod(2.9f * x, 19.2f, 7.5f, 2.9f * x, 19.9f, 9.0f, 0.26f, 6, RED); for (int i = 0; i < 5; i++) tyre(x * (bigo_fleet_beam(K, -15.0f + 6.4f * (float)i) + 0.5f), 1.7f, -15.0f + 6.4f * (float)i, 0.85f); lamp(4.7f * x, 9.0f, 10.6f, s < 0 ? C3(1.0f, 0.12f, 0.08f) : C3(0.10f, 1.0f, 0.30f)); ring(4.72f * x, 6.6f, 1.0f, 0, 0.75f); }
    post(0, 4.4f, 17.9f, 26, 0.32f, 0.18f, 7, WHITE); box(-1.8f, 1.8f, 21.6f, 22.0f, 4.7f, 5.1f, WHITE); lamp(0, 26.3f, 4.4f, C3(1, 1, 0.9f)); lamp(0, 23.6f, 4.8f, C3(1, 1, 0.9f)); lamp(0, 24.6f, 4.8f, C3(1, 1, 0.9f));
    /* what it is for */
    for (int s = -1; s <= 1; s += 2) post(1.6f * (float)s, -9.6f, 2.9f, 5.2f, 0.42f, 0.42f, 8, DARK); rod(-2.4f, 4.7f, -9.6f, 2.4f, 4.7f, -9.6f, 0.26f, 6, DARK); rod2((P3){ -1.8f, 4.2f, -4.6f }, (P3){ 1.8f, 4.2f, -4.6f }, 0.85f, 0.85f, 10, SEA_NET, ROPE, 1); for (int s = -1; s <= 1; s += 2) rod2((P3){ 1.8f * (float)s, 4.2f, -4.6f }, (P3){ 2.0f * (float)s, 4.2f, -4.6f }, 1.25f, 1.25f, 10, SEA_PLAIN, C3(0.3f, 0.42f, 0.34f), 1); for (int i = 0; i < 9; i++) { float a = 0.7f * (float)i; rod(cosf(a) * 1.5f + 3.6f, 3.1f + 0.05f * (float)i, sinf(a) * 1.5f - 14.4f, cosf(a + 0.7f) * 1.5f + 3.6f, 3.15f + 0.05f * (float)i, sinf(a + 0.7f) * 1.5f - 14.4f, 0.28f, 5, ROPE); }
    GLOWS(3, { box(-0.5f, 0.5f, 18.0f, 18.8f, 0.4f, 1.0f, C3(1.0f, 0.88f, 0.62f)); });
}
static void schooner(const FleetKind *K) {
    const Loft L = { 7, { -2.6f, -0.5f, 0.45f, 0.75f, 2.2f, 3.4f, 4.6f }, { 0.34f, 0.84f, 0.92f, 0.93f, 0.98f, 1, 1 }, { SEA_RED, SEA_RED, SEA_PLAIN, SEA_STRAKE, SEA_STRAKE, SEA_STRAKE }, { 0, 0, 0, 1, 1, 1 }, { C3(0.20f, 0.34f, 0.26f), C3(0.20f, 0.34f, 0.26f), C3(0.86f, 0.74f, 0.36f), ONE, ONE, ONE }, 0.70f, 7.0f, 6.5f, 2.6f, 1.3f, 0.30f, 1 };
    sills(K);
    hull(K, &L, 22, 0); bulwark(K, &L, 22, K->deck, 0.28f, WOOD, 0); deck(K, -K->hl + 0.2f, K->hl - 1.5f, K->deck, 0.05f, 4.5f, 9, SEA_PLANK, TEAK);
    /* gold along her side, and scrolls at her head */
    for (int i = 0; i < 16; i++) for (int s = -1; s <= 1; s += 2) { P3 a, b; at_level(K, &L, -K->hl * 0.98f + K->hl * 1.94f * (float)i / 16.0f, 5, a); at_level(K, &L, -K->hl * 0.98f + K->hl * 1.94f * (float)(i + 1) / 16.0f, 5, b); FINE(rod((float)s * (a[0] + 0.04f), a[1], a[2], (float)s * (b[0] + 0.04f), b[1], b[2], 0.13f, 4, C3(0.86f, 0.68f, 0.26f))); }
    /* her houses, the skylight, the wheel */
    PAINT(2, { box2(-2.6f, 2.6f, 3.4f, 6.0f, -8, 2, SEA_PORTS, SEA_PLANK, 3.4f, 0, ONE, C3(0.8f, 0.62f, 0.42f), 0); box2(-2.2f, 2.2f, 3.4f, 5.4f, 7, 10.6f, SEA_PORTS, SEA_PLANK, 3.6f, 0, ONE, C3(0.8f, 0.62f, 0.42f), 0); }); slab(-2.85f, 2.85f, 6.0f, 6.22f, -8.25f, 2.25f, SEA_PLANK, 4, TEAK); slab(-2.45f, 2.45f, 5.4f, 5.62f, 6.8f, 10.8f, SEA_PLANK, 4, TEAK);
    box2(-1.4f, 1.4f, 3.4f, 4.5f, -18, -14, SEA_STRAKE, SEA_PLAIN, 0, 0, WOOD, WOOD, 0); GLOWS(2, for (int s = -1; s <= 1; s += 2) quad((P3){ 0, 5.1f, s > 0 ? -17.8f : -14.2f }, (P3){ 0, 5.1f, s > 0 ? -14.2f : -17.8f }, (P3){ 1.4f * (float)s, 4.52f, s > 0 ? -14.2f : -17.8f }, (P3){ 1.4f * (float)s, 4.52f, s > 0 ? -17.8f : -14.2f }, SEA_GLASS, 0, 0, 1, 1, GLASS));
    box2(-0.5f, 0.5f, 3.4f, 5.4f, -23.4f, -22.8f, SEA_STRAKE, SEA_PLAIN, 0, 0, WOOD, WOOD, 0); for (int i = 0; i < 10; i++) { float a = 0.62832f * (float)i, b = 0.62832f * (float)(i + 1); rod(cosf(a) * 1.25f, 6.0f + sinf(a) * 1.25f, -23.7f, cosf(b) * 1.25f, 6.0f + sinf(b) * 1.25f, -23.7f, 0.11f, 4, WOOD); if (i < 5) rod(-cosf(a) * 1.65f, 6.0f - sinf(a) * 1.65f, -23.7f, cosf(a) * 1.65f, 6.0f + sinf(a) * 1.65f, -23.7f, 0.06f, 4, C3(0.70f, 0.54f, 0.24f)); }
    post(0, 14.6f, 3.4f, 4.6f, 0.9f, 0.8f, 9, WOOD); for (int s = -1; s <= 1; s += 2) { box2(2.4f * (float)s - 0.7f, 2.4f * (float)s + 0.7f, 3.4f, 4.4f, -12.6f, -10.4f, SEA_STRAKE, SEA_PLANK, 0, 0, C3(0.86f, 0.84f, 0.78f), TEAK, 0); ring(2.75f * (float)s, 5.2f, 3.0f, 1, 0.55f); lamp((float)s * 6.8f, 5.6f, 11.8f, s < 0 ? C3(1.0f, 0.12f, 0.08f) : C3(0.10f, 1.0f, 0.30f)); }
    /* her sticks */
    rod2((P3){ 0, 5.4f, 26.0f }, (P3){ 0, 9.4f, 46.0f }, 0.55f, 0.26f, 8, SEA_PLAIN, C3(0.58f, 0.36f, 0.18f), 1);
    static const float MZ[2] = { FLEET_FOREMAST, FLEET_MAINMAST }; for (int m = 0; m < 2; m++) { float z = MZ[m], top = m ? 50.0f : 47.0f, hx = m ? 37.0f : 34.5f; post(0, z, 3.4f, hx + 1.5f, 0.58f, 0.42f, 10, C3(0.62f, 0.40f, 0.21f)); post(0, z + 0.7f, hx - 1.5f, top, 0.34f, 0.18f, 8, C3(0.62f, 0.40f, 0.21f)); box(-1.6f, 1.6f, hx - 0.3f, hx, z - 0.8f, z + 1.4f, WOOD); lamp(0, top + 0.3f, z + 0.7f, C3(1, 1, 0.9f));
        for (int s = -1; s <= 1; s += 2) { float x = (float)s, b = bigo_fleet_beam(K, z) * x; for (int k = 0; k < 3; k++) { line(b, 4.7f, z - 1.6f - 1.5f * (float)k, 0.3f * x, hx, z, BLACK); FINE(rod(b, 4.6f, z - 1.6f - 1.5f * (float)k, b * 0.985f, 5.5f, z - 1.6f - 1.5f * (float)k, 0.17f, 4, DARK)); } for (int k = 1; k < 17; k++) { float t = (float)k / 19.0f; line(b + (0.3f * x - b) * t, 4.7f + (hx - 4.7f) * t, z - 1.6f + 1.6f * t, b + (0.3f * x - b) * t, 4.7f + (hx - 4.7f) * t, z - 4.6f + 4.6f * t, BLACK); } line(b * 0.96f, 4.7f, z - 7.0f, 0.1f * x, top - 1.0f, z + 0.7f, BLACK); line(1.6f * x, hx, z, 0, top - 2.0f, z + 0.7f, BLACK); } }
    line(0, 9.4f, 45.8f, 0, 46.0f, 13.1f, BLACK); line(0, 8.4f, 41.0f, 0, 34.5f, 12.8f, BLACK); line(0, 46.5f, 13.1f, 0, 49.5f, -8.5f, BLACK); line(0, 34.6f, 12.4f, 0, 36.8f, -9.0f, BLACK); line(0, 9.3f, 45.6f, 0, 0.8f, 27.5f, BLACK);
    FINE(for (int i = 0; i < 6; i++) { float a = 1.0472f * (float)i; rod(cosf(a) * 0.9f - 3.4f, 3.55f + 0.06f * (float)i, sinf(a) * 0.9f - 27.0f, cosf(a + 1.05f) * 0.9f - 3.4f, 3.6f + 0.06f * (float)i, sinf(a + 1.05f) * 0.9f - 27.0f, 0.2f, 5, ROPE); });
}
/* one of her two big sails, hung on a mast at the origin (y as hers), its boom aft along -z; full to its left (-x) */
static void sail(int main_) {
    float boom = main_ ? 20.0f : 17.0f, foot = 7.4f, luff = main_ ? 34.5f : 32.0f, peak = main_ ? 43.0f : 40.0f, gaff = main_ ? 15.5f : 13.5f, belly = main_ ? 3.4f : 2.9f; enum { N = 7 }; P3 g[N + 1][N + 1];
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) {
        float u = (float)i / N, v = (float)j / N, y0 = foot + 0.6f * u, z0 = -0.7f - (boom - 1.2f) * u, y1 = luff + (peak - luff) * u, z1 = -0.7f - gaff * u, w = 4.0f * u * (1 - u) * (0.35f + 0.65f * sinf(v * 3.0f + 0.1f)); if (w < 0) w = 0;
        g[j][i][0] = -belly * w * (1.0f - 0.25f * u); g[j][i][1] = y0 + (y1 - y0) * v; g[j][i][2] = z0 + (z1 - z0) * v;
    }
    GLOWS(4, for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { float a = (float)i / N, b = (float)(i + 1) / N, c = (float)j / N, d = (float)(j + 1) / N; quad(g[j][i], g[j][i + 1], g[j + 1][i + 1], g[j + 1][i], SEA_SAIL, a, c, b, d, CANVAS); });
    rod2((P3){ 0, foot - 0.5f, -0.5f }, (P3){ 0, foot + 0.1f, -boom }, 0.34f, 0.24f, 7, SEA_PLAIN, C3(0.62f, 0.40f, 0.21f), 1); rod2((P3){ 0, luff + 0.3f, -0.4f }, (P3){ 0, peak + 0.6f, -0.7f - gaff - 0.8f }, 0.28f, 0.2f, 7, SEA_PLAIN, C3(0.62f, 0.40f, 0.21f), 1); line(0, peak + 0.5f, -gaff, 0, main_ ? 49.0f : 46.0f, 0.6f, BLACK); line(0, foot, -boom + 1.0f, 0, main_ ? 48.0f : 45.0f, 0.5f, BLACK);
    FINE(for (int j = 1; j < 9; j++) { float y = foot + (luff - foot) * (float)j / 9.0f; rod(0.62f, y, 0, 0, y - 0.1f, -0.75f, 0.06f, 3, WOOD); rod(-0.62f, y, 0, 0, y - 0.1f, -0.75f, 0.06f, 3, WOOD); });
}
static void jib(void) {      /* and the two in front, between the bowsprit and the foremast */
    static const float J[2][3][3] = { { { 0, 10.6f, 45.0f }, { 0, 43.0f, 15.0f }, { 0, 8.6f, 26.0f } }, { { 0, 9.6f, 40.0f }, { 0, 31.0f, 15.4f }, { 0, 8.0f, 16.6f } } }; enum { N = 6 };
    GLOWS(4, for (int q = 0; q < 2; q++) for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { P3 p[4]; float uv[4][2]; for (int k = 0; k < 4; k++) { float v = (float)(j + (k >= 2)) / N, u = (float)(i + (k == 1 || k == 2)) / N, w = 4.0f * u * (1 - u) * sinf(v * 2.6f + 0.25f) * (1.0f - v * 0.6f); for (int e = 0; e < 3; e++) { float a = J[q][0][e] + (J[q][1][e] - J[q][0][e]) * v, b = J[q][2][e] + (J[q][1][e] - J[q][2][e]) * v; p[k][e] = a + (b - a) * u; } p[k][0] -= w * (q ? 2.0f : 2.8f); uv[k][0] = u; uv[k][1] = v; } quad(p[0], p[1], p[2], p[3], SEA_SAIL, uv[0][0], uv[0][1], uv[2][0], uv[2][1], CANVAS); });
    for (int q = 0; q < 2; q++) line(J[q][2][0], J[q][2][1], J[q][2][2], 4.4f, 4.9f, q ? 9.0f : 14.0f, BLACK);
}
static void booms(void) {      /* her sails down: rolled up on their booms */
    for (int m = 0; m < 2; m++) { float z = m ? FLEET_MAINMAST : FLEET_FOREMAST, b = m ? 20.0f : 17.0f; rod2((P3){ 0, 6.9f, z - 0.5f }, (P3){ 0, 7.4f, z - b }, 0.34f, 0.24f, 7, SEA_PLAIN, C3(0.62f, 0.40f, 0.21f), 1); for (int i = 0; i < 7; i++) { float a = (float)i / 7.0f, c = (float)(i + 1) / 7.0f, r0 = 0.95f - 0.35f * a + 0.12f * (float)(i & 1), r1 = 0.95f - 0.35f * c + 0.12f * (float)((i + 1) & 1); rod2((P3){ 0, 8.0f + 0.5f * a, z - 1.0f - (b - 2.5f) * a }, (P3){ 0, 8.0f + 0.5f * c, z - 1.0f - (b - 2.5f) * c }, r0, r1, 8, SEA_SAIL, CANVAS, i == 6); } line(0, 7.4f, z - b + 1, 0, m ? 48.0f : 45.0f, z + 0.5f, BLACK); }
    rod2((P3){ 0, 9.0f, 40.0f }, (P3){ 0, 7.0f, 27.0f }, 0.5f, 0.7f, 7, SEA_SAIL, CANVAS, 1);
}
static void inside(const FleetKind *K, const Loft *L, float z0, float z1, float floor_, float in, const float rgb[3], const float fl[3], int cell) {      /* a cockpit let into a hull: its walls and its floor */
    enum { N = 6 }; int j = L->n - 1; for (int i = 0; i < N; i++) { float a = z0 + (z1 - z0) * (float)i / N, b = z0 + (z1 - z0) * (float)(i + 1) / N; P3 p, q; at_level(K, L, a, j, p); at_level(K, L, b, j, q); float wa = p[0] - in, wb = q[0] - in;
        for (int s = -1; s <= 1; s += 2) { float e = (float)s; if (s > 0) quad((P3){ wa, floor_, a }, (P3){ wb, floor_, b }, (P3){ wb, q[1], b }, (P3){ wa, p[1], a }, SEA_GEL, 0, 0, 1, 1, rgb); else quad((P3){ -wb, floor_, b }, (P3){ -wa, floor_, a }, (P3){ -wa, p[1], a }, (P3){ -wb, q[1], b }, SEA_GEL, 0, 0, 1, 1, rgb); PAINT(2, if (s < 0) quad((P3){ e * p[0], p[1], a }, (P3){ e * q[0], q[1], b }, (P3){ e * wb, q[1], b }, (P3){ e * wa, p[1], a }, SEA_PLAIN, 0, 0, 1, 1, ONE); else quad((P3){ q[0], q[1], b }, (P3){ p[0], p[1], a }, (P3){ wa, p[1], a }, (P3){ wb, q[1], b }, SEA_PLAIN, 0, 0, 1, 1, ONE)); }
        quad((P3){ -wb, floor_, b }, (P3){ wb, floor_, b }, (P3){ wa, floor_, a }, (P3){ -wa, floor_, a }, cell, 0, 0, 1, 1, fl); }
    P3 p, q; at_level(K, L, z0, j, p); at_level(K, L, z1, j, q); quad((P3){ -p[0] + in, floor_, z0 }, (P3){ p[0] - in, floor_, z0 }, (P3){ p[0] - in, p[1], z0 }, (P3){ -p[0] + in, p[1], z0 }, SEA_GEL, 0, 0, 1, 1, rgb); quad((P3){ q[0] - in, floor_, z1 }, (P3){ -q[0] + in, floor_, z1 }, (P3){ -q[0] + in, q[1], z1 }, (P3){ q[0] - in, q[1], z1 }, SEA_GEL, 0, 0, 1, 1, rgb);
}
static void foredeck(const FleetKind *K, const Loft *L, float z0, float z1, float crown, int cell, const float rgb[3], int ch) {
    enum { N = 7 }; int j = L->n - 1; PAINT(ch, for (int i = 0; i < N; i++) { float a = z0 + (z1 - z0) * (float)i / N, b = z0 + (z1 - z0) * (float)(i + 1) / N; P3 p, q; at_level(K, L, a, j, p); at_level(K, L, b, j, q); for (int k = 0; k < 4; k++) { float s = -1.0f + 0.5f * (float)k, t = s + 0.5f, cs = crown * (1 - s * s), ct = crown * (1 - t * t); quad((P3){ s * q[0], q[1] + cs * q[0] / K->hw, q[2] }, (P3){ t * q[0], q[1] + ct * q[0] / K->hw, q[2] }, (P3){ t * p[0], p[1] + ct * p[0] / K->hw, p[2] }, (P3){ s * p[0], p[1] + cs * p[0] / K->hw, p[2] }, cell, 0, 0, 1, 1, rgb); } });
}
static void outboard(float x, float y, float z, int ch) { box2(x - 0.62f, x + 0.62f, y + 1.2f, y + 3.1f, z - 1.5f, z + 0.3f, SEA_GEL, SEA_PLAIN, 0, 0, C3(0.13f, 0.14f, 0.16f), C3(0.13f, 0.14f, 0.16f), 0); PAINT(ch, box(x - 0.65f, x + 0.65f, y + 2.0f, y + 2.35f, z - 1.55f, z + 0.35f, ONE)); box(x - 0.22f, x + 0.22f, y - 1.6f, y + 1.2f, z - 0.9f, z - 0.2f, C3(0.18f, 0.19f, 0.21f)); box(x - 0.5f, x + 0.5f, y - 0.3f, y - 0.15f, z - 1.3f, z, C3(0.18f, 0.19f, 0.21f)); }
static void speedboat(const FleetKind *K) {
    const Loft L = { 5, { -1.2f, -0.15f, 0.9f, 1.25f, 2.6f }, { 0.06f, 0.74f, 0.90f, 0.93f, 1 }, { SEA_GEL, SEA_GEL, SEA_GEL, SEA_GEL }, { 2, 2, 2, 1 }, { ONE, ONE, C3(0.35f, 0.35f, 0.35f), ONE }, 0.60f, 3.6f, 0.6f, 0.9f, 0, 0.05f, 0 };
    hull(K, &L, 16, 0); foredeck(K, &L, 1.4f, K->hl * 0.995f, 0.55f, SEA_GEL, ONE, 2); foredeck(K, &L, -K->hl, -8.6f, 0.30f, SEA_GEL, ONE, 2); inside(K, &L, -8.6f, 1.4f, 0.75f, 0.42f, C3(0.86f, 0.80f, 0.68f), TEAK, SEA_PLANK);
    /* a stripe of her own paint down the foredeck, two seats, a bench, the screen */
    for (int s = -1; s <= 1; s += 2) { float e = (float)s; P3 a, b; at_level(K, &L, 1.6f, 4, a); at_level(K, &L, 11.4f, 4, b); PAINT(1, quad((P3){ 0.9f * e + 0.38f, b[1] + 0.30f, 10.6f }, (P3){ 0.9f * e + 0.10f, b[1] + 0.30f, 10.6f }, (P3){ 0.9f * e - 0.38f, a[1] + 0.60f, 1.6f }, (P3){ 0.9f * e + 0.38f, a[1] + 0.60f, 1.6f }, SEA_PLAIN, 0, 0, 1, 1, ONE)); float x = 1.35f * e; box2(x - 0.85f, x + 0.85f, 0.75f, 1.75f, -2.6f, -1.0f, SEA_GEL, SEA_GEL, 0, 0, C3(0.88f, 0.84f, 0.74f), C3(0.88f, 0.84f, 0.74f), 0); box2(x - 0.85f, x + 0.85f, 1.75f, 3.5f, -2.9f, -2.4f, SEA_GEL, SEA_GEL, 0, 0, C3(0.88f, 0.84f, 0.74f), C3(0.88f, 0.84f, 0.74f), 0); outboard(1.0f * e, 1.0f, -K->hl - 0.1f, 1); FINE(rod(e * 1.9f, 2.95f, 3.0f, e * 0.9f, 3.35f, 10.2f, 0.06f, 4, STEEL)); lamp(e * 0.5f, 3.3f, 11.4f, s < 0 ? C3(1.0f, 0.12f, 0.08f) : C3(0.10f, 1.0f, 0.30f)); }
    box2(-2.4f, 2.4f, 0.75f, 1.9f, -8.4f, -6.8f, SEA_GEL, SEA_GEL, 0, 0, C3(0.88f, 0.84f, 0.74f), C3(0.88f, 0.84f, 0.74f), 0); box(-2.6f, 2.6f, 0.75f, 2.7f, 0.5f, 1.4f, C3(0.18f, 0.18f, 0.20f)); for (int i = 0; i < 4; i++) { float x = -2.4f + 1.2f * (float)i; quad((P3){ x + 1.15f, 2.9f, 1.6f }, (P3){ x + 0.02f, 2.9f, 1.6f }, (P3){ x + 0.05f, 4.1f, 0.5f }, (P3){ x + 1.12f, 4.1f, 0.5f }, SEA_GLASS, 0, 0, 1, 1, GLASS); quad((P3){ x + 0.02f, 2.9f, 1.62f }, (P3){ x + 1.15f, 2.9f, 1.62f }, (P3){ x + 1.12f, 4.1f, 0.52f }, (P3){ x + 0.05f, 4.1f, 0.52f }, SEA_GLASS, 0, 0, 1, 1, GLASS); } rod(-2.35f, 4.12f, 0.5f, 2.35f, 4.12f, 0.5f, 0.06f, 4, STEEL);
    for (int i = 0; i < 8; i++) { float a = 0.7854f * (float)i, b = 0.7854f * (float)(i + 1); FINE(rod(cosf(a) * 0.5f, 2.7f + sinf(a) * 0.45f, 0.2f, cosf(b) * 0.5f, 2.7f + sinf(b) * 0.45f, 0.2f, 0.06f, 3, BLACK)); } box2(-1.9f, 1.9f, 2.7f, 3.0f, -11.6f, -9.0f, SEA_VENT, SEA_VENT, 0, 0, DARK, DARK, 0);
}
static void patrol(const FleetKind *K) {
    const Loft L = { 6, { -1.4f, -0.2f, 0.7f, 1.05f, 2.0f, 2.8f }, { 0.08f, 0.76f, 0.92f, 0.95f, 1, 0.98f }, { SEA_PLATE, SEA_PLATE, SEA_PLAIN, SEA_PLATE, SEA_PLATE }, { 0, 0, 0, 0, 0 }, { C3(0.12f, 0.12f, 0.13f), C3(0.12f, 0.12f, 0.13f), C3(0.55f, 0.55f, 0.56f), C3(0.17f, 0.175f, 0.19f), C3(0.17f, 0.175f, 0.19f) }, 0.55f, 3.0f, 0.4f, 1.0f, 0, 0.05f, 0 }; static const float D[3] = { 0.24f, 0.25f, 0.27f };
    hull(K, &L, 16, 0); foredeck(K, &L, 4.4f, K->hl * 0.995f, 0.35f, SEA_DECK, D, 0); inside(K, &L, -K->hl + 0.6f, 4.4f, 1.3f, 0.4f, D, C3(0.30f, 0.31f, 0.32f), SEA_DECK); quad((P3){ -3.4f, 2.8f, -K->hl + 0.6f }, (P3){ 3.4f, 2.8f, -K->hl + 0.6f }, (P3){ 3.4f, 2.8f, -K->hl }, (P3){ -3.4f, 2.8f, -K->hl }, SEA_PLAIN, 0, 0, 1, 1, D);
    /* inflated all the way round, like something that means to come alongside */
    for (int i = 0; i < 12; i++) for (int s = -1; s <= 1; s += 2) { P3 a, b; at_level(K, &L, -K->hl + 2 * K->hl * (float)i / 12.0f, 5, a); at_level(K, &L, -K->hl + 2 * K->hl * (float)(i + 1) / 12.0f, 5, b); rod((float)s * a[0], a[1] - 0.25f, a[2], (float)s * b[0], b[1] - 0.25f, b[2], 0.55f, 7, C3(0.13f, 0.13f, 0.14f)); }
    box2(-2.0f, 2.0f, 1.3f, 5.0f, 2.2f, 4.2f, SEA_WALL, SEA_PLAIN, 0, 0, D, D, 0); quad((P3){ 2.0f, 5.0f, 4.0f }, (P3){ -2.0f, 5.0f, 4.0f }, (P3){ -1.8f, 7.4f, 2.6f }, (P3){ 1.8f, 7.4f, 2.6f }, SEA_GLASS, 0, 0, 1, 1, C3(0.26f, 0.32f, 0.36f)); quad((P3){ -2.0f, 5.0f, 4.03f }, (P3){ 2.0f, 5.0f, 4.03f }, (P3){ 1.8f, 7.4f, 2.63f }, (P3){ -1.8f, 7.4f, 2.63f }, SEA_GLASS, 0, 0, 1, 1, C3(0.26f, 0.32f, 0.36f));
    for (int s = -1; s <= 1; s += 2) { float e = (float)s; rod(3.4f * e, 2.8f, -4.0f, 2.9f * e, 9.6f, -5.2f, 0.22f, 5, D); box2(1.0f * e - 0.8f, 1.0f * e + 0.8f, 1.3f, 2.8f, -7.6f, -6.0f, SEA_GEL, SEA_GEL, 0, 0, BLACK, BLACK, 0); outboard(1.3f * e, 1.2f, -K->hl - 0.2f, 0); lamp(3.0f * e, 9.0f, -4.8f, s < 0 ? C3(1.0f, 0.12f, 0.08f) : C3(0.10f, 1.0f, 0.30f)); } box(-3.1f, 3.1f, 9.4f, 9.9f, -5.6f, -4.8f, D); box(-1.3f, 1.3f, 10.3f, 10.7f, -5.4f, -5.0f, WHITE); post(0, -5.2f, 9.9f, 10.3f, 0.2f, 0.2f, 5, D); GLOWS(3, box(1.4f, 2.4f, 9.9f, 10.8f, -5.2f, -4.6f, C3(1.0f, 0.96f, 0.84f)));
    /* its gun */
    post(0, 6.6f, 2.9f, 5.6f, 0.3f, 0.22f, 7, BLACK); box(-0.35f, 0.35f, 5.6f, 6.4f, 5.4f, 7.8f, C3(0.12f, 0.12f, 0.13f)); rod2((P3){ 0, 6.05f, 7.8f }, (P3){ 0, 6.15f, 11.0f }, 0.13f, 0.11f, 6, SEA_PLAIN, C3(0.10f, 0.10f, 0.11f), 1); box(0.35f, 0.95f, 5.4f, 6.3f, 6.0f, 7.0f, C3(0.24f, 0.26f, 0.18f)); quad((P3){ -1.1f, 4.9f, 7.6f }, (P3){ 1.1f, 4.9f, 7.6f }, (P3){ 0.9f, 7.2f, 7.4f }, (P3){ -0.9f, 7.2f, 7.4f }, SEA_WALL, 0, 0, 1, 1, D); quad((P3){ 1.1f, 4.9f, 7.55f }, (P3){ -1.1f, 4.9f, 7.55f }, (P3){ -0.9f, 7.2f, 7.35f }, (P3){ 0.9f, 7.2f, 7.35f }, SEA_WALL, 0, 0, 1, 1, D);
}
static void jetski(const FleetKind *K) {
    const Loft L = { 5, { -0.62f, -0.10f, 0.42f, 0.62f, 1.30f }, { 0.10f, 0.72f, 1.0f, 1.0f, 0.86f }, { SEA_GEL, SEA_GEL, SEA_PLAIN, SEA_GEL }, { 0, 0, 0, 1 }, { C3(0.13f, 0.13f, 0.15f), C3(0.13f, 0.13f, 0.15f), C3(0.30f, 0.30f, 0.32f), ONE }, 0.55f, 1.3f, 0.2f, 0.55f, 0, 0.0f, 0 };
    hull(K, &L, 12, 0); foredeck(K, &L, 0.6f, K->hl * 0.99f, 0.0f, SEA_GEL, ONE, 1); for (int s = -1; s <= 1; s += 2) { float e = (float)s, x0 = e > 0 ? 0.55f : -1.42f, x1 = e > 0 ? 1.42f : -0.55f; slab(x0, x1, 0.95f, 1.08f, -4.6f, 0.8f, SEA_NET, 0, C3(0.20f, 0.20f, 0.22f)); PAINT(1, box2(e > 0 ? 1.18f : -1.44f, e > 0 ? 1.44f : -1.18f, 0.9f, 1.62f, -4.4f, 1.4f, SEA_GEL, SEA_GEL, 0, 0, ONE, ONE, 0)); }
    /* the hood: a wedge that rises to the bars; the seat behind it */
    static const float H[5][3] = { { 4.55f, 0.35f, 1.70f }, { 3.4f, 0.80f, 2.05f }, { 2.0f, 0.95f, 2.55f }, { 0.9f, 0.80f, 3.05f }, { 0.35f, 0.55f, 3.0f } };
    for (int i = 0; i < 4; i++) { const float *a = H[i], *b = H[i + 1]; float ba = i ? 1.1f : 1.3f, w0 = a[1] * 1.35f, w1 = b[1] * 1.35f; PAINT(i == 1 ? 2 : 1, { quad((P3){ -a[1], a[2], a[0] }, (P3){ a[1], a[2], a[0] }, (P3){ b[1], b[2], b[0] }, (P3){ -b[1], b[2], b[0] }, SEA_GEL, 0, 0, 1, 1, ONE); quad((P3){ w0, ba, a[0] }, (P3){ w1, 1.1f, b[0] }, (P3){ b[1], b[2], b[0] }, (P3){ a[1], a[2], a[0] }, SEA_GEL, 0, 0, 1, 1, ONE); quad((P3){ -w1, 1.1f, b[0] }, (P3){ -w0, ba, a[0] }, (P3){ -a[1], a[2], a[0] }, (P3){ -b[1], b[2], b[0] }, SEA_GEL, 0, 0, 1, 1, ONE); }); }
    quad((P3){ 0.55f, 1.1f, 0.35f }, (P3){ -0.55f, 1.1f, 0.35f }, (P3){ -0.55f, 3.0f, 0.35f }, (P3){ 0.55f, 3.0f, 0.35f }, SEA_GEL, 0, 0, 1, 1, BLACK); quad((P3){ -0.36f, 1.35f, 4.62f }, (P3){ 0.36f, 1.35f, 4.62f }, (P3){ 0.34f, 1.68f, 4.58f }, (P3){ -0.34f, 1.68f, 4.58f }, SEA_VENT, 0, 0, 1, 1, DARK);
    static const float S[4][3] = { { 0.4f, 0.42f, 2.30f }, { -1.4f, 0.62f, 2.05f }, { -3.0f, 0.62f, 2.25f }, { -4.3f, 0.50f, 2.15f } }; for (int i = 0; i < 3; i++) { const float *a = S[i], *b = S[i + 1]; static const float SE[3] = { 0.15f, 0.15f, 0.17f }; quad((P3){ -a[1], a[2], a[0] }, (P3){ a[1], a[2], a[0] }, (P3){ b[1], b[2], b[0] }, (P3){ -b[1], b[2], b[0] }, SEA_GEL, 0, 0, 1, 1, SE); PAINT(2, { quad((P3){ a[1] * 1.15f, 0.95f, a[0] }, (P3){ b[1] * 1.15f, 0.95f, b[0] }, (P3){ b[1], b[2], b[0] }, (P3){ a[1], a[2], a[0] }, SEA_GEL, 0, 0, 1, 1, C3(0.9f, 0.9f, 0.9f)); quad((P3){ -b[1] * 1.15f, 0.95f, b[0] }, (P3){ -a[1] * 1.15f, 0.95f, a[0] }, (P3){ -a[1], a[2], a[0] }, (P3){ -b[1], b[2], b[0] }, SEA_GEL, 0, 0, 1, 1, C3(0.9f, 0.9f, 0.9f)); }); } quad((P3){ 0.58f, 0.95f, -4.3f }, (P3){ -0.58f, 0.95f, -4.3f }, (P3){ -0.5f, 2.15f, -4.3f }, (P3){ 0.5f, 2.15f, -4.3f }, SEA_GEL, 0, 0, 1, 1, BLACK);
    rod2((P3){ 0, 0.1f, -4.6f }, (P3){ 0, 0.1f, -5.2f }, 0.34f, 0.28f, 8, SEA_PLAIN, STEEL, 1); GLOWS(3, { box(-0.7f, -0.45f, 2.0f, 2.15f, 3.55f, 3.75f, C3(1, 1, 0.9f)); box(0.45f, 0.7f, 2.0f, 2.15f, 3.55f, 3.75f, C3(1, 1, 0.9f)); });
}
static void bars(void) { rod(0, 0, 0, 0, 0.35f, -0.12f, 0.14f, 6, BLACK); rod(-1.15f, 0.42f, -0.34f, 0, 0.38f, -0.10f, 0.09f, 5, BLACK); rod(1.15f, 0.42f, -0.34f, 0, 0.38f, -0.10f, 0.09f, 5, BLACK); rod(-1.15f, 0.42f, -0.34f, -0.75f, 0.41f, -0.25f, 0.13f, 6, C3(0.7f, 0.12f, 0.1f)); rod(1.15f, 0.42f, -0.34f, 0.75f, 0.41f, -0.25f, 0.13f, 6, C3(0.7f, 0.12f, 0.1f)); }

int fleet_mesh(FleetMesh *t, int kind, int piece) {
    if (t->ok) return t->ok > 0; t->ok = -1;
    if (!bv) { bv = malloc(MAXV * sizeof *bv); bm = malloc(MAXV * sizeof *bm); bl = malloc(MAXL * sizeof *bl); blc = malloc(MAXL * sizeof *blc); for (int i = 0; i < FLEET_PARTS_N; i++) bi[i] = malloc(MAXI * sizeof(unsigned short)); if (!bv || !bm || !bl || !blc || !bi[0] || !bi[1]) return 0; }
    nv = nl = 0; g_part = g_ch = g_glow = 0; for (int i = 0; i < FLEET_PARTS_N; i++) ni[i] = 0; const FleetKind *K = bigo_fleet_kind(kind); g_big = K->big;
    if (piece == FLEET_BODY) switch (kind) {
        case BIGO_BOAT_JETSKI: jetski(K); break; case BIGO_BOAT_SPEEDBOAT: speedboat(K); break; case BIGO_BOAT_TRAWLER: trawler(K); break; case BIGO_BOAT_TUG: tug(K); break; case BIGO_BOAT_SCHOONER: schooner(K); break;
        case BIGO_BOAT_PATROL: patrol(K); break; case BIGO_BOAT_TANKER: tanker(K); break; case BIGO_BOAT_BOXSHIP: boxship(K); break; default: return 0;
    } else if (kind == BIGO_BOAT_SCHOONER) { if (piece == FLEET_FORESAIL) sail(0); else if (piece == FLEET_MAINSAIL) sail(1); else if (piece == FLEET_JIB) jib(); else if (piece == FLEET_BOOMS) booms(); } else if (kind == BIGO_BOAT_JETSKI && piece == FLEET_BARS) bars();
    if (!nv) return 0;
    t->nv = nv; t->nl = nl; t->v = malloc((size_t)nv * sizeof *bv); t->m = malloc((size_t)nv * sizeof *bm); t->l = malloc((size_t)(nl + 1) * sizeof *bl); t->lc = malloc((size_t)(nl + 1) * sizeof *blc); if (!t->v || !t->m || !t->l || !t->lc) return 0;
    memcpy(t->v, bv, (size_t)nv * sizeof *bv); memcpy(t->m, bm, (size_t)nv * sizeof *bm); memcpy(t->l, bl, (size_t)nl * sizeof *bl); memcpy(t->lc, blc, (size_t)nl * sizeof *blc);
    for (int i = 0; i < FLEET_PARTS_N; i++) { t->ni[i] = ni[i]; t->i[i] = malloc((size_t)(ni[i] + 1) * sizeof(unsigned short)); if (!t->i[i]) return 0; memcpy(t->i[i], bi[i], (size_t)ni[i] * sizeof(unsigned short)); }
    t->ok = 1; return 1;
}
