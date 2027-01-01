#include "clip_stretch.h"
#include "../simulation/tyler_clock_mod.h"
#include "audio.h"
#include "audio_wav.h"
#include "audio_chain.h"
#include "../simulation/siren_rules.h"   /* SIREN_KIND_SILENT: the kinds are PARENA's, not this file's */
#include "siren_dsp.h"                   /* the oscillator, header-only so it can be measured offline */
#include "engine_dsp.h"                  /* BEDROCK RACERS: engines, tyres, pops and race beeps (header-only) */
#include "wind_dsp.h"                    /* the bed's filter/smoothing/pan law, same reason */
#include "thunder_dsp.h"                 /* the rumble's five seconds, same reason */
#include "icecream_dsp.h"                /* the vendor's song, same reason (and it includes its rules) */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

/* ── Constants ──────────────────────────────────────────────────────────── */

#define SAMPLE_RATE    22050
#define NUM_CHANNELS   2        /* stereo */
#define BUFFER_FRAMES  512

#define MAX_SOUNDS     123      /* 0-5 weapons, 6-10 footstep pentatonic notes, 11-13 shield hit/break/pickup (#539-541), 14-15 the civic boss's verdict read/served, 16-19 thunder (one per variant), 20-29 the shield regen tick, one buffer per ramp step, 30 a car blowing up, 31 the rocket launcher, 32-34 BIG RIG: a step, a stomp, the horn, 35-41 the sword: swing, cut, guarded, parried, a wall, on the beat, the guard breaks */
#define MAX_MIX        16       /* simultaneous effect voices */
#define MAX_CLIP_VOICES 4       /* spoken clips (TYLER VO) have their own pool, never stolen by effects */
#define NUM_VOICES     (MAX_MIX + MAX_CLIP_VOICES)
#define MAX_CLIPS      64
#define CLIP_PATH_LEN  160
#define MAX_CLIP_VARIANTS 24     /* slowed copies of clips (MODE_TYLER speed slider), built on the host thread */

/* ── Internal types ─────────────────────────────────────────────────────── */

typedef struct {
    int16_t *buf;   /* stereo interleaved frames */
    int      len;   /* number of frames (not bytes) */
} SoundBuf;

typedef struct {
    const SoundBuf *snd;
    int             pos;
    float           lgain;
    float           rgain;
    int             active;
} Voice;

/* ── Globals ────────────────────────────────────────────────────────────── */

static SoundBuf       g_snd[MAX_SOUNDS];
static Voice          g_voices[NUM_VOICES];
static SoundBuf       g_clips[MAX_CLIPS];
/* A clip rendered at another speed (clip_stretch.c), cached by (clip, speed, mode). A variant is only replaced when no
   voice is playing it, so the mixer never reads freed memory. */
typedef struct { int clip, speed, mode; unsigned int used; SoundBuf buf; } ClipVariant;
static ClipVariant    g_variants[MAX_CLIP_VARIANTS];
static unsigned int   g_variant_tick;
static char           g_clip_path[MAX_CLIPS][CLIP_PATH_LEN];
static int            g_clip_count;
static SDL_AudioDeviceID g_dev;
static SDL_mutex     *g_mutex;

/* ── Music: one stereo F32 stream (Hamr World's bard songs) ───────────────────
 * Android gives an app ONE audio device (SDL2's Android backend and android-og's og_sdl.c both refuse a second), so
 * anything else that wants to be heard plays through this mixer rather than opening its own. A new stream replaces the
 * one playing. The samples are copied, so the caller may overwrite its buffer straight away. */
static float *g_music;          /* interleaved L R */
static int    g_music_frames, g_music_cap;
static double g_music_pos, g_music_step;
static float  g_music_gain = 0.8f;
static int    g_music_on;
static void music_add(float *l, float *r) {
    if (!g_music_on) return;
    int i = (int)g_music_pos;
    if (i + 1 >= g_music_frames) { g_music_on = 0; return; }
    float f = (float)(g_music_pos - i);
    *l += (g_music[i * 2] + (g_music[i * 2 + 2] - g_music[i * 2]) * f) * g_music_gain;
    *r += (g_music[i * 2 + 1] + (g_music[i * 2 + 3] - g_music[i * 2 + 1]) * f) * g_music_gain;
    g_music_pos += g_music_step;
}
/* ── The stream: a ring of stereo F32 the caller keeps topped up (Hamr World's zone music) ───────────────────────────────
 * Unlike the music above (one finished buffer), this is fed in blocks while it plays: audio_stream_push_f32 appends, the mixer
 * reads at the stream's rate, and audio_stream_room says how many frames fit. Running dry is silence until more arrives. */
#define STREAM_CAP 32768        /* frames: 1.5 s at 22050 */
static float  g_stream[STREAM_CAP * 2];
static long   g_stream_w;       /* frames written, ever */
static double g_stream_pos, g_stream_step = 1.0;   /* frames read, ever (fractional when resampling) */
static float  g_stream_gain = 0.8f;
static void stream_add(float *l, float *r) {
    long i = (long)g_stream_pos;
    if (i + 1 >= g_stream_w) return;
    float f = (float)(g_stream_pos - (double)i);
    int a = (int)(i % STREAM_CAP), b = (int)((i + 1) % STREAM_CAP);
    *l += (g_stream[a * 2] + (g_stream[b * 2] - g_stream[a * 2]) * f) * g_stream_gain;
    *r += (g_stream[a * 2 + 1] + (g_stream[b * 2 + 1] - g_stream[a * 2 + 1]) * f) * g_stream_gain;
    g_stream_pos += g_stream_step;
}
/* ── A cabinet's game: a ring of S16 at the mixer's rate (audio_cabinet_*). Past the master chain, so it sounds as the game made it ─────── */
#define CABINET_CAP 8192        /* frames: 0.37 s */
static int16_t g_cabinet[CABINET_CAP * 2];
static unsigned g_cabinet_w, g_cabinet_r;
static int g_cabinet_on, g_held;
static void cabinet_add(int16_t *out, int frames) {
    for (int i = 0; i < frames && g_cabinet_r != g_cabinet_w; i++, g_cabinet_r++) for (int k = 0; k < 2; k++) {
        int v = out[i * 2 + k] + g_cabinet[(g_cabinet_r % CABINET_CAP) * 2 + k]; out[i * 2 + k] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}
static AudioChain     g_chain;        /* NOCK master chain (PARENA DSP), see audio_set_master_chain */
static int            g_chain_on;
#define CHAIN_MAX_FRAMES 8192
static float          g_mixf[CHAIN_MAX_FRAMES * NUM_CHANNELS];

/* Wind bed (founder: "add basic wind sound effects for storms"). One looping buffer of filtered noise,
 * mixed under the effects -- gain, brightness and pan are resolved by PARENA's weather rules and handed in
 * by the host through audio_set_wind, so this file never invents weather. */
#define WIND_LOOP_FRAMES (SAMPLE_RATE * 4)
#define WIND_FADE_FRAMES (SAMPLE_RATE / 2)   /* crossfaded so the 4 s loop joins without a click */
static SoundBuf g_wind;
static int      g_wind_pos;
/* The SHAPING lives in wind_dsp.h: gain, brightness and pan smoothing, the brightness one-pole and the
 * one-sided pan law. It is the part that can be measured with no device (wind_dsp_test.c), so it is the part
 * that is not in this file. What stays here is the buffer and its read position. */
static WindDsp  g_wind_dsp;

/* Thunder's whole character is that it ARRIVES LATE: a strike is SEEN first and HEARD later. A host
 * pushes one when SkyWeather counts a bolt, the delay comes from PARENA's travel-time curve, and this
 * queue holds it until it is due. Four deep -- a storm throws a bolt every 3.5-12.5 s and a rumble is 5 s
 * long, so a fifth simultaneous wait means something is wrong upstream, and dropping is better than
 * queueing a bang behind the flash that caused it. Host-thread only, like audio_clip_play's policy. */
#define THUNDER_QUEUE 4
/* frames_left, not a wall clock: the callback itself counts the wait down, so thunder is sample-accurate
 * and cannot drift with the frame rate or with a second clock the host happens to be using. */
/* Four PRE-RENDERED strikes, each with its own noise seed. A storm that plays the same waveform for every
 * bolt is the one thing a listener with eyes closed still notices, and regenerating a 5 s buffer per strike
 * would either hitch the host thread or free a buffer the mixer is still reading. So they are baked once at
 * init (4 x 441 kB) and a strike picks one -- per-bolt variation with no allocation, no free and no lock
 * ordering to get wrong. */
#define THUNDER_VARIANTS 4
static unsigned int g_thunder_seed = 0x7A11B00Bu;
static struct { int waiting; int frames_left; float gain, pan; int variant; } g_thunder[THUNDER_QUEUE];

/* The siren (founder: "add sound affordances for sirens ... classic ems and police sirens"). ONE voice,
 * because a listener hears the loudest siren near them: the host resolves which one that is with PARENA's
 * siren_rules.prn (frequency in millihertz, gain, pan) and this file only turns it into samples. The
 * frequency is integrated into a phase here, so a wail is a continuous glide and not a stepped sample. */
/* The oscillator itself lives in siren_dsp.h: it is the one part of this file that can be verified without
 * an audio device (siren_dsp_test.c renders it offline and measures pitch, pan and clipping), and keeping
 * it here as four floats meant the only way to know it worked was to listen. */
static SirenDsp g_siren;
#define AUDIO_ENGINE_VOICES 4
static EngineDsp g_engines[AUDIO_ENGINE_VOICES];
static ToneDsp g_tones;
/* The ice-cream truck's song: one voice, the loudest truck near the listener, exactly like the siren. The
 * tune and its timings are PARENA's; icecream_dsp.h only turns them into samples. */
static IceCreamDsp g_icecream;
/* and the CHIME a stopped truck rings instead -- a separate voice, because a bell is not the song at a lower
 * volume (icecream_dsp.h's IceCreamChimeDsp explains why). */
static IceCreamChimeDsp g_icecream_chime;

/* ── PCM synthesis helpers ───────────────────────────────────────────────── */

static float fclampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static SoundBuf buf_alloc(int frames) {
    SoundBuf b;
    b.len = frames;
    b.buf = (int16_t *)calloc(frames * NUM_CHANNELS, sizeof(int16_t));
    return b;
}

static void buf_write(SoundBuf *b, int i, float l, float r) {
    b->buf[i * 2]     = (int16_t)(fclampf(l, -1.0f, 1.0f) * 32767.0f);
    b->buf[i * 2 + 1] = (int16_t)(fclampf(r, -1.0f, 1.0f) * 32767.0f);
}

/* 808 kick: pitch-sweep sine + click transient */
static SoundBuf synth_kick(float start_hz, float end_hz, float dur, float amp) {
    int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    float phase = 0.0f;
    const float pi2 = 6.2831853f;
    for (int i = 0; i < n; i++) {
        float t   = (float)i / n;
        float hz  = start_hz + (end_hz - start_hz) * t;
        phase    += (hz / SAMPLE_RATE) * pi2;
        if (phase > pi2) phase -= pi2;
        float env = amp * expf(-t * 7.0f);
        /* transient click at attack */
        if (i < 6) env += 0.45f * (1.0f - (float)i * 0.167f);
        float s = sinf(phase) * env;
        buf_write(&b, i, s, s);
    }
    return b;
}

/* Noise burst: hi-hat / snare style */
static SoundBuf synth_noise(float dur, float amp, float decay) {
    int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    uint32_t rng = 0xABCD1234u;
    for (int i = 0; i < n; i++) {
        rng   = rng * 1664525u + 1013904223u;
        float noise = (float)(int32_t)rng / 2147483648.0f;
        float t   = (float)i / n;
        float env = amp * expf(-t * decay);
        buf_write(&b, i, noise * env, noise * env);
    }
    return b;
}

/* Pure sine tone with decay envelope */
static SoundBuf synth_tone(float hz, float dur, float amp, float decay) {
    int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    float phase = 0.0f;
    float dp = (hz / SAMPLE_RATE) * 6.2831853f;
    for (int i = 0; i < n; i++) {
        float t   = (float)i / n;
        float env = amp * expf(-t * decay);
        /* soft attack */
        if (i < 32) env *= (float)i / 32.0f;
        float s = sinf(phase) * env;
        phase  += dp;
        if (phase > 6.2831853f) phase -= 6.2831853f;
        buf_write(&b, i, s, s);
    }
    return b;
}

/* An air horn: three reeds, each with its harmonics; it swells, holds, and falls off as the pressure goes */
static SoundBuf synth_truck_horn(float dur, float amp) {
    static const float reed[3] = { 146.0f, 185.6f, 219.4f };
    int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    uint32_t rng = 0x51EDu;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SAMPLE_RATE, u = (float)i / (float)n, s = 0.0f, sag = 1.0f - 0.05f * (u > 0.82f ? (u - 0.82f) / 0.18f : 0.0f);
        for (int k = 0; k < 3; k++) for (int h = 1; h <= 6; h++) s += sinf(6.2831853f * reed[k] * sag * (float)h * t + 0.7f * (float)(k * h)) / (float)h;
        rng = rng * 1664525u + 1013904223u;
        float env = u < 0.05f ? u / 0.05f : u > 0.82f ? 1.0f - (u - 0.82f) / 0.18f : 1.0f;
        s = fclampf(s * 0.42f, -1.0f, 1.0f) * 0.9f + 0.05f * (float)(int32_t)rng / 2147483648.0f;
        buf_write(&b, i, s * env * amp, s * env * amp);
    }
    return b;
}

