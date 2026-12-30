/* ink_guns.c -- see ink_guns.h. */
#include "ink_guns.h"
#include "ink_model.h"

#include "../../../packages/common/protocol.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>

typedef const float Rgb[3];
static Rgb GUNMETAL = { 0.33f, 0.35f, 0.38f }, BLACK = { 0.18f, 0.19f, 0.21f }, STEEL = { 0.56f, 0.58f, 0.62f }, BRASS = { 0.76f, 0.58f, 0.22f }, WALNUT = { 0.46f, 0.27f, 0.15f },
           OLIVE = { 0.30f, 0.38f, 0.22f }, RUBBER = { 0.15f, 0.15f, 0.16f }, BORE = { 0.03f, 0.03f, 0.04f }, RED = { 0.68f, 0.13f, 0.10f }, HIDE = { 0.41f, 0.54f, 0.41f },
           SLATE = { 0.27f, 0.31f, 0.36f };

static float SLEEVE[3] = { 0.15f, 0.14f, 0.18f };      /* what he has on (ink_gun_sleeve) */
static float g_light = 1.0f;
static int g_no_arms = 0;     /* the hands alone: whoever draws them brings the arms (ink_gun_arm) */
#define CELLS(s, t, b, c) ((InkCells){ (unsigned char)(s), (unsigned char)(t), (unsigned char)(b), (unsigned char)(c) })
/* along the barrel, z0 to z1, its middle at height y: w x h at z0, w1 x h1 at z1. front cell = the top, back = the underside */
static void rod(float x, float y, float z0, float z1, float w, float h, float w1, float h1, float cut, InkCells c, Rgb rgb) { ink_light(g_light); ink_bar(2, x, y, z0, z1, w, h, w1, h1, 0, 0, cut, c, rgb); }
#define ROD(x, y, z0, z1, w, h, cut, side, top, rgb) rod(x, y, z0, z1, w, h, w, h, cut, CELLS(side, top, side, INK_SMOOTH), rgb)
/* standing up, y0 to y1: w across, d along z; its foot moved lean back */
static void post(float x, float z, float y0, float y1, float w, float d, float w1, float d1, float lean, float cut, int side, int front, Rgb rgb) {
    ink_light(g_light);
    ink_bar(1, x, z - lean, y0, y1, w, d, w1, d1, 0, lean, cut, CELLS(side, front, front, INK_SMOOTH), rgb);
}
static void bore(float y, float z, float d) { rod(0, y, z, z + 0.012f, d, d, d, d, 1.0f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), BORE); }
static void guard(float z0, float z1, float y0, float y1) {          /* the loop under a trigger, and the trigger */
    ROD(0, y0, z0, z1, 0.10f, 0.045f, 0, INK_STEEL, INK_STEEL, GUNMETAL);
    post(0, z1 - 0.02f, y0, y1, 0.10f, 0.045f, 0.10f, 0.045f, 0, 0, INK_STEEL, INK_STEEL, GUNMETAL);
    post(0, (z0 + z1) * 0.5f, y0 + 0.08f, y1, 0.06f, 0.05f, 0.07f, 0.07f, -0.05f, 0, INK_BRASS, INK_BRASS, BRASS);
}

/* a hand closed round something that stands at (0, y, z) and is w wide, and the arm it belongs to. back = degrees the arm drops */
static void fist(float x, float y, float z, float w, float side, float drop, float turn) {
    glPushMatrix();
    glTranslatef(x, y, z);
    ink_light(g_light);
    post(side * (w * 0.5f + 0.07f), 0.0f, -0.24f, 0.20f, 0.17f, 0.42f, 0.16f, 0.36f, 0, 0.4f, INK_SMOOTH, INK_SMOOTH, HIDE);                          /* the palm */
    for (int i = 0; i < 4; i++) {                                                                                                                      /* round the front, onto the other side */
        float fy = 0.12f - 0.125f * (float)i, l = i == 3 ? 0.30f : 0.38f;
        rod(-side * 0.02f, fy, 0.16f, 0.29f, w + 0.20f, 0.115f, w + 0.10f, 0.10f, 0.35f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), HIDE);
        rod(-side * (w * 0.5f + 0.055f), fy, 0.22f - l, 0.24f, 0.10f, 0.10f, 0.12f, 0.115f, 0.35f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), HIDE);
    }
    glPushMatrix(); glTranslatef(side * w * 0.2f, 0.22f, -0.10f); glRotatef(side * 16.0f, 0, 1, 0);                                                      /* the thumb, along the top */
    rod(0, 0, -0.16f, 0.26f, 0.15f, 0.14f, 0.11f, 0.10f, 0.4f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), HIDE); glPopMatrix();
    if (g_no_arms) { glPopMatrix(); return; }
    glTranslatef(side * (w * 0.5f + 0.06f), -0.04f, -0.10f);
    glRotatef(turn, 0, 1, 0); glRotatef(-drop, 1, 0, 0);
    rod(0, 0, -0.34f, 0.06f, 0.30f, 0.27f, 0.24f, 0.25f, 0.45f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), HIDE);                          /* wrist */
    rod(0, 0, -0.52f, -0.22f, 0.44f, 0.42f, 0.42f, 0.40f, 0.45f, CELLS(INK_PANEL, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), SLEEVE);                        /* cuff */
    rod(0, 0, -2.6f, -0.48f, 0.70f, 0.66f, 0.40f, 0.38f, 0.45f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), SLEEVE);
    glPopMatrix();
}
/* the pistol grip of a long gun, raked back */
static void grip(float z, float y, float len, int cell, Rgb rgb) { post(0, z, y - len, y, 0.19f, 0.30f, 0.17f, 0.27f, 0.20f, 0.45f, cell, cell, rgb); }

