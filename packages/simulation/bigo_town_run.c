/* bigo_town_run.c -- see bigo_town_run.h. What bigo_town.c decides, walked about the streets of the second island; and you among them. */
#include "bigo_run.h"
#include "bigo_cozy_host.h"
#include "../common/shared_movement.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* PARENA: bigo_town_rules.c, bigo_town_words.c */
int town_good(int); int town_plot(int, int); int town_plots(void); int town_house(int); int town_mood_level(int); int town_chapter_at(int); int town_site_of(int); int town_event_worth(int);
char *town_greet(int, int); char *town_opinion(int, int); char *town_work_says(int); char *town_short_says(int); char *town_tells(int); char *town_wants_says(int); char *town_given_says(int); char *town_stays_says(int); char *town_chat(int); char *town_seen(int); char *town_hello(int); char *town_trade_name(int);
char *snug_good_name(int);

#define DEG 57.29578f
static float len(float x, float z) { return sqrtf(x * x + z * z); }
static unsigned mix(unsigned h, unsigned k) { h ^= k * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16); }
static float wrap(float a) { a = fmodf(a, 360.0f); return a > 180.0f ? a - 360.0f : a < -180.0f ? a + 360.0f : a; }
int bigo_town_of_good(int g) { for (int k = 0; k < TOWN_GOODS; k++) if (town_good(k) == g) return k; return -1; }
float bigo_town_run_floor(const BigoCity *city, const BigoIsle *q, float x, float z) { if (fabsf(x - q->pad[0].x + 24.0f) < 4.5f && fabsf(z - q->pad[0].z - 14.0f) < 3.5f) return q->pad[0].y + 1.1f; if (bigo_isle_indoors(city, q, x, z)) return q->pad[0].y + 0.3f; return bigo_cozy_floor(city, q, x, z); }

