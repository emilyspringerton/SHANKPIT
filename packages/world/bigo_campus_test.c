/* bigo_campus_test.c -- `make test-bigo-campus`: NEWELL UNIVERSITY (bigo_campus.h) through the real physics.
 *
 *   - its plans hold together: every floor of every house can be reached on foot from the gate, and so can every chair, shelf and counter;
 *   - it lies level, clear of the sea and the highway, its gate toward where you start, in nearly every new city, and in STORY two blocks from home;
 *     a city from before it is as it was;
 *   - the level never runs out of boxes round it, and a storey you are on is there before you are;
 *   - a body walks over the bridge, through the door and up every flight to the Glass Room, down into the vault, and has to slide in there. */
#include "../common/physics.h"
#include "bigo_city.h"
#include "bigo_campus.h"
#include "bigo_ground.h"
#include "bigo_lots.h"
#include "bigo_water.h"
#include "bigo_props.h"
#include "bigo_hoods.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

PlayerState *get_best_bot(void) { return NULL; }
void evolve_bot(PlayerState *a, PlayerState *b) { (void)a; (void)b; }
int bigo_kinds(void); int bigo_city_raw_district(const BigoCity *, int, int); int campus_shops(void);
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { g_fail++; if (g_fail < 60) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static BigoCity C, C2; static CustomLevelData L; static CampusFlow F;

static void load(const CustomLevelData *lvl) {
    static float x[LEVEL_BOXES_MAX], y[LEVEL_BOXES_MAX], z[LEVEL_BOXES_MAX], w[LEVEL_BOXES_MAX], h[LEVEL_BOXES_MAX], d[LEVEL_BOXES_MAX], r[LEVEL_BOXES_MAX], rx[LEVEL_BOXES_MAX], ry[LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < lvl->count; i++) { const LevelBox *b = &lvl->boxes[i]; x[i] = b->x; y[i] = b->y; z[i] = b->z; w[i] = b->w; h[i] = b->h; d[i] = b->d; r[i] = b->r; mi[i] = b->material_idx; rx[i] = b->rot_x; ry[i] = b->rot_y; rp[i] = (unsigned char)b->ramp; }
    phys_set_custom_level(x, y, z, w, h, d, r, r, r, mi, lvl->count, lvl->ground_plane_enabled, lvl->ground_plane_squares); phys_set_custom_level_orient(rx, ry, rx, rp, lvl->count);
    phys_set_custom_level_terrain(lvl->ground, lvl->ground_w, lvl->ground_h, lvl->ground_cell, lvl->ground_x, lvl->ground_z); phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void build(float x, float y, float z) { C.fy = y; bigo_city_build_at(&C, &L, x, z); load(&L); }

static void plans(void) {
    printf("== the plans ==\n"); int gate = bigo_campus_node(312, 600, 0), floors = 0, stood = 0, seats = 0, shut = 0, shops = 0, walls = 0, things = 0, most_w = 0, most_t = 0, sold[10] = { 0 }; static CampusWall w[CAMPUS_WALLS_MAX]; static CampusThing t[CAMPUS_THINGS_MAX]; static CampusRect r[200];
    CHECK(gate >= 0, "nobody can stand at the gate"); bigo_campus_flow(&F, gate);
    for (int h = 0; h < bigo_campus_houses(); h++) {
        const CampusHouse *q = bigo_campus_house(h); CHECK(q->i > 4 && q->j > 4 && q->i + q->w < 152 && q->j + q->d < 152, "%s hangs over the edge", q->name);
        for (int e = 0; e < 2; e++) { int a = e ? q->j : q->i, b = a + (e ? q->d : q->w); CHECK(b <= 48 || a >= 56, "%s stands in the walk", q->name); CHECK(b <= 100 || a >= 108, "%s stands in the walk", q->name); }
        for (int s = q->lo; s < q->hi; s++) {
            floors++; int lost = 0, all = 0;
            for (int j = 0; j < q->d; j++) for (int i = 0; i < q->w; i++) {
                char c = bigo_campus_cell(h, s, i, j); CHECK(c != ' ', "%s %d has no letter at %d, %d", q->name, s, i, j);
                if (c >= '1' && c <= '9' && s >= 0) { sold[c - '0']++; shops++; }
                int n = bigo_campus_node_of(h, s, i, j); if (n < 0 || (s == -1 && i > 11 && i < 28 && j > 9 && j < 20)) continue; all++;      /* (in the middle of the vault only somebody who slides, or falls) */ if (bigo_campus_far(&F, n) == 65535) { lost++; if (lost < 4) printf("   %s %d: nobody gets to %d, %d (%c)\n", q->name, s, i, j, c); }
                if (c == 'c' || c == 'u' || (c >= '1' && c <= '9')) { seats++; }
            }
            stood += all; shut += lost; CHECK(lost == 0, "%s, storey %d: %d of %d cells cannot be reached", q->name, s, lost, all);
            int a = bigo_campus_walls(h, s, w, CAMPUS_WALLS_MAX), b = bigo_campus_things(h, s, t, CAMPUS_THINGS_MAX), f = bigo_campus_floor(h, s, r, 200); CHECK(a < CAMPUS_WALLS_MAX && b < CAMPUS_THINGS_MAX && f < 200, "%s %d is more than there is room for", q->name, s);
            walls += a; things += b; if (a > most_w) most_w = a; if (b > most_t) most_t = b;
        }
    }
    for (int n = 1; n <= campus_shops(); n++) if (n != 4) CHECK(sold[n] > 0, "nobody serves %d anywhere", n);
    printf("   %d floors, %d cells to stand on, %d seats, %d places to serve; %d walls (%d at most on one), %d things (%d); %d nodes\n", floors, stood, seats, shops, walls, most_w, things, most_t, bigo_campus_nodes());
    /* every cell out of doors that is not a lake or a tree is on the way to somewhere */
    int out = 0, off = 0; for (int j = 8; j < 148; j++) for (int i = 8; i < 148; i++) { float u, v, y; int n = j * CAMPUS_N + i; bigo_campus_node_at(n, &u, &v, &y); if (bigo_campus_node(u, v, 0) != n || bigo_campus_in(u, v, 0, NULL, NULL, NULL) >= 0) continue; out++; off += bigo_campus_far(&F, n) == 65535; }
    CHECK(off == 0 && out > 5000, "%d of %d cells out of doors cannot be reached", off, out); printf("   %d cells out of doors\n", out);
    /* the way back is the way there: from anywhere, step by step */
    unsigned q = 9; int longest = 0; for (int k = 0; k < 4000; k++) { q = q * 1664525u + 1013904223u; int n = (int)(q >> 8) % bigo_campus_nodes(), d = bigo_campus_far(&F, n); if (d == 65535) continue; if (d > longest) longest = d; int at = n, left = d; while (at != gate && left-- > 0) { int m = bigo_campus_next(&F, at); if (m == at) break; at = m; } CHECK(at == gate, "from node %d they get stuck", n); }
    printf("   the furthest anybody is from the gate: %d steps\n", longest);
}

static void where(void) {
    printf("== where it lies ==\n"); int with = 0, all = 0; float most = 0, steep = 0;
    for (int kind = 1; kind < bigo_kinds(); kind++) for (unsigned s = 1; s <= 60; s++) {
        bigo_city_init_kind(&C, s * 7919u + (unsigned)kind, kind); const BigoCampus *q = bigo_campus(&C); all++; if (!q) continue; with++;
        CHECK(q->cx * 3 + 2 < -1 || q->cx * 3 > 0 || q->cz * 3 + 2 < -1 || q->cz * 3 > 0, "it is where you start");
        float G = bigo_campus_y(&C), P = (float)C.pitch; int uneven = 0;
        for (int i = 0; i <= 3; i++) for (int j = 0; j <= 3; j++) uneven += fabsf(bigo_city_intersection_y(&C, q->cx * 3 + i, q->cz * 3 + j) - G) > 0.01f; CHECK(!uneven, "kind %d seed %u: %d of its crossings are not level", kind, C.seed, uneven);
        for (int k = 0; k < 400; k++) { float u = 8.0f + 608.0f * (float)(k * 37 % 400) / 400.0f, v = 8.0f + 608.0f * (float)(k * 91 % 400) / 400.0f, x, z, a, b; bigo_campus_at(q, u, v, &x, &z); bigo_campus_uv(q, x, z, &a, &b); CHECK(fabsf(a - u) + fabsf(b - v) < 0.01f, "there and back is somewhere else"); CHECK(bigo_campus_block(&C, (int)floorf(x / P), (int)floorf(z / P)), "it is not in its own blocks");
            float y = bigo_city_ground_y(&C, x, z), off = fabsf(y - G); int in = bigo_campus_in(u, v, 0, NULL, NULL, NULL) == CAMPUS_HELIX || (u > 232 && u < 392 && v > 460 && v < 568); if (!in && off > most) most = off; }
        CHECK(!bigo_highway(&C, q->cx * 3) && !bigo_highway(&C, q->cx * 3 + 1) && !bigo_highway(&C, q->cx * 3 + 2) && !bigo_highway(&C, q->cx * 3 + 3), "the highway runs through it");
        for (int i = -1; i <= 3; i++) for (int j = 0; j <= 4; j++) { float a = fabsf(bigo_city_intersection_y(&C, q->cx * 3 + (i < 0 ? -1 : 4), q->cz * 3 + j) - G), b = fabsf(bigo_city_intersection_y(&C, q->cx * 3 + j, q->cz * 3 + (i < 0 ? -1 : 4)) - G); if (a > steep && j < 4) steep = a; if (b > steep && j < 4) steep = b; }
        /* the gate looks at the start */
        float gx, gz, bx, bz; bigo_campus_at(q, 312, 620, &gx, &gz); bigo_campus_at(q, 312, 4, &bx, &bz); CHECK(hypotf(gx, gz) < hypotf(bx, bz), "its back is to you");
        int ix, iz; if (bigo_city_icon(&C, &ix, &iz)) CHECK(!bigo_campus_block(&C, ix, iz), "the landmark stands in it");
        CHECK(bigo_street_tier(&C, 0, q->cz * 3 + 1) == 2 && bigo_street_tier(&C, 1, q->cx * 3 + 2) == 2, "its walks are not as wide as they should be");
    }
    printf("   %d of %d cities have one; its ground is out by %.3f at most; the streets that come to it rise %.0f at most\n", with, all, most, steep); CHECK(with > all * 85 / 100, "too few have one"); CHECK(most < 0.02f, "its ground is not level (%.2f)", most);
    /* STORY's, and a city from before */
    bigo_city_init_kind(&C, 18520u, BIGO_KIND_CLASSIC); bigo_city_init_kind(&C2, 18520u, BIGO_KIND_CLASSIC | BIGO_KIND_NO_CAMPUS); const BigoCampus *q = bigo_campus(&C); CHECK(q && q->cx == -1 && q->cz == -2 && q->turn == 0, "STORY's university is not where it was meant"); CHECK(!bigo_campus(&C2), "an old tape has one");
    int moved = 0; float far_ = 0; for (int bx = -9; bx <= 9; bx++) for (int bz = -9; bz <= 9; bz++) { if (bigo_campus_block(&C, bx, bz)) continue; moved += bigo_city_district_of(&C, bx, bz) != bigo_city_district_of(&C2, bx, bz) || bigo_block_plan_of(&C, bx, bz) != bigo_block_plan_of(&C2, bx, bz); }
    for (int i = -9; i <= 9; i++) for (int j = -9; j <= 9; j++) { float d = fabsf(bigo_city_intersection_y(&C, i, j) - bigo_city_intersection_y(&C2, i, j)); if (d > far_ && !(i >= -3 && i <= 0 && j >= -6 && j <= -3)) far_ = d; }
    CHECK(!moved, "%d blocks round STORY's are something else now", moved); printf("   STORY: its ground is at %.1f, home's crossing at %.1f (was %.1f); a crossing outside it moved by %.1f at most\n", bigo_campus_y(&C), bigo_city_intersection_y(&C, -1, -1), bigo_city_intersection_y(&C2, -1, -1), far_);
}

static void boxes(void) {
    printf("== the level ==\n"); int most = 0, bare = 0, campus = 0;
    static const float at[18][3] = { { 240, 150, -28 }, { 380, 60, -42 }, { 300, 100, -56 }, { 312, 110, -70 }, { 312, 300, 0 }, { 312, 590, 0 }, { 312, 110, 0 }, { 250, 110, 28 }, { 250, 110, 70 }, { 250, 110, 112 }, { 250, 130, -14 }, { 110, 310, 0 }, { 520, 310, 14 }, { 520, 110, 0 }, { 110, 110, 14 }, { 100, 490, 0 }, { 510, 500, 14 }, { 416, 416, 0 } };
    for (int kind = 0; kind < bigo_kinds(); kind++) for (unsigned s = 1; s <= (kind ? 5u : 1u); s++) {
        bigo_city_init_kind(&C, kind ? s * 7919u : 18520u, kind); const BigoCampus *q = bigo_campus(&C); if (!q) continue;
        for (int k = 0; k < 18; k++) { float x, z; bigo_campus_at(q, at[k][0], at[k][1], &x, &z); C.fy = bigo_campus_y(&C) + at[k][2]; bigo_city_build_at(&C, &L, x, z); int own = 0; for (int i = 0; i < L.count; i++) own += !strcmp(L.materials[L.boxes[i].material_idx].name, "campus") || !strcmp(L.materials[L.boxes[i].material_idx].name, "pane");
            if (kind == 0) { int by[12] = { 0 }; for (int i = 0; i < L.count; i++) { if (strcmp(L.materials[L.boxes[i].material_idx].name, "campus") && strcmp(L.materials[L.boxes[i].material_idx].name, "pane")) continue; float u, v; bigo_campus_uv(q, L.boxes[i].x, L.boxes[i].z, &u, &v); by[1 + bigo_campus_near(u, v, 0, NULL)]++; } printf("   at %.0f, %.0f, %.0f: %d boxes, %d needed, %d ours:", at[k][0], at[k][1], at[k][2], L.count, C.bare, own); for (int i = 0; i < 10; i++) printf(" %d", by[i]); printf("\n"); }
            if (C.bare > bare) bare = C.bare; if (own > campus) campus = own; if (C.over > most) most = C.over; CHECK(C.over < 90, "kind %d seed %u at %.0f, %.0f, %.0f: no room for %d boxes that have to be there", kind, C.seed, at[k][0], at[k][1], at[k][2], C.over); }
    }
    printf("   at most %d boxes that have to be there, %d of them the university's\n", bare, campus); (void)most;
}

/* walk a body along the way of a flow, through the real collision */
static float g_y;
static int walk(PlayerState *p, int to, int ticks, int *flips) {
    const BigoCampus *q = bigo_campus(&C); bigo_campus_flow(&F, to); int stuck = 0; float lx = 0, lz = 0;
    for (int t = 0; t < ticks; t++) {
        float u, v, y, x, z; if (bigo_city_needs_refresh(&C, p->x, p->z) || bigo_campus_needs(&C, p->x, p->y, p->z)) { build(p->x, p->y, p->z); (*flips)++; }
        bigo_campus_uv(q, p->x, p->z, &u, &v); int n = bigo_campus_node(u, v, p->y - g_y); if (n == to) return 1; int m = bigo_campus_next(&F, n); if (n < 0) return 0; if (getenv("WALK") && t < 3) { float a, b, c; bigo_campus_node_at(m, &a, &b, &c); printf("  n %d m %d at %.1f %.1f %.1f -> %.1f %.1f %.1f far %d\n", n, m, u, v, p->y - g_y, a, b, c, bigo_campus_far(&F, n)); }
        bigo_campus_node_at(m, &u, &v, &y); bigo_campus_at(q, u, v, &x, &z); float dx = x - p->x, dz = z - p->z, d = hypotf(dx, dz) + 1e-4f, sp = d < 0.6f ? d : 0.6f;
        p->vx = dx / d * sp; p->vz = dz / d * sp; p->vy -= 0.05f; p->x += p->vx; p->z += p->vz; p->y += p->vy; resolve_collision(p);
        if (t % 60 == 0) { if (hypotf(p->x - lx, p->z - lz) < 1.0f) stuck++; else stuck = 0; if (stuck > 4) { bigo_campus_uv(q, p->x, p->z, &u, &v); int s, i, j, h = bigo_campus_in(u, v, p->y - g_y, &s, &i, &j); printf("   stuck at %.1f, %.1f, %.1f (house %d storey %d cell %d, %d '%c')\n", u, v, p->y - g_y, h, h < 0 ? 0 : s, h < 0 ? 0 : i, h < 0 ? 0 : j, h < 0 ? ' ' : bigo_campus_cell(h, s, i, j)); return 0; } lx = p->x; lz = p->z; }
    }
    return 0;
}
static void walks(void) {
    printf("== on foot ==\n"); int got = 0, want = 0, flips = 0;
    for (int which = 0; which < 3; which++) {
        if (which) { for (unsigned s = 1; s < 40; s++) { bigo_city_init_kind(&C, s * 104729u, which == 1 ? 1 : 3); if (bigo_campus(&C) && bigo_campus(&C)->turn == which) break; } } else bigo_city_init_kind(&C, 18520u, 0);
        const BigoCampus *q = bigo_campus(&C); if (!q) { CHECK(0, "no city to walk in"); continue; } g_y = bigo_campus_y(&C); PlayerState p; memset(&p, 0, sizeof p); p.active = 1; p.scene_id = SCENE_CUSTOM_LEVEL; p.health = 100;
        bigo_campus_at(q, 312, 606, &p.x, &p.z); p.y = g_y + 0.5f; build(p.x, p.y, p.z);
        static const signed char to[18][4] = { { 0, -3, 34, 28 }, { 0, -5, 20, 16 }, { 0, -2, 1, 24 }, { 0, -4, 19, 14 }, { 3, 0, 8, 20 }, { 0, 0, 19, 30 }, { 0, 8, 19, 23 }, { 0, -1, 14, 21 }, { 1, 2, 24, 20 }, { 2, 1, 23, 12 }, { 3, 1, 17, 25 }, { 3, 0, 28, 10 }, { 4, 1, 5, 14 }, { 5, 1, 14, 24 }, { 6, 1, 26, 25 }, { 7, 0, 3, 4 }, { 8, 0, 3, 4 }, { 6, 0, 27, 14 } };
        for (int k = 0; k < 18; k++) { int n = bigo_campus_node_of(to[k][0], to[k][1], to[k][2], to[k][3]); CHECK(n >= 0, "nobody stands at stop %d", k); if (n < 0) continue; want++; int ok = walk(&p, n, 60000, &flips); got += ok; CHECK(ok, "city %d: they never got to %s, storey %d (%d, %d)", which, bigo_campus_house(to[k][0])->name, to[k][1], to[k][2], to[k][3]); if (!ok) { bigo_campus_node_at(n, &p.x, &p.z, &p.y); float u = p.x, v = p.z; bigo_campus_at(q, u, v, &p.x, &p.z); p.y += g_y + 0.3f; p.vy = 0; build(p.x, p.y, p.z); } }
    }
    {   /* the aquariums hold: whoever jumps at one over the rail, from any side and at any height somebody can get to, stays out of it */
        bigo_city_init_kind(&C, 18520u, 0); const BigoCampus *q = bigo_campus(&C); g_y = bigo_campus_y(&C); const CampusTank *t; int nt = bigo_campus_tanks(&t), in = 0, tries = 0; CHECK(nt == 4, "%d aquariums", nt);
        for (int k = 0; k < nt; k++, t++) for (float up = t->y0 + 0.5f; up < t->y1 - 1.0f; up += CAMPUS_STOREY * 0.62f) for (int side = 0; side < 4; side++) {
            float mu = (t->u0 + t->u1) * 0.5f, mv = (t->v0 + t->v1) * 0.5f, du = side == 0 ? 1 : side == 1 ? -1 : 0, dv = side == 2 ? 1 : side == 3 ? -1 : 0, u = mu - du * ((t->u1 - t->u0) * 0.5f + 1.6f), v = mv - dv * ((t->v1 - t->v0) * 0.5f + 1.6f), a, b; if (t->gap && du != 0 && up < CAMPUS_ARCH) continue;      /* (that is the way through) */
            PlayerState p; memset(&p, 0, sizeof p); p.active = 1; p.scene_id = SCENE_CUSTOM_LEVEL; p.health = 100; bigo_campus_at(q, u, v, &p.x, &p.z); bigo_campus_at(q, u + du, v + dv, &a, &b); float vx = a - p.x, vz = b - p.z; p.y = g_y + up; build(p.x, p.y, p.z); tries++;
            for (int i = 0; i < 40; i++) { p.vx = vx * 0.6f; p.vz = vz * 0.6f; p.vy = 0; p.x += p.vx; p.z += p.vz; resolve_collision(&p); bigo_campus_uv(q, p.x, p.z, &u, &v); if (fabsf(u - mu) < (t->u1 - t->u0) * 0.5f - 2.0f && fabsf(v - mv) < (t->v1 - t->v0) * 0.5f - 2.0f) { in++; CHECK(0, "aquarium %d: you get in from side %d at %.1f", k, side, up); break; } }
        }
        printf("   %d jumps at %d aquariums, %d got in\n", tries, nt, in); CHECK(tries > 40, "only %d jumps", tries);
    }
    printf("   %d of %d ways walked, the level built again %d times\n", got, want, flips);
}
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0); plans(); where(); boxes(); walks();
    printf("bigo_campus_test: %d checks, %d failed\n", g_checks, g_fail); return g_fail != 0;
}
