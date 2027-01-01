/* bigo_cozy_folk.c -- see bigo_cozy_folk.h. */
#include "bigo_run.h"
#include "bigo_cozy_host.h"
#include "../common/shared_movement.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* PARENA: bigo_cozy_mind.c, bigo_cozy_talk.c */
int snug_m_trait(int, int); int snug_m_good(int); int snug_m_kind(int); int snug_m_uses(int, int); int snug_m_makes(int, int); int snug_m_bowls(int); int snug_m_feast(void); int snug_m_easy(int, int); int snug_m_likes(int, int); int snug_m_warmer(int, int, int);
int snug_m_craze0(int); int snug_m_level(int); int snug_m_chapter_at(int); int snug_m_day_most(void); int snug_m_grow(int, int); int snug_m_score(int, int, int, int, int, int, int, int, int, int); int snug_m_long(int, int); int snug_m_tell(int, int, int); int snug_m_worth(int, int, int, int);
int snug_m_over(int, int); int snug_m_craze_catch(void); int snug_m_tune_catch(void); int snug_m_differ(void);
char *snug_t_name(int); char *snug_t_tune(int); char *snug_t_on(int, int); char *snug_t_did(int, int); char *snug_t_mad(int); char *snug_t_hums(int); char *snug_t_away(int); char *snug_t_mood(int, int); char *snug_t_story(int, int); char *snug_t_choice(int); char *snug_t_none(int); char *snug_t_along(int, int);
char *snug_t_hug(int); char *snug_t_given(int, int); char *snug_t_told(int, int); char *snug_t_word(int); char *snug_t_hum(int, int); char *snug_t_help(int); char *snug_t_dance(int); char *snug_t_five(int); char *snug_t_hello(int, int); char *snug_t_bye(int); char *snug_t_hail(int, int); char *snug_t_verb(int, int);
char *snug_t_opens(int, int); char *snug_t_gets(int); char *snug_t_catches(int); char *snug_t_sorry(int); char *snug_t_again(int); char *snug_t_ear(int); char *snug_t_found(int); char *snug_t_lacks(int); char *snug_t_back(int); char *snug_t_looks(int); char *snug_t_gift(int); char *snug_t_isle(int);
char *snug_good_name(int); char *snug_line(int, int); int snug_lines(void); int snug_recipe(int, int); int snug_may_try(int, int); int snug_crop_nights(int); int snug_evening_min(void); int snug_wake_hour(void); int snug_want_n(int, int);

#define DEG 57.29578f
#define TUNES 6
static float len(float x, float z) { return sqrtf(x * x + z * z); }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float turn_to(float a, float b) { float d = fmodf(b - a, 360.0f); return d > 180.0f ? d - 360.0f : d < -180.0f ? d + 360.0f : d; }

/* what a tick has in hand */
int snug_m_heart(void);
static BigoRun *R; static BigoCozy *C; static SnugMinds *M; static const BigoCity *CITY; static const PlayerState *YOU; static int MIN, HOME; static unsigned NOW;
static int rnd(int n) { M->rng = M->rng * 1103515245u + 12345u; return n < 1 ? 0 : (int)((M->rng >> 8) % (unsigned)n); }
static int chance(int pct) { return rnd(100) < pct; }
static int evening(void) { return MIN >= snug_evening_min() || MIN < snug_wake_hour() * 60 - 60; }
static float to_you(int i) { return YOU ? len(C->folk[i].x - YOU->x, C->folk[i].z - YOU->z) : 1e6f; }
static float apart(int i, int j) { return len(C->folk[i].x - C->folk[j].x, C->folk[i].z - C->folk[j].z); }
static void uv(float u, float v, float *x, float *z) { bigo_isle_at(&C->home, u, v, x, z); }
static void need(int i, int k, int by) { SnugMind *f = &M->of[i]; f->need[k] = clampi(f->need[k] + by, 0, 1000); }
static int uses(int i, int kind) { return kind >= 0 && kind < SNUG_KINDS && snug_m_uses(i, kind); }
static void own(int i, int kind, int by) { if (kind >= 0 && kind < SNUG_KINDS) M->of[i].has[kind] = clampi(M->of[i].has[kind] + by, 0, 9); }
static void fonder(int i, int by) { SnugMind *f = &M->of[i]; int g = clampi(by, 0, clampi(snug_m_day_most() - f->bond_today, 0, 1000)); f->bond = clampi(f->bond + g, 0, 1000); f->bond_today += g; }
static void like1(int i, int j, int by) { SnugMind *f = &M->of[i]; f->likes[j] = clampi(f->likes[j] + snug_m_warmer(f->likes[j], by, rnd(70)), 5, 100); }
static void like(int i, int j, int by) { if (i != j) { like1(i, j, by); like1(j, i, by); } }
static int most_liked(int i, int least) { int at = i ? 0 : 1; for (int j = 0; j < 5; j++) if (j != i && (least ? M->of[i].likes[j] < M->of[i].likes[at] : M->of[i].likes[j] > M->of[i].likes[at])) at = j; return at; }
static void mad(int i, int g, int by) {      /* mad about it, or madder */
    SnugMind *f = &M->of[i]; if (g < 0 || g >= SNUG_GOODS) return;
    if (f->craze == g) { if (!snug_m_over(i, f->craze_days)) f->mad = clampi(f->mad + by, 0, 100); return; }
    if (by >= f->mad) { f->craze_was = f->craze; f->craze = g; f->mad = clampi(by, 0, 100); f->craze_days = 0; } else f->mad = clampi(f->mad - by / 2, 0, 100);
}
int bigo_cozy_level(const SnugMinds *m, int i) { return snug_m_level(m->of[i].bond); }
int bigo_cozy_away(const SnugMinds *m, int i) { return m->ms < m->of[i].away; }
int bigo_cozy_shows(const SnugMinds *m, int i) { return m->ms < m->of[i].gest_till ? m->of[i].gest : 0; }
int bigo_cozy_over(const SnugMinds *m, int i) { return m->ms < m->of[i].over_till ? m->of[i].over : 0; }
static void gest(int i, int g, int ms) { M->of[i].gest = g; M->of[i].gest_till = M->ms + (unsigned)ms; }
static void over(int i, int o, int ms) { M->of[i].over = o; M->of[i].over_till = M->ms + (unsigned)ms; }
#define SHOWS(I) bigo_cozy_shows(M, I)
#define AWAY(I) bigo_cozy_away(M, I)
#define AT_LEAST(I) snug_m_level(M->of[I].bond)

/* ---- words ----------------------------------------------------------------------------------------------------------------------------------------- */
/* * is a thing, ^ is somebody. What begins a sentence is a capital */
static void fill(char *out, int size, const char *t, const char *star, const char *hat) {
    int n = 0; for (; *t && n < size - 1; t++) { const char *w = *t == '*' ? star : *t == '^' ? hat : NULL; if (!w) { out[n++] = *t; continue; } for (const char *p = w; *p && n < size - 1; p++) { const int first = n == 0 && *p >= 'a' && *p <= 'z'; out[n++] = first ? (char)(*p - 32) : *p; } } out[n] = 0;
}
static const char *good(int g) { return g >= 0 && g < SNUG_GOODS ? snug_good_name(g) : "SOMETHING"; }
static const char *many(int n, int g, char *b, int size) { if (n > 1) snprintf(b, (size_t)size, "%d %s", n, good(g)); else snprintf(b, (size_t)size, "%s", good(g)); return b; }
static void isle_named(int k, char *b, int size) { const BigoIsle *p = CITY ? bigo_isle(CITY, (k & 15) == 15 ? -1 : k & 15, (k >> 4) - 8) : NULL; if (p) { BigoIsle q = *p; bigo_isle_name(&q, b, size); } else snprintf(b, (size_t)size, "somewhere"); }
static void news_says(const SnugNews *w, int me, int you, char *out, int size) {      /* 5: you, the player */
    char what[64], hat[64], b[160]; const char *who = w->who == me ? "I" : w->who == you ? "you" : snug_t_name(w->who); const int lots = w->n > 1;
    if (w->verb == SNUG_V_HUGGED || w->verb == SNUG_V_KICKED || w->verb == SNUG_V_BUILT) snprintf(what, sizeof what, "%d", w->n); else many(w->n, w->what, what, sizeof what);
    if (w->verb == SNUG_V_OUT) isle_named(w->what, hat, sizeof hat); else snprintf(hat, sizeof hat, "%s", w->verb == SNUG_V_TUNE ? snug_t_tune(clampi(w->what, 0, TUNES - 1)) : w->to < 0 ? "" : w->to == me ? "me" : w->to == you ? "you" : snug_t_name(w->to));
    fill(b, sizeof b, snug_t_verb(w->verb, lots), what, hat); snprintf(out, (size_t)size, "%s %s", who, b);
    if (w->verb == SNUG_V_OUT && w->to >= 0) { int n = (int)strlen(out); snprintf(out + n, (size_t)(size - n), " with %s", w->to == me ? "me" : w->to == you ? "you" : snug_t_name(w->to)); }
}

/* ---- 3: news ------------------------------------------------------------------------------------------------------------------------------------------- */
static int worth(const SnugNews *w) { return snug_m_worth((int)w->id, w->who == 5 || w->to == 5, w->verb, w->n); }
static int knows(int m, unsigned id) { for (int f = 0; f < SNUG_NEWS; f++) if (id && M->news[m][f].id == id) return f; return -1; }
static void learn(int m, SnugNews w) {
    int at = knows(m, w.id); if (at >= 0) { SnugNews *o = &M->news[m][at]; if (w.n > o->n) { int told = o->told; *o = w; o->told = told; } return; }
    at = 0; for (int f = 1; f < SNUG_NEWS; f++) if (worth(&M->news[m][f]) < worth(&M->news[m][at])) at = f;      /* he forgets what is worth least */
    w.told = 0; M->news[m][at] = w;
}
/* somebody did something: he knows it, and so does whoever was near enough to see. Three fish in a day are one story, not three */
static void did(int who, int to, int verb, int what, int n) {
    SnugNews w = { 0, who, to, verb, what, n, who, 0, 0, C->day }; float x = who == 5 ? (YOU ? YOU->x : 1e6f) : C->folk[who].x, z = who == 5 ? (YOU ? YOU->z : 1e6f) : C->folk[who].z;
    for (int f = 0; f < SNUG_NEWS; f++) { const SnugNews *o = &M->news[who][f]; if (o->id && o->day == C->day && o->who == who && o->to == to && o->verb == verb && o->what == what) { w.id = o->id; w.n = clampi(o->n + n, 0, 99); } }
    if (!w.id) w.id = M->seq++;
    learn(who, w); for (int j = 0; j < 5; j++) if (j != who && (j == to || (C->folk_there && len(C->folk[j].x - x, C->folk[j].z - z) < 46.0f))) learn(j, w);
    if (who != 5 && to == 5) learn(5, w);
}
/* what a could tell b that b has not heard; -1 nothing. What you did comes back to you only when it has grown on the way */
static int news_for(int a, int b) {
    int at = -1, best = 0;
    for (int own_ = 0; own_ < 2 && at < 0; own_++) for (int f = 0; f < SNUG_NEWS; f++) {
        const SnugNews *w = &M->news[a][f]; if (!w->id || worth(w) <= best || (w->who == a) != own_) continue; int k = knows(b, w->id);
        if (w->who == b ? !(b == 5 && k >= 0 && !w->told && w->n > M->news[b][k].n) : (k >= 0 || w->to == b)) continue;
        at = f; best = worth(w);
    }
    return at;
}
static SnugNews tell(int a, int f, int b) {      /* as he tells it */
    SnugNews w = M->news[a][f]; if (a != 5) w.n = snug_m_tell(a, w.verb, w.n); w.from = a; w.hops++; w.told = 0; if (w.who != b) learn(b, w); if (b == 5) M->news[a][f].told = 1; return w;
}

