/* tyler_deck.h -- MODE_TYLER's on-screen DJ deck and scene clock (founder 2026-12-19: "a speed slider ... it goes a little
 * too fast" / "a button for both" / "the controls right to the screen like a visual DJ").
 *
 * The episodes run on a SCENE clock the deck owns: it moves at the chosen speed (0.5x..1.5x) and stands still when
 * paused. Every decision is PARENA (tyler/clock-mod, packages/simulation/tyler_clock_mod.h); this file is the state, the
 * drawing and the input plumbing. Beat jumps (restart / back / forward) are handed to the host as actions, because the
 * host owns the live coordinator. */
#ifndef SHANKPIT_TYLER_DECK_H
#define SHANKPIT_TYLER_DECK_H

void tyler_deck_tick(unsigned int real_ms);          /* call once per frame, before reading tyler_deck_now */
unsigned int tyler_deck_now(void);                    /* the scene clock, ms */
int tyler_deck_speed(void);                           /* permille */
int tyler_deck_keep_pitch(void);
int tyler_deck_paused(void);
int tyler_deck_play_mode(void);                       /* for audio_clip_play_ex: 0 as recorded, 1 stretch, 2 resample */

void tyler_deck_set_active(int active);               /* 1 while an episode is playing (the deck is drawn and takes taps) */
int  tyler_deck_active(void);

/* input: a keyboard key (SDL keycode) or a tap in permille of the screen (y down). Return the button pressed
 * (TYLER_DECK_*) or 0 when the input is not the deck's. */
int  tyler_deck_key(int sdl_keycode);
int  tyler_deck_touch(int x_permille, int y_permille);

/* the beat jump the host must perform, if any (TYLER_DECK_RESTART / _BACK / _FORWARD), then cleared */
int  tyler_deck_take_action(void);

/* the HUD: the button row and a readout (speed, pitch, beat). Virtual 1280x720, y up, inside the HUD pass. */
void tyler_deck_draw(int beat, int beat_count);

#endif
