/* packages/wasm_host/forest_level_test.c -- `make test-forest-level`, the check for quest bigo.200 "Into the Woods".
 * BIG_O's forest level (PARENA stdlib/big_o/forest, built by build_level_wasm.sh into the COMMITTED
 * assets/levels/forest/forest_level.wasm) driven through level_host.h exactly as the lobby's level shell drives it
 * when the lab's FOREST GATE opens it:
 *   boot: LOADING -> one frame -> FG, LEVEL_LOADED (2, api 1, generation 1) then LEVEL_SHOWN (2);
 *   entry: the first step dispatches FOREST_ENTERED (3300: depth 1, entry 1), exactly once, and the bridge refuses
 *     nothing (the module dispatches only its own 3300-3319 family);
 *   it draws: a 960x540 frame with a dusk sky over dark ground, not a blank buffer;
 *   it walks: 'd' / 'a' (SDL keycodes, mapped to DOM by the level manager) move the walker 3 px a step;
 *   Shift+M puts it behind the world (HIDDEN), Shift+X closes it (CLOSED, reason 0), Shift+M from nothing loads a
 *     fresh instance (generation 2) that announces its entry again. */
#include "level_host.h"
#include "../reflux/reflux_runtime.h"
#include "../simulation/level_manager_rules.h"

#include <stdio.h>
#include <string.h>

static int failures = 0, checks = 0;
#define CHECK(c, m) do { checks++; if (!(c)) { printf("FAIL: %s\n", m); failures++; } else printf("PASS: %s\n", m); } while (0)

#define FOREST_WASM "assets/levels/forest/forest_level.wasm"
#define G_BASE 135168u /* forest_level.prn fo-g-base */
#define G_ENTRIES 3
#define G_DEPTH 5
#define G_PX 6
#define G_FACING 9

static int32_t gw(level_host *h, int k) {
    uint32_t size = 0;
    uint8_t *m = level_host_memory(h, &size);
    int32_t v = -999;
    if (m && G_BASE + 4u * (uint32_t)k + 4u <= size) memcpy(&v, m + G_BASE + 4u * (uint32_t)k, sizeof v);
    return v;
}

static int count_rows(int type) {
    int i, n = 0;
    for (i = 0; i < reflux_host_log_size(); i++) n += reflux_host_action_type_at(i) == type;
    return n;
}

/* the newest row of `type`, and whether its payload is (a, b, c) */
static int newest_is(int type, int a, int b, int c) {
    int i;
    for (i = reflux_host_log_size() - 1; i >= 0; i--)
        if (reflux_host_action_type_at(i) == type)
            return reflux_host_action_a_at(i) == a && reflux_host_action_b_at(i) == b && reflux_host_action_c_at(i) == c;
    return 0;
}

static uint32_t px(const uint8_t *fb, int w, int x, int y) {
    uint32_t v;
    memcpy(&v, fb + 4 * ((size_t)y * (size_t)w + (size_t)x), sizeof v);
    return v;
}

static void frames(level_host *h, int n) {
    int i;
    for (i = 0; i < n; i++) level_host_frame(h, 16667);
}