/* ---- the guns ---- */
static void magnum(const InkGunPose *p) {
    rod(0, 0.37f, 0.34f, 1.72f, 0.25f, 0.27f, 0.23f, 0.25f, 0.45f, CELLS(INK_PANEL, INK_STEEL, INK_STEEL, INK_STEEL), GUNMETAL);       /* the barrel and its shroud */
    rod(0, 0.17f, 0.34f, 1.60f, 0.19f, 0.19f, 0.17f, 0.15f, 0.40f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), GUNMETAL);       /* underlug */
    ROD(0, 0.535f, 0.30f, 1.66f, 0.13f, 0.09f, 0.0f, INK_VENT, INK_STEEL, BLACK);                                                        /* the vented rib */
    ink_light(g_light); ink_bar(2, 0, 0.62f, 1.40f, 1.62f, 0.05f, 0.04f, 0.05f, 0.14f, 0, 0.02f, 0, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), BLACK);
    rod(0, 0.37f, 1.72f, 1.80f, 0.22f, 0.22f, 0.19f, 0.19f, 0.9f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), STEEL); bore(0.37f, 1.80f, 0.12f);
    ROD(0, 0.55f, -0.34f, 0.40f, 0.24f, 0.13f, 0.30f, INK_STEEL, INK_STEEL, GUNMETAL);                                                   /* top strap */
    ROD(0, 0.00f, -0.34f, 0.42f, 0.24f, 0.17f, 0.30f, INK_PANEL, INK_STEEL, GUNMETAL);
    ROD(0, 0.27f, 0.34f, 0.44f, 0.27f, 0.60f, 0.35f, INK_STEEL, INK_STEEL, GUNMETAL);
    glPushMatrix(); glTranslatef(0, 0.27f, 0); glRotatef(60.0f * p->recoil, 0, 0, 1);                                                    /* six chambers; it turns as it fires */
    rod(0, 0, -0.18f, 0.32f, 0.47f, 0.47f, 0.44f, 0.44f, 1.0f, CELLS(INK_FLUTE, INK_FLUTE, INK_FLUTE, INK_STEEL), STEEL);
    for (int i = 0; i < 6; i++) { float a = 1.0472f * (float)i; ink_light(g_light); rod(0.15f * sinf(a), 0.15f * cosf(a), -0.20f, -0.17f, 0.10f, 0.10f, 0.10f, 0.10f, 1.0f, CELLS(INK_BRASS, INK_BRASS, INK_BRASS, INK_BRASS), BRASS); }
    glPopMatrix();
    ROD(0, 0.27f, -0.32f, -0.20f, 0.40f, 0.46f, 0.55f, INK_STEEL, INK_STEEL, GUNMETAL);                                                  /* recoil shield */
    post(0, -0.42f, -0.12f, 0.50f, 0.23f, 0.26f, 0.21f, 0.18f, 0.02f, 0.45f, INK_PANEL, INK_STEEL, GUNMETAL);                             /* the back of the frame */
    ROD(0, 0.63f, -0.42f, -0.24f, 0.26f, 0.06f, 0.0f, INK_STEEL, INK_STEEL, BLACK);
    for (int s = -1; s <= 1; s += 2) ROD((float)s * 0.085f, 0.70f, -0.40f, -0.28f, 0.075f, 0.09f, 0.0f, INK_STEEL, INK_STEEL, BLACK);     /* rear sight */
    glPushMatrix(); glTranslatef(0, 0.40f, -0.48f); glRotatef(-26.0f + 40.0f * p->recoil, 1, 0, 0);                                      /* the hammer */
    post(0, 0, -0.10f, 0.20f, 0.08f, 0.12f, 0.08f, 0.09f, 0, 0.2f, INK_BRASS, INK_BRASS, BRASS); ROD(0, 0.21f, -0.11f, 0.04f, 0.11f, 0.055f, 0.2f, INK_BRASS, INK_BRASS, BRASS); glPopMatrix();
    ROD(-0.14f, 0.12f, -0.30f, -0.12f, 0.06f, 0.12f, 0.2f, INK_STEEL, INK_STEEL, STEEL);                                                  /* the cylinder latch */
    guard(-0.24f, 0.22f, -0.32f, -0.06f);
    post(0, -0.40f, -0.86f, -0.06f, 0.25f, 0.42f, 0.20f, 0.30f, 0.24f, 0.45f, INK_WOOD, INK_WOOD, WALNUT);
    ROD(-0.115f, -0.26f, -0.50f, -0.42f, 0.03f, 0.08f, 0.6f, INK_BRASS, INK_BRASS, BRASS);
    if (p->hands) fist(0, -0.40f, -0.50f, 0.24f, 1.0f, 38.0f, -10.0f);
}

