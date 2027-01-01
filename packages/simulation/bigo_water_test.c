/* bigo_water_test.c -- `make test-bigo-water`: the sea at the edge of BIG_O's cities and the canals through them, headless.
 *
 * Founder 2026-12-25, with a prompt: "make test-bigo-water (shoreline slope, dry-land suppression, ocean wave sync, wading/swimming state
 * transitions)". The world in every kind of city that has water, against the real boxes and the real ground; then you, a boat, the dead and a
 * car in it, through the real local_update. docs2/specs/BIGO_WATER_AND_COAST.md. `./bin/bigo_water_test map` prints a shore. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "../world/bigo_lots.h"
#include "../world/bigo_hoods.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_props.h"
#include "../world/bigo_water.h"
#include "witness_ai.h"
#include "ocean.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
int story_city(void); int bigo_director_kill_memory_ms(void);
int water_quay_cu(void); int water_bed_cu(void); int water_shore_len_u(void); int water_shore_cu(int); int water_wade_pm(int); int water_swim_cu(void); int water_float_cu(void); int water_swim_mu(void); int water_unit_mm(void); int water_sea_state(int);
int water_boat_top_mu(void); int water_dead_cu(void); int water_drown_ms(void); int water_canal_quay_cu(void); int water_canal_deep_cu(void);
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static CustomLevelData L; static BigoCity C; static BigoRun R;
#define ME (&local_state.players[0])
#define Q R.sea
static unsigned t = 1000;

static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_street_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { return bigo_city_route(&C, fx, fy, fz, tx, ME->y, tz, wx, wz); }
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { (void)now_ms; PlayerState *p = &s->players[slot]; p->health -= amount; if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; } }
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
    for (int i = 0; i < L.material_count; i++) g_custom_level_material_friction[i] = L.materials[i].friction;
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void at(float x, float z) { bigo_city_build_at(&C, &L, x, z); load(); }
/* a run in this city, you at (x, y, z) with a knife */
static void begin(float x, float y, float z, float yaw) {
    t += 200000u; srand(3);
    local_init_match(1, MODE_ZOMBIES); at(x, z);
    g_level_no_auto_traffic = 1;
    for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE;
    local_state.story_phase = STORY_PHASE_PLAYING;
    phys_respawn(ME, t);
    witness_ai_reset(5u, t);
    witness_ai_set_map_hook(map_cb); witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb);
    witness_ai_set_kill_memory_ms((unsigned)bigo_director_kill_memory_ms());
    bigo_run_start(&R, C.seed, t, 0, damage_hook); bigo_run_choose(&R, 0, t);
    bigo_sea_begin(&R, &C); phys_set_water_hook(bigo_sea_body); phys_set_boat_hook(bigo_sea_boat); phys_set_vessel_hooks(bigo_fleet_door, bigo_fleet_seat, bigo_fleet_step_out, bigo_fleet_hull);
    ME->x = x; ME->y = y; ME->z = z; ME->yaw = yaw; ME->vx = ME->vy = ME->vz = 0; ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE;
}
static int g_alone = 1, g_keep = -1, g_use;      /* nobody else about, but this one */
static void tick(float fwd, float str, float yaw, float pitch, int jump, int crouch) {
    if (g_alone) for (int i = 1; i < MAX_CLIENTS; i++) if (i != g_keep && local_state.players[i].active) witness_ai_despawn_body(&local_state, i);
    R.start_ms = t; for (int k = 0; k < BIGO_WEAPONS; k++) R.next_fire_ms[k] = t + 60000u;
    ME->in_drive_fwd = ME->in_vehicle ? fwd : 0; ME->in_drive_steer = ME->in_vehicle ? str : 0;
    ME->health = 100; ME->shield = 100; R.hero_hp_last = 100;
    t += 16; local_update(fwd, str, yaw, pitch, 0, WPN_KNIFE, jump, crouch, 0, 0, 0, 0, NULL, t);
    bigo_run_tick(&R, &local_state, &C, t);
    for (int k = 0; k < 9 && R.phase == BIGO_PHASE_OFFER; k++) { bigo_run_choose(&R, 0, t); memset(R.have, 0, sizeof R.have); }
}
static float speed(void) { return sqrtf(ME->vx * ME->vx + ME->vz * ME->vz); }
static float over(float x, float z) { return bigo_water_y(&C, x, z, Q.sec); }
static float shore_x(void) { return (float)C.coast * (float)C.pitch + bigo_street_half(&C, 1, C.coast) + bigo_street_walk(&C, 1, C.coast); }
/* where the land is this high at z, coming from the promenade */
static float down_to(float y, float z) { float x = shore_x(); while (bigo_city_ground_y(&C, x, z) > y && x < shore_x() + 400.0f) x += 0.5f; return x; }
static int walk_to(PlayerState *p, float tx, float tz, int most) {
    for (int k = 0; k < most; k++) {
        float dx = tx - p->x, dz = tz - p->z, d = sqrtf(dx * dx + dz * dz); if (d < 1.2f) return 1;
        float sp = d < 0.42f ? d : 0.42f; p->vx = dx / d * sp; p->vz = dz / d * sp; p->vy -= 0.05f; if (p->vy < -2.0f) p->vy = -2.0f;
        p->x += p->vx; p->y += p->vy; p->z += p->vz; resolve_collision(p);
    }
    return 0;
}
static void stood(PlayerState *p, float x, float y, float z) { memset(p, 0, sizeof *p); p->active = 1; p->scene_id = SCENE_CUSTOM_LEVEL; p->state = STATE_ALIVE; p->x = x; p->y = y; p->z = z; }

