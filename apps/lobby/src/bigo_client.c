/* apps/lobby/src/bigo_client.c -- see bigo_client.h. Immediate-mode GL, the same 1280x720 HUD ortho as the race/VIP. */
#include "bigo_client.h"
#include "game_hud.h"
#include "bigo_story_draw.h"
#include "pad_menu.h"
#include "bigo_cozy_draw.h"
#include "bigo_job_draw.h"
#include "bigo_bodies.h"
#include "bigo_office_draw.h"
#include "bigo_campus_draw.h"
#include "bigo_rig_draw.h"
#include "bigo_duck_draw.h"
#include "bigo_hound_draw.h"
#include "bigo_raptor_draw.h"
#include "bigo_shark_draw.h"
#include "bigo_squad_draw.h"
#include "bigo_heli_draw.h"
#include "bigo_taxi_draw.h"
#include "../../../packages/ui/lang.h"
#include "../../../packages/simulation/bigo_rivals.h"
#include "../../../packages/world/bigo_isles.h"
#include "../../../packages/world/bigo_lots.h"
#include "../../../packages/simulation/witness_ai.h"

#include <SDL2/SDL.h>
#include "game_clock.h"
#include <SDL2/SDL_opengl.h>
#if defined(__ANDROID__)
int gluProject(GLdouble ox, GLdouble oy, GLdouble oz, const GLdouble *model, const GLdouble *proj, const GLint *view, GLdouble *wx, GLdouble *wy, GLdouble *wz);
#else
#include <GL/glu.h>
#endif
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

void draw_string(const char *str, float x, float y, float size);   /* main.c: the 5x7 turtle font */

static const float k_gold[3] = { 1.0f, 0.82f, 0.2f };
static const float k_cyan[3] = { 0.35f, 0.95f, 1.0f };

/* ---- 2D: what is written here in English is drawn in the player's language (packages/ui/lang.h) --------------------------- */
static void text2d(const char *s, float x, float y, float size, float r, float g, float b) {
    s = tr(s);
    glDisable(GL_BLEND);                /* words are words, whatever was drawn before them */
    glColor4f(0.0f, 0.0f, 0.0f, 1.0f);
    draw_string(s, x + size * 0.7f, y - size * 0.7f, size);
    glColor4f(r, g, b, 1.0f);
    draw_string(s, x, y, size);
    glEnable(GL_BLEND);
}
static float text_w(const char *s, float size) { return gh_text_w(s, size); }
static void text2d_c(const char *s, float cx, float y, float size, float r, float g, float b) {
    size = gh_fit(s, size, 1250.0f);
    text2d(s, cx - text_w(s, size) * 0.5f, y, size, r, g, b);
}
static void text2d_in(const char *s, float cx, float y, float size, float w, float r, float g, float b) {   /* no wider than w */
    float k = gh_fit(s, size, w);
    text2d_c(s, cx, y - (size - k) * 3.5f, k, r, g, b);
}
static void rect2d(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
static void frame2d(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
static void begin2d(void) {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1280, 0, 720, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
}
static void end2d(void) {
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}

/* ---- 3D ------------------------------------------------------------------------------------------------------------- */
static void box3(float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, float a) {
    float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, y0 = cy - h * 0.5f, y1 = cy + h * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex3f(x0, y0, z1); glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1); glVertex3f(x0, y1, z1);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y0, z0);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1); glVertex3f(x0, y1, z0);
    glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y1, z1); glVertex3f(x1, y0, z1);
    glVertex3f(x0, y1, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y1, z0); glVertex3f(x0, y1, z0);
    glVertex3f(x0, y0, z1); glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1);
    glEnd();
}
static const BigoCity *g_lie_of;
float bigo_client_lie(float x, float z, float cx, float cz) {
    if (!g_lie_of || !g_lie_of->built) return 0.0f;
    float d = bigo_city_ground_y(g_lie_of, x, z) - bigo_city_ground_y(g_lie_of, cx, cz);
    return d > 25.0f || d < -25.0f ? 0.0f : d;
}
static void ring3(float x, float y, float z, float rad, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 48; i++) {
        float t = (float)i / 48.0f * 6.2831853f;
        glVertex3f(x + cosf(t) * rad, y + bigo_client_lie(x + cosf(t) * rad, z + sinf(t) * rad, x, z), z + sinf(t) * rad);
    }
    glEnd();
}

/* ---- the Giant Zombie Bug --------------------------------------------------------------------------------------
 * A city-sized insect gone wrong: a hunched armoured thorax, a swollen segmented abdomen split by seams that glow the
 * horde's sick green, a low head with two working mandibles and red-lit eyes, six jointed legs walking a tripod gait.
 * Each instar is bigger and darker: a hatchling's shell is pale and soft-looking, the third instar near-black and
 * violet. Drawn about its own feet, facing local +z (witness_ai's heading). mode 0 alive, 1 a shed husk (alpha), 2 dead
 * on its back. molt 0..1: the seams pulse faster as the next molt comes. */
static void bug_shell_rgb(int instar, float *r, float *g, float *b) {
    if (instar <= 1) { *r = 0.46f; *g = 0.52f; *b = 0.42f; }
    else if (instar == 2) { *r = 0.18f; *g = 0.27f; *b = 0.3f; }
    else { *r = 0.13f; *g = 0.08f; *b = 0.2f; }
}
static void bug_leg(float hx, float hy, float hz, float side, float swing_deg, float lift, float sc, float r, float g, float b, float a) {
    glPushMatrix();
    glTranslatef(hx, hy, hz);
    glRotatef(swing_deg, 0.0f, 1.0f, 0.0f);
    /* the upper leg up and out, the knee, the lower leg down to the street */
    glPushMatrix();
    glRotatef(side * (-35.0f - lift * 20.0f), 0.0f, 0.0f, 1.0f);
    box3(side * 1.3f * sc, 0.0f, 0.0f, 2.6f * sc, 0.32f * sc, 0.32f * sc, r, g, b, a);
    glTranslatef(side * 2.55f * sc, 0.0f, 0.0f);
    glRotatef(side * (95.0f + lift * 15.0f), 0.0f, 0.0f, 1.0f);
    box3(side * 1.55f * sc, 0.0f, 0.0f, 3.1f * sc, 0.24f * sc, 0.24f * sc, r * 0.8f, g * 0.8f, b * 0.8f, a);
    box3(side * 3.1f * sc, 0.0f, 0.0f, 0.35f * sc, 0.35f * sc, 0.35f * sc, 0.08f, 0.08f, 0.08f, a);   /* the claw */
    glPopMatrix();
    glPopMatrix();
}
static void draw_bug(float x, float y, float z, float yaw, int instar, float moving, float molt, unsigned now_ms, int mode, float alpha) {
    float sc = instar <= 1 ? 1.0f : instar == 2 ? 1.35f : 1.75f;
    float r, g, b;
    bug_shell_rgb(instar, &r, &g, &b);
    if (mode == 1) { r = 0.85f; g = 0.78f; b = 0.55f; }   /* the shed husk: pale, papery */
    float a = mode == 1 ? alpha : 1.0f;
    float t = (float)now_ms * 0.001f;
    float gait = mode == 0 ? t * (6.0f + 4.0f * moving) : 0.0f;
    float stride = mode == 0 ? (moving > 0.05f ? 22.0f : 4.0f) : 0.0f;
    float bob = mode == 0 ? fabsf(sinf(gait)) * 0.15f * sc * (moving > 0.05f ? 1.0f : 0.3f) : 0.0f;
    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(yaw, 0.0f, 1.0f, 0.0f);
    if (mode == 2) { glTranslatef(0.0f, 3.2f * sc, 0.0f); glRotatef(180.0f, 0.0f, 0.0f, 1.0f); }   /* dead: on its back */
    float body_y = 2.6f * sc + bob;
    /* thorax: armoured, hunched, a ridge down the back */
    box3(0.0f, body_y, 0.0f, 2.6f * sc, 1.7f * sc, 2.4f * sc, r, g, b, a);
    box3(0.0f, body_y + 0.95f * sc, 0.0f, 0.5f * sc, 0.45f * sc, 2.2f * sc, r * 0.7f, g * 0.7f, b * 0.7f, a);
    /* abdomen: three swollen segments trailing back and down */
    for (int s = 0; s < 3; s++) {
        float k = 1.0f - (float)s * 0.18f, sz = -2.3f * sc - (float)s * 1.7f * sc;
        box3(0.0f, body_y - 0.15f * sc * (float)s + 0.2f * sc, sz, 3.2f * k * sc, 2.1f * k * sc, 1.65f * sc, r * 0.9f, g * 0.9f, b * 0.9f, a);
    }
    /* the seams: the infection showing through the shell; they pulse faster as the molt comes */
    if (mode != 1) {
        float rate = 0.004f + 0.02f * molt, glow = mode == 2 ? 0.15f : 0.55f + 0.45f * sinf((float)now_ms * rate);
        for (int s = 0; s < 3; s++) {
            float k = 1.0f - (float)s * 0.18f, sz = -2.3f * sc - (float)s * 1.7f * sc - 0.85f * sc;
            box3(0.0f, body_y - 0.15f * sc * (float)s + 0.2f * sc, sz, 3.0f * k * sc, 1.9f * k * sc, 0.12f * sc,
                 0.35f * glow, 1.0f * glow, 0.3f * glow, a);
        }
        box3(0.0f, body_y + 1.0f * sc, -3.8f * sc, 0.25f * sc, 0.2f * sc, 4.6f * sc, 0.35f * glow, 1.0f * glow, 0.3f * glow, a);
    }
    /* head: low and forward, red-lit eyes, two mandibles working */
    float hz_ = 1.9f * sc;
    box3(0.0f, body_y - 0.2f * sc, hz_, 1.7f * sc, 1.2f * sc, 1.4f * sc, r * 0.85f, g * 0.85f, b * 0.85f, a);
    if (mode != 1) {
        float er = mode == 2 ? 0.25f : 1.0f;
        box3(-0.5f * sc, body_y + 0.1f * sc, hz_ + 0.72f * sc, 0.32f * sc, 0.26f * sc, 0.06f * sc, er, 0.1f, 0.08f, a);
        box3(0.5f * sc, body_y + 0.1f * sc, hz_ + 0.72f * sc, 0.32f * sc, 0.26f * sc, 0.06f * sc, er, 0.1f, 0.08f, a);
    }
    float jaw = mode == 0 ? 18.0f + 14.0f * sinf(t * 9.0f) : 8.0f;
    for (int sd = -1; sd <= 1; sd += 2) {
        glPushMatrix();
        glTranslatef((float)sd * 0.55f * sc, body_y - 0.55f * sc, hz_ + 0.65f * sc);
        glRotatef((float)sd * -jaw, 0.0f, 1.0f, 0.0f);
        box3(0.0f, 0.0f, 0.6f * sc, 0.25f * sc, 0.22f * sc, 1.3f * sc, 0.1f, 0.09f, 0.08f, a);
        glPopMatrix();
    }
    /* antennae */
    glLineWidth(2.0f);
    glColor4f(r * 0.6f, g * 0.6f, b * 0.6f, a);
    glBegin(GL_LINES);
    for (int sd = -1; sd <= 1; sd += 2) {
        float w = mode == 0 ? sinf(t * 3.0f + (float)sd) * 0.4f : 0.0f;
        glVertex3f((float)sd * 0.35f * sc, body_y + 0.4f * sc, hz_ + 0.5f * sc);
        glVertex3f((float)sd * (1.2f + w) * sc, body_y + 1.8f * sc, hz_ + 2.4f * sc);
    }
    glEnd();
    /* six legs, a tripod gait: front-left, middle-right, back-left together, then the other three */
    for (int i = 0; i < 3; i++) {
        float lz = (0.9f - (float)i * 0.9f) * sc, base = 25.0f - (float)i * 25.0f;
        for (int sd = -1; sd <= 1; sd += 2) {
            int group = (i + (sd > 0)) & 1;
            float ph = gait + (group ? 3.14159f : 0.0f);
            float swing = base * (float)sd * -1.0f + sinf(ph) * stride;
            float lift = mode == 2 ? 1.0f : (cosf(ph) > 0.0f ? cosf(ph) * (stride > 5.0f ? 1.0f : 0.0f) : 0.0f);
            bug_leg((float)sd * 1.1f * sc, body_y - 0.3f * sc, lz, (float)sd, swing, lift, sc, r * 0.8f, g * 0.8f, b * 0.8f, a);
        }
    }
    glPopMatrix();
}

/* one of your zombies: a zombie's shape; the vat's green, the Crypt's and the Gravedigger's violet */
static void draw_ally(const BigoClone *cl, int k, unsigned now_ms, float pulse) {
    float sway = sinf((float)now_ms * 0.012f + (float)k * 2.0f) * 0.25f;
    float cr = 0.42f, cg = 0.3f, cb = 0.62f, rr = 0.75f, rg = 0.45f, rb = 1.0f, a = 1.0f;
    if (cl->kind == BIGO_ALLY_VAT) { cr = 0.28f; cg = 0.55f; cb = 0.30f; rr = 0.55f; rg = 1.0f; rb = 0.35f; }
    if (cl->kind == BIGO_ALLY_RISEN && cl->until_ms > now_ms && cl->until_ms - now_ms < 2500u && (now_ms / 150u) % 2u) a = 0.4f;   /* about to crumble */
    float rise = cl->born_ms && now_ms - cl->born_ms < 600u ? (float)(now_ms - cl->born_ms) / 600.0f : 1.0f;   /* clawing up */
    glPushMatrix();
    glTranslatef(cl->x, cl->y - (1.0f - rise) * HU(4.5f), cl->z);
    glRotatef(cl->yaw, 0.0f, 1.0f, 0.0f); glScalef(HUMANOID_SIZE, HUMANOID_SIZE, HUMANOID_SIZE);
    box3(-0.45f, 1.0f, 0.0f, 0.4f, 2.0f, 0.45f, cr * 0.65f, cg * 0.65f, cb * 0.65f, a);        /* legs */
    box3(0.45f, 1.0f, 0.0f, 0.4f, 2.0f, 0.45f, cr * 0.65f, cg * 0.65f, cb * 0.65f, a);
    box3(0.0f, 3.0f, 0.15f, 1.4f, 2.0f, 0.8f, cr, cg, cb, a);                                  /* body, hunched */
    box3(0.0f, 4.45f, 0.45f, 0.85f, 0.85f, 0.85f, cr * 1.4f, cg * 1.2f, cb * 1.4f, a);         /* head */
    box3(-0.95f, 3.4f, 0.9f + sway, 0.35f, 0.35f, 1.6f, cr, cg, cb, a);                        /* arms out */
    box3(0.95f, 3.4f, 0.9f - sway, 0.35f, 0.35f, 1.6f, cr, cg, cb, a);
    box3(0.0f, 4.55f, 0.9f, 0.6f, 0.14f, 0.05f, rr, rg, rb, a);                                /* eyes */
    glPopMatrix();
    glLineWidth(2.0f);
    ring3(cl->x, cl->y + 0.15f, cl->z, 0.9f, rr, rg, rb, (0.5f + 0.4f * pulse) * a);
    if (cl->max_hp > 0 && cl->hp < cl->max_hp) {   /* hurt: the ring shows what is left */
        float f = (float)cl->hp / (float)cl->max_hp;
        glColor4f(1.0f - f, f, 0.2f, 0.9f * a);
        glBegin(GL_LINE_STRIP);
        for (int i = 0; i <= 24; i++) {
            float u = (float)i / 24.0f * 6.2831853f * f;
            glVertex3f(cl->x + cosf(u) * 1.1f, cl->y + 0.2f, cl->z + sinf(u) * 1.1f);
        }
        glEnd();
    }
}

