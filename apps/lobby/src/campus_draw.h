/* campus_draw.h -- NEWELL UNIVERSITY on the screen: the meshes of campus_mesh.h, made as you come near, lit again as the day goes, and what moves in it.
 *
 * Founder 2026-12-26: "we want a science center ... even better more art, more dining facilities, coffee shops, basically like a university campus".
 * What stands where is packages/world/bigo_campus.h's; the level's boxes of it are never drawn (material "campus": city_look_is_bark). Plain arrays, one call
 * a texture, which is what gl4es likes. A house is its outside until you are near it; then the windows clear and there are its rooms. */
#ifndef CAMPUS_DRAW_H
#define CAMPUS_DRAW_H
#include "campus_mesh.h"
#include <stddef.h>
#include "../../../packages/world/bigo_campus.h"
#include "../../../packages/world/bigo_ground.h"

#define CAMPUS_SEEN 1500.0f                /* from how far off there is anything of it */
#define CAMPUS_ROOMS 176.0f                /* from how near the windows begin to clear */
static CampusMesh g_cd_front[CAMPUS_HOUSES_MAX], g_cd_room[CAMPUS_HOUSES_MAX][11], g_cd_ground[CAMPUS_GROUNDS], g_cd_move[CAMPUS_MOVES];
static float g_cd_clear[CAMPUS_HOUSES_MAX]; static int g_cd_storey[CAMPUS_HOUSES_MAX];      /* what the panes of a front were last told: how clear, and from which storey */
static ProcTexture g_cd_tex[CTEX_ART]; static GLuint g_cd_sheet; static int g_cd_pictures, g_cd_tex_ready[CTEX_ART];
static int g_cd_tris;                       /* drawn last frame (SHANKPIT_CAMPUS_STATS=1 prints them) */

