/* cover.h -- taking cover, shooting from behind it, and climbing. For any body, in any mode (docs2/specs/COVER_AND_CLIMBING.md).
 *
 * Founder 2026-12-25: "can we start working on gears of war affordances? like the taking cover and climbing, shooting from behind cover etc".
 *
 * The world is only ever asked through rays (physics.h phys_solid_ray: the map's boxes, turned ones too, the ground, and whatever solid things a host
 * adds: BIG_O's parked cars), so whatever stands there is cover if it is high enough, and a car that drives off is not cover any more. Every number and
 * every choice is PARENA stdlib/shankpit/cover_rules.prn. */
#ifndef SHANKPIT_COVER_H
#define SHANKPIT_COVER_H

#include "../common/protocol.h"

/* physics.h's PhysCoverHook: one tick (16 ms) of one body, before it moves. Reads its keys (in_cover, in_jump, in_shoot, in_ability2, in_fwd, in_strafe)
 * and where it looks. 0 nothing, 1 behind something, 2 climbing. What others can see of it, and aim at, is in p->cover too (hidden, mark): whoever looks
 * for it (witness_ai.c) reads that and does not need this file */
int cover_tick(PlayerState *p, unsigned int now_ms);
void cover_let_go(PlayerState *p, unsigned int now_ms);       /* out of it, whatever it is doing */
/* a wall at p along (dx, dz), as cover: its kind (0 none), its face, its top, and how far it goes on to both sides. For the tests, and for who else
 * wants to hide */
typedef struct { int kind; float x, z, nx, nz, top, left, right; } CoverSpot;
int cover_look(const PlayerState *p, float dx, float dz, float reach, CoverSpot *out);

/* physics.h's PhysRunHook: p->in_boost held and a way to go: head down, flat out, till the breath is gone. How fast, 1 = as ever */
float cover_run(PlayerState *p, float fwd, int busy);
/* somewhere for p to hide from (tx, tz), within reach of him: witness_ai.h's WitnessHide.find */
int cover_hide(const PlayerState *p, float tx, float tz, float reach, float at[8]);

#endif
