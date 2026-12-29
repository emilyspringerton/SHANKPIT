/* ink_model.c -- see ink_model.h. */
#include "ink_model.h"

#include "../../../packages/render/proc_tex.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- the pad: one cell being painted, 0..1 across and up ---- */
typedef struct { ProcTexture *t; int x0, y0, n, seed; } Pad;

static float h2(int x, int y, int s) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16;
    return (float)(h & 0xFFFFFFu) / 16777215.0f;
}
static float sm(float a, float b, float v) { float t = (v - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3.0f - 2.0f * t); }
static float noise(float x, float y, int s) {
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float u = sm(0, 1, x - (float)xi), v = sm(0, 1, y - (float)yi);
    float a = h2(xi, yi, s) + (h2(xi + 1, yi, s) - h2(xi, yi, s)) * u, b = h2(xi, yi + 1, s) + (h2(xi + 1, yi + 1, s) - h2(xi, yi + 1, s)) * u;
    return a + (b - a) * v;
}
/* a torn edge: long tongues and small teeth, about -1..1 */
static float jag(float t, int s) {
    float a = t * 7.0f + h2(3, 1, s) * 5.0f, b = t * 17.0f, ta = fabsf(a - floorf(a) - 0.5f) * 2.0f, tb = fabsf(b - floorf(b) - 0.5f) * 2.0f;
    return (ta - 0.5f) * (0.5f + 1.1f * h2((int)floorf(a), 5, s)) + (tb - 0.5f) * 0.5f * h2((int)floorf(b), 6, s);
}
static unsigned char *px(Pad *p, int x, int y) { return &p->t->pixels[((size_t)(p->y0 + y) * (size_t)p->t->width + (size_t)(p->x0 + x)) * 4u]; }
static unsigned char u8(float v) { return (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v); }
static void mul(unsigned char *q, float r, float g, float b) { q[0] = u8((float)q[0] * r); q[1] = u8((float)q[1] * g); q[2] = u8((float)q[2] * b); }
#define EACH(p) for (int y = 0; y < (p)->n; y++) for (int x = 0; x < (p)->n; x++)
/* only the part of the cell a mark can reach */
static int span(const Pad *p, float at) { int i = (int)(at * (float)p->n); return i < 0 ? 0 : i > p->n ? p->n : i; }
#define EACH_IN(p, u0, v0, u1, v1) for (int y = span((p), (v0)), y_end = span((p), (v1) + 1.0f / (float)(p)->n), x_from = span((p), (u0)), x_end = span((p), (u1) + 1.0f / (float)(p)->n); y < y_end; y++) for (int x = x_from; x < x_end; x++)
#define AT(p) const float u = ((float)x + 0.5f) / (float)(p)->n, v = ((float)y + 0.5f) / (float)(p)->n; unsigned char *q = px((p), x, y); (void)u; (void)v

static void pad_fill(Pad *p, float level, float blot, float grain) {
    EACH(p) { AT(p);
        float k = level + blot * (noise(u * 5.0f, v * 5.0f, p->seed) + 0.5f * noise(u * 13.0f, v * 13.0f, p->seed + 1) - 0.75f) + grain * (h2(x, y, p->seed + 2) - 0.5f);
        q[0] = q[1] = q[2] = u8(255.0f * k); q[3] = 255; }
}
/* square patches of wear, like the pixels in the rest of the game */
static void pad_mosaic(Pad *p, int cells, float amount) {
    EACH(p) { AT(p); float k = 1.0f + amount * (h2((int)(u * (float)cells), (int)(v * (float)cells), p->seed + 9) - 0.5f) * (0.4f + 1.2f * noise(u * 4.0f, v * 4.0f, p->seed + 10)); mul(q, k, k, k); }
}
static void pad_shade(Pad *p, float cx, float cy, float rx, float ry, float k) {
    EACH_IN(p, cx - rx, cy - ry, cx + rx, cy + ry) { AT(p); float dx = (u - cx) / rx, dy = (v - cy) / ry, a = 1.0f - sm(0.35f, 1.0f, sqrtf(dx * dx + dy * dy)), m = 1.0f + (k - 1.0f) * a; mul(q, m, m, m); }
}
/* a wound, a stain, rust: ragged, coloured */
static void pad_stain(Pad *p, float cx, float cy, float rx, float ry, float r, float g, float b, float a) {
    EACH_IN(p, cx - 1.66f * rx, cy - 1.66f * ry, cx + 1.66f * rx, cy + 1.66f * ry) { AT(p);
        float dx = (u - cx) / rx, dy = (v - cy) / ry, d = sqrtf(dx * dx + dy * dy) + 0.9f * (noise(u * 9.0f, v * 9.0f, p->seed + 21) - 0.5f) + 0.5f * (noise(u * 27.0f, v * 27.0f, p->seed + 22) - 0.5f), k = a * (1.0f - sm(0.65f, 0.95f, d));
        mul(q, 1.0f + (r - 1.0f) * k, 1.0f + (g - 1.0f) * k, 1.0f + (b - 1.0f) * k); }
}
/* one stroke: thick in the middle, thin at its ends, drawn by hand */
static void pad_ink(Pad *p, float x0, float y0, float x1, float y1, float w) {
    float dx = x1 - x0, dy = y1 - y0, ll = dx * dx + dy * dy, aa = 0.7f / (float)p->n;
    if (ll < 1e-6f) return;
    const float m = w * 0.5f + aa + 0.010f;
    EACH_IN(p, fminf(x0, x1) - m, fminf(y0, y1) - m, fmaxf(x0, x1) + m, fmaxf(y0, y1) + m) { AT(p);
        float wx = u + 0.018f * (noise(u * 9.0f, v * 9.0f, p->seed + 31) - 0.5f), wy = v + 0.018f * (noise(u * 9.0f, v * 9.0f, p->seed + 32) - 0.5f);
        float t = ((wx - x0) * dx + (wy - y0) * dy) / ll; t = t < 0 ? 0 : t > 1 ? 1 : t;
        float ex = wx - x0 - t * dx, ey = wy - y0 - t * dy, d = sqrtf(ex * ex + ey * ey), hw = w * 0.5f * (0.25f + 0.75f * sinf(3.14159f * (0.12f + 0.76f * t)));
        float k = 1.0f - 0.86f * (1.0f - sm(hw - aa, hw + aa, d)); mul(q, k, k, k); }
}
static void pad_path(Pad *p, const float *xy, int points, float w) { for (int i = 0; i + 1 < points; i++) pad_ink(p, xy[i * 2], xy[i * 2 + 1], xy[i * 2 + 2], xy[i * 2 + 3], w); }
#define PATH(p, w, ...) do { static const float xy_[] = { __VA_ARGS__ }; pad_path((p), xy_, (int)(sizeof xy_ / sizeof *xy_ / 2), (w)); } while (0)
static void pad_scratches(Pad *p, int count, float len, float bright) {
    for (int i = 0; i < count; i++) {
        float x0 = h2(i, 1, p->seed + 41), y0 = h2(i, 2, p->seed + 41), a = 6.2832f * h2(i, 3, p->seed + 41), l = len * (0.3f + h2(i, 4, p->seed + 41));
        for (float s = 0; s < l; s += 0.5f / (float)p->n) {
            int x = (int)((x0 + cosf(a) * s) * (float)p->n), y = (int)((y0 + sinf(a) * s) * (float)p->n);
            if (x >= 0 && y >= 0 && x < p->n && y < p->n) mul(px(p, x, y), bright, bright, bright);
        }
    }
}
/* the ink round a facet, and (glint > 1) the worn bright line just inside it */
static void pad_edge(Pad *p, float w, float glint) {
    EACH(p) { AT(p);
        float e = fminf(fminf(u, 1.0f - u), fminf(v, 1.0f - v)) + 0.010f * (noise(u * 11.0f, v * 11.0f, p->seed + 51) - 0.5f);
        if (glint > 1.0f) { float g = (1.0f - sm(w * 1.0f, w * 3.0f, e)) * sm(0.30f, 0.62f, noise(u * 10.0f, v * 10.0f, p->seed + 52)), m = 1.0f + (glint - 1.0f) * g; mul(q, m, m, m); }
        float k = 0.12f + 0.88f * sm(w * 0.55f, w * 1.15f, e); mul(q, k, k, k); }
}
/* keep the side of a torn line where nx * u + ny * v > at; ink along the tear */
static void pad_tear(Pad *p, float nx, float ny, float at, float tooth) {
    EACH(p) { AT(p);
        float along = u * ny - v * nx, d = nx * u + ny * v - at + tooth * jag(along, p->seed + 61);
        if (d < 0.0f) q[3] = 0; else { float k = 0.12f + 0.88f * sm(0.012f, 0.034f, d); mul(q, k, k, k); } }
}
static void pad_hole(Pad *p, float cx, float cy, float rx, float ry) {
    EACH(p) { AT(p);
        float dx = (u - cx) / rx, dy = (v - cy) / ry, a = atan2f(dy, dx) * 0.16f, d = (sqrtf(dx * dx + dy * dy) - 1.0f + 0.35f * jag(a, p->seed + 71)) * fminf(rx, ry);
        if (d < 0.0f) q[3] = 0; else { float k = 0.12f + 0.88f * sm(0.012f, 0.034f, d); mul(q, k, k, k); } }
}

