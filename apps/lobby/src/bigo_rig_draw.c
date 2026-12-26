/* bigo_rig_draw.c -- see bigo_rig_draw.h.
 *
 * His joints are the simulation's (bigo_rig_pose): what you see is what you hit. On them hangs a truck: the radiator and the
 * headlamps are his chest, the cab with its windscreen his head, the dual wheels of the back axles his shoulders and calves,
 * the stacks over his back. Shapes are ink_model.c's bars with the truck sheet on them; an outline first, like the enemies'. */
#include "bigo_rig_draw.h"
#include "ink_model.h"
#include "bigo_squad_draw.h"
#include "bigo_heli_draw.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

int rig_shake_permille(int force, int dist);   /* PARENA */
int rig_foot_dm(void); int rig_leap_radius_m(void); int rig_stomp_wind_ms(int); int rig_leap_air_ms(void); int rig_ring_speed(void); int rig_gun_wind_ms(int);

typedef const float Rgb[3];
static Rgb ORANGE = { 0.86f, 0.36f, 0.12f }, FADED = { 0.76f, 0.40f, 0.20f }, FRAME = { 0.40f, 0.41f, 0.34f }, DARK = { 0.24f, 0.25f, 0.25f }, RUBBER = { 0.20f, 0.20f, 0.21f }, CHROME = { 0.62f, 0.64f, 0.66f },
           YELLOW = { 0.92f, 0.70f, 0.14f }, GUN = { 0.33f, 0.36f, 0.32f }, BLACK = { 0.06f, 0.06f, 0.07f };
static float g_l = 1.0f;      /* the light he stands in */

#define CELLS(s, f, b, c) ((InkCells){ (unsigned char)(s), (unsigned char)(f), (unsigned char)(b), (unsigned char)(c) })
/* standing on y: x, z its middle; w across, d deep, at the bottom and at the top */
static void post(float x, float z, float y0, float y1, float w0, float d0, float w1, float d1, float oz, float cut, int side, int front, int back, Rgb rgb) {
    ink_light(g_l); ink_bar(1, x, z, y0, y1, w0, d0, w1, d1, 0, oz, cut, CELLS(side, front, back, INK_GREASE), rgb);
}
#define BLOCK(x, y, z, w, h, d, cut, side, front, rgb) post(x, z, (y) - (h) * 0.5f, (y) + (h) * 0.5f, w, d, w, d, 0, cut, side, front, front, rgb)
/* lying along z */
static void rod(float x, float y, float z0, float z1, float w0, float h0, float w1, float h1, float cut, int side, int cap, Rgb rgb) {
    ink_light(g_l); ink_bar(2, x, y, z0, z1, w0, h0, w1, h1, 0, 0, cut, CELLS(side, side, side, cap), rgb);
}
static void lamp(float x, float y, float z, float w, float h, float d, float r, float g, float b) {   /* gives its own light */
    if (ink_in_hull()) return;
    ink_light(-1.0f); ink_box(x, y, z, w, h, d, INK_GREASE, r, g, b); ink_light(g_l);
}
/* a pair of tyres on an axle along x */
static void wheel(float x, float y, float z, float dia, float wide, float turn) {
    glPushMatrix();
    glTranslatef(x, y, z); glRotatef(90.0f, 0, 0, 1); glRotatef(turn, 0, 1, 0);
    ink_light(g_l);
    ink_bar(1, 0, 0, -wide * 0.5f, -wide * 0.04f, dia * 0.96f, dia * 0.96f, dia, dia, 0, 0, 1.0f, CELLS(INK_TREAD, INK_TREAD, INK_TREAD, INK_HUB), RUBBER);
    ink_bar(1, 0, 0, wide * 0.04f, wide * 0.5f, dia, dia, dia * 0.96f, dia * 0.96f, 0, 0, 1.0f, CELLS(INK_TREAD, INK_TREAD, INK_TREAD, INK_HUB), RUBBER);
    for (int s = -1; s <= 1; s += 2) ink_bar(1, 0, 0, s < 0 ? -wide * 0.5f - 0.35f : wide * 0.5f - 0.1f, s < 0 ? -wide * 0.5f + 0.1f : wide * 0.5f + 0.35f, dia * 0.30f, dia * 0.30f, dia * 0.30f, dia * 0.30f, 0, 0, 1.0f, CELLS(INK_FRAME, INK_FRAME, INK_FRAME, INK_HUB), CHROME);
    glPopMatrix();
}
/* the frame of a limb: y runs from a to b, z is as near to (fx, fz) as that leaves it. The length */
static float limb(const float a[3], const float b[3], float fx, float fy, float fz) {
    float y[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, l = sqrtf(y[0] * y[0] + y[1] * y[1] + y[2] * y[2]) + 0.0001f, d, m;
    for (int i = 0; i < 3; i++) y[i] /= l;
    float z[3] = { fx, fy, fz };
    d = z[0] * y[0] + z[1] * y[1] + z[2] * y[2];
    for (int i = 0; i < 3; i++) z[i] -= d * y[i];
    m = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (m < 0.01f) { z[0] = 0; z[1] = 0; z[2] = 1; m = 1.0f; }
    for (int i = 0; i < 3; i++) z[i] /= m;
    const float x[3] = { y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0] };
    const float mat[16] = { x[0], x[1], x[2], 0, y[0], y[1], y[2], 0, z[0], z[1], z[2], 0, a[0], a[1], a[2], 1 };
    glMultMatrixf(mat);
    return l;
}