/* ---- where somebody stands, for what they are at ------------------------------------------------------------------------------------------------------ */
typedef struct { int line; float u, tail[2][2]; int nt; float face; int in, hid; } Spot;      /* line: which street, -1..1 (v = 70 times that); u: where one leaves it; tail: from there on, the last of it the place itself. face: degrees, 999 as it comes */
static Spot where(const BigoTown *t, const BigoIsle *q, int i) {
    const TownFolk *f = &t->of[i]; const unsigned h = mix((unsigned)f->serial, 91u); const float a = (float)(h % 628u) * 0.01f, e = (float)(h >> 12 & 63u) / 63.0f; Spot s; memset(&s, 0, sizeof s); s.face = 999.0f; const int at = f->site;
    #define TAIL(U, V) do { s.tail[s.nt][0] = (U); s.tail[s.nt++][1] = (V); } while (0)
    if (at >= 0 && at < TOWN_PLOTS) {
        const float pu = (float)town_plot(at, 0), pv = (float)town_plot(at, 1), out = town_plot(at, 2) == 2 ? 1.0f : -1.0f; s.line = at < 16 ? 0 : pv > 0 ? 1 : -1; s.u = pu; const int two = f->plot == at && t->plot[at].owner != f->serial; const int house = t->plot[at].state == 2;
        if (f->act == TA_BUILD) { TAIL(pu + (h & 1u ? 9.6f : -9.6f) + (e - 0.5f), pv + out * 8.6f); TAIL(pu + (h & 1u ? 9.6f : -9.6f), pv + out * (-5.0f + 9.0f * e)); s.face = h & 1u ? -90.0f : 90.0f; return s; }
        if (f->act == TA_WORK || !house) { TAIL(pu + (two ? -4.4f : 4.4f), pv + out * 9.6f); s.face = out > 0 ? 0.0f : 180.0f; return s; }      /* before the door, where it is light */
        TAIL(pu, pv + out * 8.4f); if (f->act == TA_SLEEP) { TAIL(pu + (two ? -2.9f : -5.4f), pv - out * 2.6f + 1.35f); s.face = 0.0f; } else { TAIL(pu + (two ? 2.2f : 4.4f) + e, pv - out * (1.0f + 2.0f * e)); } s.in = 1; return s;
    }
    switch (at) {
    case TS_INN: s.line = 0; s.u = 0; TAIL(0.0f, 19.0f); s.in = 1; if (f->act == TA_SLEEP) { TAIL(-13.0f, 36.0f); s.hid = 1; } else if (f->trade == 9 && f->act != TA_EAT) { TAIL(11.0f, 37.6f); s.face = 180.0f; } else { const int k = (int)(h % 10u); TAIL(-12.5f + 5.2f * (float)(k % 5) + e, k < 5 ? 25.6f : 31.4f); s.face = (h >> 5 & 1u) ? 90.0f : -90.0f; } break;
    case TS_MARKET: s.line = 0; { const int works = f->act == TA_WORK; s.u = works ? (e < 0.5f ? -9.0f : 9.0f) + 6.0f * (e - 0.5f) : -15.0f + 30.0f * e; TAIL(s.u, works ? -18.6f : -20.2f - 1.3f * (float)(h >> 20 & 1u)); s.face = works ? 0.0f : 180.0f; } break;
    case TS_SQUARE: s.line = 0; if (f->act == TA_PLAY || (f->trade == 11 && f->act == TA_WORK)) { s.u = -24.0f; TAIL(-24.0f, 8.0f); TAIL(-24.0f, 13.6f); s.face = 180.0f; } else if (f->act == TA_PARTY) { const float w = 6.2831853f * (float)i / (float)TOWN_FOLK, d = 7.0f + 5.0f * (float)(i & 1); s.u = d * cosf(w); TAIL(d * cosf(w), 7.5f + 0.55f * d * sinf(w)); } else { s.u = 24.0f * cosf(a); TAIL(s.u, 9.0f + 5.0f * sinf(a)); } break;
    case TS_JETTY: { const float L = q->jx1 - q->pad[0].x, E = q->jx0 - q->pad[0].x; s.line = 0; s.u = -176.0f; TAIL(L + 4.0f, 0.0f); const float k = (float)(h % 7u) / 7.0f; TAIL(E + 8.0f + k * 34.0f, (h >> 9 & 1u ? 1.0f : -1.0f) * (q->jwide * 0.5f - 1.5f)); s.face = (h >> 9 & 1u) ? 0.0f : 180.0f; break; }
    case TS_FIELD: s.line = 1; s.u = -98.0f; TAIL(-128.0f + 19.0f * cosf(a), 86.0f + 17.0f * sinf(a)); break;
    case TS_WOOD: s.line = -1; s.u = 98.0f; TAIL(146.0f + (6.0f + 12.0f * e) * cosf(a), -98.0f + (6.0f + 12.0f * e) * sinf(a)); break;
    case TS_PIT: s.line = 1; s.u = 98.0f; TAIL(142.0f + (5.0f + 8.0f * e) * cosf(a), 92.0f + (5.0f + 8.0f * e) * sinf(a)); break;
    case TS_BEACH: s.line = 0; s.u = -174.0f; TAIL(q->jx1 - q->pad[0].x + 20.0f + 10.0f * e, 24.0f + 26.0f * (float)(h >> 7 & 31u) / 31.0f); s.face = -90.0f; break;
    default: s.line = 0; s.u = 168.0f; TAIL(178.0f + 5.0f * e, -12.0f + 24.0f * (float)(h >> 7 & 31u) / 31.0f); s.face = 90.0f; break;
    }
    #undef TAIL
    return s;
}
static void street(float (*w)[2], int *n, int line0, float u0, int line1, float u1, float lane) {      /* along the streets: the two that cross are at u = -41 and 41 */
    #define P(U, V) do { if (*n < TOWN_WAY) { w[*n][0] = (U); w[*n][1] = (V); (*n)++; } } while (0)
    P(u0, 70.0f * (float)line0 + lane); if (line0 != line1) { const float x = fabsf(u0 + 41.0f) + fabsf(u1 + 41.0f) < fabsf(u0 - 41.0f) + fabsf(u1 - 41.0f) ? -41.0f : 41.0f; P(x + lane, 70.0f * (float)line0 + lane); P(x + lane, 70.0f * (float)line1 + lane); } P(u1, 70.0f * (float)line1 + lane);
    #undef P
}
static void sets_off(BigoTownRun *w, int i, int line, float u, const Spot *to) {      /* from the street at (line, u) on */
    TownBody *b = &w->body[i]; const float lane = (float)((int)(mix((unsigned)w->t.of[i].serial, 3u) % 5u) - 2) * 1.1f; b->n = 0; b->at = 0; b->s0 = 0; street(b->way, &b->n, line, u, to->line, to->u, lane); b->s1 = b->n - 1; for (int k = 0; k < to->nt && b->n < TOWN_WAY; k++) { b->way[b->n][0] = to->tail[k][0]; b->way[b->n++][1] = to->tail[k][1]; }
}
static void arrives(const BigoCity *city, BigoTownRun *w, int i) {      /* as if they had walked it */
    TownBody *b = &w->body[i]; const Spot s = where(&w->t, &w->q, i); b->x = w->q.pad[0].x + s.tail[s.nt - 1][0]; b->z = w->q.pad[0].z + s.tail[s.nt - 1][1]; b->y = bigo_town_run_floor(city, &w->q, b->x, b->z); b->n = b->at = 0; b->site = w->t.of[i].site; b->act = w->t.of[i].act; b->in = s.in; b->hid = s.hid; b->yaw = s.face < 900.0f ? s.face : (float)(mix((unsigned)w->t.of[i].serial, 8u) % 360u); b->v = 0;
}
static void walks(const BigoCity *city, BigoTownRun *w, int i, const PlayerState *you, float dt, unsigned now) {
    TownBody *b = &w->body[i]; const TownFolk *f = &w->t.of[i]; const float X = w->q.pad[0].x, Z = w->q.pad[0].z; const Spot s = where(&w->t, &w->q, i); const int moved = b->site != f->site || (b->act != f->act && (f->act == TA_SLEEP || b->act == TA_SLEEP || f->act == TA_WORK || b->act == TA_WORK || f->act == TA_BUILD || b->act == TA_BUILD || f->act == TA_PARTY || b->act == TA_PARTY));
    if (moved) {
        if (b->at >= b->n) {      /* they are somewhere: out the way they came, along the street, and in */
            float back[2][2]; int nb = 0; TownFolk was = *f; was.site = b->site; was.act = b->act; BigoTown *t = &w->t; const TownFolk keep = t->of[i]; t->of[i] = was; const Spot o = where(t, &w->q, i); t->of[i] = keep; if (o.nt > 1) { back[0][0] = o.tail[0][0]; back[0][1] = o.tail[0][1]; nb = 1; }
            float tmp[TOWN_WAY][2]; int n; sets_off(w, i, o.line, o.u, &s); n = b->n; memcpy(tmp, b->way, sizeof tmp); if (nb && n + nb <= TOWN_WAY) { memcpy(b->way, back, sizeof back[0]); memcpy(b->way + 1, tmp, (size_t)n * sizeof tmp[0]); b->n = n + 1; b->s0 = 1; b->s1++; } b->site = f->site; b->act = f->act;
        } else if (b->at > b->s0 && b->at <= b->s1) {      /* on the street: they turn round, or go on further */
            const float u = b->x - X, v = b->z - Z; const int line = fabsf(v) < 9.0f ? 0 : fabsf(v - 70.0f) < 9.0f ? 1 : fabsf(v + 70.0f) < 9.0f ? -1 : 9; if (line != 9) { sets_off(w, i, line, u, &s); b->at = 0; b->site = f->site; b->act = f->act; } }
    }
    float speed = (f->act == TA_BOAT || f->mood < 25 ? 5.2f : 6.4f) * (0.88f + 0.003f * (float)f->facet[TF_DRIVE]) * (f->age > 50 ? 0.86f : 1.0f), step = 0, want = b->yaw; const float yd = you ? len(you->x - b->x, you->z - b->z) : 1e6f;
    if (b->at < b->n) {
        const float gx = X + b->way[b->at][0], gz = Z + b->way[b->at][1], dx = gx - b->x, dz = gz - b->z, d = len(dx, dz); want = atan2f(dx, dz) * DEG;
        const int ahead = yd < 5.0f && (you->x - b->x) * dx + (you->z - b->z) * dz > 0; if (!ahead) { step = speed * dt; if (step > d) step = d; if (d > 0.001f) { b->x += dx / d * step; b->z += dz / d * step; } } else if (yd < 3.4f && d > 3.0f) { const float sx = -dz / d, sz = dx / d; b->x += sx * speed * 0.5f * dt; b->z += sz * speed * 0.5f * dt; }      /* (round you) */
        if (d < 0.7f) b->at++; b->in = b->hid = 0;
    } else {
        b->in = s.in; b->hid = s.hid; if (s.face < 900.0f) want = s.face;
        if (b->talks && now < b->talk_till && b->talks - 1 < TOWN_FOLK) { const TownBody *o = &w->body[b->talks - 1]; want = atan2f(o->x - b->x, o->z - b->z) * DEG; } else b->talks = 0;
    }
    if (yd < 9.0f && f->act != TA_SLEEP && you) { const float to = wrap(atan2f(you->x - b->x, you->z - b->z) * DEG - b->yaw); b->turn += ((fabsf(to) < 75.0f ? to : 0) - b->turn) * fminf(1.0f, 5.0f * dt); } else b->turn -= b->turn * fminf(1.0f, 4.0f * dt);
    b->yaw = wrap(b->yaw + wrap(want - b->yaw) * fminf(1.0f, 7.0f * dt)); b->v = step; const float y = bigo_town_run_floor(city, &w->q, b->x, b->z); b->y += (y - b->y) * fminf(1.0f, 14.0f * dt);
}

