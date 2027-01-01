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
int touch_region_reload(void);   /* 8: the R key */
/* The layout is in thumb units (about 1/160 inch); unit = pixels to one of them, permille. swap 1: for a left hand, mirrored */
int touch_unit_permille(int short_edge_px, int dpi);                    /* dpi 0: not known */
int touch_units_px(int units, int unit);
int touch_button_cx(int region, int w, int unit, int swap);
int touch_button_cy(int region, int h, int unit);
int touch_button_r(int region, int unit);
int touch_region_at(int x, int y, int w, int h, int unit, int swap, int stick_held);   /* pixels */
int touch_region_turns(int region);                                     /* a drag that starts on it turns you */
int touch_drag_turns(int region, int moved_px, int unit);               /* ...once it has gone this far from where it landed */
int touch_slot_wins(int region);                                        /* a finger on an action bar slot is the slot's */
int touch_tap_hold_ms(void);
int touch_stick_rest_x(int w, int unit, int swap);
int touch_stick_rest_y(int h, int unit);
int touch_stick_radius_px(int unit);
int touch_stick_pull_px(int offset_px, int len_px, int radius_px);      /* the centre comes along with a thumb that has gone too far */
int touch_stick_permille(int offset_px, int other_px, int len_px, int radius_px);   /* one axis of the push */
int touch_axis_key_down(int axis_permille, int positive);
int touch_look_default(void);
int touch_look_most(void);
int touch_look_centi(int drag_px, int unit, int speed, int up_down);    /* hundredths of a pixel of mouse */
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
/* a game at a cabinet in front of the world: the glass's own two buttons (1 step back, 2 pause) */
int touch_corner_x(int w, int upx, int swap);
int touch_corner_y(int which, int h, int upx);
int touch_corner_r(int upx);
int touch_corner_at(int x, int y, int w, int h, int upx, int swap, int played);

#endif
