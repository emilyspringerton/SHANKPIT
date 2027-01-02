/* bigo_town_run.h -- COZYTOWN's town with you in it: where its people are to be seen, and what you can do there. The town itself is bigo_town.h. */
#ifndef SHANKPIT_BIGO_TOWN_RUN_H
#define SHANKPIT_BIGO_TOWN_RUN_H
#include "bigo_town.h"
#include "../world/bigo_isles.h"

#define TOWN_WAY 12
#define TOWN_SPEAKS 100      /* BigoCozy.speaker: this and who, for one of the town's */
typedef struct {
    float x, y, z, yaw, v, turn;
    float way[TOWN_WAY][2]; int n, at, s0, s1;      /* the way there; its points s0..s1 are in the street, where one may think again */
    int site, act, hid, in;                         /* where it ends and what for; hid: upstairs; in: under a roof */
    int talks; unsigned talk_till;                  /* 1 + whom they have their face to */
} TownBody;
typedef struct {
    BigoTown t; BigoIsle q; int has;                /* q: the island it is on */
    TownBody body[TOWN_FOLK]; int there, minute;    /* there: they are to be seen; minute: the clock, when it last looked */
    int bed;                                        /* where you wake: 0 on the haven, 1 at the inn, 2 in your own house */
    int lesson, lesson_n;                           /* which of the first things you are at; how many of it */
    int sail; unsigned sail_ms;                     /* the ferry: 1 to the town, 2 home; since when */
    int seen;                                       /* the last thing overheard */
} BigoTownRun;
#endif
