/* bigo_lab_test.c -- `make test-bigo-lab`: the four floors under the university's vault (bigo_lab.h), headless, in the real level.
 *
 *   - every pass, camera, guard and door is somewhere one can stand, and each floor is manned at any hour;
 *   - a door without a pass is a wall, with one it is a door; whoever works there opens it, and you may go in behind him;
 *   - in your own coat a guard has you in a second; in a smock on B2 he does not mind; behind a rack he does not see you; a blade from behind nobody hears;
 *   - BELOW THE VAULT from Hana to the ARCHIVIST's door, every step of it on foot, down four floors and up again;
 *   - what is saved comes back. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "../world/bigo_ground.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
int story_city(void); int bigo_director_kill_memory_ms(void); int campus_shop_price(int); int campus_shops(void);
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { g_fail++; if (g_fail < 50) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static CustomLevelData L; static BigoCity C; static BigoRun R; static unsigned t = 1000; static float G; static const BigoCampus *Q;
#define ME (&local_state.players[0])
#define P(i) (&local_state.players[i])
#define O R.campus
static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_street_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { int you = fabsf(ME->x - tx) + fabsf(ME->z - tz) < 12.0f; return bigo_city_route(&C, fx, fy, fz, tx, you ? ME->y : 1e9f, tz, wx, wz); }
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { (void)now_ms; PlayerState *p = &s->players[slot]; p->health -= amount; if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; } }
static void load(void) {
    static float f[12][LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < L.count; i++) { const LevelBox *b = &L.boxes[i]; const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z }; for (int k = 0; k < 12; k++) f[k][i] = v[k]; mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp; }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares); phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z); phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void push(PlayerState *p, float was_y) { bigo_cars_solid_push(p, was_y); bigo_campus_solid_push(p, was_y); }
static void rebuild(void) { if (bigo_city_needs_refresh(&C, ME->x, ME->z) || bigo_campus_needs(&C, ME->x, ME->y, ME->z)) { C.fy = ME->y; bigo_city_build_at(&C, &L, ME->x, ME->z); load(); } }
static void begin(int story, unsigned seed, int kind) {
    t += 200000u; srand(5); local_init_match(1, MODE_ZOMBIES); bigo_city_init_kind(&C, story ? (unsigned)story_city() : seed, story ? BIGO_KIND_CLASSIC : kind); BigoStory home; memset(&home, 0, sizeof home); if (story) bigo_story_home(&C, &home);
    bigo_city_build_at(&C, &L, home.home_x, home.home_z); load(); g_level_no_auto_traffic = 1; for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE; local_state.story_phase = STORY_PHASE_PLAYING; phys_respawn(ME, t); witness_ai_reset(5, t);
    witness_ai_set_map_hook(map_cb); witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb); witness_ai_set_kill_memory_ms((unsigned)bigo_director_kill_memory_ms());
    bigo_run_start(&R, C.seed, t, 0, damage_hook); if (story) bigo_story_start(&R, &local_state, &C, NULL, t); else { bigo_run_choose(&R, 0, t); } bigo_cars_solid(&R, &local_state); bigo_campus_solid(&R.campus, &C); phys_set_solid_hooks(bigo_cars_solid_ray, push);
    ME->health = ME->shield = 100; ME->state = STATE_ALIVE; Q = bigo_campus(&C); G = bigo_campus_y(&C);
}
static void stand(float u, float v, float y, float yaw) { bigo_campus_at(Q, u, v, &ME->x, &ME->z); ME->y = G + y + 0.2f; ME->vx = ME->vy = ME->vz = 0; ME->yaw = yaw + 90.0f * (float)Q->turn; ME->state = STATE_ALIVE; ME->health = 100; rebuild(); }
static void clock_to(int minute) { int at = day_night_clock_minute_of_day(&local_state.story_clock); day_night_clock_tick(&local_state.story_clock, (minute - at + 1440) % 1440); }
static void nobody(void) { for (int i = 1; i < MAX_CLIENTS; i++) if (P(i)->active) witness_ai_despawn_body(&local_state, i); }
static void people_only(int ms) { t += (unsigned)ms; bigo_campus_life_tick(&R, &local_state, &C, t, (float)ms * 0.001f); }
static int g_alone;      /* nobody comes, nobody dies: this is about a lift */
static void play(float fwd, float yaw) { t += 16; if (g_alone) { if (t % 160 < 16) nobody(); ME->health = 100; ME->state = STATE_ALIVE; R.phase = BIGO_PHASE_PLAY; } local_update(fwd, 0, yaw, 0, 0, WPN_MAGNUM, 0, 0, 0, 0, 0, 0, NULL, t); rebuild(); bigo_run_tick(&R, &local_state, &C, t); }


