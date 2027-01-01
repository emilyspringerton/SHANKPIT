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
    CHECK(skate_top_mu(4) > 950, "on foot you are faster"); for (int v = 0; v < 2400; v += 10) CHECK(skate_turn_cdeg(v) >= 200 && skate_turn_cdeg(v) <= 900 && skate_turn_cdeg(v + 10) <= skate_turn_cdeg(v), "round a corner at %d: %d", v, skate_turn_cdeg(v));
    for (int k = 0; k < 20; k++) CHECK(skate_snug(k + 1) >= skate_snug(k) && skate_snug(k) <= 30, "snug");
    const float l = (float)skate_slab_long_u() * 50.0f, w = (float)skate_slab_wide_u() * 50.0f; for (int k = 0; k < skate_pieces(); k++) { CHECK(skate_piece(k, 4) > 0 && skate_piece(k, 5) > 0 && skate_piece(k, 6) > 0, "piece %d is nothing", k); if (k < 19) CHECK(fabsf((float)skate_piece(k, 1)) + 0.5f * (float)skate_piece(k, 4) <= l + 1 && fabsf((float)skate_piece(k, 3)) + 0.5f * (float)skate_piece(k, 6) <= w + 1, "piece %d hangs over", k); }
    /* nobody else's island has one, and theirs is what it was */
    static BigoCity a, b; static CustomLevelData la, lb; bigo_city_init_kind(&a, (unsigned)story_city(), BIGO_KIND_CLASSIC); bigo_city_init_kind(&b, (unsigned)story_city(), BIGO_KIND_CLASSIC | BIGO_KIND_SLAB); CHECK(a.key != b.key && a.kind == b.kind && a.campus == b.campus && a.coast == b.coast, "another city");
    BigoIsle p = *bigo_isle(&a, 0, 0), q = *bigo_isle(&b, 0, 0); CHECK(!p.slab && p.pads == 1 && q.slab && q.pads == 3, "%d %d", p.slab, q.slab); CHECK(p.x == q.x && p.z == q.z && p.jx0 == q.jx0 && p.jx1 == q.jx1 && p.jz == q.jz && p.fx == q.fx && p.fy == q.fy, "the village has moved");
    for (int k = 1; k < 12; k++) for (int j = -3; j < 4; j++) { const BigoIsle *u = bigo_isle(&a, k, j); if (!u) continue; BigoIsle x = *u, y = *bigo_isle(&b, k, j); CHECK(x.h == y.h && x.pads == y.pads && !y.slab && x.tx == y.tx, "island %d %d", k, j); }
    bigo_city_build_at(&a, &la, p.x, p.z); bigo_city_build_at(&b, &lb, q.x, q.z); SAY("the island: %d boxes, with the slab %d. Its middle is at %.0f %.1f %.0f, the fire at %.0f %.0f", la.count, lb.count, q.skx, q.sky, q.skz, q.fx, q.fz); CHECK(lb.count >= la.count + skate_pieces() - 12 && !b.over, "%d boxes, then %d; no room for %d", la.count, lb.count, b.over);
    /* level, dry, and nothing grows through it */
    for (float x = -54; x <= 54; x += 3) for (float z = -21; z <= 21; z += 3) { const float y = bigo_isle_land(&b, q.skx + x, q.skz + z); CHECK(y < q.sky - 0.02f && y > q.sky - 0.72f, "the ground under it at %.0f %.0f: %.2f under", x, z, q.sky - y); float up; CHECK(bigo_isle_slab_y(&q, q.skx + x, q.skz + z, &up) && up >= q.sky && up < q.sky + 4.3f, "a neighbour on it"); }
    for (int k = 0; k < 400; k++) { float x, y, z; unsigned h; if (k < bigo_isle_trees(&q) && bigo_isle_tree_at(&b, &q, k, &x, &y, &z, &h)) CHECK(fabsf(x - q.skx) > 57 || fabsf(z - q.skz) > 23, "a tree on it"); }
}

