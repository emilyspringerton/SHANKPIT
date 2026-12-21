/* race_client.h -- BEDROCK RACERS in the lobby client (race_client.c): everything a player sees, hears and presses in a
 * race the server owns.
 *
 * The race itself is the server's (shank_server --race, packages/simulation/race_director.h). This side reads
 * PACKET_RACE_STATE and draws/voices it: the HUD (position, laps, times, speedo, rev bar, gear), the start lights, the
 * lobby and results screens, the minimap, the start gantry and track posts, the rally car model, every car's engine
 * and tyres (PARENA rally_audio_rules.prn through packages/audio/engine_dsp.h). It maps the controls to the rally car
 * (stick/keys to throttle, brake, steer, handbrake, the sequential box), and runs the BEDROCK RACERS arcade cabinet in
 * the CONSTRUCT hub: F opens the race setup (mode, track, bots), START hosts a real race server + bot processes on
 * loopback (race_host.c) and the lobby joins it over UDP. main.c owns the calls; see each one below. */
#ifndef SHANKPIT_RACE_CLIENT_H
#define SHANKPIT_RACE_CLIENT_H

#include <SDL2/SDL.h>
#include "../../../packages/common/protocol.h"

/* the ground height under (x,z) in the scene being drawn (main.c's terrain/box sampler) */
void race_client_set_ground(float (*fn)(float x, float z));

/* ---- network ---- */
void race_client_on_packet(const unsigned char *buf, int len, int my_client_id, unsigned int now_ms);
int  race_client_active(unsigned int now_ms);       /* a race state arrived in the last 2 s */
int  race_client_my_buggy(void);                    /* the local player's car slot, -1 none */

/* ---- input (called from the frame's input read while racing) ---- */
/* the rally car's stick: W/S or the triggers -> fwd (throttle - brake), A/D or the left stick -> str (+ right),
   Space / pad A -> handbrake (jump), R / pad Y -> back on the track (reload) */
void race_client_drive_input(const Uint8 *keys, SDL_GameController *pad, float *fwd, float *str, int *jump, int *reload);
/* the sequential box: E or Left Shift up, Q or Left Ctrl down, the pad's bumpers -> BTN_GEAR_UP / BTN_GEAR_DOWN; the clutch: C,
   or the pad's right stick pulled back (analog) / X -> BTN_CLUTCH_MASK */
int  race_client_cmd_buttons(const Uint8 *keys, SDL_GameController *pad);

/* ---- camera: the chase camera follows the car's heading (1 = racing, yaw written) ---- */
int  race_client_chase_yaw(float *yaw);
/* the race chase camera on the drawn (extrapolated) own car: eye, aim, and the heading it settled on */
int  race_client_chase_cam(const BuggyState *b, unsigned int now_ms, float eye[3], float aim[3], float *cam_yaw_out);

/* ---- per frame ---- */
/* a rally car on a street, no race (BIG_O): its chase camera, its engine (NULL = nobody driving) */
int  race_client_street_cam(const BuggyState *b, int kmh, unsigned int now_ms, float eye[3], float aim[3], float *cam_yaw_out);
void race_client_street_audio(const BuggyState *b, int kmh);
void race_client_audio(unsigned int now_ms, float throttle_input);   /* engines, tyres, pips, chimes */
void race_client_audio_silence(void);
void race_client_draw_world(unsigned int now_ms);                     /* the start gantry, track posts */
void race_client_hud(unsigned int now_ms);                            /* the 2D race HUD (1280x720 virtual) */
/* the car model, called inside draw_buggy_entity's transform; 1 = drawn (the caller skips the buggy model) */
int  race_client_draw_car(const BuggyState *b, unsigned int now_ms);

/* ---- the cabinet (CONSTRUCT hub) and its setup menu ---- */
void race_cabinet_draw_world(unsigned int now_ms, int in_hub, float hx, float hy, float hz);
int  race_cabinet_near(void);                       /* the player is at the machine (as of the last draw) */
int  race_cabinet_use(int in_hub, float hx, float hy, float hz);   /* F key-down: opens the menu, 1 = consumed */
int  race_menu_is_open(void);
int  race_menu_key(SDL_Keycode k);                  /* 1 = consumed */
/* Android: the touch stick steps the menu (it is key state, not key events) */
void race_menu_poll(const Uint8 *keys, unsigned int now_ms);
void race_menu_hud(unsigned int now_ms);            /* the prompt + the menu, 2D */
/* the menu's START: 1 once, with the choice (RACE_MODE_*, track id, bot count, loopback port) */
int  race_menu_take_launch(int *mode, int *track, int *bots, int *port);
void race_menu_set_status(const char *msg);         /* the launcher's outcome, shown on the cabinet */

#endif
