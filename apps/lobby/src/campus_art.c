/* campus_art.c -- see campus_art.h. */
#include "campus_art.h"

#include <math.h>
#include <string.h>

/* ---- numbers that look like chance ------------------------------------------------------------------------------------------------------------ */
static unsigned mix(int x, int y, unsigned s) { unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ s * 83492791u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16); }
static float deal(int x, int y, unsigned s) { return (float)(mix(x, y, s) & 0xFFFFu) / 65535.0f; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float mixf(float a, float b, float t) { return a + (b - a) * t; }
static float step_(float a, float b, float v) { v = clampf((v - a) / (b - a), 0, 1); return v * v * (3 - 2 * v); }
/* smooth, n cells round, over its own edge again */
static float noise(float x, float y, int n, unsigned s) {
    int i = (int)floorf(x), j = (int)floorf(y); float u = x - (float)i, v = y - (float)j; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    #define W_(a) (((a) % n + n) % n)
    float a = deal(W_(i), W_(j), s), b = deal(W_(i + 1), W_(j), s), c = deal(W_(i), W_(j + 1), s), d = deal(W_(i + 1), W_(j + 1), s);
    #undef W_
    return mixf(mixf(a, b, u), mixf(c, d, u), v);
}
static float cloud(float x, float y, int n, unsigned s) { return 0.5f * noise(x * (float)n, y * (float)n, n, s) + 0.28f * noise(x * (float)n * 2, y * (float)n * 2, n * 2, s + 1) + 0.14f * noise(x * (float)n * 4, y * (float)n * 4, n * 4, s + 2) + 0.08f * noise(x * (float)n * 8, y * (float)n * 8, n * 8, s + 3); }
static void set(unsigned char *p, float r, float g, float b) { p[0] = (unsigned char)(clampf(r, 0, 1) * 255.0f); p[1] = (unsigned char)(clampf(g, 0, 1) * 255.0f); p[2] = (unsigned char)(clampf(b, 0, 1) * 255.0f); p[3] = 255; }

/* ---- floors and walls ----------------------------------------------------------------------------------------------------------------------------- */
void campus_art_texture(int kind, unsigned char *out) {
    enum { N = CAMPUS_TEX };
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        unsigned char *p = &out[(y * N + x) * 4]; float u = (float)x / N, v = (float)y / N, r = 1, g = 1, b = 1, fine = deal(x, y, 7u) - 0.5f;
        switch (kind) {
        case CTEX_MARBLE: {      /* black, with veins of white and a little gold; four slabs, each turned its own way */
            int sx = x * 2 / N, sy = y * 2 / N; float a = u + 0.31f * (float)sx, c = v + 0.17f * (float)sy, w = cloud(a, c, 4, 11u + (unsigned)(sx + sy * 2)), e = cloud(c, a, 5, 31u + (unsigned)(sx * 2 + sy));
            float vein = fabsf(w - 0.5f + 0.18f * sinf((a + c) * 6.2832f)), gold = fabsf(e - 0.47f + 0.12f * sinf((a - c) * 12.566f)); vein = vein < 0.030f ? 1 - vein / 0.030f : 0; gold = gold < 0.013f ? 1 - gold / 0.013f : 0;
            float k = 0.085f + 0.09f * (w - 0.35f) + 0.03f * fine; r = k + vein * 0.46f * e + gold * 0.42f; g = k + 0.004f + vein * 0.46f * e + gold * 0.32f; b = k + 0.016f + vein * 0.48f * e + gold * 0.13f;
            int ex = x % (N / 2), ey = y % (N / 2); if (ex < 1 || ey < 1) { r = 0.42f; g = 0.33f; b = 0.18f; } } break;
        case CTEX_STONE: { int sx = x * 4 / N, sy = y * 4 / N; float t = 0.90f + 0.07f * deal(sx, sy, 3u), w = cloud(u, v, 6, 5u); r = g = b = t * (0.86f + 0.20f * w) + 0.05f * fine; g *= 0.985f; b *= 0.945f; int ex = x % (N / 4), ey = y % (N / 4); if (ex < 1 || ey < 1) { r *= 0.72f; g *= 0.72f; b *= 0.72f; } } break;
        case CTEX_CARPET: {      /* a woven pattern: rings that touch, and what is left between them */
            float a = u * 4, c = v * 4, dx = a - floorf(a) - 0.5f, dy = c - floorf(c) - 0.5f, d = sqrtf(dx * dx + dy * dy), e = sqrtf((fabsf(dx) - 0.5f) * (fabsf(dx) - 0.5f) + (fabsf(dy) - 0.5f) * (fabsf(dy) - 0.5f)); float ring = fabsf(d - 0.44f) < 0.035f || fabsf(e - 0.44f) < 0.035f ? 1.0f : 0.0f, dot = d < 0.09f ? 1.0f : 0.0f;
            float w = 0.78f + 0.10f * (float)((x + y) & 1) + 0.16f * fine; r = g = b = w; if (ring > 0) { r *= 1.22f; g *= 1.12f; b *= 0.86f; } if (dot > 0) { r *= 1.3f; g *= 0.95f; b *= 0.7f; } } break;
        case CTEX_BOARDS: {      /* herringbone */
            const int B = 32, L = 128; int q = x + y, s = x - y + 4 * N, band = (q / L) & 1; int i = band ? s : q, c; (void)i; int col = (x / B + (y / B)) % 4; c = col < 2; int bx = c ? x : y, by = c ? y : x; int id = c ? (y / B) * 7 + (x / B + y / B) / 4 : 100 + (x / B) * 7 + (x / B + y / B) / 4; (void)band; (void)s; (void)by;
            float t = 0.72f + 0.26f * deal(id, c, 9u), grain = noise((float)bx * 0.10f, (float)by * 1.4f, 1024, 13u + (unsigned)(id & 7)); t *= 0.86f + 0.20f * grain; r = t * 1.04f; g = t * 0.78f; b = t * 0.52f; int edge = c ? (y % B) : (x % B); if (edge < 1) { r *= 0.5f; g *= 0.5f; b *= 0.5f; } } break;
        case CTEX_DANCE: { int ex = x % 64, ey = y % 64; float d = fmaxf(fabsf((float)ex - 31.5f), fabsf((float)ey - 31.5f)) / 32.0f; float k = d > 0.94f ? 0.10f : 1.0f - 0.45f * d * d; r = g = b = k; } break;
        case CTEX_TILES: { int ex = x % 32, ey = y % 32; float t = 0.93f + 0.05f * deal(x / 32, y / 32, 4u) + 0.02f * fine; r = t; g = t; b = t * 0.99f; if (ex < 2 || ey < 2) { r = 0.70f; g = 0.71f; b = 0.72f; } } break;
        case CTEX_PANEL: {      /* dark wood, in fields with a moulding round each */
            float gr = noise(u * 24.0f, v * 3.0f, 24, 21u), t = 0.70f + 0.22f * gr + 0.05f * fine; int ex = x % 128, ey = y; float dx = fminf((float)ex, 127.0f - (float)ex), dy = fminf((float)ey, 255.0f - (float)ey), d = fminf(dx, dy); if (d < 14) t *= 0.86f; else if (d < 18) t *= 1.34f; else if (d < 21) t *= 0.62f; r = t; g = t * 0.66f; b = t * 0.42f; } break;
        case CTEX_PLASTER: { float w = cloud(u, v, 5, 41u); r = g = b = 0.93f + 0.09f * (w - 0.5f) + 0.035f * fine; } break;
        case CTEX_LIME: {      /* cut stone in courses */
            int row = y / 32, off = row & 1 ? 32 : 0, col = ((x + off) % N) / 64; float t = 0.86f + 0.10f * deal(col, row, 17u), w = cloud(u, v, 7, 19u); r = g = b = t * (0.90f + 0.16f * w) + 0.05f * fine; g *= 0.965f; b *= 0.885f; int ex = (x + off) % 64, ey = y % 32; if (ex < 2 || ey < 2) { r *= 0.70f; g *= 0.70f; b *= 0.70f; } else if (ey == 2 || ex == 2) { r *= 1.06f; g *= 1.06f; b *= 1.06f; } } break;
        case CTEX_BRICK: { int row = y / 16, off = row & 1 ? 16 : 0, col = ((x + off) % N) / 32; float t = 0.74f + 0.30f * deal(col, row, 23u) + 0.06f * fine; r = t; g = t * 0.52f; b = t * 0.42f; int ex = (x + off) % 32, ey = y % 16; if (ex < 2 || ey < 2) { r = 0.66f; g = 0.60f; b = 0.54f; } } break;
        case CTEX_BOOKS: {      /* five shelves of them, leaning here and there */
            int shelf = y * 5 / N, sy = y - shelf * N / 5, h = N / 5; float at = 0; int n = 0; float px = (float)x, lean = 0; static const float C[9][3] = { { 0.42f, 0.13f, 0.11f }, { 0.14f, 0.26f, 0.20f }, { 0.13f, 0.18f, 0.34f }, { 0.55f, 0.42f, 0.22f }, { 0.30f, 0.20f, 0.14f }, { 0.60f, 0.55f, 0.44f }, { 0.36f, 0.12f, 0.24f }, { 0.18f, 0.18f, 0.19f }, { 0.24f, 0.36f, 0.40f } };
            (void)lean; r = 0.09f; g = 0.06f; b = 0.045f; int up = h - sy;      /* up from the shelf's board: v runs down the texture */
            if (up <= 4) { r = 0.36f; g = 0.23f; b = 0.14f; }
            else for (at = 0; at < (float)N && n < 60; n++) { float w = 5.0f + 7.0f * deal(n, shelf, 51u), tall = (float)h * (0.62f + 0.28f * deal(n, shelf, 52u)); if (at + w > (float)N) w = (float)N - at; if (deal(n, shelf, 54u) > 0.93f) { at += w; continue; } if (px >= at && px < at + w) { if ((float)up < tall) { const float *c = C[mix(n, shelf, 53u) % 9u]; float e = (px - at) / w, sh = 0.62f + 0.75f * e * (1 - e) * 2.0f; r = c[0] * sh * 1.5f; g = c[1] * sh * 1.5f; b = c[2] * sh * 1.5f; int bu = up - 4; if ((bu > (int)(tall * 0.68f) && bu < (int)(tall * 0.68f) + 3) || (bu > 7 && bu < 9)) { r = 0.72f; g = 0.58f; b = 0.30f; } } break; } at += w; } } break;
        case CTEX_SLATE: { int row = y / 32, off = row & 1 ? 16 : 0, col = ((x + off) % N) / 32; float t = 0.66f + 0.28f * deal(col, row, 29u) + 0.05f * fine; int ex = (x + off) % 32, ey = y % 32; if (ex < 1 || ey < 2) t *= 0.55f; r = t * 0.93f; g = t; b = t * 1.05f; } break;
        default: break;
        }
        set(p, r, g, b);
    }
}

