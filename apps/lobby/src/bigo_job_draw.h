/* apps/lobby/src/bigo_job_draw.h -- STORY's missions on screen (packages/simulation/bigo_job.h): who waits and what marks her, the way to the
 * door on the map and over the picture, what is said, how it ended. The door itself is city_door.h. bigo_client.c calls these. */
#ifndef SHANKPIT_BIGO_JOB_DRAW_H
#define SHANKPIT_BIGO_JOB_DRAW_H
#include <SDL2/SDL_opengl.h>
#include "../../../packages/simulation/bigo_run.h"

void bigo_job_draw_world(const BigoRun *r, const BigoCity *c, unsigned now_ms);
void bigo_job_draw_map(const BigoRun *r, const BigoCity *c, unsigned now_ms);                                  /* between gh_map_begin and gh_map_end */
void bigo_job_draw_hud(const BigoRun *r, const BigoCity *c, const GLdouble mv[16], const GLdouble pr[16], unsigned now_ms);
int  bigo_job_case(const BigoRun *r);                                                                          /* 1: there is a case in your hand, and Q looks into it */
const char *bigo_job_todo(const BigoRun *r, const char **title);                                               /* for the tracker; NULL: nothing */
#endif