/* ---- rolling ------------------------------------------------------------------------------------------------------------------------------------- */
static void rolls(void) {
    begin(NULL); slab(-30, 19, -90, 0); CHECK(fabsf(K.head + 90) < 1, "it points %.0f", K.head); float x0 = ME->x; int n = 0; for (; n < 200 && K.v < 1.0f; n++) { tick(1, 0, 0); }
    SAY("from a stand to %.2f in %d ticks and %.0f units", K.v, n, ME->x - x0); CHECK(K.v > 0.95f && n > 35 && n < 110 && ME->rides == 1, "%.2f after %d", K.v, n); CHECK(g_heard & SKATE_HEARD_PUSH, "a push is silent"); CHECK(fabsf(ME->z - Q.skz - 19) < 0.5f, "it does not roll straight: %.2f", ME->z - Q.skz);
    /* it rolls on, for a good while; and a foot down stops it */
    slab(-34, 19, -90, 1.0f); for (n = 0; n < 55; n++) tick(0, 0, 0); CHECK(K.v > 0.80f && K.ground == SKATE_ON_HARD, "it rolls badly: %.2f on %d", K.v, K.ground); for (n = 0; n < 60 && K.v > 0.01f; n++) tick(-1, 0, 0); CHECK(n < 45, "it does not stop"); SAY("stopped in %d", n);
    /* round: a whole turn, both ways */
    for (int s = -1; s <= 1; s += 2) { slab(0, 18, -90, 0); float a = 0, was = K.head; for (n = 0; n < 200 && fabsf(a) < 360; n++) { tick(0, (float)s, 0); float d = K.head - was; while (d > 180) d -= 360; while (d < -180) d += 360; a += d; was = K.head; } CHECK(n < 80 && a * (float)s < 0, "on the spot: %.0f in %d", a, n); }
    slab(-20, 2, -90, 1.0f); for (n = 0; n < 11; n++) tick(0, 1, 0); CHECK(ME->z > Q.skz + 3.0f && ME->vx > 0, "D does not go right"); CHECK(K.v > 0.8f, "a corner takes too much");
    /* down the hill to the jetty, and up it */
    float px, pz, qx, qz; bigo_isle_path(&Q, 0.42f, &px, &pz); bigo_isle_path(&Q, 0.30f, &qx, &qz); put(px, bigo_isle_land(&C, px, pz), pz, atan2f(px - qx, pz - qz) * 57.29578f); mount(); K.v = 0.3f; float fast = 0; for (n = 0; n < 200; n++) { tick(0, 0, 0); if (K.v > fast) fast = K.v; }
    SAY("down the path without a push: from 0.30 to %.2f, on %d", fast, K.ground); CHECK(fast > 0.33f, "a hill gives nothing: %.2f", fast);
    /* up the bank and back: what goes up comes down again, backwards, and no faster */
    slab(-20, 18, 90, 0.52f); float high = 0, back = 0; for (n = 0; n < 400; n++) { tick(0, 0, 0); high = fmaxf(high, ME->y - Q.sky); if (K.v < back) back = K.v; } SAY("up the bank at 0.52: %.1f high, and back at %.2f", high, -back); CHECK(high > 1.0f && high < 4.2f && back < -0.25f && back > -0.56f, "the bank: %.2f high, back at %.2f", high, back);
    /* over the top of the box in the middle: off its ramp you fly */
    slab(-34, -5, -90, 1.15f); int air = 0; high = 0; for (n = 0; n < 60; n++) { tick(0, 0, 0); air += K.air > 0; high = fmaxf(high, ME->y - Q.sky); } SAY("up its ramp at 1.15: %.1f high, %d ticks in the air", high, air); CHECK(high > 2.9f && air > 8, "no flight: %.2f, %d", high, air); CHECK(!ME->rides || ME->on_ground || K.air, "where is it");
    /* the same slowly: it stays on it, up, along and down */
    slab(-34, -5, -90, 0.72f); air = 0; for (n = 0; n < 130; n++) { tick(1, 0, 0); if (K.v > 0.62f) K.v = 0.62f; air = K.air > air ? K.air : air; if (ME->x > Q.skx + 24) break; } CHECK(air < 9 && ME->x > Q.skx + 20, "slowly over it: %d ticks up, at %.1f", air, ME->x - Q.skx);
    /* into the ledge, head on: a bump, and nobody through it */
    slab(-4, 2, 180, 1.0f); g_heard = 0; for (n = 0; n < 40; n++) tick(0, 0, 0); CHECK(ME->z - Q.skz < 9.1f && (g_heard & SKATE_HEARD_BUMP) && fabsf(K.v) < 0.1f, "through a wall: %.1f, %.2f", ME->z - Q.skz, K.v); CHECK(K.on, "thrown off");
    /* along it, a little into it: it goes on */
    slab(-18, 7.6f, -106, 0.9f); for (n = 0; n < 30; n++) tick(0, 0, 0); CHECK(K.v > 0.6f && ME->x > Q.skx - 2 && ME->z - Q.skz < 9.2f, "along a wall: %.2f", K.v);
}

