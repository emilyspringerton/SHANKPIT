#ifndef ENGINE_DSP_H
#define ENGINE_DSP_H

/* engine_dsp.h -- BEDROCK RACERS' synthesised sounds: a car engine (with its tyres and exhaust pops) per voice, and a
 * queue of tones for the race beeps and the finish chime. Header-only with no SDL, no mutex and no clock, like
 * siren_dsp.h, so engine_dsp_test.c can render it offline and measure it (pitch, clipping, the queue's timing) on a
 * box with no audio device.
 *
 * What this is NOT: the rules. The pitch an engine sings at for an rpm, how bright it is, how loud a rival is at a
 * distance, when the tyres slide and what they sound like on dirt -- all PARENA (stdlib/shankpit/rally_audio_rules.prn).
 * This file turns those resolved numbers into samples.
 *
 * The engine: a four-cylinder's firing note (the fundamental the rules give), its half-order crank rumble, upper
 * harmonics scaled by brightness, and a little combustion noise gated to the firing phase. The limiter flag chops the
 * note at ~25 Hz (the ignition cut). The tyres: white noise through a resonant band-pass at the surface's frequency.
 * A pop: a decaying noise burst (an anti-lag crack on an upshift). */

#include <math.h>
#include <string.h>

#define ENGINE_DSP_RATE 22050
#define ENGINE_DSP_TONES 12

typedef struct {
    float hz, hz_target;
    float gain, gain_target;
    float bright, bright_target;
    float pan, pan_target;
    float skid, skid_target;
    float skid_hz;
    int limiter;
    double phase;
    double cut_phase;
    float bp_low, bp_band;        /* the tyre band-pass state */
    float pop;                    /* the burst's envelope */
    unsigned int rng;
} EngineDsp;

typedef struct { float hz; int frames; float gain; } EngineTone;

typedef struct {
    EngineTone q[ENGINE_DSP_TONES];
    int head, count;
    int pos;                      /* frames into the current tone */
    double phase;
} ToneDsp;

static inline void engine_dsp_init(EngineDsp *e, unsigned int seed) {
    memset(e, 0, sizeof *e);
    e->hz = e->hz_target = 32.0f;
    e->skid_hz = 600.0f;
    e->rng = seed ? seed : 1u;
}

static inline float engine_dsp_noise(EngineDsp *e) {
    e->rng = e->rng * 1664525u + 1013904223u;
    return (float)((e->rng >> 9) & 0x7fff) / 16383.5f - 1.0f;
}

static inline float engine_dsp_clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

/* targets only: called from a render loop while the audio thread mixes (audio.c locks around it) */
static inline void engine_dsp_set(EngineDsp *e, float hz, float gain, float bright, float pan, float skid, float skid_hz,
                                  int limiter) {
    if (hz > 5.0f) e->hz_target = hz;
    e->gain_target = engine_dsp_clamp01(gain);
    e->bright_target = engine_dsp_clamp01(bright);
    e->pan_target = pan < -1.0f ? -1.0f : (pan > 1.0f ? 1.0f : pan);
    e->skid_target = engine_dsp_clamp01(skid);
    if (skid_hz > 50.0f) e->skid_hz = skid_hz;
    e->limiter = limiter;
}
static inline void engine_dsp_pop(EngineDsp *e, float gain) { if (gain > e->pop) e->pop = engine_dsp_clamp01(gain); }

