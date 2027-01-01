#ifndef SHANKPIT_ANDROID_TOUCH_H
#define SHANKPIT_ANDROID_TOUCH_H
/* android_touch.h -- touch controls for the native Android lobby (plumbing only).
 *
 * Every decision (where the controls are and how big, which one a finger is on, how a push of the stick is walked with, how far a drag
 * turns you) is the PARENA mod PARENA/stdlib/shankpit/touch_rules.prn, generated into
 * packages/simulation/touch_rules.c. This file only reads SDL finger events, calls those rules, and feeds
 * the result to the lobby the way a keyboard and mouse would.
 *
 * Active only while the lobby has the mouse captured (SDL_GetRelativeMouseMode(), i.e. in a game). In menus
 * SDL's own touch->mouse synthesis stays on, so taps click. */
#include <SDL2/SDL.h>

/* Returns 1 if the event was consumed (a finger in a game, or the mouse event SDL synthesised from one). */
int android_touch_handle(const SDL_Event *e, int win_w, int win_h);
/* Keyboard / mouse-button state with the touch controls merged in: drop-in for SDL_GetKeyboardState(NULL)
 * and SDL_GetMouseState(x, y). */
const Uint8 *android_touch_keys(void);
Uint32 android_touch_mouse_state(int *x, int *y);
/* BEDROCK RACERS: while racing the buttons are pedals (PARENA touch_race_role) and the stick steers analog */
void android_touch_set_racing(int racing);
int android_touch_steer_permille(void);   /* -1000..1000 (+ right), 0 with no thumb on the stick */
/* The way the stick is pushed, and how hard: walk with it as with a pad's. 0, and nothing written, with no thumb on it */
int android_touch_walk(float *fwd, float *str);
/* How fast a drag turns (1..10, 0: as the rules have it), and swap 1: the stick on the right, the buttons on the left */
void android_touch_settings(int look_speed, int swap);
int android_touch_look_speed(void);
int android_touch_swap(void);
/* What is drawn at this pixel of the window and has a key: the slots of the action bar, an ability's icon. at() names the key ('1', 'q':
 * SDL's keycode; 0 none). A finger there holds it, as one on a keyboard would. */
void android_touch_set_keys(int (*at)(int px, int py));
/* Something to choose from is on the screen, cards or the buttons of an end screen, and has been since up_since (SDL_GetTicks): at()
 * names the key of the one at this pixel, or 0. Every new finger is for them, and the one taken arrives as its key, pressed once
 * (PARENA touch-card-takes). NULL: there is none. Call it once a frame. */
void android_touch_set_choices(int (*at)(int px, int py), Uint32 up_since);
int android_touch_key(void);              /* the key of what a finger is on now, a choice or an icon, 0 none: light it */
/* A game at an arcade cabinet in front (level_shell.h): the same stick and buttons are its controller, and what each does is its own to say. Once
 * a frame, before level_shell_frame. In its menus a tap clicks as anywhere; the button that steps back from the machine is always there. */
void android_touch_level_frame(void);
int android_touch_fingers(void);          /* somebody has touched this screen */
/* Draws the stick and buttons (GL, call just before the buffer swap). No-op outside a game. */
void android_touch_draw(int win_w, int win_h);
#endif