/* ---- the three of them ------------------------------------------------------------------------------------------------------------------------------- */
static int hop(int hold, int again, float *high) {      /* one ollie; again: the key a second time after so many ticks. How long it was in the air */
    int n = 0; *high = 0; const float y0 = ME->y; tick(0, 0, 1); for (n = 1; n < 120; n++) { tick(0, 0, n < hold || (again && n >= again && n < again + 3)); *high = fmaxf(*high, ME->y - y0); if (n > 3 && !K.air) break; } return n;
}
static void tricks(void) {
    float h, h2; slab(-34, 19, -90, 0.9f); g_heard = 0; int a = hop(2, 0, &h); CHECK((g_heard & SKATE_HEARD_POP) && (g_heard & SKATE_HEARD_LAND) && !(g_heard & SKATE_HEARD_SKETCHY), "%x", g_heard); CHECK(!strcmp(words(), "OLLIE"), "it says %s", words()); CHECK(K.v > 0.8f, "landing costs %.2f", K.v);
    slab(-34, 19, -90, 0.9f); int b = hop(60, 0, &h2); SAY("an ollie: %.1f high and %d ticks; held, %.1f and %d", h, a, h2, b); CHECK(h > 4.5f && h < 7.0f && h2 > h + 1.5f && h2 < 10.0f && b > a + 4, "%.1f %.1f", h, h2); CHECK(K.ollies == 2, "%d", K.ollies);
    for (int k = 0; k < 40; k++) tick(0, 0, 1); CHECK(!K.air && K.ollies == 2, "holding the key down it goes on hopping"); tick(0, 0, 0);
    /* once round, in time: and too late for it */
    slab(-34, 19, -90, 0.9f); int f = K.flips; R.cozy.snug = 300; g_heard = 0; hop(2, 4, &h); CHECK(K.flips == f + 1 && !strcmp(words(), "KICKFLIP") && K.done == 1, "%d, it says %s", K.flips - f, words()); CHECK((g_heard & SKATE_HEARD_FLIP) && (g_heard & SKATE_HEARD_CATCH), "%x", g_heard); tick(0, 0, 0); CHECK(R.cozy.snug > 300, "and nobody is any snugger");
    slab(-34, 19, -90, 0.9f); hop(2, 20, &h); CHECK(K.sketchy && K.done == 2 && K.v < 0.5f && K.on && ME->health == 100, "too late, and it is landed: %s, %.2f", words(), K.v); for (int k = 0; k < 120; k++) tick(1, 0, 0); CHECK(K.v > 0.6f, "it never gets going again");
    { slab(-34, 19, -90, 0.9f); K.want_flip = 0; tick(0, 0, 1); for (int k = 0; k < 5; k++) tick(0, 0, 0); K.want_flip = 1; tick(0, 0, 0); CHECK(K.flip == 1, "a click does not flip it"); for (int k = 0; k < 60; k++) tick(0, 0, 0); CHECK(K.done == 1, "%s", words()); }
    K.want_flip = 1; tick(0, 0, 0); tick(0, 0, 0); CHECK(!K.flip, "a flip on the ground");
}
/* along something `high` over where you roll, its line at z: an ollie so many units before it, and how far it slid */
static float slide(float x, float z, float v, float over, const char *what) {
    slab(x, z, -90, v); int n = 0, on = 0; float y = 0, far_ = 0; hop(3, 0, &y); (void)over;
    for (n = 0; n < 200 && !K.grind; n++) { if (!K.air) break; tick(0, 0, 0); } on = K.grind; float x0 = ME->x; for (n = 0; n < 400 && K.grind; n++) { tick(0, 0, 0); CHECK(ME->rides == 2 || !K.grind, "rides %d", ME->rides); }
    far_ = ME->x - x0; SAY("%s: %s, %.0f units of it, %.1f m. %s", what, on ? "on" : "NOT ON", far_, K.metres, words()); return on ? far_ : 0;
}
static void grinds(void) {
    /* the ledge from either side, the rail from either side, the box's edge */
    float d; slab(-28, 9, -90, 0.9f); int g0 = K.grinds; (void)g0;
    for (int s = -1; s <= 1; s += 2) { d = slide(-30, 11.5f + 2.95f * (float)s, 1.0f, 1.5f, s < 0 ? "the ledge, near side" : "the ledge, far side"); CHECK(d > 15, "%.1f", d); for (int k = 0; k < 60 && K.air; k++) tick(0, 0, 0); CHECK(!K.air && K.done == 1 && strstr(words(), "GRIND"), "after it: %s, %d", words(), K.done); }
    for (int s = -1; s <= 1; s += 2) { d = slide(-34, -16.5f + 1.3f * (float)s, 1.0f, 1.6f, s < 0 ? "the rail, from outside" : "the rail, from inside"); CHECK(d > 18, "%.1f", d); }
    /* ollie, flip, rail, flip out */
    { slab(-35.5f, -15.4f, -90, 1.0f); tick(0, 0, 1); for (int k = 0; k < 3; k++) tick(0, 0, 0); tick(0, 0, 1); int n = 0; for (; n < 60 && !K.grind; n++) tick(0, 0, 0); CHECK(K.grind, "a flip on to the rail: %s", words()); for (n = 0; n < 12; n++) tick(0, 0, 0); tick(0, 0, 1); for (n = 0; n < 3; n++) tick(0, 0, 0); tick(0, 0, 1); for (n = 0; n < 80 && (K.air || K.grind); n++) tick(0, 0, 0);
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
    begin(NULL); slab(-34, 19, -90, 0.9f); K.ollies = 41; K.flips = 12; K.grinds = 9; K.best_cm = 3350; K.did = 15; static char a[24576]; int n = bigo_cozy_save(&R.cozy, &K, &local_state.story_clock, a, (int)sizeof a); CHECK(n > 0 && strstr(a, "skate 41 12 9 3350 15"), "not kept"); begin(a); CHECK(K.ollies == 41 && K.flips == 12 && K.grinds == 9 && K.best_cm == 3350 && !K.on, "%d %d %d %d", K.ollies, K.flips, K.grinds, K.best_cm); begin("snugpit 1\nday 4\nmoney 77\n"); CHECK(R.cozy.day == 4 && !K.ollies, "an old game"); begin("snugpit 1\nday 4\nskate -4 99999999999 x\n"); CHECK(K.ollies >= 0 && K.flips >= 0, "a broken one");
    /* into bed, or at the bench, you are off it */
    begin(NULL); { float x, y, z; bigo_cozy_spot(&Q, SNUG_SPOT_BENCH, &x, &y, &z); float dx = Q.fx - x, dz = Q.fz - z, l = sqrtf(dx * dx + dz * dz); put(x + dx / l * 4, y, z + dz / l * 4, atan2f(dx, dz) * 57.29578f); mount(); tick(0, 0, 0); CHECK(R.cozy.act == SNUG_DO_BENCH, "at the bench: %d", R.cozy.act); bigo_cozy_use(&R, &local_state, t); CHECK(!K.on, "on a board at the bench"); bigo_cozy_close(&R, t); }
}
static void monkey(int seeds, int ticks) {
    float fast = 0, high = 0; int ground_ = 0, air = 0, edge = 0, off = 0, sk = 0;
    for (int s = 0; s < seeds; s++) {
        begin(NULL); srand(100 + s); static const float AT[6][2] = { { 0, 0 }, { -30, 18 }, { 20, -12 }, { 0, 30 }, { 40, 0 }, { -44, -10 } }; slab(AT[s % 6][0], AT[s % 6][1], (float)(rand() % 360), 0); float fwd = 1, str = 0; int jump = 0;
        for (int n = 0; n < ticks; n++) {
            if (rand() % 25 == 0) fwd = (float)(rand() % 5 ? 1 : rand() % 2 - 1); if (rand() % 20 == 0) str = (float)(rand() % 3 - 1); if (rand() % (jump ? 6 : 22) == 0) jump = !jump; if (rand() % 90 == 0) K.want_flip = 1;
            const float x = ME->x, y = ME->y, z = ME->z; tick(fwd, str, jump);
            const float w = sqrtf((ME->x - x) * (ME->x - x) + (ME->z - z) * (ME->z - z)); if (w > fast) fast = w; const float g = ground(); if (ME->y - g > high && g > -90) high = ME->y - g;
            if (!(ME->x == ME->x && ME->y == ME->y && ME->z == ME->z && fabsf(K.v) < 2.0f && fabsf(K.head) <= 180.01f)) { CHECK(0, "seed %d tick %d: not a number, or far too fast (%f)", s, n, K.v); break; }
            if (w > 5.5f) { CHECK(0, "seed %d tick %d: it jumped %.1f (%d %d)", s, n, w, K.grind, K.air); break; } if (fabsf(ME->y - y) > 4.0f) { CHECK(0, "seed %d tick %d: %.1f up or down", s, n, ME->y - y); break; }
            const float land = bigo_isle_land(&C, ME->x, ME->z); if (ME->y < land - 0.6f && !ME->swims) { CHECK(0, "seed %d tick %d: %.1f under the ground", s, n, land - ME->y); break; }
            ground_ += K.on && !K.air && !K.grind; air += K.air > 0; edge += K.grind; sk += K.sketchy == 43; if (!K.on) { off++; slab(AT[rand() % 6][0], AT[rand() % 6][1], (float)(rand() % 360), 0); }
            if (fabsf(ME->x - Q.skx) > 150 || fabsf(ME->z - Q.skz) > 90) slab(AT[rand() % 6][0], AT[rand() % 6][1], (float)(rand() % 360), 0);
        }
        CHECK(ME->health == 100 && ME->state == STATE_ALIVE, "hurt");
    }
    SAY("random keys: %d ticks rolling, %d in the air, %d on an edge, %d sketchy, %d times in the sea; %.2f at the fastest, %.1f at the highest", ground_, air, edge, sk, off, fast, high); CHECK(edge > 50 && air > 500, "it did next to nothing (%d, %d)", edge, air); (void)skate_most_mu;
}
int main(int argc, char **argv) {
    g_say = argc > 1 && !strcmp(argv[1], "say"); setvbuf(stdout, NULL, _IOLBF, 0);
    rules(); rolls(); tricks(); grinds(); others(); monkey(12, 4700);
    printf("%s: %d checks, %d failed\n", g_fail ? "FAILED" : "ok", g_checks, g_fail); return g_fail != 0;
}
