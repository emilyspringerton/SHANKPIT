/* cozy_host.h -- SNUGPIT in the lobby (included by main.c after STORY's, story_host.h): the save file, starting it, its sounds, its keys. The
 * game itself is packages/simulation/bigo_cozy.c. The file is lines of text beside STORY's. There is nothing to lose, so there is no "are you
 * sure": it goes on where it was, in your bed or wherever the morning found you. */
#ifndef COZY_HOST_H
#define COZY_HOST_H
#include "bigo_cozy_draw.h"
#include "../../../packages/simulation/bigo_cozy_host.h"

#define COZY_FILE "var/bigo_cozy.txt"
#define COZY_SAVE 262144
#define COZY_TAP 0x31000000                /* a finger on the open menu, as a key nobody has: + what bigo_cozy_menu_at says */
char *skate_word(int);      /* bigo_skate_rules.c */
static int g_cozy_kept = 1;                /* what is on disk is what there is */
static int cozy_show(void) { return getenv("SHANKPIT_COZY_FRESH") || getenv("SHANKPIT_COZY_RICH") || getenv("SHANKPIT_COZY_HOUR") || getenv("SHANKPIT_COZY_FRIENDS") || getenv("SHANKPIT_COZY_STILL") || getenv("SHANKPIT_COZY_TOWN_DAYS") || getenv("SHANKPIT_COZY_TOWN_AT") || getenv("SHANKPIT_COZY_TOWN_MEET"); }      /* a debug view: never written over the game you have */
static int cozy_on(void) { return g_bigo_active && g_bigo.cozy.on; }

