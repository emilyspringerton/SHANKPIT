/* bigo_campus_nav.c -- ways through NEWELL UNIVERSITY (bigo_campus.h): its cells as nodes, and how far each is from where somebody wants to be. */
#include "bigo_campus.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int campus_lake(int);
#define N CAMPUS_N
#define MOST 90000

/* the ground is the first N x N nodes; then every other storey of every house, w x d each */
static int g_first[CAMPUS_HOUSES_MAX][CAMPUS_STOREYS], g_nodes; static unsigned char g_ok[MOST]; static short g_house_at[N][N];      /* house + 1 */
static struct { short h, s; int first; } g_level[CAMPUS_HOUSES_MAX * CAMPUS_STOREYS]; static int g_levels;
static const signed char DI[4] = { 0, 1, 0, -1 }, DJ[4] = { 1, 0, -1, 0 };

static int stair_way(char c) { return c == 'v' ? 0 : c == '>' ? 1 : c == '^' ? 2 : c == '<' ? 3 : -1; }
static void make(void) {
    if (g_nodes) return;
    int n = N * N; memset(g_ok, 0, sizeof g_ok); memset(g_first, 0xFF, sizeof g_first);
    for (int h = 0; h < bigo_campus_houses(); h++) {
        const CampusHouse *q = bigo_campus_house(h);
        for (int j = 0; j < q->d; j++) for (int i = 0; i < q->w; i++) g_house_at[q->j + j][q->i + i] = (short)(h + 1);
        for (int s = q->lo; s < q->hi; s++) { g_first[h][s + CAMPUS_BELOW] = s ? n : 0; if (!s) continue; g_level[g_levels].h = (short)h; g_level[g_levels].s = (short)s; g_level[g_levels++].first = n; n += q->w * q->d; }
    }
    if (n > MOST) n = MOST;
    static unsigned char shut[N][N]; const CampusOut *o; int m = bigo_campus_out(&o);
    for (int k = 0; k < m; k++) {      /* what stands about out of doors */
        float w = 0, d = 0; switch (o[k].what) { case CAMPUS_OUT_TREE: w = d = 1.7f; break; case CAMPUS_OUT_FOUNTAIN: w = d = 22.0f; break; case CAMPUS_OUT_HEDGE: w = o[k].w; d = o[k].d; break; case CAMPUS_OUT_STATUE: w = o[k].w * 0.8f; d = o[k].d * 0.8f; break; case CAMPUS_OUT_RAPTOR: w = d = 6.4f; break; case CAMPUS_OUT_TABLE: w = d = 2.0f; break; case CAMPUS_OUT_COLUMN: w = d = 3.6f; break; default: break; }
        if (w <= 0) continue;
        for (int j = (int)floorf((o[k].v - d * 0.5f - 0.6f) / CAMPUS_CELL); j <= (int)floorf((o[k].v + d * 0.5f + 0.6f) / CAMPUS_CELL); j++) for (int i = (int)floorf((o[k].u - w * 0.5f - 0.6f) / CAMPUS_CELL); i <= (int)floorf((o[k].u + w * 0.5f + 0.6f) / CAMPUS_CELL); i++) if (i >= 0 && j >= 0 && i < N && j < N) shut[j][i] = 1;
    }
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        int h = g_house_at[j][i] - 1, ok = !shut[j][i], a = campus_lake(0), b = campus_lake(1);
        if (i >= a && j >= b && i < a + campus_lake(2) && j < b + campus_lake(3) && !(i >= campus_lake(4) && i < campus_lake(5))) ok = 0;
        if (h >= 0) { const CampusHouse *q = bigo_campus_house(h); ok = !bigo_campus_blocks(h, 0, i - q->i, j - q->j); }
        g_ok[j * N + i] = (unsigned char)ok;
    }
    for (int l = 0; l < g_levels; l++) { const CampusHouse *q = bigo_campus_house(g_level[l].h); for (int j = 0; j < q->d; j++) for (int i = 0; i < q->w; i++) if (g_level[l].first + j * q->w + i < MOST) g_ok[g_level[l].first + j * q->w + i] = (unsigned char)!bigo_campus_blocks(g_level[l].h, g_level[l].s, i, j); }
    g_nodes = n;
}
int bigo_campus_nodes(void) { make(); return g_nodes; }

