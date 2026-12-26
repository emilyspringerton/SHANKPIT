/* bigo_heli_draw.c -- see bigo_heli_draw.h. The boxes a shot meets are bigo_heli.c's SHAPE; this hangs a machine on them. */
#include "bigo_heli_draw.h"
#include "bigo_squad_draw.h"
#include "ink_model.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

int heli_gun_wind_ms(int level); int heli_missile_u(void); int heli_spot_u(void); int heli_smoke_pct(void); int heli_fire_pct(void);      /* PARENA */

typedef const float Rgb[3];
static Rgb HULL = { 0.13f, 0.14f, 0.17f }, PANEL = { 0.18f, 0.19f, 0.22f }, DARK = { 0.09f, 0.09f, 0.10f }, STEEL = { 0.46f, 0.48f, 0.52f }, GUN = { 0.26f, 0.27f, 0.29f }, GLASS = { 0.20f, 0.34f, 0.42f }, RED = { 0.70f, 0.10f, 0.08f }, PALE = { 0.80f, 0.80f, 0.82f }, SOOT = { 0.07f, 0.065f, 0.06f };
static float g_l = 1.0f; static int g_burnt;
#define CELLS(s, f, b, c) ((InkCells){ (unsigned char)(s), (unsigned char)(f), (unsigned char)(b), (unsigned char)(c) })
static const float *paint(Rgb c) { return g_burnt ? SOOT : c; }
/* lying along z; and standing on y */
static void rod(float x, float y, float z0, float z1, float w0, float h0, float w1, float h1, float oy, float cut, int side, int top, Rgb c) { ink_light(g_l); ink_bar(2, x, y, z0, z1, w0, h0, w1, h1, 0, oy, cut, CELLS(side, top, side, INK_GREASE), paint(c)); }
static void post(float x, float z, float y0, float y1, float w0, float d0, float w1, float d1, float oz, float cut, int side, Rgb c) { ink_light(g_l); ink_bar(1, x, z, y0, y1, w0, d0, w1, d1, 0, oz, cut, CELLS(side, side, side, INK_GREASE), paint(c)); }
static void lamp(float x, float y, float z, float s, float r, float g, float b) { if (ink_in_hull() || g_burnt) return; ink_light(-1.0f); ink_box(x, y, z, s, s, s, INK_GREASE, r, g, b); ink_light(g_l); }

