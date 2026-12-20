/* vip_nav.h -- how PROTECT THE VIP's bots find their way: a walk grid over the live collision boxes, and a distance
 * field per goal.
 *
 * Why a grid and not ai_nav.h's waypoints: the map changes under the bots' feet. A breach charge opens a wall, and a
 * route that did not exist a second ago is now the short one -- so the walkable set is rebuilt from physics.h's
 * map_geo (the level's boxes plus every fracture piece brick_world.h committed) whenever brick_world's commit serial
 * moves, and every bot's next distance field already goes through the hole. A bot follows its field downhill and
 * steers at the furthest cell along it that it can walk to in a straight line.
 *
 * Deterministic and bounded: fixed arrays, BFS in cell order, no clocks. Include after physics.h (map_geo, map_count,
 * PLAYER_HEIGHT). */
#ifndef SHANKPIT_VIP_NAV_H
#define SHANKPIT_VIP_NAV_H

#include <string.h>
#include <math.h>

#define VIP_NAV_CELL      4.0f     /* units: a door gap of 10 is two clear cells after the body's clearance */
#define VIP_NAV_CLEAR     1.4f     /* the body's half-width plus a little, so a bot does not scrape every jamb */
#define VIP_NAV_STEP      2.6f     /* a box lower than this is stepped over / jumped (a kerb, a fallen chunk) */
#define VIP_NAV_MAX_X     200
#define VIP_NAV_MAX_Z     130
#define VIP_NAV_CELLS     (VIP_NAV_MAX_X * VIP_NAV_MAX_Z)
#define VIP_NAV_FAR       0xFFFF

typedef struct {
    int nx, nz;
    float x0, z0;                       /* world position of cell (0,0)'s corner */
    unsigned char blocked[VIP_NAV_CELLS];
    unsigned int serial;                /* brick_world commit serial the grid was built at */
    int built;
} VipNavGrid;

typedef struct {
    unsigned short d[VIP_NAV_CELLS];    /* steps from the goal, VIP_NAV_FAR = unreachable */
    int goal_cell;
    int valid;
} VipNavField;

static inline int vip_nav_cell(const VipNavGrid *g, float x, float z) {
    int cx = (int)floorf((x - g->x0) / VIP_NAV_CELL), cz = (int)floorf((z - g->z0) / VIP_NAV_CELL);
    if (cx < 0) cx = 0;
    if (cz < 0) cz = 0;
    if (cx >= g->nx) cx = g->nx - 1;
    if (cz >= g->nz) cz = g->nz - 1;
    return cz * g->nx + cx;
}
static inline void vip_nav_center(const VipNavGrid *g, int c, float *x, float *z) {
    *x = g->x0 + ((float)(c % g->nx) + 0.5f) * VIP_NAV_CELL;
    *z = g->z0 + ((float)(c / g->nx) + 0.5f) * VIP_NAV_CELL;
}

