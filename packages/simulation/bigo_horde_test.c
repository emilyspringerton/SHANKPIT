/* bigo_horde_test.c -- `make test-bigo-horde`: your own horde in BIG_O (bigo_horde.c), headless, against real witness_ai zombies.
 *   - bodies leave biomatter, near ones merge, it is yours when you walk over it;
 *   - E raises as many as it pays for, at once, twelve at most, and says why when it cannot; not dead, not at the wheel;
 *   - no DNA: plain ones. With DNA: the strains you collected, in proportion, stronger the more of it you have;
 *   - they have their strain's body and bite: FROST slows, ROT goes on hurting, TITAN hits harder and lasts;
 *   - when they fall there is room again;
 *   - their own AI: each its own enemy, TITAN the bug, CLIMBER the far Man, none in front of your gun, round a wall;
 *   - the city fights back: its zombies turn on them, and the two hordes thin each other out. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

int bigo_biomatter(int, int);
int bigo_brood_hp(void);
int bigo_brood_power_pct(int);
int bigo_brood_price(void);

static ServerState S;
static BigoRun R;
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
typedef struct { float x, y, z, w, h, d; } TBox;
static TBox boxes[2];
static int map_cb(const void **b) { *b = boxes; return 2; }
static unsigned t;

static void fresh(void) {
    memset(&S, 0, sizeof S); memset(boxes, 0, sizeof boxes);
    S.game_mode = MODE_ZOMBIES;
    PlayerState *h = &S.players[0];
    h->active = 1; h->state = STATE_ALIVE; h->health = 100; h->on_ground = 1; h->current_weapon = WPN_HAMMER;
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    t += 100000u;
    bigo_run_start(&R, 42u, t, 0, NULL);
    bigo_run_choose(&R, 0, t);
    R.part[BIGO_PART_LASER] = 0;   /* an empty pack: nothing dies but by their hand */
}
static void run(unsigned ms) { for (unsigned e = t + ms; t < e; ) { t += 16; R.xp = 0; bigo_run_tick(&R, &S, NULL, t); } }
static int zombie(float x, float z, int strain, int hp) {
    int i = witness_ai_spawn_zombie(&S, x, 0.0f, z, t);
    witness_ai_set_zombie_strain(&S, i, strain);
    run(16); S.players[i].health = hp;
    return i;
}
static void fell(int i) { S.players[i].health = 0; S.players[i].state = STATE_DEAD; run(16); }
static int brood(int strain) { int n = 0; for (int k = 0; k < BIGO_CLONES_MAX; k++) n += R.clones[k].active && R.clones[k].kind == BIGO_ALLY_BROOD && (strain < 0 || R.clones[k].strain == strain); return n; }
static int lumps(void) { int n = 0; for (int k = 0; k < BIGO_LUMPS_MAX; k++) n += R.lumps[k].amount; return n; }