static void rifle(const InkGunPose *p) {
    float back = 0.16f * p->recoil;
    ROD(0, 0.26f, -0.62f, 0.52f, 0.25f, 0.24f, 0.35f, INK_PANEL, INK_STEEL, GUNMETAL);                                                   /* upper */
    ROD(0, 0.06f, -0.50f, 0.42f, 0.21f, 0.20f, 0.25f, INK_STEEL, INK_STEEL, BLACK);                                                      /* lower */
    rod(0, 0.25f, 0.50f, 1.42f, 0.29f, 0.29f, 0.25f, 0.25f, 0.55f, CELLS(INK_VENT, INK_VENT, INK_VENT, INK_STEEL), OLIVE);               /* handguard */
    ROD(0, 0.41f, -0.56f, 1.34f, 0.12f, 0.06f, 0.0f, INK_VENT, INK_VENT, BLACK);                                                          /* rail */
    ROD(0, 0.25f, 1.42f, 1.86f, 0.10f, 0.10f, 0.9f, INK_STEEL, INK_STEEL, STEEL);
    rod(0, 0.25f, 1.80f, 2.08f, 0.15f, 0.15f, 0.17f, 0.17f, 0.8f, CELLS(INK_VENT, INK_VENT, INK_VENT, INK_STEEL), BLACK); bore(0.25f, 2.08f, 0.09f);
    ROD(0, 0.40f, 1.44f, 1.52f, 0.15f, 0.20f, 0.2f, INK_STEEL, INK_STEEL, BLACK); post(0, 1.48f, 0.48f, 0.66f, 0.035f, 0.05f, 0.03f, 0.03f, 0, 0, INK_STEEL, INK_STEEL, BLACK);
    for (int s = -1; s <= 1; s += 2) post((float)s * 0.075f, 1.48f, 0.46f, 0.68f, 0.03f, 0.08f, 0.03f, 0.05f, 0, 0, INK_STEEL, INK_STEEL, BLACK);
    ROD(0, 0.52f, -0.44f, -0.12f, 0.17f, 0.18f, 0.35f, INK_PANEL, INK_STEEL, BLACK);                                                      /* the sight: a glass, a red dot */
    for (int s = -1; s <= 1; s += 2) post((float)s * 0.085f, -0.30f, 0.58f, 0.80f, 0.025f, 0.10f, 0.025f, 0.08f, 0, 0, INK_STEEL, INK_STEEL, BLACK);
    ROD(0, 0.80f, -0.35f, -0.25f, 0.195f, 0.03f, 0.0f, INK_STEEL, INK_STEEL, BLACK);
    ink_light(-1.0f); ink_box(0, 0.69f, -0.30f, 0.022f, 0.022f, 0.01f, INK_SMOOTH, 1.0f, 0.15f, 0.10f); ink_light(g_light);
    ROD(0.13f, 0.27f, -0.18f - back, 0.18f - back, 0.03f, 0.12f, 0.0f, INK_STEEL, INK_STEEL, STEEL);                                     /* the bolt, in its port */
    ROD(0, 0.36f, -0.74f - back, -0.60f - back, 0.17f, 0.06f, 0.2f, INK_STEEL, INK_STEEL, BLACK);
    glPushMatrix(); glTranslatef(0, -0.02f, 0.26f); glRotatef(-12.0f, 1, 0, 0);                                                          /* magazine: two bends */
    post(0, 0, -0.42f, 0.06f, 0.15f, 0.31f, 0.15f, 0.31f, 0, 0.2f, INK_PANEL, INK_STEEL, GUNMETAL);
    glTranslatef(0, -0.40f, 0); glRotatef(-14.0f, 1, 0, 0); post(0, 0, -0.34f, 0.03f, 0.16f, 0.32f, 0.15f, 0.31f, 0, 0.2f, INK_PANEL, INK_STEEL, GUNMETAL); glPopMatrix();
    guard(-0.32f, 0.06f, -0.20f, 0.0f);
    grip(-0.40f, 0.0f, 0.62f, INK_CHECKER, RUBBER);
    ROD(0, 0.24f, -1.10f, -0.60f, 0.13f, 0.13f, 0.8f, INK_STEEL, INK_STEEL, BLACK);                                                      /* stock */
    rod(0, 0.10f, -1.50f, -0.86f, 0.19f, 0.48f, 0.17f, 0.30f, 0.35f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_CHECKER), OLIVE); ROD(0, 0.10f, -1.58f, -1.49f, 0.20f, 0.50f, 0.3f, INK_CHECKER, INK_CHECKER, RUBBER);
    if (p->hands) { fist(0, -0.26f, -0.50f, 0.19f, 1.0f, 26.0f, -12.0f); fist(0, 0.10f, 0.96f, 0.29f, -1.0f, 30.0f, 34.0f); }
}

static void shotgun(const InkGunPose *p) {
    float pump = 0.42f * sinf(3.1416f * (p->recoil < 0.8f ? p->recoil / 0.8f : 1.0f));
    ROD(0, 0.33f, 0.30f, 2.00f, 0.19f, 0.19f, 0.8f, INK_STEEL, INK_STEEL, GUNMETAL); rod(0, 0.33f, 1.92f, 2.04f, 0.23f, 0.23f, 0.22f, 0.22f, 0.8f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), BLACK); bore(0.33f, 2.04f, 0.15f);
    ROD(0, 0.44f, 0.34f, 1.90f, 0.07f, 0.04f, 0.0f, INK_VENT, INK_STEEL, BLACK); post(0, 1.90f, 0.44f, 0.54f, 0.05f, 0.05f, 0.04f, 0.04f, 0, 0.4f, INK_BRASS, INK_BRASS, BRASS);
    ROD(0, 0.12f, 0.30f, 1.72f, 0.15f, 0.15f, 0.8f, INK_STEEL, INK_STEEL, BLACK); ROD(0, 0.12f, 1.70f, 1.80f, 0.18f, 0.18f, 0.8f, INK_CHECKER, INK_CHECKER, STEEL);
    ROD(0, 0.22f, 1.44f, 1.52f, 0.24f, 0.40f, 0.6f, INK_STEEL, INK_STEEL, BLACK);
    rod(0, 0.11f, 0.72f - pump, 1.34f - pump, 0.29f, 0.25f, 0.25f, 0.23f, 0.55f, CELLS(INK_WOOD, INK_WOOD, INK_WOOD, INK_WOOD), WALNUT);  /* the pump */
    for (int i = 0; i < 4; i++) ROD(0, 0.11f, 0.82f + 0.13f * (float)i - pump, 0.86f + 0.13f * (float)i - pump, 0.30f, 0.26f, 0.55f, INK_SMOOTH, INK_SMOOTH, RUBBER);
    rod(0, 0.23f, -0.62f, 0.36f, 0.25f, 0.36f, 0.27f, 0.42f, 0.35f, CELLS(INK_PANEL, INK_STEEL, INK_STEEL, INK_STEEL), GUNMETAL);        /* receiver */
    ROD(0.135f, 0.26f, -0.22f, 0.18f, 0.02f, 0.15f, 0.0f, INK_SMOOTH, INK_SMOOTH, BORE);
    for (int i = 0; i < 4; i++) {                                                                                                          /* four more on the side */
        float z = -0.44f + 0.19f * (float)i;
        post(-0.18f, z, 0.12f, 0.36f, 0.11f, 0.12f, 0.11f, 0.12f, 0, 0.8f, INK_SMOOTH, INK_SMOOTH, RED); post(-0.18f, z, 0.03f, 0.13f, 0.12f, 0.13f, 0.12f, 0.13f, 0, 0.8f, INK_BRASS, INK_BRASS, BRASS);
    }
    guard(-0.46f, -0.06f, -0.22f, 0.04f);
    rod(0, 0.12f, -0.92f, -0.56f, 0.20f, 0.30f, 0.21f, 0.30f, 0.5f, CELLS(INK_WOOD, INK_WOOD, INK_WOOD, INK_WOOD), WALNUT);
    ink_light(g_light); ink_bar(2, 0, -0.10f, -1.76f, -0.86f, 0.23f, 0.56f, 0.19f, 0.32f, 0, 0.18f, 0.45f, CELLS(INK_WOOD, INK_WOOD, INK_WOOD, INK_WOOD), WALNUT);
    ROD(0, -0.10f, -1.84f, -1.75f, 0.24f, 0.58f, 0.4f, INK_CHECKER, INK_CHECKER, RUBBER);
    if (p->hands) { fist(0, 0.02f, -0.74f, 0.22f, 1.0f, 30.0f, -12.0f); fist(0, 0.02f, 0.98f - pump, 0.29f, -1.0f, 32.0f, 32.0f); }
}

