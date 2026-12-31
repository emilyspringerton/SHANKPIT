/* bigo_campus.c -- see bigo_campus.h. The plans, the names and the numbers are PARENA (bigo_campus_plans.prn, bigo_campus_rules.prn). */
#include "bigo_campus.h"
#include "bigo_city_emit.h"
#include "bigo_ground.h"
#include "bigo_water.h"

#include <math.h>
#include <string.h>

int campus_story_patch(int); int campus_patch(int, int); int campus_patches(void); int campus_rail_pm(void); int campus_gap_pm(void); int campus_lake(int); int campus_lake_deep_pm(void); int campus_vault_deep(void);
char *campus_row(int, int, int); int campus_houses(void); int campus_house(int, int); char *campus_house_name(int); int campus_tanks(void); int campus_tank(int, int);
int bigo_city_district_period(void); int bigo_city_raw_district(const BigoCity *c, int cx, int cz);

/* ---- where it lies ---------------------------------------------------------------------------------------------------------------------------- */
static BigoCampus place(const BigoCity *c) {
    BigoCampus q; memset(&q, 0, sizeof q); q.key = c->key; q.cx = q.cz = 1 << 20;
    if (!c->campus) return q;
    int p = bigo_city_district_period(), n = c->kind ? campus_patches() : 1, from = c->kind ? (int)(city_hash(c->seed, 23, 29, 0xCA37u) % (unsigned)n) : 0;
    for (int pass = 0; pass < 2 && !q.is; pass++) for (int k = 0; k < n && !q.is; k++) {
        int cx = c->kind ? campus_patch((from + k) % n, 0) : campus_story_patch(0), cz = c->kind ? campus_patch((from + k) % n, 1) : campus_story_patch(1), ok = 1;
        for (int i = cx * p; i <= cx * p + p && ok; i++) ok = !bigo_highway(c, i) && !bigo_sea_block(c, i);
        for (int e = 0; e < 9 && ok && c->kind; e++) if (!pass || e == 4)      /* not where BIG RIG lives, nor, if it can be helped, next to it: a car park is level too, at a level of its own */
            ok = bigo_city_raw_district(c, cx - 1 + e % 3, cz - 1 + e / 3) != BIGO_DISTRICT_PARK;
        if (!ok) continue;
        q.is = 1; q.cx = cx; q.cz = cz; q.x0 = (float)(cx * p * c->pitch); q.z0 = (float)(cz * p * c->pitch);
        float mx = q.x0 + CAMPUS_SIZE * 0.5f, mz = q.z0 + CAMPUS_SIZE * 0.5f;      /* the gate looks at crossing (0, 0) */
        q.turn = fabsf(mz) >= fabsf(mx) ? (mz < 0 ? 0 : 2) : (mx > 0 ? 1 : 3);
    }
    return q;
}
const BigoCampus *bigo_campus(const BigoCity *c) {
    static BigoCampus kept[8]; static int had[8]; int k = (int)(c->key & 7u);
    if (!had[k] || kept[k].key != c->key) { kept[k] = place(c); had[k] = 1; }
    return kept[k].is ? &kept[k] : NULL;
}
static int cell_of(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
int bigo_campus_block(const BigoCity *c, int bx, int bz) {
    const BigoCampus *q = bigo_campus(c); int p = bigo_city_district_period();
    return q && cell_of(bx, p) == q->cx && cell_of(bz, p) == q->cz;
}
int bigo_campus_mall(const BigoCity *c, int axis, int i, int j) { return bigo_campus_block(c, i, j) && bigo_campus_block(c, axis ? i - 1 : i, axis ? j : j - 1); }
float bigo_campus_y(const BigoCity *c) { const BigoCampus *q = bigo_campus(c); int p = bigo_city_district_period(); return q ? bigo_city_intersection_y(c, q->cx * p + 1, q->cz * p + 1) : 0.0f; }
void bigo_campus_at(const BigoCampus *q, float u, float v, float *x, float *z) {
    const float S = CAMPUS_SIZE;
    switch (q->turn) { case 0: *x = u; *z = v; break; case 1: *x = S - v; *z = u; break; case 2: *x = S - u; *z = S - v; break; default: *x = v; *z = S - u; }
    *x += q->x0; *z += q->z0;
}
void bigo_campus_uv(const BigoCampus *q, float x, float z, float *u, float *v) {
    const float S = CAMPUS_SIZE; x -= q->x0; z -= q->z0;
    switch (q->turn) { case 0: *u = x; *v = z; break; case 1: *u = z; *v = S - x; break; case 2: *u = S - x; *v = S - z; break; default: *u = S - z; *v = x; }
}
float bigo_campus_turn(const BigoCampus *q, float own) { return own - 90.0f * (float)q->turn; }
/* turn 1 takes +v (0) to -x (270) and +u (90) to +z (0) */

/* ---- the plans, read once ------------------------------------------------------------------------------------------------------------------------ */
#define STOREYS CAMPUS_STOREYS
static char g_cell[CAMPUS_HOUSES_MAX][STOREYS][CAMPUS_W][CAMPUS_W]; static CampusHouse g_house[CAMPUS_HOUSES_MAX]; static int g_houses;
static void read_plans(void) {
    if (g_houses) return;
    int n = campus_houses(); if (n > CAMPUS_HOUSES_MAX) n = CAMPUS_HOUSES_MAX;
    memset(g_cell, ' ', sizeof g_cell);
    for (int h = 0; h < n; h++) {
        CampusHouse *q = &g_house[h]; q->i = campus_house(h, 0); q->j = campus_house(h, 1); q->w = campus_house(h, 2); q->d = campus_house(h, 3); q->lo = campus_house(h, 4); q->hi = campus_house(h, 5); q->front = campus_house(h, 6); q->name = campus_house_name(h);
        q->u0 = (float)q->i * CAMPUS_CELL; q->v0 = (float)q->j * CAMPUS_CELL; q->u1 = q->u0 + (float)q->w * CAMPUS_CELL; q->v1 = q->v0 + (float)q->d * CAMPUS_CELL;
        for (int s = q->lo; s < q->hi; s++) for (int j = 0; j < q->d && j < CAMPUS_W; j++) { const char *r = campus_row(h, s, j); for (int i = 0; i < q->w && i < CAMPUS_W && r[i]; i++) g_cell[h][s + CAMPUS_BELOW][j][i] = r[i]; }
    }
    g_houses = n;
}
int bigo_campus_houses(void) { read_plans(); return g_houses; }
const CampusHouse *bigo_campus_house(int h) { read_plans(); return &g_house[h < 0 || h >= g_houses ? 0 : h]; }
char bigo_campus_cell(int h, int s, int i, int j) {
    read_plans(); if (h < 0 || h >= g_houses || s < -CAMPUS_BELOW || s >= STOREYS - CAMPUS_BELOW || i < 0 || j < 0 || i >= CAMPUS_W || j >= CAMPUS_W) return ' ';
    return g_cell[h][s + CAMPUS_BELOW][j][i];
}
int bigo_campus_near(float u, float v, float within, float *dist) {
    int best = -1; float d = within; read_plans();
    for (int h = 0; h < g_houses; h++) {
        const CampusHouse *q = &g_house[h]; float du = u < q->u0 ? q->u0 - u : u > q->u1 ? u - q->u1 : 0.0f, dv = v < q->v0 ? q->v0 - v : v > q->v1 ? v - q->v1 : 0.0f, e = hypotf(du, dv);
        if (e <= d) { d = e; best = h; }
    }
    if (dist) *dist = d;
    return best;
}
int bigo_campus_in(float u, float v, float y, int *s, int *i, int *j) {
    int h = bigo_campus_near(u, v, 0.0f, NULL); if (h < 0) return -1;
    const CampusHouse *q = &g_house[h]; int st = (int)floorf((y + 1.5f) / CAMPUS_STOREY); if (st < q->lo) st = q->lo; if (st >= q->hi) return -1;
    int a = (int)((u - q->u0) / CAMPUS_CELL), b = (int)((v - q->v0) / CAMPUS_CELL); if (a >= q->w) a = q->w - 1; if (b >= q->d) b = q->d - 1;
    if (s) *s = st;
    if (i) *i = a;
    if (j) *j = b;
    return h;
}

int bigo_campus_tanks(const CampusTank **out) {
    static CampusTank t[CAMPUS_TANKS]; static int n;
    if (!n) for (int k = 0; k < campus_tanks() && k < CAMPUS_TANKS; k++) {
        CampusTank *q = &t[n++]; const CampusHouse *h = bigo_campus_house(campus_tank(k, 0)); q->h = campus_tank(k, 0); q->round = campus_tank(k, 7); q->live = campus_tank(k, 10); q->gap = campus_tank(k, 9) > 0;
        q->u0 = h->u0 + (float)campus_tank(k, 1) * CAMPUS_CELL; q->v0 = h->v0 + (float)campus_tank(k, 2) * CAMPUS_CELL; q->u1 = q->u0 + (float)campus_tank(k, 3) * CAMPUS_CELL; q->v1 = q->v0 + (float)campus_tank(k, 4) * CAMPUS_CELL;
        q->y0 = (float)campus_tank(k, 5); q->y1 = (float)campus_tank(k, 6); q->g0 = h->v0 + (float)campus_tank(k, 8) * CAMPUS_CELL; q->g1 = h->v0 + (float)campus_tank(k, 9) * CAMPUS_CELL;
    }
    *out = t; return n;
}

/* ---- walls ------------------------------------------------------------------------------------------------------------------------------------------- */
static int wallish(char c) { return c == '#' || c == '=' || c == '%' || c == 'D' || c == '~' || c == 'X'; }
static int stair(char c) { return c == '^' || c == 'v' || c == '<' || c == '>'; }
int bigo_campus_walls(int h, int s, CampusWall *out, int max) {
    const CampusHouse *q = bigo_campus_house(h); int n = 0; const float C = CAMPUS_CELL, T = CAMPUS_WALL * 0.5f;
    for (int axis = 0; axis < 2; axis++) {
        int L = axis ? q->w : q->d, M = axis ? q->d : q->w;
        #define AT(l, m) (axis ? bigo_campus_cell(h, s, l, m) : bigo_campus_cell(h, s, m, l))
        for (int l = 0; l < L; l++) for (int m = 0; m < M; ) {
            if (!wallish(AT(l, m))) { m++; continue; }
            int e = m; while (e + 1 < M && wallish(AT(l, e + 1))) e++;
            if (e > m) for (int a = m; a <= e; ) {
                int b = a; char c = AT(l, a); while (b + 1 <= e && AT(l, b + 1) == c) b++;
                if (n < max) {
                    CampusWall *w = &out[n++]; w->what = c; w->axis = (unsigned char)axis; w->outer = l == 0 || l == L - 1; w->at = ((float)l + 0.5f) * C;
                    w->a0 = a == m ? ((float)a + 0.5f) * C - T : (float)a * C; w->a1 = b == e ? ((float)b + 0.5f) * C + T : (float)(b + 1) * C;
                    w->i = (short)(axis ? l : a); w->j = (short)(axis ? a : l); w->n = (short)(b - a + 1);
                }
                a = b + 1;
            }
            m = e + 1;
        }
        #undef AT
    }
    return n;
}

/* ---- things ---------------------------------------------------------------------------------------------------------------------------------------------- */
static const signed char DI[4] = { 0, 1, 0, -1 }, DJ[4] = { 1, 0, -1, 0 };
static int near_one(int h, int s, int i, int j, const char *of, int reach) {      /* which way the nearest of them is, 0..3, or -1 */
    for (int r = 1; r <= reach; r++) for (int f = 0; f < 4; f++) { char c = bigo_campus_cell(h, s, i + DI[f] * r, j + DJ[f] * r); if (c != ' ' && strchr(of, c)) return f; }
    return -1;
}
static int open_way(int h, int s, const CampusThing *t) {      /* away from a wall at its back; else the side with the most room */
    int best = 0, most = -1;
    for (int f = 0; f < 4; f++) {
        int room = 0, i = t->i + (f == 1 ? t->w - 1 : t->w / 2 * (f != 3)), j = t->j + (f == 0 ? t->d - 1 : t->d / 2 * (f != 2));
        for (int r = 1; r <= 3; r++) { char c = bigo_campus_cell(h, s, i + DI[f] * r, j + DJ[f] * r); if (!bigo_campus_is_floor(c) || bigo_campus_thing_box(c, NULL, NULL) > 0) break; room++; }
        char back = bigo_campus_cell(h, s, t->i + (f == 3 ? t->w : f == 1 ? -1 : t->w / 2), t->j + (f == 2 ? t->d : f == 0 ? -1 : t->d / 2));
        room = room * 2 + (wallish(back) ? 5 : 0) + ((f & 1) == (t->d > t->w) ? 2 : 0);
        if (room > most) { most = room; best = f; }
    }
    return best;
}
float bigo_campus_thing_box(char c, float *inset, float *foot) {
    static const struct { char c; float h, in; } B[] = { { 'k', 3.7f, 0.4f }, { 'B', 1.9f, 0.0f }, { 'J', 1.1f, 0.9f }, { 'b', 10.0f, 0.5f }, { 'T', 2.7f, 0.6f }, { 'e', 1.6f, 1.0f }, { 's', 1.9f, 0.3f }, { 'q', 3.2f, 0.3f }, { 'S', 1.0f, 0.0f }, { 'A', 1.8f, 0.7f }, { 'K', 3.6f, 0.2f },
        { 'C', 9.0f, 0.6f }, { 'M', 8.0f, 0.4f }, { 'I', 13.0f, 0.0f }, { 'g', 1.3f, 0.2f }, { 'R', 9.0f, 0.5f }, { 'a', 7.0f, 0.8f }, { 'x', 4.6f, 0.7f }, { 'm', 7.0f, 0.5f }, { 'n', 3.6f, 0.7f }, { 'h', 3.0f, 0.1f }, { 't', 2.6f, 1.1f },
        { 'U', 2.8f, 1.1f }, { 'd', 2.9f, 0.5f }, { 'y', 3.9f, -0.6f }, { 'j', 9.6f, 0.3f }, { 'p', 3.0f, 1.2f }, { 'V', 11.0f, 0.3f }, { 'F', 2.4f, -5.0f }, { 'H', 13.0f, 0.8f }, { 'E', 11.0f, -3.0f } };
    if (foot) *foot = 0.0f;
    for (unsigned k = 0; k < sizeof B / sizeof B[0]; k++) if (B[k].c == c) { if (inset) *inset = B[k].in; return B[k].h; }
    if (inset) *inset = 0.0f;
    return 0.0f;
}
int campus_pictures(void);
int bigo_campus_picture(int h, int s, int i, int j) { return (i * 7 + j * 13 + s * 5 + h * 11 + 5) % campus_pictures(); }
int bigo_campus_is_floor(char c) { return c != ' ' && c != 'o' && c != 'L' && !wallish(c); }
int bigo_campus_blocks(int h, int s, int i, int j) {
    char c = bigo_campus_cell(h, s, i, j); if (c == 'D') return 0;
    return wallish(c) || c == ' ' || c == 'o' || c == 'L' || c == 'Q' || (c != 'S' && bigo_campus_thing_box(c, NULL, NULL) > 0.0f) || (h == CAMPUS_REFECTORY && c == '^' ? 0 : 0);
}
int bigo_campus_things(int h, int s, CampusThing *out, int max) {
    const CampusHouse *q = bigo_campus_house(h); int n = 0; static unsigned char used[CAMPUS_W][CAMPUS_W]; memset(used, 0, sizeof used);
    for (int j = 0; j < q->d; j++) for (int i = 0; i < q->w; i++) {
        char c = bigo_campus_cell(h, s, i, j);
        if (used[j][i] || wallish(c) || stair(c) || strchr(" .,:;`*oLQ", c)) continue;
        int w = 1, d = 1;
        if (strchr("kbTesqSAKCMIgGWdnjB", c)) {      /* one long one */
            while (i + w < q->w && !used[j][i + w] && bigo_campus_cell(h, s, i + w, j) == c && !(c == 'M' && w == 3) && !(c == 'C' && w == 5) && !(c == 'n' && w == 1)) w++;
            for (int go = c != 'B'; go && j + d < q->d; ) { for (int k = 0; k < w; k++) go &= !used[j + d][i + k] && bigo_campus_cell(h, s, i + k, j + d) == c; if (go) d++; }
        }
        for (int b = 0; b < d; b++) for (int a = 0; a < w; a++) used[j + b][i + a] = 1;
        if (n >= max) continue;
        CampusThing *t = &out[n++]; t->what = c; t->i = (unsigned char)i; t->j = (unsigned char)j; t->w = (unsigned char)w; t->d = (unsigned char)d; int f = -1, mi = i + w / 2, mj = j + d / 2;
        switch (c) {
        case 'c': case 'u': f = near_one(h, s, i, j, "TtdkqUhy", 1); if (f < 0) f = near_one(h, s, i, j, "S", 6); break;
        case 'e': f = near_one(h, s, mi, mj, "T", 1); if (f < 0) f = near_one(h, s, mi, mj, "QaIPYx", 4); break;
        case 's': f = near_one(h, s, i, j, "t", 2); if (f < 0) f = near_one(h, s, i + w - 1, j, "t", 2); break;
        case 'd': f = near_one(h, s, i, j, "c", 1); if (f < 0) f = near_one(h, s, i + w - 1, j, "c", 1); break;
        case 'k': case 'K': for (int r = 1; r <= 3 && f < 0; r++) for (int e = 0; e < 4 && f < 0; e++) for (int a = 0; a < (e & 1 ? d : w) && f < 0; a++) {      /* where who serves stands */
                int ci = e == 1 ? i + w - 1 + r : e == 3 ? i - r : i + a, cj = e == 0 ? j + d - 1 + r : e == 2 ? j - r : j + a; char o = bigo_campus_cell(h, s, ci, cj); if (o >= '1' && o <= '9') f = e; }
            if (f < 0) f = near_one(h, s, mi, mj, "c", 2);
            break;
        case 'P': case 'w': { int b = -1; for (int e = 0; e < 4; e++) if (bigo_campus_cell(h, s, i + DI[e], j + DJ[e]) == '#') b = e; f = b < 0 ? 0 : (b + 2) & 3; } break;
        case 'A': f = near_one(h, s, mi, mj, "S", 40); if (f < 0) f = 4; break;      /* 4: at the middle of the room */
        default: break;
        }
        t->face = (unsigned char)(f < 0 ? open_way(h, s, t) : f);
    }
    return n;
}

/* ---- floors and rails ------------------------------------------------------------------------------------------------------------------------------------------ */
static int floored(int h, int s, int i, int j) { char c = bigo_campus_cell(h, s, i, j); return c != ' ' && c != 'o' && !(c == 'L' && s > 0); }
int bigo_campus_floor(int h, int s, CampusRect *out, int max) {
    const CampusHouse *q = bigo_campus_house(h); int n = 0; static unsigned char used[CAMPUS_W][CAMPUS_W]; memset(used, 0, sizeof used);
    for (int j = 0; j < q->d; j++) for (int i = 0; i < q->w; i++) {
        if (used[j][i] || !floored(h, s, i, j)) continue;
        int w = 1, d = 1; while (i + w < q->w && !used[j][i + w] && floored(h, s, i + w, j)) w++;
        for (int go = 1; go && j + d < q->d; ) { for (int k = 0; k < w; k++) go &= !used[j + d][i + k] && floored(h, s, i + k, j + d); if (go) d++; }
        for (int b = 0; b < d; b++) for (int a = 0; a < w; a++) used[j + b][i + a] = 1;
        if (n < max) { CampusRect *r = &out[n++]; r->i = (unsigned char)i; r->j = (unsigned char)j; r->w = (unsigned char)w; r->d = (unsigned char)d; }
    }
    return n;
}
static int wants_rail(int h, int s, int i, int j, int f) {      /* (i, j) is a hole and its neighbour that way is floor you could walk off */
    if (bigo_campus_cell(h, s, i, j) != 'o') return 0;
    char c = bigo_campus_cell(h, s, i + DI[f], j + DJ[f]), b = bigo_campus_cell(h, s - 1, i, j); if (!bigo_campus_is_floor(c)) return 0;
    int up = b == 'v' ? 0 : b == '>' ? 1 : b == '^' ? 2 : b == '<' ? 3 : -1;
    return up != f;
}
int bigo_campus_rails(int h, int s, CampusWall *out, int max) {
    const CampusHouse *q = bigo_campus_house(h); int n = 0;
    for (int f = 0; f < 4; f++) {
        int axis = f & 1, L = axis ? q->w : q->d, M = axis ? q->d : q->w;      /* the hole's edge toward f runs along the other way */
        for (int l = 0; l < L; l++) for (int m = 0; m < M; ) {
            #define WANT(m_) wants_rail(h, s, axis ? l : (m_), axis ? (m_) : l, f)
            if (!WANT(m)) { m++; continue; }
            int e = m; while (e + 1 < M && WANT(e + 1)) e++;
            if (n < max) { CampusWall *w = &out[n++]; memset(w, 0, sizeof *w); w->what = 'r'; w->axis = (unsigned char)axis; w->at = ((float)l + (f < 2 ? 1.0f : 0.0f)) * CAMPUS_CELL + (f < 2 ? 0.3f : -0.3f); w->a0 = (float)m * CAMPUS_CELL - 0.3f; w->a1 = (float)(e + 1) * CAMPUS_CELL + 0.3f; w->i = (short)(axis ? l : m); w->j = (short)(axis ? m : l); w->n = (short)(e - m + 1); }
            m = e + 1;
            #undef WANT
        }
    }
    return n;
}

/* ---- what is dug ----------------------------------------------------------------------------------------------------------------------------------------------- */
float bigo_campus_dug(const BigoCampus *q, float x, float z) {
    float u, v; bigo_campus_uv(q, x, z, &u, &v); u /= CAMPUS_CELL; v /= CAMPUS_CELL; const float e = 0.01f;
    for (int h = 0; h < bigo_campus_houses(); h++) { const CampusHouse *t = &g_house[h]; if (t->lo < 0 && u > (float)t->i + 1 - e && u < (float)(t->i + t->w) - 1 + e && v > (float)t->j + 1 - e && v < (float)(t->j + t->d) - 1 + e) return (float)(campus_vault_deep() * -t->lo); }
    float a = (float)campus_lake(0), b = (float)campus_lake(1), w = (float)campus_lake(2), d = (float)campus_lake(3);
    if (u > a + 1 - e && u < a + w - 1 + e && v > b + 1 - e && v < b + d - 1 + e) return (float)campus_lake_deep_pm() * 0.01f;
    return 0.0f;
}

/* ---- out of doors ------------------------------------------------------------------------------------------------------------------------------------------------ */
int bigo_campus_out(const CampusOut **out) {
    static CampusOut q[CAMPUS_OUT_MAX]; static int n;
    if (!n) {
        #define OUT(WHAT, N, I, J, FACE, W, D) do { if (n < CAMPUS_OUT_MAX) { CampusOut *t_ = &q[n++]; t_->what = (WHAT); t_->n = (unsigned char)(N); t_->face = (short)(FACE); t_->u = (float)(I) * CAMPUS_CELL; t_->v = (float)(J) * CAMPUS_CELL; t_->w = (float)(W) * CAMPUS_CELL; t_->d = (float)(D) * CAMPUS_CELL; } } while (0)
        OUT(CAMPUS_OUT_FOUNTAIN, 0, 78, 74, 0, 7, 7);
        /* the bridge, and who minds it */
        OUT(CAMPUS_OUT_RAPTOR, 0, 72.6, 143.4, 0, 1.6, 1.6); OUT(CAMPUS_OUT_RAPTOR, 1, 83.4, 143.4, 0, 1.6, 1.6); OUT(CAMPUS_OUT_RAPTOR, 2, 72.6, 113.6, 0, 1.6, 1.6); OUT(CAMPUS_OUT_RAPTOR, 3, 83.4, 113.6, 0, 1.6, 1.6);
        OUT(CAMPUS_OUT_SIGN, 0, 78, 147.4, 0, 20, 1);
        /* the lawn: trees round it, benches looking at the water, things to look at in its corners, tables by the two kiosks */
        for (int k = 0; k < 7; k++) { float t = 60.0f + 6.0f * (float)k; if (k != 3) OUT(CAMPUS_OUT_TREE, k, t, 57.6, 0, 0, 0);      /* (not in the middle of the walk) */
            if (k < 5) { OUT(CAMPUS_OUT_TREE, k + 7, 57.4, 62.0f + 6.0f * (float)k, 0, 0, 0); OUT(CAMPUS_OUT_TREE, k + 14, 98.6, 62.0f + 6.0f * (float)k, 0, 0, 0); } }
        for (int k = 0; k < 8; k++) { float a = 0.7854f * ((float)k + 0.5f); OUT(CAMPUS_OUT_BENCH, k, 78.0f + 6.4f * sinf(a), 74.0f + 6.4f * cosf(a), a * 57.29578f + 180.0f, 1.6, 0.6); }
        OUT(CAMPUS_OUT_STATUE, 0, 65, 66, 45, 2, 2); OUT(CAMPUS_OUT_STATUE, 1, 91, 66, 315, 2, 2); OUT(CAMPUS_OUT_STATUE, 2, 65, 81, 135, 2, 2); OUT(CAMPUS_OUT_STATUE, 3, 91, 81, 225, 2, 2);
        for (int k = 0; k < 8; k++) OUT(CAMPUS_OUT_TABLE, k, (k < 4 ? 72.0f : 80.0f) + 4.0f * (float)(k & 1), 88.0f + 4.4f * (float)(k >> 1 & 1), 0, 1, 1);
        /* before the tower */
        OUT(CAMPUS_OUT_STATUE, 4, 64, 45.4, 0, 3, 3); OUT(CAMPUS_OUT_STATUE, 5, 92, 45.4, 0, 3, 3);
        for (int k = 0; k < 4; k++) { OUT(CAMPUS_OUT_TREE, 20 + k, 69.0f + 1.0f * (float)(k & 1) + (k & 2 ? 17.0f : 0.0f), 44.0f + 3.0f * (float)(k & 1), 0, 0, 0); OUT(CAMPUS_OUT_BENCH, 8 + k, 73.0f + 3.3f * (float)k, 46.8, 180, 1.6, 0.6); }
        /* the lake: willows on its banks, tables over it */
        for (int k = 0; k < 5; k++) { OUT(CAMPUS_OUT_TREE, 24 + k, 57.4, 117.0f + 6.0f * (float)k, 0, 0, 0); OUT(CAMPUS_OUT_TREE, 29 + k, 98.6, 117.0f + 6.0f * (float)k, 0, 0, 0); }
        for (int k = 0; k < 6; k++) { float t = (k < 3 ? 60.0f : 87.0f) + 4.4f * (float)(k % 3); OUT(CAMPUS_OUT_TABLE, 8 + k, t, 111.6, 0, 1, 1); OUT(CAMPUS_OUT_BENCH, 12 + k, t, 143.4, 180, 1.6, 0.6); }
        /* the garden of the arts, behind it */
        for (int k = 0; k < 6; k++) OUT(CAMPUS_OUT_STATUE, 6 + k, 12.0f + 6.0f * (float)k, 142.6, 0, 2, 2);
        for (int k = 0; k < 5; k++) OUT(CAMPUS_OUT_TREE, 34 + k, 15.0f + 6.0f * (float)k, 146.4, 0, 0, 0);
        /* and wherever else there is room */
        for (int k = 0; k < 6; k++) { OUT(CAMPUS_OUT_TREE, 39 + k, 112.0f + 6.6f * (float)k, 143.6, 0, 0, 0); if (k < 5) { OUT(CAMPUS_OUT_TREE, 45 + k, 12.0f + 8.0f * (float)k, 52.0f - 5.2f, 0, 0, 0); } }
        for (int k = 0; k < 7; k++) { OUT(CAMPUS_OUT_TREE, 50 + k, 61.0f + 5.6f * (float)k, 7.8, 0, 0, 0); }
        for (int k = 0; k < 4; k++) { OUT(CAMPUS_OUT_TREE, 57 + k, 7.6, 14.0f + 8.0f * (float)k, 0, 0, 0); OUT(CAMPUS_OUT_TREE, 61 + k, 7.6, 62.0f + 9.0f * (float)k, 0, 0, 0); OUT(CAMPUS_OUT_TREE, 65 + k, 148.6, 62.0f + 9.0f * (float)k, 0, 0, 0); }
        OUT(CAMPUS_OUT_BIKES, 0, 111, 49.4, 0, 5, 1); OUT(CAMPUS_OUT_BIKES, 1, 100.6, 92, 90, 1, 5);
        for (int k = 0; k < 6; k++) OUT(CAMPUS_OUT_COLUMN, k, 45.7, 70.0f + 3.2f * (float)k + (k > 2 ? 1.6f : -1.6f) + 1.0f, 0, 0.9, 0.9);      /* before the library's door */
        /* lamps down both sides of the walks, and a banner on every other one */
        for (int line = 0; line < 2; line++) for (int axis = 0; axis < 2; axis++) for (int k = 0; k < 14; k++) for (int side = 0; side < 2; side++) {
            float a = 10.0f + 10.4f * (float)k, L = line ? 104.0f : 52.0f, o = L + (side ? 3.75f : -3.75f); if (fabsf(a - 52.0f) < 5.5f || fabsf(a - 104.0f) < 5.5f) continue;
            if (axis) OUT(CAMPUS_OUT_LAMP, k * 2 + side, o, a, side ? 270 : 90, 0, 0); else OUT(CAMPUS_OUT_LAMP, k * 2 + side, a, o, side ? 180 : 0, 0, 0);
        }
        /* a hedge round all of it, open where the walks and the gate are */
        static const float gap[3][2] = { { 7.0f, 47.4f }, { 56.6f, 99.4f }, { 108.6f, 149.0f } };
        for (int k = 0; k < 3; k++) for (int side = 0; side < 2; side++) {
            float a = gap[k][0], b = gap[k][1], o = side ? 149.0f : 7.0f; OUT(CAMPUS_OUT_HEDGE, 0, o, (a + b) * 0.5f, 0, 0.8, b - a);
            if (side && k == 1) { OUT(CAMPUS_OUT_HEDGE, 0, (a + 68.6f) * 0.5f, o, 0, 68.6f - a, 0.8); OUT(CAMPUS_OUT_HEDGE, 0, (b + 87.4f) * 0.5f, o, 0, b - 87.4f, 0.8); } else OUT(CAMPUS_OUT_HEDGE, 0, (a + b) * 0.5f, o, 0, b - a, 0.8);
        }
        #undef OUT
    }
    *out = q; return n;
}

/* ---- the level ---------------------------------------------------------------------------------------------------------------------------------------------------- */
#define OPEN_WITHIN 93.0f                 /* nothing may come or go within 60 of you, and the city is only built again every 32 */
typedef struct { Emit *e; const BigoCampus *q; float y, fu, fv; } Put;
static int near_line(const Put *p, float u0, float u1, float v0, float v1) { float du = p->fu < u0 ? u0 - p->fu : p->fu > u1 ? p->fu - u1 : 0, dv = p->fv < v0 ? v0 - p->fv : p->fv > v1 ? p->fv - v1 : 0; return du * du + dv * dv < 64.0f * 64.0f; }
static void put_of(const Put *p, float u0, float v0, float u1, float v1, float y0, float y1, const float *c, int mat) {
    float ax, az, bx, bz; bigo_campus_at(p->q, u0, v0, &ax, &az); bigo_campus_at(p->q, u1, v1, &bx, &bz);
    city_box(p->e, (ax + bx) * 0.5f, p->y + (y0 + y1) * 0.5f, (az + bz) * 0.5f, fabsf(bx - ax), y1 - y0, fabsf(bz - az), c[0], c[1], c[2], mat, 0, 0.0f);
}
static void put(const Put *p, float u0, float v0, float u1, float v1, float y0, float y1, int mat) { static const float grey[3] = { 0.8f, 0.8f, 0.8f }; put_of(p, u0, v0, u1, v1, y0, y1, grey, mat); }
static void climb(const Put *p, float u0, float v0, float u1, float v1, float y0, float rise, int way) {      /* way: 0 +v, 1 +u, 2 -v, 3 -u */
    float ax, az, bx, bz; bigo_campus_at(p->q, u0, v0, &ax, &az); bigo_campus_at(p->q, u1, v1, &bx, &bz);
    float along = way & 1 ? u1 - u0 : v1 - v0, across = way & 1 ? v1 - v0 : u1 - u0; int dir = (way + 4 - p->q->turn) & 3;
    city_box(p->e, (ax + bx) * 0.5f, p->y + y0 + rise * 0.5f, (az + bz) * 0.5f, across, rise, along, 0.8f, 0.8f, 0.8f, p->e->mat_campus, 1, (float)dir * 90.0f);
}
static unsigned char g_open[CAMPUS_HOUSES_MAX][STOREYS];
int bigo_campus_open(int h, int s) { return h >= 0 && h < CAMPUS_HOUSES_MAX && s >= -CAMPUS_BELOW && s < STOREYS - CAMPUS_BELOW && g_open[h][s + CAMPUS_BELOW]; }

/* where the last build was seen from decides which storeys are there in full */
static int storey_of(const CampusHouse *t, float y) { int s = (int)floorf((y + 1.5f) / CAMPUS_STOREY); return s < t->lo ? t->lo : s >= t->hi ? t->hi - 1 : s; }
int bigo_campus_needs(const BigoCity *c, float x, float y, float z) {
    const BigoCampus *q = bigo_campus(c); float u, v, a, b; if (!q || !c->built) return 0;
    bigo_campus_uv(q, x, z, &u, &v); int h = bigo_campus_near(u, v, OPEN_WITHIN, NULL); if (h < 0) return 0;
    bigo_campus_uv(q, c->fx, c->fz, &a, &b);
    int in = bigo_campus_near(u, v, 0, NULL) == h, was = bigo_campus_near(a, b, 0, NULL) == h; if (in != was) return 1;      /* through the door */
    float g = bigo_campus_y(c); return storey_of(&g_house[h], y - g) != storey_of(&g_house[h], c->fy - g);
}

/* the outer walls of a storey you are not on: its windows are wall, its doors are doors, and what stands in a line is one box */
static void outer_walls(const Put *p, const CampusHouse *t, int s, const CampusWall *w, int n) {
    float H = CAMPUS_STOREY - CAMPUS_SLAB, Y = CAMPUS_STOREY * (float)s, T = s < 0 ? CAMPUS_CELL * 0.5f : CAMPUS_WALL * 0.5f, U = t->u0, V = t->v0; static unsigned char used[CAMPUS_WALLS_MAX]; memset(used, 0, sizeof used);
    for (int k = 0; k < n; k++) {
        const CampusWall *q = &w[k]; if (!q->outer || q->what == 'X' || used[k]) continue;
        float a0 = q->a0, a1 = q->a1, y0 = q->what == 'D' ? CAMPUS_DOOR : 0.0f;
        for (int again = q->what != 'D'; again; ) { again = 0; for (int m = k + 1; m < n; m++) { const CampusWall *o = &w[m]; if (used[m] || !o->outer || o->what == 'X' || o->what == 'D' || o->axis != q->axis || fabsf(o->at - q->at) > 0.01f) continue; if (fabsf(o->a0 - a1) < 0.01f) a1 = o->a1; else if (fabsf(o->a1 - a0) < 0.01f) a0 = o->a0; else continue; used[m] = 1; again = 1; } }
        if (q->axis) put(p, U + q->at - T, V + a0, U + q->at + T, V + a1, Y + y0, Y + H, p->e->mat_campus); else put(p, U + a0, V + q->at - T, U + a1, V + q->at + T, Y + y0, Y + H, p->e->mat_campus);
    }
}
static void emit_storey(const Put *p, int h, int s, int vs, int in) {      /* in: you are inside. The storeys over and under yours have their walls, yours has all that is in it */
    const CampusHouse *t = &g_house[h]; static CampusWall w[CAMPUS_WALLS_MAX]; static CampusThing th[CAMPUS_THINGS_MAX]; static CampusRect r[200]; const float C = CAMPUS_CELL, U = t->u0, V = t->v0, H = CAMPUS_STOREY - CAMPUS_SLAB, Y = CAMPUS_STOREY * (float)s;
    int solid = p->e->mat_campus, clear = p->e->mat_pane, full = abs(s - vs) <= in, panes = s == vs, n;
    if (vs >= 0 && s < -1) return;                                /* (from upstairs what is under the vault is no use to anybody) */
    if (s > t->lo && (s <= vs || (in && s - vs <= 1))) {      /* every floor there is under you: whoever comes after you comes up over them */
        n = bigo_campus_floor(h, s, r, 200); for (int k = 0; k < n; k++) put(p, U + (float)r[k].i * C, V + (float)r[k].j * C, U + (float)(r[k].i + r[k].w) * C, V + (float)(r[k].j + r[k].d) * C, Y - CAMPUS_SLAB, Y, solid); }
    for (int j = 0; j < t->d; j++) for (int i = 0; i < t->w; i++) {      /* its stairs, whole flights */
        char c = bigo_campus_cell(h, s, i, j); if (!stair(c) || bigo_campus_cell(h, s, i - 1, j) == c || bigo_campus_cell(h, s, i, j - 1) == c) continue;
        int a = 1, b = 1; while (bigo_campus_cell(h, s, i + a, j) == c) a++; while (bigo_campus_cell(h, s, i, j + b) == c) b++;
        climb(p, U + (float)i * C, V + (float)j * C, U + (float)(i + a) * C, V + (float)(j + b) * C, Y, CAMPUS_STOREY, c == 'v' ? 0 : c == '>' ? 1 : c == '^' ? 2 : 3);
    }
    if (!full) {
        if (s) return;      /* the ground floor keeps its doors, so that they can come in */
        outer_walls(p, t, s, w, bigo_campus_walls(h, s, w, CAMPUS_WALLS_MAX));
        return;
    }
    g_open[h][s + CAMPUS_BELOW] = (unsigned char)panes;
    n = bigo_campus_walls(h, s, w, CAMPUS_WALLS_MAX); if (!panes) outer_walls(p, t, s, w, n);
    for (int k = 0; k < n; k++) {
        const CampusWall *q = &w[k]; float T = CAMPUS_WALL * 0.5f, y0 = 0, y1 = H; if (!panes && q->outer) continue; int m = solid;
        if (s != vs && !q->outer && !(q->axis ? near_line(p, U + q->at, U + q->at, V + q->a0, V + q->a1) : near_line(p, U + q->a0, U + q->a1, V + q->at, V + q->at))) continue;      /* (the ones you might come up beside) */
        if (q->what == 'X') continue;                             /* (a lift's gate: bigo_campus_lift) */
        if (q->what == 'D') y0 = CAMPUS_DOOR;
        if (q->what == '~') y0 = (float)campus_gap_pm() * 0.01f;
        if (s < 0 && q->outer) T = C * 0.5f;                       /* down there the walls are what holds the earth back */
        int glass = q->what == '=' || q->what == '%', bits = 1;
        if (glass && panes) { m = clear; T = 0.25f; bits = (int)((q->a1 - q->a0) / (3.01f * C)) + 1; }
        for (int b = 0; b < bits; b++) {
            float a0 = q->a0 + (q->a1 - q->a0) * (float)b / (float)bits, a1 = q->a0 + (q->a1 - q->a0) * (float)(b + 1) / (float)bits;
            if (q->axis) put(p, U + q->at - T, V + a0, U + q->at + T, V + a1, Y + y0, Y + y1, m); else put(p, U + a0, V + q->at - T, U + a1, V + q->at + T, Y + y0, Y + y1, m);
        }
    }
    n = bigo_campus_rails(h, s, w, CAMPUS_WALLS_MAX);
    for (int k = 0; k < n; k++) { const CampusWall *q = &w[k]; float y1 = Y + (float)campus_rail_pm() * 0.01f; if (q->axis) put(p, U + q->at - 0.25f, V + q->a0, U + q->at + 0.25f, V + q->a1, Y, y1, solid); else put(p, U + q->a0, V + q->at - 0.25f, U + q->a1, V + q->at + 0.25f, Y, y1, solid); }
    n = s == vs ? bigo_campus_things(h, s, th, CAMPUS_THINGS_MAX) : 0;
    for (int k = 0; k < n; k++) {
        if (th[k].what == 'j') {      /* a sheet of coloured glass: it breaks */
            static const float INK[7][3] = { { 0.95f, 0.16f, 0.30f }, { 0.98f, 0.56f, 0.10f }, { 0.96f, 0.86f, 0.20f }, { 0.16f, 0.86f, 0.46f }, { 0.12f, 0.70f, 0.98f }, { 0.44f, 0.30f, 0.98f }, { 0.96f, 0.30f, 0.86f } }; const float *c = INK[(th[k].i * 3 + th[k].j * 5) % 7];
            float a0 = U + (float)th[k].i * C, b0 = V + (float)th[k].j * C, a1 = a0 + (float)th[k].w * C, b1 = b0 + (float)th[k].d * C, m; if (th[k].w >= th[k].d) { m = (b0 + b1) * 0.5f; a0 += 0.5f; a1 -= 0.5f; b0 = m - 0.17f; b1 = m + 0.17f; } else { m = (a0 + a1) * 0.5f; b0 += 0.5f; b1 -= 0.5f; a0 = m - 0.17f; a1 = m + 0.17f; }
            put_of(p, a0, b0, a1, b1, Y + 0.4f, Y + 9.6f, c, p->e->mat_stained); continue;
        }
        float in, up = bigo_campus_thing_box(th[k].what, &in, NULL); if (up <= 0 || (th[k].what == 'A' && th[k].w * th[k].d < 3)) continue;
        put(p, U + (float)th[k].i * C + in, V + (float)th[k].j * C + in, U + (float)(th[k].i + th[k].w) * C - in, V + (float)(th[k].j + th[k].d) * C - in, Y, Y + up, solid);
    }
}
static void emit_house(const Put *p, int h, float fu, float fv, float fy) {
    const CampusHouse *t = &g_house[h]; int solid = p->e->mat_campus; float top = CAMPUS_STOREY * (float)t->hi, C = CAMPUS_CELL;
    float du = fu < t->u0 ? t->u0 - fu : fu > t->u1 ? fu - t->u1 : 0.0f, dv = fv < t->v0 ? t->v0 - fv : fv > t->v1 ? fv - t->v1 : 0.0f;
    int at = bigo_campus_near(fu, fv, 0, NULL), up = at >= 0 && storey_of(&g_house[at], fy) != 0;      /* upstairs in one of them the others are a view */
    if (hypotf(du, dv) > OPEN_WITHIN || (up && at != h)) { put(p, t->u0 + 1.6f, t->v0 + 1.6f, t->u1 - 1.6f, t->v1 - 1.6f, 0, top, solid); return; }
    int vs = storey_of(t, fy), in = du <= 0 && dv <= 0;
    for (int s = t->lo; s < t->hi; s++) emit_storey(p, h, s, vs, in);
    put(p, t->u0, t->v0, t->u1, t->v1, top - CAMPUS_SLAB, top, solid);
    const CampusTank *q; int nt = bigo_campus_tanks(&q);      /* the aquariums, whole: a drum is three boxes, one with a way through it is what stands beside the way and what is over it */
    for (int k = 0; k < nt && in; k++, q++) {
        if (q->h != h) continue; float u = (q->u0 + q->u1) * 0.5f, v = (q->v0 + q->v1) * 0.5f, r = (q->u1 - q->u0) * 0.5f - 0.4f;
        if (q->round) { put(p, u - r, v - r * 0.42f, u + r, v + r * 0.42f, q->y0, q->y1, solid); put(p, u - r * 0.42f, v - r, u + r * 0.42f, v + r, q->y0, q->y1, solid); put(p, u - r * 0.72f, v - r * 0.72f, u + r * 0.72f, v + r * 0.72f, q->y0, q->y1, solid); }
        else if (q->gap) { put(p, q->u0, q->v0, q->u1, q->g0, q->y0, q->y1, solid); put(p, q->u0, q->g1, q->u1, q->v1, q->y0, q->y1, solid); put(p, q->u0, q->g0, q->u1, q->g1, q->y0 + CAMPUS_ARCH - 0.6f, q->y1, solid); }
        else put(p, q->u0 + 0.2f, q->v0 + 0.2f, q->u1 - 0.2f, q->v1 - 0.2f, q->y0, q->y1, solid);
    }
    for (int part = 0; part < 2; part++) {      /* the outer walls of the storeys you are not near: four of them, in one piece */
        int a = part ? (vs + in + 1 > 1 ? vs + in + 1 : 1) : 1, b = part ? t->hi : vs - in; if (b <= a) continue;
        float y0 = CAMPUS_STOREY * (float)a, y1 = CAMPUS_STOREY * (float)b - CAMPUS_SLAB, m = C * 0.5f, T = CAMPUS_WALL * 0.5f;
        put(p, t->u0 + m - T, t->v0 + m - T, t->u1 - m + T, t->v0 + m + T, y0, y1, solid); put(p, t->u0 + m - T, t->v1 - m - T, t->u1 - m + T, t->v1 - m + T, y0, y1, solid);
        put(p, t->u0 + m - T, t->v0 + m + T, t->u0 + m + T, t->v1 - m - T, y0, y1, solid); put(p, t->u1 - m - T, t->v0 + m + T, t->u1 - m + T, t->v1 - m - T, y0, y1, solid);
    }
}
void bigo_emit_campus(Emit *e, int bx, int bz) {      /* all of it at once, with its middle block; if only the edge of it is in the window, the blocks that are */
    BigoCity *c = e->c; const BigoCampus *q = bigo_campus(c); int p = bigo_city_district_period(); if (!q) return;
    Put w = { e, q, bigo_campus_y(c), 0, 0 }; float fu, fv, P = (float)c->pitch; bigo_campus_uv(q, c->fx, c->fz, &fu, &fv); w.fu = fu; w.fv = fv; float fy = c->fy - w.y;
    if (bx == q->cx * p + 1 && bz == q->cz * p + 1) memset(g_open, 0, sizeof g_open);
    #define MINE(U, V) (bigo_campus_at(q, U, V, &x, &z), (int)floorf(x / P) == bx && (int)floorf(z / P) == bz)
    float x, z; const CampusOut *o; int n = bigo_campus_out(&o);
    for (int h = 0; h < bigo_campus_houses(); h++) { const CampusHouse *t = &g_house[h]; if (MINE((t->u0 + t->u1) * 0.5f, (t->v0 + t->v1) * 0.5f)) emit_house(&w, h, fu, fv, fy); }
    for (int k = 0; k < n; k++) {
        const CampusOut *t = &o[k]; if (!MINE(t->u, t->v)) continue; int m = e->mat_campus;
        switch (t->what) {
        case CAMPUS_OUT_TREE: { float tall = 17.0f + 7.0f * (float)(city_hash(c->seed, k, 3, 0x73EAu) % 100u) * 0.01f; city_box(e, x, w.y + tall * 0.5f - 0.5f, z, 1.7f, tall + 1.0f, 1.7f, 0.36f, 0.28f, 0.20f, e->mat_bark, 0, 0.0f); break; }
        case CAMPUS_OUT_FOUNTAIN: put(&w, t->u - 11.0f, t->v - 11.0f, t->u + 11.0f, t->v + 11.0f, 0, 2.2f, m); break;
        case CAMPUS_OUT_HEDGE: put(&w, t->u - t->w * 0.5f, t->v - t->d * 0.5f, t->u + t->w * 0.5f, t->v + t->d * 0.5f, 0, 4.6f, m); break;
        case CAMPUS_OUT_STATUE: put(&w, t->u - t->w * 0.4f, t->v - t->d * 0.4f, t->u + t->w * 0.4f, t->v + t->d * 0.4f, 0, 8.0f, m); break;
        case CAMPUS_OUT_RAPTOR: put(&w, t->u - 3.2f, t->v - 3.2f, t->u + 3.2f, t->v + 3.2f, 0, 12.0f, m); break;
        case CAMPUS_OUT_COLUMN: put(&w, t->u - 1.8f, t->v - 1.8f, t->u + 1.8f, t->v + 1.8f, 0, 30.0f, m); break;
        case CAMPUS_OUT_TABLE: put(&w, t->u - 1.0f, t->v - 1.0f, t->u + 1.0f, t->v + 1.0f, 0, 2.7f, m); break;
        case CAMPUS_OUT_SIGN: for (int s = -1; s <= 1; s += 2) put(&w, t->u + 34.0f * (float)s - 3.0f, t->v - 3.0f, t->u + 34.0f * (float)s + 3.0f, t->v + 3.0f, 0, 26.0f, m); put(&w, t->u - 37.0f, t->v - 2.0f, t->u + 37.0f, t->v + 2.0f, 19.0f, 26.0f, m); break;
        default: break;
        }
    }
    float a = (float)campus_lake(0), b = (float)campus_lake(1), d = (float)campus_lake(3), l0 = (float)campus_lake(4) * CAMPUS_CELL, l1 = (float)campus_lake(5) * CAMPUS_CELL; (void)a;
    if (MINE((l0 + l1) * 0.5f, (b + d * 0.5f) * CAMPUS_CELL)) {      /* the bridge: flush with the ground, a rail on either side */
        float v0 = b * CAMPUS_CELL, v1 = (b + d) * CAMPUS_CELL; put(&w, l0, v0, l1, v1, -1.2f, 0, e->mat_campus);
        put(&w, l0, v0 + 2.0f, l0 + 0.8f, v1 - 2.0f, 0, 3.3f, e->mat_campus); put(&w, l1 - 0.8f, v0 + 2.0f, l1, v1 - 2.0f, 0, 3.3f, e->mat_campus);
    }
    #undef MINE
}
