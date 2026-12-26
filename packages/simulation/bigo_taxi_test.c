/* bigo_taxi_test.c -- `make test-bigo-taxi`: taxi missions, in the real city with the real cars.
 *   - who waits: on the road, spaced out, one down the first street, and as far to go as their ring's colour says;
 *   - the way there keeps to the streets and is the shortest;
 *   - stop in the ring and they get in; race through it and they jump back; on foot nothing happens;
 *   - the clock, the pay (quick, in a taxi, in a row), too late, the car blown up, a card chosen on the way;
 *   - a driver who brakes for the corners makes it in every kind of car, and one who dawdles does not. */
#include "../world/bigo_campus.h"
#include "../world/bigo_ground.h"
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include "zombie_values.h"
#include "shield_regen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

PlayerState *get_best_bot(void) { return NULL; }
void evolve_bot(PlayerState *a, PlayerState *b) { (void)a; (void)b; }
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

int street_car_kinds(void); int street_car_pm(int, int);
int taxi_waiting_max(void); int taxi_blocks_min(int); int taxi_blocks_max(int); int taxi_ring_cu(void); int taxi_time_ms(int, int); int taxi_xp(int); int taxi_flow(int);
int taxi_mood(int); int taxi_tip_pct(int); int taxi_cab_pct(int); int taxi_streak_pct(int); int taxi_tier_pick(int); int taxi_tier_pm(int, int); int taxi_board_ms(void); int taxi_bye_ms(void);
static const char *const NAME[] = { "rally car", "hatchback", "taxi", "pickup", "van", "muscle car", "The Men's", "off-roader", "wagon", "coupe", "SWAT van", "box truck", "school bus", "big rig" };

static CustomLevelData L;
static BigoCity C;
static ServerState S;
static BigoRun R;
#define T R.taxi
static PlayerState *const H = &S.players[0];
static unsigned t = 1000;
static int map_cb(const void **b) { *b = map_geo; return map_count; }

static void load(void) {
    static float f[12][LEVEL_BOXES_MAX];
    static int mi[LEVEL_BOXES_MAX];
    static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < L.count; i++) {
        const LevelBox *b = &L.boxes[i];
        const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z };
        for (int k = 0; k < 12; k++) f[k][i] = v[k];
        mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp;
    }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares);
    phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void fresh(unsigned seed) {
    bigo_city_init(&C, seed); bigo_city_build(&C, &L, 0, 0); load();
    memset(&S, 0, sizeof S);
    S.game_mode = MODE_ZOMBIES; S.scene_id = SCENE_CUSTOM_LEVEL;
    H->active = 1; H->state = STATE_ALIVE; H->health = 100; H->scene_id = SCENE_CUSTOM_LEVEL;
    bigo_city_spawn(&C, &H->x, &H->y, &H->z);
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    bigo_run_start(&R, seed, t, 0, NULL); bigo_run_choose(&R, 0, t);
    memset(R.have, 0, sizeof R.have);
}
/* the run's clock stands still at 5 s: no Men, nobody else */
static void tick(void) {
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &S.buggies[k];
        if (!b->active) continue;
        PlayerState *o = b->occupant_player_id >= 0 ? &S.players[b->occupant_player_id] : NULL;
        RallyInput in = rally_input_from_axes(o ? o->in_drive_fwd : 0, o ? o->in_drive_steer : 0, o ? o->in_jump : 0, 0, 0);
        simulate_rally_car_state(b, &in, 0.016f);
        if (o) { o->x = b->x; o->y = b->y; o->z = b->z; o->vx = o->vy = o->vz = 0; }
    }
    if (bigo_city_needs_refresh(&C, H->x, H->z)) { bigo_city_build_at(&C, &L, H->x, H->z); load(); }
    R.start_ms = t - 5000u;
    bigo_run_tick(&R, &S, &C, t += 16);
}
static BuggyState *car(int kind, float x, float z, float yaw) {
    BuggyState *b = &S.buggies[MAX_BUGGIES - 1];
    float y = 0;
    bigo_city_street_y(&C, x, z, &y);
    memset(b, 0, sizeof *b);
    b->active = 1; b->id = MAX_BUGGIES - 1; b->x = x; b->y = y + 2.0f; b->z = z; b->yaw = yaw; b->grounded = 1;
    rally_car_reset(b, 0); b->rally = 1; b->susp = 1; b->street = kind; b->health = bigo_cars_hull(b); b->scene_id = SCENE_CUSTOM_LEVEL;
    b->occupant_player_id = 0; H->in_vehicle = 1; H->vehicle_type = VEH_BUGGY; R.cars.mine[b->id] = 1;
    H->x = b->x; H->y = b->y; H->z = b->z;
    return b;
}
static void nobody_else(void) { for (int k = 0; k < MAX_BUGGIES - 1; k++) S.buggies[k].active = 0; }

