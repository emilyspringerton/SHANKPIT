/* pad_menu.c -- see pad_menu.h. */
#include "pad_menu.h"
#include "../../../packages/simulation/pad_rules.h"
#include "../../../packages/ui/lang.h"
#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static PadHost g_host;
static SDL_GameController *g_pad;
static unsigned g_menu_held;                                 /* buttons that went down on a menu, till they come up */
static int g_used;                                           /* the controller was the last thing touched */
static struct { int dir, n, stick; unsigned next; } g_go;    /* the way it is held: how often it has gone, when it goes again */
static struct { int screen, at, n, key[16]; unsigned since, up; } g_light = { -1, 0, 0, { 0 }, 0, 0 };      /* since is only which of them; up: when they came */

void pad_menu_host(const PadHost *h) { g_host = *h; }
SDL_GameController *pad_menu_pad(void) { return g_pad; }
static void take(int device) { if (!g_pad && (g_pad = SDL_GameControllerOpen(device)) != NULL) SDL_Log("controller: %s", SDL_GameControllerName(g_pad)); }
void pad_menu_open_first(void) { for (int i = 0; i < SDL_NumJoysticks() && !g_pad; i++) if (SDL_IsGameController(i)) take(i); }
int pad_menu_down(int b) { return g_pad && b >= 0 && b < 32 && !(g_menu_held >> b & 1u) && SDL_GameControllerGetButton(g_pad, (SDL_GameControllerButton)b); }
int pad_menu_light(void) { return g_used && g_light.n > 0 ? g_light.key[g_light.at] : 0; }
int pad_menu_kind(void) {
    if (!g_used || !g_pad) return 0;
    { static int as = -1; if (as < 0) { const char *e = getenv("SHANKPIT_PAD_SIGNS"); as = e ? atoi(e) : 0; } if (as) return as; }      /* (a debug view: 1 an Xbox's, 2 a PlayStation's) */
#if SDL_VERSION_ATLEAST(2, 0, 12)
    SDL_GameControllerType t = SDL_GameControllerGetType(g_pad);
    if (t == SDL_CONTROLLER_TYPE_PS3 || t == SDL_CONTROLLER_TYPE_PS4) return 2;
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (t == SDL_CONTROLLER_TYPE_PS5) return 2;
#endif
#endif
    return 1;
}

/* a key, down and up again, as a keyboard sends it */
void pad_menu_press(SDL_Keycode sym) {
    for (int down = 1; down >= 0; down--) {
        SDL_Event e; SDL_zero(e); e.type = down ? SDL_KEYDOWN : SDL_KEYUP; e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
        e.key.keysym.sym = sym; e.key.keysym.scancode = SDL_GetScancodeFromKey(sym); SDL_PushEvent(&e);
    }
}
static int screen(void) { return g_host.screen ? g_host.screen() : pad_play(); }

/* the light: on what can be chosen now. Others, or the same come up again: from its beginning */
static void light(int scr) {
    int key[16], at = 0, n = 0; unsigned since = 0;
    if (g_host.choices) n = g_host.choices(scr, key, 16, &at, &since);
    if (n <= 0) { g_light.n = 0; g_light.screen = -1; return; }
    if (scr != g_light.screen || since != g_light.since || n != g_light.n) {
        g_light.screen = scr; g_light.since = since; g_light.up = SDL_GetTicks(); g_light.at = pad_light_start(scr, n, at); }
    g_light.n = n; memcpy(g_light.key, key, sizeof key[0] * (size_t)n); if (g_light.at >= n) g_light.at = n - 1;
}

