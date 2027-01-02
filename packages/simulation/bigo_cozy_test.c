/* bigo_cozy_test.c -- `make test-bigo-cozy`: SNUGPIT, headless.
 *
 * Founder 2026-12-28 (docs2/specs/BIGO_COZY.md). What PARENA's numbers promise; then you on the haven through the real local_update: every kind
 * of thing there is to do there, once; weeks of it, played by somebody diligent, to see that the village gets built; what is kept; and that
 * nobody and nothing gets hurt; and the neighbours, left alone and not. `./bin/bigo_cozy_test say` tells how the weeks went, `say 4` the neighbours'. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "bigo_cozy_host.h"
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
static int g_fail, g_checks, g_say, g_awake;      /* g_awake: the neighbours go about their own business. Otherwise they stand where they are, so that a test can find them */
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
    t += 200000u; srand(3); local_init_match(1, MODE_ZOMBIES); bigo_city_init_kind(&C, (unsigned)story_city(), BIGO_KIND_CLASSIC | BIGO_KIND_SLAB);
    g_level_no_auto_traffic = 1; for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    BigoIsle q; CHECK(bigo_cozy_home(&C, &q), "STORY's city has no haven at (0, 0)"); at(q.x, q.z);
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE; local_state.story_phase = STORY_PHASE_PLAYING; phys_respawn(ME, t);
    witness_ai_reset(5u, t); witness_ai_set_map_hook(map_cb); witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb); witness_ai_set_kill_memory_ms((unsigned)bigo_director_kill_memory_ms());
    bigo_run_start(&R, C.seed, t, 0, damage_hook); CHECK(bigo_cozy_start(&R, &local_state, &C, saved, t), "it did not start"); Z.minds.still = !g_awake; at(ME->x, ME->z);
    bigo_sea_begin(&R, &C); phys_set_water_hook(bigo_sea_body); phys_set_boat_hook(bigo_sea_boat); phys_set_vessel_hooks(bigo_fleet_door, bigo_fleet_seat, bigo_fleet_step_out, bigo_fleet_hull);
}
static void tick(float fwd, float yaw) {
    ME->in_drive_fwd = ME->in_vehicle ? fwd : 0; ME->in_drive_steer = 0;
    t += 16; if (!bigo_run_paused(&R)) local_update(fwd, 0, yaw, 0, 0, WPN_KNIFE, 0, 0, 0, 0, 0, 0, NULL, t);
    bigo_run_tick(&R, &local_state, &C, t);
}
static void idle(int ms) { for (int k = 0; k < ms; k += 16) tick(0, ME->yaw); }
static void put(float x, float y, float z, float lx, float lz) { ME->x = x; ME->y = y + 0.4f; ME->z = z; ME->vx = ME->vy = ME->vz = 0; ME->yaw = atan2f(x - lx, z - lz) * 57.29578f; ME->on_ground = 1; Z.sitting = Z.line = Z.work = 0; }
/* before (x, z), looking at it, a little off */
static void before(float x, float z, float off) {
    float cx = Z.home.x, cz = Z.home.z, dx = cx - x, dz = cz - z, l = sqrtf(dx * dx + dz * dz) + 0.01f, y; dx /= l; dz /= l; x += 0; y = bigo_isle_land(&C, x + dx * off, z + dz * off);
    if (bigo_isle_hall(&Z.home, x + dx * off, Z.home.pad[0].y + 1.0f, z + dz * off)) y = Z.home.pad[0].y + 0.3f; if (x > Z.home.jx0 && x < Z.home.jx1 && fabsf(z - Z.home.jz) < 6.0f) y = Z.home.jy;
    put(x + dx * off, y, z + dz * off, x, z); idle(200);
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
    float x, y, z; begin(NULL); CHECK(R.phase == BIGO_PHASE_PLAY && Z.day == 1 && Z.act == 0, "the first morning"); idle(400);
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
    { int had = bigo_cozy_total(&Z, 7) + bigo_cozy_total(&Z, 8) + bigo_cozy_total(&Z, 9) + bigo_cozy_total(&Z, 10) + bigo_cozy_total(&Z, 11) + bigo_cozy_total(&Z, 2); bigo_cozy_use(&R, &local_state, t); CHECK(Z.work == SNUG_DO_TREE, "not at it"); idle(1200); CHECK(!Z.work && bigo_cozy_total(&Z, 7) + bigo_cozy_total(&Z, 8) + bigo_cozy_total(&Z, 9) + bigo_cozy_total(&Z, 10) + bigo_cozy_total(&Z, 11) + bigo_cozy_total(&Z, 2) > had, "the tree gave nothing"); idle(64); bigo_cozy_use(&R, &local_state, t); idle(1200); CHECK(Z.tree[0].gone && Z.act != SNUG_DO_TREE, "a tree that never ends"); }
    /* walk off in the middle of it */
    before(Z.stone[0].x, Z.stone[0].z, 2.4f + Z.stone[0].size); if (Z.act == SNUG_DO_STONE) { bigo_cozy_use(&R, &local_state, t); idle(100); before(Z.home.x, Z.home.z + 5, 0); CHECK(!Z.work, "digging from afar"); } else CHECK(0, "at a stone: E %d (%s)", Z.act, Z.say);
    before(Z.stone[0].x, Z.stone[0].z, 2.4f + Z.stone[0].size); { int s = Z.skill[SNUG_MINING]; bigo_cozy_use(&R, &local_state, t); idle(1300); CHECK(Z.skill[SNUG_MINING] > s && Z.got >= 0, "a stone teaches nothing"); }
    /* the garden: plant, water, sleep, pick */
    bigo_cozy_bed(&Z.home, 2, &x, &y, &z); before(x, z, 2.0f); CHECK(Z.act == SNUG_DO_PLANT && Z.kindly == SNUG_KIND_CROP, "at a bed: E %d (%s), Q %d", Z.act, Z.say, Z.kindly); { int k = Z.act_k; bigo_cozy_use(&R, &local_state, t); idle(64); CHECK(Z.act == SNUG_DO_WATER && Z.act_k == k, "E %d (%s)", Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); idle(900); CHECK(Z.bed[k].wet, "it is dry"); }
    /* everybody, and everywhere there is something to press */
    for (int i = 0; i < SNUG_FOLK; i++) { before(Z.folk[i].x, Z.folk[i].z, 3.0f); CHECK((Z.act == SNUG_DO_TALK || Z.act == SNUG_DO_GIVE) && Z.act_k == i, "at %s: E %d %d (%s)", snug_folk_name(i), Z.act, Z.act_k, Z.say); bigo_cozy_use(&R, &local_state, t); CHECK(Z.met[i] && Z.speaker == 1 + i && Z.words[0], "%s says nothing", snug_folk_name(i)); idle(32);
        Z.have[Z.want[i]][0] += 10; idle(32); CHECK(Z.act == SNUG_DO_GIVE, "%s will not have it", snug_folk_name(i)); int h = Z.hearts[i], n = bigo_cozy_total(&Z, Z.want[i]); bigo_cozy_use(&R, &local_state, t); CHECK(Z.hearts[i] == h + 1 && Z.want_done[i], "%s is no fonder of you (%d)", snug_folk_name(i), n); idle(32); CHECK(Z.act == SNUG_DO_TALK, "twice in a day"); }
    static const int SPOT[5] = { SNUG_SPOT_BENCH, SNUG_SPOT_POT, SNUG_SPOT_COUNTER, SNUG_SPOT_ORDERS, SNUG_SPOT_PLANS }, DOES[5] = { SNUG_DO_BENCH, SNUG_DO_POT, SNUG_DO_COUNTER, SNUG_DO_ORDERS, SNUG_DO_PLANS }, MENU[5] = { SNUG_MENU_BENCH, SNUG_MENU_POT, SNUG_MENU_COUNTER, SNUG_MENU_ORDERS, SNUG_MENU_PLANS };
    for (int k = 0; k < 5; k++) { bigo_cozy_spot(&Z.home, SPOT[k], &x, &y, &z); before(x, z, 4.0f); CHECK(Z.act == DOES[k], "at spot %d: E %d (%s)", k, Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); CHECK(R.phase == BIGO_PHASE_SNUG && Z.menu == MENU[k] && bigo_run_paused(&R), "spot %d opened nothing", k);
        int n = 0; SnugRow q[SNUG_ROWS_MAX]; for (int p = 0; p < bigo_cozy_pages(Z.menu); p++) { int m = bigo_cozy_rows(&Z, q, SNUG_ROWS_MAX); n += m; for (int j = 0; j < m + 2; j++) bigo_cozy_move(&R, 1, 0); CHECK(Z.sel >= 0 && Z.sel < (m ? m : 1), "off the list"); bigo_cozy_move(&R, 0, 1); } CHECK(n > 0, "menu %d is empty", MENU[k]); bigo_cozy_close(&R, t); CHECK(!bigo_run_paused(&R), "it does not close"); idle(32); }
    /* the seat, the bag */
    bigo_cozy_spot(&Z.home, SNUG_SPOT_SEAT, &x, &y, &z); put(x, y, z, Z.home.fx, Z.home.fz); idle(64); CHECK(Z.act == SNUG_DO_SIT, "at the fire: E %d (%s)", Z.act, Z.say); { Z.snug = 300; bigo_cozy_use(&R, &local_state, t); idle(5000); CHECK(Z.snug > 340 && Z.act == SNUG_DO_RISE, "the fire is cold (%d)", Z.snug); bigo_cozy_use(&R, &local_state, t); }
    bigo_cozy_bag(&R, t); CHECK(Z.menu == SNUG_MENU_BAG, "no bag"); bigo_cozy_bag(&R, t); CHECK(R.phase == BIGO_PHASE_PLAY, "the bag stays open");
    /* the X */
    { int trinkets = bigo_cozy_total(&Z, 32), cash = Z.money; put(R.isles.x, R.isles.y, R.isles.z, R.isles.x, R.isles.z + 4); idle(200); CHECK(Z.act == SNUG_DO_DIG, "on the X: E %d (%s)", Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); idle(3200); CHECK(bigo_cozy_total(&Z, 32) > trinkets && Z.money > cash && !R.isles.crew, "the X: %d trinkets, $%d, %d of a crew", bigo_cozy_total(&Z, 32), Z.money, R.isles.crew); idle(3000); CHECK(!count(1), "its crew got up"); }
    /* fishing, off the end of the jetty */
    { put(Z.home.jx0 + 3.0f, Z.home.jy, Z.home.jz, Z.home.jx0 - 40.0f, Z.home.jz); idle(300); CHECK(Z.act == SNUG_DO_CAST, "at the end of the jetty: E %d (%s) %.1f", Z.act, Z.say, ME->y); int fish = 0;
      for (int tries = 0; tries < 12 && !fish; tries++) { bigo_cozy_use(&R, &local_state, t); int ms = 0; for (; ms < 20000 && Z.line != SNUG_FLOAT_BITES; ms += 16) tick(0, ME->yaw); CHECK(ms < 9000, "nothing bites"); idle(200); CHECK(Z.act == SNUG_DO_PULL, "E %d", Z.act); bigo_cozy_use(&R, &local_state, t); for (int g = 21; g <= 26; g++) fish += bigo_cozy_total(&Z, g) && Z.caught_ms; idle(32); }
      CHECK(fish, "twelve bites and no fish"); bigo_cozy_use(&R, &local_state, t); int ms = 0; for (; ms < 20000 && Z.line != SNUG_FLOAT_BITES; ms += 16) tick(0, ME->yaw); for (ms = 0; ms < 9000 && Z.line == SNUG_FLOAT_BITES; ms += 16) tick(0, ME->yaw); CHECK(Z.line == SNUG_FLOAT_WAITS, "the line came in by itself"); }
    /* to bed. It stays late until then */
    day_night_clock_tick(&local_state.story_clock, (26 * 60 + 5 - day_night_clock_minute_of_day(&local_state.story_clock)) % 1440); idle(3000); CHECK(day_night_clock_minute_of_day(&local_state.story_clock) == 120, "it is %d", day_night_clock_minute_of_day(&local_state.story_clock));
    { float d = 0; for (int i = 0; i < SNUG_FOLK; i++) { float e = hypotf(Z.folk[i].x - Z.home.fx, Z.folk[i].z - Z.home.fz); if (e > d) d = e; } (void)d; }
    bigo_cozy_spot(&Z.home, SNUG_SPOT_BED, &x, &y, &z); put(x, y, z, x + 1, z); idle(64); bigo_cozy_use(&R, &local_state, t); CHECK(Z.asleep_ms, "not asleep: E %d (%s)", Z.act, Z.say); idle(3000); CHECK(Z.day == 2 && !Z.asleep_ms && day_night_clock_minute_of_day(&local_state.story_clock) / 60 == 6, "day %d, %d minutes", Z.day, day_night_clock_minute_of_day(&local_state.story_clock));
    int ripe = -1; for (int k = 0; k < SNUG_BEDS; k++) if (Z.bed[k].crop && Z.bed[k].nights >= 1) ripe = k; CHECK(ripe >= 0, "nothing grew"); if (ripe >= 0) { bigo_cozy_bed(&Z.home, ripe, &x, &y, &z); before(x, z, 1.5f); int had = bigo_cozy_total(&Z, 27); CHECK(Z.act == SNUG_DO_PICK, "a ripe bed: E %d (%s)", Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); CHECK(bigo_cozy_total(&Z, 27) > had, "no strawberries"); }
    /* the evening: everybody comes to the fire, out of the hall and off the jetty */
    day_night_clock_tick(&local_state.story_clock, (19 * 60 - day_night_clock_minute_of_day(&local_state.story_clock) + 1440) % 1440); put(Z.home.x + 90, 9, Z.home.z, 0, 0); idle(45000);
    for (int i = 0; i < SNUG_FOLK; i++) CHECK(hypotf(Z.folk[i].x - Z.home.fx, Z.folk[i].z - Z.home.fz) < 15.5f, "%s is still %.0f from the fire", snug_folk_name(i), hypotf(Z.folk[i].x - Z.home.fx, Z.folk[i].z - Z.home.fz));
}