/* ---- what you overhear ----------------------------------------------------------------------------------------------------------------------------------- */
static int near_ear(int i, int must) { return YOU && !C->asleep_ms && to_you(i) < 34.0f && (must || NOW >= M->heard_next); }
static void hear(const char *t) {      /* and not the same thing over and over */
    static unsigned said[8]; static int at; unsigned h = 5381u; for (const char *p = strchr(t, '"') ? strchr(t, '"') : t; *p; p++) h = h * 33u + (unsigned char)*p; for (int k = 0; k < 8; k++) if (said[k] == h) return; said[at++ & 7] = h;
    snprintf(M->heard, sizeof M->heard, "%s", t); M->heard_ms = NOW ? NOW : 1u; M->heard_until = NOW + 2600u + 52u * (unsigned)strlen(M->heard); M->heard_next = NOW + 2500u; }
static void overhear(int i, int j, const char *t, const char *star, const char *hat) {      /* j: 0..4 to whom, 5 to you, -1 to himself */
    char b[200], c[256]; if (!near_ear(i, j == 5)) return; fill(b, sizeof b, t, star, hat);
    if (j >= 0 && j < 5) snprintf(c, sizeof c, "%s to %s: \"%s\"", snug_t_name(i), snug_t_name(j), b); else snprintf(c, sizeof c, "%s: \"%s\"", snug_t_name(i), b); hear(c);
}
static void hum(int i) { float d = to_you(i); if (M->of[i].tune && d < 60.0f && !C->asleep_ms) { M->hum = M->of[i].tune; M->hum_vol = 1.0f - d / 60.0f; } }

/* ---- 1: what next ------------------------------------------------------------------------------------------------------------------------------------------- */
static void set_off(int i, int act, int which, float x, float z) {
    SnugMind *f = &M->of[i]; if (f->act != SNUG_ACT_MET) { f->was[1] = f->was[0]; f->was[0] = f->act; }
    f->act = act; f->phase = SNUG_WAY; f->which = which; f->trips = 0; f->since = M->ms; f->with = 0; f->best = 1e9f; f->gx = x; f->gz = z;
    f->ready = M->ms + (unsigned)(snug_m_trait(i, 5) * (40 + rnd(120)) / 100);      /* nobody sets off the moment he thinks of it */
}
static int lying(int i, int from, int to, float reach) {      /* the nearest thing of these kinds that lies about */
    int at = -1; if (C->here != C->home.id || M->taken >= 12) return -1;
    for (int k = 0; k < C->lies; k++) if (!C->lie[k].gone && C->lie[k].kind >= from && C->lie[k].kind <= to) { float d = len(C->lie[k].x - C->folk[i].x, C->lie[k].z - C->folk[i].z); if (d < reach) { reach = d; at = k; } } return at;
}
static int dry_bed(void) { for (int k = 0; k < SNUG_BEDS; k++) if (C->bed[k].crop && !C->bed[k].wet && C->bed[k].nights < snug_crop_nights(C->bed[k].crop - 1)) return k; return -1; }
static int spare(int i) { int at = -1; for (int k = 0; k < SNUG_KINDS; k++) if (M->of[i].has[k] && !uses(i, k) && (at < 0 || M->of[i].has[k] > M->of[i].has[at])) at = k; return at; }
static int gift_for(int i, int j) { int at = -1; for (int k = 0; k < SNUG_KINDS; k++) if (M->of[i].has[k] && !uses(i, k) && (uses(j, k) || (M->of[j].craze == snug_m_good(k) && M->of[j].mad >= 45))) at = k; return at; }
/* the n-th place he likes to be by day; in the evening they sit round the fire */
static void place(int i, int n, float *x, float *z) {
    const BigoIsle *q = &C->home; float a = (float)(n % 9 - 4);
    switch (i) {
    case 0: *x = q->jx0 + 30.0f + 3.0f * (float)(n & 1); *z = q->jz - 2.4f * (float)q->jway; break;
    case 1: uv(1.5f + 1.9f * a, -25.0f, x, z); break;
    case 2: *x = q->jx1 + 7.0f + 0.5f * a; *z = q->jz + (21.0f + 3.5f * a) * (float)q->jway; break;
    case 3: uv(2.0f + 1.2f * a, 34.6f, x, z); break;
    default: uv(21.0f + 0.7f * a, -11.0f + 0.5f * a, x, z); break;
    }
}
static void seat(int i, float *x, float *z) { float e = 0.9f + 1.02f * (float)i; uv(13.5f * cosf(e), 13.5f * sinf(e), x, z); }
static void soup_at(int i, float *x, float *z) { uv(-8.0f + 3.6f * (float)i, 28.6f, x, z); }
static void do_work(int i) { float x, z; int t = i == 2 ? lying(2, 1, 4, 170.0f) : -1; if (t >= 0) { set_off(i, SNUG_ACT_WORK, 1 + t, C->lie[t].x, C->lie[t].z); return; } place(i, rnd(40), &x, &z); set_off(i, SNUG_ACT_WORK, 0, x, z); }
static void decide(int i) {
    static const float REST[5][2] = { { 0, 0 }, { -17, -24 }, { -31, 7 }, { 8, 21 }, { 31, 6 } }, SIGHT[5][2] = { { 30, 27 }, { -30, -7 }, { -34, 34 }, { 9, -15 }, { 18, -13 } };
    SnugMind *f = &M->of[i]; const int bed = i == 1 ? dry_bed() : -1, dan = MIN < 1080 ? lying(i, 0, 0, 80.0f) : -1, sp = spare(i); const float you = to_you(i); const int here = you < 130.0f && YOU && !YOU->in_vehicle && !C->asleep_ms; int pal = -1, draws = -9999, best = 0, top = -99999; float x, z;
    /* whom he would look up: whom he likes, who is near, for whom he has something, whom he has something to tell */
    for (int j = 0; j < 5; j++) if (j != i && M->of[j].act != SNUG_ACT_ALONG && f->differs != 1 + j) { int s = 3 * f->likes[j] - (int)apart(i, j) + (gift_for(i, j) >= 0 ? 260 : 0) + (news_for(i, j) >= 0 ? 90 : 0) + rnd(120); if (s > draws) { draws = s; pal = j; } }
    for (int k = 0; k <= SNUG_ACT_TOAST; k++) {
        if (k >= SNUG_ACT_ALONG && k <= SNUG_ACT_MET) continue;
        if ((k == SNUG_ACT_VISIT && pal < 0) || (k == SNUG_ACT_YOU && !here) || (k == SNUG_ACT_KICK && dan < 0) || (k == SNUG_ACT_WATER && bed < 0) || (k == SNUG_ACT_GIFT && !(here && sp >= 0 && f->bond >= 250 && f->brought != C->day))) continue;
        int s = snug_m_score(k, i, f->need[0], f->need[1], f->need[2], f->need[3], f->need[4], f->bond, M->soup, k == SNUG_ACT_VISIT ? draws : k == SNUG_ACT_YOU ? (int)you : 0);
        s += rnd(300) - 150 - (f->was[0] == k ? 170 : 0) - (f->was[1] == k ? 80 : 0); if (s > top) { top = s; best = k; }      /* and he is not a machine */
    }
    switch (best) {
    case SNUG_ACT_WORK: do_work(i); return;
    case SNUG_ACT_SOUP: soup_at(i, &x, &z); break;
    case SNUG_ACT_VISIT: set_off(i, best, pal, C->folk[pal].x, C->folk[pal].z); return;
    case SNUG_ACT_REST: if (i == 0) place(0, rnd(40), &x, &z); else uv(REST[i][0], REST[i][1], &x, &z); break;
    case SNUG_ACT_SIGHT: { int k = rnd(5); uv(SIGHT[k][0], SIGHT[k][1], &x, &z); break; }
    case SNUG_ACT_YOU: x = YOU->x; z = YOU->z; break;
    case SNUG_ACT_KICK: set_off(i, best, dan, C->lie[dan].x, C->lie[dan].z); return;
    case SNUG_ACT_WATER: { float y; bigo_cozy_bed(&C->home, bed, &x, &y, &z); set_off(i, best, bed, x, z); return; }
    case SNUG_ACT_GIFT: set_off(i, best, sp, YOU->x, YOU->z); return;
    case SNUG_ACT_TOAST: { float a = 1.25f * (float)i + 0.5f; uv(7.4f * cosf(a), 7.4f * sinf(a), &x, &z); break; }
    default: x = C->folk[i].x + (float)rnd(90) * 0.1f - 4.5f; z = C->folk[i].z + (float)rnd(90) * 0.1f - 4.5f; break;
    }
    set_off(i, best, 0, x, z);
}
static void next(int i) {
    float x, z;
    if (M->along == 1 + i) { set_off(i, SNUG_ACT_ALONG, 0, YOU ? YOU->x : 0, YOU ? YOU->z : 0); return; }
    if (evening()) { seat(i, &x, &z); set_off(i, SNUG_ACT_FIRE, 0, x, z); return; }
    if (chance(snug_m_trait(i, 7)) && M->ms > 20000u) { set_off(i, SNUG_ACT_STANDS, 1, C->folk[i].x, C->folk[i].z); M->of[i].away = M->ms + 6000u + (unsigned)rnd(14000); if (i == 0 && !rnd(3)) { over(0, SNUG_O_Z, 9000); did(0, -1, SNUG_V_ASLEEP, 0, 1); } return; }      /* standing there, miles away. Everybody has done it */
    decide(i);
}

