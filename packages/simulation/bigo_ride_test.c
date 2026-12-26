/* bigo_ride_test.c -- `make test-bigo-ride`: The Men drive up (bigo_cars.c's rides, PARENA bigo_squad_rules.prn ride-*), through the real physics and
 * the real cities. Founder 2026-12-25: "i killed 1 and then got the squad of 3 called on me killed 2 more without a single wrench getting thrown and
 * then my wrenches went down super fast way too fast also the squad like insta spawned on me they need to like drive up".
 *   - nobody is put in the street near you: a car sets off streets away, after a while, and is never seen to appear;
 *   - it stops short of you and as many get out of it as were sent; the hit squad has the van;
 *   - three of them dead is two wrenches; when none of a squad is left the next one comes without being asked; nothing cools while they are on the way;
 *   - you drive: they stay behind you, and get out when you stop. Blow the car up and they are gone with it. On an island they come some other way. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "bigo_run.h"
#include "../world/bigo_lots.h"
#include "../world/bigo_ground.h"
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
int story_city(void); int story_men_most(int); int ride_stop_u(void); int street_car_men(void); int street_car_men_van(void); int story_star_at(int); int story_cool_after_ms(void); int traffic_cars(int); int traffic_lane_cu(void); int traffic_take_kmh(void); int street_car_pm(int, int); int street_car_kinds(void); int street_car_size(int, int);

static CustomLevelData L;
static BigoCity C;
static ServerState S;
static BigoRun R;
#define T R.story
static PlayerState *const H = &S.players[0];
static unsigned t = 1000;
static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_street_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { return bigo_city_route(&C, fx, fy, fz, tx, 1e9f, tz, wx, wz); }
static void load(void) {
    static float f[12][LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX];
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
static void hurt(ServerState *s, int slot, int amount, unsigned now) { (void)now; PlayerState *p = &s->players[slot]; p->health -= amount; if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; } }
static int g_arcade, g_seen;      /* g_seen: they have you in sight (nobody walks in this test, so whoever got out at a kerb would never come round the house) */
static void fresh(int kind, unsigned seed, float x, float z) {
    t += 60000u;
    bigo_city_init_kind(&C, seed, kind); bigo_city_build_at(&C, &L, x, z); load();
    memset(&S, 0, sizeof S); memset(&R, 0, sizeof R); S.game_mode = MODE_ZOMBIES; S.scene_id = SCENE_CUSTOM_LEVEL;
    H->active = 1; H->state = STATE_ALIVE; H->health = 100; H->scene_id = SCENE_CUSTOM_LEVEL;
    day_night_clock_init(&S.story_clock, 7u, 10); witness_ai_reset(seed, 0);
    witness_ai_set_map_hook(map_cb); witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb);
    bigo_run_start(&R, seed, t, 0, hurt); if (!g_arcade) bigo_story_start(&R, &S, &C, NULL, t); else bigo_run_choose(&R, 0, t);
    H->x = x; H->z = z; H->y = bigo_city_ground_y(&C, x, z); T.next_look_ms = t + 9000000u; bigo_hounds_keep_in(1);
}
static void cars(void) {
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &S.buggies[k]; if (!b->active) continue;
        PlayerState *o = b->occupant_player_id >= 0 ? &S.players[b->occupant_player_id] : NULL;
        RallyInput in = rally_input_from_axes(o ? o->in_drive_fwd : 0, o ? o->in_drive_steer : 0, o ? o->in_jump : 0, 0, 0);
        simulate_rally_car_state(b, &in, 0.016f);
        if (o) { o->x = b->x; o->y = b->y; o->z = b->z; o->vx = o->vy = o->vz = 0; }
    }
}
static void tick(void) {
    t += 16; H->health = 100; H->state = STATE_ALIVE;
    if (bigo_city_needs_refresh(&C, H->x, H->z)) { bigo_city_build_at(&C, &L, H->x, H->z); load(); }
    cars(); witness_ai_zombies_tick(&S, t); bigo_run_tick(&R, &S, &C, t); R.xp = 0; if (g_seen) { T.seen_ms = t; T.last_x = H->x; T.last_z = H->z; }
}

