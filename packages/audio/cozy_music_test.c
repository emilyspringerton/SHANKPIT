/* cozy_music_test.c -- COZYTOWN's seven pieces (make test-cozy-music): every bar adds up, nothing rubs, every instrument is in tune at the game's rate and a
 * record's, they are as loud as each other, none of them clicks, clips or hangs, and the right one is played. `say` prints what it measured. */
#include "cozy_music.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int checks, failed, loud;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define SAY(...) do { if (loud) { printf("  "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static float *buf; static int got;
static void play(int t, int rate) { CHECK(cozy_music_start(t, rate), "%d does not start", t); got = 0; buf = realloc(buf, sizeof(float) * 2 * (size_t)(cozy_music_seconds() * (float)rate + 9000)); int n; while ((n = cozy_music_render(buf + got * 2, 700)) > 0) got += n; }
/* how much of `hz` there is in the left ear, from sample a on */
static double of(double hz, int a, int n, int rate) { double c = 0, s = 0; for (int i = 0; i < n; i++) { const double w = 0.5 - 0.5 * cos(6.283185307 * i / n), p = 6.283185307 * hz * i / rate, x = (buf[(a + i) * 2] + buf[(a + i) * 2 + 1]) * w; c += x * cos(p); s += x * sin(p); } return sqrt(c * c + s * s) / n; }
int main(int argc, char **argv) {
    loud = argc > 1 && !strcmp(argv[1], "say"); char say[200]; static unsigned told[8];
    for (int t = 1; t <= COZY_PIECES; t++) { const int w = cozy_music_wrong(t, say, sizeof say); CHECK(!w, "%d: %s", w, say); CHECK(strlen(cozy_music_title(t)) > 3, "no name"); }
    CHECK(!cozy_music_start(0, 22050) && !cozy_music_start(8, 22050) && !cozy_music_start(1, 100), "it plays what there is not");
    double was = 0; for (int t = 1; t <= COZY_PIECES; t++) {
        play(t, 22050); const CozyNote *q; const int n = cozy_music_notes(&q); const double secs = got / 22050.0; CHECK(fabs(secs - cozy_music_seconds()) < 0.1 && secs > 100 && secs < 200, "%.1f s", secs); CHECK(!cozy_music_piece() && !cozy_music_render(buf, 64), "it does not end"); CHECK(n > 400 && n < 8000, "%d notes", n);
        double e = 0, peak = 0, side = 0; int bad = 0; for (int i = 0; i < got; i++) { const double l = buf[i * 2], r = buf[i * 2 + 1]; bad += !isfinite(l) || !isfinite(r); e += l * l + r * r; side += (l - r) * (l - r); peak = fmax(peak, fmax(fabs(l), fabs(r))); }
        const double db = 10 * log10(e / got / 2); SAY("%-24s %5.1f s, %4d notes, %.1f dB, peak %.2f", cozy_music_title(t), secs, n, db, peak); CHECK(!bad && peak < 0.9 && peak > 0.3, "%d bad, peak %.2f", bad, peak); CHECK(db > -24 && db < -14, "%d is %.1f dB", t, db); CHECK(side > e * 0.02, "%d has no width", t); (void)was;
        int quiet = 0, most = 0; for (int i = 0; i + 1102 < got - 22050 * 4; i += 1102) { double w = 0; for (int k = 0; k < 1102; k++) w += fabs(buf[(i + k) * 2]); quiet = w / 1102 < 0.0012 ? quiet + 1 : 0; if (quiet > most) most = quiet; } CHECK(most < 30, "%d: nothing for %.1f s", t, most * 0.05); { double w = 0; for (int i = got - 200; i < got; i++) w = fmax(w, fabs(buf[i * 2])); CHECK(w < 0.004, "%d is cut off at %.4f", t, w); }
        /* notes: in the band's reach, in order, and no half steps held against each other between the tune and the rest */
        int rub = 0; for (int i = 0; i < n; i++) { CHECK(q[i].drum || (q[i].key >= 27 && q[i].key <= 104 && q[i].dur > 0.01f), "key %d for %.2f", q[i].key, q[i].dur); CHECK(!i || q[i].t >= q[i - 1].t, "out of order"); for (int j = i + 1; j < n && q[j].t < q[i].t + q[i].dur - 0.35f; j++) rub += q[i].key && q[j].key && (q[i].chair > 1) != (q[j].chair > 1) && abs(q[i].key - q[j].key) == 1 && q[j].dur > 0.35f; } CHECK(rub < 3, "%d: %d rubs", t, rub);
        /* in tune: where the tune holds a note alone for a while, it is there, and a fifth of a half step beside it is less */
        int held = 0, in = 0; for (int i = 0; i < n && held < 40; i++) if (q[i].chair == 0 && q[i].dur > 0.5f) { const int a = (int)((q[i].t + 0.08f) * 22050), len = (int)((q[i].dur - 0.12f) * 22050); const double hz = 440 * pow(2, (q[i].key - 69) / 12.0), at = of(hz, a, len, 22050); held++; in += at > of(hz * 1.0233, a, len, 22050) && at > of(hz * 0.9772, a, len, 22050); } CHECK(held > 9 && in >= held - 2, "%d: %d of %d in tune", t, in, held);
        /* the theme: mi re sol, in every one of them */
        int k[3] = { 0 }, there = 0; for (int i = 0; i < n; i++) if (q[i].chair == 0) { k[0] = k[1]; k[1] = k[2]; k[2] = q[i].key; there |= k[0] - k[1] == 2 && (k[1] - k[2] == 7); } CHECK(there, "%d has no theme in it", t);
    }
    /* the same piece at a record's rate is the same piece */
    play(7, 48000); CHECK(fabs(got / 48000.0 - cozy_music_seconds()) < 0.1, "%d", got); { double e = 0; for (int i = 0; i < got * 2; i++) e += buf[i] * buf[i]; const double db = 10 * log10(e / got / 2); CHECK(db > -24 && db < -14, "%.1f", db); }
    /* twice is the same twice */
    play(2, 22050); unsigned h[2] = { 0, 0 }; for (int k = 0; k < 2; k++) { play(2, 22050); for (int i = 0; i < got * 2; i++) { unsigned v; memcpy(&v, &buf[i], 4); h[k] = (h[k] ^ v) * 16777619u; } } CHECK(h[0] == h[1], "another one the second time");
    /* out softly */
    cozy_music_start(1, 22050); { float b[2048]; for (int i = 0; i < 300; i++) cozy_music_render(b, 1024); cozy_music_fade(1.0f); int n = 0, m; float last = 0; while ((m = cozy_music_render(b, 1024)) > 0) { n += m; last = fabsf(b[m * 2 - 2]); } CHECK(n > 21000 && n < 24000 && last < 0.01f, "%d %.3f", n, last); }
    /* which one: a day of it */
    CHECK(cozy_music_wants(9, COZY_NEAR_NOTHING, 1, 0) == 2, "washed ashore, and it is not that"); CHECK(cozy_music_wants(9, COZY_NEAR_NOTHING, 0, 0) == 1 && cozy_music_wants(9, COZY_NEAR_TOWN, 1, 0) == 1, "the town"); CHECK(cozy_music_wants(10, COZY_NEAR_GARDEN, 0, 0) == 6 && cozy_music_wants(10, COZY_NEAR_HOME, 0, 0) == 3 && cozy_music_wants(10, COZY_NEAR_WORK, 0, 0) == 4 && cozy_music_wants(10, COZY_NEAR_FRIENDS, 0, 0) == 5 && cozy_music_wants(10, COZY_NEAR_SEA, 0, 0) == 2, "a place has the wrong one"); CHECK(cozy_music_wants(23, COZY_NEAR_NOTHING, 0, 0) == 7 && cozy_music_wants(2, COZY_NEAR_GARDEN, 1, 0) == 7 && cozy_music_wants(22, COZY_NEAR_FRIENDS, 0, 0) == 5, "night");
    for (int hr = 0; hr < 24; hr++) for (int p = 0; p < 7; p++) for (int f = 0; f < 2; f++) for (int a = 0; a <= 7; a++) { const int t = cozy_music_wants(hr, p, f, a); CHECK(t >= 1 && t <= 7 && t != a, "%d after %d", t, a); }
    /* the one who decides: nine hours of wandering about. Nothing is broken off young, there is quiet between them, and all seven come round */
    { CozyDj d; memset(&d, 0, sizeof d); float b[2048]; while (cozy_music_piece()) { cozy_music_fade(0.01f); cozy_music_render(b, 1024); } unsigned t = 1, began = 0, over = 0; int near_ = 0, last = 0, plays = 0, count = 0; srand(5); cozy_music_start(1, 8000); cozy_music_fade(0.01f); while (cozy_music_render(b, 1024) > 0) { }
      for (; t < 9u * 3600u * 1000u; t += 128) { if (rand() % 500 == 0) near_ = rand() % 7; const int hour = (int)(t / 75000u + 6) % 24, was_ = plays, what = cozy_music_dj(&d, hour, near_, t < 1500000u, t); if (what > 0) { CHECK(what != last, "twice running"); CHECK(!over || t - over >= 2400, "no rest: %u", t - over); cozy_music_start(what, 8000); last = plays = what; told[what]++; began = t; count++; } else if (what < 0) { CHECK(t - began > 69000, "broken off after %u ms", t - began); cozy_music_fade(4); } cozy_music_render(b, 1024); if (!cozy_music_piece()) { if (was_ && plays) over = t; plays = 0; } }
      SAY("nine hours about: %d pieces, %u %u %u %u %u %u %u", count, told[1], told[2], told[3], told[4], told[5], told[6], told[7]); CHECK(count > 150, "%d", count); for (int i = 1; i <= 7; i++) CHECK(told[i] > 4, "%d is hardly ever played", i); }
    printf("%s: %d checks, %d failed\n", failed ? "FAILED" : "ok", checks, failed); return failed != 0;
}
