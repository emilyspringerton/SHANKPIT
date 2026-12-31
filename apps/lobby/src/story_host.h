/* story_host.h -- STORY in the lobby (included by main.c after BIG_O's glue): the save file, starting it, the mornings after. The game
 * itself is packages/simulation/bigo_story.c. The file is a few lines of text beside the best score; what you have is kept, and you
 * always begin at home. */
#ifndef STORY_HOST_H
#define STORY_HOST_H

#define STORY_FILE "var/bigo_story.txt"
int story_city(void); int job_who(int);
static int g_story_e;                      /* that E was a door, a bed, a counter: until it is let go it is not the gun's too */
static int g_story_kept = 1;               /* what is on disk is what there is */

static int story_saved(char *out, int n) {
    FILE *f = fopen(STORY_FILE, "rb"); int m = 0;
    if (f) { m = (int)fread(out, 1, (size_t)n - 1, f); fclose(f); }
    out[m > 0 ? m : 0] = 0;
    return m > 0;
}
static void story_keep(void) {
    if (g_tape.on) return;                 /* a day that is only being watched: what is on disk is yours, and has nothing to do with it */
    char b[2560]; FILE *f; int n = g_bigo_active && g_bigo.story.on ? bigo_story_save(&g_bigo, &local_state, b, (int)sizeof b) : 0;
    if (n <= 0) return;
    g_story_kept = 1;
    if (!(f = fopen(STORY_FILE ".new", "wb"))) return;
    int ok = fwrite(b, 1, (size_t)n, f) == (size_t)n; ok = fclose(f) == 0 && ok;
    if (ok) { remove(STORY_FILE); rename(STORY_FILE ".new", STORY_FILE); }      /* (Windows does not rename over a file) */
}
static int g_story_day, g_story_money;     /* what the menu says of it */
static int story_there(void) {
    static unsigned looked; static int is; unsigned now = SDL_GetTicks();
    if (looked && now - looked < 700u) return is;
    char b[2560]; const char *d, *m;
    looked = now | 1u; is = story_saved(b, (int)sizeof b);
    d = strstr(b, "\nday "); m = strstr(b, "\nmoney "); g_story_day = d ? atoi(d + 5) : 1; g_story_money = m ? atoi(m + 7) : 0;
    return is;
}
static void story_forget(void) { remove(STORY_FILE); }

/* after lobby_start_bigo_city has put you in the city of your story */
static void story_begin(unsigned now_ms) {
    char b[2560]; PlayerState *hero = &local_state.players[0];
    int had = story_saved(b, (int)sizeof b);
    bigo_story_start(&g_bigo, &local_state, &g_bigo_city, had && !getenv("SHANKPIT_STORY_FRESH") ? b : NULL, now_ms);
    {   /* debug views: SHANKPIT_START_POS="x,y,z,yaw" here too; SHANKPIT_STORY_CASH=dollars, SHANKPIT_STORY_HEAT=points */
        const char *sp = getenv("SHANKPIT_START_POS"), *ec = getenv("SHANKPIT_STORY_CASH"), *eh = getenv("SHANKPIT_STORY_HEAT"); float x, y, z, yaw;
        if (sp && sscanf(sp, "%f,%f,%f,%f", &x, &y, &z, &yaw) == 4) { hero->x = x; hero->y = y; hero->z = z; hero->yaw = yaw; bigo_city_apply(x, z, 1); }
        if (ec) g_bigo.story.money = atoi(ec);
        if (eh) { g_bigo.story.heat = atoi(eh); g_bigo.story.seen_ms = now_ms; g_bigo.story.last_x = hero->x; g_bigo.story.last_y = hero->y; g_bigo.story.last_z = hero->z; }
    }
    if (g_bigo.story.job.done >> BIGO_COUNSEL_JOB & 1u) {      /* what he wrote is still there, and read */
        Phone *p = &g_story_phone; int have = 0; for (int k = 0; k < p->message_count; k++) have |= p->messages[k] == PHONE_MSG_GUNN || p->messages[k] == PHONE_MSG_GUNN_PAID;
        if (!have && p->message_count < BP_MAX_MESSAGES) p->messages[p->message_count++] = PHONE_MSG_GUNN;
    }
    hero->current_weapon = wpn_req = bigo_story_owns(&g_bigo, WPN_AR) ? WPN_AR : WPN_MAGNUM;
    cam_yaw = norm_yaw_deg(hero->yaw); cam_pitch = 0.0f;
    g_story_kept = 0;
    SDL_Log("STORY: day %d, $%d, home at %.0f %.0f %.0f, %s", g_bigo.story.day, g_bigo.story.money, g_bigo.story.home_x, g_bigo.story.home_y, g_bigo.story.home_z, had ? "going on" : "a new one");
}

