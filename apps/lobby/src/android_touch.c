/* android_touch.c -- see android_touch.h. Plumbing around PARENA's touch_rules. */
#include "android_touch.h"
#include "../../../packages/simulation/touch_rules.h"
#include "../../../packages/simulation/level_manager_rules.h"
#include "level_shell.h"
#include <SDL2/SDL_opengl.h>
#include <string.h>
#include <math.h>

#define LOOK_SENS_PERMILLE 1400   /* touch is coarser than a mouse; the rules clamp the per-event result */

typedef struct { int active; SDL_FingerID id; float x0, y0, x, y; } Finger;
static Finger g_stick, g_look;
static SDL_FingerID g_fire_id, g_jump_id, g_crouch_id, g_use_id;
static int g_fire, g_jump, g_crouch, g_use;
static Uint8 g_keys[SDL_NUM_SCANCODES];

static int in_game(void) { return SDL_GetRelativeMouseMode() == SDL_TRUE; }

/* a real key press/release, as a keyboard would send it (the USE button is the F key: the arcade cabinet etc.) */
static void push_key(SDL_Keycode sym, SDL_Scancode sc, int down) {
    SDL_Event k; SDL_zero(k);
    k.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    k.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    k.key.keysym.sym = sym; k.key.keysym.scancode = sc;
    SDL_PushEvent(&k);
}

static void recompute_keys(int w, int h) {
    int r = touch_stick_radius_px(w < h ? w : h);
    int ax = 0, ay = 0;
    if (g_stick.active) {
        ax = touch_stick_axis_permille((int)((g_stick.x - g_stick.x0) * w), r);
        ay = touch_stick_axis_permille((int)((g_stick.y - g_stick.y0) * h), r);
    }
    memset(g_keys, 0, sizeof g_keys);
    g_keys[SDL_SCANCODE_D] = (Uint8)touch_axis_key_down(ax, 1);
    g_keys[SDL_SCANCODE_A] = (Uint8)touch_axis_key_down(ax, 0);
    g_keys[SDL_SCANCODE_S] = (Uint8)touch_axis_key_down(ay, 1);   /* screen-down = back */
    g_keys[SDL_SCANCODE_W] = (Uint8)touch_axis_key_down(ay, 0);
    g_keys[SDL_SCANCODE_SPACE] = (Uint8)(g_jump != 0);
    g_keys[SDL_SCANCODE_LCTRL] = (Uint8)(g_crouch != 0);
}

static void release_all(void) {
    memset(&g_stick, 0, sizeof g_stick); memset(&g_look, 0, sizeof g_look);
    g_fire = g_jump = g_crouch = g_use = 0;
    memset(g_keys, 0, sizeof g_keys);
}

int android_touch_handle(const SDL_Event *e, int w, int h) {
    /* the phone's Back key (touch_back_action): with BRAWLPIT in front, back to the world; else Escape */
    if ((e->type == SDL_KEYDOWN || e->type == SDL_KEYUP) && e->key.keysym.sym == SDLK_AC_BACK) {
        if (e->type == SDL_KEYDOWN && !e->key.repeat) {
            if (touch_back_action(level_shell_owns_input()) == touch_back_to_world()) level_shell_arcade_command(lm_cmd_suspend());
            else { push_key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, 1); push_key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, 0); }
        }
        return 1;
    }
    if (!in_game()) {
        if (g_use) push_key(SDLK_f, SDL_SCANCODE_F, 0);
        if (g_stick.active || g_look.active || g_fire || g_jump || g_crouch || g_use) release_all();
        return 0;
    }
    /* SDL turns every touch into a mouse event as well; in a game the touch rules own the finger. */
    if ((e->type == SDL_MOUSEMOTION && e->motion.which == SDL_TOUCH_MOUSEID) ||
        ((e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP) && e->button.which == SDL_TOUCH_MOUSEID))
        return 1;
    if (e->type != SDL_FINGERDOWN && e->type != SDL_FINGERMOTION && e->type != SDL_FINGERUP) return 0;

    const SDL_TouchFingerEvent *f = &e->tfinger;
    if (e->type == SDL_FINGERDOWN) {
        switch (touch_region_at((int)(f->x * 1000), (int)(f->y * 1000))) {
        case 1: if (!g_stick.active) { g_stick = (Finger){1, f->fingerId, f->x, f->y, f->x, f->y}; } break;
        case 2: if (!g_look.active)  { g_look  = (Finger){1, f->fingerId, f->x, f->y, f->x, f->y}; } break;
        case 3: g_fire = 1;   g_fire_id = f->fingerId; break;
        case 4: g_jump = 1;   g_jump_id = f->fingerId; break;
        case 5: g_crouch = 1; g_crouch_id = f->fingerId; break;
        case 6: if (!g_use) { g_use = 1; g_use_id = f->fingerId; push_key(SDLK_f, SDL_SCANCODE_F, 1); } break;
        default: break;
        }
    } else if (e->type == SDL_FINGERMOTION) {
        if (g_stick.active && f->fingerId == g_stick.id) { g_stick.x = f->x; g_stick.y = f->y; }
        if (g_look.active && f->fingerId == g_look.id) {
            SDL_Event m; SDL_zero(m);
            m.type = SDL_MOUSEMOTION;
            m.motion.which = 0;   /* not SDL_TOUCH_MOUSEID: this is the look the rules asked for */
            m.motion.xrel = touch_look_delta_px((int)(f->dx * w), LOOK_SENS_PERMILLE);
            m.motion.yrel = touch_look_delta_px((int)(f->dy * h), LOOK_SENS_PERMILLE);
            SDL_PushEvent(&m);
            g_look.x = f->x; g_look.y = f->y;
        }
    } else { /* FINGERUP */
        if (g_stick.active && f->fingerId == g_stick.id) memset(&g_stick, 0, sizeof g_stick);
        if (g_look.active && f->fingerId == g_look.id) memset(&g_look, 0, sizeof g_look);
        if (g_fire && f->fingerId == g_fire_id) g_fire = 0;
        if (g_jump && f->fingerId == g_jump_id) g_jump = 0;
        if (g_crouch && f->fingerId == g_crouch_id) g_crouch = 0;
        if (g_use && f->fingerId == g_use_id) { g_use = 0; push_key(SDLK_f, SDL_SCANCODE_F, 0); }
    }
    recompute_keys(w, h);
    return 1;
}

