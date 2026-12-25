/* apps/lobby/src/bigo_counsel_draw.h -- STORY's second mission on screen (packages/simulation/bigo_counsel.h): GUNN wherever he is with you, his
 * marks (eggshell white: nobody else's are), the way to the noodle shop, his bowl, and what he writes when it is done. By bigo_job_draw.c */
#ifndef SHANKPIT_BIGO_COUNSEL_DRAW_H
#define SHANKPIT_BIGO_COUNSEL_DRAW_H
#include "../../../packages/simulation/bigo_run.h"
#include <SDL2/SDL_opengl.h>

extern const float bigo_counsel_ink[3];
void bigo_counsel_draw_world(const BigoRun *r, unsigned now_ms);
void bigo_counsel_draw_map(const BigoRun *r, const BigoCity *c, unsigned now_ms);
void bigo_counsel_draw_hud(const BigoRun *r, const BigoCity *c, const GLdouble mv[16], const GLdouble pr[16], unsigned now_ms);
const char *bigo_counsel_letter(const BigoRun *r);                                   /* what he has written; NULL: nothing yet */
#endif