typedef struct { int h, s, i, j; } Spot;      /* h -1: out of doors, i and j the campus' own */
static Spot spot(int n) {
    Spot p = { -1, 0, 0, 0 };
    if (n < N * N) { p.i = n % N; p.j = n / N; p.h = g_house_at[p.j][p.i] - 1; if (p.h >= 0) { const CampusHouse *q = bigo_campus_house(p.h); p.i -= q->i; p.j -= q->j; } return p; }
    int lo = 0, hi = g_levels - 1; while (lo < hi) { int m = (lo + hi + 1) / 2; if (g_level[m].first <= n) lo = m; else hi = m - 1; }
    p.h = g_level[lo].h; p.s = g_level[lo].s; int w = bigo_campus_house(p.h)->w; p.i = (n - g_level[lo].first) % w; p.j = (n - g_level[lo].first) / w; return p;
}
static int node_in(int h, int s, int i, int j) {      /* by its place in the house, or out of it again on the ground */
    const CampusHouse *q = bigo_campus_house(h);
    if (s == 0) { i += q->i; j += q->j; return i < 0 || j < 0 || i >= N || j >= N ? -1 : j * N + i; }
    if (s < q->lo || s >= q->hi || i < 0 || j < 0 || i >= q->w || j >= q->d) return -1;
    return g_first[h][s + CAMPUS_BELOW] + j * q->w + i;
}
int bigo_campus_node_of(int h, int s, int i, int j) { make(); int n = node_in(h, s, i, j); return n >= 0 && g_ok[n] ? n : -1; }

