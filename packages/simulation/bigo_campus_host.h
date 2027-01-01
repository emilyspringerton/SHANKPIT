/* bigo_campus_host.h -- what bigo_campus_life.c (the campus, its lifts, whoever fills a seat) and bigo_campus_minds.c (the students who are somebody) share. */
#ifndef SHANKPIT_BIGO_CAMPUS_HOST_H
#define SHANKPIT_BIGO_CAMPUS_HOST_H
#include "bigo_run.h"

typedef struct { float u, v, y, fu, fv; int h, s; } CampusYou;      /* where you are, which way you look, in which house and on which storey */
typedef struct { int h, gate, bank; float u, v; } CampusShaft;

/* bigo_campus_life.c */
unsigned campus_mix(unsigned a, unsigned k);
float campus_wrap(float a);
const CampusShaft *campus_shaft(int k);
void  campus_born(CampusFolk *f, unsigned who, int job, unsigned now);
int   campus_sent(CampusFolk *f, int node);                       /* on their way to a node, as far as CAMPUS_WAY goes; 0 there is no way */
int   campus_walks(CampusFolk *f, float speed, float dt);         /* 1: at its end */
void  campus_turns(CampusFolk *f, float want, float dt);          /* like somebody with a neck */
int   campus_seen_from(const CampusYou *y, int h, int s);         /* could you be looking at that storey now */
/* bigo_campus_minds.c */
void  campus_human(BigoCampusLife *o, CampusFolk *f, const CampusYou *y, int you_pct, int away_pct, float *look, unsigned now);      /* where the head goes by itself, and when they stop for a moment (hm.still_ms) */
void  campus_sides(BigoCampusLife *o, const CampusYou *y, float dt);      /* everybody who walks: round each other */
void  campus_minds_lifts(BigoCampusLife *o, const CampusYou *y, int riders[CAMPUS_LIFTS], int moving[CAMPUS_LIFTS], unsigned now);      /* who is in which, who is stepping in or out; and where they want it to go */
void  campus_minds_tick(BigoRun *r, const CampusYou *y, unsigned now, float dt);
#endif