const Uint8 *android_touch_keys(void) {
    static Uint8 merged[SDL_NUM_SCANCODES];
    const Uint8 *real = SDL_GetKeyboardState(NULL);
    for (int i = 0; i < SDL_NUM_SCANCODES; i++) merged[i] = real[i] | g_keys[i];
    return merged;
}

Uint32 android_touch_mouse_state(int *x, int *y) {
    Uint32 s = SDL_GetMouseState(x, y);
    if (g_fire) s |= SDL_BUTTON(SDL_BUTTON_LEFT);
    return s;
}

/* ellipse: the rules' button circles are circles in permille-of-screen space, so on a wide screen they are wider than tall */
static void disc(float cx, float cy, float rx, float ry, float a) {
    glBegin(GL_TRIANGLE_FAN); glColor4f(1, 1, 1, a); glVertex2f(cx, cy);
    for (int i = 0; i <= 24; i++) { float t = (float)i * 6.2831853f / 24.0f; glVertex2f(cx + cosf(t) * rx, cy + sinf(t) * ry); }
    glEnd();
}

void android_touch_draw(int w, int h) {
    if (!in_game()) return;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, w, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_FOG);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    float rs = (float)touch_stick_radius_px(w < h ? w : h);
    if (g_stick.active) { disc(g_stick.x0 * w, g_stick.y0 * h, rs, rs, 0.12f); disc(g_stick.x * w, g_stick.y * h, rs * 0.45f, rs * 0.45f, 0.30f); }
    else disc(0.15f * w, 0.72f * h, rs, rs, 0.08f);
    disc(0.88f * w, 0.78f * h, 0.11f * w, 0.11f * h, g_fire ? 0.45f : 0.18f);
    disc(0.88f * w, 0.54f * h, 0.09f * w, 0.09f * h, g_jump ? 0.45f : 0.18f);
    disc(0.70f * w, 0.86f * h, 0.08f * w, 0.08f * h, g_crouch ? 0.45f : 0.18f);
    disc(0.72f * w, 0.60f * h, 0.075f * w, 0.075f * h, g_use ? 0.45f : 0.18f);   /* USE = F */
    {   /* an "F" on it */
        float cx = 0.72f * w, cy = 0.60f * h, s = 0.03f * h;
        glLineWidth(3.0f); glColor4f(1, 1, 1, 0.8f);
        glBegin(GL_LINES);
        glVertex2f(cx - s * 0.5f, cy - s); glVertex2f(cx - s * 0.5f, cy + s);
        glVertex2f(cx - s * 0.5f, cy - s); glVertex2f(cx + s * 0.6f, cy - s);
        glVertex2f(cx - s * 0.5f, cy);     glVertex2f(cx + s * 0.3f, cy);
        glEnd();
    }
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}
