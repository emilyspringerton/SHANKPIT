// gpol.c — see gpol.h.
#include "gpol.h"

#include <stdio.h>
#include <string.h>

#include "gquad_rules.h"
#include "sha256.h"

#define GPOL_HEADER 128

int gpol_floats(int eyes, int a, int b, int out) { return gbp_net_floats(eyes, a, b, out); }

static uint32_t u32(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void put(unsigned char *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (unsigned char)(v >> (8 * i)); }

int gpol_load(const char *path, GPolNet *n) {
    memset(n, 0, sizeof *n);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    unsigned char h[GPOL_HEADER], sum[32];
    int ok = fread(h, 1, sizeof h, f) == sizeof h && !memcmp(h, "GPOL", 4) && u32(h + 4) == 2;
    if (ok) {
        n->eyes = (int)u32(h + 8); n->a = (int)u32(h + 12); n->b = (int)u32(h + 16); n->out = (int)u32(h + 20);
        memcpy(n->robot_hash, h + 32, 32); memcpy(n->reward_id, h + 64, 32); memcpy(n->weights_hash, h + 96, 32);
        ok = n->eyes > 0 && n->a > 0 && n->b > 0 && n->out > 0 && n->eyes <= GPOL_MAX_LAYER && n->a <= GPOL_MAX_LAYER &&
             n->b <= GPOL_MAX_LAYER && n->out <= GPOL_MAX_LAYER && gpol_floats(n->eyes, n->a, n->b, n->out) <= GPOL_MAX_FLOATS;
    }
    if (ok) {
        size_t want = (size_t)gpol_floats(n->eyes, n->a, n->b, n->out);
        ok = fread(n->weights, 4, want, f) == want && fgetc(f) == EOF; // little-endian hosts, like gband.c
        if (ok) { sha256((const uint8_t *)n->weights, want * 4, sum); ok = !memcmp(sum, n->weights_hash, 32); }
    }
    fclose(f);
    if (!ok) memset(n, 0, sizeof *n);
    return ok;
}

int gpol_save(const char *path, GPolNet *n) {
    size_t want = (size_t)gpol_floats(n->eyes, n->a, n->b, n->out);
    unsigned char h[GPOL_HEADER] = {0};
    sha256((const uint8_t *)n->weights, want * 4, n->weights_hash);
    memcpy(h, "GPOL", 4);
    put(h + 4, 2); put(h + 8, (uint32_t)n->eyes); put(h + 12, (uint32_t)n->a); put(h + 16, (uint32_t)n->b); put(h + 20, (uint32_t)n->out);
    memcpy(h + 32, n->robot_hash, 32); memcpy(h + 64, n->reward_id, 32); memcpy(h + 96, n->weights_hash, 32);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(h, 1, sizeof h, f) == sizeof h && fwrite(n->weights, 4, want, f) == want;
    return fclose(f) == 0 && ok;
}

void gpol_run(const GPolNet *n, float *x, float *out) {
    Bytes p, b;
    p.data = (void *)n->weights; p.len = 4 * gpol_floats(n->eyes, n->a, n->b, n->out);
    b.data = (void *)x; b.len = 4 * (n->eyes + n->a + n->b + n->out);
    int at = gbp_run_(p, b, n->eyes, n->a, n->b, n->out);
    if (at >= 0) memcpy(out, x + at, (size_t)n->out * 4);
}
