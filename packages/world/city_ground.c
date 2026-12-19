#include "city_ground.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* PARENA: stdlib/shankpit/city_ground_rules.prn -> city_ground_rules.c (scripts/gen_city_ground_rules.sh) */
int city_ground_surface(int road_d, int bldg_d, int patch_pm);
int city_ground_height_cu(int struct_d, int hill_pm);

/* A box touches the ground when its bottom is at or below this and its top is above the plane. Upper storeys of a
 * loft are not footprints -- the ground floor under them already is. */
#define CG_TOUCH_BOTTOM 30.0f
#define CG_TOUCH_TOP    -2.0f
#define CG_FAR          1.0e9f

int city_ground_style_from_name(const char *name, int len) {
    if (!name || len <= 0) return CITY_GROUND_STYLE_NONE;
    if (len == 4 && !strncmp(name, "city", 4)) return CITY_GROUND_STYLE_CITY;
    return CITY_GROUND_STYLE_NONE;
}

const char *city_ground_style_name(int style) {
    return style == CITY_GROUND_STYLE_CITY ? "city" : "none";
}

int city_ground_box_is_road_slab(const CityGroundBox *b) {
    if (fabsf(b->rot_y) > 0.5f) return 0;
    float lng = b->w > b->d ? b->w : b->d, sht = b->w > b->d ? b->d : b->w;
    return lng >= 900.0f && sht >= 40.0f && lng >= 4.0f * sht && b->y + b->h * 0.5f <= 20.0f;
}

static int cg_touches_ground(const CityGroundBox *b) {
    return b->y - b->h * 0.5f <= CG_TOUCH_BOTTOM && b->y + b->h * 0.5f >= CG_TOUCH_TOP && b->w > 0.0f && b->d > 0.0f;
}

/* the rotated footprint's bounding half-extents */
static void cg_half_extents(const CityGroundBox *b, float *hx, float *hz) {
    float r = b->rot_y * 3.14159265f / 180.0f, c = fabsf(cosf(r)), s = fabsf(sinf(r));
    *hx = 0.5f * (c * b->w + s * b->d);
    *hz = 0.5f * (s * b->w + c * b->d);
}

/* ---- smooth value noise, deterministic, 0..1 ---- */
static float cg_hash(int x, int z, int seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u + (uint32_t)seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xffffffu) / 16777215.0f;
}
static float cg_value_noise(float x, float z, float wavelength, int seed) {
    float fx = x / wavelength, fz = z / wavelength;
    int ix = (int)floorf(fx), iz = (int)floorf(fz);
    float tx = fx - (float)ix, tz = fz - (float)iz;
    tx = tx * tx * (3.0f - 2.0f * tx);
    tz = tz * tz * (3.0f - 2.0f * tz);
    float a = cg_hash(ix, iz, seed), b = cg_hash(ix + 1, iz, seed);
    float c = cg_hash(ix, iz + 1, seed), d = cg_hash(ix + 1, iz + 1, seed);
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * tz;
}
static int cg_pm(float v) {
    int p = (int)(v * 1000.0f);
    return p < 0 ? 0 : (p > 999 ? 999 : p);
}
/* patches: lots and worn yards, a few hundred units across */
static int cg_patch_pm(float x, float z) {
    float n = 0.65f * cg_value_noise(x, z, 260.0f, 11) + 0.35f * cg_value_noise(x, z, 90.0f, 23);
    /* two blended octaves bunch up around 0.5: stretch back out so the rules' thresholds mean what they say */
    n = (n - 0.5f) * 1.7f + 0.5f;
    return cg_pm(n);
}
/* hills: broad and slow */
static int cg_hill_pm(float x, float z) {
    float n = 0.7f * cg_value_noise(x, z, 2200.0f, 37) + 0.3f * cg_value_noise(x, z, 900.0f, 41);
    n = (n - 0.5f) * 1.6f + 0.5f;
    return cg_pm(n);
}

/* Two-pass 3-4 chamfer distance transform in place: d holds 0 on seed cells and a large value elsewhere; afterwards
 * d/3 is (close to) the distance in cells to the nearest seed. */
