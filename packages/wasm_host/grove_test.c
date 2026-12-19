/* packages/wasm_host/grove_test.c -- `make test-grove`, the check for BIG_O DevQuest 22, quest bigo.490 "Grove".
 * The COMMITTED forest module (assets/levels/forest/forest_level.wasm, PARENA stdlib/big_o/forest/grove.prn) driven
 * headless through level_host.h:
 *
 *   entering the forest grows the grove and says so: REFLUX 3303 FOREST_TREES_GENERATED (a = 8 trees, b = the grove
 *     seed, c = depth tier 1), once, after FOREST_ENTERED;
 *   every tree stays inside its budget: 1-48 segments, 1-40 leaf clumps, inside the tree box, in 2048 bytes;
 *   same seed, same trees: a second load with the same level seed holds the same grove byte for byte;
 *   different seeds, different trees: another level seed grows another grove, and the 8 trees of one grove differ;
 *   deeper is older and stranger: moving the depth tier to 5 regrows (3303 again, c = 5) with deeper branching;
 *   the trees are drawn: the frame has trunk and leaf pixels where the flat pines used to be;
 *   the bridge refuses nothing.
 * GROVE_PPM=<path> also writes the rendered frame as a PPM, to look at. */
#include "level_host.h"
#include "../reflux/reflux_runtime.h"
#include "../simulation/level_manager_rules.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0, checks = 0;
#define CHECK(c, m) do { checks++; if (!(c)) { printf("FAIL: %s\n", m); failures++; } else printf("PASS: %s\n", m); } while (0)

#define FOREST_WASM "assets/levels/forest/forest_level.wasm"
#define G_BASE 135168u /* forest_level.prn fo-g-base */
#define G_DEPTH 5
#define GR_HDR 270336u /* grove.prn gr-hdr */
#define GR_TREE0 270400u
#define GR_TREES 8
#define GR_REC 2048u
#define GR_END (GR_TREE0 + GR_TREES * GR_REC)
#define GR_MAX_SEG 48
#define GR_MAX_LEAF 40

static level_host h;

static uint8_t *mem(void) {
    uint32_t size = 0;
    uint8_t *m = level_host_memory(&h, &size);
    return (m && size >= GR_END) ? m : NULL;
}
static int32_t rd(uint32_t addr) {
    int32_t v = -999;
    uint8_t *m = mem();
    if (m) memcpy(&v, m + addr, sizeof v);
    return v;
}
static void wr(uint32_t addr, int32_t v) {
    uint8_t *m = mem();
    if (m) memcpy(m + addr, &v, sizeof v);
}
static int32_t tw(int t, uint32_t off) { return rd(GR_TREE0 + GR_REC * (uint32_t)t + off); }

static int count_rows(int type) {
    int i, n = 0;
    for (i = 0; i < reflux_host_log_size(); i++) n += reflux_host_action_type_at(i) == type;
    return n;
}
static int index_of(int type) {
    int i;
    for (i = 0; i < reflux_host_log_size(); i++)
        if (reflux_host_action_type_at(i) == type) return i;
    return -1;
}
static int newest_is(int type, int a, int b, int c) {
    int i;
    for (i = reflux_host_log_size() - 1; i >= 0; i--)
        if (reflux_host_action_type_at(i) == type)
            return reflux_host_action_a_at(i) == a && reflux_host_action_b_at(i) == b && reflux_host_action_c_at(i) == c;
    return 0;
}

static void load(int seed) {
    level_desc d;
    reflux_host_reset();
    memset(&d, 0, sizeof d);
    d.name = "THE FOREST";
    d.module_path = FOREST_WASM;
    d.level_id = REFLUX_LEVEL_FOREST;
    d.accepts = reflux_action_is_forest;
    level_host_init(&h, &d, lm_st_loading(), seed);
    level_host_frame(&h, 16667);
    level_host_frame(&h, 16667);
}

/* every tree inside its budget and box; returns the total segment count, or -1 */
static int within_budget(int want_deepest) {
    int t, i, total = 0;
    for (t = 0; t < GR_TREES; t++) {
        int ns = tw(t, 4), nl = tw(t, 8), deepest = tw(t, 12), maxlvl = 0;
        if (ns < 1 || ns > GR_MAX_SEG || nl < 1 || nl > GR_MAX_LEAF || deepest != want_deepest) return -1;
        for (i = 0; i < ns; i++) {
            uint32_t p = 16u + 32u * (uint32_t)i;
            int x0 = tw(t, p), y0 = tw(t, p + 4), x1 = tw(t, p + 8), y1 = tw(t, p + 12), w = tw(t, p + 16),
                lvl = tw(t, p + 20);
            if (x0 < -1500 || x0 > 1500 || x1 < -1500 || x1 > 1500 || y0 < 0 || y0 > 2500 || y1 < 0 || y1 > 2500 ||
                w < 1 || lvl < 0 || lvl > deepest)
                return -1;
            if (lvl > maxlvl) maxlvl = lvl;
        }
        if (maxlvl < 2) return -1; /* it really branched */
        for (i = 0; i < nl; i++) {
            uint32_t q = 1552u + 12u * (uint32_t)i;
            if (tw(t, q + 8) < 1 || tw(t, q) < -1500 || tw(t, q) > 1500 || tw(t, q + 4) < 0 || tw(t, q + 4) > 2500)
                return -1;
        }
        total += ns;
    }
    return total;
}

