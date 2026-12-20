/* vip_maps.h -- PROTECT THE VIP's maps, built from PARENA (stdlib/shankpit/vip_maps.prn -> vip_maps.c).
 *
 * Founder real-time, 2026-12-20: "build out special levels in the shankpit engine using the destructable terrain
 * thoughtfully". A map is a PARENA table of boxes (centre, base, extents, material), spawns, extraction zones and the
 * breach points the bots use; this file turns it into a CustomLevelData -- the engine's own level format -- so the
 * maps are ordinary SHANKPIT levels: the same collision, render, materials, sight and destructible brick every level
 * gets (brick_world.h makes the brick, concrete, wood and glass breakable; metal stays). The server and every client
 * build the same level from the same map id (PACKET_VIP_STATE carries only the id), the way a procedural zone does.
 *
 * Pure: no physics.h, no state. vip_maps_build fills a level; the rest are lookups over the same table. */
#ifndef SHANKPIT_VIP_MAPS_H
#define SHANKPIT_VIP_MAPS_H

#include <string.h>
#include <stdio.h>
#include "../world/level_boxes.h"

/* the PARENA table (vip_maps.c, generated) */
int vip_map_count(void);
int vip_map_half_x(int m);
int vip_map_half_z(int m);
int vip_map_box_count(int m);
int vip_map_box(int m, int i, int f);
int vip_map_spawn_count(int side);
int vip_map_spawn(int m, int side, int i, int f);
int vip_map_extract_count(int m);
int vip_map_extract(int m, int k, int f);
int vip_map_breach_count(int m);
int vip_map_breach(int m, int k, int f);

#define VIP_MAT_METAL    0
#define VIP_MAT_CONCRETE 1
#define VIP_MAT_BRICK    2
#define VIP_MAT_WOOD     3
#define VIP_MAT_GLASS    4
#define VIP_MAT_COUNT    5

static const char *const k_vip_map_names[] = { "EMBASSY", "RAILYARD" };

static inline int vip_maps_count(void) { return vip_map_count(); }
static inline int vip_maps_clamp(int m) {
    int n = vip_map_count();
    if (n <= 0) return 0;
    return ((m % n) + n) % n;
}
static inline const char *vip_maps_name(int m) {
    m = vip_maps_clamp(m);
    return m < (int)(sizeof k_vip_map_names / sizeof k_vip_map_names[0]) ? k_vip_map_names[m] : "VIP MAP";
}

/* The material language (see PARENA tools/vip_maps_gen.py): its look and its mass. Names are the ones brick_world.h
   reads to decide what breaks (brick, concrete, wood, glass) -- "metal" is deliberately not one of them. */
static inline void vip_maps_materials(CustomLevelData *lvl) {
    static const char *const names[VIP_MAT_COUNT] = { "metal", "concrete", "brick", "wood", "glass" };
    static const float spec[VIP_MAT_COUNT] = { 0.55f, 0.10f, 0.06f, 0.04f, 0.80f };
    static const float shin[VIP_MAT_COUNT] = { 90.0f, 18.0f, 8.0f, 6.0f, 120.0f };
    static const float fric[VIP_MAT_COUNT] = { 0.26f, 0.34f, 0.30f, 0.32f, 0.22f };
    static const float dens[VIP_MAT_COUNT] = { 3.1f, 2.4f, 1.9f, 0.6f, 2.5f };
    lvl->material_count = VIP_MAT_COUNT;
    for (int i = 0; i < VIP_MAT_COUNT; i++) {
        LevelBoxMaterial *mt = &lvl->materials[i];
        memset(mt, 0, sizeof *mt);
        snprintf(mt->name, sizeof mt->name, "%s", names[i]);
        snprintf(mt->shader_name, sizeof mt->shader_name, "standard");
        mt->specular = spec[i];
        mt->shininess = shin[i];
        mt->friction = fric[i];
        mt->density = dens[i];
    }
}

/* each material's colour, with a small per-box shade so a long run of identical walls still reads as separate pieces */
static inline void vip_maps_colour(int mat, int i, float *r, float *g, float *b) {
    float j = (float)((i * 37) % 9 - 4) * 0.012f;
    switch (mat) {
    case VIP_MAT_METAL:    *r = 0.34f; *g = 0.39f; *b = 0.45f; break;
    case VIP_MAT_CONCRETE: *r = 0.66f; *g = 0.66f; *b = 0.68f; break;
    case VIP_MAT_BRICK:    *r = 0.66f; *g = 0.32f; *b = 0.24f; break;
    case VIP_MAT_WOOD:     *r = 0.60f; *g = 0.44f; *b = 0.24f; break;
    default:               *r = 0.55f; *g = 0.82f; *b = 0.90f; break;
    }
    *r += j; *g += j; *b += j;
}

