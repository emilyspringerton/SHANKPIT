/* bigo_isles.c -- see bigo_isles.h. */
#include "bigo_isles.h"
#include "bigo_water.h"
#include "bigo_city_emit.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

int isle_cell_blocks(void); int isle_first_block(void); int isle_pct(int); int isle_kind(int, int); int isle_home_kind(int, int); int isle_radius_u(int, int); int isle_high_u(int, int); int isle_wobble_pm(int, int); int isle_rough_cu(int);
int isle_jitter_u(void); int isle_beach_cu(int, int); int isle_shelf_cu(int); int isle_shelf_len_u(void); int isle_trees(int); int isle_tree_kind(int, int); int isle_rocks(int); int isle_jetty_deck_cu(void); int isle_jetty_wide_u(void);
int isle_boats(int); int isle_bottle_pct(void); char *isle_label(int); int isle_name_firsts(void); char *isle_name_first(int); char *isle_name_last(int, int);
int isle_park_out_u(void); int isle_park_aside_u(void); int isle_park_at(int); int park_pieces(void); int park_piece(int, int); int park_verts(void); int park_vert(int, int);
int town_plots(void); int town_plot(int, int); int town_spot(int, int);      /* bigo_town_rules.c */
int water_bed_cu(void);
int skate_slab_off_u(void); int skate_slab_long_u(void); int skate_slab_wide_u(void); int skate_slab_pad_u(void); int skate_slab_pad_off_u(void); int skate_pieces(void); int skate_piece(int, int);      /* bigo_skate_rules.c */

#define TAU 6.2831853f
static float cu(int v) { return (float)v * 0.01f; }
static float ease(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3.0f - 2.0f * t); }
static float frac(unsigned h, int k) { return (float)(city_hash(h, k, 7, 0x15E1u) & 0xFFFFu) / 65535.0f; }
/* smooth bumps, -1..1, one to every `size` units */
static float bump(const BigoCity *c, float x, float z, float size, unsigned salt) {
    float gx = floorf(x / size), gz = floorf(z / size), u = x / size - gx, v = z / size - gz, q[4];
    for (int i = 0; i < 4; i++) q[i] = (float)(city_hash(c->seed, (int)gx + (i & 1), (int)gz + (i >> 1), salt) % 2001u) * 0.001f - 1.0f;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    float a = q[0] + (q[1] - q[0]) * u, b = q[2] + (q[3] - q[2]) * u; return a + (b - a) * v;
}

/* ---- the land ----------------------------------------------------------------------------------------------------------------------------- */
/* how far (x, z) is in from the waterline, over water below 0; how far from the middle */
static float inland(const BigoIsle *q, float x, float z, float *off) {
    float dx = x - q->x, dz = z - q->z, d = sqrtf(dx * dx + dz * dz), s = 1.0f, cs = d > 0.01f ? dx / d : 1.0f, sn = d > 0.01f ? dz / d : 0.0f, ck = cs, sk = sn;
    for (int k = 0; k < 4; k++) {      /* cos and sin of 2, 3, 4, 5 times the way it is */
        float c2 = ck * cs - sk * sn, s2 = sk * cs + ck * sn; ck = c2; sk = s2;
        s += q->lobe_c[k] * ck + q->lobe_s[k] * sk;
    }
    *off = d;
    if (q->box_x > 0) {      /* |x/a|^4 + |z/b|^4 = 1, and as far from that as it is steep */
        const float a = fabsf(dx) / q->box_x, b = fabsf(dz) / q->box_z, f = sqrtf(sqrtf(a * a * a * a + b * b * b * b)) + 1e-5f, gx = a * a * a / q->box_x, gz = b * b * b / q->box_z, g = sqrtf(gx * gx + gz * gz) / (f * f * f);
        return (1.0f - f) / fmaxf(g, 1.0f / q->box_z);
    }
    return q->r * s - d;
}
float bigo_isle_rim(const BigoIsle *q, float cs, float sn) { float off; if (q->box_x > 0) { const float a = cs / q->box_x, b = sn / q->box_z; return 1.0f / sqrtf(sqrtf(a * a * a * a + b * b * b * b)); } return inland(q, q->x + cs, q->z + sn, &off) + 1.0f; }
static float table(int (*f)(int), float d) { int k = (int)floorf(d); float a = cu(f(k)), b = cu(f(k + 1)); return a + (b - a) * (d - (float)k); }
/* (see deal_park) */
static int g_beach_kind; static int beach_of(int d) { return isle_beach_cu(g_beach_kind, d); }
/* ---- the skate park -------- */
static const float PARK_L = 219.0f, PARK_W = 92.0f;      /* half of the concrete: along z, along x */
static float pk(int k) { return cu(isle_park_at(k)); }
/* how far outside of the concrete; 0 on it */
static float off_park(const BigoIsle *q, float x, float z) { float dx = fabsf(x - q->skx) - PARK_W, dz = fabsf(z - q->skz) - PARK_L; dx = dx > 0 ? dx : 0; dz = dz > 0 ? dz : 0; return sqrtf(dx * dx + dz * dz); }
/* from the middle of the bowl: how far, and how much of a wall there is that way (0 in its mouth) */
static float bowl(const BigoIsle *q, float x, float z, float *wall) {
    const float dx = x - q->bowx, dz = z - q->bowz, d = sqrtf(dx * dx + dz * dz), a = fabsf(atan2f(dz, dx)) * 57.29578f; *wall = ease((a - (float)isle_park_at(10)) / (float)isle_park_at(11)); return d;
}
/* A cove: a horseshoe of ground round a floor, open to the sea. Inside it comes up like a bowl, steeper and steeper to the lip; behind the lip it falls away,
 * gently, so that one rolls up and drops in */
static float park_land(const BigoIsle *q, float x, float z, float y, float in_) {      /* in_: how far in from the waterline */
    float wall, d = bowl(q, x, z, &wall), r0 = pk(5), r1 = pk(6), lo = pk(7), hi = pk(8) + (d > 1.0f ? pk(14) * ease(((z - q->bowz) / d - 0.15f) / 0.6f) : 0), in = d < r1 + 90.0f ? (d - r0) / (r1 - r0) : 9.0f, up;
    /* a line of rollers on either side of the concrete */
    { const float u = fabsf(x - q->skx) - PARK_W - 20.0f, v = z - q->skz, n = ease((10.0f - fabsf(u)) / 4.0f) * ease((66.0f - fabsf(v)) / 6.0f); if (n > 0) y += n * pk(12) * (1.0f - cosf(TAU * (v + 66.0f) / pk(13))); }
    if (in < 9.0f) {
        const float mouth = y < lo ? y : lo; if (in <= 0) up = mouth; else if (in <= 1.0f) up = lo + (hi - lo) * powf(in, 1.75f); else { up = hi - 0.01f * (float)isle_park_at(9) * (d - r1 - 2.5f); if (up > hi) up = hi; if (up < y) up = y; }
        if (in > 0 && up > y) up = y + (up - y) * ease((in_ + 4.0f) / 26.0f);      /* (no higher at the water than a beach is) */
        y = in <= 0 ? mouth : in <= 1.0f ? mouth + (up - mouth) * wall : y + (up - y) * wall + (mouth - y) * (1.0f - wall) * ease((r1 + 28.0f - d) / 28.0f);
    }
    d = off_park(q, x, z) - 6.0f; if (d < 12.0f) y = pk(0) + (y - pk(0)) * ease(d / 12.0f);
    return y;
}
/* without what is levelled */
static float wild(const BigoCity *c, const BigoIsle *q, float x, float z) {
    float off, d = inland(q, x, z, &off), y;
    if (d <= 0.0f) y = table(isle_shelf_cu, -d);
    else {
        g_beach_kind = q->kind; y = table(beach_of, d);
        float top = q->kind == BIGO_ISLE_PARK ? 0 : q->high - 4.4f, from = q->kind == BIGO_ISLE_ROCK ? 8.0f : q->kind == BIGO_ISLE_CRATER ? 12.0f : 26.0f, wide = q->r * (q->kind == BIGO_ISLE_TOWN ? 0.2f : q->kind == BIGO_ISLE_HAVEN || q->kind == BIGO_ISLE_POST ? 0.24f : q->kind == BIGO_ISLE_ROCK ? 0.62f : 0.60f);
        float rough = cu(isle_rough_cu(q->kind)) * (0.72f * bump(c, x, z, 37.0f, 0x15E2u) + 0.28f * bump(c, x, z, 13.0f, 0x15E3u)) * ease((d - 16.0f) / 34.0f);
        if (q->kind == BIGO_ISLE_CRATER) {
            float crest = q->r * 0.40f, in = q->r * 0.32f;
            y += top * ease((d - from) / (crest - from)) + rough;
            if (d > crest) { float t = ease((d - crest) / in); y += (-9.0f - y) * t; }
            if (off < 30.0f) { float rock = 5.6f - (off > 8.0f ? (off - 8.0f) * 1.15f : 0.0f); if (rock > y) y = rock; }      /* a stack in the middle of it */
        } else { y += top * ease((d - from) / wide) + rough; if (d > 34.0f && y < 2.4f) y = 2.4f; }
    }
    if (q->kind == BIGO_ISLE_PARK) return d > -34.0f ? park_land(q, x, z, y, d) : y;
    if (q->sway) {      /* a bar of sand under the ship: she ran on to it */
        float a = fabsf(z - q->sz) - 58.0f, b = fabsf(x - q->sx) - 9.0f, bar; a = a > 0 ? a : 0; b = b > 0 ? b : 0; bar = q->sy - 0.4f - 0.30f * sqrtf(a * a + b * b); if (bar > y) y = bar;
    }
    if (q->kind == BIGO_ISLE_CRATER) {      /* the way in */
        float dx = x - q->x, dz = z - q->z, on = dx * q->gap_x + dz * q->gap_z, by = fabsf(dx * q->gap_z - dz * q->gap_x);
        if (on > 20.0f && y > -6.5f && by < 58.0f) { float t = ease((by - 20.0f) / 38.0f); y = -6.5f + (y + 6.5f) * t; }
    }
    return y;
}
static float land(const BigoCity *c, const BigoIsle *q, float x, float z) {
    float y = wild(c, q, x, z);
    for (int k = 0; k < q->pads; k++) {
        float dx = x - q->pad[k].x, dz = z - q->pad[k].z, d = sqrtf(dx * dx + dz * dz) - q->pad[k].r;
        if (d < 26.0f) y = q->pad[k].y + (y - q->pad[k].y) * ease(d / 26.0f);
    }
    return y;
}