/* your horde: the strain's own body with your blue round it, so nobody shoots it for one of theirs */
_Static_assert(BIGO_BODY_IDS >= MAX_CLIENTS + BIGO_CLONES_MAX, "a walk for each of yours");
int bigo_strain_size_pct(int);   /* PARENA */
static void draw_brood(const BigoRun *r, const BigoClone *cl, int k, unsigned now_ms, float pulse) {
    float rise = now_ms - cl->born_ms < 600u ? (float)(now_ms - cl->born_ms) / 600.0f : 1.0f, bit = cl->next_bite_ms > now_ms ? (float)(cl->next_bite_ms - now_ms) / 900.0f : 0.0f;
    BigoBodyPose q = { .id = MAX_CLIENTS + k, .x = cl->x, .y = cl->y, .z = cl->z, .now_ms = now_ms, .attack = bit > 0.6f ? (bit - 0.6f) * 2.5f : 0.0f,
                       .scale = (float)bigo_strain_size_pct(cl->strain) / 100.0f, .light = 1.0f, .rim = { 0.25f, 0.85f, 1.0f, 1.0f } };
    static struct { unsigned key; CitizenAvatar a; } who[BIGO_CLONES_MAX];                    /* yours were people too */
    unsigned key = (cl->born_ms ^ (unsigned)k * 977u) | 1u; if (who[k].key != key) { who[k].key = key; witness_ai_person(key, 0, &who[k].a); }
    q.who = &who[k].a;
    bigo_throw_pose(r, MAX_CLIENTS + k, now_ms, &q.lift, &q.tumble);
    glPushMatrix();
    glTranslatef(cl->x, cl->y - (1.0f - rise) * HU(6.0f), cl->z);
    glRotatef(cl->yaw, 0.0f, 1.0f, 0.0f);
    bigo_body_draw(cl->strain > 0 ? BIGO_BODY_FROST + cl->strain - 1 : BIGO_BODY_SHAMBLER, &q);
    glPopMatrix();
    if (q.tumble > 0.0f) return;   /* in the air: no ring */
    glLineWidth(2.5f);
    float f = cl->max_hp > 0 ? (float)cl->hp / (float)cl->max_hp : 1.0f;   /* the ring is its health */
    glColor4f(0.25f, 0.85f, 1.0f, 0.6f + 0.3f * pulse);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 24; i++) { float u = (float)i / 24.0f * 6.2831853f * f; glVertex3f(cl->x + cosf(u) * 1.2f * q.scale, cl->y + 0.2f, cl->z + sinf(u) * 1.2f * q.scale); }
    glEnd();
}

void bigo_client_strain_rgb(int strain, float *r, float *g, float *b) {
    static const float c[BIGO_STRAINS][3] = { { 0.6f, 0.6f, 0.6f }, { 0.20f, 0.50f, 1.0f }, { 0.25f, 0.95f, 0.25f }, { 1.0f, 0.90f, 0.10f },
        { 1.0f, 0.48f, 0.08f }, { 1.0f, 0.10f, 0.10f } };
    const float *q = c[strain > 0 && strain < BIGO_STRAINS ? strain : 0];
    *r = q[0]; *g = q[1]; *b = q[2];
}
static void glow_column(float x, float y, float z, float w, float h, float r, float g, float b, float a) {
    glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    box3(x, y + h * 0.5f, z, w, h, w, r, g, b, a);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
}
/* a strand of DNA: two spines and their rungs, turning, in its strain's colour */
static void draw_strand(const BigoStrand *t, int k, unsigned now_ms) {
    float r, g, b, a = t->until_ms > now_ms && t->until_ms - now_ms < 5000u && (now_ms / 200u) % 2u ? 0.35f : 1.0f;   /* blinks out */
    bigo_client_strain_rgb(t->strain, &r, &g, &b);
    for (int i = 0; i < 8; i++) {
        float an = (float)now_ms * 0.003f + (float)k + (float)i * 0.75f, ox = cosf(an) * 0.7f, oz = sinf(an) * 0.7f, y = t->y + 1.0f + (float)i * 0.42f;
        box3(t->x + ox, y, t->z + oz, 0.36f, 0.36f, 0.36f, r, g, b, a);
        box3(t->x - ox, y, t->z - oz, 0.36f, 0.36f, 0.36f, r * 0.6f + 0.4f, g * 0.6f + 0.4f, b * 0.6f + 0.4f, a);
        if (i & 1) box3(t->x, y, t->z, 0.18f, 0.12f, 0.18f, 1.0f, 1.0f, 1.0f, a);
    }
    glow_column(t->x, t->y, t->z, 0.7f, 9.0f, r, g, b, 0.22f * a);
}
static void draw_launcher(float x, float y, float z, unsigned now_ms, float pulse) {
    glPushMatrix();
    glTranslatef(x, y + 3.0f + 0.4f * sinf((float)now_ms * 0.003f), z);
    glRotatef((float)now_ms * 0.06f, 0.0f, 1.0f, 0.0f);
    box3(0.0f, 0.0f, 0.0f, 0.9f, 0.9f, 5.0f, 0.25f, 0.32f, 0.22f, 1.0f);
    box3(0.0f, 0.0f, 2.8f, 1.2f, 1.2f, 0.9f, 0.85f, 0.2f, 0.12f, 1.0f);
    box3(0.0f, 0.0f, -2.6f, 1.2f, 1.2f, 0.5f, 0.15f, 0.15f, 0.17f, 1.0f);
    box3(0.0f, -0.9f, 0.3f, 0.35f, 1.1f, 0.5f, 0.12f, 0.12f, 0.14f, 1.0f);
    glPopMatrix();
    glow_column(x, y, z, 1.2f, 90.0f, 1.0f, 0.3f, 0.12f, 0.16f + 0.12f * pulse);
}
static void draw_roof_shield(float x, float y, float z, unsigned now_ms, float pulse) {
    glPushMatrix();
    glTranslatef(x, y + 2.4f, z);
    glRotatef((float)now_ms * 0.08f, 0.0f, 1.0f, 0.0f);
    glRotatef(45.0f, 1.0f, 0.0f, 1.0f);
    box3(0.0f, 0.0f, 0.0f, 1.6f, 1.6f, 1.6f, 0.15f, 0.55f, 1.0f, 1.0f);
    glPopMatrix();
    glow_column(x, y, z, 1.0f, 60.0f, 0.25f, 0.6f, 1.0f, 0.14f + 0.1f * pulse);
}

/* biomatter: a red wet lump, bigger for more of it */
static void draw_lump(const BigoLump *q, int k, unsigned now_ms) {
    float a = q->until_ms > now_ms && q->until_ms - now_ms < 6000u && (now_ms / 200u) % 2u ? 0.35f : 1.0f;
    float s = 0.7f + 0.16f * (float)(q->amount > 12 ? 12 : q->amount), beat = 1.0f + 0.07f * sinf((float)now_ms * 0.006f + (float)k);
    glPushMatrix();
    glTranslatef(q->x, q->y, q->z);
    glRotatef((float)(k * 67), 0.0f, 1.0f, 0.0f);
    box3(0.0f, 0.35f * s, 0.0f, 1.7f * s * beat, 0.7f * s, 1.3f * s, 0.55f, 0.07f, 0.14f, a);
    box3(0.35f * s, 0.75f * s, 0.1f * s, 0.8f * s, 0.6f * s * beat, 0.8f * s, 0.85f, 0.20f, 0.30f, a);
    box3(-0.5f * s, 0.6f * s, -0.2f * s, 0.5f * s, 0.5f * s, 0.5f * s, 0.95f, 0.62f, 0.60f, a);
    glPopMatrix();
    glow_column(q->x, q->y, q->z, 0.5f, 6.0f, 1.0f, 0.2f, 0.35f, 0.20f * a);
}
/* the world's matrices, kept for the names over heads (the HUD pass projects with them) */
static GLdouble g_wm[16], g_wp[16];
static GLint g_wv[4];
static int g_have_world = 0;

