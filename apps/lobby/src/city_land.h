/* city_land.h -- the ground of BIG_O's city, drawn: streets, kerbs and pavements, lawns, car parks, banks, driveways and the paint on it.
 *
 * Founder 2026-12-24, with a painting: houses up a hill and a road that climbs to them. The ground is a height every four units
 * (packages/world/bigo_ground.c; physics.h stands on the same numbers). One tile is what lies between a crossing and the next ones; it is
 * made once, when it comes into the window: fine (every height there is, and everything that lies on it) for the nine round you, coarse
 * further off. Its light is worked out again when the light has changed. Plain arrays, one call a texture, which is what gl4es likes. */
#ifndef CITY_LAND_H
#define CITY_LAND_H
#include "../../../packages/world/bigo_ground.h"

enum { LAND_ROAD, LAND_GUTTER, LAND_YARD, LAND_PAVE, LAND_KERB, LAND_GRASS, LAND_BANK, LAND_LANE, LAND_PATH, LAND_PAINT, LAND_KINDS };      /* the last three lie on the others */
typedef struct { float x, y, z, u, v; unsigned char c[4]; } LandVert;
typedef struct { float k; signed char nx, nz; unsigned char kind, a; } LandMore;                    /* its own shade, which way it leans */
typedef struct { unsigned seed; int bx, bz, fine, ok, nv; LandVert *v; LandMore *m; unsigned short *i; int at[LAND_KINDS + 1]; float lit[6]; } LandTile;
static LandTile g_land[8][8];

#define LAND_V 52000
#define LAND_I 90000
static LandVert g_land_v[LAND_V]; static LandMore g_land_m[LAND_V];
static unsigned short g_land_i[LAND_KINDS][LAND_I]; static int g_land_nv, g_land_ni[LAND_KINDS];

static const struct { float per, r, g, b; } LAND_LOOK[LAND_KINDS] = {
    [LAND_ROAD] = { 1.0f / 20.0f, 0.95f, 0.95f, 0.96f }, [LAND_GUTTER] = { 1.0f / 20.0f, 0.70f, 0.70f, 0.72f }, [LAND_YARD] = { 1.0f / 20.0f, 0.94f, 0.94f, 0.95f }, [LAND_LANE] = { 1.0f / 20.0f, 0.92f, 0.92f, 0.94f },
    [LAND_PAVE] = { 1.0f / 18.0f, 0.93f, 0.92f, 0.90f }, [LAND_KERB] = { 1.0f / 18.0f, 1.16f, 1.14f, 1.08f }, [LAND_PATH] = { 1.0f / 18.0f, 1.00f, 0.98f, 0.94f },
    [LAND_GRASS] = { 1.0f / 46.0f, 1.02f, 1.02f, 1.00f }, [LAND_BANK] = { 1.0f / 16.0f, 0.86f, 0.85f, 0.83f }, [LAND_PAINT] = { 1.0f / 9.0f, 1.22f, 1.20f, 1.10f },
};
static GLuint land_texture(int kind) {
    return kind == LAND_GRASS ? g_city_yard_tex[0].tex_id : kind == LAND_BANK ? g_city_concrete_tex.tex_id : kind <= LAND_YARD || kind == LAND_LANE ? g_city_asphalt_tex.tex_id : g_city_pavement_tex.tex_id;
}

