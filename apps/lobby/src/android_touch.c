/* android_touch.c -- see android_touch.h. Plumbing around PARENA's touch_rules. */
#include "android_touch.h"
#include "../../../packages/simulation/touch_rules.h"
#include "../../../packages/simulation/level_manager_rules.h"
#include "level_shell.h"
#include "tyler_deck.h"   /* MODE_TYLER: a tap on the DJ deck is the deck's, not the stick's or the look's */
#include <SDL2/SDL_opengl.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* a finger on a control: where it landed (the stick: where its centre is now), where it is, in 0..1 of the screen. active 2: it has become a drag */
typedef struct { int active; SDL_FingerID id; float x0, y0, x, y; } Finger;
static Finger g_stick, g_look;
enum { B_FIRE, B_JUMP, B_CROUCH, B_USE, B_GUARD, B_RELOAD, B_N };
static int region_of(int b) { return b == B_FIRE ? touch_region_fire() : b == B_JUMP ? touch_region_jump() : b == B_CROUCH ? touch_region_crouch() :
                                     b == B_USE ? touch_region_use() : b == B_GUARD ? touch_region_guard() : touch_region_reload(); }
static Finger g_btn[B_N];                                     /* a drag from one of them can turn you too (touch_drag_turns) */
static Uint32 g_btn_until[B_N];                               /* a tap that is over already still counts till then */
static Uint32 g_real_buttons;                                 /* the buttons of a real mouse: SDL's own state has the first finger in it as the left one */
static int g_look_speed = 0, g_swap = 0;                      /* 0: as the rules have it */
static int g_carry_x, g_carry_y;                              /* hundredths of a pixel of look not sent yet */
static float g_stick_fwd, g_stick_str;                        /* how it is pushed, -1..1 */
typedef struct { SDL_Keycode key; SDL_FingerID id; int down; Uint32 until; } Held;
static Held g_held[4];                                        /* the keys fingers hold: a slot's, an icon's, USE's F */
static int (*g_key_at)(int px, int py);
static int (*g_choice_at)(int px, int py);                    /* there is something to choose from */
static Uint32 g_choices_since, g_choice_went_down;
static int g_choice, g_choice_on;                             /* the one a finger went down on, and whether it is still on it */
static SDL_FingerID g_choice_id;
static Uint8 g_keys[SDL_NUM_SCANCODES];
static int g_level = 0;       /* a cabinet's game has the thumbs: 1 while it is played */
static int g_role[B_N];       /* ... what each button is to it (level_shell_touch_role), -1 nothing */
static int g_key_down[B_N];   /* ... the key one of them holds, 0 none */
static int g_fingers;         /* somebody has touched this screen: it is worth showing a way back from the machine */
static int g_pause_until;     /* the pause button was tapped: a controller's START till then */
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
void android_touch_settings(int look_speed, int swap) { g_look_speed = look_speed; g_swap = swap != 0; }
int android_touch_look_speed(void) { return g_look_speed > 0 ? g_look_speed : touch_look_default(); }
int android_touch_swap(void) { return g_swap; }

/* pixels to a thumb unit, permille. The density does not change while the game runs; on a computer SHANKPIT_TOUCH_DPI says whose screen this is meant to be */
static int unit_of(int w, int h) {
    static int dpi = -1;
    if (dpi < 0) {
        float d = 0; const char *as = getenv("SHANKPIT_TOUCH_DPI"); dpi = 0;
        if (as) dpi = atoi(as);
#ifdef __ANDROID__
        else if (SDL_GetDisplayDPI(0, &d, NULL, NULL) == 0 && d > 60.0f && d < 1000.0f) dpi = (int)(d + 0.5f);
#endif
        (void)d;
    }
    return touch_unit_permille(w < h ? w : h, dpi);
}

static int level_front(void) { return level_shell_owns_input(); }
static int in_game(void) { return level_front() ? g_level : SDL_GetRelativeMouseMode() == SDL_TRUE; }
static int pressed(int b) { return g_btn[b].active || (g_btn_until[b] && (Sint32)(g_btn_until[b] - SDL_GetTicks()) > 0); }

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

