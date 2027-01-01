/* bigo_campus_minds.c -- the students enrolled at NEWELL UNIVERSITY: who they are, what they want, and how they go about it (bigo_campus_life.h: CampusMind).
 *
 * Founder 2027-01-01: "can we add more students walking around the university? use MISHRI to add some humanness to them ... they should use the elevator, play
 * games, eat etc just like the sims", "check in the GF and regular snugpit for some similar like sims like behavior".
 *
 * There is no script. Each has six needs that grow, at their own speed; whatever they feel like most they go and do, wherever on the campus that is, and doing it
 * takes the need away. That much is SNUGPIT's neighbours (bigo_cozy_folk.c, first made in GF). What they bump into on the way makes the rest: a queue, a lift that
 * is full, a friend who comes along, a lecture on the hour. How they hesitate, stop, look about, turn too far and stare into nothing is MISHRI's, the founder's
 * Minecraft bot (src/humanness/HumannessLayer.ts, src/perception/PerceptionManager.ts, src/behavior/BehaviorOrchestrator.ts). Every number:
 * PARENA bigo_campus_mind_rules.prn; every word: bigo_campus_mind_words.prn.
 *
 * They are where they are whether you look or not, all over the campus, as long as you are on it. */
#include "bigo_campus_host.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int stu_kinds(void); int stu_trait(int, int); int stu_grow(int, int); int stu_start(int, int); int stu_feeds(int, int); int stu_score(int, int, int, int, int, int, int, int, int, int); int stu_long(int, int); int stu_wants_place(int, int, int, int);
int stu_serves(int, int); int stu_class(int, int, int); int stu_comes(int, int); int stu_goes(int, int); int stu_owl(int, int); int stu_lift_pct(int, int, int, int); int stu_lift_room(void); int stu_lift_dwell_ms(int); int stu_lift_patience_ms(int); int stu_serve_ms(int); int stu_line_most(void);
int stu_delay_ms(int, int, int, int, int); int stu_pause_pct(int); int stu_pause_ms(int); int stu_look(int); int stu_look_ms(int); int stu_look_wait_ms(int); int stu_again_pct(void); int stu_over_pct(void); int stu_you_pct(void); int stu_away_pct(void); int stu_away_ms(int); int stu_mood(int); int stu_mood_ms(int); int stu_noise(int); int stu_repeat(void); int stu_pace_pct(int, int, int);
int stu_likes0(int, int); int stu_warmer(int, int); int stu_joins(int, int); int stu_turns(int, int);
int stu_names(void); int stu_subjects(void); char *stu_doing(int, int); char *stu_says(int, int);
int campus_open(int); int campus_lecture(int); int campus_word_ms(void); int campus_walk_cu(int); int campus_run_cu(int);

enum { MOOD_NEUTRAL = 0, MOOD_CURIOUS, MOOD_TIRED, MOOD_BORED, MOOD_SOCIAL, MOOD_FOCUSED, MOOD_STARTLED, MOOD_NERVOUS };
enum { HOLDS_NOTHING = 1, HOLDS_CUP, HOLDS_PAPERS, HOLDS_TRAY = 6, HOLDS_FOOD, HOLDS_PHONE };      /* 1 + BIGO_HOLDS_* (apps/lobby/src/bigo_bodies.h) */
#define MS(x) ((x) ? (x) : 1u)

