/* bigo_city_test.c -- `make test-bigo-city`: BIG_O's procedural city through the REAL physics.
 *
 *   - the PARENA numbers keep the route guarantee, and over 90,000 intersections of three seeds no two neighbours are
 *     more than one terrace apart;
 *   - one seed is one city: two builds are byte-identical, and a rebuild around another block agrees with the first
 *     wherever they overlap (the streets under your feet do not move when the city recentres);
 *   - detail arrives far away: driving, no box comes or goes within 60 m, and no founder building that near is a shell;
 *   - every build fits the engine's 2048-box cap and has the founder's buildings near the player;
 *   - a body driven through physics.h's own resolve_collision walks up a ramped street onto the higher terrace, along a
 *     street across several terraces, and up EVERY landmark's switchback to its roof -- the "you can always reach the top"
 *     promise, walked, not asserted. */
#include "../common/physics.h"
#include "bigo_city.h"
#include "bigo_prefabs_gen.h"

#include <stdio.h>
#include <string.h>

PlayerState *get_best_bot(void) { return NULL; }
int bigo_city_prefab_scale_permille(void);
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
    printf("== the rules keep the route guarantee ==\n");
    CHECK(bigo_city_check_rules(), "noise slope must stay under one terrace per intersection");

    printf("== neighbouring intersections never differ by more than one terrace ==\n");
    {
        unsigned seeds[3] = { 1u, 0xB16B00B5u, 777u };
        int worst = 0, levels_seen[8] = { 0 };
        for (int s = 0; s < 3; s++) {
            bigo_city_init(&g_city, seeds[s]);
            for (int i = -150; i < 150; i++)
                for (int j = -150; j < 150; j++) {
                    int l = bigo_city_level(&g_city, i, j);
                    levels_seen[l & 7]++;
                    int a = abs(l - bigo_city_level(&g_city, i + 1, j)), b = abs(l - bigo_city_level(&g_city, i, j + 1));
                    if (a > worst) worst = a;
                    if (b > worst) worst = b;
                }
        }
        CHECK(worst <= 1, "worst neighbour step %d terraces", worst);
        int distinct = 0;
        for (int k = 0; k < 8; k++) distinct += levels_seen[k] > 0;
        CHECK(distinct >= 3, "the city should have real terrain: %d distinct levels", distinct);
        printf("   worst step %d, %d terrace levels in use\n", worst, distinct);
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
    {   /* recentred one block east: every street slab of the overlap is the same box */
        bigo_city_build(&g_city2, &g_lvl2, 1, 0);
        int match = 0, tried = 0;
        for (int a = 0; a < g_lvl.count; a++) {
            const LevelBox *b = &g_lvl.boxes[a];
            if (b->y > 0.0f || b->h < 25.0f) continue;              /* ground slabs only (they reach down to -30) */
            if (b->x < -200.0f || b->x > 400.0f) continue;          /* inside both builds */
            tried++;
            for (int k = 0; k < g_lvl2.count; k++) {
                const LevelBox *c = &g_lvl2.boxes[k];
                if (fabsf(c->x - b->x) < 0.01f && fabsf(c->z - b->z) < 0.01f && fabsf(c->y - b->y) < 0.01f &&
                    fabsf(c->w - b->w) < 0.01f && fabsf(c->d - b->d) < 0.01f) { match++; break; }
            }
        }
        CHECK(tried > 20 && match == tried, "recentred build moved the ground: %d of %d slabs match", match, tried);
        printf("   recentred: %d/%d ground slabs identical\n", match, tried);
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
    load_physics(&g_lvl);
    PlayerState P, *p = &P;
    {   /* every ramped street in the build: walk from the low intersection to the high one */
        int ramps = 0, climbed = 0;
        for (int i = -3; i <= 3; i++)
            for (int j = -3; j <= 3; j++)
                for (int axis = 0; axis < 2; axis++) {
                    int ni = axis ? i : i + 1, nj = axis ? j + 1 : j;
                    int la = bigo_city_level(&g_city, i, j), lb = bigo_city_level(&g_city, ni, nj);
                    if (la == lb) continue;
                    int li = la < lb ? i : ni, lj = la < lb ? j : nj, hi_i = la < lb ? ni : i, hi_j = la < lb ? nj : j;
                    ramps++;
                    float P0 = (float)g_city.pitch;
                    body_at(p, (float)li * P0, bigo_city_intersection_y(&g_city, li, lj) + 2.0f, (float)lj * P0);
                    walk_to(p, (float)hi_i * P0, (float)hi_j * P0, 2000);
                    float want = bigo_city_intersection_y(&g_city, hi_i, hi_j);
                    if (fabsf(p->y - want) < 0.6f) climbed++;
                    else if (ramps - climbed <= 3) printf("   ramp (%d,%d)->(%d,%d): ended at y %.2f, high side is %.2f (x %.1f z %.1f)\n",
                                                          li, lj, hi_i, hi_j, (double)p->y, (double)want, (double)p->x, (double)p->z);
                }
        CHECK(ramps > 0 && climbed == ramps, "%d of %d ramped streets climbed", climbed, ramps);
        printf("   %d/%d ramped streets walked up\n", climbed, ramps);
    }
    {   /* and down again, and across: a long walk along a row of intersections ends on the right terrace */
        int ok = 1;
        float P0 = (float)g_city.pitch;
        body_at(p, -3.0f * P0, bigo_city_intersection_y(&g_city, -3, 1) + 2.0f, 1.0f * P0);
        for (int i = -2; i <= 4; i++) {
            walk_to(p, (float)i * P0, 1.0f * P0, 2000);
            if (fabsf(p->y - bigo_city_intersection_y(&g_city, i, 1)) > 0.6f) ok = 0;
        }
        CHECK(ok, "the walk along row 1 left the street network (y %.2f at x %.1f)", (double)p->y, (double)p->x);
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
            if (fmodf(sy, (float)g_city.terrace) > 0.01f) ramps++;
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
                    if (routed && bigo_city_route(&g_city, p.x, p.z, hx, hz, &wx, &wz)) { tx = wx; tz = wz; }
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

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