/* ---- the bench ------------------------------------------------------------------------------------------------------------------------------------------ */
static void bench(void) {
    begin(NULL); idle(100); int total = 0, wins = 0;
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
    const BigoIsle *p = bigo_isle(&C, a, b); if (!p) return; BigoIsle q = *p; at(q.x, q.z); ME->x = q.x; ME->z = q.z; ME->y = bigo_isle_land(&C, q.x, q.z) + 0.5f; ME->on_ground = 1; Z.line = Z.work = Z.sitting = 0; idle(320); if (R.isles.a != a || R.isles.b != b || !R.isles.at) return;
    #define DO(X, Y_, Z_, MS) do { put(X, Y_, Z_, X, (Z_) - 2.0f); ME->z += 2.0f; ME->yaw = 0; tick(0, 0); bigo_cozy_use(&R, &local_state, t); idle(MS); } while (0)
    for (int k = 0; k < Z.lies; k += share) if (!Z.lie[k].gone) DO(Z.lie[k].x, Z.lie[k].y, Z.lie[k].z, 16);
    for (int k = 0; k < Z.trees; k += share * (Z.trees > 40 ? 6 : 1)) for (int i = 0; i < 2; i++) if (!Z.tree[k].gone) DO(Z.tree[k].x, Z.tree[k].y, Z.tree[k].z, 960);
    for (int k = 0; k < Z.stones; k += share) for (int i = 0; i < 3; i++) if (!Z.stone[k].gone) DO(Z.stone[k].x, Z.stone[k].y, Z.stone[k].z, 1160);
    if (R.isles.at && !bigo_treasure_done(&R.isles, R.isles.at)) DO(R.isles.x, R.isles.y, R.isles.z - 1.0f, 2800);
}
static int weeks(int days, int seed_day) {
    float x, y, z; begin(NULL); Z.dice = (unsigned)seed_day * 7919u; int built_on[SNUG_PROJECTS] = { 0 }, a = 0, b = 0;
    for (int d = 0; d < days; d++) {
        at(Z.home.x, Z.home.z); Z.folk_there = 0; put(Z.home.fx + 8, Z.home.fy, Z.home.fz + 8, 0, 0); idle(200);
        for (int i = 0; i < SNUG_FOLK; i++) if (!Z.met[i]) { before(Z.folk[i].x, Z.folk[i].z, 3.0f); bigo_cozy_use(&R, &local_state, t); }
        for (int k = 0; k < SNUG_BEDS; k++) for (int step = 0; step < 3; step++) { bigo_cozy_bed(&Z.home, k, &x, &y, &z); put(x, y, z, x, z - 1); idle(32); if (Z.act_k == k && (Z.act == SNUG_DO_PICK || Z.act == SNUG_DO_PLANT || Z.act == SNUG_DO_WATER)) { if (Z.act == SNUG_DO_PLANT) Z.seed_pick = k % 3; bigo_cozy_use(&R, &local_state, t); idle(760); } }
        gather_isle(0, 0, 1);
        if (d > 1) { do { a = (a + 1) % 4; if (!a) b = (b + 3) % 5 - 1; } while (!bigo_isle(&C, a, b) || (!a && !b)); gather_isle(a, b, 2); }      /* a trip a day */
        at(Z.home.x, Z.home.z); put(Z.home.jx0 + 3.0f, Z.home.jy, Z.home.jz, Z.home.jx0 - 40.0f, Z.home.jz); idle(300);
        for (int k = 0; k < 6; k++) { bigo_cozy_use(&R, &local_state, t); for (int ms = 0; ms < 9000 && Z.line != SNUG_FLOAT_BITES; ms += 16) tick(0, ME->yaw); idle(100); bigo_cozy_use(&R, &local_state, t); idle(32); }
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
        { int m = day_night_clock_minute_of_day(&local_state.story_clock); if (m >= 6 * 60 && m < 20 * 60) day_night_clock_tick(&local_state.story_clock, 20 * 60 - m); } bigo_cozy_spot(&Z.home, SNUG_SPOT_BED, &x, &y, &z); put(x, y, z, x + 1, z); idle(64); int day = Z.day; bigo_cozy_use(&R, &local_state, t); idle(2800); CHECK(Z.day == day + 1, "day %d: no sleep: E %d (%s)", day, Z.act, Z.say); if (Z.day == day) return 0;
    }
    if (g_say) { printf("  asked for on day:"); for (int p = 0; p < SNUG_PROJECTS; p++) printf(" %d", built_on[p]); printf("\n"); }
    return Z.built;
}