static BigoCampusLife *O; static const CampusYou *YOU; static const CampusPlace *P; static int PLACES; static unsigned NOW; static float DT;
static int rnd(int n) { unsigned r = O->mrng ? O->mrng : 1u; r ^= r << 13; r ^= r >> 17; r ^= r << 5; O->mrng = r ? r : 1u; return n < 1 ? 0 : (int)(O->mrng % (unsigned)n); }
static int chance(int pct) { return rnd(100) < pct; }
static int until(unsigned ms) { return (int)(ms - NOW) > 0; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static CampusFolk *body(int i) { return &O->folk[CAMPUS_EXTRAS + i]; }
static float len(float u, float v) { return sqrtf(u * u + v * v); }
static float facing(float du, float dv) { return atan2f(du, dv) * 57.29578f; }
static float to_you(const CampusFolk *f) { return fabsf(f->y - YOU->y) > 6.0f ? 1e6f : len(f->u - YOU->u, f->v - YOU->v); }

/* ---- like people: anybody at all ------------------------------------------------------------------------------------------------------------------------------- */
void campus_human(BigoCampusLife *o, CampusFolk *f, const CampusYou *y, int you_pct, int away_pct, float *look, unsigned now) {
    CampusHuman *h = &f->hm; if (f->state == CAMPUS_DOWN || f->state == CAMPUS_RUNS || f->state == CAMPUS_COWERS) return;
    O = o; YOU = y; NOW = now;
    if (!h->mood_ms) { h->energy = 500 + rnd(500); h->mood_ms = MS(now + (unsigned)stu_mood_ms(rnd(1000))); h->look_ms = MS(now + (unsigned)rnd(2500)); h->pause_ms = MS(now + 1500u + (unsigned)rnd(2500)); h->over = chance(stu_over_pct()); }
    if (!until(h->mood_ms)) {      /* its mood cycle, and what goes with each */
        h->mood = stu_mood(rnd(8)); h->mood_ms = MS(now + (unsigned)stu_mood_ms(rnd(1000)));
        if (h->mood == MOOD_NEUTRAL || h->mood == MOOD_FOCUSED) h->energy = clampi(h->energy + 100, 0, 1000); if (h->mood == MOOD_TIRED) h->energy = clampi(h->energy - 150, 0, 1000); if (h->mood == MOOD_BORED) h->bored = clampi(h->bored + 300, 0, 1000);
    }
    if (!until(h->pause_ms)) {      /* a moment's stop in the middle of a walk; and a turn that will go too far, or not */
        h->pause_ms = MS(now + 2000u + (unsigned)rnd(600)); h->over = chance(stu_over_pct()); h->bored = clampi(h->bored + 4, 0, 1000);
        if (f->state == CAMPUS_WALKS && chance(stu_pause_pct(h->bored))) h->still_ms = MS(now + (unsigned)stu_pause_ms(rnd(1000)));
    }
    if (!until(h->look_ms)) {      /* its look loop: somebody, the ceiling, something, nothing */
        int at = 0, what = stu_look(rnd(100)); float d = to_you(f);
        if (d < 24.0f && rnd(10000) < stu_you_pct() * you_pct) at = -1;
        else if (what == 0) { float bd = 20.0f; for (int k = 0; k < CAMPUS_FOLK; k++) { const CampusFolk *g = &o->folk[k]; if (g == f || g->state == CAMPUS_GONE || fabsf(g->y - f->y) > 3.0f) continue; float e = len(g->u - f->u, g->v - f->v); if (e < bd && fabsf(campus_wrap(facing(g->u - f->u, g->v - f->v) - f->yaw)) < 75.0f) { bd = e; at = k + 1; } } }
        h->at = at; h->look = what == 3 ? (float)(rnd(30) - 15) : (rnd(2) ? 1.0f : -1.0f) * (float)((what == 1 ? 16 : 30) + rnd(30)); if (rnd(10000) < stu_away_pct() * away_pct) h->look *= 0.2f;
        h->till_ms = MS(now + (unsigned)stu_look_ms(rnd(1000))); h->look_ms = MS(h->till_ms + (unsigned)stu_look_wait_ms(rnd(1000))); h->again_ms = chance(stu_again_pct()) ? MS(h->till_ms + 350u + (unsigned)rnd(500)) : 0;
    }
    if (h->again_ms && !until(h->again_ms)) { h->again_ms = 0; h->till_ms = MS(now + 700u + (unsigned)rnd(900)); }      /* and a second look */
    if (!until(h->till_ms)) { *look = 0; return; }
    if (h->at < 0) *look = campus_wrap(facing(y->u - f->u, y->v - f->v) - f->yaw); else if (h->at > 0 && o->folk[h->at - 1].state != CAMPUS_GONE) *look = campus_wrap(facing(o->folk[h->at - 1].u - f->u, o->folk[h->at - 1].v - f->v) - f->yaw); else *look = h->look;
}
/* whoever walks keeps to one side for whoever comes the other way, and goes round whoever stands there, you too */
void campus_sides(BigoCampusLife *o, const CampusYou *y, float dt) {
    float k = dt * 3.5f; if (k > 1) k = 1;
    for (int i = 0; i < CAMPUS_FOLK; i++) {
        CampusFolk *f = &o->folk[i]; if (f->state == CAMPUS_GONE) continue; float want = 0;
        if (f->state == CAMPUS_WALKS && f->job != CAMPUS_GUARD) {
            float a = f->yaw * 0.0174533f, du = sinf(a), dv = cosf(a), best = 8.0f;
            for (int j = -1; j < CAMPUS_FOLK; j++) {      /* -1: you */
                if (j == i) continue; const CampusFolk *g = j < 0 ? NULL : &o->folk[j]; if (g && (g->state == CAMPUS_GONE || fabsf(g->y - f->y) > 3.0f)) continue; if (!g && fabsf(y->y - f->y) > 4.0f) continue;
                float ru = (g ? g->u : y->u) - f->u, rv = (g ? g->v : y->v) - f->v, ahead = ru * du + rv * dv, off = ru * dv - rv * du; if (ahead < 0.2f || ahead > best || fabsf(off) > 2.0f) continue;      /* off: to the side `side` is counted to */
                if (g && g->state == CAMPUS_WALKS && cosf((g->yaw - f->yaw) * 0.0174533f) > 0.3f) continue;      /* going the same way */
                best = ahead; want = g && g->state == CAMPUS_WALKS ? 0.9f : off > 0 ? -1.3f : 1.3f;
            }
            if (want != 0) { int s, ci, cj, h = bigo_campus_in(f->u + dv * want * 1.6f, f->v - du * want * 1.6f, f->y + 1.0f, &s, &ci, &cj); if (h >= 0 && bigo_campus_node_of(h, s, ci, cj) < 0) want = 0; }      /* there is no room there */
        }
        f->side += (want - f->side) * k;
    }
}

/* ---- who they are ------------------------------------------------------------------------------------------------------------------------------------------------- */
static int present(int i, int minute) {      /* in between their coming and their going; an owl stays */
    const CampusMind *m = &O->mind[i]; unsigned day = campus_mix(body(i)->who, (unsigned)(minute < 300 ? O->day - 1 : O->day) * 5u + 3u); int a = stu_comes(m->kind, (int)(day % 100u)), b = stu_goes(m->kind, (int)(day / 100u % 100u));
    return (minute >= a && minute < b) || ((minute >= b || minute < 130) && stu_owl(m->kind, (int)(day / 10000u % 100u)));
}
static void enrol(unsigned seed) {      /* the same ones every time you come to this city */
    unsigned taken[3] = { 0, 0, 0 }; O->enrolled = 1;
    for (int i = 0; i < CAMPUS_MINDS; i++) {
        CampusMind *m = &O->mind[i]; memset(m, 0, sizeof *m); campus_born(body(i), campus_mix(seed ^ 0x57D37u, (unsigned)i * 977u + 11u), CAMPUS_STUDENT, NOW); unsigned w = body(i)->who; body(i)->state = CAMPUS_GONE;
        m->kind = (i + (int)(campus_mix(w, 1u) % 3u) * 3) % stu_kinds(); m->subject = (int)(campus_mix(w, 2u) % (unsigned)stu_subjects());
        int n = stu_names(), at = (int)(campus_mix(w, 3u) % (unsigned)n), sex = body(i)->look.sex_bias, want = sex > 560 ? 0 : sex < 440 ? 1 : 2; for (int e = 0; e < 2 * n; e++, at = (at + 1) % n) if (!(taken[at / 32] >> (at % 32) & 1u) && (want == 2 || (at & 1) == want || e >= n)) break;
        m->name = at; taken[at / 32] |= 1u << (at % 32);
    }
    for (int i = 0; i < CAMPUS_MINDS; i++) for (int j = 0; j < i; j++) { CampusMind *a = &O->mind[i], *b = &O->mind[j]; a->likes[j] = b->likes[i] = (unsigned char)stu_likes0(a->subject == b->subject || a->kind == b->kind, (int)(campus_mix(seed, (unsigned)(i * 64 + j)) % 100u)); }
}

/* ---- where to ------------------------------------------------------------------------------------------------------------------------------------------------------- */
static unsigned char g_used[CAMPUS_PLACES_MAX];      /* somebody is on it, or on their way to it */
static void used(void) { memset(g_used, 0, (size_t)PLACES); for (int k = 0; k < CAMPUS_FOLK; k++) { const CampusFolk *f = &O->folk[k]; if (f->state == CAMPUS_GONE || f->state == CAMPUS_DOWN) continue; if (f->place >= 0) g_used[f->place] = 1; if (f->goal >= 0) g_used[f->goal] = 1; if (f->fetch) g_used[f->fetch - 1] = 1; } }
static float trek(const CampusFolk *f, int h, int s, float u, float v, int to_h, int to_s) { return len(u - f->u, v - f->v) + (h == to_h ? 26.0f * (float)abs(s - to_s) : 20.0f * (float)((h < 0 ? 0 : abs(s)) + (to_h < 0 ? 0 : abs(to_s)))); }
static int find_place(int i, int act, int pal) {
    const CampusMind *m = &O->mind[i]; const CampusFolk *f = body(i), *w = pal >= 0 ? body(pal) : NULL; int best = -1, near_ = w ? (w->goal >= 0 ? w->goal : w->place) : -1; float top = -1e9f; used();
    for (int k = 0; k < PLACES; k++) {
        const CampusPlace *p = &P[k]; if (g_used[k]) continue; int like = stu_wants_place(act, p->kind, p->h, p->s); if (!like) continue;
        float s = 24.0f * (float)like - (m->has ? 1.9f : 0.62f) * trek(f, m->h, m->s, p->u, p->v, p->h, p->s) + (float)rnd(90);
        if (near_ >= 0 && P[near_].h == p->h && P[near_].s == p->s) { float d = len(P[near_].u - p->u, P[near_].v - p->v); if (d < 9.0f) s += 260.0f - 8.0f * d; }
        if (s > top) { top = s; best = k; }
    }
    return best;
}
/* counters, and where one queues before each */
#define COUNTERS 32
typedef struct { int place, n; float u[8], v[8]; } Counter;
static Counter g_counter[COUNTERS]; static int g_counters;
static void counters(void) {
    if (g_counters) return;
    for (int k = 0; k < PLACES && g_counters < COUNTERS; k++) {
        const CampusPlace *p = &P[k]; if (p->kind != CAMPUS_AT_COUNTER || !(stu_serves(STU_EAT, p->digit) || stu_serves(STU_COFFEE, p->digit))) continue;
        Counter *c = &g_counter[g_counters]; memset(c, 0, sizeof *c); c->place = k; float a = p->yaw * 0.0174533f, su = sinf(a), sv = cosf(a), du = su, dv = sv, u = p->u + su * 9.4f, v = p->v + sv * 9.4f;
        for (int e = 0; e < 8; e++) {      /* straight back from it; round to one side where there is no room; no longer than there is floor */
            int s, ci, cj, h = bigo_campus_in(u, v, p->y + 1.0f, &s, &ci, &cj), ok = h == p->h && bigo_campus_node_of(h, s, ci, cj) >= 0 && (!e || bigo_campus_looks(c->u[e - 1], c->v[e - 1], u, v, p->y));
            if (!ok) { if (!e || du != su || dv != sv) break; u -= du * 3.3f; v -= dv * 3.3f; du = sv; dv = -su; u += du * 3.3f; v += dv * 3.3f; e--; continue; }
            c->u[c->n] = u; c->v[c->n++] = v; u += du * 3.3f; v += dv * 3.3f;
        }
        if (c->n) g_counters++;
    }
}
static int you_queue(int c) { return O->shop && O->shop_place == g_counter[c].place && len(YOU->u - g_counter[c].u[0], YOU->v - g_counter[c].v[0]) < 4.5f; }
static int before(int c, int seq) { int n = you_queue(c); for (int k = 0; k < CAMPUS_MINDS; k++) { const CampusMind *m = &O->mind[k]; if (m->phase == STU_LINE && m->counter == c && m->seq < seq && body(k)->state != CAMPUS_GONE) n++; } return n; }
static int find_counter(int i, int act, int pal) {
    const CampusMind *m = &O->mind[i]; const CampusFolk *f = body(i); int best = -1; float top = -1e9f;
    for (int c = 0; c < g_counters; c++) {
        const CampusPlace *p = &P[g_counter[c].place]; if (!stu_serves(act, p->digit)) continue; int n = before(c, 0x7fffffff); if (n >= stu_line_most() || n >= g_counter[c].n) continue;
        float s = (float)(campus_mix(f->who, (unsigned)p->digit) % 110u) - 0.55f * trek(f, m->h, m->s, p->u, p->v, p->h, p->s) - 34.0f * (float)n + (float)rnd(70) + (pal >= 0 && O->mind[pal].counter == c && O->mind[pal].act == act ? 500.0f : 0.0f); if (s > top) { top = s; best = c; }
    }
    return best;
}
static int gate_of(int i) {      /* the way out they live nearest to */
    static const float AT[4][2] = { { 312, 600 }, { 24, 208 }, { 600, 416 }, { 208, 24 } }; for (int k = 0; k < 4; k++) { const float *a = AT[(body(i)->who + (unsigned)k) % 4u]; int n = bigo_campus_node(a[0], a[1], 0); if (n >= 0) return n; } return -1;
}

/* ---- making up their mind ---------------------------------------------------------------------------------------------------------------------------------------------- */
static void says(int i, int about) { CampusMind *m = &O->mind[i]; m->says = about; m->line = rnd(6); m->said_ms = MS(NOW); }
static unsigned slow(int i, int base) { const CampusHuman *h = &body(i)->hm; return (unsigned)stu_delay_ms(base, rnd(1000), h->fatigue, h->energy, h->mood); }
static void set_off(int i, int act, int place, int node) {
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); m->act = act; m->phase = STU_WAY; m->leg = STU_LEG_NEW; m->stairs = 0; m->place = place; m->node = place >= 0 ? P[place].node : node; m->since = NOW; m->leg_ms = NOW;
    f->goal = place; f->place = -1; f->state = CAMPUS_STANDS; f->n = f->at = 0; m->ready = NOW + slow(i, stu_trait(m->kind, 6));
}
static int is_free(int j) { const CampusMind *m = &O->mind[j]; const CampusFolk *f = body(j); if (f->state == CAMPUS_GONE || f->state == CAMPUS_DOWN || f->state == CAMPUS_RUNS || f->state == CAMPUS_COWERS || m->lift || m->act == STU_LECTURE || m->act == STU_HOME) return 0; return m->phase == STU_AT || (m->phase == STU_WAY && !m->has && m->leg <= STU_LEG_TO_LIFT); }
static int main_need(int act) { switch (act) { case STU_LECTURE: case STU_STUDY: return STU_BEHIND; case STU_EAT: return STU_HUNGRY; case STU_COFFEE: case STU_REST: return STU_TIRED; case STU_PLAY: case STU_DANCE: return STU_BORED; case STU_LOOK: case STU_SHELVES: return STU_CURIOUS; case STU_FRIEND: return STU_LONELY; default: return -1; } }
static int worst(const CampusMind *m) { int k = 0; for (int e = 1; e < STU_NEEDS; e++) if (m->need[e] > m->need[k]) k = e; return k; }
/* have they a lecture now, or soon? The minute it ends, or 0 */
static int lecture(int i, int *late) {
    const CampusMind *m = &O->mind[i]; int min_ = O->minute, in = min_ % 60, hour = in >= 47 ? min_ / 60 + 1 : min_ / 60; if (in > 24 && in < 47) return 0;
    if (!stu_class(m->kind, hour, (int)(campus_mix(body(i)->who, (unsigned)(O->day * 24 + hour) * 7u) % 100u))) return 0;
    if (late) *late = in > 1 && in <= 24; return hour * 60 + 50;
}
static int start(int i, int act, int pal) {      /* 0: there is nowhere to do that */
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); m->has = 0; f->late = 0; f->holds = HOLDS_NOTHING; m->counter = -1; m->served = 0; m->with = pal + 1;
    if (act == STU_EAT || act == STU_COFFEE) { int c = find_counter(i, act, pal); if (c < 0) return 0; const CampusPlace *p = &P[g_counter[c].place]; int n = clampi(before(c, 0x7fffffff), 0, g_counter[c].n - 1); int node = bigo_campus_node(g_counter[c].u[n], g_counter[c].v[n], p->y); if (node < 0) return 0; set_off(i, act, -1, node); m->counter = c; }
    else if (act == STU_STANDS) { m->act = act; m->phase = STU_AT; m->leg = STU_LEG_NEW; m->since = NOW; m->until = NOW + (unsigned)stu_long(act, rnd(1000)); f->state = CAMPUS_STANDS; f->goal = f->place = -1; if (rnd(10000) < stu_away_pct() * 3 * stu_trait(m->kind, 9)) { m->until = NOW + (unsigned)stu_away_ms(rnd(1000)); f->holds = HOLDS_PHONE; } }
    else if (act == STU_FRIEND) { if (pal < 0) return 0; int node = bigo_campus_node(body(pal)->u, body(pal)->v, body(pal)->y); if (node < 0) return 0; set_off(i, act, -1, node); }
    else if (act == STU_HOME) { int node = gate_of(i); if (node < 0) return 0; set_off(i, act, -1, node); }
    else { int k = find_place(i, act, pal); if (k < 0) return 0; set_off(i, act, k, -1); }
    if (act == STU_STUDY || act == STU_LECTURE || act == STU_SHELVES) f->holds = HOLDS_PAPERS;
    m->icon = act + 1; m->icon_ms = MS(NOW); return 1;
}
static void decide(int i) {
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); const int *n = m->need; int late = 0, best = STU_STANDS, top = -99999, pal = -1, draws = -1;
    m->was[2] = m->was[1]; m->was[1] = m->was[0]; m->was[0] = m->act; m->fails = 0; m->has = 0;
    if (!present(i, O->minute)) { start(i, STU_HOME, -1); return; }
    if (!campus_open(O->minute)) { if (!start(i, rnd(5) ? STU_STUDY : STU_SHELVES, -1)) start(i, STU_STANDS, -1); return; }      /* the owls */
    if (lecture(i, &late) && start(i, STU_LECTURE, -1)) { f->late = late; if (late) says(i, 12); return; }
    for (int j = 0; j < CAMPUS_MINDS; j++) if (j != i && is_free(j)) { int d = (int)trek(f, m->h, m->s, body(j)->u, body(j)->v, O->mind[j].h, O->mind[j].s), s = 2 * m->likes[j] - d + (O->mind[j].phase == STU_AT ? 40 : 0) + rnd(40); if (d < 190 && (pal < 0 || s > draws)) { draws = s; pal = j; } }
    for (int a = STU_STANDS; a <= STU_FRIEND; a++) {
        if (a == STU_LECTURE) continue; int s = stu_score(a, m->kind, n[0], n[1], n[2], n[3], n[4], n[5], O->minute, pal >= 0 ? m->likes[pal] : -1) + stu_noise(rnd(1000)); for (int e = 0; e < 3; e++) if (m->was[e] == a) s -= stu_repeat(); if (s > top) { top = s; best = a; }
    }
    if (!start(i, best, best == STU_FRIEND ? pal : -1)) { if (best != STU_LOOK && start(i, STU_LOOK, -1)) return; start(i, STU_STANDS, -1); return; }
    if (chance(34)) says(i, n[worst(m)] > 520 ? worst(m) : 13);
    /* does anybody come along? */
    if (best == STU_EAT || best == STU_COFFEE || best == STU_PLAY || best == STU_DANCE || best == STU_REST || best == STU_LOOK) for (int j = 0, asked = 0; j < CAMPUS_MINDS && asked < 2; j++) {
        CampusMind *q = &O->mind[j]; if (j == i || !is_free(j) || q->with || q->act == STU_FRIEND || fabsf(body(j)->y - f->y) > 2.0f || len(body(j)->u - f->u, body(j)->v - f->v) > 26.0f || lecture(j, NULL)) continue;
        int k = main_need(best); if (!chance(stu_joins(m->likes[j], k >= 0 ? q->need[k] : 0))) continue;
        asked++; if (start(j, best, i)) { m->with = j + 1; O->joined++; says(i, 6); O->mind[j].ready += 700u; }
    }
}
static void done(int i) { CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); f->hm.bored = 0; if (m->with && O->mind[m->with - 1].with == i + 1) O->mind[m->with - 1].with = 0; m->with = 0; decide(i); }

