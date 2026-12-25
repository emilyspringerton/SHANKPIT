/* android_touch.c -- see android_touch.h. Plumbing around PARENA's touch_rules. */
#include "android_touch.h"
#include "../../../packages/simulation/touch_rules.h"
#include "../../../packages/simulation/level_manager_rules.h"
#include "level_shell.h"
#include "tyler_deck.h"   /* MODE_TYLER: a tap on the DJ deck is the deck's, not the stick's or the look's */
#include <SDL2/SDL_opengl.h>
#include <string.h>
#include <math.h>

#define LOOK_SENS_PERMILLE 1400   /* touch is coarser than a mouse; the rules clamp the per-event result */

typedef struct { int active; SDL_FingerID id; float x0, y0, x, y; } Finger;
static Finger g_stick, g_look, g_fire_at, g_guard_at;         /* FIRE and GUARD turn you too, once dragged (touch_drag_turns) */
static SDL_FingerID g_jump_id, g_crouch_id, g_use_id;
static int g_fire, g_jump, g_crouch, g_use, g_guard;
static Uint32 g_fire_until;                                   /* a tap that is over already still counts till then */
typedef struct { SDL_Keycode key; SDL_FingerID id; int down; Uint32 until; } Held;
static Held g_held[4];                                        /* the keys fingers hold: a slot's, an icon's, USE's F */
static int (*g_key_at)(int px, int py);
static int (*g_choice_at)(int px, int py);                    /* there is something to choose from */
static Uint32 g_choices_since, g_choice_went_down;
static int g_choice, g_choice_on;                             /* the one a finger went down on, and whether it is still on it */
static SDL_FingerID g_choice_id;
static Uint8 g_keys[SDL_NUM_SCANCODES];
static int g_racing = 0;      /* BEDROCK RACERS: the buttons are pedals while a race is on (touch_race_role) */
static int g_stick_ax = 0;    /* the stick's x axis, permille, for the race's analog steering */

void android_touch_set_racing(int racing) { g_racing = racing != 0; }
void android_touch_set_keys(int (*at)(int px, int py)) { g_key_at = at; }
void android_touch_set_choices(int (*at)(int px, int py), Uint32 up_since) {
    if (!at || up_since != g_choices_since) g_choice = 0;     /* others now, or none */
    g_choice_at = at; g_choices_since = up_since;
}
int android_touch_key(void) {
    if (g_choice_at) return g_choice_on ? g_choice : 0;
    for (int i = 0; i < 4; i++) if (g_held[i].down) return g_held[i].key;
    return 0;
}
int android_touch_steer_permille(void) { return g_stick.active ? touch_race_steer_permille(g_stick_ax) : 0; }

/* the button region a held control came from, for touch_race_role */
static int held_role(int region) { return touch_race_role(region); }

static int in_game(void) { return SDL_GetRelativeMouseMode() == SDL_TRUE; }

/* where it is on the board: the letters, the digits and Escape, which is all a finger can press here */
static SDL_Scancode board(SDL_Keycode k) {
    if (k == SDLK_BACKSPACE) return SDL_SCANCODE_BACKSPACE;
    return k >= 'a' && k <= 'z' ? (SDL_Scancode)(SDL_SCANCODE_A + (k - 'a')) : k >= '1' && k <= '9' ? (SDL_Scancode)(SDL_SCANCODE_1 + (k - '1')) :
           k == '0' ? SDL_SCANCODE_0 : k == SDLK_ESCAPE ? SDL_SCANCODE_ESCAPE : SDL_SCANCODE_UNKNOWN;
}
/* a real key press/release, as a keyboard would send it */
static void push_key(SDL_Keycode sym, int down) {
    SDL_Event k; SDL_zero(k);
    k.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    k.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    k.key.keysym.sym = sym; k.key.keysym.scancode = board(sym);
    SDL_PushEvent(&k);
}
/* a finger on a key, till it lets go: the event a keyboard sends, for what waits for one (Q), and held, for what asks each frame (E, G,
   the bar, F at a car's door) */