/* ---- what is in them ---- */
#define W 0.028f
static void folds(Pad *p, int k) {
    if (k & 1) { PATH(p, W, 0.12f, 0.90f, 0.30f, 0.70f, 0.38f, 0.48f); PATH(p, W * 0.8f, 0.86f, 0.80f, 0.70f, 0.62f, 0.68f, 0.44f); }
    if (k & 2) { PATH(p, W * 0.8f, 0.20f, 0.30f, 0.42f, 0.22f, 0.52f, 0.10f); PATH(p, W * 0.7f, 0.90f, 0.34f, 0.72f, 0.26f, 0.66f, 0.14f); }
    pad_shade(p, 0.30f, 0.62f, 0.10f, 0.30f, 0.78f); pad_shade(p, 0.74f, 0.55f, 0.09f, 0.28f, 0.80f); pad_shade(p, 0.52f, 0.74f, 0.14f, 0.30f, 1.14f);
}
static void paint_body(Pad *p, int cell) {
    pad_fill(p, 0.80f, 0.16f, 0.05f);
    switch (cell) {
    case INK_FLAT: EACH(p) { AT(p); q[0] = q[1] = q[2] = 204; } return;
    case INK_PLAIN: pad_scratches(p, 4, 0.2f, 0.7f); pad_edge(p, W, 1.12f); return;
    case INK_SKIN:
        pad_shade(p, 0.5f, 0.6f, 0.4f, 0.5f, 1.10f); pad_stain(p, 0.68f, 0.34f, 0.13f, 0.10f, 0.72f, 0.34f, 0.28f, 0.9f);
        PATH(p, W * 0.6f, 0.22f, 0.78f, 0.34f, 0.66f, 0.30f, 0.52f); PATH(p, W * 0.5f, 0.62f, 0.86f, 0.70f, 0.72f); pad_edge(p, W, 1.10f); return;
    case INK_CHEST:
        pad_shade(p, 0.28f, 0.58f, 0.22f, 0.22f, 1.16f); pad_shade(p, 0.72f, 0.58f, 0.22f, 0.22f, 1.16f); pad_shade(p, 0.5f, 0.2f, 0.5f, 0.2f, 0.82f);
        PATH(p, W, 0.06f, 0.44f, 0.18f, 0.32f, 0.36f, 0.30f, 0.48f, 0.38f); PATH(p, W, 0.94f, 0.44f, 0.82f, 0.32f, 0.64f, 0.30f, 0.52f, 0.38f);
        PATH(p, W * 0.8f, 0.50f, 0.84f, 0.49f, 0.60f, 0.50f, 0.38f); PATH(p, W, 0.46f, 0.86f, 0.28f, 0.92f, 0.08f, 0.88f); PATH(p, W, 0.54f, 0.86f, 0.72f, 0.92f, 0.92f, 0.88f);
        PATH(p, W * 0.7f, 0.12f, 0.24f, 0.26f, 0.16f); PATH(p, W * 0.7f, 0.88f, 0.24f, 0.74f, 0.16f); PATH(p, W * 0.6f, 0.62f, 0.52f, 0.76f, 0.58f);
        pad_stain(p, 0.80f, 0.70f, 0.10f, 0.13f, 0.75f, 0.30f, 0.26f, 0.95f); pad_edge(p, W, 1.1f); return;
    case INK_ABS:
        for (int i = 0; i < 6; i++) pad_shade(p, i & 1 ? 0.63f : 0.37f, 0.22f + 0.27f * (float)(i / 2), 0.13f, 0.13f, 1.16f);
        PATH(p, W * 0.9f, 0.50f, 0.98f, 0.51f, 0.55f, 0.50f, 0.04f);
        PATH(p, W * 0.8f, 0.24f, 0.36f, 0.48f, 0.34f); PATH(p, W * 0.8f, 0.76f, 0.36f, 0.52f, 0.34f); PATH(p, W * 0.8f, 0.24f, 0.64f, 0.48f, 0.62f); PATH(p, W * 0.8f, 0.76f, 0.64f, 0.52f, 0.62f);
        PATH(p, W, 0.18f, 0.92f, 0.20f, 0.50f, 0.32f, 0.06f); PATH(p, W, 0.82f, 0.92f, 0.80f, 0.50f, 0.68f, 0.06f);
        pad_stain(p, 0.26f, 0.44f, 0.12f, 0.16f, 0.58f, 0.18f, 0.16f, 1.0f); pad_edge(p, W, 1.1f); return;
    case INK_BACK:
        for (int i = 0; i < 6; i++) { float y = 0.12f + 0.15f * (float)i; pad_ink(p, 0.45f, y, 0.55f, y, W); pad_shade(p, 0.5f, y + 0.07f, 0.07f, 0.06f, 1.2f); if (i < 4) { pad_ink(p, 0.42f, y + 0.02f, 0.12f, y + 0.10f, W * 0.7f); pad_ink(p, 0.58f, y + 0.02f, 0.88f, y + 0.10f, W * 0.7f); } }
        PATH(p, W, 0.40f, 0.86f, 0.24f, 0.62f, 0.14f, 0.80f); PATH(p, W, 0.60f, 0.86f, 0.76f, 0.62f, 0.86f, 0.80f); pad_edge(p, W, 1.1f); return;
    case INK_FACE:
        pad_shade(p, 0.27f, 0.60f, 0.17f, 0.13f, 0.38f); pad_shade(p, 0.73f, 0.60f, 0.17f, 0.13f, 0.38f);                       /* the sockets */
        pad_shade(p, 0.5f, 0.86f, 0.36f, 0.12f, 1.16f); pad_shade(p, 0.5f, 0.56f, 0.06f, 0.10f, 1.2f);
        PATH(p, W * 1.1f, 0.10f, 0.74f, 0.28f, 0.70f, 0.44f, 0.62f); PATH(p, W * 1.1f, 0.90f, 0.74f, 0.72f, 0.70f, 0.56f, 0.62f);  /* a brow like a V */
        PATH(p, W * 0.7f, 0.26f, 0.90f, 0.50f, 0.86f, 0.74f, 0.91f); PATH(p, W * 0.6f, 0.34f, 0.82f, 0.50f, 0.78f, 0.66f, 0.82f); PATH(p, W * 0.8f, 0.46f, 0.74f, 0.47f, 0.64f); PATH(p, W * 0.8f, 0.54f, 0.74f, 0.53f, 0.64f);
        PATH(p, W * 1.5f, 0.44f, 0.42f, 0.50f, 0.48f, 0.56f, 0.42f); pad_shade(p, 0.5f, 0.43f, 0.08f, 0.05f, 0.3f);              /* where the nose was */
        PATH(p, W * 0.9f, 0.08f, 0.50f, 0.20f, 0.38f, 0.22f, 0.16f); PATH(p, W * 0.9f, 0.92f, 0.50f, 0.80f, 0.38f, 0.78f, 0.16f);  /* hollow cheeks */
        pad_shade(p, 0.13f, 0.26f, 0.10f, 0.18f, 0.72f); pad_shade(p, 0.87f, 0.26f, 0.10f, 0.18f, 0.72f);
        pad_stain(p, 0.82f, 0.86f, 0.10f, 0.08f, 0.62f, 0.24f, 0.22f, 0.9f); pad_edge(p, W, 1.12f); return;
    case INK_HEAD:
        PATH(p, W, 0.40f, 0.60f, 0.52f, 0.66f, 0.56f, 0.52f, 0.46f, 0.38f, 0.42f, 0.48f); PATH(p, W * 0.7f, 0.70f, 0.90f, 0.62f, 0.76f, 0.74f, 0.70f); PATH(p, W * 0.8f, 0.20f, 0.30f, 0.50f, 0.18f, 0.80f, 0.26f);
        pad_shade(p, 0.24f, 0.62f, 0.14f, 0.20f, 0.8f); pad_stain(p, 0.72f, 0.80f, 0.12f, 0.10f, 0.66f, 0.28f, 0.24f, 0.8f); pad_edge(p, W, 1.1f); return;
    case INK_ARM:
        pad_shade(p, 0.42f, 0.62f, 0.26f, 0.34f, 1.16f); pad_shade(p, 0.86f, 0.5f, 0.16f, 0.5f, 0.80f);
        PATH(p, W, 0.72f, 0.94f, 0.80f, 0.62f, 0.62f, 0.30f); PATH(p, W * 0.8f, 0.24f, 0.36f, 0.40f, 0.24f, 0.60f, 0.26f); PATH(p, W * 0.5f, 0.30f, 0.84f, 0.38f, 0.70f, 0.34f, 0.58f);
        pad_stain(p, 0.44f, 0.46f, 0.11f, 0.14f, 0.55f, 0.16f, 0.14f, 1.0f); PATH(p, W * 0.6f, 0.36f, 0.54f, 0.50f, 0.38f); pad_edge(p, W, 1.1f); return;
    case INK_FINGERS:
        for (int i = 1; i < 4; i++) pad_ink(p, 0.25f * (float)i, 1.0f, 0.25f * (float)i, 0.0f, W * 1.5f);
        PATH(p, W * 0.6f, 0.04f, 0.56f, 0.96f, 0.52f); PATH(p, W * 0.5f, 0.04f, 0.26f, 0.96f, 0.24f); pad_shade(p, 0.5f, 0.10f, 0.6f, 0.2f, 0.62f); pad_edge(p, W, 1.12f); return;
    case INK_CLOTH: folds(p, 3); pad_edge(p, W, 1.1f); return;
    case INK_CLOTH_BACK: folds(p, 1); PATH(p, W * 0.6f, 0.5f, 0.98f, 0.5f, 0.04f); pad_edge(p, W, 1.1f); return;
    case INK_SHIRT_DIAG: folds(p, 1); pad_edge(p, W, 1.1f); pad_tear(p, -0.80f, 0.45f, -0.16f, 0.055f); pad_tear(p, 0.0f, 1.0f, 0.12f, 0.06f); pad_hole(p, 0.24f, 0.44f, 0.06f, 0.05f); return;
    case INK_SHIRT_RAG: folds(p, 3); pad_edge(p, W, 1.1f); pad_tear(p, 0.0f, 1.0f, 0.13f, 0.07f); pad_hole(p, 0.68f, 0.44f, 0.15f, 0.13f); pad_hole(p, 0.26f, 0.70f, 0.07f, 0.09f); pad_hole(p, 0.50f, 0.96f, 0.13f, 0.13f); return;
    case INK_SLEEVE_RAG: folds(p, 1); pad_edge(p, W, 1.1f); pad_tear(p, 0.0f, 1.0f, 0.42f, 0.11f); return;
    case INK_SIDE_RAG: folds(p, 2); pad_edge(p, W, 1.1f); pad_tear(p, 0.0f, 1.0f, 0.15f, 0.08f); return;
    case INK_PANTS: folds(p, 3); PATH(p, W * 0.7f, 0.10f, 0.94f, 0.26f, 0.74f); PATH(p, W * 0.5f, 0.90f, 0.98f, 0.90f, 0.02f); pad_edge(p, W, 1.1f); return;
    case INK_PANTS_HOLE: folds(p, 1); PATH(p, W * 0.7f, 0.10f, 0.94f, 0.26f, 0.74f); pad_edge(p, W, 1.1f); pad_hole(p, 0.56f, 0.22f, 0.24f, 0.17f); pad_hole(p, 0.34f, 0.62f, 0.08f, 0.07f); return;
    case INK_CUFF_RAG: folds(p, 1); pad_edge(p, W, 1.1f); pad_tear(p, 0.0f, 1.0f, 0.36f, 0.12f); return;
    case INK_SHOE: PATH(p, W, 0.02f, 0.26f, 0.98f, 0.24f); for (int i = 0; i < 3; i++) pad_ink(p, 0.34f, 0.46f + 0.16f * (float)i, 0.66f, 0.52f + 0.16f * (float)i, W * 0.8f); pad_shade(p, 0.5f, 0.1f, 0.7f, 0.16f, 0.6f); pad_edge(p, W, 1.12f); return;
    case INK_TEETH: for (int i = 1; i < 6; i++) pad_ink(p, (float)i / 6.0f, 1.0f, (float)i / 6.0f + 0.01f, 0.0f, 0.05f); pad_shade(p, 0.5f, 1.0f, 0.7f, 0.5f, 0.75f); pad_edge(p, 0.05f, 1.0f); return;
    case INK_BONE: PATH(p, W * 0.6f, 0.3f, 0.9f, 0.36f, 0.4f, 0.28f, 0.1f); PATH(p, W * 0.5f, 0.66f, 0.8f, 0.62f, 0.3f); pad_shade(p, 0.5f, 0.0f, 0.8f, 0.3f, 0.75f); pad_edge(p, W, 1.12f); return;
    case INK_HAIR: for (int i = 0; i < 14; i++) pad_ink(p, h2(i, 7, 3), 1.0f, h2(i, 7, 3) + 0.15f * (h2(i, 8, 3) - 0.5f), 0.1f + 0.4f * h2(i, 9, 3), W * 0.7f); pad_edge(p, W, 1.1f); pad_tear(p, 0.0f, 1.0f, 0.12f, 0.12f); return;
    case INK_APRON: folds(p, 2); PATH(p, W * 0.7f, 0.06f, 0.94f, 0.94f, 0.93f); pad_stain(p, 0.58f, 0.56f, 0.26f, 0.30f, 0.62f, 0.13f, 0.11f, 1.0f); pad_stain(p, 0.24f, 0.26f, 0.12f, 0.16f, 0.66f, 0.18f, 0.15f, 0.9f); pad_edge(p, W, 1.1f); pad_tear(p, 0.0f, 1.0f, 0.10f, 0.06f); return;
    case INK_BELT: PATH(p, W, 0.0f, 0.62f, 1.0f, 0.60f); PATH(p, W, 0.0f, 0.90f, 1.0f, 0.91f); pad_shade(p, 0.5f, 0.76f, 0.09f, 0.10f, 1.5f); PATH(p, W, 0.42f, 0.90f, 0.42f, 0.62f); PATH(p, W, 0.58f, 0.90f, 0.58f, 0.62f); folds(p, 2); pad_edge(p, W, 1.1f); return;
    default: return;
    }
}
#undef W
#define W 0.020f
static void rust(Pad *p, int n) { for (int i = 0; i < n; i++) pad_stain(p, h2(i, 11, p->seed), h2(i, 12, p->seed), 0.05f + 0.11f * h2(i, 13, p->seed), 0.05f + 0.11f * h2(i, 14, p->seed), 1.05f, 0.66f, 0.44f, 0.75f); }
static void paint_gun(Pad *p, int cell) {
    pad_fill(p, 0.80f, 0.20f, 0.05f);
    switch (cell) {
    case INK_STEEL: pad_mosaic(p, 20, 0.44f); rust(p, 5); pad_scratches(p, 10, 0.07f, 1.40f); pad_scratches(p, 4, 0.10f, 0.70f); pad_edge(p, W, 1.75f); return;
    case INK_PANEL:
        pad_mosaic(p, 20, 0.40f); rust(p, 4); pad_scratches(p, 8, 0.06f, 1.40f);
        PATH(p, W * 0.8f, 0.10f, 0.30f, 0.90f, 0.30f); PATH(p, W * 0.8f, 0.10f, 0.72f, 0.62f, 0.72f, 0.70f, 0.82f, 0.90f, 0.82f);
        for (int i = 0; i < 4; i++) { float x = i & 1 ? 0.86f : 0.14f, y = i & 2 ? 0.90f : 0.12f; pad_shade(p, x, y, 0.040f, 0.040f, 0.35f); pad_shade(p, x - 0.008f, y + 0.008f, 0.022f, 0.022f, 1.9f); }
        pad_edge(p, W, 1.7f); return;
    case INK_VENT:
        pad_mosaic(p, 20, 0.36f); pad_scratches(p, 6, 0.06f, 1.35f);
        for (int i = 0; i < 6; i++) { float at = 0.09f + 0.155f * (float)i; EACH(p) { AT(p); if (u > 0.14f && u < 0.86f && v > at && v < at + 0.085f) mul(q, 0.16f, 0.16f, 0.18f); else if (u > 0.12f && u < 0.88f && v >= at + 0.085f && v < at + 0.105f) mul(q, 1.4f, 1.4f, 1.4f); } }
        pad_edge(p, W, 1.6f); return;
    case INK_FLUTE:
        pad_mosaic(p, 20, 0.34f); pad_scratches(p, 7, 0.06f, 1.35f); pad_shade(p, 0.5f, 0.36f, 0.26f, 0.42f, 0.34f); pad_shade(p, 0.62f, 0.36f, 0.10f, 0.36f, 1.6f);
        PATH(p, W, 0.26f, 0.02f, 0.26f, 0.56f, 0.38f, 0.74f, 0.62f, 0.74f, 0.74f, 0.56f, 0.74f, 0.02f); PATH(p, W, 0.0f, 0.88f, 1.0f, 0.88f); pad_edge(p, W, 1.7f); return;
    case INK_WOOD:
        EACH(p) { AT(p); float g = noise(u * 26.0f + 3.0f * noise(u * 2.0f, v * 3.0f, p->seed), v * 2.2f, p->seed + 3), k = 0.80f + 0.42f * g; mul(q, k, k * 0.98f, k * 0.94f); }
        PATH(p, W * 0.6f, 0.30f, 0.98f, 0.34f, 0.60f, 0.28f, 0.10f); PATH(p, W * 0.6f, 0.68f, 0.90f, 0.62f, 0.50f, 0.70f, 0.04f); pad_scratches(p, 9, 0.14f, 1.35f); pad_scratches(p, 6, 0.16f, 0.6f); pad_edge(p, W, 1.35f); return;
    case INK_CHECKER:
        EACH(p) { AT(p); float a = (u + v) * 13.0f, b = (u - v) * 13.0f + 40.0f, l = fminf(fabsf(a - floorf(a) - 0.5f), fabsf(b - floorf(b) - 0.5f)); if (l < 0.10f) mul(q, 0.45f, 0.45f, 0.45f); else if (l > 0.40f) mul(q, 1.18f, 1.18f, 1.18f); }
        pad_edge(p, W * 1.4f, 1.3f); return;
    case INK_BRASS: pad_mosaic(p, 12, 0.34f); pad_shade(p, 0.36f, 0.6f, 0.2f, 0.5f, 1.3f); pad_scratches(p, 8, 0.2f, 1.25f); pad_edge(p, W * 1.6f, 1.5f); return;
    default: pad_mosaic(p, 16, 0.24f); pad_shade(p, 0.4f, 0.6f, 0.4f, 0.5f, 1.12f); pad_edge(p, W, 1.2f); return;
    }
}