/* Kept on the card where it can keep them (OpenGL 1.5, and gl4es): a quarter of a million triangles are not to be sent every frame. Without, they are plain arrays */
#ifndef APIENTRY
#define APIENTRY
#endif
typedef void (APIENTRY *CdGen)(GLsizei, GLuint *); typedef void (APIENTRY *CdBind)(GLenum, GLuint); typedef void (APIENTRY *CdData)(GLenum, ptrdiff_t, const void *, GLenum); typedef void (APIENTRY *CdDel)(GLsizei, const GLuint *);
static CdGen cd_gen; static CdBind cd_bind; static CdData cd_data; static CdDel cd_del; static int g_cd_buffers = -1;
static int cd_buffers(void) {
    if (g_cd_buffers < 0) {
        cd_gen = (CdGen)(void *)SDL_GL_GetProcAddress("glGenBuffers"); cd_bind = (CdBind)(void *)SDL_GL_GetProcAddress("glBindBuffer"); cd_data = (CdData)(void *)SDL_GL_GetProcAddress("glBufferData"); cd_del = (CdDel)(void *)SDL_GL_GetProcAddress("glDeleteBuffers");
        const char *v = (const char *)glGetString(GL_VERSION); int major = 0, minor = 0; if (v) sscanf(v, "%d.%d", &major, &minor); g_cd_buffers = cd_gen && cd_bind && cd_data && cd_del && major * 10 + minor >= 15 && !getenv("SHANKPIT_CAMPUS_ARRAYS");
    }
    return g_cd_buffers;
}
static void cd_free(CampusMesh *t) { if (t->gl[0] && cd_buffers()) cd_del(2, t->gl); campus_mesh_free(t); }
static GLuint cd_texture(int kind) {
    if (kind == CTEX_ART) return g_cd_pictures ? g_cd_sheet : 0;
    return g_cd_tex_ready[kind] > 0 ? g_cd_tex[kind].tex_id : 0;
}
/* one texture, or two pictures, a frame. 1: there was one to make */
static int cd_make_texture(void) {
    for (int k = 1; k < CTEX_ART; k++) if (!g_cd_tex_ready[k]) {
        g_cd_tex_ready[k] = -1; if (!proc_tex_create(&g_cd_tex[k], CAMPUS_TEX, CAMPUS_TEX)) return 1;
        campus_art_texture(k, g_cd_tex[k].pixels); proc_tex_upload(&g_cd_tex[k]); free(g_cd_tex[k].pixels); g_cd_tex[k].pixels = NULL; g_cd_tex_ready[k] = 1; return 1;
    }
    if (g_cd_pictures >= CAMPUS_PICTURES) return 0;
    static unsigned char px[CAMPUS_PICTURE_PX * CAMPUS_PICTURE_PX * 4];
    if (!g_cd_sheet) {
        unsigned char *all = calloc(CAMPUS_SHEET * CAMPUS_SHEET, 4); if (!all) { g_cd_pictures = CAMPUS_PICTURES; return 0; } memset(all, 0x60, CAMPUS_SHEET * CAMPUS_SHEET * 4);
        glGenTextures(1, &g_cd_sheet); glBindTexture(GL_TEXTURE_2D, g_cd_sheet); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, CAMPUS_SHEET, CAMPUS_SHEET, 0, GL_RGBA, GL_UNSIGNED_BYTE, all); free(all);
    }
    glBindTexture(GL_TEXTURE_2D, g_cd_sheet); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (int k = 0; k < 2 && g_cd_pictures < CAMPUS_PICTURES; k++) { campus_art_picture(g_cd_pictures, px); glTexSubImage2D(GL_TEXTURE_2D, 0, g_cd_pictures % 5 * CAMPUS_PICTURE_PX, g_cd_pictures / 5 * CAMPUS_PICTURE_PX, CAMPUS_PICTURE_PX, CAMPUS_PICTURE_PX, GL_RGBA, GL_UNSIGNED_BYTE, px); g_cd_pictures++; }
    glBindTexture(GL_TEXTURE_2D, 0); return 1;
}
static void cd_part(CampusMesh *t, int part, int glass) {
    if (!t->ok) return;
    const char *base = (const char *)t->v; const unsigned short *in = t->i; int kept = cd_buffers();
    if (kept) {
        if (!t->gl[0]) { cd_gen(2, t->gl); cd_bind(0x8893 /* GL_ELEMENT_ARRAY_BUFFER */, t->gl[1]); cd_data(0x8893, (ptrdiff_t)((size_t)t->ni * sizeof *t->i), t->i, 0x88E4 /* GL_STATIC_DRAW */); t->fresh = 1; }
        cd_bind(0x8892 /* GL_ARRAY_BUFFER */, t->gl[0]); if (t->fresh) { cd_data(0x8892, (ptrdiff_t)((size_t)t->nv * sizeof *t->v), t->v, 0x88E8 /* GL_DYNAMIC_DRAW */); t->fresh = 0; } cd_bind(0x8893, t->gl[1]); base = NULL; in = NULL;
    }
    glVertexPointer(3, GL_FLOAT, sizeof(CampusVert), base + offsetof(CampusVert, x)); glTexCoordPointer(2, GL_FLOAT, sizeof(CampusVert), base + offsetof(CampusVert, u)); glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(CampusVert), base + offsetof(CampusVert, c));
    for (int k = glass ? CTEX_GLASS : 0; k < (glass ? CTEX_KINDS : CTEX_GLASS); k++) {
        int from = t->at[part][k], n = t->at[part][k + 1] - from; if (n <= 0) continue; GLuint tex = glass || k == CTEX_PLAIN ? 0 : cd_texture(k);
        if (tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex); } else glDisable(GL_TEXTURE_2D);
        glDrawElements(GL_TRIANGLES, n, GL_UNSIGNED_SHORT, in + from); g_cd_tris += n / 3;
    }
    if (kept) { cd_bind(0x8892, 0); cd_bind(0x8893, 0); }
}
static double cd_now(void) { return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency(); }