static void hull(const BigoHeli *g, unsigned now_ms, int far_) {
    int wreck = g->state == HELI_WRECK;
    rod(0, 0.1f, -4.6f, 3.2f, 4.4f, 4.6f, 5.2f, 5.0f, 0, 0.42f, INK_BODYWORK, INK_BODYWORK, HULL);                       /* the cabin */
    rod(0, 0.0f, 3.1f, 7.4f, 5.0f, 4.6f, 2.2f, 1.9f, -0.9f, 0.45f, INK_BODYWORK, INK_BODYWORK, HULL);                    /* the nose */
    rod(0, 0.95f, 3.0f, 6.0f, 4.7f, 2.9f, 2.7f, 1.0f, -0.55f, 0.40f, INK_GLASS, INK_GLASS, GLASS);                       /* its glass */
    rod(0, 2.9f, -4.8f, 1.8f, 2.6f, 1.6f, 3.0f, 2.0f, 0.1f, 0.40f, INK_LOUVRE, INK_LOUVRE, PANEL);                       /* the engines, over it */
    for (int s = -1; s <= 1; s += 2) {
        rod((float)s * 1.25f, 2.8f, 1.7f, 2.6f, 1.1f, 1.2f, 1.0f, 1.0f, 0, 0.9f, INK_GREASE, INK_GREASE, DARK);
        if (!far_) { rod((float)s * 2.52f, 0.7f, -1.6f, 1.9f, 0.16f, 2.3f, 0.16f, 2.3f, 0, 0.1f, INK_GLASS, INK_GLASS, GLASS); rod((float)s * 2.56f, -1.3f, -4.0f, 2.8f, 0.12f, 0.34f, 0.12f, 0.34f, 0, 0, INK_BODYWORK, INK_BODYWORK, PALE); }
        rod((float)s * 3.6f, -0.9f, -1.0f, 1.2f, 2.4f, 0.34f, 2.4f, 0.34f, 0, 0.2f, INK_FRAME, INK_FRAME, PANEL);                                    /* a stub of a wing, and what hangs under it */
        rod((float)s * 4.6f, -1.5f, -2.2f, 2.2f, 1.7f, 1.7f, 1.7f, 1.7f, 0, 1.0f, INK_FRAME, INK_FRAME, GUN);
        if (!far_ && !wreck) for (int k = 0; k < 4; k++) rod((float)s * 4.6f + (k & 1 ? 0.40f : -0.40f), -1.5f + (k & 2 ? 0.40f : -0.40f), 2.1f, 3.0f, 0.50f, 0.50f, 0.16f, 0.16f, 0, 1.0f, INK_PAINT, INK_PAINT, RED);
        for (int k = 0; k < 2; k++) post((float)s * 2.0f, k ? 1.9f : -2.6f, -4.0f, -1.9f, 0.30f, 0.30f, 0.30f, 0.30f, 0, 0.5f, INK_RAM, DARK);                /* skids */
        rod((float)s * 2.6f, -4.1f, -4.6f, 4.2f, 0.42f, 0.42f, 0.42f, 0.42f, 0, 1.0f, INK_RAM, INK_RAM, STEEL); rod((float)s * 2.6f, -4.1f, 4.1f, 5.3f, 0.42f, 0.42f, 0.34f, 0.34f, 0.7f, 1.0f, INK_RAM, INK_RAM, STEEL);
    }
    if (!wreck) {
        rod(0, 0.7f, -15.2f, -4.4f, 0.95f, 1.0f, 2.3f, 2.5f, 0.0f, 0.55f, INK_BODYWORK, INK_BODYWORK, HULL);              /* the boom, the fin, the tail plane */
        post(0, -16.0f, 0.2f, 5.0f, 0.40f, 2.4f, 0.34f, 1.5f, -0.9f, 0.2f, INK_BODYWORK, HULL); post(0, -16.0f, -1.3f, 0.6f, 0.30f, 1.0f, 0.40f, 1.9f, 0.3f, 0.2f, INK_BODYWORK, HULL);
        rod(0, 0.9f, -13.9f, -12.5f, 5.4f, 0.24f, 5.4f, 0.24f, 0, 0.1f, INK_FRAME, INK_FRAME, PANEL);
        for (int s = -1; s <= 1; s += 2) post((float)s * 2.7f, -13.2f, 0.2f, 1.7f, 0.20f, 1.3f, 0.20f, 1.0f, 0, 0.1f, INK_FRAME, RED);
        lamp(0, 5.2f, -17.0f, 0.36f, (now_ms / 500u) & 1u ? 1.0f : 0.25f, 0.06f, 0.05f);
        lamp(2.9f, -0.9f, 1.2f, 0.26f, 0.15f, 1.0f, 0.3f); lamp(-2.9f, -0.9f, 1.2f, 0.26f, 1.0f, 0.12f, 0.1f);
    } else rod(0, 0.4f, -9.0f, -4.4f, 1.5f, 1.3f, 2.3f, 2.5f, 0, 0.55f, INK_BODYWORK, INK_BODYWORK, HULL);
    post(0, -0.9f, 3.6f, 5.6f, 1.0f, 1.0f, 0.62f, 0.62f, 0, 0.8f, INK_RAM, STEEL); post(0, -0.9f, 5.4f, 6.1f, 1.7f, 1.7f, 1.3f, 1.3f, 0, 0.9f, INK_FRAME, GUN);
    /* the lamp under its nose */
    post(0.0f, 6.4f, -2.2f, -1.3f, 0.9f, 0.9f, 1.0f, 1.0f, 0, 0.8f, INK_FRAME, GUN); if (g->lit) lamp(0, -2.3f, 6.5f, 0.6f, 1.0f, 0.97f, 0.85f);
}
/* the gun hangs in a ring under the nose, and looks where its fire falls */
static void gatling(const BigoHeli *g, unsigned now_ms) {
    float at[3]; bigo_heli_muzzle(g, at); float dx = g->aim_x - at[0], dy = g->aim_y - at[1], dz = g->aim_z - at[2], h = sqrtf(dx * dx + dz * dz), yaw = g->act == HELI_GUN ? atan2f(dx, dz) * 57.29578f : g->yaw, pit = g->act == HELI_GUN ? atan2f(-dy, h) * 57.29578f : 14.0f + g->pitch;
    int t = (int)(now_ms - g->act_ms), wind = heli_gun_wind_ms(g->level), on = g->act == HELI_GUN, firing = on && t > wind;
    glPushMatrix(); glTranslatef(at[0], at[1], at[2]); glRotatef(yaw, 0, 1, 0); glRotatef(pit, 1, 0, 0);
    rod(0, 0.1f, -1.5f, 0.7f, 1.2f, 1.3f, 1.2f, 1.2f, 0, 0.6f, INK_FRAME, INK_FRAME, GUN);
    glPushMatrix(); glRotatef(on ? (float)(now_ms % 100000u) * (firing ? 1.9f : 0.3f + 1.6f * (float)t / (float)wind) : 0.0f, 0, 0, 1);
    for (int k = 0; k < 6; k++) { float a = 1.0472f * (float)k; rod(0.36f * sinf(a), 0.36f * cosf(a), 0.6f, 4.4f, 0.24f, 0.24f, 0.22f, 0.22f, 0, 1.0f, INK_RAM, INK_RAM, DARK); }
    rod(0, 0, 2.2f, 2.5f, 1.15f, 1.15f, 1.15f, 1.15f, 0, 1.0f, INK_FRAME, INK_FRAME, STEEL); rod(0, 0, 3.9f, 4.2f, 1.1f, 1.1f, 1.1f, 1.1f, 0, 1.0f, INK_FRAME, INK_FRAME, STEEL); glPopMatrix();
    if (firing && (now_ms / 40u) & 1u && !ink_in_hull()) { float f = 1.5f + 0.4f * (float)((now_ms / 40u * 7u) % 5u); ink_light(-1.0f); ink_box(0, 0, 5.2f, f * 0.7f, f * 0.7f, f * 1.3f, INK_GREASE, 1.0f, 0.85f, 0.35f); ink_box(0, 0, 5.0f, f * 1.7f, f * 0.3f, f * 0.3f, INK_GREASE, 1.0f, 0.6f, 0.15f); ink_box(0, 0, 5.0f, f * 0.3f, f * 1.7f, f * 0.3f, INK_GREASE, 1.0f, 0.6f, 0.15f); ink_light(g_l); }
    glPopMatrix();
}
static void missile(const HeliBolt *b, unsigned now_ms) {
    float u = (float)(int)(now_ms - b->t0) / (float)(int)(b->t1 - b->t0), dx = b->to_x - b->x0, dz = b->to_z - b->z0, vy = b->to_y - b->y0 - 9.0f * (1.0f - 2.0f * u) / (0.25f + 1.5f * u), h = sqrtf(dx * dx + dz * dz), f = 1.0f + 0.5f * (float)((now_ms / 35u * 5u) % 4u);
    glPushMatrix(); glTranslatef(b->x, b->y, b->z); glRotatef(atan2f(dx, dz) * 57.29578f, 0, 1, 0); glRotatef(atan2f(-vy, h) * 57.29578f, 1, 0, 0);
    rod(0, 0, -1.7f, 1.4f, 0.62f, 0.62f, 0.62f, 0.62f, 0, 1.0f, INK_PAINT, INK_PAINT, PALE); rod(0, 0, 1.4f, 2.4f, 0.62f, 0.62f, 0.12f, 0.12f, 0, 1.0f, INK_PAINT, INK_PAINT, RED);
    rod(0, 0, -1.8f, -0.9f, 1.9f, 0.10f, 1.3f, 0.10f, 0, 0, INK_FRAME, INK_FRAME, GUN); rod(0, 0, -1.8f, -0.9f, 0.10f, 1.9f, 0.10f, 1.3f, 0, 0, INK_FRAME, INK_FRAME, GUN);
    if (!ink_in_hull()) { ink_light(-1.0f); ink_box(0, 0, -2.2f - f * 0.6f, 0.6f, 0.6f, f * 1.6f, INK_GREASE, 1.0f, 0.75f, 0.30f); ink_box(0, 0, -2.0f, 1.0f, 1.0f, 0.7f, INK_GREASE, 1.0f, 0.95f, 0.7f); ink_light(g_l); }
    glPopMatrix();
}
static void all_of_it(const BigoHeli *g, unsigned now_ms, int far_) {
    if (g->state != HELI_NONE) {
        glPushMatrix(); glTranslatef(g->x, g->y, g->z); glRotatef(g->yaw, 0, 1, 0); glRotatef(g->pitch, 1, 0, 0); glRotatef(g->bank, 0, 0, 1); hull(g, now_ms, far_); glPopMatrix();
        if (g->state != HELI_WRECK) gatling(g, now_ms);
    }
    for (int k = 0; k < HELI_BOLTS; k++) if (g->bolt[k].on) missile(&g->bolt[k], now_ms);
}
void bigo_heli_draw(const BigoHeli *g, unsigned now_ms) {
    int any = g->state != HELI_NONE; for (int k = 0; k < HELI_BOLTS; k++) any |= g->bolt[k].on; if (!any) return;
    glPushMatrix(); glTranslatef(g->x, g->y, g->z); float eye[16]; glGetFloatv(GL_MODELVIEW_MATRIX, eye); glPopMatrix(); float d = sqrtf(eye[12] * eye[12] + eye[13] * eye[13] + eye[14] * eye[14]); int far_ = d > 170.0f;
    g_burnt = g->state == HELI_WRECK; g_l = g->state == HELI_WRECK ? 0.6f : now_ms - g->hurt_ms < 90u ? 1.25f : 1.0f;
    ink_begin(INK_SHEET_RIG, g_l); ink_square(far_);
    float w = 0.10f + 0.0016f * d; glColor3f(g->act == HELI_GUN || g->act == HELI_MISSILES ? 0.75f : 0.30f, 0.05f, 0.04f); if (g_burnt) glColor3f(0.03f, 0.03f, 0.03f);
    glDepthMask(GL_FALSE); ink_hull(1, w > 0.6f ? 0.6f : w); ink_square(1); all_of_it(g, now_ms, 1); ink_hull(0, 0); ink_square(far_); glDepthMask(GL_TRUE);
    all_of_it(g, now_ms, far_); ink_square(0); ink_end();
}