static void sniper(const InkGunPose *p) {
    float bolt = 0.34f * sinf(3.1416f * p->recoil);
    rod(0, 0.26f, 0.60f, 2.66f, 0.15f, 0.15f, 0.10f, 0.10f, 0.9f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), GUNMETAL);
    rod(0, 0.26f, 2.60f, 2.98f, 0.17f, 0.19f, 0.19f, 0.21f, 0.6f, CELLS(INK_VENT, INK_VENT, INK_VENT, INK_STEEL), BLACK); bore(0.26f, 2.98f, 0.08f);
    rod(0, 0.10f, -0.70f, 1.20f, 0.25f, 0.30f, 0.21f, 0.20f, 0.45f, CELLS(INK_PANEL, INK_STEEL, INK_SMOOTH, INK_SMOOTH), SLATE);          /* the chassis */
    ROD(0, 0.28f, -0.66f, 0.64f, 0.19f, 0.17f, 0.8f, INK_STEEL, INK_STEEL, GUNMETAL);
    ROD(0, 0.39f, -0.56f, 0.52f, 0.11f, 0.06f, 0.0f, INK_VENT, INK_VENT, BLACK);
    for (int i = 0; i < 2; i++) ROD(0, 0.49f, -0.34f + 0.62f * (float)i, -0.24f + 0.62f * (float)i, 0.21f, 0.24f, 0.5f, INK_STEEL, INK_STEEL, BLACK);
    ROD(0, 0.60f, -0.50f, 0.56f, 0.16f, 0.16f, 1.0f, INK_STEEL, INK_STEEL, BLACK);                                                        /* the scope */
    rod(0, 0.60f, 0.52f, 0.92f, 0.17f, 0.17f, 0.27f, 0.27f, 1.0f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), BLACK);
    rod(0, 0.60f, -0.78f, -0.46f, 0.22f, 0.22f, 0.18f, 0.18f, 1.0f, CELLS(INK_CHECKER, INK_CHECKER, INK_CHECKER, INK_STEEL), BLACK);
    post(0, 0.04f, 0.66f, 0.77f, 0.11f, 0.11f, 0.11f, 0.11f, 0, 0.9f, INK_CHECKER, INK_CHECKER, GUNMETAL); ROD(-0.13f, 0.60f, -0.02f, 0.10f, 0.11f, 0.11f, 0.8f, INK_CHECKER, INK_CHECKER, GUNMETAL);
    ink_light(-1.0f);
    ink_bar(2, 0, 0.60f, -0.795f, -0.780f, 0.17f, 0.17f, 0.17f, 0.17f, 0, 0, 1.0f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), (Rgb){ 0.20f, 0.62f, 0.72f });
    ink_bar(2, 0, 0.60f, 0.920f, 0.930f, 0.21f, 0.21f, 0.21f, 0.21f, 0, 0, 1.0f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), (Rgb){ 0.24f, 0.70f, 0.82f });
    ink_light(g_light);
    glPushMatrix(); glTranslatef(0.10f, 0.28f, -0.42f - bolt); glRotatef(bolt > 0.01f ? 40.0f : 0.0f, 0, 0, 1);                           /* the bolt handle */
    ink_bar(1, 0.12f, 0, -0.10f, 0.02f, 0.06f, 0.06f, 0.06f, 0.06f, -0.10f, 0, 0.6f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), STEEL); ink_box(0.13f, -0.14f, 0, 0.11f, 0.11f, 0.11f, INK_STEEL, 0.56f, 0.58f, 0.62f); glPopMatrix();
    post(0, 0.30f, -0.34f, 0.02f, 0.15f, 0.34f, 0.15f, 0.34f, 0, 0.2f, INK_PANEL, INK_STEEL, BLACK);
    guard(-0.36f, 0.06f, -0.22f, 0.0f);
    grip(-0.44f, 0.0f, 0.62f, INK_CHECKER, RUBBER);
    rod(0, 0.10f, -1.30f, -0.64f, 0.20f, 0.36f, 0.19f, 0.26f, 0.4f, CELLS(INK_PANEL, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), SLATE); ROD(0, 0.33f, -1.24f, -0.84f, 0.17f, 0.12f, 0.5f, INK_CHECKER, INK_CHECKER, RUBBER);
    ROD(0, 0.06f, -1.40f, -1.28f, 0.21f, 0.52f, 0.3f, INK_CHECKER, INK_CHECKER, RUBBER);
    for (int s = -1; s <= 1; s += 2) ROD((float)s * 0.10f, 0.02f, 1.10f, 1.86f, 0.05f, 0.05f, 0.4f, INK_STEEL, INK_STEEL, BLACK);         /* the bipod, folded */
    if (p->hands) { fist(0, -0.26f, -0.54f, 0.19f, 1.0f, 26.0f, -12.0f); fist(0, -0.02f, 0.92f, 0.24f, -1.0f, 30.0f, 34.0f); }
}