static void hold_key(SDL_Keycode key, SDL_FingerID id) {
    Held *at = NULL;
    for (int i = 0; i < 4; i++) if (g_held[i].down && g_held[i].key == key) return;      /* another finger has it */
    for (int i = 0; i < 4; i++) if (!g_held[i].down && (!at || g_held[i].key == key)) at = &g_held[i];
    if (!at) return;
    *at = (Held){ key, id, 1, SDL_GetTicks() + (Uint32)touch_tap_hold_ms() };
    push_key(key, 1);
}
static void let_go(int all, SDL_FingerID id) {
    for (int i = 0; i < 4; i++) if (g_held[i].down && (all || g_held[i].id == id)) { g_held[i].down = 0; push_key(g_held[i].key, 0); }
}

static void recompute_keys(int w, int h) {
    int r = touch_stick_radius_px(w < h ? w : h);
    int ax = 0, ay = 0;
    if (g_stick.active) {
        ax = touch_stick_axis_permille((int)((g_stick.x - g_stick.x0) * w), r);
        ay = touch_stick_axis_permille((int)((g_stick.y - g_stick.y0) * h), r);
    }
    g_stick_ax = ax;
    memset(g_keys, 0, sizeof g_keys);
    g_keys[SDL_SCANCODE_D] = (Uint8)touch_axis_key_down(ax, 1);
    g_keys[SDL_SCANCODE_A] = (Uint8)touch_axis_key_down(ax, 0);
    g_keys[SDL_SCANCODE_S] = (Uint8)touch_axis_key_down(ay, 1);   /* screen-down = back */
    g_keys[SDL_SCANCODE_W] = (Uint8)touch_axis_key_down(ay, 0);
    if (g_racing) {
        /* the pedals (PARENA touch_race_role): FIRE gas, CROUCH brake, JUMP handbrake, USE back on track -- the
           keys race_client_drive_input reads; Left Ctrl (gear down) is never pressed, so the box stays automatic */
        int held[4] = { g_fire ? 3 : 0, g_jump ? 4 : 0, g_crouch ? 5 : 0, g_use ? 6 : 0 };
        for (int i = 0; i < 4; i++) {
            int role = held[i] ? held_role(held[i]) : touch_race_none();
            if (role == touch_race_gas()) g_keys[SDL_SCANCODE_W] = 1;
            else if (role == touch_race_brake()) g_keys[SDL_SCANCODE_S] = 1;
            else if (role == touch_race_handbrake()) g_keys[SDL_SCANCODE_SPACE] = 1;
            else if (role == touch_race_reset()) g_keys[SDL_SCANCODE_R] = 1;
        }
        return;
    }
    g_keys[SDL_SCANCODE_SPACE] = (Uint8)(g_jump != 0);
    g_keys[SDL_SCANCODE_LCTRL] = (Uint8)(g_crouch != 0);
}

static void release_all(void) {
    memset(&g_stick, 0, sizeof g_stick); memset(&g_look, 0, sizeof g_look);
    memset(&g_fire_at, 0, sizeof g_fire_at); memset(&g_guard_at, 0, sizeof g_guard_at);
    let_go(1, 0); memset(g_held, 0, sizeof g_held);
    g_fire = g_jump = g_crouch = g_use = g_guard = 0; g_fire_until = 0;
    memset(g_keys, 0, sizeof g_keys);
}

/* a dragged finger as mouse motion: the look the rules asked for */
static void turn(const SDL_TouchFingerEvent *f, int w, int h) {
    SDL_Event m; SDL_zero(m);
    m.type = SDL_MOUSEMOTION;
    m.motion.which = 0;   /* not SDL_TOUCH_MOUSEID */
    m.motion.xrel = touch_look_delta_px((int)(f->dx * w), LOOK_SENS_PERMILLE);
    m.motion.yrel = touch_look_delta_px((int)(f->dy * h), LOOK_SENS_PERMILLE);
    SDL_PushEvent(&m);
}
static void turn_from(Finger *g, int region, const SDL_TouchFingerEvent *f, int w, int h) {
    if (!g->active || f->fingerId != g->id) return;
    if (g->active == 1 && touch_drag_turns(region, (int)((f->x - g->x0) * 1000), (int)((f->y - g->y0) * 1000))) g->active = 2;   /* it is a drag, and stays one */
    if (g->active == 2) turn(f, w, h);
    g->x = f->x; g->y = f->y;
}