/* ---- the world ------------------------------------------------------------------------------------------------------------------------------ */
static void the_rules(void) {
    printf("== one wave for the eyes, the hull and the feet ==\n");
    int off = 0, n = 0; float most = 0, U = 1000.0f / (float)water_unit_mm();
    for (int k = 0; k < 4000; k++) {
        float x = (float)(rand() % 40000) * 0.1f - 2000.0f, z = (float)(rand() % 40000) * 0.1f - 2000.0f; double s = (double)(rand() % 3600000) * 0.001;
        for (int w = 0; w < 2; w++) { float a = bigo_wave_y(w, x, z, s), b = ocean_height_m(x / U, z / U, (float)s, water_sea_state(w)) * U; n++; off += memcmp(&a, &b, sizeof a) != 0; if (w == 0 && fabsf(a) > most) most = fabsf(a); if (w == 1) off += fabsf(a) > 0.01f; }
    }
    CHECK(!off && most > 0.4f && most <= bigo_wave_most(BIGO_WATER_SEA) + 1e-4f, "%d of %d samples are not ocean.h's; the highest crest is %.2f of %.2f", off, n, most, bigo_wave_most(BIGO_WATER_SEA));
    int up = 0; for (int d = 0; d < 400; d++) up += water_shore_cu(d + 1) > water_shore_cu(d);
    CHECK(!up && water_shore_cu(0) == water_quay_cu() && water_shore_cu(400) == water_bed_cu(), "the shore goes down all the way: %d places where it does not", up);
}
static void the_shore(unsigned seed, int kind, int say) {
    bigo_city_init_kind(&C, seed, (kind < 0 ? 0xFF : kind) | BIGO_KIND_NO_PARK); float P = (float)C.pitch; char name[48]; snprintf(name, sizeof name, "seed %u (%s)", seed, bigo_city_kind_label(C.kind));
    CHECK(C.coast >= 3 && C.coast % 3 == 0 && !C.canal, "%s: its last street is %d", name, C.coast);
    float X = (float)C.coast * P, S = shore_x(), quay = (float)water_quay_cu() * 0.01f, bed = (float)water_bed_cu() * 0.01f;
    /* the promenade is level, the land falls from it to the bed, never by a wall, and there is a waterline everywhere */
    float steep = 0, lo = 1e9f, hi = -1e9f; int not_level = 0, up = 0, seams = 0, dry_bed = 0;
    for (float z = -6 * P; z < 6 * P; z += 13.0f) {
        not_level += fabsf(bigo_city_ground_y(&C, X, z) - quay) > 0.01f || fabsf(bigo_city_ground_y(&C, X + bigo_street_half(&C, 1, C.coast), z) - quay) > 0.01f;
        float was = bigo_city_ground_y(&C, S, z); for (float x = S + 1.0f; x < S + 260.0f; x += 1.0f) { float y = bigo_city_ground_y(&C, x, z); if (was - y > steep) steep = was - y; up += y > was + 0.02f; was = y; }
        dry_bed += fabsf(was - bed) > 0.01f; float w = down_to(0, z) - S; if (w < lo) lo = w; if (w > hi) hi = w;
    }
    for (int bx = C.coast - 1; bx <= C.coast + 2; bx++) for (int bz = -4; bz < 4; bz++) { const float *a = bigo_ground_tile(&C, bx, bz); float e[BIGO_GROUND_N + 1]; for (int g = 0; g <= BIGO_GROUND_N; g++) e[g] = a[g * (BIGO_GROUND_N + 1) + BIGO_GROUND_N]; a = bigo_ground_tile(&C, bx + 1, bz); for (int g = 0; g <= BIGO_GROUND_N; g++) seams += fabsf(e[g] - a[g * (BIGO_GROUND_N + 1)]) > 0.001f; }
    CHECK(!not_level && !up && !seams && !dry_bed, "%s: the promenade is off its level at %d places, the shore goes up at %d, %d steps at the seams, %d ends of it not on the bed", name, not_level, up, seams, dry_bed);
    CHECK(steep < 0.62f && lo > 25.0f && hi < 75.0f && hi - lo > 4.0f, "%s: the shore falls %.2f in one unit at the most; the waterline is %.0f to %.0f from the promenade", name, steep, lo, hi);
    /* nothing of the city's is out there */
    int things = 0, streets = 0, crossings = 0; float y;
    for (int bz = -5; bz <= 5; bz++) for (int bx = C.coast; bx < C.coast + 5; bx++) {
        BigoPad pad[BIGO_PADS_MAX]; BigoCarSpot spot[16]; BigoProp prop[BIGO_PROPS_MAX]; BigoHouse hs[BIGO_HOUSES_MAX]; BigoStrip st; BigoRowUnit ru[BIGO_ROWS_MAX]; BigoMass ms[BIGO_MASSES_MAX];
        things += bigo_block_plan_of(&C, bx, bz) != BIGO_PLAN_SEA || bigo_city_district_of(&C, bx, bz) != BIGO_DISTRICT_HARBOR; things += bigo_block_pads(&C, bx, bz, pad) + bigo_city_car_spots(&C, bx, bz, spot, 16) + bigo_block_houses(&C, bx, bz, hs) + bigo_block_strip(&C, bx, bz, &st) + bigo_block_rows(&C, bx, bz, ru) + bigo_block_masses(&C, bx, bz, ms);
        int n = bigo_city_props(&C, bx, bz, prop, BIGO_PROPS_MAX); for (int k = 0; k < n; k++) things += prop[k].y < 0.4f;
        for (int k = 0; k < 40; k++) streets += bigo_city_street_y(&C, (float)bx * P + bigo_street_half(&C, 1, C.coast) + 1.0f + (float)(k * 37 % 180), (float)bz * P + (float)(k * 53 % 208), &y);
    }
    for (int i = C.coast - 8; i <= C.coast; i++) for (int j = -8; j <= 8; j++) crossings += bigo_city_intersection_y(&C, i, j) < quay - 0.01f;
    CHECK(!things && !streets && !crossings, "%s: %d things that belong on dry land are in the sea, %d places in it are a street, %d crossings are lower than the quay", name, things, streets, crossings);
    int ix, iz; if (bigo_city_icon(&C, &ix, &iz)) CHECK(!bigo_sea_block(&C, ix), "%s: its landmark is in the sea", name);
    /* what is built: a pier in every other block, over the highest wave, and nothing else but rocks and what lies on the bottom */
    at(X, 0); int piers = 0, strange = 0, sunk = 0, floats = 0;
    for (int i = 0; i < L.count; i++) { const LevelBox *b = &L.boxes[i]; if (b->x - b->w * 0.5f < S + 6.0f) continue; const char *m = L.materials[b->material_idx].name; strange += strcmp(m, "planks") && strcmp(m, "deck") && strcmp(m, "pump") && strcmp(m, "clapboard") && strcmp(m, "shingle"); }
    for (int k = 0; k < C.pickup_count; k++) { const BigoPickup *p = &C.pickups[k]; if (p->x < S) continue; sunk++; floats += p->y - bigo_city_ground_y(&C, p->x, p->z) > 2.0f; }
    for (int bz = -3; bz <= 3; bz++) {
        BigoPier p; if (!bigo_pier(&C, bz, &p)) continue;
        piers++; PlayerState b; stood(&b, p.x0 - 6.0f, quay + 1.0f, p.z);
        int out = walk_to(&b, p.x1 - (p.light || p.hut ? 20.0f : 3.0f), p.z + (p.light || p.hut ? 0 : 0), 900); float deck = b.y; int back = walk_to(&b, p.x0 - 6.0f, p.z, 900);
        CHECK(out && fabsf(deck - p.y) < 0.3f && back && fabsf(b.y - quay) < 0.6f, "%s: the pier of block %d: out %d (%.1f, its deck is %.1f), back %d (%.1f)", name, bz, out, deck, p.y, back, b.y);
        CHECK(p.y > bigo_wave_most(BIGO_WATER_SEA) + 1.0f, "%s: a wave goes over the pier", name);
        float side = p.z + (float)p.way * (p.wide * 0.5f + 2.5f); stood(&b, p.sx1 + 1.0f, -4.0f, side);
        int climbs = walk_to(&b, p.sx0 + 1.5f, side, 600) && walk_to(&b, p.sx0 + 1.5f, p.z, 600); CHECK(climbs && fabsf(b.y - p.y) < 0.4f, "%s: up the steps of the pier of block %d: %d, %.1f", name, bz, climbs, b.y);
        BigoMooring m[BIGO_MOORINGS_MAX]; int n = bigo_moorings(&C, C.coast, bz, m, BIGO_MOORINGS_MAX);
        for (int k = 0; k < n; k++) { int bad = 0; for (int i = 0; i < map_count; i++) { const Box *q = &map_geo[i]; bad += q->y + q->h * 0.5f > -0.8f && q->y - q->h * 0.5f < 3.0f && fabsf(q->x - m[k].x) < q->w * 0.5f + 4.8f && fabsf(q->z - m[k].z) < q->d * 0.5f + 2.0f; } CHECK(!bad && bigo_city_ground_y(&C, m[k].x, m[k].z) < -3.0f, "%s: a boat of block %d lies in %d boxes, over %.1f", name, bz, bad, bigo_city_ground_y(&C, m[k].x, m[k].z)); }
        CHECK(n >= 1, "%s: no boat at the pier of block %d", name, bz);
    }
    CHECK(piers >= 3 && !strange && sunk >= 1 && !floats, "%s: %d piers, %d boxes out there that are none of its, %d things on the bottom, %d of them not on it", name, piers, strange, sunk, floats);
    /* from anywhere to somebody on the beach and back, on foot */
    unsigned rs = seed * 977u; int lost = 0;
    for (int k = 0; k < 24; k++) {
        #define ROLL() ((rs = rs * 1664525u + 1013904223u), (float)((rs >> 12) % 1000u) * 0.001f)
        float bzz = (ROLL() - 0.5f) * 3.0f * P, bxx = down_to(0.6f, bzz) - ROLL() * 20.0f, sx = X - (float)(int)(ROLL() * 3.0f) * P, sz = (ROLL() - 0.5f) * 5.0f * P; int in = k & 1; float a[2][2] = { { sx, sz }, { bxx, bzz } };
        PlayerState b; stood(&b, a[in][0], bigo_city_ground_y(&C, a[in][0], a[in][1]) + 1.0f, a[in][1]); int ok = 0; float tx = a[!in][0], tz = a[!in][1], ty = bigo_city_ground_y(&C, tx, tz);
        for (int q = 0; q < 6000 && !ok; q++) {
            float wx, wz, gx = tx, gz = tz; if (bigo_city_route(&C, b.x, b.y, b.z, tx, ty, tz, &wx, &wz)) { gx = wx; gz = wz; }
            float dx = gx - b.x, dz = gz - b.z, d = sqrtf(dx * dx + dz * dz); if (d > 0.01f) { b.vx = dx / d * 0.45f; b.vz = dz / d * 0.45f; }
            b.vy -= 0.05f; if (b.vy < -2.0f) b.vy = -2.0f; b.x += b.vx; b.y += b.vy; b.z += b.vz; resolve_collision(&b);
            ok = (tx - b.x) * (tx - b.x) + (tz - b.z) * (tz - b.z) < 36.0f;
        }
        lost += !ok; if (!ok && say) printf("   lost at %.0f %.1f %.0f on the way from (%.0f %.0f) to (%.0f %.0f)\n", b.x, b.y, b.z, a[in][0], a[in][1], tx, tz);
    }
    CHECK(lost <= 1, "%s: %d of 24 got lost between the streets and the beach", name, lost);
    if (say) printf("   %s: the last street is %d; it falls %.2f a unit at most, the water begins %.0f to %.0f from the promenade; %d piers, %d things sunk\n", name, C.coast, steep, lo, hi, piers, sunk);
}
static int the_canal(unsigned seed, int kind, int say) {
    bigo_city_init_kind(&C, seed, kind); if (!C.canal) return 0;
    float P = (float)C.pitch, y; int H = 1 << 20; char name[48]; snprintf(name, sizeof name, "seed %u (%s)", seed, bigo_city_kind_label(C.kind));
    for (int i = -12; i <= 12; i++) if (bigo_highway(&C, i) && abs(i) < abs(H)) H = i;
    CHECK(abs(H) >= 3 && abs(H) <= 9 && !C.coast, "%s: its canal is at %d", name, H);
    float quay = (float)water_canal_quay_cu() * 0.01f, bed = quay - (quay + (float)water_canal_deep_cu() * 0.01f); int off = 0, dry = 0, low = 0, steep = 0, stairs = 0;
    for (float z = -8 * P; z < 8 * P; z += 9.0f) {
        off += fabsf(bigo_city_ground_y(&C, (float)H * P, z) - bed) > 0.01f || fabsf(bigo_city_ground_y(&C, (float)H * P + 16.0f, z) - quay) > 0.01f; int w = -1;
        dry += !bigo_water_at(&C, (float)H * P + 5.0f, z, &w) || w != BIGO_WATER_CANAL || bigo_water_at(&C, (float)H * P + 20.0f, z, &w);
    }
    for (int j = -8; j <= 8; j++) { low += !bigo_highway_bridge(&C, H, j) || !bigo_highway_deck(&C, (float)H * P, (float)j * P, &y) || y - 3.0f < 9.0f; for (int i = H - 6; i <= H + 6; i++) steep += fabsf(bigo_city_intersection_y(&C, i, j) - bigo_city_intersection_y(&C, i + 1, j)) > 20.01f; }
    CHECK(!off && !dry && !low && !steep, "%s: the canal's bed or its quays are off their level at %d places, %d without water, %d bridges too low for a boat, %d streets too steep", name, off, dry, low, steep);
    at((float)H * P, 0); int over_it = 0, bridges = 0;
    for (int j = -2; j <= 2; j++) { PlayerState b; bridges++; stood(&b, (float)H * P - 50.0f, bigo_city_ground_y(&C, (float)H * P - 50.0f, (float)j * P) + 1.0f, (float)j * P); over_it += walk_to(&b, (float)H * P + 50.0f, (float)j * P, 900); }
    CHECK(over_it == bridges, "%s: over %d of %d bridges on foot", name, over_it, bridges);
    for (int j = -3; j <= 2; j++) {
        BigoSteps s; if (!bigo_canal_steps(&C, H, j, &s)) continue;
        stairs++; PlayerState b; float mx = (s.x0 + s.x1) * 0.5f; stood(&b, mx, s.bed + 1.0f, s.z1 + 3.0f);
        int up = walk_to(&b, mx, s.z0 - 3.0f, 900); float top = b.y; int out = walk_to(&b, (float)H * P + (float)s.side * 16.0f, s.z0 - 3.5f, 400);
        CHECK(up && fabsf(top - s.top) < 0.6f && out && fabsf(b.y - s.top) < 1.0f, "%s: the steps of block %d: up %d (%.1f of %.1f), out on to the pavement %d (%.1f)", name, j, up, top, s.top, out, b.y);
        BigoMooring m[BIGO_MOORINGS_MAX]; int n = bigo_moorings(&C, H, j, m, BIGO_MOORINGS_MAX); CHECK(n == 1, "%s: no boat at the steps of block %d", name, j);
        for (int k = 0; k < n; k++) { int bad = 0; for (int i = 0; i < map_count; i++) { const Box *q = &map_geo[i]; bad += q->y + q->h * 0.5f > -0.8f && q->y - q->h * 0.5f < 3.0f && fabsf(q->x - m[k].x) < q->w * 0.5f + 2.0f && fabsf(q->z - m[k].z) < q->d * 0.5f + 4.8f; } CHECK(!bad, "%s: the boat at the steps of block %d lies in %d boxes", name, j, bad); }
    }
    CHECK(stairs >= 2, "%s: %d flights of steps down to it", name, stairs);
    /* round it, over it: nobody gets lost, nobody ends up in it */
    unsigned rs = seed * 977u; int lost = 0;
    for (int k = 0; k < 30; k++) {
        float a[2][2]; for (int e = 0; e < 2; e++) { a[e][0] = (float)H * P + (ROLL() - 0.5f) * 4.0f * P; a[e][1] = (float)((int)(ROLL() * 4.0f) - 1) * P + (ROLL() - 0.5f) * 16.0f; }
        if (k % 3 == 0) { a[1][0] = (float)H * P + (ROLL() - 0.5f) * 16.0f; a[1][1] += P * 0.4f; }      /* to somebody who is in it: to its edge, no further */
        PlayerState b; bigo_city_street_y(&C, a[0][0], a[0][1], &y); stood(&b, a[0][0], y + 0.5f, a[0][1]); int ok = 0; float ty = -1.9f, least = 1e9f; if (k % 3) bigo_city_street_y(&C, a[1][0], a[1][1], &ty);
        for (int q = 0; q < 6000 && !ok; q++) {
            float wx, wz, gx = a[1][0], gz = a[1][1]; if (bigo_city_route(&C, b.x, b.y, b.z, a[1][0], ty, a[1][1], &wx, &wz)) { gx = wx; gz = wz; }
            float dx = gx - b.x, dz = gz - b.z, d = sqrtf(dx * dx + dz * dz); if (d > 0.01f) { b.vx = dx / d * 0.45f; b.vz = dz / d * 0.45f; }
            b.vy -= 0.05f; if (b.vy < -2.0f) b.vy = -2.0f; b.x += b.vx; b.y += b.vy; b.z += b.vz; resolve_collision(&b); if (b.y < least) least = b.y;
            ok = (a[1][0] - b.x) * (a[1][0] - b.x) + (a[1][1] - b.z) * (a[1][1] - b.z) < (k % 3 == 0 ? 900.0f : 36.0f);
        }
        lost += !ok || least < 5.0f; if ((!ok || least < 5.0f) && say) printf("   lost at %.0f %.1f %.0f (lowest %.1f) on the way from (%.0f %.0f) to (%.0f %.0f); the canal is at %.0f\n", b.x, b.y, b.z, least, a[0][0], a[0][1], a[1][0], a[1][1], (float)H * P);
    }
    CHECK(lost <= 1, "%s: %d of 30 got lost round the canal, or fell in", name, lost);
    if (say) printf("   %s: the canal is street %d; %d flights of steps\n", name, H, stairs);
    return 1;
}

