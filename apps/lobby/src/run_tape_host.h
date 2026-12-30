/* apps/lobby/src/run_tape_host.h -- the client's end of the run tape (packages/simulation/bigo_tape.h): every BIG_O run you play is
 * recorded, and every day of STORY (founder 2026-12-26: "we need to add story mode replays runs with nice affordances very thoughtful very
 * demure"; a day is a tape: story_host.h ends one and begins the next). RUNS on the menu lists them (run_shelf.h), and one you pick plays,
 * with a video's controls over it (run_player.h). Included once, by main.c, after BIG_O's own host.
 *
 * Playing a tape is BIG_O without a game in it: the city is built from the tape's seed, the simulation is not called, and once a
 * frame the tape writes local_state and g_bigo for the ordinary renderer, HUD and sounds. So whatever draws a run draws a tape,
 * the broadcast cameras (F3) and the video they make (F2: a clean picture, no HUD, into an mp4 beside the tape) included.
 *
 * GOING SOMEWHERE (tape_goto): bigo_reel.h puts the tape there; here the city is built again round where it stood, whole, the shots
 * by then make their holes again without a sound, and what was falling, burning or flying about is cleared away. */
#ifndef SHANKPIT_RUN_TAPE_HOST_H
#define SHANKPIT_RUN_TAPE_HOST_H
#include "../../../packages/simulation/bigo_reel.h"
int rp_ahead_us(void); int rp_speeds(void); int rp_speed(int); int rp_speed_normal(void); int rp_speed_step(int, int); int rp_skip_ms(int); int rp_hide_ms(void); int rp_tap_ms(void); int rp_tap_side(int, int);
int rp_tap(int, int, int, int); int rp_drag_ms(void); int rp_bar_ms(int, int, int); int rp_bar_px(int, int, int); int rp_resume(int, int); int rp_watched_pm(int, int); int rp_heat_bars(void);
int rp_picture_w(void); int rp_picture_h(void); int rp_picture_first_ms(void); int rp_picture_worth(int, int, int, int); int rp_picture_day(int, int); int rp_picture_gap_ms(void);
int rp_quiet_from_ms(void); int rp_quiet_to(int, int); int rp_quiet_shown_ms(void); int rl_night(int); int rl_wild(int, int, int); int rl_title(int, int, int, int, int, int, int, int); char *rl_title_name(int); int rl_sky(int, int);
int rl_before(int, int, int, int, int, int, int); int rl_scroll_max(int, int, int); int rl_fling(int, int); int rl_sorts(void);

/* ---- recording ---- */
static void tape_record_start(unsigned seed, unsigned now_ms) {
    if (g_tape.on || (getenv("SHANKPIT_RUN_TAPE") && !strcmp(getenv("SHANKPIT_RUN_TAPE"), "0"))) return;
    memset(&g_tape_hands, 0, sizeof g_tape_hands);
    const BigoStory *t = &g_bigo.story; const char *who = g_ap_n ? "autopilot" : "player";
    if (t->on ? bigo_tape_start_day(BIGO_TAPE_DIR, seed, g_bigo_city.kind, who, t->day, day_night_clock_minute_of_day(&local_state.story_clock), t->home_x, t->home_z, now_ms)
              : bigo_tape_start(BIGO_TAPE_DIR, seed, g_bigo_city.kind, who, now_ms)) bigo_tape_built(t->on ? t->home_x : 0.0f, t->on ? t->home_z : 0.0f, 0);
}
/* after a tick: the hands, then the world */
static void tape_record_tick(int buttons) {
    const PlayerState *p = &local_state.players[0];
    if (!bigo_tape_rolling() || !g_bigo_active) return;
    BigoTapeHands *h = &g_tape_hands;
    h->cam_yaw = cam_yaw; h->cam_pitch = cam_pitch;
    h->zoom = g_cv_ready && !g_cv.fp && (cover_view_on() ? g_cov.base_tp : p->third_person) ? (float)g_cv.arm_milli * 0.001f : 0.0f;
    h->buttons = buttons;
    h->paused = g_paused; h->clothes = g_story_phone.costume;
    h->scent_ms = (int)witness_ai_pheromone_cooldown_ms(0, SDL_GetTicks());
    bigo_tape_world(&local_state, &g_bigo, &g_bigo_city, h);
    h->take = h->ult = 0;
}

