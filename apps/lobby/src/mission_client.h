/* mission_client.h -- BIG_O missions in the lobby client (mission_client.c): everything a player sees of a mission
 * the server runs (shank_server --mission, packages/simulation/mission_director.h). First mission: Act I Mission 1,
 * "Clean Up Your Math".
 *
 * It reads PACKET_MISSION_STATE and builds the level from its id (mission_maps.h -- the same level the server
 * simulates), draws the HUD (the night-shift clock, what to do next, your costume and Decorum, how many lab techs can
 * see you, the shoulder-surf and copy bars, the mission's lines, the brief and the result), the world markers (where
 * the next step is, the supervisor), the prompt at each place F works, and runs the CLEAN UP YOUR MATH cabinet in the
 * CONSTRUCT: F at it hosts shank_server --mission on loopback and the lobby joins. main.c owns the calls. */
#ifndef SHANKPIT_MISSION_CLIENT_H
#define SHANKPIT_MISSION_CLIENT_H

#include "../../../packages/common/protocol.h"
#include "../../../packages/world/level_boxes.h"

void mission_client_set_level_apply(void (*fn)(const CustomLevelData *lvl));
void mission_client_set_player_pos(int (*fn)(int pid, float *x, float *y, float *z));

void mission_client_on_packet(const unsigned char *buf, int len, int my_client_id, unsigned int now_ms);
int  mission_client_active(unsigned int now_ms);
void mission_client_reset(void);

void mission_client_draw_world(unsigned int now_ms);   /* 3D pass: the next step's beacon, the supervisor */
void mission_client_hud(unsigned int now_ms);          /* 2D pass */

/* the CONSTRUCT cabinet (beside PROTECT THE VIP's); its local host is vip_client's (one loopback server at a time) */
void mission_cabinet_draw_world(unsigned int now_ms, int in_hub, float hx, float hy, float hz);
int  mission_cabinet_use(int in_hub, float hx, float hy, float hz);
int  mission_cabinet_take_launch(int *port);
void mission_cabinet_hud(unsigned int now_ms);
void mission_cabinet_set_status(const char *msg);

#endif
