/* apps/lobby/src/bigo_cozy_draw.h -- SNUGPIT, to look at: the neighbours, the garden, the bench and the pot, what lies about, what the village
 * has built; its HUD and what is open (bench, pot, counter, boards, bag). Drawing only: the mode is packages/simulation/bigo_cozy.c. */
#ifndef SHANKPIT_BIGO_COZY_DRAW_H
#define SHANKPIT_BIGO_COZY_DRAW_H
#include "../../../packages/simulation/bigo_run.h"
#include "../../../packages/world/bigo_city.h"

void bigo_cozy_draw_world(const BigoRun *r, const BigoCity *c, const ServerState *s, float hx, float hy, float hz, unsigned now_ms);
void bigo_cozy_draw_hud(const BigoRun *r, const BigoCity *c, const ServerState *s, const PlayerState *hero, unsigned now_ms);      /* between the client's begin2d and end2d */
/* what of the open menu is at (x, y), 1280x720, y up: 100 + a line of it, 50 + a page, or one of these */
enum { BIGO_COZY_AT_NOTHING = 0, BIGO_COZY_AT_DO, BIGO_COZY_AT_ALL, BIGO_COZY_AT_CLOSE };
int  bigo_cozy_menu_at(const BigoRun *r, float x, float y);
int bigo_cozy_says_at(const BigoRun *r, float x, float y, unsigned now);      /* 1..3: which of the things you could say is there, 0 none */
#endif