/* ---- on the way ------------------------------------------------------------------------------------------------------------------------------------------------------------ */
static int bank_near(int h, const CampusFolk *f) { int b = -1; float bd = 1e9f; for (int k = 0; k < CAMPUS_LIFTS; k++) { const CampusShaft *q = campus_shaft(k); if (q->h != h) continue; float d = len(q->u - f->u, q->v - f->v); if (d < bd) { bd = d; b = q->bank; } } return b; }
static int wait_spot(int bank, int s) {      /* somewhere before its gates */
    float u = 0, lo = 1e9f, hi = -1e9f, g = 1; int h = -1; for (int k = 0; k < CAMPUS_LIFTS; k++) { const CampusShaft *q = campus_shaft(k); if (q->bank != bank) continue; u = q->u; g = (float)q->gate; h = q->h; if (q->v < lo) lo = q->v; if (q->v > hi) hi = q->v; }
    for (int t = 0; t < 9 && h >= 0; t++) { float a = u + g * (t < 8 ? 10.6f + 3.2f * (float)rnd(3) : 9.5f), b = lo - 3.0f + (hi - lo + 6.0f) * (float)rnd(100) * 0.01f; int cs, ci, cj, ch = bigo_campus_in(a, b, CAMPUS_STOREY * (float)s + 1.0f, &cs, &ci, &cj); if (ch != h || cs != s) continue; int n = bigo_campus_node_of(ch, cs, ci, cj); if (n >= 0) return n; }
    return -1;
}
static int arrived(const CampusFolk *f, int node) { float u, v, y; if (node < 0) return 1; bigo_campus_node_at(node, &u, &v, &y); return len(u - f->u, v - f->v) < 3.2f && fabsf(y - f->y) < 2.0f; }
static int ways_open(void) { if (until(O->ways_ms)) return 0; O->ways_ms = NOW + 45u; return 1; }      /* one search at a time */
static void give_up(int i) { CampusMind *m = &O->mind[i]; if (++m->fails > 3) { body(i)->state = CAMPUS_GONE; m->phase = STU_AWAY; m->back = NOW + 9000u; m->lift = 0; return; } m->leg = STU_LEG_NEW; m->ready = NOW + 900u; m->stairs = 1; if (m->fails > 1) start(i, STU_STANDS, -1); }
static void new_leg(int i) {
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); if (arrived(f, m->node)) { m->leg = STU_LEG_WALK; f->n = f->at = 0; f->state = CAMPUS_WALKS; return; } if (!ways_open()) return;
    float u, v, y; bigo_campus_node_at(m->node, &u, &v, &y); int ds, dh = bigo_campus_in(u, v, y + 1.0f, &ds, NULL, NULL), at = -1, from = 0, to = 0; if (dh < 0) ds = 0;
    if (!m->stairs) { if (m->h >= 0 && dh == m->h && ds != m->s) { at = m->h; from = m->s; to = ds; } else if (m->h >= 0 && dh != m->h && m->s > 0) { at = m->h; from = m->s; to = 0; } else if (dh >= 0 && dh != m->h && ds > 0) { at = dh; from = 0; to = ds; } }
    if (at >= 0 && from >= 0 && to >= 0) {
        int b = bank_near(at, at == m->h ? f : &(CampusFolk){ .u = u, .v = v }); if (b >= 0 && chance(stu_lift_pct(m->kind, abs(to - from), m->need[STU_TIRED], to < from))) { int n = wait_spot(b, from); if (n >= 0 && (arrived(f, n) || campus_sent(f, n))) { m->bank = b; m->from = from; m->to = to; if (arrived(f, n)) { f->n = f->at = 0; f->state = CAMPUS_WALKS; } m->leg = STU_LEG_TO_LIFT; m->leg_ms = NOW; return; } }
        m->stairs = 1;      /* then it is the stairs, all the way */
    }
    if (campus_sent(f, m->node)) { m->leg = STU_LEG_WALK; m->leg_ms = NOW; } else give_up(i);
}
static void through_gate(CampusFolk *f, const CampusShaft *q, int out, int slot) {      /* straight across its sill */
    float g = (float)q->gate; static const float SPOT[4][2] = { { -1.5f, -1.7f }, { -1.5f, 1.7f }, { 1.1f, -1.7f }, { 1.1f, 1.7f } }; f->at = 0; f->n = 2; f->state = CAMPUS_WALKS; f->wait_ms = 0;
    f->way[0][0] = q->u + g * 8.4f; f->way[0][1] = q->v; f->way[1][0] = out ? q->u + g * 11.5f : q->u + g * SPOT[slot & 3][0]; f->way[1][1] = out ? q->v + (float)(rnd(50) - 25) * 0.1f : q->v + SPOT[slot & 3][1]; f->way[0][2] = f->way[1][2] = f->y;
    if (out) { f->way[0][0] = q->u + g * 6.0f; }
}
static int slot_in(int k) { for (int s = 0; s < 4; s++) { int is = 0; for (int j = 0; j < CAMPUS_MINDS; j++) is |= O->mind[j].lift == k + 1 && O->mind[j].served == (unsigned)s; if (!is) return s; } return 0; }
static int riders_of(int k) { int n = 0; for (int j = 0; j < CAMPUS_MINDS; j++) n += O->mind[j].lift == k + 1; return n; }
void campus_minds_lifts(BigoCampusLife *o, const CampusYou *y, int riders[CAMPUS_LIFTS], int moving[CAMPUS_LIFTS], unsigned now) {
    O = o; YOU = y; NOW = now; int to[CAMPUS_LIFTS]; for (int k = 0; k < CAMPUS_LIFTS; k++) to[k] = -1;
    if (!o->minds_on) return;
    for (int i = 0; i < CAMPUS_MINDS; i++) {
        const CampusMind *m = &o->mind[i]; if (!m->lift) continue; int k = m->lift - 1; riders[k]++; if (m->leg == STU_LEG_IN || m->leg == STU_LEG_OUT) moving[k]++;
        if (m->leg == STU_LEG_RIDE && (to[k] < 0 || abs(m->to - o->lift[k].at) < abs(to[k] - o->lift[k].at))) to[k] = m->to;
    }
    for (int k = 0; k < CAMPUS_LIFTS; k++) {      /* somebody in it has pressed something */
        CampusLift *l = &o->lift[k]; if (moving[k]) l->left_ms = now; if (to[k] < 0 || moving[k] || l->at < 0 || l->to != l->at || l->open < 0.95f || to[k] == l->at) continue;
        if (now - l->left_ms > (unsigned)stu_lift_dwell_ms(o->riding == k + 1)) l->to = to[k];
    }
    for (int i = 0; i < CAMPUS_MINDS; i++) {      /* and whoever waits calls one */
        const CampusMind *m = &o->mind[i]; if (m->phase == STU_AWAY || m->leg != STU_LEG_WAIT || body(i)->state != CAMPUS_STANDS) continue; int comes = 0, best = -1; float bd = 1e9f;
        for (int k = 0; k < CAMPUS_LIFTS; k++) { const CampusShaft *q = campus_shaft(k); const CampusLift *l = &o->lift[k]; if (q->bank != m->bank) continue; if (l->to == m->from && riders[k] < stu_lift_room()) comes = 1; float d = fabsf(l->y - CAMPUS_STOREY * (float)m->from); if (l->at >= 0 && l->to == l->at && !riders[k] && !moving[k] && o->riding != k + 1 && d < bd) { bd = d; best = k; } }
        if (!comes && best >= 0) o->lift[best].to = m->from;
    }
}
static void travel(int i) {
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); int still = until(f->hm.still_ms); float pace = f->pace * 0.01f * (float)stu_pace_pct(m->kind, f->hm.fatigue, f->hm.mood) * (f->late ? 1.75f : m->has ? 0.8f : 1.0f);
    switch (m->leg) {
    case STU_LEG_NEW: f->state = CAMPUS_STANDS; if (!until(m->ready)) new_leg(i); return;
    case STU_LEG_WALK: case STU_LEG_TO_LIFT: {
        f->state = CAMPUS_WALKS; if (still && !f->late) return; float du = YOU->u - f->u, dv = YOU->v - f->v, d = to_you(f), a = f->yaw * 0.0174533f;
        if (d < 3.4f && fabsf(f->side) < 0.5f && du * sinf(a) + dv * cosf(a) > 0.5f) { if (!f->wait_ms) f->wait_ms = MS(NOW); if (NOW - f->wait_ms < 1500u) { f->hm.at = -1; f->hm.till_ms = MS(NOW + 400u); return; } } else if (d > 7.0f) f->wait_ms = 0;
        if (!campus_walks(f, pace, DT)) return;
        if (m->leg == STU_LEG_TO_LIFT) { m->leg = STU_LEG_WAIT; m->leg_ms = NOW; m->soon = NOW + (unsigned)stu_lift_patience_ms(rnd(1000)); f->state = CAMPUS_STANDS; if (chance(20) && f->holds == HOLDS_NOTHING) f->holds = HOLDS_PHONE; return; }
        if (!arrived(f, m->node)) { if (NOW - m->leg_ms > 600u) { m->leg = STU_LEG_NEW; m->ready = NOW; } return; }      /* it was too long for one go */
        m->leg = STU_LEG_NEW; m->phase = STU_AT; m->until = 0; return; }
    case STU_LEG_WAIT: {
        int near_ = -1; float bd = 1e9f; f->state = CAMPUS_STANDS; for (int k = 0; k < CAMPUS_LIFTS; k++) { const CampusShaft *q = campus_shaft(k); if (q->bank != m->bank) continue; const CampusLift *l = &O->lift[k]; float d = fabsf(q->v - f->v); if (l->at == m->from && l->to == l->at && l->open > 0.9f && riders_of(k) + (O->riding == k + 1) < stu_lift_room() && d < bd) { bd = d; near_ = k; } }
        { int w = near_; if (w < 0) for (int k = 0; k < CAMPUS_LIFTS; k++) if (campus_shaft(k)->bank == m->bank && (w < 0 || fabsf(campus_shaft(k)->v - f->v) < fabsf(campus_shaft(w)->v - f->v))) w = k; if (w >= 0) campus_turns(f, facing(campus_shaft(w)->u - f->u, campus_shaft(w)->v - f->v), DT); }
        if (near_ >= 0 && NOW - m->leg_ms > 350u) { m->served = (unsigned)slot_in(near_); m->lift = near_ + 1; m->leg = STU_LEG_IN; m->leg_ms = NOW; if (f->holds == HOLDS_PHONE) f->holds = HOLDS_NOTHING; through_gate(f, campus_shaft(near_), 0, (int)m->served); return; }
        if (!until(m->soon)) { m->stairs = 1; m->leg = STU_LEG_NEW; m->ready = NOW; if (f->holds == HOLDS_PHONE) f->holds = HOLDS_NOTHING; }
        return; }
    case STU_LEG_IN: case STU_LEG_OUT: {
        if (!campus_walks(f, 11.0f, DT) && NOW - m->leg_ms < 5000u) return;
        if (m->leg == STU_LEG_IN) { m->leg = STU_LEG_RIDE; m->leg_ms = NOW; f->u = f->way[1][0]; f->v = f->way[1][1]; f->state = CAMPUS_STANDS; f->n = f->at = 0; if (chance(45)) says(i, 8); return; }
        m->lift = 0; m->served = 0; m->leg = STU_LEG_NEW; m->ready = NOW; f->state = CAMPUS_STANDS; O->lifted++; return; }
    case STU_LEG_RIDE: {
        const CampusShaft *q = campus_shaft(m->lift - 1); const CampusLift *l = &O->lift[m->lift - 1]; f->state = CAMPUS_STANDS; f->y = l->y; campus_turns(f, q->gate > 0 ? 90.0f : -90.0f, DT);
        if (l->at == m->to && l->open > 0.9f) { f->y = CAMPUS_STOREY * (float)m->to; m->leg = STU_LEG_OUT; m->leg_ms = NOW; through_gate(f, q, 1, 0); }
        return; }
    default: m->leg = STU_LEG_NEW;
    }
}

