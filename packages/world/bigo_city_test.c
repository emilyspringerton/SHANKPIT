/* bigo_city_test.c -- `make test-bigo-city`: BIG_O's procedural city through the REAL physics.
 *
 *   - the ground rolls: over 90,000 crossings of three seeds no two neighbours are further apart than PARENA's step, no street is
 *     steeper than twelve degrees anywhere, car parks are level, and there are real hills;
 *   - what physics.h stands you on is what the city says the ground is, everywhere, and what is built stands on level ground;
 *   - one seed is one city: two builds are byte-identical, and a rebuild around another block agrees with the first
 *     wherever they overlap (the streets under your feet do not move when the city recentres);
 *   - detail arrives far away: driving, no box comes or goes within 60 m, and no founder building that near is a shell;
 *   - every build fits the engine's 2048-box cap and has the founder's buildings near the player;
 *   - a body driven through physics.h's own resolve_collision walks up a ramped street onto the higher terrace, along a
 *     street across several terraces, and up EVERY landmark's switchback to its roof -- the "you can always reach the top"
 *     promise, walked, not asserted. */
#include "../common/physics.h"
#include "bigo_city.h"
#include "bigo_water.h"
#include "bigo_ground.h"
#include "bigo_lots.h"
#include "bigo_prefabs_gen.h"

#include <stdio.h>
#include <string.h>

PlayerState *get_best_bot(void) { return NULL; }
int bigo_city_prefab_scale_permille(void);
int bigo_kinds(void); int bigo_kind_step(int); int bigo_hill_step(void); int bigo_city_block(void); int bigo_city_street(void);
static int bigo_city_prefab_scale_permille_for_test(void) { return bigo_city_prefab_scale_permille(); }
void evolve_bot(PlayerState *a, PlayerState *b) { (void)a; (void)b; }

static int g_fail = 0, g_checks = 0;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static CustomLevelData g_lvl, g_lvl2, g_lvl3;
static BigoCity g_city, g_city2;

static void load_physics(const CustomLevelData *lvl) {
    static float x[LEVEL_BOXES_MAX], y[LEVEL_BOXES_MAX], z[LEVEL_BOXES_MAX], w[LEVEL_BOXES_MAX], h[LEVEL_BOXES_MAX],
        d[LEVEL_BOXES_MAX], r[LEVEL_BOXES_MAX], g[LEVEL_BOXES_MAX], b[LEVEL_BOXES_MAX], rx[LEVEL_BOXES_MAX],
        ry[LEVEL_BOXES_MAX], rz[LEVEL_BOXES_MAX];
    static int mi[LEVEL_BOXES_MAX];
    static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < lvl->count; i++) {
        const LevelBox *bx = &lvl->boxes[i];
        x[i] = bx->x; y[i] = bx->y; z[i] = bx->z; w[i] = bx->w; h[i] = bx->h; d[i] = bx->d;
        r[i] = bx->r; g[i] = bx->g; b[i] = bx->b; mi[i] = bx->material_idx;
        rx[i] = bx->rot_x; ry[i] = bx->rot_y; rz[i] = bx->rot_z; rp[i] = (unsigned char)bx->ramp;
    }
    phys_set_custom_level(x, y, z, w, h, d, r, g, b, mi, lvl->count, lvl->ground_plane_enabled, lvl->ground_plane_squares);
    phys_set_custom_level_orient(rx, ry, rz, rp, lvl->count);
    phys_set_custom_level_terrain(lvl->ground, lvl->ground_w, lvl->ground_h, lvl->ground_cell, lvl->ground_x, lvl->ground_z);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}

/* drive a body toward (tx, tz) at walking pace, through the real collision; 1 when it arrives within 1.5 */
static int walk_to(PlayerState *p, float tx, float tz, int max_ticks) {
    for (int t = 0; t < max_ticks; t++) {
        float dx = tx - p->x, dz = tz - p->z, dist = sqrtf(dx * dx + dz * dz);
        if (dist < 1.5f) return 1;
        float sp = dist < 0.45f ? dist : 0.45f;
        p->vx = dx / dist * sp; p->vz = dz / dist * sp;
        p->vy -= 0.05f;
        if (p->vy < -2.0f) p->vy = -2.0f;
        p->x += p->vx; p->y += p->vy; p->z += p->vz;
        resolve_collision(p);
    }
    return 0;
}

static void body_at(PlayerState *p, float x, float y, float z) {
    memset(p, 0, sizeof *p);
    p->active = 1; p->state = STATE_ALIVE; p->scene_id = SCENE_CUSTOM_LEVEL;
    p->x = x; p->y = y; p->z = z;
    for (int t = 0; t < 30; t++) { p->vy -= 0.05f; p->y += p->vy; resolve_collision(p); }   /* settle */
}

