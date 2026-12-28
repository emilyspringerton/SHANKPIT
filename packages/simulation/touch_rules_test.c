/* touch_rules_test.c -- hand-derived checks on the PARENA touch rules (host build, no SDL). */
#include <stdio.h>
#include "touch_rules.h"
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
int main(void) {
    /* a thumb unit: from the density, or from the short edge; never so many of them that a tablet's buttons are out of reach, nor so few */
    CHECK(touch_unit_permille(1080, 420) == 2625 && touch_unit_permille(1080, 0) == 2700);
    CHECK(touch_unit_permille(800, 160) == 800 * 1000 / 560 && touch_unit_permille(1080, 2000) == 1080 * 1000 / 340);
    /* on every screen, for either hand: every button is on it with room to spare, 48 units to a finger at least, clear of the action bar and the
       ammunition (72% and 82.2% of the way across, from 91.4% and 90.9% down), and no two share a point */
    static const int screens[][3] = { {2400,1080,420}, {2340,1080,440}, {1600,720,280}, {1920,1080,480}, {1280,800,213}, {1920,1200,240}, {2000,1200,240}, {2560,1600,320}, {2048,1536,320}, {1280,720,0}, {3200,1440,560} };
    for (int n = 0; n < (int)(sizeof screens / sizeof *screens); n++) for (int swap = 0; swap < 2; swap++) {
        int w = screens[n][0], h = screens[n][1], u = touch_unit_permille(w < h ? w : h, screens[n][2]);
        for (int r = 3; r <= 8; r++) {
            int cx = touch_button_cx(r, w, u, swap), cy = touch_button_cy(r, h, u), rad = touch_button_r(r, u), bad = 0;
            bad += cx - rad < touch_units_px(20, u) || cx + rad > w - touch_units_px(20, u) || cy - rad < h / 3 || cy + rad > h * 909 / 1000;
            bad += 2 * (rad + touch_units_px(4, u)) < touch_units_px(48, u) - 2;
            bad += touch_region_at(cx, cy, w, h, u, swap, 0) != r;
            for (int q = r + 1; q <= 8; q++) {
                int dx = cx - touch_button_cx(q, w, u, swap), dy = cy - touch_button_cy(q, h, u), both = rad + touch_button_r(q, u) + 2 * touch_units_px(4, u);
                bad += dx * dx + dy * dy <= both * both;
            }
            if (bad) { printf("FAIL screen %dx%d swap %d region %d: %d\n", w, h, swap, r, bad); fails++; }
        }
        CHECK(touch_region_at(swap ? w - w / 10 : w / 10, h / 2, w, h, u, swap, 0) == touch_region_move());
        CHECK(touch_region_at(swap ? w - w / 10 : w / 10, h / 2, w, h, u, swap, 1) == touch_region_look());      /* the stick is held already */
        CHECK(touch_region_at(w / 2, h / 3, w, h, u, swap, 0) == touch_region_look());
        CHECK(touch_region_at(touch_stick_rest_x(w, u, swap), touch_stick_rest_y(h, u), w, h, u, swap, 0) == touch_region_move());
    }
    /* what turns you: LOOK at once, FIRE and GUARD past a thumb's wobble, JUMP and CROUCH past more of one, the others never */
    CHECK(touch_drag_turns(touch_region_look(), 0, 1000) == 1);
    CHECK(touch_drag_turns(touch_region_fire(), 6, 1000) == 0 && touch_drag_turns(touch_region_fire(), 7, 1000) == 1 && touch_drag_turns(touch_region_fire(), 13, 2500) == 0);
    CHECK(touch_drag_turns(touch_region_guard(), 6, 1000) == 0 && touch_drag_turns(touch_region_guard(), 7, 1000) == 1);
    CHECK(touch_drag_turns(touch_region_jump(), 14, 1000) == 0 && touch_drag_turns(touch_region_jump(), 15, 1000) == 1 && touch_drag_turns(touch_region_crouch(), 15, 1000) == 1);
    CHECK(touch_drag_turns(touch_region_use(), 900, 1000) == 0 && touch_drag_turns(touch_region_reload(), 900, 1000) == 0 && touch_drag_turns(touch_region_move(), 900, 1000) == 0);
    CHECK(touch_slot_wins(touch_region_look()) == 1 && touch_slot_wins(touch_region_move()) == 1);
    /* cards: down on it, up on it, and not in the first moment */
    CHECK(touch_card_takes(2, 2, touch_card_wait_ms()) == 2 && touch_card_takes(3, 3, 100000) == 3);
    CHECK(touch_card_takes(2, 2, touch_card_wait_ms() - 1) == 0 && touch_card_takes(2, 2, -50) == 0);
    CHECK(touch_card_takes(2, 1, 5000) == 0 && touch_card_takes(1, 0, 5000) == 0 && touch_card_takes(0, 0, 5000) == 0);
    CHECK(touch_card_wait_ms() >= 200 && touch_card_wait_ms() <= 600);
    CHECK(touch_slot_wins(touch_region_crouch()) == 0 && touch_slot_wins(touch_region_guard()) == 0);
    CHECK(touch_tap_hold_ms() >= 34 && touch_tap_hold_ms() <= 100);   /* two frames at 60, and not a burst */
    CHECK(touch_back_action(1) == touch_back_to_world());       /* BRAWLPIT in front: Back returns to the world */
    CHECK(touch_back_action(0) == touch_back_escape());         /* in the world: Back is Escape */
    /* the stick: 52 units on any screen; the inner 14% is nothing, 90% is all, by how far and not by axis; 11 degrees is straight */
    CHECK(touch_stick_radius_px(1000) == 52 && touch_stick_radius_px(2500) == 130);
    CHECK(touch_stick_permille(0, 0, 0, 100) == 0 && touch_stick_permille(13, 0, 13, 100) == 0 && touch_stick_permille(5, 0, 5, 0) == 0);
    CHECK(touch_stick_permille(90, 0, 90, 100) == 1000 && touch_stick_permille(-90, 0, 90, 100) == -1000 && touch_stick_permille(500, 0, 500, 100) == 1000);
    CHECK(touch_stick_permille(52, 0, 52, 100) == 500);    /* (520-140)*1000/760 */
    CHECK(touch_stick_permille(60, 80, 100, 100) == 600 && touch_stick_permille(80, 60, 100, 100) == 800);
    CHECK(touch_stick_permille(19, 100, 102, 100) == 0 && touch_stick_permille(100, 19, 102, 100) > 950 && touch_stick_permille(21, 100, 102, 100) > 180);
    CHECK(touch_stick_pull_px(115, 115, 100) == 0 && touch_stick_pull_px(215, 215, 100) == 100 && touch_stick_pull_px(-215, 215, 100) == -100 && touch_stick_pull_px(0, 215, 100) == 0);
    /* keys */
    CHECK(touch_axis_key_down(350, 1) == 1);
    CHECK(touch_axis_key_down(349, 1) == 0);
    CHECK(touch_axis_key_down(-350, 0) == 1);
    CHECK(touch_axis_key_down(-349, 0) == 0);
    CHECK(touch_axis_key_down(900, 0) == 0);
    /* look: 100 units at speed 5 are 60 degrees, 400 pixels of the lobby's mouse at 0.15; the same on every screen; up and down 0.8 of it */
    CHECK(touch_look_centi(100, 1000, 5, 0) == 40000 && touch_look_centi(250, 2500, 5, 0) == 40000 && touch_look_centi(-100, 1000, 5, 0) == -40000);
    CHECK(touch_look_centi(100, 1000, 5, 1) == 32000 && touch_look_centi(1, 2500, 5, 0) == 160);
    CHECK(touch_look_centi(10, 1000, 10, 0) > touch_look_centi(10, 1000, 5, 0) && touch_look_centi(10, 1000, 1, 0) < touch_look_centi(10, 1000, 5, 0) && touch_look_centi(10, 1000, 99, 0) == touch_look_centi(10, 1000, 10, 0));
    CHECK(touch_look_centi(100000, 1000, 5, 0) == 60000 && touch_look_centi(-100000, 1000, 5, 0) == -60000 && touch_look_default() == 5);
    /* BEDROCK RACERS: the buttons become pedals, the stick a wheel */
    CHECK(touch_race_role(touch_region_fire()) == touch_race_gas());
    CHECK(touch_race_role(touch_region_jump()) == touch_race_brake());
    CHECK(touch_race_role(touch_region_crouch()) == touch_race_handbrake());
    CHECK(touch_race_role(touch_region_use()) == touch_race_reset());
    CHECK(touch_race_role(touch_region_move()) == touch_race_none());
    CHECK(touch_race_role(touch_region_look()) == touch_race_none());
    CHECK(touch_race_role(touch_region_guard()) == touch_race_none());
    CHECK(touch_race_steer_permille(0) == 0);
    CHECK(touch_race_steer_permille(1000) == 1000 && touch_race_steer_permille(-1000) == -1000);
    CHECK(touch_race_steer_permille(500) == 375 && touch_race_steer_permille(-500) == -375);   /* gentle mid-travel */
    CHECK(touch_race_steer_permille(4000) == 1000);                                            /* clamped */
    printf(fails ? "touch_rules: %d FAILED\n" : "touch_rules: all passed\n", fails);
    return fails != 0;
}
