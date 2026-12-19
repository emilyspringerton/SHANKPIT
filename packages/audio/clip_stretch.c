/* clip_stretch.c -- see clip_stretch.h. WSOLA: each output hop takes a frame from the source near where the speed says
 * it should be, nudged inside a small window to the spot whose waveform best continues what is already written, and
 * overlap-adds it with a triangular weight. Speech stays at its own pitch, just slower. Resample: read the source at
 * `speed` frames per output frame with linear interpolation -- slower and deeper, like a record. */
#include "clip_stretch.h"
#include "../simulation/tyler_clock_mod.h"
#include <stdlib.h>
#include <string.h>

static int16_t sat16(long v) { return (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v)); }

static int render_resample(const int16_t *src, int len, int speed, int16_t **out) {
    int n = on_tyler_stretch_out_frames(len, speed);
    if (n <= 0) return 0;
    int16_t *o = (int16_t *)malloc(sizeof(int16_t) * 2 * (size_t)n);
    if (!o) return 0;
    for (int i = 0; i < n; i++) {
        long num = (long)i * speed;                 /* source position in milli-frames */
        int a = (int)(num / 1000), f = (int)(num % 1000);
        int b = a + 1 < len ? a + 1 : len - 1;
        if (a >= len) a = len - 1;
        for (int c = 0; c < 2; c++)
            o[i * 2 + c] = sat16(((long)src[a * 2 + c] * (1000 - f) + (long)src[b * 2 + c] * f) / 1000);
    }
    *out = o;
    return n;
}

/* sum of products between the tail already written (out_pos .. +overlap) and a candidate source frame start */
static long similarity(const int32_t *acc, int out_pos, const int16_t *src, int cand, int overlap) {
    long s = 0;
    for (int i = 0; i < overlap; i += 2) {           /* every other frame: plenty for speech, half the work */
        int a = (out_pos + i) * 2, b = (cand + i) * 2;
        s += (long)(acc[a] + acc[a + 1]) / 2 * ((src[b] + src[b + 1]) / 2) / 1024;
    }
    return s;
}

static int render_stretch(const int16_t *src, int len, int rate, int speed, int16_t **out) {
    int frame = on_tyler_stretch_frame(rate);
    int hs = on_tyler_stretch_synth_hop(frame);
    int ha = on_tyler_stretch_analysis_hop(hs, speed);
    int search = on_tyler_stretch_search(rate);
    int n = on_tyler_stretch_out_frames(len, speed);
    if (frame < 4 || hs < 2 || ha < 1 || n <= 0 || len < frame + 2 * search) return render_resample(src, len, speed, out);
    int32_t *acc = (int32_t *)calloc((size_t)(n + frame) * 2, sizeof(int32_t));
    int16_t *o = (int16_t *)malloc(sizeof(int16_t) * 2 * (size_t)n);
    if (!acc || !o) { free(acc); free(o); return 0; }
    int out_pos = 0, prev = 0;
    for (int k = 0; out_pos < n; k++) {
        int expect = k * ha, best = expect;
        if (expect + frame >= len) expect = len - frame - 1;
        if (k > 0) {                                  /* continue the waveform: search near the expected spot */
            long best_s = -0x7fffffffL;
            int lo = expect - search < 0 ? 0 : expect - search;
            int hi = expect + search > len - frame - 1 ? len - frame - 1 : expect + search;
            for (int c = lo; c <= hi; c += 2) {
                long s = similarity(acc, out_pos, src, c, hs);
                if (s > best_s) { best_s = s; best = c; }
            }
        } else best = 0;
        if (best < 0) best = 0;
        if (best + frame > len) best = len - frame;
        for (int i = 0; i < frame && out_pos + i < n + frame; i++) {
            int wgt = on_tyler_ola_weight(i, frame);
            if (k == 0 && i < hs) wgt = 1000;         /* the very first half-frame has nothing to fade in against */
            for (int c = 0; c < 2; c++) acc[(out_pos + i) * 2 + c] += src[(best + i) * 2 + c] * wgt / 1000;
        }
        prev = best;
        out_pos += hs;
    }
    (void)prev;
    for (int i = 0; i < n * 2; i++) o[i] = sat16(acc[i]);
    free(acc);
    *out = o;
    return n;
}

int clip_stretch_render(const int16_t *src, int len, int rate, int speed_permille, int mode, int16_t **out) {
    if (!out) return 0;
    *out = NULL;
    if (!src || len <= 1 || rate <= 0) return 0;
    int speed = on_tyler_speed_clamp(speed_permille);
    if (mode == 1) return render_stretch(src, len, rate, speed, out);
    return render_resample(src, len, speed, out);
}
