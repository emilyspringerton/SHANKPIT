/* barista_draw.h -- the robot barista on the screen: where its joints are is the simulation's (bigo_barista.h), what hangs on them is barista_mesh.c's. Its
 * pieces turn, so their light is worked out here, a frame at a time: the lamp over the bar, and a shine that follows you. Steam, coffee and milk last.
 * Included by campus_draw.h, after cd_box; everything in the campus' own directions. */
#ifndef BARISTA_DRAW_H
#define BARISTA_DRAW_H
#include "barista_mesh.h"
#include "../../../packages/simulation/bigo_barista.h"
int barista_scale_cu(void); int barista_home(int);
static CampusMesh g_br_mesh[BMESHES];

static int barista_seen(const CampusEye *e) { return bigo_barista_ready() && g_bigo.barista.on && (e->in == CAMPUS_HELIX ? abs(e->storey - barista_home(1)) <= 1 : e->in < 0 && e->dist[CAMPUS_HELIX] < 60.0f && e->storey <= 1); }
static void br_map(const float v[3], float o[3]) { o[0] = v[1]; o[1] = v[2]; o[2] = v[0]; }      /* its x, y, z to u, y, v */
static const BaristaFrame BR_PLATE = { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
/* a piece, in frame f. eye: where you look from, campus' own */
static void br_piece(const CampusEye *e, int which, const BaristaFrame *f, float slide) {
    CampusMesh *t = &g_br_mesh[which]; if (!t->ok) barista_mesh(t, which); if (!t->ok) return;
    float o[3], c[3][3], at[3] = { f->o[0] + f->y[0] * slide, f->o[1] + f->y[1] * slide, f->o[2] + f->y[2] * slide }, u, v, y; bigo_barista_spot(at, &u, &v, &y); o[0] = u; o[1] = y; o[2] = v; br_map(f->y, c[0]); br_map(f->z, c[1]); br_map(f->x, c[2]);
    if (!(which == BMESH_BAR && t->lit[1] == 77.0f && hypotf(e->u - t->lit[2], e->v - t->lit[3]) < 0.6f)) {      /* (what stands still only when you have moved) */
        static const float LAMP[3] = { 1.02f, 0.93f, 0.80f }; float ex = e->u - o[0], ey = e->y - o[1], ez = e->v - o[2], l = sqrtf(ex * ex + ey * ey + ez * ez) + 1e-5f, hx, hy, hz; ex /= l; ey /= l; ez /= l; hx = ex + 0.25f; hy = ey + 0.95f; hz = ez + 0.30f; l = sqrtf(hx * hx + hy * hy + hz * hz) + 1e-5f; hx /= l; hy /= l; hz /= l;
        for (int k = 0; k < t->nv; k++) {
            const CampusMore *m = &t->m[k]; unsigned char *q = t->v[k].c; if (m->kind == 2) { q[0] = m->rgb[0]; q[1] = m->rgb[1]; q[2] = m->rgb[2]; continue; }
            float a = (float)m->n[0] / 120.0f, b = (float)m->n[1] / 120.0f, d = (float)m->n[2] / 120.0f, nx = c[0][0] * a + c[1][0] * b + c[2][0] * d, ny = c[0][1] * a + c[1][1] * b + c[2][1] * d, nz = c[0][2] * a + c[1][2] * b + c[2][2] * d, g = (float)m->day / 255.0f;
            float s = nx * hx + ny * hy + nz * hz, w = 0.62f + 0.34f * ny + 0.10f * nx + 0.12f * nz; s = s > 0 ? s * s : 0; s = s * s * s; s = s * s * (0.20f + 0.55f * g) * g; if (g > 0.85f) { float r = 0.5f + 0.5f * sinf(ny * 5.0f + nz * 2.0f); w = w * 0.72f + 0.34f * r * r; }      /* (brass and chrome see the room in bands) */
            for (int i = 0; i < 3; i++) { float x = ((float)m->rgb[i] * w + 255.0f * s) * LAMP[i]; q[i] = (unsigned char)(x > 255.0f ? 255.0f : x < 0 ? 0 : x); }
        }
        t->fresh = 1; t->lit[1] = 77.0f; t->lit[2] = e->u; t->lit[3] = e->v;
    }
    const float m[16] = { c[0][0], c[0][1], c[0][2], 0, c[1][0], c[1][1], c[1][2], 0, c[2][0], c[2][1], c[2][2], 0, o[0], o[1], o[2], 1 }; glPushMatrix(); glMultMatrixf(m); cd_part(t, CAMPUS_PART_ROOM, 0); glPopMatrix();
}
static void br_frame(BaristaFrame *f, const float o[3], const float z[3], const float y[3]) {      /* a hand there, pointing along z */
    float l = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]), k = sqrtf(y[0] * y[0] + y[1] * y[1] + y[2] * y[2]); for (int i = 0; i < 3; i++) { f->o[i] = o[i]; f->z[i] = z[i] / l; f->y[i] = y[i] / k; } f->x[0] = f->y[1] * f->z[2] - f->y[2] * f->z[1]; f->x[1] = f->y[2] * f->z[0] - f->y[0] * f->z[2]; f->x[2] = f->y[0] * f->z[1] - f->y[1] * f->z[0];
}
static void br_cup_frame(const BigoBarista *b, BaristaFrame *f) {
    if (b->cup != BARISTA_CUP_HAND) { *f = BR_PLATE; for (int i = 0; i < 3; i++) f->o[i] = b->cup_at[i]; return; }
    for (int i = 0; i < 3; i++) { f->z[i] = b->hand.x[i]; f->x[i] = b->hand.z[i]; f->y[i] = -b->hand.y[i]; f->o[i] = b->hand.o[i] - b->hand.x[i] * 0.055f; }
}
static void barista_solid(const CampusEye *e) {
    if (!barista_seen(e)) return; const BigoBarista *b = &g_bigo.barista; br_piece(e, BMESH_BAR, &BR_PLATE, 0); float P[3], q[3]; BaristaFrame f;
    for (int k = 0; k < BARISTA_LINKS; k++) br_piece(e, BMESH_LINK + k, &b->link[k], 0);
    f = b->link[5]; br_piece(e, BMESH_FINGER, &f, b->grip * 0.0005f); for (int i = 0; i < 3; i++) { f.x[i] = -f.x[i]; f.y[i] = -f.y[i]; } br_piece(e, BMESH_FINGER, &f, b->grip * 0.0005f);
    /* what it uses: in its hand, or where it belongs */
    if (b->have == BARISTA_HAS_FILTER) br_piece(e, BMESH_FILTER, &b->hand, 0); else { static const float z[3] = { -0.7660f, 0.6428f, 0 }, y[3] = { 0.6428f, 0.7660f, 0 }; bigo_barista_place(0, P); for (int i = 0; i < 3; i++) q[i] = P[i] - z[i] * 0.16f; br_frame(&f, q, z, y); br_piece(e, BMESH_FILTER, &f, 0); }
    if (b->have == BARISTA_HAS_JUG) br_piece(e, BMESH_JUG, &b->hand, 0); else { static const float z[3] = { -0.900f, 0.436f, 0 }, y[3] = { 0.436f, 0.900f, 0 }; bigo_barista_place(5, P); for (int i = 0; i < 3; i++) q[i] = P[i] - z[i] * 0.075f; q[2] += 0.058f; br_frame(&f, q, z, y); br_piece(e, BMESH_JUG, &f, 0); }
    if (b->have == BARISTA_HAS_CLOTH) { f = BR_PLATE; for (int i = 0; i < 3; i++) f.o[i] = b->hand.o[i]; f.o[2] -= 0.012f; br_piece(e, BMESH_CLOTH, &f, 0); } else { f = BR_PLATE; bigo_barista_place(8, f.o); f.o[2] += 0.020f; br_piece(e, BMESH_CLOTH, &f, 0); }
    if (b->cup) { br_cup_frame(b, &f); br_piece(e, BMESH_CUP, &f, 0); } if (b->cup != BARISTA_CUP_HAND || b->coffee > 0) { f = BR_PLATE; bigo_barista_place(4, f.o); br_piece(e, BMESH_CUP, &f, 0); }      /* the next one in the rack */
}

