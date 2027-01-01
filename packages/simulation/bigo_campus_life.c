/* bigo_campus_life.c -- see bigo_campus_life.h. Numbers: PARENA bigo_campus_folk_rules.prn, bigo_campus_rules.prn. */
#include "bigo_campus_host.h"
#include "witness_ai.h"
#include "day_night_clock.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int clothes_staff(int); int clothes_take(int, int, int); int clothes_turned(int, int); int clothes_front_pct(void); int clothes_near_u(void);   /* clothes_rules.c */
int campus_busy_pct(int, int, int, int); int campus_stay_min(int, int); int campus_walk_cu(int); int campus_run_cu(int); int campus_outside(int); int campus_again_pct(void); int campus_fear_u(void); int campus_bang_u(void); int campus_alarm_ms(void);
int campus_folk_hp(void); int campus_bite(void); int campus_bite_ms(void); int campus_turn_ms(int); int campus_dead_ms(void); int campus_word_ms(void); int campus_served_ms(void); int campus_awake_pct(void); int campus_gold_dollars(void); int campus_gold_heat(void); int campus_gold_xp(void); int campus_lift(int, int); int campus_lifts(void); int campus_lift_idle_ms(int); int campus_gold_days(void); int campus_guard_u(void); int campus_guard_ms(int); int campus_guard_pct(int, int, int); int campus_guard_dmg(void); int campus_guard_hits(void); int campus_cross_ms(void);
int lab_posts(void); int lab_post(int, int); int lab_post_ms(int); int lab_door(int, int); int lab_doors(void);   /* lab_rules.c */
int campus_shop_price(int); int campus_shop_heal(int); int campus_shop_shield(int); int campus_shop_awake_s(int); int campus_lift_ms(void); int campus_lift_door_ms(void); int campus_lift_near_cu(void);

static unsigned mix(unsigned a, unsigned k) { a ^= k * 0x9E3779B1u; a ^= a >> 15; a *= 0x2c1b3c6du; a ^= a >> 12; a *= 0x297a2d39u; return a ^ a >> 15; }
static unsigned next_(BigoCampusLife *o) { unsigned r = o->rng ? o->rng : 1u; r ^= r << 13; r ^= r >> 17; r ^= r << 5; return o->rng = r ? r : 1u; }
static int until(unsigned ms, unsigned now) { return (int)(ms - now) > 0; }
static float wrap(float a) { while (a > 180.0f) a -= 360.0f; while (a < -180.0f) a += 360.0f; return a; }
unsigned campus_mix(unsigned a, unsigned k) { return mix(a, k); } float campus_wrap(float a) { return wrap(a); }

/* ---- places: all there are, once ------------------------------------------------------------------------------------------------------------------- */
static CampusPlace g_place[CAMPUS_PLACES_MAX]; static int g_places;
static void put(int kind, int h, int s, float u, float v, float yaw, int sit, float up, int digit) {
    if (g_places >= CAMPUS_PLACES_MAX) return;
    float y = h < 0 ? 0 : (float)s * CAMPUS_STOREY; int n = bigo_campus_node(u, v, y); if (n < 0) return;
    CampusPlace *p = &g_place[g_places++]; p->h = (short)h; p->s = (short)s; p->node = n; p->u = u; p->v = v; p->y = y; p->yaw = yaw; p->up = up; p->kind = (unsigned char)kind; p->sit = (unsigned char)sit; p->digit = (unsigned char)digit;
}
static void places(void) {
    if (g_places) return;
    static CampusThing t[CAMPUS_THINGS_MAX]; static const float FX[4] = { 0, 1, 0, -1 }, FZ[4] = { 1, 0, -1, 0 };
    for (int h = 0; h < bigo_campus_houses(); h++) { const CampusHouse *q = bigo_campus_house(h); for (int s = q->lo; s < q->hi; s++) {
        int n = bigo_campus_things(h, s, t, CAMPUS_THINGS_MAX); const float C = CAMPUS_CELL;
        for (int k = 0; k < n; k++) {
            const CampusThing *w = &t[k]; float u = q->u0 + ((float)w->i + (float)w->w * 0.5f) * C, v = q->v0 + ((float)w->j + (float)w->d * 0.5f) * C, wide = (float)w->w * C, deep = (float)w->d * C; int f = w->face & 3; float yaw = (float)f * 90.0f, fx = FX[f], fz = FZ[f];
            switch (w->what) {
            case 'c': { int desk = 0; for (int e = 0; e < 4; e++) desk |= bigo_campus_cell(h, s, w->i + (int)FX[e], w->j + (int)FZ[e]) == 'd'; put(desk ? CAMPUS_AT_DESK : CAMPUS_AT_TABLE, h, s, u, v, yaw, 1, 0, 0); } break;
            case 'u': put(CAMPUS_AT_STOOL, h, s, u, v, yaw, 1, 1.05f, 0); break;
            case 's': for (float a = -wide * 0.5f + 2.0f; a < wide * 0.5f - 1.0f; a += 3.8f) put(CAMPUS_AT_SOFA, h, s, f & 1 ? u + fx * 0.2f : u + a, f & 1 ? v : v + fz * 0.2f, yaw, 1, 0.25f, 0); break;
            case 'e': { int along = deep > wide; float L = along ? deep : wide; for (float a = -L * 0.5f + 1.9f; a < L * 0.5f - 0.9f; a += 3.1f) put(bigo_campus_cell(h, s, w->i + (int)FX[f], w->j + (int)FZ[f]) == 'T' ? CAMPUS_AT_TABLE : CAMPUS_AT_BENCH, h, s, along ? u : u + a, along ? v + a : v, along == (f & 1) ? yaw : along ? 90.0f : 0.0f, 1, -0.1f, 0); } break;
            case 'A': if (w->w * w->d < 3 || w->face == 4) put(CAMPUS_AT_HALL, h, s, u, v, atan2f(17.5f - (float)w->i, 10.0f - (float)w->j) * 57.29578f, 1, 0.1f, 0); else { int along = deep > wide; float L = along ? deep : wide; int m = (int)(L / 2.0f); for (int e = 0; e < m; e += 1) { float a = -L * 0.5f + L * ((float)e + 0.5f) / (float)m; put(CAMPUS_AT_HALL, h, s, along ? u : u + a, along ? v + a : v, yaw, 1, 0.05f, 0); } } break;
            case 'b': for (float a = -(f & 1 ? deep : wide) * 0.5f + 4.0f; a < (f & 1 ? deep : wide) * 0.5f; a += 9.0f) put(CAMPUS_AT_BOOKS, h, s, u + (f & 1 ? fx * 3.4f : a), v + (f & 1 ? a : fz * 3.4f), yaw + 180.0f, 0, 0, 0); break;
            case 'P': put(CAMPUS_AT_PICTURE, h, s, u + fx * 3.0f, v + fz * 3.0f, yaw + 180.0f, 0, 0, 0); break;
            case 'm': case 'n': put(CAMPUS_AT_GAME, h, s, u + fx * 3.3f, v + fz * 3.3f, yaw + 180.0f, 0, 0, 1); break;
            case 'h': put(CAMPUS_AT_GAME, h, s, u + 1.2f, v + 3.4f, 180.0f, 0, 0, 2); put(CAMPUS_AT_GAME, h, s, u - 1.4f, v - 3.4f, 0.0f, 0, 0, 2); break;
            case 'q': for (float a = -wide * 0.5f + 3.0f; a < wide * 0.5f; a += 7.0f) put(CAMPUS_AT_LAB, h, s, u + (f & 1 ? fx * 3.0f : a), v + (f & 1 ? 0 : fz * 3.0f), yaw + 180.0f, 0, 0, 0); break;
            case 'M': case 'V': put(CAMPUS_AT_LAB, h, s, u + fx * (wide * 0.5f + 1.6f), v + fz * (deep * 0.5f + 1.6f), yaw + 180.0f, 0, 0, 0); break;
            case 'w': put(CAMPUS_AT_BOARD, h, s, u + fx * 4.2f, v + fz * 4.2f, yaw, 0, bigo_campus_cell(h, s, w->i + (int)FX[f], w->j + (int)FZ[f]) == 'S' ? 1.0f : 0.0f, 0); break;
            default: if (w->what >= '1' && w->what <= '9' && s >= 0) {      /* behind a counter, looking over it */
                    int at = 0; for (int r = 1; r <= 3 && !at; r++) for (int e = 0; e < 4 && !at; e++) if (bigo_campus_cell(h, s, w->i + (int)FX[e] * r, w->j + (int)FZ[e] * r) == 'k') at = 1 + e; put(CAMPUS_AT_COUNTER, h, s, u, v, at ? (float)(at - 1) * 90.0f : 0.0f, 0, 0, w->what - '0'); } break;
            }
        }
    } }
    /* the two floors one dances on: every other tile */
    static const int FLOOR[2][2] = { { CAMPUS_UNION, 1 }, { CAMPUS_HELIX, 5 } };
    for (int k = 0; k < 2; k++) { const CampusHouse *q = bigo_campus_house(FLOOR[k][0]); for (int j = 0; j < q->d; j++) for (int i = 0; i < q->w; i++) if (bigo_campus_cell(FLOOR[k][0], FLOOR[k][1], i, j) == ';' && ((i + j) & 1) == 0) put(CAMPUS_AT_FLOOR, FLOOR[k][0], FLOOR[k][1], q->u0 + ((float)i + 0.5f) * CAMPUS_CELL, q->v0 + ((float)j + 0.5f) * CAMPUS_CELL, (float)((i * 7 + j * 13) % 8) * 45.0f, 0, 0, 0); }
    static const float POST[7][5] = { { 0, -1, 29.5f, 9.5f, 0 }, { 0, -1, 28.5f, 18.5f, 270 }, { 0, -1, 9.5f, 9.5f, 90 }, { 0, -1, 33.5f, 3.5f, 180 }, { 0, 0, 34.0f, 4.0f, 270 }, { 0, 0, 16.6f, 27.0f, 0 }, { 0, 0, 23.4f, 27.0f, 0 } };      /* The Men: four below, one at the head of the stair, two at the door */
    for (int k = 0; k < 7; k++) { const CampusHouse *q = bigo_campus_house((int)POST[k][0]); put(CAMPUS_AT_POST, (int)POST[k][0], (int)POST[k][1], q->u0 + POST[k][2] * CAMPUS_CELL, q->v0 + POST[k][3] * CAMPUS_CELL, POST[k][4], 0, 0, 0); }
    for (int k = 0; k < lab_posts(); k++) { const CampusHouse *q = bigo_campus_house(CAMPUS_HELIX); put(CAMPUS_AT_POST, CAMPUS_HELIX, lab_post(k, 0), q->u0 + ((float)lab_post(k, 1) + 0.5f) * CAMPUS_CELL, q->v0 + ((float)lab_post(k, 2) + 0.5f) * CAMPUS_CELL, (float)lab_post(k, 3), 0, 0, lab_post(k, 4)); }      /* and those under the vault. digit: 1 he goes from this one to the next and back */
    const CampusOut *o; int n = bigo_campus_out(&o);
    for (int k = 0; k < n; k++) {
        float a = (float)o[k].face * 0.0174533f, s = sinf(a), c = cosf(a);
        if (o[k].what == CAMPUS_OUT_BENCH) for (int e = -1; e <= 1; e += 2) put(CAMPUS_AT_BENCH_OUT, -1, 0, o[k].u + c * 1.5f * (float)e, o[k].v - s * 1.5f * (float)e, (float)o[k].face, 1, 0, 0);
        if (o[k].what == CAMPUS_OUT_TABLE) for (int e = 0; e < 3; e++) { float t2 = 2.094f * (float)e + 0.5f; put(CAMPUS_AT_TABLE_OUT, -1, 0, o[k].u + 3.0f * cosf(t2), o[k].v + 3.0f * sinf(t2), atan2f(-cosf(t2), -sinf(t2)) * 57.29578f, 1, 0, 0); }
        if (o[k].what == CAMPUS_OUT_STATUE || o[k].what == CAMPUS_OUT_RAPTOR) for (int e = 0; e < 2; e++) { float t2 = 1.9f * (float)e + (float)k, r = o[k].w * 0.5f + 4.2f; put(CAMPUS_AT_SIGHT, -1, 0, o[k].u + r * sinf(t2), o[k].v + r * cosf(t2), t2 * 57.29578f + 180.0f, 0, 0, 0); }
    }
}
int bigo_campus_places(const CampusPlace **out) { places(); if (out) *out = g_place; return g_places; }