/* somebody who can drive */
static void hands(const BuggyState *b, float tx, float tz, int most_kmh) { bigo_taxi_drive(&C, b, tx, tz, most_kmh, &H->in_drive_fwd, &H->in_drive_steer); }
/* the car is here now, standing: no crash in that */
static void set_down(BuggyState *b, float x, float z) {
    float y = b->y - 2.0f; bigo_city_street_y(&C, x, z, &y);
    b->x = x; b->z = z; b->y = y + 2.0f; b->vx = b->vz = b->vy = 0; R.cars.pvx[b->id] = R.cars.pvz[b->id] = 0; H->x = b->x; H->y = b->y; H->z = b->z;
}
/* put this fare in the car now */
static int aboard(int k) {
    BigoFare *f = &T.fare[k];
    BuggyState *b = &S.buggies[MAX_BUGGIES - 1];
    set_down(b, f->ring_x, f->ring_z);
    H->in_drive_fwd = H->in_drive_steer = 0;
    for (int i = 0; i < 80 && T.fare[k].state != BIGO_FARE_RIDES; i++) { tick(); R.phase = BIGO_PHASE_PLAY; }
    return T.fare[k].state == BIGO_FARE_RIDES;
}
static int on_highway(float x) { float P0 = (float)C.pitch; int i = (int)floorf(x / P0 + 0.5f); return bigo_highway(&C, i) && fabsf(x - (float)i * P0) <= 14.0f; }
static int waiting(int tier) { for (int k = 0; k < BIGO_FARES_MAX; k++) if (T.fare[k].state == BIGO_FARE_WAITS && (!tier || T.fare[k].tier == tier)) return k; return -1; }
static int count(void) { int n = 0; for (int k = 0; k < BIGO_FARES_MAX; k++) n += T.fare[k].state == BIGO_FARE_WAITS; return n; }

