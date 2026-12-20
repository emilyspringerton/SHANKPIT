/* vip_client.h -- PROTECT THE VIP in the lobby client (vip_client.c): everything a player sees of a match the server
 * owns (shank_server --vip, packages/simulation/vip_director.h).
 *
 * It reads PACKET_VIP_STATE and builds the map from its id (vip_maps.h -- the same level the server simulates), draws
 * the HUD (score, round, clock, your role, the VIP's health, the extraction bar, who is standing, the banners, the
 * results and the MVP), the world markers (the extraction beacons, the VIP's gold marker, planted charges with their
 * fuses), holds the stick still in the freeze, and runs the PROTECT THE VIP cabinet in the CONSTRUCT hub: F at the
 * machine hosts a real shank_server --vip on loopback (bots fill the other eleven seats) and the lobby joins it over
 * UDP. main.c owns the calls. */
#ifndef SHANKPIT_VIP_CLIENT_H
#define SHANKPIT_VIP_CLIENT_H

#include "../../../packages/common/protocol.h"
#include "../../../packages/world/level_boxes.h"

/* ---- hooks main.c installs ---- */
/* put a level into the world (the client's level_boxes_apply_to_physics + scene load) */
void vip_client_set_level_apply(void (*fn)(const CustomLevelData *lvl));
/* where a player is (drawn position), 0 if unknown */
void vip_client_set_player_pos(int (*fn)(int pid, float *x, float *y, float *z));
/* clear line of sight between two points in the current scene (main.c's trace) */
void vip_client_set_los(int (*fn)(float x0, float y0, float z0, float x1, float y1, float z1));

/* ---- network ---- */
void vip_client_on_packet(const unsigned char *buf, int len, int my_client_id, unsigned int now_ms);
int  vip_client_active(unsigned int now_ms);          /* a VIP state arrived in the last 2 s */
void vip_client_reset(void);                          /* leaving the server */

/* ---- input: the freeze and the breaks between rounds hold the stick still ---- */
void vip_client_filter_input(unsigned int now_ms, float *fwd, float *str, int *jump, int *shoot);

/* ---- per frame ---- */
void vip_client_draw_world(unsigned int now_ms);      /* in the 3D pass: beacons, the VIP marker, charges */
void vip_client_hud(unsigned int now_ms, int show_board);   /* in the 2D pass; show_board = Tab held */

/* ---- the CONSTRUCT cabinet ---- */
void vip_cabinet_draw_world(unsigned int now_ms, int in_hub, float hx, float hy, float hz);
int  vip_cabinet_use(int in_hub, float hx, float hy, float hz);   /* F at the machine: 1 = a launch is queued */
int  vip_cabinet_take_launch(int *port);                         /* main.c: 1 once, after a use */
void vip_cabinet_hud(unsigned int now_ms);                       /* the prompt at the machine */
void vip_cabinet_set_status(const char *msg);

/* ---- the local host: shank_server --vip on loopback ---- */
int  vip_host_start(const char *server_bin, int port, char *err, int errsz);
int  vip_host_start_mode(const char *server_bin, int port, const char *flag, char *err, int errsz);   /* --vip, --mission */
int  vip_host_running(void);
void vip_host_stop(void);

#endif