/* ---- every frame ---------------------------------------------------------------------------------------------------------------------------------------- */
static void caps(char *b) { for (; *b; b++) if (*b >= 'a' && *b <= 'z') *b = (char)(*b - 32); }
static void overhears(BigoRun *r, const PlayerState *h, unsigned now) {
    BigoCozy *c = &r->cozy; BigoTownRun *w = &c->town; BigoTown *t = &w->t; char b[256], A[48], B[48], x[200], m[320];
    for (int k = 0; k < t->said_n; k++) {
        const int a = t->said[k].a, o = t->said[k].b, what = t->said[k].what; if (!t->of[a].on || !t->of[o].on) continue; const TownBody *p = &w->body[a], *q = &w->body[o];
        w->body[a].talks = 1 + o; w->body[o].talks = 1 + a; w->body[a].talk_till = w->body[o].talk_till = now + 7000u;
        if (len(p->x - h->x, p->z - h->z) > 30.0f || len(p->x - q->x, p->z - q->z) > 16.0f || p->hid || now < c->minds.heard_next || (c->speaker && now < c->words_until)) continue;
        bigo_town_name(t, t->of[a].serial, 0, A, sizeof A); bigo_town_name(t, t->of[o].serial, 0, B, sizeof B); const unsigned v = mix((unsigned)t->now, (unsigned)a);
        switch (t->said[k].topic) {
        case TO_CHAT: snprintf(b, sizeof b, "%s to %s: \"...%s.\"", A, B, town_chat(what)); break;
        case TO_NEWS: { const TownEvent *e = bigo_town_event(t, what); if (!e) continue; bigo_town_event_says(t, e, x, sizeof x); snprintf(b, sizeof b, "%s to %s: \"%s %s\"", A, B, town_tells((int)(v % 4u)), x); break; }
        case TO_OPINION: { const int j = bigo_town_slot(t, what); char n[48]; if (j < 0) continue; const int l = t->like[a][j]; bigo_town_name(t, what, 0, n, sizeof n); bigo_town_fill(x, sizeof x, town_opinion(l < -40 ? 0 : l < -8 ? 1 : l < 15 ? 2 : l < 66 ? 3 : 4, (int)(v % 3u)), n, "", ""); snprintf(b, sizeof b, "%s to %s: \"%s\"", A, B, x); break; }
        default: bigo_town_fill(b, sizeof b, town_seen(t->said[k].topic), A, B, ""); break;
        }
        snprintf(m, sizeof m, "%s", b); snprintf(c->minds.heard, sizeof c->minds.heard, "%s", m); c->minds.heard_ms = now ? now : 1u; c->minds.heard_until = now + 2800u + 52u * (unsigned)strlen(c->minds.heard); c->minds.heard_next = now + 4200u;
    }
    t->said_n = 0;
}
void bigo_town_run_start(BigoRun *r, const BigoCity *city, unsigned fresh) {
    BigoTownRun *w = &r->cozy.town; const BigoIsle *q = city && city->town ? bigo_isle(city, 1, 0) : NULL; w->has = q != NULL; if (!q) return; w->q = *q; w->minute = -1; w->there = 0;
    if (w->t.on) bigo_town_loaded(&w->t); else bigo_town_begin(&w->t, mix(fresh ? fresh : 1u, r->seed), r->cozy.day);
}
void bigo_town_run_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now, float dt) {
    BigoCozy *c = &r->cozy; BigoTownRun *w = &c->town; BigoTown *t = &w->t; const PlayerState *h = &s->players[0]; if (!w->has || !t->on) return;
    const int m = day_night_clock_minute_of_day(&s->story_clock) / 10, at = t->now % TOWN_BEATS, wet = s->story_clock.weather == DNC_STORM ? 2 : s->story_clock.weather == DNC_RAIN; int go = (m - at + TOWN_BEATS) % TOWN_BEATS; if (go > 132) go = 0;      /* (it stays late until you sleep: the clock may go back a little) */
    for (int k = 0; k < go; k++) bigo_town_beat(t, wet);
    for (int k = 0; k < TOWN_PLOTS; k++) { const TownPlot *p = &t->plot[k]; bigo_city_house(city, k, p->state == 2 ? 3 : p->state == 1 ? (p->work * 2 > town_house(2) ? 2 : p->planks || p->logs ? 1 : 0) : 0); }
    const float far_ = len(h->x - w->q.x, h->z - w->q.z); if (far_ > w->q.reach + 380.0f) { w->there = 0; t->said_n = 0; return; }
    for (int i = 0; i < TOWN_FOLK; i++) { if (!t->of[i].on) { w->body[i].site = -1; continue; } if (!w->there || go > 3 || w->body[i].site < 0) { const int boat = w->there && go <= 3; arrives(city, w, i); (void)boat; } else walks(city, w, i, h, dt, now); }
    w->there = 1; overhears(r, h, now);
    if (r->isles.at == w->q.id) bigo_town_you_came(t);
    if (t->news) { const TownEvent *e = bigo_town_event(t, t->news); char b[160]; if (!e || r->isles.at != w->q.id) t->news = 0; else if (now > r->toast_until_ms + 400u && r->phase == BIGO_PHASE_PLAY && !c->asleep_ms) { bigo_town_event_says(t, e, b, sizeof b); caps(b); bigo_run_toast(r, now, b); t->news = 0; c->heard = 1; } }
}