/* 1: it is this screen's */
static int does(int scr, int b, int again) {
    const int code = pad_key(scr, b, g_host.snug ? g_host.snug() : 0), dir = pad_dir(b); if (!code) return 0;
    if (g_light.n > 0 && g_light.screen == scr) {
        const int soon = !pad_takes(scr, (int)(SDL_GetTicks() - g_light.up));
        if (dir) { g_light.at = pad_light_move(scr, g_light.at, g_light.n, dir); return 1; }
        if (code == pad_code_take()) { if (!soon && !again) pad_menu_press(g_light.key[g_light.at]); return 1; }
        if (soon && scr != pad_cards()) return 1;
    }
    if (code > 1000 && g_host.act && g_host.act(code)) return 1;
    if (code == pad_code_up()) pad_menu_press(SDLK_UP);
    else if (code == pad_code_down()) pad_menu_press(SDLK_DOWN);
    else if (code == pad_code_left()) pad_menu_press(SDLK_LEFT);
    else if (code == pad_code_right()) pad_menu_press(SDLK_RIGHT);
    else if (code == pad_code_page_up()) pad_menu_press(SDLK_PAGEUP);
    else if (code == pad_code_page_down()) pad_menu_press(SDLK_PAGEDOWN);
    else if (code > 1000) return 0;
    else pad_menu_press(code);
    return 1;
}
static void go(int scr, int dir, int stick) {      /* a step that way, and it is held from now on */
    g_go.dir = dir; g_go.stick = stick; g_go.n = 0; g_go.next = SDL_GetTicks() + (unsigned)pad_repeat_ms(0); does(scr, 10 + dir, 0);
}

int pad_menu_event(const SDL_Event *e) {
    switch (e->type) {
    case SDL_CONTROLLERDEVICEADDED: take(e->cdevice.which); return 1;
    case SDL_CONTROLLERDEVICEREMOVED:
        if (g_pad && e->cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(g_pad))) {
            SDL_GameControllerClose(g_pad); g_pad = NULL; g_menu_held = 0; g_used = 0; memset(&g_go, 0, sizeof g_go); pad_menu_open_first(); }
        return 1;
    /* somebody has a hand on something else: the words are about that again. (What is sent from here has no window) */
    case SDL_KEYDOWN: if (e->key.windowID) g_used = 0; return 0;
    case SDL_MOUSEBUTTONDOWN: case SDL_FINGERDOWN: g_used = 0; return 0;
    case SDL_CONTROLLERAXISMOTION: if (abs(e->caxis.value) > 16000) g_used = 1; return 0;
    case SDL_CONTROLLERBUTTONUP:
        if (e->cbutton.button < 32) g_menu_held &= ~(1u << e->cbutton.button);
        if (g_go.dir && !g_go.stick && pad_dir(e->cbutton.button) == g_go.dir) g_go.dir = 0;
        return 0;
    case SDL_CONTROLLERBUTTONDOWN: {
        const int b = e->cbutton.button, scr = screen(), dir = pad_dir(b); g_used = 1;
        if (scr < 0 || b >= 32) return 0;
        light(scr);
        if (dir && scr != pad_play() && pad_key(scr, b, 0)) { g_menu_held |= 1u << b; go(scr, dir, 0); return 1; }
        if (!does(scr, b, 0)) return 0;
        if (scr != pad_play() || pad_key(scr, b, 0) > 1000) g_menu_held |= 1u << b;      /* (what is a key while you play is held as well: E raises the dead) */
        return 1; }
    default: return 0;
    }
}

void pad_menu_frame(void) {
    const int scr = screen(); const unsigned now = SDL_GetTicks();
    if (scr >= 0) light(scr); else g_light.n = 0;
    if (!g_pad) return;
    static int was;
    if (scr >= 0 && pad_stick_moves(scr)) {
        const int x = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTX) * 1000 / 32768, y = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_LEFTY) * 1000 / 32768, dir = pad_stick_dir(x, y, was);
        if (dir != was) { if (dir) { if (was >= 0) { g_used = 1; go(scr, dir, 1); } } else if (g_go.stick) g_go.dir = 0; if (was >= 0 || !dir) was = dir; }
    } else { was = -1; if (g_go.stick) g_go.dir = 0; }      /* you were walking: a menu that comes up is not walked through before the stick has been let go of */
    if (g_go.dir && !g_go.stick && !SDL_GameControllerGetButton(g_pad, (SDL_GameControllerButton)(10 + g_go.dir))) g_go.dir = 0;
    if (g_go.dir && (scr <= 0 || (int)(now - g_go.next) >= 0)) {
        if (scr <= 0) g_go.dir = 0; else { g_go.n++; g_go.next = now + (unsigned)pad_repeat_ms(g_go.n); does(scr, 10 + g_go.dir, 1); }
    }
}