/* is somebody meant to be there now? A place's own hour changes at its own minute */
static int busy(const BigoCampusLife *o, unsigned seed, int k) {
    const CampusPlace *p = &g_place[k]; int len = p->kind == CAMPUS_AT_HALL || p->kind == CAMPUS_AT_BOARD ? 60 : p->kind == CAMPUS_AT_POST || p->kind == CAMPUS_AT_COUNTER ? 100000 : 38, off = p->kind == CAMPUS_AT_HALL || p->kind == CAMPUS_AT_BOARD ? 0 : (int)(mix(seed, (unsigned)k * 7u) % 38u), slot = (o->day * 1440 + o->minute + off) / len;
    return (int)(mix(mix(seed ^ 0xCA3F0u, (unsigned)k), (unsigned)slot) % 100u) < campus_busy_pct(p->kind, p->h < 0 ? 9 : p->h, p->s, o->minute);
}
static int job_of(const CampusPlace *p, unsigned who) { return p->h == CAMPUS_HELIX && p->s < -1 && p->kind != CAMPUS_AT_POST ? CAMPUS_SCIENTIST : p->kind == CAMPUS_AT_COUNTER ? CAMPUS_SERVES : p->kind == CAMPUS_AT_POST ? CAMPUS_GUARD : p->kind == CAMPUS_AT_BOARD ? CAMPUS_SCIENTIST : (p->kind == CAMPUS_AT_LAB || (p->kind == CAMPUS_AT_DESK && p->h == CAMPUS_HELIX)) && who % 100u < 62u ? CAMPUS_SCIENTIST : who % 100u < 7u ? CAMPUS_SCIENTIST : CAMPUS_STUDENT; }

/* ---- one of them ----------------------------------------------------------------------------------------------------------------------------------------- */
static void at_world(const BigoCampus *q, float G, CampusFolk *f) { float a = f->yaw * 0.0174533f; bigo_campus_at(q, f->u + f->side * cosf(a), f->v - f->side * sinf(a), &f->wx, &f->wz); f->wy = G + f->y; f->wyaw = bigo_campus_turn(q, f->yaw); }
static void born(CampusFolk *f, unsigned who, int job, unsigned now) {
    memset(f, 0, sizeof *f); f->who = who; f->job = job; f->place = f->goal = -1; f->hp = campus_folk_hp() * (job == CAMPUS_GUARD ? 3 : 1); f->since_ms = now; f->pace = (float)campus_walk_cu((int)(who / 100u % 100u)) * 0.01f;
    witness_ai_person(who, job == CAMPUS_SERVES ? CITIZEN_JOB_RECEPTION : job == CAMPUS_SCIENTIST ? CITIZEN_JOB_ASSISTANT : CITIZEN_JOB_NONE, &f->look);
}
static void settle(BigoCampusLife *o, CampusFolk *f, int place, unsigned now) {
    const CampusPlace *p = &g_place[place]; f->state = CAMPUS_STAYS; f->place = place; f->goal = -1; f->u = p->u; f->v = p->v; f->y = p->y + (p->kind == CAMPUS_AT_BOARD ? p->up : 0); f->yaw = p->yaw; f->since_ms = now;
    f->until_ms = now + (unsigned)campus_stay_min(p->kind, (int)(next_(o) % 100u)) * 1000u; o->sat++; if (p->kind == CAMPUS_AT_POST && p->digit) f->until_ms = now + (unsigned)lab_post_ms((int)(next_(o) % 100u));
}
void campus_born(CampusFolk *f, unsigned who, int job, unsigned now) { born(f, who, job, now); }
static CampusFlow g_flow;      /* for finding ways: one at a time */
static int sent(CampusFolk *f, int node) {      /* on their way there; 0: there is none */
    int from = bigo_campus_node(f->u, f->v, f->y), at = from, n = 0; if (from < 0 || node < 0) return 0;
    if (g_flow.target != node || !g_flow.dist || (g_flow.part && bigo_campus_far(&g_flow, from) == 65535)) bigo_campus_flow_to(&g_flow, node, from);
    if (bigo_campus_far(&g_flow, from) == 65535) return 0;
    while (at != node && n < CAMPUS_WAY - 1) {      /* as the crow flies, as far as one sees */
        int look = at, best = -1; for (int k = 0; k < 14; k++) { int m = bigo_campus_next(&g_flow, look); if (m == look) break; look = m; if (k < 1 || bigo_campus_sees(at, look)) best = look; }
        if (best < 0) break;
        at = best; bigo_campus_node_at(at, &f->way[n][0], &f->way[n][1], &f->way[n][2]); n++;
    }
    f->n = n; f->at = 0; f->state = CAMPUS_WALKS; f->wait_ms = 0; f->speaks = 0; return n > 0;
}
int campus_sent(CampusFolk *f, int node) { return sent(f, node); }
static int goes(CampusFolk *f, int place) { if (!sent(f, g_place[place].node)) return 0; f->goal = place; f->place = -1; return 1; }
/* like somebody with a neck: slowly at first, then quickly, and three times in ten (stu-over-pct) a little too far and back */
void campus_turns(CampusFolk *f, float want, float dt) {
    if (dt > 0.1f) dt = 0.1f;
    for (; dt > 0.0001f; dt -= 0.016f) { float h = dt > 0.016f ? 0.016f : dt, d = wrap(want - f->yaw); f->w += (110.0f * d - (f->hm.over ? 11.0f : 21.0f) * f->w) * h; if (f->w > 430.0f) f->w = 430.0f; if (f->w < -430.0f) f->w = -430.0f; f->yaw = wrap(f->yaw + f->w * h); }
}
static int walk(CampusFolk *f, float speed, float dt) {      /* 1: there */
    float left = speed * dt;
    while (f->at < f->n && left > 0) {
        float du = f->way[f->at][0] - f->u, dv = f->way[f->at][1] - f->v, dy = f->way[f->at][2] - f->y, d = hypotf(du, dv);
        if (d <= left) { f->u = f->way[f->at][0]; f->v = f->way[f->at][1]; f->y = f->way[f->at][2]; left -= d + 0.01f; f->at++; continue; }
        f->u += du / d * left; f->v += dv / d * left; f->y += dy / d * left; if (f->job == CAMPUS_GUARD) { float want = atan2f(du, dv) * 57.29578f, k = dt * 8.0f; f->yaw = wrap(f->yaw + wrap(want - f->yaw) * (k > 1 ? 1 : k)); } else campus_turns(f, atan2f(du, dv) * 57.29578f, dt); left = 0;
    }
    return f->at >= f->n;
}
int campus_walks(CampusFolk *f, float speed, float dt) { return walk(f, speed, dt); }
/* the other end of a guard's round; -1 he stands where he stands */
static int round_of(int place) { const CampusPlace *p = &g_place[place]; return p->kind != CAMPUS_AT_POST || !p->digit ? -1 : p->digit == 1 ? place + 1 : place - 1; }
static int manned(const BigoCampusLife *o, int place) {      /* down there nobody takes over from a man who lies there still */
    int b = round_of(place); if (g_place[place].s >= -1) return 0; if (g_place[place].digit == 2) return 1;
    for (int k = 0; k < CAMPUS_FOLK; k++) { const CampusFolk *f = &o->folk[k]; if (f->state != CAMPUS_GONE && f->job == CAMPUS_GUARD && ((f->place >= 0 && (f->place == place || f->place == b)) || (f->goal >= 0 && (f->goal == place || f->goal == b)))) return 1; }
    return 0;
}
static int taken(const BigoCampusLife *o, int place) { for (int k = 0; k < CAMPUS_FOLK; k++) if (o->folk[k].state != CAMPUS_GONE && o->folk[k].state != CAMPUS_DOWN && (o->folk[k].place == place || o->folk[k].goal == place || o->folk[k].fetch == 1 + place)) return 1; return 0; }      /* (whoever is up for a coffee keeps their chair) */