/* ---- and there --------------------------------------------------------------------------------------------------------------------------------------------------------------- */
static void sits(int i, int place) { CampusFolk *f = body(i); const CampusPlace *p = &P[place]; f->state = CAMPUS_STAYS; f->place = place; f->goal = -1; f->u = p->u; f->v = p->v; f->y = p->y; f->side = 0; f->since_ms = NOW; }
static int watched(float u, float v, float y) { float du = u - YOU->u, dv = v - YOU->v, d = len(du, dv); return fabsf(y - YOU->y) < 20.0f && (d < 12.0f || (d < 130.0f && du * YOU->fu + dv * YOU->fv > 0.25f * d)); }      /* nobody comes out of nothing, or goes there, before your eyes */
static void arrive(int i) {      /* they have got to where they were going */
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); m->since = NOW; f->late = 0;
    if (m->act == STU_HOME) { if (watched(f->u, f->v, f->y)) { f->state = CAMPUS_STANDS; f->holds = HOLDS_PHONE; m->until = NOW + 2500u; return; } f->state = CAMPUS_GONE; m->phase = STU_AWAY; m->back = NOW + 60000u; return; }      /* (waiting for whoever picks them up) */
    if ((m->act == STU_EAT || m->act == STU_COFFEE) && !m->has) { m->phase = STU_LINE; m->seq = ++O->line_seq; m->served = 0; f->state = CAMPUS_STANDS; if (before(m->counter, m->seq) && chance(40)) says(i, 9); return; }
    if (m->act == STU_FRIEND) { m->phase = STU_TALK; m->turns = -1; return; }
    if (m->place < 0) { f->state = CAMPUS_STANDS; m->until = NOW + (unsigned)stu_long(m->has ? m->act : STU_STANDS, rnd(1000)); return; }
    f->goal = -1; used(); if (g_used[m->place]) { int k = find_place(i, m->act, m->with - 1); if (k >= 0) set_off(i, m->act, k, -1); else start(i, STU_STANDS, -1); return; }      /* somebody was quicker */
    sits(i, m->place); if (m->has) f->holds = m->act == STU_EAT ? HOLDS_FOOD : HOLDS_CUP; else if (m->act == STU_REST) f->holds = chance(35) ? HOLDS_PHONE : HOLDS_NOTHING; else if (m->act == STU_PLAY || m->act == STU_DANCE || m->act == STU_LOOK) f->holds = HOLDS_NOTHING;
    m->until = m->act == STU_LECTURE ? NOW + 1000u * (unsigned)clampi(lecture(i, NULL) ? lecture(i, NULL) - O->minute : 20, 4, 70) : NOW + (unsigned)stu_long(m->act, rnd(1000)); if (m->act == STU_LECTURE) O->lectures++;
}
static void queue(int i) {
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); const Counter *c = &g_counter[m->counter]; const CampusPlace *p = &P[c->place]; int n = clampi(before(m->counter, m->seq), 0, c->n - 1); float u = c->u[n], v = c->v[n], d = len(u - f->u, v - f->v);
    if (d > 0.7f) { f->state = CAMPUS_WALKS; if (f->at >= f->n || f->way[f->n - 1][0] != u || f->way[f->n - 1][1] != v) { f->n = 1; f->at = 0; f->way[0][0] = u; f->way[0][1] = v; f->way[0][2] = p->y; } campus_walks(f, 7.5f, DT); m->served = 0; return; }
    f->state = CAMPUS_STANDS; f->n = f->at = 0; campus_turns(f, n ? facing(c->u[n - 1] - f->u, c->v[n - 1] - f->v) : facing(p->u - f->u, p->v - f->v), DT);
    if (n == 0 && !you_queue(m->counter)) {
        if (!m->served) { m->served = MS(NOW + (unsigned)stu_serve_ms(rnd(1000))); if (f->holds == HOLDS_PHONE) f->holds = HOLDS_NOTHING; }
        for (int k = 0; k < CAMPUS_EXTRAS; k++) if (O->folk[k].state == CAMPUS_STAYS && O->folk[k].place == c->place && NOW / 1700u % 2u) O->folk[k].greet_ms = MS(NOW);
        if (until(m->served)) return;
        m->has = 1; m->served = 0; f->holds = m->act == STU_EAT ? HOLDS_TRAY : HOLDS_CUP; O->ate++; int k = find_place(i, m->act, m->with - 1); if (k >= 0) set_off(i, m->act, k, -1); else { m->phase = STU_AT; m->place = -1; m->until = NOW + (unsigned)stu_long(m->act, rnd(1000)); m->since = NOW; } m->ready = NOW + 300u;
    } else if (f->holds == HOLDS_NOTHING && !rnd(900)) f->holds = HOLDS_PHONE;
    if (NOW - m->since > 75000u) done(i);
}
static void fond(int i, int j) { CampusMind *a = &O->mind[i], *b = &O->mind[j]; a->likes[j] = (unsigned char)clampi(stu_warmer(a->likes[j], 4 + rnd(5)), 0, 100); b->likes[i] = (unsigned char)clampi(stu_warmer(b->likes[i], 4 + rnd(5)), 0, 100); }
static void talk(int i) {      /* with whoever they came to see */
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); int j = m->with - 1; if (j < 0) { done(i); return; } CampusMind *q = &O->mind[j]; CampusFolk *g = body(j); float d = len(g->u - f->u, g->v - f->v);
    if (m->turns < 0) {      /* just come */
        if (!is_free(j) || fabsf(g->y - f->y) > 2.0f || d > 13.0f) { if (is_free(j) && ++m->fails < 4) { m->phase = STU_WAY; m->leg = STU_LEG_NEW; m->ready = NOW + 200u; m->node = bigo_campus_node(g->u, g->v, g->y); return; } done(i); return; }      /* they have gone on */
        m->turns = stu_turns(m->likes[j], rnd(100)); m->until = NOW + (unsigned)campus_word_ms(); f->wave_ms = MS(NOW); says(i, 6); O->talked++;
        if (g->state == CAMPUS_STAYS) { used(); int at = -1; float bd = 8.5f; for (int k = 0; k < PLACES; k++) if (!g_used[k] && P[k].sit && P[k].h == P[g->place].h && P[k].s == P[g->place].s && P[k].kind != CAMPUS_AT_HALL) { float e = len(P[k].u - g->u, P[k].v - g->v); if (e < bd) { bd = e; at = k; } } if (at >= 0) sits(i, at); }      /* and sits down by them */
        else { q->phase = STU_TALK; q->turns = 99; q->with = i + 1; g->state = CAMPUS_STANDS; }
        if (f->state != CAMPUS_STAYS) { f->state = CAMPUS_STANDS; f->n = f->at = 0; }
        return;
    }
    if (q->phase == STU_AWAY || g->state == CAMPUS_GONE || g->state == CAMPUS_DOWN || (g->state == CAMPUS_WALKS && d > 9.0f) || fabsf(g->y - f->y) > 2.0f) m->turns = 0;
    if (f->state == CAMPUS_STANDS) { campus_turns(f, facing(g->u - f->u, g->v - f->v), DT); if (d < 2.6f) { f->u -= (g->u - f->u) / (d + 0.01f) * DT * 1.5f; f->v -= (g->v - f->v) / (d + 0.01f) * DT * 1.5f; } }
    if (!until(m->until)) { m->until = NOW + (unsigned)campus_word_ms(); if (m->turns < 90) { m->turns--; if (m->turns > 0 && chance(50)) says(m->turns & 1 ? i : j, chance(60) ? worst(m->turns & 1 ? m : q) : 6); } }
    if (m->turns < 90 && m->turns <= 0) { fond(i, j); m->need[STU_LONELY] = clampi(m->need[STU_LONELY] - 320, 0, 1000); q->need[STU_LONELY] = clampi(q->need[STU_LONELY] - 320, 0, 1000); f->wave_ms = chance(40) ? MS(NOW) : 0; if (q->phase == STU_TALK) { q->with = 0; decide(j); } m->with = 0; done(i); }
    else if (m->turns >= 90 && (q->phase != STU_TALK || q->with != i + 1)) { m->with = 0; decide(i); }
}
static void at_it(int i) {
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); if (!m->until || (m->act == STU_HOME && !until(m->until))) { arrive(i); return; } const CampusPlace *p = f->state == CAMPUS_STAYS && f->place >= 0 ? &P[f->place] : NULL;
    if (p && p->kind == CAMPUS_AT_FLOOR) campus_turns(f, p->yaw + 80.0f * sinf((float)NOW * 0.0012f + (float)(f->who % 7u)), DT); else if (p) campus_turns(f, p->yaw, DT);
    int k = main_need(m->act), late = 0; if (m->act == STU_PLAY && NOW - m->since > 6000u && (NOW - m->since) % 9000u < (unsigned)(DT * 1000.0f) + 1u) { if (rnd(5) < 2) { f->cheer_ms = MS(NOW); says(i, 11); } else if (rnd(2)) says(i, 10); }
    if (m->act != STU_LECTURE && m->act != STU_HOME && lecture(i, &late) && NOW - m->since > 4000u && !(m->act == STU_EAT && m->need[STU_HUNGRY] > 500 && !late)) { done(i); return; }      /* it is nearly time */
    if (!present(i, O->minute) && m->act != STU_HOME) { done(i); return; }
    if (until(m->until) && !(k >= 0 && m->act != STU_LECTURE && m->need[k] <= 25 && NOW - m->since > 9000u)) return;
    if (m->act == STU_PLAY) O->played++; if (m->act == STU_DANCE) O->danced++; done(i);
}
/* whoever is by them: they take turns, as everybody here does */
static void chat(int i, float *look) {
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); int with = -1; float bd = 7.4f; if (m->act == STU_LECTURE || m->act == STU_STUDY || m->act == STU_DANCE || m->act == STU_PLAY) bd = m->act == STU_PLAY && m->with ? 9.0f : 0;
    if (m->phase == STU_TALK && m->with) with = CAMPUS_EXTRAS + m->with - 1; else if (f->state == CAMPUS_STAYS) for (int k = 0; k < CAMPUS_FOLK; k++) { const CampusFolk *q = &O->folk[k]; if (q == f || q->state != CAMPUS_STAYS || fabsf(q->y - f->y) > 1.5f) continue; float d = len(q->u - f->u, q->v - f->v); if (d < bd) { bd = d; with = k; } }
    if (with < 0) return; int me = CAMPUS_EXTRAS + i; const CampusFolk *g = &O->folk[with]; unsigned lo = (unsigned)(me < with ? me : with), t = NOW / (unsigned)campus_word_ms();
    f->speaks = ((t + lo) & 1u) == (me < with ? 0u : 1u) && campus_mix(f->who, t / 5u) % 100u < 74u; *look = campus_wrap(facing(g->u - f->u, g->v - f->v) - f->yaw);
    if (!until(m->second) && with >= CAMPUS_EXTRAS) { m->need[STU_LONELY] = clampi(m->need[STU_LONELY] - 9, 0, 1000); if (!rnd(40)) fond(i, with - CAMPUS_EXTRAS); }
}
static void every_second(int i) {
    CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); int feeds = m->phase == STU_AT && m->until && (m->act != STU_EAT || m->has) ? m->act : m->phase == STU_TALK ? STU_FRIEND : -1;
    for (int k = 0; k < STU_NEEDS; k++) { m->left[k] += stu_grow(m->kind, k) + (feeds >= 0 ? stu_feeds(feeds, k) : 0); int by = m->left[k] / 100; m->left[k] -= by * 100; m->need[k] = clampi(m->need[k] + by, 0, 1000); }
    f->hm.fatigue = clampi(f->hm.fatigue + (f->state == CAMPUS_WALKS ? 3 : f->state == CAMPUS_STAYS ? -6 : 0), 0, 1000);
    if (f->hm.mood == MOOD_STARTLED) f->hm.mood = MOOD_NERVOUS;
    /* and there you are */
    if (!m->hailed && to_you(f) < 13.0f && (f->state == CAMPUS_STANDS || f->state == CAMPUS_WALKS) && !m->lift && m->phase != STU_TALK && fabsf(campus_wrap(facing(YOU->u - f->u, YOU->v - f->v) - f->yaw)) < 70.0f && rnd(1000) < stu_you_pct() * stu_trait(m->kind, 11) / 10) { m->hailed = MS(NOW); f->wave_ms = MS(NOW); f->hm.at = -1; f->hm.till_ms = MS(NOW + 1800u); says(i, 7); }
    if (m->hailed && to_you(f) > 90.0f) m->hailed = 0;
    if (m->phase == STU_WAY && m->leg == STU_LEG_WALK && rnd(1000) < stu_trait(m->kind, 8) && !f->late && !m->has && m->act != STU_HOME && m->act != STU_LECTURE && NOW - m->since > 3000u && !m->with) { f->hm.still_ms = MS(NOW + 900u); done(i); }      /* they think better of it */
    if (m->phase == STU_WAY && m->act == STU_FRIEND && !m->lift && m->with) {      /* who will not stand still: after them, for a while */
        int j = m->with - 1; if (NOW - m->since > 34000u || !is_free(j)) { m->with = 0; done(i); return; }
        float u, v, y; bigo_campus_node_at(m->node < 0 ? 0 : m->node, &u, &v, &y); if (m->leg == STU_LEG_WALK && (fabsf(body(j)->y - y) > 2.0f || len(body(j)->u - u, body(j)->v - v) > 12.0f)) { int n = bigo_campus_node(body(j)->u, body(j)->v, body(j)->y); if (n >= 0) { m->node = n; m->leg = STU_LEG_NEW; m->ready = NOW; } }
        if (body(j)->state != CAMPUS_GONE && m->h == O->mind[j].h && fabsf(body(j)->y - f->y) < 2.0f && len(body(j)->u - f->u, body(j)->v - f->v) < 7.0f) { m->leg = STU_LEG_NEW; m->phase = STU_TALK; m->turns = -1; m->since = NOW; return; }
    }
    if (m->phase == STU_WAY && m->act == STU_LECTURE && !m->lift && O->minute % 60 > 27 && O->minute % 60 < 46) { done(i); return; }      /* there is late, and there is not going */
    if (m->phase == STU_WAY && m->act != STU_LECTURE && m->act != STU_HOME && !m->has && !m->lift && m->leg != STU_LEG_NEW && lecture(i, NULL)) done(i);
}