/* ---- your days are kept (run_tape_host.h): each is a tape of its own, from when you wake until you sleep, die or leave ---- */
static unsigned g_story_tell_ms;           /* when to say so, 0 not */
static void story_day_begins(int kept, unsigned now_ms) {      /* kept: the one before it is in RUNS now */
    static int told; tape_record_start((unsigned)story_city(), now_ms);
    if (kept && !told) { told = 1; g_story_tell_ms = now_ms + 5200u; }      /* once is enough */
}
/* somebody speaks: a tone to each. In a day that is watched as well: which line it is, and not when it began, is what counts */
static void story_heard(void) {
    static const int hz[5] = { 587, 330, 196, 98, 147 }, ms[5] = { 70, 60, 260, 190, 110 };
    static int said = -1; const BigoJob *j = &g_bigo.story.job; int now = j->say_n > 0 ? j->say : -1;
    if (now >= 0 && now != said) { int who = job_who(now) % 5; audio_play_tone(hz[who], ms[who], who == 3 ? 0.30f : 0.16f); }
    said = now;
}

/* once a frame, after the run's own */
static void story_frame(unsigned now_ms) {
    static unsigned keep_ms; static int hour_was = -1, money_was;
    if (!g_bigo.story.on) return;
    BigoStory *t = &g_bigo.story; PlayerState *hero = &local_state.players[0];
    if (g_bigo.phase == BIGO_PHASE_DEAD && now_ms - g_bigo.end_ms > 4600u) {       /* 08:00 */
        if (!bigo_city_apply(t->home_x, t->home_z, 1)) return;
        for (int k = 0; k < MAX_BUGGIES; k++) if (local_state.buggies[k].active && local_state.buggies[k].occupant_player_id == 0) local_state.buggies[k].occupant_player_id = -1;
        phys_respawn(hero, now_ms);
        hero->scene_id = SCENE_CUSTOM_LEVEL;
        bigo_story_wake(&g_bigo, &local_state, 1, now_ms);
        cam_yaw = norm_yaw_deg(hero->yaw); cam_pitch = 0.0f; death_cam_blend = 0.0f;
        story_keep();
        bigo_tape_stop(&g_bigo, BIGO_TAPE_DIED); story_day_begins(bigo_tape_last() != NULL, now_ms);
    }
    if (g_story_tell_ms && now_ms >= g_story_tell_ms) { g_story_tell_ms = 0; bigo_run_toast(&g_bigo, now_ms, "THAT DAY IS KEPT: WATCH IT IN RUNS"); }
    story_heard();
    {   /* GUNN's business: what you carry for him is in CARGO, and what he writes is in MESSAGES (bigo_counsel.h) */
        static unsigned paid, got; const BigoCounsel *g = &t->counsel; int item = BP_KEY_BLACK_SHELL;
        phone_key_items(&g_story_phone, &item, bigo_counsel_cargo(&g_bigo));
        if (g->shell_ms != got) { got = g->shell_ms; if (got) { audio_play_tone(740, 160, 0.18f); audio_play_tone(1109, 420, 0.14f); story_keep(); } }
        if (g->paid_ms != paid) { paid = g->paid_ms; if (paid) phone_notify(&g_story_phone, g->had ? PHONE_MSG_GUNN_PAID : PHONE_MSG_GUNN, now_ms); }
    }
    for (int k = 0; k < MAX_BUGGIES; k++) {      /* somebody is waiting for somebody to get out of the road */
        static unsigned honked[MAX_BUGGIES]; const BigoDriver *d = &t->traffic.d[k]; const BuggyState *b = &local_state.buggies[k];
        if (!d->man || d->honk_ms == honked[k]) continue;
        honked[k] = d->honk_ms; float dx = b->x - hero->x, dz = b->z - hero->z, far_ = sqrtf(dx * dx + dz * dz);
        if (d->honk_ms && far_ < 110.0f) { int hz = 330 + 24 * (b->street % 5); float gain = 0.34f * (1.0f - far_ / 110.0f); audio_play_tone(hz, 300, gain); audio_play_tone(hz * 5 / 4, 300, gain * 0.8f); }
    }
    /* a gun you have not got does not come to your hand */
    if (!bigo_story_owns(&g_bigo, wpn_req)) wpn_req = hero->current_weapon;
    if (!bigo_story_owns(&g_bigo, wpn_req)) wpn_req = WPN_KNIFE;
    int hour = day_night_clock_minute_of_day(&local_state.story_clock) / 60;
    if (g_bigo.phase != BIGO_PHASE_DEAD && (now_ms - keep_ms > 12000u || t->money != money_was || (hour_was >= 0 && abs(hour - hour_was) > 1))) { keep_ms = now_ms; money_was = t->money; story_keep(); }
    hour_was = hour;
}

