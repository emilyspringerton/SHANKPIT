/* bigo_scientist_draw.h -- the enemy scientists on screen (packages/simulation/bigo_rivals.h). */
#ifndef SHANKPIT_BIGO_SCIENTIST_DRAW_H
#define SHANKPIT_BIGO_SCIENTIST_DRAW_H
#include "../../../packages/simulation/bigo_run.h"

int  bigo_scientist_ready(void);           /* 1: the skeleton, the skin and the clips are there */
/* one of them. heading: where he walks, degrees, (sin, cos). mark: the colour of his strain. rim: the line round him, r g b and 0 = the plain pen. 0: not drawn, somebody else has to */
int  bigo_scientist_draw(const BigoRun *r, const ServerState *s, const PlayerState *p, float heading, const float mark[3], const float rim[4], unsigned now_ms);
/* one who works at the university and wants nothing from you. slot: which of them (0..39); pace: how fast he goes, units a second; talk: he explains something */
int  bigo_scientist_stands(int slot, float x, float y, float z, float heading, float pace, int talk, float look, unsigned now_ms);
#endif
