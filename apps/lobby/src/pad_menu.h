/* pad_menu.h -- a controller in the menus, on the cards, in the shops (plumbing only).
 *
 * Founder 2026-12-29: "can we work on making all the menues and the cards etc work with the controller? especially the D pad". What a button
 * is on which screen is PARENA (packages/simulation/pad_rules.h); this reads SDL's controller, repeats a held D-pad, moves the light over
 * what has a number and no cursor, and sends keys as a keyboard does, so every screen goes on working the way it did. main.c says what is in
 * front (pad_host.h).
 *
 * The first controller there is, is the one. */
#ifndef SHANKPIT_PAD_MENU_H
#define SHANKPIT_PAD_MENU_H
#include <SDL2/SDL.h>

/* what the host answers */
typedef struct {
    int (*screen)(void);                                     /* pad_play() .. ; -1: the controller belongs to somebody else just now */
    int (*choices)(int screen, int *keys, int most, int *at, unsigned *since);      /* the keys of what can be chosen, in order; the one you are at; since: another number when they are others */
    int (*act)(int code);                                    /* a code that is no key (pad_code_*), 1: it did something with it */
    int (*snug)(void);
} PadHost;
void pad_menu_host(const PadHost *h);

void pad_menu_open_first(void);                              /* at the start: one that is plugged in already */
/* every event comes here before anything else sees it. 1: it was the controller's, and is dealt with */
int  pad_menu_event(const SDL_Event *e);
void pad_menu_frame(void);                                   /* once a frame, after the events: the D-pad held, the stick, the light */

void pad_menu_press(SDL_Keycode sym);                        /* a key, down and up again, as a keyboard sends it */
SDL_GameController *pad_menu_pad(void);                      /* NULL: there is none */
/* for the game: is it down? Not if it went down on a menu and has not been let go of since */
int  pad_menu_down(int button);
int  pad_menu_light(void);                                   /* the key of the choice that is lit, 0 none */
/* the last thing they touched was the controller: then the words on the screen are about its buttons. 0 no, 1 letters, 2 PlayStation's signs */
int  pad_menu_kind(void);

/* its buttons in a line of text: a letter of their own (draw_string, lang_width), pad_sign(SDL's number, or one of these) */
enum { PAD_SIGN_CROSS = 16, PAD_SIGN_SIDES, PAD_SIGN_HEIGHT };      /* the D-pad: all of it, left and right, up and down */
const char *pad_sign(int button);
/* the phrase as it is; or, when the controller is what they use, in their language with the key in it that stands alone ("F  DRIVE") as the button */
const char *pad_say(const char *phrase, const char *key, int button);
const char *pad_keys(const char *s);                         /* the same for a line that says [ENTER], [ARROWS], ESC .. */
/* what a key is called on the screen: the button, or the key itself */
const char *pad_or(int button, const char *key);
/* draws one: c is what pad_sign wrote (0xE000 + the number), (x, y) its line as draw_string has it, size a cell. dark: only its shadow */
void pad_sign_draw(unsigned c, float x, float y, float size, int dark);
#define PAD_SIGN_FIRST 0xE000u
#define PAD_SIGN_LAST  0xE01Fu
#endif
