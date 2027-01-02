/* city_isles.h -- the islands of BIG_O's sea, drawn: from far off across the water, and what is on them that is not a box of the level.
 *
 * Founder 2026-12-25: "ok do islands". Their land near you is the city's own ground (city_land.h) and what stands on them is the level's boxes
 * (packages/world/bigo_isles.c); both end where the level's window ends, some 700 units off. Beyond it an island is one mesh, made once:
 * its hills, its trees, the outline of what is built there, with less of the haze over it than over the water, so that there is always
 * something on the horizon to steer for. Up close: a fire and a flag, sails in rags, stones, bones, grass, an X. Plain arrays, one call an
 * island, which is what gl4es likes. */
#ifndef CITY_ISLES_H
#define CITY_ISLES_H
#include "../../../packages/world/bigo_isles.h"

int isle_tint_pm(int, int, int); int town_plots(void); int town_plot(int, int); int isle_chest_ms(void);
static const float GH_SPARK[3] = { 1.0f, 0.98f, 0.80f };

/* ---- from afar ---------------------------------------------------------------------------------------------------------------------------- */
typedef struct { signed char n[3]; unsigned char c[3]; } FarMore;
typedef struct { unsigned key, id; int a, b, ok, nv, land, things, cbx, cbz, shown, rev; PropVert *v; FarMore *m; unsigned short *i, *show; float lit[8]; } FarIsle;      /* land: how many of its indices are ground */
static FarIsle g_far[64];
#define FAR_V 16000
#define FAR_I 48000
static PropVert g_far_v[FAR_V]; static FarMore g_far_m[FAR_V]; static unsigned short g_far_i[FAR_I]; static int g_far_nv, g_far_ni;
static int far_vert(float x, float y, float z, float nx, float ny, float nz, const float c[3]) {
    if (g_far_nv >= FAR_V) return 0; PropVert *v = &g_far_v[g_far_nv]; FarMore *m = &g_far_m[g_far_nv]; v->x = x; v->y = y; v->z = z; v->c[3] = 255;
    float l = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-6f; m->n[0] = (signed char)(nx / l * 120.0f); m->n[1] = (signed char)(ny / l * 120.0f); m->n[2] = (signed char)(nz / l * 120.0f); for (int e = 0; e < 3; e++) m->c[e] = prop_u8(c[e]);
    return g_far_nv++;
}
static void far_tri(int a, int b, int c) { if (g_far_ni + 3 > FAR_I) return; g_far_i[g_far_ni++] = (unsigned short)a; g_far_i[g_far_ni++] = (unsigned short)b; g_far_i[g_far_ni++] = (unsigned short)c; }
static void far_cone(float x, float y0, float y1, float z, float r, int n, const float c[3]) {
    for (int k = 0; k < n; k++) { float a = 6.2832f * (float)k / (float)n, b = 6.2832f * (float)(k + 1) / (float)n, m = (a + b) * 0.5f; int p = far_vert(x + cosf(a) * r, y0, z + sinf(a) * r, cosf(m), 0.6f, sinf(m), c); far_vert(x + cosf(b) * r, y0, z + sinf(b) * r, cosf(m), 0.6f, sinf(m), c); far_vert(x, y1, z, cosf(m), 0.6f, sinf(m), c); far_tri(p, p + 1, p + 2); }
}
static void far_box(float x, float y0, float y1, float z, float w, float d, float r, float g, float b) {
    const float c[3] = { r, g, b }; static const float N[5][3] = { { 0, 0, 1 }, { 1, 0, 0 }, { 0, 0, -1 }, { -1, 0, 0 }, { 0, 1, 0 } };
    for (int f = 0; f < 5; f++) {
        float px[4], py[4], pz[4]; for (int k = 0; k < 4; k++) { float s = k == 1 || k == 2 ? 1.0f : -1.0f, t = k > 1 ? 1.0f : 0.0f; if (f < 4) { px[k] = N[f][0] * w * 0.5f + N[f][2] * s * w * 0.5f; pz[k] = N[f][2] * d * 0.5f - N[f][0] * s * d * 0.5f; py[k] = t > 0 ? y1 : y0; } else { px[k] = s * w * 0.5f; pz[k] = (t > 0 ? 1.0f : -1.0f) * d * 0.5f; py[k] = y1; } }
        int p = g_far_nv; for (int k = 0; k < 4; k++) far_vert(x + px[k], py[k], z + pz[k], N[f][0], N[f][1], N[f][2], c); far_tri(p, p + 1, p + 2); far_tri(p, p + 2, p + 3);
    }
}
/* what the ground's textures come to from afar: 0 sand, 1 green, 2 stone, 3 a path */
int park_pieces(void); int park_piece(int, int);
static const float ISLE_GROUND[4][3] = { { 0.80f, 0.71f, 0.52f }, { 0.40f, 0.47f, 0.22f }, { 0.47f, 0.45f, 0.42f }, { 0.62f, 0.53f, 0.38f } };
static void isle_ground(int kind, int skin, float out[3]) { for (int e = 0; e < 3; e++) out[e] = ISLE_GROUND[skin][e] * (float)isle_tint_pm(kind, skin == BIGO_SKIN_PATH ? 0 : skin, e) * 0.001f * (skin == BIGO_SKIN_STONE ? 1.55f : 1.0f); }
static void far_build(FarIsle *t, const BigoIsle *q) {
    const BigoCity *c = &g_bigo_city; enum { N = 36 }; float R = fmaxf(q->r * 1.42f, q->box_z + 24.0f), s = 2.0f * R / (float)N; static float y[N + 1][N + 1];
    g_far_nv = g_far_ni = 0;
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) y[j][i] = bigo_isle_land(c, q->x - R + s * (float)i, q->z - R + s * (float)j);
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) {
        float x = q->x - R + s * (float)i, z = q->z - R + s * (float)j, nx = (i ? y[j][i - 1] : y[j][i]) - (i < N ? y[j][i + 1] : y[j][i]), nz = (j ? y[j - 1][i] : y[j][i]) - (j < N ? y[j + 1][i] : y[j][i]), k[3], h = y[j][i] < -1.0f ? -1.0f : y[j][i];
        isle_ground(q->kind, h < 0.6f ? BIGO_SKIN_SAND : bigo_isle_skin(c, q, x, z, h, sqrtf(nx * nx + nz * nz) / (2.0f * s)), k); if (h < 0.8f) for (int e = 0; e < 3; e++) k[e] = k[e] * 0.4f + 0.55f;      /* the surf */
        far_vert(x, h, z, nx, 2.0f * s, nz, k);
    }
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) { if (y[j][i] < -1.2f && y[j][i + 1] < -1.2f && y[j + 1][i] < -1.2f && y[j + 1][i + 1] < -1.2f) continue; int p = j * (N + 1) + i; far_tri(p, p + N + 1, p + N + 2); far_tri(p, p + N + 2, p + 1); }
    int land = g_far_ni; unsigned h; float x, ty, z;
    for (int k = 0, n = q->kind == BIGO_ISLE_WOOD ? 169 : bigo_isle_trees(q); k < n; k++) {
        if (!bigo_isle_tree_at(c, q, k, &x, &ty, &z, &h)) continue;
        int what = bigo_isle_tree(c, x, z); float t = 0.85f + 0.3f * (float)(h >> 5 & 15u) / 15.0f, tall = 19.0f + 6.0f * (float)(h >> 9 & 15u) / 15.0f;
        if (what == 2) { const float g[3] = { 0.20f * t, 0.38f * t, 0.23f * t }; far_cone(x, ty + 2.0f, ty + tall, z, 5.0f, 5, g); }
        else if (what == 3) { const float g[3] = { 0.36f * t, 0.52f * t, 0.21f * t }, b[3] = { 0.46f, 0.37f, 0.27f }; far_cone(x, ty, ty + tall, z, 0.9f, 3, b); far_cone(x, ty + tall - 2.2f, ty + tall + 1.4f, z, 6.2f, 6, g); }
        else { const float b[3] = { 0.31f, 0.26f, 0.21f }; far_cone(x, ty, ty + tall * 0.8f, z, 1.0f, 3, b); }
    }
    far_box((q->jx0 + q->jx1) * 0.5f, 2.2f, q->jy, q->jz, q->jx1 - q->jx0, q->jwide, 0.44f, 0.36f, 0.27f);
    float b = q->pads ? q->pad[0].y : 0;
    #define ON(U, V, W, H, D, UP, R_, G_, B_) do { bigo_isle_at(q, U, V, &x, &z); far_box(x, b + (UP), b + (UP) + (H), z, q->turn & 1 ? (D) : (W), q->turn & 1 ? (W) : (D), R_, G_, B_); } while (0)
    if (q->kind == BIGO_ISLE_HAVEN) { ON(0, 36, 38, 11, 22, 0, 0.50f, 0.42f, 0.32f); ON(0, 36, 40, 5, 12, 11, 0.45f, 0.37f, 0.25f); ON(-43, 18, 15, 13, 17, 0, 0.44f, 0.42f, 0.36f); ON(43, 17, 15, 13, 17, 0, 0.44f, 0.42f, 0.36f); ON(-24, -41, 16, 13, 13, 0, 0.44f, 0.40f, 0.34f); ON(27, -40, 16, 13, 13, 0, 0.44f, 0.40f, 0.34f); ON(18, -18, 1.2f, 34, 1.2f, 0, 0.40f, 0.31f, 0.22f); }
    if (q->kind == BIGO_ISLE_POST) { ON(0, 0, 109, 9.6f, 89, 0, 0.52f, 0.52f, 0.50f); ON(-44, 34, 13, 11, 13, 19, 0.36f, 0.38f, 0.36f); ON(-44, 34, 9, 19, 9, 0, 0.30f, 0.31f, 0.32f); ON(14, 34, 21, 17.6f, 9, 0, 0.26f, 0.38f, 0.26f); ON(47, 6, 1.2f, 44, 1.2f, 0, 0.60f, 0.22f, 0.18f); }
    if (q->kind == BIGO_ISLE_ROCK) { ON(0, 6, 12, 50, 12, 0, 0.88f, 0.86f, 0.82f); for (int k = 0; k < 3; k++) ON(0, 6, 12.6f, 7, 12.6f, 10.0f + 14.0f * (float)k, 0.72f, 0.18f, 0.14f); ON(0, 6, 7, 6, 7, 50, 0.72f, 0.70f, 0.58f); ON(0, 6, 9, 3, 9, 56, 0.72f, 0.18f, 0.14f); ON(0, -11, 17, 13, 12, 0, 0.84f, 0.82f, 0.78f); }
    if (q->kind == BIGO_ISLE_PARK) for (int k = 0; k < park_pieces(); k++) {      /* what of it one sees from the other beach */
        static const float C[6][3] = { { 0.66f, 0.65f, 0.62f }, { 0.80f, 0.46f, 0.36f }, { 0.34f, 0.58f, 0.58f }, { 0.92f, 0.85f, 0.66f }, { 0.88f, 0.36f, 0.18f }, { 0.58f, 0.43f, 0.28f } }; const int is = park_piece(k, 0), t = park_piece(k, 7); const float h = (float)park_piece(k, 5) * 0.01f, l = (float)park_piece(k, 4) * 0.01f, w = (float)park_piece(k, 6) * 0.01f, foot = q->sky + (float)park_piece(k, 2) * 0.01f; if (k && h < 0.9f) continue;
        const float x = q->skx - (float)park_piece(k, 3) * 0.01f, z = q->skz + (float)park_piece(k, 1) * 0.01f; if (!is || is > 2) { far_box(x, foot, foot + h * (is ? 0.5f : 1.0f), z, w, l, C[t][0], C[t][1], C[t][2]); continue; }
        for (int e = 0; e < 3; e++) { const float u = ((float)e - 1.0f) / 3.0f * l; far_box(x, foot, foot + h * ((float)(is == 1 ? e : 2 - e) + 0.5f) / 3.0f, z + u, w, l / 3.0f, C[t][0], C[t][1], C[t][2]); }
    }
    if (q->kind == BIGO_ISLE_PARK) { BigoVert v; for (int k = 0; bigo_isle_vert(q, k, &v); k++) for (int e = 0; e < 3; e++) { static const float AT[3][3] = { { -6.0f, 0.1f, 1.0f }, { 0.1f, 2.6f, 0.45f }, { 2.6f, 5.4f, 0.14f } }; const float m = 0.5f * (AT[e][0] + AT[e][1]), w = AT[e][1] - AT[e][0]; const int side = fabsf(v.nx) > 0.5f; far_box(v.x + v.nx * m, v.foot, v.foot + v.r * AT[e][2], v.z + v.nz * m, side ? w : 2.0f * v.half, side ? 2.0f * v.half : w, 0.70f, 0.65f, 0.56f); } }
    if (q->kind == BIGO_ISLE_TOWN) { ON(0, -30, 34, 13, 15, 0, 0.66f, 0.36f, 0.28f); ON(0, 30, 34, 12, 18, 0, 0.88f, 0.76f, 0.54f); ON(0, 30, 36, 5, 10, 12, 0.52f, 0.25f, 0.20f); for (int k = 0; k < town_plots(); k++) if (c->house[k] > 1) { const float u = (float)town_plot(k, 0), v = (float)town_plot(k, 1); ON(u, v, 15, 9.6f, 13, 0, 0.78f, 0.70f, 0.58f); ON(u, v, 17, 2.6f, 11, 9.6f, 0.48f, 0.30f, 0.24f); ON(u, v, 17, 2.4f, 5, 12.0f, 0.48f, 0.30f, 0.24f); } }
    if (q->kind == BIGO_ISLE_WOOD) for (int k = 0; k < 9; k++) { float a = 6.2832f * (float)k / 9.0f; ON(14.0f * cosf(a), 14.0f * sinf(a), 3, 9, 3, 0, 0.42f, 0.43f, 0.40f); }
    #undef ON
    if (q->kind == BIGO_ISLE_WRECK) { float w = (float)q->sway; far_box(q->sx, q->sy, q->sy + 18.0f, q->sz - w * 36.0f, 26, 46, 0.36f, 0.28f, 0.21f); far_box(q->sx, q->sy, q->sy + 25.0f, q->sz - w * 58.0f, 21, 14, 0.36f, 0.28f, 0.21f); far_box(q->sx, q->sy, q->sy + 17.0f, q->sz + w * 28.0f, 25, 40, 0.36f, 0.28f, 0.21f); far_box(q->sx, q->sy, q->sy + 19.0f, q->sz + w * 56.0f, 13, 18, 0.36f, 0.28f, 0.21f); far_box(q->sx, q->sy + 10.0f, q->sy + 36.0f, q->sz + w * 10.0f, 2.2f, 2.2f, 0.40f, 0.32f, 0.24f); }
    free(t->v); free(t->m); free(t->i); free(t->show); memset(t, 0, sizeof *t);
    t->v = malloc((size_t)g_far_nv * sizeof *t->v); t->m = malloc((size_t)g_far_nv * sizeof *t->m); t->i = malloc((size_t)g_far_ni * sizeof *t->i); t->show = malloc((size_t)g_far_ni * sizeof *t->show);
    if (!t->v || !t->m || !t->i || !t->show) { free(t->v); free(t->m); free(t->i); free(t->show); memset(t, 0, sizeof *t); return; }
    memcpy(t->v, g_far_v, (size_t)g_far_nv * sizeof *t->v); memcpy(t->m, g_far_m, (size_t)g_far_nv * sizeof *t->m); memcpy(t->i, g_far_i, (size_t)g_far_ni * sizeof *t->i);
    t->nv = g_far_nv; t->land = land; t->things = g_far_ni; t->key = c->key; t->id = q->id; t->a = q->a; t->b = q->b; t->ok = 1; t->rev = c->town_rev; t->cbx = 1 << 30; t->lit[0] = -1;
}
/* is that block in the level's window? */
static int isle_block_here(int bx, int bz) { return abs(bx - g_bigo_city.cbx) <= 3 && abs(bz - g_bigo_city.cbz) <= 3; }
static int isle_here(const BigoIsle *q) { const float P = (float)g_bigo_city.pitch; return isle_block_here((int)floorf(q->x / P), (int)floorf(q->z / P)); }
static void far_show(FarIsle *t, const BigoIsle *q) {      /* the ground that the level does not have, and the rest of it if the level has not got to its middle */
    const float P = (float)g_bigo_city.pitch; t->cbx = g_bigo_city.cbx; t->cbz = g_bigo_city.cbz; t->shown = 0;
    for (int k = 0; k + 2 < t->things; k += 3) {
        if (k < t->land) { const PropVert *a = &t->v[t->i[k]], *b = &t->v[t->i[k + 1]], *c = &t->v[t->i[k + 2]]; if (isle_block_here((int)floorf((a->x + b->x + c->x) / 3.0f / P), (int)floorf((a->z + b->z + c->z) / 3.0f / P))) continue; }
        else if (isle_here(q)) break;
        for (int e = 0; e < 3; e++) t->show[t->shown++] = t->i[k + e];
    }
}
static void city_isles_far(const RetroLightingState *lighting, const float *cam) {
    if (!city_water_here() || !g_bigo_city.isles || g_city_look_ready != 1) return;
    CityLookLight L; L.l = lighting; city_look_light(&L); prop_begin(&L, cam); int a, b, made = 0; bigo_isle_cell(&g_bigo_city, cam[0], cam[2], &a, &b);
    float key[8] = { L.lit[0][0], L.lit[0][1], L.lit[0][2], L.lit[1][0], L.lit[2][0], L.lit[3][0], L.lit[4][0], 0 };
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_POLYGON_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); if (g_city_fog > 0.0f && !g_water_under) glFogf(GL_FOG_DENSITY, g_city_fog * 0.60f);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    for (int j = -3; j <= 3; j++) for (int i = a < 0 ? -a : -3; i <= 3; i++) {
        const BigoIsle *q = bigo_isle(&g_bigo_city, a + i, b + j); if (!q) continue; float d = hypotf(q->x - cam[0], q->z - cam[2]); if (d > 3000.0f || !prop_seen(q->x, 10.0f, q->z, q->reach)) continue;
        FarIsle *t = &g_far[((a + i) & 7) * 8 + ((b + j) & 7)];
        if (!t->ok || t->key != g_bigo_city.key || t->id != q->id || t->a != a + i || t->b != b + j || (q->kind == BIGO_ISLE_TOWN && t->rev != g_bigo_city.town_rev)) { if (made++) continue; far_build(t, q); if (!t->ok) continue; }
        if (t->cbx != g_bigo_city.cbx || t->cbz != g_bigo_city.cbz) far_show(t, q);
        if (!t->shown) continue;
        float off = 0; for (int e = 0; e < 7; e++) off += fabsf(t->lit[e] - key[e]);
        if (t->lit[0] < 0 || off > 0.03f) { memcpy(t->lit, key, sizeof key); for (int k = 0; k < t->nv; k++) { const FarMore *m = &t->m[k]; const float rgb[3] = { (float)m->c[0] / 255.0f, (float)m->c[1] / 255.0f, (float)m->c[2] / 255.0f }; float o[3]; prop_shade((float)m->n[0] / 120.0f, (float)m->n[1] / 120.0f, (float)m->n[2] / 120.0f, rgb, o); for (int e = 0; e < 3; e++) t->v[k].c[e] = prop_u8(o[e]); } }
        glVertexPointer(3, GL_FLOAT, sizeof(PropVert), &t->v[0].x); glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(PropVert), t->v[0].c); glDrawElements(GL_TRIANGLES, t->shown, GL_UNSIGNED_SHORT, t->show);
    }
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY); if (g_city_fog > 0.0f && !g_water_under) glFogf(GL_FOG_DENSITY, g_city_fog);
    glPopAttrib();
}