/* ---- on the ground, and in the air round it ---- */
static void disc(float r, float a, int blades, float turn) {
    glBegin(GL_TRIANGLE_FAN); glColor4f(0.05f, 0.05f, 0.06f, a * 0.4f); glVertex3f(0, 0, 0); glColor4f(0.05f, 0.05f, 0.06f, a); for (int i = 0; i <= 32; i++) { float t = 0.19635f * (float)i; glVertex3f(sinf(t) * r, 0, cosf(t) * r); } glEnd();
    glBegin(GL_TRIANGLES); for (int k = 0; k < blades; k++) { float t = turn + 6.2831853f * (float)k / (float)blades; glColor4f(0.04f, 0.04f, 0.05f, a * 3.4f > 0.9f ? 0.9f : a * 3.4f); glVertex3f(0, 0.02f, 0); glVertex3f(sinf(t) * r, 0.02f, cosf(t) * r); glColor4f(0.04f, 0.04f, 0.05f, 0.0f); glVertex3f(sinf(t - 0.42f) * r, 0.02f, cosf(t - 0.42f) * r); } glEnd();
}
void bigo_heli_draw_air(const BigoHeli *g, const BigoCity *c, float dark, unsigned now_ms) {
    int any = g->state != HELI_NONE; for (int k = 0; k < HELI_BOLTS; k++) any |= g->bolt[k].on; if (!any) return;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); bigo_puffs_begin();
    const BigoCity *lie = c && c->built ? c : NULL;
    for (int k = 0; k < HELI_BOLTS; k++) {      /* a missile: its ring closes while it comes, and its smoke hangs behind it */
        const HeliBolt *b = &g->bolt[k]; if (!b->on) continue;
        float u = (float)(int)(now_ms - b->t0) / (float)(int)(b->t1 - b->t0), rad = (float)heli_missile_u(), blink = 0.72f + 0.28f * sinf((float)now_ms * 0.035f); u = u < 0 ? 0 : u > 1 ? 1 : u;
        const BigoCity *on = lie && fabsf(bigo_city_ground_y(lie, b->to_x, b->to_z) - b->to_y) < 3.0f ? lie : NULL;
        bigo_ground_band(on, b->to_x, b->to_z, b->to_y, 0.0f, rad, 0.32f, 0.32f, 1.0f, 0.12f, 0.05f, (0.08f + 0.40f * u) * blink, (0.16f + 0.40f * u) * blink);
        bigo_ground_band(on, b->to_x, b->to_z, b->to_y, rad, rad + 0.8f, 0.38f, 0.38f, 1.0f, 0.75f, 0.2f, 0.95f, 0.95f);
        { float close_ = rad * (2.4f - 1.4f * u); bigo_ground_band(on, b->to_x, b->to_z, b->to_y, close_, close_ + 0.7f, 0.38f, 0.38f, 1.0f, 0.3f, 0.1f, 0.85f, 0.85f); }
        for (int i = 1; i <= 14; i++) { float v = u - 0.028f * (float)i; if (v <= 0) break; float e = v * (0.25f + 0.75f * v), s = 9.0f * v * (1.0f - v), age = (float)i / 14.0f; bigo_puff(b->x0 + (b->to_x - b->x0) * e, b->y0 + (b->to_y - b->y0) * e - s + 1.2f * age, b->z0 + (b->to_z - b->z0) * e, 0.7f + 1.9f * age, 0.80f, 0.79f, 0.77f, 0.55f * (1.0f - age)); }
    }
    if (g->act == HELI_GUN && g->state == HELI_FIGHTS) {      /* where its fire is falling: BIG RIG's ring */
        int t = (int)(now_ms - g->act_ms), wind = heli_gun_wind_ms(g->level), firing = t > wind; float r = firing ? 3.8f : 6.0f - 2.2f * (float)t / (float)wind;
        bigo_ground_band(lie, g->aim_x, g->aim_z, g->aim_y, 0.0f, r, 0.34f, 0.34f, 1.0f, firing ? 0.2f : 0.6f, 0.05f, 0.08f, firing ? 0.34f : 0.16f);
        bigo_ground_band(lie, g->aim_x, g->aim_z, g->aim_y, r, r + 0.55f, 0.4f, 0.4f, 1.0f, firing ? 0.35f : 0.8f, 0.1f, 0.95f, 0.95f);
        if (firing) for (int k = 0; k < 5; k++) { unsigned q = now_ms / 70u + (unsigned)k; float a = (float)(q * 2654435761u >> 22) * 0.00614f, w = (float)((q * 40503u >> 3) & 63u) * 0.045f, up = (float)((now_ms + (unsigned)k * 14u) % 70u) / 70.0f; bigo_puff(g->aim_x + sinf(a) * w, g->aim_y + 0.6f + 3.4f * up, g->aim_z + cosf(a) * w, 0.6f + 1.3f * up, 0.66f, 0.62f, 0.56f, 0.75f * (1.0f - up)); }
    }
    if (g->lit) {      /* its light */
        float r = (float)heli_spot_u(), at[3], a = 0.05f + 0.17f * dark, ox, oz, l; bigo_heli_muzzle(g, at); at[1] += 0.8f; ox = g->spot_x - at[0]; oz = g->spot_z - at[2]; l = sqrtf(ox * ox + oz * oz) + 0.01f; (void)l;
        bigo_ground_band(lie, g->spot_x, g->spot_z, g->spot_y, 0.0f, r, 0.25f, 0.25f, 1.0f, 0.97f, 0.80f, a * 1.9f, a * 1.1f); bigo_ground_band(lie, g->spot_x, g->spot_z, g->spot_y, r, r + 1.6f, 0.25f, 0.25f, 1.0f, 0.97f, 0.80f, a * 1.1f, 0.0f);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE); glBegin(GL_TRIANGLE_FAN); glColor4f(1.0f, 0.97f, 0.82f, a * 1.1f); glVertex3f(at[0], at[1], at[2]); glColor4f(1.0f, 0.97f, 0.82f, a * 0.10f); for (int i = 0; i <= 28; i++) { float t = 0.2243995f * (float)i; glVertex3f(g->spot_x + sinf(t) * r, g->spot_y + 0.3f, g->spot_z + cosf(t) * r); } glEnd(); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    float share = g->max_hp > 0 ? (float)g->hp * 100.0f / (float)g->max_hp : 100.0f; int down = g->state == HELI_FALLS || g->state == HELI_WRECK, fire = down || share < (float)heli_fire_pct();
    if (down || share < (float)heli_smoke_pct()) {
        float back = g->state == HELI_WRECK ? 0.0f : 13.0f, bx = -sinf(g->yaw * 0.0174533f), bz = -cosf(g->yaw * 0.0174533f), age = g->state == HELI_WRECK ? 1.0f - (float)(now_ms - g->dead_ms) / 45000.0f : 1.0f; age = age < 0.15f ? 0.15f : age;
        for (int i = 0; i < 13; i++) {
            float u = fmodf((float)now_ms * 0.0009f + (float)i / 13.0f, 1.0f), sway = sinf(u * 6.0f + (float)i * 2.1f) * 1.8f * u, x = g->x + bx * (1.0f + back * u) + sway, y = g->y + 3.2f + (g->state == HELI_WRECK ? 26.0f : 9.0f) * u, z = g->z + bz * (1.0f + back * u) + sway * 0.6f, k = 0.10f + 0.10f * u;
            if (fire && u < 0.20f) { bigo_puff(x, y - 1.0f, z, 2.1f - 4.0f * u, 1.0f, 0.58f - 1.2f * u, 0.12f, 0.92f * age); continue; }
            bigo_puff(x, y, z, 1.2f + 4.6f * u, k, k, k + 0.01f, (fire ? 0.62f : 0.42f) * (1.0f - u) * age);
        }
    }
    if (g->state != HELI_NONE && g->state != HELI_WRECK) {      /* what turns */
        float turn = (float)(now_ms % 100000u) * (g->state == HELI_FALLS ? 0.011f : 0.031f);
        glPushMatrix(); glTranslatef(g->x, g->y, g->z); glRotatef(g->yaw, 0, 1, 0); glRotatef(g->pitch, 1, 0, 0); glRotatef(g->bank, 0, 0, 1);
        glPushMatrix(); glTranslatef(0, 5.9f, -0.9f); disc(15.5f, 0.15f, 4, turn); glPopMatrix();
        glPushMatrix(); glTranslatef(0.75f, 3.6f, -16.6f); glRotatef(90.0f, 0, 0, 1); disc(2.9f, 0.24f, 3, turn * 2.3f); glPopMatrix(); glPopMatrix();
    }
    glPopAttrib();
}