/* (Re)builds the grid over [-hx, hx] x [-hz, hz] from the live boxes. */
static inline void vip_nav_build(VipNavGrid *g, float hx, float hz, unsigned int serial) {
    g->nx = (int)ceilf(hx * 2.0f / VIP_NAV_CELL);
    g->nz = (int)ceilf(hz * 2.0f / VIP_NAV_CELL);
    if (g->nx > VIP_NAV_MAX_X) g->nx = VIP_NAV_MAX_X;
    if (g->nz > VIP_NAV_MAX_Z) g->nz = VIP_NAV_MAX_Z;
    g->x0 = -hx;
    g->z0 = -hz;
    memset(g->blocked, 0, sizeof g->blocked);
    for (int i = 1; i < map_count; i++) {
        const Box *b = &map_geo[i];
        if (b->w <= 0.01f || b->d <= 0.01f || b->h <= 0.01f) continue;
        float top = b->y + b->h * 0.5f, bot = b->y - b->h * 0.5f;
        if (top < VIP_NAV_STEP || bot > PLAYER_HEIGHT) continue;      /* under foot, or overhead */
        float ax0 = b->x - b->w * 0.5f - VIP_NAV_CLEAR, ax1 = b->x + b->w * 0.5f + VIP_NAV_CLEAR;
        float az0 = b->z - b->d * 0.5f - VIP_NAV_CLEAR, az1 = b->z + b->d * 0.5f + VIP_NAV_CLEAR;
        int cx0 = (int)floorf((ax0 - g->x0) / VIP_NAV_CELL), cx1 = (int)floorf((ax1 - g->x0) / VIP_NAV_CELL);
        int cz0 = (int)floorf((az0 - g->z0) / VIP_NAV_CELL), cz1 = (int)floorf((az1 - g->z0) / VIP_NAV_CELL);
        if (cx0 < 0) cx0 = 0;
        if (cz0 < 0) cz0 = 0;
        if (cx1 >= g->nx) cx1 = g->nx - 1;
        if (cz1 >= g->nz) cz1 = g->nz - 1;
        for (int cz = cz0; cz <= cz1; cz++)
            for (int cx = cx0; cx <= cx1; cx++) {
                /* blocked only if the box covers the cell's centre (with clearance), not merely touches the cell */
                float px = g->x0 + ((float)cx + 0.5f) * VIP_NAV_CELL, pz = g->z0 + ((float)cz + 0.5f) * VIP_NAV_CELL;
                if (px >= ax0 && px <= ax1 && pz >= az0 && pz <= az1) g->blocked[cz * g->nx + cx] = 1;
            }
    }
    g->serial = serial;
    g->built = 1;
}

/* the nearest open cell to c (a goal inside a wall, a player pressed against one) */
static inline int vip_nav_open_near(const VipNavGrid *g, int c) {
    if (!g->blocked[c]) return c;
    int cx = c % g->nx, cz = c / g->nx;
    for (int r = 1; r < 8; r++)
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++) {
                if (dx > -r && dx < r && dz > -r && dz < r) continue;
                int x = cx + dx, z = cz + dz;
                if (x < 0 || z < 0 || x >= g->nx || z >= g->nz) continue;
                if (!g->blocked[z * g->nx + x]) return z * g->nx + x;
            }
    return c;
}

/* 8-way step without cutting a corner */
static inline int vip_nav_step_ok(const VipNavGrid *g, int x, int z, int dx, int dz) {
    int nx = x + dx, nz = z + dz;
    if (nx < 0 || nz < 0 || nx >= g->nx || nz >= g->nz) return 0;
    if (g->blocked[nz * g->nx + nx]) return 0;
    if (dx && dz && (g->blocked[z * g->nx + nx] || g->blocked[nz * g->nx + x])) return 0;
    return 1;
}

/* BFS from the goal: every cell's step count to it */
static inline void vip_nav_field(const VipNavGrid *g, VipNavField *f, float gx, float gz) {
    static int queue[VIP_NAV_CELLS];
    int n = g->nx * g->nz;
    for (int i = 0; i < n; i++) f->d[i] = VIP_NAV_FAR;
    int goal = vip_nav_open_near(g, vip_nav_cell(g, gx, gz));
    f->goal_cell = goal;
    f->valid = 1;
    int head = 0, tail = 0;
    f->d[goal] = 0;
    queue[tail++] = goal;
    while (head < tail) {
        int c = queue[head++];
        int x = c % g->nx, z = c / g->nx;
        unsigned short nd = (unsigned short)(f->d[c] + 1);
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                if (!dx && !dz) continue;
                if (!vip_nav_step_ok(g, x, z, dx, dz)) continue;
                int nc = (z + dz) * g->nx + (x + dx);
                if (f->d[nc] != VIP_NAV_FAR) continue;
                f->d[nc] = nd;
                queue[tail++] = nc;
            }
    }
}

