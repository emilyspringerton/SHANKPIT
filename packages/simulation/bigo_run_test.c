/* bigo_run_test.c -- `make test-bigo-run`: BIG_O's run, headless, against real witness_ai zombies.
 *
 *   - a run opens on the Ultimate draft, paused; a choice starts the city;
 *   - the backpack is what the founder played: a Pulse Laser, 105 at the nearest zombie within 110 m, once a second; three
 *     weapons on their own clocks, ten power-ups that do what they say, the vat's clones and the Crypt's risen;
 *   - every power does what it says AND costs what it says, on top of whatever parts you carry;
 *   - the strains: the mix, their bodies, what their bites do; the harvest and what each splice does in you; a climber goes
 *     up the wall after you, and tears in where you are;
 *   - the rocket launcher is locked until you find one;
 *   - Giant Zombie Bugs come in the second minute, minded by the PARENA bug network: they hunt you, eat the horde, molt
 *     to the next instar on the run's clock, and pay out when killed;
 *   - kills give XP and Flow; a level pauses the world on three parts, every fifth level and every shrine on two powers beside
 *     a part; what is maxed or held is not offered;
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
static TBox boxes[2];   /* 0 is the engine's dummy; 1 is a wall when a test puts one up */
static int map_cb(const void **b) { *b = boxes; return 2; }
static int g_claws;
static void claw_cb(int sc, float x, float y, float z, float nx, float ny, float nz, int dmg) { (void)sc; (void)x; (void)y; (void)z; (void)nx; (void)ny; (void)nz; if (dmg > 0) g_claws++; }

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

static int vat_n(const BigoRun *r) { int n = 0; for (int k = 0; k < BIGO_CLONES_MAX; k++) n += r->clones[k].active && r->clones[k].kind == BIGO_ALLY_VAT; return n; }

/* a run in PLAY at t with a hero at the origin, no zombies */
static void play_run(BigoRun *r, unsigned seed, unsigned t) {
    fresh_world(10);
    bigo_run_start(r, seed, t, 0, NULL);
    bigo_run_choose(r, 0, t);
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) r->rivals[k].next_ms = 0xFFFFFFFFu;   /* no scientists here: bigo_rivals_test.c */
}

