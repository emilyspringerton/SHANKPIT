/* bigo_run_test.c -- `make test-bigo-run`: BIG_O's run, headless, against real witness_ai zombies.
 *
 *   - a run opens on the Ultimate draft, paused; a choice starts the city;
 *   - the starting kit is exactly what the founder played: a Pulse Laser, 105 at the nearest zombie within 110 m, once
 *     a second (the loop that was fun -- change it on purpose or not at all);
 *   - each weapon fires on its own: the laser's beams grow by level, the railgun pierces a line, the cannon splashes;
 *   - the power-ups do what their cards say: Generator damage, Amplifier rate, Titanium reach, Bulwark soak, Mender heal,
 *     Cryo-Vent slow, Battery Flow, Aether XP; the Clone Vat's zombie walks with you and bites;
 *   - the Crypt raises the zombies you kill as yours, for a while; the horde bites your zombies back;
 *   - Giant Zombie Bugs come in the second minute, minded by the PARENA bug network: they hunt you, eat the horde, molt
 *     to the next instar on the run's clock, and pay out when killed;
 *   - kills give XP and Flow; a level pauses the world on an offer of three, taking one levels it up, maxed is never offered;
 *   - each Ultimate does what it says at its tier; Flow is spent;
 *   - with only the starting pack and a hero standing in the sandbox, the director's zombies come and the pack kills them;
 *   - death ends the run with a score. */
#include "bigo_run.h"
#include "shield_packs.h"
#include "shield_regen.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include "shared_movement.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static ServerState S;
static BigoRun R;
static int g_fail = 0, g_checks = 0;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } else if (0) {} } while (0)

typedef struct { float x, y, z, w, h, d; } TBox;
static TBox boxes[1];
static int map_cb(const void **b) { *b = boxes; return 1; }

static void walk(float dt) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &S.players[i];
        if (!p->active || p->state == STATE_DEAD) continue;
        float r = p->yaw * 0.0174533f;
        p->x += sinf(r) * p->in_fwd * 9.0f * dt;
        p->z += cosf(r) * p->in_fwd * 9.0f * dt;
    }
}

/* the engine's own move: shared_movement.h's basis, the yaw handed through witness_ai_move_yaw as local_game.h /
   the server do -- the path that, without the conversion, walked a chasing zombie straight away from the player */
static void walk_engine(float dt) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &S.players[i];
        if (!p->active || p->state == STATE_DEAD) continue;
        MoveIntent in = { .forward = p->in_fwd, .strafe = p->in_strafe, .control_yaw_deg = witness_ai_move_yaw(i, p->yaw) };
        MoveWish w = shankpit_move_wish_from_intent(in);
        p->x += w.dir_x * w.magnitude * 9.0f * dt;
        p->z += w.dir_z * w.magnitude * 9.0f * dt;
    }
}

static void fresh_world(int hour) {
    memset(&S, 0, sizeof S);
    S.game_mode = MODE_ZOMBIES;
    S.players[0].active = 1; S.players[0].state = STATE_ALIVE; S.players[0].health = 100;
    S.players[0].in_shoot = 1;   /* the trigger is held: the pack fires when you do */
    day_night_clock_init(&S.story_clock, 7u, hour);
    witness_ai_reset(3u, 0);
}

static int zombie_at(float x, float z, unsigned now) {
    int slot = witness_ai_spawn_zombie(&S, x, 0.0f, z, now);
    if (slot > 0) S.players[slot].health = 100;
    return slot;
}

static int count_zombies(void) {
    int n = 0;
    for (int i = 1; i < MAX_CLIENTS; i++)
        if (S.players[i].active && S.players[i].state != STATE_DEAD && witness_ai_role_for_player(i) == WITNESS_AI_ROLE_ZOMBIE) n++;
    return n;
}

/* a run in PLAY at t with a hero at the origin, no zombies */
static void play_run(BigoRun *r, unsigned seed, unsigned t) {
    fresh_world(10);
    bigo_run_start(r, seed, t, 0, NULL);
    bigo_run_choose(r, 0, t);
}

