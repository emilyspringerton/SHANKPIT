/* apps/lobby/src/run_player.h -- the controls over a run being watched (run_tape_host.h plays it).
 *
 * Founder 2026-12-25: "give some controls on the playback screen like it's a youtube video". What people know from there, and it works the
 * same: a bar to click or drag along, with the lively parts standing out over it and a mark for every boss and level; play, ten seconds
 * back and on, the run before and the one after, sound, speed, full screen; the controls go away while you watch and come back when you
 * move or tap; two taps on a side skip; it goes on from where you left it. And what only this can do: no HUD, other cameras, a clip.
 * Keys as there: SPACE K play, J L and the arrows skip, 0..9 a tenth, < > speed, M sound, F full screen, and N P the next and the last run,
 * H the HUD, C the camera, , . one picture while it is held. What a tap or a key means is PARENA (run_player_rules.prn). Included once.
 *
 * Founder 2026-12-26: "story mode replays runs with nice affordances very thoughtful very demure". For a day of STORY, which is long and
 * mostly walking and driving about: the hour in the city beside the time, and its light along the bar; what happened as chapters (the name
 * beside the time opens the list of them, SHIFT and the arrows go from one to the next; a run of ARCADE has them too); where nothing at all
 * happens for a while, a small way over it (ENTER); a star to keep the day; and the next one is the day that came after. */
#ifndef SHANKPIT_RUN_PLAYER_H
#define SHANKPIT_RUN_PLAYER_H

enum { PL_NONE = 0, PL_PICTURE, PL_BAR, PL_PREV, PL_PLAY, PL_NEXT, PL_BACK, PL_ON, PL_SOUND, PL_SPEED, PL_HUD, PL_CAMERA, PL_CLIP, PL_FULL, PL_LEAVE, PL_BIG, PL_AGAIN, PL_END_NEXT, PL_END_ALL, PL_FLASH_HELD_ /* two bars, only a sign */, PL_CHAPTERS, PL_QUIET, PL_STAR, PL_LIST /* the list of chapters, but none of them */, PL_RATE = 100 /* + which */, PL_CHAPTER = 200 /* + which */ };
static struct {
    unsigned awake;                                      /* when they last touched anything */
    int touch, hover, menu; float mx, my;                /* fingers, not a mouse; what the mouse is over; the speeds are open */
    int down, el, moved; float x0, y0; unsigned down_ms;
    unsigned tap_ms; int tap_side;                       /* the last tap on the picture */
    int drag_ms; unsigned drag_at;                       /* the place under the finger, and when the picture last followed */
    int flash; unsigned flash_ms; int flash_n;           /* a sign in the middle: PL_*, how many seconds */
    unsigned from_ms; int from;                          /* it went on from here */
    unsigned over_ms; int still;                         /* the sound is held too */
    int list; float list_at, list_at0;                   /* the chapters are open; how far down, in rows */
    float name_x, name_w;                                /* where the chapter's name is, in the row */
    int quiet_to; unsigned quiet_ms; int quiet_of;       /* the way over the quiet: to where; since when it is offered, and for which quiet */
} g_play;

static void play_awake(void) { g_play.awake = SDL_GetTicks(); }
static void play_begin(int from) {      /* a run begins to play */
#ifdef SHANKPIT_TOUCH
    int touch = 1;
#else
    int touch = g_play.touch;
#endif
    memset(&g_play, 0, sizeof g_play); g_play.touch = touch; g_play.from = from; g_play.from_ms = SDL_GetTicks(); play_awake();
}
static void play_flash(int what, int n) { unsigned now = SDL_GetTicks(); g_play.flash_n = g_play.flash == what && now - g_play.flash_ms < 700u ? g_play.flash_n + n : n; g_play.flash = what; g_play.flash_ms = now; }
static int play_shown(void) { return g_tape.held || g_tape.over || g_tape.drag || g_play.menu || g_play.list || SDL_GetTicks() - g_play.awake < (unsigned)rp_hide_ms(); }
static int play_can_clip(void) { static int can = -1; if (can < 0) can = stream_out_ffmpeg_available(); return can; }

/* ---- where they are ---- */
#define PL_BAR_X 32.0f
#define PL_BAR_W 1216.0f
#define PL_BAR_Y 86.0f
#define PL_ROW 38.0f
#define PL_STAR_X 1192.0f
static float play_x(int el) {      /* the middle of a button in the row, 0: it is not there */
    const int full = !g_play.touch; static const float mouse[] = { 52.0f, 108.0f, 164.0f, 230.0f, 288.0f, 346.0f }, finger[] = { 58.0f, 122.0f, 186.0f, 262.0f, 326.0f, 394.0f }; const float *left = full ? mouse : finger;      /* a mouse needs less room: that is the chapter's */
    switch (el) {
    case PL_PREV: return left[0]; case PL_PLAY: return left[1]; case PL_NEXT: return left[2]; case PL_BACK: return left[3]; case PL_ON: return left[4]; case PL_SOUND: return left[5];
    case PL_FULL: return full ? 1222.0f : 0.0f; case PL_CAMERA: return full ? 1164.0f : 1212.0f; case PL_HUD: return full ? 1106.0f : 1140.0f;
    case PL_SPEED: return full ? 1040.0f : 1056.0f; case PL_CLIP: return full && play_can_clip() ? 974.0f : 0.0f;
    default: return 0.0f;
    }
}
#define PL_RATE_H 44.0f
static float play_rate_y(int i) { return 78.0f + PL_RATE_H * (float)i; }
/* the chapters: a list over their name */
#define PL_LIST_W 460.0f
#define PL_LIST_ROW 42.0f
#define PL_LIST_MOST 11
#define PL_LIST_Y 116.0f
static int play_list_rows(void) { int n = bigo_reel()->marks; return n < PL_LIST_MOST ? n : PL_LIST_MOST; }
static float play_list_x(void) { float x = g_play.name_x - 18.0f; return x < 32.0f ? 32.0f : x > 1248.0f - PL_LIST_W ? 1248.0f - PL_LIST_W : x; }
static void play_list_to(float at) { float most = (float)(bigo_reel()->marks - play_list_rows()); g_play.list_at = at > most ? most : at; if (g_play.list_at < 0.0f) g_play.list_at = 0.0f; }
static int play_list_hit(float x, float y) {      /* which, -1 none, -2: not on the list at all */
    float h = PL_LIST_ROW * (float)play_list_rows(), lx = play_list_x();
    if (x < lx || x > lx + PL_LIST_W || y < PL_LIST_Y - 8.0f || y > PL_LIST_Y + h + 8.0f) return -2;
    int k = (int)floorf((PL_LIST_Y + h - y) / PL_LIST_ROW + g_play.list_at); return k >= 0 && k < bigo_reel()->marks && y >= PL_LIST_Y && y <= PL_LIST_Y + h ? k : -1;
}
/* the way over the quiet, at the right */
#define PL_QUIET_Y 132.0f
#define PL_QUIET_H 46.0f
static float play_quiet_w(void) { return lang_width(tr("SKIP THE QUIET"), 2.3f) + 128.0f; }
static int play_quiet_shown(void) { return g_play.quiet_to > 0 && !g_tape.over && !g_tape.drag && !g_play.menu && (play_shown() || SDL_GetTicks() - g_play.quiet_ms < (unsigned)rp_quiet_shown_ms()); }
static int play_near(float x, float y, float cx, float cy, float r) { return fabsf(x - cx) <= r && fabsf(y - cy) <= r; }
static int play_hit(float x, float y) {
    if (g_play.menu) { float sx = play_x(PL_SPEED); for (int i = 0; i < rp_speeds(); i++) if (fabsf(x - sx) < 90.0f && y >= play_rate_y(i) && y < play_rate_y(i) + PL_RATE_H) return PL_RATE + i; }
    if (g_play.list) { int k = play_list_hit(x, y); if (k >= 0) return PL_CHAPTER + k; if (k == -1) return PL_LIST; }
    if (play_quiet_shown() && x > 1248.0f - play_quiet_w() - 8.0f && x < 1256.0f && y > PL_QUIET_Y - 8.0f && y < PL_QUIET_Y + PL_QUIET_H + 8.0f) return PL_QUIET;
    if (!play_shown()) return PL_PICTURE;
    if (g_tape.over) { if (play_near(x, y, 640.0f, 390.0f, 92.0f)) return PL_AGAIN; if (fabsf(x - 1000.0f) < 160.0f && y > 270.0f && y < 510.0f && runs_beside(1) >= 0) return PL_END_NEXT; if (fabsf(x - 280.0f) < 160.0f && fabsf(y - 390.0f) < 60.0f) return PL_END_ALL; }
    if (y > 636.0f && x < 118.0f) return PL_LEAVE;
    if (play_near(x, y, PL_STAR_X, 678.0f, 34.0f)) return PL_STAR;
    if (y >= PL_BAR_Y - 14.0f && y <= PL_BAR_Y + (g_play.touch ? 30.0f : 22.0f)) return PL_BAR;
    if (y < PL_BAR_Y - 14.0f && g_play.name_w > 0.0f && x >= g_play.name_x - 14.0f && x <= g_play.name_x + g_play.name_w + 14.0f) return PL_CHAPTERS;
    if (y < PL_BAR_Y - 14.0f) { static const int row[11] = { PL_PREV, PL_PLAY, PL_NEXT, PL_BACK, PL_ON, PL_SOUND, PL_SPEED, PL_HUD, PL_CAMERA, PL_CLIP, PL_FULL }; for (int i = 0; i < 11; i++) { float c = play_x(row[i]); if (c > 0.0f && fabsf(x - c) <= (row[i] == PL_SPEED ? 40.0f : g_play.touch ? 32.0f : 28.0f)) return row[i]; } return PL_NONE; }
    if (g_play.touch && !g_tape.over && play_near(x, y, 640.0f, 380.0f, 74.0f)) return PL_BIG;
    return PL_PICTURE;
}
static int play_mark_small(int k);
static int play_bar_ms(float x) {      /* near a mark it is the mark, a moment before it */
    int len = tape_len(), ms = rp_bar_ms((int)(x - PL_BAR_X), (int)PL_BAR_W, len); const BigoReel *r = bigo_reel();
    for (int i = 0; i < r->marks; i++) if (!play_mark_small(r->mark[i].kind) && fabsf(PL_BAR_X + (float)rp_bar_px(r->mark[i].ms, (int)PL_BAR_W, len) - x) < 8.0f) return r->mark[i].ms > 2000 ? r->mark[i].ms - 2000 : 0;
    return ms;
}