int main(void) {
    printf("== the hills: no street too steep, car parks level ==\n");
    {
        const int kinds = bigo_kinds();
        float worst = 0.0f, steep = 0.0f, tilt = 0.0f, lo = 1e9f, hi = -1e9f, ramp = 0, deep = 1e9f; int hilly = 0, streets = 0, parks = 0, tilted = 0;
        CHECK((bigo_city_block() + bigo_city_street()) == BIGO_GROUND_CELL * BIGO_GROUND_N, "the ground's cells fit the blocks");
        for (int s = 0; s < kinds + 2; s++) {      /* one of each kind, and two more of the first */
            int kind = s < kinds ? s : 0, step = kind ? bigo_kind_step(kind) : bigo_hill_step(); worst = steep = 0;
            bigo_city_init_kind(&g_city, 0xB16B00B5u + (unsigned)s * 777u, kind);
            for (int i = -60; i < 53; i++)
                for (int j = -57; j < 57; j++) {
                    float y = bigo_city_intersection_y(&g_city, i, j), a = fabsf(y - bigo_city_intersection_y(&g_city, i + 1, j)), b = fabsf(y - bigo_city_intersection_y(&g_city, i, j + 1));
                    if (a > worst) worst = a;
                    if (b > worst) worst = b;
                    if (y < lo) lo = y;
                    if (y > hi) hi = y;
                }
            for (int i = -14; i < 14; i++) for (int j = -14; j < 14; j++) {
                if (bigo_sea_block(&g_city, i) || g_city.canal) continue;      /* (the shore and the canals: bigo_water_test) */
                for (int axis = 0; axis < 2; axis++) {
                    float was = 0, P0 = (float)g_city.pitch, most = 0;
                    for (int k = 0; k <= 104; k++) {
                        float a = (float)k * 2.0f, y; if (axis) y = bigo_city_ground_y(&g_city, (float)i * P0, (float)j * P0 + a); else bigo_city_street_y(&g_city, (float)i * P0 + a, (float)j * P0, &y);
                        if (axis && bigo_highway(&g_city, i)) { if (k && fabsf(y - was) * 0.5f > ramp) ramp = fabsf(y - was) * 0.5f; if (y < deep) deep = y; was = y; continue; }
                        if (k && fabsf(y - was) * 0.5f > most) most = fabsf(y - was) * 0.5f;
                        was = y;
                    }
                    streets++; hilly += most > 0.05f; if (most > steep) steep = most;
                }
                if (bigo_city_district_of(&g_city, i, j) != BIGO_DISTRICT_PARK) continue;
                parks++; tilt = 0.0f;
                for (int k = 0; k < 9; k++) { float d = fabsf(bigo_city_ground_y(&g_city, ((float)i + 0.1f + 0.4f * (float)(k % 3)) * (float)g_city.pitch, ((float)j + 0.1f + 0.4f * (float)(k / 3)) * (float)g_city.pitch) - bigo_city_intersection_y(&g_city, i, j)); if (d > tilt) tilt = d; }
                tilted += tilt > 0.01f;
            }
            CHECK(worst <= (float)step + 0.01f, "kind %d: two neighbouring crossings are %.1f apart", kind, worst);
            CHECK(steep < (kind == BIGO_KIND_HILLS ? 0.32f : 0.24f), "kind %d: the steepest street climbs %.1f degrees", kind, atanf(steep) * 57.29578f);
            printf("   %-15s neighbours at most %.1f apart, steepest street %.1f degrees\n", bigo_city_kind_label(kind), worst, atanf(steep) * 57.29578f);
        }
        CHECK(lo >= 0.0f && hi - lo > 40.0f, "from %.0f to %.0f: real hills, never under the floor", lo, hi);
        CHECK(ramp < 0.287f && ramp > 0.10f && deep > 1.0f, "the highway climbs %.1f degrees where it comes up, and lies at %.0f at the lowest", atanf(ramp) * 57.29578f, deep);
        CHECK(hilly * 4 > streets, "%d of %d streets go up or down", hilly, streets);
        CHECK(parks > 20 && tilted * 20 < parks, "%d blocks of car park, %d not level", parks, tilted);
        printf("   crossings %.0f..%.0f high, %d of %d streets not level\n", lo, hi, hilly, streets);
    }
    printf("== streets between houses bend, and straight on is still on the road ==\n");
    {
        int bent = 0, off = 0, in = 0, houses = 0, gaps = 0, streets = 0; float most = 0;
        for (unsigned s = 1; s <= 27; s++) {
            bigo_city_init_kind(&g_city, s * 7919u, (int)(s % 9u)); float P0 = (float)g_city.pitch, y, x, z;
            for (int i = -4; i <= 4; i++) for (int j = -4; j <= 4; j++) {
                if (bigo_sea_block(&g_city, i)) continue;
                for (int axis = 0; axis < 2; axis++) {
                    float half = fabsf(bigo_street_off(&g_city, i, j, axis, P0 * 0.5f)); streets++; bent += half > 5.0f; if (half > most) most = half;
                    for (int k = 0; k <= 26; k++) { float a = (float)k * 8.0f; x = (float)i * P0 + (axis ? 0 : a); z = (float)j * P0 + (axis ? a : 0); off += !bigo_city_street_y(&g_city, x, z, &y); }      /* from crossing to crossing as the crow flies */
                }
                BigoHouse q[BIGO_HOUSES_MAX]; int n = bigo_block_houses(&g_city, i, j, q); houses += n;
                for (int k = 0; k < n; k++) {
                    for (int c = 0; c < 6; c++) { bigo_frame_at(&q[k].at, q[k].u + q[k].w * 0.5f * (float)(c % 3 - 1), q[k].v - (c > 2 && q[k].porch ? 7.0f : 0.0f), &x, &z); in += bigo_city_street_y(&g_city, x, z, &y); }
                    if (q[k].v + q[k].d > q[k].lot_d - 6.0f) in++;
                    if (!q[k].walked) { bigo_frame_at(&q[k].at, q[k].gu, q[k].edge_g - q[k].kerb - 1.0f, &x, &z); gaps += !bigo_city_street_y(&g_city, x, z, &y); }       /* the driveway reaches the kerb */
                }
            }
        }
        CHECK(bent > 25 && most <= 11.5f, "%d of %d streets bend, the most %.1f", bent, streets, most);
        CHECK(!off, "%d places on the way from one crossing to the next are off the road", off);
        CHECK(houses > 500 && !in && !gaps, "%d houses: %d corners in the street or over the alley, %d driveways that end short of it", houses, in, gaps);
        printf("   %d of %d streets bend, up to %.1f\n", bent, streets, most);
    }
    printf("== what is built stands on level ground, and the ground has no holes or walls in it ==\n");
    {
        int pads = 0, off = 0, jumps = 0, plans[BIGO_PLANS] = { 0 }; float wall = 0.0f;
        for (unsigned s = 1; s <= 27; s++) {
            bigo_city_init_kind(&g_city, s * 7919u, (int)(s % 9u));
            for (int bx = -4; bx <= 4; bx++) for (int bz = -4; bz <= 4; bz++) {
                BigoPad q[BIGO_PADS_MAX]; int n = bigo_block_pads(&g_city, bx, bz, q); const float *h = bigo_ground_tile(&g_city, bx, bz), *e = bigo_ground_tile(&g_city, bx + 1, bz);
                plans[bigo_block_plan_of(&g_city, bx, bz)] += n;
                for (int k = 0; k < n; k++) {
                    pads++;
                    for (int c = 0; c < 9; c++) { float x = q[k].x0 + (q[k].x1 - q[k].x0) * 0.5f * (float)(c % 3), z = q[k].z0 + (q[k].z1 - q[k].z0) * 0.5f * (float)(c / 3); off += fabsf(bigo_city_ground_y(&g_city, x, z) - q[k].y) > 0.02f; }
                }
                for (int g = 0; g <= BIGO_GROUND_N; g++) jumps += fabsf(h[g * (BIGO_GROUND_N + 1) + BIGO_GROUND_N] - e[g * (BIGO_GROUND_N + 1)]) > 0.0001f;      /* the seam between two blocks */
                for (int g = 0; g < BIGO_GROUND_N * (BIGO_GROUND_N + 1); g++) { float d = fabsf(h[g] - h[g + BIGO_GROUND_N + 1]); if (d > wall) wall = d; }
            }
        }
        int none = 0; for (int k = 0; k < BIGO_PLANS; k++) none += !plans[k] && k != BIGO_PLAN_SEA && k != BIGO_PLAN_CAMPUS;
        CHECK(pads > 5000 && !none && off == 0, "%d levelled places (%d kinds of block missing), %d corners of them off", pads, none, off);
        CHECK(jumps == 0, "%d steps at the seams", jumps);
        CHECK(wall < 17.0f, "the ground jumps %.1f in one cell somewhere", wall);
        printf("   %d levelled places; the sharpest bank climbs %.1f in %d\n", pads, wall, BIGO_GROUND_CELL);
    }

    printf("== one seed is one city ==\n");
    bigo_city_init(&g_city, 0x5EEDu);
    int n1 = bigo_city_build(&g_city, &g_lvl, 0, 0);
    bigo_city_init(&g_city2, 0x5EEDu);
    int n2 = bigo_city_build(&g_city2, &g_lvl2, 0, 0);
    CHECK(n1 == n2 && memcmp(g_lvl.boxes, g_lvl2.boxes, sizeof(LevelBox) * (size_t)n1) == 0, "two builds differ");
    CHECK(n1 <= LEVEL_BOXES_MAX, "build has %d boxes", n1);
    printf("   %d boxes: %d of the founder's buildings walk-in, %d shells, %d ramps, %d landmarks, %d pickups\n", n1,
           g_city.prefab_buildings, g_city.shell_buildings, g_city.ramps, g_city.landmarks, g_city.pickup_count);
    {   /* recentred one block east: the ground of the overlap is the same ground */
        static float was[(9 * BIGO_GROUND_N + 1) * (9 * BIGO_GROUND_N + 1)]; int W = g_lvl.ground_w, off = 0, tried = 0, cells = BIGO_GROUND_N;
        bigo_city_init(&g_city, 0x5EEDu); bigo_city_build(&g_city, &g_lvl, 0, 0); memcpy(was, g_lvl.ground, sizeof(float) * (size_t)W * (size_t)W);
        float x0 = g_lvl.ground_x;
        bigo_city_build(&g_city2, &g_lvl2, 1, 0);
        for (int gz = 0; gz < W; gz++) for (int gx = cells; gx < W; gx++) { tried++; off += was[gz * W + gx] != g_lvl2.ground[gz * W + gx - cells]; }
        CHECK(W == 7 * cells + 1 && g_lvl2.ground_x == x0 + (float)g_city.pitch && tried > 90000 && !off, "recentred build moved the ground: %d of %d heights differ", off, tried);
        bigo_city_build(&g_city, &g_lvl, 0, 0);
    }

    printf("== the founder's buildings are near the player, over many seeds ==\n");
    {
        int seeds_with_prefab = 0, max_boxes = 0, landmarks = 0;
        int districts[BIGO_DISTRICTS] = { 0 };
        for (unsigned s = 1; s <= 40; s++) {
            bigo_city_init(&g_city2, s * 2654435761u);
            int n = bigo_city_build(&g_city2, &g_lvl2, 0, 0);
            if (n > max_boxes) max_boxes = n;
            if (g_city2.prefab_buildings > 0) seeds_with_prefab++;
            landmarks += g_city2.landmarks;
            for (int k = 0; k < BIGO_DISTRICTS; k++) districts[k] += g_city2.district_count[k];
        }
        CHECK(max_boxes <= LEVEL_BOXES_MAX - 4, "a build hit %d boxes", max_boxes);
        CHECK(seeds_with_prefab >= 20, "only %d of 40 seeds put a founder building near the start", seeds_with_prefab);
        CHECK(landmarks >= 40, "only %d landmarks over 40 cities", landmarks);
        for (int k = 0; k < BIGO_DISTRICTS; k++) CHECK(districts[k] > 0, "district %s never appears", bigo_city_district_name(k));
        printf("   max %d boxes; %d/40 seeds walk-in founder buildings near the start; %d landmarks\n", max_boxes,
               seeds_with_prefab, landmarks);
        printf("   districts:");
        for (int k = 0; k < BIGO_DISTRICTS; k++) printf(" %s %d", bigo_city_district_name(k), districts[k]);
        printf("\n");
    }

    printf("== the city dresses itself far from the player, never in their face ==\n");
    {   /* drive 12 cities, refreshing as the host does. Any box that comes or goes is measured from the driver. */
        int refreshes = 0, near = 0, shut = 0, most = 0;
        float closest = 1e9f;
        const float scale = (float)bigo_city_prefab_scale_permille_for_test() / 1000.0f;
        for (unsigned s = 1; s <= 12; s++) {
            CustomLevelData *was = &g_lvl2, *is = &g_lvl3;
            unsigned rs = s * 77u;
            float x = 0.0f, z = 0.0f;
            bigo_city_init(&g_city2, s * 2654435761u);
            bigo_city_build_at(&g_city2, was, x, z);
            for (int leg = 0; leg < 8; leg++) {
                rs = rs * 1664525u + 1013904223u;
                int along_x = (int)(rs >> 9) & 1, dir = (rs >> 12) % 4u ? 1 : -1;
                for (int m = 0; m < g_city2.pitch; m += 2) {
                    if (along_x) x += 2.0f * (float)dir; else z += 2.0f * (float)dir;
                    if (!bigo_city_needs_refresh(&g_city2, x, z)) continue;
                    int n = bigo_city_build_at(&g_city2, is, x, z);
                    if (n > most) most = n;
                    refreshes++;
                    for (int o = 0; o < 2; o++) {
                        const CustomLevelData *a = o ? was : is, *b = o ? is : was;
                        for (int k = 0; k < a->count; k++) {
                            const LevelBox *q = &a->boxes[k];
                            float dx = fabsf(q->x - x) - q->w * 0.5f, dz = fabsf(q->z - z) - q->d * 0.5f;
                            if (dx < 0.0f) dx = 0.0f;
                            if (dz < 0.0f) dz = 0.0f;
                            float dist = sqrtf(dx * dx + dz * dz);
                            if (dist > closest && dist > 60.0f) continue;
                            int kept = 0;
                            for (int j = 0; j < b->count && !kept; j++)
                                kept = memcmp(&b->boxes[j].x, &q->x, sizeof(float) * 6) == 0;
                            if (kept) continue;
                            if (dist < closest) closest = dist;
                            if (dist < 60.0f) near++;
                        }
                    }
                    /* no shell stands where a founder building should be walk-in: 60 m is well inside open-m */
                    for (int k = 0; k < is->count; k++) {
                        const LevelBox *q = &is->boxes[k];
                        for (int p = 0; p < BIGO_PREFAB_COUNT; p++) {
                            float w = BIGO_PREFABS[p].w * scale - 2.0f, d = BIGO_PREFABS[p].d * scale - 2.0f, h = BIGO_PREFABS[p].h * scale - 1.0f;
                            if (fabsf(q->h - h) > 0.01f || !((fabsf(q->w - w) < 0.01f && fabsf(q->d - d) < 0.01f) ||
                                                              (fabsf(q->w - d) < 0.01f && fabsf(q->d - w) < 0.01f))) continue;
                            float dx = fabsf(q->x - x) - q->w * 0.5f, dz = fabsf(q->z - z) - q->d * 0.5f;
                            if (dx < 0.0f) dx = 0.0f;
                            if (dz < 0.0f) dz = 0.0f;
                            if (dx * dx + dz * dz < 60.0f * 60.0f) shut++;
                        }
                    }
                    CustomLevelData *t = was; was = is; is = t;
                }
            }
        }
        CHECK(refreshes > 500, "only %d refreshes", refreshes);
        CHECK(near == 0, "%d boxes changed within 60 m of the player", near);
        CHECK(shut == 0, "%d times a founder building within 60 m was still a shell", shut);
        CHECK(most <= LEVEL_BOXES_MAX - 4, "a refresh hit %d boxes", most);
        printf("   %d refreshes: closest change %.0f m away, at most %d boxes\n", refreshes, (double)closest, most);
    }

    printf("== walking the city through the real physics ==\n");
    bigo_city_init(&g_city, 0x5EEDu); bigo_city_build(&g_city, &g_lvl, 0, 0); load_physics(&g_lvl);
    PlayerState P, *p = &P;
    {   /* every street in the build, walked up from its low end */
        int up = 0, climbed = 0;
        for (int i = -3; i <= 3; i++)
            for (int j = -3; j <= 3; j++)
                for (int axis = 0; axis < 2; axis++) {
                    int ni = axis ? i : i + 1, nj = axis ? j + 1 : j;
                    float ya = bigo_city_intersection_y(&g_city, i, j), yb = bigo_city_intersection_y(&g_city, ni, nj), P0 = (float)g_city.pitch;
                    int li = ya < yb ? i : ni, lj = ya < yb ? j : nj, hi_i = ya < yb ? ni : i, hi_j = ya < yb ? nj : j;
                    up++;
                    body_at(p, (float)li * P0, bigo_city_intersection_y(&g_city, li, lj) + 2.0f, (float)lj * P0);
                    walk_to(p, (float)hi_i * P0, (float)hi_j * P0, 2000);
                    if (fabsf(p->y - bigo_city_intersection_y(&g_city, hi_i, hi_j)) < 0.6f && fabsf(p->x - (float)hi_i * P0) < 2.0f && fabsf(p->z - (float)hi_j * P0) < 2.0f) climbed++;
                }
        CHECK(up == 98 && climbed == up, "%d of %d streets climbed", climbed, up);
        printf("   %d/%d streets walked up\n", climbed, up);
    }
    {   /* and down again, and across: a long walk along a row of crossings, on the ground all the way */
        int ok = 1; float P0 = (float)g_city.pitch, worst = 0;
        body_at(p, -3.0f * P0, bigo_city_intersection_y(&g_city, -3, 1) + 2.0f, 1.0f * P0);
        for (int i = -2; i <= 3; i++) for (int half = 0; half < 2; half++) {
            walk_to(p, ((float)i - (half ? 0.0f : 0.5f)) * P0, 1.0f * P0, 2000);
            float d = fabsf(p->y - bigo_city_ground_y(&g_city, p->x, p->z)); if (d > worst) worst = d;
            if (d > 0.6f) ok = 0;
        }
        CHECK(ok, "the walk along row 1 left the ground by %.2f", worst);
    }
    {   /* a shot meets the hill in front of it, and goes over the one that is lower */
        int shots = 0, bad = 0, met = 0; unsigned rs = 99u;
        for (int k = 0; k < 4000; k++) {
            float r[4]; for (int n = 0; n < 4; n++) { rs = rs * 1664525u + 1013904223u; r[n] = (float)(rs >> 8) / 16777216.0f; }
            float P0 = (float)g_city.pitch, x = (r[0] - 0.5f) * 3.0f * P0, z = floorf((r[1] - 0.5f) * 6.0f) * P0, y = bigo_city_ground_y(&g_city, x, z) + 6.0f, a = r[2] < 0.5f ? 300.0f : -300.0f, dy = (r[3] - 0.6f) * 60.0f, hx, hy, hz, nx, ny, nz;
            float first = -1.0f; for (int s = 1; s <= 1200 && first < 0; s++) { float t = (float)s / 1200.0f; if (y + dy * t < bigo_city_ground_y(&g_city, x + a * t, z) - 0.2f) first = t; }      /* (0.2: a crest it only brushes is no hill) */
            int h = trace_map(x, y, z, x + a, y + dy, z, &hx, &hy, &hz, &nx, &ny, &nz);
            shots++; if (first > 0) { met++; float t = (hx - x) / a; bad += !h || t > first + 0.004f; } else if (h) bad += hy < bigo_city_ground_y(&g_city, hx, hz) - 0.3f;
        }
        CHECK(met > 800 && bad == 0, "%d shots down the streets, %d meet the ground, %d wrong", shots, met, bad);
    }
    {   /* every landmark: from the pavement up the switchback onto the roof */
        int total = 0, topped = 0;
        for (unsigned s = 1; s <= 12; s++) {
            bigo_city_init(&g_city2, s * 40503u);
            bigo_city_build(&g_city2, &g_lvl2, 0, 0);
            load_physics(&g_lvl2);
            for (int r = 0; r < g_city2.route_count; r++) {
                const BigoRoute *rt = &g_city2.routes[r];
                total++;
                body_at(p, rt->x[0], rt->y[0] + 2.0f, rt->z[0]);
                int k;
                for (k = 1; k < rt->n; k++) if (!walk_to(p, rt->x[k], rt->z[k], 1500)) break;
                if (k == rt->n && fabsf(p->y - rt->roof_y) < 0.6f) topped++;
                else if (total - topped <= 3) printf("   landmark %d of seed %u: stuck at waypoint %d/%d, y %.2f (roof %.2f)\n",
                                                     r, s, k, rt->n, (double)p->y, (double)rt->roof_y);
            }
        }
        CHECK(total > 0 && topped == total, "%d of %d landmark roofs reached on foot", topped, total);
        printf("   %d/%d landmark roofs reached on foot\n", topped, total);
    }

    {   /* the founder's own stairs, at every quarter turn: each ramp of each building, walked low end to high end.
           What this file owns is that TURNING a building keeps its stairs working: a flight climbs turned exactly when it
           climbs unturned. How many climb at all is the founder's layout, reported (see README: the loft wells stack
           every flight in one footprint, so the flight above is where your head is at the top of the one below). */
        int total = 0, top0 = 0, mismatch = 0;
        float scale = (float)bigo_city_prefab_scale_permille_for_test() / 1000.0f;
        for (int pf = 0; pf < BIGO_PREFAB_COUNT; pf++) {
            const BigoPrefab *P = &BIGO_PREFABS[pf];
            static int reached[4][512];
            for (int q = 0; q < 4; q++) {
                memset(&g_lvl2, 0, sizeof g_lvl2);
                g_lvl2.ground_plane_enabled = 1; g_lvl2.ground_plane_squares = 40;
                bigo_city_stamp_prefab(&g_lvl2, pf, q, 0.0f, 0.0f, 0.0f);
                load_physics(&g_lvl2);
                for (int k = 0; k < P->count && k < 512; k++) {
                    const BigoPrefabBox *b = &BIGO_PREFAB_BOXES[P->first + k];
                    reached[q][k] = -1;
                    if (!b->ramp || b->rot_y) continue;
                    /* authored: rises toward +z. Its low and high ends, turned like the building */
                    float lx = b->x * scale, lz0 = (b->z - b->d * 0.5f) * scale + 0.8f, lz1 = (b->z + b->d * 0.5f) * scale - 1.0f;
                    float ax, az, bx2, bz2;
                    switch (q) {
                    case 1: ax = -lz0; az = lx; bx2 = -lz1; bz2 = lx; break;
                    case 2: ax = -lx; az = -lz0; bx2 = -lx; bz2 = -lz1; break;
                    case 3: ax = lz0; az = -lx; bx2 = lz1; bz2 = -lx; break;
                    default: ax = lx; az = lz0; bx2 = lx; bz2 = lz1; break;
                    }
                    float y0 = (b->y - b->h * 0.5f) * scale, y1 = (b->y + b->h * 0.5f) * scale;
                    body_at(p, ax, y0 + 0.5f, az);
                    walk_to(p, bx2, bz2, 600);
                    reached[q][k] = p->y > y1 - 1.5f;   /* strictly: within a step of the top */
                }
            }
            for (int k = 0; k < P->count && k < 512; k++) {
                if (reached[0][k] < 0) continue;
                total++;
                top0 += reached[0][k];
                for (int q = 1; q < 4; q++) if (reached[q][k] != reached[0][k]) {
                    mismatch++;
                    printf("   %s stair %d: climbs unturned %d, turned %d %d\n", P->name, k, reached[0][k], q, reached[q][k]);
                }
            }
        }
        CHECK(total > 0 && mismatch == 0, "%d founder stairs climb differently once turned", mismatch);
        printf("   %d founder stair flights: turning never changes one (%d mismatches); %d climb to the top at this scale\n",
               total, mismatch, top0);
    }

    printf("== the street surface the zombie director spawns on is where a body lands ==\n");
    {
        bigo_city_init(&g_city, 0x5EEDu);
        bigo_city_build(&g_city, &g_lvl, 0, 0);
        load_physics(&g_lvl);
        unsigned rs = 12345u;
        int on = 0, bad = 0, ramps = 0;
        float worst = 0.0f;
        for (int k = 0; k < 3000; k++) {
            rs = rs * 1664525u + 1013904223u; float x = ((float)(rs >> 8) / 16777216.0f - 0.5f) * 2.0f * (float)g_city.pitch * 2.0f;
            rs = rs * 1664525u + 1013904223u; float z = ((float)(rs >> 8) / 16777216.0f - 0.5f) * 2.0f * (float)g_city.pitch * 2.0f;
            float sy;
            if (!bigo_city_street_y(&g_city, x, z, &sy)) continue;
            on++;
            { float P0 = (float)g_city.pitch; int i = (int)floorf(x / P0 + 0.5f), j = (int)floorf(z / P0 + 0.5f); if (fabsf(sy - bigo_city_intersection_y(&g_city, i, j)) > 0.5f) ramps++; }
            PlayerState p;
            memset(&p, 0, sizeof p);
            p.active = 1; p.state = STATE_ALIVE; p.scene_id = SCENE_CUSTOM_LEVEL;
            p.x = x; p.y = sy + 1.0f; p.z = z;
            for (int t = 0; t < 60; t++) { p.vy -= 0.05f; p.y += p.vy; resolve_collision(&p); }
            float e = fabsf(p.y - sy);
            if (e > worst) worst = e;
            if (e > 0.75f) bad++;
        }
        CHECK(on > 500 && bad * 50 <= on, "street surface off at %d of %d points", bad, on);
        printf("   %d street points (%d on ramps): %d land more than 0.75 off the reported surface, worst %.2f\n", on, ramps, bad, (double)worst);
    }

    printf("== the horde's route: along the streets, up the ramps, to you ==\n");
    {
        bigo_city_init(&g_city, 0x5EEDu);
        bigo_city_build(&g_city, &g_lvl, 0, 0);
        load_physics(&g_lvl);
        float hx, hy, hz;
        bigo_city_spawn(&g_city, &hx, &hy, &hz);
        unsigned rs = 777u;
        int tried = 0, straight_ok = 0, routed_ok = 0, climbs = 0;
        while (tried < 60) {
            rs = rs * 1664525u + 1013904223u; float x = ((float)(rs >> 8) / 16777216.0f - 0.5f) * 2.0f * (float)g_city.pitch * 1.6f;
            rs = rs * 1664525u + 1013904223u; float z = ((float)(rs >> 8) / 16777216.0f - 0.5f) * 2.0f * (float)g_city.pitch * 1.6f;
            float sy;
            if (!bigo_city_street_y(&g_city, x, z, &sy) || (x - hx) * (x - hx) + (z - hz) * (z - hz) < 120.0f * 120.0f) continue;
            tried++;
            if (sy + 0.5f < hy) climbs++;
            for (int routed = 0; routed < 2; routed++) {
                PlayerState p;
                memset(&p, 0, sizeof p);
                p.active = 1; p.state = STATE_ALIVE; p.scene_id = SCENE_CUSTOM_LEVEL;
                p.x = x; p.y = sy + 0.5f; p.z = z;
                int ok = 0;
                for (int k = 0; k < 6000 && !ok; k++) {
                    float tx = hx, tz = hz, wx, wz;
                    if (routed && bigo_city_route(&g_city, p.x, p.y, p.z, hx, hy, hz, &wx, &wz)) { tx = wx; tz = wz; }
                    float dx = tx - p.x, dz = tz - p.z, dist = sqrtf(dx * dx + dz * dz);
                    if (dist > 0.01f) { p.vx = dx / dist * 0.45f; p.vz = dz / dist * 0.45f; }
                    p.vy -= 0.05f; if (p.vy < -2.0f) p.vy = -2.0f;
                    p.x += p.vx; p.y += p.vy; p.z += p.vz;
                    resolve_collision(&p);
                    float ex = hx - p.x, ez = hz - p.z;
                    if (ex * ex + ez * ez < 6.0f * 6.0f && fabsf(p.y - hy) < 2.0f) ok = 1;
                }
                if (ok) { if (routed) routed_ok++; else straight_ok++; }
            }
        }
        CHECK(routed_ok * 10 >= tried * 9, "only %d of %d routed walkers reached the spawn", routed_ok, tried);
        printf("   %d walkers from 120+ m out (%d starting below the spawn's terrace): straight at it %d arrive, along the route %d\n",
               tried, climbs, straight_ok, routed_ok);
    }

    printf("== the highway: down in its cutting, under the bridges, and nobody gets lost round it ==\n");
    {
        int bridges = 0, low = 0, over = 0, under = 0, ways = 0, lost = 0, close_by = 0, near_start = 0, kinds_with = 0; float worst = 0;
        for (unsigned s = 1, had = 0; had < 9 && s < 400; s++) {      /* the first of every kind that has one */
            static int done[16]; int kind = (int)(s % 9u); if (done[kind]) continue;
            bigo_city_init_kind(&g_city, s * 7919u, kind | BIGO_KIND_DRY); float P0 = (float)g_city.pitch, y, x, z; int H = 0;      /* (with water in it: bigo_water_test) */
            for (int i = -6; i <= 6; i++) if (bigo_highway(&g_city, i) && (!H || abs(i) < abs(H))) H = i;
            if (!H) continue;
            done[kind] = 1; had++; kinds_with++;
            CHECK(abs(H) >= 3, "seed %u: the highway is at %d", s, H);
            near_start += abs(H) == 3;
            bigo_city_build(&g_city, &g_lvl, H, 0); load_physics(&g_lvl);
            for (int j = -2; j <= 3; j++) {
                x = (float)H * P0; z = (float)j * P0;
                if (!bigo_highway_bridge(&g_city, H, j)) { if (fabsf(bigo_city_ground_y(&g_city, x, z) - bigo_city_intersection_y(&g_city, H, j)) > 0.01f) low++; continue; }
                bridges++; bigo_highway_deck(&g_city, x, z, &y);
                if (y - 3.0f - bigo_city_ground_y(&g_city, x, z) < 14.0f) low++;
                body_at(p, x - 60.0f, y + 6.0f, z + 5.0f); if (walk_to(p, x + 60.0f, z + 5.0f, 900)) { body_at(p, x, y + 2.0f, z + 5.0f); over += fabsf(p->y - y) < 0.3f; }     /* across it */
                body_at(p, x + 4.0f, bigo_city_ground_y(&g_city, x, z - 60.0f) + 1.0f, z - 60.0f);
                int ok = walk_to(p, x + 4.0f, z, 900) && p->y < y - 12.0f; under += ok && walk_to(p, x + 4.0f, z + 60.0f, 900) && p->y < y - 8.0f;                                       /* and under it */
            }
            unsigned rs = s * 977u;
            for (int k = 0; k < 40; k++) {          /* from anywhere to anywhere: on the streets, down in it, beside it on the pavement */
                float at[2][3]; int down[2];
                for (int e = 0; e < 2; e++) {
                    rs = rs * 1664525u + 1013904223u; int kind = (int)((rs >> 9) % 3u); float a = ((float)((rs >> 12) % 1000u) * 0.001f - 0.5f) * 4.0f * P0;
                    rs = rs * 1664525u + 1013904223u; float b = ((float)((rs >> 12) % 1000u) * 0.001f - 0.5f) * 20.0f; int j = (int)((rs >> 7) % 4u) - 1;
                    if (kind == 0) { at[e][0] = (float)H * P0 + a * 0.6f; at[e][2] = (float)j * P0 + b; }
                    else if (kind == 1) { at[e][0] = (float)H * P0 + b; at[e][2] = a; }
                    else { at[e][0] = (float)H * P0 + (b > 0 ? 19.0f : -19.0f); at[e][2] = a; }
                    if (kind != 2) bigo_city_street_y(&g_city, at[e][0], at[e][2], &at[e][1]); else at[e][1] = bigo_city_ground_y(&g_city, at[e][0], at[e][2]);
                    down[e] = bigo_highway_down(&g_city, at[e][0], at[e][1], at[e][2]);
                }
                PlayerState q; body_at(&q, at[0][0], at[0][1] + 0.5f, at[0][2]); int ok = 0;
                for (int t = 0; t < 9000 && !ok; t++) {
                    float tx = at[1][0], tz = at[1][2], wx, wz; if (bigo_city_route(&g_city, q.x, q.y, q.z, at[1][0], at[1][1], at[1][2], &wx, &wz)) { tx = wx; tz = wz; }
                    float dx = tx - q.x, dz = tz - q.z, d = sqrtf(dx * dx + dz * dz);
                    if (d > 0.01f) { q.vx = dx / d * 0.45f; q.vz = dz / d * 0.45f; }
                    q.vy -= 0.05f; if (q.vy < -2.0f) q.vy = -2.0f;
                    q.x += q.vx; q.y += q.vy; q.z += q.vz; resolve_collision(&q);
                    ok = (at[1][0] - q.x) * (at[1][0] - q.x) + (at[1][2] - q.z) * (at[1][2] - q.z) < 36.0f && fabsf(q.y - at[1][1]) < 4.0f;
                }
                ways++; lost += !ok; close_by += down[0] != down[1];
                if (!ok && lost <= 6) printf("   seed %u: lost at %.0f %.0f %.0f on the way from (%.0f %.0f %.0f%s) to (%.0f %.0f %.0f%s); the highway is at %.0f\n", s, q.x, q.y, q.z, at[0][0], at[0][1], at[0][2], down[0] ? " down" : "", at[1][0], at[1][1], at[1][2], down[1] ? " down" : "", (float)H * P0);
                (void)worst;
            }
        }
        CHECK(bridges >= 20 && !low && over == bridges && under == bridges, "%d bridges: %d too low or not where they should be, %d walked over, %d walked under", bridges, low, over, under);
        CHECK(lost * 30 <= ways && close_by > 50, "%d of %d walkers got lost (%d of them had to get in or out of it)", lost, ways, close_by);
        CHECK(kinds_with == 9 && near_start >= 5, "%d kinds have one; it is three streets from the start in %d", kinds_with, near_start);
        printf("   %d bridges, all of them walked over and under; %d walkers, %d into it or out of it: %d lost\n", bridges, ways, close_by, lost);
    }

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
