/* apps/lobby/src/run_shelf.h -- RUNS on the menu: every BIG_O run you played, to pick one and watch it (run_player.h).
 *
 * Founder 2026-12-25: "lets have runs show a list of runs and you can select a run to play back". A row is a run: its picture (taken while
 * it was played, run_tape_host.h; a skyline in the city's colours until there is one) with how long it is and how much of it you have
 * seen, the city's name, when, how it went, and a bin. It scrolls under a finger, the wheel or the arrow keys. Orders, scrolling and
 * where a half-seen run goes on are PARENA (run_player_rules.prn). Included once, by main.c.
 *
 * Founder 2026-12-26: "story mode replays runs with nice affordances very thoughtful very demure". STORY has a list of its own beside
 * ARCADE's: a row is a day (or a night), by the name of the one thing you would tell somebody about it, with the hours it had and the light
 * of them, what came in, and the wrenches there were out for you. A star keeps one: it is never cleared away, and has no bin. */
#ifndef SHANKPIT_RUN_SHELF_H
#define SHANKPIT_RUN_SHELF_H
#include "bigo_story_draw.h"
char *job_name(int); char *job_goal(int, int); char *job_who_name(int);

/* ---- drawing: y goes up, 1280 x 720 ---- */
static void rv_rect(float x, float y, float w, float h, float r, float g, float b, float a) { glColor4f(r, g, b, a); glRectf(x, y, x + w, y + h); }
static void rv_fade(float x, float y, float w, float h, float below, float above) {      /* black, so much of it at the bottom and at the top */
    glBegin(GL_QUADS); glColor4f(0.01f, 0.01f, 0.02f, below); glVertex2f(x, y); glVertex2f(x + w, y); glColor4f(0.01f, 0.01f, 0.02f, above); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd();
}
static void rv_tri(float ax, float ay, float bx, float by, float cx, float cy) { glBegin(GL_TRIANGLES); glVertex2f(ax, ay); glVertex2f(bx, by); glVertex2f(cx, cy); glEnd(); }
static void rv_disc(float x, float y, float r) { glBegin(GL_TRIANGLE_FAN); glVertex2f(x, y); for (int i = 0; i <= 28; i++) { float a = 6.2831853f * (float)i / 28.0f; glVertex2f(x + cosf(a) * r, y + sinf(a) * r); } glEnd(); }
static void rv_disc_ink(float r, float g, float b, float a, float x, float y, float s) { glColor4f(r, g, b, a); rv_disc(x, y, s); }
static void rv_arc(float x, float y, float r, float w, float a0, float a1) {      /* a band, from a0 to a1, in turns */
    glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 24; i++) { float a = 6.2831853f * (a0 + (a1 - a0) * (float)i / 24.0f), c = cosf(a), s = sinf(a); glVertex2f(x + c * (r - w * 0.5f), y + s * (r - w * 0.5f)); glVertex2f(x + c * (r + w * 0.5f), y + s * (r + w * 0.5f)); } glEnd();
}
/* words round a line at cy. side: -1 they begin at x, 0 their middle is there, 1 they end there */
static float rv_text(const char *s, float x, float cy, float size, int side, float r, float g, float b, float a) {
    float w = lang_width(s, size); x -= side < 0 ? 0.0f : side ? w : w * 0.5f;
    glColor4f(0.0f, 0.0f, 0.0f, a * 0.8f); draw_string(s, x + 1.5f, cy + 2.5f * size - 1.5f, size);
    glColor4f(r, g, b, a); draw_string(s, x, cy + 2.5f * size, size);
    return w;
}
static void rv_begin(void) { setup_lobby_2d(); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_FOG); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
static void rv_end(void) { glDisable(GL_BLEND); glLineWidth(1.0f); glColor4f(1, 1, 1, 1); }
static const char *rv_time(int ms, char *s, int size) { int t = ms / 1000; if (t >= 3600) snprintf(s, (size_t)size, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60); else snprintf(s, (size_t)size, "%d:%02d", t / 60, t % 60); return s; }

/* ---- the runs ---- */
#define RUNS_MAX 512
enum { RUNS_ARCADE = 0, RUNS_STORY };
static struct {
    int open, tab, all, count[2];                        /* RUNS_*; how many there are, and of each */
    int n, sel, sorts[2], keys;                          /* n: of this tab, order[] has them. sel: a place in order[]; keys: moved by the keyboard last */
    short order[RUNS_MAX]; int seen[RUNS_MAX]; char city[RUNS_MAX][40]; BigoTapeInfo t[RUNS_MAX];
    int best;                                            /* ARCADE's with the best score, -1 */
    float scroll, v; unsigned last;                      /* how far down, in units; how fast, after a finger lets go */
    int down, moved, hot; float x0, y0, y, scroll0; unsigned y_ms;      /* the finger or the button that is down */
    int bin; unsigned bin_ms;                            /* its bin was pressed once */
    unsigned at, msg_ms; const char *msg;
} g_runs = { .bin = -1, .hot = -1 };
#define RUN_AT(k) (&g_runs.t[g_runs.order[k]])
#define RUN_TAB(t) ((t)->day > 0 ? RUNS_STORY : RUNS_ARCADE)