static void launcher(const InkGunPose *p) {
    for (int i = 0; i < 3; i++) rod(0, 0.34f, -1.10f + 0.867f * (float)i, -0.233f + 0.867f * (float)i, 0.50f, 0.50f, 0.50f, 0.50f, 1.0f, CELLS(i == 1 ? INK_STEEL : INK_SMOOTH, INK_STEEL, INK_SMOOTH, INK_STEEL), OLIVE);
    rod(0, 0.34f, 1.46f, 1.72f, 0.58f, 0.58f, 0.62f, 0.62f, 1.0f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), GUNMETAL); bore(0.34f, 1.72f, 0.46f);
    if (p->recoil < 0.05f) { rod(0, 0.34f, 1.50f, 2.05f, 0.40f, 0.40f, 0.08f, 0.08f, 1.0f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), RED); rod(0, 0.34f, 1.60f, 1.70f, 0.41f, 0.41f, 0.37f, 0.37f, 1.0f, CELLS(INK_BRASS, INK_BRASS, INK_BRASS, INK_BRASS), BRASS); }
    rod(0, 0.34f, -1.55f, -1.06f, 0.70f, 0.70f, 0.50f, 0.50f, 1.0f, CELLS(INK_VENT, INK_VENT, INK_VENT, INK_STEEL), GUNMETAL);
    for (int i = 0; i < 3; i++) ROD(0, 0.34f, -0.70f + 0.85f * (float)i, -0.58f + 0.85f * (float)i, 0.55f, 0.55f, 1.0f, INK_STEEL, INK_STEEL, i == 1 ? BRASS : BLACK);
    ROD(-0.32f, 0.62f, -0.10f, 0.42f, 0.17f, 0.22f, 0.3f, INK_PANEL, INK_STEEL, BLACK);
    ink_light(-1.0f); ink_box(-0.32f, 0.63f, -0.105f, 0.11f, 0.12f, 0.012f, INK_SMOOTH, 0.20f, 0.85f, 0.45f); ink_light(g_light);
    guard(-0.30f, 0.10f, -0.14f, 0.10f);
    grip(-0.38f, 0.12f, 0.62f, INK_CHECKER, RUBBER); post(0, 0.86f, -0.42f, 0.12f, 0.16f, 0.18f, 0.18f, 0.20f, 0, 0.5f, INK_CHECKER, INK_CHECKER, RUBBER);
    if (p->hands) { fist(0, -0.16f, -0.48f, 0.19f, 1.0f, 26.0f, -10.0f); fist(0, -0.16f, 0.86f, 0.17f, -1.0f, 34.0f, 30.0f); }
}

static void knife(const InkGunPose *p) {
    rod(0, 0, -0.62f, 0.02f, 0.13f, 0.19f, 0.12f, 0.17f, 0.5f, CELLS(INK_CHECKER, INK_CHECKER, INK_CHECKER, INK_STEEL), RUBBER); ROD(0, 0, -0.72f, -0.61f, 0.15f, 0.20f, 0.4f, INK_STEEL, INK_STEEL, STEEL);
    ROD(0, 0, 0.00f, 0.08f, 0.13f, 0.36f, 0.4f, INK_BRASS, INK_BRASS, BRASS);
    ink_light(g_light);
    ink_bar(2, 0, 0.01f, 0.07f, 0.94f, 0.055f, 0.24f, 0.05f, 0.25f, 0, 0.0f, 0.0f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), STEEL);      /* the spine is thick, */
    ink_bar(2, 0, 0.01f, 0.94f, 1.42f, 0.05f, 0.25f, 0.012f, 0.02f, 0, 0.09f, 0.0f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), STEEL);
    ink_bar(2, 0, -0.13f, 0.12f, 0.96f, 0.016f, 0.07f, 0.016f, 0.07f, 0, 0, 0.0f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), (Rgb){ 0.84f, 0.87f, 0.92f });   /* the edge is not */
    for (int i = 0; i < 4; i++) ROD(0, 0.135f, 0.14f + 0.09f * (float)i, 0.19f + 0.09f * (float)i, 0.06f, 0.05f, 0.0f, INK_STEEL, INK_STEEL, GUNMETAL);
    if (p->hands) { glPushMatrix(); glRotatef(90.0f, 1, 0, 0); fist(0, -0.32f, 0.0f, 0.13f, 1.0f, 100.0f, 0.0f); glPopMatrix(); }
}

static void katana(const InkGunPose *p) {
    static const float EDGE[4][3] = { { 0.30f, 0.90f, 1.0f }, { 1.0f, 0.84f, 0.38f }, { 1.0f, 0.12f, 0.16f }, { 0.74f, 0.84f, 1.0f } };      /* the light in it */
    static const float BODY[4][3] = { { 0.56f, 0.58f, 0.62f }, { 0.86f, 0.84f, 0.78f }, { 0.27f, 0.22f, 0.25f }, { 0.62f, 0.68f, 0.84f } };   /* MASAMUNE bright, MURAMASA dark, MIKAZUKI blue */
    static const float WRAP[4][3] = { { 0.24f, 0.11f, 0.12f }, { 0.88f, 0.85f, 0.76f }, { 0.14f, 0.05f, 0.07f }, { 0.16f, 0.20f, 0.42f } };
    const int own = p->legend > 0 && p->legend < 4 ? p->legend : 0;
    static const float at[6][3] = { { 0.10f, 0.000f, 0.17f }, { 0.60f, -0.030f, 0.165f }, { 1.10f, -0.035f, 0.155f }, { 1.60f, -0.010f, 0.145f }, { 2.05f, 0.045f, 0.13f }, { 2.36f, 0.140f, 0.02f } };   /* z, sag, depth: it bends up */
    rod(0, 0, -0.98f, 0.04f, 0.12f, 0.17f, 0.12f, 0.17f, 0.6f, CELLS(INK_CHECKER, INK_CHECKER, INK_CHECKER, INK_BRASS), WRAP[own]); ROD(0, 0, -1.05f, -0.96f, 0.14f, 0.19f, 0.6f, INK_BRASS, INK_BRASS, BRASS);
    ROD(0, 0, 0.03f, 0.09f, 0.32f, 0.38f, 1.0f, INK_BRASS, INK_BRASS, BRASS);
    for (int i = 0; i < 5; i++) {
        ink_light(g_light);
        ink_bar(2, 0, at[i][1], at[i][0], at[i + 1][0], 0.045f, at[i][2], i == 4 ? 0.01f : 0.045f, at[i + 1][2], 0, at[i + 1][1] - at[i][1], 0, CELLS(INK_SMOOTH, INK_STEEL, INK_SMOOTH, INK_STEEL), BODY[own]);
        if (i == 4) continue;
        ink_light(-1.0f);
        ink_bar(2, 0, at[i][1] - at[i][2] * 0.5f - 0.012f, at[i][0], at[i + 1][0], own ? 0.034f : 0.02f, own ? 0.050f : 0.028f, own ? 0.034f : 0.02f, own ? 0.050f : 0.028f, 0, at[i + 1][1] - at[i][1] - (at[i + 1][2] - at[i][2]) * 0.5f, 0, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), EDGE[own]);   /* the edge: cyan, or its own */
        ink_light(g_light);
    }
    if (p->hands) { glPushMatrix(); glRotatef(90.0f, 1, 0, 0); fist(0, -0.26f, 0.0f, 0.12f, 1.0f, 100.0f, 0.0f); fist(0, -0.76f, 0.0f, 0.12f, -1.0f, 100.0f, 0.0f); glPopMatrix(); }
}

