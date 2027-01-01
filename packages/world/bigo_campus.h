/* bigo_campus.h -- NEWELL UNIVERSITY, the campus in BIG_O's cities: where it lies, what stands on it, what you bump into.
 *
 * Founder 2026-12-26: "we want a science center GF already implemented it but you can make it even better more art, more dining facilities, coffee
 * shops, basically like a university campus". One patch of the city, three blocks by three: a science tower round a court, a library, a refectory, a
 * hall of life, an observatory, a house of the arts, a students' union, two kiosks, a lawn in the middle of them, a lake and a bridge before the
 * gate. The two streets each way through it are walks. docs2/specs/BIGO_NEWELL_UNIVERSITY.md is the whole of it.
 *
 * Inside, every storey is a plan of letters (PARENA stdlib/shankpit/bigo_campus_plans.prn, a letter a cell of 4 x 4 units) and everything else follows
 * from the letters: the boxes here, the rooms drawn in apps/lobby/src/campus_*.h, who sits where in packages/simulation/bigo_campus_life.c.
 *
 * Its own coordinates: u to the east, v to the south, 0..624 from its north-west corner, y from its ground up. In a city it may lie any way round
 * (`turn`), so that the gate looks at where you come from. No GL. */
#ifndef SHANKPIT_BIGO_CAMPUS_H
#define SHANKPIT_BIGO_CAMPUS_H
#include "bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CAMPUS_CELL 4.0f
#define CAMPUS_N 156
#define CAMPUS_SIZE 624.0f
#define CAMPUS_STOREY 14.0f
#define CAMPUS_SLAB 1.0f                 /* how thick a floor is; its top is the storey's level */
#define CAMPUS_W 40                      /* no house is wider or deeper, in cells */
#define CAMPUS_WALL 1.0f
#define CAMPUS_DOOR 9.2f
#define CAMPUS_HOUSES_MAX 12
#define CAMPUS_SEALS 5                   /* doors that are shut (PARENA lab-doors) */
#define CAMPUS_BELOW 5                    /* storeys below the ground, at most: the vault is -1, the laboratory under it goes on to -5 */
#define CAMPUS_STOREYS (CAMPUS_BELOW + 10) /* and with those above it: storey s is number s + CAMPUS_BELOW */
enum { CAMPUS_HELIX = 0, CAMPUS_LIBRARY, CAMPUS_REFECTORY, CAMPUS_LIFE, CAMPUS_OBSERVATORY, CAMPUS_ARTS, CAMPUS_UNION, CAMPUS_KIOSK, CAMPUS_ICE };

typedef struct { unsigned key; int is, cx, cz, turn; float x0, z0; } BigoCampus;      /* its patch; which way round; its corner that is nearest -x -z */
typedef struct { int i, j, w, d, lo, hi, front; float u0, v0, u1, v1; const char *name; } CampusHouse;

/* the city's, or NULL: it has none */
const BigoCampus *bigo_campus(const BigoCity *c);
/* is block (bx, bz) one of its nine? */
int   bigo_campus_block(const BigoCity *c, int bx, int bz);
/* is the street from crossing (i, j) along x (axis 0) or z (axis 1) one of its walks? */
int   bigo_campus_mall(const BigoCity *c, int axis, int i, int j);
/* how high its ground is */
float bigo_campus_y(const BigoCity *c);
void  bigo_campus_at(const BigoCampus *q, float u, float v, float *x, float *z);
void  bigo_campus_uv(const BigoCampus *q, float x, float z, float *u, float *v);
/* a heading, degrees, that is `own` in its coordinates (0 = +v, 90 = +u: sin, cos) in the city's, and back */
float bigo_campus_turn(const BigoCampus *q, float own);
/* how far below the ground is dug there: the vault, the lake; for the ground's own posts (bigo_ground.c) */
float bigo_campus_dug(const BigoCampus *q, float x, float z);

int   bigo_campus_houses(void);
const CampusHouse *bigo_campus_house(int h);
/* the letter of a cell; ' ' outside */
char  bigo_campus_cell(int h, int s, int i, int j);
/* where (u, v, y) is: the house, or -1; its storey and cell */
int   bigo_campus_in(float u, float v, float y, int *s, int *i, int *j);
/* the nearest house to (u, v) that is no further than `within`, or -1; how far */
int   bigo_campus_near(float u, float v, float within, float *dist);