/* ---- the pictures ---------------------------------------------------------------------------------------------------------------------------------------- */
typedef struct { float r, g, b; } Ink;
static Ink ink(float r, float g, float b) { Ink k = { r, g, b }; return k; }
static Ink over(Ink a, Ink b, float t) { t = clampf(t, 0, 1); return ink(mixf(a.r, b.r, t), mixf(a.g, b.g, t), mixf(a.b, b.b, t)); }
static Ink hue(float t, float s, float v) { return ink(v * (1 - s + s * (0.5f + 0.5f * cosf(6.2832f * t))), v * (1 - s + s * (0.5f + 0.5f * cosf(6.2832f * (t - 0.333f)))), v * (1 - s + s * (0.5f + 0.5f * cosf(6.2832f * (t - 0.667f))))); }
static float disc(float x, float y, float cx, float cy, float r, float soft) { float d = hypotf(x - cx, y - cy); return 1 - step_(r - soft, r + soft, d); }
static float seg(float x, float y, float ax, float ay, float bx, float by) { float dx = bx - ax, dy = by - ay, t = clampf(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy + 1e-9f), 0, 1); return hypotf(x - ax - dx * t, y - ay - dy * t); }
#define SW 0.006f
static float line_(float x, float y, float ax, float ay, float bx, float by, float w) { return 1 - step_(w - SW, w + SW, seg(x, y, ax, ay, bx, by)); }

