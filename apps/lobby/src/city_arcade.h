/* city_arcade.h -- the arcade in the city, played (included by main.c, once).
 *
 * Founder 2026-12-31: "Brawl Pit, and Bedrock Racers, and ShankPit 360 ... put them into the ... arcade in ShankPit", "in the actual city",
 * "make sure ShankPit GF is in there too. It'll be like the same game itself as in itself."
 *
 * E or F (the button that does things on a controller, a finger on the words) before a machine brings its game to the front: a WASM level in the slot BRAWLPIT always had
 * (level_shell.c), and the city stands still behind it, clock, sound and The Men, as it does behind the in-game menu (game_hold). Shift+M,
 * or BACK, steps back from the machine; E goes on where you were, as long as no other machine has been played since. Where the machines
 * are: bigo_arcade_machines(); which game is in which, and how near is near: PARENA, bigo_city_rules.prn; how they look: city_lots.h. */
#ifndef CITY_ARCADE_H
#define CITY_ARCADE_H
#include "../../../packages/simulation/level_manager_rules.h"
#include "bigo_story_draw.h"
static const int ARCADE_LEVEL[4] = { LS_LEVEL_BRAWLPIT, LS_LEVEL_BEDROCK_RACERS, LS_LEVEL_SHANKPIT460, LS_LEVEL_GF_ARCADE };      /* by bigo-arcade-game */
static int city_arcade_here(void) {      /* LS_LEVEL_* of the machine you stand at, or -1 */
    const PlayerState *p = &local_state.players[0];
    if (!g_bigo_active || !g_bigo_city.built || g_tape.on || app_state != STATE_GAME_LOCAL || g_bigo.phase != BIGO_PHASE_PLAY || p->in_vehicle || p->state == STATE_DEAD) return -1;
    int g = bigo_arcade_at(&g_bigo_city, p->x, p->y, p->z, NULL, NULL); return g < 0 ? -1 : ARCADE_LEVEL[g & 3];
}
static int city_arcade_key(SDL_Keycode k) {
    if (k != SDLK_f && k != SDLK_e) return 0;
    int which = city_arcade_here(); if (which < 0 || g_paused) return 0;
    if (!level_shell_open(which)) return 1;
#ifdef SHANKPIT_TOUCH
    if (!pad_menu_kind() && android_touch_fingers()) { level_shell_say("THE ARROW AT THE EDGE: STEP BACK FROM THE MACHINE"); return 1; }
#endif
    level_shell_say(pad_menu_kind() ? "BACK: STEP BACK FROM THE MACHINE" : "SHIFT+M: STEP BACK FROM THE MACHINE");
    return 1;
}
/* the city waits for whoever is at a machine */
static int city_arcade_playing(void) { return g_bigo_active && !g_tape.on && app_state == STATE_GAME_LOCAL && level_shell_owns_input(); }
static void city_arcade_hud(void) {
    int which = g_paused || level_shell_owns_input() ? -1 : city_arcade_here(); char b[64]; bigo_story_at_machine = which >= 0; if (which < 0) return;
    int mine = level_shell_current() == which;
    snprintf(b, sizeof b, mine && level_shell_load_failed() ? "TRY %s AGAIN" : mine && level_shell_state() == lm_st_bg() ? "GO ON WITH %s" : "PLAY %s", level_shell_name(which));
    gh_begin(); bigo_story_prompt(b, SDL_GetTicks()); gh_end();
}
#endif
