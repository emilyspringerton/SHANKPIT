/* bigo_props.h -- what stands along the pavements of BIG_O's city: lamps, power poles and the wires between them, hydrants, bins.
 *
 * To look at only. Like the city itself they are a function of (seed, block), so nothing is stored; unlike it they are not boxes, so
 * they cost none of the level's 2048 and stop nobody. How many and where is PARENA (bigo_city_rules.prn, "along the pavement"). */
#ifndef SHANKPIT_BIGO_PROPS_H
#define SHANKPIT_BIGO_PROPS_H
#include "bigo_city.h"

enum { BIGO_PROP_LAMP = 1, BIGO_PROP_POLE, BIGO_PROP_HYDRANT, BIGO_PROP_BIN, BIGO_PROP_TREE, BIGO_PROP_KINDS };
typedef struct {
    int kind;
    float x, y, z, yaw;        /* its foot; yaw: a lamp's arm, a pole's wires, degrees, 0 = +z, 90 = +x */
    int lamp;                  /* a POLE with a lamp on it, and which way that looks: 0 none, 1 or -1 to the side */
    int wired;                 /* a POLE whose wires go on to (nx, ny, nz) */
    float nx, ny, nz;
    unsigned h;                /* a number of its own */
} BigoProp;
#define BIGO_PROPS_MAX 60      /* to a block */

int bigo_city_props(const BigoCity *c, int bx, int bz, BigoProp *out, int max);
#endif
