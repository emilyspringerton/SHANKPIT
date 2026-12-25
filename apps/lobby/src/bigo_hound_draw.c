/* bigo_hound_draw.c -- see bigo_hound_draw.h.
 *
 * An original machine: the proportions of its bones are a real robot's (they are what the physics runs), and what hangs on them is ours.
 * The Men dress their dogs as they dress themselves: a black coat, a white shirt front and a black tie, over gunmetal, with one red eye right
 * across the brow and brass rings where the servos are. Shapes are ink_model.c's, on the truck sheet, with the pen line round them.
 * Every link hangs in the frame the simulation put it in: what you see is what you hit. Only the head (its look, its jaw) and the tail are
 * for show. */
#include "bigo_hound_draw.h"
#include "ink_model.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

typedef const float Rgb[3];
static Rgb COAT = { 0.135f, 0.14f, 0.17f }, COAT_UP = { 0.20f, 0.21f, 0.25f }, SHIRT = { 0.96f, 0.95f, 0.92f }, TIE = { 0.06f, 0.06f, 0.075f }, METAL = { 0.50f, 0.52f, 0.55f }, GUN = { 0.31f, 0.32f, 0.35f },
           BRASS = { 0.88f, 0.60f, 0.22f }, RUBBER = { 0.16f, 0.16f, 0.17f }, TOOTH = { 0.98f, 0.97f, 0.90f }, SCORCH = { 0.10f, 0.095f, 0.09f };
static float g_l = 1.0f;
#define CELLS(s, f, b, c) ((InkCells){ (unsigned char)(s), (unsigned char)(f), (unsigned char)(b), (unsigned char)(c) })

/* along the dog: from z0 to z1 (ahead), middle at (x, y), w across and h high at each end */
static void rod(float x, float y, float z0, float z1, float w0, float h0, float w1, float h1, float lift, float cut, int side, int cap, Rgb rgb) {
    ink_light(g_l); ink_bar(2, x, y, z0, z1, w0, h0, w1, h1, 0, lift, cut, CELLS(side, side, side, cap), rgb);
}
/* up and down */
static void post(float x, float z, float y0, float y1, float w0, float d0, float w1, float d1, float oz, float cut, int side, int cap, Rgb rgb) {
    ink_light(g_l); ink_bar(1, x, z, y0, y1, w0, d0, w1, d1, 0, oz, cut, CELLS(side, side, side, cap), rgb);
}
/* a round thing with its axle across: a servo, seen from the side */
static void drum(float x0, float x1, float dia, int cap, Rgb rgb) {
    glPushMatrix(); glRotatef(-90.0f, 0, 0, 1);
    ink_light(g_l); ink_bar(1, 0, 0, x0, x1, dia, dia, dia, dia, 0, 0, 1.0f, CELLS(INK_FRAME, INK_FRAME, INK_FRAME, cap), rgb);
    glPopMatrix();
}
static void glow(float x, float y, float z, float w, float h, float d, float r, float g, float b) {
    if (ink_in_hull()) return;
    ink_light(-1.0f); ink_box(x, y, z, w, h, d, INK_GREASE, r, g, b); ink_light(g_l);
}
/* into a link: our z is its ahead, y its up, x its left */
static void into(const BigoHoundLink *l) {
    const float m[16] = { l->y[0], l->y[1], l->y[2], 0, l->z[0], l->z[1], l->z[2], 0, l->x[0], l->x[1], l->x[2], 0, l->o[0], l->o[1], l->o[2], 1 };
    glMultMatrixf(m);
}

