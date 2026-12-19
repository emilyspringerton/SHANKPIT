/* engine_dsp_test.c -- BEDROCK RACERS' engine/tyre/tone voices, measured offline (no audio device): make test-engine-dsp
 * Pitch from the PARENA rule's firing frequency (autocorrelation), the limiter's chop, the tyre noise, the pan law, a
 * hard ceiling on every sample, and the tone queue's timing. */
#include <stdio.h>
#include <math.h>
#include "engine_dsp.h"

int rally_audio_fire_hz_milli(int rpm);
int rally_audio_bright_pm(int throttle_pm, int rpm);
int rally_audio_engine_gain_pm(int own, int dist, int throttle_pm);
int rally_audio_skid_gain_pm(int slip, int kmh);
int rally_audio_skid_hz(int surface);

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)
#define N (ENGINE_DSP_RATE)
static float L[N], R[N];

static void render(EngineDsp *e, int frames) { for (int i = 0; i < frames; i++) engine_dsp_step(e, &L[i], &R[i]); }

/* energy at one frequency over the last half second (Goertzel) */
static double tone_energy(const float *x, float hz) {
    double w = 2.0 * 3.14159265358979 * hz / ENGINE_DSP_RATE, c = 2.0 * cos(w), s1 = 0, s2 = 0;
    for (int i = N / 2; i < N; i++) { double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    return s1 * s1 + s2 * s2 - c * s1 * s2;
}
static float rms(const float *x, int a, int b) { double s = 0; for (int i = a; i < b; i++) s += x[i] * x[i]; return (float)sqrt(s / (b - a)); }
static float peak(void) { float p = 0; for (int i = 0; i < N; i++) { if (fabsf(L[i]) > p) p = fabsf(L[i]); if (fabsf(R[i]) > p) p = fabsf(R[i]); } return p; }

int main(void) {
    /* 6000 rpm: a 200 Hz firing note; the half-order rumble makes the waveform repeat at 100 Hz */
    EngineDsp e; engine_dsp_init(&e, 7);
    int hzm = rally_audio_fire_hz_milli(6000);
    CHECK(hzm == 200000);
    engine_dsp_set(&e, hzm * 0.001f, rally_audio_engine_gain_pm(1, 0, 1000) * 0.001f,
                   rally_audio_bright_pm(1000, 6000) * 0.001f, 0.0f, 0.0f, 600.0f, 0);
    render(&e, N);
    double e200 = tone_energy(L, 200.0f), e250 = tone_energy(L, 250.0f), e100 = tone_energy(L, 100.0f);
    printf("6000 rpm: energy at 200 Hz %.0f vs 250 Hz %.0f, crank rumble 100 Hz %.0f; rms %.3f, peak %.3f\n",
           e200, e250, e100, rms(L, N / 2, N), peak());
    CHECK(e200 > 20.0 * e250);       /* the firing note is where the rule put it */
    CHECK(e100 > 20.0 * e250);       /* and the half-order rumble under it */
    CHECK(peak() <= 0.95f);
    CHECK(rms(L, N / 2, N) > 0.05f);

    /* revs rise -> the note rises */
    engine_dsp_set(&e, rally_audio_fire_hz_milli(3000) * 0.001f, 0.6f, 0.4f, 0.0f, 0.0f, 600.0f, 0);
    render(&e, N);
    double f100 = tone_energy(L, 100.0f), f200 = tone_energy(L, 200.0f), f125 = tone_energy(L, 125.0f);
    printf("3000 rpm: energy at 100 Hz %.0f, 125 Hz %.0f\n", f100, f125);
    CHECK(f100 > 20.0 * f125);       /* the note moved down an octave with the revs */
    (void)f200;

    /* the limiter chops the note: the loudness swings */
    engine_dsp_set(&e, rally_audio_fire_hz_milli(7600) * 0.001f, 0.6f, 0.9f, 0.0f, 0.0f, 600.0f, 1);
    render(&e, N);
    float lo = 1e9, hi = 0;
    for (int w = N / 2; w + 200 < N; w += 200) { float r = rms(L, w, w + 200); if (r < lo) lo = r; if (r > hi) hi = r; }
    printf("limiter: window rms %.3f .. %.3f\n", lo, hi);
    CHECK(hi > lo * 2.0f);

    /* tyres: silent engine, sliding on gravel -> noise, panned hard left -> nothing on the right */
    EngineDsp t; engine_dsp_init(&t, 3);
    int sk = rally_audio_skid_gain_pm(255, 80);
    CHECK(rally_audio_skid_gain_pm(30, 80) == 0 && rally_audio_skid_gain_pm(255, 4) == 0 && sk > 800);
    engine_dsp_set(&t, 40.0f, 0.0f, 0.0f, -1.0f, sk * 0.001f, (float)rally_audio_skid_hz(2), 0);
    render(&t, N);
    printf("gravel slide: rms L %.3f R %.4f\n", rms(L, N / 2, N), rms(R, N / 2, N));
    CHECK(rms(L, N / 2, N) > 0.02f);
    CHECK(rms(R, N / 2, N) < 0.002f);
    CHECK(peak() <= 0.95f);

    /* a rival across the track is quieter, out of earshot silent */
    CHECK(rally_audio_engine_gain_pm(0, 100, 1000) < rally_audio_engine_gain_pm(0, 20, 1000));
    CHECK(rally_audio_engine_gain_pm(0, 400, 1000) == 0);

    /* the tone queue: three 200 ms pips and a 650 ms GO play back to back, then silence */
    ToneDsp q; tone_dsp_init(&q);
    tone_dsp_push(&q, 523, 200, 0.8f); tone_dsp_push(&q, 523, 200, 0.8f); tone_dsp_push(&q, 523, 200, 0.8f);
    tone_dsp_push(&q, 1047, 650, 0.8f);
    int frames = 0, last_sound = 0;
    for (int i = 0; i < ENGINE_DSP_RATE * 2; i++) {
        float l, r; tone_dsp_step(&q, &l, &r);
        if (fabsf(l) > 1e-4f) last_sound = i;
        frames++;
    }
    float total_ms = last_sound * 1000.0f / ENGINE_DSP_RATE;
    printf("tones: last sound at %.0f ms (want ~1250)\n", total_ms);
    CHECK(total_ms > 1200.0f && total_ms < 1260.0f);
    CHECK(q.count == 0);

    if (g_fail) { printf("engine_dsp_test: %d FAILED\n", g_fail); return 1; }
    printf("engine_dsp_test OK\n");
    return 0;
}
