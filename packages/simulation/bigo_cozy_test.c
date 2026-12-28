/* bigo_cozy_test.c -- `make test-bigo-cozy`: SNUGPIT, headless.
 *
 * Founder 2026-12-28 (docs2/specs/BIGO_COZY.md). What PARENA's numbers promise; then you on the haven through the real local_update: every kind
 * of thing there is to do there, once; weeks of it, played by somebody diligent, to see that the village gets built; what is kept; and that
 * nobody and nothing gets hurt. `./bin/bigo_cozy_test say` tells how the weeks went. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "../world/bigo_lots.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_water.h"
#include "../world/bigo_isles.h"
#include "witness_ai.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
int story_city(void); int bigo_director_kill_memory_ms(void);
int snug_goods(void); int snug_first_made(void); char *snug_good_name(int); int snug_good_price(int); int snug_recipe(int, int); int snug_try_pct(int, int, int); int snug_fine_pct(int, int, int, int, int); int snug_may_try(int, int); int snug_day_craft(int);
int snug_rock(int, int); int snug_fish(int, int, int); int snug_tree_gives(int, int); int snug_rock_pct(int, int, int); int snug_sell(int, int, int, int, int); int snug_buys(void); int snug_buy_good(int); int snug_buy_price(int); int snug_want(int, int, int); int snug_thanks(int, int);
int snug_project_needs(int, int); int snug_project_friends(int); int snug_favourite(int, int); int snug_order_pay(int, int, int); int snug_crop_good(int); int snug_lies(int, int); char *snug_line(int, int); int snug_lines(void); char *snug_folk_name(int);
static int g_fail, g_checks, g_say;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static CustomLevelData L; static BigoCity C; static BigoRun R; static unsigned t = 1000;
#define ME (&local_state.players[0])
#define Z R.cozy

static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_stand_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { return bigo_city_route(&C, fx, fy, fz, tx, ME->y, tz, wx, wz); }
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { (void)now_ms; PlayerState *p = &s->players[slot]; p->health -= amount; if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; } }
static void at(float x, float z) {
    static float f[12][LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX];
    bigo_city_build_at(&C, &L, x, z);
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
static void begin(const char *saved) {
    t += 200000u; srand(3); local_init_match(1, MODE_ZOMBIES); bigo_city_init_kind(&C, (unsigned)story_city(), BIGO_KIND_CLASSIC);
    g_level_no_auto_traffic = 1; for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    BigoIsle q; CHECK(bigo_cozy_home(&C, &q), "STORY's city has no haven at (0, 0)"); at(q.x, q.z);
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE; local_state.story_phase = STORY_PHASE_PLAYING; phys_respawn(ME, t);
    witness_ai_reset(5u, t); witness_ai_set_map_hook(map_cb); witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb); witness_ai_set_kill_memory_ms((unsigned)bigo_director_kill_memory_ms());
    bigo_run_start(&R, C.seed, t, 0, damage_hook); CHECK(bigo_cozy_start(&R, &local_state, &C, saved, t), "it did not start"); at(ME->x, ME->z);
    bigo_sea_begin(&R, &C); phys_set_water_hook(bigo_sea_body); phys_set_boat_hook(bigo_sea_boat); phys_set_vessel_hooks(bigo_fleet_door, bigo_fleet_seat, bigo_fleet_step_out, bigo_fleet_hull);
}
static void tick(float fwd, float yaw) {
    ME->in_drive_fwd = ME->in_vehicle ? fwd : 0; ME->in_drive_steer = 0;
    t += 16; if (!bigo_run_paused(&R)) local_update(fwd, 0, yaw, 0, 0, WPN_KNIFE, 0, 0, 0, 0, 0, 0, NULL, t);
    bigo_run_tick(&R, &local_state, &C, t);
}
static void wait(int ms) { for (int k = 0; k < ms; k += 16) tick(0, ME->yaw); }
static void put(float x, float y, float z, float lx, float lz) { ME->x = x; ME->y = y + 0.4f; ME->z = z; ME->vx = ME->vy = ME->vz = 0; ME->yaw = atan2f(x - lx, z - lz) * 57.29578f; ME->on_ground = 1; Z.sitting = Z.line = Z.work = 0; }
/* before (x, z), looking at it, a little off */
static void before(float x, float z, float off) {
    float cx = Z.home.x, cz = Z.home.z, dx = cx - x, dz = cz - z, l = sqrtf(dx * dx + dz * dz) + 0.01f, y; dx /= l; dz /= l; x += 0; y = bigo_isle_land(&C, x + dx * off, z + dz * off);
    if (bigo_isle_hall(&Z.home, x + dx * off, Z.home.pad[0].y + 1.0f, z + dz * off)) y = Z.home.pad[0].y + 0.3f; if (x > Z.home.jx0 && x < Z.home.jx1 && fabsf(z - Z.home.jz) < 6.0f) y = Z.home.jy;
    put(x + dx * off, y, z + dz * off, x, z); wait(200);
}
static int count(int kind) { int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += local_state.players[i].active && local_state.players[i].state != STATE_DEAD && bigo_run_target_kind(&local_state, i) == kind; return n; }
static int row_of(int kind, int id) { SnugRow q[SNUG_ROWS_MAX]; int n = bigo_cozy_rows(&Z, q, SNUG_ROWS_MAX); for (int k = 0; k < n; k++) if (q[k].id == id && q[k].kind == kind) return k; return -1; }