/* ---- all of them ---------------------------------------------------------------------------------------------------------------------------------------------------------------- */
static void begin(unsigned seed) {      /* you have just come: everybody is in the middle of something */
    if (!O->enrolled) enrol(seed);
    O->minds_on = 1; O->minds_minute = O->minute; for (int i = 0; i < CAMPUS_MINDS; i++) { body(i)->state = CAMPUS_GONE; body(i)->place = body(i)->goal = -1; O->mind[i].phase = STU_AWAY; O->mind[i].lift = O->mind[i].with = 0; O->mind[i].back = NOW + 1000u * (unsigned)rnd(60); }
    for (int i = 0; i < CAMPUS_MINDS; i++) {
        CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); if (!present(i, O->minute)) continue; for (int k = 0; k < STU_NEEDS; k++) m->need[k] = stu_start(k, rnd(1000));
        int from = gate_of(i); if (from < 0) continue; f->hp = 60; f->state = CAMPUS_STANDS; f->yaw = (float)rnd(360); f->n = f->at = 0;
        { int k = rnd(PLACES); for (int t = 0; t < 30 && (P[k].h == CAMPUS_HELIX && P[k].s < 0); t++) k = rnd(PLACES); f->u = P[k].u; f->v = P[k].v; f->y = P[k].y; m->h = P[k].h; m->s = P[k].s; }      /* somewhere or other */
        m->act = STU_STANDS; decide(i); if (m->phase != STU_WAY || m->act == STU_HOME || rnd(100) < 30) continue;
        float u, v, y; bigo_campus_node_at(m->node, &u, &v, &y); f->u = u; f->v = v; f->y = y; if ((m->act == STU_EAT || m->act == STU_COFFEE) && rnd(3)) { int k; m->has = 1; k = find_place(i, m->act, m->with - 1); if (k < 0) continue; m->place = k; }
        if (m->act == STU_FRIEND) continue; m->phase = STU_AT; m->leg = STU_LEG_NEW; arrive(i); if (m->phase == STU_AT && f->state == CAMPUS_STAYS) m->until = NOW + (m->until - NOW) * (unsigned)(20 + rnd(80)) / 100u;
    }
}
void campus_minds_tick(BigoRun *r, const CampusYou *y, unsigned now, float dt) {
    O = &r->campus; YOU = y; NOW = now; DT = dt > 0.1f ? 0.1f : dt; PLACES = bigo_campus_places(&P); counters();
    if (O->alone) { for (int i = 0; i < CAMPUS_MINDS; i++) { body(i)->state = CAMPUS_GONE; O->mind[i].lift = 0; O->mind[i].phase = STU_AWAY; } O->minds_on = 0; return; }
    int jump = (O->minute - O->minds_minute + 1440) % 1440; if (!O->mrng) O->mrng = r->campus.rng ^ 0x5EEDu; if (!O->minds_on || (jump > 20 && jump < 1420)) begin(r->campus.rng ? r->seed : 1u); O->minds_minute = O->minute;      /* (or you have slept) */
    for (int i = 0; i < CAMPUS_MINDS; i++) {
        CampusMind *m = &O->mind[i]; CampusFolk *f = body(i); float look = 0;
        if (f->state == CAMPUS_DOWN) { m->phase = STU_AWAY; m->lift = 0; m->back = NOW + 400000u; continue; }
        if (f->state == CAMPUS_GONE) {      /* at home, or wherever one is when one is not here */
            if (m->phase != STU_AWAY) { m->phase = STU_AWAY; m->back = NOW + 15000u + (unsigned)rnd(20000); } m->lift = 0; f->place = f->goal = -1; if (until(m->back) || until(O->alarm_ms) || !present(i, O->minute)) continue;
            int n = gate_of(i); if (n < 0) continue; CitizenAvatar look_ = f->look; unsigned who = f->who; campus_born(f, who, CAMPUS_STUDENT, NOW); f->look = look_; bigo_campus_node_at(n, &f->u, &f->v, &f->y); if (watched(f->u, f->v, f->y)) { f->state = CAMPUS_GONE; m->back = NOW + 2000u; continue; } f->state = CAMPUS_STANDS; f->holds = HOLDS_NOTHING; f->yaw = facing(312.0f - f->u, 312.0f - f->v); m->h = -1; m->s = 0; m->act = STU_HOME;
            for (int k = 0; k < STU_NEEDS; k++) m->need[k] = stu_start(k, rnd(700)); m->need[STU_TIRED] = rnd(300); m->with = 0; decide(i); continue;
        }
        if (m->lift && m->leg != STU_LEG_OUT && m->leg != STU_LEG_IN) m->s = (int)floorf((f->y + 1.5f) / CAMPUS_STOREY); else m->h = bigo_campus_in(f->u, f->v, f->y + 1.0f, &m->s, NULL, NULL); if (m->h < 0) m->s = 0;
        f->hid = !campus_seen_from(YOU, m->h, m->s) && !(m->h >= 0 && m->h == YOU->h && len(f->u - YOU->u, f->v - YOU->v) < 40.0f);
        if (f->state == CAMPUS_RUNS || f->state == CAMPUS_COWERS) {      /* not now */
            f->hm.mood = MOOD_STARTLED; f->hm.mood_ms = MS(NOW + 9000u); f->holds = HOLDS_NOTHING; m->has = 0; m->with = 0; m->phase = STU_WAY; f->speaks = 0;
            if (f->state == CAMPUS_RUNS) { if (campus_walks(f, (float)campus_run_cu((int)(f->who / 100u % 100u)) * 0.01f, DT)) { f->state = CAMPUS_COWERS; f->until_ms = NOW + 9000u; } } else if (!until(f->until_ms) && !until(O->alarm_ms)) { f->hm.mood = MOOD_NERVOUS; decide(i); }
            continue;
        }
        f->speaks = 0; campus_human(O, f, YOU, stu_trait(m->kind, 11), stu_trait(m->kind, 9), &look, NOW); if (!until(m->second)) every_second(i);
        switch (m->phase) { case STU_WAY: travel(i); break; case STU_LINE: queue(i); break; case STU_AT: at_it(i); break; case STU_TALK: talk(i); break; default: decide(i); }
        if (f->state == CAMPUS_GONE) continue;
        chat(i, &look); if (!until(m->second)) m->second = MS(NOW + 1000u);
        if (f->holds == HOLDS_PHONE && f->state != CAMPUS_WALKS) look *= 0.15f;
        if (fabsf(look) > 110.0f) look = 0; look = look > 62 ? 62 : look < -62 ? -62 : look; { float k = DT * 6.0f; f->turn += (look - f->turn) * (k > 1 ? 1 : k); }
    }
}

