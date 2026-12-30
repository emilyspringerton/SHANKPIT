/* bigo_throw_test.c -- `make test-bigo-throw`: the red ones throw (bigo_throw.c), both sides, headless against real witness_ai zombies.
 *   - yours lifts one of its own (never a TITAN or another red), holds it, and it lands where they stand thickest;
 *   - they go down and stay down a while, and the one thrown is on its feet among them;
 *   - what is thrown decides: FROST freezes them, ROT rots them, JITTER hurts more;
 *   - the city's red ones do it to your horde, and to you if you stand there, but never kill you with it;
 *   - kill the thrower: it is dropped, nobody is hurt. Kill the thrown: it lands dead, half as hard, no strain;
 *   - not through a wall, not at one alone close by, not again at once; and with no horde of yours the city throws nobody. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static ServerState S;
static BigoRun R;
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
typedef struct { float x, y, z, w, h, d; } TBox;
static TBox boxes[2];
static int map_cb(const void **b) { *b = boxes; return 2; }
static unsigned t;
#define MINE(k) (MAX_CLIENTS + (k))

static void fresh(void) {
    memset(&S, 0, sizeof S); memset(boxes, 0, sizeof boxes);
    S.game_mode = MODE_ZOMBIES;
    PlayerState *h = &S.players[0];
    h->active = 1; h->state = STATE_ALIVE; h->health = 100; h->shield = 100; h->on_ground = 1; h->current_weapon = WPN_HAMMER;
    h->z = 60.0f;
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    t += 100000u;
    bigo_run_start(&R, 42u, t, 0, NULL);
    bigo_run_choose(&R, 0, t);
    R.part[BIGO_PART_LASER] = 0;
    t += 16; bigo_run_tick(&R, &S, NULL, t);   /* the strains are the run's: its first tick hands them out */
}
static void step(void) { t += 16; R.xp = 0; bigo_run_tick(&R, &S, NULL, t); }
static int zombie(float x, float z, int strain, int hp) {
    int i = witness_ai_spawn_zombie(&S, x, 0.0f, z, t);
    witness_ai_set_zombie_strain(&S, i, strain);
    S.players[i].health = hp;
    return i;
}
static const BigoThrow *first(void) { for (int k = 0; k < BIGO_THROWS_MAX; k++) if (R.throws[k].state) return &R.throws[k]; return NULL; }
static int until(int state, int ms) { for (int e = 0; e < ms; e += 16) { const BigoThrow *q = first(); if ((q ? q->state : 0) == state) return 1; step(); } return 0; }
/* a red one of yours, load beside it, three of them 30 m off */
static int foe[3];
static void mine(int load) {
    fresh();
    for (int k = 0; k < 3; k++) foe[k] = zombie(30.0f, (float)k * 3.0f, 0, 10000);
    bigo_run_raise(&R, BIGO_ALLY_BROOD, BIGO_STRAIN_CLIMBER, 0, 0, 0, t);
    bigo_run_raise(&R, BIGO_ALLY_BROOD, load, 3, 0, 0, t);
}
static int lost(void) { int n = 0; for (int k = 0; k < 3; k++) n += 10000 - S.players[foe[k]].health; return n; }

