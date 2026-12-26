/* bigo_men_test.c -- `make test-bigo-men`: The Men as a hard enemy (BIG_O), headless, against the real witness_ai.
 *   - nothing you do calls them: they come on the run's clock, a squad at a time;
 *   - they know where you are, come round walls to you, shoot, and can kill you;
 *   - the pack and the Ultimates go for them, a kill pays, and the fallen are not replaced before the next squad;
 *   - PUBLIC ENEMY and GRAVEDIGGER bring more of them;
 *   - past sixteen people a run still gets new ones, and the AI's own kills are never yours. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include "shared_movement.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

int bigo_men_squad(int, int);
int bigo_men_level(int, int);
int bigo_men_every_ms(int, int);
int bigo_men_max(int); int squad_hp_pct(int); int squad_kit(int, int);
int bigo_men_hp(int);
int bigo_men_xp(int);
int bigo_zombie_tough_pct(int);

static ServerState S;
static BigoRun R;
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
typedef struct { float x, y, z, w, h, d; } TBox;
static TBox boxes[2];
static int nbox = 1;
static int map_cb(const void **b) { *b = boxes; return nbox; }

static void world(unsigned t) {
    memset(&S, 0, sizeof S);
    nbox = 1;
    S.game_mode = MODE_ZOMBIES;
    S.players[0].active = 1; S.players[0].state = STATE_ALIVE; S.players[0].health = 100; S.players[0].in_shoot = 1;
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    bigo_run_start(&R, 9u, t, 0, NULL);
    bigo_run_choose(&R, 0, t);
    memset(R.have, 0, sizeof R.have);
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) R.rivals[k].next_ms = 0xFFFFFFFFu;   /* no scientists here */
    S.players[0].in_shoot = 0;   /* the pack stays quiet unless a test fires it */
}
static void walk(float dt) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &S.players[i];
        if (!p->active || p->state == STATE_DEAD) continue;
        MoveIntent in = { .forward = p->in_fwd, .strafe = p->in_strafe, .control_yaw_deg = witness_ai_move_yaw(i, p->yaw) };
        MoveWish w = shankpit_move_wish_from_intent(in);
        p->x += w.dir_x * w.magnitude * 14.0f * dt; p->z += w.dir_z * w.magnitude * 14.0f * dt;
    }
}
static int citizen(float x, float z, unsigned t) { return witness_ai_spawn_citizen(&S, ZONE_PUBLIC, 40, 30, x, 0, z, t); }
static int man(float x, float z, unsigned t) { return witness_ai_spawn_the_men(&S, ZONE_PUBLIC, 85, 15, x, 0, z, t); }
static void kill_it(int slot) { S.players[slot].health = 0; S.players[slot].state = STATE_DEAD; }
static void at(int secs, unsigned t) { R.start_ms = t - (unsigned)secs * 1000u; }
static void no_horde(void) { for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 1 || bigo_run_target_kind(&S, i) == 2) S.players[i].active = 0; }
static void whole(void) { S.players[0].health = R.hero_hp_last = 100; S.players[0].state = STATE_ALIVE; R.xp = 0; }
static int men_alive(void) { int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += bigo_run_target_kind(&S, i) == 4; return n; }

