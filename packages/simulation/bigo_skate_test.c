/* bigo_skate_test.c -- `make test-bigo-skate`: SNUGPIT's skateboard, headless.
 *
 * Founder 2027-01-01 (docs2/specs/BIGO_SKATE.md): "ollie grind kickflip is enough". On the haven, on its slab and off its jetty, through the real
 * local_update and the real boxes: pushing, rolling, steering, hills, ramps, an ollie, a kickflip, one that comes too late, every edge that is there to be
 * ground, walls, water; that nobody on his feet notices any of it; that the other modes' islands are what they were; and a quarter of an hour of random keys.
 * `./bin/bigo_skate_test say` tells how each went. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_water.h"
#include "../world/bigo_isles.h"
#include "witness_ai.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
int story_city(void); int skate_pieces(void); int skate_piece(int, int); int skate_most_mu(void); int skate_top_mu(int); int skate_flip_ticks(void); int skate_snug(int); int skate_turn_cdeg(int); int skate_slab_long_u(void); int skate_slab_wide_u(void);
static int g_fail, g_checks, g_say;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
#define SAY(...) do { if (g_say) { printf("  "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static CustomLevelData L; static BigoCity C; static BigoRun R; static unsigned t = 1000; static int g_heard;
#define ME (&local_state.players[0])
#define K R.skate
#define Q R.cozy.home

static void at(float x, float z) {
    static float f[12][LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX]; bigo_city_build_at(&C, &L, x, z);
    for (int i = 0; i < L.count; i++) { const LevelBox *b = &L.boxes[i]; const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z }; for (int k = 0; k < 12; k++) f[k][i] = v[k]; mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp; }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares); phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    for (int i = 0; i < L.material_count; i++) g_custom_level_material_friction[i] = L.materials[i].friction;
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z); phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void begin(const char *saved) {
    t += 200000u; srand(3); local_init_match(1, MODE_ZOMBIES); bigo_city_init_kind(&C, (unsigned)story_city(), BIGO_KIND_CLASSIC | BIGO_KIND_SLAB); g_level_no_auto_traffic = 1; for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    BigoIsle q; CHECK(bigo_cozy_home(&C, &q) && q.slab, "no slab"); at(q.x, q.z);
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE; local_state.story_phase = STORY_PHASE_PLAYING; phys_respawn(ME, t); witness_ai_reset(5u, t);
    bigo_run_start(&R, C.seed, t, 0, NULL); CHECK(bigo_cozy_start(&R, &local_state, &C, saved, t), "it did not start"); R.cozy.minds.still = 1; at(ME->x, ME->z);
    bigo_sea_begin(&R, &C); phys_set_water_hook(bigo_sea_body); bigo_skate_begin(&R, &C, phys_under, phys_edge_near); phys_set_board_hook(bigo_skate_body);
}
static void tick(float fwd, float str, int jump) {
    t += 16; local_update(fwd, str, ME->yaw, 0, 0, WPN_KNIFE, jump, 0, 0, 0, 0, 0, NULL, t); bigo_run_tick(&R, &local_state, &C, t); g_heard |= K.heard; K.heard = 0;
}
static void put(float x, float y, float z, float yaw) { ME->x = x; ME->y = y + 0.05f; ME->z = z; ME->vx = ME->vy = ME->vz = 0; ME->yaw = yaw; ME->on_ground = 1; bigo_skate_off(&R, ME); for (int k = 0; k < 20; k++) tick(0, 0, 0); }
static void mount(void) { CHECK(bigo_skate_toggle(&R, ME, t) == 1 && K.on, "not on it (ground %d, water %d)", ME->on_ground, ME->swims); }
static float speed(void) { return sqrtf(ME->vx * ME->vx + ME->vz * ME->vz); }
static const char *words(void) { static char b[160]; float f; bigo_skate_says(&K, t, b, (int)sizeof b, &f); return b; }
/* on the slab: (x, z) from its middle; yaw -90 looks along +x, 90 along -x */
static void slab(float x, float z, float yaw, float v) { put(Q.skx + x, Q.sky, Q.skz + z, yaw); mount(); K.v = v; }
static float ground(void) { float y = -99, n[3]; phys_under(ME->x, ME->y + 1.0f, ME->z, 60.0f, &y, n); return y; }

/* ---- the numbers, and the slab ------------------------------------------------------------------------------------------------------------------ */
static void rules(void) {
    for (int k = 1; k < 5; k++) CHECK(skate_top_mu(k) > skate_top_mu(k - 1), "ground %d", k);
    CHECK(skate_top_mu(4) > 950, "on foot you are faster"); for (int v = 0; v < 2400; v += 10) CHECK(skate_turn_cdeg(v) >= 140 && skate_turn_cdeg(v) <= 900 && skate_turn_cdeg(v + 10) <= skate_turn_cdeg(v), "round a corner at %d: %d", v, skate_turn_cdeg(v));
    for (int k = 0; k < 20; k++) CHECK(skate_snug(k + 1) >= skate_snug(k) && skate_snug(k) <= 30, "snug");
    const float l = (float)skate_slab_long_u() * 50.0f, w = (float)skate_slab_wide_u() * 50.0f; for (int k = 0; k < skate_pieces(); k++) { CHECK(skate_piece(k, 4) > 0 && skate_piece(k, 5) > 0 && skate_piece(k, 6) > 0, "piece %d is nothing", k); if (k < 19) CHECK(fabsf((float)skate_piece(k, 1)) + 0.5f * (float)skate_piece(k, 4) <= l + 1 && fabsf((float)skate_piece(k, 3)) + 0.5f * (float)skate_piece(k, 6) <= w + 1, "piece %d hangs over", k); }
    /* nobody else's island has one, and theirs is what it was */
    static BigoCity a, b; static CustomLevelData la, lb; bigo_city_init_kind(&a, (unsigned)story_city(), BIGO_KIND_CLASSIC); bigo_city_init_kind(&b, (unsigned)story_city(), BIGO_KIND_CLASSIC | BIGO_KIND_SLAB); CHECK(a.key != b.key && a.kind == b.kind && a.campus == b.campus && a.coast == b.coast, "another city");
    BigoIsle p = *bigo_isle(&a, 0, 0), q = *bigo_isle(&b, 0, 0); CHECK(!p.slab && p.pads == 1 && q.slab && q.pads == 3, "%d %d", p.slab, q.slab); CHECK(p.x == q.x && p.z == q.z && p.jx0 == q.jx0 && p.jx1 == q.jx1 && p.jz == q.jz && p.fx == q.fx && p.fy == q.fy, "the village has moved");
    for (int k = 1; k < 12; k++) for (int j = -3; j < 4; j++) { const BigoIsle *u = bigo_isle(&a, k, j); if (!u) continue; BigoIsle x = *u, y = *bigo_isle(&b, k, j); if (k == 1 && j == 0) { CHECK(y.kind == BIGO_ISLE_TOWN && !y.slab, "the town's island is not there"); continue; } CHECK(x.h == y.h && x.pads == y.pads && !y.slab && x.tx == y.tx, "island %d %d", k, j); }
    bigo_city_build_at(&a, &la, p.x, p.z); bigo_city_build_at(&b, &lb, q.x, q.z); SAY("the island: %d boxes, with the slab %d. Its middle is at %.0f %.1f %.0f, the fire at %.0f %.0f", la.count, lb.count, q.skx, q.sky, q.skz, q.fx, q.fz); CHECK(lb.count >= la.count + skate_pieces() - 12 && !b.over, "%d boxes, then %d; no room for %d", la.count, lb.count, b.over);
    /* level, dry, and nothing grows through it */
    for (float x = -54; x <= 54; x += 3) for (float z = -21; z <= 21; z += 3) { const float y = bigo_isle_land(&b, q.skx + x, q.skz + z); CHECK(y < q.sky - 0.02f && y > q.sky - 0.72f, "the ground under it at %.0f %.0f: %.2f under", x, z, q.sky - y); float up; CHECK(bigo_isle_slab_y(&q, q.skx + x, q.skz + z, &up) && up >= q.sky && up < q.sky + 4.3f, "a neighbour on it"); }
    for (int k = 0; k < 400; k++) { float x, y, z; unsigned h; if (k < bigo_isle_trees(&q) && bigo_isle_tree_at(&b, &q, k, &x, &y, &z, &h)) CHECK(fabsf(x - q.skx) > 57 || fabsf(z - q.skz) > 23, "a tree on it"); }
}