int main(void) {
    float lift, tumble;
    int hurt[BIGO_STRAINS];
    witness_ai_set_map_hook(map_cb);

    printf("== yours ==\n");
    mine(0);
    CHECK(until(BIGO_THROW_LIFT, 1000) && first()->thrower == MINE(0) && first()->cargo == MINE(1), "the red one takes hold of the other");
    float top = 0; for (int k = 0; k < 35; k++) { step(); if (R.clones[1].y > top) top = R.clones[1].y; }
    bigo_throw_pose(&R, MINE(0), t, &lift, &tumble); CHECK(top > HU(5.0f) && lift > 0.9f, "over its head (%.1f up)", (double)top);
    CHECK(until(BIGO_THROW_FLY, 1000) && R.throws_yours == 1, "and away");
    top = 0; float far_x = 0; int before = lost();
    while (first() && first()->state == BIGO_THROW_FLY) { step(); if (R.clones[1].y > top) top = R.clones[1].y; far_x = R.clones[1].x; }
    CHECK(top > 9.0f && fabsf(far_x - 30.0f) < 7.0f && R.clones[1].y < 1.0f, "an arc %.0f m high, down among them at %.0f", (double)top, (double)far_x);
    CHECK(R.bowled == 3 && lost() - before > 200, "all three go down (%d) and are hurt (%d)", R.bowled, lost() - before);
    witness_ai_tick(&S, t);
    CHECK(S.players[foe[0]].in_fwd == 0.0f && S.players[foe[1]].in_fwd == 0.0f, "they lie there");
    bigo_throw_pose(&R, foe[0], t, &lift, &tumble); CHECK(tumble < -60.0f, "on their backs (%.0f)", (double)tumble);
    before = lost(); for (int k = 0; k < 60; k++) step();
    CHECK(R.clones[1].active && lost() > before, "and it is up and biting before they are");
    CHECK(R.throws_yours == 1, "not again at once");
    for (int g = 0; g < BIGO_STRAINS; g++) {
        mine(g);
        for (int k = 0; k < 200 && !R.bowled; k++) step();
        hurt[g] = lost();
        int frozen = R.z_brood_frost_ms[foe[1]] > t, rot = R.z_brood_rot_ms[foe[1]] > t;
        if (g == BIGO_STRAIN_TITAN || g == BIGO_STRAIN_CLIMBER) CHECK(R.throws_yours == 0, "nobody throws a %s", bigo_run_strain_name(g));
        else CHECK(R.bowled == 3 && frozen == (g == BIGO_STRAIN_FROST) && rot == (g == BIGO_STRAIN_ROT), "%s lands as what it is (%d down, frozen %d, rotting %d)", bigo_run_strain_name(g), R.bowled, frozen, rot);
    }
    CHECK(hurt[BIGO_STRAIN_JITTER] > hurt[0] * 3 / 2, "a JITTER lands clawing (%d, %d)", hurt[BIGO_STRAIN_JITTER], hurt[0]);

    {   /* three on the run: it lands where they will be */
        mine(0);
        for (int k = 0; k < 250 && !R.bowled && !(R.throws_yours && !first()); k++) { for (int q = 0; q < 3; q++) if (R.z_down_ms[foe[q]] <= t) S.players[foe[q]].z += 0.25f; step(); }
        CHECK(R.bowled >= 2, "running, 15 metres a second: %d down", R.bowled);
    }

    printf("== when not ==\n");
    mine(0); boxes[1] = (TBox){ 15, 10, 0, 1, 40, 200 }; for (int k = 0; k < 120; k++) { R.clones[0].x = 0; R.clones[0].z = 0; step(); }
    CHECK(R.throws_yours == 0, "not through a wall");
    fresh(); zombie(14, 0, 0, 10000); bigo_run_raise(&R, BIGO_ALLY_BROOD, BIGO_STRAIN_CLIMBER, 0, 0, 0, t); bigo_run_raise(&R, BIGO_ALLY_BROOD, 0, 2, 0, 0, t); step(); step();
    CHECK(!first(), "one alone, close by, is not worth it");
    fresh(); zombie(0, 0, BIGO_STRAIN_CLIMBER, 100); zombie(3, 0, 0, 100); S.players[0].x = 30; S.players[0].z = 0; for (int k = 0; k < 120; k++) step();
    CHECK(!first() && !R.throws_theirs, "no horde of yours: the city throws nobody");

    printf("== theirs ==\n");
    int red, load;
#define THEIRS(strain) do { fresh(); red = zombie(0, 0, BIGO_STRAIN_CLIMBER, 1000); load = zombie(3, 0, strain, 1000); \
        for (int k = 0; k < 3; k++) { bigo_run_raise(&R, BIGO_ALLY_BROOD, 4, 30, 0, (float)k * 3.0f, t); R.clones[k].held_ms = t + 60000u; } } while (0)
    THEIRS(BIGO_STRAIN_FROST);
    CHECK(until(BIGO_THROW_LIFT, 1000) && first()->thrower == red && first()->cargo == load && strstr(R.toast, "SHOOT IT"), "the city's red one does it too, and you are told (%s)", R.toast);
    int hp = R.clones[1].hp;
    until(BIGO_THROW_FLY, 1000); until(BIGO_THROW_NONE, 3000);
    CHECK(R.throws_theirs == 1 && R.clones[1].hp < hp && R.c_down_ms[1] > t && R.clones[1].slow_ms > t, "yours are bowled over, hurt and frozen");
    CHECK(S.players[load].state == STATE_ALIVE && fabsf(S.players[load].x - 30.0f) < 7.0f, "and there is one among them (%.0f)", (double)S.players[load].x);
    THEIRS(0); S.players[0].x = 31; S.players[0].z = 3; S.players[0].health = 5; S.players[0].shield = 0;
    until(BIGO_THROW_FLY, 2000); until(BIGO_THROW_NONE, 3000);
    CHECK(S.players[0].health == 1 && S.players[0].state == STATE_ALIVE, "you in the middle of it: hurt, not killed (%d)", S.players[0].health);

    printf("== when it goes wrong ==\n");
    THEIRS(0); until(BIGO_THROW_LIFT, 1000); for (int k = 0; k < 30; k++) step();
    S.players[red].health = 0; S.players[red].state = STATE_DEAD; hp = R.clones[1].hp;
    until(BIGO_THROW_NONE, 2000);
    CHECK(R.throws_spoiled == 1 && !R.throws_theirs && R.clones[1].hp == hp && S.players[load].y < 0.5f && S.players[load].x < 6.0f, "shoot the thrower: it drops the other at its feet (%.1f, %.1f up)", (double)S.players[load].x, (double)S.players[load].y);
    THEIRS(BIGO_STRAIN_FROST); until(BIGO_THROW_FLY, 2000); for (int k = 0; k < 10; k++) step();
    CHECK(S.players[load].y > 4.0f, "in the air");
    S.players[load].health = 0; S.players[load].state = STATE_DEAD; hp = R.clones[1].hp;
    until(BIGO_THROW_NONE, 3000);
    CHECK(R.clones[1].hp < hp && R.clones[1].slow_ms <= t && S.players[load].y < 0.5f, "shoot it out of the air: it lands dead, without its frost (%d hurt)", hp - R.clones[1].hp);
    int low = 1; for (int k = 0; k < BIGO_LUMPS_MAX; k++) low &= !R.lumps[k].amount || R.lumps[k].y < 1.0f;
    for (int k = 0; k < BIGO_STRANDS_MAX; k++) low &= !R.strands[k].strain || R.strands[k].y < 1.0f;
    CHECK(low, "what it leaves lies on the ground");

    printf("== a TITAN and your car ==\n");
    BuggyState *car = &S.buggies[0];
