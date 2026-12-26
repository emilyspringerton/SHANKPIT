/* bigo_shark_draw.h -- the tigersharks on screen (packages/simulation/bigo_shark.h). */
#ifndef SHANKPIT_BIGO_SHARK_DRAW_H
#define SHANKPIT_BIGO_SHARK_DRAW_H
#include "../../../packages/simulation/bigo_run.h"

int  bigo_sharks_ready(void);                               /* 1: the skeleton, the skin and the clips are there */
/* with the camera's matrix set; it leaves GL as it found it */
void bigo_sharks_draw(const BigoRun *r, unsigned now_ms);
/* the ring where one will come down: see-through, so after everything solid */
void bigo_sharks_draw_ground(const BigoRun *r, unsigned now_ms);
/* the water a fin cuts: after the sea */
void bigo_sharks_draw_wake(const BigoRun *r, const BigoCity *c);
/* one behind glass, at the university: it swims there, whoever looks */
void bigo_shark_swims(float x, float y, float z, float yaw, float lean, float speed, unsigned now_ms);
#endif
