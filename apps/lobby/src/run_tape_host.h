/* apps/lobby/src/run_tape_host.h -- the client's end of the run tape (packages/simulation/bigo_tape.h): every BIG_O run you play is
 * recorded, RUNS on the menu lists them, and a click plays one. Included once, by main.c, after BIG_O's own host.
 *
 * Playing a tape is BIG_O without a game in it: the city is built from the tape's seed, the simulation is not called, and once a
 * frame the tape writes local_state and g_bigo for the ordinary renderer, HUD and sounds. So whatever draws a run draws a tape,
 * the broadcast cameras (F3) and the video they make (F2: a clean picture, no HUD, into an mp4 beside the tape) included. The
 * wheel still zooms. SPACE holds it, ESC goes back; on Android a tap and the Back key. */
#ifndef SHANKPIT_RUN_TAPE_HOST_H
#define SHANKPIT_RUN_TAPE_HOST_H

#define RUNS_MAX 512
static struct { int open, top, sel, n; unsigned at; char msg[64]; BigoTapeInfo t[RUNS_MAX]; } g_runs;

/* ---- recording ---- */
static void tape_record_start(unsigned seed, unsigned now_ms) {
    if (g_tape.on || (getenv("SHANKPIT_RUN_TAPE") && !strcmp(getenv("SHANKPIT_RUN_TAPE"), "0"))) return;
    memset(&g_tape_hands, 0, sizeof g_tape_hands);
    if (bigo_tape_start(BIGO_TAPE_DIR, seed, g_bigo_city.kind, g_ap_n ? "autopilot" : "player", now_ms)) bigo_tape_built(0.0f, 0.0f, 0);
}
/* after a tick: the hands, then the world */
static void tape_record_tick(int buttons) {
    const PlayerState *p = &local_state.players[0];
    if (!bigo_tape_rolling() || !g_bigo_active) return;
    BigoTapeHands *h = &g_tape_hands;
    h->cam_yaw = cam_yaw; h->cam_pitch = cam_pitch;
    h->zoom = g_cv_ready && !g_cv.fp && p->third_person ? (float)g_cv.arm_milli * 0.001f : 0.0f;
    h->buttons = buttons;
    h->paused = g_paused;
    h->scent_ms = (int)witness_ai_pheromone_cooldown_ms(0, SDL_GetTicks());
    bigo_tape_world(&local_state, &g_bigo, &g_bigo_city, h);
    h->take = h->ult = 0;
}

/* ---- playing ---- */
static void tape_on_built(float x, float z, int stream) { if (stream) bigo_city_apply(x, z, 1); }   /* the first is the start's own */
static void tape_on_hit(float ox, float oy, float oz, float dx, float dy, float dz, int weapon) {
    if (weapon >= 0 && weapon < MAX_WEAPONS && g_bigo_prev_hitscan) g_bigo_prev_hitscan(SCENE_CUSTOM_LEVEL, ox, oy, oz, dx, dy, dz, weapon);
}
static void tape_on_blast(float x, float y, float z, float radius, int damage, int weapon, int quiet) {
    const PlayerState *lp = &local_state.players[0];
    if (g_bigo_prev_blast) g_bigo_prev_blast(SCENE_CUSTOM_LEVEL, x, y, z, radius, damage, weapon);
    (void)quiet;                                          /* a car's own blast plays itself in the game; here it is all one */
    audio_play_explosion(x, y, z, lp->x, lp->y, lp->z, cam_yaw * 0.0174533f);
}
static void tape_on_boom(float x, float y, float z, float radius, int weapon) { if (g_fx_explosion_hook) g_fx_explosion_hook(x, y, z, radius, weapon); }
static const BigoTapeStage TAPE_STAGE = { tape_on_built, tape_on_hit, tape_on_blast, tape_on_boom };