/* ---- playing ---- */
static void tape_on_built(float x, float z, int stream) { if (stream) bigo_city_apply(x, z, 1); }   /* the first is the start's own */
static void tape_on_hit(float ox, float oy, float oz, float dx, float dy, float dz, int weapon) {
    if (weapon == WPN_BOW) {      /* an arrow, a step before the wall it ended in: a tape does not say that it did */
        float h[3], n[3]; const float d[3] = { dx, dy, dz };
        if (trace_map(ox, oy, oz, ox + dx * 12.0f, oy + dy * 12.0f, oz + dz * 12.0f, &h[0], &h[1], &h[2], &n[0], &n[1], &n[2])) arrow_sticks(h[0], h[1], h[2], d, SCENE_CUSTOM_LEVEL);
        return;
    }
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

/* the waves as they were: the boats and the swimmer on the tape are where these put them */
static void tape_sea(int at_ms) { g_bigo.sea.on = g_bigo_city.coast || g_bigo_city.canal; g_bigo.sea.sec = (double)bigo_tape_sea_ms(at_ms) * 0.001; if (g_bigo_city.isles) bigo_treasure_bottles(&g_bigo.isles, &g_bigo_city, local_state.players[0].x, local_state.players[0].z); }

static void runs_open_list(void); static void run_seen_keep(const char *file, int ms); static void run_picture_forget(const char *file);
static void broadcast_set(int on);
/* ---- the clock ---- */
static int tape_len(void) { const BigoReel *r = bigo_reel(); return g_tape.ms > 0 ? g_tape.ms : r->len > 0 ? r->len : r->read_ms > g_tape.pos ? r->read_ms : g_tape.pos; }
/* filming (F2): the run goes on by exactly one frame of video for every picture, however long the picture took, so a clip is smooth
 * from any machine. A fast one waits; a slow one takes longer than the run did. film: the cameras' clock, never ahead of the real one.
 * How far on the clock went, ms */
static double tape_step(unsigned *now_ms) {
    unsigned was = g_tape.last;
    if (g_stream_on && g_stream.fps >= 1 && tape_moving()) {
        if (g_tape.film <= 0.0) { g_tape.film = (double)*now_ms; g_tape.film_lag = 0; }
        g_tape.film += 1000.0 / g_stream.fps;
        unsigned due = (unsigned)g_tape.film + 1u + g_tape.film_lag;
        if (*now_ms < due) { SDL_Delay(due - *now_ms); *now_ms = SDL_GetTicks(); } else g_tape.film_lag += *now_ms - due;
        g_tape.last = *now_ms;
        return 1000.0 / g_stream.fps;
    }
    g_tape.film = 0.0; g_tape.last = *now_ms;
    unsigned dt = was ? *now_ms - was : 0u;
    return dt > 250u ? 250.0 : (double)dt;               /* the machine stopped to think: the run did not */
}

/* ---- going somewhere ---- */
static void tape_quiet_hit(float ox, float oy, float oz, float dx, float dy, float dz, int weapon) { if (weapon != WPN_BOW) tape_on_hit(ox, oy, oz, dx, dy, dz, weapon); }
static void tape_quiet_blast(float x, float y, float z, float radius, int damage, int weapon, int quiet) { (void)quiet; if (g_bigo_prev_blast) g_bigo_prev_blast(SCENE_CUSTOM_LEVEL, x, y, z, radius, damage, weapon); }
static const BigoTapeStage TAPE_QUIET = { NULL, tape_quiet_hit, tape_quiet_blast, NULL };
/* what only the picture had: falling, burning, flying about */
static void tape_clear_air(void) {
    if (g_rd_ready) ragdoll_pool_clear(&g_rd_pool);
    for (int i = 0; i < MAX_CLIENTS; i++) { g_rd_slot[i] = -1; g_sfx[i].prev_shield = -1; g_sfx[i].prev_alive = 0; }
    for (int i = 0; i < FX_BLAST_MAX; i++) g_fx_blast[i].active = 0;
    for (int i = 0; i < SHARD_MAX; i++) g_shards[i].life = 0.0f;
    for (int i = 0; i < MAX_TRAILS; i++) trails[i].life = 0.0f;
    brick_debris_clear(&g_brick_debris); if (g_brick_bodies_ready) bb_clear(&g_brick_bodies);
    g_pack_gone_ms = 0; death_cam_blend = 0.0f;
}
/* full: the holes in the walls and the fallen too. While a finger is on the bar it is only a look */
static void tape_goto(int ms, int full) {
    float x, z; int len = tape_len(); unsigned now = SDL_GetTicks();
    if (ms > len - 40) ms = len - 40;
    if (ms < 0) ms = 0;
    if (!bigo_reel_goto(ms, &g_bigo_city, &x, &z)) return;
    audio_hush(1);
    tape_clear_air(); bullet_hole_clear(&g_bullet_holes);
    bigo_city_apply(x, z, 0);
    if (full) { bigo_reel_harm(ms, x, z, &TAPE_QUIET); brick_debris_clear(&g_brick_debris); if (g_brick_bodies_ready) bb_clear(&g_brick_bodies); }
    g_tape.at = (double)ms; g_tape.pos = ms; g_tape.placed = 0; g_tape.over = 0; g_tape.film = 0.0;
    bigo_tape_play(ms, now, &local_state, &g_bigo, &g_bigo_city, &g_tape.h, &TAPE_STAGE);
    tape_sea(ms);
    if (full) { Uint64 t0 = SDL_GetPerformanceCounter(), most = SDL_GetPerformanceFrequency() / 40u; rd_frame(1.0f); for (int k = 0; k < 45 && SDL_GetPerformanceCounter() - t0 < most; k++) ragdoll_pool_step(&g_rd_pool, 1000.0 / 62.0); }      /* whoever had fallen has fallen, or nearly */
    if (!g_bigo.music_going != (bigo_music_track() != 6)) bigo_music_again();
    audio_hush(0);
}

/* ---- playing ---- */
static void tape_put_away(void) {                         /* where you were is kept; the world is nobody's */
    char f[80]; snprintf(f, sizeof f, "%s.tape", g_tape.file);
    run_seen_keep(f, g_tape.over ? tape_len() : g_tape.pos);
    broadcast_set(0);                                     /* and the clip, if one is being made */
    bigo_tape_close(); bigo_reel_close();
    bigo_leave();
    g_bigo.story.on = 0;                                  /* it was never yours to save */
    g_tape.on = 0;
    audio_hold(0); audio_mute(0); SDL_ShowCursor(SDL_ENABLE);
}
static void tape_play_stop(void) {
    if (!g_tape.on) return;
    tape_put_away();
    app_state = STATE_LOBBY;
    SDL_SetRelativeMouseMode(SDL_FALSE);
    setup_lobby_2d();
    runs_open_list();
}
static void play_awake(void); static void play_begin(int from); static void story_left(void); static void story_heard(void);
/* 1 = it plays. If not, *why says so. from: where to begin, ms */
static int tape_play_start(const BigoTapeInfo *t, int from, const char **why) {
    char path[128]; unsigned seed = 0; int speed = g_tape.speed, cam = g_tape.cam, clean = g_tape.clean, mute = g_tape.mute, kept = g_tape.last != 0;
    snprintf(path, sizeof path, "%s/%.63s", BIGO_TAPE_DIR, t->file);
    if (g_bigo_active && g_bigo.story.on) story_left();   /* your own is put away first */
    if (!bigo_tape_open(path, &seed) || !bigo_reel_open(path, t->why ? t->ms : -1)) { bigo_tape_close(); *why = "THIS ONE CANNOT BE READ"; return 0; }
    memset(&g_tape, 0, sizeof g_tape);
    g_tape.on = 1; g_tape.ms = t->ms > 0 && t->why ? t->ms : 0;      /* (one that was cut off goes on a little longer than the note beside it says) */
    g_tape.speed = rp_speed_normal(); (void)speed;
    if (kept) { g_tape.cam = cam; g_tape.clean = clean; g_tape.mute = mute; }      /* the next one is watched as the last was */
    snprintf(g_tape.file, sizeof g_tape.file, "%.*s", (int)strcspn(t->file, "."), t->file);
    {   char b[160]; FILE *f; bigo_tape_beside(path, BIGO_TAPE_PICTURE, b, (int)sizeof b); f = fopen(b, "rb"); g_tape.picture = f != NULL; if (f) fclose(f); }
    app_state = STATE_GAME_LOCAL;
    if (!lobby_start_bigo_mode(seed)) { bigo_tape_close(); bigo_reel_close(); g_tape.on = 0; app_state = STATE_LOBBY; *why = "ITS CITY WOULD NOT BUILD"; return 0; }
    if (bigo_tape_day(NULL, NULL)) bigo_story_stage(&g_bigo, &g_bigo_city);
    for (int i = 1; i < MAX_CLIENTS; i++) local_state.players[i].active = 0;
    witness_ai_puppets(1);                                /* the new world put its own people back */
    SDL_SetRelativeMouseMode(SDL_FALSE);
    audio_hold(0); audio_mute(g_tape.mute);
    if (g_tape.cam == 2) { broadcast_set(1); g_camrig.auto_cut = 1; }
    death_cam_blend = 0.0f;
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(75.0, (float)VIRTUAL_W / (float)VIRTUAL_H, 0.1, Z_FAR);
    glMatrixMode(GL_MODELVIEW); glEnable(GL_DEPTH_TEST);
    if (from > 0) tape_goto(from, 1);
    play_begin(from);
    return 1;
}
/* once a frame, in place of the simulation */
static void tape_play_frame(unsigned now_ms) {
    double step = tape_step(&now_ms);
    {   Uint64 t0 = SDL_GetPerformanceCounter(), most = SDL_GetPerformanceFrequency() * (Uint64)rp_ahead_us() / 1000000u;      /* the reader that runs ahead */
        while (bigo_reel_step() && SDL_GetPerformanceCounter() - t0 < most) { } }
    if (SDL_GetRelativeMouseMode()) SDL_SetRelativeMouseMode(SDL_FALSE);
    if (g_broadcast_on != (g_tape.cam == 2)) g_tape.cam = g_broadcast_on ? 2 : 0;      /* F3 */
    if (tape_moving()) g_tape.at += step * (double)rp_speed(g_tape.speed) * 0.001;
    g_tape.pos = (int)g_tape.at;
    GunWas guns[MAX_CLIENTS];
    int men_were = g_bigo.men_shots, packs_were = g_bigo.packs_taken, money_was = g_bigo.story.money, was_at = g_tape.placed && g_bigo.phase == BIGO_PHASE_SHOP;
    float zoom_was = g_tape.h.zoom;
    PlayerState *p = &local_state.players[0];
    offline_guns_before(guns);
    int more = bigo_tape_play(g_tape.pos, now_ms, &local_state, &g_bigo, &g_bigo_city, &g_tape.h, &TAPE_STAGE);
    tape_sea(g_tape.pos);
    {   static unsigned was; float dt = was && now_ms > was ? (float)(now_ms - was) * 0.001f : 0.0f; was = now_ms; g_bigo.office.quiet = 1;      /* an office's day is not on the tape: it lives by the tape's clock */
        g_bigo.campus.quiet = 1; if (tape_moving()) { bigo_office_tick(&g_bigo, &local_state, &g_bigo_city, now_ms, dt > 0.1f ? 0.1f : dt); bigo_campus_life_tick(&g_bigo, &local_state, &g_bigo_city, now_ms, dt > 0.1f ? 0.1f : dt); } }
    cam_yaw = norm_yaw_deg(g_tape.h.cam_yaw); cam_pitch = g_tape.h.cam_pitch;
    lobby_cv_ensure();
    if (g_tape.cam == 1) { cam_pitch = (float)mouse_drag_exit_pitch_mdeg((int)(cam_pitch * 1000.0f)) * 0.001f; if (g_cv.fp || !g_cv.arm_milli) { camview_sync_flag(&g_cv, 1); g_cv.arm_milli = g_cv.target_milli = 15000; } }      /* from behind, however it was played; the wheel still zooms */
    else if (!g_tape.placed || fabsf(g_tape.h.zoom - zoom_was) > 0.004f) {   /* they zoomed: so do we. Otherwise the wheel is yours */
        camview_sync_flag(&g_cv, g_tape.h.zoom > 0.0f);
        if (g_tape.h.zoom > 0.0f) g_cv.arm_milli = g_cv.target_milli = (int)(g_tape.h.zoom * 1000.0f);
    }
    g_cv_smooth_valid = 0;                                /* the camera stands where these angles put it: what lagged behind was the last picture's */
    p->third_person = g_cv.fp || p->in_vehicle || p->state != STATE_ALIVE ? p->third_person : 1;
    if (g_cv.fp && p->state == STATE_ALIVE && !p->in_vehicle) p->third_person = 0;
    g_cv.written_flag = p->third_person ? 1 : 0;
    {   static unsigned was; float dt = was && now_ms > was ? (float)(now_ms - was) * 0.001f : 0.0f; was = now_ms;      /* behind cover: over the shoulder, as it was */
        g_cov.fp = !p->third_person; g_cov.forced = 0; cover_view_frame(p, cam_yaw, dt > 0.1f ? 0.1f : dt); if (cover_view_on()) p->third_person = 1; if (tape_moving()) cover_heard(p, cam_yaw); else g_cov.known = 0; }
    if (!g_tape.placed) { snapshot_prev_players(); g_tape.placed = 1; return; }
    render_prev_players[0] = *p;                          /* it is where it is: nothing left to blend */
    if (tape_moving()) { offline_guns_heard(guns); bigo_frame_heard(now_ms, men_were, packs_were); story_heard(); if (was_at && g_bigo.story.money < money_was) audio_play_taxi(2, p->x, p->y, p->z, p->x, p->y, p->z, 0.0f); }
    if (!more && !g_tape.over) { g_tape.over = 1; g_tape.drag = 0; play_awake(); }      /* the end: it stands still, and asks what next */
}

/* ---- its picture on the shelf ---- */
static int run_picture_worth(const PlayerState *me) {
    float s = sinf(cam_yaw * 0.0174533f), c = cosf(cam_yaw * 0.0174533f); int n = 0, near_ = 0, boss = 0;
    #define AHEAD_(X, Z, D) ((((X) - me->x) * -s + ((Z) - me->z) * -c) > 0.62f * (D))
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &local_state.players[i]; if (!p->active || p->state == STATE_DEAD) continue;
        float dx = p->x - me->x, dz = p->z - me->z, d = sqrtf(dx * dx + dz * dz);
        if (d < 90.0f && d > 3.0f && AHEAD_(p->x, p->z, d)) { n++; near_ += d < 28.0f; }
    }
    if (bigo_rig_fighting(&g_bigo.rig)) { float d = hypotf(g_bigo.rig.x - me->x, g_bigo.rig.z - me->z); boss |= d < 150.0f && AHEAD_(g_bigo.rig.x, g_bigo.rig.z, d); }
    if (bigo_duck_fighting(&g_bigo.duck)) { float d = hypotf(g_bigo.duck.x - me->x, g_bigo.duck.z - me->z); boss |= d < 150.0f && AHEAD_(g_bigo.duck.x, g_bigo.duck.z, d); }
    #undef AHEAD_
    return rp_picture_worth(n, near_, boss, me->state == STATE_DEAD);
}
/* the picture as it is now, small, into a file any viewer opens */
static int run_picture_take(const char *tape) {
    const int W = rp_picture_w(), H = rp_picture_h(), w = g_vp_w, h = g_vp_h; char path[160]; int ok = 0;
    unsigned char *px = w >= W && h >= H ? (unsigned char *)malloc((size_t)w * (size_t)h * 4u) : NULL, *out = (unsigned char *)malloc((size_t)(W * H) * 3u);
    if (px && out) {
        glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(g_vp_x, g_vp_y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {      /* a few of the pixels that go into each */
            int x0 = x * w / W, x1 = (x + 1) * w / W, y0 = y * h / H, y1 = (y + 1) * h / H, sx = (x1 - x0 + 3) / 4, sy = (y1 - y0 + 3) / 4, sum[3] = { 0, 0, 0 }, n = 0;
            for (int j = y0; j < y1; j += sy > 0 ? sy : 1) for (int i = x0; i < x1; i += sx > 0 ? sx : 1, n++) { const unsigned char *q = px + ((size_t)j * (size_t)w + (size_t)i) * 4u; for (int k = 0; k < 3; k++) sum[k] += q[k]; }
            for (int k = 0; k < 3; k++) out[((H - 1 - y) * W + x) * 3 + k] = (unsigned char)(sum[k] / (n ? n : 1));
        }
        bigo_tape_beside(tape, BIGO_TAPE_PICTURE, path, (int)sizeof path);
        FILE *f = fopen(path, "wb");
        if (f) { fprintf(f, "P6\n%d %d\n255\n", W, H); ok = fwrite(out, 3, (size_t)(W * H), f) == (size_t)(W * H); ok &= !fclose(f); }
    }
    free(px); free(out);
    return ok;
}
/* once a frame, when the world is drawn and nothing over it yet. A picture is taken as you arrive and whenever the cards come up (the run
 * stands still, so the moment it takes is not felt), and the liveliest one stays. A run from before there were pictures gets one as you watch */
static void run_picture_frame(const PlayerState *me) {
    static char of[160]; static int best, phase; static unsigned last;
    static struct { int stars, fares, dug, menu, why; unsigned end_ms, due; } d;      /* STORY has no cards: something happens, and in a moment it is taken */
    char path[160];
    if (!g_bigo_active || g_world_only_pass || g_broadcast_on || (g_tape.on ? g_tape.picture || !tape_moving() || g_stream_on : !bigo_tape_rolling())) return;
    if (g_tape.on) snprintf(path, sizeof path, "%s/%s.tape", BIGO_TAPE_DIR, g_tape.file); else snprintf(path, sizeof path, "%s", bigo_tape_path());
    if (strcmp(of, path)) { snprintf(of, sizeof of, "%s", path); best = -1; phase = BIGO_PHASE_DRAFT; last = 0; memset(&d, 0, sizeof d); d.fares = g_bigo.story.fares; d.dug = g_bigo.isles.dug_n; d.end_ms = g_bigo.story.job.end_ms; d.due = SDL_GetTicks() + 2500u; }
    unsigned now = SDL_GetTicks(); int was = phase, came = g_bigo.phase != phase; phase = g_bigo.phase;
    if (g_bigo.story.on && !g_tape.on) {
        const BigoStory *t = &g_bigo.story; const BigoJob *j = &t->job; int why = -1; unsigned in = 0;
        if (t->stars > d.stars && t->stars >= 3) why = 6, in = 5000u;      /* They are here by then */
        if (g_paused && !d.menu) why = 2;
        if (came && phase == BIGO_PHASE_SHOP) why = 1;
        if (came && phase == BIGO_PHASE_DEAD) why = 7, in = 700u;
        if (t->fares > d.fares) why = 3;
        if (j->end_ms != d.end_ms && (j->end == BIGO_JOB_PAID || j->end == BIGO_JOB_SLEPT)) why = 4;
        if (g_bigo.isles.dug_n > d.dug) why = 5, in = 900u;
        d.stars = t->stars; d.menu = g_paused; d.fares = t->fares; d.end_ms = j->end_ms; d.dug = g_bigo.isles.dug_n;
        if (why >= 0 && (!d.due || rp_picture_day(why, t->stars) > rp_picture_day(d.why, t->stars))) { d.why = why; d.due = now + in; }
        if (!d.due || now < d.due) return;
        d.due = 0u; int more = rp_picture_day(d.why, t->stars), worth = more + run_picture_worth(me);
        if (more < 0 || worth <= best || (last && d.why < 4 && now - last < (unsigned)rp_picture_gap_ms())) return;
        last = now; if (run_picture_take(path)) { best = worth; run_picture_forget(strrchr(path, '/') + 1); }
        return;
    }
    if (!((came && (phase == BIGO_PHASE_OFFER || (phase == BIGO_PHASE_PLAY && was == BIGO_PHASE_DRAFT))) || (g_tape.on && phase == BIGO_PHASE_PLAY && now - last > (unsigned)rp_picture_first_ms()))) return;
    last = now;
    int worth = run_picture_worth(me) + (g_bigo.story.on && g_bigo.story.stars >= 3 ? rp_picture_day(6, g_bigo.story.stars) : 0);
    if (worth <= best + (came || best < 0 ? 0 : 50)) return;
    if (run_picture_take(path)) { best = worth; run_picture_forget(strrchr(path, '/') + 1); }
}
#endif /* SHANKPIT_RUN_TAPE_HOST_H */
