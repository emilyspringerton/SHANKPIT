/* apps/lobby/src/bigo_client.h -- BIG_O on screen: the run's effects and pickups in the world, its HUD (clock, kills,
 * XP, Flow, the backpack's loadout), the Clone Vat's zombies, the draft / offer / death screens, and the BIG_O machine in the CONSTRUCT hub.
 * The run itself is packages/simulation/bigo_run.c and the city packages/world/bigo_city.c; main.c owns the glue
 * (lobby_start_bigo_mode, the per-frame tick, the keys). */
#ifndef SHANKPIT_BIGO_CLIENT_H
#define SHANKPIT_BIGO_CLIENT_H

#include "../../../packages/simulation/bigo_run.h"

void bigo_client_draw_world(const BigoRun *r, const BigoCity *c, float hx, float hy, float hz, unsigned now_ms);
void bigo_client_car_hud(const BigoRun *r, const ServerState *s, unsigned now_ms);   /* the speedo and the hull, or "F DRIVE" */
void bigo_client_strain_rgb(int strain, float *r, float *g, float *b);
void bigo_client_hud(const BigoRun *r, const BigoCity *c, const ServerState *s, const PlayerState *hero, unsigned now_ms);

/* the machine in the hub, beside the TYLER cabinet: F starts a run through `launch` */
void bigo_cabinet_set_launch(int (*launch)(void));
void bigo_cabinet_draw_world(unsigned now_ms, int in_hub, float hx, float hy, float hz);
int  bigo_cabinet_use(int in_hub, float hx, float hy, float hz);
void bigo_cabinet_hud(void);

/* the host fills these each frame for the portrait and the buttons */
extern const char *bigo_client_shield_note;
extern unsigned bigo_client_scent_ms;
extern int bigo_client_touch;             /* 1: fingers, not keys */
extern int bigo_client_card_held;         /* the card a finger is on, 1.., 0 none */

int bigo_client_card_at(const BigoRun *r, float x, float y);   /* the card at this place on the 1280x720 screen (y up), 1.., 0 none or no cards */
#endif