/* ---- its buttons as letters --------------------------------------------------------------------------------------------------------------------------- */
const char *pad_sign(int b) {      /* U+E000 + b */
    static char s[4][4]; static int k; char *o = s[k = (k + 1) & 3]; o[0] = (char)0xEE; o[1] = (char)0x80; o[2] = (char)(0x80 | (b & 0x1F)); o[3] = 0; return o;
}
static int letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (unsigned char)c >= 0xC3; }
const char *pad_say(const char *phrase, const char *key, int button) {
    static char out[4][240]; static int k; const char *s, *at; const size_t n = strlen(key); if (!pad_menu_kind()) return phrase;
    s = at = tr(phrase);
    while ((at = strstr(at, key)) != NULL && ((at > s && letter(at[-1]) && (unsigned char)at[-1] < 0x80) || letter(at[n]))) at += n;
    if (!at) return s;
    char *o = out[k = (k + 1) & 3]; snprintf(o, sizeof out[0], "%.*s%s%s", (int)(at - s), s, pad_sign(button), at + n); return o;
}

const char *pad_keys(const char *s) {      /* the lines under the phone's screens and the lists: English, and more than one key in them */
    static const struct { const char *key; int button; } K[] = { { "[ARROWS]", PAD_SIGN_CROSS }, { "SPACE  /  ENTER", 0 }, { "[ENTER]", 0 }, { "ENTER", 0 }, { "[BKSP]", 1 }, { "ESC", 1 }, { "[P]", 4 } };
    if (pad_menu_kind()) for (unsigned i = 0; i < sizeof K / sizeof *K; i++) s = pad_say(s, K[i].key, K[i].button);
    return s;
}
const char *pad_or(int button, const char *key) { return pad_menu_kind() ? pad_sign(button) : key; }

