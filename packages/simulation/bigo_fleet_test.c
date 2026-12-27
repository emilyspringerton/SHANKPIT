/* bigo_fleet_test.c -- `make test-bigo-fleet`: what floats on BIG_O's water (bigo_fleet.c, bigo_sea.c, PARENA bigo_fleet_rules), headless.
 *
 * Founder 2026-12-26: "Add more vessels. Jet ski, schooner whatever u think oil tankers etc". Every one of them at its marks and driven, the schooner
 * round the wind, ships at anchor and under way, you on their decks from the gangway to the wheel, running into each other, a tanker's end, The Men's
 * boats: through the real local_update, in the real city. docs2/specs/BIGO_FLEET.md. */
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
#include "bigo_tape.h"
#include <math.h>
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
    bigo_sea_begin(&R, &C); phys_set_water_hook(bigo_sea_body); phys_set_boat_hook(bigo_sea_boat); phys_set_vessel_hooks(bigo_fleet_door, bigo_fleet_seat, bigo_fleet_step_out, bigo_fleet_hull); bigo_cars_solid(&R, &local_state); phys_set_solid_hooks(bigo_cars_solid_ray, bigo_cars_solid_push); witness_ai_set_solid_hook(bigo_cars_solid_ray);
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

int fleet_drive(int, int); int fleet_float(int, int); int fleet_size(int, int); char *fleet_name(int); int fleet_lane_gap_u(void); int fleet_lane_ships(void); int fleet_blasts(int); int fleet_near_u(void); int fleet_road_u(void); int fleet_lane_u(void); int fleet_patrol_hold_u(void);
#define FL R.sea.fleet
static float X0(void) { return (float)(C.coast * C.pitch); }
static float over(float x, float z) { return bigo_wave_y(0, x, z, Q.sec); }
static float turned(float from, float to) { float d = fmodf(from - to, 360.0f); return d > 180 ? d - 360 : d < -180 ? d + 360 : d; }      /* + = to the right */
/* one of a kind, just there, and nothing else afloat */
static BuggyState *put(int kind, float x, float z, float yaw) {
    for (int k = 0; k < MAX_BUGGIES; k++) { local_state.buggies[k].active = 0; R.cars.mine[k] = 0; } memset(&FL, 0, sizeof FL); FL.next_look_ms = t + 9000000u; Q.next_moor_ms = t + 9000000u; R.cars.next_park_ms = t + 9000000u; R.cars.next_foe_ms = t + 9000000u;
    int slot = bigo_cars_put(&R, &local_state, 0xE0000001u, 0, 3, x, 0, z, yaw); BuggyState *b = &local_state.buggies[slot]; b->rally = b->susp = 0; b->boat = kind; b->health = bigo_cars_hull(b); b->y = kind == 1 ? 1.5f : 2.0f; Q.afloat[slot] = 0; return b;
}
static BuggyState *more(int kind, float x, float z, float yaw) { static unsigned key = 0xE0000002u; int slot = bigo_cars_put(&R, &local_state, key++, 0, 4, x, 0, z, yaw); BuggyState *b = &local_state.buggies[slot]; b->rally = b->susp = 0; b->boat = kind; b->health = bigo_cars_hull(b); b->y = kind == 1 ? 1.5f : 2.0f; Q.afloat[slot] = 0; return b; }
static void board(BuggyState *b) { ME->in_vehicle = 0; float o[3]; bigo_fleet_door(b, o); ME->x = o[0]; ME->y = o[1]; ME->z = o[2]; CHECK(buggy_try_enter(ME, b), "no way into the %s", fleet_name(b->boat)); tick(0, 0, b->yaw, 0, 0, 0); }
static void local(const BuggyState *b, float l[3]) { FleetAt f; bigo_fleet_at(b, &f); bigo_fleet_local(&f, ME->x, ME->y, ME->z, l); }
static void stand(const BuggyState *b, float x, float y, float z) { FleetAt f; float o[3]; bigo_fleet_at(b, &f); bigo_fleet_spot(&f, x, y, z, o); ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE; ME->x = o[0]; ME->y = o[1]; ME->z = o[2]; ME->vx = ME->vy = ME->vz = 0; tick(0, 0, 0, 0, 0, 0); }
/* walk there, in the vessel's directions. Returns how far off you end */
static float walk(const BuggyState *b, float x, float z, int most) {
    float l[3]; for (int k = 0; k < most; k++) { local(b, l); float dx = x - l[0], dz = z - l[2]; if (dx * dx + dz * dz < 1.0f) break; float yaw = b->yaw - atan2f(dx, dz) * 57.29578f; tick(dx * dx + dz * dz > 25.0f ? 1.0f : 0.5f, 0, yaw, 0, 0, 0); }
    local(b, l); return hypotf(x - l[0], z - l[2]);
}