/* the four neighbours of a node, up and down the stairs too */
static int next_to(int n, int out[4]) {
    Spot p = spot(n); int k = 0;
    if (p.h < 0) { for (int f = 0; f < 4; f++) { int i = p.i + DI[f], j = p.j + DJ[f]; if (i < 0 || j < 0 || i >= N || j >= N) continue; int m = j * N + i; if (g_ok[m]) { if (g_house_at[j][i]) { const CampusHouse *q = bigo_campus_house(g_house_at[j][i] - 1); if (stair_way(bigo_campus_cell(g_house_at[j][i] - 1, 0, i - q->i, j - q->j)) >= 0) continue; } out[k++] = m; } } return k; }
    char c = bigo_campus_cell(p.h, p.s, p.i, p.j); int way = stair_way(c);
    for (int f = 0; f < 4; f++) {
        int i = p.i + DI[f], j = p.j + DJ[f]; char d = bigo_campus_cell(p.h, p.s, i, j); int s = p.s, dw = stair_way(d);
        if (way >= 0) {
            if (d != c) { if (f == way) { s = p.s + 1; if (stair_way(bigo_campus_cell(p.h, s, i, j)) >= 0) continue; } else if (f != ((way + 2) & 3) || dw >= 0) continue; }      /* off its top is the next storey; off its foot is this one; off its side is a fall */
        } else if (dw >= 0 && dw != f) continue;                                /* on to a flight only at its foot, going up */
        else if (d == 'o') {                                                      /* down a flight that comes up here */
            int up = stair_way(bigo_campus_cell(p.h, p.s - 1, i, j)); if (up < 0 || f != ((up + 2) & 3)) continue; s = p.s - 1;
        }
        int m = node_in(p.h, s, i, j); if (m >= 0 && g_ok[m]) out[k++] = m;
    }
    return k;
}
void bigo_campus_node_at(int n, float *u, float *v, float *y) {
    make(); Spot p = spot(n < 0 || n >= g_nodes ? 0 : n); float a = ((float)p.i + 0.5f) * CAMPUS_CELL, b = ((float)p.j + 0.5f) * CAMPUS_CELL, up = 0;
    if (p.h >= 0) {
        const CampusHouse *q = bigo_campus_house(p.h); a += q->u0; b += q->v0; up = (float)p.s * CAMPUS_STOREY; char c = bigo_campus_cell(p.h, p.s, p.i, p.j); int w = stair_way(c);
        if (w >= 0) { int foot = 0, top = 0; while (bigo_campus_cell(p.h, p.s, p.i - DI[w] * (foot + 1), p.j - DJ[w] * (foot + 1)) == c) foot++; while (bigo_campus_cell(p.h, p.s, p.i + DI[w] * (top + 1), p.j + DJ[w] * (top + 1)) == c) top++; up += CAMPUS_STOREY * ((float)foot + 0.5f) / (float)(foot + top + 1); }
    }
    *u = a; *v = b; *y = up;
}
int bigo_campus_node(float u, float v, float y) {
    make(); int s, i, j, h = bigo_campus_in(u, v, y, &s, &i, &j), best = -1; float bd = 1e9f;
    if (h < 0) { i = (int)floorf(u / CAMPUS_CELL); j = (int)floorf(v / CAMPUS_CELL); if (i < 0 || j < 0 || i >= N || j >= N) return -1; s = 0; }
    for (int dn = 0; dn >= -1; dn--) {      /* (half way up a flight you are over the storey's middle, and its cells are the storey's below) */
        for (int dj = -2; dj <= 2; dj++) for (int di = -2; di <= 2; di++) {
            int n; if (h >= 0) n = node_in(h, s + dn, i + di, j + dj); else { if (dn) continue; n = i + di < 0 || j + dj < 0 || i + di >= N || j + dj >= N ? -1 : (j + dj) * N + i + di; }
            if (n < 0 || !g_ok[n]) continue;
            float a, b, c; bigo_campus_node_at(n, &a, &b, &c); float d = hypotf(a - u, b - v) + 1.5f * fabsf(c - y); if (d < bd) { bd = d; best = n; }
        }
    }
    return bd < 26.0f ? best : -1;
}
void bigo_campus_flow(CampusFlow *f, int target) { bigo_campus_flow_to(f, target, -1); }
void bigo_campus_flow_to(CampusFlow *f, int target, int from) {
    static int *line; make();
    if (!f->dist || f->nodes != g_nodes) { free(f->dist); f->dist = malloc((size_t)g_nodes * sizeof *f->dist); f->nodes = g_nodes; }
    if (!line) line = malloc((size_t)g_nodes * sizeof *line);
    if (!f->dist || !line) { f->target = -1; return; }
    memset(f->dist, 0xFF, (size_t)g_nodes * sizeof *f->dist); f->target = target; f->part = 0; if (target < 0 || target >= g_nodes) return;
    int a = 0, b = 0, to[4]; line[b++] = target; f->dist[target] = 0;
    while (a < b) { int n = line[a++], d = f->dist[n] + 1, k; if (n == from) { f->part = 1; break; } k = next_to(n, to); if (d > 65000) break; while (k-- > 0) if (f->dist[to[k]] == 65535) { f->dist[to[k]] = (unsigned short)d; line[b++] = to[k]; } }      /* (stairs go both ways, so the wave may run backwards) */
}
int bigo_campus_far(const CampusFlow *f, int n) { return f->dist && n >= 0 && n < f->nodes ? f->dist[n] : 65535; }
int bigo_campus_next(const CampusFlow *f, int n) {
    if (bigo_campus_far(f, n) == 65535 || !f->dist[n]) return n;
    int to[4], k = next_to(n, to), best = n, d = f->dist[n]; while (k-- > 0) if (f->dist[to[k]] < d) { d = f->dist[to[k]]; best = to[k]; }
    return best;
}
/* a body can walk straight from (u0, v0) to (u1, v1) on the floor of node a: every cell its shoulders cross is one it can stand on, and no stairs among them */
static int clear_way(int a, float u0, float v0, float u1, float v1, float wide) {
    float l = hypotf(u1 - u0, v1 - v0); int n = (int)(l / 1.3f) + 1; Spot p = spot(a);
    for (int k = 0; k <= n; k++) for (int e = -1; e <= 1; e += 2) {
        float t = (float)k / (float)n, u = u0 + (u1 - u0) * t - (v1 - v0) / (l + 0.01f) * wide * (float)e, v = v0 + (v1 - v0) * t + (u1 - u0) / (l + 0.01f) * wide * (float)e; int i = (int)floorf(u / CAMPUS_CELL), j = (int)floorf(v / CAMPUS_CELL), m = -1;
        if (i < 0 || j < 0 || i >= N || j >= N) return 0;
        if (p.s) { const CampusHouse *q = bigo_campus_house(p.h); m = node_in(p.h, p.s, i - q->i, j - q->j); } else m = j * N + i;
        if (m < 0 || !g_ok[m]) return 0;
        Spot x = spot(m); if (x.h >= 0 && stair_way(bigo_campus_cell(x.h, x.s, x.i, x.j)) >= 0) return 0;
    }
    return 1;
}
/* a door that is shut: nobody sees through it (whoever has business there walks through all the same: bigo_lab.c opens it for him) */
static struct { short h, s, i, j; unsigned char shut; } g_seal[CAMPUS_SEALS * 2];
void bigo_campus_shut(int h, int s, int i, int j, int slot, int shut) { if (slot < 0 || slot >= CAMPUS_SEALS * 2) return; g_seal[slot].h = (short)h; g_seal[slot].s = (short)s; g_seal[slot].i = (short)i; g_seal[slot].j = (short)j; g_seal[slot].shut = (unsigned char)shut; }
static int sealed(int h, int s, int i, int j) { for (int k = 0; k < CAMPUS_SEALS * 2; k++) if (g_seal[k].shut && g_seal[k].h == h && g_seal[k].s == s && g_seal[k].i == i && g_seal[k].j == j) return 1; return 0; }
/* what stands between them hides him: what is tall whoever he is, what is low if he crouches */
int bigo_campus_hides(float u0, float v0, float u1, float v1, float y, int low) {
    float l = hypotf(u1 - u0, v1 - v0); int n = (int)l + 1;
    for (int k = 2; k < n; k++) { float t = (float)k / (float)n; int s, i, j, h = bigo_campus_in(u0 + (u1 - u0) * t, v0 + (v1 - v0) * t, y, &s, &i, &j); if (h < 0) continue; char c = bigo_campus_cell(h, s, i, j); if (c && (strchr("CMVHRaIm", c) || (low && strchr("dkqtTxBKn", c)))) return 1; }
    return 0;
}
int bigo_campus_looks(float u0, float v0, float u1, float v1, float y) {
    float l = hypotf(u1 - u0, v1 - v0); int n = (int)l + 1;
    for (int k = 1; k < n; k++) { float t = (float)k / (float)n; int s, i, j, h = bigo_campus_in(u0 + (u1 - u0) * t, v0 + (v1 - v0) * t, y, &s, &i, &j); if (h < 0) continue; char c = bigo_campus_cell(h, s, i, j); if (c && strchr("#=%~Xb", c)) return 0; if (c == 'D' && s < 0 && sealed(h, s, i, j)) return 0; }
    return 1;
}
int bigo_campus_sees(int a, int b) {
    make(); if (a < 0 || b < 0 || a >= g_nodes || b >= g_nodes) return 0;
    float u0, v0, y0, u1, v1, y1; bigo_campus_node_at(a, &u0, &v0, &y0); bigo_campus_node_at(b, &u1, &v1, &y1);
    return fabsf(y0 - y1) <= 0.1f && clear_way(a, u0, v0, u1, v1, 1.1f);
}

