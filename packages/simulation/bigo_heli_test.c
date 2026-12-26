/* bigo_heli_test.c -- `make test-bigo-heli`: The Men's helicopter (bigo_heli.c, PARENA bigo_heli_rules) in the real cities, headless.
 *   - when it comes, what it takes, what it pays;
 *   - it flies: never through a wall, never into the ground, in every kind of city, and finds places from where it sees you;
 *   - its gun is a ring that walks after you: standing it gets you, walking on it does not;
 *   - each missile has its ring before it leaves, lands in it, and can be walked out of;
 *   - a rifle, a rocket, a bow bring it down; it falls, and that is an explosion;
 *   - STORY: it finds you with its light, and goes home when nobody wants you any more. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "cover.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_isles.h"
#include "../world/bigo_water.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int heli_from(void); int heli_first_ms(int); int heli_gap_ms(int, int); int heli_hp(int, int, int); int heli_hit_cap(void); int heli_missiles(int); int heli_missile_ms(int); int heli_missile_u(void); int heli_missile_damage(int); int heli_gun_chase(int);
int heli_gun_ms(int); int heli_gun_wind_ms(int); int heli_gun_gap_ms(void); int heli_gun_damage(void); int heli_speed(int); int heli_fall_ms(void); int heli_wreck_ms(void); int heli_choose(int, int); int heli_missile_lead(int); int heli_missile_wide_u(int); int heli_high_u(int);

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d ", "bigo_heli_test.c", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static CustomLevelData L; static BigoRun R; static BigoCity C; static unsigned t = 1000;
#define ME (&local_state.players[0])
#define G (R.heli)
static void hurt_hook(ServerState *s, int slot, int amount, unsigned now) { (void)now; s->players[slot].health -= amount; if (s->players[slot].health <= 0) { s->players[slot].health = 0; s->players[slot].state = STATE_DEAD; } }
static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_stand_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { return bigo_city_route(&C, fx, fy, fz, tx, ME->y, tz, wx, wz); }
static void load(void) {
    static float f[12][LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < L.count; i++) {
        const LevelBox *b = &L.boxes[i]; const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z };
        for (int k = 0; k < 12; k++) f[k][i] = v[k];
        mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp;
    }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares);
    phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    for (int i = 0; i < L.material_count; i++) g_custom_level_material_friction[i] = L.materials[i].friction;
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static float walls[24][6]; static int wall_n;
static void flat(void) {      /* a yard with whatever walls[] says in it */
    static float a[6][32], c[32]; static int m[32]; int n = 0; a[0][0] = 0; a[1][0] = -5; a[2][0] = 0; a[3][0] = 1600; a[4][0] = 10; a[5][0] = 1600; c[0] = 1; n = 1;
    for (int i = 0; i < wall_n; i++, n++) { for (int k = 0; k < 6; k++) a[k][n] = walls[i][k]; c[n] = 1; }
    memset(&C, 0, sizeof C); phys_set_custom_level(a[0], a[1], a[2], a[3], a[4], a[5], c, c, c, m, n, 1, 40); { static float o[3][32]; static unsigned char rp[32]; phys_set_custom_level_orient(o[0], o[1], o[2], rp, n); phys_set_custom_level_terrain(NULL, 0, 0, 0, 0, 0); } phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void wall(float x, float y, float z, float w, float h, float d) { const float v[6] = { x, y, z, w, h, d }; memcpy(walls[wall_n++], v, sizeof v); }
