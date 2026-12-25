/* bigo_offices.h -- an office park: a block with an office on it that people work in, and a bigger one behind it that is only a building yet.
 *
 * Founder 2026-12-25: "can we work towards a real office park with workers coming in and out of the buildings? start with a small office
 * building so we can start building up affordances and citizen actors ... almost like an aquarium where if we wanted to just watch the
 * citizens we could". So the ground floor is all glass to the street, and everything anybody does in there has a place to do it: this file
 * says where. Who does it, and when, is packages/simulation/bigo_office.h.
 *
 * Like the rest of the city a function of (seed, block). Places are in the building's own frame: x along the front, 0 at the door, to the
 * right as you stand in the street and look at it; y from the front glass in. The floor is flat, at at.oy + OFFICE_FLOOR. */
#ifndef SHANKPIT_BIGO_OFFICES_H
#define SHANKPIT_BIGO_OFFICES_H
#include "bigo_lots.h"

#define OFFICE_W 100.0f                 /* the building: from x -50 to 50 */
#define OFFICE_D 60.0f
#define OFFICE_STOREY 11.5f
#define OFFICE_FLOOR 0.1f
#define OFFICE_DESKS 6

typedef struct {
    BigoFrame at;                       /* the block's front; oy: where the building stands */
    float su, sv;                       /* the block, along the front and back from it */
    float cu, v0;                       /* the door: where x 0, y 0 is in that */
    int storeys;                        /* of the building, the ground floor counted */
    int name;                           /* PARENA office-name */
    unsigned h;
} BigoOffice;
int bigo_block_office(const BigoCity *c, int bx, int bz, BigoOffice *out);      /* 1 if the block is one */
/* a place in the building, in the world; and the other way round */
void  bigo_office_at(const BigoOffice *o, float x, float y, float *wx, float *wz);
void  bigo_office_in(const BigoOffice *o, float wx, float wz, float *x, float *y);
int   bigo_office_inside(const BigoOffice *o, float x, float y);                /* within its walls */
float bigo_office_yaw(const BigoOffice *o, float dx, float dy);                 /* degrees, 0 = +z, 90 = +x: looking along (dx, dy) of the building */

/* the car park to the right of it: how many places, and the middle of each, in the block's frame */
int   bigo_office_bays(const BigoOffice *o);
void  bigo_office_bay(const BigoOffice *o, int k, float *u, float *v);

/* where people walk: points, and which of them you can walk between in a straight line */
enum { ON_STREET_L = 0, ON_STREET, ON_STREET_R, ON_PATH, ON_DOOR, ON_LOBBY, ON_LEFT, ON_AISLE0, ON_AISLE1, ON_AISLE2, ON_LANE, ON_AISLE3, ON_AISLE4, ON_MID_L, ON_MID, ON_KITCHEN,
       ON_PASS, ON_PASS2, ON_HALL, ON_HALL2, ON_SIDE, ON_YARD, ON_YARD2, ON_CHIEF0, ON_CHIEF1, ON_CHIEF2, ON_MEET0, ON_MEET_F, ON_MEET_F2, ON_MEET_M, ON_MEET_B, ON_MEET_B2, ON_BACK, ON_ASSIST, ON_CHIEF_R, ON_FRONT, ON_PATH2, ON_BENCH, OFFICE_NODES };
extern const float OFFICE_NODE[OFFICE_NODES][2];
extern const unsigned char OFFICE_EDGE[][2]; extern const int OFFICE_EDGES;
int bigo_office_way(int from, int to, int *way, int max);                       /* the points from one to the other, both of them in it; how many */

/* the places: what there is to do there, and which way you look while you do it (dx, dy) */
enum { AT_DESK = 0, AT_DESK_SIDE, AT_RECEPTION, AT_ASSISTANT, AT_CHIEF, AT_CHIEF_VISIT, AT_GUARD, AT_GUARD_SIDE, AT_COFFEE, AT_TABLE, AT_COPIER, AT_COOLER, AT_MEETING, AT_SOFA, AT_BENCH, AT_ASK, OFFICE_PLACE_KINDS };
typedef struct { signed char kind, n, sit, node; float x, y, dx, dy; } OfficePlace;      /* n: which one of its kind. sit: on a chair */
extern const OfficePlace OFFICE_PLACE[]; extern const int OFFICE_PLACES;
int bigo_office_place(int kind, int n);                                          /* its number, -1 = none */
#endif