static float land_y(float x, float z) { return bigo_city_ground_y(&g_bigo_city, x, z); }
/* years of weather, in patches: 0..1, smooth */
static float land_noise(float x, float z, float size) {
    float gx = floorf(x / size), gz = floorf(z / size), fx = x / size - gx, fz = z / size - gz, v[4];
    for (int i = 0; i < 4; i++) {
        unsigned h = (unsigned)(int)(gx + (float)(i & 1)) * 73856093u ^ (unsigned)(int)(gz + (float)(i >> 1)) * 19349663u ^ (unsigned)(int)size * 83492791u;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16; v[i] = (float)(h & 0xFFFFu) / 65535.0f;
    }
    fx = fx * fx * (3 - 2 * fx); fz = fz * fz * (3 - 2 * fz);
    float a = v[0] + (v[1] - v[0]) * fx, b = v[2] + (v[3] - v[2]) * fx;
    return a + (b - a) * fz;
}
static int g_land_on; static float g_land_on_y;      /* not the ground: a bridge, this high */
static int g_land_bent;      /* what is being laid belongs to the street, or is the land itself: it bends with the street */
static int land_vert(int kind, float x, float z, float up, float a, float ox, float oz) {
    if (g_land_nv >= LAND_V) return 0;
    if (g_land_bent) bigo_street_bend_to(&g_bigo_city, &x, &z);
    LandVert *v = &g_land_v[g_land_nv]; LandMore *m = &g_land_m[g_land_nv]; float per = LAND_LOOK[kind].per;
    v->x = x; v->y = (g_land_on ? g_land_on_y : land_y(x, z)) + up; v->z = z; v->u = x * per - floorf(ox * per); v->v = z * per - floorf(oz * per);
    float dx = land_y(x + 2, z) - land_y(x - 2, z), dz = land_y(x, z + 2) - land_y(x, z - 2); if (g_land_on) dx = dz = 0; float l = 1.0f / sqrtf(dx * dx + dz * dz + 16.0f);
    m->nx = (signed char)(-dx * l * 120.0f); m->nz = (signed char)(-dz * l * 120.0f);
    m->k = kind == LAND_PAINT ? 1.0f : 0.80f + 0.24f * land_noise(x, z, 47.0f) + 0.16f * land_noise(x, z, 13.0f); m->kind = (unsigned char)kind; m->a = (unsigned char)(a * 255.0f);
    return g_land_nv++;
}
static void land_quad(int kind, int a, int b, int c, int d) {
    int *n = &g_land_ni[kind]; if (*n + 6 > LAND_I) return;
    unsigned short *i = &g_land_i[kind][*n]; *n += 6;
    i[0] = (unsigned short)a; i[1] = (unsigned short)b; i[2] = (unsigned short)c; i[3] = (unsigned short)a; i[4] = (unsigned short)c; i[5] = (unsigned short)d;
}
/* a rectangle laid over the ground, cut where the ground can bend. step: 4 = everywhere it can */
static void land_drape(int kind, float x0, float z0, float x1, float z1, float up, float a, float step, float ox, float oz) {
    if (x1 < x0) { float t = x0; x0 = x1; x1 = t; }
    if (z1 < z0) { float t = z0; z0 = z1; z1 = t; }
    float xs[64], zs[64]; int nx = 0, nz = 0;
    xs[nx++] = x0; for (float x = (floorf((x0 + 0.05f) / step) + 1) * step; x < x1 - 0.05f && nx < 62; x += step) xs[nx++] = x;
    zs[nz++] = z0; for (float z = (floorf((z0 + 0.05f) / step) + 1) * step; z < z1 - 0.05f && nz < 62; z += step) zs[nz++] = z;
    xs[nx++] = x1; zs[nz++] = z1;
    int first = g_land_nv;
    if (g_land_nv + nx * nz > LAND_V) return;
    for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) land_vert(kind, xs[i], zs[j], up, a, ox, oz);
    for (int j = 0; j + 1 < nz; j++) for (int i = 0; i + 1 < nx; i++) land_quad(kind, first + j * nx + i, first + (j + 1) * nx + i, first + (j + 1) * nx + i + 1, first + j * nx + i + 1);
}
static void land_in_frame(int kind, const BigoFrame *f, float u0, float u1, float v0, float v1, float up, float a, float ox, float oz) {
    float x[2], z[2]; bigo_frame_at(f, u0, v0, &x[0], &z[0]); bigo_frame_at(f, u1, v1, &x[1], &z[1]);
    land_drape(kind, x[0], z[0], x[1], z[1], up, a, 4.0f, ox, oz);
}
static float land_deal(int bx, int bz, int k) { return prop_deal((unsigned)bx * 73856093u ^ (unsigned)bz * 19349663u, k); }