int android_touch_handle(const SDL_Event *e, int w, int h) {
    /* the phone's Back key (touch_back_action): with BRAWLPIT in front, back to the world; else Escape */
    if ((e->type == SDL_KEYDOWN || e->type == SDL_KEYUP) && e->key.keysym.sym == SDLK_AC_BACK) {
        if (e->type == SDL_KEYDOWN && !e->key.repeat) {
            if (touch_back_action(level_shell_owns_input()) == touch_back_to_world()) level_shell_arcade_command(lm_cmd_suspend());
            else { push_key(SDLK_ESCAPE, 1); push_key(SDLK_ESCAPE, 0); }
        }
        return 1;
    }
    if (!in_game()) {
        if (g_stick.active || g_look.active || g_fire || g_jump || g_crouch || g_use || g_guard || android_touch_key()) release_all();
        return 0;
    }
    /* SDL turns every touch into a mouse event as well; in a game the touch rules own the finger. */
    if ((e->type == SDL_MOUSEMOTION && e->motion.which == SDL_TOUCH_MOUSEID) ||
        ((e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP) && e->button.which == SDL_TOUCH_MOUSEID))
        return 1;
    if (e->type != SDL_FINGERDOWN && e->type != SDL_FINGERMOTION && e->type != SDL_FINGERUP) return 0;

    const SDL_TouchFingerEvent *f = &e->tfinger;
    if (g_choice_at) {
        int on = g_choice_at((int)(f->x * w), (int)(f->y * h));
        if (e->type == SDL_FINGERDOWN) {
            if (!g_choice && on > 0) { g_choice = on; g_choice_on = 1; g_choice_id = f->fingerId; g_choice_went_down = SDL_GetTicks(); }
            return 1;                                         /* it is nobody's shot, step or look */
        }
        if (g_choice && f->fingerId == g_choice_id) {
            g_choice_on = on == g_choice;
            if (e->type == SDL_FINGERUP) {
                int took = touch_card_takes(g_choice, on, (int)(g_choice_went_down - g_choices_since));
                g_choice = 0;
                if (took > 0) { push_key(took, 1); push_key(took, 0); }
            }
            return 1;
        }                                                     /* the others were down already: they are still let go of below */
    }
    if (e->type == SDL_FINGERDOWN && tyler_deck_touch((int)(f->x * 1000), (int)(f->y * 1000))) return 1;
    if (e->type == SDL_FINGERDOWN) {
        int region = touch_region_at((int)(f->x * 1000), (int)(f->y * 1000));
        int key = g_key_at && !g_racing && touch_slot_wins(region) ? g_key_at((int)(f->x * w), (int)(f->y * h)) : 0;
        if (key > 0) { hold_key(key, f->fingerId); return 1; }
        switch (region) {
        case 1: if (!g_stick.active) { g_stick = (Finger){1, f->fingerId, f->x, f->y, f->x, f->y}; } break;
        case 2: if (!g_look.active)  { g_look  = (Finger){1, f->fingerId, f->x, f->y, f->x, f->y}; } break;
        case 3: if (!g_fire) { g_fire = 1; g_fire_at = (Finger){1, f->fingerId, f->x, f->y, f->x, f->y}; g_fire_until = SDL_GetTicks() + (Uint32)touch_tap_hold_ms(); } break;
        case 7: if (!g_guard) { g_guard = 1; g_guard_at = (Finger){1, f->fingerId, f->x, f->y, f->x, f->y}; } break;
        case 4: g_jump = 1;   g_jump_id = f->fingerId; break;
        case 5: g_crouch = 1; g_crouch_id = f->fingerId; break;
        case 6: if (!g_use) { g_use = 1; g_use_id = f->fingerId; hold_key(SDLK_f, f->fingerId); } break;
        default: break;
        }
    } else if (e->type == SDL_FINGERMOTION) {
        if (g_stick.active && f->fingerId == g_stick.id) { g_stick.x = f->x; g_stick.y = f->y; }
        turn_from(&g_look, touch_region_look(), f, w, h);
        if (!g_racing) { turn_from(&g_fire_at, touch_region_fire(), f, w, h); turn_from(&g_guard_at, touch_region_guard(), f, w, h); }
    } else { /* FINGERUP */
        if (g_stick.active && f->fingerId == g_stick.id) memset(&g_stick, 0, sizeof g_stick);
        if (g_look.active && f->fingerId == g_look.id) memset(&g_look, 0, sizeof g_look);
        if (g_fire && f->fingerId == g_fire_at.id) { g_fire = 0; g_fire_at.active = 0; }
        if (g_guard && f->fingerId == g_guard_at.id) { g_guard = 0; g_guard_at.active = 0; }
        let_go(0, f->fingerId);
        if (g_jump && f->fingerId == g_jump_id) g_jump = 0;
        if (g_crouch && f->fingerId == g_crouch_id) g_crouch = 0;
        if (g_use && f->fingerId == g_use_id) g_use = 0;
    }
    recompute_keys(w, h);
    return 1;
}