/* how much of each you have seen: a line each, its name and where you were, ms */
#define RUNS_SEEN BIGO_TAPE_DIR "/watched.txt"
static void run_seen_load(void) {
    char line[128], name[64]; int ms; FILE *f = fopen(RUNS_SEEN, "r");
    memset(g_runs.seen, 0, sizeof g_runs.seen);
    if (!f) return;
    while (fgets(line, sizeof line, f)) if (sscanf(line, "%63s %d", name, &ms) == 2) for (int i = 0; i < g_runs.all; i++) if (!strcmp(g_runs.t[i].file, name)) g_runs.seen[i] = ms;
    fclose(f);
}
static void run_seen_save(void) {      /* only of runs that are still there */
    FILE *f = fopen(RUNS_SEEN, "w"); if (!f) return;
    for (int i = 0; i < g_runs.all; i++) if (g_runs.seen[i] > 0) fprintf(f, "%s %d\n", g_runs.t[i].file, g_runs.seen[i]);
    fclose(f);
}
static void run_seen_keep(const char *file, int ms) { for (int i = 0; i < g_runs.all; i++) if (!strcmp(g_runs.t[i].file, file)) { g_runs.seen[i] = ms > 0 ? ms : 0; run_seen_save(); return; } }
static int run_worth(const BigoTapeInfo *t) { return t->day > 0 ? rl_wild(t->stars, t->kills, t->earned) : t->score; }      /* for the order "best", or "wildest" */
static void runs_sort(const char *keep) {
    g_runs.n = 0;
    for (int i = 0; i < g_runs.all; i++) {      /* a few hundred at most, and nearly in order */
        const BigoTapeInfo *a = &g_runs.t[i]; if (RUN_TAB(a) != g_runs.tab) continue;
        int k = g_runs.n++;
        for (; k > 0; k--) { const BigoTapeInfo *b = RUN_AT(k - 1); if (!rl_before(g_runs.sorts[g_runs.tab], -i, -g_runs.order[k - 1], run_worth(a), run_worth(b), a->ms, b->ms)) break; g_runs.order[k] = g_runs.order[k - 1]; }
        g_runs.order[k] = (short)i;
    }
    if (keep) for (int k = 0; k < g_runs.n; k++) if (!strcmp(RUN_AT(k)->file, keep)) g_runs.sel = k;
    if (g_runs.sel >= g_runs.n) g_runs.sel = g_runs.n ? g_runs.n - 1 : 0;
}
static void runs_load(const char *keep) {
    char was[64] = ""; if (!keep && g_runs.sel < g_runs.n) { snprintf(was, sizeof was, "%s", RUN_AT(g_runs.sel)->file); keep = was; }
    g_runs.all = bigo_tape_list(BIGO_TAPE_DIR, g_runs.t, RUNS_MAX); g_runs.best = -1; g_runs.count[0] = g_runs.count[1] = 0;
    for (int i = 0; i < g_runs.all; i++) {
        const BigoTapeInfo *t = &g_runs.t[i]; g_runs.count[RUN_TAB(t)]++;
        bigo_city_name_of(t->seed, t->kind, g_runs.city[i], (int)sizeof g_runs.city[i]);
        if (t->day <= 0 && t->score > 0 && (g_runs.best < 0 || t->score > g_runs.t[g_runs.best].score)) g_runs.best = i;
        if (keep && keep[0] && !strcmp(t->file, keep)) g_runs.tab = RUN_TAB(t);
    }
    run_seen_load(); runs_sort(keep);
}
/* the one to watch after this one (d 1), or before it (-1): in ARCADE the next on the list, in STORY the day that came after. -1 there is none */
static int runs_beside(int d) {
    if (g_runs.sel >= g_runs.n) return -1;
    if (g_runs.tab == RUNS_ARCADE) { int k = g_runs.sel + d; return k >= 0 && k < g_runs.n ? k : -1; }
    int at = -1; const char *me = RUN_AT(g_runs.sel)->file;      /* (a tape is named for when it began) */
    for (int k = 0; k < g_runs.n; k++) { const char *f = RUN_AT(k)->file; if (strcmp(f, me) * d > 0 && (at < 0 || strcmp(f, RUN_AT(at)->file) * d < 0)) at = k; }
    return at;
}
static void run_day_name(const BigoTapeInfo *t, char *s, int size) { char b[24]; snprintf(b, sizeof b, rl_night(t->minute / 60) ? "NIGHT %d" : "DAY %d", t->day); snprintf(s, (size_t)size, "%s", tr(b)); }
static const char *run_day_title(const BigoTapeInfo *t) { int w = rl_title(t->job > 0, t->down, t->dug, t->stars, t->isle > 0, t->kills, t->fares, t->bought > 0); return tr(w == 1 ? job_name(t->job - 1) : w == 0 && rl_night(t->minute / 60) ? "A QUIET NIGHT" : rl_title_name(w)); }
static int run_day_span(const BigoTapeInfo *t) { int m = (t->to_day - t->day) * 1440 + t->to_minute - t->minute; return m < 0 ? 0 : m; }      /* in the city's minutes */
/* the light of the hours from a minute of the day on, for so many: a line of it */
static void run_sky(float x, float y, float w, float h, int from, int span, float a) {
    int n = span / 30 + 2; glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= n; i++) { int m = (from + (int)((long long)span * i / n)) % 1440; float q = x + w * (float)i / (float)n; glColor4f((float)rl_sky(m, 0) / 255.0f, (float)rl_sky(m, 1) / 255.0f, (float)rl_sky(m, 2) / 255.0f, a); glVertex2f(q, y); glVertex2f(q, y + h); }
    glEnd();
}