/* whose world it is (bodies are the engine's): the host says so once a frame */
static const ServerState *g_draw_state = NULL;
void bigo_client_state(const ServerState *s) { g_draw_state = s; }
void bigo_client_draw_world(const BigoRun *r, const BigoCity *c, float hx, float hy, float hz, unsigned now_ms) {
    g_lie_of = c;
    if (!r) return;
    glGetDoublev(GL_MODELVIEW_MATRIX, g_wm); glGetDoublev(GL_PROJECTION_MATRIX, g_wp); glGetIntegerv(GL_VIEWPORT, g_wv);
    g_have_world = 1;
    (void)hy;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    float pulse = 0.5f + 0.5f * sinf((float)now_ms * 0.005f);
    if (r->cozy.on) bigo_cozy_draw_world(r, c, g_draw_state, hx, hy, hz, now_ms);
    bigo_taxi_draw_world(r, c, now_ms); bigo_job_draw_world(r, c, now_ms); bigo_office_draw(r, hx, hy, hz, now_ms); bigo_campus_folk_draw(r, hx, hy, hz, now_ms);
    {   /* SHANKPIT_BIGO_PEOPLESHOW=1..3 (a debug view): people in a row, 17 to the north of where you came to stand, looking at you */
        static const char *show; static int asked; static float px = 1e9f, pz;
        if (!asked) { asked = 1; show = getenv("SHANKPIT_BIGO_PEOPLESHOW"); }
        if (show && r->phase == BIGO_PHASE_PLAY) {
            float y = hy;
            if ((hx - px) * (hx - px) + (hz - pz) * (hz - pz) > 900.0f) { px = hx; pz = hz; }
            if (c) bigo_city_street_y(c, px, pz - 17.0f, &y);
            glPushMatrix(); glTranslatef(px, y, pz - 17.0f); bigo_bodies_show(atoi(show), now_ms); glPopMatrix();
        }
    }
    /* pickups: scrap crates, and the shrines on the rooftops with a column of light you can see across the city */
    if (c) {
        for (int k = 0; k < c->pickup_count; k++) {
            const BigoPickup *p = &c->pickups[k];
            if (p->taken) continue;
            float dx = p->x - hx, dz = p->z - hz;
            if (dx * dx + dz * dz > 900.0f * 900.0f) continue;
            if (p->kind == BIGO_PICKUP_SHRINE) {
                float bob = 2.0f + sinf((float)now_ms * 0.003f + (float)k) * 0.8f;
                box3(p->x, p->y + bob, p->z, 3.0f, 3.0f, 3.0f, k_gold[0], k_gold[1], k_gold[2], 1.0f);
                glDepthMask(GL_FALSE);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE);
                box3(p->x, p->y + 120.0f, p->z, 1.6f, 240.0f, 1.6f, 1.0f, 0.85f, 0.35f, 0.18f + 0.1f * pulse);
                box3(p->x, p->y + bob, p->z, 6.0f, 6.0f, 6.0f, 1.0f, 0.8f, 0.3f, 0.25f);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glDepthMask(GL_TRUE);
            } else if (p->kind == BIGO_PICKUP_SHIELD) {
                draw_roof_shield(p->x, p->y, p->z, now_ms, pulse);
            } else if (p->kind == BIGO_PICKUP_LAUNCHER) {
                if (!r->launcher) draw_launcher(p->x, p->y, p->z, now_ms, pulse);
            } else {
                box3(p->x, p->y + 1.0f, p->z, 2.4f, 2.0f, 2.4f, 0.85f, 0.45f, 0.12f, 1.0f);
                box3(p->x, p->y + 2.1f, p->z, 2.6f, 0.3f, 2.6f, 0.35f, 0.25f, 0.15f, 1.0f);
                glDepthMask(GL_FALSE);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE);
                box3(p->x, p->y + 9.0f, p->z, 0.5f, 16.0f, 0.5f, 1.0f, 0.55f, 0.15f, 0.12f + 0.12f * pulse);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glDepthMask(GL_TRUE);
            }
        }
    }
    if (r->launcher_drop.strain) draw_launcher(r->launcher_drop.x, r->launcher_drop.y, r->launcher_drop.z, now_ms, pulse);
    for (int k = 0; k < BIGO_STRANDS_MAX; k++) if (r->strands[k].strain) draw_strand(&r->strands[k], k, now_ms);
    /* your zombies */
    for (int k = 0; k < BIGO_CLONES_MAX; k++) if (r->clones[k].active) { if (r->clones[k].kind == BIGO_ALLY_BROOD) draw_brood(r, &r->clones[k], k, now_ms, pulse); else draw_ally(&r->clones[k], k, now_ms, pulse); }
    if (r->jet_on) for (int i = -1; i <= 1; i += 2) {   /* the jets' fire, from the small of your back down */
        for (int q = 0; q < 4; q++) {
            float f = (float)((now_ms / 25u + (unsigned)q * 7u) % 9u) / 9.0f, s = 0.75f - 0.15f * (float)q;
            box3(hx + (float)i * 0.7f, hy + 0.2f - 1.1f * (float)q - f, hz, s, 1.3f, s, 1.0f, 0.85f - 0.2f * (float)q, 0.35f - 0.1f * (float)q, 0.85f - 0.18f * (float)q);
        }
    }
    if (r->car_throw.state == BIGO_THROW_FLY && !r->car_throw.dud) {
        const BigoCarThrow *t = &r->car_throw;
        glLineWidth(5.0f);
        ring3(t->x1, t->y1 + 0.3f, t->z1, 8.5f, t->side < 0 ? 0.25f : 1.0f, t->side < 0 ? 0.85f : 0.4f, t->side < 0 ? 1.0f : 0.1f, 0.6f + 0.4f * pulse);
    }
    for (int k = 0; k < BIGO_THROWS_MAX; k++) {   /* somebody is in the air: where they will land, and the streak behind them */
        const BigoThrow *t = &r->throws[k];
        if (t->state != BIGO_THROW_FLY || now_ms < t->t0 || now_ms >= t->t1) continue;
        int body = t->cargo, mine = t->side < 0;
        float u = (float)(now_ms - t->t0) / (float)(t->t1 - t->t0), cr = mine ? 0.25f : 1.0f, cg = mine ? 0.85f : 0.15f, cb = mine ? 1.0f : 0.1f;
        float bx = body >= MAX_CLIENTS ? r->clones[body - MAX_CLIENTS].x : t->x0 + (t->x1 - t->x0) * u, bz = body >= MAX_CLIENTS ? r->clones[body - MAX_CLIENTS].z : t->z0 + (t->z1 - t->z0) * u;
        float dist = sqrtf((t->x1 - t->x0) * (t->x1 - t->x0) + (t->z1 - t->z0) * (t->z1 - t->z0));
        glLineWidth(4.0f);
        ring3(t->x1, t->y1 + 0.25f, t->z1, 6.0f * (1.35f - 0.5f * u), cr, cg, cb, 0.35f + 0.6f * u);
        if (dist < 1.0f) continue;
        for (int i = 1; i <= 5; i++) {
            float w = u - 0.045f * (float)i, arc = (3.0f + 0.2f * dist) * 4.0f * w * (1.0f - w), s = 1.5f - 0.24f * (float)i;
            if (w <= 0.0f) break;
            box3(bx - (t->x1 - t->x0) * 0.045f * (float)i, t->y0 + (t->y1 - t->y0) * w + arc + 3.5f, bz - (t->z1 - t->z0) * 0.045f * (float)i, s, s, s, cr, cg, cb, 0.45f - 0.08f * (float)i);
        }
    }
    for (int k = 0; k < BIGO_LUMPS_MAX; k++) if (r->lumps[k].amount) draw_lump(&r->lumps[k], k, now_ms);
    /* the Giant Zombie Bugs, alive and dead, and the shells they shed */
    for (int k = 0; k < BIGO_BUGS_MAX; k++) {
        const BigoBug *b = &r->bugs[k];
        if (!b->slot) continue;
        draw_bug(b->x, b->y, b->z, b->yaw, b->instar, b->moving, b->molt, now_ms, b->dead_ms ? 2 : 0, 1.0f);
        if (!b->dead_ms && b->max_hp > 0) {   /* its health, a ring at its feet that closes as it bleeds */
            float sc = b->instar <= 1 ? 1.0f : b->instar == 2 ? 1.35f : 1.75f, f = (float)b->hp / (float)b->max_hp;
            glLineWidth(3.0f);
            glColor4f(1.0f, 0.25f + 0.5f * f, 0.15f, 0.85f);
            glBegin(GL_LINE_STRIP);
            for (int i = 0; i <= 40; i++) {
                float u = (float)i / 40.0f * 6.2831853f * f;
                glVertex3f(b->x + cosf(u) * 6.5f * sc, b->y + 0.25f + bigo_client_lie(b->x + cosf(u) * 6.5f * sc, b->z + sinf(u) * 6.5f * sc, b->x, b->z), b->z + sinf(u) * 6.5f * sc);
            }
            glEnd();
        }
    }
    for (int k = 0; k < BIGO_FX_MAX; k++) {
        const BigoFx *f = &r->fx[k];
        if (f->kind != BIGO_FX_HUSK || now_ms < f->start_ms || now_ms >= f->end_ms) continue;
        float u = (float)(now_ms - f->start_ms) / (float)(f->end_ms - f->start_ms);
        glDepthMask(GL_FALSE);
        draw_bug(f->x0, f->y0, f->z0, f->x1, (int)f->y1, 0.0f, 0.0f, now_ms, 1, 0.55f * (1.0f - u * u));
        glDepthMask(GL_TRUE);
    }
    /* BIG RIG, and what he does to the ground */
    bigo_rig_draw(&r->rig, now_ms);
    bigo_rig_draw_ground(&r->rig, c, now_ms);
    bigo_duck_draw(r, hx, hy, hz, now_ms);
    bigo_hounds_draw(r, now_ms);
    bigo_raptors_draw(r, now_ms);
    bigo_sharks_draw(r, now_ms); bigo_sharks_draw_ground(r, now_ms);
    if (g_draw_state) bigo_squad_draw(r, g_draw_state, c, now_ms);
    bigo_heli_draw(&r->heli, now_ms); { int ph = g_draw_state ? (int)day_night_clock_phase(&g_draw_state->story_clock) : 1; bigo_heli_draw_air(&r->heli, c, ph == 3 ? 1.0f : ph == 1 ? 0.0f : 0.45f, now_ms); }
    /* the pack's shots and the ultimates */
    glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (int k = 0; k < BIGO_FX_MAX; k++) {
        const BigoFx *f = &r->fx[k];
        if (!f->kind || now_ms < f->start_ms || now_ms >= f->end_ms) continue;
        float t = (float)(now_ms - f->start_ms) / (float)(f->end_ms - f->start_ms), a = 1.0f - t;
        switch (f->kind) {
        case BIGO_FX_LASER:
            glLineWidth(3.0f);
            glColor4f(k_cyan[0], k_cyan[1], k_cyan[2], a);
            glBegin(GL_LINES); glVertex3f(f->x0, f->y0, f->z0); glVertex3f(f->x1, f->y1, f->z1); glEnd();
            box3(f->x1, f->y1, f->z1, 1.5f, 1.5f, 1.5f, k_cyan[0], k_cyan[1], k_cyan[2], a * 0.6f);
            break;
        case BIGO_FX_RAY: {   /* a scientist's: a crooked line of their colour */
            float cr, cg, cb, dx = f->x1 - f->x0, dy = f->y1 - f->y0, dz = f->z1 - f->z0;
            bigo_client_strain_rgb((int)f->radius, &cr, &cg, &cb);
            for (int pass = 0; pass < 2; pass++) {
                glLineWidth(pass ? 2.0f : 5.0f);
                glColor4f(pass ? 1.0f : cr, pass ? 1.0f : cg, pass ? 1.0f : cb, a);
                glBegin(GL_LINE_STRIP);
                for (int i = 0; i <= 14; i++) {
                    float u = (float)i / 14.0f, j = i == 0 || i == 14 ? 0.0f : 0.45f, q = (float)i * 2.4f + (float)now_ms * 0.05f;
                    glVertex3f(f->x0 + dx * u + sinf(q) * j, f->y0 + dy * u + cosf(q * 1.3f) * j, f->z0 + dz * u + cosf(q) * j);
                }
                glEnd();
            }
            box3(f->x1, f->y1, f->z1, 1.3f, 1.3f, 1.3f, cr, cg, cb, a * 0.6f);
            break;
        }
        case BIGO_FX_SHOT:   /* a Man's bullet: hot white, the flash at his end */
            glLineWidth(2.5f);
            glColor4f(1.0f, 0.95f, 0.7f, a);
            glBegin(GL_LINES); glVertex3f(f->x0, f->y0, f->z0); glVertex3f(f->x1, f->y1, f->z1); glEnd();
            box3(f->x0, f->y0, f->z0, 1.1f, 1.1f, 1.1f, 1.0f, 0.75f, 0.25f, a);
            break;
        case BIGO_FX_RAIL:
            glLineWidth(5.0f);
            glColor4f(0.85f, 0.6f, 1.0f, a);
            glBegin(GL_LINES); glVertex3f(f->x0, f->y0, f->z0); glVertex3f(f->x1, f->y1, f->z1); glEnd();
            break;
        case BIGO_FX_SHELL: {
            /* the arc in, then the blast */
            glLineWidth(2.0f);
            glColor4f(1.0f, 0.6f, 0.2f, a * 0.7f);
            glBegin(GL_LINE_STRIP);
            for (int i = 0; i <= 16; i++) {
                float u = (float)i / 16.0f;
                glVertex3f(f->x0 + (f->x1 - f->x0) * u, f->y0 + (f->y1 - f->y0) * u + sinf(u * 3.14159f) * 30.0f, f->z0 + (f->z1 - f->z0) * u);
            }
            glEnd();
            float rad = f->radius * (0.3f + 0.7f * t);
            box3(f->x1, f->y1 + rad * 0.3f, f->z1, rad, rad * 0.6f, rad, 1.0f, 0.5f, 0.15f, a * 0.35f);
            ring3(f->x1, f->y1 + 0.3f, f->z1, rad, 1.0f, 0.7f, 0.2f, a);
            break;
        }
        case BIGO_FX_BEAM: {
            float dx = f->x1 - f->x0, dz = f->z1 - f->z0, len = sqrtf(dx * dx + dz * dz);
            if (len < 0.01f) break;
            float px = -dz / len * f->radius, pz = dx / len * f->radius;
            glColor4f(1.0f, 0.95f, 0.6f, a * 0.55f);
            glBegin(GL_QUADS);
            glVertex3f(f->x0 + px, f->y0 - 3.0f, f->z0 + pz); glVertex3f(f->x1 + px, f->y1 - 3.0f, f->z1 + pz);
            glVertex3f(f->x1 - px, f->y1 - 3.0f, f->z1 - pz); glVertex3f(f->x0 - px, f->y0 - 3.0f, f->z0 - pz);
            glVertex3f(f->x0, f->y0 - 3.0f - f->radius * 0.5f, f->z0); glVertex3f(f->x1, f->y1 - 3.0f - f->radius * 0.5f, f->z1);
            glVertex3f(f->x1, f->y1 - 3.0f + f->radius * 0.5f, f->z1); glVertex3f(f->x0, f->y0 - 3.0f + f->radius * 0.5f, f->z0);
            glEnd();
            break;
        }
        case BIGO_FX_RING:
            glLineWidth(4.0f);
            ring3(f->x0, f->y0, f->z0, f->radius * (0.2f + 0.8f * t), 1.0f, 0.85f, 0.4f, a);
            ring3(f->x0, f->y0 + 2.0f, f->z0, f->radius * (0.1f + 0.9f * t), 1.0f, 0.6f, 0.9f, a * 0.6f);
            break;
        case BIGO_FX_FREEZE:
            glLineWidth(3.0f);
            ring3(f->x0, f->y0, f->z0, f->radius, 0.55f, 0.85f, 1.0f, 0.5f + 0.3f * pulse);
            break;
        case BIGO_FX_SLAM: {   /* a body lands: the ring runs out, the street jumps, the strain's colour flashes */
            float cr = 1.0f, cg = 0.85f, cb = 0.6f, grow = 1.0f - (1.0f - t) * (1.0f - t);
            if (f->x1 > 0.5f) bigo_client_strain_rgb((int)(f->x1 + 0.5f), &cr, &cg, &cb);
            glLineWidth(7.0f * (1.0f - t) + 1.0f);
            ring3(f->x0, f->y0 + 0.3f, f->z0, f->radius * 1.3f * grow, cr, cg, cb, a);
            ring3(f->x0, f->y0 + 0.3f, f->z0, f->radius * 0.8f * grow, 1.0f, 1.0f, 1.0f, a * 0.7f);
            for (int i = 0; i < 14; i++) {   /* bits of the street */
                float u = (float)i * 2.399f, v = 0.5f + 0.5f * sinf((float)i * 7.3f), rr = f->radius * (0.25f + v) * grow, s = (0.35f + 0.4f * v) * (1.0f - 0.6f * t);
                float y = f->y0 + (5.0f + 9.0f * v) * 4.0f * t * (1.0f - t) * 0.6f + 0.2f;
                box3(f->x0 + cosf(u) * rr, y, f->z0 + sinf(u) * rr, s, s, s, i % 3 ? 0.38f : cr, i % 3 ? 0.37f : cg, i % 3 ? 0.36f : cb, 1.0f - t * t);
            }
            glow_column(f->x0, f->y0, f->z0, f->radius * 0.45f * (1.0f - t), 9.0f, cr, cg, cb, 0.45f * a);
            break;
        }
        case BIGO_FX_BITE:
            glLineWidth(4.0f);
            glColor4f(0.55f, 1.0f, 0.35f, a);
            glBegin(GL_LINES); glVertex3f(f->x0, f->y0, f->z0); glVertex3f(f->x1, f->y1, f->z1); glEnd();
            box3(f->x1, f->y1, f->z1, 1.2f, 1.2f, 1.2f, 0.55f, 1.0f, 0.35f, a * 0.7f);
            break;
        case BIGO_FX_RISE: {   /* the crypt: a violet column out of the ground */
            glLineWidth(5.0f);
            glColor4f(0.75f, 0.45f, 1.0f, a);
            glBegin(GL_LINES); glVertex3f(f->x0, f->y0, f->z0); glVertex3f(f->x1, f->y0 + (f->y1 - f->y0) * t, f->z1); glEnd();
            ring3(f->x0, f->y0 + 0.2f, f->z0, f->radius * (0.5f + t), 0.75f, 0.45f, 1.0f, a);
            break;
        }
        case BIGO_FX_PICKUP:
            glLineWidth(6.0f);
            glColor4f(1.0f, 0.85f, 0.4f, a);
            glBegin(GL_LINES); glVertex3f(f->x0, f->y0, f->z0); glVertex3f(f->x1, f->y0 + (f->y1 - f->y0) * t, f->z1); glEnd();
            break;
        default: break;
        }
    }
    glLineWidth(1.0f);
    glDepthMask(GL_TRUE);
    glPopAttrib();
}

/* ---- the backpack, drawn: what you carry and at what level ----------------------------------------------------- */
static void card_color(int card, float *r, float *g, float *b) {
    switch (bigo_run_card_kind(card)) {
    case 0: *r = 1.0f; *g = 0.55f; *b = 0.25f; return;     /* how you fight */
    case 1: *r = 0.45f; *g = 0.95f; *b = 0.6f; return;     /* how you survive */
    default: *r = 0.55f; *g = 0.75f; *b = 1.0f; return;    /* what you are to the city */
    }
}

static void part_color(int part, float *r, float *g, float *b) {
    switch (part) {
    case BIGO_PART_LASER: *r = 0.35f; *g = 0.95f; *b = 1.0f; return;
    case BIGO_PART_RAIL: *r = 0.8f; *g = 0.55f; *b = 1.0f; return;
    case BIGO_PART_CANNON: *r = 1.0f; *g = 0.5f; *b = 0.2f; return;
    case BIGO_PART_GENERATOR: case BIGO_PART_AMPLIFIER: case BIGO_PART_BATTERY: *r = 1.0f; *g = 0.82f; *b = 0.2f; return;
    case BIGO_PART_MENDER: *r = 0.4f; *g = 0.95f; *b = 0.45f; return;
    case BIGO_PART_BULWARK: case BIGO_PART_TITANIUM: *r = 0.5f; *g = 0.65f; *b = 0.95f; return;
    case BIGO_PART_CRYO: *r = 0.6f; *g = 0.9f; *b = 1.0f; return;
    case BIGO_PART_CLONE_VAT: *r = 0.55f; *g = 1.0f; *b = 0.35f; return;
    case BIGO_PART_CRYPT: *r = 0.75f; *g = 0.45f; *b = 1.0f; return;
    default: *r = 0.75f; *g = 0.7f; *b = 0.95f; return;
    }
}
/* level pips: filled up to lv of max */
static void pips(float x, float y, int lv, int max, float r, float g, float b) {
    for (int k = 0; k < max; k++) {
        if (k < lv) rect2d(x + (float)k * 9.0f, y, 7.0f, 7.0f, r, g, b, 0.95f);
        else frame2d(x + (float)k * 9.0f, y, 7.0f, 7.0f, r * 0.6f, g * 0.6f, b * 0.6f, 0.8f);
    }
}
/* the backpack: its parts and their levels; under them the powers you hold, each with what it is doing right now */
static void draw_pack(const BigoRun *r, const ServerState *s, float x0, float ytop, unsigned now_ms) {
    int n = 0, c = 0;
    for (int i = 0; i < BIGO_PART_COUNT; i++) n += r->part[i] > 0;
    for (int i = 0; i < BIGO_CARD_COUNT; i++) c += r->have[i] > 0;
    float row = 20.0f, w = 270.0f, h = row * (float)n + 36.0f + (c ? row * (float)c + 28.0f : 0.0f);
    float y = ytop - 14.0f, pulse = 0.5f + 0.5f * sinf((float)now_ms * 0.008f);
    int fresh = now_ms < r->toast_until_ms;
    rect2d(x0 - 8.0f, ytop - h, w, h + 6.0f, 0.0f, 0.0f, 0.0f, 0.5f);
    text2d("BACKPACK", x0, y, 1.3f, 0.7f, 0.7f, 0.75f);
    y -= 24.0f;
    for (int i = 0; i < BIGO_PART_COUNT; i++) {
        if (!r->part[i]) continue;
        float cr, cg, cb, k = i == r->last_part && fresh ? 0.7f + 0.3f * pulse : 1.0f;
        part_color(i, &cr, &cg, &cb);
        text2d(bigo_run_part_name(i), x0, y, gh_fit(bigo_run_part_name(i), 1.5f, 194.0f), cr * k, cg * k, cb * k);
        pips(x0 + 200.0f, y - 8.0f, r->part[i], bigo_run_part_max(i), cr, cg, cb);
        y -= row;
    }
    if (!c) return;
    y -= 4.0f;
    text2d("POWERS", x0, y, 1.3f, 0.7f, 0.7f, 0.75f);
    y -= 24.0f;
    for (int i = 0; i < BIGO_CARD_COUNT; i++) {
        if (!r->have[i]) continue;
        float cr, cg, cb;
        char st[32];
        int lit = bigo_run_card_status(r, s, i, now_ms, st, (int)sizeof st);
        card_color(i, &cr, &cg, &cb);
        float k = i == r->last_card && fresh ? 0.7f + 0.3f * pulse : 1.0f;
        float sw = st[0] ? gh_fit(st, 1.4f, 118.0f) : 0.0f;
        text2d(bigo_run_card_name(i), x0, y, gh_fit(bigo_run_card_name(i), 1.5f, 246.0f - (st[0] ? text_w(st, sw) : 0.0f)), cr * k, cg * k, cb * k);
        if (st[0]) text2d(st, x0 + 254.0f - text_w(st, sw), y, sw, lit ? 1.0f : 0.6f, lit ? 0.9f : 0.6f, lit ? 0.4f : 0.65f);
        y -= row;
    }
}

/* no line wider than width_chars letters of the 5x7 font; the pitch leaves room for what the language's letters have over and under */
static void wrap_text(const char *s, float cx, float y, float size, int width_chars, float r, float g, float b) {
    char line[256];
    float pitch = size * 0.1f * (float)lang_pitch(lang_get());
    s = tr(s);
    const float in = lang_even(s, size, (float)width_chars * 6.0f * size);
    while (*s) {
        const char *next, *end = lang_line(s, size, in, &next);
        int len = (int)(end - s);
        if (len > (int)sizeof line - 1) len = (int)sizeof line - 1;
        memcpy(line, s, (size_t)len); line[len] = 0;
        float w = lang_width(line, size);
        glDisable(GL_BLEND);                               /* it is translated already: text2d() would look a piece of it up */
        glColor4f(0, 0, 0, 1); draw_string(line, cx - w * 0.5f + size * 0.7f, y - size * 0.7f, size);
        glColor4f(r, g, b, 1); draw_string(line, cx - w * 0.5f, y, size);
        glEnable(GL_BLEND);
        y -= pitch;
        s = next;
    }
}