/* Layer two sounds into a new buffer (additive mix, clipped). */
static SoundBuf synth_layer(SoundBuf *a, SoundBuf *b) {
    int n = a->len > b->len ? a->len : b->len;
    SoundBuf out = buf_alloc(n);
    for (int i = 0; i < n; i++) {
        float al = (i < a->len) ? a->buf[i*2]   / 32767.0f : 0.0f;
        float ar = (i < a->len) ? a->buf[i*2+1] / 32767.0f : 0.0f;
        float bl = (i < b->len) ? b->buf[i*2]   / 32767.0f : 0.0f;
        float br = (i < b->len) ? b->buf[i*2+1] / 32767.0f : 0.0f;
        buf_write(&out, i, al + bl, ar + br);
    }
    return out;
}

/* Looping wind bed: filtered noise with a low body and a hiss on top. The raw buffer is generated a
 * half-second long, then that half second is crossfaded onto the head of the loop, so frame N joins frame
 * 0 without the tick a naive loop makes. The brightness filter that shapes it lives in wind_add below,
 * because it has to move while the buffer plays. */
static SoundBuf synth_wind_loop(void) {
    SoundBuf b = buf_alloc(WIND_LOOP_FRAMES);
    int total = WIND_LOOP_FRAMES + WIND_FADE_FRAMES;
    float *raw = (float *)calloc((size_t)total * 2, sizeof(float));
    uint32_t rng = 0x51ED270Bu;
    float lp = 0.0f, lp2 = 0.0f;
    if (!raw) return b;
    for (int i = 0; i < total; i++) {
        rng = rng * 1664525u + 1013904223u;
        float n = (float)(int32_t)rng / 2147483648.0f;
        lp  += (n - lp) * 0.12f;     /* the body of the air */
        lp2 += (lp - lp2) * 0.05f;   /* the low rumble under it */
        float s = lp2 * 0.9f + (n - lp) * 0.35f;   /* body + hiss */
        raw[i * 2] = s; raw[i * 2 + 1] = s;
    }
    for (int i = 0; i < WIND_LOOP_FRAMES; i++) {
        float l = raw[i * 2], r = raw[i * 2 + 1];
        if (i < WIND_FADE_FRAMES) {
            float t = (float)i / (float)WIND_FADE_FRAMES;
            l = raw[i * 2] * t + raw[(WIND_LOOP_FRAMES + i) * 2] * (1.0f - t);
            r = raw[i * 2 + 1] * t + raw[(WIND_LOOP_FRAMES + i) * 2 + 1] * (1.0f - t);
        }
        buf_write(&b, i, l * 0.55f, r * 0.55f);
    }
    free(raw);
    return b;
}

/* Thunder: a crack at the near end and a long rolling rumble under it. The generator itself is
 * thunder_dsp.h -- a pure fill function, so its decay and its peak can be measured offline
 * (thunder_dsp_test.c) instead of only guessed at. Five seconds, so a close strike still has a tail when the
 * next one lands. Nothing about the level is baked in: loudness and delay arrive from
 * weather_audio_rules.prn, so a distant strike is the same sound, quieter and late. */
static SoundBuf synth_thunder(unsigned int seed) {
    int n = SAMPLE_RATE * THUNDER_DSP_SECONDS;
    SoundBuf b = buf_alloc(n);
    float *tmp = (float *)calloc((size_t)n * 2, sizeof(float));
    if (!tmp) return b;
    thunder_dsp_fill(tmp, n, SAMPLE_RATE, seed);
    for (int i = 0; i < n; i++) buf_write(&b, i, tmp[i * 2], tmp[i * 2 + 1]);
    free(tmp);
    return b;
}

/* One frame of the wind bed, added to the caller's stereo accumulator. The brightness knob IS this
 * one-pole's cutoff: dull air keeps only the body of the noise, a gale opens it to the hiss -- that is the
 * whole of "it sounds different when it gets windier", one continuous number instead of a second sample.
 * Targets are smoothed per frame so a gust stepping in the sim never clicks in the mix, and the pan uses
 * the same one-sided law as spatial_gains so wind and gunshots agree about left and right. */
static void wind_add(float *dl, float *dr) {
    if (!g_wind.buf || g_wind.len <= 0) return;
    float raw = (float)g_wind.buf[g_wind_pos * 2] / 32767.0f;
    if (++g_wind_pos >= g_wind.len) g_wind_pos = 0;
    float wl = 0.0f, wr = 0.0f;
    wind_dsp_frame(&g_wind_dsp, raw, &wl, &wr);
    *dl += wl;
    *dr += wr;
}

/* One frame of the siren, added to the caller's stereo accumulator. A siren is a TONE, not a buffer: the
 * phase is integrated from PARENA's millihertz every frame, so an EMS hi-lo steps between its two notes and
 * a police wail glides, both without a sample file. The second harmonic gives it the horn bite that a pure
 * sine lacks; the gain smoothing is faster than the wind bed's because a siren has to START when the driver
 * hits boost, not swell in over a second. Pan is the same one-sided law as everything else. */
static void siren_add(float *dl, float *dr) {
    float sl = 0.0f, sr = 0.0f;
    siren_dsp_step(&g_siren, &sl, &sr);
    *dl += sl;
    *dr += sr;
    /* BEDROCK RACERS: the engine voices and the race tones ride the same synth path (silent until a race sets them) */
    for (int ev = 0; ev < AUDIO_ENGINE_VOICES; ev++) {
        engine_dsp_step(&g_engines[ev], &sl, &sr);
        *dl += sl;
        *dr += sr;
    }
    tone_dsp_step(&g_tones, &sl, &sr);
    *dl += sl;
    *dr += sr;
}

/* One frame of the vendor's song, added to the caller's accumulator. The song clock lives in the DSP and only
 * advances while something is playing, so a truck that stops keeps its phase and one that resumes restarts
 * its phrase from the top (a jingle that drops in mid-tune sounds broken). */
static void icecream_add(float *dl, float *dr) {
    float sl = 0.0f, sr = 0.0f;
    icecream_dsp_step(&g_icecream, &sl, &sr);
    *dl += sl;
    *dr += sr;
}

/* One frame of the stopped truck's chime, added to the same accumulator. Its clock runs through its own
 * silence (see IceCreamChimeDsp), so the bell rings every period rather than once. */
static void icecream_chime_add(float *dl, float *dr) {
    float sl = 0.0f, sr = 0.0f;
    icecream_chime_dsp_step(&g_icecream_chime, &sl, &sr);
    *dl += sl;
    *dr += sr;
}

/* ── SDL audio callback (runs on audio thread) ───────────────────────────── */

static void thunder_service(int frames);   /* defined with the voice dispatch below */
static int g_muted, g_hushed;
static void audio_mix(Uint8 *stream, int len);
static void audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    if (g_held) memset(stream, 0, (size_t)len);      /* the world stands still; its voices wait where they are */
    else audio_mix(stream, len);
    SDL_LockMutex(g_mutex); cabinet_add((int16_t *)(void *)stream, len / (NUM_CHANNELS * (int)sizeof(int16_t))); SDL_UnlockMutex(g_mutex);
    if (g_muted) memset(stream, 0, (size_t)len);
}
void audio_mute(int on) { g_muted = on; }
void audio_hush(int on) { g_hushed = on; }
static void device_runs(void) { if (g_dev) SDL_PauseAudioDevice(g_dev, g_held && !g_cabinet_on); }
void audio_hold(int on) {
    if (g_mutex) SDL_LockMutex(g_mutex);
    g_held = on != 0;
    if (g_mutex) SDL_UnlockMutex(g_mutex);
    device_runs();
}
void audio_cabinet_open(int on) {
    if (!g_mutex || g_cabinet_on == (on != 0)) return;
    SDL_LockMutex(g_mutex); g_cabinet_on = on != 0; g_cabinet_r = g_cabinet_w; SDL_UnlockMutex(g_mutex);
    device_runs();
}
int audio_cabinet_queued(void) {
    if (!g_mutex || !g_dev || !g_cabinet_on) return -1;
    SDL_LockMutex(g_mutex); int n = (int)(g_cabinet_w - g_cabinet_r); SDL_UnlockMutex(g_mutex);
    return n;
}
int audio_cabinet_push(const int16_t *lr, int frames) {
    if (!g_mutex || !g_dev || !g_cabinet_on || !lr) return 0;
    SDL_LockMutex(g_mutex);
    int room = CABINET_CAP - (int)(g_cabinet_w - g_cabinet_r); if (frames > room) frames = room;
    for (int i = 0; i < frames; i++, g_cabinet_w++) { int a = (int)(g_cabinet_w % CABINET_CAP); g_cabinet[a * 2] = lr[i * 2]; g_cabinet[a * 2 + 1] = lr[i * 2 + 1]; }
    SDL_UnlockMutex(g_mutex);
    return frames;
}

static void audio_mix(Uint8 *stream, int len) {
    int frames = len / (NUM_CHANNELS * sizeof(int16_t));
    int16_t *out = (int16_t *)stream;
    memset(out, 0, len);

    SDL_LockMutex(g_mutex);
    /* service thunder here, INSIDE the lock and before the mix: a delayed strike starts on the exact
       buffer its travel time expires in, not on the next render frame. */
    thunder_service(frames);
    if (g_chain_on && frames <= CHAIN_MAX_FRAMES) {
        /* NOCK master chain: mix in float, run the PARENA chain, convert once at the end. */
        memset(g_mixf, 0, sizeof(float) * (size_t)frames * NUM_CHANNELS);
        for (int ch = 0; ch < NUM_VOICES; ch++) {
            Voice *v = &g_voices[ch];
            if (!v->active || !v->snd || !v->snd->buf) continue;
            for (int i = 0; i < frames && v->pos < v->snd->len; i++, v->pos++) {
                g_mixf[i * 2]     += v->snd->buf[v->pos * 2]     / 32767.0f * v->lgain;
                g_mixf[i * 2 + 1] += v->snd->buf[v->pos * 2 + 1] / 32767.0f * v->rgain;
            }
            if (v->pos >= v->snd->len) v->active = 0;
        }
        /* the wind bed goes through the same master chain as everything else, before it is processed */
        for (int i = 0; i < frames; i++) { wind_add(&g_mixf[i * 2], &g_mixf[i * 2 + 1]);
                                            siren_add(&g_mixf[i * 2], &g_mixf[i * 2 + 1]);
                                            music_add(&g_mixf[i * 2], &g_mixf[i * 2 + 1]);
                                            stream_add(&g_mixf[i * 2], &g_mixf[i * 2 + 1]); }
        audio_chain_process(&g_chain, g_mixf, frames, NUM_CHANNELS);
        for (int i = 0; i < frames * NUM_CHANNELS; i++) out[i] = (int16_t)(fclampf(g_mixf[i], -1.0f, 1.0f) * 32767.0f);
        SDL_UnlockMutex(g_mutex);
        return;
    }
    for (int ch = 0; ch < NUM_VOICES; ch++) {
        Voice *v = &g_voices[ch];
        if (!v->active || !v->snd || !v->snd->buf) continue;
        for (int i = 0; i < frames && v->pos < v->snd->len; i++, v->pos++) {
            float sl = v->snd->buf[v->pos * 2]     / 32767.0f * v->lgain;
            float sr = v->snd->buf[v->pos * 2 + 1] / 32767.0f * v->rgain;
            float ol = out[i * 2]     / 32767.0f + sl;
            float or_ = out[i * 2 + 1] / 32767.0f + sr;
            out[i * 2]     = (int16_t)(fclampf(ol,  -1.0f, 1.0f) * 32767.0f);
            out[i * 2 + 1] = (int16_t)(fclampf(or_, -1.0f, 1.0f) * 32767.0f);
        }
        if (v->pos >= v->snd->len) v->active = 0;
    }
    /* dry path: the bed is summed into the same int16 frames the effects wrote */
    for (int i = 0; i < frames; i++) {
        float wl = 0.0f, wr = 0.0f;
        wind_add(&wl, &wr);
        siren_add(&wl, &wr);
        icecream_add(&wl, &wr);
        icecream_chime_add(&wl, &wr);
        music_add(&wl, &wr);
        stream_add(&wl, &wr);
        out[i * 2]     = (int16_t)(fclampf(out[i * 2]     / 32767.0f + wl, -1.0f, 1.0f) * 32767.0f);
        out[i * 2 + 1] = (int16_t)(fclampf(out[i * 2 + 1] / 32767.0f + wr, -1.0f, 1.0f) * 32767.0f);
    }
    SDL_UnlockMutex(g_mutex);
}

/* ── Spatial gain calculation ────────────────────────────────────────────── */

/* Compute per-channel gains from source→listener geometry.
 * lyaw = listener's yaw in radians (0 = facing +Z, π/2 = facing +X). */
