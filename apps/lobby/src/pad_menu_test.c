/* pad_menu_test.c -- the controller's plumbing with a controller made up here (`make test-pad-menu`): what the game then hears as keys, and the rules under it. */
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Uint32 clock_ms = 1000;
static SDL_Event pushed[1024]; static int n_pushed;
static int fake_push(SDL_Event *e) { if (n_pushed < 1024) pushed[n_pushed++] = *e; return 1; }
static Uint8 down_[32]; static Sint16 axis_[8]; static int a_pad;
static SDL_GameController *fake_open(int i) { (void)i; return (SDL_GameController *)&a_pad; }
#define SDL_GetTicks() clock_ms
#define SDL_PushEvent fake_push
#define SDL_GameControllerOpen fake_open
#define SDL_GameControllerName(p) "a made up one"
#define SDL_GameControllerClose(p) ((void)(p))
#define SDL_GameControllerGetJoystick(p) NULL
#define SDL_JoystickInstanceID(j) 7
#define SDL_GameControllerGetButton(p, b) down_[b]
#define SDL_GameControllerGetAxis(p, a) axis_[a]
#define SDL_GameControllerGetType(p) type_
static SDL_GameControllerType type_ = SDL_CONTROLLER_TYPE_XBOX360;
#define SDL_NumJoysticks() 0
#include "pad_menu.c"
const char *tr(const char *s) { return !strcmp(s, "F  DRIVE") ? "F  FAHREN" : s; }
void draw_string(const char *s, float x, float y, float size) { (void)s; (void)x; (void)y; (void)size; }

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s: ", __LINE__, #c); printf(__VA_ARGS__); puts(""); } } while (0)
static int scr, keys_[16], n_keys, at_, acted, acts, does_it, snug_; static unsigned since_ = 1;
static int h_screen(void) { return scr; }
static int h_choices(int s, int *k, int most, int *at, unsigned *since) { (void)s; (void)most; memcpy(k, keys_, sizeof(int) * (size_t)n_keys); *at = at_; *since = since_; return n_keys; }
static int h_act(int c) { acted = c; acts++; return does_it; }
static int h_snug(void) { return snug_; }
static int button(int b, int on) { SDL_Event e; SDL_zero(e); e.type = on ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP; e.cbutton.button = (Uint8)b; down_[b] = (Uint8)on; return pad_menu_event(&e); }
/* the keys that were sent since, pressed ones; the last of them in *last */
static int sent(SDL_Keycode *last) { int n = 0; for (int i = 0; i < n_pushed; i++) if (pushed[i].type == SDL_KEYDOWN) { n++; if (last) *last = pushed[i].key.keysym.sym; } n_pushed = 0; return n; }
static SDL_Keycode tap(int b) { SDL_Keycode k = 0; sent(NULL); button(b, 1); int n = sent(&k); button(b, 0); return n == 1 ? k : n ? -1 : 0; }
static void wait_(int ms) { for (int t = 0; t < ms; t += 16) { clock_ms += 16; pad_menu_frame(); } }
static void show(int s, int n, const char *k) { scr = s; n_keys = n; for (int i = 0; i < n; i++) keys_[i] = k[i]; since_++; pad_menu_frame(); }
enum { A, B, X_, Y, BACK, GUIDE, START, L3, R3, LB, RB, UP, DOWN, LEFT, RIGHT };