/* ---- on the walls and in the street: coloured, and clear where there is nothing ---- */
static void pad_clear(Pad *p) { EACH(p) { unsigned char *q = px(p, x, y); q[0] = q[1] = q[2] = 40; q[3] = 0; } }
static void pad_rect(Pad *p, float x0, float y0, float x1, float y1, float r, float g, float b) {
    EACH_IN(p, x0, y0, x1, y1) { AT(p); if (u < x0 || u > x1 || v < y0 || v > y1) continue; float k = 255.0f * (0.86f + 0.20f * noise(u * 9.0f, v * 9.0f, p->seed + 3) + 0.08f * (h2(x, y, p->seed) - 0.5f)); q[0] = u8(r * k); q[1] = u8(g * k); q[2] = u8(b * k); q[3] = 255; }
}
static void pad_disc(Pad *p, float cx, float cy, float rad, float rough, float r, float g, float b, float a) {
    const float m = rad + 0.7f * rough + 0.013f;
    EACH_IN(p, cx - m, cy - m, cx + m, cy + m) { AT(p); float dx = u - cx, dy = v - cy, d = sqrtf(dx * dx + dy * dy) + rough * (noise(u * 8.0f, v * 8.0f, p->seed + 81) + 0.4f * noise(u * 23.0f, v * 23.0f, p->seed + 82) - 0.7f), k = a * (1.0f - sm(rad - 0.012f, rad + 0.012f, d));
        if (k <= 0.0f) continue;
        float l = 0.88f + 0.2f * noise(u * 9.0f, v * 9.0f, p->seed + 3), old = (float)q[3] / 255.0f, na = k + old * (1.0f - k);
        q[0] = u8((255.0f * r * l * k + (float)q[0] * old * (1.0f - k)) / na); q[1] = u8((255.0f * g * l * k + (float)q[1] * old * (1.0f - k)) / na); q[2] = u8((255.0f * b * l * k + (float)q[2] * old * (1.0f - k)) / na); q[3] = u8(255.0f * na); }
}
/* a line that is there on its own: paint out of a can (soft > 0), or a crack (soft = 0) */
static void pad_line(Pad *p, float x0, float y0, float x1, float y1, float w, float soft, float r, float g, float b, float a) {
    float dx = x1 - x0, dy = y1 - y0, ll = dx * dx + dy * dy; if (ll < 1e-6f) return;
    const float m = w * 0.5f + soft + 0.030f;
    EACH_IN(p, fminf(x0, x1) - m, fminf(y0, y1) - m, fmaxf(x0, x1) + m, fmaxf(y0, y1) + m) { AT(p);
        float wx = u + 0.05f * (1.0f - fminf(1.0f, soft * 40.0f)) * (noise(u * 12.0f, v * 12.0f, p->seed + 91) - 0.5f), wy = v + 0.05f * (1.0f - fminf(1.0f, soft * 40.0f)) * (noise(u * 12.0f, v * 12.0f, p->seed + 92) - 0.5f);
        float t = ((wx - x0) * dx + (wy - y0) * dy) / ll; t = t < 0 ? 0 : t > 1 ? 1 : t;
        float ex = wx - x0 - t * dx, ey = wy - y0 - t * dy, d = sqrtf(ex * ex + ey * ey), hw = w * 0.5f * (soft > 0 ? 1.0f : 1.0f - 0.75f * t), k = a * (1.0f - sm(hw - 0.003f, hw + 0.004f + soft, d));
        if (k <= 0.0f) continue;
        float old = (float)q[3] / 255.0f, na = k + old * (1.0f - k);
        q[0] = u8((255.0f * r * k + (float)q[0] * old * (1.0f - k)) / na); q[1] = u8((255.0f * g * k + (float)q[1] * old * (1.0f - k)) / na); q[2] = u8((255.0f * b * k + (float)q[2] * old * (1.0f - k)) / na); q[3] = u8(255.0f * na); }
}
static void pad_ring(Pad *p, float cx, float cy, float rx, float ry, float w, float soft, float r, float g, float b, float a) {
    for (int i = 0; i < 14; i++) { float t0 = 0.4488f * (float)i, t1 = t0 + 0.4488f; pad_line(p, cx + rx * cosf(t0), cy + ry * sinf(t0), cx + rx * cosf(t1), cy + ry * sinf(t1), w, soft, r, g, b, a); }
}
static void pad_wear(Pad *p, float amount) {        /* rubbed off here and there */
    EACH(p) { AT(p); float k = 1.0f - amount * sm(0.45f, 0.75f, noise(u * 11.0f, v * 11.0f, p->seed + 95) * 0.6f + 0.4f * noise(u * 34.0f, v * 34.0f, p->seed + 96)); q[3] = u8((float)q[3] * k); }
}
static void paint_city(Pad *p, int cell) {
    pad_clear(p);
    switch (cell) {
    case INK_WINDOW:                                 /* six panes, most of them gone */
        pad_rect(p, 0.04f, 0.02f, 0.96f, 0.98f, 0.36f, 0.36f, 0.34f); pad_rect(p, 0.0f, 0.0f, 1.0f, 0.09f, 0.50f, 0.49f, 0.46f);
        for (int i = 0; i < 6; i++) {
            float x0 = i & 1 ? 0.53f : 0.10f, y0 = 0.14f + 0.28f * (float)(i / 2), x1 = x0 + 0.37f, y1 = y0 + 0.24f;
            pad_rect(p, x0, y0, x1, y1, 0.07f, 0.08f, 0.10f);
            if (i == 1 || i == 4) { pad_rect(p, x0, y0, x1, y1, 0.24f, 0.33f, 0.37f); pad_line(p, x0 + 0.05f, y0 + 0.03f, x1 - 0.08f, y1 - 0.02f, 0.05f, 0.01f, 0.55f, 0.66f, 0.70f, 0.5f); pad_ink(p, x0 + 0.2f, y0 + 0.1f, x0, y0 + 0.2f, 0.02f); pad_ink(p, x0 + 0.2f, y0 + 0.1f, x1, y0 + 0.16f, 0.02f); }
            else if (i != 2) { pad_line(p, x0, y0 + 0.02f, x0 + 0.09f, y0 + 0.10f, 0.05f, 0, 0.34f, 0.45f, 0.49f, 1); pad_line(p, x1, y0 + 0.01f, x1 - 0.12f, y0 + 0.07f, 0.05f, 0, 0.30f, 0.41f, 0.45f, 1); }
        }
        pad_edge(p, 0.022f, 1.1f); return;
    case INK_BOARDED:
        pad_rect(p, 0.04f, 0.02f, 0.96f, 0.98f, 0.10f, 0.10f, 0.11f);
        for (int i = 0; i < 6; i++) { float y = 0.05f + 0.155f * (float)i, t = 0.025f * (h2(i, 4, 9) - 0.5f), k = 0.36f + 0.16f * h2(i, 5, 9); if (i == 3) continue; pad_rect(p, 0.0f, y + t, 1.0f, y + 0.135f + t, k * 1.10f, k * 0.86f, k * 0.62f); pad_ink(p, 0.0f, y + t, 1.0f, y + t, 0.022f); pad_ink(p, 0.0f, y + 0.135f + t, 1.0f, y + 0.135f + t, 0.022f); pad_ink(p, 0.2f, y + 0.07f + t, 0.7f, y + 0.08f + t, 0.010f); pad_shade(p, 0.05f, y + 0.07f, 0.02f, 0.02f, 0.2f); pad_shade(p, 0.95f, y + 0.07f, 0.02f, 0.02f, 0.2f); }
        pad_edge(p, 0.020f, 1.0f); return;
    case INK_ROLLER:
        pad_rect(p, 0.0f, 0.0f, 1.0f, 1.0f, 0.40f, 0.42f, 0.44f);
        for (int i = 0; i < 14; i++) { float y = 0.12f + 0.056f * (float)i; pad_ink(p, 0.05f, y, 0.95f, y, 0.012f); pad_rect(p, 0.06f, y + 0.012f, 0.94f, y + 0.022f, 0.52f, 0.54f, 0.56f); }
        for (int i = -1; i < 9; i++) EACH(p) { AT(p); if (v < 0.10f && u > 0.05f && u < 0.95f) { float t = u * 9.0f + v * 9.0f - (float)i; if (t >= 0 && t < 1) { int y_ = i & 1; q[0] = u8(y_ ? 200 : 30); q[1] = u8(y_ ? 158 : 30); q[2] = u8(y_ ? 30 : 32); } } }
        pad_rect(p, 0.0f, 0.0f, 0.05f, 1.0f, 0.30f, 0.31f, 0.33f); pad_rect(p, 0.95f, 0.0f, 1.0f, 1.0f, 0.30f, 0.31f, 0.33f); pad_rect(p, 0.0f, 0.92f, 1.0f, 1.0f, 0.33f, 0.34f, 0.36f);
        pad_stain(p, 0.24f, 0.72f, 0.12f, 0.20f, 0.95f, 0.62f, 0.42f, 0.8f); pad_stain(p, 0.78f, 0.30f, 0.14f, 0.16f, 0.95f, 0.62f, 0.42f, 0.8f); pad_shade(p, 0.5f, 0.95f, 0.8f, 0.12f, 0.6f);
        PATH(p, 0.012f, 0.60f, 0.62f, 0.66f, 0.50f, 0.72f, 0.60f); pad_edge(p, 0.014f, 1.2f); return;
    case INK_DOOR:
        pad_rect(p, 0.0f, 0.0f, 1.0f, 1.0f, 0.28f, 0.29f, 0.30f); pad_rect(p, 0.08f, 0.0f, 0.92f, 0.95f, 0.30f, 0.38f, 0.36f);
        pad_rect(p, 0.30f, 0.68f, 0.70f, 0.84f, 0.08f, 0.09f, 0.11f); for (int i = 0; i < 4; i++) pad_ink(p, 0.36f + 0.1f * (float)i, 0.68f, 0.36f + 0.1f * (float)i, 0.84f, 0.02f);
        pad_rect(p, 0.80f, 0.42f, 0.86f, 0.52f, 0.62f, 0.60f, 0.52f); pad_rect(p, 0.22f, 0.48f, 0.60f, 0.58f, 0.70f, 0.56f, 0.16f); pad_ink(p, 0.26f, 0.53f, 0.56f, 0.53f, 0.03f);
        PATH(p, 0.02f, 0.08f, 0.02f, 0.08f, 0.95f, 0.92f, 0.95f, 0.92f, 0.02f); PATH(p, 0.012f, 0.14f, 0.08f, 0.14f, 0.36f, 0.86f, 0.36f, 0.86f, 0.08f, 0.14f, 0.08f);
        pad_stain(p, 0.30f, 0.14f, 0.16f, 0.12f, 1.1f, 0.66f, 0.42f, 0.8f); pad_edge(p, 0.022f, 1.1f); return;
    case INK_POSTER_O: case INK_POSTER_MEN:
        for (int k = 0; k < 2; k++) {                /* two of them, the second half gone */
            float x0 = k ? 0.53f : 0.04f, y0 = k ? 0.10f : 0.16f, w = 0.43f, h = 0.78f;
            if (cell == INK_POSTER_O) { pad_rect(p, x0, y0, x0 + w, y0 + h, 0.80f, 0.74f, 0.60f); pad_ring(p, x0 + w * 0.5f, y0 + h * 0.62f, 0.13f, 0.17f, 0.055f, 0, 0.66f, 0.12f, 0.10f, 1); pad_line(p, x0 + 0.06f, y0 + 0.17f, x0 + w - 0.06f, y0 + 0.17f, 0.045f, 0.002f, 0.12f, 0.12f, 0.13f, 1); pad_line(p, x0 + 0.10f, y0 + 0.09f, x0 + w - 0.10f, y0 + 0.09f, 0.025f, 0.002f, 0.12f, 0.12f, 0.13f, 1); }
            else { pad_rect(p, x0, y0, x0 + w, y0 + h, 0.82f, 0.62f, 0.14f); pad_disc(p, x0 + w * 0.5f, y0 + h * 0.52f, 0.085f, 0, 0.08f, 0.08f, 0.09f, 1); pad_rect(p, x0 + 0.08f, y0 + h * 0.60f, x0 + w - 0.08f, y0 + h * 0.64f, 0.08f, 0.08f, 0.09f); pad_rect(p, x0 + 0.13f, y0 + h * 0.64f, x0 + w - 0.13f, y0 + h * 0.76f, 0.08f, 0.08f, 0.09f);
                   pad_rect(p, x0 + 0.10f, y0 + 0.14f, x0 + w - 0.10f, y0 + h * 0.42f, 0.08f, 0.08f, 0.09f); pad_line(p, x0 + 0.06f, y0 + 0.07f, x0 + w - 0.06f, y0 + 0.07f, 0.035f, 0.002f, 0.55f, 0.08f, 0.07f, 1); }
        }
        EACH(p) { AT(p); float t = u - 0.53f; if (t > 0 && v > 0.52f - 0.6f * t + 0.05f * jag(u, p->seed)) q[3] = 0; if (u < 0.5f && v < 0.26f && v < 0.10f + 0.5f * u + 0.05f * jag(u, p->seed + 1) - 0.06f) q[3] = 0; }
        PATH(p, 0.010f, 0.08f, 0.80f, 0.30f, 0.66f, 0.40f, 0.72f); PATH(p, 0.010f, 0.60f, 0.30f, 0.80f, 0.22f); pad_shade(p, 0.2f, 0.3f, 0.3f, 0.2f, 0.8f); return;
    case INK_TAG_BIGO: {
        const float c[3] = { 1.0f, 1.0f, 1.0f };   /* white: city_look.h picks the can */
        static const float seg[][4] = { { 0.06f, 0.30f, 0.06f, 0.78f }, { 0.06f, 0.78f, 0.20f, 0.70f }, { 0.20f, 0.70f, 0.07f, 0.56f }, { 0.07f, 0.56f, 0.23f, 0.42f }, { 0.23f, 0.42f, 0.06f, 0.30f }, { 0.31f, 0.32f, 0.33f, 0.76f }, { 0.56f, 0.70f, 0.44f, 0.74f }, { 0.44f, 0.74f, 0.40f, 0.50f }, { 0.40f, 0.50f, 0.46f, 0.32f }, { 0.46f, 0.32f, 0.57f, 0.38f }, { 0.57f, 0.38f, 0.56f, 0.52f }, { 0.56f, 0.52f, 0.49f, 0.51f } };
        for (int o = 0; o < 2; o++) {                 /* its shadow first */
            float d = o ? 0.0f : 0.018f, r = o ? c[0] : 0.05f, g = o ? c[1] : 0.05f, b = o ? c[2] : 0.07f;
            for (size_t i = 0; i < sizeof seg / sizeof *seg; i++) pad_line(p, seg[i][0] + d, seg[i][1] - d, seg[i][2] + d, seg[i][3] - d, 0.052f, 0.010f, r, g, b, 0.95f);
            pad_ring(p, 0.80f + d, 0.54f - d, 0.13f, 0.22f, 0.060f, 0.010f, r, g, b, 0.95f);
        }
        pad_line(p, 0.12f, 0.30f, 0.12f, 0.12f, 0.012f, 0.004f, c[0], c[1], c[2], 0.8f); pad_line(p, 0.72f, 0.36f, 0.72f, 0.10f, 0.014f, 0.004f, c[0], c[1], c[2], 0.8f); pad_line(p, 0.88f, 0.36f, 0.88f, 0.20f, 0.010f, 0.004f, c[0], c[1], c[2], 0.8f);
        pad_wear(p, 0.5f); return; }
    case INK_TAG_SKULL: {
        const float r = 1.0f, g = 1.0f, b = 1.0f;
        pad_ring(p, 0.5f, 0.60f, 0.28f, 0.26f, 0.045f, 0.012f, r, g, b, 0.95f);
        for (int s = -1; s <= 1; s += 2) { float x = 0.5f + 0.13f * (float)s; pad_line(p, x - 0.06f, 0.56f, x + 0.06f, 0.70f, 0.034f, 0.008f, r, g, b, 0.95f); pad_line(p, x - 0.06f, 0.70f, x + 0.06f, 0.56f, 0.034f, 0.008f, r, g, b, 0.95f); pad_line(p, 0.5f + 0.16f * (float)s, 0.36f, 0.5f + 0.14f * (float)s, 0.22f, 0.04f, 0.010f, r, g, b, 0.95f); }
        pad_line(p, 0.35f, 0.22f, 0.65f, 0.22f, 0.04f, 0.010f, r, g, b, 0.95f); for (int i = 0; i < 3; i++) pad_line(p, 0.42f + 0.08f * (float)i, 0.34f, 0.42f + 0.08f * (float)i, 0.23f, 0.024f, 0.006f, r, g, b, 0.95f);
        pad_line(p, 0.30f, 0.50f, 0.30f, 0.12f, 0.012f, 0.004f, r, g, b, 0.8f); pad_line(p, 0.70f, 0.46f, 0.70f, 0.20f, 0.010f, 0.004f, r, g, b, 0.8f); pad_wear(p, 0.5f); return; }
    case INK_GRILLE:
        pad_rect(p, 0.0f, 0.0f, 1.0f, 1.0f, 0.44f, 0.45f, 0.45f); for (int i = 0; i < 7; i++) { pad_rect(p, 0.09f, 0.10f + 0.118f * (float)i, 0.91f, 0.17f + 0.118f * (float)i, 0.07f, 0.07f, 0.08f); pad_rect(p, 0.09f, 0.17f + 0.118f * (float)i, 0.91f, 0.19f + 0.118f * (float)i, 0.62f, 0.63f, 0.63f); }
        pad_stain(p, 0.3f, 0.1f, 0.3f, 0.16f, 1.0f, 0.66f, 0.42f, 0.8f); pad_edge(p, 0.026f, 1.3f); return;
    case INK_MANHOLE:
        pad_disc(p, 0.5f, 0.5f, 0.47f, 0.0f, 0.13f, 0.13f, 0.14f, 1); pad_disc(p, 0.5f, 0.5f, 0.42f, 0.0f, 0.34f, 0.33f, 0.32f, 1);
        EACH(p) { AT(p); float dx = u - 0.5f, dy = v - 0.5f, d = sqrtf(dx * dx + dy * dy); if (d < 0.36f) { int a = (int)(u * 14.0f), b = (int)(v * 14.0f); float fu = u * 14.0f - (float)a, fv = v * 14.0f - (float)b; if (((a + b) & 1) ? fabsf(fu - 0.5f) < 0.18f : fabsf(fv - 0.5f) < 0.18f) mul(q, 1.5f, 1.48f, 1.44f); } else if (d < 0.385f) mul(q, 0.4f, 0.4f, 0.4f); }
        pad_shade(p, 0.5f, 0.86f, 0.05f, 0.03f, 0.2f); pad_shade(p, 0.5f, 0.14f, 0.05f, 0.03f, 0.2f); return;
    case INK_PATCH:                                   /* new tar in an old street, cut square by somebody tired */
        EACH(p) { AT(p); float e = fminf(fminf(u - 0.04f, 0.96f - u), fminf(v - 0.05f, 0.95f - v)) + 0.03f * (noise(u * 7.0f, v * 7.0f, p->seed) - 0.5f); if (e < 0) continue; float k = 255.0f * (0.20f + 0.05f * noise(u * 6.0f, v * 6.0f, p->seed + 1) + 0.12f * (h2(x, y, 3) - 0.5f)); if (e < 0.014f) k *= 0.45f; q[0] = q[1] = q[2] = u8(k); q[3] = e < 0.014f ? 225 : 185; } return;
    case INK_CRACK:
        for (int i = 0; i < 7; i++) {
            float a = 0.9f * (float)i + 0.5f * h2(i, 1, 5), x = 0.5f, y = 0.5f, w = 0.022f;
            for (int k = 0; k < 4; k++) { float l = 0.07f + 0.07f * h2(i, k, 6), nx, ny; a += 1.1f * (h2(i, k, 7) - 0.5f); nx = x + cosf(a) * l; ny = y + sinf(a) * l; pad_line(p, x, y, nx, ny, w, 0, 0.07f, 0.07f, 0.08f, 0.92f); if (k == 1) pad_line(p, x, y, x + cosf(a + 0.9f) * 0.12f, y + sinf(a + 0.9f) * 0.12f, w * 0.7f, 0, 0.07f, 0.07f, 0.08f, 0.9f); x = nx; y = ny; w *= 0.78f; }
        }
        pad_disc(p, 0.5f, 0.5f, 0.05f, 0.06f, 0.10f, 0.10f, 0.11f, 0.9f); return;
    case INK_STAIN: pad_disc(p, 0.48f, 0.50f, 0.34f, 0.30f, 0.05f, 0.05f, 0.06f, 0.40f); pad_disc(p, 0.44f, 0.54f, 0.18f, 0.22f, 0.03f, 0.03f, 0.04f, 0.45f); pad_disc(p, 0.84f, 0.26f, 0.05f, 0.05f, 0.04f, 0.04f, 0.05f, 0.5f); pad_disc(p, 0.74f, 0.16f, 0.03f, 0.03f, 0.04f, 0.04f, 0.05f, 0.5f); return;
    case INK_DRAIN:
        pad_rect(p, 0.0f, 0.18f, 1.0f, 0.82f, 0.30f, 0.30f, 0.30f); for (int i = 0; i < 9; i++) pad_rect(p, 0.07f + 0.098f * (float)i, 0.26f, 0.125f + 0.098f * (float)i, 0.74f, 0.04f, 0.04f, 0.05f);
        PATH(p, 0.02f, 0.01f, 0.19f, 0.99f, 0.19f, 0.99f, 0.81f, 0.01f, 0.81f, 0.01f, 0.19f); return;
    case INK_NUMBER: {                                /* stencilled: 07, and a bar */
        const float c = 0.82f;
        static const float s7[][4] = { { 0.10f, 0.36f, 0.10f, 0.82f }, { 0.10f, 0.84f, 0.38f, 0.84f }, { 0.40f, 0.82f, 0.40f, 0.36f }, { 0.38f, 0.34f, 0.10f, 0.34f }, { 0.56f, 0.84f, 0.90f, 0.84f }, { 0.90f, 0.82f, 0.70f, 0.34f }, { 0.08f, 0.16f, 0.92f, 0.16f } };
        for (int i = 0; i < 7; i++) pad_line(p, s7[i][0], s7[i][1], s7[i][2], s7[i][3], 0.075f, 0.002f, c, c * 0.98f, c * 0.90f, 0.95f);
        pad_wear(p, 0.95f); return; }
    case INK_LITTER:                                  /* paper and splinters */
        for (int i = 0; i < 9; i++) for (int o = 0; o < 2; o++) {   /* the shadow of each, then the thing */
            float mx = 0.12f + 0.76f * h2(i, 1, 21) + (o ? 0.0f : 0.010f), my = 0.12f + 0.76f * h2(i, 2, 21) - (o ? 0.0f : 0.012f), a = 3.0f * h2(i, 3, 21), k = 0.40f + 0.20f * h2(i, 5, 21), c = cosf(a), n = sinf(a);
            int paper = i % 3 == 0; float l = paper ? 0.062f : 0.03f + 0.04f * h2(i, 4, 21), w = paper ? 0.045f : 0.008f;
            EACH(p) { AT(p); float s = (u - mx) * c + (v - my) * n, t = (v - my) * c - (u - mx) * n; if (fabsf(s) > l || fabsf(t) > w || (paper && s + t > l * 1.1f)) continue;
                int line = paper && fabsf(s) < l * 0.75f && fmodf(t + 1.0f, 0.016f) < 0.004f; float e = o ? (line ? 0.55f : 1.0f) * 255.0f : 10.0f;
                q[0] = u8(e * (o ? k * (paper ? 1.05f : 0.80f) : 1)); q[1] = u8(e * (o ? k * (paper ? 1.0f : 0.62f) : 1)); q[2] = u8(e * (o ? k * (paper ? 0.88f : 0.45f) : 1)); if (o || q[3] < 190) q[3] = o ? 255 : 190; }
        }
        return;
    default: return;
    }
}

