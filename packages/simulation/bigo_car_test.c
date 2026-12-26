/* bigo_car_test.c -- `make test-bigo-cars`: the BEDROCK RACERS cars in BIG_O's city, through the real physics.
 *   - cars are parked on real streets, the same ones for a seed, one by the start;
 *   - every kind of car climbs the city's hills, and comes down them;
 *   - the suspension: it settles level, rides over a 1 m block and over bodies without stopping, a wall still stops it,
 *     a race car (no long-travel springs) still treats that block as a wall;
 *   - driven through a crowd it kills, throws and keeps going, and wears; a wreck throws you out;
 *   - six kinds of car, each its own to drive, all of them able for the city; whoever gets in, a car stays the one it was. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "bigo_run.h"
#include "../world/bigo_lots.h"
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

int street_car_kinds(void); int street_car_pick(int); int street_car_pick_in(int, int); int street_car_size(int, int); int street_car_men(void); int street_car_men_van(void); int street_car_hood_cu(int); int street_car_pm(int, int); int street_car_hull(int); int street_car_ram_pct(int); int street_car_voice_pm(int); int street_car_top_cu(int);
int street_car_paint(int, int); int street_paint_pm(int, int); int street_car_wheel(int, int); char *street_car_shape(int); char *street_car_sign(int);
int rally_mass_kg(void); int bigo_car_max(void); int bigo_lot_car_max(void); int bigo_pump_ram_kmh(void);
static const char *const NAME[] = { "rally car", "hatchback", "taxi", "pickup", "van", "muscle car", "The Men's sedan", "off-roader", "long wagon", "sports coupe", "SWAT van", "box truck", "school bus", "big rig" };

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
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z);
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

int bigo_crash_damage(int);
int bigo_men_cars(int);
static int g_blasts;
static void on_blast(float x, float y, float z, float rad, unsigned now) { (void)x; (void)y; (void)z; (void)rad; (void)now; g_blasts++; }
/* the vehicle tick the client runs: whoever is in the seat drives */
static void tick_cars(void) {
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &S.buggies[k];
        if (!b->active) continue;
        PlayerState *o = b->occupant_player_id >= 0 ? &S.players[b->occupant_player_id] : NULL;
        RallyInput in = rally_input_from_axes(o ? o->in_drive_fwd : 0, o ? o->in_drive_steer : 0, o ? o->in_jump : 0, 0, 0);
        simulate_rally_car_state(b, &in, 0.016f);
        if (o) { o->x = b->x; o->y = b->y; o->z = b->z; o->vx = o->vy = o->vz = 0; }
    }
}
static void fresh_run(unsigned t, int hero_x) {
    memset(&S, 0, sizeof S);
    S.game_mode = MODE_ZOMBIES; S.scene_id = SCENE_CUSTOM_LEVEL;
    PlayerState *h = &S.players[0];
    h->active = 1; h->state = STATE_ALIVE; h->health = 100; h->scene_id = SCENE_CUSTOM_LEVEL; h->x = (float)hero_x;
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    bigo_run_start(&R, 5u, t, 0, NULL); bigo_run_choose(&R, 0, t);
    memset(R.have, 0, sizeof R.have);
    R.blast = on_blast; g_blasts = 0;
}
static void clock_at(int secs, unsigned t) { R.start_ms = t - (unsigned)secs * 1000u; }
static BuggyState *put(int k, float x, float z, float yaw) {
    car(&S.buggies[k], x, 0, z, yaw, 1); S.buggies[k].id = k; S.buggies[k].scene_id = SCENE_CUSTOM_LEVEL; R.cars.mine[k] = 1;
    return &S.buggies[k];
}
static void seat(BuggyState *b) { b->occupant_player_id = 0; S.players[0].in_vehicle = 1; S.players[0].vehicle_type = VEH_BUGGY; }
/* the hero drives into a wall at about kmh; the hull that is left */
static int into_wall(int kmh, unsigned *t) {
    flat(); add(0, 0, 900, 4, 2, 4); add(0, 10, -400, 80, 20, 4); load();
    fresh_run(*t, 0);
    BuggyState *c = put(0, 0, 0, 0); seat(c);
    for (int k = 0; k < 1500 && !R.cars.crashes && !(c->z < -390 && c->vz > -0.05f); k++) {
        S.players[0].in_drive_fwd = bigo_cars_kmh(c) < kmh ? 1.0f : 0.0f;
        tick_cars(); bigo_run_tick(&R, &S, NULL, *t += 16);
    }
    return c->health;
}

