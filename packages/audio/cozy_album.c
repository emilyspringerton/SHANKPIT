/* cozy_album.c -- COZYTOWN's seven pieces as WAV files (48 kHz, 16 bit, stereo), named as they are: bin/cozy_album DIR. `make cozy-album OUT=dir`. */
#include "cozy_music.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
static void le(FILE *f, unsigned v, int n) { while (n--) { fputc((int)(v & 255u), f); v >>= 8; } }
int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : "."; static float b[2048]; static short s[2048];
    for (int t = 1; t <= COZY_PIECES; t++) {
        char name[64], path[600]; int n = 0, up = 1; for (const char *c = cozy_music_title(t); *c && n < 60; c++) { name[n++] = (char)(up ? *c : tolower((unsigned char)*c)); if (*c == ' ') up = strncmp(c, " TO ", 4) && strncmp(c, " THE ", 5) && strncmp(c, " A ", 3) && strncmp(c, " BY ", 4); else up = 0; } name[n] = 0;
        snprintf(path, sizeof path, "%s/CozyTown %d - %s.wav", dir, t, name); FILE *f = fopen(path, "wb"); if (!f) { fprintf(stderr, "cannot write %s\n", path); return 1; }
        for (int i = 0; i < 44; i++) fputc(0, f);
        cozy_music_start(t, 48000); unsigned all = 0; int k, seed = 1; while ((k = cozy_music_render(b, 1024)) > 0) { for (int i = 0; i < k * 2; i++) { seed = (int)((unsigned)seed * 1664525u + 1013904223u); float v = b[i] * 1.33f * 32767.0f + (float)((seed >> 16) & 255) / 256.0f; s[i] = (short)(v > 32767 ? 32767 : v < -32768 ? -32768 : (int)(v < 0 ? v - 1 : v)); } fwrite(s, 4, (size_t)k, f); all += (unsigned)k; }
        rewind(f); fwrite("RIFF", 1, 4, f); le(f, 36 + all * 4, 4); fwrite("WAVEfmt ", 1, 8, f); le(f, 16, 4); le(f, 1, 2); le(f, 2, 2); le(f, 48000, 4); le(f, 192000, 4); le(f, 4, 2); le(f, 16, 2); fwrite("data", 1, 4, f); le(f, all * 4, 4); fclose(f); printf("%s\n", path);
    }
    return 0;
}