static int cozy_there(void) {      /* (the menu asks, every frame) */
    static unsigned looked; static int is; const unsigned now = SDL_GetTicks(); if (looked && now - looked < 700u) return is; looked = now | 1u; FILE *f = fopen(COZY_FILE, "rb"); is = f != NULL; if (f) fclose(f); return is;
}
static void cozy_forget(void) { remove("var/bigo_cozy.old.txt"); rename(COZY_FILE, "var/bigo_cozy.old.txt"); }      /* (the last one is still there, if you are sorry) */
static void cozy_keep(void) {
    static char b[COZY_SAVE]; FILE *f; int n = cozy_on() && !cozy_show() ? bigo_cozy_save(&g_bigo.cozy, &g_bigo.skate, &local_state.story_clock, b, (int)sizeof b) : 0;
    if (n <= 0) return;
    if (!(f = fopen(COZY_FILE ".new", "wb"))) return;
    int ok = fwrite(b, 1, (size_t)n, f) == (size_t)n; ok = fclose(f) == 0 && ok;
    if (ok) { remove(COZY_FILE); ok = rename(COZY_FILE ".new", COZY_FILE) == 0; }      /* (Windows does not rename over a file) */
    g_cozy_kept = ok;
}
/* after lobby_start_bigo_city has put the haven round you */
static int cozy_begin(unsigned now_ms) {
    static char b[COZY_SAVE]; int m = 0; PlayerState *hero = &local_state.players[0]; FILE *f = cozy_show() ? NULL : fopen(COZY_FILE, "rb");
    if (f) { m = (int)fread(b, 1, sizeof b - 1, f); fclose(f); } b[m > 0 ? m : 0] = 0;
    bigo_cozy_fresh = (unsigned)time(NULL) ^ (now_ms * 2654435761u); { const char *et = getenv("SHANKPIT_COZY_TOWN"); if (et && *et) bigo_cozy_fresh = (unsigned)strtoul(et, NULL, 0); }      /* who lives in the town: nobody you have met before (or, a debug view: always the same) */
    if (!bigo_cozy_start(&g_bigo, &local_state, &g_bigo_city, m > 0 ? b : NULL, now_ms)) return 0;
    {   /* debug views: SHANKPIT_START_POS="x,y,z,yaw"; SHANKPIT_COZY_RICH=1..6: that many of the village's projects stand, and there is some of everything */
        const char *sp = getenv("SHANKPIT_START_POS"), *er = getenv("SHANKPIT_COZY_RICH"), *eh = getenv("SHANKPIT_COZY_HOUR"); float x, y, z, yaw;
        const char *ea = getenv("SHANKPIT_COZY_AT");      /* =0..6: before that one of the village's spots, looking at it */
        if (ea && atoi(ea) >= 0 && atoi(ea) < SNUG_SPOTS) { float cx, cz, sx, sy, sz, d; bigo_isle_at(&g_bigo.cozy.home, 0, 0, &cx, &cz); bigo_cozy_spot(&g_bigo.cozy.home, atoi(ea), &sx, &sy, &sz); d = sqrtf((cx - sx) * (cx - sx) + (cz - sz) * (cz - sz)) + 0.01f; hero->x = sx + (cx - sx) / d * 5.0f; hero->z = sz + (cz - sz) / d * 5.0f; hero->y = sy + 0.5f; hero->yaw = atan2f(hero->x - sx, hero->z - sz) * 57.29578f; }
        if (ea && atoi(ea) == SNUG_SPOTS) { const BigoIsle *q = &g_bigo.cozy.home; hero->x = q->jx0 + 2.0f; hero->z = q->jz; hero->y = q->jy + 0.5f; hero->yaw = 90.0f; }      /* =7: the end of the jetty, looking out: to fish */
        if (getenv("SHANKPIT_COZY_SLAB") && g_bigo.cozy.home.slab) { float sx = 0, sz = 19, sw = -90; sscanf(getenv("SHANKPIT_COZY_SLAB"), "%f,%f,%f", &sx, &sz, &sw); hero->x = g_bigo.cozy.home.skx + sx; hero->z = g_bigo.cozy.home.skz + sz; bigo_isle_slab_y(&g_bigo.cozy.home, hero->x, hero->z, &hero->y); hero->y += 0.1f; hero->yaw = sw; }      /* ="x,z,yaw" from the middle of the slab */
        if (sp && sscanf(sp, "%f,%f,%f,%f", &x, &y, &z, &yaw) == 4) { hero->x = x; hero->y = y; hero->z = z; hero->yaw = yaw; bigo_city_apply(x, z, 1); }
        {   /* SHANKPIT_COZY_TOWN_DAYS=n: the town has had that many more days; SHANKPIT_COZY_TOWN_AT="u,v,yaw": there, units from the middle of its square */
            const char *ed = getenv("SHANKPIT_COZY_TOWN_DAYS"), *et = getenv("SHANKPIT_COZY_TOWN_AT"); BigoTownRun *w = &g_bigo.cozy.town; if (ed && w->has) { const int n = atoi(ed) > 2000 ? 2000 : atoi(ed); for (int k = 0; k < n * TOWN_BEATS; k++) bigo_town_beat(&w->t, k / 97 % 9 == 0); g_bigo.cozy.day += n; w->t.news = 0; w->t.said_n = 0; w->lesson = 8; bigo_town_run_tick(&g_bigo, &local_state, &g_bigo_city, now_ms, 0.016f); }
            if (getenv("SHANKPIT_COZY_TOWN_MEET") && w->has) {      /* =act[,n]: before the n-th of them who is at that (TA_*) */
                int act = 3, n = 0; sscanf(getenv("SHANKPIT_COZY_TOWN_MEET"), "%d,%d", &act, &n); if (eh) for (int k = 0; k < TOWN_BEATS && w->t.now % TOWN_BEATS != atoi(eh) * 6 + 1; k++) bigo_town_beat(&w->t, 0);
                for (int k = 0; k < 20 * TOWN_BEATS; k++) { int some = 0; for (int i = 0; i < TOWN_FOLK; i++) some += w->t.of[i].on && w->t.of[i].act == act; if (some > n) break; for (int b = 0; b < (eh ? TOWN_BEATS : 1); b++) bigo_town_beat(&w->t, 0); }
                hero->x = w->q.pad[0].x; hero->z = w->q.pad[0].z; w->there = 0; w->minute = -1; if (eh) day_night_clock_tick(&local_state.story_clock, ((atoi(eh) * 60 + 10 - day_night_clock_minute_of_day(&local_state.story_clock)) % 1440 + 1440) % 1440); bigo_town_run_tick(&g_bigo, &local_state, &g_bigo_city, now_ms, 0.016f); eh = NULL;
                for (int i = 0; i < TOWN_FOLK; i++) { const TownBody *q = &w->body[i]; if (!w->t.of[i].on || q->hid || w->t.of[i].act != act || n-- > 0) continue; const float a = (q->yaw + (act == 1 ? 60.0f : act == 6 ? 0.0f : 35.0f)) * 0.0174533f; hero->x = q->x + 5.0f * sinf(a); hero->z = q->z + 5.0f * cosf(a); hero->yaw = atan2f(hero->x - q->x, hero->z - q->z) * 57.29578f; bigo_city_apply(hero->x, hero->z, 1); hero->y = bigo_town_run_floor(&g_bigo_city, &w->q, hero->x, hero->z) + 0.4f; break; }
            }
            if (et && w->has && sscanf(et, "%f,%f,%f", &x, &z, &yaw) == 3) { hero->x = w->q.pad[0].x + x; hero->z = w->q.pad[0].z + z; hero->yaw = yaw; bigo_city_apply(hero->x, hero->z, 1); hero->y = bigo_town_run_floor(&g_bigo_city, &w->q, hero->x, hero->z) + 0.4f; }
        }
        if (er) { BigoCozy *c = &g_bigo.cozy; c->built = atoi(er) < 0 ? 0 : atoi(er) > SNUG_PROJECTS ? SNUG_PROJECTS : atoi(er); c->money = 500; for (int g = 0; g < SNUG_GOODS; g++) c->have[g][0] = g < SNUG_MADE ? 12 : 1; for (int k = 0; k < SNUG_SKILLS; k++) c->skill[k] = 300; for (int i = 0; i < SNUG_FOLK; i++) c->met[i] = 1; }
        g_bigo.cozy.minds.still = getenv("SHANKPIT_COZY_STILL") != NULL;      /* the neighbours stand where they always stood */
        if (getenv("SHANKPIT_COZY_FRIENDS")) for (int i = 0; i < SNUG_FOLK; i++) { g_bigo.cozy.met[i] = 1; g_bigo.cozy.minds.of[i].bond = atoi(getenv("SHANKPIT_COZY_FRIENDS")); }      /* =0..1000: so fond of you are they */
        if (getenv("SHANKPIT_COZY_FRIENDS")) for (int i = 0; i < TOWN_FOLK; i++) if (g_bigo.cozy.town.t.of[i].on) g_bigo.cozy.town.t.of[i].you = atoi(getenv("SHANKPIT_COZY_FRIENDS")) / 10;
        if (eh) day_night_clock_tick(&local_state.story_clock, ((atoi(eh) * 60 - day_night_clock_minute_of_day(&local_state.story_clock)) % 1440 + 1440) % 1440);
    }
    hero->current_weapon = wpn_req = WPN_KNIFE; cam_yaw = norm_yaw_deg(hero->yaw); cam_pitch = 0.0f; g_cozy_kept = 0;
    SDL_Log("COZYTOWN: day %d, $%d, %d projects, home at %.0f %.0f %.0f, %s", g_bigo.cozy.day, g_bigo.cozy.money, g_bigo.cozy.built, hero->x, hero->y, hero->z, m > 0 ? "going on" : "a new one");
    return 1;
}
/* once a frame, after the run's own */
static void cozy_frame(unsigned now_ms) {
    static unsigned keep_ms; static int spoke; if (!cozy_on()) return; BigoCozy *c = &g_bigo.cozy; PlayerState *hero = &local_state.players[0];
    hero->current_weapon = wpn_req = WPN_KNIFE;      /* there is nothing here to point one at */
    if ((c->turned && c->asleep_ms && now_ms - c->asleep_ms < 1700u) || (c->town.sail >= 10 && now_ms - c->town.sail_ms < 1400u)) { cam_yaw = norm_yaw_deg(hero->yaw); cam_pitch = 0.0f; }
    switch (c->heard) {
    case 1: audio_play_tone(523, 60, 0.10f); break;
    case 2: audio_play_tone(659, 110, 0.13f); audio_play_tone(988, 260, 0.10f); break;
    case 3: audio_play_tone(262, 150, 0.10f); break;
    case 4: audio_play_tone(880, 90, 0.18f); audio_play_tone(1175, 180, 0.16f); break;
    case 5: audio_play_tone(392, 700, 0.09f); audio_play_tone(494, 700, 0.08f); audio_play_tone(587, 900, 0.08f); break;
    default: break;
    }
    c->heard = 0;
    {   /* a tune, hummed: seven notes, half steps up from where it begins; and the quieter the further off he is (bigo_cozy_folk.c, hum) */
        static const char *const TUNE[6] = { "0402457", "7752420", "0077997", "024579c", "c975420", "0303757" }; static const float FROM[6] = { 330, 294, 262, 349, 220, 247 }; static int tune, note_; static unsigned next_; static float vol;
        if (c->minds.hum > 0 && c->minds.hum <= 6) { if (!tune || c->minds.hum_vol > vol) { tune = c->minds.hum; note_ = 0; next_ = now_ms; vol = c->minds.hum_vol; } c->minds.hum = 0; }
        if (tune && !g_paused && now_ms >= next_) { const char q = TUNE[tune - 1][note_]; const int up = q >= 'a' ? q - 'a' + 10 : q - '0'; audio_play_tone((int)(FROM[tune - 1] * powf(2.0f, (float)up / 12.0f)), note_ == 6 ? 520 : 230, 0.10f * vol); next_ = now_ms + 260u; if (++note_ > 6) { tune = 0; vol = 0; } }
    }
    if (getenv("SHANKPIT_COZY_FISH") && !g_paused && g_bigo.phase != BIGO_PHASE_SNUG && (c->act == SNUG_DO_CAST || c->act == SNUG_DO_PULL)) bigo_cozy_use(&g_bigo, &local_state, now_ms);      /* debug: it fishes by itself */
    if (c->speaker && c->words_ms != (unsigned)spoke) { static const int hz[SNUG_FOLK] = { 147, 440, 587, 220, 349 }; spoke = (int)c->words_ms; audio_play_tone(c->speaker >= TOWN_SPEAKS ? 170 + (int)(c->town.t.of[(c->speaker - TOWN_SPEAKS) % TOWN_FOLK].other % 260) : hz[(c->speaker - 1) % SNUG_FOLK], 120, 0.14f); }
    if (c->keep || now_ms - keep_ms > 15000u) { if (c->keep || !g_paused) cozy_keep(); c->keep = 0; keep_ms = now_ms; }
}
/* its keys, before the run's; 1 when it was one of them */
static int cozy_key(SDL_Keycode k) {
    unsigned now = SDL_GetTicks(); if (!cozy_on()) return 0;
    if (g_bigo.phase == BIGO_PHASE_SNUG) {
        int all = (SDL_GetModState() & KMOD_SHIFT) != 0, tap = k >= COZY_TAP && k < COZY_TAP + 0x1000 ? (int)(k - COZY_TAP) : 0; if (g_paused) return 0;
        if (tap >= 100) { int to = tap - 100; if (to == g_bigo.cozy.sel) k = SDLK_e; else { bigo_cozy_move(&g_bigo, to - g_bigo.cozy.sel, 0); if (g_bigo.cozy.sel != to) bigo_cozy_move(&g_bigo, to - g_bigo.cozy.sel, 0); return 1; } }
        else if (tap >= 50) { bigo_cozy_move(&g_bigo, 0, tap - 50 - g_bigo.cozy.page); return 1; }
        else if (tap) k = tap == BIGO_COZY_AT_DO ? SDLK_e : tap == BIGO_COZY_AT_ALL ? SDLK_r : SDLK_ESCAPE;
        switch (k) {
        case SDLK_e: case SDLK_RETURN: case SDLK_KP_ENTER: g_story_e = 1; bigo_cozy_do(&g_bigo, &local_state, all, now); break;
        case SDLK_r: bigo_cozy_do(&g_bigo, &local_state, 1, now); break;
        case SDLK_w: case SDLK_UP: bigo_cozy_move(&g_bigo, -1, 0); break;
        case SDLK_s: case SDLK_DOWN: bigo_cozy_move(&g_bigo, 1, 0); break;
        case SDLK_a: case SDLK_LEFT: bigo_cozy_move(&g_bigo, 0, -1); break;
        case SDLK_d: case SDLK_RIGHT: case SDLK_TAB: bigo_cozy_move(&g_bigo, 0, 1); break;
        case SDLK_ESCAPE: case SDLK_b: case SDLK_f: bigo_cozy_close(&g_bigo, now); break;
        default: break;
        }
        return 1;
    }
    if (g_paused || local_state.players[0].in_vehicle) return 0;
    {   /* the skateboard: H on and off; in the air Q and 3 are what a click is (a controller's X comes as a 3) */
        BigoSkate *q = &g_bigo.skate; PlayerState *hero = &local_state.players[0];
        if (k == SDLK_h) { if (g_bigo.cozy.asleep_ms || g_bigo.phase != BIGO_PHASE_PLAY) return 1; g_bigo.cozy.sitting = 0; const int is = bigo_skate_toggle(&g_bigo, hero, now); if (is < 0 && hero->swims == 2) bigo_run_toast(&g_bigo, now, skate_word(7)); return 1; }
        if (q->on && q->air && (k == SDLK_q || k == SDLK_3)) { q->want_flip = 1; return 1; }
        if (q->on && k == SDLK_3 && fabsf(q->v) > 0.1f) return 1;      /* (X rolling along is a push, and not the third thing one could say) */
    }
    if (k == SDLK_e) { g_story_e = 1; bigo_cozy_use(&g_bigo, &local_state, now); return 1; }
    if (k == SDLK_q) { bigo_cozy_kind(&g_bigo, &local_state, now); return 1; }
    if (k == SDLK_b) { bigo_cozy_bag(&g_bigo, now); return 1; }
    { const int s = k >= SDLK_1 && k <= SDLK_3 ? (int)(k - SDLK_1) : k >= SDLK_KP_1 && k <= SDLK_KP_3 ? (int)(k - SDLK_KP_1) : -1; if (s >= 0) { bigo_cozy_choose(&g_bigo, &local_state.players[0], s, now); return 1; } }      /* what you could say */
    return 0;
}
/* the menu is up, or another city comes: what you had when you left it */
static void cozy_left(void) { if (!g_cozy_kept || cozy_on()) cozy_keep(); }
#endif
