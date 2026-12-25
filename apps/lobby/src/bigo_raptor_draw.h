/* bigo_raptor_draw.h -- the raptors on screen (packages/simulation/bigo_raptor.h). */
#ifndef SHANKPIT_BIGO_RAPTOR_DRAW_H
#define SHANKPIT_BIGO_RAPTOR_DRAW_H
#include "../../../packages/simulation/bigo_run.h"

int  bigo_raptors_ready(void);             /* 1: the skeleton, the skin and all thirteen clips are there */
void bigo_raptors_draw(const BigoRun *r, unsigned now_ms);
#endif