static void land_paint(int bx, int bz, float ox, float oz, int fine) {
    #define STRIPE(X0, Z0, X1, Z1, A) land_drape(LAND_PAINT, X0, Z0, X1, Z1, 0.07f, A, fine ? 4.0f : 16.0f, ox, oz)
    for (int axis = 0; axis < 2; axis++) {      /* the streets this tile has along its two near sides: kerb lines, a broken middle, a crossing here and there */
        if (axis && bigo_highway(&g_bigo_city, bx)) {        /* the highway: two lanes each way, on under the bridges */
            float a0 = bigo_highway_bridge(&g_bigo_city, bx, bz) ? 0.0f : 15.0f, a1 = bigo_highway_bridge(&g_bigo_city, bx, bz + 1) ? 208.0f : 193.0f;
            #define LANE(C0, C1, A0, A1, A) STRIPE(ox + (C0), oz + (A0), ox + (C1), oz + (A1), A)
            LANE(-0.9f, -0.35f, a0, a1, 0.62f); LANE(0.35f, 0.9f, a0, a1, 0.62f); LANE(-11.0f, -10.5f, a0, a1, 0.62f); LANE(10.5f, 11.0f, a0, a1, 0.62f);
            for (float a = a0 + 4.0f; a < a1 - 9.0f; a += 18.0f) for (int s = -1; s <= 1; s += 2) LANE((float)s * 5.7f - 0.3f, (float)s * 5.7f + 0.3f, a, a + 9.0f, 0.62f);
            #undef LANE
            continue;
        }
        #define ALONG(A0, C0, A1, C1, A) do { if (axis) STRIPE(ox + (C0), oz + (A0), ox + (C1), oz + (A1), A); else STRIPE(ox + (A0), oz + (C0), ox + (A1), oz + (C1), A); } while (0)
        ALONG(14.0f, -12.6f, 194.0f, -12.1f, 0.40f); ALONG(14.0f, 12.1f, 194.0f, 12.6f, 0.40f);
        for (float a = 27.0f; a < 180.0f; a += 14.0f) ALONG(a, -0.3f, a + 6.0f, 0.3f, 0.55f);
        if (fine) for (int e = 0; e < 2; e++) if (land_deal(bx, bz, 40 + axis * 2 + e) < 0.6f) for (float c = -11.0f; c < 10.0f; c += 3.4f) ALONG(e ? 185.0f : 17.0f, c, e ? 191.0f : 23.0f, c + 1.7f, 0.55f);
        #undef ALONG
    }
    if (!fine) return;
    g_land_bent = 0;
    int plan = bigo_block_plan_of(&g_bigo_city, bx, bz);
    if (plan == BIGO_PLAN_LOTS && bigo_city_district_of(&g_bigo_city, bx, bz) == BIGO_DISTRICT_PARK) {       /* a great empty car park */
        float x0 = ox + 14.0f, x1 = ox + 194.0f, z0 = oz + 14.0f, z1 = oz + 194.0f;
        for (float z = z0 + 10.0f; z < z1 - 8.0f; z += 11.0f) { STRIPE(x0 + 8.0f, z, x0 + 30.0f, z + 0.5f, 0.42f); STRIPE(x1 - 30.0f, z, x1 - 8.0f, z + 0.5f, 0.42f); }
        STRIPE(x0 + 30.0f, z0 + 10.0f, x0 + 30.5f, z1 - 8.0f, 0.42f); STRIPE(x1 - 30.5f, z0 + 10.0f, x1 - 30.0f, z1 - 8.0f, 0.42f);
    }
    BigoStrip s;
    if (bigo_block_strip(&g_bigo_city, bx, bz, &s)) {
        #define LINE(U0, U1, V0, V1) land_in_frame(LAND_PAINT, &s.at, U0, U1, V0, V1, 0.07f, 0.62f, ox, oz)
        for (int i = 0; i < s.bays; i++) { float u = s.bay[i].u, v = s.bay[i].v; LINE(u - 4.4f, u - 4.1f, v - 7.0f, v + 7.0f); if (i + 1 == s.bays || fabsf(s.bay[i + 1].u - u) > 9.0f || s.bay[i + 1].v != v) LINE(u + 4.1f, u + 4.4f, v - 7.0f, v + 7.0f); }
        if (s.plan == BIGO_PLAN_PETROL) for (int i = 0; i < 9; i++) LINE(s.cu - s.cw * 0.5f + 7.0f * (float)i, s.cu - s.cw * 0.5f + 7.0f * (float)i + 3.5f, s.cv - 0.5f, s.cv + 0.5f);
        else for (int i = 0; i < 9; i++) LINE(-14.0f + 3.6f * (float)i, -12.2f + 3.6f * (float)i, 86.0f, 93.0f);        /* across to the door */
        #undef LINE
    }
    #undef STRIPE
}
/* the street over the highway: its asphalt, its kerbs, its pavements, the line down the middle */
static void land_bridge(int bx, int bz, float ox, float oz) {
    float y; if (!bigo_highway_deck(&g_bigo_city, ox, oz, &y) || !bigo_highway_bridge(&g_bigo_city, bx, bz)) return;
    const float X = 16.4f; g_land_on = 1; g_land_on_y = y;
    land_drape(LAND_ROAD, ox - X, oz - 14.0f, ox + X, oz + 14.0f, 0.06f, 1, 16.0f, ox, oz);
    for (int s = -1; s <= 1; s += 2) {
        float a = (float)s * 14.0f, b = (float)s * 14.7f, d = (float)s * 18.8f;
        land_drape(LAND_KERB, ox - X, oz + a, ox + X, oz + b, 0.08f, 1, 16.0f, ox, oz); land_drape(LAND_PAVE, ox - X, oz + b, ox + X, oz + d, 0.07f, 1, 16.0f, ox, oz);
        land_drape(LAND_PAINT, ox - X, oz + (float)s * 12.1f, ox + X, oz + (float)s * 12.6f, 0.13f, 0.40f, 16.0f, ox, oz);
    }
    for (int k = -1; k <= 1; k++) land_drape(LAND_PAINT, ox + (float)k * 11.0f - 3.0f, oz - 0.3f, ox + (float)k * 11.0f + 3.0f, oz + 0.3f, 0.13f, 0.55f, 16.0f, ox, oz);
    g_land_on = 0;
}
static void land_yards(int bx, int bz, float ox, float oz) {
    BigoHouse q[BIGO_HOUSES_MAX]; int n = bigo_block_houses(&g_bigo_city, bx, bz, q);
    for (int i = 0; i < n; i++) {
        const BigoHouse *h = &q[i];
        land_in_frame(LAND_PATH, &h->at, h->door - 2.2f, h->door + 2.2f, h->edge - 0.5f, h->v, 0.05f, 1, ox, oz);                                                  /* to the door */
        if (h->porch) { float pw = h->w * 0.31f, pu = h->door + (h->u - h->door) * 0.5f; land_in_frame(LAND_PATH, &h->at, pu - pw, pu + pw, h->v - 6.8f, h->v, 0.06f, 1, ox, oz); }
        land_in_frame(LAND_PATH, &h->at, h->gu - 5.2f, h->gu + 5.2f, h->edge_g - 8.0f, h->garage ? h->gv : h->v + 12.0f, 0.05f, 1, ox, oz);                          /* the driveway */
    }
    if (n) { float a = q[0].lot_d, o = -q[0].lot_w * 0.5f; land_in_frame(LAND_LANE, &q[0].at, o - 8.0f, o + 172.0f, a, a + 10.0f, 0.05f, 1, ox, oz); }        /* the alley between the yards */
}

