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

enum { BIGO_PLAN_LOTS = 0, BIGO_PLAN_HOUSES, BIGO_PLAN_PETROL, BIGO_PLAN_MARKET, BIGO_PLAN_ROWS, BIGO_PLAN_TRAILERS, BIGO_PLAN_FLATS, BIGO_PLAN_PLAZA,
       BIGO_PLAN_GREEN, BIGO_PLAN_STORAGE, BIGO_PLAN_MOTEL, BIGO_PLAN_ROWHOUSES, BIGO_PLAN_ICON /* the one thing you see from everywhere: bigo_hoods.h */,
       BIGO_PLAN_OFFICE /* an office park: bigo_offices.h */, BIGO_PLAN_SEA /* the shore, or the sea: bigo_water.h */, BIGO_PLAN_CAMPUS /* bigo_campus.h */, BIGO_PLANS };
int bigo_block_plan_of(const BigoCity *c, int bx, int bz);

/* A frame: o is the middle of a lot's front edge, on the ground. u runs along the front, to the right as you stand in the street and look
 * at it, v from the front back into the lot. face: which side of the block the front is, 0 -z, 1 +x, 2 +z, 3 -x. */
typedef struct { float ox, oy, oz; int face; } BigoFrame;
void bigo_frame_at(const BigoFrame *f, float u, float v, float *x, float *z);
/* the way in from a side, along x (axis 0) or z (1): a step of 20 */
float bigo_frame_in(int face, int axis);
/* the frame of a block's side: its front edge is where the pavement ends. *su, *sv (or NULL): how long it is, and how deep the block */
BigoFrame bigo_block_front(const BigoCity *c, int bx, int bz, int face, float *su, float *sv);
/* the side of a block that shops and motels look out of: its widest street */
int bigo_block_face(const BigoCity *c, int bx, int bz, unsigned h);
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
    int porch, fence_side, walked;      /* walked: its street is a footpath, it has no driveway */
    float kerb;                         /* how wide the pavement is before it */
    float edge, edge_g;                 /* where the pavement ends at the door and at the driveway: 0, or more or less where the street bends */
    int style;                          /* 0 a house with an upstairs, 1 a ranch house, wide and low, 2 tall and narrow */
    unsigned h;
} BigoHouse;
#define BIGO_HOUSES_MAX 10              /* to a block */
int bigo_houses_along(const BigoCity *c, int bx, int bz);                   /* which streets its houses look at: 0 those along x, 1 those along z; -1 it has none */
int bigo_street_first(const BigoCity *c, int bx, int bz, int along);        /* that, or the other way when these are alleys */
int bigo_block_houses(const BigoCity *c, int bx, int bz, BigoHouse *out);

/* a shop you can walk into: a glass front, a flat roof, things on shelves */
typedef struct { BigoFrame at; float u, v, w, d, h; int side, sign; float r, g, b; int brick; unsigned h_; int what, open; } BigoShop;      /* what: PARENA's bigo-shop-name. open: you can go in */   /* side: which way its front looks: 0 out to the street, 1 along +u, 3 along -u */
enum { BIGO_SIGN_PETROL = 1, BIGO_SIGN_PARTY, BIGO_SIGN_FOOD, BIGO_SIGN_ROW, BIGO_SIGN_PLAZA };
float bigo_noodle_stool_v(const BigoShop *q);      /* how far in the stools of a noodle shop are */
/* an arcade's machines: u is a machine's middle, v its screen, which looks to the door; game: PARENA's bigo-arcade-game */
typedef struct { float u, v; int game; } BigoMachine;
#define BIGO_MACHINES_MAX 12
int bigo_arcade_machines(const BigoShop *q, BigoMachine *out);                      /* how many: 0 when it is no arcade */
/* the machine somebody at x, y, z stands before: its game, and the shop and the machine if they are wanted; -1 none */
int bigo_arcade_at(const BigoCity *c, float x, float y, float z, BigoShop *shop, BigoMachine *m);
/* the arcades with an open door round block bx, bz, the nearest block first: what the map marks. Their doors; how many */
typedef struct { float x, z; int bx, bz; } BigoArcadeDoor;
int bigo_arcades_round(const BigoCity *c, int bx, int bz, BigoArcadeDoor *out, int max);
#define BIGO_SHOPS_MAX 8                /* to a block that is one */
#define BIGO_BAYS_MAX 60
typedef struct {
    int plan;
    BigoFrame at;                       /* the block's front */
    float su, sv;                       /* its size, along the front and back from it; the places below are for one of 164 by 164, times ku and kv */
    float ku, kv;
    float cu, cv, cw, cd, ch, canopy_y; /* the canopy over the pumps, and the ground under it */
    int pumps; float pu[4], pv[4];
    int shops; BigoShop shop[BIGO_SHOPS_MAX]; int wing, diner;      /* a plaza: its other wing is to the right (1), the left (-1) or it has none; which of its shops stands by the road, or -1 */
    int bays; struct { float u, v; int back; } bay[BIGO_BAYS_MAX];     /* a parking place: its middle; back 1 = the car's nose is to the street */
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
