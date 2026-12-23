/* apps/lobby/src/hero_client.h -- the eight heroes (packages/render/hero_bodies.h, shared with REDGARDEN) in this engine's GL:
 * in the world as skins (main.c, SKIN_HERO_*), on APOCALYPSE_CITY's pick screen, and as the faces on the match HUD. */
#ifndef SHANKPIT_HERO_CLIENT_H
#define SHANKPIT_HERO_CLIENT_H
#include "../../../packages/render/hero_bodies.h"

/* body space is the current matrix. yaw: how far the body is turned (degrees), for the light. rim[3] = 0: no outline.
 * hand: the gun hand (glMultMatrixf), may be NULL */
void hero_client_draw(int hero, const HeroPose *p, float yaw, float light, const float rim[4], float hand[16]);

/* how thick the outline is, in body units (0.13): a body drawn three times the size wants less. Put it back */
void hero_client_rim(float w);

/* on the 1280x720 HUD: a face in a circle, and a whole figure standing at x, y, h pixels tall for a 7 unit body */
void hero_client_portrait(int hero, float x, float y, float r, const float team[3], unsigned now_ms, int dead);
void hero_client_figure(int hero, float x, float y, float h, const float team[3], unsigned now_ms);
#endif