/* Builds map m into *lvl. Returns the box count. */
static inline int vip_maps_build(CustomLevelData *lvl, int m) {
    if (!lvl) return 0;
    m = vip_maps_clamp(m);
    memset(lvl, 0, sizeof *lvl);
    snprintf(lvl->name, sizeof lvl->name, "VIP %s", vip_maps_name(m));
    vip_maps_materials(lvl);
    int hx = vip_map_half_x(m), hz = vip_map_half_z(m);
    lvl->width = (float)(hx * 2);
    lvl->depth = (float)(hz * 2);
    lvl->height = 40.0f;
    lvl->ground_plane_enabled = 1;
    /* the floor reaches past the boundary wall on every side (CUSTOM_LEVEL_GRID_CELL_SIZE 50) */
    {
        int span = (hx > hz ? hx : hz) * 2 + 100;
        lvl->ground_plane_squares = (span + 49) / 50;
    }
    int n = vip_map_box_count(m);
    for (int i = 0; i < n && lvl->count < LEVEL_BOXES_MAX; i++) {
        LevelBox *b = &lvl->boxes[lvl->count];
        memset(b, 0, sizeof *b);
        float y0 = (float)vip_map_box(m, i, 2), h = (float)vip_map_box(m, i, 5);
        int mat = vip_map_box(m, i, 6);
        if (mat < 0 || mat >= VIP_MAT_COUNT) mat = VIP_MAT_CONCRETE;
        b->x = (float)vip_map_box(m, i, 0);
        b->z = (float)vip_map_box(m, i, 1);
        b->w = (float)vip_map_box(m, i, 3);
        b->d = (float)vip_map_box(m, i, 4);
        b->h = h;
        b->y = y0 + h * 0.5f;
        b->material_idx = mat;
        b->friction = lvl->materials[mat].friction;
        vip_maps_colour(mat, i, &b->r, &b->g, &b->b);
        lvl->count++;
    }
    /* the spawns as level spawners too (FFA): anything that reads a level's spawners (an editor, a respawn) finds
       sensible places; the director places players itself at each round */
    for (int side = 0; side < 2; side++) {
        int c = vip_map_spawn_count(side);
        for (int i = 0; i < c && lvl->spawner_count < LEVEL_BOXES_MAX_SPAWNERS; i++) {
            LevelSpawner *s = &lvl->spawners[lvl->spawner_count++];
            s->x = (float)vip_map_spawn(m, side, i, 0);
            s->z = (float)vip_map_spawn(m, side, i, 1);
            s->y = 0.0f;
            s->yaw = (float)vip_map_spawn(m, side, i, 2);
            s->team = LEVEL_BOXES_SPAWNER_TEAM_FFA;
            s->id = 0;
        }
    }
    return lvl->count;
}

/* the material of the map box that contains (x, y, z) (grown by `pad`), or -1 for none. The breach charge asks this:
   the box as authored, so a wall already half carved away is still the brick it was. */
static inline int vip_maps_material_at(int m, float x, float y, float z, float pad) {
    m = vip_maps_clamp(m);
    int n = vip_map_box_count(m), best = -1;
    for (int i = 0; i < n; i++) {
        float cx = (float)vip_map_box(m, i, 0), cz = (float)vip_map_box(m, i, 1);
        float y0 = (float)vip_map_box(m, i, 2), w = (float)vip_map_box(m, i, 3);
        float d = (float)vip_map_box(m, i, 4), h = (float)vip_map_box(m, i, 5);
        if (x < cx - w * 0.5f - pad || x > cx + w * 0.5f + pad) continue;
        if (z < cz - d * 0.5f - pad || z > cz + d * 0.5f + pad) continue;
        if (y < y0 - pad || y > y0 + h + pad) continue;
        int mat = vip_map_box(m, i, 6);
        if (mat == VIP_MAT_METAL) return VIP_MAT_METAL;   /* metal anywhere in reach wins: it never breaks */
        best = mat;
    }
    return best;
}

#endif /* SHANKPIT_VIP_MAPS_H */