/* ---- a truck ---- */
static void rivets(Pad *p, int n, float inset) {
    for (int i = 0; i < n; i++) for (int s = 0; s < 4; s++) {
        float a = inset + (1.0f - 2.0f * inset) * ((float)i + 0.5f) / (float)n, x = s < 2 ? a : s == 2 ? inset * 0.75f : 1.0f - inset * 0.75f, y = s < 2 ? (s ? inset * 0.75f : 1.0f - inset * 0.75f) : a;
        pad_shade(p, x, y - 0.006f, 0.024f, 0.024f, 0.30f); pad_shade(p, x - 0.004f, y + 0.005f, 0.014f, 0.014f, 1.9f);
    }
}
static void runs(Pad *p, int n) {                   /* rust that has run down from where it began */
    for (int i = 0; i < n; i++) {
        float x = h2(i, 61, p->seed), y = 0.35f + 0.62f * h2(i, 62, p->seed), l = 0.12f + 0.30f * h2(i, 63, p->seed), w = 0.012f + 0.028f * h2(i, 64, p->seed);
        pad_stain(p, x, y, w * 1.7f, w * 1.5f, 0.70f, 0.42f, 0.28f, 0.95f); pad_stain(p, x, y - l * 0.5f, w * 0.8f, l * 0.5f, 0.82f, 0.56f, 0.40f, 0.70f);
    }
}
static void chips(Pad *p, int n) {                  /* the paint is gone: grey steel, inked where it broke off */
    for (int i = 0; i < n; i++) {
        float cx = h2(i, 71, p->seed), cy = h2(i, 72, p->seed), r = 0.020f + 0.060f * h2(i, 73, p->seed) * h2(i, 74, p->seed);
        if (h2(i, 75, p->seed) < 0.6f) { if (h2(i, 76, p->seed) < 0.5f) cx = cx < 0.5f ? 0.03f : 0.97f; else cy = cy < 0.5f ? 0.03f : 0.97f; }   /* it goes at the edges first */
        EACH_IN(p, cx - 2.4f * r, cy - 2.4f * r, cx + 2.4f * r, cy + 2.4f * r) { AT(p);
            float dx = u - cx, dy = v - cy, d = sqrtf(dx * dx + dy * dy) / r + 1.1f * (noise(u * 26.0f, v * 26.0f, p->seed + 77) - 0.5f);
            if (d < 1.0f) { float l = 0.299f * (float)q[0] + 0.587f * (float)q[1] + 0.114f * (float)q[2]; q[0] = u8(l * 0.50f); q[1] = u8(l * 0.72f); q[2] = u8(l * 0.98f); }
            else if (d < 1.0f + 0.010f / r) mul(q, 0.34f, 0.34f, 0.34f); }
    }
}
static void paint_rig(Pad *p, int cell) {
    pad_fill(p, 0.80f, 0.20f, 0.05f);
    switch (cell) {
    case INK_PAINT: pad_mosaic(p, 24, 0.24f); runs(p, 9); chips(p, 26); pad_scratches(p, 14, 0.12f, 1.35f); pad_scratches(p, 9, 0.16f, 0.6f); PATH(p, W * 0.6f, 0.0f, 0.70f, 1.0f, 0.71f); rivets(p, 7, 0.06f); pad_edge(p, W, 1.6f); return;
    case INK_DOOR_PANEL:                             /* a cab door: its seam, its handle, a stripe, a step */
        pad_mosaic(p, 24, 0.22f);
        EACH(p) { AT(p); if (v > 0.40f && v < 0.52f) mul(q, 1.16f, 1.60f, 2.2f); else if (v > 0.36f && v < 0.38f) mul(q, 1.16f, 1.60f, 2.2f); }
        runs(p, 7); chips(p, 20);
        PATH(p, W, 0.12f, 0.08f, 0.12f, 0.92f, 0.20f, 0.96f, 0.80f, 0.96f, 0.88f, 0.88f, 0.88f, 0.08f, 0.12f, 0.08f);
        pad_shade(p, 0.76f, 0.58f, 0.09f, 0.035f, 0.25f); PATH(p, W * 0.8f, 0.68f, 0.60f, 0.84f, 0.60f); pad_scratches(p, 12, 0.14f, 1.35f); rivets(p, 6, 0.05f); pad_edge(p, W, 1.6f); return;
    case INK_RADIATOR:                               /* the grille: bars with the dark between them, some of them bent */
        EACH(p) { AT(p); float a = u * 11.0f + 0.5f * (noise(u * 3.0f, v * 4.0f, p->seed + 5) - 0.5f) * (v < 0.4f ? 1.6f : 0.4f), f = a - floorf(a); if (u < 0.07f || u > 0.93f || v < 0.06f || v > 0.94f) continue; if (f < 0.46f) mul(q, 0.10f, 0.10f, 0.12f); else if (f < 0.60f) mul(q, 1.3f, 1.3f, 1.3f); else if (f > 0.90f) mul(q, 0.55f, 0.55f, 0.55f); }
        pad_shade(p, 0.66f, 0.24f, 0.18f, 0.16f, 0.30f); rust(p, 5); PATH(p, W * 1.3f, 0.06f, 0.5f, 0.94f, 0.5f); pad_edge(p, W * 1.8f, 1.6f); return;
    case INK_TREAD:                                  /* lugs, a groove round the middle, mud */
        EACH(p) { AT(p); float a = u * 5.0f + (v < 0.5f ? v : 1.0f - v) * 1.6f, f = a - floorf(a), e = fabsf(v - 0.5f); if (f < 0.20f) mul(q, 0.22f, 0.22f, 0.24f); else if (f < 0.30f) mul(q, 1.3f, 1.3f, 1.3f); if (e < 0.035f) mul(q, 0.25f, 0.25f, 0.27f); }
        for (int i = 0; i < 4; i++) pad_stain(p, h2(i, 1, p->seed), h2(i, 2, p->seed), 0.12f, 0.10f, 1.7f, 1.4f, 1.05f, 0.6f);
        pad_edge(p, W, 1.2f); return;
    case INK_HUB:                                    /* the wheel from the side: rubber, rim, ten nuts */
        EACH(p) { AT(p); float dx = u - 0.5f, dy = v - 0.5f, d = sqrtf(dx * dx + dy * dy);
            if (d > 0.30f) { float a = atan2f(dy, dx) * 3.8197f, f = a - floorf(a); mul(q, 0.30f, 0.30f, 0.32f); if (d > 0.43f && f < 0.3f) mul(q, 0.5f, 0.5f, 0.5f); }
            else if (d > 0.275f) mul(q, 0.20f, 0.20f, 0.22f); else if (d > 0.235f) mul(q, 1.35f, 1.35f, 1.35f); else if (d < 0.075f) mul(q, 1.2f, 1.2f, 1.2f); else if (d < 0.090f) mul(q, 0.2f, 0.2f, 0.2f); else mul(q, 0.78f, 0.74f, 0.70f); }
        for (int i = 0; i < 10; i++) { float a = 0.62832f * (float)i; pad_shade(p, 0.5f + 0.165f * cosf(a), 0.5f + 0.165f * sinf(a), 0.030f, 0.030f, 0.22f); pad_shade(p, 0.496f + 0.165f * cosf(a), 0.506f + 0.165f * sinf(a), 0.014f, 0.014f, 2.2f); }
        rust(p, 4); return;
    case INK_FRAME: pad_mosaic(p, 20, 0.40f); rust(p, 6); pad_scratches(p, 10, 0.08f, 1.4f); PATH(p, W * 0.8f, 0.08f, 0.22f, 0.92f, 0.22f); PATH(p, W * 0.8f, 0.08f, 0.78f, 0.92f, 0.78f); pad_shade(p, 0.5f, 0.5f, 0.16f, 0.16f, 0.45f); rivets(p, 4, 0.07f); pad_edge(p, W, 1.7f); return;
    case INK_HAZARD:                                 /* yellow, and the black on it */
        EACH(p) { AT(p); float a = (u + v * 0.8f) * 3.0f, f = a - floorf(a); if (f < 0.5f && noise(u * 14.0f, v * 14.0f, p->seed + 4) > 0.22f) mul(q, 0.13f, 0.13f, 0.15f); }
        chips(p, 16); pad_scratches(p, 16, 0.12f, 1.5f); runs(p, 4); pad_edge(p, W, 1.5f); return;
    case INK_SCREEN:                                 /* a windscreen that has been hit */
        pad_shade(p, 0.3f, 0.7f, 0.5f, 0.4f, 1.5f);
        PATH(p, W * 0.5f, 0.62f, 0.52f, 0.95f, 0.80f); PATH(p, W * 0.5f, 0.62f, 0.52f, 0.30f, 0.90f); PATH(p, W * 0.5f, 0.62f, 0.52f, 0.12f, 0.36f); PATH(p, W * 0.5f, 0.62f, 0.52f, 0.72f, 0.06f); PATH(p, W * 0.5f, 0.62f, 0.52f, 0.96f, 0.40f);
        PATH(p, W * 0.4f, 0.48f, 0.70f, 0.78f, 0.66f, 0.80f, 0.45f, 0.67f, 0.30f, 0.42f, 0.44f, 0.48f, 0.70f); pad_edge(p, W * 1.6f, 1.2f); return;
    case INK_BODYWORK:                               /* a car's paint: lit from above, dusty along the bottom, a few scratches */
        pad_mosaic(p, 20, 0.10f); EACH(p) { AT(p); float k = 0.86f + 0.20f * v; mul(q, k, k, k); }
        for (int i = 0; i < 5; i++) pad_stain(p, h2(i, 1, p->seed), 0.02f, 0.16f, 0.12f, 0.74f, 0.70f, 0.64f, 0.7f);
        pad_scratches(p, 7, 0.10f, 1.25f); pad_scratches(p, 5, 0.12f, 0.75f); pad_edge(p, W * 0.42f, 1.35f); return;
    case INK_GLASS:                                  /* a window: dark, the sky in the top of it, two bars of light across */
        EACH(p) { AT(p); float k = 0.34f + 0.62f * v * v, a = u * 0.9f + v * 0.55f + 0.02f * (noise(u * 6.0f, v * 6.0f, p->seed) - 0.5f); mul(q, k, k, k);
            if ((a > 0.62f && a < 0.80f) || (a > 0.85f && a < 0.89f)) mul(q, 1.75f, 1.75f, 1.70f); }
        pad_edge(p, W * 0.9f, 1.0f); return;
    case INK_ALLOY:                                  /* a road wheel from the side: rubber, a rim, five spokes */
        EACH(p) { AT(p); float dx = u - 0.5f, dy = v - 0.5f, d = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx) * 0.7957747f, f = fabsf(a - floorf(a) - 0.5f) * 2.0f;
            if (d > 0.325f) { mul(q, 0.24f, 0.24f, 0.25f); if (d > 0.40f && d < 0.415f) mul(q, 1.8f, 1.8f, 1.8f); }
            else if (d > 0.305f) mul(q, 0.12f, 0.12f, 0.13f); else if (d > 0.262f) mul(q, 1.05f, 1.06f, 1.08f);
            else if (d < 0.065f) mul(q, 0.80f, 0.80f, 0.82f); else if (d < 0.080f) mul(q, 0.16f, 0.16f, 0.17f);
            else { float in = 0.30f + 0.10f * d / 0.26f; if (f < in) mul(q, 0.98f, 0.99f, 1.01f); else if (f < in + 0.13f) mul(q, 0.16f, 0.16f, 0.17f); else mul(q, 0.24f, 0.23f, 0.23f); } }
        rust(p, 2); return;
    case INK_LAMP:                                   /* a lens: ribs, and brighter in the middle */
        EACH(p) { AT(p); float a = u * 7.0f, f = a - floorf(a); if (f < 0.16f) mul(q, 0.78f, 0.78f, 0.78f); }
        pad_shade(p, 0.5f, 0.5f, 0.5f, 0.5f, 1.22f); pad_edge(p, W * 1.6f, 1.0f); return;
    case INK_RAM: pad_shade(p, 0.36f, 0.5f, 0.13f, 0.9f, 1.8f); pad_shade(p, 0.80f, 0.5f, 0.22f, 0.9f, 0.45f); PATH(p, W * 1.4f, 0.0f, 0.62f, 1.0f, 0.62f); PATH(p, W, 0.0f, 0.55f, 1.0f, 0.55f); pad_scratches(p, 8, 0.08f, 0.6f); pad_edge(p, W, 1.3f); return;
    case INK_CHROME: pad_shade(p, 0.5f, 0.74f, 0.7f, 0.18f, 1.6f); pad_shade(p, 0.5f, 0.42f, 0.7f, 0.14f, 0.55f); rust(p, 6); pad_scratches(p, 12, 0.10f, 1.5f); pad_shade(p, 0.24f, 0.5f, 0.12f, 0.2f, 0.6f); pad_edge(p, W, 1.6f); return;
    case INK_LOUVRE:
        for (int i = 0; i < 7; i++) { float at = 0.08f + 0.125f * (float)i; EACH(p) { AT(p); if (u < 0.12f || u > 0.88f) continue; if (v > at && v < at + 0.062f) mul(q, 0.14f, 0.14f, 0.16f); else if (v >= at + 0.062f && v < at + 0.082f) mul(q, 1.5f, 1.5f, 1.5f); } }
        runs(p, 6); chips(p, 12); rivets(p, 5, 0.045f); pad_edge(p, W, 1.6f); return;
    default: pad_mosaic(p, 14, 0.34f); pad_shade(p, 0.4f, 0.6f, 0.4f, 0.5f, 1.15f); for (int i = 0; i < 5; i++) pad_stain(p, h2(i, 1, p->seed), h2(i, 2, p->seed), 0.12f, 0.16f, 0.5f, 0.48f, 0.46f, 0.7f); pad_edge(p, W, 1.3f); return;
    }
}