/* ---- the parts ---- */
static void leg(const BigoRig *g, const BigoRigPose *p, int i) {
    float s = i ? -1.0f : 1.0f, fs = sinf(p->yaw * 0.0174533f), fc = cosf(p->yaw * 0.0174533f), l;   /* s: which way is out, on local x (left is +) */
    glPushMatrix();
    l = limb(p->hip[i], p->knee[i], fs, 0.4f, fc);
    post(0, 0, -1.0f, l, 4.6f, 5.0f, 4.0f, 4.6f, 0, 0.5f, INK_FRAME, INK_FRAME, INK_FRAME, FRAME);
    post(0, 2.2f, l * 0.10f, l * 0.80f, 5.6f, 2.0f, 4.8f, 1.8f, 0, 0.35f, INK_PAINT, INK_PAINT, INK_PAINT, FADED);          /* a plate of the bonnet */
    post(s * 2.9f, -0.6f, l * 0.05f, l * 0.92f, 1.1f, 1.1f, 1.1f, 1.1f, 0, 1.0f, INK_RAM, INK_RAM, INK_RAM, CHROME);          /* a ram each side */
    post(-s * 2.7f, -1.4f, l * 0.05f, l * 0.92f, 0.9f, 0.9f, 0.9f, 0.9f, 0, 1.0f, INK_RAM, INK_RAM, INK_RAM, CHROME);
    glPopMatrix();
    glPushMatrix();                                                                                                          /* the knee: a hub */
    glTranslatef(p->knee[i][0], p->knee[i][1], p->knee[i][2]); glRotatef(p->yaw, 0, 1, 0);
    glPushMatrix(); glRotatef(90.0f, 0, 0, 1); ink_light(g_l); ink_bar(1, 0, 0, -3.3f, 3.3f, 5.0f, 5.0f, 5.0f, 5.0f, 0, 0, 1.0f, CELLS(INK_FRAME, INK_FRAME, INK_FRAME, INK_HUB), DARK); glPopMatrix();
    BLOCK(0, 0.6f, 2.6f, 4.8f, 4.0f, 2.0f, 0.45f, INK_HAZARD, INK_HAZARD, YELLOW);
    glPopMatrix();
    glPushMatrix();
    l = limb(p->knee[i], p->ankle[i], fs, 0.4f, fc);
    post(0, 0, 0.6f, l + 0.8f, 4.6f, 4.6f, 4.0f, 4.0f, 0, 0.5f, INK_FRAME, INK_FRAME, INK_FRAME, DARK);
    post(0, 1.4f, l * 0.16f, l * 0.96f, 7.0f, 5.4f, 8.2f, 6.6f, 0.5f, 0.30f, INK_PAINT, INK_LOUVRE, INK_PAINT, ORANGE);      /* a boot of bodywork, louvred like a bonnet */
    post(0, 1.6f, l * 0.84f, l * 0.96f, 8.7f, 7.4f, 8.9f, 7.6f, 0.2f, 0.30f, INK_HAZARD, INK_HAZARD, INK_HAZARD, YELLOW);
    post(0, 1.8f, l * 0.955f, l * 1.0f, 9.1f, 7.9f, 8.6f, 7.4f, 0, 0.30f, INK_FRAME, INK_FRAME, INK_FRAME, DARK);
    wheel(s * 4.9f, l * 0.56f, -2.2f, 8.0f, 3.0f, (float)(g->steps * 37));                                                     /* the back axle */
    post(0, -4.0f, l * 0.10f, l * 0.88f, 1.2f, 1.2f, 1.0f, 1.0f, 0, 1.0f, INK_RAM, INK_RAM, INK_RAM, CHROME);
    glPopMatrix();
    glPushMatrix();                                                                                                          /* the foot */
    glTranslatef(p->ankle[i][0], p->ankle[i][1] - 3.0f, p->ankle[i][2]); glRotatef(p->yaw, 0, 1, 0);
    float up = g->foot_y[i] - g->y;
    glTranslatef(0, 3.0f, 0); glRotatef(up > 1.0f ? (up > 9.0f ? 16.0f : up * 1.8f) : 0.0f, 1, 0, 0); glTranslatef(0, -3.0f, 0);   /* its toe hangs when it is off the ground */
    post(0, 0.6f, 0.0f, 2.9f, 9.2f, 13.6f, 8.0f, 11.0f, -0.6f, 0.30f, INK_FRAME, INK_FRAME, INK_FRAME, DARK);
    post(0, -0.4f, 2.6f, 5.2f, 6.8f, 8.4f, 5.4f, 5.6f, -0.6f, 0.40f, INK_PAINT, INK_PAINT, INK_PAINT, FADED);
    post(0, 6.6f, 0.1f, 3.3f, 9.6f, 3.0f, 8.6f, 2.0f, -0.4f, 0.30f, INK_CHROME, INK_CHROME, INK_CHROME, CHROME);               /* a bumper for a toecap */
    for (int k = -1; k <= 1; k += 2) BLOCK((float)k * 5.0f, 1.6f, -1.6f, 1.2f, 2.2f, 7.0f, 0.3f, INK_TREAD, INK_TREAD, RUBBER);
    glPopMatrix();
}

