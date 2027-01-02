/* bigo_city.h -- BIG_O's procedural city: an endless, seeded city on terraces, built as a real SHANKPIT level.
 *
 * Founder 2026-12-21: "it needs to be all procedurally generated via seed ... take the city that i as a human built and
 * take some of the soul into your fractal algos ... a biome that we are basically trapped in it can repeat forever in
 * all directions ... some terrainification like in megabonk they trace a route and then have the terrain go up or down
 * so there is some verticality ... but they can always reach the top of the level still because of the way the routes
 * are planned".
 *
 * THE CITY IS A FUNCTION. (seed, block bx, block bz) -> that block, forever in every direction. Nothing is stored but
 * the seed; bigo_city_build() writes the 7 x 7 blocks (PARENA bigo-city-radius) around a centre block into an ordinary
 * CustomLevelData, which goes through the same level_boxes_apply_to_physics as any NOCK level. Every bigo-city-refresh-m
 * the player moves, the host builds again around them: the same seed gives the same blocks, so the city they walked
 * through is exactly where they left it, and the founder's buildings gain detail as they come nearer (bigo_city.c,
 * emit_founders): big walls first, far away, small things last.
 *
 * THE GRID. Streets bigo-city-street wide run between blocks bigo-city-block across. Every intersection sits on a
 * terrace (level 0..bigo-city-levels, bigo-city-terrace high each) read off a smooth value noise.
 *
 * THE ROUTE GUARANTEE (the Megabonk rule: the terrain goes up and down, but you can always get to the top):
 *   1. Neighbouring intersections differ by at most one level. The noise's lattice values span levels + 0.5 and its
 *      period is bigo-city-noise-period intersections; a smoothstep value noise's slope is at most 1.5 x span / period
 *      per intersection, which bigo_city_check_rules() requires to be < 1, so rounding can never jump two levels.
 *   2. A street between two levels is [flat landing | ramp | flat landing]: a real ramp box (physics.h wedge) rising one
 *      terrace, so every street is walkable both ways and every intersection is reachable from every other.
 *   3. A block's ground sits at the level of its LOWEST corner, flush with that corner's low landings, so every block
 *      opens onto the street network (there are no kerbs: the physics has no step-up, so the city has no lips).
 *   4. A landmark (PARENA bigo-city-landmark) is a tower whose height is a whole number of terraces with a switchback of
 *      ramps and landings up its side to the roof, where a SHRINE waits. bigo_city_landmark_route() hands the test the
 *      waypoints, and bigo_city_test walks a real physics body up them.
 *
 * THE SOUL. Lofts and civic blocks get the founder's own buildings (tools/bake_bigo_prefabs.py -> bigo_prefabs_gen.h:
 * the eight lofts and six municipal buildings, flattened by their own tools) at phi^2, turned to fit their lot. Within
 * bigo-city-detail-ring blocks of the centre they are the real walk-in buildings; further out they are shells of the
 * same footprint and height, which keeps the level under the engine's 2048-box cap.
 *
 * Every number and choice is PARENA: stdlib/shankpit/bigo_city_rules.prn -> packages/simulation/bigo_city_rules.c.
 * Deterministic (integer hashing, no rand, no time). No GL. */
#ifndef SHANKPIT_BIGO_CITY_H
#define SHANKPIT_BIGO_CITY_H

#include "level_boxes.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { BIGO_DISTRICT_DOWNTOWN = 0, BIGO_DISTRICT_LOFTS, BIGO_DISTRICT_MARKET, BIGO_DISTRICT_CIVIC, BIGO_DISTRICT_PARK,
       BIGO_DISTRICT_INDUSTRIAL, BIGO_DISTRICT_SUBURBS, BIGO_DISTRICT_RANCHES, BIGO_DISTRICT_ROWHOUSES, BIGO_DISTRICT_TRAILERS,
       BIGO_DISTRICT_APARTMENTS, BIGO_DISTRICT_STRIP, BIGO_DISTRICT_GREEN, BIGO_DISTRICT_HARBOR /* the shore, and the sea after it: bigo_water.h */,
       BIGO_DISTRICT_CAMPUS /* Newell University: bigo_campus.h */, BIGO_DISTRICTS };

enum { BIGO_PICKUP_CRATE = 0, BIGO_PICKUP_SHRINE = 1, BIGO_PICKUP_SHIELD = 2, BIGO_PICKUP_LAUNCHER = 3 };   /* 2 and 3 on roofs */

#define BIGO_CITY_MAX_PICKUPS   192
#define BIGO_CITY_MAX_LANDMARKS 24
#define BIGO_CITY_ROUTE_MAX     48
#define BIGO_CITY_TAKEN_MAX     1024
#define BIGO_CITY_OPEN_MAX      32