static void spatial_gains(float sx, float sy, float sz,
                           float lx, float ly, float lz,
                           float lyaw,
                           float *out_l, float *out_r) {
    float dx = sx - lx;
    float dy = sy - ly;
    float dz = sz - lz;
    float dist2 = dx*dx + dy*dy + dz*dz;

    /* Soft distance rolloff: full volume at dist=0, ~50% at 100 units */
    float vol = 1.0f / (1.0f + dist2 * 0.0001f);
    if (vol > 1.0f) vol = 1.0f;

    /* Angle from listener forward to source in XZ plane */
    float angle_src = atan2f(dx, dz);
    float rel = angle_src - lyaw;
    /* pan: +1.0 = source is to listener's right */
    float pan = sinf(rel);
    /* what is on top of you has no side: your own gun is in both ears, whichever way you face */
    float flat = sqrtf(dx*dx + dz*dz);
    if (flat < 6.0f) pan *= flat / 6.0f;

    /* Linear pan: left gain drops as pan increases; right drops as pan decreases */
    *out_l = vol * (1.0f - (pan > 0.0f ? pan : 0.0f));
    *out_r = vol * (1.0f - (pan < 0.0f ? -pan : 0.0f));
}

/* ── Voice dispatch ──────────────────────────────────────────────────────── */

/* start_voice -- the dispatch, assuming the caller already holds g_mutex. Split out of play_sound so the
 * audio callback (which holds the lock for the whole buffer) can start a thunder rumble without deadlocking
 * on a second lock. */
static void start_voice(int snd_id, float lgain, float rgain) {
    if (snd_id < 0 || snd_id >= MAX_SOUNDS) return;
    if (!g_snd[snd_id].buf) return;
    /* Find a free voice; steal the furthest-along if all busy */
    int slot = -1;
    int best_pos = -1;
    for (int i = 0; i < MAX_MIX; i++) {
        if (!g_voices[i].active) { slot = i; break; }
        if (g_voices[i].pos > best_pos) { best_pos = g_voices[i].pos; slot = i; }
    }
    g_voices[slot].snd    = &g_snd[snd_id];
    g_voices[slot].pos    = 0;
    g_voices[slot].lgain  = lgain;
    g_voices[slot].rgain  = rgain;
    g_voices[slot].active = 1;
}

static void play_sound(int snd_id, float lgain, float rgain) {
    if (!g_dev || !g_mutex || g_hushed) return;
    SDL_LockMutex(g_mutex);
    start_voice(snd_id, lgain, rgain);
    SDL_UnlockMutex(g_mutex);
}

/* ── Sound bank indices ──────────────────────────────────────────────────── */
/* 0=WPN_KNIFE 1=WPN_MAGNUM 2=WPN_AR 3=WPN_SHOTGUN 4=WPN_SNIPER 5=WPN_KATANA */
/* 6-10 = pentatonic footstep notes (C4 D4 E4 G4 A4) */

/* a blade through air: noise through a band that rises and falls with it */
/* A quack: a buzz (a duck's syrinx, every harmonic) through a throat that opens and shuts -- two formants gliding down -- and,
 * for one this size, the same an octave under it, a little torn at the edges, and the street answering */
static SoundBuf synth_quack(float dur, float hz0, float hz1, float amp, float tear, float echo) {
    int n = (int)(SAMPLE_RATE * dur), voice = (int)((float)n * (echo > 0 ? 0.62f : 1.0f));
    SoundBuf b = buf_alloc(n);
    float *dry = (float *)calloc((size_t)n, sizeof *dry), ph = 0, ph2 = 0, lo[2] = { 0, 0 }, bd[2] = { 0, 0 };
    if (!dry) return b;
    for (int i = 0; i < voice; i++) {
        float u = (float)i / (float)voice, hz = hz0 + (hz1 - hz0) * u + 9.0f * sinf(u * 60.0f) * u;
        ph += hz / SAMPLE_RATE; if (ph >= 1) ph -= 1;
        ph2 += hz * 0.502f / SAMPLE_RATE; if (ph2 >= 1) ph2 -= 1;
        float saw = (2 * ph - 1) * 0.75f + (ph < 0.18f ? 0.9f : -0.2f) + (2 * ph2 - 1) * 0.55f * tear, open = sinf(3.14159f * powf(u, 0.55f)), out = 0;
        const float f[2] = { 720.0f + 620.0f * open, 1500.0f + 900.0f * open }, g[2] = { 1.0f, 0.62f };
        for (int k = 0; k < 2; k++) { float c = 2.0f * sinf(3.14159f * f[k] / SAMPLE_RATE); lo[k] += c * bd[k]; float hi = saw - lo[k] - 0.22f * bd[k]; bd[k] += c * hi; out += bd[k] * g[k]; }
        float env = (u < 0.03f ? u / 0.03f : 1.0f) * (u > 0.72f ? (1.0f - u) / 0.28f : 1.0f);
        dry[i] = tanhf(out * (0.8f + 1.2f * tear)) * env;
    }
    for (float x = 0, y = 0, *p = dry; p < dry + n; p++) { float in = *p; y = in - x + 0.985f * y; x = in; *p = y; }      /* what the tearing left leaning */
    for (int i = 0; i < n; i++) {
        float s = dry[i];
        for (int e = 1; e <= 5 && echo > 0; e++) { int at = i - (int)(SAMPLE_RATE * (0.061f + 0.053f * (float)e + 0.007f * (float)(e * e))); if (at >= 0) s += dry[at] * echo * powf(0.62f, (float)e); }
        s = fclampf(s * amp, -1.0f, 1.0f);
        buf_write(&b, i, s, s);
    }
    free(dry);
    return b;
}
/* A robot dog's voice: the throat is a dog's (a buzz through two formants that open and shut), the buzz is a motor driver's (a square wave
 * chopped at ninety a second), and it comes out of a loudspeaker the size of a fist. */
static SoundBuf synth_bark(float dur, float hz0, float hz1, float throat, float chop, float amp) {
    int n = (int)(SAMPLE_RATE * (dur + 0.22f)), voice = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    float *dry = (float *)calloc((size_t)n, sizeof *dry), ph = 0, ch = 0, lo[2] = { 0, 0 }, bd[2] = { 0, 0 }, hp = 0; uint32_t rng = 0xD06u;
    if (!dry) return b;
    for (int i = 0; i < voice; i++) {
        float u = (float)i / (float)voice, hz = hz0 + (hz1 - hz0) * powf(u, 0.6f), open = sinf(3.14159f * powf(u, 0.42f)), out = 0;
        rng = rng * 1664525u + 1013904223u;
        ph += hz / SAMPLE_RATE; if (ph >= 1) ph -= 1;
        ch += (92.0f + 30.0f * u) / SAMPLE_RATE; if (ch >= 1) ch -= 1;
        float buzz = (ph < 0.42f ? 0.9f : -0.7f) + (2 * ph - 1) * 0.6f + (float)(int32_t)rng / 2147483648.0f * 0.55f * (1 - u); buzz *= 1.0f - chop * (ch < 0.5f ? 0.0f : 0.8f);
        const float f[2] = { throat * (0.75f + 0.75f * open), throat * (2.3f + 1.1f * open) }, g[2] = { 1.0f, 0.75f };
        for (int k = 0; k < 2; k++) { float c = 2.0f * sinf(3.14159f * f[k] / SAMPLE_RATE); lo[k] += c * bd[k]; float hi = buzz - lo[k] - 0.34f * bd[k]; bd[k] += c * hi; out += bd[k] * g[k]; }
        out = tanhf(out * 1.5f) * (u < 0.025f ? u / 0.025f : 1.0f) * powf(1.0f - u, 0.75f);
        hp += 0.035f * (out - hp); dry[i] = out - hp;
    }
    for (int i = 0; i < n; i++) {
        float s = dry[i]; const int at[3] = { (int)(SAMPLE_RATE * 0.058f), (int)(SAMPLE_RATE * 0.117f), (int)(SAMPLE_RATE * 0.19f) }; const float k[3] = { 0.30f, 0.18f, 0.09f };
        for (int e = 0; e < 3; e++) if (i >= at[e]) s += dry[i - at[e]] * k[e];
        s = fclampf(s * amp, -1.0f, 1.0f); buf_write(&b, i, s, s);
    }
    free(dry);
    return b;
}
/* A raptor's: two notes a little apart, up and down again (hz0, hz1 at `top` of the way, hz2), torn by a rattle in the throat, with breath in it, and a
 * street that answers */
static SoundBuf synth_screech(float dur, float hz0, float hz1, float hz2, float top, float rattle, float deep, float breath, float amp) {
    int n = (int)(SAMPLE_RATE * (dur + 0.34f)), voice = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    float *dry = (float *)calloc((size_t)n, sizeof *dry), ph = 0, p2 = 0, rt = 0, lo[2] = { 0, 0 }, bd[2] = { 0, 0 }, wob = 0, hp = 0; uint32_t rng = 0xC1A35u;
    if (!dry) return b;
    for (int i = 0; i < voice; i++) {
        float u = (float)i / (float)voice, k = u < top ? u / top : (u - top) / (1.0f - top), hz = u < top ? hz0 + (hz1 - hz0) * k * (2.0f - k) : hz1 + (hz2 - hz1) * k * k, out = 0;
        rng = rng * 1664525u + 1013904223u; float air = (float)(int32_t)rng / 2147483648.0f; wob += 0.004f * (air - wob);
        hz *= 1.0f + wob * 1.6f; ph += hz / SAMPLE_RATE; if (ph >= 1) ph -= 1;
        p2 += hz * 1.066f / SAMPLE_RATE; if (p2 >= 1) p2 -= 1;
        rt += rattle * (1.0f - 0.35f * u) / SAMPLE_RATE; if (rt >= 1) rt -= 1;
        float gate = 1.0f - deep * (rt < 0.45f ? 0.0f : 1.0f - (rt - 0.45f) * 0.6f), src = (sinf(6.2831853f * ph) + 0.55f * sinf(12.566371f * ph) + 0.45f * (2 * p2 - 1) + air * breath) * gate;
        const float f[2] = { 1100.0f + hz * 0.55f, 2700.0f + hz * 0.5f }, g[2] = { 0.9f, 0.7f };
        for (int j = 0; j < 2; j++) { float c = 2.0f * sinf(3.14159f * (f[j] > 7000.0f ? 7000.0f : f[j]) / SAMPLE_RATE); lo[j] += c * bd[j]; float hi = src - lo[j] - 0.42f * bd[j]; bd[j] += c * hi; out += bd[j] * g[j]; }
        out = tanhf((out + src * 0.4f) * 1.1f) * (u < 0.03f ? u / 0.03f : 1.0f) * (u > 0.6f ? (1.0f - u) / 0.4f : 1.0f);
        hp += 0.02f * (out - hp); dry[i] = out - hp;
    }
    for (int i = 0; i < n; i++) {
        float s = dry[i]; const int at[3] = { (int)(SAMPLE_RATE * 0.083f), (int)(SAMPLE_RATE * 0.171f), (int)(SAMPLE_RATE * 0.29f) }; const float k[3] = { 0.30f, 0.20f, 0.12f };
        for (int e = 0; e < 3; e++) if (i >= at[e]) s += dry[i - at[e]] * k[e];
        s = fclampf(s * amp, -1.0f, 1.0f); buf_write(&b, i, s, s);
    }
    free(dry);
    return b;
}
/* the same cry out of a machine: it is not made by a throat but by something in one. Held for a moment at a time (a cheap converter), beaten against a tone
 * (hz) that no animal has, in a tin that rings; as loud as it was */
static SoundBuf synth_machine(SoundBuf b, float hz, float much) {
    const int hold = SAMPLE_RATE / 9200 > 1 ? SAMPLE_RATE / 9200 : 1, tin = (int)(SAMPLE_RATE * 0.0021f); float was = 0, is = 0, held = 0, ph = 0, *line = (float *)calloc((size_t)tin, sizeof *line);
    if (!line || !b.buf) { free(line); return b; }
    for (int i = 0; i < b.len; i++) { float a = fabsf((float)b.buf[i * 2] / 32767.0f); if (a > was) was = a; }
    float *o = (float *)calloc((size_t)b.len, sizeof *o); if (!o) { free(line); return b; }
    for (int i = 0; i < b.len; i++) {
        if (i % hold == 0) held = floorf((float)b.buf[i * 2] / 32767.0f * 40.0f + 0.5f) / 40.0f;
        ph += hz * (1.0f + 0.25f * sinf((float)i * 6.2831853f * 7.0f / SAMPLE_RATE)) / SAMPLE_RATE; if (ph >= 1) ph -= 1;
        float x = held * (1.0f - much) + held * sinf(6.2831853f * ph) * much * 1.7f; x += line[i % tin] * 0.46f; line[i % tin] = x; o[i] = tanhf(x * 1.2f); if (fabsf(o[i]) > is) is = fabsf(o[i]);
    }
    for (int i = 0; i < b.len; i++) { float x = is > 1e-4f ? o[i] * was / is : 0; buf_write(&b, i, x, x); }
    free(o); free(line); return b;
}
/* somebody on a radio: a click, a few syllables of a man's voice through a hole in a tin, and the squelch when he lets go. No words in it: those stand
 * over his head. seed: who, and what */