static void arm(const BigoRig *g, const BigoRigPose *p, int i, unsigned now_ms) {
    float s = i ? -1.0f : 1.0f, ts = sinf(p->top_yaw * 0.0174533f), tc = cosf(p->top_yaw * 0.0174533f), l;
    glPushMatrix();
    l = limb(p->shoulder[i], p->elbow[i], ts, 0.0f, tc);
    post(0, 0, 0.0f, l + 0.6f, 3.8f, 4.0f, 3.2f, 3.4f, 0, 0.6f, INK_FRAME, INK_FRAME, INK_FRAME, FRAME);
    post(s * 0.8f, 0, l * 0.34f, l * 0.92f, 4.8f, 5.0f, 4.0f, 4.2f, 0, 0.35f, INK_PAINT, INK_PAINT, INK_PAINT, FADED);
    post(-s * 1.9f, -1.4f, l * 0.1f, l, 0.9f, 0.9f, 0.9f, 0.9f, 0, 1.0f, INK_RAM, INK_RAM, INK_RAM, CHROME);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(p->elbow[i][0], p->elbow[i][1], p->elbow[i][2]); glRotatef(p->top_yaw, 0, 1, 0); glRotatef(90.0f, 0, 0, 1);
    ink_light(g_l); ink_bar(1, 0, 0, -2.3f, 2.3f, 4.0f, 4.0f, 4.0f, 4.0f, 0, 0, 1.0f, CELLS(INK_FRAME, INK_FRAME, INK_FRAME, INK_HUB), DARK);
    glPopMatrix();
    glPushMatrix();
    l = limb(p->elbow[i], p->hand[i], ts, i ? 1.0f : 0.0f, tc);
    if (!i) {
        post(0, 0, 0.4f, l * 0.94f, 5.4f, 5.6f, 6.4f, 6.6f, 0, 0.35f, INK_DOOR_PANEL, INK_PAINT, INK_PAINT, ORANGE);          /* half a door */
        post(0, 0, l * 0.80f, l * 0.95f, 6.8f, 7.0f, 6.8f, 7.0f, 0, 0.35f, INK_HAZARD, INK_HAZARD, INK_HAZARD, YELLOW);
        post(0, 0, l * 0.945f, l * 1.0f, 7.0f, 7.2f, 6.4f, 6.6f, 0, 0.35f, INK_FRAME, INK_FRAME, INK_FRAME, DARK);
        /* the fist */
        post(0, 0.2f, l * 0.96f, l + 3.2f, 4.6f, 5.0f, 5.4f, 5.6f, 0, 0.40f, INK_FRAME, INK_FRAME, INK_FRAME, DARK);
        for (int k = 0; k < 3; k++) { post(-s * 2.2f, -1.8f + 2.0f * (float)k, l + 1.0f, l + 3.7f, 2.0f, 1.7f, 2.4f, 1.8f, 0, 0.35f, INK_GREASE, INK_GREASE, INK_GREASE, FRAME);
            post(-s * 0.4f, -1.8f + 2.0f * (float)k, l + 3.0f, l + 4.8f, 4.0f, 1.7f, 3.2f, 1.6f, 0, 0.35f, INK_GREASE, INK_GREASE, INK_GREASE, FRAME); }
        post(s * 1.2f, 3.0f, l + 0.4f, l + 3.0f, 2.2f, 1.8f, 1.8f, 1.6f, 0, 0.4f, INK_GREASE, INK_GREASE, INK_GREASE, FRAME);
    } else {
        /* a gun off something that flew: five barrels, and a drum */
        post(0, 0, 0.2f, l * 0.70f, 5.6f, 5.8f, 5.6f, 5.8f, 0, 0.40f, INK_LOUVRE, INK_LOUVRE, INK_PAINT, ORANGE);
        post(0, 0, l * 0.62f, l + 1.4f, 4.6f, 4.8f, 4.2f, 4.4f, 0, 0.7f, INK_FRAME, INK_FRAME, INK_FRAME, GUN);
        post(s * 3.6f, -1.6f, l * 0.12f, l * 0.70f, 3.6f, 5.0f, 3.6f, 5.0f, 0, 1.0f, INK_HAZARD, INK_HAZARD, INK_HAZARD, YELLOW);
        for (int k = 0; k < 2; k++) post(s * 3.6f, -1.6f, l * (k ? 0.69f : 0.08f), l * (k ? 0.76f : 0.13f), 3.8f, 5.2f, 3.8f, 5.2f, 0, 1.0f, INK_FRAME, INK_FRAME, INK_FRAME, DARK);
        glPushMatrix(); glRotatef(g->spin, 0, 1, 0);
        for (int k = 0; k < 5; k++) { float a = 1.25664f * (float)k; post(1.25f * sinf(a), 1.25f * cosf(a), l + 1.0f, l + 9.4f, 0.95f, 0.95f, 0.85f, 0.85f, 0, 1.0f, INK_RAM, INK_RAM, INK_RAM, DARK); }
        post(0, 0, l + 4.0f, l + 4.7f, 4.2f, 4.2f, 4.2f, 4.2f, 0, 1.0f, INK_FRAME, INK_FRAME, INK_FRAME, GUN);
        post(0, 0, l + 8.0f, l + 8.8f, 4.0f, 4.0f, 4.0f, 4.0f, 0, 1.0f, INK_CHROME, INK_CHROME, INK_CHROME, CHROME);
        glPopMatrix();
        if (g->act == BIGO_RIG_GUN && now_ms - g->act_ms > (unsigned)rig_gun_wind_ms(g->mad) && now_ms - g->act_ms < 60000u && (now_ms / 45u) % 2u) {
            float f = 2.6f + (float)((now_ms / 45u * 7u) % 5u) * 0.5f;
            lamp(0, l + 10.2f, 0, f * 0.8f, f * 1.5f, f * 0.8f, 1.0f, 0.85f, 0.35f); lamp(0, l + 9.8f, 0, f * 1.9f, f * 0.35f, f * 0.35f, 1.0f, 0.6f, 0.15f); lamp(0, l + 9.8f, 0, f * 0.35f, f * 0.35f, f * 1.9f, 1.0f, 0.6f, 0.15f);
        }
    }
    glPopMatrix();
}