int bigo_client_touch = 0, bigo_client_key_held = 0, bigo_client_can_watch = 0;
#define CARD_W 340.0f
#define CARD_H 270.0f
#define CARD_Y 290.0f
static float card_x(int k) { return 640.0f + (float)(k - 1) * 380.0f; }      /* its middle */
/* when it is over, for a finger: another city, or back */
static const struct { int key; const char *say; float x; } k_end[3] = { { 'r', "A NEW CITY", 270.0f }, { 'v', "WATCH IT", 640.0f }, { 27, "BACK", 1010.0f } };
#define END_HERE(k) (k_end[k].key != 'v' || bigo_client_can_watch)
#define END_W 320.0f
#define END_H 74.0f
#define END_Y 74.0f
/* a little past its edge is still it: that was a thumb */
static int near_box(float x, float y, float cx, float y0, float w, float h, float px, float py) { return fabsf(x - cx) <= w * 0.5f + px && y >= y0 - py && y <= y0 + h + py; }
int bigo_client_choice_at(const BigoRun *r, float x, float y) {
    if (!r) return 0;
    if (r->story.on) return bigo_story_choice_at(r, x, y);
    if (r->cozy.on) { int k = bigo_cozy_menu_at(r, x, y); return k ? 0x31000000 + k : 0; }      /* (cozy_host.h, COZY_TAP) */
    if (r->phase == BIGO_PHASE_DEAD) for (int k = 0; k < 3; k++) if (END_HERE(k) && near_box(x, y, k_end[k].x, END_Y, END_W, END_H, 16.0f, 20.0f)) return k_end[k].key;
    if (r->phase == BIGO_PHASE_DRAFT || r->phase == BIGO_PHASE_OFFER)
        for (int k = 0; k < r->choice_count; k++) if (near_box(x, y, card_x(k), CARD_Y, CARD_W, CARD_H, 16.0f, 24.0f)) return '1' + k;
    return 0;
}
int bigo_client_choices(const BigoRun *r, int *keys, int most, int *at) {
    int n = 0; *at = 0; if (!r) return 0;
    if (r->phase == BIGO_PHASE_SHOP) return bigo_story_choices(r, keys, most);
    if (r->phase == BIGO_PHASE_DEAD) { for (int k = 0; k < 3 && n < most; k++) if (END_HERE(k)) keys[n++] = k_end[k].key; return n; }
    if (r->phase == BIGO_PHASE_DRAFT || r->phase == BIGO_PHASE_OFFER) { for (; n < r->choice_count && n < most; n++) keys[n] = '1' + n; return n; }
    if (r->campus.on && r->campus.riding) { const CampusLift *l = &r->campus.lift[r->campus.riding - 1]; int hi = bigo_campus_house(bigo_campus_lift_house(r->campus.riding - 1))->hi; for (; n < hi && n < most; n++) keys[n] = '1' + n; *at = l->at >= 0 && l->at < n ? l->at : l->to >= 0 && l->to < n ? l->to : 0; }
    return n;
}
static unsigned g_raise_at;      /* the horde's prompt was last on the screen then */
static unsigned g_campus_at;     /* and the university's */
#define RAISE_Y (bigo_client_touch ? 262.0f : 186.0f)
/* on an island's X: E digs, and how far you are with it. Where the horde's own prompt is, instead of it */
int isle_dig_ms(void);
static unsigned g_dig_at;
static void draw_dig(const BigoRun *r, unsigned now_ms) {
    const float up = RAISE_Y - 186.0f, w = gh_text_w("DIG", 2.6f), k = r->isles.dig_ms ? (float)(now_ms - r->isles.dig_ms) / (float)isle_dig_ms() : 0.0f; g_dig_at = SDL_GetTicks() | 1u;
    float W = w + 84.0f, x = 640.0f - W * 0.5f; if (bigo_client_key_held == 'e') gh_rect(x - 4.0f, 182.0f + up, W + 8.0f, 60.0f, k_gold[0], k_gold[1], k_gold[2], 1.0f);
    gh_panel(x, 186.0f + up, W, 52.0f); if (k > 0.0f) gh_rect(x + 3.0f, 189.0f + up, (W - 6.0f) * (k > 1.0f ? 1.0f : k), 46.0f, 0.72f, 0.16f, 0.10f, 0.85f);
    if (pad_menu_kind()) gh_text_c(pad_sign(3), x + 30.0f, 203.0f + up, 2.6f, 1, 1, 1); else { gh_rect(x + 14.0f, 197.0f + up, 32.0f, 30.0f, k_gold[0], k_gold[1], k_gold[2], 1.0f); gh_text_c("E", x + 30.0f, 203.0f + up, 2.8f, 0.05f, 0.04f, 0.02f); } gh_text("DIG", x + 60.0f, 203.0f + up, 2.6f, 1, 1, 1);
}
int bigo_client_key_at(const BigoRun *r, float x, float y) {
    if (r && r->cozy.on) {
        if (r->phase != BIGO_PHASE_PLAY) return 0; if (bigo_story_prompt_at(x, y, SDL_GetTicks())) return 'e';
        { const int k = bigo_cozy_says_at(r, x, y, SDL_GetTicks()); if (k) return '0' + k; }      /* what you could say to whoever is talking */
        for (int k = 0; k < 4; k++) if (near_box(x, y, gh_slots_x(4) + (float)k * 54.0f + GH_SLOT * 0.5f, GH_SLOT_Y, GH_SLOT, GH_SLOT, 4.0f, 7.0f)) return "beqh"[k];
        return 0;
    }
    { int k = bigo_campus_panel_key(r, x, y); if (k) return k; }
    if (r && r->phase == BIGO_PHASE_PLAY && g_campus_at && SDL_GetTicks() - g_campus_at < 250u && bigo_story_prompt_at(x, y, SDL_GetTicks())) return 'e';
    if (r && r->phase == BIGO_PHASE_PLAY && g_dig_at && SDL_GetTicks() - g_dig_at < 250u && x >= 520.0f && x <= 760.0f && y >= RAISE_Y - 10.0f && y <= RAISE_Y + 62.0f) return 'e';
    if (r && r->phase == BIGO_PHASE_PLAY && ((r->story.on && r->story.at != BIGO_AT_NOWHERE && bigo_story_prompt_at(x, y, SDL_GetTicks())) || (g_raise_at && SDL_GetTicks() - g_raise_at < 250u && x >= 460.0f && x <= 820.0f && y >= RAISE_Y - 8.0f && y <= RAISE_Y + 66.0f))) return 'e';
    if (r && r->phase == BIGO_PHASE_PLAY)
        for (int k = 0; k < 3; k++) if (near_box(x, y, gh_slots_x(3) + (float)k * 54.0f + GH_SLOT * 0.5f, GH_SLOT_Y, GH_SLOT, GH_SLOT, 4.0f, 7.0f)) return (r->story.on && !bigo_job_case(r) ? "peg" : "qeg")[k];
    return 0;
}
static void draw_end_buttons(void) {
    for (int k = 0; k < 3; k++) if (END_HERE(k)) {
        int held = bigo_client_key_held == k_end[k].key;
        float x = k_end[k].x - END_W * 0.5f, l = k ? 0.75f : 1.0f;
        if (held) rect2d(x - 5.0f, END_Y - 5.0f, END_W + 10.0f, END_H + 10.0f, k_gold[0], k_gold[1], k_gold[2], 1.0f);
        rect2d(x, END_Y, END_W, END_H, held ? 0.17f : 0.05f, held ? 0.15f : 0.05f, 0.08f, 1.0f);
        frame2d(x, END_Y, END_W, END_H, k_gold[0] * l, k_gold[1] * l, k_gold[2] * l, 1.0f);
        text2d_in(k_end[k].say, k_end[k].x, END_Y + 44.0f, 2.8f, END_W - 24.0f, l, l, l);
        if (pad_menu_kind() && (held || k_end[k].key == 27)) text2d(pad_sign(held ? 0 : 1), x + 16.0f, END_Y + 46.0f, 2.6f, 1, 1, 1);
    }
}

static void draw_pad_hint(void) { char b[16]; snprintf(b, sizeof b, "%s  %s", pad_sign(PAD_SIGN_SIDES), pad_sign(0)); text2d_c(b, 640, 262, 3.2f, 1.0f, 1.0f, 1.0f); }      /* the D-pad goes from one to the next, A takes it */
static void draw_cards(const BigoRun *r, const ServerState *s, unsigned now_ms) {
    rect2d(0, 0, 1280, 720, 0.0f, 0.0f, 0.02f, 0.62f);
    int draft = r->phase == BIGO_PHASE_DRAFT;
    text2d_c(draft ? "BIG O" : r->offer_from == 1 ? "SHRINE" : r->offer_from == 2 ? "THEIR NOTES" : r->offer_from == 3 && r->isles.chest_ms && now_ms - r->isles.chest_ms < 30000u ? "TREASURE" : r->offer_from == 3 ? "BIG RIG'S SCRAP" : "LEVEL UP", 640, 640, 5.0f, k_gold[0], k_gold[1], k_gold[2]);
    text2d_c(draft ? pad_say("CHOOSE YOUR ULTIMATE. KILLS FILL FLOW: Q SPENDS IT AT 100 200 300", "Q", 11)
                   : r->offer_powers ? "TWO POWERS, EACH WITH ITS PRICE. OR A PART, AND NO PRICE"
                   : "A PART FOR THE BACKPACK. IT FIRES WHEN YOU DO", 640, 596, 1.8f, 0.9f, 0.9f, 0.95f);
    for (int k = 0; k < r->choice_count; k++) {
        float cx = card_x(k), w = CARD_W, h = CARD_H, y = CARD_Y;
        int held = bigo_client_key_held == '1' + k;
        float pulse = 0.5f + 0.5f * sinf((float)now_ms * 0.004f + (float)k);
        if (held) rect2d(cx - w * 0.5f - 6.0f, y - 6.0f, w + 12.0f, h + 12.0f, k_gold[0], k_gold[1], k_gold[2], 1.0f);
        rect2d(cx - w * 0.5f, y, w, h, held ? 0.17f : 0.05f, held ? 0.15f : 0.05f, 0.08f, held ? 1.0f : 0.92f);
        frame2d(cx - w * 0.5f, y, w, h, k_gold[0], k_gold[1], k_gold[2], held ? 1.0f : 0.5f + 0.4f * pulse);
        char key[8];
        if (pad_menu_kind()) snprintf(key, sizeof key, "%s", held ? pad_sign(0) : ""); else snprintf(key, sizeof key, "%d", k + 1);
        text2d_c(key, cx, y + h - 40.0f, 3.0f, k_gold[0], k_gold[1], k_gold[2]);
        if (draft) {
            text2d_in(bigo_run_ult_name(r->choices[k]), cx, y + h - 80.0f, 2.4f, 324.0f, 1.0f, 1.0f, 1.0f);
            wrap_text(bigo_run_ult_blurb(r->choices[k]), cx, y + 90.0f, 1.6f, 30, 0.8f, 0.85f, 0.9f);
        } else if (bigo_run_choice_part(r->choices[k]) >= 0) {
            int it = bigo_run_choice_part(r->choices[k]), max = bigo_run_part_max(it);
            float cr, cg, cb;
            char st[32];
            part_color(it, &cr, &cg, &cb);
            text2d_c(it < BIGO_WEAPONS ? "WEAPON" : "POWER-UP", cx, y + h - 66.0f, 1.3f, 0.65f, 0.65f, 0.7f);
            text2d_in(bigo_run_part_name(it), cx, y + h - 98.0f, 2.8f, 324.0f, cr, cg, cb);
            wrap_text(bigo_run_part_blurb(it), cx, y + h - 134.0f, 1.7f, 28, 0.92f, 0.94f, 0.97f);
            if (r->part[it]) snprintf(st, sizeof st, "LEVEL %d TO %d", r->part[it], r->part[it] + 1);
            else snprintf(st, sizeof st, "NEW");
            text2d_c(st, cx, y + 42.0f, 1.8f, r->part[it] ? 0.8f : k_gold[0], r->part[it] ? 0.85f : k_gold[1], r->part[it] ? 0.9f : k_gold[2]);
            pips(cx - (float)max * 4.5f, y + 20.0f, r->part[it] + 1, max, cr, cg, cb);
        } else {
            static const char *const kinds[3] = { "HOW YOU FIGHT", "HOW YOU SURVIVE", "WHAT YOU ARE" };
            int it = r->choices[k], kind = bigo_run_card_kind(it), old = bigo_run_fight_card(r);
            float cr, cg, cb;
            card_color(it, &cr, &cg, &cb);
            text2d_c("POWER", cx, y + h - 20.0f, 1.2f, k_gold[0], k_gold[1], k_gold[2]);
            text2d_c(kinds[kind], cx, y + h - 66.0f, 1.3f, 0.65f, 0.65f, 0.7f);
            text2d_in(bigo_run_card_name(it), cx, y + h - 98.0f, 2.8f, 324.0f, cr, cg, cb);
            wrap_text(bigo_run_card_rule(it), cx, y + h - 134.0f, 1.7f, 28, 0.92f, 0.94f, 0.97f);
            wrap_text(bigo_run_card_price(it), cx, y + 58.0f, 1.6f, 30, 1.0f, 0.42f, 0.36f);
            if (kind == 0 && old >= 0) {
                char st[64];
                snprintf(st, sizeof st, "REPLACES %s", bigo_run_card_name(old));
                text2d_in(st, cx, y + 12.0f, 1.3f, 330.0f, k_gold[0], k_gold[1], k_gold[2]);
            }
        }
    }
    if (!draft) draw_pack(r, s, 24.0f, 270.0f + 20.0f, now_ms);
    if (pad_menu_kind() && bigo_client_touch != 2) draw_pad_hint();
    else if (bigo_client_touch != 2) text2d_c(bigo_client_touch ? "TAP A CARD" : "PRESS 1 2 OR 3", 640, 40, 2.0f, 1.0f, 1.0f, 1.0f);
}

int bigo_client_unread;                      /* messages on the phone */
const char *bigo_client_shield_note = "";     /* main.c says: the shield's own clock, the scent canister's */
unsigned bigo_client_scent_ms = 0;
int traffic_take_kmh(void); int fleet_point(int); int fleet_sail_pm(int);
void bigo_client_car_hud(const BigoRun *r, const ServerState *s, unsigned now_ms) {
    if (!r || r->phase != BIGO_PHASE_PLAY) return;
    const PlayerState *h = &s->players[0];
    char buf[64];
    int k = bigo_cars_driven(s);
    begin2d();
    if (k >= 0) {
        const BuggyState *b = &s->buggies[k];
        float hull = (float)b->health / (float)bigo_cars_hull(b);
        snprintf(buf, sizeof buf, b->boat ? "%d KN" : "%d KM/H", b->boat ? (bigo_cars_kmh(b) * 54 + 50) / 100 : bigo_cars_kmh(b));
        text2d_c(buf, 640, 196, 3.2f, 1.0f, 1.0f, 1.0f);   /* over the buttons */
        rect2d(538, 158, 204, 12, 0.0f, 0.0f, 0.0f, 0.6f);
        rect2d(540, 160, 200.0f * (hull < 0.0f ? 0.0f : hull > 1.0f ? 1.0f : hull), 8, hull < 0.35f ? 1.0f : 0.4f, hull < 0.35f ? 0.3f : 0.9f, 0.3f, 0.95f);
        if (b->boat == BIGO_BOAT_SCHOONER && bigo_sea_city(NULL)) {      /* what the wind does for her: green where it is best */
            static const char *const SAY[4] = { "IN THE TEETH OF THE WIND", "CLOSE TO THE WIND", "WIND ON THE BEAM", "WIND BEHIND HER" }; int off = (int)fabsf(bigo_wind_off(b->yaw, bigo_wind(bigo_sea_city(NULL), r->sea.sec))), p = fleet_point(off); float g = (float)fleet_sail_pm(off) * 0.001f;
            text2d_c(SAY[p], 640, 232, 1.5f, 1.0f - 0.55f * g, 0.45f + 0.5f * g, 0.35f + 0.2f * g);
        }
        text2d_c(hull <= 0.25f && ((now_ms / 250u) & 1u) ? pad_say("GET OUT  F   SHE IS GOING TO BLOW", "F", 3) : b->boat ? pad_say("F  OUT", "F", 3) : pad_menu_kind() ? pad_say(pad_say("F  OUT   SPACE  HANDBRAKE", "F", 3), "SPACE", 0) : "F  OUT   SPACE  HANDBRAKE", 640, 150, 1.4f, 0.85f, 0.85f, 0.9f);
    } else if (!h->in_vehicle) {
        int near_ = 0; float bd = 14.0f * 14.0f;
        for (int i = 0; i < MAX_BUGGIES; i++) {
            const BuggyState *b = &s->buggies[i];
            if (!b->active || !(b->susp || b->boat) || b->health <= 0) continue;
            float at[3]; bigo_fleet_door(b, at); float dx = at[0] - h->x, dy = at[1] - h->y, dz = at[2] - h->z, d2 = dx * dx + dy * dy + dz * dz;      /* (a ship: its wheel) */
            if (d2 >= bd) continue;
            if (b->occupant_player_id >= 0 && (!r->story.on || !r->story.traffic.d[i].man || bigo_cars_kmh(b) > traffic_take_kmh())) { if (!r->story.on) { near_ = 1; bd = d2; } continue; }
            near_ = b->occupant_player_id >= 0 ? 2 : bigo_boat_decked(b->boat) ? 3 : 1; bd = d2;
        }
        if (near_) text2d_c(pad_say(near_ == 2 ? "F  TAKE THE CAR" : near_ == 3 ? "F  TAKE THE WHEEL" : "F  DRIVE", "F", 3), 640, 260, 2.4f, 1.0f, 1.0f, 1.0f);
    }
    end2d();
}