int main(void) {
    rally_rules_install();
    phys_set_street_car_rules(street_car_pm);
    witness_ai_set_map_hook(map_cb);

    printf("== the rules ==\n");
    int tiers[4] = { 0 };
    for (int q = 0; q < 100; q++) tiers[taxi_tier_pick(q)]++;
    CHECK(tiers[1] > 20 && tiers[2] > 20 && tiers[3] > 10, "all three colours come up (%d %d %d in 100)", tiers[1], tiers[2], tiers[3]);
    for (int k = 1; k <= 3; k++) CHECK(taxi_blocks_min(k) <= taxi_blocks_max(k) && (k == 1 || taxi_blocks_min(k) > taxi_blocks_max(k - 1)), "colour %d is its own distance", k);
    for (int k = 2; k <= 3; k++) CHECK(taxi_xp(k) > taxi_xp(k - 1) && taxi_flow(k) > taxi_flow(k - 1), "farther pays more");
    CHECK(taxi_tier_pm(1, 0) > 800 && taxi_tier_pm(1, 1) < 400 && taxi_tier_pm(3, 1) > 800 && taxi_tier_pm(3, 0) < 400 && taxi_tier_pm(2, 0) > 800 && taxi_tier_pm(2, 1) > 700, "red is close, yellow between, green far");
    CHECK(taxi_mood(60) == 2 && taxi_mood(20) == 1 && taxi_mood(2) == 0 && taxi_tip_pct(2) > taxi_tip_pct(1) && taxi_tip_pct(1) > taxi_tip_pct(0), "quicker pays more");
    CHECK(taxi_cab_pct(2) > 100 && taxi_cab_pct(0) == 100 && taxi_streak_pct(0) == 100 && taxi_streak_pct(3) > 100 && taxi_streak_pct(99) <= 200, "a taxi and a row of them pay more, up to a point");

    printf("== the way there ==\n");
    unsigned rng = 77;
    #define RND(n) ((rng = rng * 1103515245u + 12345u, (rng >> 8) % (unsigned)(n)))
    int legs_off = 0, down = 0, longer = 0, ways = 0, corners = 0;
    float P = 208.0f;
    for (int q = 0; q < 4500; q++) {
        if (q % 500 == 0) bigo_city_init_kind(&C, 0x5EEDu + (unsigned)q, q / 500);      /* in every kind of city */
        /* two places on streets, anywhere in a dozen blocks */
        float a[2], b[2], px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY]; int m;
        for (int e = 0; e < 2; e++) { float *v = e ? b : a; int ax = (int)RND(2), line = (int)RND(12) - 6; float wide = bigo_street_half(&C, !ax, line) - 3.0f; v[ax] = (float)line * P + ((float)RND(201) * 0.01f - 1.0f) * wide; v[1 - ax] = (float)RND((int)(12 * P)) - 6 * P; }
        { float y; if (!bigo_city_street_y(&C, a[0], a[1], &y) || !bigo_city_street_y(&C, b[0], b[1], &y)) continue; }      /* (a street bends out from under the edge of itself) */
        if (on_highway(a[0]) || on_highway(b[0])) continue;        /* nobody waits down there, and nobody wants to go there */
        int n = bigo_taxi_way(&C, a[0], a[1], 999.0f, b[0], b[1], px, pz, BIGO_TAXI_WAY, &m);
        ways++; corners += n - 1;
        CHECK(n >= 1 && n <= 5 && px[n - 1] == b[0] && pz[n - 1] == b[1], "it ends where they are going (%d points)", n);
        float lx = a[0], lz = a[1], y;
        for (int k = 0; k < n; k++) {
            for (int s = 1; s < 20; s++) if (!bigo_city_street_y(&C, lx + (px[k] - lx) * (float)s / 20.0f, lz + (pz[k] - lz) * (float)s / 20.0f, &y)) { legs_off++; break; }
            down += on_highway(lx) && on_highway(px[k]) && fabsf(pz[k] - lz) > 30.0f;
            lx = px[k]; lz = pz[k];
        }
        /* the shortest there is: every crossing beside each end against every one beside the other */
        float best = 1e9f;
        for (int ia = 0; ia < 4; ia++) for (int ib = 0; ib < 4; ib++) {
            float qx = (floorf(a[0] / P) + (float)(ia & 1)) * P, qz = (floorf(a[1] / P) + (float)(ia >> 1)) * P, wx = (floorf(b[0] / P) + (float)(ib & 1)) * P, wz = (floorf(b[1] / P) + (float)(ib >> 1)) * P, my;
            if (!bigo_city_street_y(&C, (a[0] + qx) * 0.5f, (a[1] + qz) * 0.5f, &my) || !bigo_city_street_y(&C, (b[0] + wx) * 0.5f, (b[1] + wz) * 0.5f, &my)) continue;
            if ((qz != wz && on_highway(qx) && on_highway(wx)) || (on_highway(qx) && fabsf(a[1] - qz) > 14.0f) || (on_highway(wx) && fabsf(b[1] - wz) > 14.0f)) continue;      /* (the streets go over the highway, not along it) */
            float d = fabsf(a[0] - qx) + fabsf(a[1] - qz) + fabsf(qx - wx) + fabsf(qz - wz) + fabsf(b[0] - wx) + fabsf(b[1] - wz);
            if (d < best) best = d;
        }
        if ((float)m * 2.0f > best + 62.0f) { longer++; if (longer < 4) printf("   (%.0f, %.0f) to (%.0f, %.0f): %d m, could be %.0f\n", a[0], a[1], b[0], b[1], m, best * 0.5f); }
    }
    CHECK(legs_off * 50 <= ways, "it keeps to the streets (%d of %d did not)", legs_off, ways);
    CHECK(down == 0 && ways > 2000, "nor does it go down onto the highway (%d of %d)", down, ways);
    CHECK(longer == 0, "and there is no shorter one (%d of %d)", longer, ways);
    printf("   %d ways, %.1f corners each\n", ways, (double)corners / ways);
    fresh(0x5EEDu);
    {   float px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY]; int n = bigo_taxi_way(&C, 90.0f, 95.0f, 999.0f, 3 * P, 60.0f, px, pz, BIGO_TAXI_WAY, NULL);
        float y; CHECK(n >= 2 && bigo_city_street_y(&C, px[0], pz[0], &y), "from the middle of a block it is back onto the road first"); }
    {   /* the same place, the other way round: the way you are going wins a tie */
        float px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY]; bigo_taxi_way(&C, 0.0f, 0.5f * P, 180.0f, P, 0.5f * P, px, pz, BIGO_TAXI_WAY, NULL); float down = pz[0];
        bigo_taxi_way(&C, 0.0f, 0.5f * P, 0.0f, P, 0.5f * P, px, pz, BIGO_TAXI_WAY, NULL);
        CHECK(down > 0.5f * P && pz[0] < 0.5f * P, "it does not ask you to turn round for nothing (%.0f, %.0f)", down, pz[0]); }

    printf("== who waits ==\n");
    int seen[4] = { 0 };
    for (unsigned seed = 1; seed <= 24; seed++) {
        fresh(seed * 7919u);
        for (int k = 0; k < 120; k++) tick();
        int f1 = waiting(0);
        CHECK(f1 >= 0 && T.fare[f1].tier == 1 && fabsf(T.fare[f1].stand_x) < bigo_street_half(&C, 1, 0) && T.fare[f1].stand_z > 60 && T.fare[f1].stand_z < P, "one waits down the first street, and has not far to go");
        for (int k = 0; k < 1200; k++) tick();
        int n = count();
        CHECK(n >= 3 && n <= taxi_waiting_max(), "%d wait within reach (seed %u)", n, seed);
        for (int k = 0; k < BIGO_FARES_MAX; k++) {
            const BigoFare *f = &T.fare[k];
            float y;
            if (!f->state) continue;
            seen[f->tier]++;
            CHECK(bigo_city_street_y(&C, f->stand_x, f->stand_z, &y) && fabsf(y - f->stand_y) < 0.01f && bigo_city_street_y(&C, f->ring_x, f->ring_z, &y) && fabsf(y - f->stand_y) < 0.01f, "at the kerb, the ring in the road, level");
            CHECK(bigo_city_street_y(&C, f->to_x, f->to_z, &y) && fabsf(y - f->to_y) < 0.01f, "going to a street");
            CHECK((float)f->metres * 2.0f >= ((float)taxi_blocks_min(f->tier) - 0.35f) * P && (float)f->metres * 2.0f <= ((float)taxi_blocks_max(f->tier) + 0.35f) * P, "as far as its colour says: tier %d, %d m", f->tier, f->metres);
            for (int q = 0; q < k; q++) if (T.fare[q].state) CHECK(T.fare[q].street != f->street, "one to a street");
        }
    }
    printf("   %d red, %d yellow, %d green over 24 cities\n", seen[1], seen[2], seen[3]);
    CHECK(seen[1] > 20 && seen[2] > 20 && seen[3] > 10, "all three wait");

    printf("== getting in ==\n");
    fresh(0x5EEDu);
    while (waiting(1) < 0) tick();
    nobody_else();
    int k = waiting(1); BigoFare *f = &T.fare[k];
    H->x = f->ring_x; H->z = f->ring_z; H->y = f->stand_y;
    for (int i = 0; i < 60; i++) { tick(); H->x = f->ring_x; H->z = f->ring_z; }
    CHECK(f->state == BIGO_FARE_WAITS && !T.riding, "on foot nobody gets in");
    BuggyState *b = car(2, f->ring_x, f->ring_z - 90.0f, 180.0f);
    float back = 0;
    for (int i = 0; i < 400 && b->z < f->ring_z + 40; i++) { H->in_drive_fwd = 1; H->in_drive_steer = 0; tick(); if (f->back > back) back = f->back; CHECK(f->state == BIGO_FARE_WAITS, "you are going too fast to get into"); if (f->state != BIGO_FARE_WAITS) break; }
    CHECK(back > 0.8f, "and they jump back from it (%.2f)", back);
    for (int i = 0; i < 200; i++) { b->vx = b->vz = 0; H->in_drive_fwd = 0; tick(); }
    CHECK(f->back < 0.01f, "then step up again");
    int xp0, was = T.done;
    CHECK(aboard(k), "stop in the ring and they get in");
    CHECK(T.riding == k + 1 && T.left_ms > 0 && T.left_ms == T.all_ms && !strncmp(R.toast, "NEXT STOP: ", 11), "and say where to: %s, %d m in %d s", R.toast, f->metres, T.all_ms / 1000);

    printf("== there ==\n");
    int left = T.left_ms; for (int i = 0; i < 60; i++) tick();
    CHECK(T.left_ms < left - 900 && T.left_ms > left - 1100, "the clock runs (%d ms in 960)", left - T.left_ms);
    int phase = R.phase; R.phase = BIGO_PHASE_OFFER; left = T.left_ms; unsigned t0 = t; for (int i = 0; i < 600; i++) tick(); R.phase = phase; tick();
    CHECK(t - t0 > 9000 && T.left_ms > left - 150, "but not while you choose a card (%d ms in %u)", left - T.left_ms, t - t0);
    set_down(b, f->to_x, f->to_z); b->vx = 60.0f / 112.5f; tick();
    CHECK(T.riding, "at 60 km/h they stay where they are");
    xp0 = R.xp; int fl0 = R.flow, tier = f->tier;
    set_down(b, f->to_x, f->to_z); tick();
    int pct = taxi_tip_pct(T.last_mood) * taxi_cab_pct(2) / 100, pays = (taxi_xp(tier) * pct + 50) / 100;
    CHECK(!T.riding && T.done == was + 1 && T.last == BIGO_TAXI_PAID && T.last_xp == pays, "paid: %d XP (%d %%)", T.last_xp, pct);
    CHECK(R.xp - xp0 == pays || R.level > 0 || R.phase == BIGO_PHASE_OFFER, "into your XP (%d)", R.xp - xp0);
    CHECK(R.flow > fl0 && T.score > 0, "and Flow, and score");
    CHECK(f->state == BIGO_FARE_LEAVES && f->glad, "they get out, and wave");
    R.phase = BIGO_PHASE_PLAY; R.pending_levels = 0; for (int i = 0; i < taxi_bye_ms() / 16 + 10; i++) { tick(); R.phase = BIGO_PHASE_PLAY; }
    CHECK(f->state != BIGO_FARE_LEAVES, "and go");

    /* in a row pays more; late breaks it */
    int first_pay = T.last_xp * 100 / taxi_xp(tier);
    while (waiting(0) < 0) { tick(); R.phase = BIGO_PHASE_PLAY; }
    k = waiting(0); f = &T.fare[k]; CHECK(aboard(k), "the next"); tier = f->tier;
    set_down(b, f->to_x, f->to_z); tick(); R.phase = BIGO_PHASE_PLAY;
    CHECK(T.streak == 2 && T.last_xp * 100 / taxi_xp(tier) >= first_pay + 5, "the second in a row pays more (%d %%, then %d %%)", first_pay, T.last_xp * 100 / taxi_xp(tier));
    while (waiting(0) < 0) { tick(); R.phase = BIGO_PHASE_PLAY; }
    k = waiting(0); f = &T.fare[k]; CHECK(aboard(k), "one more"); xp0 = R.xp; int late = T.late;
    for (int i = 0; i < 9000 && T.riding; i++) { b->vx = b->vz = 0; tick(); R.phase = BIGO_PHASE_PLAY; }
    CHECK(T.late == late + 1 && !T.streak && T.last == BIGO_TAXI_LATE && R.xp == xp0 && f->state == BIGO_FARE_LEAVES && !f->glad && T.best_streak == 2, "too slow: they get out, nothing is paid, and the row is over");
    while (waiting(0) < 0) { tick(); R.phase = BIGO_PHASE_PLAY; }
    k = waiting(0); f = &T.fare[k]; CHECK(aboard(k), "and one more");
    b->occupant_player_id = -1; H->in_vehicle = 0; H->x += 20; for (int i = 0; i < 30; i++) tick();
    CHECK(T.riding == k + 1, "you may get out: they sit there, and the clock runs");
    H->x += 60; b->health = 0; tick(); tick();
    CHECK(!T.riding && T.lost == 1 && f->state != BIGO_FARE_RIDES, "but if she blows up you have lost them");

    printf("== every car, every colour, in time ==\n");
    int rides[4] = { 0 }, made[4] = { 0 }, quick[4] = { 0 }, slow[4] = { 0 }, slow_n[4] = { 0 };
    float used[4] = { 0 };
    int every = 0, well = 0;      /* (this driver cuts a corner into a house now and then: nine rides a car are few, all of them together are not) */
    for (int kind = 0; kind < street_car_kinds(); kind++) {
        int got = 0, all = 0;
        for (unsigned seed = 1; seed <= 4; seed++) {
            if (getenv("RIDE") && (atoi(getenv("RIDE")) / 100 != kind || atoi(getenv("RIDE")) / 10 % 10 != (int)seed)) continue;      /* RIDE=831: kind 8, city 3, ring 1, step by step */
            fresh(seed * 104729u + (unsigned)kind);
            for (int i = 0; i < 1400; i++) tick();
            for (int want = 1; want <= 3; want++) {
                nobody_else();
                for (int i = 0; i < 3000 && waiting(want) < 0; i++) { tick(); R.phase = BIGO_PHASE_PLAY; nobody_else(); }
                k = waiting(want); if (k < 0) continue;
                f = &T.fare[k];
                b = car(kind, f->ring_x, f->ring_z, 0.0f);
                float px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY]; bigo_taxi_way(&C, b->x, b->z, 999.0f, f->to_x, f->to_z, px, pz, BIGO_TAXI_WAY, NULL);
                b->yaw = atan2f(-(px[0] - b->x), -(pz[0] - b->z)) * 57.29578f;
                if (!aboard(k)) continue;
                int dawdle = seed == 4, d0 = T.done; float left_was = 1.0f;
                for (int i = 0; i < 9000 && T.riding; i++) { left_was = (float)T.left_ms / (float)T.all_ms; hands(b, f->to_x, f->to_z, dawdle ? 32 : 125); if (getenv("RIDE") && atoi(getenv("RIDE")) % 10 == want && i % 125 == 0) { const BigoCampus *q = bigo_campus(&C); float u = 0, v = 0, a0 = 0, c0 = 0; if (q) { bigo_campus_uv(q, b->x, b->z, &u, &v); bigo_campus_uv(q, f->to_x, f->to_z, &a0, &c0); } printf("      %3d s: at %.0f, %.0f going to %.0f, %.0f, %.0f km/h, facing %.0f, %.0f s left\n", i * 16 / 1000, u, v, a0, c0, hypotf(b->vx, b->vz) * 0.5f * 60 * 3.6f / 3.6f, b->yaw, (double)T.left_ms * 0.001); } b->health = bigo_cars_hull(b); tick(); R.phase = BIGO_PHASE_PLAY; nobody_else(); }
                int ok = T.done > d0;
                if (!ok && !dawdle) { const BigoCampus *q = bigo_campus(&C); float u = -999, v = -999, m = 0; if (q) bigo_campus_uv(q, b->x, b->z, &u, &v); m = hypotf(f->to_x - f->ring_x, f->to_z - f->ring_z); printf("      (%s, city %u, ring %d: too late, %.0f from the door; the ride was %.0f; the university is %s, you at %.0f, %.0f of it)\n", NAME[kind], seed, want, hypotf(b->x - f->to_x, b->z - f->to_z), m, q ? "there" : "not", u, v); }
                if (dawdle) { slow_n[want]++; slow[want] += ok; continue; }
                rides[want]++; made[want] += ok; quick[want] += ok && T.last_mood == 2; all++; got += ok;
                used[want] += 1.0f - left_was;
            }
        }
        printf("   %-10s %d of %d in time\n", NAME[kind], got, all);
        CHECK(all >= 6 && got * 10 >= all * 7, "the %s is quick enough (%d of %d)", NAME[kind], got, all); every += all; well += got;
    }
    CHECK(well * 100 >= every * 90, "%d of %d in time", well, every);
    for (int q = 1; q <= 3; q++) {
        printf("   %-6s %d of %d in time with %.0f %% of the clock, %d speedy; at 32 km/h %d of %d\n", q == 1 ? "red" : q == 2 ? "yellow" : "green", made[q], rides[q], 100.0 * used[q] / (rides[q] ? rides[q] : 1), quick[q], slow[q], slow_n[q]);
        CHECK(slow[q] * 3 <= slow_n[q], "who dawdles does not make it (%d of %d)", slow[q], slow_n[q]);
    }
    printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