/* how lit his eyes and lamps are: out while he sleeps, flickering on as he gets up, out for good */
static float awake(const BigoRig *g, unsigned now_ms) {
    unsigned t = now_ms - g->state_ms;
    if (g->state == BIGO_RIG_RISING) return t < 250u ? 0.0f : t < 1300u ? ((t / 90u) * 7u % 5u < 2u ? 0.9f : 0.15f) : 1.0f;
    if (g->state == BIGO_RIG_FIGHT || g->state == BIGO_RIG_HOME) return 1.0f;
    if (g->state == BIGO_RIG_DOWN) return t < 1900u ? ((t / 70u) * 5u % 7u < 3u ? 0.8f : 0.1f) : 0.0f;
    return 0.0f;
}

static void top(const BigoRig *g, const BigoRigPose *p, unsigned now_ms) {
    float on = awake(g, now_ms), hot = g->mad ? 0.75f + 0.25f * sinf((float)now_ms * 0.02f) : 0.0f, rev = on > 0.5f ? 0.06f * sinf((float)now_ms * 0.055f) : 0.0f;   /* the engine */
    glPushMatrix();
    glTranslatef(p->hips[0], p->hips[1], p->hips[2]);
    glPushMatrix();                                                                                                          /* hips */
    glRotatef(p->yaw, 0, 1, 0);
    BLOCK(0, -0.6f, 0, 12.5f, 5.0f, 6.4f, 0.35f, INK_FRAME, INK_FRAME, FRAME);
    BLOCK(0, -1.4f, 3.4f, 6.2f, 4.4f, 1.6f, 0.35f, INK_HAZARD, INK_HAZARD, YELLOW);
    for (int s = -1; s <= 1; s += 2) { glPushMatrix(); glTranslatef((float)s * 6.2f, -1.0f, 0); glRotatef(90.0f, 0, 0, 1); ink_light(g_l); ink_bar(1, 0, 0, -1.4f, 1.4f, 6.0f, 6.0f, 6.0f, 6.0f, 0, 0, 1.0f, CELLS(INK_FRAME, INK_FRAME, INK_FRAME, INK_HUB), DARK); glPopMatrix(); }
    glPopMatrix();
    glRotatef(p->top_yaw, 0, 1, 0); glRotatef(p->lean, 1, 0, 0); glTranslatef(0, rev, 0);
    post(0, 0, 0.5f, 6.0f, 7.0f, 6.0f, 8.6f, 7.0f, 0, 0.5f, INK_GREASE, INK_GREASE, INK_GREASE, DARK);                        /* a waist of pipes */
    for (int s = -1; s <= 1; s += 2) post((float)s * 3.6f, 2.4f, 0.0f, 6.0f, 1.3f, 1.3f, 1.3f, 1.3f, 0, 1.0f, INK_RAM, INK_RAM, INK_RAM, CHROME);
    /* the engine bay: his chest */
    post(0, 0.4f, 4.6f, 15.6f, 15.6f, 11.0f, 18.0f, 12.0f, 0.4f, 0.22f, INK_DOOR_PANEL, INK_PAINT, INK_LOUVRE, ORANGE);
    post(0, 6.9f, 5.6f, 15.2f, 8.2f, 1.6f, 9.0f, 1.6f, 0.4f, 0.18f, INK_CHROME, INK_CHROME, INK_CHROME, CHROME);                /* the radiator's surround, and the radiator */
    post(0, 7.6f, 6.3f, 14.6f, 6.8f, 0.8f, 7.6f, 0.8f, 0.4f, 0.0f, INK_RADIATOR, INK_RADIATOR, INK_RADIATOR, CHROME);
    if (hot > 0.0f && !ink_in_hull()) for (int k = 0; k < 4; k++) lamp(-2.4f + 1.6f * (float)k, 9.4f, 8.32f, 0.5f, 5.0f, 0.1f, hot, 0.28f * hot, 0.04f);   /* fire behind the bars */
    post(0, 6.6f, 3.4f, 6.2f, 19.6f, 3.4f, 20.2f, 3.0f, 0, 0.30f, INK_CHROME, INK_CHROME, INK_CHROME, CHROME);                  /* the bumper */
    post(0, 8.2f, 4.0f, 5.5f, 13.0f, 0.5f, 13.0f, 0.5f, 0, 0.0f, INK_HAZARD, INK_HAZARD, INK_HAZARD, YELLOW);
    for (int s = -1; s <= 1; s += 2) {                                                                                       /* headlamps, two and two */
        BLOCK((float)s * 6.7f, 9.0f, 6.9f, 3.8f, 4.6f, 1.6f, 0.35f, INK_CHROME, INK_CHROME, CHROME);
        for (int k = 0; k < 2; k++) lamp((float)s * 6.7f, 7.9f + 2.1f * (float)k, 7.75f, 2.7f, 1.6f, 0.3f, 0.22f + 0.78f * on, 0.20f + 0.70f * on, 0.16f + 0.34f * on);
        BLOCK((float)s * 8.8f, 12.6f, 7.0f, 1.2f, 1.6f, 0.8f, 0.2f, INK_GREASE, INK_GREASE, BLACK); lamp((float)s * 8.8f, 12.6f, 7.5f, 0.8f, 1.1f, 0.3f, 0.30f + 0.70f * on, 0.12f + 0.30f * on, 0.03f);
    }
    /* the cab: his head */
    post(0, -0.2f, 15.2f, 18.0f, 15.8f, 11.4f, 14.6f, 10.6f, 0, 0.20f, INK_PAINT, INK_PAINT, INK_PAINT, FADED);
    post(0, -0.4f, 17.6f, 24.6f, 14.4f, 10.4f, 12.8f, 8.4f, -0.8f, 0.20f, INK_DOOR_PANEL, INK_PAINT, INK_LOUVRE, ORANGE);
    for (int s = -1; s <= 1; s += 2) {
        glPushMatrix(); glTranslatef((float)s * 3.05f, 20.6f, 4.75f); glRotatef(-9.0f, 1, 0, 0); glRotatef((float)s * -9.0f, 0, 0, 1);   /* a frown */
        BLOCK(0, 0, 0, 5.8f, 4.0f, 0.5f, 0.12f, INK_SCREEN, INK_SCREEN, BLACK);
        lamp(0, -0.35f, 0.32f, 3.4f + hot, 1.5f, 0.12f, (0.12f + 0.88f * on), 0.10f + (g->mad ? 0.02f : 0.30f) * on, 0.05f);           /* and somebody is home */
        lamp(0, -0.35f, 0.40f, 1.7f, 0.7f, 0.12f, (0.12f + 0.88f * on), 0.10f + (g->mad ? 0.50f : 0.72f) * on, 0.05f + 0.30f * on);
        glPopMatrix();
        BLOCK((float)s * 8.0f, 20.4f, 3.4f, 0.8f, 5.0f, 2.2f, 0.2f, INK_CHROME, INK_CHROME, CHROME);                             /* mirrors */
        BLOCK((float)s * 7.2f, 20.4f, 3.0f, 1.4f, 0.5f, 0.5f, 0.0f, INK_GREASE, INK_GREASE, DARK);
    }
    post(0, 4.8f, 22.6f, 23.8f, 14.6f, 3.0f, 14.0f, 2.2f, -0.4f, 0.15f, INK_CHROME, INK_CHROME, INK_CHROME, DARK);              /* the visor, low over them */
    for (int k = 0; k < 5; k++) { BLOCK(-4.8f + 2.4f * (float)k, 25.0f, 1.8f, 1.5f, 0.9f, 1.3f, 0.2f, INK_GREASE, INK_GREASE, DARK); lamp(-4.8f + 2.4f * (float)k, 25.1f, 2.5f, 1.0f, 0.5f, 0.2f, 0.32f + 0.68f * on, 0.18f + 0.42f * on, 0.05f); }
    for (int s = -1; s <= 1; s += 2) { rod((float)s * 2.4f, 25.9f, -4.0f, 1.2f, 0.6f, 0.6f, 0.8f, 0.8f, 1.0f, INK_CHROME, INK_GREASE, CHROME); rod((float)s * 2.4f, 25.9f, 1.2f, 2.8f, 0.8f, 0.8f, 2.0f, 2.0f, 1.0f, INK_CHROME, INK_GREASE, CHROME); }   /* the horns */
    for (int s = -1; s <= 1; s += 2) {
        /* the stacks */
        post((float)s * 8.2f, -5.2f, 7.0f, 28.0f, 1.9f, 1.9f, 1.9f, 1.9f, 0, 1.0f, INK_CHROME, INK_CHROME, INK_CHROME, CHROME);
        post((float)s * 8.2f, -5.2f, 10.0f, 20.0f, 2.8f, 2.8f, 2.8f, 2.8f, 0, 1.0f, INK_RADIATOR, INK_RADIATOR, INK_RADIATOR, DARK);
        post((float)s * 8.2f, -5.2f, 27.6f, 30.2f, 2.0f, 2.0f, 2.2f, 2.2f, -1.4f, 1.0f, INK_CHROME, INK_CHROME, INK_CHROME, DARK);
        /* the shoulders: the drive axle's wheels under a mudguard */
        wheel((float)s * 13.0f, 16.2f, 0, 9.6f, 5.0f, 20.0f);
        post((float)s * 12.4f, -0.2f, 19.4f, 22.0f, 8.6f, 9.6f, 6.6f, 7.2f, 0, 0.30f, INK_PAINT, INK_PAINT, INK_PAINT, ORANGE);
        post((float)s * 12.6f, 4.6f, 15.0f, 21.0f, 7.4f, 1.6f, 7.0f, 1.8f, -0.9f, 0.25f, INK_PAINT, INK_PAINT, INK_PAINT, FADED);
        post((float)s * 12.4f, 5.0f, 14.4f, 15.4f, 7.6f, 1.4f, 7.6f, 1.4f, 0, 0.20f, INK_HAZARD, INK_HAZARD, INK_HAZARD, YELLOW);
        rod((float)s * 7.4f, 5.6f, -6.6f, -1.6f, 3.4f, 3.4f, 3.4f, 3.4f, 1.0f, INK_CHROME, INK_HUB, CHROME);                    /* the tanks */
    }
    post(0, -6.6f, 5.4f, 16.0f, 12.0f, 2.6f, 13.0f, 2.6f, 0, 0.25f, INK_FRAME, INK_LOUVRE, INK_LOUVRE, FRAME);                   /* his back: the fifth wheel, and a spare */
    glPushMatrix(); glTranslatef(0, 10.8f, -8.6f); glRotatef(90.0f, 0, 1, 0); wheel(0, 0, 0, 7.6f, 2.2f, 0); glPopMatrix();
    glPopMatrix();
}