static void runs_open_list(void) {
    g_runs.n = bigo_tape_list(BIGO_TAPE_DIR, g_runs.t, RUNS_MAX);
    g_runs.open = 1; g_runs.at = SDL_GetTicks();
    if (g_runs.sel >= g_runs.n) g_runs.sel = g_runs.n ? g_runs.n - 1 : 0;
    g_runs.top = tape_top(g_runs.top, 0, g_runs.n);
}
static void broadcast_set(int on);
static void tape_play_stop(void) {
    if (!g_tape.on) return;
    broadcast_set(0);                                     /* and the clip, if one is being made */
    bigo_tape_close();
    bigo_leave();
    g_tape.on = 0;
    app_state = STATE_LOBBY;
    SDL_SetRelativeMouseMode(SDL_FALSE);
    setup_lobby_2d();
    runs_open_list();
}
static int tape_play_start(const BigoTapeInfo *t) {
    char path[128]; unsigned seed = 0;
    snprintf(path, sizeof path, "%s/%.63s", BIGO_TAPE_DIR, t->file);
    g_runs.msg[0] = 0;
    if (!bigo_tape_open(path, &seed)) { snprintf(g_runs.msg, sizeof g_runs.msg, "THIS ONE CANNOT BE READ"); return 0; }
    memset(&g_tape, 0, sizeof g_tape);
    g_tape.on = 1; g_tape.ms = t->ms;
    snprintf(g_tape.file, sizeof g_tape.file, "%.*s", (int)strcspn(t->file, "."), t->file);
    app_state = STATE_GAME_LOCAL;
    if (!lobby_start_bigo_mode(seed)) { bigo_tape_close(); g_tape.on = 0; app_state = STATE_LOBBY; snprintf(g_runs.msg, sizeof g_runs.msg, "ITS CITY WOULD NOT BUILD"); return 0; }
    for (int i = 1; i < MAX_CLIENTS; i++) local_state.players[i].active = 0;
    witness_ai_puppets(1);                                /* the new world put its own people back */
    g_runs.open = 0;
    g_tape.t0 = SDL_GetTicks();
    death_cam_blend = 0.0f;
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(75.0, (float)VIRTUAL_W / (float)VIRTUAL_H, 0.1, Z_FAR);
    glMatrixMode(GL_MODELVIEW); glEnable(GL_DEPTH_TEST);
    return 1;
}
/* filming (F2): the run goes on by exactly one frame of video for every picture, however long the picture took, so a clip is smooth
 * from any machine. A fast one waits; a slow one takes longer than the run did. film: the cameras' clock, never ahead of the real one */