/* ---- what is kept ------------------------------------------------------------------------------------------------------------------------------------------ */
static void kept(void) {      /* (after weeks(): there is something to keep) */
    static char a[262144], b[262144]; static BigoCozy was; int n = bigo_cozy_save(&Z, &R.skate, &local_state.story_clock, a, (int)sizeof a); CHECK(n > 200, "%d bytes", n); was = Z;
    begin(a); int m = bigo_cozy_save(&Z, &R.skate, &local_state.story_clock, b, (int)sizeof b); CHECK(n == m && !memcmp(a, b, (size_t)n), "kept and read again it is something else (%d, %d)", n, m);
    CHECK(Z.day == was.day && Z.money == was.money && Z.built == was.built && !memcmp(Z.have, was.have, sizeof was.have) && !memcmp(Z.skill, was.skill, sizeof was.skill) && !memcmp(Z.order, was.order, sizeof was.order), "something is missing"); idle(300);
    CHECK(bigo_cozy_save(&Z, &R.skate, &local_state.story_clock, b, 100) == 0, "it does not fit and says it does");
    /* a file somebody sat on */
    unsigned h = 77; for (int k = 0; k < 400; k++) { memcpy(b, a, (size_t)n + 1); for (int j = 0; j < 40; j++) { h = h * 1664525u + 1013904223u; b[8 + (h >> 8) % (unsigned)(n - 8)] = (char)(32 + (h >> 24) % 90u); } if (k % 5 == 0) b[(h >> 9) % (unsigned)n] = 0;
        memset(&R, 0, sizeof R); bigo_run_start(&R, C.seed, t, 0, damage_hook); bigo_cozy_start(&R, &local_state, &C, b, t); tick(0, 0); CHECK(Z.day >= 1 && Z.built >= 0 && Z.built <= SNUG_PROJECTS && Z.money >= 0, "a broken file: day %d, built %d", Z.day, Z.built); for (int i = 0; i < SNUG_FOLK; i++) CHECK(Z.want[i] >= 0 && Z.want[i] < SNUG_GOODS, "a broken want"); for (int menu = 1; menu <= SNUG_MENU_BOOK; menu++) for (int pg = 0; pg < bigo_cozy_pages(menu); pg++) { SnugRow q[SNUG_ROWS_MAX]; Z.menu = menu; Z.page = pg; bigo_cozy_rows(&Z, q, SNUG_ROWS_MAX); } }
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
/* ---- the neighbours (bigo_cozy_folk.c) ------------------------------------------------------------------------------------------------------------------ */
int snug_m_trait(int, int); int snug_m_easy(int, int); int snug_m_kind(int); int snug_m_good(int); char *snug_t_name(int); char *snug_t_story(int, int); char *snug_t_did(int, int); char *snug_t_on(int, int); char *snug_t_mad(int); char *snug_t_verb(int, int); char *snug_t_hello(int, int); char *snug_t_hail(int, int); char *snug_t_given(int, int); char *snug_t_mood(int, int); char *snug_t_choice(int); char *snug_t_doing(int, int);
#define F(I) Z.minds.of[I]
static void live(int seconds) {      /* the mode itself, without the rest of the city: a day of it takes a moment */
    for (int k = 0; k < seconds; k++) { for (int j = 0; j < 62; j++) { t += 16; bigo_cozy_tick(&R, &local_state, &C, t, 0.016f); Z.heard = 0; } day_night_clock_tick(&local_state.story_clock, 1); }
}
static int clock_is(void) { return day_night_clock_minute_of_day(&local_state.story_clock); }
static void night_falls(void) { float x, y, z; int m = clock_is(); if (m >= 360 && m < 1200) day_night_clock_tick(&local_state.story_clock, 1200 - m); bigo_cozy_spot(&Z.home, SNUG_SPOT_BED, &x, &y, &z); put(x, y, z, x + 1, z); Z.asleep_ms = t; Z.turned = 0; live(4); }
static void by_fire(void) { float x, z; bigo_isle_at(&Z.home, 6, -20, &x, &z); put(x, Z.home.pad[0].y, z, x, z + 1); }
static void stand_by(int i) { Z.words_until = 0; put(Z.folk[i].x + 3.6f, Z.folk[i].y, Z.folk[i].z, Z.folk[i].x, Z.folk[i].z); t += 16; bigo_cozy_tick(&R, &local_state, &C, t, 0.016f); }
static int e_talk(int i) { stand_by(i); if ((Z.act != SNUG_DO_TALK && Z.act != SNUG_DO_GIVE) || Z.act_k != i) { Z.act = SNUG_DO_TALK; Z.act_k = i; } return bigo_cozy_use(&R, &local_state, t); }
static int say(int i, int what) {      /* it comes up sooner or later */
    for (int k = 0; k < 40; k++) { stand_by(i); if (Z.minds.pick_of == 1 + i) for (int q = 0; q < 3; q++) if (Z.minds.pick[q] == what) { t += 16; Z.speaker = 1 + i; Z.words_until = t + 2000u; return bigo_cozy_choose(&R, ME, q, t); } t += 16; e_talk(i); } return 0;
}
static int holed(const char *b) { return !b[0] || strchr(b, '*') || strchr(b, '^') || strstr(b, "(null)"); }
static void folk(void) {
    static BigoCozy was; static char a[262144], b[262144]; g_awake = 1;
    {   /* left alone for ten days. You stand by the fire and say nothing */
        begin(NULL); for (int i = 0; i < SNUG_FOLK; i++) Z.met[i] = 1; int acts[5] = { 0 }, seen[5][SNUG_GOODS] = { { 0 } }, crazes[5] = { 0 }, sea = 0, off = 0, starved[5] = { 0 }, stuck[5] = { 0 }, talks = 0, lines = 0, bad = 0, sang = 0, feasts = 0, inside = 0; unsigned last = 0;
        for (int d = 0; d < 10; d++) {
            by_fire(); for (int s = 0; s < 1000 && clock_is() != 90; s++) {
                live(1); if (Z.minds.heard_ms != last) { last = Z.minds.heard_ms; lines++; if (holed(Z.minds.heard)) { bad++; printf("a hole: %s\n", Z.minds.heard); } if (g_say && d < 2) printf("    %02d:%02d %s\n", clock_is() / 60, clock_is() % 60, Z.minds.heard); }
                for (int i = 0; i < 5; i++) { acts[i] |= 1 << F(i).act; talks += F(i).phase == SNUG_TALKS; starved[i] += F(i).need[0] >= 1000; stuck[i] += F(i).trips >= 7; sea += Z.folk[i].y < 0.0f; off += hypotf(Z.folk[i].x - Z.home.x, Z.folk[i].z - Z.home.z) > Z.home.reach; inside += Z.folk[i].x != Z.folk[i].x; }
            }
            sang += Z.minds.sang == Z.day; feasts += Z.minds.feast == Z.day; for (int i = 0; i < 5; i++) if (!seen[i][F(i).craze]++) crazes[i]++;
            if (g_say) { printf("  day %d:", Z.day); for (int i = 0; i < 5; i++) printf(" %s %s %d,", snug_t_name(i), snug_good_name(F(i).craze), F(i).mad); printf(" sang %d, soup for all %d, village %s\n", Z.minds.sang == Z.day, Z.minds.feast == Z.day, Z.minds.fad ? snug_good_name(Z.minds.fad - 1) : "-"); }
            night_falls(); CHECK(Z.day == d + 2, "day %d", Z.day);
        }
        for (int i = 0; i < 5; i++) { int n = 0; for (int k = 0; k < 16; k++) n += acts[i] >> k & 1; CHECK(n >= 9, "%s did %d different things in ten days", snug_t_name(i), n); CHECK(crazes[i] >= 2, "%s was mad about the same thing for ten days", snug_t_name(i)); CHECK(starved[i] < 400, "%s is left hungry (%d s)", snug_t_name(i), starved[i]); CHECK(stuck[i] < 200, "%s is stuck (%d s)", snug_t_name(i), stuck[i]); }
        CHECK(!sea && !off && !inside, "%d s in the sea, %d off the island", sea, off); CHECK(talks > 1500 && lines > 300 && !bad, "%d s of talk, %d lines", talks, lines); CHECK(sang < 10 && feasts < 10, "sang %d, feasts %d: every day is not an occasion", sang, feasts);
        int lo = 100, hi = 0; for (int i = 0; i < 5; i++) for (int j = 0; j < 5; j++) if (i != j) { if (F(i).likes[j] < lo) lo = F(i).likes[j]; if (F(i).likes[j] > hi) hi = F(i).likes[j]; } CHECK(hi - lo > 40, "all equally fond of each other (%d..%d)", lo, hi);
        if (g_say) { printf("  in ten days: %d s of talk, %d lines overheard, sang %d, feasts %d, hungry", talks, lines, sang, feasts); for (int i = 0; i < 5; i++) printf(" %d", starved[i]); printf(", stuck"); for (int i = 0; i < 5; i++) printf(" %d", stuck[i]); printf("\n"); }
    }
    {   /* everything you can say or do comes up, and does what it says */
        begin(NULL); by_fire(); live(3); for (int i = 0; i < 5; i++) { Z.met[i] = 1; F(i).bond = 300; F(i).tune = i == 1 ? 0 : 2; F(i).tune_on = 60; F(i).was[0] = SNUG_ACT_WORK; F(i).away = 0; } memset(Z.have, 0, sizeof Z.have); Z.have[62][0] = 2;
        e_talk(2); { const int was = Z.minds.of[2].bond; Z.speaker = 1; CHECK(!bigo_cozy_choose(&R, ME, 0, t) && !bigo_cozy_choose(&R, ME, 1, t) && !bigo_cozy_choose(&R, ME, 2, t) && Z.minds.of[2].bond == was, "somebody else cut in: nothing is chosen that you cannot see"); Z.speaker = 3; }
        CHECK(Z.minds.pick_of == 3 && Z.minds.pick[0] && Z.minds.pick[1] && Z.minds.pick[2], "three things to say to Pebble: %d %d %d", Z.minds.pick[0], Z.minds.pick[1], Z.minds.pick[2]); for (int k = 0; k < 3; k++) { bigo_cozy_choice(&Z.minds, k, b, 64); CHECK(!holed(b), "choice %d: %s", k, b); }
        F(2).mad = 30; F(2).craze = 0; int f = F(2).bond; CHECK(say(2, SNUG_C_GIVE), "nothing to give"); CHECK(bigo_cozy_total(&Z, 62) == 1 && F(2).craze == 62 && F(2).mad >= 58 && F(2).bond > f && strstr(Z.words, "KITE"), "a kite for Pebble: %d left, mad about %s %d: %s", bigo_cozy_total(&Z, 62), snug_good_name(F(2).craze), F(2).mad, Z.words);
        CHECK(!say(2, SNUG_C_GIVE), "two presents in a day"); CHECK(say(3, SNUG_C_HUM) && Z.minds.tune == 2, "Mabel's tune"); CHECK(say(1, SNUG_C_HUM) && F(1).tune == 2, "Clover did not catch it");
        f = F(4).bond; F(4).bond_today = 0; CHECK(say(4, SNUG_C_HUG) && F(4).bond > f, "no hug"); live(3); CHECK(!say(4, SNUG_C_HUG), "two hugs in a day"); { int who = 0; for (int j = 1; j < 5; j++) if (F(0).likes[j] < F(0).likes[who ? who : 1]) who = j; if (!who) who = 1; int l = F(0).likes[who]; CHECK(say(0, SNUG_C_WORD) && F(0).likes[who] > l, "a good word for %s", snug_t_name(who)); }
        F(3).was[0] = SNUG_ACT_WORK; int bowls = Z.minds.soup; CHECK(say(3, SNUG_C_HELP) && Z.minds.soup > bowls, "lending Mabel a hand: %d bowls", Z.minds.soup); CHECK(say(0, SNUG_C_FIVE) && say(0, SNUG_C_HOW) && say(1, SNUG_C_NEWS) && !holed(Z.words), "%s", Z.words);
        /* and by morning he asks you for it, if you know how to get it */
        F(0).craze = 1; F(0).mad = 90; F(0).craze_days = 0; night_falls(); CHECK(Z.want[0] == 1 && Z.want_n[0] >= 1, "Barnaby would like %s", snug_good_name(Z.want[0]));
    }
    {   /* news goes round, and grows; what you did comes back to you */
        begin(NULL); by_fire(); live(3); for (int i = 0; i < 5; i++) Z.met[i] = 1; for (int j = 0; j < 5; j++) { Z.folk[j].x += 400; } bigo_cozy_take(&Z, 0, 0); 
        SnugNews w = { 500, 5, -1, SNUG_V_CAUGHT, 21, 2, 5, 0, 0, 1 }; Z.minds.seq = 501; Z.minds.news[5][0] = w; Z.folk_there = 0; live(1); CHECK(say(4, SNUG_C_TELL), "you cannot tell Fidget"); CHECK(!holed(Z.words), "%s", Z.words);
        int n[6] = { 0 }, all = 0; by_fire(); for (int s = 0; s < 900 && all < 4; s += 5) { live(5); all = 0; for (int m = 0; m < 5; m++) { for (int k = 0; k < SNUG_NEWS; k++) if (Z.minds.news[m][k].id == 500) n[m] = Z.minds.news[m][k].n; all += n[m] > 0; } }
        int most = 0; for (int m = 0; m < 5; m++) if (n[m] > most) most = n[m]; CHECK(all >= 4, "it has not gone round: %d %d %d %d %d", n[0], n[1], n[2], n[3], n[4]); CHECK(most > 2, "nobody made more of it"); if (g_say) printf("  your two bass are now %d %d %d %d %d\n", n[0], n[1], n[2], n[3], n[4]);
        int came = 0; for (int i = 0; i < 5 && !came; i++) for (int k = 0; k < 6 && !came; k++) if (say(i, SNUG_C_NEWS) && strstr(Z.words, "(It was 2 BASS.)")) came = 1; CHECK(came, "nobody tells you your own story"); if (g_say) printf("  %s\n", Z.words);
    }
    {   /* out with a friend: he keeps up, and comes along to another island */
        begin(NULL); by_fire(); live(3); Z.met[2] = 1; F(2).bond = 300; CHECK(say(2, SNUG_C_ALONG) && Z.minds.along == 3, "Pebble does not come along"); float worst = 0, x, z; static const float W[6][2] = { { 10, -14 }, { 30, 0 }, { 24, 8 }, { -20, 10 }, { -28, -6 }, { 0, -16 } };
        for (int k = 0; k < 6; k++) { bigo_isle_at(&Z.home, W[k][0], W[k][1], &x, &z); put(x, Z.home.pad[0].y, z, x, z - 1); live(8); float d = hypotf(Z.folk[2].x - x, Z.folk[2].z - z); if (d > worst) worst = d; } CHECK(worst < 14.0f, "she is %.0f behind", worst);
        int a_ = 0, b_ = 0; for (int i = 1; i < 4 && !a_; i++) for (int j = -2; j < 3 && !a_; j++) if (bigo_isle(&C, i, j)) { a_ = i; b_ = j; } const BigoIsle q = *bigo_isle(&C, a_, b_); at(q.x, q.z); put(q.x, bigo_isle_land(&C, q.x, q.z), q.z, q.x, q.z - 1); F(2).bond_today = 0; int f = F(2).bond; for (int k = 0; k < 300; k++) tick(0, 0);
        CHECK(R.isles.at && hypotf(Z.folk[2].x - ME->x, Z.folk[2].z - ME->z) < 14.0f, "she is not on the other island (%.0f)", hypotf(Z.folk[2].x - ME->x, Z.folk[2].z - ME->z)); CHECK(F(2).bond > f && Z.speaker == 3 && !holed(Z.words), "she has nothing to say about it: %s", Z.words); if (g_say) printf("  %s\n", Z.words); at(Z.home.x, Z.home.z); night_falls(); CHECK(!Z.minds.along, "in the morning she is at home");
    }
    {   /* fondness takes days; there are four chapters; he brings you things */
        begin(NULL); by_fire(); live(3); int days = 0, told = 0, gifts = 0; for (; days < 14 && F(0).bond < 1000; days++) { Z.met[0] = 1; int f = F(0).bond; Z.have[Z.want[0]][0] += Z.want_n[0]; for (int k = 0; k < 12; k++) { F(0).away = 0; e_talk(0); } CHECK(F(0).bond - f <= 95, "%d fonder in a day", F(0).bond - f); told = F(0).told; night_falls(); by_fire(); live(3); } CHECK(days >= 9 && told == 4, "%d days, %d chapters", days, told);
        for (int i = 0; i < 5; i++) { F(i).bond = 900; F(i).has[1] = 4; Z.met[i] = 1; } for (int d = 0; d < 3; d++) { for (int k = 0; k < 30; k++) { by_fire(); live(20); for (int i = 0; i < 5; i++) gifts += F(i).brought == Z.day; } night_falls(); } CHECK(gifts > 0, "nobody ever brings you anything");
    }
    {   /* kept to the word; and a game from before there was any of this keeps its friends */
        begin(NULL); for (int i = 0; i < 5; i++) { Z.met[i] = 1; Z.hearts[i] = 6; } by_fire(); live(300); int n = bigo_cozy_save(&Z, &R.skate, &local_state.story_clock, a, (int)sizeof a); CHECK(n > 200 && strstr(a, "\nnews "), "%d bytes", n); was = Z; begin(a); int m = bigo_cozy_save(&Z, &R.skate, &local_state.story_clock, b, (int)sizeof b); CHECK(n == m && !memcmp(a, b, (size_t)n), "what is in their heads is not what was (%d, %d)", n, m); CHECK(!memcmp(Z.minds.of[1].likes, was.minds.of[1].likes, sizeof was.minds.of[1].likes) && Z.minds.seq == was.minds.seq, "something is missing");
        char *cut = strstr(a, "minds "); CHECK(cut != NULL, "no minds in the file"); if (cut) *cut = 0; begin(a); CHECK(Z.minds.alive && F(1).bond >= 250 && Z.hearts[1] == 6, "an old friend is a stranger (%d)", F(1).bond);
        unsigned h = 41; for (int k = 0; k < 300; k++) { memcpy(a, b, (size_t)m + 1); for (int j = 0; j < 14; j++) { h = h * 1664525u + 1013904223u; a[8 + (h >> 8) % (unsigned)(m - 8)] = (char)(32 + (h >> 24) % 90u); } memset(&R, 0, sizeof R); bigo_run_start(&R, C.seed, t, 0, damage_hook); bigo_cozy_start(&R, &local_state, &C, a, t); live(2); for (int i = 0; i < 5; i++) { e_talk(i); CHECK(F(i).bond >= 0 && F(i).bond <= 1000 && F(i).craze >= 0 && F(i).craze < SNUG_GOODS && Z.folk[i].x == Z.folk[i].x, "a broken neighbour"); } }
    }
    {   /* words for all of it, that fit */
        for (int i = 0; i < 5; i++) { for (int k = 0; k < 4; k++) { CHECK(strlen(snug_t_story(i, k)) > 40 && strlen(snug_t_story(i, k)) < 250, "%s, chapter %d: %d letters", snug_t_name(i), k, (int)strlen(snug_t_story(i, k))); CHECK(snug_t_hello(i, k)[0], "hello"); for (int j = 0; j < k; j++) CHECK(strcmp(snug_t_story(i, k), snug_t_story(i, j)), "a chapter twice"); } for (int j = 0; j < 5; j++) if (i != j) CHECK(strstr(snug_t_on(i, j), " ") != NULL, "%s has nothing to say of %s", snug_t_name(i), snug_t_name(j)); for (int k = 0; k < 15; k++) CHECK(strlen(snug_t_did(i, k)) > 10 && snug_t_doing(i, k)[0], "%s did %d", snug_t_name(i), k); for (int k = 0; k < 7; k++) CHECK(snug_t_mood(i, k)[0], "mood"); CHECK(strchr(snug_t_mad(i), '*') && strchr(snug_t_given(i, 0), '*') && strchr(snug_t_given(i, 1), '*'), "%s does not say what", snug_t_name(i)); }
        for (int g = 0; g < SNUG_GOODS; g++) { int k = snug_m_kind(g); CHECK(k >= -1 && k < SNUG_KINDS, "%s is of kind %d", snug_good_name(g), k); } for (int k = 0; k < SNUG_KINDS; k++) CHECK(snug_m_kind(snug_m_good(k)) == k, "kind %d", k);
    }
    g_awake = 0;
}

/* what you are about, for the music (bigo_cozy_near) */
static void near_what(void) {
    begin(NULL); float x, y, z; const BigoIsle q = Z.home; for (int i = 0; i < SNUG_FOLK; i++) { Z.folk[i].x = q.x + 400; Z.folk[i].z = q.z; } Z.words_until = 0; Z.shop = Z.work = 0;
    #define NEAR(want, ...) do { const int is = bigo_cozy_near(&R, &C, ME, t); CHECK(is == (want), "%d, not %d: %s", is, want, __VA_ARGS__); } while (0)
    bigo_cozy_bed(&q, 5, &x, &y, &z); put(x, y, z, q.x, q.z); NEAR(1, "in the garden"); bigo_cozy_spot(&q, SNUG_SPOT_BED, &x, &y, &z); put(x, y, z, q.x, q.z); NEAR(2, "at home");
    bigo_cozy_spot(&q, SNUG_SPOT_ORDERS, &x, &y, &z); put(x, y, z, q.x, q.z); NEAR(0, "on the beach"); R.phase = BIGO_PHASE_SNUG; Z.menu = SNUG_MENU_ORDERS; NEAR(3, "at the orders"); Z.menu = SNUG_MENU_BAG; NEAR(0, "looking in the bag"); R.phase = BIGO_PHASE_PLAY; Z.menu = 0;
    for (int i = 0; i < 2; i++) { Z.folk[i].x = ME->x + 4; Z.folk[i].z = ME->z; } NEAR(4, "with two of them"); Z.folk[1].x = q.x + 400; NEAR(0, "with one who says nothing"); Z.speaker = 1; Z.words_until = t + 4000; NEAR(4, "talking"); Z.words_until = 0;
    put(q.x, 0, q.z + q.reach + 40, q.x, q.z); NEAR(5, "out at sea"); ME->x = (float)(C.coast * C.pitch) - 60; NEAR(6, "in the town"); Z.on = 0; NEAR(0, "not in COZYTOWN at all"); Z.on = 1;
}
/* ---- the town on the second island (bigo_town.c has its own test; this is you in it, its streets, and the first days) ------------------------------------------------ */
int town_good(int); int town_plots(void); int town_inn_price(void); int town_plot_price(void); int snug_lessons(void); int snug_lesson_of(int);
#define W Z.town
static int walled(float x, float y, float z, float r) {      /* is there a wall of the level at (x, z), at the height of somebody's chest? */
    for (int i = 0; i < L.count; i++) { const LevelBox *b = &L.boxes[i]; if (b->ramp) continue; if (fabsf(x - b->x) < b->w * 0.5f + r && fabsf(z - b->z) < b->d * 0.5f + r && y + 1.4f > b->y - b->h * 0.5f && y + 1.4f < b->y + b->h * 0.5f) return 1; } return 0;
}
static void hour(int h) { const int m = day_night_clock_minute_of_day(&local_state.story_clock); day_night_clock_tick(&local_state.story_clock, ((h * 60 - m) % 1440 + 1440) % 1440); }
static void stand(float u, float v, float lu, float lv) { const BigoIsle *q = &W.q; const float x = q->pad[0].x + u, z = q->pad[0].z + v; at(x, z); put(x, bigo_town_run_floor(&C, q, x, z), z, q->pad[0].x + lu, q->pad[0].z + lv); idle(160); }
static void houses(void) { if (bigo_city_needs_refresh(&C, ME->x, ME->z)) at(ME->x, ME->z); }
static void town(void) {
    printf("== the town ==\n"); g_awake = 0; bigo_cozy_fresh = 11; begin(NULL); CHECK(W.has && W.t.on && C.town && W.q.kind == BIGO_ISLE_TOWN && W.q.r > 1.5f * Z.home.r, "no town"); if (!W.has) return; const BigoIsle q = W.q; const float X = q.pad[0].x, Z_ = q.pad[0].z;
    /* it keeps clear of every other island */
    for (int a = -1; a < 4; a++) for (int b = -2; b <= 2; b++) { const BigoIsle *o = bigo_isle(&C, a, b); if (!o || o->id == q.id) continue; BigoIsle k = *o; int wet = 0; const float d = hypotf(k.x - q.x, k.z - q.z), cs = (k.x - q.x) / d, sn = (k.z - q.z) / d; const float gap = d - bigo_isle_rim(&q, cs, sn) - bigo_isle_rim(&k, -cs, -sn); CHECK(gap > 60.0f, "%d,%d is %.0f from the town", a, b, gap); (void)wet; }
    /* the first days, one thing after the other */
    idle(400); CHECK(W.lesson == 0, "lesson %d", W.lesson); before(Z.folk[1].x, Z.folk[1].z, 3.0f); bigo_cozy_use(&R, &local_state, t); idle(3000); CHECK(Z.met[1] && W.lesson == 1, "she has said hello: lesson %d (met %d, E %d %s, %s)", W.lesson, Z.met[1], Z.act, Z.say, Z.words);
    for (int k = 0, n = 0; k < Z.lies && n < 3; k++) if (!Z.lie[k].gone) { before(Z.lie[k].x, Z.lie[k].z, 2.0f); if (Z.act == SNUG_DO_TAKE) { bigo_cozy_use(&R, &local_state, t); n++; } } idle(3000); CHECK(W.lesson == 2, "three things: lesson %d (%d)", W.lesson, W.lesson_n); CHECK(bigo_cozy_total(&Z, 32) >= 1, "and nothing to remember it by");
    Z.bed[0].crop = 1; Z.bed[0].wet = 1; idle(3000); CHECK(W.lesson == 3, "the garden: lesson %d", W.lesson); Z.made = 1; idle(3000); CHECK(W.lesson == 4, "the bench: lesson %d", W.lesson); W.lesson_n = 1; idle(3000); CHECK(W.lesson == 5, "a fish: lesson %d", W.lesson); Z.earned = 5; idle(3000); CHECK(W.lesson == 6, "the counter: lesson %d", W.lesson); Z.day = 2; idle(3000); CHECK(W.lesson == 7, "a night: lesson %d", W.lesson);
    /* the ferry, there */
    hour(10); put(Z.home.jx1 - 9.0f, Z.home.jy, Z.home.jz, Z.home.jx1 - 9.0f, Z.home.jz - 5.0f * (float)Z.home.jway); idle(160); CHECK(Z.act == SNUG_DO_FERRY && Z.act_k == 1, "on the jetty: E %d (%s)", Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); CHECK(W.sail == 1, "no ferry"); for (int ms = 0; ms < 2600; ms += 16) { tick(0, 0); houses(); } idle(600);
    CHECK(!W.sail && R.isles.at == q.id && ME->y > q.jy - 0.5f && ME->swims != 2, "the ferry put you down at %.0f %.1f %.0f", ME->x, ME->y, ME->z); CHECK(W.lesson == 8, "and that was the last of it: %d", W.lesson); { int came = 0; for (int k = 0; k < W.t.book_n; k++) came += W.t.book[k].kind == TE_YOU; CHECK(came == 1, "the book says you came %d times", came); }
    /* from the jetty to the square on foot, and along the streets */
    { static const float TO[7][2] = { { -120, 0 }, { 0, 0 }, { 120, 0 }, { 41, 0 }, { 41, 70 }, { -41, 70 }, { -41, -70 } }; for (int k = 0; k < 7; k++) { float d = 0; for (int i = 0; i < 2600; i++) { const float dx = X + TO[k][0] - ME->x, dz = Z_ + TO[k][1] - ME->z; d = hypotf(dx, dz); if (d < 4.0f) break; tick(1, atan2f(-dx, -dz) * 57.29578f); houses(); } CHECK(d < 4.0f, "on the way to (%.0f, %.0f) you get stuck %.0f short, at %.0f %.0f", TO[k][0], TO[k][1], d, ME->x - X, ME->z - Z_); } }
    /* everybody, all day: nobody in a wall, in the sea or in the air; and they do get where they are going */
    { stand(0, 4, 0, -20); int bad = 0, n = 0, late_ = 0, air = 0, moved = 0; for (int h = 6; h < 24; h++) { hour(h); for (int k = 0; k < 62 * 26; k++) { t += 16; bigo_cozy_tick(&R, &local_state, &C, t, 0.016f); if (k % 62 == 0) { day_night_clock_tick(&local_state.story_clock, 1); houses(); }
        if (k % 31 == 0) for (int i = 0; i < TOWN_FOLK; i++) { const TownBody *b = &W.body[i]; if (!W.t.of[i].on || b->hid) continue; n++; moved += b->v > 0; if (walled(b->x, b->y, b->z, 0.1f)) { if (bad++ < 6) printf("  %s: act %d site %d at %.1f %.1f, way %d of %d\n", "in a wall", W.t.of[i].act, W.t.of[i].site, b->x - X, b->z - Z_, b->at, b->n); } const float y = bigo_town_run_floor(&C, &q, b->x, b->z); if (fabsf(b->y - y) > 2.6f || y < 0.3f) air++; if (k > 62 * 20 && b->site != W.t.of[i].site && b->at >= b->n) late_++; } } }
      printf("  %d looks at somebody, %d of them on their way; %d in a wall, %d in the air or the sea\n", n, moved, bad, air); CHECK(n > 8000 && moved > n / 50, "nobody about (%d, %d)", n, moved); CHECK(bad * 400 < n, "%d of %d in a wall", bad, n); CHECK(air * 500 < n, "%d of %d not on the ground", air, n); CHECK(late_ < n / 100, "%d never set off", late_); }
    /* a word with everybody who is up, twice round; what they say is a sentence */
    hour(11); idle(200); int spoke = 0; for (int i = 0; i < TOWN_FOLK; i++) { if (!W.t.of[i].on || W.body[i].hid || W.t.of[i].act == TA_SLEEP) continue; spoke++; W.t.of[i].want = -1; for (int k = 0; k < 15; k++) { if (k == 4) W.t.of[i].you = 60; t += 700; bigo_town_run_talk(&R, i, t); CHECK(Z.speaker == TOWN_SPEAKS + i && strlen(Z.words) > 2 && !strpbrk(Z.words, "^&*"), "somebody says \"%s\"", Z.words); if (g_say && i < 5) printf("    %s\n", Z.words); } CHECK(W.t.of[i].told == 4, "friends, and %d of 4 told", W.t.of[i].told); } CHECK(spoke > 5, "%d people up at eleven", spoke);
    /* up to one of them, and something they would like */
    { int i = -1; for (int k = 0; k < TOWN_FOLK; k++) if (W.t.of[k].on && !W.body[k].hid && !W.body[k].in && W.t.of[k].act != TA_SLEEP && W.body[k].at >= W.body[k].n) i = k; CHECK(i >= 0, "nobody out of doors"); if (i >= 0) { const TownBody *b = &W.body[i]; W.t.of[i].want = 7; memset(Z.have, 0, sizeof Z.have); at(b->x, b->z); put(b->x + 3.0f, b->y, b->z + 3.0f, b->x, b->z); tick(0, ME->yaw); const int g = town_good(7); CHECK(Z.act == SNUG_DO_MEET, "beside somebody: E %d (%s)", Z.act, Z.say); const int who = Z.act_k; W.t.of[who].want = 7; Z.have[g][0] = 1; tick(0, ME->yaw); CHECK(Z.act == SNUG_DO_HAND && Z.act_k == who, "with what they want: E %d (%s)", Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); CHECK(W.t.of[who].want == -1 && !bigo_cozy_total(&Z, g), "they did not take it"); } }
    /* the market, the book, the bag */
    stand(-9, -20.5f, -9, -30); CHECK(Z.act == SNUG_DO_MARKET, "at the counter: E %d (%s)", Z.act, Z.say); { memset(Z.have, 0, sizeof Z.have); Z.have[33][0] = 6; Z.have[33][1] = 1; Z.have[69][0] = 1; const int cash = Z.money, s = W.t.stock[5]; bigo_cozy_use(&R, &local_state, t); CHECK(R.phase == BIGO_PHASE_SNUG && Z.menu == SNUG_MENU_MARKET, "closed"); SnugRow row[SNUG_ROWS_MAX]; CHECK(bigo_cozy_rows(&Z, row, SNUG_ROWS_MAX) == 3, "three things to sell"); Z.sel = 0; CHECK(bigo_cozy_do(&R, &local_state, 1, t) == 1, "fine planks"); Z.sel = 0; CHECK(bigo_cozy_do(&R, &local_state, 1, t) == 1 && Z.money > cash + 15 && W.t.stock[5] == s + 7 && !bigo_cozy_total(&Z, 33), "planks: $%d, %d", Z.money - cash, W.t.stock[5] - s); Z.sel = 0; CHECK(bigo_cozy_do(&R, &local_state, 1, t) == 1 && !bigo_cozy_total(&Z, 69), "a necklace"); Z.page = 1; Z.sel = 5; const int had = Z.money; CHECK(bigo_cozy_do(&R, &local_state, 0, t) == 1 && Z.money < had && bigo_cozy_total(&Z, 33) == 1, "a plank"); W.t.stock[8] = 0; Z.sel = 8; CHECK(bigo_cozy_do(&R, &local_state, 0, t) == -1, "ore out of nowhere"); bigo_cozy_close(&R, t); }
    stand(24, -8.5f, 24, -13); CHECK(Z.act == SNUG_DO_BOOK, "at the book: E %d (%s)", Z.act, Z.say); { bigo_cozy_use(&R, &local_state, t); SnugRow row[SNUG_ROWS_MAX]; CHECK(bigo_cozy_rows(&Z, row, SNUG_ROWS_MAX) == W.t.book_n && row[0].id == W.t.book_n - 1, "the book"); Z.page = 1; CHECK(bigo_cozy_rows(&Z, row, SNUG_ROWS_MAX) == W.t.people, "the people"); Z.page = 2; CHECK(bigo_cozy_rows(&Z, row, SNUG_ROWS_MAX) == W.t.arts, "what was made"); bigo_cozy_close(&R, t); }
    /* a house of your own */
    { int k = -1; for (int p = 0; p < town_plots(); p++) if (!W.t.plot[p].owner && !W.t.plot[p].state) k = p; CHECK(k >= 0, "not a plot left"); float x, z; int face; bigo_isle_plot(&q, k, &x, &z, &face); stand(x - X - 6.0f, z - Z_ + (face == 2 ? 10.0f : -10.0f), x - X - 6.0f, z - Z_); CHECK(Z.act == SNUG_DO_PLOT && Z.act_k == k, "at the stake: E %d (%s)", Z.act, Z.say); Z.money = 10; bigo_cozy_use(&R, &local_state, t); CHECK(!W.t.plot[k].owner, "on credit"); Z.money = 400; bigo_cozy_use(&R, &local_state, t); CHECK(W.t.plot[k].owner == -1 && Z.money == 400 - town_plot_price(), "$%d, owner %d", Z.money, W.t.plot[k].owner);
      for (int d = 0; d < 30 && W.t.plot[k].state != 2; d++) for (int b = 0; b < TOWN_BEATS; b++) bigo_town_beat(&W.t, 0); idle(64); houses(); CHECK(W.t.plot[k].state == 2 && C.house[k] == 3, "it is not built (%d, %d)", W.t.plot[k].state, C.house[k]); at(x, z); CHECK(walled(x + 7.2f, q.pad[0].y, z, 0.1f) || walled(x - 7.2f, q.pad[0].y, z, 0.1f), "a house without walls");
      hour(20); stand(x - X - 1.6f, z - Z_ - (face == 2 ? 2.4f : -2.4f), x - X - 4.8f, z - Z_ - (face == 2 ? 2.4f : -2.4f)); CHECK(Z.act == SNUG_DO_OWN_BED, "by your own bed: E %d (%s)", Z.act, Z.say); int day = Z.day; bigo_cozy_use(&R, &local_state, t); idle(3000); CHECK(Z.day == day + 1 && W.bed == 2 && hypotf(ME->x - x, ME->z - z) < 8.0f && ME->y > q.pad[0].y - 0.5f, "you woke at %.1f %.1f %.1f on day %d", ME->x - x, ME->y, ME->z - z, Z.day); }
    /* a night at the inn, and it is kept */
    hour(20); stand(11, 30, 11, 36); CHECK(Z.act == SNUG_DO_INN || Z.act == SNUG_DO_MEET || Z.act == SNUG_DO_HAND, "at the bar: E %d (%s)", Z.act, Z.say); { Z.act = SNUG_DO_INN; const int day = Z.day, cash = Z.money, td = W.t.day; bigo_cozy_use(&R, &local_state, t); idle(3000); CHECK(Z.day == day + 1 && W.t.day == td + 1 && Z.money == cash - town_inn_price() && W.bed == 1 && bigo_isle_indoors(&C, &q, ME->x, ME->z), "the inn: day %d, the town's %d, $%d", Z.day, W.t.day, Z.money); }
    { static char a[262144], b[262144]; int n = bigo_cozy_save(&Z, &R.skate, &local_state.story_clock, a, (int)sizeof a); CHECK(n > 5000, "%d bytes", n); const unsigned seed = W.t.seed; bigo_cozy_fresh = 12; begin(a); const int m = bigo_cozy_save(&Z, &R.skate, &local_state.story_clock, b, (int)sizeof b); CHECK(n == m && !memcmp(a, b, (size_t)n) && W.t.seed == seed, "kept and read again (%d, %d)", n, m); CHECK(bigo_isle_on(&C, ME->x, ME->z) && bigo_isle_on(&C, ME->x, ME->z)->id == q.id, "you slept at the inn and woke somewhere else");
      begin(NULL); CHECK(W.t.seed != seed, "a new game has the same people"); begin("snugpit 1\nday 30\nmoney 500\n"); CHECK(W.lesson == snug_lessons() && W.t.on && W.t.day == 30 && W.bed == 0, "a game from before there was a town: lesson %d, day %d", W.lesson, W.t.day); }
    /* and home */
    at(W.q.jx1, W.q.jz); put(W.q.jx1 - 9.0f, W.q.jy, W.q.jz, W.q.jx1 - 9.0f, W.q.jz - 5.0f * (float)W.q.jway); idle(160); CHECK(Z.act == SNUG_DO_FERRY && Z.act_k == 2, "on the town's jetty: E %d (%s)", Z.act, Z.say); bigo_cozy_use(&R, &local_state, t); for (int ms = 0; ms < 2600; ms += 16) { tick(0, 0); houses(); } CHECK(R.isles.at == Z.home.id, "the ferry home");
    /* STORY's sea and ARCADE's are as they were */
    bigo_city_init_kind(&C, (unsigned)story_city(), BIGO_KIND_CLASSIC); CHECK(!C.town && bigo_isle(&C, 1, 0) != NULL ? bigo_isle(&C, 1, 0)->kind != BIGO_ISLE_TOWN : !C.town, "a town in STORY");
    #undef W
}
int main(int argc, char **argv) {
    int part = 0; for (int k = 1; k < argc; k++) if (!strcmp(argv[k], "say")) g_say = 1; else part = atoi(argv[k]);
    if (!part || part == 1) { rules(); once(); bench(); near_what(); }
    if (!part || part == 2) { int built = weeks(42, 1); CHECK(built == SNUG_PROJECTS, "six weeks and the village has %d of %d", built, SNUG_PROJECTS); kept(); int second = weeks(5, 2); CHECK(second <= 4, "everything in five days (%d)", second); }
    if (!part || part == 3) gentle();
    if (!part || part == 4) folk();
    if (!part || part == 5) town();
    printf("%s: %d checks, %d failed\n", g_fail ? "FAIL" : "ok", g_checks, g_fail);
    return g_fail != 0;
}