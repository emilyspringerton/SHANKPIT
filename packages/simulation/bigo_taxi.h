/* bigo_taxi.h -- taxi missions in BIG_O's streets.
 *
 * Founder 2026-12-24: "add Taxi missions just like crazy taxi citizens should flag you down with a rircle green red or yellow green is
 * far red is cloase fast missions when they get in your car it shows you directions on your mini map and via a floating waypoint
 * indicator".
 *
 * Citizens wait at the kerb, each in a ring whose colour says how far they are going. Stop a car in it and they jump in; the clock runs;
 * stop in the ring where they are going and they pay XP, Flow and score, more for a quick one, for a real taxi and for not having lost
 * one lately. They are the run's own (not players, not witness_ai's): nothing hunts them and a car cannot hit them. The clock is only
 * ever run down by the tick, so it waits while you choose a card. Every number is PARENA taxi_rules.prn. */
#ifndef SHANKPIT_BIGO_TAXI_H
#define SHANKPIT_BIGO_TAXI_H

#include "../world/bigo_city.h"

#define BIGO_FARES_MAX 10
#define BIGO_TAXI_RESTS 12
enum { BIGO_FARE_NONE = 0, BIGO_FARE_WAITS, BIGO_FARE_BOARDS, BIGO_FARE_RIDES, BIGO_FARE_LEAVES };
enum { BIGO_TAXI_PAID = 1, BIGO_TAXI_LATE, BIGO_TAXI_LOST };          /* how the last one ended */
typedef struct {
    int state;                         /* BIGO_FARE_* */
    int tier;                          /* 1 red, close; 2 yellow; 3 green, far */
    int look;                          /* who it is (witness_ai_person) */
    int glad;                          /* LEAVES: they waved, or they shook a fist */
    unsigned street;                   /* the street they stand in */
    float stand_x, stand_y, stand_z;   /* at the kerb */
    float ring_x, ring_z;              /* the ring's middle, out in the lane; its height is stand_y */
    float x, y, z, yaw;                /* where they are now */
    float back;                        /* 0..1: how far they have jumped back from a car */
    float to_x, to_y, to_z;            /* the ring where they are going */
    int metres;                        /* there, along the streets */
    int ms;                            /* in this state so far */
} BigoFare;

typedef struct {
    BigoFare fare[BIGO_FARES_MAX];
    int riding;                        /* 1 + the fare in the car (or getting in), 0 nobody */
    int car;                           /* the car they are in */
    int left_ms, all_ms;               /* the clock */
    int at_wheel;                      /* you are driving, and this is where: for the map and the waypoint */
    int kind;                          /* ...what (street_car_rules.prn) */
    int kmh;
    float x, y, z, yaw;
    int done, streak, best_streak, late, lost, xp, score;     /* this run's */
    int last, last_xp, last_mood, last_ago;                    /* how the last one ended: BIGO_TAXI_*, and how long ago (ms; it waits for a card) */
    int next_ms;                       /* until the next one steps out */
    int frights, look_ms;              /* how many ran from the dead instead; until they look round for some */
    int opened;                        /* the first has been put near the start */
    unsigned rng;
    unsigned rest[BIGO_TAXI_RESTS]; int rest_ms[BIGO_TAXI_RESTS], rest_head;
} BigoTaxi;

/* the shortest way along the streets from (x, z) to (tx, tz), its corners and then the end; how many points (at most max). yaw is the
 * way the car points, for which way round a tie is taken: anything over 360 if nobody cares. *metres (NULL is fine): how far it is */
#define BIGO_TAXI_WAY 8
int bigo_taxi_way(const BigoCity *c, float x, float z, float yaw, float tx, float tz, float *px, float *pz, int max, int *metres);

#endif