/* ---- who is about -------------------------------------------------------------------------------------------------------------------------------------------- */
typedef CampusYou You;
static int storey_seen(const You *y, int h, int s) {      /* could you be looking at that storey now? */
    if (h < 0) return y->h < 0 || y->s <= 2;
    if (y->h == h) return s == y->s || (h == CAMPUS_HELIX && abs(s - y->s) <= 1) || (h != CAMPUS_HELIX && abs(s - y->s) <= 1);
    return y->h < 0 ? s == 0 || s == 1 : 0;
}
int campus_seen_from(const CampusYou *y, int h, int s) { return storey_seen(y, h, s); }
static int in_sight(const You *y, float u, float v, int h, int s) { float du = u - y->u, dv = v - y->v, d = hypotf(du, dv); if (!storey_seen(y, h, s)) return 0; if (h >= 0 && h == y->h && s != y->s) return d < 40.0f && du * y->fu + dv * y->fv > 0.3f * d; return d < 24.0f || (d < 170.0f && du * y->fu + dv * y->fv > 0.35f * d); }
static float want(const You *y, const CampusPlace *p) {      /* how much one would like somebody there; less is more, 1e9 not at all */
    float d = hypotf(p->u - y->u, p->v - y->v);
    if (p->h < 0) { if (y->h >= 0 && y->s != 0) return 1e9f; return d < 150.0f ? d + 25.0f : 1e9f; }
    if (y->h == p->h) { int f = abs(p->s - y->s); if (f > 1) return 1e9f; return d * 0.8f + (float)f * 70.0f - (p->kind == CAMPUS_AT_COUNTER || p->kind == CAMPUS_AT_BOARD || p->kind == CAMPUS_AT_POST ? 60.0f : 0.0f); }
    if (y->h >= 0 || p->s != 0) return 1e9f;
    return d < 105.0f ? d - (p->kind == CAMPUS_AT_COUNTER ? 25.0f : 0.0f) : 1e9f;
}
static CampusFolk *free_one(BigoCampusLife *o, const You *y, float than) {      /* or the one that matters least, if nobody sees them go */
    CampusFolk *worst = NULL; float w = than;
    for (int k = 0; k < CAMPUS_EXTRAS; k++) { CampusFolk *f = &o->folk[k]; if (f->state == CAMPUS_GONE) return f; if (f->state != CAMPUS_STAYS) continue; const CampusPlace *p = &g_place[f->place]; float d = want(y, p); if (d > w && !in_sight(y, f->u, f->v, p->h, p->s)) { w = d; worst = f; } }
    if (worst) o->left++;
    return worst;
}
static int any_node(BigoCampusLife *o, const You *y, float near_, float far_) {      /* out of doors, where you do not see it */
    for (int t = 0; t < 24; t++) {
        unsigned r = next_(o); float a = (float)(r % 628u) * 0.01f, d = near_ + (far_ - near_) * (float)(r / 628u % 100u) * 0.01f, u = y->u + sinf(a) * d, v = y->v + cosf(a) * d; if (u < 34 || v < 34 || u > 590 || v > 590) continue;
        int n = bigo_campus_node(u, v, 0); if (n < 0 || n >= CAMPUS_N * CAMPUS_N) continue; float a_, b_, c_; bigo_campus_node_at(n, &a_, &b_, &c_); if (bigo_campus_in(a_, b_, 0, NULL, NULL, NULL) >= 0 || in_sight(y, a_, b_, -1, 0)) continue; return n;
    }
    return -1;
}
static void population(BigoCampusLife *o, unsigned seed, const You *y, int first, unsigned now) {
    /* whoever is nowhere near you any more is nowhere (unless they are somebody) */
    for (int k = 0; k < CAMPUS_EXTRAS; k++) {
        CampusFolk *f = &o->folk[k]; if (f->state == CAMPUS_GONE || f->state == CAMPUS_DOWN) continue; float d = hypotf(f->u - y->u, f->v - y->v); int h = f->state == CAMPUS_STAYS ? g_place[f->place].h : bigo_campus_in(f->u, f->v, f->y, NULL, NULL, NULL), s = f->state == CAMPUS_STAYS ? g_place[f->place].s : (int)floorf((f->y + 1.5f) / CAMPUS_STOREY);
        if (d > 205.0f || (h >= 0 && h == y->h && abs(s - y->s) > 2) || (h >= 0 && h != y->h && (y->h >= 0 || s > 1) && d > 40.0f)) { f->state = CAMPUS_GONE; o->left++; }
    }
    if (until(o->alarm_ms, now) && !first) return;
    /* the places that matter most and have nobody */
    enum { N = 44 }; int best[N], n = 0; float score[N];
    for (int k = 0; k < g_places; k++) {
        float w = want(y, &g_place[k]); if (w > 1e8f || (n == N && w >= score[N - 1]) || !busy(o, seed, k)) continue;
        int i = n < N ? n++ : N - 1; while (i > 0 && score[i - 1] > w) { score[i] = score[i - 1]; best[i] = best[i - 1]; i--; } score[i] = w; best[i] = k;
    }
    int keep = campus_outside(o->minute), out = 0, room = 0; for (int k = 0; k < CAMPUS_EXTRAS; k++) { out += o->folk[k].state == CAMPUS_WALKS && o->folk[k].goal < 0; room += o->folk[k].state == CAMPUS_GONE; }
    if (y->h >= 0) keep = keep / 3;
    int done = 0;
    for (int i = 0; i < n && done < (first ? CAMPUS_EXTRAS : 6) && i < CAMPUS_EXTRAS - keep; i++) {
        int k = best[i]; const CampusPlace *p = &g_place[k]; if (taken(o, k) || (p->kind == CAMPUS_AT_POST && manned(o, k))) continue;
        int seen = !first && in_sight(y, p->u, p->v, p->h, p->s); if (seen && (next_(o) % 100u) > 22u) continue;      /* (not all at once through the door) */
        CampusFolk *f = free_one(o, y, score[i] + 45.0f); if (!f) break;
        unsigned who = mix(seed, (unsigned)k * 31u + (unsigned)(o->day * 1440 + o->minute) / 38u); 
        if (!seen) { born(f, who, job_of(p, who), now); settle(o, f, k, now); f->until_ms -= (unsigned)(next_(o) % 60u) * (f->until_ms - now) / 100u; done++; o->came++; }
        else {      /* somebody comes to it */
            int from = any_node(o, y, 60.0f, 150.0f); if (from < 0) continue; born(f, who, job_of(p, who), now); bigo_campus_node_at(from, &f->u, &f->v, &f->y); if (goes(f, k)) { done++; o->came++; } else f->state = CAMPUS_GONE;
        }
    }
    /* and some who are only crossing */
    for (int t = 0; t < 2 && out < keep; t++) {
        CampusFolk *f = NULL; for (int k = 0; k < CAMPUS_EXTRAS && !f; k++) if (o->folk[k].state == CAMPUS_GONE) f = &o->folk[k];
        if (!f) break;
        int from = any_node(o, y, first ? 20.0f : 95.0f, 165.0f), to = any_node(o, y, 60.0f, 260.0f); if (from < 0 || to < 0 || from == to) continue; unsigned who = next_(o); born(f, who, who % 100u < 9u ? CAMPUS_SCIENTIST : CAMPUS_STUDENT, now); bigo_campus_node_at(from, &f->u, &f->v, &f->y); if (!sent(f, to)) { f->state = CAMPUS_GONE; continue; } f->goal = -1; f->late = who / 100u % 100u < 8u; out++; o->came++;
    }
}