/* ---- the sheets ---- */
/* what ships are made of. u runs along them, v up */
static void drips(Pad *p, int n, float from, float r, float g, float b) {      /* rust and salt, down from a seam or a hole in it */
    for (int i = 0; i < n; i++) { float x = h2(i, 81, p->seed), l = 0.10f + 0.34f * h2(i, 82, p->seed), w = 0.007f + 0.016f * h2(i, 83, p->seed), y = from - 0.03f * h2(i, 84, p->seed); pad_stain(p, x, y - l * 0.5f, w, l * 0.6f, r, g, b, 0.30f + 0.45f * h2(i, 85, p->seed)); }
}
static void paint_sea(Pad *p, int cell) {
    pad_fill(p, 0.80f, 0.10f, 0.035f);
    switch (cell) {
    case SEA_PLATE:                                  /* welded plates: a seam along and one down, dished a little between their frames */
        EACH(p) { AT(p); float f = u * 4.0f, d = f - floorf(f), k = 1.0f + 0.055f * sinf(d * 6.2832f) + 0.03f * sinf(v * 6.2832f); mul(q, k, k, k); float e = fminf(fabsf(v - 0.5f), fminf(v, 1.0f - v)); k = 0.62f + 0.38f * sm(0.002f, 0.010f, e); if (u < 0.008f || u > 0.992f) k *= 0.70f; mul(q, k, k, k); }
        drips(p, 7, 0.98f, 0.86f, 0.62f, 0.44f); drips(p, 4, 0.49f, 0.84f, 0.60f, 0.44f); pad_scratches(p, 7, 0.16f, 1.12f); return;
    case SEA_RED:                                    /* under the waterline: scuffed, a beard of weed where the sea keeps it wet */
        EACH(p) { AT(p); float k = 0.90f + 0.22f * noise(u * 7.0f, v * 5.0f, p->seed + 3); mul(q, k, k * (1.0f + 0.10f * (1 - v)), k); float w = 0.18f + 0.13f * noise(u * 14.0f, 1.0f, p->seed + 5) + 0.05f * h2(x / 3, 9, p->seed); if (v < w) { float g = 0.55f + 0.3f * (v / w); mul(q, g * 0.72f, g * 1.35f, g * 0.9f); } if (fabsf(v - 0.62f) < 0.006f) mul(q, 0.75f, 0.75f, 0.75f); }
        drips(p, 5, 0.96f, 0.80f, 0.70f, 0.60f); return;
    case SEA_DECK:                                   /* paint with sand in it, walked through to the primer in places */
        EACH(p) { AT(p); float k = 0.94f + 0.12f * h2(x, y, p->seed + 6), w = noise(u * 3.0f, v * 3.0f, p->seed + 7); mul(q, k, k, k); if (w > 0.62f) { float g = sm(0.62f, 0.80f, w) * 0.5f; mul(q, 1.0f + 0.20f * g, 1.0f - 0.10f * g, 1.0f - 0.26f * g); } float e = fminf(fminf(u, 1.0f - u), fminf(v, 1.0f - v)); if (e < 0.010f) mul(q, 0.74f, 0.74f, 0.74f); }
        for (int i = 0; i < 5; i++) pad_stain(p, h2(i, 1, p->seed), h2(i, 2, p->seed), 0.05f + 0.06f * h2(i, 3, p->seed), 0.05f, 0.78f, 0.62f, 0.50f, 0.5f); pad_scratches(p, 12, 0.10f, 0.82f); return;
    case SEA_PLANK:                                  /* narrow boards, pitch between them, bleached unevenly */
        EACH(p) { AT(p); float a = u * 9.0f, i = floorf(a), f = a - i, k = 0.86f + 0.26f * h2((int)i, 3, p->seed) + 0.10f * (noise(i * 3.0f, v * 16.0f, p->seed + 4) - 0.5f) + 0.06f * (noise(u * 90.0f, v * 7.0f, p->seed + 5) - 0.5f); mul(q, k, k, k * 0.98f); if (f < 0.09f || f > 0.93f) mul(q, 0.36f, 0.33f, 0.32f); float b = v + h2((int)i, 5, p->seed), e = b - floorf(b); if (e < 0.008f) mul(q, 0.40f, 0.38f, 0.36f); else if (e < 0.030f && fabsf(f - 0.3f) < 0.05f) mul(q, 0.5f, 0.5f, 0.5f); }
        return;
    case SEA_STRAKE:                                 /* a painted wooden side: boards along it, their edges in shadow */
        EACH(p) { AT(p); float a = v * 5.0f, i = floorf(a), f = a - i, k = 0.95f + 0.08f * h2((int)i, 7, p->seed) + 0.10f * (f - 0.5f); mul(q, k, k, k); if (f < 0.07f) mul(q, 0.62f, 0.62f, 0.62f); float b = u * 1.0f + 0.37f * i, e = b - floorf(b); if (e < 0.006f) mul(q, 0.66f, 0.66f, 0.66f); float g = noise(u * 30.0f, v * 4.0f, p->seed + 8); if (g > 0.80f) mul(q, 0.86f, 0.80f, 0.74f); }
        drips(p, 4, 0.99f, 0.78f, 0.70f, 0.62f); return;
    case SEA_BOX:                                    /* corrugated, in its frame, dented, its number painted over */
        EACH(p) { AT(p); float a = u * 17.0f, f = a - floorf(a), k = f < 0.36f ? 1.10f : f < 0.50f ? 0.70f : f < 0.86f ? 0.90f : 1.22f; if (u > 0.025f && u < 0.975f && v > 0.05f && v < 0.95f) mul(q, k, k, k); else { float e = fminf(fminf(u, 1.0f - u) * 1.0f, fminf(v, 1.0f - v)); k = e < 0.008f ? 0.45f : 1.0f; mul(q, k, k, k); } }
        pad_shade(p, 0.20f + 0.6f * h2(1, 1, p->seed), 0.4f, 0.10f, 0.18f, 0.80f); pad_rect(p, 0.72f, 0.72f, 0.93f, 0.83f, 0.86f, 0.86f, 0.84f); drips(p, 8, 0.94f, 0.72f, 0.50f, 0.36f); pad_scratches(p, 8, 0.12f, 1.3f); return;
    case SEA_BOXEND:                                 /* its doors: four bars, eight brackets */
        EACH(p) { AT(p); float e = fminf(fminf(u, 1.0f - u), fminf(v, 1.0f - v)); if (e < 0.05f) mul(q, 0.86f, 0.86f, 0.86f); if (e < 0.012f || fabsf(u - 0.5f) < 0.008f || fabsf(e - 0.05f) < 0.005f) mul(q, 0.40f, 0.40f, 0.40f); for (int i = 0; i < 4; i++) { float c = (i < 2 ? 0.17f + 0.20f * (float)i : 0.63f + 0.20f * (float)(i - 2)), d = fabsf(u - c); if (d < 0.013f) mul(q, 1.28f, 1.28f, 1.28f); else if (d < 0.022f) mul(q, 0.5f, 0.5f, 0.5f); if (d < 0.034f && (fabsf(v - 0.14f) < 0.02f || fabsf(v - 0.42f) < 0.02f || fabsf(v - 0.86f) < 0.02f)) mul(q, 0.7f, 0.7f, 0.7f); } }
        drips(p, 5, 0.90f, 0.72f, 0.50f, 0.36f); return;
    case SEA_SAIL:                                   /* cloths sewn together, the seams double, three rows of reef points, sun through it */
        EACH(p) { AT(p); float a = v * 7.0f + 0.22f * u, f = a - floorf(a), k = 1.02f + 0.10f * noise(u * 2.0f, v * 3.0f, p->seed + 3); mul(q, k, k, k * 0.98f); if (f < 0.030f || (f > 0.055f && f < 0.075f)) mul(q, 0.84f, 0.83f, 0.80f); if (v < 0.42f && fabsf(f - 0.5f) < 0.05f) { float b = u * 9.0f, g = b - floorf(b); if (g < 0.10f) mul(q, 0.55f, 0.52f, 0.48f); } if (u < 0.012f || u > 0.988f || v < 0.012f) mul(q, 0.68f, 0.66f, 0.62f); }
        pad_stain(p, 0.3f, 0.2f, 0.12f, 0.08f, 0.90f, 0.84f, 0.74f, 0.6f); return;
    case SEA_GLASS: EACH(p) { AT(p); float a = u + v * 0.6f, k = 0.55f + 0.50f * v + (a > 0.72f && a < 0.86f ? 0.38f : a > 0.92f && a < 0.96f ? 0.22f : 0.0f), e = fminf(fminf(u, 1.0f - u), fminf(v, 1.0f - v)); if (e < 0.05f) k = 0.30f; mul(q, k, k, k); } return;
    case SEA_WALL:                                   /* a deckhouse: big sheets, a seam, a bracket's rust */
        EACH(p) { AT(p); float e = fminf(u, 1.0f - u), k = 1.0f + 0.05f * (noise(u * 4.0f, v * 3.0f, p->seed + 4) - 0.5f); mul(q, k, k, k); if (e < 0.007f || v < 0.010f) mul(q, 0.72f, 0.72f, 0.72f); else if (v > 0.955f) mul(q, 1.07f, 1.07f, 1.07f); else if (v > 0.945f) mul(q, 0.70f, 0.70f, 0.70f); }
        drips(p, 4, 0.94f, 0.88f, 0.70f, 0.54f); return;
    case SEA_PORTS:                                  /* the same with two windows in it */
        EACH(p) { AT(p); float e = fminf(u, 1.0f - u); if (e < 0.007f || v < 0.010f) mul(q, 0.72f, 0.72f, 0.72f); else if (v > 0.955f) mul(q, 1.07f, 1.07f, 1.07f); else if (v > 0.945f) mul(q, 0.70f, 0.70f, 0.70f);
            for (int i = 0; i < 2; i++) { float dx = fabsf(u - 0.27f - 0.46f * (float)i) - 0.075f, dy = fabsf(v - 0.56f) - 0.12f, d = dx > 0 && dy > 0 ? sqrtf(dx * dx + dy * dy) : fmaxf(dx, dy); if (d < 0.012f) { float a = (u - 0.27f - 0.46f * (float)i) + (v - 0.56f) * 0.5f, k = 0.18f + (a > 0.0f && a < 0.045f ? 0.24f : 0.0f) + 0.10f * (v - 0.44f); mul(q, k * 0.85f, k, k * 1.12f); } else if (d < 0.030f) mul(q, 0.70f, 0.70f, 0.70f); else if (d < 0.042f) mul(q, 1.14f, 1.14f, 1.14f); } }
        drips(p, 3, 0.42f, 0.86f, 0.66f, 0.50f); return;
    case SEA_GEL: EACH(p) { AT(p); float k = 1.0f + 0.10f * (v - 0.5f) + (v > 0.70f && v < 0.76f ? 0.16f : 0.0f); mul(q, k, k, k); float e = fminf(fminf(u, 1.0f - u), fminf(v, 1.0f - v)); if (e < 0.006f) mul(q, 0.80f, 0.80f, 0.80f); } pad_scratches(p, 3, 0.10f, 0.92f); return;
    case SEA_VENT: EACH(p) { AT(p); float e = fminf(fminf(u, 1.0f - u), fminf(v, 1.0f - v)); if (e < 0.02f) { mul(q, 0.5f, 0.5f, 0.5f); continue; } if (e < 0.09f) continue; float a = v * 9.0f, f = a - floorf(a); if (f < 0.45f) mul(q, 0.26f, 0.27f, 0.30f); else if (f < 0.60f) mul(q, 1.2f, 1.2f, 1.2f); } drips(p, 4, 0.9f, 0.76f, 0.54f, 0.40f); return;
    case SEA_NET: EACH(p) { AT(p); float a = (u + v) * 13.0f + 0.4f * noise(u * 6.0f, v * 6.0f, p->seed), b = (u - v) * 13.0f + 0.4f * noise(u * 6.0f, v * 6.0f, p->seed + 1), f = fabsf(a - floorf(a) - 0.5f), g = fabsf(b - floorf(b) - 0.5f), k = f > 0.36f || g > 0.36f ? 1.15f : 0.42f; mul(q, k, k, k); } return;
    case SEA_HAZARD: EACH(p) { AT(p); float a = (u + v * 0.8f) * 4.0f, f = a - floorf(a); if (f < 0.5f) mul(q, 0.16f, 0.16f, 0.18f); } pad_scratches(p, 10, 0.12f, 1.3f); return;
    default: EACH(p) { AT(p); float e = fminf(fminf(u, 1.0f - u), fminf(v, 1.0f - v)); if (e < 0.012f) mul(q, 0.80f, 0.80f, 0.80f); } return;
    }
}

