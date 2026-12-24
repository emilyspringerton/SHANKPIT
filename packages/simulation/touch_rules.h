#ifndef SHANKPIT_TOUCH_RULES_H
#define SHANKPIT_TOUCH_RULES_H
/* touch_rules.h -- generated from PARENA/stdlib/shankpit/touch_rules.prn (scripts/gen_touch_rules.sh).
 * Thumb-on-glass decisions for the native Android lobby; apps/lobby/src/android_touch.c is the plumbing. */
int touch_region_none(void);
int touch_region_move(void);
int touch_region_look(void);
int touch_region_fire(void);
int touch_region_jump(void);
int touch_region_crouch(void);
int touch_region_use(void);      /* 6: the F key */
int touch_region_guard(void);    /* 7: the right mouse button */
int touch_region_at(int x_permille, int y_permille);
int touch_region_turns(int region);                                     /* a drag that starts on it turns you */
int touch_drag_turns(int region, int dx_permille, int dy_permille);     /* ...once it has gone this far from where it landed */
int touch_slot_wins(int region);                                        /* a finger on an action bar slot is the slot's */
int touch_tap_hold_ms(void);
int touch_stick_radius_px(int short_edge_px);
int touch_stick_axis_permille(int offset_px, int radius_px);
int touch_axis_key_down(int axis_permille, int positive);
int touch_look_delta_px(int drag_px, int sens_permille);
/* the phone's Back key: touch_back_to_world() with a level (BRAWLPIT) in front, else touch_back_escape() */
/* cards to choose from: the one a finger took (down on it, up on it, not before they had been up for a moment), 0 none */
int touch_card_wait_ms(void);
int touch_card_takes(int down, int up, int up_for_ms);
int touch_back_to_world(void);
int touch_back_escape(void);
int touch_back_action(int level_in_front);
/* BEDROCK RACERS: the buttons' jobs while a race is on, and the stick's steering curve */
int touch_race_none(void);
int touch_race_gas(void);
int touch_race_brake(void);
int touch_race_handbrake(void);
int touch_race_reset(void);
int touch_race_role(int region);
int touch_race_steer_permille(int axis_permille);
#endif