/* ---- 2: and when he has got there --------------------------------------------------------------------------------------------------------------------------- */
static void found(int i, int g) { over(i, SNUG_O_GOOD + g, 2300); overhear(i, -1, snug_t_found(i), good(g), ""); }
static void works(int i, int t) {      /* what comes of his work. t: what lay there, 1 + (Pebble's) */
    SnugMind *f = &M->of[i]; const int makes = snug_m_makes(i, rnd(20));
    if (i == 0) { if (chance(72)) { int k = MIN > 1200 && chance(20) ? 9 : makes; own(0, k, 1); did(0, -1, SNUG_V_CAUGHT, snug_m_good(k), 1); found(0, snug_m_good(k)); } else gest(0, SNUG_G_NO, 700); }
    else if (i == 1) { int sow = f->has[1] > 0; if (sow || chance(60)) { if (sow) own(1, 1, -1); own(1, makes, 1); did(1, -1, SNUG_V_PICKED, snug_m_good(makes), 1); over(1, SNUG_O_GOOD + snug_m_good(makes), 1800); } }
    else if (i == 2) { if (t < 1 || t > C->lies || C->lie[t - 1].gone) return; SnugThing *q = &C->lie[t - 1]; bigo_cozy_spend(C, q->id); q->gone = 1; M->taken++; own(2, snug_m_kind(q->good), 1); did(2, -1, SNUG_V_FOUND, q->good, 1); found(2, q->good); gest(2, SNUG_G_JUMP, 520); if (chance(25)) mad(2, q->good, 22); }
    else if (i == 3) {
        int k = -1; for (int j = 0; j < SNUG_KINDS; j++) if (f->has[j] && uses(3, j)) k = j;
        if (k < 0) { static const int WISH[3] = { 21, 29, 27 }; int g = WISH[rnd(3)]; over(3, SNUG_O_GOOD + g, 2300); overhear(3, -1, snug_t_lacks(3), good(g), ""); gest(3, SNUG_G_NO, 800); if (f->need[1] < 700) f->need[1] = 700; return; }      /* nothing in the house: she goes and asks */
        own(3, k, -1); M->soup = clampi(M->soup + snug_m_bowls(k), 0, 9); M->soup_of = snug_m_good(k); did(3, -1, SNUG_V_SOUP, snug_m_good(k), 1); over(3, SNUG_O_GOOD + snug_m_good(k), 2500);
    } else {
        if (!f->has[2] && !f->has[4]) { over(4, SNUG_O_GOOD + 2, 2300); overhear(4, -1, snug_t_lacks(4), good(rnd(2) ? 2 : 3), ""); gest(4, SNUG_G_LOOKS, 1500); if (f->need[1] < 650) f->need[1] = 650; return; }
        own(4, f->has[2] ? 2 : 4, -1); if (chance(70)) { own(4, makes, 1); did(4, -1, SNUG_V_BUILT, 32, 1); found(4, 32); gest(4, SNUG_G_SPINS, 900); } else { over(4, SNUG_O_WHAT, 1500); gest(4, SNUG_G_NO, 700); }
    }
}
static void arrive(int i) {
    SnugMind *f = &M->of[i]; const int ms = f->act == SNUG_ACT_WORK && i == 2 ? 700 : snug_m_long(f->act, rnd(1000)); f->phase = SNUG_AT; f->until = M->ms + (unsigned)ms;
    switch (f->act) {
    case SNUG_ACT_STANDS: if (!rnd(3)) gest(i, SNUG_G_LOOKS, 1800); break;
    case SNUG_ACT_WORK: gest(i, SNUG_G_BUSY, i ? ms : 0); break;
    case SNUG_ACT_SOUP: gest(i, SNUG_G_NOD, ms); break;
    case SNUG_ACT_REST: gest(i, SNUG_G_NAPS, ms); over(i, SNUG_O_Z, ms); break;
    case SNUG_ACT_SIGHT: gest(i, rnd(2) ? SNUG_G_LOOKS : SNUG_G_LEANS, ms); break;
    case SNUG_ACT_YOU: gest(i, SNUG_G_WAVE, 900); over(i, SNUG_O_DOTS, 2000); overhear(i, 5, snug_t_looks(i), "", ""); break;
    case SNUG_ACT_WATER: gest(i, SNUG_G_BUSY, 900); break;
    case SNUG_ACT_TOAST: over(i, SNUG_O_GOOD + 1, ms); break;
    case SNUG_ACT_HUG: gest(i, SNUG_G_LEANS, 2300); over(i, SNUG_O_HEART, 2300); break;
    default: break;
    }
}
static void puff(float x, float y, float z, float up) { bigo_run_fx(R, BIGO_FX_PICKUP, x, y + 1.0f, z, x, y + up, z, 1.6f, NOW, 600u); }
static void finish(int i) {
    SnugMind *f = &M->of[i]; const int a = f->act, t = f->which; char b[256];
    switch (a) {
    case SNUG_ACT_WORK: f->need[2] = 0; works(i, t); break;
    case SNUG_ACT_SOUP: if (M->soup > 0) { M->soup--; f->need[0] = 0; like(i, 3, 1); over(i, SNUG_O_HEART, 1500); } else need(i, 0, -300); break;
    case SNUG_ACT_REST: f->need[3] = 0; break;
    case SNUG_ACT_SIGHT: need(i, 4, -700); if (!rnd(3)) gest(i, SNUG_G_JUMP, 520); break;
    case SNUG_ACT_YOU: need(i, 1, -350); need(i, 4, -350); break;
    case SNUG_ACT_KICK: if (t < C->lies && !C->lie[t].gone && C->lie[t].kind == 0) { SnugThing *q = &C->lie[t]; bigo_cozy_spend(C, q->id); q->gone = 1; M->taken++; own(i, 1, 1); need(i, 4, -450); did(i, -1, SNUG_V_KICKED, 1, 1); gest(i, SNUG_G_JUMP, 520); puff(q->x, q->y, q->z, 9.0f); } break;
    case SNUG_ACT_WATER: if (t < SNUG_BEDS && C->bed[t].crop && !C->bed[t].wet) { float x, y, z; C->bed[t].wet = 1; C->keep = 1; need(i, 2, -350); did(i, -1, SNUG_V_WATERED, 0, 1); bigo_cozy_bed(&C->home, t, &x, &y, &z); puff(x, y, z, 4.0f); } break;
    case SNUG_ACT_GIFT:
        if (to_you(i) < 12.0f && t < SNUG_KINDS && f->has[t]) {      /* for you, and not because you asked */
            int g = snug_m_good(t); own(i, t, -1); bigo_cozy_come_by(C, g, 1, 0, NOW); f->brought = C->day; need(i, 1, -400); did(i, 5, SNUG_V_GAVE, g, 1); fill(b, sizeof b, snug_t_gift(i), good(g), ""); bigo_cozy_says(C, i, b, NOW); C->heard = 2; C->keep = 1; over(i, SNUG_O_HEART, 2500);
        }
        break;
    case SNUG_ACT_TOAST: need(i, 0, -650); break;
    case SNUG_ACT_HUG: did(i, -1, SNUG_V_HUGGED, 0, 1); break;
    default: break;
    }
    if (f->act == a) next(i);
}

/* ---- 3 to 6: two of them meet ------------------------------------------------------------------------------------------------------------------------------------ */
static int can_talk(int i) { const SnugMind *f = &M->of[i]; return f->phase != SNUG_TALKS && f->act != SNUG_ACT_MET && !AWAY(i) && SHOWS(i) != SNUG_G_NAPS && M->pick_of != 1 + i; }
static void meet(int i, int j) {
    SnugMind *a = &M->of[i], *b = &M->of[j]; a->phase = SNUG_TALKS; a->with = 1 + j; a->turns = 0; a->until = M->ms + 700u; a->gest_till = 0;
    if (b->act != SNUG_ACT_ALONG && b->act != SNUG_ACT_FIRE) set_off(j, SNUG_ACT_MET, i, C->folk[j].x, C->folk[j].z); b->phase = SNUG_TALKS; b->with = 1 + i; b->turns = -1; b->until = M->ms + 20000u; b->gest_till = 0;
}
static void parting(int i, int j) {
    for (int e = 0; e < 2; e++) { int k = e ? j : i; SnugMind *f = &M->of[k]; f->phase = f->act == SNUG_ACT_FIRE ? SNUG_AT : SNUG_WAY; f->with = 0; f->soon = M->ms + 9000u + (unsigned)rnd(9000); need(k, 1, k ? -600 : -800); if (f->act != SNUG_ACT_FIRE && f->act != SNUG_ACT_ALONG) next(k); }
    like(i, j, 2);
}
static void speaks(int a, int b, int how, int o, const char *t, const char *star, const char *hat) { over(a, o, 2300); gest(a, how, 900); overhear(a, b, t, star, hat); }
static int turn(int a, int b, int n) {      /* a says something to b: whatever there is. 0: that was the end of it */
    SnugMind *p = &M->of[a], *q = &M->of[b]; const int f = news_for(a, b), g = gift_for(a, b); char c[256], w[200];
    if (p->differs == 1 + b) { p->differs = q->differs = 0; like(a, b, 16); speaks(a, b, SNUG_G_WAVE, SNUG_O_HEART, snug_t_sorry(a), "", ""); did(a, b, SNUG_V_MADE_UP, 0, 1); return 1; }
    if (g >= 0 && chance(70)) {
        const int it = snug_m_good(g); own(a, g, -1); own(b, g, 1); like(a, b, 5); if (q->craze == it) mad(b, it, 8); did(a, b, SNUG_V_GAVE, it, 1); over(a, SNUG_O_GOOD + it, 2300); gest(a, SNUG_G_NOD, 900);
        if (near_ear(a, 0)) { snprintf(c, sizeof c, "%s gives %s %s. %s", snug_t_name(a), snug_t_name(b), good(it), snug_t_gets(b)); hear(c); } return 1;
    }
    if (f >= 0 && chance(80)) { SnugNews o = M->news[a][f]; int from = o.from; SnugNews s = tell(a, f, b); news_says(&s, a, b, w, sizeof w); over(a, SNUG_O_DOTS, 2300); gest(a, SNUG_G_NOD, 900); if (near_ear(a, 0)) { if (from != o.who && from != a) snprintf(c, sizeof c, "%s says %s%s", from == 5 ? "The big fellow" : snug_t_name(from), w, a == 4 ? "! Probably!" : a == 2 ? "!" : "."); else { snprintf(c, sizeof c, "%s%s", w, a == 4 ? "! Probably!" : a == 2 ? "!" : "."); if (c[0] >= 'a' && c[0] <= 'z') c[0] = (char)(c[0] - 32); } overhear(a, b, c, "", ""); } return 1; }
    if (p->craze != q->craze && p->mad > 58 && q->mad > 58 && chance(snug_m_differ())) {      /* two who are both mad about something, and not the same thing */
        p->differs = 1 + b; q->differs = 1 + a; like(a, b, -9); did(a, b, SNUG_V_DIFFERED, p->craze, 1); over(a, SNUG_O_WHAT, 2300); over(b, SNUG_O_WHAT, 2300); gest(a, SNUG_G_NO, 900); gest(b, SNUG_G_NO, 900);
        if (near_ear(a, 0)) { snprintf(c, sizeof c, "%s: \"%s.\" %s: \"%s.\" %s: \"%s.\" They leave it there.", snug_t_name(a), good(p->craze), snug_t_name(b), good(q->craze), snug_t_name(a), good(p->craze)); hear(c); } return 0;
    }
    if (p->craze != q->craze && q->craze_was != p->craze && p->mad > q->mad + 8 && rnd(1000) < snug_m_craze_catch() * q->likes[a] / 50) { mad(b, p->craze, p->mad - 10 > q->mad ? p->mad - 10 : q->mad + 1); speaks(b, a, SNUG_G_NOD, SNUG_O_GOOD + p->craze, snug_t_catches(b), good(p->craze), ""); return 1; }
    if (p->tune && q->tune_was != p->tune && p->tune_on > q->tune_on && chance(snug_m_tune_catch())) {
        const int same = p->tune == q->tune; q->tune = p->tune; q->tune_on = same ? p->tune_on : clampi(p->tune_on - 8, 30, 100); over(b, SNUG_O_NOTE, 2300); gest(b, SNUG_G_DANCES, 900);
        if (near_ear(b, 0)) { if (same) snprintf(c, sizeof c, "%s and %s find they are humming the same tune.", snug_t_name(b), snug_t_name(a)); else snprintf(c, sizeof c, "%s has caught %s off %s.", snug_t_name(b), snug_t_tune(p->tune - 1), snug_t_name(a)); hear(c); } return 1;
    }
    if (p->craze == q->craze) { mad(a, p->craze, 1); mad(b, q->craze, 1); }
    if (n > 0 && chance(60)) { int k = (b + 1 + rnd(4)) % 5; if (k != a) { like1(b, k, p->likes[k] < 45 ? 1 : 3); speaks(a, b, SNUG_G_NOD, SNUG_O_DOTS, snug_t_on(a, k), "", ""); return 1; } }      /* what he thinks of somebody else: it does that somebody good */
    if (n > 2) speaks(a, b, SNUG_G_WAVE, SNUG_O_DOTS, snug_t_bye(a), "", ""); else speaks(a, b, SNUG_G_NOD, SNUG_O_DOTS, snug_t_hello(a, rnd(4)), "", ""); return 1;
}
static void talk_on(int i) {      /* he came over; a turn every couple of seconds */
    SnugMind *f = &M->of[i]; const int j = f->with - 1;
    if (j < 0 || M->of[j].with != 1 + i || apart(i, j) > 22.0f) { f->with = 0; f->phase = SNUG_WAY; if (f->act != SNUG_ACT_ALONG) next(i); return; }
    if (f->turns >= 4) { parting(i, j); return; }
    if (M->ms >= f->until) { int on = f->turns & 1 ? turn(j, i, f->turns) : turn(i, j, f->turns); f->turns = on ? f->turns + 1 : 4; f->until = M->ms + 2100u + (unsigned)rnd(1100); M->of[j].until = M->ms + 20000u; }
}

