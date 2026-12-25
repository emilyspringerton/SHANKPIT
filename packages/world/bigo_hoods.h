/* bigo_hoods.h -- the neighbourhoods a kind of city can have besides houses, towers and rows of shops: rowhouses with stoops, flats round a
 * court, a trailer park, a motel round its pool, storage, a green.
 *
 * Founder 2026-12-24: "each time we spawn in a city I want it to feel unique". Like the rest of the city a function of (seed, block): the
 * masses that stand on a block, asked for by bigo_emit_hood (boxes), by the ground (what it levels) and by the client, which draws what is
 * no box: doors, stoops' rails, stripes, neon (apps/lobby/src/city_hoods.h). What goes where is PARENA (bigo-kind-plan). */
#ifndef SHANKPIT_BIGO_HOODS_H
#define SHANKPIT_BIGO_HOODS_H
#include "bigo_lots.h"

enum { BIGO_MASS_ROWHOUSE = 1, BIGO_MASS_FLATS, BIGO_MASS_TRAILER, BIGO_MASS_STORAGE, BIGO_MASS_MOTEL, BIGO_MASS_OFFICE, BIGO_MASS_POOL, BIGO_MASS_KIOSK };
typedef struct {
    int what;
    BigoFrame at;                       /* the side it looks out of; (u, v): its middle along that, its front */
    float u, v, w, d, h;
    int storeys, brick;                 /* brick: bare, else painted (r, g, b) */
    float r, g, b;
    float door;                         /* its front door's u */
    int first, last;                    /* of its row */
    unsigned n;                         /* a number of its own */
} BigoMass;
#define BIGO_MASSES_MAX 24              /* to a block */
int bigo_block_masses(const BigoCity *c, int bx, int bz, BigoMass *out);
/* the city's landmark (PARENA bigo-kind-icon), and the block it has to itself. 0: this city has none */
enum { BIGO_ICON_CLOCK = 1, BIGO_ICON_WATER, BIGO_ICON_MAST, BIGO_ICON_RING, BIGO_ICON_STACKS, BIGO_ICON_GLASS, BIGO_ICON_WHEEL, BIGO_ICON_SPIRE };
int bigo_city_icon(const BigoCity *c, int *bx, int *bz);
/* where it stands: the middle of its block, on the ground */
int bigo_icon_at(const BigoCity *c, float *x, float *y, float *z);
/* what of it is solid: a box each, its middle at (x, z) from there, its foot at y. mat: 0 brick, 1 painted, 2 glass, 3 steel, 4 concrete */
typedef struct { float x, z, y, w, h, d, r, g, b; int mat; } BigoIconPart;
int bigo_icon_parts(int icon, const BigoIconPart **out);
#define BIGO_STOOP 3.0f                 /* how high a rowhouse's door is */
#define BIGO_GALLERY 11.0f              /* a motel's upper floor */
#endif