/* ---- the numbers ------------------------------------------------------------------------------------------------------------------------- */
static void rules(void) {
    CHECK(snug_goods() == SNUG_GOODS && snug_first_made() == SNUG_MADE, "the header's numbers are not PARENA's");
    int from[SNUG_GOODS] = { 0 };      /* where each comes from without making it */
    for (int q = 0; q < BIGO_ISLES; q++) { for (int n = 0; n < 100; n++) { from[snug_rock(q, n)] = 1; from[snug_fish(q, 0, n)] = from[snug_fish(q, 1, n)] = 1; } static const int W[7] = { 1, 0, 2, 3, 4, 5, 6 }; for (int k = 0; k < 7; k++) if (snug_lies(q, k)) from[W[k]] = 1; }
    for (int k = 1; k < 6; k++) for (int n = 0; n < 100; n++) from[snug_tree_gives(k, n)] = 1;
    for (int k = 0; k < 3; k++) from[snug_crop_good(k)] = 1; for (int k = 0; k < snug_buys(); k++) from[snug_buy_good(k)] = 1; from[32] = from[30] = 1;      /* the X; Clover, and the bees */
    for (int g = 0; g < SNUG_MADE; g++) CHECK(from[g], "%s is nowhere", snug_good_name(g));
    for (int g = 0; g < SNUG_GOODS; g++) { CHECK(snug_good_price(g) > 0 && strcmp(snug_good_name(g), "NOTHING"), "good %d has no price or no name", g); for (int j = 0; j < g; j++) CHECK(strcmp(snug_good_name(g), snug_good_name(j)), "two %s", snug_good_name(g)); }
    int craft[SNUG_SKILLS] = { 0 }, can[SNUG_GOODS]; memcpy(can, from, sizeof can);
    for (int pass = 0; pass < 6; pass++) for (int q = 0; q < SNUG_GOODS - SNUG_MADE; q++) { int ok = 1; for (int k = 0; k < 3; k++) { int g = snug_recipe(q, 3 + 2 * k); if (g >= 0 && !can[g]) ok = 0; } if (ok) can[SNUG_MADE + q] = 1; }
    for (int q = 0; q < SNUG_GOODS - SNUG_MADE; q++) {
        int in = 0, g = SNUG_MADE + q, hard = snug_recipe(q, 1); craft[snug_recipe(q, 0)]++;
        for (int k = 0; k < 3; k++) { int a = snug_recipe(q, 3 + 2 * k), n = snug_recipe(q, 4 + 2 * k); CHECK(a < SNUG_GOODS && a != g && (a < 0) == (n == 0), "%s is made of nonsense", snug_good_name(g)); if (a >= 0) in += n * snug_good_price(a); if (a >= SNUG_MADE) CHECK(snug_recipe(a - SNUG_MADE, 0) != snug_recipe(q, 0) || snug_recipe(a - SNUG_MADE, 1) <= hard, "%s wants %s, which is harder", snug_good_name(g), snug_good_name(a)); }
        CHECK(snug_good_price(g) * snug_recipe(q, 2) > in, "%s is worth %d and takes %d", snug_good_name(g), snug_good_price(g) * snug_recipe(q, 2), in); CHECK(can[g], "nobody can ever make %s", snug_good_name(g)); CHECK(hard >= 0 && hard <= 88, "%s: %d", snug_good_name(g), hard);
    }
    for (int k = SNUG_WOODWORK; k < SNUG_SKILLS; k++) {      /* each trade begins at nothing and has a next step at every level up to its last */
        int have = 0; for (;;) { int next = -1; for (int q = 0; q < SNUG_GOODS - SNUG_MADE; q++) if (snug_recipe(q, 0) == k && snug_recipe(q, 1) > have && (next < 0 || snug_recipe(q, 1) < next)) next = snug_recipe(q, 1); if (next < 0) break; CHECK(next - have <= 25, "trade %d: nothing between %d and %d", k, have, next); have = next; }
        CHECK(craft[k] >= 4, "trade %d has %d things", k, craft[k]); int easy = 0; for (int q = 0; q < SNUG_GOODS - SNUG_MADE; q++) easy += snug_recipe(q, 0) == k && snug_may_try(0, snug_recipe(q, 1)); CHECK(easy >= 1, "trade %d: nothing a beginner may try", k);
    }
    /* no money from nothing: what Mabel sells she never buys back for more, nor does anybody */
    for (int k = 0; k < snug_buys(); k++) for (int town = 0; town < 2; town++) CHECK(snug_sell(snug_buy_good(k), town, 0, 1, 0) < snug_buy_price(k), "buy %s and sell it again", snug_good_name(snug_buy_good(k)));
    for (int g = 0; g < SNUG_GOODS; g++) { int was = 1 << 30; for (int n = 0; n < 40; n++) { int v = snug_sell(g, 0, n, 0, 0); CHECK(v >= 1 && v <= was, "%s fetches %d after %d", snug_good_name(g), v, n); was = v; } CHECK(snug_sell(g, 0, 0, 0, 1) >= snug_sell(g, 0, 0, 0, 0), "FINE is worth less"); CHECK(snug_sell(g, 1, 0, 0, 0) >= snug_sell(g, 0, 0, 0, 0), "the city pays less"); CHECK(snug_order_pay(g, 1, 0) > snug_sell(g, 0, 0, 0, 0), "an order pays less than the counter"); }
    for (int s = 0; s <= 1000; s += 50) for (int h = 0; h <= 90; h += 5) for (int d = 0; d < 2; d++) { int p = snug_try_pct(s, h, d), f = snug_fine_pct(s, h, d, 40, 1000), m = snug_rock_pct(s, 2, h); CHECK(p >= 30 && p <= 100 && f >= 0 && f <= 60 && m >= 5 && m <= 95, "out of bounds at %d/%d", s, h); }
    int week[8] = { 0 }; for (int d = 1; d <= 7; d++) { int k = snug_day_craft(d); CHECK(k == -1 || (k >= SNUG_WOODWORK && k < SNUG_SKILLS), "day %d is for %d", d, k); if (k >= 0) week[k - SNUG_WOODWORK]++; CHECK(snug_day_craft(d + 7) == k, "a week has seven days"); } for (int k = 0; k < 6; k++) CHECK(week[k] == 1, "a trade without a day");
    for (int i = 0; i < SNUG_FOLK; i++) for (int n = 0; n < 60; n++) { int g = snug_want(i, 0, n), b = snug_want(i, 9, n); CHECK(from[g], "%s wants %s of a stranger", snug_folk_name(i), snug_good_name(g)); CHECK(can[b] && b < SNUG_GOODS, "%s wants what there is not", snug_folk_name(i)); CHECK(snug_thanks(i, n) >= 0 && snug_thanks(i, n) < SNUG_GOODS, "thanks"); }
    for (int i = 0; i < SNUG_FOLK; i++) for (int k = 0; k < snug_lines(); k++) CHECK(strlen(snug_line(i, k)) < 200, "%s goes on and on", snug_folk_name(i));
    for (int p = 0; p < SNUG_PROJECTS; p++) { for (int k = 0; k < 3; k++) CHECK(can[snug_project_needs(p, 2 * k)] && snug_project_needs(p, 2 * k + 1) > 0, "project %d wants nonsense", p); if (p) CHECK(snug_project_friends(p) > snug_project_friends(p - 1), "project %d", p); }
}