/* ---- what a plan comes to ---- all in cells and units of the house's own corner */
typedef struct { char what; unsigned char axis, outer; float at, a0, a1; short i, j, n; } CampusWall;      /* axis 0: along u, at v = at, from a0 to a1; i, j its first cell, n cells */
#define CAMPUS_WALLS_MAX 700
int   bigo_campus_walls(int h, int s, CampusWall *out, int max);
typedef struct { char what; unsigned char i, j, w, d, face; } CampusThing;      /* w x d cells of the same; face: 0 it looks +v, 1 +u, 2 -v, 3 -u */
#define CAMPUS_THINGS_MAX 700
int   bigo_campus_things(int h, int s, CampusThing *out, int max);
typedef struct { unsigned char i, j, w, d; } CampusRect;
/* the floor of a storey as rectangles (without its holes); and its holes' edges that want a rail, as walls of what 'r' */
int   bigo_campus_floor(int h, int s, CampusRect *out, int max);
int   bigo_campus_rails(int h, int s, CampusWall *out, int max);
/* how high a thing is that you bump into, how far in from its cells it keeps; 0 you do not */
float bigo_campus_thing_box(char what, float *inset, float *foot);
/* the aquariums: u0 .. v1 on the campus, from y0 up to y1; round: a drum as wide as that; gap: a way leads through it along u, from g0 to g1, under a glass arch CAMPUS_ARCH high */
#define CAMPUS_ARCH 9.4f
#define CAMPUS_TANKS 4
typedef struct { int h, round, gap, live; float u0, v0, u1, v1, y0, y1, g0, g1; } CampusTank;
int   bigo_campus_tanks(const CampusTank **out);
int   bigo_campus_is_floor(char c);                   /* can one stand on it */
int   bigo_campus_picture(int h, int s, int i, int j);       /* which of the pictures hangs there (campus-picture-name) */
int   bigo_campus_blocks(int h, int s, int i, int j);  /* nobody walks through that cell */

/* ---- out of doors ---- */
enum { CAMPUS_OUT_TREE = 0, CAMPUS_OUT_LAMP, CAMPUS_OUT_BENCH, CAMPUS_OUT_STATUE, CAMPUS_OUT_HEDGE, CAMPUS_OUT_TABLE, CAMPUS_OUT_RAPTOR, CAMPUS_OUT_FOUNTAIN, CAMPUS_OUT_SIGN, CAMPUS_OUT_COLUMN, CAMPUS_OUT_BIKES };
typedef struct { unsigned char what, n; short face; float u, v, w, d; } CampusOut;      /* n: which of its kind; w, d: its size for what has one */
#define CAMPUS_OUT_MAX 420
int   bigo_campus_out(const CampusOut **out);

/* what the last build of the level has of it: the panes of storey s of house h are boxes (they can be shot out), and nobody else need draw them */
int   bigo_campus_open(int h, int s);

/* has the player gone up or down a storey since the last build? Then it is built again (the host: next to bigo_city_needs_refresh) */
int   bigo_campus_needs(const BigoCity *c, float x, float y, float z);

/* ---- ways ---- bigo_campus_nav.c. A node is a cell of a storey; the ground's go on out of doors, to the edge of it all */
typedef struct { int target, nodes; unsigned short *dist; int part; } CampusFlow;          /* how far every node is from the target: a wave from it. part: it stopped early, and knows only the nearer ones */
int   bigo_campus_nodes(void);
int   bigo_campus_node(float u, float v, float y);              /* the one you are at, or right next to; -1 there is none */
void  bigo_campus_node_at(int node, float *u, float *v, float *y);
int   bigo_campus_node_of(int h, int s, int i, int j);          /* a cell of a house; -1 nobody stands there */
void  bigo_campus_flow(CampusFlow *f, int target);              /* (allocates its field the first time) */
void  bigo_campus_flow_to(CampusFlow *f, int target, int from); /* the same, but no further than `from`: enough to get from there to the target, and a tenth of the work when it is near */
int   bigo_campus_next(const CampusFlow *f, int node);          /* the neighbour that is nearer; the node itself when it is there, or there is no way */
int   bigo_campus_far(const CampusFlow *f, int node);           /* steps, or 65535 */
int   bigo_campus_looks(float u0, float v0, float u1, float v1, float y);      /* somebody on the storey at height y at the one sees somebody at the other: no wall, window or shelf between them */
int   bigo_campus_hides(float u0, float v0, float u1, float v1, float y, int low);      /* and the same, about what stands on the floor there: tall things, and low ones if he keeps low */
void  bigo_campus_shut(int h, int s, int i, int j, int slot, int shut);      /* cell (i, j), a door, is shut (or not): bigo_lab.c */
int   bigo_campus_sees(int a, int b);                           /* straight from one to the other over open floor, same storey, no stairs */
/* bigo_city_route's part of it, in the city's own places: 1 and where to go next, 0 straight on, -1 it is not for the university to say. ty 1e9: on the floor of whoever asks */
int   bigo_campus_route(const BigoCity *c, float fx, float fy, float fz, float tx, float ty, float tz, float *wx, float *wz);
#ifdef __cplusplus
}
#endif
#endif