static unsigned tape_film(unsigned now_ms) {
    if (!g_stream_on || g_tape.held || g_stream.fps < 1) { g_tape.film = 0.0; return now_ms; }
    if (g_tape.film <= 0.0) { g_tape.film = (double)now_ms; g_tape.film_from = g_tape.film - g_tape.pos; g_tape.film_lag = 0; }
    g_tape.film += 1000.0 / g_stream.fps;
    unsigned due = (unsigned)g_tape.film + 1u + g_tape.film_lag;
    if (now_ms < due) { SDL_Delay(due - now_ms); now_ms = SDL_GetTicks(); } else g_tape.film_lag += now_ms - due;
    g_tape.t0 = now_ms - (unsigned)(g_tape.film - g_tape.film_from);
    return now_ms;
}
/* once a frame, in place of the simulation */
static void tape_play_frame(unsigned now_ms) {
    now_ms = tape_film(now_ms);
    if (g_tape.held) g_tape.t0 = now_ms - (unsigned)g_tape.pos;
    g_tape.pos = (int)(now_ms - g_tape.t0);
    GunWas guns[MAX_CLIENTS];
    int men_were = g_bigo.men_shots, packs_were = g_bigo.packs_taken;
    float zoom_was = g_tape.h.zoom;
    PlayerState *p = &local_state.players[0];
    offline_guns_before(guns);
    int more = bigo_tape_play(g_tape.pos, now_ms, &local_state, &g_bigo, &g_bigo_city, &g_tape.h, &TAPE_STAGE);
    cam_yaw = norm_yaw_deg(g_tape.h.cam_yaw); cam_pitch = g_tape.h.cam_pitch;
    if (!g_tape.placed || fabsf(g_tape.h.zoom - zoom_was) > 0.004f) {   /* they zoomed: so do we. Otherwise the wheel is yours */
        lobby_cv_ensure();
        camview_sync_flag(&g_cv, g_tape.h.zoom > 0.0f);
        if (g_tape.h.zoom > 0.0f) g_cv.arm_milli = g_cv.target_milli = (int)(g_tape.h.zoom * 1000.0f);
    }
    p->third_person = g_cv.fp || p->in_vehicle || p->state != STATE_ALIVE ? p->third_person : 1;
    if (g_cv.fp && p->state == STATE_ALIVE && !p->in_vehicle) p->third_person = 0;
    g_cv.written_flag = p->third_person ? 1 : 0;
    if (!g_tape.placed) { snapshot_prev_players(); g_tape.placed = 1; return; }
    render_prev_players[0] = *p;                          /* it is where it is: nothing left to blend */
    if (!g_tape.held) { offline_guns_heard(guns); bigo_frame_heard(now_ms, men_were, packs_were); }
    if (!more) tape_play_stop();
}
static int tape_play_key(SDL_Keycode k) {
    if ((k >= SDLK_F2 && k <= SDLK_F5) || k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET || k == SDLK_COMMA || k == SDLK_PERIOD) return 0;   /* the broadcast cameras and the stream: a clip for the trailer */
    if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE) tape_play_stop();
    else if (k == SDLK_SPACE) g_tape.held = !g_tape.held;
    return 1;                                             /* nobody is playing: the rest do nothing */
}
#ifdef SHANKPIT_TOUCH
#define TAPE_KEYS "TAP: %s    BACK KEY: LEAVE"
/* a finger on the picture holds it; there is no stick and no trigger here */
static int tape_play_touch(const SDL_Event *e) {
    if (!g_tape.on) return 0;
    if (e->type == SDL_FINGERDOWN) g_tape.held = !g_tape.held;
    return e->type == SDL_FINGERDOWN || e->type == SDL_FINGERUP || e->type == SDL_FINGERMOTION ||
           (e->type == SDL_MOUSEMOTION && e->motion.which == SDL_TOUCH_MOUSEID) ||
           ((e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP) && e->button.which == SDL_TOUCH_MOUSEID);
}
#else
#define TAPE_KEYS "SPACE: %s    ESC: BACK"
#endif
/* a line at the bottom for the first seconds, and while it is held; the picture is clean in between */
static void tape_play_hud(void) {
    char s[512], k[64]; int at = g_tape.pos / 1000, all = g_tape.ms / 1000;
    if (!g_tape.on || g_broadcast_on || (g_tape.pos > 3000 && !g_tape.held)) return;
    snprintf(k, sizeof k, TAPE_KEYS, g_tape.held ? "PLAY" : "HOLD");
    if (g_tape.ms > 0) snprintf(s, sizeof s, "%s %d:%02d / %d:%02d    %s", tr(g_tape.held ? "HELD" : "REPLAY"), at / 60, at % 60, all / 60, all % 60, tr(k));
    else snprintf(s, sizeof s, "%s %d:%02d    %s", tr(g_tape.held ? "HELD" : "REPLAY"), at / 60, at % 60, tr(k));
    setup_lobby_2d();
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    float w = lang_width(s, 2.6f) + 32.0f; if (w < 520.0f) w = 520.0f;
    glColor4f(0.02f, 0.03f, 0.06f, 0.75f); glRectf(640.0f - w * 0.5f, 118.0f, 640.0f + w * 0.5f, 152.0f);
    glColor3f(1.0f, 0.85f, 0.3f); draw_string(s, 656.0f - w * 0.5f, 140.0f, 2.6f);
    glDisable(GL_BLEND);
}

