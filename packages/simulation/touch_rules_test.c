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
    CHECK(touch_race_steer_permille(0) == 0);
    CHECK(touch_race_steer_permille(1000) == 1000 && touch_race_steer_permille(-1000) == -1000);
    CHECK(touch_race_steer_permille(500) == 375 && touch_race_steer_permille(-500) == -375);   /* gentle mid-travel */
    CHECK(touch_race_steer_permille(4000) == 1000);                                            /* clamped */
    printf(fails ? "touch_rules: %d FAILED\n" : "touch_rules: all passed\n", fails);
    return fails != 0;
}