int main(void) {
    level_host h;
    level_desc d;
    const uint8_t *fb;
    int w = 0, hh = 0, dirty = 0, x0;

    reflux_host_reset();
    memset(&d, 0, sizeof d);
    d.name = "THE FOREST";
    d.module_path = FOREST_WASM;
    d.level_id = REFLUX_LEVEL_FOREST;
    d.accepts = reflux_action_is_forest;

    CHECK(reflux_action_is_forest(REFLUX_ACTION_FOREST_ENTERED) && !reflux_action_is_forest(1100) &&
              !reflux_action_is_forest(REFLUX_ACTION_ZOMBIE_DNA_HARVESTED) && !reflux_action_is_forest(1000),
          "the forest family is 3300-3319: not BRAWLPIT's, not the lifecycle's, not the host-only loot rows");

    /* boot, as the FOREST GATE does it: straight into LOADING */
    level_host_init(&h, &d, lm_st_loading(), 4242);
    level_host_frame(&h, 16667);
    CHECK(level_host_state(&h) == lm_st_fg(), "the committed forest module loads into the foreground");
    CHECK(count_rows(REFLUX_ACTION_LEVEL_LOADED) == 1 && newest_is(REFLUX_ACTION_LEVEL_LOADED, REFLUX_LEVEL_FOREST, 1, 1),
          "LEVEL_LOADED (forest, api 1, generation 1)");
    CHECK(count_rows(REFLUX_ACTION_LEVEL_SHOWN) == 1, "LEVEL_SHOWN once");

    frames(&h, 2);
    CHECK(count_rows(REFLUX_ACTION_FOREST_ENTERED) == 1 && newest_is(REFLUX_ACTION_FOREST_ENTERED, 1, 1, 0),
          "entering dispatches FOREST_ENTERED (3300: depth 1, entry 1)");
    CHECK(level_host_rejected(&h) == 0, "the bridge refused nothing: the module stays inside its family");
    CHECK(gw(&h, G_DEPTH) == 1 && gw(&h, G_ENTRIES) == 1, "the level's own state: depth 1, first entry");

    fb = level_host_fb(&h, &w, &hh, &dirty);
    CHECK(fb && w == 960 && hh == 540, "a 960x540 framebuffer");
    if (fb && w == 960 && hh == 540) {
        uint32_t sky = px(fb, w, 5, 5), ground = px(fb, w, 5, 530);
        int distinct = 0, y;
        for (y = 0; y < 540; y += 27) distinct += px(fb, w, 480, y) != px(fb, w, 480, 0);
        CHECK(sky != ground && (sky >> 24) == 0xffu && (ground >> 24) == 0xffu, "opaque sky and ground, not one colour");
        CHECK((ground & 0xffu) < 0x30u && ((ground >> 8) & 0xffu) < 0x50u, "the ground is dark forest floor");
        CHECK(distinct >= 10, "the centre column is a picture (sky bands, trees, walker), not a blank buffer");
    }

    /* walking: 'd' right, 'a' left, 3 px a step */
    x0 = gw(&h, G_PX);
    level_host_key(&h, 'd', 1);
    frames(&h, 10);
    level_host_key(&h, 'd', 0);
    CHECK(gw(&h, G_PX) == x0 + 30 && gw(&h, G_FACING) == 1, "holding D walks right 3 px a step");
    level_host_key(&h, 'a', 1);
    frames(&h, 4);
    level_host_key(&h, 'a', 0);
    frames(&h, 2);
    CHECK(gw(&h, G_PX) == x0 + 18 && gw(&h, G_FACING) == -1, "A walks back, and the key-up stops it");
    CHECK(count_rows(REFLUX_ACTION_FOREST_ENTERED) == 1, "walking around does not announce the entry again");

    /* Shift+M back to the lab, Shift+X out, Shift+M in again */
    CHECK(level_host_chord(&h, 'm', 1, 0, 0, 0, 0, 0, 0) && level_host_state(&h) == lm_st_bg() &&
              newest_is(REFLUX_ACTION_LEVEL_HIDDEN, REFLUX_LEVEL_FOREST, 0, 0),
          "Shift+M: the lab in front, the forest suspended (LEVEL_HIDDEN)");
    CHECK(level_host_chord(&h, 'x', 1, 0, 0, 0, 0, 0, 0) && level_host_state(&h) == lm_st_none() &&
              newest_is(REFLUX_ACTION_LEVEL_CLOSED, REFLUX_LEVEL_FOREST, 0, 0),
          "Shift+X: the forest is closed (LEVEL_CLOSED, reason 0)");
    CHECK(level_host_chord(&h, 'm', 1, 0, 0, 0, 0, 0, 0), "Shift+M from nothing starts a load");
    frames(&h, 3);
    CHECK(level_host_state(&h) == lm_st_fg() && newest_is(REFLUX_ACTION_LEVEL_LOADED, REFLUX_LEVEL_FOREST, 1, 2),
          "a fresh instance loads (generation 2)");
    CHECK(count_rows(REFLUX_ACTION_FOREST_ENTERED) == 2 && newest_is(REFLUX_ACTION_FOREST_ENTERED, 1, 1, 0),
          "and announces its entry again");
    CHECK(level_host_rejected(&h) == 0, "still nothing refused");

    level_host_shutdown(&h);
    printf("\n%d checks, %d failures%s\n", checks, failures,
           failures ? "" : " -- quest bigo.200 can be claimed: bin/devquest check bigo.200.into-the-woods");
    return failures ? 1 : 0;
}
