/* og_pad.h -- a game controller for the no-Java tablet build: what Android says of it, as SDL's own GameController says it to the game.
 *
 * Founder 2026-12-29: "can we work on making all the menues and the cards etc work with the controller? especially the D pad". This build
 * had none (og_sdl.c answered 0). Android's input queue does give them: buttons are key events, the D-pad is one too or two "hat" axes,
 * sticks and triggers come as a joystick's motion. One at a time: the last one that was touched. The NDK does not say when one is switched
 * off (that is Java's InputManager), so it stays, with everything let go of when the game loses the screen.
 *
 * Numbers here instead of android/keycodes.h, so that og_pad_test.c runs it on a computer. Included by og_sdl.c, once. */
#ifndef SHANKPIT_OG_PAD_H
#define SHANKPIT_OG_PAD_H

static struct { int here, open; int32_t device; Uint8 button[SDL_CONTROLLER_BUTTON_MAX]; Sint16 axis[SDL_CONTROLLER_AXIS_MAX]; } g_pad;

/* the axes og_pad_axes() wants, Android's numbers: X Y Z RZ HAT_X HAT_Y LTRIGGER RTRIGGER GAS BRAKE */
#define OG_PAD_AXES 10
static const int32_t OG_PAD_AXIS[OG_PAD_AXES] = { 0, 1, 11, 14, 15, 16, 17, 18, 22, 23 };

static int og_pad_button_of(int32_t keycode) {
    switch (keycode) {
    case 96: case 23: return SDL_CONTROLLER_BUTTON_A; case 97: return SDL_CONTROLLER_BUTTON_B; case 99: return SDL_CONTROLLER_BUTTON_X; case 100: return SDL_CONTROLLER_BUTTON_Y;
    case 102: return SDL_CONTROLLER_BUTTON_LEFTSHOULDER; case 103: return SDL_CONTROLLER_BUTTON_RIGHTSHOULDER; case 106: return SDL_CONTROLLER_BUTTON_LEFTSTICK; case 107: return SDL_CONTROLLER_BUTTON_RIGHTSTICK;
    case 108: return SDL_CONTROLLER_BUTTON_START; case 109: case 4: return SDL_CONTROLLER_BUTTON_BACK; case 110: return SDL_CONTROLLER_BUTTON_GUIDE;      /* (4: Back, which is what some call theirs) */
    case 19: return SDL_CONTROLLER_BUTTON_DPAD_UP; case 20: return SDL_CONTROLLER_BUTTON_DPAD_DOWN; case 21: return SDL_CONTROLLER_BUTTON_DPAD_LEFT; case 22: return SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
    default: return -1;
    }
}
static int og_pad_source(int32_t source) { return (source & 0x00000401) == 0x00000401 || (source & 0x01000010) == 0x01000010; }      /* AINPUT_SOURCE_GAMEPAD, _JOYSTICK */

