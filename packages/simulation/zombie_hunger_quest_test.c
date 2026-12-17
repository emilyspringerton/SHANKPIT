/* zombie_hunger_quest_test.c -- the check for quest bigo.110 (quests/bigo.110.bug-hunger-drains-on-sight.quest).
 *
 * This test FAILS on purpose until the bug is fixed. That is what a bug quest is: a test that states the right
 * behaviour, a quest file that explains it, and points for whoever makes it pass (`bin/devquest check`).
 *
 * The bug: zombie_tick_dt() lowers hunger whenever has_target is set, and has_target only means "a player is in
 * sensing range". So a zombie that notices you loses its appetite, never reaches the agitation threshold, and the
 * sandbox feels dead. Seeing food should never make a zombie less hungry.
 *
 * Run: make test-quest-zombie-hunger
 */
#include "zombie_values.h"

#include <stdio.h>

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } \
                              else { printf("ok:   "); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    ZombieState z;
    uint32_t t = 0;

    /* 1. A zombie that has been wandering builds up some hunger. */
    zombie_state_init(&z, t);
    for (int i = 0; i < 15; i++) { t += 1000; zombie_tick_dt(&z, t, 0, 1.0f); }
    float before = z.hunger;
    CHECK(before > 0.2f, "15 s with no target builds hunger (%.2f > 0.20)", before);

    /* 2. It notices a player and keeps them in sight for 20 seconds without eating anything. */
    for (int i = 0; i < 20; i++) { t += 1000; zombie_tick_dt(&z, t, 1, 1.0f); }
    CHECK(z.hunger >= before, "20 s of SEEING a player does not lower hunger (%.2f -> %.2f)", before, z.hunger);

    /* 3. Seeing a player while hungry must leave it hunting, not settling down. */
    CHECK(z.mood == ZOMBIE_MOOD_HUNTING || z.mood == ZOMBIE_MOOD_FRENZIED,
          "a zombie that has seen a player for 20 s is HUNTING or FRENZIED (mood %d)", (int)z.mood);

    if (fails) {
        printf("\n%d check(s) failed -- quest bigo.110 is still open. See packages/simulation/zombie_values.c, "
               "zombie_tick_dt.\n", fails);
        return 1;
    }
    printf("\nAll checks pass. Run `bin/devquest check` to claim quest bigo.110.\n");
    return 0;
}