static inline void engine_dsp_step(EngineDsp *e, float *out_l, float *out_r) {
    float l = 0.0f, r = 0.0f;
    e->gain += (e->gain_target - e->gain) * 0.004f;
    e->hz += (e->hz_target - e->hz) * 0.012f;          /* revs glide: ~4 ms to follow a shift */
    e->bright += (e->bright_target - e->bright) * 0.004f;
    e->pan += (e->pan_target - e->pan) * 0.004f;
    e->skid += (e->skid_target - e->skid) * 0.006f;
    if (e->gain > 0.0005f || e->skid > 0.0005f || e->pop > 0.0005f) {
        const float pi2 = 6.2831853f;
        e->phase += (double)e->hz / (double)ENGINE_DSP_RATE;
        while (e->phase >= 2.0) e->phase -= 2.0;            /* two firing periods: the half-order rumble needs both */
        float p = (float)e->phase * pi2;
        float v = sinf(p) + 0.55f * sinf(p * 0.5f);
        v += e->bright * (0.6f * sinf(p * 2.0f) + 0.38f * sinf(p * 3.0f) + 0.22f * sinf(p * 4.0f) + 0.12f * sinf(p * 6.0f));
        float fire = fmodf((float)e->phase, 1.0f);
        v += engine_dsp_noise(e) * (fire < 0.18f ? 0.35f : 0.06f) * (0.4f + e->bright);
        v *= 0.30f;
        if (e->limiter) {                                   /* the ignition cut stutters the note */
            e->cut_phase += 25.0 / (double)ENGINE_DSP_RATE;
            if (e->cut_phase >= 1.0) e->cut_phase -= 1.0;
            if (e->cut_phase < 0.35) v *= 0.25f;
        }
        float eng = v * e->gain;
        /* tyres: band-passed noise (a Chamberlin state-variable filter at the surface's frequency) */
        float f = 2.0f * sinf(3.14159265f * e->skid_hz / (float)ENGINE_DSP_RATE);
        float n = engine_dsp_noise(e);
        float high = n - e->bp_low - 0.35f * e->bp_band;
        e->bp_band += f * high;
        e->bp_low += f * e->bp_band;
        float tyre = e->bp_band * 0.55f * e->skid;
        /* the pop: a noise crack, ~60 ms */
        float pop = 0.0f;
        if (e->pop > 0.0005f) { pop = engine_dsp_noise(e) * e->pop * 0.7f; e->pop *= 0.9975f; }
        float s = eng + tyre + pop;
        if (s > 0.95f) s = 0.95f;
        if (s < -0.95f) s = -0.95f;
        l = s * (e->pan > 0.0f ? 1.0f - e->pan : 1.0f);
        r = s * (e->pan < 0.0f ? 1.0f + e->pan : 1.0f);
    }
    if (out_l) *out_l = l;
    if (out_r) *out_r = r;
}

static inline void tone_dsp_init(ToneDsp *t) { memset(t, 0, sizeof *t); }

/* queue a tone; tones play one after another (a countdown pip, a chime's notes). Full queue: dropped. */
static inline void tone_dsp_push(ToneDsp *t, float hz, int ms, float gain) {
    if (t->count >= ENGINE_DSP_TONES || hz <= 0.0f || ms <= 0) return;
    EngineTone *n = &t->q[(t->head + t->count) % ENGINE_DSP_TONES];
    n->hz = hz;
    n->frames = ms * ENGINE_DSP_RATE / 1000;
    n->gain = engine_dsp_clamp01(gain);
    t->count++;
}

static inline void tone_dsp_step(ToneDsp *t, float *out_l, float *out_r) {
    float s = 0.0f;
    if (t->count > 0) {
        EngineTone *c = &t->q[t->head];
        t->phase += (double)c->hz / (double)ENGINE_DSP_RATE;
        while (t->phase >= 1.0) t->phase -= 1.0;
        float ph = (float)t->phase;
        float sq = ph < 0.5f ? 1.0f : -1.0f;                 /* a soft square: an arcade pip */
        float tri = 4.0f * fabsf(ph - 0.5f) - 1.0f;
        float env = 1.0f;
        int attack = ENGINE_DSP_RATE / 400, release = ENGINE_DSP_RATE / 40;
        if (t->pos < attack) env = (float)t->pos / (float)attack;
        if (c->frames - t->pos < release) env = (float)(c->frames - t->pos) / (float)release;
        s = (0.45f * sq + 0.55f * tri) * c->gain * env * 0.5f;
        if (++t->pos >= c->frames) { t->pos = 0; t->head = (t->head + 1) % ENGINE_DSP_TONES; t->count--; }
    }
    if (out_l) *out_l = s;
    if (out_r) *out_r = s;
}

#endif /* ENGINE_DSP_H */
