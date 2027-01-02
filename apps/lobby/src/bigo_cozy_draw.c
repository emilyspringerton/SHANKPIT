/* apps/lobby/src/bigo_cozy_draw.c -- see bigo_cozy_draw.h.
 *
 * The neighbours, the garden and what the village gets are GF's (gf/cozy/cz_show.prn, the cozy branch), box for box where they could be. The
 * goods are 85 things in two dozen shapes, each in its own colour (PARENA's), and the same model lies on the sand, bobs over a neighbour's head
 * and is the picture in the menus. The HUD is made of game_hud.h's parts, like ARCADE's and STORY's. */
#include "pad_menu.h"
#include "bigo_cozy_draw.h"
#include "bigo_story_draw.h"
#include "bigo_client.h"
#include "game_hud.h"
#include "../../../packages/ui/lang.h"
#include "../../../packages/world/bigo_isles.h"
#include "../../../packages/world/bigo_city_emit.h"
#include "../../../packages/simulation/bigo_cozy_host.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

char *snug_good_name(int); int snug_good_price(int); int snug_good_ch(int, int); int snug_recipe(int, int); char *snug_skill_name(int); char *snug_rank(int); int snug_try_pct(int, int, int);
int snug_fine_pct(int, int, int, int, int); int snug_day_craft(int); int snug_crop_good(int); int snug_crop_nights(int); int snug_buy_price(int); char *snug_folk_name(int); int snug_folk_trade(int);
int snug_m_good(int); char *snug_t_name(int); char *snug_t_level(int); char *snug_t_doing(int, int); char *snug_t_tune(int);
char *snug_project_name(int); int snug_project_needs(int, int); int snug_project_friends(int); char *snug_project_gives(int); int snug_use(int); int snug_evening_min(void); int isle_dig_ms(void);

/* ---- boxes, in a frame. fb: middle, half sizes, colour 0..255, the way gf/cozy/cz_show.prn has them ------------------------------------------------ */
static float g_lit[3] = { 1, 1, 1 }, g_lamp, g_t;      /* what the light makes of a colour; how much the lamps are on; seconds */
static float g_al = 1.0f;
typedef struct { int r, g, b; } Rgb;
#define C(R, G, B) ((Rgb){ R, G, B })
static Rgb shade(Rgb c, float k) { return C((int)fminf(255, (float)c.r * k), (int)fminf(255, (float)c.g * k), (int)fminf(255, (float)c.b * k)); }
static Rgb mixc(Rgb a, Rgb b, float k) { return C((int)((float)a.r + (float)(b.r - a.r) * k), (int)((float)a.g + (float)(b.g - a.g) * k), (int)((float)a.b + (float)(b.b - a.b) * k)); }
static Rgb good_rgb(int g) { return C(snug_good_ch(g, 0), snug_good_ch(g, 1), snug_good_ch(g, 2)); }
static void fb(float cx, float cy, float cz, float w, float h, float d, Rgb c) {
    const float x0 = cx - w, x1 = cx + w, y0 = cy - h, y1 = cy + h, z0 = cz - d, z1 = cz + d, r = (float)c.r / 255.0f * g_lit[0], g = (float)c.g / 255.0f * g_lit[1], b = (float)c.b / 255.0f * g_lit[2];
    #define F(K) glColor4f(r * (K), g * (K), b * (K), g_al)
    glBegin(GL_QUADS);
    F(1.0f); glVertex3f(x0, y1, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y1, z0); glVertex3f(x0, y1, z0);
    F(0.90f); glVertex3f(x0, y0, z1); glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1); glVertex3f(x0, y1, z1); glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y0, z0);
    F(0.78f); glVertex3f(x0, y0, z0); glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1); glVertex3f(x0, y1, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y1, z1); glVertex3f(x1, y0, z1);
    F(0.60f); glVertex3f(x0, y0, z1); glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1);
    glEnd();
    #undef F
}
static void in(float x, float y, float z, float yaw, float s) { glPushMatrix(); glTranslatef(x, y, z); glRotatef(yaw, 0, 1, 0); if (s != 1.0f) glScalef(s, s, s); }
static void out(void) { glPopMatrix(); }
/* a stick from here to there, `h` half as thick */
static void stick(float x0, float y0, float z0, float x1, float y1, float z1, float h, Rgb c) {
    float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0, l = sqrtf(dx * dx + dy * dy + dz * dz); if (l < 0.01f) return;
    glPushMatrix(); glTranslatef(x0, y0, z0); glRotatef(atan2f(dx, dz) * 57.29578f, 0, 1, 0); glRotatef(-asinf(dy / l) * 57.29578f, 1, 0, 0); fb(0, 0, l * 0.5f, h, h, l * 0.5f, c); glPopMatrix();
}
/* soft light: discs that face you, one in the other */
static float g_face[6];      /* the eye's right and up */
static void face_begin(void) { float m[16]; glGetFloatv(GL_MODELVIEW_MATRIX, m); g_face[0] = m[0]; g_face[1] = m[4]; g_face[2] = m[8]; g_face[3] = m[1]; g_face[4] = m[5]; g_face[5] = m[9]; }
static void glow(float x, float y, float z, float rad, Rgb c, float a) {
    if (a <= 0.01f) return;
    glDepthMask(GL_FALSE); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBegin(GL_TRIANGLE_FAN); glColor4f((float)c.r / 255.0f, (float)c.g / 255.0f, (float)c.b / 255.0f, a); glVertex3f(x, y, z); glColor4f((float)c.r / 255.0f, (float)c.g / 255.0f, (float)c.b / 255.0f, 0);
    for (int k = 0; k <= 16; k++) { float e = 0.3926991f * (float)k, u = cosf(e) * rad, v = sinf(e) * rad; glVertex3f(x + g_face[0] * u + g_face[3] * v, y + g_face[1] * u + g_face[4] * v, z + g_face[2] * u + g_face[5] * v); }
    glEnd(); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_TRUE);
}
static void shadow(float x, float y, float z, float rad) {
    glDepthMask(GL_FALSE); glBegin(GL_TRIANGLE_FAN); glColor4f(0, 0, 0, 0.30f); glVertex3f(x, y + 0.08f, z); glColor4f(0, 0, 0, 0);
    for (int k = 0; k <= 14; k++) { float e = 0.4487990f * (float)k; glVertex3f(x + cosf(e) * rad, y + 0.08f, z + sinf(e) * rad); } glEnd(); glDepthMask(GL_TRUE);
}

/* ---- the goods. about one unit big, standing on y 0, in the frame you are in ------------------------------------------------------------------------------ */
enum { S_SHELL, S_FLUFF, S_STICK, S_GEM, S_LEAF, S_CAP, S_LUMP, S_LOG, S_FISH, S_CRAB, S_SQUID, S_FRUIT, S_FLOWER, S_PUMPKIN, S_JAR, S_SACK, S_STAR, S_PLANK, S_BAR, S_CLOTH, S_COIL, S_PICK, S_ROD, S_CAN, S_BASKET,
       S_HOUSE, S_CHAIR, S_BOAT, S_BELL, S_WHISTLE, S_LAMP, S_HAT, S_KITE, S_BOWL, S_CANDLE, S_ROCKET, S_RING, S_BOX, S_PIE, S_CHIME, S_GLOBE };
static const unsigned char SHAPE[SNUG_GOODS] = {
    S_SHELL, S_FLUFF, S_STICK, S_GEM, S_LEAF, S_LEAF, S_CAP, S_LEAF, S_FRUIT, S_LOG, S_LUMP, S_LOG, S_LUMP, S_LUMP, S_LUMP, S_LUMP, S_LUMP, S_LUMP, S_LUMP, S_LUMP, S_GEM, S_FISH, S_CRAB, S_FISH, S_FISH, S_FISH, S_SQUID,
    S_FRUIT, S_FLOWER, S_PUMPKIN, S_JAR, S_SACK, S_STAR, S_PLANK, S_PLANK, S_BAR, S_BAR, S_BAR, S_BAR, S_BAR, S_BAR, S_CLOTH, S_COIL, S_JAR, S_JAR, S_LUMP, S_PICK, S_PICK, S_ROD, S_ROD, S_CAN, S_BASKET,
    S_HOUSE, S_CHAIR, S_BOAT, S_CHAIR, S_CAN, S_WHISTLE, S_BELL, S_LAMP, S_HAT, S_HAT, S_KITE, S_CLOTH, S_BOWL, S_BOWL, S_JAR, S_CANDLE, S_ROCKET, S_RING, S_RING, S_RING, S_RING, S_BOX,
    S_JAR, S_BOWL, S_BOWL, S_BOWL, S_STICK, S_PIE, S_PIE, S_BOWL, S_CHIME, S_GLOBE, S_PIE };