int main(void) {
    rally_rules_install();
    phys_set_street_car_rules(street_car_pm);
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
    /* a raised street and the lower block beside it, as bigo_city.c builds them: the wall is the street's own side, and the
       ground stops where it starts. Nosed into it, square and at a slant, the car stays on the ground it stands on */
    flat(); add(0, 6, -114, 6000, 72, 28); add(0, -1, 0, 6000, 58, 200); load();
    for (int way = 0; way < 6; way++) {
        car(&b, 0, 28, 0, (float)way * 14.0f, 1); lo = 99;
        for (int k = 0; k < 900; k++) { drive(&b, 1, 0); if (b.y < lo) lo = b.y; }
        CHECK(b.z < -90 && b.z > -100 && lo > 29.0f, "against the street above (at %d degrees): z %.0f, lowest %.1f of 30", way * 14, b.z, lo);
    }

    printf("== the city: parked cars, and up the ramps ==\n");
    bigo_city_init_kind(&C, 0x5EEDu, BIGO_KIND_CLASSIC);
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
    int n = 0, near = -1, off = 0, lots0 = 0;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *p = &S.buggies[k];
        if (!p->active) continue;
        n++;
        float y; int lot = (R.cars.home[k] & 0xC0000000u) == 0xC0000000u, street = bigo_city_street_y(&C, p->x, p->z, &y); if (lot) y = bigo_city_ground_y(&C, p->x, p->z); lots0 += lot;
        if (street == lot || fabsf(p->y - 2.0f - y) > 0.01f) off++;      /* in the street, or in a car park: not half of each */
        float x0 = p->x, z0 = p->z;
        for (int i = 0; i < 60; i++) drive(p, 0, 0);
        if (fabsf(p->x - x0) + fabsf(p->z - z0) > 0.5f || fabsf(p->y - 2.0f - y) > 0.3f) off++;   /* it stands where it was put */
        if ((p->x - h->x) * (p->x - h->x) + (p->z - h->z) * (p->z - h->z) < 40 * 40) near = k;
    }
    CHECK(n - lots0 >= 3 && n - lots0 <= bigo_car_max() && lots0 <= bigo_car_max() + bigo_lot_car_max() - (n - lots0) && off == 0 && near >= 0, "%d cars, %d badly parked, one by the start %d", n, off, near);

    int climbed = 0, tried = 0;
    for (int hills = 0; hills < 2; hills++) {      /* and in the steepest town there is */
    if (hills) { bigo_city_init_kind(&C, 0x5EEDu, BIGO_KIND_HILLS); bigo_city_build(&C, &L, 0, 0); load(); }
    for (int i = -2; i <= 2; i++) for (int j = -2; j <= 1; j++) {
        float la = bigo_city_intersection_y(&C, i, j), lb = bigo_city_intersection_y(&C, i, j + 1);
        if (fabsf(lb - la) < 4.0f) continue;
        int up = lb > la;   /* start at the low crossing, drive to the high one */
        float z0 = (float)((up ? j : j + 1) * C.pitch), z1 = (float)((up ? j + 1 : j) * C.pitch), x = (float)(i * C.pitch);
        car(&b, x, (up ? la : lb), z0, up ? 180.0f : 0.0f, 1);
        tried++;
        for (int k = 0; k < 1500 && (up ? b.z < z1 : b.z > z1); k++) drive(&b, 0.6f, 0);
        if (fabsf(b.y - 2.0f - (up ? lb : la)) < 1.5f && (up ? b.z >= z1 : b.z <= z1)) climbed++;
        else printf("   street %d,%d stuck at %.0f,%.1f,%.0f (want z %.0f)\n", i, j, b.x, b.y, b.z, z1);
    }
    }
    bigo_city_init_kind(&C, 0x5EEDu, BIGO_KIND_CLASSIC); bigo_city_build(&C, &L, 0, 0); load();
    CHECK(tried > 0 && climbed == tried, "%d of %d ramped streets driven up", climbed, tried);

    printf("== every kind of car ==\n");
    CHECK(street_car_kinds() == (int)(sizeof NAME / sizeof *NAME), "a name for each");
    for (int kind = 0; kind < street_car_kinds(); kind++) {
        int up = 0, of = 0;
        for (int i = -2; i <= 2; i++) for (int j = -2; j <= 1; j++) {      /* up every ramp the rally car went up */
            float la = bigo_city_intersection_y(&C, i, j), lb = bigo_city_intersection_y(&C, i, j + 1); int way = lb > la;
            if (lb == la) continue;
            float z0 = (float)((way ? j : j + 1) * C.pitch), z1 = (float)((way ? j + 1 : j) * C.pitch);
            car(&b, (float)(i * C.pitch), (way ? la : lb), z0, way ? 180.0f : 0.0f, 1); b.street = kind; of++;
            for (int k = 0; k < 1800 && (way ? b.z < z1 : b.z > z1); k++) drive(&b, 0.7f, 0);
            up += fabsf(b.y - 2.0f - (way ? lb : la)) < 1.5f && (way ? b.z >= z1 : b.z <= z1);
        }
        CHECK(up == of, "the %s goes up %d of %d ramps", NAME[kind], up, of);
    }
    flat(); add(0, 0, 9000, 4, 2, 4); load();
    float t60[16], t140[16], top_kmh[16], turn[16], stop_u[16];
    for (int kind = 0; kind < street_car_kinds(); kind++) {
        car(&b, 0, 0, 0, 0, 1); b.street = kind;
        int k = 0; while (k < 3000 && bigo_cars_kmh(&b) < 60) { drive(&b, 1, 0); k++; }
        t60[kind] = (float)k * 0.016f;
        while (k < 6000 && bigo_cars_kmh(&b) < 140) { drive(&b, 1, 0); k++; }
        t140[kind] = (float)k * 0.016f;
        for (int q_ = 0; q_ < 4000; q_++) drive(&b, 1, 0);
        top_kmh[kind] = (float)bigo_cars_kmh(&b);
        car(&b, 0, 0, 0, 0, 1); b.street = kind;
        while (bigo_cars_kmh(&b) < 60) drive(&b, 1, 0);
        float y0 = b.yaw, z0 = b.z; for (int q_ = 0; q_ < 60; q_++) drive(&b, 0.3f, 1);   /* a second of full lock at 60 */
        turn[kind] = fabsf(fmodf(b.yaw - y0 + 540.0f, 360.0f) - 180.0f);
        car(&b, 0, 0, 0, 0, 1); b.street = kind; while (bigo_cars_kmh(&b) < 60) drive(&b, 1, 0);
        z0 = b.z; for (int q_ = 0; q_ < 600 && b.vz < -0.01f; q_++) drive(&b, -1, 0);
        stop_u[kind] = z0 - b.z;
        CHECK(b.y > 1.5f && b.y < 2.5f && t60[kind] < 12.0f, "the %s stays on the road (%.2f) and gets going (%.1f s)", NAME[kind], b.y, t60[kind]);
        printf("   %-10s 0-60 in %4.1f s, 0-140 in %4.1f, flat out %3.0f km/h, %3.0f degrees in a second at 60, stops from 60 in %3.0f units, hull %d, runs down %d%%\n", NAME[kind], t60[kind], t140[kind], top_kmh[kind], turn[kind], stop_u[kind], street_car_hull(kind), street_car_ram_pct(kind));
    }
    for (int k = 0; k < street_car_kinds(); k++) CHECK(k == 5 || (t140[5] < t140[k] && top_kmh[5] > top_kmh[k] + 10), "nothing catches the muscle car: the %s is %.1f s to 140 and %.0f flat out (%.1f, %.0f)", NAME[k], t140[k], top_kmh[k], t140[5], top_kmh[5]);
    CHECK(top_kmh[4] < top_kmh[2] && top_kmh[4] < top_kmh[0] && top_kmh[4] > 80, "the van runs out of legs, not of road (%.0f)", top_kmh[4]);
    CHECK(turn[1] > turn[4] + 5 && stop_u[4] > stop_u[1], "the hatchback turns and stops where the van does not");
    {   /* the race car, and the rally car in the street, are what they were: no kind, no change */
        BuggyState was, is;
        car(&was, 0, 0, 0, 0, 1); car(&is, 0, 0, 0, 0, 1);
        phys_set_street_car_rules(0); for (int k = 0; k < 900; k++) drive(&was, k % 200 < 150 ? 1.0f : -1.0f, sinf((float)k * 0.02f));
        phys_set_street_car_rules(street_car_pm); for (int k = 0; k < 900; k++) drive(&is, k % 200 < 150 ? 1.0f : -1.0f, sinf((float)k * 0.02f));
        CHECK(was.x == is.x && was.z == is.z && was.yaw == is.yaw && was.rpm == is.rpm, "the rally car drives to the bit as before");
        car(&is, 0, 0, 0, 0, 0); is.street = 4; car(&was, 0, 0, 0, 0, 0);
        for (int k = 0; k < 300; k++) { drive(&is, 1, 0.2f); drive(&was, 1, 0.2f); }
        CHECK(was.x == is.x && was.z == is.z, "a race car has no kind");
    }
    int kinds = 0, share[16] = { 0 };
    for (int k = 0; k < 100; k++) share[street_car_pick(k)]++;
    for (int k = 0; k < street_car_kinds(); k++) {
        int n_ = 0; const char *sh = street_car_shape(k); while (*sh) { strtol(sh, (char **)&sh, 10); if (*sh) { if (*sh != ' ') n_++; sh++; } }
        int toks = 0; for (sh = street_car_shape(k); *sh; ) { while (*sh == ' ') sh++; if (*sh) toks++; while (*sh && *sh != ' ') sh++; }
        CHECK(n_ > 12 && n_ <= 72 && toks == n_ * 11, "the %s is %d pieces of eleven words (%d)", NAME[k], n_, toks);
        CHECK(k == street_car_men() ? !share[k] : share[k] >= (k < 6 ? 7 : k > 9 ? 1 : 7), "%d in a hundred are a %s", share[k], NAME[k]);
        CHECK(street_car_wheel(k, 0) > 70 && street_car_wheel(k, 3) > 200 && street_car_wheel(k, 4) < -200 && street_car_top_cu(k) > 270, "it stands on wheels");
        CHECK(k == 0 || street_car_top_cu(k) < (k < 10 ? 520 : 760), "and goes under things");
        CHECK(street_car_size(k, 0) >= 430 && street_car_wheel(k, 3) < street_car_size(k, 0) && -street_car_wheel(k, 4) < street_car_size(k, 0) && street_car_size(k, 1) >= 190 && street_car_hood_cu(k) <= street_car_top_cu(k), "its wheels are under it");
        for (int r_ = 0; r_ < 97; r_++) { int p_ = street_car_paint(k, r_); for (int ch = 0; ch < 6; ch++) if (street_paint_pm(p_, ch) < 0 || street_paint_pm(p_, ch) > 1000) kinds = -99; if (p_ < 0 || p_ > 25) kinds = -99; }
        kinds++;
    }
    CHECK(kinds == street_car_kinds(), "every paint is a colour");

    printf("== the long ones: all of them is solid ==\n");
    for (int kind = 6; kind < street_car_kinds(); kind++) {
        const float hl = (float)street_car_size(kind, 0) * 0.01f, hw = (float)street_car_size(kind, 1) * 0.01f;
        flat(); add(0, 0, 900, 4, 2, 4); add(0, 6, -80, 60, 12, 4); load();      /* a wall across the road, its near face at -78 */
        car(&b, 0, 0, 0, 0, 1); b.street = kind; for (int k = 0; k < 900; k++) drive(&b, 0.5f, 0);
        CHECK(b.z - hl > -78.6f && b.z - hl < -77.0f && fabsf(b.x) < 1.0f, "the %s stops with its nose at the wall (%.1f)", NAME[kind], b.z - hl);
        flat(); add(0, 0, 900, 4, 2, 4); add(5.5f + hw, 6, -40, 8, 12, 60); load();      /* a house close beside it: it turns away from it, and its tail does not go in */
        car(&b, 0, 0, -20, 0, 1); b.street = kind; float in = 0;
        for (int k = 0; k < 400; k++) {
            drive(&b, k < 200 ? 0.4f : -0.4f, -1.0f); float a = -b.yaw * 0.0174533f;
            for (int s = -1; s <= 1; s += 2) { float x = b.x + sinf(a) * hl * 0.8f * (float)s + cosf(a) * hw, z = b.z - cosf(a) * hl * 0.8f * (float)s; if (z > -70 && z < -10 && x - (1.5f + hw) > in) in = x - 1.5f - hw; }
        }
        CHECK(in < 0.9f, "the %s's tail stays out of the house beside it (%.2f in)", NAME[kind], in);
    }
    {   /* the trailer */
        flat(); add(0, 0, 9000, 4, 2, 4); load();
        car(&b, 0, 0, 0, 0, 1); b.street = 13; for (int k = 0; k < 300; k++) drive(&b, 0.6f, 0);
        CHECK(fabsf(b.tow_yaw - b.yaw) < 1.0f, "straight behind it on a straight road (%.1f, %.1f)", b.tow_yaw, b.yaw);
        float most = 0, last = 0; for (int k = 0; k < 260; k++) { drive(&b, bigo_cars_kmh(&b) > 25 ? -0.3f : 0.4f, 0.8f); last = fmodf(b.tow_yaw - b.yaw + 540.0f, 360.0f) - 180.0f; if (last > most) most = last; }
        CHECK(most > 12.0f && most < 78.5f, "in a right turn it comes after (%.0f degrees behind)", most);
        for (int k = 0; k < 500; k++) drive(&b, 0.5f, 0); last = fmodf(b.tow_yaw - b.yaw + 540.0f, 360.0f) - 180.0f; CHECK(fabsf(last) < 6.0f, "and straightens (%.1f)", last);
        for (int k = 0; k < 900; k++) { drive(&b, -1.0f, 0.5f); last = fmodf(b.tow_yaw - b.yaw + 540.0f, 360.0f) - 180.0f; if (fabsf(last) > most) most = fabsf(last); }
        CHECK(most <= 78.5f && b.x == b.x && b.z == b.z, "backing up it folds, and no further than it can (%.0f)", most);
        memset(&S, 0, sizeof S); memset(&R, 0, sizeof R); car(&S.buggies[0], 0, 0, 0, 0, 1); BuggyState *p = &S.buggies[0]; p->street = 13; p->health = 1000; p->tow_yaw = 0; R.cars.mine[0] = 1; bigo_cars_solid(&R, &S);
        float d = 0; CHECK(bigo_cars_ray(&R, &S, -20, 4, 14, 1, 0, 0, 50, &d) == 0 && fabsf(d - 17.54f) < 0.1f, "a bullet meets the trailer (%.2f)", d);
        CHECK(bigo_cars_ray(&R, &S, -20, 4, 24, 1, 0, 0, 50, &d) < 0, "and nothing behind it");
        PlayerState w; memset(&w, 0, sizeof w); w.active = 1; w.x = 2.0f; w.z = 14.0f; bigo_cars_solid_push(&w, 0.0f); CHECK(w.x > 3.3f, "nobody walks through it (%.2f)", w.x);
        CHECK(bigo_cars_off(p, 0, 22) < 0.1f && bigo_cars_off(p, 0, 30) > 6.0f && bigo_cars_off(p, 0, -7) < 0.1f, "as long as it is");
        bigo_cars_solid(NULL, NULL);
    }

    printf("== whoever gets in, it is the same car ==\n");
    {
        memset(&S, 0, sizeof S); S.game_mode = MODE_ZOMBIES; S.scene_id = SCENE_CUSTOM_LEVEL;
        h->active = 1; h->state = STATE_ALIVE; h->health = 100;
        day_night_clock_init(&S.story_clock, 7u, 10); witness_ai_reset(3u, 0);
        int seen = 0, paints = 0, first_kind[MAX_BUGGIES], first_paint[MAX_BUGGIES];
        for (unsigned seed = 1; seed <= 12; seed++) {
            bigo_city_init(&C, seed); bigo_city_build(&C, &L, 0, 0); load();
            for (int again = 0; again < 2; again++) {
                memset(S.buggies, 0, sizeof S.buggies);
                bigo_city_spawn(&C, &h->x, &h->y, &h->z);
                bigo_run_start(&R, seed, t, 0, NULL); bigo_run_choose(&R, 0, t);
                bigo_run_tick(&R, &S, &C, t += 16);
                for (int k = 0; k < MAX_BUGGIES; k++) {
                    BuggyState *p = &S.buggies[k];
                    int paint = p->active ? bigo_cars_paint(p) : -2;
                    if (again) { CHECK(paint == first_paint[k] && (!p->active || p->street == first_kind[k]), "the same car in the same street for a seed"); continue; }
                    first_kind[k] = p->street; first_paint[k] = paint;
                    if (!p->active) continue;
                    CHECK(p->health == bigo_cars_hull(p) && p->health == (p->street ? street_car_hull(p->street) : 300), "a whole %s (%d)", NAME[p->street], p->health);
                    seen |= 1 << p->street; paints |= 1 << paint;
                    for (int who = 0; who < 4; who++) { p->occupant_player_id = who; CHECK(bigo_cars_paint(p) == paint, "driver %d in a %s: paint %d, it was %d", who, NAME[p->street], bigo_cars_paint(p), paint); }
                    p->occupant_player_id = -1;
                }
            }
        }
        int np = 0; for (int k = 0; k < 26; k++) np += paints >> k & 1;
        CHECK((seen & 0x3f) == 0x3f && !(seen >> street_car_men() & 1) && (seen >> 7) && np >= 10, "all of them are out there, and none of The Men's (%x), in %d paints", seen, np);
        BuggyState m; memset(&m, 0, sizeof m); m.livery = 1; m.id = 3; CHECK(bigo_cars_paint(&m) == -1, "The Men's is black"); m.livery = 0; CHECK(bigo_cars_paint(&m) == 3, "an old tape's cars are painted by number, as they were");
        printf("   %d paints over twelve cities\n", np);
    }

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
    CHECK(c->health < 300 && c->health > 200, "the bodywork wore (%d)", c->health);
    printf("   twelve zombies: slowest %.0f km/h, body rose %.2f, hull %d\n", slowest, rise, c->health);
    int hull = c->health; h->health -= 10;
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(h->health == 97 && c->health == hull - 7, "the car takes 7 of a 10 hit (%d, hull %d)", h->health, c->health);
    c->vx = c->vz = 0; c->health = 0;
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(!h->in_vehicle && c->occupant_player_id < 0 && h->health == 52 && h->state != STATE_DEAD, "a wreck throws you clear");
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

    printf("== cars blow up: driven into a wall ==\n");
    int h30 = into_wall(30, &t), h70 = into_wall(70, &t), k70 = R.cars.last_crash_kmh;
    CHECK(h30 == 300, "a 30 km/h bump is a scrape (hull %d)", h30);
    CHECK(h70 > 110 && h70 < 200 && S.players[0].in_vehicle, "70 km/h: half a car left (%d, read as %d km/h)", h70, k70);
    int h120 = into_wall(120, &t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(h120 == 0 && g_blasts == 1 && !S.players[0].in_vehicle && R.cars.wrecked == 1, "120: it goes up (hull %d, %d blasts)", h120, g_blasts);
    CHECK(S.players[0].health == 55, "and you are thrown clear (%d)", S.players[0].health);
    printf("   hull left after a wall: 30 -> %d, 70 -> %d, 120 -> %d\n", h30, h70, h120);

    printf("== hard driving is not a crash ==\n");
    flat(); add(0, 0, 900, 4, 2, 4); load();
    fresh_run(t, 0);
    c = put(0, 0, 0, 0); seat(c);
    for (int k = 0; k < 2500; k++) {   /* full throttle, full lock, handbrake turns, stamping on the brakes */
        h->in_drive_fwd = (k / 200) % 3 == 2 ? -1.0f : 1.0f; h->in_drive_steer = (k / 90) % 3 - 1.0f; h->in_jump = (k / 150) % 4 == 3;
        tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16);
    }
    CHECK(R.cars.crashes == 0 && c->health == 300, "40 s of it: %d crashes, hull %d", R.cars.crashes, c->health);

    printf("== shot ==\n");
    fresh_run(t, 0);
    c = put(0, 0, -40, 90);                      /* side on, 40 units off */
    put(1, 0, -52, 90);                          /* and another parked behind it */
    float at = 0;
    CHECK(bigo_cars_ray(&R, &S, 0, 4, 0, 0, -0.05f, -0.99875f, 400, &at) == 0 && at > 36 && at < 40, "the ray finds the near one (%.1f)", at);
    CHECK(bigo_cars_ray(&R, &S, 0, 4, 0, 0, -0.05f, -0.99875f, 20, &at) == -1, "not through a wall at 20");
    CHECK(bigo_cars_ray(&R, &S, 0, 8, 0, 0, 0, -1, 400, &at) == -1, "nor over its roof");
    int zn = witness_ai_spawn_zombie(&S, 8, 0, -44, t), zf = witness_ai_spawn_zombie(&S, 60, 0, -44, t);
    bigo_run_tick(&R, &S, NULL, t += 16);
    int shots = 0;
    while (c->health > 0 && shots < 50) { bigo_cars_shoot(&R, &S, 0, 45); shots++; }
    CHECK(shots == 5, "five magnum rounds (%d)", shots);
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(g_blasts == 1 && S.players[zn].state == STATE_DEAD && S.players[zf].state != STATE_DEAD, "the blast takes the zombie beside it, not the one 60 off");
    CHECK(R.kills == 1, "your kill (%d)", R.kills);
    CHECK(h->health == 100, "you were 40 off: not a scratch (%d)", h->health);
    for (int k = 0; k < 3; k++) bigo_run_tick(&R, &S, NULL, t += 16);
    printf("   the car 12 behind it: hull %d, %d blasts\n", S.buggies[1].health, g_blasts);
    CHECK(S.buggies[1].health < 100, "the next one along is burning or gone (%d)", S.buggies[1].health);
    fresh_run(t, 0);
    c = put(0, 0, -7, 90); bigo_cars_shoot(&R, &S, 0, 9999);
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(h->health < 40 && h->state != STATE_DEAD, "stood next to it: it hurts (%d)", h->health);
    fresh_run(t, 0);
    c = put(0, 0, -7, 90); R.will_until_ms = t + 5000; bigo_cars_shoot(&R, &S, 0, 9999);
    bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(h->health == 100, "Unbreakable Will holds (%d)", h->health);

    printf("== car against car ==\n");
    fresh_run(t, 0);
    c = put(0, 0, 0, 0); seat(c); put(1, 0, -200, 0);
    for (int k = 0; k < 900 && !R.cars.crashes; k++) { h->in_drive_fwd = 1; tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16); }
    CHECK(R.cars.crashes == 2 && c->health < 300 && S.buggies[1].health < 300 && S.buggies[1].vz < -0.1f, "both are hurt and the parked one is shoved (%d, %d at %d km/h)", c->health, S.buggies[1].health, R.cars.last_crash_kmh);

    fresh_run(t, 0);
    c = put(0, 0, 0, 0); c->street = 4; put(1, 0, -9.0f, 0); S.buggies[1].street = 1; c->vz = -0.5f;      /* a van into a hatchback */
    bigo_run_tick(&R, &S, NULL, t += 16);
    bigo_run_tick(&R, &S, NULL, t += 16);
    for (int k = 0; k < 30 && S.buggies[1].vz > -0.05f; k++) { c->z += c->vz; bigo_run_tick(&R, &S, NULL, t += 16); }
    CHECK(S.buggies[1].vz < -0.35f && c->vz < -0.3f, "the van goes on and the hatchback goes flying (%.2f, %.2f)", c->vz, S.buggies[1].vz);

    printf("== the cards at the wheel: GETAWAY and CAR BOMB ==\n");
    fresh_run(t, 0);
    c = put(0, 0, 0, 0); seat(c); c->health = 200;
    bigo_run_give(&R, BIGO_CARD_GETAWAY); for (int w = 0; w < BIGO_WEAPONS; w++) R.next_fire_ms[w] = 0xFFFFFFFFu;   /* the bumper, not the pack */
    int zg = witness_ai_spawn_zombie(&S, 0, 0, -120, t);
    for (int k = 0; k < 500 && S.players[zg].state != STATE_DEAD; k++) { R.xp = 0; h->in_drive_fwd = 1; S.players[zg].x = 0; S.players[zg].z = -120; tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16); }
    CHECK(S.players[zg].state == STATE_DEAD && c->health > 200, "running one down mends the car (%d)", c->health);
    {
        int plain = bigo_crash_damage(70), before = into_wall(70, &t);
        flat(); add(0, 0, 900, 4, 2, 4); add(0, 10, -400, 80, 20, 4); load();
        fresh_run(t, 0); bigo_run_give(&R, BIGO_CARD_GETAWAY);
        c = put(0, 0, 0, 0); seat(c);
        for (int k = 0; k < 1500 && !R.cars.crashes; k++) { h->in_drive_fwd = bigo_cars_kmh(c) < 70 ? 1.0f : 0.0f; tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16); }
        CHECK(c->health > 240 && before < 200, "a 70 km/h wall costs it a quarter (hull %d, without the card %d, rule %d)", c->health, before, plain);
    }
    flat(); add(0, 0, 900, 4, 2, 4); load();
    fresh_run(t, 0);
    c = put(0, 0, 0, 0); seat(c);
    bigo_run_give(&R, BIGO_CARD_CAR_BOMB);
    for (int k = 0; k < 200; k++) { h->in_drive_fwd = 1; tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16); }
    c->occupant_player_id = -1; h->in_vehicle = 0; h->x = c->x + 6.0f; h->z = c->z + 8.0f;   /* out you go */
    float left = c->z;
    int zc = witness_ai_spawn_zombie(&S, 0, 0, left - 70.0f, t); S.players[zc].health = 200;
    for (int k = 0; k < 300 && !g_blasts; k++) { R.xp = 0; S.players[zc].x = c->x; S.players[zc].z = left - 70.0f; tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16); }
    CHECK(g_blasts == 1 && c->z < left - 50.0f && S.players[zc].state == STATE_DEAD, "it drives on and goes up on the first one it meets (%.0f units on)", (double)(left - c->z));
    CHECK(h->health > 60, "you are clear of it (%d)", h->health);

    printf("== The Men drive: standing in the open, five minutes in ==\n");
    int run_over = 0; const int starts = 8;      /* when a run starts decides where they come from: one start in eight or so they only wing you */
    for (int s_ = 0; s_ < starts; s_++) {
        fresh_run(t += 7777u, 0);
        unsigned t0 = t, first = 0;
        for (int k = 0; k < 4000 && R.phase == BIGO_PHASE_PLAY; k++) {
            clock_at(335, t);
            tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16);
            for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active && !S.players[i].in_vehicle) S.players[i].active = 0;   /* only the drivers */
            if (R.cars.hero_hit_ms && !first) first = t;
        }
        run_over += R.phase == BIGO_PHASE_DEAD && R.hp_men && first;
        printf("   first hit after %.1f s, over after %.1f s, %d cars\n", first ? (first - t0) / 1000.0 : -1.0, (t - t0) / 1000.0, R.cars.foes_came);
    }
    CHECK(run_over >= starts - 2, "they run you over (%d of %d)", run_over, starts);

    printf("== ...in their first minute: none; on fire they pull up and get out ==\n");
    CHECK(bigo_men_cars(1) == 0 && bigo_men_cars(2) == 1 && bigo_men_cars(5) == 3, "how many");
    fresh_run(t, 0);
    for (int k = 0; k < 700; k++) { clock_at(95, t); tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16); }
    CHECK(R.cars.foes_came == 0, "no cars yet (%d)", R.cars.foes_came);
    for (int k = 0; k < 300; k++) { clock_at(155, t); tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16); }
    int man = 0, burn = -1; for (int k = 0; k < MAX_BUGGIES; k++) if (R.cars.foe[k]) { man = R.cars.foe[k]; burn = k; }
    CHECK(man > 0 && S.players[man].in_vehicle, "their second, one comes");
    for (int k = 0; k < 250 && burn >= 0 && S.players[man].in_vehicle; k++) { S.buggies[burn].health = 70; R.cars.next_foe_ms = t + 90000u; h->health = R.hero_hp_last = 100; tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16); }
    CHECK(bigo_cars_foes(&R) == 0 && !S.players[man].in_vehicle && S.players[man].health > 0, "on foot, and still after you (hp %d)", S.players[man].health);

    printf("== shoot the driver's car out from under him ==\n");
    fresh_run(t, 0);
    for (int k = 0; k < 300; k++) { clock_at(155, t); tick_cars(); bigo_run_tick(&R, &S, NULL, t += 16); }
    int fk = -1; for (int k = 0; k < MAX_BUGGIES; k++) if (R.cars.foe[k]) fk = k;
    man = fk >= 0 ? R.cars.foe[fk] : 0;
    if (fk >= 0) bigo_cars_shoot(&R, &S, fk, 9999);
    bigo_run_tick(&R, &S, NULL, t += 16); bigo_run_tick(&R, &S, NULL, t += 16);
    CHECK(fk >= 0 && g_blasts == 1 && S.players[man].state == STATE_DEAD && R.men_killed == 1 && R.cars.foes_wrecked == 1, "he goes with it (men killed %d)", R.men_killed);

    printf("== The Men drive: through the city to you ==\n");
    {
        int came = 0, reached = 0, blown = 0, stuck = 0;
        for (unsigned seed = 1; seed <= 6; seed++) {
            bigo_city_init(&C, seed * 7919u); bigo_city_build(&C, &L, 0, 0); load();
            fresh_run(t, 0); R.seed = seed;
            bigo_city_spawn(&C, &h->x, &h->y, &h->z);
            float hx = h->x, hy = h->y, hz = h->z, best = 999;
            unsigned a0 = t;
            for (int k = 0; k < 2200; k++) {   /* 35 s; the hero stands and cannot die */
                clock_at(155, t); h->health = R.hero_hp_last = 100; h->x = hx; h->y = hy; h->z = hz; h->state = STATE_ALIVE;
                tick_cars(); bigo_run_tick(&R, &S, &C, t += 16);
                R.xp = 0;
                for (int q = 0; q < MAX_BUGGIES; q++) if (R.cars.foe[q]) {
                    float d = sqrtf((S.buggies[q].x - hx) * (S.buggies[q].x - hx) + (S.buggies[q].z - hz) * (S.buggies[q].z - hz));
                    if (d < best) best = d;
                }
                if (R.cars.hero_hit_ms) break;
            }
            came += R.cars.foes_came > 0; reached += best < 12.0f || R.cars.hero_hit_ms; blown += R.cars.foes_wrecked; stuck += best > 60.0f;
            printf("   seed %u: %d came, nearest %.0f, %s after %.0f s, %d crashed to bits\n", seed, R.cars.foes_came, best, R.cars.hero_hit_ms ? "hit you" : "no hit", (t - a0) / 1000.0, R.cars.foes_wrecked);
        }
        CHECK(came == 6 && reached >= 5 && stuck == 0, "in 6 cities: %d sent one, %d reached you, %d wrecked, %d stuck", came, reached, blown, stuck);
    }

    printf("== driveways and car parks ==\n");
    {
        int spots = 0, bad = 0, on = 0, kinds[6] = { 0 }, runs = 0, most = 0, lots = 0, early = 0, inside = 0;
        for (unsigned seed = 1; seed <= 24; seed++) {
            bigo_city_init(&C, seed * 7919u);
            for (int bz = -3; bz <= 3; bz++) for (int bx = -3; bx <= 3; bx++) {
                BigoCarSpot q[16]; int m = bigo_city_car_spots(&C, bx, bz, q, 16); float r[4], y; bigo_block_rect(&C, bx, bz, 0, r);
                for (int i = 0; i < m; i++) {
                    spots++; if (q[i].kind >= 0 && q[i].kind < 6) kinds[q[i].kind]++; else bad++;
                    on += bigo_city_street_y(&C, q[i].x, q[i].z, &y);
                    if (q[i].x < r[0] + 4 || q[i].x > r[2] - 4 || q[i].z < r[1] + 4 || q[i].z > r[3] - 4 || fabsf(q[i].y - bigo_city_ground_y(&C, q[i].x, q[i].z)) > 0.01f) bad++;
                    for (int j = 0; j < i; j++) if (q[j].key == q[i].key || ((q[j].x - q[i].x) * (q[j].x - q[i].x) + (q[j].z - q[i].z) * (q[j].z - q[i].z) < 36.0f)) bad++;
                }
            }
            if (seed > 8) continue;
            bigo_city_build(&C, &L, 0, 0); load(); fresh_run(t, 0); bigo_city_spawn(&C, &h->x, &h->y, &h->z);
            bigo_run_tick(&R, &S, &C, t += 16);
            int had[MAX_BUGGIES];
            for (int k = 0; k < 1500; k++) {      /* a walk down the street: nothing appears near */
                for (int i = 0; i < MAX_BUGGIES; i++) had[i] = S.buggies[i].active;
                h->z += 0.35f; h->health = R.hero_hp_last = 100; h->state = STATE_ALIVE; float y; if (bigo_city_street_y(&C, h->x, h->z, &y)) h->y = y;
                bigo_run_tick(&R, &S, &C, t += 16); R.xp = 0;
                int live = 0;
                for (int i = 0; i < MAX_BUGGIES; i++) if (S.buggies[i].active) {
                    float dx = S.buggies[i].x - h->x, dz = S.buggies[i].z - h->z; live++; early += !had[i] && dx * dx + dz * dz < 85.0f * 85.0f;
                }
                if (live > most) most = live;
            }
            for (int i = 0; i < MAX_BUGGIES; i++) if (S.buggies[i].active && (R.cars.home[i] & 0xC0000000u) == 0xC0000000u) {
                BuggyState *b_ = &S.buggies[i]; float x_ = b_->x, z_ = b_->z, y_ = b_->y; lots++;
                for (int k = 0; k < 90; k++) drive(b_, 0, 0);
                inside += fabsf(b_->x - x_) + fabsf(b_->z - z_) > 0.5f || fabsf(b_->y - y_) > 0.5f;
            }
            runs++;
        }
        CHECK(spots > 300 && !bad && !on, "%d places over 24 cities, %d wrong, %d in the street", spots, bad, on);
        CHECK(kinds[1] && kinds[2] && kinds[3] && kinds[4] && kinds[5], "every kind but the rally car (%d %d %d %d %d)", kinds[1], kinds[2], kinds[3], kinds[4], kinds[5]);
        CHECK(!early && most <= bigo_car_max() + bigo_lot_car_max() && lots > 4 && !inside, "in %d runs: %d at once, %d in lots, %d appeared near you, %d stand in something", runs, most, lots, early, inside);
    }

    printf("== petrol ==\n");
    {
        BigoStrip q; int bx = 0, bz = 0, found = 0;
        for (unsigned seed = 1; seed < 400 && !found; seed++) { bigo_city_init(&C, seed); if (bigo_block_strip(&C, 0, 0, &q) && q.plan == BIGO_PLAN_PETROL) found = 1; }
        float mx = (float)C.pitch * 0.5f, mz = mx, x, y, z;
        #define STATION() do { C.taken_count = 0; bigo_city_build_at(&C, &L, mx, mz); load(); fresh_run(t += 5000, 0); bigo_run_tick(&R, &S, &C, t += 16); \
            for (int i = 0; i < MAX_BUGGIES; i++) { S.buggies[i].active = 0; R.cars.mine[i] = 0; } R.cars.next_park_ms = t + 9999999u; } while (0)
        CHECK(found, "a petrol station somewhere");
        STATION();
        int mine[4] = { -1, -1, -1, -1 }, pumps = 0;
        for (int k = 0; k < C.pump_count; k++) for (int i = 0; i < 4; i++) { bigo_frame_at(&q.at, q.pu[i], q.pv[i], &x, &z); if (fabsf(C.pumps[k].x - x) < 0.1f && fabsf(C.pumps[k].z - z) < 0.1f) { mine[i] = k; pumps++; } }
        CHECK(pumps == 4, "four pumps (%d)", pumps);
        const BigoPump *p = &C.pumps[mine[0]]; y = p->y + 3.0f;
        float at = 0;
        CHECK(bigo_pumps_ray(&C, p->x, y, p->z - 12.0f, 0, 0, 1, 40.0f, &at) >= 0 && at > 9.0f && at < 12.0f, "a shot meets it (%.1f)", at);
        CHECK(bigo_pumps_ray(&C, p->x, y + 5.0f, p->z - 12.0f, 0, 0, 1, 40.0f, &at) < 0, "over it, it does not");
        h->x = p->x; h->z = p->z - 70.0f; h->y = p->y;                 /* you, well back */
        if (fabsf(p->z - 70.0f - q.at.oz) < 4) h->z -= 10;
        int z1 = witness_ai_spawn_zombie(&S, p->x + 5.0f, p->y, p->z + 3.0f, t), z2 = witness_ai_spawn_zombie(&S, p->x + 90.0f, p->y, p->z, t);
        bigo_run_tick(&R, &S, &C, t += 16);
        S.players[z1].x = p->x + 5.0f; S.players[z1].z = p->z + 3.0f; S.players[z2].x = p->x + 90.0f; S.players[z2].z = p->z;
        int kills = R.kills, hp2 = S.players[z2].health; unsigned t0 = t;
        bigo_pumps_shoot(&R, &C, mine[0], t);
        bigo_run_tick(&R, &S, &C, t += 16);
        CHECK(C.pumps[mine[0]].gone && R.pumps.blown == 1 && g_blasts == 1, "shot, it goes up at once (%d gone)", R.pumps.blown);
        CHECK(bigo_city_needs_refresh(&C, mx, mz), "and the city wants to be drawn again");
        while (t - t0 < 2500u) { bigo_run_tick(&R, &S, &C, t += 16); h->health = R.hero_hp_last = 100; R.xp = 0; }
        CHECK(R.pumps.blown == 4 && g_blasts == 4, "and the other three after it (%d)", R.pumps.blown);
        CHECK(R.kills == kills + 1 && S.players[z1].state == STATE_DEAD && S.players[z2].health == hp2, "the one beside it is yours (%d), the one ninety off never felt it", R.kills - kills);
        bigo_city_build_at(&C, &L, mx, mz);
        int back = 0; for (int k = 0; k < C.pump_count; k++) for (int i = 0; i < 4; i++) { bigo_frame_at(&q.at, q.pu[i], q.pv[i], &x, &z); back += fabsf(C.pumps[k].x - x) < 0.1f && fabsf(C.pumps[k].z - z) < 0.1f && !C.pumps[k].gone; }
        CHECK(!back && bigo_pumps_ray(&C, p->x, y, p->z - 12.0f, 0, 0, 1, 40.0f, &at) < 0, "they stay gone when the city is built again (%d back)", back);
        /* driven into */
        for (int fast = 0; fast < 2; fast++) {
            STATION();
            float rad, yaw = 0, sx, sz; bigo_frame_at(&q.at, q.pu[0], q.pv[0] - 40.0f, &sx, &sz);
            for (yaw = 0; yaw < 360; yaw += 90) { rad = -yaw * 0.0174533f; if (sinf(rad) * (C.pumps[mine[0]].x - sx) - cosf(rad) * (C.pumps[mine[0]].z - sz) > 30.0f) break; }
            bigo_frame_at(&q.at, q.pu[0], q.pv[0] - 16.0f, &sx, &sz);
            car(&S.buggies[0], sx, p->y, sz, yaw, 1); S.buggies[0].scene_id = SCENE_CUSTOM_LEVEL; R.cars.mine[0] = 1; S.buggies[0].health = 5000; h->x = sx; h->z = sz; h->y = p->y;
            float v = (fast ? 60.0f : 9.0f) / 112.5f; rad = -yaw * 0.0174533f;
            seat(&S.buggies[0]); S.buggies[0].vx = sinf(rad) * v; S.buggies[0].vz = -cosf(rad) * v;
            for (int k = 0; k < 160; k++) { tick_cars(); bigo_run_tick(&R, &S, &C, t += 16); h->health = R.hero_hp_last = 100; h->state = STATE_ALIVE; R.xp = 0; }
            CHECK(fast ? R.pumps.blown == 4 : R.pumps.blown == 0, "driven into at %d km/h: %d went up", fast ? 60 : 9, R.pumps.blown);
        }
        /* and a car that goes up beside one */
        STATION(); bigo_frame_at(&q.at, q.pu[0] - 14.0f, q.pv[0], &x, &z);
        car(&S.buggies[0], x, p->y, z, 0, 1); S.buggies[0].scene_id = SCENE_CUSTOM_LEVEL; R.cars.mine[0] = 1; h->x = p->x; h->z = p->z - 90.0f; S.buggies[0].health = 0;
        for (int k = 0; k < 160; k++) { bigo_run_tick(&R, &S, &C, t += 16); h->health = R.hero_hp_last = 100; h->state = STATE_ALIVE; }
        CHECK(R.pumps.blown == 4, "a car blown up on the forecourt takes the pumps with it (%d)", R.pumps.blown);
        (void)bx; (void)bz;
    }

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
