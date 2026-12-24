/* bigo_lots.h -- the blocks of BIG_O's city that are given over to one thing: houses with yards, a petrol station with its corner shop,
 * a supermarket behind its car park.
 *
 * Founder 2026-12-24, with a painting: "Organic City Overhaul for BIG_O ... RESIDENTIAL ... Roadside Commercial Strip Lots ... Gas
 * Stations". Everything here is a function of (seed, block), like the rest of the city: bigo_city.c asks for the plan and emits the
 * boxes (bigo_emit_lots), and the client asks for the same plan to draw what is not a box: windows, gables, lawns, signs, the
 * white lines (apps/lobby/src/city_lots.h). What is how likely is PARENA, bigo_city_rules.prn. */
#ifndef SHANKPIT_BIGO_LOTS_H
#define SHANKPIT_BIGO_LOTS_H
#include "bigo_city.h"

enum { BIGO_PLAN_LOTS = 0, BIGO_PLAN_HOUSES, BIGO_PLAN_PETROL, BIGO_PLAN_MARKET, BIGO_PLAN_ROWS, BIGO_PLANS };
int bigo_block_plan_of(const BigoCity *c, int bx, int bz);

/* A frame: o is the middle of a lot's front edge, on the ground. u runs along the front, to the right as you stand in the street and look
 * at it, v from the front back into the lot. face: which side of the block the front is, 0 -z, 1 +x, 2 +z, 3 -x. */
typedef struct { float ox, oy, oz; int face; } BigoFrame;
void bigo_frame_at(const BigoFrame *f, float u, float v, float *x, float *z);
/* degrees, 0 = +z, 90 = +x: the way things look that look out at the street */
float bigo_frame_out(const BigoFrame *f);

typedef struct {
    BigoFrame at;                       /* the lot */
    float lot_w, lot_d;
    float u, v, w, d;                   /* the house: its middle along u, its front, its size */
    float eaves, ridge;                 /* heights over the ground */
    int storeys, open;                  /* open: you can go in */
    int across;                         /* the ridge runs front to back: a gable looks at the street */
    int siding, roof;                   /* PARENA's colours */
    int garage;                         /* 0, or on which side, -1 or 1 */
    float gu, gv, gw, gd, gh;           /* it */
    float door;                         /* the front door's u */
    int porch, fence_side;
    float edge, edge_g;                 /* where the pavement ends at the door and at the driveway: 0, or more or less where the street bends */
    unsigned h;
} BigoHouse;
#define BIGO_HOUSES_MAX 8               /* to a block */
int bigo_houses_along(const BigoCity *c, int bx, int bz);                   /* which streets its houses look at: 0 those along x, 1 those along z; -1 it has none */
int bigo_block_houses(const BigoCity *c, int bx, int bz, BigoHouse *out);

/* a shop you can walk into: a glass front, a flat roof, things on shelves */
typedef struct { BigoFrame at; float u, v, w, d, h; int side, sign; float r, g, b; int brick; unsigned h_; } BigoShop;   /* side: which way its front looks: 0 out to the street, 1 along +u, 3 along -u */
enum { BIGO_SIGN_PETROL = 1, BIGO_SIGN_PARTY, BIGO_SIGN_FOOD, BIGO_SIGN_ROW };
typedef struct {
    int plan;
    BigoFrame at;                       /* the block's front */
    float size;                         /* it is square */
    float cu, cv, cw, cd, ch, canopy_y; /* the canopy over the pumps, and the ground under it */
    int pumps; float pu[4], pv[4];
    int shops; BigoShop shop[3];
    int bays; struct { float u, v; int back; } bay[40];     /* a parking place: its middle; back 1 = the car's nose is to the street */
    float row_u, row_v, row_w, row_d, row_h, row_y; int row_n;     /* a row of small shops, shut: row_n of them */
    unsigned h;
} BigoStrip;
int bigo_block_strip(const BigoCity *c, int bx, int bz, BigoStrip *out);     /* 1 if the block is one */

/* one shop in a row, with flats over it. s: the shop (its height is the ground floor's); H: the whole of it; open: you can go in */
typedef struct { BigoShop s; float H; int storeys, open, brick; unsigned h; } BigoRowUnit;
#define BIGO_ROWS_MAX 10                /* to a block */
#define BIGO_FLOOR 12.0f                /* one storey over a shop, or of a tower */
int bigo_block_rows(const BigoCity *c, int bx, int bz, BigoRowUnit *out);     /* how many: 0 if the block has none */

/* where cars stand that are not in the street. key: never 0, never a street's */
typedef struct { unsigned key; float x, y, z, yaw; int kind; unsigned h; } BigoCarSpot;
int bigo_city_car_spots(const BigoCity *c, int bx, int bz, BigoCarSpot *out, int max);

#endif