/* ---- where they lie --------------------------------------------------------------------------------------------------------------------------- */
static float cell(const BigoCity *c) { return (float)(isle_cell_blocks() * c->pitch); }
static float first(const BigoCity *c) { return (float)((c->coast + isle_first_block()) * c->pitch); }
void bigo_isle_cell(const BigoCity *c, float x, float z, int *a, int *b) { *a = (int)floorf((x - first(c)) / cell(c)); *b = (int)floorf(z / cell(c) + 0.5f); }

void bigo_isle_at(const BigoIsle *q, float u, float v, float *x, float *z) {
    float cx = q->pads ? q->pad[0].x : q->x, cz = q->pads ? q->pad[0].z : q->z;
    switch (q->turn & 3) { case 0: *x = cx + u; *z = cz + v; break; case 1: *x = cx + v; *z = cz - u; break; case 2: *x = cx - u; *z = cz - v; break; default: *x = cx - v; *z = cz + u; }
}
int bigo_isle_path(const BigoIsle *q, float t, float *x, float *z) {
    if (!q->pads) return 0;
    float ax = q->jx1 + 3.0f, az = q->jz, dx = q->pad[0].x - (q->kind == BIGO_ISLE_POST ? 56.0f : 0.0f) - ax, dz = q->pad[0].z - az, l = sqrtf(dx * dx + dz * dz) + 0.01f, bow = q->kind == BIGO_ISLE_TOWN ? 0 : 9.0f * sinf(t * 6.2f) * (1.0f - t);
    *x = ax + dx * t - dz / l * bow; *z = az + dz * t + dx / l * bow; return 1;
}
static int by_path(const BigoIsle *q, float x, float z, float wide) {
    if (!q->pads) return 0;
    float ax = q->jx1 + 3.0f, az = q->jz, dx = q->pad[0].x - (q->kind == BIGO_ISLE_POST ? 56.0f : 0.0f) - ax, dz = q->pad[0].z - az, l = dx * dx + dz * dz, t = l > 1 ? ((x - ax) * dx + (z - az) * dz) / l : 0, px, pz; t = t < 0 ? 0 : t > 1 ? 1 : t;
    bigo_isle_path(q, t, &px, &pz); return (x - px) * (x - px) + (z - pz) * (z - pz) < wide * wide;
}
/* is something put down at (x, z)? */
static int taken(const BigoIsle *q, float x, float z, float room) {
    if (q->kind == BIGO_ISLE_PARK) { float w, d = bowl(q, x, z, &w); if (off_park(q, x, z) < 4.0f + room || d < pk(6) + 6.0f + room || (fabsf(fabsf(x - q->skx) - PARK_W - 20.0f) < 9.0f + room && fabsf(z - q->skz) < 66.0f + room) || (w < 0.9f && x > q->bowx && d < 120.0f) || (fabsf(x - q->skx - 6.0f) < 46.0f + room && z > q->skz && z < q->bowz)) return 1; }
    for (int k = 0; k < q->pads; k++) { float dx = x - q->pad[k].x, dz = z - q->pad[k].z, r = q->pad[k].r + room; if (dx * dx + dz * dz < r * r) return 1; }
    if (x < q->jx1 + 16.0f + room && fabsf(z - q->jz) < 9.0f + room) return 1;
    if (q->kind == BIGO_ISLE_WRECK && fabsf(x - q->sx) < 18.0f + room && fabsf(z - q->sz) < 66.0f + room) return 1;
    return 0;
}
/* where the slab goes: behind the huts, on whichever side the ground is the flattest for it */
#define SLAB_UP 0.25f                    /* its top, over the ground: a sill, so that one rolls on to it from any side */
static void slab_lies(const BigoCity *c, BigoIsle *q) {
    const float off = (float)skate_slab_off_u(), L = (float)skate_slab_long_u() * 0.5f + 8.0f, W = (float)skate_slab_wide_u() * 0.5f + 8.0f; float best = 1e9f, x = 0, z = 0, y = 0; if (q->pads != 1) return;
    for (int k = 0; k < 10; k++) {
        const float px = q->pad[0].x + 16.0f * (float)(k % 5 - 2), pz = q->pad[0].z + (k < 5 ? off : -off); float lo = 1e9f, hi = -1e9f, sum = 0, d; int ok = 1;
        for (int i = 0; i < 15; i++) { const float sx = px + L * (float)(i % 5 - 2) * 0.5f, sz = pz + W * (float)(i / 5 - 1), h = wild(c, q, sx, sz); if (inland(q, sx, sz, &d) < 24.0f) ok = 0; lo = h < lo ? h : lo; hi = h > hi ? h : hi; sum += h; }
        if (ok && hi - lo < best) { best = hi - lo; x = px; z = pz; y = sum / 15.0f; }
    }
    if (best > 1e8f) return;
    for (int s = -1; s <= 1; s += 2) { q->pad[q->pads].x = x + (float)(s * skate_slab_pad_off_u()); q->pad[q->pads].z = z; q->pad[q->pads].r = (float)skate_slab_pad_u(); q->pad[q->pads].y = y; q->pads++; }
    q->slab = 1; q->skx = x; q->skz = z; q->sky = y + SLAB_UP;
}
int bigo_isle_slab_y(const BigoIsle *q, float x, float z, float *y) {
    const int park = q && q->kind == BIGO_ISLE_PARK; if (!q || !(q->slab || park)) return 0;
    const float dx = park ? z - q->skz : x - q->skx, dz = park ? q->skx - x : z - q->skz; float up = -1.0f; if (park ? off_park(q, x, z) > 0 : fabsf(dx) > (float)skate_slab_long_u() * 0.5f || fabsf(dz) > (float)skate_slab_wide_u() * 0.5f) return 0;
    int (*of)(int, int) = park ? park_piece : skate_piece;
    for (int k = 0, n = park ? park_pieces() : skate_pieces(); k < n; k++) {
        const float cx = cu(of(k, 1)), cz = cu(of(k, 3)), l = cu(of(k, 4)) * 0.5f, w = cu(of(k, 6)) * 0.5f, h = cu(of(k, 5)), t = (dx - cx) / l, s = (dz - cz) / w; const int is = of(k, 0);
        if (fabsf(dx - cx) > l || fabsf(dz - cz) > w) continue;
        const float at = cu(of(k, 2)) + (is == 1 ? h * (0.5f + 0.5f * t) : is == 2 ? h * (0.5f - 0.5f * t) : is == 3 ? h * (0.5f + 0.5f * s) : is == 4 ? h * (0.5f - 0.5f * s) : h); if (at > up) up = at;
    }
    *y = q->sky + (up > 0 ? up : 0); return 1;
}
/* the one that is in none of the sea's own cells: between the city and the first island, to the left as you look at the city from there */
static void deal_park(const BigoCity *c, BigoIsle *q) {
    const BigoIsle *w = bigo_isle(c, 0, 0); if (!w) return; const BigoIsle home = *w; float off;
    q->h = city_hash(c->seed, 17, 19, 0x15E0u); q->id = q->h | 1u; q->is = 1; q->kind = BIGO_ISLE_PARK; q->r = (float)isle_radius_u(q->kind, 0); q->high = pk(8);
    q->box_x = pk(15); q->box_z = pk(16); q->reach = q->box_z * 1.03f + (float)isle_shelf_len_u(); q->gap_x = 1.0f;
    q->x = (float)c->coast * (float)c->pitch + (float)isle_park_out_u(); q->z = home.jz + (float)isle_park_aside_u();
    for (int k = 0; k < 40; k++) {      /* not on to the other one's beach */
        int near_ = 0; for (int i = -12; i <= 12 && !near_; i++) { const float u = 0.083f * (float)i, z = q->z + q->box_z * u; near_ = inland(&home, q->x + q->box_x * sqrtf(sqrtf(fmaxf(1.0f - u * u * u * u, 0))) + 84.0f, z, &off) > 0.0f; } if (!near_) break; q->z += 6.0f;
    }
    q->skx = q->x + pk(1); q->skz = q->z + pk(2); q->sky = pk(0) + 0.25f; q->bowx = q->x + pk(3); q->bowz = q->z + pk(4);
    q->pad[0].x = q->x - 117.0f; q->pad[0].z = q->z + 100.0f; q->pad[0].r = 5.0f; q->pad[0].y = pk(0); q->pads = 1;
}
static void deal(const BigoCity *c, BigoIsle *q, int a, int b) {
    memset(q, 0, sizeof *q); q->key = c->key; q->a = a; q->b = b;
    int home = a == 0 && b == 0, ring = a > (b < 0 ? -b : b) ? a : (b < 0 ? -b : b);
    unsigned h = city_hash(c->seed, a, b, 0x15E0u); q->h = h; q->id = h | 1u; q->ring = ring;
    const int park = a == -1 && b == 0 && c->park; if (park) { deal_park(c, q); h = q->h; } else {
    if (a < 0 || ((int)(h % 100u) >= isle_pct(ring) && !(c->town && a == 1 && !b))) return;
    q->is = 1; const int town = c->town && a == 1 && b == 0; q->kind = town ? BIGO_ISLE_TOWN : home ? isle_home_kind(c->kind, (int)((h >> 8) % 100u)) : isle_kind((int)(((city_hash(c->seed, 11, 13, 0x15DFu) + (h >> 8) % 23u) % 100u + (unsigned)(a * 62 + (b + 4000) * 38)) % 100u), ring);      /* (dealt so that two that lie side by side are seldom the same) */
    float J = (float)isle_jitter_u() * (town ? 0.0f : home ? 0.35f : 1.0f);
    q->x = first(c) + ((float)a + 0.5f) * cell(c) + J * (2.0f * frac(h, 1) - 1.0f); q->z = (float)b * cell(c) + J * (2.0f * frac(h, 2) - 1.0f);
    q->r = (float)isle_radius_u(q->kind, (int)(99.0f * frac(h, 3))); q->high = (float)isle_high_u(q->kind, (int)(99.0f * frac(h, 4)));
    float all = 1.0f; for (int k = 0; k < 4; k++) { float l = (float)isle_wobble_pm(q->kind, k) * 0.001f * (0.35f + 0.65f * frac(h, 10 + k)), e = TAU * frac(h, 20 + k); q->lobe_c[k] = l * cosf(e); q->lobe_s[k] = l * sinf(e); all += l; }
    q->reach = q->r * all + (float)isle_shelf_len_u();
    float g = (frac(h, 5) - 0.5f) * 3.6f; q->gap_x = cosf(g); q->gap_z = sinf(g);                                  /* never toward the city: you go round and find it */
    q->turn = q->kind == BIGO_ISLE_POST || q->kind == BIGO_ISLE_TOWN ? 0 : (int)(frac(h, 6) * 2.99f);      /* (what is at the back is never on the jetty's side: that would be 3; a post's gate looks at it) */
    }
    if (a == 0 && b == 1 && c->park) {      /* the next one along, where the park would lie on its beach: that much further off */
        const BigoIsle p = *bigo_isle(c, -1, 0); float off; for (int k = 0; k < 40; k++) { int near_ = 0; for (int i = 0; i < 48 && !near_; i++) { const float e = TAU * (float)i / 48.0f, m = bigo_isle_rim(q, cosf(e), sinf(e)); near_ = inland(&p, q->x + cosf(e) * m, q->z + sinf(e) * m, &off) > -84.0f; } if (!near_) break; q->z += 6.0f; }
    }
    /* what is levelled */
    #define PAD(X, Z, R, UP) do { float px = (X), pz = (Z), py = wild(c, q, px, pz) + (UP); q->pad[q->pads].x = px; q->pad[q->pads].z = pz; q->pad[q->pads].r = (R); q->pad[q->pads].y = py; q->pads++; } while (0)
    float w = TAU * frac(h, 7);
    if (q->kind == BIGO_ISLE_HAVEN) PAD(q->x, q->z, 62.0f, 0.0f);
    if (q->kind == BIGO_ISLE_HAVEN && home && c->slab) slab_lies(c, q);
    if (q->kind == BIGO_ISLE_POST) PAD(q->x, q->z, 72.0f, 0.0f);
    if (q->kind == BIGO_ISLE_TOWN) PAD(q->x, q->z, 182.0f, 0.0f);
    if (q->kind == BIGO_ISLE_ROCK) PAD(q->x + 8.0f * cosf(w), q->z + 8.0f * sinf(w), 21.0f, 1.0f);
    if (q->kind == BIGO_ISLE_WOOD) PAD(q->x + q->r * 0.16f * cosf(w), q->z + q->r * 0.16f * sinf(w), 19.0f, 1.0f);
    /* the jetty: on the side the city is, out to where a boat floats */
    q->jwide = (float)isle_jetty_wide_u(); q->jy = cu(isle_jetty_deck_cu()); q->jway = h & 0x40000u ? 1 : -1; q->jz = park || q->kind == BIGO_ISLE_TOWN ? q->pad[0].z : q->z + q->r * 0.30f * (2.0f * frac(h, 8) - 1.0f);
    float x = q->x - q->reach; while (x < q->x && land(c, q, x, q->jz) < 2.7f) x += 1.0f;
    q->jx1 = x + 3.0f; q->jx0 = q->jx1; while (q->jx0 > q->x - q->reach && land(c, q, q->jx0, q->jz) > -7.6f) q->jx0 -= 1.0f;
    if (q->jx1 - q->jx0 < 46.0f) q->jx0 = q->jx1 - 46.0f;
    /* the ship: on the north beach or the south, its bow up the sand */
    if (q->kind == BIGO_ISLE_WRECK) {
        q->sway = h & 0x80000u ? 1 : -1; q->sx = q->x + q->r * 0.25f * (2.0f * frac(h, 9) - 1.0f); float z = q->z;      /* the bow points at the middle */
        for (int k = 0; k < 600 && land(c, q, q->sx, z) > 0.4f; k++) z -= (float)q->sway;
        q->sz = z - (float)q->sway * 26.0f; q->sy = -4.7f;
    }
    if (q->kind == BIGO_ISLE_HAVEN) { q->fx = q->pad[0].x; q->fz = q->pad[0].z; q->fy = q->pad[0].y; }
    /* the X: dry, off the beach, out of the way of everything, not what you see first from the jetty */
    float best = -1e9f;
    for (int k = 0; k < 40; k++) {
        float e = TAU * frac(h, 40 + k * 2), d = q->r * (0.18f + 0.66f * frac(h, 41 + k * 2)), tx = q->x + cosf(e) * d, tz = q->z + sinf(e) * d, ty = land(c, q, tx, tz), off, in = inland(q, tx, tz, &off);
        if (in < 22.0f || ty < 3.0f || taken(q, tx, tz, 7.0f)) continue;
        float sx = land(c, q, tx + 3.0f, tz) - land(c, q, tx - 3.0f, tz), sz = land(c, q, tx, tz + 3.0f) - land(c, q, tx, tz - 3.0f), good = (tx - q->x) * 0.6f - (fabsf(sx) + fabsf(sz)) * 22.0f + 60.0f * frac(h, 140 + k);
        if (good > best) { best = good; q->tx = tx; q->ty = ty; q->tz = tz; }
    }
    if (best < -1e8f) { q->tx = q->x; q->tz = q->z; q->ty = land(c, q, q->x, q->z); }
    if (!park && (int)(99.0f * frac(h, 30)) < isle_bottle_pct()) { q->bx = q->jx0 - 26.0f - 40.0f * frac(h, 31); q->bz = q->jz + (frac(h, 32) - 0.5f) * 90.0f; q->by = 1.0f; }
}
const BigoIsle *bigo_isle(const BigoCity *c, int a, int b) {
    static BigoIsle kept[16][16];
    if (!c->isles || (a < 0 && (a != -1 || b || !c->park))) return NULL;
    BigoIsle *q = &kept[a & 15][b & 15];
    if (q->key != c->key || q->a != a || q->b != b || !q->id) { BigoIsle t; deal(c, &t, a, b); *q = t; }
    return q->is ? q : NULL;
}
/* those that (x, z) may be on the shelf of: the two by two whose middles are round it */
#define ROUND(C, X, Z, Q) int a_ = (int)floorf(((X) - first(C)) / cell(C) - 0.5f), b_ = (int)floorf((Z) / cell(C)); const BigoIsle *Q; if ((C)->isles && (X) > first(C) - 300.0f) for (int k_ = 0; k_ < 4; k_++) \
    if ((Q = bigo_isle(C, a_ + (k_ & 1), b_ + (k_ >> 1))) != NULL && ((X) - Q->x) * ((X) - Q->x) + ((Z) - Q->z) * ((Z) - Q->z) < Q->reach * Q->reach)