/* ---- once round the island ---------------------------------------------------------------------------------------------------------------------- */
static void once(void) {
    float x, y, z; begin(NULL); CHECK(R.phase == BIGO_PHASE_PLAY && Z.day == 1 && Z.act == 0, "the first morning"); wait(400);
    CHECK(R.isles.at && R.isles.a == 0 && R.isles.b == 0, "you did not wake up on the haven"); CHECK(Z.act == SNUG_DO_SLEEP, "you woke somewhere else than your bed (%d: %s) at %.1f %.1f %.1f", Z.act, Z.say, ME->x, ME->y, ME->z);
    CHECK(Z.trees >= 3 && Z.stones >= 3 && Z.lies >= 25, "%d trees, %d stones, %d things on the ground", Z.trees, Z.stones, Z.lies);
    bigo_cozy_use(&R, &local_state, t); CHECK(!Z.asleep_ms, "asleep in the morning");
    for (int k = 0; k < Z.lies; k++) { CHECK(bigo_isle_on(&C, Z.lie[k].x, Z.lie[k].z) != NULL || Z.lie[k].y > -0.5f, "%s in the sea", snug_good_name(Z.lie[k].good)); }
    /* one of each that lies about */
    for (int kind = 0; kind < 7; kind++) for (int k = 0; k < Z.lies; k++) if (Z.lie[k].kind == kind && !Z.lie[k].gone) { int g = Z.lie[k].good, had = bigo_cozy_total(&Z, g); before(Z.lie[k].x, Z.lie[k].z, 2.0f); CHECK(Z.act == SNUG_DO_TAKE, "%s: E would %d (%s)", snug_good_name(g), Z.act, Z.say); int which = Z.lie[Z.act_k].good; had = bigo_cozy_total(&Z, which); bigo_cozy_use(&R, &local_state, t); CHECK(bigo_cozy_total(&Z, which) > had, "%s did not come along", snug_good_name(which)); break; }
    /* a dandelion, kicked; a tree, hugged, and asked for something */
    for (int k = 0; k < Z.lies; k++) if (Z.lie[k].kind == 0 && !Z.lie[k].gone) { before(Z.lie[k].x, Z.lie[k].z, 2.0f); int was = Z.snug; CHECK(Z.kindly == SNUG_KIND_KICK, "Q would %d", Z.kindly); bigo_cozy_kind(&R, &local_state, t); CHECK(Z.snug > was, "a kick is not snug"); break; }
    before(Z.tree[0].x, Z.tree[0].z, 2.6f); CHECK(Z.act == SNUG_DO_TREE && Z.kindly == SNUG_KIND_HUG, "at a tree: E %d (%s), Q %d", Z.act, Z.say, Z.kindly);
    { int was = Z.snug, hugs = Z.hugs; bigo_cozy_kind(&R, &local_state, t); CHECK(Z.snug > was && Z.hugs == hugs + 1, "a hug is not snug"); bigo_cozy_kind(&R, &local_state, t); CHECK(Z.hugs == hugs + 1, "it is still blushing"); }
    { int had = bigo_cozy_total(&Z, 7) + bigo_cozy_total(&Z, 8) + bigo_cozy_total(&Z, 9) + bigo_cozy_total(&Z, 10) + bigo_cozy_total(&Z, 11) + bigo_cozy_total(&Z, 2); bigo_cozy_use(&R, &local_state, t); CHECK(Z.work == SNUG_DO_TREE, "not at it"); wait(1200); CHECK(!Z.work && bigo_cozy_total(&Z, 7) + bigo_cozy_total(&Z, 8) + bigo_cozy_total(&Z, 9) + bigo_cozy_total(&Z, 10) + bigo_cozy_total(&Z, 11) + bigo_cozy_total(&Z, 2) > had, "the tree gave nothing"); wait(64); bigo_cozy_use(&R, &local_state, t); wait(1200); CHECK(Z.tree[0].gone && Z.act != SNUG_DO_TREE, "a tree that never ends"); }
    /* walk off in the middle of it */
    before(Z.stone[0].x, Z.stone[0].z, 2.4f + Z.stone[0].size); if (Z.act == SNUG_DO_STONE) { bigo_cozy_use(&R, &local_state, t); wait(100); before(Z.home.x, Z.home.z + 5, 0); CHECK(!Z.work, "digging from afar"); } else CHECK(0, "at a stone: E %d (%s)", Z.act, Z.say);
    before(Z.stone[0].x, Z.stone[0].z, 2.4f + Z.stone[0].size); { int s = Z.skill[SNUG_MINING]; bigo_cozy_use(&R, &local_state, t); wait(1300); CHECK(Z.skill[SNUG_MINING] > s && Z.got >= 0, "a stone teaches nothing"); }
    /* the garden: plant, water, sleep, pick */
    bigo_cozy_bed(&Z.home, 2, &x, &y, &z); before(x, z, 2.0f); CHECK(Z.act == SNUG_DO_PLANT && Z.kindly == SNUG_KIND_CROP, "at a bed: E %d (%s), Q %d", Z.act, Z.say, Z.kindly); { int k = Z.act_k; bigo_cozy_use(&R, &local_state, t); wait(64); CHECK(Z.act == SNUG_DO_WATER && Z.act_k == k, "E %d (%s)", Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); wait(900); CHECK(Z.bed[k].wet, "it is dry"); }
    /* everybody, and everywhere there is something to press */
    for (int i = 0; i < SNUG_FOLK; i++) { before(Z.folk[i].x, Z.folk[i].z, 3.0f); CHECK((Z.act == SNUG_DO_TALK || Z.act == SNUG_DO_GIVE) && Z.act_k == i, "at %s: E %d %d (%s)", snug_folk_name(i), Z.act, Z.act_k, Z.say); bigo_cozy_use(&R, &local_state, t); CHECK(Z.met[i] && Z.speaker == 1 + i && Z.words[0], "%s says nothing", snug_folk_name(i)); wait(32);
        Z.have[Z.want[i]][0] += 10; wait(32); CHECK(Z.act == SNUG_DO_GIVE, "%s will not have it", snug_folk_name(i)); int h = Z.hearts[i], n = bigo_cozy_total(&Z, Z.want[i]); bigo_cozy_use(&R, &local_state, t); CHECK(Z.hearts[i] == h + 1 && Z.want_done[i], "%s is no fonder of you (%d)", snug_folk_name(i), n); wait(32); CHECK(Z.act == SNUG_DO_TALK, "twice in a day"); }
    static const int SPOT[5] = { SNUG_SPOT_BENCH, SNUG_SPOT_POT, SNUG_SPOT_COUNTER, SNUG_SPOT_ORDERS, SNUG_SPOT_PLANS }, DOES[5] = { SNUG_DO_BENCH, SNUG_DO_POT, SNUG_DO_COUNTER, SNUG_DO_ORDERS, SNUG_DO_PLANS }, MENU[5] = { SNUG_MENU_BENCH, SNUG_MENU_POT, SNUG_MENU_COUNTER, SNUG_MENU_ORDERS, SNUG_MENU_PLANS };
    for (int k = 0; k < 5; k++) { bigo_cozy_spot(&Z.home, SPOT[k], &x, &y, &z); before(x, z, 4.0f); CHECK(Z.act == DOES[k], "at spot %d: E %d (%s)", k, Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); CHECK(R.phase == BIGO_PHASE_SNUG && Z.menu == MENU[k] && bigo_run_paused(&R), "spot %d opened nothing", k);
        int n = 0; SnugRow q[SNUG_ROWS_MAX]; for (int p = 0; p < bigo_cozy_pages(Z.menu); p++) { int m = bigo_cozy_rows(&Z, q, SNUG_ROWS_MAX); n += m; for (int j = 0; j < m + 2; j++) bigo_cozy_move(&R, 1, 0); CHECK(Z.sel >= 0 && Z.sel < (m ? m : 1), "off the list"); bigo_cozy_move(&R, 0, 1); } CHECK(n > 0, "menu %d is empty", MENU[k]); bigo_cozy_close(&R, t); CHECK(!bigo_run_paused(&R), "it does not close"); wait(32); }
    /* the seat, the bag */
    bigo_cozy_spot(&Z.home, SNUG_SPOT_SEAT, &x, &y, &z); put(x, y, z, Z.home.fx, Z.home.fz); wait(64); CHECK(Z.act == SNUG_DO_SIT, "at the fire: E %d (%s)", Z.act, Z.say); { Z.snug = 300; bigo_cozy_use(&R, &local_state, t); wait(5000); CHECK(Z.snug > 340 && Z.act == SNUG_DO_RISE, "the fire is cold (%d)", Z.snug); bigo_cozy_use(&R, &local_state, t); }
    bigo_cozy_bag(&R, t); CHECK(Z.menu == SNUG_MENU_BAG, "no bag"); bigo_cozy_bag(&R, t); CHECK(R.phase == BIGO_PHASE_PLAY, "the bag stays open");
    /* the X */
    { int trinkets = bigo_cozy_total(&Z, 32), cash = Z.money; put(R.isles.x, R.isles.y, R.isles.z, R.isles.x, R.isles.z + 4); wait(200); CHECK(Z.act == SNUG_DO_DIG, "on the X: E %d (%s)", Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); wait(3200); CHECK(bigo_cozy_total(&Z, 32) > trinkets && Z.money > cash && !R.isles.crew, "the X: %d trinkets, $%d, %d of a crew", bigo_cozy_total(&Z, 32), Z.money, R.isles.crew); wait(3000); CHECK(!count(1), "its crew got up"); }
    /* fishing, off the end of the jetty */
    { put(Z.home.jx0 + 3.0f, Z.home.jy, Z.home.jz, Z.home.jx0 - 40.0f, Z.home.jz); wait(300); CHECK(Z.act == SNUG_DO_CAST, "at the end of the jetty: E %d (%s) %.1f", Z.act, Z.say, ME->y); int fish = 0;
      for (int tries = 0; tries < 12 && !fish; tries++) { bigo_cozy_use(&R, &local_state, t); int ms = 0; for (; ms < 20000 && Z.line != SNUG_FLOAT_BITES; ms += 16) tick(0, ME->yaw); CHECK(ms < 9000, "nothing bites"); wait(200); CHECK(Z.act == SNUG_DO_PULL, "E %d", Z.act); bigo_cozy_use(&R, &local_state, t); for (int g = 21; g <= 26; g++) fish += bigo_cozy_total(&Z, g) && Z.caught_ms; wait(32); }
      CHECK(fish, "twelve bites and no fish"); bigo_cozy_use(&R, &local_state, t); int ms = 0; for (; ms < 20000 && Z.line != SNUG_FLOAT_BITES; ms += 16) tick(0, ME->yaw); for (ms = 0; ms < 9000 && Z.line == SNUG_FLOAT_BITES; ms += 16) tick(0, ME->yaw); CHECK(Z.line == SNUG_FLOAT_WAITS, "the line came in by itself"); }
    /* to bed. It stays late until then */
    day_night_clock_tick(&local_state.story_clock, (26 * 60 + 5 - day_night_clock_minute_of_day(&local_state.story_clock)) % 1440); wait(3000); CHECK(day_night_clock_minute_of_day(&local_state.story_clock) == 120, "it is %d", day_night_clock_minute_of_day(&local_state.story_clock));
    { float d = 0; for (int i = 0; i < SNUG_FOLK; i++) { float e = hypotf(Z.folk[i].x - Z.home.fx, Z.folk[i].z - Z.home.fz); if (e > d) d = e; } (void)d; }
    bigo_cozy_spot(&Z.home, SNUG_SPOT_BED, &x, &y, &z); put(x, y, z, x + 1, z); wait(64); bigo_cozy_use(&R, &local_state, t); CHECK(Z.asleep_ms, "not asleep: E %d (%s)", Z.act, Z.say); wait(3000); CHECK(Z.day == 2 && !Z.asleep_ms && day_night_clock_minute_of_day(&local_state.story_clock) / 60 == 6, "day %d, %d minutes", Z.day, day_night_clock_minute_of_day(&local_state.story_clock));
    int ripe = -1; for (int k = 0; k < SNUG_BEDS; k++) if (Z.bed[k].crop && Z.bed[k].nights >= 1) ripe = k; CHECK(ripe >= 0, "nothing grew"); if (ripe >= 0) { bigo_cozy_bed(&Z.home, ripe, &x, &y, &z); before(x, z, 1.5f); int had = bigo_cozy_total(&Z, 27); CHECK(Z.act == SNUG_DO_PICK, "a ripe bed: E %d (%s)", Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); CHECK(bigo_cozy_total(&Z, 27) > had, "no strawberries"); }
    /* the evening: everybody comes to the fire, out of the hall and off the jetty */
    day_night_clock_tick(&local_state.story_clock, (19 * 60 - day_night_clock_minute_of_day(&local_state.story_clock) + 1440) % 1440); put(Z.home.x + 90, 9, Z.home.z, 0, 0); wait(45000);
    for (int i = 0; i < SNUG_FOLK; i++) CHECK(hypotf(Z.folk[i].x - Z.home.fx, Z.folk[i].z - Z.home.fz) < 15.5f, "%s is still %.0f from the fire", snug_folk_name(i), hypotf(Z.folk[i].x - Z.home.fx, Z.folk[i].z - Z.home.fz));
}