/* kind -1: the yard */
static float g_fwd, g_str, g_yaw, g_pitch; static int g_reload, g_shoot, g_weapon = WPN_AR, g_take, g_ability;
static void fresh(int kind, unsigned seed, int level) {
    g_fwd = g_str = g_yaw = g_pitch = 0; g_shoot = g_reload = g_ability = 0;
    t += 200000u; srand(seed);
    local_init_match(1, MODE_ZOMBIES);
    if (kind >= 0) { bigo_city_init_kind(&C, seed, kind); bigo_city_build_at(&C, &L, 0, 0); load(); } else flat();
    g_level_no_auto_traffic = 1; for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE; local_state.story_phase = STORY_PHASE_PLAYING;
    phys_respawn(ME, t); memset(&ME->cover, 0, sizeof ME->cover);
    witness_ai_reset(seed, t); witness_ai_set_map_hook(map_cb); if (kind >= 0) { witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb); } else { witness_ai_set_floor_hook(NULL); witness_ai_set_route_hook(NULL); }
    witness_ai_set_hide(cover_for_men()); bigo_squad_feel(phys_solid_ray); bigo_heli_feel(phys_solid_ray); phys_set_cover_hook(cover_tick);
    bigo_run_start(&R, seed, t, 0, hurt_hook); bigo_run_choose(&R, 0, t); memset(R.have, 0, sizeof R.have); memset(R.part, 0, sizeof R.part); R.blades = -1;
    bigo_hounds_keep_in(1); for (int k = 0; k < BIGO_RIVALS_MAX; k++) R.rivals[k].next_ms = 0xFFFFFFFFu;
    ME->x = ME->z = 0; ME->y = 1; ME->vx = ME->vy = ME->vz = 0; ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE; ME->active = 1;
    if (kind >= 0) { float y; while (!bigo_city_street_y(&C, ME->x, ME->z, &y) && ME->x < 400) ME->x += 4.0f; ME->y = bigo_city_ground_y(&C, ME->x, ME->z) + 0.3f; }
    (void)level;
}
static int body_ray(const PlayerState *p, float ox, float oy, float oz, float dx, float dy, float dz, float *dist) { return (int)(p - local_state.players) == G.slot ? bigo_heli_ray(&G, ox, oy, oz, dx, dy, dz, 400.0f, dist) : 0; }
static float g_wish_x, g_wish_z; static int g_blind; static float g_lx, g_lz; static int g_hunt = 1, g_level = 4;
/* a tick: you go (wx, wz) a second over the ground as it is, and there is nobody but it */
static void tick(void) {
    t += 16; R.now_ms = R.last_tick_ms = t; float dt = 0.016f; ME->state = STATE_ALIVE;
    if (g_wish_x != 0 || g_wish_z != 0) { float x = ME->x + g_wish_x * dt, z = ME->z + g_wish_z * dt, y; if (!C.built || bigo_city_stand_y(&C, x, z, &y)) { ME->x = x; ME->z = z; if (C.built) ME->y = y; } }
    ME->vx = g_wish_x * dt; ME->vz = g_wish_z * dt;
    if (C.built && bigo_city_needs_refresh(&C, ME->x, ME->z)) { bigo_city_build_at(&C, &L, ME->x, ME->z); load(); }
    bigo_heli_tick(&R, &local_state, C.built ? &C : NULL, g_hunt, g_level, g_blind, g_lx, g_lz, t, dt);
}
static void whole(void) { ME->health = 100; ME->shield = 100; }
static int until_ms(unsigned at) { return (int)(at - t); }
static int bring(float x, float y, float z) { int ok = bigo_heli_debug(&R, &local_state, C.built ? &C : NULL, x, y, z, g_level, t); return ok; }
static int inside(float x, float y, float z) { for (int i = 1; i < map_count; i++) { Box b = map_geo[i]; if (phys_box_orient(i)) continue; if (fabsf(x - b.x) < b.w * 0.5f && fabsf(z - b.z) < b.d * 0.5f && fabsf(y - b.y) < b.h * 0.5f) return i; } return 0; }

