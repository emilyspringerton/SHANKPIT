/* fleet_mesh.h -- BIG_O's vessels (packages/simulation/bigo_fleet.h) as triangles: hulls lofted from their outlines, houses, stairs, rails, rigging, load.
 * What you can stand on or run into is drawn from the same parts the simulation has (PARENA fleet-parts). No GL: fleet_draw.h draws them.
 * A vessel's own directions, units: x to its right, y up from the waterline, z ahead. */
#ifndef FLEET_MESH_H
#define FLEET_MESH_H
#include "../../../packages/simulation/bigo_fleet.h"

typedef struct { float x, y, z, u, v; unsigned char c[4]; } FleetVert;
/* what a corner is made of. ch: 0 its own colour, 1 the hull's paint, 2 the paint of what is above (rgb is then a tint of it). glow: 0 lit by the day, 1 it
 * shines, 2 a window: at night, 3 a lamp: at night, 4 canvas: the sun comes through it */
typedef struct { signed char n[3]; unsigned char rgb[3], ch, glow; } FleetMore;
enum { FLEET_PART_BODY = 0, FLEET_PART_FINE /* rails, wires, what is small: not from afar */, FLEET_PARTS_N };
typedef struct { int ok, nv, nl; FleetVert *v; FleetMore *m; int ni[FLEET_PARTS_N]; unsigned short *i[FLEET_PARTS_N]; float (*l)[6]; unsigned char (*lc)[3]; unsigned gl[1 + FLEET_PARTS_N]; } FleetMesh;      /* l: lines, from and to, in lc; gl: the drawing's own */
enum { FLEET_BODY = 0, FLEET_FORESAIL, FLEET_MAINSAIL, FLEET_JIB, FLEET_BOOMS /* both, bare */, FLEET_BARS /* a jet ski's */, FLEET_PIECES };
int fleet_mesh(FleetMesh *t, int kind, int piece);
/* where the schooner's masts are, along her */
#define FLEET_FOREMAST 12.4f
#define FLEET_MAINMAST (-9.2f)
#endif
