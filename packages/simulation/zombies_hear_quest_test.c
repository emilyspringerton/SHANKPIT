/* zombies_hear_quest_test.c -- the check for quest bigo.100 (Tutorial 1: zombies hear gunshots).
 *
 * FAILS until the feature exists. The walkthrough that makes it pass is BIG_O/docs/tutorials/01_ZOMBIES_HEAR_GUNSHOTS.md.
 * Run: make test-quest-zombies-hear
 *
 * What it states:
 *   1. a player who is shooting is heard by a calm zombie inside hearing range, even out of its sight, and the
 *      brain dispatches REFLUX_ACTION_ZOMBIE_HEARD_NOISE (a = the zombie, b = the shooter)
 *   2. a zombie far outside hearing range hears nothing
 *   3. nobody hears a player who is not shooting
 */
#include "witness_ai.h"
#include "../reflux/reflux_runtime.h"

#include <stdio.h>
#include <string.h>

static ServerState S;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); } else printf("ok:   "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* how many ZOMBIE_HEARD_NOISE rows name this zombie and this shooter */
static int heard(int zombie, int shooter) {
    int n = 0;
    for (int i = 0; i < reflux_host_log_size(); i++)
        if (reflux_host_action_type_at(i) == REFLUX_ACTION_ZOMBIE_HEARD_NOISE &&
            reflux_host_action_a_at(i) == zombie && reflux_host_action_b_at(i) == shooter) n++;
    return n;
}

static void scene(unsigned seed) {
    reflux_host_reset();
    memset(&S, 0, sizeof S);
    S.game_mode = MODE_ZOMBIES;
    S.players[0].active = 1; S.players[0].state = STATE_ALIVE; S.players[0].health = 100;
    S.players[0].x = 0.0f; S.players[0].z = 0.0f; S.players[0].yaw = 180.0f; /* facing away from +z */
    witness_ai_reset(seed, 0);
}

static void run(unsigned *t, int shooting) {
    for (int i = 0; i < 20; i++) {
        *t += 50;
        S.players[0].is_shooting = shooting ? 3 : 0;
        witness_ai_tick(&S, *t);
    }
}

int main(void) {
    unsigned t;

    scene(31u);
    int near = witness_ai_spawn_zombie(&S, 0.0f, 0.0f, 60.0f, 0); /* 60 units: out of a calm zombie's sight */
    t = 1000u;
    run(&t, 1);
    CHECK(heard(near, 0) >= 1, "a calm zombie 60 units away hears the hero shooting (REFLUX 3220 a=%d b=0)", near);

    scene(32u);
    int far = witness_ai_spawn_zombie(&S, 0.0f, 0.0f, 400.0f, 0);
    t = 1000u;
    run(&t, 1);
    CHECK(heard(far, 0) == 0, "a zombie 400 units away hears nothing");

    scene(33u);
    near = witness_ai_spawn_zombie(&S, 0.0f, 0.0f, 60.0f, 0);
    t = 1000u;
    run(&t, 0);
    CHECK(heard(near, 0) == 0, "nobody hears a player who is not shooting");

    if (fails) {
        printf("\n%d check(s) failed -- quest bigo.100 is still open. Walkthrough: "
               "BIG_O/docs/tutorials/01_ZOMBIES_HEAR_GUNSHOTS.md\n", fails);
        return 1;
    }
    printf("\nAll checks pass. Run `bin/devquest check` to claim quest bigo.100.\n");
    return 0;
}
