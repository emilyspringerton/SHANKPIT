/* packages/wasm_host/brawlpit_fighters_test.c -- `make test-brawlpit-fighters`, half of the check for quest bigo.400
 * "Add a Fighter" (the other half is PARENA's tests/brawlpit_fighters_test.mjs, which drives every move slot of the
 * web build side by side; `make check-brawlpit-fighters` runs both).
 *
 * This half is about what SHIPS: the COMMITTED assets/levels/brawlpit/brawlpit_level.wasm, driven through level_host.h
 * the way the lobby's arcade cabinet drives it, keys and all.
 *   roster: the first steps dispatch BP_CHARACTER_ADDED (1102) once per fighter whose move set AND animation set
 *     differ from every other fighter's; at least one does (the shipping blocker: two different move sets), every
 *     announced fighter is a distinct id inside the roster, and LAMPWING (10) differs in all 6 slots.
 *   behaviour: pick LAMPWING on the real fighter-select screen (walking Left past the first fighter wraps), start
 *     a match, press special: a lantern (projectile style 13) is set down and no shotgun is raised. The same keys with
 *     the default fighter raise the QUACK SHOTGUN and set down no lantern. Same keys, different move. */
#include "level_host.h"
#include "../reflux/reflux_runtime.h"
#include "../simulation/level_manager_rules.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0, checks = 0;
#define CHECK(c, m) do { checks++; if (!(c)) { printf("FAIL: %s\n", m); failures++; } else printf("PASS: %s\n", m); } while (0)

#define BRAWLPIT_WASM "assets/levels/brawlpit/brawlpit_level.wasm"
#define SPRITES_PNG "assets/levels/brawlpit/sprites.png"
#define DUCK_PNG "assets/levels/brawlpit/duck.png"
/* PARENA stdlib/brawlpit/bp_mem.prn + bp_fields.prn (the fixed-address records) */
#define G_BASE 135168u
#define G_PHASE 8
#define G_SEL_P1 19
#define G_COUNTDOWN 52
#define PL_BASE 139264u
#define PL_STRIDE 512u
#define P_CHAR 4u
#define P_GROUND 32u
#define P_SHOTGUN 284u
#define TN_BASE 143360u
#define TN_STRIDE 32u
#define T_STYLE 28u
#define STYLE_LANTERN 13
#define LAMPWING 10
#define SDLK_LEFT_ (0x40000000 + 80)

static uint32_t rd(level_host *h, uint32_t addr) {
    uint32_t size = 0, v = 0xffffffffu;
    uint8_t *m = level_host_memory(h, &size);
    if (m && addr + 4u <= size) memcpy(&v, m + addr, sizeof v);
    return v;
}
static int32_t gw(level_host *h, int k) { return (int32_t)rd(h, G_BASE + 4u * (uint32_t)k); }

static void frames(level_host *h, int n) {
    int i;
    for (i = 0; i < n; i++) level_host_frame(h, 16667);
}
static void press(level_host *h, int sym) {
    level_host_key(h, sym, 1);
    frames(h, 1);
    level_host_key(h, sym, 0);
    frames(h, 1);
}

static level_desc brawlpit_desc(void) {
    level_desc d;
    memset(&d, 0, sizeof d);
    d.name = "BRAWLPIT";
    d.module_path = BRAWLPIT_WASM;
    d.level_id = REFLUX_LEVEL_BRAWLPIT;
    d.accepts = reflux_action_is_brawlpit;
    d.n_assets = 2;
    d.assets[0].png_path = SPRITES_PNG;
    d.assets[0].tile_w = 128;
    d.assets[0].tile_h = 128;
    d.assets[0].stride = 65536;
    d.assets[1].png_path = DUCK_PNG;
    return d;
}

static int lanterns(level_host *h) {
    int i, n = 0;
    for (i = 0; i < 16; i++)
        n += rd(h, TN_BASE + (uint32_t)i * TN_STRIDE) != 0 && (int32_t)rd(h, TN_BASE + (uint32_t)i * TN_STRIDE + T_STYLE) == STYLE_LANTERN;
    return n;
}

/* boot BRAWLPIT, walk the fighter select to `want` with Left (it opens on whatever fighter it remembers), start a VS
 * CPU match, wait out the countdown and the landing, then press special (K). Reports P1's fighter, the lanterns down
 * and the shotgun timer. */
