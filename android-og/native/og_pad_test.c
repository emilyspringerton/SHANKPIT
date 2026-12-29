/* og_pad_test.c -- the no-Java tablet's controller with Android's events made up here (`make test-pad-menu`). */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
static SDL_Event pushed[256]; static int n_pushed;
#define SDL_PushEvent og_push
#define SDL_SetError(...) ((void)0)
#define SDL_NumJoysticks og_NumJoysticks
#define SDL_IsGameController og_IsGameController
#define SDL_GameControllerOpen og_Open
#define SDL_GameControllerClose og_Close
#define SDL_GameControllerName og_Name
#define SDL_GameControllerGetType og_GetType
#define SDL_GameControllerGetButton og_GetButton
#define SDL_GameControllerGetAxis og_GetAxis
#define SDL_GameControllerGetJoystick og_GetJoystick
#define SDL_JoystickInstanceID og_InstanceID
static int og_push(SDL_Event *e) { if (n_pushed < 256) pushed[n_pushed++] = *e; return 1; }
#include "og_pad.h"
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, what); } } while (0)
#define PAD 0x00000501      /* gamepad and keyboard, as they come */
#define STICK 0x01000010
static int saw(Uint32 type, int which) { int n = 0; for (int i = 0; i < n_pushed; i++) n += pushed[i].type == type && (which < 0 || (type == SDL_CONTROLLERAXISMOTION ? pushed[i].caxis.axis : pushed[i].cbutton.button) == which); return n; }
int main(void) {
    CHECK(og_NumJoysticks() == 0 && !og_Open(0), "none"); CHECK(!og_pad_key(3, 0x101, 19, 1), "a keyboard's arrow is a keyboard's"); CHECK(!og_pad_key(3, 0x101, 4, 1) && og_NumJoysticks() == 0, "and its Back");
    CHECK(og_pad_key(7, PAD, 96, 1), "A"); CHECK(saw(SDL_CONTROLLERDEVICEADDED, -1) == 1 && pushed[0].type == SDL_CONTROLLERDEVICEADDED && saw(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLER_BUTTON_A) == 1, "there it is, and then its button");
    SDL_GameController *g = og_Open(0); CHECK(g && og_NumJoysticks() == 1 && og_IsGameController(0) && og_InstanceID(og_GetJoystick(g)) == 0, "it can be had"); CHECK(og_GetButton(g, SDL_CONTROLLER_BUTTON_A), "held"); n_pushed = 0;
    CHECK(og_pad_key(7, PAD, 96, 1) && n_pushed == 0, "Android says it again and again while it is held"); og_pad_key(7, PAD, 96, 0); CHECK(saw(SDL_CONTROLLERBUTTONUP, -1) == 1 && !og_GetButton(g, SDL_CONTROLLER_BUTTON_A), "let go of"); n_pushed = 0;
    og_pad_key(7, PAD, 20, 1); CHECK(og_GetButton(g, SDL_CONTROLLER_BUTTON_DPAD_DOWN), "a D-pad of keys"); { float v[OG_PAD_AXES] = { 0.5f }; og_pad_axes(7, v); CHECK(og_GetButton(g, SDL_CONTROLLER_BUTTON_DPAD_DOWN) && og_GetAxis(g, SDL_CONTROLLER_AXIS_LEFTX) > 16000, "the stick does not let go of it"); } og_pad_key(7, PAD, 20, 0); n_pushed = 0;
    { float v[OG_PAD_AXES] = { 0, 0, -1, 1, 1, 0, 0, 0, 0.75f, 0.25f }; og_pad_axes(7, v); CHECK(og_GetButton(g, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) && saw(SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) == 1, "a D-pad that is a hat"); CHECK(og_GetAxis(g, SDL_CONTROLLER_AXIS_RIGHTX) == -32767 && og_GetAxis(g, SDL_CONTROLLER_AXIS_RIGHTY) == 32767, "the other stick"); CHECK(og_GetAxis(g, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 24000 && og_GetAxis(g, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 8000, "triggers called gas and brake");
      v[4] = 0; v[5] = -1; og_pad_axes(7, v); CHECK(!og_GetButton(g, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) && og_GetButton(g, SDL_CONTROLLER_BUTTON_DPAD_UP), "right, then up"); }
    og_pad_rest(); { int on = 0; for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++) on |= og_GetButton(g, b); for (int a = 0; a < SDL_CONTROLLER_AXIS_MAX; a++) on |= og_GetAxis(g, a); CHECK(!on, "nothing is held when the screen is lost"); }
    og_pad_key(7, PAD, 109, 1); n_pushed = 0; og_pad_key(9, PAD, 97, 1); CHECK(!og_GetButton(g, SDL_CONTROLLER_BUTTON_BACK) && og_GetButton(g, SDL_CONTROLLER_BUTTON_B) && !saw(SDL_CONTROLLERDEVICEADDED, -1), "another one takes over, and what the first held is let go of");
    CHECK(og_pad_key(9, PAD, 105, 1) && og_GetAxis(g, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) == 32767, "a trigger that is a key"); CHECK(!og_pad_key(9, PAD, 24, 1), "the volume is not its business");
    printf("og_pad_test: %d checks, %d failures\n", checks, fails); return fails != 0;
}
