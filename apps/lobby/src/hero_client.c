/* apps/lobby/src/hero_client.c -- see hero_client.h. */
#include "hero_client.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

typedef struct { float light, sun[3]; const float *rim; } Pen;

/* flat colour by face: a sun over the left shoulder of whoever looks, never black. The rim is one colour */
static void pen_draw(void *ctx, int shape, const float m[16], const float rgb[3], int glow) {
    const Pen *q = (const Pen *)ctx;
    const float *v; int n = hero_body_shape(shape, &v), i;
    glPushMatrix(); glMultMatrixf(m);
    glBegin(GL_TRIANGLES);
    if (q->rim) glColor3fv(q->rim);
    else if (glow) glColor3fv(rgb);
    for (i = 0; i < n; i++, v += 6) {
        if (!q->rim && !glow && i % 3 == 0) {            /* scaled matrices: a normal goes through the inverse, which for these is /length^2 */
            float w[3], len = 0, k; int a, c;
            for (a = 0; a < 3; a++) { w[a] = 0; for (c = 0; c < 3; c++) { float s = m[c * 4] * m[c * 4] + m[c * 4 + 1] * m[c * 4 + 1] + m[c * 4 + 2] * m[c * 4 + 2]; if (s > 1e-9f) w[a] += m[c * 4 + a] * v[3 + c] / s; } len += w[a] * w[a]; }
            len = len > 1e-12f ? 1.0f / sqrtf(len) : 0.0f;
            k = (w[0] * q->sun[0] + w[1] * q->sun[1] + w[2] * q->sun[2]) * len;
            k = (0.78f + (k > 0 ? 0.32f : 0.24f) * k) * q->light;
            glColor3f(rgb[0] * k, rgb[1] * k, rgb[2] * k);
        }
        glVertex3fv(v);
    }
    glEnd();
    glPopMatrix();
}

static float g_rim_w = 0.13f;     /* body units: thicker on the HUD, where a body is small */
void hero_client_rim(float w) { g_rim_w = w; }
void hero_client_draw(int hero, const HeroPose *p, float yaw, float light, const float rim[4], float hand[16]) {
    float r = yaw * 0.0174533f, wx = -0.38f, wz = 0.55f;
    Pen q;
    if (hero < 0 || hero >= HB_COUNT) return;
    q.light = light; q.rim = NULL;
    q.sun[0] = wx * cosf(r) - wz * sinf(r); q.sun[1] = 0.74f; q.sun[2] = wx * sinf(r) + wz * cosf(r);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    if (rim && rim[3] > 0.0f) {
        q.rim = rim;
        glDepthMask(GL_FALSE); hero_body_draw(hero, p, g_rim_w, pen_draw, &q, NULL); glDepthMask(GL_TRUE);
        q.rim = NULL;
    }
    hero_body_draw(hero, p, 0.0f, pen_draw, &q, hand);
    glPopAttrib();
}

/* ---- on the HUD: depth is wiped inside the frame only, and for a portrait it is opened only inside the circle, so nothing spills ---- */
static void hud_open(float x, float y, float w, float h, float circle) {
    GLint v[4]; int i;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_SCISSOR_BIT);
    glGetIntegerv(GL_VIEWPORT, v);
    glEnable(GL_SCISSOR_TEST);
    glScissor(v[0] + (int)(x / 1280.0f * (float)v[2]), v[1] + (int)(y / 720.0f * (float)v[3]), (int)(w / 1280.0f * (float)v[2]) + 1, (int)(h / 720.0f * (float)v[3]) + 1);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
    glClearDepth(circle > 0.0f ? 0.0 : 1.0); glClear(GL_DEPTH_BUFFER_BIT); glClearDepth(1.0);
    if (circle > 0.0f) {
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE); glDepthFunc(GL_ALWAYS);
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(x + w * 0.5f, y + h * 0.5f, -0.999f);
        for (i = 0; i <= 40; i++) glVertex3f(x + w * 0.5f + cosf((float)i * 0.1570796f) * circle, y + h * 0.5f + sinf((float)i * 0.1570796f) * circle, -0.999f);
        glEnd();
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
    glDepthFunc(GL_LEQUAL);
    glPushMatrix();
    g_rim_w = 0.24f;
}
static void hud_close(void) { glPopMatrix(); glPopAttrib(); g_rim_w = 0.13f; }

void hero_client_portrait(int hero, float x, float y, float r, const float team[3], unsigned now_ms, int dead) {
    static const float ink[4] = { 0.02f, 0.02f, 0.04f, 1.0f };
    float fy, fz, fr, k, turn = -20.0f + 7.0f * sinf((float)now_ms * 0.0007f + (float)hero);
    HeroPose p;
    if (hero < 0 || hero >= HB_COUNT) return;
    hero_body_face(hero, &fy, &fz, &fr);
    memset(&p, 0, sizeof p);
    p.id = hero; p.now_ms = now_ms; p.head_only = 1; p.dead = dead;
    memcpy(p.team, team, sizeof p.team);
    k = r / (fr * 1.12f);
    hud_open(x - r, y - r, 2 * r, 2 * r, r);
    glTranslatef(x, y, 0); glScalef(k, k, 0.055f);
    glRotatef(5.0f, 1, 0, 0); glRotatef(turn, 0, 1, 0); glTranslatef(0, -fy, -fz * 0.5f);
    hero_client_draw(hero, &p, turn, 1.0f, ink, NULL);
    hud_close();
}

void hero_client_figure(int hero, float x, float y, float h, const float team[3], unsigned now_ms) {
    float k = h / 7.0f, turn = -26.0f + 16.0f * sinf((float)now_ms * 0.0006f + (float)hero * 1.7f);
    unsigned beat = now_ms + (unsigned)hero * 700u, in = beat % 2800u;
    HeroPose p;
    if (hero < 0 || hero >= HB_COUNT) return;
    memset(&p, 0, sizeof p);
    p.id = hero; p.now_ms = now_ms;
    memcpy(p.team, team, sizeof p.team);
    if (in < 700u) { p.act = hero_body_act(hero, (int)(beat / 2800u % 3u)); p.act_t = (float)in / 700.0f; }     /* they show you what they do */
    hud_open(x - h * 0.72f, y - h * 0.08f, h * 1.44f, h * 1.62f, 0.0f);
    glTranslatef(x, y, 0); glScalef(k, k, 0.055f);
    glRotatef(9.0f, 1, 0, 0); glRotatef(turn, 0, 1, 0);
    hero_client_draw(hero, &p, turn, 1.0f, team[0] + team[1] + team[2] > 0 ? (const float[4]){ team[0] * 0.55f, team[1] * 0.55f, team[2] * 0.55f, 1.0f } : NULL, NULL);
    hud_close();
}
