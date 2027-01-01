/* android_touch_test.c -- the touch plumbing with fingers made up here: what the lobby then reads as keys, buttons and mouse. */
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <stdio.h>
static SDL_bool in_a_game = SDL_TRUE;
static Uint32 clock_ms = 1000;
static SDL_Event pushed[1024]; static int n_pushed;
static int fake_push(SDL_Event *e) { if (n_pushed < 1024) pushed[n_pushed++] = *e; return 1; }
static const Uint8 no_keys[SDL_NUM_SCANCODES];
#define SDL_GetRelativeMouseMode() in_a_game
#define SDL_GetTicks() clock_ms
#define SDL_PushEvent fake_push
#define SDL_GetKeyboardState(n) no_keys
static Uint32 sdl_says;                                       /* the mouse buttons, as SDL has them */
#define SDL_GetMouseState(x, y) sdl_says
#include "android_touch.c"
/* a cabinet's game, as level_shell.c would have one: in front, played, what its buttons are, and what reaches it */
static int lv_front, lv_played, lv_roles[9], lv_left, lv_dx, lv_dy, lv_key, lv_key_n, lv_slot, lv_any; static int32_t lv_pad[7];
int level_shell_owns_input(void) { return lv_front; }
void level_shell_arcade_command(int c) { lv_left = c; lv_front = 0; }
int lm_cmd_suspend(void) { return 77; }
int level_shell_touch_playing(void) { return lv_played; }
int level_shell_touch_role(int region) { return lv_roles[region]; }
int level_shell_touch_key_at(int px, int py) { return lv_slot && py > 900 && px > 760 && px < 840 ? '2' : 0; }
void level_shell_touch_thumbs(const int32_t v[7]) { lv_any = v != NULL; for (int k = 0; k < 7; k++) lv_pad[k] = v ? v[k] : 0; }
void level_shell_touch_turn(int dx, int dy) { lv_dx += dx; lv_dy += dy; }
void level_shell_touch_key(int code, int down) { lv_key = down ? code : 0; lv_key_n++; }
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
/* the middle of a button, 0..1, on this screen: nobody says how dense it is, so 2.5 pixels to a unit */
#define BX(r) ((float)touch_button_cx(r, W, 2500, android_touch_swap()) / W)
#define BY(r) ((float)touch_button_cy(r, H, 2500) / H)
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
    DOWN(1, BX(3), BY(3));
    CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "FIRE is the left button");
    DRAG(1, BX(3) + 0.005f, BY(3)); CHECK(turned(NULL) == 0, "a wobble turns nothing");
    DRAG(1, 0.80f, BY(3)); CHECK(turned(NULL) < -100, "a drag left from FIRE looks left (and picks the cut's side)");
    DRAG(1, 0.80f, 0.70f); turned(&dy); CHECK(dy < -50, "and up");
    DRAG(1, 0.80f, 0.701f); DRAG(1, 0.80f, 0.71f); turned(&dy); CHECK(dy > 0, "once a drag, small moves count too");
    CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "still held, wherever it went");
    clock_ms += 500; UP(1); CHECK(mouse() == 0, "let go");
    /* GUARD: the right one, held with FIRE at the same time */
    DOWN(2, BX(7), BY(7)); DOWN(1, BX(3), BY(3));
    CHECK(mouse() == (SDL_BUTTON(SDL_BUTTON_LEFT) | SDL_BUTTON(SDL_BUTTON_RIGHT)), "GUARD is the right button, both at once");
    n_pushed = 0; DRAG(2, 0.75f, BY(7)); CHECK(turned(NULL) > 80, "a drag from GUARD turns you: the side you guard");
    clock_ms += 500; UP(1); CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_RIGHT), "FIRE up, GUARD still held");
    UP(2); CHECK(mouse() == 0, "both up");
    DRAG(2, 0.4f, 0.4f); CHECK(turned(NULL) == 0, "a finger that let go turns nothing");
    /* a tap between two frames is still a shot, and only one */
    DOWN(1, BX(3), BY(3)); UP(1);
    CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "a tap that is over already still fires"); clock_ms += 100; CHECK(mouse() == 0, "for a moment");
    /* the slots of the bar */
    DOWN(3, 0.51f, 0.95f); UP(3);
    CHECK(android_touch_keys()[SDL_SCANCODE_6] == 1 && !android_touch_keys()[SDL_SCANCODE_5], "a tap on slot 6 is the 6 key: the katana");
    CHECK(mouse() == 0, "and not a shot"); clock_ms += 100; CHECK(!android_touch_keys()[SDL_SCANCODE_6], "then it is let go");
    DOWN(3, 0.70f, 0.95f); CHECK(android_touch_keys()[SDL_SCANCODE_0] == 1, "slot 10 is the 0 key, beside CROUCH"); UP(3); clock_ms += 100;
    DOWN(3, BX(5), BY(5) + 0.075f); CHECK(android_touch_keys()[SDL_SCANCODE_LCTRL] == 1 && !android_touch_keys()[SDL_SCANCODE_8], "the foot of CROUCH is CROUCH, not the bar"); clock_ms += 100; UP(3);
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
    n_pushed = 0; DOWN(3, BX(6), BY(6)); CHECK(keys_sent(SDLK_f) == 1 && held(SDL_SCANCODE_F), "USE is the F key, and held: a car's door opens"); clock_ms += 500; CHECK(held(SDL_SCANCODE_F), "still"); UP(3); CHECK(!held(SDL_SCANCODE_F) && n_pushed == 2, "let go");
    DOWN(3, BX(6), BY(6)); UP(3); CHECK(held(SDL_SCANCODE_F), "a quick tap opens it too"); clock_ms += 100; n_pushed = 0;
    /* walk, look and guard together */
    DOWN(4, 0.15f, 0.72f); DRAG(4, 0.15f, 0.55f); CHECK(android_touch_keys()[SDL_SCANCODE_W] == 1, "the stick walks");
    DOWN(5, 0.60f, 0.30f); n_pushed = 0; DRAG(5, 0.603f, 0.30f); CHECK(turned(NULL) > 0, "LOOK has no slack");
    DOWN(2, BX(7), BY(7)); CHECK(android_touch_keys()[SDL_SCANCODE_W] && mouse() == SDL_BUTTON(SDL_BUTTON_RIGHT), "three fingers, three jobs");
    UP(2); UP(4); UP(5); clock_ms += 500; n_pushed = 0;
    /* cards to choose from. A thumb is on FIRE and one on the stick when they come up, 5 s in */
    DOWN(1, BX(3), BY(3)); DOWN(4, 0.15f, 0.72f); DRAG(4, 0.15f, 0.55f); n_pushed = 0;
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
    n_pushed = 0; DOWN(1, BX(3), BY(3)); DOWN(3, 0.51f, 0.95f);
    CHECK(mouse() == 0 && !android_touch_keys()[SDL_SCANCODE_6] && !keys_sent(0), "beside the cards there is no FIRE and no bar"); UP(1); UP(3);
    CHECK(android_touch_keys()[SDL_SCANCODE_W] == 1, "the stick that was held is still held"); UP(4); CHECK(!android_touch_keys()[SDL_SCANCODE_W], "till it is let go");
    n_pushed = 0; DOWN(1, 0.50f, 0.45f); android_touch_set_choices(cards, clock_ms); CHECK(!android_touch_key(), "the next cards: not the ones it pressed"); UP(1); CHECK(!keys_sent(0), "and it takes none of them");
    clock_ms += 400; DOWN(1, 0.20f, 0.45f); android_touch_set_choices(NULL, 0); CHECK(!android_touch_key(), "chosen some other way meanwhile"); UP(1); CHECK(!keys_sent(0) && mouse() == 0, "nothing more comes of it");
    DOWN(1, BX(3), BY(3)); CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "and FIRE is FIRE again"); UP(1); clock_ms += 500; n_pushed = 0;
    /* the run ends while E is held: its buttons are chosen from the same way */
    DOWN(3, 0.50f, 0.865f); n_pushed = 0; android_touch_set_choices(the_end, clock_ms); CHECK(!android_touch_key(), "E is not one of them");
    DRAG(3, 0.36f, 0.85f); UP(3); clock_ms += 400; CHECK(!keys_sent(0) && !held(SDL_SCANCODE_E), "the finger that was on E starts no new run, and E is let go");
    DOWN(1, 0.36f, 0.85f); CHECK(android_touch_key() == 'r', "A NEW CITY is lit"); UP(1); CHECK(keys_sent(SDLK_r) == 1 && keys_sent(0) == 1 && !held(SDL_SCANCODE_R), "it is the R key, once");
    n_pushed = 0; DOWN(1, 0.64f, 0.85f); UP(1); CHECK(keys_sent(SDLK_ESCAPE) == 1 && pushed[0].key.keysym.scancode == SDL_SCANCODE_ESCAPE, "BACK is Escape");
    android_touch_set_choices(NULL, 0); n_pushed = 0;
    DOWN(4, 0.15f, 0.72f); DRAG(4, 0.15f, 0.55f); DOWN(2, BX(7), BY(7));
    /* a menu takes the screen: everything is let go */
    DOWN(3, 0.50f, 0.865f); n_pushed = 0; in_a_game = SDL_FALSE; DRAG(4, 0.15f, 0.5f);
    CHECK(mouse() == 0 && !held(SDL_SCANCODE_W) && !held(SDL_SCANCODE_E) && n_pushed == 1 && pushed[0].type == SDL_KEYUP, "a menu lets go of everything"); in_a_game = SDL_TRUE;
    /* a race: FIRE is the gas, and there is no guard and no bar */
    android_touch_set_racing(1); DOWN(1, BX(3), BY(3)); DOWN(2, BX(7), BY(7)); DOWN(3, 0.51f, 0.95f);
    CHECK(mouse() == 0 && android_touch_keys()[SDL_SCANCODE_W] == 1 && !android_touch_keys()[SDL_SCANCODE_6], "racing: pedals only");
    DOWN(6, BX(6), BY(6)); CHECK(held(SDL_SCANCODE_R) && !held(SDL_SCANCODE_F), "USE puts the car back on the road"); UP(6);
    n_pushed = 0; DRAG(1, 0.7f, 0.6f); CHECK(turned(NULL) == 0, "and the gas does not steer the view");
    clock_ms += 500; UP(1); UP(2); UP(3); DOWN(1, BX(4), BY(4)); CHECK(held(SDL_SCANCODE_S) && !held(SDL_SCANCODE_W), "the brake is beside the gas"); UP(1); clock_ms += 500; android_touch_set_racing(0); n_pushed = 0;

    /* SDL has the first finger down as the left mouse button, whatever it is on: a thumb that walks is not a thumb that shoots */
    float fw = 0, st = 0;
    DOWN(4, 0.15f, 0.72f); sdl_says = SDL_BUTTON(SDL_BUTTON_LEFT); DRAG(4, 0.15f, 0.55f);
    CHECK(held(SDL_SCANCODE_W) && mouse() == 0, "the first finger on the stick does not fire");
    DOWN(1, BX(3), BY(3)); CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "FIRE does"); clock_ms += 100; UP(1); CHECK(mouse() == 0, "and stops when it is let go, the stick still held");
    {   SDL_Event m; SDL_zero(m); m.type = SDL_MOUSEBUTTONDOWN; m.button.which = 3; m.button.button = SDL_BUTTON_LEFT; android_touch_handle(&m, W, H); CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "a real mouse still does");
        m.type = SDL_MOUSEBUTTONUP; android_touch_handle(&m, W, H); CHECK(mouse() == 0, "till its button is up"); }
    in_a_game = SDL_FALSE; CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT) && !held(SDL_SCANCODE_W), "in a menu a finger is the mouse, and nobody walks, before another finger moves"); in_a_game = SDL_TRUE; UP(4); sdl_says = 0;
    /* the stick: any way, and as hard as it is pushed */
    CHECK(!android_touch_walk(&fw, &st) && fw == 0, "no thumb, no walk");
    DOWN(4, 0.15f, 0.60f); DRAG(4, 0.15f, 0.60f + 8.0f / H); CHECK(android_touch_walk(&fw, &st) && fw == 0 && st == 0, "a resting thumb stands still");
    DRAG(4, 0.15f + 40.0f / W, 0.60f - 40.0f / H); android_touch_walk(&fw, &st); CHECK(fw > 0.15f && fw < 0.45f && fabsf(fw - st) < 0.02f, "a small push is a slow walk, the way it goes");
    DRAG(4, 0.15f + 140.0f / W, 0.60f - 70.0f / H); android_touch_walk(&fw, &st); CHECK(st > 0.85f && fw > 0.40f && fw < 0.48f && fw * fw + st * st < 1.01f, "all of it, between two of the eight ways there used to be");
    DRAG(4, 0.15f + 15.0f / W, 0.60f - 120.0f / H); android_touch_walk(&fw, &st); CHECK(fw > 0.98f && st == 0, "nearly straight is straight");
    DRAG(4, 0.15f, 0.10f); android_touch_walk(&fw, &st); CHECK(fw > 0.99f, "far past the end of the stick");
    DRAG(4, 0.15f, 0.10f + 210.0f / H); android_touch_walk(&fw, &st); CHECK(fw < -0.3f, "and back again at once: the centre came along"); CHECK(held(SDL_SCANCODE_S) == (fw <= -0.35f), "the keys say the same");
    /* a second finger on its side looks; the last finger down has the view */
    n_pushed = 0; DOWN(5, 0.30f, 0.30f); DRAG(5, 0.33f, 0.30f); CHECK(turned(NULL) > 0 && android_touch_walk(&fw, &st), "beside the stick, while it is held, you look");
    DOWN(6, 0.55f, 0.30f); DRAG(6, 0.60f, 0.30f); CHECK(turned(NULL) > 0, "another one looking takes over"); DRAG(5, 0.40f, 0.30f); CHECK(turned(NULL) == 0, "and the first no longer pulls at it"); UP(5); DRAG(6, 0.65f, 0.30f); CHECK(turned(NULL) > 0, "nor ends it"); UP(6); UP(4);
    /* slow and careful: thirds of a pixel */
    n_pushed = 0; DOWN(5, 0.60f, 0.30f); for (int i = 1; i <= 300; i++) DRAG(5, 0.60f + (float)i / 3.0f / W, 0.30f); { int slow = turned(NULL); DOWN(5, 0.60f, 0.30f); DRAG(5, 0.60f + 100.0f / W, 0.30f); int fast = turned(NULL); CHECK(slow > 100 && abs(slow - fast) <= 3, "a slow drag turns as far as a quick one"); }
    DOWN(5, 0.60f, 0.30f); DRAG(5, 0.60f + 100.0f / W, 0.30f); int five = turned(NULL); android_touch_settings(10, 0); DOWN(5, 0.60f, 0.30f); DRAG(5, 0.60f + 100.0f / W, 0.30f); CHECK(turned(NULL) > five * 3 / 2, "faster, if that is what is asked for"); android_touch_settings(0, 0); UP(5);
    /* aim while you jump; taps are never lost; R */
    DOWN(1, BX(4), BY(4)); DRAG(1, BX(4) + 0.015f, BY(4)); CHECK(turned(NULL) == 0 && held(SDL_SCANCODE_SPACE), "JUMP: a thumb rolling off it turns nothing"); DRAG(1, BX(4) + 0.08f, BY(4)); CHECK(turned(NULL) > 0 && held(SDL_SCANCODE_SPACE), "dragged, it aims, and is still held"); UP(1); clock_ms += 100; CHECK(!held(SDL_SCANCODE_SPACE), "let go");
    DOWN(1, BX(4), BY(4)); UP(1); CHECK(held(SDL_SCANCODE_SPACE), "a jump shorter than a picture is a jump"); clock_ms += 100; CHECK(!held(SDL_SCANCODE_SPACE), "one");
    DOWN(1, BX(8), BY(8)); CHECK(held(SDL_SCANCODE_R) && mouse() == 0, "RELOAD is the R key"); UP(1); clock_ms += 100; CHECK(!held(SDL_SCANCODE_R), "let go");
    /* a call comes in with everything held, and no finger is ever said to be up */
    DOWN(4, 0.15f, 0.72f); DRAG(4, 0.15f, 0.55f); DOWN(1, BX(3), BY(3)); DOWN(2, BX(5), BY(5)); DOWN(3, 0.50f, 0.865f); clock_ms += 500;
    {   SDL_Event a; SDL_zero(a); a.type = SDL_WINDOWEVENT; a.window.event = SDL_WINDOWEVENT_FOCUS_LOST; CHECK(!android_touch_handle(&a, W, H), "(the lobby hears of it too)"); }
    CHECK(mouse() == 0 && !held(SDL_SCANCODE_W) && !held(SDL_SCANCODE_LCTRL) && !held(SDL_SCANCODE_E) && !android_touch_walk(&fw, &st), "it lets go of everything");
    DOWN(4, 0.15f, 0.72f); DRAG(4, 0.15f, 0.55f); CHECK(held(SDL_SCANCODE_W), "and the stick is there when you are back");
    DOWN(4, BX(3), BY(3)); CHECK(!held(SDL_SCANCODE_W) && mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "a finger that comes down again somewhere else has left where it was"); UP(4); clock_ms += 100;
    /* the other hand */
    android_touch_settings(0, 1); CHECK(BX(3) < 0.2f, "swapped: FIRE is on the left"); DOWN(1, BX(3), BY(3)); DOWN(4, 0.85f, 0.72f); DRAG(4, 0.85f, 0.55f); CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT) && held(SDL_SCANCODE_W), "and the stick on the right"); UP(1); UP(4); android_touch_settings(0, 0);
    UP(1); UP(4); clock_ms += 200; android_touch_settings(0, 0);
    /* at a cabinet. FIRE is a trigger there, JUMP A, CROUCH B, USE the key G, GUARD the other trigger, RELOAD nothing; the city's own rules are out of it */
    in_a_game = SDL_FALSE; lv_front = 1; lv_played = 0; lv_roles[3] = 17; lv_roles[4] = 0 | 1 << 8; lv_roles[5] = 1 | 2 << 8; lv_roles[6] = 71 | 3 << 8; lv_roles[7] = 16 | 7 << 8; lv_roles[8] = -1;
    #define FRAME() android_touch_level_frame()
    FRAME(); CHECK(!lv_any && !DOWN(1, BX(3), BY(3)) && !UP(1), "in the game's menus a tap is a click: not ours"); FRAME(); CHECK(!lv_any, "and no controller");
    lv_played = 1; FRAME(); n_pushed = 0;
    CHECK(DOWN(1, BX(3), BY(3)), "played: the finger is ours"); FRAME(); CHECK(lv_any && lv_pad[5] == 1000 && lv_pad[6] == 0 && lv_pad[4] == 0, "FIRE is what the game says it is");
    DRAG(1, BX(3) - 0.1f, BY(3)); CHECK(lv_dx < -50 && n_pushed == 0, "a drag from it turns in the game, and only there");
    DOWN(2, BX(4), BY(4)); DOWN(3, BX(5), BY(5)); FRAME(); CHECK(lv_pad[6] == 3 && lv_pad[5] == 1000, "three at once"); UP(2); UP(3); UP(1); clock_ms += 100; FRAME(); CHECK(lv_pad[6] == 0 && lv_pad[5] == 0, "let go");
    DOWN(1, BX(4), BY(4)); UP(1); FRAME(); CHECK(lv_pad[6] == 1, "a tap shorter than a picture counts"); clock_ms += 100; FRAME(); CHECK(lv_pad[6] == 0, "once");
    DOWN(1, BX(6), BY(6)); FRAME(); FRAME(); CHECK(lv_key == 71 && lv_key_n == 1 && n_pushed == 0, "USE is the game's key, pressed once, and not the city's F"); UP(1); clock_ms += 100; FRAME(); CHECK(lv_key == 0 && lv_key_n == 2, "and up again");
    DOWN(1, BX(8), BY(8)); FRAME(); CHECK(lv_pad[6] == 0 && lv_pad[4] == 0 && lv_pad[5] == 0, "a button it has no use for is none"); UP(1); clock_ms += 100;
    DOWN(4, 0.15f, 0.72f); DRAG(4, 0.15f + 140.0f / W, 0.72f); FRAME(); CHECK(lv_pad[0] > 900 && lv_pad[1] == 0, "the stick"); DRAG(4, 0.15f, 0.72f - 200.0f / H); FRAME(); CHECK(lv_pad[1] < -900, "up is minus, as a controller has it"); CHECK(!held(SDL_SCANCODE_W), "nobody walks in the city");
    n_pushed = 0; lv_slot = 1; DOWN(5, 0.5f, 0.95f); CHECK(keys_sent(SDLK_2) == 1, "what it draws to be tapped is its key"); UP(5); lv_slot = 0;
    DOWN(5, (float)touch_corner_x(W, 2500, 0) / W, (float)touch_corner_y(2, H, 2500) / H); FRAME(); CHECK(lv_pad[6] == 1 << 9 && lv_pad[1] < -900, "pause is START"); UP(5); clock_ms += 100; FRAME(); CHECK(lv_pad[6] == 0, "once");
    lv_played = 0; FRAME(); CHECK(!lv_any, "a menu comes up under the thumbs: everything is let go of"); lv_played = 1; FRAME(); CHECK(lv_any && lv_pad[0] == 0 && lv_pad[1] == 0, "and stays so");
    lv_played = 0; FRAME(); CHECK(DOWN(5, (float)touch_corner_x(W, 2500, 0) / W, (float)touch_corner_y(1, H, 2500) / H) && lv_left == 77 && !lv_front, "the way back from the machine, in its menus too");
    FRAME(); in_a_game = SDL_TRUE; DOWN(1, BX(3), BY(3)); CHECK(mouse() == SDL_BUTTON(SDL_BUTTON_LEFT), "and in the city FIRE fires"); UP(1);
    for (int w = 800; w <= 2800; w += 250) for (int h = w * 9 / 20; h <= w * 3 / 4; h += 60) for (int dpi = 0; dpi <= 480; dpi += 160) for (int sw = 0; sw < 2; sw++) { int u = touch_unit_permille(h, dpi), bad = 0;
        for (int c = 1; c <= 2; c++) { int x = touch_corner_x(w, u, sw), y = touch_corner_y(c, h, u), r = touch_corner_r(u); bad |= x - r < 0 || x + r > w || y - r < 0; bad |= touch_corner_at(x, y, w, h, u, sw, 1) != c;
            for (int g = 3; g <= 8; g++) { int dx = x - touch_button_cx(g, w, u, sw), dy = y - touch_button_cy(g, h, u), m = r + touch_button_r(g, u); bad |= dx * dx + dy * dy < m * m; } }
        if (bad) { CHECK(0, "the two at the edge are on the screen, apart, and on nobody else's button"); printf("  %dx%d dpi %d\n", w, h, dpi); w = 9999; break; } }
    printf("android_touch: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
