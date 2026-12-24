/* street_car_draw.c -- see street_car_draw.h. */
#include "street_car_draw.h"
#include "ink_model.h"
#include "../../../packages/simulation/bigo_run.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int street_car_kinds(void); int street_paint_pm(int paint, int ch); int street_car_wheel(int kind, int what);   /* PARENA */
char *street_car_sign(int kind); char *street_car_shape(int kind);
void draw_string(const char *str, float x, float y, float size);   /* main.c */

#define KINDS 8
#define PIECES 72
#define ROAD (-2.2f)
#define CU 0.01f                                /* the shapes are in hundredths of a unit */
typedef struct { char what; int both, panes; float x, w, y0, y1, z0, z1, nose, tail, side; } Piece;
typedef struct { int read, n; Piece p[PIECES]; } Shape;
typedef float Rgb[3];

static const Shape *shape(int kind) {
    static Shape all[KINDS];
    if (kind < 0 || kind >= street_car_kinds() || kind >= KINDS) kind = 0;
    Shape *s = &all[kind];
    if (s->read) return s;
    s->read = 1;
    for (char *q = street_car_shape(kind); *q && s->n < PIECES; ) {
        Piece *p = &s->p[s->n];
        float v[10];
        while (*q == ' ') q++;
        if (!*q) break;
        char c = *q++;
        for (int i = 0; i < 10; i++) v[i] = (float)strtol(q, &q, 10) * CU;
        p->both = c >= 'A' && c <= 'Z'; p->what = (char)(p->both ? c + 32 : c); p->panes = (int)(v[9] * 100.0f + 0.5f);
        p->x = v[0]; p->w = v[1]; p->y0 = v[2]; p->y1 = v[3]; p->z0 = v[4]; p->z1 = v[5]; p->nose = v[6]; p->tail = v[7]; p->side = v[8];
        s->n++;
    }
    return s;
}