static void item(int g) {
    if (g < 0 || g >= SNUG_GOODS) return;
    const Rgb c = good_rgb(g), lo = shade(c, 0.74f), hi = shade(c, 1.22f), wood = C(150, 108, 70), dark = C(52, 44, 44), pale = C(248, 244, 232), green = C(92, 146, 62), iron = C(120, 124, 132);
    switch (SHAPE[g]) {
    case S_SHELL: fb(0, 0.18f, 0, 0.62f, 0.16f, 0.5f, c); fb(0, 0.36f, -0.1f, 0.42f, 0.12f, 0.36f, hi); fb(0, 0.18f, 0.5f, 0.24f, 0.12f, 0.14f, lo); break;
    case S_FLUFF: fb(0, 0.5f, 0, 0.05f, 0.5f, 0.05f, green); fb(0, 1.35f, 0, 0.42f, 0.42f, 0.42f, c); break;
    case S_STICK: if (g == 78) { fb(0, 0.3f, 0, 1.2f, 0.05f, 0.05f, wood); for (int k = 0; k < 4; k++) fb(-0.75f + 0.5f * (float)k, 0.3f, 0, 0.2f, 0.2f, 0.22f, k & 1 ? hi : c); break; } fb(0, 0.24f, 0, 1.3f, 0.2f, 0.24f, c); fb(0.6f, 0.5f, 0.2f, 0.14f, 0.4f, 0.12f, lo); fb(-0.7f, 0.42f, -0.1f, 0.3f, 0.1f, 0.1f, lo); break;
    case S_GEM: fb(0, 0.3f, 0, 0.42f, 0.28f, 0.34f, c); fb(0.05f, 0.66f, 0, 0.24f, 0.16f, 0.2f, hi); fb(-0.3f, 0.22f, 0.3f, 0.18f, 0.2f, 0.16f, lo); break;
    case S_LEAF: for (int k = 0; k < 5; k++) { float a = 1.2566f * (float)k; fb(0.34f * cosf(a), 0.55f + 0.12f * (float)(k & 1), 0.34f * sinf(a), 0.13f, 0.55f, 0.09f, k & 1 ? hi : c); } fb(0, 0.3f, 0, 0.26f, 0.12f, 0.26f, g == 7 ? wood : lo); break;
    case S_CAP: fb(0, 0.4f, 0, 0.18f, 0.4f, 0.18f, pale); fb(0, 0.92f, 0, 0.58f, 0.16f, 0.58f, c); fb(0, 1.14f, 0, 0.36f, 0.12f, 0.36f, hi); fb(0.32f, 1.1f, 0.3f, 0.1f, 0.05f, 0.1f, pale); break;
    case S_LUMP: { const int ore = g >= 14 && g <= 19; const Rgb q = ore ? C(128, 124, 120) : c; fb(0, 0.36f, 0, 0.62f, 0.34f, 0.5f, q); fb(-0.12f, 0.78f, 0.05f, 0.38f, 0.2f, 0.34f, shade(q, 1.12f)); fb(0.44f, 0.24f, 0.32f, 0.28f, 0.22f, 0.24f, shade(q, 0.86f)); if (ore) { fb(0.2f, 0.5f, 0.5f, 0.2f, 0.14f, 0.08f, hi); fb(-0.36f, 0.4f, 0.48f, 0.13f, 0.2f, 0.09f, c); fb(0, 0.98f, 0.1f, 0.18f, 0.06f, 0.16f, hi); fb(0.62f, 0.44f, -0.1f, 0.08f, 0.16f, 0.2f, c); } break; }
    case S_LOG: fb(0, 0.36f, 0, 1.05f, 0.34f, 0.34f, lo); fb(1.06f, 0.36f, 0, 0.03f, 0.27f, 0.27f, hi); fb(-1.06f, 0.36f, 0, 0.03f, 0.27f, 0.27f, hi); fb(0.3f, 0.78f, 0.1f, 0.12f, 0.2f, 0.12f, lo); break;
    case S_FISH: fb(0, 0.55f, 0, 0.95f, g == 23 ? 0.22f : 0.42f, 0.24f, c); fb(0, g == 23 ? 0.42f : 0.28f, 0, 0.7f, 0.14f, 0.2f, hi); fb(-1.15f, 0.55f, 0, 0.24f, g == 23 ? 0.2f : 0.5f, 0.08f, lo); fb(0.1f, g == 23 ? 0.85f : 1.05f, 0, 0.36f, 0.14f, 0.06f, lo); fb(0.68f, 0.68f, 0, 0.1f, 0.1f, 0.27f, C(30, 34, 44)); break;
    case S_CRAB: fb(0, 0.42f, 0, 0.62f, 0.24f, 0.44f, c); for (int e = -1; e <= 1; e += 2) { fb(0.85f * (float)e, 0.62f, 0.44f, 0.24f, 0.2f, 0.18f, hi); for (int k = 0; k < 3; k++) fb(0.72f * (float)e, 0.18f, -0.34f + 0.3f * (float)k, 0.24f, 0.07f, 0.06f, lo); fb(0.2f * (float)e, 0.78f, 0.3f, 0.06f, 0.16f, 0.06f, dark); } break;
    case S_SQUID: fb(0, 1.0f, 0, 0.44f, 0.6f, 0.44f, c); fb(0, 1.72f, 0, 0.28f, 0.2f, 0.28f, hi); for (int k = 0; k < 6; k++) { float a = 1.0472f * (float)k; fb(0.42f * cosf(a), 0.26f, 0.42f * sinf(a), 0.1f, 0.28f, 0.1f, lo); } fb(0.2f, 0.75f, 0.45f, 0.1f, 0.12f, 0.04f, dark); fb(-0.2f, 0.75f, 0.45f, 0.1f, 0.12f, 0.04f, dark); break;
    case S_FRUIT: if (g == 8) { fb(0, 0.52f, 0, 0.5f, 0.5f, 0.5f, c); for (int k = -1; k < 2; k++) fb(0.16f * (float)k, 0.7f, 0.5f, 0.07f, 0.07f, 0.03f, dark); break; } for (int k = 0; k < 3; k++) { float x = k == 0 ? 0 : k == 1 ? 0.62f : -0.45f, z = k == 0 ? 0.2f : k == 1 ? -0.2f : -0.45f; fb(x, 0.34f, z, 0.28f, 0.32f, 0.28f, c); fb(x, 0.68f, z, 0.3f, 0.06f, 0.3f, green); } break;
    case S_FLOWER: fb(0, 0.6f, 0, 0.07f, 0.6f, 0.07f, green); fb(0, 1.5f, 0.05f, 0.58f, 0.58f, 0.09f, c); fb(0, 1.5f, 0.14f, 0.28f, 0.28f, 0.09f, C(104, 66, 40)); fb(0.3f, 0.6f, 0, 0.26f, 0.06f, 0.14f, green); break;
    case S_PUMPKIN: fb(0, 0.56f, 0, 0.8f, 0.54f, 0.68f, c); fb(0, 0.56f, 0, 0.68f, 0.48f, 0.8f, lo); fb(0, 1.2f, 0, 0.12f, 0.18f, 0.12f, green); break;
    case S_JAR: fb(0, 0.52f, 0, 0.42f, 0.5f, 0.42f, c); fb(0, 1.1f, 0, 0.32f, 0.1f, 0.32f, g == 43 ? dark : wood); fb(0, 0.5f, 0.43f, 0.26f, 0.22f, 0.02f, pale); break;
    case S_SACK: fb(0, 0.5f, 0, 0.55f, 0.5f, 0.42f, C(206, 184, 146)); fb(0, 1.1f, 0, 0.3f, 0.14f, 0.24f, c); fb(0, 0.52f, 0.43f, 0.26f, 0.24f, 0.02f, c); break;
    case S_STAR: fb(0, 0.7f, 0, 0.36f, 0.36f, 0.36f, c); fb(0, 1.2f, 0, 0.18f, 0.16f, 0.18f, C(230, 90, 110)); fb(0, 0.22f, 0, 0.5f, 0.1f, 0.5f, lo); break;
    case S_PLANK: for (int k = 0; k < 3; k++) fb(k == 1 ? 0.1f : 0, 0.12f + 0.22f * (float)k, 0, 1.15f, 0.09f, 0.34f, k & 1 ? hi : c); break;
    case S_BAR: fb(0, 0.2f, 0, 0.85f, 0.2f, 0.4f, lo); fb(0, 0.44f, 0, 0.7f, 0.1f, 0.3f, c); fb(0, 0.55f, 0, 0.42f, 0.02f, 0.16f, hi); break;
    case S_CLOTH: fb(0, 0.3f, 0, 0.85f, 0.28f, 0.3f, c); fb(0.3f, 0.34f, 0, 0.1f, 0.31f, 0.33f, hi); fb(-0.3f, 0.34f, 0, 0.1f, 0.31f, 0.33f, lo); break;
    case S_COIL: for (int k = 0; k < 8; k++) { float a = 0.7854f * (float)k; fb(0.5f * cosf(a), 0.22f, 0.5f * sinf(a), 0.22f, 0.12f, 0.22f, c); fb(0.46f * cosf(a + 0.4f), 0.46f, 0.46f * sinf(a + 0.4f), 0.2f, 0.12f, 0.2f, hi); } break;
    case S_PICK: fb(0, 0.8f, 0, 0.09f, 0.85f, 0.09f, wood); fb(0, 1.55f, 0, 0.5f, 0.12f, 0.12f, c); fb(0.62f, 1.42f, 0, 0.2f, 0.1f, 0.09f, hi); fb(-0.62f, 1.42f, 0, 0.2f, 0.1f, 0.09f, hi); break;
    case S_ROD: stick(-0.9f, 0.1f, 0, 0.9f, 1.7f, 0, 0.06f, C(170, 132, 90)); fb(-0.45f, 0.44f, 0.12f, 0.2f, 0.2f, 0.1f, c); stick(0.9f, 1.7f, 0, 0.95f, 0.5f, 0, 0.02f, pale); fb(0.95f, 0.45f, 0, 0.09f, 0.1f, 0.09f, C(226, 60, 52)); break;
    case S_CAN: fb(0, 0.5f, 0, 0.5f, 0.45f, 0.42f, c); fb(0, 1.0f, 0, 0.34f, 0.08f, 0.3f, lo); stick(0.45f, 0.4f, 0, 1.05f, 0.95f, 0, 0.09f, lo); fb(-0.68f, 0.62f, 0, 0.08f, 0.3f, 0.08f, lo); fb(-0.56f, 0.9f, 0, 0.16f, 0.07f, 0.08f, lo); if (g == 56) fb(0, 1.16f, 0, 0.09f, 0.1f, 0.09f, dark); break;
    case S_BASKET: fb(0, 0.36f, 0, 0.68f, 0.34f, 0.48f, c); fb(0, 0.7f, 0, 0.74f, 0.07f, 0.54f, lo); stick(-0.66f, 0.7f, 0, 0, 1.4f, 0, 0.06f, lo); stick(0, 1.4f, 0, 0.66f, 0.7f, 0, 0.06f, lo); break;
    case S_HOUSE: fb(0, 0.62f, 0, 0.42f, 0.5f, 0.4f, c); fb(0, 1.22f, 0, 0.58f, 0.1f, 0.52f, C(178, 78, 64)); fb(0, 1.4f, 0, 0.34f, 0.1f, 0.5f, C(178, 78, 64)); fb(0, 0.74f, 0.41f, 0.14f, 0.14f, 0.02f, dark); fb(0, 0.44f, 0.5f, 0.05f, 0.05f, 0.12f, wood); break;
    case S_CHAIR: fb(0, 0.66f, 0, 0.5f, 0.07f, 0.46f, c); fb(0, 1.24f, -0.42f, 0.5f, 0.52f, 0.06f, hi); for (int k = 0; k < 4; k++) fb(k & 1 ? 0.42f : -0.42f, 0.32f, k & 2 ? 0.38f : -0.38f, 0.07f, 0.32f, 0.07f, lo); if (g == 55) for (int e = -1; e <= 1; e += 2) fb(0.42f * (float)e, 0.05f, 0, 0.07f, 0.05f, 0.75f, lo); break;
    case S_BOAT: fb(0, 0.26f, 0, 0.9f, 0.2f, 0.34f, c); fb(1.0f, 0.36f, 0, 0.16f, 0.14f, 0.2f, hi); fb(0, 0.96f, 0, 0.05f, 0.6f, 0.05f, wood); fb(0.3f, 1.0f, 0, 0.28f, 0.42f, 0.03f, pale); fb(-0.22f, 0.86f, 0, 0.18f, 0.28f, 0.03f, pale); break;
    case S_BELL: fb(0, 0.3f, 0, 0.55f, 0.12f, 0.55f, c); fb(0, 0.7f, 0, 0.4f, 0.32f, 0.4f, hi); fb(0, 1.08f, 0, 0.22f, 0.1f, 0.22f, c); fb(0, 0.12f, 0, 0.12f, 0.12f, 0.12f, dark); break;
    case S_WHISTLE: fb(0, 0.3f, 0, 1.0f, 0.13f, 0.13f, c); for (int k = 0; k < 5; k++) fb(-0.5f + 0.28f * (float)k, 0.44f, 0, 0.06f, 0.02f, 0.06f, dark); fb(-0.92f, 0.3f, 0, 0.14f, 0.16f, 0.16f, hi); break;
    case S_LAMP: fb(0, 0.12f, 0, 0.42f, 0.12f, 0.42f, iron); fb(0, 0.62f, 0, 0.3f, 0.38f, 0.3f, c); for (int k = 0; k < 4; k++) fb(k & 1 ? 0.34f : -0.34f, 0.62f, k & 2 ? 0.34f : -0.34f, 0.05f, 0.4f, 0.05f, iron); fb(0, 1.1f, 0, 0.44f, 0.1f, 0.44f, iron); fb(0, 1.34f, 0, 0.16f, 0.06f, 0.06f, iron); break;
    case S_HAT: if (g == 61) { fb(0, 0.4f, 0, 0.52f, 0.36f, 0.52f, c); fb(0, 0.14f, 0, 0.58f, 0.14f, 0.58f, hi); fb(0, 0.9f, 0, 0.17f, 0.17f, 0.17f, pale); break; } fb(0, 0.1f, 0, 0.95f, 0.07f, 0.95f, c); fb(0, 0.42f, 0, 0.48f, 0.28f, 0.48f, hi); fb(0, 0.26f, 0, 0.51f, 0.08f, 0.51f, C(190, 70, 58)); break;
    case S_KITE: glPushMatrix(); glTranslatef(0, 1.0f, 0); glRotatef(45, 0, 0, 1); fb(0, 0, 0, 0.55f, 0.55f, 0.04f, c); fb(0.27f, 0.27f, 0.01f, 0.27f, 0.27f, 0.05f, C(250, 206, 90)); fb(-0.27f, -0.27f, 0.01f, 0.27f, 0.27f, 0.05f, C(250, 206, 90)); glPopMatrix(); for (int k = 0; k < 3; k++) fb(0.12f * (float)(k & 1), 0.12f + 0.0f - 0.26f * (float)k, 0, 0.12f, 0.06f, 0.03f, k & 1 ? c : pale); break;
    case S_BOWL: if (g == 64 || g == 65) { fb(0, 0.42f, 0, 0.38f, 0.4f, 0.38f, g == 64 ? c : C(204, 128, 94)); fb(0.5f, 0.44f, 0, 0.14f, 0.2f, 0.07f, g == 64 ? lo : C(170, 104, 76)); if (g == 65) fb(0, 0.8f, 0, 0.3f, 0.04f, 0.3f, c); break; }
        fb(0, 0.12f, 0, 0.34f, 0.1f, 0.34f, C(86, 110, 150)); fb(0, 0.36f, 0, 0.66f, 0.18f, 0.66f, C(96, 126, 172)); fb(0, 0.55f, 0, 0.56f, 0.05f, 0.56f, c); fb(0.16f, 0.64f, 0.1f, 0.2f, 0.07f, 0.16f, hi); fb(-0.24f, 0.63f, -0.12f, 0.16f, 0.06f, 0.2f, g == 81 ? C(226, 98, 66) : green); break;
    case S_CANDLE: fb(0, 0.4f, 0, 0.3f, 0.4f, 0.3f, c); fb(0, 0.88f, 0, 0.04f, 0.1f, 0.04f, dark); fb(0, 1.08f, 0, 0.09f, 0.14f, 0.09f, C(255, 214, 110)); break;
    case S_ROCKET: fb(0, 0.95f, 0, 0.24f, 0.55f, 0.24f, c); fb(0, 1.6f, 0, 0.14f, 0.14f, 0.14f, C(255, 214, 110)); fb(0, 0.95f, 0, 0.26f, 0.1f, 0.26f, pale); fb(0.2f, 0.3f, -0.1f, 0.05f, 0.34f, 0.05f, wood); break;
    case S_RING: for (int k = 0; k < 10; k++) { float a = 0.62832f * (float)k; fb(0.52f * cosf(a), 0.72f + 0.52f * sinf(a), 0, 0.15f, 0.15f, 0.1f, g == 69 && k & 1 ? hi : g >= 71 ? c : g == 69 ? c : C(214, 222, 234)); } if (g == 70 || g == 72) { fb(0, 0.12f, 0.04f, 0.24f, 0.28f, 0.12f, c); fb(0, 0.12f, 0.17f, 0.1f, 0.12f, 0.03f, hi); } if (g == 71) fb(0, 1.36f, 0, 0.17f, 0.15f, 0.15f, C(104, 196, 240)); break;
    case S_BOX: fb(0, 0.34f, 0, 0.7f, 0.32f, 0.5f, c); fb(0, 0.7f, 0, 0.74f, 0.06f, 0.54f, lo); fb(0, 0.36f, 0.51f, 0.12f, 0.12f, 0.02f, C(255, 214, 92)); fb(0.86f, 0.4f, 0, 0.16f, 0.05f, 0.05f, C(255, 214, 92)); fb(1.0f, 0.5f, 0, 0.05f, 0.14f, 0.05f, C(255, 214, 92)); break;
    case S_PIE: fb(0, 0.24f, 0, 0.72f, 0.22f, 0.72f, C(214, 168, 104)); fb(0, 0.48f, 0, 0.6f, 0.05f, 0.6f, c); for (int k = 0; k < 4; k++) fb(-0.36f + 0.24f * (float)k, 0.55f, 0, 0.05f, 0.03f, 0.6f, g == 80 ? pale : C(232, 192, 130)); break;
    case S_CHIME: fb(0, 1.6f, 0, 0.6f, 0.08f, 0.16f, wood); for (int k = 0; k < 4; k++) fb(-0.42f + 0.28f * (float)k, 1.0f - 0.12f * (float)(k & 1), 0, 0.08f, 0.5f, 0.08f, k & 1 ? hi : c); break;
    case S_GLOBE: fb(0, 0.14f, 0, 0.52f, 0.14f, 0.52f, wood); fb(0, 0.76f, 0, 0.5f, 0.46f, 0.5f, c); fb(0, 0.76f, 0, 0.42f, 0.54f, 0.42f, hi); fb(0, 0.6f, 0.5f, 0.24f, 0.16f, 0.03f, C(250, 206, 190)); break;
    default: fb(0, 0.4f, 0, 0.4f, 0.4f, 0.4f, c);
    }
}

/* ---- how a neighbour does it (bigo_cozy_folk.c): up, tipped over, on one side, turned; and what is over his head ----------------------------------------------- */
static int g_shut;      /* his eyes */
static void posture(const SnugMinds *m, int i) {
    const int how = bigo_cozy_shows(m, i); const float left = (float)(m->of[i].gest_till - m->ms) * 0.001f, beat = sinf(4.6f * (g_t + 0.06f * (float)i)); g_shut = how == SNUG_G_NAPS;
    switch (how) {
    case SNUG_G_WAVE: glRotatef(9.7f * sinf(11.0f * g_t), 0, 0, 1); break;
    case SNUG_G_JUMP: { float k = left / 0.52f; glTranslatef(0, 2.3f * sinf(3.14159f * (k > 1.0f ? 1.0f : k < 0 ? 0 : k)), 0); break; }
    case SNUG_G_NOD: glRotatef(7.4f * sinf(8.0f * g_t), 1, 0, 0); break;
    case SNUG_G_SPINS: glTranslatef(0, 0.5f, 0); break;
    case SNUG_G_NO: glRotatef(15.0f * sinf(13.0f * g_t), 0, 1, 0); break;
    case SNUG_G_NAPS: glTranslatef(0, -0.25f, 0); glRotatef(13.0f + 1.7f * sinf(1.6f * g_t), 1, 0, 0); break;
    case SNUG_G_DANCES: glTranslatef(0, 0.9f * fabsf(beat), 0); glRotatef(24.0f * sinf(2.3f * g_t), 0, 1, 0); glRotatef(9.7f * beat, 0, 0, 1); break;
    case SNUG_G_BUSY: glRotatef(9.0f + 4.6f * sinf(7.0f * g_t), 1, 0, 0); break;
    case SNUG_G_LEANS: glRotatef(14.0f, 1, 0, 0); break;
    default: break;
    }
}
static void thought(int k, int i) {      /* facing you, about two units wide */
    const Rgb ink = C(58, 50, 60), paper = C(255, 252, 242), gold = C(255, 190, 85), red = C(240, 92, 110), pale = C(214, 224, 255), note_ = C(255, 214, 120); const float lit[3] = { g_lit[0], g_lit[1], g_lit[2] }; g_lit[0] = g_lit[1] = g_lit[2] = 1.0f;
    if (k >= SNUG_O_GOOD) { glPushMatrix(); glRotatef(50.0f * g_t, 0, 1, 0); glScalef(0.95f, 0.95f, 0.95f); item(k - SNUG_O_GOOD); glPopMatrix(); }
    else switch (k) {
    case SNUG_O_DOTS: fb(0, 0.5f, 0, 1.12f, 0.6f, 0.08f, paper); fb(0, -0.28f, 0, 0.2f, 0.22f, 0.08f, paper); for (int n = 0; n < 3; n++) fb(0.6f * (float)n - 0.6f, (int)(g_t * 3.8f) % 3 == n ? 0.66f : 0.5f, 0.12f, 0.16f, 0.16f, 0.05f, ink); break;
    case SNUG_O_NOTE: for (int n = 0; n < 2; n++) { float x = n ? 0.7f : -0.55f, y = 0.5f * (float)n + 0.25f * sinf(4.0f * g_t + 2.0f * (float)n); fb(x, y, 0, 0.26f, 0.2f, 0.14f, note_); fb(x + 0.2f, y + 0.6f, 0, 0.07f, 0.6f, 0.1f, note_); fb(x + 0.4f, y + 1.1f, 0, 0.24f, 0.1f, 0.1f, note_); } break;
    case SNUG_O_HEART: fb(-0.42f, 0.7f, 0, 0.44f, 0.4f, 0.2f, red); fb(0.42f, 0.7f, 0, 0.44f, 0.4f, 0.2f, red); fb(0, 0.24f, 0, 0.6f, 0.36f, 0.2f, red); fb(0, -0.26f, 0, 0.26f, 0.3f, 0.2f, red); break;
    case SNUG_O_WOW: fb(0, 0.9f, 0, 0.2f, 0.62f, 0.16f, gold); fb(0, -0.1f, 0, 0.2f, 0.18f, 0.16f, gold); break;
    case SNUG_O_WHAT: fb(0, 1.4f, 0, 0.5f, 0.16f, 0.14f, paper); fb(0.42f, 1.06f, 0, 0.16f, 0.34f, 0.14f, paper); fb(0.16f, 0.66f, 0, 0.32f, 0.16f, 0.14f, paper); fb(0, 0.4f, 0, 0.16f, 0.24f, 0.14f, paper); fb(0, -0.14f, 0, 0.18f, 0.18f, 0.14f, paper); break;
    default: for (int n = 0; n < 3; n++) { float s = 0.22f + 0.1f * (float)n, y = 0.85f * (float)n, x = 0.5f * (float)n; fb(x, y + 2.0f * s, 0, s, 0.06f, 0.1f, pale); fb(x, y + s, 0, 0.4f * s, 0.8f * s, 0.1f, pale); fb(x, y, 0, s, 0.06f, 0.1f, pale); } break;
    }
    g_lit[0] = lit[0]; g_lit[1] = lit[1]; g_lit[2] = lit[2]; (void)i;
}

