/* city_land.h -- the ground of BIG_O's city, drawn: streets, kerbs and pavements, lawns, car parks, banks, driveways and the paint on it.
 *
 * Founder 2026-12-24, with a painting: houses up a hill and a road that climbs to them. The ground is a height every four units
 * (packages/world/bigo_ground.c; physics.h stands on the same numbers). One tile is what lies between a crossing and the next ones; it is
 * made once, when it comes into the window: fine (every height there is, and everything that lies on it) for the nine round you, coarse
 * further off. Its light is worked out again when the light has changed. Plain arrays, one call a texture, which is what gl4es likes. */
#ifndef CITY_LAND_H
#define CITY_LAND_H
#include "../../../packages/world/bigo_ground.h"
#include "../../../packages/world/bigo_water.h"
#include "../../../packages/world/bigo_isles.h"
#include "../../../packages/world/bigo_campus.h"
int isle_tint_pm(int, int, int);

enum { LAND_ROAD, LAND_GUTTER, LAND_YARD, LAND_PAVE, LAND_KERB, LAND_GRASS, LAND_BANK, LAND_SAND, LAND_ROCK, LAND_LANE, LAND_PATH, LAND_TURF, LAND_SCREE, LAND_TRAIL, LAND_PAINT, LAND_YELLOW, LAND_KINDS };      /* the last seven lie on the others; from TURF on they fade into them */
typedef struct { float x, y, z, u, v; unsigned char c[4]; } LandVert;
typedef struct { float k; signed char nx, nz; unsigned char kind, a, isle; } LandMore;              /* its own shade, which way it leans; isle: 1 + an island's kind and what lies there, 0 it is the city's */
typedef struct { unsigned key; int bx, bz, fine, ok, nv; LandVert *v; LandMore *m; unsigned short *i; int at[LAND_KINDS + 1]; float lit[6]; } LandTile;
static LandTile g_land[8][8];

#define LAND_V 52000
#define LAND_I 90000
static LandVert g_land_v[LAND_V]; static LandMore g_land_m[LAND_V];
static unsigned short g_land_i[LAND_KINDS][LAND_I]; static int g_land_nv, g_land_ni[LAND_KINDS];

