/* packages/wasm_host/forest_zombies_test.c -- `make test-forest-zombies`, the check for quest bigo.210 "Something
 * Stirs". BIG_O's forest level (the COMMITTED assets/levels/forest/forest_level.wasm, PARENA stdlib/big_o/forest)
 * driven headless through level_host.h, as the lab's FOREST GATE drives it:
 *
 *   zombies spawn: six, ahead of the walker, alive and dormant;
 *   their values ARE zombie_values.c: every step, every live zombie's state before the step goes through the C
 *     zombie_tick_dt with the module's own has_target, and hunger / aggression / decay must come out bit for bit the
 *     same as the module's, the mood the same. That is the hunger fix of 2481b9c (quest bigo.110) inside the forest:
 *     hunger never drops on a step where the zombie sees you;
 *   left alone they get hungry: after 30 s nobody has fed them, so every one is AGITATED;
 *   they come for you: walk up to the first one, it hunts, closes in and lunges; the first lunge dispatches
 *     FOREST_ZOMBIE_ENGAGED (3301: a = slot 0, b = depth 1), once per zombie however often it lunges, and costs hp;
 *   you can fight back: three swings (Space) put it down;
 *   the bridge refuses nothing: the module stays inside the forest family. */
#include "level_host.h"
#include "../reflux/reflux_runtime.h"
#include "../simulation/level_manager_rules.h"
#include "../simulation/zombie_values.h"

#include <stdio.h>
#include <string.h>

static int failures = 0, checks = 0;
#define CHECK(c, m) do { checks++; if (!(c)) { printf("FAIL: %s\n", m); failures++; } else printf("PASS: %s\n", m); } while (0)

#define FOREST_WASM "assets/levels/forest/forest_level.wasm"
#define G_BASE 135168u /* forest_level.prn fo-g-base */
#define G_TICKS 1
#define G_PX 6
#define G_HP 12
#define G_ENGAGED 17
#define G_KILLS 18
#define Z_BASE 262144u /* forest_zombies.prn fz-base, 64 bytes a slot */
#define Z_SLOTS 6
enum { ZO_ST = 0, ZO_X = 4, ZO_HP = 8, ZO_HUNGER = 12, ZO_AGGR = 16, ZO_DECAY = 20, ZO_MOOD = 24, ZO_DUE = 28,
       ZO_TARGET = 32, ZO_FLASH = 44 };

static level_host h;

static uint8_t *mem(void) {
    uint32_t size = 0;
    uint8_t *m = level_host_memory(&h, &size);
    return (m && size >= Z_BASE + 64u * Z_SLOTS) ? m : NULL;
}
static int32_t gw(int k) {
    int32_t v = -999;
    uint8_t *m = mem();
    if (m) memcpy(&v, m + G_BASE + 4u * (uint32_t)k, sizeof v);
    return v;
}
static int32_t zi(int s, int off) {
    int32_t v = -999;
    uint8_t *m = mem();
    if (m) memcpy(&v, m + Z_BASE + 64u * (uint32_t)s + (uint32_t)off, sizeof v);
    return v;
}
static float zf(int s, int off) {
    float v = -999.0f;
    uint8_t *m = mem();
    if (m) memcpy(&v, m + Z_BASE + 64u * (uint32_t)s + (uint32_t)off, sizeof v);
    return v;
}
static uint32_t fbits(float f) { uint32_t u; memcpy(&u, &f, sizeof u); return u; }

static int count_rows(int type) {
    int i, n = 0;
    for (i = 0; i < reflux_host_log_size(); i++) n += reflux_host_action_type_at(i) == type;
    return n;
}
static int newest_is(int type, int a, int b, int c) {
    int i;
    for (i = reflux_host_log_size() - 1; i >= 0; i--)
        if (reflux_host_action_type_at(i) == type)
            return reflux_host_action_a_at(i) == a && reflux_host_action_b_at(i) == b && reflux_host_action_c_at(i) == c;
    return 0;
}

/* parity bookkeeping */
static long compared = 0, mismatches = 0, seen_steps = 0, hunger_drops_on_sight = 0;

/* one 60 Hz step, replaying every live zombie through zombie_tick_dt */
static void step(void) {
    ZombieState pre[Z_SLOTS];
    int alive[Z_SLOTS], s;
    for (s = 0; s < Z_SLOTS; s++) {
        alive[s] = zi(s, ZO_ST) == 1;
        pre[s].hunger = zf(s, ZO_HUNGER);
        pre[s].aggression = zf(s, ZO_AGGR);
        pre[s].decay = zf(s, ZO_DECAY);
        pre[s].mood = (ZombieMood)zi(s, ZO_MOOD);
        pre[s].mood_change_at_ms = (uint32_t)zi(s, ZO_DUE);
    }
    level_host_frame(&h, 16667);
    for (s = 0; s < Z_SLOTS; s++) {
        ZombieState z = pre[s];
        uint32_t now = (uint32_t)(gw(G_TICKS) * 1000 / 60);
        int tgt = zi(s, ZO_TARGET);
        /* skip: not alive both sides of the step, or hit by the swing this step (zombie_get_agitated ran first) */
        if (!alive[s] || zi(s, ZO_ST) != 1 || zi(s, ZO_FLASH) == 8) continue;
        zombie_tick_dt(&z, now, tgt, 1.0f / 60.0f);
        compared++;
        if (fbits(z.hunger) != fbits(zf(s, ZO_HUNGER)) || fbits(z.aggression) != fbits(zf(s, ZO_AGGR)) ||
            fbits(z.decay) != fbits(zf(s, ZO_DECAY)) || (int)z.mood != zi(s, ZO_MOOD)) {
            if (mismatches < 5)
                printf("  mismatch slot %d tick %d: C h=%.9g a=%.9g d=%.9g m=%d, module h=%.9g a=%.9g d=%.9g m=%d\n", s,
                       gw(G_TICKS), z.hunger, z.aggression, z.decay, z.mood, zf(s, ZO_HUNGER), zf(s, ZO_AGGR),
                       zf(s, ZO_DECAY), zi(s, ZO_MOOD));
            mismatches++;
        }
        if (tgt) {
            seen_steps++;
            if (zf(s, ZO_HUNGER) < pre[s].hunger) hunger_drops_on_sight++;
        }
    }
}
static void steps(int n) { while (n-- > 0) step(); }
static void key(int code, int down) { level_host_key(&h, code, down); }