/* ---- what they do ---- */
static void play_hold(int on) { if (g_tape.over) return; g_tape.held = on; play_flash(PL_PLAY, 0); }
static void play_skip(int ms, int show) { int at = g_tape.pos + ms, len = tape_len(); if (ms > 0 && g_tape.over) return; if (show) play_flash(ms < 0 ? PL_BACK : PL_ON, abs(ms) / 1000); if (at >= len - 60 && ms > 0) at = len - 60; tape_goto(at, 1); }
static void play_speed(int i) { g_tape.speed = i < 0 ? 0 : i >= rp_speeds() ? rp_speeds() - 1 : i; play_flash(PL_SPEED, 0); }
static void play_camera(void) {
    g_tape.cam = (g_tape.cam + 1) % 3; g_tape.desk = 0;
    if (g_tape.cam == 2) { broadcast_set(1); g_camrig.auto_cut = 1; } else { broadcast_set(0); if (!g_tape.cam) g_tape.placed = 0; }      /* as it was played: the zoom of that moment comes back */
    play_flash(PL_CAMERA, 0);
}
static void play_run(int d) {
    int k = runs_beside(d); if (k < 0) return;
    tape_put_away(); runs_play(k, 0);
}
/* to a chapter: a moment before it, so that it is seen to happen */
static int play_mark_ms(int k) { int ms = bigo_reel()->mark[k].ms - 1500; return ms > 0 ? ms : 0; }
static void play_chapter(int d) {      /* the next one, or this one's beginning, or the one before it */
    const BigoReel *r = bigo_reel(); int k;
    if (d > 0) { for (k = 0; k < r->marks && play_mark_ms(k) <= g_tape.pos + 400; k++) { } if (k < r->marks) { tape_goto(play_mark_ms(k), 1); play_flash(PL_ON, 0); } }
    else { for (k = r->marks - 1; k >= 0 && play_mark_ms(k) >= g_tape.pos - 2500; k--) { } tape_goto(k >= 0 ? play_mark_ms(k) : 0, 1); play_flash(PL_BACK, 0); }
}
static void play_act(int el) {
    play_awake();
    if (el >= PL_CHAPTER) { int k = el - PL_CHAPTER; g_play.list = 0; if (k < bigo_reel()->marks) { tape_goto(play_mark_ms(k), 1); g_tape.held = 0; } return; }
    if (el >= PL_RATE) { play_speed(el - PL_RATE); g_play.menu = 0; return; }
    if (el == PL_LIST) return;
    if (el != PL_SPEED) g_play.menu = 0;
    if (el != PL_CHAPTERS) g_play.list = 0;
    switch (el) {
    case PL_PLAY: case PL_BIG: if (!g_tape.over) { play_hold(!g_tape.held); break; }   /* fall through: over, it plays again */
    case PL_AGAIN: tape_goto(0, 1); g_tape.held = 0; break;
    case PL_CHAPTERS: g_play.list = !g_play.list && bigo_reel()->marks > 0; if (g_play.list) play_list_to((float)(bigo_reel_mark_at(g_tape.pos + 1600) - PL_LIST_MOST / 2)); break;
    case PL_QUIET: if (g_play.quiet_to > 0) { int s_ = (g_play.quiet_to - g_tape.pos) / 1000; tape_goto(g_play.quiet_to, 1); g_play.quiet_to = 0; play_flash(PL_ON, s_); } break;
    case PL_STAR: run_star(g_runs.sel); break;
    case PL_PREV: if (g_tape.pos > 4000 || runs_beside(-1) < 0) { tape_goto(0, 1); play_flash(PL_PREV, 0); } else play_run(-1); break;      /* its own beginning first, as everywhere */
    case PL_NEXT: case PL_END_NEXT: play_run(1); break;
    case PL_BACK: play_skip(-rp_skip_ms(0), 1); break;
    case PL_ON: play_skip(rp_skip_ms(0), 1); break;
    case PL_SOUND: g_tape.mute = !g_tape.mute; audio_mute(g_tape.mute); play_flash(PL_SOUND, 0); break;
    case PL_SPEED: g_play.menu = !g_play.menu; break;
    case PL_HUD: g_tape.clean = !g_tape.clean; play_flash(PL_HUD, 0); break;
    case PL_CAMERA: play_camera(); break;
    case PL_CLIP: g_tape.held = 0; if (!g_stream_on) g_tape.cam = 2; stream_set(!g_stream_on); break;
    case PL_FULL: toggle_fullscreen(); break;
    case PL_LEAVE: case PL_END_ALL: tape_play_stop(); break;
    default: break;
    }
}
static int tape_play_key(SDL_Keycode k) {
    int shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
    if (k >= SDLK_F2 && k <= SDLK_F5) { if (k != SDLK_F2) g_tape.desk = k != SDLK_F3 || !g_broadcast_on; return 0; }      /* the broadcast cameras with their desk, and the stream: a clip for the trailer */
    if (g_broadcast_on && g_tape.desk && !shift && (k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET || k == SDLK_TAB || (!g_tape.held && (k == SDLK_COMMA || k == SDLK_PERIOD)))) return 0;
    play_awake();
    if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE || k == SDLK_AC_BACK) {
        if (g_play.menu || g_play.list) { if (pad_menu_kind()) g_play.hover = g_play.menu ? PL_SPEED : PL_CHAPTERS; g_play.menu = g_play.list = 0; }
        else if (pad_menu_kind() && g_play.hover != PL_NONE && !g_tape.over) g_play.hover = PL_NONE; else tape_play_stop(); }
    else if (k == SDLK_SPACE || k == SDLK_k) play_act(PL_PLAY);
    else if (k == SDLK_j) play_act(PL_BACK);
    else if (k == SDLK_l) play_act(PL_ON);
    else if (shift && (k == SDLK_LEFT || k == SDLK_RIGHT)) play_chapter(k == SDLK_LEFT ? -1 : 1);
    else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) play_act(PL_QUIET);
    else if (k == SDLK_v) { play_act(PL_CHAPTERS); if (pad_menu_kind()) { int m = bigo_reel_mark_at(g_tape.pos + 1600); g_play.hover = g_play.list ? PL_CHAPTER + (m > 0 ? m : 0) : PL_NONE; } }
    else if (k == SDLK_s) play_act(PL_STAR);
    else if (k == SDLK_LEFT) play_skip(-rp_skip_ms(1), 1);
    else if (k == SDLK_RIGHT) play_skip(rp_skip_ms(1), 1);
    else if (k == SDLK_LESS || (shift && k == SDLK_COMMA)) play_speed(rp_speed_step(g_tape.speed, -1));
    else if (k == SDLK_GREATER || (shift && k == SDLK_PERIOD)) play_speed(rp_speed_step(g_tape.speed, 1));
    else if (k == SDLK_COMMA || k == SDLK_PERIOD) { if (!g_tape.over) g_tape.held = 1; play_skip(k == SDLK_COMMA ? -rp_skip_ms(2) : rp_skip_ms(2), 0); }
    else if (k >= SDLK_0 && k <= SDLK_9) tape_goto((int)((long long)tape_len() * (k - SDLK_0) / 10), 1);
    else if (k == SDLK_HOME) tape_goto(0, 1);
    else if (k == SDLK_END) tape_goto(tape_len() - 1000, 1);
    else if (k == SDLK_m) play_act(PL_SOUND);
    else if (k == SDLK_h) play_act(PL_HUD);
    else if (k == SDLK_c) play_act(PL_CAMERA);
    else if (k == SDLK_f) play_act(PL_FULL);
    else if (k == SDLK_n) play_act(PL_NEXT);
    else if (k == SDLK_p) play_run(-1);
    return 1;                                            /* nobody is playing: the rest do nothing */
}
/* a controller (pad_rules.prn): the D-pad is the arrows, five seconds back and on, until it goes up or down to the buttons; then a light
 * goes from one to the next, and A presses it. 1: it was something */