/* one face of a cell on four corners: bottom left, bottom right, top right, top left */
static void face(int cell, const Rgb a, const Rgb b, const Rgb c, const Rgb d, float r, float g, float bl) {
    glBegin(GL_QUADS);
    glColor3f(r * 0.8f, g * 0.8f, bl * 0.8f); ink_cell_uv(INK_SHEET_RIG, cell, 0, 0); glVertex3fv(a); ink_cell_uv(INK_SHEET_RIG, cell, 1, 0); glVertex3fv(b);
    glColor3f(r, g, bl);                      ink_cell_uv(INK_SHEET_RIG, cell, 1, 1); glVertex3fv(c); ink_cell_uv(INK_SHEET_RIG, cell, 0, 1); glVertex3fv(d);
    glEnd();
}
/* a window let into a cabin's face: from u0 to u1 of the way along it, a frame's width in from its edges, a hair proud of it */
static void pane(const Rgb a, const Rgb b, const Rgb c, const Rgb d, float u0, float u1, float dark) {
    float wide = sqrtf((b[0] - a[0]) * (b[0] - a[0]) + (b[2] - a[2]) * (b[2] - a[2])), high = sqrtf((d[0] - a[0]) * (d[0] - a[0]) + (d[1] - a[1]) * (d[1] - a[1]) + (d[2] - a[2]) * (d[2] - a[2]));
    float mu = 0.10f / (wide + 0.01f), mv = 0.13f / (high + 0.01f), n[3], e[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, f[3] = { d[0] - a[0], d[1] - a[1], d[2] - a[2] }, l;
    const float at[4][2] = { { u0 + mu, mv }, { u1 - mu, mv }, { u1 - mu, 1.0f - mv }, { u0 + mu, 1.0f - mv } };
    Rgb q[4];
    n[0] = e[1] * f[2] - e[2] * f[1]; n[1] = e[2] * f[0] - e[0] * f[2]; n[2] = e[0] * f[1] - e[1] * f[0];
    l = 0.03f / (sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 0.0001f);
    for (int k = 0; k < 4; k++) for (int i = 0; i < 3; i++) {
        float u = at[k][0], v = at[k][1], lo = a[i] + (b[i] - a[i]) * u, hi = d[i] + (c[i] - d[i]) * u;
        q[k][i] = lo + (hi - lo) * v + n[i] * l;
    }
    face(INK_GLASS, q[0], q[1], q[2], q[3], 0.46f * dark, 0.56f * dark, 0.64f * dark);
}
static void windows(const Piece *p, float dark) {
    float b = p->w * 0.5f, t = b - p->side;
    const Rgb lo[4] = { { b, p->y0, p->z1 }, { -b, p->y0, p->z1 }, { -b, p->y0, p->z0 }, { b, p->y0, p->z0 } };                                    /* front left, front right, back right, back left */
    const Rgb hi[4] = { { t, p->y1, p->z1 - p->nose }, { -t, p->y1, p->z1 - p->nose }, { -t, p->y1, p->z0 + p->tail }, { t, p->y1, p->z0 + p->tail } };
    pane(lo[1], lo[0], hi[0], hi[1], 0, 1, dark);
    if (p->tail > 0.13f) pane(lo[3], lo[2], hi[2], hi[3], 0, 1, dark);                                                                              /* a van's is a wall */
    for (int k = 0; k < p->panes; k++) {
        float u0 = (float)k / (float)p->panes, u1 = (float)(k + 1) / (float)p->panes;
        pane(lo[0], lo[3], hi[3], hi[0], u0, u1, dark);
        pane(lo[2], lo[1], hi[1], hi[2], 1.0f - u1, 1.0f - u0, dark);
    }
}

static void piece(const Piece *p, float x, const Rgb body, const Rgb second, int wreck, int far_) {
    static const Rgb BLACK = { 0.13f, 0.13f, 0.14f }, CHROME = { 0.66f, 0.68f, 0.70f }, INSIDE = { 0.16f, 0.15f, 0.15f }, HEAD = { 0.76f, 0.73f, 0.60f }, GLASS = { 0.46f, 0.56f, 0.64f }, TAIL = { 0.62f, 0.06f, 0.05f }, AMBER = { 1.0f, 0.62f, 0.12f };
    const float *c = body, deep = p->z1 - p->z0;
    int cell = INK_BODYWORK, cap = INK_BODYWORK, lamp = 0;
    float cut = p->w > 1.0f && deep > 1.0f ? 0.16f : 0.0f;
    switch (p->what) {
    case 's': c = second; break;
    case 'k': c = BLACK; cell = cap = INK_GREASE; break;
    case 'c': c = CHROME; cell = cap = INK_CHROME; cut = 0; break;
    case 'd': c = INSIDE; cell = cap = INK_FRAME; cut = 0; break;
    case 'w': c = GLASS; cell = cap = INK_GLASS; cut = 0; break;
    case 'l': c = HEAD; cell = cap = INK_LAMP; lamp = !wreck; cut = 0; break;
    case 'r': c = TAIL; cell = cap = INK_LAMP; cut = 0; break;
    case 'o': case 'a': c = AMBER; cell = cap = INK_BODYWORK; lamp = !wreck; cut = 0; break;
    default: break;
    }
    if (wreck && p->what != 'b' && p->what != 'g' && p->what != 's') c = BLACK;
    if (p->what == 'k' && p->w < 0.1f) cell = cap = INK_BODYWORK;             /* a seam */
    ink_light(lamp ? -1.0f : 1.0f);
    ink_bar(1, x, (p->z0 + p->z1) * 0.5f, p->y0, p->y1, p->w, deep, p->w - 2.0f * p->side, deep - p->nose - p->tail, 0, (p->tail - p->nose) * 0.5f, far_ ? 0.0f : cut,
            (InkCells){ (unsigned char)cell, (unsigned char)cell, (unsigned char)cell, (unsigned char)cap }, c);
    ink_light(1.0f);
}
/* a taxi's squares, down one side */
static void chequers(const Piece *p, float s, const Rgb dark) {
    float h = (p->y1 - p->y0) * 0.5f, x = s * (p->x + 0.02f);
    int n = (int)((p->z1 - p->z0) / h);
    for (int i = 0; i < n; i++) for (int j = 0; j < 2; j++) {
        float y = p->y0 + h * (float)j, z = p->z0 + h * (float)i, z0 = s > 0 ? z + h : z, z1 = s > 0 ? z : z + h, k = (i + j) & 1 ? 1.0f : 0.0f;
        const Rgb a = { x, y, z0 }, b = { x, y, z1 }, c = { x, y + h, z1 }, d = { x, y + h, z0 };
        face(INK_BODYWORK, a, b, c, d, k > 0 ? 1.05f : dark[0], k > 0 ? 1.04f : dark[1], k > 0 ? 1.0f : dark[2]);
    }
}

/* a tyre and what is in it, on an axle along x, lying at the origin */
static void wheel(float r, float wide, float out, int sides, int wreck) {
    float t = wreck ? 0.35f : 1.0f;
    glBegin(GL_QUADS);
    for (int i = 0; i < sides; i++) {
        float a = 6.2831853f * (float)i / (float)sides, b = 6.2831853f * (float)(i + 1) / (float)sides, l = (0.72f + 0.38f * sinf((a + b) * 0.5f)) * 0.24f * t;
        float u0 = (float)(i & 1) * 0.5f, u1 = u0 + 0.5f;
        glColor3f(l, l, l * 1.04f);
        ink_cell_uv(INK_SHEET_RIG, INK_TREAD, u0, 0); glVertex3f(-wide * 0.5f, r * sinf(a), r * cosf(a)); ink_cell_uv(INK_SHEET_RIG, INK_TREAD, u0, 1); glVertex3f(wide * 0.5f, r * sinf(a), r * cosf(a));
        ink_cell_uv(INK_SHEET_RIG, INK_TREAD, u1, 1); glVertex3f(wide * 0.5f, r * sinf(b), r * cosf(b)); ink_cell_uv(INK_SHEET_RIG, INK_TREAD, u1, 0); glVertex3f(-wide * 0.5f, r * sinf(b), r * cosf(b));
    }
    glEnd();
    for (int s = -1; s <= 1; s += 2) {
        float l = ((float)s == out ? 0.86f : 0.35f) * t;
        glColor3f(l, l, l);
        glBegin(GL_TRIANGLE_FAN);
        ink_cell_uv(INK_SHEET_RIG, INK_ALLOY, 0.5f, 0.5f); glVertex3f((float)s * wide * 0.47f, 0, 0);
        for (int i = 0; i <= sides; i++) {
            float a = 6.2831853f * (float)i / (float)sides;
            ink_cell_uv(INK_SHEET_RIG, INK_ALLOY, 0.5f + 0.5f * cosf(a), 0.5f + 0.5f * sinf(a)); glVertex3f((float)s * wide * 0.5f, r * sinf(a), r * cosf(a));
        }
        glEnd();
    }
}
/* the dark round a wheel, cut into the side of the body: from under the tyre's edge out to r */
static void arch(float x, float z, float y, float tyre, float r, float sill) {
    glColor3f(0.045f, 0.045f, 0.05f);
    ink_cell_uv(INK_SHEET_RIG, INK_BODYWORK, 0.5f, 0.5f);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 16; i++) {
        float a = 3.1415927f * (float)i / 16.0f * 1.24f - 0.377f, s = sinf(a), c = cosf(a), h0 = y + tyre * 0.9f * s, h1 = y + r * s;
        glVertex3f(x, h0 > sill ? h0 : sill, z + tyre * 0.9f * c); glVertex3f(x, h1 > sill ? h1 : sill, z + r * c);
    }
    glEnd();
}