static void land_build(LandTile *t, int bx, int bz, int fine) {
    const float P = (float)g_bigo_city.pitch, ox = (float)bx * P, oz = (float)bz * P;
    float s[80]; int n = 0, plan = bigo_block_plan_of(&g_bigo_city, bx, bz), d = bigo_city_district_of(&g_bigo_city, bx, bz);
    int yard = plan == BIGO_PLAN_HOUSES ? LAND_GRASS : plan != BIGO_PLAN_LOTS || d == BIGO_DISTRICT_PARK ? LAND_YARD : LAND_PAVE;
    static const float edge[14] = { 0, 12.0f, 13.3f, 14.0f, 14.7f, 22.0f, 186.0f, 193.3f, 194.0f, 194.7f, 196.0f, 208.0f, 1e9f, 1e9f };
    int e = 0; float step = fine ? 4.0f : 16.0f;
    for (float a = 0; a <= P; a += step) { while (edge[e] < a - 0.01f) { if (fabsf(edge[e] - a) > 0.3f || 1) s[n++] = edge[e]; e++; } if (edge[e] < a + 0.01f) e++; s[n++] = a; }
    g_land_nv = 0; memset(g_land_ni, 0, sizeof g_land_ni); g_land_bent = 1;
    static int seen[LAND_KINDS][80 * 80]; memset(seen, 0xFF, sizeof seen);
    for (int j = 0; j + 1 < n; j++) for (int i = 0; i + 1 < n; i++) {
        float mx = (s[i] + s[i + 1]) * 0.5f, mz = (s[j] + s[j + 1]) * 0.5f, ex = mx < P * 0.5f ? mx : P - mx, ez = mz < P * 0.5f ? mz : P - mz, in = ex < ez ? ex : ez;   /* how far in from the middle of the nearer street */
        int kind = in < 13.3f ? LAND_ROAD : in < 14.0f ? LAND_GUTTER : in < 14.7f ? LAND_KERB : in < 22.0f ? LAND_PAVE : yard;
        if (in < 14.0f && ex < 14.0f && ez < 14.0f) kind = LAND_ROAD;                    /* no gutter across a crossing */
        if (ex < 16.0f && bigo_highway_sunk(&g_bigo_city, mx < P * 0.5f ? bx : bx + 1, bz, mz) > 0.8f) kind = ex < 12.0f ? LAND_ROAD : LAND_BANK;       /* the highway: its floor, its walls */
        else
        if (in >= 14.7f && kind != LAND_ROAD) {
            float y0 = land_y(ox + s[i], oz + s[j]), y1 = land_y(ox + s[i + 1], oz + s[j]), y2 = land_y(ox + s[i], oz + s[j + 1]), y3 = land_y(ox + s[i + 1], oz + s[j + 1]);
            float gx = fmaxf(fabsf(y1 - y0), fabsf(y3 - y2)) / (s[i + 1] - s[i]), gz = fmaxf(fabsf(y2 - y0), fabsf(y3 - y1)) / (s[j + 1] - s[j]);
            if (gx * gx + gz * gz > (kind == LAND_GRASS ? 1.0f : 0.36f)) kind = LAND_BANK;      /* too steep to be a pavement: somebody cast it */
        }
        int c[4]; static const int di[4] = { 0, 0, 1, 1 }, dj[4] = { 0, 1, 1, 0 };
        for (int k = 0; k < 4; k++) { int *at = &seen[kind][(j + dj[k]) * 80 + i + di[k]]; if (*at < 0) *at = land_vert(kind, ox + s[i + di[k]], oz + s[j + dj[k]], 0, 1, ox, oz); c[k] = *at; }
        land_quad(kind, c[0], c[1], c[2], c[3]);
    }
    land_paint(bx, bz, ox, oz, fine); g_land_bent = 0;
    land_bridge(bx, bz, ox, oz);
    if (fine) land_yards(bx, bz, ox, oz);
    int ni = 0; for (int k = 0; k < LAND_KINDS; k++) ni += g_land_ni[k];
    free(t->v); free(t->m); free(t->i); memset(t, 0, sizeof *t);
    t->v = malloc((size_t)g_land_nv * sizeof *t->v); t->m = malloc((size_t)g_land_nv * sizeof *t->m); t->i = malloc((size_t)ni * sizeof *t->i);
    if (!t->v || !t->m || !t->i) { free(t->v); free(t->m); free(t->i); memset(t, 0, sizeof *t); return; }
    memcpy(t->v, g_land_v, (size_t)g_land_nv * sizeof *t->v); memcpy(t->m, g_land_m, (size_t)g_land_nv * sizeof *t->m);
    for (int k = 0, at = 0; k < LAND_KINDS; k++) { t->at[k] = at; memcpy(t->i + at, g_land_i[k], (size_t)g_land_ni[k] * sizeof *t->i); at += g_land_ni[k]; t->at[k + 1] = at; }
    t->nv = g_land_nv; t->seed = g_bigo_city.seed; t->bx = bx; t->bz = bz; t->fine = fine; t->ok = 1; t->lit[0] = -1;
}
static void land_light(LandTile *t, const float lit[6]) {
    float off = 0; for (int i = 0; i < 6; i++) off += fabsf(t->lit[i] - lit[i]);
    if (t->lit[0] >= 0 && off < 0.02f) return;
    memcpy(t->lit, lit, sizeof t->lit);
    for (int i = 0; i < t->nv; i++) {
        const LandMore *m = &t->m[i]; float k = m->k * (1.0f + ((float)m->nx * lit[3] + (float)m->nz * lit[5]) * (1.0f / 110.0f));
        k = k < 0.55f ? 0.55f : k > 1.35f ? 1.35f : k;
        t->v[i].c[0] = prop_u8(lit[0] * LAND_LOOK[m->kind].r * k); t->v[i].c[1] = prop_u8(lit[1] * LAND_LOOK[m->kind].g * k); t->v[i].c[2] = prop_u8(lit[2] * LAND_LOOK[m->kind].b * k); t->v[i].c[3] = m->a;
    }
}