static void hammer(const InkGunPose *p) {
    rod(0, 0, -0.95f, 1.30f, 0.15f, 0.18f, 0.12f, 0.15f, 0.6f, CELLS(INK_WOOD, INK_WOOD, INK_WOOD, INK_WOOD), WALNUT); rod(0, 0, -0.98f, -0.34f, 0.17f, 0.20f, 0.16f, 0.19f, 0.6f, CELLS(INK_CHECKER, INK_CHECKER, INK_CHECKER, INK_CHECKER), RUBBER);
    post(0, 1.24f, -0.46f, 0.34f, 0.30f, 0.30f, 0.30f, 0.30f, 0, 0.4f, INK_PANEL, INK_STEEL, GUNMETAL);                                   /* the head, across the handle */
    post(0, 1.24f, -0.62f, -0.44f, 0.37f, 0.37f, 0.36f, 0.36f, 0, 0.5f, INK_STEEL, INK_STEEL, STEEL);
    for (int s = -1; s <= 1; s += 2) { ink_light(g_light); ink_bar(1, (float)s * 0.08f, 1.24f, 0.32f, 0.78f, 0.12f, 0.26f, 0.05f, 0.07f, (float)s * 0.05f, -0.24f, 0.2f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), STEEL); }
    if (p->hands) { glPushMatrix(); glRotatef(90.0f, 1, 0, 0); fist(0, -0.40f, 0.0f, 0.16f, 1.0f, 100.0f, 0.0f); glPopMatrix(); }
}

/* an arrow: its nock at the origin, 2.3 long along +z */
void ink_arrow_draw(float light) {
    g_light = light;
    ROD(0, 0, 0.00f, 2.12f, 0.045f, 0.045f, 0.9f, INK_WOOD, INK_WOOD, WALNUT); ROD(0, 0, -0.03f, 0.07f, 0.065f, 0.065f, 0.6f, INK_SMOOTH, INK_SMOOTH, RED);
    rod(0, 0, 2.08f, 2.18f, 0.06f, 0.06f, 0.15f, 0.05f, 0.2f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), STEEL); rod(0, 0, 2.18f, 2.42f, 0.15f, 0.05f, 0.01f, 0.01f, 0.0f, CELLS(INK_STEEL, INK_STEEL, INK_STEEL, INK_STEEL), STEEL);
    for (int i = 0; i < 3; i++) { glPushMatrix(); glRotatef(120.0f * (float)i, 0, 0, 1); rod(0, 0.075f, 0.12f, 0.52f, 0.018f, 0.12f, 0.018f, 0.03f, 0.0f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), i ? OLIVE : RED); glPopMatrix(); }
}
void ink_arrow(float light) { ink_begin(INK_SHEET_GUN, light); ink_arrow_draw(light); ink_end(); }
/* the bow, upright, its grip at the origin. The limbs bend, the string goes back with the hand on it, and hums when it is let go */
static void bow(const InkGunPose *p) {
    float t = p->draw < 0 ? 0 : p->draw > 1 ? 1 : p->draw, hum = p->draw < 0.02f ? p->recoil * 0.10f * sinf(p->recoil * 40.0f) : 0.0f;
    float my = 0.98f - 0.03f * t, mz = -0.10f - 0.10f * t, ty = 1.62f - 0.20f * t, tz = -0.46f - 0.30f * t, sz = tz - 1.12f * t + hum, ny = 0.10f;
    post(0, 0.02f, -0.36f, 0.36f, 0.17f, 0.24f, 0.17f, 0.24f, 0, 0.5f, INK_WOOD, INK_WOOD, WALNUT); post(0, 0.0f, -0.24f, 0.10f, 0.19f, 0.28f, 0.19f, 0.28f, 0, 0.5f, INK_CHECKER, INK_CHECKER, RUBBER);
    for (int s = -1; s <= 1; s += 2) {      /* a limb: two bends, thinner to its end */
        float f = (float)s;
        ink_light(g_light); ink_bar(1, 0, 0.02f, 0.32f * f, my * f, 0.17f, 0.15f, 0.15f, 0.11f, 0, mz - 0.02f, 0.4f, CELLS(INK_WOOD, INK_WOOD, INK_WOOD, INK_WOOD), WALNUT);
        ink_bar(1, 0, mz, my * f, ty * f, 0.15f, 0.11f, 0.08f, 0.06f, 0, tz - mz, 0.4f, CELLS(INK_WOOD, INK_WOOD, INK_WOOD, INK_WOOD), WALNUT);
        post(0, 0.02f + (mz - 0.02f) * 0.35f, 0.54f * f - 0.04f, 0.54f * f + 0.04f, 0.18f, 0.17f, 0.18f, 0.17f, 0, 0.4f, INK_BRASS, INK_BRASS, BRASS);
        post(0, tz, ty * f - 0.04f, ty * f + 0.04f, 0.10f, 0.09f, 0.10f, 0.09f, 0, 0.5f, INK_BRASS, INK_BRASS, BRASS);
        ink_light(g_light); ink_bar(1, 0, tz, ty * f, ny, 0.022f, 0.022f, 0.022f, 0.022f, 0, sz - tz, 0, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), (Rgb){ 0.88f, 0.86f, 0.78f });
    }
    float away = p->nock;                    /* the hand goes down for an arrow and comes up with it */
    if (away < 0.55f) { float k = away / 0.55f; glPushMatrix(); glTranslatef(0.16f + 0.5f * k, ny - 0.9f * k, sz - 0.3f * k); glRotatef(-28.0f * k, 1, 0, 0); if (k < 0.02f) glTranslatef(-0.05f, 0, 0); ink_arrow_draw(g_light); glPopMatrix(); }
    if (p->hands) {
        fist(0, -0.05f, 0.0f, 0.19f, -1.0f, 26.0f, 24.0f);
        float k = away > 0.5f ? (1.0f - away) * 2.0f : away * 2.0f; k = k > 1 ? 1 : k;
        fist(0.10f + 0.5f * k, ny - 0.02f - 1.0f * k, sz - 0.10f - 0.3f * k, 0.05f, 1.0f, 22.0f, -14.0f);
    }
}
static void spraycan(const InkGunPose *p) {
    post(0, 0, -0.50f, 0.34f, 0.34f, 0.34f, 0.34f, 0.34f, 0, 1.0f, INK_SMOOTH, INK_SMOOTH, STEEL); post(0, 0, -0.36f, 0.16f, 0.355f, 0.355f, 0.355f, 0.355f, 0, 1.0f, INK_PANEL, INK_PANEL, p->spray);
    post(0, 0, 0.33f, 0.44f, 0.32f, 0.32f, 0.18f, 0.18f, 0, 1.0f, INK_STEEL, INK_STEEL, STEEL); post(0, 0, 0.44f, 0.56f, 0.13f, 0.13f, 0.12f, 0.12f, 0, 0.9f, INK_SMOOTH, INK_SMOOTH, RUBBER);
    if (p->hands) fist(0, -0.08f, 0.0f, 0.34f, 1.0f, 34.0f, -10.0f);
}