/* x to the right, y up, 0..1 */
static Ink paint(int n, float x, float y) {
    const float grain = deal((int)(x * 311), (int)(y * 307), 77u) - 0.5f; Ink c = { 0, 0, 0 };
    switch (n) {
    case 0: {      /* STANDING WAVE */
        float w = 0; static const float S[3][2] = { { 0.24f, 0.30f }, { 0.78f, 0.38f }, { 0.48f, 0.86f } }; for (int k = 0; k < 3; k++) w += sinf(hypotf(x - S[k][0], y - S[k][1]) * 78.0f); w /= 3; c = w > 0 ? over(ink(0.94f, 0.91f, 0.84f), ink(0.86f, 0.30f, 0.16f), w * 1.5f) : over(ink(0.94f, 0.91f, 0.84f), ink(0.06f, 0.17f, 0.30f), -w * 1.7f); } break;
    case 1: {      /* CITY, RAIN */
        float s = noise(x * 60, y * 3.0f, 60, 5u), t = noise(x * 13, 0.5f, 13, 6u); c = over(ink(0.05f, 0.08f, 0.15f), ink(0.25f, 0.33f, 0.44f), y * 0.8f + 0.25f * s); float roof = 0.30f + 0.38f * deal((int)(x * 11), 0, 8u); if (y < roof) c = over(c, ink(0.04f, 0.05f, 0.09f), 0.8f);
        int i = (int)(x * 44), j = (int)(y * 40); if (y < roof - 0.02f && y > 0.12f && deal(i, j, 9u) > 0.72f) { float fx = x * 44 - (float)i, fy = y * 40 - (float)j; if (fx > 0.2f && fx < 0.8f && fy > 0.25f && fy < 0.8f) c = over(c, deal(i, j, 10u) > 0.5f ? ink(1.0f, 0.78f, 0.36f) : ink(0.96f, 0.45f, 0.24f), 0.9f); }
        if (y < 0.12f) c = over(c, ink(0.95f, 0.62f, 0.26f), 0.65f * t * (0.4f + s)); c = over(c, ink(0.75f, 0.82f, 0.90f), s > 0.72f ? (s - 0.72f) * 1.3f : 0); } break;
    case 2: {      /* SEVEN SUNS */
        c = over(ink(0.98f, 0.55f, 0.28f), ink(0.30f, 0.09f, 0.26f), y); for (int k = 0; k < 7; k++) { float cx = 0.13f + 0.123f * (float)k, cy = 0.30f + 0.36f * sinf((float)k * 0.52f), r = 0.055f + 0.011f * (float)((k * 3) % 7); c = over(c, hue(0.02f + 0.022f * (float)k, 0.75f, 1.0f), disc(x, y, cx, cy, r, 0.004f)); } if (y < 0.16f) c = over(ink(0.09f, 0.05f, 0.14f), ink(0.75f, 0.32f, 0.22f), 0.5f * noise(x * 8, y * 90, 90, 3u)); } break;
    case 3: {      /* HOW A RIVER THINKS */
        float a = x, b = y; for (int k = 0; k < 9; k++) { float t = 6.2832f * cloud(a * 0.9f, b * 0.9f, 3, 14u); a -= 0.014f * cosf(t); b -= 0.014f * sinf(t); } float w = sinf((a * 1.3f + b * 2.1f) * 46.0f); c = over(ink(0.90f, 0.85f, 0.72f), ink(0.05f, 0.30f, 0.42f), step_(-0.2f, 0.5f, w)); c = over(c, ink(0.84f, 0.56f, 0.20f), step_(0.93f, 0.99f, w) * 0.9f); } break;
    case 4: {      /* PORTRAIT OF NOBODY */
        c = over(ink(0.18f, 0.30f, 0.30f), ink(0.36f, 0.46f, 0.38f), cloud(x, y, 4, 24u) * 1.2f); if (fabsf(x - 0.5f) < 0.32f * (0.5f + 0.9f * (0.32f - y)) + 0.08f && y < 0.32f) c = ink(0.13f, 0.11f, 0.15f);
        float hd = hypotf((x - 0.5f) / 0.20f, (y - 0.56f) / 0.27f); if (fabsf(x - 0.5f) < 0.07f && y > 0.22f && y < 0.45f) c = ink(0.72f, 0.48f, 0.34f); if (hd < 1) c = x < 0.5f + 0.03f * sinf(y * 20) ? ink(0.93f, 0.72f, 0.54f) : ink(0.74f, 0.42f, 0.34f); if (hd < 1.12f && y > 0.66f + 0.10f * sinf(x * 9)) c = ink(0.10f, 0.08f, 0.12f);
        if (disc(x, y, 0.42f, 0.57f, 0.034f, 0.003f) > 0.5f) c = ink(0.96f, 0.95f, 0.90f); if (disc(x, y, 0.425f, 0.565f, 0.015f, 0.003f) > 0.5f) c = ink(0.06f, 0.10f, 0.16f); if (line_(x, y, 0.55f, 0.57f, 0.63f, 0.575f, 0.008f) > 0.5f || line_(x, y, 0.45f, 0.42f, 0.56f, 0.435f, 0.008f) > 0.5f) c = ink(0.30f, 0.08f, 0.10f); if (line_(x, y, 0.505f, 0.58f, 0.53f, 0.49f, 0.006f) > 0.5f) c = ink(0.40f, 0.18f, 0.18f); } break;
    case 5: {      /* RED ROOM */
        float e = 0.02f * noise(x * 14, y * 14, 14, 33u); c = ink(0.44f, 0.05f, 0.06f); float a = step_(0.08f, 0.12f, x + e) * (1 - step_(0.88f, 0.92f, x + e)); c = over(c, ink(0.80f, 0.13f, 0.08f), a * step_(0.52f, 0.56f, y + e) * (1 - step_(0.90f, 0.94f, y + e))); c = over(c, ink(0.16f, 0.03f, 0.09f), a * step_(0.08f, 0.12f, y + e) * (1 - step_(0.44f, 0.48f, y + e))); c = over(c, ink(0.95f, 0.50f, 0.18f), 0.35f * a * step_(0.45f, 0.49f, y + e) * (1 - step_(0.50f, 0.53f, y + e))); } break;
    case 6: {      /* MITOSIS */
        float f = 0; static const float M[7][3] = { { 0.30f, 0.62f, 0.13f }, { 0.52f, 0.52f, 0.12f }, { 0.70f, 0.68f, 0.09f }, { 0.66f, 0.30f, 0.12f }, { 0.34f, 0.28f, 0.10f }, { 0.18f, 0.40f, 0.05f }, { 0.84f, 0.46f, 0.06f } }; float near_ = 9; for (int k = 0; k < 7; k++) { float d = hypotf(x - M[k][0], y - M[k][1]); f += M[k][2] * M[k][2] / (d * d + 1e-4f); if (d < near_) near_ = d; }
        c = over(ink(0.04f, 0.16f, 0.18f), ink(0.07f, 0.34f, 0.32f), cloud(x, y, 5, 61u)); c = over(c, ink(0.55f, 0.90f, 0.62f), step_(0.92f, 1.0f, f)); c = over(c, ink(0.16f, 0.62f, 0.50f), step_(1.25f, 1.5f, f)); c = over(c, ink(0.93f, 0.86f, 0.35f), step_(0.034f, 0.026f, near_)); } break;
    case 7: {      /* WINTER WHEAT */
        float hor = 0.46f + 0.03f * sinf(x * 5); if (y > hor) c = over(ink(0.86f, 0.85f, 0.80f), ink(0.50f, 0.60f, 0.70f), (y - hor) * 1.6f + 0.22f * noise(x * 5, y * 26, 26, 12u)); else { float t = (hor - y) / hor, s = noise(x * 60 / (0.4f + t), y * 90, 9999, 15u); c = over(ink(0.72f, 0.58f, 0.28f), ink(0.42f, 0.28f, 0.13f), t); c = over(c, ink(0.95f, 0.84f, 0.50f), s > 0.6f ? (s - 0.6f) * 2 : 0); } if (line_(x, y, 0.72f, hor - 0.01f, 0.72f, hor + 0.13f, 0.004f) > 0.4f || (disc(x, y, 0.72f, hor + 0.15f, 0.055f, 0.01f) * noise(x * 50, y * 50, 50, 2u) > 0.35f)) c = ink(0.13f, 0.12f, 0.11f); } break;
    case 8: {      /* THE DUCK, AT REST */
        c = y > 0.36f ? over(ink(0.96f, 0.74f, 0.42f), ink(0.42f, 0.62f, 0.68f), (y - 0.36f) * 1.5f) : over(ink(0.16f, 0.40f, 0.46f), ink(0.92f, 0.70f, 0.40f), 0.5f * noise(x * 6, y * 80, 80, 20u)); float body = hypotf((x - 0.46f) / 0.27f, (y - 0.38f) / 0.14f); if ((body < 1 && y > 0.29f) || (x < 0.26f && x > 0.14f && y > 0.38f && y < 0.38f + (0.27f - x) * 1.1f)) c = over(ink(0.98f, 0.83f, 0.22f), ink(0.82f, 0.55f, 0.10f), step_(0.45f, 0.28f, y)); if (disc(x, y, 0.65f, 0.60f, 0.115f, 0.003f) > 0.5f || (line_(x, y, 0.62f, 0.42f, 0.645f, 0.56f, 0.07f) > 0.5f)) c = over(ink(0.98f, 0.83f, 0.22f), ink(0.88f, 0.64f, 0.12f), step_(0.62f, 0.45f, y));
        if (hypotf((x - 0.79f) / 0.075f, (y - 0.585f) / 0.028f) < 1) c = ink(0.90f, 0.40f, 0.10f); if (disc(x, y, 0.685f, 0.63f, 0.016f, 0.003f) > 0.5f) c = ink(0.05f, 0.05f, 0.06f); if (hypotf((x - 0.42f) / 0.14f, (y - 0.40f) / 0.055f) < 1 && hypotf((x - 0.42f) / 0.13f, (y - 0.415f) / 0.050f) > 1) c = ink(0.70f, 0.42f, 0.08f); } break;
    case 9: {      /* JULIA, SLEEPING */
        float a = (x - 0.5f) * 2.7f, b = (y - 0.5f) * 2.7f; int k = 0; for (; k < 60 && a * a + b * b < 16; k++) { float t = a * a - b * b - 0.7269f; b = 2 * a * b + 0.1889f; a = t; } float m = (float)k + 1 - log2f(fmaxf(0.5f * log2f(a * a + b * b + 1e-6f), 0.01f)); c = k >= 60 ? ink(0.98f, 0.93f, 0.80f) : over(ink(0.05f, 0.04f, 0.14f), hue(0.62f + m * 0.018f, 0.65f, 0.95f), m / 30.0f); } break;
    case 10: {      /* TRUCHET NO. 4 */
        float a = x * 9, b = y * 9; int i = (int)a, j = (int)b; a -= (float)i; b -= (float)j; if (mix(i, j, 88u) & 1u) a = 1 - a; float d = fminf(fabsf(hypotf(a, b) - 0.5f), fabsf(hypotf(1 - a, 1 - b) - 0.5f)); c = over(ink(0.10f, 0.12f, 0.22f), ink(0.95f, 0.76f, 0.26f), step_(0.17f, 0.15f, d)); c = over(c, ink(0.88f, 0.22f, 0.24f), step_(0.06f, 0.045f, d)); } break;
    case 11: {      /* MOUNTAIN, BLUE */
        c = over(ink(0.96f, 0.90f, 0.82f), ink(0.70f, 0.82f, 0.90f), y); c = over(c, ink(1, 0.98f, 0.92f), disc(x, y, 0.70f, 0.74f, 0.065f, 0.004f)); for (int k = 0; k < 6; k++) { float h = 0.68f - 0.115f * (float)k + (0.17f - 0.018f * (float)k) * (cloud(x * 0.6f + 0.13f * (float)k, 0.37f, 3, 70u + (unsigned)k) - 0.5f) * 1.7f; if (y < h) c = over(ink(0.62f - 0.09f * (float)k, 0.74f - 0.09f * (float)k, 0.86f - 0.075f * (float)k), ink(0.93f, 0.92f, 0.90f), step_(0.10f, 0.0f, h - y) * 0.10f + 0.25f * step_(0.0f, 0.25f, h - y)); } } break;
    case 12: {      /* STAINED GLASS FOR A GARDEN */
        float d1 = 9, d2 = 9; int who = 0; for (int k = 0; k < 34; k++) { float d = hypotf(x - deal(k, 1, 91u), y - deal(k, 2, 91u)); if (d < d1) { d2 = d1; d1 = d; who = k; } else if (d < d2) d2 = d; } static const float P[5] = { 0.30f, 0.38f, 0.93f, 0.12f, 0.56f }; c = hue(P[who % 5] + 0.03f * deal(who, 3, 91u), 0.72f, 0.70f + 0.30f * deal(who, 4, 91u)); c = over(c, ink(1, 1, 0.9f), 0.35f * (0.12f - d1) / 0.12f); if (d2 - d1 < 0.011f) c = ink(0.05f, 0.05f, 0.06f); } break;
    case 13: {      /* STORM AT SEA */
        float t = cloud(x, y * 0.7f, 5, 96u); c = over(ink(0.22f, 0.26f, 0.32f), ink(0.68f, 0.70f, 0.68f), t * 1.3f - 0.1f); for (int k = 0; k < 7; k++) { float h = 0.50f - 0.075f * (float)k + 0.045f * sinf(x * (7.0f - 0.5f * (float)k) + (float)k * 2.1f) + 0.02f * sinf(x * 23 + (float)k * 4); if (y < h) { c = over(ink(0.09f, 0.24f, 0.30f), ink(0.03f, 0.10f, 0.16f), (float)k / 7); float f = h - y; if (f < 0.016f + 0.02f * noise(x * 30, (float)k, 30, 97u)) c = ink(0.88f, 0.92f, 0.90f); } }
        if (y > 0.44f && line_(x, y, 0.30f, 0.46f, 0.335f, 0.66f, 0.005f) > 0.4f) c = ink(0.12f, 0.09f, 0.07f); if (x > 0.315f && x < 0.42f && y > 0.51f && y < 0.66f - (x - 0.33f) * 1.4f) c = ink(0.95f, 0.90f, 0.78f); if (y > 0.43f && y < 0.47f && x > 0.25f - (y - 0.43f) && x < 0.40f + (y - 0.43f)) c = ink(0.40f, 0.12f, 0.08f); } break;
    case 14: {      /* ORBITS */
        c = ink(0.95f, 0.93f, 0.88f); for (int k = 0; k < 11; k++) { float a = 0.30f * (float)k, dx = x - 0.5f, dy = y - 0.5f, p = dx * cosf(a) + dy * sinf(a), q = -dx * sinf(a) + dy * cosf(a), r = hypotf(p / 0.42f, q / 0.15f); if (fabsf(r - 1) < 0.022f) c = k % 3 == 0 ? ink(0.82f, 0.22f, 0.16f) : ink(0.12f, 0.14f, 0.20f); float e = a * 2.3f + (float)k, ex = 0.5f + 0.42f * cosf(e) * cosf(a) - 0.15f * sinf(e) * sinf(a), ey = 0.5f + 0.42f * cosf(e) * sinf(a) + 0.15f * sinf(e) * cosf(a); if (hypotf(x - ex, y - ey) < 0.014f) c = ink(0.10f, 0.10f, 0.14f); } if (hypotf(x - 0.5f, y - 0.5f) < 0.045f) c = ink(0.94f, 0.66f, 0.12f); } break;
    case 15: {      /* GOLD, WITH HOLES */
        float t = cloud(x, y, 6, 101u), s = noise(x * 90, y * 90, 90, 102u); c = over(ink(0.76f, 0.56f, 0.20f), ink(1.0f, 0.88f, 0.52f), t * 1.4f - 0.2f + 0.3f * (s - 0.5f)); int i = (int)(x * 8), j = (int)(y * 8); if (fabsf(x * 8 - (float)i) < 0.03f || fabsf(y * 8 - (float)j) < 0.03f) c = over(c, ink(0.40f, 0.26f, 0.08f), 0.5f); float h = cloud(y, x, 4, 103u); c = over(c, ink(0.06f, 0.05f, 0.05f), step_(0.60f, 0.62f, h)); } break;
    case 16: {      /* ELEMENTS */
        float a = x * 9, b = y * 7; int i = (int)a, j = (int)b; a -= (float)i; b -= (float)j; int row = 6 - j, have = row == 0 ? i == 0 || i == 8 : row < 3 ? i < 1 || i > 4 : 1; c = ink(0.10f, 0.10f, 0.12f); if (have && a > 0.06f && a < 0.94f && b > 0.06f && b < 0.94f) { c = hue(i == 0 ? 0.02f : i > 6 ? 0.62f : i > 4 ? 0.33f : 0.11f, 0.55f, 0.92f - 0.05f * (float)row); if (b < 0.62f && b > 0.28f && a > 0.24f && a < 0.70f && deal(i * 9 + (int)(a * 7), j * 9 + (int)(b * 9), 111u) > 0.45f) c = ink(0.10f, 0.10f, 0.12f); } } break;
    case 17: {      /* MOTHLIGHT */
        float dx = fabsf(x - 0.5f), dy = y - 0.5f, r = hypotf(dx, dy), a = atan2f(dy, dx); float w1 = 0.40f * powf(fabsf(cosf(a - 0.55f)), 1.6f), w2 = 0.28f * powf(fabsf(cosf(a + 0.75f)), 1.4f), wing = fmaxf(a > -0.15f ? w1 : 0, a <= -0.1f ? w2 : 0); c = over(ink(0.95f, 0.88f, 0.66f), ink(0.12f, 0.10f, 0.18f), step_(0.05f, 0.66f, r)); if (r < wing) { float s = sinf(r * 60 + a * 3); c = over(ink(0.42f, 0.26f, 0.18f), ink(0.86f, 0.62f, 0.36f), 0.5f + 0.5f * s); if (disc(dx, dy, 0.20f, 0.13f, 0.045f, 0.004f) > 0.5f) c = ink(0.08f, 0.06f, 0.09f); if (disc(dx, dy, 0.20f, 0.13f, 0.022f, 0.004f) > 0.5f) c = ink(0.55f, 0.80f, 0.90f); } if (dx < 0.017f && fabsf(dy) < 0.16f) c = ink(0.16f, 0.10f, 0.08f); if (line_(dx, dy, 0.0f, 0.15f, 0.06f, 0.26f, 0.004f) > 0.4f) c = ink(0.16f, 0.10f, 0.08f); } break;
    case 18: {      /* THE LONG STREET */
        float dx = x - 0.56f, dy = y - 0.42f; c = over(ink(0.98f, 0.70f, 0.42f), ink(0.36f, 0.30f, 0.56f), clampf(dy * 2.0f, 0, 1)); float side = fabsf(dx), z = 0.05f / (side + 1e-3f); if (dy < 0 && -dy > side * 0.55f) { float d = 0.05f / (-dy + 1e-3f); c = over(ink(0.30f, 0.24f, 0.34f), ink(0.85f, 0.52f, 0.36f), clampf(d * 1.2f, 0, 1)); if (side < -dy * 0.03f && fmodf(d * 9, 1.0f) < 0.5f) c = ink(0.96f, 0.86f, 0.60f); }
        else if (side > 0.02f && dy < side * (1.0f + 0.5f * deal((int)(z * 14), dx > 0, 121u)) && dy > -side * 0.55f) { c = over(dx > 0 ? ink(0.26f, 0.15f, 0.26f) : ink(0.62f, 0.32f, 0.26f), ink(0.98f, 0.66f, 0.42f), clampf(z * 1.6f, 0, 0.75f)); float q = dy / side; if (fmodf(z * 30, 1.0f) > 0.55f && fmodf((q + 2) * 7, 1.0f) > 0.55f && deal((int)(z * 30), (int)((q + 2) * 7), 122u) > 0.5f) c = ink(1.0f, 0.86f, 0.52f); } c = over(c, ink(1, 0.93f, 0.72f), disc(x, y, 0.56f, 0.45f, 0.03f, 0.02f)); } break;
    case 19: {      /* RAPTOR, RUNNING */
        c = over(ink(0.92f, 0.86f, 0.74f), ink(0.82f, 0.68f, 0.48f), cloud(x, y, 4, 131u)); if (y < 0.20f + 0.02f * sinf(x * 18)) c = ink(0.62f, 0.34f, 0.20f); static const float B[13][5] = { { 0.40f, 0.52f, 0.60f, 0.56f, 0.075f }, { 0.60f, 0.56f, 0.72f, 0.68f, 0.045f }, { 0.72f, 0.68f, 0.76f, 0.72f, 0.04f }, { 0.76f, 0.72f, 0.86f, 0.70f, 0.024f }, { 0.40f, 0.52f, 0.22f, 0.56f, 0.040f }, { 0.22f, 0.56f, 0.06f, 0.64f, 0.018f }, { 0.44f, 0.48f, 0.54f, 0.36f, 0.036f }, { 0.54f, 0.36f, 0.46f, 0.26f, 0.020f }, { 0.46f, 0.26f, 0.53f, 0.21f, 0.013f }, { 0.42f, 0.48f, 0.32f, 0.36f, 0.036f }, { 0.32f, 0.36f, 0.20f, 0.34f, 0.018f }, { 0.20f, 0.34f, 0.17f, 0.27f, 0.012f }, { 0.60f, 0.52f, 0.66f, 0.44f, 0.014f } }; for (int k = 0; k < 13; k++) if (line_(x, y, B[k][0], B[k][1], B[k][2], B[k][3], B[k][4]) > 0.5f) c = ink(0.16f, 0.10f, 0.09f); if (disc(x, y, 0.775f, 0.735f, 0.008f, 0.002f) > 0.5f) c = ink(0.96f, 0.72f, 0.20f); for (int k = 0; k < 5; k++) if (line_(x, y, 0.02f, 0.45f + 0.05f * (float)k, 0.14f + 0.04f * (float)(k & 1), 0.45f + 0.05f * (float)k, 0.002f) > 0.4f) c = ink(0.62f, 0.34f, 0.20f); } break;
    case 20: {      /* FIELD NOTES */
        c = ink(0.95f, 0.92f, 0.83f); if (fmodf(y * 22, 1.0f) < 0.06f) c = ink(0.70f, 0.78f, 0.84f); if (fabsf(x - 0.12f) < 0.003f) c = ink(0.85f, 0.45f, 0.42f); int row = (int)(y * 22); float fy = y * 22 - (float)row, w = 0.35f + 0.18f * sinf(x * 210 + (float)row * 7) * (0.4f + deal((int)(x * 40), row, 141u)); if (row % 2 == 0 && row > 8 && x > 0.16f && x < 0.9f - 0.3f * deal(row, 0, 142u) && fabsf(fy - w) < 0.11f && deal((int)(x * 13), row, 143u) > 0.16f) c = ink(0.12f, 0.16f, 0.34f); float r = hypotf(x - 0.5f, y - 0.21f), a = atan2f(y - 0.21f, x - 0.5f); if (fabsf(r - 0.13f - 0.02f * sinf(a * 6)) < 0.004f || fabsf(r - 0.05f) < 0.004f) c = ink(0.12f, 0.16f, 0.34f); if (fabsf(sinf(a * 3)) < 0.03f && r < 0.13f && r > 0.05f) c = ink(0.70f, 0.16f, 0.14f); } break;
    case 21: {      /* TIDE */
        float t = y * 15 + 0.7f * sinf(x * 7 + floorf(y * 15) * 0.9f); int k = (int)floorf(t); float f = t - (float)k; c = over(hue(0.50f + 0.010f * (float)k, 0.62f, 0.45f + 0.034f * (float)k), ink(0.97f, 0.94f, 0.86f), f > 0.86f ? 0.85f : 0.0f); if (k % 5 == 3) c = over(c, ink(0.95f, 0.46f, 0.32f), 0.8f); } break;
    case 22: {      /* SIX HOURS */
        c = over(ink(0.05f, 0.07f, 0.17f), ink(0.12f, 0.17f, 0.32f), y); if (deal((int)(x * 90), (int)(y * 90), 151u) > 0.992f) c = ink(0.90f, 0.92f, 1.0f); for (int k = 0; k < 6; k++) { float cx = 0.19f + 0.31f * (float)(k % 3), cy = k < 3 ? 0.70f : 0.31f, d = hypotf(x - cx, y - cy); if (d < 0.105f) { float sh = (x - cx) / 0.105f, lim = cosf(3.1416f * ((float)k + 0.5f) / 6.0f) * sqrtf(fmaxf(0, 1 - (y - cy) * (y - cy) / 0.011025f)); float lit = sh > lim ? 1.0f : 0.10f; c = over(ink(0.10f, 0.12f, 0.24f), ink(0.97f, 0.94f, 0.82f), lit * (0.82f + 0.26f * noise(x * 28, y * 28, 28, 152u))); } } } break;
    case 23: {      /* BLACK SQUARE, TIRED */
        c = ink(0.93f, 0.91f, 0.86f); float a = 0.22f, dx = x - 0.52f, dy = y - 0.40f, p = dx * cosf(a) - dy * sinf(a), q = dx * sinf(a) + dy * cosf(a); q += 0.10f * p * p * 4; if (fabsf(p) < 0.26f && fabsf(q) < 0.24f) c = ink(0.07f, 0.07f, 0.08f); if (y < 0.13f) c = over(c, ink(0.70f, 0.66f, 0.60f), 0.5f); } break;
    default: {      /* TWO ROADS, ONE PLACE: a helix */
        c = over(ink(0.05f, 0.05f, 0.10f), ink(0.16f, 0.07f, 0.26f), y); float t = y * 13.0f, a = 0.5f + 0.22f * sinf(t), b = 0.5f - 0.22f * sinf(t), rung = fmodf(y * 26, 1.0f); if (fabsf(rung - 0.5f) < 0.12f && x > fminf(a, b) && x < fmaxf(a, b)) c = x < 0.5f ? ink(0.92f, 0.34f, 0.40f) : ink(0.30f, 0.72f, 0.92f); if (fabsf(x - a) < 0.026f) c = over(ink(0.90f, 0.70f, 0.26f), ink(1, 0.94f, 0.66f), 0.5f + 0.5f * cosf(t)); if (fabsf(x - b) < 0.026f) c = over(ink(0.86f, 0.88f, 0.94f), ink(0.46f, 0.50f, 0.62f), 0.5f + 0.5f * cosf(t)); } break;
    }
    c.r += 0.045f * grain; c.g += 0.045f * grain; c.b += 0.045f * grain; return c;
}
void campus_art_picture(int n, unsigned char *out) {
    enum { N = CAMPUS_PICTURE_PX };
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { Ink c = paint(n, ((float)x + 0.5f) / N, 1.0f - ((float)y + 0.5f) / N); set(&out[(y * N + x) * 4], c.r, c.g, c.b); }
}
void campus_art_place(int n, float *u0, float *v0, float *u1, float *v1) {
    float k = (float)CAMPUS_PICTURE_PX / CAMPUS_SHEET, p = 1.0f / CAMPUS_SHEET; n = ((n % CAMPUS_PICTURES) + CAMPUS_PICTURES) % CAMPUS_PICTURES; *u0 = (float)(n % 5) * k + p; *v0 = (float)(n / 5) * k + p; *u1 = *u0 + k - 2 * p; *v1 = *v0 + k - 2 * p;
}