typedef struct { const BigoCampus *q; float G, u, v, y, dist[CAMPUS_HOUSES_MAX]; int in, storey; } CampusEye;
static int campus_eye(const float *cam, CampusEye *e) {
    e->q = g_bigo_city.built ? bigo_campus(&g_bigo_city) : NULL; if (!e->q) return 0;
    e->G = bigo_campus_y(&g_bigo_city); bigo_campus_uv(e->q, cam[0], cam[2], &e->u, &e->v); e->y = cam[1] - e->G; e->in = -1;
    float du = e->u < 0 ? -e->u : e->u > CAMPUS_SIZE ? e->u - CAMPUS_SIZE : 0, dv = e->v < 0 ? -e->v : e->v > CAMPUS_SIZE ? e->v - CAMPUS_SIZE : 0; if (du * du + dv * dv > CAMPUS_SEEN * CAMPUS_SEEN) return 0;
    for (int h = 0; h < bigo_campus_houses(); h++) { const CampusHouse *t = bigo_campus_house(h); du = e->u < t->u0 ? t->u0 - e->u : e->u > t->u1 ? e->u - t->u1 : 0; dv = e->v < t->v0 ? t->v0 - e->v : e->v > t->v1 ? e->v - t->v1 : 0; e->dist[h] = hypotf(du, dv); if (du <= 0 && dv <= 0 && e->y < CAMPUS_STOREY * (float)t->hi) e->in = h; }
    e->storey = (int)floorf((e->y - 0.4f) / CAMPUS_STOREY); return 1;
}
/* how far up and down the Helix' court you see its other storeys: a tablet draws three, everything else all of them */
#ifdef __ANDROID__
#define CAMPUS_UP 3
#else
#define CAMPUS_UP 9
#endif
/* how much of storey s of house h is wanted: 0 nothing, 1 its walls, 2 all of it */
static int cd_wanted(const CampusEye *e, int h, int s) {
    const CampusHouse *t = bigo_campus_house(h); if (s < t->lo || s >= t->hi || e->dist[h] > CAMPUS_ROOMS) return 0;
    if (e->in == h) { int d = abs(s - e->storey); return d == 0 ? 2 : d == 1 ? (s < 0 && e->storey == 0 ? 1 : 2) : h == CAMPUS_HELIX && d <= CAMPUS_UP ? 1 : 0; }
    if (e->in >= 0) return s == e->storey && e->dist[h] < 60.0f && s >= 0 ? 1 : 0;
    if (s < 0) return 0;
    int at = e->storey < 0 ? 0 : e->storey; return abs(s - at) <= 1 && !GEOMETRY_SIMPLE ? (e->dist[h] < 90.0f && s == at ? 2 : 1) : s == at ? 1 : 0;
}
static void cd_place(const CampusEye *e) {      /* its own directions, from here on */
    const float S = CAMPUS_SIZE; int t = e->q->turn; glPushMatrix(); glTranslatef(e->q->x0 + (t == 1 || t == 2 ? S : 0), e->G, e->q->z0 + (t == 2 || t == 3 ? S : 0)); glRotatef(-90.0f * (float)t, 0, 1, 0);
}
static int cd_see(const CampusEye *e, float u, float y, float v, float r) { float x, z; bigo_campus_at(e->q, u, v, &x, &z); return prop_seen(x, e->G + y, z, r); }