static void cg_chamfer(int *d, int w, int h) {
    for (int z = 0; z < h; z++)
        for (int x = 0; x < w; x++) {
            int *c = &d[z * w + x];
            if (x > 0 && d[z * w + x - 1] + 3 < *c) *c = d[z * w + x - 1] + 3;
            if (z > 0) {
                if (d[(z - 1) * w + x] + 3 < *c) *c = d[(z - 1) * w + x] + 3;
                if (x > 0 && d[(z - 1) * w + x - 1] + 4 < *c) *c = d[(z - 1) * w + x - 1] + 4;
                if (x + 1 < w && d[(z - 1) * w + x + 1] + 4 < *c) *c = d[(z - 1) * w + x + 1] + 4;
            }
        }
    for (int z = h - 1; z >= 0; z--)
        for (int x = w - 1; x >= 0; x--) {
            int *c = &d[z * w + x];
            if (x + 1 < w && d[z * w + x + 1] + 3 < *c) *c = d[z * w + x + 1] + 3;
            if (z + 1 < h) {
                if (d[(z + 1) * w + x] + 3 < *c) *c = d[(z + 1) * w + x] + 3;
                if (x + 1 < w && d[(z + 1) * w + x + 1] + 4 < *c) *c = d[(z + 1) * w + x + 1] + 4;
                if (x > 0 && d[(z + 1) * w + x - 1] + 4 < *c) *c = d[(z + 1) * w + x - 1] + 4;
            }
        }
}

/* marks every surface cell whose centre lies inside the box footprint */
static void cg_stamp(int *d, int w, int h, float ox, float oz, const CityGroundBox *b) {
    float hx, hz;
    cg_half_extents(b, &hx, &hz);
    const float S = CITY_GROUND_SURFACE_CELL;
    int x0 = (int)ceilf((b->x - hx - ox) / S - 0.5f), x1 = (int)floorf((b->x + hx - ox) / S - 0.5f);
    int z0 = (int)ceilf((b->z - hz - oz) / S - 0.5f), z1 = (int)floorf((b->z + hz - oz) / S - 0.5f);
    /* a footprint thinner than a cell still marks the cell it stands in */
    if (x1 < x0) x0 = x1 = (int)floorf((b->x - ox) / S);
    if (z1 < z0) z0 = z1 = (int)floorf((b->z - oz) / S);
    if (x0 < 0) x0 = 0;
    if (z0 < 0) z0 = 0;
    if (x1 >= w) x1 = w - 1;
    if (z1 >= h) z1 = h - 1;
    for (int z = z0; z <= z1; z++)
        for (int x = x0; x <= x1; x++) d[z * w + x] = 0;
}

void city_ground_free(CityGround *g) {
    if (!g) return;
    terrain_free(&g->hf);
    free(g->surface);
    memset(g, 0, sizeof *g);
}

