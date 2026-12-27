/* barista_mesh.h -- the robot barista (packages/simulation/bigo_barista.h) and its end of the bar, as triangles. No GL: barista_draw.h draws them.
 * A piece is in metres of the frame it hangs in, laid out a = y, y = z, b = x, times BARISTA_UNITS: turned the way the campus is. */
#ifndef BARISTA_MESH_H
#define BARISTA_MESH_H
#include "campus_mesh.h"
enum { BMESH_BAR = 0 /* what stands still: the machine, the grinder, the rack, the board; the plate's frame */, BMESH_LINK, BMESH_FINGER = BMESH_LINK + 6, BMESH_FILTER, BMESH_CUP, BMESH_JUG, BMESH_CLOTH, BMESHES };
int barista_mesh(CampusMesh *t, int which);      /* the light is not in it: m->n, and how glossy it is in m->day */
#endif