static void cd_helix(const CampusEye *e, const CityLookLight *L, float night, float s) {
    CampusMesh *m = &g_cd_move[CAMPUS_MOVE_HELIX]; const CampusHouse *h = bigo_campus_house(CAMPUS_HELIX); (void)e; if (!m->ok) campus_mesh_moving(m, CAMPUS_MOVE_HELIX); campus_mesh_light(m, L->lit, 0, night);
    glPushMatrix(); glTranslatef(h->u0 + 80.0f, 0, h->v0 + 60.0f); glRotatef(s * 11.0f, 0, 1, 0); cd_part(m, 0, 0); glPopMatrix();
}
/* what turns, swings and goes up and down */
static void cd_moving(const CampusEye *e, const CityLookLight *L, float night, float s) {
    #define MOVE(K, U, Y, V, DEG, AX, AZ) do { CampusMesh *m_ = &g_cd_move[K]; if (!m_->ok) campus_mesh_moving(m_, K); campus_mesh_light(m_, L->lit, 0, night); glPushMatrix(); glTranslatef(U, Y, V); if ((AX) != 0 || (AZ) != 0) glRotatef(DEG, AX, 0, AZ); else glRotatef(DEG, 0, 1, 0); cd_part(m_, 0, 0); glPopMatrix(); } while (0)
    const CampusHouse *h = bigo_campus_house(CAMPUS_HELIX); if (e->dist[CAMPUS_HELIX] < CAMPUS_ROOMS) cd_helix(e, L, night, s);
    h = bigo_campus_house(CAMPUS_LIBRARY); if (e->dist[CAMPUS_LIBRARY] < 90.0f) MOVE(CAMPUS_MOVE_GLOBE, h->u0 + 70.0f, 5.8f, h->v0 + 78.0f, s * 9.0f, 0, 0);
    h = bigo_campus_house(CAMPUS_ARTS); if (e->dist[CAMPUS_ARTS] < 90.0f) MOVE(CAMPUS_MOVE_MOBILE, h->u0 + 74.0f, 19.0f, h->v0 + 54.0f, s * 6.0f + 9.0f * sinf(s * 0.31f), 0, 0);
    h = bigo_campus_house(CAMPUS_OBSERVATORY); if (e->dist[CAMPUS_OBSERVATORY] < 90.0f) { float a = s * 0.075f; MOVE(CAMPUS_MOVE_STARS, h->u0 + 70.0f, 4.4f, h->v0 + 42.0f, s * 1.2f, 0, 0); if (e->in == CAMPUS_OBSERVATORY || e->dist[CAMPUS_OBSERVATORY] < 60.0f) MOVE(CAMPUS_MOVE_BOB, h->u0 + 70.0f, 28.4f - 0.4f, h->v0 + 110.0f, 19.0f * sinf(s * 1.02f), cosf(a), sinf(a)); }
    h = bigo_campus_house(CAMPUS_HELIX);
    /* the lifts: the Helix' eight as far as its court is seen, another house's when you are in it */
    for (int k = 0; k < CAMPUS_LIFTS; k++) { int lh = bigo_campus_lift_house(k), gate; float lu, lv, ly = g_bigo.campus.lift[k].y; if (lh == e->in ? fabsf(ly - CAMPUS_STOREY * (float)e->storey) > CAMPUS_STOREY * ((float)CAMPUS_UP + 0.5f) : lh != CAMPUS_HELIX || e->dist[lh] > 90.0f) continue; bigo_campus_lift_at(k, &lu, &lv, &gate); MOVE(CAMPUS_MOVE_CAR, lu, ly, lv, gate < 0 ? 180.0f : 0.0f, 0, 0); }
    if (e->dist[CAMPUS_HELIX] < 90.0f) {
        const BigoCampusLife *o = &g_bigo.campus; float u, v;
        if (e->in == CAMPUS_HELIX && e->storey <= 0) for (int k = 0; k < bigo_campus_golds(); k++) if (!(o->gold_bits >> k & 1u)) { bigo_campus_gold_at(k, &u, &v); MOVE(CAMPUS_MOVE_GOLD, u, -CAMPUS_STOREY, v, 0, 0, 0); }
    }
    #undef MOVE
}
/* a box in its own directions, among the city's props */
static void cd_box(const CampusEye *e, float u, float y, float v, float w, float h, float d, float r, float g, float b, int lit) { float x, z; bigo_campus_at(e->q, u, v, &x, &z); if (e->q->turn & 1) { float t = w; w = d; d = t; } prop_box(x, e->G + y, z, w, h, d, 0, 1, r, g, b, lit); }
/* water that jumps, gates that slide, fish. In the city's own places, after the meshes */
static void cd_alive(const CampusEye *e, float s, unsigned now_ms) {
    if (e->in < 0 && hypotf(e->u - 312.0f, e->v - 296.0f) < 260.0f) for (int k = 0; k < 96; k++) {      /* the fountain: sixteen jets in, one up */
        float p = fmodf(s * 0.9f + (float)(k / 16) / 6.0f + (float)(k % 16) * 0.013f, 1.0f), a = 0.3927f * (float)(k % 16), r = 12.0f - 8.5f * p, y = 2.4f + 22.0f * p - 19.0f * p * p; cd_box(e, 312.0f + r * cosf(a), y, 296.0f + r * sinf(a), 0.34f, 0.62f, 0.34f, 0.78f, 0.90f, 0.96f, 0);
    }
    if (e->in >= 0 && e->storey >= 0) for (int k = 0; k < CAMPUS_LIFTS; k++) {
        if (bigo_campus_lift_house(k) != e->in) continue;
        float u, v; int gate; bigo_campus_lift_at(k, &u, &v, &gate); u += 6.0f * (float)gate; const CampusLift *l = &g_bigo.campus.lift[k];
        for (int st = e->storey - 1; st <= e->storey + 1; st++) { if (st < 0 || st >= bigo_campus_house(e->in)->hi) continue; float shut = l->at == st ? 1.0f - l->open : 1.0f, y = CAMPUS_STOREY * (float)st;
            for (int side = -1; side <= 1; side += 2) { float mid = v + (float)side * (4.0f - 2.0f * shut); for (int b = 0; b < 5; b++) cd_box(e, u, y + 5.0f, mid + (float)(b - 2) * 0.95f * shut, 0.22f, 9.9f, 0.16f, 0.76f, 0.62f, 0.36f, 1); for (int b = 0; b < 3; b++) cd_box(e, u, y + 0.3f + 4.7f * (float)b, mid, 0.26f, 0.30f, 4.0f * shut, 0.76f, 0.62f, 0.36f, 1); }
            cd_box(e, u, y + 12.1f, v, 0.5f, 0.9f, 1.6f, 0.10f, 0.10f, 0.11f, 1); int lit = l->at == st; for (int o_ = -1; o_ <= 1; o_ += 2) cd_box(e, u + 0.3f * (float)o_, y + 12.1f, v, 0.1f, 0.5f, 0.5f, lit ? 0.40f : 1.0f, lit ? 1.0f : 0.66f, lit ? 0.52f : 0.24f, 0); }
    }
    if (e->dist[CAMPUS_LIFE] < 80.0f && (e->in == CAMPUS_LIFE || (e->in < 0 && e->storey <= 1))) {      /* the sea on the left: shoals, and what they keep away from */
        const CampusHouse *h = bigo_campus_house(CAMPUS_LIFE); const float cu = h->u0 + 34.0f, cv = h->v0 + 82.0f; float x, z, a = s * 0.33f, ax, az;
        for (int k = 0; k < 90; k++) { int shoal = k % 3; float t = s * (0.5f + 0.13f * (float)shoal) + (float)shoal * 2.1f - (float)(k / 3) * 0.055f, r = 11.0f + 3.6f * sinf(t * 1.7f + (float)shoal) + 1.6f * sinf((float)k * 2.4f), u = cu + r * cosf(t) * 1.2f, v = cv + r * sinf(t) * 1.2f, y = 4.2f + 2.3f * (float)shoal + 1.0f * sinf((float)k * 1.9f + s); static const float K[3][3] = { { 0.98f, 0.62f, 0.16f }, { 0.55f, 0.82f, 0.98f }, { 0.95f, 0.90f, 0.55f } };
            bigo_campus_at(e->q, u, v, &x, &z); bigo_campus_at(e->q, u - sinf(t), v + cosf(t), &ax, &az); float dx = ax - x, dz = az - z, w = 0.25f * sinf(s * 14.0f + (float)k); const float *c = K[shoal]; float n0[3] = { x + dx * 0.75f, e->G + y, z + dz * 0.75f }, up[3] = { x, e->G + y + 0.34f, z }, dn[3] = { x, e->G + y - 0.34f, z }, tl[3] = { x - dx * 0.55f, e->G + y, z - dz * 0.55f }, t1[3] = { x - dx * 1.0f + dz * w, e->G + y + 0.34f, z - dz * 1.0f - dx * w }, t2[3] = { t1[0], e->G + y - 0.34f, t1[2] }; prop_tri(n0, up, dn, c, c, c); prop_tri(up, tl, dn, c, c, c); prop_tri(tl, t1, t2, c, c, c); }
        float u = cu + 13.0f * cosf(a), v = cv + 13.0f * sinf(a); bigo_campus_at(e->q, u, v, &x, &z); bigo_campus_at(e->q, u - sinf(a), v + cosf(a), &ax, &az); bigo_shark_swims(x, e->G + 7.4f + 1.2f * sinf(s * 0.4f), z, atan2f(ax - x, az - z) * 57.29578f, 12.0f, 5.0f, now_ms);
        for (int k = 0; k < 26; k++) { float p = fmodf(s * 0.22f + prop_deal(0xB0Bu, k), 1.0f); cd_box(e, cu + (prop_deal(0xB1Bu, k % 5) - 0.5f) * 34.0f + 0.4f * sinf(s * 3 + (float)k), 1.4f + 11.4f * p, cv + (prop_deal(0xB2Bu, k % 5) - 0.5f) * 34.0f, 0.16f, 0.16f, 0.16f, 0.85f, 0.97f, 1.0f, 0); }
    }
    prop_flush(1.5f);
}
/* the water of the tank and its panes, after what swims in it */
static void cd_tank(const CampusEye *e) {
    if (e->dist[CAMPUS_LIFE] > 90.0f) return; const CampusHouse *h = bigo_campus_house(CAMPUS_LIFE); const float a0 = h->u0 + 12.0f, a1 = h->u0 + 56.0f, b0 = h->v0 + 60.0f, b1 = h->v0 + 104.0f, y0 = 1.1f, y1 = 13.0f;
    glDisable(GL_TEXTURE_2D); glBegin(GL_QUADS); glColor4f(0.10f, 0.48f, 0.62f, 0.34f);
    glVertex3f(a0, y0, b0); glVertex3f(a1, y0, b0); glVertex3f(a1, y1, b0); glVertex3f(a0, y1, b0); glVertex3f(a0, y0, b1); glVertex3f(a1, y0, b1); glVertex3f(a1, y1, b1); glVertex3f(a0, y1, b1); glVertex3f(a0, y0, b0); glVertex3f(a0, y0, b1); glVertex3f(a0, y1, b1); glVertex3f(a0, y1, b0); glVertex3f(a1, y0, b0); glVertex3f(a1, y0, b1); glVertex3f(a1, y1, b1); glVertex3f(a1, y1, b0);
    glColor4f(0.62f, 0.92f, 0.96f, 0.40f); glVertex3f(a0, 12.4f, b0); glVertex3f(a1, 12.4f, b0); glVertex3f(a1, 12.4f, b1); glVertex3f(a0, 12.4f, b1); glEnd();
}
/* The Helix' black marble is polished: the storey you stand on, the one over it and the helix once more, upside down under the floor, wherever that is what you see
 * (a stencil says where) and a quarter as bright. Not with GEOMETRY: SIMPLE, not where the window has no stencil (Android), and not where glBlendColor is missing. */