/* ---- the neighbours: his feet at the origin, looking at +z ------------------------------------------------------------------------------------------------- */
static void eyes(float y, float z, float o, float s, int i, unsigned now) {      /* and he blinks */
    int shut = g_shut || ((now + (unsigned)i * 1777u) & 4095u) < 130u;
    for (int e = -1; e <= 1; e += 2) { float x = o * (float)e; fb(x, y, z, s, shut ? 0.2f * s : s, 0.05f, C(34, 28, 34)); if (!shut) fb(x + 0.3f * s, y + 0.35f * s, z + 0.05f, 0.3f * s, 0.3f * s, 0.03f, C(255, 255, 250)); }
}
static void feet(float sw, float o, float w, float h, float d, Rgb c) { fb(-o, h, 0.8f * sw, w, h, d, c); fb(o, h, -0.8f * sw, w, h, d, c); }
static void neighbour(const BigoCozy *c, int i, int fishing, float down, unsigned now) {      /* down: the water, under his feet */
    const float b = 0.06f * sinf(2.1f * g_t + (float)i), sw = fminf(1.0f, 14.0f * c->folk[i].v) * sinf(1.7f * c->folk[i].step), hop = i == 1 ? fabsf(1.1f * sw) : fabsf(0.18f * sw);
    const int talks = c->speaker == 1 + i && now < c->words_until && now - c->words_ms < 60u * (unsigned)strlen(c->words); const float nod = talks ? 0.07f * sinf(g_t * 13.0f) : 0.0f, y = b + nod;
    glPushMatrix(); posture(&c->minds, i); glTranslatef(0, hop, 0); if (i != 1) glRotatef(5.7f * sw, 0, 0, 1);
    switch (i) {
    case 0: { const Rgb sk = C(146, 168, 104), sh = C(122, 92, 58);      /* Barnaby: a shell like a hill, spectacles, a straw hat */
        feet(sw, 0.95f, 0.42f, 0.45f, 0.5f, shade(sk, 0.86f)); fb(0, 1.7f, -0.2f, 1.55f, 0.95f, 1.75f, sh); fb(0, 2.85f + b, -0.25f, 1.15f, 0.35f, 1.3f, shade(sh, 1.1f)); fb(0, 1.0f, -0.1f, 1.65f, 0.18f, 1.85f, C(214, 190, 130)); for (int k = 0; k < 3; k++) fb(0, 3.22f + b, -1.0f + 0.75f * (float)k, 0.8f, 0.08f, 0.24f, C(92, 66, 42));
        fb(0, 2.5f, 1.75f, 0.42f, 0.8f, 0.42f, sk); fb(0, 3.5f + y, 2.0f, 0.68f, 0.6f, 0.72f, shade(sk, 1.05f)); for (int e = -1; e <= 1; e += 2) fb(0.34f * (float)e, 3.62f + y, 2.7f, 0.27f, 0.27f, 0.03f, C(236, 232, 214)); eyes(3.62f + y, 2.78f, 0.34f, 0.13f, i, now);
        fb(0, 4.16f + y, 1.95f, 1.15f, 0.08f, 1.15f, C(232, 206, 130)); fb(0, 4.42f + y, 1.95f, 0.62f, 0.24f, 0.62f, C(232, 206, 130)); fb(0, 4.28f + y, 1.95f, 0.66f, 0.08f, 0.66f, C(190, 70, 58));
        if (fishing) { stick(1.2f, 2.4f, 1.6f, 1.2f, 6.2f, 8.6f, 0.09f, C(128, 88, 52)); stick(1.2f, 6.2f, 8.6f, 1.2f, down, 11.0f, 0.035f, C(240, 240, 240)); fb(1.2f, down + 0.2f, 11.0f, 0.3f, 0.26f, 0.3f, C(226, 60, 52)); }
        break; }
    case 1: { const Rgb q = C(240, 226, 208), dress = C(104, 158, 96);      /* Clover: ears, an apron */
        feet(0.4f * sw, 0.5f, 0.34f, 0.22f, 0.62f, q); fb(0, 1.55f, 0, 0.86f, 1.15f, 0.74f, dress); fb(0, 1.4f, 0.74f, 0.62f, 0.8f, 0.06f, C(250, 244, 232)); fb(0, 1.1f, -0.86f, 0.3f, 0.3f, 0.3f, C(255, 255, 252));
        fb(-0.98f, 1.9f, 0.25f, 0.2f, 0.6f, 0.24f, q); fb(0.98f, 1.9f, 0.25f, 0.2f, 0.6f, 0.24f, q); fb(0, 3.4f + y, 0.1f, 0.86f, 0.76f, 0.78f, q); eyes(3.55f + y, 0.92f, 0.42f, 0.14f, i, now); fb(0, 3.2f + y, 0.94f, 0.16f, 0.12f, 0.06f, C(236, 140, 150));
        for (int e = -1; e <= 1; e += 2) { float s = (float)e; fb(s * 0.4f, 5.0f + 2.0f * y, e < 0 ? 0 : 0.12f, 0.2f, 0.95f, 0.13f, q); fb(s * 0.4f, 5.0f + 2.0f * y, e < 0 ? 0.13f : 0.25f, 0.1f, 0.75f, 0.03f, C(244, 176, 178)); fb(s * 0.62f, 3.14f + y, 0.84f, 0.16f, 0.1f, 0.06f, C(248, 184, 182)); }
        fb(0, 4.24f + y, 0, 0.3f, 0.16f, 0.3f, C(240, 196, 70)); break; }
    case 2: { const Rgb q = C(62, 78, 112), w = C(248, 246, 238), beak = C(244, 164, 60), red = C(214, 74, 66);      /* Pebble: small, a scarf, always wet */
        feet(sw, 0.42f, 0.36f, 0.14f, 0.56f, beak); fb(0, 1.4f, 0, 0.88f, 1.2f, 0.72f, q); fb(0, 1.25f, 0.66f, 0.66f, 0.95f, 0.14f, w); fb(0, 3.05f + y, 0.05f, 0.8f, 0.66f, 0.74f, q); fb(0, 2.95f + y, 0.7f, 0.6f, 0.44f, 0.14f, w); eyes(3.12f + y, 0.88f, 0.34f, 0.13f, i, now); fb(0, 2.84f + y, 1.0f, 0.24f, 0.12f, 0.3f, beak);
        fb(0, 2.42f, 0.05f, 0.92f, 0.2f, 0.82f, red); fb(0.42f, 1.95f, 0.82f, 0.2f, 0.5f, 0.08f, red); fb(-1.0f, 1.5f, 0.6f * sw, 0.14f, 0.72f, 0.36f, q); fb(1.0f, 1.5f, -0.6f * sw, 0.14f, 0.72f, 0.36f, q); break; }
    case 3: { const Rgb q = C(140, 96, 64), ap = C(236, 168, 150), hat = C(252, 250, 244);      /* Mabel: broad, an apron, a chef's hat */
        feet(sw, 0.78f, 0.52f, 0.5f, 0.56f, q); fb(0, 2.3f, 0, 1.5f, 1.5f, 1.15f, q); fb(0, 2.1f, 1.14f, 1.1f, 1.15f, 0.08f, ap); fb(0, 1.9f, 1.24f, 0.42f, 0.3f, 0.05f, shade(ap, 0.86f)); fb(-1.72f, 2.5f, 0.3f + 0.5f * sw, 0.36f, 0.95f, 0.42f, q); fb(1.72f, 2.5f, 0.3f - 0.5f * sw, 0.36f, 0.95f, 0.42f, q);
        fb(0, 4.65f + y, 0.15f, 1.12f, 0.92f, 0.95f, q); fb(0, 4.36f + y, 1.14f, 0.5f, 0.36f, 0.2f, C(214, 176, 136)); fb(0, 4.52f + y, 1.36f, 0.18f, 0.13f, 0.05f, C(40, 28, 26)); eyes(4.84f + y, 1.14f, 0.5f, 0.14f, i, now); fb(-0.95f, 5.5f + y, 0.1f, 0.32f, 0.32f, 0.2f, q); fb(0.95f, 5.5f + y, 0.1f, 0.32f, 0.32f, 0.2f, q);
        fb(0, 5.72f + y, 0.1f, 0.62f, 0.24f, 0.62f, hat); fb(0, 6.2f + y, 0.1f, 0.82f, 0.36f, 0.82f, hat); break; }
    default: { const Rgb q = C(226, 122, 52), w = C(252, 240, 224); const float tail = sinf(3.0f * g_t);      /* Fidget: a tail, goggles, a tool belt */
        feet(sw, 0.44f, 0.28f, 0.52f, 0.36f, C(72, 46, 40)); fb(0, 1.95f, 0, 0.74f, 0.95f, 0.58f, q); fb(0, 2.05f, 0.56f, 0.42f, 0.72f, 0.06f, w); fb(0, 1.2f, 0, 0.8f, 0.16f, 0.64f, C(96, 66, 44)); fb(0.6f, 1.0f, 0.3f, 0.12f, 0.4f, 0.12f, C(170, 174, 180));
        fb(0.4f * tail, 1.6f, -1.35f, 0.34f, 0.34f, 0.95f, q); fb(0.6f * tail, 1.9f, -2.35f, 0.26f, 0.28f, 0.4f, w); fb(-0.94f, 2.1f, 0.2f + 0.5f * sw, 0.18f, 0.7f, 0.24f, q); fb(0.94f, 2.1f, 0.2f - 0.5f * sw, 0.18f, 0.7f, 0.24f, q);
        fb(0, 3.6f + y, 0.1f, 0.84f, 0.7f, 0.72f, q); fb(0, 3.32f + y, 1.0f, 0.36f, 0.26f, 0.4f, w); fb(0, 3.46f + y, 1.44f, 0.13f, 0.11f, 0.05f, C(40, 28, 26)); eyes(3.72f + y, 0.88f, 0.42f, 0.13f, i, now); fb(-0.56f, 4.55f + y, 0, 0.24f, 0.4f, 0.14f, q); fb(0.56f, 4.55f + y, 0, 0.24f, 0.4f, 0.14f, q);
        fb(0, 4.12f + y, 0.5f, 0.88f, 0.18f, 0.4f, C(90, 62, 42)); fb(-0.36f, 4.16f + y, 0.92f, 0.26f, 0.22f, 0.08f, C(140, 206, 220)); fb(0.36f, 4.16f + y, 0.92f, 0.26f, 0.22f, 0.08f, C(140, 206, 220)); }
    }
    glPopMatrix(); g_shut = 0;
}

