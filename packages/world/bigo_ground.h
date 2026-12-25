/* bigo_ground.h -- the ground BIG_O's city stands on: rolling hills.
 *
 * Founder 2026-12-24, with a painting: houses up a hill, a road that climbs to them, the towers down on the flat. Before this every
 * crossing sat on one of five terraces and a street was flat or one ramp, all of it boxes. Now every crossing has its own height, the
 * streets roll from one to the next, the land between the streets follows them, and whatever is built stands on ground levelled for it.
 * It is a height every BIGO_GROUND_CELL units (terrain.h's heightfield, which physics.h already knows how to stand on), so it costs none
 * of the level's 2048 boxes. All of it is a function of (seed, place): numbers in PARENA bigo_city_rules.prn. */
#ifndef BIGO_GROUND_H
#define BIGO_GROUND_H
#include "bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BIGO_GROUND_CELL 4
#define BIGO_GROUND_N 52                 /* cells from one crossing to the next: 208 / 4 (bigo_city_test holds the rules to it) */
/* (Across a street, its kerb and 2 more units the ground is the street's own height, level: a whole number of cells, by how wide it is) */

/* the ground between crossing (bx, bz) and the next ones along +x and +z: (N+1) x (N+1) heights, rows along z. Kept; good until a few
 * hundred others have been asked for */
const float *bigo_ground_tile(const BigoCity *c, int bx, int bz);
/* the land as it would be with nothing built on it (the streets are exact) */
float bigo_ground_shape(const BigoCity *c, float x, float z);
/* the window round block (cbx, cbz), as one field of w x w heights from (x0, z0). Good until the next call for another window */
const float *bigo_ground_field(const BigoCity *c, int cbx, int cbz, int *w, float *x0, float *z0);

/* streets between houses bend. How far the one from crossing (i, j) along +x (axis 0) or +z (axis 1) is off its straight line, a units
   along it: towards +z (axis 0) or +x (axis 1). 0 at both ends */
float bigo_street_off(const BigoCity *c, int i, int j, int axis, float a);
/* the same for whatever stands by a street: where (x, z) of the straight city is moved to */
void bigo_street_bend_to(const BigoCity *c, float *x, float *z);
/* how far the street on that side of a block comes in towards it at (x, z): side as a frame's face */
float bigo_block_push(const BigoCity *c, int bx, int bz, int side, float x, float z);

/* The highway: one street along z in every bigo-highway-period is sunk. The streets across it go over on bridges (a deck: one of the
   level's boxes), but for every bigo-highway-exit'th crossing, where it comes up level with them. */
int bigo_highway(const BigoCity *c, int i);                               /* is the street along z in column i one? */
int bigo_highway_bridge(const BigoCity *c, int i, int j);                 /* does crossing (i, j) pass over it? */
float bigo_highway_sunk(const BigoCity *c, int i, int j, float a);        /* how far below the street it would have been, a units along +z from crossing j */
float bigo_highway_top(const BigoCity *c, int i, int j, float a);         /* and how high that street would have been: what its walls come up to */
int bigo_highway_down(const BigoCity *c, float x, float y, float z);      /* is somebody at (x, y, z) down in it? */
int bigo_highway_deck(const BigoCity *c, float x, float z, float *y);     /* is there a bridge at (x, z), and how high is it? */
/* (*x, z) is a place near somebody at (hx, hy, hz): bring it to the side of the highway's wall that they are on */
void bigo_highway_keep(const BigoCity *c, float hx, float hy, float hz, float *x, float z);
#define BIGO_DECK_X 17.0f                /* half of a deck: across the highway... */
static inline float bigo_deck_z(const BigoCity *c, int j) { return bigo_street_half(c, 0, j) + 6.0f; }      /* ...and along it: the street that it carries, and its pavements */
#define BIGO_WALLED 2.5f                 /* from this deep on there is a wall along its edge */
#define BIGO_TRENCH 12.0f                /* half of the highway's own floor */

/* levelled ground: a rectangle, and its height */
typedef struct { float x0, z0, x1, z1, y; } BigoPad;
#define BIGO_PADS_MAX 26
int bigo_block_pads(const BigoCity *c, int bx, int bz, BigoPad *out);

#ifdef __cplusplus
}
#endif
#endif