static SoundBuf synth_radio(uint32_t seed, int syllables, float hz0, float amp) {
    float each = 0.115f, dur = 0.05f + each * (float)syllables + 0.13f; int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n); uint32_t rng = seed * 2654435761u + 77u; float ph = 0, lo[2] = { 0, 0 }, bd[2] = { 0, 0 }, hp = 0, lp = 0, f[2] = { 600, 1700 }, want[2] = { 600, 1700 }, hz = hz0; int was = -1;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SAMPLE_RATE, o = 0; rng = rng * 1664525u + 1013904223u; float air = (float)(int32_t)rng / 2147483648.0f;
        if (t < 0.03f) o = air * 0.5f * expf(-t * 160.0f) + (t < 0.004f ? 0.8f : 0.0f);
        else if (t < 0.05f + each * (float)syllables) {
            float u = (t - 0.05f) / each; int k = u < 0 ? 0 : (int)u; float v = u - (float)k;
            if (k != was) { was = k; uint32_t h = (seed + (uint32_t)k * 97u) * 2246822519u; h ^= h >> 13; want[0] = 320.0f + (float)(h & 511u); want[1] = 1050.0f + (float)(h >> 9 & 1023u); hz = hz0 * (0.92f + 0.22f * (float)(h >> 20 & 255u) / 255.0f) * (1.0f - 0.10f * (float)k / (float)syllables); }
            for (int j = 0; j < 2; j++) f[j] += (want[j] - f[j]) * 0.0016f;
            ph += hz / SAMPLE_RATE; if (ph >= 1) ph -= 1;
            float hard = v < 0.16f ? 1.0f : 0.0f, src = (2.0f * ph - 1.0f) * 0.8f * (1.0f - 0.7f * hard) + air * (0.10f + 0.65f * hard), env = v < 0.12f ? v / 0.12f : v > 0.78f ? (1.0f - v) / 0.22f : 1.0f;
            for (int j = 0; j < 2; j++) { float c = 2.0f * sinf(3.14159f * f[j] / SAMPLE_RATE); lo[j] += c * bd[j]; float hi = src - lo[j] - 0.20f * bd[j]; bd[j] += c * hi; o += bd[j] * (j ? 0.55f : 0.9f); }
            o = o * env + air * 0.045f;
        } else { float q = (t - 0.05f - each * (float)syllables) / 0.13f; o = air * 0.42f * (1.0f - q) * (1.0f - q); }
        o = tanhf(o * 2.6f); hp += 0.055f * (o - hp); lp += 0.36f * ((o - hp) - lp);      /* the tin */
        o = fclampf(lp * amp, -1.0f, 1.0f); buf_write(&b, i, o, o);
    }
    return b;
}
/* steel on steel, and what drives it: a tick with two ringing notes under it, and a geared motor that runs from hz0 to hz1 while it does */
static SoundBuf synth_servo(float dur, float hz0, float hz1, float whirr, float tick, float ring, float amp) {
    int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    uint32_t rng = 0x5E7F0u; float ph = 0, lo = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / SAMPLE_RATE, u = (float)i / (float)n;
        rng = rng * 1664525u + 1013904223u; lo += 0.5f * ((float)(int32_t)rng / 2147483648.0f - lo);
        ph += (hz0 + (hz1 - hz0) * u) / SAMPLE_RATE; if (ph >= 1) ph -= 1;
        float w = ((ph < 0.5f ? 1.0f : -1.0f) * 0.35f + sinf(6.2831853f * ph * 7.0f) * 0.4f + sinf(6.2831853f * ph * 13.0f) * 0.22f) * sinf(3.14159f * powf(u, 0.6f)) * whirr;
        float k = lo * expf(-t * 190.0f) * 1.5f * tick + (sinf(6.2831853f * ring * t) * expf(-t * 46.0f) + 0.6f * sinf(6.2831853f * ring * 1.71f * t) * expf(-t * 70.0f)) * 0.34f * tick + sinf(6.2831853f * 105.0f * t) * expf(-t * 38.0f) * 0.45f * tick;
        float o = fclampf((w + k) * amp, -1.0f, 1.0f); buf_write(&b, i, o, o);
    }
    return b;
}
/* two fingers in the mouth: a short one up, then a long one up and over, with the breath in it */
static SoundBuf synth_whistle(float dur, float amp) {
    int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    uint32_t rng = 0x7A1Cu;
    float ph = 0, lo = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)n, u, hz, env;
        rng = rng * 1664525u + 1013904223u;
        if (t < 0.30f) { u = t / 0.30f; hz = 1650.0f + 950.0f * u; }
        else if (t < 0.40f) { u = 0; hz = 1800.0f; }
        else { u = (t - 0.40f) / 0.60f; hz = 1800.0f + 1250.0f * sinf(3.14159f * powf(u, 0.62f)); }
        env = sinf(3.14159f * powf(u, 0.45f));
        ph += hz / (float)SAMPLE_RATE * 6.2831853f; if (ph > 6.2831853f) ph -= 6.2831853f;
        lo += 0.35f * ((float)(int32_t)rng / 2147483648.0f - lo);
        float s = (sinf(ph) + 0.18f * sinf(2 * ph) + 0.16f * lo) * env * amp;
        buf_write(&b, i, s, s);
    }
    return b;
}
/* water thrown up: noise that starts bright and goes dull, and bubbles closing over it. slow 1: a wave running up a beach instead */
static SoundBuf synth_water(float dur, float amp, float bright, int bubbles, int slow) {
    int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    uint32_t rng = 0x5EA17u; float lo = 0, lo2 = 0, hi = 0, ph = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)n, s = (float)i / (float)SAMPLE_RATE, env, k, bub = 0;
        rng = rng * 1664525u + 1013904223u; float w = (float)(int32_t)rng / 2147483648.0f;
        env = slow ? sinf(3.14159f * powf(t, 0.55f)) : (t < 0.02f ? t / 0.02f : powf(1.0f - (t - 0.02f) / 0.98f, 2.4f));
        k = (slow ? 0.05f + 0.16f * sinf(3.14159f * t) : bright * (1.0f - 0.85f * t) + 0.03f); lo += k * (w - lo); lo2 += k * (lo - lo2); hi += 0.004f * (lo2 - hi);
        for (int q = 0; q < bubbles; q++) { float at = 0.06f + 0.11f * (float)q + 0.03f * (float)(q * q % 3), u = s - at; if (u > 0 && u < 0.09f) { ph = 6.2831853f * (260.0f + 90.0f * (float)(q * 7 % 5) + 2400.0f * u) * u; bub += sinf(ph) * (1.0f - u / 0.09f) * 0.16f; } }
        float o = ((lo2 - hi) * (slow ? 2.6f : 2.2f) * env + bub * (1.0f - t)) * amp;
        buf_write(&b, i, o, o);
    }
    return b;
}
/* somebody in the water, softly (founder 2026-12-31: "very loud and sound like a crash kind of"). No crack at the start of it and nothing bright: a swell
 * of water that darkens as it closes, a second one falling back into it, and drops. rise: seconds until it is at its fullest; hz0, hz1: how bright, then and
 * at the end; peak: how loud it is at its loudest, for good */
static SoundBuf synth_plunge(float dur, float rise, float hz0, float hz1, int drops, float drop_amp, float peak) {
    const int n = (int)(SAMPLE_RATE * dur); SoundBuf b = buf_alloc(n); float *o = (float *)calloc((size_t)n, sizeof *o), most = 0; if (!o) return b;
    uint32_t rng = 0x5EA17u; float l[3] = { 0, 0, 0 }, low = 0;
    for (int i = 0; i < n; i++) {
        const float s = (float)i / SAMPLE_RATE, t = s / dur, in = s < rise ? 0.5f - 0.5f * cosf(3.14159f * s / rise) : 1.0f, late = s - rise * 2.2f - 0.10f, hz = hz1 + (hz0 - hz1) * expf(-3.2f * t), k = 1.0f - expf(-6.2831853f * hz / SAMPLE_RATE);
        rng = rng * 1664525u + 1013904223u; l[0] += k * ((float)(int32_t)rng / 2147483648.0f - l[0]); l[1] += k * (l[0] - l[1]); l[2] += k * (l[1] - l[2]); low += 0.011f * (l[2] - low);      /* (nothing under 80 Hz: that is a thud) */
        float env = in * expf(-4.6f * (s > rise ? s - rise : 0) / (dur - rise)); if (late > 0) env += 0.42f * (1.0f - expf(-late * 26.0f)) * expf(-7.0f * late / dur);
        o[i] = (l[2] - low) * env * sqrtf(900.0f / hz) * (t > 0.85f ? (1.0f - t) / 0.15f : 1.0f); if (fabsf(o[i]) > most) most = fabsf(o[i]);
    }
    for (int i = 0; i < n; i++) o[i] = most > 1e-6f ? o[i] / most * peak : 0;
    for (int q = 0; q < drops; q++) {      /* a drop: a small round note that goes up */
        const float at = rise + 0.13f + (dur - rise - 0.25f) * ((float)q + 0.4f * (float)(q * 7 % 3)) / (float)(drops + 1), f = 420.0f + 110.0f * (float)(q * 5 % 4); float ph = 0;
        for (int i = (int)(at * SAMPLE_RATE); i < n; i++) { const float u = (float)i / SAMPLE_RATE - at; if (u > 0.075f) break; ph += 6.2831853f * (f + 3600.0f * u) / SAMPLE_RATE; o[i] += sinf(ph) * sinf(3.14159f * u / 0.075f) * expf(-u * 22.0f) * drop_amp; }
    }
    for (int i = 0; i < n; i++) buf_write(&b, i, fclampf(o[i], -1, 1), fclampf(o[i], -1, 1));
    free(o); return b;
}
/* a bit of something that goes on: noise between lo and hi, with `ring` of two metal notes in it, swelling and fading so that one laid half over the next
 * makes one sound of them (a skateboard's wheels, its trucks along an edge). peak: how loud it is at its loudest, for good */
static SoundBuf synth_grain(float dur, float lo, float hi, float ring, float ring_hz, float peak, uint32_t seed) {
    const int n = (int)(SAMPLE_RATE * dur); SoundBuf b = buf_alloc(n); float *o = (float *)calloc((size_t)n, sizeof *o), most = 0, l1 = 0, l2 = 0, h1 = 0, am = 0; if (!o) return b;
    const float kh = 1.0f - expf(-6.2831853f * hi / SAMPLE_RATE), kl = 1.0f - expf(-6.2831853f * lo / SAMPLE_RATE); uint32_t rng = seed;
    for (int i = 0; i < n; i++) {
        const float s = (float)i / SAMPLE_RATE, w = 0.5f - 0.5f * cosf(6.2831853f * (float)i / (float)n); rng = rng * 1664525u + 1013904223u; const float x = (float)(int32_t)rng / 2147483648.0f;
        l1 += kh * (x - l1); l2 += kh * (l1 - l2); h1 += kl * (l2 - h1); am += 0.004f * (fabsf(x) - am);
        o[i] = ((l2 - h1) + ring * (sinf(6.2831853f * ring_hz * s) + 0.6f * sinf(6.2831853f * ring_hz * 1.47f * s + 1.0f)) * (0.35f + am) * 0.2f) * w; if (fabsf(o[i]) > most) most = fabsf(o[i]);
    }
    for (int i = 0; i < n; i++) { const float q = most > 1e-6f ? o[i] / most * peak : 0; buf_write(&b, i, q, q); }
    free(o); return b;
}
/* a ship's horn: reeds a few hertz apart under one bell, that take a moment to speak and die away over the water. lo: the lowest of them */
static SoundBuf synth_horn(float dur, float lo, float amp) {
    int n = (int)(SAMPLE_RATE * dur); SoundBuf b = buf_alloc(n); float ph[5] = { 0 }, f1 = 0, f2 = 0, e1 = 0, e2 = 0; static const float R[5] = { 1.0f, 1.006f, 1.26f, 1.498f, 2.004f }, A[5] = { 1.0f, 0.8f, 0.55f, 0.6f, 0.25f }; uint32_t rng = 0x40124u;
    for (int i = 0; i < n; i++) {
        float s = (float)i / (float)SAMPLE_RATE, hold = dur * 0.70f, env = s < 0.22f ? s / 0.22f : s < hold ? 1.0f : expf(-(s - hold) * 5.0f), x = 0, pitch = lo * (1.0f - 0.03f * expf(-s * 9.0f)); if (s > dur - 0.05f) env *= (dur - s) / 0.05f;
        for (int k = 0; k < 5; k++) { ph[k] += pitch * R[k] / (float)SAMPLE_RATE; ph[k] -= floorf(ph[k]); x += A[k] * (2.0f * ph[k] - 1.0f); }
        rng = rng * 1664525u + 1013904223u; x += 0.10f * (float)(int32_t)rng / 2147483648.0f; float k = 0.05f + 0.06f * env; f1 += k * (x - f1); f2 += k * (f1 - f2); e1 += 0.0006f * (f2 - e1); e2 = f2 - e1; float o = tanhf(e2 * 1.5f) * env * amp; buf_write(&b, i, o, o);
    }
    return b;
}
static SoundBuf synth_swish(float dur, float amp) {
    int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    uint32_t rng = 0x51A5Bu;
    float lo = 0, band = 0;
    for (int i = 0; i < n; i++) {
        rng = rng * 1664525u + 1013904223u;
        float x = (float)(int32_t)rng / 2147483648.0f, t = (float)i / (float)n, up = sinf(3.14159f * powf(t, 0.75f));
        float f = 2.0f * sinf(3.14159f * (600.0f + 2300.0f * up) / (float)SAMPLE_RATE);
        float hi = x - lo - 0.55f * band;
        band += f * hi; lo += f * band;
        b.buf[i] = amp * up * up * band * 0.9f;
    }
    return b;
}
/* Cymbal/crash: noise pushed through a double first-difference (a cheap high-pass, so only the fizz is left)
 * plus six inharmonic partials below Nyquist (11025 Hz at the 22050 Hz device rate), long exponential decay. */
