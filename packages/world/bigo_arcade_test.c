/* bigo_arcade_test.c -- `make test-bigo-arcade`: the arcades of the city. In from the street on foot, through the real collision, to every
 * machine there is; each is the game it says it is, and all four games are in every arcade, whatever its size.
 *
 * Founder 2026-12-31: "there's already cabinets in there, but we can make it so that the games actually work". */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "../simulation/local_game.h"
#include "bigo_city.h"
#include "bigo_ground.h"
#include "bigo_lots.h"
#include "../simulation/bigo_run.h"
#include "../simulation/bigo_job.h"
#include <stdio.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
int story_city(void); int bigo_kinds(void); int bigo_shop_style(int); int bigo_arcade_near(int, int); int bigo_arcade_game(int, int, int, int);
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
static BigoCity C; static CustomLevelData L;

static void load(void) {
    static float f[12][LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < L.count; i++) {
        const LevelBox *b = &L.boxes[i]; const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z };
        for (int k = 0; k < 12; k++) f[k][i] = v[k];
        mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp;
    }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares);
    phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
/* a walker, at a run, with gravity: 1 when he is there */
static int walk_to(PlayerState *p, float tx, float tz) {
    for (int t = 0; t < 400; t++) {
        float dx = tx - p->x, dz = tz - p->z, d = sqrtf(dx * dx + dz * dz); if (d < 1.2f) return 1;
        float sp = d < 0.42f ? d : 0.42f; p->vx = dx / d * sp; p->vz = dz / d * sp; p->vy -= 0.05f; if (p->vy < -2.0f) p->vy = -2.0f;
        p->x += p->vx; p->y += p->vy; p->z += p->vz; resolve_collision(p);
    }
    return 0;
}
static void body_at(PlayerState *p, float x, float z) {
    memset(p, 0, sizeof *p); p->active = 1; p->state = STATE_ALIVE; p->scene_id = SCENE_CUSTOM_LEVEL; p->x = x; p->z = z; p->y = bigo_city_ground_y(&C, x, z) + 0.5f;
    for (int t = 0; t < 20; t++) { p->vy -= 0.05f; p->y += p->vy; resolve_collision(p); }
}
static int g_arcades, g_machines, g_walked, g_least = 99;
static void arcade(const BigoShop *s) {
    BigoMachine m[BIGO_MACHINES_MAX]; int n = bigo_arcade_machines(s, m), have = 0; float x, z; if (!n && bigo_shop_style(s->what) != 4) return;
    g_arcades++; if (n < g_least) g_least = n;
    for (int k = 0; k < n; k++) {
        BigoShop at; BigoMachine what; PlayerState p; have |= 1 << m[k].game; g_machines++;
        bigo_frame_at(&s->at, s->u, s->v - 3.2f, &x, &z); body_at(&p, x, z);
        CHECK(bigo_arcade_at(&C, p.x, p.y, p.z, NULL, NULL) < 0, "a machine plays from the pavement");
        float mid = m[k].v - 2.4f; int there = 1, side = m[k].u > s->u ? 1 : -1; const float way[3][2] = { { s->u, s->v + 6.0f }, { s->u + 2.0f * (float)side, mid }, { m[k].u, mid } };
        for (int i = 0; i < 3 && there; i++) { bigo_frame_at(&s->at, way[i][0], way[i][1], &x, &z); there = walk_to(&p, x, z); }
        int g = bigo_arcade_at(&C, p.x, p.y, p.z, &at, &what); g_walked += there && g == m[k].game;
        CHECK(there, "machine %d of %d: no way to it, stopped at (%.1f, %.1f)", k, n, p.x, p.z);
        CHECK(!there || (g == m[k].game && what.u == m[k].u && what.v == m[k].v && at.u == s->u), "machine %d of %d plays %d and not %d", k, n, g, m[k].game);
    }
    CHECK(have == 15, "an arcade %.0f wide has not got all four games (%d machines, %x)", s->w, n, have);
}
static void round_here(int bx, int bz) {
    static BigoStrip s; static BigoRowUnit r[BIGO_ROWS_MAX]; int built = 0, n;
    #define IT(Q) do { if (bigo_shop_style((Q).what) == 4) { if (!built++) { bigo_city_build_at(&C, &L, ((float)bx + 0.5f) * (float)C.pitch, ((float)bz + 0.5f) * (float)C.pitch); load(); } arcade(&(Q)); } } while (0)
    if (bigo_block_strip(&C, bx, bz, &s) && s.plan == BIGO_PLAN_PLAZA) for (int i = 0; i < s.shops; i++) if (s.shop[i].open) IT(s.shop[i]);
    n = bigo_block_rows(&C, bx, bz, r); for (int i = 0; i < n; i++) if (r[i].open) IT(r[i].s);
    #undef IT
}
int main(void) {
    printf("== the rules ==\n");
    for (int turn = 0; turn < 9; turn++) { int have = 0; for (int r = 0; r < 2; r++) for (int s = 0; s < 2; s++) have |= 1 << bigo_arcade_game(r, s, 0, turn); CHECK(have == 15, "turn %d: the smallest arcade has %x", turn, have); }
    CHECK(bigo_arcade_near(0, 240) && !bigo_arcade_near(0, 700) && !bigo_arcade_near(0, -200) && !bigo_arcade_near(300, 200), "near is near");
    printf("== STORY's city ==\n");
    bigo_city_init_kind(&C, (unsigned)story_city(), BIGO_KIND_CLASSIC); static BigoStory t; bigo_story_home(&C, &t); int hx = bigo_city_block_of(&C, t.home_x), hz = bigo_city_block_of(&C, t.home_z), best = 999, ax = 0, az = 0;
    for (int bx = hx - 8; bx <= hx + 8; bx++) for (int bz = hz - 8; bz <= hz + 8; bz++) { int was = g_arcades, far_; round_here(bx, bz); far_ = abs(bx - hx) + abs(bz - hz); if (g_arcades > was && far_ < best) { best = far_; ax = bx; az = bz; } }
    printf("   %d arcades, %d machines, %d walked up to; the nearest is %d blocks from home (block %d, %d; home %d, %d)\n", g_arcades, g_machines, g_walked, best, ax, az, hx, hz);
    CHECK(best <= 4, "the nearest arcade to your house in STORY's city is %d blocks away", best);
    {   /* and what the map marks is where they are, the nearest first */
        BigoArcadeDoor d[16]; int n = bigo_arcades_round(&C, hx, hz, d, 16);
        CHECK(n > 0 && d[0].bx == ax && d[0].bz == az, "the map's nearest is not the nearest");
        for (int k = 0; k < n; k++) CHECK(bigo_city_block_of(&C, d[k].x) == d[k].bx && bigo_city_block_of(&C, d[k].z) == d[k].bz && (!k || abs(d[k].bx - hx) + abs(d[k].bz - hz) >= abs(d[k - 1].bx - hx) + abs(d[k - 1].bz - hz)), "door %d of the map's", k);
        CHECK(bigo_arcades_round(&C, hx, hz, d, 1) == 1, "no more than were asked for");
        BigoFrame f; float u, v; CHECK(bigo_job_door(&C, &f, &u, &v) && u < 0.0f, "opening it has moved the door of GUNN's job");
    }
    if (getenv("WHERE")) { static BigoStrip s; static BigoRowUnit r[BIGO_ROWS_MAX]; BigoShop *q = NULL; if (bigo_block_strip(&C, ax, az, &s)) for (int i = 0; i < s.shops; i++) if (s.shop[i].open && bigo_shop_style(s.shop[i].what) == 4) q = &s.shop[i]; int n = bigo_block_rows(&C, ax, az, r); for (int i = 0; i < n; i++) if (r[i].open && bigo_shop_style(r[i].s.what) == 4) q = &r[i].s;
        if (q) { BigoMachine m[BIGO_MACHINES_MAX]; int k = bigo_arcade_machines(q, m); float x, z; bigo_frame_at(&q->at, q->u, q->v - 10.0f, &x, &z); printf("door %.1f,%.1f,%.1f\n", x, q->at.oy, z); bigo_frame_at(&q->at, q->u, q->v + 4.0f, &x, &z); printf("in %.1f,%.1f,%.1f out %.0f\n", x, q->at.oy, z, bigo_frame_out(&q->at)); while (k--) { bigo_frame_at(&q->at, m[k].u, m[k].v - 2.6f, &x, &z); printf("game %d at %.1f,%.1f,%.1f\n", m[k].game, x, q->at.oy, z); } } }
    printf("== every kind of city ==\n");
    for (int kind = 0; kind < bigo_kinds(); kind++) {
        g_arcades = g_machines = g_walked = 0;
        for (unsigned s = 1; s <= 4; s++) { bigo_city_init_kind(&C, s * 7919u + 13u, kind); for (int bx = -6; bx <= 6; bx++) for (int bz = -6; bz <= 6; bz++) round_here(bx, bz); }
        printf("   %-15s %2d arcades in four cities of 13 x 13 blocks, %3d machines, %3d walked up to\n", bigo_city_kind_label(kind), g_arcades, g_machines, g_walked);
    }
    printf("   the smallest has %d machines\n%d checks, %d failures\n", g_least, g_checks, g_fail);
    return g_fail != 0;
}
