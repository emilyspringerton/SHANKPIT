/* bigo_rig_draw.h -- BIG RIG (packages/simulation/bigo_rig.h), drawn: a semi that got up, in the enemies' ink. */
#ifndef BIGO_RIG_DRAW_H
#define BIGO_RIG_DRAW_H

#include "../../../packages/simulation/bigo_run.h"

void bigo_rig_draw(const BigoRig *g, unsigned now_ms);                              /* him, alive or a wreck */
void bigo_rig_draw_ground(const BigoRig *g, const BigoCity *c, unsigned now_ms);    /* where a foot is coming down, the ring, the gun's fire, smoke: after the solid things, blending on */
void bigo_rig_shake(const BigoRig *g, float x, float z, unsigned now_ms, float *pitch, float *roll);   /* degrees, for the camera of somebody at (x, z) */
#endif