static SoundBuf synth_cymbal(float dur, float amp) {
    int n = (int)(SAMPLE_RATE * dur);
    SoundBuf b = buf_alloc(n);
    static const float PARTIAL_HZ[6] = { 3140.0f, 4217.0f, 5333.0f, 6491.0f, 7757.0f, 9319.0f };
    float ph[6] = {0};
    uint32_t rng = 0x5EEDBEEFu;
    float n1 = 0.0f, n2 = 0.0f;
    for (int i = 0; i < n; i++) {
        rng = rng * 1664525u + 1013904223u;
        float noise = (float)(int32_t)rng / 2147483648.0f;
        float hp = noise - 2.0f * n1 + n2;      /* second difference */
        n2 = n1; n1 = noise;
        float t = (float)i / n;
        float env = amp * expf(-t * 5.5f);
        float tones = 0.0f;
        for (int k = 0; k < 6; k++) {
            tones += sinf(ph[k]) * 0.07f;
            ph[k] += (PARTIAL_HZ[k] / SAMPLE_RATE) * 6.2831853f;
            if (ph[k] > 6.2831853f) ph[k] -= 6.2831853f;
        }
        float s = (hp * 0.28f + tones) * env;
        if (i < 24) s *= (float)i / 24.0f;      /* soft attack, no click */
        buf_write(&b, i, s, s);
    }
    return b;
}

/* Rising three-note chime (shield pack pickup): E5, A5, E6, each ringing ~0.3 s, 70 ms apart. */
static SoundBuf synth_chime(float amp) {
    static const float NOTE_HZ[3] = { 659.25f, 880.0f, 1318.51f };
    int n = (int)(SAMPLE_RATE * 0.50f);
    SoundBuf b = buf_alloc(n);
    for (int k = 0; k < 3; k++) {
        int start = (int)(SAMPLE_RATE * 0.07f * k);
        float dp = (NOTE_HZ[k] / SAMPLE_RATE) * 6.2831853f, phase = 0.0f;
        for (int i = start; i < n; i++) {
            float t = (float)(i - start) / (float)(n - start);
            float env = amp * expf(-t * 7.0f);
            if (i - start < 24) env *= (float)(i - start) / 24.0f;
            float s = sinf(phase) * env + sinf(phase * 2.0f) * env * 0.25f;
            phase += dp;
            if (phase > 6.2831853f) phase -= 6.2831853f;
            float l = b.buf[i * 2] / 32767.0f;
            buf_write(&b, i, l + s, l + s);
        }
    }
    return b;
}

static const float PENTATONIC_HZ[5] = { 261.63f, 293.66f, 329.63f, 392.00f, 440.00f };

/* ── Public API ─────────────────────────────────────────────────────────── */

/* The ramp ladder, single-sourced: 1320 Hz on the first tick, +60 Hz per step, 1860 Hz at the cap.
 * 60 Hz is small enough to stay a timbre rather than a tune (eight steps would be a musical
 * interval), and big enough that the tenth tick is unmistakably higher than the first. */
int audio_shield_regen_step_hz(int step) {
    if (step < 0) step = 0;
    if (step > 9) step = 9;
    return 1320 + 60 * step;
}

