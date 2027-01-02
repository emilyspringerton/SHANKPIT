/* bigo_isles.h -- the islands in BIG_O's sea.
 *
 * Founder 2026-12-25: "ok do islands". The sea of bigo_water.h had boats on it and nowhere to go. Now it is cut into cells, four blocks of the
 * city a side, and most of them have an island: a sandbank, a haven of pirates, a wood full of the dead, a ship run aground, a rock with a
 * lighthouse, an outpost of The Men, a crater the sea got into. Each has its own outline, a jetty on the side the city is on, a name, and
 * something buried. docs2/specs/BIGO_ISLANDS.md is the whole of it.
 *
 * All of it is a function of (seed, kind, cell), for ever outwards, like the city's blocks. The land is part of the city's own ground
 * (bigo_shore_y asks bigo_isle_land), so everything that knows the ground knows it. What stands on it is boxes of the level, written when the
 * block of its middle is in the window. Numbers: PARENA bigo_isle_rules.prn. No GL. */
#ifndef SHANKPIT_BIGO_ISLES_H
#define SHANKPIT_BIGO_ISLES_H
#include "bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { BIGO_ISLE_CAY = 0, BIGO_ISLE_HAVEN, BIGO_ISLE_WOOD, BIGO_ISLE_WRECK, BIGO_ISLE_ROCK, BIGO_ISLE_POST, BIGO_ISLE_CRATER, BIGO_ISLE_PARK, BIGO_ISLE_TOWN, BIGO_ISLES };
enum { BIGO_SKIN_SAND = 0, BIGO_SKIN_GREEN, BIGO_SKIN_STONE, BIGO_SKIN_PATH };

typedef struct {
    unsigned key, id, h;               /* whose; its own number (never 0); a roll of its own */
    int a, b, ring, kind, is;          /* its cell; how far out; BIGO_ISLE_*; 0 = there is none in that cell */
    float x, z, r, high;               /* its middle, how far off the waterline is on the whole, how high it gets */
    float box_x, box_z;                /* or, the park: no round at all, a rectangle with its corners off, half so wide and so long (0: round) */
    float lobe_c[4], lobe_s[4];        /* its outline: how far out each lobe is, and where */
    float reach;                       /* nothing of it is further from the middle, under water either */
    float gap_x, gap_z;                /* CRATER: which way the sea comes in */
    struct { float x, z, r, y; } pad[3]; int pads;      /* levelled */
    float jx0, jx1, jz, jy, jwide; int jway;            /* the jetty: from its end in the water to the beach, along x; its deck; boats on this side */
    float tx, ty, tz;                  /* what is buried is buried here */
    int turn;                          /* which way round what stands on it is, quarter turns */
    float sx, sz, sy; int sway;        /* WRECK: the ship's middle, its keel; +1 its bow is toward +z, -1 toward -z */
    float fx, fy, fz;                  /* HAVEN: the fire */
    float bx, by, bz;                  /* a bottle with a map in it floats here; by 0 = there is none */
    int slab; float skx, sky, skz;     /* HAVEN, where you live (BIGO_KIND_SLAB): a slab to skate on; its middle, the top of it. It is as long as it is along x. PARK: the same of its concrete, which is as long as it is along z */
    float bowx, bowz;                  /* PARK: the middle of its bowl; its mouth is toward +x */
} BigoIsle;

/* the one of cell (a, b), or NULL. (-1, 0) is the skate park in the strait, which is in none of the sea's own cells. Good until a few hundred others have been asked for */
const BigoIsle *bigo_isle(const BigoCity *c, int a, int b);
/* the one whose land or shelf (x, z) is, or NULL */
const BigoIsle *bigo_isle_near(const BigoCity *c, float x, float z);
/* the one you stand on at (x, z): its dry land, or its jetty */
const BigoIsle *bigo_isle_on(const BigoCity *c, float x, float z);
/* the cell (x, z) is in; for a < 0 there is only the park */
/* the walls round the skate park: quarters of a circle, straight up at the top. (x, z) the middle of that top line, (nx, nz) the way one comes down off it,
 * (ax, az) along it; half: half as long; r; foot: the height of the flat; deep: of the platform behind */
typedef struct { float x, z, nx, nz, ax, az, half, r, foot, deep; int paint; } BigoVert;
int  bigo_isle_verts(const BigoIsle *q);
int  bigo_isle_vert(const BigoIsle *q, int k, BigoVert *out);
void bigo_isle_cell(const BigoCity *c, float x, float z, int *a, int *b);
/* how high the ground is there, of whatever island that is: the sea's bed where there is none */
float bigo_isle_land(const BigoCity *c, float x, float z);
/* what lies on the ground: BIGO_SKIN_*. steep: how much it rises a unit */
int bigo_isle_skin(const BigoCity *c, const BigoIsle *q, float x, float z, float y, float steep);
/* the way up from the jetty: where it is t (0..1) of the way along; 0 = this one has none */
int bigo_isle_path(const BigoIsle *q, float t, float *x, float *z);
/* how far out its waterline is, that way (a unit vector) */
float bigo_isle_rim(const BigoIsle *q, float cs, float sn);
/* a tree at (x, z) on an island: bigo-kind-tree's number, 0 = that is no island */
int bigo_isle_tree(const BigoCity *c, float x, float z);
/* tree k of it (k < bigo_isle_trees): 0 = nothing grows there after all */
int bigo_isle_trees(const BigoIsle *q);
int bigo_isle_tree_at(const BigoCity *c, const BigoIsle *q, int k, float *x, float *y, float *z, unsigned *h);
/* a stone: k < bigo_isle_stones */
int bigo_isle_stones(const BigoIsle *q);
int bigo_isle_stone_at(const BigoCity *c, const BigoIsle *q, int k, float *x, float *y, float *z, float *size, unsigned *h);
/* the town's: plot k's middle and which way its door looks (0 -z, 2 +z); the doorstep. town-spot s: 0 the inn 1 the market 2 the square 3 the end of the jetty 4 the field 5 the wood 6 the clay pit 7 the beach 8 the lookout */
void bigo_isle_plot(const BigoIsle *q, int k, float *x, float *z, int *face);
void bigo_isle_town(const BigoIsle *q, int s, float *x, float *z);
/* inside of a house, the inn or the market, whose floor is so much higher: 1 */
int  bigo_isle_indoors(const BigoCity *c, const BigoIsle *q, float x, float z);
void bigo_isle_name(const BigoIsle *q, char *out, int size);
const char *bigo_isle_label(int kind);
/* is (x, y, z) inside the haven's hall? */
int bigo_isle_hall(const BigoIsle *q, float x, float y, float z);
/* how high what somebody walks on is at (x, z), if that is on the slab: its banks and its box too. 0 = it is not */
int bigo_isle_slab_y(const BigoIsle *q, float x, float z, float *y);
/* (u, v) of what stands on it, turned: v is away from the way in */
void bigo_isle_at(const BigoIsle *q, float u, float v, float *x, float *z);

/* somewhere a body may be put down: a street, or an island's dry land. The director's floor (bigo_city_street_y is the streets only) */
int bigo_city_stand_y(const BigoCity *c, float x, float z, float *y);

#ifdef __cplusplus
}
#endif
#endif