/* ---- rolling ------------------------------------------------------------------------------------------------------------------------------------- */
static void rolls(void) {
    begin(NULL); slab(-30, 19, -90, 0); CHECK(fabsf(K.head + 90) < 1, "it points %.0f", K.head); int n = 0; for (; n < 60; n++) tick(1, 0, 0); CHECK(K.v > 0.2f && K.v < 0.6f && ME->rides == 1, "%.2f after a push", K.v); CHECK(g_heard & SKATE_HEARD_PUSH, "a push is silent"); CHECK(fabsf(ME->z - Q.skz - 19) < 0.5f, "it does not roll straight: %.2f", ME->z - Q.skz);
    /* it rolls on, for a good while; and a foot down stops it */
    slab(-34, 19, -90, 1.0f); for (n = 0; n < 55; n++) tick(0, 0, 0); CHECK(K.v > 0.80f && K.ground == SKATE_ON_HARD, "it rolls badly: %.2f on %d", K.v, K.ground); for (n = 0; n < 60 && K.v > 0.01f; n++) tick(-1, 0, 0); CHECK(n < 45, "it does not stop"); SAY("stopped in %d", n);
    /* round: a whole turn, both ways */
    for (int s = -1; s <= 1; s += 2) { slab(0, 18, -90, 0); float a = 0, was = K.head; for (n = 0; n < 200 && fabsf(a) < 360; n++) { tick(0, (float)s, 0); float d = K.head - was; while (d > 180) d -= 360; while (d < -180) d += 360; a += d; was = K.head; } CHECK(n < 80 && a * (float)s < 0, "on the spot: %.0f in %d", a, n); }
    slab(-20, 2, -90, 1.0f); for (n = 0; n < 11; n++) tick(0, 1, 0); CHECK(ME->z > Q.skz + 3.0f && ME->vx > 0, "D does not go right"); CHECK(K.v > 0.8f, "a corner takes too much");
    /* down the hill to the jetty, and up it */
    float px, pz, qx, qz; bigo_isle_path(&Q, 0.42f, &px, &pz); bigo_isle_path(&Q, 0.30f, &qx, &qz); put(px, bigo_isle_land(&C, px, pz), pz, atan2f(px - qx, pz - qz) * 57.29578f); mount(); K.v = 0.3f; float fast = 0; for (n = 0; n < 200; n++) { tick(0, 0, 0); if (K.v > fast) fast = K.v; }
    SAY("down the path without a push: from 0.30 to %.2f, on %d", fast, K.ground); CHECK(fast > 0.33f, "a hill gives nothing: %.2f", fast);
    /* up the bank and back: what goes up comes down again, no faster; and not backwards, he has turned round (switch), once */
    slab(-20, 18, 90, 0.52f); float high = 0, back = 0; int turns = 0, sw = K.sw; int down = 0; for (n = 0; n < 400 && down < 30; n++) { tick(0, 0, 0); down += turns > 0; high = fmaxf(high, ME->y - Q.sky); if (K.sw != sw) { turns++; sw = K.sw; } if (turns) back = fmaxf(back, K.v); CHECK(K.v > -0.06f, "backwards, at %.2f", K.v); } SAY("up the bank at 0.52: %.1f high, and back, switch, at %.2f", high, back); CHECK(high > 1.0f && high < 4.2f && back > 0.25f && back < 0.56f && turns == 1, "the bank: %.2f high, back at %.2f, %d turns", high, back, turns); CHECK(fabsf(fabsf(K.head) - 90) < 25 && K.head < 0, "he looks %.0f", K.head);
    /* over the top of the box in the middle: off its ramp you fly */
    slab(-34, -5, -90, 1.15f); int air = 0; high = 0; for (n = 0; n < 60; n++) { tick(0, 0, 0); air += K.air > 0; high = fmaxf(high, ME->y - Q.sky); } SAY("up its ramp at 1.15: %.1f high, %d ticks in the air", high, air); CHECK(high > 2.9f && air > 8, "no flight: %.2f, %d", high, air); CHECK(!ME->rides || ME->on_ground || K.air, "where is it");
    /* the same slowly: it stays on it, up, along and down */
    slab(-34, -5, -90, 0.72f); air = 0; for (n = 0; n < 130; n++) { tick(1, 0, 0); if (K.v > 0.62f) K.v = 0.62f; air = K.air > air ? K.air : air; if (ME->x > Q.skx + 24) break; } CHECK(air < 14 && ME->x > Q.skx + 20, "slowly over it: %d ticks up, at %.1f", air, ME->x - Q.skx);
    /* into the ledge, head on: a bump, and nobody through it */
    slab(-4, 2, 180, 1.0f); g_heard = 0; for (n = 0; n < 40; n++) tick(0, 0, 0); CHECK(ME->z - Q.skz < 9.1f && (g_heard & SKATE_HEARD_BUMP) && fabsf(K.v) < 0.1f, "through a wall: %.1f, %.2f", ME->z - Q.skz, K.v); CHECK(K.on, "thrown off");
    /* and with a foot down all the way: a bump, he turns round, and that same foot takes him away from it */
    for (int how = 0; how < 3; how++) { slab(-4, 2, how == 2 ? 155 : 180, 1.0f); const int was = K.sw; int bumps = 0; float away = 99; for (n = 0; n < 60 && away > 5.5f; n++) { g_heard = 0; K.foot = how == 1; tick(how != 1, 0, 0); if (g_heard & SKATE_HEARD_BUMP) bumps++; if (bumps && K.sw != was) away = fminf(away, ME->z - Q.skz); } K.foot = 0; SAY("into the ledge, pushing on: %d bump, and then %.1f from it", bumps, 9.0f - away); if (how < 2) CHECK(bumps == 1 && K.sw != was && away < 6.0f && K.v > 0.2f, "pushing at a wall: %d bumps, %.1f, %.2f", bumps, away, K.v); }
    /* held back, he does roll back: that is what it is for */
    slab(0, 19, -90, 0); { const int was = K.sw; for (n = 0; n < 90; n++) tick(-1, 0, 0); CHECK(K.sw == was && K.v <= 0, "S turns him round"); }
    /* along it, a little into it: it goes on */
    slab(-18, 7.6f, -106, 0.9f); for (n = 0; n < 30; n++) tick(0, 0, 0); CHECK(K.v > 0.6f && ME->x > Q.skx - 2 && ME->z - Q.skz < 9.2f, "along a wall: %.2f", K.v);
}