/* ---- trouble ---------------------------------------------------------------------------------------------------------------------------------------------------- */
static int here(const CampusFolk *f) { return f->state != CAMPUS_GONE && f->state != CAMPUS_DOWN; }
static void flee(BigoCampusLife *o, CampusFolk *f, float u, float v, unsigned now) {      /* away from (u, v): the far end of wherever that way leads */
    if ((f->state == CAMPUS_RUNS || f->state == CAMPUS_COWERS) && until(f->until_ms, now)) return;
    { int m = (int)(f - o->folk) - CAMPUS_EXTRAS; if (m >= 0 && o->mind[m].lift) return; }      /* in a lift there is nowhere to run to */
    float du = f->u - u, dv = f->v - v, d = hypotf(du, dv) + 0.01f; int best = -1; float bs = -1e9f;
    for (int t = 0; t < 7; t++) { float a = ((float)t - 3.0f) * 0.55f, c = cosf(a), s = sinf(a), gu = f->u + (du * c - dv * s) / d * 120.0f, gv = f->v + (du * s + dv * c) / d * 120.0f; if (gu < 32 || gv < 32 || gu > 592 || gv > 592) continue; int n = bigo_campus_node(gu, gv, 0); if (n < 0) continue; float w = -fabsf(a) + (float)(next_(o) % 100u) * 0.004f; if (w > bs) { bs = w; best = n; } }
    f->until_ms = now + 3500u; f->place = f->goal = -1;
    f->fetch = f->cup = 0; if (best >= 0 && sent(f, best)) { f->state = CAMPUS_RUNS; return; }
    f->state = CAMPUS_COWERS;
}
void bigo_campus_hurt(BigoRun *r, ServerState *s, int k, int amount, int yours, unsigned now) {
    BigoCampusLife *o = &r->campus; if (k < 0 || k >= CAMPUS_FOLK || amount <= 0) return;
    CampusFolk *f = &o->folk[k]; if (!here(f)) return;
    if (yours && f->job == CAMPUS_GUARD && bigo_lab_blade(r, s, k)) { f->hp = 0; f->state = CAMPUS_DOWN; f->since_ms = now; f->until_ms = now + (unsigned)campus_dead_ms() * 4u; f->down_ms = 0; f->speaks = 0; o->killed++; return; }
    if (yours && f->job == CAMPUS_GUARD) o->cross_ms = now + (unsigned)campus_cross_ms();
    f->hp -= amount; o->alarm_ms = now + (unsigned)campus_alarm_ms(); if (f->hp > 0) return;
    f->state = CAMPUS_DOWN; f->since_ms = now; f->until_ms = now + (unsigned)campus_dead_ms(); f->down_ms = yours ? 0 : now + (unsigned)campus_turn_ms((int)(next_(o) % 100u)); f->speaks = 0; o->killed++;
    if (yours) { r->citizens_killed++; if (r->story.on) bigo_story_crime(r, s, 1, now); }
}
int bigo_campus_ray(const BigoRun *r, float ox, float oy, float oz, float dx, float dy, float dz, float range, float *at) {
    const BigoCampusLife *o = &r->campus; int hit = 0; float l = sqrtf(dx * dx + dy * dy + dz * dz); if (!o->on || l < 0.001f) return 0; dx /= l; dy /= l; dz /= l;
    for (int k = 0; k < CAMPUS_FOLK; k++) {
        const CampusFolk *f = &o->folk[k]; if (!here(f)) continue;
        float rx = f->wx - ox, rz = f->wz - oz, flat = dx * dx + dz * dz, t = flat > 1e-5f ? (rx * dx + rz * dz) / flat : 0.0f; if (t <= 0 || t >= range) continue;
        float px = ox + dx * t - f->wx, pz = oz + dz * t - f->wz, h = oy + dy * t - f->wy, tall = f->state == CAMPUS_COWERS ? HU(4.0f) : f->state == CAMPUS_STAYS && g_place[f->place].sit ? HUMANOID_SEAT + HU(5.4f) : f->state == CAMPUS_STAYS && g_place[f->place].kind == CAMPUS_AT_COUNTER ? HUMANOID_CRATE + HU(7.4f) : HU(7.4f);
        if (px * px + pz * pz < 1.15f * 1.15f && h > 0.0f && h < tall) { range = t; *at = t; hit = k + 1; }
    }
    return hit;
}
void bigo_campus_bang(BigoRun *r, const BigoCity *c, float x, float y, float z, unsigned now) { const BigoCampus *q = c ? bigo_campus(c) : NULL; if (!q || !r->campus.on) return; bigo_campus_uv(q, x, z, &r->campus.bang_u, &r->campus.bang_v); r->campus.bang_y = y - bigo_campus_y(c); r->campus.bang_ms = now ? now : 1u; }
void bigo_campus_blast(BigoRun *r, ServerState *s, const BigoCity *c, float x, float y, float z, float radius, int damage, unsigned now) {
    BigoCampusLife *o = &r->campus; if (!o->on) return;
    bigo_campus_bang(r, c, x, y, z, now);
    for (int k = 0; k < CAMPUS_FOLK; k++) { const CampusFolk *f = &o->folk[k]; float d = sqrtf((f->wx - x) * (f->wx - x) + (f->wy + 3 - y) * (f->wy + 3 - y) + (f->wz - z) * (f->wz - z)); if (here(f) && d < radius) bigo_campus_hurt(r, s, k, (int)((float)damage * (1.0f - 0.7f * d / radius)), 1, now); }
}
/* the nearest of them to one of the dead: what it might rather have than you */
int bigo_campus_foe(const BigoRun *r, const PlayerState *p, float reach, float *x, float *z) {
    const BigoCampusLife *o = &r->campus; float best = reach * reach; int at = 0; if (!o->on) return 0;
    for (int k = 0; k < CAMPUS_FOLK; k++) { const CampusFolk *f = &o->folk[k]; if (!here(f) || fabsf(f->wy - p->y) > 5.0f) continue; float d2 = (f->wx - p->x) * (f->wx - p->x) + (f->wz - p->z) * (f->wz - p->z); if (d2 < best) { best = d2; at = k + 1; *x = f->wx; *z = f->wz; } }
    return at;
}
static void trouble(BigoRun *r, ServerState *s, const BigoCampus *q, float G, unsigned now) {
    BigoCampusLife *o = &r->campus; float fear = (float)campus_fear_u(), bang = (float)campus_bang_u();
    if (o->bang_ms) { o->bang_ms = 0; if (o->bang_y < -4.0f) o->cross_ms = now + (unsigned)campus_cross_ms();      /* (down in the vault) */
        for (int k = 0; k < CAMPUS_FOLK; k++) { CampusFolk *f = &o->folk[k]; if (!here(f) || f->job == CAMPUS_GUARD || hypotf(f->u - o->bang_u, f->v - o->bang_v) + 3.0f * fabsf(f->y - o->bang_y) > bang) continue; o->alarm_ms = now + (unsigned)campus_alarm_ms(); flee(o, f, o->bang_u, o->bang_v, now); } }
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i]; if (!p->active || p->state == STATE_DEAD || witness_ai_role_for_player(i) != WITNESS_AI_ROLE_ZOMBIE) continue;
        float u, v; bigo_campus_uv(q, p->x, p->z, &u, &v); if (u < -30 || v < -30 || u > CAMPUS_SIZE + 30 || v > CAMPUS_SIZE + 30) continue;
        for (int k = 0; k < CAMPUS_FOLK; k++) {
            CampusFolk *f = &o->folk[k]; if (!here(f) || fabsf(f->y - (p->y - G)) > 7.0f) continue; float d = hypotf(f->u - u, f->v - v);
            if (d < 3.7f && !until(f->bite_ms, now)) { f->bite_ms = now + (unsigned)campus_bite_ms(); bigo_campus_hurt(r, s, k, campus_bite(), 0, now); if (!here(f)) continue; }
            if (d < fear && f->job != CAMPUS_GUARD) { o->alarm_ms = now + (unsigned)campus_alarm_ms(); flee(o, f, u, v, now); }
        }
    }
}

