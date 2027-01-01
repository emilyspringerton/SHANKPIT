/* packages/wasm_host/wasm_aot_test.c -- make test-arcade-aot. Each cabinet's game twice over, interpreted and translated, the same hands on
 * both: after every second of play the whole memory of the two has to be the same, byte for byte, pictures and all. And what it costs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "wasm_aot.h"
#include "wasm_host.h"

static int g_bad = 0, g_total = 0;
#define CHECK(c, ...) do { g_total++; if (!(c)) { g_bad++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static int32_t zero(void *u, const int32_t *a) { (void)u; (void)a; return 0; }
static const wh_import IMP[8] = {{"env", "reflux_host_dispatch", "v(iiii)", zero, 0}, {"env", "reflux_host_total_dispatched", "i()", zero, 0}, {"env", "reflux_host_index_for_abs", "i(i)", zero, 0}, {"env", "reflux_host_oldest_abs", "i()", zero, 0},
                                 {"env", "reflux_host_action_type_at", "i(i)", zero, 0}, {"env", "reflux_host_action_a_at", "i(i)", zero, 0}, {"env", "reflux_host_action_b_at", "i(i)", zero, 0}, {"env", "reflux_host_action_c_at", "i(i)", zero, 0}};
static char g_msg[256];
static int call(wh_instance *i, const char *name, const char *sig, int a, int b, int c) {
    wh_func f; int32_t v[3], r = 0; v[0] = a; v[1] = b; v[2] = c;
    if (wh_lookup(i, name, sig, &f, g_msg, sizeof g_msg) != WH_OK) return -1;
    if (wh_call_i32(&f, v, f.nargs, &r, g_msg, sizeof g_msg) != WH_OK) { printf("%s: %s\n", name, g_msg); return -2; }
    return r;
}
/* a controller, somewhere else every second */
static void call7(wh_instance *i, int t) {
    wh_func f; int32_t v[7]; int k; for (k = 0; k < 7; k++) v[k] = k < 4 ? (t * (k + 3)) % 2001 - 1000 : k == 6 ? (t / 60) % 2 : (t / 120) % 2 * 1000;
    if (wh_lookup(i, "level_pad", "v(iiiiiii)", &f, g_msg, sizeof g_msg) != WH_OK || wh_call_i32(&f, v, 7, NULL, g_msg, sizeof g_msg) != WH_OK) CHECK(0, "level_pad: %s", g_msg);
}
static double ms(clock_t t) { return 1000.0 * (double)(clock() - t) / CLOCKS_PER_SEC; }
typedef struct { int at, key; } Press;
/* the keys that get each of them from its title into the thick of it, and then whatever a small generator says */
static void play(const char *name, const char *path, const Press *p, int seconds) {
    FILE *f = fopen(path, "rb"); long n; uint8_t *b; wh_instance *i[2] = {0, 0}; int k, t, held[4] = {0, 0, 0, 0}; unsigned rnd = 12345u; double cost[2] = {0, 0}, sound[2] = {0, 0}; int loud = 0; uint32_t sz[2]; long frames = 0, differs = -1;
    static const int KEYS[10] = {87, 65, 68, 32, 49, 50, 51, 16, 70, 83};
    CHECK(f != NULL, "%s: no %s", name, path); if (!f) return;
    fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); b = (uint8_t *)malloc((size_t)n); if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); CHECK(0, "%s: unreadable", name); return; } fclose(f);
    CHECK(wh_instantiate(b, (size_t)n, IMP, 8, 0, &i[0], g_msg, sizeof g_msg) == WH_OK && !wh_is_translated(i[0]), "%s interpreted: %s", name, g_msg);
    wh_aot_games();
    CHECK(wh_instantiate(b, (size_t)n, IMP, 8, 0, &i[1], g_msg, sizeof g_msg) == WH_OK && wh_is_translated(i[1]), "%s: the translation is not of this module (make arcade-aot): %s", name, g_msg);
    free(b); if (!i[0] || !i[1]) { wh_destroy(i[0]); wh_destroy(i[1]); return; }
    for (k = 0; k < 2; k++) { call(i[k], "level_seed", "v(i)", 77, 0, 0); CHECK(call(i[k], "level_enter", "i()", 0, 0, 0) == 0, "%s: level_enter", name); }
    for (t = 0; t < seconds * 60 && differs < 0; t++) {
        int key = 0, down = 0, dx = 0, dy = 0, fire = -1; const Press *q;
        for (q = p; q->key; q++) { if (q->at == t) { key = q->key; down = 1; } if (q->at + 3 == t) key = q->key; }
        if (!key && t > 240 && t % 7 == 0) { int slot = (int)((rnd >> 8) & 3u); rnd = rnd * 1103515245u + 12345u; if (held[slot]) { key = held[slot]; held[slot] = 0; } else { held[slot] = key = KEYS[(rnd >> 16) % 10u]; down = 1; } }
        if (t > 240) { rnd = rnd * 1103515245u + 12345u; dx = (int)((rnd >> 16) % 21u) - 10; dy = (int)((rnd >> 21) % 7u) - 3; if (t % 31 == 0) fire = (t / 31) & 1; }
        for (k = 0; k < 2; k++) {
            clock_t from;
            if (key) call(i[k], "level_key", "v(ii)", key, down, 0);
            if (dx || dy) call(i[k], "level_mouse", "v(ii)", dx, dy, 0);
            if (fire >= 0) call(i[k], "level_button", "v(ii)", 0, fire, 0);
            from = clock(); CHECK(call(i[k], "level_tick", "v()", 0, 0, 0) >= 0, "%s: a tick", name);
            if (t % 2 == 0) { CHECK(call(i[k], "level_render", "v()", 0, 0, 0) >= 0, "%s: a picture", name); if (!k) frames++; }
            cost[k] += ms(from);
            from = clock(); { int at = call(i[k], "level_audio", "i(i)", 352, 0, 0), j; const int16_t *pcm; CHECK(at > 0, "%s: its sound", name); if (at <= 0) break; pcm = (const int16_t *)(const void *)(wh_memory(i[k], &sz[k]) + at); for (j = 0; !k && j < 704; j++) if (abs(pcm[j]) > loud) loud = abs(pcm[j]); } sound[k] += ms(from);
            if (t % 60 == 0) call7(i[k], t);
        }
        if (t % 60 == 59) { const uint8_t *x = wh_memory(i[0], &sz[0]), *y = wh_memory(i[1], &sz[1]); if (sz[0] != sz[1] || memcmp(x, y, sz[0]) != 0) { for (differs = 0; x[differs] == y[differs]; differs++) { } printf("%s differs at %#lx in second %d\n", name, differs, t / 60); } }
    }
    CHECK(differs < 0, "%s: what is translated is not what is interpreted", name);
    printf("%-16s %2d s the same byte for byte; a picture and its two ticks: interpreted %5.1f ms, translated %4.1f ms\n", name, seconds, cost[0] / (double)frames, cost[1] / (double)frames);
    printf("%-16s a second of its sound: interpreted %5.1f ms, translated %4.1f ms; the loudest of it %d of 32767\n", "", sound[0] / seconds, sound[1] / seconds, loud);
    CHECK(loud > 800 && loud < 32001, "%s: it is heard, and inside the ceiling", name);
    wh_destroy(i[0]); wh_destroy(i[1]);
}
int main(int argc, char **argv) {      /* one game to a run: the interpreted one has to come before anything is registered */
    static const Press P[4][8] = {{{30, 13}, {90, 13}, {150, 13}, {200, 13}, {230, 13}, {0, 0}}, {{30, 13}, {0, 0}}, {{30, 13}, {0, 0}}, {{30, 13}, {60, 49}, {0, 0}}};
    static const char *const N[4] = {"BRAWLPIT", "SHANKPIT 460", "BEDROCK RACERS", "SHANKPIT GF"}, *const F[4] = {"brawlpit/brawlpit", "shankpit460/shankpit460", "bedrockracers/bedrockracers", "gf_arcade/gf_arcade"};
    int k = argc > 1 ? atoi(argv[1]) : 0; char path[128];
    if (k < 0 || k > 3) return 2;
    snprintf(path, sizeof path, "assets/levels/%s_level.wasm", F[k]); play(N[k], path, P[k], argc > 2 ? atoi(argv[2]) : 20);
    if (g_bad) printf("%d of %d failed\n", g_bad, g_total);
    return g_bad ? 1 : 0;
}