/* ---- the three of them ------------------------------------------------------------------------------------------------------------------------------- */
static int hop(int hold, int again, float *high) {      /* one ollie, the key held so many ticks; again: the key a second time after so many ticks. How long it was in the air */
    int n = 0; *high = 0; const float y0 = ME->y; for (; n < hold; n++) { tick(0, 0, 1); CHECK(!K.air && ME->y < y0 + 0.3f, "it goes off before you let go (%d)", n); } tick(0, 0, 0); CHECK(K.air && !K.wind, "you let go, and nothing");
    for (n = 1; n < 120; n++) { tick(0, 0, again && n >= again && n < again + 3); *high = fmaxf(*high, ME->y - y0); if (n > 3 && !K.air) break; } return n;
}
static void tricks(void) {
    float h, h2; slab(-34, 19, -90, 0.9f); g_heard = 0; int a = hop(2, 0, &h); CHECK((g_heard & SKATE_HEARD_POP) && (g_heard & SKATE_HEARD_LAND) && !(g_heard & SKATE_HEARD_SKETCHY), "%x", g_heard); CHECK(!strcmp(words(), "OLLIE"), "it says %s", words()); CHECK(K.v > 0.8f, "landing costs %.2f", K.v);
    slab(-34, 19, -90, 0.9f); int b = hop(22, 0, &h2); SAY("an ollie: %.1f high and %d ticks; wound up, %.1f and %d", h, a, h2, b); CHECK(h > 4.5f && h < 7.0f && h2 > h + 2.5f && h2 < 11.0f && b > a + 5, "%.1f %.1f", h, h2); CHECK(K.ollies == 2, "%d", K.ollies);
    { float was = 0; for (int w = 1; w < 40; w += 3) { slab(-34, 19, -90, 0.7f); hop(w, 0, &h); CHECK(w > 24 ? fabsf(h - was) < 0.3f : h > was, "%d ticks of it: %.2f after %.2f", w, h, was); was = h; } }
    /* wound up and over the end of something: if you let go just then it still goes. Much later it does not, and that is no flip either */
    for (int late = 3; late < 30; late += 20) { slab(-34, -5, -90, 1.15f); int n = 0, o = K.ollies, f = K.flips; for (; n < 60 && !K.air; n++) tick(0, 0, 1); CHECK(K.air && K.wind, "it does not leave the ramp"); for (n = 0; n < late && K.air; n++) tick(0, 0, 1); tick(0, 0, 0); tick(0, 0, 0); CHECK(late < 9 ? K.ollies == o + 1 : K.ollies <= o + 1, "%d late: %d", late, K.ollies - o); CHECK(!K.flip && K.flips == f && !K.wind, "a flip"); }
    slab(-34, 19, -90, 0.9f);
    { const int o = K.ollies; for (int k = 0; k < 30; k++) tick(0, 0, 1); CHECK(!K.air && K.ollies == o, "holding the key down it hops"); bigo_skate_off(&R, ME); tick(0, 0, 0); CHECK(!K.air && K.ollies == o && !K.wind, "off it, it still goes"); }
    /* once round, in time: and too late for it */
    slab(-34, 19, -90, 0.9f); int f = K.flips; R.cozy.snug = 300; g_heard = 0; hop(2, 4, &h); CHECK(K.flips == f + 1 && !strcmp(words(), "KICKFLIP") && K.done == 1, "%d, it says %s", K.flips - f, words()); CHECK((g_heard & SKATE_HEARD_FLIP) && (g_heard & SKATE_HEARD_CATCH), "%x", g_heard); tick(0, 0, 0); CHECK(R.cozy.snug > 300, "and nobody is any snugger");
    slab(-34, 19, -90, 0.9f); hop(2, 20, &h); CHECK(K.sketchy && K.done == 2 && K.v < 0.5f && K.on && ME->health == 100, "too late, and it is landed: %s, %.2f", words(), K.v); for (int k = 0; k < 110; k++) tick(1, 0, 0); CHECK(K.v > 0.45f, "it never gets going again");
    { slab(-34, 19, -90, 0.9f); K.want_flip = 0; tick(0, 0, 1); for (int k = 0; k < 6; k++) tick(0, 0, 0); K.want_flip = 1; tick(0, 0, 0); CHECK(K.flip == 1, "a click does not flip it"); for (int k = 0; k < 60; k++) tick(0, 0, 0); CHECK(K.done == 1, "%s", words()); }
    K.want_flip = 1; tick(0, 0, 0); tick(0, 0, 0); CHECK(!K.flip, "a flip on the ground");
}
/* along something `high` over where you roll, its line at z: an ollie so many units before it, and how far it slid */
static float slide(float x, float z, float v, float over, const char *what) {
    slab(x, z, -90, v); int n = 0, on = 0; float y = 0, far_ = 0; hop(3, 0, &y); (void)over;
    for (n = 0; n < 200 && !K.grind; n++) { if (!K.air) break; tick(0, 0, 0); } on = K.grind; float x0 = ME->x; for (n = 0; n < 400 && K.grind; n++) { tick(0, 0, 0); CHECK(ME->rides == 2 || !K.grind, "rides %d", ME->rides); }
    far_ = ME->x - x0; SAY("%s: %s, %.0f units of it, %.1f m. %s", what, on ? "on" : "NOT ON", far_, K.metres, words()); return on ? far_ : 0;
}
/* off a slope less pulls at you than off the flat: the same speed up takes you higher, and for longer */
static void floats(void) {
    float top[2]; int air[2]; for (int k = 0; k < 2; k++) { slab(-34, 19, -90, 0.9f); tick(0, 0, 1); tick(0, 0, 0); ME->vy = 0.6f; K.ramp = k; const float y0 = ME->y; top[k] = 0; for (air[k] = 0; air[k] < 200 && K.air; air[k]++) { tick(0, 0, 0); top[k] = fmaxf(top[k], ME->y - y0); } CHECK(!K.ramp, "down, and it still floats"); }
    SAY("the same hop off the flat: %.1f high, %d ticks; off a ramp: %.1f, %d", top[0], air[0], top[1], air[1]); CHECK(top[1] > top[0] * 1.25f && air[1] > air[0] * 5 / 4, "a ramp gives nothing");
    slab(-34, -5, -90, 1.15f); int n = 0; for (; n < 60 && !K.air; n++) tick(0, 0, 0); CHECK(K.ramp, "off a ramp's end, and it does not know"); slab(-34, -5, -90, 1.0f); for (n = 0; n < 60 && ME->y < Q.sky + 1.6f; n++) tick(0, 0, n > 2); tick(0, 0, 0); CHECK(K.popped && K.ramp, "an ollie off a ramp is off a ramp (%d %d)", K.popped, K.ramp);
    slab(-34, 19, -90, 0.9f); tick(0, 0, 1); tick(0, 0, 0); CHECK(K.popped && !K.ramp, "an ollie off the flat is not");
}
/* pull back in a turn */
static void slides(void) {
    for (int s = -1; s <= 1; s += 2) {
        slab(30, -20, 180, 1.0f); for (int n = 0; n < 3; n++) tick(1, (float)s, 0); const float v0 = K.v; g_heard = 0; float most = 0, go0 = K.head; int n = 0; for (; n < 24; n++) { tick(-1, (float)s, 0); CHECK(K.slide, "it is no slide after %d", n); most = fmaxf(most, fabsf(K.slip)); }
        const float go = atan2f(-ME->vx, -ME->vz) * 57.29578f; float bent = go - go0; while (bent > 180) bent -= 360; while (bent < -180) bent += 360;
        SAY("a power slide: %.0f round, the way it goes bent %.0f, %.2f to %.2f", most, bent, v0, K.v); CHECK(most > 60 && K.slip * (float)s < 0 && (g_heard & SKATE_HEARD_SLIDE) && (K.did & 16), "%.0f round", K.slip); CHECK(K.v > 0.4f * v0 && K.v < 0.92f * v0, "it costs %.2f of %.2f", v0 - K.v, v0); CHECK(bent * (float)s < -15 && fabsf(bent) < 70, "the way it goes bends %.0f", bent);
        /* let go of back: it goes where its nose points, and not at a stand */
        const float nose = K.head, v1 = K.v; for (n = 0; n < 9; n++) tick(0, 0, 0); float off = atan2f(-ME->vx, -ME->vz) * 57.29578f - K.head; while (off > 180) off -= 360; while (off < -180) off += 360; float round_ = K.head - nose; while (round_ > 180) round_ -= 360; while (round_ < -180) round_ += 360; CHECK(!K.slide && fabsf(off) < 12 && fabsf(round_) < 30, "after it: %.0f off, %.0f on", off, round_); CHECK(K.v > 0.55f * v1, "it stops: %.2f from %.2f", K.v, v1);
    }
    slab(-20, 2, -90, 1.0f); for (int n = 0; n < 90; n++) tick(-1, 1, 0); CHECK(!K.slide && fabsf(K.v) < 0.2f, "it slides for ever: %.2f", K.v);      /* held, it ends at a stand */
    slab(-20, 2, -90, 1.0f); for (int n = 0; n < 10; n++) { tick(-1, 0, 0); CHECK(!K.slide, "straight back is the foot"); } slab(-20, 2, -90, 0.25f); tick(-1, 1, 0); CHECK(!K.slide, "a slide at a walk");
    slab(-20, 2, -90, 1.0f); for (int n = 0; n < 20; n++) tick(-1, 1, n > 10); tick(-1, 1, 0); CHECK(K.air && K.popped && !K.slide, "no ollie out of it");
}
static void grinds(void) {
    /* the ledge from either side, the rail from either side, the box's edge */
    float d; slab(-28, 9, -90, 0.9f); int g0 = K.grinds; (void)g0;
    for (int s = -1; s <= 1; s += 2) { d = slide(-30, 11.5f + 2.95f * (float)s, 1.0f, 1.5f, s < 0 ? "the ledge, near side" : "the ledge, far side"); CHECK(d > 15, "%.1f", d); for (int k = 0; k < 60 && K.air; k++) tick(0, 0, 0); CHECK(!K.air && K.done == 1 && strstr(words(), "GRIND"), "after it: %s, %d", words(), K.done); }
    for (int s = -1; s <= 1; s += 2) { d = slide(-34, -16.5f + 1.3f * (float)s, 1.0f, 1.6f, s < 0 ? "the rail, from outside" : "the rail, from inside"); CHECK(d > 18, "%.1f", d); }
    /* ollie, flip, rail, flip out */
    { slab(-36.5f, -15.4f, -90, 1.0f); tick(0, 0, 1); for (int k = 0; k < 4; k++) tick(0, 0, 0); tick(0, 0, 1); int n = 0; for (; n < 60 && !K.grind; n++) tick(0, 0, 0); CHECK(K.grind, "a flip on to the rail: %s", words()); for (n = 0; n < 12; n++) tick(0, 0, 0); tick(0, 0, 1); for (n = 0; n < 4; n++) tick(0, 0, 0); tick(0, 0, 1); for (n = 0; n < 80 && (K.air || K.grind); n++) tick(0, 0, 0);
      SAY("%s", words()); CHECK(!strncmp(words(), "KICKFLIP + GRIND ", 17) && strstr(words(), " M + KICKFLIP") && K.done == 1, "it says: %s (%d)", words(), K.done); }
    /* crossing one is not grinding it: you land on top */
    slab(0, 1.0f, 180, 0.9f); { float h; hop(4, 0, &h); int g = 0; for (int k = 0; k < 20; k++) { tick(0, 0, 0); g |= K.grind; } CHECK(!g, "a grind across the ledge"); }
    /* and holding still beside it is not either */
    slab(0, 8.6f, -90, 0); { int n0 = K.grinds; for (int k = 0; k < 100; k++) tick(0, 0, k % 50 == 10); CHECK(K.grinds == n0, "on the spot"); }
    /* the jetty: its planks' edge, out to sea, over the end of it, and in. The board is yours again on the beach */
    { const float z = Q.jz - (float)Q.jway * (Q.jwide * 0.5f - 1.0f); put(Q.jx1 - 4, Q.jy, z, 90); mount(); K.v = 1.0f; float h; tick(0, 0, 1); for (int n = 0; n < 60 && !K.grind; n++) tick(0, 0, 0); CHECK(K.grind, "the jetty has no edge (%.1f %.1f)", ME->x - Q.jx1, ME->y - Q.jy); float x0 = ME->x; for (int n = 0; n < 200 && K.grind; n++) tick(0, 0, 0); SAY("the jetty: %.0f units, then %s", x0 - ME->x, g_heard & SKATE_HEARD_BUMP ? "a post" : "its end"); CHECK(x0 - ME->x > 12, "%.1f", x0 - ME->x); (void)h; }
    put(Q.jx0 + 12, Q.jy, Q.jz, 90); mount(); K.v = 1.0f; for (int n = 0; n < 300 && K.on; n++) tick(1, 0, 0); CHECK(!K.on && ME->swims == 2 && !ME->rides, "into the sea: on %d, swims %d", K.on, ME->swims); CHECK(bigo_skate_toggle(&R, ME, t) == -1, "a board in the water"); CHECK(ME->health == 100 && ME->state == STATE_ALIVE, "hurt");
    /* every long edge of the slab can be ground from somewhere */
    int can = 0; for (int k = 1; k < skate_pieces(); k++) { if (skate_piece(k, 0) || skate_piece(k, 4) < 600 || skate_piece(k, 5) + skate_piece(k, 2) < 90) continue; float a[3], b[3]; int ok = 0; for (int s = -1; s <= 1; s += 2) { const float w = (float)skate_piece(k, 6) * 0.005f, p[3] = { Q.skx + (float)skate_piece(k, 1) * 0.01f, Q.sky + (float)(skate_piece(k, 2) + skate_piece(k, 5)) * 0.01f + 0.1f, Q.skz + (float)skate_piece(k, 3) * 0.01f + (float)s * (w + 0.5f) }; ok |= phys_edge_near(p, 1, 0, 1.85f, -0.9f, 0.55f, 0.76f, 2.4f, 0.62f, a, b); } can += ok; } SAY("%d of the slab's pieces have an edge", can); CHECK(can >= 5, "%d", can);
}

