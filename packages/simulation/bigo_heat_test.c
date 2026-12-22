/* bigo_heat_test.c -- `make test-bigo-heat`: the city that answers (BIG_O heat), headless, against the real witness_ai.
 *   - only what is SEEN counts: a zombie killed alone is free, in front of people it is heat; citizens and Men cost more;
 *   - the AI's own kills are never yours;
 *   - a wall between you and the witness hides it;
 *   - one star: The Men come looking; two: they shoot, and can kill you; under two they never fire;
 *   - out of sight (The Men, the crows) it heals like the shield; gunfire starts the clock again;
 *   - each star keeps more Men on the street; past sixteen people a run still gets new ones (it did not before). */
#include "bigo_run.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include "shared_movement.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

int bigo_heat_star(int);
int bigo_heat_man(void);
int bigo_heat_citizen(int);
int bigo_men_count(int);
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
static int men_alive(void) { int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += bigo_run_target_kind(&S, i) == 4; return n; }

int main(void) {
    witness_ai_set_map_hook(map_cb);
    unsigned t = 1000;

    printf("== only what is seen counts ==\n");
    world(t);
    int z = witness_ai_spawn_zombie(&S, 20, 0, 0, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    kill_it(z); bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.kills == 1 && R.heat == 0, "a kill nobody saw is free (kills %d heat %d)", R.kills, R.heat);
    citizen(30, 10, t); citizen(30, -10, t);
    z = witness_ai_spawn_zombie(&S, 20, 0, 0, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    kill_it(z); bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.heat == 2, "two people saw it: %d", R.heat);

    printf("== a wall hides it ==\n");
    world(t);
    nbox = 2; boxes[1] = (TBox){ 30, 10, 0, 4, 40, 80 };
    citizen(40, 0, t);
    z = witness_ai_spawn_zombie(&S, 20, 0, 0, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    kill_it(z); bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.heat == 0, "behind a wall nobody saw it (%d)", R.heat);

    printf("== citizens and The Men ==\n");
    world(t);
    int a = citizen(30, 0, t); citizen(35, 5, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    kill_it(a); bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.citizens_killed == 1 && R.heat == bigo_heat_citizen(1), "a citizen, seen (%d)", R.heat);
    int m = man(40, 0, t);
    CHECK(S.players[m].health == 160, "a Man under orders is tougher (%d)", S.players[m].health);
    bigo_run_tick(&R, &S, NULL, t += 16);
    int h0 = R.heat;
    kill_it(m); bigo_run_tick(&R, &S, NULL, t += 16); bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.men_killed == 1 && R.heat == h0 + bigo_heat_man() && R.stars >= 1, "a Man (%d, %d stars)", R.heat, R.stars);

    printf("== the horde's kills are not yours ==\n");
    world(t);
    a = citizen(300, 0, t); S.players[a].health = 1;   /* the hero is nowhere near */
    z = witness_ai_spawn_zombie(&S, 301, 0, 0, t); witness_ai_force_zombie_mood(z, ZOMBIE_MOOD_HUNTING);
    for (int k = 0; k < 4000 && S.players[a].state != STATE_DEAD; k++) {
        witness_ai_force_zombie_mood(z, ZOMBIE_MOOD_HUNTING);
        S.players[z].x = S.players[a].x + 1.0f; S.players[z].z = S.players[a].z; S.players[0].health = 100;
        witness_ai_tick(&S, t += 50); bigo_run_tick(&R, &S, NULL, t);
    }
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(S.players[a].state == STATE_DEAD && R.citizens_killed == 0 && R.heat == 0, "eaten, not murdered (dead %d heat %d)", S.players[a].state == STATE_DEAD, R.heat);

    printf("== one star: they look, two: they shoot, and it can kill you ==\n");
    world(t);
    m = man(85, 0, t);
    R.heat = bigo_heat_star(1) + 20; R.chaos_ms = t;
    for (int k = 0; k < 200; k++) { witness_ai_tick(&S, t += 50); walk(0.05f); bigo_run_tick(&R, &S, NULL, t); }
    CHECK(R.stars == 1 && R.men_shots == 0 && S.players[0].health == 100, "one star: no shots (%d)", R.men_shots);
    CHECK(R.wanted == BIGO_WANTED_SEEN && S.players[m].x < 40.0f, "he saw you and came (x %.0f)", (double)S.players[m].x);
    CHECK(R.heat == bigo_heat_star(1) + 20, "in his sight nothing cools (%d)", R.heat);
    R.heat = bigo_heat_star(5); 
    unsigned t0 = t;
    man(-50, 0, t); man(0, 50, t); man(0, -50, t);
    for (int k = 0; k < 1200 && R.phase == BIGO_PHASE_PLAY; k++) { witness_ai_tick(&S, t += 50); walk(0.05f); bigo_run_tick(&R, &S, NULL, t); }
    CHECK(R.phase == BIGO_PHASE_DEAD && R.hp_men, "four Men at five stars kill a hero who stands still");
    printf("   standing still at five stars, four Men: dead in %.1f s, %d shots\n", (t - t0) / 1000.0, R.men_shots);

    printf("== a call brings them from out of sight ==\n");
    world(t);
    m = man(160, 0, t);
    citizen(30, 0, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    z = witness_ai_spawn_zombie(&S, 20, 0, 0, t);
    R.heat = bigo_heat_star(4);
    bigo_run_tick(&R, &S, NULL, t += 16);
    kill_it(z);
    for (int k = 0; k < 200; k++) { witness_ai_tick(&S, t += 50); walk(0.05f); bigo_run_tick(&R, &S, NULL, t); }
    CHECK(S.players[m].x < 90.0f && R.men_shots > 0, "the Man 160 m off came and opened fire (x %.0f, %d shots)", (double)S.players[m].x, R.men_shots);

    printf("== leaving zombies behind is not killing them ==\n");
    world(t);
    z = witness_ai_spawn_zombie(&S, 200, 0, 0, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    S.players[z].active = 0;
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(R.kills == 0, "recycled: no credit (%d)", R.kills);

    printf("== out of sight it heals like the shield: 4 s, then faster and faster ==\n");
    world(t); S.players[0].in_shoot = 0;
    nbox = 2; boxes[1] = (TBox){ 30, 10, 0, 4, 40, 4000 };   /* a wall right across the world */
    m = man(80, 0, t);
    R.heat = 130; R.chaos_ms = t; t0 = t;
    int at[4] = { 0, 0, 0, 0 };
    for (int k = 0; k < 400; k++) {
        witness_ai_tick(&S, t += 50); bigo_run_tick(&R, &S, NULL, t);
        if (t - t0 == 3950) at[0] = R.heat;
        if (t - t0 == 4050) at[1] = R.heat;
        if (t - t0 == 6050) at[2] = R.heat;
        if (R.heat == 0 && !at[3]) at[3] = (int)(t - t0);
    }
    CHECK(at[0] == 130 && at[1] == 126 && at[2] == 106, "nothing for 4 s, then 4, 8, 12 (%d %d %d)", at[0], at[1], at[2]);
    CHECK(at[3] >= 10500 && at[3] <= 12500 && R.stars == 0 && R.wanted == BIGO_WANTED_NO, "two stars gone in %.1f s, no key pressed", at[3] / 1000.0);

    printf("== your gun starts the clock again, and in front of people it is heat ==\n");
    world(t); S.players[0].in_shoot = 0;
    R.heat = 130; R.chaos_ms = t;
    for (int k = 0; k < 90; k++) bigo_run_tick(&R, &S, NULL, t += 50);
    int h1 = R.heat;
    S.players[0].is_shooting = 5; bigo_run_tick(&R, &S, NULL, t += 50); S.players[0].is_shooting = 0;
    for (int k = 0; k < 70; k++) bigo_run_tick(&R, &S, NULL, t += 50);
    CHECK(h1 == 126 && R.heat == 126 && R.wanted == BIGO_WANTED_SEARCHING, "a shot nobody saw: no heat, but the clock starts over (%d, %d)", h1, R.heat);
    world(t); S.players[0].in_shoot = 0;
    citizen(30, 0, t);
    for (int k = 0; k < 40; k++) { S.players[0].is_shooting = k % 4 == 0 ? 5 : 0; bigo_run_tick(&R, &S, NULL, t += 50); }
    CHECK(R.heat == 4, "two seconds of firing in the street, seen: +%d", R.heat);

    printf("== the crows are eyes: a roof hides you, a fast car loses them ==\n");
    world(t); S.players[0].in_shoot = 0;
    { int b = witness_ai_spawn_bird(&S, 30, 30, 0, t);
      CHECK(b > 0 && witness_ai_bird_sees_hero(&S, 70.0f) && !witness_ai_bird_sees_hero(&S, 30.0f), "in the open it sees you, from as far as it can");
      R.heat = 130; R.chaos_ms = t;
      for (int k = 0; k < 200; k++) bigo_run_tick(&R, &S, NULL, t += 50);
      CHECK(R.heat == 130 && R.wanted == BIGO_WANTED_CROWS, "10 s under its eye: nothing cools (%d)", R.heat);
      nbox = 2; boxes[1] = (TBox){ 0, 12, 0, 40, 1, 40 };   /* a roof */
      for (int k = 0; k < 280; k++) bigo_run_tick(&R, &S, NULL, t += 50);
      CHECK(R.heat == 0, "under a roof it all goes (%d)", R.heat);
      nbox = 1; R.heat = 30; R.chaos_ms = t;
      for (int k = 0; k < 280; k++) bigo_run_tick(&R, &S, NULL, t += 50);
      CHECK(R.heat == 0, "under one star nobody is looking (%d)", R.heat); }

    printf("== the street: more Men every star, and no end of people ==\n");
    world(t);
    for (int st = 1; st <= 5; st += 2) {
        for (int k = 0; k < 1200; k++) {
            S.players[0].health = 100; S.players[0].state = STATE_ALIVE; R.hero_hp_last = 100;
            R.heat = bigo_heat_star(st); R.chaos_ms = t;
            for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 1) S.players[i].active = 0;
            bigo_run_tick(&R, &S, NULL, t += 50); witness_ai_zombies_tick(&S, t);
        }
        int drivers = bigo_cars_foes(&R);   /* The Men at the wheel are extra */
        CHECK(men_alive() - drivers == bigo_men_count(st) && (drivers > 0) == (st >= 2), "%d stars: %d Men on foot (want %d), %d driving", st, men_alive() - drivers, bigo_men_count(st), drivers);
    }
    int fell = 0;
    for (int k = 0; k < 6000; k++) {
        S.players[0].health = 100; R.hero_hp_last = 100; R.heat = 0;
        for (int i = 1; i < MAX_CLIENTS && k % 100 == 0; i++) if (bigo_run_target_kind(&S, i) >= 3) { kill_it(i); fell++; break; }
        bigo_run_tick(&R, &S, NULL, t += 50); witness_ai_zombies_tick(&S, t);
    }
    int folk = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) folk += bigo_run_target_kind(&S, i) >= 3;
    CHECK(fell > 40 && folk >= 6, "after %d deaths the street still has people (%d)", fell, folk);

    CHECK(bigo_zombie_tough_pct(60) == 100 && bigo_zombie_tough_pct(160) == 200 && bigo_zombie_tough_pct(9999) == 600, "the horde hardens");
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