/* the stick: which way and how hard (its centre comes along with a thumb that has gone too far), and the keys that is for what reads keys */
static void stick_moved(int w, int h) {
    int r = touch_stick_radius_px(unit_of(w, h)), ax = 0, ay = 0;
    if (g_stick.active) {
        float ox = (g_stick.x - g_stick.x0) * (float)w, oy = (g_stick.y - g_stick.y0) * (float)h;
        int len = (int)sqrtf(ox * ox + oy * oy), px = touch_stick_pull_px((int)ox, len, r), py = touch_stick_pull_px((int)oy, len, r);
        g_stick.x0 += (float)px / (float)w; g_stick.y0 += (float)py / (float)h;
        ox -= (float)px; oy -= (float)py; len = (int)sqrtf(ox * ox + oy * oy);
        ax = touch_stick_permille((int)ox, (int)oy, len, r); ay = touch_stick_permille((int)oy, (int)ox, len, r);
    }
    g_stick_ax = ax; g_stick_str = (float)ax / 1000.0f; g_stick_fwd = (float)-ay / 1000.0f;      /* screen-down = back */
    g_keys[SDL_SCANCODE_D] = (Uint8)touch_axis_key_down(ax, 1); g_keys[SDL_SCANCODE_A] = (Uint8)touch_axis_key_down(ax, 0);
    g_keys[SDL_SCANCODE_S] = (Uint8)touch_axis_key_down(ay, 1); g_keys[SDL_SCANCODE_W] = (Uint8)touch_axis_key_down(ay, 0);
}
int android_touch_walk(float *fwd, float *str) {
    if (!in_game() || !g_stick.active || g_racing) return 0;
    *fwd = g_stick_fwd; *str = g_stick_str;
    return 1;
}

static void release_all(void) {
    memset(&g_stick, 0, sizeof g_stick); memset(&g_look, 0, sizeof g_look);
    memset(g_btn, 0, sizeof g_btn); memset(g_btn_until, 0, sizeof g_btn_until);
    let_go(1, 0); memset(g_held, 0, sizeof g_held);
    memset(g_keys, 0, sizeof g_keys);
    g_choice = g_choice_on = 0; g_stick_ax = 0; g_stick_fwd = g_stick_str = 0.0f; g_carry_x = g_carry_y = 0;
}
static int any_held(void) {
    for (int b = 0; b < B_N; b++) if (g_btn[b].active) return 1;
    return g_stick.active || g_look.active || android_touch_key() != 0;
}

