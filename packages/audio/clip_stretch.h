/* clip_stretch.h -- render a spoken clip at another speed: time-stretched (same pitch) or resampled (like a slowed
 * record). Pure: no audio device, no globals, so it is tested offline (clip_stretch_test.c). Every number it uses is a
 * PARENA decision (tyler/clock-mod: frame, hops, search window, overlap weight, output length).
 * MODE_TYLER's speed slider and keep-pitch button (founder 2026-12-19). */
#ifndef SHANKPIT_CLIP_STRETCH_H
#define SHANKPIT_CLIP_STRETCH_H
#include <stdint.h>

/* src: stereo interleaved PCM16, len frames, at `rate` Hz. mode: 1 stretch (WSOLA), 2 resample.
 * Writes a malloc'd buffer to *out and returns its frame count (0 on failure; *out = NULL). */
int clip_stretch_render(const int16_t *src, int len, int rate, int speed_permille, int mode, int16_t **out);

#endif
