/* bigo_squad_draw.h -- what The Men throw, and where it will go off; the red light one of them has on you (packages/simulation/bigo_squad.h). */
#ifndef BIGO_SQUAD_DRAW_H
#define BIGO_SQUAD_DRAW_H

#include "../../../packages/simulation/bigo_run.h"

void bigo_squad_draw(const BigoRun *r, const ServerState *s, const BigoCity *c, unsigned now_ms);
/* bigo_rig_draw.c's: a ring on the ground from r0 to r1, h0 and h1 above it, fading from a0 to a1 */
void bigo_ground_band(const BigoCity *c, float x, float z, float y, float r0, float r1, float h0, float h1, float r, float g, float b, float a0, float a1);

#endif
