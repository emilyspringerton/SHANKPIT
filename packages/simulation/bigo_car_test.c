/* bigo_car_test.c -- `make test-bigo-cars`: the BEDROCK RACERS cars in BIG_O's city, through the real physics.
 *   - cars are parked on real streets, the same ones for a seed, one by the start;
 *   - the car climbs the city's ramps onto the next terrace (every wheeled car used to stop dead at a ramp);
 *   - the suspension: it settles level, rides over a 1 m block and over bodies without stopping, a wall still stops it,
 *     a race car (no long-travel springs) still treats that block as a wall;
 *   - driven through a crowd it kills, throws and keeps going, is heat when seen, and wears; a wreck throws you out. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include "zombie_values.h"
#include "shield_regen.h"
#include <stdio.h>
#include <string.h>

PlayerState *get_best_bot(void) { return NULL; }
void evolve_bot(PlayerState *a, PlayerState *b) { (void)a; (void)b; }
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static CustomLevelData L;
static BigoCity C;
static ServerState S;
static BigoRun R;
static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int bump(float x, float y, float z) { return bigo_cars_bump(&S, x, y, z); }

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
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void car(BuggyState *b, float x, float y, float z, float yaw, int susp) {
    memset(b, 0, sizeof *b);
    b->active = 1; b->x = x; b->y = y + 2.0f; b->z = z; b->yaw = yaw; b->occupant_player_id = -1; b->grounded = 1; b->health = 300;
    rally_car_reset(b, 0); b->susp = susp;
}
static void drive(BuggyState *b, float fwd, float steer) {
    RallyInput in = rally_input_from_axes(fwd, steer, 0, 0, 0);
    simulate_rally_car_state(b, &in, 0.016f);
}
static void flat(void) {   /* a road on the ground plane, one box */
    memset(&L, 0, sizeof L);
    L.ground_plane_enabled = 1; L.ground_plane_squares = 400;
}
static void add(float x, float y, float z, float w, float h, float d) {
    LevelBox *b = &L.boxes[L.count++]; memset(b, 0, sizeof *b);
    b->x = x; b->y = y; b->z = z; b->w = w; b->h = h; b->d = d;
}

