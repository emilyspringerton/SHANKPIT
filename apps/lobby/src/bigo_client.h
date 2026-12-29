/* apps/lobby/src/bigo_client.h -- BIG_O on screen: the run's effects and pickups in the world, its HUD (clock, kills,
 * XP, Flow, the backpack's loadout), the Clone Vat's zombies, the draft / offer / death screens, and the BIG_O machine in the CONSTRUCT hub.
 * The run itself is packages/simulation/bigo_run.c and the city packages/world/bigo_city.c; main.c owns the glue
 * (lobby_start_bigo_mode, the per-frame tick, the keys). */
#ifndef SHANKPIT_BIGO_CLIENT_H
#define SHANKPIT_BIGO_CLIENT_H

#include "../../../packages/simulation/bigo_run.h"

/* how much higher the ground is at (x, z) than at (cx, cz): what lies on a hill lies aslant. 0 with no city */
float bigo_client_lie(float x, float z, float cx, float cz);
void bigo_client_state(const ServerState *s);      /* the bodies, for what is drawn from one of them: once a frame, before the world */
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
extern int bigo_client_unread;              /* messages on your phone that you have not read (main.c says) */
extern const char *bigo_client_shield_note;
extern unsigned bigo_client_scent_ms;
extern int bigo_client_touch;             /* 1: fingers, not keys; 2: and a run is being watched, there is nothing to press */
int bigo_client_choices(const BigoRun *r, int *keys, int most, int *at);      /* what bigo_client_choice_at can say, in order, for a controller; and in a lift its storeys. at: where you are */
extern int bigo_client_can_watch;         /* the run that has just ended is on tape: V plays it */
extern int bigo_client_key_held;          /* the key of what a finger is on ('1', 'q'), 0 none */

/* What is drawn at this place on the 1280x720 screen (y up), by its key ('1', 'q', 27 is Escape), 0 none: a card or a button of the
   end screen; Q, E or G over the bar while you play. */
int bigo_client_choice_at(const BigoRun *r, float x, float y);
int bigo_client_key_at(const BigoRun *r, float x, float y);
#endif