static void all_of_him(const BigoRig *g, const BigoRigPose *p, unsigned now_ms) {
    for (int i = 0; i < 2; i++) { leg(g, p, i); arm(g, p, i, now_ms); }
    top(g, p, now_ms);
}

void bigo_rig_draw(const BigoRig *g, unsigned now_ms) {
    if (g->state == BIGO_RIG_NONE) return;
    BigoRigPose p;
    float eye[16], d;
    bigo_rig_pose(g, &p);
    glPushMatrix(); glTranslatef(g->x, g->y + 20.0f, g->z); glGetFloatv(GL_MODELVIEW_MATRIX, eye); glPopMatrix();
    d = sqrtf(eye[12] * eye[12] + eye[13] * eye[13] + eye[14] * eye[14]);
    if (d > 1200.0f) return;
    float hurt = now_ms - g->hurt_ms < 90u && g->state != BIGO_RIG_DOWN ? 1.18f : 1.0f;
    g_l = (g->state == BIGO_RIG_DOWN ? 0.66f : 1.0f) * hurt;
    ink_begin(INK_SHEET_RIG, g_l);
    ink_square(d > 420.0f);
    /* the pen line round all of him, heavier the further off he is */
    float w = 0.12f + 0.0017f * d;
    glColor3f(0.035f, 0.03f, 0.035f);
    glDepthMask(GL_FALSE);
    ink_hull(1, w > 0.7f ? 0.7f : w); ink_square(1); all_of_him(g, &p, now_ms); ink_hull(0, 0); ink_square(d > 420.0f);
    glDepthMask(GL_TRUE);
    all_of_him(g, &p, now_ms);
    ink_square(0);
    ink_end();
}