/* ---- the village. Everything here is in the haven's own frame: x is its u, z its v, y 0 the ground round the fire ------------------------------------------------- */
static const BigoCity *g_c; static const BigoIsle *g_q; static float g_y0;
static float gnd(float u, float v) { float x, z; bigo_isle_at(g_q, u, v, &x, &z); return bigo_isle_land(g_c, x, z) - g_y0; }
static const Rgb CLOTHS[6] = { { 226, 92, 74 }, { 250, 200, 80 }, { 96, 160, 150 }, { 222, 130, 160 }, { 110, 150, 210 }, { 250, 240, 214 } };
static void fire(float x, float y, float z, float s) {
    const float lit[3] = { g_lit[0], g_lit[1], g_lit[2] }; g_lit[0] = g_lit[1] = g_lit[2] = 1.0f;
    for (int k = 0; k < 5; k++) { float t = g_t * 1.7f + (float)k * 0.37f; t -= floorf(t); float w = s * 0.42f * (1.0f - t) + 0.05f; fb(x + 0.3f * s * sinf((float)k * 2.4f + g_t), y + s * (0.2f + 1.5f * t), z + 0.3f * s * cosf((float)k * 2.4f), w, w * 1.3f, w, mixc(C(255, 224, 120), C(236, 84, 40), t)); }
    g_lit[0] = lit[0]; g_lit[1] = lit[1]; g_lit[2] = lit[2];
}
static void string_(float u0, float v0, float h0, float u1, float v1, float h1, int n, int lamps) {
    float px = u0, py = h0, pz = v0;
    for (int k = 0; k < n; k++) {
        float t = (float)(k + 1) / (float)n, x = u0 + t * (u1 - u0), z = v0 + t * (v1 - v0), w = h0 + t * (h1 - h0) + 7.0f * t * (t - 1.0f) - 0.12f * sinf(g_t + 4.0f * t);
        stick(px, py, pz, x, w, z, 0.05f, C(70, 58, 50));
        if (k < n - 1 && lamps) { const float was[3] = { g_lit[0], g_lit[1], g_lit[2] }; for (int j = 0; j < 3; j++) g_lit[j] += (1.0f - g_lit[j]) * g_lamp; fb(x, w - 0.7f, z, 0.42f, 0.55f, 0.42f, mixc(CLOTHS[k & 3], C(255, 232, 160), 0.6f * g_lamp)); for (int j = 0; j < 3; j++) g_lit[j] = was[j]; }
        if (k < n - 1 && !lamps) { in(x, w - 0.75f, z, atan2f(u1 - u0, v1 - v0) * 57.29578f, 1.0f); fb(0, 0.2f, 0, 0.05f, 0.5f, 0.55f, CLOTHS[(k * 5 + 1) % 6]); fb(0, -0.5f, 0, 0.05f, 0.24f, 0.26f, CLOTHS[(k * 5 + 1) % 6]); out(); }
        px = x; py = w; pz = z;
    }
}
static void string_glows(float u0, float v0, float h0, float u1, float v1, float h1, int n) {
    for (int k = 0; k < n - 1; k++) { float t = (float)(k + 1) / (float)n; glow(u0 + t * (u1 - u0), h0 + t * (h1 - h0) + 7.0f * t * (t - 1.0f) - 0.12f * sinf(g_t + 4.0f * t) - 0.7f, v0 + t * (v1 - v0), 3.2f, C(255, 214, 130), 0.34f * g_lamp); }
}
static void flowers(float u, float v, int k) {
    in(u, gnd(u, v), v, 40.0f * (float)k, 1.0f); fb(0, 0.6f, 0, 0.7f, 0.6f, 0.7f, C(196, 112, 78)); fb(0, 1.2f, 0, 0.8f, 0.12f, 0.8f, C(214, 132, 92));
    for (int n = 0; n < 5; n++) { float a = 1.2566f * (float)n, o = n ? 0.5f : 0, h = 2.0f + 0.3f * (float)((n + k) & 3); fb(o * cosf(a), 0.5f * (1.2f + h), o * sinf(a), 0.05f, 0.5f * (h - 1.2f), 0.05f, C(92, 146, 62)); fb(o * cosf(a), h, o * sinf(a), 0.26f, 0.2f, 0.26f, CLOTHS[(k + n) % 6]); }
    out();
}
static void mill(void) {
    const float u = 38.0f, v = 40.0f, y = gnd(u, v), a = 0.7f * g_t; in(u, y, v, 0, 1);
    for (int k = 0; k < 5; k++) { float w = 4.4f - 0.5f * (float)k; fb(0, 2.2f + 4.4f * (float)k, 0, w, 2.25f, w, k & 1 ? C(236, 226, 206) : C(244, 236, 220)); }
    fb(0, 22.9f, 0, 3.0f, 1.1f, 3.0f, C(178, 78, 64)); fb(0, 24.6f, 0, 1.9f, 0.8f, 1.9f, C(178, 78, 64)); fb(0, 1.9f, -4.45f, 1.0f, 1.9f, 0.1f, C(128, 88, 60)); fb(0, 12.5f, -3.5f, 0.7f, 0.7f, 0.1f, mixc(C(96, 118, 130), C(255, 220, 130), g_lamp));
    glPushMatrix(); glTranslatef(0, 19.5f, -4.4f); glRotatef(a * 57.29578f, 0, 0, 1); for (int k = 0; k < 4; k++) { glRotatef(90, 0, 0, 1); fb(5.5f, 0, 0, 5.5f, 0.16f, 0.16f, C(118, 84, 58)); for (int n = 0; n < 3; n++) fb(5.4f + 2.9f * (float)n, -0.95f, 0, 1.2f, 0.8f, 0.05f, C(250, 244, 230)); } glPopMatrix(); out();
}
static void pond(void) {
    const float u = -41.0f, v = -14.0f, y = gnd(u, v) + 0.15f;
    for (int k = 0; k < 12; k++) { float a = 0.5236f * (float)k, x = u + 7.0f * cosf(a), z = v + 7.0f * sinf(a); in(x, gnd(x, z), z, 63.0f * (float)k, 1); fb(0, 0.3f, 0, 1.3f, 0.4f + 0.1f * (float)(k & 3), 1.0f, C(164, 160, 150)); out(); }
    for (int k = 0; k < 3; k++) { in(u, y + 0.12f + 0.01f * (float)k, v, 60.0f * (float)k, 1); fb(0, 0, 0, 6.2f, 0.1f, 3.4f, C(86, 166, 186)); out(); }
    for (int k = 0; k < 5; k++) { float a = 1.3f * (float)k + 0.05f * g_t, d = 1.6f + 0.7f * (float)k; in(u + d * cosf(a), y + 0.30f, v + d * sinf(a), 50.0f * (float)k, 1); fb(0, 0, 0, 0.8f, 0.05f, 0.7f, C(96, 164, 86)); if (!(k & 1)) fb(0, 0.3f, 0, 0.3f, 0.26f, 0.3f, C(250, 190, 210)); out(); }
}
static void balloon(void) {
    const float u = -46.0f, v = 44.0f, y = gnd(u, v), sw = 1.4f * sinf(0.5f * g_t), h = 27.0f + 0.8f * sinf(0.7f * g_t); static const float W[5] = { 3.4f, 5.6f, 6.4f, 5.6f, 3.4f };
    stick(u, y, v, u + sw, y + h - 12.0f, v, 0.08f, C(90, 70, 54)); in(u + sw, y + h, v, 0, 1); for (int k = 0; k < 5; k++) fb(0, 2.5f * (float)k - 4.0f, 0, W[k], 1.26f, W[k], k & 1 ? C(252, 226, 170) : C(236, 104, 92));
    fb(0, -11.4f, 0, 1.5f, 1.0f, 1.5f, C(168, 122, 78)); for (int k = 0; k < 4; k++) fb(k & 1 ? 1.4f : -1.4f, -7.8f, k < 2 ? 1.4f : -1.4f, 0.05f, 2.7f, 0.05f, C(90, 70, 54)); out();
}
static void bench(void) {      /* Fidget's: a table with a vice, tools on a board, the day's shavings; an anvil beside it */
    const Rgb w = C(168, 122, 80), d = C(120, 84, 56), iron = C(116, 122, 132); in(27.0f, 0, -15.0f, atan2f(-27.0f, 15.0f) * 57.29578f, 1);
    fb(0, 2.5f, 0, 2.9f, 0.18f, 1.3f, w); for (int k = 0; k < 4; k++) fb(k & 1 ? 2.6f : -2.6f, 1.2f, k & 2 ? 1.0f : -1.0f, 0.2f, 1.2f, 0.2f, d); fb(0, 0.8f, 0, 2.6f, 0.1f, 1.0f, d); fb(0, 4.2f, -1.25f, 2.9f, 1.5f, 0.1f, shade(w, 0.9f)); fb(0, 5.8f, -1.0f, 3.1f, 0.12f, 0.6f, C(178, 78, 64));
    fb(-1.9f, 4.3f, -1.1f, 0.08f, 0.8f, 0.06f, d); fb(-1.9f, 5.0f, -1.08f, 0.42f, 0.18f, 0.12f, iron); fb(-0.6f, 4.3f, -1.1f, 0.7f, 0.3f, 0.04f, iron); fb(0.25f, 4.3f, -1.08f, 0.2f, 0.24f, 0.08f, d); fb(1.4f, 4.5f, -1.1f, 0.06f, 0.6f, 0.06f, iron); fb(1.9f, 4.4f, -1.1f, 0.07f, 0.7f, 0.05f, d);
    fb(2.2f, 3.0f, 0.9f, 0.4f, 0.34f, 0.4f, iron); fb(2.2f, 3.0f, 1.5f, 0.06f, 0.06f, 0.34f, C(180, 186, 196)); in(-1.4f, 2.7f, 0.2f, 24, 0.8f); item(33); out(); in(0.4f, 2.7f, 0.4f, -30, 0.7f); item(59); out();
    fb(4.6f, 0.7f, 0.4f, 0.55f, 0.7f, 0.55f, d); fb(4.6f, 1.62f, 0.4f, 0.5f, 0.24f, 0.9f, iron); fb(4.6f, 1.72f, 1.5f, 0.24f, 0.13f, 0.34f, iron); out();
}
static void pot(void) {      /* in the hall: over a little fire, on a chain from three poles */
    in(12.0f, 0.3f, 31.0f, 0, 1); for (int k = 0; k < 3; k++) { float a = 2.0944f * (float)k + 0.5f; stick(2.0f * cosf(a), 0, 2.0f * sinf(a), 0, 5.4f, 0, 0.1f, C(96, 72, 54)); } fb(0, 4.2f, 0, 0.05f, 1.1f, 0.05f, C(60, 60, 66));
    fb(0, 2.1f, 0, 1.15f, 0.75f, 1.15f, C(58, 60, 68)); fb(0, 1.4f, 0, 0.85f, 0.2f, 0.85f, C(48, 50, 58)); fb(0, 2.95f, 0, 1.28f, 0.12f, 1.28f, C(78, 82, 92)); fb(0, 3.04f, 0, 1.0f, 0.06f, 1.0f, C(206, 132, 74)); for (int k = 0; k < 3; k++) { float a = g_t * 0.6f + 2.1f * (float)k; fb(0.5f * cosf(a), 3.12f, 0.5f * sinf(a), 0.2f, 0.08f, 0.2f, k == 1 ? C(236, 200, 120) : C(110, 160, 80)); }
    for (int k = 0; k < 7; k++) { float a = 0.8976f * (float)k; fb(1.35f * cosf(a), 0.18f, 1.35f * sinf(a), 0.32f, 0.26f, 0.32f, C(140, 136, 130)); } fire(0, 0, 0, 0.75f);
    for (int k = 0; k < 4; k++) { float t = g_t * 0.35f + 0.25f * (float)k; t -= floorf(t); g_al = 0.32f * (1.0f - t); float w = 0.25f + 0.5f * t; fb(0.3f * sinf(3.0f * t + (float)k), 3.4f + 3.0f * t, 0.2f * cosf(2.0f * t), w, w, w, C(250, 250, 250)); } g_al = 1.0f; out();
}
static void pile(const BigoCozy *c) {      /* the makings of what comes next, and a sign that says of what */
    in(-14.0f, 0, -15.0f, atan2f(14.0f, 15.0f) * 57.29578f, 1);
    fb(0, 1.6f, -1.3f, 0.14f, 1.6f, 0.14f, C(120, 84, 56)); fb(0, 3.4f, -1.2f, 1.7f, 0.8f, 0.1f, C(206, 176, 128)); fb(0, 3.4f, -1.08f, 1.4f, 0.56f, 0.03f, C(250, 244, 230)); fb(-0.3f, 3.45f, -1.04f, 0.7f, 0.06f, 0.02f, C(110, 130, 170)); fb(0.1f, 3.2f, -1.04f, 0.9f, 0.05f, 0.02f, C(110, 130, 170)); fb(0.7f, 3.55f, -1.04f, 0.26f, 0.2f, 0.02f, C(226, 92, 74));
    if (c->built < SNUG_PROJECTS) { int all = 0, got = 0; for (int k = 0; k < 3; k++) { all += snug_project_needs(c->built, 2 * k + 1); got += c->put[k]; }
        int n = c->raising ? 12 : all ? (12 * got + all - 1) / all : 0; for (int k = 0; k < n; k++) fb(k & 1 ? 0.75f : -0.75f, 0.18f + 0.34f * (float)(k / 4), (k & 2) ? 0.75f : 0.05f, 0.7f, 0.15f, 0.32f, k % 3 ? C(192, 142, 92) : C(214, 164, 112));
        if (c->raising) { fb(0, 1.35f, 0.4f, 1.7f, 0.1f, 0.95f, C(120, 150, 190)); fb(0, 0.8f, 1.32f, 1.7f, 0.6f, 0.06f, C(120, 150, 190)); } if (!n) fb(0, 0.08f, 0.4f, 1.6f, 0.08f, 0.8f, C(150, 112, 78)); }
    out();
}
static void garden(const BigoCozy *c) {
    const Rgb post = C(236, 226, 206), rail = C(246, 238, 220);
    for (int k = 0; k < 9; k++) { float u = -14.5f + 4.0f * (float)k; in(u, gnd(u, -43), -43, 0, 1); fb(0, 1.0f, 0, 0.24f, 1.1f, 0.24f, post); if (k < 8) { fb(2.0f, 1.5f, 0, 2.0f, 0.16f, 0.1f, rail); fb(2.0f, 0.8f, 0, 2.0f, 0.16f, 0.1f, rail); } out(); }
    for (int e = 0; e < 2; e++) for (int k = 0; k < 5; k++) { float u = e ? 17.5f : -14.5f, v = -43.0f + 4.0f * (float)k; in(u, gnd(u, v), v, 0, 1); fb(0, 1.0f, 0, 0.24f, 1.1f, 0.24f, post); if (k < 4) { fb(0, 1.5f, 2.0f, 0.1f, 0.16f, 2.0f, rail); fb(0, 0.8f, 2.0f, 0.1f, 0.16f, 2.0f, rail); } out(); }
    for (int i = 0; i < SNUG_BEDS; i++) {
        const float u = -7.5f + 6.0f * (float)(i & 3), v = i < 4 ? -30.0f : -37.5f; const int k = c->bed[i].crop, need = k ? snug_crop_nights(k - 1) : 1, age = c->bed[i].nights, ripe = k && age >= need; const float g = k ? fminf(1.0f, 0.25f + 0.75f * (float)age / (float)need) : 0;
        in(u, gnd(u, v), v, 0, 1); fb(0, 0.18f, 0, 2.4f, 0.3f, 2.8f, C(150, 112, 78)); fb(0, 0.36f, 0, 2.1f, 0.2f, 2.5f, c->bed[i].wet ? C(74, 50, 38) : C(116, 82, 58));
        const int what = k ? snug_crop_good(k - 1) : -1; const Rgb leaf = C(82, 146, 68);
        if (!k) for (int n = 0; n < 3; n++) fb(0, 0.58f, -1.5f + 1.5f * (float)n, 1.7f, 0.06f, 0.2f, C(98, 68, 48));
        else if (what == 29) { fb(0, 0.8f, 0, 1.7f * g, 0.16f, 1.9f * g, leaf); if (ripe) { in(0.3f, 0.7f, 0.2f, 0, 1.3f); item(29); out(); } else if (age) fb(0.3f, 0.95f, 0.2f, 0.4f, 0.32f, 0.4f, C(176, 190, 70)); }
        else if (what == 28) for (int n = 0; n < 3; n++) { float px = 1.2f * (float)n - 1.2f, h = g * (2.6f + 0.4f * (float)(n & 1)); fb(px, 0.4f + h, 0, 0.09f, h, 0.09f, leaf); fb(px, 0.5f + h, 0, 0.5f, 0.06f, 0.2f, leaf); if (g > 0.6f) { fb(px, 0.7f + 2.0f * h, 0.12f, 0.62f, 0.62f, 0.1f, ripe ? C(250, 200, 50) : C(180, 190, 80)); if (ripe) fb(px, 0.7f + 2.0f * h, 0.22f, 0.32f, 0.32f, 0.1f, C(104, 66, 40)); } }
        else for (int n = 0; n < 4; n++) { float px = n & 1 ? 0.9f : -0.9f, pz = n < 2 ? -1.2f : 1.2f; fb(px, 0.8f, pz, 0.8f * g, 0.4f * g, 0.8f * g, leaf); if (ripe) { const Rgb red = C(226, 52, 62); fb(px + 0.5f, 0.8f, pz + 0.6f, 0.22f, 0.26f, 0.22f, red); fb(px - 0.5f, 0.9f, pz + 0.5f, 0.22f, 0.26f, 0.22f, red); fb(px, 1.0f, pz - 0.6f, 0.22f, 0.26f, 0.22f, red); } }
        out();
    }
}
static void village(const BigoCozy *c, unsigned now) {
    float ox, oz, ux, uz; const BigoIsle *q = &c->home; g_q = q; g_y0 = q->pad[0].y; bigo_isle_at(q, 0, 0, &ox, &oz); bigo_isle_at(q, 1, 0, &ux, &uz);
    const float turn = atan2f(-(uz - oz), ux - ox) * 57.29578f; const int b = c->built;
    glPushMatrix(); glTranslatef(ox, g_y0, oz); glRotatef(turn, 0, 1, 0); face_begin();
    /* a cushion by the fire that is yours, stones round it, and a pennant on the mast */
    in(-5.0f, 0, -4.6f, 45, 1); fb(0, 0.3f, 0, 1.5f, 0.3f, 1.5f, C(200, 96, 88)); fb(0, 0.5f, 0, 1.2f, 0.16f, 1.2f, C(232, 170, 120)); out();
    for (int k = 0; k < 6; k++) { float w = 0.8f * sinf(3.4f * g_t - 0.8f * (float)k); fb(18.0f + w * 0.3f * (float)(k + 1), 31.0f, -18.0f + 1.2f + 1.6f * (float)k, 0.07f, 2.6f - 0.42f * (float)k, 0.82f, k & 1 ? C(250, 240, 214) : C(248, 190, 80)); }
    for (int k = 0; k < 10; k++) { float a = 0.6283f * (float)k; in(3.3f * cosf(a), 0, 3.3f * sinf(a), 47.0f * (float)k, 1); fb(0, 0.3f, 0, 0.75f, 0.55f, 0.6f, k & 1 ? C(126, 122, 118) : C(150, 146, 140)); out(); }
    if (c->minds.fad) { in(9.0f, 0, -10.0f, 20, 1); fb(0, 1.0f, 0, 1.5f, 1.0f, 1.4f, C(132, 94, 62)); fb(0, 2.04f, 0, 1.4f, 0.08f, 1.3f, C(214, 176, 124)); glTranslatef(0, 2.2f, 0); glRotatef(20.0f * g_t, 0, 1, 0); glScalef(2.0f, 2.0f, 2.0f); item(c->minds.fad - 1); out(); }      /* what the whole village is mad about just now, on a stump where everybody can see it */
    fire(0.7f, 0, 0.5f, 1.4f + 0.9f * g_lamp); fire(-0.8f, 0, -0.4f, 1.1f + 0.7f * g_lamp);
    bench(); pot(); pile(c); garden(c);
    /* your bed, in the hut by the pond */
    in(-46.6f, 0.3f, 18.0f, 0, 1); fb(0, 0.5f, 0, 1.6f, 0.4f, 3.0f, C(150, 108, 70)); fb(0, 1.0f, 0, 1.5f, 0.2f, 2.9f, C(248, 244, 232)); fb(0, 1.14f, 0.7f, 1.62f, 0.16f, 2.3f, C(96, 126, 172)); fb(0, 1.2f, -0.9f, 1.62f, 0.14f, 0.3f, C(250, 206, 110)); fb(0, 1.36f, -2.2f, 1.0f, 0.24f, 0.6f, C(255, 252, 246)); out();
    if (b >= 1) { string_(-6.4f, 25.7f, 11.6f, -36.0f, 20.0f, 10.4f, 9, 1); string_(6.4f, 25.7f, 11.6f, 18.0f, -18.0f, 15.0f, 11, 1); }
    if (b >= 2) { static const float P[8][2] = { { -34.5f, 13 }, { -34.5f, 24 }, { 34.5f, 11.5f }, { 34.5f, 23 }, { -30, -33 }, { -18, -33 }, { 21, -32 }, { 33, -32 } }; for (int k = 0; k < 8; k++) flowers(P[k][0], P[k][1], k); }
    if (b >= 3) { string_(18.4f, 25.7f, 11.6f, 36.0f, 10.0f, 10.4f, 8, 0); string_(-18.4f, 25.7f, 11.6f, -18.0f, -35.0f, 10.4f, 14, 0); }
    if (b >= 4) mill(); if (b >= 5) pond(); if (b >= 6) balloon();
    /* light, last: it goes over things */
    glow(0, 3.0f, 0, 9.0f + 0.8f * sinf(7.0f * g_t), C(255, 176, 90), 0.10f + 0.42f * g_lamp); glow(12.0f, 2.6f, 31.0f, 5.0f, C(255, 176, 90), 0.08f + 0.30f * g_lamp);
    if (g_lamp > 0.05f) {
        static const float H[5][3] = { { -43, 6, 18 }, { 43, 6, 17 }, { -24, 6, -41 }, { 27, 6, -40 }, { 0, 8, 36 } }; for (int k = 0; k < 5; k++) glow(H[k][0], H[k][1], H[k][2], k == 4 ? 8.0f : 6.0f, C(255, 204, 120), 0.42f * g_lamp);
        if (b >= 1) { string_glows(-6.4f, 25.7f, 11.6f, -36.0f, 20.0f, 10.4f, 9); string_glows(6.4f, 25.7f, 11.6f, 18.0f, -18.0f, 15.0f, 11); }
        for (int i = 0; i < 26; i++) {      /* fireflies */
            unsigned h = (unsigned)i * 2654435761u; h ^= h >> 13; float a = 0.0062832f * (float)(h & 1023u), d = 16.0f + 0.05f * (float)(h >> 10 & 1023u), t = g_t + (float)i, x = d * cosf(a) + 3.0f * sinf(0.41f * t), z = d * sinf(a) + 3.0f * cosf(0.33f * t), on = sinf(1.3f * t + 2.0f * (float)i);
            if (on > 0) glow(x, gnd(x, z) + 3.4f + sinf(0.7f * t), z, 0.55f, C(236, 255, 140), 0.9f * on * g_lamp);
        }
    }
    glPopMatrix(); (void)now;
    /* the order board, by the jetty: a sheet for each */
    {   float x, y, z; bigo_cozy_spot(q, SNUG_SPOT_ORDERS, &x, &y, &z); y = bigo_isle_land(g_c, x, z); in(x, y, z, q->jway > 0 ? 0 : 180, 1); const Rgb w = C(128, 92, 62);
        fb(-2.0f, 2.2f, 0, 0.2f, 2.4f, 0.2f, w); fb(2.0f, 2.2f, 0, 0.2f, 2.4f, 0.2f, w); fb(0, 3.2f, 0, 2.3f, 1.3f, 0.12f, C(176, 134, 92)); fb(0, 4.8f, 0.1f, 2.6f, 0.14f, 0.5f, C(178, 78, 64));
        for (int k = 0; k < SNUG_ORDERS; k++) if (c->order[k].n > 0) { float px = -1.4f + 1.4f * (float)k; fb(px, 3.2f, 0.16f, 0.56f, 0.82f, 0.03f, C(250, 244, 226)); fb(px, 3.92f, 0.22f, 0.08f, 0.08f, 0.05f, C(226, 60, 52)); glPushMatrix(); glTranslatef(px, 2.9f, 0.3f); glScalef(0.36f, 0.36f, 0.12f); item(c->order[k].good); glPopMatrix(); }
        out(); }
}

