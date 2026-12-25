/* bigo_office.h -- the people of an office (packages/world/bigo_offices.h says where everything in it is).
 *
 * Founder 2026-12-25: "archetypes like desk worker, security, receptionist, assistant, C suite and have little interactions like sometimes a
 * worker should go up to another worker who is working and talk to them ... we want it to feel like almost like an aquarium where if we
 * wanted to just watch the citizens we could this is for story mode primarily ... theres no reason why we cant have the offices in arcade".
 *
 * They are the same people as everybody else in the street (witness_ai_person), at work. Each has a day: comes at an hour of their own, from
 * down the street or from the car park, sits down, works, and every so often gets up for coffee, for a word with somebody at their desk, to
 * copy something, to go in to the chief; goes to the ten o'clock meeting; goes out for lunch with somebody and comes back; goes home. Two
 * guards mind the doors and walk round, and one has the place to himself at night. It runs while you are near enough to see it, by the
 * city's own clock, in STORY and in ARCADE alike, and by itself: nobody has to be looking.
 *
 * When one of the dead comes near, or a gun goes off, it stops: they run for the door that is further from it, or get down behind something;
 * the guards stand and shoot. A bitten one gets up again in the clothes they had on. Every number is PARENA, folk_rules.prn. */
#ifndef SHANKPIT_BIGO_OFFICE_H
#define SHANKPIT_BIGO_OFFICE_H
#include "../world/bigo_offices.h"
#include "citizen_avatar.h"

#define BIGO_FOLK_MAX 16
#define BIGO_FOLK_WAY 26
enum { FOLK_GONE = 0, FOLK_WALKS, FOLK_DOES, FOLK_WITH /* beside somebody who walks */, FOLK_RUNS, FOLK_HIDES, FOLK_FIGHTS, FOLK_DOWN };
/* what they are on their way to do, or doing. 1..7 are PARENA's (office-next) */
enum { DO_WORK = 0, DO_COFFEE, DO_VISIT, DO_COPY, DO_COOLER, DO_CHIEF, DO_ROUND, DO_AIR, DO_CUP, DO_MEET, DO_ASK, DO_WAIT, DO_FETCH, DO_LEAVE };

typedef struct {
    int job, roll; unsigned who;        /* CITIZEN_JOB_*; what makes this one's day a little different from the next one's */
    CitizenAvatar look;
    int state, what;
    int place;                          /* OFFICE_PLACE they are at, or on their way to; -1 none */
    int with;                           /* 1 + whom they are with: talking to, walking beside, listening to */
    float x, y;                         /* in the building's frame */
    float wx, wy, wz, yaw;              /* in the world: where to draw them */
    float vx, vy, off;                  /* on their way: which way; how far to the right of the line they keep */
    float way[BIGO_FOLK_WAY][2]; int n, at;
    int node, aim;                      /* the last of the plan's points they were at; the one they are making for */
    unsigned until_ms, since_ms, wait_ms, seen_ms, bite_ms, down_ms, back_ms;
    int hp, out, lunch, visited, rounds;   /* out: at lunch, until that minute; lunch: had it today; */
    float dread_x, dread_y;             /* what they run from */
    float turn;                         /* the head, degrees to the left */
    int speaks, waves, holds;           /* for the picture. holds: BIGO_HOLDS_* (bigo_bodies.h) */
    int foe, shot;                      /* a guard: whom he is shooting at; and his gun has just gone off */
} BigoFolk;

typedef struct {
    int on, bx, bz;                     /* somebody is watching this one */
    BigoOffice plan;
    BigoFolk folk[BIGO_FOLK_MAX]; int n;
    int day, minute; unsigned rng, alarm_ms, look_ms, turn_ms, last_ms; int turn;       /* turn: whose word it is, of any two who talk */
    float bang_x, bang_z; unsigned bang_ms;                                              /* a shot you fired, and where */
    int quiet;                          /* a run on tape: they live, but nobody turns */
    int stays;                          /* the one at the front door waits for you (bigo_counsel.h), day and night */
    /* for the record (tests, the log) */
    int shots, bitten, turned, chats, meetings, lunches, coffees, came, left;
    float shot_x, shot_y, shot_z; unsigned shot_ms;
} BigoOfficeLife;

#endif