static const struct { float per, r, g, b; } LAND_LOOK[LAND_KINDS] = {
    [LAND_ROAD] = { 1.0f / 20.0f, 0.95f, 0.95f, 0.96f }, [LAND_GUTTER] = { 1.0f / 20.0f, 0.70f, 0.70f, 0.72f }, [LAND_YARD] = { 1.0f / 20.0f, 0.94f, 0.94f, 0.95f }, [LAND_LANE] = { 1.0f / 20.0f, 0.92f, 0.92f, 0.94f },
    [LAND_PAVE] = { 1.0f / 18.0f, 0.93f, 0.92f, 0.90f }, [LAND_KERB] = { 1.0f / 18.0f, 1.16f, 1.14f, 1.08f }, [LAND_PATH] = { 1.0f / 18.0f, 1.00f, 0.98f, 0.94f },
    [LAND_GRASS] = { 1.0f / 46.0f, 1.02f, 1.02f, 1.00f }, [LAND_BANK] = { 1.0f / 16.0f, 0.86f, 0.85f, 0.83f }, [LAND_SAND] = { 1.0f / 34.0f, 0.93f, 0.83f, 0.63f }, [LAND_ROCK] = { 1.0f / 40.0f, 1.0f, 1.0f, 1.0f }, [LAND_TURF] = { 1.0f / 46.0f, 1.02f, 1.02f, 1.00f }, [LAND_SCREE] = { 1.0f / 40.0f, 1.0f, 1.0f, 1.0f }, [LAND_TRAIL] = { 1.0f / 34.0f, 0.80f, 0.69f, 0.50f }, [LAND_PAINT] = { 1.0f / 9.0f, 1.22f, 1.20f, 1.10f }, [LAND_YELLOW] = { 1.0f / 9.0f, 1.24f, 0.92f, 0.34f },
};
int bigo_kind_lawn(int); int bigo_kind_tint_pm(int, int, int);
/* what this kind of city makes of the colour of a thing: PARENA's bigo-kind-tint-pm */
static float land_tint(int kind, int ch) {
    int what = kind == LAND_GRASS ? 0 : kind == LAND_ROAD || kind == LAND_GUTTER || kind == LAND_YARD || kind == LAND_LANE ? 1 : kind == LAND_PAVE || kind == LAND_KERB || kind == LAND_PATH ? 2 : kind == LAND_BANK ? 4 : -1;
    return what < 0 ? 1.0f : (float)bigo_kind_tint_pm(g_bigo_city.kind, what, ch) * 0.001f;
}
/* bare rock: beds of it one on the other, cracked across */
static ProcTexture g_land_rock_tex; static int g_land_rock_ready;
static float land_rock_noise(float x, float y, int n) { int i = (int)floorf(x), j = (int)floorf(y); float u = x - (float)i, v = y - (float)j, q[4]; for (int k = 0; k < 4; k++) { unsigned h = (unsigned)((((i + (k & 1)) % n) + n) % n) * 73856093u ^ (unsigned)((((j + (k >> 1)) % n) + n) % n) * 19349663u ^ (unsigned)n * 83492791u; h ^= h >> 13; h *= 2654435761u; h ^= h >> 15; q[k] = (float)(h & 0xFFFFu) / 65535.0f; } u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); float a = q[0] + (q[1] - q[0]) * u, b = q[2] + (q[3] - q[2]) * u; return a + (b - a) * v; }
static GLuint land_rock(void) {
    enum { W = 256 }; if (g_land_rock_ready) return g_land_rock_ready > 0 ? g_land_rock_tex.tex_id : 0; g_land_rock_ready = -1; if (!proc_tex_create(&g_land_rock_tex, W, W)) return 0;
    for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) {
        float u = (float)x / W, v = (float)y / W, big = land_rock_noise(u * 4, v * 4, 4), mid = land_rock_noise(u * 11, v * 11, 11), fine = land_rock_noise(u * 47, v * 47, 47), warp = 0.06f * (mid - 0.5f) + 0.05f * (big - 0.5f);
        float bed = fabsf(land_rock_noise((u + warp) * 7, (v + warp * 1.7f) * 7, 7) - 0.5f), crack = fabsf(land_rock_noise((u - warp * 1.3f) * 13, (v + warp) * 13, 13) - 0.5f); bed = bed < 0.035f ? 1.0f - bed / 0.035f : 0; crack = crack < 0.022f ? 1.0f - crack / 0.022f : 0;
        float k = 0.60f + 0.26f * (big - 0.5f) + 0.22f * (mid - 0.5f) + 0.20f * (fine - 0.5f) - 0.26f * bed - 0.16f * crack; unsigned char *q = &g_land_rock_tex.pixels[(y * W + x) * 4]; k = k < 0.1f ? 0.1f : k > 1 ? 1 : k;
        q[0] = (unsigned char)(k * 255.0f); q[1] = (unsigned char)(k * 250.0f); q[2] = (unsigned char)(k * 240.0f); q[3] = 255;
    }
    proc_tex_upload(&g_land_rock_tex); free(g_land_rock_tex.pixels); g_land_rock_tex.pixels = NULL; g_land_rock_ready = 1; return g_land_rock_tex.tex_id;
}
static GLuint land_texture(int kind) {
    if (kind == LAND_TURF) kind = LAND_GRASS; if (kind == LAND_ROCK || kind == LAND_SCREE) { GLuint t = land_rock(); return t ? t : g_city_concrete_tex.tex_id; }
    if (kind == LAND_TRAIL) return g_city_yard_tex[3].tex_id;
    if (kind == LAND_SAND || (kind == LAND_GRASS && bigo_kind_lawn(g_bigo_city.kind))) return g_city_yard_tex[3].tex_id;      /* nothing grows here */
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
static int g_land_isle;      /* what is being laid is on an island: LandMore.isle */
static int g_land_bent;      /* what is being laid belongs to the street, or is the land itself: it bends with the street */
static int land_vert(int kind, float x, float z, float up, float a, float ox, float oz) {
    if (g_land_nv >= LAND_V) return 0;
    if (g_land_bent) bigo_street_bend_to(&g_bigo_city, &x, &z);
    LandVert *v = &g_land_v[g_land_nv]; LandMore *m = &g_land_m[g_land_nv]; float per = LAND_LOOK[kind].per;
    v->x = x; v->y = (g_land_on ? g_land_on_y : land_y(x, z)) + up; v->z = z; v->u = x * per - floorf(ox * per); v->v = z * per - floorf(oz * per);
    float dx = land_y(x + 2, z) - land_y(x - 2, z), dz = land_y(x, z + 2) - land_y(x, z - 2); if (g_land_on) dx = dz = 0; float l = 1.0f / sqrtf(dx * dx + dz * dz + 16.0f);
    m->nx = (signed char)(-dx * l * 120.0f); m->nz = (signed char)(-dz * l * 120.0f);
    m->k = kind >= LAND_PAINT ? 1.0f : 0.80f + 0.24f * land_noise(x, z, 47.0f) + 0.16f * land_noise(x, z, 13.0f); m->kind = (unsigned char)kind; m->a = (unsigned char)(a * 255.0f); m->isle = (unsigned char)g_land_isle;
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

static int g_land_shore;      /* the block is the shore: its street along z goes on, and none along x */
/* how far apart its posts are. GEOMETRY: SIMPLE has one grade, wherever you are, so nothing changes as you come
 * nearer (13: a block is sixteen of them; on an island 8). It is within a hand of the real ground but on the steepest corners */
static float land_step(int fine, float far_) { return GEOMETRY_SIMPLE ? (far_ < 10.0f ? 8.0f : 13.0f) : fine ? 4.0f : far_; }
static void land_paint(int bx, int bz, float ox, float oz, int fine) {
    const BigoCity *c = &g_bigo_city; const float P = (float)c->pitch;
    #define STRIPE(X0, Z0, X1, Z1, A) land_drape(LAND_PAINT, X0, Z0, X1, Z1, 0.07f, A, land_step(fine, 16.0f), ox, oz)
    for (int axis = g_land_shore; axis < 2; axis++) {      /* the streets this tile has along its two near sides: kerb lines, the middle, a crossing here and there */
        float h = bigo_street_half(c, axis, axis ? bx : bz), h0 = bigo_street_half(c, !axis, axis ? bz : bx), h1 = bigo_street_half(c, !axis, (axis ? bz : bx) + 1); int tier = bigo_campus_mall(c, axis, bx, bz) ? 0 : bigo_street_tier(c, axis, axis ? bx : bz);
        if (axis && bigo_canal(c) && bigo_highway(c, bx)) continue;
        if (axis && bigo_highway(c, bx)) {        /* the highway: two lanes each way, on under the bridges */
            float a0 = bigo_highway_bridge(c, bx, bz) ? 0.0f : h0 + 1.0f, a1 = bigo_highway_bridge(c, bx, bz + 1) ? P : P - h1 - 1.0f;
            #define LANE(C0, C1, A0, A1, A) STRIPE(ox + (C0), oz + (A0), ox + (C1), oz + (A1), A)
            LANE(-0.9f, -0.35f, a0, a1, 0.62f); LANE(0.35f, 0.9f, a0, a1, 0.62f); LANE(-11.0f, -10.5f, a0, a1, 0.62f); LANE(10.5f, 11.0f, a0, a1, 0.62f);
            for (float a = a0 + 4.0f; a < a1 - 9.0f; a += 18.0f) for (int s = -1; s <= 1; s += 2) LANE((float)s * 5.7f - 0.3f, (float)s * 5.7f + 0.3f, a, a + 9.0f, 0.62f);
            #undef LANE
            continue;
        }
        if (tier == 0) continue;
        #define ON(K, A0, C0, A1, C1, A) do { if (axis) land_drape(K, ox + (C0), oz + (A0), ox + (C1), oz + (A1), 0.07f, A, land_step(fine, 16.0f), ox, oz); else land_drape(K, ox + (A0), oz + (C0), ox + (A1), oz + (C1), 0.07f, A, land_step(fine, 16.0f), ox, oz); } while (0)
        #define ALONG(A0, C0, A1, C1, A) ON(LAND_PAINT, A0, C0, A1, C1, A)
        if (tier >= 2) { ALONG(h0, -h + 1.4f, P - h1, -h + 1.9f, 0.40f); ALONG(h0, h - 1.9f, P - h1, h - 1.4f, 0.40f); }
        if (tier == 2) for (float a = h0 + 13.0f; a < P - h1 - 14.0f; a += 14.0f) ALONG(a, -0.3f, a + 6.0f, 0.3f, 0.55f);
        if (tier >= 3) {       /* two lanes each way; down the middle two yellow lines, and between a boulevard's an island */
            float in = tier == 4 ? 1.9f : 0.35f, lane = (in + h - 1.9f) * 0.5f;
            for (int s = -1; s <= 1; s += 2) {
                ON(LAND_YELLOW, h0 + 4.0f, (float)s * (in + 0.45f) - 0.22f, P - h1 - 4.0f, (float)s * (in + 0.45f) + 0.22f, 0.70f);
                for (float a = h0 + 13.0f; a < P - h1 - 14.0f; a += 16.0f) ALONG(a, (float)s * lane - 0.25f, a + 6.5f, (float)s * lane + 0.25f, 0.50f);
            }
            if (tier == 4) ON(LAND_PATH, h0 + 10.0f, -1.7f, P - h1 - 10.0f, 1.7f, 1.0f);
        }
        if (fine) for (int e = 0; e < 2; e++) if (land_deal(bx, bz, 40 + axis * 2 + e) < (tier >= 3 ? 0.9f : tier == 1 ? 0.25f : 0.6f)) for (float q = -h + 3.0f; q < h - 4.0f + 0.1f; q += 3.4f) ALONG(e ? P - h1 - 9.0f : h0 + 3.0f, q, e ? P - h1 - 3.0f : h0 + 9.0f, q + 1.7f, 0.55f);
        #undef ALONG
        #undef ON
    }
    if (!fine || g_land_shore) return;
    g_land_bent = 0;
    int plan = bigo_block_plan_of(&g_bigo_city, bx, bz);
    if (plan == BIGO_PLAN_LOTS && bigo_city_district_of(&g_bigo_city, bx, bz) == BIGO_DISTRICT_PARK) {       /* a great empty car park */
        float r[4]; bigo_block_rect(c, bx, bz, 0, r); float x0 = r[0], x1 = r[2], z0 = r[1], z1 = r[3];
        for (float z = z0 + 10.0f; z < z1 - 8.0f; z += 11.0f) { STRIPE(x0 + 8.0f, z, x0 + 30.0f, z + 0.5f, 0.42f); STRIPE(x1 - 30.0f, z, x1 - 8.0f, z + 0.5f, 0.42f); }
        STRIPE(x0 + 30.0f, z0 + 10.0f, x0 + 30.5f, z1 - 8.0f, 0.42f); STRIPE(x1 - 30.5f, z0 + 10.0f, x1 - 30.0f, z1 - 8.0f, 0.42f);
    }
    BigoStrip s;
    if (bigo_block_strip(&g_bigo_city, bx, bz, &s)) {
        #define LINE(U0, U1, V0, V1) land_in_frame(LAND_PAINT, &s.at, U0, U1, V0, V1, 0.07f, 0.62f, ox, oz)
        for (int i = 0; i < s.bays; i++) { float u = s.bay[i].u, v = s.bay[i].v; LINE(u - 4.4f, u - 4.1f, v - 7.0f, v + 7.0f); if (i + 1 == s.bays || fabsf(s.bay[i + 1].u - u) > 9.0f || s.bay[i + 1].v != v) LINE(u + 4.1f, u + 4.4f, v - 7.0f, v + 7.0f); }
        if (s.plan == BIGO_PLAN_PETROL) for (int i = 0; i < 9; i++) LINE(s.cu - s.cw * 0.5f + 7.0f * (float)i, s.cu - s.cw * 0.5f + 7.0f * (float)i + 3.5f, s.cv - 0.5f, s.cv + 0.5f);
        else if (s.plan == BIGO_PLAN_MARKET) for (int i = 0; i < 9; i++) LINE(-14.0f + 3.6f * (float)i, -12.2f + 3.6f * (float)i, 86.0f * s.kv, 93.0f * s.kv);        /* across to the door */
        #undef LINE
    }
    #undef STRIPE
}
/* the street over the highway: its asphalt, its kerbs, its pavements, the line down the middle */
static void land_bridge(int bx, int bz, float ox, float oz) {
    float y; if (!bigo_highway_deck(&g_bigo_city, ox, oz, &y) || !bigo_highway_bridge(&g_bigo_city, bx, bz)) return;
    const float X = 16.4f, h = bigo_street_half(&g_bigo_city, 0, bz); g_land_on = 1; g_land_on_y = y;
    land_drape(LAND_ROAD, ox - X, oz - h, ox + X, oz + h, 0.06f, 1, 16.0f, ox, oz);
    for (int s = -1; s <= 1; s += 2) {
        float a = (float)s * h, b = (float)s * (h + 0.7f), d = (float)s * (h + 4.8f);
        land_drape(LAND_KERB, ox - X, oz + a, ox + X, oz + b, 0.08f, 1, 16.0f, ox, oz); land_drape(LAND_PAVE, ox - X, oz + b, ox + X, oz + d, 0.07f, 1, 16.0f, ox, oz);
        land_drape(LAND_PAINT, ox - X, oz + (float)s * (h - 1.9f), ox + X, oz + (float)s * (h - 1.4f), 0.13f, 0.40f, 16.0f, ox, oz);
    }
    for (int k = -1; k <= 1; k++) land_drape(LAND_PAINT, ox + (float)k * 11.0f - 3.0f, oz - 0.3f, ox + (float)k * 11.0f + 3.0f, oz + 0.3f, 0.13f, 0.55f, 16.0f, ox, oz);
    g_land_on = 0;
}
static void land_office(int bx, int bz, float ox, float oz) {      /* a lawn, a way across it to the door, a forecourt, and the car park beside */
    BigoOffice o; if (!bigo_block_office(&g_bigo_city, bx, bz, &o)) return;
    float c = o.cu, r = c + OFFICE_W * 0.5f + 1.0f, e = o.su * 0.5f; int n = bigo_office_bays(&o);
    land_in_frame(LAND_LANE, &o.at, r, e - 1.0f, -8.0f, o.sv - 10.0f, 0.04f, 1, ox, oz);
    land_in_frame(LAND_PATH, &o.at, c - 5.0f, c + 5.0f, -1.0f, o.v0, 0.05f, 1, ox, oz); land_in_frame(LAND_PATH, &o.at, c - 19.0f, c + 19.0f, o.v0 - 10.0f, o.v0, 0.05f, 1, ox, oz);
    for (int k = 0; k <= n; k++) { float u, v; bigo_office_bay(&o, k < n ? k : n - 1, &u, &v); if (k == n) v += 9.0f; land_in_frame(LAND_PAINT, &o.at, u - 7.5f, u + 7.5f, v - 4.65f, v - 4.35f, 0.08f, 0.62f, ox, oz); }
}
static void land_yards(int bx, int bz, float ox, float oz) {
    BigoHouse q[BIGO_HOUSES_MAX]; int n = bigo_block_houses(&g_bigo_city, bx, bz, q);
    for (int i = 0; i < n; i++) {
        const BigoHouse *h = &q[i];
        land_in_frame(LAND_PATH, &h->at, h->door - 2.2f, h->door + 2.2f, h->edge - 0.5f, h->v, 0.05f, 1, ox, oz);                                                  /* to the door */
        if (h->porch) { float pw = h->w * 0.31f, pu = h->door + (h->u - h->door) * 0.5f; land_in_frame(LAND_PATH, &h->at, pu - pw, pu + pw, h->v - 6.8f, h->v, 0.06f, 1, ox, oz); }
        if (!h->walked) land_in_frame(LAND_PATH, &h->at, h->gu - h->gw * 0.4f, h->gu + h->gw * 0.4f, h->edge_g - h->kerb, h->garage ? h->gv : h->v + 12.0f, 0.05f, 1, ox, oz);                          /* the driveway */
    }
    if (n) { float a = q[0].lot_d, o = -q[0].lot_w * 0.5f; land_in_frame(LAND_LANE, &q[0].at, o - 5.0f, o + q[0].lot_w * (float)(n / 2) + 5.0f, a, a + 10.0f, 0.05f, 1, ox, oz); }        /* the alley between the yards */
}

/* where one side of a tile changes from one thing to the next, and everywhere the ground can bend. h, w: the half width and the pavement of the street at either end */
static int land_cuts(float *s, float P, float step, float h0, float w0, float h1, float w1) {
    const float edge[14] = { 0, h0 - 2.0f, h0 - 0.7f, h0, h0 + 0.7f, h0 + w0, P - h1 - w1, P - h1 - 0.7f, P - h1, P - h1 + 0.7f, P - h1 + 2.0f, P, 1e9f, 1e9f }; int e = 0, n = 0;
    for (float a = 0; a <= P; a += step) { while (edge[e] < a - 0.01f) s[n++] = edge[e++]; if (edge[e] < a + 0.01f) e++; s[n++] = a; }
    return n;
}
/* an alley: between gardens it is a green way with a path down it; between walls it is paved, or somebody's back way */
static int land_alley(int bx, int bz, int nx, int nz) {
    int a = bigo_block_plan_of(&g_bigo_city, bx, bz), b = bigo_block_plan_of(&g_bigo_city, nx, nz);
    #define SOFT(P_) ((P_) == BIGO_PLAN_HOUSES || (P_) == BIGO_PLAN_GREEN || (P_) == BIGO_PLAN_ROWHOUSES || (P_) == BIGO_PLAN_FLATS || (P_) == BIGO_PLAN_TRAILERS)
    if (SOFT(a) && SOFT(b)) return LAND_GRASS;
    #undef SOFT
    return g_bigo_city.kind == BIGO_KIND_MILLS || g_bigo_city.kind == BIGO_KIND_NEON || g_bigo_city.kind == BIGO_KIND_SUNBELT ? LAND_YARD : LAND_PAVE;
}
/* the shore, and the bed of the sea: the promenade's own half of the street and its pavement, a lawn, sand. Darker the deeper it lies */
static void land_shore(int bx, int bz, float ox, float oz, int fine) {
    const BigoCity *city = &g_bigo_city; const float P = (float)city->pitch; float half = bigo_street_half(city, 1, bx), walk = bigo_street_walk(city, 1, bx), step = land_step(fine, bx == city->coast ? 8.0f : 16.0f), xs[80]; int nx = 0, nz = (int)(P / (land_step(fine, 16.0f)) + 0.5f);
    if (bx == city->coast) { const float e[6] = { 0, half - 0.7f, half, half + 0.7f, half + walk, half + walk + 10.0f }; for (int k = 0; k < 6; k++) xs[nx++] = e[k]; for (float a = (floorf(e[5] / step) + 1.0f) * step; a < P - 0.1f; a += step) xs[nx++] = a; } else for (float a = 0; a < P - 0.1f; a += step) xs[nx++] = a;
    xs[nx++] = P;
    for (int i = 0; i + 1 < nx; i++) {
        int kind = bx > city->coast || i >= 5 ? LAND_SAND : i == 0 ? LAND_ROAD : i == 1 ? LAND_GUTTER : i == 2 ? LAND_KERB : i == 3 ? LAND_PAVE : LAND_GRASS, first = g_land_nv;
        for (int j = 0; j <= nz; j++) for (int e = 0; e < 2; e++) { int v = land_vert(kind, ox + xs[i + e], oz + P * (float)j / (float)nz, 0, 1, ox, oz); if (kind == LAND_SAND) { float y = g_land_v[v].y, k = y > 1.2f ? 1.0f : y > 0.0f ? 0.74f + 0.26f * y / 1.2f : y > -14.0f ? 0.74f + y * 0.026f : 0.376f; g_land_m[v].k *= k; } }      /* wet, and then with less and less light on it */
        for (int j = 0; j < nz; j++) land_quad(kind, first + j * 2, first + j * 2 + 2, first + j * 2 + 3, first + j * 2 + 1);
    }
}
/* an island, and the sand it stands on */
static int land_isle(int bx, int bz, float ox, float oz, int fine) {
    const BigoCity *city = &g_bigo_city; const float P = (float)city->pitch, step = land_step(fine, 8.0f); int n = (int)(P / step + 0.5f), any = 0; static float y[53][53]; static int seen[4][53 * 53];
    if (!city->isles) return 0;
    for (int j = 0; j <= 4 && !any; j++) for (int i = 0; i <= 4 && !any; i++) any = bigo_isle_near(city, ox + P * 0.25f * (float)i, oz + P * 0.25f * (float)j) != NULL;
    if (!any) return 0;
    for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) y[j][i] = land_y(ox + step * (float)i, oz + step * (float)j);
    /* what lies at every post. Where two things meet, the one fades over the other */
    static unsigned char sk[53][53]; static const int KIND[4] = { LAND_SAND, LAND_GRASS, LAND_ROCK, LAND_SAND }, OVER[4] = { LAND_SAND, LAND_TURF, LAND_SCREE, LAND_TRAIL }, di[4] = { 0, 0, 1, 1 }, dj[4] = { 0, 1, 1, 0 }; const BigoIsle *whose = NULL; int kind = 0;
    for (int j = 0; j <= n; j++) for (int i = 0; i <= n; i++) {
        float x = ox + step * (float)i, z = oz + step * (float)j, h = y[j][i]; sk[j][i] = BIGO_SKIN_SAND; if (h < -3.0f) continue;
        const BigoIsle *q = bigo_isle_near(city, x, z); if (!q) continue; whose = q; kind = q->kind; if (h < 0.5f) continue;
        float sx = (land_y(x + 3.0f, z) - land_y(x - 3.0f, z)) / 6.0f, sz = (land_y(x, z + 3.0f) - land_y(x, z - 3.0f)) / 6.0f; int skin = bigo_isle_skin(city, q, x, z, h, sqrtf(sx * sx + sz * sz));
        if (skin == BIGO_SKIN_PATH && q->kind != BIGO_ISLE_PARK && q->kind != BIGO_ISLE_TOWN && !(q->kind == BIGO_ISLE_HAVEN && hypotf(x - q->pad[0].x, z - q->pad[0].z) < 44.0f) && !(q->kind == BIGO_ISLE_POST && fabsf(x - q->pad[0].x) < 54.0f && fabsf(z - q->pad[0].z) < 44.0f)) skin = h < 4.4f ? BIGO_SKIN_SAND : q->kind == BIGO_ISLE_ROCK ? BIGO_SKIN_STONE : BIGO_SKIN_GREEN;      /* (the way up is laid over it, below) */
        sk[j][i] = (unsigned char)skin;
    }
    memset(seen, 0xFF, sizeof seen);
    #define POST(SKIN, K, J, I, A, UP) land_vert(K, ox + step * (float)(I), oz + step * (float)(J), UP, A, ox, oz)
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        int has[4] = { 0 }, v[4], turn = fabsf(y[j][i] - y[j + 1][i + 1]) > fabsf(y[j][i + 1] - y[j + 1][i]); for (int k = 0; k < 4; k++) has[sk[j + dj[k]][i + di[k]]]++;      /* turn: cut it along the ridge */
        int base = has[BIGO_SKIN_SAND] ? BIGO_SKIN_SAND : has[BIGO_SKIN_PATH] ? BIGO_SKIN_PATH : has[BIGO_SKIN_STONE] ? BIGO_SKIN_STONE : BIGO_SKIN_GREEN;
        for (int s = 0; s < 4; s++) {
            if (s != base && !has[s]) continue; g_land_isle = 1 + kind * 4 + s;
            for (int k = 0; k < 4; k++) {
                int J = j + dj[(k + turn) & 3], I = i + di[(k + turn) & 3];
                if (s != base) { v[k] = POST(s, OVER[s], J, I, sk[J][I] == s ? 1.0f : 0.0f, 0.05f); continue; }
                int *at = &seen[s][J * 53 + I]; if (*at < 0) { *at = POST(s, KIND[s], J, I, 1, 0); float h = y[J][I]; if (s == BIGO_SKIN_SAND) g_land_m[*at].k *= h > 1.2f ? 1.0f : h > 0.0f ? 0.74f + 0.26f * h / 1.2f : h > -14.0f ? 0.74f + h * 0.026f : 0.376f; else if (s == BIGO_SKIN_PATH) g_land_m[*at].k *= 0.80f; }
                v[k] = *at;
            }
            land_quad(s == base ? KIND[s] : OVER[s], v[0], v[1], v[2], v[3]);
        }
    }
    #undef POST
    if (whose && whose->pads) {      /* the way up from the jetty, trodden into it */
        BigoIsle w = *whose; float len = hypotf(w.pad[0].x - w.jx1, w.pad[0].z - w.jz), px, pz, qx, qz; int m = (int)(len / (fine ? 2.0f : 4.0f)) + 1, last = -1; g_land_isle = 1 + w.kind * 4 + 3;
        for (int k = 0; k < m; k++) {
            float t = (float)k / (float)m; bigo_isle_path(&w, t, &px, &pz); bigo_isle_path(&w, t + 1.0f / (float)m, &qx, &qz); if (px < ox - 2.0f || pz < oz - 2.0f || px >= ox + P + 2.0f || pz >= oz + P + 2.0f) { last = -1; continue; }
            float dx = qx - px, dz = qz - pz, l = sqrtf(dx * dx + dz * dz) + 1e-4f, wide = 3.5f + 0.7f * sinf((float)k * 0.9f) + 0.5f * sinf((float)k * 0.37f + 1.0f); int row = g_land_nv;
            for (int e = 0; e < 4; e++) { float o = ((float)e / 1.5f - 1.0f) * wide; land_vert(LAND_TRAIL, px - dz / l * o, pz + dx / l * o, fine ? 0.10f : 0.22f, e == 0 || e == 3 ? 0.0f : 1.0f, ox, oz); }
            if (last >= 0) for (int e = 0; e < 3; e++) land_quad(LAND_TRAIL, last + e, row + e, row + e + 1, last + e + 1);
            last = row;
        }
    }
    g_land_isle = 0; return 1;
}
static void land_build(LandTile *t, int bx, int bz, int fine) {
    const BigoCity *city = &g_bigo_city; const float P = (float)city->pitch, ox = (float)bx * P, oz = (float)bz * P;
    float sx[80], sz[80]; int plan = bigo_block_plan_of(city, bx, bz), d = bigo_city_district_of(city, bx, bz);
    int yard = plan == BIGO_PLAN_HOUSES || plan == BIGO_PLAN_FLATS || plan == BIGO_PLAN_GREEN || plan == BIGO_PLAN_ROWHOUSES || plan == BIGO_PLAN_OFFICE || plan == BIGO_PLAN_CAMPUS ? LAND_GRASS : plan != BIGO_PLAN_LOTS || d == BIGO_DISTRICT_PARK ? LAND_YARD : LAND_PAVE;
    float hx[2], wx[2], hz[2], wz[2]; int tx[2], tz[2]; for (int e = 0; e < 2; e++) { hx[e] = bigo_street_half(city, 1, bx + e); wx[e] = bigo_street_walk(city, 1, bx + e); tx[e] = bigo_campus_mall(city, 1, bx + e, bz) ? 0 : bigo_street_tier(city, 1, bx + e); hz[e] = bigo_street_half(city, 0, bz + e); wz[e] = bigo_street_walk(city, 0, bz + e); tz[e] = bigo_campus_mall(city, 0, bx, bz + e) ? 0 : bigo_street_tier(city, 0, bz + e); }
    float step = land_step(fine, 16.0f); int nx = land_cuts(sx, P, step, hx[0], wx[0], hx[1], wx[1]), nz = land_cuts(sz, P, step, hz[0], wz[0], hz[1], wz[1]);
    int by_x[2] = { land_alley(bx - 1, bz, bx, bz), land_alley(bx, bz, bx + 1, bz) }, by_z[2] = { land_alley(bx, bz - 1, bx, bz), land_alley(bx, bz, bx, bz + 1) };
    g_land_nv = 0; memset(g_land_ni, 0, sizeof g_land_ni); g_land_bent = 1;
    static int seen[LAND_KINDS][80 * 80]; memset(seen, 0xFF, sizeof seen);
    g_land_shore = bigo_sea_block(city, bx);
    if (g_land_shore) { g_land_bent = 0; if (bx == city->coast || !land_isle(bx, bz, ox, oz, fine)) land_shore(bx, bz, ox, oz, fine); if (bx == city->coast) land_paint(bx, bz, ox, oz, fine); }
    else for (int j = 0; j + 1 < nz; j++) for (int i = 0; i + 1 < nx; i++) {
        float mx = (sx[i] + sx[i + 1]) * 0.5f, mz = (sz[j] + sz[j + 1]) * 0.5f; int ex = mx >= P * 0.5f, ez = mz >= P * 0.5f;
        float a = (ex ? P - mx : mx) - hx[ex], b = (ez ? P - mz : mz) - hz[ez], ra = tx[ex] ? a : 1e9f, rb = tz[ez] ? b : 1e9f, m = ra < rb ? ra : rb;      /* how far in from the kerb of the nearer street, either way; an alley has none */
        int kind = m < -0.7f ? LAND_ROAD : m < 0.0f ? LAND_GUTTER : m < 0.7f ? LAND_KERB : ra < wx[ex] || rb < wz[ez] ? LAND_PAVE : !tx[ex] && a < wx[ex] - 1.0f ? by_x[ex] : !tz[ez] && b < wz[ez] - 1.0f ? by_z[ez] : yard, high = 0;
        if (ra < 0.0f && rb < 0.0f) kind = LAND_ROAD;                    /* no gutter across a crossing */
        if (a < 2.0f && bigo_highway_sunk(city, bx + ex, bz, mz) > 0.8f) { kind = a < -2.0f && !bigo_canal(city) ? LAND_ROAD : LAND_BANK; high = 1; }       /* the highway: its floor, its walls */
        if (!high && m >= 0.7f && kind != LAND_ROAD) {
            float y0 = land_y(ox + sx[i], oz + sz[j]), y1 = land_y(ox + sx[i + 1], oz + sz[j]), y2 = land_y(ox + sx[i], oz + sz[j + 1]), y3 = land_y(ox + sx[i + 1], oz + sz[j + 1]);
            float gx = fmaxf(fabsf(y1 - y0), fabsf(y3 - y2)) / (sx[i + 1] - sx[i]), gz = fmaxf(fabsf(y2 - y0), fabsf(y3 - y1)) / (sz[j + 1] - sz[j]);
            if (gx * gx + gz * gz > (kind == LAND_GRASS ? 1.0f : 0.36f)) kind = LAND_BANK;      /* too steep to be a pavement: somebody cast it */
        }
        int c[4]; static const int di[4] = { 0, 0, 1, 1 }, dj[4] = { 0, 1, 1, 0 };
        for (int k = 0; k < 4; k++) { int *at = &seen[kind][(j + dj[k]) * 80 + i + di[k]]; if (*at < 0) *at = land_vert(kind, ox + sx[i + di[k]], oz + sz[j + dj[k]], 0, 1, ox, oz); c[k] = *at; }
        land_quad(kind, c[0], c[1], c[2], c[3]);
    }
    for (int e = g_land_shore; e < 1; e++) {      /* the path down a green way (the two this tile owns: its near sides) */
        if (!tx[0] && by_x[0] == LAND_GRASS) land_drape(LAND_PATH, ox - 2.2f, oz + hz[0], ox + 2.2f, oz + P - hz[1], 0.05f, 1, step, ox, oz);
        if (!tz[0] && by_z[0] == LAND_GRASS) land_drape(LAND_PATH, ox + hx[0], oz - 2.2f, ox + P - hx[1], oz + 2.2f, 0.05f, 1, step, ox, oz);
    }
    if (!g_land_shore) land_paint(bx, bz, ox, oz, fine);
    g_land_bent = 0;
    if (!g_land_shore) land_bridge(bx, bz, ox, oz);
    if (fine && !g_land_shore) { land_yards(bx, bz, ox, oz); land_office(bx, bz, ox, oz); }
    int ni = 0; for (int k = 0; k < LAND_KINDS; k++) ni += g_land_ni[k];
    free(t->v); free(t->m); free(t->i); memset(t, 0, sizeof *t);
    t->v = malloc((size_t)g_land_nv * sizeof *t->v); t->m = malloc((size_t)g_land_nv * sizeof *t->m); t->i = malloc((size_t)ni * sizeof *t->i);
    if (!t->v || !t->m || !t->i) { free(t->v); free(t->m); free(t->i); memset(t, 0, sizeof *t); return; }
    memcpy(t->v, g_land_v, (size_t)g_land_nv * sizeof *t->v); memcpy(t->m, g_land_m, (size_t)g_land_nv * sizeof *t->m);
    for (int k = 0, at = 0; k < LAND_KINDS; k++) { t->at[k] = at; memcpy(t->i + at, g_land_i[k], (size_t)g_land_ni[k] * sizeof *t->i); at += g_land_ni[k]; t->at[k + 1] = at; }
    t->nv = g_land_nv; t->key = g_bigo_city.key; t->bx = bx; t->bz = bz; t->fine = fine; t->ok = 1; t->lit[0] = -1;
}
static void land_light(LandTile *t, const float lit[6]) {
    float off = 0; for (int i = 0; i < 6; i++) off += fabsf(t->lit[i] - lit[i]);
    if (t->lit[0] >= 0 && off < 0.02f) return;
    memcpy(t->lit, lit, sizeof t->lit);
    float look[LAND_KINDS][3]; for (int k = 0; k < LAND_KINDS; k++) { look[k][0] = LAND_LOOK[k].r * land_tint(k, 0); look[k][1] = LAND_LOOK[k].g * land_tint(k, 1); look[k][2] = LAND_LOOK[k].b * land_tint(k, 2); }
    float own[BIGO_ISLES * 4][3]; for (int k = 0; k < BIGO_ISLES * 4; k++) for (int e = 0; e < 3; e++) { static const int as[4] = { LAND_SAND, LAND_GRASS, LAND_ROCK, LAND_SAND }; const float *w = &LAND_LOOK[as[k & 3]].r; own[k][e] = w[e] * (float)isle_tint_pm(k >> 2, (k & 3) == 3 ? 0 : k & 3, e) * 0.001f * ((k & 3) == 2 ? 1.6f : 1.0f); }
    for (int i = 0; i < t->nv; i++) {
        const LandMore *m = &t->m[i]; float k = m->k * (1.0f + ((float)m->nx * lit[3] + (float)m->nz * lit[5]) * (1.0f / 110.0f));
        k = k < 0.55f ? 0.55f : k > 1.35f ? 1.35f : k;
        const float *w = m->isle ? own[m->isle - 1] : look[m->kind];
        t->v[i].c[0] = prop_u8(lit[0] * w[0] * k); t->v[i].c[1] = prop_u8(lit[1] * w[1] * k); t->v[i].c[2] = prop_u8(lit[2] * w[2] * k); t->v[i].c[3] = m->a;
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
        LandTile *t = &g_land[bx & 7][bz & 7]; const int grade = GEOMETRY_SIMPLE ? 2 : fine;
        int right = t->ok && t->key == g_bigo_city.key && t->bx == bx && t->bz == bz;
        if (!right || (t->fine != grade && made < 1)) { land_build(t, bx, bz, GEOMETRY_SIMPLE ? 0 : fine); t->fine = grade; made++; }       /* a missing one now, a change of detail one a frame */
        if (!t->ok) continue;
        float cx = ((float)bx + 0.5f) * P - cam[0], cz = ((float)bz + 0.5f) * P - cam[2], cy = 30.0f - cam[1];
        if (cx * ahead[0] + cy * ahead[1] + cz * ahead[2] < -170.0f) continue;                       /* behind you */
        land_light(t, lit); near_[n++] = t;
    }
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_POLYGON_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    static const struct { int a, b; } batch[] = { { LAND_ROAD, LAND_YARD }, { LAND_PAVE, LAND_KERB }, { LAND_GRASS, LAND_GRASS }, { LAND_BANK, LAND_BANK }, { LAND_SAND, LAND_SAND }, { LAND_ROCK, LAND_ROCK }, { LAND_LANE, LAND_LANE }, { LAND_PATH, LAND_PATH }, { LAND_TURF, LAND_TURF }, { LAND_SCREE, LAND_SCREE }, { LAND_TRAIL, LAND_TRAIL }, { LAND_PAINT, LAND_YELLOW } };
    for (int b = 0; b < 12; b++) {
        if (b == 6) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.5f, -3.0f); }
        if (b == 11) glPolygonOffset(-2.0f, -4.0f);
        if (b == 8) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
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
