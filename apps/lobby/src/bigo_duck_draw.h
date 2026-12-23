/* bigo_duck_draw.h -- BIG_O's raid boss on screen (packages/simulation/bigo_duck.h): THE DUCK himself (REDGARDEN's model,
 * packages/render/hero_bodies.c, three times the size), the eggs, the babies, his smoke, what he is about to do written on the
 * ground, and the chair with the katana. */
#ifndef SHANKPIT_BIGO_DUCK_DRAW_H
#define SHANKPIT_BIGO_DUCK_DRAW_H
#include "../../../packages/simulation/bigo_run.h"

void bigo_duck_draw(const BigoRun *r, float hx, float hy, float hz, unsigned now_ms);
/* a baby dragon, in the world: `id` keeps two of them out of step. throat: 0..1, about to breathe */
void bigo_whelp_draw(int id, float x, float y, float z, float yaw, float scale, float pace, float throat, int dead, const float rim[4], unsigned now_ms);
int  bigo_duck_throat_permille(const BigoRun *r, int slot, unsigned now_ms);
void bigo_blade_rgb(int blade, float *r, float *g, float *b);   /* the light in a legendary katana's edge */
#endif