#ifndef __ANDROID__
typedef void (APIENTRY *CdBlendColor)(GLfloat, GLfloat, GLfloat, GLfloat);
static void cd_shine(const CampusEye *e, const CityLookLight *L, float night, float s) {
    static int bits = -1; static CdBlendColor blend; if (bits < 0) { GLint n = 0; glGetIntegerv(GL_STENCIL_BITS, &n); bits = n; if (getenv("SHANKPIT_CAMPUS_STATS")) printf("[campus] %d bits of stencil\n", n); { void *p = SDL_GL_GetProcAddress("glBlendColor"); memcpy(&blend, &p, sizeof blend); } if (getenv("SHANKPIT_CAMPUS_NO_SHINE")) bits = 0; }
    if (bits < 1 || !blend || GEOMETRY_SIMPLE || e->in != CAMPUS_HELIX || e->storey < 0) return;
    CampusMesh *t = &g_cd_room[CAMPUS_HELIX][e->storey + 1], *over = e->storey < 8 ? &g_cd_room[CAMPUS_HELIX][e->storey + 2] : NULL; float y0 = CAMPUS_STOREY * (float)e->storey + 0.05f; if (!t->ok || t->at[CAMPUS_PART_SHINE][CTEX_KINDS] <= t->at[CAMPUS_PART_SHINE][0]) return;
    glPushAttrib(GL_ALL_ATTRIB_BITS); glDisable(GL_BLEND); glEnable(GL_STENCIL_TEST); glStencilMask(0xFF); glClearStencil(0); glClear(GL_STENCIL_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-0.6f, -1.2f); glColorMask(0, 0, 0, 0);
    glStencilFunc(GL_ALWAYS, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); cd_part(t, CAMPUS_PART_SHINE, 0);      /* where it is seen */
    glStencilFunc(GL_EQUAL, 1, 0xFF); glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP); glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE); glDepthRange(1, 1); cd_part(t, CAMPUS_PART_SHINE, 0); glDepthRange(0, 1);      /* and nothing in it yet */
    glPushMatrix(); glTranslatef(0, 2 * y0, 0); glScalef(1, -1, 1); const GLdouble up[4] = { 0, 1, 0, -(double)y0 - 0.03 }; glClipPlane(GL_CLIP_PLANE0, up); glEnable(GL_CLIP_PLANE0); glDisable(GL_POLYGON_OFFSET_FILL);
    for (int pass = 0; pass < 2; pass++) {      /* what is nearest first, then its colours over the marble's */
        if (pass) { glColorMask(1, 1, 1, 1); glDepthMask(GL_FALSE); glEnable(GL_BLEND); blend(0.25f, 0.25f, 0.27f, 0.25f); glBlendFunc(0x8001 /* GL_CONSTANT_COLOR */, GL_ONE); glDepthFunc(GL_LEQUAL); } else glDepthFunc(GL_LESS);
        cd_part(t, CAMPUS_PART_ROOM, 0); cd_part(t, CAMPUS_PART_THINGS, 0); if (over && over->ok) cd_part(over, CAMPUS_PART_ROOM, 0); cd_helix(e, L, night, s);
    }
    glDisable(GL_CLIP_PLANE0); glPopMatrix();
    glColorMask(0, 0, 0, 0); glDisable(GL_BLEND); glDepthMask(GL_TRUE); glDepthFunc(GL_ALWAYS); glEnable(GL_POLYGON_OFFSET_FILL); cd_part(t, CAMPUS_PART_SHINE, 0);      /* the floor is where it was */
    glPopAttrib();
}
#endif
static void campus_draw(const RetroLightingState *lighting, const float *cam) {
    CampusEye e; if (!city_here() || g_city_look_ready != 1 || phys_scene_id != SCENE_CUSTOM_LEVEL || !campus_eye(cam, &e)) return;
    CityLookLight L; L.l = lighting; city_look_light(&L); prop_begin(&L, cam); float night = city_night(&L), s = (float)(SDL_GetTicks() % 3600000u) * 0.001f; double t0 = cd_now(); g_cd_tris = 0;
    /* a few milliseconds a frame for what is not made yet: the rooms you are about to be in first */
    #define TIME (cd_now() - t0 < 6.0)
    int nh = bigo_campus_houses(), first = 1;
    for (int d = 0; d < 11 && (first || TIME); d++) for (int h = 0; h < nh; h++) for (int side = 0; side < 2; side++) { const CampusHouse *t = bigo_campus_house(h); int st = (e.storey < 0 && e.in != h ? 0 : e.storey) + (side ? -d : d); if (st < t->lo || st >= t->hi || g_cd_room[h][st + 1].ok || !cd_wanted(&e, h, st)) continue; if (first || TIME) { campus_mesh_storey(&g_cd_room[h][st + 1], h, st); first = 0; } }
    for (int k = 0; k < CAMPUS_GROUNDS; k++) if (!g_cd_ground[k].ok && (first || TIME)) { campus_mesh_grounds(&g_cd_ground[k], k); first = 0; }
    for (int h = 0; h < nh; h++) if (!g_cd_front[h].ok && (first || TIME)) { campus_mesh_front(&g_cd_front[h], h); g_cd_clear[h] = -1; first = 0; }
    if (first || TIME) cd_make_texture();
    for (int h = 0; h < nh; h++) if (e.dist[h] > 700.0f) for (int k = 0; k < 11; k++) if (g_cd_room[h][k].ok) cd_free(&g_cd_room[h][k]);      /* and put away again */
    /* the panes of the fronts: like a mirror from afar, nothing at all from near by, where there is a room behind them */
    int lit = 0;
    for (int h = 0; h < nh; h++) {
        CampusMesh *t = &g_cd_front[h]; if (!t->ok) continue; float c = e.dist[h] >= CAMPUS_ROOMS ? 0 : e.dist[h] < CAMPUS_ROOMS - 60.0f ? 1 : (CAMPUS_ROOMS - e.dist[h]) / 60.0f; int from = e.storey < 0 ? 0 : e.storey; if (e.in >= 0 && e.in != h && e.dist[h] > 60.0f) c = 0; c = floorf(c * 16.0f) / 16.0f;
        if (lit < 3 || t->lit[0] < 0) lit += campus_mesh_light(t, L.lit, e.q->turn, night);
        if (c == g_cd_clear[h] && from == g_cd_storey[h]) continue;
        g_cd_clear[h] = c; g_cd_storey[h] = from; for (int k = 0; k < t->nv; k++) if (t->m[k].kind == 4) { int st = (int)floorf((t->v[k].y - 0.01f) / CAMPUS_STOREY); if (h == CAMPUS_ARTS && t->v[k].y > CAMPUS_STOREY * 2 - 2) continue; int near_ = e.in == h ? 1 : cd_wanted(&e, h, st) > 0; t->v[k].c[3] = (unsigned char)(235.0f * (near_ ? 1 - c : 1)); } t->fresh = 1;
    }
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_POLYGON_BIT | GL_DEPTH_BUFFER_BIT); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); cd_place(&e);
    if (e.storey >= -1) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f, -2.0f); if (g_cd_ground[0].ok) { if (lit < 3 || g_cd_ground[0].lit[0] < 0) lit += campus_mesh_light(&g_cd_ground[0], L.lit, e.q->turn, night); cd_part(&g_cd_ground[0], 0, 0); } glDisable(GL_POLYGON_OFFSET_FILL); }
    if (g_cd_ground[1].ok) { if (lit < 3 || g_cd_ground[1].lit[0] < 0) lit += campus_mesh_light(&g_cd_ground[1], L.lit, e.q->turn, night); if (e.y > -4.0f) cd_part(&g_cd_ground[1], 0, 0); }
    for (int h = 0; h < nh; h++) { const CampusHouse *t = bigo_campus_house(h); float r = hypotf(t->u1 - t->u0, t->v1 - t->v0) * 0.5f + CAMPUS_STOREY * (float)t->hi * 0.5f + 30.0f; if (g_cd_front[h].ok && cd_see(&e, (t->u0 + t->u1) * 0.5f, CAMPUS_STOREY * (float)t->hi * 0.5f, (t->v0 + t->v1) * 0.5f, r)) cd_part(&g_cd_front[h], 0, 0); }
    static struct { short h, k, all; } show[60]; int n = 0;
    for (int h = 0; h < nh; h++) for (int st = -1; st < 10; st++) { int w = cd_wanted(&e, h, st); CampusMesh *t = &g_cd_room[h][st + 1]; if (!w || !t->ok || n >= 60) continue; const CampusHouse *q = bigo_campus_house(h); if (e.in != h && !cd_see(&e, (q->u0 + q->u1) * 0.5f, CAMPUS_STOREY * (float)st, (q->v0 + q->v1) * 0.5f, 118.0f)) continue; if (lit < 3 || t->lit[0] < 0) lit += campus_mesh_light(t, L.lit, e.q->turn, night); show[n].h = (short)h; show[n].k = (short)(st + 1); show[n++].all = (short)w; }
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-0.6f, -1.2f); for (int k = 0; k < n; k++) { cd_part(&g_cd_room[show[k].h][show[k].k], CAMPUS_PART_ROOM, 0); if (show[k].all > 1) cd_part(&g_cd_room[show[k].h][show[k].k], CAMPUS_PART_THINGS, 0); } glDisable(GL_POLYGON_OFFSET_FILL);
    cd_moving(&e, &L, night, s);