/* ---- up close ------------------------------------------------------------------------------------------------------------------------------------- */
/* a round thing from one point to another: a spar, a rib, a log */
static void isle_spar(float ax, float ay, float az, float bx, float by, float bz, float r0, float r1, int n, float r, float g, float b) {
    float d[3] = { bx - ax, by - ay, bz - az }, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) + 1e-5f; for (int e = 0; e < 3; e++) d[e] /= l;
    float u[3] = { fabsf(d[1]) > 0.9f ? 1.0f : 0.0f, fabsf(d[1]) > 0.9f ? 0.0f : 1.0f, 0 }, s[3] = { d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2], d[0] * u[1] - d[1] * u[0] }; l = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]) + 1e-5f; for (int e = 0; e < 3; e++) s[e] /= l;
    float t[3] = { s[1] * d[2] - s[2] * d[1], s[2] * d[0] - s[0] * d[2], s[0] * d[1] - s[1] * d[0] }; const float rgb[3] = { r, g, b };
    for (int k = 0; k < n; k++) {
        float p = 6.2832f * (float)k / (float)n, q = 6.2832f * (float)(k + 1) / (float)n, v[4][3]; for (int e = 0; e < 3; e++) { float o = s[e] * cosf(p) + t[e] * sinf(p), w = s[e] * cosf(q) + t[e] * sinf(q); v[0][e] = (e == 0 ? ax : e == 1 ? ay : az) + w * r0; v[1][e] = (e == 0 ? ax : e == 1 ? ay : az) + o * r0; v[2][e] = (e == 0 ? bx : e == 1 ? by : bz) + o * r1; v[3][e] = (e == 0 ? bx : e == 1 ? by : bz) + w * r1; }
        float m = (p + q) * 0.5f, k3[3], nn[3]; for (int e = 0; e < 3; e++) nn[e] = s[e] * cosf(m) + t[e] * sinf(m); prop_shade(nn[0], nn[1], nn[2], rgb, k3); prop_tri(v[0], v[1], v[2], k3, k3, k3); prop_tri(v[0], v[2], v[3], k3, k3, k3);
    }
}
static void isle_sheet(const float a[3], const float b[3], const float c[3], const float d[3], const float rgb[3]) { prop_quad(a, b, c, d, rgb, 1); prop_quad(b, a, d, c, rgb, 1); }      /* both sides */
static float isle_y(float x, float z) { return bigo_city_ground_y(&g_bigo_city, x, z); }
/* a flame: three tongues of it, one in the other */
static void isle_fire(float x, float y, float z, float size, float s) {
    static const float C[3][3] = { { 0.92f, 0.30f, 0.08f }, { 1.0f, 0.58f, 0.14f }, { 1.0f, 0.90f, 0.52f } };
    for (int k = 0; k < 3; k++) for (int t = 0; t < 4 - k; t++) {
        float a = 1.57f * (float)t + (float)k, w = size * (1.25f - 0.33f * (float)k), h = size * (2.5f - 0.66f * (float)k) * (0.72f + 0.28f * sinf(s * (9.0f + 2.3f * (float)t) + (float)(t * 5 + k))), ox = cosf(a) * size * 0.60f, oz = sinf(a) * size * 0.60f, sway = 0.24f * size * sinf(s * 6.1f + (float)t * 2.0f);
        for (int f = 0; f < 5; f++) { float p = 1.2566f * (float)f, q = 1.2566f * (float)(f + 1); float A[3] = { x + ox + cosf(p) * w * 0.5f, y + 0.2f, z + oz + sinf(p) * w * 0.5f }, B[3] = { x + ox + cosf(q) * w * 0.5f, y + 0.2f, z + oz + sinf(q) * w * 0.5f }, T[3] = { x + ox * 0.62f + sway, y + h, z + oz * 0.62f + sway * 0.6f }; prop_tri(A, B, T, C[k], C[k], C[k > 1 ? 2 : k + 1]); }
    }
}
/* the oldest flag there is: a skull over two bones */
static void isle_flag(float x, float y, float z, float w, float h, float s) {
    static const float K[3] = { 0.09f, 0.09f, 0.10f }, W[3] = { 0.90f, 0.88f, 0.82f }; float p[9][2]; const float dx = 0.83f, dz = 0.56f;
    for (int k = 0; k <= 8; k++) { float u = (float)k / 8.0f; p[k][0] = u * w * 0.97f; p[k][1] = sinf(s * 3.4f - u * 5.2f) * u * 1.1f; }
    #define FP(U, V, O) { x + dx * (p[(int)(U)][0] + ((U) - floorf(U)) * (p[(int)(U) < 8 ? (int)(U) + 1 : 8][0] - p[(int)(U)][0])) - dz * (p[(int)(U)][1] + ((U) - floorf(U)) * (p[(int)(U) < 8 ? (int)(U) + 1 : 8][1] - p[(int)(U)][1]) + (O)), y + (V) * h, z + dz * (p[(int)(U)][0] + ((U) - floorf(U)) * (p[(int)(U) < 8 ? (int)(U) + 1 : 8][0] - p[(int)(U)][0])) + dx * (p[(int)(U)][1] + ((U) - floorf(U)) * (p[(int)(U) < 8 ? (int)(U) + 1 : 8][1] - p[(int)(U)][1]) + (O)) }
    for (int k = 0; k < 8; k++) { float a[3] = FP((float)k, 0.0f, 0), b[3] = FP((float)(k + 1), 0.0f, 0), c[3] = FP((float)(k + 1), 1.0f, 0), d[3] = FP((float)k, 1.0f, 0); isle_sheet(a, b, c, d, K); }
    for (int side = -1; side <= 1; side += 2) {
        float o = 0.07f * (float)side;
        #define PATCH(U0, V0, U1, V1, U2, V2, U3, V3) do { float a[3] = FP(U0, V0, o), b[3] = FP(U1, V1, o), c[3] = FP(U2, V2, o), d[3] = FP(U3, V3, o); isle_sheet(a, b, c, d, W); } while (0)
        PATCH(3.0f, 0.55f, 5.0f, 0.55f, 5.1f, 0.84f, 2.9f, 0.84f); PATCH(3.4f, 0.42f, 4.6f, 0.42f, 4.6f, 0.56f, 3.4f, 0.56f);
        for (int k = 0; k < 6; k++) { float u0 = 2.0f + 0.667f * (float)k, u1 = u0 + 0.667f, v0 = 0.09f + 0.045f * (float)k, v1 = v0 + 0.045f; PATCH(u0, v0, u1, v1, u1, v1 + 0.075f, u0, v0 + 0.075f); PATCH(u0, 0.40f - v0, u1, 0.40f - v1, u1, 0.475f - v1, u0, 0.475f - v0); }
        o *= 2.0f; { float a[3] = FP(3.35f, 0.62f, o), b[3] = FP(3.8f, 0.62f, o), c[3] = FP(3.8f, 0.74f, o), d[3] = FP(3.35f, 0.74f, o); isle_sheet(a, b, c, d, K); } { float a[3] = FP(4.2f, 0.62f, o), b[3] = FP(4.65f, 0.62f, o), c[3] = FP(4.65f, 0.74f, o), d[3] = FP(4.2f, 0.74f, o); isle_sheet(a, b, c, d, K); }
        #undef PATCH
    }
    #undef FP
}
/* something lying on the ground from here to there, so wide */
static void isle_strip(float ax, float az, float bx, float bz, float w, float up, const float rgb[3]) {
    float dx = bx - ax, dz = bz - az, l = sqrtf(dx * dx + dz * dz) + 1e-5f; int n = (int)(l / 1.6f) + 1; dx /= l; dz /= l;
    for (int k = 0; k < n; k++) {
        float t0 = l * (float)k / (float)n, t1 = l * (float)(k + 1) / (float)n, v[4][3]; const float o[4][2] = { { t0, -w }, { t0, w }, { t1, w }, { t1, -w } };
        for (int e = 0; e < 4; e++) { v[e][0] = ax + dx * o[e][0] - dz * o[e][1] * 0.5f; v[e][2] = az + dz * o[e][0] + dx * o[e][1] * 0.5f; v[e][1] = isle_y(v[e][0], v[e][2]) + up; }
        prop_quad(v[0], v[1], v[2], v[3], rgb, 1);
    }
}
static void isle_bones(float x, float z, float way, float size) {      /* something very big came here to die */
    static const float B[3] = { 0.86f, 0.83f, 0.74f }; float c = cosf(way), s = sinf(way);
    for (int k = 0; k < 7; k++) {
        float a = ((float)k - 3.0f) * 4.6f * size, w = size * (7.6f - 0.55f * (float)((k - 3) * (k - 3))), px = x + c * a, pz = z + s * a, y = isle_y(px, pz) - 0.4f;
        for (int e = -1; e <= 1; e += 2) { float lx = px, ly = y, lz = pz; for (int i = 0; i <= 5; i++) { float t = 0.25f + 2.5f * (float)i / 5.0f, o = (float)e * w * sinf(t) * 0.86f, h = w * (1.0f - cosf(t)) * 0.80f, nx = px - s * o + c * h * 0.12f, nz = pz + c * o + s * h * 0.12f, ny = y + h; if (i) isle_spar(lx, ly, lz, nx, ny, nz, size * (0.62f - 0.08f * (float)i), size * (0.54f - 0.08f * (float)i), 5, B[0], B[1], B[2]); lx = nx; ly = ny; lz = nz; } }
        prop_box(px, y + 0.5f, pz, 2.6f * size, 1.6f * size, 1.6f * size, s, c, B[0], B[1], B[2], 1);
    }
    float hx = x + c * 20.5f * size, hz = z + s * 20.5f * size, hy = isle_y(hx, hz); prop_clump(hx, hy + 2.6f * size, hz, 4.4f * size, 0xB0E5u, 1, 0, B); isle_spar(hx + c * 3.0f * size, hy + 1.6f * size, hz + s * 3.0f * size, hx + c * 10.5f * size, hy + 0.4f, hz + s * 10.5f * size, 1.7f * size, 0.5f * size, 6, B[0], B[1], B[2]);
    for (int e = -1; e <= 1; e += 2) prop_clump(hx + c * 2.6f * size - s * 2.7f * size * (float)e, hy + 3.4f * size, hz + s * 2.6f * size + c * 2.7f * size * (float)e, 1.25f * size, 0xE7Eu, 0, 0, ICON_DARK);
}
static void isle_at_base(const BigoIsle *q, float u, float up, float v, float out[3]) { bigo_isle_at(q, u, v, &out[0], &out[2]); out[1] = (q->pads ? q->pad[0].y : 0) + up; }
static void isle_haven(const BigoIsle *q, float d, float night, float s) {
    float p[3], a[3], b[3]; isle_at_base(q, 18.0f, 24.6f, -18.0f, p); if (d < 900.0f) isle_flag(p[0], p[1], p[2], 13.0f, 8.4f, s);
    if (d > 420.0f) return;
    isle_fire(q->fx, q->fy, q->fz, 2.1f, s); for (int k = 0; k < 10; k++) { float t = 0.6283f * (float)k; static const float ST[3] = { 0.36f, 0.35f, 0.34f }; prop_clump(q->fx + cosf(t) * 3.3f, q->fy + 0.3f, q->fz + sinf(t) * 3.3f, 0.75f, (unsigned)k * 77u, 0, 0, ST); }
    isle_spar(q->fx - 1.6f, q->fy + 0.3f, q->fz - 1.0f, q->fx + 1.6f, q->fy + 0.6f, q->fz + 1.0f, 0.42f, 0.36f, 6, 0.22f, 0.15f, 0.10f); isle_spar(q->fx + 1.4f, q->fy + 0.3f, q->fz - 1.3f, q->fx - 1.4f, q->fy + 0.7f, q->fz + 1.3f, 0.42f, 0.36f, 6, 0.20f, 0.14f, 0.10f);
    /* lanterns along the hall's front, and by each door */
    static const float at[8][3] = { { -18.4f, 8.2f, 24.0f }, { -6.4f, 8.2f, 24.0f }, { 6.4f, 8.2f, 24.0f }, { 18.4f, 8.2f, 24.0f }, { -35.2f, 8.0f, 22.0f }, { 35.2f, 8.0f, 12.0f }, { -19.4f, 8.0f, -33.6f }, { 31.6f, 8.0f, -32.6f } };
    for (int k = 0; k < 8; k++) { isle_at_base(q, at[k][0], at[k][1] - 1.4f, at[k][2], p); prop_box(p[0], p[1], p[2], 0.9f, 1.3f, 0.9f, 0, 1, 0.72f + 0.28f * night, 0.56f + 0.26f * night, 0.26f + 0.16f * night, night < 0.3f); prop_box(p[0], p[1] + 0.8f, p[2], 1.2f, 0.3f, 1.2f, 0, 1, 0.16f, 0.14f, 0.12f, 1); }
    /* a net hung up to dry, a boat somebody is mending */
    isle_at_base(q, -30.0f, 0, -14.0f, a); isle_at_base(q, -42.0f, 0, -20.0f, b); static const float NET[3] = { 0.45f, 0.42f, 0.32f };
    isle_spar(a[0], a[1] - 0.5f, a[2], a[0], a[1] + 7.0f, a[2], 0.3f, 0.25f, 5, 0.40f, 0.31f, 0.22f); isle_spar(b[0], b[1] - 0.5f, b[2], b[0], b[1] + 7.0f, b[2], 0.3f, 0.25f, 5, 0.40f, 0.31f, 0.22f);
    for (int k = 0; k <= 8; k++) { float t = (float)k / 8.0f, sag = 1.6f * 4.0f * t * (1 - t), x = a[0] + (b[0] - a[0]) * t, z = a[2] + (b[2] - a[2]) * t; prop_line(x, a[1] + 6.8f - sag, z, x + 0.2f, a[1] + 1.4f - sag * 0.3f, z, NET); if (k < 8) for (int e = 0; e < 5; e++) { float t2 = (float)(k + 1) / 8.0f, s2 = 1.6f * 4.0f * t2 * (1 - t2), f = (float)e / 4.0f; prop_line(x, a[1] + (6.8f - sag) * (1 - f) + (1.4f - sag * 0.3f) * f, z, a[0] + (b[0] - a[0]) * t2, a[1] + (6.8f - s2) * (1 - f) + (1.4f - s2 * 0.3f) * f, a[2] + (b[2] - a[2]) * t2, NET); } }
    BuggyState hull; memset(&hull, 0, sizeof hull); hull.active = 1; hull.boat = 1; hull.health = 100; hull.livery = 3 + (int)(q->h % 5u); isle_at_base(q, 14.0f, 3.1f, -44.0f, p); hull.x = p[0]; hull.y = p[1] + 1.4f; hull.z = p[2]; hull.yaw = 24.0f; hull.roll = 7.0f; if (d < 200.0f) { water_boat(&hull, d); prop_box(p[0], p[1] - 2.4f, p[2], 5.6f, 1.6f, 0.9f, 0.4f, 0.91f, 0.42f, 0.33f, 0.24f, 1); }
}
static void isle_wreck(const BigoIsle *q, float d, float s) {
    const float K = q->sy, w = (float)q->sway, X = q->sx; float Z = q->sz; static const float RAG[3] = { 0.72f, 0.67f, 0.56f }, RAG2[3] = { 0.62f, 0.57f, 0.47f }; if (d > 900.0f) return;
    #define A_(V) (Z + w * (V))
    isle_spar(X - 11.0f, K + 30.0f, A_(10.4f), X + 11.0f, K + 28.4f, A_(10.4f), 0.55f, 0.5f, 6, 0.36f, 0.28f, 0.20f);                       /* the yard, and what is left of its sail */
    static const float R[6][4] = { { -10.0f, -6.6f, 13.0f, 9.0f }, { -6.4f, -3.2f, 15.6f, 14.0f }, { -3.0f, 0.4f, 9.6f, 11.6f }, { 0.8f, 4.0f, 14.6f, 12.4f }, { 4.4f, 7.0f, 7.0f, 9.4f }, { 7.2f, 10.2f, 12.0f, 8.0f } };
    for (int k = 0; k < 6; k++) {
        float y0 = K + 29.8f - (R[k][0] + 11.0f) * 0.073f, y1 = K + 29.8f - (R[k][1] + 11.0f) * 0.073f, b0 = 1.2f * sinf(s * 1.1f + (float)k * 0.7f) + 1.4f, b1 = 1.2f * sinf(s * 1.1f + (float)(k + 1) * 0.7f) + 1.4f;
        float a[3] = { X + R[k][0], y0, A_(10.4f) }, b[3] = { X + R[k][1], y1, A_(10.4f) }, m0[3] = { X + R[k][0], y0 - R[k][2] * 0.5f, A_(10.4f + b0) }, m1[3] = { X + R[k][1], y1 - R[k][3] * 0.5f, A_(10.4f + b1) }, e0[3] = { X + R[k][0] + 0.4f, y0 - R[k][2], A_(10.4f + b0 * 0.8f) }, e1[3] = { X + R[k][1] - 0.5f, y1 - R[k][3], A_(10.4f + b1 * 0.7f) };
        isle_sheet(a, b, m1, m0, k & 1 ? RAG : RAG2); isle_sheet(m0, m1, e1, e0, k & 1 ? RAG2 : RAG);
    }
    isle_spar(X + 3.0f, K + 15.0f, A_(-22.0f), X - 19.0f, K + 9.0f, A_(5.0f), 1.0f, 0.6f, 7, 0.42f, 0.33f, 0.24f);                                 /* the mast that came down across the break */
    isle_spar(X, K + 17.0f, A_(64.0f), X, K + 27.0f, A_(88.0f), 0.95f, 0.45f, 7, 0.42f, 0.33f, 0.24f);                                                  /* the bowsprit */
    static const float INK[3] = { 0.10f, 0.09f, 0.08f }; for (int e = -1; e <= 1; e += 2) { prop_line(X, K + 34.0f, A_(10.4f), X + 13.0f * (float)e, K + 16.0f, A_(2.0f), INK); prop_line(X, K + 34.0f, A_(10.4f), X + 12.0f * (float)e, K + 16.0f, A_(24.0f), INK); } prop_line(X, K + 34.0f, A_(10.4f), X, K + 26.4f, A_(86.0f), INK);
    if (d > 420.0f) return;
    for (int k = 0; k < 6; k++) for (int e = -1; e <= 1; e += 2) {      /* her guns; her ribs, where she broke */
        static const float g[6] = { -43.0f, -30.0f, -19.0f, 15.0f, 26.0f, 38.0f }; float hw = k == 0 ? 11.6f : k == 5 ? 9.8f : 12.2f, x = X + (float)e * hw; if (e > 0 && k == 4) continue;
        prop_box(x + (float)e * 0.75f, K + 9.4f, A_(g[k]), 0.2f, 2.4f, 2.6f, 0, 1, 0.07f, 0.06f, 0.06f, 0); isle_spar(x - (float)e * 0.4f, K + 9.2f, A_(g[k]), x + (float)e * 2.6f, K + 9.5f, A_(g[k]), 0.72f, 0.60f, 8, 0.13f, 0.13f, 0.14f);
    }
    for (int k = 0; k < 5; k++) for (int e = -1; e <= 1; e += 2) { float a = -10.6f + 4.2f * (float)k, h = 6.0f + 3.6f * fabsf((float)k - 2.0f); isle_spar(X + 5.0f * (float)e, K - 0.6f, A_(a), X + (float)e * 11.6f, K + 3.4f, A_(a), 0.62f, 0.55f, 5, 0.34f, 0.27f, 0.20f); isle_spar(X + (float)e * 11.6f, K + 3.4f, A_(a), X + (float)e * 12.8f, K + 3.4f + h, A_(a), 0.55f, 0.34f, 5, 0.34f, 0.27f, 0.20f); }
    #undef A_
}
static void isle_post(const BigoIsle *q, float d, float night, float s) {
    static const float PAINT[3] = { 0.92f, 0.90f, 0.82f }, WIRE[3] = { 0.55f, 0.57f, 0.60f }; const float b = q->pad[0].y; float p[3], r[3]; if (d > 800.0f) return;
    isle_at_base(q, 47.0f, 44.0f, 6.0f, p); if (fmodf(s, 1.6f) < 0.8f) prop_box(p[0], p[1] + 0.6f, p[2], 1.6f, 1.4f, 1.6f, 0, 1, 1.0f, 0.16f, 0.12f, 0); for (int k = 0; k < 4; k++) { isle_at_base(q, 47.0f + (k & 1 ? 14.0f : -14.0f), 0, 6.0f + (k & 2 ? 14.0f : -14.0f), r); prop_line(p[0], b + 40.0f, p[2], r[0], b, r[2], WIRE); }
    if (d > 420.0f) return;
    static const float H[3][4] = { { -7.0f, -4.4f, -9.0f, 9.0f }, { 4.4f, 7.0f, -9.0f, 9.0f }, { -4.4f, 4.4f, -1.3f, 1.3f } };
    for (int k = 0; k < 3; k++) { float a[3], c[3]; isle_at_base(q, -6.0f + H[k][0], 0.19f, -4.0f + H[k][2], a); isle_at_base(q, -6.0f + H[k][1], 0.19f, -4.0f + H[k][3], c); float v[4][3] = { { a[0], a[1], c[2] }, { c[0], a[1], c[2] }, { c[0], a[1], a[2] }, { a[0], a[1], a[2] } }; prop_quad(v[0], v[1], v[2], v[3], PAINT, 1); }
    for (int k = 0; k < 28; k++) { float a = 0.2244f * (float)k, e = 0.2244f * ((float)k + 0.72f), v[4][3]; const float o[4][2] = { { a, 12.6f }, { a, 13.6f }, { e, 13.6f }, { e, 12.6f } }; for (int i = 0; i < 4; i++) isle_at_base(q, -6.0f + cosf(o[i][0]) * o[i][1], 0.19f, -4.0f + sinf(o[i][0]) * o[i][1], v[i]); prop_quad(v[3], v[2], v[1], v[0], PAINT, 1); }
    /* wire on the walls */
    for (int side = 0; side < 4; side++) { int n = side < 2 ? 27 : 22; float L = side < 2 ? 108.0f : 88.0f; for (int k = 0; k < n; k++) { float t0 = -L * 0.5f + L * (float)k / (float)n, t1 = t0 + L / (float)n, m = (t0 + t1) * 0.5f, v[3][3]; if (side == 2 && fabsf(m) < 6.0f) continue; const float at[3][2] = { { t0, 9.7f }, { m, 11.3f }, { t1, 9.7f } }; for (int i = 0; i < 3; i++) isle_at_base(q, side < 2 ? at[i][0] : side == 2 ? -54.0f : 54.0f, at[i][1], side < 2 ? (side ? 44.0f : -44.0f) : at[i][0], v[i]); prop_line(v[0][0], v[0][1], v[0][2], v[1][0], v[1][1], v[1][2], WIRE); prop_line(v[1][0], v[1][1], v[1][2], v[2][0], v[2][1], v[2][2], WIRE); prop_line(v[0][0], v[0][1] + 1.0f, v[0][2], v[2][0], v[2][1] + 1.0f, v[2][2], WIRE); } }
    for (int k = 0; k < 4; k++) { isle_at_base(q, k & 1 ? 50.0f : -50.0f, 0, k & 2 ? -40.0f : 26.0f, p); prop_post(p[0], b, b + 17.0f, p[2], 0.35f, 0.25f, 6, 0.32f, 0.33f, 0.35f); prop_box(p[0], b + 17.2f, p[2], 3.4f, 1.2f, 1.0f, 0, 1, 0.70f + 0.30f * night, 0.70f + 0.28f * night, 0.62f + 0.30f * night, night < 0.3f); }
}
/* grass and ferns round you: where they are is worked out when you have gone a little way */
typedef struct { float x, y, z, s; unsigned h; unsigned char fern; } Tuft;
static Tuft g_tuft[900]; static int g_tufts; static float g_tuft_x = 1e9f, g_tuft_z; static unsigned g_tuft_key;
static void isle_grass(const float *cam, float s) {
    if (hypotf(cam[0] - g_tuft_x, cam[2] - g_tuft_z) > 12.0f || g_tuft_key != g_bigo_city.key) {
        g_tuft_x = cam[0]; g_tuft_z = cam[2]; g_tuft_key = g_bigo_city.key; g_tufts = 0; const float S = 5.4f; int gx = (int)floorf(cam[0] / S), gz = (int)floorf(cam[2] / S);
        for (int j = -19; j <= 19; j++) for (int i = -19; i <= 19 && g_tufts < 900; i++) {
            if (i * i + j * j > 19 * 19) continue; unsigned h = (unsigned)(gx + i) * 73856093u ^ (unsigned)(gz + j) * 19349663u ^ g_bigo_city.seed; h ^= h >> 13; h *= 2654435761u; h ^= h >> 15;
            float x = ((float)(gx + i) + (float)(h & 63u) / 64.0f) * S, z = ((float)(gz + j) + (float)(h >> 6 & 63u) / 64.0f) * S; const BigoIsle *q = bigo_isle_on(&g_bigo_city, x, z); if (!q) continue; float y = isle_y(x, z); if (y < 3.2f) continue;
            float st = hypotf(isle_y(x + 2, z) - isle_y(x - 2, z), isle_y(x, z + 2) - isle_y(x, z - 2)) * 0.25f; if (bigo_isle_skin(&g_bigo_city, q, x, z, y, st) != BIGO_SKIN_GREEN || (q->pads && hypotf(x - q->pad[0].x, z - q->pad[0].z) < q->pad[0].r * 0.94f)) continue; if (q->kind == BIGO_ISLE_CAY && h >> 12 & 1u) continue;
            Tuft *t = &g_tuft[g_tufts++]; t->x = x; t->y = y; t->z = z; t->h = h; t->s = 0.8f + 0.7f * (float)(h >> 13 & 15u) / 15.0f; t->fern = q->kind == BIGO_ISLE_WOOD && h >> 17 & 1u;
        }
    }
    for (int k = 0; k < g_tufts; k++) {
        const Tuft *t = &g_tuft[k]; float d = hypotf(t->x - cam[0], t->z - cam[2]); if (d > 98.0f || d < 1.6f || !prop_seen(t->x, t->y + 1.0f, t->z, 3.0f)) continue; float in = d > 78.0f ? (98.0f - d) / 20.0f : 1.0f; int n = t->fern ? 7 : d < 45.0f ? 6 : 4;
        float tone = 0.84f + 0.32f * prop_deal(t->h, 3); const float lo[3] = { (t->fern ? 0.16f : 0.30f) * tone, (t->fern ? 0.30f : 0.38f) * tone, (t->fern ? 0.15f : 0.15f) * tone }, hi[3] = { (t->fern ? 0.30f : 0.62f) * tone, (t->fern ? 0.52f : 0.68f) * tone, (t->fern ? 0.22f : 0.30f) * tone }; float a[3], b[3]; prop_shade(0, 1, 0, lo, a); prop_shade(0, 1, 0, hi, b);
        for (int e = 0; e < n; e++) {
            float r = 6.2832f * ((float)e + prop_deal(t->h, 10 + e)) / (float)n, c = cosf(r), q = sinf(r), len = (t->fern ? 1.8f : 0.42f) * t->s * in, tall = (t->fern ? 0.90f : 0.62f) * t->s * in * (0.7f + 0.5f * prop_deal(t->h, 20 + e)), w = t->fern ? 0.26f : 0.09f, sway = 0.11f * sinf(s * 1.7f + t->x * 0.2f + t->z * 0.13f) * (t->fern ? 0.5f : 1.0f);
            float p0[3] = { t->x + c * 0.2f - q * w, t->y - 0.1f, t->z + q * 0.2f + c * w }, p1[3] = { t->x + c * 0.2f + q * w, t->y - 0.1f, t->z + q * 0.2f - c * w }, m[3] = { t->x + c * len * 0.55f + sway * 0.5f, t->y + tall, t->z + q * len * 0.55f }, tip[3] = { t->x + c * len + sway, t->y + tall * (t->fern ? 0.62f : 1.12f), t->z + q * len };
            prop_tri(p0, p1, m, a, a, b); if (t->fern) { float m2[3] = { m[0] - q * w * 1.5f, m[1] - 0.2f, m[2] + c * w * 1.5f }, m3[3] = { m[0] + q * w * 1.5f, m[1] - 0.2f, m[2] - c * w * 1.5f }; prop_tri(p0, m2, m, a, b, b); prop_tri(p1, m, m3, a, b, b); prop_tri(m2, tip, m3, b, b, b); } else prop_tri(p0, m, tip, a, b, b);
        }
    }
}
static void isle_mark(const BigoIsle *q) {      /* X, and two sticks somebody tied together */
    static const float RED[3] = { 0.74f, 0.10f, 0.07f }; const float r = 3.5f; isle_strip(q->tx - r, q->tz - r, q->tx + r, q->tz + r, 1.3f, 0.10f, RED); isle_strip(q->tx - r, q->tz + r, q->tx + r, q->tz - r, 1.3f, 0.12f, RED);
}
/* you dig: sand flies. It is open: a chest in its hole, gold up to the lid */
static void isle_chest(float s, unsigned now_ms) {
    const BigoIsles *t = &g_bigo.isles; static const float DIRT[3] = { 0.42f, 0.32f, 0.20f }, SAND[3] = { 0.78f, 0.66f, 0.44f }, GOLD_[3] = { 1.0f, 0.78f, 0.22f };
    if (t->dig_ms && now_ms >= t->dig_ms) {
        float k = (float)(now_ms - t->dig_ms) * 0.001f; prop_clump(t->cx, t->cy - 1.5f + 0.2f * k, t->cz, 2.3f, 0xD16u, 0, 0, DIRT); prop_clump(t->cx + 3.6f, t->cy - 0.2f, t->cz + 1.0f, 0.5f + 0.45f * k, 0xD17u, 0, 0, SAND);
        for (int i = 0; i < 22; i++) { float p = fmodf(k * 1.9f + prop_deal(0xD1u, i), 1.0f), e = 6.2832f * prop_deal(0xD2u, i), r = 0.8f + 5.5f * p, h = 7.0f * p - 7.4f * p * p; float x = t->cx + cosf(e) * r, z = t->cz + sinf(e) * r, y = t->cy + 0.4f + h, w = 0.10f + 0.14f * prop_deal(0xD3u, i); if (h > -0.4f) prop_box(x, y, z, w, w, w, 0, 1, SAND[0], SAND[1], SAND[2], 1); }
    }
    if (!t->chest_ms || now_ms < t->chest_ms || now_ms - t->chest_ms > (unsigned)isle_chest_ms()) return;
    float k = (float)(now_ms - t->chest_ms) * 0.001f, up = k < 0.5f ? k * 2.0f : 1.0f, y = t->cy - 1.3f + 1.35f * up * (2.0f - up), open = k < 0.35f ? 0 : k > 0.95f ? 1 : (k - 0.35f) / 0.6f, x = t->cx, z = t->cz, left = (float)isle_chest_ms() * 0.001f - k; if (left < 1.0f) y -= (1.0f - left) * 3.0f;
    prop_clump(x, t->cy - 1.75f, z, 2.3f, 0xD16u, 0, 0, DIRT); prop_clump(x + 3.0f, t->cy - 0.3f, z + 0.9f, 1.2f, 0xD17u, 0, 0, SAND); prop_clump(x - 2.7f, t->cy - 0.35f, z - 1.6f, 0.95f, 0xD18u, 0, 0, SAND);
    BoatFrame q; float a = t->cyaw * 0.0174533f; q.o[0] = x; q.o[1] = y; q.o[2] = z; q.f[0] = -sinf(a); q.f[1] = 0; q.f[2] = -cosf(a); q.r[0] = cosf(a); q.r[1] = 0; q.r[2] = -sinf(a); q.u[0] = 0; q.u[1] = 1; q.u[2] = 0;      /* its front to whoever dug it up */
    boat_box(&q, -1.45f, 1.45f, 0, 1.1f, -0.85f, 0.85f, 0.42f, 0.27f, 0.15f); for (int e = -1; e <= 1; e++) boat_box(&q, 1.12f * (float)e - 0.13f, 1.12f * (float)e + 0.13f, 0, 1.14f, -0.90f, 0.90f, 0.80f, 0.62f, 0.24f); boat_box(&q, -0.26f, 0.26f, 0.62f, 1.12f, -0.97f, -0.85f, 0.86f, 0.70f, 0.30f);
    {   /* the lid, on its hinge at the back */
        BoatFrame l = q; float w = open * 1.85f, c = cosf(w), n = sinf(w); boat_at(&q, 0, 1.12f, 0.85f, l.o); for (int e = 0; e < 3; e++) { l.f[e] = -(-q.f[e] * c + q.u[e] * n); l.u[e] = q.u[e] * c + q.f[e] * n; }
        boat_box(&l, -1.48f, 1.48f, 0, 0.42f, -1.70f, 0, 0.48f, 0.31f, 0.17f); boat_box(&l, -1.30f, 1.30f, 0.42f, 0.62f, -1.45f, -0.25f, 0.45f, 0.29f, 0.16f); for (int e = -1; e <= 1; e++) boat_box(&l, 1.12f * (float)e - 0.13f, 1.12f * (float)e + 0.13f, 0.02f, 0.66f, -1.74f, 0.02f, 0.80f, 0.62f, 0.24f);
    }
    if (open > 0.3f) for (int i = 0; i < 30; i++) { float p[3], t_ = 0.8f + 0.2f * sinf(s * 5.0f + (float)i * 1.7f); boat_at(&q, -1.2f + 2.4f * prop_deal(0x601Du, i), 1.06f + 0.20f * prop_deal(0x601Fu, i), -0.65f + 1.3f * prop_deal(0x601Eu, i), p); prop_box(p[0], p[1], p[2], 0.34f, 0.08f, 0.34f, sinf((float)i), cosf((float)i), GOLD_[0] * t_, GOLD_[1] * t_, GOLD_[2] * t_, 0); }
    if (k > 0.35f && k < 2.2f) for (int i = 0; i < 40; i++) { float p = k - 0.35f - 0.5f * prop_deal(0x7Au, i), e = 6.2832f * prop_deal(0x7Bu, i), v = 2.0f + 3.4f * prop_deal(0x7Cu, i), h = 11.0f * p - 9.0f * p * p; if (p < 0 || h < -1.6f) continue; prop_box(x + cosf(e) * v * p, y + 1.1f + h, z + sinf(e) * v * p, 0.32f, 0.08f, 0.32f, sinf(p * 9.0f + (float)i), cosf(p * 9.0f + (float)i), GOLD_[0], GOLD_[1], GOLD_[2], 0); }
}
/* a bottle, bobbing, with something white in it */
static void isle_bottle(float x, float z, float s) {
    float y = bigo_wave_y(0, x, z, g_bigo.sea.sec), a = 0.5f * sinf(s * 1.3f + x), dx = 0.86f, dz = 0.5f, up = 0.42f + 0.2f * a; if (!prop_seen(x, y, z, 4.0f)) return;
    isle_spar(x, y + 0.1f, z, x + dx * 1.5f, y + 0.1f + up * 1.5f, z + dz * 1.5f, 0.52f, 0.50f, 8, 0.24f, 0.56f, 0.36f); isle_spar(x + dx * 1.5f, y + 0.1f + up * 1.5f, z + dz * 1.5f, x + dx * 2.0f, y + 0.1f + up * 2.0f, z + dz * 2.0f, 0.50f, 0.20f, 8, 0.24f, 0.56f, 0.36f);
    isle_spar(x + dx * 2.0f, y + 0.1f + up * 2.0f, z + dz * 2.0f, x + dx * 2.7f, y + 0.1f + up * 2.7f, z + dz * 2.7f, 0.20f, 0.19f, 7, 0.24f, 0.56f, 0.36f); isle_spar(x + dx * 2.6f, y + 0.1f + up * 2.6f, z + dz * 2.6f, x + dx * 2.95f, y + 0.1f + up * 2.95f, z + dz * 2.95f, 0.23f, 0.22f, 6, 0.72f, 0.52f, 0.32f);
    prop_box(x + dx * 0.8f, y + 0.62f + up * 0.8f, z + dz * 0.8f, 0.5f, 0.12f, 1.0f, 0.86f, 0.5f, 0.95f, 0.92f, 0.80f, 0);
    float g = 0.6f + 0.4f * sinf(s * 3.0f); for (int k = 0; k < 4; k++) { float e = 1.5708f * (float)k + s * 0.7f; prop_line(x + 0.8f, y + 2.6f, z + 0.4f, x + 0.8f + cosf(e) * 1.1f * g, y + 2.6f + sinf(e) * 1.1f * g, z + 0.4f + sinf(e) * 0.5f, GH_SPARK); }
}
static void isle_sos(const BigoIsle *q) {      /* somebody waited here for a while */
    static const char *const F[3] = { "111100111001111", "111101101101111", "111100111001111" }; static const float ST[3] = { 0.46f, 0.44f, 0.41f }; float x0 = q->jx1 + 7.0f, z0 = q->jz + (float)q->jway * -24.0f;
    for (int l = 0; l < 3; l++) for (int k = 0; k < 15; k++) if (F[l][k] == '1') { float x = x0 + 2.1f * (float)(k / 3), z = z0 + ((float)(l * 4 + k % 3) - 5.0f) * 2.1f, y = isle_y(x, z); if (y > 0.5f) prop_clump(x, y + 0.2f, z, 0.95f, q->h + (unsigned)(l * 15 + k), 0, 0, ST); }
}
static void city_isles_things(const RetroLightingState *lighting, const float *cam) {
    if (!city_water_here() || !g_bigo_city.isles || g_city_look_ready != 1) return;
    CityLookLight L; L.l = lighting; city_look_light(&L); city_ball_init(); prop_begin(&L, cam); float night = city_night(&L), s = (float)fmod(g_bigo.sea.sec, 3600.0); int a, b;
    isle_chest(s, g_bigo.now_ms); for (int k = 0; k < g_bigo.isles.bottles; k++) if (hypotf(g_bigo.isles.bottle[k].x - cam[0], g_bigo.isles.bottle[k].z - cam[2]) < 320.0f) isle_bottle(g_bigo.isles.bottle[k].x, g_bigo.isles.bottle[k].z, s); bigo_isle_cell(&g_bigo_city, cam[0], cam[2], &a, &b); int grass = 0;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        const BigoIsle *at = bigo_isle(&g_bigo_city, a + i, b + j); if (!at || !isle_here(at)) continue; BigoIsle keep = *at; const BigoIsle *q = &keep; float d = hypotf(q->x - cam[0], q->z - cam[2]), near_ = d - q->r * 1.3f;
        if (near_ < 40.0f) grass = 1; if (!prop_seen(q->x, 20.0f, q->z, q->reach + 40.0f)) continue;
        for (int k = 0, n = bigo_isle_stones(q); k < n; k++) { float x, y, z, r; unsigned h; float st[3]; if (!bigo_isle_stone_at(&g_bigo_city, q, k, &x, &y, &z, &r, &h) || !prop_seen(x, y, z, 5.0f)) continue; float e = hypotf(x - cam[0], z - cam[2]); if (e > 620.0f) continue; isle_ground(q->kind, BIGO_SKIN_STONE, st); for (int c = 0; c < 3; c++) st[c] *= 1.12f + 0.2f * prop_deal(h, 4); prop_clump(x, y + r * 0.25f, z, r, h, e < 110.0f, 0, st); if (h & 1u) prop_clump(x + r * 0.9f, y, z + (h & 2u ? r : -r) * 0.7f, r * 0.55f, h ^ 0x77u, 0, 0, st); }
        switch (q->kind) {
        case BIGO_ISLE_HAVEN: isle_haven(q, d, night, s); break;
        case BIGO_ISLE_WRECK: isle_wreck(q, d, s); break;
        case BIGO_ISLE_POST: isle_post(q, d, night, s); break;
        case BIGO_ISLE_ROCK: { BigoPier p; memset(&p, 0, sizeof p); float x, z; bigo_isle_at(q, 0, 6.0f, &x, &z); p.x1 = x + 9.0f; p.z = z; p.y = q->pad[0].y; water_lighthouse(&p, night); break; }
        case BIGO_ISLE_CAY: if (d < 420.0f) { if (q->h >> 26 & 1u) isle_sos(q); else isle_bones(q->x, q->z + 10.0f, 0.7f, 0.62f); } break;
        case BIGO_ISLE_PARK: if (d < 640.0f) {      /* a line of paint along the lip of the bowl, and a thin one half way up: one sees where it turns */
            static const float CREAM[3] = { 0.94f, 0.88f, 0.72f }, CORAL[3] = { 0.86f, 0.42f, 0.30f }; const float R[2] = { 51.4f, 38.0f };
            for (int e = 0; e < 2; e++) for (int k = 0; k < 90; k++) { const float a0 = 0.72f + 4.8432f * (float)k / 90.0f, a1 = 0.72f + 4.8432f * ((float)k + 1.04f) / 90.0f; isle_strip(q->bowx + cosf(a0) * R[e], q->bowz + sinf(a0) * R[e], q->bowx + cosf(a1) * R[e], q->bowz + sinf(a1) * R[e], e ? 0.35f : 0.9f, 0.09f, e ? CORAL : CREAM); }
            /* the walls: the curve itself, and the pipe along the top of it */
            static const float SKIN[4][3] = { { 0.66f, 0.65f, 0.62f }, { 0.84f, 0.50f, 0.39f }, { 0.38f, 0.62f, 0.62f }, { 0.94f, 0.87f, 0.68f } }, PIPE[3] = { 0.80f, 0.30f, 0.16f }; BigoVert v;
            for (int i = 0; bigo_isle_vert(q, i, &v); i++) {
                const int along = (int)(v.half / 9.0f) + 1; const float *rgb = SKIN[v.paint & 3];
                for (int u = 0; u < along; u++) {
                    const float u0 = -v.half + 2.0f * v.half * (float)u / (float)along, u1 = -v.half + 2.0f * v.half * (float)(u + 1) / (float)along; float c[2][11][3];
                    for (int e = 0; e < 2; e++) for (int a = 0; a <= 10; a++) { const float w = 0.1570796f * (float)a, o = v.r * (1.0f - sinf(w)), t = e ? u1 : u0; c[e][a][0] = v.x + v.nx * o + v.ax * t; c[e][a][1] = v.foot + v.r * (1.0f - cosf(w)) + 0.03f; c[e][a][2] = v.z + v.nz * o + v.az * t; }
                    for (int a = 0; a < 10; a++) { const float s = ((u + a / 2) & 1 ? 0.90f : 1.0f) * (1.04f - 0.016f * (float)a), sheet[3] = { rgb[0] * s, rgb[1] * s, rgb[2] * s }; prop_quad(c[0][a], c[1][a], c[1][a + 1], c[0][a + 1], sheet, 1); }      /* (in sheets, or one does not see that it curves) */
                    for (int a = 0; a < 6; a++) { float g[4][3]; for (int e = 0; e < 4; e++) { const float w = 1.0471976f * (float)(a + (e == 1 || e == 2)), t = e >= 2 ? u1 : u0; g[e][0] = v.x + v.nx * (0.02f + 0.16f * cosf(w)) + v.ax * t; g[e][1] = v.foot + v.r + 0.02f + 0.16f * sinf(w); g[e][2] = v.z + v.nz * (0.02f + 0.16f * cosf(w)) + v.az * t; } prop_quad(g[0], g[1], g[2], g[3], PIPE, 1); }
                }
            }
        } break;
        case BIGO_ISLE_CRATER: if (d < 520.0f) isle_bones(q->x - q->gap_z * q->r * 0.62f, q->z + q->gap_x * q->r * 0.62f, atan2f(q->gap_x, -q->gap_z) + 1.2f, 1.0f); break;
        default: break;
        }
        if (hypotf(q->tx - cam[0], q->tz - cam[2]) < 260.0f && !bigo_treasure_done(&g_bigo.isles, q->id)) isle_mark(q);
        /* the jetty's posts carry a light; and its board */
        if (d < 700.0f) { float x = q->jx0 + 2.2f, z = q->jz - (float)q->jway * (q->jwide * 0.5f - 1.0f); prop_post(x, q->jy, q->jy + 9.0f, z, 0.35f, 0.3f, 5, 0.34f, 0.27f, 0.20f); prop_box(x, q->jy + 9.3f, z, 1.0f, 1.3f, 1.0f, 0, 1, 0.72f + 0.28f * night, 0.56f + 0.26f * night, 0.26f + 0.16f * night, night < 0.3f); }
    }
    if (grass) isle_grass(cam, s);
    prop_flush(1.5f);
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {      /* what it is called, on a board where you land */
        const BigoIsle *at = bigo_isle(&g_bigo_city, a + i, b + j); if (!at || !isle_here(at) || hypotf(at->jx1 - cam[0], at->jz - cam[2]) > 240.0f) continue; BigoIsle q = *at; char name[48]; bigo_isle_name(&q, name, (int)sizeof name);
        float x = q.jx1 + 7.0f, z = q.jz + (float)q.jway * -8.6f, y = isle_y(x, z), w = (float)strlen(name) * 0.66f + 1.6f; prop_begin(&L, cam); for (int e = -1; e <= 1; e += 2) prop_box(x, y + 2.6f, z + (float)e * (w * 0.5f - 0.5f), 0.45f, 6.4f, 0.45f, 0, 1, 0.33f, 0.26f, 0.19f, 1); prop_box(x, y + 4.8f, z, 0.35f, 2.4f, w, 0, 1, 0.58f, 0.45f, 0.30f, 1); prop_flush(1.5f);
        BigoFrame f = { x - 0.24f, y, z, 3 }; lot_sign(&f, 0, 0, 4.45f, 0.11f, name, 0.16f, 0.11f, 0.08f);
    }
}
/* lights in the dark: over everything that is solid */
static void city_isles_glow(const RetroLightingState *lighting) {
    if (!city_water_here() || !g_bigo_city.isles || g_city_look_ready != 1) return;
    CityLookLight L; L.l = lighting; city_look_light(&L); float night = city_night(&L), cam[3], mv[16], s = (float)fmod(g_bigo.sea.sec, 3600.0); if (night < 0.15f) return; city_water_eye(cam); glGetFloatv(GL_MODELVIEW_MATRIX, mv); int a, b; bigo_isle_cell(&g_bigo_city, cam[0], cam[2], &a, &b);
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_FOG); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
    #define HALO(X, Y, Z, R_, CR, CG, CB, AL) do { glBegin(GL_TRIANGLE_FAN); glColor4f(CR, CG, CB, (AL) * night); glVertex3f(X, Y, Z); glColor4f(CR, CG, CB, 0.0f); for (int k_ = 0; k_ <= 16; k_++) { float e_ = 0.3926991f * (float)k_, c_ = cosf(e_) * (R_), s_ = sinf(e_) * (R_); glVertex3f((X) + mv[0] * c_ + mv[1] * s_, (Y) + mv[4] * c_ + mv[5] * s_, (Z) + mv[8] * c_ + mv[9] * s_); } glEnd(); } while (0)
    for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) {
        const BigoIsle *at = bigo_isle(&g_bigo_city, a + i, b + j); if (!at) continue; BigoIsle q = *at; float d = hypotf(q.x - cam[0], q.z - cam[2]), x, z; if (d > 2600.0f) continue; float fade = d < 900.0f ? 1.0f : 1.0f - (d - 900.0f) / 1700.0f;
        if (q.kind == BIGO_ISLE_HAVEN) { float f = 0.85f + 0.15f * sinf(s * 11.0f) * sinf(s * 7.3f); HALO(q.fx, q.fy + 3.0f, q.fz, 34.0f * f, 1.0f, 0.52f, 0.18f, 0.55f * fade); HALO(q.fx, q.fy + 2.6f, q.fz, 9.0f * f, 1.0f, 0.74f, 0.36f, 0.7f * fade); }
        if (d < 1400.0f) HALO(q.jx0 + 2.2f, q.jy + 9.3f, q.jz - (float)q.jway * (q.jwide * 0.5f - 1.0f), 5.0f, 1.0f, 0.74f, 0.36f, 0.6f * fade);
        if (q.kind == BIGO_ISLE_ROCK) {
            bigo_isle_at(&q, 0, 6.0f, &x, &z); float y = q.pad[0].y + 53.0f, t = (float)fmod(g_bigo.sea.sec, 9.0) * 0.6981317f + (float)(q.h & 7u);
            for (int e = 0; e < 2; e++) for (int f = 0; f < 2; f++) { float g = t + (float)e * 3.1415927f, c = cosf(g), n = sinf(g), w = 22.0f, F = 380.0f; glBegin(GL_TRIANGLES); glColor4f(1.0f, 0.92f, 0.66f, 0.20f * night * fade); glVertex3f(x + c * 3.0f, y, z + n * 3.0f); glColor4f(1.0f, 0.92f, 0.66f, 0.0f); if (f) { glVertex3f(x + c * F, y - w * 0.5f, z + n * F); glVertex3f(x + c * F, y + w * 0.5f, z + n * F); } else { glVertex3f(x + c * F - n * w, y, z + n * F + c * w); glVertex3f(x + c * F + n * w, y, z + n * F - c * w); } glEnd(); }
            HALO(x, y, z, 12.0f, 1.0f, 0.92f, 0.66f, 0.8f * fade);
        }
        if (q.kind == BIGO_ISLE_POST) {      /* somebody looks at the water with it */
            bigo_isle_at(&q, -44.0f, 34.0f, &x, &z); float y = q.pad[0].y + 25.0f, t = 3.14159f + 1.1f * sinf(s * 0.31f), c = cosf(t), n = sinf(t), F = 260.0f, w = 24.0f, drop = y - 2.0f; glBegin(GL_TRIANGLES); glColor4f(0.86f, 0.93f, 1.0f, 0.24f * night * fade); glVertex3f(x, y, z); glColor4f(0.86f, 0.93f, 1.0f, 0.02f); glVertex3f(x + c * F - n * w, y - drop, z + n * F + c * w); glVertex3f(x + c * F + n * w, y - drop, z + n * F - c * w); glEnd(); HALO(x, y, z, 7.0f, 0.86f, 0.93f, 1.0f, 0.7f * fade);
            bigo_isle_at(&q, 47.0f, 6.0f, &x, &z); if (fmodf(s, 1.6f) < 0.8f) HALO(x, q.pad[0].y + 44.6f, z, 8.0f, 1.0f, 0.16f, 0.10f, 0.8f * fade);
        }
        if (q.kind == BIGO_ISLE_WOOD && d < 420.0f) for (int k = 0; k < 26; k++) {      /* fireflies */
            float e = 6.2832f * prop_deal(q.h, 300 + k), r = q.r * 0.7f * prop_deal(q.h, 340 + k), fx = q.x + cosf(e) * r + 5.0f * sinf(s * 0.5f + (float)k), fz = q.z + sinf(e) * r + 5.0f * cosf(s * 0.41f + (float)k * 2.0f), on = sinf(s * 1.3f + (float)k * 1.7f); if (on < 0.1f) continue; HALO(fx, isle_y(fx, fz) + 4.0f + 2.0f * sinf(s * 0.8f + (float)k), fz, 1.1f, 0.80f, 1.0f, 0.36f, on);
        }
    }
    #undef HALO
    glPopAttrib();
}
#endif