/* ---- the bench ------------------------------------------------------------------------------------------------------------------------------------------ */
static void bench(void) {
    begin(NULL); wait(100); int total = 0, wins = 0;
    for (int q = 0; q < SNUG_GOODS - SNUG_MADE; q++) {
        int trade = snug_recipe(q, 0), hard = snug_recipe(q, 1), g = SNUG_MADE + q; memset(Z.have, 0, sizeof Z.have); Z.skill[trade] = hard > 12 ? hard * 10 - 130 : 0;
        Z.menu = trade == SNUG_COOKING || trade == SNUG_APOTHECARY ? SNUG_MENU_POT : SNUG_MENU_BENCH; R.phase = BIGO_PHASE_SNUG; for (Z.page = 0; Z.page < 4; Z.page++) if ((Z.sel = row_of(0, q)) >= 0) break; CHECK(Z.sel >= 0, "%s is on no page", snug_good_name(g));
        int sel = Z.sel; CHECK(bigo_cozy_do(&R, &local_state, 0, t) == -1 && !bigo_cozy_total(&Z, g), "%s out of nothing", snug_good_name(g)); if (hard > 12) CHECK(strstr(Z.note, "BEYOND"), "%s: %s", snug_good_name(g), Z.note);
        for (int k = 0; k < 3; k++) if (snug_recipe(q, 3 + 2 * k) >= 0) Z.have[snug_recipe(q, 3 + 2 * k)][k & 1] += snug_recipe(q, 4 + 2 * k); Z.skill[trade] = hard * 10; int in = 0, before_ = 0; for (int j = 0; j < SNUG_GOODS; j++) before_ += bigo_cozy_total(&Z, j); CHECK(bigo_cozy_can(&Z, q) == 1, "%s: %d times", snug_good_name(g), bigo_cozy_can(&Z, q));
        for (int tries = 0; tries < 60; tries++) {
            int s = Z.skill[trade]; Z.sel = sel; int got = bigo_cozy_do(&R, &local_state, 0, t); total++; CHECK(got >= 0, "%s: %s", snug_good_name(g), Z.note); CHECK(Z.skill[trade] > s, "%s teaches nothing", snug_good_name(g)); in = 0; for (int j = 0; j < SNUG_GOODS; j++) in += bigo_cozy_total(&Z, j);
            if (got == 1) { wins++; CHECK(bigo_cozy_total(&Z, g) == snug_recipe(q, 2) && in == snug_recipe(q, 2), "%s: %d left, %d made", snug_good_name(g), in, bigo_cozy_total(&Z, g)); break; } CHECK(in == before_, "%s: a try cost something", snug_good_name(g));
        }
        CHECK(bigo_cozy_total(&Z, g) > 0, "%s: sixty tries", snug_good_name(g));
    }
    CHECK(wins == SNUG_GOODS - SNUG_MADE && total < 2 * wins, "%d tries for %d things", total, wins);
    /* the counter: one, all, and what they pay for the tenth */
    memset(Z.have, 0, sizeof Z.have); memset(Z.sold, 0, sizeof Z.sold); Z.have[52][0] = 10; Z.have[52][1] = 1; Z.menu = SNUG_MENU_COUNTER; Z.page = 0; Z.sel = row_of(0, 52); R.phase = BIGO_PHASE_SNUG; int cash = Z.money, one = bigo_cozy_price(&R, 52, 0), fine = bigo_cozy_price(&R, 52, 1);
    CHECK(fine >= 2 * one - 1, "FINE fetches %d, plain %d", fine, one); CHECK(bigo_cozy_do(&R, &local_state, 0, t) == 1 && Z.money == cash + fine && Z.have[52][1] == 0, "sold the wrong one"); cash = Z.money; Z.sel = 0; bigo_cozy_do(&R, &local_state, 1, t); CHECK(!bigo_cozy_total(&Z, 52) && Z.money - cash > 5 * one && Z.money - cash < 10 * one, "ten of them: $%d at $%d", Z.money - cash, one);
    CHECK(bigo_cozy_do(&R, &local_state, 0, t) == -1, "sold air"); Z.page = 1; Z.sel = 0; Z.money = 0; CHECK(bigo_cozy_do(&R, &local_state, 0, t) == -1 && Z.money == 0, "on credit"); Z.money = 100; CHECK(bigo_cozy_do(&R, &local_state, 1, t) == 1 && Z.money >= 0 && bigo_cozy_total(&Z, snug_buy_good(0)) == 5, "flour: %d", bigo_cozy_total(&Z, snug_buy_good(0)));
    /* an order waits for ever, and is paid once */
    Z.menu = SNUG_MENU_ORDERS; Z.page = Z.sel = 0; SnugOrder o = Z.order[0]; CHECK(o.n > 0 && o.pay > 0, "an empty board"); memset(Z.have, 0, sizeof Z.have); CHECK(bigo_cozy_do(&R, &local_state, 0, t) == -1 && Z.order[0].n == o.n, "an order for nothing"); Z.have[o.good][0] = o.n + 1; cash = Z.money; CHECK(bigo_cozy_do(&R, &local_state, 0, t) == 1 && Z.money == cash + o.pay && bigo_cozy_total(&Z, o.good) == 1 && !Z.order[0].n, "the order");
    bigo_cozy_close(&R, t);
}