/* steps from (x, z) to the field's goal, VIP_NAV_FAR if it cannot be reached */
static inline int vip_nav_dist(const VipNavGrid *g, const VipNavField *f, float x, float z) {
    if (!f->valid) return VIP_NAV_FAR;
    return f->d[vip_nav_open_near(g, vip_nav_cell(g, x, z))];
}

/* a straight walk from cell a to cell b crosses no blocked cell */
static inline int vip_nav_clear_line(const VipNavGrid *g, int a, int b) {
    float ax, az, bx, bz;
    vip_nav_center(g, a, &ax, &az);
    vip_nav_center(g, b, &bx, &bz);
    float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz);
    int steps = (int)(len / (VIP_NAV_CELL * 0.5f)) + 1;
    for (int s = 1; s <= steps; s++) {
        float t = (float)s / (float)steps;
        float px = ax + dx * t, pz = az + dz * t;
        /* the body is wide: check either side of the line too */
        float ox = -dz / (len > 0.01f ? len : 1.0f) * 1.2f, oz = dx / (len > 0.01f ? len : 1.0f) * 1.2f;
        if (g->blocked[vip_nav_cell(g, px, pz)] || g->blocked[vip_nav_cell(g, px + ox, pz + oz)] ||
            g->blocked[vip_nav_cell(g, px - ox, pz - oz)]) return 0;
    }
    return 1;
}

/* Where to walk next: follow the field downhill up to `look` cells and return the furthest one in a clear straight
   line. 0 = no way (unreachable or already there). */
static inline int vip_nav_next(const VipNavGrid *g, const VipNavField *f, float x, float z, int look, float *tx, float *tz) {
    if (!f->valid) return 0;
    int c = vip_nav_open_near(g, vip_nav_cell(g, x, z));
    if (f->d[c] == VIP_NAV_FAR || f->d[c] == 0) return 0;
    int path[24], n = 0, cur = c;
    if (look > 24) look = 24;
    while (n < look && f->d[cur] > 0) {
        int x0 = cur % g->nx, z0 = cur / g->nx, best = -1;
        unsigned short bd = f->d[cur];
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                if (!dx && !dz) continue;
                if (!vip_nav_step_ok(g, x0, z0, dx, dz)) continue;
                int nc = (z0 + dz) * g->nx + (x0 + dx);
                /* prefer straight steps on ties: diagonals zig-zag along a corridor otherwise */
                if (f->d[nc] < bd || (f->d[nc] == bd && best >= 0 && !(dx && dz) && f->d[nc] < f->d[cur])) {
                    bd = f->d[nc];
                    best = nc;
                }
            }
        if (best < 0) break;
        path[n++] = best;
        cur = best;
    }
    if (n == 0) return 0;
    int pick = path[0];
    for (int k = n - 1; k >= 1; k--)
        if (vip_nav_clear_line(g, c, path[k])) { pick = path[k]; break; }
    vip_nav_center(g, pick, tx, tz);
    return 1;
}

/* the point `steps` cells further down the field from (x, z): where someone walking this route will be. Stops early at
   the goal. */
static inline void vip_nav_walk(const VipNavGrid *g, const VipNavField *f, float x, float z, int steps, float *ox, float *oz) {
    *ox = x; *oz = z;
    if (!f->valid) return;
    int cur = vip_nav_open_near(g, vip_nav_cell(g, x, z));
    if (f->d[cur] == VIP_NAV_FAR) return;
    for (int s = 0; s < steps && f->d[cur] > 0; s++) {
        int x0 = cur % g->nx, z0 = cur / g->nx, best = -1;
        unsigned short bd = f->d[cur];
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                if (!dx && !dz) continue;
                if (!vip_nav_step_ok(g, x0, z0, dx, dz)) continue;
                int nc = (z0 + dz) * g->nx + (x0 + dx);
                if (f->d[nc] < bd) { bd = f->d[nc]; best = nc; }
            }
        if (best < 0) break;
        cur = best;
    }
    vip_nav_center(g, cur, ox, oz);
}

#endif /* SHANKPIT_VIP_NAV_H */