#include "town_view.h"      /* the other island */
/* what there is here: on the ground, and a sign of it on whatever still has something to give */
static void things(const BigoCozy *c, float hx, float hz, unsigned now) {
    const int shut = g_lamp > 0.6f;
    for (int i = 0; i < c->lies; i++) {
        const SnugThing *t = &c->lie[i]; if (t->gone) continue; float d = hypotf(t->x - hx, t->z - hz); if (d > 230.0f) continue;
        if (t->kind == 0) {      /* a dandelion shuts at night; it nods a little. Three of them stand together */
            in(t->x, t->y, t->z, 37.0f * (float)i, 1); glRotatef(8.0f * sinf(1.7f * g_t + (float)i), 1, 0, 0); const Rgb st = C(104, 150, 66);
            fb(0, 1.2f, 0, 0.09f, 1.2f, 0.09f, st); if (shut) fb(0, 2.6f, 0, 0.22f, 0.36f, 0.22f, C(176, 190, 120)); else fb(0, 2.75f, 0, 0.52f, 0.52f, 0.52f, C(252, 252, 248));
            if (d < 90.0f) { fb(0.95f, 0.8f, 0.4f, 0.08f, 0.8f, 0.08f, st); fb(0.95f, 1.8f, 0.4f, 0.4f, 0.13f, 0.4f, C(252, 210, 60)); fb(-0.8f, 0.6f, 0.6f, 0.08f, 0.6f, 0.08f, st); fb(-0.8f, 1.35f, 0.6f, 0.36f, 0.12f, 0.36f, C(252, 210, 60)); fb(0, 0.14f, 0, 1.0f, 0.08f, 0.26f, C(88, 134, 56)); fb(0, 0.16f, 0, 0.26f, 0.08f, 1.0f, C(88, 134, 56)); }
            out();
        } else { in(t->x, t->y, t->z, 51.0f * (float)i, 1.3f); item(t->good); out(); }
        if (d < 60.0f && ((now / 160u + (unsigned)i * 5u) & 15u) == 0) glow(t->x, t->y + 1.0f, t->z, 1.1f, C(255, 250, 220), 0.8f);
    }
    for (int i = 0; i < c->stones; i++) {      /* what shows in the rock */
        const SnugThing *t = &c->stone[i]; if (t->gone || hypotf(t->x - hx, t->z - hz) > 150.0f) continue; const Rgb q = good_rgb(t->good); const float s = t->size;
        in(t->x, t->y, t->z, 77.0f * (float)i, 1); for (int k = 0; k < 6; k++) { float a = 1.0472f * (float)k + (float)i, u = k == 5 ? 0 : 0.78f; fb(s * u * cosf(a), s * (k == 5 ? 1.0f : 0.35f + 0.13f * (float)k), s * u * sinf(a), 0.24f * s, 0.2f * s, 0.24f * s, k & 1 ? shade(q, 1.2f) : q); } out();
        if (((now / 200u + (unsigned)i * 7u) & 15u) == 0) glow(t->x, t->y + s, t->z, 1.6f, q, 0.7f);
    }
    for (int i = 0; i < c->trees; i++) { const SnugThing *t = &c->tree[i]; if (t->gone || hypotf(t->x - hx, t->z - hz) > 70.0f) continue; float a = g_t * 0.8f + (float)i, u = fmodf(g_t * 0.22f + 0.13f * (float)i, 1.0f); glow(t->x + 1.6f * cosf(a), t->y + 1.0f + 5.0f * u, t->z + 1.6f * sinf(a), 0.7f, C(190, 240, 130), 0.75f * sinf(3.14159f * u)); }
}

static float lamps(const ServerState *s) {      /* half past six to eight in the evening they come on, five to seven they go out */
    const int m = day_night_clock_minute_of_day(&s->story_clock); const float on = ((float)m - 1110.0f) / 90.0f, off = 1.0f - ((float)m - 300.0f) / 120.0f, k = m > 720 ? on : off; return k < 0 ? 0 : k > 1 ? 1 : k;
}
void bigo_cozy_draw_world(const BigoRun *r, const BigoCity *city, const ServerState *s, float hx, float hy, float hz, unsigned now) {
    const BigoCozy *c = &r->cozy; if (!c->on || !city || !s) return; (void)hy;
    g_c = city; g_t = (float)(now % 6283185u) * 0.001f; g_lamp = lamps(s); g_al = 1.0f; { const float wet = s->story_clock.weather >= DNC_OVERCAST ? 0.88f : 1.0f; g_lit[0] = wet * (1.0f - 0.52f * g_lamp); g_lit[1] = wet * (1.0f - 0.48f * g_lamp); g_lit[2] = wet * (1.0f - 0.34f * g_lamp); }
    glPushMatrix(); face_begin(); const PlayerState *h = &s->players[0];
    if (c->has_home && hypotf(hx - c->home.x, hz - c->home.z) < c->home.reach + 420.0f) {
        village(c, now); face_begin(); town_ferry(&c->home, 1);
    }
    if (c->town.has && hypotf(hx - c->town.q.x, hz - c->town.q.z) < c->town.q.reach + 320.0f) { g_c = city; town_things(c, hx, hz, now); town_ferry(&c->town.q, 0); face_begin(); }
    {   const int there = c->has_home && c->folk_there && hypotf(hx - c->home.x, hz - c->home.z) < c->home.reach + 420.0f; int late = day_night_clock_minute_of_day(&s->story_clock); late = late >= snug_evening_min() || late < 300; const SnugMinds *m = &c->minds;
        for (int i = 0; i < SNUG_FOLK; i++) {
            if (!there && m->along != 1 + i) continue;      /* (whoever comes along with you is wherever you are) */
            float x = c->folk[i].x, y = c->folk[i].y, z = c->folk[i].z; const int near_ = hypotf(x - hx, z - hz) < 16.0f; shadow(x, y, z, i == 3 || i == 0 ? 2.6f : 1.7f);
            in(x, y, z, c->folk[i].yaw + 180.0f, 1); neighbour(c, i, i == 0 && (m->still ? !late && c->folk[i].v < 0.02f && !near_ : m->of[0].act == SNUG_ACT_WORK && m->of[0].phase == SNUG_AT) && x < c->home.jx1, 0.2f - y, now); out();
            const int o = hypotf(x - hx, z - hz) < 130.0f ? bigo_cozy_over(m, i) : 0; static const float TOP[5] = { 6.6f, 7.4f, 5.4f, 8.3f, 6.4f };
            if (o) { in(x, y + TOP[i] + 0.16f * sinf(2.4f * g_t + (float)i), z, atan2f(hx - x, hz - z) * 57.29578f, 1); thought(o, i); out(); }
            if (m->of[i].act == SNUG_ACT_GIFT && !m->still && m->of[i].which < SNUG_KINDS) { const float a = c->folk[i].yaw * 0.0174533f; in(x - 1.9f * sinf(a), y + 2.4f, z - 1.9f * cosf(a), c->folk[i].yaw, 0.8f); item(snug_m_good(m->of[i].which)); out(); }      /* what he is bringing you */
            if (o) continue;
            if (c->met[i] && !c->want_done[i] && bigo_cozy_total(c, c->want[i]) >= c->want_n[i] && hypotf(x - hx, z - hz) < 90.0f) { in(x, y + (i == 3 ? 8.2f : 7.2f) + 0.3f * sinf(3.0f * g_t), z, 50.0f * g_t, 0.9f); item(c->want[i]); out(); glow(x, y + (i == 3 ? 8.8f : 7.8f), z, 2.4f, C(255, 230, 150), 0.35f); }      /* you have what he would like */
        }
    }
    if (c->here == r->isles.at || c->here == c->home.id) things(c, hx, hz, now);
    /* the float, the line to it, the rod; and what comes out */
    const float a = h->yaw * 0.0174533f, fx = -sinf(a), fz = -cosf(a), rx = -fz, rz = fx, bx = h->x + 4.2f * fx + 0.9f * rx, by = h->y + 4.0f, bz = h->z + 4.2f * fz + 0.9f * rz;      /* (a rod for hands at HU(4): humanoid.h) */
    if (c->line || (c->caught_ms && now - c->caught_ms < 1300u)) stick(h->x + 0.9f * fx + 0.6f * rx, h->y + 1.35f, h->z + 0.9f * fz + 0.6f * rz, bx, by, bz, 0.028f, C(150, 104, 62));
    if (c->line) {
        const float dip = c->line == SNUG_FLOAT_BITES ? -0.5f + 0.4f * sinf(22.0f * g_t) : 0.14f * sinf(2.3f * g_t); g_al = 0.8f; stick(bx, by, bz, c->line_x, 0.5f + dip, c->line_z, 0.03f, C(250, 250, 250)); g_al = 1.0f;
        in(c->line_x, dip, c->line_z, 0, 1.3f); fb(0, 0.1f, 0, 0.36f, 0.3f, 0.36f, C(250, 248, 240)); fb(0, 0.6f, 0, 0.36f, 0.24f, 0.36f, C(226, 60, 52)); fb(0, 1.1f, 0, 0.07f, 0.34f, 0.07f, C(250, 248, 240)); out();
        if (c->line == SNUG_FLOAT_BITES) glow(c->line_x, 1.2f, c->line_z, 3.0f, C(230, 250, 255), 0.5f);
    } else if (c->caught_ms && now - c->caught_ms < 1300u) {
        float t = (float)(now - c->caught_ms) / 1300.0f, e = fminf(1.0f, 1.5f * t), x = c->line_x + e * (h->x + 5.0f * fx - c->line_x), z = c->line_z + e * (h->z + 5.0f * fz - c->line_z); in(x, 0.5f + e * (h->y + 3.4f) + 5.0f * sinf(3.14159f * e), z, 260.0f * t, 1.3f); item(c->line_good); out();
    }
    if (c->town.has) town_people(c, hx, hz, now);
    glPopMatrix();
}

#define SAYS_W 700.0f
static float g_says_y, g_says_w[3]; static unsigned g_says_ms;
int bigo_cozy_says_at(const BigoRun *r, float x, float y, unsigned now) {
    if (r->phase != BIGO_PHASE_PLAY || !r->cozy.minds.pick_of || !g_says_ms || now - g_says_ms > 250u || y < g_says_y - 6.0f || y > g_says_y + 40.0f) return 0;
    float at = 640.0f - SAYS_W * 0.5f + 18.0f; for (int k = 0; k < 3; k++) { if (g_says_w[k] > 0 && x >= at - 4.0f && x <= at + g_says_w[k] + 4.0f) return 1 + k; at += g_says_w[k] + 10.0f; } return 0;
}
/* ---- the HUD ---------------------------------------------------------------------------------------------------------------------------------------------------- */
static const float GOLD[3] = { 1.0f, 0.82f, 0.36f }, INK[3] = { 0.93f, 0.90f, 0.84f }, DIM[3] = { 0.62f, 0.60f, 0.57f }, LEAF[3] = { 0.62f, 0.90f, 0.50f };
#define TXT(S, X, Y, Z, K) gh_text(S, X, Y, Z, (K)[0], (K)[1], (K)[2])
#define TXTR(S, X, Y, Z, K) gh_text_r(S, X, Y, Z, (K)[0], (K)[1], (K)[2])
#define TXTC(S, X, Y, Z, K) gh_text_c(S, X, Y, Z, (K)[0], (K)[1], (K)[2])
/* a good, as a picture: the model itself, a little from above. (x, y) its middle, s about how many pixels it is across */
static void picture(int g, float x, float y, float s, float yaw) {
    const float lit[3] = { g_lit[0], g_lit[1], g_lit[2] }; if (g < 0) return; g_lit[0] = g_lit[1] = g_lit[2] = 1.0f; g_al = 1.0f;
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glClear(GL_DEPTH_BUFFER_BIT);
    glPushMatrix(); glTranslatef(x, y - s * 0.30f, 0); glScalef(s * 0.42f, s * 0.42f, 0.2f); glRotatef(24, 1, 0, 0); glRotatef(yaw, 0, 1, 0); item(g); glPopMatrix();
    glDisable(GL_DEPTH_TEST); g_lit[0] = lit[0]; g_lit[1] = lit[1]; g_lit[2] = lit[2];
}
static int wrap(const char *t, float x, float y, float size, float w, const float *k, float step) {      /* lines */
    char line[128] = ""; int n = 0; const char *p = t = tr(t);
    while (*p) { char word[64]; int m = 0; while (p[m] && p[m] != ' ' && m < 62) { word[m] = p[m]; m++; } word[m] = 0; p += m; while (*p == ' ') p++;
        char more[200]; snprintf(more, sizeof more, "%s%s%s", line, line[0] ? " " : "", word); if (line[0] && gh_text_w(more, size) > w) { gh_text(line, x, y - step * (float)n++, size, k[0], k[1], k[2]); snprintf(line, sizeof line, "%s", word); } else snprintf(line, sizeof line, "%s", more); }
    if (line[0]) gh_text(line, x, y - step * (float)n++, size, k[0], k[1], k[2]); return n;
}
static void heart(float x, float y, float s, int on) { const float a = on ? 0.95f : 0.28f, g = on ? 0.36f : 0.5f, b = on ? 0.44f : 0.5f, r = on ? 0.95f : 0.5f; gh_rect(x, y + s * 0.5f, s * 0.42f, s * 0.42f, r, g, b, a); gh_rect(x + s * 0.58f, y + s * 0.5f, s * 0.42f, s * 0.42f, r, g, b, a); gh_rect(x, y + s * 0.32f, s, s * 0.34f, r, g, b, a); gh_rect(x + s * 0.2f, y + s * 0.14f, s * 0.6f, s * 0.2f, r, g, b, a); gh_rect(x + s * 0.4f, y, s * 0.2f, s * 0.16f, r, g, b, a); }

