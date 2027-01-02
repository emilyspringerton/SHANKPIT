/* apps/lobby/src/bigo_music.c -- see bigo_music.h. */
#include "bigo_music.h"
#include "../../../packages/audio/audio.h"
#include <SDL2/SDL.h>
#include "game_clock.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../../../packages/audio/cozy_music.h"

/* ---- COZYTOWN has its own (packages/audio/cozy_music.c): seven pieces, and what you are about says which. Plain C, so wherever the game is ----------------- */
#define COZY_RATE 22050
static CozyDj cozy_dj; static int cozy_plays;
static void cozy_music_off(void) { if (cozy_plays) { cozy_plays = 0; cozy_music_fade(0.01f); static float b[2 * 1024]; while (cozy_music_render(b, 1024) > 0) { } memset(&cozy_dj, 0, sizeof cozy_dj); audio_stream_stop(); } }
static void cozy_music_on(const BigoRun *r, int hour, int near_) {
    static int volume = -1; static float b[2 * 1024]; if (volume < 0) { const char *v = getenv("SHANKPIT_MUSIC"); volume = v && *v ? atoi(v) : cozy_music_volume(); } if (volume <= 0) return;
    if (!cozy_plays) { cozy_plays = 1; memset(&cozy_dj, 0, sizeof cozy_dj); }
    const char *only = getenv("SHANKPIT_COZY_MUSIC"); const unsigned now = SDL_GetTicks();      /* =1..7: that one, over and over (to listen to) */
    int what = only && atoi(only) > 0 ? (cozy_music_piece() ? 0 : atoi(only)) : cozy_music_dj(&cozy_dj, hour, near_, r->cozy.day <= 1, now);
    if (what < 0) cozy_music_fade(4.0f); else if (what > 0 && cozy_music_start(what, COZY_RATE)) SDL_Log("COZYTOWN: %s", cozy_music_title(what));
    for (int k = 0; k < 24; k++) {      /* a quarter of a second ahead: a slow frame must not be heard */
        const int q = audio_stream_queued(); if (q < 0 || q >= 5500) return; const int n = cozy_music_render(b, 1024); if (n <= 0) return;
        const float g = (float)volume * 0.016f; for (int i = 0; i < n * 2; i++) b[i] *= g; if (audio_stream_push_f32(b, n, COZY_RATE) <= 0) return;
    }
}

#ifndef KIKORYU_MUSIC   /* no object for this target: the game is as it was, without music */
void bigo_music_frame(const BigoRun *r, int hour, int near_) { if (r && r->cozy.on) cozy_music_on(r, hour, near_); else cozy_music_off(); }
int  bigo_music_track(void) { return 0; }
int  bigo_music_cabinet(int track, int near_, int percent, int16_t *lr, int frames) { (void)track; (void)near_; (void)percent; (void)lr; (void)frames; return 0; }
void bigo_music_again(void) { }
int  bigo_music_beat(unsigned now_ms, int *beat_ms, int *at_ms) { (void)now_ms; (void)beat_ms; (void)at_ms; return 0; }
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

static int cabinet;            /* the track a cabinet has the player for, 0: the run has it */
int bigo_music_track(void) { return on ? km_now() : 0; }
void bigo_music_again(void) { if (on) { on = 0; audio_stream_stop(); } }

/* The beat. Both tracks are on one from their first sample to their last (measured: the kick falls on it, wherever the change
 * comes), so where a track began in what has been rendered is all there is to know. What you hear is what was rendered, less what
 * is still in the queue and one buffer of the device's. */
#define FINE 64            /* while a change is due, in blocks this small: it falls inside one */
#define DEVICE 1024
static long rendered, began;
static int beat_track;
static double origin;      /* the clock when the first sample of this track was heard; eased, for the queue empties in lumps */
int bigo_music_beat(unsigned now_ms, int *beat_ms, int *at_ms) {
    if (!on || volume <= 0 || !beat_track || origin <= 0.0) return 0;
    double t = (double)now_ms - origin;
    if (t < 0.0) return 0;
    *beat_ms = beat_track == ZOMBIE_NIGHT ? 500 : 667;
    *at_ms = beat_track == ZOMBIE_NIGHT ? (int)fmod(t, 500.0 * 256) : (int)(fmod(t, 2000.0 / 3.0) * 1.0005);
    return 1;
}
static void beat_follow(int queued) {
    if (!beat_track) return;
    double o = (double)SDL_GetTicks() - (double)(rendered - began - queued - DEVICE) * 1000.0 / km_rate();
    origin = origin <= 0.0 || fabs(o - origin) > 90.0 ? o : origin + (o - origin) * 0.04;
}

int bigo_music_cabinet(int track, int near_, int percent, int16_t *lr, int frames) {
    if (!track || volume <= 0) { if (!track) cabinet = 0; return 0; }
    if (km_rate() != AUDIO_CABINET_RATE) return 0;
    if (!cabinet) { bigo_music_again(); km_volume(50); km_soon(1); km_restart(track); }
    else if (track != cabinet) km_track(track);
    cabinet = track; km_near(near_);
    for (int done = 0; done < frames; ) {
        int n = km_render(frames - done < BLOCK ? frames - done : BLOCK); const float *f = (const float *)(km_mem + km_addr());
        if (n <= 0) return 0;
        for (int i = 0; i < n * 2; i++) { float v = (float)lr[done * 2 + i] + f[i] * (float)percent * 327.67f; lr[done * 2 + i] = (int16_t)(v > 32767.0f ? 32767.0f : v < -32767.0f ? -32767.0f : v); }
        done += n;
    }
    return 1;
}

void bigo_music_frame(const BigoRun *r, int hour, int near_) {
    if (cabinet) { cozy_music_off(); return; }
    if (r && r->cozy.on) { if (on) { on = 0; audio_stream_stop(); } cozy_music_on(r, hour, near_); return; }
    cozy_music_off();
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
        rendered = began = 0; beat_track = 0; origin = 0.0;
    }
    if (volume <= 0) return;
    if (r->music_going && want != ZOMBIE_NIGHT) {
        want = ZOMBIE_NIGHT;
        km_track(want);
        SDL_Log("BIG_O: Zombie Night, %u s in", (r->now_ms - r->start_ms) / 1000u);
    }
    km_near(r->music_chase && r->phase != BIGO_PHASE_DEAD);   /* you are dead: the drums leave, the night stays */
    for (int k = 0; k < 96; k++) {
        int q = audio_stream_queued();
        if (q < 0) return;
        if (!k) beat_follow(q);
        if (q >= AHEAD) return;
        int n = km_render(km_now() == want ? BLOCK : FINE), now = km_now();
        if (now == want && beat_track != want) { beat_track = want; began = rendered; origin = 0.0; }   /* its first sample is in this block */
        rendered += n;
        if (audio_stream_push_f32((const float *)(km_mem + km_addr()), n, km_rate()) <= 0) return;
    }
}
#endif