float bigo_isle_land(const BigoCity *c, float x, float z) {
    float y = cu(water_bed_cu());
    ROUND(c, x, z, q) { float t = land(c, q, x, z); if (t > y) y = t; }
    return y;
}
const BigoIsle *bigo_isle_near(const BigoCity *c, float x, float z) {
    const BigoIsle *best = NULL; float y = -1e9f;
    ROUND(c, x, z, q) { float t = land(c, q, x, z); if (t > y) { y = t; best = q; } }
    return best;
}
const BigoIsle *bigo_isle_on(const BigoCity *c, float x, float z) {
    const BigoIsle *q = bigo_isle_near(c, x, z); if (!q) return NULL;
    if (x > q->jx0 - 1.0f && x < q->jx1 + 4.0f && fabsf(z - q->jz) < q->jwide * 0.5f + 1.0f) return q;
    return land(c, q, x, z) > 0.4f ? q : NULL;
}
int bigo_city_stand_y(const BigoCity *c, float x, float z, float *y) {
    if (bigo_city_street_y(c, x, z, y)) return 1;
    if (!c->isles || x < first(c) - 300.0f) return 0;
    const BigoIsle *q = bigo_isle_on(c, x, z); if (!q) return 0;
    *y = land(c, q, x, z); return *y > 2.0f;
}