static struct { float x, y, w, h; int is; } g_hit[64]; static int g_hits;
static void hit(float x, float y, float w, float h, int is) { if (g_hits < 64) { g_hit[g_hits].x = x; g_hit[g_hits].y = y; g_hit[g_hits].w = w; g_hit[g_hits].h = h; g_hit[g_hits++].is = is; } }
int bigo_cozy_menu_at(const BigoRun *r, float x, float y) { if (r->phase == BIGO_PHASE_SNUG) for (int k = g_hits - 1; k >= 0; k--) if (x >= g_hit[k].x && x <= g_hit[k].x + g_hit[k].w && y >= g_hit[k].y && y <= g_hit[k].y + g_hit[k].h) return g_hit[k].is; return BIGO_COZY_AT_NOTHING; }
static void button(float x, float y, float w, const char *key, const char *says, int is, int can) {
    const float k = can ? 1.0f : 0.45f; const float h = bigo_client_touch ? 40.0f : 30.0f; gh_rect(x, y, w, h, 0.17f, 0.14f, 0.11f, 0.95f); float tx = x + 10.0f;
    if (pad_menu_kind()) { gh_text(pad_sign(is == BIGO_COZY_AT_DO ? 0 : is == BIGO_COZY_AT_ALL ? 2 : 1), x + 6, y + h * 0.5f - 7.0f, 1.9f, 1, 1, 1); tx = x + 36.0f; }
    else if (!bigo_client_touch) { float kw = gh_text_w(key, 1.9f) + 12.0f; gh_rect(x + 5, y + 4, kw, 22, GOLD[0] * k, GOLD[1] * k, GOLD[2] * k, 1); gh_text(key, x + 11, y + 9, 1.9f, 0.06f, 0.04f, 0.02f); tx = x + kw + 13.0f; }
    gh_text(says, tx, y + h * 0.5f - 6.0f, gh_fit(says, 1.9f, w - (tx - x) - 6.0f), INK[0] * k, INK[1] * k, INK[2] * k); hit(x, y, w, h, is);
}
static void draw_menu(const BigoRun *r, const ServerState *s, unsigned now) {
    const BigoCozy *c = &r->cozy; SnugRow row[SNUG_ROWS_MAX]; const int n = bigo_cozy_rows(c, row, SNUG_ROWS_MAX), pages = bigo_cozy_pages(c->menu), bench_ = c->menu == SNUG_MENU_BENCH || c->menu == SNUG_MENU_POT; char b[128];
    const float X = 150, Y = 90, W = 980, H = 540, LW = 520, RH = 32, TOP = Y + H - 104; const int fit = 12; static int top; (void)s; g_hits = 0;
    static const char *const NAME[9] = { "", "THE WORKBENCH", "THE POT", "MABEL'S COUNTER", "THE ORDER BOARD", "THE VILLAGE'S PILE", "YOUR BAG", "THE MARKET", "THE TOWN BOOK" };
    gh_rect(0, 0, 1280, 720, 0.05f, 0.03f, 0.02f, 0.45f); gh_panel(X, Y, W, H); gh_rect(X + 3, Y + 3, W - 6, H - 6, 0.12f, 0.09f, 0.07f, 0.72f);
    TXT(c->menu == SNUG_MENU_COUNTER && c->shop ? "A SHOP IN TOWN" : NAME[c->menu], X + 22, Y + H - 42, 3.2f, GOLD); snprintf(b, sizeof b, "$%d", c->money); TXTR(b, X + W - 22, Y + H - 42, 3.0f, LEAF);
    for (int k = 0; k < pages && pages > 1; k++) { const float w = LW / (float)pages - 6.0f, x = X + 18 + (w + 6.0f) * (float)k; const int on = k == c->page, today = bench_ && !strcmp(bigo_cozy_page_name(c, c->menu, k), snug_day_craft(c->day) >= 0 ? snug_skill_name(snug_day_craft(c->day)) : ""); gh_rect(x, Y + H - 82, w, 28, on ? 0.42f : 0.18f, on ? 0.30f : 0.14f, on ? 0.16f : 0.11f, 1); const char *t = bigo_cozy_page_name(c, c->menu, k); const float z = gh_fit(t, 1.8f, w - 12); gh_text_c(t, x + w * 0.5f, Y + H - 74, z, today ? LEAF[0] : INK[0], today ? LEAF[1] : INK[1], today ? LEAF[2] : INK[2]); hit(x, Y + H - 82, w, 28, 50 + k); }
    if (c->sel < top) top = c->sel; if (c->sel >= top + fit) top = c->sel - fit + 1; if (top > n - fit) top = n - fit; if (top < 0) top = 0;
    if (!n) wrap(c->menu == SNUG_MENU_BOOK ? "Nobody has made a thing like that yet. They will." : c->menu == SNUG_MENU_BAG && c->page == 3 ? "There is a town on the next island. The ferry goes from the jetty." : c->menu == SNUG_MENU_PLANS ? (c->raising ? "Fidget has everything. It will stand in the morning." : "The village has everything it dreamed of. Fidget is looking for a hobby.") : c->menu == SNUG_MENU_ORDERS ? "Nothing on the nails today. Somebody will want something in the morning." : c->menu == SNUG_MENU_COUNTER && c->page ? "They only buy here." : "Nothing yet. The island is full of things.", X + 30, TOP - 6, 2.0f, LW - 40, INK, 26);
    for (int k = top; k < n && k < top + fit; k++) {      /* the lines */
        const float y = TOP - RH * (float)(k - top) - 8; const SnugRow q = row[k]; const int on = k == c->sel; int g = -1; const float *ink = INK; char right[48] = "";
        if (on) gh_rect(X + 16, y - 6, LW, RH - 2, 0.46f, 0.32f, 0.17f, 0.95f); else if (k & 1) gh_rect(X + 16, y - 6, LW, RH - 2, 1, 1, 1, 0.025f); hit(X + 16, y - 6, LW, RH - 2, 100 + k);
        if (q.kind >= 3) {      /* the town's */
            const BigoTown *t = &c->town.t;
            if (q.kind == 3) { const int tg = bigo_town_of_good(q.id); g = q.id; snprintf(b, sizeof b, "%s%s", q.fine ? "FINE " : "", snug_good_name(g)); snprintf(right, sizeof right, "%d  AT $%d", c->have[g][q.fine != 0], tg >= 0 ? (bigo_town_price(t, tg) * 85 / 100 > 1 ? bigo_town_price(t, tg) * 85 / 100 : 1) * (q.fine ? 2 : 1) : bigo_cozy_price(r, g, q.fine)); ink = q.fine ? GOLD : tg >= 0 && bigo_town_short(t, tg) ? LEAF : tg < 0 ? DIM : INK; }
            else if (q.kind == 4) { g = town_good(q.id); snprintf(b, sizeof b, "%s", snug_good_name(g)); if (t->stock[q.id] > 0) snprintf(right, sizeof right, "%d  AT $%d", t->stock[q.id], bigo_town_price(t, q.id)); else snprintf(right, sizeof right, "NONE LEFT"); ink = t->stock[q.id] <= 0 ? DIM : bigo_town_short(t, q.id) ? GOLD : INK; }
            else { char say[256]; if (q.kind == 5) { const TownEvent *e = &t->book[q.id]; bigo_town_event_says(t, e, say, sizeof say); snprintf(right, sizeof right, "%s%d", e->day >= 1 ? "DAY " : "", e->day); ink = e->kind == TE_LEFT || e->kind == TE_SPLIT || e->kind == TE_PINCHED ? DIM : e->kind == TE_WED || e->kind == TE_ART || e->kind == TE_DREAM ? GOLD : INK; }
                else if (q.kind == 6) { const TownFolk *f = &t->of[q.id]; bigo_town_name(t, f->serial, 1, say, sizeof say); snprintf(right, sizeof right, "%s", f->you ? town_mood_word(town_mood_level(f->mood)) : "NOT MET YET"); ink = !f->you ? DIM : f->leaves ? GOLD : INK; }
                else { const TownArt *a = &t->art[q.id]; char *p; bigo_town_art_says(t, a, say, sizeof say); if ((p = strchr(say, ':')) != NULL) *p = 0; snprintf(right, sizeof right, "DAY %d", a->day); ink = GOLD; }
                const float rw = gh_text_w(right, 1.7f), room = LW - 40.0f - rw; if (q.kind == 5) while (gh_text_w(say, 1.55f) > room && strlen(say) > 8) { const size_t z = strlen(say); memcpy(say + z - 4, "...", 4); } TXT(say, X + 30, y + 3, q.kind == 5 ? 1.55f : gh_fit(say, 2.0f, room), ink); TXTR(right, X + LW + 4, y + 3, 1.7f, ink); continue; }
        }
        else if (bench_) { g = SNUG_MADE + q.id; int can = bigo_cozy_can(c, q.id); ink = q.fine ? DIM : can ? INK : DIM; snprintf(b, sizeof b, "%s%s", snug_good_name(g), ""); if (q.fine) snprintf(right, sizeof right, "AT %d", snug_recipe(q.id, 1) - 12); else if (can) snprintf(right, sizeof right, "%d", can); }
        else if (c->menu == SNUG_MENU_BAG && c->page == 2) { snprintf(b, sizeof b, "%s", snug_folk_name(q.id)); snprintf(right, sizeof right, "%s", q.fine ? "NOT MET YET" : snug_t_level(bigo_cozy_level(&c->minds, q.id))); for (char *p = right; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32); ink = q.fine ? DIM : INK; }
        else if (c->menu == SNUG_MENU_BAG && c->page) { snprintf(b, sizeof b, "%s", snug_skill_name(q.id)); snprintf(right, sizeof right, "%d", c->skill[q.id] / 10); }
        else if (c->menu == SNUG_MENU_ORDERS) { const SnugOrder *o = &c->order[q.id]; g = o->good; snprintf(b, sizeof b, "%d %s", o->n, snug_good_name(g)); snprintf(right, sizeof right, "$%d", o->pay); ink = bigo_cozy_total(c, g) >= o->n ? LEAF : INK; }
        else if (c->menu == SNUG_MENU_PLANS) { g = snug_project_needs(c->built, 2 * q.id); int need = snug_project_needs(c->built, 2 * q.id + 1); snprintf(b, sizeof b, "%s", snug_good_name(g)); snprintf(right, sizeof right, "%d OF %d", c->put[q.id], need); ink = c->put[q.id] >= need ? LEAF : INK; }
        else if (c->menu == SNUG_MENU_COUNTER && c->page) { g = q.id; snprintf(b, sizeof b, "%s", snug_good_name(g)); snprintf(right, sizeof right, "$%d", snug_buy_price(q.fine)); ink = c->money >= snug_buy_price(q.fine) ? INK : DIM; }
        else { g = q.id; snprintf(b, sizeof b, "%s%s", q.fine ? "FINE " : "", snug_good_name(g)); if (c->menu == SNUG_MENU_COUNTER) snprintf(right, sizeof right, "%d  AT $%d", c->have[g][q.fine != 0], bigo_cozy_price(r, g, q.fine)); else snprintf(right, sizeof right, "%d", c->have[g][q.fine != 0]); if (q.fine) ink = GOLD; }
        TXT(b, X + 62, y + 2, gh_fit(b, 2.0f, 300), ink); if (g < 0 && c->page != 2 && q.kind < 3) { gh_bar(X + 262, y, 200, 16, (float)c->skill[q.id] / 1000.0f, 0.55f, 0.75f, 0.42f, snug_rank(c->skill[q.id])); } TXTR(right, X + LW + 4, y + 2, 1.9f, ink); if (g >= 0) picture(g, X + 40, y + 8, 26, 25);
    }
    if (n > fit) { const float h = RH * (float)fit; gh_rect(X + LW + 20, TOP + 18 - h, 5, h, 1, 1, 1, 0.08f); gh_rect(X + LW + 20, TOP + 18 - h * (float)(top + fit) / (float)n, 5, h * (float)fit / (float)n, GOLD[0], GOLD[1], GOLD[2], 0.8f); }
    /* and the one you are on */
    const float DX = X + LW + 42, DW = W - LW - 62; float y = TOP - 10; const SnugRow q = n > 0 ? row[c->sel < n ? c->sel : n - 1] : (SnugRow){ 0, -1, 0 };
    int g = n <= 0 || q.kind >= 5 ? -1 : q.kind == 4 ? town_good(q.id) : bench_ ? SNUG_MADE + q.id : c->menu == SNUG_MENU_ORDERS ? c->order[q.id].good : c->menu == SNUG_MENU_PLANS ? snug_project_needs(c->built, 2 * q.id) : c->menu == SNUG_MENU_BAG && c->page ? -1 : q.id;
    if (c->menu == SNUG_MENU_PLANS && c->built < SNUG_PROJECTS) { TXT(snug_project_name(c->built), DX, y, gh_fit(snug_project_name(c->built), 2.6f, DW), GOLD); y -= 26; TXT(snug_project_gives(c->built), DX, y, gh_fit(snug_project_gives(c->built), 1.6f, DW), LEAF); y -= 30; int f = bigo_cozy_friends(c), need = snug_project_friends(c->built); heart(DX, y - 1, 15, f >= need); snprintf(b, sizeof b, "%d OF %d HEARTS IN THE VILLAGE", f, need); TXT(b, DX + 24, y, 1.7f, f >= need ? LEAF : INK); y -= 40; }
    if (g >= 0) { gh_rect(DX, y - 118, 128, 128, 0.20f, 0.16f, 0.13f, 1); picture(g, DX + 64, y - 54, 84, (float)(now % 12000u) * 0.03f); float ty = y - 10; TXT(snug_good_name(g), DX + 142, ty, gh_fit(snug_good_name(g), 2.3f, DW - 142), INK); ty -= 26; snprintf(b, sizeof b, "WORTH $%d", snug_good_price(g)); TXT(b, DX + 142, ty, 1.7f, DIM); ty -= 22; snprintf(b, sizeof b, "YOU HAVE %d", bigo_cozy_total(c, g)); TXT(b, DX + 142, ty, 1.7f, DIM); ty -= 22;
        if (snug_use(g)) TXT(snug_use(g) == 1 ? "GOOD TO EAT" : "LIGHT IT OUTSIDE", DX + 142, ty, gh_fit("LIGHT IT OUTSIDE", 1.7f, DW - 142), LEAF); y -= 148; }
    if (n > 0 && q.kind >= 3) {
        const BigoTown *t = &c->town.t; char say[420], nm[64];
        if (q.kind <= 4) { TXT("THE TOWN IS SHORT OF", DX, y, 1.7f, GOLD); int k = 0; for (int e = 0; e < TOWN_GOODS && k < 5; e++) if (bigo_town_short(t, e)) { y -= 26; picture(town_good(e), DX + 14, y + 7, 22, 25); TXT(snug_good_name(town_good(e)), DX + 36, y, 1.8f, bigo_cozy_total(c, town_good(e)) ? LEAF : INK); snprintf(b, sizeof b, "$%d", bigo_town_price(t, e)); TXTR(b, DX + DW, y, 1.8f, LEAF); k++; } if (!k) { y -= 26; TXT("NOTHING, JUST NOW", DX, y, 1.8f, INK); } y -= 34; wrap("What there is little of is dear, and what there is plenty of is cheap. They eat this, and build with it, and give it to each other.", DX, y, 1.6f, DW, DIM, 20); }
        else if (q.kind == 5) { const TownEvent *e = &t->book[q.id]; if (e->day >= 1) snprintf(b, sizeof b, "DAY %d", e->day); else snprintf(b, sizeof b, "%d DAYS BEFORE YOU CAME", 1 - e->day); TXT(b, DX, y, 1.9f, GOLD); y -= 34; bigo_town_event_says(t, e, say, sizeof say); y -= 24.0f * (float)wrap(say, DX, y, 1.9f, DW, INK, 24) + 20.0f; for (int k = 0; k < t->arts; k++) if (t->art[k].shows.id == e->id || (e->kind == TE_ART && t->art[k].by == e->a && t->art[k].word == e->what)) { bigo_town_art_says(t, &t->art[k], say, sizeof say); wrap(say, DX, y, 1.6f, DW, DIM, 21); break; } }
        else if (q.kind == 7) { const TownArt *a = &t->art[q.id]; gh_rect(DX, y - 118, 128, 128, 0.20f, 0.16f, 0.13f, 1); picture(town_sign(a->trade), DX + 64, y - 54, 84, (float)(now % 12000u) * 0.03f); bigo_town_art_says(t, a, say, sizeof say); wrap(say, DX, y - 148, 1.8f, DW, INK, 24); }
        else {
            const int i = q.id; const TownFolk *f = &t->of[i]; bigo_town_name(t, f->serial, 1, nm, sizeof nm); TXT(nm, DX, y, gh_fit(nm, 2.5f, DW), GOLD); y -= 26; snprintf(b, sizeof b, "%s, %d. %s", town_trade_name(f->trade), f->age, f->you ? snug_rank(f->skill) : ""); for (char *p = b; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32); TXT(b, DX, y, gh_fit(b, 1.7f, DW), DIM); y -= 26;
            if (!f->you) { wrap("You have not spoken yet. Somewhere about the town, doing something for a reason.", DX, y, 1.7f, DW, DIM, 22); }
            else {
                bigo_town_like_what(t, i, say, sizeof say); y -= 20.0f * (float)wrap(say, DX, y, 1.6f, DW, INK, 20) + 8.0f; gh_bar(DX, y - 4, DW, 16, (float)f->mood / 100.0f, 0.93f, 0.55f + 0.3f * (float)f->mood / 100.0f, 0.32f, town_mood_word(town_mood_level(f->mood))); y -= 26;
                int had = 0; for (int k = 0; k < 4; k++) { int at = -1, top = 0; for (int e = 0; e < TOWN_THINKS; e++) { const int v = bigo_town_weigh(t, &f->think[e]); if (!(had >> e & 1) && (v < 0 ? -v : v) > top) { top = v < 0 ? -v : v; at = e; } } if (at < 0) break; had |= 1 << at; bigo_town_think_says(t, &f->think[at], say, sizeof say); const int good = bigo_town_weigh(t, &f->think[at]) > 0; snprintf(b, sizeof b, "%s", good ? "+" : "-"); TXT(b, DX, y, 1.8f, good ? LEAF : GOLD); y -= 18.0f * (float)wrap(say, DX + 16, y, 1.5f, DW - 16, good ? INK : GOLD, 18) + 3.0f; }
                y -= 6; snprintf(say, sizeof say, "Wants %s", town_dream_short(f->dream)); y -= 18.0f * (float)wrap(say, DX, y, 1.6f, DW, LEAF, 18); gh_bar(DX, y - 2, DW, 10, (float)bigo_town_dream_pct(t, i) / 100.0f, 0.55f, 0.75f, 0.42f, ""); y -= 22;
                int hi = -1, lo = -1; for (int j = 0; j < TOWN_FOLK; j++) if (t->of[j].on && j != i) { if (t->like[i][j] >= 25 && (hi < 0 || t->like[i][j] > t->like[i][hi])) hi = j; if (t->like[i][j] <= -15 && (lo < 0 || t->like[i][j] < t->like[i][lo])) lo = j; }
                if (f->with) { bigo_town_name(t, f->with, 1, nm, sizeof nm); snprintf(b, sizeof b, "%s %s", f->with_from == -1 ? "MARRIED TO" : "TOGETHER WITH", nm); TXT(b, DX, y, gh_fit(b, 1.5f, DW), INK); y -= 18; } if (hi >= 0 && t->of[hi].serial != f->with) { bigo_town_name(t, t->of[hi].serial, 1, nm, sizeof nm); snprintf(b, sizeof b, "FOND OF %s", nm); TXT(b, DX, y, gh_fit(b, 1.5f, DW), INK); y -= 18; } if (lo >= 0) { bigo_town_name(t, t->of[lo].serial, 1, nm, sizeof nm); snprintf(b, sizeof b, "CANNOT STAND %s", nm); TXT(b, DX, y, gh_fit(b, 1.5f, DW), GOLD); y -= 18; }
                TXT(town_bond_word(f->you >= 80 ? 4 : f->you >= 45 ? 3 : f->you >= 20 ? 2 : 1), DX, y, 1.5f, DIM);
            }
        }
    } else if (bench_ && n > 0) {
        const int trade = snug_recipe(q.id, 0), hard = snug_recipe(q.id, 1), today = snug_day_craft(c->day) == trade;
        TXT("IT TAKES", DX, y, 1.7f, GOLD); y -= 26; for (int k = 0; k < 3; k++) { int a = snug_recipe(q.id, 3 + 2 * k), need = snug_recipe(q.id, 4 + 2 * k); if (a < 0) continue; int has = bigo_cozy_total(c, a); picture(a, DX + 14, y + 7, 24, 25); TXT(snug_good_name(a), DX + 36, y, gh_fit(snug_good_name(a), 1.9f, DW - 120), has >= need ? INK : DIM); snprintf(b, sizeof b, "%d OF %d", has, need); TXTR(b, DX + DW, y, 1.8f, has >= need ? LEAF : DIM); y -= 28; }
        y -= 8; if (snug_recipe(q.id, 2) > 1) { snprintf(b, sizeof b, "MAKES %d", snug_recipe(q.id, 2)); TXT(b, DX, y, 1.7f, INK); y -= 22; }
        if (q.fine) { snprintf(b, sizeof b, "FOR %s OF %d. YOU ARE AT %d", snug_skill_name(trade), hard - 12, c->skill[trade] / 10); TXT(b, DX, y, gh_fit(b, 1.7f, DW), DIM); }
        else { snprintf(b, sizeof b, "COMES RIGHT %d%%    FINE %d%%", snug_try_pct(c->skill[trade], hard, today), snug_fine_pct(c->skill[trade], hard, today, c->hearts[snug_folk_trade(trade)], c->snug)); TXT(b, DX, y, gh_fit(b, 1.8f, DW), INK); y -= 22; if (today) TXT("A GOOD DAY FOR IT", DX, y, 1.6f, LEAF); }
    } else if (c->menu == SNUG_MENU_COUNTER && !c->page) {
        TXT("WANTED TODAY, AT MORE THAN USUAL", DX, y, gh_fit("WANTED TODAY, AT MORE THAN USUAL", 1.7f, DW), GOLD); for (int k = 0; k < 2; k++) { int f = bigo_cozy_fav(r, k); y -= 28; picture(f, DX + 14, y + 7, 24, 25); TXT(snug_good_name(f), DX + 36, y, 1.9f, bigo_cozy_total(c, f) ? LEAF : INK); } y -= 34; wrap(c->shop ? "They pay more in the city. Not much more, but you can see the harbour." : "The more you sell of one thing in a day, the less she needs it.", DX, y, 1.6f, DW, DIM, 20);
    } else if (c->menu == SNUG_MENU_ORDERS && n > 0) { BigoIsle k; char name[48] = ""; const BigoIsle *p = g_c ? bigo_isle(g_c, c->order[q.id].a, c->order[q.id].b) : NULL; if (p) { k = *p; bigo_isle_name(&k, name, (int)sizeof name); snprintf(b, sizeof b, "FOR SOMEBODY ON %s", name); TXT(b, DX, y, gh_fit(b, 1.8f, DW), INK); y -= 26; } wrap("The boat takes it. An order waits as long as it has to.", DX, y, 1.6f, DW, DIM, 20); }
    else if (c->menu == SNUG_MENU_BAG && c->page == 2 && n > 0) {      /* how he is */
        const int i = q.id; const SnugMinds *m = &c->minds; const SnugMind *f = &m->of[i]; TXT(snug_folk_name(i), DX, y, 2.6f, GOLD); y -= 34;
        if (q.fine) wrap("Somewhere about the village. Go and say hello.", DX, y, 1.7f, DW, DIM, 22);
        else {
            for (int k = 0; k < 5; k++) heart(DX + 24.0f * (float)k, y, 18, k <= bigo_cozy_level(m, i)); y -= 32; TXT(snug_t_doing(i, bigo_cozy_away(m, i) ? 15 : f->phase == SNUG_TALKS ? SNUG_ACT_MET : f->act), DX, y, 1.8f, INK); y -= 34;
            if (f->mad >= 40) { snprintf(b, sizeof b, "MAD ABOUT %s", snug_good_name(f->craze)); picture(f->craze, DX + 14, y + 7, 24, 25); TXT(b, DX + 36, y, gh_fit(b, 1.8f, DW - 36), INK); y -= 30; }
            if (f->tune) { snprintf(b, sizeof b, "Humming %s.", snug_t_tune(f->tune - 1)); y -= 22.0f * (float)wrap(b, DX, y, 1.7f, DW, INK, 22) + 4.0f; }
            { int at = i ? 0 : 1; for (int j = 0; j < 5; j++) if (j != i && f->likes[j] > f->likes[at]) at = j; snprintf(b, sizeof b, "Fondest of %s.", snug_t_name(at)); y -= 22.0f * (float)wrap(b, DX, y, 1.7f, DW, INK, 22) + 4.0f; }
            if (f->differs) { snprintf(b, sizeof b, "Not quite agreeing with %s.", snug_t_name(f->differs - 1)); y -= 22.0f * (float)wrap(b, DX, y, 1.7f, DW, DIM, 22) + 4.0f; }
            y -= 12; if (m->soup) snprintf(b, sizeof b, "In Mabel's pot: %d.", m->soup); else snprintf(b, sizeof b, "Mabel's pot is empty."); wrap(b, DX, y, 1.6f, DW, DIM, 20);
        }
    }
    else if (c->menu == SNUG_MENU_BAG && c->page && n > 0) { int k = q.id; TXT(snug_skill_name(k), DX, y, 2.6f, GOLD); y -= 28; snprintf(b, sizeof b, "%s, %d.%d", snug_rank(c->skill[k]), c->skill[k] / 10, c->skill[k] % 10); TXT(b, DX, y, 1.9f, INK); y -= 34;
        static const char *const HOW[10] = { "Trees, what grows, what the sea leaves.", "Stones with something in them. A better pick finds more.", "Off the jetty, off any beach. Different water, different fish.", "Eight beds behind the fire. Plant, water, sleep.", "At Fidget's bench.", "At Fidget's bench. Ore, then ingots, then everything else.", "At Fidget's bench. Palm fibre goes a long way.", "Over Mabel's pot.", "At Fidget's bench. Shells first, gold later.", "Over Mabel's pot. Clover knows what the herbs are." }; wrap(HOW[k], DX, y, 1.7f, DW, DIM, 22); }
    if (c->note[0] && now - c->note_ms < 5000u) { const float ny = Y + 58; gh_rect(DX - 8, ny - 10, DW + 16, 34, 0.30f, 0.22f, 0.12f, 0.95f); TXTC(c->note, DX + DW * 0.5f, ny, gh_fit(c->note, 1.9f, DW), GOLD); }
    /* what the keys do */
    static const char *const DO[9] = { "", "MAKE", "MAKE", "SELL", "SEND IT", "GIVE ONE", "USE", "SELL", "" }; const int buy = (c->menu == SNUG_MENU_COUNTER || c->menu == SNUG_MENU_MARKET) && c->page, reads = (c->menu == SNUG_MENU_BAG && c->page) || c->menu == SNUG_MENU_BOOK; float bx = X + 18; const float by = Y + 14;
    if (n > 0 && !reads) { const int can = bench_ ? !q.fine && bigo_cozy_can(c, q.id) > 0 : c->menu == SNUG_MENU_BAG ? snug_use(q.id) != 0 : 1; button(bx, by, 150, "E", buy ? "BUY" : DO[c->menu], BIGO_COZY_AT_DO, can); bx += 158; if (c->menu != SNUG_MENU_ORDERS && c->menu != SNUG_MENU_BAG) { button(bx, by, 150, "R", buy ? "FIVE" : "ALL OF IT", BIGO_COZY_AT_ALL, can); bx += 158; } }
    button(X + W - 168, by, 150, "ESC", "CLOSE", BIGO_COZY_AT_CLOSE, 1); if (pad_menu_kind()) { snprintf(b, sizeof b, "%s%s%s%s", pad_sign(PAD_SIGN_HEIGHT), pages > 1 ? "   " : "", pages > 1 ? pad_sign(PAD_SIGN_SIDES) : "", ""); TXT(b, X + 346, by + 8, 1.9f, INK); }
    else if (!bigo_client_touch) TXT(pages > 1 ? "W S: UP AND DOWN    A D: PAGES" : "W S: UP AND DOWN", X + 346, by + 9, 1.6f, DIM);
}