static int men(int afoot) { int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += bigo_run_target_kind(&S, i) == 4 && (afoot < 0 || !S.players[i].in_vehicle == afoot); return n; }
static float off(const PlayerState *p) { float dx = p->x - H->x, dz = p->z - H->z; return sqrtf(dx * dx + dz * dz); }
static float car_off(int k) { float dx = S.buggies[k].x - H->x, dz = S.buggies[k].z - H->z; return sqrtf(dx * dx + dz * dz); }
/* what came of a squad: how long until the first of them stood in the street, how near its car was when it was first there, and where it stopped */
typedef struct { float first_s, all_s, born, stopped, nearest_new; int got_out, cars, vans, seen_born; } Came;
static Came wait_for(int want, float most_s) {
    Came w = { -1, -1, 999, -1, 999, 0, 0, 0, 0 }; unsigned t0 = t; int was[MAX_BUGGIES], had[MAX_CLIENTS]; float px = H->x, pz = H->z, py = H->y;
    for (int k = 0; k < MAX_BUGGIES; k++) was[k] = R.cars.ride[k] == BIGO_RIDE_COMES;
    for (int i = 0; i < MAX_CLIENTS; i++) had[i] = bigo_run_target_kind(&S, i) == 4;
    while ((float)(t - t0) * 0.001f < most_s) {
        tick(); H->x = px; H->z = pz; H->y = py; H->vx = H->vz = 0;
        for (int k = 0; k < MAX_BUGGIES; k++) {
            int now_ = R.cars.ride[k] == BIGO_RIDE_COMES;
            if (now_ && !was[k]) {
                float d = car_off(k), dx = S.buggies[k].x - H->x, dz = S.buggies[k].z - H->z; w.cars++; w.vans += S.buggies[k].street == street_car_men_van(); if (d < w.born) w.born = d;
                w.seen_born += d < 175.0f && (dx * -sinf(H->yaw * 0.0174533f) + dz * -cosf(H->yaw * 0.0174533f)) / d > 0.6f && witness_ai_clear_between(&S.players[R.cars.foe[k]], H);
            }
            if (R.cars.ride[k] == BIGO_RIDE_STOPS && w.stopped < 0) w.stopped = car_off(k);
            was[k] = now_;
        }
        for (int i = 1; i < MAX_CLIENTS; i++) {
            int m = bigo_run_target_kind(&S, i) == 4 && !S.players[i].in_vehicle;
            if (m && !had[i]) { w.got_out++; if (off(&S.players[i]) < w.nearest_new) w.nearest_new = off(&S.players[i]); if (w.first_s < 0) w.first_s = (float)(t - t0) * 0.001f; }
            had[i] = m;
        }
        if (w.got_out >= want && w.all_s < 0) { w.all_s = (float)(t - t0) * 0.001f; break; }
    }
    return w;
}
static int kill_one(void) { for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 4 && !S.players[i].in_vehicle && S.players[i].state != STATE_DEAD) { hurt(&S, i, 9999, t); tick(); tick(); return 1; } return 0; }