/* ---- what lies and grows on it -------------------------------------------------------------------------------------------------------------------- */
int bigo_isle_skin(const BigoCity *c, const BigoIsle *q, float x, float z, float y, float steep) {
    float n = bump(c, x, z, 23.0f, 0x15E4u) + 0.5f * bump(c, x, z, 9.0f, 0x15E5u);
    if (y > 2.6f && by_path(q, x, z, 3.4f)) return BIGO_SKIN_PATH;
    if (q->kind == BIGO_ISLE_PARK) {      /* what is ridden is ridden bare: the bowl and its lip, the rollers, round the concrete and from it to the bowl, and a way all round */
        float w, d = bowl(q, x, z, &w), off, in; if (d < pk(6) + 9.0f + 2.0f * n && w > 0.25f) return BIGO_SKIN_PATH; if (d < pk(5) + 3.0f && y > 1.6f) return BIGO_SKIN_PATH;
        if (off_park(q, x, z) < 4.0f + 1.5f * n || (fabsf(fabsf(x - q->skx) - PARK_W - 20.0f) < 10.0f + n && fabsf(z - q->skz) < 70.0f) || (fabsf(x - q->skx - 6.0f) < 42.0f + 2.0f * n && z > q->skz && z < q->bowz)) return BIGO_SKIN_PATH;
        in = inland(q, x, z, &off); if (w > 0.5f && in > 33.0f + n && in < 42.0f + n) return BIGO_SKIN_PATH;
        return y < 4.6f + 0.5f * n ? BIGO_SKIN_SAND : BIGO_SKIN_GREEN;
    }
    if (q->kind == BIGO_ISLE_TOWN && y > 4.0f) {      /* the square, the streets, the steps to each door, the field */
        const float u = x - q->pad[0].x, v = z - q->pad[0].z, au = fabsf(u), av = fabsf(v), w = 4.6f + 0.9f * n;
        if ((au < 33.0f + n && av < 21.0f + n) || (au < 172.0f && av < w + 1.0f) || (au < 104.0f && fabsf(av - 70.0f) < w) || (fabsf(au - 41.0f) < w - 0.6f && av < 72.0f)) return BIGO_SKIN_PATH;
        if (fabsf(u + 128.0f) < 27.0f && fabsf(v - 86.0f) < 25.0f) return BIGO_SKIN_PATH; if ((u - 142.0f) * (u - 142.0f) + (v - 92.0f) * (v - 92.0f) < (17.0f + 4.0f * n) * (17.0f + 4.0f * n)) return BIGO_SKIN_PATH;
        for (int k = 0; k < town_plots(); k++) { const float du = fabsf(u - (float)town_plot(k, 0)), pv = (float)town_plot(k, 1), st = k < 16 ? 0.0f : pv > 0 ? 70.0f : -70.0f; if (du < 2.2f && (v - st) * (v - pv) < 0) return BIGO_SKIN_PATH; }
        return BIGO_SKIN_GREEN;
    }
    if (q->kind == BIGO_ISLE_POST && fabsf(x - q->pad[0].x) < 54.0f && fabsf(z - q->pad[0].z) < 44.0f) return BIGO_SKIN_PATH;
    if (q->kind == BIGO_ISLE_CRATER) return y < 2.6f + n ? BIGO_SKIN_SAND : steep < 0.55f && n > 0.35f && y < q->high * 0.8f ? BIGO_SKIN_GREEN : BIGO_SKIN_STONE;
    if (steep > (q->kind == BIGO_ISLE_ROCK ? 0.52f : 0.78f)) return BIGO_SKIN_STONE;
    if (q->kind == BIGO_ISLE_HAVEN && q->pads) { float dx = x - q->pad[0].x, dz = z - q->pad[0].z; if (dx * dx + dz * dz < (30.0f + 9.0f * n) * (30.0f + 9.0f * n)) return BIGO_SKIN_PATH; }      /* trodden bare */
    if (q->slab) {      /* round the slab, and the way there from the fire */
        const float dx = fabsf(x - q->skx) - (float)skate_slab_long_u() * 0.5f, dz = fabsf(z - q->skz) - (float)skate_slab_wide_u() * 0.5f; if (dx < 4.0f + 2.0f * n && dz < 4.0f + 2.0f * n) return BIGO_SKIN_PATH;
        const float t = (z - q->pad[0].z) / (q->skz - q->pad[0].z); if (t > 0 && t < 1 && fabsf(x - (q->pad[0].x + (q->skx - q->pad[0].x) * t + 5.0f * sinf(t * 6.2f))) < 4.4f + n) return BIGO_SKIN_PATH;
    }
    if (y < (q->kind == BIGO_ISLE_CAY ? 5.3f : q->kind == BIGO_ISLE_ROCK ? 2.0f : 4.3f) + 0.9f * n) return BIGO_SKIN_SAND;
    return BIGO_SKIN_GREEN;
}
int bigo_isle_tree(const BigoCity *c, float x, float z) {
    const BigoIsle *q = c->isles && x > first(c) - 300.0f ? bigo_isle_near(c, x, z) : NULL; if (!q) return 0;
    unsigned h = city_hash(c->seed, (int)floorf(x * 4.0f), (int)floorf(z * 4.0f), 0x15E6u); return isle_tree_kind(q->kind, (int)(h % 100u));
}
int bigo_isle_trees(const BigoIsle *q) { return isle_trees(q->kind); }
int bigo_isle_tree_at(const BigoCity *c, const BigoIsle *q, int k, float *x, float *y, float *z, unsigned *h) {
    unsigned s = q->h ^ 0x7EE5u;
    if (q->kind == BIGO_ISLE_WOOD) {      /* a wood: a place to every so much of it, and a clearing here and there */
        int n = 13; float step = q->r * 2.1f / (float)n; if (k >= n * n) return 0;
        *x = q->x - q->r * 1.05f + ((float)(k % n) + 0.15f + 0.7f * frac(s, k * 3)) * step; *z = q->z - q->r * 1.05f + ((float)(k / n) + 0.15f + 0.7f * frac(s, k * 3 + 1)) * step;
        if (bump(c, *x, *z, 70.0f, 0x15E7u) > 0.52f) return 0;
    } else { float e = TAU * frac(s, k * 3), d = q->r * sqrtf(frac(s, k * 3 + 1)) * 1.05f; *x = q->x + cosf(e) * d; *z = q->z + sinf(e) * d; if (q->box_x > 0) { const float m = bigo_isle_rim(q, cosf(e), sinf(e)) - 34.0f + 18.0f * frac(s, k * 3 + 1); *x = q->x + cosf(e) * m; *z = q->z + sinf(e) * m; } }
    float off, in = inland(q, *x, *z, &off); *h = city_hash(s, k, 3, 0x15E8u);
    if (q->kind == BIGO_ISLE_PARK && (in < 19.0f || in > 29.0f)) return 0; else if (q->kind != BIGO_ISLE_PARK)
    if (in < (q->kind == BIGO_ISLE_CAY || q->kind == BIGO_ISLE_HAVEN ? 24.0f : 32.0f) || taken(q, *x, *z, 5.0f) || by_path(q, *x, *z, 8.0f) || (*x - q->tx) * (*x - q->tx) + (*z - q->tz) * (*z - q->tz) < 12.0f * 12.0f) return 0;
    if (q->kind == BIGO_ISLE_PARK && (taken(q, *x, *z, 3.0f) || by_path(q, *x, *z, 8.0f))) return 0;
    *y = land(c, q, *x, *z); return *y > 2.8f;
}
int bigo_isle_stones(const BigoIsle *q) { return isle_rocks(q->kind); }
int bigo_isle_stone_at(const BigoCity *c, const BigoIsle *q, int k, float *x, float *y, float *z, float *size, unsigned *h) {
    unsigned s = q->h ^ 0x570Eu; int wet = k % 5 < 2; float e = TAU * frac(s, k * 4), d, off;
    *x = q->x + cosf(e) * q->r; *z = q->z + sinf(e) * q->r; d = q->r + inland(q, *x, *z, &off) + (wet ? 16.0f * frac(s, k * 4 + 1) : -q->r * (0.1f + 0.7f * frac(s, k * 4 + 1)));      /* some in the shallows, some up on it */
    *x = q->x + cosf(e) * d; *z = q->z + sinf(e) * d; *h = city_hash(s, k, 5, 0x15E9u); *size = (q->kind == BIGO_ISLE_ROCK || q->kind == BIGO_ISLE_CRATER ? 1.8f : 1.1f) * (0.8f + 1.5f * frac(s, k * 4 + 2) * frac(s, k * 4 + 3));
    if (taken(q, *x, *z, 4.0f) || by_path(q, *x, *z, 6.0f) || (*x - q->tx) * (*x - q->tx) + (*z - q->tz) * (*z - q->tz) < 9.0f * 9.0f) return 0;
    if (q->kind == BIGO_ISLE_PARK && d < q->r && inland(q, *x, *z, &off) > 17.0f) return 0;
    *y = land(c, q, *x, *z); return *y > -7.0f;
}
void bigo_isle_name(const BigoIsle *q, char *out, int size) { if (q->kind == BIGO_ISLE_TOWN) { snprintf(out, (size_t)size, "COZYTOWN"); return; } snprintf(out, (size_t)size, "%s %s", isle_name_first((int)((q->h >> 4) % (unsigned)isle_name_firsts())), isle_name_last(q->kind, (int)((q->h >> 21) % 3u))); }
const char *bigo_isle_label(int kind) { return isle_label(kind); }

