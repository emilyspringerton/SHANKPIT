/* bigo_rivals_test.c -- `make test-bigo-rivals`: the enemy scientists, headless, against real witness_ai bodies.
 *
 *   - they come on the run's clock, each with zombies of one strain, no two of one strain;
 *   - the actor interface: every action does what it says, and one that is not allowed is refused with its reason and changes
 *     nothing; a script in a seat drives a scientist and the built-in brain does not touch them;
 *   - an owned horde does as it is told: stands by its owner, goes for you when sent, never bites its own, does not come for
 *     your noise, and fights another scientist's horde;
 *   - left alone, the built-in brain breeds, harvests and sends its horde at you;
 *   - killing one drops the DNA they carried, lets the horde go, and opens an offer of powers. */
#include "bigo_rivals.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include "shared_movement.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static ServerState S;
static BigoRun R;
static int g_fail = 0, g_checks = 0;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

typedef struct { float x, y, z, w, h, d; } TBox;
static TBox boxes[2];
static int map_cb(const void **b) { *b = boxes; return 2; }

/* the engine's own move, the yaw through witness_ai_move_yaw as local_game.h does */
static void walk(float dt) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &S.players[i];
        if (!p->active || p->state == STATE_DEAD) continue;
        MoveIntent in = { .forward = p->in_fwd, .strafe = p->in_strafe, .control_yaw_deg = witness_ai_move_yaw(i, p->yaw) };
        MoveWish w = shankpit_move_wish_from_intent(in);
        p->x += w.dir_x * w.magnitude * 9.0f * dt; p->z += w.dir_z * w.magnitude * 9.0f * dt;
    }
}
static void fresh(unsigned seed, unsigned t) {
    memset(&S, 0, sizeof S);
    memset(boxes, 0, sizeof boxes);
    S.game_mode = MODE_ZOMBIES;
    S.players[0].active = 1; S.players[0].state = STATE_ALIVE; S.players[0].health = 100;
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    bigo_run_start(&R, seed, t, 0, NULL);
    bigo_run_choose(&R, 0, t);
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) { R.rivals[k].next_ms = 0xFFFFFFFFu; bigo_rivals_set_policy(k, NULL, NULL); }
}
static unsigned step(unsigned t, unsigned ms, int immortal) {
    for (unsigned e = t + ms; t < e; ) {
        t += 50;
        witness_ai_tick(&S, t); walk(0.05f);
        if (immortal && S.players[0].health < 100) S.players[0].health = 100;
        if (immortal) S.players[0].state = STATE_ALIVE;
        bigo_run_tick(&R, &S, NULL, t);
    }
    return t;
}
static int horde(int owner, float *mean_to_hero) {
    int n = 0; float d = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active && S.players[i].state != STATE_DEAD && witness_ai_zombie_owner(i) == owner) {
        n++; d += sqrtf(S.players[i].x * S.players[i].x + S.players[i].z * S.players[i].z);
    }
    if (mean_to_hero) *mean_to_hero = n ? d / (float)n : 0;
    return n;
}
static int act(int seat, int type, int target, float x, float z, unsigned t) { BigoRivalAction a = { type, target, x, z }; return bigo_rival_act(&R, &S, seat, &a, t); }

/* a script in a seat */
static int g_script_calls;
static int stand_still(const BigoRivalView *v, BigoRivalAction out[BIGO_RIVAL_ACTS], void *user) {
    (void)v; (void)user; g_script_calls++;
    out[0] = (BigoRivalAction){ BIGO_ACT_GUARD, 0, 0, 0 };
    return 1;
}