const Uint8 *android_touch_keys(void) {
    static Uint8 merged[SDL_NUM_SCANCODES];
    const Uint8 *real = SDL_GetKeyboardState(NULL);
    for (int i = 0; i < SDL_NUM_SCANCODES; i++) merged[i] = real[i] | g_keys[i];
    for (int i = 0; i < 4 && !g_racing; i++)                  /* racing: USE is R there (touch_race_role) */
        if (g_held[i].key && (g_held[i].down || (Sint32)(g_held[i].until - SDL_GetTicks()) > 0)) merged[board(g_held[i].key)] = 1;
    return merged;
}

Uint32 android_touch_mouse_state(int *x, int *y) {
    Uint32 s = SDL_GetMouseState(x, y);
    if (!g_racing && (g_fire || (g_fire_until && (Sint32)(g_fire_until - SDL_GetTicks()) > 0))) s |= SDL_BUTTON(SDL_BUTTON_LEFT);   /* racing: FIRE is the gas pedal, not the trigger */
    if (!g_racing && g_guard) s |= SDL_BUTTON(SDL_BUTTON_RIGHT);
    return s;
}

/* ellipse: the rules' button circles are circles in permille-of-screen space, so on a wide screen they are wider than tall */
static void disc(float cx, float cy, float rx, float ry, float a) {
    glBegin(GL_TRIANGLE_FAN); glColor4f(1, 1, 1, a); glVertex2f(cx, cy);
    for (int i = 0; i <= 24; i++) { float t = (float)i * 6.2831853f / 24.0f; glVertex2f(cx + cosf(t) * rx, cy + sinf(t) * ry); }
    glEnd();
}

void android_touch_draw(int w, int h) {
    if (!in_game() || g_choice_at) return;    /* over the cards they would only be in the way */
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
    if (!g_racing) {      /* GUARD = the right mouse button, a shield on it */
        float cx = 0.585f * w, cy = 0.745f * h, s = 0.034f * h;
        disc(cx, cy, 0.07f * w, 0.07f * h, g_guard ? 0.45f : 0.18f);
        glLineWidth(3.0f); glColor4f(1, 1, 1, 0.8f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(cx - s * 0.8f, cy - s * 0.8f); glVertex2f(cx, cy - s); glVertex2f(cx + s * 0.8f, cy - s * 0.8f);
        glVertex2f(cx + s * 0.7f, cy + s * 0.2f); glVertex2f(cx, cy + s); glVertex2f(cx - s * 0.7f, cy + s * 0.2f);
        glEnd();
    }
    if (g_racing) {   /* BEDROCK RACERS: colour the pedals -- gas green, brake red, handbrake amber, reset blue */
        static const float pc[4][6] = {
            {0.88f, 0.78f, 0.11f, 0.2f, 1.0f, 0.3f}, {0.70f, 0.86f, 0.08f, 1.0f, 0.2f, 0.15f},
            {0.88f, 0.54f, 0.09f, 1.0f, 0.7f, 0.1f}, {0.72f, 0.60f, 0.075f, 0.3f, 0.6f, 1.0f} };
        int on[4] = { g_fire, g_crouch, g_jump, g_use };
        for (int i = 0; i < 4; i++) {
            float cx = pc[i][0] * w, cy = pc[i][1] * h, rx = pc[i][2] * 0.55f * w, ry = pc[i][2] * 0.55f * h;
            glBegin(GL_TRIANGLE_FAN); glColor4f(pc[i][3], pc[i][4], pc[i][5], on[i] ? 0.75f : 0.40f); glVertex2f(cx, cy);
            for (int k = 0; k <= 24; k++) { float t = (float)k * 6.2831853f / 24.0f; glVertex2f(cx + cosf(t) * rx, cy + sinf(t) * ry); }
            glEnd();
        }
    }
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