/* ---- written into the level ------------------------------------------------------------------------------------------------------------------------------- */
#define PLANK e->mat_planks
typedef struct { Emit *e; const BigoIsle *q; } Out;
/* a box of what stands on it: its middle at (u, v), y its foot over the levelled ground; reach > 0: a detail */
static void put(Out o, float reach, float u, float y, float v, float wu, float h, float wv, float r, float g, float b, int mat) {
    float x, z; bigo_isle_at(o.q, u, v, &x, &z); float base = o.q->pads ? o.q->pad[0].y : 0, w = o.q->turn & 1 ? wv : wu, d = o.q->turn & 1 ? wu : wv;
    if (reach > 0) city_detail(o.e, reach, x, base + y + h * 0.5f, z, w, h, d, r, g, b, mat, 0, 0.0f); else city_box(o.e, x, base + y + h * 0.5f, z, w, h, d, r, g, b, mat, 0, 0.0f);
}
/* a wedge over u0..u1, v0..v1 that rises toward `to`: 0 +v, 1 +u, 2 -v, 3 -u */
static void wedge(Out o, float u0, float v0, float u1, float v1, float y, float rise, int to, float r, float g, float b, int mat) {
    static const float rot[4] = { 0.0f, 90.0f, 180.0f, 270.0f }; float x, z, base = o.q->pads ? o.q->pad[0].y : 0; bigo_isle_at(o.q, (u0 + u1) * 0.5f, (v0 + v1) * 0.5f, &x, &z);
    /* +v is +z, +x, -z, -x for turn 0..3; +u is +x, -z, -x, +z */
    static const int VX[4] = { 0, 1, 2, 3 }, UX[4] = { 1, 2, 3, 0 }; int dir = to == 0 ? VX[o.q->turn & 3] : to == 2 ? (VX[o.q->turn & 3] + 2) & 3 : to == 1 ? UX[o.q->turn & 3] : (UX[o.q->turn & 3] + 2) & 3, along_u = to == 1 || to == 3;
    city_box(o.e, x, base + y + rise * 0.5f, z, along_u ? fabsf(v1 - v0) : fabsf(u1 - u0), rise, along_u ? fabsf(u1 - u0) : fabsf(v1 - v0), r, g, b, mat, 1, rot[dir]);
}
static const float THATCH[3] = { 0.44f, 0.36f, 0.24f }, *g_roof = THATCH;
/* a hut you can go into: its middle, its size, the door in the side `face` looks (0 -v, 1 +u, 2 +v, 3 -u) */
static void hut(Out o, float u, float v, float w, float d, float h, int face, const float c[3], int wall, int roof) {
    Emit *e = o.e; const float T = 0.6f, D = 5.4f, H = 8.2f; int side = face & 1; float L = side ? d : w, W = side ? w : d;      /* L: along the front; W: how deep */
    #define PART(A, IN, Y, WA, HH, WI, K) put(o, 0, side ? u + (face == 1 ? 1.0f : -1.0f) * (IN) : u + (A), Y, side ? v + (A) : v + (face == 2 ? 1.0f : -1.0f) * (IN), side ? (WI) : (WA), HH, side ? (WA) : (WI), c[0] * (K), c[1] * (K), c[2] * (K), wall)
    put(o, 0, u, -2.4f, v, w, 2.7f, d, 0.46f, 0.38f, 0.29f, PLANK);
    PART(0, -W * 0.5f + T * 0.5f, 0, L, h, T, 0.96f); PART(-L * 0.5f + T * 0.5f, 0, 0, T, h, W, 1.0f);
    PART(-(L + D) * 0.25f, W * 0.5f - T * 0.5f, 0, (L - D) * 0.5f, h, T, 1.04f); PART((L + D) * 0.25f, W * 0.5f - T * 0.5f, 0, (L - D) * 0.5f, h, T, 1.04f); PART(0, W * 0.5f - T * 0.5f, H, D, h - H, T, 1.04f);
    /* the other side has a window without glass */
    PART(L * 0.5f - T * 0.5f, 0, 0, T, 3.6f, W, 1.0f); PART(L * 0.5f - T * 0.5f, 0, 7.4f, T, h - 7.4f, W, 1.0f); PART(L * 0.5f - T * 0.5f, W * 0.31f, 3.6f, T, 3.8f, W * 0.38f, 1.0f); PART(L * 0.5f - T * 0.5f, -W * 0.31f, 3.6f, T, 3.8f, W * 0.38f, 1.0f);
    #undef PART
    float ov = 1.3f, rise = (side ? w : d) * 0.34f; const float *R = g_roof;
    if (side) { wedge(o, u - w * 0.5f - ov, v - d * 0.5f - ov, u, v + d * 0.5f + ov, h, rise, 1, R[0], R[1], R[2], roof); wedge(o, u, v - d * 0.5f - ov, u + w * 0.5f + ov, v + d * 0.5f + ov, h, rise, 3, R[0], R[1], R[2], roof); }
    else { wedge(o, u - w * 0.5f - ov, v - d * 0.5f - ov, u + w * 0.5f + ov, v, h, rise, 0, R[0], R[1], R[2], roof); wedge(o, u - w * 0.5f - ov, v, u + w * 0.5f + ov, v + d * 0.5f + ov, h, rise, 2, R[0], R[1], R[2], roof); }
}
#define HALL_V 36.0f
#define HALL_W 38.0f
#define HALL_D 22.0f
#define HALL_H 11.0f
int bigo_isle_hall(const BigoIsle *q, float x, float y, float z) {
    if (!q || q->kind != BIGO_ISLE_HAVEN || y < q->pad[0].y - 2.0f || y > q->pad[0].y + 9.0f) return 0;
    float ox, oz, ux, uz, vx, vz; bigo_isle_at(q, 0, 0, &ox, &oz); bigo_isle_at(q, 1, 0, &ux, &uz); bigo_isle_at(q, 0, 1, &vx, &vz);
    float u = (x - ox) * (ux - ox) + (z - oz) * (uz - oz), v = (x - ox) * (vx - ox) + (z - oz) * (vz - oz);
    return fabsf(u) < HALL_W * 0.5f - 0.5f && fabsf(v - HALL_V) < HALL_D * 0.5f - 0.5f;
}
static void haven(Out o) {
    Emit *e = o.e; const BigoIsle *q = o.q; static const float BOARD[4][3] = { { 0.55f, 0.46f, 0.35f }, { 0.36f, 0.50f, 0.52f }, { 0.60f, 0.36f, 0.28f }, { 0.62f, 0.56f, 0.38f } };
    /* the hall: open to the fire, a counter at the back of it */
    const float W = HALL_W, D = HALL_D, H = HALL_H, V = HALL_V, f = V - D * 0.5f, k = V + D * 0.5f;
    put(o, 0, 0, -2.4f, V, W, 2.7f, D, 0.46f, 0.38f, 0.29f, PLANK); put(o, 0, 0, 0, k - 0.3f, W, H, 0.6f, 0.52f, 0.43f, 0.33f, e->mat_boards);
    for (int s = -1; s <= 1; s += 2) { put(o, 0, (float)s * (W * 0.5f - 0.3f), 0, V + 3.0f, 0.6f, H, D - 6.0f, 0.50f, 0.41f, 0.31f, e->mat_boards); put(o, 0, (float)s * (W * 0.5f - 0.6f), 0, f + 0.7f, 1.2f, H, 1.2f, 0.40f, 0.31f, 0.22f, PLANK); put(o, 0, (float)s * 6.4f, 0, f + 0.7f, 1.2f, H, 1.2f, 0.40f, 0.31f, 0.22f, PLANK); }
    put(o, 0, 0, H - 1.3f, f + 0.7f, W, 1.3f, 1.2f, 0.40f, 0.31f, 0.22f, PLANK);
    wedge(o, -W * 0.5f - 2.0f, f - 2.4f, W * 0.5f + 2.0f, V, H, 7.4f, 0, 0.47f, 0.40f, 0.26f, e->mat_shingle); wedge(o, -W * 0.5f - 2.0f, V, W * 0.5f + 2.0f, k + 2.0f, H, 7.4f, 2, 0.47f, 0.40f, 0.26f, e->mat_shingle);
    put(o, 0, 2.0f, 0.3f, k - 6.4f, 23.0f, 3.5f, 1.9f, 0.42f, 0.30f, 0.20f, PLANK); put(o, 0, 2.0f, 3.8f, k - 6.4f, 24.0f, 0.3f, 2.7f, 0.58f, 0.43f, 0.28f, PLANK);
    put(o, 0, 2.0f, 5.0f, k - 1.3f, 22.0f, 0.3f, 1.4f, 0.42f, 0.30f, 0.20f, PLANK); put(o, 0, 2.0f, 8.0f, k - 1.3f, 22.0f, 0.3f, 1.4f, 0.42f, 0.30f, 0.20f, PLANK);
    for (int i = 0; i < 9; i++) put(o, 150.0f, -8.0f + 2.5f * (float)i, i % 2 ? 5.3f : 8.3f, k - 1.4f, 0.7f, 1.6f, 0.7f, i % 3 ? 0.24f : 0.52f, i % 3 == 1 ? 0.42f : 0.26f, 0.20f, e->mat_pump);      /* bottles */
    /* four huts round the fire */
    hut(o, -43.0f, 18.0f, 14.0f, 17.0f, 10.0f, 1, BOARD[q->h & 3u], e->mat_boards, e->mat_shingle); hut(o, 43.0f, 17.0f, 14.0f, 16.0f, 10.0f, 3, BOARD[(q->h >> 2) & 3u], e->mat_boards, e->mat_shingle);
    hut(o, -24.0f, -41.0f, 16.0f, 13.0f, 9.6f, 2, BOARD[(q->h >> 5) & 3u], e->mat_boards, e->mat_shingle); hut(o, 27.0f, -40.0f, 17.0f, 13.0f, 9.6f, 2, BOARD[(q->h >> 7) & 3u], e->mat_boards, e->mat_shingle);
    /* round the fire: logs to sit on; a long table; barrels and crates; the mast for the flag */
    put(o, 0, -9.0f, 0, 0, 1.5f, 1.4f, 8.0f, 0.42f, 0.31f, 0.21f, PLANK); put(o, 0, 9.0f, 0, 1.0f, 1.5f, 1.4f, 8.0f, 0.42f, 0.31f, 0.21f, PLANK); put(o, 0, 0, 0, -9.0f, 8.0f, 1.4f, 1.5f, 0.42f, 0.31f, 0.21f, PLANK);
    put(o, 0, -12.0f, 2.5f, 31.0f, 7.0f, 0.4f, 3.4f, 0.52f, 0.39f, 0.26f, PLANK); put(o, 160.0f, -12.0f, 0.3f, 31.0f, 0.7f, 2.2f, 2.6f, 0.40f, 0.30f, 0.20f, PLANK);
    static const float at[9][4] = { { 21.0f, 24.0f, 2.6f, 3.4f }, { 24.0f, 22.0f, 2.6f, 3.4f }, { 22.4f, 26.6f, 2.8f, 2.8f }, { -23.0f, 25.0f, 3.2f, 3.2f }, { -33.0f, -28.0f, 2.8f, 2.8f }, { 36.0f, -26.0f, 3.4f, 3.4f }, { 36.6f, -26.2f, 2.2f, 2.2f }, { -29.0f, 30.0f, 2.6f, 3.4f }, { 30.0f, 30.0f, 2.6f, 3.4f } };
    for (int i = 0; i < 9; i++) put(o, 180.0f, at[i][0], i == 6 ? 3.4f : 0, at[i][1], at[i][2], at[i][3], at[i][2], 0.52f, 0.38f, 0.24f, PLANK);
    put(o, 0, 18.0f, 0, -18.0f, 1.1f, 34.0f, 1.1f, 0.44f, 0.34f, 0.24f, PLANK);
}
/* somewhere to skate (bigo_skate.h): what PARENA's skate-piece says, along x */
static void slab(Out o) {
    Emit *e = o.e; const BigoIsle *q = o.q; static const float C[6][3] = { { 0.64f, 0.63f, 0.60f }, { 0.78f, 0.47f, 0.38f }, { 0.36f, 0.58f, 0.56f }, { 0.90f, 0.84f, 0.68f }, { 0.86f, 0.36f, 0.20f }, { 0.58f, 0.43f, 0.28f } };
    for (int k = 0; k < skate_pieces(); k++) {
        const int is = skate_piece(k, 0), t = skate_piece(k, 7), mat = t == 5 ? e->mat_planks : t ? e->mat_stucco /* paint */ : e->mat_deck; const float l = cu(skate_piece(k, 4)), h = cu(skate_piece(k, 5)), w = cu(skate_piece(k, 6)), x = q->skx + cu(skate_piece(k, 1)), z = q->skz + cu(skate_piece(k, 3)), y = q->sky + cu(skate_piece(k, 2)) + h * 0.5f;
        if (is) city_box(e, x, y, z, w, h, l, C[t][0], C[t][1], C[t][2], mat, 1, is == 1 ? 90.0f : 270.0f); else city_box(e, x, y, z, l, h, w, C[t][0], C[t][1], C[t][2], mat, 0, 0.0f);
    }
}
/* the park's own. Its length lies along z, and what PARENA calls +z is the city's side */
static void park(Out o) {
    Emit *e = o.e; const BigoIsle *q = o.q; static const float C[6][3] = { { 0.66f, 0.65f, 0.62f }, { 0.80f, 0.46f, 0.36f }, { 0.34f, 0.58f, 0.58f }, { 0.92f, 0.85f, 0.66f }, { 0.88f, 0.36f, 0.18f }, { 0.58f, 0.43f, 0.28f } }; static const float ROT[5] = { 0, 0.0f, 180.0f, 270.0f, 90.0f };
    for (int k = 0; k < park_pieces(); k++) {
        const int is = park_piece(k, 0), t = park_piece(k, 7), mat = t == 5 ? e->mat_planks : t ? e->mat_stucco : e->mat_deck; const float l = cu(park_piece(k, 4)), h = cu(park_piece(k, 5)), w = cu(park_piece(k, 6)), x = q->skx - cu(park_piece(k, 3)), z = q->skz + cu(park_piece(k, 1)), y = q->sky + cu(park_piece(k, 2)) + h * 0.5f;
        if (is > 2) city_box(e, x, y, z, l, h, w, C[t][0], C[t][1], C[t][2], mat, 1, ROT[is]); else city_box(e, x, y, z, w, h, l, C[t][0], C[t][1], C[t][2], mat, is > 0, ROT[is]);
    }
}
int bigo_isle_verts(const BigoIsle *q) { return q && q->kind == BIGO_ISLE_PARK ? park_verts() : 0; }
int bigo_isle_vert(const BigoIsle *q, int k, BigoVert *v) {
    if (k < 0 || k >= bigo_isle_verts(q)) return 0;
    static const float TO[5][2] = { { 0, 0 }, { 0, 1 }, { 0, -1 }, { -1, 0 }, { 1, 0 } }; const int to = park_vert(k, 2);      /* (PARENA's +x is +z here, and its +z is -x) */
    v->x = q->skx - cu(park_vert(k, 1)); v->z = q->skz + cu(park_vert(k, 0)); v->nx = TO[to][0]; v->nz = TO[to][1]; v->ax = v->nz; v->az = -v->nx; v->half = cu(park_vert(k, 3)) * 0.5f; v->r = cu(park_vert(k, 4)); v->foot = q->sky; v->deep = cu(park_vert(k, 5)); v->paint = park_vert(k, 6); return 1;
}
/* what stands there for feet, shots and the eye behind it: six wedges, each on a box, and the platform. The curve itself is drawn a hair over them (city_isles.h),
 * and the board goes by the circle and not by these (bigo_skate.c) */
