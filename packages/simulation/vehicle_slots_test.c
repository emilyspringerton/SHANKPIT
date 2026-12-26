/* vehicle_slots_test.c -- `make test-vehicle-slots`: a car slot used again gives a NEW car.
 *
 * What a car is made of (vehicle_salvage.h) and how it burns (vehicle_burn.h) live beside local_state.buggies, by slot, and
 * outlast the car, the run and the match. Founder 2026-12-23: "if you play for a while and then start a new game all the new
 * cars are like old references and it gets harder and harder to find cars in game until the memory gets fully reset": the
 * next car in a wreck's slot was given the wreck's parts and blew up the tick after it was parked. So this goes through
 * the tick the game runs (local_update -> buggy_tick_all), not a test's own:
 *   - any mode: a car put where one was wrecked, or damaged, is whole; a car that stays keeps its damage;
 *   - BIG_O, the founder's own steps: a run where you blow up a car, then another, then another ("and then soon when you
 *     start a run all the cars blow up");
 *   - BIG_O: run after run in one process, cars being blown up all the while, and the streets stay full. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include <stdio.h>
#include <string.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;   /* the host owns these */
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static CustomLevelData L;
static BigoCity C;
static BigoRun R;
static unsigned T = 5000;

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
static void step(void) { T += 16; local_update(0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0, NULL, T); }
static BuggyState *fresh_car(int k) {
    buggy_spawn_defaults(&local_state.buggies[k], k, SCENE_CUSTOM_LEVEL, 40.0f, 40.0f, 0.0f);
    return &local_state.buggies[k];
}

static void any_mode(void) {
    printf("== a slot used again ==\n");
    memset(&L, 0, sizeof L);
    L.ground_plane_enabled = 1; L.ground_plane_squares = 400;
    LevelBox *q = &L.boxes[L.count++]; q->z = -900; q->y = 1; q->w = q->h = q->d = 2;
    load();
    local_init_match(1, MODE_ZOMBIES);
    g_level_no_auto_traffic = 1;
    for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    local_state.players[0].scene_id = SCENE_CUSTOM_LEVEL;
    for (int way = 0; way < 2; way++) {   /* a tick between the two cars, or none (parked the moment the other went) */
        BuggyState *b = fresh_car(3);
        for (int i = 0; i < 5; i++) step();
        CHECK(b->health == 300, "a new car is whole (%d)", b->health);
        b->health = 0;
        for (int i = 0; i < 5; i++) step();
        CHECK(b->health == 0 && b->active, "a wreck stays a wreck (%d)", b->health);
        if (way) { b->active = 0; step(); }
        b = fresh_car(3);
        for (int i = 0; i < 60; i++) step();
        CHECK(b->health == 300, "the next car in its slot is whole (hull %d)", b->health);
        b->health = 40;
        for (int i = 0; i < 20; i++) step();
        CHECK(b->health > 0 && b->health < 40, "it burns (%d)", b->health);
        b->health = 3; step();   /* four parts and three points of hull: at least one is off */
        b->health = 300; step();
        CHECK(b->health < 300, "a mended car does not grow back the parts that came off (%d)", b->health);
        b = fresh_car(3);
        for (int i = 0; i < 400; i++) step();
        CHECK(b->health == 300, "and the next one has them all, and is not on fire (%d)", b->health);
        b->active = 0; step();
    }
}

static int floor_hook(float x, float z, float *y) { return bigo_city_street_y(&C, x, z, y); }
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { katana_apply_damage(&s->players[0], &s->players[slot], amount, 0, now_ms, 3000u); }

/* one run as the client starts it, the hero carried along the streets so the city rebuilds round him, a car blown up every
   `every` ticks; how many cars there were to drive, on average, and how many went up as they were parked */
