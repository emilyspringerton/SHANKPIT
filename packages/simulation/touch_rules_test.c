/* touch_rules_test.c -- hand-derived checks on the PARENA touch rules (host build, no SDL). */
#include <stdio.h>
#include "touch_rules.h"
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
int main(void) {
    /* regions: buttons beat the stick/look zones */
    CHECK(touch_region_at(880, 780) == touch_region_fire());
    CHECK(touch_region_at(880, 540) == touch_region_jump());
    CHECK(touch_region_at(700, 860) == touch_region_crouch());
    CHECK(touch_region_at(720, 600) == touch_region_use());     /* the F button */
    CHECK(touch_region_at(720, 530) == touch_region_use());     /* its top edge */
    CHECK(touch_region_at(880, 540) == touch_region_jump());    /* JUMP is not swallowed by USE */
    CHECK(touch_region_at(700, 790) == touch_region_crouch());  /* nor CROUCH's top edge */
    CHECK(touch_region_at(720, 400) == touch_region_look());    /* above USE is still look */
    CHECK(touch_region_at(585, 745) == touch_region_guard());   /* the right mouse button */
    CHECK(touch_region_at(585, 676) == touch_region_guard() && touch_region_at(585, 670) == touch_region_look());
    CHECK(touch_region_at(655, 745) == touch_region_guard() && touch_region_at(660, 745) == touch_region_look());
    for (int x = 0; x <= 1000; x += 5) for (int y = 0; y <= 1000; y += 5) {   /* no two buttons share a point: GUARD takes only from LOOK */
        int in = (x - 585) * (x - 585) + (y - 745) * (y - 745) <= 70 * 70;
        if (in && touch_region_at(x, y) != touch_region_guard()) { CHECK(0); x = 2000; break; }
    }
    /* what turns you: LOOK at once, FIRE and GUARD past a thumb's wobble, the others never */
    CHECK(touch_drag_turns(touch_region_look(), 0, 0) == 1);
    CHECK(touch_drag_turns(touch_region_fire(), 12, 0) == 0 && touch_drag_turns(touch_region_fire(), 13, 0) == 1);
    CHECK(touch_drag_turns(touch_region_guard(), 0, -12) == 0 && touch_drag_turns(touch_region_guard(), -9, 9) == 1);
    CHECK(touch_drag_turns(touch_region_jump(), 200, 0) == 0 && touch_drag_turns(touch_region_crouch(), 200, 0) == 0);
    CHECK(touch_drag_turns(touch_region_use(), 200, 0) == 0 && touch_drag_turns(touch_region_move(), 200, 0) == 0);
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
    CHECK(touch_region_at(100, 500) == touch_region_move());
    CHECK(touch_region_at(399, 100) == touch_region_move());
    CHECK(touch_region_at(400, 100) == touch_region_look());
    CHECK(touch_region_at(600, 300) == touch_region_look());
    /* stick radius: 14% of the short edge, floored at 48 */
    CHECK(touch_stick_radius_px(720) == 100);   /* 720*14/100 = 100 */
    CHECK(touch_stick_radius_px(200) == 48);
    /* axis: dead zone (<12%), then stretched to full range */
    CHECK(touch_stick_axis_permille(0, 100) == 0);
    CHECK(touch_stick_axis_permille(11, 100) == 0);
    CHECK(touch_stick_axis_permille(12, 100) == 0);        /* 120 raw -> (120-120)*1000/880 */
    CHECK(touch_stick_axis_permille(100, 100) == 1000);
    CHECK(touch_stick_axis_permille(500, 100) == 1000);    /* clamped */
    CHECK(touch_stick_axis_permille(-100, 100) == -1000);
    CHECK(touch_stick_axis_permille(56, 100) == 500);      /* (560-120)*1000/880 = 500 */
    CHECK(touch_stick_axis_permille(5, 0) == 0);
    /* keys */
    CHECK(touch_axis_key_down(350, 1) == 1);
    CHECK(touch_axis_key_down(349, 1) == 0);
    CHECK(touch_axis_key_down(-350, 0) == 1);
    CHECK(touch_axis_key_down(-349, 0) == 0);
    CHECK(touch_axis_key_down(900, 0) == 0);
    /* look */
    CHECK(touch_look_delta_px(10, 1000) == 10);
    CHECK(touch_look_delta_px(10, 500) == 5);
    CHECK(touch_look_delta_px(100000, 1000) == 400);
    CHECK(touch_look_delta_px(-100000, 1000) == -400);
    /* BEDROCK RACERS: the buttons become pedals, the stick a wheel */
    CHECK(touch_race_role(touch_region_fire()) == touch_race_gas());
    CHECK(touch_race_role(touch_region_crouch()) == touch_race_brake());
    CHECK(touch_race_role(touch_region_jump()) == touch_race_handbrake());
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