/* ---- for whoever watches -------------------------------------------------------------------------------------------------------------------------------------------------------------- */
int bigo_campus_gaze(const BigoCampusLife *o, float u, float v, float y, float fu, float fv) {
    int at = 0; float best = 0.955f; if (!o->on || !o->minds_on) return 0;
    for (int i = 0; i < CAMPUS_MINDS; i++) { const CampusFolk *f = &o->folk[CAMPUS_EXTRAS + i]; if (f->state == CAMPUS_GONE || f->state == CAMPUS_DOWN || f->hid || fabsf(f->y - y) > 4.0f) continue; float a = f->yaw * 0.0174533f, du = f->u + f->side * cosf(a) - u, dv = f->v - f->side * sinf(a) - v, d = len(du, dv); if (d > 19.0f || d < 0.5f) continue; float c = (du * fu + dv * fv) / (d * (len(fu, fv) + 1e-5f)); if (c > best && bigo_campus_looks(u, v, f->u, f->v, y) && !bigo_campus_hides(u, v, f->u, f->v, y, 0)) { best = c; at = i + 1; } }
    return at;
}
const char *bigo_campus_doing(const BigoCampusLife *o, int i) { const CampusMind *m = &o->mind[i]; return stu_doing(m->phase == STU_TALK ? STU_FRIEND : m->act, m->phase == STU_LINE ? 2 : m->phase == STU_WAY ? (m->has ? 3 : 0) : 1); }
const char *bigo_campus_says(const BigoCampusLife *o, int i, unsigned now) { const CampusMind *m = &o->mind[i]; return m->said_ms && now - m->said_ms < 4200u ? stu_says(m->says, m->line) : NULL; }
