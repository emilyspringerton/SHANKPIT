/* bigo_reel.c -- see bigo_reel.h. */
#include "bigo_reel.h"
#include <stdlib.h>
#include <string.h>
int rp_keep_ms(int); int rp_look_ms(void); int rp_harm_u(void); int rp_harm_most(void); int rp_mark_gap_ms(int); int rp_mark_rank(int, int); int rp_mark_level(int); int rp_heat_bars(void); int rp_heat_pm(int, int, int, int);

typedef struct { int ms, blast; float a[7]; } Harm;
typedef struct { int ms; float x, z; } Place;
typedef struct { int ms; TapeHappened h; } Took;
#define KEEPS 256
static struct {
    TapeIn in; int open; BigoReel r;
    TapeKeep keep[KEEPS]; int keeps, keep_at;
    Harm *harm; int harms, harm_cap; Place *place; int places, place_cap; Took *took; int tooks, took_cap;
    BigoDiary day; int slept, second;
} G;

/* one more at the end of a list that grows */
static void *more(void *list, int n, int *cap, size_t size) {
    if (n < *cap) return list;
    int c = *cap ? *cap * 2 : 64; void *p = realloc(list, size * (size_t)c);
    if (p) *cap = c;
    return p;
}
const BigoReel *bigo_reel(void) { return &G.r; }
void bigo_reel_close(void) {
    if (G.open) tape_in_close(&G.in);
    for (int i = 0; i < G.keeps; i++) tape_keep_drop(&G.keep[i]);
    free(G.harm); free(G.place); free(G.took); free(G.r.kills); free(G.r.hour);
    memset(&G, 0, sizeof G);
}
int bigo_reel_open(const char *path, int len_ms) {
    bigo_reel_close();
    if (!bigo_tape_read_open(&G.in, path)) return 0;
    G.open = 1; G.r.len = len_ms > 0 ? len_ms : 0; G.r.story = atoi(tape_in_head(&G.in, "day")) > 0;
    { char end[256]; G.slept = tape_end_line(path, end, (int)sizeof end) && tape_word(end, "why", 0) == BIGO_TAPE_SLEPT; }
    if (tape_in_keep(&G.in, &G.keep[0])) G.keeps = 1;            /* the very beginning */
    G.keep_at = rp_keep_ms(G.r.len);
    return 1;
}
static void mark(int ms, int kind, int arg) {
    BigoReel *r = &G.r; BigoMark m = { ms, kind, arg };
    if (r->marks && ms - r->mark[r->marks - 1].ms < rp_mark_gap_ms(r->len) && kind != BIGO_MARK_END && kind != BIGO_MARK_BED) {      /* two in one place: the better one */
        if (rp_mark_rank(kind, arg) > rp_mark_rank(r->mark[r->marks - 1].kind, r->mark[r->marks - 1].arg)) r->mark[r->marks - 1] = m;
        return;
    }
    if (r->marks < BIGO_MARKS_MAX) r->mark[r->marks++] = m;
}
static void look(int ms) {
    static BigoRun x; static PlayerState you; BigoReel *r = &G.r; BigoMark news[BIGO_DIARY_NEWS]; int minute = 0, much, s = ms / 1000;
    if (!bigo_tape_read_run(&G.in, &x)) return;
    x.now_ms = (unsigned)G.in.clock;                             /* (its times are read as the tape's own) */
    if (r->story) { bigo_tape_read_hero(&G.in, &you, &minute); much = bigo_diary_busy(&G.day, &x, &you); } else much = G.day.seen && x.kills > G.day.kills ? x.kills - G.day.kills : 0;
    int n = bigo_diary_look(&G.day, &x, news, BIGO_DIARY_NEWS); G.day.hp = you.health; if (r->story && n && much < 200) much = 200;      /* what is worth telling is worth seeing */
    for (int i = 0; i < n; i++) if (news[i].kind != BIGO_MARK_LEVEL || rp_mark_level(news[i].arg)) mark(ms, news[i].kind, news[i].arg);
    while (r->secs <= s) { unsigned short *p = (unsigned short *)more(r->kills, r->secs, &r->cap, sizeof *p); if (!p) return; r->kills = p; p[r->secs++] = 0; }
    much = r->story ? (much > r->kills[s] ? much : r->kills[s]) : r->kills[s] + much;
    r->kills[s] = (unsigned short)(much > 65535 ? 65535 : much);
    while (r->story && r->hours <= s) { short *p = (short *)more(r->hour, r->hours, &r->hour_cap, sizeof *p); if (!p) return; r->hour = p; p[r->hours++] = (short)minute; }
}
int bigo_reel_hour(int ms) { const BigoReel *r = &G.r; int s = ms / 1000; return !r->story || ms < 0 || !r->hours ? -1 : r->hour[s < r->hours ? s : r->hours - 1]; }
int bigo_reel_quiet(int ms, int *since) {
    const BigoReel *r = &G.r; int s = ms / 1000, a = s, b = s;
    if (!r->story || ms < 0 || s >= r->secs || r->kills[s]) return 0;
    while (a > 0 && !r->kills[a - 1]) a--;
    while (b < r->secs && !r->kills[b]) b++;
    if (b >= r->secs && !r->done) return 0;
    if (since) *since = ms - a * 1000;
    b = b >= r->secs ? r->len : b * 1000;
    for (int i = 0; i < r->marks; i++) if (r->mark[i].ms > ms && r->mark[i].ms < b) { b = r->mark[i].ms; break; }      /* what is marked is worth seeing */
    return b;
}
static int bar_kills(int bar) {
    const BigoReel *r = &G.r; int bars = rp_heat_bars(), len = r->len ? r->len : r->read_ms, k = 0;
    if (bar < 0 || bar >= bars || len < 1000) return 0;
    int secs = len / 1000 + 1, a = (int)((long long)bar * secs / bars), b = (int)((long long)(bar + 1) * secs / bars);
    for (int s = a; s < (b > a ? b : a + 1) && s < r->secs; s++) k += r->kills[s];
    return k;
}
int bigo_reel_heat(int bar) { return rp_heat_pm(bar_kills(bar), bar_kills(bar - 1), bar_kills(bar + 1), G.r.most); }
static void busiest(void) { G.r.most = 0; for (int i = 0; i < rp_heat_bars(); i++) { int k = bar_kills(i); if (k > G.r.most) G.r.most = k; } }