/* The Men's: short, square, a long straight magazine, and a stock of bent wire */
static void smg(const InkGunPose *p) {
    float back = 0.14f * p->recoil;
    ROD(0, 0.22f, -0.52f, 0.56f, 0.21f, 0.27f, 0.25f, INK_PANEL, INK_STEEL, BLACK);
    ROD(0, 0.37f, -0.46f, 0.50f, 0.09f, 0.05f, 0.0f, INK_VENT, INK_VENT, GUNMETAL);
    rod(0, 0.22f, 0.54f, 1.12f, 0.17f, 0.18f, 0.15f, 0.16f, 0.8f, CELLS(INK_VENT, INK_VENT, INK_VENT, INK_STEEL), GUNMETAL);
    ROD(0, 0.22f, 1.10f, 1.36f, 0.09f, 0.09f, 0.9f, INK_STEEL, INK_STEEL, STEEL); bore(0.22f, 1.36f, 0.06f);
    post(0, 1.04f, 0.30f, 0.48f, 0.04f, 0.05f, 0.03f, 0.03f, 0, 0, INK_STEEL, INK_STEEL, BLACK);
    post(0, 0.30f, -0.82f, 0.12f, 0.15f, 0.24f, 0.15f, 0.24f, 0.05f, 0.2f, INK_PANEL, INK_STEEL, GUNMETAL);
    ROD(0.11f, 0.26f, -0.10f - back, 0.18f - back, 0.03f, 0.08f, 0.0f, INK_STEEL, INK_STEEL, STEEL);
    guard(-0.24f, 0.12f, -0.16f, 0.08f); grip(-0.30f, 0.08f, 0.56f, INK_CHECKER, RUBBER);
    for (int s = -1; s <= 1; s += 2) ROD((float)s * 0.07f, 0.24f, -1.26f, -0.50f, 0.035f, 0.035f, 0.0f, INK_STEEL, INK_STEEL, STEEL);
    post(0, -1.26f, -0.10f, 0.28f, 0.18f, 0.05f, 0.18f, 0.05f, 0, 0.0f, INK_STEEL, INK_STEEL, STEEL);
}
void ink_gun_draw(int id, const InkGunPose *p) {
    g_light = p->light; g_no_arms = p->hands == 2;
    ink_begin(INK_SHEET_GUN, p->light);
    switch (id) {
    case WPN_KNIFE: knife(p); break;       case WPN_AR: rifle(p); break;          case WPN_SHOTGUN: shotgun(p); break;
    case WPN_SNIPER: sniper(p); break;     case WPN_KATANA: katana(p); break;     case WPN_MISSILE: launcher(p); break;
    case WPN_HAMMER: hammer(p); break;     case WPN_BOW: bow(p); break; case WPN_SPRAYCAN: spraycan(p); break; case INK_SMG: smg(p); break;
    default: magnum(p); break;
    }
    ink_end();
}
void ink_gun_sleeve(const float rgb[3]) { static const float HIS[3] = { 0.15f, 0.14f, 0.18f }; for (int i = 0; i < 3; i++) SLEEVE[i] = rgb ? rgb[i] : HIS[i]; }
/* a forearm from a hand back to somewhere off the screen: wrist, cuff, sleeve */
void ink_gun_arm(const float hand[3], const float to[3], float scale, float light) {
    float z[3] = { hand[0] - to[0], hand[1] - to[1], hand[2] - to[2] }, l = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]), x[3], y[3], n;
    if (l < 0.05f) return;
    for (int i = 0; i < 3; i++) z[i] /= l;
    x[0] = z[2]; x[1] = 0; x[2] = -z[0]; n = sqrtf(x[0] * x[0] + x[2] * x[2]);
    if (n < 0.05f) { x[0] = 1; x[2] = 0; n = 1; }
    x[0] /= n; x[2] /= n;
    y[0] = z[1] * x[2] - z[2] * x[1]; y[1] = z[2] * x[0] - z[0] * x[2]; y[2] = z[0] * x[1] - z[1] * x[0];
    float m[16] = { x[0] * scale, x[1] * scale, x[2] * scale, 0, y[0] * scale, y[1] * scale, y[2] * scale, 0, z[0] * scale, z[1] * scale, z[2] * scale, 0, hand[0], hand[1], hand[2], 1 };
    g_light = light;
    ink_begin(INK_SHEET_GUN, light);
    glPushMatrix(); glMultMatrixf(m);
    rod(0, 0, -0.42f, 0.02f, 0.30f, 0.27f, 0.24f, 0.25f, 0.45f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), HIDE);
    rod(0, 0, -0.62f, -0.30f, 0.42f, 0.40f, 0.40f, 0.38f, 0.45f, CELLS(INK_PANEL, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), SLEEVE);
    rod(0, 0, -l / scale, -0.56f, 0.52f, 0.50f, 0.38f, 0.36f, 0.45f, CELLS(INK_SMOOTH, INK_SMOOTH, INK_SMOOTH, INK_SMOOTH), SLEEVE);
    glPopMatrix();
    ink_end();
}
/* where the fire comes out: z and height; 0 = it has none */
static float muzzle(int id, float *y) {
    *y = id == WPN_MAGNUM ? 0.37f : id == WPN_AR ? 0.25f : id == WPN_SHOTGUN ? 0.33f : id == WPN_SNIPER ? 0.26f : id == WPN_MISSILE ? 0.34f : 0.0f;
    return id == WPN_MAGNUM ? 1.82f : id == WPN_AR ? 2.10f : id == WPN_SHOTGUN ? 2.06f : id == WPN_SNIPER ? 3.0f : id == WPN_MISSILE ? 1.76f : 0.0f;
}
/* a star across the muzzle and tongues along the shot, white in the middle and orange at the ends */
static void flash(int id, float k) {
    static const float size[7] = { 0, 1.0f, 0.68f, 1.4f, 1.15f, 0, 1.5f };
    float y, z = muzzle(id, &y), s = id < 7 ? size[id] * (0.55f + 0.45f * k) : 0.0f;
    if (z <= 0.0f || s <= 0.0f || k <= 0.02f) return;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
    glShadeModel(GL_SMOOTH);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 14; i++) {
        float a = 0.4488f * (float)i + 0.3f, l = s * ((i & 1) ? 0.55f : 1.0f) * (0.8f + 0.2f * sinf((float)i * 5.3f)), b = 0.20f, c = cosf(a), d = sinf(a);
        glColor4f(1.0f, 0.96f, 0.80f, k); glVertex3f(cosf(a - b) * s * 0.16f, y + sinf(a - b) * s * 0.16f, z); glVertex3f(cosf(a + b) * s * 0.16f, y + sinf(a + b) * s * 0.16f, z);
        glColor4f(1.0f, 0.45f, 0.08f, 0.0f); glVertex3f(c * l, y + d * l, z + s * 0.35f);
        glColor4f(1.0f, 0.90f, 0.62f, k); glVertex3f(cosf(a - b) * s * 0.12f, y + sinf(a - b) * s * 0.12f, z); glVertex3f(cosf(a + b) * s * 0.12f, y + sinf(a + b) * s * 0.12f, z);
        glColor4f(1.0f, 0.45f, 0.08f, 0.0f); glVertex3f(c * l * 0.3f, y + d * l * 0.3f, z + s * 1.6f);
    }
    glEnd();
    glPopAttrib();
}