void audio_init(void) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
        SDL_Log("[audio] SDL_InitSubSystem(AUDIO) failed: %s", SDL_GetError());
        return;
    }

    g_mutex = SDL_CreateMutex();
    if (!g_mutex) { SDL_Log("[audio] mutex create failed"); return; }

    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq     = SAMPLE_RATE;
    want.format   = AUDIO_S16SYS;
    want.channels = NUM_CHANNELS;
    want.samples  = BUFFER_FRAMES;
    want.callback = audio_callback;

    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_dev) {
        SDL_Log("[audio] SDL_OpenAudioDevice failed: %s", SDL_GetError());
        return;
    }

    /* ── Synthesize weapon sounds ─── */

    /* 0: Knife — tight metallic tone + hi-hat */
    {
        SoundBuf tone  = synth_tone(1600.0f, 0.035f, 0.5f, 40.0f);
        SoundBuf hat   = synth_noise(0.028f, 0.4f, 60.0f);
        SoundBuf mix   = synth_layer(&tone, &hat);
        free(tone.buf); free(hat.buf);
        g_snd[0] = mix;
    }
    /* 1: Magnum — deep 808 kick */
    g_snd[1] = synth_kick(200.0f, 38.0f, 0.22f, 0.95f);

    /* 2: AR — rapid hi-hat burst */
    g_snd[2] = synth_noise(0.022f, 0.65f, 80.0f);

    /* 3: Shotgun — layered kick + heavy noise */
    {
        SoundBuf kick  = synth_kick(175.0f, 52.0f, 0.14f, 0.85f);
        SoundBuf blast = synth_noise(0.12f, 0.75f, 18.0f);
        SoundBuf mix   = synth_layer(&kick, &blast);
        free(kick.buf); free(blast.buf);
        g_snd[3] = mix;
    }
    /* 4: Sniper — sub bass boom (very low sweep) */
    g_snd[4] = synth_kick(85.0f, 16.0f, 0.50f, 0.92f);

    /* 5: Katana — mid metallic tone + hi-hat slice */
    {
        SoundBuf tone  = synth_tone(880.0f, 0.07f, 0.55f, 30.0f);
        SoundBuf hat   = synth_noise(0.065f, 0.5f, 35.0f);
        SoundBuf mix   = synth_layer(&tone, &hat);
        free(tone.buf); free(hat.buf);
        g_snd[5] = mix;
    }

    /* ── Synthesize pentatonic footstep notes (6-10) ─── */
    for (int n = 0; n < 5; n++) {
        g_snd[6 + n] = synth_tone(PENTATONIC_HZ[n], 0.10f, 0.38f, 22.0f);
    }

    /* 11: shield hit -- a short downward electric zap + a crackle of noise */
    {
        SoundBuf zap = synth_kick(1500.0f, 380.0f, 0.10f, 0.50f);
        SoundBuf crk = synth_noise(0.06f, 0.30f, 45.0f);
        g_snd[11] = synth_layer(&zap, &crk);
        free(zap.buf); free(crk.buf);
    }
    /* 12: shield break -- snare (noise crack + 190 Hz body) over a crash cymbal, ~0.8 s */
    {
        SoundBuf crack = synth_noise(0.20f, 0.50f, 13.0f);
        SoundBuf body  = synth_tone(190.0f, 0.14f, 0.45f, 20.0f);
        SoundBuf snare = synth_layer(&crack, &body);
        SoundBuf crash = synth_cymbal(0.80f, 0.60f);
        g_snd[12] = synth_layer(&snare, &crash);
        free(crack.buf); free(body.buf); free(snare.buf); free(crash.buf);
    }
    /* 13: shield pack pickup -- rising chime */
    g_snd[13] = synth_chime(0.42f);
    /* 20-29: shield regen tick -- one buffer per ramp step (1..10). One per second while a broken
       shield comes back, so every step has to be the quietest cue in the bank and short (55 ms).
       The pitch climbs 60 Hz per step (1320 -> 1860 Hz): a recovery should sound like it is getting
       stronger, but a full musical interval per tick would turn nineteen seconds into a melody, and
       borrowing the pickup chime would make a regen tick indistinguishable from finding a pack. The
       amplitude is identical at every step -- the ramp is heard as pitch, never as volume, so ten
       ticks in a row can never become the loudest thing in a fight. */
    for (int step = 0; step < 10; step++) {
        g_snd[20 + step] = synth_tone(audio_shield_regen_step_hz(step), 0.055f, 0.22f, 40.0f);
    }

    /* ── The civic boss's verdict (AI_ROLE_MAGISTRATE) ───────────
       14: the sentence being READ -- a gavel rap on wood: a short high-to-mid pitch sweep (the block,
           not a gunshot) plus a tight woody crack, deliberately quieter than any weapon so it reads as
           "something is about to happen" and never as "you are being shot at". Its whole job is to be
           audible through the magnum fire that is still going on around it. */
    {
        SoundBuf block = synth_kick(430.0f, 165.0f, 0.060f, 0.52f);
        SoundBuf crack = synth_noise(0.038f, 0.26f, 62.0f);
        g_snd[14] = synth_layer(&block, &crack);
        free(block.buf); free(crack.buf);
    }
    /* 15: the sentence SERVED -- the same gavel, but heavy: a deep 110->26 Hz body sweep, a cymbal's
       fizz on top for the room, so the two cues are obviously the same object hit twice, once to call
       order and once to end the argument. */
    {
        SoundBuf body  = synth_kick(110.0f, 26.0f, 0.40f, 0.92f);
        SoundBuf fizz  = synth_cymbal(0.55f, 0.30f);
        SoundBuf stamp = synth_layer(&body, &fizz);
        SoundBuf knock = synth_noise(0.05f, 0.30f, 40.0f);
        g_snd[15] = synth_layer(&stamp, &knock);
        free(body.buf); free(fizz.buf); free(stamp.buf); free(knock.buf);
    }

    /* 16-19: thunder, one buffer per variant. Held until its travel time is up -- see
       audio_play_thunder/thunder_service -- and the strike that lands picks a variant, so a storm's bolts
       are not the same waveform over and over. */
    for (int tv = 0; tv < THUNDER_VARIANTS; tv++)
        g_snd[16 + tv] = synth_thunder(0x9E3779B9u * (unsigned int)(tv + 1) + 0x7A11B00Bu);

    /* 30: a car blowing up -- the crack, a long low drop under it, and the rubble falling back */
    {
        SoundBuf body  = synth_kick(140.0f, 18.0f, 0.95f, 1.0f);
        SoundBuf crack = synth_noise(0.75f, 0.85f, 5.0f);
        g_snd[30] = synth_layer(&body, &crack);
        free(body.buf); free(crack.buf);
    }
    /* 31: the rocket launcher -- the thump of it leaving, and the motor's hiss going away */
    {
        SoundBuf thump = synth_kick(150.0f, 45.0f, 0.18f, 0.80f);
        SoundBuf motor = synth_noise(0.45f, 0.55f, 7.0f);
        g_snd[31] = synth_layer(&thump, &motor);
        free(thump.buf); free(motor.buf);
    }
    /* 32-34: BIG RIG. A step is a truck set down; a stomp is one dropped, with what it broke; the horn is three reeds a
       little out of tune with each other, and the air going out of the tank */
    {
        SoundBuf body = synth_kick(92.0f, 24.0f, 0.42f, 0.95f), clank = synth_tone(311.0f, 0.22f, 0.12f, 11.0f), grit = synth_noise(0.16f, 0.22f, 16.0f);
        SoundBuf two = synth_layer(&body, &clank);
        g_snd[32] = synth_layer(&two, &grit);
        free(body.buf); free(clank.buf); free(grit.buf); free(two.buf);
        SoundBuf drop = synth_kick(120.0f, 14.0f, 1.25f, 1.0f), rubble = synth_noise(1.0f, 0.62f, 4.2f), ring = synth_tone(147.0f, 0.7f, 0.16f, 6.0f);
        two = synth_layer(&drop, &rubble);
        g_snd[33] = synth_layer(&two, &ring);
        free(drop.buf); free(rubble.buf); free(ring.buf); free(two.buf);
        g_snd[34] = synth_truck_horn(1.7f, 0.62f);
    }

    /* 35-41: the sword. Air; meat; steel on steel, short; the same rung, long and clear; steel on stone; a cut played on the beat,
       a fifth over the music's own clicks; a guard giving way */
    {
        g_snd[35] = synth_swish(0.17f, 0.50f);
        SoundBuf thud = synth_kick(210.0f, 70.0f, 0.10f, 0.60f), wet = synth_noise(0.075f, 0.42f, 30.0f);
        g_snd[36] = synth_layer(&thud, &wet); free(thud.buf); free(wet.buf);
        SoundBuf a = synth_tone(2210.0f, 0.16f, 0.30f, 20.0f), b = synth_tone(3370.0f, 0.12f, 0.22f, 26.0f), tick = synth_noise(0.018f, 0.55f, 90.0f), two = synth_layer(&a, &b);
        g_snd[37] = synth_layer(&two, &tick); free(a.buf); free(b.buf); free(tick.buf); free(two.buf);
        a = synth_tone(2637.0f, 0.75f, 0.34f, 5.0f); b = synth_tone(3951.0f, 0.60f, 0.22f, 6.5f); tick = synth_noise(0.02f, 0.60f, 80.0f); two = synth_layer(&a, &b);
        g_snd[38] = synth_layer(&two, &tick); free(a.buf); free(b.buf); free(tick.buf); free(two.buf);
        a = synth_tone(940.0f, 0.14f, 0.30f, 22.0f); tick = synth_noise(0.09f, 0.45f, 34.0f);
        g_snd[39] = synth_layer(&a, &tick); free(a.buf); free(tick.buf);
        a = synth_tone(1760.0f, 0.22f, 0.24f, 13.0f); b = synth_tone(2637.0f, 0.20f, 0.18f, 15.0f);
        g_snd[40] = synth_layer(&a, &b); free(a.buf); free(b.buf);
        a = synth_kick(620.0f, 90.0f, 0.26f, 0.55f); b = synth_cymbal(0.45f, 0.30f);
        g_snd[41] = synth_layer(&a, &b); free(a.buf); free(b.buf);
    }

    /* 42-48: THE DUCK. The quack; him drawing breath for it (the same, small, and backwards); shell cracking; something new being
       cross about it; the yank; the smoke bomb; and a legendary katana leaving its chair */
    {
        g_snd[42] = synth_quack(1.5f, 214.0f, 128.0f, 0.62f, 1.0f, 0.55f);
        SoundBuf in = synth_quack(0.9f, 150.0f, 96.0f, 0.42f, 0.4f, 0.0f);
        for (int i = 0; i < in.len / 2; i++) for (int c = 0; c < 2; c++) { int16_t q = in.buf[i * 2 + c]; in.buf[i * 2 + c] = in.buf[(in.len - 1 - i) * 2 + c]; in.buf[(in.len - 1 - i) * 2 + c] = q; }
        g_snd[43] = in;
        SoundBuf a = synth_noise(0.05f, 0.7f, 26.0f), b = synth_tone(1180.0f, 0.07f, 0.35f, 24.0f);
        g_snd[44] = synth_layer(&a, &b); free(a.buf); free(b.buf);
        a = synth_quack(0.42f, 620.0f, 980.0f, 0.55f, 0.7f, 0.0f); b = synth_noise(0.20f, 0.20f, 12.0f);
        g_snd[45] = synth_layer(&a, &b); free(a.buf); free(b.buf);
        a = synth_kick(90.0f, 520.0f, 0.42f, 0.50f); b = synth_swish(0.45f, 0.62f);
        g_snd[46] = synth_layer(&a, &b); free(a.buf); free(b.buf);
        a = synth_kick(160.0f, 40.0f, 0.30f, 0.70f); b = synth_noise(0.95f, 0.42f, 4.5f);
        g_snd[47] = synth_layer(&a, &b); free(a.buf); free(b.buf);
        a = synth_tone(1318.5f, 1.8f, 0.24f, 2.6f); b = synth_tone(1975.5f, 1.7f, 0.18f, 3.0f); SoundBuf two = synth_layer(&a, &b), c = synth_tone(2637.0f, 1.5f, 0.14f, 3.6f);
        g_snd[48] = synth_layer(&two, &c); free(a.buf); free(b.buf); free(c.buf); free(two.buf);
        a = synth_swish(0.34f, 0.40f); b = synth_quack(0.12f, 520.0f, 300.0f, 0.34f, 0.3f, 0.0f);      /* 49: a small cough, with fire in it */
        g_snd[49] = synth_layer(&a, &b); free(a.buf); free(b.buf);
    }
    /* 50-54: a taxi. Two fingers in the mouth; a door; the till; the clock running out; and somebody getting out who will not pay */
    {
        g_snd[50] = synth_whistle(0.62f, 0.42f);
        SoundBuf a = synth_kick(170.0f, 46.0f, 0.16f, 0.80f), b = synth_noise(0.05f, 0.40f, 40.0f);
        g_snd[51] = synth_layer(&a, &b); free(a.buf); free(b.buf);
        a = synth_tone(2093.0f, 0.9f, 0.30f, 5.0f); b = synth_tone(3136.0f, 0.8f, 0.22f, 6.0f); SoundBuf two = synth_layer(&a, &b), c = synth_noise(0.05f, 0.5f, 30.0f);
        g_snd[52] = synth_layer(&two, &c); free(a.buf); free(b.buf); free(c.buf); free(two.buf);
        g_snd[53] = synth_tone(1480.0f, 0.06f, 0.30f, 34.0f);
        a = synth_quack(0.55f, 190.0f, 92.0f, 0.42f, 0.2f, 0.0f); b = synth_kick(150.0f, 46.0f, 0.15f, 0.70f);
        g_snd[54] = synth_layer(&a, &b); free(a.buf); free(b.buf);
    }

    /* 55-58: water. In, from high up; a small one; a stroke; a wave on the beach. 114: a stroke under water */
    {
        g_snd[55] = synth_plunge(1.30f, 0.045f, 1500.0f, 260.0f, 5, 0.040f, 0.30f);
        g_snd[56] = synth_plunge(0.80f, 0.040f, 1300.0f, 320.0f, 3, 0.030f, 0.17f);
        g_snd[57] = synth_plunge(0.75f, 0.190f, 900.0f, 380.0f, 1, 0.016f, 0.085f);
        g_snd[58] = synth_plunge(3.60f, 1.300f, 620.0f, 300.0f, 0, 0.0f, 0.11f);
        g_snd[114] = synth_plunge(1.00f, 0.300f, 330.0f, 190.0f, 4, 0.014f, 0.10f);
        /* 115-122: a skateboard. Its wheels on something hard, and on earth; its trucks along an edge; a foot; the tail on the ground; four wheels down; a shoe along the grip, and the board going round; steel on to an edge */
        g_snd[115] = synth_grain(0.30f, 140.0f, 1500.0f, 0.0f, 0, 0.16f, 0x51A7Eu); g_snd[116] = synth_grain(0.30f, 90.0f, 420.0f, 0.0f, 0, 0.14f, 0x0DD5u); g_snd[117] = synth_grain(0.26f, 1300.0f, 4200.0f, 0.9f, 2150.0f, 0.15f, 0x6417Du);
        { SoundBuf e = synth_kick(150.0f, 70.0f, 0.07f, 0.16f), f = synth_noise(0.10f, 0.10f, 32.0f); g_snd[118] = synth_layer(&e, &f); free(e.buf); free(f.buf); e = synth_kick(520.0f, 190.0f, 0.05f, 0.42f); f = synth_tone(1050.0f, 0.06f, 0.18f, 60.0f); g_snd[119] = synth_layer(&e, &f); free(e.buf); free(f.buf);
          e = synth_kick(260.0f, 82.0f, 0.10f, 0.40f); f = synth_noise(0.07f, 0.16f, 44.0f); g_snd[120] = synth_layer(&e, &f); free(e.buf); free(f.buf); g_snd[121] = synth_swish(0.26f, 0.22f); g_snd[122] = synth_servo(0.16f, 0, 0, 0, 0.9f, 1720.0f, 0.34f); }
        /* The Men's robot dogs: two barks, a yelp, a forefoot, a leap, the jaws, a hind foot, and one going to pieces */
        g_snd[59] = synth_bark(0.19f, 255.0f, 130.0f, 560.0f, 0.75f, 0.92f);
        g_snd[60] = synth_bark(0.24f, 190.0f, 92.0f, 430.0f, 0.90f, 0.95f);
        g_snd[61] = synth_bark(0.27f, 690.0f, 330.0f, 900.0f, 0.45f, 0.70f);
        g_snd[62] = synth_servo(0.10f, 210.0f, 330.0f, 0.10f, 0.75f, 1850.0f, 0.42f);
        g_snd[63] = synth_servo(0.42f, 160.0f, 760.0f, 0.55f, 0.20f, 900.0f, 0.62f);
        g_snd[64] = synth_servo(0.13f, 520.0f, 180.0f, 0.22f, 1.60f, 2450.0f, 0.80f);
        g_snd[65] = synth_servo(0.10f, 170.0f, 260.0f, 0.10f, 0.85f, 1420.0f, 0.42f);
        SoundBuf c = synth_servo(1.05f, 640.0f, 40.0f, 0.75f, 2.4f, 620.0f, 0.75f), d = synth_bark(0.5f, 420.0f, 60.0f, 520.0f, 0.95f, 0.55f);
        g_snd[66] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        /* cover: a back against a wall (a thud with cloth in it), off it again, over it, and hands and boots up a wall */
        c = synth_kick(120.0f, 48.0f, 0.15f, 0.85f); d = synth_noise(0.12f, 0.34f, 26.0f); g_snd[67] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        g_snd[68] = synth_swish(0.20f, 0.30f);
        c = synth_swish(0.34f, 0.50f); d = synth_kick(210.0f, 70.0f, 0.09f, 0.62f); g_snd[69] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_noise(0.26f, 0.30f, 9.0f); d = synth_kick(150.0f, 52.0f, 0.13f, 0.70f); g_snd[70] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        /* raptors: the call, an answer, a snarl, hurt, the leap, the teeth, claws on a street, and the end of one. They are robots: a cry through a speaker, and motors */
        g_snd[71] = synth_machine(synth_screech(0.62f, 620.0f, 1460.0f, 760.0f, 0.38f, 46.0f, 0.75f, 0.22f, 0.66f), 143.0f, 0.62f);
        g_snd[72] = synth_machine(synth_screech(0.26f, 900.0f, 1680.0f, 1250.0f, 0.55f, 62.0f, 0.70f, 0.14f, 0.50f), 190.0f, 0.62f);
        c = synth_machine(synth_screech(0.52f, 150.0f, 210.0f, 120.0f, 0.30f, 34.0f, 0.90f, 0.55f, 0.78f), 61.0f, 0.55f); d = synth_servo(0.50f, 210.0f, 95.0f, 0.34f, 0.0f, 300.0f, 0.46f); g_snd[73] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_machine(synth_screech(0.24f, 1350.0f, 1750.0f, 820.0f, 0.20f, 80.0f, 0.60f, 0.30f, 0.46f), 233.0f, 0.60f); d = synth_servo(0.12f, 480.0f, 160.0f, 0.12f, 1.30f, 1880.0f, 0.46f); g_snd[74] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_servo(0.32f, 260.0f, 940.0f, 0.42f, 0.7f, 900.0f, 0.42f); d = synth_machine(synth_screech(0.30f, 700.0f, 1900.0f, 1300.0f, 0.60f, 55.0f, 0.65f, 0.25f, 0.44f), 170.0f, 0.58f); g_snd[75] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_kick(190.0f, 60.0f, 0.10f, 0.76f); d = synth_servo(0.13f, 420.0f, 130.0f, 0.20f, 1.90f, 1650.0f, 0.66f); g_snd[76] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_servo(0.08f, 240.0f, 330.0f, 0.10f, 0.80f, 1980.0f, 0.34f); d = synth_kick(140.0f, 62.0f, 0.06f, 0.56f); g_snd[77] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_machine(synth_screech(1.05f, 1200.0f, 1320.0f, 160.0f, 0.12f, 38.0f, 0.80f, 0.40f, 0.52f), 97.0f, 0.70f); d = synth_servo(1.30f, 700.0f, 30.0f, 0.70f, 2.0f, 540.0f, 0.55f); g_snd[78] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        /* the bow: the string and the arrow going; the arrow in a wall */
        c = synth_tone(148.0f, 0.24f, 0.62f, 17.0f); d = synth_swish(0.22f, 0.34f); g_snd[79] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_kick(230.0f, 92.0f, 0.07f, 0.72f); d = synth_tone(410.0f, 0.13f, 0.20f, 30.0f); g_snd[80] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        /* The Men's radio, five ways of it; a grenade on the street, its pin, a round on their shield, the shield in pieces */
        g_snd[81] = synth_radio(11u, 3, 118.0f, 0.62f); g_snd[82] = synth_radio(29u, 4, 104.0f, 0.62f); g_snd[83] = synth_radio(53u, 2, 126.0f, 0.66f); g_snd[84] = synth_radio(71u, 5, 98.0f, 0.60f); g_snd[85] = synth_radio(97u, 3, 88.0f, 0.62f);
        c = synth_tone(1950.0f, 0.09f, 0.34f, 52.0f); d = synth_kick(420.0f, 150.0f, 0.05f, 0.55f); g_snd[86] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_tone(3200.0f, 0.10f, 0.26f, 40.0f); d = synth_noise(0.05f, 0.22f, 60.0f); g_snd[87] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_tone(1240.0f, 0.22f, 0.34f, 24.0f); d = synth_noise(0.05f, 0.46f, 70.0f); g_snd[88] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_tone(620.0f, 0.45f, 0.40f, 9.0f); d = synth_noise(0.50f, 0.62f, 8.0f); g_snd[89] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        /* The Men's helicopter: one blade; a missile for you (two notes, quick); the alarm */
        c = synth_kick(96.0f, 42.0f, 0.10f, 0.80f); d = synth_swish(0.11f, 0.30f); g_snd[90] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_tone(1180.0f, 0.26f, 0.22f, 7.0f); d = synth_tone(1570.0f, 0.26f, 0.18f, 9.0f); g_snd[91] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_whistle(1.6f, 0.30f); d = synth_servo(1.8f, 520.0f, 90.0f, 0.55f, 0.0f, 300.0f, 0.60f); g_snd[92] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        /* a tigershark: its voice, hurt, jaws, claws, a foot, the kick coming down, the end of one, and something under the water */
        c = synth_screech(0.85f, 74.0f, 118.0f, 58.0f, 0.30f, 23.0f, 0.92f, 0.70f, 0.80f); d = synth_kick(82.0f, 38.0f, 0.50f, 0.50f); g_snd[93] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        g_snd[94] = synth_screech(0.30f, 260.0f, 330.0f, 120.0f, 0.18f, 40.0f, 0.80f, 0.60f, 0.62f);
        c = synth_kick(260.0f, 70.0f, 0.09f, 0.95f); d = synth_tone(1450.0f, 0.05f, 0.30f, 70.0f); g_snd[95] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_swish(0.26f, 0.60f); d = synth_noise(0.10f, 0.34f, 34.0f); g_snd[96] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_kick(110.0f, 46.0f, 0.11f, 0.80f); d = synth_noise(0.05f, 0.16f, 50.0f); g_snd[97] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_kick(120.0f, 30.0f, 0.42f, 1.05f); d = synth_noise(0.40f, 0.60f, 10.0f); g_snd[98] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        g_snd[99] = synth_screech(1.30f, 210.0f, 240.0f, 48.0f, 0.10f, 26.0f, 0.85f, 0.65f, 0.72f);
        c = synth_kick(58.0f, 34.0f, 0.60f, 0.80f); d = synth_water(0.70f, 0.30f, 0.12f, 5, 1); g_snd[100] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        /* the robot barista: beans going through a grinder, the pump under a shot, steam, a cup set down, the filter locked, a chirp, servos, a round on enamel, milk */
        c = synth_servo(1.15f, 210.0f, 236.0f, 0.95f, 0.5f, 900.0f, 0.34f); d = synth_noise(1.15f, 0.30f, 0.6f); g_snd[101] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_servo(3.6f, 96.0f, 104.0f, 0.70f, 0.0f, 260.0f, 0.24f); d = synth_water(3.6f, 0.16f, 0.35f, 26, 0); g_snd[102] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_noise(1.6f, 0.34f, 0.5f); d = synth_screech(1.6f, 1900.0f, 2500.0f, 1500.0f, 0.4f, 90.0f, 0.1f, 0.95f, 0.10f); g_snd[103] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_tone(2850.0f, 0.16f, 0.22f, 34.0f); d = synth_tone(4270.0f, 0.10f, 0.12f, 46.0f); g_snd[104] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_kick(310.0f, 120.0f, 0.07f, 0.55f); d = synth_tone(980.0f, 0.12f, 0.20f, 40.0f); g_snd[105] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        c = synth_screech(0.17f, 740.0f, 1180.0f, 1480.0f, 0.5f, 0.0f, 0.0f, 0.05f, 0.24f); d = synth_tone(1480.0f, 0.24f, 0.14f, 14.0f); g_snd[106] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        g_snd[107] = synth_servo(0.46f, 260.0f, 410.0f, 0.60f, 0.0f, 700.0f, 0.22f);
        c = synth_tone(1650.0f, 0.18f, 0.36f, 26.0f); d = synth_noise(0.05f, 0.50f, 60.0f); g_snd[108] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        g_snd[109] = synth_water(1.5f, 0.22f, 0.20f, 16, 0);
        /* ships: the horn of a big one, a tug's, a schooner's bell, plates that groan */
        g_snd[110] = synth_horn(3.4f, 73.4f, 0.85f); g_snd[111] = synth_horn(1.1f, 207.0f, 0.55f);
        c = synth_tone(1244.0f, 1.6f, 0.30f, 3.2f); d = synth_tone(2790.0f, 0.9f, 0.16f, 6.0f); g_snd[112] = synth_layer(&c, &d); free(c.buf); free(d.buf);
        g_snd[113] = synth_screech(2.2f, 58.0f, 74.0f, 41.0f, 0.35f, 5.0f, 0.55f, 0.35f, 0.70f);
    }

    {
        const char *chain = getenv("SHANKPIT_SOUND_CHAIN");
        if (chain && *chain) {
            if (audio_set_master_chain(chain)) SDL_Log("[audio] NOCK master chain '%s' live", chain);
            else SDL_Log("[audio] NOCK master chain '%s' could not be loaded; playing dry", chain);
        }
    }

    /* the wind bed is silent until a host calls audio_set_wind -- a host that knows nothing about
       weather gets exactly the mix it had before (this is the only ambient voice in the engine) */
    g_wind = synth_wind_loop();
    g_wind_pos = 0;
    wind_dsp_init(&g_wind_dsp);

    /* the siren is silent until a host calls audio_set_siren -- a host with no sirens gets the mix it had */
    siren_dsp_init(&g_siren);
    for (int ev = 0; ev < AUDIO_ENGINE_VOICES; ev++) engine_dsp_init(&g_engines[ev], 0x9e3779b9u * (unsigned int)(ev + 1));
    tone_dsp_init(&g_tones);
    /* and the vendor's song is silent until a host reports a truck out selling */
    icecream_dsp_init(&g_icecream);
    /* the chime is silent too until a host reports a STOPPED truck -- a host with no vendors is unchanged */
    icecream_chime_dsp_init(&g_icecream_chime);
    memset(g_thunder, 0, sizeof(g_thunder));

    SDL_PauseAudioDevice(g_dev, 0); /* start playback */
    SDL_Log("[audio] initialized: %d Hz stereo, %d sound buffers", SAMPLE_RATE, MAX_SOUNDS);
}

