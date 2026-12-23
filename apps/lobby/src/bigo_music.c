/* apps/lobby/src/bigo_music.c -- see bigo_music.h. */
#include "bigo_music.h"
#include "../../../packages/audio/audio.h"
#include <SDL2/SDL.h>
#include <stdlib.h>

#ifndef KIKORYU_MUSIC   /* no object for this target: the game is as it was, without music */
void bigo_music_frame(const BigoRun *r) { (void)r; }
int  bigo_music_track(void) { return 0; }
#else

extern unsigned char km_mem[];
void km_restart(int track);
void km_track(int track);
void km_soon(int on);
void km_near(int on);
void km_volume(int percent);
int  km_render(int frames);
int  km_addr(void);
int  km_rate(void);
int  km_now(void);

enum { MEADOW = 2, ZOMBIE_NIGHT = 6 };
#define BLOCK 1024
#define AHEAD 5500      /* a quarter of a second: a slow frame (the city building ahead of you) must not be heard */

static int on, volume = 50;
static unsigned run_seed;
static int want;

int bigo_music_track(void) { return on ? km_now() : 0; }

void bigo_music_frame(const BigoRun *r) {
    if (!r) {
        if (on) { on = 0; audio_stream_stop(); }
        return;
    }
    /* a run on screen: the draft screen counts, Meadow plays over it. A new one starts the music over */
    int fresh = !on || r->seed != run_seed || (r->phase == BIGO_PHASE_DRAFT && want == ZOMBIE_NIGHT);
    if (fresh) {
        const char *v = getenv("SHANKPIT_MUSIC");
        if (v && *v) volume = atoi(v);
        if (on) audio_stream_stop();
        on = 1; run_seed = r->seed; want = r->music_going ? ZOMBIE_NIGHT : MEADOW;
        km_volume(volume); km_soon(1); km_near(0);
        km_restart(want);
    }
    if (volume <= 0) return;
    if (r->music_going && want != ZOMBIE_NIGHT) {
        want = ZOMBIE_NIGHT;
        km_track(want);
        SDL_Log("BIG_O: Zombie Night, %u s in", (r->now_ms - r->start_ms) / 1000u);
    }
    km_near(r->music_chase && r->phase != BIGO_PHASE_DEAD);   /* you are dead: the drums leave, the night stays */
    for (int k = 0; k < 6; k++) {
        int q = audio_stream_queued();
        if (q < 0 || q >= AHEAD) return;
        int n = km_render(BLOCK);
        if (audio_stream_push_f32((const float *)(km_mem + km_addr()), n, km_rate()) <= 0) return;
    }
}
#endif