/* ---- walking ------------------------------------------------------------------------------------------------------------------------------------------------------- */
static int in_rect(float u, float v, float cu, float cv, float w, float d) { return fabsf(u - cu) < 0.5f * w && fabsf(v - cv) < 0.5f * d; }
static int in_round(float u, float v, float cu, float cv, float r) { return (u - cu) * (u - cu) + (v - cv) * (v - cv) < r * r; }
static int on_jetty(float x, float z) { const BigoIsle *q = &C->home; return x > q->jx0 && x < q->jx1 + 2.0f && fabsf(z - q->jz) < 0.5f * q->jwide + 0.5f; }
static float fu[3], fv[3];      /* the haven's own frame */
static void frame(void) { float x, z; uv(0, 0, &fu[2], &fv[2]); uv(1, 0, &x, &z); fu[0] = x - fu[2]; fu[1] = z - fv[2]; uv(0, 1, &x, &z); fv[0] = x - fu[2]; fv[1] = z - fv[2]; }
static void to_uv(float x, float z, float *u, float *v) { x -= fu[2]; z -= fv[2]; *u = x * fu[0] + z * fu[1]; *v = x * fv[0] + z * fv[1]; }
/* what is in the way. Round things, not through them, and not into the sea */
static int blocked(int i, float x, float z) {
    float u, v; to_uv(x, z, &u, &v); if (bigo_cozy_floor(CITY, &C->home, x, z) < 0.2f && bigo_cozy_floor(CITY, &C->home, C->folk[i].x, C->folk[i].z) >= 0.2f) return 1;
    if (fabsf(u) < 62.0f && fabsf(v) < 62.0f) {
        if (in_rect(u, v, -43, 18, 16, 19) || in_rect(u, v, 43, 17, 16, 18) || in_rect(u, v, -24, -41, 18, 15) || in_rect(u, v, 27, -40, 19, 15)) return 1;      /* the huts */
        if (in_rect(u, v, -18.7f, 39, 2.6f, 19) || in_rect(u, v, 18.7f, 39, 2.6f, 19) || in_rect(u, v, 0, 46.7f, 39, 2.6f) || in_rect(u, v, 2, 40.6f, 25, 4.0f) || in_round(u, v, 6.4f, 25.7f, 1.7f) || in_round(u, v, -6.4f, 25.7f, 1.7f) || in_round(u, v, 18.4f, 25.7f, 1.7f) || in_round(u, v, -18.4f, 25.7f, 1.7f) || in_round(u, v, 12, 31, 2.6f)) return 1;      /* the hall: its walls, posts, counter and pot */
        if (in_round(u, v, 0, 0, 5.0f) || in_round(u, v, 18, -18, 2.2f) || in_round(u, v, 27, -15, 4.4f) || in_round(u, v, -14, -15, 3.0f) || (M->fad && in_round(u, v, 9, -10, 2.2f))) return 1;      /* the fire, the mast, the bench, the pile, the stump */
        if ((C->built >= 4 && in_round(u, v, 38, 40, 6.0f)) || (C->built >= 5 && in_round(u, v, -41, -14, 8.6f))) return 1;      /* the mill, the pond */
        return 0;
    }
    if (C->here == C->home.id) { for (int k = 0; k < C->trees; k++) if (len(C->tree[k].x - x, C->tree[k].z - z) < 1.7f) return 1; for (int k = 0; k < C->stones; k++) if (len(C->stone[k].x - x, C->stone[k].z - z) < C->stone[k].size + 0.9f) return 1; }
    return 0;
}
static float ground(int i, float x, float z) { float y = bigo_cozy_floor(CITY, &C->home, x, z); if (M->along == 1 + i && YOU && YOU->on_ground && to_you(i) < 13.0f && YOU->y > y && YOU->y < y + 9.0f) y = YOU->y; return y; }
static void shove(int i, float dx, float dz, float d) { float x = C->folk[i].x + 0.06f * dx / d, z = C->folk[i].z + 0.06f * dz / d; if (!blocked(i, x, z)) { C->folk[i].x = x; C->folk[i].z = z; } }
static float facing(float dx, float dz) { return atan2f(-dx, -dz) * DEG; }
static void walk(int i) {      /* 16 ms of it */
    SnugMind *f = &M->of[i]; const BigoIsle *q = &C->home; float x = C->folk[i].x, z = C->folk[i].z, step = 0, want = C->folk[i].yaw, cx, cz; const float you = to_you(i); const int comes = M->along == 1 + i, talks = M->pick_of == 1 + i || (C->speaker == 1 + i && NOW < C->words_until && you < 14.0f), looks = M->ms < f->look_till; uv(0, 0, &cx, &cz);
    float tx = f->gx, tz = f->gz; const float land = q->jx1 + 4.0f;      /* the jetty has one end on land: whoever is on it, or wants to be, goes by that */
    if (!comes && on_jetty(x, z) != on_jetty(tx, tz) && len(land - x, q->jz - z) > 2.4f) { tx = land; tz = q->jz; }
    float dx = tx - x, dz = tz - z, d = len(dx, dz); const float near_ = comes ? 5.0f : f->act == SNUG_ACT_VISIT ? 4.4f : 0.6f;
    float pace = 0.0016f * (float)snug_m_trait(i, 8) * (comes ? clampf(0.13f * d, 1.0f, i == 0 ? 11.0f : 6.0f) : d > 70.0f ? 2.1f : d > 30.0f ? 1.5f : 1.0f);      /* he trots when it is far, and keeps up with you */
    const int rests = talks || M->ms < f->ready || M->ms < f->still || AWAY(i) || SHOWS(i) == SNUG_G_SPINS, waits = you < 4.6f && !comes && M->ms - f->since < 9000u;
    if (f->phase == SNUG_WAY && d > near_ && !rests && !waits) {
        static const int GO[7] = { 0, 1, 2, 3, 4, -1, -2 }, LOOK[7] = { 0, 1, -1, 2, -2, 3, -3 }; dx /= d; dz /= d; float sx = 0, sz = 0; int found_ = 0; const float side = f->side & 1 ? -1.0f : 1.0f;
        for (int k = 0; k < 7 && !found_; k++) {      /* a little to one side, more, back the way he came; and once he has begun to go round he goes on round */
            const int turn_ = M->ms < f->round ? GO[k] : LOOK[k]; const float a = 0.6981f * (float)turn_ * side, ca = cosf(a), sa = sinf(a), ax = dx * ca - dz * sa, az = dx * sa + dz * ca;
            if (blocked(i, x + 2.4f * ax, z + 2.4f * az)) continue; found_ = 1; sx = ax; sz = az; if (turn_) { f->round = M->ms + 1600u; if (turn_ < 0) f->side++; }
        }
        if (!found_ && (!blocked(i, x + 0.4f * dx, z + 0.4f * dz) || blocked(i, x, z))) { sx = dx; sz = dz; }      /* (whoever stands in something may walk out of it) */
        if (pace > d) pace = d; x += pace * sx; z += pace * sz; step = pace * len(sx, sz); if (step > 0) { want = facing(sx, sz); if (looks) want += clampf(turn_to(want, facing(YOU->x - x, YOU->z - z)), -38.0f, 38.0f); }
    } else if (talks) want = facing(YOU->x - x, YOU->z - z);
    else if (f->phase == SNUG_TALKS && f->with) want = facing(C->folk[f->with - 1].x - x, C->folk[f->with - 1].z - z);
    else if (AWAY(i)) want = C->folk[i].yaw;
    else if (looks || f->act == SNUG_ACT_YOU || f->act == SNUG_ACT_GIFT) want = YOU ? facing(YOU->x - x, YOU->z - z) : want;
    else if (SHOWS(i) == SNUG_G_LOOKS) want += 9.0f * sinf(2.6f * 0.001f * (float)(M->ms % 3600000u)); else if (SHOWS(i) == SNUG_G_SPINS) want += 60.0f;
    else if (f->act == SNUG_ACT_FIRE && f->phase == SNUG_AT) want = facing(cx - x, cz - z);
    else if (i == 0 && f->act == SNUG_ACT_WORK && f->phase == SNUG_AT) want = q->jway > 0 ? 0.0f : 180.0f;      /* he fishes */
    /* he turns like somebody with a neck: slowly at first, then quickly, a little too far, and back */
    { const float most = i == 0 ? 3.4f : 7.5f; f->w = clampf(0.80f * f->w + 0.052f * turn_to(C->folk[i].yaw, want), -most, most); C->folk[i].yaw = fmodf(C->folk[i].yaw + f->w + 720.0f, 360.0f); }
    C->folk[i].x = x; C->folk[i].z = z; C->folk[i].v += (step - C->folk[i].v) * 0.25f; C->folk[i].step += step;
    { const float y = ground(i, x, z), up = comes ? 1.6f : 0.4f; C->folk[i].y += clampf(y - C->folk[i].y, -up, up); }
    for (int j = 0; j < 5; j++) if (j != i) { float e = apart(i, j); if (e < 2.8f && e > 0.05f) shove(i, x - C->folk[j].x, z - C->folk[j].z, e); }      /* not through each other */
    if (YOU && !YOU->in_vehicle && you < 5.2f && fabsf(YOU->y - C->folk[i].y) < 6.0f) {      /* nor nose to nose with you: he gives you room, to one side if there is a wall behind him */
        const float a = you > 0.05f ? atan2f(C->folk[i].x - YOU->x, C->folk[i].z - YOU->z) : (float)i; static const float TRY[5] = { 0, 0.9f, -0.9f, 1.7f, -1.7f };
        for (int k = 0; k < 5; k++) { const float b = a + TRY[k], nx = C->folk[i].x + 0.09f * sinf(b), nz = C->folk[i].z + 0.09f * cosf(b); if (!blocked(i, nx + 0.5f * sinf(b), nz + 0.5f * cosf(b)) || blocked(i, C->folk[i].x, C->folk[i].z)) { C->folk[i].x = nx; C->folk[i].z = nz; C->folk[i].step += 0.05f; break; } }
    }
    if (comes && YOU) {      /* into the boat with you and out of it with you; and if he has lost you he turns up a little later, out of breath */
        const float a = YOU->yaw / DEG, bx = sinf(a), bz = cosf(a);
        if (YOU->in_vehicle) { if (you < 40.0f || M->rides) { M->rides = 1; C->folk[i].x = YOU->x + 3.4f * bx; C->folk[i].z = YOU->z + 3.4f * bz; C->folk[i].y = YOU->y; C->folk[i].yaw = YOU->yaw; C->folk[i].v = 0; } }
        else if (YOU->swims != SHANKPIT_SWIMS && YOU->on_ground && (M->rides || you > 85.0f)) { M->rides = 0; C->folk[i].x = YOU->x + 3.6f * bx; C->folk[i].z = YOU->z + 3.6f * bz; C->folk[i].y = YOU->y; }
    }
}

