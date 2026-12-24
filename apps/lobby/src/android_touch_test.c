/* android_touch_test.c -- the touch plumbing with fingers made up here: what the lobby then reads as keys, buttons and mouse. */
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <stdio.h>
static SDL_bool in_a_game = SDL_TRUE;
static Uint32 clock_ms = 1000;
static SDL_Event pushed[64]; static int n_pushed;
static int fake_push(SDL_Event *e) { if (n_pushed < 64) pushed[n_pushed++] = *e; return 1; }
static const Uint8 no_keys[SDL_NUM_SCANCODES];
#define SDL_GetRelativeMouseMode() in_a_game
#define SDL_GetTicks() clock_ms
#define SDL_PushEvent fake_push
#define SDL_GetKeyboardState(n) no_keys
#define SDL_GetMouseState(x, y) 0u
#include "android_touch.c"
int level_shell_owns_input(void) { return 0; }
void level_shell_arcade_command(int c) { (void)c; }
int lm_cmd_suspend(void) { return 0; }
int tyler_deck_touch(int x, int y) { (void)x; (void)y; return 0; }

static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, what); } } while (0)
#define W 1600
#define H 1000
static float lx[8], ly[8];
static int finger(Uint32 type, int id, float x, float y) {
    SDL_Event e; SDL_zero(e);
    e.type = type; e.tfinger.fingerId = id; e.tfinger.x = x; e.tfinger.y = y;
    e.tfinger.dx = type == SDL_FINGERMOTION ? x - lx[id] : 0; e.tfinger.dy = type == SDL_FINGERMOTION ? y - ly[id] : 0;
    lx[id] = x; ly[id] = y;
    return android_touch_handle(&e, W, H);
}
#define DOWN(id, x, y) finger(SDL_FINGERDOWN, id, x, y)
#define DRAG(id, x, y) finger(SDL_FINGERMOTION, id, x, y)
#define UP(id) finger(SDL_FINGERUP, id, lx[id], ly[id])
static Uint32 mouse(void) { return android_touch_mouse_state(NULL, NULL); }
static int turned(int *dy) { int x = 0, y = 0; for (int i = 0; i < n_pushed; i++) if (pushed[i].type == SDL_MOUSEMOTION) { x += pushed[i].motion.xrel; y += pushed[i].motion.yrel; } n_pushed = 0; if (dy) *dy = y; return x; }
/* the bar's ten slots along the bottom, and Q, E, G over the middle of it */
static int on_screen(int px, int py) { return py > 910 && py < 985 && px >= 450 && px < 1150 ? '0' + ((px - 450) / 70 + 1) % 10 : py > 830 && py < 900 && px >= 700 && px < 910 ? "qeg"[(px - 700) / 70] : 0; }
static int held(SDL_Scancode s) { return android_touch_keys()[s]; }

static int cards(int px, int py) { return py < 200 || py > 600 ? 0 : px > 100 && px < 540 ? '1' : px > 580 && px < 1020 ? '2' : px > 1060 && px < 1500 ? '3' : 0; }
static int the_end(int px, int py) { return py < 800 || py > 900 ? 0 : px > 400 && px < 750 ? 'r' : px > 850 && px < 1200 ? SDLK_ESCAPE : 0; }
static int keys_sent(SDL_Keycode k) { int n = 0; for (int i = 0; i < n_pushed; i++) n += pushed[i].type == SDL_KEYDOWN && (!k || pushed[i].key.keysym.sym == k); return n; }