int main(void) {
    witness_ai_set_map_hook(map_cb);
    unsigned t = 100000;

    printf("== they come on the run's clock ==\n");
    {
        fresh(11u, t);
        for (int k = 0; k < BIGO_RIVALS_MAX; k++) R.rivals[k].next_ms = 0;
        R.start_ms = t - 74000u;
        bigo_run_tick(&R, &S, NULL, t);
        CHECK(R.rivals_came == 0, "none in the first 75 s");
        R.start_ms = t - 76000u;
        bigo_run_tick(&R, &S, NULL, t + 50);
        int slot = R.rivals[0].slot;
        CHECK(R.rivals_came == 1 && slot > 0 && witness_ai_role_for_player(slot) == WITNESS_AI_ROLE_SCIENTIST && bigo_run_target_kind(&S, slot) == 5, "then one");
        CHECK(horde(1, NULL) == 3, "with three of theirs (%d)", horde(1, NULL));
        for (int i = 1; i < MAX_CLIENTS; i++) if (witness_ai_zombie_owner(i)) CHECK(witness_ai_zombie_strain(i) == R.rivals[0].strain, "all of one strain");
        CHECK(R.toast[0] != 0, "%s", R.toast);
        for (int k = 1; k < 20; k++) bigo_run_tick(&R, &S, NULL, t + 50u + (unsigned)k * 50u);
        CHECK(R.rivals_came == 1, "one at a time so early (%d)", R.rivals_came);
        R.start_ms = t - 400000u;
        for (int k = 1; k < 20; k++) bigo_run_tick(&R, &S, NULL, t + 1050u + (unsigned)k * 50u);
        CHECK(R.rivals_came == 3 && R.rivals[0].strain != R.rivals[1].strain && R.rivals[1].strain != R.rivals[2].strain && R.rivals[0].strain != R.rivals[2].strain,
              "three after six minutes, no two of one strain (%d)", R.rivals_came);
        CHECK(R.rivals[0].name != R.rivals[1].name && R.rivals[1].name != R.rivals[2].name && R.rivals[0].name != R.rivals[2].name, "nor of one name");
    }

    printf("== the actor interface: allowed is done, the rest is refused and changes nothing ==\n");
    {
        fresh(12u, t);
        for (int k = 0; k < BIGO_RIVALS_MAX; k++) bigo_rivals_set_policy(k, stand_still, NULL);
        BigoRivalView v;
        CHECK(!bigo_rival_observe(&R, &S, 0, t, &v) && act(0, BIGO_ACT_GUARD, 0, 0, 0, t) == BIGO_ACT_DEAD, "an empty seat sees and does nothing");
        bigo_run_tick(&R, &S, NULL, t);
        int me = bigo_rival_spawn_at(&R, &S, 0, BIGO_STRAIN_FROST, 50.0f, 0.0f, 0.0f, t);
        int near = witness_ai_spawn_zombie(&S, 60.0f, 0.0f, 0.0f, t + 1), far = witness_ai_spawn_zombie(&S, 200.0f, 0.0f, 0.0f, t + 2);
        S.players[near].health = 100;
        t += 10000;
        CHECK(bigo_rival_observe(&R, &S, 0, t, &v) && v.horde == 3 && v.cap == 5 && v.foe == 0 && fabsf(v.foe_m - 50.0f) < 0.1f && v.sees_foe &&
              v.wild == near && fabsf(v.wild_m - 10.0f) < 0.1f && v.strand == -1 && v.can_raise && v.can_ray && v.hp_pct == 100, "it sees you, its horde, the wild one near it");
        BigoRun r0; static ServerState s0;
        r0 = R; s0 = S;
        CHECK(act(0, BIGO_ACT_RAISE, far, 0, 0, t) == BIGO_ACT_TOO_FAR, "too far to raise");
        CHECK(act(0, BIGO_ACT_RAISE, 0, 0, 0, t) == BIGO_ACT_NO_TARGET && act(0, BIGO_ACT_RAISE, me, 0, 0, t) == BIGO_ACT_NO_TARGET &&
              act(0, BIGO_ACT_RAISE, 9999, 0, 0, t) == BIGO_ACT_NO_TARGET, "you, themselves, nobody: not zombies");
        CHECK(act(0, BIGO_ACT_HARVEST, 3, 0, 0, t) == BIGO_ACT_NO_TARGET && act(0, BIGO_ACT_HARVEST, -4, 0, 0, t) == BIGO_ACT_NO_TARGET, "no strand there");
        CHECK(act(0, BIGO_ACT_RAY, me, 0, 0, t) == BIGO_ACT_NO_TARGET && act(0, BIGO_ACT_RAY, far, 0, 0, t) == BIGO_ACT_TOO_FAR, "not at themselves, not that far");
        CHECK(act(0, BIGO_ACT_MOVE, 0, NAN, 0, t) == BIGO_ACT_BAD && act(0, 99, 0, 0, 0, t) == BIGO_ACT_BAD && act(7, BIGO_ACT_GUARD, 0, 0, 0, t) == BIGO_ACT_BAD &&
              act(0, BIGO_ACT_SAY, 40, 0, 0, t) == BIGO_ACT_BAD, "nonsense");
        CHECK(!memcmp(&r0, &R, sizeof R) && !memcmp(&s0, &S, sizeof S) && horde(1, NULL) == 3, "and nothing changed");
        boxes[1] = (TBox){ 25.0f, 10.0f, 0.0f, 4.0f, 40.0f, 40.0f };
        CHECK(act(0, BIGO_ACT_RAY, 0, 0, 0, t) == BIGO_ACT_NO_LINE, "not through a wall");
        memset(boxes, 0, sizeof boxes);
        CHECK(act(0, BIGO_ACT_RAISE, near, 0, 0, t) == BIGO_ACT_OK && witness_ai_zombie_owner(near) == 1 && witness_ai_zombie_strain(near) == BIGO_STRAIN_FROST, "raised: theirs, and of their strain");
        int wild2 = witness_ai_spawn_zombie(&S, 55.0f, 0.0f, 0.0f, t + 3);
        CHECK(act(0, BIGO_ACT_RAISE, wild2, 0, 0, t + 100) == BIGO_ACT_NOT_YET, "not two at once");
        CHECK(act(0, BIGO_ACT_RAISE, near, 0, 0, t + 9000) == BIGO_ACT_NO_TARGET, "not one that is taken");
        CHECK(act(0, BIGO_ACT_RAISE, wild2, 0, 0, t + 9000) == BIGO_ACT_OK, "the fifth");
        int wild3 = witness_ai_spawn_zombie(&S, 55.0f, 0.0f, 3.0f, t + 4);
        CHECK(act(0, BIGO_ACT_RAISE, wild3, 0, 0, t + 18000) == BIGO_ACT_FULL, "five is all they can hold");
        R.strands[2] = (BigoStrand){ BIGO_STRAIN_ROT, 51.0f, 0.0f, 0.0f, t + 90000u };
        for (int k = 0; k < 3; k++) { R.strands[2].strain = BIGO_STRAIN_ROT; CHECK(act(0, BIGO_ACT_HARVEST, 2, 0, 0, t) == BIGO_ACT_OK && !R.strands[2].strain, "harvested: it is gone"); }
        CHECK(R.rivals[0].dna == 3 && act(0, BIGO_ACT_RAISE, wild3, 0, 0, t + 18000) == BIGO_ACT_OK, "three strands: room for a sixth");
        int hits = 0;
        for (int k = 0; k < 40; k++) { S.players[0].health = 100; if (act(0, BIGO_ACT_RAY, 0, 0, 0, t + 20000u + (unsigned)k * 1600u) == BIGO_ACT_OK) hits += S.players[0].health == 92; }
        CHECK(hits > 15 && hits < 36, "the ray: 8 off you, two in three (%d of 40)", hits);
        g_script_calls = 0;
        t = step(t + 90000, 2000, 1);
        float d = sqrtf((S.players[me].x - 50.0f) * (S.players[me].x - 50.0f) + S.players[me].z * S.players[me].z);
        CHECK(g_script_calls >= 7 && d < 0.5f, "a script sits in the seat: asked %d times in 2 s, and it stood still (%.2f m)", g_script_calls, (double)d);
    }

    printf("== a horde does as it is told ==\n");
    {
        fresh(13u, t);
        bigo_rivals_set_policy(0, stand_still, NULL);
        bigo_rival_spawn_at(&R, &S, 0, BIGO_STRAIN_JITTER, 120.0f, 0.0f, 0.0f, t);
        float d;
        t = step(t, 8000, 1);   /* your pack is loud (60 m and more), and hunger grows: they stay */
        witness_ai_alert_horde(&S, 0, 400.0f, t + 30000u, t);
        t = step(t, 4000, 1);
        CHECK(horde(1, &d) == 3 && d > 100.0f, "guarding: they stand by their owner, whatever noise you make (%.0f m)", (double)d);
        bigo_rivals_set_policy(0, NULL, NULL);
        R.rivals[0].next_think_ms = 0xFFFFFFFFu;   /* the order stands by itself */
        CHECK(act(0, BIGO_ACT_ATTACK, 0, 0, 0, t) == BIGO_ACT_OK, "sent");
        int bitten = 0, hp0[MAX_CLIENTS];
        for (int i = 0; i < MAX_CLIENTS; i++) hp0[i] = S.players[i].health;
        for (int k = 0; k < 600 && !bitten; k++) {
            t += 50; S.players[0].health = 100;
            witness_ai_tick(&S, t); walk(0.05f);
            bitten = S.players[0].health < 100;
            bigo_run_tick(&R, &S, NULL, t);
        }
        CHECK(bitten, "they come for you and bite");
        S.players[0].health = 100;
        int all = 1;
        for (int i = 1; i < MAX_CLIENTS; i++) if (witness_ai_zombie_owner(i) == 1) all &= S.players[i].health == hp0[i];
        CHECK(all, "and never each other");
        witness_ai_set_hero_hidden(6.0f);
        act(0, BIGO_ACT_GUARD, 0, 0, 0, t);
        for (int k = 0; k < 400; k++) { t += 50; witness_ai_set_hero_hidden(6.0f); S.players[0].x = -80.0f; witness_ai_order_horde(1, -1, S.players[R.rivals[0].slot].x, S.players[R.rivals[0].slot].z); witness_ai_tick(&S, t); walk(0.05f); }
        CHECK(horde(1, &d) == 3 && d > 90.0f, "called back, they go back (%.0f m)", (double)d);
        witness_ai_set_hero_hidden(0.0f);
    }

    printf("== two scientists go to war ==\n");
    {
        fresh(14u, t);
        S.players[0].x = 5000.0f;   /* you are elsewhere */
        R.hidden = 1;
        bigo_rival_spawn_at(&R, &S, 0, BIGO_STRAIN_ROT, 0.0f, 0.0f, 0.0f, t);
        bigo_rival_spawn_at(&R, &S, 1, BIGO_STRAIN_FROST, 70.0f, 0.0f, 0.0f, t);
        int fell = 0;
        for (int k = 0; k < 90 * 20 && !fell; k++) {
            t += 50;
            witness_ai_tick(&S, t); walk(0.05f);
            /* the run's own tick would bring them to you: only the actors here */
            for (int q = 0; q < 2; q++) {
                BigoRivalView v; BigoRivalAction a[BIGO_RIVAL_ACTS];
                if (k % 5 || !bigo_rival_observe(&R, &S, q, t, &v)) continue;
                int n = bigo_rival_brain(&v, a, NULL);
                for (int i = 0; i < n; i++) bigo_rival_act(&R, &S, q, &a[i], t);
                witness_ai_order_horde(q + 1, R.rivals[q].order, v.x, v.z);
            }
            fell = horde(1, NULL) + horde(2, NULL) < 6;
        }
        CHECK(fell, "their hordes meet and thin each other (%d and %d left of 3 and 3)", horde(1, NULL), horde(2, NULL));
    }

    printf("== left alone, the built-in brain plays ==\n");
    {
        fresh(15u, t);
        int me = bigo_rival_spawn_at(&R, &S, 0, BIGO_STRAIN_JITTER, 100.0f, 0.0f, 0.0f, t);
        for (int k = 0; k < 6; k++) { int z = witness_ai_spawn_zombie(&S, 130.0f + (float)k * 4.0f, 0.0f, 20.0f, t + (unsigned)k * 13u); witness_ai_set_zombie_strain(&S, z, 0); }
        for (int k = 0; k < 4; k++) R.strands[k] = (BigoStrand){ BIGO_STRAIN_ROT, 110.0f, 0.0f, 25.0f + (float)k * 3.0f, t + 300000u };
        int bites = 0, plans = 0, most = 0;
        for (int k = 0; k < 60 * 20; k++) {
            t += 50; S.players[0].health = 100; S.players[0].state = STATE_ALIVE;
            witness_ai_tick(&S, t); walk(0.05f);
            bites += S.players[0].health < 100;
            bigo_run_tick(&R, &S, NULL, t);
            plans |= 1 << R.rivals[0].plan;
            if (R.rivals[0].horde > most) most = R.rivals[0].horde;
        }
        printf("   a minute: raised %d, harvested %d, %d rays, horde of %d at most, bit you %d times, plans seen 0x%x, %d refused\n", R.rivals[0].raised, R.rivals[0].harvested,
               R.rivals[0].rays, most, bites, plans, R.rivals[0].rejected);
        CHECK(R.rivals[0].raised >= 2 && most >= 5, "it breeds (%d)", R.rivals[0].raised);
        CHECK(R.rivals[0].harvested >= 3, "it harvests (%d)", R.rivals[0].harvested);
        CHECK(plans & (1 << BIGO_PLAN_HUNT), "it goes to war");
        CHECK(bites > 0, "and its horde finds you (%d)", bites);
        CHECK(S.players[me].active && R.rivals[0].rejected < 40, "asking for little it may not have (%d)", R.rivals[0].rejected);
    }

    printf("== killing one ==\n");
    {
        fresh(16u, t);
        int me = bigo_rival_spawn_at(&R, &S, 0, BIGO_STRAIN_ROT, 30.0f, 0.0f, 0.0f, t);
        R.rivals[0].dna = 6;
        bigo_run_tick(&R, &S, NULL, t + 50);
        int flow = R.flow, xp = R.xp;
        S.players[me].health = 0; S.players[me].state = STATE_DEAD;
        bigo_run_tick(&R, &S, NULL, t + 100);
        int n = 0;
        for (int k = 0; k < BIGO_STRANDS_MAX; k++) n += R.strands[k].strain == BIGO_STRAIN_ROT;
        CHECK(n == 6, "the DNA they carried lies there (%d)", n);
        CHECK(horde(1, NULL) == 0, "their horde is nobody's");
        CHECK(R.rivals_killed == 1 && R.flow == flow + 60 && R.level * 20 + R.xp >= xp + 25, "it pays (flow %d, level %d, xp %d)", R.flow, R.level, R.xp);
        CHECK(R.phase == BIGO_PHASE_OFFER && R.offer_from == 2 && R.offer_powers, "and opens an offer of powers");
        bigo_run_choose(&R, 0, t + 200);
        while (R.phase == BIGO_PHASE_OFFER) bigo_run_choose(&R, 0, t + 200);
        bigo_run_tick(&R, &S, NULL, t + 300);
        CHECK(R.rivals_killed == 1, "once");
        bigo_run_tick(&R, &S, NULL, t + 9000);
        CHECK(!R.rivals[0].slot && !S.players[me].active && R.rivals[0].next_ms > t + 9000, "the body is cleared, the seat waits");
    }

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