int main(void) {
    witness_ai_set_map_hook(map_cb);
    unsigned t = 1000;

    printf("== a run opens on the draft ==\n");
    fresh_world(10);
    bigo_run_start(&R, 42u, t, 0, NULL);
    CHECK(R.phase == BIGO_PHASE_DRAFT && bigo_run_paused(&R) && R.choice_count == 3, "draft phase with three ultimates");
    CHECK(R.choices[0] != R.choices[1] && R.choices[1] != R.choices[2] && R.choices[0] != R.choices[2], "three distinct ultimates");
    {
        int others = 0;
        for (int i = 1; i < BIGO_ITEM_COUNT; i++) others += R.have[i];
        CHECK(R.have[BIGO_ITEM_LASER] == 1 && others == 0, "starting kit: a level-1 Pulse Laser and nothing else");
    }
    CHECK(bigo_run_choose(&R, 1, t) && R.phase == BIGO_PHASE_PLAY && R.ult == R.choices[1], "drafting starts the run");

    printf("== the starting laser: 105 at the nearest within 110 m, once a second ==\n");
    {
        int near = zombie_at(30.0f, 0.0f, t), far = zombie_at(80.0f, 0.0f, t), out = zombie_at(-115.0f, 0.0f, t);
        S.players[near].health = 1000; S.players[far].health = 1000; S.players[out].health = 1000;
        bigo_run_tick(&R, &S, NULL, t + 500);
        CHECK(S.players[near].health == 1000, "nothing before the first second");
        bigo_run_tick(&R, &S, NULL, t + 1000);
        CHECK(R.shots[BIGO_ITEM_LASER] == 1, "one laser shot after one second (%d)", R.shots[BIGO_ITEM_LASER]);
        CHECK(S.players[near].health == 1000 - 105 && S.players[far].health == 1000, "the nearest took exactly 105 (near %d, far %d)",
              S.players[near].health, S.players[far].health);
        bigo_run_tick(&R, &S, NULL, t + 1999);
        CHECK(R.shots[BIGO_ITEM_LASER] == 1, "not again before 2 s");
        bigo_run_tick(&R, &S, NULL, t + 2000);
        CHECK(R.shots[BIGO_ITEM_LASER] == 2 && S.players[near].health == 1000 - 210, "again at 2 s (%d)", S.players[near].health);
        S.players[near].state = STATE_DEAD; S.players[far].state = STATE_DEAD;
        int before = R.shots[BIGO_ITEM_LASER];
        bigo_run_tick(&R, &S, NULL, t + 3000);
        CHECK(R.shots[BIGO_ITEM_LASER] == before && S.players[out].health == 1000, "115 m is out of reach");
        S.players[out].state = STATE_DEAD;
        int z = zombie_at(20.0f, 0.0f, t);   /* a 100 HP zombie: one pulse */
        int kills = R.kills;
        bigo_run_tick(&R, &S, NULL, t + 4000);
        bigo_run_tick(&R, &S, NULL, t + 4010);
        CHECK(S.players[z].state == STATE_DEAD && R.kills > kills, "one pulse, one kill");
        CHECK(R.flow > 0 && (R.xp > 0 || R.level > 0), "a kill gives XP and flow (kills %d xp %d flow %d)", R.kills, R.xp, R.flow);
        t += 13000;
    }

    printf("== each weapon fires on its own ==\n");
    {
        BigoRun W;
        play_run(&W, 21u, t);
        W.have[BIGO_ITEM_LASER] = 5;   /* three beams */
        int a = zombie_at(20.0f, 0.0f, t), b = zombie_at(-25.0f, 0.0f, t), c = zombie_at(0.0f, 30.0f, t), d = zombie_at(0.0f, -60.0f, t);
        for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) S.players[i].health = 1000;
        bigo_run_tick(&W, &S, NULL, t + 1000);
        CHECK(S.players[a].health < 1000 && S.players[b].health < 1000 && S.players[c].health < 1000 && S.players[d].health == 1000,
              "laser lv5: the three nearest, one beam each (%d %d %d / %d)", S.players[a].health, S.players[b].health,
              S.players[c].health, S.players[d].health);

        BigoRun Q;   /* a railgun alone: a line of them, each taking less */
        play_run(&Q, 22u, t);
        Q.have[BIGO_ITEM_LASER] = 0; Q.have[BIGO_ITEM_RAIL] = 1;
        int r1 = zombie_at(30.0f, 0.0f, t), r2 = zombie_at(50.0f, 1.0f, t), r3 = zombie_at(70.0f, -1.0f, t), off = zombie_at(50.0f, 20.0f, t);
        for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) S.players[i].health = 1000;
        bigo_run_tick(&Q, &S, NULL, t + 1000);
        int h1 = 1000 - S.players[r1].health, h2 = 1000 - S.players[r2].health, h3 = 1000 - S.players[r3].health;
        CHECK(h1 == 240 && h2 == 192 && h3 > 0 && h3 < h2 && S.players[off].health == 1000,
              "the slug goes through the line, 0.8 each (%d %d %d, off the line %d)", h1, h2, h3, 1000 - S.players[off].health);
        bigo_run_tick(&Q, &S, NULL, t + 3000);
        CHECK(Q.shots[BIGO_ITEM_RAIL] == 1, "the railgun's clock is 3 s at level 1 (%d)", Q.shots[BIGO_ITEM_RAIL]);
        bigo_run_tick(&Q, &S, NULL, t + 4000);
        CHECK(Q.shots[BIGO_ITEM_RAIL] == 2, "... and again at 4 s");

        BigoRun C;   /* a cannon alone: into the crowd, not the lone one */
        play_run(&C, 23u, t);
        C.have[BIGO_ITEM_LASER] = 0; C.have[BIGO_ITEM_CANNON] = 1;
        int lone = zombie_at(15.0f, 0.0f, t), m1 = zombie_at(-60.0f, 0.0f, t), m2 = zombie_at(-62.0f, 3.0f, t), m3 = zombie_at(-70.0f, -4.0f, t);
        for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) S.players[i].health = 1000;
        bigo_run_tick(&C, &S, NULL, t + 1000);
        CHECK(S.players[lone].health == 1000 && S.players[m1].health <= 1000 - 140 && S.players[m2].health < 1000 &&
              S.players[m3].health < 1000, "the shell lands in the crowd (lone %d, crowd %d %d %d)", S.players[lone].health,
              S.players[m1].health, S.players[m2].health, S.players[m3].health);
    }

    printf("== the power-ups do what the cards say ==\n");
    {
        BigoRun G;
        play_run(&G, 31u, t);
        G.have[BIGO_ITEM_GENERATOR] = 2;   /* +24% */
        int z = zombie_at(20.0f, 0.0f, t);
        S.players[z].health = 1000;
        bigo_run_tick(&G, &S, NULL, t + 1000);
        CHECK(1000 - S.players[z].health == 130, "Generator lv2: the laser hits 130 (%d)", 1000 - S.players[z].health);

        BigoRun A;   /* Amplifier lv2: the laser's 1 s clock is 840 ms */
        play_run(&A, 32u, t);
        A.have[BIGO_ITEM_AMPLIFIER] = 2;
        z = zombie_at(20.0f, 0.0f, t);
        S.players[z].health = 100000;
        for (unsigned ms = 0; ms <= 10000; ms += 10) bigo_run_tick(&A, &S, NULL, t + ms);
        CHECK(A.shots[BIGO_ITEM_LASER] == 11, "Amplifier lv2: 11 pulses in 10 s, not 10 (%d)", A.shots[BIGO_ITEM_LASER]);

        BigoRun T;   /* Titanium Beam lv1: 110% reach, 121 m */
        play_run(&T, 33u, t);
        T.have[BIGO_ITEM_TITANIUM] = 1;
        z = zombie_at(118.0f, 0.0f, t);
        S.players[z].health = 1000;
        bigo_run_tick(&T, &S, NULL, t + 1000);
        CHECK(S.players[z].health < 1000, "Titanium: a zombie 118 m out is in reach");

        BigoRun B;   /* Bulwark lv2: 24% of a hit turned aside */
        play_run(&B, 34u, t);
        B.have[BIGO_ITEM_BULWARK] = 2;
        S.players[0].health = 100; B.hero_hp_last = 100;
        bigo_run_tick(&B, &S, NULL, t + 100);
        S.players[0].health -= 25;
        bigo_run_tick(&B, &S, NULL, t + 200);
        CHECK(S.players[0].health == 81 && B.hits_soaked == 1, "Bulwark: a 25 hit costs 19 (%d)", 100 - S.players[0].health);

        BigoRun M;   /* Mender lv3: 3 a second */
        play_run(&M, 35u, t);
        M.have[BIGO_ITEM_MENDER] = 3;
        S.players[0].health = 50; M.hero_hp_last = 50;
        for (unsigned ms = 0; ms <= 5000; ms += 50) bigo_run_tick(&M, &S, NULL, t + ms);
        CHECK(S.players[0].health == 65, "Mender lv3: +15 in 5 s (%d)", S.players[0].health);

        BigoRun K;   /* Cryo-Vent: what the laser hits walks slower */
        play_run(&K, 36u, t);
        K.have[BIGO_ITEM_CRYO] = 2;   /* 20% slower */
        z = zombie_at(40.0f, 0.0f, t);
        S.players[z].health = 100000;
        bigo_run_tick(&K, &S, NULL, t + 1000);   /* hit: chilled */
        float x0 = S.players[z].x;
        S.players[z].x -= 5.0f;                  /* the world walks it 5 m */
        bigo_run_tick(&K, &S, NULL, t + 1050);
        CHECK(fabsf((x0 - S.players[z].x) - 4.0f) < 0.01f, "Cryo-Vent lv2: 5 m walked, 4 m covered (%.2f)", (double)(x0 - S.players[z].x));

        BigoRun Y;   /* Battery lv2 + Aether lv1: a shambler kill gives 1.5x Flow and 1.15x XP, the fractions carried */
        play_run(&Y, 37u, t);
        Y.have[BIGO_ITEM_BATTERY] = 2; Y.have[BIGO_ITEM_AETHER] = 1;
        for (int k = 0; k < 5; k++) {
            z = zombie_at(10.0f + (float)k, 0.0f, t);
            bigo_run_tick(&Y, &S, NULL, t + 1u + (unsigned)k * 2u);
            S.players[z].state = STATE_DEAD;
            bigo_run_tick(&Y, &S, NULL, t + 2u + (unsigned)k * 2u);
        }
        CHECK(Y.kills == 5 && Y.flow == 45 && Y.xp == 5 && Y.xp_c == 75, "Battery/Aether: 5 kills, flow %d (45), xp %d (5.75) lvl %d", Y.flow, Y.xp, Y.level);
    }

    printf("== the Clone Vat: a zombie of yours walks with you and bites ==\n");
    {
        BigoRun V;
        play_run(&V, 41u, t);
        V.have[BIGO_ITEM_LASER] = 0;   /* only the clone fights */
        V.have[BIGO_ITEM_CLONE_VAT] = 1;
        bigo_run_tick(&V, &S, NULL, t + 10);
        CHECK(V.clone_n == 1, "one clone (%d)", V.clone_n);
        S.players[0].x = 30.0f;   /* walk away: it follows */
        for (unsigned ms = 20; ms < 4000; ms += 50) bigo_run_tick(&V, &S, NULL, t + ms);
        float dx = V.clones[0].x - S.players[0].x, dz = V.clones[0].z - S.players[0].z;
        CHECK(dx * dx + dz * dz < 9.0f * 9.0f, "it keeps to your side (%.1f m)", (double)sqrtf(dx * dx + dz * dz));
        int z = zombie_at(55.0f, 0.0f, t), far = zombie_at(30.0f, 80.0f, t);
        S.players[z].health = 400; S.players[far].health = 400;
        for (unsigned ms = 4000; ms < 9000; ms += 50) bigo_run_tick(&V, &S, NULL, t + ms);
        CHECK(V.clone_bites >= 3 && S.players[z].health < 400 && S.players[far].health == 400,
              "it bites what comes near you, not what is far (%d bites, near %d, far %d)", V.clone_bites, S.players[z].health, S.players[far].health);
        V.have[BIGO_ITEM_CLONE_VAT] = 3;
        bigo_run_tick(&V, &S, NULL, t + 9100);
        CHECK(V.clone_n == 3, "a level, a clone: three at lv3 (%d)", V.clone_n);
        t += 10000;
    }

    printf("== the Crypt: the dead rise, yours; the horde bites back ==\n");
    {
        BigoRun Y;
        play_run(&Y, 61u, t);
        Y.have[BIGO_ITEM_CRYPT] = 5;   /* 50%, ten at once */
        Y.xp = -1000000;                /* no level-up offers pausing the run mid-test */
        int risen0 = 0;
        for (int k = 0; k < 20; k++) {
            int z = zombie_at(15.0f + (float)(k % 5), (float)(k / 5) * 3.0f, t);
            bigo_run_tick(&Y, &S, NULL, t + 10u + (unsigned)k * 20u);
            S.players[z].health = 0; S.players[z].state = STATE_DEAD;
            bigo_run_tick(&Y, &S, NULL, t + 20u + (unsigned)k * 20u);
        }
        for (int k = 0; k < BIGO_CLONES_MAX; k++) risen0 += Y.clones[k].active && Y.clones[k].kind == BIGO_ALLY_RISEN;
        CHECK(Y.risen >= 5 && Y.risen <= 15 && risen0 == Y.risen && risen0 <= 10, "20 kills at 50%%: %d rose (cap 10)", Y.risen);
        int far = zombie_at(-80.0f, 0.0f, t);
        bigo_run_tick(&Y, &S, NULL, t + 500);
        int before = Y.risen;
        S.players[far].health = 0; S.players[far].state = STATE_DEAD;
        bigo_run_tick(&Y, &S, NULL, t + 510);
        CHECK(Y.risen == before, "a kill 80 m off does not rise");
        bigo_run_tick(&Y, &S, NULL, t + 20000u + 600u);
        int left = 0;
        for (int k = 0; k < BIGO_CLONES_MAX; k++) left += Y.clones[k].active;
        CHECK(left == 0, "the risen crumble after their time (%d left)", left);

        BigoRun V;   /* a clone in a crowd is bitten down, and the vat grows it back */
        play_run(&V, 62u, t);
        V.have[BIGO_ITEM_LASER] = 0; V.have[BIGO_ITEM_CLONE_VAT] = 1;
        bigo_run_tick(&V, &S, NULL, t + 10);
        for (int k = 0; k < 8; k++) { int z = zombie_at(V.clones[0].x + 1.0f, V.clones[0].z + (float)k * 0.3f, t); S.players[z].health = 100000; }
        unsigned ms = 20;
        for (; ms < 8000 && V.clones[0].active; ms += 50) {
            for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) { S.players[i].x = V.clones[0].x + 1.0f; S.players[i].z = V.clones[0].z; }
            bigo_run_tick(&V, &S, NULL, t + ms);
        }
        CHECK(!V.clones[0].active, "eight zombies on a clone bring it down (%u ms)", ms);
        for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) { S.players[i].x = 500.0f; }
        for (; ms < 20000; ms += 50) bigo_run_tick(&V, &S, NULL, t + ms);
        CHECK(V.clone_n == 1, "the vat regrew it (%d)", V.clone_n);
        t += 30000;
    }

    printf("== the Giant Zombie Bugs: they come, hunt, eat, molt, and pay ==\n");
    {
        BigoRun B;
        fresh_world(10);
        t = 900000;
        bigo_run_start(&B, 71u, t, 0, NULL);
        bigo_run_choose(&B, 0, t);
        B.have[BIGO_ITEM_LASER] = 0;   /* watch the bug, not the pack */
        B.xp = -1000000;                /* no level-up offers pausing the run mid-test */
        for (unsigned ms = 0; ms <= 44000; ms += 500) {
            S.players[0].health = 100; S.players[0].state = STATE_ALIVE; B.hero_hp_last = 100;
            bigo_run_tick(&B, &S, NULL, t + ms);
        }
        CHECK(B.bugs_spawned == 0, "none in the first 45 s (%d)", B.bugs_spawned);
        bigo_run_tick(&B, &S, NULL, t + 45000);
        int slot = B.bugs[0].slot;
        CHECK(B.bugs_spawned == 1 && slot > 0 && witness_ai_role_for_player(slot) == WITNESS_AI_ROLE_GIANT_BUG &&
              S.players[slot].health == 900, "one comes at 45 s, a 900 HP hatchling (slot %d hp %d)", slot, slot > 0 ? S.players[slot].health : 0);
        float d0 = sqrtf(S.players[slot].x * S.players[slot].x + S.players[slot].z * S.players[slot].z);
        CHECK(fabsf(d0 - 130.0f) < 1.0f, "130 m out (%.1f)", (double)d0);
        /* shot, it is in pain: the network's attack drive turns it on you from 130 m (the pack is loud: 160 m) */
        S.players[slot].health -= 150;
        unsigned tt = t + 45000;
        int hit_hero = 0;
        for (int k = 0; k < 20 * 60 && !hit_hero; k++) {
            tt += 50;
            witness_ai_tick(&S, tt); walk_engine(0.05f);
            int hp0 = 100;
            S.players[0].health = hp0; S.players[0].state = STATE_ALIVE; B.hero_hp_last = hp0;
            witness_ai_tick(&S, tt);
            if (S.players[0].health < hp0) hit_hero = 1;
            bigo_run_tick(&B, &S, NULL, tt);
            B.bugs[0].molt = 0.0f;   /* the walk in is long: keep it a hatchling for the checks below */
        }
        float d1 = sqrtf(S.players[slot].x * S.players[slot].x + S.players[slot].z * S.players[slot].z);
        CHECK(hit_hero, "the hurt bug came the engine's way and bit (130 -> %.1f m)", (double)d1);
        /* it eats a zombie beside it: stronger, the molt fuller, and no XP for you */
        int kills = B.kills;
        float molt0 = B.bugs[0].molt, str0 = witness_ai_bug_state(slot)->strength;
        zombie_at(S.players[slot].x + 1.0f, S.players[slot].z, tt);
        witness_ai_tick(&S, tt + 50);
        bigo_run_tick(&B, &S, NULL, tt + 50);
        CHECK(witness_ai_bug_state(slot)->strength > str0 && B.bug_meals == 1 && B.bugs[0].molt >= molt0 + 0.24f && B.kills == kills,
              "a meal: strength %.2f -> %.2f, molt %.2f -> %.2f, kills %d -> %d", (double)str0,
              (double)witness_ai_bug_state(slot)->strength, (double)molt0, (double)B.bugs[0].molt, kills, B.kills);
        /* the molt: the run's clock fills it; out comes instar 2, a bigger shell, a husk left behind */
        B.bugs[0].molt = 0.999f;
        bigo_run_tick(&B, &S, NULL, tt + 2000);
        int husk = 0;
        for (int k = 0; k < BIGO_FX_MAX; k++) husk += B.fx[k].kind == BIGO_FX_HUSK;
        CHECK(B.bugs[0].instar == 2 && witness_ai_bug_state(slot)->instar == 2 && B.bug_molts == 1 && B.bugs[0].max_hp == 1600 &&
              husk == 1 && witness_ai_bug_state(slot)->molt_pressure < 0.01f, "molted to instar 2 (instar %d, max %d, husk %d)",
              B.bugs[0].instar, B.bugs[0].max_hp, husk);
        CHECK(witness_ai_bug_state(slot)->strength > str0 + 0.39f, "it hits harder after the meal and the molt (strength %.2f)",
              (double)witness_ai_bug_state(slot)->strength);
        /* killed: XP and Flow by instar, the shell lies a while, then the slot is freed */
        int xp0 = B.xp, flow0 = B.flow;
        kills = B.kills;
        S.players[slot].health = 0; S.players[slot].state = STATE_DEAD;
        bigo_run_tick(&B, &S, NULL, tt + 2100);
        CHECK(B.kills == kills + 1 && B.bugs_killed == 1 && B.flow == flow0 + 50 && B.xp == xp0 + 18,
              "a dead instar-2 bug pays 50 Flow and 18 XP (flow %d -> %d)", flow0, B.flow);
        CHECK(B.bugs[0].dead_ms && S.players[slot].active, "its shell stays");
        bigo_run_tick(&B, &S, NULL, tt + 2100 + 4000);
        CHECK(B.bugs[0].slot == 0 && !S.players[slot].active, "then it is cleared away");
        t = tt + 10000;
    }

    printf("== a level pauses on an offer; taking one levels it, maxed is never offered ==\n");
    {
        BigoRun O;
        play_run(&O, 51u, t);
        O.xp += bigo_run_xp_needed(&O);
        bigo_run_tick(&O, &S, NULL, t);
        CHECK(O.phase == BIGO_PHASE_OFFER && bigo_run_paused(&O) && O.choice_count == 3, "an offer of three (phase %d, %d)", O.phase, O.choice_count);
        int item = O.choices[0], was = O.have[item];
        printf("   offered: %s / %s / %s\n", bigo_run_item_name(O.choices[0]), bigo_run_item_name(O.choices[1]), bigo_run_item_name(O.choices[2]));
        CHECK(bigo_run_choose(&O, 0, t) && O.phase == BIGO_PHASE_PLAY, "taking it resumes");
        CHECK(O.have[item] == was + 1 && O.last_item == item, "it levelled up (%s %d -> %d)", bigo_run_item_name(item), was, O.have[item]);
        for (int i = 0; i < BIGO_ITEM_COUNT; i++) O.have[i] = bigo_run_item_max_level(i);
        O.have[BIGO_ITEM_MENDER] = 2;
        O.level = 9;
        int maxed_offered = 0, offers = 0;
        for (int k = 0; k < 20; k++) {
            O.xp += bigo_run_xp_needed(&O);
            bigo_run_tick(&O, &S, NULL, t + 100u + (unsigned)k);
            if (O.phase != BIGO_PHASE_OFFER) continue;
            offers++;
            for (int c = 0; c < O.choice_count; c++) maxed_offered += O.choices[c] != BIGO_ITEM_MENDER;
            O.phase = BIGO_PHASE_PLAY;
        }
        CHECK(offers > 0 && maxed_offered == 0, "only the unmaxed Mender is offered (%d offers, %d maxed shown)", offers, maxed_offered);
        O.have[BIGO_ITEM_MENDER] = bigo_run_item_max_level(BIGO_ITEM_MENDER);
        int flow = O.flow;
        O.xp += bigo_run_xp_needed(&O);
        bigo_run_tick(&O, &S, NULL, t + 200);
        CHECK(O.phase == BIGO_PHASE_PLAY && O.flow > flow, "all maxed: the level pays Flow");
    }

    printf("== the ultimates ==\n");
    for (int u = 0; u < BIGO_ULT_COUNT; u++) {
        BigoRun U;
        fresh_world(10);
        bigo_run_start(&U, 5u, t, 0, NULL);
        bigo_run_choose(&U, 0, t);
        U.ult = u;
        int front = zombie_at(0.0f, 40.0f, t), behind = zombie_at(0.0f, -40.0f, t), side = zombie_at(45.0f, 0.0f, t);
        float sx = S.players[side].x;
        S.players[0].health = 40; U.hero_hp_last = 40;
        CHECK(!bigo_run_fire_ultimate(&U, &S, 0.0f, t), "%s: no Flow, no ultimate", bigo_run_ult_name(u));
        U.flow = 300;
        CHECK(bigo_run_tier(&U) == 3 && bigo_run_fire_ultimate(&U, &S, 0.0f, t) && U.flow == 0, "%s fires at 300 and spends it", bigo_run_ult_name(u));
        switch (u) {
        case BIGO_ULT_FINAL_SPARK:
            CHECK(S.players[front].state == STATE_DEAD && S.players[behind].state != STATE_DEAD, "the beam kills down the aim only");
            break;
        case BIGO_ULT_GLACIAL_PRISON:
            S.players[side].x += 25.0f;
            bigo_run_tick(&U, &S, NULL, t + 100);
            CHECK(fabsf(S.players[side].x - sx) < 0.01f, "frozen in place");
            bigo_run_tick(&U, &S, NULL, t + 20000);
            CHECK(S.players[side].state == STATE_DEAD, "at 300 the frozen shatter");
            break;
        case BIGO_ULT_UNBREAKABLE_WILL:
            S.players[0].health -= 30;
            bigo_run_tick(&U, &S, NULL, t + 200);
            CHECK(S.players[0].health >= 40, "nothing hurts you (%d)", S.players[0].health);
            break;
        case BIGO_ULT_REQUIEM:
            CHECK(count_zombies() == 0, "the great equalizer: %d left", count_zombies());
            break;
        case BIGO_ULT_WISH:
            CHECK(S.players[0].health == BIGO_HERO_MAX_HEALTH, "healed to full (%d)", S.players[0].health);
            break;
        default:
            CHECK(S.players[side].x > sx + 5.0f || S.players[side].state == STATE_DEAD, "thrown away from you");
            break;
        }
    }

    printf("== the sandbox: the director's zombies come, the starting laser kills them ==\n");
    {
        BigoRun P;
        fresh_world(23);
        t = 2000;
        bigo_run_start(&P, 77u, t, 0, NULL);
        bigo_run_choose(&P, 0, t);
        int max_alive = 0, offers = 0, kills60 = 0;
        for (int k = 0; k < 90 * 20; k++) {
            t += 50;
            witness_ai_zombies_tick(&S, t); witness_ai_tick(&S, t); walk(0.05f);
            S.players[0].health = 100; S.players[0].state = STATE_ALIVE;   /* an immortal hero: measuring the pack */
            P.hero_hp_last = 100;
            bigo_run_tick(&P, &S, NULL, t);
            if (P.phase == BIGO_PHASE_OFFER) {
                if (getenv("BIGO_TRACE")) printf("   OFFER %us lvl %d: %s\n", (t - 2000) / 1000, P.level, bigo_run_item_name(P.choices[0]));
                bigo_run_choose(&P, 0, t); offers++;
            }
            if (k == 60 * 20 - 1) kills60 = P.kills;
            if (getenv("BIGO_TRACE") && k % 200 == 0) printf("   T %3us kills %d bugs %d/%d eaten %d\n", (t - 2000) / 1000, P.kills, P.bugs_spawned, P.bugs_killed, P.bug_meals);
            int n = count_zombies();
            if (n > max_alive) max_alive = n;
        }
        int carried = 0;
        for (int i = 0; i < BIGO_ITEM_COUNT; i++) carried += P.have[i] > 0;
        printf("   90 s at night: %d zombies at most, fired %d laser / %d rail / %d shell, %d bites, %d kills, level %d, %d offers, %d items\n",
               max_alive, P.shots[0], P.shots[1], P.shots[2], P.clone_bites, P.kills, P.level, offers, carried);
        printf("   %d kills by the first minute (the D2 build the founder played: 65 by 60 s, 81 by 90 s)\n", kills60);
        CHECK(P.kills >= 10, "the pack should kill steadily (%d kills)", P.kills);
        CHECK(kills60 <= 130, "the curve stays gentle: %d kills by 60 s (keep the first minute close to the 65 that was played)", kills60);
        CHECK(P.level >= 2 && offers >= 2, "levels and power-ups come (level %d, %d offers)", P.level, offers);
    }

    printf("== the pack is loud: 100 s in, a zombie out of sense range comes ==\n");
    {
        BigoRun L;
        fresh_world(10);
        t = 500000;
        bigo_run_start(&L, 3u, t, 0, NULL);
        bigo_run_choose(&L, 0, t);
        L.have[BIGO_ITEM_LASER] = 0;   /* a silent-weapon pack: only the noise matters */
        L.start_ms = t - 100000u;   /* 100 s into the run: the pack is heard 160 m out (60 m at the start) */
        int z = zombie_at(150.0f, 0.0f, t);
        float d0 = S.players[z].x;
        for (int k = 0; k < 20 * 12; k++) {
            t += 50;
            witness_ai_tick(&S, t); walk_engine(0.05f);
            S.players[0].health = 100; S.players[0].state = STATE_ALIVE; L.hero_hp_last = 100;
            bigo_run_tick(&L, &S, NULL, t);
        }
        CHECK(S.players[z].x < d0 - 40.0f, "the zombie 150 m out should have come, moved the engine's way (%.0f -> %.0f)", (double)d0, (double)S.players[z].x);
        printf("   a zombie 150 m out, beyond its 38 m sense range: %.0f -> %.0f m in 12 s\n", (double)d0, (double)S.players[z].x);
    }

    printf("== death ends the run ==\n");
    S.players[0].health = 0; S.players[0].state = STATE_DEAD;
    bigo_run_tick(&R, &S, NULL, t);
    CHECK(R.phase == BIGO_PHASE_DEAD && R.score > 0 && R.best_score >= R.score, "dead, scored (%d)", R.score);

    printf("== the pack fires when you do ==\n");
    {
        static BigoRun F;
        play_run(&F, 21u, t);
        PlayerState *h = &S.players[0];
        int z = zombie_at(30.0f, 0.0f, t); S.players[z].health = 100000;
        h->in_shoot = 0;
        unsigned ms = 0;
        for (; ms <= 10000; ms += 16) bigo_run_tick(&F, &S, NULL, t + ms);
        CHECK(F.shots[0] == 0 && S.players[z].health == 100000, "ten seconds with the trigger up: silent (%d)", F.shots[0]);
        h->in_shoot = 1; h->reload_timer = 30;
        for (int k = 0; k < 20; k++, ms += 16) bigo_run_tick(&F, &S, NULL, t + ms);
        CHECK(F.shots[0] == 0, "nor while you reload (%d)", F.shots[0]);
        h->reload_timer = 0;
        bigo_run_tick(&F, &S, NULL, t + ms); ms += 16;
        CHECK(F.shots[0] == 1, "you shoot, it shoots, at once (%d)", F.shots[0]);
        for (int k = 0; k < 55; k++, ms += 16) bigo_run_tick(&F, &S, NULL, t + ms);
        CHECK(F.shots[0] == 1, "having sat ready does not buy a second shot early (%d)", F.shots[0]);
        for (int k = 0; k < 260; k++, ms += 16) bigo_run_tick(&F, &S, NULL, t + ms);
        CHECK(F.shots[0] == 6, "held for 5 s: once a second (%d)", F.shots[0]);
        h->in_shoot = 0;
        BuggyState *b = &S.buggies[0];
        memset(b, 0, sizeof *b); b->active = 1; b->rally = b->susp = 1; b->health = 300; b->occupant_player_id = 0;
        h->in_vehicle = 1; h->vehicle_type = VEH_BUGGY;
        int was = F.shots[0];
        for (int k = 0; k < 313; k++, ms += 16) bigo_run_tick(&F, &S, NULL, t + ms);
        CHECK(F.shots[0] - was >= 4, "at the wheel it fires by itself (%d in 5 s)", F.shots[0] - was);
        bigo_run_toggle_quiet(&F, t + ms); was = F.shots[0];
        for (int k = 0; k < 200; k++, ms += 16) bigo_run_tick(&F, &S, NULL, t + ms);
        CHECK(F.shots[0] == was, "unless H has it quiet");
        b->active = 0;
    }

    printf("== shield packs, the queue mode's ==\n");
    {
        static BigoRun D;
        play_run(&D, 33u, t);
        PlayerState *h = &S.players[0];
        h->in_shoot = 0; h->shield = 100;
        CHECK(shield_packs_active_count() == 0, "a run starts with none");
        unsigned ms = 16;
        for (int k = 0; k < 1500; k++) {   /* 1500 zombies, one at a time, far off */
            int z = zombie_at(70.0f + (float)(k % 7), 0.0f, t + ms);
            bigo_run_tick(&D, &S, NULL, t + (ms += 16));
            S.players[z].health = 0; S.players[z].state = STATE_DEAD;
            bigo_run_tick(&D, &S, NULL, t + (ms += 16));
            S.players[z].active = 0;
            D.xp = 0;   /* no level-up: it would pause the run */
            if (k % 40 == 0) witness_ai_reset(3u, 0);
        }
        printf("   %d packs from %d kills, %d on the ground\n", D.packs_dropped, D.kills, shield_packs_active_count());
        CHECK(D.kills >= 1500 && D.packs_dropped >= 35 && D.packs_dropped <= 90, "about 4 in 100 leave one (%d of %d)", D.packs_dropped, D.kills);
        CHECK(shield_packs_active_count() == SHIELD_PACK_MAX, "the pool holds at its limit");
        shield_packs_reset();
        shield_packs_drop(1.0f, 0.0f, 0.0f, 0, 0);
        bigo_run_tick(&D, &S, NULL, t + (ms += 16));
        CHECK(D.packs_taken == 0 && shield_packs_active_count() == 1, "a full shield leaves it lying");
        h->shield = 10; shield_regen_note_damage(h, t + ms);
        bigo_run_tick(&D, &S, NULL, t + (ms += 16));
        CHECK(D.packs_taken == 1 && h->shield == 100 && shield_packs_active_count() == 0, "a hurt one takes it: full (%d)", h->shield);
        shield_regen_tick(h, t + ms + 16u);
        CHECK(h->shield == 100, "and it stays full after the regen tick (%d)", h->shield);
        h->shield = 0; h->state = STATE_DEAD;
        shield_packs_drop(1.0f, 0.0f, 0.0f, 0, 0);
        bigo_run_tick(&D, &S, NULL, t + (ms += 16));
        CHECK(shield_packs_active_count() == 1, "the dead take nothing");
    }

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