static const struct { int across, up, cells; } SHEET[INK_SHEETS] = { { 8, 4, INK_BODY_CELLS }, { 4, 2, INK_GUN_CELLS }, { 4, 4, INK_CITY_CELLS }, { 4, 4, INK_RIG_CELLS }, { 4, 4, INK_SEA_CELLS } };
static ProcTexture g_sheet[INK_SHEETS];
static int g_ready, g_on = -1, g_hull, g_flip, g_square;
static int baking(void);
static float g_light = 1.0f, g_fat;

void ink_init(void) {
    if (g_ready) return;
    g_ready = -1;
    for (int s = 0; s < INK_SHEETS; s++) {
        int across = SHEET[s].across, up = SHEET[s].up, n = 1024 / across, cells = SHEET[s].cells;
        ProcTexture *t = &g_sheet[s];
        if (!proc_tex_create(t, 1024, n * up)) return;
        memset(t->pixels, 0, (size_t)t->width * (size_t)t->height * 4u);
        for (int c = 0; c < cells; c++) { Pad p = { t, (c % across) * n, (c / across) * n, n, 0x1d3 + c * 131 + s * 7919 }; if (s == INK_SHEET_BODY) paint_body(&p, c); else if (s == INK_SHEET_GUN) paint_gun(&p, c); else if (s == INK_SHEET_RIG) paint_rig(&p, c); else if (s == INK_SHEET_SEA) paint_sea(&p, c); else paint_city(&p, c); }
        proc_tex_upload(t);
        free(t->pixels); t->pixels = NULL;
    }
    g_ready = 1;
}