static void trunk(const BigoHound *d, float power, unsigned now_ms) {
    int dead = d->state == BIGO_HOUND_WRECK; Rgb *coat = dead ? &SCORCH : &COAT;
    rod(0, 0.05f, -1.72f, 0.10f, 0.92f, 0.72f, 1.18f, 0.86f, 0.04f, 0.42f, INK_BODYWORK, INK_LOUVRE, *coat);            /* the coat: narrow at the hips, deep in the chest */
    rod(0, 0.09f, 0.10f, 1.62f, 1.18f, 0.86f, 1.34f, 1.12f, -0.03f, 0.42f, INK_BODYWORK, INK_BODYWORK, *coat);
    rod(0, 0.56f, -1.15f, 0.75f, 0.52f, 0.26f, 0.66f, 0.34f, 0.02f, 0.40f, INK_LOUVRE, INK_FRAME, COAT_UP);              /* the battery down its back */
    for (int k = 0; k < 4 && !dead; k++) glow(0, 0.755f, -0.9f + 0.36f * (float)k, 0.10f, 0.03f, 0.20f, 0.35f + 0.65f * power, 0.10f + 0.10f * power, 0.07f);
    /* shirt front, collar, tie */
    rod(0, 0.06f, 1.60f, 1.70f, 0.62f, 0.98f, 0.52f, 0.86f, 0, 0.30f, INK_GREASE, INK_GREASE, SHIRT);
    rod(0, -0.08f, 1.69f, 1.76f, 0.17f, 0.62f, 0.14f, 0.56f, 0, 0.25f, INK_GREASE, INK_GREASE, TIE);
    rod(0, 0.32f, 1.68f, 1.79f, 0.20f, 0.17f, 0.16f, 0.13f, 0, 0.45f, INK_GREASE, INK_GREASE, TIE);
    for (int s = -1; s <= 1; s += 2) {
        rod((float)s * 0.43f, 0.12f, 1.35f, 1.70f, 0.36f, 1.02f, 0.24f, 0.84f, 0, 0.40f, INK_BODYWORK, INK_BODYWORK, COAT_UP);      /* lapels */
        glPushMatrix(); glTranslatef((float)s * 0.18f, 0.50f, 1.70f); glRotatef((float)s * 38.0f, 0, 0, 1); ink_light(g_l); ink_box(0, 0, 0, 0.30f, 0.15f, 0.12f, INK_GREASE, SHIRT[0], SHIRT[1], SHIRT[2]); glPopMatrix();
        glow((float)s * 0.62f, 0.30f, -1.25f, 0.05f, 0.10f, 0.26f, dead ? 0.1f : 0.95f, dead ? 0.03f : 0.20f, 0.05f);     /* tail lights */
    }
    /* a number, stencilled where a coat has a breast pocket */
    if (!ink_in_hull()) for (int k = 0; k < 3; k++) { ink_light(g_l); ink_box(0.61f, 0.26f, 0.42f + 0.16f * (float)k, 0.03f, 0.17f, k == 1 ? 0.10f : 0.04f, INK_GREASE, SHIRT[0], SHIRT[1], SHIRT[2]); }
    /* the tail: a whip aerial, and it says how the dog feels */
    float wag = dead ? 0 : d->act == BIGO_HOUND_HUNT || d->act == BIGO_HOUND_CIRCLE ? sinf((float)now_ms * 0.022f) * 9.0f : sinf((float)now_ms * 0.004f + (float)d->slot) * 14.0f;
    glPushMatrix(); glTranslatef(0, 0.38f, -1.66f); glRotatef(wag, 0, 1, 0);
    float up = dead ? -20.0f : d->act == BIGO_HOUND_HUNT ? 28.0f : 52.0f;
    for (int k = 0; k < 4; k++) { glRotatef(up / 2.0f, 1, 0, 0); rod(0, 0, -0.52f, 0.03f, 0.10f - 0.02f * (float)k, 0.10f - 0.02f * (float)k, 0.12f - 0.02f * (float)k, 0.12f - 0.02f * (float)k, 0, 1.0f, INK_RAM, INK_RAM, k == 3 ? BRASS : GUN); glTranslatef(0, 0, -0.50f); up *= 0.7f; glRotatef(wag * 0.5f, 0, 1, 0); }
    glPopMatrix();
}
static void head(const BigoHound *d, unsigned now_ms) {
    int dead = d->state == BIGO_HOUND_WRECK;
    float look = dead ? 24.0f : d->look, nod = dead ? -38.0f : d->nod;
    glPushMatrix(); glTranslatef(0, 0.42f, 1.36f);
    glRotatef(look * 0.4f, 0, 1, 0); glRotatef(-nod * 0.35f, 1, 0, 0);
    glPushMatrix(); glRotatef(-34.0f, 1, 0, 0);                                                                              /* the neck: two rams and a hose */
    rod(0, 0, 0.0f, 0.86f, 0.50f, 0.50f, 0.38f, 0.40f, 0, 0.8f, INK_FRAME, INK_FRAME, GUN);
    for (int s = -1; s <= 1; s += 2) rod((float)s * 0.27f, 0.05f, 0.05f, 0.80f, 0.12f, 0.12f, 0.10f, 0.10f, 0, 1.0f, INK_RAM, INK_RAM, METAL);
    glPopMatrix();
    glTranslatef(0, 0.56f, 0.72f); glRotatef(look * 0.6f, 0, 1, 0); glRotatef(-nod * 0.65f, 1, 0, 0);
    Rgb *skin = dead ? &SCORCH : &COAT;
    rod(0, 0.10f, -0.42f, 0.34f, 0.60f, 0.50f, 0.66f, 0.52f, 0.02f, 0.45f, INK_BODYWORK, INK_LOUVRE, *skin);              /* the skull */
    rod(0, 0.06f, 0.34f, 1.18f, 0.60f, 0.42f, 0.30f, 0.20f, -0.05f, 0.40f, INK_BODYWORK, INK_BODYWORK, COAT_UP);          /* the upper jaw: a wedge */
    rod(0, 0.02f, 1.14f, 1.24f, 0.20f, 0.14f, 0.16f, 0.10f, 0, 0.6f, INK_GREASE, INK_GREASE, RUBBER);                      /* a nose */
    glPushMatrix(); glTranslatef(0, -0.10f, 0.12f); glRotatef(5.0f + 27.0f * (dead ? 0.35f : d->jaw), 1, 0, 0);                /* the lower */
    rod(0, -0.06f, 0.0f, 0.98f, 0.48f, 0.17f, 0.24f, 0.11f, 0, 0.35f, INK_FRAME, INK_FRAME, METAL);
    if (!ink_in_hull()) for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 4; k++) { ink_light(g_l); ink_box((float)s * (0.20f - 0.030f * (float)k), 0.06f, 0.30f + 0.18f * (float)k, 0.045f, k == 3 ? 0.15f : 0.10f, 0.08f, INK_GREASE, TOOTH[0], TOOTH[1], TOOTH[2]); }
    glPopMatrix();
    if (!ink_in_hull()) for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 4; k++) { ink_light(g_l); ink_box((float)s * (0.25f - 0.036f * (float)k), -0.14f, 0.42f + 0.19f * (float)k, 0.05f, k == 3 ? 0.17f : 0.10f, 0.08f, INK_GREASE, TOOTH[0], TOOTH[1], TOOTH[2]); }
    for (int s = -1; s <= 1; s += 2) {                                                                                        /* ears: two swept blades */
        glPushMatrix(); glTranslatef((float)s * 0.23f, 0.34f, -0.18f); glRotatef(-32.0f + (dead ? -40.0f : d->act == BIGO_HOUND_HUNT ? -18.0f : 0.0f), 1, 0, 0); glRotatef((float)-s * 10.0f, 0, 0, 1);
        post(0, 0, 0, 0.62f, 0.09f, 0.34f, 0.05f, 0.08f, -0.06f, 0.2f, INK_GREASE, INK_GREASE, COAT_UP); glPopMatrix();
    }
    /* the eye: one red bar across the brow, with a brighter spot that goes to and fro */
    float on = dead ? 0.0f : 1.0f, hurt = d->hurt_ms && now_ms - d->hurt_ms < 120u ? 1.0f : 0.0f, sweep = d->act == BIGO_HOUND_HUNT || d->act == BIGO_HOUND_CIRCLE ? 0.0f : sinf((float)now_ms * 0.005f + (float)d->slot) * 0.20f;
    glow(0, 0.215f, 0.335f, 0.62f, 0.12f, 0.08f, 0.10f + 0.62f * on, 0.02f + 0.5f * hurt, 0.02f + 0.5f * hurt);
    if (on > 0) glow(sweep, 0.215f, 0.350f, 0.22f, 0.10f, 0.08f, 1.0f, 0.42f + 0.5f * hurt, 0.30f + 0.5f * hurt);
    glPopMatrix();
}
static void leg(const BigoHound *d, const BigoHoundLink *l, int i, unsigned now_ms) {
    const float S = bigo_hound_scale(), out = i % 2 ? -1.0f : 1.0f; int hurt = d->leg_left[i] < 60 || d->state == BIGO_HOUND_WRECK;
    glPushMatrix(); into(&l[i * 3 + 1]);                                              /* the hip: a servo along the body */
    glPushMatrix(); glRotatef(90.0f, 1, 0, 0); ink_light(g_l); ink_bar(1, 0, 0, -0.26f, 0.26f, 0.58f, 0.58f, 0.58f, 0.58f, 0, 0, 1.0f, CELLS(INK_FRAME, INK_FRAME, INK_FRAME, INK_HUB), GUN); glPopMatrix();
    glPopMatrix();
    glPushMatrix(); into(&l[i * 3 + 2]);
    drum(-out * 0.26f, out * 0.24f, 0.70f, INK_HUB, METAL);                             /* the thigh's servo, a brass ring round it */
    drum(out * 0.22f, out * 0.28f, 0.52f, INK_HUB, hurt ? SCORCH : BRASS);
    float k = 0.35f * S;
    post(0, 0, -k, 0.06f, 0.26f, 0.32f, 0.36f, 0.56f, 0.02f, 0.45f, INK_FRAME, INK_FRAME, GUN);
    post(out * 0.15f, 0.02f, -k * 0.86f, -0.10f, 0.14f, 0.40f, 0.18f, 0.66f, 0.03f, 0.35f, INK_BODYWORK, INK_BODYWORK, hurt ? SCORCH : COAT);      /* a trouser leg */
    post(-out * 0.17f, -0.10f, -k * 0.92f, -0.05f, 0.09f, 0.09f, 0.11f, 0.11f, 0, 1.0f, INK_RAM, INK_RAM, METAL);
    glPopMatrix();
    glPushMatrix(); into(&l[i * 3 + 3]);
    drum(-0.20f, 0.20f, 0.44f, INK_HUB, METAL); drum(out * 0.19f, out * 0.24f, 0.32f, INK_HUB, hurt ? SCORCH : BRASS);
    post(0, 0.01f, -k + 0.05f, 0.02f, 0.13f, 0.16f, 0.24f, 0.32f, 0.03f, 0.55f, INK_FRAME, INK_FRAME, GUN);
    post(0, 0.10f, -k * 0.70f, -0.12f, 0.17f, 0.12f, 0.22f, 0.20f, 0.02f, 0.4f, INK_BODYWORK, INK_BODYWORK, hurt ? SCORCH : COAT_UP);
    post(0, 0.0f, -k * 0.90f, -k * 0.82f, 0.19f, 0.22f, 0.19f, 0.22f, 0, 0.5f, INK_GREASE, INK_GREASE, SHIRT);                                       /* a cuff */
    glPushMatrix(); glTranslatef(0, -k, 0); drum(-0.12f, 0.12f, 0.30f, INK_TREAD, RUBBER); glPopMatrix();
    if (hurt && !ink_in_hull() && (d->state == BIGO_HOUND_LIVE || now_ms - d->dead_ms < 5000u)) {      /* sparks where the wires are out */
        unsigned v = (now_ms / 60u) * 2654435761u + (unsigned)i * 977u; v ^= v >> 13;
        if (v % 5u < 2u) for (int n = 0; n < 3; n++) { float a = (float)((v >> (n * 5)) & 31u) * 0.2f, m = 0.25f + 0.1f * (float)((v >> (n * 3)) & 3u); glow(sinf(a) * m * 0.5f, 0.1f + cosf(a) * m, -0.1f - 0.1f * (float)n, 0.05f, 0.12f, 0.05f, 1.0f, 0.85f, 0.35f); }
    }
    glPopMatrix();
}
static void whole(const BigoHound *d, const BigoHoundLink *l, unsigned now_ms) {
    glPushMatrix(); into(&l[0]); trunk(d, d->hum, now_ms); head(d, now_ms); glPopMatrix();
    for (int i = 0; i < 4; i++) leg(d, l, i, now_ms);
}