/* ---- names over heads: which strain that is, whose horde, what lies there ---- */
#define TAGS 14
typedef struct { float x, y, z, d; int slot, strain, seat; } Tag;   /* slot 0 = a strand */
static int tag_xy(float x, float y, float z, float *sx, float *sy) {
    GLdouble a, b, c;
    if (!g_have_world || gluProject(x, y, z, g_wm, g_wp, g_wv, &a, &b, &c) == GL_FALSE || c < 0.0 || c > 1.0 || g_wv[2] <= 0 || g_wv[3] <= 0) return 0;
    *sx = (float)((a - g_wv[0]) * 1280.0 / g_wv[2]); *sy = (float)((b - g_wv[1]) * 720.0 / g_wv[3]);
    return *sx > -60.0f && *sx < 1340.0f && *sy > 0.0f && *sy < 720.0f;
}
/* can you see it? asked of the city four times a second a body, not every frame */
static int in_sight(const ServerState *s, int slot, unsigned now_ms) {
    static unsigned at[MAX_CLIENTS];
    static unsigned char yes[MAX_CLIENTS];
    if (now_ms - at[slot] > 250u) { at[slot] = now_ms; yes[slot] = (unsigned char)witness_ai_clear_between(&s->players[0], &s->players[slot]); }
    return yes[slot];
}
static void tag_add(Tag *t, int *n, Tag q) {   /* the nearest TAGS, in order */
    int k = *n < TAGS ? (*n)++ : TAGS;
    while (k > 0 && t[k - 1].d > q.d) { if (k < TAGS) t[k] = t[k - 1]; k--; }
    if (k < TAGS) t[k] = q;
}
static void draw_tags(const BigoRun *r, const ServerState *s, unsigned now_ms) {
    const PlayerState *h = &s->players[0];
    Tag t[TAGS];
    int n = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *q = &s->players[i];
        if (!q->active || q->state == STATE_DEAD) continue;
        int seat = bigo_rival_seat_of(r, i), k = seat >= 0 ? r->rivals[seat].strain : witness_ai_zombie_strain(i);
        if (k <= 0) continue;
        float dx = q->x - h->x, dy = q->y - h->y, dz = q->z - h->z, d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d > (seat >= 0 ? 260.0f : 75.0f)) continue;
        tag_add(t, &n, (Tag){ q->x, q->y + 0.6f + HU(7.9f) * (q->body_scale > 0.0f ? q->body_scale : 1.0f), q->z, seat >= 0 ? d * 0.2f : d, i, k, seat });
    }
    for (int k = 0; k < BIGO_STRANDS_MAX; k++) {
        const BigoStrand *g = &r->strands[k];
        if (!g->strain) continue;
        float dx = g->x - h->x, dy = g->y - h->y, dz = g->z - h->z, d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d < 45.0f) tag_add(t, &n, (Tag){ g->x, g->y + 5.2f, g->z, d, 0, g->strain, -1 });
    }
    for (int i = n - 1; i >= 0; i--) {   /* the nearest on top */
        float sx, sy, cr, cg, cb;
        char b[64];
        if (!tag_xy(t[i].x, t[i].y, t[i].z, &sx, &sy) || (t[i].slot && !in_sight(s, t[i].slot, now_ms))) continue;
        bigo_client_strain_rgb(t[i].strain, &cr, &cg, &cb);
        if (t[i].seat >= 0) {
            const BigoRival *v = &r->rivals[t[i].seat];
            float f = v->max_hp > 0 ? (float)s->players[t[i].slot].health / (float)v->max_hp : 0.0f;
            text2d_c(bigo_rival_name(v), sx, sy + 40.0f, 2.0f, 1.0f, 1.0f, 1.0f);
            snprintf(b, sizeof b, "%s HORDE %d", bigo_run_strain_name(v->strain), v->horde);
            text2d_c(b, sx, sy + 20.0f, 1.3f, cr, cg, cb);
            rect2d(sx - 41.0f, sy - 1.0f, 82.0f, 8.0f, 0, 0, 0, 0.7f);
            rect2d(sx - 40.0f, sy, 80.0f * (f < 0 ? 0 : f > 1 ? 1 : f), 6.0f, cr, cg, cb, 0.95f);
        } else if (t[i].slot) {
            int own = witness_ai_zombie_owner(t[i].slot);
            const char *of = own > 0 && own <= BIGO_RIVALS_MAX && r->rivals[own - 1].slot ? bigo_rival_name(&r->rivals[own - 1]) + 3 : "";
            text2d_c(bigo_run_strain_name(t[i].strain), sx, sy + 2.0f, t[i].d < 35.0f ? 1.8f : 1.4f, cr, cg, cb);
            if (*of && t[i].d < 35.0f) { snprintf(b, sizeof b, "%s'S", of); text2d_c(b, sx, sy + 18.0f, 1.1f, 0.85f, 0.85f, 0.9f); }
        } else {
            snprintf(b, sizeof b, "%s DNA", bigo_run_strain_name(t[i].strain));
            text2d_c(b, sx, sy, 1.4f, cr, cg, cb);
        }
    }
}
/* the first of a strain you meet: what it is, how to know it, what it does, what it is good for */
static void draw_first_sight(const BigoRun *r, unsigned now_ms) {
    int k = r->seen_strain;
    if (k <= 0 || k >= BIGO_STRAINS || now_ms - r->strain_seen_ms[k] > 6000u) return;
    float cr, cg, cb;
    char b[96];
    int need = bigo_run_dna_need(r, k) - r->dna[k];
    bigo_client_strain_rgb(k, &cr, &cg, &cb);
    float low = r->story.on ? 568.0f : 548.0f;                                /* STORY has no use for its DNA */
    rect2d(390, low, 500, 620.0f - low, 0, 0, 0, 0.62f); rect2d(390, low, 5, 620.0f - low, cr, cg, cb, 1.0f);
    text2d(bigo_run_strain_name(k), 408, 598, 2.6f, cr, cg, cb);
    text2d(bigo_run_strain_look(k), 408 + text_w(bigo_run_strain_name(k), 2.6f) + 10.0f, 598, gh_fit(bigo_run_strain_look(k), 1.4f, 464.0f - text_w(bigo_run_strain_name(k), 2.6f)), 0.85f, 0.85f, 0.9f);
    text2d(bigo_run_strain_text(k), 408, 577, gh_fit(bigo_run_strain_text(k), 1.6f, 474.0f), 1.0f, 0.55f, 0.45f);
    if (r->story.on) return;
    if (need > 0) snprintf(b, sizeof b, "TAKE ITS DNA. %d MORE: %s", need, bigo_run_splice_text(k)); else snprintf(b, sizeof b, "%s", bigo_run_splice_text(k));
    text2d(b, 408, 557, gh_fit(b, 1.4f, 474.0f), 0.6f, 1.0f, 0.7f);
}

/* the knife or the hammer is out: how many E would raise, in the colours of the strains that would rise, and what you have */
static void draw_raise(const BigoRun *r, int why, int n) {
    int ok = why == BIGO_RAISE_OK, full = why == BIGO_RAISE_FULL;
    char b[64]; const float up = RAISE_Y - 186.0f; g_raise_at = SDL_GetTicks() | 1u;
    rect2d(470, 186 + up, 340, 58, 0, 0, 0, 0.62f); rect2d(470, 186 + up, 4, 58, ok ? 0.25f : 0.5f, ok ? 0.85f : 0.5f, ok ? 1.0f : 0.55f, 1.0f);
    if (full) snprintf(b, sizeof b, "YOUR HORDE IS FULL"); else if (ok) snprintf(b, sizeof b, "E  RAISE %d", n); else snprintf(b, sizeof b, "E  RAISE YOUR HORDE");
    text2d_in(full ? b : pad_say(b, "E", 10), 640, up + 224.0f + gh_tall(3.0f), 2.2f, 322.0f, ok ? 0.45f : 0.75f, ok ? 0.95f : 0.75f, ok ? 1.0f : 0.8f);
    if (ok) {
        int k[BIGO_CLONES_MAX];
        bigo_run_raise_list(r, k, n);
        for (int i = 0; i < n; i++) {
            float c[3];
            bigo_client_strain_rgb(k[i], &c[0], &c[1], &c[2]);
            rect2d(640.0f + ((float)i - (float)n * 0.5f) * 20.0f + 2.0f, 198 + up, 16, 12, c[0], c[1], c[2], 1.0f);
        }
    } else if (!full) {
        snprintf(b, sizeof b, "BIOMATTER %d/%d", r->biomatter, bigo_run_raise_price());
        text2d_c(b, 640, 200 + up, 1.7f, 1.0f, 0.5f, 0.35f);
    }
}

/* the boss's bar, under the clock: how much of him there is, and the notch where he gets angry */
static void draw_rig_bar(const BigoRun *r, unsigned now_ms) {
    const BigoRig *g = &r->rig;
    if (r->phase != BIGO_PHASE_PLAY || !(bigo_rig_fighting(g) || g->state == BIGO_RIG_HOME) || g->max_hp <= 0) return;
    float f = (float)g->hp / (float)g->max_hp, rise = g->state == BIGO_RIG_RISING ? (float)(now_ms - g->state_ms) / 2200.0f : 1.0f, hit = now_ms - g->hurt_ms < 90u ? 0.25f : 0.0f;
    if (rise < 1.0f && f >= 0.999f) f *= rise;             /* it fills as he gets up */
    if (f < 0.0f) f = 0.0f;
    if (f > 1.0f) f = 1.0f;
    gh_panel(400, 624, 480, 42);
    text2d_in(g->state == BIGO_RIG_HOME ? "BIG RIG  IS GOING HOME" : g->mad ? "BIG RIG  IS MAD" : bigo_rig_name(), 640, 663, 2.0f, 460.0f, 1.0f, g->mad ? 0.35f : 0.62f, g->mad ? 0.2f : 0.25f);
    rect2d(412, 630, 456, 11, 0.0f, 0.0f, 0.0f, 0.75f);
    rect2d(414, 632, 452.0f * f, 7, 0.95f + hit, (g->mad ? 0.16f : 0.45f) + hit, 0.08f + hit, 0.98f);
    if (!g->mad) rect2d(414.0f + 226.0f, 630, 2, 11, 1.0f, 1.0f, 1.0f, 0.55f);
}