int main(void) {
    rally_rules_install(); phys_set_street_car_rules(street_car_pm);
    static const float at[4][2] = { { -104, 4 }, { 312, -620 }, { -520, 316 }, { 520, 936 } };
    {   /* twenty calls from four places, two of them off the road: a yard, a car park. It goes to the kerb nearest to you, and is not still trying a minute later */
        printf("== twenty calls ==\n"); int late = 0, short_ = 0; float sum = 0, most = 0; for (int q = 0; q < 20; q++) { int p = q % 4; fresh(BIGO_KIND_CLASSIC, (unsigned)story_city(), at[p][0], at[p][1]); for (int k = 0; k < 120 + q * 37; k++) tick();
            witness_ai_spawn_the_men(&S, 0, 85, 15, H->x + 14, H->y, H->z + 6, t); tick(); tick(); kill_one(); Came w = wait_for(3, 60); late += w.first_s < 0 || w.first_s > 40; short_ += w.stopped > 135 || w.nearest_new > 135; sum += w.first_s; most = fmaxf(most, w.first_s); }
        printf("  %.0f s on the whole, %.0f at the most\n", sum / 20, most); CHECK(!late && !short_, "%d late, %d let them out a long way off", late, short_);
    }
    printf("== the founder's afternoon ==\n");
    for (int p = 0; p < 4; p++) {
        fresh(BIGO_KIND_CLASSIC, (unsigned)story_city(), at[p][0], at[p][1]); for (int k = 0; k < 120; k++) tick();
        witness_ai_spawn_the_men(&S, 0, 85, 15, H->x + 14, H->y, H->z + 6, t); tick(); tick();
        CHECK(kill_one() && T.stars == 1 && T.heat >= 90, "one of The Men dead: %d wrenches, heat %d", T.stars, T.heat);
        Came w = wait_for(3, 60);
        printf("  corner %d: %d get out after %.0f s (the last at %.0f), nearest %.0f away; %d cars, first there %.0f away, stopped at %.0f\n", p, w.got_out, w.first_s, w.all_s, w.nearest_new, w.cars, w.born, w.stopped);
        CHECK(w.got_out == 3 && w.cars == 1 && !w.vans, "three, in one car (%d in %d)", w.got_out, w.cars);
        CHECK(w.first_s > 11 && w.first_s < 40, "they take their time (%.0f s)", w.first_s);
        CHECK(w.born > 110 && !w.seen_born && w.nearest_new > 22, "nobody appears before your eyes: the car %.0f away, a Man %.0f", w.born, w.nearest_new);
        CHECK(T.heat >= 90 && T.stars == 1, "and nothing cooled on the way (%d)", T.heat);
        kill_one(); CHECK(T.stars == 1, "two dead is one wrench (%d, heat %d)", T.stars, T.heat); kill_one(); CHECK(T.stars == 2, "three dead is two (%d, heat %d)", T.stars, T.heat);
        g_seen = 1; int up = 0; for (int k = 0; k < 6 && T.stars < 3; k++) { while (kill_one()) up++; w = wait_for(3, 60); }
        g_seen = 0;
        CHECK(T.stars >= 3, "and so on: %d wrenches after %d more", T.stars, up);
        for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 4) { witness_ai_despawn_body(&S, i); R.person[i] = 0; } bigo_cars_foes_gone(&R, &S); R.men_due = 0; R.men_on = 0; R.next_men_ms = t; T.seen_ms = t; T.last_x = H->x; T.last_z = H->z; T.heat = 600;
        w = wait_for(6, 70); printf("            the hit squad: %d get out after %.0f s, %d vans, stopped at %.0f\n", w.got_out, w.first_s, w.vans, w.stopped);
        CHECK(w.vans == 1 && w.got_out >= 6, "the hit squad comes in its van (%d of them, %d vans)", w.got_out, w.vans);
    }
    printf("== it cools, but not at once ==\n");
    {
        fresh(BIGO_KIND_CLASSIC, (unsigned)story_city(), at[0][0], at[0][1]); for (int k = 0; k < 60; k++) tick();
        T.heat = story_star_at(5) + 40; T.seen_ms = t; T.last_x = H->x; T.last_y = H->y; T.last_z = H->z; tick(); CHECK(T.stars == 5, "five wrenches");
        unsigned t0 = t; int at_[6] = { 0 }; H->y += 3000.0f;      /* nobody finds you there */
        for (int k = 0; k < 60 * 420 && T.stars; k++) { float y = H->y; tick(); H->y = y; R.men_due = 0; bigo_cars_foes_gone(&R, &S); R.next_men_ms = t + 99999u; for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&S, i) == 4) witness_ai_despawn_body(&S, i); if (!at_[T.stars]) at_[T.stars] = (int)((t - t0) / 1000u); }
        printf("  from five: four after %d s, three %d, two %d, one %d, none %d\n", at_[4], at_[3], at_[2], at_[1], at_[0]);
        CHECK(!T.stars && at_[0] > 100 && at_[0] < 300 && at_[1] - at_[2] > 15 && at_[0] - at_[1] > 15, "minutes, not seconds (%d s)", at_[0]);
        fresh(BIGO_KIND_CLASSIC, (unsigned)story_city(), at[0][0], at[0][1]); T.heat = 97; T.seen_ms = t; tick(); t0 = t; H->y += 3000.0f;
        for (int k = 0; k < 60 * 200 && T.stars; k++) { float y = H->y; tick(); H->y = y; }
        printf("  one of them dead, and you out of sight: %.0f s\n", (float)(t - t0) * 0.001f); CHECK((t - t0) > 25000u, "they come and look first (%.0f s)", (float)(t - t0) * 0.001f);
    }
    printf("== you drive ==\n");
    {
        fresh(BIGO_KIND_CLASSIC, (unsigned)story_city(), at[0][0], at[0][1]); for (int k = 0; k < 60; k++) tick();
        int c = bigo_cars_put(&R, &S, 0x77u, 2, 17, H->x, H->y, H->z, 0); BuggyState *b = &S.buggies[c]; b->occupant_player_id = 0; H->in_vehicle = 1; H->vehicle_type = VEH_BUGGY; T.heat = 300; T.seen_ms = t; tick();
        int came = 0, out = 0; for (int k = 0; k < 60 * 40; k++) { b->vx = 0; b->vz = -0.6f; b->x = at[0][0]; if (b->z < -300) b->z = 4; T.heat = 300; T.seen_ms = t; b->health = 320; H->in_drive_fwd = 0; tick(); came |= bigo_rides_aboard(&R) > 0; out += men(1) > 0; }
        (void)out; CHECK(came, "they come after you");
        b->occupant_player_id = -1; H->in_vehicle = 0; H->vehicle_type = VEH_NONE; H->x = b->x + 5; H->z = b->z; H->y = bigo_city_ground_y(&C, H->x, H->z); b->vz = 0;
        Came w = wait_for(1, 60); CHECK(w.got_out || men(1), "and get out when you do (%.0f s)", w.first_s);
    }
    printf("== blown up on the way ==\n");
    {
        fresh(BIGO_KIND_CLASSIC, (unsigned)story_city(), at[1][0], at[1][1]); for (int k = 0; k < 60; k++) tick(); T.heat = 300; T.seen_ms = t; T.last_x = H->x; T.last_y = H->y; T.last_z = H->z; int q = -1;
        for (int k = 0; k < 60 * 30 && q < 0; k++) { tick(); for (int i = 0; i < MAX_BUGGIES; i++) if (R.cars.ride[i] == BIGO_RIDE_COMES) q = i; }
        CHECK(q >= 0, "one on its way"); int dead = R.men_killed, in = q >= 0 ? R.cars.load[q] + 1 : 0; if (q >= 0) { bigo_cars_shoot(&R, &S, q, 9999); tick(); tick(); tick(); }
        CHECK(R.men_killed == dead + in && in == 4 && T.stars >= 3, "all %d of them (%d), and %d wrenches", in, R.men_killed - dead, T.stars);
    }
    printf("== you are long gone ==\n");
    {
        fresh(BIGO_KIND_CLASSIC, (unsigned)story_city(), at[0][0], at[0][1]); for (int k = 0; k < 60; k++) tick(); T.heat = 300; T.seen_ms = t - 9000u; T.last_x = H->x + 900; T.last_y = H->y; T.last_z = H->z; float px = H->x, pz = H->z; int came = 0;
        for (int k = 0; k < 60 * 25; k++) { tick(); H->x = px; H->z = pz; came += bigo_rides_aboard(&R) > 0; }
        CHECK(!came && !bigo_rides_coming(&R), "they look where you were, a long way off: no car comes here (%d)", came);
    }
    printf("== every kind of city, STORY's rules and ARCADE's in turn ==\n");
    for (int kind = 0; kind < BIGO_KINDS; kind++) for (g_arcade = kind & 1; g_arcade < 2; g_arcade += 2) {
        float x, y, z; bigo_city_init_kind(&C, 0x5EEDu + (unsigned)kind, kind); bigo_city_spawn(&C, &x, &y, &z); fresh(kind, 0x5EEDu + (unsigned)kind, x, z); H->y = y;
        for (int k = 0; k < 30; k++) tick();
        if (g_arcade) { R.start_ms = t - 100000u; R.next_men_ms = t; } else { T.heat = 300; T.seen_ms = t; T.last_x = H->x; T.last_y = H->y; T.last_z = H->z; }
        int want = (g_arcade ? 2 : 4) - men(1);      /* (one on his round is one of them) */
        Came w = wait_for(want, 80);
        printf("  city %d %s: %d after %.0f s, nearest %.0f; %d cars from %.0f, stopped at %.0f\n", kind, g_arcade ? "ARCADE" : "STORY ", w.got_out, w.first_s, w.nearest_new, w.cars, w.born, w.stopped);
        CHECK(w.got_out >= want && w.first_s > 9 && w.first_s < 60 && w.nearest_new > 20 && !w.seen_born, "city %d: %d after %.0f s, %.0f away", kind, w.got_out, w.first_s, w.nearest_new);
    }
    g_arcade = 0;
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
