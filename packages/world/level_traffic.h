#ifndef LEVEL_TRAFFIC_H
#define LEVEL_TRAFFIC_H

/* level_traffic.h -- hand a loaded level's boxes to the traffic road graph (packages/simulation/traffic.h).
 * One helper so the lobby, the server and the tests read streets the same way: a box painted with the "road"
 * material is a street, and a level with none has its streets detected from their shape. */

#include <strings.h>

#include "level_boxes.h"
#include "traffic.h"

static inline int level_traffic_build(const CustomLevelData *lvl) {
    static TrafficBox tb[LEVEL_BOXES_MAX];
    int n = lvl->count < LEVEL_BOXES_MAX ? lvl->count : LEVEL_BOXES_MAX;
    for (int i = 0; i < n; i++) {
        const LevelBox *b = &lvl->boxes[i];
        tb[i].x = b->x; tb[i].y = b->y; tb[i].z = b->z;
        tb[i].w = b->w; tb[i].h = b->h; tb[i].d = b->d;
        tb[i].rot_y = b->rot_y;
        int mi = b->material_idx;
        tb[i].road_material = (mi >= 0 && mi < lvl->material_count &&
                               strcasecmp(lvl->materials[mi].name, TRAFFIC_ROAD_MATERIAL) == 0);
    }
    return traffic_build(tb, n);
}

#endif
