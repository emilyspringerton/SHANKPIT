/* apps/lobby/src/bigo_taxi_draw.h -- taxi missions to look at (bigo_taxi.h has them): who waves at the kerb and the ring they stand by,
 * the ring where they are going, the signs at the corners, the waypoint that floats over the end of it, the way there on the map. */
#ifndef SHANKPIT_BIGO_TAXI_DRAW_H
#define SHANKPIT_BIGO_TAXI_DRAW_H
#include "../../../packages/simulation/bigo_run.h"
#include <SDL2/SDL_opengl.h>

void bigo_taxi_draw_world(const BigoRun *r, const BigoCity *c, unsigned now_ms);     /* inside bigo_client_draw_world */
/* 1280x720, y up. mv and pr: the world's matrices, as it was drawn */
void bigo_taxi_draw_hud(const BigoRun *r, const BigoCity *c, const GLdouble mv[16], const GLdouble pr[16], unsigned now_ms);
void bigo_taxi_draw_map(const BigoRun *r, const BigoCity *c, unsigned now_ms);       /* between gh_map_begin and gh_map_end, under the rest */
int  bigo_taxi_draw_summary(const BigoRun *r, char *out, int n);                     /* the end screen's line; 0: there is none */
/* the same marks, for others: a ring on the ground, light straight up, a stone over a head, and the waypoint over the picture (yaw: the car's, or 999) */
void bigo_mark_ring(float x, float y, float z, float rad, float tall, const float rgb[3], float a, float turn);
void bigo_mark_column(float x, float y, float z, float w, float tall, const float rgb[3], float a);
void bigo_mark_stone(float x, float y, float z, float s, float turn, const float rgb[3]);
void bigo_mark_way(const BigoCity *c, const GLdouble mv[16], const GLdouble pr[16], float x, float z, float yaw, float tx, float ty, float tz, const float rgb[3], unsigned now_ms);
#endif