static void og_pad_button(int b, int down) {
    if (b < 0 || g_pad.button[b] == (Uint8)(down != 0)) return;
    g_pad.button[b] = (Uint8)(down != 0);
    SDL_Event e; memset(&e, 0, sizeof e); e.type = down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP; e.cbutton.which = 0; e.cbutton.button = (Uint8)b; e.cbutton.state = down ? SDL_PRESSED : SDL_RELEASED; SDL_PushEvent(&e);
}
static void og_pad_axis(int a, float v) {
    int q = (int)(v * 32767.0f); if (q > 32767) q = 32767; if (q < -32767) q = -32767;
    if (g_pad.axis[a] == q) return;
    g_pad.axis[a] = (Sint16)q;
    SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERAXISMOTION; e.caxis.which = 0; e.caxis.axis = (Uint8)a; e.caxis.value = (Sint16)q; SDL_PushEvent(&e);
}
/* everything let go of: the game has lost the screen, or another one is touched */
static void og_pad_rest(void) { for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++) og_pad_button(b, 0); for (int a = 0; a < SDL_CONTROLLER_AXIS_MAX; a++) og_pad_axis(a, 0.0f); }
static void og_pad_is(int32_t device) {
    if (g_pad.here && g_pad.device == device) return;
    og_pad_rest(); g_pad.device = device; if (g_pad.here) return;
    g_pad.here = 1; SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_CONTROLLERDEVICEADDED; e.cdevice.which = 0; SDL_PushEvent(&e);
}
/* a key of a controller: 1. Its triggers may be keys as well (104, 105); then a trigger is all or nothing */
static int og_pad_key(int32_t device, int32_t source, int32_t keycode, int down) {
    const int b = og_pad_button_of(keycode), trigger = keycode == 104 || keycode == 105;
    if ((b < 0 && !trigger) || (!og_pad_source(source) && !(keycode >= 96 && keycode <= 110))) return 0;
    og_pad_is(device);
    if (trigger) og_pad_axis(keycode == 104 ? SDL_CONTROLLER_AXIS_TRIGGERLEFT : SDL_CONTROLLER_AXIS_TRIGGERRIGHT, down ? 1.0f : 0.0f); else og_pad_button(b, down);
    return 1;
}
/* its sticks, triggers and hat: v as OG_PAD_AXIS. hat: it has moved a hat before, else the D-pad is keys and this may not let go of them */
static void og_pad_axes(int32_t device, const float *v) {
    static int hat; og_pad_is(device);
    og_pad_axis(SDL_CONTROLLER_AXIS_LEFTX, v[0]); og_pad_axis(SDL_CONTROLLER_AXIS_LEFTY, v[1]); og_pad_axis(SDL_CONTROLLER_AXIS_RIGHTX, v[2]); og_pad_axis(SDL_CONTROLLER_AXIS_RIGHTY, v[3]);
    if (v[4] != 0.0f || v[5] != 0.0f) hat = 1;
    if (hat) { og_pad_button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, v[4] < -0.5f); og_pad_button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, v[4] > 0.5f); og_pad_button(SDL_CONTROLLER_BUTTON_DPAD_UP, v[5] < -0.5f); og_pad_button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, v[5] > 0.5f); }
    static int pulls; const float l = v[6] > v[9] ? v[6] : v[9], r = v[7] > v[8] ? v[7] : v[8]; if (l > 0.0f || r > 0.0f) pulls = 1;      /* the same for triggers that are axes */
    if (pulls) { og_pad_axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, l); og_pad_axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, r); }
}

int SDL_NumJoysticks(void) { return g_pad.here; }
SDL_bool SDL_IsGameController(int i) { return i == 0 && g_pad.here ? SDL_TRUE : SDL_FALSE; }
SDL_GameController *SDL_GameControllerOpen(int i) { if (i || !g_pad.here) { SDL_SetError("no such controller"); return NULL; } g_pad.open = 1; return (SDL_GameController *)&g_pad; }
void SDL_GameControllerClose(SDL_GameController *g) { (void)g; g_pad.open = 0; }
const char *SDL_GameControllerName(SDL_GameController *g) { (void)g; return "controller"; }
SDL_GameControllerType SDL_GameControllerGetType(SDL_GameController *g) { (void)g; return SDL_CONTROLLER_TYPE_UNKNOWN; }      /* the maker is Java's to say: letters */
Uint8 SDL_GameControllerGetButton(SDL_GameController *g, SDL_GameControllerButton b) { return g && b >= 0 && b < SDL_CONTROLLER_BUTTON_MAX ? g_pad.button[b] : 0; }
Sint16 SDL_GameControllerGetAxis(SDL_GameController *g, SDL_GameControllerAxis a) { return g && a >= 0 && a < SDL_CONTROLLER_AXIS_MAX ? g_pad.axis[a] : 0; }
SDL_Joystick *SDL_GameControllerGetJoystick(SDL_GameController *g) { return (SDL_Joystick *)g; }
SDL_JoystickID SDL_JoystickInstanceID(SDL_Joystick *j) { return j ? 0 : -1; }
#endif