/* ---- on the ground ---- */
static void band(const BigoCity *c, float x, float z, float y, float r0, float r1, float h0, float h1, float r, float g, float b, float a0, float a1) {
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 72; i++) {
        float t = (float)i / 72.0f * 6.2831853f, s = sinf(t), k = cosf(t);
        float x0 = x + s * r0, z0 = z + k * r0, x1 = x + s * r1, z1 = z + k * r1;
        float y0 = c ? bigo_city_ground_y(c, x0, z0) : y, y1 = c ? bigo_city_ground_y(c, x1, z1) : y;
        glColor4f(r, g, b, a0); glVertex3f(x0, y0 + h0, z0);
        glColor4f(r, g, b, a1); glVertex3f(x1, y1 + h1, z1);
    }
    glEnd();
}
void bigo_ground_band(const BigoCity *c, float x, float z, float y, float r0, float r1, float h0, float h1, float r, float g, float b, float a0, float a1) { band(c, x, z, y, r0, r1, h0, h1, r, g, b, a0, a1); }
static float g_eye[16];   /* the view, kept for the puffs: they face you */
/* a lump of dust or smoke: eight-sided, thin at its edge, and not there at all when it would be in your face */
static void puff(float x, float y, float z, float s, float r, float g, float b, float a) {
    float deep = -(g_eye[2] * x + g_eye[6] * y + g_eye[10] * z + g_eye[14]);
    s *= 1.25f;
    if (deep < s + 6.0f || a <= 0.01f) return;
    if (deep < s + 22.0f) a *= (deep - s - 6.0f) / 16.0f;
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(r, g, b, a); glVertex3f(x, y, z);
    glColor4f(r, g, b, a * 0.25f);
    for (int i = 0; i <= 8; i++) {
        float t = 0.785398f * (float)i + x, c = cosf(t) * s, q = sinf(t) * s;
        glVertex3f(x + g_eye[0] * c + g_eye[1] * q, y + g_eye[4] * c + g_eye[5] * q, z + g_eye[8] * c + g_eye[9] * q);
    }
    glEnd();
}
void bigo_puffs_begin(void) { glGetFloatv(GL_MODELVIEW_MATRIX, g_eye); }
void bigo_puff(float x, float y, float z, float s, float r, float g, float b, float a) { puff(x, y, z, s, r, g, b, a); }
void bigo_rig_draw_ground(const BigoRig *g, const BigoCity *c, unsigned now_ms) {
    if (g->state == BIGO_RIG_NONE) return;
    glGetFloatv(GL_MODELVIEW_MATRIX, g_eye);
    glDepthMask(GL_FALSE);
    if (g->mark_ms && now_ms < g->mark_ms) {                   /* it is coming down here: a ring closing on the place, red all through at the end */
        int leap = g->act == BIGO_RIG_LEAP;
        float rad = leap ? (float)rig_leap_radius_m() : (float)rig_foot_dm() * 0.1f, all = leap ? (float)rig_leap_air_ms() + 950.0f : (float)rig_stomp_wind_ms(g->mad);
        float u = 1.0f - (float)(g->mark_ms - now_ms) / all, blink = 0.75f + 0.25f * sinf((float)now_ms * 0.03f);
        if (u < 0.0f) u = 0.0f;
        band(c, g->mark_x, g->mark_z, g->mark_y, 0.0f, rad, 0.35f, 0.35f, 1.0f, 0.12f, 0.05f, 0.10f + 0.45f * u * blink, 0.20f + 0.45f * u * blink);
        band(c, g->mark_x, g->mark_z, g->mark_y, rad, rad + 0.9f, 0.40f, 0.40f, 1.0f, 0.75f, 0.2f, 0.95f, 0.95f);
        float close_ = rad * (2.6f - 1.6f * u);
        band(c, g->mark_x, g->mark_z, g->mark_y, close_, close_ + 0.7f, 0.40f, 0.40f, 1.0f, 0.3f, 0.1f, 0.85f, 0.85f);
    }
    if (g->ring_ms && now_ms >= g->ring_ms) {                    /* the ground running out from it: dust over a hot edge */
        float m = (float)(now_ms - g->ring_ms) * 0.001f * (float)rig_ring_speed();
        if (m < g->ring_m) {
            float a = 1.0f - 0.55f * m / g->ring_m, in = m > 7.0f ? m - 7.0f : 0.0f;
            band(c, g->ring_x, g->ring_z, g->ring_y, in, m, 0.3f, 3.4f, 0.62f, 0.56f, 0.48f, 0.0f, 0.80f * a);
            band(c, g->ring_x, g->ring_z, g->ring_y, m, m + 0.8f, 3.4f, 0.2f, 0.72f, 0.64f, 0.52f, 0.85f * a, 0.55f * a);
            band(c, g->ring_x, g->ring_z, g->ring_y, m - 0.5f, m + 1.1f, 0.35f, 0.35f, 1.0f, 0.55f, 0.15f, 0.95f * a, 0.95f * a);
        }
    }
    if (g->act == BIGO_RIG_GUN && g->state == BIGO_RIG_FIGHT) {     /* where its fire is falling */
        int firing = now_ms - g->act_ms > (unsigned)rig_gun_wind_ms(g->mad);
        float r = firing ? 4.2f : 6.0f - 1.8f * (float)(now_ms - g->act_ms) / (float)rig_gun_wind_ms(g->mad);
        band(c, g->aim_x, g->aim_z, g->aim_y, r, r + 0.5f, 0.4f, 0.4f, 1.0f, firing ? 0.35f : 0.8f, 0.1f, 0.9f, 0.9f);
        if (firing) for (int k = 0; k < 5; k++) {
            unsigned q = now_ms / 70u + (unsigned)k; float a = (float)(q * 2654435761u >> 22) * 0.00614f, w = (float)((q * 40503u >> 3) & 63u) * 0.05f, up = (float)((now_ms + (unsigned)k * 14u) % 70u) / 70.0f;
            puff(g->aim_x + sinf(a) * w, g->aim_y + 0.6f + 3.4f * up, g->aim_z + cosf(a) * w, 0.6f + 1.3f * up, 0.66f, 0.62f, 0.56f, 0.75f * (1.0f - up));
        }
    }
    if (now_ms - g->shook_ms < 650u) {                              /* dust from under the last foot */
        float u = (float)(now_ms - g->shook_ms) / 650.0f, big = (float)g->shook * 0.001f; if (big > 1.6f) big = 1.6f;
        int f = fabsf(g->foot_y[0] - g->y) < fabsf(g->foot_y[1] - g->y) ? 0 : 1;
        float x = g->ring_ms ? g->ring_x : g->foot_x[f], y = g->ring_ms ? g->ring_y : g->foot_y[f], z = g->ring_ms ? g->ring_z : g->foot_z[f];
        for (int k = 0; k < 12; k++) { float a = 0.5236f * (float)k + 0.3f, m = 6.0f + (9.0f + 9.0f * big) * u; puff(x + sinf(a) * m, y + 1.2f + 3.0f * u, z + cosf(a) * m, (1.2f + 3.2f * u) * (0.6f + 0.6f * big), 0.58f, 0.55f, 0.50f, 0.55f * (1.0f - u)); }
    }
    if (g->state != BIGO_RIG_ASLEEP && g->state != BIGO_RIG_KNEEL) {  /* the stacks */
        BigoRigPose p; bigo_rig_pose(g, &p);
        float s = sinf(p.top_yaw * 0.0174533f), k = cosf(p.top_yaw * 0.0174533f), l = p.lean * 0.0174533f;
        int hard = g->mad || g->act != BIGO_RIG_WALK || g->state == BIGO_RIG_RISING, n = hard ? 9 : 6;
        for (int i = 0; i < 2; i++) {
            float side = i ? 8.2f : -8.2f, up = 30.0f * cosf(l) + 6.4f * sinf(l), fwd = 30.0f * sinf(l) - 6.4f * cosf(l);
            float x = p.hips[0] + s * fwd - k * side, y = p.hips[1] + up, z = p.hips[2] + k * fwd + s * side;
            for (int j = 0; j < n; j++) {
                float u = fmodf((float)now_ms * (hard ? 0.0010f : 0.0006f) + (float)j / (float)n + 0.4f * (float)i, 1.0f), c1 = hard ? 0.10f : 0.24f;
                if (g->mad && u < 0.16f) { puff(x, y + u * 12.0f, z, 1.3f - 3.0f * u, 1.0f, 0.55f, 0.12f, 0.85f); continue; }
                puff(x + 2.2f * sinf(u * 5.0f + (float)j * 2.1f) * u + 5.0f * u, y + 17.0f * u, z + 1.6f * cosf(u * 4.0f + (float)j) * u, 1.0f + 3.4f * u, c1, c1, c1 + 0.01f, (hard ? 0.60f : 0.40f) * (1.0f - u));
            }
        }
    }
    glDepthMask(GL_TRUE);
}

void bigo_rig_shake(const BigoRig *g, float x, float z, unsigned now_ms, float *pitch, float *roll) {
    unsigned t = now_ms - g->shook_ms;
    *pitch = *roll = 0.0f;
    if (g->state == BIGO_RIG_NONE || !g->shook || t > 700u) return;
    float dx = g->x - x, dz = g->z - z, k = (float)rig_shake_permille(g->shook, (int)sqrtf(dx * dx + dz * dz)) * 0.001f, fade = 1.0f - (float)t / 700.0f;
    if (k > 1.5f) k = 1.5f;
    *pitch = 1.9f * k * fade * fade * sinf((float)t * 0.071f + 1.2f); *roll = 1.3f * k * fade * fade * sinf((float)t * 0.053f);
}