typedef struct {
    unsigned id;          /* stable across rebuilds: hash(seed, block, index) */
    float x, y, z;
    int kind;             /* BIGO_PICKUP_* */
    int taken;
} BigoPickup;

/* a petrol pump (bigo_lots.c put it there; bigo_run blows it up). gone: it has been */
typedef struct { unsigned id; float x, y, z; int gone; } BigoPump;
#define BIGO_CITY_PUMPS_MAX 48

/* a flat roof, for what stands on one (drawn, not boxes): its middle, its size, how high, which kind of building (BIGO_ROOF_*) */
typedef struct { float x, y, z, w, d; int kind; unsigned h; } BigoRoof;
enum { BIGO_ROOF_BRICK = 0, BIGO_ROOF_GLASS, BIGO_ROOF_STONE };
#define BIGO_CITY_ROOFS_MAX 320

typedef struct {
    float x[BIGO_CITY_ROUTE_MAX], y[BIGO_CITY_ROUTE_MAX], z[BIGO_CITY_ROUTE_MAX];
    int n;
    float roof_y;
} BigoRoute;

/* what kind of city a seed is (PARENA, "kinds of city"): how its streets lie, how high its hills, what is built, what colour it all is */
enum { BIGO_KIND_CLASSIC = 0 /* as it was until 2026-12-24: STORY's, and the old tapes' */, BIGO_KIND_PORT, BIGO_KIND_SUNBELT, BIGO_KIND_HILLS, BIGO_KIND_TOWERS, BIGO_KIND_MILLS, BIGO_KIND_GARDENS, BIGO_KIND_NEON, BIGO_KIND_LONG, BIGO_KINDS };
#define BIGO_KIND_NO_ISLES 0x200 /* with a kind: the sea without islands, as it was for an hour of 2026-12-25 */
#define BIGO_KIND_BARE 0x400     /* with a kind: nothing along the kerbs to hide behind, as it was until the evening of 2026-12-25 (and with either of the other two) */
#define BIGO_KIND_NO_CAMPUS 0x800 /* with a kind: without Newell University, as it was until 2026-12-26 (and with any of the other three) */
#define BIGO_KIND_SLAB 0x1000    /* with a kind: a slab to skate on, on the first island out: SNUGPIT's (bigo_isles.h) */
#define BIGO_KIND_NO_PARK 0x2000 /* with a kind: without the skate park in the strait, as it was until 2027-01-01 (and with any of the other four) */
#define BIGO_KIND_DRY 0x100      /* with a kind: as it was before there was water (2026-12-25): the runs recorded until then, and APOCALYPSE */

typedef struct {
    unsigned seed;
    int kind;
    unsigned key;                       /* the seed and the kind in one: whose something is that somebody kept */
    int coast;                          /* the last street along z before the sea, 0 = it has none (bigo_water.h) */
    int canal;                          /* its highways are canals */
    int no_low;                         /* nothing waist-high along the kerbs */
    int isles;                          /* there are islands in its sea (bigo_isles.h) */
    int campus;                         /* it has a university, where there is room for one (bigo_campus.h) */
    int park;                           /* there is a skate park between it and the first island out (bigo_isles.h) */
    int slab;                           /* and a slab to skate on, on the first island out */
    int town;                           /* and a town on the second (COZYTOWN's: bigo_isles.h); what stands on each of its plots: 0 grass, 1 a frame, 2 walls, 3 a house */
    unsigned char house[32]; int town_rev;
    int cbx, cbz;                       /* the centre block of the last build */
    float fx, fz;                       /* where the last build was seen from */
    float fy;                           /* and how high up: the host says so before it builds; only the campus asks, for its storeys */
    int built;
    int pinned;                         /* a fixed map: the window stays where it is, only the detail follows */
    unsigned open[BIGO_CITY_OPEN_MAX];  /* the founder's buildings that are walk-in right now */
    int open_count;
    int pitch, terrace;                 /* from one crossing to the next. (How wide the streets are differs from line to line: bigo_street_half) */
    /* the last build's summary */
    int boxes, prefab_buildings, shell_buildings, ramps, landmarks;
    int bare, wanted;                   /* the boxes that have to be there, and the details that would like to be */
    int over;                           /* how many of the first there was no room for */
    int district_count[BIGO_DISTRICTS];
    BigoPickup pickups[BIGO_CITY_MAX_PICKUPS];
    int pickup_count;
    BigoRoute routes[BIGO_CITY_MAX_LANDMARKS];   /* one per landmark: the way to its roof */
    int route_count;
    BigoPump pumps[BIGO_CITY_PUMPS_MAX];
    int pump_count;
    BigoRoof roofs[BIGO_CITY_ROOFS_MAX];
    int roof_count;
    /* pickups taken this run (ids), and pumps that went up, kept across rebuilds so a shrine you emptied stays empty */
    unsigned taken[BIGO_CITY_TAKEN_MAX];
    int taken_count;
} BigoCity;