void audio_shutdown(void) {
    if (g_dev) {
        SDL_CloseAudioDevice(g_dev);
        g_dev = 0;
    }
    if (g_mutex) {
        SDL_DestroyMutex(g_mutex);
        g_mutex = NULL;
    }
    for (int i = 0; i < g_clip_count; i++) { free(g_clips[i].buf); g_clips[i].buf = NULL; }
    for (int i = 0; i < MAX_CLIP_VARIANTS; i++) { free(g_variants[i].buf.buf); memset(&g_variants[i], 0, sizeof g_variants[i]); }
    g_clip_count = 0;
    for (int i = 0; i < MAX_SOUNDS; i++) {
        if (g_snd[i].buf) {
            free(g_snd[i].buf);
            g_snd[i].buf = NULL;
        }
    }
    free(g_wind.buf);
    g_wind.buf = NULL;
    g_wind.len = 0;
    memset(g_thunder, 0, sizeof(g_thunder));   /* a stale queue must not fire into a new device */
}

void audio_play_weapon(int weapon_idx,
                       float sx, float sy, float sz,
                       float lx, float ly, float lz,
                       float lyaw) {
    if (!g_dev || !g_mutex) return;
    /* weapon ids (protocol.h): 0-5 have their own sound; the launcher (6) is 31; the bow (7) 79; the hammer (8) swings like the katana */
    if (weapon_idx == 6) weapon_idx = 31;
    else if (weapon_idx == 7) weapon_idx = 79;
    else if (weapon_idx == 8) weapon_idx = 5;
    else if (weapon_idx < 0 || weapon_idx > 5) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(weapon_idx, lgain, rgain);
}

/* an arrow ends in a wall */
void audio_play_arrow(float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex) return;
    float lgain, rgain; spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(80, lgain * 0.8f, rgain * 0.8f);
}
/* the sword: 0 a swing, 1 a cut, 2 guarded, 3 parried, 4 a wall, 5 on the beat, 6 a guard breaks */
void audio_play_sword(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 6) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(35 + kind, lgain * gain, rgain * gain);
}

void audio_play_footstep(float sx, float sy, float sz,
                         float lx, float ly, float lz,
                         float lyaw, int step_index) {
    if (!g_dev || !g_mutex) return;
    int note = ((step_index % 5) + 5) % 5;  /* handle negatives */
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    /* Footsteps are quieter than weapons */
    play_sound(6 + note, lgain * 0.35f, rgain * 0.35f);
}

/* Shield sounds (cards #539-541): kind 0 = hit zap, 1 = break (snare + cymbal), 2 = pack pickup chime. */
void audio_play_shield(int kind, float sx, float sy, float sz,
                       float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex) return;
    static const int shield_snd[3] = {11, 12, 13};
    if (kind < 0 || kind > 2) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(shield_snd[kind], lgain, rgain);
}

/* The regen tick, pitched by the ramp step it belongs to: step 0 is the first tick (1 point),
 * step 9 the tenth and every later one (10 points apiece). Slots 20-29, not 14+: 14-19 already
 * belong to the magistrate's verdict and thunder. */
void audio_play_shield_regen(int step, float sx, float sy, float sz,
                             float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex) return;
    if (step < 0) step = 0;
    if (step > 9) step = 9;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(20 + step, lgain, rgain);
}

/* The civic boss's verdict: kind 0 = read (the telegraph), 1 = served. Same spatial_gains call as a
 * weapon shot, so panning and distance falloff are shared with every other sound rather than a
 * second, differently-wrong pan law living in the boss code. */
void audio_play_magistrate(int kind, float sx, float sy, float sz,
                           float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex) return;
    if (kind < 0 || kind > 1) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(14 + kind, lgain, rgain);
}

void audio_play_explosion(float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(30, lgain, rgain);
}

void audio_play_rig(int kind, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 2) return;
    float lgain, rgain, k = 0.4f;   /* there is a great deal of him: he carries two and a half times as far as a gun */
    spatial_gains(lx + (sx - lx) * k, ly + (sy - ly) * k, lz + (sz - lz) * k, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(32 + kind, lgain, rgain);
}

void audio_play_duck(int kind, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 7) return;
    float lgain, rgain, k = kind < 2 ? 0.35f : 0.8f;   /* "not raising its voice, which somehow carries anyway" */
    spatial_gains(lx + (sx - lx) * k, ly + (sy - ly) * k, lz + (sz - lz) * k, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(42 + kind, lgain, rgain);
}

void audio_play_water(int kind, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 4) return;
    float lgain, rgain;
    const float k = 2.2f;      /* a splash does not carry as a shot does: a street away you hardly hear it */
    spatial_gains(lx + (sx - lx) * k, ly + (sy - ly) * k, lz + (sz - lz) * k, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(kind == 4 ? 114 : 55 + kind, lgain, rgain);
}

void audio_play_hound(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 7) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(59 + kind, lgain * gain, rgain * gain);
}

void audio_play_ship(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 3) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(110 + kind, lgain * gain, rgain * gain);
}

void audio_play_barista(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 8) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(101 + kind, lgain * gain, rgain * gain);
}

void audio_play_cover(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 3) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(67 + kind, lgain * gain, rgain * gain);
}

void audio_play_skate(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 7) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(115 + kind, lgain * gain, rgain * gain);
}

void audio_play_raptor(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 7) return;
    float lgain, rgain, k = kind < 2 ? 0.55f : 1.0f;   /* a call is for the others, and they are a long way off */
    spatial_gains(lx + (sx - lx) * k, ly + (sy - ly) * k, lz + (sz - lz) * k, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(71 + kind, lgain * gain, rgain * gain);
}

void audio_play_shark(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 7) return;
    float lgain, rgain, k = kind == 0 || kind == 7 ? 0.6f : 1.0f;
    spatial_gains(lx + (sx - lx) * k, ly + (sy - ly) * k, lz + (sz - lz) * k, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(93 + kind, lgain * gain, rgain * gain);
}

void audio_play_radio(int what, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || what < 0) return;
    float lgain, rgain, k = 0.6f;
    spatial_gains(lx + (sx - lx) * k, ly + (sy - ly) * k, lz + (sz - lz) * k, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(81 + what % 5, lgain, rgain);
}
void audio_play_squad(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 3) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(86 + kind, lgain * gain, rgain * gain);
}

void audio_play_heli(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 2) return;
    float lgain, rgain, k = kind == 0 ? 0.42f : kind == 2 ? 0.6f : 1.0f;      /* you hear it long before you see it */
    spatial_gains(lx + (sx - lx) * k, ly + (sy - ly) * k, lz + (sz - lz) * k, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(90 + kind, lgain * gain, rgain * gain);
}

/* a taxi: 0 somebody whistles for you, 1 the door, 2 they paid, 3 the clock is running out, 4 they got out without */
void audio_play_taxi(int kind, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || kind < 0 || kind > 4) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    play_sound(50 + kind, lgain, rgain);
}

/* The wind bed. Called every frame with numbers PARENA's weather rules already resolved (gain 0..1,
 * brightness 0..1, pan -1..1); this function only stores smoothed targets, so it is safe to call from the
 * render loop while the audio thread is mixing. */
void audio_set_wind(float gain, float bright, float pan) {
    if (!g_dev || !g_mutex) return;
    SDL_LockMutex(g_mutex);
    wind_dsp_set(&g_wind_dsp, gain, bright, pan);
    SDL_UnlockMutex(g_mutex);
}

/* The ice-cream truck's song. Called every frame with numbers PARENA's icecream rules already resolved
 * (whether a vendor is out and its speed, then gain and pan at the listener); this only stores smoothed
 * targets, so it is safe from the render loop while the audio thread mixes. */
void audio_set_icecream(int playing, float gain, float pan, int jingle) {
    if (!g_dev || !g_mutex) return;
    SDL_LockMutex(g_mutex);
    icecream_dsp_set(&g_icecream, playing, gain, pan);
    /* the truck's own melody: two vendors in one district are two tunes, not one tune twice */
    icecream_dsp_set_jingle(&g_icecream, jingle);
    SDL_UnlockMutex(g_mutex);
}