static void disc(float x, float y, float r, float cr, float cg, float cb) {
    glColor4f(cr, cg, cb, 1); glBegin(GL_TRIANGLE_FAN); glVertex2f(x, y); for (int i = 0; i <= 24; i++) glVertex2f(x + cosf((float)i * 0.2617994f) * r, y + sinf((float)i * 0.2617994f) * r); glEnd();
}
static void box(float x, float y, float w, float h, float r, float g, float b) { glColor4f(r, g, b, 1); glBegin(GL_QUADS); glVertex2f(x - w, y - h); glVertex2f(x + w, y - h); glVertex2f(x + w, y + h); glVertex2f(x - w, y + h); glEnd(); }
static void stroke(float x0, float y0, float x1, float y1, float w) {
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy); if (l < 1e-4f) return; dx *= w / l; dy *= w / l;
    glBegin(GL_QUADS); glVertex2f(x0 - dy, y0 + dx); glVertex2f(x0 + dy, y0 - dx); glVertex2f(x1 + dy, y1 - dx); glVertex2f(x1 - dy, y1 + dx); glEnd();
}
void draw_string(const char *str, float x, float y, float size);      /* main.c */
static void say(const char *s, float x, float y, float size) { const float n = (float)strlen(s); draw_string(s, x - (n * 6.0f - 1.0f) * 0.5f * size, y + 3.5f * size, size); }
void pad_sign_draw(unsigned c, float x, float y, float size, int dark) {
    static const char *const NAME[2][11] = { { "A", "B", "X", "Y", "", "", "", "L3", "R3", "LB", "RB" }, { "", "", "", "", "", "", "", "L3", "R3", "L1", "R1" } };
    static const float INK[2][4][3] = { { { 0.45f, 0.86f, 0.36f }, { 0.96f, 0.36f, 0.32f }, { 0.34f, 0.62f, 1.0f }, { 1.0f, 0.80f, 0.22f } }, { { 0.55f, 0.72f, 1.0f }, { 1.0f, 0.42f, 0.42f }, { 0.96f, 0.56f, 0.82f }, { 0.36f, 0.88f, 0.72f } } };
    const int b = (int)(c - PAD_SIGN_FIRST), ps = pad_menu_kind() == 2; const float r = size * 5.4f, cx = x + size * 5.5f, cy = y - size * 3.0f;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT); glDisable(GL_TEXTURE_2D);
    if (b < 4) {
        disc(cx, cy, r, 0.02f, 0.02f, 0.03f); if (!dark) {
            const float *k = INK[ps][b]; const float s = r * 0.42f, w = r * 0.11f; disc(cx, cy, r * 0.88f, ps ? 0.16f : k[0] * 0.30f, ps ? 0.17f : k[1] * 0.30f, ps ? 0.21f : k[2] * 0.30f); glColor4f(k[0], k[1], k[2], 1);
            if (!ps) say(NAME[0][b], cx, cy, size * 0.95f);
            else if (b == 0) { stroke(cx - s, cy - s, cx + s, cy + s, w); stroke(cx - s, cy + s, cx + s, cy - s, w); }
            else if (b == 1) for (int i = 0; i < 16; i++) stroke(cx + cosf((float)i * 0.3927f) * s * 1.15f, cy + sinf((float)i * 0.3927f) * s * 1.15f, cx + cosf((float)i * 0.3927f + 0.42f) * s * 1.15f, cy + sinf((float)i * 0.3927f + 0.42f) * s * 1.15f, w);
            else if (b == 2) { stroke(cx - s - w, cy - s, cx + s + w, cy - s, w); stroke(cx - s - w, cy + s, cx + s + w, cy + s, w); stroke(cx - s, cy - s, cx - s, cy + s, w); stroke(cx + s, cy - s, cx + s, cy + s, w); }
            else { stroke(cx - s * 1.15f, cy - s * 0.7f, cx + s * 1.15f, cy - s * 0.7f, w); stroke(cx - s * 1.15f, cy - s * 0.7f, cx, cy + s * 1.2f, w); stroke(cx + s * 1.15f, cy - s * 0.7f, cx, cy + s * 1.2f, w); }
        }
    } else if (b >= 7 && b <= 10) {      /* a shoulder, or a stick pressed */
        box(cx, cy, r * 1.08f, r * 0.80f, 0.02f, 0.02f, 0.03f); if (!dark) { box(cx, cy, r * 0.96f, r * 0.68f, 0.26f, 0.28f, 0.33f); glColor4f(0.94f, 0.95f, 0.98f, 1); say(NAME[ps][b], cx, cy, size * 0.72f); }
    } else if (b == 4 || b == 6) {       /* back: two windows; start: three lines */
        disc(cx, cy, r, 0.02f, 0.02f, 0.03f); if (!dark) { disc(cx, cy, r * 0.88f, 0.26f, 0.28f, 0.33f);
            if (b == 6) for (int i = -1; i <= 1; i++) box(cx, cy + (float)i * r * 0.30f, r * 0.42f, r * 0.08f, 0.94f, 0.95f, 0.98f);
            else { box(cx - r * 0.14f, cy + r * 0.12f, r * 0.34f, r * 0.26f, 0.94f, 0.95f, 0.98f); box(cx - r * 0.14f, cy + r * 0.12f, r * 0.24f, r * 0.16f, 0.26f, 0.28f, 0.33f); box(cx + r * 0.14f, cy - r * 0.14f, r * 0.34f, r * 0.26f, 0.94f, 0.95f, 0.98f); } }
    } else {                             /* the D-pad: what is meant of it is lit */
        const int on = b >= 11 && b <= 14 ? 1 << (b - 11) : b == PAD_SIGN_SIDES ? 12 : b == PAD_SIGN_HEIGHT ? 3 : 15; const float a = r * 0.34f;
        box(cx, cy, r * 1.02f, a * 1.25f, 0.02f, 0.02f, 0.03f); box(cx, cy, a * 1.25f, r * 1.02f, 0.02f, 0.02f, 0.03f);
        if (!dark) {
            box(cx, cy, r * 0.90f, a, 0.30f, 0.32f, 0.38f); box(cx, cy, a, r * 0.90f, 0.30f, 0.32f, 0.38f); static const float X[4] = { 0, 0, -1, 1 }, Y[4] = { 1, -1, 0, 0 };
            for (int i = 0; i < 4; i++) if (on >> i & 1) box(cx + X[i] * r * 0.60f, cy + Y[i] * r * 0.60f, X[i] != 0 ? r * 0.30f : a, Y[i] != 0 ? r * 0.30f : a, 1.0f, 0.82f, 0.28f);
        }
    }
    glPopAttrib();
}
