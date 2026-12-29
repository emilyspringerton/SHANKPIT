/* pad_host.h -- which screen a controller is in front of, and what can be chosen there (included by main.c, once, before main()). What each
 * button does about it is PARENA (pad_rules.prn), the plumbing pad_menu.c. A new screen with the keyboard in it needs a line in
 * pad_host_screen(), and nothing else if it takes the arrows, Enter and Escape. */
#ifndef SHANKPIT_PAD_HOST_H
#define SHANKPIT_PAD_HOST_H

/* in the order in which the keys go round (main()'s event loop) */
static int pad_host_screen(void) {
    if (app_state == STATE_HAMR_WORLD || g_lt_open) return -1;
    if (app_state == STATE_LOBBY) {
        if (editor_widget_overlay_is_open()) return -1;
        if (g_runs.open) return pad_runs();
        if (ui_edit_index >= 0) return pad_text();
        if (skin_menu_open || level_select_open || spray_select_open || lobby_page != 0) return pad_list();
        return pad_front();
    }
    if (!level_shell_world_input()) return -1;      /* a level in front (BRAWLPIT) has a controller of its own */
    if (g_tape.on) return pad_player();
    if (g_kb_ui_open) return g_kb_capture ? pad_wait() : pad_bind();
    if (g_dq_open) return pad_list();
    if (g_orb_open || g_chat_open) return pad_text();
    if (g_story_phone.open) return g_story_phone.app == BP_APP_PELLEGRINO ? pad_web() : pad_phone();
    if (g_paused || race_menu_is_open()) return pad_list();
    if (app_state != STATE_GAME_LOCAL) return pad_play();
    if ((local_state.game_mode == MODE_STORY || local_state.game_mode == MODE_STORY_CAVE) && (local_state.story_phase == STORY_PHASE_CUTSCENE || local_state.story_phase == STORY_PHASE_OUTRO)) return pad_words();
    if (widget_runtime_panel_open(&g_widget_rt)) return pad_list();
    if (g_bigo_active) {
        if (g_bigo.phase == BIGO_PHASE_SNUG) return pad_snug();
        if (g_bigo.phase == BIGO_PHASE_SHOP) return pad_shop();
        if (g_bigo.phase == BIGO_PHASE_DRAFT || g_bigo.phase == BIGO_PHASE_OFFER) return pad_cards();
        if (g_bigo.phase == BIGO_PHASE_DEAD && !g_bigo.story.on) return pad_end();
        if (g_bigo.phase == BIGO_PHASE_PLAY && g_bigo.campus.on && g_bigo.campus.riding && !local_state.players[0].in_vehicle) return pad_lift();
        return pad_play();
    }
    if (local_state.match_over && (local_state.game_mode == MODE_TDMB || local_state.game_mode == MODE_TDMO || local_state.game_mode == MODE_CTFB)) return pad_again();
    return pad_play();
}
static int pad_host_snug(void) { return cozy_on(); }
static int pad_host_choices(int screen, int *keys, int most, int *at, unsigned *since) {
    if (screen != pad_cards() && screen != pad_end() && screen != pad_shop() && screen != pad_lift()) return 0;
    *since = screen == pad_cards() ? g_bigo_cards_ms : screen == pad_lift() ? (unsigned)g_bigo.campus.riding : 1u;
    return bigo_client_choices(&g_bigo, keys, most, at);
}
/* the next gun on the bar that you have, that way round */
static void pad_gun(int d) {
    const int pid = app_state == STATE_GAME_NET && net_local_pid > 0 && net_local_pid < MAX_CLIENTS ? net_local_pid : 0; int w = local_state.players[pid].current_weapon;
    for (int k = 0; k < 12; k++) { w = abh_next_weapon(d, w); if (w < 0) return; if (g_bigo_active && !bigo_story_owns(&g_bigo, w)) continue; wpn_req = w; return; }
}
static int pad_host_act(int code) {
    if (g_tape.on) return play_pad(code);
    if (code == pad_code_last_gun() || code == pad_code_next_gun()) { pad_gun(code == pad_code_next_gun() ? 1 : -1); return 1; }
    if (code == pad_code_camera()) {
        if (local_state.game_mode == MODE_TYLER || app_state != STATE_GAME_LOCAL || local_state.players[0].state != STATE_ALIVE) return 0;
        lobby_cv_ensure(); camview_snap(&g_cv, lobby_cv_eligible()); return 1;
    }
    if (code == pad_code_do()) {      /* the words on the screen say what E does here: that. Otherwise it is F, as the button beside the thumb is on the glass */
        if (app_state == STATE_GAME_LOCAL && bigo_key(SDLK_e)) return 1;
        pad_menu_press(SDLK_f); return 0;
    }
    return 0;
}
static void pad_host_begin(void) { static const PadHost h = { pad_host_screen, pad_host_choices, pad_host_act, pad_host_snug }; pad_menu_host(&h); pad_menu_open_first(); }
#endif