int main(void) {
    int dy;
    android_touch_set_keys(on_screen);
    /* FIRE: the left button, and a drag from it turns you, past a thumb's wobble */
    DOWN(1, 0.88f, 0.78f);
    CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "FIRE is the left button");
    DRAG(1, 0.885f, 0.78f); CHECK(turned(NULL) == 0, "a wobble turns nothing");
    DRAG(1, 0.80f, 0.78f); CHECK(turned(NULL) < -100, "a drag left from FIRE looks left (and picks the cut's side)");
    DRAG(1, 0.88f, 0.70f); turned(&dy); CHECK(dy < -50, "and up");
    DRAG(1, 0.88f, 0.701f); DRAG(1, 0.88f, 0.71f); turned(&dy); CHECK(dy > 0, "once a drag, small moves count too");
    CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "still held, wherever it went");
    clock_ms += 500; UP(1); CHECK(mouse() == 0, "let go");
    /* GUARD: the right one, held with FIRE at the same time */
    DOWN(2, 0.585f, 0.745f); DOWN(1, 0.88f, 0.78f);
    CHECK(mouse() == (SDL_BUTTON(SDL_BUTTON_LEFT) | SDL_BUTTON(SDL_BUTTON_RIGHT)), "GUARD is the right button, both at once");
    n_pushed = 0; DRAG(2, 0.65f, 0.745f); CHECK(turned(NULL) > 80, "a drag from GUARD turns you: the side you guard");
    clock_ms += 500; UP(1); CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_RIGHT), "FIRE up, GUARD still held");
    UP(2); CHECK(mouse() == 0, "both up");
    DRAG(2, 0.4f, 0.4f); CHECK(turned(NULL) == 0, "a finger that let go turns nothing");
    /* a tap between two frames is still a shot, and only one */
    DOWN(1, 0.88f, 0.78f); UP(1);
    CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "a tap that is over already still fires"); clock_ms += 100; CHECK(mouse() == 0, "for a moment");
    /* the slots of the bar */
    DOWN(3, 0.51f, 0.95f); UP(3);
    CHECK(android_touch_keys()[SDL_SCANCODE_6] == 1 && !android_touch_keys()[SDL_SCANCODE_5], "a tap on slot 6 is the 6 key: the katana");
    CHECK(mouse() == 0, "and not a shot"); clock_ms += 100; CHECK(!android_touch_keys()[SDL_SCANCODE_6], "then it is let go");
    DOWN(3, 0.70f, 0.95f); CHECK(android_touch_keys()[SDL_SCANCODE_0] == 1, "slot 10 is the 0 key, beside CROUCH"); UP(3); clock_ms += 100;
    DOWN(3, 0.68f, 0.92f); CHECK(android_touch_keys()[SDL_SCANCODE_LCTRL] == 1 && !android_touch_keys()[SDL_SCANCODE_0], "where CROUCH hangs over the bar it is CROUCH"); UP(3);
    CHECK(!android_touch_keys()[SDL_SCANCODE_LCTRL], "let go");
    DOWN(3, 0.30f, 0.95f); CHECK(android_touch_keys()[SDL_SCANCODE_1] == 1, "slot 1, on the stick's side"); DRAG(3, 0.30f, 0.60f);
    CHECK(!android_touch_keys()[SDL_SCANCODE_W], "and the finger does not walk you off"); UP(3); clock_ms += 100;
    /* Q, E and G: the event a keyboard sends, once, and held as long as the finger is */
    n_pushed = 0; DOWN(3, 0.46f, 0.865f); CHECK(keys_sent(SDLK_q) == 1 && pushed[0].key.keysym.scancode == SDL_SCANCODE_Q && android_touch_key() == 'q', "a finger on Q is the Q key, and Q is lit");
    CHECK(keys_sent(0) == 1 && mouse() == 0, "and nothing else"); UP(3); CHECK(n_pushed == 2 && pushed[1].type == SDL_KEYUP && pushed[1].key.keysym.sym == SDLK_q && !android_touch_key(), "up again"); clock_ms += 100;
    DOWN(3, 0.50f, 0.865f); clock_ms += 900; CHECK(held(SDL_SCANCODE_E) && !held(SDL_SCANCODE_Q) && !held(SDL_SCANCODE_G), "E is held while the finger is"); DRAG(3, 0.55f, 0.50f); CHECK(held(SDL_SCANCODE_E), "wherever it slides");
    DOWN(6, 0.545f, 0.865f); CHECK(held(SDL_SCANCODE_E) && held(SDL_SCANCODE_G), "G too, with another"); n_pushed = 0; DOWN(5, 0.50f, 0.865f); UP(5); CHECK(!n_pushed && held(SDL_SCANCODE_E), "a third on E changes nothing");
    UP(3); clock_ms += 100; CHECK(!held(SDL_SCANCODE_E) && held(SDL_SCANCODE_G), "let go of, one by one"); UP(6); clock_ms += 100; CHECK(!held(SDL_SCANCODE_G) && !android_touch_key(), "none left");
    DOWN(3, 0.50f, 0.865f); UP(3); CHECK(held(SDL_SCANCODE_E), "a tap between two frames is seen by the next"); clock_ms += 100; CHECK(!held(SDL_SCANCODE_E), "and only that");
    /* USE is F both ways: a door asks each frame whether it is held */
    n_pushed = 0; DOWN(3, 0.72f, 0.60f); CHECK(keys_sent(SDLK_f) == 1 && held(SDL_SCANCODE_F), "USE is the F key, and held: a car's door opens"); clock_ms += 500; CHECK(held(SDL_SCANCODE_F), "still"); UP(3); CHECK(!held(SDL_SCANCODE_F) && n_pushed == 2, "let go");
    DOWN(3, 0.72f, 0.60f); UP(3); CHECK(held(SDL_SCANCODE_F), "a quick tap opens it too"); clock_ms += 100; n_pushed = 0;
    /* walk, look and guard together */
    DOWN(4, 0.15f, 0.72f); DRAG(4, 0.15f, 0.55f); CHECK(android_touch_keys()[SDL_SCANCODE_W] == 1, "the stick walks");
    DOWN(5, 0.60f, 0.30f); n_pushed = 0; DRAG(5, 0.603f, 0.30f); CHECK(turned(NULL) > 0, "LOOK has no slack");
    DOWN(2, 0.585f, 0.745f); CHECK(android_touch_keys()[SDL_SCANCODE_W] && mouse() == SDL_BUTTON(SDL_BUTTON_RIGHT), "three fingers, three jobs");
    UP(2); UP(4); UP(5); clock_ms += 500; n_pushed = 0;
    /* cards to choose from. A thumb is on FIRE and one on the stick when they come up, 5 s in */
    DOWN(1, 0.88f, 0.78f); DOWN(4, 0.15f, 0.72f); DRAG(4, 0.15f, 0.55f); n_pushed = 0;
    clock_ms = 5000; android_touch_set_choices(cards, 5000);
    DRAG(1, 0.80f, 0.45f); UP(1); CHECK(!keys_sent(0) && !android_touch_key(), "a thumb that was on FIRE, dragged over a card and let go, takes nothing");
    clock_ms += 100; CHECK(mouse() == 0, "and FIRE is let go of");
    DOWN(1, 0.80f, 0.45f); CHECK(android_touch_key() == '3', "a card is lit under a finger"); clock_ms += 900; UP(1);
    CHECK(!keys_sent(0) && !android_touch_key(), "one that came down in the first moment was meant for something else");
    n_pushed = 0; DOWN(1, 0.50f, 0.45f); clock_ms += 60; CHECK(android_touch_key() == '2' && !keys_sent(0), "pressed, not taken yet"); UP(1);
    CHECK(keys_sent(SDLK_2) == 1 && n_pushed == 2 && pushed[0].type == SDL_KEYDOWN && pushed[1].type == SDL_KEYUP && pushed[0].key.keysym.scancode == SDL_SCANCODE_2, "let go on it: the 2 key, once, down and up");
    CHECK(!android_touch_keys()[SDL_SCANCODE_2], "it is not held: the bar does not see it");
    n_pushed = 0; DOWN(1, 0.50f, 0.45f); DRAG(1, 0.80f, 0.45f); CHECK(!android_touch_key(), "slid off: not lit"); UP(1); CHECK(!keys_sent(0), "and not taken, nor is the one it came off on");
    DOWN(1, 0.50f, 0.45f); DRAG(1, 0.80f, 0.45f); DRAG(1, 0.51f, 0.46f); CHECK(android_touch_key() == '2', "slid back"); UP(1); CHECK(keys_sent(SDLK_2) == 1, "is taken");
    n_pushed = 0; DOWN(1, 0.50f, 0.45f); DOWN(6, 0.20f, 0.45f); UP(6); CHECK(!keys_sent(0) && android_touch_key() == '2', "a second finger is nobody's"); UP(1); CHECK(keys_sent(SDLK_2) == 1, "the first one's counts");
    n_pushed = 0; DOWN(1, 0.88f, 0.78f); DOWN(3, 0.51f, 0.95f);
    CHECK(mouse() == 0 && !android_touch_keys()[SDL_SCANCODE_6] && !keys_sent(0), "beside the cards there is no FIRE and no bar"); UP(1); UP(3);
    CHECK(android_touch_keys()[SDL_SCANCODE_W] == 1, "the stick that was held is still held"); UP(4); CHECK(!android_touch_keys()[SDL_SCANCODE_W], "till it is let go");
    n_pushed = 0; DOWN(1, 0.50f, 0.45f); android_touch_set_choices(cards, clock_ms); CHECK(!android_touch_key(), "the next cards: not the ones it pressed"); UP(1); CHECK(!keys_sent(0), "and it takes none of them");
    clock_ms += 400; DOWN(1, 0.20f, 0.45f); android_touch_set_choices(NULL, 0); CHECK(!android_touch_key(), "chosen some other way meanwhile"); UP(1); CHECK(!keys_sent(0) && mouse() == 0, "nothing more comes of it");
    DOWN(1, 0.88f, 0.78f); CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "and FIRE is FIRE again"); UP(1); clock_ms += 500; n_pushed = 0;
    /* the run ends while E is held: its buttons are chosen from the same way */
    DOWN(3, 0.50f, 0.865f); n_pushed = 0; android_touch_set_choices(the_end, clock_ms); CHECK(!android_touch_key(), "E is not one of them");
    DRAG(3, 0.36f, 0.85f); UP(3); clock_ms += 400; CHECK(!keys_sent(0) && !held(SDL_SCANCODE_E), "the finger that was on E starts no new run, and E is let go");
    DOWN(1, 0.36f, 0.85f); CHECK(android_touch_key() == 'r', "A NEW CITY is lit"); UP(1); CHECK(keys_sent(SDLK_r) == 1 && keys_sent(0) == 1 && !held(SDL_SCANCODE_R), "it is the R key, once");
    n_pushed = 0; DOWN(1, 0.64f, 0.85f); UP(1); CHECK(keys_sent(SDLK_ESCAPE) == 1 && pushed[0].key.keysym.scancode == SDL_SCANCODE_ESCAPE, "BACK is Escape");
    android_touch_set_choices(NULL, 0); n_pushed = 0;
    DOWN(4, 0.15f, 0.72f); DRAG(4, 0.15f, 0.55f); DOWN(2, 0.585f, 0.745f);
    /* a menu takes the screen: everything is let go */
    DOWN(3, 0.50f, 0.865f); n_pushed = 0; in_a_game = SDL_FALSE; DRAG(4, 0.15f, 0.5f);
    CHECK(mouse() == 0 && !held(SDL_SCANCODE_W) && !held(SDL_SCANCODE_E) && n_pushed == 1 && pushed[0].type == SDL_KEYUP, "a menu lets go of everything"); in_a_game = SDL_TRUE;
    /* a race: FIRE is the gas, and there is no guard and no bar */
    android_touch_set_racing(1); DOWN(1, 0.88f, 0.78f); DOWN(2, 0.585f, 0.745f); DOWN(3, 0.51f, 0.95f);
    CHECK(mouse() == 0 && android_touch_keys()[SDL_SCANCODE_W] == 1 && !android_touch_keys()[SDL_SCANCODE_6], "racing: pedals only");
    DOWN(6, 0.72f, 0.60f); CHECK(held(SDL_SCANCODE_R) && !held(SDL_SCANCODE_F), "USE puts the car back on the road"); UP(6);
    n_pushed = 0; DRAG(1, 0.7f, 0.78f); CHECK(turned(NULL) == 0, "and the gas does not steer the view");
    printf("android_touch: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