#define ROSTER 11
static int special_with(int want, int *char_out, int *lanterns_out, int *shotgun_out) {
    level_host h;
    level_desc d = brawlpit_desc();
    int i;
    reflux_host_reset();
    level_host_init(&h, &d, lm_st_loading(), 4242);
    frames(&h, 2);
    if (level_host_state(&h) != lm_st_fg()) { printf("  %s\n", level_host_message(&h)); level_host_shutdown(&h); return 0; }
    press(&h, '1');
    {
        int lefts = ((gw(&h, G_SEL_P1) - want) % ROSTER + ROSTER) % ROSTER;
        for (i = 0; i < lefts; i++) press(&h, SDLK_LEFT_);
    }
    press(&h, 13);
    press(&h, 13);
    for (i = 0; i < 400 && (gw(&h, G_PHASE) != 2 || gw(&h, G_COUNTDOWN) > 0); i++) frames(&h, 1);
    for (i = 0; i < 300 && rd(&h, PL_BASE + P_GROUND) == 0; i++) frames(&h, 1);
    frames(&h, 10);
    if (getenv("BPF_DEBUG"))
        printf("  [debug] sel %d phase %d countdown %d char %u ground %u\n", gw(&h, G_SEL_P1), gw(&h, G_PHASE),
               gw(&h, G_COUNTDOWN), rd(&h, PL_BASE + P_CHAR), rd(&h, PL_BASE + P_GROUND));
    press(&h, 'k');
    *char_out = (int)rd(&h, PL_BASE + P_CHAR);
    *lanterns_out = lanterns(&h);
    *shotgun_out = (int)rd(&h, PL_BASE + P_SHOTGUN);
    level_host_shutdown(&h);
    return 1;
}

int main(void) {
    level_host h;
    level_desc d = brawlpit_desc();
    int i, n = 0, roster = 0, lamp_b = -1, distinct = 1, inside = 1;
    int seen[64];

    reflux_host_reset();
    level_host_init(&h, &d, lm_st_loading(), 4242);
    frames(&h, 3);
    CHECK(level_host_state(&h) == lm_st_fg(), "the committed BRAWLPIT module loads into the foreground");
    for (i = 0; i < reflux_host_log_size(); i++) {
        int k;
        if (reflux_host_action_type_at(i) != REFLUX_ACTION_BP_CHARACTER_ADDED) continue;
        roster = reflux_host_action_c_at(i);
        for (k = 0; k < n; k++) distinct &= seen[k] != reflux_host_action_a_at(i);
        if (n < 64) seen[n++] = reflux_host_action_a_at(i);
        inside &= reflux_host_action_a_at(i) >= 0 && reflux_host_action_a_at(i) < reflux_host_action_c_at(i);
        if (reflux_host_action_a_at(i) == LAMPWING) lamp_b = reflux_host_action_b_at(i);
    }
    printf("  roster %d fighters, %d with a move set of their own\n", roster, n);
    CHECK(n >= 1, "at least one fighter has a move set and animation set of its own (BP_CHARACTER_ADDED, 1102)");
    CHECK(n + 1 <= roster, "so the roster holds at least two different move sets (the shared duck set + one more)");
    CHECK(distinct && inside, "every announced fighter is a distinct id inside the roster");
    CHECK(lamp_b == 6, "LAMPWING (10) is announced, differing from its nearest fighter in all 6 slots (5 moves + animation)");
    frames(&h, 30);
    {
        int again = 0;
        for (i = 0; i < reflux_host_log_size(); i++) again += reflux_host_action_type_at(i) == REFLUX_ACTION_BP_CHARACTER_ADDED;
        CHECK(again == n, "announced once per level instance, not every step");
    }
    CHECK(level_host_rejected(&h) == 0, "the bridge refused nothing (1102 is inside BRAWLPIT's own 1100-1199 family)");
    level_host_shutdown(&h);

    {
        int c = -1, l = -1, s = -1;
        CHECK(special_with(LAMPWING, &c, &l, &s), "a match picked through the real fighter select (Left, Enter, Enter)");
        CHECK(c == LAMPWING, "the select reaches LAMPWING, the eleventh fighter (the roster wraps)");
        CHECK(l == 1 && s == 0, "LAMPWING's special sets down a lantern and raises no shotgun");
        printf("  LAMPWING: fighter %d, lanterns %d, shotgun %d\n", c, l, s);
        CHECK(special_with(0, &c, &l, &s), "a match with the first fighter, PETALIA");
        CHECK(c == 0 && l == 0 && s > 0, "the same keys with a duck-moveset fighter raise the QUACK SHOTGUN and set down no lantern");
        printf("  fighter 0: lanterns %d, shotgun %d\n", l, s);
    }

    printf("\n%d checks, %d failures%s\n", checks, failures,
           failures ? "" : " -- with PARENA's behaviour test this is quest bigo.400's check: make check-brawlpit-fighters");
    return failures ? 1 : 0;
}
