/* bigo_campus_life.h -- NEWELL UNIVERSITY (packages/world/bigo_campus.h) with people in it: students, who teaches them, who feeds them, The Men who watch
 * the vault; lifts in banks, counters, and what is worth stealing.
 *
 * Founder 2026-12-26: "basically like a university campus", "working elevators". Every seat, counter, shelf, picture and game in the plans is a place, and
 * whether somebody is on it is a matter of what it is, what time it is and a roll of its own (PARENA bigo_campus_folk_rules). Forty of those round you are
 * really there: they come through the door, find their seat, talk to whoever sits by them, get up when they are done and go somewhere else. Where you are
 * not, nobody is. Trouble is the office's (bigo_office.h): they run; a bitten one gets up again in the clothes they had on. */
#ifndef SHANKPIT_BIGO_CAMPUS_LIFE_H
#define SHANKPIT_BIGO_CAMPUS_LIFE_H
#include "../world/bigo_campus.h"
#include "citizen_avatar.h"

#define CAMPUS_FOLK 40
#define CAMPUS_WAY 48
#define CAMPUS_LIFTS 20      /* PARENA campus-lifts */
enum { CAMPUS_GONE = 0, CAMPUS_STAYS, CAMPUS_WALKS, CAMPUS_RUNS, CAMPUS_COWERS, CAMPUS_DOWN };
enum { CAMPUS_STUDENT = 0, CAMPUS_SERVES, CAMPUS_SCIENTIST, CAMPUS_GUARD };
enum { CAMPUS_AT_TABLE = 0, CAMPUS_AT_DESK, CAMPUS_AT_STOOL, CAMPUS_AT_SOFA, CAMPUS_AT_BENCH, CAMPUS_AT_HALL, CAMPUS_AT_BOOKS, CAMPUS_AT_PICTURE, CAMPUS_AT_GAME, CAMPUS_AT_LAB, CAMPUS_AT_COUNTER, CAMPUS_AT_BOARD, CAMPUS_AT_POST,
       CAMPUS_AT_BENCH_OUT, CAMPUS_AT_TABLE_OUT, CAMPUS_AT_SIGHT, CAMPUS_KINDS };
typedef struct { short h, s; int node; float u, v, y, yaw, up; unsigned char kind, sit, digit; } CampusPlace;      /* h -1: out of doors. y its floor; up: how much higher than a chair's its seat is; yaw: the campus' own */
#define CAMPUS_PLACES_MAX 3200

typedef struct {
    int state, job, place, goal; unsigned who; CitizenAvatar look;
    float u, v, y, yaw, turn;                          /* the campus' own */
    float wx, wy, wz, wyaw;                             /* the city's: where to draw them */
    float way[CAMPUS_WAY][3]; int n, at; float pace;
    unsigned until_ms, since_ms, bite_ms, down_ms, wait_ms, shot_ms, next_ms; int foe;      /* a guard: when he fired last, when he may again; whom he has in his sights: 0 nobody, -1 you, else the slot of one of the dead */
    int hp, speaks, late, fetch, cup; unsigned fetch_ms;      /* fetch: 1 + the seat they left to get a coffee from the robot; cup: they have it */
} CampusFolk;
typedef struct { float y, v, open; int to, at; unsigned left_ms; } CampusLift;      /* at: the storey it stands at, -99 on its way; open: its doors, 0..1 */
typedef struct {
    int on, minute, day; unsigned rng, look_ms, last_ms, alarm_ms, bang_ms; float bang_u, bang_v, bang_y, look_u, look_v;
    CampusFolk folk[CAMPUS_FOLK]; int here;
    CampusLift lift[CAMPUS_LIFTS]; int riding; unsigned idle_ms;          /* 1 + the one you stand in; when the next goes somewhere by itself */
    int shop, shop_place; unsigned served_ms[10], awake_ms, no_ms; int bought;      /* shop: the counter you are at (campus-shop-name), 0 none; awake_ms: until when */
    int gold, gold_at, golds; unsigned gold_bits, gold_ms;                                  /* gold_at: 1 + the stack you could take */
    unsigned eyes_ms; int watched; float watched_d;     /* when a guard last had you in his sights; 1 + the one who looks your way now, and how far off he is */
    float seal[CAMPUS_SEALS];                           /* the doors of the lab, how far open: bigo_lab.c */
    unsigned cross_ms, shot_ms; float shot_x, shot_y, shot_z; int shots, hits;      /* until when the guards are after you; the last shot of any of them */
    int quiet;                                          /* a run on tape: nobody turns */
    /* for the record */
    int came, left, sat, turned, killed, rides, meals;
} BigoCampusLife;

int  bigo_campus_places(const CampusPlace **out);
#endif