/* ---- the guards -------------------------------------------------------------------------------------------------------------------------------------------------------- */
static int seen_from(const CampusFolk *f, float u, float v, float y, int low) { return fabsf(f->y - y) < 5.0f && bigo_campus_looks(f->u, f->v, u, v, f->y) && !(f->y < -20.0f && bigo_campus_hides(f->u, f->v, u, v, f->y, low)); }
static void guard(BigoRun *r, ServerState *s, const BigoCampus *q, float G, CampusFolk *f, unsigned now, float dt) {
    BigoCampusLife *o = &r->campus; const PlayerState *h = &s->players[0]; float far_ = (float)campus_guard_u(), u = 0, v = 0, best = far_;
    if (!until(f->next_ms, now) || f->foe == 0) {      /* who is it now */
        int was = f->foe; f->foe = 0; if (f->next_ms == 0 || !until(f->next_ms, now)) f->next_ms = now + 180u;
        if (until(o->cross_ms, now) && h->state != STATE_DEAD && !h->in_vehicle) { bigo_campus_uv(q, h->x, h->z, &u, &v); float d = hypotf(u - f->u, v - f->v); if (d < best && seen_from(f, u, v, h->y - G, h->crouching)) { best = d; f->foe = -1; o->eyes_ms = now ? now : 1u; } }
        for (int i = 1; i < MAX_CLIENTS; i++) { const PlayerState *p = &s->players[i]; if (!p->active || p->state == STATE_DEAD || witness_ai_role_for_player(i) != WITNESS_AI_ROLE_ZOMBIE || fabsf(p->y - f->wy) > 5.0f) continue; float d = hypotf(p->x - f->wx, p->z - f->wz); if (d >= best) continue; bigo_campus_uv(q, p->x, p->z, &u, &v); if (seen_from(f, u, v, p->y - G, 0)) { best = d; f->foe = i; } }
        if (!f->foe) return;
        if (!was) { f->next_ms = now + 420u; return; }      /* he has to draw */
        const PlayerState *p = &s->players[f->foe > 0 ? f->foe : 0]; int moves = h->crouching ? 2 : h->vx * h->vx + h->vz * h->vz > 0.04f ? 1 : 0, hit = !o->quiet && (int)(next_(o) % 100u) < campus_guard_pct(f->foe > 0, (int)best, moves); float miss = hit ? 0.0f : 2.4f;
        f->next_ms = now + (unsigned)campus_guard_ms((int)(next_(o) % 100u)); f->shot_ms = o->shot_ms = now; o->shots++; o->hits += hit; o->shot_x = f->wx; o->shot_y = f->wy + HUMANOID_GUN; o->shot_z = f->wz;
        bigo_run_fx(r, BIGO_FX_SHOT, f->wx, f->wy + HUMANOID_GUN, f->wz, p->x + miss, p->y + HUMANOID_CHEST, p->z - miss, (float)hit, now, 160u);
        if (hit) { if (f->foe > 0) witness_ai_npc_hit(s, f->foe, campus_guard_dmg(), p->x - f->wx, p->z - f->wz, now); else witness_ai_hurt_hero(s, campus_guard_hits(), h->x - f->wx, h->z - f->wz, now); }
    }
    const PlayerState *p = &s->players[f->foe > 0 ? f->foe : 0]; bigo_campus_uv(q, p->x, p->z, &u, &v); f->yaw = wrap(f->yaw + wrap(atan2f(u - f->u, v - f->v) * 57.29578f - f->yaw) * (dt * 9.0f > 1 ? 1 : dt * 9.0f));
}

/* does one of them look at you: what is before him, or whoever stands next to him */
static int watched(BigoCampusLife *o, const You *y, int low) {
    int by = 0; o->watched_d = 1e9f;
    for (int k = 0; k < CAMPUS_FOLK; k++) {
        const CampusFolk *f = &o->folk[k]; if ((f->state != CAMPUS_STAYS && f->state != CAMPUS_WALKS) || f->job != CAMPUS_GUARD) continue;
        float du = y->u - f->u, dv = y->v - f->v, d = hypotf(du, dv), a = (f->yaw + f->turn) * 0.0174533f; if (d > (float)campus_guard_u() || d >= o->watched_d || !seen_from(f, y->u, y->v, y->y, low)) continue;
        if (d < (float)clothes_near_u() || du * sinf(a) + dv * cosf(a) > d * 0.01f * (float)clothes_front_pct()) { by = 1 + k; o->watched_d = d; }
    }
    return by;
}

/* ---- lifts --------------------------------------------------------------------------------------------------------------------------------------------------------- */
/* in banks: two rows of four either side of the Helix' court, two in every other house with a stair. Where: PARENA bigo_campus_plans, campus-lift, out of the same
 * drawings as the shafts */