/* THE DUCK: his bar with the two notches where he changes his mind; what he is about to do; and what it is like */
/* whoever is coming at you from where you do not look: a mark on that side, redder the nearer */
static void draw_raptor_marks(const BigoRun *r, const PlayerState *h) {
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {
        const BigoRaptor *d = &r->raptors.one[k]; if (d->state != BIGO_RAPTOR_LIVE || d->act != RAPTOR_CHARGE || d->bitten) continue;
        float dx = d->x - h->x, dz = d->z - h->z, m = sqrtf(dx * dx + dz * dz), a = (atan2f(dx, dz) * 57.29578f - h->yaw - 180.0f); while (a > 180) a -= 360; while (a < -180) a += 360;
        if (fabsf(a) < 38.0f || m > 70.0f) continue;
        float t = -a * 0.0174533f, x = 640 + sinf(t) * 214.0f, y = 360 + cosf(t) * 214.0f, ux = sinf(t), uy = cosf(t), k_ = 1.0f - m / 70.0f, w = 15.0f + 12.0f * k_;
        glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glColor4f(1.0f, 0.62f - 0.50f * k_, 0.12f, 0.40f + 0.5f * k_); glBegin(GL_TRIANGLES); glVertex2f(x + ux * 20, y + uy * 20); glVertex2f(x + uy * w, y - ux * w); glVertex2f(x - uy * w, y + ux * w); glEnd();
    }
}
/* how much of a tigershark there is, while it is at you: a small bar; and in the water, which side of you it is */
static void draw_shark_marks(const BigoRun *r, const PlayerState *h, unsigned now_ms) {
    int row = 0, in = r->sea.swims == 2 || h->in_vehicle, titled = now_ms - r->start_ms < 4200u || (r->isles.at && now_ms - r->isles.at_ms < 3900u);      /* (a name stands there then) */
    for (int k = 0; k < BIGO_SHARKS_MAX; k++) {
        const BigoShark *d = &r->sharks.one[k]; if (d->state != BIGO_SHARK_LIVE) continue;
        float dx = d->x - h->x, dz = d->z - h->z, m = sqrtf(dx * dx + dz * dz), a = atan2f(dx, dz) * 57.29578f - h->yaw - 180.0f; while (a > 180) a -= 360; while (a < -180) a += 360;
        int at = d->act == SHARK_CHARGE || d->act == SHARK_PROWL || (d->act >= SHARK_COMES && in); if (!at || m > 130.0f) continue;
        float f = d->max_hp > 0 ? (float)d->hp / (float)d->max_hp : 0, y = 612.0f - 26.0f * (float)row++, hit = d->hurt_ms && now_ms - d->hurt_ms < 90u ? 0.35f : 0.0f;
        if (!titled) { rect2d(470, y, 340, 9, 0.0f, 0.0f, 0.0f, 0.72f); rect2d(472, y + 2, 336.0f * (f < 0 ? 0 : f), 5, 0.40f + hit, 0.66f + hit, 0.74f + hit, 0.96f); text2d_c("TIGERSHARK", 640, y + 12, 1.3f, 0.80f, 0.92f, 0.96f); }
        if (fabsf(a) < 38.0f || m > 80.0f) continue;
        float t = -a * 0.0174533f, x = 640 + sinf(t) * 214.0f, yy = 360 + cosf(t) * 214.0f, ux = sinf(t), uy = cosf(t), k_ = 1.0f - m / 80.0f, w = 17.0f + 12.0f * k_;
        glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glColor4f(0.35f + 0.65f * k_, 0.80f - 0.62f * k_, 0.92f - 0.80f * k_, 0.45f + 0.5f * k_); glBegin(GL_TRIANGLES); glVertex2f(x + ux * 24, yy + uy * 24); glVertex2f(x + uy * w, yy - ux * w); glVertex2f(x - uy * w, yy + ux * w); glEnd();
    }
}
/* something of theirs lies near you, or is on its way: which side, whether you look that way or not, and how long it still has */
int squad_nade_u(void); int squad_nade_fuse_ms(void); int squad_say_ms(void); int squad_hear_u(void); int squad_aim_ms(void);
static void mark_round(const PlayerState *h, float x, float z, float *sx, float *sy, float *ux, float *uy, float rad) {
    float t = -(atan2f(x - h->x, z - h->z) * 57.29578f - h->yaw - 180.0f) * 0.0174533f; *ux = sinf(t); *uy = cosf(t); *sx = 640 + *ux * rad; *sy = 360 + *uy * rad;
}
/* left: how much of its time it still has; what: 0 a grenade, 1 a missile */
static void mark_icon(const PlayerState *h, float x, float z, float rad, float left, int what, unsigned now_ms) {
    float sx, sy, ux, uy, m = sqrtf((x - h->x) * (x - h->x) + (z - h->z) * (z - h->z)); if (m > rad * 1.5f) return;
    float in = m < rad ? 1.0f : 0.45f, b = 0.7f + 0.3f * sinf((float)now_ms * 0.03f), big = what ? 28.0f : 24.0f; left = left < 0 ? 0 : left > 1 ? 1 : left;
    mark_round(h, x, z, &sx, &sy, &ux, &uy, 176.0f);
    glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND);
    glColor4f(0, 0, 0, 0.55f * in); glBegin(GL_TRIANGLE_FAN); glVertex2f(sx, sy); for (int i = 0; i <= 20; i++) glVertex2f(sx + big * cosf(0.314159f * (float)i), sy + big * sinf(0.314159f * (float)i)); glEnd();
    glColor4f(1.0f, 0.55f - 0.4f * (1.0f - left), 0.12f, in * b); glLineWidth(what ? 5.0f : 4.0f); glBegin(GL_LINE_STRIP); for (int i = 0; i <= 28; i++) { float a = 1.5708f + 6.2831853f * left * (float)i / 28.0f; glVertex2f(sx + big * cosf(a), sy + big * sinf(a)); } glEnd();
    if (what) { glColor4f(1.0f, 0.42f, 0.22f, in); glBegin(GL_TRIANGLES); glVertex2f(sx, sy - 16); glVertex2f(sx + 5, sy - 4); glVertex2f(sx - 5, sy - 4); glEnd(); rect2d(sx - 5, sy - 4, 10, 14, 1.0f, 0.75f, 0.3f, in); rect2d(sx - 9, sy + 8, 18, 4, 1.0f, 0.75f, 0.3f, in); }      /* nose down */
    else { rect2d(sx - 6, sy - 9, 12, 15, 1.0f, 0.75f, 0.3f, in); rect2d(sx - 3, sy + 7, 6, 4, 1.0f, 0.75f, 0.3f, in); }
    glColor4f(1.0f, 0.6f, 0.15f, in); glBegin(GL_TRIANGLES); glVertex2f(sx + ux * (big + 16), sy + uy * (big + 16)); glVertex2f(sx + ux * (big + 4) + uy * 9, sy + uy * (big + 4) - ux * 9); glVertex2f(sx + ux * (big + 4) - uy * 9, sy + uy * (big + 4) + ux * 9); glEnd();
}
int heli_missile_u(void);
static void draw_squad_marks(const BigoRun *r, const PlayerState *h, unsigned now_ms) {
    for (int k = 0; k < SQUAD_NADES; k++) { const SquadNade *g = &r->squad.nade[k]; if (g->on) mark_icon(h, g->on == 2 ? g->x : g->to_x, g->on == 2 ? g->z : g->to_z, (float)squad_nade_u(), (float)(int)(g->blow_ms - now_ms) / (float)squad_nade_fuse_ms(), 0, now_ms); }
    for (int k = 0; k < HELI_BOLTS; k++) { const HeliBolt *b = &r->heli.bolt[k]; if (b->on) mark_icon(h, b->to_x, b->to_z, (float)heli_missile_u(), (float)(int)(b->t1 - now_ms) / (float)(int)(b->t1 - b->t0), 1, now_ms); }
}
/* how much of it there is, where the bosses' bars are; and an arrow when it is not in front of you */
static void draw_heli_bar(const BigoRun *r, unsigned now_ms) {
    const BigoHeli *g = &r->heli; if (r->phase != BIGO_PHASE_PLAY || g->state != HELI_FIGHTS || g->max_hp <= 0) return;
    float f = (float)g->hp / (float)g->max_hp, hit = now_ms - g->hurt_ms < 90u ? 0.25f : 0.0f; f = f < 0 ? 0 : f > 1 ? 1 : f;
    gh_panel(460, 630, 360, 36); text2d_in("THE HELICOPTER", 640, 663, 1.6f, 340.0f, 1.0f, 0.62f, 0.30f); rect2d(472, 636, 336, 9, 0, 0, 0, 0.75f); rect2d(474, 638, 332.0f * f, 5, 0.95f + hit, 0.42f + hit, 0.12f + hit, 0.98f);
}
static void draw_heli_mark(const BigoRun *r, const PlayerState *h, unsigned now_ms) {      /* it is up there, on that side */
    const BigoHeli *g = &r->heli; if (r->phase != BIGO_PHASE_PLAY || g->state != HELI_FIGHTS || g->max_hp <= 0) return;
    float a = atan2f(g->x - h->x, g->z - h->z) * 57.29578f - h->yaw - 180.0f, sx, sy, ux, uy; while (a > 180) a -= 360; while (a < -180) a += 360;
    if (fabsf(a) < 40.0f || g->act == HELI_FLIES) return;
    mark_round(h, g->x, g->z, &sx, &sy, &ux, &uy, 240.0f); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glColor4f(1.0f, 0.35f, 0.12f, 0.55f + 0.35f * sinf((float)now_ms * 0.02f)); glBegin(GL_TRIANGLES); glVertex2f(sx + ux * 22, sy + uy * 22); glVertex2f(sx + uy * 20, sy - ux * 20); glVertex2f(sx - uy * 20, sy + ux * 20); glEnd();
}
static void draw_aim_marks(const BigoRun *r, const ServerState *s, const PlayerState *h, unsigned now_ms) {      /* the red light, from where you do not look */
    for (int k = 0; k < SQUAD_MAX; k++) {
        const SquadMan *m = &r->squad.man[k]; float sx, sy, ux, uy; if (!m->slot || !m->aim_ms) continue;
        const PlayerState *p = &s->players[m->slot]; float a = atan2f(p->x - h->x, p->z - h->z) * 57.29578f - h->yaw - 180.0f, u = (float)(now_ms - m->aim_ms) / (float)squad_aim_ms(); while (a > 180) a -= 360; while (a < -180) a += 360;
        if (fabsf(a) < 34.0f) continue;
        mark_round(h, p->x, p->z, &sx, &sy, &ux, &uy, 214.0f); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glColor4f(1.0f, 0.10f, 0.06f, 0.35f + 0.6f * (u > 1 ? 1 : u)); glLineWidth(u > 0.75f ? 5.0f : 3.0f);
        glBegin(GL_LINES); glVertex2f(sx + ux * 46.0f, sy + uy * 46.0f); glVertex2f(sx - ux * 8.0f, sy - uy * 8.0f); glEnd();
    }
}
/* what they say, over their heads, for whoever is near enough to hear it */
static void draw_squad_words(const BigoRun *r, const ServerState *s, unsigned now_ms) {
    const PlayerState *h = &s->players[0];
    for (int k = 0; k < SQUAD_MAX; k++) {
        const SquadMan *m = &r->squad.man[k]; if (!m->slot || !m->say || now_ms - m->say_ms > (unsigned)squad_say_ms()) continue;
        const PlayerState *p = &s->players[m->slot]; float dx = p->x - h->x, dy = p->y - h->y, dz = p->z - h->z, d = sqrtf(dx * dx + dy * dy + dz * dz), sx, sy; if (d > (float)squad_hear_u() || p->state == STATE_DEAD) continue;
        if (!tag_xy(p->x, p->y + HUMANOID_MARK(8.4f), p->z, &sx, &sy)) continue;
        float u = (float)(now_ms - m->say_ms) / (float)squad_say_ms(), a = u > 0.75f ? (1.0f - u) * 4.0f : 1.0f, size = d < 30.0f ? 2.1f : d < 60.0f ? 1.8f : 1.5f; const char *w = bigo_squad_words(m->say); float half = text_w(w, size) * 0.5f + 8.0f; int hot = m->say == SAY_NADE || m->say == SAY_RUSH || m->say == SAY_HELI;
        sx = sx < half ? half : sx > 1280.0f - half ? 1280.0f - half : sx;
        rect2d(sx - half, sy - 10.0f * size, half * 2.0f, 13.0f * size, 0.02f, 0.03f, 0.04f, 0.62f * a); rect2d(sx - half, sy - 10.0f * size, 3.0f, 13.0f * size, hot ? 1.0f : 0.62f, hot ? 0.35f : 0.74f, hot ? 0.12f : 0.80f, a);
        text2d_c(w, sx, sy, size, hot ? 1.0f : 0.90f, hot ? 0.72f : 0.94f, hot ? 0.40f : 0.96f);
    }
}
int duck_quack_m(void); int duck_warn_ms(void);
/* the arcades you can walk into: looked up when you get to another block, and the nearest stays on the rim */
int bigo_arcade_map_most(void);
static void map_arcades(const BigoCity *c, int bx, int bz, float x, float z) {
    static BigoArcadeDoor door[16]; static int n, at_x = 1 << 30, at_z; static unsigned seed; static int kind, best = -1; float bd = 1e18f;
    if (bx != at_x || bz != at_z || c->seed != seed || c->kind != kind) { int most = bigo_arcade_map_most(); n = bigo_arcades_round(c, bx, bz, door, most < 16 ? most : 16); at_x = bx; at_z = bz; seed = c->seed; kind = c->kind; }
    best = -1; for (int k = 0; k < n; k++) { float dx = door[k].x - x, dz = door[k].z - z, d = dx * dx + dz * dz; if (d < bd) { bd = d; best = k; } }
    for (int k = 0; k < n; k++) gh_map_cabinet(door[k].x, door[k].z, k == best);
}
static void draw_duck_hud(const BigoRun *r, const PlayerState *h, unsigned now_ms) {
    const BigoDuck *d = &r->duck;
    char buf[64];
    if (r->phase != BIGO_PHASE_PLAY || !h) return;
    if (d->state == BIGO_DUCK_FIGHT && d->max_hp > 0) {
        static const char *const HOW[3] = { "THE DUCK", "THE DUCK  IS CONCENTRATING", "THE DUCK  IS THE CHOSEN ONE" };
        float f = (float)d->hp / (float)d->max_hp, rise = (float)(now_ms - d->state_ms) / 1600.0f, hit = now_ms - d->hurt_ms < 90u ? 0.22f : 0.0f;
        int p = d->phase < 0 ? 0 : d->phase > 2 ? 2 : d->phase, eggs = bigo_duck_eggs(d), babies = bigo_duck_whelps(d);
        f = f < 0 ? 0 : f > 1 ? 1 : f; if (rise < 1.0f) f *= rise;
        gh_panel(340, 620, 600, 48);
        text2d_in(HOW[p], 640, 662, 2.2f, 580.0f, 0.97f, 0.96f - 0.22f * (float)p, 0.93f - 0.36f * (float)p);
        rect2d(352, 626, 576, 13, 0.0f, 0.0f, 0.0f, 0.8f);
        rect2d(354, 628, 572.0f * f, 9, 0.62f + 0.18f * (float)p + hit, 0.36f - 0.12f * (float)p + hit, 0.95f - 0.35f * (float)p + hit, 0.98f);
        rect2d(354.0f + 572.0f * 0.65f, 626, 2, 13, 1, 1, 1, 0.6f); rect2d(354.0f + 572.0f * 0.30f, 626, 2, 13, 1, 1, 1, 0.6f);
        if (eggs || babies) { snprintf(buf, sizeof buf, eggs == 1 ? (babies == 1 ? "%d EGG   %d DRAGON" : "%d EGG   %d DRAGONS") : babies == 1 ? "%d EGGS   %d DRAGON" : "%d EGGS   %d DRAGONS", eggs, babies); text2d_c(buf, 640, 608, 1.5f, 1.0f, 0.74f, 0.32f); }
        float dx = h->x - d->x, dz = h->z - d->z; int in = dx * dx + dz * dz < (float)(duck_quack_m() * duck_quack_m());
        if (d->act == BIGO_DUCK_QUACK) {
            float b = 0.88f + 0.12f * sinf((float)now_ms * 0.02f);
            static const char *const HOWTO = "OUT OF THE RING, OR CLEAN GROUND BEHIND YOU, OR A SWORD UP AT THE LAST MOMENT";
            const char *say = in ? "HE IS ABOUT TO QUACK" : "HE IS ABOUT TO QUACK.  YOU ARE CLEAR";
            int how = in && d->quacks < 3;
            float w = text_w(say, 2.6f), hw = how ? text_w(HOWTO, 1.5f) : 0.0f;
            w = (hw > w ? hw : w) + 28.0f;
            rect2d(640 - w * 0.5f, how ? 542 : 566, w, how ? 54 : 28, 0.04f, 0.02f, 0.08f, 0.62f);
            text2d_c(say, 640, 571.0f + (how ? gh_tall(6.0f) : 0.0f), 2.6f, (in ? 0.92f : 0.75f) * b, (in ? 0.72f : 1.0f) * b, 1.0f * b);
            if (how) text2d_c(HOWTO, 640, 548.0f + gh_tall(4.0f), 1.5f, 0.92f, 0.90f, 0.98f);
        } else if (d->act == BIGO_DUCK_YANK && d->yanks < 3) text2d_c("STEP OFF THE LINE", 640, 572, 2.2f, 0.55f, 0.92f, 1.0f);
        else if (d->act == BIGO_DUCK_LIFT) text2d_c("TOTAL TELEKINESIS", 640, 572, 2.6f, 0.62f, 0.94f, 1.0f);
        else if (d->phase == 2 && d->lifts && (int)(d->quack_ms - now_ms) > 0 && (int)(d->quack_ms - now_ms) < 2700) text2d_c("BREAK A GAP IN THE EGGS", 640, 572, 2.2f, 1.0f, 0.62f, 0.28f);
        if (d->resist_ms && now_ms - d->resist_ms < 900u) text2d_c("NOT YOU", 640, 420, 3.0f, 0.70f, 0.96f, 1.0f);
    }
    if (d->fear_until_ms && (int)(d->fear_until_ms - now_ms) > 0) {      /* the edges go, and there is a way you are going */
        float a = 0.40f + 0.12f * sinf((float)now_ms * 0.03f);
        for (int i = 0; i < 6; i++) {
            float w = 34.0f * (float)(i + 1), q = a * (1.0f - (float)i / 6.0f) * 0.5f;
            rect2d(0, 0, w, 720, 0.26f, 0.06f, 0.42f, q); rect2d(1280 - w, 0, w, 720, 0.26f, 0.06f, 0.42f, q); rect2d(0, 0, 1280, w * 0.6f, 0.26f, 0.06f, 0.42f, q); rect2d(0, 720 - w * 0.6f, 1280, w * 0.6f, 0.26f, 0.06f, 0.42f, q);
        }
        text2d_c("AFRAID", 640, 446, 4.2f, 0.80f, 0.58f, 1.0f);
        text2d_c("STEER: LEAN AWAY FROM THE EGGS", 640, 408, 1.8f, 0.95f, 0.90f, 1.0f);
    }
}

