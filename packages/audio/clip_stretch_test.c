/* clip_stretch_test.c -- make test-tyler-deck. A 220 Hz tone, slowed: stretched keeps 220 Hz and gets longer;
 * resampled gets longer AND deeper. Pitch is read by counting zero crossings. Plus the PARENA clock decisions. */
#include "clip_stretch.h"
#include "../simulation/tyler_clock_mod.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int fails = 0;
#define CHECK(c, ...) do { if (c) printf("ok:   " __VA_ARGS__); else { printf("FAIL: " __VA_ARGS__); fails++; } printf("\n"); } while (0)

static double pitch_hz(const int16_t *b, int n, int rate) {
    int z = 0, from = n / 10, to = n - n / 10;       /* skip the edges */
    for (int i = from + 1; i < to; i++) if ((b[(i - 1) * 2] < 0) != (b[i * 2] < 0)) z++;
    return (double)z / 2.0 / ((double)(to - from) / rate);
}

int main(void) {
    const int rate = 22050, len = rate;              /* one second */
    int16_t *src = malloc(sizeof(int16_t) * 2 * len);
    for (int i = 0; i < len; i++) { int16_t v = (int16_t)(12000 * sin(2 * 3.14159265358979 * 220.0 * i / rate)); src[i * 2] = v; src[i * 2 + 1] = v; }
    double p0 = pitch_hz(src, len, rate);
    CHECK(fabs(p0 - 220) < 3, "source tone reads %.1f Hz", p0);

    int16_t *st = NULL, *rs = NULL;
    int ns = clip_stretch_render(src, len, rate, 700, 1, &st);
    int nr = clip_stretch_render(src, len, rate, 700, 2, &rs);
    CHECK(ns == len * 1000 / 700, "stretch at 0.70x is %d frames (expect %d)", ns, len * 1000 / 700);
    CHECK(nr == len * 1000 / 700, "resample at 0.70x is %d frames", nr);
    double ps = pitch_hz(st, ns, rate), pr = pitch_hz(rs, nr, rate);
    CHECK(fabs(ps - 220) < 12, "stretch keeps the pitch: %.1f Hz", ps);
    CHECK(fabs(pr - 154) < 6, "resample drops the pitch like a record: %.1f Hz (expect ~154)", pr);
    long peak = 0; for (int i = 0; i < ns * 2; i++) { long a = labs(st[i]); if (a > peak) peak = a; }
    CHECK(peak > 9000 && peak < 16000, "stretch keeps the level (peak %ld)", peak);
    free(st); free(rs);

    CHECK(on_tyler_speed_clamp(100) == 500 && on_tyler_speed_clamp(9000) == 1500, "speed clamps to 0.5x..1.5x");
    CHECK(on_tyler_speed_nudge(1000, -1) == 950 && on_tyler_speed_nudge(500, -1) == 500, "slower steps by 5%% and stops at 0.5x");
    CHECK(on_tyler_clock_advance_micro(16, 800, 0) == 12800, "16 ms at 0.80x is 12.8 scene ms");
    CHECK(on_tyler_clock_advance_micro(16, 800, 1) == 0, "paused: the scene clock stands still");
    CHECK(on_tyler_play_rate(1000, 1) == 0 && on_tyler_play_rate(800, 1) == 1 && on_tyler_play_rate(800, 0) == 2,
          "1.0x plays as recorded; slower stretches with keep-pitch on, resamples with it off");
    CHECK(on_tyler_deck_button_at(500, 60) == TYLER_DECK_FORWARD, "the deck's middle-right button is forward");
    CHECK(on_tyler_deck_button_at(100, 60) == 0 && on_tyler_deck_button_at(500, 500) == 0, "taps off the deck pass through");
    CHECK(on_tyler_seek_to_played_ms(1000, 500) == 2000, "a 1 s seek lands 2 s into a half-speed buffer");
    if (fails) { printf("%d check(s) failed\n", fails); return 1; }
    printf("all tyler deck checks pass\n");
    return 0;
}
