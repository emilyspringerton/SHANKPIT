/* apps/lobby/src/bigo_music.h -- BIG_O's music: GoblinFoxDragon's soundtrack, Meadow and then Zombie Night.
 *
 * Founder 2026-12-23: "can we steal some of the music from GFD it should start playing the meadow theme and then when it gets going
 * transition to the zombie night music it should be in PARENA shakpit survival".
 *
 * The music is PARENA's (stdlib/shankpit_survival/sv_music.prn: scores, synths, the live DJ), built alone to one object per target
 * (packages/kikoryu_music/). When it changes is the run's to say (BigoRun.music_going, music_chase; bigo_run_rules.prn). This file
 * only carries the one to the other and keeps the mixer's stream fed. SHANKPIT_MUSIC=0..100 sets its volume (50: under the guns), 0 is off. */
#ifndef SHANKPIT_BIGO_MUSIC_H
#define SHANKPIT_BIGO_MUSIC_H
#include <stdint.h>
#include "../../../packages/simulation/bigo_run.h"
/* every frame; r = the run on screen, NULL when there is none (the music stops) */
/* hour and near_: only COZYTOWN asks (bigo_cozy_near): its seven pieces go by what you are about (packages/audio/cozy_music.h) */
void bigo_music_frame(const BigoRun *r, int hour, int near_);
void bigo_music_again(void);       /* from the start of the right one: a recorded run has been put somewhere else */
int  bigo_music_track(void);      /* what plays: 0 nothing, 2 Meadow, 6 Zombie Night */
/* the beat you are hearing now: 1, how long one is, and how long since the track's first, both ms. 0: no music */
int  bigo_music_beat(unsigned now_ms, int *beat_ms, int *at_ms);
/* GF's ARCADE has the same soundtrack, and no room for it in its cabinet: `frames` more of `track` (0: stop), the drums in or out, `percent` loud,
 * added to what the cabinet plays (S16, stereo, AUDIO_CABINET_RATE). The run's own music starts its track again when you step back. 1: it did */
int  bigo_music_cabinet(int track, int near_, int percent, int16_t *lr, int frames);
#endif