void bigo_hounds_draw(const BigoRun *r, unsigned now_ms) {
    for (int k = 0; k < BIGO_HOUNDS_MAX; k++) {
        const BigoHound *d = &r->hounds.dog[k];
        if (!d->state || !bigo_hounds_ready()) continue;
        float eye[16], far_m;
        glPushMatrix(); glTranslatef(d->at.x, d->at.y, d->at.z); glGetFloatv(GL_MODELVIEW_MATRIX, eye); glPopMatrix();
        far_m = sqrtf(eye[12] * eye[12] + eye[13] * eye[13] + eye[14] * eye[14]);
        if (far_m > 420.0f || eye[14] > 8.0f) continue;
        BigoHoundLink l[GQUAD_LINKS]; bigo_hound_links(&d->at, l);
        g_l = (d->state == BIGO_HOUND_WRECK ? 0.72f : 1.0f) * (d->hurt_ms && now_ms - d->hurt_ms < 80u ? 1.35f : 1.0f);
        ink_begin(INK_SHEET_RIG, g_l);
        ink_square(far_m > 90.0f);
        float w = 0.035f + 0.0011f * far_m;
        glColor3f(0.03f, 0.03f, 0.04f); glDepthMask(GL_FALSE);
        ink_hull(1, w > 0.28f ? 0.28f : w); ink_square(1); whole(d, l, now_ms); ink_hull(0, 0); ink_square(far_m > 90.0f);
        glDepthMask(GL_TRUE);
        whole(d, l, now_ms);
        ink_square(0);
        ink_end();
    }
}