void bigo_client_hud(const BigoRun *r, const BigoCity *c, const ServerState *s, const PlayerState *hero, unsigned now_ms) {
    if (!r) return;
    begin2d();
    int story = r->story.on;
    if (r->cozy.on) { bigo_cozy_draw_hud(r, c, s, hero, now_ms); end2d(); return; }      /* SNUGPIT has its own */
    if (r->phase == BIGO_PHASE_DRAFT || r->phase == BIGO_PHASE_OFFER) { draw_cards(r, s, now_ms); end2d(); return; }
    if (r->phase == BIGO_PHASE_SHOP) { bigo_story_draw_shop(r, s, now_ms); end2d(); return; }
    if (r->phase == BIGO_PHASE_PLAY) { draw_tags(r, s, now_ms); draw_squad_words(r, s, now_ms); if (!r->taxi.riding) draw_first_sight(r, now_ms); if (g_have_world) { bigo_taxi_draw_hud(r, c, g_wm, g_wp, now_ms); bigo_job_draw_hud(r, c, g_wm, g_wp, now_ms); } }
    unsigned t_ms = (r->phase == BIGO_PHASE_DEAD ? r->end_ms : now_ms) - r->start_ms;
    char buf[128];
    snprintf(buf, sizeof buf, "%02u:%02u", t_ms / 60000u, (t_ms / 1000u) % 60u);
    if (story) bigo_story_draw_top(r, s, now_ms);
    else { gh_panel(560, 672, 160, 34); gh_text_c(buf, 640, 678, 3.0f, 1.0f, 1.0f, 1.0f); }
    int hammer = r->phase == BIGO_PHASE_PLAY && (hero->current_weapon == WPN_HAMMER || hero->current_weapon == WPN_KNIFE) && !hero->in_vehicle && hero->state != STATE_DEAD, rise = 0;
    int why = bigo_run_raise_check(r, s, &rise);
    if (r->isles.on_x && r->phase == BIGO_PHASE_PLAY) { draw_dig(r, now_ms); hammer = 0; }
    const char *campus_say = bigo_campus_prompt(r, s, now_ms); if (campus_say && !(r->story.on && r->story.at != BIGO_AT_NOWHERE)) { g_campus_at = SDL_GetTicks() | 1u; bigo_story_prompt(campus_say, now_ms); bigo_campus_draw_counter(r, bigo_client_touch ? 300.0f : 214.0f, now_ms); hammer = 0; }
    bigo_barista_draw_line(r, bigo_client_touch ? 306.0f : 220.0f); bigo_campus_draw_panel(r, now_ms); bigo_lab_draw_hud(r, hero, now_ms); if (c && !campus_say && !r->barista.at && !r->campus.riding && !bigo_campus_draw_student(r, s, c, 560.0f, now_ms)) bigo_campus_draw_plate(r, s, c, bigo_client_touch ? 330.0f : 250.0f, now_ms);
    if (hammer) draw_raise(r, why, rise);
    if (r->phase == BIGO_PHASE_PLAY && r->launcher && hero->current_weapon == WPN_MISSILE && !hero->in_vehicle && hero->state != STATE_DEAD) {   /* the jets' tank, beside the crosshair; the mark is where Pharah's would end */
        float left = bigo_run_jet_left(r), low = left < 0.2f ? 1.0f : 0.0f;
        rect2d(706, 310, 12, 100, 0, 0, 0, 0.55f);
        rect2d(708, 312, 8, 96.0f * left, low > 0 ? 1.0f : r->jet_on ? 1.0f : 0.35f, low > 0 ? 0.3f : r->jet_on ? 0.7f : 0.85f, low > 0 ? 0.2f : r->jet_on ? 0.25f : 1.0f, 0.95f);
        gh_text("JETS", 724, 312, 1.4f, 0.85f, 0.9f, 1.0f);
        gh_text("RMB", 724, 330, 1.2f, 0.6f, 0.65f, 0.7f);
    }
    {   /* the bar over the bar: XP. Q and G over it; E is the gun's own */
        float need = (float)bigo_run_xp_needed(r);
        int tier = bigo_run_tier(r);
        unsigned cd = bigo_client_scent_ms;
        if (!story) gh_xp(need > 0.0f ? (float)r->xp / need : 0.0f);
        float x = gh_slots_x(3), y = GH_SLOT_Y;
        if (!story) gh_slot(x, y, pad_or(11, "Q"), GH_ICON_ULT, tier ? 0.0f : 1.0f - (float)r->flow / 100.0f, 0.0f, tier, tier > 2 ? 1.0f : 0.8f, tier > 1 ? 0.8f : 0.4f, tier > 2 ? 0.3f : 1.0f);
        if (story && !bigo_job_case(r)) { gh_slot(x, y, pad_or(4, "P"), GH_ICON_PHONE, 0.0f, 0.0f, 1, 0.55f, 0.85f, 1.0f); if (bigo_client_unread > 0) { gh_rect(x + GH_SLOT - 15.0f, y + GH_SLOT - 15.0f, 15, 15, 1.0f, 0.42f, 0.20f, 1.0f); snprintf(buf, sizeof buf, "%d", bigo_client_unread > 9 ? 9 : bigo_client_unread); gh_text_c(buf, x + GH_SLOT - 7.5f, y + GH_SLOT - 13.0f, 1.5f, 1, 1, 1); } }
        if (bigo_job_case(r)) gh_slot(x, y, pad_or(11, "Q"), GH_ICON_CASE, 0.0f, 0.0f, 1, 0.80f, 0.55f, 1.0f);           /* what she gave you. Q looks into it */
        if (tier && !story) { snprintf(buf, sizeof buf, "%s %d", bigo_run_ult_name(r->ult), tier * 100); gh_text_r(buf, x - 10.0f, y + 18.0f, 1.5f, 1.0f, 0.82f, 0.25f); }
        static int most = 1;
        if (hero->ability_cooldown <= 0) most = 1; else if (hero->ability_cooldown > most) most = hero->ability_cooldown;
        if (story && r->story.at != BIGO_AT_NOWHERE && !hero->in_vehicle) gh_slot(x + 54.0f, y, pad_or(3, "E"), GH_ICON_HAND, 0.0f, 0.0f, 1, 1.0f, 0.82f, 0.2f);      /* a bed, a counter */
        else if (hammer) gh_slot(x + 54.0f, y, pad_or(10, "E"), GH_ICON_HAND, 0.0f, 0.0f, why == BIGO_RAISE_OK, 0.95f, 0.45f, 0.35f);
        else gh_slot(x + 54.0f, y, pad_or(10, "E"), GH_ICON_HAND, hero->ability_cooldown > 0 ? (float)hero->ability_cooldown / (float)most : 0.0f, (float)hero->ability_cooldown / 60.0f, 1, 0.35f, 0.8f, 1.0f);
        gh_slot(x + 108.0f, y, pad_or(12, "G"), GH_ICON_SCENT, (float)cd / 2000.0f, (float)cd / 1000.0f, 1, 0.95f, 0.4f, 0.85f);
        for (int k = 0; k < 3; k++) if (bigo_client_key_held == (story && !bigo_job_case(r) ? "peg" : "qeg")[k]) gh_rect(x + (float)k * 54.0f, y, GH_SLOT, GH_SLOT, 1, 1, 1, 0.35f);   /* a finger is on it */
    }
    {   /* you */
        GhUnit u = { "THE BIG O", 8, r->level + 1, hero->health, r->max_hp > 0 ? r->max_hp : 100, hero->shield, 100, bigo_client_shield_note, (float)r->flow / 300.0f, buf, { 0.62f, 0.50f, 0.28f }, GH_UNIT_SCALE };
        snprintf(buf, sizeof buf, "FLOW %d", r->flow);
        if (story) { u.name = "TYLER"; u.level = r->story.day; u.third = -1.0f; }
        gh_unit(&u, GH_YOU_X, GH_UNIT_Y);
    }
    if (c) {   /* where, and who else is */
        char under[48];
        int bx = bigo_city_block_of(c, hero->x), bz = bigo_city_block_of(c, hero->z);
        const int out = c->isles && hero->x > (float)((c->coast + 1) * c->pitch); static float reach = 260.0f; reach += ((out ? 560.0f : 260.0f) - reach) * 0.06f; if (reach < 262.0f) reach = 260.0f;      /* at sea it shows more of it */
        gh_map_begin(c, hero->x, hero->z, hero->yaw, reach);
        if (story) bigo_story_draw_map(r, s, c, now_ms);
        map_arcades(c, bx, bz, hero->x, hero->z);
        bigo_campus_draw_map(r, c); bigo_taxi_draw_map(r, c, now_ms); bigo_job_draw_map(r, c, now_ms);
        for (int k = 0; k < c->pickup_count; k++) {
            const BigoPickup *q = &c->pickups[k];
            if (q->taken) continue;
            if (q->kind == BIGO_PICKUP_CRATE) gh_map_dot(q->x, q->z, 1.6f, 0.75f, 0.60f, 0.35f, 0);
            else if (q->kind == BIGO_PICKUP_SHRINE) gh_map_dot(q->x, q->z, 3.2f, 1.0f, 0.85f, 0.25f, 0);
            else gh_map_dot(q->x, q->z, 2.6f, q->kind == BIGO_PICKUP_SHIELD ? 0.3f : 1.0f, q->kind == BIGO_PICKUP_SHIELD ? 0.6f : 0.45f, q->kind == BIGO_PICKUP_SHIELD ? 1.0f : 0.2f, 0);
        }
        for (int i = 1; i < MAX_CLIENTS; i++) {
            const PlayerState *q = &s->players[i];
            int kind = q->active && q->state != STATE_DEAD ? bigo_run_target_kind(s, i) : 0;
            if (kind == 1) {   /* a strain is a bigger dot of its colour */
                int g = witness_ai_zombie_strain(i);
                float cr = 0.62f, cg = 0.62f, cb = 0.58f;
                if (g > 0) bigo_client_strain_rgb(g, &cr, &cg, &cb);
                gh_map_dot(q->x, q->z, g > 0 ? 2.6f : 1.8f, cr, cg, cb, 0);
            } else if (kind == 5) {
                int k = bigo_rival_seat_of(r, i);
                float cr = 1, cg = 1, cb = 1;
                if (k >= 0) bigo_client_strain_rgb(r->rivals[k].strain, &cr, &cg, &cb);
                gh_map_dot(q->x, q->z, 5.0f, cr, cg, cb, 1);
            }
            else if (kind == 2) gh_map_dot(q->x, q->z, 3.6f, 0.6f, 0.95f, 0.3f, 1);
            else if (kind == 4) gh_map_dot(q->x, q->z, 3.2f, 1.0f, 1.0f, 1.0f, 1);
        }
        for (int k = 0; k < BIGO_CLONES_MAX; k++) if (r->clones[k].active && r->clones[k].kind == BIGO_ALLY_BROOD) gh_map_dot(r->clones[k].x, r->clones[k].z, 2.0f, 0.25f, 0.85f, 1.0f, 0);
        if (r->rig.state != BIGO_RIG_NONE && r->rig.state != BIGO_RIG_DOWN) {   /* the lot he keeps, and him: at the rim until you are near */
            int up = bigo_rig_fighting(&r->rig);
            gh_map_dot(r->rig.x, r->rig.z, 7.0f, 1.0f, 0.42f, 0.08f, 1); gh_map_dot(r->rig.x, r->rig.z, 3.0f, up ? 1.0f : 0.25f, up ? 0.1f + 0.8f * (float)((now_ms / 300u) & 1u) : 0.1f, 0.05f, 1);
        }
        for (int k = 0; k < BIGO_EGGS_MAX; k++) if (r->duck.eggs[k].state) { const BigoEgg *e = &r->duck.eggs[k]; if (e->black) { gh_map_dot(e->x, e->z, 3.2f, 0.80f, 0.76f, 0.66f, 0); gh_map_dot(e->x, e->z, 2.2f, 0.05f, 0.05f, 0.07f, 0); } else gh_map_dot(e->x, e->z, 2.4f, 1.0f, 0.55f, 0.15f, 0); }
        for (int k = 0; k < BIGO_HOUNDS_MAX; k++) if (r->hounds.dog[k].state == BIGO_HOUND_LIVE) { const BigoHoundPose *at = &r->hounds.dog[k].at; gh_map_dot(at->x, at->z, 4.4f, 0.08f, 0.08f, 0.10f, 1); gh_map_dot(at->x, at->z, 2.8f, 1.0f, 0.16f, 0.12f, 1); }
        for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {      /* the map has the one that wants to be seen, whoever is at you, and whoever has just called */
            const BigoRaptor *d = &r->raptors.one[k]; if (d->state != BIGO_RAPTOR_LIVE) continue;
            int hot = d->act == RAPTOR_CHARGE || d->act == RAPTOR_BAIT || d->act == RAPTOR_ROAM || d->act == RAPTOR_PREY, heard = d->call_ms && now_ms - d->call_ms < 1400u, hurt = d->hurt_ms && now_ms - d->hurt_ms < 900u; if (!hot && !heard && !hurt) continue;
            gh_map_dot(d->x, d->z, 4.6f, 0.06f, 0.10f, 0.04f, 1); gh_map_dot(d->x, d->z, 3.0f, d->act == RAPTOR_CHARGE ? 1.0f : 0.62f, d->act == RAPTOR_CHARGE ? 0.35f : 0.95f, 0.12f, 1);
        }
        for (int k = 0; k < BIGO_SHARKS_MAX; k++) {      /* a tigershark; the sea's only while its fin shows */
            const BigoShark *d = &r->sharks.one[k]; if (d->state != BIGO_SHARK_LIVE || (d->move == SHARK_SWIMS && d->under > 2.6f)) continue;
            gh_map_dot(d->x, d->z, 5.4f, 0.03f, 0.06f, 0.08f, 1); gh_map_dot(d->x, d->z, 3.6f, d->act == SHARK_HEEL ? 0.45f : 1.0f, d->act == SHARK_HEEL ? 0.78f : 0.30f, d->act == SHARK_HEEL ? 0.90f : 0.22f, 1);
        }
        if (bigo_heli_up(&r->heli)) { float w = 5.0f + 1.6f * ((now_ms / 260u) & 1u); gh_map_dot(r->heli.x, r->heli.z, w + 1.8f, 0.02f, 0.02f, 0.03f, 1); gh_map_dot(r->heli.x, r->heli.z, w, 1.0f, 0.45f, 0.15f, 1); }
        if (bigo_duck_fighting(&r->duck)) { gh_map_dot(r->duck.x, r->duck.z, 7.0f, 0.10f, 0.10f, 0.14f, 1); gh_map_dot(r->duck.x, r->duck.z, 4.6f, 0.97f, 0.96f, 0.92f, 1); }
        if (r->duck.blade) { float cr, cg, cb; bigo_blade_rgb(r->duck.blade, &cr, &cg, &cb); gh_map_dot(r->duck.chair_x, r->duck.chair_z, 5.0f, cr, cg, cb, 1); }
        if (r->launcher_drop.strain) gh_map_dot(r->launcher_drop.x, r->launcher_drop.z, 3.2f, 1.0f, 0.45f, 0.2f, 1);
        for (int k = 0; k < r->isles.bottles; k++) gh_map_dot(r->isles.bottle[k].x, r->isles.bottle[k].z, 2.4f, 0.45f, 1.0f, 0.62f, 0);
        if (bigo_treasure_mapped(&r->isles)) gh_map_x(r->isles.map_x, r->isles.map_z, 6.5f + 0.8f * sinf((float)now_ms * 0.005f), 0.95f, 0.16f, 0.10f);
        else if (r->isles.at && !bigo_treasure_done(&r->isles, r->isles.at) && hypotf(r->isles.x - hero->x, r->isles.z - hero->z) < 90.0f) gh_map_x(r->isles.x, r->isles.z, 6.0f, 0.95f, 0.16f, 0.10f);      /* you can see it from here */
        const BigoIsle *isle = out ? bigo_isle_near(c, hero->x, hero->z) : NULL;
        if (isle) { BigoIsle q = *isle; bigo_isle_name(&q, under, (int)sizeof under); } else { const char *room = bigo_campus_room(r, s, c); snprintf(under, sizeof under, "%s", room ? room : bigo_city_district_name(bigo_city_district_of(c, bx, bz))); }
        gh_map_end(under);
    }
    if (!bigo_duck_fighting(&r->duck)) {
        const float low = r->story.on && r->story.stars ? -66.0f : 0.0f;                     /* STORY: under the wrenches, and what They know */
        glPushMatrix(); glTranslatef(0, low, 0); draw_rig_bar(r, now_ms); if (!bigo_rig_fighting(&r->rig)) draw_heli_bar(r, now_ms); glPopMatrix();
        if (!bigo_rig_fighting(&r->rig)) draw_heli_mark(r, hero, now_ms);
    }
    draw_duck_hud(r, hero, now_ms);
    /* what they did to you: the edges of the screen */
    if (now_ms < r->frost_until_ms || now_ms < r->rot_until_ms) {
        int cold = now_ms < r->frost_until_ms;
        float cr, cg, cb;
        bigo_client_strain_rgb(cold ? BIGO_STRAIN_FROST : BIGO_STRAIN_ROT, &cr, &cg, &cb);
        rect2d(0, 0, 1280, 26, cr, cg, cb, 0.28f); rect2d(0, 694, 1280, 26, cr, cg, cb, 0.28f);
        rect2d(0, 26, 26, 668, cr, cg, cb, 0.28f); rect2d(1254, 26, 26, 668, cr, cg, cb, 0.28f);
        text2d_c(cold && now_ms < r->rot_until_ms ? "SLOWED  ROTTING" : cold ? "SLOWED" : "ROTTING", 640, 180, 1.8f, cr, cg, cb);
    }
    {   /* the harvest: what you have of each colour's next splice, a mark per splice */
        char n[24];
        float y = GH_TRACK_Y;
        int some = !story;
        if (story) { y = bigo_story_draw_track(r, now_ms, y); for (int k = 1; k < BIGO_STRAINS; k++) some |= r->dna[k] || r->spliced[k]; }
        snprintf(n, sizeof n, "%d KILLS", r->kills);
        if (some) y = gh_track_head("HARVEST", n, y);
        for (int k = 1; k < BIGO_STRAINS; k++) {
            if (story && !r->dna[k] && !r->spliced[k]) continue;                 /* there: only what you have */
            float cr, cg, cb;
            bigo_client_strain_rgb(k, &cr, &cg, &cb);
            y = gh_track_dna(bigo_run_strain_name(k), r->dna[k], bigo_run_dna_need(r, k), r->spliced[k], y, cr, cg, cb);
            gh_rect(GH_TRACK_X, y + 1, GH_TRACK_W, 14, 0, 0, 0, 0.38f);   /* what it gives */
            gh_text(bigo_run_splice_text(k), GH_TRACK_X + 10, y + 4, gh_fit(bigo_run_splice_text(k), 1.1f, GH_TRACK_W - 16), r->spliced[k] ? cr : 0.62f, r->spliced[k] ? cg : 0.62f, r->spliced[k] ? cb : 0.66f);
            y -= 14.0f;
        }
        int crowd = !story || r->biomatter > 0 || bigo_run_horde(r) > 0;
        snprintf(n, sizeof n, "%d/%d", bigo_run_horde(r), bigo_run_horde_max());
        if (crowd) y = gh_track_head("YOUR HORDE", n, y - 5.0f);
        if (crowd) {   /* a gain shows for a second */
            int fresh = r->biomatter_ms && now_ms - r->biomatter_ms < 900u;
            if (fresh) snprintf(n, sizeof n, "+%d   %d", r->biomatter_plus, r->biomatter); else snprintf(n, sizeof n, "%d", r->biomatter);
            y = gh_track_line("BIOMATTER", n, y, fresh ? 1.0f : 0.95f, fresh ? 0.9f : 0.40f, fresh ? 0.5f : 0.48f);
        }
        snprintf(n, sizeof n, "%d", r->best_score);
        if (!story) gh_track_line("BEST SCORE", n, y - 4.0f, 0.8f, 0.8f, 0.85f);
    }
    if (!story) draw_pack(r, s, 24.0f, 700.0f, now_ms);   /* your cards, top left */
    else if (r->phase == BIGO_PHASE_PLAY) bigo_story_draw_prompt(r, s, now_ms);
    if (now_ms < r->toast_until_ms) text2d_c(r->toast, 640, 520, 2.2f, k_gold[0], k_gold[1], k_gold[2]);
    if (r->borrowed_until_ms && r->phase == BIGO_PHASE_PLAY) {   /* Borrowed Time: the screen says how long */
        snprintf(buf, sizeof buf, "%.1f", (float)(r->borrowed_until_ms > now_ms ? r->borrowed_until_ms - now_ms : 0u) / 1000.0f);
        rect2d(0, 0, 1280, 720, 0.35f, 0.0f, 0.0f, 0.25f);
        text2d_c(buf, 640, 400, 6.0f, 1.0f, 0.3f, 0.25f);
        bigo_run_card_status(r, s, BIGO_CARD_BORROWED_TIME, now_ms, buf, (int)sizeof buf);
        text2d_c(buf, 640, 360, 3.0f, 1.0f, 0.85f, 0.4f);
    }
    if (r->phase == BIGO_PHASE_PLAY && c->kind && !story && !(r->isles.at && now_ms - r->isles.at_ms < 4800u)) {   /* where you are: the first five seconds of it that you can see */
        const int shown = (int)(now_ms - r->start_ms); char name[48];
        if (shown >= 0 && shown < 4800) {
            float a = shown < 400 ? (float)shown / 400.0f : 1.0f;
            bigo_city_name(c, name, (int)sizeof name);
            rect2d(640 - 250, 552, 500, 96, 0.02f, 0.03f, 0.05f, 0.42f * a);
            text2d_c(name, 640, 606, 4.2f, 0.98f * a, 0.94f * a, 0.84f * a); text2d_c(bigo_city_kind_label(c->kind), 640, 562, 1.9f, k_gold[0] * a, k_gold[1] * a, k_gold[2] * a);
        }
    }
    if (r->phase == BIGO_PHASE_PLAY && c && c->isles && r->isles.at) {      /* land */
        const int shown = (int)(now_ms - r->isles.at_ms); const BigoIsle *q = shown >= 0 && shown < 3800 ? bigo_isle(c, r->isles.a, r->isles.b) : NULL;
        if (q) { char name[48]; BigoIsle k = *q; bigo_isle_name(&k, name, (int)sizeof name); float a = shown < 300 ? (float)shown / 300.0f : 1.0f;
            rect2d(640 - 250, 552, 500, 96, 0.02f, 0.03f, 0.05f, 0.42f * a); text2d_c(name, 640, 606, 4.2f, 0.98f * a, 0.94f * a, 0.84f * a); text2d_c(bigo_isle_label(k.kind), 640, 562, 1.9f, k_gold[0] * a, k_gold[1] * a, k_gold[2] * a); }
    }
    if (r->hounds.grip_ms && (int)(r->hounds.grip_ms - now_ms) > 0) text2d_c("IT HAS YOU BY THE LEG", 640, 430, 2.4f, 1.0f, 0.32f, 0.26f);
    if (r->raptors.grip_ms && (int)(r->raptors.grip_ms - now_ms) > 0) text2d_c("IT IS ON YOU", 640, 430, 2.4f, 1.0f, 0.32f, 0.26f);
    if (r->phase == BIGO_PHASE_PLAY) { draw_raptor_marks(r, hero); draw_shark_marks(r, hero, now_ms); draw_squad_marks(r, hero, now_ms); draw_aim_marks(r, s, hero, now_ms); }
    if (now_ms < r->will_until_ms) text2d_c("UNBREAKABLE", 640, 470, 2.0f, 1.0f, 0.95f, 0.6f);
    if (r->phase == BIGO_PHASE_DEAD && story) bigo_story_draw_dead(r, now_ms);
    else if (r->phase == BIGO_PHASE_DEAD) {
        rect2d(0, 0, 1280, 720, 0.12f, 0.0f, 0.0f, 0.6f);
        text2d_c(r->heli_hit_ms && r->end_ms - r->heli_hit_ms < 700u ? "SHOT FROM THE AIR" : r->shark_hit_ms && r->end_ms - r->shark_hit_ms < 700u ? "TAKEN BY THE SHARK" : r->raptor_hit_ms && r->end_ms - r->raptor_hit_ms < 700u ? "THE PACK GOT YOU" : r->hound_hit_ms && r->end_ms - r->hound_hit_ms < 700u ? "RUN DOWN BY THEIR DOGS" : r->duck_hit_ms && r->end_ms - r->duck_hit_ms < 1200u ? "THE DUCK TAKES THE DAY" : r->rig_hit_ms && r->end_ms - r->rig_hit_ms < 1200u ? "FLATTENED BY BIG RIG" : r->hp_men ? "SILENCED BY THE MEN" : "THE CITY TOOK YOU", 640, 520, 4.5f, 1.0f, 0.35f, 0.3f);
        snprintf(buf, sizeof buf, "%02u:%02u   %d KILLS   LEVEL %d", t_ms / 60000u, (t_ms / 1000u) % 60u, r->kills, r->level + 1);
        text2d_c(buf, 640, 440, 2.4f, 1.0f, 1.0f, 1.0f);
        snprintf(buf, sizeof buf, "SCORE %d", r->score);
        text2d_c(buf, 640, 390, 3.4f, k_gold[0], k_gold[1], k_gold[2]);
        snprintf(buf, sizeof buf, r->score >= r->best_score && r->score > 0 ? "NEW BEST" : "BEST %d", r->best_score);
        text2d_c(buf, 640, 350, 2.0f, 0.9f, 0.9f, 0.95f);
        snprintf(buf, sizeof buf, "PACK FIRED %d LASER  %d SLUG  %d SHELL   %d BITES   %d RISEN   %d SHRINES", r->shots[0],
                 r->shots[1], r->shots[2], r->clone_bites, r->risen, r->shrines);
        text2d_c(buf, 640, 310, 1.5f, 0.75f, 0.75f, 0.8f);
        snprintf(buf, sizeof buf, "GIANT BUGS  %d CAME  %d KILLED  %d MOLTS  %d ZOMBIES EATEN", r->bugs_spawned, r->bugs_killed,
                 r->bug_molts, r->bug_meals);
        text2d_c(buf, 640, 282, 1.5f, 0.75f, 0.9f, 0.7f);
        snprintf(buf, sizeof buf, "SCIENTISTS  %d CAME  %d KILLED   YOUR HORDE  %d RAISED", r->rivals_came, r->rivals_killed, r->brood_raised);
        text2d_c(buf, 640, 204, 1.5f, 0.85f, 0.85f, 0.95f);
        snprintf(buf, sizeof buf, "THE MEN  %d KILLED   CITIZENS  %d KILLED   %d RUN DOWN", r->men_killed, r->citizens_killed,
                 r->cars.rammed);
        text2d_c(buf, 640, 256, 1.5f, 1.0f, 0.75f, 0.45f);
        if (r->rig.killed) { snprintf(buf, sizeof buf, "BIG RIG  %d SCRAPPED", r->rig.killed); text2d_c(buf, 640, 334, 1.5f, 1.0f, 0.55f, 0.2f); }
        if (r->duck.came) {
            if (r->legend) snprintf(buf, sizeof buf, "THE DUCK  SATISFIED   %d DRAGONS HATCHED   YOU HAD %s", r->duck.hatched, bigo_blade_name(r->legend));
            else snprintf(buf, sizeof buf, "THE DUCK  %d%% LEFT   %d DRAGONS HATCHED   %d EGGS BROKEN", r->duck.killed || r->duck.max_hp <= 0 ? 0 : (int)((long long)r->duck.hp * 100 / r->duck.max_hp), r->duck.hatched, r->duck.broken);
            text2d_c(buf, 640, 178, 1.5f, 0.86f, 0.72f, 1.0f);
        }
        if (bigo_taxi_draw_summary(r, buf, (int)sizeof buf)) text2d_c(buf, 640, 164, 1.5f, 1.0f, 0.85f, 0.25f);
        if (pad_menu_kind() && bigo_client_touch != 2) draw_end_buttons();
        else if (!bigo_client_touch) text2d_c(bigo_client_can_watch ? "R  A NEW CITY      V  WATCH IT      ESC  BACK" : "R  A NEW CITY        ESC  BACK", 640, 230, 2.2f, 1.0f, 1.0f, 1.0f);
        else if (bigo_client_touch == 1) draw_end_buttons();
    }
    end2d();
}