/* its keys, before the run's; 1 when it was one of them */
static int story_key(SDL_Keycode k) {
    unsigned now = SDL_GetTicks(); const PlayerState *lp = &local_state.players[0];
    if (!g_bigo.story.on) return 0;
    if (g_bigo.phase == BIGO_PHASE_DEAD) return 1;
    if (g_bigo.phase == BIGO_PHASE_SHOP) {
        int take = k == SDLK_1 || k == SDLK_KP_1 ? 1 : k == SDLK_2 || k == SDLK_KP_2 ? 2 : k == SDLK_3 || k == SDLK_KP_3 ? 3 : 0;
        if (take) {
            if (bigo_story_buy(&g_bigo, &local_state, take - 1, now)) { audio_play_taxi(2, lp->x, lp->y, lp->z, lp->x, lp->y, lp->z, 0.0f); wpn_req = lp->current_weapon; }
            else audio_play_taxi(4, lp->x, lp->y, lp->z, lp->x, lp->y, lp->z, 0.0f);
            g_bigo_cards_ms = now;
        } else if (k == SDLK_e || k == SDLK_ESCAPE || k == SDLK_f) bigo_story_leave_shop(&g_bigo, now);
        return 1;
    }
    if (k == SDLK_e && !g_paused && bigo_treasure_use(&g_bigo, &local_state, now)) { g_story_e = 1; return 1; }
    if (k == SDLK_e && g_bigo.story.at != BIGO_AT_NOWHERE && !lp->in_vehicle && !g_paused) {
        const int bed = g_bigo.story.at == BIGO_AT_BED && !g_bigo.story.stars && g_bigo.phase == BIGO_PHASE_PLAY; int kept = 0;
        if (bed) kept = bigo_tape_stop(&g_bigo, BIGO_TAPE_SLEPT) != NULL;      /* the day ends as you lie down; the next begins as you get up */
        g_story_e = 1; if (bigo_story_use(&g_bigo, &local_state, now) && g_bigo.phase != BIGO_PHASE_SHOP) story_keep();
        if (bed) story_day_begins(kept, now);
        return 1; }
    if (k == SDLK_q) {         /* there is no ultimate here; there may be a case */
        int had = g_bigo.story.job.on;
        if (!g_paused && bigo_job_check(&g_bigo, &local_state, now) && had && !g_bigo.story.job.on) { audio_play_taxi(4, lp->x, lp->y, lp->z, lp->x, lp->y, lp->z, 0.0f); story_keep(); }
        return 1;
    }
    return 0;
}
/* the menu is up: what you had when you left it */
static void story_left(void) { if (!g_story_kept) { story_keep(); g_story_kept = 1; } }
#endif