static int play_pad(int code) {
    static const int ROW[] = { PL_PREV, PL_PLAY, PL_NEXT, PL_BACK, PL_ON, PL_SOUND, PL_CHAPTERS, PL_CLIP, PL_SPEED, PL_HUD, PL_CAMERA, PL_FULL }, TOP[] = { PL_LEAVE, PL_STAR }, END[] = { PL_END_ALL, PL_AGAIN, PL_END_NEXT };
    const int d = code == pad_code_up() ? 1 : code == pad_code_down() ? 2 : code == pad_code_left() ? 3 : code == pad_code_right() ? 4 : 0, n_row = (int)(sizeof ROW / sizeof *ROW); int h = g_play.hover, at = -1;
    if (code == pad_code_chapter_back() || code == pad_code_chapter_on()) { play_awake(); play_chapter(code == pad_code_chapter_on() ? 1 : -1); return 1; }
    if (code == pad_code_take()) {
        if (h == PL_NONE || h == PL_PICTURE || h == PL_BAR || !play_shown()) play_act(g_tape.over ? PL_AGAIN : PL_PLAY); else play_act(h);
        if (h >= PL_CHAPTER) g_play.hover = PL_CHAPTERS; else if (h >= PL_RATE) g_play.hover = PL_SPEED;
        if (g_play.menu) g_play.hover = PL_RATE + g_tape.speed;
        if (g_play.list) { int k = bigo_reel_mark_at(g_tape.pos + 1600); g_play.hover = PL_CHAPTER + (k > 0 ? k : 0); }
        return 1;
    }
    if (!d) return 0;
    const int seen = play_shown(); play_awake(); if (!seen) h = g_play.hover = PL_NONE;      /* they had gone away: the light went with them */
    if (g_play.menu) { at = h >= PL_RATE && h < PL_CHAPTER ? h - PL_RATE : g_tape.speed; if (d == 1 && at + 1 < rp_speeds()) at++; if (d == 2 && at > 0) at--; g_play.hover = PL_RATE + at; return 1; }
    if (g_play.list) {
        at = h >= PL_CHAPTER ? h - PL_CHAPTER : 0; if (d == 1 && at > 0) at--; if (d == 2 && at + 1 < bigo_reel()->marks) at++; g_play.hover = PL_CHAPTER + at;
        if ((float)at < g_play.list_at) play_list_to((float)at); if ((float)at > g_play.list_at + (float)(play_list_rows() - 1)) play_list_to((float)(at - play_list_rows() + 1)); return 1;
    }
    if (g_tape.over) {
        const int last = runs_beside(1) < 0 ? 1 : 2; for (int i = 0; i < 3; i++) if (h == END[i]) at = i;
        at = at < 0 ? 1 : d == 3 ? at - 1 : d == 4 ? at + 1 : at; g_play.hover = END[at < 0 ? 0 : at > last ? last : at]; return 1;
    }
    for (int i = 0; i < n_row; i++) if (h == ROW[i]) at = i;
    const int top = h == TOP[0] || h == TOP[1];
    if (at < 0 && !top) {      /* on nothing: the arrows, or to the buttons; when they have gone away the first press only brings them back */
        if (d >= 3) play_skip(d == 3 ? -rp_skip_ms(1) : rp_skip_ms(1), 1); else if (seen) g_play.hover = d == 2 ? PL_PLAY : PL_LEAVE;
        return 1;
    }
    if (top) { g_play.hover = d == 2 ? PL_NONE : d == 3 ? PL_LEAVE : d == 4 ? PL_STAR : h; return 1; }
    if (d == 1) { g_play.hover = PL_NONE; return 1; }
    for (int i = 0; i < n_row && d > 2; i++) { at = (at + (d == 4 ? 1 : n_row - 1)) % n_row; if (ROW[at] == PL_CHAPTERS ? g_play.name_w > 0.0f : play_x(ROW[at]) > 0.0f) break; }
    g_play.hover = ROW[at]; return 1;
}
static void play_down(float x, float y, int touch) {
    g_play.touch = touch; g_play.down = 1; g_play.moved = 0; g_play.x0 = g_play.mx = x; g_play.y0 = g_play.my = y; g_play.down_ms = SDL_GetTicks();
    g_play.el = g_play.hover = play_hit(x, y);
    if (g_play.list) { g_play.list_at0 = g_play.list_at; if (g_play.el < PL_CHAPTER && g_play.el != PL_LIST && g_play.el != PL_CHAPTERS) { g_play.list = 0; g_play.el = PL_NONE; play_awake(); return; } }
    if (g_play.menu && g_play.el < PL_RATE && g_play.el != PL_SPEED) { g_play.menu = 0; g_play.el = PL_NONE; play_awake(); return; }      /* somewhere else: the list closes, and that is all */
    if (g_play.el == PL_BAR) { play_awake(); g_tape.drag = 1; g_play.drag_ms = play_bar_ms(x); g_play.drag_at = 0; }
}
static void play_move(float x, float y, int touch) {
    g_play.mx = x; g_play.my = y;
    if (!touch && !g_play.down) { g_play.touch = 0; g_play.hover = play_hit(x, y); play_awake(); return; }
    if (fabsf(x - g_play.x0) + fabsf(y - g_play.y0) > 16.0f) g_play.moved = 1;
    if (g_tape.drag) { g_play.drag_ms = play_bar_ms(x); play_awake(); }
    if (g_play.list && g_play.down && g_play.moved && (g_play.el >= PL_CHAPTER || g_play.el == PL_LIST)) { play_list_to(g_play.list_at0 + (y - g_play.y0) / PL_LIST_ROW); play_awake(); }
}
static void play_up(float x, float y) {
    unsigned now = SDL_GetTicks(); int touch = g_play.touch;
    if (!g_play.down) return;
    g_play.down = 0;
    if (g_tape.drag) { g_tape.drag = 0; tape_goto(play_bar_ms(x), 1); play_awake(); if (touch) g_play.hover = PL_NONE; return; }
    if (touch) g_play.hover = PL_NONE;
    if (g_play.el == PL_NONE || play_hit(x, y) != g_play.el || (g_play.moved && (g_play.el == PL_PICTURE || g_play.el >= PL_CHAPTER))) return;
    if (g_play.el != PL_PICTURE) { play_act(g_play.el); return; }
    if (g_tape.over) { play_awake(); return; }
    int side = rp_tap_side((int)x, VIRTUAL_W), second = now - g_play.tap_ms < (unsigned)rp_tap_ms() && side == g_play.tap_side;
    g_play.tap_ms = now; g_play.tap_side = side;
    switch (rp_tap(side, second, play_shown(), !touch)) {
    case 1: play_awake(); break;
    case 2: if (g_tape.held) play_awake(); else g_play.awake = now - (unsigned)rp_hide_ms(); break;
    case 3: play_awake(); play_hold(!g_tape.held); break;
    case 4: play_skip(-rp_skip_ms(0), 1); break;         /* and again with every tap that follows */
    case 5: play_skip(rp_skip_ms(0), 1); break;
    default: break;
    }
}
/* every event while a run is being watched comes here first. 1 = it was for the controls */
static int tape_play_event(const SDL_Event *e) {
    int x, y;
    if (!g_tape.on || app_state == STATE_LOBBY) return 0;
    if (e->type == SDL_FINGERDOWN || e->type == SDL_FINGERMOTION || e->type == SDL_FINGERUP) {
        static SDL_FingerID mine; const SDL_TouchFingerEvent *f = &e->tfinger;
        if (e->type == SDL_FINGERDOWN && g_play.down) return 1;      /* one finger at a time */
        if (e->type == SDL_FINGERDOWN) mine = f->fingerId; else if (f->fingerId != mine) return 1;
        remap_mouse((int)(f->x * (float)g_win_w), (int)(f->y * (float)g_win_h), &x, &y);
        if (e->type == SDL_FINGERDOWN) play_down((float)x, (float)y, 1); else if (e->type == SDL_FINGERMOTION) play_move((float)x, (float)y, 1); else play_up((float)x, (float)y);
        return 1;
    }
    if (e->type == SDL_MOUSEMOTION) { static int lx, ly; if (e->motion.which == SDL_TOUCH_MOUSEID || (e->motion.x == lx && e->motion.y == ly)) return 1; lx = e->motion.x; ly = e->motion.y; remap_mouse(e->motion.x, e->motion.y, &x, &y); play_move((float)x, (float)y, 0); return 1; }
    if (e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP) {
        if (e->button.which == SDL_TOUCH_MOUSEID || e->button.button != SDL_BUTTON_LEFT) return 1;
        remap_mouse(e->button.x, e->button.y, &x, &y);
        if (e->type == SDL_MOUSEBUTTONDOWN) play_down((float)x, (float)y, 0); else play_up((float)x, (float)y);
        return 1;
    }
    if (e->type == SDL_MOUSEWHEEL && g_play.list) { play_list_to(g_play.list_at - (float)e->wheel.y); g_play.hover = play_hit(g_play.mx, g_play.my); play_awake(); return 1; }
    return 0;                                            /* the wheel zooms, as it does when you play */
}