int main(void) {
    static const PadHost h = { h_screen, h_choices, h_act, h_snug }; pad_menu_host(&h); SDL_Event e; SDL_zero(e);
    CHECK(!pad_menu_kind() && !pad_menu_down(A), "nothing plugged in"); CHECK(!strcmp(pad_say("F  DRIVE", "F", 3), "F  DRIVE") && !strcmp(pad_or(3, "E"), "E"), "and the words are about keys");
    e.type = SDL_CONTROLLERDEVICEADDED; pad_menu_event(&e); CHECK(pad_menu_pad() != NULL, "it is the one"); CHECK(!pad_menu_kind(), "not used yet");

    /* a list: the arrows, Enter, Escape */
    show(pad_list(), 0, ""); CHECK(tap(UP) == SDLK_UP && tap(DOWN) == SDLK_DOWN && tap(LEFT) == SDLK_LEFT && tap(RIGHT) == SDLK_RIGHT && tap(A) == SDLK_RETURN && tap(B) == SDLK_ESCAPE, "the D-pad is the arrows");
    CHECK(pad_menu_kind() == 1, "it is what they use now"); type_ = SDL_CONTROLLER_TYPE_PS5; CHECK(pad_menu_kind() == 2, "PlayStation's have signs"); type_ = SDL_CONTROLLER_TYPE_XBOX360;
    /* held it goes on: once, a while, then at a run; let go of it stops */
    sent(NULL); button(DOWN, 1); CHECK(sent(NULL) == 1, "at once"); wait_(380); CHECK(sent(NULL) == 0, "not yet again"); wait_(1200); int n = sent(NULL); CHECK(n >= 7 && n <= 12, "%d in the next 1.2 s", n); button(DOWN, 0); wait_(600); CHECK(sent(NULL) == 0, "and it stops");
    /* the stick is one too, one step a push */
    axis_[SDL_CONTROLLER_AXIS_LEFTY] = 30000; wait_(100); SDL_Keycode k = 0; CHECK(sent(&k) == 1 && k == SDLK_DOWN, "the stick down"); axis_[SDL_CONTROLLER_AXIS_LEFTY] = 14000; wait_(1000); n = sent(NULL); CHECK(n > 3, "halfway back it is still held: %d", n);
    axis_[SDL_CONTROLLER_AXIS_LEFTY] = 0; wait_(600); CHECK(sent(NULL) == 0, "let go of"); axis_[SDL_CONTROLLER_AXIS_LEFTX] = 12000; wait_(600); CHECK(sent(NULL) == 0, "a drift is no push"); axis_[SDL_CONTROLLER_AXIS_LEFTX] = 0; wait_(16);

    /* cards in the middle of a fight: he runs, and jumps */
    show(pad_play(), 0, ""); axis_[SDL_CONTROLLER_AXIS_LEFTX] = 32000; button(A, 1); CHECK(pad_menu_down(A) && sent(NULL) == 0, "A is a jump"); wait_(200);
    show(pad_cards(), 3, "123"); CHECK(pad_menu_light() == '2', "the middle one is lit"); button(A, 0); CHECK(tap(A) == 0, "a jump that came too late takes no card"); wait_(300); CHECK(pad_menu_light() == '2' && sent(NULL) == 0, "nor does the stick he ran with move the light");
    wait_(100); CHECK(tap(LEFT) == 0 && pad_menu_light() == '1', "left"); CHECK(tap(LEFT) == 0 && pad_menu_light() == '3', "and round"); axis_[SDL_CONTROLLER_AXIS_LEFTX] = 0; wait_(32); axis_[SDL_CONTROLLER_AXIS_LEFTX] = -32000; wait_(32); CHECK(pad_menu_light() == '2', "the stick, let go of and pushed again"); axis_[SDL_CONTROLLER_AXIS_LEFTX] = 0; wait_(32);
    CHECK(tap(B) == 0 && tap(X_) == 0 && tap(Y) == 0 && pad_menu_light() == '2', "there is no way round them"); CHECK(tap(START) == SDLK_ESCAPE, "but the menu");
    sent(NULL); button(A, 1); CHECK(sent(&k) == 1 && k == '2', "taken"); show(pad_play(), 0, ""); CHECK(!pad_menu_down(A), "the press that took it is no jump"); button(A, 0); button(A, 1); CHECK(pad_menu_down(A), "the next one is"); button(A, 0);
    show(pad_cards(), 3, "123"); wait_(500); tap(RIGHT); CHECK(pad_menu_light() == '3', "on the third"); show(pad_cards(), 3, "123"); CHECK(pad_menu_light() == '2' && tap(A) == 0, "others: from the middle again, and wait again");

    /* the end of a run, a shop, a lift */
    show(pad_end(), 3, "rv\033"); CHECK(pad_menu_light() == 'r' && tap(B) == 0 && tap(START) == 0, "a crouch does not leave"); wait_(720); CHECK(tap(B) == 27, "B is back"); tap(RIGHT); CHECK(tap(A) == 'v', "watch it");
    show(pad_shop(), 4, "123\033"); wait_(220); tap(RIGHT); tap(DOWN); CHECK(pad_menu_light() == 27, "the door is under the shelf"); tap(UP); CHECK(pad_menu_light() == '2', "and the shelf over the door"); tap(RIGHT); tap(RIGHT); CHECK(pad_menu_light() == '1', "round the shelf, without the door"); CHECK(tap(B) == 27, "out");
    at_ = 3; show(pad_lift(), 9, "123456789"); CHECK(pad_menu_light() == '4', "the storey you are on"); tap(UP); CHECK(pad_menu_light() == '5', "up is up"); for (int i = 0; i < 12; i++) tap(UP); CHECK(pad_menu_light() == '9', "to the top and no further"); CHECK(tap(A) == '9', "there");
    axis_[SDL_CONTROLLER_AXIS_LEFTY] = 32000; wait_(900); CHECK(pad_menu_light() == '9', "the stick walks you out of it"); axis_[SDL_CONTROLLER_AXIS_LEFTY] = 0; button(B, 1); CHECK(pad_menu_down(B), "and you may crouch"); button(B, 0); at_ = 0;

    /* while you play */
    show(pad_play(), 0, ""); CHECK(tap(START) == SDLK_ESCAPE && tap(BACK) == 'p' && tap(UP) == 'q', "the menu, the phone, the ultimate"); does_it = 1; acts = 0; tap(LEFT); CHECK(acted == pad_code_last_gun(), "guns left"); tap(RIGHT); CHECK(acted == pad_code_next_gun() && acts == 2, "and right");
    does_it = 1; button(Y, 1); CHECK(acted == pad_code_do() && !pad_menu_down(Y), "Y did what the words said: it opens no car as well"); button(Y, 0); does_it = 0; button(Y, 1); CHECK(pad_menu_down(Y), "there were none: it is Y"); button(Y, 0);
    sent(NULL); button(RB, 1); CHECK(sent(&k) == 1 && k == 'e' && pad_menu_down(RB), "E, and held: it raises the dead"); button(RB, 0); button(DOWN, 1); CHECK(pad_menu_down(DOWN) && sent(NULL) == 0, "the scent is held"); button(DOWN, 0);
    snug_ = 1; CHECK(tap(DOWN) == 'b' && tap(LEFT) == '1' && tap(RIGHT) == '2' && tap(X_) == '3' && tap(RB) == 'h', "in SNUGPIT the bag, what you could say, and the skateboard; no guns"); snug_ = 0;
    scr = -1; CHECK(!button(A, 1) && sent(NULL) == 0, "a level in front has it"); button(A, 0);
    for (int s = 0; s < pad_screens(); s++) for (int b = 0; b < 15; b++) { int c = pad_key(s, b, 0); CHECK(c == 0 || (c > 7 && c < 128) || (c > 1000 && c < 1017), "%d on %d is %d", b, s, c); if (s && s != pad_cards() && s != pad_lift() && s != pad_again() && b == START) CHECK(c, "start does something on %d", s); }
    for (int s = 1; s < pad_screens(); s++) { int out = 0; for (int b = 0; b < 15; b++) out |= pad_key(s, b, 0) == 27 || pad_key(s, b, 0) == 8; CHECK(out || s == pad_front(), "there is a way out of %d", s); }

    /* the first page: SETTINGS is somewhere the arrows go, from every side, and back */
    { int tiles = 5, langs = 13, cols = 3, corner = tiles + langs, in = 0; for (int sel = 0; sel < corner; sel++) for (int d = 0; d < 4; d++) in += pad_front_down(sel, tiles, langs, cols, d == 2 ? -1 : d == 3, d == 0 ? -1 : d == 1);
      CHECK(in == 3, "up from STORY, on from the last one, down out of the third column: %d", in); CHECK(pad_front_down(0, tiles, langs, cols, 0, -1) && pad_front_down(corner - 1, tiles, langs, cols, 1, 0) && pad_front_down(tiles + 11, tiles, langs, cols, 0, 1), "those");
      CHECK(pad_front_up(tiles, langs, cols, 0, 1) == 0 && pad_front_up(tiles, langs, cols, -1, 0) == corner - 1 && pad_front_up(tiles, langs, cols, 0, -1) == tiles + 11 && pad_front_up(tiles, langs, cols, 1, 0) == corner, "and back"); }

    /* the words */
    scr = pad_play(); tap(L3); CHECK(!strcmp(pad_say("F  DRIVE", "F", 3), "\xEE\x80\x83  FAHREN"), "the button in their language"); CHECK(!strcmp(pad_say("AN OFFER", "F", 3), "AN OFFER"), "not inside a word"); CHECK(!strcmp(pad_keys("[ARROWS] MOVE  [ENTER] OPEN"), "\xEE\x80\x90 MOVE  \xEE\x80\x80 OPEN"), "all of them");
    SDL_zero(e); e.type = SDL_KEYDOWN; pad_menu_event(&e); CHECK(pad_menu_kind(), "a key sent from here is not a hand on the keyboard"); e.key.windowID = 1; pad_menu_event(&e); CHECK(!pad_menu_kind() && !pad_menu_light(), "that is: the words are about keys again");
    tap(L3); SDL_zero(e); e.type = SDL_CONTROLLERDEVICEREMOVED; e.cdevice.which = 7; button(A, 1); pad_menu_event(&e); CHECK(!pad_menu_pad() && !pad_menu_down(A) && !pad_menu_kind(), "pulled out");
    printf("pad_menu_test: %d checks, %d failures\n", checks, fails); return fails != 0;
}