static void track(const BigoRun *r) {      /* down the right: who wants what, what the village is at, the board */
    const BigoCozy *c = &r->cozy; char a[64], b[32]; float y = GH_TRACK_Y; int any = 0;
    if (c->town.has && r->isles.at == c->town.q.id) {      /* the town: how many, how they are, what is short, who is about to go */
        const BigoTown *t = &c->town.t; int sum = 0, met = 0; for (int i = 0; i < TOWN_FOLK; i++) if (t->of[i].on) { sum += t->of[i].mood; met += t->of[i].you > 0; } snprintf(b, sizeof b, "%d PEOPLE", t->people); y = gh_track_head("COZYTOWN", b, y); y = gh_track_line("THE TOWN IS", town_mood_word(town_mood_level(t->people ? sum / t->people : 50)), y, INK[0], INK[1], INK[2]); snprintf(b, sizeof b, "%d", met); y = gh_track_line("PEOPLE YOU KNOW", b, y, INK[0], INK[1], INK[2]);
        int k = 0; for (int g = 0; g < TOWN_GOODS && k < 4; g++) if (bigo_town_short(t, g)) { if (!k) y = gh_track_head("SHORT OF", "", y - 5.0f); k++; const int has = bigo_cozy_total(c, town_good(g)); snprintf(b, sizeof b, "$%d", bigo_town_price(t, g)); y = gh_track_line(snug_good_name(town_good(g)), b, y, has ? LEAF[0] : INK[0], has ? LEAF[1] : INK[1], has ? LEAF[2] : INK[2]); }
        k = 0; for (int i = 0; i < TOWN_FOLK && k < 4; i++) { const TownFolk *f = &t->of[i]; if (!f->on || !f->you || (f->want < 0 && !f->leaves)) continue; if (!k) y = gh_track_head("PEOPLE YOU KNOW", "", y - 5.0f); k++; char n[48]; bigo_town_name(t, f->serial, 0, n, sizeof n); for (char *p = n; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32); if (f->leaves) { y = gh_track_line(n, "IS PACKING", y, GOLD[0], GOLD[1], GOLD[2]); continue; } const int has = bigo_cozy_total(c, town_good(f->want)); snprintf(a, sizeof a, "%s: %s", n, snug_good_name(town_good(f->want))); y = gh_track_line(a, has ? "YOU HAVE IT" : "", y, has ? LEAF[0] : INK[0], has ? LEAF[1] : INK[1], has ? LEAF[2] : INK[2]); }
        for (int p = 0; p < TOWN_PLOTS; p++) if (t->plot[p].owner == -1 && t->plot[p].state == 1) { y = gh_track_head("YOUR HOUSE", "", y - 5.0f); snprintf(b, sizeof b, "%d/12", t->plot[p].planks); y = gh_track_line("PLANKS", b, y, INK[0], INK[1], INK[2]); snprintf(b, sizeof b, "%d/6", t->plot[p].logs); y = gh_track_line("LOGS", b, y, INK[0], INK[1], INK[2]); }
        return;
    }
    for (int i = 0; i < SNUG_FOLK; i++) any |= c->met[i];
    snprintf(b, sizeof b, "%d", bigo_cozy_friends(c)); y = gh_track_head("THE NEIGHBOURS", b, y);
    if (!any) y = gh_track_line("SAY HELLO TO THEM", "", y, INK[0], INK[1], INK[2]);
    for (int i = 0; i < SNUG_FOLK; i++) { if (!c->met[i]) continue; const int has = bigo_cozy_total(c, c->want[i]), n = c->want_n[i]; if (c->want_done[i]) { snprintf(a, sizeof a, "%s", snug_folk_name(i)); y = gh_track_line(a, "HAPPY", y, 0.72f, 0.66f, 0.60f); } else { snprintf(a, sizeof a, "%s: %s", snug_folk_name(i), snug_good_name(c->want[i])); snprintf(b, sizeof b, "%d/%d", has < n ? has : n, n); y = gh_track_line(a, b, y, has >= n ? LEAF[0] : INK[0], has >= n ? LEAF[1] : INK[1], has >= n ? LEAF[2] : INK[2]); } }
    if (c->built < SNUG_PROJECTS) {
        y = gh_track_head(snug_project_name(c->built), "", y - 5.0f);
        if (c->raising) y = gh_track_line("UP BY MORNING", "", y, LEAF[0], LEAF[1], LEAF[2]);
        else { for (int k = 0; k < 3; k++) { int need = snug_project_needs(c->built, 2 * k + 1); if (need <= 0) continue; int done = c->put[k] >= need, here = c->put[k] + bigo_cozy_total(c, snug_project_needs(c->built, 2 * k)); snprintf(b, sizeof b, "%d/%d", c->put[k], need); const float *q = done ? DIM : here >= need ? LEAF : INK; y = gh_track_line(snug_good_name(snug_project_needs(c->built, 2 * k)), b, y, q[0], q[1], q[2]); }
            int f = bigo_cozy_friends(c), need = snug_project_friends(c->built); if (f < need) { snprintf(b, sizeof b, "%d/%d", f, need); y = gh_track_line("HEARTS", b, y, 0.95f, 0.50f, 0.56f); } }
    }
    int orders = 0; for (int k = 0; k < SNUG_ORDERS; k++) orders += c->order[k].n > 0; if (!orders) return;
    y = gh_track_head("ORDERS", "", y - 5.0f); for (int k = 0; k < SNUG_ORDERS; k++) { const SnugOrder *o = &c->order[k]; if (o->n <= 0) continue; const int ok = bigo_cozy_total(c, o->good) >= o->n; snprintf(a, sizeof a, "%d %s", o->n, snug_good_name(o->good)); snprintf(b, sizeof b, "$%d", o->pay); y = gh_track_line(a, b, y, ok ? LEAF[0] : INK[0], ok ? LEAF[1] : INK[1], ok ? LEAF[2] : INK[2]); }
}