/* ---- weeks of it ---------------------------------------------------------------------------------------------------------------------------------------- */
static int want_n(int g) {      /* how many of it somebody diligent keeps back */
    int n = 0; if (Z.built < SNUG_PROJECTS && !Z.raising) for (int k = 0; k < 3; k++) if (snug_project_needs(Z.built, 2 * k) == g) n += snug_project_needs(Z.built, 2 * k + 1) - Z.put[k];
    for (int k = 0; k < SNUG_ORDERS; k++) if (Z.order[k].n && Z.order[k].good == g) n += Z.order[k].n; for (int i = 0; i < SNUG_FOLK; i++) if (!Z.want_done[i] && Z.want[i] == g) n += Z.want_n[i]; return n > 0 ? n : 0;
}
static int make(int g, int n, int deep) {      /* until there are n of it, and first what it takes */
    if (g < SNUG_MADE || deep > 4) return bigo_cozy_total(&Z, g) >= n;
    int q = g - SNUG_MADE, trade = snug_recipe(q, 0);
    for (int guard = 0; bigo_cozy_total(&Z, g) < n && guard < 60; guard++) {
        if (!snug_may_try(Z.skill[trade], snug_recipe(q, 1))) return 0; for (int k = 0; k < 3; k++) if (snug_recipe(q, 3 + 2 * k) >= 0 && !make(snug_recipe(q, 3 + 2 * k), snug_recipe(q, 4 + 2 * k), deep + 1)) return 0;
        Z.menu = trade == SNUG_COOKING || trade == SNUG_APOTHECARY ? SNUG_MENU_POT : SNUG_MENU_BENCH; R.phase = BIGO_PHASE_SNUG; for (Z.page = 0; Z.page < 4; Z.page++) if ((Z.sel = row_of(0, q)) >= 0) break; if (bigo_cozy_do(&R, &local_state, 0, t) < 0) return 0;
    }
    return bigo_cozy_total(&Z, g) >= n;
}
static void gather_isle(int a, int b, int share) {      /* what somebody gets round to on one island: every share'th thing */
    const BigoIsle *p = bigo_isle(&C, a, b); if (!p) return; BigoIsle q = *p; at(q.x, q.z); ME->x = q.x; ME->z = q.z; ME->y = bigo_isle_land(&C, q.x, q.z) + 0.5f; ME->on_ground = 1; Z.line = Z.work = Z.sitting = 0; wait(320); if (R.isles.a != a || R.isles.b != b || !R.isles.at) return;
    #define DO(X, Y_, Z_, MS) do { put(X, Y_, Z_, X, (Z_) - 2.0f); ME->z += 2.0f; ME->yaw = 0; tick(0, 0); bigo_cozy_use(&R, &local_state, t); wait(MS); } while (0)
    for (int k = 0; k < Z.lies; k += share) if (!Z.lie[k].gone) DO(Z.lie[k].x, Z.lie[k].y, Z.lie[k].z, 16);
    for (int k = 0; k < Z.trees; k += share * (Z.trees > 40 ? 6 : 1)) for (int i = 0; i < 2; i++) if (!Z.tree[k].gone) DO(Z.tree[k].x, Z.tree[k].y, Z.tree[k].z, 960);
    for (int k = 0; k < Z.stones; k += share) for (int i = 0; i < 3; i++) if (!Z.stone[k].gone) DO(Z.stone[k].x, Z.stone[k].y, Z.stone[k].z, 1160);
    if (R.isles.at && !bigo_treasure_done(&R.isles, R.isles.at)) DO(R.isles.x, R.isles.y, R.isles.z - 1.0f, 2800);
}
static int weeks(int days, int seed_day) {
    float x, y, z; begin(NULL); Z.dice = (unsigned)seed_day * 7919u; int built_on[SNUG_PROJECTS] = { 0 }, a = 0, b = 0;
    for (int d = 0; d < days; d++) {
        at(Z.home.x, Z.home.z); Z.folk_there = 0; put(Z.home.fx + 8, Z.home.fy, Z.home.fz + 8, 0, 0); wait(200);
        for (int i = 0; i < SNUG_FOLK; i++) if (!Z.met[i]) { before(Z.folk[i].x, Z.folk[i].z, 3.0f); bigo_cozy_use(&R, &local_state, t); }
        for (int k = 0; k < SNUG_BEDS; k++) for (int step = 0; step < 3; step++) { bigo_cozy_bed(&Z.home, k, &x, &y, &z); put(x, y, z, x, z - 1); wait(32); if (Z.act_k == k && (Z.act == SNUG_DO_PICK || Z.act == SNUG_DO_PLANT || Z.act == SNUG_DO_WATER)) { if (Z.act == SNUG_DO_PLANT) Z.seed_pick = k % 3; bigo_cozy_use(&R, &local_state, t); wait(760); } }
        gather_isle(0, 0, 1);
        if (d > 1) { do { a = (a + 1) % 4; if (!a) b = (b + 3) % 5 - 1; } while (!bigo_isle(&C, a, b) || (!a && !b)); gather_isle(a, b, 2); }      /* a trip a day */
        at(Z.home.x, Z.home.z); put(Z.home.jx0 + 3.0f, Z.home.jy, Z.home.jz, Z.home.jx0 - 40.0f, Z.home.jz); wait(300);
        for (int k = 0; k < 6; k++) { bigo_cozy_use(&R, &local_state, t); for (int ms = 0; ms < 9000 && Z.line != SNUG_FLOAT_BITES; ms += 16) tick(0, ME->yaw); wait(100); bigo_cozy_use(&R, &local_state, t); wait(32); }
        /* the bench: tools, then what is wanted, then whatever teaches */
        if (!bigo_cozy_pick(&Z)) make(46, 1, 0); if (bigo_cozy_pick(&Z) == 1) make(47, 1, 0); if (!bigo_cozy_rod(&Z)) make(48, 1, 0); if (!bigo_cozy_total(&Z, 50)) make(50, 1, 0); if (!bigo_cozy_total(&Z, 51)) make(51, 1, 0);
        for (int g = SNUG_MADE; g < SNUG_GOODS; g++) if (want_n(g)) make(g, want_n(g), 0);
        for (int g = SNUG_GOODS - 1; g >= SNUG_MADE; g--) for (int k = 0; k < 2; k++) { int short_ = 0; for (int j = 0; j < 3; j++) { int i = snug_recipe(g - SNUG_MADE, 3 + 2 * j); if (i >= 0) short_ |= bigo_cozy_total(&Z, i) - snug_recipe(g - SNUG_MADE, 4 + 2 * j) < want_n(i); } if (!short_ && bigo_cozy_can(&Z, g - SNUG_MADE)) make(g, bigo_cozy_total(&Z, g) + 1, 0); }
        R.phase = BIGO_PHASE_SNUG; Z.menu = SNUG_MENU_ORDERS; Z.page = 0; for (int k = 0; k < SNUG_ORDERS; k++) if (Z.order[k].n && (Z.sel = row_of(0, k)) >= 0) bigo_cozy_do(&R, &local_state, 0, t);
        for (int k = 0; k < 3; k++) { Z.menu = SNUG_MENU_PLANS; int have = Z.built < SNUG_PROJECTS ? snug_project_needs(Z.built, 2 * k + 1) - Z.put[k] : 0; if (have > 0 && !Z.raising && (Z.sel = row_of(0, k)) >= 0) bigo_cozy_do(&R, &local_state, 1, t); }
        if (Z.raising && !built_on[Z.built]) built_on[Z.built] = Z.day;
        bigo_cozy_close(&R, t); Z.folk_there = 0; tick(0, 0);
        for (int i = 0; i < SNUG_FOLK; i++) { before(Z.folk[i].x, Z.folk[i].z, 3.0f); if (Z.act == SNUG_DO_GIVE) bigo_cozy_use(&R, &local_state, t); }
        R.phase = BIGO_PHASE_SNUG; Z.menu = SNUG_MENU_COUNTER; Z.page = 0; for (int g = 0; g < SNUG_GOODS; g++) if (g >= 52 && bigo_cozy_total(&Z, g) > want_n(g)) for (Z.sel = row_of(0, g); Z.sel >= 0 && bigo_cozy_total(&Z, g) > want_n(g); Z.sel = row_of(0, g)) bigo_cozy_do(&R, &local_state, 0, t);
        bigo_cozy_close(&R, t); CHECK(Z.money >= 0 && Z.snug >= 0 && Z.snug <= 1000 && Z.used_n <= SNUG_USED_MAX, "day %d: $%d, snug %d", Z.day, Z.money, Z.snug); for (int g = 0; g < SNUG_GOODS; g++) CHECK(Z.have[g][0] >= 0 && Z.have[g][1] >= 0, "%d %s", Z.have[g][0], snug_good_name(g));
        if (g_say && (d < 3 || d % 5 == 4)) { printf("  day %2d  $%-5d built %d%s  friends %-3d made %-4d orders %-3d | ", Z.day, Z.money, Z.built, Z.raising ? "+" : " ", bigo_cozy_friends(&Z), Z.made, Z.orders_done); for (int k = 0; k < SNUG_SKILLS; k++) printf("%d ", Z.skill[k] / 10); printf("\n"); }
        { int m = day_night_clock_minute_of_day(&local_state.story_clock); if (m >= 6 * 60 && m < 20 * 60) day_night_clock_tick(&local_state.story_clock, 20 * 60 - m); } bigo_cozy_spot(&Z.home, SNUG_SPOT_BED, &x, &y, &z); put(x, y, z, x + 1, z); wait(64); int day = Z.day; bigo_cozy_use(&R, &local_state, t); wait(2800); CHECK(Z.day == day + 1, "day %d: no sleep: E %d (%s)", day, Z.act, Z.say); if (Z.day == day) return 0;
    }
    if (g_say) { printf("  asked for on day:"); for (int p = 0; p < SNUG_PROJECTS; p++) printf(" %d", built_on[p]); printf("\n"); }
    return Z.built;
}