/* ---- in it ------------------------------------------------------------------------------------------------------------------------------------------ */
static void you(void) {
    printf("== you ==\n");
    g_alone = 1; float z = 60.0f, S = shore_x(), top = 0, most = 0;
    begin(S + 14.0f, bigo_city_ground_y(&C, S + 14.0f, z) + 0.5f, z, 270.0f);
    for (int k = 0; k < 20; k++) tick(0, 0, 270, 0, 0, 0);
    /* walk straight in: full speed on the beach, slower the deeper, then you swim, and your eyes stay over it */
    int waded = 0, swam = 0, was = 0, back = 0, blind = 0, wrong = 0; float wade_least = 9, wade_most = 0;
    for (int k = 0; k < 420; k++) {
        tick(1, 0, 270, 0, 0, 0); float deep = Q.deep;
        if (ME->swims == 0 && speed() > top) top = speed();
        if (ME->swims == 1) { waded++; wade_least = fminf(wade_least, speed()); wade_most = fmaxf(wade_most, speed()); wrong += deep > 2.4f; }
        if (ME->swims == 2) { swam++; if (swam > 60) most = fmaxf(most, speed()); blind += swam > 60 && Q.under; wrong += deep < 1.2f; }
        back += was == 2 && ME->swims != 2; was = ME->swims;
    }
    CHECK(top > 0.62f && waded > 10 && wade_least < 0.56f && wade_most > 0.6f, "on the beach %.2f a tick; wading for %d ticks, %.2f to %.2f", top, waded, wade_most, wade_least);
    CHECK(swam > 200 && most > 0.36f && most < 0.46f && !blind && !back && !wrong, "swimming for %d ticks at %.2f; under water with nothing pressed for %d of them, back on your feet %d times, %d ticks at the wrong depth", swam, most, blind, back, wrong);
    printf("   %.0f units a second on the sand, %.0f where you begin to swim, %.0f swimming\n", top * 62.5f, wade_least * 62.5f, most * 62.5f);
    /* nothing pressed: you stop, and ride the waves */
    float lo = 9, hi = -9, sway = 0; for (int k = 0; k < 700; k++) { tick(0, 0, 270, 0, 0, 0); if (k > 150) { lo = fminf(lo, Q.deep); hi = fmaxf(hi, Q.deep); sway = fmaxf(sway, speed()); } }
    CHECK(lo > 1.3f && hi < 2.5f && sway < 0.01f, "at rest you hang %.2f to %.2f deep and drift %.3f", lo, hi, sway);
    /* down, with the key; nothing pressed: up again; down, looking where you go */
    float y0 = ME->y; for (int k = 0; k < 90; k++) tick(0, 0, 270, 0, 0, 1);
    float y1 = ME->y; CHECK(y1 < y0 - 15.0f && Q.under, "diving: from %.1f to %.1f in a second and a half", y0, y1);
    /* let go: you stay there, for as long as you like */
    for (int k = 0; k < 60; k++) tick(0, 0, 270, 0, 0, 0);
    float h0 = ME->y; for (int k = 0; k < 1500; k++) tick(0, 0, 270, 0, 0, 0); CHECK(fabsf(ME->y - h0) < 0.05f && y1 - h0 < 3.5f && Q.under, "let go, you stay down: from %.2f, %.2f in 24 seconds", h0, ME->y);
    /* straight ahead is straight ahead, looking a little down or up as one does; and as fast as at the top */
    for (int e = -1; e <= 1; e++) { float yy = ME->y, xx = ME->x; for (int k = 0; k < 200; k++) tick(1, 0, 270, 10.0f * (float)e, 0, 0); CHECK(fabsf(ME->y - yy) < 0.1f && ME->x - xx > 75.0f, "under water, looking %d degrees: %.1f forward, %.2f up", 10 * e, ME->x - xx, ME->y - yy); for (int k = 0; k < 180; k++) tick(1, 0, 90, 0, 0, 0); }
    /* to the side and backwards; and up or down with the keys on the way: still forward */
    { float yy = ME->y, zz = ME->z; for (int k = 0; k < 100; k++) tick(0, 1, 270, 40, 0, 0); CHECK(fabsf(ME->y - yy) < 0.1f && fabsf(ME->z - zz) > 30.0f, "sideways: %.1f, %.2f up", ME->z - zz, ME->y - yy); float xx = ME->x; yy = ME->y; for (int k = 0; k < 30; k++) tick(1, 0, 270, 0, 1, 0); CHECK(ME->x - xx > 6.0f && ME->y > yy + 5.0f && Q.under, "forward and Space: %.1f and %.1f up", ME->x - xx, ME->y - yy); }
    /* and it comes on from nothing: no angle at which forward turns into down */
    { float last = 0, jump_ = 0; for (int a = 0; a <= 88; a += 2) { ShankpitWater w = { 0.4f, 2.2f, 0.8f, 1.9f, 0.95f, 0.46f, 0.44f, 0.034f, 0.33f, 0.30f, 0.62f, 0.012f, 0.9f, 0.955f, 32, 12, 0.5f, 1.3f }; float vx = 0, vy = 0, vz = 0; int stay = 1; MoveIntent in = { 1, 0, 0, 0, 0 }; for (int k = 0; k < 90; k++) shankpit_water_step(&w, 12.0f, SHANKPIT_SWIMS, in, (float)-a, 0, 0, 0, 0, &stay, &vx, &vy, &vz); jump_ = fmaxf(jump_, fabsf(vy - last)); last = vy; } CHECK(jump_ < 0.03f && last < -0.4f, "two degrees more make %.3f of difference at most; straight down %.2f", jump_, last); }
    /* near the top the water has you up again, and there is no halfway: head out, or well under */
    { begin(S + 220.0f, -1.9f, z, 270.0f); for (int k = 0; k < 100; k++) tick(0, 0, 270, 0, 0, 0); for (int k = 0; k < 4; k++) tick(0, 0, 270, 0, 0, 1); for (int k = 0; k < 400; k++) tick(0, 0, 270, 0, 0, 0); CHECK(!Q.under, "a dip, and your head is out again: %.1f deep", Q.deep); for (int k = 0; k < 400; k++) { tick(1, 0, 270, -25, 0, 0); } CHECK(!Q.under, "looking a little down at the top you still swim along it: %.1f deep", Q.deep); for (int k = 0; k < 90; k++) tick(0, 0, 270, 0, 0, 1); }
    int up = 0; while (Q.deep > 2.6f && up < 900) { tick(1, 0, 270, 60, 0, 0); up++; } CHECK(up < 200, "looking up, and forward: %d ticks", up); y0 = ME->y;
    for (int k = 0; k < 90; k++) tick(1, 0, 270, -50, 0, 0); float y2 = ME->y; CHECK(y2 < y0 - 10.0f, "diving where you look: %.1f", y2);
    for (int k = 0; k < 90; k++) tick(1, 0, 270, 50, 0, 0); CHECK(ME->y > y2 + 10.0f, "and up: %.1f", ME->y);
    up = 0; while (Q.deep > 2.6f && up < 900) { tick(0, 0, 270, 0, 1, 0); up++; } CHECK(up < 60, "Space takes you up in %d ticks", up);
    for (int k = 0; k < 60; k++) tick(0, 0, 270, 0, 1, 0); CHECK(ME->swims == 2 && !Q.under, "and holding it keeps you there: %d, %.1f deep", ME->swims, Q.deep);
    /* to the bottom, and along it */
    for (int k = 0; k < 400; k++) tick(1, 0, 270, 0, 0, 1);
    float bed = bigo_city_ground_y(&C, ME->x, ME->z); CHECK(fabsf(ME->y - bed) < 0.6f && bed < -20.0f, "at the bottom: %.1f of %.1f", ME->y, bed);
    { float xx = ME->x; for (int k = 0; k < 200; k++) tick(1, 0, 270, 0, 0, 1); CHECK(ME->x - xx > 75.0f, "along the bottom you swim as you do anywhere: %.1f in 200 ticks", ME->x - xx); }      /* (it was 6.8: the ground held your feet) */
    /* a jump off the bottom is no jump */
    tick(0, 0, 270, 0, 1, 0); CHECK(ME->vy < 0.5f, "Space on the bottom throws you up at %.2f", ME->vy);
    /* back to the beach: on your feet again, and out */
    int out = 0; for (; out < 4000 && !(ME->swims == 0 && ME->on_ground && ME->y > 0.5f); out++) tick(1, 0, 90, 0, 0, 0);
    CHECK(out < 2500, "swimming ashore: %d ticks, at %.0f, %.1f high", out, ME->x - S, ME->y);
    /* Space at the top: out on to the pier */
    for (int bz = -2; bz <= 2; bz++) {
        BigoPier p; if (!bigo_pier(&C, bz, &p)) continue; int won = 0;
        for (int go = 0; go < 6; go++) {      /* whatever the wave does just then */
            begin(p.x0 + 126.0f, -1.9f, p.z - (float)p.way * (p.wide * 0.5f + 9.0f), p.way > 0 ? 180.0f : 0.0f); for (int k = 0; k < 60 + go * 37; k++) tick(0, 0, ME->yaw, 0, 0, 0);
            for (int k = 0; k < 40; k++) { float left = (p.z - ME->z) * (float)p.way; tick(left > 4.0f ? 1.0f : ME->vz * (float)p.way > 0.1f ? -0.4f : 0.0f, 0, ME->yaw, 0, k > 4 && k < 30, 0); }
            for (int k = 0; k < 30; k++) tick(0, 0, ME->yaw, 0, 0, 0);
            won += ME->on_ground && ME->y > p.y - 0.2f;
        }
        CHECK(won == 6, "out of the water on to the pier: %d of 6 times", won); break;
    }
    /* thrown in from high up: under, and then up */
    begin(S + 220.0f, 40.0f, z, 270.0f); Q.splashes = 0; int deepest = 0; for (int k = 0; k < 500; k++) { tick(0, 0, 270, 0, 0, 0); if ((int)Q.deep > deepest) deepest = (int)Q.deep; }
    CHECK(deepest >= 4 && deepest < 26 && Q.deep < 2.6f && ME->swims == 2 && Q.splashes >= 1, "a fall from 40: %d deep, then %.1f, %d splashes", deepest, Q.deep, Q.splashes);
}
static BuggyState *boat_near(float x, float z) { BuggyState *b = NULL; float d = 1e9f; for (int k = 0; k < MAX_BUGGIES; k++) { BuggyState *q = &local_state.buggies[k]; float e = hypotf(q->x - x, q->z - z); if (q->active && q->boat && e < d) { d = e; b = q; } } return b; }
static void a_boat(void) {
    printf("== a boat ==\n");
    BigoPier p; int bz = 0; while (!bigo_pier(&C, bz, &p)) bz++;
    g_alone = 1; begin(p.x0 + 60.0f, p.y + 0.5f, p.z, 270.0f); for (int k = 0; k < 300; k++) tick(0, 0, 270, 0, 0, 0);
    int boats = 0; for (int k = 0; k < MAX_BUGGIES; k++) boats += local_state.buggies[k].active && local_state.buggies[k].boat;
    BuggyState *b = boat_near(p.sx1 + 9.0f, p.z); CHECK(boats >= 3 && b, "%d boats at the pier", boats); if (!b) return;
    for (int k = 0; k < MAX_BUGGIES; k++) if (k != b->id) { local_state.buggies[k].active = 0; R.cars.mine[k] = 0; } Q.next_moor_ms = Q.fleet.next_look_ms = R.cars.next_park_ms = t + 9000000u; b->boat = BIGO_BOAT_SKIFF; b->health = bigo_cars_hull(b); b->y = 1.5f; Q.afloat[b->id] = 0; for (int k = 0; k < 200; k++) tick(0, 0, 270, 0, 0, 0);      /* (whatever lies there: this is about the skiff. The others: bigo_fleet_test.c) */
    float bx = b->x, bzz = b->z, lo = 99, hi = -99, tilt = 0;
    for (int k = 0; k < 900; k++) { tick(0, 0, 270, 0, 0, 0); float keel = b->y - 2.0f - over(b->x, b->z); lo = fminf(lo, keel); hi = fmaxf(hi, keel); tilt = fmaxf(tilt, fmaxf(fabsf(b->pitch), fabsf(b->roll))); }
    CHECK(hypotf(b->x - bx, b->z - bzz) < 2.0f && lo > -1.9f && hi < 0.6f && tilt > 0.5f && tilt < 16.0f, "moored, it moved %.1f; its keel is %.2f to %.2f under the water, it tilts %.1f", hypotf(b->x - bx, b->z - bzz), -hi, -lo, tilt);
    /* in from the pier's edge */
    ME->x = b->x; ME->z = p.z + (float)p.way * (p.wide * 0.5f - 0.6f); ME->y = p.y; tick(0, 0, 270, 0, 0, 0);
    float reach = sqrtf((ME->x - b->x) * (ME->x - b->x) + (ME->y - b->y) * (ME->y - b->y) + (ME->z - b->z) * (ME->z - b->z)); BuggyState *hit = buggy_find_nearby(SCENE_CUSTOM_LEVEL, ME->x, ME->y, ME->z, 6.0f);
    CHECK(hit == b && buggy_try_enter(ME, b), "from the edge of the pier it is %.1f away", reach);
    /* out to sea, flat out */
    float x0 = b->x, best = 0, air = 0; int secs = 0; for (int k = 0; k < 900; k++) { tick(1, 0, 270, 0, 0, 0); float v = hypotf(b->vx, b->vz); if (v > best) best = v; if (!secs && v > 0.9f * (float)water_boat_top_mu() * 0.001f) secs = k; float keel = b->y - 2.0f - over(b->x, b->z); if (k > 100 && keel > air) air = keel; }
    CHECK(best > 1.05f && best < 1.2f && secs > 60 && secs < 260 && b->x - x0 > 700.0f, "%.0f units a second (you run 42), there after %.1f s, %.0f out", best * 62.5f, (float)secs * 0.016f, b->x - x0);
    CHECK(fabsf(ME->x - b->x) < 1.0f && fabsf(ME->z - b->z) < 1.0f && ME->swims == 0 && air < 4.0f, "you are in it (%.1f off), and it leaves the water by %.1f at most", hypotf(ME->x - b->x, ME->z - b->z), air);
    /* right is right, and it comes round */
    float yaw = b->yaw, lean = 0; for (int k = 0; k < 60; k++) { tick(1, 1, 270, 0, 0, 0); lean = fabsf(b->roll) > fabsf(lean) ? b->roll : lean; } float turned = yaw - b->yaw; if (turned < -180) turned += 360; if (turned > 180) turned -= 360;
    CHECK(turned > 25.0f && turned < 90.0f, "the wheel to the right for a second turns it %.0f degrees to the right", turned); printf("   %.0f units a second after %.1f s; a second of right wheel: %.0f degrees, leaning %.0f\n", best * 62.5f, (float)secs * 0.016f, turned, lean);
    for (int k = 0; k < 500; k++) tick(0, 0, 270, 0, 0, 0); CHECK(hypotf(b->vx, b->vz) < 0.25f, "let go, it is down to %.2f in eight seconds", hypotf(b->vx, b->vz));
    for (int k = 0; k < 260; k++) tick(-1, 0, 270, 0, 0, 0); CHECK(hypotf(b->vx, b->vz) > 0.2f && hypotf(b->vx, b->vz) < 0.42f, "astern: %.2f", hypotf(b->vx, b->vz));
    /* out of it, over deep water: you swim; and in again from the water */
    for (int k = 0; k < 400; k++) tick(0, 0, 270, 0, 0, 0);
    buggy_try_exit(ME, b); for (int k = 0; k < 120; k++) tick(0, 0, 270, 0, 0, 0); CHECK(ME->swims == 2 && hypotf(ME->x - b->x, ME->z - b->z) < 12.0f, "out of it: %d, %.1f away", ME->swims, hypotf(ME->x - b->x, ME->z - b->z));
    CHECK(buggy_find_nearby(SCENE_CUSTOM_LEVEL, ME->x, ME->y, ME->z, 9.0f) == b && buggy_try_enter(ME, b), "and back in from the water");
    /* at the beach, flat out: it runs up on the sand and stays, and backs off again */
    float S = shore_x(); b->x = S + 230.0f; b->z = 60.0f; b->yaw = 90.0f; Q.afloat[b->id] = 0; b->vx = b->vz = 0; b->health = bigo_cars_hull(b); ME->x = b->x; ME->z = b->z;
    for (int k = 0; k < 700; k++) tick(1, 0, 90, 0, 0, 0);
    float stuck = b->x - S; CHECK(stuck > 24.0f && stuck < 80.0f && b->y - 2.0f < 2.5f && b->health > 0, "run ashore it stops %.0f from the promenade, %.1f high, hull %d", stuck, b->y - 2.0f, b->health);
    for (int k = 0; k < 500; k++) tick(-1, 0, 90, 0, 0, 0); CHECK(b->x - S > stuck + 25.0f, "and backs off: %.0f", b->x - S);
    /* into a pier's leg */
    b->x = p.x0 + 74.0f; b->z = p.z - (float)p.way * 40.0f; b->yaw = p.way > 0 ? 180.0f : 0.0f; Q.afloat[b->id] = 0; b->vx = b->vz = 0; b->health = bigo_cars_hull(b); for (int k = 0; k < 200; k++) tick(1, 0, b->yaw, 0, 0, 0);
    CHECK((b->z - p.z) * (float)p.way < 0.0f && fabsf(b->z - p.z) > 6.0f && fabsf(b->z - p.z) < 16.0f && ME->in_vehicle && b->health > bigo_cars_hull(b) / 2, "it does not go through a pier, nor to pieces: %.1f from its middle, hull %d", b->z - p.z, b->health);
    /* held against it, the wheel gets you off again: no need to know that there is a reverse */
    for (int e = -1; e <= 1; e += 2) {
        b->x = p.x0 + 96.0f; b->z = p.z - (float)p.way * 20.0f; b->yaw = 270.0f + (p.way > 0 ? -28.0f : 28.0f) + (e > 0 ? 0.0f : p.way > 0 ? -34.0f : 34.0f); Q.afloat[b->id] = 0; b->vx = b->vz = 0; b->health = bigo_cars_hull(b); for (int k = 0; k < 260; k++) tick(1, 0, b->yaw, 0, 0, 0);
        float held = fabsf(b->z - p.z); for (int k = 0; k < 300; k++) { float to = 270.0f + (p.way > 0 ? 40.0f : -40.0f) - b->yaw; tick(1, to > 6.0f ? -1.0f : to < -6.0f ? 1.0f : 0.0f, b->yaw, 0, 0, 0); } float off = fabsf(b->z - p.z); CHECK(off > held + 20.0f, "held against a pier (%.0f from its middle), wheel over, it gets %.0f away", held, off);
    }
}
static void a_boat_on_the_canal(void) {
    float P = (float)C.pitch; int H = 1 << 20; for (int i = -12; i <= 12; i++) if (bigo_highway(&C, i) && abs(i) < abs(H)) H = i;
    BigoSteps s; int j = 0; while (!bigo_canal_steps(&C, H, j, &s)) j++;
    begin((float)H * P + (float)s.side * 20.0f, s.top + 0.5f, s.z0 - 3.0f, 0); for (int k = 0; k < 200; k++) tick(0, 0, 0, 0, 0, 0);
    BuggyState *b = boat_near((float)H * P, s.z0 + 20.0f); CHECK(b != NULL, "no boat on the canal"); if (!b) return; b->boat = BIGO_BOAT_SKIFF; b->health = bigo_cars_hull(b); b->y = 1.5f; Q.afloat[b->id] = 0;
    float bend = 0; buggy_try_enter(ME, b); float z0 = b->z, worst = 0, high = -99; int way = b->yaw < 90.0f || b->yaw > 270.0f ? -1 : 1;
    for (int k = 0; k < 1100; k++) { BigoSteps q; bend = 0; for (int d = 0; d < 2; d++) if (bigo_canal_steps(&C, H, (int)floorf((b->z + (float)way * 90.0f * (float)d) / P), &q) && fabsf(b->z + (float)way * 45.0f - (q.z0 + q.z1) * 0.5f) < 90.0f) bend = (float)-q.side; float want = way < 0 ? 0.0f : 180.0f, off = want - b->yaw; if (off > 180) off -= 360; if (off < -180) off += 360; float side = b->x - (float)H * P - 5.5f * bend; tick(1, shankpit_clampf(-off * 0.05f + side * (way > 0 ? 0.05f : -0.05f), -1, 1), b->yaw, 0, 0, 0); if (k % 200 == 199) at(b->x, b->z); worst = fmaxf(worst, fabsf(b->x - (float)H * P)); high = fmaxf(high, b->y - 2.0f); }
    CHECK(fabsf(b->z - z0) > 900.0f && worst < 13.0f && high < 1.5f && b->health > 0, "along the canal: %.0f units under the bridges, %.1f from its middle at the most, %.1f high, hull %d", fabsf(b->z - z0), worst, high, b->health);
    /* into the wall at an angle, on purpose */
    for (int k = 0; k < 300; k++) { tick(1, k < 60 ? 1 : 0, b->yaw, 0, 0, 0); worst = fmaxf(worst, fabsf(b->x - (float)H * P)); high = fmaxf(high, b->y - 2.0f); }
    CHECK(worst < 14.0f && high < 1.5f, "into its wall: %.1f from the middle, %.1f high", worst, high);
}
static void the_rest(void) {
    printf("== the dead, and a car ==\n");
    float S = shore_x(), z = 60.0f; g_alone = 1;
    begin(S + 88.0f, -1.9f, z, 90.0f); for (int k = 0; k < 40; k++) tick(0, 0, 90, 0, 0, 0);
    int zed = witness_ai_spawn_zombie(&local_state, S + 20.0f, bigo_city_ground_y(&C, S + 20.0f, z) + 0.2f, z, t); g_keep = zed; PlayerState *zp = &local_state.players[zed]; float far_ = 0, deep = 0;
    witness_ai_set_target_bonus(300); for (int k = 0; k < 1500; k++) { tick(0, 0, 90, 0, 0, 0); far_ = fmaxf(far_, zp->x - S); deep = fmaxf(deep, -zp->y); }
    CHECK(zp->active && zp->state != STATE_DEAD && deep < (float)water_dead_cu() * 0.01f + 0.4f, "one of the dead that wants you wades in %.1f deep, %.0f from the promenade, and stands there (state %d)", deep, far_, zp->state);
    /* thrown in */
    zp->x = S + 240.0f; zp->y = 9.0f;      /* (from nearer in it may walk out along the bottom in time) */ zp->on_ground = 0; zp->vy = 0; int k = 0; unsigned from = 0; for (; k < 600 && zp->state != STATE_DEAD && zp->active; k++) { tick(0, 0, 90, 0, 0, 0); if (!from && Q.wet_ms[zed]) from = t; }
    CHECK(from && zp->state == STATE_DEAD && Q.drowned >= 1 && t - from >= (unsigned)water_drown_ms() - 40u && t - from < (unsigned)water_drown_ms() + 200u, "thrown in it drowns after %u ms", t - from);
    /* a car, off the end of the promenade */
    g_keep = -1; begin(S - 30.0f, 5.0f, z, 270.0f); int slot = bigo_cars_put(&R, &local_state, 0x77u, 0, 3, S - 30.0f, 4.0f, z, 270.0f); BuggyState *b = &local_state.buggies[slot]; for (int q = 0; q < 20; q++) tick(0, 0, 270, 0, 0, 0);
    buggy_try_enter(ME, b); int ticks = 0; while (ticks < 1500 && ME->in_vehicle) { tick(1, 0, 270, 0, 0, 0); ticks++; }
    CHECK(!ME->in_vehicle && Q.flooded == 1 && ME->health > 0, "driven into the sea it puts you out after %d ticks (%d flooded)", ticks, Q.flooded);
    for (int q = 0; q < 200; q++) tick(0, 0, 270, 0, 0, 0); CHECK(ME->swims == 2 && b->active && b->y - 2.0f < -2.0f, "you swim (%d), it lies there (%.1f)", ME->swims, b->y - 2.0f);
    for (int q = 0; q < 2200; q++) tick(0, 0, 270, 0, 0, 0); CHECK(!b->active, "and then it is gone");
}
/* a whole run about you while you are a long way out, and then at the water's edge: nobody walks into the sea, nothing goes wrong */
static void everybody(void) {
    printf("== the city's whole population, and you out there ==\n");
    float S = shore_x(); begin(S - 40.0f, 5.0f, 20.0f, 270.0f); R.start_ms = t - 150000u; int in = 0, seen = 0, deepest = 0; float P = (float)C.pitch;
    for (int k = 0; k < 7000; k++) {
        float x = k < 2500 ? S - 40.0f : k < 4500 ? S + 700.0f : S + 76.0f; if (k == 2500 || k == 4500) { ME->x = x; ME->y = -1.9f; ME->vx = ME->vy = ME->vz = 0; }
        if (k % 400 == 0 || k == 2500 || k == 4500) at(ME->x, ME->z);
        ME->health = 9000; ME->shield = 100; R.hero_hp_last = 9000; R.will_until_ms = t + 4000u; t += 16; local_update(0, 0, 90, 0, k % 60 < 6, WPN_AR, 0, 0, 0, 0, 0, 0, NULL, t); bigo_run_tick(&R, &local_state, &C, t);
        for (int q = 0; q < 9 && R.phase == BIGO_PHASE_OFFER; q++) bigo_run_choose(&R, 0, t);
        for (int i = 1; i < MAX_CLIENTS; i++) { const PlayerState *p = &local_state.players[i]; if (!p->active || p->state == STATE_DEAD || p->in_vehicle) continue; seen++; int w; if (p->y < -(float)water_dead_cu() * 0.01f - 0.5f && bigo_water_at(&C, p->x, p->z, &w) && !Q.wet_ms[i]) in++; if (-p->y > (float)deepest) deepest = (int)-p->y; }
    }
    CHECK(R.phase == BIGO_PHASE_PLAY, "the run is over (phase %d)", R.phase);
    CHECK(seen > 20000 && in < seen / 2000, "%d looks at somebody: %d at one who is on foot in deep water (deepest %d)", seen, in, deepest);
    int was = Q.splashes; bigo_sea_shot(S + 300.0f, 6.0f, 0, 0.8f, -0.6f, 0, 400.0f); bigo_sea_shot(S + 300.0f, 6.0f, 0, 0.8f, 0.6f, 0, 400.0f); bigo_sea_shot(S - 3.0f * P, 60.0f, 0, 0, -1, 0, 400.0f); CHECK(Q.splashes == was + 1, "three shots, one of them into the sea: %d splashes", Q.splashes - was);
}
static void map(void) {
    float S = shore_x(); BigoPier p; for (int d = 0; d <= 190; d += 6) printf("%4d units from the promenade: %6.2f\n", d, bigo_city_ground_y(&C, S + (float)d, 30.0f));
    for (int bz = -4; bz <= 4; bz++) if (bigo_pier(&C, bz, &p)) printf("block %d: a pier at z %.0f, x %.0f..%.0f, steps %d, light %d, hut %d\n", bz, p.z, p.x0, p.x1, p.way, p.light, p.hut);
}
int main(int argc, char **argv) {
    int say = argc > 1 && !strcmp(argv[1], "say");
    rally_rules_install();
    the_rules();
    printf("== the shore ==\n");
    the_shore((unsigned)story_city(), 0, 1); if (argc > 1 && !strcmp(argv[1], "map")) map();
    for (unsigned s = 1; s <= 14; s++) the_shore(s * 7919u, BIGO_KIND_PORT, s <= 2);
    for (unsigned s = 1; s <= 9; s++) { bigo_city_init_kind(&C, s * 7919u, BIGO_KIND_DRY | (int)(s % 9u)); CHECK(!C.coast && !C.canal && !bigo_water_at(&C, 5000, 0, NULL), "a dry city has water"); }
    printf("== the canals ==\n");
    int had = 0; for (int kind = 4; kind <= 8; kind++) for (unsigned s = 1, n = 0; s < 60 && n < 3; s++) if (the_canal(s * 7919u, kind, n == 0 || say)) { n++; had++; }
    CHECK(had >= 9, "%d cities with a canal", had);
    bigo_city_init_kind(&C, 7919u, BIGO_KIND_PORT | BIGO_KIND_NO_ISLES); you(); a_boat(); the_rest(); g_alone = 0; everybody(); g_alone = 1;
    for (unsigned s = 1; s < 60; s++) { bigo_city_init_kind(&C, s * 7919u, BIGO_KIND_MILLS); if (C.canal) break; }
    a_boat_on_the_canal();
    printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