/* ---- their pictures ---- */
#define RUN_PICTURES 24
static struct { char file[64]; unsigned tex, used; int ok; } g_run_pic[RUN_PICTURES];
static int g_run_pic_budget;                             /* so many files a frame */
static void run_picture_forget(const char *file) { for (int i = 0; i < RUN_PICTURES; i++) if (!strcmp(g_run_pic[i].file, file)) g_run_pic[i].file[0] = 0; }
/* its texture (the picture is its lower left W x H of 256 x 256), 0: it has none, or not yet */
static unsigned run_picture(const char *file) {
    static unsigned clock; int old = 0; clock++;
    for (int i = 0; i < RUN_PICTURES; i++) { if (!strcmp(g_run_pic[i].file, file)) { g_run_pic[i].used = clock; return g_run_pic[i].ok ? g_run_pic[i].tex : 0; } if (g_run_pic[i].used < g_run_pic[old].used) old = i; }
    if (g_run_pic_budget <= 0) return 0;
    g_run_pic_budget--;
    char tape[160], path[160]; int w = 0, h = 0; static unsigned char px[256 * 256 * 3]; FILE *f;
    snprintf(tape, sizeof tape, "%s/%.63s", BIGO_TAPE_DIR, file); bigo_tape_beside(tape, BIGO_TAPE_PICTURE, path, (int)sizeof path);
    snprintf(g_run_pic[old].file, sizeof g_run_pic[old].file, "%.63s", file); g_run_pic[old].used = clock; g_run_pic[old].ok = 0;
    if ((f = fopen(path, "rb")) != NULL) {
        if (fscanf(f, "P6 %d %d 255", &w, &h) == 2 && w == rp_picture_w() && h == rp_picture_h() && fgetc(f) >= 0) {
            g_run_pic[old].ok = 1; memset(px, 0, sizeof px);
            for (int y = 0; y < h; y++) if (fread(px + (size_t)(h - 1 - y) * 256u * 3u, 3, (size_t)w, f) != (size_t)w) g_run_pic[old].ok = 0;
        }
        fclose(f);
    }
    if (!g_run_pic[old].ok) return 0;
    if (!g_run_pic[old].tex) { GLuint t = 0; glGenTextures(1, &t); g_run_pic[old].tex = t; }
    glBindTexture(GL_TEXTURE_2D, g_run_pic[old].tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 256, 0, GL_RGB, GL_UNSIGNED_BYTE, px); glBindTexture(GL_TEXTURE_2D, 0);
    return g_run_pic[old].tex;
}
static void run_picture_draw(const BigoTapeInfo *t, float x, float y, float w, float h) {
    unsigned tex = run_picture(t->file);
    if (tex) {
        float u = ((float)rp_picture_w() - 0.5f) / 256.0f, v = ((float)rp_picture_h() - 0.5f) / 256.0f;
        glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, tex); glColor4f(1, 1, 1, 1);
        glBegin(GL_QUADS); glTexCoord2f(0.002f, 0.002f); glVertex2f(x, y); glTexCoord2f(u, 0.002f); glVertex2f(x + w, y); glTexCoord2f(u, v); glVertex2f(x + w, y + h); glTexCoord2f(0.002f, v); glVertex2f(x, y + h); glEnd();
        glBindTexture(GL_TEXTURE_2D, 0); glDisable(GL_TEXTURE_2D);
        return;
    }
    static const float sky[9][3] = { { 0.45f, 0.55f, 0.66f }, { 0.50f, 0.52f, 0.58f }, { 0.96f, 0.66f, 0.42f }, { 0.52f, 0.68f, 0.72f }, { 0.36f, 0.50f, 0.72f }, { 0.66f, 0.46f, 0.36f }, { 0.50f, 0.72f, 0.56f }, { 0.86f, 0.42f, 0.56f }, { 0.58f, 0.60f, 0.72f } };
    const float *c = sky[t->kind > 0 && t->kind < 9 ? t->kind : 0];
    glBegin(GL_QUADS); glColor4f(c[0], c[1], c[2], 1); glVertex2f(x, y); glVertex2f(x + w, y); glColor4f(c[0] * 0.35f, c[1] * 0.38f, c[2] * 0.52f, 1); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd();
    for (int row = 0; row < 2; row++) for (int i = 0; i < 9; i++) {      /* a skyline of its own */
        unsigned q = (t->seed + (unsigned)(i * 7 + row * 131)) * 2654435761u; q ^= q >> 15; float bw = w / 9.0f, bx = x + bw * (float)i, tall = h * ((row ? 0.16f : 0.30f) + (row ? 0.26f : 0.42f) * (float)(q & 255u) / 255.0f), k = row ? 0.13f : 0.24f;
        rv_rect(bx, y, bw + 0.5f, tall, c[0] * k, c[1] * k, c[2] * k + 0.02f, 1);
        if (row) for (int j = 0; j < 6; j++) if (q >> (j + 8) & 1u) rv_rect(bx + 4.0f + (float)(j % 2) * 8.0f, y + 5.0f + (float)(j / 2) * 9.0f, 3.5f, 4.0f, 1.0f, 0.84f, 0.45f, 0.75f);
    }
}