/* The chime of a STOPPED vendor (the counterpart of audio_set_icecream, and never on at the same time: PARENA's
 * icecream-chime-trigger is icecream-trigger inverted). Targets only, same reason as everything else here. */
void audio_set_icecream_chime(int playing, float gain, float pan) {
    if (!g_dev || !g_mutex) return;
    SDL_LockMutex(g_mutex);
    icecream_chime_dsp_set(&g_icecream_chime, playing, gain, pan);
    SDL_UnlockMutex(g_mutex);
}

/* Thunder: see g_thunder at the top of this file for the queue's own policy. */
void audio_play_thunder(int delay_ms, float gain, float pan) {
    if (!g_dev || !g_mutex) return;
    if (delay_ms < 0) delay_ms = 0;
    if (delay_ms > 60000) delay_ms = 60000;
    int slot = -1;
    for (int i = 0; i < THUNDER_QUEUE; i++) {
        if (!g_thunder[i].waiting) { slot = i; break; }
    }
    if (slot < 0) {   /* all four already waiting: retire the oldest, keep the newest */
        for (int i = 1; i < THUNDER_QUEUE; i++) g_thunder[i - 1] = g_thunder[i];
        slot = THUNDER_QUEUE - 1;
    }
    g_thunder[slot].waiting = 1;
    g_thunder[slot].frames_left = (delay_ms * SAMPLE_RATE) / 1000;
    g_thunder[slot].gain = fclampf(gain, 0.0f, 1.0f);
    g_thunder[slot].pan = fclampf(pan, -1.0f, 1.0f);
    /* this bolt's own identity: a fresh seed, so the next one does not roll the same dice */
    g_thunder_seed = g_thunder_seed * 1664525u + 1013904223u;
    g_thunder[slot].variant = (int)((g_thunder_seed >> 16) % (unsigned int)THUNDER_VARIANTS);
}

/* Called from the audio callback with the lock held: count each waiting strike down by this buffer and start
 * the ones whose time is up. Sample-accurate by construction -- no clock to read, nothing to drift. */
static void thunder_service(int frames) {
    for (int i = 0; i < THUNDER_QUEUE; i++) {
        if (!g_thunder[i].waiting) continue;
        g_thunder[i].frames_left -= frames;
        if (g_thunder[i].frames_left > 0) continue;
        g_thunder[i].waiting = 0;
        float p = g_thunder[i].pan;
        start_voice(16 + g_thunder[i].variant, g_thunder[i].gain * (p > 0.0f ? 1.0f - p : 1.0f),
                        g_thunder[i].gain * (p < 0.0f ? 1.0f + p : 1.0f));
    }
}

/* The siren voice. kind is a SIREN_KIND_* (0 silences it, with the gain ramping down rather than cutting),
 * hz_milli the frequency PARENA's siren rules resolved for this frame, gain 0..1 and pan -1..1. Stores
 * targets only, so it is safe to call from a render loop while the audio thread is mixing. */
void audio_set_siren(int kind, int hz_milli, float gain, float pan) {
    if (!g_dev || !g_mutex) return;
    SDL_LockMutex(g_mutex);
    siren_dsp_set(&g_siren, kind, (hz_milli > 0) ? (float)hz_milli * 0.001f : -1.0f, gain, pan);
    SDL_UnlockMutex(g_mutex);
}

/* BEDROCK RACERS (engine_dsp.h): one engine voice per nearby car, targets only (smoothed in the mixer). The numbers
 * are PARENA's (rally_audio_rules.prn), resolved by the race client. */
void audio_set_engine(int voice, int hz_milli, float gain, float bright, float pan, float skid, int skid_hz, int limiter) {
    if (!g_dev || !g_mutex || voice < 0 || voice >= AUDIO_ENGINE_VOICES) return;
    SDL_LockMutex(g_mutex);
    engine_dsp_set(&g_engines[voice], (float)hz_milli * 0.001f, gain, bright, pan, skid, (float)skid_hz, limiter);
    SDL_UnlockMutex(g_mutex);
}
void audio_engine_pop(int voice, float gain) {
    if (!g_dev || !g_mutex || voice < 0 || voice >= AUDIO_ENGINE_VOICES) return;
    SDL_LockMutex(g_mutex);
    engine_dsp_pop(&g_engines[voice], gain);
    SDL_UnlockMutex(g_mutex);
}
void audio_play_tone(int hz, int ms, float gain) {
    if (!g_dev || !g_mutex) return;
    SDL_LockMutex(g_mutex);
    tone_dsp_push(&g_tones, (float)hz, ms, gain);
    SDL_UnlockMutex(g_mutex);
}

int audio_clip_load(const char *wav_path) {
    if (!wav_path || !g_dev || !g_mutex) return -1;
    for (int i = 0; i < g_clip_count; i++)
        if (strcmp(g_clip_path[i], wav_path) == 0) return g_clips[i].buf ? i : -1;
    if (g_clip_count >= MAX_CLIPS || strlen(wav_path) >= CLIP_PATH_LEN) return -1;
    int16_t *pcm = NULL;
    int frames = audio_wav_load_stereo16(wav_path, &pcm);
    int id = g_clip_count++;
    snprintf(g_clip_path[id], CLIP_PATH_LEN, "%s", wav_path);   /* remember failures too: no per-frame disk retry */
    g_clips[id].buf = frames > 0 ? pcm : NULL;
    g_clips[id].len = frames > 0 ? frames : 0;
    if (frames <= 0) SDL_Log("[audio] clip not loaded (missing or not 22050 Hz PCM16): %s", wav_path);
    return g_clips[id].buf ? id : -1;
}

void audio_clip_play(int clip_id, unsigned int seek_ms,
                     float sx, float sy, float sz,
                     float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || clip_id < 0 || clip_id >= g_clip_count || !g_clips[clip_id].buf) return;
    int start = audio_wav_seek_frame(seek_ms, g_clips[clip_id].len);
    if (start >= g_clips[clip_id].len) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    SDL_LockMutex(g_mutex);
    int slot = MAX_MIX;
    for (int i = MAX_MIX; i < NUM_VOICES; i++) if (!g_voices[i].active) { slot = i; break; }
    g_voices[slot].snd = &g_clips[clip_id];
    g_voices[slot].pos = start;
    g_voices[slot].lgain = lgain;
    g_voices[slot].rgain = rgain;
    g_voices[slot].active = 1;
    SDL_UnlockMutex(g_mutex);
}

/* MODE_TYLER speed slider: play a clip slowed or sped up. mode 0 = as recorded (same as audio_clip_play), 1 = time-
   stretched (keep pitch), 2 = resampled (pitch follows speed); speed in permille. seek_ms is measured in the clip's own
   (scene) time; it lands seek * 1000 / speed into the rendered copy. The copy is rendered here, on the host thread,
   once per (clip, speed, mode) and cached. */
static const SoundBuf *clip_variant(int clip_id, int speed, int mode) {
    for (int i = 0; i < MAX_CLIP_VARIANTS; i++)
        if (g_variants[i].buf.buf && g_variants[i].clip == clip_id && g_variants[i].speed == speed && g_variants[i].mode == mode) {
            g_variants[i].used = ++g_variant_tick;
            return &g_variants[i].buf;
        }
    int victim = -1;
    unsigned int oldest = 0xffffffffu;
    SDL_LockMutex(g_mutex);
    for (int i = 0; i < MAX_CLIP_VARIANTS; i++) {
        int busy = 0;
        for (int v = MAX_MIX; v < NUM_VOICES; v++) if (g_voices[v].active && g_voices[v].snd == &g_variants[i].buf) busy = 1;
        if (busy) continue;
        if (!g_variants[i].buf.buf) { victim = i; break; }
        if (g_variants[i].used < oldest) { oldest = g_variants[i].used; victim = i; }
    }
    SDL_UnlockMutex(g_mutex);
    if (victim < 0) return NULL;
    int16_t *out = NULL;
    int n = clip_stretch_render(g_clips[clip_id].buf, g_clips[clip_id].len, SAMPLE_RATE, speed, mode, &out);
    if (n <= 0 || !out) return NULL;
    free(g_variants[victim].buf.buf);
    g_variants[victim].clip = clip_id; g_variants[victim].speed = speed; g_variants[victim].mode = mode;
    g_variants[victim].used = ++g_variant_tick;
    g_variants[victim].buf.buf = out; g_variants[victim].buf.len = n;
    return &g_variants[victim].buf;
}

void audio_clip_play_ex(int clip_id, unsigned int seek_ms, int speed_permille, int mode,
                        float sx, float sy, float sz,
                        float lx, float ly, float lz, float lyaw) {
    if (!g_dev || !g_mutex || clip_id < 0 || clip_id >= g_clip_count || !g_clips[clip_id].buf) return;
    if (mode == 0 || speed_permille == 1000) { audio_clip_play(clip_id, seek_ms, sx, sy, sz, lx, ly, lz, lyaw); return; }
    const SoundBuf *snd = clip_variant(clip_id, speed_permille, mode);
    if (!snd) { audio_clip_play(clip_id, seek_ms, sx, sy, sz, lx, ly, lz, lyaw); return; }
    unsigned int played_ms = (unsigned int)on_tyler_seek_to_played_ms((int)seek_ms, speed_permille);
    int start = audio_wav_seek_frame(played_ms, snd->len);
    if (start >= snd->len) return;
    float lgain, rgain;
    spatial_gains(sx, sy, sz, lx, ly, lz, lyaw, &lgain, &rgain);
    SDL_LockMutex(g_mutex);
    int slot = MAX_MIX;
    for (int i = MAX_MIX; i < NUM_VOICES; i++) if (!g_voices[i].active) { slot = i; break; }
    g_voices[slot].snd = snd;
    g_voices[slot].pos = start;
    g_voices[slot].lgain = lgain;
    g_voices[slot].rgain = rgain;
    g_voices[slot].active = 1;
    SDL_UnlockMutex(g_mutex);
}

int audio_play_music_f32(const float *lr, int frames, int rate) {
    if (!g_mutex || !g_dev || !lr || frames < 2 || rate <= 0) return 0;
    SDL_LockMutex(g_mutex);
    if (frames > g_music_cap) {
        float *b = (float *)realloc(g_music, sizeof(float) * 2 * (size_t)frames);
        if (!b) { SDL_UnlockMutex(g_mutex); return 0; }
        g_music = b; g_music_cap = frames;
    }
    memcpy(g_music, lr, sizeof(float) * 2 * (size_t)frames);
    g_music_frames = frames;
    g_music_pos = 0.0;
    g_music_step = (double)rate / (double)SAMPLE_RATE;
    g_music_on = 1;
    SDL_UnlockMutex(g_mutex);
    return 1;
}

void audio_stop_music(void) {
    if (!g_mutex) return;
    SDL_LockMutex(g_mutex);
    g_music_on = 0;
    SDL_UnlockMutex(g_mutex);
}

int audio_music_playing(void) { return g_music_on; }

int audio_stream_queued(void) {
    if (!g_mutex || !g_dev) return -1;
    SDL_LockMutex(g_mutex);
    long queued = g_stream_w - (long)g_stream_pos;
    SDL_UnlockMutex(g_mutex);
    return queued < 0 ? 0 : (int)queued;
}

int audio_stream_push_f32(const float *lr, int frames, int rate) {
    if (!g_mutex || !g_dev || !lr || frames <= 0 || rate <= 0) return 0;
    SDL_LockMutex(g_mutex);
    if ((long)g_stream_pos >= g_stream_w) { g_stream_pos = (double)g_stream_w; }   /* ran dry: start from here */
    long queued = g_stream_w - (long)g_stream_pos;
    if (frames > STREAM_CAP - 2 - queued) frames = (int)(STREAM_CAP - 2 - queued);
    for (int k = 0; k < frames; k++) {
        int a = (int)((g_stream_w + k) % STREAM_CAP);
        g_stream[a * 2] = lr[k * 2];
        g_stream[a * 2 + 1] = lr[k * 2 + 1];
    }
    g_stream_w += frames;
    g_stream_step = (double)rate / (double)SAMPLE_RATE;
    SDL_UnlockMutex(g_mutex);
    return frames;
}

void audio_stream_stop(void) {
    if (!g_mutex) return;
    SDL_LockMutex(g_mutex);
    g_stream_pos = (double)g_stream_w;
    SDL_UnlockMutex(g_mutex);
}

void audio_clip_stop_all(void) {
    if (!g_mutex) return;
    SDL_LockMutex(g_mutex);
    for (int i = MAX_MIX; i < NUM_VOICES; i++) g_voices[i].active = 0;
    SDL_UnlockMutex(g_mutex);
}

int audio_set_master_chain(const char *name) {
    if (!g_mutex) return 0;
    if (!name) {
        SDL_LockMutex(g_mutex);
        g_chain_on = 0;
        SDL_UnlockMutex(g_mutex);
        return 1;
    }
    const char *base = getenv("SHANKPIT_SOUND_CHAIN_URL");
    AudioChain c;
    /* fetch outside the lock: it's a network call */
    if (!audio_chain_fetch(base && *base ? base : "https://okemily.com/api/v1/nock-sound-filters", name, SAMPLE_RATE, &c)) return 0;
    SDL_LockMutex(g_mutex);
    g_chain = c;
    g_chain_on = 1;
    SDL_UnlockMutex(g_mutex);
    return 1;
}