/* ---- all the time ------------------------------------------------------------------------------------------------------------------------------------------------------ */
static void mind(int i) {
    SnugMind *f = &M->of[i]; const unsigned t = M->ms + 208u * (unsigned)i; const float d = len(f->gx - C->folk[i].x, f->gz - C->folk[i].z), you = to_you(i);
    #define EVERY(MS) (t % (MS) == 0)
    if (EVERY(1024)) for (int k = 0; k < 5; k++) if (k != 1 || f->phase != SNUG_TALKS) need(i, k, (snug_m_grow(i, k) + rnd(100)) / 100);
    if (f->phase == SNUG_TALKS) { if (f->turns >= 0) talk_on(i); else if (f->with < 1 || M->of[f->with - 1].with != 1 + i || M->of[f->with - 1].phase != SNUG_TALKS) { f->with = 0; f->phase = f->act == SNUG_ACT_FIRE ? SNUG_AT : SNUG_WAY; if (f->act == SNUG_ACT_MET) next(i); } }
    else if (f->act == SNUG_ACT_MET) next(i);
    else if (AWAY(i)) { if (f->away - M->ms <= 16u) { gest(i, SNUG_G_LOOKS, 1200); over(i, SNUG_O_WOW, 1500); overhear(i, -1, snug_t_ear(i), "", ""); } }
    else if (f->phase == SNUG_WAY) {
        if (f->act == SNUG_ACT_VISIT) { const int j = f->which; f->gx = C->folk[j].x; f->gz = C->folk[j].z; if (d < 5.6f) { if (can_talk(j) && M->ms >= M->of[j].soon) meet(i, j); else if (M->ms - f->since > 60000u) next(i); } }
        if (f->act == SNUG_ACT_YOU || f->act == SNUG_ACT_GIFT) { if (!YOU || YOU->in_vehicle || you > 170.0f || C->here != C->home.id) next(i); else { f->gx = YOU->x; f->gz = YOU->z; } }
        if (f->act == SNUG_ACT_ALONG && YOU) { const float a = YOU->yaw / DEG; f->gx = YOU->x + 6.0f * sinf(a); f->gz = YOU->z + 6.0f * cosf(a); if (M->along != 1 + i) next(i); }
        if (f->phase == SNUG_WAY && f->act != SNUG_ACT_VISIT && f->act != SNUG_ACT_ALONG && !((f->act == SNUG_ACT_YOU || f->act == SNUG_ACT_GIFT) && M->pick_of && M->pick_of != 1 + i) && d < (f->act == SNUG_ACT_YOU ? 8.0f : f->act == SNUG_ACT_GIFT ? 7.0f : 1.7f)) arrive(i);
        if (evening() && f->act != SNUG_ACT_FIRE && f->act != SNUG_ACT_ALONG && MIN > snug_evening_min() + 2 + 6 * ((i * 7 + C->day * 3) % 6)) next(i);      /* each in his own time */
        if (f->phase == SNUG_WAY && EVERY(2048) && f->act != SNUG_ACT_ALONG) {
            /* on the way: he stops for a moment; he thinks better of it; and if he gets no nearer he gives it up */
            if (chance(5)) f->still = M->ms + 250u + (unsigned)rnd(900);
            if (f->act != SNUG_ACT_FIRE && rnd(400) < snug_m_trait(i, 6) && M->ms - f->since > 2500u && d > 12.0f) { over(i, SNUG_O_WHAT, 2000); overhear(i, -1, snug_t_again(i), "", ""); gest(i, SNUG_G_LOOKS, 900); decide(i); f->ready = M->ms + 1100u; }
            else if (M->ms > f->ready + 1500u) { if (d > f->best - 1.2f) { if (++f->trips % 3 == 0) f->side++; } else { f->trips = 0; f->best = d; } if (f->trips >= 8) { if (f->act == SNUG_ACT_FIRE) arrive(i); else { static const int LESS[5] = { 4, 2, 0, 1, 3 }; f->need[LESS[f->act <= 4 ? f->act : 0]] = 200; next(i); } } }
        }
    } else if (f->act == SNUG_ACT_FIRE) {      /* round the fire: they talk to whoever sits nearest, and dance if there is a tune about */
        if (!evening()) next(i);
        else {
            if (f->need[0] > 700) { f->need[0] = 150; gest(i, SNUG_G_LEANS, 2600); over(i, SNUG_O_GOOD + 1, 2600); }      /* a marshmallow, on a stick */
            if (EVERY(2048) && M->ms >= f->soon && M->ms >= M->sing_till && chance(34)) { const int j = (i + (rnd(2) ? 1 : 4)) % 5; if (M->of[j].act == SNUG_ACT_FIRE && M->of[j].phase == SNUG_AT && apart(i, j) < 22.0f && can_talk(j) && can_talk(i)) meet(i, j); }
            if (EVERY(8192) && f->tune && !SHOWS(i) && f->phase == SNUG_AT) { gest(i, SNUG_G_DANCES, 4000); over(i, SNUG_O_NOTE, 4000); hum(i); for (int j = 0; j < 5; j++) { SnugMind *o = &M->of[j]; if (j != i && o->act == SNUG_ACT_FIRE && o->tune_on < f->tune_on && o->tune_was != f->tune && rnd(200) < 3) { o->tune = f->tune; o->tune_on = clampi(f->tune_on - 6, 34, 100); over(j, SNUG_O_NOTE, 2300); } } }
            if ((MIN > 1380 || MIN < 300) && !SHOWS(i) && !rnd(700)) { gest(i, SNUG_G_NAPS, 12000); over(i, SNUG_O_Z, 12000); }
        }
    } else if (M->ms >= f->until) finish(i);
    if (EVERY(12288) && f->tune && f->act == SNUG_ACT_WORK && f->phase == SNUG_AT) { over(i, SNUG_O_NOTE, 2600); hum(i); }      /* he hums while he works, if he has something to hum */
    /* and he sees you: a look now and then, and another; a wave the first time in a day, all the sooner the fonder he is */
    if (EVERY(1024) && you < 44.0f && !AWAY(i) && SHOWS(i) != SNUG_G_NAPS && !C->asleep_ms) {
        if (rnd(400) < snug_m_trait(i, 9) + f->bond / 10) { f->look_till = M->ms + 900u + (unsigned)rnd(2200); if (chance(22)) f->look_again = f->look_till + 350u + (unsigned)rnd(500); }
        if (!f->hailed && f->phase != SNUG_TALKS && you > 9.0f && C->met[i] && chance(14 + 14 * AT_LEAST(i))) { f->hailed = 1; f->look_till = M->ms + 2600u; gest(i, snug_m_trait(i, 10) > 20 ? SNUG_G_JUMP : SNUG_G_WAVE, 900); over(i, SNUG_O_WOW, 2300); overhear(i, 5, snug_t_hail(i, AT_LEAST(i)), "", ""); }
    }
    if (f->look_again && M->ms >= f->look_again) { f->look_again = 0; f->look_till = M->ms + 700u + (unsigned)rnd(900); }
    #undef EVERY
}
static void together(void) {      /* what is nobody's in particular */
    char b[96]; const int air = YOU && !YOU->on_ground && YOU->swims != SHANKPIT_SWIMS && !YOU->in_vehicle;
    if (air && !M->air && YOU->vy > 0) for (int i = 0; i < 5; i++) { SnugMind *f = &M->of[i]; if (to_you(i) < 20.0f && f->jumps < 4 && !AWAY(i) && rnd(100) < 16 + snug_m_trait(i, 10)) { f->jumps++; f->look_till = M->ms + 1800u; gest(i, SNUG_G_JUMP, 520 + rnd(300)); fonder(i, 2); } }      /* you jump: whoever is looking jumps back */
    M->air = air; if (M->ms % 16384u == 0) for (int i = 0; i < 5; i++) M->of[i].jumps = 0;
    if (HOME) {      /* you have been away, and are back: whoever is fondest comes to look */
        if (M->gone && M->ms - M->gone > 45000u && !evening()) { int at = 0; for (int i = 1; i < 5; i++) if (M->of[i].bond > M->of[at].bond) at = i; if (M->of[at].bond >= 90 && M->along != 1 + at && YOU) { set_off(at, SNUG_ACT_YOU, 0, YOU->x, YOU->z); snprintf(b, sizeof b, "%s", snug_t_name(at)); M->of[at].hailed = 1; char c[256]; snprintf(c, sizeof c, "%s: \"%s\"", b, snug_t_back(at)); hear(c); } } M->gone = 0;
    }
    if (M->ms % 1024u) return;
    if (M->soup >= snug_m_feast() && M->feast != C->day && !evening() && MIN > 480) {      /* more soup than she knows what to do with */
        M->feast = C->day; snprintf(b, sizeof b, "MABEL HAS MADE FAR TOO MUCH SOUP, OF %s. EVERYBODY IS GOING", good(M->soup_of)); if (HOME) { bigo_run_toast(R, NOW, b); C->heard = 2; }
        for (int i = 0; i < 5; i++) if (M->along != 1 + i && M->of[i].phase != SNUG_TALKS) { float x, z; if (M->of[i].need[0] < 500) M->of[i].need[0] = 500; soup_at(i, &x, &z); set_off(i, SNUG_ACT_SOUP, 0, x, z); }
    }
    if (evening() && M->sang != C->day) for (int u = 1; u <= TUNES; u++) {      /* four of them by the fire with the same tune */
        int n = 0; for (int i = 0; i < 5; i++) n += M->of[i].tune == u && M->of[i].act == SNUG_ACT_FIRE && M->of[i].phase != SNUG_WAY; if (n < 4) continue;
        M->sang = C->day; M->sing_till = M->ms + 26000u; did(rnd(5), -1, SNUG_V_SANG, u - 1, 1); if (HOME) { snprintf(b, sizeof b, "BEFORE ANYBODY CAN STOP IT THE WHOLE VILLAGE IS SINGING %s", snug_t_tune(u - 1)); bigo_run_toast(R, NOW, b); M->tune = u; C->snug = clampi(C->snug + 140, 0, 1000); }
        for (int i = 0; i < 5; i++) { SnugMind *f = &M->of[i]; if (f->act != SNUG_ACT_FIRE) continue; f->phase = SNUG_AT; f->with = 0; f->tune = u; f->tune_on = clampi(f->tune_on + 20, 0, 100); gest(i, SNUG_G_DANCES, 26000); over(i, SNUG_O_NOTE, 26000); for (int j = 0; j < i; j++) like(i, j, 3); } break;
    }
    if (M->ms < M->sing_till && M->ms % 3072u == 0) hum(rnd(5));
}
void bigo_cozy_minds_tick(BigoRun *r, const BigoCity *city, const PlayerState *you, int minute, float dt, unsigned now) {
    R = r; C = &r->cozy; M = &C->minds; CITY = city; YOU = you; MIN = minute; NOW = now; frame(); HOME = C->here == C->home.id && len(you->x - C->home.x, you->z - C->home.z) < C->home.reach;
    const int all = len(you->x - C->home.x, you->z - C->home.z) < C->home.reach + 260.0f;      /* from further off you do not see them: they wait where they are */
    if (all && !C->folk_there) { for (int i = 0; i < 5; i++) { float x, z; if (M->along == 1 + i) continue; if (evening()) seat(i, &x, &z); else place(i, 4, &x, &z); C->folk[i].x = x; C->folk[i].z = z; C->folk[i].y = bigo_cozy_floor(city, &C->home, x, z); C->folk[i].v = 0; M->of[i].phase = SNUG_WAY; M->of[i].with = 0; M->of[i].act = SNUG_ACT_STANDS; M->of[i].gx = x; M->of[i].gz = z; M->of[i].since = M->ms; M->of[i].best = 1e9f; M->of[i].ready = M->ms + 600u + (unsigned)rnd(5000); } }
    C->folk_there = all; if (!HOME && !M->gone) M->gone = M->ms ? M->ms : 1u;
    M->left += dt * 1000.0f; if (M->left > 80.0f) M->left = 80.0f;
    for (; M->left >= 16.0f; M->left -= 16.0f) {
        M->ms += 16u; if (all) together();
        for (int i = 0; i < 5; i++) { if (!all && M->along != 1 + i) continue; if (all) mind(i); else if (M->of[i].act != SNUG_ACT_ALONG) set_off(i, SNUG_ACT_ALONG, 0, you->x, you->z); else { const float a = you->yaw / DEG; M->of[i].gx = you->x + 6.0f * sinf(a); M->of[i].gz = you->z + 6.0f * cosf(a); M->of[i].phase = SNUG_WAY; } walk(i); }
    }
    if (M->along && !HOME && C->here && C->here != M->isle && !you->in_vehicle && to_you(M->along - 1) < 30.0f) {      /* somewhere else, together */
        const int i = M->along - 1, k = (r->isles.a & 15) | (r->isles.b + 8) << 4; char name[48], b[256]; M->isle = C->here; isle_named(k, name, sizeof name); fill(b, sizeof b, snug_t_isle(i), "", name); bigo_cozy_says(C, i, b, now); did(5, i, SNUG_V_OUT, k, 1); fonder(i, 45); M->of[i].need[4] = 0; C->snug = clampi(C->snug + 60, 0, 1000); C->heard = 2;
    }
    if (M->pick_of && C->speaker == M->pick_of && NOW < C->words_until && M->ms + 2500u < M->pick_till && C->words_until - NOW < 400u) C->words_until = NOW + 400u;      /* time to read what you could say */
    if (M->pick_of && (M->ms > M->pick_till || to_you(M->pick_of - 1) > 13.0f || you->in_vehicle || C->asleep_ms)) { M->pick_of = 0; M->pick[0] = M->pick[1] = M->pick[2] = 0; }
}