/* A new city: forgets taken pickups. Of the kind its seed is, or (_kind) of one you ask for. */
void bigo_city_init(BigoCity *c, unsigned seed);
void bigo_city_init_kind(BigoCity *c, unsigned seed, int kind);
int  bigo_city_kind_of(unsigned seed);
/* what it is called: two words, its own; and what is said of its kind */
void bigo_city_name(const BigoCity *c, char *out, int size);
void bigo_city_name_of(unsigned seed, int kind, char *out, int size);      /* without a city */
const char *bigo_city_kind_label(int kind);

/* The streets. A line of the grid is one street from one end of the city to the other; axis 0: along x, in row `line`; 1: along z, in
 * column `line`. tier: 0 an alley or a green way (nobody drives there), 1 a lane, 2 a street, 3 an avenue, 4 a boulevard. */
int   bigo_street_tier(const BigoCity *c, int axis, int line);
float bigo_street_half(const BigoCity *c, int axis, int line);      /* from its middle to the kerb */
float bigo_street_walk(const BigoCity *c, int axis, int line);      /* the pavement beside it */
/* what lies between the kerbs of block (bx, bz): x0, z0, x1, z1. inner: without its pavements */
void  bigo_block_rect(const BigoCity *c, int bx, int bz, int inner, float out[4]);

/* Writes the blocks around (cbx, cbz) into lvl (which is cleared first). Returns the box count. */
int bigo_city_build(BigoCity *c, CustomLevelData *lvl, int cbx, int cbz);
/* The same, seen from (fx, fz): the window follows with some slack, and detail goes where it shows from there. */
int bigo_city_build_at(BigoCity *c, CustomLevelData *lvl, float fx, float fz);

/* The block a world position is in, and 1 if the player at (x, z) has moved far enough to build again. */
int bigo_city_block_of(const BigoCity *c, float v);
int bigo_city_needs_refresh(const BigoCity *c, float x, float z);

/* How high crossing (i, j) is. (The ground: bigo_ground.h) */
float bigo_city_intersection_y(const BigoCity *c, int i, int j);
/* The district of block (bx, bz). */
int bigo_city_district_of(const BigoCity *c, int bx, int bz);

/* Where a run starts: the middle of intersection (0, 0), on its surface. */
/* The street surface under (x, z): 1 and *y when (x, z) is on a street or a crossing, 0 inside a block. Exactly what
 * physics.h stands you on; the zombie director's floor hook. */
int bigo_city_street_y(const BigoCity *c, float x, float z, float *y);
/* the same for something that is already at height `near`: where the highway runs under a bridge there are two answers (the one above gives
 * the bridge) */
int bigo_city_floor_y(const BigoCity *c, float x, float z, float near_y, float *y);
/* the ground under (x, z) anywhere: the street, or the block's own floor (what stands on the block is not looked at) */
float bigo_city_ground_y(const BigoCity *c, float x, float z);
/* Where something on the streets at (fx, fz) should head next to reach (tx, tz): the next crossing along the street
 * grid (a Manhattan route, which never meets a terrace wall), or 0 for "go straight" (close, off the street, or on
 * the target's own street). The zombie director's route hook. */
int bigo_city_route(const BigoCity *c, float fx, float fy, float fz, float tx, float ty, float tz, float *wx, float *wz);
void bigo_city_spawn(const BigoCity *c, float *x, float *y, float *z);

/* what stands on a plot of the town's: it is built again at the next chance */
void bigo_city_house(BigoCity *c, int k, int stands);
/* Pickups: mark taken (by id) so a rebuild does not bring it back. A pump that has gone up is the same; the city is built again at the
 * next chance, without it. */
void bigo_city_take(BigoCity *c, int pickup_index);
void bigo_city_pump_gone(BigoCity *c, int pump);
int  bigo_city_was_taken(const BigoCity *c, unsigned id);

const char *bigo_city_district_name(int district);

/* The founder's building `prefab` (bigo_prefabs_gen.h), turned, scaled and stood at (cx, base, cz), appended to lvl.
 * Returns the new box count. For the tests (and NOCK one day). */
int bigo_city_stamp_prefab(CustomLevelData *lvl, int prefab, int quarter_turns, float cx, float cz, float base);

#ifdef __cplusplus
}
#endif

#endif /* SHANKPIT_BIGO_CITY_H */
