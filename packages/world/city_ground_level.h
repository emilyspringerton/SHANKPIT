#ifndef SHANKPIT_CITY_GROUND_LEVEL_H
#define SHANKPIT_CITY_GROUND_LEVEL_H

/* city_ground_level.h -- the one place a loaded level becomes city ground (city_ground.h) and physics learns its
 * heights. Shared by the lobby, the server and the tests so all three stand on the same ground. Include after
 * physics.h and level_boxes.h. */

#include <string.h>
#include "city_ground.h"

/* Builds g from lvl when the level asks for it ("terrain": "city"), hands the heights to physics, and returns 1.
 * Any other level frees g, clears the physics terrain (the flat plane, as before) and returns 0. */
static inline int city_ground_level_apply(CityGround *g, const CustomLevelData *lvl) {
    city_ground_free(g);
    if (lvl && lvl->ground) {         /* it brought its own */
        phys_set_custom_level_terrain(lvl->ground, lvl->ground_w, lvl->ground_h, lvl->ground_cell, lvl->ground_x, lvl->ground_z);
        return 0;
    }
    if (!lvl || lvl->terrain_style != CITY_GROUND_STYLE_CITY) {
        phys_set_custom_level_terrain(NULL, 0, 0, 0.0f, 0.0f, 0.0f);
        return 0;
    }
    static CityGroundBox boxes[LEVEL_BOXES_MAX];
    /* traffic.h's rule: once any box is painted "road", only "road" boxes are streets */
    int authored = 0;
    for (int i = 0; i < lvl->count; i++) {
        int mi = lvl->boxes[i].material_idx;
        if (mi >= 0 && mi < lvl->material_count && !strcmp(lvl->materials[mi].name, "road")) { authored = 1; break; }
    }
    int n = 0;
    for (int i = 0; i < lvl->count && n < LEVEL_BOXES_MAX; i++) {
        const LevelBox *b = &lvl->boxes[i];
        CityGroundBox *c = &boxes[n++];
        c->x = b->x; c->y = b->y; c->z = b->z; c->w = b->w; c->h = b->h; c->d = b->d;
        c->rot_y = b->rot_y;
        int mi = b->material_idx;
        int is_road_mat = mi >= 0 && mi < lvl->material_count && !strcmp(lvl->materials[mi].name, "road");
        c->road = authored ? is_road_mat : -1;
    }
    float plane_half = lvl->ground_plane_enabled ? lvl->ground_plane_squares * CUSTOM_LEVEL_GRID_CELL_SIZE * 0.5f : 0.0f;
    if (!city_ground_build(g, boxes, n, plane_half)) {
        phys_set_custom_level_terrain(NULL, 0, 0, 0.0f, 0.0f, 0.0f);
        return 0;
    }
    phys_set_custom_level_terrain(g->hf.heights, g->hf.width, g->hf.height, g->hf.cell_size, g->hf.origin_x,
                                  g->hf.origin_z);
    return 1;
}

#endif