int main(void) {
    rally_rules_install();
    witness_ai_set_map_hook(map_cb);
    unsigned t = 1000;

    printf("== the springs ==\n");
    flat(); add(0, 0, -900, 10, 2, 10); add(0, 0.7f, -100, 40, 1.4f, 3.0f); load();   /* a 1.4-unit (0.7 m) slab across the road */
    BuggyState b, q;
    car(&b, 0, 4, 0, 0, 1); b.grounded = 0;                             /* dropped from 4 units */
    float lo = 99;
    for (int k = 0; k < 200; k++) { drive(&b, 0, 0); if (b.y < lo) lo = b.y; }
    CHECK(fabsf(b.y - 2.0f) < 0.05f && fabsf(b.vy) < 0.01f && b.grounded, "it settles at its ride height (%.2f)", b.y);
    CHECK(lo < 1.9f && lo >= 1.19f, "and the springs took the landing (lowest %.2f)", lo);
    float top = 0, vmin = 99;
    for (int k = 0; k < 500 && b.z > -160; k++) { drive(&b, 1, 0); if (b.y > top) top = b.y; if (b.z < -90 && b.z > -110 && -b.vz < vmin) vmin = -b.vz; }
    CHECK(b.z <= -160 && top > 2.4f, "over the slab and on (z %.0f, body up to %.2f)", b.z, top);
    printf("   over a 0.7 m slab: slowest %.0f km/h, body rose %.2f units\n", vmin * 112.5f, top - 2.0f);
    car(&q, 0, 0, 0, 0, 0);
    for (int k = 0; k < 500; k++) drive(&q, 1, 0);
    CHECK(q.z > -100, "a race car still finds it a wall (z %.0f)", q.z);
    flat(); add(0, 5, -100, 40, 10, 3); load();
    car(&b, 0, 0, 0, 0, 1);
    for (int k = 0; k < 500; k++) drive(&b, 1, 0);
    CHECK(b.z > -99, "a wall is a wall (z %.0f)", b.z);

    printf("== the city: parked cars, and up the ramps ==\n");
    bigo_city_init(&C, 0x5EEDu);
    bigo_city_build(&C, &L, 0, 0); load();
    memset(&S, 0, sizeof S);
    S.game_mode = MODE_ZOMBIES; S.scene_id = SCENE_CUSTOM_LEVEL;
    PlayerState *h = &S.players[0];
    h->active = 1; h->state = STATE_ALIVE; h->health = 100;
    bigo_city_spawn(&C, &h->x, &h->y, &h->z);
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    bigo_run_start(&R, 0x5EEDu, t, 0, NULL); bigo_run_choose(&R, 0, t);
    memset(R.have, 0, sizeof R.have);
    bigo_run_tick(&R, &S, &C, t += 16);
    int n = 0, near = -1, off = 0;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *p = &S.buggies[k];
        if (!p->active) continue;
        n++;
        float y; if (!bigo_city_street_y(&C, p->x, p->z, &y) || fabsf(p->y - 2.0f - y) > 0.01f) off++;
        float x0 = p->x, z0 = p->z;
        for (int i = 0; i < 60; i++) drive(p, 0, 0);
        if (fabsf(p->x - x0) + fabsf(p->z - z0) > 0.5f || fabsf(p->y - 2.0f - y) > 0.3f) off++;   /* it stands where it was put */
        if ((p->x - h->x) * (p->x - h->x) + (p->z - h->z) * (p->z - h->z) < 40 * 40) near = k;
    }
    CHECK(n >= 3 && n <= 8 && off == 0 && near >= 0, "%d cars, %d badly parked, one by the start %d", n, off, near);

    int climbed = 0, tried = 0;
    for (int i = -2; i <= 2; i++) for (int j = -2; j <= 1; j++) {
        int la = bigo_city_level(&C, i, j), lb = bigo_city_level(&C, i, j + 1);
        if (lb == la) continue;
        int up = lb > la;   /* start at the low crossing, drive to the high one */
        float z0 = (float)((up ? j : j + 1) * C.pitch), z1 = (float)((up ? j + 1 : j) * C.pitch), x = (float)(i * C.pitch);
        car(&b, x, (float)((up ? la : lb) * C.terrace), z0, up ? 180.0f : 0.0f, 1);
        tried++;
        for (int k = 0; k < 1500 && (up ? b.z < z1 : b.z > z1); k++) drive(&b, 0.6f, 0);
        if (fabsf(b.y - 2.0f - (float)((up ? lb : la) * C.terrace)) < 1.5f && (up ? b.z >= z1 : b.z <= z1)) climbed++;
        else printf("   street %d,%d stuck at %.0f,%.1f,%.0f (want z %.0f)\n", i, j, b.x, b.y, b.z, z1);
    }
    CHECK(tried > 0 && climbed == tried, "%d of %d ramped streets driven up", climbed, tried);

    printf("== through the horde ==\n");
    flat(); add(0, 0, 900, 4, 2, 4); load();
    memset(&S, 0, sizeof S);
    S.game_mode = MODE_ZOMBIES; h->active = 1; h->state = STATE_ALIVE; h->health = 100;
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    bigo_run_start(&R, 5u, t, 0, NULL); bigo_run_choose(&R, 0, t);
    memset(R.have, 0, sizeof R.have);
    phys_set_vehicle_bump_fn(bump);
    BuggyState *c = &S.buggies[0];
    car(c, 0, 0, 0, 0, 1);
    c->occupant_player_id = 0; h->in_vehicle = 1; h->vehicle_type = VEH_BUGGY; R.cars.mine[0] = 1;
    witness_ai_spawn_citizen(&S, ZONE_PUBLIC, 40, 30, 30, 0, -90, t);
    int zs[12];
    for (int k = 0; k < 12; k++) { zs[k] = witness_ai_spawn_zombie(&S, (float)(k % 3 - 1), 0, -60.0f - 5.0f * (float)k, t); }
    float slowest = 999, rise = 0;
    for (int k = 0; k < 420; k++) {
        t += 16;
        drive(c, 1, 0);
        h->x = c->x; h->y = c->y; h->z = c->z;
        bigo_run_tick(&R, &S, NULL, t);
        while (R.phase == BIGO_PHASE_OFFER) { bigo_run_choose(&R, 0, t); memset(R.have, 0, sizeof R.have); }
        if (c->z < -60 && c->z > -130) { if (bigo_cars_kmh(c) < slowest) slowest = (float)bigo_cars_kmh(c); if (c->y - 2.0f > rise) rise = c->y - 2.0f; }
    }
    int dead = 0;
    for (int k = 0; k < 12; k++) {
        dead += S.players[zs[k]].state == STATE_DEAD;
        if (S.players[zs[k]].state != STATE_DEAD) printf("   z%d slot %d hp %d at %.0f,%.0f\n", k, zs[k], S.players[zs[k]].health, S.players[zs[k]].x, S.players[zs[k]].z);
    }
    CHECK(dead == 12 && R.kills == 12, "twelve run down, twelve kills (%d, %d)", dead, R.kills);
    CHECK(c->z < -150 && slowest > 30, "and it kept going (z %.0f, slowest %.0f km/h)", c->z, slowest);
    CHECK(rise > 0.15f, "riding over them (%.2f)", rise);
    CHECK(R.heat > 0, "someone saw (heat %d)", R.heat);
    CHECK(c->health < 300 && c->health > 200, "the bodywork wore (%d)", c->health);
    printf("   twelve zombies: slowest %.0f km/h, body rose %.2f, hull %d, heat %d\n", slowest, rise, c->health, R.heat);
    int hull = c->health; h->health -= 10;
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(h->health == 97 && c->health == hull - 7, "the car takes 7 of a 10 hit (%d, hull %d)", h->health, c->health);
    c->vx = c->vz = 0; c->health = 0;
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(!h->in_vehicle && c->occupant_player_id < 0 && h->health < 97 && h->state != STATE_DEAD, "a wreck throws you clear");
    for (int k = 0; k < 800; k++) bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(!c->active, "and is cleared away");

    printf("== a bite stays bitten: the shield's regen clock hears about it ==\n");
    phys_set_vehicle_bump_fn(NULL);
    memset(&S, 0, sizeof S);
    S.game_mode = MODE_ZOMBIES; h->active = 1; h->state = STATE_ALIVE; h->health = 100; h->shield = 100;
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    witness_ai_set_city_orders(NULL);
    int zb = witness_ai_spawn_zombie(&S, 1.5f, 0, 0, t);
    int low = 100;
    for (int k = 0; k < 1500 && h->state != STATE_DEAD; k++) {      /* 24 s beside a hunting zombie, regen running as in the client */
        t += 16;
        S.players[zb].x = 1.5f; S.players[zb].z = 0;
        witness_ai_force_zombie_mood(zb, ZOMBIE_MOOD_HUNTING);
        witness_ai_tick(&S, t);
        shield_regen_tick(h, t);
        if (h->shield < low) low = h->shield;
    }
    CHECK(low < 60, "bites add up on the shield (lowest %d, health %d)", low, h->health);

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