/* ---- the way through it, for whoever hunts --------------------------------------------------------------------------------------------------------------------------------- */
int bigo_campus_route(const BigoCity *c, float fx, float fy, float fz, float tx, float ty, float tz, float *wx, float *wz) {
    const BigoCampus *q = c && c->built ? bigo_campus(c) : NULL; if (!q) return -1;
    float u, v, a, b, G = bigo_campus_y(c); bigo_campus_uv(q, fx, fz, &u, &v); bigo_campus_uv(q, tx, tz, &a, &b);
    if (u < 0 || v < 0 || a < 0 || b < 0 || u >= CAMPUS_SIZE || v >= CAMPUS_SIZE || a >= CAMPUS_SIZE || b >= CAMPUS_SIZE) return -1;
    static struct { CampusFlow f; unsigned used; } kept[4]; static unsigned tick; float y = fy - G, ey = ty > 1e8f ? (bigo_campus_in(a, b, 0, NULL, NULL, NULL) >= 0 ? y : 0.0f) : ty - G; int from = bigo_campus_node(u, v, y), to = bigo_campus_node(a, b, ey); if (from < 0 || to < 0) return -1;
    float hu, hv, hy, eu, ev, eh; bigo_campus_node_at(from, &hu, &hv, &hy); bigo_campus_node_at(to, &eu, &ev, &eh); *wx = tx; *wz = tz;
    if (from == to || (fabsf(hy - eh) < 0.1f && clear_way(from, u, v, a, b, 1.05f))) return 2;      /* nothing between them */
    int k = -1; for (int i = 0; i < 4 && k < 0; i++) if (kept[i].f.dist && (kept[i].f.target == to || (hypotf(u - a, v - b) > 24.0f && kept[i].f.target >= 0 && bigo_campus_sees(kept[i].f.target, to)))) { float p1, p2, p3; bigo_campus_node_at(kept[i].f.target, &p1, &p2, &p3); if (kept[i].f.target == to || hypotf(p1 - a, p2 - b) < 9.0f) k = i; }
    if (k < 0) { k = 0; for (int i = 1; i < 4; i++) if (kept[i].used < kept[k].used) k = i; bigo_campus_flow(&kept[k].f, to); }
    kept[k].used = ++tick; if (bigo_campus_far(&kept[k].f, from) == 65535) return -1;
    int at = from, best = -1; float gu = 0, gv = 0, gy = 0;
    for (int i = 0; i < 12; i++) {      /* as far along it as it is one straight walk from where it stands */
        int m = bigo_campus_next(&kept[k].f, at); if (m == at) break; at = m; float mu, mv, my; bigo_campus_node_at(m, &mu, &mv, &my);
        if (i ? fabsf(my - hy) > 0.1f || !clear_way(from, u, v, mu, mv, 1.05f) : 0) { if (i > 1) break; continue; }
        best = m; gu = mu; gv = mv; gy = my;
    }
    (void)gy; float side = 0; if (best >= 0) { float fu = gu - hu, fv = gv - hv, l = hypotf(fu, fv) + 0.01f; side = fabsf((u - hu) * fv - (v - hv) * fu) / l; }
    if (best < 0 || (hypotf(gu - hu, gv - hv) < CAMPUS_CELL + 0.1f && side > 0.9f)) { gu = hu; gv = hv; }      /* the next cell is round a corner or up a stair: first to the middle of its own */
    bigo_campus_at(q, gu, gv, wx, wz); return 2;
}