/* ---- what is kept ------------------------------------------------------------------------------------------------------------------------------------------ */
static void kept(void) {      /* (after weeks(): there is something to keep) */
    static char a[16384], b[16384]; static BigoCozy was; int n = bigo_cozy_save(&Z, &local_state.story_clock, a, (int)sizeof a); CHECK(n > 200, "%d bytes", n); was = Z;
    begin(a); int m = bigo_cozy_save(&Z, &local_state.story_clock, b, (int)sizeof b); CHECK(n == m && !memcmp(a, b, (size_t)n), "kept and read again it is something else (%d, %d)", n, m);
    CHECK(Z.day == was.day && Z.money == was.money && Z.built == was.built && !memcmp(Z.have, was.have, sizeof was.have) && !memcmp(Z.skill, was.skill, sizeof was.skill) && !memcmp(Z.order, was.order, sizeof was.order), "something is missing"); wait(300);
    CHECK(bigo_cozy_save(&Z, &local_state.story_clock, b, 100) == 0, "it does not fit and says it does");
    /* a file somebody sat on */
    unsigned h = 77; for (int k = 0; k < 400; k++) { memcpy(b, a, (size_t)n + 1); for (int j = 0; j < 12; j++) { h = h * 1664525u + 1013904223u; b[8 + (h >> 8) % (unsigned)(n - 8)] = (char)(32 + (h >> 24) % 90u); } if (k % 5 == 0) b[(h >> 9) % (unsigned)n] = 0;
        memset(&R, 0, sizeof R); bigo_run_start(&R, C.seed, t, 0, damage_hook); bigo_cozy_start(&R, &local_state, &C, b, t); tick(0, 0); CHECK(Z.day >= 1 && Z.built >= 0 && Z.built <= SNUG_PROJECTS && Z.money >= 0, "a broken file: day %d, built %d", Z.day, Z.built); for (int i = 0; i < SNUG_FOLK; i++) CHECK(Z.want[i] >= 0 && Z.want[i] < SNUG_GOODS, "a broken want"); for (int menu = 1; menu <= SNUG_MENU_BAG; menu++) { SnugRow q[SNUG_ROWS_MAX]; Z.menu = menu; bigo_cozy_rows(&Z, q, SNUG_ROWS_MAX); } }
}