void ink_gun_hold(int id) {
    static const float k[10] = { 0.80f, 0.46f, 0.58f, 0.52f, 0.72f, 0.72f, 0.72f, 0.92f, 0.70f, 0.52f };   /* as long as the plain boxes these replace */
    float s = k[id >= 0 && id < 10 ? id : 1];
    glScalef(s, s, s);
    if (id == WPN_MAGNUM) glTranslatef(0, 0, -0.30f);
}
void ink_gun_viewmodel(int id, const InkGunPose *p) {
    /* where it sits (right, up, away), how it turns to the middle of the screen, how it tips, how it rolls, and its size */
    static const float at[10][7] = {
        /* knife  */ { 0.60f, -0.50f, -1.05f, 14.0f, 16.0f, -24.0f, 0.62f }, /* magnum */ { 0.60f, -0.50f, -1.42f, 13.0f, 7.0f, -5.0f, 0.60f },
        /* rifle  */ { 0.50f, -0.56f, -1.30f, 5.5f, 2.5f, 0.0f, 0.56f },     /* shotgun */ { 0.50f, -0.54f, -1.20f, 5.5f, 2.5f, 0.0f, 0.58f },
        /* sniper */ { 0.50f, -0.58f, -1.25f, 5.0f, 2.5f, 0.0f, 0.55f },     /* katana */ { 0.56f, -0.62f, -1.15f, 24.0f, 34.0f, -20.0f, 0.62f },
        /* launcher */ { 0.64f, -0.62f, -1.30f, 6.0f, 2.5f, 0.0f, 0.56f },   /* bow */ { 0.14f, -0.20f, -1.70f, 0.0f, 0.0f, 0.0f, 0.62f },
        /* hammer */ { 0.66f, -0.66f, -1.15f, 16.0f, 40.0f, -14.0f, 0.62f }, /* spray */ { 0.52f, -0.46f, -1.15f, 0.0f, 8.0f, 0.0f, 0.70f } };
    const float *a = at[id >= 0 && id < 10 ? id : 1];
    glTranslatef(a[0], a[1], a[2]);
    glTranslatef(p->push[0], p->push[1], p->push[2]);
    glRotatef(a[3] + p->turn, 0, 1, 0); glRotatef(a[4] + p->tip, 1, 0, 0); glRotatef(a[5] - p->roll, 0, 0, 1);
    glRotatef(180.0f, 0, 1, 0);   /* gun space looks down +z, the eye down -z; x goes with it, so mirror it back: right stays right */
    glScalef(-a[6], a[6], a[6]);
    ink_gun_draw(id, p);
    flash(id, p->flash);
}