void bigo_cozy_draw_hud(const BigoRun *r, const BigoCity *city, const ServerState *s, const PlayerState *hero, unsigned now) {
    const BigoCozy *c = &r->cozy; char b[128]; const int m = day_night_clock_minute_of_day(&s->story_clock); if (city) g_c = city;
    static const char *const WEEK[7] = { "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY", "SUNDAY" };
    if (r->phase == BIGO_PHASE_SNUG) { draw_menu(r, s, now); if (now < r->toast_until_ms) TXTC(r->toast, 640, 662, 2.2f, GOLD); return; }
    /* the day, and what it is good for */
    gh_panel(490, 660, 300, 50); snprintf(b, sizeof b, "%s  %02d:%02d", WEEK[(c->day + 6) % 7], m / 60, m % 60); TXTC(b, 640, 688, 2.4f, INK); const int today = snug_day_craft(c->day);
    if (today >= 0) snprintf(b, sizeof b, "DAY %d.  %s.  A GOOD DAY FOR %s", c->day, day_night_clock_weather_name((DncWeather)s->story_clock.weather), snug_skill_name(today)); else snprintf(b, sizeof b, "DAY %d.  %s.  A DAY OFF", c->day, day_night_clock_weather_name((DncWeather)s->story_clock.weather)); TXTC(b, 640, 669, gh_fit(b, 1.4f, 284), GOLD);
    /* you: the money, how snug */
    gh_panel(24, 650, 250, 60); snprintf(b, sizeof b, "$%d", c->money); TXT(b, 38, 682, 2.8f, LEAF); { static const char *const HOW[5] = { "A BIT CHILLY", "ALL RIGHT", "COMFORTABLE", "SNUG", "AS SNUG AS IT GETS" }; const int k = c->snug / 200 > 4 ? 4 : c->snug / 200; gh_bar(38, 658, 222, 16, (float)c->snug / 1000.0f, 0.93f, 0.55f, 0.32f, HOW[k]); }
    if (city) {
        char under[48]; const int out_ = city->isles && hero->x > (float)((city->coast + 1) * city->pitch); static float reach = 260.0f; const int home = c->here == c->home.id && r->isles.at; const float want = c->town.has && r->isles.at == c->town.q.id ? 210.0f : home ? 170.0f : out_ ? 560.0f : 260.0f; reach += (want - reach) * 0.06f; if (fabsf(want - reach) < 2.0f) reach = want;
        gh_map_begin(city, hero->x, hero->z, hero->yaw, reach);
        for (int k = 0; k < city->pickup_count; k++) if (!city->pickups[k].taken && city->pickups[k].kind != BIGO_PICKUP_LAUNCHER) gh_map_dot(city->pickups[k].x, city->pickups[k].z, 1.8f, 0.85f, 0.66f, 0.36f, 0);
        if (c->has_home) { static const float RGB_[SNUG_SPOTS][3] = { { 0.95f, 0.70f, 0.35f }, { 0.95f, 0.45f, 0.25f }, { 0.60f, 0.90f, 0.50f }, { 0.98f, 0.95f, 0.85f }, { 0.65f, 0.75f, 0.95f }, { 0.55f, 0.60f, 0.90f }, { 0, 0, 0 } }; if (home) for (int k = 0; k < SNUG_SPOT_SEAT; k++) { float x, y, z; bigo_cozy_spot(&c->home, k, &x, &y, &z); gh_map_dot(x, z, 3.4f, RGB_[k][0], RGB_[k][1], RGB_[k][2], 0); } else gh_map_dot(c->home.x, c->home.z, 5.0f, 1.0f, 0.72f, 0.38f, 1);      /* the way home */
            { const BigoIsle *k = bigo_isle(city, -1, 0); if (k) gh_map_dot(k->x, k->z, 4.6f, 0.86f, 0.46f, 0.34f, 1); }      /* the skate park, from wherever you are */
            if (home && c->home.slab) gh_map_dot(c->home.skx, c->home.skz, 4.2f, 0.72f, 0.74f, 0.76f, 0);      /* the slab */
            if (c->town.has) { const BigoIsle *k = &c->town.q; if (r->isles.at == k->id) { static const float M[3][5] = { { 0, 30, 0.95f, 0.70f, 0.35f }, { 0, -30, 0.60f, 0.90f, 0.50f }, { 24, -13, 0.98f, 0.95f, 0.85f } }; for (int e = 0; e < 3; e++) gh_map_dot(k->pad[0].x + M[e][0], k->pad[0].z + M[e][1], 3.6f, M[e][2], M[e][3], M[e][4], 0); for (int i = 0; i < TOWN_FOLK && c->town.there; i++) if (c->town.t.of[i].on) { const int has = bigo_town_run_wants(c, i) >= 0; gh_map_dot(c->town.body[i].x, c->town.body[i].z, has ? 3.0f : 2.2f, has ? 1.0f : 0.95f, has ? 0.82f : 0.62f, has ? 0.36f : 0.66f, 0); } } else gh_map_dot(k->x, k->z, 5.0f, 0.98f, 0.84f, 0.46f, 1); }
            if (c->folk_there) for (int i = 0; i < SNUG_FOLK; i++) gh_map_dot(c->folk[i].x, c->folk[i].z, 2.6f, 1.0f, 0.55f, 0.62f, 0); }
        for (int k = 0; k < r->isles.bottles; k++) gh_map_dot(r->isles.bottle[k].x, r->isles.bottle[k].z, 2.4f, 0.45f, 1.0f, 0.62f, 0);
        if (bigo_treasure_mapped(&r->isles)) gh_map_x(r->isles.map_x, r->isles.map_z, 6.5f, 0.95f, 0.16f, 0.10f); else if (r->isles.at && !bigo_treasure_done(&r->isles, r->isles.at) && hypotf(r->isles.x - hero->x, r->isles.z - hero->z) < 90.0f) gh_map_x(r->isles.x, r->isles.z, 6.0f, 0.95f, 0.16f, 0.10f);
        const BigoIsle *isle = out_ ? bigo_isle_near(city, hero->x, hero->z) : NULL; if (isle) { BigoIsle q = *isle; bigo_isle_name(&q, under, (int)sizeof under); } else snprintf(under, sizeof under, "%s", bigo_city_district_name(bigo_city_district_of(city, bigo_city_block_of(city, hero->x), bigo_city_block_of(city, hero->z)))); gh_map_end(under);
    }
    track(r);
    if (c->town.lesson < snug_lessons() && !c->asleep_ms && !c->town.sail && now - r->start_ms > 1200u) {      /* the first days: one thing at a time, and who shows you */
        const int k = c->town.lesson, of = snug_lesson_of(k); char who[64]; if (of > 1) snprintf(who, sizeof who, "%s SHOWS YOU    %d OF %d", snug_folk_name(snug_lesson_who(k)), c->town.lesson_n, of); else snprintf(who, sizeof who, "%s SHOWS YOU", snug_folk_name(snug_lesson_who(k)));
        const char *say = snug_lesson_do(k); const float z = 1.8f, w = fmaxf(gh_text_w(say, z), gh_text_w(who, 1.5f)) + 40.0f, x = 640 - w * 0.5f; gh_rect(x, 596, w, 52, 0.07f, 0.05f, 0.04f, 0.72f); gh_rect(x, 596, 4, 52, GOLD[0], GOLD[1], GOLD[2], 0.9f); TXTC(who, 640, 628, 1.5f, GOLD); TXTC(say, 640, 606, z, INK);
    }
    if (r->isles.at && city && city->isles) { const int shown = (int)(now - r->isles.at_ms); const BigoIsle *q = shown >= 0 && shown < 3400 && now - r->start_ms > 1500u ? bigo_isle(city, r->isles.a, r->isles.b) : NULL; if (q) { BigoIsle k = *q; char name[48]; bigo_isle_name(&k, name, (int)sizeof name); gh_rect(390, 552, 500, 90, 0.05f, 0.04f, 0.03f, 0.42f); TXTC(name, 640, 602, 4.0f, INK); if (c->town.has && k.kind == BIGO_ISLE_TOWN) { snprintf(b, sizeof b, "%d PEOPLE LIVE HERE", c->town.t.people); TXTC(b, 640, 562, 1.9f, GOLD); } else TXTC(r->isles.a == 0 && r->isles.b == 0 ? "HOME" : bigo_isle_label(k.kind), 640, 562, 1.9f, GOLD); } }
    if (now < r->toast_until_ms) TXTC(r->toast, 640, 520, gh_fit(r->toast, 2.2f, 820), GOLD);
    /* what you have just come by */
    if (c->got >= 0 && c->got_ms && now - c->got_ms < 2400u) { const float t = (float)(now - c->got_ms), x = 640 + 130, y = 380 + fminf(16.0f, t * 0.05f); if (c->got_n > 1) snprintf(b, sizeof b, "+%d %s%s", c->got_n, c->got_fine ? "FINE " : "", snug_good_name(c->got)); else snprintf(b, sizeof b, "+ %s%s", c->got_fine ? "FINE " : "", snug_good_name(c->got)); const float w = gh_text_w(b, 2.0f) + 60.0f; gh_rect(x, y, w, 36, 0.10f, 0.08f, 0.06f, 0.70f); picture(c->got, x + 22, y + 18, 30, (float)(now % 6000u) * 0.06f); TXT(b, x + 46, y + 12, 2.0f, c->got_fine ? GOLD : INK); }
    if (c->work && c->work_until > c->work_ms) { gh_rect(560, 318, 160, 10, 0, 0, 0, 0.55f); gh_rect(562, 320, 156.0f * fminf(1.0f, (float)(now - c->work_ms) / (float)(c->work_until - c->work_ms)), 6, GOLD[0], GOLD[1], GOLD[2], 0.95f); }
    if (r->isles.dig_ms) { gh_rect(560, 318, 160, 10, 0, 0, 0, 0.55f); gh_rect(562, 320, 156.0f * fminf(1.0f, (float)(now - r->isles.dig_ms) / (float)isle_dig_ms()), 6, GOLD[0], GOLD[1], GOLD[2], 0.95f); }
    if (c->line == SNUG_FLOAT_BITES) TXTC("SOMETHING IS ON", 640, 430, 3.0f, GOLD);
    /* somebody speaks */
    if (c->speaker && now < c->words_until) {      /* and what you could say to that */
        const float w = SAYS_W, x = 640 - w * 0.5f; char say[3][64]; int says_ = 0; for (int k = 0; k < 3; k++) { bigo_cozy_choice(&c->minds, k, say[k], (int)sizeof say[k]); says_ += c->minds.pick_of == c->speaker && say[k][0]; }
        const int n = (int)(gh_text_w(c->words, 1.9f) / (w - 60.0f)) + 1; const float bar = says_ ? 44.0f : 0.0f, h = 50.0f + 23.0f * (float)(n > 4 ? 5 : n) + bar, y = bigo_client_touch ? 306 : 218; const int i = c->speaker - 1;
        gh_panel(x, y, w, h); gh_rect(x + 3, y + 3, w - 6, h - 6, 0.13f, 0.10f, 0.08f, 0.75f); const int who = c->speaker - TOWN_SPEAKS, town = who >= 0 && who < TOWN_FOLK; char nm[64]; if (town) { bigo_town_name(&c->town.t, c->town.t.of[who].serial, 1, nm, sizeof nm); snprintf(b, sizeof b, "%s, %s", nm, town_trade_name(c->town.t.of[who].trade)); for (char *p = b; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32); }
        TXT(town ? b : snug_folk_name(i), x + 20, y + h - 26, 2.2f, GOLD); for (int k = 0; k < 5; k++) heart(x + w - 118 + 20.0f * (float)k, y + h - 28, 15, town ? c->town.t.of[who].you > k * 20 : c->minds.still ? c->hearts[i] > k * 4 : c->met[i] && k <= bigo_cozy_level(&c->minds, i)); wrap(c->words, x + 20, y + h - 50, 1.9f, w - 44, INK, 23);
        if (says_) {
            float at = x + 18.0f, room = (w - 36.0f - 20.0f) / 3.0f; g_says_y = y + 12.0f; g_says_ms = now | 1u;
            for (int k = 0; k < 3; k++) { g_says_w[k] = say[k][0] ? room : 0; if (!say[k][0]) continue; gh_rect(at, g_says_y, room, 32, 0.24f, 0.18f, 0.13f, 0.98f); float tx = at + 12.0f; char key[2] = { (char)('1' + k), 0 };
                if (pad_menu_kind()) { static const int B[3] = { 13, 14, 2 }; gh_text(pad_sign(B[k]), at + 8, g_says_y + 9, 1.9f, 1, 1, 1); tx = at + 36.0f; } else if (!bigo_client_touch) { gh_rect(at + 5, g_says_y + 5, 22, 22, GOLD[0], GOLD[1], GOLD[2], 1); gh_text_c(key, at + 16, g_says_y + 9, 1.9f, 0.06f, 0.04f, 0.02f); tx = at + 35.0f; }
                TXT(say[k], tx, g_says_y + 9, gh_fit(say[k], 1.8f, room - (tx - at) - 8.0f), INK); at += room + 10.0f; }
        }
    }
    /* what they say to each other: you happen to hear it. Smaller, to one side, and gone in a moment */
    if (c->minds.heard_ms && now < c->minds.heard_until && !c->asleep_ms) { const float w = 330; int lines = (int)(gh_text_w(c->minds.heard, 1.6f) / (w - 44.0f)) + 1; if (lines > 6) lines = 6; const float h = 20.0f + 20.0f * (float)lines; gh_rect(24, 636 - h, w, h, 0.07f, 0.05f, 0.04f, 0.72f); gh_rect(24, 636 - h, 4, h, GOLD[0], GOLD[1], GOLD[2], 0.8f); wrap(c->minds.heard, 40, 636 - 24, 1.6f, w - 28, INK, 20); }
    if (c->town.sail) { const float t = (float)(now - c->town.sail_ms), a = t < 800.0f ? t / 800.0f : fmaxf(0.0f, 1.0f - (t - 1700.0f) / 600.0f); gh_rect(0, 0, 1280, 720, 0.03f, 0.05f, 0.09f, a > 1 ? 1 : a); if (a > 0.6f) TXTC(c->town.sail % 10 == 1 ? "TO COZYTOWN" : "HOME", 640, 360, 4.0f, INK); }
    else if (!c->asleep_ms) {
        if (c->say[0] && !hero->in_vehicle) { bigo_story_prompt(c->say, now); }
        if (c->kind_say[0] && !hero->in_vehicle && !c->work && !c->line) { const float w = gh_text_w(c->kind_say, 1.8f), x = 640 - (w + 34) * 0.5f, y = 146; gh_rect(x - 6, y - 5, w + 46, 26, 0.05f, 0.04f, 0.03f, 0.6f); if (pad_menu_kind()) gh_text_c(pad_sign(11), x + 10, y + 2, 1.9f, 1, 1, 1); else { gh_rect(x, y - 2, 20, 20, 0.95f, 0.55f, 0.62f, 1); gh_text_c("Q", x + 10, y + 2, 1.9f, 0.08f, 0.02f, 0.03f); } TXT(c->kind_say, x + 28, y + 2, 1.8f, INK); }
        const float x = gh_slots_x(4); gh_slot(x, GH_SLOT_Y, pad_or(12, "B"), GH_ICON_CASE, 0, 0, 1, 0.95f, 0.72f, 0.40f); gh_slot(x + 54, GH_SLOT_Y, pad_or(3, "E"), GH_ICON_HAND, 0, 0, c->act != 0, 1.0f, 0.82f, 0.36f); gh_slot(x + 108, GH_SLOT_Y, pad_or(11, "Q"), GH_ICON_HEAL, 0, 0, c->kindly != 0, 0.95f, 0.50f, 0.58f); gh_slot(x + 162, GH_SLOT_Y, pad_or(10, "H"), GH_ICON_BOARD, 0, 0, r->skate.on || hero->swims != 2, r->skate.on ? 1.0f : 0.62f, r->skate.on ? 0.80f : 0.72f, r->skate.on ? 0.36f : 0.80f);
    } else { const float t = (float)(now - c->asleep_ms), a = t < 1300.0f ? t / 1300.0f : fmaxf(0.0f, 1.0f - (t - 1500.0f) / 1000.0f); gh_rect(0, 0, 1280, 720, 0.03f, 0.03f, 0.08f, a > 1 ? 1 : a); if (a > 0.6f) TXTC(c->turned ? WEEK[(c->day + 6) % 7] : "GOOD NIGHT", 640, 360, 4.0f, INK); }
}