int main(void) {
    static uint8_t grove_a[GR_END - GR_HDR], grove_b[GR_END - GR_HDR];
    int seed_a, i, j, total1, total5, distinct = 1, trunk_px = 0, leaf_px = 0, w = 0, hh = 0, dirty = 0;
    const uint8_t *fb;

    load(4242);
    CHECK(level_host_state(&h) == lm_st_fg() && mem() != NULL, "the committed forest module loads into the foreground");
    seed_a = rd(GR_HDR);
    CHECK(count_rows(REFLUX_ACTION_FOREST_TREES_GENERATED) == 1 &&
              newest_is(REFLUX_ACTION_FOREST_TREES_GENERATED, GR_TREES, seed_a, 1),
          "entering grows the grove: 3303 once (a = 8 trees, b = the grove seed, c = depth 1)");
    CHECK(index_of(REFLUX_ACTION_FOREST_ENTERED) >= 0 &&
              index_of(REFLUX_ACTION_FOREST_ENTERED) < index_of(REFLUX_ACTION_FOREST_TREES_GENERATED),
          "3303 follows FOREST_ENTERED");
    CHECK(rd(GR_HDR + 4) == 1 && rd(GR_HDR + 8) == GR_TREES && seed_a >= 0, "the grove header: depth 1, 8 trees");
    total1 = within_budget(3);
    printf("  depth 1: %d segments over 8 trees\n", total1);
    CHECK(total1 > 0, "every tree inside its budget (1-48 segments, 1-40 clumps, the box, 2048 bytes) and branching");
    for (i = 0; i < GR_TREES && distinct; i++)
        for (j = i + 1; j < GR_TREES; j++)
            if (memcmp(mem() + GR_TREE0 + GR_REC * (uint32_t)i + 4u, mem() + GR_TREE0 + GR_REC * (uint32_t)j + 4u,
                       GR_REC - 4u) == 0) {
                distinct = 0;
                break;
            }
    CHECK(distinct, "the 8 trees of one grove are all different");

    fb = level_host_fb(&h, &w, &hh, &dirty);
    for (i = 0; fb && i < w * hh; i++) {
        const uint8_t *p = fb + 4 * i;
        trunk_px += p[0] == 44 && p[1] == 32 && p[2] == 24;
        leaf_px += p[0] == 22 && p[1] == 52 && p[2] == 34;
    }
    printf("  frame: %d trunk pixels, %d leaf pixels\n", trunk_px, leaf_px);
    CHECK(trunk_px > 500 && leaf_px > 2000, "the grove is drawn: trunk and leaf pixels in the frame");
    if (getenv("GROVE_PPM") && fb) {
        FILE *f = fopen(getenv("GROVE_PPM"), "wb");
        if (f) {
            fprintf(f, "P6\n%d %d\n255\n", w, hh);
            for (i = 0; i < w * hh; i++) fwrite(fb + 4 * i, 1, 3, f);
            fclose(f);
        }
    }
    memcpy(grove_a, mem() + GR_HDR, sizeof grove_a);
    CHECK(level_host_rejected(&h) == 0, "the bridge refused nothing");

    wr(G_BASE + 4u * G_DEPTH, 5);
    level_host_frame(&h, 16667);
    total5 = within_budget(5);
    printf("  depth 5: %d segments over 8 trees\n", total5);
    CHECK(count_rows(REFLUX_ACTION_FOREST_TREES_GENERATED) == 2 &&
              newest_is(REFLUX_ACTION_FOREST_TREES_GENERATED, GR_TREES, rd(GR_HDR), 5) && rd(GR_HDR) != seed_a,
          "a new depth tier regrows the grove: 3303 again (c = 5) with another seed");
    CHECK(total5 > total1, "deeper is older: branching 5 levels deep, more segments than at the edge");
    level_host_shutdown(&h);

    load(4242);
    memcpy(grove_b, mem() + GR_HDR, sizeof grove_b);
    CHECK(memcmp(grove_a, grove_b, sizeof grove_a) == 0, "same seed, same trees: a second load is byte for byte the same");
    level_host_shutdown(&h);

    load(9001);
    memcpy(grove_b, mem() + GR_HDR, sizeof grove_b);
    CHECK(rd(GR_HDR) != seed_a && memcmp(grove_a + 64, grove_b + 64, sizeof grove_a - 64) != 0,
          "another level seed grows another grove");
    level_host_shutdown(&h);

    printf("%d checks, %d failures", checks, failures);
    if (failures == 0) printf(" -- quest bigo.490 can be claimed: bin/devquest check bigo.490.grove");
    printf("\n");
    return failures ? 1 : 0;
}
