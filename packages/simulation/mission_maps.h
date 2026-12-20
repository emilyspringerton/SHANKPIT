/* mission_maps.h -- BIG_O's mission levels, built from PARENA (stdlib/shankpit/mission_maps.prn -> mission_maps.c).
 *
 * The first is SECTOR-2, Act I Mission 1's building ("Clean Up Your Math", BIG_O docs/a1m1.md): the off-books basement,
 * the maintenance hallway, the Sector-2 lab floor, Room 404's terminal behind its glass wall and the break room. The
 * table is boxes in PROTECT THE VIP's material language (vip_maps.h: same materials, same colours, so it is an ordinary
 * SHANKPIT level), plus what a mission needs on top: named points (the laundry chute, the terminal, where the
 * supervisor stands...), witness zones (which rooms are Sector-2, which are the hallway) and the lab techs' rounds.
 * The server and every client build the same level from the same id (PACKET_MISSION_STATE carries only the id).
 *
 * Pure: no physics.h, no state. */
#ifndef SHANKPIT_MISSION_MAPS_H
#define SHANKPIT_MISSION_MAPS_H

#include "vip_maps.h"   /* the material language: vip_maps_materials, vip_maps_colour, VIP_MAT_* */

/* the PARENA table (mission_maps.c, generated) */
int mis_map_count(void);
int mis_map_half_x(int m);
int mis_map_half_z(int m);
int mis_map_box_count(int m);
int mis_map_box(int m, int i, int f);
int mis_map_point_count(void);
int mis_map_point(int m, int k, int f);
int mis_map_zone_count(int m);
int mis_map_zone(int m, int k, int f);
int mis_map_spawn_count(int m);
int mis_map_spawn(int m, int i, int f);
int mis_map_tech_count(int m);
int mis_map_tech(int m, int k, int f);

/* named points (PARENA tools/mission_maps_gen.py PT_NAMES, same order): field 0 x, 1 z, 2 yaw or radius */
#define MIS_PT_LAUNDRY_CHUTE   0
#define MIS_PT_MOP             1
#define MIS_PT_ELEVATOR_TOP    2
#define MIS_PT_ELEVATOR_BOTTOM 3
#define MIS_PT_TERMINAL        4
#define MIS_PT_CENTRIFUGE      5
#define MIS_PT_SUP_DESK        6
#define MIS_PT_SUP_COUCH       7
#define MIS_PT_ARRIVE_TOP      8
#define MIS_PT_ARRIVE_BOTTOM   9
#define MIS_PT_SECTOR2_DOOR    10
#define MIS_PT_BRIEF_TERMINAL  11

static const char *const k_mis_map_names[] = { "SECTOR-2" };

static inline int mis_maps_clamp(int m) {
    int n = mis_map_count();
    if (n <= 0) return 0;
    return ((m % n) + n) % n;
}
static inline const char *mis_maps_name(int m) {
    m = mis_maps_clamp(m);
    return m < (int)(sizeof k_mis_map_names / sizeof k_mis_map_names[0]) ? k_mis_map_names[m] : "MISSION";
}
static inline float mis_pt_x(int m, int k) { return (float)mis_map_point(m, k, 0); }
static inline float mis_pt_z(int m, int k) { return (float)mis_map_point(m, k, 1); }
static inline float mis_pt_w(int m, int k) { return (float)mis_map_point(m, k, 2); }

/* the witness zone at (x, z): the first authored rectangle that holds it, ZONE_PUBLIC (0) outside them all */
static inline int mis_maps_zone_at(int m, float x, float z) {
    m = mis_maps_clamp(m);
    int n = mis_map_zone_count(m);
    for (int k = 0; k < n; k++) {
        if (x >= (float)mis_map_zone(m, k, 0) && x < (float)mis_map_zone(m, k, 2) &&
            z >= (float)mis_map_zone(m, k, 1) && z < (float)mis_map_zone(m, k, 3))
            return mis_map_zone(m, k, 4);
    }
    return 0;
}

/* Builds mission map m into *lvl. Returns the box count. */
static inline int mis_maps_build(CustomLevelData *lvl, int m) {
    if (!lvl) return 0;
    m = mis_maps_clamp(m);
    memset(lvl, 0, sizeof *lvl);
    snprintf(lvl->name, sizeof lvl->name, "MISSION %s", mis_maps_name(m));
    vip_maps_materials(lvl);
    int hx = mis_map_half_x(m), hz = mis_map_half_z(m);
    lvl->width = (float)(hx * 2);
    lvl->depth = (float)(hz * 2);
    lvl->height = 40.0f;
    lvl->ground_plane_enabled = 1;
    {
        int span = (hx > hz ? hx : hz) * 2 + 100;
        lvl->ground_plane_squares = (span + 49) / 50;
    }
    int n = mis_map_box_count(m);
    for (int i = 0; i < n && lvl->count < LEVEL_BOXES_MAX; i++) {
        LevelBox *b = &lvl->boxes[lvl->count];
        memset(b, 0, sizeof *b);
        float y0 = (float)mis_map_box(m, i, 2), h = (float)mis_map_box(m, i, 5);
        int mat = mis_map_box(m, i, 6);
        if (mat < 0 || mat >= VIP_MAT_COUNT) mat = VIP_MAT_CONCRETE;
        b->x = (float)mis_map_box(m, i, 0);
        b->z = (float)mis_map_box(m, i, 1);
        b->w = (float)mis_map_box(m, i, 3);
        b->d = (float)mis_map_box(m, i, 4);
        b->h = h;
        b->y = y0 + h * 0.5f;
        b->material_idx = mat;
        b->friction = lvl->materials[mat].friction;
        vip_maps_colour(mat, i, &b->r, &b->g, &b->b);
        lvl->count++;
    }
    int sc = mis_map_spawn_count(m);
    for (int i = 0; i < sc && lvl->spawner_count < LEVEL_BOXES_MAX_SPAWNERS; i++) {
        LevelSpawner *s = &lvl->spawners[lvl->spawner_count++];
        s->x = (float)mis_map_spawn(m, i, 0);
        s->z = (float)mis_map_spawn(m, i, 1);
        s->y = 0.0f;
        s->yaw = (float)mis_map_spawn(m, i, 2);
        s->team = LEVEL_BOXES_SPAWNER_TEAM_FFA;
        s->id = 0;
    }
    return lvl->count;
}

/* the material of the map box that holds (x, y, z) grown by `pad`, -1 for none: sight asks it (glass sees) */
static inline int mis_maps_material_at(int m, float x, float y, float z, float pad) {
    m = mis_maps_clamp(m);
    int n = mis_map_box_count(m);
    for (int i = 0; i < n; i++) {
        float cx = (float)mis_map_box(m, i, 0), cz = (float)mis_map_box(m, i, 1);
        float y0 = (float)mis_map_box(m, i, 2), w = (float)mis_map_box(m, i, 3);
        float d = (float)mis_map_box(m, i, 4), h = (float)mis_map_box(m, i, 5);
        if (x < cx - w * 0.5f - pad || x > cx + w * 0.5f + pad) continue;
        if (z < cz - d * 0.5f - pad || z > cz + d * 0.5f + pad) continue;
        if (y < y0 - pad || y > y0 + h + pad) continue;
        return mis_map_box(m, i, 6);
    }
    return -1;
}

#endif /* SHANKPIT_MISSION_MAPS_H */
