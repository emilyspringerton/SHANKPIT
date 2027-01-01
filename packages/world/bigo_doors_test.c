/* bigo_doors_test.c -- `make test-bigo-doors`: you can go in at every door of the city that is open, and come out again.
 *
 * Founder 2026-12-25: "its like i cant go into the party store ... i cant get in the doorway- same thing happens with tyler house once
 * you go out of the house you cant go back in it". A floor lies a little over the ground so that it shows, and the physics took that
 * edge for a wall. Every test of the shops put its player down inside. This one walks in from the street, through the real collision. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "../simulation/local_game.h"
#include "bigo_city.h"
#include "bigo_ground.h"
#include "bigo_lots.h"
#include "../simulation/bigo_run.h"
#include <stdio.h>
int bigo_kinds(void);      /* bigo_city_rules.c */

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
int story_city(void); int bigo_shop_style(int);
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
static int g_in, g_out, g_doors;
/* from out in front of a doorway to inside, and back. v0: the wall's outer face; into: +1 through a front, -1 through a back */
static int door(const BigoFrame *f, float u, float v0, float into, float reach, const char *what) {
    PlayerState p; float ox, oz, ix, iz; bigo_frame_at(f, u, v0 - into * 3.2f, &ox, &oz); bigo_frame_at(f, u, v0 + into * reach, &ix, &iz);
    body_at(&p, ox, oz); g_doors++;
    int in = walk_to(&p, ix, iz) && fabsf(p.y - f->oy) < 1.0f;
    for (int side = -1; side <= 1 && !in; side += 2) { bigo_frame_at(f, u + (float)side * 7.5f, v0 - into * 1.6f, &ox, &oz); body_at(&p, ox, oz); bigo_frame_at(f, u, v0 - into * 1.6f, &ox, &oz); in = walk_to(&p, ox, oz) && walk_to(&p, ix, iz) && fabsf(p.y - f->oy) < 1.0f; }      /* round a bench */
    int out = in && walk_to(&p, ox, oz); g_in += in; g_out += out;
    CHECK(in && out, "%s at (%.0f, %.0f): %s, stopped at (%.1f, %.1f) %.2f over its floor", what, ox, oz, in ? "in but not out" : "not in", p.x, p.z, p.y - f->oy);
    if (!in && getenv("WHY")) { static int said; if (said++ < 40) { printf("   centre %d,%d, floor %.2f, he %.3f\n", C.cbx, C.cbz, f->oy, p.y); for (int i = 1; i < map_count; i++) { Box b = map_geo[i]; if (fabsf(b.x - p.x) < b.w * 0.5f + 1.3f && fabsf(b.z - p.z) < b.d * 0.5f + 1.3f && b.y + b.h * 0.5f > p.y && b.y - b.h * 0.5f < p.y + 6.4f) printf("      box %d %.1f %.2f %.1f size %.1f %.2f %.1f top %+.2f mat %s\n", i, b.x, b.y, b.z, b.w, b.h, b.d, b.y + b.h * 0.5f - p.y, L.materials[L.boxes[i - 1].material_idx].name); } } }
    return in && out;
}
static void round_here(int bx, int bz) {      /* what is open round this block */
    bigo_city_build_at(&C, &L, ((float)bx + 0.5f) * (float)C.pitch, ((float)bz + 0.5f) * (float)C.pitch); load();
    for (int x = bx - 1; x <= bx + 1; x++) for (int z = bz - 1; z <= bz + 1; z++) {
        static BigoHouse h[BIGO_HOUSES_MAX]; static BigoStrip s; static BigoRowUnit r[BIGO_ROWS_MAX];
        int n = bigo_block_houses(&C, x, z, h);
        for (int i = 0; i < n; i++) if (h[i].open) { door(&h[i].at, h[i].door, h[i].v, 1, 6.0f, "a house"); door(&h[i].at, h[i].u + (h[i].u - h[i].door), h[i].v + h[i].d, -1, 6.0f, "its back door"); }
        if (!n && bigo_block_strip(&C, x, z, &s)) for (int i = 0; i < s.shops; i++) if (s.shop[i].open || s.plan != BIGO_PLAN_PLAZA) door(&s.shop[i].at, s.shop[i].u + (s.plan == BIGO_PLAN_PLAZA && bigo_shop_style(s.shop[i].what) == 3 && s.shop[i].w <= 44.0f ? (s.shop[i].w - 2.8f) * 0.25f : 0.0f), s.shop[i].v, 1, 7.0f, s.shop[i].sign == BIGO_SIGN_PARTY ? "a party store" : s.shop[i].sign == BIGO_SIGN_FOOD ? "a supermarket" : s.shop[i].sign == BIGO_SIGN_PETROL ? "a petrol station's shop" : "a shop");
        n = bigo_block_rows(&C, x, z, r);
        for (int i = 0; i < n; i++) if (r[i].open) door(&r[i].s.at, r[i].s.u, r[i].s.v, 1, 7.0f, "a shop in a row");
    }
}

int main(void) {
    printf("== STORY: home, and the party stores ==\n");
    bigo_city_init_kind(&C, (unsigned)story_city(), BIGO_KIND_CLASSIC);
    static BigoStory t; bigo_story_home(&C, &t);
    round_here(bigo_city_block_of(&C, t.home_x), bigo_city_block_of(&C, t.home_z));
    int party = 0;
    for (int bx = -7; bx <= 7; bx++) for (int bz = -7; bz <= 7; bz++) { static BigoStrip s; if (bigo_block_strip(&C, bx, bz, &s)) for (int i = 0; i < s.shops; i++) if (s.shop[i].sign == BIGO_SIGN_PARTY) { party++; round_here(bx, bz); break; } }
    CHECK(party > 1, "%d party stores", party);
    printf("   %d doors, %d in, %d out again\n", g_doors, g_in, g_out);
    printf("== every kind of city ==\n");
    for (int kind = 0; kind < bigo_kinds(); kind++) {
        g_doors = g_in = g_out = 0;
        for (unsigned s = 1; s <= 3; s++) { bigo_city_init_kind(&C, s * 7919u + 13u, kind); for (int bx = -4; bx <= 5; bx += 3) for (int bz = -4; bz <= 5; bz += 3) round_here(bx, bz); }
        printf("   %-15s %3d doors, %3d in, %3d out again\n", bigo_city_kind_label(kind), g_doors, g_in, g_out);
    }
    printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