typedef CampusShaft Shaft;
static const Shaft *shaft_of(int k) {
    static Shaft t[CAMPUS_LIFTS]; static int made;
    if (!made) { made = 1; for (int m = 0; m < CAMPUS_LIFTS; m++) { const CampusHouse *h = bigo_campus_house(campus_lift(m, 0)); t[m] = (Shaft){ campus_lift(m, 0), campus_lift(m, 3), campus_lift(m, 4), h->u0 + (float)campus_lift(m, 1) * CAMPUS_CELL, h->v0 + (float)campus_lift(m, 2) * CAMPUS_CELL }; } }
    return &t[k];
}
const CampusShaft *campus_shaft(int k) { return shaft_of(k); }
#define LIFT_HALF 3.9f
static const BigoCampusLife *g_lift_life; static const BigoCity *g_lift_city;
void bigo_campus_solid(const BigoCampusLife *o, const BigoCity *c) { g_lift_life = o; g_lift_city = c; }
static void shaft(int k, float *u, float *v) { *u = shaft_of(k)->u; *v = shaft_of(k)->v; }
void bigo_campus_lift_at(int k, float *u, float *v, int *gate) { shaft(k, u, v); if (gate) *gate = shaft_of(k)->gate; }
int bigo_campus_lift_house(int k) { return shaft_of(k)->h; }
/* the one of its bank that (v) is before, or in: they stand wall to wall, eight units apart */
static int nearest(int k, float v) { for (int m = 0; m < CAMPUS_LIFTS; m++) if (m != k && shaft_of(m)->bank == shaft_of(k)->bank && fabsf(v - shaft_of(m)->v) < fabsf(v - shaft_of(k)->v)) return 0; return 1; }
static int in_shaft(int k, float u, float v, float more) { float a, b; shaft(k, &a, &b); return fabsf(u - a) < LIFT_HALF + more && fabsf(v - b) < LIFT_HALF + more; }
void bigo_campus_solid_push(PlayerState *p, float was_y) {      /* after the walls have had their say: a lift's floor carries you, and its gate is shut where it is not */
    const BigoCampusLife *o = g_lift_life; const BigoCity *c = g_lift_city; const BigoCampus *q = o && o->on && c && c->built ? bigo_campus(c) : NULL; (void)was_y; if (!q) return;
    float u, v, G = bigo_campus_y(c); bigo_campus_uv(q, p->x, p->z, &u, &v); int in = bigo_campus_in(u, v, 0, NULL, NULL, NULL); if (in < 0 || p->y > G + CAMPUS_STOREY * (float)bigo_campus_house(in)->hi) return;
    if (in == CAMPUS_HELIX && p->y < G - 3.0f) for (int k = 0; k < lab_doors() && k < CAMPUS_SEALS; k++) {      /* the lab's doors, for whoever they are shut to */
        const CampusHouse *w = bigo_campus_house(in); int axis = lab_door(k, 3); float a = w->u0 + ((float)lab_door(k, 1) + (axis ? 0.5f : 1.0f)) * CAMPUS_CELL, b = w->v0 + ((float)lab_door(k, 2) + (axis ? 1.0f : 0.5f)) * CAMPUS_CELL, y = p->y - G - CAMPUS_STOREY * (float)lab_door(k, 0);
        float side = axis ? u - a : v - b, along = axis ? v - b : u - a; if (o->seal[k] > 0.55f || y < -2.0f || y > 11.0f || fabsf(along) > 4.6f || fabsf(side) >= 1.5f) continue;
        float to = side >= 0 ? 1.5f : -1.5f, x, z, ax, az, bx, bz; if (axis) u = a + to; else v = b + to; bigo_campus_at(q, u, v, &x, &z); p->x = x; p->z = z;
        bigo_campus_at(q, 0, 0, &ax, &az); bigo_campus_at(q, axis ? 1.0f : 0.0f, axis ? 0.0f : 1.0f, &bx, &bz); float in_ = p->vx * (bx - ax) + p->vz * (bz - az); if (in_ * to < 0) { p->vx -= in_ * (bx - ax); p->vz -= in_ * (bz - az); }
    }
    for (int k = 0; k < CAMPUS_LIFTS; k++) {
        if (shaft_of(k)->h != in || !nearest(k, v)) continue;
        const CampusLift *l = &o->lift[k]; float a, b, floor_ = G + l->y, y = p->y - G; shaft(k, &a, &b);
        float gu = a + (float)shaft_of(k)->gate * 6.0f, side = (u - gu) * (float)shaft_of(k)->gate; int s = (int)floorf((y + 1.5f) / CAMPUS_STOREY), open = l->at == s && l->open > 0.6f && fabsf(y - CAMPUS_STOREY * (float)s) < 2.5f;
        if (fabsf(v - b) < 4.9f && fabsf(side) < 1.5f && !open && y > -1.0f) {      /* the gate */
            float to = side >= 0 ? 1.5f : -1.5f, x, z; if (l->at == s && l->open <= 0.6f && fabsf(side) < 1.5f && u != u) to = side; bigo_campus_at(q, gu + to * (float)shaft_of(k)->gate, v, &x, &z); p->x = x; p->z = z; u = gu + to * (float)shaft_of(k)->gate;
            float ax, az, bx, bz; bigo_campus_at(q, 0, 0, &ax, &az); bigo_campus_at(q, 1, 0, &bx, &bz); float along = p->vx * (bx - ax) + p->vz * (bz - az); if (along * to * (float)shaft_of(k)->gate < 0) { p->vx -= along * (bx - ax); p->vz -= along * (bz - az); }
        }
        if (!in_shaft(k, u, v, 2.0f)) continue;
        if (y > l->y - 2.0f && y < l->y + 9.0f) {      /* its own walls: the hole in the floors is no wider than it is. Out by the gate, when that is open */
            float g = (float)shaft_of(k)->gate, du = (u - a) * g, dv = v - b, most = l->open > 0.6f && l->at >= 0 ? 9.0f : 2.95f, hu = du < -2.95f ? -2.95f : du > most ? most : du, hv = dv < -2.95f ? -2.95f : dv > 2.95f ? 2.95f : dv;
            if (hu != du || hv != dv) { float x, z; u = a + hu * g; v = b + hv; bigo_campus_at(q, u, v, &x, &z); p->x = x; p->z = z; }
        }
        if (!in_shaft(k, u, v, 0.4f)) continue;
        if (p->y <= floor_ + 0.02f ? p->y > floor_ - 9.5f : p->y < floor_ + 1.3f && l->v < 0 && p->vy <= 0.05f) { p->y = floor_; if (p->vy < 0) p->vy = 0; p->on_ground = 1; }      /* (somebody under it is on it, the next moment) */
        else if (p->y + HUMANOID_TALL > floor_ + 10.3f && p->y < floor_ + 10.3f) { p->y = floor_ + 10.2f - HUMANOID_TALL; if (p->vy > 0) p->vy = 0; }
    }
}
int bigo_campus_lift_go(BigoRun *r, int k, int storey, unsigned now) {
    if (k < 0 || k >= CAMPUS_LIFTS || storey < 0 || storey >= bigo_campus_house(shaft_of(k)->h)->hi) return 0;
    CampusLift *l = &r->campus.lift[k]; if (l->at == storey) { l->left_ms = now; return 0; } l->to = storey; r->campus.rides++; return 1;
}
static void lifts(BigoRun *r, const PlayerState *p, const You *y, unsigned now, float dt) {
    BigoCampusLife *o = &r->campus; float near_ = (float)campus_lift_near_cu() * 0.01f, top = CAMPUS_STOREY * 1000.0f / (float)campus_lift_ms() * 1.7f, door = dt * 1000.0f / (float)campus_lift_door_ms(); o->riding = 0;
    for (int k = 0; k < CAMPUS_LIFTS; k++) if (p->state != STATE_DEAD && y->h == shaft_of(k)->h && in_shaft(k, y->u, y->v, 0.0f) && nearest(k, y->v) && fabsf(y->y - o->lift[k].y) < 4.0f) o->riding = k + 1;
    int riders[CAMPUS_LIFTS] = { 0 }, moving[CAMPUS_LIFTS] = { 0 }; campus_minds_lifts(o, y, riders, moving, now);
    /* you are at the gates of a bank: the nearest free one of it comes, unless one is there or on its way */
    int calls = -1, idle = 0;
    if (!o->riding && y->h >= 0 && y->s >= 0) for (int k = 0; k < CAMPUS_LIFTS; k++) { const Shaft *q = shaft_of(k); float gu = q->u + (float)q->gate * 6.0f; if (q->h == y->h && (y->u - gu) * (float)q->gate > -1.0f && hypotf(y->u - gu, y->v - q->v) < near_) calls = q->bank; }
    if (calls >= 0) {
        int best = -1, comes = 0; float bd = 1e9f;
        for (int k = 0; k < CAMPUS_LIFTS; k++) if (shaft_of(k)->bank == calls) { const CampusLift *l = &o->lift[k]; if (l->to == y->s) comes = 1; float d = fabsf(l->y - y->y) + 0.1f * fabsf(shaft_of(k)->v - y->v) + (riders[k] || moving[k] ? 500.0f : 0.0f); if (l->at >= 0 && l->to == l->at && d < bd) { bd = d; best = k; } }
        if (!comes && best >= 0) o->lift[best].to = y->s;
    }
    /* and now and then one goes by itself. Never yours, and never the last that stands open where you wait */
    if (y->h >= 0 && !until(o->idle_ms, now)) {
        o->idle_ms = now + (unsigned)campus_lift_idle_ms((int)(next_(o) % 100u)); int k = (int)(next_(o) % CAMPUS_LIFTS); const Shaft *q = shaft_of(k); CampusLift *l = &o->lift[k];
        for (int m = 0; m < CAMPUS_LIFTS; m++) idle += shaft_of(m)->bank == q->bank && o->lift[m].to == l->at && o->lift[m].at == l->at;
        int near_it = hypotf(y->u - q->u, y->v - q->v) < 13.0f && fabsf(y->y - l->y) < 8.0f; if (q->h == y->h && !riders[k] && !moving[k] && o->riding != k + 1 && l->at >= 0 && l->to == l->at && !near_it && (l->at != y->s || calls != q->bank || idle > 1)) l->to = (int)(next_(o) % (unsigned)bigo_campus_house(q->h)->hi);
    }
    for (int k = 0; k < CAMPUS_LIFTS; k++) {
        CampusLift *l = &o->lift[k];
        float want_ = CAMPUS_STOREY * (float)l->to;
        if (l->at >= 0 && l->to != l->at && moving[k]) { l->v = 0; l->open += door; if (l->open > 1) l->open = 1; }      /* not in somebody's face */
        else if (l->at >= 0 && l->to != l->at) { l->open -= door; if (l->open <= 0) { l->open = 0; l->at = -99; } l->v = 0; }
        else if (l->at < 0) {                                                                             /* on its way: gently off, gently in */
            float d = want_ - l->y, far_ = fabsf(d), v = sqrtf(2.0f * 26.0f * far_); if (v > top) v = top; if (v < 1.2f) v = 1.2f; float w = d > 0 ? v : -v, dv = 26.0f * dt; l->v += w - l->v > dv ? dv : w - l->v < -dv ? -dv : w - l->v;
            if (fabsf(l->v * dt) >= far_) { l->y = want_; l->v = 0; l->at = l->to; l->left_ms = now; } else l->y += l->v * dt;
        } else { l->v = 0; l->open += door; if (l->open > 1) l->open = 1; }
    }
}