int city_ground_build(CityGround *g, const CityGroundBox *boxes, int n, float plane_half) {
    if (!g) return 0;
    city_ground_free(g);
    if (!boxes || n <= 0) return 0;

    /* 1. extent: every ground-touching box, plus the margin, clipped to the plane */
    float minx = CG_FAR, maxx = -CG_FAR, minz = CG_FAR, maxz = -CG_FAR;
    for (int i = 0; i < n; i++) {
        const CityGroundBox *b = &boxes[i];
        if (!cg_touches_ground(b)) continue;
        float hx, hz;
        cg_half_extents(b, &hx, &hz);
        if (b->x - hx < minx) minx = b->x - hx;
        if (b->x + hx > maxx) maxx = b->x + hx;
        if (b->z - hz < minz) minz = b->z - hz;
        if (b->z + hz > maxz) maxz = b->z + hz;
        g->boxes_used++;
    }
    if (!g->boxes_used) return 0;
    minx -= CITY_GROUND_MARGIN; maxx += CITY_GROUND_MARGIN;
    minz -= CITY_GROUND_MARGIN; maxz += CITY_GROUND_MARGIN;
    if (plane_half > 0.0f) {
        if (minx < -plane_half) minx = -plane_half;
        if (maxx > plane_half) maxx = plane_half;
        if (minz < -plane_half) minz = -plane_half;
        if (maxz > plane_half) maxz = plane_half;
    }
    if (maxx - minx < CITY_GROUND_HEIGHT_CELL * 2.0f || maxz - minz < CITY_GROUND_HEIGHT_CELL * 2.0f) {
        g->boxes_used = 0;
        return 0;
    }
    /* snap the origin to the height grid so cells line up with the level's own 50-unit squares */
    const float H = CITY_GROUND_HEIGHT_CELL, S = CITY_GROUND_SURFACE_CELL;
    minx = floorf(minx / H) * H;
    minz = floorf(minz / H) * H;
    int hw = (int)ceilf((maxx - minx) / H), hh = (int)ceilf((maxz - minz) / H);   /* height cells */
    if (hw * 2 > CITY_GROUND_MAX_DIM) hw = CITY_GROUND_MAX_DIM / 2;
    if (hh * 2 > CITY_GROUND_MAX_DIM) hh = CITY_GROUND_MAX_DIM / 2;
    int sw = hw * 2, sh = hh * 2;

    /* 2. distance fields on the surface grid: to road slabs, to everything else that stands on the ground */
    size_t cells = (size_t)sw * (size_t)sh;
    int *road = malloc(cells * sizeof(int)), *bldg = malloc(cells * sizeof(int));
    g->surface = malloc(cells);
    if (!road || !bldg || !g->surface) { free(road); free(bldg); city_ground_free(g); return 0; }
    for (size_t i = 0; i < cells; i++) road[i] = bldg[i] = 1 << 28;
    for (int i = 0; i < n; i++) {
        const CityGroundBox *b = &boxes[i];
        if (!cg_touches_ground(b)) continue;
        int is_road = b->road < 0 ? city_ground_box_is_road_slab(b) : b->road;
        if (is_road) g->roads_used++;
        cg_stamp(is_road ? road : bldg, sw, sh, minx, minz, b);
    }
    cg_chamfer(road, sw, sh);
    cg_chamfer(bldg, sw, sh);

    /* 3. surface per cell: PARENA decides */
    g->sw = sw; g->sh = sh; g->s_origin_x = minx; g->s_origin_z = minz;
    for (int z = 0; z < sh; z++)
        for (int x = 0; x < sw; x++) {
            size_t i = (size_t)z * sw + x;
            float wx = minx + (x + 0.5f) * S, wz = minz + (z + 0.5f) * S;
            int rd = (int)(road[i] * S / 3.0f), bd = (int)(bldg[i] * S / 3.0f);
            int s = city_ground_surface(rd, bd, cg_patch_pm(wx, wz));
            if (s < 0 || s >= CITY_GROUND_SURFACES) s = CITY_GROUND_GRASS;
            g->surface[i] = (unsigned char)s;
            g->counts[s]++;
        }

    /* 4. heights at the height-grid corners: flat by structures and by the border, hills in the open */
    if (!terrain_init(&g->hf, hw + 1, hh + 1, H, minx, minz)) { free(road); free(bldg); city_ground_free(g); return 0; }
    for (int gz = 0; gz <= hh; gz++)
        for (int gx = 0; gx <= hw; gx++) {
            /* the nearest structure to this corner: the min over the (up to) four surface cells around it */
            int best = 1 << 28;
            for (int dz = -1; dz <= 0; dz++)
                for (int dx = -1; dx <= 0; dx++) {
                    int sx = gx * 2 + dx, sz = gz * 2 + dz;
                    if (sx < 0 || sz < 0 || sx >= sw || sz >= sh) continue;
                    size_t i = (size_t)sz * sw + sx;
                    int v = road[i] < bldg[i] ? road[i] : bldg[i];
                    if (v < best) best = v;
                }
            float sd = best * S / 3.0f;
            float edge = fminf(fminf((float)gx, (float)(hw - gx)), fminf((float)gz, (float)(hh - gz))) * H;
            if (edge < sd) sd = edge;
            float wx = minx + gx * H, wz = minz + gz * H;
            float hgt = (float)city_ground_height_cu((int)sd, cg_hill_pm(wx, wz)) / 100.0f;
            g->hf.heights[gz * (hw + 1) + gx] = hgt;
            if (hgt > g->max_height) g->max_height = hgt;
        }
    free(road);
    free(bldg);
    g->ready = 1;
    return 1;
}

int city_ground_surface_at(const CityGround *g, float x, float z) {
    if (!g || !g->ready) return CITY_GROUND_GRASS;
    int cx = (int)floorf((x - g->s_origin_x) / CITY_GROUND_SURFACE_CELL);
    int cz = (int)floorf((z - g->s_origin_z) / CITY_GROUND_SURFACE_CELL);
    if (cx < 0 || cz < 0 || cx >= g->sw || cz >= g->sh) return CITY_GROUND_GRASS;
    return g->surface[(size_t)cz * g->sw + cx];
}