#ifndef __ANDROID__
    cd_shine(&e, &L, night, s);
#endif
    glPopMatrix(); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY); glDisable(GL_TEXTURE_2D); cd_alive(&e, s, SDL_GetTicks());
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); cd_place(&e);
    /* and what you see through, last: from the far end of things to the near */
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    if (g_cd_ground[0].ok) cd_part(&g_cd_ground[0], 0, 1); if (g_cd_ground[1].ok) cd_part(&g_cd_ground[1], 0, 1);
    for (int h = 0; h < nh; h++) { const CampusHouse *t = bigo_campus_house(h); if (g_cd_front[h].ok && cd_see(&e, (t->u0 + t->u1) * 0.5f, CAMPUS_STOREY * (float)t->hi * 0.5f, (t->v0 + t->v1) * 0.5f, 170.0f)) cd_part(&g_cd_front[h], 0, 1); }
    for (int k = 0; k < n; k++) { cd_part(&g_cd_room[show[k].h][show[k].k], CAMPUS_PART_THINGS, 1); cd_part(&g_cd_room[show[k].h][show[k].k], CAMPUS_PART_ROOM, 1); }
    cd_tank(&e); glPopMatrix(); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY); glBindTexture(GL_TEXTURE_2D, 0); glPopAttrib();
    { static int say = -1; static unsigned at; if (say < 0) say = getenv("SHANKPIT_CAMPUS_STATS") != NULL; if (say && SDL_GetTicks() - at > 1000u) { at = SDL_GetTicks(); printf("[campus] %d triangles, %d storeys, %.1f ms, at %.0f %.0f %.0f in %d storey %d\n", g_cd_tris, n, cd_now() - t0, e.u, e.v, e.y, e.in, e.storey); } }
    #undef TIME
}
#endif