int main(int argc, char **argv) {
    int say = argc > 1 && !strcmp(argv[1], "say"); g_phys_body_ray_hook = body_ray;
    if (say) {
        int kind = argc > 2 ? atoi(argv[2]) : 0, was = -1, wact = -1, how = argc > 3 ? atoi(argv[3]) : 0; g_level = argc > 4 ? atoi(argv[4]) : 4; fresh(kind, 7u + (unsigned)kind, 4); bring(ME->x + 300, ME->y + 150, ME->z + 120); int hp = 200, sees = 0, n = 0;
        for (int i = 0; i < 62 * 50; i++) {
            whole(); float a = (float)i * 0.004f; g_wish_x = how == 1 ? 42 * (((i / 200) & 1) ? 1 : -1) : how == 2 ? 42 * sinf(a) : 0; g_wish_z = how == 2 ? 42 * cosf(a) : 0; tick(); int now_hp = ME->health + ME->shield; if (G.state == HELI_FIGHTS) { n++; sees += G.sees; }
            if (G.state != was || G.act != wact || now_hp < 200 || i % 124 == 0) printf("%5.1f state %d act %d at %.0f %.0f %.0f (over you %.0f, %.0f off) v %.0f yaw %.0f pitch %.0f bank %.0f sees %d blocked %d hit %d\n", i * 0.016, G.state, G.act, G.x, G.y, G.z, G.y - ME->y, hypotf(G.x - ME->x, G.z - ME->z), hypotf(G.vx, G.vz), G.yaw, G.pitch, G.bank, G.sees, G.blocked, 200 - now_hp); was = G.state; wact = G.act; hp = now_hp;
        }
        printf("sees you %d%% of the time; %d rounds, %d missiles, %d hits\n", sees * 100 / (n ? n : 1), G.rounds, G.launched, G.hits); (void)hp; return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "yard")) { fresh(-1, 60, 4); printf("bring %d\n", bring(60, 40, -20)); G.state = HELI_FIGHTS; for (int i = 0; i < 200; i++) { whole(); tick(); if (i % 20 == 0) printf("%d: state %d act %d at %.0f %.0f %.0f sees %d v %.0f slot %d hp %d me %.0f %.0f %.0f\n", i, G.state, G.act, G.x, G.y, G.z, G.sees, hypotf(G.vx, G.vz), G.slot, G.hp, ME->x, ME->y, ME->z); } return 0; }
    if (argc > 1 && !strcmp(argv[1], "walls")) { for (int kind = 0; kind < BIGO_KINDS; kind++) { fresh(kind, 40u + (unsigned)kind * 3u, 4); bring(ME->x + 260, ME->y + 150, ME->z - 180); int last = 0; for (int i = 0; i < 62 * 45; i++) { whole(); float a = (float)(i / 260) * 1.5708f; g_wish_x = 42.0f * sinf(a); g_wish_z = 42.0f * cosf(a); tick(); int b = inside(G.x, G.y, G.z); if (b && b != last) printf("kind %d tick %d: in box %d: %.0f %.0f %.0f size %.1f %.1f %.1f, it is at %.0f %.0f %.0f going %.0f %.0f %.0f blocked %d\n", kind, i, b, map_geo[b].x, map_geo[b].y, map_geo[b].z, map_geo[b].w, map_geo[b].h, map_geo[b].d, G.x, G.y, G.z, G.vx, G.vy, G.vz, G.blocked); last = b; } } return 0; }
    if (argc > 1 && !strcmp(argv[1], "under")) { say = 1; goto under_it; }
    printf("== when ==\n");
    CHECK(heli_from() == 4 && heli_gap_ms(1, 5) < heli_gap_ms(1, 4) && heli_hp(1, 5, 0) > heli_hp(1, 4, 0) && heli_hp(0, 4, 600) > heli_hp(0, 4, 300) && heli_missiles(5) > heli_missiles(4), "from four wrenches; five is worse");
    for (int n = 0; n < 9; n++) CHECK(heli_choose(n, 0) != heli_choose(n + 1, 0) && heli_choose(0, 1) == HELI_MISSILES && heli_choose(0, 0) == HELI_GUN, "the gun, the missiles, the gun; to a car missiles first");
    CHECK(heli_gun_chase(5) < 42 && heli_gun_chase(4) < heli_gun_chase(5), "its fire walks slower than you do");
    {
        fresh(-1, 5, 4); R.story.on = 1; g_level = 3; for (int i = 0; i < 1500; i++) { whole(); tick(); } CHECK(G.state == HELI_NONE && G.came == 0, "not at three");
        g_level = 4; int at = -1; for (int i = 0; i < 1500 && at < 0; i++) { whole(); tick(); if (G.state) at = i; } CHECK(at > 0 && abs(at * 16 - heli_first_ms(1)) < 200, "at four, after %.1f s", at * 0.016); CHECK(!strcmp(R.toast, "THEY HAVE A HELICOPTER") && witness_ai_role_for_player(G.slot) == WITNESS_AI_ROLE_HELI && bigo_run_target_kind(&local_state, G.slot) == 9, "it says so, and is a body");
        int there = -1; for (int i = 0; i < 1500 && there < 0; i++) { whole(); tick(); if (G.state == HELI_FIGHTS) there = i; } CHECK(there > 150 && there < 700, "it is over you %.1f s later", there * 0.016);
        g_hunt = 0; g_level = 0; int left = -1; for (int i = 0; i < 2500 && left < 0; i++) { whole(); tick(); if (!G.state) left = i; } CHECK(left > 200, "nobody wants you any more: it goes home (%.1f s)", left * 0.016); CHECK(G.slot == 0, "its place is free"); g_hunt = 1; g_level = 4;
    }
    printf("== it flies ==\n");
    for (int kind = 0; kind < BIGO_KINDS; kind++) for (int how = 0; how < 2; how++) {
        g_level = 4 + (kind & 1); fresh(kind, 40u + (unsigned)kind * 3u, 4); CHECK(bring(ME->x + 260, ME->y + 235, ME->z - 180), "there"); int in = 0, under = 0, n = 0, sees = 0, low = 0, fast = 0, hurt = 0, bad = 0, over = 0; float px = G.x, py = G.y, pz = G.z, top = 0; double high = 0;
        for (int i = 0; i < 62 * 45; i++) {
            whole(); float a = (float)(i / 260) * 1.5708f; g_wish_x = how ? 42.0f * sinf(a) : 0; g_wish_z = how ? 42.0f * cosf(a) : 0; tick(); hurt += 200 - ME->health - ME->shield;
            if (!isfinite(G.x) || !isfinite(G.y) || !isfinite(G.yaw) || !isfinite(G.pitch)) { bad++; break; }
            float v = hypotf(G.x - px, G.z - pz) / 0.016f; if (v > (float)heli_speed(0) * 1.15f) fast++; px = G.x; py = G.y; pz = G.z; (void)py;
            if (G.state != HELI_FIGHTS) continue;
            n++; sees += G.sees; high += G.y - ME->y; over += hypotf(G.x - ME->x, G.z - ME->z) < 110.0f; if (G.y - ME->y > top) top = G.y - ME->y;
            if (inside(G.x, G.y, G.z) || inside(G.x, G.y - 2.0f, G.z)) in++; if (G.y < bigo_city_ground_y(&C, G.x, G.z) + 4.0f) under++; if (G.y - bigo_city_ground_y(&C, G.x, G.z) < 12.0f) low++;
        }
        printf("  %-14s %s: over you %3d%% of the time, sees you %3d%%, %3.0f up; %3d rounds, %2d missiles, %4.1f hp a second\n", bigo_city_kind_label(C.kind), how ? "walking " : "standing", over * 100 / (n ? n : 1), sees * 100 / (n ? n : 1), high / (n ? n : 1), G.rounds, G.launched, (double)hurt / 45.0); if (in) printf("      in a wall %d\n", in);
        CHECK(!bad && !fast, "%d: a broken number, %d: it jumped", bad, fast); CHECK(in * 50 <= n && !under, "kind %d: in a wall %d of %d ticks, in the ground %d", kind, in, n, under); CHECK(n > 62 * 25 && over * 10 > n * 6, "kind %d: it stays with you (%d of %d)", kind, over, n); CHECK(sees * 100 > n * (how ? 45 : 55), "kind %d: and finds places to see you from (%d of %d)", kind, sees, n); (void)low;
        g_wish_x = g_wish_z = 0;
    }
    printf("== the gun's ring ==\n");
    for (int how = 0; how < 4; how++) {      /* 0 stands there; 1 walks on; 2 walks towards the ring and through it; 3 is behind a wall */
        int rounds = 0, hurt = 0, out_of_ring = 0, bursts = 0; for (int q = 0; q < 6; q++) {
            wall_n = 0; if (how == 3) { wall(0, 20, 6, 14, 40, 2); wall(0, 20, -6, 14, 40, 2); wall(6, 20, 0, 2, 40, 14); wall(-6, 20, 0, 2, 40, 14); wall(0, 41, 0, 14, 2, 14); } fresh(-1, 60u + (unsigned)q, 4); g_level = 4; bring(how == 3 ? 0 : 60, 40, how == 3 ? 70 : (float)(q * 9 - 20)); G.state = HELI_FIGHTS; G.rest_ms = 0; int r0 = 0;
            for (int i = 0; i < 700; i++) { whole(); g_wish_x = how == 1 ? -42 : how == 2 ? 42 : 0; g_wish_z = 0; int act = G.act; tick(); if (G.act == HELI_MISSILES) { G.act = HELI_FLIES; G.rest_ms = t; G.acts = 0; } if (act != HELI_GUN && G.act == HELI_GUN) bursts++; int lost = 200 - ME->health - ME->shield; hurt += lost; rounds += G.rounds - r0; r0 = G.rounds; if (lost && hypotf(G.aim_x - ME->x, G.aim_z - ME->z) > 7.6f) out_of_ring++; if (how && fabsf(ME->x) > 130) ME->x = 0; }
        }
        printf("  %s: %d bursts, %d rounds, %d hurt\n", how == 0 ? "standing" : how == 1 ? "walking on" : how == 2 ? "through it" : "behind a wall", bursts, rounds, hurt); CHECK(!out_of_ring, "nobody is hit who is not in the ring (%d)", out_of_ring);
        if (how == 0) CHECK(bursts > 5 && hurt > rounds * 2, "who stands there gets it (%d of %d rounds)", hurt / 4, rounds); if (how == 1) CHECK(hurt * 5 < rounds * 4, "who walks on does not (%d of %d)", hurt / 4, rounds); if (how == 3) CHECK(hurt < 60, "nor who is behind a wall (%d)", hurt); g_wish_x = 0;
    }
    printf("== the missiles ==\n");
    for (int how = 0; how < 3; how++) {      /* 0 stands there; 1 walks on; 2 leaves every ring he is in */
        int launched = 0, hurt = 0, late = 0, far_ = 0, blew = 0; for (int q = 0; q < 6; q++) {
            wall_n = 0; fresh(-1, 90u + (unsigned)q, 5); g_level = 5; bring(-55, 44, (float)(q * 8)); G.state = HELI_FIGHTS; G.rest_ms = 0; G.acts = 1; int on[HELI_BOLTS] = { 0 }; unsigned t1[HELI_BOLTS] = { 0 }; float zx = 1, zz = 0;
            for (int i = 0; i < 900; i++) {
                whole(); g_wish_x = g_wish_z = 0; if (how == 1) g_wish_z = 42;
                if (how == 2) for (int k = 0; k < HELI_BOLTS; k++) { const HeliBolt *b = &G.bolt[k]; float dx = ME->x - b->to_x, dz = ME->z - b->to_z, d = hypotf(dx, dz); if (b->on && d < (float)heli_missile_u() + 2.0f) { if (d > 0.5f) { zx = dx / d; zz = dz / d; } g_wish_x = zx * 42; g_wish_z = zz * 42; } }
                tick(); if (G.act == HELI_GUN) { G.act = HELI_FLIES; G.rest_ms = t; G.acts = 1; }
                for (int k = 0; k < HELI_BOLTS; k++) { const HeliBolt *b = &G.bolt[k]; if (b->on && !on[k]) { on[k] = 1; launched++; t1[k] = b->t1; if (until_ms(b->t1) < 1200) late++; if (hypotf(b->to_x - ME->x, b->to_z - ME->z) > 95.0f) far_++; } else if (!b->on && on[k]) { on[k] = 0; blew++; if (abs(until_ms(t1[k])) > 40) late++; if (hypotf(b->x - b->to_x, b->z - b->to_z) > 0.6f) far_++; } }
                hurt += 200 - ME->health - ME->shield; if (fabsf(ME->z) > 300) ME->z = 0;
            }
        }
        printf("  %s: %d missiles, %d hurt\n", how == 0 ? "standing" : how == 1 ? "walking on" : "leaving the rings", launched, hurt); CHECK(launched > 20 && blew > 18 && !late && far_ <= 2, "%d left, %d went off; %d not on time, %d not in its ring", launched, blew, late, far_);
        if (how == 0) CHECK(hurt > launched * 12, "who stands there gets it"); if (how == 2) CHECK(hurt < launched * 6, "who leaves the ring does not (%d for %d)", hurt, launched); g_wish_x = g_wish_z = 0;
    }
    {   /* a wall takes one meant for you */
        wall_n = 0; wall(-8, 20, 0, 2, 40, 40); fresh(-1, 7, 4); g_level = 4; bring(-70, 30, 0); G.state = HELI_FIGHTS; HeliBolt *b = NULL; G.sees = 1; G.rest_ms = 0; G.act = HELI_MISSILES; G.act_ms = t; G.salvo = 0; G.salvo_ms = 0; tick(); for (int k = 0; k < HELI_BOLTS; k++) if (G.bolt[k].on) b = &G.bolt[k]; CHECK(b && b->to_x < -8.0f && b->to_x > -11.0f, "it stops at the wall (%.1f)", b ? b->to_x : 0.0f);
    }
    printf("== what brings it down ==\n");
    {
        wall_n = 0; fresh(-1, 11, 4); g_level = 4; R.story.on = 1; bring(0, 45, -60); G.state = HELI_FIGHTS; for (int i = 0; i < 30; i++) { whole(); tick(); } int body = 0, soft = 0, miss = 0; float at;
        for (float a = -20; a <= 20; a += 0.5f) for (float b = -8; b <= 8; b += 0.5f) { float X = G.x + a * cosf(G.yaw * 0.0174533f), Z = G.z - a * sinf(G.yaw * 0.0174533f), n = 60; float s_ = sinf(G.yaw * 0.0174533f), c_ = cosf(G.yaw * 0.0174533f); int p = bigo_heli_ray(&G, X - s_ * -n, G.y + b, Z - c_ * -n, -s_, 0, -c_, 200, &at); if (p == 1) body++; else if (p == 2) soft++; else miss++; }
        CHECK(soft > 20 && body > 20 && miss > body, "from in front: %d glass, %d body, %d past it", soft, body, miss);
        CHECK(!bigo_heli_ray(&G, G.x, G.y - 30, G.z, 0, -1, 0, 200, &at) && bigo_heli_ray(&G, G.x, G.y - 30, G.z, 0, 1, 0, 200, &at) && fabsf(at - 28.0f) < 5.0f, "from below, and how far (%.1f)", at);
        CHECK(bigo_heli_splash(&G, G.x, G.y, G.z, 8, 100) > 200 && bigo_heli_splash(&G, G.x, G.y - 30, G.z, 8, 100) == 0 && bigo_heli_splash(&G, G.x, G.y - 8, G.z, 8, 100) < bigo_heli_splash(&G, G.x, G.y - 4, G.z, 8, 100), "a rocket near it, and one that is not");
        int hp = G.hp; bigo_run_hit(&R, &local_state, G.slot, 9999, t); tick(); CHECK(hp - G.hp == heli_hit_cap() && G.state == HELI_FIGHTS, "nothing takes it out of the sky in one go (%d)", hp - G.hp); CHECK(G.hurt_ms == t, "and you see that it was hit");
        int kills = R.kills, shots = 0; while (bigo_heli_up(&G) && shots < 400) { bigo_run_hit(&R, &local_state, G.slot, 20, t); tick(); shots++; } CHECK(shots > 40 && shots < 120, "a rifle takes %d more", shots); CHECK(G.state == HELI_FALLS && R.kills == kills + 1 && G.killed == 1 && G.slot == 0 && !strcmp(R.toast, "THE HELICOPTER IS DOWN"), "it falls");
        int fall = 0; while (G.state == HELI_FALLS && fall < 700) { whole(); tick(); fall++; } CHECK(fall > 40 && fall * 16 < heli_fall_ms() + 100 && G.y < 4.0f && G.y > 0.5f, "for %.1f s, onto the street (%.1f)", fall * 0.016, G.y);
        float x = G.x, z = G.z; for (int i = 0; i < 200; i++) tick(); CHECK(G.state == HELI_WRECK && G.x == x && G.z == z, "and lies there"); int packs = R.packs_dropped; CHECK(packs >= 2, "with something for you near it (%d)", packs);
        int again = -1; for (int i = 0; i < 62 * 120 && again < 0; i++) { whole(); tick(); if (bigo_heli_up(&G)) again = i; } CHECK(again > 0 && G.came == 1 + 1, "they have another (%.0f s)", again * 0.016);
    }
    under_it: {   /* under it when it comes down */
        wall_n = 0; fresh(-1, 12, 4); g_level = 4; bring(0, 40, 2); G.state = HELI_FIGHTS; G.vx = G.vz = 0; tick(); G.last_hp = 1; local_state.players[G.slot].health = 0; local_state.players[G.slot].state = STATE_DEAD; ME->health = 100; ME->shield = 100; int most = 0; for (int i = 0; i < 500 && G.state != HELI_WRECK; i++) { ME->x = G.x; ME->z = G.z; whole(); tick(); if (200 - ME->health - ME->shield > most) most = 200 - ME->health - ME->shield; if (say) printf("%d: state %d y %.1f me %d %d\n", i, G.state, G.y, ME->health, ME->shield); } CHECK(most >= 40 && most < 100, "it comes down on you: %d", most);
    }
    printf("== they have lost you ==\n");
    {
        fresh(0, 21, 4); R.story.on = 1; g_level = 4; bring(ME->x + 60, ME->y + 60, ME->z + 40); G.state = HELI_FIGHTS; float hx = ME->x, hz = ME->z; g_blind = 1; g_lx = hx; g_lz = hz; ME->x += 90; int saw = 0, near_ = 0, n = 0, rounds = G.rounds; { float y; for (int k = 0; k < 60 && !bigo_city_stand_y(&C, ME->x, ME->z, &y); k++) ME->z += 2; ME->y = bigo_city_ground_y(&C, ME->x, ME->z); }
        float mx = ME->x, mz = ME->z; for (int i = 0; i < 62 * 30; i++) { whole(); ME->x = mx; ME->z = mz; tick(); n++; saw += G.sees; near_ += hypotf(G.spot_x - hx, G.spot_z - hz) < 50.0f; } CHECK(saw * 20 < n && near_ * 10 > n * 9 && G.rounds == rounds, "out of its light it does not see you (%d of %d), and it looks where you were (%d)", saw, n, near_);
        for (int i = 0; i < 62 * 25 && !G.sees; i++) { whole(); ME->x = hx + 12; ME->z = hz; tick(); } CHECK(G.sees || G.seen_ms, "in it, it does"); g_blind = 0;
    }
    printf("bigo_heli_test: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
