/* tyler_clock_mod.h -- MODE_TYLER scene clock, speed, pitch and deck decisions.
 * The rules live in PARENA/stdlib/tyler/clock_mod.prn; tyler_clock_mod.c is its `parena build` output
 * (scripts/gen_tyler_clock_mod.sh -- do not edit it by hand). Integer only, speed in permille (1000 = as authored). */
#ifndef SHANKPIT_TYLER_CLOCK_MOD_H
#define SHANKPIT_TYLER_CLOCK_MOD_H

int on_tyler_speed_default(void);
int on_tyler_speed_min(void);
int on_tyler_speed_max(void);
int on_tyler_speed_step(void);
int on_tyler_speed_clamp(int p);
int on_tyler_speed_nudge(int p, int dir);
int on_tyler_clock_advance_micro(int real_dt_ms, int speed, int paused);
int on_tyler_play_rate(int speed, int keep_pitch);          /* 0 as recorded, 1 stretch (keep pitch), 2 resample */
int on_tyler_stretch_frame(int rate);
int on_tyler_stretch_synth_hop(int frame);
int on_tyler_stretch_analysis_hop(int synth_hop, int speed);
int on_tyler_stretch_search(int rate);
int on_tyler_stretch_out_frames(int len, int speed);
int on_tyler_ola_weight(int i, int frame);
int on_tyler_seek_to_played_ms(int scene_ms, int speed);
int on_tyler_deck_button_count(void);
int on_tyler_deck_left(void);
int on_tyler_deck_button_width(void);
int on_tyler_deck_row_top(void);
int on_tyler_deck_row_bottom(void);
int on_tyler_deck_button_at(int x_permille, int y_permille);  /* 0 none, 1..7 TYLER_DECK_* */
int on_tyler_subtitle_y(void);

enum {
    TYLER_DECK_NONE = 0, TYLER_DECK_RESTART, TYLER_DECK_BACK, TYLER_DECK_PAUSE, TYLER_DECK_FORWARD,
    TYLER_DECK_SLOWER, TYLER_DECK_FASTER, TYLER_DECK_PITCH
};

#endif