void ink_begin(int sheet, float light) {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    g_on = g_ready == 1 ? sheet : -1; g_light = light; g_hull = 0; g_flip = 0; g_square = 0;
    if (g_on >= 0) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_sheet[sheet].tex_id); glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.45f); }
    else glDisable(GL_TEXTURE_2D);
}
void ink_end(void) { if (g_on >= 0) glBindTexture(GL_TEXTURE_2D, 0); g_on = -1; g_hull = 0; g_flip = 0; glPopAttrib(); }
void ink_square(int on) { g_square = on; }
void ink_hull(int on, float width) {
    g_hull = on; g_fat = width;
    if (g_on < 0 || baking()) return;
    if (on) { glDisable(GL_TEXTURE_2D); glDisable(GL_ALPHA_TEST); } else { glEnable(GL_TEXTURE_2D); glEnable(GL_ALPHA_TEST); }
}
int ink_in_hull(void) { return g_hull; }
void ink_light(float light) { g_light = light; }
void ink_mirror(int on) { g_flip = on; }
float ink_distance(void) { float m[16]; glGetFloatv(GL_MODELVIEW_MATRIX, m); return sqrtf(m[12] * m[12] + m[13] * m[13] + m[14] * m[14]); }

unsigned ink_sheet(int sheet) { return g_ready == 1 ? g_sheet[sheet].tex_id : 0; }
void ink_cell_uv(int sheet, int cell, float u, float v) {   /* a half texel in, so a neighbour never bleeds over */
    int across = SHEET[sheet].across, up = SHEET[sheet].up;
    u = 0.006f + 0.988f * u; v = 0.006f + 0.988f * v;
    glTexCoord2f(((float)(cell % across) + u) / (float)across, ((float)(cell / across) + v) / (float)up);
}
static void uv(int cell, float u, float v) { ink_cell_uv(g_on >= 0 ? g_on : 0, cell, u, v); }
static float shade(float x, float y, float z) {
    if (g_light < 0.0f) return 1.0f;
    float l = x * x + y * y + z * z;
    if (l < 1e-9f) return g_light;
    return g_light * (x * x * 0.86f + z * z * (z > 0 ? 1.0f : 0.78f) + y * y * (y > 0 ? 1.14f : 0.56f)) / l;
}