/* ---- counters, and gold ------------------------------------------------------------------------------------------------------------------------------------------------ */
static const float GOLD_AT[6][2] = { { 30, 12 }, { 32, 12 }, { 34, 12 }, { 30, 16 }, { 32, 16 }, { 34, 16 } };
void bigo_campus_gold_at(int k, float *u, float *v) { const CampusHouse *h = bigo_campus_house(CAMPUS_HELIX); k = k < 0 ? 0 : k % 6; *u = h->u0 + (GOLD_AT[k][0] + 0.5f) * CAMPUS_CELL; *v = h->v0 + (GOLD_AT[k][1] + 0.5f) * CAMPUS_CELL; }
int  bigo_campus_golds(void) { return 6; }
static void stand_by(BigoRun *r, const You *y) {
    BigoCampusLife *o = &r->campus; o->shop = 0; o->gold_at = 0; float bd = 13.5f;
    if (r->story.on) { if (r->story.gold && r->story.day >= r->story.gold_day + campus_gold_days()) r->story.gold = 0; o->gold_bits = r->story.gold; }
    if (y->h >= 0) for (int k = 0; k < g_places; k++) {      /* on the other side of a counter somebody stands behind */
        const CampusPlace *p = &g_place[k]; if (p->kind != CAMPUS_AT_COUNTER || p->h != y->h || p->s != y->s || campus_shop_price(p->digit) <= 0) continue;
        float a = p->yaw * 0.0174533f, du = y->u - p->u, dv = y->v - p->v, ahead = du * sinf(a) + dv * cosf(a), side = du * cosf(a) - dv * sinf(a), d = hypotf(ahead, side * 1.3f); if (ahead < 5.0f || fabsf(side) > 8.0f || d >= bd) continue; bd = d; o->shop = p->digit; o->shop_place = k;
    }
    if (y->h == CAMPUS_HELIX && y->s < 0) { float gd = 5.5f; for (int k = 0; k < 6; k++) { float u, v; bigo_campus_gold_at(k, &u, &v); float d = hypotf(y->u - u, y->v - v); if (!(o->gold_bits >> k & 1u) && d < gd) { gd = d; o->gold_at = k + 1; } } }
}
/* somebody is there to serve you */
int bigo_campus_open_now(const BigoRun *r) { const BigoCampusLife *o = &r->campus; for (int k = 0; k < CAMPUS_FOLK; k++) if (o->shop && o->folk[k].state == CAMPUS_STAYS && o->folk[k].place == o->shop_place) return 1; return 0; }
/* E at a counter, or at the gold. 1: you got something; -1: you did not (money, or it is not your turn yet); 0: there is nothing here for you */
int bigo_campus_use(BigoRun *r, ServerState *s, unsigned now) {
    BigoCampusLife *o = &r->campus; PlayerState *h = &s->players[0]; if (!o->on || h->state == STATE_DEAD || h->in_vehicle) return 0;
    if (r->lab.at) return bigo_lab_use(r, s, now);
    if (o->gold_at) {
        int quiet = clothes_take(clothes_staff(r->clothes.wears), o->watched, bigo_clothes_known(r, r->clothes.wears));      /* he works here, and nobody looked */
        o->gold_bits |= 1u << (o->gold_at - 1); o->golds++; o->gold_ms = now ? now : 1u;
        if (quiet) { r->clothes.taken++; bigo_run_toast(r, now, "NOBODY SAW YOU TAKE IT"); }
        else { o->cross_ms = now + (unsigned)campus_cross_ms(); o->alarm_ms = now + (unsigned)campus_alarm_ms(); o->eyes_ms = now ? now : 1u; bigo_clothes_remember(r); }
        if (r->story.on) { r->story.gold = o->gold_bits; r->story.gold_day = r->story.day; bigo_story_earn(r, campus_gold_dollars(), now); if (!quiet) bigo_story_wanted(r, h->x, h->y, h->z, r->story.stars + campus_gold_heat() > 5 ? 5 : r->story.stars + campus_gold_heat() < 2 ? 2 : r->story.stars + campus_gold_heat(), now); } else bigo_run_gain_biomatter(r, campus_gold_xp(), now);
        o->gold_at = 0; return 1;
    }
    if (r->barista.at) return bigo_barista_use(r, s, now);
    if (!o->shop || !bigo_campus_open_now(r)) return 0;
    int n = o->shop, price = campus_shop_price(n);
    if (r->story.on ? r->story.money < price : until(o->served_ms[n], now)) { o->no_ms = now ? now : 1u; return -1; }
    if (r->story.on) { bigo_story_earn(r, -price, now); r->story.did |= BIGO_DID_LUNCH; } else o->served_ms[n] = now + (unsigned)campus_served_ms();
    h->health += campus_shop_heal(n); if (h->health > r->max_hp) h->health = r->max_hp;
    h->shield += campus_shop_shield(n); if (h->shield > 100) h->shield = 100;
    if (campus_shop_awake_s(n)) o->awake_ms = now + (unsigned)campus_shop_awake_s(n) * 1000u;
    o->bought = n; o->meals++; o->no_ms = 0; return 1;
}
/* wide awake: how much faster than otherwise */
float bigo_campus_pace(const BigoRun *r, unsigned now) { return r->campus.awake_ms && until(r->campus.awake_ms, now) ? 1.0f + (float)campus_awake_pct() * 0.01f : 1.0f; }

/* ---- the robot's guests: whoever sits in the lobby would like a coffee now and then, and gets up for it when it stands there ---- */
int barista_guest_u(void); int barista_guest_ms(int); int barista_home(int);
static int would_like(const CampusFolk *f) { if (f->state != CAMPUS_STAYS || f->cup || f->holds || f->job == CAMPUS_GUARD || f->job == CAMPUS_SERVES) return 0; const CampusPlace *p = &g_place[f->place]; return p->sit && p->h == barista_home(0) && p->s == barista_home(1); }
static void robot(BigoRun *r, const You *y, int alive, unsigned now, float dt) {
    BigoCampusLife *o = &r->campus; BigoBarista *b = &r->barista; float m[3] = { 1.33f, 0, 0 }, u, v, up; bigo_barista_spot(m, &u, &v, &up); int best = -1; float bd = (float)barista_guest_u();
    for (int k = 0; k < CAMPUS_FOLK; k++) if (would_like(&o->folk[k])) { float d = hypotf(o->folk[k].u - u, o->folk[k].v - v); if (d < bd) { bd = d; best = k; } }
    if (!b->rng) b->rng = o->rng ^ 0xBA215u; if (b->guest && !o->folk[b->guest - 1].fetch) b->guest = 0;
    int out = b->cup == BARISTA_CUP_OUT, was = b->served; bigo_barista_tick(b, y->u, y->v, y->y, y->h, y->s, alive, best >= 0 && !until(b->guest_ms, now), now, dt); (void)was;
    if (out && b->cup == BARISTA_CUP_OUT && best >= 0 && !b->ordered && !b->near_ && !b->guest && !until(b->guest_ms, now) && now - b->out_ms > 1500u && !until(o->alarm_ms, now)) {
        CampusFolk *f = &o->folk[best]; int seat = f->place, n = bigo_campus_node(u, v, 0); if (n >= 0 && sent(f, n)) { f->fetch = 1 + seat; f->fetch_ms = 0; f->goal = -1; f->place = -1; b->guest = best + 1; b->guest_ms = now + (unsigned)barista_guest_ms((int)(next_(o) % 100u)); } else b->guest_ms = now + 20000u;
    }
    if (b->at) { o->shop = 0; if (!o->gold_at) o->shop_place = -1; }
}