int main(void) {
    level_desc d;
    int s, all_alive = 1, all_dormant = 1, all_agitated = 1, i, hp0;

    reflux_host_reset();
    memset(&d, 0, sizeof d);
    d.name = "THE FOREST";
    d.module_path = FOREST_WASM;
    d.level_id = REFLUX_LEVEL_FOREST;
    d.accepts = reflux_action_is_forest;
    level_host_init(&h, &d, lm_st_loading(), 4242);
    level_host_frame(&h, 16667);
    CHECK(level_host_state(&h) == lm_st_fg() && mem() != NULL, "the committed forest module loads into the foreground");
    step();

    for (s = 0; s < Z_SLOTS; s++) {
        all_alive &= zi(s, ZO_ST) == 1 && zi(s, ZO_HP) == 100 && zf(s, ZO_X) > 300.0f;
        all_dormant &= zi(s, ZO_MOOD) == ZOMBIE_MOOD_DORMANT;
    }
    CHECK(all_alive, "six zombies spawn, alive, at full health, ahead of the walker");
    CHECK(all_dormant, "fresh zombies are dormant (zombie_state_init)");

    /* 30 s alone at the edge: nothing sees the walker, nothing eats */
    steps(1800);
    for (s = 0; s < Z_SLOTS; s++) all_agitated &= zi(s, ZO_MOOD) == ZOMBIE_MOOD_AGITATED && zf(s, ZO_HUNGER) > 0.55f;
    CHECK(all_agitated, "left alone 30 s, every zombie is hungry (> 0.55) and AGITATED");
    CHECK(count_rows(REFLUX_ACTION_FOREST_ZOMBIE_ENGAGED) == 0 && gw(G_HP) == 100, "nothing has come for you yet");

    /* walk up to the first one until it senses you, then wait for it */
    key('d', 1);
    for (i = 0; i < 400 && !zi(0, ZO_TARGET); i++) step();
    key('d', 0);
    CHECK(zi(0, ZO_TARGET) == 1, "walking up to zombie 0, it senses you");
    hp0 = gw(G_HP);
    for (i = 0; i < 1500 && count_rows(REFLUX_ACTION_FOREST_ZOMBIE_ENGAGED) == 0; i++) step();
    CHECK(zi(0, ZO_MOOD) >= ZOMBIE_MOOD_HUNTING, "it hunts you");
    CHECK(count_rows(REFLUX_ACTION_FOREST_ZOMBIE_ENGAGED) == 1 &&
              newest_is(REFLUX_ACTION_FOREST_ZOMBIE_ENGAGED, 0, 1, 0),
          "it closes in and lunges: FOREST_ZOMBIE_ENGAGED (3301: zombie 0, depth 1)");
    CHECK(gw(G_HP) < hp0 && gw(G_ENGAGED) == 1, "the lunge costs hp");
    steps(240);
    CHECK(count_rows(REFLUX_ACTION_FOREST_ZOMBIE_ENGAGED) == 1, "more lunges from the same zombie: still one 3301");

    /* fight back */
    for (i = 0; i < 40 && gw(G_KILLS) == 0; i++) {
        key(' ', 1); step(); key(' ', 0); steps(19);
    }
    CHECK(gw(G_KILLS) == 1 && zi(0, ZO_ST) == 2, "swings (Space) put it down: a body on the ground");

    printf("  parity: %ld zombie-steps compared, %ld with the zombie seeing you\n", compared, seen_steps);
    CHECK(compared > 5000 && mismatches == 0,
          "every zombie step matches zombie_tick_dt bit for bit (hunger, aggression, decay, mood)");
    CHECK(seen_steps > 100 && hunger_drops_on_sight == 0,
          "the hunger fix (2481b9c): hunger never drops on a step where the zombie sees you");
    CHECK(level_host_rejected(&h) == 0, "the bridge refused nothing: the module stays inside its family");

    level_host_shutdown(&h);
    printf("\n%d checks, %d failures%s\n", checks, failures,
           failures ? "" : " -- quest bigo.210 can be claimed: bin/devquest check bigo.210.something-stirs");
    return failures ? 1 : 0;
}
