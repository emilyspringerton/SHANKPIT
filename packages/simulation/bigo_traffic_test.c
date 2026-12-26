/* bigo_traffic_test.c -- `make test-bigo-traffic`: people driving about in STORY (bigo_traffic.h), through the real physics and city.
 *   - they come, never beside you or in front of your eyes, and are gone when you are;
 *   - they stay in the street and on their side of it, get round corners, and do not stand about;
 *   - they stop for you, sound the horn, and go round in the end; a shot and they are off;
 *   - F: whoever sits in it gets out and it is yours; not at speed; it is a crime. */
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
int story_city(void); int traffic_cars(int); int traffic_lane_cu(void); int traffic_take_kmh(void); int street_car_pm(int, int); int street_car_kinds(void); int street_car_size(int, int);

static CustomLevelData L;
static BigoCity C;
static ServerState S;
static BigoRun R;
#define T R.story
#define Q R.story.traffic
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
static void fresh(float x, float z) {
    bigo_city_init_kind(&C, (unsigned)story_city(), BIGO_KIND_CLASSIC); bigo_city_build_at(&C, &L, x, z); load();
    memset(&S, 0, sizeof S); S.game_mode = MODE_ZOMBIES; S.scene_id = SCENE_CUSTOM_LEVEL;
    H->active = 1; H->state = STATE_ALIVE; H->health = 100; H->scene_id = SCENE_CUSTOM_LEVEL;
    day_night_clock_init(&S.story_clock, 7u, 10); witness_ai_reset(3u, 0);
    witness_ai_set_map_hook(map_cb); witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb);
    bigo_run_start(&R, (unsigned)story_city(), t, 0, hurt); bigo_story_start(&R, &S, &C, NULL, t);
    H->x = x; H->z = z; H->y = bigo_city_ground_y(&C, x, z);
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
    cars(); bigo_run_tick(&R, &S, &C, t);
}
static int drivers(void) { int n = 0; for (int k = 0; k < MAX_BUGGIES; k++) n += Q.d[k].man > 0; return n; }
/* how far right of the middle of their street, and how far along it */
static void where(int k, float *along, float *right) {
    const BigoDriver *d = &Q.d[k]; const BuggyState *b = &S.buggies[k]; float P = (float)C.pitch, X, Z;
    *along = (b->x - (float)d->i * P) * (float)d->hx + (b->z - (float)d->j * P) * (float)d->hz;
    X = (float)d->i * P + (float)d->hx * *along; Z = (float)d->j * P + (float)d->hz * *along; bigo_street_bend_to(&C, &X, &Z);
    *right = (b->x - X) * -(float)d->hz + (b->z - Z) * (float)d->hx;
}

/* you, in their lane, so far in front of them */
static void ahead(int k, float far_) {
    const BigoDriver *d = &Q.d[k]; float along, right, P = (float)C.pitch; where(k, &along, &right); along += far_;
    H->x = (float)d->i * P + (float)d->hx * along - (float)d->hz * 4.5f; H->z = (float)d->j * P + (float)d->hz * along + (float)d->hx * 4.5f; bigo_street_bend_to(&C, &H->x, &H->z);
    H->y = bigo_city_ground_y(&C, H->x, H->z);
}

