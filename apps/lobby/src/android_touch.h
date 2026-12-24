#ifndef SHANKPIT_ANDROID_TOUCH_H
#define SHANKPIT_ANDROID_TOUCH_H
/* android_touch.h -- touch controls for the native Android lobby (plumbing only).
 *
 * Every decision (which control a finger is on, the stick dead zone, when a WASD key counts as held, look
 * sensitivity) is the PARENA mod PARENA/stdlib/shankpit/touch_rules.prn, generated into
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
/* which action bar slot (1..10, 0 none) is at this pixel of the window: a tap there is that slot's number key */
void android_touch_set_slots(int (*at)(int px, int py));
/* Cards to choose from are on the screen, and have been since up_since (SDL_GetTicks): at() says which one is at this pixel of the
 * window, 1.. or 0. Every new finger is for them, and the one taken arrives as its number key (PARENA touch-card-takes). NULL:
 * there are none. Call it once a frame. */
void android_touch_set_cards(int (*at)(int px, int py), Uint32 up_since);
int android_touch_card(void);             /* the card a finger is on now, 1.., 0 none: light it */
/* Draws the stick and buttons (GL, call just before the buffer swap). No-op outside a game. */
void android_touch_draw(int win_w, int win_h);
#endif
