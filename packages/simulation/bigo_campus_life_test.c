/* bigo_campus_life_test.c -- `make test-bigo-campus-life`: NEWELL UNIVERSITY with people in it (bigo_campus_life.h), headless, in the real level.
 *
 *   - who is there by the hour, everywhere you might stand: seats fill at lunch, halls on the hour, hardly anybody at night; nobody in a wall, nobody
 *     on somebody else's chair, nobody stuck on their way;
 *   - a lift comes when you stand at its gate, takes you to every storey and lets you off; nobody falls into its shaft;
 *   - a counter serves you, once, for money in STORY; the gold is worth something, and They mind;
 *   - the dead find you on any floor, up the stairs, and whoever they bite gets up. */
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

static void hours(void) {
    printf("== who is there ==\n"); const CampusPlace *all; int n = bigo_campus_places(&all), by[CAMPUS_KINDS] = { 0 }; for (int k = 0; k < n; k++) by[all[k].kind]++; printf("   %d places:", n); for (int k = 0; k < CAMPUS_KINDS; k++) printf(" %d", by[k]); printf("\n"); CHECK(n > 900 && n < CAMPUS_PLACES_MAX, "%d places", n); for (int k = 0; k < CAMPUS_KINDS; k++) CHECK(by[k] > 0, "no place of kind %d", k);
    static const struct { const char *what; float u, v, y; } AT[9] = { { "the lawn", 300, 350, 0 }, { "a walk", 208, 330, 0 }, { "the lobby", 300, 150, 0 }, { "the lounge", 260, 128, 70 }, { "the lecture floor", 336, 122, 42 }, { "the library", 140, 310, 0 }, { "the refectory", 480, 306, 0 }, { "the union", 500, 480, 0 }, { "the vault", 270, 128, -14 } };
    static const int WHEN[5] = { 190, 575, 625, 760, 1150 }; int count[9][5] = { { 0 } }, twice = 0, wall = 0, stuck = 0, out = 0; double worst = 0;
    for (int a = 0; a < 9; a++) for (int w = 0; w < 5; w++) {
        nobody(); memset(&O, 0, sizeof O); clock_to(WHEN[w]); stand(AT[a].u, AT[a].v, AT[a].y, 30); int most = 0; float lu[CAMPUS_FOLK], lv[CAMPUS_FOLK]; int still[CAMPUS_FOLK] = { 0 }; memset(lu, 0, sizeof lu); memset(lv, 0, sizeof lv);
        for (int f = 0; f < 60 * 30; f++) {
            if (f % 30 == 0) day_night_clock_tick(&local_state.story_clock, 1); clock_t c0 = clock(); people_only(33); double ms = (double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC; if (ms > worst) worst = ms; if (f == 60) count[a][w] = O.here; if (O.here > most) most = O.here; if (f % 15) continue;
            for (int k = 0; k < CAMPUS_FOLK; k++) {
                const CampusFolk *q = &O.folk[k]; if (q->state == CAMPUS_GONE) continue; for (int j = k + 1; j < CAMPUS_FOLK; j++) if (O.folk[j].state == CAMPUS_STAYS && q->state == CAMPUS_STAYS && O.folk[j].place == q->place) twice++;
                if (q->u < 0 || q->v < 0 || q->u > CAMPUS_SIZE || q->v > CAMPUS_SIZE || q->y < -72 || q->y > 126) out++;
                if (q->state == CAMPUS_WALKS) { int s, i, j, h = bigo_campus_in(q->u, q->v, q->y, &s, &i, &j); if (h >= 0 && strchr("#=%~X", bigo_campus_cell(h, s, i, j)) && bigo_campus_node(q->u, q->v, q->y) < 0) wall++; if (hypotf(q->u - lu[k], q->v - lv[k]) < 0.4f) { if (++still[k] > 24) { stuck++; still[k] = 0; } } else still[k] = 0; } else still[k] = 0;
                lu[k] = q->u; lv[k] = q->v;
            }
        }
    }
    printf("   %-18s", ""); for (int w = 0; w < 5; w++) printf(" %02d:%02d", WHEN[w] / 60, WHEN[w] % 60); printf("\n"); for (int a = 0; a < 9; a++) { printf("   %-18s", AT[a].what); for (int w = 0; w < 5; w++) printf(" %5d", count[a][w]); printf("\n"); }
    CHECK(!twice, "two on one chair, %d times", twice); CHECK(!wall, "in a wall %d times", wall); CHECK(!stuck, "stuck %d times", stuck); CHECK(!out, "out of it all %d times", out);
    CHECK(count[6][3] > 25, "nobody has lunch"); CHECK(count[4][2] > 14, "nobody goes to lectures"); CHECK(count[3][4] > 25, "nobody plays in the evening"); for (int a = 0; a < 8; a++) CHECK(count[a][0] < 20 && count[a][3] > 7, "%s: %d at night, %d at noon", AT[a].what, count[a][0], count[a][3]); CHECK(count[8][0] >= 4 && count[8][3] >= 4, "the vault is not watched (%d)", count[8][0]);
    printf("   the longest frame of it took %.1f ms\n", worst); CHECK(worst < 60, "too long");
}
static void walk_at(float u, float v, int ticks) { for (int k = 0; k < ticks; k++) { float a, b; bigo_campus_uv(Q, ME->x, ME->z, &a, &b); if (hypotf(u - a, v - b) < 0.8f) return; float x, z; bigo_campus_at(Q, u, v, &x, &z); play(1.0f, atan2f(-(x - ME->x), -(z - ME->z)) * 57.29578f); } }
int campus_lift(int, int); char *campus_house_name(int);
static void lifts(void) {
    printf("== the lifts ==\n"); int rode = 0, fell = 0; g_alone = O.alone = 1;
    for (int k = 0; k < CAMPUS_LIFTS; k++) {
        float u, v; int gate, hi = bigo_campus_house(bigo_campus_lift_house(k))->hi; if (getenv("ARCADE") && k > 1) break; bigo_campus_lift_at(k, &u, &v, &gate); nobody(); clock_to(600); stand(u + 10.0f * (float)gate, v, 0, 0); for (int e = 0; e < 90; e++) play(0, 0);
        for (int s = 1; s <= hi + 1; s++) {
            int to = s < hi ? s : s == hi ? 0 : hi / 2; walk_at(u + 9.0f * (float)gate, v, 300); int wait = 0; float a, b; while (wait++ < 1500 && !(O.lift[k].at >= 0 && O.lift[k].open > 0.9f && fabsf(O.lift[k].y - (ME->y - G)) < 1.0f)) { if (O.lift[k].at >= 0) O.lift[k].to = (int)((ME->y - G + 1.0f) / 14.0f); play(0, 0); }      /* (another of its bank may have come: this one, please) */
           
            walk_at(u, v, 300); bigo_campus_uv(Q, ME->x, ME->z, &a, &b); CHECK(O.riding == k + 1, "lift %d: not in it (at %.1f, %.1f, %.1f; it is at %.1f, %d open %.1f)", k, a - u, b - v, ME->y - G, O.lift[k].y, O.lift[k].at, O.lift[k].open); if (O.riding != k + 1) { g_alone = 0; return; }
            CHECK(bigo_campus_lift_go(&R, k, to, t), "it does not go to %d", to); int ride = 0; while (ride++ < 1500 && O.lift[k].at != to) { play(0, 0); if (getenv("RIDE") && ride % 20 == 0) printf("   %d: you %.2f, it %.2f v %.1f at %d open %.2f\n", ride, ME->y - G, O.lift[k].y, O.lift[k].v, O.lift[k].at, O.lift[k].open); if (ME->y - G < O.lift[k].y - 1.5f || ME->y - G > O.lift[k].y + 1.5f) fell++; } for (int e = 0; e < 60; e++) play(0, 0);
            CHECK(fabsf(ME->y - G - 14.0f * (float)to) < 0.4f, "lift %d to %d: you are at %.1f", k, to, ME->y - G); rode++; walk_at(u + 9.0f * (float)gate, v, 300); bigo_campus_uv(Q, ME->x, ME->z, &a, &b); CHECK((a - u) * (float)gate > 7.0f && fabsf(ME->y - G - 14.0f * (float)to) < 0.6f, "you cannot get out at %d (%.1f, %.1f)", to, a - u, ME->y - G);
        }
        /* it is somewhere else: its gate holds */
        int st = hi - 1; float sy = 14.0f * (float)st; stand(u + 10.0f * (float)gate, v, sy, 0); for (int e = 0; e < 60; e++) { for (int m = 0; m < CAMPUS_LIFTS; m++) { O.lift[m].to = O.lift[m].at = 0; O.lift[m].y = 0; } float x, z; bigo_campus_at(Q, u, v + (e / 20 - 1) * 3.8f, &x, &z); play(1, atan2f(-(x - ME->x), -(z - ME->z)) * 57.29578f); } float a, b; bigo_campus_uv(Q, ME->x, ME->z, &a, &b); CHECK((a - u) * (float)gate > 5.0f && ME->y - G > sy - 1.0f, "lift %d: you walked into the shaft (%.1f, %.1f)", k, a - u, ME->y - G);
    }
    /* a bank: stand at its gates and one comes, wherever they are, and not all of them */
    for (int k = 0; k < CAMPUS_LIFTS; k++) { float u, v, a, b; int gate, h = bigo_campus_lift_house(k), bank = campus_lift(k, 4), n = 0, here = 0, f = 0; if (k && campus_lift(k - 1, 4) == bank) continue;
        bigo_campus_lift_at(k, &u, &v, &gate); for (int m = 0; m < CAMPUS_LIFTS; m++) { O.lift[m].at = O.lift[m].to = 0; O.lift[m].y = 0; n += campus_lift(m, 4) == bank; } float sy = 14.0f * (float)(bigo_campus_house(h)->hi - 1); stand(u + 11.0f * (float)gate, v, sy, 0); (void)a; (void)b;
        for (; f < 60 * 25 && !here; f++) { play(0, 0); for (int m = 0; m < CAMPUS_LIFTS; m++) here += campus_lift(m, 4) == bank && O.lift[m].at == bigo_campus_house(h)->hi - 1 && O.lift[m].open > 0.9f; }
        printf("   %s: a bank of %d, one is there after %.0f s\n", campus_house_name(h), n, (double)f * 0.016); CHECK(here >= 1, "%s: nothing comes", campus_house_name(h)); }
    CHECK(!fell, "you and the lift came apart %d times", fell); printf("   %d rides, every storey, all of them\n", rode); g_alone = O.alone = 0;
}
static void counters(void) {
    printf("== counters and gold ==\n"); const CampusPlace *all; int n = bigo_campus_places(&all), served[10] = { 0 }; nobody(); clock_to(750);
    for (int k = 0; k < n; k++) if (all[k].kind == CAMPUS_AT_COUNTER && campus_shop_price(all[k].digit) > 0) {
        float a = all[k].yaw * 0.0174533f; stand(all[k].u + 9.0f * sinf(a), all[k].v + 9.0f * cosf(a), all[k].y, 0); memset(O.folk, 0, sizeof O.folk); O.look_ms = 0; O.alarm_ms = 0; for (int f = 0; f < 30; f++) people_only(33);
        CHECK(O.shop == all[k].digit || O.shop > 0, "house %d storey %d: nothing to buy before the counter of %d", all[k].h, all[k].s, all[k].digit); if (!O.shop) continue; int what = O.shop; CHECK(bigo_campus_open_now(&R), "house %d storey %d: nobody serves %d", all[k].h, all[k].s, what);
        R.story.money = 0; ME->health = 20; CHECK(!R.story.on || (bigo_campus_use(&R, &local_state, t) == -1 && ME->health == 20), "it is for nothing"); R.story.money = 50; int got = bigo_campus_use(&R, &local_state, t); CHECK(got == 1 && R.story.money == 50 - campus_shop_price(what), "%d cost %d", what, 50 - R.story.money); served[what]++;
    }
    for (int k = 1; k <= campus_shops(); k++) if (campus_shop_price(k) > 0) CHECK(served[k], "nobody ever got %d", k);
    int had = R.story.money, stars = R.story.heat; O.gold_bits = 0; R.story.gold = 0; for (int k = 0; k < bigo_campus_golds(); k++) { float u, v; bigo_campus_gold_at(k, &u, &v); stand(u, v + 3.0f, -14, 0); people_only(33); CHECK(O.gold_at == k + 1, "you do not see stack %d", k); CHECK(bigo_campus_use(&R, &local_state, t) == 1, "you cannot take it"); people_only(33); CHECK(O.gold_at != k + 1, "it is still there"); }
    CHECK(R.story.money > had + 3000 && R.story.heat > stars, "the gold: $%d, heat %d", R.story.money - had, R.story.heat); printf("   every counter served; the gold: $%d, and they want you (%d)\n", R.story.money - had, R.story.heat);
}
static void guards(void) {
    /* the guards: they leave you alone, until you help yourself */
    nobody(); memset(&O, 0, sizeof O); R.story.gold = 0; clock_to(1200); stand(300, 126, -14, 0); for (int f = 0; f < 60 * 8; f++) { if (f % 10 == 0) nobody(); play(0, 0); } int hp = ME->health + ME->shield; CHECK(hp == 200 && O.shots == 0, "%d left, %d shots, and you have done nothing", hp, O.shots);
    { float u, v, x, z; bigo_campus_gold_at(1, &u, &v); bigo_campus_at(Q, u, v + 3.0f, &x, &z); ME->x = x; ME->z = z; play(0, 0); CHECK(bigo_campus_use(&R, &local_state, t) == 1, "no gold here"); int least = 200, f = 0; for (; f < 60 * 12; f++) { if (getenv("GUARDS") && f % 60 == 0) printf("   on %d here %d alarm %d clock %d at %.0f state %d\n", O.on, O.here, (int)(O.alarm_ms - t), O.minute, ME->y - G, ME->state); if (getenv("GUARDS") && f % 60 == 0) for (int m = 0; m < CAMPUS_FOLK; m++) if (O.folk[m].state && O.folk[m].job == CAMPUS_GUARD) { float a, b; bigo_campus_uv(Q, ME->x, ME->z, &a, &b); printf("   %d: %d at %.0f %.0f %.0f foe %d next %d; you %.0f %.0f %.0f, cross %d looks %d\n", f, O.folk[m].state, O.folk[m].u, O.folk[m].v, O.folk[m].y, O.folk[m].foe, (int)(O.folk[m].next_ms - t), a, b, ME->y - G, (int)(O.cross_ms - t), bigo_campus_looks(O.folk[m].u, O.folk[m].v, a, b, O.folk[m].y)); } if (f % 10 == 0) nobody(); play(0, 0); if (ME->health + ME->shield < least) least = ME->health + ME->shield; if (ME->state == STATE_DEAD) break; }
      printf("   the vault: %d shots, %d of them hits, in %.0f s; %d of 200 left\n", O.shots, O.hits, (double)f * 0.016, least); CHECK(O.shots > 8 && least < 180 && least > 0, "they watch you take it (%d shots, %d left)", O.shots, least); }
    { float x, z; int z0; ME->health = ME->shield = 100; ME->state = STATE_ALIVE; nobody(); memset(&O, 0, sizeof O); clock_to(1200); stand(290, 152, 0, 0); play(0, 0); int gone = 0, shots = 0; for (int e = 0; e < 6; e++) { memset(&O, 0, sizeof O); stand(290, 152, 0, 0); for (int f = 0; f < 30; f++) play(0, 0); /* (two men at the door, each time: one of the dead may well have had the last two) */ bigo_campus_at(Q, 318, 164, &x, &z); z0 = witness_ai_spawn_zombie(&local_state, x, G + 1.0f, z, t); int f = 0; for (; f < 60 * 10 && z0 > 0 && P(z0)->active && P(z0)->state != STATE_DEAD; f++) { ME->health = 100; play(0, 0); } gone += f < 60 * 10; shots += O.shots; nobody(); }
      printf("   the lobby's guards: %d of 6 of the dead put down, with %d shots\n", gone, shots); CHECK(gone >= 1 && shots > 8, "nobody guards the lobby (%d)", gone); }
}
/* in a smock he works there: what he takes while no guard looks is not missed */
static void smock(void) {
    printf("== the vault, in a smock ==\n"); int money = 0, never = 0, longest = 0; R.story.stars = 0; R.story.heat = 0;
    for (int k = 0; k < bigo_campus_golds(); k++) {      /* how long is each of them out of everybody's sight */
        float u, v; bigo_campus_gold_at(k, &u, &v); nobody(); memset(&O, 0, sizeof O); R.story.gold = 0; R.story.gold_day = R.story.day; clock_to(1200); stand(u, v + 3.0f, -14, 0); int un = 0, run = 0, best = 0, guards_ = 0;
        for (int f = 0; f < 60 * 34; f++) { if (f % 10 == 0) nobody(); ME->health = 100; people_only(16); if (f < 120) continue; run = O.watched ? 0 : run + 1; un += !O.watched; if (run > best) best = run; }
        for (int m = 0; m < CAMPUS_FOLK; m++) guards_ += O.folk[m].state == CAMPUS_STAYS && O.folk[m].job == CAMPUS_GUARD && O.folk[m].y < -5; if (best > longest) longest = best; never += best < 60;
        printf("   stack %d: %d guards below, nobody looks %d %% of the time, %.1f s at a stretch\n", k + 1, guards_, un * 100 / (60 * 32), (double)best * 0.016);
    }
    CHECK(!never && longest < 60 * 12, "%d stacks are never out of sight, the longest is %.1f s", never, (double)longest * 0.016);
    for (int how = 0; how < 4; how++) {      /* 0 in his coat, unseen; 1 in a smock, seen; 2 in a smock they know, unseen; 3 in a smock, unseen */
        float u, v; int f = 0; bigo_campus_gold_at(2, &u, &v); nobody(); memset(&O, 0, sizeof O); R.story.gold = 0; R.story.heat = R.story.stars = 0; clock_to(1200); stand(u, v + 3.0f, -14, 0); R.clothes.known = how == 2 ? 4u : 0u; R.clothes.wears = how ? 2 : 0; R.clothes.on = 1; R.clothes.day = R.story.day; R.clothes.deaths = R.story.deaths;
        for (; f < 60 * 40; f++) { if (f % 10 == 0) nobody(); ME->health = 100; people_only(16); if (f > 120 && O.gold_at && !!O.watched == (how == 1)) break; }
        money = R.story.money; int got = bigo_campus_use(&R, &local_state, t); CHECK(got == 1 && R.story.money > money, "%d: he takes it", how);
        if (how == 3) CHECK(!R.story.heat && !O.cross_ms && !O.alarm_ms && R.clothes.taken == 1, "nobody saw him, and there is trouble all the same: heat %d", R.story.heat);
        else CHECK(R.story.heat > 0 && O.cross_ms, "%d: they do not mind", how);
        if (how == 1) { CHECK(bigo_clothes_known(&R, 2), "they know the smock now"); R.story.stars = 0; O.eyes_ms = t - 3000u; bigo_clothes_tick(&R, 3, t); CHECK(!O.cross_ms && R.clothes.lost, "out of their sight, in overalls, he is somebody else"); }
    }
    R.story.gold = 0; R.story.heat = R.story.stars = 0; memset(&R.clothes, 0, sizeof R.clothes);
    printf("   in his coat they mind, in a smock only if they look\n");
}
#define HUNT 1
/* one that climbs goes straight at you and up what is between: under a ceiling, or at a wall that leads nowhere, it has to think of the stairs (2027-01-01: 30 of 480 never did) */
static void climber(void) {
    static const struct { const char *what; float u, v, y, fu, fv; } AT[2] = { { "the third floor", 336, 122, 42, 312, 210 }, { "the library's stacks", 130, 350, 14, 208, 416 } };
    for (int a = 0; a < 2; a++) { int found = 0, n = 8; for (int e = 0; e < n; e++) {
        play(0, 0); nobody(); memset(&O, 0, sizeof O); clock_to(1200); t += 7919u; stand(AT[a].u, AT[a].v, AT[a].y, 0); float x, z; bigo_campus_at(Q, AT[a].fu, AT[a].fv, &x, &z); int i = witness_ai_spawn_zombie(&local_state, x, G + 1.0f, z, t); if (i > 0) witness_ai_set_zombie_strain(&local_state, i, BIGO_STRAIN_CLIMBER);
        if (e == 0) CHECK(i > 0 && witness_ai_zombie_strain(i) == BIGO_STRAIN_CLIMBER, "no climber"); R.story.stars = 0; int k = 0;
        for (; k < 60 * 60; k++) {
            ME->health = ME->shield = 100; ME->state = STATE_ALIVE; for (int m = 0; m < CAMPUS_FOLK; m++) O.folk[m].state = CAMPUS_GONE; O.look_ms = t; witness_ai_alert_horde(&local_state, 0, 500.0f, t + 2000, t); play(0, 0); bigo_campus_at(Q, AT[a].u, AT[a].v, &ME->x, &ME->z);
            if (k % 10 == 0) for (int o = 1; o < MAX_CLIENTS; o++) if (P(o)->active && o != i) witness_ai_despawn_body(&local_state, o);
            if (!P(i)->active || P(i)->state == STATE_DEAD) break; if (hypotf(P(i)->x - ME->x, P(i)->z - ME->z) + 3.0f * fabsf(P(i)->y - ME->y) < 7.0f) { found++; break; }
        } } /* (the director may take one back before it has set out) */ CHECK(found >= n - 1, "%s: a climber found you %d times of %d", AT[a].what, found, n); printf("   a climber, %-24s %d of %d\n", AT[a].what, found, n); }
}
static void hunted(void) {
    printf("== they find you ==\n"); static const struct { const char *what; float u, v, y, fu, fv; } AT[7] = { { "the lobby", 300, 160, 0, 208, 300 }, { "the third floor", 336, 122, 42, 312, 210 }, { "the refectory's gallery", 560, 330, 14, 430, 330 }, { "the library's stacks", 130, 350, 14, 208, 416 }, { "the vault", 380, 150, -14, 312, 210 }, { "behind the counter of the union", 580, 482, 0, 420, 480 }, { "the vault, from the floor over it", 380, 150, -14, 380, 149 } };
    for (int a = 0; a < 7; a++) {
        if (getenv("ONLY") && atoi(getenv("ONLY")) != a) continue;
        nobody(); memset(&O, 0, sizeof O); clock_to(1200); stand(AT[a].u, AT[a].v, AT[a].y, 0); float x, z; bigo_campus_at(Q, AT[a].fu, AT[a].fv, &x, &z); int zs[HUNT] = { 0 }, alive = 0; for (int k = 0; k < HUNT; k++) { zs[k] = witness_ai_spawn_zombie(&local_state, x + 5.0f * (float)k, G + 1.0f, z, t); alive += zs[k] > 0; }
        CHECK(alive == HUNT, "only %d of them", alive); float best = 1e9f, lx[HUNT], lz[HUNT]; int k = 0, when = 0, lost = 0; R.story.stars = 0; for (int i = 0; i < HUNT; i++) { lx[i] = P(zs[i])->x; lz[i] = P(zs[i])->z; }
        for (; k < 60 * 80 && !when; k++) { if (getenv("TRACE") && atoi(getenv("TRACE")) == a && k % (getenv("EVERY") ? atoi(getenv("EVERY")) : 30) == 0) for (int i = 0; i < HUNT; i++) { const PlayerState *w = P(zs[i]); float u, v, wx = 0, wz = 0, wu, wv; bigo_campus_uv(Q, w->x, w->z, &u, &v); int r = bigo_city_route(&C, w->x, w->y, w->z, ME->x, ME->y, ME->z, &wx, &wz); bigo_campus_uv(Q, wx, wz, &wu, &wv); if (getenv("NEAR")) for (int m = 0; m < CAMPUS_FOLK; m++) { const CampusFolk *f = &O.folk[m]; if (f->state != CAMPUS_GONE && hypotf(f->u - u, f->v - v) < 14 && fabsf(f->y - (w->y - G)) < 7) printf("        %d: state %d job %d at %.1f %.1f %.1f\n", m, f->state, f->job, f->u, f->v, f->y); }
                printf("   %5d #%d at %.1f %.1f %.1f yaw %.0f fwd %.2f str %.2f v %.2f %.2f route %d to %.1f %.1f\n", k, i, u, v, w->y - G, w->yaw, w->in_fwd, w->in_strafe, w->vx, w->vz, r, wu, wv); } ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE; for (int m = 0; m < CAMPUS_FOLK; m++) O.folk[m].state = CAMPUS_GONE; O.look_ms = t;      /* (nobody else to eat, and no guards) */
            witness_ai_alert_horde(&local_state, 0, 500.0f, t + 2000, t); play(0, 0); bigo_campus_at(Q, AT[a].u, AT[a].v, &ME->x, &ME->z);
            /* this one and no others: hungry ones bite each other. If the director sends it home it sets out again */
            for (int i = 0; i < HUNT; i++) { PlayerState *w = P(zs[i]); if (w->active && w->state != STATE_DEAD && hypotf(w->x - lx[i], w->z - lz[i]) < 9.0f) { lx[i] = w->x; lz[i] = w->z; continue; } lost++; zs[i] = witness_ai_spawn_zombie(&local_state, x + 5.0f * (float)i, G + 1.0f, z, t); if (zs[i] <= 0) zs[i] = 0; lx[i] = x + 5.0f * (float)i; lz[i] = z; }
            if (k % 10 == 0) for (int i = 1; i < MAX_CLIENTS; i++) if (P(i)->active && i != zs[0]) witness_ai_despawn_body(&local_state, i);
            for (int i = 0; i < HUNT; i++) if (zs[i] > 0 && P(zs[i])->active && P(zs[i])->state != STATE_DEAD) { float d = hypotf(P(zs[i])->x - ME->x, P(zs[i])->z - ME->z) + 3.0f * fabsf(P(zs[i])->y - ME->y); if (d < best) best = d; if (d < 7.0f && !when) when = k; } }
        CHECK(when, "%s: the nearest of them got to %.0f", AT[a].what, best); printf("   %-32s %s after %.0f s (%d set out again)\n", AT[a].what, when ? "found" : "NOT FOUND", (double)k * 0.016, lost);
        if (!when) for (int i = 0; i < HUNT; i++) { float u, v; bigo_campus_uv(Q, P(zs[i])->x, P(zs[i])->z, &u, &v); float wx = 0, wz = 0, wu, wv; const PlayerState *w = P(zs[i]); int r = bigo_city_route(&C, w->x, w->y, w->z, ME->x, ME->y, ME->z, &wx, &wz); bigo_campus_uv(Q, wx, wz, &wu, &wv); printf("      it is at %.1f, %.1f, %.1f, going %d to %.1f, %.1f, facing %.0f, %.2f forward, %.2f %.2f fast; you are at %.1f\n", u, v, w->y - G, r, wu, wv, w->yaw, w->in_fwd, w->vx, w->vz, ME->y - G); }
    }
    climber(); guards(); smock();
    /* and whoever they bite */
    nobody(); memset(&O, 0, sizeof O); clock_to(750); stand(480, 306, 0, 0); for (int f = 0; f < 60; f++) people_only(33); int were = O.here; float x, z; bigo_campus_at(Q, 500, 300, &x, &z); for (int k = 0; k < 6; k++) { int i = witness_ai_spawn_zombie(&local_state, x, G + 1.0f, z + 3.0f * (float)k, t); (void)i; }
    int ran = 0; for (int f = 0; f < 60 * 25; f++) { ME->health = 100; ME->state = STATE_ALIVE; play(0, 0); for (int k = 0; k < CAMPUS_FOLK; k++) ran += O.folk[k].state == CAMPUS_RUNS; }
    CHECK(were > 20 && ran > 200, "%d of them sat there and did not mind (%d)", were, ran); printf("   the refectory at noon: %d there, %d bitten, %d got up again\n", were, O.killed, O.turned);
}
/* the robot barista: E, and twenty-odd seconds later the coffee is yours; its moves and PARENA agree where things stand; it waits for people, gives when it is
 * shot, and does not lose count over it */
int barista_awake_s(void); int campus_shop_price(int); void bigo_barista_place(int, float *);
#define B R.barista
static float hand_at(const char *what) {      /* how far its hand is from where that thing is, by PARENA */
    float p[3], h[3]; for (int e = 0; e < 3; e++) h[e] = B.hand.o[e];
    if (!strcmp(what, "filter")) { bigo_barista_place(0, p); for (int e = 0; e < 3; e++) h[e] += B.hand.z[e] * 0.16f; }
    else if (!strcmp(what, "jug")) { bigo_barista_place(5, p); p[2] += 0.058f; for (int e = 0; e < 3; e++) h[e] += B.hand.z[e] * 0.075f; }
    else { bigo_barista_place(!strcmp(what, "rack") ? 4 : !strcmp(what, "tray") ? 1 : 6, p); p[2] += 0.055f; }
    return hypotf(hypotf(h[0] - p[0], h[1] - p[1]), h[2] - p[2]);
}
static void barista(int story) {
    printf("== the robot barista (%s) ==\n", story ? "STORY" : "ARCADE"); CHECK(bigo_barista_ready() && bigo_barista_policies() == 4, "its files: %d of its moves have the policy they were trained with", bigo_barista_policies()); if (!bigo_barista_ready()) return;
    float m[3] = { 1.33f, 0, 0 }, u, v, y; bigo_barista_spot(m, &u, &v, &y); clock_to(130); g_alone = 1; nobody(); memset(&B, 0, sizeof B); O.awake_ms = 0; if (story) R.story.money = 50;
    stand(u + 30.0f, v + 6.0f, 0, 0); for (int e = 0; e < 40; e++) play(0, 0); CHECK(B.on && !B.at, "it is not there (%d %d)", B.on, B.at); stand(u, v, 0, 0); play(0, 0); CHECK(B.at, "you are not before it");
    /* two o'clock in the morning: there is nobody, but it is there */
    CHECK(bigo_campus_use(&R, &local_state, t) == 2 && B.ordered, "it takes no order"); CHECK(!story || R.story.money == 50, "it is paid before there is anything"); int k = 0, was_have = 0, was_cup = 0; float worst = 0; const char *which = "";
    for (; k < 2600 && B.cup != BARISTA_CUP_OUT; k++) { play(0, 0); if (B.have != was_have) { const char *w = B.have == BARISTA_HAS_FILTER || was_have == BARISTA_HAS_FILTER ? "filter" : B.have == BARISTA_HAS_JUG || was_have == BARISTA_HAS_JUG ? "jug" : was_cup == BARISTA_CUP_NONE ? "rack" : B.cup == BARISTA_CUP_TRAY || was_cup == BARISTA_CUP_TRAY ? "tray" : "pass"; float d = hand_at(w); if (getenv("BARISTA")) printf("   %.1f s: hand %d to %d at the %s, %.0f mm off\n", (float)k * 0.016f, was_have, B.have, w, d * 1000.0f); if (d > worst) { worst = d; which = w; } was_have = B.have; } was_cup = B.cup; }
    CHECK(B.cup == BARISTA_CUP_OUT && B.made == 1, "no coffee after %.0f s", (float)k * 0.016f); CHECK(worst < 0.012f, "its hand is %.0f mm from the %s", worst * 1000.0f, which); CHECK(B.stops == 0, "it stopped %d times for somebody who stood at the bar", B.stops); printf("   a coffee in %.1f s; what it takes hold of is at most %.0f mm from where the rules have it\n", (float)k * 0.016f, worst * 1000.0f);
    if (story) { R.story.money = 2; CHECK(bigo_campus_use(&R, &local_state, t) == -1 && B.cup == BARISTA_CUP_OUT, "it gives credit"); R.story.money = 50; }
    CHECK(bigo_campus_use(&R, &local_state, t) == 1 && B.cup == BARISTA_CUP_NONE && !B.ordered, "you cannot take it"); CHECK(!story || R.story.money == 50 - campus_shop_price(1), "it cost %d", 50 - R.story.money); CHECK((int)(O.awake_ms - t) == barista_awake_s() * 1000, "awake for %d", (int)(O.awake_ms - t));
    if (!story) { g_alone = 0; return; }
    /* somebody behind the bar while it works: it stands still, and goes on when they have gone. And shot at */
    CHECK(bigo_campus_use(&R, &local_state, t) == 2, "no second one"); for (k = 0; k < 900 && !B.grind; k++) play(0, 0); CHECK(B.grind, "it does not grind"); float in[3] = { -0.30f, 0.70f, 0 }, x, z; bigo_barista_spot(in, &u, &v, &y); stand(u, v, 0, 0); for (k = 0; k < 30; k++) { bigo_campus_at(Q, u, v, &x, &z); ME->x = x; ME->z = z; play(0, 0); }
    int at = B.tick; (void)at; for (k = 0; k < 700 && !B.waits; k++) { ME->x = x; ME->z = z; play(0, 0); } CHECK(B.waits && B.stops > 0, "it runs into you"); at = B.tick; for (k = 0; k < 60; k++) { ME->x = x; ME->z = z; play(0, 0); } CHECK(B.tick == at, "it goes on, with you in the way (%d to %d)", at, B.tick);
    m[0] = 1.33f; m[1] = 0; bigo_barista_spot(m, &u, &v, &y); stand(u, v, 0, 0); for (k = 0; k < 200; k++) play(0, 0); CHECK(!B.waits && B.tick > at, "it does not go on (%d, %d)", at, B.tick);
    float a[3], b[3], h[3], l = 0, off = 0; bigo_barista_spot(B.link[3].o, &a[0], &a[2], &a[1]); bigo_campus_at(Q, a[0], a[2], &b[0], &b[2]); b[1] = G + a[1]; h[0] = b[0] - ME->x; h[1] = b[1] - (ME->y + 2.59f); h[2] = b[2] - ME->z; l = sqrtf(h[0] * h[0] + h[1] * h[1] + h[2] * h[2]); at = B.tick;
    for (int e = 0; e < 3; e++) CHECK(bigo_barista_shot(&R, &C, ME->x, ME->y + 2.59f, ME->z, h[0], h[1], h[2], 60.0f, 60, NULL, t), "the shot goes through it (%.1f away)", l); for (k = 0; k < 50; k++) { play(0, 0); if (B.off > off) off = B.off; } CHECK(B.hits == 3 && off > 0.02f && B.tick < at + 6, "three rounds move it %.0f mm, and it goes on from %d to %d", off * 1000.0f, at, B.tick);
    CHECK(!bigo_barista_shot(&R, &C, ME->x, ME->y + 2.59f, ME->z, 0, 1, 0, 60.0f, 60, NULL, t), "a shot at the ceiling meets it"); for (k = 0; k < 2600 && B.cup != BARISTA_CUP_OUT; k++) play(0, 0); CHECK(B.cup == BARISTA_CUP_OUT && B.off < 0.03f, "after that there is no coffee any more"); printf("   it stops for you; three rounds of a magnum move its hand %.0f mm, and there is coffee all the same\n", off * 1000.0f);
    /* out of sight it goes on in its head; back again it is where it should be */
    bigo_campus_use(&R, &local_state, t); bigo_campus_use(&R, &local_state, t); stand(296, 156, 28, 0); for (k = 0; k < 300; k++) play(0, 0); CHECK(!B.on, "its motors run for nobody"); at = B.made; for (k = 0; k < 2400 && B.made == at; k++) play(0, 0); CHECK(B.made > at, "nothing gets made when you are upstairs"); stand(u, v, 0, 0); for (k = 0; k < 30; k++) play(0, 0); CHECK(B.on && B.off < 0.03f && B.cup == BARISTA_CUP_OUT, "back again: %d, %.0f mm off, cup %d", B.on, B.off * 1000.0f, B.cup);
    /* and the others drink it too: noon, and you by the door */
    g_alone = 0; clock_to(420); B.ordered = 0; int had = B.served, sat = 0; stand(280, 58, 0, 90); for (k = 0; k < 9000 && !sat; k++) { people_only(33); if (k % 40 == 0) nobody(); for (int f = 0; f < CAMPUS_FOLK; f++) sat |= O.folk[f].cup && O.folk[f].state == CAMPUS_STAYS; } CHECK(B.served > had && sat, "none of the others gets a coffee (%d made, %d taken, guest %d)", B.made, B.served, B.guest); printf("   one of the others fetched theirs and sat down again after %.0f s\n", (float)k * 0.033f);
    g_alone = 0;
}
#undef B
/* the students who are somebody (bigo_campus_minds.c): a whole day of theirs, with you in the lobby */
char *stu_name(int); char *stu_subject(int); char *stu_need_word(int); int stu_wants_place(int, int, int, int);
static void students(void) {
    printf("== a day of the students ==\n"); nobody(); memset(&O, 0, sizeof O); clock_to(440); g_alone = 0; stand(300, 150, 0, 0);
    static const char *ACT[STU_ACTS] = { "stand", "lecture", "study", "eat", "coffee", "play", "dance", "look", "shelves", "rest", "friend", "home" }; const CampusPlace *all; bigo_campus_places(&all); int follow = getenv("FOLLOW") ? atoi(getenv("FOLLOW")) : -1, fa = -1, fp = -1, fl = -1;
    int spent[STU_ACTS] = { 0 }, here[24] = { 0 }, n_here[24] = { 0 }, stuck[CAMPUS_MINDS] = { 0 }, worst_stuck = 0, twice = 0, off = 0, wrong = 0, bad = 0, rode[CAMPUS_MINDS] = { 0 }, ate[CAMPUS_MINDS] = { 0 }, was_has[CAMPUS_MINDS] = { 0 }, was_lift[CAMPUS_MINDS] = { 0 }, over = 0, line_most = 0, waits = 0, stairs = 0, lonely = 0, ticks = 0, seen_phone = 0, seen_wave = 0, still = 0, walks = 0, side = 0; float lu[CAMPUS_MINDS], lv[CAMPUS_MINDS]; double worst = 0, sum = 0; long need[STU_NEEDS] = { 0 }; unsigned kinds_lift = 0;
    for (int f = 0; f < 30 * 60 * 17; f++) {
        if (f % 30 == 0) day_night_clock_tick(&local_state.story_clock, 1); ME->health = 100; ME->state = STATE_ALIVE; clock_t c0 = clock(); people_only(33); double ms = (double)(clock() - c0) * 1000.0 / CLOCKS_PER_SEC; sum += ms; if (ms > worst) worst = ms; int hour = O.minute / 60, n = 0, in[CAMPUS_LIFTS] = { 0 };
        for (int i = 0; i < CAMPUS_MINDS; i++) {
            const CampusMind *m = &O.mind[i]; const CampusFolk *q = &O.folk[CAMPUS_EXTRAS + i];
            if (i == follow && (m->act != fa || m->phase != fp || m->leg != fl)) { fa = m->act; fp = m->phase; fl = m->leg; printf("   %02d:%02d %s (%s, kind %d) %s phase %d leg %d at %.0f %.0f %.0f house %d storey %d; %s", O.minute / 60, O.minute % 60, stu_name(m->name), stu_subject(m->subject), m->kind, bigo_campus_doing(&O, i), m->phase, m->leg, q->u, q->v, q->y, m->h, m->s, m->with ? stu_name(O.mind[m->with - 1].name) : "-"); for (int k = 0; k < STU_NEEDS; k++) printf(" %s %d", stu_need_word(k), m->need[k]); printf("\n"); }
            if (q->state == CAMPUS_GONE) { stuck[i] = 0; continue; } n++; spent[m->phase == STU_TALK ? STU_FRIEND : m->act]++; for (int k = 0; k < STU_NEEDS; k++) need[k] += m->need[k]; ticks++;
            if (m->has && !was_has[i]) ate[i]++; was_has[i] = m->has; if (m->lift && !was_lift[i]) { rode[i]++; kinds_lift |= 1u << m->kind; } was_lift[i] = m->lift; if (m->lift) in[m->lift - 1]++; waits += m->leg == STU_LEG_WAIT && m->phase == STU_WAY; seen_phone += q->holds == 8; seen_wave += q->wave_ms && t - q->wave_ms < 900u; walks += q->state == CAMPUS_WALKS; still += q->state == CAMPUS_WALKS && (int)(q->hm.still_ms - t) > 0; side += fabsf(q->side) > 0.5f;
            if (m->leg == STU_LEG_RIDE && m->lift && (fabsf(q->y - O.lift[m->lift - 1].y) > 0.6f)) off++;
            if (q->state == CAMPUS_STAYS) { const CampusPlace *p = &all[q->place]; if (!stu_wants_place(m->act, p->kind, p->h, p->s) && m->act != STU_FRIEND && m->phase != STU_TALK) wrong++; }
            if (f % 15 == 0) { int walking = q->state == CAMPUS_WALKS || (q->state == CAMPUS_STANDS && m->phase == STU_WAY && m->leg == STU_LEG_NEW); if (walking && hypotf(q->u - lu[i], q->v - lv[i]) < 0.3f) { if (++stuck[i] > worst_stuck) worst_stuck = stuck[i]; if (stuck[i] == 24) { bad++; if (bad < 6) printf("   stuck: %s at %.1f %.1f %.1f, %s phase %d leg %d, to %d\n", stu_name(m->name), q->u, q->v, q->y, bigo_campus_doing(&O, i), m->phase, m->leg, m->node); if (bad < 6) printf("      fails %d stairs %d ready in %d, ways in %d, state %d, holds %d, bodys node %d, still %d\n", m->fails, m->stairs, (int)(m->ready - t), (int)(O.ways_ms - t), q->state, q->holds, bigo_campus_node(q->u, q->v, q->y), (int)(q->hm.still_ms - t)); } } else stuck[i] = 0; lu[i] = q->u; lv[i] = q->v; }
            for (int k = 0; k < STU_NEEDS; k++) if (m->need[k] >= 1000) over++;
            if (f % 30 == 0 && q->state == CAMPUS_STAYS) for (int j = 0; j < CAMPUS_FOLK; j++) if (j != CAMPUS_EXTRAS + i && O.folk[j].state == CAMPUS_STAYS && O.folk[j].place == q->place) twice++;
        }
        for (int k = 0; k < CAMPUS_LIFTS; k++) if (in[k] > line_most) line_most = in[k]; here[hour] += n; n_here[hour]++;
    }
    printf("   on the campus, by the hour:"); for (int h = 7; h < 24; h++) printf(" %d", n_here[h] ? here[h] / n_here[h] : 0); printf("\n   their time:"); long all_ = 0; for (int a = 0; a < STU_ACTS; a++) all_ += spent[a]; for (int a = 0; a < STU_ACTS; a++) printf(" %s %ld%%", ACT[a], spent[a] * 100L / all_); printf("\n   needs on average:"); for (int k = 0; k < STU_NEEDS; k++) printf(" %s %ld", stu_need_word(k), need[k] / ticks); printf(", full %d in 1000\n", (int)(over * 1000L / (ticks * STU_NEEDS)));
    int least = 99, most = 0, none = 0, nolift = 0; for (int i = 0; i < CAMPUS_MINDS; i++) { if (ate[i] < least) least = ate[i]; if (ate[i] > most) most = ate[i]; none += !ate[i]; nolift += !rode[i]; }
    printf("   %d served (%d to %d each), %d rides, %d games, %d dances, %d lectures, %d talks, %d came along; a frame %.2f ms, the longest %.1f\n", O.ate, least, most, O.lifted, O.played, O.danced, O.lectures, O.talked, O.joined, sum / (30 * 60 * 17), worst); printf("   at most %d in a lift, %d%% of the time waiting for one; %d never rode; walking %d%%, %d%% of it standing still, %d%% to one side; on the phone %d%%, waving %d\n", line_most, (int)(waits * 100L / all_), nolift, (int)(walks * 100L / all_), (int)(still * 100L / (walks + 1)), (int)(side * 100L / (walks + 1)), (int)(seen_phone * 100L / all_), seen_wave); (void)stairs; (void)lonely;
    CHECK(!twice, "two on one chair, %d times", twice); CHECK(!off, "somebody and their lift came apart, %d times", off); CHECK(!wrong, "%d did it in the wrong place", wrong); CHECK(!bad, "%d were stuck", bad);
    CHECK(none < 4 && O.ate > 120, "%d of them ate nothing all day (%d served)", none, O.ate); CHECK(O.lifted > 150 && nolift < 6, "%d rides, %d never rode", O.lifted, nolift); CHECK(O.played > 40 && O.lectures > 60 && O.talked > 40 && O.joined > 15 && O.danced > 10, "a dull day"); CHECK(line_most <= 4, "%d in one lift", line_most);
    CHECK(here[12] / n_here[12] > CAMPUS_MINDS * 8 / 10 && here[23] / (n_here[23] + 1) < CAMPUS_MINDS * 6 / 10, "the day has no shape"); CHECK(worst < 60 && sum / (30 * 60 * 17) < 3, "it takes too long"); CHECK(over * 1000L / (ticks * STU_NEEDS) < 60, "they go without");
}
/* and what comes between: you in their lift, a shot, one of them hurt, you gone for an hour, a night slept through */
static int about(void) { int n = 0; for (int i = 0; i < CAMPUS_MINDS; i++) { int st = O.folk[CAMPUS_EXTRAS + i].state; n += st != CAMPUS_GONE && st != CAMPUS_DOWN; } return n; }
static int scared(void) { int n = 0; for (int i = 0; i < CAMPUS_MINDS; i++) { int st = O.folk[CAMPUS_EXTRAS + i].state; n += st == CAMPUS_RUNS || st == CAMPUS_COWERS; } return n; }
static void between(void) {
    printf("== the students, and you ==\n"); nobody(); memset(&O, 0, sizeof O); clock_to(720); stand(300, 150, 0, 0); g_alone = 1; for (int f = 0; f < 300; f++) play(0, 0);
    int shared = 0, got = 0, apart = 0, left = 0;      /* into a lift one of them is in, and up with them */
    for (int f = 0; f < 60 * 400 && shared < 8; f++) {
        play(0, 0); int i = 0; for (; i < CAMPUS_MINDS; i++) { const CampusMind *m = &O.mind[i]; if (m->lift && m->leg == STU_LEG_RIDE && O.lift[m->lift - 1].open > 0.95f) break; } if (i == CAMPUS_MINDS) continue;
        int k = O.mind[i].lift - 1, hi = bigo_campus_house(bigo_campus_lift_house(k))->hi, to = O.mind[i].to == hi - 1 ? 0 : hi - 1; float u, v; int gate; bigo_campus_lift_at(k, &u, &v, &gate); stand(u, v, O.lift[k].y, 0); for (int e = 0; e < 4; e++) play(0, 0); if (O.riding != k + 1) continue;
        shared++; bigo_campus_lift_go(&R, k, to, t); int e = 0, there = 0, out = 0; for (; e < 60 * 40 && !(there && out); e++) { play(0, 0); if (fabsf(ME->y - G - O.lift[k].y) > 1.2f && O.riding == k + 1) apart++; if (!there && O.lift[k].at >= 0 && O.riding == k + 1 && O.lift[k].at != to) bigo_campus_lift_go(&R, k, to, t); there |= O.lift[k].at == to && O.lift[k].open > 0.9f; out |= O.mind[i].lift != k + 1; }
        got += there; left += out; stand(300, 150, 0, 0);
    }
    printf("   in %d lifts with one of them: you got there %d times, they got out %d times\n", shared, got, left); CHECK(shared >= 4 && got == shared && left == shared && apart < 6, "sharing a lift: %d, you %d, they %d, apart %d", shared, got, left, apart);
    nobody(); memset(&O, 0, sizeof O); clock_to(750); stand(300, 340, 0, 0); for (int f = 0; f < 30 * 20; f++) people_only(33); int had = about(), worst = 0; CHECK(had > CAMPUS_MINDS * 7 / 10, "%d at lunch", had);
    O.bang_ms = t; O.bang_u = 300; O.bang_v = 350; O.bang_y = 0; for (int f = 0; f < 30 * 6; f++) { people_only(33); if (scared() > worst) worst = scared(); } CHECK(worst > 2, "a shot, and %d ran", worst); for (int f = 0; f < 30 * 150; f++) people_only(33); CHECK(scared() == 0, "%d are still afraid", scared()); CHECK(about() > had / 2, "only %d are left", about()); printf("   a shot on the lawn: %d ran, %d are about again\n", worst, about());
    int k = -1; for (int i = 0; i < CAMPUS_MINDS && k < 0; i++) if (O.folk[CAMPUS_EXTRAS + i].state == CAMPUS_STAYS) k = i; CHECK(k >= 0, "nobody sits"); if (k >= 0) { bigo_campus_hurt(&R, &local_state, CAMPUS_EXTRAS + k, 500, 1, t); CHECK(O.folk[CAMPUS_EXTRAS + k].state == CAMPUS_DOWN, "not down"); for (int f = 0; f < 30 * 120; f++) people_only(33); CHECK(O.mind[k].phase == STU_AWAY, "back at once"); }
    int name = O.mind[5].name; bigo_campus_at(Q, 1400, 1400, &ME->x, &ME->z); for (int f = 0; f < 90; f++) people_only(33); CHECK(!O.on, "the campus goes on without you"); stand(300, 340, 0, 0); people_only(33); int again = about(), sat = 0; for (int i = 0; i < CAMPUS_MINDS; i++) sat += O.folk[CAMPUS_EXTRAS + i].state == CAMPUS_STAYS; CHECK(O.mind[5].name == name && again > CAMPUS_MINDS * 7 / 10 && sat > CAMPUS_MINDS / 4, "you come back: %d about, %d at something", again, sat);
    clock_to(190); people_only(33); int night = about(); clock_to(760); people_only(33); CHECK(night < CAMPUS_MINDS / 4 && about() > CAMPUS_MINDS * 7 / 10, "%d at three in the morning, %d at noon", night, about()); printf("   back after a while: %d about, %d of them at something; three in the morning %d, the next noon %d\n", again, sat, night, about()); g_alone = 0;
}
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0); begin(1, 0, 0); CHECK(Q != NULL, "STORY has no university"); if (!Q) return 1;
    if (getenv("STOPS")) { const CampusPlace *all; int n = bigo_campus_places(&all); for (int k = 0; k < n; k++) if (all[k].kind == CAMPUS_AT_COUNTER) { float a = all[k].yaw * 0.0174533f; printf("STOP %d %d %d %.0f,%.0f,%.0f,%.0f\n", all[k].h, all[k].s, all[k].digit, all[k].u + 21.0f * sinf(a), all[k].v + 21.0f * cosf(a), all[k].y, all[k].yaw); } return 0; }
    if (getenv("CLIMBER")) { climber(); return 0; } if (getenv("TRACE") && !getenv("HUNTS")) { hunted(); return 0; } if (getenv("GOLD")) { counters(); return 0; } if (getenv("ARCADE")) goto arcade; if (getenv("BARISTA")) { barista(1); begin(0, 7919u, 4); if (Q) barista(0); printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail != 0; } if (getenv("LIFTS")) { lifts(); return 0; } if (getenv("STUDENTS") || getenv("FOLLOW")) { if (!getenv("BETWEEN")) students(); between(); printf("%d checks, %d failed\n", g_checks, g_fail); return g_fail != 0; } if (getenv("GUARDS")) { guards(); return 0; } if (getenv("HUNTS")) { for (int k = atoi(getenv("HUNTS")); k > 0; k--) hunted(); return 0; } if (getenv("SIDE")) { float from[4][3] = { { 296, 148, 0 }, { 296, 156, 0 }, { 296, 136, 0 }, { 320, 140, 0 } }; g_alone = 1; for (int k = 0; k < 4; k++) { stand(from[k][0], from[k][1], 0, 0); float x, z, a, b; bigo_campus_at(Q, 308, from[k][1], &x, &z); for (int e = 0; e < 90; e++) { play(1, atan2f(-(x - ME->x), -(z - ME->z)) * 57.29578f); if (e % 15 == 0) { bigo_campus_uv(Q, ME->x, ME->z, &a, &b); printf("   from %.0f %.0f: at %.1f %.1f %.1f\n", from[k][0], from[k][1], a, b, ME->y - G); } } } return 0; }
    if (!getenv("RIDE")) hours(); lifts(); counters(); barista(1); students(); between(); hunted();
    arcade: printf("== ARCADE ==\n"); for (unsigned s = 1; s < 30; s++) { begin(0, s * 7919u, 4); if (Q && Q->turn) break; } CHECK(Q != NULL, "no city with one"); if (Q) { printf("   it lies turned %d\n", Q->turn); lifts(); barista(0); }
    printf("bigo_campus_life_test: %d checks, %d failed\n", g_checks, g_fail); return g_fail != 0;
}
