#ifndef SHANKPIT_CITY_GROUND_H
#define SHANKPIT_CITY_GROUND_H

/* city_ground.h -- real ground between a custom level's buildings.
 *
 * Founder real-time, 2026-12-19: "can we give nextown zombies our sandbox city can we add a terrain? i guess it
 * would be mostly flat but we need to fill in the gaps between the buildings on the ground etc".
 *
 * Before this a custom level's floor was a flat collision plane drawn as cyan grid lines over nothing: between
 * the buildings you saw the sky. A level that opts in with "terrain": "city" now gets, built from its own boxes
 * at load time (nothing extra is stored in the level, so a NOCK edit that moves a building moves its sidewalk):
 *
 *   - a SURFACE MAP (CITY_GROUND_SURFACE_CELL cells): asphalt under the streets, pavement around buildings and
 *     along the kerbs, grass and worn dirt in the yards, grass/dirt/gravel lots out past them;
 *   - a HEIGHTFIELD (CITY_GROUND_HEIGHT_CELL cells) that is exactly y = 0 within the rules' flat radius of every
 *     structure and of its own border, easing into low rolling hills only out in the open -- so nothing that
 *     stood on the old plane moves, and the terrain meets the plane at its edge with no step.
 *
 * Every decision (which surface, how high) is PARENA: stdlib/shankpit/city_ground_rules.prn, generated into
 * city_ground_rules.c. This file only measures: distance to the nearest road slab / building footprint (a
 * two-pass chamfer distance transform) and two smooth value-noise fields. Deterministic: same boxes, same ground.
 * No GL here -- the lobby draws it, the server and the tests only need the heights. */

#include "terrain.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CITY_GROUND_SURFACE_CELL 25.0f
#define CITY_GROUND_HEIGHT_CELL  50.0f          /* = 2 surface cells; matches the level grid's square */
#define CITY_GROUND_MARGIN       2000.0f        /* how far past the outermost structure the ground reaches */
#define CITY_GROUND_MAX_DIM      4096           /* surface cells per axis (one GL texture) */

/* surface ids: the same numbers city_ground_rules.prn hands out */
enum { CITY_GROUND_GRASS = 0, CITY_GROUND_PAVEMENT, CITY_GROUND_ASPHALT, CITY_GROUND_DIRT, CITY_GROUND_GRAVEL,
       CITY_GROUND_SURFACES };

/* level JSON "terrain" values */
enum { CITY_GROUND_STYLE_NONE = 0, CITY_GROUND_STYLE_CITY = 1 };

typedef struct {
    float x, y, z, w, h, d;   /* centre + full size, as level_boxes/physics hold them */
    float rot_y;              /* degrees; the footprint uses the rotated box's bounding rectangle */
    int road;                 /* 1 = a street slab, 0 = a building/prop, -1 = let city_ground decide */
} CityGroundBox;

typedef struct {
    TerrainHeightfield hf;     /* heights; hf.active once built */
    unsigned char *surface;    /* sw * sh surface ids, row-major (z rows) */
    int sw, sh;
    float s_origin_x, s_origin_z;   /* world position of surface cell (0,0)'s corner */
    int counts[CITY_GROUND_SURFACES];
    int boxes_used, roads_used;
    float max_height;
    int ready;
} CityGround;

/* Builds the ground for these boxes, clipped to the level's ground plane (|x|,|z| <= plane_half; pass <= 0 for
 * no clip). Returns 1 and sets g->ready, or 0 (no ground-touching boxes, or out of memory) with g left empty. */
int city_ground_build(CityGround *g, const CityGroundBox *boxes, int n, float plane_half);
void city_ground_free(CityGround *g);

/* surface id at a world position; outside the map it is the open ground beyond it (grass) */
int city_ground_surface_at(const CityGround *g, float x, float z);

/* parses a level JSON "terrain" value ("city", "none"/absent); unknown names are NONE */
int city_ground_style_from_name(const char *name, int len);
const char *city_ground_style_name(int style);

/* The detection used when a box's road flag is -1: a flat slab with its top near the ground, long and narrow,
 * unrotated -- the same shape traffic.h detects streets by, without its thickness cap (nextown laid some
 * streets 53 thick, mostly underground; for the ground what matters is where the slab lies). */
int city_ground_box_is_road_slab(const CityGroundBox *b);

#ifdef __cplusplus
}
#endif

#endif