/* ---- the list ---- */
#define RUNS_X 56.0f
#define RUNS_W 1152.0f
#define RUNS_TOP 616.0f      /* the rows are below this */
#define RUNS_ROW 116.0f
#define RUNS_PIC_W 178.0f
#define RUNS_PIC_H 100.0f
#define RUNS_BIN_X (RUNS_X + RUNS_W - 66.0f)
static float runs_row_y(int k) { return RUNS_TOP - RUNS_ROW * (float)(k + 1) + g_runs.scroll + 8.0f; }      /* its lower edge */
static float runs_scroll_max(void) { return (float)rl_scroll_max(g_runs.n, (int)RUNS_ROW, (int)RUNS_TOP - 12); }
static void runs_scroll_to(float s) { float m = runs_scroll_max(); g_runs.scroll = s < 0 ? 0 : s > m ? m : s; }
static void runs_show(int k) { float top = RUNS_ROW * (float)k; if (top < g_runs.scroll) runs_scroll_to(top); else if (top + RUNS_ROW > g_runs.scroll + RUNS_TOP - 12.0f) runs_scroll_to(top + RUNS_ROW - RUNS_TOP + 12.0f); }
static float runs_sort_w(void) { return 146.0f; }
static float runs_sort_x(int i) { return RUNS_X + RUNS_W - (runs_sort_w() + 10.0f) * (float)(rl_sorts() - i) + 10.0f; }
static void runs_open_list(void) {
    int first = !g_runs.at; runs_load(NULL);
    if (first && g_runs.all) { g_runs.tab = RUN_TAB(&g_runs.t[0]); runs_sort(NULL); }      /* where you played last */
    g_runs.open = 1; g_runs.at = SDL_GetTicks() | 1u; g_runs.down = 0; g_runs.bin = -1; g_runs.v = 0; g_runs.last = 0; g_runs.hot = -1;
    if (first) { g_runs.sel = 0; g_runs.scroll = 0; }
    runs_scroll_to(g_runs.scroll); if (g_runs.n) runs_show(g_runs.sel);
}
static void runs_play(int k, int from_start) {
    if (k < 0 || k >= g_runs.n) return;
    BigoTapeInfo t = *RUN_AT(k); g_runs.sel = k; g_runs.msg = NULL; g_runs.msg_ms = SDL_GetTicks();
    if (tape_play_start(&t, from_start || t.ms <= 0 ? 0 : rp_resume(g_runs.seen[g_runs.order[k]], t.ms), &g_runs.msg)) g_runs.open = 0;
    else { app_state = STATE_LOBBY; setup_lobby_2d(); if (!g_runs.open) runs_open_list(); }
}
/* the run that has just ended: from its beginning */
static int tape_watch_last(void) {
    const char *p; char file[64];
    bigo_tape_stop(&g_bigo, BIGO_TAPE_DIED);             /* it was still on the fall */
    if ((p = bigo_tape_last()) == NULL) return 0;
    snprintf(file, sizeof file, "%.63s", strrchr(p, '/') ? strrchr(p, '/') + 1 : p);
    bigo_leave(); runs_load(file); g_bigo_cards_ms = 0; g_runs.at = 1u;
    if (g_runs.n && !strcmp(RUN_AT(g_runs.sel)->file, file)) runs_play(g_runs.sel, 1); else { app_state = STATE_LOBBY; setup_lobby_2d(); runs_open_list(); }
    return 1;
}
enum { RUNS_NOTHING = -1, RUNS_LEAVE = -2, RUNS_TAB = -5 /* and -6 */, RUNS_SORT = -10, RUNS_BIN = 1000, RUNS_STAR = 2000 };      /* or a row; RUNS_BIN, RUNS_STAR + a row */
#define RUNS_TAB_W 150.0f
static float runs_tab_x(int i) { return 334.0f + (RUNS_TAB_W + 8.0f) * (float)i; }
static int runs_hit(float x, float y) {
    if (y >= RUNS_TOP) {
        if (x < RUNS_X + 60.0f && y >= 640.0f) return RUNS_LEAVE;
        if (y >= 634.0f && y <= 706.0f) for (int i = 0; i < 2; i++) if (x >= runs_tab_x(i) && x <= runs_tab_x(i) + RUNS_TAB_W) return RUNS_TAB - i;
        if (y >= 634.0f && y <= 706.0f && g_runs.n > 1) for (int i = 0; i < rl_sorts(); i++) if (x >= runs_sort_x(i) && x <= runs_sort_x(i) + runs_sort_w()) return RUNS_SORT - i;
        return RUNS_NOTHING;
    }
    if (x < RUNS_X || x > RUNS_X + RUNS_W) return RUNS_NOTHING;
    int k = (int)((RUNS_TOP + g_runs.scroll - y) / RUNS_ROW);
    if (k < 0 || k >= g_runs.n || y < runs_row_y(k) || y > runs_row_y(k) + RUNS_PIC_H + 4.0f) return RUNS_NOTHING;
    if (g_runs.bin == k) return x >= RUNS_BIN_X - 150.0f ? RUNS_BIN + k : k;
    if (x < RUNS_BIN_X) return k;
    return RUN_AT(k)->kept || y > runs_row_y(k) + RUNS_PIC_H * 0.5f + 2.0f ? RUNS_STAR + k : RUNS_BIN + k;      /* the star over the bin; one that is kept has no bin */
}
/* the star of the k'th: on, or off again */
static void run_star(int k) {
    char file[64]; int on; if (k < 0 || k >= g_runs.n) return;
    snprintf(file, sizeof file, "%s", RUN_AT(k)->file); on = !RUN_AT(k)->kept;
    if (bigo_tape_keep(BIGO_TAPE_DIR, file, on)) { g_runs.t[g_runs.order[k]].kept = on; g_runs.msg = on ? "KEPT: IT IS NEVER CLEARED AWAY" : NULL; g_runs.msg_ms = SDL_GetTicks(); }
}
static void runs_act(int hit) {
    if (hit == RUNS_LEAVE) g_runs.open = 0;
    else if (hit <= RUNS_SORT) { g_runs.sorts[g_runs.tab] = RUNS_SORT - hit; runs_sort(NULL); g_runs.sel = 0; g_runs.scroll = 0; g_runs.v = 0; }
    else if (hit <= RUNS_TAB) { if (g_runs.tab != RUNS_TAB - hit) { g_runs.tab = RUNS_TAB - hit; g_runs.sel = 0; g_runs.scroll = 0; g_runs.v = 0; g_runs.bin = -1; g_runs.msg = NULL; runs_sort(NULL); } }
    else if (hit >= RUNS_STAR) { g_runs.sel = hit - RUNS_STAR; run_star(g_runs.sel); }
    else if (hit >= RUNS_BIN) {
        int k = hit - RUNS_BIN;
        if (g_runs.bin != k) { g_runs.bin = k; g_runs.bin_ms = SDL_GetTicks(); return; }
        g_runs.bin = -1;                                 /* twice: it goes */
        char file[64]; snprintf(file, sizeof file, "%s", RUN_AT(k)->file);
        if (bigo_tape_remove(BIGO_TAPE_DIR, file)) run_picture_forget(file);
        g_runs.sel = k; runs_load(""); g_runs.sel = k < g_runs.n ? k : g_runs.n ? g_runs.n - 1 : 0; run_seen_save(); runs_scroll_to(g_runs.scroll);
    } else if (hit >= 0) runs_play(hit, 0);
}
static void runs_move(int d) {
    if (!g_runs.n) return;
    g_runs.sel += d; if (g_runs.sel < 0) g_runs.sel = 0;
    if (g_runs.sel >= g_runs.n) g_runs.sel = g_runs.n - 1;
    g_runs.keys = 1; g_runs.v = 0; g_runs.hot = RUNS_NOTHING; runs_show(g_runs.sel);
}
static int runs_event(const SDL_Event *e) {
    if (!g_runs.open) return 0;
    if (e->type == SDL_KEYDOWN) {
        SDL_Keycode k = e->key.keysym.sym;
        if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE) { if (g_runs.bin >= 0) g_runs.bin = -1; else g_runs.open = 0; }
        else if (k == SDLK_UP) runs_move(-1);
        else if (k == SDLK_DOWN) runs_move(1);
        else if (k == SDLK_PAGEUP) runs_move(-5);
        else if (k == SDLK_PAGEDOWN) runs_move(5);
        else if (k == SDLK_HOME) runs_move(-RUNS_MAX);
        else if (k == SDLK_END) runs_move(RUNS_MAX);
        else if (k == SDLK_LEFT || k == SDLK_RIGHT) runs_act(RUNS_SORT - (g_runs.sorts[g_runs.tab] + (k == SDLK_RIGHT ? 1 : rl_sorts() - 1)) % rl_sorts());
        else if (k == SDLK_TAB) runs_act(RUNS_TAB - !g_runs.tab);
        else if (k == SDLK_s && g_runs.n) runs_act(RUNS_STAR + g_runs.sel);
        else if (k == SDLK_DELETE && g_runs.n && !RUN_AT(g_runs.sel)->kept) runs_act(RUNS_BIN + g_runs.sel);
        else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) && g_runs.n) runs_play(g_runs.sel, 0);
        return 1;
    }
    if (e->type == SDL_MOUSEWHEEL) { g_runs.v = 0; runs_scroll_to(g_runs.scroll - (float)e->wheel.y * RUNS_ROW * 0.75f); return 1; }
    if (e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP || e->type == SDL_MOUSEMOTION) {
        int mx, my, motion = e->type == SDL_MOUSEMOTION; unsigned now = SDL_GetTicks();
        remap_mouse(motion ? e->motion.x : e->button.x, motion ? e->motion.y : e->button.y, &mx, &my);
        float x = (float)mx, y = (float)my;
        if (motion) {
            if (!g_runs.down) { int touch = e->motion.which == SDL_TOUCH_MOUSEID; g_runs.hot = touch ? RUNS_NOTHING : runs_hit(x, y); g_runs.keys = 0; return 1; }
            if (!g_runs.moved && fabsf(y - g_runs.y0) + fabsf(x - g_runs.x0) > 14.0f) g_runs.moved = 1;
            if (g_runs.moved) {
                unsigned dt = now - g_runs.y_ms; if (dt > 0) { g_runs.v = g_runs.v * 0.4f + 0.6f * (y - g_runs.y) * 1000.0f / (float)dt; g_runs.y = y; g_runs.y_ms = now; }
                runs_scroll_to(g_runs.scroll0 + y - g_runs.y0);
            }
            return 1;
        }
        if (e->button.button != SDL_BUTTON_LEFT) return 1;
        if (e->type == SDL_MOUSEBUTTONDOWN) { g_runs.down = 1; g_runs.moved = 0; g_runs.x0 = x; g_runs.y0 = g_runs.y = y; g_runs.scroll0 = g_runs.scroll; g_runs.y_ms = now; g_runs.v = 0; g_runs.hot = runs_hit(x, y); g_runs.keys = 0; return 1; }
        if (!g_runs.down) return 1;                      /* the click that opened it lets go */
        g_runs.down = 0;
        if (g_runs.moved) { if (now - g_runs.y_ms > 80u) g_runs.v = 0; g_runs.hot = RUNS_NOTHING; return 1; }
        g_runs.v = 0;
        int hit = runs_hit(x, y); if (hit == runs_hit(g_runs.x0, g_runs.y0)) runs_act(hit);
        if (e->button.which == SDL_TOUCH_MOUSEID) g_runs.hot = RUNS_NOTHING;
        return 1;
    }
    return 0;
}
static void runs_bin_draw(float x, float y, float s) {      /* a bin round (x, y) */
    glRectf(x - 8.0f * s, y - 11.0f * s, x + 8.0f * s, y + 6.0f * s); glRectf(x - 11.0f * s, y + 8.0f * s, x + 11.0f * s, y + 11.0f * s); glRectf(x - 4.0f * s, y + 11.0f * s, x + 4.0f * s, y + 14.0f * s);
}
static void run_star_draw(float x, float y, float r, int full) {      /* a star round (x, y), in the colour that is set */
    float p[10][2]; for (int i = 0; i < 10; i++) { float a = 1.5707963f + 0.6283185f * (float)i, q = i & 1 ? r * 0.44f : r; p[i][0] = x + cosf(a) * q; p[i][1] = y + sinf(a) * q; }
    if (full) { glBegin(GL_TRIANGLE_FAN); glVertex2f(x, y); for (int i = 0; i <= 10; i++) glVertex2f(p[i % 10][0], p[i % 10][1]); glEnd(); }
    glLineWidth(2.0f); glBegin(GL_LINE_LOOP); for (int i = 0; i < 10; i++) glVertex2f(p[i][0], p[i][1]); glEnd(); glLineWidth(1.0f);
}
static const char *run_dollars(int v, char *s, int size) { char d[16], *q = s; int n = snprintf(d, sizeof d, "%d", v < 0 ? -v : v); if (size < 24) { s[0] = 0; return s; } if (v < 0) *q++ = '-'; *q++ = '$'; for (int i = 0; i < n; i++) { if (i && (n - i) % 3 == 0) *q++ = ','; *q++ = d[i]; } *q = 0; return s; }
static void run_when(const BigoTapeInfo *t, char *s, int size) {
    static const char *const MON[12] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
    time_t when = (time_t)t->began, now = time(NULL); struct tm a, b; const struct tm *p = localtime(&when);
    if (!p || t->began <= 0) { snprintf(s, (size_t)size, "%.20s", t->file); return; }
    a = *p; p = localtime(&now); b = p ? *p : a;
    char clock[8]; snprintf(clock, sizeof clock, "%02d:%02d", a.tm_hour, a.tm_min);
    a.tm_hour = b.tm_hour = 12; a.tm_min = b.tm_min = a.tm_sec = b.tm_sec = 0; double days = difftime(mktime(&b), mktime(&a)) / 86400.0;
    if (days > -0.5 && days < 0.5) snprintf(s, (size_t)size, "%s  %s", tr("TODAY"), clock); else if (days >= 0.5 && days < 1.5) snprintf(s, (size_t)size, "%s  %s", tr("YESTERDAY"), clock);
    else snprintf(s, (size_t)size, "%s %d  %s", tr(MON[a.tm_mon % 12]), a.tm_mday, clock);
}
static void run_badge(const char *s, float right, float y, float size, float r, float g, float b, float a) { float w = lang_width(s, size) + 12.0f; rv_rect(right - w, y, w, 5.0f * size + 10.0f, r, g, b, a); rv_text(s, right - w * 0.5f, y + 2.5f * size + 5.0f, size, 0, 1, 1, 1, 1); }
static void runs_row_draw(int k) {
    int i = g_runs.order[k], hot = g_runs.keys ? k == g_runs.sel : g_runs.hot >= 0 && (g_runs.hot % RUNS_BIN == k); const BigoTapeInfo *t = &g_runs.t[i]; float y = runs_row_y(k), h = RUNS_PIC_H + 4.0f, x = RUNS_X; char s[96], b[32];
    if (y > RUNS_TOP || y + h < 0.0f) return;
    int seen = t->ms > 0 ? rp_watched_pm(g_runs.seen[i], t->ms) : 0;
    if (hot) rv_rect(x, y, RUNS_W, h, 0.13f, 0.24f, 0.36f, 1); else rv_rect(x, y, RUNS_W, h, 0.065f, 0.085f, 0.125f, 1);
    if (k == g_runs.sel) rv_rect(x - 5.0f, y, 5.0f, h, 1.0f, 0.85f, 0.3f, 1);
    float px = x + 2.0f, py = y + 2.0f;
    run_picture_draw(t, px, py, RUNS_PIC_W, RUNS_PIC_H);
    if (hot && (g_runs.keys || g_runs.hot < RUNS_BIN)) { rv_rect(px, py, RUNS_PIC_W, RUNS_PIC_H, 0, 0, 0, 0.35f); glColor4f(0, 0, 0, 0.6f); rv_disc(px + RUNS_PIC_W * 0.5f, py + RUNS_PIC_H * 0.5f, 25.0f); glColor4f(1, 1, 1, 1); rv_tri(px + RUNS_PIC_W * 0.5f - 8.0f, py + RUNS_PIC_H * 0.5f - 13.0f, px + RUNS_PIC_W * 0.5f - 8.0f, py + RUNS_PIC_H * 0.5f + 13.0f, px + RUNS_PIC_W * 0.5f + 15.0f, py + RUNS_PIC_H * 0.5f); }
    if (t->ms > 0) run_badge(rv_time(t->ms, b, (int)sizeof b), px + RUNS_PIC_W - 5.0f, py + 9.0f, 2.2f, 0.02f, 0.02f, 0.03f, 0.82f);
    if (seen > 0) { rv_rect(px, py, RUNS_PIC_W, 4.0f, 0.35f, 0.35f, 0.38f, 0.9f); rv_rect(px, py, RUNS_PIC_W * (float)seen * 0.001f, 4.0f, 0.95f, 0.16f, 0.16f, 1); }
    float tx = px + RUNS_PIC_W + 22.0f, right = RUNS_BIN_X - 14.0f, w = right - tx - 190.0f, used; const int cut = t->ms < 0 || !t->why;
    if (t->day > 0) {      /* a day of STORY */
        for (int j = 0; j < t->stars && j < 5; j++) { float wx = px + 15.0f + 19.0f * (float)j, wy = py + RUNS_PIC_H - 15.0f; bigo_story_wrench(wx + 1.0f, wy - 1.0f, 9.5f, 0, 0, 0, 0.85f); bigo_story_wrench(wx, wy, 9.5f, 1.0f, 0.82f, 0.2f, 1); }
        run_day_name(t, s, (int)sizeof s); used = rv_text(s, tx, y + 80.0f, 3.8f, -1, 1, 1, 1, 1);
        if (t->ms >= 0) { const char *q = run_day_title(t); rv_text(q, tx + used + 22.0f, y + 78.0f, lang_fit(q, 2.6f, right - tx - used - 34.0f), -1, 1.0f, 0.85f, 0.45f, 1); }
        run_when(t, s, (int)sizeof s); used = rv_text(s, tx, y + 50.0f, 2.2f, -1, 0.62f, 0.74f, 0.86f, 1);
        if (cut) rv_text(tr("CUT SHORT"), tx + used + 22.0f, y + 50.0f, 1.9f, -1, 0.80f, 0.60f, 0.42f, 1); else if (t->why == BIGO_TAPE_DIED) rv_text(tr("YOU DIED"), tx + used + 22.0f, y + 50.0f, 1.9f, -1, 0.80f, 0.42f, 0.38f, 1);
        if (t->ms >= 0) {      /* the hours it had, and the light of them, on a line that is a whole day long */
            int span = run_day_span(t); snprintf(s, sizeof s, "%02d:%02d - %02d:%02d", t->minute / 60 % 24, t->minute % 60, t->to_minute / 60 % 24, t->to_minute % 60);
            rv_disc_ink((float)rl_sky(t->minute % 1440, 0) / 255.0f, (float)rl_sky(t->minute % 1440, 1) / 255.0f, (float)rl_sky(t->minute % 1440, 2) / 255.0f, 1, tx + 6.0f, y + 23.0f, 5.5f);
            used = 20.0f + rv_text(s, tx + 20.0f, y + 23.0f, 2.2f, -1, 0.92f, 0.95f, 1.0f, 1);
            float lx = tx + used + 20.0f, lw = 168.0f, u = (float)t->minute / 1440.0f, v = (float)(span > 1440 ? 1440 : span < 12 ? 12 : span) / 1440.0f;
            rv_rect(lx, y + 21.0f, lw, 4.0f, 1, 1, 1, 0.10f);
            if (u + v <= 1.0f) run_sky(lx + lw * u, y + 19.5f, lw * v, 7.0f, t->minute, (int)(v * 1440.0f), 1); else { run_sky(lx + lw * u, y + 19.5f, lw * (1.0f - u), 7.0f, t->minute, 1440 - t->minute, 1); run_sky(lx, y + 19.5f, lw * (u + v - 1.0f), 7.0f, 0, (int)((u + v - 1.0f) * 1440.0f), 1); }
            float fx = lx + lw + 24.0f;
            if (t->fares) { snprintf(s, sizeof s, t->fares == 1 ? "1 FARE" : "%d FARES", t->fares); fx += rv_text(tr(s), fx, y + 23.0f, 2.0f, -1, 0.70f, 0.78f, 0.86f, 1) + 20.0f; }
            if (t->kills) { snprintf(s, sizeof s, "%d KILLS", t->kills); if (fx + lang_width(tr(s), 2.0f) < right - 130.0f) rv_text(tr(s), fx, y + 23.0f, 2.0f, -1, 0.70f, 0.78f, 0.86f, 1); }
        }
    } else {
        float size = lang_fit(g_runs.city[i], 3.8f, w * 0.72f); used = rv_text(g_runs.city[i], tx, y + 80.0f, size, -1, 1, 1, 1, 1);
        if (i == g_runs.best) { const char *q = tr("BEST SCORE"); run_badge(q, tx + used + 26.0f + lang_width(q, 1.8f), y + 71.0f, 1.8f, 0.72f, 0.50f, 0.06f, 1); }
        run_when(t, s, (int)sizeof s); used = rv_text(s, tx, y + 50.0f, 2.4f, -1, 0.62f, 0.74f, 0.86f, 1);
        if (t->kind) used += 22.0f + rv_text(tr(bigo_city_kind_label(t->kind)), tx + used + 22.0f, y + 50.0f, 2.0f, -1, 0.45f, 0.55f, 0.66f, 1);
        if (t->ms < 0) rv_text(tr("CUT SHORT"), tx, y + 22.0f, 2.4f, -1, 0.95f, 0.62f, 0.30f, 1);
        else {
            if (cut) rv_text(tr("CUT SHORT"), tx + used + 22.0f, y + 50.0f, 1.9f, -1, 0.80f, 0.60f, 0.42f, 1);
            snprintf(s, sizeof s, "LEVEL %d", t->level); used = rv_text(tr(s), tx, y + 22.0f, 2.4f, -1, 0.92f, 0.95f, 1.0f, 1);
            snprintf(s, sizeof s, "%d KILLS", t->kills); rv_text(tr(s), tx + used + 26.0f, y + 22.0f, 2.4f, -1, 0.92f, 0.95f, 1.0f, 1);
        }
    }
    if (g_runs.bin == k) { const char *q = tr("DELETE"); int over = g_runs.hot == RUNS_BIN + k; rv_rect(RUNS_BIN_X - 150.0f, y, 216.0f, h, over ? 0.86f : 0.70f, 0.13f, 0.12f, 1); glColor4f(1, 1, 1, 1); runs_bin_draw(RUNS_BIN_X + 32.0f, y + h * 0.5f, 1.0f); rv_text(q, RUNS_BIN_X - 58.0f, y + h * 0.5f, lang_fit(q, 3.0f, 150.0f), 0, 1, 1, 1, 1); if (pad_menu_kind()) rv_text(pad_sign(3), RUNS_BIN_X - 58.0f, y + 20.0f, 2.2f, 0, 1, 1, 1, 1); return; }
    if (t->day > 0) { if (t->earned > 0) { s[0] = '+'; run_dollars(t->earned, s + 1, (int)sizeof s - 1); rv_text(s, right, y + 47.0f, 3.2f, 1, 0.45f, 0.92f, 0.45f, 1); rv_text(tr("EARNED"), right, y + 22.0f, 1.7f, 1, 0.36f, 0.58f, 0.40f, 1); } }
    else if (t->ms >= 0) { snprintf(s, sizeof s, "%d", t->score); rv_text(s, right, y + 64.0f, 4.2f, 1, 1.0f, 0.85f, 0.3f, 1); rv_text(tr("SCORE"), right, y + 34.0f, 1.8f, 1, 0.62f, 0.56f, 0.34f, 1); }
    int over = g_runs.hot == RUNS_STAR + k; float sy = t->kept ? y + h * 0.5f : y + h * 0.73f;
    if (pad_menu_kind() && k == g_runs.sel) { rv_text(pad_sign(2), RUNS_BIN_X + 4.0f, sy, 2.0f, 0, 1, 1, 1, 1); if (!t->kept) rv_text(pad_sign(3), RUNS_BIN_X + 4.0f, y + h * 0.27f, 2.0f, 0, 1, 1, 1, 1); }      /* a controller's X and Y */
    if (t->kept) glColor4f(1.0f, 0.82f, 0.2f, 1); else glColor4f(over ? 1.0f : 0.34f, over ? 0.82f : 0.40f, over ? 0.3f : 0.48f, 1);
    run_star_draw(RUNS_BIN_X + 32.0f, sy, 13.0f, t->kept);
    if (!t->kept) { over = g_runs.hot == RUNS_BIN + k; glColor4f(over ? 1.0f : 0.34f, over ? 0.40f : 0.40f, over ? 0.36f : 0.48f, 1); runs_bin_draw(RUNS_BIN_X + 32.0f, y + h * 0.27f, 0.86f); }
}
static void draw_runs(void) {
    static const char *const SORT[2][3] = { { "NEWEST", "BEST", "LONGEST" }, { "NEWEST", "WILDEST", "LONGEST" } }, *const TAB[2] = { "ARCADE", "STORY" };
    char s[96]; unsigned now = SDL_GetTicks(), dt = g_runs.last ? now - g_runs.last : 0u;
    if (!g_runs.open) return;
    g_runs.last = now | 1u; g_run_pic_budget = 2;
    if (!g_runs.down && g_runs.v != 0.0f) { float was = g_runs.scroll; runs_scroll_to(g_runs.scroll + g_runs.v * (float)(dt > 60u ? 60u : dt) * 0.001f); g_runs.v = was == g_runs.scroll ? 0.0f : (float)rl_fling((int)g_runs.v, (int)dt); }
    if (g_runs.bin >= 0 && now - g_runs.bin_ms > 4000u) g_runs.bin = -1;
    rv_begin();
    rv_rect(0, 0, (float)VIRTUAL_W, (float)VIRTUAL_H, 0.02f, 0.025f, 0.05f, 1);
    int first = (int)(g_runs.scroll / RUNS_ROW); for (int k = first; k < g_runs.n && k < first + 8; k++) runs_row_draw(k);
    float most = runs_scroll_max();
    if (most > 0.0f) { float all = RUNS_TOP - 24.0f, part = all * all / (all + most), at = 12.0f + (all - part) * (1.0f - g_runs.scroll / most); rv_rect(1226.0f, 12.0f, 6.0f, all, 0.10f, 0.12f, 0.17f, 1); rv_rect(1226.0f, at, 6.0f, part, 0.42f, 0.50f, 0.60f, 1); }
    /* the top, over whatever has scrolled under it */
    rv_rect(0, RUNS_TOP + 2.0f, (float)VIRTUAL_W, 104.0f, 0.02f, 0.025f, 0.05f, 1); rv_fade(0, RUNS_TOP - 12.0f, (float)VIRTUAL_W, 14.0f, 0.0f, 0.8f);
    int hot = g_runs.hot == RUNS_LEAVE; glColor4f(hot ? 1.0f : 0.75f, hot ? 1.0f : 0.85f, hot ? 1.0f : 0.95f, 1); glLineWidth(4.0f); glBegin(GL_LINES); glVertex2f(76, 672); glVertex2f(92, 688); glVertex2f(76, 672); glVertex2f(92, 656); glVertex2f(76, 672); glVertex2f(106, 672); glEnd(); glLineWidth(1.0f);
    { const char *q = tr("RUNS"); rv_text(q, 126.0f, 672.0f, lang_fit(q, lang_letters_sheet() >= 0 ? 5.0f : 6.4f, 190.0f), -1, 0.0f, 1.0f, 1.0f, 1); }
    for (int i = 0; i < 2; i++) {      /* whose they are */
        int on = i == g_runs.tab, over = g_runs.hot == RUNS_TAB - i; const char *q = tr(TAB[i]); float x = runs_tab_x(i), size = lang_fit(q, 2.8f, RUNS_TAB_W - 46.0f), l = on ? 1.0f : over ? 0.90f : 0.58f;
        char c[12]; snprintf(c, sizeof c, "%d", g_runs.count[i]); float tw = lang_width(q, size) + 8.0f + lang_width(c, 1.8f), at = x + (RUNS_TAB_W - tw) * 0.5f;
        if (over && !on) rv_rect(x, 650.0f, RUNS_TAB_W, 44.0f, 1, 1, 1, 0.05f);
        rv_text(q, at, 673.0f, size, -1, l, l, l, 1); if (g_runs.count[i]) rv_text(c, at + tw, 670.0f, 1.8f, 1, l * 0.62f, l * 0.72f, l * 0.84f, 1);
        rv_rect(x + 10.0f, 648.0f, RUNS_TAB_W - 20.0f, on ? 3.5f : 1.0f, on ? 1.0f : 0.30f, on ? 0.82f : 0.35f, on ? 0.25f : 0.42f, 1);
    }
    if (pad_menu_kind()) { rv_text(pad_sign(1), 50.0f, 672.0f, 2.2f, 0, 1, 1, 1, 1); rv_text(pad_sign(9), runs_tab_x(0) - 13.0f, 673.0f, 2.2f, 0, 1, 1, 1, 1); rv_text(pad_sign(10), runs_tab_x(1) + RUNS_TAB_W + 8.0f, 673.0f, 2.2f, 0, 1, 1, 1, 1); if (g_runs.n > 1) rv_text(pad_sign(PAD_SIGN_SIDES), runs_sort_x(0) - 24.0f, 672.0f, 2.2f, 0, 1, 1, 1, 1); }
    double mb = 0; for (int i = 0; i < g_runs.n; i++) mb += (double)RUN_AT(i)->bytes / 1048576.0;
    if (g_runs.msg && now - g_runs.msg_ms > 6000u) g_runs.msg = NULL;
    const int good = g_runs.msg && g_runs.n && RUN_AT(g_runs.sel)->kept; char kept_[64] = ""; int k_ = 0; for (int i = 0; i < g_runs.n; i++) k_ += RUN_AT(i)->kept;
    if (g_runs.msg) snprintf(s, sizeof s, "%s", g_runs.msg); else if (g_runs.tab) snprintf(s, sizeof s, "%.0f MB", mb < 1.0 ? 1.0 : mb); else snprintf(s, sizeof s, "%d RECORDED, %.0f MB", g_runs.n, mb);
    if (k_ && !g_runs.msg) snprintf(kept_, sizeof kept_, "%d KEPT", k_);
    if (g_runs.n || g_runs.msg) { float used = rv_text(tr(s), 126.0f, 633.0f, lang_fit(tr(s), 1.9f, 700.0f), -1, good ? 1.0f : g_runs.msg ? 1.0f : 0.42f, good ? 0.82f : g_runs.msg ? 0.5f : 0.54f, good ? 0.3f : g_runs.msg ? 0.35f : 0.64f, 1); if (kept_[0]) rv_text(tr(kept_), 126.0f + used + 20.0f, 633.0f, 1.9f, -1, 0.72f, 0.60f, 0.24f, 1); }
    if (g_runs.n > 1) for (int i = 0; i < rl_sorts(); i++) {
        int on = i == g_runs.sorts[g_runs.tab], over = g_runs.hot == RUNS_SORT - i; const char *q = tr(SORT[g_runs.tab][i]); float x = runs_sort_x(i);
        if (on) rv_rect(x, 650.0f, runs_sort_w(), 44.0f, 0.90f, 0.93f, 0.97f, 1); else rv_rect(x, 650.0f, runs_sort_w(), 44.0f, over ? 0.20f : 0.12f, over ? 0.25f : 0.15f, over ? 0.33f : 0.21f, 1);
        float size = lang_fit(q, 2.4f, runs_sort_w() - 20.0f); glColor4f(on ? 0.05f : 0.80f, on ? 0.07f : 0.86f, on ? 0.10f : 0.92f, 1); draw_string(q, x + (runs_sort_w() - lang_width(q, size)) * 0.5f, 672.0f + 2.5f * size, size);
    }
    if (!g_runs.n) { const char *q = tr(g_runs.tab ? "NOTHING YET. EVERY DAY OF STORY IS KEPT HERE." : "NOTHING YET. EVERY RUN YOU PLAY IS KEPT HERE."); rv_text(q, 640.0f, 380.0f, lang_fit(q, 3.2f, 1100.0f), 0, 0.80f, 0.86f, 0.92f, 1); }
    rv_end();
}
#endif /* SHANKPIT_RUN_SHELF_H */