/* ---- every frame --------------------------------------------------------------------------------------------------------------------------------------------------------- */
static void live(BigoRun *r, ServerState *s, const You *y, CampusFolk *f, unsigned now, float dt) {
    BigoCampusLife *o = &r->campus; int me = (int)(f - o->folk); float look = 0; f->speaks = 0; int idles = f->job != CAMPUS_GUARD; if (idles) campus_human(o, f, y, 15, 100, &look, now);
    switch (f->state) {
    case CAMPUS_WALKS: {
        float du = y->u - f->u, dv = y->v - f->v, d = hypotf(du, dv), a = f->yaw * 0.0174533f;
        if (d < 4.6f && fabsf(y->y - f->y) < 5.0f && du * sinf(a) + dv * cosf(a) > 0.5f) { if (!f->wait_ms) f->wait_ms = now ? now : 1u; if (now - f->wait_ms < 1800u) { look = wrap(atan2f(du, dv) * 57.29578f - f->yaw); break; } } else if (d > 8.0f) f->wait_ms = 0;
        if (f->foe || (idles && !f->fetch && until(f->hm.still_ms, now))) break;                                                   /* a guard who has somebody in his sights stands; and anybody stops now and then */
        if (!walk(f, f->pace * (f->late ? 2.0f : 1.0f), dt)) break;
        if (f->fetch) {      /* at the bar: their cup, a moment, and back to where they sat */
            BigoBarista *b = &r->barista; f->wait_ms = now ? now : 1u; f->yaw = wrap(f->yaw + wrap(180.0f - f->yaw) * (dt * 8.0f > 1 ? 1 : dt * 8.0f)); if (!f->fetch_ms) f->fetch_ms = now ? now : 1u; if (now - f->fetch_ms < 1100u) break;
            if (b->cup == BARISTA_CUP_OUT && !b->ordered) { b->cup = BARISTA_CUP_NONE; b->served++; b->clinks++; f->cup = 1; } if (b->guest == me + 1) b->guest = 0;
            int seat = f->fetch - 1; f->fetch = 0; f->wait_ms = 0; if (!taken(o, seat) && goes(f, seat)) break;
        }
        if (f->goal >= 0) { settle(o, f, f->goal, now); break; }
        f->state = CAMPUS_GONE; o->left++; return; }
    case CAMPUS_RUNS: if (walk(f, (float)campus_run_cu((int)(f->who / 100u % 100u)) * 0.01f, dt)) { if (hypotf(f->u - y->u, f->v - y->v) > 70.0f) { f->state = CAMPUS_GONE; o->left++; return; } f->state = CAMPUS_COWERS; f->until_ms = now + 9000u; } break;
    case CAMPUS_COWERS: if (!until(f->until_ms, now) && !until(o->alarm_ms, now)) { int to = any_node(o, y, 60.0f, 200.0f); if (to < 0 || !sent(f, to)) f->state = CAMPUS_GONE; } break;
    case CAMPUS_DOWN:
        if (f->down_ms && !until(f->down_ms, now)) { f->down_ms = 0; if (!o->quiet && witness_ai_spawn_turned(s, &f->look, f->wx, f->wy + 0.2f, f->wz, f->wyaw, now) > 0) { o->turned++; f->state = CAMPUS_GONE; } }
        else if (!f->down_ms && !until(f->until_ms, now)) f->state = CAMPUS_GONE;
        return;
    case CAMPUS_STAYS: {
        const CampusPlace *p = &g_place[f->place]; if (p->kind == CAMPUS_AT_FLOOR) { campus_turns(f, p->yaw + 70.0f * sinf((float)now * 0.0011f + (float)(f->who % 7u)), dt); look = 0; } else if (!f->foe) f->yaw = wrap(f->yaw + wrap(p->yaw + (p->kind == CAMPUS_AT_POST && p->s < 0 && !p->digit ? (float)clothes_turned((int)(now & 0x3fffffffu), f->place) : 0.0f) - f->yaw) * (dt * 6.0f > 1 ? 1 : dt * 6.0f));
        /* whoever is by them: they take turns */
        int with = -1; float bd = p->kind == CAMPUS_AT_HALL ? 0 : 7.4f; for (int k = 0; k < CAMPUS_FOLK; k++) { const CampusFolk *q = &o->folk[k]; if (k == me || q->state != CAMPUS_STAYS || fabsf(q->y - f->y) > 1.5f) continue; float d = hypotf(q->u - f->u, q->v - f->v); if (d < bd) { bd = d; with = k; } }
        if (p->kind == CAMPUS_AT_BOARD) { f->speaks = now / 5200u % 3u != 2u; look = f->speaks ? 26.0f * sinf((float)now * 0.0007f) : 0; }
        else if (p->kind == CAMPUS_AT_FLOOR) ;
        else if (p->kind == CAMPUS_AT_COUNTER && f->greet_ms && now - f->greet_ms < 1500u) { f->speaks = 1; look = 0; }
        else if (p->kind == CAMPUS_AT_COUNTER && o->shop && o->shop_place == f->place) { look = wrap(atan2f(y->u - f->u, y->v - f->v) * 57.29578f - f->yaw); f->speaks = o->bought && now / 900u % 4u == 0u; }
        else if (with >= 0 && p->kind != CAMPUS_AT_DESK && p->kind != CAMPUS_AT_POST) { unsigned lo = (unsigned)(me < with ? me : with), t = now / (unsigned)campus_word_ms(); f->speaks = ((t + lo) & 1u) == (me < with ? 0u : 1u) && mix(f->who, t / 5u) % 100u < 74u; look = wrap(atan2f(o->folk[with].u - f->u, o->folk[with].v - f->v) * 57.29578f - f->yaw); }
        else if (hypotf(y->u - f->u, y->v - f->v) < 13.0f && fabsf(y->y - f->y) < 6.0f && p->kind != CAMPUS_AT_HALL && f->who / 7u % 100u < 45u) look = wrap(atan2f(y->u - f->u, y->v - f->v) * 57.29578f - f->yaw);
        { int b = round_of(f->place); if (b >= 0 && !f->foe && !until(f->until_ms, now)) { f->pace = 9.0f; if (goes(f, b)) break; f->until_ms = now + 5000u; } }
        if (!until(f->until_ms, now) && p->kind != CAMPUS_AT_COUNTER && p->kind != CAMPUS_AT_POST) {      /* done here */
            int again = -1; if ((int)(next_(o) % 100u) < campus_again_pct()) for (int t = 0; t < 40 && again < 0; t++) { int k = (int)(next_(o) % (unsigned)g_places); const CampusPlace *w = &g_place[k]; if (w->kind < CAMPUS_AT_COUNTER && want(y, w) < 1e8f && busy(o, 77u, k) && !taken(o, k)) again = k; }
            if (again >= 0 && goes(f, again)) break;
            int to = any_node(o, y, 90.0f, 260.0f); f->goal = -1; if (to < 0 || !sent(f, to)) { if (!in_sight(y, f->u, f->v, p->h, p->s)) { f->state = CAMPUS_GONE; o->left++; return; } f->until_ms = now + 5000u; } else f->place = -1;
        }
        break; }
    default: return;
    }
    if (fabsf(look) > 100.0f) look = 0; look = look > 62 ? 62 : look < -62 ? -62 : look; float k = dt * 6.0f; f->turn += (look - f->turn) * (k > 1 ? 1 : k);
}
void bigo_campus_life_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now, float dt) {
    BigoCampusLife *o = &r->campus; const PlayerState *h = &s->players[0]; const BigoCampus *q = c && c->built ? bigo_campus(c) : NULL; int was = o->on; o->on = 0; o->shop = o->gold_at = o->riding = 0; r->barista.at = r->barista.near_ = 0;
    if (!q) return;
    You y; bigo_campus_uv(q, h->x, h->z, &y.u, &y.v); if (y.u < -190 || y.v < -190 || y.u > CAMPUS_SIZE + 190 || y.v > CAMPUS_SIZE + 190) { if (was) for (int k = 0; k < CAMPUS_FOLK; k++) o->folk[k].state = CAMPUS_GONE; return; }
    places(); float G = bigo_campus_y(c), a = h->yaw * 0.0174533f, au, av; y.y = h->y - G; y.h = bigo_campus_in(y.u, y.v, y.y, &y.s, NULL, NULL); if (y.h < 0) y.s = 0;
    { float x0, z0; bigo_campus_at(q, y.u, y.v, &x0, &z0); bigo_campus_uv(q, x0 - sinf(a), z0 - cosf(a), &au, &av); y.fu = au - y.u; y.fv = av - y.v; }
    o->on = 1; o->minute = day_night_clock_minute_of_day(&s->story_clock); { static int last; if (was && o->minute + 600 < last) o->day++; last = o->minute; }
    if (!was) { o->rng = c->seed * 2654435761u ^ now; o->look_ms = 0; for (int k = 0; k < CAMPUS_LIFTS; k++) { CampusLift *l = &o->lift[k]; if (l->at == 0 && l->open == 0 && l->y == 0) { l->to = l->at = 0; l->open = 1; } } }
    if (!o->look_ms || now - o->look_ms > 260u) { int first = !was || !o->look_ms || hypotf(y.u - o->look_u, y.v - o->look_v) > 60.0f; o->look_ms = now ? now : 1u; o->look_u = y.u; o->look_v = y.v; if (first && was) for (int k = 0; k < CAMPUS_EXTRAS; k++) if (o->folk[k].state != CAMPUS_DOWN) o->folk[k].state = CAMPUS_GONE; population(o, c->seed ^ 0xCA3Bu, &y, first, now); }
    if (!was) o->minds_on = 0;
    lifts(r, h, &y, now, dt); trouble(r, s, q, G, now); o->here = 0; campus_sides(o, &y, dt);
    for (int k = 0; k < CAMPUS_EXTRAS; k++) { CampusFolk *f = &o->folk[k]; if (f->state == CAMPUS_GONE) continue; if (f->job == CAMPUS_GUARD && (f->state == CAMPUS_STAYS || f->state == CAMPUS_WALKS)) guard(r, s, q, G, f, now, dt); else f->foe = 0; live(r, s, &y, f, now, dt); if (f->state != CAMPUS_GONE) { o->here++; at_world(q, G, f); } }
    campus_minds_tick(r, &y, now, dt);
    for (int k = CAMPUS_EXTRAS; k < CAMPUS_FOLK; k++) { CampusFolk *f = &o->folk[k]; if (f->state == CAMPUS_GONE) continue; if (f->state == CAMPUS_DOWN) live(r, s, &y, f, now, dt); if (f->state != CAMPUS_GONE) { at_world(q, G, f); if (!f->hid && hypotf(f->u - y.u, f->v - y.v) < 120.0f) o->here++; } }
    if (h->state != STATE_DEAD && !h->in_vehicle) stand_by(r, &y);
    o->watched = watched(o, &y, h->crouching);
    bigo_lab_tick(r, s, c, now, dt);
    robot(r, &y, h->state != STATE_DEAD && !h->in_vehicle, now, dt);
}