/* ---- what one sees through ---- */
static void br_at(const BaristaFrame *f, float x, float y, float z, float o[3]) { float m[3]; for (int i = 0; i < 3; i++) m[i] = f->o[i] + f->x[i] * x + f->y[i] * y + f->z[i] * z; bigo_barista_spot(m, &o[0], &o[2], &o[1]); }
static void br_puff(const CampusEye *e, const float o[3], float r, float a, float bright) {      /* a soft ball: a fan that faces you */
    float dx = e->u - o[0], dz = e->v - o[2], l = hypotf(dx, dz) + 1e-5f; dx /= l; dz /= l; glBegin(GL_TRIANGLES);
    for (int k = 0; k < 8; k++) { float p = 0.7854f * (float)k, q = 0.7854f * (float)(k + 1); glColor4f(bright, bright, bright, a); glVertex3f(o[0], o[1], o[2]); glColor4f(bright, bright, bright, 0); glVertex3f(o[0] - dz * cosf(p) * r, o[1] + sinf(p) * r, o[2] + dx * cosf(p) * r); glVertex3f(o[0] - dz * cosf(q) * r, o[1] + sinf(q) * r, o[2] + dx * cosf(q) * r); } glEnd();
}
static void br_stream(const CampusEye *e, const float a[3], const float b[3], float w, const float *c, float s) {      /* something thin that falls */
    float dx = e->u - a[0], dz = e->v - a[2], l = hypotf(dx, dz) + 1e-5f; dx /= l; dz /= l; glBegin(GL_QUADS); for (int k = 0; k < 6; k++) { float t0 = (float)k / 6.0f, t1 = (float)(k + 1) / 6.0f, p[2][3]; for (int i = 0; i < 3; i++) { p[0][i] = a[i] + (b[i] - a[i]) * (i == 1 ? t0 * t0 * 0.6f + t0 * 0.4f : t0); p[1][i] = a[i] + (b[i] - a[i]) * (i == 1 ? t1 * t1 * 0.6f + t1 * 0.4f : t1); }
        float w0 = w * (1.0f - 0.45f * t0 + 0.16f * sinf(s * 31.0f + t0 * 17.0f)), w1 = w * (1.0f - 0.45f * t1 + 0.16f * sinf(s * 31.0f + t1 * 17.0f)); glColor4f(c[0], c[1], c[2], 0.96f); glVertex3f(p[0][0] - dz * w0, p[0][1], p[0][2] + dx * w0); glVertex3f(p[0][0] + dz * w0, p[0][1], p[0][2] - dx * w0); glVertex3f(p[1][0] + dz * w1, p[1][1], p[1][2] - dx * w1); glVertex3f(p[1][0] - dz * w1, p[1][1], p[1][2] + dx * w1); } glEnd();
}
static void br_round(const BaristaFrame *f, float x, float y, float z, float r, const float *c, float a) {      /* a level disc in a frame whose up is z */
    float o[3], p[3], q[3]; br_at(f, x, y, z, o); glColor4f(c[0], c[1], c[2], a); glBegin(GL_TRIANGLES); for (int k = 0; k < 18; k++) { float t = 0.34907f * (float)k, v = 0.34907f * (float)(k + 1); br_at(f, x + r * cosf(t), y + r * sinf(t), z, p); br_at(f, x + r * cosf(v), y + r * sinf(v), z, q); glVertex3fv(o); glVertex3fv(p); glVertex3fv(q); } glEnd();
}
static void barista_soft(const CampusEye *e, float s) {
    if (!barista_seen(e)) return; const BigoBarista *b = &g_bigo.barista; BaristaFrame f; float o[3], p[3], P[3]; static const float COFFEE[3] = { 0.20f, 0.095f, 0.035f }, LATTE[3] = { 0.70f, 0.47f, 0.28f }, MILK[3] = { 0.97f, 0.94f, 0.88f }; unsigned now = SDL_GetTicks();
    if (g_br_mesh[BMESH_BAR].ok) { const float z[3] = { 0, 0, 0 }; float u, v, y; bigo_barista_spot(z, &u, &v, &y); glPushMatrix(); glTranslatef(u, y, v); cd_part(&g_br_mesh[BMESH_BAR], CAMPUS_PART_ROOM, 1); glPopMatrix(); }      /* the hopper's glass */
    glDisable(GL_TEXTURE_2D); glDepthMask(GL_TRUE);
    if (b->cup) {      /* what is in the cup */
        br_cup_frame(b, &f); float c[3], fill = 0.62f * b->coffee + 0.38f * b->milk; for (int i = 0; i < 3; i++) c[i] = COFFEE[i] + (LATTE[i] - COFFEE[i]) * b->milk; if (b->coffee > 0.02f) br_round(&f, 0, 0, 0.018f + 0.054f * fill, 0.026f + 0.0115f * fill, c, 1);
        if (b->milk > 0.35f) {      /* drawn in the milk: two strands and what is between them */
            float a = (b->milk - 0.35f) / 0.65f, z = 0.0186f + 0.054f * fill, h[2][13][3]; glBegin(GL_QUADS); glColor4f(MILK[0], MILK[1], MILK[2], 1); for (int k = 0; k < 13; k++) { float t = -1.0f + (float)k / 6.0f, y = 0.0115f * sinf(t * 3.6f), w = 0.0024f * sqrtf(1.02f - t * t); for (int g = 0; g < 2; g++) { float yy = g ? -y : y; br_at(&f, t * 0.031f * a, yy, z, h[g][k]); (void)w; } }
            for (int g = 0; g < 2; g++) for (int k = 0; k < 12; k++) { float *u = h[g][k], *v = h[g][k + 1], dx = v[0] - u[0], dz = v[2] - u[2], l = hypotf(dx, dz) + 1e-6f, r = 0.0125f + 0.004f * sinf((float)k * 0.52f); dx *= r / l; dz *= r / l; glVertex3f(u[0] - dz, u[1], u[2] + dx); glVertex3f(u[0] + dz, u[1], u[2] - dx); glVertex3f(v[0] + dz, v[1], v[2] - dx); glVertex3f(v[0] - dz, v[1], v[2] + dx); }
            for (int k = 1; k < 12; k += 2) { float *u = h[0][k], *v = h[1][k], r = 0.007f; float dx = v[0] - u[0], dz = v[2] - u[2], l = hypotf(dx, dz) + 1e-6f; if (l < 0.02f) continue; dx *= r / l; dz *= r / l; glVertex3f(u[0] - dz, u[1], u[2] + dx); glVertex3f(u[0] + dz, u[1], u[2] - dx); glVertex3f(v[0] + dz, v[1], v[2] - dx); glVertex3f(v[0] - dz, v[1], v[2] + dx); } glEnd(); }
    }
    if (b->shot && b->cup == BARISTA_CUP_TRAY) for (int k = -1; k <= 1; k += 2) { bigo_barista_place(0, P); f = BR_PLATE; br_at(&f, P[0] - 0.0077f * (float)k, P[1] - 0.0092f * (float)k, P[2] - 0.046f, o); br_at(&f, P[0] - 0.0077f * (float)k, P[1] - 0.0092f * (float)k, 0.20f + 0.03f * b->coffee, p); br_stream(e, o, p, 0.016f, COFFEE, s); }
    if (b->pour && b->have == BARISTA_HAS_JUG) { br_at(&b->hand, 0.058f, 0, 0.132f, o); br_at(&BR_PLATE, b->cup_at[0], b->cup_at[1], b->cup_at[2] + 0.055f, p); br_stream(e, o, p, 0.024f, MILK, s); }
    if (b->grind) for (int k = 0; k < 14; k++) { float t = fmodf(s * 3.1f + (float)k * 0.37f, 1.0f); bigo_barista_place(3, P); br_at(&BR_PLATE, P[0] + 0.006f * sinf((float)k * 2.1f), P[1] + 0.006f * cosf((float)k * 1.7f), 0.425f - 0.055f * t, o); glColor4f(0.20f, 0.10f, 0.05f, 1); glBegin(GL_TRIANGLES); glVertex3f(o[0] - 0.02f, o[1], o[2]); glVertex3f(o[0] + 0.02f, o[1], o[2]); glVertex3f(o[0], o[1] + 0.03f, o[2] + 0.01f); glEnd(); }
    {   /* its eye: teal, amber while it is busy, red while somebody is in its way. It looks at you, and it blinks */
        float dx, dy, sx = 0, sy = 0, open = fmodf(s * 0.31f, 1.0f) > 0.965f ? 0.12f : 1.0f; const float *c = b->waits ? (const float[3]){ 1.0f, 0.16f, 0.10f } : b->clip == BARISTA_BREW && b->busy ? (const float[3]){ 1.0f, 0.70f, 0.20f } : (const float[3]){ 0.25f, 0.95f, 0.88f }; f = b->link[5]; br_at(&f, 0, 0, 0.0985f, o); float to[3] = { e->u - o[0], e->y - o[1], e->v - o[2] }, l = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]) + 1e-5f, a[3], d[3]; br_map(f.x, a); br_map(f.y, d);
        dx = (to[0] * a[0] + to[1] * a[1] + to[2] * a[2]) / l; dy = (to[0] * d[0] + to[1] * d[1] + to[2] * d[2]) / l; sx = 0.006f * dx; sy = 0.006f * dy; BaristaFrame g = f;      /* (a frame whose up is the way the hand points) */
        for (int ring = 0; ring < 2; ring++) { float r = ring ? 0.0070f : 0.0165f, z = 0.0985f + 0.0016f * (float)ring; glBegin(GL_TRIANGLES); if (ring) glColor4f(1, 1, 1, 1); else glColor4f(c[0], c[1], c[2], 1); br_at(&g, sx, sy, z, o); for (int k = 0; k < 16; k++) { float t = 0.3927f * (float)k, v = 0.3927f * (float)(k + 1), q[3]; br_at(&g, sx + r * cosf(t) * open, sy + r * sinf(t), z, p); br_at(&g, sx + r * cosf(v) * open, sy + r * sinf(v), z, q); glVertex3fv(o); glVertex3fv(p); glVertex3fv(q); } glEnd(); }
        glDepthMask(GL_FALSE); br_at(&g, sx, sy, 0.106f, o); br_puff(e, o, 0.30f, 0.28f, 1.0f);
    }
    glDepthMask(GL_FALSE);
    if (b->steam) for (int k = 0; k < 22; k++) { float t = fmodf(s * 1.15f + (float)k * 0.31f, 1.0f), a = (float)k * 2.4f; bigo_barista_place(2, P); br_at(&BR_PLATE, P[0] + (0.02f + 0.10f * t) * cosf(a), P[1] + (0.02f + 0.10f * t) * sinf(a), P[2] + 0.03f + 0.34f * t, o); br_puff(e, o, 0.16f + 0.62f * t, 0.30f * (1 - t) * (1 - t), 0.96f); }
    if (b->cup && b->coffee > 0.2f) for (int k = 0; k < 5; k++) { float t = fmodf(s * 0.42f + (float)k * 0.2f, 1.0f); br_cup_frame(b, &f); br_at(&f, 0.012f * sinf(s * 1.7f + (float)k * 2.0f + t * 5.0f), 0.012f * cosf(s * 1.3f + (float)k), 0.09f + 0.16f * t, o); br_puff(e, o, 0.09f + 0.22f * t, 0.20f * sinf(3.1416f * t), 0.98f); }
    if (b->hit_ms && now - b->hit_ms < 260u) { float t = (float)(now - b->hit_ms) / 260.0f; glBlendFunc(GL_SRC_ALPHA, GL_ONE); for (int k = 0; k < 9; k++) { float a = 0.7f * (float)k + 1.1f, r = 0.16f * t; br_at(&BR_PLATE, b->hit_at[0] + r * cosf(a), b->hit_at[1] + r * sinf(a), b->hit_at[2] + 0.11f * sinf((float)k * 2.3f) * t - 0.10f * t * t, o); glColor4f(1.0f, 0.75f, 0.30f, 1.0f - t); glBegin(GL_TRIANGLES); glVertex3f(o[0] - 0.05f, o[1], o[2]); glVertex3f(o[0] + 0.05f, o[1], o[2]); glVertex3f(o[0], o[1] + 0.09f, o[2]); glEnd(); } glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
}
#endif