#define IN_CAR() do { fresh(); PlayerState *h = &S.players[0]; h->z = 0; h->in_vehicle = 1; h->vehicle_type = VEH_BUGGY; \
        *car = (BuggyState){ 0 }; car->active = 1; car->occupant_player_id = 0; car->health = 300; car->y = 2.0f; R.cars.mine[0] = 1; R.cars.next_foe_ms = t + 9999999u; } while (0)
#define CAR_UNTIL(st) for (int e = 0; e < 300 && R.car_throw.state != (st); e++) step()
    IN_CAR(); car->vx = 1.5f; zombie(8, 0, BIGO_STRAIN_TITAN, 1000); step(); step();
    CHECK(R.car_throw.state == BIGO_THROW_NONE, "at speed it cannot get a grip");
    IN_CAR(); zombie(8, 0, 0, 1000); step(); step(); CHECK(R.car_throw.state == BIGO_THROW_NONE, "only a TITAN can");
    IN_CAR(); red = zombie(8, 0, BIGO_STRAIN_TITAN, 1000); step();
    CHECK(R.car_throw.state == BIGO_THROW_LIFT && strstr(R.toast, "HAS YOUR CAR"), "caught standing: it has your car");
    for (int k = 0; k < 50; k++) step();
    bigo_throw_pose(&R, red, t, &lift, &tumble); CHECK(car->y > HU(13.0f) && fabsf(S.players[0].y - car->y) < 0.1f && lift > 0.9f, "over its head, with you in it (%.0f up)", (double)car->y);
    CAR_UNTIL(BIGO_THROW_FLY); top = 0; float turned = 0;
    { for (int k = 0; k < 10; k++) step(); float hx0 = car->x, hz0 = car->z; t += 5000; step();
      CHECK(R.car_throw.state == BIGO_THROW_FLY && fabsf(car->x - hx0) + fabsf(car->z - hz0) < 9.0f, "you stop to pick a card: it hangs there, and goes on from there"); }
    for (int e = 0; e < 300 && R.car_throw.state; e++) { step(); if (car->y > top) top = car->y; if (car->pitch > turned) turned = car->pitch; }
    float went = sqrtf((car->x - 8) * (car->x - 8) + car->z * car->z);
    CHECK(R.cars_thrown == 1 && went > 18.0f && top > 18.0f && turned > 300.0f, "thrown %.0f m, %.0f up, over and over (%.0f)", (double)went, (double)top, (double)turned);
    CHECK(car->health == 190 && car->occupant_player_id == 0 && S.players[0].in_vehicle && car->pitch == 0.0f && car->y < 3.0f, "it lands on its wheels, dented, you still at the wheel (%d)", car->health);
    CHECK(S.players[0].shield + S.players[0].health < 200 && S.players[0].state == STATE_ALIVE, "and shaken (%d+%d)", S.players[0].health, S.players[0].shield);
    S.players[red].x = car->x + 6; S.players[red].z = car->z; step(); step(); CHECK(!R.car_throw.state, "not again at once");
    IN_CAR(); red = zombie(8, 0, BIGO_STRAIN_TITAN, 1000); for (int k = 0; k < 50; k++) step();
    S.players[red].health = 0; S.players[red].state = STATE_DEAD; for (int k = 0; k < 60; k++) step();
    CHECK(!R.car_throw.state && !R.cars_thrown && car->health == 300 && car->y < 3.0f, "kill it first: the car drops, whole (%d, %.1f up)", car->health, (double)car->y);
    IN_CAR(); red = zombie(8, 0, BIGO_STRAIN_TITAN, 1000); for (int k = 0; k < 3; k++) { bigo_run_raise(&R, BIGO_ALLY_BROOD, 4, 38, 0, (float)k * 4.0f, t); R.clones[k].held_ms = t + 60000u; }
    CAR_UNTIL(BIGO_THROW_FLY); CAR_UNTIL(BIGO_THROW_NONE);
    CHECK(fabsf(car->x - 38) < 8 && R.c_down_ms[1] > t, "with a horde of yours in reach it throws you into them (%.0f)", (double)car->x);
    IN_CAR(); S.players[0].in_vehicle = 0; car->occupant_player_id = 9; R.cars.foe[0] = 9; S.players[0].z = 60; S.players[9].active = 1; S.players[9].health = 100;
    bigo_run_raise(&R, BIGO_ALLY_BROOD, BIGO_STRAIN_TITAN, 8, 0, 0, t); R.clones[0].think_ms = t + 99999u; bigo_throw_cars(&R, &S, NULL, t += 16);
    CHECK(R.car_throw.state == BIGO_THROW_LIFT && strstr(R.toast, "THEIR CAR"), "and yours does it to The Men");

    printf("== the launcher's jets ==\n");
    {
        PlayerState *h = &S.players[0]; int up = 0, back = 0; float hi = 0;
#define FLY() do { h->vy -= 0.075f; h->y += h->vy; if (h->y <= 0) { h->y = 0; h->vy = 0; h->on_ground = 1; } else h->on_ground = 0; step(); } while (0)
        fresh(); R.jet_want = 1; h->current_weapon = WPN_MISSILE; for (int k = 0; k < 30; k++) FLY();
        CHECK(h->y == 0.0f && !R.jet_on, "no launcher, no jets");
        R.launcher = 1; R.jet_fuel = 161800.0f; h->current_weapon = WPN_AR; for (int k = 0; k < 30; k++) FLY();
        CHECK(h->y == 0.0f, "only with it in your hands");
        h->current_weapon = WPN_MISSILE;
        while (up < 1000 && (R.jet_on || !up)) { FLY(); up++; if (h->y > hi) hi = h->y; }
        CHECK(up * 16 > 3150 && up * 16 < 3350, "1.618 times Pharah's two seconds (%d ms)", up * 16);
        CHECK(hi > 45.0f, "%.0f units up", (double)hi);
        float worst = 0; while (!h->on_ground && back++ < 3000) { FLY(); if (h->vy < worst) worst = h->vy; }
        CHECK(worst > -0.45f && bigo_run_jet_left(&R) < 0.05f, "empty they still break the fall (%.2f), and nothing fills in the air", (double)worst);
        R.jet_fuel = 161800.0f; h->y = 0; h->vy = 0; h->on_ground = 1; hi = 0;
        for (int k = 0; k < 60; k++) { t -= 15; FLY(); if (h->y > hi) hi = h->y; }
        CHECK(hi > 15.0f, "a slow frame's steps, a millisecond apart, lift the same (%.0f)", (double)hi);
        while (R.jet_on) FLY();
        while (!h->on_ground) FLY();
        R.jet_want = 0; for (back = 0; bigo_run_jet_left(&R) < 1.0f && back < 1000; back++) FLY();
        CHECK(back * 16 > 3400 && back * 16 < 3750, "full again after %d ms on the ground", back * 16);
    }

    printf("\nthrows: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail != 0;
}
