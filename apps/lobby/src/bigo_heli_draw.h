/* bigo_heli_draw.h -- The Men's helicopter (packages/simulation/bigo_heli.h), drawn: black, as they are. */
#ifndef BIGO_HELI_DRAW_H
#define BIGO_HELI_DRAW_H

#include "../../../packages/simulation/bigo_run.h"

void bigo_heli_draw(const BigoHeli *g, unsigned now_ms);      /* it, in the air, falling, or a wreck; and its missiles */
/* where its gun's fire is falling and where each missile will come down, its light, smoke and fire: after the solid things. dark: 0 noon .. 1 night */
void bigo_heli_draw_air(const BigoHeli *g, const BigoCity *c, float dark, unsigned now_ms);
/* bigo_rig_draw.c's: a lump of dust or smoke that faces you; begin once, with the view as it stands */
void bigo_puffs_begin(void);
void bigo_puff(float x, float y, float z, float s, float r, float g, float b, float a);

#endif