/* ---- a word with somebody ---------------------------------------------------------------------------------------------------------------------------------- */
int bigo_town_run_wants(const BigoCozy *c, int i) { const int g = c->town.t.of[i].want; return g >= 0 && bigo_cozy_total(c, town_good(g)) > 0 ? g : -1; }
static void low(const char *w, char *out, int size) { int n = 0; for (; w[n] && n < size - 1; n++) out[n] = w[n] >= 'A' && w[n] <= 'Z' ? (char)(w[n] + 32) : w[n]; out[n] = 0; }
static void speaks(BigoRun *r, int i, const char *t, unsigned now) { bigo_cozy_says(&r->cozy, TOWN_SPEAKS - 1 + i, t, now); r->cozy.heard = 1; }
void bigo_town_run_talk(BigoRun *r, int i, unsigned now) {
    BigoCozy *c = &r->cozy; BigoTown *t = &c->town.t; TownFolk *f = &t->of[i]; char b[400], x[300], n[48]; if (!f->on) return; const unsigned v = mix((unsigned)now, (unsigned)f->serial); const int first = f->you == 0; c->keep = 1;
    bigo_town_you_talk(t, i);
    if (first) { const char *w = town_trade_name(f->trade); char a[32]; snprintf(a, sizeof a, "%s %s", strchr("aeiou", w[0]) ? "an" : "a", w); bigo_town_name(t, f->serial, 1, n, sizeof n); bigo_town_fill(x, sizeof x, town_hello((int)(v % 3u)), n, "", a); bigo_town_story(t, i, 4, b, 200); snprintf(x + strlen(x), sizeof x - strlen(x), " %s", b); speaks(r, i, x, now); return; }
    for (int tries = 0; tries < 8; tries++) {
        const int q_ = f->topic++ % 7, k = (q_ == 1 || q_ == 5) && f->told < 4 && f->you >= town_chapter_at(f->told) ? 3 : q_; b[0] = 0;      /* (as soon as they know you well enough they would rather talk about themselves) */
        switch (k) {
        case 0: {      /* how they are, and why: the two that weigh the most */
            int at = -1, had = -1; for (int nth = f->topic / 7 % 3; nth >= 0; nth--) { int top = 0, was = at; at = -1; for (int q = 0; q < TOWN_THINKS; q++) { int g = bigo_town_weigh(t, &f->think[q]); if (q == had || q == was) continue; if (g < 0) g = -g * 3 / 2; if (f->think[q].kind == TT_ROOF || f->think[q].kind == TT_YOU_TALKED) g /= 3; if (g > top) { top = g; at = q; } } had = was; if (at < 0) { at = was; break; } } if (at >= 0) bigo_town_think_says(t, &f->think[at], x, sizeof x); else x[0] = 0;
            snprintf(b, sizeof b, "%s %s", f->leaves ? town_stays_says((int)(v % 3u)) : town_greet(town_mood_level(f->mood), (int)(v % 3u)), x); break; }
        case 1: case 5: for (int q = 0; q < TOWN_HEARD && !b[0]; q++) { const TownEvent *e = bigo_town_event(t, f->heard[(q + (k == 5) * 2) % TOWN_HEARD]); if (!e || e->a == f->serial || e->b == f->serial || e->a <= 0 || t->day - e->day > 15) continue; bigo_town_event_says(t, e, x, sizeof x); snprintf(b, sizeof b, "%s %s", town_tells((int)(v % 4u)), x); } break;
        case 2: { int at = -1, top = 12; for (int j = 0; j < TOWN_FOLK; j++) { const int l = t->like[i][j]; if (t->of[j].on && j != i && (l < 0 ? -l : l) + (int)(mix(v, (unsigned)j) % 30u) > top) { top = (l < 0 ? -l : l) + (int)(mix(v, (unsigned)j) % 30u); at = j; } } if (at >= 0) { const int l = t->like[i][at]; bigo_town_name(t, t->of[at].serial, 0, n, sizeof n); bigo_town_fill(b, sizeof b, town_opinion(l < -40 ? 0 : l < -8 ? 1 : l < 15 ? 2 : l < 66 ? 3 : 4, (int)(v % 3u)), n, "", ""); } break; }
        case 3: if (f->told < 4 && f->you >= town_chapter_at(f->told)) { bigo_town_story(t, i, f->told, b, sizeof b); f->told++; } break;      /* what they tell somebody they know */
        case 4: if (f->want >= 0) { low(snug_good_name(town_good(f->want)), n, sizeof n); char a[56]; snprintf(a, sizeof a, "%s%s", f->want == 7 || (f->want >= 9 && f->want <= 11) || f->want == 13 ? "a " : "", n); bigo_town_fill(b, sizeof b, town_wants_says(f->want == 7 || (f->want >= 9 && f->want <= 11) || f->want == 13 ? 1 + (int)(v & 1u) : (int)(v % 3u)), "", "", a); } break;
        default: { int s = -1; for (int g = 0; g < TOWN_GOODS; g++) if (bigo_town_short(t, g) && (s < 0 || mix(v, (unsigned)g) & 1u)) s = g; if (s >= 0 && (v >> 4 & 1u)) { low(snug_good_name(town_good(s)), n, sizeof n); bigo_town_fill(b, sizeof b, town_short_says((int)(v % 3u)), "", "", n); } else snprintf(b, sizeof b, "%s", town_work_says(f->trade)); break; }
        }
        if (b[0]) { speaks(r, i, b, now); return; }
    }
    speaks(r, i, town_work_says(f->trade), now);
}
void bigo_town_run_give(BigoRun *r, int i, unsigned now) {
    BigoCozy *c = &r->cozy; BigoTown *t = &c->town.t; const int g = bigo_town_run_wants(c, i); char b[300], n[56], a[64]; if (g < 0) return;
    bigo_cozy_take(c, town_good(g), 1); bigo_town_you_give(t, i, g, 1); low(snug_good_name(town_good(g)), n, sizeof n); snprintf(a, sizeof a, "%s%s", g == 7 || (g >= 9 && g <= 11) || g == 13 ? "a " : "", n); bigo_town_fill(b, sizeof b, town_given_says((int)(mix(now, 7u) % 4u)), "", "", a); speaks(r, i, b, now); c->heard = 2; c->keep = 1;
}