/* ---- kept bars ---- */
static struct { InkVert *out; int n, most, was_on; float m[16]; } g_bake;
void ink_bake_begin(int sheet, InkVert *out, int most) {
    static const float still[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    g_bake.out = out; g_bake.n = 0; g_bake.most = most; g_bake.was_on = g_on; memcpy(g_bake.m, still, sizeof still); g_on = sheet; g_hull = 0; g_flip = 0; g_square = 0; g_light = 1.0f;
}
static int baking(void) { return g_bake.out != NULL; }
void ink_bake_at(const float m[16]) { memcpy(g_bake.m, m, sizeof g_bake.m); }
int  ink_bake_count(void) { return g_bake.n; }
void ink_bake_end(void) { g_bake.out = NULL; g_on = g_bake.was_on; g_hull = 0; }
static void baked(const float *p, int cell, float u, float v, const float rgb[3], float s) {
    if (g_bake.n >= g_bake.most) { g_bake.n = g_bake.most + 1; return; }
    InkVert *q = &g_bake.out[g_bake.n++]; int across = SHEET[g_on].across, up = SHEET[g_on].up; memcpy(q->at, p, 12);
    q->uv[0] = ((float)(cell % across) + 0.006f + 0.988f * u) / (float)across; q->uv[1] = ((float)(cell / across) + 0.006f + 0.988f * v) / (float)up;
    for (int i = 0; i < 3; i++) { float c = rgb[i] * s * 255.0f; q->rgb[i] = (unsigned char)(c > 255 ? 255 : c < 0 ? 0 : c); } q->rgb[3] = 255;
}
/* four corners round, each with its place in the cell and its light */
static void bake_quad(const float *const p[4], const float uv4[4][2], int cell, const float rgb[3], const float s[4]) { static const unsigned char q[6] = { 0, 1, 2, 0, 2, 3 }; for (int i = 0; i < 6; i++) baked(p[q[i]], cell, uv4[q[i]][0], uv4[q[i]][1], rgb, s[q[i]]); }
static void bake_bar(int axis, float cx, float cc, float t0, float t1, float w0, float d0, float w1, float d1, float ox, float oc, float cut, InkCells cells, const float rgb[3]) {
    const float e = g_hull ? g_fat : 0.0f, tone = 1.25f, *m = g_bake.m; float ring[2][8][3], in[2][8][2]; t0 -= e; t1 += e;
    for (int k = 0; k < 2; k++) {
        float hw = (k ? w1 : w0) * 0.5f + e, hd = (k ? d1 : d0) * 0.5f + e, c = cut * 0.58f * (hw < hd ? hw : hd), x = cx + (k ? ox : 0), mid = cc + (k ? oc : 0), t = k ? t1 : t0;
        const float a[8] = { -hw + c, hw - c, hw, hw, hw - c, -hw + c, -hw, -hw }, b[8] = { hd, hd, hd - c, -hd + c, -hd, -hd, -hd + c, hd - c };
        for (int i = 0; i < 8; i++) {
            const float p[3] = { x + a[i], axis == 1 ? t : mid + b[i], axis == 1 ? mid + b[i] : t }; in[k][i][0] = 0.5f + 0.5f * a[i] / (hw > 1e-5f ? hw : 1.0f); in[k][i][1] = 0.5f + 0.5f * b[i] / (hd > 1e-5f ? hd : 1.0f);
            for (int r = 0; r < 3; r++) ring[k][i][r] = m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r];
        }
    }
    float mid[3] = { 0, 0, 0 }; for (int i = 0; i < 8; i++) for (int r = 0; r < 3; r++) mid[r] += (ring[0][i][r] + ring[1][i][r]) / 16.0f;
    for (int f = 0; f < 8 + 6; f++) {
        const float *P[4]; float u[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } }; int cell = f == 0 ? cells.front : f == 4 ? cells.back : cells.side;
        if (f < 8) { if ((f & 1) && cut <= 0.0f) continue; P[0] = ring[0][f]; P[1] = ring[0][(f + 1) & 7]; P[2] = ring[1][(f + 1) & 7]; P[3] = ring[1][f]; }
        else { static const unsigned char q[3][4] = { { 0, 1, 4, 5 }, { 1, 2, 3, 4 }, { 0, 5, 6, 7 } }; int k = (f - 8) / 3, j = (f - 8) % 3; cell = cells.cap; if (j && cut <= 0.0f) continue; if ((k ? w1 : w0) < 0.0016f || (k ? d1 : d0) < 0.0016f) continue; for (int i = 0; i < 4; i++) { P[i] = ring[k][q[j][i]]; memcpy(u[i], in[k][q[j][i]], 8); } }
        float a[3], b[3], n[3], o = 0; for (int r = 0; r < 3; r++) { a[r] = P[2][r] - P[0][r]; b[r] = P[3][r] - P[1][r]; }      /* (its diagonals: an end may be a point) */
        n[0] = a[1] * b[2] - a[2] * b[1]; n[1] = a[2] * b[0] - a[0] * b[2]; n[2] = a[0] * b[1] - a[1] * b[0]; for (int r = 0; r < 3; r++) o += n[r] * (0.25f * (P[0][r] + P[1][r] + P[2][r] + P[3][r]) - mid[r]);
        if (o < 0) for (int r = 0; r < 3; r++) n[r] = -n[r];
        const float s = g_hull ? 1.0f : shade(n[0], n[1], n[2]) * tone, lo = f < 8 && g_light > 0 ? s * 0.86f : s, l[4] = { lo, lo, s, s }; bake_quad(P, u, cell, rgb, l);
    }
}
void ink_bar(int axis, float cx, float cc, float t0, float t1, float w0, float d0, float w1, float d1, float ox, float oc, float cut, InkCells cells, const float rgb[3]) {
    if (g_bake.out) { bake_bar(axis, cx, cc, t0, t1, w0, d0, w1, d1, ox, oc, cut, cells, rgb); return; }
    float e = g_hull ? g_fat : 0.0f, ring[2][8][3];
    const float tone = g_on >= 0 ? 1.25f : 1.0f;   /* a sheet's 0.8 is "as asked" */
    t0 -= e; t1 += e;
    if (g_square) cut = 0.0f;
    for (int k = 0; k < 2; k++) {
        float hw = (k ? w1 : w0) * 0.5f + e, hd = (k ? d1 : d0) * 0.5f + e, c = cut * 0.58f * (hw < hd ? hw : hd), x = cx + (k ? ox : 0), m = cc + (k ? oc : 0), t = k ? t1 : t0;
        const float a[8] = { -hw + c, hw - c, hw, hw, hw - c, -hw + c, -hw, -hw }, b[8] = { hd, hd, hd - c, -hd + c, -hd, -hd, -hd + c, hd - c };
        for (int i = 0; i < 8; i++) { ring[k][i][0] = x + a[i]; ring[k][i][1] = axis == 1 ? t : m + b[i]; ring[k][i][2] = axis == 1 ? m + b[i] : t; }
    }
    glBegin(GL_QUADS);
    for (int f = 0; f < 8; f++) {
        if ((f & 1) && cut <= 0.0f) continue;
        const float *A = ring[0][f], *B = ring[0][(f + 1) & 7], *C = ring[1][(f + 1) & 7], *D = ring[1][f];
        if (g_hull) { glVertex3fv(A); glVertex3fv(B); glVertex3fv(C); glVertex3fv(D); continue; }
        float px_ = B[0] - A[0], py = B[1] - A[1], pz = B[2] - A[2], qx = D[0] - A[0], qy = D[1] - A[1], qz = D[2] - A[2];
        if (px_ * px_ + py * py + pz * pz < 1e-8f) { px_ = C[0] - D[0]; py = C[1] - D[1]; pz = C[2] - D[2]; }
        float nx = py * qz - pz * qy, ny = pz * qx - px_ * qz, nz = px_ * qy - py * qx;
        if (axis == 2) { nx = -nx; ny = -ny; nz = -nz; }
        float s = shade(nx, ny, nz) * tone, lo = g_light < 0 ? s : s * 0.86f, r0 = rgb[0], g0 = rgb[1], b0 = rgb[2];
        int cell = f == 0 ? cells.front : f == 4 ? cells.back : cells.side, flip = g_flip && (f == 0 || f == 4);
        float u0 = flip ? 1.0f : 0.0f, u1 = 1.0f - u0;
        glColor3f(r0 * lo, g0 * lo, b0 * lo); uv(cell, u0, 0); glVertex3fv(A); uv(cell, u1, 0); glVertex3fv(B);
        glColor3f(r0 * s, g0 * s, b0 * s);    uv(cell, u1, 1); glVertex3fv(C); uv(cell, u0, 1); glVertex3fv(D);
    }
    for (int k = 0; k < 2; k++) {               /* the ends: an octagon is three quads */
        static const unsigned char q[3][4] = { { 0, 1, 4, 5 }, { 1, 2, 3, 4 }, { 0, 5, 6, 7 } };
        float hw = (k ? w1 : w0) * 0.5f + e, hd = (k ? d1 : d0) * 0.5f + e;
        if (hw < 0.004f || hd < 0.004f) continue;
        if (!g_hull) { float n = k ? 1.0f : -1.0f, s = shade(0, axis == 1 ? n : 0, axis == 1 ? 0 : n) * tone; glColor3f(rgb[0] * s, rgb[1] * s, rgb[2] * s); }
        for (int i = 0; i < (cut > 0.0f ? 3 : 1); i++) for (int j = 0; j < 4; j++) {
            const float *P = ring[k][q[i][j]];
            if (!g_hull) uv(cells.cap, 0.5f + 0.5f * (P[0] - cx - (k ? ox : 0)) / hw, 0.5f + 0.5f * ((axis == 1 ? P[2] : P[1]) - cc - (k ? oc : 0)) / hd);
            glVertex3fv(P);
        }
    }
    glEnd();
}
void ink_box(float cx, float cy, float cz, float w, float h, float d, int cell, float r, float g, float b) {
    const float c[3] = { r, g, b };
    InkCells k = { (unsigned char)cell, (unsigned char)cell, (unsigned char)cell, (unsigned char)cell };
    ink_bar(1, cx, cz, cy - h * 0.5f, cy + h * 0.5f, w, d, w, d, 0, 0, 0, k, c);
}