/* ---- the machine in the hub ------------------------------------------------------------------------------------------ */
#define BCAB_X 6.5f
#define BCAB_Z 8.0f
#define BCAB_FACE_YAW (90.0f)    /* local +z (the screen, the deck) toward -x, where the player stands (x ~ 5.3) */
static int (*g_launch)(void) = 0;
static int g_cab_in_hub = 0, g_cab_near = 0, g_cab_anchored = 0;
static float g_cab_floor = 0.0f;

void bigo_cabinet_set_launch(int (*launch)(void)) { g_launch = launch; }

static void cab_face_text(const char *s, float cx, float cy, float z, float w, float r, float g, float b) {
    s = tr(s);
    float units = lang_width(s, 1.0f) - 1.0f, k = w / units;
    glPushMatrix();
    glTranslatef(cx - w * 0.5f, cy + 3.5f * k, z);
    glScalef(k, k, 1.0f);
    glColor3f(r, g, b);
    draw_string(s, 0.0f, 0.0f, 1.0f);
    glPopMatrix();
}

void bigo_cabinet_draw_world(unsigned now_ms, int in_hub, float hx, float hy, float hz) {
    if (!in_hub) { g_cab_in_hub = 0; g_cab_anchored = 0; g_cab_near = 0; return; }
    if (!g_cab_anchored) { g_cab_anchored = 1; g_cab_floor = hy; }
    g_cab_in_hub = 1;
    float dx = hx - (BCAB_X - 1.2f), dz = hz - BCAB_Z;
    g_cab_near = dx * dx + dz * dz < 1.6f * 1.6f && fabsf(hy - g_cab_floor) < 1.5f;
    float p = 0.5f + 0.5f * sinf((float)now_ms * 0.004f);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    glPushMatrix();
    glTranslatef(BCAB_X, g_cab_floor, BCAB_Z);
    glRotatef(BCAB_FACE_YAW, 0.0f, 1.0f, 0.0f);
    /* a stand-up machine in night-city colours: violet sides, a cyan-lit marquee, a zombie-green screen */
    box3(0.0f, 0.95f, 0.0f, 0.9f, 1.9f, 0.8f, 0.07f, 0.05f, 0.1f, 1.0f);
    box3(0.0f, 1.55f, 0.405f, 0.74f, 0.58f, 0.02f, 0.02f, 0.05f, 0.03f, 1.0f);   /* the screen, proud of the body (front 0.415) */
    box3(-0.46f, 1.0f, 0.0f, 0.03f, 2.1f, 0.82f, 0.6f, 0.3f, 0.95f, 1.0f);
    box3(0.46f, 1.0f, 0.0f, 0.03f, 2.1f, 0.82f, 0.6f, 0.3f, 0.95f, 1.0f);
    box3(0.0f, 2.12f, 0.0f, 0.92f, 0.32f, 0.82f, 0.2f + 0.2f * p, 0.7f + 0.25f * p, 0.9f, 1.0f);
    cab_face_text("BIG O", 0.0f, 2.14f, 0.42f, 0.6f, 0.05f, 0.04f, 0.08f);
    /* the attract screen: a skyline and a horde */
    for (int i = 0; i < 7; i++) {
        float bh = 0.08f + 0.05f * (float)((i * 37) % 5);
        box3(-0.3f + 0.1f * (float)i, 1.30f + bh * 0.5f, 0.42f, 0.08f, bh, 0.01f, 0.25f, 0.32f, 0.5f, 1.0f);
    }
    cab_face_text("NIGHT CITY", 0.0f, 1.72f, 0.428f, 0.5f, 0.4f, 1.0f, 0.5f);
    for (int i = 0; i < 5; i++) {
        float zx = -0.28f + 0.14f * (float)i + 0.02f * sinf((float)now_ms * 0.003f + (float)i);
        box3(zx, 1.32f, 0.428f, 0.03f, 0.06f, 0.01f, 0.4f, 0.9f, 0.4f, 1.0f);
    }
    if (((int)(now_ms / 500u)) & 1) cab_face_text("PRESS F", 0.0f, 1.56f, 0.428f, 0.3f, 1.0f, 1.0f, 1.0f);
    box3(0.0f, 1.0f, 0.46f, 0.6f, 0.06f, 0.26f, 0.1f, 0.1f, 0.12f, 1.0f);   /* the control deck */
    box3(-0.15f, 1.07f, 0.48f, 0.04f, 0.1f, 0.04f, 0.9f, 0.2f, 0.2f, 1.0f);  /* stick */
    box3(0.1f, 1.04f, 0.48f, 0.06f, 0.03f, 0.06f, 0.3f, 0.9f, 1.0f, 1.0f);  /* buttons */
    box3(0.22f, 1.04f, 0.48f, 0.06f, 0.03f, 0.06f, 1.0f, 0.8f, 0.2f, 1.0f);
    glPopMatrix();
    glPopAttrib();
}

int bigo_cabinet_use(int in_hub, float hx, float hy, float hz) {
    (void)hx; (void)hy; (void)hz;
    if (!in_hub || !g_cab_anchored || !g_cab_near || !g_launch) return 0;
    return g_launch();
}

void bigo_cabinet_hud(void) {
    if (!g_cab_in_hub || !g_cab_near) return;
    begin2d();
    rect2d(380, 220, 520, 74, 0.0f, 0.0f, 0.0f, 0.55f);
    text2d_c("BIG O  NIGHT CITY", 640, 266, 3.0f, 0.6f, 0.95f, 0.6f);
    text2d_c("F - PLAY: SURVIVE THE CITY, LOAD THE PACK", 640, 234, 2.0f, 0.95f, 0.95f, 0.95f);
    end2d();
}