static void vert(Out o, const BigoVert *v) {
    Emit *e = o.e; const float up = v->nx > 0.5f ? 270.0f : v->nx < -0.5f ? 90.0f : v->nz > 0.5f ? 180.0f : 0.0f, in = 0.09f; const int side = fabsf(v->nx) > 0.5f; const float L = 2.0f * v->half;
    #define PART(d0, d1, y0, y1, ramp, R, G, B, M) do { const float m = -0.5f * ((d0) + (d1)), w = (d1) - (d0), x = v->x - v->nx * m, z = v->z - v->nz * m; if (ramp) city_box(e, x, 0.5f * ((y0) + (y1)), z, L, (y1) - (y0), w, R, G, B, M, 1, up); else city_box(e, x, 0.5f * ((y0) + (y1)), z, side ? w : L, (y1) - (y0), side ? L : w, R, G, B, M, 0, 0); } while (0)
    for (int k = 0; k < 6; k++) {
        const float a0 = 0.2617994f * (float)k, a1 = a0 + 0.2617994f, d1 = v->r * (1.0f - sinf(a0)) - in, d0 = v->r * (1.0f - sinf(a1)) - in, y0 = v->foot + v->r * (1.0f - cosf(a0)) - in, y1 = v->foot + v->r * (1.0f - cosf(a1)) - in;
        PART(d0, d1, y0, y1, 1, 0.80f, 0.74f, 0.60f, e->mat_stucco); if (y0 - v->foot > 0.15f) PART(d0, d1, v->foot, y0, 0, 0.50f, 0.49f, 0.47f, e->mat_deck);
    }
    PART(-v->deep, -in, v->foot, v->foot + v->r, 0, 0.58f, 0.56f, 0.53f, e->mat_deck);
    #undef PART
}
/* ---- the town ---- */
#define HOUSE_W 15.0f
#define HOUSE_D 13.0f
void bigo_isle_plot(const BigoIsle *q, int k, float *x, float *z, int *face) { *x = q->pad[0].x + (float)town_plot(k, 0); *z = q->pad[0].z + (float)town_plot(k, 1); if (face) *face = town_plot(k, 2); }
void bigo_isle_town(const BigoIsle *q, int s, float *x, float *z) {
    *x = q->pad[0].x + (float)town_spot(s, 0); *z = q->pad[0].z + (float)town_spot(s, 1); if (s == 3) { *x = q->jx0 + 9.0f; *z = q->jz; } if (s == 7) *x = q->jx1 + 22.0f;
}
int bigo_isle_indoors(const BigoCity *c, const BigoIsle *q, float x, float z) {
    if (!q || q->kind != BIGO_ISLE_TOWN) return 0; const float u = x - q->pad[0].x, v = z - q->pad[0].z;
    if (fabsf(u) < 17.0f && fabsf(v - 30.0f) < 9.0f) return 1; if (fabsf(u) < 17.0f && fabsf(v + 30.0f) < 8.0f) return 1;
    for (int k = 0; k < town_plots(); k++) if (c->house[k] && fabsf(u - (float)town_plot(k, 0)) < HOUSE_W * 0.5f && fabsf(v - (float)town_plot(k, 1)) < HOUSE_D * 0.5f) return 1; return 0;
}
static void town(Out o) {
    Emit *e = o.e; const BigoIsle *q = o.q; const BigoCity *c = e->c;
    static const float WALL[7][3] = { { 0.86f, 0.80f, 0.68f }, { 0.62f, 0.72f, 0.70f }, { 0.84f, 0.62f, 0.50f }, { 0.78f, 0.76f, 0.52f }, { 0.66f, 0.64f, 0.76f }, { 0.88f, 0.86f, 0.82f }, { 0.60f, 0.48f, 0.36f } }, ROOF[4][3] = { { 0.52f, 0.25f, 0.20f }, { 0.28f, 0.36f, 0.42f }, { 0.44f, 0.36f, 0.24f }, { 0.34f, 0.42f, 0.30f } }, POST_[3] = { 0.46f, 0.35f, 0.24f };
    for (int k = 0; k < town_plots(); k++) {
        const float u = (float)town_plot(k, 0), v = (float)town_plot(k, 1), W = HOUSE_W, D = HOUSE_D, out = town_plot(k, 2) == 2 ? 1.0f : -1.0f; const unsigned h = city_hash(q->h, k, 41, 0x70A5u); const int st = c->house[k]; const float *w = WALL[h % 7u];
        if (!st) { put(o, 0, u - 6.0f, 0, v + out * 6.0f, 0.5f, 2.6f, 0.5f, 0.62f, 0.48f, 0.32f, PLANK); continue; }      /* a stake in the grass */
        if (st < 3) {
            put(o, 0, u, -1.4f, v, W, 1.7f, D, 0.50f, 0.41f, 0.31f, PLANK); for (int i = 0; i < 4; i++) put(o, 0, u + (i & 1 ? 1.0f : -1.0f) * (W * 0.5f - 0.5f), 0.3f, v + (i & 2 ? 1.0f : -1.0f) * (D * 0.5f - 0.5f), 0.9f, st > 1 ? 9.4f : 5.6f, 0.9f, POST_[0], POST_[1], POST_[2], PLANK);
            put(o, 0, u, 0.3f, v - out * (D * 0.5f + 3.2f), 6.0f, 1.8f, 2.2f, 0.66f, 0.52f, 0.34f, PLANK);      /* what it is built of */
            if (st > 1) { put(o, 0, u, 0.3f, v - out * (D * 0.5f - 0.3f), W, 6.2f, 0.6f, w[0], w[1], w[2], e->mat_boards); put(o, 0, u - W * 0.5f + 0.3f, 0.3f, v, 0.6f, 4.4f, D, w[0], w[1], w[2], e->mat_boards); for (int s = -1; s <= 1; s += 2) put(o, 0, u, 9.0f, v + (float)s * (D * 0.5f - 0.5f), W, 0.7f, 0.7f, POST_[0], POST_[1], POST_[2], PLANK); }
            continue;
        }
        g_roof = ROOF[(h >> 4) % 4u]; hut(o, u, v, W, D, 9.6f, town_plot(k, 2), w, (h >> 8) % 3u == 0u ? e->mat_stucco : e->mat_boards, e->mat_shingle); g_roof = THATCH;
        put(o, 260.0f, u + (h >> 11 & 1u ? 4.6f : -4.6f), 9.6f, v - out * 3.0f, 1.9f, 6.4f, 1.9f, 0.52f, 0.40f, 0.34f, e->mat_rowbrick);      /* its chimney */
    }
    /* the market: a roof on posts over two counters, and a wall at the back */
    { const float V = -30.0f, W = 34.0f, D = 15.0f, H = 9.6f; put(o, 0, 0, -1.4f, V, W, 1.7f, D, 0.52f, 0.44f, 0.34f, PLANK); put(o, 0, 0, 0.3f, V - D * 0.5f + 0.3f, W, H, 0.6f, 0.62f, 0.52f, 0.38f, e->mat_boards);
      for (int i = 0; i < 4; i++) put(o, 0, -W * 0.5f + 0.7f + (W - 1.4f) / 3.0f * (float)i, 0.3f, V + D * 0.5f - 0.7f, 1.1f, H, 1.1f, 0.44f, 0.34f, 0.24f, PLANK);
      wedge(o, -W * 0.5f - 1.6f, V - D * 0.5f - 1.6f, W * 0.5f + 1.6f, V, H + 0.3f, 5.6f, 0, 0.72f, 0.34f, 0.26f, e->mat_shingle); wedge(o, -W * 0.5f - 1.6f, V, W * 0.5f + 1.6f, V + D * 0.5f + 1.6f, H + 0.3f, 5.6f, 2, 0.72f, 0.34f, 0.26f, e->mat_shingle);
      for (int s = -1; s <= 1; s += 2) put(o, 0, (float)s * 9.0f, 0.3f, V + 1.6f, 12.0f, 3.2f, 2.6f, 0.58f, 0.43f, 0.28f, PLANK); }
    /* the inn: twice a house */
    { static const float INN[3] = { 0.90f, 0.78f, 0.56f }; g_roof = ROOF[0]; hut(o, 0, 30.0f, 34.0f, 18.0f, 12.0f, 0, INN, e->mat_stucco, e->mat_shingle); g_roof = THATCH; put(o, 0, 11.0f, 0.3f, 36.0f, 9.0f, 3.5f, 2.0f, 0.42f, 0.30f, 0.20f, PLANK); put(o, 260.0f, -12.0f, 12.0f, 34.0f, 2.2f, 8.4f, 2.2f, 0.52f, 0.40f, 0.34f, e->mat_rowbrick); }
    /* the square: a fountain, somewhere to play, somewhere to sit. And the town's book, under a roof of its own */
    put(o, 0, 0, -0.6f, -12.0f, 7.4f, 2.3f, 7.4f, 0.70f, 0.68f, 0.64f, e->mat_deck); put(o, 0, 0, 1.7f, -12.0f, 1.5f, 3.8f, 1.5f, 0.74f, 0.72f, 0.68f, e->mat_deck); put(o, 0, -24.0f, -0.6f, 14.0f, 9.0f, 1.7f, 7.0f, 0.60f, 0.46f, 0.30f, PLANK);
    for (int s = -1; s <= 1; s += 2) put(o, 0, (float)s * 12.0f, 0, -12.5f, 1.6f, 1.5f, 6.0f, 0.48f, 0.36f, 0.24f, PLANK);
    put(o, 0, 24.0f, 0, -13.0f, 2.6f, 3.0f, 1.8f, 0.46f, 0.34f, 0.22f, PLANK); for (int s = -1; s <= 1; s += 2) put(o, 0, 24.0f + (float)s * 2.4f, 0, -13.6f, 0.5f, 7.0f, 0.5f, 0.42f, 0.32f, 0.22f, PLANK); put(o, 0, 24.0f, 7.0f, -13.3f, 7.0f, 0.5f, 4.4f, 0.52f, 0.25f, 0.20f, e->mat_shingle);
}
static void post(Out o) {      /* The Men's: a wall, a gate, containers, a barrack, a tower to see the sea from */
    Emit *e = o.e; const float U = 54.0f, V = 44.0f; static const float C[3] = { 0.62f, 0.62f, 0.60f };
    /* (turn 0: u is x, and the jetty is on the -x side, where the gate is) */
    for (int i = 0; i < 8; i++) { float u = -U + 6.75f + 13.5f * (float)i, k = 0.94f + 0.06f * (float)(i % 3); put(o, 0, u, -2.0f, -V, 13.1f, 11.6f, 1.2f, C[0] * k, C[1] * k, C[2] * k, e->mat_deck); put(o, 0, u, -2.0f, V, 13.1f, 11.6f, 1.2f, C[0] * k, C[1] * k, C[2] * k, e->mat_deck); }
    for (int i = 0; i < 7; i++) { float v = -V + 6.3f + 12.57f * (float)i, k = 0.94f + 0.06f * (float)(i % 2); put(o, 0, U, -2.0f, v, 1.2f, 11.6f, 12.2f, C[0] * k, C[1] * k, C[2] * k, e->mat_deck); if (i != 3) put(o, 0, -U, -2.0f, v, 1.2f, 11.6f, 12.2f, C[0] * k, C[1] * k, C[2] * k, e->mat_deck); }
    for (int s = -1; s <= 1; s += 2) { put(o, 0, -U, -1.0f, (float)s * 6.9f, 2.4f, 13.5f, 2.4f, 0.28f, 0.29f, 0.31f, e->mat_deck); put(o, 0, -U + 9.0f, 0, (float)s * 13.0f, 7.0f, 3.4f, 2.4f, 0.55f, 0.51f, 0.40f, e->mat_deck); }      /* gateposts, sandbags */
    static const float GREY[3] = { 0.50f, 0.52f, 0.53f }; hut(o, 34.0f, -27.0f, 30.0f, 18.0f, 10.4f, 2, GREY, e->mat_deck, e->mat_metal);
    static const float BOX[4][3] = { { 0.17f, 0.32f, 0.42f }, { 0.55f, 0.24f, 0.15f }, { 0.26f, 0.38f, 0.26f }, { 0.58f, 0.50f, 0.24f } };      /* containers */
    put(o, 0, 8.0f, 0, 34.0f, 21.0f, 8.8f, 8.6f, BOX[0][0], BOX[0][1], BOX[0][2], e->mat_pump); put(o, 0, 31.0f, 0, 34.0f, 21.0f, 8.8f, 8.6f, BOX[1][0], BOX[1][1], BOX[1][2], e->mat_pump); put(o, 0, 14.0f, 8.8f, 34.0f, 21.0f, 8.8f, 8.6f, BOX[2][0], BOX[2][1], BOX[2][2], e->mat_pump); put(o, 0, -18.0f, 0, -36.0f, 21.0f, 8.8f, 8.6f, BOX[3][0], BOX[3][1], BOX[3][2], e->mat_pump);
    /* the tower in the corner by the gate; the way up it is along the wall */
    const float tu = -44.0f, tv = 34.0f, T = 19.0f;
    for (int i = 0; i < 4; i++) put(o, 0, tu + (i & 1 ? 5.4f : -5.4f), -1.0f, tv + (i & 2 ? 5.4f : -5.4f), 1.1f, T + 1.0f, 1.1f, 0.34f, 0.35f, 0.36f, e->mat_metal);
    put(o, 0, tu, T, tv, 13.0f, 0.8f, 13.0f, 0.40f, 0.40f, 0.41f, e->mat_deck); for (int s = -1; s <= 1; s += 2) { put(o, 0, tu, T + 0.8f, tv + (float)s * 6.2f, 13.0f, 3.2f, 0.6f, 0.44f, 0.46f, 0.42f, e->mat_pump); put(o, 0, tu + (float)s * 5.6f, T + 4.0f, tv, 0.6f, 6.0f, 0.6f, 0.34f, 0.35f, 0.36f, e->mat_metal); }
    put(o, 0, tu - 6.2f, T + 0.8f, tv, 0.6f, 3.2f, 13.0f, 0.44f, 0.46f, 0.42f, e->mat_pump); put(o, 0, tu, T + 10.0f, tv, 15.0f, 0.6f, 15.0f, 0.30f, 0.32f, 0.30f, e->mat_pump);
    wedge(o, tu + 6.5f, tv - 3.0f, tu + 46.5f, tv + 3.0f, 0.0f, T + 0.8f, 3, 0.46f, 0.47f, 0.48f, e->mat_deck);
    put(o, 0, -6.0f, -1.0f, -4.0f, 30.0f, 1.15f, 30.0f, 0.44f, 0.45f, 0.46f, e->mat_deck);      /* where the helicopter comes down */
    put(o, 0, 47.0f, 0, 6.0f, 1.0f, 44.0f, 1.0f, 0.60f, 0.20f, 0.16f, e->mat_metal);           /* the mast */
    static const float at[6][4] = { { 26.0f, -34.0f, 3.4f, 3.4f }, { 30.0f, -34.4f, 3.0f, 3.0f }, { 45.0f, -22.0f, 3.4f, 3.4f }, { -30.0f, -22.0f, 3.4f, 3.4f }, { -26.4f, -22.2f, 3.0f, 3.0f }, { 20.0f, 22.0f, 3.4f, 3.4f } };
    for (int i = 0; i < 6; i++) put(o, 190.0f, at[i][0], i < 3 ? 0.3f : 0, at[i][1], at[i][2], at[i][3], at[i][2], 0.34f, 0.37f, 0.26f, e->mat_pump);
}
#define LOOT_AT(Q) (9000 + (Q)->a * 64 + (Q)->b)      /* (no block of the city has that number) */
static void wreck(Emit *e, const BigoIsle *q) {      /* a ship on the sand, broken in two; you can go into both halves, and up on to the deck */
    BigoCity *c = e->c; const float L = 13.0f, K = q->sy, H = 17.0f, way = (float)q->sway;
    static const float half[10] = { 9.6f, 11.6f, 12.4f, 12.6f, 0, 12.4f, 11.6f, 9.8f, 7.0f, 3.6f };      /* stern to bow; the fifth is not there any more */
    #define SHIP(X, Y, A, WX, HH, WA, S, M) city_box(e, q->sx + (X), K + (Y) + (HH) * 0.5f, q->sz + way * (A), WX, HH, WA, 0.40f * (S), 0.31f * (S), 0.23f * (S), M, 0, 0.0f)
    for (int i = 0; i < 10; i++) {
        float a = ((float)i - 4.5f) * L, w = half[i], n = i < 9 ? half[i + 1] : 1.5f; unsigned h = city_hash(q->h, i, 1, 0x5417u); if (w == 0) continue;
        float drop = i == 3 || i == 5 ? 1.0f : 0.0f, tall = H - (drop > 0 ? 4.0f + (float)(h % 4u) : 0.0f) + (i == 0 ? 7.0f : i >= 8 ? 2.6f : 0.0f);
        for (int s = -1; s <= 1; s += 2) {
            SHIP((float)s * (w * 0.80f), -1.0f, a, 1.3f, 7.4f, L + 0.02f, 0.72f, e->mat_planks); SHIP((float)s * w, 6.0f, a, 1.3f, 5.6f, L + 0.02f, 0.92f, e->mat_planks);
            if (!(s > 0 && i == 6)) SHIP((float)s * (w + 0.2f), 11.4f, a, 1.2f, tall - 11.4f, L + 0.02f, i % 2 ? 1.02f : 0.98f, e->mat_planks);
            SHIP((float)s * (w + 0.5f), 11.0f, a, 1.2f, 0.8f, L + 0.4f, 1.35f, e->mat_planks);      /* the wale */
        }
        SHIP(0, 6.0f, a, w * 2.0f, 0.7f, L + 0.02f, 0.80f, e->mat_planks);                                                                   /* the hold's floor */
        if (i != 2 && i != 6) SHIP(0, 14.2f, a, w * 2.0f, 0.7f, L + 0.02f, 1.18f, e->mat_planks);                                               /* the deck; two hatches in it */
        else for (int s = -1; s <= 1; s += 2) SHIP((float)s * (w * 0.5f + 2.2f), 14.2f, a, w - 4.4f, 0.7f, L + 0.02f, 1.18f, e->mat_planks);
        if (n < w && i > 5) for (int s = -1; s <= 1; s += 2) SHIP((float)s * (n + w) * 0.5f, 6.0f, a + L * 0.5f, w - n + 1.2f, tall - 6.0f, 1.0f, 0.94f, e->mat_planks);
    }
    SHIP(0, -1.0f, -5.0f * L, 18.0f, 25.0f, 1.3f, 0.95f, e->mat_planks); SHIP(0, 6.0f, 5.0f * L, 6.6f, 13.6f, 1.3f, 0.95f, e->mat_planks);              /* the stern, the bow */
    for (int s = -1; s <= 1; s += 2) SHIP((float)s * 6.0f, 14.9f, -3.55f * L, 5.6f, 8.6f, 0.8f, 1.05f, e->mat_boards);                                          /* the captain's cabin, its door */
    SHIP(0, 23.0f, -4.4f * L, 20.4f, 0.8f, L * 1.7f, 1.15f, e->mat_planks);
    for (int k = 0; k < 2; k++) {      /* out of each half's hold up through its hatch */
        float a = k ? 1.5f * L : -2.5f * L; int to = way > 0 ? 0 : 2; static const float rot[4] = { 0.0f, 90.0f, 180.0f, 270.0f }; if (k) to = (to + 2) & 3;
        city_box(e, q->sx, K + 6.7f + 4.1f, q->sz + way * (a + (k ? -1.0f : 1.0f) * 0.0f), 4.0f, 8.2f, L, 0.50f, 0.39f, 0.28f, e->mat_planks, 1, rot[to]);
    }
    SHIP(0, 6.6f, 0.8f * L, 2.2f, 30.0f, 2.2f, 1.1f, e->mat_planks); SHIP(0, 6.6f, -2.0f * L + 1.0f, 2.2f, 17.0f, 2.2f, 1.1f, e->mat_planks);                 /* what is left of two masts */
    #undef SHIP
    for (int k = 0; k < 4; k++) city_detail(e, 200.0f, q->sx + (k & 1 ? 5.5f : -6.0f), K + 6.7f + 1.4f, q->sz + way * (k < 2 ? -1.35f * L : 1.0f * L + 4.0f), 2.8f, 2.8f, 2.8f, 0.52f, 0.38f, 0.24f, e->mat_planks, 0, 0.0f);
    for (int k = 0; k < 3; k++) city_pickup(c, LOOT_AT(q), q->kind, 50 + k, q->sx + (k == 1 ? 6.0f : -6.0f), K + 6.7f + 1.0f, q->sz + way * (k == 0 ? -3.0f * L : k == 1 ? 2.6f * L : 0.9f * L), BIGO_PICKUP_CRATE);
    city_pickup(c, LOOT_AT(q), q->kind, 53, q->sx, K + 14.9f + 1.0f, q->sz - way * 4.4f * L, BIGO_PICKUP_SHRINE);
}
void bigo_emit_isles(Emit *e, int bx, int bz) {
    BigoCity *c = e->c; float P = (float)c->pitch; int a, b; bigo_isle_cell(c, ((float)bx + 0.5f) * P, ((float)bz + 0.5f) * P, &a, &b);
    const BigoIsle *q = bigo_isle(c, -1, 0); if (!q || (int)floorf(q->x / P) != bx || (int)floorf(q->z / P) != bz) q = bigo_isle(c, a, b);      /* (the park may lie over the edge of a cell) */
    if (!q || (int)floorf(q->x / P) != bx || (int)floorf(q->z / P) != bz) return;      /* all of it with the block of its middle */
    BigoIsle keep = *q; q = &keep; Out o = { e, q }; int id = LOOT_AT(q);
    /* the jetty */
    float J = q->jx1 - q->jx0, hw = q->jwide * 0.5f, mid = (q->jx0 + q->jx1) * 0.5f;
    city_box(e, mid, q->jy - 0.45f, q->jz, J, 0.9f, q->jwide, 0.48f, 0.39f, 0.29f, e->mat_planks, 0, 0.0f);
    city_box(e, q->jx1 + 2.0f, q->jy - 0.45f + 0.01f, q->jz, 6.0f, 0.88f, q->jwide, 0.48f, 0.39f, 0.29f, e->mat_planks, 1, 270.0f);      /* down on to the sand */
    for (float x = q->jx0 + 3.0f; x < q->jx1 - 8.0f; x += 19.0f) for (int s = -1; s <= 1; s += 2) { float foot = land(c, q, x, q->jz) - 2.0f, top = q->jy + (s == q->jway || ((int)(x - q->jx0) / 19) & 1 ? 1.9f : -0.2f); city_box(e, x, (foot + top) * 0.5f, q->jz + (float)s * (hw + 0.1f), 1.2f, top - foot, 1.2f, 0.32f, 0.26f, 0.19f, e->mat_planks, 0, 0.0f); }
    for (int k = 0; k < 2; k++) if ((q->h >> (24 + k)) & 1u) city_detail(e, 180.0f, q->jx1 - 12.0f - 5.0f * (float)k, q->jy + 1.3f, q->jz - (float)q->jway * (hw - 1.8f), 2.6f, 2.6f, 2.6f, 0.56f, 0.44f, 0.30f, e->mat_planks, 0, 0.0f);
    /* what grows on it: a trunk is a box, the client draws the rest */
    for (int k = 0, n = bigo_isle_trees(q); k < (q->kind == BIGO_ISLE_WOOD ? 169 : n); k++) {
        float x, y, z; unsigned h; if (!bigo_isle_tree_at(c, q, k, &x, &y, &z, &h)) continue;
        float t = 7.0f + 2.5f * (float)(h & 15u) / 15.0f; city_box(e, x, y + t * 0.5f - 0.6f, z, 1.2f, t + 1.2f, 1.2f, 0.40f, 0.30f, 0.20f, e->mat_bark, 0, 0.0f);
    }
    #define LOOT(K, X, Y, Z, WHAT) city_pickup(c, id, q->kind, K, X, Y, Z, WHAT)
    float x, z;
    switch (q->kind) {
    case BIGO_ISLE_HAVEN: haven(o); if (q->slab) slab(o); bigo_isle_at(q, -14.0f, HALL_V + 4.0f, &x, &z); LOOT(1, x, q->pad[0].y + 1.3f, z, BIGO_PICKUP_CRATE); bigo_isle_at(q, 43.0f, 17.0f, &x, &z); LOOT(2, x, q->pad[0].y + 1.3f, z, BIGO_PICKUP_SHIELD); bigo_isle_at(q, -24.0f, -42.0f, &x, &z); LOOT(3, x, q->pad[0].y + 1.3f, z, BIGO_PICKUP_CRATE); break;
    case BIGO_ISLE_POST: post(o);
        bigo_isle_at(q, -44.0f, 34.0f, &x, &z); LOOT(1, x, q->pad[0].y + 20.8f, z, BIGO_PICKUP_LAUNCHER); bigo_isle_at(q, 34.0f, -29.0f, &x, &z); LOOT(2, x, q->pad[0].y + 1.3f, z, BIGO_PICKUP_SHIELD);
        bigo_isle_at(q, 24.0f, -26.0f, &x, &z); LOOT(3, x, q->pad[0].y + 1.3f, z, BIGO_PICKUP_CRATE); bigo_isle_at(q, 40.0f, 20.0f, &x, &z); LOOT(4, x, q->pad[0].y + 1.0f, z, BIGO_PICKUP_CRATE); bigo_isle_at(q, 14.0f, 34.0f, &x, &z); LOOT(5, x, q->pad[0].y + 18.6f, z, BIGO_PICKUP_SHRINE); break;
    case BIGO_ISLE_WRECK: wreck(e, q); break;
    case BIGO_ISLE_ROCK: {      /* the light, the keeper's house, a wall to keep the keeper in */
        static const float WHITE[3] = { 0.86f, 0.85f, 0.80f };
        put(o, 0, 0, -2.0f, 6.0f, 14.0f, 6.4f, 13.0f, 0.62f, 0.61f, 0.59f, e->mat_deck); put(o, 0, 0, 4.0f, 6.0f, 8.6f, 46.0f, 8.6f, 0.90f, 0.89f, 0.86f, e->mat_pump);
        hut(o, 0, -11.0f, 17.0f, 12.0f, 9.4f, 3, WHITE, e->mat_stucco, e->mat_shingle);
        bigo_isle_at(q, 0, 16.6f, &x, &z); LOOT(1, x, land(c, q, x, z) + 1.0f, z, BIGO_PICKUP_SHRINE); bigo_isle_at(q, 1.0f, -11.0f, &x, &z); LOOT(2, x, q->pad[0].y + 1.3f, z, BIGO_PICKUP_CRATE); break;
    }
    case BIGO_ISLE_WOOD: {      /* somebody stood stones round something, a long time ago */
        for (int k = 0; k < 9; k++) { float t = TAU * (float)k / 9.0f, h = 7.0f + 5.0f * frac(q->h, 200 + k); if (k == 4) h *= 0.35f; put(o, 0, 14.0f * cosf(t), -1.5f, 14.0f * sinf(t), 2.6f + 1.2f * fabsf(sinf(t)), h + 1.5f, 2.6f + 1.2f * fabsf(cosf(t)), 0.40f, 0.42f, 0.36f, e->mat_stucco); }
        put(o, 0, 0, -1.0f, 0, 6.0f, 3.2f, 3.6f, 0.36f, 0.38f, 0.33f, e->mat_stucco); put(o, 0, 0, 2.2f, 0, 7.4f, 0.8f, 4.6f, 0.44f, 0.46f, 0.40f, e->mat_stucco);
        LOOT(1, q->pad[0].x, q->pad[0].y + 1.0f, q->pad[0].z + (q->turn ? -5.0f : 5.0f), BIGO_PICKUP_SHRINE); break;
    }
    case BIGO_ISLE_TOWN: town(o); break;
    case BIGO_ISLE_PARK: park(o); { BigoVert v; for (int k = 0; bigo_isle_vert(q, k, &v); k++) vert(o, &v); } LOOT(1, q->bowx, land(c, q, q->bowx, q->bowz) + 1.0f, q->bowz, BIGO_PICKUP_SHIELD); break;
    case BIGO_ISLE_CRATER: LOOT(1, q->x, land(c, q, q->x, q->z) + 1.0f, q->z, BIGO_PICKUP_SHRINE); break;
    default: break;
    }
    for (int k = 0, left = q->kind == BIGO_ISLE_WRECK || q->kind == BIGO_ISLE_POST || q->kind == BIGO_ISLE_PARK ? 0 : 3; k < 60 && left > 0; k++) { float y; unsigned h; if ((k >= 12 && left < 3) || !bigo_isle_tree_at(c, q, 7 + k * 5, &x, &y, &z, &h)) continue; x += 5.0f; if (land(c, q, x, z) < 1.0f) continue; left--; LOOT(20 + left, x, land(c, q, x, z) + 1.0f, z, BIGO_PICKUP_CRATE); }      /* washed up, or left behind, under a tree */
    #undef LOOT
}