/* ---- nobody gets hurt ------------------------------------------------------------------------------------------------------------------------------------------ */
static void gentle(void) {
    begin(NULL); float x, y, z; bigo_city_spawn(&C, &x, &y, &z); at(x, z); put(x, y, z, x, z - 1); int people = 0, foes = 0;
    for (int k = 0; k < 60 * 60; k++) { tick(0, 0); int n = count(3); if (n > people) people = n; for (int i = 1; i < MAX_CLIENTS; i++) { int q = bigo_run_target_kind(&local_state, i); if (q && q != 3) foes++; } } CHECK(people >= 3, "an empty city (%d)", people); CHECK(!foes, "somebody is after you (%d)", foes);
    /* in a car, at people */
    int car = -1; for (int k = 0; k < MAX_BUGGIES; k++) if (local_state.buggies[k].active && !local_state.buggies[k].boat && local_state.buggies[k].occupant_player_id < 0) { car = k; break; } CHECK(car >= 0, "no car anywhere");
    if (car >= 0) { ME->x = local_state.buggies[car].x; ME->z = local_state.buggies[car].z; buggy_try_enter(ME, &local_state.buggies[car]); int dead = 0; for (int k = 0; k < 60 * 40; k++) { tick(1.0f, 0); if (k % 30 == 0) for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&local_state, i) == 3) { PlayerState *p = &local_state.players[i]; p->x = local_state.buggies[car].x + local_state.buggies[car].vx * 12; p->z = local_state.buggies[car].z + local_state.buggies[car].vz * 12; p->y = local_state.buggies[car].y; break; }
            for (int i = 1; i < MAX_CLIENTS; i++) dead += local_state.players[i].active && local_state.players[i].state == STATE_DEAD; if (bigo_city_needs_refresh(&C, ME->x, ME->z)) at(ME->x, ME->z); } CHECK(!dead && !R.cars.rammed && !R.citizens_killed, "%d dead, %d run down", dead, R.cars.rammed); CHECK(local_state.buggies[car].health > 0 && !R.cars.wrecked, "a wreck"); }
    CHECK(ME->state != STATE_DEAD && ME->health > 0, "you died");
    local_state.players[0].health = -50; local_state.players[0].state = STATE_DEAD; tick(0, 0); CHECK(ME->state != STATE_DEAD && ME->health > 0, "you stayed dead");
    /* the others are as they were */
    bigo_run_start(&R, C.seed, t, 0, damage_hook); CHECK(!Z.on && R.phase == BIGO_PHASE_DRAFT, "ARCADE has become snug"); bigo_run_choose(&R, 0, t); CHECK(!bigo_cozy_use(&R, &local_state, t) && !bigo_cozy_kind(&R, &local_state, t), "E is SNUGPIT's in ARCADE");
}

/* `say`: tells; `1`, `2`, `3`: a third of it (they do not need each other) */
int main(int argc, char **argv) {
    int part = 0; for (int k = 1; k < argc; k++) if (!strcmp(argv[k], "say")) g_say = 1; else part = atoi(argv[k]);
    if (!part || part == 1) { rules(); once(); bench(); }
    if (!part || part == 2) { int built = weeks(42, 1); CHECK(built == SNUG_PROJECTS, "six weeks and the village has %d of %d", built, SNUG_PROJECTS); kept(); int second = weeks(5, 2); CHECK(second <= 3, "everything in five days (%d)", second); }
    if (!part || part == 3) gentle();
    printf("%s: %d checks, %d failed\n", g_fail ? "FAIL" : "ok", g_checks, g_fail);
    return g_fail != 0;
}