#define LB R.lab
int lab_doors(void); int lab_door(int, int); int lab_posts(void); int lab_post(int, int); int lab_cameras(void); int lab_camera(int, int); int lab_full(void); int job_count(void);
static void cell(int s, int i, int j, float *u, float *v, float *y) { const CampusHouse *q = bigo_campus_house(0); *u = q->u0 + ((float)i + 0.5f) * 4.0f; *v = q->v0 + ((float)j + 0.5f) * 4.0f; *y = 14.0f * (float)s; }
static void at_cell(int s, int i, int j, float yaw) { float u, v, y; cell(s, i, j, &u, &v, &y); stand(u, v, y, yaw); }
static void afresh(int minute) { nobody(); memset(&O, 0, sizeof O); memset(&LB, 0, sizeof LB); R.story.stars = R.story.heat = 0; R.clothes.known = 0; clock_to(minute); }
static void wear(int w) { R.clothes.wears = w; R.clothes.on = 1; R.clothes.day = R.story.day; R.clothes.deaths = R.story.deaths; }

static void plans(void) {
    printf("== what is where ==\n"); CampusFlow f = { 0 }; int gate = bigo_campus_node(312, 600, 0); bigo_campus_flow(&f, gate); float u, v, y;
    for (int n = 1; n <= 4; n++) { bigo_lab_spot(n, &u, &v, &y); int m = bigo_campus_node(u, v, y - 3.0f); CHECK(m >= 0 && bigo_campus_far(&f, m) < 65535, "nobody gets to thing %d", n); float a, b, c; if (m >= 0) { bigo_campus_node_at(m, &a, &b, &c); CHECK(hypotf(a - u, b - v) < 6.0f && fabsf(c - (y - 3.0f)) < 1.5f, "thing %d is out of reach: %.1f, %.1f", n, hypotf(a - u, b - v), c - y); } }
    for (int k = 0; k < lab_posts(); k++) { int m = bigo_campus_node_of(0, lab_post(k, 0), lab_post(k, 1), lab_post(k, 2)); CHECK(m >= 0, "guard %d stands in something (%c)", k, bigo_campus_cell(0, lab_post(k, 0), lab_post(k, 1), lab_post(k, 2))); if (lab_post(k, 4) == 1) CHECK(k + 1 < lab_posts() && lab_post(k + 1, 4) == 2 && lab_post(k + 1, 0) == lab_post(k, 0), "guard %d has nowhere to go", k); }
    for (int k = 0; k < lab_doors(); k++) for (int e = 0; e < 2; e++) { int a = lab_door(k, 3); char c = bigo_campus_cell(0, lab_door(k, 0), lab_door(k, 1) + (a ? 0 : e), lab_door(k, 2) + (a ? e : 0)); CHECK(c == 'D', "door %d is a '%c'", k, c); }
    for (int k = 0; k < lab_cameras(); k++) { char c = bigo_campus_cell(0, lab_camera(k, 0), lab_camera(k, 1), lab_camera(k, 2)); CHECK(bigo_campus_is_floor(c), "camera %d hangs in a '%c'", k, c); }
    static const int HOUR[2] = { 180, 780 };
    for (int s = -2; s >= -5; s--) { int g[2], all[2]; for (int w = 0; w < 2; w++) { afresh(HOUR[w]); at_cell(s, s & 1 ? 37 : 1, s & 1 ? 5 : 26, 0); wear(2); for (int k = 0; k < 90; k++) people_only(33); g[w] = all[w] = 0; for (int k = 0; k < CAMPUS_FOLK; k++) if (O.folk[k].state != CAMPUS_GONE && fabsf(O.folk[k].y - 14.0f * (float)s) < 5) { all[w]++; g[w] += O.folk[k].job == CAMPUS_GUARD; } }
        int posts = 0; for (int k = 0; k < lab_posts(); k++) posts += lab_post(k, 0) == s && lab_post(k, 4) != 2; printf("   B%d: %d guards of %d and %d others at three in the morning, %d and %d at one\n", -s, g[0], posts, all[0] - g[0], g[1], all[1] - g[1]); CHECK(g[0] == posts && g[1] == posts, "B%d: %d, %d guards of %d", -s, g[0], g[1], posts); }
}
static void doors(void) {
    printf("== the doors ==\n"); g_alone = 1;
    for (int k = 0; k < lab_doors(); k++) for (int pass = 0; pass < 2; pass++) for (int side = -1; side <= 1; side += 2) {
        float u, v, y, a, b; int axis = lab_door(k, 3), s = lab_door(k, 0); cell(s, lab_door(k, 1), lab_door(k, 2), &u, &v, &y); if (axis) v += 2; else u += 2; afresh(180); LB.passes = pass ? 7u : 0u; wear(2); if (!bigo_campus_is_floor(bigo_campus_cell(0, s, lab_door(k, 1) + (axis ? side : 0), lab_door(k, 2) + (axis ? 0 : side)))) continue;
        stand(u + (axis ? 5.0f * (float)side : 0), v + (axis ? 0 : 5.0f * (float)side), y, 0); O.quiet = 1; for (int e = 0; e < 50; e++) { for (int m = 0; m < CAMPUS_FOLK; m++) O.folk[m].state = CAMPUS_GONE; O.look_ms = t; play(0, 0); }
        CHECK(pass || LB.shut == k + 1, "door %d does not say what it wants", k);
        for (int e = 0; e < 60; e++) { for (int m = 0; m < CAMPUS_FOLK; m++) O.folk[m].state = CAMPUS_GONE; O.look_ms = t; float x, z; bigo_campus_at(Q, u + (axis ? -6.0f * (float)side : 0), v + (axis ? 0 : -6.0f * (float)side), &x, &z); play(1.0f, atan2f(-(x - ME->x), -(z - ME->z)) * 57.29578f); }
        bigo_campus_uv(Q, ME->x, ME->z, &a, &b); float got = (axis ? a - u : b - v) * (float)side; CHECK(pass ? got < -1.0f : got > 0.9f, "door %d from side %d with%s a pass: you are at %.1f", k, side, pass ? "" : "out", got);
    }
    /* in behind somebody */
    afresh(180); { float u, v, y; cell(-3, 11, 27, &u, &v, &y); u += 2; stand(u + 12, v - 5, y, 0); wear(2); CampusFolk *f = &O.folk[0]; for (int e = 0; e < 40; e++) play(0, 0); CHECK(O.seal[2] < 0.05f, "it stands open"); for (int m = 0; m < CAMPUS_FOLK; m++) O.folk[m].state = CAMPUS_GONE; memset(f, 0, sizeof *f); f->state = CAMPUS_WALKS; f->goal = f->place = -1; f->hp = 60; f->job = CAMPUS_SCIENTIST; f->pace = 9; f->u = u; f->v = v - 9; f->y = y; f->n = 1; f->way[0][0] = u; f->way[0][1] = v + 5; f->way[0][2] = y; float most = 0; for (int e = 0; e < 90; e++) { O.look_ms = t; play(0, 0); if (O.seal[2] > most) most = O.seal[2]; } CHECK(most > 0.95f, "it does not open for somebody who works there (%.2f)", most); }
    g_alone = 0; printf("   shut without a pass, open with one, and open for whoever works there\n");
}
/* how long until they know: he stands before a guard; -1 not within the time */
static float known_in(int s, int gi, int gj, float gyaw, int i, int j, int wears, int crouch, int secs) {
    afresh(180); at_cell(s, i, j, 0); wear(wears); int f = 0; float u, v, y; cell(s, gi, gj, &u, &v, &y);
    for (; f < secs * 60; f++) { ME->health = ME->shield = 100; ME->crouching = crouch; O.look_ms = t + 16; for (int k = 0; k < CAMPUS_FOLK; k++) O.folk[k].state = CAMPUS_GONE;
        CampusFolk *g = &O.folk[0]; const CampusPlace *all; int n = bigo_campus_places(&all), p = -1; for (int k = 0; k < n && p < 0; k++) if (all[k].kind == CAMPUS_AT_POST && all[k].s == s && !all[k].digit) p = k; if (p < 0) for (int k = 0; k < n && p < 0; k++) if (all[k].kind == CAMPUS_AT_POST && all[k].s == s) p = k;
        g->state = CAMPUS_WALKS; g->job = CAMPUS_GUARD; g->place = -1; g->goal = -1; g->u = u; g->v = v; g->y = y; g->yaw = gyaw; g->turn = 0; g->n = 1; g->at = 0; g->pace = 0; g->wait_ms = 0; g->way[0][0] = u; g->way[0][1] = v; g->way[0][2] = y; g->way[0][0] += sinf(gyaw / 57.29578f) * 40.0f; g->way[0][1] += cosf(gyaw / 57.29578f) * 40.0f; g->hp = 180;
        people_only(16); if (O.cross_ms) return (float)f * 0.016f; }
    return -1;
}
static void looks(void) {
    printf("== who minds ==\n");
    float own = known_in(-2, 4, 17, 90, 10, 17, 0, 0, 12), smock = known_in(-2, 4, 17, 90, 10, 17, 2, 0, 12), near_ = known_in(-2, 4, 17, 90, 5, 17, 2, 0, 12), creeps = known_in(-2, 4, 17, 90, 10, 17, 2, 1, 12), deep = known_in(-4, 13, 5, 90, 17, 5, 2, 0, 12), back = known_in(-2, 10, 17, 90, 4, 17, 0, 0, 12);
    printf("   on B2, 24 units before a guard: in his coat %.1f s, in a smock %.1f, creeping in one %.1f; right before him in a smock %.1f; on B4 in a smock %.1f; behind his back %.1f\n", own, smock, creeps, near_, deep, back);
    CHECK(own > 0.4f && own < 2.5f, "his own coat: %.1f s", own); CHECK(smock < 0, "they mind the smock on B2 (%.1f s)", smock); CHECK(near_ > 3, "right before him: %.1f", near_); CHECK(creeps > own, "nobody who works there creeps (%.1f)", creeps); CHECK(deep > 2.0f, "on B4 they look twice: %.1f", deep); CHECK(back < 0, "he has eyes in his back (%.1f)", back);
    float rack = known_in(-2, 2, 11, 90, 11, 11, 0, 0, 8), rack2 = known_in(-2, 2, 9, 90, 11, 9, 0, 0, 8); CHECK(rack2 < 0, "he sees through a rack"); CHECK(rack > 0, "and not past it");
    float desk = known_in(-2, 30, 22, 0, 30, 26, 0, 1, 8), stood = known_in(-2, 30, 22, 0, 30, 26, 0, 0, 8); CHECK(desk < 0 && stood > 0, "behind the desk: crouched %.1f, upright %.1f", desk, stood);
    /* the alarm is worth two wrenches in STORY and they know the smock from then on */
    known_in(-2, 4, 17, 90, 10, 17, 0, 0, 12); CHECK(R.story.heat > 0 && LB.raised == 1 && bigo_clothes_known(&R, 0), "the alarm: heat %d, %d", R.story.heat, LB.raised);
    /* a blade, from behind, and from before */
    for (int from = 0; from < 2; from++) { known_in(-2, 10, 17, from ? 270 : 90, 8, 17, from ? 0 : 2, 0, 1); O.cross_ms = 0; R.story.stars = 0; ME->current_weapon = WPN_KATANA; int q0 = LB.quiet; people_only(16); if (from) O.watched = 1; else O.watched = 0; bigo_campus_hurt(&R, &local_state, 0, 28, 1, t); CHECK(from ? O.cross_ms && LB.quiet == q0 : !O.cross_ms && LB.quiet == q0 + 1 && O.folk[0].state == CAMPUS_DOWN, "a blade from %s: %d heard it", from ? "before" : "behind", O.cross_ms != 0); }
    ME->current_weapon = WPN_MAGNUM; ME->crouching = 0;
}
/* to somewhere on the campus, on foot, along the way the people take. god: they may shoot, he does not fall */
/* a frame of it: a step that way through the real collision, and then the run's own (no legs to stumble with: the keys are test-bigo-campus-life's business) */
static void step_to(float x, float z) {
    float dx = x - ME->x, dz = z - ME->z, d = hypotf(dx, dz) + 1e-4f, sp = d < 0.5f ? d : 0.5f, was = ME->y; t += 16; ME->yaw = atan2f(-dx, -dz) * 57.29578f; ME->vx = dx / d * sp; ME->vz = dz / d * sp; ME->vy -= 0.05f; ME->x += ME->vx; ME->z += ME->vz; ME->y += ME->vy;
    resolve_collision(ME); push(ME, was); rebuild(); bigo_run_tick(&R, &local_state, &C, t);
}
static int g_longest; static float g_top;
static int goes_to(float gu, float gv, float gy, int secs, int god) {
    static CampusFlow f; int to = bigo_campus_node(gu, gv, gy); if (to < 0) return 0; bigo_campus_flow(&f, to); int k = 0;
    for (; k < secs * 60; k++) {
        float u, v, y, x, z; bigo_campus_uv(Q, ME->x, ME->z, &u, &v); int n = bigo_campus_node(u, v, ME->y - G); if (n == to) break; if (n < 0) return 0; bigo_campus_node_at(bigo_campus_next(&f, n), &u, &v, &y); bigo_campus_at(Q, u, v, &x, &z); float d = hypotf(x - ME->x, z - ME->z);
        if (god) { ME->health = ME->shield = 100; ME->state = STATE_ALIVE; R.phase = BIGO_PHASE_PLAY; } if (k % 10 == 0) nobody(); step_to(x, z); if (LB.eye > g_top) g_top = LB.eye;
        if (getenv("TRACE") && k % 120 == 0) { bigo_campus_uv(Q, ME->x, ME->z, &u, &v); printf("      %4d at %.0f %.0f %.1f eye %.0f by %d shut %d far %d\n", k, u, v, ME->y - G, LB.eye, LB.by, LB.shut, bigo_campus_far(&f, bigo_campus_node(u, v, ME->y - G))); }
    }
    if (k > g_longest) g_longest = k; return k < secs * 60;
}
static int fetch(int n, int god) { float u, v, y; bigo_lab_spot(n, &u, &v, &y); if (!goes_to(u, v, y - 3.0f, 90, god)) return 0; play(0, 0); CHECK(LB.at == n, "you are there and do not see thing %d (%d)", n, LB.at); return bigo_campus_use(&R, &local_state, t) == 1; }
static void mission(void) {
    printf("== BELOW THE VAULT ==\n"); BigoStory *q = &R.story; BigoJob *b = &q->job; afresh(600); q->money = 100; b->next = BIGO_LAB_JOB; b->done = 1; b->day = 0; q->lab = 0; b->on = 0; b->who = 1; ME->current_weapon = WPN_MAGNUM; wear(2);
    CHECK(job_count() == 3, "%d missions", job_count());
    #define HERE(X, Y, Z) do { ME->x = X; ME->y = (Y) + 0.3f; ME->z = Z; ME->vx = ME->vy = ME->vz = 0; ME->state = STATE_ALIVE; ME->health = 100; rebuild(); } while (0)
    float u, v, y; at_cell(2, 17, 6, 0); play(0, 0); CHECK(LB.at == 1 || LB.passes, "the first pass is not there before anybody has asked"); at_cell(-5, 18, 17, 0); play(0, 0); CHECK(LB.at != 4, "the box is to be had, and nobody has asked for it"); LB.passes = 0;
    HERE(b->who_x + 4.0f, b->who_y, b->who_z); for (int k = 0; k < 20 && !q->lab; k++) { nobody(); play(0, 0); } CHECK(q->lab && !b->on && b->state == BIGO_LAB_PASS && b->say_n > 0, "she does not say a word (lab %d, on %d, state %d)", q->lab, b->on, b->state);
    float x0, y0, z0; CHECK(bigo_lab_where(&R, &C, &x0, &y0, &z0), "nobody knows where that is");
    clock_to(180); stand(312, 200, 0, 0); g_alone = 0; int ok = 1; g_top = 0;
    /* up to the third floor, a pass; down past the vault */
    ok = fetch(1, 1); CHECK(ok && LB.passes == 1, "you do not get to the first pass"); play(0, 0); CHECK(b->state == BIGO_LAB_DOWN, "state %d", b->state);
    cell(-2, 1, 26, &u, &v, &y); ok = goes_to(u, v, y, 120, 1); CHECK(ok, "you do not get down to B2 (%.1f)", ME->y - G); play(0, 0); CHECK(LB.been && b->state == BIGO_LAB_B3, "B2: been %d, state %d", LB.been, b->state);
    ok = fetch(2, 1); CHECK(ok && LB.passes == 3, "you do not get the pass on B3 (%.1f)", ME->y - G); int upper = LB.raised; printf("   down to B3 in a smock, walking as if nothing were the matter: %d alarms, the eye was %.0f %% full at most\n", LB.raised, g_top * 100.0f / (float)lab_full()); CHECK(!upper, "the smock is no use");
    g_top = 0; ok = fetch(3, 1); CHECK(ok && LB.passes == 7, "you do not get the pass on B4 (%.1f)", ME->y - G); play(0, 0); CHECK(b->state == BIGO_LAB_BOX, "state %d", b->state);
    ok = fetch(4, 1); CHECK(ok && b->on && LB.box_ms && !bigo_lab_box_there(&R), "you do not get the box (%.1f)", ME->y - G); play(0, 0); CHECK(b->state == BIGO_LAB_OUT, "state %d", b->state); printf("   and on to the quiet room: %d alarms, %.0f %% at most\n", LB.raised, g_top * 100.0f / (float)lab_full()); LB.box_ms = t - 60000u;      /* (and he dawdles) */
    int stars = q->stars; ok = goes_to(312, 210, 0, 240, 1); CHECK(ok, "you do not get out again (%.1f)", ME->y - G); play(0, 0); CHECK(b->on && b->state == 1 && LB.missed, "out: on %d state %d missed %d", b->on, b->state, LB.missed); CHECK(q->stars >= 2, "nobody is after you (%d, was %d)", q->stars, stars);
    /* to the door */
    R.story.stars = R.story.heat = 0; R.men_due = 0; HERE(b->door_x, b->door_y, b->door_z); for (int k = 0; k < 20; k++) { nobody(); ME->health = 100; play(0, 0); } CHECK(q->at == BIGO_AT_JOB, "the door does not know you"); int had = q->money; bigo_story_use(&R, &local_state, t); CHECK(q->money == had + 2500 && b->next == 1 && b->end == BIGO_JOB_PAID && !q->lab, "paid %d, next %d", q->money - had, b->next); printf("   out, to the door, and paid $%d; the longest way took %.0f s\n", q->money - had, (float)g_longest * 0.016f);
    at_cell(-5, 18, 17, 0); play(0, 0); CHECK(!bigo_lab_box_there(&R) && LB.at != 4, "there is another box");
    /* the same way down in his own coat, not looking where he goes: that is what the smock is for */
    { afresh(180); q->stars = q->heat = 0; wear(0); LB.passes = 7; at_cell(-1, 11, 25, 0); int by[4] = { 0 }; for (int n = 2; n <= 4; n++) { bigo_lab_spot(n, &u, &v, &y); int was = LB.raised; goes_to(u, v, y - 3.0f, 90, 1); by[n - 2] = LB.raised - was; O.cross_ms = 0; LB.eye = 0; } printf("   in his own coat, straight ahead: %d, %d and %d alarms\n", by[0], by[1], by[2]); CHECK(by[0] + by[1] + by[2] >= 2, "nobody stops somebody in his own coat"); wear(2); R.clothes.known = 0; q->stars = q->heat = 0; }
    /* you die on the way out: it is back, the passes are not */
    b->next = BIGO_LAB_JOB; b->done = 1; b->end = 0; q->lab = 1; LB.passes = 7; LB.box_ms = 0; at_cell(-5, 18, 17, 0); play(0, 0); CHECK(LB.at == 4 && bigo_campus_use(&R, &local_state, t) == 1 && b->on, "the box, once more"); bigo_job_woke(&R, t); CHECK(!b->on && q->lab && bigo_lab_box_there(&R) && LB.passes == 7, "you woke up: on %d lab %d box %d", b->on, q->lab, bigo_lab_box_there(&R));
    /* saved, and back */
    char w[900]; CHECK(bigo_story_save(&R, &local_state, w, sizeof w) > 0 && strstr(w, "lab 15"), "it is not saved: %s", w); memset(&LB, 0, sizeof LB); bigo_story_start(&R, &local_state, &C, w, t); CHECK(R.lab.passes == 7 && R.story.lab && R.story.job.next == BIGO_LAB_JOB, "what comes back: %u, %d, %d", R.lab.passes, R.story.lab, R.story.job.next);
}
/* a save from before the lab: whoever is done with GUNN, or has not begun with him, gets it next; whoever has, goes on */
static void older(void) {
    static const struct { const char *save; int next; unsigned done; } OLD[5] = { { "story 1\nday 5\njob 0\njobday 0\n", 0, 0 }, { "story 1\nday 5\njob 1\njobday 0\n", BIGO_LAB_JOB, 1 }, { "story 1\nday 5\njob 1\njobday 0\ngunn 7\n", 1, 1 }, { "story 1\nday 5\njob 2\njobday 0\n", BIGO_LAB_JOB, 3 }, { "story 1\nday 5\njob 3\njobs 7\njobday 0\n", 3, 7 } };
    printf("== older saves ==\n"); for (int k = 0; k < 5; k++) { bigo_story_start(&R, &local_state, &C, OLD[k].save, t); CHECK(R.story.job.next == OLD[k].next && R.story.job.done == OLD[k].done, "save %d: next %d, done %u", k, R.story.job.next, R.story.job.done); }
}
static void arcade(void) {
    begin(0, 7919u * 3u + 1u, 1); if (!Q) { printf("   (no university in this one)\n"); return; } g_alone = 1; afresh(180); at_cell(-5, 18, 17, 0); play(0, 0); play(0, 0); int had = R.xp; CHECK(LB.at == 4 && bigo_campus_use(&R, &local_state, t) == 1, "ARCADE has no box"); play(0, 0); CHECK(!bigo_lab_box_there(&R), "and another"); printf("== ARCADE ==\n   the box is worth %d\n", R.xp - had); g_alone = 0;
}
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0); begin(1, 0, 0); if (!getenv("ONLY") || atoi(getenv("ONLY")) == 0) plans(); if (!getenv("ONLY") || atoi(getenv("ONLY")) == 1) doors(); if (!getenv("ONLY") || atoi(getenv("ONLY")) == 2) looks(); if (!getenv("ONLY") || atoi(getenv("ONLY")) == 3) mission(); if (!getenv("ONLY") || atoi(getenv("ONLY")) == 4) { older(); arcade(); }
    printf("bigo_lab_test: %d checks, %d failed\n", g_checks, g_fail); return g_fail != 0;
}