int main(void) {
    rally_rules_install(); phys_set_street_car_rules(street_car_pm);
    printf("== in the street ==\n");
    static const float at[4][2] = { { -104, 4 }, { 312, -620 }, { -520, 316 }, { 520, 936 } };
    for (int city = 0; city < 4; city++) {
        fresh(at[city][0], at[city][1]);
        int samples = 0, off = 0, wrong = 0, slow = 0, most = 0, came = 0, turns = 0, near_ = 0, seen = 0; double v = 0; int was[MAX_BUGGIES] = { 0 }, head[MAX_BUGGIES] = { 0 };
        for (int k = 0; k < 60 * 120; k++) {
            tick();
            int n = drivers(); if (n > most) most = n;
            for (int q = 0; q < MAX_BUGGIES; q++) {
                const BigoDriver *d = &Q.d[q]; const BuggyState *b = &S.buggies[q];
                if (!d->man) { was[q] = 0; continue; }
                float dx = b->x - H->x, dz = b->z - H->z, dd = sqrtf(dx * dx + dz * dz), along, right, y; int hd = d->hx * 2 + d->hz;
                if (was[q] != d->man) { came++; near_ += dd < 120.0f; seen += dd < 185.0f && (dx * -sinf(H->yaw * 0.0174533f) + dz * -cosf(H->yaw * 0.0174533f)) / dd > 0.5f; }
                else turns += hd != head[q];
                was[q] = d->man; head[q] = hd;
                if (k % 20) continue;
                where(q, &along, &right); samples++; v += bigo_cars_kmh(b); slow += bigo_cars_kmh(b) < 6;
                off += !bigo_city_street_y(&C, b->x, b->z, &y); if (along > 40.0f && along < (float)C.pitch - 40.0f && d->round_ms <= 0) wrong += right < 0.5f || right > 9.5f;
            }
        }
        printf("  city corner %d: %d came, most %d, %d turns, %.0f km/h, slow %.0f%%, off %.1f%%, out of lane %.1f%%, wrecked %d, hulls", city, came, most, turns, v / (samples ? samples : 1), 100.0 * slow / (samples ? samples : 1), 100.0 * off / (samples ? samples : 1), 100.0 * wrong / (samples ? samples : 1), R.cars.wrecked);
        for (int q = 0; q < MAX_BUGGIES; q++) if (Q.d[q].man) printf(" %d", S.buggies[q].health);
        printf("\n");
        CHECK(most >= 3 && most <= traffic_cars(1) + 1, "%d at a time", most);
        CHECK(!near_ && !seen, "%d came beside you, %d before your eyes", near_, seen);
        CHECK(samples > 500 && off * 100 <= samples && wrong * 100 <= samples * 6, "in the street, on their side: %d and %d of %d", off, wrong, samples);
        CHECK(v / samples > 22.0 && slow * 100 < samples * 22, "they get on: %.0f km/h, %d of %d slow", v / samples, slow, samples);
        CHECK(turns >= 3, "%d corners", turns);
    }

    printf("== long ones ==\n");
    for (int kind = 8; kind < street_car_kinds(); kind++) { const int city = kind & 1; if (kind == 9) continue;
        fresh(at[city * 2][0], at[city * 2][1]); Q.only = kind + 1;
        int samples = 0, off = 0, slow = 0, came = 0, turns = 0, hits = 0, folded = 0, gave_up = 0; double v = 0; int was[MAX_BUGGIES] = { 0 }, head[MAX_BUGGIES] = { 0 };
        for (int k = 0; k < 60 * 70; k++) {
            int c0 = R.cars.crashes; tick(); hits += R.cars.crashes - c0;
            for (int q = 0; q < MAX_BUGGIES; q++) {
                const BigoDriver *d = &Q.d[q]; const BuggyState *b = &S.buggies[q]; float y; int hd = d->hx * 2 + d->hz;
                if (!d->man) { was[q] = 0; continue; }
                if (was[q] != d->man) came++; else turns += hd != head[q];
                was[q] = d->man; head[q] = hd; gave_up += d->tries == 4 && !d->stuck_ms;
                if (k % 20) continue;
                samples++; v += bigo_cars_kmh(b); slow += bigo_cars_kmh(b) < 6; off += !bigo_city_street_y(&C, b->x, b->z, &y);
                float fold = fmodf(b->tow_yaw - b->yaw + 540.0f, 360.0f) - 180.0f; folded += street_car_size(kind, 3) > 0 && fabsf(fold) > 70.0f;
            }
        }
        printf("  kind %2d, corner %d: %d came, %d turns, %.0f km/h, slow %.0f%%, off %.1f%%, folded %.1f%%, %d crashes\n", kind, city, came, turns, v / (samples ? samples : 1), 100.0 * slow / (samples ? samples : 1), 100.0 * off / (samples ? samples : 1), 100.0 * folded / (samples ? samples : 1), hits);
        CHECK(samples > 200 && v / samples > 15.0 && slow * 100 < samples * 35 && off * 100 <= samples * 4, "a kind %d gets about: %.0f km/h, %d of %d slow, %d off the street", kind, v / samples, slow, samples, off);
    }

    printf("== you in the road ==\n");
    fresh(-104, 4); int k = -1; float along = 0, right = 0;
    for (int n = 0; n < 60 * 60 && k < 0; n++) { tick(); for (int q = 0; q < MAX_BUGGIES; q++) if (Q.d[q].man && bigo_cars_kmh(&S.buggies[q]) > 34) { where(q, &along, &right); if (along > 40 && along < 110 && Q.d[q].turn != 2) k = q; } }
    CHECK(k >= 0, "somebody comes");
    if (k >= 0) {
        BuggyState *b = &S.buggies[k]; float rad = -b->yaw * 0.0174533f; int man = Q.d[k].man, hp;
        (void)rad; ahead(k, 36.0f); H->yaw = 180;
        CHECK(bigo_traffic_take(&R, &S, 14.0f, t) != k, "not out of reach");
        int stopped = 0; float nearest = 99; hp = 100;
        for (int n = 0; n < 250 && !stopped; n++) { tick(); stopped = bigo_cars_kmh(b) < 3; float dx = b->x - H->x, dz = b->z - H->z, dd = sqrtf(dx * dx + dz * dz); if (dd < nearest) nearest = dd; if (H->health < hp) hp = H->health; }
        CHECK(stopped && nearest > 5.0f && hp == 100, "it stops for you, %.1f away, hp %d", nearest, hp);
        for (int n = 0; n < 110; n++) tick();
        CHECK(Q.d[k].honk_ms, "and sounds the horn");
        ahead(k, 9.0f);
        int had = R.story.heat, people = 0, after = 0; for (int i = 1; i < MAX_CLIENTS; i++) people += bigo_run_target_kind(&S, i) == 3;
        int got = bigo_traffic_take(&R, &S, 14.0f, t); for (int i = 1; i < MAX_CLIENTS; i++) after += bigo_run_target_kind(&S, i) == 3;
        CHECK(got == k && b->occupant_player_id == -1 && !Q.d[k].man && !S.players[man].active && b->active, "it is yours: %d", got);
        CHECK(after == people + 1 && R.story.heat > had && Q.taken == 1, "they stand in the road (%d, %d), and somebody has seen it (%d)", people, after, R.story.heat);
        CHECK(T.stars < 1 || R.story.heat >= 40, "once is once");
    }
    /* and one that will not wait for ever */
    fresh(-104, 4); k = -1;
    for (int n = 0; n < 60 * 60 && k < 0; n++) { tick(); for (int q = 0; q < MAX_BUGGIES; q++) if (Q.d[q].man && bigo_cars_kmh(&S.buggies[q]) > 34) { where(q, &along, &right); if (along > 40 && along < 100) k = q; } }
    if (k >= 0) {
        BuggyState *b = &S.buggies[k]; float rad = -b->yaw * 0.0174533f, x0, z0; (void)rad; ahead(k, 36.0f); x0 = H->x; z0 = H->z;
        int past = 0, worst = 100; for (int n = 0; n < 60 * 16 && !past; n++) { tick(); if (H->health < worst) worst = H->health; H->x = x0; H->z = z0; float dx = b->x - x0, dz = b->z - z0; past = dx * dx + dz * dz > 40.0f * 40.0f && n > 200; if (getenv("SEE") && n % 20 == 0) { float a, rr; where(k, &a, &rr); printf("%4d  %5.1f away, right %5.1f, %d km/h, wait %d round %d back %d pedal %.1f\n", n, sqrtf(dx * dx + dz * dz), rr, bigo_cars_kmh(b), Q.d[k].wait_ms, Q.d[k].round_ms, Q.d[k].back_ms, S.players[Q.d[k].man].in_drive_fwd); } }
        CHECK(past && Q.d[k].man, "it goes round you in the end"); CHECK(worst > 99, "and not over you (hp %d)", worst);
        /* a shot */
        for (int n = 0; n < 400 && bigo_cars_kmh(b) < 30; n++) tick();
        H->x = b->x + 20; H->z = b->z + 20; H->y = bigo_city_ground_y(&C, H->x, H->z); H->current_weapon = WPN_MAGNUM; H->is_shooting = 5; tick(); H->is_shooting = 0;
        CHECK(Q.d[k].scared_ms > t, "a shot scares them"); int fast = 0; for (int n = 0; n < 400 && Q.d[k].man; n++) { tick(); if (bigo_cars_kmh(b) > fast) fast = bigo_cars_kmh(b); if (fast > 40) break; }
        CHECK(fast > 40 || !Q.d[k].man, "and they are off: %d km/h", fast);
        if (Q.d[k].man) { b->vx *= 3; b->vz *= 3; if (bigo_cars_kmh(b) > traffic_take_kmh()) { H->x = b->x + 6; H->z = b->z; H->y = b->y; CHECK(bigo_traffic_take(&R, &S, 14.0f, t) != k, "not at that speed"); } }
    }
    printf("== and you standing about in the middle of it ==\n");
    for (int spot = 0; spot < 6; spot++) {
        static const float off[6] = { 4.5f, -4.5f, 0.0f, 2.5f, -2.5f, 7.0f };
        fresh(-104, off[spot]); H->x = -104; float x0 = H->x, z0 = H->z; bigo_street_bend_to(&C, &x0, &z0); int hit = 0, passed = 0; int was2[MAX_BUGGIES] = { 0 };
        for (int n = 0; n < 60 * 150; n++) {
            tick(); hit += H->health < 100; H->x = x0; H->z = z0; H->y = bigo_city_ground_y(&C, x0, z0);
            for (int q = 0; q < MAX_BUGGIES; q++) { float dx = S.buggies[q].x - x0, dz = S.buggies[q].z - z0; int in = Q.d[q].man && dx * dx + dz * dz < 30.0f * 30.0f; passed += in && !was2[q]; was2[q] = in; }
        }
        CHECK(!hit, "%.1f right of the middle: run into %d times, %d passed", off[spot], hit, passed);
        printf("  %.1f right of the middle: %d passed\n", off[spot], passed);
    }
    printf("== gone ==\n");
    H->x += 2000; for (int n = 0; n < 5; n++) tick();
    { int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += S.players[i].active && S.players[i].in_vehicle; CHECK(n == drivers() && n <= 1, "nobody left in a car far away: %d %d", n, drivers()); }
    bigo_traffic_clear(&R, &S); CHECK(!drivers(), "cleared");
    memset(&R, 0, sizeof R); bigo_run_start(&R, 5, t, 0, hurt); bigo_run_choose(&R, 0, t); for (int n = 0; n < 300; n++) tick(); CHECK(!drivers(), "and none in ARCADE");
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