int bigo_reel_step(void) {
    BigoReel *r = &G.r; TapeHappened h;
    if (!G.open || r->done) return 0;
    for (int to = r->read_ms + 1000; r->read_ms < to && !r->done; ) {
        int ms = r->read_ms + rp_look_ms(), told;
        tape_in_seek(&G.in, G.in.start + ms);
        while ((told = bigo_tape_read_told(&G.in, &h)) != BIGO_TOLD_NOTHING) {
            int at = h.clock - G.in.start;
            if (told == BIGO_TOLD_BUILT) { Place *p = (Place *)more(G.place, G.places, &G.place_cap, sizeof *p); if (p) { G.place = p; p += G.places++; p->ms = at; p->x = h.arg[0]; p->z = h.arg[1]; } }
            else if (told == BIGO_TOLD_TOOK) { Took *p = (Took *)more(G.took, G.tooks, &G.took_cap, sizeof *p); if (p) { G.took = p; p += G.tooks++; p->ms = at; p->h = h; } }
            else if (told == BIGO_TOLD_HIT || told == BIGO_TOLD_BLAST) { Harm *p = (Harm *)more(G.harm, G.harms, &G.harm_cap, sizeof *p); if (p) { G.harm = p; p += G.harms++; p->ms = at; p->blast = told == BIGO_TOLD_BLAST; memcpy(p->a, h.arg, sizeof p->a); } }
        }
        look(ms);
        r->read_ms = ms;
        if (tape_in_over(&G.in)) { r->done = 1; if (!r->len || r->len < ms - 2 * rp_look_ms()) r->len = G.in.hands ? G.in.hands_at[(G.in.hands - 1) % TAPE_HANDS] - G.in.start : 0; if (G.slept) mark(r->len > 800 ? r->len - 800 : r->len, BIGO_MARK_BED, 0); break; }
        if (G.in.tb - G.in.start >= G.keep_at && G.keeps < KEEPS && tape_in_keep(&G.in, &G.keep[G.keeps])) { G.keep_at = G.keep[G.keeps].clock - G.in.start + rp_keep_ms(r->len ? r->len : r->read_ms * 2); G.keeps++; }
    }
    busiest();
    return !r->done;
}
int bigo_reel_mark_at(int ms) { int at = -1; for (int i = 0; i < G.r.marks && G.r.mark[i].ms <= ms; i++) at = i; return at; }

int bigo_reel_goto(int at_ms, BigoCity *c, float *x, float *z) {
    const TapeKeep *from = NULL;
    if (!G.open) return 0;
    while (G.r.read_ms < at_ms && bigo_reel_step()) { }
    for (int i = 0; i < G.keeps && G.keep[i].clock <= G.in.start + at_ms; i++) from = &G.keep[i];
    if (!from || !bigo_tape_goto(at_ms, from)) return 0;
    c->taken_count = 0;
    for (int i = 0; i < c->pickup_count; i++) c->pickups[i].taken = 0;
    for (int i = 0; i < c->pump_count; i++) c->pumps[i].gone = 0;
    for (int i = 0; i < G.tooks && G.took[i].ms <= at_ms; i++) bigo_tape_took(c, &G.took[i].h);
    *x = *z = 0.0f;
    for (int i = 0; i < G.places && G.place[i].ms <= at_ms; i++) { *x = G.place[i].x; *z = G.place[i].z; }
    return 1;
}
int bigo_reel_harm(int at_ms, float x, float z, const BigoTapeStage *stage) {
    const float far_ = (float)rp_harm_u(); int n = 0, end = 0, from;
    #define NEAR_(h) ((h)->a[0] - x < far_ && x - (h)->a[0] < far_ && (h)->a[2] - z < far_ && z - (h)->a[2] < far_)
    while (end < G.harms && G.harm[end].ms <= at_ms) end++;
    for (from = end; from > 0 && n < rp_harm_most(); from--) n += NEAR_(&G.harm[from - 1]);      /* the last so many */
    for (int i = from; i < end; i++) {
        const Harm *h = &G.harm[i]; if (!NEAR_(h)) continue;
        if (h->blast) { if (stage->blast) stage->blast(h->a[0], h->a[1], h->a[2], h->a[3], (int)h->a[4], (int)h->a[5], 1); }
        else if (stage->hit) stage->hit(h->a[0], h->a[1], h->a[2], h->a[3], h->a[4], h->a[5], (int)h->a[6]);
    }
    #undef NEAR_
    return n;
}