/* a dragged finger as mouse motion: the look the rules asked for, and what is less than a pixel of it is kept for the next one */
static void turn(int dx, int dy, int unit) {
    SDL_Event m; SDL_zero(m);
    g_carry_x += touch_look_centi(dx, unit, android_touch_look_speed(), 0);
    g_carry_y += touch_look_centi(dy, unit, android_touch_look_speed(), 1);
    m.type = SDL_MOUSEMOTION;
    m.motion.which = 0;   /* not SDL_TOUCH_MOUSEID */
    m.motion.xrel = g_carry_x / 100; m.motion.yrel = g_carry_y / 100;
    g_carry_x -= m.motion.xrel * 100; g_carry_y -= m.motion.yrel * 100;
    if (g_level) { if (m.motion.xrel || m.motion.yrel) level_shell_touch_turn(m.motion.xrel, m.motion.yrel); return; }      /* the game's own turn, if it has one */
    if (m.motion.xrel || m.motion.yrel) SDL_PushEvent(&m);
}
/* in whole pixels from where it was counted last: a slow finger's half pixels add up instead of being dropped */
static void turn_from(Finger *g, int region, const SDL_TouchFingerEvent *f, int w, int h) {
    if (!g->active || f->fingerId != g->id) return;
    int unit = unit_of(w, h);
    if (g->active == 1) {
        float mx = (f->x - g->x0) * (float)w, my = (f->y - g->y0) * (float)h;
        if (!touch_drag_turns(region, (int)sqrtf(mx * mx + my * my), unit)) { g->x = f->x; g->y = f->y; return; }      /* the slack is not turned after all */
        g->active = 2;                                        /* it is a drag, and stays one */
    }
    int dx = (int)((f->x - g->x) * (float)w), dy = (int)((f->y - g->y) * (float)h);
    if (dx || dy) { turn(dx, dy, unit); g->x += (float)dx / (float)w; g->y += (float)dy / (float)h; }
}
/* whatever this finger was on: it is on something else now, or its going was never heard of */
static void finger_off(SDL_FingerID id) {
    if (g_stick.active && g_stick.id == id) memset(&g_stick, 0, sizeof g_stick);
    if (g_look.active && g_look.id == id) memset(&g_look, 0, sizeof g_look);
    for (int b = 0; b < B_N; b++) if (g_btn[b].active && g_btn[b].id == id) g_btn[b].active = 0;
    let_go(0, id);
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
    /* what a real mouse holds, if there is one */
    if (e->type == SDL_MOUSEBUTTONDOWN && e->button.which != SDL_TOUCH_MOUSEID) g_real_buttons |= SDL_BUTTON(e->button.button);
    if (e->type == SDL_MOUSEBUTTONUP && e->button.which != SDL_TOUCH_MOUSEID) g_real_buttons &= ~SDL_BUTTON(e->button.button);
    /* a call, the task switcher, the screen off: Android keeps the fingers' ups to itself then */
    if (e->type == SDL_APP_WILLENTERBACKGROUND || e->type == SDL_APP_DIDENTERBACKGROUND ||
        (e->type == SDL_WINDOWEVENT && (e->window.event == SDL_WINDOWEVENT_FOCUS_LOST || e->window.event == SDL_WINDOWEVENT_HIDDEN || e->window.event == SDL_WINDOWEVENT_MINIMIZED))) {
        release_all(); g_real_buttons = 0;
        return 0;
    }
    if (e->type == SDL_FINGERDOWN) g_fingers = 1;
    if (level_front()) {                                      /* the two at the edge, in its menus too: SDL's click that goes with the finger is not one */
        int click = (e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP) && e->button.which == SDL_TOUCH_MOUSEID, unit = unit_of(w, h);
        if (click && touch_corner_at(e->button.x, e->button.y, w, h, unit, g_swap, g_level)) return 1;
        int c = e->type == SDL_FINGERDOWN ? touch_corner_at((int)(e->tfinger.x * (float)w), (int)(e->tfinger.y * (float)h), w, h, unit, g_swap, g_level) : 0;
        if (c == 1) { release_all(); android_touch_level_frame(); level_shell_arcade_command(lm_cmd_suspend()); return 1; }
        if (c == 2) { g_pause_until = (int)(SDL_GetTicks() + (Uint32)touch_tap_hold_ms()); return 1; }
    }
    if (!in_game()) {
        if (any_held()) release_all();
        return 0;
    }
    /* SDL turns every touch into a mouse event as well; in a game the touch rules own the finger. */
    if ((e->type == SDL_MOUSEMOTION && e->motion.which == SDL_TOUCH_MOUSEID) ||
        ((e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP) && e->button.which == SDL_TOUCH_MOUSEID))
        return 1;
    if (e->type != SDL_FINGERDOWN && e->type != SDL_FINGERMOTION && e->type != SDL_FINGERUP) return 0;

    const SDL_TouchFingerEvent *f = &e->tfinger;
    if (g_choice_at && !g_level) {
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
    if (e->type == SDL_FINGERDOWN && !g_level && tyler_deck_touch((int)(f->x * 1000), (int)(f->y * 1000))) return 1;
    if (e->type == SDL_FINGERDOWN) {
        finger_off(f->fingerId);
        int px = (int)(f->x * (float)w), py = (int)(f->y * (float)h), region = touch_region_at(px, py, w, h, unit_of(w, h), g_swap, g_stick.active != 0);
        int key = !touch_slot_wins(region) ? 0 : g_level ? level_shell_touch_key_at(px, py) : g_key_at && !g_racing ? g_key_at(px, py) : 0;
        const Finger here = { 1, f->fingerId, f->x, f->y, f->x, f->y };
        if (key > 0) { hold_key(key, f->fingerId); return 1; }
        if (region == touch_region_move()) g_stick = here;
        else if (region == touch_region_look()) { g_look = here; g_carry_x = g_carry_y = 0; }      /* the last one down has the view */
        else for (int b = 0; b < B_N; b++) if (region == region_of(b) && !g_btn[b].active) {
            g_btn[b] = here; g_btn_until[b] = SDL_GetTicks() + (Uint32)touch_tap_hold_ms();
            if (b == B_USE && !g_level) hold_key(SDLK_f, f->fingerId);
        }
    } else if (e->type == SDL_FINGERMOTION) {
        if (g_stick.active && f->fingerId == g_stick.id) { g_stick.x = f->x; g_stick.y = f->y; }
        turn_from(&g_look, touch_region_look(), f, w, h);
        for (int b = 0; b < B_N && !g_racing; b++) turn_from(&g_btn[b], region_of(b), f, w, h);
    } else finger_off(f->fingerId);   /* FINGERUP */
    stick_moved(w, h);
    return 1;
}

int android_touch_fingers(void) { return g_fingers; }
void android_touch_level_frame(void) {
    int32_t v[7] = { 0, 0, 0, 0, 0, 0, 0 };
    int was = g_level;
    g_level = level_front() && level_shell_touch_playing();
    if (g_level != was && any_held()) release_all();          /* from the picture to a menu, or the other way: nothing is held over */
    for (int b = 0; b < B_N; b++) g_role[b] = g_level ? level_shell_touch_role(region_of(b)) : -1;
    for (int b = 0; b < B_N; b++) {                           /* the ones that are keys: down, and up again */
        int role = g_role[b] < 0 ? -1 : g_role[b] & 255, key = role >= 32 && pressed(b) ? role : 0;
        if (g_key_down[b] && g_key_down[b] != key) { level_shell_touch_key(g_key_down[b], 0); g_key_down[b] = 0; }
        if (key && !g_key_down[b]) { level_shell_touch_key(key, 1); g_key_down[b] = key; }
    }
    if (!g_level || !g_fingers) { level_shell_touch_thumbs(NULL); return; }
    v[0] = g_stick.active ? (int32_t)(g_stick_str * 1000.0f) : 0; v[1] = g_stick.active ? (int32_t)(-g_stick_fwd * 1000.0f) : 0;
    for (int b = 0; b < B_N; b++) if (g_role[b] >= 0 && pressed(b)) {
        int role = g_role[b] & 255;
        if (role < 16) v[6] |= 1 << role;
        else if (role < 18) v[role - 12] = 1000;              /* the triggers: 16 left, 17 right */
    }
    if (g_pause_until && (Sint32)((Uint32)g_pause_until - SDL_GetTicks()) > 0) v[6] |= 1 << 9; else g_pause_until = 0;
    level_shell_touch_thumbs(v);
}

const Uint8 *android_touch_keys(void) {
    static Uint8 merged[SDL_NUM_SCANCODES];
    const Uint8 *real = SDL_GetKeyboardState(NULL);
    memcpy(merged, real, sizeof merged);
    if (!in_game() || g_level) return merged;                            /* a menu came up under the thumbs, and no finger has moved since */
    for (int i = 0; i < SDL_NUM_SCANCODES; i++) merged[i] |= g_keys[i];
    if (g_racing) {
        /* the pedals (PARENA touch_race_role): the keys race_client_drive_input reads; Left Ctrl (gear down) is never pressed, so the box
           stays automatic */
        for (int b = 0; b < B_N; b++) {
            int role = pressed(b) ? touch_race_role(region_of(b)) : touch_race_none();
            if (role == touch_race_gas()) merged[SDL_SCANCODE_W] = 1;
            else if (role == touch_race_brake()) merged[SDL_SCANCODE_S] = 1;
            else if (role == touch_race_handbrake()) merged[SDL_SCANCODE_SPACE] = 1;
            else if (role == touch_race_reset()) merged[SDL_SCANCODE_R] = 1;
        }
        return merged;
    }
    if (pressed(B_JUMP)) merged[SDL_SCANCODE_SPACE] = 1;
    if (pressed(B_CROUCH)) merged[SDL_SCANCODE_LCTRL] = 1;
    if (pressed(B_RELOAD)) merged[SDL_SCANCODE_R] = 1;
    for (int i = 0; i < 4; i++)
        if (g_held[i].key && (g_held[i].down || (Sint32)(g_held[i].until - SDL_GetTicks()) > 0)) merged[board(g_held[i].key)] = 1;
    return merged;
}

/* The fingers are ours in a game. SDL counts the first one down as the left button as well, whatever it is on (that is how a tap clicks in a
 * menu), so its own word for the buttons would have a thumb on the stick fire the gun for as long as it walks. */
Uint32 android_touch_mouse_state(int *x, int *y) {
    Uint32 s = SDL_GetMouseState(x, y);
    if (!in_game() || g_level) return s;
    s = g_real_buttons;
    if (!g_racing && pressed(B_FIRE)) s |= SDL_BUTTON(SDL_BUTTON_LEFT);   /* racing: FIRE is the gas pedal, not the trigger */
    if (!g_racing && pressed(B_GUARD)) s |= SDL_BUTTON(SDL_BUTTON_RIGHT);
    return s;
}

static void disc(float cx, float cy, float r, const float c[3], float a) {
    glBegin(GL_TRIANGLE_FAN); glColor4f(c[0], c[1], c[2], a); glVertex2f(cx, cy);
    for (int i = 0; i <= 32; i++) { float t = (float)i * 6.2831853f / 32.0f; glVertex2f(cx + cosf(t) * r, cy + sinf(t) * r); }
    glEnd();
}
static void arc(float cx, float cy, float r, float from, float to, const float c[3], float a) {
    glBegin(GL_LINE_STRIP); glColor4f(c[0], c[1], c[2], a);
    for (int i = 0; i <= 32; i++) { float t = from + (to - from) * (float)i / 32.0f; glVertex2f(cx + cosf(t) * r, cy + sinf(t) * r); }
    glEnd();
}
/* what a button is for, as lines: points in halves of its radius, a new line after a 9 */
static void icon(int b, float cx, float cy, float r, float a) {
    static const float fire[] = { -.9f,0, -.35f,0, 9, .35f,0, .9f,0, 9, 0,-.9f, 0,-.35f, 9, 0,.35f, 0,.9f, 9 }, jump[] = { -.7f,.1f, 0,-.6f, .7f,.1f, 9, -.7f,.7f, 0,0, .7f,.7f, 9 },
                       crouch[] = { -.7f,-.1f, 0,.6f, .7f,-.1f, 9, -.7f,-.7f, 0,0, .7f,-.7f, 9 }, use[] = { .5f,-.8f, -.4f,-.8f, -.4f,.8f, 9, -.4f,0, .3f,0, 9 },
                       guard[] = { -.7f,-.6f, 0,-.85f, .7f,-.6f, .6f,.2f, 0,.9f, -.6f,.2f, -.7f,-.6f, 9 }, reload[] = { .25f,-.95f, .75f,-.6f, .2f,-.3f, 9 };
    static const struct { const float *p; int n; } all[B_N] = { { fire, 20 }, { jump, 14 }, { crouch, 14 }, { use, 12 }, { guard, 15 }, { reload, 7 } };
    static const float white[3] = { 1, 1, 1 };
    float k = r * (b == B_FIRE ? 0.42f : 0.5f); int on = 0;
    glColor4f(1, 1, 1, a);
    for (int i = 0; i < all[b].n; ) {
        if (all[b].p[i] > 8.0f) { if (on) glEnd(); on = 0; i++; continue; }
        if (!on) { glBegin(GL_LINE_STRIP); on = 1; }
        glVertex2f(cx + all[b].p[i] * k, cy + all[b].p[i + 1] * k); i += 2;
    }
    if (on) glEnd();
    if (b == B_FIRE) arc(cx, cy, k * 0.6f, 0, 6.2831853f, white, a);
    if (b == B_RELOAD) arc(cx, cy, k * 0.62f, -1.0f, 4.1f, white, a);
}

/* the signs a cabinet's game can put on a button past the six there are (PARENA cab_level.prn): 8 lightning, 9 a magnet, 10 a star, 11 an eye; and
 * the glass's own two: 20 the way back, 21 pause */
static void lines(const float *p, int n, float cx, float cy, float k, float a) {
    int on = 0; glColor4f(1, 1, 1, a);
    for (int i = 0; i < n; ) { if (p[i] > 8.0f) { if (on) glEnd(); on = 0; i++; continue; } if (!on) { glBegin(GL_LINE_STRIP); on = 1; } glVertex2f(cx + p[i] * k, cy + p[i + 1] * k); i += 2; }
    if (on) glEnd();
}
static void sign(int k, float cx, float cy, float r, float a) {
    static const float bolt[] = { .2f,-.95f, -.5f,.15f, .05f,.15f, -.2f,.95f, .5f,-.2f, -.05f,-.2f, .2f,-.95f, 9 }, star[] = { 0,-.95f, .25f,-.3f, .9f,-.3f, .4f,.12f, .58f,.8f, 0,.4f, -.58f,.8f, -.4f,.12f, -.9f,-.3f, -.25f,-.3f, 0,-.95f, 9 },
                       magnet[] = { -.7f,-.8f, -.7f,.1f, -.45f,.65f, 0,.85f, .45f,.65f, .7f,.1f, .7f,-.8f, 9, -.25f,-.8f, -.25f,.1f, 0,.4f, .25f,.1f, .25f,-.8f, 9, -.7f,-.8f, -.25f,-.8f, 9, .25f,-.8f, .7f,-.8f, 9 },
                       eye[] = { -.95f,0, -.45f,-.5f, .45f,-.5f, .95f,0, .45f,.5f, -.45f,.5f, -.95f,0, 9 }, back[] = { .15f,-.75f, -.6f,0, .15f,.75f, 9, -.6f,0, .8f,0, 9 }, pause[] = { -.35f,-.7f, -.35f,.7f, 9, .35f,-.7f, .35f,.7f, 9 };
    static const float white[3] = { 1, 1, 1 };
    #define LINES(P) lines(P, (int)(sizeof P / sizeof P[0]), cx, cy, r * 0.5f, a)
    if (k == 8) LINES(bolt); else if (k == 9) LINES(magnet); else if (k == 10) LINES(star); else if (k == 20) LINES(back); else if (k == 21) LINES(pause);
    else if (k == 11) { LINES(eye); arc(cx, cy, r * 0.13f, 0, 6.2831853f, white, a); }
    #undef LINES
}

void android_touch_draw(int w, int h) {
    int front = level_front();
    if (front ? !g_fingers : !in_game() || g_choice_at) return;    /* over the cards they would only be in the way */
    static const float dark[3] = { 0.04f, 0.05f, 0.09f }, white[3] = { 1, 1, 1 };
    /* BEDROCK RACERS: colour the pedals -- gas green, brake red, handbrake amber, reset blue */
    static const float pedal[5][3] = { { 1, 1, 1 }, { 0.2f, 1.0f, 0.3f }, { 1.0f, 0.25f, 0.2f }, { 1.0f, 0.7f, 0.1f }, { 0.35f, 0.65f, 1.0f } };
    int unit = unit_of(w, h);
    float line = (float)touch_units_px(2, unit); if (line < 2.0f) line = 2.0f;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, w, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_FOG);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glLineWidth(line);
    if (front) for (int c = 1; c <= (g_level ? 2 : 1); c++) {
        float cx = (float)touch_corner_x(w, unit, g_swap), cy = (float)touch_corner_y(c, h, unit), r = (float)touch_corner_r(unit);
        disc(cx, cy, r, dark, 0.45f); arc(cx, cy, r, 0, 6.2831853f, white, 0.55f); sign(19 + c, cx, cy, r, 0.9f);
    }
    if (!front || g_level) {
        float r = (float)touch_stick_radius_px(unit), cx = g_stick.active ? g_stick.x0 * (float)w : (float)touch_stick_rest_x(w, unit, g_swap), cy = g_stick.active ? g_stick.y0 * (float)h : (float)touch_stick_rest_y(h, unit);
        float kx = g_stick.active ? g_stick.x * (float)w : cx, ky = g_stick.active ? g_stick.y * (float)h : cy;
        disc(cx, cy, r, dark, g_stick.active ? 0.28f : 0.16f); arc(cx, cy, r, 0, 6.2831853f, white, g_stick.active ? 0.55f : 0.30f);
        disc(kx, ky, r * 0.42f, white, g_stick.active ? 0.50f : 0.22f);
    }
    for (int b = 0; b < B_N; b++) {
        int region = region_of(b), role = g_racing ? touch_race_role(region) : touch_race_none(), down = pressed(b);
        int is = front ? g_role[b] : 0;
        if (front && (!g_level || is < 0)) continue;
        if (front) role = (is >> 8) == 6 ? touch_race_gas() : (is >> 8) == 7 ? touch_race_brake() : touch_race_none();
        if (g_racing && !front && role == touch_race_none()) continue;
        float cx = (float)touch_button_cx(region, w, unit, g_swap), cy = (float)touch_button_cy(region, h, unit), r = (float)touch_button_r(region, unit);
        const float *c = pedal[role > 0 && role < 5 ? role : 0];
        disc(cx, cy, r, down ? c : dark, down ? 0.42f : 0.30f); arc(cx, cy, r, 0, 6.2831853f, c, down ? 0.95f : 0.60f);
        if (front && role == touch_race_none()) {
            static const int mine[6] = { B_FIRE, B_JUMP, B_CROUCH, B_USE, B_GUARD, B_RELOAD }; int k = is >> 8;
            if (k < 6) icon(mine[k], cx, cy, r, down ? 1.0f : 0.85f); else sign(k, cx, cy, r, down ? 1.0f : 0.85f);
        } else if (!g_racing && !front) icon(b, cx, cy, r, down ? 1.0f : 0.85f);
        else disc(cx, cy, r * 0.45f, c, down ? 0.90f : 0.55f);
    }
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}
