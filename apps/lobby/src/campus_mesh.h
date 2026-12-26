/* campus_mesh.h -- NEWELL UNIVERSITY (packages/world/bigo_campus.h) as triangles: a storey of a house with everything in it, a house from outside, the
 * grounds. Made once from the plans, with the light of its own lamps worked into every corner. No GL: campus_draw.h draws them.
 *
 * Positions are the campus' own: x = u, z = v, y from its ground. */
#ifndef CAMPUS_MESH_H
#define CAMPUS_MESH_H
#include "campus_art.h"

typedef struct { float x, y, z, u, v; unsigned char c[4]; } CampusVert;
/* what a corner is made of, to work its colour out again when the day has moved on. kind: 0 a room's (lamp + the daylight that gets there), 1 out of
 * doors (n; lamp: what lights it at night), 2 it shines, 3 glass, 4 a window from outside (it shines at night) */
typedef struct { unsigned char rgb[3], lamp[3], day, kind; signed char n[3]; } CampusMore;
enum { CAMPUS_PART_ROOM = 0 /* walls, floors, what is tall */, CAMPUS_PART_THINGS, CAMPUS_PART_SHINE /* the polished part of its floor once more: where the room is seen upside down */, CAMPUS_PARTS };
typedef struct { int ok, nv, ni; CampusVert *v; CampusMore *m; unsigned short *i; int at[CAMPUS_PARTS][CTEX_KINDS + 1]; float lit[8]; unsigned gl[2]; int fresh; } CampusMesh;      /* at: where in i the triangles of a part and a texture begin; gl, fresh: the drawing's own */

int  campus_mesh_storey(CampusMesh *t, int h, int s);
int  campus_mesh_front(CampusMesh *t, int h);
int  campus_mesh_grounds(CampusMesh *t, int which);      /* 0: what lies on the ground, and the lake; 1: what stands on it */
enum { CAMPUS_GROUNDS = 2 };
enum { CAMPUS_MOVE_HELIX = 0, CAMPUS_MOVE_GLOBE, CAMPUS_MOVE_MOBILE, CAMPUS_MOVE_CAR, CAMPUS_MOVE_BOB, CAMPUS_MOVE_STARS, CAMPUS_MOVE_GOLD, CAMPUS_MOVE_TANK /* and the other aquariums: it stands still, but goes through more than one storey */, CAMPUS_MOVES = CAMPUS_MOVE_TANK + 4 };
int  campus_mesh_moving(CampusMesh *t, int which);         /* about its own middle */
void campus_mesh_free(CampusMesh *t);
/* lit: the light on a face looking up, +z, -z, -x, +x (in the city's directions); turn: the campus'; night: 0 day .. 1 night. 1: something changed */
int  campus_mesh_light(CampusMesh *t, const float lit[5][3], int turn, float night);
#endif