static void the_table(void) {
    printf("== what each is ==\n");
    for (int k = 1; k < BIGO_BOATS; k++) {
        const FleetKind *q = bigo_fleet_kind(k); int bad = 0; for (int i = 1; i < q->knots; i++) bad += q->kz[i] <= q->kz[i - 1]; for (int i = 0; i < q->parts; i++) { const FleetPart *p = &q->part[i]; bad += p->x1 <= p->x0 && p->what != 'h'; bad += p->z1 <= p->z0; bad += p->y1 <= p->y0 && p->what == 'b'; bad += fabsf(p->x0) > q->hw + 9.0f || fabsf(p->x1) > q->hw + 9.0f; }
        CHECK(q->kind == k && q->knots >= 4 && !bad && fabsf(q->kz[0] + q->hl) < 0.01f && fabsf(q->kz[q->knots - 1] - q->hl) < 0.01f && q->decked == bigo_boat_decked(k), "%s: %d knots, %d parts, %d of them wrong", fleet_name(k), q->knots, q->parts, bad);
        CHECK(fleet_name(k)[0] && q->parts < FLEET_PARTS, "its name; %d parts", q->parts);
    }
}
static void at_sea(void) {
    printf("== each of them, afloat and driven ==\n   vessel           rest  under  tilt |  units/s   90%% in | a second's wheel  lean | leaves the water by\n");
    for (int k = 1; k < BIGO_BOATS; k++) {
        const FleetKind *K = bigo_fleet_kind(k); g_alone = 1; float x = X0() + (K->big ? 290.0f : 300.0f), z = 20.0f; begin(x, 30.0f, z, 0); BuggyState *b = put(k, x, z, 0.0f); ME->x = x - 60; ME->z = z;
        float lo = 99, hi = -99, tilt = 0; for (int i = 0; i < 700; i++) { tick(0, 0, 0, 0, 0, 0); if (i < 200) continue; float w = b->y - 2.0f - (K->big ? 0 : over(b->x, b->z)); lo = fminf(lo, w); hi = fmaxf(hi, w); tilt = fmaxf(tilt, fmaxf(fabsf(b->pitch), fabsf(b->roll))); }
        float off = k == 1 ? -0.77f : 0.0f; CHECK(lo > off - 1.3f && hi < off + 1.3f && tilt < (K->decked ? 7.0f : 17.0f) && hypotf(b->x - x, b->z - z) < 2.5f, "%s lies %.2f to %.2f over its marks, tilts %.1f, moved %.1f", fleet_name(k), lo, hi, tilt, hypotf(b->x - x, b->z - z));
        board(b); float o[3]; bigo_fleet_seat(b, o); CHECK(k == 1 || hypotf(ME->x - o[0], ME->z - o[2]) < 0.6f, "%s: you are %.1f from its wheel", fleet_name(k), hypotf(ME->x - o[0], ME->z - o[2]));
        float top = (float)fleet_drive(k, 0) * 0.001f, best = 0, air = 0, tip = 0; int secs = 0; if (k == BIGO_BOAT_SCHOONER) b->yaw = bigo_wind(&C, Q.sec) + 100.0f, Q.afloat[b->id] = 0; float held = b->yaw; ME->x = b->x;
        for (int i = 0; i < (K->big ? 1700 : 700); i++) { float e = turned(b->yaw, held); (void)e; tick(1, 0, b->yaw, 0, 0, 0); if (!K->big && fabsf(b->x - x) + fabsf(b->z - z) > 500.0f) { b->x = x; b->z = z; Q.was_x[b->id] = x; Q.was_z[b->id] = z; Q.hull[b->id].pos[0] = x * 0.5f; Q.hull[b->id].pos[2] = z * 0.5f; } float v = hypotf(b->vx, b->vz); if (v > best) best = v; if (!secs && v > 0.9f * top) secs = i; float w = b->y - 2.0f - off - over(b->x, b->z); b->health = bigo_cars_hull(b); if (i > 90 && w > air) air = w; tip = fmaxf(tip, fmaxf(fabsf(b->pitch), fabsf(b->roll))); }
        float yaw = b->yaw, lean = 0; for (int i = 0; i < 62; i++) { tick(1, 1, b->yaw, 0, 0, 0); if (fabsf(b->roll) > fabsf(lean)) lean = b->roll; }
        float d = turned(yaw, b->yaw); printf("   %-15s %5.2f  %5.2f  %4.1f | %6.0f  %6.1f s  | %8.1f     %6.1f  | %.1f  (tips %.0f)\n", fleet_name(k), hi, lo, tilt, best * 62.5f, (float)secs * 0.016f, d, lean, K->big ? 0 : air, tip); CHECK(K->big || (air < (k == 2 ? 6.0f : 3.5f) && tip < 43.0f), "%s: it flies, %.1f high, tipped %.0f", fleet_name(k), air, tip);
        CHECK(best > top * 0.93f && best < top * 1.12f && secs > 0, "%s makes %.2f of %.2f", fleet_name(k), best, top); CHECK(d > 0.5f && d < 140.0f && ME->in_vehicle && b->health > 0, "%s: wheel to the right, it turns %.1f; hull %d", fleet_name(k), d, b->health);
        for (int i = 0; i < 300; i++) tick(0, 0, b->yaw, 0, 0, 0); float v0 = hypotf(b->vx, b->vz); CHECK(v0 < best * (K->big ? 0.85f : 0.55f), "%s: let go it still does %.2f of %.2f", fleet_name(k), v0, best);
    }
}
static void the_wind(void) {
    printf("== the schooner and the wind ==\n  "); float x = X0() + 300.0f; begin(x, 30, 0, 0); BuggyState *b = put(BIGO_BOAT_SCHOONER, x, 0, 0); board(b); float v[9], roll[9];
    for (int i = 0; i < 9; i++) {
        float off = (float)i * 22.5f * (i & 1 ? -1.0f : 1.0f), sum = 0, r = 0; int n = 0; Q.afloat[b->id] = 0; b->vx = b->vz = 0; b->pitch = b->roll = 0;
        for (int k = 0; k < 1500; k++) { float want = bigo_wind(&C, Q.sec) - off, e = turned(b->yaw, want); tick(1, shankpit_clampf(e * 0.05f, -1, 1), b->yaw, 0, 0, 0); b->health = bigo_cars_hull(b); if (fabsf(b->x - x) + fabsf(b->z) > 110.0f) { b->x = x; b->z = 0; Q.was_x[b->id] = x; Q.was_z[b->id] = 0; Q.hull[b->id].pos[0] = x * 0.5f; Q.hull[b->id].pos[2] = 0; } if (k > 1100) { sum += hypotf(b->vx, b->vz); r += b->roll; n++; } }
        v[i] = sum / (float)n * 62.5f; roll[i] = r / (float)n; printf(" %.0f off: %.0f (%+.0f)  ", off, v[i], roll[i]); if (getenv("SAY")) printf("[hull %d in %d occ %d phase %d x %.0f z %.0f thr %.2f flags %d boat %d act %d] ", b->health, ME->in_vehicle, b->occupant_player_id, R.phase, b->x - X0(), b->z, b->throttle, Q.hull[b->id].flags, b->boat, b->active);
    }
    printf("\n"); CHECK(v[0] < 34 && v[4] > 70 && v[8] > 50 && v[4] > v[2] && v[4] > v[8] && v[0] > 15, "in her teeth %.0f, abeam %.0f, behind %.0f", v[0], v[4], v[8]);
    CHECK(roll[4] > 4.0f && roll[3] < -4.0f && fabsf(roll[8]) < 5.0f, "with the wind from the left she lies over to the right: %.1f; from the right: %.1f", roll[4], roll[3]);
}
static void the_roads(void) {
    printf("== the roads ==\n"); int shut = 0, n = 0, kinds[BIGO_BOATS] = { 0 }, odd = 0; static const int city[2] = { 0, BIGO_KIND_PORT };
    for (int c = 0; c < 2; c++) for (unsigned s = 1; s <= 40; s++) {
        bigo_city_init_kind(&C, s * 7919u, city[c]); if (!C.coast) continue;
        for (int m = 0; m < 6; m++) { BigoShip q[40]; double sec = (double)(m * 613 + (int)s * 17); int k = bigo_ships(&C, sec, (float)(m * 900 - 2000), 1500.0f, q, 40); for (int i = 0; i < k; i++) { n++; kinds[q[i].kind]++; if (bigo_fleet_shut(&C, bigo_fleet_kind(q[i].kind), q[i].x, q[i].z, q[i].yaw)) shut++; for (int j = i + 1; j < k; j++) { FleetAt f = { 0 }; (void)f; if (q[i].x == q[j].x && fabsf(q[i].z - q[j].z) < bigo_fleet_kind(q[i].kind)->hl + bigo_fleet_kind(q[j].kind)->hl) odd++; } } }
        BigoShip a[40], b[40]; int na = bigo_ships(&C, 3599.999, 0, 900, a, 40), nb = bigo_ships(&C, 0.0, 0, 900, b, 40), same = 0; for (int i = 0; i < na; i++) for (int j = 0; j < nb; j++) same += a[i].key == b[j].key && fabsf(a[i].z - b[j].z) < 1.0f; if (same < na - 1) odd += 100;
    }
    CHECK(n > 1500 && !shut && !odd && kinds[8] && kinds[9] && kinds[6] && kinds[4], "%d ships looked at: %d where there is no water for them, %d in each other's way or jump at the hour", n, shut, odd); printf("   %d ships: %d tankers, %d container ships, %d schooners, %d trawlers, %d tugs\n", n, kinds[8], kinds[9], kinds[6], kinds[4], kinds[5]);
}
static BuggyState *ship(int sails) { for (int k = 0; k < MAX_BUGGIES; k++) { BuggyState *b = &local_state.buggies[k]; if (b->active && b->boat && bigo_ship_key(R.cars.home[k]) == 1 + sails) return b; } return NULL; }
static void aboard(void) {
    printf("== alongside a tanker, up the gangway, to the wheel ==\n"); BigoShip q[8]; float x = X0() + 200.0f; begin(x, 30, 370, 270); int n = bigo_ships(&C, 0, 370, 200, q, 8); (void)n;
    ME->y = 0; for (int k = 0; k < 40; k++) tick(0, 0, 270, 0, 0, 0); BuggyState *b = ship(0); CHECK(b && b->boat == BIGO_BOAT_TANKER, "off the first pier lies no tanker (%d)", b ? b->boat : 0); if (!b) return;
    const FleetKind *K = bigo_fleet_kind(b->boat); float l[3]; float bx = b->x, bz = b->z;
    /* beside it on a jet ski, F */
    FleetAt f; float o[3]; bigo_fleet_at(b, &f); float side = ME->x < b->x ? -1.0f : 1.0f; if (f.rx < 0) side = -side; bigo_fleet_spot(&f, side * (K->hw + 12.0f), 0, -30.0f, o); BuggyState *j = more(BIGO_BOAT_JETSKI, o[0], o[2], 0); board(j); for (int k = 0; k < 30; k++) tick(0, 0, 0, 0, 0, 0); buggy_try_exit(ME, j); for (int k = 0; k < 30; k++) tick(0, 0, 0, 0, 0, 0); local(b, l);
    CHECK(fabsf(fabsf(l[0]) - 31.0f) < 3.0f && fabsf(l[1] - 1.5f) < 0.3f && fabsf(l[2] + 30.0f) < 5.0f && ME->on_ground && !ME->swims, "F beside the gangway: you are at %.1f, %.1f, %.1f", l[0], l[1], l[2]);
    float s = l[0] < 0 ? -1.0f : 1.0f, e = 0; e = fmaxf(e, walk(b, s * 30.5f, -20.0f, 200)); e = fmaxf(e, walk(b, s * 30.5f, 3.0f, 300)); local(b, l); CHECK(e < 1.6f && fabsf(l[1] - K->deck) < 0.4f, "up the gangway: at %.1f, %.1f, %.1f", l[0], l[1], l[2]);
    e = walk(b, s * 24.0f, 3.0f, 200); local(b, l); CHECK(e < 1.6f && fabsf(l[1] - K->deck) < 0.2f, "on its deck: %.1f, %.1f, %.1f", l[0], l[1], l[2]);
    /* its rail holds you, its house stops you */
    walk(b, s * 24.0f, 40.0f, 300); for (int k = 0; k < 90; k++) tick(1, 0, b->yaw - s * 90.0f, 0, 0, 0); local(b, l); CHECK(fabsf(l[0]) < K->hw - 0.2f && fabsf(l[0]) > K->hw - 2.0f && fabsf(l[1] - K->deck) < 0.2f, "against the rail: %.1f of %.1f", l[0], K->hw);
    walk(b, s * 24.0f, -70.0f, 700); walk(b, s * 9.0f, -70.0f, 300); for (int k = 0; k < 120; k++) tick(1, 0, b->yaw + 180.0f, 0, 0, 0); local(b, l); CHECK(l[2] > -107.6f && l[2] < -104.0f && fabsf(l[1] - K->deck) < 0.2f, "into the house: %.1f, %.1f, %.1f", l[0], l[1], l[2]); walk(b, s * 24.0f, -80.0f, 500);
    static const float way[][3] = { { 23.5f, -100, 15 }, { 23.5f, -143, 15 }, { 15.0f, -147.5f, 15 }, { -14, -143, 15 }, { 10, -143, 23 }, { 10, -147, 23 }, { -14, -147, 31 }, { -14, -143, 31 }, { 10, -143, 39 }, { 10, -147, 39 }, { -14, -147, 47 }, { -14, -137, 47 }, { 0, -136, 47 }, { 0, -117, 47 } };
    for (int i = 0; i < 14; i++) { float wx = way[i][0]; if (i < 3 && s < 0) wx = i < 2 ? -23.5f : -15.0f; e = walk(b, wx, way[i][1], 900); local(b, l); CHECK(e < 1.7f && fabsf(l[1] - way[i][2]) < 0.7f, "to the wheel, leg %d (%.0f %.0f %.0f): you are at %.1f %.1f %.1f", i, wx, way[i][1], way[i][2], l[0], l[1], l[2]); if (e > 5) return; }
    float door[3]; bigo_fleet_door(b, door); CHECK(buggy_find_nearby(SCENE_CUSTOM_LEVEL, ME->x, ME->y, ME->z, 14.0f) == b, "at the wheel: F finds nothing"); CHECK(hypotf(b->x - bx, b->z - bz) < 0.01f, "at anchor it moved");
    CHECK(buggy_try_enter(ME, b), "the wheel"); for (int k = 0; k < 1500; k++) tick(1, 0, b->yaw, 0, 0, 0); float went = hypotf(b->x - bx, b->z - bz); CHECK(went > 300.0f && FL.mine[b->id], "out of the roads: %.0f", went); printf("   from the jet ski to the wheel, and %.0f units away in 24 s\n", went);
    /* let go of it: it goes on, and you stand on it */
    buggy_try_exit(ME, b); for (int k = 0; k < 10; k++) tick(0, 0, 0, 0, 0, 0); float l0[3]; local(b, l0); bx = b->x; bz = b->z; for (int k = 0; k < 500; k++) tick(0, 0, 0, 0, 0, 0); local(b, l); CHECK(hypotf(b->x - bx, b->z - bz) > 60.0f && hypotf(l[0] - l0[0], l[2] - l0[2]) < 0.6f && fabsf(l[1] - l0[1]) < 0.2f && ME->on_ground, "it went on %.0f with nobody at the wheel; you slid %.2f", hypotf(b->x - bx, b->z - bz), hypotf(l[0] - l0[0], l[2] - l0[2]));
}
/* the others with a deck: in by the gap in the rail, to the wheel */
static void decks(void) {
    printf("== the decks of the others ==\n"); float x = X0() + 300.0f;
    static const struct { int kind, n; float at[14][3]; } W[4] = {
        { BIGO_BOAT_TRAWLER, 2, { { 4.6f, -0.5f, 3.3f }, { 3.2f, 3.0f, 3.3f } } }, { BIGO_BOAT_TUG, 2, { { 5.5f, -6.0f, 2.9f }, { 0.5f, -4.4f, 2.9f } } }, { BIGO_BOAT_SCHOONER, 3, { { 4.8f, 0, 3.4f }, { 4.6f, -20.0f, 3.4f }, { 0.8f, -26.0f, 3.4f } } },
        { BIGO_BOAT_BOXSHIP, 14, { { 22.0f, 3, 14 }, { 22.0f, -84, 14 }, { 21.5f, -116, 14 }, { 15.0f, -120.5f, 14 }, { -14, -116, 14 }, { 10, -116, 22 }, { 10, -120, 22 }, { -14, -120, 30 }, { -14, -116, 30 }, { 10, -116, 38 }, { 10, -120, 38 }, { -14, -120, 46 }, { -14, -116, 46 }, { 10, -116, 54 } } } };
    for (int i = 0; i < 4; i++) for (int s = -1; s <= 1; s += 2) {
        begin(x, 30, 0, 0); BuggyState *b = put(W[i].kind, x, 0, 180.0f); const FleetKind *K = bigo_fleet_kind(b->boat); float l[3], g = (K->gate0 + K->gate1) * 0.5f; stand(b, (float)s * (bigo_fleet_beam(K, g) + 0.9f), K->deck + 0.6f, g); ME->vy = 0; float e = 0;
        if (K->big) stand(b, (float)s * 27.5f, K->deck + 0.3f, 3.0f);
        for (int k = 0; k < W[i].n; k++) { float wx = W[i].at[k][0]; if (k < 4) wx *= (float)s; if (K->big && s < 0 && k == 3) wx = -14.0f; e = walk(b, wx, W[i].at[k][1], 900); local(b, l); CHECK(e < 1.8f && fabsf(l[1] - W[i].at[k][2]) < 0.9f, "%s, side %d, leg %d: %.1f %.1f %.1f", fleet_name(b->boat), s, k, l[0], l[1], l[2]); }
        if (K->big) { walk(b, 10, -110, 300); walk(b, 0, -109, 300); walk(b, 0, -97, 300); }
        CHECK(buggy_find_nearby(SCENE_CUSTOM_LEVEL, ME->x, ME->y, ME->z, 14.0f) == b && buggy_try_enter(ME, b), "%s: F at the wheel", fleet_name(b->boat)); for (int k = 0; k < 400; k++) tick(1, 0, b->yaw, 0, 0, 0); CHECK(hypotf(b->vx, b->vz) > 0.1f, "it goes"); buggy_try_exit(ME, b); for (int k = 0; k < 60; k++) tick(0, 0, 0, 0, 0, 0); local(b, l); CHECK(ME->on_ground && !ME->swims && l[1] > K->deck - 0.4f, "%s: out of it you stand at %.1f %.1f %.1f", fleet_name(b->boat), l[0], l[1], l[2]);
    }
    /* from a pier on to the schooner that lies at it, and back; a jet ski beside the pier, F: on to the pier */
    BigoPier p; int bz = 0; while (!bigo_pier(&C, bz, &p)) bz++; begin(p.x1 - 22.0f, p.y + 0.3f, p.z, 90.0f); for (int k = 0; k < 120; k++) tick(0, 0, 0, 0, 0, 0); BuggyState *b = NULL; for (int k = 0; k < MAX_BUGGIES; k++) if (local_state.buggies[k].active && local_state.buggies[k].boat == BIGO_BOAT_SCHOONER) b = &local_state.buggies[k]; CHECK(b != NULL, "no schooner at the first pier"); if (!b) return;
    float l[3], dir = p.way > 0 ? 0.0f : 180.0f; for (int k = 0; k < 40; k++) tick(1, 0, dir, 0, 0, 0); local(b, l); CHECK(ME->on_ground && fabsf(l[0]) < 7.0f && fabsf(l[1] - 3.4f) < 0.5f, "off the pier on to her deck: %.1f %.1f %.1f", l[0], l[1], l[2]); for (int k = 0; k < 22; k++) { tick(1, 0, dir + 180.0f, 0, 0, 0); if (getenv("SAY") && k % 4 == 0) { local(b, l); printf("   %.1f %.2f %.1f ground %d pier %.1f y %.2f way %d\n", l[0], l[1], l[2], ME->on_ground, ME->z - p.z, ME->y, p.way); } } CHECK(fabsf(ME->z - p.z) < p.wide * 0.5f + 0.5f && fabsf(ME->y - p.y) < 0.3f, "and back on the pier: %.1f from its middle, %.1f high", ME->z - p.z, ME->y);
    for (int k = 0; k < MAX_BUGGIES; k++) if (local_state.buggies[k].active && local_state.buggies[k].boat == BIGO_BOAT_JETSKI) b = &local_state.buggies[k]; CHECK(b->boat == BIGO_BOAT_JETSKI, "no jet ski at the first pier"); board(b); for (int k = 0; k < 30; k++) tick(0, 0, 0, 0, 0, 0); buggy_try_exit(ME, b); for (int k = 0; k < 30; k++) tick(0, 0, 0, 0, 0, 0); CHECK(ME->on_ground && !ME->swims && fabsf(ME->y - p.y) < 0.2f, "F at the pier: you are at height %.1f", ME->y);
}
static void under_way(void) {
    printf("== one that passes ==\n"); BigoShip q[12]; float x = X0() + 300.0f; begin(x, 0, 0, 270); BuggyState *b = NULL;
    double sec = (double)((t + 16) % 3600000u) * 0.001; int n = bigo_ships(&C, sec, 0, 1400.0f, q, 12), w = -1; for (int i = 0; i < n; i++) if (q[i].sails && (w < 0 || bigo_fleet_kind(q[i].kind)->big)) w = i; CHECK(w >= 0, "nobody passes"); if (w < 0) return;
    float z0 = q[w].z; at(x, z0); ME->x = x; ME->z = z0; ME->y = 0; for (int k = 0; k < 40 && !(b = ship(1)); k++) tick(0, 0, 0, 0, 0, 0); CHECK(b != NULL, "it is not there when you are"); if (!b) return;
    n = bigo_ships(&C, Q.sec, b->z, 200.0f, q, 12); for (int i = 0; i < n; i++) if (q[i].key == R.cars.home[b->id]) CHECK(fabsf(q[i].z - b->z) < 1.0f && fabsf(q[i].x - b->x) < 0.1f, "it is %.1f from its picture", hypotf(q[i].x - b->x, q[i].z - b->z));
    const FleetKind *K = bigo_fleet_kind(b->boat); stand(b, K->big ? 24.0f : 4.8f, K->deck + 0.1f, K->big ? 30.0f : 0.0f); float l0[3], l[3], bz = b->z; for (int k = 0; k < 20; k++) tick(0, 0, 0, 0, 0, 0); local(b, l0);
    for (int k = 0; k < 900; k++) { if (k % 400 == 0) at(ME->x, ME->z); tick(0, 0, 0, 0, 0, 0); } local(b, l); CHECK(fabsf(b->z - bz) > 300.0f && hypotf(l[0] - l0[0], l[2] - l0[2]) < 0.5f && ME->on_ground && fabsf(l[1] - K->deck) < 0.5f, "%s: it went %.0f; on its deck you moved %.2f, %.2f up", fleet_name(b->boat), fabsf(b->z - bz), hypotf(l[0] - l0[0], l[2] - l0[2]), l[1] - l0[1]);
    printf("   a %s: %.0f units in 14 s, you on its deck\n", fleet_name(b->boat), fabsf(b->z - bz)); float hi = 0; for (int k = 0; k < 90; k++) { tick(0, 0, 0, 0, k < 3, 0); local(b, l); hi = fmaxf(hi, l[1]); } CHECK(hi > K->deck + 1.5f && hypotf(l[0] - l0[0], l[2] - l0[2]) < 1.5f && ME->on_ground, "a jump, %.1f high: you come down %.1f from where you were", hi - K->deck, hypotf(l[0] - l0[0], l[2] - l0[2]));
    /* its wheel */
    int was = FL.taken; float o[3]; bigo_fleet_door(b, o); ME->x = o[0]; ME->y = o[1]; ME->z = o[2]; tick(0, 0, 0, 0, 0, 0); CHECK(buggy_try_enter(ME, b), "its wheel"); for (int k = 0; k < 300; k++) tick(1, 1, b->yaw, 0, 0, 0); CHECK(FL.taken == was + 1 && !FL.way[b->id] && bigo_fleet_gone(&FL, R.cars.home[b->id]), "taken: it is off its lane");
    ME->in_vehicle = 0; b->occupant_player_id = -1; ME->z += 5000.0f; at(ME->x, ME->z); for (int k = 0; k < 40; k++) tick(0, 0, 0, 0, 0, 0); CHECK(!b->active || !bigo_ship_key(R.cars.home[b->id]) || fabsf(b->z - ME->z) < 600.0f, "and gone when you are far away");
}
static void bumps(void) {
    printf("== into each other ==\n"); float x = X0() + 300.0f; begin(x, 30, 0, 0); BuggyState *b = put(BIGO_BOAT_TANKER, x, 0, 0), *j = more(BIGO_BOAT_JETSKI, x - 110.0f, 30.0f, 270.0f); board(j); float least = 99; for (int k = 0; k < 260; k++) { tick(1, 0, 270, 0, 0, 0); FleetAt f; bigo_fleet_at(b, &f); least = fminf(least, bigo_fleet_off(bigo_fleet_kind(b->boat), &f, j->x, j->z, NULL)); }
    CHECK(least > 0.2f && least < 9.0f && j->health > 0 && ME->in_vehicle && fabsf(b->x - x) < 0.5f, "a jet ski flat out into a tanker: %.1f from its side, hull %d of %d, the tanker moved %.2f", least, j->health, bigo_cars_hull(j), fabsf(b->x - x));
    begin(x, 30, 0, 0); b = put(BIGO_BOAT_TANKER, x, 300.0f, 0); board(b); BuggyState *s = more(BIGO_BOAT_SKIFF, x + 6.0f, 110.0f, 90.0f); least = 99; for (int k = 0; k < 1500; k++) { tick(1, 0, 0, 0, 0, 0); if (!s->active || s->health <= 0) break; FleetAt f; bigo_fleet_at(b, &f); least = fminf(least, bigo_fleet_off(bigo_fleet_kind(b->boat), &f, s->x, s->z, NULL)); } CHECK(least > -2.5f && least < 6.0f, "a tanker over a skiff: %.1f", least);
    /* and ashore */
    begin(x, 30, 0, 0); b = put(BIGO_BOAT_TANKER, x, 0, 90.0f - 12.0f); b->yaw = 90.0f; board(b); for (int k = 0; k < 1500; k++) tick(1, 0, 90, 0, 0, 0); CHECK(!bigo_fleet_shut(&C, bigo_fleet_kind(b->boat), b->x, b->z, b->yaw) || hypotf(b->vx, b->vz) < 0.1f, "a tanker drives up the beach: x %.0f", b->x - X0());
    begin(x, 30, 0, 0); b = put(BIGO_BOAT_SCHOONER, x, 60, 90.0f); board(b); for (int k = 0; k < 1500; k++) tick(1, 0, 90, 0, 0, 0); CHECK(b->x - X0() > 100.0f && b->health > 0, "a schooner stops where it gets shallow: %.0f from the promenade, hull %d", b->x - X0(), b->health);
}
static void the_end(void) {
    printf("== the end of a tanker ==\n"); float x = X0() + 300.0f; begin(x, 30, 0, 0); BuggyState *b = put(BIGO_BOAT_TANKER, x, 0, 0); ME->x = x - 170.0f; ME->y = 0; ME->z = 0; for (int k = 0; k < 20; k++) tick(0, 0, 270, 0, 0, 0);
    int full = b->health; bigo_cars_shoot(&R, &local_state, b->id, 30); int bullet = full - b->health; full = b->health; bigo_cars_splash(&R, &local_state, b->x - 27.0f, 8.0f, 40.0f, 24.0f, 120); int rocket = full - b->health; CHECK(bullet > 0 && bullet < 5 && rocket > 90, "a bullet costs it %d, a rocket %d of %d", bullet, rocket, bigo_cars_hull(b));
    int rockets = 1; for (; b->health > 0 && rockets < 60; rockets++) bigo_cars_splash(&R, &local_state, b->x - 27.0f, 8.0f, 40.0f, 24.0f, 120); int most = 0, n = 0; for (int k = 0; k < 700; k++) { tick(0, 0, 270, 0, 0, 0); if (FL.blown[b->id] > most) most = FL.blown[b->id]; } CHECK(most == fleet_blasts(BIGO_BOAT_TANKER), "%d times it went up", most); CHECK(FL.sunk == 1, "sunk by you: %d", FL.sunk); (void)n;
    printf("   %d rockets; it goes up %d times\n", rockets, most); g_alone = 1; float sec = (float)(R.now_ms - R.cars.wreck_ms[b->id]) * 0.001f, r = bigo_fleet_slick(b->boat, sec); CHECK(r > 40.0f, "the oil, %.0f s on: %.0f", sec, r);
    /* in it, and under it */
    ME->x = b->x - 60.0f; ME->z = b->z; ME->y = -1.5f; int hurt = 0, deep = 0; for (int k = 0; k < 200; k++) { ME->x = b->x - 60; ME->z = b->z; int h = 0; g_alone = 1; tick(0, 0, 270, 0, 0, 0); h = 100 - ME->health + 100 - ME->shield; hurt += h; } for (int k = 0; k < 200; k++) { ME->x = b->x - 60; ME->z = b->z; ME->y = -12.0f; tick(0, 0, 270, 0, 0, 0); deep += 100 - ME->health + 100 - ME->shield; } CHECK(hurt > 20 && deep == 0, "burning oil: %d in it, %d under it", hurt, deep);
    for (int k = 0; k < 3400; k++) tick(0, 0, 270, 0, 0, 0); CHECK(bigo_fleet_slick(b->boat, (float)(R.now_ms - R.cars.wreck_ms[b->id]) * 0.001f) == 0, "it burns for ever"); CHECK(b->active && b->y < -5.0f && b->y > -20.0f, "it lies on the bottom, its house over the water: %.1f", b->y);
}
static void the_men(void) {
    printf("== The Men's boats ==\n"); float x = X0() + 330.0f; begin(x, 30, 0, 0); g_alone = 0; BuggyState *b = put(BIGO_BOAT_SPEEDBOAT, x, 0, 0); FL.next_look_ms = 0; board(b); R.cars.next_foe_ms = 0; R.men_level = 4; int most = 0, dry = 0, seen = 0, near_ = 0, shots = 0; float closest = 999;
    for (int k = 0; k < 5200; k++) {
        if (k % 300 == 0) at(ME->x, ME->z); for (int i = 1; i < MAX_CLIENTS; i++) if (local_state.players[i].active && bigo_run_target_kind(&local_state, i) != 4 && !local_state.players[i].in_vehicle) witness_ai_despawn_body(&local_state, i);
        ME->health = 9000; ME->shield = 100; R.hero_hp_last = 9000; R.will_until_ms = t + 4000u; b->health = bigo_cars_hull(b); R.start_ms = t - 400000u; ME->in_drive_fwd = k < 2600 ? 0.0f : 1.0f; ME->in_drive_steer = k < 2600 ? 0.0f : 0.35f; int was = R.men_shots; t += 16; local_update(ME->in_drive_fwd, ME->in_drive_steer, b->yaw, 0, 0, WPN_KNIFE, 0, 0, 0, 0, 0, 0, NULL, t); bigo_run_tick(&R, &local_state, &C, t); shots += R.men_shots - was; for (int q = 0; q < 9 && R.phase == BIGO_PHASE_OFFER; q++) bigo_run_choose(&R, 0, t);
        int n = 0; for (int i = 0; i < MAX_BUGGIES; i++) if (R.cars.foe[i] && local_state.buggies[i].active) { const BuggyState *q = &local_state.buggies[i]; n++; seen++; dry += q->boat != BIGO_BOAT_PATROL || bigo_city_ground_y(&C, q->x, q->z) > -1.5f; float d = hypotf(q->x - b->x, q->z - b->z); if (d < closest) closest = d; near_ += d < 90.0f; } if (n > most) most = n;
    }
    CHECK(most >= 1 && !dry && near_ > 300 && shots > 0, "%d at once, %d looks, %d on dry land or in a car, near you %d times (%.0f at the nearest), %d shots", most, seen, dry, near_, closest, shots); printf("   %d at once, %.0f from you at the nearest, %d shots in 83 s\n", most, closest, shots); g_alone = 1;
}
/* the camera: never inside a ship that lies behind you, never under the deck you stand on, and your own does not count */
static void the_eye(void) {
    printf("== where a camera may stand ==\n"); float x = X0() + 330.0f; begin(x, 30, 0, 0); BuggyState *b = put(BIGO_BOAT_TANKER, x, 0, 180.0f), *j; const FleetKind *K = bigo_fleet_kind(b->boat); const float side = bigo_fleet_beam(K, 0);
    for (int s = -1; s <= 1; s += 2) {
        const float o[3] = { x + (float)s * (side + 6.0f), 3.2f, 0 }, in[3] = { -(float)s * 24.0f, 6.0f, 0 }, off[3] = { (float)s * 24.0f, 6.0f, 0 }; float t = 1.0f, u = 1.0f;
        CHECK(bigo_fleet_view_ray(o, in, &t) && fabsf(t * 24.0f - 6.0f) < 1.5f, "side %d: her side stops it, %.1f on", s, t * 24.0f); CHECK(!bigo_fleet_view_ray(o, off, &u) && u == 1.0f, "nothing on the other side");
    }
    stand(b, 6.0f, K->deck + 0.3f, 3.0f); for (int k = 0; k < 40; k++) tick(0, 0, 0, 0, 0, 0); { const float o[3] = { ME->x, ME->y + 1.0f, ME->z }, d[3] = { 0, -9.0f, 9.0f }; float t = 1.0f; CHECK(bigo_fleet_view_ray(o, d, &t) && t < 0.35f, "the deck stops it (%.2f)", t); }
    ME->x = b->x; j = b; float o[3]; bigo_fleet_door(b, o); ME->x = o[0]; ME->y = o[1]; ME->z = o[2]; CHECK(buggy_try_enter(ME, j), "at her wheel"); { const float e[3] = { b->x, b->y + 3.2f, b->z }, d[3] = { 0, 60.0f, -140.0f }; float t = 1.0f; CHECK(!bigo_fleet_view_ray(e, d, &t) && t == 1.0f, "your own does not count"); }
}
/* a run on tape: which vessel it was, where, and which ship of the roads */
static void a_tape(void) {
    printf("== and on tape ==\n"); static ServerState V; static BigoRun U; static BigoCity G; static BigoTapeHands H, K; static struct { int boat; unsigned home; float x, z; } was[60][MAX_BUGGIES]; float x = X0() + 330.0f; BigoShip q[12]; begin(x, 0, 0, 270); int n = bigo_ships(&C, (double)((t + 16) % 3600000u) * 0.001, 0, 1400.0f, q, 12), w = -1; for (int i = 0; i < n; i++) if (q[i].sails) w = i; if (w < 0) return;
    float z0 = q[w].z; at(x, z0); ME->x = x; ME->z = z0; ME->y = 0; for (int k = 0; k < 40 && !ship(1); k++) tick(0, 0, 0, 0, 0, 0); BuggyState *b = ship(1), *j = more(BIGO_BOAT_JETSKI, X0() + 215.0f, z0, 0); CHECK(b != NULL, "no ship"); if (!b) return; board(j); int kind = b->boat;
    CHECK(bigo_tape_start("bin/tape_test", C.seed, C.kind, "test", t), "a tape opens"); bigo_tape_built(x, z0, 0); unsigned t0 = t;
    for (int k = 0; k < 2100; k++) { bigo_tape_tick(t + 16); tick(1, k % 300 < 60 ? 0.6f : 0, j->yaw, 0, 0, 0); R.start_ms = t0; bigo_tape_world(&local_state, &R, &C, &H); int s = (int)(t - t0); if (s % 1000 < 16 && s / 1000 < 60) for (int i = 0; i < MAX_BUGGIES; i++) { const BuggyState *q = &local_state.buggies[i]; was[s / 1000][i].boat = q->active ? q->boat : 0; was[s / 1000][i].home = R.cars.home[i]; was[s / 1000][i].x = q->x; was[s / 1000][i].z = q->z; } }
    char path[200]; const char *f = bigo_tape_stop(&R, BIGO_TAPE_LEFT); CHECK(f != NULL, "it is kept"); if (!f) return; snprintf(path, sizeof path, "%s", f); static BigoTapeStage none; unsigned seed = 0; CHECK(bigo_tape_open(path, &seed) && seed == C.seed, "it opens"); bigo_city_init_kind(&G, seed, bigo_tape_kind()); int bad = 0, seen = 0; float off = 0;
    for (int at_ms = 0; at_ms < 33000; at_ms += 16) { if (!bigo_tape_play(at_ms, 9000000u + (unsigned)at_ms, &V, &U, &G, &K, &none)) break; int s = at_ms / 1000; if (at_ms % 1000 >= 16 || !s) continue; for (int i = 0; i < MAX_BUGGIES; i++) { const BuggyState *q = &V.buggies[i]; if (!was[s][i].boat) continue; seen++; if (!q->active || q->boat != was[s][i].boat || U.cars.home[i] != was[s][i].home) { bad++; continue; } off = fmaxf(off, hypotf(q->x - was[s][i].x, q->z - was[s][i].z)); } }
    bigo_tape_close(); remove(path); CHECK(seen >= 60 && bad < 3 && off < 4.0f, "played back: %d looks, %d at the wrong vessel, %.1f off at the most", seen, bad, off); printf("   a jet ski and a %s come back within %.1f units\n", fleet_name(kind), off);
}
int main(int argc, char **argv) {
    rally_rules_install(); const char *only = argc > 1 ? argv[1] : "";
    #define DO(N) do { if (!*only || !strcmp(only, #N)) N(); } while (0)
    DO(the_table); DO(the_roads);
    bigo_city_init_kind(&C, 7919u, BIGO_KIND_PORT | BIGO_KIND_NO_ISLES); DO(at_sea); DO(the_wind); DO(aboard); DO(decks); DO(under_way); DO(bumps); DO(the_end); DO(the_men); DO(the_eye); DO(a_tape);
    printf("%d checks, %d failures\n", g_checks, g_fail); return g_fail != 0;
}