int main(void) {
    bigo_hounds_keep_in(1);      /* their dogs have a test of their own */
    witness_ai_set_map_hook(map_cb);
    unsigned t = 1000;

    printf("== a run opens on the draft ==\n");
    fresh_world(10);
    bigo_run_start(&R, 42u, t, 0, NULL);
    CHECK(R.phase == BIGO_PHASE_DRAFT && bigo_run_paused(&R) && R.choice_count == 3, "draft phase with three ultimates");
    CHECK(R.choices[0] != R.choices[1] && R.choices[1] != R.choices[2] && R.choices[0] != R.choices[2], "three distinct ultimates");
    {
        int held = 0;
        for (int i = 0; i < BIGO_CARD_COUNT; i++) held += R.have[i];
        CHECK(held == 0 && bigo_run_fight_card(&R) == -1, "you start as nobody: no powers");
        held = 0;
        for (int i = 0; i < BIGO_PART_COUNT; i++) held += R.part[i];
        CHECK(held == 1 && R.part[BIGO_PART_LASER] == 1, "the pack starts with a level 1 laser and nothing else");
    }
    CHECK(bigo_run_choose(&R, 1, t) && R.phase == BIGO_PHASE_PLAY && R.ult == R.choices[1], "drafting starts the run");

    printf("== the starting laser: 105 at the nearest within 110 m, once a second ==\n");
    {
        int near = zombie_at(30.0f, 0.0f, t), far = zombie_at(80.0f, 0.0f, t), out = zombie_at(-115.0f, 0.0f, t);
        S.players[near].health = 1000; S.players[far].health = 1000; S.players[out].health = 1000;
        bigo_run_tick(&R, &S, NULL, t + 500);
        CHECK(S.players[near].health == 1000, "nothing before the first second");
        bigo_run_tick(&R, &S, NULL, t + 1000);
        CHECK(R.shots[BIGO_SHOT_LASER] == 1, "one laser shot after one second (%d)", R.shots[BIGO_SHOT_LASER]);
        CHECK(S.players[near].health == 1000 - 105 && S.players[far].health == 1000, "the nearest took exactly 105 (near %d, far %d)",
              S.players[near].health, S.players[far].health);
        bigo_run_tick(&R, &S, NULL, t + 1999);
        CHECK(R.shots[BIGO_SHOT_LASER] == 1, "not again before 2 s");
        bigo_run_tick(&R, &S, NULL, t + 2000);
        CHECK(R.shots[BIGO_SHOT_LASER] == 2 && S.players[near].health == 1000 - 210, "again at 2 s (%d)", S.players[near].health);
        S.players[near].state = STATE_DEAD; S.players[far].state = STATE_DEAD;
        int before = R.shots[BIGO_SHOT_LASER];
        bigo_run_tick(&R, &S, NULL, t + 3000);
        CHECK(R.shots[BIGO_SHOT_LASER] == before && S.players[out].health == 1000, "115 m is out of reach");
        S.players[out].state = STATE_DEAD;
        int z = zombie_at(20.0f, 0.0f, t);   /* a 100 HP zombie: one pulse */
        int kills = R.kills;
        bigo_run_tick(&R, &S, NULL, t + 4000);
        bigo_run_tick(&R, &S, NULL, t + 4010);
        CHECK(S.players[z].state == STATE_DEAD && R.kills > kills, "one pulse, one kill");
        CHECK(R.flow > 0 && (R.xp > 0 || R.level > 0), "a kill gives XP and flow (kills %d xp %d flow %d)", R.kills, R.xp, R.flow);
        t += 13000;
    }

#define SETHP(n) for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) S.players[i].health = (n)
/* a trigger pull as the engine shows it: is_shooting jumps to 5 and the magazine drops by one */
#define SHOOT(r, ms) do { S.players[0].is_shooting = 0; bigo_run_tick(&(r), &S, NULL, (ms)); S.players[0].is_shooting = 5; \
        S.players[0].ammo[S.players[0].current_weapon]--; bigo_run_tick(&(r), &S, NULL, (ms) + 1u); } while (0)
    printf("== each weapon fires on its own ==\n");
    {
        static BigoRun W;
        play_run(&W, 21u, t);
        W.part[BIGO_PART_LASER] = 5;   /* three beams */
        int a = zombie_at(20.0f, 0.0f, t), b = zombie_at(-25.0f, 0.0f, t), c = zombie_at(0.0f, 30.0f, t), d = zombie_at(0.0f, -60.0f, t);
        for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) S.players[i].health = 1000;
        bigo_run_tick(&W, &S, NULL, t + 1000);
        CHECK(S.players[a].health < 1000 && S.players[b].health < 1000 && S.players[c].health < 1000 && S.players[d].health == 1000,
              "laser lv5: the three nearest, one beam each (%d %d %d / %d)", S.players[a].health, S.players[b].health,
              S.players[c].health, S.players[d].health);

        static BigoRun Q;   /* a railgun alone: a line of them, each taking less */
        play_run(&Q, 22u, t);
        Q.part[BIGO_PART_LASER] = 0; Q.part[BIGO_PART_RAIL] = 1;
        int r1 = zombie_at(30.0f, 0.0f, t), r2 = zombie_at(50.0f, 1.0f, t), r3 = zombie_at(70.0f, -1.0f, t), off = zombie_at(50.0f, 20.0f, t);
        for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) S.players[i].health = 1000;
        bigo_run_tick(&Q, &S, NULL, t + 1000);
        int h1 = 1000 - S.players[r1].health, h2 = 1000 - S.players[r2].health, h3 = 1000 - S.players[r3].health;
        CHECK(h1 == 240 && h2 == 192 && h3 > 0 && h3 < h2 && S.players[off].health == 1000,
              "the slug goes through the line, 0.8 each (%d %d %d, off the line %d)", h1, h2, h3, 1000 - S.players[off].health);
        bigo_run_tick(&Q, &S, NULL, t + 3000);
        CHECK(Q.shots[BIGO_PART_RAIL] == 1, "the railgun's clock is 3 s at level 1 (%d)", Q.shots[BIGO_PART_RAIL]);
        bigo_run_tick(&Q, &S, NULL, t + 4000);
        CHECK(Q.shots[BIGO_PART_RAIL] == 2, "... and again at 4 s");

        static BigoRun C;   /* a cannon alone: into the crowd, not the lone one */
        play_run(&C, 23u, t);
        C.part[BIGO_PART_LASER] = 0; C.part[BIGO_PART_CANNON] = 1;
        int lone = zombie_at(15.0f, 0.0f, t), m1 = zombie_at(-60.0f, 0.0f, t), m2 = zombie_at(-62.0f, 3.0f, t), m3 = zombie_at(-70.0f, -4.0f, t);
        for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) S.players[i].health = 1000;
        bigo_run_tick(&C, &S, NULL, t + 1000);
        CHECK(S.players[lone].health == 1000 && S.players[m1].health <= 1000 - 140 && S.players[m2].health < 1000 &&
              S.players[m3].health < 1000, "the shell lands in the crowd (lone %d, crowd %d %d %d)", S.players[lone].health,
              S.players[m1].health, S.players[m2].health, S.players[m3].health);
    }

    printf("== the power-ups do what the cards say ==\n");
    {
        static BigoRun G;
        play_run(&G, 31u, t);
        G.part[BIGO_PART_GENERATOR] = 2;   /* +24% */
        int z = zombie_at(20.0f, 0.0f, t);
        S.players[z].health = 1000;
        bigo_run_tick(&G, &S, NULL, t + 1000);
        CHECK(1000 - S.players[z].health == 130, "Generator lv2: the laser hits 130 (%d)", 1000 - S.players[z].health);

        static BigoRun A;   /* Amplifier lv2: the laser's 1 s clock is 840 ms */
        play_run(&A, 32u, t);
        A.part[BIGO_PART_AMPLIFIER] = 2;
        z = zombie_at(20.0f, 0.0f, t);
        S.players[z].health = 100000;
        for (unsigned ms = 0; ms <= 10000; ms += 10) bigo_run_tick(&A, &S, NULL, t + ms);
        CHECK(A.shots[BIGO_PART_LASER] == 11, "Amplifier lv2: 11 pulses in 10 s, not 10 (%d)", A.shots[BIGO_PART_LASER]);

        static BigoRun T;   /* Titanium Beam lv1: 110% reach, 121 m */
        play_run(&T, 33u, t);
        T.part[BIGO_PART_TITANIUM] = 1;
        z = zombie_at(118.0f, 0.0f, t);
        S.players[z].health = 1000;
        bigo_run_tick(&T, &S, NULL, t + 1000);
        CHECK(S.players[z].health < 1000, "Titanium: a zombie 118 m out is in reach");

        static BigoRun B;   /* Bulwark lv2: 24% of a hit turned aside */
        play_run(&B, 34u, t);
        B.part[BIGO_PART_BULWARK] = 2;
        S.players[0].health = 100; B.hero_hp_last = 100;
        bigo_run_tick(&B, &S, NULL, t + 100);
        S.players[0].health -= 25;
        bigo_run_tick(&B, &S, NULL, t + 200);
        CHECK(S.players[0].health == 81, "Bulwark: a 25 hit costs 19 (%d)", 100 - S.players[0].health);

        static BigoRun M;   /* Mender lv3: 3 a second */
        play_run(&M, 35u, t);
        M.part[BIGO_PART_MENDER] = 3;
        S.players[0].health = 50; M.hero_hp_last = 50;
        for (unsigned ms = 0; ms <= 5000; ms += 50) bigo_run_tick(&M, &S, NULL, t + ms);
        CHECK(S.players[0].health == 65, "Mender lv3: +15 in 5 s (%d)", S.players[0].health);

        static BigoRun K;   /* Cryo-Vent: what the laser hits walks slower */
        play_run(&K, 36u, t);
        K.part[BIGO_PART_CRYO] = 2;   /* 20% slower */
        z = zombie_at(40.0f, 0.0f, t);
        S.players[z].health = 100000;
        bigo_run_tick(&K, &S, NULL, t + 1000);   /* hit: chilled */
        float x0 = S.players[z].x;
        S.players[z].x -= 5.0f;                  /* the world walks it 5 m */
        bigo_run_tick(&K, &S, NULL, t + 1050);
        CHECK(fabsf((x0 - S.players[z].x) - 4.0f) < 0.01f, "Cryo-Vent lv2: 5 m walked, 4 m covered (%.2f)", (double)(x0 - S.players[z].x));

        static BigoRun Y;   /* Battery lv2 + Aether lv1: a shambler kill gives 1.5x Flow and 1.15x XP, the fractions carried */
        play_run(&Y, 37u, t);
        Y.part[BIGO_PART_BATTERY] = 2; Y.part[BIGO_PART_AETHER] = 1;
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
        static BigoRun V;
        play_run(&V, 41u, t);
        V.part[BIGO_PART_LASER] = 0;   /* only the clone fights */
        V.part[BIGO_PART_CLONE_VAT] = 1;
        bigo_run_tick(&V, &S, NULL, t + 10);
        CHECK(vat_n(&V) == 1, "one clone (%d)", vat_n(&V));
        S.players[0].x = 30.0f;   /* walk away: it follows */
        for (unsigned ms = 20; ms < 4000; ms += 50) bigo_run_tick(&V, &S, NULL, t + ms);
        float dx = V.clones[0].x - S.players[0].x, dz = V.clones[0].z - S.players[0].z;
        CHECK(dx * dx + dz * dz < 9.0f * 9.0f, "it keeps to your side (%.1f m)", (double)sqrtf(dx * dx + dz * dz));
        int z = zombie_at(55.0f, 0.0f, t), far = zombie_at(30.0f, 80.0f, t);
        S.players[z].health = 400; S.players[far].health = 400;
        for (unsigned ms = 4000; ms < 9000; ms += 50) bigo_run_tick(&V, &S, NULL, t + ms);
        CHECK(V.clone_bites >= 3 && S.players[z].health < 400 && S.players[far].health == 400,
              "it bites what comes near you, not what is far (%d bites, near %d, far %d)", V.clone_bites, S.players[z].health, S.players[far].health);
        V.part[BIGO_PART_CLONE_VAT] = 3;
        bigo_run_tick(&V, &S, NULL, t + 9100);
        CHECK(vat_n(&V) == 3, "a level, a clone: three at lv3 (%d)", vat_n(&V));
        t += 10000;
    }

    printf("== the Crypt: the dead rise, yours; the horde bites back ==\n");
    {
        static BigoRun Y;
        play_run(&Y, 61u, t);
        Y.part[BIGO_PART_CRYPT] = 5;   /* 50%, ten at once */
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

        static BigoRun V;   /* a clone in a crowd is bitten down, and the vat grows it back */
        play_run(&V, 62u, t);
        V.part[BIGO_PART_LASER] = 0; V.part[BIGO_PART_CLONE_VAT] = 1;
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
        CHECK(vat_n(&V) == 1, "the vat regrew it (%d)", vat_n(&V));
        t += 30000;
    }

    printf("== how you FIGHT ==\n");
    {
        PlayerState *h = &S.players[0];
        static BigoRun Q;   /* LAST ROUND */
        play_run(&Q, 23u, t);
        h->current_weapon = WPN_MAGNUM; h->ammo[WPN_MAGNUM] = 3; h->yaw = 0.0f;   /* looking down -z */
        bigo_run_give(&Q, BIGO_CARD_LAST_ROUND);
        int m1 = zombie_at(0.0f, -60.0f, t), m2 = zombie_at(3.0f, -62.0f, t), lone = zombie_at(0.0f, 15.0f, t);
        SETHP(1000);
        SHOOT(Q, t + 1500); SHOOT(Q, t + 2500);
        CHECK(Q.shots[BIGO_SHOT_SHELL] == 0 && Q.shots[BIGO_SHOT_LASER] == 0 && S.players[lone].health == 1000, "two bullets: nothing, and no laser");
        SHOOT(Q, t + 3500);
        CHECK(Q.shots[BIGO_SHOT_SHELL] == 1 && S.players[m1].health <= 740 && S.players[m2].health < 1000 && S.players[lone].health == 1000,
              "the last one is a shell, where you aim (%d %d, behind you %d)", S.players[m1].health, S.players[m2].health, S.players[lone].health);

        static BigoRun D;   /* DEADEYE */
        play_run(&D, 24u, t);
        h->current_weapon = WPN_MAGNUM; h->ammo[WPN_MAGNUM] = 8; h->yaw = 0.0f; h->in_shoot = 0;
        bigo_run_give(&D, BIGO_CARD_DEADEYE);
        int r1 = zombie_at(0.0f, -30.0f, t), r2 = zombie_at(1.0f, -50.0f, t), off = zombie_at(20.0f, -50.0f, t);
        SETHP(1000);
        h->vx = 0.5f;
        for (unsigned ms = 0; ms < 1500; ms += 16) bigo_run_tick(&D, &S, NULL, t + ms);
        SHOOT(D, t + 1500);
        CHECK(S.players[r1].health == 1000 && D.shots[0] == 0, "moving: silent");
        h->vx = 0.0f;
        for (unsigned ms = 1600; ms < 2500; ms += 16) bigo_run_tick(&D, &S, NULL, t + ms);
        SHOOT(D, t + 2500);
        CHECK(S.players[r1].health == 700 && S.players[r2].health == 760 && S.players[off].health == 1000,
              "stood still: a slug through the line, 0.8 each (%d %d, off it %d)", S.players[r1].health, S.players[r2].health, S.players[off].health);

        play_run(&Q, 23u, t);   /* the price is the laser, not the pack */
        h->current_weapon = WPN_MAGNUM; h->ammo[WPN_MAGNUM] = 8; h->in_shoot = 1;
        bigo_run_give(&Q, BIGO_CARD_LAST_ROUND);
        Q.part[BIGO_PART_RAIL] = 1;
        m1 = zombie_at(0.0f, -60.0f, t); SETHP(1000);
        bigo_run_tick(&Q, &S, NULL, t + 1500);
        CHECK(Q.shots[BIGO_SHOT_LASER] == 0 && Q.shots[BIGO_SHOT_SLUG] == 1 && S.players[m1].health == 760, "LAST ROUND keeps the railgun (%d)", S.players[m1].health);
        play_run(&Q, 23u, t);
        bigo_run_give(&Q, BIGO_CARD_DEADEYE);
        Q.part[BIGO_PART_RAIL] = 1;
        m1 = zombie_at(0.0f, -60.0f, t); SETHP(1000);
        h->vx = 0.5f; bigo_run_tick(&Q, &S, NULL, t + 1500);
        CHECK(S.players[m1].health == 1000, "DEADEYE, moving: the railgun is silent too");
        h->vx = 0.0f; bigo_run_tick(&Q, &S, NULL, t + 1600);
        CHECK(S.players[m1].health == 760, "...and speaks when you stand");

        static BigoRun K;   /* SHARK */
        play_run(&K, 25u, t);
        bigo_run_give(&K, BIGO_CARD_SHARK);
        CHECK(!K.have[BIGO_CARD_DEADEYE] && bigo_run_fight_card(&K) == BIGO_CARD_SHARK, "holding it");
        zombie_at(20.0f, 0.0f, t); SETHP(100000);
        S.players[0].vx = 0.2f;
        for (unsigned ms = 0; ms <= 6000; ms += 10) bigo_run_tick(&K, &S, NULL, t + ms);
        CHECK(K.shots[0] == 0, "at a walk: nothing (%d)", K.shots[0]);
        S.players[0].vx = 0.9f;
        for (unsigned ms = 6000; ms <= 12000; ms += 10) bigo_run_tick(&K, &S, NULL, t + ms);
        CHECK(K.shots[0] >= 16 && K.shots[0] <= 20, "at a run: three a second (%d in 6 s)", K.shots[0]);
        S.players[0].vx = 0.0f;
        bigo_run_give(&K, BIGO_CARD_BUTCHER);
        CHECK(!K.have[BIGO_CARD_SHARK], "you fight one way at a time: the new one replaces it");

        static BigoRun B;   /* BUTCHER */
        play_run(&B, 26u, t);
        bigo_run_give(&B, BIGO_CARD_BUTCHER);
        h->health = 50; h->current_weapon = WPN_MAGNUM; h->ammo[WPN_MAGNUM] = 1; h->reload_timer = 20;
        int z = zombie_at(60.0f, 0.0f, t); SETHP(100000);
        bigo_run_tick(&B, &S, NULL, t + 1000);
        CHECK(B.shots[0] == 0, "60 m is out of its reach");
        S.players[z].health = 0; S.players[z].state = STATE_DEAD;
        bigo_run_tick(&B, &S, NULL, t + 1010);
        CHECK(h->health == 50 && h->ammo[WPN_MAGNUM] == 1, "a far kill gives nothing");
        z = zombie_at(8.0f, 0.0f, t); S.players[z].health = 100000;
        bigo_run_tick(&B, &S, NULL, t + 1020);
        S.players[z].health = 0; S.players[z].state = STATE_DEAD;
        bigo_run_tick(&B, &S, NULL, t + 1030);
        CHECK(h->health == 58 && h->ammo[WPN_MAGNUM] == 8 && h->reload_timer == 0, "a kill at arm's reach: +8, a full gun (%d hp, %d rounds)", h->health, h->ammo[WPN_MAGNUM]);
    }

    printf("== how you SURVIVE ==\n");
    {
        PlayerState *h = &S.players[0];
        static BigoRun B;   /* BORROWED TIME */
        for (int win = 1; win >= 0; win--) {
            play_run(&B, 31u, t);
            h->in_shoot = 0;
            bigo_run_give(&B, BIGO_CARD_BORROWED_TIME);
            bigo_run_tick(&B, &S, NULL, t + 100);
            h->health = 0; h->state = STATE_DEAD;
            bigo_run_tick(&B, &S, NULL, t + 200);
            CHECK(B.phase == BIGO_PHASE_PLAY && h->state != STATE_DEAD && B.borrowed_until_ms, "death waits");
            for (int k = 0; k < (win ? 4 : 3); k++) {
                int z = zombie_at(20.0f, (float)k, t);
                bigo_run_tick(&B, &S, NULL, t + 300u + (unsigned)k * 40u);
                S.players[z].health = 0; S.players[z].state = STATE_DEAD;
                h->health = 0; h->state = STATE_DEAD;   /* they keep biting */
                bigo_run_tick(&B, &S, NULL, t + 320u + (unsigned)k * 40u);
            }
            bigo_run_tick(&B, &S, NULL, t + 600);
            if (win) CHECK(!B.borrowed_until_ms && h->health == 80 && B.max_hp == 80, "four kills: it lets go, and keeps 20 (%d of %d)", h->health, B.max_hp);
            else {
                CHECK(B.borrowed_until_ms && h->health == 1, "three are not enough");
                bigo_run_tick(&B, &S, NULL, t + 6300);
                CHECK(B.phase == BIGO_PHASE_DEAD, "time is up");
            }
        }

        static BigoRun K;   /* BREAKER */
        play_run(&K, 32u, t);
        h->in_shoot = 0; h->shield = 40;
        bigo_run_give(&K, BIGO_CARD_BREAKER);
        int near = zombie_at(15.0f, 0.0f, t), far = zombie_at(60.0f, 0.0f, t); SETHP(5000);
        bigo_run_tick(&K, &S, NULL, t + 100);
        CHECK(S.players[near].health == 5000, "whole: nothing yet");
        h->shield = 0;
        bigo_run_tick(&K, &S, NULL, t + 200);
        CHECK(S.players[near].health < 5000 && S.players[near].vx > 0.0f && S.players[far].health == 5000, "it breaks: a blast and a shove (%d, far %d)", S.players[near].health, S.players[far].health);
        for (unsigned ms = 200; ms < 9000; ms += 50) { bigo_run_tick(&K, &S, NULL, t + ms); shield_regen_tick(h, t + ms); }
        CHECK(h->shield == 0, "it does not recharge (%d)", h->shield);
        K.breaker_kills = 10;
        bigo_run_tick(&K, &S, NULL, t + 9100);
        CHECK(h->shield == 100, "ten kills bring it back (%d)", h->shield);

        static BigoRun P;   /* BLOOD PRICE */
        play_run(&P, 33u, t);
        CHECK(!bigo_run_fire_ultimate(&P, &S, 0.0f, t + 2000), "no Flow, no card: nothing");
        bigo_run_give(&P, BIGO_CARD_BLOOD_PRICE);
        P.ult = BIGO_ULT_REQUIEM;
        CHECK(bigo_run_fire_ultimate(&P, &S, 0.0f, t + 2000) && h->health == 65, "Q for 35 health (%d)", h->health);
        CHECK(!bigo_run_fire_ultimate(&P, &S, 0.0f, t + 2100), "not twice in a heartbeat");
        h->health = 30;
        CHECK(!bigo_run_fire_ultimate(&P, &S, 0.0f, t + 9000) && h->health == 30, "never the last of it");

        static BigoRun C;   /* COLD BLOOD */
        play_run(&C, 34u, t);
        h->in_shoot = 0;
        bigo_run_give(&C, BIGO_CARD_COLD_BLOOD);
        int zz[6];
        for (int k = 0; k < 6; k++) zz[k] = zombie_at(25.0f + (float)k, 0.0f, t);
        SETHP(5000);
        bigo_run_tick(&C, &S, NULL, t + 1000);
        CHECK(!C.ambush, "not yet");
        bigo_run_tick(&C, &S, NULL, t + 3100);
        CHECK(C.ambush, "three quiet seconds: the ambush is ready");
        h->in_shoot = 1;
        bigo_run_tick(&C, &S, NULL, t + 3200);
        int hit = 0;
        for (int k = 0; k < 6; k++) hit += S.players[zz[k]].health <= 5000 - 315;
        CHECK(hit == 6 && !C.ambush, "the ambush: all six, three times as hard (%d)", hit);
        h->in_shoot = 0; h->health = 100;
        bigo_run_tick(&C, &S, NULL, t + 6500);
        CHECK(C.ambush, "ready again");
        int coming = 0;   /* nobody moves the bodies here: do they set off? */
        for (int k = 0; k < 40; k++) {
            witness_ai_tick(&S, t + 6500u + (unsigned)k * 50u);
            for (int q = 0; q < 6; q++) {
                const PlayerState *z = &S.players[zz[q]];
                float off = fabsf(remainderf(z->yaw - witness_ai_bearing(z, h->x - z->x, h->z - z->z), 360.0f));
                if (z->in_fwd > 0.0f && off < 20.0f) coming |= 1 << q;
            }
        }
        CHECK(coming == 63, "holding your fire hides you from nobody: all six come (%d)", coming);
    }

    printf("== what you ARE to the city ==\n");
    {
        PlayerState *h = &S.players[0];
        static BigoRun G;   /* GRAVEDIGGER */
        play_run(&G, 41u, t);
        h->in_shoot = 0; G.xp = -1000000;
        bigo_run_give(&G, BIGO_CARD_GRAVEDIGGER);
        for (int k = 0; k < 11; k++) {
            int z = zombie_at(60.0f, (float)k, t);
            bigo_run_tick(&G, &S, NULL, t + 10u + (unsigned)k * 20u);
            S.players[z].health = 0; S.players[z].state = STATE_DEAD;
            bigo_run_tick(&G, &S, NULL, t + 20u + (unsigned)k * 20u);
        }
        CHECK(G.risen == 2, "every fifth: two of eleven (%d)", G.risen);
        int mark = zombie_at(0.0f, -90.0f, t); S.players[mark].health = 5000;
        h->yaw = 0.0f; h->in_shoot = 1; for (int w = 0; w < BIGO_WEAPONS; w++) G.next_fire_ms[w] = 0xFFFFFFFFu;   /* the walkers, not the pack */
        for (unsigned ms = 300; ms < 9000; ms += 50) { bigo_run_tick(&G, &S, NULL, t + ms); if (ms > 8000) h->in_shoot = 0; }
        CHECK(S.players[mark].health < 5000 && G.clone_bites > 0, "what you shoot at, they go for, 90 m out (%d bites)", G.clone_bites);
        for (int k = 0; k < 8; k++) { int z = zombie_at(500.0f, 0.0f, t); S.players[z].health = 100000; }
        int up = 1; unsigned ms = 9000;
        for (; ms < 40000 && up; ms += 50) {
            up = 0;
            for (int k = 0; k < BIGO_CLONES_MAX; k++) if (G.clones[k].active) {
                up++;
                for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active) { S.players[i].x = G.clones[k].x + 1.0f; S.players[i].z = G.clones[k].z; }
            }
            bigo_run_tick(&G, &S, NULL, t + ms);
        }
        CHECK(!up, "a crowd bites them down (%u ms)", ms);

        static BigoRun P;   /* PUBLIC ENEMY */
        play_run(&P, 42u, t);
        bigo_run_give(&P, BIGO_CARD_PUBLIC_ENEMY);
        for (int k = 0; k < 2; k++) witness_ai_spawn_the_men(&S, ZONE_PUBLIC, 85, 15, -40.0f, 0.0f, (float)k * 6.0f, t);
        bigo_run_tick(&P, &S, NULL, t + 50);   /* two of The Men are here */
        int zz[4], hit = 0;
        for (int k = 0; k < 4; k++) zz[k] = zombie_at(20.0f + (float)k, 0.0f, t);
        SETHP(5000);
        P.shots[0] = 0; P.next_public_ms = 0;
        bigo_run_tick(&P, &S, NULL, t + 100);
        for (int k = 0; k < 4; k++) hit += S.players[zz[k]].health < 5000;
        CHECK(P.men_on == 2 && hit == 2, "two of The Men, two beams of its own (%d, %d)", P.men_on, hit);

        static BigoRun W;   /* GETAWAY, on foot */
        play_run(&W, 43u, t);
        h->in_shoot = 0;
        bigo_run_give(&W, BIGO_CARD_GETAWAY);
        W.held_ms = W.bleed_ms = t;
        for (unsigned q = 0; q <= 20100; q += 50) bigo_run_tick(&W, &S, NULL, t + q);
        CHECK(h->health == 90, "on foot: one every two seconds (%d)", h->health);
        h->health = 25;
        for (unsigned q = 20200; q <= 40100; q += 50) bigo_run_tick(&W, &S, NULL, t + q);
        CHECK(h->health == 25, "down to 25, never the rest (%d)", h->health);

        static BigoRun M;   /* METEOR */
        play_run(&M, 44u, t);
        bigo_run_give(&M, BIGO_CARD_METEOR);
        int near = zombie_at(10.0f, 0.0f, t), far = zombie_at(70.0f, 0.0f, t); SETHP(5000);
        h->on_ground = 0; h->y = 45.0f;
        bigo_run_tick(&M, &S, NULL, t + 100);
        for (unsigned q = 200; q < 2500; q += 100) bigo_run_tick(&M, &S, NULL, t + q);
        CHECK(M.shots[0] == 0, "in the air the pack is silent");
        h->y = 0.0f; h->on_ground = 1; h->in_shoot = 0;
        bigo_run_tick(&M, &S, NULL, t + 2600);
        CHECK(5000 - S.players[near].health == 360 && S.players[far].health == 5000, "45 m down: 360 to all near (%d, far %d)", 5000 - S.players[near].health, 5000 - S.players[far].health);
    }
    t += 100000;

    printf("== the strains ==\n");
    {
        PlayerState *h = &S.players[0];
        static BigoRun Z;
        play_run(&Z, 51u, t);
        h->in_shoot = 0; Z.start_ms = t - 100000u;   /* 100 s in: 40% of them */
        bigo_run_tick(&Z, &S, NULL, t);
        int n[BIGO_STRAINS] = { 0 }, total = 0, titan = 0, jitter = 0;
        for (int k = 0; k < 1200; k++) {
            int z = witness_ai_spawn_zombie(&S, 300.0f, 0.0f, 0.0f, t + (unsigned)k * 37u);
            if (z <= 0) { witness_ai_reset(3u, 0); for (int i = 1; i < MAX_CLIENTS; i++) S.players[i].active = 0; bigo_run_tick(&Z, &S, NULL, t); continue; }
            int g = witness_ai_zombie_strain(z);
            ZombieProfile p, plain;
            witness_ai_zombie_profile(z, &p);
            zombie_taxonomy_profile(&plain, p.cls, p.level);
            if (g == BIGO_STRAIN_TITAN) titan |= p.max_health == plain.max_health * 4 && S.players[z].health == p.max_health && S.players[z].body_scale > 1.7f ? 1 : 2;
            if (g == BIGO_STRAIN_JITTER) jitter |= p.move_permille == plain.move_permille * 175 / 100 ? 1 : 2;
            n[g]++; total++;
        }
        printf("   of %d: %d plain, %d frost, %d rot, %d jitter, %d titan, %d climber\n", total, n[0], n[1], n[2], n[3], n[4], n[5]);
        CHECK(n[0] > total * 52 / 100 && n[0] < total * 68 / 100 && n[1] > 0 && n[2] > 0 && n[3] > 0 && n[4] > 0 && n[5] > 0, "two in five, all five strains");
        CHECK(titan == 1 && jitter == 1, "a titan is four times the body, a jitter 1.75 times the pace");
        witness_ai_reset(3u, 0);
        for (int i = 1; i < MAX_CLIENTS; i++) S.players[i].active = 0;
        int z = witness_ai_spawn_zombie(&S, 10.0f, 0.0f, 0.0f, t);
        CHECK(witness_ai_zombie_strain(z) == 0, "no other mode has them: a reset clears them");

        /* bites: the real melee, whichever strain comes up */
        for (int want = BIGO_STRAIN_FROST; want <= BIGO_STRAIN_ROT; want++) {
            play_run(&Z, 52u, t);
            h->in_shoot = 0; Z.start_ms = t - 200000u;
            bigo_run_tick(&Z, &S, NULL, t);
            int b = witness_ai_spawn_zombie(&S, 1.0f, 0.0f, 0.0f, t);
            witness_ai_set_zombie_strain(&S, b, want);
            CHECK(b > 0 && witness_ai_zombie_strain(b) == want, "a %s", bigo_run_strain_name(want));
            witness_ai_force_zombie_mood(b, ZOMBIE_MOOD_HUNTING);
            unsigned ms = 50;
            for (; ms < 6000 && Z.frost_until_ms == 0 && Z.rot_until_ms == 0; ms += 50) { witness_ai_tick(&S, t + 30000u + ms); bigo_run_tick(&Z, &S, NULL, t + ms); }
            CHECK(want == BIGO_STRAIN_FROST ? Z.frost_until_ms > 0 && !Z.rot_until_ms : Z.rot_until_ms > 0 && !Z.frost_until_ms, "its bite does its own thing");
            S.players[b].active = 0; witness_ai_reset(3u, 0);
            h->health = 60; h->state = STATE_ALIVE; h->shield = 50; Z.hero_hp_last = 60;
            float x0 = h->x;
            h->x += 0.5f;
            bigo_run_tick(&Z, &S, NULL, t + ms);
            if (want == BIGO_STRAIN_FROST) CHECK(fabsf(h->x - x0 - 0.3f) < 0.01f, "slowed: half a metre walked, 0.3 covered (%.2f)", (double)(h->x - x0));
            for (unsigned q = 0; q < 6000; q += 50) bigo_run_tick(&Z, &S, NULL, t + ms + q);
            if (want == BIGO_STRAIN_ROT) CHECK(h->health >= 49 && h->health <= 51 && h->shield >= 50, "it rots about ten off you, through the shield (%d)", h->health);
            else CHECK(h->health == 60, "a cold bite is only cold (%d)", h->health);
        }
    }

    printf("== the harvest ==\n");
    {
        PlayerState *h = &S.players[0];
        static BigoRun H;
        for (int k = 1; k < BIGO_STRAINS; k++) {
            play_run(&H, 53u, t);
            h->in_shoot = 0;
            for (int i = 0; i < 3; i++) H.strands[i] = (BigoStrand){ k, 1.0f, 0.0f, 0.0f, t + 20000u };
            H.strands[5] = (BigoStrand){ k, 30.0f, 0.0f, 0.0f, t + 20000u };
            bigo_run_tick(&H, &S, NULL, t + 16);
            CHECK(H.harvested[k] == 3 && H.spliced[k] == 1 && H.dna[k] == 0 && H.strands[5].strain == k && bigo_run_dna_need(&H, k) == 6,
                  "%s: three strands, spliced; the far one lies there", bigo_run_strain_name(k));
            int z = zombie_at(20.0f, 0.0f, t); S.players[z].health = 5000;
            if (k == BIGO_STRAIN_TITAN) CHECK(H.max_hp == 120, "more of you (%d)", H.max_hp);
            if (k == BIGO_STRAIN_JITTER) { float x0 = h->x; h->x += 0.5f; bigo_run_tick(&H, &S, NULL, t + 32); CHECK(fabsf(h->x - x0 - 0.54f) < 0.01f, "8%% faster (%.3f)", (double)(h->x - x0)); }
            if (k == BIGO_STRAIN_FROST || k == BIGO_STRAIN_ROT) {
                h->in_shoot = 1;
                bigo_run_tick(&H, &S, NULL, t + 1010);
                CHECK(S.players[z].health == 5000 - 105 || (k == BIGO_STRAIN_ROT && S.players[z].health == 5000 - 105 - 12), "the laser hits (%d)", S.players[z].health);
                h->in_shoot = 0;
                float x0 = S.players[z].x;
                S.players[z].x -= 1.0f;
                bigo_run_tick(&H, &S, NULL, t + 1026);
                if (k == BIGO_STRAIN_FROST) CHECK(fabsf(x0 - S.players[z].x - 0.65f) < 0.01f, "35%% slower (%.2f)", (double)(x0 - S.players[z].x));
                for (unsigned q = 1100; q < 6000; q += 100) bigo_run_tick(&H, &S, NULL, t + q);
                if (k == BIGO_STRAIN_ROT) CHECK(S.players[z].health <= 4895 - 24 && S.players[z].health >= 4895 - 48, "and it rots (%d)", 4895 - S.players[z].health);
            }
            if (k == BIGO_STRAIN_CLIMBER) {
                boxes[1] = (TBox){ 0.0f, 20.0f, -4.0f, 40.0f, 40.0f, 4.0f };   /* a wall 2 m ahead */
                h->yaw = 0.0f; h->on_ground = 0; h->in_jump = 1; h->vy = 0.0f; h->z = 0.0f;
                bigo_run_tick(&H, &S, NULL, t + 100);
                CHECK(h->vy > 0.3f, "jump held at a wall: up it (%.2f)", (double)h->vy);
                for (unsigned q = 116; q < 2000; q += 16) { h->vy = 0.0f; bigo_run_tick(&H, &S, NULL, t + q); }
                CHECK(h->vy == 0.0f, "not for ever");
                h->in_jump = 0; h->on_ground = 1;
                memset(&boxes[1], 0, sizeof boxes[1]);
            }
        }
        play_run(&H, 54u, t);   /* a dead strain leaves its strand */
        h->in_shoot = 0;
        int z = zombie_at(40.0f, 0.0f, t);
        bigo_run_tick(&H, &S, NULL, t + 16);
        H.strain_of[z] = BIGO_STRAIN_ROT;
        S.players[z].health = 0; S.players[z].state = STATE_DEAD;
        bigo_run_tick(&H, &S, NULL, t + 32);
        CHECK(H.strands[0].strain == BIGO_STRAIN_ROT, "it drops where it fell");
        bigo_run_tick(&H, &S, NULL, t + 26000);
        CHECK(H.strands[0].strain == 0, "and spoils");
    }

    printf("== a climber comes up after you ==\n");
    {
        PlayerState *h = &S.players[0];
        static BigoRun Z;
        play_run(&Z, 55u, t);
        h->in_shoot = 0; Z.start_ms = t - 200000u;
        bigo_run_tick(&Z, &S, NULL, t);
        int c = witness_ai_spawn_zombie(&S, 25.0f, 0.0f, 0.0f, t);
        witness_ai_set_zombie_strain(&S, c, BIGO_STRAIN_CLIMBER);
        CHECK(c > 0, "found one");
        boxes[1] = (TBox){ 0.0f, 15.0f, 0.0f, 24.0f, 30.0f, 24.0f };   /* a building 30 high; you are on its roof */
        h->x = h->z = 0.0f; h->y = 30.0f; h->health = 100000; h->state = STATE_ALIVE;
        PlayerState *q = &S.players[c];
        witness_ai_force_zombie_mood(c, ZOMBIE_MOOD_HUNTING);
        float top = 0.0f; unsigned got = 0;
        for (unsigned ms = 0; ms < 30000 && !got; ms += 16) {   /* a small honest body: walls stop it, gravity pulls */
            witness_ai_tick(&S, t + ms);
            float r = q->yaw * 0.0174533f, nx = q->x + sinf(r) * q->in_fwd * 0.4f, nz = q->z + cosf(r) * q->in_fwd * 0.4f;
            q->vy -= 0.025f; q->y += q->vy;
            int over = fabsf(q->x) < 12.9f && fabsf(q->z) < 12.9f;
            float floor = over && q->y > 28.0f ? 30.0f : 0.0f;
            q->on_ground = 0;
            if (q->y <= floor) { q->y = floor; q->vy = 0.0f; q->on_ground = 1; }
            if (!(fabsf(nx) < 12.9f && fabsf(nz) < 12.9f && q->y < 29.9f)) { q->x = nx; q->z = nz; }
            if (q->y > top) top = q->y;
            if (h->health < 100000) got = ms;
        }
        CHECK(got > 0 && top >= 29.9f, "up a 30 m wall and at you (bit you at %u ms, highest %.1f)", got, (double)top);
        q->x = 14.5f; q->z = 0.0f; q->y = 0.0f; q->vy = 0.0f; q->on_ground = 1;
        h->y = 0.0f; h->health = 100000;   /* now you are inside, on the ground floor */
        witness_ai_set_wall_hit_hook(claw_cb);
        for (unsigned ms = 40000; ms < 46000; ms += 16) witness_ai_tick(&S, t + ms);
        CHECK(g_claws >= 3, "you are inside: it tears at the wall (%d)", g_claws);
        witness_ai_set_wall_hit_hook(NULL);
        memset(&boxes[1], 0, sizeof boxes[1]);
    }

    printf("== the rocket launcher ==\n");
    {
        static BigoCity C;
        PlayerState *h = &S.players[0];
        static BigoRun L;
        play_run(&L, 56u, t);
        h->in_shoot = 0; h->current_weapon = WPN_MISSILE;
        bigo_run_tick(&L, &S, NULL, t + 16);
        CHECK(h->current_weapon == WPN_MAGNUM && !L.launcher, "you do not have one yet");
        C.pickup_count = 2;
        C.pickups[0] = (BigoPickup){ 77u, 0.0f, 1.0f, 0.0f, BIGO_PICKUP_LAUNCHER, 0 };
        C.pickups[1] = (BigoPickup){ 78u, 1.0f, 1.0f, 0.0f, BIGO_PICKUP_SHIELD, 0 };
        h->shield = 100;
        bigo_run_tick(&L, &S, &C, t + 32);
        CHECK(L.launcher && C.pickups[0].taken && !C.pickups[1].taken, "found one on a roof; a full shield leaves the pack");
        h->current_weapon = WPN_MISSILE; h->shield = 20;
        bigo_run_tick(&L, &S, &C, t + 48);
        CHECK(h->current_weapon == WPN_MISSILE && h->ammo[WPN_MISSILE] == 3, "it is yours, loaded");
        CHECK(C.pickups[1].taken && h->shield == 100, "a hurt one takes the roof's pack (%d)", h->shield);
        int drops = 0, n = 0;
        play_run(&L, 57u, t);
        h->in_shoot = 0;
        for (unsigned k = 0; k < 2000; k++) {
            int z = zombie_at(80.0f, 0.0f, t);
            bigo_run_tick(&L, &S, NULL, t + 16u + k * 2u);
            S.players[z].health = 0; S.players[z].state = STATE_DEAD;
            bigo_run_tick(&L, &S, NULL, t + 17u + k * 2u);
            S.players[z].active = 0; n++;
            drops += L.launcher_drop.strain; L.launcher_drop.strain = 0; L.xp = 0;
            if (k % 40 == 0) witness_ai_reset(3u, 0);
        }
        CHECK(drops >= 2 && drops <= 18, "a dead zombie leaves one four times in a thousand (%d of %d)", drops, n);
    }
    t += 100000;

    printf("== the Giant Zombie Bugs: they come, hunt, eat, molt, and pay ==\n");
    {
        static BigoRun B;
        fresh_world(10);
        t = 900000;
        bigo_run_start(&B, 71u, t, 0, NULL);
        bigo_run_choose(&B, 0, t);
        S.players[0].in_shoot = 0;   /* watch the bug, not the pack */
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

    printf("== a level pauses on an offer: three parts; the fifth: two powers beside a part ==\n");
    {
        static BigoRun O;
        play_run(&O, 51u, t);
        CHECK(bigo_run_xp_needed(&O) == 20, "the first level comes early again (%d XP)", bigo_run_xp_needed(&O));
        S.players[0].health = 50;
        O.xp += bigo_run_xp_needed(&O);
        bigo_run_tick(&O, &S, NULL, t);
        CHECK(O.phase == BIGO_PHASE_OFFER && bigo_run_paused(&O) && O.choice_count == 3 && !O.offer_powers, "an offer of three (phase %d, %d)", O.phase, O.choice_count);
        CHECK(S.players[0].health == 62, "a level patches you up (%d)", S.players[0].health);
        int p0 = bigo_run_choice_part(O.choices[0]), p1 = bigo_run_choice_part(O.choices[1]), p2 = bigo_run_choice_part(O.choices[2]);
        CHECK(p0 >= 0 && p1 >= 0 && p2 >= 0 && p0 != p1 && p1 != p2 && p0 != p2, "%s / %s / %s", bigo_run_part_name(p0), bigo_run_part_name(p1), bigo_run_part_name(p2));
        int was = O.part[p1];
        CHECK(bigo_run_choose(&O, 1, t) && O.phase == BIGO_PHASE_PLAY && O.part[p1] == was + 1 && O.last_part == p1, "taking it resumes, a level of it yours");
        for (int c = 0; c < BIGO_CARD_COUNT; c++) CHECK(bigo_run_card_rule(c)[0] && bigo_run_card_price(c)[0], "every power says what it does and what it costs");
        for (int c = 0; c < BIGO_PART_COUNT; c++) CHECK(bigo_run_part_blurb(c)[0] && bigo_run_part_max(c) >= 3, "every part says what it does");
        int again = 0, offers = 0, two = 0, powers = 0, wrong = 0, maxed = 0;
        for (int k = 0; k < 120; k++) {
            O.xp += bigo_run_xp_needed(&O);
            bigo_run_tick(&O, &S, NULL, t + 100u + (unsigned)k);
            if (O.phase != BIGO_PHASE_OFFER) continue;
            offers++; powers += O.offer_powers;
            int cards = 0;
            for (int c = 0; c < O.choice_count; c++) {
                int q = bigo_run_choice_part(O.choices[c]);
                if (q >= 0) maxed += O.part[q] >= bigo_run_part_max(q);
                else { cards++; again += O.have[O.choices[c]]; }
            }
            if (O.offer_powers) wrong += (O.level + 1) % 5 != 0 || cards < 1 || (cards == 2 && bigo_run_card_kind(O.choices[0]) == bigo_run_card_kind(O.choices[1]) && offers < 20);
            else wrong += cards != 0;
            bigo_run_choose(&O, k % O.choice_count, t + 100u + (unsigned)k);
            int f = 0;
            for (int c = 0; c < 4; c++) f += O.have[c];
            two |= f > 1;
        }
        int held = 0, full = 0;
        for (int c = 0; c < BIGO_CARD_COUNT; c++) held += O.have[c];
        for (int c = 0; c < BIGO_PART_COUNT; c++) full += O.part[c] == bigo_run_part_max(c);
        CHECK(again == 0 && !two && !maxed, "never one you hold (%d) or have maxed (%d), never two ways to fight", again, maxed);
        CHECK(!wrong && powers >= 10, "powers on every fifth level and on no other (%d wrong, %d of %d offers)", wrong, powers, offers);
        CHECK(held >= 7 && full >= 11 && offers < 120 && O.flow > 0, "a full pack; after that a level pays Flow (%d powers, %d parts maxed, %d offers)", held, full, offers);
    }

    printf("== a shrine offers powers, and the part is how you say no ==\n");
    {
        static BigoCity C;
        static BigoRun O;
        play_run(&O, 52u, t);
        S.players[0].in_shoot = 0;
        C.pickup_count = 1;
        C.pickups[0] = (BigoPickup){ 79u, 0.0f, 1.0f, 0.0f, BIGO_PICKUP_SHRINE, 0 };
        bigo_run_tick(&O, &S, &C, t + 16);
        CHECK(O.phase == BIGO_PHASE_OFFER && O.offer_powers && O.offer_from == 1 && O.choice_count == 3 && bigo_run_choice_part(O.choices[0]) < 0 &&
              bigo_run_choice_part(O.choices[1]) < 0 && bigo_run_choice_part(O.choices[2]) >= 0, "two powers and a part");
        bigo_run_choose(&O, 2, t + 32);
        int held = 0;
        for (int c = 0; c < BIGO_CARD_COUNT; c++) held += O.have[c];
        CHECK(held == 0 && O.phase == BIGO_PHASE_PLAY, "the part, and no price");
    }

    printf("== the ultimates ==\n");
    for (int u = 0; u < BIGO_ULT_COUNT; u++) {
        static BigoRun U;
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
        static BigoRun P;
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
                if (getenv("BIGO_TRACE")) printf("   OFFER %us lvl %d: %s\n", (t - 2000) / 1000, P.level, bigo_run_choice_part(P.choices[0]) >= 0 ? bigo_run_part_name(bigo_run_choice_part(P.choices[0])) : bigo_run_card_name(P.choices[0]));
                bigo_run_choose(&P, 0, t); offers++;
            }
            if (k == 60 * 20 - 1) kills60 = P.kills;
            if (getenv("BIGO_TRACE") && k % 200 == 0) printf("   T %3us kills %d bugs %d/%d eaten %d\n", (t - 2000) / 1000, P.kills, P.bugs_spawned, P.bugs_killed, P.bug_meals);
            int n = count_zombies();
            if (n > max_alive) max_alive = n;
        }
        int carried = 0;
        for (int i = 0; i < BIGO_PART_COUNT; i++) carried += P.part[i] > 0;
        printf("   90 s at night: %d zombies at most, fired %d laser / %d slug / %d shell, %d bites, %d kills, level %d, %d offers, %d parts\n",
               max_alive, P.shots[0], P.shots[1], P.shots[2], P.clone_bites, P.kills, P.level, offers, carried);
        printf("   %d kills by the first minute (the D2 build the founder played: 65 by 60 s, 81 by 90 s)\n", kills60);
        CHECK(P.kills >= 10, "the pack should kill steadily (%d kills)", P.kills);
        CHECK(kills60 <= 130, "the curve stays gentle: %d kills by 60 s (keep the first minute close to the 65 that was played)", kills60);
        CHECK(P.level >= 1 && offers >= 1, "levels and cards come (level %d, %d offers)", P.level, offers);
    }

    printf("== the pack is loud: 100 s in, a zombie out of sense range comes ==\n");
    {
        static BigoRun L;
        fresh_world(10);
        t = 500000;
        bigo_run_start(&L, 3u, t, 0, NULL);
        bigo_run_choose(&L, 0, t);
        for (int k = 0; k < BIGO_RIVALS_MAX; k++) L.rivals[k].next_ms = 0xFFFFFFFFu;
        S.players[0].in_shoot = 0;   /* only the noise matters */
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

    /* the music: Meadow until it gets going, then Zombie Night for good; its drums while they are close */
    {
        static BigoRun M;
        witness_ai_reset(5u, 0);
        memset(&S, 0, sizeof S);
        PlayerState *h = &S.players[0];
        h->active = 1; h->state = STATE_ALIVE; h->health = 100; h->on_ground = 1;
        unsigned t = 9000000u, ms = 0;
        bigo_run_start(&M, 5u, t, 0, NULL);
        bigo_run_choose(&M, 0, t);
        CHECK(!M.music_going && !M.music_chase, "a run opens on Meadow");
        int z[5];
        for (int k = 0; k < 5; k++) z[k] = zombie_at(20.0f + (float)k * 3.0f, 0.0f, t);
        #define KEEP() do { h->health = 100; h->state = STATE_ALIVE; h->x = h->z = 0.0f; M.xp = 0; for (int k = 0; k < 5; k++) if (z[k] >= 0) { \
            S.players[z[k]].health = 100; S.players[z[k]].x = 20.0f + (float)k * 3.0f; S.players[z[k]].z = 0.0f; } } while (0)
        while (ms < 14000u) { KEEP(); bigo_run_tick(&M, &S, NULL, t + (ms += 16)); }
        CHECK(!M.music_going && M.music_chase, "five on you in the first seconds: a phrase of Meadow first (chase %d)", M.music_chase);
        while (ms < 18500u) { KEEP(); bigo_run_tick(&M, &S, NULL, t + (ms += 16)); }
        CHECK(M.music_going && M.music_chase, "then it has gotten going");
        for (int k = 0; k < 5; k++) { S.players[z[k]].active = 0; z[k] = -1; }
        while (ms < 21000u) { KEEP(); bigo_run_tick(&M, &S, NULL, t + (ms += 16)); }
        CHECK(M.music_going && !M.music_chase, "nobody near: still Zombie Night, without its drums");
        M.kills++;
        for (unsigned to = ms + 1100u; ms < to; ) { KEEP(); bigo_run_tick(&M, &S, NULL, t + (ms += 16)); if (M.music_chase) break; }
        CHECK(M.music_chase, "shooting them down before they get close is a fight too");
        bigo_run_start(&M, 6u, t + ms, 0, NULL);
        bigo_run_choose(&M, 0, t + ms);
        CHECK(!M.music_going, "a new run is Meadow again");
        #undef KEEP
    }

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