static float bigo_run(unsigned seed, int secs, int every, int *born_dead) {
    local_init_match(1, MODE_ZOMBIES);
    bigo_city_init(&C, seed); bigo_city_build(&C, &L, 0, 0); load();
    g_level_no_auto_traffic = 1;
    for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    PlayerState *h = &local_state.players[0];
    h->scene_id = SCENE_CUSTOM_LEVEL; h->in_vehicle = 0; h->vehicle_type = VEH_NONE;
    local_state.scene_id = SCENE_CUSTOM_LEVEL; local_state.story_phase = STORY_PHASE_PLAYING;
    phys_respawn(h, T);
    witness_ai_reset(seed, T);
    bigo_run_start(&R, seed, T, 0, damage_hook);
    witness_ai_set_floor_hook(floor_hook);
    bigo_run_choose(&R, 0, T);
    long live = 0;
    int ticks = secs * 62, was[MAX_BUGGIES] = { 0 };
    float P = (float)C.pitch;
    for (int q = 0; q < ticks; q++) {
        float d = (float)q, in = fmodf(d, 7 * P);   /* six blocks one way, one down, and back */
        int leg = (int)(d / (7 * P));
        float y = h->y;
        h->x = in < 6 * P ? ((leg & 1) ? 6 * P - in : in) : ((leg & 1) ? 0 : 6 * P);
        h->z = (float)leg * P + (in < 6 * P ? 0 : in - 6 * P);
        bigo_city_street_y(&C, h->x, h->z, &y); h->y = y + 0.1f;
        h->health = 100; h->state = STATE_ALIVE; R.hero_hp_last = 100;
        for (int i = 1; i < MAX_CLIENTS; i++) if (local_state.players[i].active) witness_ai_despawn_body(&local_state, i);
        R.cars.next_foe_ms = T + 9999u;
        if (R.phase == BIGO_PHASE_OFFER) bigo_run_choose(&R, 0, T);
        step();
        for (int k = 0; k < MAX_BUGGIES; k++) *born_dead += was[k] && local_state.buggies[k].health <= 0;   /* parked last tick */
        int had[MAX_BUGGIES];
        for (int k = 0; k < MAX_BUGGIES; k++) had[k] = R.cars.mine[k] && local_state.buggies[k].active && local_state.buggies[k].health > 0;
        bigo_run_tick(&R, &local_state, &C, T);
        int best = -1; float bd = 1e9f;
        for (int k = 0; k < MAX_BUGGIES; k++) {
            const BuggyState *b = &local_state.buggies[k];
            int now = R.cars.mine[k] && b->active && b->health > 0;
            float dd = (b->x - h->x) * (b->x - h->x) + (b->z - h->z) * (b->z - h->z);
            was[k] = now && !had[k]; live += now;
            if (now && dd < bd) { bd = dd; best = k; }
        }
        if (q % every == every / 2) bigo_cars_shoot(&R, &local_state, best, 9999);
        if (bigo_city_needs_refresh(&C, h->x, h->z)) { bigo_city_build_at(&C, &L, h->x, h->z); load(); }
    }
    return (float)live / (float)ticks;
}

int street_car_pm(int, int); int street_car_kinds(void); int street_car_hull(int);
/* a street car's parts add up to 300, whatever its own hull is: it is not cut down to that, and it still wears */
static void own_hull(void) {
    printf("== every kind keeps its own hull ==\n");
    for (int kind = 1; kind < street_car_kinds(); kind++) {
        for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
        BuggyState *b = fresh_car(0); b->rally = b->susp = 1; b->street = kind; b->health = street_car_hull(kind); for (int k = 0; k < 20; k++) step();
        CHECK(b->health == street_car_hull(kind), "kind %d: %d of %d", kind, b->health, street_car_hull(kind));
        b->health -= 60; int was = b->health; for (int k = 0; k < 5; k++) step();
        CHECK(b->health <= was && b->health > was - 25, "kind %d, hurt: %d, it was %d", kind, b->health, was);
    }
    local_state.buggies[0].active = 0;
}

int main(void) {
    rally_rules_install(); phys_set_street_car_rules(street_car_pm);
    any_mode(); own_hull();
    float first = 0, n;
    printf("== BIG_O: a run where you blow up a car, then another run, and another ==\n");
    {
        int all = 0, worst = 0;
        float least = 99;
        for (int i = 0; i < 12; i++) {
            int dead = 0;
            n = bigo_run(7919u * (unsigned)(i + 20), 4, 4 * 62, &dead);
            printf("   run %d: %.1f cars, %d went up as they were parked\n", i + 1, n, dead);
            all += dead; if (dead > worst) worst = dead;
            if (n < least) least = n;
        }
        CHECK(!all, "in 12 runs %d cars blew up as they were parked, %d in the worst", all, worst);
        CHECK(least > 2.0f, "every run has cars (%.1f in the emptiest)", least);
    }
    printf("== BIG_O: four longer runs, a car blown up every four seconds ==\n");
    for (int i = 0; i < 4; i++) {
        int dead = 0;
        n = bigo_run(7919u * (unsigned)(i + 3), 40, 250, &dead);
        if (!i) first = n;
        printf("   run %d: %.1f cars standing on average, %d went up as they were parked\n", i + 1, n, dead);
        CHECK(!dead, "run %d: %d cars blew up as they were parked", i + 1, dead);
        CHECK(n > first * 0.75f && n > 3.0f, "run %d: %.1f cars, the first run had %.1f", i + 1, n, first);
    }
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
