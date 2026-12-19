/* city_ground_test.c -- `make test-city-ground`: real ground between nextown's buildings (city_ground.h).
 *
 *   the level field: "terrain": "city" parses, survives level_boxes_write_json (the ZOMBIES autosave path), and a
 *     level without it is untouched;
 *   the ground: built from nextown's own boxes, it is exactly y = 0 at and around every structure (so nothing that
 *     stood on the old plane moves) and at its own border (no step onto the plane beyond), has low hills only out
 *     in the open, and puts asphalt under the main road, pavement beside the lofts, grass and dirt in the gaps;
 *   physics: the player stands on the hills, the terrain survives a trip to another scene and back, and a level
 *     without terrain is still the flat plane.
 * Usage: city_ground_test [level.json]   (default var/zombie/nextown_zombies.json) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "physics.h"
#include "net_sim.h"
#include "kit.h"
#include "local_game.h"
#include "level_boxes.h"
#include "city_ground_level.h"

int g_story_cutscene_done = 0;
int g_story_outro_requested = 0;
int g_shankpit_is_server = 0;

static int checks = 0, fails = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } \
                           else { printf("PASS: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void load_physics(const CustomLevelData *lvl) {
    static float x[LEVEL_BOXES_MAX], y[LEVEL_BOXES_MAX], z[LEVEL_BOXES_MAX], w[LEVEL_BOXES_MAX], h[LEVEL_BOXES_MAX],
        d[LEVEL_BOXES_MAX], r[LEVEL_BOXES_MAX], g[LEVEL_BOXES_MAX], b[LEVEL_BOXES_MAX];
    static int mi[LEVEL_BOXES_MAX];
    for (int i = 0; i < lvl->count; i++) {
        x[i] = lvl->boxes[i].x; y[i] = lvl->boxes[i].y; z[i] = lvl->boxes[i].z;
        w[i] = lvl->boxes[i].w; h[i] = lvl->boxes[i].h; d[i] = lvl->boxes[i].d;
        r[i] = lvl->boxes[i].r; g[i] = lvl->boxes[i].g; b[i] = lvl->boxes[i].b;
        mi[i] = lvl->boxes[i].material_idx;
    }
    phys_set_custom_level(x, y, z, w, h, d, r, g, b, mi, lvl->count, lvl->ground_plane_enabled, lvl->ground_plane_squares);
}

static float height_at(const CityGround *g, float x, float z) { return terrain_sample_height(&g->hf, x, z); }

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "var/zombie/nextown_zombies.json";
    static CustomLevelData lvl;
    if (!level_boxes_load_from_file(path, &lvl)) { printf("FAIL: cannot load %s\n", path); return 1; }

    /* ---- the level field ---- */
    CHECK(lvl.terrain_style == CITY_GROUND_STYLE_CITY, "%s asks for city terrain (\"terrain\": \"city\")", path);
    {
        static CustomLevelData copy, back;
        copy = lvl;
        char tmp[] = "/tmp/city_ground_test_XXXXXX";
        int fd = mkstemp(tmp);
        FILE *f = fd >= 0 ? fdopen(fd, "w") : NULL;
        if (f) { level_boxes_write_json(f, &copy); fclose(f); }
        int ok = f && level_boxes_load_from_file(tmp, &back);
        CHECK(ok && back.terrain_style == CITY_GROUND_STYLE_CITY && back.count == lvl.count,
              "the autosave writer keeps it (write_json -> reload: terrain %d, %d boxes)", ok ? back.terrain_style : -1,
              ok ? back.count : -1);
        copy.terrain_style = 0;
        f = fopen(tmp, "w");
        if (f) { level_boxes_write_json(f, &copy); fclose(f); }
        ok = f && level_boxes_load_from_file(tmp, &back);
        CHECK(ok && back.terrain_style == 0, "a level without it stays without it");
        remove(tmp);
    }

    /* ---- the ground ---- */
    static CityGround g;
    clock_t t0 = clock();
    load_physics(&lvl);
    int built = city_ground_level_apply(&g, &lvl);
    double ms = (double)(clock() - t0) * 1000.0 / CLOCKS_PER_SEC;
    CHECK(built && g.ready, "built from %d ground-touching boxes (%d road slabs) in %.0f ms", g.boxes_used,
          g.roads_used, ms);
    if (!built) { printf("%d/%d checks passed\n", checks - fails, checks); return 1; }
    printf("  surface %dx%d cells of %.0f from (%.0f,%.0f); heights %dx%d of %.0f; max hill %.1f\n", g.sw, g.sh,
           CITY_GROUND_SURFACE_CELL, g.s_origin_x, g.s_origin_z, g.hf.width, g.hf.height, g.hf.cell_size, g.max_height);
    long total = (long)g.sw * g.sh;
    const char *names[CITY_GROUND_SURFACES] = {"grass", "pavement", "asphalt", "dirt", "gravel"};
    for (int s = 0; s < CITY_GROUND_SURFACES; s++)
        printf("    %-8s %7d cells (%4.1f%%)\n", names[s], g.counts[s], 100.0 * g.counts[s] / (double)total);
    CHECK(g.counts[CITY_GROUND_GRASS] > 0 && g.counts[CITY_GROUND_PAVEMENT] > 0 && g.counts[CITY_GROUND_ASPHALT] > 0 &&
          g.counts[CITY_GROUND_DIRT] > 0 && g.counts[CITY_GROUND_GRAVEL] > 0, "every surface appears");
    CHECK(g.counts[CITY_GROUND_GRASS] > g.counts[CITY_GROUND_DIRT] && g.counts[CITY_GROUND_DIRT] > g.counts[CITY_GROUND_GRAVEL],
          "mostly grass, then dirt, then gravel");

    /* flat at and around every structure: footprint corners pushed out 400 (inside the rules' 500 flat radius) */
    int touching = 0, bumps = 0;
    float worst = 0.0f;
    for (int i = 0; i < lvl.count; i++) {
        const LevelBox *b = &lvl.boxes[i];
        if (b->y - b->h * 0.5f > 30.0f || b->y + b->h * 0.5f < -2.0f) continue;
        touching++;
        const float pad[3] = {0.0f, 200.0f, 400.0f};
        for (int p = 0; p < 3; p++)
            for (int sx = -1; sx <= 1; sx++)
                for (int sz = -1; sz <= 1; sz++) {
                    float hx = b->w * 0.5f, hz = b->d * 0.5f;
                    if (b->rot_y != 0.0f) { float m = hx > hz ? hx : hz; hx = hz = m; }
                    float pd = (sx && sz) ? pad[p] * 0.7071f : pad[p];   /* a diagonal probe is pad from the corner, not pad*sqrt2 */
                    float x = b->x + sx * (hx + pd), z = b->z + sz * (hz + pd);
                    if (!terrain_contains_world(&g.hf, x, z)) continue;
                    float hh = height_at(&g, x, z);
                    if (fabsf(hh) > 0.001f) { if (getenv("CG_DEBUG")) printf("  bump %.2f at %.0f,%.0f box %d (%.0f,%.1f,%.0f %.0fx%.1fx%.0f rot %.0f)\n", hh, x, z, i, b->x, b->y, b->z, b->w, b->h, b->d, b->rot_y); bumps++; if (fabsf(hh) > worst) worst = fabsf(hh); }
                }
    }
    CHECK(bumps == 0, "flat (y = 0) at and within 400 of all %d ground-touching boxes (%d bumps, worst %.2f)", touching,
          bumps, worst);
    {
        int edge_bumps = 0;
        for (int gx = 0; gx < g.hf.width; gx++) {
            if (fabsf(terrain_get_height(&g.hf, gx, 0)) > 0.001f) edge_bumps++;
            if (fabsf(terrain_get_height(&g.hf, gx, g.hf.height - 1)) > 0.001f) edge_bumps++;
        }
        for (int gz = 0; gz < g.hf.height; gz++) {
            if (fabsf(terrain_get_height(&g.hf, 0, gz)) > 0.001f) edge_bumps++;
            if (fabsf(terrain_get_height(&g.hf, g.hf.width - 1, gz)) > 0.001f) edge_bumps++;
        }
        CHECK(edge_bumps == 0, "flat along its whole border, so it meets the plane beyond with no step");
    }
    {
        int hilly = 0, steep = 0;
        for (int gz = 0; gz + 1 < g.hf.height; gz++)
            for (int gx = 0; gx + 1 < g.hf.width; gx++) {
                float h0 = terrain_get_height(&g.hf, gx, gz);
                if (h0 > 1.0f) hilly++;
                float sx = fabsf(terrain_get_height(&g.hf, gx + 1, gz) - h0) / g.hf.cell_size;
                float sz = fabsf(terrain_get_height(&g.hf, gx, gz + 1) - h0) / g.hf.cell_size;
                if (sx > 0.15f || sz > 0.15f) steep++;
            }
        long corners = (long)g.hf.width * g.hf.height;
        CHECK(g.max_height > 5.0f && g.max_height <= 30.0f && hilly > 0 && hilly < corners / 2,
              "mostly flat: hills up to %.1f on %.1f%% of the ground, out in the open", g.max_height,
              100.0 * hilly / (double)corners);
        CHECK(steep == 0, "the hills are gentle (no slope over 0.15 between neighbouring corners; %d)", steep);
    }
    /* surfaces where they belong */
    CHECK(city_ground_surface_at(&g, -250.0f, -3000.0f) == CITY_GROUND_ASPHALT,
          "asphalt under the main north-south road (x -250)");
    {   /* step 30 out of every building's four walls: pavement (or the road beside it), never grass */
        int buildings = 0, ok = 0;
        for (int i = 0; i < lvl.count; i++) {
            const LevelBox *b = &lvl.boxes[i];
            if (b->y - b->h * 0.5f > 30.0f || b->y + b->h * 0.5f < -2.0f || b->h < 50.0f || b->w < 100.0f ||
                b->d < 100.0f || b->rot_y != 0.0f)
                continue;
            buildings++;
            float px[4] = {b->x + b->w * 0.5f + 30.0f, b->x - b->w * 0.5f - 30.0f, b->x, b->x};
            float pz[4] = {b->z, b->z, b->z + b->d * 0.5f + 30.0f, b->z - b->d * 0.5f - 30.0f};
            int good = 1;
            for (int k = 0; k < 4; k++) {
                int s = city_ground_surface_at(&g, px[k], pz[k]);
                if (s != CITY_GROUND_PAVEMENT && s != CITY_GROUND_ASPHALT) { good = 0; if (getenv("CG_DEBUG")) printf("  no sidewalk (%d) at %.0f,%.0f box %d (%.0f,%.0f,%.0f %.0fx%.0fx%.0f)\n", s, px[k], pz[k], i, b->x, b->y, b->z, b->w, b->h, b->d); }
            }
            ok += good;
        }
        CHECK(buildings > 10 && ok == buildings, "a sidewalk all round every building (%d of %d)", ok, buildings);
    }
    {   /* deterministic */
        static CityGround g2;
        static CityGroundBox bx[LEVEL_BOXES_MAX];
        (void)bx;
        city_ground_level_apply(&g2, &lvl);
        int same = g2.ready && g2.sw == g.sw && g2.sh == g.sh &&
                   !memcmp(g2.surface, g.surface, (size_t)g.sw * g.sh) &&
                   !memcmp(g2.hf.heights, g.hf.heights, sizeof(float) * (size_t)g.hf.width * g.hf.height);
        CHECK(same, "deterministic: the same boxes build the same ground");
        city_ground_free(&g2);
    }

    /* ---- physics ---- */
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    CHECK(scene_active_terrain() != NULL, "the custom level's scene terrain is active");
    {   /* find the highest corner and drop a player on it */
        int bx = 0, bz = 0;
        float best = 0.0f;
        for (int gz = 0; gz < g.hf.height; gz++)
            for (int gx = 0; gx < g.hf.width; gx++)
                if (terrain_get_height(&g.hf, gx, gz) > best) { best = terrain_get_height(&g.hf, gx, gz); bx = gx; bz = gz; }
        float hx = g.hf.origin_x + bx * g.hf.cell_size, hz = g.hf.origin_z + bz * g.hf.cell_size;
        float plane_half = lvl.ground_plane_squares * CUSTOM_LEVEL_GRID_CELL_SIZE * 0.5f;
        CHECK(fabsf(hx) < plane_half && fabsf(hz) < plane_half, "the top of the hill (%.0f,%.0f) is on the ground plane",
              hx, hz);
        PlayerState p;
        memset(&p, 0, sizeof p);
        p.active = 1; p.x = hx; p.z = hz; p.y = best + 5.0f; p.vy = -1.0f;
        for (int t = 0; t < 120; t++) { p.vy -= 0.05f; p.y += p.vy; resolve_collision(&p); }
        CHECK(fabsf(p.y - best) < 0.6f && p.on_ground, "a player dropped on the %.1f hilltop stands on it (y %.2f)", best,
              p.y);

        phys_set_scene(SCENE_STADIUM);
        phys_set_scene(SCENE_CUSTOM_LEVEL);
        CHECK(scene_active_terrain() && fabsf(terrain_sample_height(scene_active_terrain(), hx, hz) - best) < 0.001f,
              "the hills are still there after a trip to another scene and back");
    }
    {
        static CustomLevelData flat;
        flat = lvl;
        flat.terrain_style = 0;
        static CityGround g3;
        int b3 = city_ground_level_apply(&g3, &flat);
        phys_set_scene(SCENE_CUSTOM_LEVEL);
        CHECK(!b3 && scene_active_terrain() == NULL, "a level without terrain is the flat plane, as before");
        city_ground_free(&g3);
    }

    city_ground_free(&g);
    printf("%d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