int main(void) {
    int n, up;
    witness_ai_set_map_hook(map_cb);

    printf("== gathering ==\n");
    fresh();
    fell(zombie(30, 0, 0, 100)); fell(zombie(33, 0, 0, 100));
    CHECK(lumps() == 2 * bigo_biomatter(1, 0) && R.lumps[1].amount == 0, "two bodies side by side are one lump (%d)", lumps());
    fell(zombie(60, 0, BIGO_STRAIN_TITAN, 100));
    CHECK(R.lumps[1].amount == bigo_biomatter(1, BIGO_STRAIN_TITAN) && bigo_biomatter(1, 4) > bigo_biomatter(1, 0), "a TITAN is more of it");
    fell(zombie(200, 0, 0, 100));
    CHECK(R.lumps[2].amount == 0, "nobody walks 200 m for one");
    CHECK(R.biomatter == 0, "it is not yours until you walk over it");
    S.players[0].x = 31; run(16);
    CHECK(R.biomatter == 2 * bigo_biomatter(1, 0) && R.lumps[0].amount == 0, "now it is (%d)", R.biomatter);
    run(41000);
    CHECK(lumps() == 0, "the rest rots away");

    printf("== E ==\n");
    fresh();
    CHECK(bigo_run_raise_horde(&R, &S, t) == 0 && strstr(R.toast, "THE DEAD"), "nothing to raise them from: it says where it is (%s)", R.toast);
    R.biomatter = 3 * bigo_brood_price() + 2;
    S.players[0].in_vehicle = 1; CHECK(bigo_run_raise_horde(&R, &S, t) == 0, "not at the wheel"); S.players[0].in_vehicle = 0;
    S.players[0].state = STATE_DEAD; CHECK(bigo_run_raise_horde(&R, &S, t) == 0, "not dead"); S.players[0].state = STATE_ALIVE;
    CHECK(bigo_run_raise_check(&R, &S, &n) == BIGO_RAISE_OK && n == 3, "it would raise three (%d)", n);
    CHECK(bigo_run_raise_horde(&R, &S, t) == 3 && brood(-1) == 3 && R.biomatter == 2, "three at once, paid (%d left)", R.biomatter);
    CHECK(brood(0) == 3, "no DNA: plain ones");
    for (int k = 0; k < 3; k++) CHECK(R.clones[k].z > -5.0f, "it rises beside or behind you, not in your face (%.1f)", (double)R.clones[k].z);
    R.biomatter = 500; up = bigo_run_raise_horde(&R, &S, t);
    CHECK(up == 9 && brood(-1) == 12 && R.biomatter == 500 - 9 * bigo_brood_price(), "up to twelve, and only those are paid for (%d)", up);
    CHECK(bigo_run_raise_horde(&R, &S, t) == 0 && strstr(R.toast, "FULL") && R.biomatter == 500 - 9 * bigo_brood_price(), "full: it costs nothing to ask");
    for (int k = 0; k < 4; k++) R.clones[k].hp = 0;
    run(1100); CHECK(bigo_run_raise_horde(&R, &S, t) >= 4 && brood(-1) == 12, "they fall, there is room again");

    printf("== the DNA ==\n");
    fresh(); R.biomatter = 8 * bigo_brood_price();
    R.harvested[BIGO_STRAIN_FROST] = 6; R.harvested[BIGO_STRAIN_TITAN] = 2;
    bigo_run_raise_horde(&R, &S, t);
    CHECK(brood(BIGO_STRAIN_FROST) == 6 && brood(BIGO_STRAIN_TITAN) == 2, "6 FROST and 2 TITAN strands: six and two (%d, %d)", brood(1), brood(4));
    CHECK(bigo_brood_power_pct(0) == 100 && bigo_brood_power_pct(6) == 150 && bigo_brood_power_pct(18) == 250 && bigo_brood_power_pct(500) == 250, "more DNA, more of it, to a limit");
    for (int k = 0; k < BIGO_CLONES_MAX; k++) if (R.clones[k].active)
        CHECK(R.clones[k].max_hp == (R.clones[k].strain == BIGO_STRAIN_TITAN ? bigo_brood_hp() * 4 * bigo_brood_power_pct(2) / 100 : bigo_brood_hp() * 150 / 100), "strain %d has %d", R.clones[k].strain, R.clones[k].max_hp);

    printf("== their bites ==\n");
    int took[BIGO_STRAINS], weak;
    for (int g = 0; g < BIGO_STRAINS; g++) {
        fresh();
        int i = zombie(20, 0, 0, 100000);
        S.players[i].health = 100000;
        CHECK(bigo_run_raise(&R, BIGO_ALLY_BROOD, g, 18, 0, 0, t), "raised");
        run(700); took[g] = 100000 - S.players[i].health;
        CHECK((R.z_brood_frost_ms[i] > t) == (g == BIGO_STRAIN_FROST) && (R.z_brood_rot_ms[i] > t) == (g == BIGO_STRAIN_ROT), "strain %d leaves only its own mark", g);
        if (g == BIGO_STRAIN_FROST) { float x0 = S.players[i].x; S.players[i].x += 1.0f; bigo_run_tick(&R, &S, NULL, t += 16); CHECK(S.players[i].x - x0 < 0.7f, "FROST: a metre is %.2f", (double)(S.players[i].x - x0)); }
        if (g == BIGO_STRAIN_ROT) { for (int k = 0; k < BIGO_CLONES_MAX; k++) R.clones[k].active = 0; int was = S.players[i].health; run(3000); CHECK(S.players[i].health < was - 20, "ROT goes on when it is gone (%d)", was - S.players[i].health); }
    }
    CHECK(took[BIGO_STRAIN_TITAN] == 2 * took[0] && took[0] > 0, "TITAN bites twice as hard (%d, %d)", took[BIGO_STRAIN_TITAN], took[0]);

    weak = took[0];
    {
        fresh(); R.harvested[BIGO_STRAIN_CLIMBER] = 12;
        int i = zombie(20, 0, 0, 100000);
        bigo_run_raise(&R, BIGO_ALLY_BROOD, BIGO_STRAIN_CLIMBER, 18, 0, 0, t); run(700);
        CHECK(100000 - S.players[i].health == 2 * weak, "12 strands: it bites twice as hard (%d, %d)", 100000 - S.players[i].health, weak);
    }

    printf("== their own AI ==\n");
    {
        fresh();
        int a = zombie(30, 20, 0, 100000), b = zombie(30, -20, 0, 100000), c = zombie(40, 0, 0, 100000);
        for (int k = 0; k < 3; k++) bigo_run_raise(&R, BIGO_ALLY_BROOD, 0, 5, 0, (float)k, t);
        run(400);
        CHECK(R.clones[0].target + R.clones[1].target + R.clones[2].target == a + b + c && R.clones[0].target != R.clones[1].target && R.clones[1].target != R.clones[2].target,
              "three of them, three of yours: one each (%d %d %d)", R.clones[0].target, R.clones[1].target, R.clones[2].target);
        fresh(); a = zombie(12, 0, 0, 100000);
        S.players[a].x = 12; int bug = bigo_run_spawn_bug_at(&R, &S, 30, 0, 30, 2, t); run(16);
        S.players[bug].health = 100000;
        bigo_run_raise(&R, BIGO_ALLY_BROOD, BIGO_STRAIN_TITAN, 5, 0, 0, t); bigo_run_raise(&R, BIGO_ALLY_BROOD, 0, 5, 0, 1, t); run(32);
        CHECK(R.clones[0].target == bug && R.clones[1].target == a, "TITAN goes for the bug, the plain one for the near zombie (%d %d; %d %d)", R.clones[0].target, R.clones[1].target, bug, a);
    }
    {   /* on watch: nobody in front of the gun, whichever way you look */
        fresh(); R.biomatter = 500; bigo_run_raise_horde(&R, &S, t);
        for (int look = 0; look < 4; look++) {
            S.players[0].yaw = 90.0f * (float)look + 20.0f; run(3000);
            float w = S.players[0].yaw * 0.0174533f; int in = 0;
            for (int k = 0; k < BIGO_CLONES_MAX; k++) {
                float al = -(R.clones[k].x * sinf(w) + R.clones[k].z * cosf(w)), si = -R.clones[k].x * cosf(w) + R.clones[k].z * sinf(w);
                in += R.clones[k].active && al > 0 && al < 14 && fabsf(si) < 4.0f;
            }
            CHECK(in == 0, "looking %d degrees, %d of yours stand in the way", 90 * look + 20, in);
        }
    }
    {   /* a wall between: round it, not through it */
        fresh(); boxes[1] = (TBox){ 20, 5, 0, 2, 10, 30 };
        int i = zombie(32, 0, 0, 100000), through = 0;
        bigo_run_raise(&R, BIGO_ALLY_BROOD, 0, 10, 0, 0, t);
        for (int k = 0; k < 500 && !(S.players[i].health < 100000); k++) { run(16); BigoClone *c = &R.clones[0]; through += fabsf(c->x - 20) < 0.9f && fabsf(c->z) < 14.9f; }
        CHECK(!through && S.players[i].health < 100000, "round a 30 m wall in 8 s (inside it %d frames, it is at %.1f, %.1f)", through, (double)R.clones[0].x, (double)R.clones[0].z);
        boxes[1].w = 0;
    }

    printf("== the city fights back ==\n");
    {
        fresh();
        int i = zombie(60, 0, 0, 100000);
        bigo_run_raise(&R, BIGO_ALLY_BROOD, 0, 48, 0, 0, t); run(16);
        witness_ai_tick(&S, t += 50);
        CHECK(S.players[i].in_fwd > 0.1f, "it comes");
        R.clones[0].x = 60; R.clones[0].z = 14; witness_ai_tick(&S, t += 50);
        float w = atan2f(R.clones[0].x - S.players[i].x, R.clones[0].z - S.players[i].z) * 57.29578f - S.players[i].yaw;
        w = remainderf(w, 360.0f);
        CHECK(fabsf(w) < 60.0f, "at yours, not at you (%.0f degrees off)", (double)w);
        bigo_horde_forget();   /* and with none, at you as ever */
        for (int k = 0; k < 3; k++) witness_ai_tick(&S, t += 50);
        w = atan2f(-S.players[i].x, -S.players[i].z) * 57.29578f - S.players[i].yaw;
        w = remainderf(w, 360.0f);
        CHECK(fabsf(w) < 60.0f, "with none of yours about, at you (%.0f degrees off)", (double)w);
    }
    {   /* eight against eight */
        fresh();
        for (int k = 0; k < 8; k++) zombie(40.0f + (float)(k % 4) * 3.0f, (float)(k / 4) * 4.0f, 0, 100);
        R.biomatter = 8 * bigo_brood_price(); bigo_run_raise_horde(&R, &S, t);
        int killed = R.kills, hurt = 0;
        for (int k = 0; k < 400; k++) {
            t += 50; R.xp = 0; S.players[0].health = 100;
            witness_ai_tick(&S, t);
            for (int i = 1; i < MAX_CLIENTS; i++) { PlayerState *p = &S.players[i]; if (!p->active || p->state == STATE_DEAD) continue; float y = p->yaw * 0.0174533f; p->x += sinf(y) * p->in_fwd * 0.6f; p->z += cosf(y) * p->in_fwd * 0.6f; }
            bigo_run_tick(&R, &S, NULL, t);
        }
        for (int k = 0; k < BIGO_CLONES_MAX; k++) hurt += R.clones[k].active && R.clones[k].hp < R.clones[k].max_hp;
        hurt += 8 - brood(-1);
        CHECK(R.kills - killed >= 6, "they killed %d without you", R.kills - killed);
        CHECK(hurt >= 2, "and it cost them: %d hurt or down", hurt);
    }

    printf("\nyour horde: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail != 0;
}