int main(void) {
    bigo_hounds_keep_in(1);      /* their dogs have a test of their own */
    witness_ai_set_map_hook(map_cb);
    unsigned t = 1000;

    printf("== nothing you do calls them: the clock does ==\n");
    world(t);
    for (int k = 0; k < 1700; k++) {   /* 85 s of murder in broad daylight */
        whole(); no_horde();
        if (k % 100 == 50) for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 3) { kill_it(i); break; }
        bigo_run_tick(&R, &S, NULL, t += 50); witness_ai_zombies_tick(&S, t);
    }
    CHECK(R.citizens_killed >= 9 && men_alive() == 0 && R.men_squads == 0, "%d citizens dead in the street and nobody came (%d Men)", R.citizens_killed, men_alive());
    for (int k = 0; k < 160; k++) { whole(); no_horde(); bigo_run_tick(&R, &S, NULL, t += 50); witness_ai_zombies_tick(&S, t); }
    CHECK(R.men_squads == 1 && R.men_level == 1 && men_alive() == bigo_men_squad(1, 0), "a minute and a half in, the first squad (%d alive)", men_alive());

    printf("== the fallen are not replaced before the next squad ==\n");
    for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 4) kill_it(i);
    int most = 0;
    for (int k = 0; k < 500; k++) { whole(); no_horde(); bigo_run_tick(&R, &S, NULL, t += 50); witness_ai_zombies_tick(&S, t); if (men_alive() > most) most = men_alive(); }
    CHECK(R.men_killed == bigo_men_squad(1, 0) && most == 0 && R.men_squads == 1, "25 s of quiet after them (%d came)", most);
    for (int k = 0; k < 500; k++) { whole(); no_horde(); bigo_run_tick(&R, &S, NULL, t += 50); witness_ai_zombies_tick(&S, t); }
    CHECK(R.men_squads == 2 && men_alive() > 0, "then the next squad (%d squads)", R.men_squads);

    printf("== more of them every minute, up to a point ==\n");
    for (int lv = 1; lv <= 5; lv += 2) {
        world(t); at(lv * 60 + 31, t);
        for (int k = 0; k < 4000; k++) {   /* 200 s of not fighting back, the clock held */
            whole(); no_horde(); at(lv * 60 + 31, t);
            for (int i = 1; i < MAX_CLIENTS && k % 200 == 0; i++) if (bigo_run_target_kind(&S, i) == 3) { kill_it(i); break; }   /* citizens die here; they share the pool of sixteen */
            bigo_run_tick(&R, &S, NULL, t += 50); witness_ai_zombies_tick(&S, t);
        }
        int drivers = bigo_cars_foes(&R);
        CHECK(R.men_level == lv && men_alive() - drivers <= bigo_men_max(lv) && men_alive() - drivers >= bigo_men_max(lv) - 1 && (drivers > 0) == (lv >= 2),
              "level %d: %d on foot (at most %d), %d driving", lv, men_alive() - drivers, bigo_men_max(lv), drivers);
    }

    printf("== he knows where you are: from 160 m off, round a wall ==\n");
    world(t); at(95, t);
    nbox = 2; boxes[1] = (TBox){ 80, 10, 0, 4, 40, 60 };
    int m = man(160, 0, t);
    unsigned t0 = t, first = 0;
    for (int k = 0; k < 600 && !first; k++) { whole(); witness_ai_tick(&S, t += 50); walk(0.05f); bigo_run_tick(&R, &S, NULL, t); if (R.men_shots) first = t; }
    CHECK(first, "he came and opened fire after %.1f s (x %.0f z %.0f)", first ? (first - t0) / 1000.0 : -1.0, (double)S.players[m].x, (double)S.players[m].z);

    printf("== and can kill you ==\n");
    world(t); at(335, t);
    man(60, 0, t); man(-50, 0, t); man(0, 50, t); man(0, -50, t);
    S.players[0].in_shoot = 0; t0 = t;
    for (int k = 0; k < 1200 && R.phase == BIGO_PHASE_PLAY; k++) { witness_ai_tick(&S, t += 50); walk(0.05f); bigo_run_tick(&R, &S, NULL, t); }
    CHECK(R.phase == BIGO_PHASE_DEAD && R.hp_men, "four Men, five minutes in, silence a hero who stands still");
    printf("   dead in %.1f s, %d shots\n", (t - t0) / 1000.0, R.men_shots);

    printf("== an enemy like the others: the pack shoots him, he is worth more than a zombie ==\n");
    world(t); at(155, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    m = man(30, 0, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(S.players[m].health == bigo_men_hp(2) * squad_hp_pct(squad_kit(2, 0)) / 100, "tough (%d)", S.players[m].health);
    int c = citizen(20, 5, t), chp = S.players[c].health, k0 = R.kills, xp0 = R.xp, fl0 = R.flow;
    R.part[BIGO_PART_LASER] = 1; S.players[0].in_shoot = 1;
    for (int k = 0; k < 400 && S.players[m].health > 0; k++) { S.players[m].x = 30; S.players[m].z = 0; bigo_run_tick(&R, &S, NULL, t += 50); if (S.players[m].health <= 0) S.players[m].state = STATE_DEAD; }
    S.players[0].in_shoot = 0;
    bigo_run_tick(&R, &S, NULL, t += 50);
    CHECK(R.men_killed == 1 && R.kills == k0 + 1 && R.xp >= xp0 + bigo_men_xp(2) && R.flow > fl0, "the laser killed him: kills %d, xp %d, flow %d", R.kills, R.xp, R.flow);
    CHECK(S.players[c].health == chp, "and left the citizen beside him alone (%d)", S.players[c].health);

    printf("== frozen solid he does not shoot ==\n");
    world(t); at(155, t);
    m = man(30, 0, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    R.ult = BIGO_ULT_GLACIAL_PRISON; R.flow = 100;
    CHECK(bigo_run_fire_ultimate(&R, &S, 0.0f, t) && R.frozen[m], "the prison takes him");
    unsigned until = R.freeze_until_ms; int shots = R.men_shots; float mx = S.players[m].x;
    while (t + 50 < until) { witness_ai_tick(&S, t += 50); walk(0.05f); bigo_run_tick(&R, &S, NULL, t); }
    CHECK(R.men_shots == shots && fabsf(S.players[m].x - mx) < 1.0f, "no shots, no steps (%d)", R.men_shots - shots);
    for (int k = 0; k < 200; k++) { whole(); witness_ai_tick(&S, t += 50); walk(0.05f); bigo_run_tick(&R, &S, NULL, t); }
    CHECK(R.men_shots > shots, "thawed, he does");

    printf("== the cards that bring them ==\n");
    world(t); at(10, t);
    bigo_run_give(&R, BIGO_CARD_PUBLIC_ENEMY);
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.men_squads == 1 && R.next_men_ms - t <= (unsigned)bigo_men_every_ms(1, 0) / 2u, "PUBLIC ENEMY: ten seconds in and they are on their way, twice as often");
    CHECK(bigo_men_squad(1, 1) == bigo_men_squad(1, 0) + 1 && bigo_men_squad(5, 1) == bigo_men_squad(5, 0) + 1, "GRAVEDIGGER: one more in every squad");
    world(t); at(215, t); R.next_men_ms = t + 30000u; R.men_level = 3;
    bigo_run_give(&R, BIGO_CARD_PUBLIC_ENEMY);
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.next_men_ms <= t + (unsigned)bigo_men_every_ms(3, 1), "taken between two squads, the wait is cut");

    printf("== the horde's kills are not yours ==\n");
    world(t);
    int a = citizen(300, 0, t); S.players[a].health = 1;   /* the hero is nowhere near */
    int z = witness_ai_spawn_zombie(&S, 301, 0, 0, t); witness_ai_force_zombie_mood(z, ZOMBIE_MOOD_HUNTING);
    for (int k = 0; k < 4000 && S.players[a].state != STATE_DEAD; k++) {
        witness_ai_force_zombie_mood(z, ZOMBIE_MOOD_HUNTING);
        S.players[z].x = S.players[a].x + 1.0f; S.players[z].z = S.players[a].z; whole();
        witness_ai_tick(&S, t += 50); bigo_run_tick(&R, &S, NULL, t);
    }
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(S.players[a].state == STATE_DEAD && R.citizens_killed == 0, "eaten, not murdered (dead %d)", S.players[a].state == STATE_DEAD);

    printf("== leaving them behind ==\n");
    world(t);
    z = witness_ai_spawn_zombie(&S, 200, 0, 0, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    S.players[z].active = 0;
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.kills == 0, "a zombie recycled: no credit (%d)", R.kills);
    world(t); at(95, t); R.men_level = 1; R.next_men_ms = t + 900000u;
    m = man(100, 0, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.men_on == 1 && R.men_due == 0, "one Man (%d, %d due)", R.men_on, R.men_due);
    S.players[0].x = -300.0f;
    for (int k = 0; k < 200; k++) { whole(); no_horde(); R.next_men_ms = t + 900000u; bigo_run_tick(&R, &S, NULL, t += 50); witness_ai_zombies_tick(&S, t); }
    CHECK(men_alive() == 1 && R.men_killed == 0, "outrun, he comes round again, alone (%d)", men_alive());

    printf("== no end of people ==\n");
    world(t);
    int fell = 0;
    for (int k = 0; k < 6000; k++) {
        whole(); at(10, t); no_horde();
        for (int i = 1; i < MAX_CLIENTS && k % 100 == 0; i++) if (bigo_run_target_kind(&S, i) >= 3) { kill_it(i); fell++; break; }
        bigo_run_tick(&R, &S, NULL, t += 50); witness_ai_zombies_tick(&S, t);
    }
    int folk = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) folk += bigo_run_target_kind(&S, i) >= 3;
    CHECK(fell > 40 && folk >= 6, "after %d deaths the street still has people (%d)", fell, folk);

    CHECK(bigo_zombie_tough_pct(60) == 100 && bigo_zombie_tough_pct(160) == 200 && bigo_zombie_tough_pct(9999) == 600, "the horde hardens");
    CHECK(bigo_men_level(89, 0) == 0 && bigo_men_level(90, 0) == 1 && bigo_men_level(150, 0) == 2 && bigo_men_level(9999, 0) == 5, "their clock");
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