/* ---- how they look ---- */
static const char *play_mark_name(const BigoMark *m, char *s, int size) {
    char b[48], d[32]; const int story = bigo_reel()->story;
    switch (m->kind) {
    case BIGO_MARK_LEVEL: snprintf(s, (size_t)size, "LEVEL %d", m->arg); return tr(s);
    case BIGO_MARK_RIG: return tr("BIG RIG"); case BIGO_MARK_RIG_DOWN: return tr("BIG RIG IS SCRAP"); case BIGO_MARK_DUCK: return tr("THE DUCK"); case BIGO_MARK_DUCK_DOWN: return tr("THE DUCK IS SATISFIED");
    case BIGO_MARK_SWORD: return bigo_blade_name(m->arg); case BIGO_MARK_END: return tr(!story ? "THE END" : m->arg ? "THE MEN CAPPED THE LINE" : "YOU DIED");
    case BIGO_MARK_STARS: snprintf(b, sizeof b, m->arg == 1 ? "1 WRENCH" : "%d WRENCHES", m->arg); snprintf(s, (size_t)size, "%s", tr(b)); return s;
    case BIGO_MARK_LOST: return tr("THEY HAVE LOST YOU");
    case BIGO_MARK_FARE: snprintf(s, (size_t)size, "%s  +%s", tr("A FARE"), run_dollars(m->arg, d, (int)sizeof d)); return s;
    case BIGO_MARK_BOUGHT: if (m->arg < 0) return tr("A LITTLE SHOPPING"); snprintf(s, (size_t)size, "%s: %s", tr("BOUGHT"), tr(bigo_story_good_name(m->arg))); return s;
    case BIGO_MARK_JOB: return tr(job_name(m->arg));
    case BIGO_MARK_JOB_END: { int how = m->arg & 7; snprintf(s, (size_t)size, "%s: %s", tr(job_name(m->arg >> 3)), tr(how == BIGO_JOB_PAID ? "DELIVERED" : how == BIGO_JOB_CHECKED ? "YOU LOOKED" : how == BIGO_JOB_SLEPT ? "ROCKET LAUNCHER: 0" : "THEY TOOK IT")); return s; }
    case BIGO_MARK_GUNN: switch (m->arg) { case BIGO_GUNN_OUT: return tr(job_who_name(4)); case BIGO_GUNN_EATS: return tr("NOODLES"); case BIGO_GUNN_SHELL: return tr("BLACK DUCK EGGSHELL"); case BIGO_GUNN_NO: return tr(job_who_name(3)); default: return tr(job_goal(BIGO_COUNSEL_JOB, m->arg)); }
    case BIGO_MARK_DUG: return tr("TREASURE"); case BIGO_MARK_ISLE: return tr(bigo_isle_label(m->arg));
    case BIGO_MARK_MIDNIGHT: snprintf(b, sizeof b, "DAY %d", m->arg); snprintf(s, (size_t)size, "%s", tr(b)); return s;
    case BIGO_MARK_BED: return tr("GOOD NIGHT");
    default: return "";
    }
}
static const float *play_mark_ink(int k) {      /* as in the game: gold for wrenches, green for money, violet for a job */
    static const float ink[19][3] = { { 0.6f, 0.6f, 0.65f }, { 0.62f, 0.66f, 0.74f }, { 1.0f, 0.55f, 0.10f }, { 0.55f, 0.85f, 0.35f }, { 0.98f, 0.95f, 0.88f }, { 0.55f, 0.85f, 0.35f }, { 0.45f, 0.85f, 1.0f }, { 0.75f, 0.10f, 0.12f },
        { 1.0f, 0.82f, 0.20f }, { 0.55f, 0.60f, 0.70f }, { 0.45f, 0.92f, 0.45f }, { 1.0f, 0.25f, 0.68f }, { 0.80f, 0.55f, 1.0f }, { 0.80f, 0.55f, 1.0f }, { 0.97f, 0.94f, 0.84f }, { 1.0f, 0.70f, 0.25f }, { 0.30f, 0.85f, 0.85f }, { 0.60f, 0.64f, 0.90f }, { 0.35f, 0.62f, 1.0f } };
    return ink[k > 0 && k < 19 ? k : 0];
}
static int play_mark_small(int k) { return k == BIGO_MARK_LEVEL || k == BIGO_MARK_MIDNIGHT; }      /* a tick on the bar and no more */
static const char *play_hour(int ms, char *s, int size) { int m = bigo_reel_hour(ms); if (m < 0) s[0] = 0; else snprintf(s, (size_t)size, "%02d:%02d", m / 60, m % 60); return s; }
static void play_icon(int el, float x, float y, float s) {      /* in the colour that is set. s: about half its height */
    switch (el) {
    case PL_PLAY: rv_tri(x - s * 0.62f, y - s, x - s * 0.62f, y + s, x + s * 1.05f, y); break;
    case PL_FLASH_HELD_: glRectf(x - s * 0.75f, y - s, x - s * 0.20f, y + s); glRectf(x + s * 0.20f, y - s, x + s * 0.75f, y + s); break;
    case PL_NEXT: rv_tri(x - s * 0.8f, y - s * 0.85f, x - s * 0.8f, y + s * 0.85f, x + s * 0.45f, y); glRectf(x + s * 0.5f, y - s * 0.85f, x + s * 0.8f, y + s * 0.85f); break;
    case PL_PREV: rv_tri(x + s * 0.8f, y - s * 0.85f, x + s * 0.8f, y + s * 0.85f, x - s * 0.45f, y); glRectf(x - s * 0.8f, y - s * 0.85f, x - s * 0.5f, y + s * 0.85f); break;
    case PL_BACK: case PL_ON: case PL_AGAIN: {
        int on = el == PL_ON; float d = on ? 1.0f : -1.0f, r = s * 1.12f, a = 0.25f;      /* from the top round to a quarter before it */
        if (on) rv_arc(x, y, r, s * 0.24f, a - 0.80f, a); else rv_arc(x, y, r, s * 0.24f, a, a + 0.80f);
        rv_tri(x - d * s * 0.05f, y + r - s * 0.48f, x - d * s * 0.05f, y + r + s * 0.48f, x + d * s * 0.66f, y + r);
        break; }
    case PL_SOUND: glRectf(x - s, y - s * 0.38f, x - s * 0.45f, y + s * 0.38f); glBegin(GL_QUADS); glVertex2f(x - s * 0.45f, y - s * 0.38f); glVertex2f(x + s * 0.12f, y - s * 0.95f); glVertex2f(x + s * 0.12f, y + s * 0.95f); glVertex2f(x - s * 0.45f, y + s * 0.38f); glEnd();
        if (!g_tape.mute) { rv_arc(x + s * 0.05f, y, s * 0.62f, s * 0.18f, -0.14f, 0.14f); rv_arc(x + s * 0.05f, y, s * 1.02f, s * 0.18f, -0.15f, 0.15f); }
        else { glLineWidth(3.0f); glBegin(GL_LINES); glVertex2f(x + s * 0.40f, y - s * 0.42f); glVertex2f(x + s * 1.15f, y + s * 0.42f); glVertex2f(x + s * 0.40f, y + s * 0.42f); glVertex2f(x + s * 1.15f, y - s * 0.42f); glEnd(); glLineWidth(1.0f); }
        break;
    case PL_HUD: glRectf(x - s * 1.15f, y - s * 0.82f, x + s * 1.15f, y - s * 0.64f); glRectf(x - s * 1.15f, y + s * 0.64f, x + s * 1.15f, y + s * 0.82f); glRectf(x - s * 1.15f, y - s * 0.82f, x - s * 0.97f, y + s * 0.82f); glRectf(x + s * 0.97f, y - s * 0.82f, x + s * 1.15f, y + s * 0.82f);
        glRectf(x - s * 0.75f, y + s * 0.12f, x - s * 0.05f, y + s * 0.34f); glRectf(x - s * 0.75f, y - s * 0.40f, x + s * 0.20f, y - s * 0.18f); glRectf(x + s * 0.45f, y + s * 0.02f, x + s * 0.78f, y + s * 0.34f); break;
    case PL_CAMERA: glRectf(x - s * 1.15f, y - s * 0.62f, x + s * 0.42f, y + s * 0.62f); rv_tri(x + s * 0.50f, y, x + s * 1.18f, y + s * 0.62f, x + s * 1.18f, y - s * 0.62f); break;
    case PL_CLIP: rv_arc(x, y, s, s * 0.2f, 0, 1); rv_disc(x, y, s * 0.55f); break;
    case PL_FULL: for (int i = 0; i < 4; i++) { float a = i & 1 ? 1.0f : -1.0f, b = i & 2 ? 1.0f : -1.0f, w = s * 0.2f, r = s * 0.95f, l = s * 0.62f; glRectf(x + a * r, y + b * r, x + a * (r - l), y + b * (r - w)); glRectf(x + a * r, y + b * r, x + a * (r - w), y + b * (r - l)); } break;
    case PL_LEAVE: glLineWidth(4.0f); glBegin(GL_LINES); glVertex2f(x - s, y); glVertex2f(x, y + s); glVertex2f(x - s, y); glVertex2f(x, y - s); glVertex2f(x - s, y); glVertex2f(x + s, y); glEnd(); glLineWidth(1.0f); break;
    default: break;
    }
}
static const char *play_rate(int i, char *s, int size) { int pm = rp_speed(i); if (pm % 1000 == 0) snprintf(s, (size_t)size, "%dX", pm / 1000); else if (pm % 100 == 0) snprintf(s, (size_t)size, "%d.%dX", pm / 1000, pm % 1000 / 100); else snprintf(s, (size_t)size, "%d.%02dX", pm / 1000, pm % 1000 / 10); return s; }
static void play_button(int el, float a) {
    float x = play_x(el), y = PL_ROW; char s[16]; if (x <= 0.0f) return;
    int hot = g_play.hover == el, dead = (el == PL_NEXT && runs_beside(1) < 0);
    if (hot && !dead) { glColor4f(1, 1, 1, 0.16f * a); rv_disc(x, y, 29.0f); }
    float l = dead ? 0.36f : hot ? 1.0f : 0.90f;
    if (el == PL_CLIP) glColor4f(0.95f, 0.22f, 0.20f, a); else glColor4f(l, l, l, a);
    if (el == PL_SPEED) { rv_text(play_rate(g_tape.speed, s, (int)sizeof s), x, y, 3.0f, 0, l, l, g_tape.speed == rp_speed_normal() ? l : 0.35f, a); return; }
    play_icon(el == PL_PLAY && !g_tape.held && !g_tape.over ? PL_FLASH_HELD_ : el == PL_PLAY && g_tape.over ? PL_AGAIN : el, x, y, el == PL_PLAY ? 16.0f : el == PL_BACK || el == PL_ON ? 14.0f : 13.0f);
    if (el == PL_BACK || el == PL_ON) rv_text("10", x, y - 0.5f, 1.7f, 0, l, l, l, a);
    if ((el == PL_HUD && !g_tape.clean) || (el == PL_CAMERA && g_tape.cam) || (el == PL_CLIP && g_stream_on)) rv_rect(x - 15.0f, 11.0f, 30.0f, 3.5f, 0.95f, 0.16f, 0.16f, a);      /* it is on */
}
static void play_tip(const char *s, float x, float y) {
    float w = lang_width(s, 2.2f) + 22.0f, l = x - w * 0.5f; if (l < 8.0f) l = 8.0f; if (l + w > 1272.0f) l = 1272.0f - w;
    rv_rect(l, y, w, 30.0f, 0.03f, 0.03f, 0.05f, 0.92f); rv_text(s, l + w * 0.5f, y + 15.0f, 2.2f, 0, 1, 1, 1, 1);
}
static void play_bar(float a) {
    const BigoReel *r = bigo_reel(); int len = tape_len(), at = g_tape.drag ? g_play.drag_ms : g_tape.over ? len : g_tape.pos, hot = g_play.hover == PL_BAR || g_tape.drag, bars = rp_heat_bars(); char s[160], b[40], c[96], hour[8];
    float h = hot ? 9.0f : 5.0f, y = PL_BAR_Y - h * 0.5f, x = PL_BAR_X, px = (float)rp_bar_px(at, (int)PL_BAR_W, len);
    if (hot || g_tape.held) {      /* where it was lively */
        float step = PL_BAR_W / (float)bars, top = y + h, k0 = 0;
        glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= bars; i++) { float k = i < bars ? (float)bigo_reel_heat(i) * 0.001f : 0.0f; float m = (k + k0) * 0.5f; k0 = k; glColor4f(1, 1, 1, 0.10f * a); glVertex2f(x + step * (float)i, top); glColor4f(1, 1, 1, 0.34f * a); glVertex2f(x + step * (float)i, top + 40.0f * m); } glEnd();
    }
    if (r->story && r->hours > 1 && len > 0) {      /* the light of the hours, a thin line under it */
        float ly = PL_BAR_Y - (hot ? 11.5f : 8.5f), to = (float)rp_bar_px(r->read_ms, (int)PL_BAR_W, len);
        glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 96; i++) { float q = to * (float)i / 96.0f; int m = bigo_reel_hour((int)((long long)r->read_ms * i / 96)); glColor4f((float)rl_sky(m, 0) / 255.0f, (float)rl_sky(m, 1) / 255.0f, (float)rl_sky(m, 2) / 255.0f, 0.85f * a); glVertex2f(x + q, ly); glVertex2f(x + q, ly + 2.5f); } glEnd();
    }
    rv_rect(x, y, PL_BAR_W, h, 1, 1, 1, 0.22f * a); rv_rect(x, y, (float)rp_bar_px(r->read_ms, (int)PL_BAR_W, len), h, 1, 1, 1, 0.24f * a);
    rv_rect(x, y, px, h, 0.95f, 0.16f, 0.16f, a);
    for (int i = 0; i < r->marks; i++) {
        float mx = x + (float)rp_bar_px(r->mark[i].ms, (int)PL_BAR_W, len); int k = r->mark[i].kind;
        const float *ink = play_mark_ink(k);
        if (play_mark_small(k)) { rv_rect(mx - 1.0f, y, 2.5f, h, 0.02f, 0.02f, 0.03f, 0.85f * a); continue; }
        glColor4f(0.02f, 0.02f, 0.03f, a); rv_disc(mx, PL_BAR_Y, hot ? 8.5f : 6.5f); glColor4f(ink[0], ink[1], ink[2], a); rv_disc(mx, PL_BAR_Y, hot ? 6.5f : 4.5f);
    }
    glColor4f(0.95f, 0.16f, 0.16f, a); rv_disc(x + px, PL_BAR_Y, g_tape.drag ? 13.0f : hot || g_play.touch ? 10.0f : 7.0f);
    if (hot) {      /* what is there */
        int ms = g_tape.drag ? g_play.drag_ms : play_bar_ms(g_play.mx), m = ms <= r->read_ms ? bigo_reel_mark_at(ms + 2100) : -1; float tx = g_play.mx < x ? x : g_play.mx > x + PL_BAR_W ? x + PL_BAR_W : g_play.mx;
        if (r->story && m >= 0 && ms + 2100 - r->mark[m].ms > 30000) m = -1;      /* a day: only what is near */
        if (!r->story && m >= 0 && r->mark[m].kind != BIGO_MARK_LEVEL && ms + 2100 - r->mark[m].ms > 6000) for (; m >= 0 && r->mark[m].kind != BIGO_MARK_LEVEL; m--) { }      /* the boss is behind you: the level says more */
        play_hour(ms, hour, (int)sizeof hour); rv_time(ms, b, (int)sizeof b);
        snprintf(s, sizeof s, "%s%s%s%s%s", b, hour[0] ? "   " : "", hour, m >= 0 ? "   " : "", m >= 0 ? play_mark_name(&r->mark[m], c, (int)sizeof c) : "");
        play_tip(s, tx, PL_BAR_Y + (g_play.touch ? 62.0f : 54.0f));
    }
}
static void play_title(float a) {
    char s[160], w[64]; if (!g_runs.n || g_runs.sel >= g_runs.n) return;
    const BigoTapeInfo *t = RUN_AT(g_runs.sel);
    glColor4f(1, 1, 1, a * (g_play.hover == PL_LEAVE ? 1.0f : 0.85f)); play_icon(PL_LEAVE, 52.0f, 678.0f, 15.0f);
    glColor4f(1.0f, 0.82f, t->kept ? 0.2f : 0.75f, a * (t->kept ? 1.0f : g_play.hover == PL_STAR ? 0.95f : 0.5f)); run_star_draw(PL_STAR_X, 678.0f, 14.0f, t->kept);
    if (t->day > 0) {
        run_day_name(t, s, (int)sizeof s); float u = rv_text(s, 96.0f, 688.0f, 3.8f, -1, 1, 1, 1, a);
        if (t->ms >= 0) { const char *q = run_day_title(t); rv_text(q, 96.0f + u + 22.0f, 685.0f, lang_fit(q, 2.6f, 700.0f), -1, 1.0f, 0.85f, 0.45f, a); }
        run_when(t, w, (int)sizeof w); u = rv_text(w, 96.0f, 656.0f, 2.2f, -1, 0.80f, 0.84f, 0.90f, a);
        if (t->ms >= 0) { snprintf(s, sizeof s, "%02d:%02d - %02d:%02d", t->minute / 60 % 24, t->minute % 60, t->to_minute / 60 % 24, t->to_minute % 60); u += 30.0f; rv_disc_ink((float)rl_sky(t->minute % 1440, 0) / 255.0f, (float)rl_sky(t->minute % 1440, 1) / 255.0f, (float)rl_sky(t->minute % 1440, 2) / 255.0f, a, 96.0f + u, 656.0f, 5.0f); u += 14.0f; u += rv_text(s, 96.0f + u, 656.0f, 2.2f, -1, 0.62f, 0.68f, 0.76f, a);
            if (t->earned > 0) { s[0] = '+'; run_dollars(t->earned, s + 1, (int)sizeof s - 1); rv_text(s, 96.0f + u + 24.0f, 656.0f, 2.2f, -1, 0.45f, 0.92f, 0.45f, a); } }
        return;
    }
    float used = rv_text(g_runs.city[g_runs.order[g_runs.sel]], 96.0f, 688.0f, 3.8f, -1, 1, 1, 1, a);
    if (t->kind) rv_text(tr(bigo_city_kind_label(t->kind)), 96.0f + used + 20.0f, 685.0f, 2.2f, -1, 1.0f, 0.85f, 0.3f, a);
    run_when(t, w, (int)sizeof w); used = rv_text(w, 96.0f, 656.0f, 2.2f, -1, 0.80f, 0.84f, 0.90f, a);
    if (t->ms > 0) { snprintf(s, sizeof s, "LEVEL %d", t->level); used += rv_text(tr(s), 96.0f + used + 24.0f, 656.0f, 2.2f, -1, 0.80f, 0.84f, 0.90f, a) + 24.0f; snprintf(s, sizeof s, "%d KILLS", t->kills); rv_text(tr(s), 96.0f + used + 24.0f, 656.0f, 2.2f, -1, 0.80f, 0.84f, 0.90f, a); }
}
static void play_flash_draw(void) {
    unsigned ms = SDL_GetTicks() - g_play.flash_ms; char s[48], b[16]; if (!g_play.flash || ms > 620u) return;
    static const char *const CAM[3] = { "AS IT WAS PLAYED", "FROM BEHIND", "TV CAMERAS" };
    float u = (float)ms / 620.0f, a = 1.0f - u * u; int side = g_play.flash == PL_BACK ? -1 : g_play.flash == PL_ON ? 1 : 0;
    if (side) {
        float x = side < 0 ? 210.0f : 1070.0f; glColor4f(0, 0, 0, 0.45f * a); rv_disc(x, 380.0f, 84.0f); glColor4f(1, 1, 1, a);
        for (int i = 0; i < 3; i++) { float q = 0.35f + 0.65f * fmaxf(0.0f, 1.0f - fabsf(u * 4.0f - (float)i)), tx = x + (float)side * ((float)i - 1.0f) * 26.0f; glColor4f(1, 1, 1, a * q); rv_tri(tx - (float)side * 9.0f, 382.0f, tx - (float)side * 9.0f, 410.0f, tx + (float)side * 12.0f, 396.0f); }
        if (g_play.flash_n > 0) { snprintf(s, sizeof s, "%s%d S", side < 0 ? "-" : "+", g_play.flash_n); rv_text(s, x, 356.0f, 3.0f, 0, 1, 1, 1, a); } return;
    }
    if (g_play.flash == PL_SPEED || g_play.flash == PL_CAMERA) { const char *q = g_play.flash == PL_SPEED ? play_rate(g_tape.speed, b, (int)sizeof b) : tr(CAM[g_tape.cam]); float w = lang_width(q, 4.0f) + 44.0f; rv_rect(640.0f - w * 0.5f, 540.0f, w, 52.0f, 0, 0, 0, 0.6f * a); rv_text(q, 640.0f, 566.0f, 4.0f, 0, 1, 1, 1, a); return; }
    if (g_tape.over || (g_play.touch && g_play.flash == PL_PLAY)) return;      /* the big one is there anyway */
    float r = 46.0f + 26.0f * u; glColor4f(0, 0, 0, 0.55f * a); rv_disc(640.0f, 380.0f, r); glColor4f(1, 1, 1, a);
    play_icon(g_play.flash == PL_PLAY ? (g_tape.held ? PL_FLASH_HELD_ : PL_PLAY) : g_play.flash, 640.0f, 380.0f, 20.0f + 8.0f * u);
}
static void play_end(void) {
    rv_rect(0, 0, 1280, 720, 0.0f, 0.0f, 0.01f, 0.62f);
    int hot = g_play.hover == PL_AGAIN; glColor4f(1, 1, 1, hot ? 0.24f : 0.13f); rv_disc(640.0f, 400.0f, 74.0f); glColor4f(1, 1, 1, 1); play_icon(PL_AGAIN, 640.0f, 398.0f, 30.0f); rv_text(tr("WATCH IT AGAIN"), 640.0f, 296.0f, 2.8f, 0, 1, 1, 1, 1);
    hot = g_play.hover == PL_END_ALL; rv_rect(120.0f, 362.0f, 320.0f, 60.0f, 1, 1, 1, hot ? 0.24f : 0.13f); { const char *q = tr(g_runs.tab ? "ALL DAYS" : "ALL RUNS"); rv_text(q, 280.0f, 392.0f, lang_fit(q, 3.2f, 290.0f), 0, 1, 1, 1, 1); }
    const int next = runs_beside(1); if (next < 0) return;
    const BigoTapeInfo *t = RUN_AT(next); char b[48]; hot = g_play.hover == PL_END_NEXT;
    if (hot) rv_rect(836.0f, 292.0f, 328.0f, 188.0f, 1, 1, 1, 0.9f);
    run_picture_draw(t, 840.0f, 296.0f, 320.0f, 180.0f);
    glColor4f(0, 0, 0, 0.55f); rv_disc(1000.0f, 386.0f, 34.0f); glColor4f(1, 1, 1, 1); play_icon(PL_NEXT, 1000.0f, 386.0f, 15.0f);
    if (t->ms > 0) run_badge(rv_time(t->ms, b, (int)sizeof b), 1154.0f, 302.0f, 2.2f, 0.02f, 0.02f, 0.03f, 0.82f);
    { const char *q = tr(t->day > 0 ? "WHAT CAME NEXT" : "NEXT RUN"); rv_text(q, 840.0f, 500.0f, 2.4f, -1, 0.80f, 0.84f, 0.90f, 1);
      if (t->day > 0) { run_day_name(t, b, (int)sizeof b); rv_text(b, 1000.0f, 272.0f, 3.0f, 0, 1, 1, 1, 1); if (t->ms >= 0) { q = run_day_title(t); rv_text(q, 1000.0f, 244.0f, lang_fit(q, 2.2f, 420.0f), 0, 1.0f, 0.85f, 0.45f, 1); } }
      else rv_text(g_runs.city[g_runs.order[next]], 1000.0f, 272.0f, 3.0f, 0, 1, 1, 1, 1); }
}
static void play_tips(void) {
    if (g_play.touch || g_play.menu || g_play.list || g_tape.drag) return;
    const char *s = NULL; char b[160]; const int day = g_runs.tab == RUNS_STORY;
    if (g_play.hover == PL_CHAPTERS) { snprintf(b, sizeof b, "%s   %s", tr("CHAPTERS"), pad_or(3, "V")); play_tip(b, g_play.name_x + g_play.name_w * 0.5f, PL_BAR_Y + 26.0f); return; }
    if (g_play.hover == PL_STAR) { snprintf(b, sizeof b, "%s%s", tr(g_runs.n && RUN_AT(g_runs.sel)->kept ? "KEPT: IT IS NEVER CLEARED AWAY" : "KEEP THIS ONE"), pad_menu_kind() ? "" : "   S"); play_tip(b, PL_STAR_X, 606.0f); return; }
    switch (g_play.hover) {
    case PL_PREV: s = day ? "FROM THE START, OR WHAT CAME BEFORE" : "FROM THE START, OR THE RUN BEFORE"; break; case PL_NEXT: s = day ? "WHAT CAME NEXT" : "NEXT RUN"; break;
    case PL_SOUND: s = "SOUND"; break; case PL_SPEED: s = "SPEED"; break; case PL_HUD: s = "THE GAME'S OWN SCREEN"; break; case PL_CAMERA: s = "CAMERA"; break;
    case PL_CLIP: s = "FILM A CLIP OF IT"; break; case PL_FULL: s = "FULL SCREEN"; break;
    default: return;
    }
    static const struct { int el; const char *key; } KEY[] = { { PL_PREV, "P" }, { PL_NEXT, "N" }, { PL_SOUND, "M" }, { PL_SPEED, "< >" }, { PL_HUD, "H" }, { PL_CAMERA, "C" }, { PL_CLIP, "F2" }, { PL_FULL, "F" } };
    if (play_x(g_play.hover) <= 0.0f) return;
    const char *key = ""; for (unsigned i = 0; i < sizeof KEY / sizeof *KEY; i++) if (KEY[i].el == g_play.hover) key = KEY[i].key;
    if (pad_menu_kind()) key = g_play.hover == PL_SOUND ? pad_sign(7) : g_play.hover == PL_CAMERA ? pad_sign(8) : g_play.hover == PL_HUD ? pad_sign(4) : "";
    snprintf(b, sizeof b, "%s   %s", tr(s), key); play_tip(b, play_x(g_play.hover), PL_BAR_Y + 26.0f);
}
static void play_list_draw(void) {
    const BigoReel *r = bigo_reel(); int rows = play_list_rows(), here = bigo_reel_mark_at(g_tape.pos + 1600); float x = play_list_x(), h = PL_LIST_ROW * (float)rows, top = PL_LIST_Y + h; char s[96], b[24];
    rv_rect(x, PL_LIST_Y - 8.0f, PL_LIST_W, h + 16.0f, 0.05f, 0.055f, 0.075f, 0.97f);
    for (int k = (int)g_play.list_at; k < r->marks; k++) {
        float y = top - PL_LIST_ROW * ((float)k - g_play.list_at + 1.0f), l = k == here ? 1.0f : 0.80f; const float *ink = play_mark_ink(r->mark[k].kind);
        if (y > top - PL_LIST_ROW + 1.0f) continue; if (y < PL_LIST_Y - 1.0f) break;      /* whole ones only */
        if (g_play.hover == PL_CHAPTER + k) rv_rect(x, y, PL_LIST_W, PL_LIST_ROW, 1, 1, 1, 0.11f);
        if (k == here) rv_rect(x, y + 5.0f, 4.0f, PL_LIST_ROW - 10.0f, 0.95f, 0.16f, 0.16f, 1);
        rv_text(r->story ? play_hour(r->mark[k].ms, b, (int)sizeof b) : rv_time(r->mark[k].ms, b, (int)sizeof b), x + 86.0f, y + PL_LIST_ROW * 0.5f, 2.2f, 1, 0.62f, 0.68f, 0.76f, 1);
        rv_disc_ink(ink[0], ink[1], ink[2], 1, x + 108.0f, y + PL_LIST_ROW * 0.5f, 5.0f);
        const char *q = play_mark_name(&r->mark[k], s, (int)sizeof s); rv_text(q, x + 126.0f, y + PL_LIST_ROW * 0.5f, lang_fit(q, 2.3f, PL_LIST_W - 146.0f), -1, l, l, l, 1);
    }
    if (r->marks > rows) { float part = h * (float)rows / (float)r->marks, most = (float)(r->marks - rows); rv_rect(x + PL_LIST_W - 6.0f, top - part - (h - part) * g_play.list_at / most, 3.0f, part, 1, 1, 1, 0.35f); }
}
static void play_quiet_draw(unsigned now) {
    float w = play_quiet_w(), x = 1248.0f - w, y = PL_QUIET_Y, age = (float)(now - g_play.quiet_ms) / 260.0f, a = play_shown() || age > 1.0f ? 1.0f : age; char b[16]; const int hot = g_play.hover == PL_QUIET;
    if (!play_shown()) { float left = (float)rp_quiet_shown_ms() - (float)(now - g_play.quiet_ms); if (left < 400.0f) a = left / 400.0f; }
    rv_rect(x, y, w, PL_QUIET_H, 0.03f, 0.035f, 0.05f, (hot ? 0.95f : 0.78f) * a); rv_rect(x, y, 3.0f, PL_QUIET_H, 0.75f, 0.80f, 0.88f, a * (hot ? 1.0f : 0.6f));
    float u = rv_text(tr("SKIP THE QUIET"), x + 18.0f, y + PL_QUIET_H * 0.5f, 2.3f, -1, 1, 1, 1, a * (hot ? 1.0f : 0.9f));
    rv_text(rv_time(g_play.quiet_to - g_tape.pos, b, (int)sizeof b), x + 18.0f + u + 14.0f, y + PL_QUIET_H * 0.5f, 2.0f, -1, 0.60f, 0.68f, 0.78f, a);
    if (pad_menu_kind()) rv_text(pad_sign(2), x - 20.0f, y + PL_QUIET_H * 0.5f, 2.4f, 0, 1, 1, 1, a);
    glColor4f(1, 1, 1, a * 0.9f); for (int i = 0; i < 2; i++) rv_tri(x + w - 36.0f + 11.0f * (float)i, y + PL_QUIET_H * 0.5f - 7.0f, x + w - 36.0f + 11.0f * (float)i, y + PL_QUIET_H * 0.5f + 7.0f, x + w - 26.0f + 11.0f * (float)i, y + PL_QUIET_H * 0.5f);
}
/* over everything, once a frame; also what the sound does, and the picture under a finger on the bar */
static void tape_play_draw(void) {
    static const int ROW[11] = { PL_PREV, PL_PLAY, PL_NEXT, PL_BACK, PL_ON, PL_SOUND, PL_SPEED, PL_HUD, PL_CAMERA, PL_CLIP, PL_FULL };
    if (!g_tape.on || app_state == STATE_LOBBY) return;
    unsigned now = SDL_GetTicks(); int still = !tape_moving(), len = tape_len(); char s[96], a_[16], b_[16];
    {   /* is there nothing to see for a while? */
        int since = 0, next = g_tape.over ? 0 : bigo_reel_quiet(g_tape.pos, &since), to = next > 0 && since >= rp_quiet_from_ms() ? rp_quiet_to(g_tape.pos, next) : -1;
        if (to > 0 && g_play.quiet_of != next) { g_play.quiet_of = next; g_play.quiet_ms = now; }
        g_play.quiet_to = to > 0 ? to : 0;
    }
    int shown = play_shown();
    if (!g_tape.over) g_play.over_ms = now;
    if (g_tape.over && now - g_play.over_ms < 1200u) still = 0;      /* the last bang rings out */
    if (still != g_play.still) { g_play.still = still; audio_hold(still); }
    if (g_tape.drag && now - g_play.drag_at > (unsigned)rp_drag_ms() && abs(g_play.drag_ms - g_tape.pos) > 30) { g_play.drag_at = now; tape_goto(g_play.drag_ms, 0); }
    static int cursor = 1; if (cursor != shown) { cursor = shown; SDL_ShowCursor(shown ? SDL_ENABLE : SDL_DISABLE); }
    g_run_pic_budget = 1;
    rv_begin();
    if (g_tape.over) play_end();
    if (shown) {
        unsigned idle = now - g_play.awake, most = (unsigned)rp_hide_ms(); float a = g_tape.held || g_tape.over || g_tape.drag || g_play.menu || g_play.list || idle + 350u < most ? 1.0f : (float)(most - idle) / 350.0f;
        rv_rect(0, 0, 1280, 68.0f, 0.01f, 0.01f, 0.02f, 0.93f * a); rv_fade(0, 68.0f, 1280, 96.0f, 0.93f * a, 0.0f); rv_rect(0, 636.0f, 1280, 84.0f, 0.01f, 0.01f, 0.02f, 0.93f * a); rv_fade(0, 590.0f, 1280, 46.0f, 0.0f, 0.93f * a);
        play_title(a); play_bar(a);
        for (int i = 0; i < 11; i++) play_button(ROW[i], a);
        if (len > 0) snprintf(s, sizeof s, "%s / %s", rv_time(g_tape.drag ? g_play.drag_ms : g_tape.over ? len : g_tape.pos, a_, (int)sizeof a_), rv_time(len, b_, (int)sizeof b_)); else snprintf(s, sizeof s, "%s", rv_time(g_tape.pos, a_, (int)sizeof a_));
        const float from = play_x(PL_SOUND) + 40.0f; float used = from + rv_text(s, from, PL_ROW, 2.5f, -1, 1, 1, 1, a); int at = g_tape.drag ? g_play.drag_ms : g_tape.pos, m = bigo_reel_mark_at(at + 200); char c[96];
        if (play_hour(at, c, (int)sizeof c)[0]) { int q = bigo_reel_hour(at); rv_disc_ink((float)rl_sky(q, 0) / 255.0f, (float)rl_sky(q, 1) / 255.0f, (float)rl_sky(q, 2) / 255.0f, a, used + 24.0f, PL_ROW, 5.0f); used += 36.0f; used += rv_text(c, used, PL_ROW, 2.5f, -1, 0.86f, 0.90f, 0.96f, a); }
        if (!bigo_reel()->story) for (; m >= 0 && bigo_reel()->mark[m].kind != BIGO_MARK_LEVEL && at - bigo_reel()->mark[m].ms > 20000; m--) { }
        g_play.name_w = 0.0f;
        if (bigo_reel()->marks > 0) {      /* the chapter; and a press on it opens the list of them */
            const char *q = m >= 0 ? play_mark_name(&bigo_reel()->mark[m], c, (int)sizeof c) : tr("CHAPTERS"); const int hot = g_play.hover == PL_CHAPTERS || g_play.list; float l = hot ? 1.0f : 0.80f, room = play_x(PL_CLIP) > 0.0f ? play_x(PL_CLIP) - 36.0f : play_x(PL_SPEED) - 50.0f;
            g_play.name_x = used + 26.0f; float size = lang_fit(q, 2.2f, room - g_play.name_x - 24.0f); if (size < 1.5f) size = 1.5f; g_play.name_w = rv_text(q, g_play.name_x, PL_ROW, size, -1, l, l, l, a);
            float ax = g_play.name_x + g_play.name_w + 14.0f, up = g_play.list ? -1.0f : 1.0f; glColor4f(l, l, l, a * 0.85f); glLineWidth(2.0f); glBegin(GL_LINE_STRIP); glVertex2f(ax - 5.0f, PL_ROW - 2.5f * up); glVertex2f(ax, PL_ROW + 2.5f * up); glVertex2f(ax + 5.0f, PL_ROW - 2.5f * up); glEnd(); glLineWidth(1.0f);
            g_play.name_w += 22.0f;
        }
        if (g_play.touch && !g_tape.over && !g_tape.drag && !g_play.list) { glColor4f(0, 0, 0, 0.5f * a); rv_disc(640.0f, 380.0f, 62.0f); glColor4f(1, 1, 1, a); play_icon(g_tape.held ? PL_PLAY : PL_FLASH_HELD_, 640.0f + (g_tape.held ? 4.0f : 0.0f), 380.0f, 27.0f); }
        if (g_play.menu) {
            float x = play_x(PL_SPEED); rv_rect(x - 90.0f, play_rate_y(0) - 6.0f, 180.0f, PL_RATE_H * (float)rp_speeds() + 12.0f, 0.05f, 0.055f, 0.075f, 0.97f);
            for (int i = 0; i < rp_speeds(); i++) { float y = play_rate_y(i); int on = i == g_tape.speed; if (g_play.hover == PL_RATE + i) rv_rect(x - 90.0f, y, 180.0f, PL_RATE_H, 1, 1, 1, 0.12f); if (on) { glColor4f(0.95f, 0.16f, 0.16f, 1); rv_disc(x - 66.0f, y + PL_RATE_H * 0.5f, 6.0f); } rv_text(play_rate(i, a_, (int)sizeof a_), x + 6.0f, y + PL_RATE_H * 0.5f, 2.8f, 0, 1, 1, 1, on ? 1.0f : 0.8f); }
        }
        if (g_play.list) play_list_draw();
        play_tips();
    }
    if (play_quiet_shown()) play_quiet_draw(now);
    if (g_play.from && now - g_play.from_ms < 4000u) { int at = g_play.from / 1000; snprintf(s, sizeof s, "GOING ON FROM %d:%02d", at / 60, at % 60); const char *q = tr(s); float w = lang_width(q, 2.8f) + 36.0f; rv_rect(640.0f - w * 0.5f, 176.0f, w, 40.0f, 0.02f, 0.02f, 0.03f, 0.8f); rv_text(q, 640.0f, 196.0f, 2.8f, 0, 1, 1, 1, 1); }
    play_flash_draw();
    if (g_stream_on) { glColor4f(0.95f, 0.16f, 0.16f, (now / 500u) & 1u ? 1.0f : 0.4f); rv_disc(1240.0f, 690.0f, 8.0f); } else if (g_stream_msg[0]) rv_text(g_stream_msg, 640.0f, 610.0f, 2.2f, 0, 1.0f, 0.7f, 0.3f, 1);
    rv_end();
}
#endif /* SHANKPIT_RUN_PLAYER_H */