/* ---- the list ---- */
#define RUNS_X 120.0f
#define RUNS_W 1040.0f
#define RUNS_TOP 560.0f
#define RUNS_H 52.0f
#define RUNS_GAP 60.0f
static float runs_row_y(int row) { return RUNS_TOP - RUNS_GAP * (float)row; }
enum { RUNS_BACK = -2, RUNS_NEWER = -3, RUNS_OLDER = -4, RUNS_NONE = -1 };
static int runs_hit(float x, float y) {
    float foot = runs_row_y(tape_rows()) - 14.0f;
    if (y >= foot && y <= foot + RUNS_H) {
        if (x >= RUNS_X && x <= RUNS_X + 200.0f) return RUNS_BACK;
        if (g_runs.n > tape_rows() && x >= RUNS_X + RUNS_W - 420.0f && x <= RUNS_X + RUNS_W - 220.0f) return RUNS_NEWER;
        if (g_runs.n > tape_rows() && x >= RUNS_X + RUNS_W - 200.0f && x <= RUNS_X + RUNS_W) return RUNS_OLDER;
    }
    for (int row = 0; row < tape_rows() && g_runs.top + row < g_runs.n; row++)
        if (x >= RUNS_X && x <= RUNS_X + RUNS_W && y >= runs_row_y(row) && y <= runs_row_y(row) + RUNS_H) return g_runs.top + row;
    return RUNS_NONE;
}
static void runs_move(int d) {
    if (!g_runs.n) return;
    g_runs.sel += d;
    if (g_runs.sel < 0) g_runs.sel = 0;
    if (g_runs.sel >= g_runs.n) g_runs.sel = g_runs.n - 1;
    if (g_runs.sel < g_runs.top) g_runs.top = g_runs.sel;
    if (g_runs.sel >= g_runs.top + tape_rows()) g_runs.top = g_runs.sel - tape_rows() + 1;
    g_runs.top = tape_top(g_runs.top, 0, g_runs.n);
}
static int runs_event(const SDL_Event *e) {
    if (!g_runs.open) return 0;
    if (e->type == SDL_KEYDOWN) {
        SDL_Keycode k = e->key.keysym.sym;
        if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE) g_runs.open = 0;
        else if (k == SDLK_UP) runs_move(-1);
        else if (k == SDLK_DOWN) runs_move(1);
        else if (k == SDLK_PAGEUP) runs_move(-tape_rows());
        else if (k == SDLK_PAGEDOWN) runs_move(tape_rows());
        else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && g_runs.sel < g_runs.n) tape_play_start(&g_runs.t[g_runs.sel]);
        return 1;
    }
    if (e->type == SDL_MOUSEWHEEL) { g_runs.top = tape_top(g_runs.top, -e->wheel.y, g_runs.n); return 1; }
    if (e->type == SDL_MOUSEBUTTONDOWN && e->button.button == SDL_BUTTON_LEFT) {
        int mx, my, hit;
        remap_mouse(e->button.x, e->button.y, &mx, &my);
        if (SDL_GetTicks() - g_runs.at < 150u) return 1;  /* the click that opened it */
        hit = runs_hit((float)mx, (float)my);
        if (hit == RUNS_BACK) g_runs.open = 0;
        else if (hit == RUNS_NEWER) g_runs.top = tape_top(g_runs.top, -tape_rows(), g_runs.n);
        else if (hit == RUNS_OLDER) g_runs.top = tape_top(g_runs.top, tape_rows(), g_runs.n);
        else if (hit >= 0) { g_runs.sel = hit; tape_play_start(&g_runs.t[hit]); }
        return 1;
    }
    return 0;
}
static void runs_button(float x, float y, float w, const char *s, int lit) {
    glColor3f(lit ? 0.20f : 0.12f, lit ? 0.42f : 0.18f, lit ? 0.62f : 0.26f); glRectf(x, y, x + w, y + RUNS_H);
    glColor3f(0.95f, 0.97f, 1.0f); s = tr(s); draw_string(s, x + 18.0f, y + 35.0f, lang_fit(s, 3.2f, w - 30.0f));
}
static void draw_runs(void) {
    static const char *const MON[12] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
    char s[96];
    if (!g_runs.open) return;
    glColor3f(0.02f, 0.02f, 0.05f); glRectf(0.0f, 0.0f, (float)VIRTUAL_W, (float)VIRTUAL_H);
    glColor3f(0.0f, 1.0f, 1.0f); const float big = lang_letters_sheet() >= 0 ? 5.0f : 7.0f; draw_string(tr("RUNS"), RUNS_X, 650.5f + 2.5f * big, big);
    glColor3f(0.4f, 0.6f, 0.7f);
    double mb = 0; for (int i = 0; i < g_runs.n; i++) mb += (double)g_runs.t[i].bytes / 1048576.0;
    if (g_runs.msg[0]) snprintf(s, sizeof s, "%s", g_runs.msg); else snprintf(s, sizeof s, "%d RECORDED, %.0f MB. PICK ONE TO WATCH IT", g_runs.n, mb);
    draw_string(tr(s), RUNS_X + 22.0f + lang_width(tr("RUNS"), big), 668.0f, 2.8f);
    if (!g_runs.n) { glColor3f(0.8f, 0.85f, 0.9f); draw_string(tr("NOTHING YET. EVERY RUN YOU PLAY IS KEPT HERE."), RUNS_X, RUNS_TOP, 3.2f); }
    for (int row = 0; row < tape_rows() && g_runs.top + row < g_runs.n; row++) {
        int i = g_runs.top + row; const BigoTapeInfo *t = &g_runs.t[i]; float y = runs_row_y(row), ty = y + 35.0f;
        time_t when = (time_t)t->began; const struct tm *lt = localtime(&when);
        if (i == g_runs.sel) glColor3f(0.16f, 0.34f, 0.50f); else glColor3f(0.08f, 0.12f, 0.18f);
        glRectf(RUNS_X, y, RUNS_X + RUNS_W, y + RUNS_H);
        glColor3f(0.75f, 0.85f, 0.95f);
        if (lt) snprintf(s, sizeof s, "%s %d  %02d:%02d", tr(MON[lt->tm_mon % 12]), lt->tm_mday, lt->tm_hour, lt->tm_min); else snprintf(s, sizeof s, "%.20s", t->file);
        draw_string(s, RUNS_X + 18.0f, ty, 3.0f);
        if (t->ms < 0) { glColor3f(0.9f, 0.6f, 0.3f); draw_string(tr("CUT SHORT"), RUNS_X + 300.0f, ty, 3.0f); continue; }
        glColor3f(0.95f, 0.97f, 1.0f);
        snprintf(s, sizeof s, "%d:%02d", t->ms / 60000, t->ms / 1000 % 60); draw_string(s, RUNS_X + 300.0f, ty, 3.0f);
        snprintf(s, sizeof s, "LEVEL %d", t->level); draw_string(tr(s), RUNS_X + 420.0f, ty, lang_fit(tr(s), 3.0f, 160.0f));
        snprintf(s, sizeof s, "%d KILLS", t->kills); draw_string(tr(s), RUNS_X + 590.0f, ty, lang_fit(tr(s), 3.0f, 200.0f));
        glColor3f(1.0f, 0.85f, 0.3f); snprintf(s, sizeof s, "%d", t->score); draw_string(s, RUNS_X + 800.0f, ty, 3.0f);
    }
    float foot = runs_row_y(tape_rows()) - 14.0f;
    runs_button(RUNS_X, foot, 200.0f, "BACK", 0);
    if (g_runs.n > tape_rows()) {
        runs_button(RUNS_X + RUNS_W - 420.0f, foot, 200.0f, "NEWER", g_runs.top > 0);
        runs_button(RUNS_X + RUNS_W - 200.0f, foot, 200.0f, "OLDER", g_runs.top + tape_rows() < g_runs.n);
    }
}
#endif /* SHANKPIT_RUN_TAPE_HOST_H */