/* ---- and everything else ------------------------------------------------------------------------------------------------------------------------------- */
static void others(void) {
    /* on his feet nobody notices: the same walk with and without the hook */
    float end[2][3]; for (int k = 0; k < 2; k++) { t = 50000000u; begin(NULL); phys_set_board_hook(k ? bigo_skate_body : NULL); put(Q.fx + 20, Q.fy, Q.fz, 0); srand(11); for (int n = 0; n < 1500; n++) { if (n % 40 == 0) ME->yaw = (float)(rand() % 360); tick(rand() % 4 ? 1.0f : 0.0f, (float)(rand() % 3 - 1), rand() % 30 == 0); } end[k][0] = ME->x; end[k][1] = ME->y; end[k][2] = ME->z; } CHECK(!memcmp(end[0], end[1], sizeof end[0]), "walking is another thing now");
    /* kept: how often, the longest; and a game from before there was a board goes on */
    begin(NULL); slab(-34, 19, -90, 0.9f); K.ollies = 41; K.flips = 12; K.grinds = 9; K.best_cm = 3350; K.did = 63; static char a[24576]; int n = bigo_cozy_save(&R.cozy, &K, &local_state.story_clock, a, (int)sizeof a); CHECK(n > 0 && strstr(a, "skate 41 12 9 3350 63"), "not kept"); begin(a); CHECK(K.ollies == 41 && K.flips == 12 && K.grinds == 9 && K.best_cm == 3350 && !K.on, "%d %d %d %d", K.ollies, K.flips, K.grinds, K.best_cm); begin("snugpit 1\nday 4\nmoney 77\n"); CHECK(R.cozy.day == 4 && !K.ollies, "an old game"); begin("snugpit 1\nday 4\nskate -4 99999999999 x\n"); CHECK(K.ollies >= 0 && K.flips >= 0, "a broken one");
    /* into bed, or at the bench, you are off it */
    begin(NULL); { float x, y, z; bigo_cozy_spot(&Q, SNUG_SPOT_BENCH, &x, &y, &z); float dx = Q.fx - x, dz = Q.fz - z, l = sqrtf(dx * dx + dz * dz); put(x + dx / l * 4, y, z + dz / l * 4, atan2f(dx, dz) * 57.29578f); mount(); tick(0, 0, 0); CHECK(R.cozy.act == SNUG_DO_BENCH, "at the bench: %d", R.cozy.act); bigo_cozy_use(&R, &local_state, t); CHECK(!K.on, "on a board at the bench"); bigo_cozy_close(&R, t); }
}
/* ---- the park on its island ---------------------------------------------------------------------------------------------------------------------- */
static BigoIsle P;
/* (x, z) as PARENA has them; deg: 0 along its +x */
static void park(float x, float z, float deg, float v) { const float wx = P.skx - z, wz = P.skz + x; float y = P.sky; bigo_isle_slab_y(&P, wx, wz, &y); if (hypotf(ME->x - P.x, ME->z - P.z) > 150) at(P.x, P.z); put(wx, y, wz, 180.0f - deg); mount(); K.v = v; }
static float px(void) { return ME->z - P.skz; }
/* before the wall, so far from its foot and so far along it, rolling at it `deg` askew */
static void before(const BigoVert *v, float off, float u, float deg, float speed_) { const float d = v->r + off, x = v->x + v->nx * d + v->ax * u, z = v->z + v->nz * d + v->az * u; put(x, v->foot, z, atan2f(v->nx, v->nz) * 57.29578f + deg); mount(); K.v = speed_; }
static float from(const BigoVert *v) { return (ME->x - v->x) * v->nx + (ME->z - v->z) * v->nz; }      /* + before the top of it, - behind */
static float beside(const BigoVert *v) { return (ME->x - v->x) * v->ax + (ME->z - v->z) * v->az; }
/* turning up there: nobody does it for you, and it does not jump */
static void spins(void) {
    /* on the flat. Nothing held: it goes round not at all. D: as long as you hold it, a little faster every tick, and to the right */
    for (int s = -1; s <= 1; s++) { park(-190, 28, 0, 0.9f); for (int n = 0; n < 22; n++) tick(0, 0, 1); tick(0, 0, 0); const float h0 = K.head; float was = K.head, rate = 0, all = 0; for (int n = 0; n < 24; n++) { tick(0, (float)s, 0); float d = K.head - was; while (d > 180) d -= 360; while (d < -180) d += 360; CHECK(fabsf(d) < 10 && fabsf(d - rate) < 1.0f && K.air, "it jumps by %.1f after %.1f", d, rate); all += d; rate = d; was = K.head; } (void)h0; if (s > 0) SAY("held for 24 ticks in the air: %.0f round", all); CHECK(s ? all * (float)s < -120 : fabsf(all) < 0.5f, "%d: %.0f", s, all); }
    /* half way round: switch, and as fast as before. A quarter: across the way you go, and that is sketchy. A little: it costs a little */
    for (int k = 0; k < 4; k++) { static const float TO[4] = { 180, 90, 30, 0 }; park(-190, 28, 0, 0.9f); const float went = K.head; for (int n = 0; n < 22; n++) tick(0, 0, 1); tick(0, 0, 0); const int sw = K.sw; for (int n = 0; n < 80 && K.air; n++) { const float left = TO[k] - K.spun, coast = K.whirl * 3.0f; tick(0, left > coast + 4 ? 1.0f : 0.0f, 0); } for (int n = 0; n < 12; n++) tick(0, 0, 0); float off = K.head - went; while (off > 180) off -= 360; while (off < -180) off += 360; SAY("an ollie and %.0f round: %s at %.2f, %s, %.0f off", TO[k], K.sw != sw ? "switch" : "as before", K.v, words(), off);
        if (k == 0) CHECK(K.sw != sw && K.v > 0.80f && !strcmp(words(), "180") && K.done == 1 && ME->vz > 0.7f && (K.did & 64), "%s %.2f", words(), K.v); if (k == 1) CHECK(K.done == 2 && K.v < 0.5f, "%s %.2f", words(), K.v); if (k == 2) CHECK(K.sw == sw && K.done == 1 && K.v > 0.65f && K.v < 0.86f && !strcmp(words(), "OLLIE"), "%s %.2f", words(), K.v); if (k == 3) CHECK(K.sw == sw && K.v > 0.82f, "%.2f", K.v); }
    /* over a wall: let be, he comes down backwards, switch. Turned by hand, as he went up; and all the way, if he is high enough */
    BigoVert v; bigo_isle_vert(&P, 0, &v); for (int k = 0; k < 4; k++) { static const float TO[4] = { 0, 180, 360, 90 }; for (int s = -1; s <= 1; s += 2) { before(&v, 9, 0, 0, k == 2 ? 1.45f : 1.2f); const int sw = K.sw; int n = 0; while (n++ < 90 && !K.vair) tick(0, 0, 0); CHECK(fabsf(K.nose) < 1, "it turns on the way up: %.0f", K.nose); float was = K.nose; for (n = 0; n < 120 && K.vair; n++) { const float left = TO[k] - K.spun * (float)s, coast = K.whirl * (float)s * 3.0f; tick(0, left > coast + 4 ? (float)s : 0.0f, 0); float d = K.nose - was; while (d > 180) d -= 360; while (d < -180) d += 360; if (K.vair) CHECK(fabsf(d) < 10, "it jumps by %.0f", d); if (!k && K.vair) CHECK(fabsf(K.nose) < 1, "nobody turned it: %.0f", K.nose); was = K.nose; } for (n = 0; n < 4; n++) tick(0, 0, 0); if (s > 0) SAY("over the wall and %.0f round: %s, %s", TO[k], K.sw != sw ? "switch" : "as before", words()); static const char *const W[4] = { "", "180", "360", "" }; CHECK(k == 3 ? K.sketchy : (K.sw != sw) == (k != 1) && !K.sketchy && !strcmp(words(), W[k]), "%.0f: %s, sketchy %d", TO[k], words(), K.sketchy); for (n = 0; n < 60; n++) tick(0, 0, 0); CHECK(from(&v) > v.r, "still on it"); } }
    /* a kick turn: not as far as the top, and D */
    { before(&v, 9, 0, 0, 0.62f); const int sw = K.sw; int n = 0; while (n++ < 90 && !(K.vert && K.arc > 0.7f)) tick(0, 0, 0); for (n = 0; n < 120 && K.vert; n++) { float left = 180 - K.nose; while (left > 180) left -= 360; while (left < -180) left += 360; tick(0, fabsf(left) > 25 ? 1.0f : 0.0f, 0); } SAY("a kick turn: %s", K.sw == sw ? "round" : "NOT ROUND"); CHECK(K.sw == sw && !K.vert && K.on, "no kick turn: %d", n); }
    /* what you had at the bottom you have there again, and no more; and a ramp gives you nothing either */
    for (int k = 0; k < 3; k++) { before(&v, 6, 0, 0, 0.7f + 0.3f * (float)k); int n = 0; for (; n < 20 && !K.vert; n++) tick(0, 0, 0); const float v0 = K.v; for (; n < 300 && K.vert; n++) tick(0, 0, 0); SAY("up the wall at %.2f, and away from it at %.2f", v0, K.v); CHECK(K.v > v0 * 0.88f && K.v <= v0 + 0.005f, "%.2f, then %.2f", v0, K.v); }
    slab(-34, -5, -90, 1.15f); { int n = 0; for (; n < 60 && !K.air; n++) tick(0, 0, 0); const float fly = hypotf(hypotf(ME->vx, ME->vz), ME->vy); SAY("up a ramp at 1.15: off it at %.2f", fly); CHECK(fly < 1.13f && fly > 0.9f, "%.2f off a ramp", fly); }
    /* down on a slope a fall is speed; on the flat it is none */
    { float got[2]; for (int k = 0; k < 2; k++) { park(k ? -109 : -75, k ? 9 : 28, 0, 0.5f); ME->y += 7; ME->on_ground = 0; ME->vy = 0; ME->vx = 0; ME->vz = 0.5f; K.air = 3; K.y = ME->y; int n = 0; for (; n < 60 && K.air; n++) tick(0, 0, 0); got[k] = K.v; } SAY("seven units down at 0.50: on the flat %.2f, on the far side of the table %.2f", got[0], got[1]); CHECK(got[0] > 0.44f && got[0] < 0.52f && got[1] > got[0] + 0.08f, "%.2f %.2f", got[0], got[1]); }
}
/* the walls: quarters of a circle */
static void verts(void) {
    BigoVert v; const int all = bigo_isle_verts(&P); CHECK(all >= 6, "%d of them", all); int behind = 0;
    for (int k = 0; bigo_isle_vert(&P, k, &v); k++) {
        CHECK(fabsf(hypotf(v.nx, v.nz) - 1) < 1e-4f && fabsf(v.nx * v.ax + v.nz * v.az) < 1e-4f && v.r > 6 && v.half > 30, "wall %d", k); CHECK(fabsf(v.x - P.skx) <= 92.5f && fabsf(v.z - P.skz) <= 219.5f, "wall %d hangs over", k);
        /* what stands there is a hair under the circle, and nowhere over it */
        for (int a = 1; a < 18; a++) for (int u = -2; u <= 2; u++) { const float w = 0.0872665f * (float)a, d = v.r * (1 - sinf(w)), h = v.foot + v.r * (1 - cosf(w)); float y, n[3]; if (d < 0.3f) continue; CHECK(phys_under(v.x + v.nx * d + v.ax * v.half * 0.45f * (float)u, h + 1.2f, v.z + v.nz * d + v.az * v.half * 0.45f * (float)u, 4, &y, n) && y < h + 0.02f && y > h - 0.45f, "wall %d at %.0f degrees: %.2f over the circle", k, w * 57.3f, y - h); }
        /* how high, by how fast: part of the way; over the top; a long way over it. Straight up, and down again on the same wall */
        float was = 0; for (int f = 0; f < 4; f++) {
            static const float V[4] = { 0.6f, 0.98f, 1.18f, 1.4f }; before(&v, 9, 0, 0, V[f]); const int sw = K.sw; float high = 0, over = 0, wide = 0; int n = 0, flew = 0; g_heard = 0;
            for (; n < 260 && (n < 30 || K.vert); n++) { tick(0, 0, 0); high = fmaxf(high, ME->y - v.foot); over = fmaxf(over, K.over); wide = fmaxf(wide, fabsf(beside(&v))); flew |= K.vair; behind += from(&v) < -0.1f; if (K.vair) CHECK(fabsf(from(&v)) < 0.2f && ME->rides == 2, "off the wall in the air: %.2f", from(&v)); }
            CHECK(!K.vert && K.on && K.sw != sw && !(g_heard & SKATE_HEARD_SKETCHY), "it never comes down again (%d ticks)", n); CHECK(high > was + 1.0f && wide < 0.3f, "at %.2f it is %.2f high, and %.1f aside", V[f], high, wide); CHECK(f ? flew && over > 0.3f : !flew && high < v.r, "at %.2f: %.1f over the top", V[f], over); was = high; if (!k) SAY("up the end wall at %.2f: %.1f high, %.1f over the top of it", V[f], high, over);
            float off = atan2f(v.nx, v.nz) * 57.29578f + 180 - K.head; while (off > 180) off -= 360; while (off < -180) off += 360; CHECK(fabsf(off) < 6 && K.v > 0.45f * V[f] && K.v < V[f] + 0.06f, "away from it: %.0f off, %.2f after %.2f", off, K.v, V[f]);
        }
        /* askew, and near its ends: along it, never round behind it and never off the end up there */
        for (int e = -1; e <= 1; e += 2) for (int a = 20; a <= 60; a += 20) { before(&v, 9, (float)e * (v.half - 14), (float)(-e * a), 1.3f); int n = 0; for (; n < 260 && K.on; n++) { tick(0, 0, 0); behind += K.vert == k + 1 && (from(&v) < -0.1f || (K.vair && fabsf(beside(&v)) > v.half)); } }
    }
    CHECK(!behind, "%d ticks behind a wall", behind);
    /* the half pipe: to and fro between two of them, pumping */
    { bigo_isle_vert(&P, 3, &v); before(&v, 12, 0, 0, 0.8f); float top[24] = { 0 }; int airs = 0, was = 0, n = 0, out = 0; for (; n < 1500; n++) { K.foot = 1; tick(0, 0, 0); if (K.vair) top[airs] = fmaxf(top[airs], K.over); if (was && !K.vair && airs < 23) airs++; was = K.vair; out += !K.on || (!K.vert && fabsf(beside(&v)) > v.half); } K.foot = 0; SAY("the half pipe, pumping: %d airs, %.1f over the top, then %.1f, %.1f, %.1f ... %.1f", airs, top[0], top[1], top[2], top[3], top[airs - 1 > 0 ? airs - 1 : 0]); CHECK(airs >= 8 && !out && top[3] > top[0] + 1 && top[airs - 1] > 5 && top[airs - 1] < 20, "%d airs, %d out", airs, out); }
    /* an ollie at the top takes you higher; a flip up there, and it is landed; one begun too late is not; words */
    bigo_isle_vert(&P, 0, &v); { float h[2]; for (int o = 0; o < 2; o++) { before(&v, 9, 0, 0, 1.1f); h[o] = 0; int n = 0, rel = 0; for (; n < 200 && (n < 30 || K.vert); n++) { const int hold = o && !rel && K.arc < 1.1f; if (o && !hold) rel = 1; tick(0, 0, hold); h[o] = fmaxf(h[o], K.over); } if (o) CHECK(!strcmp(words(), "OLLIE") && K.done == 1, "%s %d", words(), K.done); } SAY("over the top at 1.1: %.1f, with an ollie wound up %.1f", h[0], h[1]); CHECK(h[1] > h[0] + 2, "%.1f %.1f", h[0], h[1]); }
    for (int late = 0; late < 2; late++) { before(&v, 9, 0, 0, 1.2f); const int f = K.flips; int n = 0; while (n++ < 90 && !K.vair) tick(0, 0, 0); CHECK(K.vair, "not over the top"); while (late && (K.vs > 0 || K.over > 2.5f)) tick(0, 0, 0); K.want_flip = 1; tick(0, 0, 0); CHECK(K.flip == 1 && !K.wind, "no flip up there"); for (n = 0; n < 90 && K.vair; n++) tick(0, 0, 0); tick(0, 0, 0); CHECK(late ? K.done == 2 && K.sketchy : K.flips == f + 1 && K.done == 1 && !strcmp(words(), "KICKFLIP"), "%s: %s, %d", late ? "too late" : "in time", words(), K.done); for (n = 0; n < 60; n++) tick(0, 0, 0); CHECK(K.on && ME->health == 100, "hurt"); }
    /* hardly over the top and fast along it: on the pipe */
    { int on = 0; float m = 0; for (int a = 30; a < 76 && !on; a += 3) for (int s = 0; s < 6 && !on; s++) { before(&v, 6, 30, (float)a, 1.05f + 0.08f * (float)s); for (int n = 0; n < 160 && !on; n++) { tick(0, 0, 0); on = K.grind; } for (int n = 0; n < 200 && K.grind; n++) { tick(0, 0, 0); m = fmaxf(m, K.metres); } } SAY("along the top of it: %.1f m", m); CHECK(on && m > 3 && K.on, "nobody grinds the top of it"); }
    /* off the platform and in */
    { put(v.x - v.nx * 1.6f, v.foot + v.r + 0.1f, v.z - v.nz * 1.6f, atan2f(-v.nx, -v.nz) * 57.29578f); CHECK(ME->y > v.foot + v.r - 0.5f, "not up there"); mount(); K.v = 0.3f; int in = 0; float fast = 0; for (int n = 0; n < 160; n++) { tick(0, 0, 0); in |= K.vert == 1; fast = fmaxf(fast, K.v); } SAY("dropping in: %.2f at the bottom", fast); CHECK(in && fast > 0.75f && from(&v) > v.r && !(K.sketchy), "no dropping in: %d %.2f", in, fast); }
    /* off it, half way up: you stand there, and fall */
    before(&v, 9, 0, 0, 1.3f); for (int n = 0; n < 60 && !K.vair; n++) tick(0, 0, 0); bigo_skate_toggle(&R, ME, t); CHECK(!K.on && !K.vert && !K.vair, "off it and still on the wall"); for (int n = 0; n < 120; n++) tick(0, 0, 0); CHECK(ME->on_ground && ME->health == 100, "where is he: %.1f", ME->y - v.foot);
}
static void the_park(void) {
    begin(NULL); const BigoIsle *w = bigo_isle(&C, -1, 0); CHECK(w && w->kind == BIGO_ISLE_PARK, "no park"); if (!w) return; P = *w; at(P.x, P.z); CHECK(L.count < 1900 && !C.over, "%d boxes", L.count);
    /* on the concrete it is concrete; and it is level under it */
    for (float x = P.skx - 90; x < P.skx + 91; x += 7) for (float z = P.skz - 217; z < P.skz + 218; z += 7) { const float y = bigo_isle_land(&C, x, z); CHECK(y < P.sky - 0.1f && y > P.sky - 0.7f, "the ground under it at %.0f %.0f: %.2f", x - P.skx, z - P.skz, P.sky - y); }
    float y; int seen = 0; for (int k = 0; k < 1600; k++) { const float x = P.skx - 91 + (float)(k % 40) * 4.66f, z = P.skz - 218 + (float)(k / 40) * 11.1f; float a, n[3]; BigoVert v; int wall = 0; for (int i = 0; bigo_isle_vert(&P, i, &v); i++) { const float d = (x - v.x) * v.nx + (z - v.z) * v.nz, u = (x - v.x) * v.ax + (z - v.z) * v.az; wall |= d < v.r + 0.1f && d > -v.deep - 0.1f && fabsf(u) < v.half + 0.1f; } if (wall) continue; seen++; CHECK(bigo_isle_slab_y(&P, x, z, &y), "off it"); if (phys_under(x, P.sky + 16, z, 24, &a, n)) CHECK(fabsf(a - y) < 0.35f, "at %.1f %.1f it is %.2f high, and stands %.2f", x - P.skx, z - P.skz, y - P.sky, a - P.sky); } CHECK(seen > 900, "%d", seen);
    /* from a stand: a push at a time, and it is the foot that does it */
    { park(-190, 28, 0, 0); int n = 0, feet = 0, was = 0; float most = 0; const float x0 = px(); for (; n < 300 && K.v < 0.8f; n++) { const float v = K.v; tick(1, 0, 0); feet += K.kick && !was; was = K.kick; if (K.v > v + 0.0005f) { CHECK(was, "it gains with both feet on it"); most = fmaxf(most, K.v - v); } }
      SAY("from a stand to %.2f in %d ticks, %d pushes and %.0f units", K.v, n, feet, px() - x0); CHECK(feet >= 3 && feet <= 6 && most < 0.03f && K.v >= 0.8f && n > 90 && n < 200, "%d pushes, %.3f in a tick, %d ticks", feet, most, n); }
    /* the push button: a press is a push, about three and you are flat out; W alone is a good deal slower; and nobody pushes who is going faster than that */
    { float got[3], first = 0, third = 0; int feet[3]; for (int how = 0; how < 3; how++) { park(-190, 28, 0, 0); int was = 0, n = 0; feet[how] = 0; got[how] = 0; for (; n < 150 && px() < 50; n++) { K.foot = how == 1 ? n < 140 : how == 2 ? n % 20 < 4 : 0; tick(how == 0, 0, 0); feet[how] += K.kick && !was; was = K.kick; got[how] = fmaxf(got[how], K.v); if (how == 1 && feet[how] == 1) first = K.v; if (how == 1 && feet[how] <= 3) third = fmaxf(third, K.v); } K.foot = 0; }
      SAY("W: %.2f, %d pushes; the button held: %.2f, %d (%.2f the first, %.2f after three); pressed again and again: %.2f, %d", got[0], feet[0], got[1], feet[1], first, third, got[2], feet[2]); CHECK(got[0] > 0.75f && got[0] < 0.97f && got[1] > 1.05f && got[1] <= 1.181f && got[2] > 1.05f && got[2] <= 1.181f, "%.2f %.2f %.2f", got[0], got[1], got[2]); CHECK(feet[1] >= 3 && feet[1] <= 4 && third > 1.06f && feet[2] >= 3 && feet[2] <= 4 && first > 0.25f && first < 0.5f, "%d %d %.2f", feet[1], feet[2], first);
      park(-190, 28, 0, 0); K.foot = 1; tick(0, 0, 0); K.foot = 0; int pushes = 0, k = 0; for (int n = 0; n < 130; n++) { tick(0, 0, 0); pushes += K.push == 2; k |= K.kick; } CHECK(k && K.v > 0.2f && K.v < 0.45f, "one press: %.2f, %d", K.v, pushes);
      park(-190, 28, 0, 1.4f); K.foot = 1; for (int n = 0; n < 20; n++) { tick(1, 0, 0); CHECK(!K.push, "a foot down at %.2f", K.v); } K.foot = 0; CHECK(K.v > 1.3f, "and it costs speed: %.2f", K.v);
      /* in the air it is no push, nor when you come down with it still held; let go and pressed again, it is */
      park(-190, 28, 0, 0.5f); tick(0, 0, 1); tick(0, 0, 0); for (int n = 0; n < 6; n++) tick(0, 0, 0); CHECK(K.air, "no ollie"); K.foot = 1; for (int n = 0; n < 60; n++) { tick(0, 0, 0); CHECK(!K.push, "a flip that pushes"); } CHECK(!K.air, "still up"); K.foot = 0; tick(0, 0, 0); K.foot = 1; tick(0, 0, 0); CHECK(K.push && K.strong, "pressed again, and nothing"); K.foot = 0; }
    verts(); spins();
    /* from the concrete, between the far walls, over its end and into the bowl */
    park(30, -12, 0, 0.9f); float low = 99; int n = 0, in = 0; for (; n < 700 && !in; n++) { float to = atan2f(-(P.bowx - ME->x), -(P.bowz - ME->z)) * 57.29578f - K.head; while (to > 180) to -= 360; while (to < -180) to += 360; tick(1, px() < 214 || fabsf(to) < 3 ? 0 : to > 0 ? -1.0f : 1.0f, 0); in = hypotf(ME->x - P.bowx, ME->z - P.bowz) < 14; } SAY("along the concrete, and %s the bowl after %d ticks", in ? "in" : "NOT IN", n); CHECK(in && K.on, "the way to the bowl ends at %.0f %.0f", ME->x - P.skx, ME->z - P.skz);
    /* in the bowl: it carries you up the far side and back, and round */
    { float a, nn[3]; phys_under(P.bowx - 47, 30, P.bowz + 4, 40, &a, nn); put(P.bowx - 47, a, P.bowz + 4, -90); } mount(); K.v = 0.05f; for (n = 0; n < 160; n++) { tick(0, 0, 0); low = fminf(low, ME->y); } CHECK(low < 3.0f, "it does not roll in: %.1f", low);
    put(P.bowx, 2.5f, P.bowz + 3, 90); mount(); K.v = 0.95f; float high = 0; int back = 0; const int foot = K.sw; for (n = 0; n < 260; n++) { tick(0, 0, 0); high = fmaxf(high, ME->y); back |= K.sw != foot && K.v > 0.3f; } SAY("across the bowl at 0.95: up to %.1f of %.1f, and %s", high, 10.5f, back ? "back, switch" : "NOT BACK"); CHECK(high > 5.0f && K.on, "%.1f", high); CHECK(back || high > 9.5f, "what goes up stays there");
    /* straight across it with a foot down all the way, from the concrete: the far wall holds you, or sets you down behind it, but not in the sea */
    { int wet = 0; float top = 0; for (int k = -3; k <= 3; k++) { float a = 0, nn[3]; const float x = P.bowx + 6.0f * (float)k, z = P.bowz - 44; phys_under(x, 30, z, 40, &a, nn); put(x, a, z, 180); mount(); K.v = 1.0f; for (n = 0; n < 130; n++) { tick(n < 40, 0, 0); top = fmaxf(top, ME->y); } wet += !K.on; } SAY("across it at full speed: up to %.1f, %d of 7 in the sea", top, wet); CHECK(!wet, "%d of 7 went over it into the sea", wet); }
    { float round_ = 0, was = 0; int dry = 1; put(P.bowx - 28, 4.0f, P.bowz + 2, 180); mount(); K.v = 0.9f; was = atan2f(ME->z - P.bowz, ME->x - P.bowx); for (n = 0; n < 240; n++) { const float a = atan2f(ME->z - P.bowz, ME->x - P.bowx); float d = a - was; while (d > 3.14159f) d -= 6.28318f; while (d < -3.14159f) d += 6.28318f; round_ += d; was = a; tick(1, -0.5f, 0); dry &= K.on; } SAY("round the bowl: %.0f degrees of it in %d ticks", fabsf(round_) * 57.3f, n); CHECK(fabsf(round_) > 2.0f && dry, "%.1f", round_); }
    /* no foot of a ramp stops anybody, however fast he comes to it, and wherever he was the tick before */
    { static const float AT[9][3] = { { -160, -46, 0 }, { -148.5f, 9, 0 }, { -64, -42, 0 }, { -64, 47, 0 }, { 20.5f, 58, 0 }, { 71.5f, -38, 0 }, { -91.5f, 9, 180 }, { -28, -42, 180 }, { 114.5f, -38, 180 } }; int stuck = 0; for (int a = 0; a < 9; a++) for (int v = 0; v < 14; v++) { const float s = AT[a][2] > 0 ? -1.0f : 1.0f; park(AT[a][0] - s * (1.6f + 0.13f * (float)v), AT[a][1], AT[a][2], 0.34f + 0.055f * (float)v); float up = 0; for (n = 0; n < 50 && up < 0.5f; n++) { tick(0, 0, 0); up = fmaxf(up, ME->y - P.sky); } if (up < 0.5f) { stuck++; SAY("stopped at the foot at %.0f %.0f", AT[a][0], AT[a][1]); } } CHECK(!stuck, "%d times a ramp's foot stopped him", stuck); }
    /* the gap: fast enough and it is cleared, more easily with an ollie off the end */
    for (int o = 0; o < 2; o++) { park(-166, -46, 0, 1.15f); int hit = 0; g_heard = 0; for (n = 0; n < 200 && px() < -106; n++) { tick(1, 0, o && px() > -162 && px() < -147.5f); hit |= K.v < 0.2f; } SAY("the gap%s: %s", o ? ", with an ollie" : "", hit || px() < -106 ? "SHORT" : "cleared"); CHECK(!hit && px() >= -106, "short of it, at %.1f", px()); }
    /* an edge here, an edge there. x, z, how fast, how much of it */
    static const float E[7][4] = { { -178, 48.6f, 0.95f, 30 }, { -17, -63.3f, 0.9f, 18 }, { -39, -10.4f, 1.0f, 25 }, { -39, -5.6f, 1.0f, 25 }, { 3, -35.3f, 1.0f, 18 }, { 143, -27.2f, 0.6f, 15 }, { -12, 11.9f, 0.8f, 12 } }; static const char *const IS[7] = { "the long rail", "the low one", "the long ledge", "its other side", "the second ledge", "the far bar", "the slide box" };
    for (int k = 0; k < 7; k++) { int on = 0; float x0 = 0, x1 = 0, best = 0; for (int wait = 0; wait < 14 && best < E[k][3]; wait += 2) { park(E[k][0], E[k][1], 0, E[k][2]); for (n = 0; n < wait; n++) tick(0, 0, 0); tick(0, 0, 1); for (n = 0; n < 60 && !K.grind; n++) tick(0, 0, 0); on |= K.grind; x0 = px(); for (n = 0; n < 200 && K.grind; n++) tick(0, 0, 0); x1 = px(); best = fmaxf(best, x1 - x0); } SAY("%s: %.0f units of it", IS[k], best); CHECK(on && best >= E[k][3], "%s: %.1f", IS[k], best); }
    /* it is there in every city by the sea, and in none of the old ones; and nobody's ships go through it */
    static BigoCity c; static CustomLevelData l; int cities = 0; for (unsigned s = 0; s < 24; s++) { bigo_city_init_kind(&c, s ? s * 7919u : (unsigned)story_city(), s ? BIGO_KIND_PORT : 0); const BigoIsle *q = bigo_isle(&c, -1, 0); CHECK(q && q->kind == BIGO_ISLE_PARK, "city %u has none", s); if (!q) continue; const BigoIsle p = *q; const BigoIsle home = *bigo_isle(&c, 0, 0); cities++; CHECK(p.z > home.jz + 100 && p.x < home.jx0 + 60, "city %u: it is not to the left", s);
        float shut = -99; for (int k = -12; k <= 12; k++) { float top = -99; for (float x = p.x + p.r * 0.8f; x < home.x; x += 4) { const float h = bigo_isle_land(&c, x, p.z + 22 * (float)k); if (h > top) top = h; if (h > 1 && x > p.x + p.r) break; } (void)top; float deep = 99; for (float x = p.x + p.r * 0.5f; x < home.x; x += 4) deep = fminf(deep, bigo_isle_land(&c, x, p.z + 22 * (float)k)); shut = fmaxf(shut, deep); } CHECK(shut < -2.5f, "city %u: a boat does not get between it and the first island (%.1f)", s, shut);
        bigo_city_build_at(&c, &l, p.x, p.z); CHECK(!c.over && l.count < 1950, "city %u: %d boxes, no room for %d", s, l.count, c.over);
        for (int k = 0; k < 400; k++) { BigoShip u[12]; const int m = bigo_ships(&c, (double)k * 9.0, p.z, 620, u, 12); for (int i = 0; i < m; i++) { const float a = u[i].yaw * 0.0174533f; for (int e = -1; e <= 1; e++) { const float x = u[i].x - sinf(a) * 34.0f * (float)e, z = u[i].z - cosf(a) * 34.0f * (float)e, h = bigo_city_ground_y(&c, x, z); CHECK(h < -6.0f, "city %u: a ship over %.1f at %.0f %.0f", s, h, x - p.x, z - p.z); } } } }
    SAY("%d cities have it", cities); bigo_city_init_kind(&c, (unsigned)story_city(), BIGO_KIND_NO_PARK); CHECK(!bigo_isle(&c, -1, 0) && bigo_isle(&c, 0, 0), "an old tape's city has one"); bigo_city_init_kind(&c, 5, BIGO_KIND_HILLS); CHECK(!bigo_isle(&c, -1, 0), "a park without a sea");
}
static void loose(int in_park) { static const float AT[6][2] = { { 0, 0 }, { -30, 18 }, { 20, -12 }, { 0, 30 }, { 40, 0 }, { -44, -10 } }, IN[6][2] = { { -180, 0 }, { -110, -66 }, { 120, 56 }, { 120, -20 }, { 45, 66 }, { -180, 28 } }; const int k = rand() % 6; if (in_park) park(IN[k][0], IN[k][1], (float)(rand() % 360), 0.9f); else slab(AT[k][0], AT[k][1], (float)(rand() % 360), 0); }
static void monkey(int seeds, int ticks, int in_park) {
    float fast = 0, high = 0; int ground_ = 0, wall = 0, up = 0, air = 0, edge = 0, off = 0, sk = 0;
    for (int s = 0; s < seeds; s++) {
        begin(NULL); srand(100 + s); if (in_park) { P = *bigo_isle(&C, -1, 0); at(P.x, P.z); } loose(in_park); float fwd = 1, str = 0; int jump = 0;
        for (int n = 0; n < ticks; n++) {
            if (rand() % 25 == 0) fwd = (float)(rand() % 5 ? 1 : rand() % 2 - 1); if (rand() % 20 == 0) str = (float)(rand() % 3 - 1); if (rand() % (jump ? 6 : 22) == 0) jump = !jump; if (rand() % 90 == 0) K.want_flip = 1; if (rand() % 12 == 0) K.foot = !K.foot;
            const float x = ME->x, y = ME->y, z = ME->z; tick(fwd, str, jump);
            const float w = sqrtf((ME->x - x) * (ME->x - x) + (ME->z - z) * (ME->z - z)); if (w > fast) fast = w; const float g = ground(); if (ME->y - g > high && g > -90) high = ME->y - g;
            if (!(ME->x == ME->x && ME->y == ME->y && ME->z == ME->z && fabsf(K.v) < 2.0f && fabsf(K.head) <= 180.01f)) { CHECK(0, "seed %d tick %d: not a number, or far too fast (%f)", s, n, K.v); break; }
            if (w > 5.5f) { CHECK(0, "seed %d tick %d: it jumped %.1f (%d %d)", s, n, w, K.grind, K.air); break; } if (fabsf(ME->y - y) > 4.0f) { CHECK(0, "seed %d tick %d: %.1f up or down", s, n, ME->y - y); break; }
            const float land = bigo_isle_land(&C, ME->x, ME->z); if (ME->y < land - 0.6f && !ME->swims) { CHECK(0, "seed %d tick %d: %.1f under the ground", s, n, land - ME->y); break; }
            ground_ += K.on && !K.air && !K.grind; air += K.air > 0; edge += K.grind; sk += K.sketchy == 43; if (!K.on) { off++; loose(in_park); }
            wall += K.vert && !K.vair; up += K.vair; if (in_park ? hypotf(ME->x - P.x, ME->z - P.z) > 400 : fabsf(ME->x - Q.skx) > 150 || fabsf(ME->z - Q.skz) > 90) loose(in_park);
        }
        CHECK(ME->health == 100 && ME->state == STATE_ALIVE, "hurt");
    }
    SAY("random keys%s: %d ticks on a wall, %d over the top of one; %d ticks rolling, %d in the air, %d on an edge, %d sketchy, %d times in the sea; %.2f at the fastest, %.1f at the highest", in_park ? " in the park" : "", wall, up, ground_, air, edge, sk, off, fast, high); CHECK(edge > 50 && air > 500, "it did next to nothing (%d, %d)", edge, air); if (in_park) CHECK(wall > 1500 && up > 20, "hardly on a wall: %d, %d", wall, up); (void)skate_most_mu;
}
int main(int argc, char **argv) {
    g_say = argc > 1 && !strcmp(argv[1], "say"); setvbuf(stdout, NULL, _IOLBF, 0);
    rules(); rolls(); tricks(); floats(); slides(); grinds(); others(); the_park(); monkey(12, 4700, 0); monkey(16, 4700, 1);
    printf("%s: %d checks, %d failed\n", g_fail ? "FAILED" : "ok", g_checks, g_fail); return g_fail != 0;
}