/* 1 = it was drawn. After it draw_terrain has nothing to do */
static int city_land_draw(const RetroLightingState *lighting) {
    if (phys_scene_id != SCENE_CUSTOM_LEVEL || !g_bigo_city.built || !g_custom_level_terrain_on || !city_here()) return 0;
    if (g_city_look_ready != 1) return 1;
    float mv[16]; glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    const float cam[3] = { -(mv[0] * mv[12] + mv[1] * mv[13] + mv[2] * mv[14]), -(mv[4] * mv[12] + mv[5] * mv[13] + mv[6] * mv[14]), -(mv[8] * mv[12] + mv[9] * mv[13] + mv[10] * mv[14]) };
    const float ahead[3] = { -mv[2], -mv[6], -mv[10] }, P = (float)g_bigo_city.pitch;
    CityLookLight L; L.l = lighting; city_look_light(&L);
    const float lit[6] = { L.lit[0][0], L.lit[0][1], L.lit[0][2], lighting->sun_dir_x, 0.0f, lighting->sun_dir_z };
    int hx = (int)floorf(cam[0] / P), hz = (int)floorf(cam[2] / P), made = 0;
    static LandTile *near_[64]; int n = 0;
    for (int pass = 0; pass < 2; pass++) for (int j = 0; j < 7; j++) for (int i = 0; i < 7; i++) {
        int bx = g_bigo_city.cbx - 3 + i, bz = g_bigo_city.cbz - 3 + j, fine = abs(bx - hx) <= 1 && abs(bz - hz) <= 1;
        if ((pass == 0) != fine) continue;                 /* the ones round you first */
        LandTile *t = &g_land[bx & 7][bz & 7];
        int right = t->ok && t->seed == g_bigo_city.seed && t->bx == bx && t->bz == bz;
        if (!right || (t->fine != fine && made < 1)) { land_build(t, bx, bz, fine); made++; }       /* a missing one now, a change of detail one a frame */
        if (!t->ok) continue;
        float cx = ((float)bx + 0.5f) * P - cam[0], cz = ((float)bz + 0.5f) * P - cam[2], cy = 30.0f - cam[1];
        if (cx * ahead[0] + cy * ahead[1] + cz * ahead[2] < -170.0f) continue;                       /* behind you */
        land_light(t, lit); near_[n++] = t;
    }
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_POLYGON_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    static const struct { int a, b; } batch[] = { { LAND_ROAD, LAND_YARD }, { LAND_PAVE, LAND_KERB }, { LAND_GRASS, LAND_GRASS }, { LAND_BANK, LAND_BANK }, { LAND_LANE, LAND_LANE }, { LAND_PATH, LAND_PATH }, { LAND_PAINT, LAND_PAINT } };
    for (int b = 0; b < 7; b++) {
        if (b == 4) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.5f, -3.0f); }
        if (b == 6) { glPolygonOffset(-2.0f, -4.0f); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
        glBindTexture(GL_TEXTURE_2D, land_texture(batch[b].a));
        for (int k = 0; k < n; k++) {
            const LandTile *t = near_[k]; int from = t->at[batch[b].a], count = t->at[batch[b].b + 1] - from;
            if (!count) continue;
            glVertexPointer(3, GL_FLOAT, sizeof(LandVert), &t->v[0].x); glTexCoordPointer(2, GL_FLOAT, sizeof(LandVert), &t->v[0].u); glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(LandVert), t->v[0].c);
            glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, t->i + from);
        }
    }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    glBindTexture(GL_TEXTURE_2D, 0);
    glPopAttrib();
    return 1;
}
#endif
