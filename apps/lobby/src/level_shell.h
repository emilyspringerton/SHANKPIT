/* apps/lobby/src/level_shell.h -- the lobby's level shell: SDL events in, one GL quad out (T0 step 4,
 * docs/T0_LEVEL_WASM_CONTRACT.md). Founder real-time 2026-11-08: "Boot the SHANKPIT world plus BRAWLPIT as WASM,
 * BRAWLPIT in the foreground. Shift+M toggles to the world view and pauses BRAWLPIT." Since 2026-12-22 it boots
 * minimized instead ("can we start with brawlpit minimized"): loaded, suspended behind the world, Shift+M opens it.
 *
 * Everything that happens to the level -- load, the Shift+M / Shift+X chords, the pause on hide, close, reload,
 * traps, the fixed step, the lifecycle rows in REFLUX -- is packages/wasm_host/level_host (no SDL, tested
 * headless), and every decision in it is the PARENA level manager. This file only turns SDL events into
 * level_host calls, uploads the framebuffer to a texture, and draws it, or the world-view hint.
 *
 * main.c calls, in game states only (the lobby menu never shows a level):
 *   level_shell_event()  first thing in the game-state event branch: 1 = consumed, skip the world's handling
 *   level_shell_frame()  once per frame, before the world reads its own input
 *   level_shell_draw()   last thing before SDL_GL_SwapWindow: the level over the world, or the banner
 *   level_shell_world_input() the world reads keyboard, mouse and pad and grabs the mouse only while 1
 * Ctrl+Shift+J (Cmd+Option+J on macOS) opens the level's PARENA source in EDITOR.GAME's overlay over the world
 * (dev boxes: it needs ../PARENA); Escape closes it, back into the level. */
#ifndef SHANKPIT_LEVEL_SHELL_H
#define SHANKPIT_LEVEL_SHELL_H

#include <SDL2/SDL.h>

/* the world's letterboxed 1280x720 viewport (main.c g_vp_* / g_win_*), for pointer mapping */
typedef struct {
    int vp_x, vp_y, vp_w, vp_h;
    int win_w, win_h;
} level_shell_view;

/* boot_level = 1: BRAWLPIT loads on the first game frame, minimized behind the world (the default);
 * 0: nothing loaded until Shift+M (--no-level). */
void level_shell_init(int boot_level, unsigned int seed);

/* text_focus = chat, the orb, a phone text app, a lobby text field or the editor overlay has the keyboard. */
int level_shell_event(const SDL_Event *e, int text_focus, const level_shell_view *v);

void level_shell_frame(double frame_seconds);
/* v: the same viewport the events were mapped through (the level fills its letterbox, bars black) */
/* 1: a match has the top of the screen: no "SHIFT+M" line (the keys still work) */
void level_shell_quiet(int on);
void level_shell_draw(const level_shell_view *v);
/* the game is leaving the world for its menu (net drop, Esc): the level steps back (LEVEL_HIDDEN, blur), the
 * source overlay closes -- PARENA lm-cmd-suspend */
void level_shell_leave_world(void);
int level_shell_owns_input(void);
/* 1 = the world reads its own keys, mouse and pad and may grab the mouse: nothing (no level, no source
 * overlay) is in front of it (PARENA lm-world-input). main.c gates every polled input and mouse grab on this. */
int level_shell_world_input(void);
int level_shell_rejected_dispatches(void);  /* the level's dispatches the REFLUX bridge refused */
void level_shell_shutdown(void);

/* the CONSTRUCT hub's arcade cabinet (arcade_cabinet.c, PARENA lm-arcade-*; BACKLOG SECTION 638): the manager state
 * (lm_st_*; NONE before init), whether the level is down because its load (or its run) failed -- the
 * LEVEL_LOAD_FAILED path: state NONE and the host holds a reason -- that reason, and a command from the machine
 * (lm_cmd_arcade_play / lm_cmd_arcade_enter) run through the same transition path as the chords. */
int level_shell_state(void);
int level_shell_load_failed(void);
const char *level_shell_message(void);
void level_shell_arcade_command(int cmd);

/* The levels the shell hosts, one at a time in the same slot. BRAWLPIT boots by default, minimized; the lab's FOREST GATE
 * opens the forest (quest bigo.200). */
enum { LS_LEVEL_BRAWLPIT = 0, LS_LEVEL_FOREST = 1,
       LS_LEVEL_SHANKPIT460, LS_LEVEL_BEDROCK_RACERS, LS_LEVEL_GF_ARCADE, /* the cabinets in the city's arcade (city_arcade.h) */
       LS_LEVEL_COUNT };
const char *level_shell_name(int which);
void level_shell_say(const char *text); /* a line for a few seconds, over the level or the world */
/* Bring `which` to the front: another level in the slot is closed first (LEVEL_CLOSED), then `which` loads
 * (LEVEL_LOADED, LEVEL_SHOWN). Already there and suspended: it resumes. 1 = it is (or is becoming) the front. */
int level_shell_open(int which);
int level_shell_current(void); /* LS_LEVEL_* in the slot */

/* Thumbs on the glass (android_touch.c). What a game wants of them is its own to say (PARENA stdlib/arcade/cab_level.prn level-touch):
 * playing: the stick and the buttons are up (else a tap is a click); role: what FIRE..RELOAD is there, a pad's button or a key and the sign on
 * it, -1 nothing; key_at: the SDL key of what is drawn at this pixel of the window, 0 none. thumbs: once a frame, before level_shell_frame, a
 * pad's seven numbers; NULL: there are none. turn: a drag's. key: the DOM code of a role that is one */
int level_shell_touch_playing(void);
int level_shell_touch_role(int region);
int level_shell_touch_key_at(int px, int py);
void level_shell_touch_thumbs(const int32_t v[7]);
void level_shell_touch_turn(int dx, int dy);
void level_shell_touch_key(int code, int down);

#endif /* SHANKPIT_LEVEL_SHELL_H */