void street_car_draw(const BuggyState *b, unsigned now_ms) {
    static struct { float turn; unsigned at; } roll[MAX_BUGGIES];
    int kind = b->street >= 0 && b->street < street_car_kinds() && b->street < KINDS ? b->street : 0, wreck = b->health <= 0, paint = bigo_cars_paint(b), id = b->id >= 0 ? b->id % MAX_BUGGIES : 0;
    const Shape *s = shape(kind);
    Rgb body, second;
    for (int i = 0; i < 3; i++) {
        body[i] = paint < 0 ? 0.075f : (float)street_paint_pm(paint, i) * 0.001f;
        second[i] = paint < 0 ? 0.17f : (float)street_paint_pm(paint, i + 3) * 0.001f;
        if (wreck) { body[i] = 0.10f - 0.012f * (float)i; second[i] = 0.12f - 0.02f * (float)i; }
    }
    /* the wheels turn with the road */
    float r = -b->yaw * 0.0174533f, v = b->vx * sinf(r) - b->vz * cosf(r), dt = (float)(now_ms - roll[id].at);
    float rad = (float)street_car_wheel(kind, 0) * CU;
    if (dt > 0 && dt < 200.0f) roll[id].turn = fmodf(roll[id].turn + v * dt / 16.0f / rad * 57.29578f, 360.0f);
    roll[id].at = now_ms;

    float d = ink_distance();
    int far_ = d > 70.0f, braking = b->occupant_player_id >= 0 && b->braking && !wreck;
    glPushMatrix();
    glTranslatef(0, ROAD, 0);
    ink_begin(INK_SHEET_RIG, 1.0f);
    if (d < 260.0f) {                                                    /* the pen line round it, heavier the further off it is */
        float w = 0.035f + 0.0014f * d;
        glColor3f(0.035f, 0.03f, 0.035f);
        glDepthMask(GL_FALSE); ink_hull(1, w > 0.22f ? 0.22f : w);
        for (int i = 0; i < s->n; i++) {
            const Piece *p = &s->p[i];
            if (p->w < 0.2f || p->z1 - p->z0 < 0.3f || p->y1 - p->y0 < 0.12f || p->what == 's' || p->what == 'x' || p->what == 'l') continue;
            for (int m = p->both ? -1 : 1; m <= 1; m += 2) piece(p, (float)m * p->x, body, second, wreck, 1);
        }
        ink_hull(0, 0); glDepthMask(GL_TRUE);
    }
    ink_square(far_);
    for (int i = 0; i < s->n; i++) {
        const Piece *p = &s->p[i];
        if (far_ && (p->w < 0.1f || p->z1 - p->z0 < 0.06f)) continue;    /* seams and handles are for close to */
        for (int m = p->both ? -1 : 1; m <= 1; m += 2) {
            if (p->what == 'x') { if (!wreck) chequers(p, (float)m, second); continue; }
            if (p->what == 'r' && braking) { Rgb on = { 1.0f, 0.16f, 0.10f }; ink_light(-1.0f); ink_box((float)m * p->x, (p->y0 + p->y1) * 0.5f, (p->z0 + p->z1) * 0.5f, p->w, p->y1 - p->y0, p->z1 - p->z0 + 0.02f, INK_LAMP, on[0], on[1], on[2]); ink_light(1.0f); continue; }
            piece(p, (float)m * p->x, body, second, wreck, far_);
            if (p->what == 'g') windows(p, wreck ? 0.12f : 1.0f);
        }
    }
    /* the wheels; the front pair steers (b->steer + = left; the nose is +z, +x the car's left) */
    float wx = (float)street_car_wheel(kind, 1) * CU, wide = (float)street_car_wheel(kind, 2) * CU, ar = (float)street_car_wheel(kind, 5) * CU, half = s->n ? s->p[0].w * 0.5f + 0.012f : 1.8f, sill = s->n ? s->p[0].y0 : 0.5f;
    for (int i = 0; i < 4; i++) {
        float m = (i & 1) ? 1.0f : -1.0f, z = (float)street_car_wheel(kind, (i & 2) ? 4 : 3) * CU;
        if (ar > 0) arch(m * half, z, rad, rad, ar, sill);
        glPushMatrix();
        glTranslatef(m * wx, rad, z);
        if (!(i & 2)) glRotatef(b->steer * 24.0f, 0, 1, 0);
        glRotatef(roll[id].turn, 1, 0, 0);
        wheel(rad, wide, m, far_ ? 10 : 18, wreck);
        glPopMatrix();
    }
    ink_square(0);
    ink_end();
    const char *sign = street_car_sign(kind);
    if (sign[0] && !wreck && d < 160.0f) for (int i = 0; i < s->n; i++) {     /* the lamp on the roof says what it is */
        const Piece *p = &s->p[i];
        if (p->what != 'a') continue;
        float k = (p->y1 - p->y0) * 0.72f / 7.0f, w = (float)strlen(sign) * 6.0f * k - k;
        for (int back = 0; back < 2; back++) {
            glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
            glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
            glPushMatrix();
            glTranslatef(0, (p->y0 + p->y1) * 0.5f, (p->z0 + p->z1) * 0.5f);
            if (back) glRotatef(180.0f, 0, 1, 0);
            glTranslatef(0, 0, (p->z1 - p->z0) * 0.5f + 0.02f);
            glColor3f(0.06f, 0.05f, 0.05f); draw_string(sign, -w * 0.5f, 2.5f * k, k);
            glPopMatrix();
            glPopAttrib();
        }
    }
    glPopMatrix();
}
