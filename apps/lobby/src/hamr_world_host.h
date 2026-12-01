/* hamr_world_host.h -- Hamr World (PARENA's survival game, the SHANKPHONE SURVIVAL pane) inside the OG C lobby.
 *
 * Founder 2026-11-30: "can we actually use PARENA to ship HAMR WORLD to the SHANKPIT OG APP? The main C app? it just replaces
 * shankpit 'survival' mode which is basically exactly what the wasm survival mode was before we started making it into the GFD GUI".
 *
 * The game is PARENA compiled to native code (PARENA scripts/build_hamr_world_native.sh -> packages/hamr_world/hamr_world-<target>.o), the same
 * source as survival.wasm and bit-for-bit the same pictures (PARENA tests/hamr_world_native_test.sh). This file is the host: the
 * part nk-host.js plays in the browser -- input in, the 640x360 framebuffer out to GL. Offline for now (a Meadow, local waves),
 * which is what SURVIVAL was; the GFD link (the SV* wire to Goblin) is the next step.
 *
 * Built with HAMR_WORLD_NATIVE defined (the desktop Makefile and android-og/CMakeLists.txt, which link the object for their
 * target). Without it (the Windows build, until it has an object) hamr_world_available() is 0 and SURVIVAL stays the old mode. */
#ifndef HAMR_WORLD_HOST_H
#define HAMR_WORLD_HOST_H

#include <SDL2/SDL.h>

int  hamr_world_available(void);
/* starts (the first time: sp_init + the offline Meadow) and grabs the mouse; returns 0 if Hamr World is not in this build */
int  hamr_world_start(void);
/* one frame: events, the game, the picture, the swap. Returns 0 when the player leaves (Esc on the title, Back, F10) or quits
 * (*running = 0 on SDL_QUIT). */
int  hamr_world_frame(SDL_Window *win, int *win_w, int *win_h, int *running);
/* the SDL key -> the keyCode the game reads (the browser's); 0 for keys it has no use for. Exposed for the test. */
int  hamr_world_keycode(SDL_Keycode k);
/* the page's seed hash (nk_host_survival.prn surv-hash), so the offline Meadow is the page's */
int  hamr_world_seed(const char *s);
/* The bard's songs. In the lobby they go to its own mixer (packages/audio audio_play_music_f32): Android allows one audio
 * device per app and the lobby holds it. main.c sets that sink after audio_init; with no sink (the standalone test) the host
 * opens its own SDL device and queues the song there. play gets interleaved stereo floats; it returns 0 if it could not. */
void hamr_world_set_song_sink(int (*play)(const float *lr, int frames, int rate), void (*stop)(void));
/* the bytes queued on the host's own device, -1 if it has none (the standalone path). For the test. */
int  hamr_world_song_queued(void);
/* songs handed to the sink so far. For the test. */
int  hamr_world_songs_sunk(void);
/* The zone music (PARENA sv_music.prn: the title plays Kikoryu, the zone picks the rest), streamed while the game runs. In the lobby it
 * goes to the lobby mixer's stream (packages/audio audio_stream_*); with no sink the host's own SDL device gets it, with the bard's
 * song mixed in, since one queue cannot hold two sounds. push copies stereo floats and returns the frames taken; queued is the
 * frames not yet played (-1 = no device). */
void hamr_world_set_music_sink(int (*push)(const float *lr, int frames, int rate), int (*queued)(void), void (*stop)(void));
/* music frames handed on so far (to the sink or the host's own device). For the test. */
long hamr_world_music_frames(void);

#endif