/* ---- 7: you ------------------------------------------------------------------------------------------------------------------------------------------------------------------ */
static void take_up(BigoRun *r, unsigned now) { R = r; C = &r->cozy; M = &C->minds; NOW = now; }
static void pick_shut(void) { M->pick_of = 0; M->pick[0] = M->pick[1] = M->pick[2] = 0; }
static void offers(int i) {
    static const int ORDER[11] = { SNUG_C_TELL, SNUG_C_GIVE, SNUG_C_HELP, SNUG_C_DANCE, SNUG_C_ALONG, SNUG_C_NEWS, SNUG_C_WORD, SNUG_C_HUM, SNUG_C_HUG, SNUG_C_HOW, SNUG_C_FIVE };
    SnugMind *f = &M->of[i]; int n = 0, what[11], a[11], it = -1; const int deed = news_for(5, i), least = most_liked(i, 1);
    for (int g = SNUG_GOODS - 1; g >= 0; g--) if (bigo_cozy_total(C, g) && !(g >= 46 && g <= 51) && (it < 0 || (f->craze == g && f->mad >= 40) || (uses(i, snug_m_kind(g)) && !uses(i, snug_m_kind(it)) && !(f->craze == it && f->mad >= 40)))) it = g;      /* what he would like best of what you have. Not your tools */
    for (int k = 0; k < 11; k++) {
        const int w = ORDER[k]; int may = 1, of = 0;
        switch (w) {
        case SNUG_C_TELL: may = deed >= 0; of = deed; break;
        case SNUG_C_GIVE: may = it >= 0 && f->gave != C->day; of = it; break;
        case SNUG_C_HELP: may = f->was[0] == SNUG_ACT_WORK && f->helped != C->day && !evening(); break;
        case SNUG_C_DANCE: may = evening() && f->act == SNUG_ACT_FIRE; break;
        case SNUG_C_ALONG: may = f->bond >= 90 || M->along == 1 + i; of = M->along == 1 + i; break;
        case SNUG_C_WORD: may = f->bond >= 90 && f->word != C->day && f->likes[least] < 80; of = least; break;
        case SNUG_C_HUM: may = f->tune || M->tune; break;
        case SNUG_C_HUG: may = f->bond >= 200 && f->hugged != C->day; break;
        default: break;
        }
        if (may) { what[n] = w; a[n++] = of; }
    }
    for (int s = 0; s < 3; s++) { const int k = s ? 1 + (f->talks * 2 + s - 1) % (n > 1 ? n - 1 : 1) : 0; M->pick[s] = k < n ? what[k] : 0; M->pick_a[s] = k < n ? a[k] : 0; }      /* the first is what there is most reason for; the other two take turns */
    M->pick_of = 1 + i; M->pick_till = M->ms + 12000u; f->talks++;
}
static void news_to_you(int i, int f, unsigned now) {
    char b[320], w[200], c[64]; const SnugNews o = M->news[i][f]; const int k = knows(5, o.id), real = k >= 0 ? M->news[5][k].n : 0; const SnugNews s = tell(i, f, 5); news_says(&s, i, 5, w, sizeof w); int n = snprintf(b, sizeof b, "%s ", snug_t_opens(i, o.who == i));
    if (o.who != i && o.from != o.who && o.from != i) snprintf(b + n, sizeof b - (size_t)n, "%s told me %s.", o.from == 5 ? "You" : snug_t_name(o.from), w); else { if (w[0] >= 'a' && w[0] <= 'z') w[0] = (char)(w[0] - 32); snprintf(b + n, sizeof b - (size_t)n, "%s.", w); }
    if (s.who == 5 && real > 0 && real < s.n) { n = (int)strlen(b); if (s.verb == SNUG_V_CAUGHT || s.verb == SNUG_V_FOUND) many(real, s.what, c, sizeof c); else snprintf(c, sizeof c, "%d", real); snprintf(b + n, sizeof b - (size_t)n, " (It was %s.)", c); }
    bigo_cozy_says(C, i, b, now);
}
/* you talk to him, and have said hello before: 1 when he had something to say; 0: bigo_cozy.c says what it always has */
int bigo_cozy_minds_talk(BigoRun *r, int i, unsigned now) {
    take_up(r, now); if (M->still) return 0; SnugMind *f = &M->of[i]; char b[256]; const int r_ = f->talks; int done = 0;
    if (AWAY(i)) { f->away = 0; gest(i, SNUG_G_JUMP, 520); over(i, SNUG_O_WOW, 1500); bigo_cozy_says(C, i, snug_t_away(i), now); offers(i); return 1; }      /* he was miles away */
    if (C->want_done[i] ? !f->thanked : !f->asked) { if (C->want_done[i]) f->thanked = 1; else f->asked = 1; offers(i); return 0; }      /* what he would like, or that he has had it */
    fonder(i, 14); need(i, 1, -300);
    if (f->told < 4 && r_ > 0 && f->story != C->day && f->bond >= snug_m_chapter_at(f->told)) { bigo_cozy_says(C, i, snug_t_story(i, f->told), now); f->told++; f->story = C->day; fonder(i, 20); C->keep = 1; done = 1; }
    else if ((r_ & 1) && news_for(i, 5) >= 0) { news_to_you(i, news_for(i, 5), now); done = 1; }
    else switch ((r_ + 3 * i) % 5) {
    case 0: fill(b, sizeof b, snug_t_did(i, f->was[0]), "", snug_t_name(most_liked(i, 0))); done = 1; break;
    case 1: snprintf(b, sizeof b, "%s", snug_t_on(i, most_liked(i, rnd(2)))); done = 1; break;
    case 2: if (f->mad >= 40) { fill(b, sizeof b, snug_t_mad(i), good(f->craze), ""); done = 1; } break;
    case 3: if (f->tune) { fill(b, sizeof b, snug_t_hums(i), "", snug_t_tune(f->tune - 1)); done = 1; } break;
    default: break;
    }
    if (!done) { snprintf(b, sizeof b, "%s", snug_line(i, rnd(snug_lines()))); done = 1; }
    if (done && !(C->speaker == 1 + i && C->words_ms == (now ? now : 1u))) bigo_cozy_says(C, i, b, now);
    offers(i); return 1;
}
void bigo_cozy_minds_met(BigoRun *r, int i, unsigned now) { take_up(r, now); if (M->still) return; fonder(i, 20); M->of[i].hailed = 1; gest(i, SNUG_G_WAVE, 900); offers(i); }
void bigo_cozy_minds_gave(BigoRun *r, int i, int g, int n, unsigned now) {      /* what he had asked for */
    take_up(r, now); own(i, snug_m_kind(g), n); mad(i, g, 24); fonder(i, 50); did(5, i, SNUG_V_GAVE, g, n); if (M->still) return; gest(i, SNUG_G_JUMP, 520); over(i, SNUG_O_HEART, 2500); M->of[i].thanked = 0; offers(i);
}
void bigo_cozy_you_did(BigoRun *r, const PlayerState *you, int verb, int what, int n, unsigned now) {
    take_up(r, now); YOU = you; did(5, -1, verb, what, n); if (M->still || !C->folk_there) return;
    if (verb == SNUG_V_HUGGED || verb == SNUG_V_KICKED) for (int i = 0; i < 5; i++) {      /* whoever sees it may want to as well */
        SnugMind *f = &M->of[i]; if (to_you(i) > 26.0f || rnd(200) >= snug_m_trait(i, 4) || f->phase == SNUG_TALKS || evening() || f->act == SNUG_ACT_ALONG || AWAY(i)) continue;
        const int k = verb == SNUG_V_KICKED ? lying(i, 0, 0, 40.0f) : C->kindly_k; if (k < 0 || (verb == SNUG_V_HUGGED && k >= C->trees)) continue;
        if (verb == SNUG_V_KICKED) set_off(i, SNUG_ACT_KICK, k, C->lie[k].x, C->lie[k].z); else set_off(i, SNUG_ACT_HUG, k, C->tree[k].x + 2.2f, C->tree[k].z);
    }
}
void bigo_cozy_choice(const SnugMinds *m, int k, char *out, int size) {
    out[0] = 0; if (!m->pick_of || k < 0 || k > 2 || !m->pick[k]) return; const int w = m->pick[k], a = m->pick_a[k]; fill(out, size, snug_t_choice(w == SNUG_C_ALONG && a ? SNUG_C_STAY : w), w == SNUG_C_GIVE ? good(a) : "", w == SNUG_C_WORD ? snug_t_name(a) : ""); for (char *p = out; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
}
/* 1, 2, 3 */
int bigo_cozy_choose(BigoRun *r, const PlayerState *you, int s, unsigned now) {
    take_up(r, now); YOU = you; if (!C->on || r->phase != BIGO_PHASE_PLAY || C->asleep_ms || s < 0 || s > 2 || !M->pick_of || !M->pick[s] || C->speaker != M->pick_of || now >= C->words_until) return 0;      /* (only what you can see: not when somebody else has cut in) */
    const int i = M->pick_of - 1, a = M->pick_a[s], day = C->day, w = M->pick[s]; SnugMind *f = &M->of[i]; char b[256], c[64]; C->heard = 1;
    if (f->phase == SNUG_TALKS && f->with) { M->of[f->with - 1].with = 0; f->with = 0; f->phase = f->act == SNUG_ACT_FIRE ? SNUG_AT : SNUG_WAY; }
    if (AWAY(i)) f->away = 0;
    switch (w) {
    case SNUG_C_NEWS: { int k = news_for(i, 5); if (k >= 0) news_to_you(i, k, now); else bigo_cozy_says(C, i, snug_t_none(i), now); gest(i, SNUG_G_NOD, 800); break; }
    case SNUG_C_ALONG: if (a) { M->along = 0; M->rides = 0; fonder(i, 12); gest(i, SNUG_G_WAVE, 900); if (C->folk_there) next(i); } else { if (M->along) M->of[M->along - 1].since = 0; M->along = 1 + i; M->isle = 0; set_off(i, SNUG_ACT_ALONG, 0, you->x, you->z); gest(i, SNUG_G_JUMP, 520); } bigo_cozy_says(C, i, snug_t_along(i, a), now); break;
    case SNUG_C_HUG: f->hugged = day; fonder(i, 22); C->snug = clampi(C->snug + 110, 0, 1000); over(i, SNUG_O_HEART, 3000); gest(i, SNUG_G_LEANS, 1800); bigo_cozy_says(C, i, snug_t_hug(i), now); C->heard = 2; break;
    case SNUG_C_GIVE: {
        if (!bigo_cozy_total(C, a)) { pick_shut(); return 1; } const int pleased = uses(i, snug_m_kind(a)) || f->craze == a;
        bigo_cozy_take(C, a, 1); own(i, snug_m_kind(a), 1); f->gave = day; fonder(i, pleased ? 34 : 20); mad(i, a, f->craze == a ? 30 : 58); did(5, i, SNUG_V_GAVE, a, 1); C->snug = clampi(C->snug + 40, 0, 1000); over(i, SNUG_O_GOOD + a, 2600); gest(i, SNUG_G_JUMP, 520); fill(b, sizeof b, snug_t_given(i, pleased), good(a), ""); bigo_cozy_says(C, i, b, now); C->heard = 2; C->keep = 1; break; }
    case SNUG_C_TELL: { if (a < 0 || a >= SNUG_NEWS || !M->news[5][a].id) { pick_shut(); return 1; } const SnugNews q = tell(5, a, i); const int n = snug_m_tell(i, q.verb, q.n), big = n > q.n && q.n > 1; if (q.verb == SNUG_V_CAUGHT || q.verb == SNUG_V_FOUND) many(n, q.what, c, sizeof c); else snprintf(c, sizeof c, "%d", n); fonder(i, 10); gest(i, snug_m_trait(i, 10) > 20 ? SNUG_G_JUMP : SNUG_G_NOD, 700); fill(b, sizeof b, snug_t_told(i, big), c, ""); bigo_cozy_says(C, i, b, now); break; }
    case SNUG_C_WORD: f->word = day; like(i, a, 14); if (f->differs == 1 + a) f->differs = M->of[a].differs = 0; fonder(i, 6); fonder(a, 6); if (f->need[1] < 700) f->need[1] = 700; gest(i, SNUG_G_NOD, 900); fill(b, sizeof b, snug_t_word(i), "", snug_t_name(a)); bigo_cozy_says(C, i, b, now); break;
    case SNUG_C_HUM: { const int yours = !f->tune; if (yours) { f->tune = M->tune; f->tune_was = 0; f->tune_on = 66; } else { M->tune = f->tune; f->tune_on = clampi(f->tune_on + 25, 0, 100); } if (!f->tune) { pick_shut(); return 1; } fonder(i, 9); C->snug = clampi(C->snug + 30, 0, 1000); gest(i, SNUG_G_DANCES, 3200); over(i, SNUG_O_NOTE, 3200); M->hum = f->tune; M->hum_vol = 1.0f; fill(b, sizeof b, snug_t_hum(i, yours), "", snug_t_tune(f->tune - 1)); bigo_cozy_says(C, i, b, now); C->heard = 0; break; }
    case SNUG_C_HELP: { static const int KIND[5] = { 3, 7, 4, -1, 2 }; f->helped = day; fonder(i, 26); C->snug = clampi(C->snug + 40, 0, 1000); if (i != 2) works(i, 0); f->need[2] = 0; if (i == 3) M->soup = clampi(M->soup + 1, 0, 9); else bigo_cozy_come_by(C, snug_m_good(KIND[i]), 1, 0, now); gest(i, SNUG_G_BUSY, 1500); bigo_cozy_says(C, i, snug_t_help(i), now); C->heard = 2; C->keep = 1; break; }
    case SNUG_C_DANCE: fonder(i, 14); C->snug = clampi(C->snug + 70, 0, 1000); gest(i, SNUG_G_DANCES, 7000); over(i, SNUG_O_NOTE, 7000); did(5, i, SNUG_V_DANCED, 0, 1); for (int j = 0; j < 5; j++) if (j != i && M->of[j].act == SNUG_ACT_FIRE && chance(45)) gest(j, SNUG_G_DANCES, 6000); if (f->tune) { M->hum = f->tune; M->hum_vol = 1.0f; } bigo_cozy_says(C, i, snug_t_dance(i), now); break;
    case SNUG_C_FIVE: fonder(i, 5); C->snug = clampi(C->snug + 12, 0, 1000); gest(i, SNUG_G_JUMP, 520); bigo_cozy_says(C, i, snug_t_five(i), now); break;
    default: { int k = 0; for (int j = 1; j < 5; j++) if (f->need[j] > f->need[k]) k = j; if (f->differs) k = 6; else if (f->need[k] < 420) k = 5; fonder(i, 6); fill(b, sizeof b, snug_t_mood(i, k), "", f->differs ? snug_t_name(f->differs - 1) : ""); bigo_cozy_says(C, i, b, now); break; }
    }
    if (w == SNUG_C_HUG || w == SNUG_C_HELP) pick_shut(); else offers(i);
    return 1;
}

/* ---- the night, and what is kept --------------------------------------------------------------------------------------------------------------------------------------------- */
void bigo_cozy_minds_fresh(BigoRun *r) {      /* the first time, or out of a save from before there was any of this: whom you were friends with you still are */
    take_up(r, 0); const int still = M->still; memset(M, 0, sizeof *M); M->still = still; M->alive = 1; M->seq = 1; M->rng = (r->seed ^ 0x5106u) + 7919u * (unsigned)C->day; M->soup = 2; M->soup_of = 27;
    for (int i = 0; i < 5; i++) { SnugMind *f = &M->of[i]; static const int HAS[5] = { 3, 7, 4, 7, 2 }; for (int k = 0; k < 5; k++) { f->need[k] = 120 + rnd(420); f->likes[k] = snug_m_likes(i, k); } f->bond = clampi(45 * C->hearts[i], 0, 640); f->craze = snug_m_craze0(i); f->mad = 38 + rnd(24); f->craze_was = -1; f->has[HAS[i]] = 1; }
    { int i = rnd(5); M->of[i].tune = 1 + rnd(TUNES); M->of[i].tune_on = 60; }      /* one of them has had a tune in his head all week */
}
/* what he would like today, if he is mad enough about something you could get; -1: what he always wants */
static int craved(int i) { const SnugMind *f = &M->of[i]; const int g = f->craze; if (f->mad < 48 || g < 0 || g >= SNUG_GOODS || (g >= 46 && g <= 51)) return -1; if (g < SNUG_MADE) return snug_m_easy(g, C->day) ? g : -1; return C->hearts[i] >= 3 && snug_may_try(C->skill[snug_recipe(g - SNUG_MADE, 0)], snug_recipe(g - SNUG_MADE, 1)) ? g : -1; }
void bigo_cozy_minds_dawn(BigoRun *r, unsigned now) {      /* they are rested, hungry, and a little less mad about things; and each knows what he would like */
    take_up(r, now); const int day = C->day; int all = 0; M->taken = 0; M->along = M->rides = 0; pick_shut(); M->heard_until = 0;
    for (int i = 0; i < 5; i++) {
        SnugMind *f = &M->of[i]; f->need[0] = 420 + rnd(260); f->need[3] = rnd(120); f->need[2] = 260 + rnd(400); f->bond_today = 0;
        f->craze_days += M->fad == 1 + f->craze ? 2 : 1; f->mad = clampi(f->mad - (snug_m_over(i, f->craze_days) ? 34 + rnd(24) : 6), 0, 100);      /* when everybody does it, it is over sooner */
        if (f->tune) { f->tune_on = clampi(f->tune_on - (M->sang == day - 1 ? 30 + rnd(40) : 9), 0, 100); if (f->tune_on < 22) { f->tune_was = f->tune; f->tune = f->tune_on = 0; } }
        {   /* he has only so much fondness to go round: when he grows fond of one, the others get a little less of it overnight. So who is whose best friend is worth noticing */
            int all = 0; for (int j = 0; j < 5; j++) if (j != i) all += f->likes[j]; const int over_ = all / 4 - snug_m_heart();
            for (int j = 0; j < 5; j++) if (j != i) { const int far_ = f->likes[j] - all / 4; f->likes[j] = clampi(f->likes[j] - (over_ > 0 ? over_ : 0) + far_ / 7 + (snug_m_likes(i, j) - f->likes[j]) / 8, 20, 100); }
        }
        if (f->mad < 14) { int g = snug_m_good(rnd(9)); if (g == f->craze) g = snug_m_good((snug_m_kind(g) + 1) % 9); f->craze_was = f->craze; f->craze = g; f->mad = 30 + rnd(40); f->craze_days = 0; }      /* whoever is mad about nothing much finds something */
        if (!f->tune && chance(9)) { f->tune = 1 + rnd(TUNES); if (f->tune == f->tune_was) f->tune = 1 + f->tune % TUNES; f->tune_on = 45 + rnd(40); did(i, -1, SNUG_V_TUNE, f->tune - 1, 1); }      /* and somebody wakes up with a new tune */
        f->hailed = f->asked = f->thanked = f->talks = f->jumps = 0; f->away = 0; f->gest_till = f->over_till = f->look_till = 0;
        if (!M->still) { const int g = craved(i); if (g >= 0) { C->want[i] = g; C->want_n[i] = snug_want_n(g, rnd(9000)); } }
    }
    for (int m = 0; m < 6; m++) for (int k = 0; k < SNUG_NEWS; k++) if (M->news[m][k].day < day - 2) memset(&M->news[m][k], 0, sizeof M->news[m][k]);      /* news three days old is not news */
    for (int i = 0; i < 5; i++) { int n = 0; for (int j = 0; j < 5; j++) n += M->of[j].craze == M->of[i].craze && M->of[j].mad >= 34; if (n >= 4) all = 1 + M->of[i].craze; }
    if (all && all != M->fad && !M->still) { char b[96]; snprintf(b, sizeof b, "THE WHOLE VILLAGE HAS GONE MAD FOR %s", good(all - 1)); hear(b); M->heard_until = now + 9000u; } M->fad = all;
}
int bigo_cozy_minds_save(const BigoCozy *c, char *out, int size) {
    const SnugMinds *m = &c->minds; int n = 0;
    #define W(...) do { n += snprintf(out + n, n < size ? (size_t)(size - n) : 0, __VA_ARGS__); if (n >= size) return -1; } while (0)
    if (!m->alive) return 0; W("minds %d %d %d %d %d %d %d %u %u\n", m->soup, m->soup_of, m->tune, m->fad, m->sang, m->feast, m->taken, m->seq, m->rng);
    for (int i = 0; i < 5; i++) { const SnugMind *f = &m->of[i]; W("needs %d %d %d %d %d %d\nbond %d %d %d %d %d %d %d %d %d %d\n", i, f->need[0], f->need[1], f->need[2], f->need[3], f->need[4], i, f->bond, f->bond_today, f->told, f->gave, f->helped, f->hugged, f->story, f->word, f->brought);
        W("mad %d %d %d %d %d %d %d %d\nlikes %d %d %d %d %d %d\n", i, f->craze, f->mad, f->craze_was, f->craze_days, f->tune, f->tune_on, f->tune_was, i, f->likes[0], f->likes[1], f->likes[2], f->likes[3], f->likes[4]); for (int k = 0; k < SNUG_KINDS; k++) if (f->has[k]) W("has %d %d %d\n", i, k, f->has[k]); }
    for (int p = 0; p < 6; p++) for (int k = 0; k < SNUG_NEWS; k++) { const SnugNews *w = &m->news[p][k]; if (w->id) W("news %d %d %u %d %d %d %d %d %d %d %d\n", p, k, w->id, w->who, w->to, w->verb, w->what, w->n, w->from, w->told, w->day); }
    #undef W
    return n;
}
int bigo_cozy_minds_load(BigoCozy *c, const char *p) {      /* a line of it: 1 when it was one of these */
    SnugMinds *m = &c->minds; int i, a, b, d, e, f, g, h, k, l; unsigned u, v;
    #define DAY(X) clampi(X, 0, 1000000)
    if (sscanf(p, "minds %d %d %d %d %d %d %d %u %u", &a, &b, &d, &e, &f, &g, &h, &u, &v) == 9) { m->alive = 1; m->soup = clampi(a, 0, 9); m->soup_of = clampi(b, 0, SNUG_GOODS - 1); m->tune = clampi(d, 0, TUNES); m->fad = clampi(e, 0, SNUG_GOODS); m->sang = DAY(f); m->feast = DAY(g); m->taken = clampi(h, 0, 99); m->seq = u ? u : 1u; if (m->seq > 1000000000u) m->seq = 1u; m->rng = v; return 1; }
    if (sscanf(p, "needs %d %d %d %d %d %d", &i, &a, &b, &d, &e, &f) == 6) { if (i >= 0 && i < 5) { const int q[5] = { a, b, d, e, f }; for (int j = 0; j < 5; j++) m->of[i].need[j] = clampi(q[j], 0, 1000); } return 1; }
    if (sscanf(p, "bond %d %d %d %d %d %d %d %d %d %d", &i, &a, &b, &d, &e, &f, &g, &h, &k, &l) == 10) { if (i >= 0 && i < 5) { SnugMind *o = &m->of[i]; o->bond = clampi(a, 0, 1000); o->bond_today = clampi(b, 0, 1000); o->told = clampi(d, 0, 4); o->gave = DAY(e); o->helped = DAY(f); o->hugged = DAY(g); o->story = DAY(h); o->word = DAY(k); o->brought = DAY(l); } return 1; }
    if (sscanf(p, "mad %d %d %d %d %d %d %d %d", &i, &a, &b, &d, &e, &f, &g, &h) == 8) { if (i >= 0 && i < 5) { SnugMind *o = &m->of[i]; o->craze = clampi(a, 0, SNUG_GOODS - 1); o->mad = clampi(b, 0, 100); o->craze_was = clampi(d, -1, SNUG_GOODS - 1); o->craze_days = clampi(e, 0, 99); o->tune = clampi(f, 0, TUNES); o->tune_on = clampi(g, 0, 100); o->tune_was = clampi(h, 0, TUNES); } return 1; }
    if (sscanf(p, "likes %d %d %d %d %d %d", &i, &a, &b, &d, &e, &f) == 6) { if (i >= 0 && i < 5) { const int q[5] = { a, b, d, e, f }; for (int j = 0; j < 5; j++) m->of[i].likes[j] = clampi(q[j], 0, 100); } return 1; }
    if (sscanf(p, "has %d %d %d", &i, &a, &b) == 3) { if (i >= 0 && i < 5 && a >= 0 && a < SNUG_KINDS) m->of[i].has[a] = clampi(b, 0, 9); return 1; }
    { int n[9]; if (sscanf(p, "news %d %d %u %d %d %d %d %d %d %d %d", &i, &k, &u, &n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &n[6], &n[7]) == 11) { if (i >= 0 && i < 6 && k >= 0 && k < SNUG_NEWS && u && u < 1000000000u && n[2] >= 1 && n[2] <= SNUG_V_ORDER) { const int isle = n[2] == SNUG_V_OUT; m->news[i][k] = (SnugNews){ u, clampi(n[0], 0, 5), clampi(n[1], -1, 5), n[2], clampi(n[3], 0, isle ? 255 : SNUG_GOODS - 1), clampi(n[4], 0, 99), clampi(n[5], 0, 5), 1, n[6] != 0, DAY(n[7]) }; } return 1; } }
    #undef DAY
    return 0;
}
