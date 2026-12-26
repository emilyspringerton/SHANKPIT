/* bigo_feel.h -- how something that runs about in BIG_O's cities on its own feet (bigo_raptor.c, bigo_shark.c) feels the world: rays at the ground, at what is
 * ahead, at a shape. One .c file each: BIGO_FEEL(name) is its hook, the world as nearest-solid-thing-along-a-ray (physics.h phys_solid_ray). */
#ifndef SHANKPIT_BIGO_FEEL_H
#define SHANKPIT_BIGO_FEEL_H
#include "bigo_run.h"
#include "../world/bigo_water.h"

#include <math.h>

#define RAD 0.0174533f
static float cu(int v) { return (float)v * 0.01f; }
static float len2(float x, float z) { return sqrtf(x * x + z * z); }
static float wrap(float a) { while (a > 180.0f) a -= 360.0f; while (a < -180.0f) a += 360.0f; return a; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static int until(unsigned t, unsigned now) { return (int)(t - now); }
static unsigned h32(unsigned v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }
static float bearing(float dx, float dz) { return atan2f(dx, dz) / RAD; }

static BigoFeelFn *bigo_feel_hook(void);
#define BIGO_FEEL(name) static BigoFeelFn name = NULL; static BigoFeelFn *bigo_feel_hook(void) { return &name; }
static int ray(float x, float y, float z, float dx, float dy, float dz, float far_, float *at, float n[3]) {
    const float o[3] = { x, y, z }, d[3] = { dx * far_, dy * far_, dz * far_ }; float t, q[3]; BigoFeelFn feel = *bigo_feel_hook();
    if (!feel || !feel(o, d, &t, n ? n : q)) return 0;
    if (at) *at = t * far_;
    return 1;
}
/* what is under it: a street, a car, a roof */
static float floor_at(const BigoCity *c, float x, float y, float z) {
    float at, g = c && c->built ? bigo_city_ground_y(c, x, z) : 0.0f, up = y + 2.6f > g + 2.6f || !c || !c->built ? y + 2.6f : g + 2.6f;
    if (ray(x, up, z, 0, -1, 0, 70.0f, &at, NULL)) { float f = up - at; return c && c->built && f < g ? g : f; }
    return g;
}
static int wet_at(const BigoCity *c, float x, float z) { return c && c->built && !bigo_sea_dry(c, x, z); }
/* a ray against a rounded bar from a to b, r thick: nearer than *at? */
static int bar(const float *a, const float *b, float r, const float *o, const float *d, float *at) {
    float u[3], w[3], uu = 0, ud = 0, uw = 0, dw = 0;
    for (int i = 0; i < 3; i++) { u[i] = b[i] - a[i]; w[i] = o[i] - a[i]; uu += u[i] * u[i]; ud += u[i] * d[i]; uw += u[i] * w[i]; dw += d[i] * w[i]; }
    float den = uu - ud * ud, s = den > 1e-6f ? (uw - ud * dw) / den : 0.5f, t, m = 0;
    s = clampf(s, 0, 1); t = s * ud - dw; if (t < 0) return 0;
    for (int i = 0; i < 3; i++) { float e = w[i] + d[i] * t - u[i] * s; m += e * e; }
    if (m > r * r) return 0;
    t -= sqrtf(r * r - m); if (t < 0) t = 0;
    if (t >= *at) return 0;
    *at = t; return 1;
}
/* a place in the street about so far from you that way, out of your sight if there is one */
static int corner(const ServerState *s, const BigoCity *city, unsigned roll, float deg, float m, float *x, float *z) {
    const PlayerState *h = &s->players[0]; float y;
    for (int t = 0; t < 40; t++) {
        float a = (deg + (float)(h32(roll + (unsigned)t * 31u) % 1000u) * 0.001f * (float)(20 + t * 8) * (t & 1 ? 1.0f : -1.0f)) * RAD, q = m * (t < 24 ? 1.0f : 0.62f), px = h->x + sinf(a) * q, pz = h->z + cosf(a) * q;
        if (!city || !city->built) { *x = px; *z = pz; return 1; }
        if (!bigo_city_stand_y(city, px, pz, &y) || !bigo_city_stand_y(city, px + 4, pz, &y) || !bigo_city_stand_y(city, px - 4, pz, &y) || !bigo_city_stand_y(city, px, pz + 4, &y) || !bigo_city_stand_y(city, px, pz - 4, &y)) continue;
        if (fabsf(y - h->y) > 45.0f || !bigo_sea_dry(city, px, pz)) continue;
        *x = px; *z = pz; return 1;
    }
    return 0;
}
/* round what is in the way, by feel: one side of it, and then that side for a while. open(d, deg, m): may it go that way? */
typedef struct { int side; unsigned until_ms; } BigoHug;
static float round_it(BigoHug *g, const void *d, int (*open)(const void *d, float deg, float m), float want, float m, int side, unsigned now) {
    static const float turn[7] = { 0, 24, 46, 70, 96, 126, 158 };
    if (open(d, want, m)) { if (g->until_ms && until(g->until_ms, now) <= 0) g->side = 0; return want; }
    if (g->side && until(g->until_ms, now) > 0) for (int t = 1; t < 7; t++) if (open(d, want + turn[t] * (float)g->side, m)) return want + turn[t] * (float)g->side;
    for (int t = 1; t < 7; t++) for (int k = 1; k >= -1; k -= 2) if (open(d, want + turn[t] * (float)(side * k), m)) { g->side = side * k; g->until_ms = now + 2400u; return want + turn[t] * (float)(side * k); }
    return want + 180.0f;
}
/* the way round a house, by the streets: a corner, and then that corner until it is there. (Whoever it is after moves, and the shorter way round changes with
 * every step they take: asked again each time, it would turn back again and again.) 1: *want is the way to the corner */
typedef struct { float x, z; unsigned until_ms; } BigoVia;
static int by_street(BigoVia *v, const BigoCity *c, float x, float y, float z, float tx, float tz, unsigned now, float *want) {
    float wx, wz;
    if (v->until_ms && until(v->until_ms, now) > 0 && len2(v->x - x, v->z - z) > 5.0f) { *want = bearing(v->x - x, v->z - z); return 1; }
    v->until_ms = 0; if (!c || !c->built || !bigo_city_route(c, x, y, z, tx, 1e9f, tz, &wx, &wz) || len2(wx - x, wz - z) <= 4.0f) return 0;
    v->x = wx; v->z = wz; v->until_ms = now + 700u + (unsigned)(len2(wx - x, wz - z) * 28.0f); if (!v->until_ms) v->until_ms = 1u;
    *want = bearing(wx - x, wz - z); return 1;
}
#endif
