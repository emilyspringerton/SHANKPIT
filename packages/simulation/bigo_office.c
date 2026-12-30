/* bigo_office.c -- see bigo_office.h. Numbers: PARENA folk_rules.prn -> folk_rules.c */
#include "bigo_run.h"
#include "../world/bigo_ground.h"
#include "witness_ai.h"
#include "day_night_clock.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int office_cast_n(void); int office_cast(int); int office_nights(int); int office_comes(int, int); int office_goes(int, int); int office_lunch_pct(int); int office_lunch_at(int); int office_lunch_min(int);
int office_meeting_at(int); int office_meeting_min(void); int office_meeting_pct(void); int office_next(int, int); int office_work_ms(int, int); int office_does_ms(int, int); int office_cup_ms(int, int);
int office_ask_ms(int); int office_sofa_ms(int); int office_visits_pct(void); int office_along_pct(void); int office_turn_ms(int); int office_walk_cu(int, int); int office_run_cu(int); int office_way_cu(void); int office_polite_ms(void);
int office_fear_u(void); int office_bang_u(void); int office_alarm_ms(void); int office_back_ms(int); int office_hp(int); int office_bite(void); int office_bite_cu(void); int office_bite_ms(void); int office_guard_u(void); int office_guard_ms(int);
int office_guard_dmg(void); int office_guard_pct(void); int office_dead_ms(void); int folk_turn_ms(int);

#define SEEN_FROM 230.0f                 /* the hero this near its door: it runs */
#define LEFT_AT 290.0f
static unsigned mix(unsigned a, int k) { a ^= (unsigned)k * 0x9E3779B1u; a ^= a >> 15; a *= 0x2c1b3c6du; a ^= a >> 12; a *= 0x297a2d39u; return a ^ a >> 15; }
static unsigned next_(BigoOfficeLife *o) { unsigned r = o->rng; r ^= r << 13; r ^= r >> 17; r ^= r << 5; return o->rng = r ? r : 1u; }
static int roll(BigoOfficeLife *o) { return (int)(next_(o) % 100u); }
static int until(unsigned ms, unsigned now) { return (int)(ms - now) > 0; }
static int idx(const BigoOfficeLife *o, const BigoFolk *f) { return (int)(f - o->folk); }
static BigoFolk *with(BigoOfficeLife *o, const BigoFolk *f) { return f->with > 0 && f->with <= o->n ? &o->folk[f->with - 1] : NULL; }
static int here(const BigoFolk *f) { return f->state != FOLK_GONE && f->state != FOLK_DOWN; }
static int calm(const BigoFolk *f) { return f->state == FOLK_WALKS || f->state == FOLK_DOES || f->state == FOLK_WITH; }

/* ---- places ------------------------------------------------------------------------------------------------------------------------------- */
/* where this one works */
static int own_place(const BigoOfficeLife *o, const BigoFolk *f) {
    int n = 0; for (int k = 0; k < idx(o, f); k++) n += o->folk[k].job == f->job;
    switch (f->job) {
    case CITIZEN_JOB_DESK: return bigo_office_place(AT_DESK, n % OFFICE_DESKS);
    case CITIZEN_JOB_SECURITY: return bigo_office_place(n == 1 || (n == 2 && o->stays) ? AT_GUARD_SIDE : AT_GUARD, 0);      /* (the third has nights: the front) */
    case CITIZEN_JOB_RECEPTION: return bigo_office_place(AT_RECEPTION, 0);
    case CITIZEN_JOB_ASSISTANT: return bigo_office_place(AT_ASSISTANT, 0);
    case CITIZEN_JOB_CHIEF: return bigo_office_place(AT_CHIEF, 0);
    default: return bigo_office_place(AT_SOFA, n & 1);
    }
}
static int taken(const BigoOfficeLife *o, int place, const BigoFolk *but) {
    for (int k = 0; k < o->n; k++) { const BigoFolk *f = &o->folk[k]; if (f != but && f->state != FOLK_GONE && f->state != FOLK_WITH && f->state != FOLK_RUNS && f->place == place) return 1; }
    return 0;
}
static int free_place(const BigoOfficeLife *o, int kind, const BigoFolk *f) { for (int n = 0; n < 6; n++) { int p = bigo_office_place(kind, n); if (p < 0) return -1; if (!taken(o, p, f)) return p; } return -1; }

/* ---- the way ---------------------------------------------------------------------------------------------------------------------------------- */
static void leg(BigoFolk *f, float x, float y) { if (f->n < BIGO_FOLK_WAY) { f->way[f->n][0] = x; f->way[f->n][1] = y; f->n++; } }
/* from where they are to a node, and on to a place (or -1) */
static void go(BigoFolk *f, int node, int place, unsigned now) {
    int w[OFFICE_NODES], from = f->node;
    if (f->state == FOLK_DOES && f->place >= 0) from = OFFICE_PLACE[f->place].node;
    if (place >= 0) node = OFFICE_PLACE[place].node;
    f->aim = node;
    int n = bigo_office_way(from, node, w, OFFICE_NODES);
    f->n = f->at = 0;
    for (int k = 0; k < n; k++) leg(f, OFFICE_NODE[w[k]][0], OFFICE_NODE[w[k]][1]);
    if (place >= 0) leg(f, OFFICE_PLACE[place].x, OFFICE_PLACE[place].y);
    /* already past the first of them, on the way to the second: no turning round for it */
    if (f->n > 1) { float ax = f->way[1][0] - f->way[0][0], ay = f->way[1][1] - f->way[0][1], bx = f->way[0][0] - f->x, by = f->way[0][1] - f->y; if (hypotf(bx, by) < 7.0f && ax * bx + ay * by < 0.0f && (fabsf(ax) < 0.6f || fabsf(ay) < 0.6f) && f->state == FOLK_WALKS) f->at = 1; }
    f->place = place; f->since_ms = now; f->wait_ms = 0;
    if (f->state != FOLK_RUNS) f->state = FOLK_WALKS;
    f->holds = f->what == DO_COPY || f->what == DO_CHIEF ? 2 : f->what == DO_CUP ? 1 : 0;
}
static void go_do(BigoFolk *f, int what, int place, unsigned now) { f->what = what; f->waves = 0; go(f, 0, place, now); }
static void home(BigoOfficeLife *o, BigoFolk *f, unsigned now) { f->with = 0; go_do(f, DO_WORK, own_place(o, f), now); }
/* let go of whoever this one was talking to */
static void part(BigoOfficeLife *o, BigoFolk *f, unsigned now) {
    BigoFolk *q = with(o, f);
    if (q && q->with == idx(o, f) + 1) { q->with = 0; if (q->state == FOLK_WITH) home(o, q, now); else if (q->state == FOLK_DOES) q->until_ms = now + 1500u; }
    f->with = 0;
}
static void leave(BigoOfficeLife *o, BigoFolk *f, unsigned now) {
    static const int door[4] = { ON_STREET_L, ON_STREET_R, ON_STREET_L, ON_YARD2 };
    part(o, f, now); f->what = DO_LEAVE; go(f, door[(f->roll >> 2) & 3], -1, now); f->holds = f->job == CITIZEN_JOB_CHIEF ? 4 : 0;
}

/* ---- somebody comes --------------------------------------------------------------------------------------------------------------------------------- */
static void stand_at(BigoFolk *f, int node) { f->x = OFFICE_NODE[node][0]; f->y = OFFICE_NODE[node][1]; f->node = node; f->off = 0; }
static void born(BigoOfficeLife *o, BigoFolk *f) { f->hp = office_hp(f->job); f->with = 0; f->bite_ms = f->back_ms = f->seen_ms = 0; f->foe = 0; f->turn = 0; f->holds = 0; f->waves = 0; (void)o; }
static void arrive(BigoOfficeLife *o, BigoFolk *f, unsigned now) {
    static const int door[4] = { ON_STREET_L, ON_STREET_R, ON_YARD2, ON_STREET_R };
    born(o, f); stand_at(f, door[f->roll & 3]); f->state = FOLK_WALKS; o->came++;
    if (f->job == CITIZEN_JOB_NONE) go_do(f, DO_ASK, bigo_office_place(AT_ASK, idx(o, f) & 1), now); else home(o, f, now);
}
static int at_work(const BigoOfficeLife *o, const BigoFolk *f) {      /* by the clock */
    if (o->stays && idx(o, f) == BIGO_COUNSEL) return 1;                  /* he has something to ask you, and does not go home before he has */
    if (office_nights(idx(o, f))) return o->minute > office_goes(CITIZEN_JOB_SECURITY, 0) + 2 || o->minute < office_comes(CITIZEN_JOB_SECURITY, 0) - 1;      /* when the others are not there */
    if (f->job == CITIZEN_JOB_NONE) return 0;
    return o->minute >= office_comes(f->job, f->roll) && o->minute < office_goes(f->job, f->roll);
}
static void new_day(BigoOfficeLife *o, int day) {
    o->day = day;
    for (int k = 0; k < o->n; k++) { BigoFolk *f = &o->folk[k]; f->lunch = f->visited = 0; f->out = 0; if (f->hp < 0) f->hp = 0; if (f->job == CITIZEN_JOB_NONE) { f->roll = (int)(mix(o->plan.h ^ (unsigned)day * 7919u, k) % 100u); f->who = o->plan.h * 31u + (unsigned)(day * 97 + k); witness_ai_person(f->who, 0, &f->look); } if (f->state == FOLK_DOWN && !f->down_ms) f->state = FOLK_GONE; }
}
static void open_up(BigoOfficeLife *o, const BigoOffice *p, int bx, int bz, int minute, unsigned now) {
    int quiet = o->quiet, stays = o->stays; memset(o, 0, sizeof *o); o->quiet = quiet; o->stays = stays;
    o->on = 1; o->bx = bx; o->bz = bz; o->plan = *p; o->minute = minute; o->rng = p->h ^ now * 2654435761u; if (!o->rng) o->rng = 1u;
    o->n = office_cast_n(); if (o->n > BIGO_FOLK_MAX) o->n = BIGO_FOLK_MAX;
    for (int k = 0; k < o->n; k++) {
        BigoFolk *f = &o->folk[k]; f->job = office_cast(k); f->roll = (int)(mix(p->h, k) % 100u); f->who = p->h * 13u + (unsigned)k * 101u; f->place = -1;
        witness_ai_person(f->who, f->job, &f->look);
    }
    new_day(o, 0);
    for (int k = 0; k < o->n; k++) {      /* it was going on before you came */
        BigoFolk *f = &o->folk[k]; if (!at_work(o, f)) continue;
        born(o, f); f->place = own_place(o, f); f->x = OFFICE_PLACE[f->place].x; f->y = OFFICE_PLACE[f->place].y; f->node = OFFICE_PLACE[f->place].node;
        f->state = FOLK_DOES; f->what = DO_WORK; f->since_ms = now; f->until_ms = now + (unsigned)(roll(o) * office_work_ms(f->job, roll(o)) / 100);
        if (minute > office_lunch_at(f->roll) + office_lunch_min(f->roll)) f->lunch = 1;
    }
}

/* ---- what next ----------------------------------------------------------------------------------------------------------------------------------------- */
static int meeting(const BigoOfficeLife *o) { for (int n = 0; office_meeting_at(n) >= 0; n++) if (o->minute >= office_meeting_at(n) && o->minute < office_meeting_at(n) + office_meeting_min()) return n + 1; return 0; }
static int asked(const BigoOfficeLife *o, const BigoFolk *f, int n) {
    return f->job == CITIZEN_JOB_CHIEF || f->job == CITIZEN_JOB_ASSISTANT || (f->job == CITIZEN_JOB_DESK && (int)(mix(o->plan.h ^ (unsigned)(n * 331 + o->day * 17), idx(o, f)) % 100u) < office_meeting_pct());
}
static BigoFolk *at_own_desk(BigoOfficeLife *o, const BigoFolk *but) {      /* somebody who is only working: any of them */
    int most = roll(o) % o->n;
    for (int k = 0; k < o->n; k++) { BigoFolk *q = &o->folk[(k + most) % o->n]; if (q != but && q->state == FOLK_DOES && q->what == DO_WORK && !q->with && (q->job == CITIZEN_JOB_DESK || q->job == CITIZEN_JOB_ASSISTANT)) return q; }
    return NULL;
}
static BigoFolk *of_job(BigoOfficeLife *o, int job) { for (int k = 0; k < o->n; k++) if (o->folk[k].job == job && here(&o->folk[k])) return &o->folk[k]; return NULL; }
static void work(BigoOfficeLife *o, BigoFolk *f, unsigned now) { f->with = 0; f->what = DO_WORK; f->until_ms = now + (unsigned)office_work_ms(f->job, roll(o)); f->holds = 0; }
static void side_by_side(BigoOfficeLife *o, BigoFolk *f, BigoFolk *q) { q->state = FOLK_WITH; q->with = idx(o, f) + 1; q->what = f->what; q->place = -1; q->holds = 0; f->with = idx(o, q) + 1; }

static void next_thing(BigoOfficeLife *o, BigoFolk *f, unsigned now) {
    int m = meeting(o);
    if (f->job != CITIZEN_JOB_NONE && !at_work(o, f)) { leave(o, f, now); return; }
    if (m && asked(o, f, m) && f->what != DO_MEET) { int p = free_place(o, AT_MEETING, f); if (p >= 0) { part(o, f, now); go_do(f, DO_MEET, p, now); return; } }
    /* lunch, with somebody if anybody else is hungry */
    if (!f->lunch && o->minute >= office_lunch_at(f->roll) && o->minute < office_lunch_at(99) + 20 && office_lunch_pct(f->job)) {
        f->lunch = 1;
        if ((int)(mix(o->plan.h ^ (unsigned)o->day * 71u, idx(o, f)) % 100u) < office_lunch_pct(f->job)) {
            BigoFolk *q = NULL; for (int k = 0; k < o->n && !q; k++) { BigoFolk *c = &o->folk[k]; if (c != f && !c->lunch && c->job == f->job && c->state == FOLK_DOES && c->what == DO_WORK && !c->with) q = c; }
            leave(o, f, now); f->out = o->minute + office_lunch_min(f->roll); o->lunches++;
            if (q) { q->lunch = 1; leave(o, q, now); q->out = f->out; go(q, f->aim, -1, now); q->with = idx(o, f) + 1; f->with = idx(o, q) + 1; }      /* they meet on the way out */
            return;
        }
    }
    int what = office_next(f->job, roll(o)), p;
    switch (what) {
    case DO_COFFEE: {
        if ((p = free_place(o, AT_COFFEE, f)) < 0) break;
        go_do(f, DO_COFFEE, p, now); o->coffees++;
        if (f->job == CITIZEN_JOB_DESK && roll(o) < office_along_pct()) { BigoFolk *q = at_own_desk(o, f); int p2 = free_place(o, AT_COFFEE, q); if (q && p2 >= 0) { go_do(q, DO_COFFEE, p2, now); q->with = idx(o, f) + 1; f->with = idx(o, q) + 1; } }
        return; }
    case DO_VISIT: {
        BigoFolk *q = at_own_desk(o, f); if (!q) break;
        if (q->job != CITIZEN_JOB_DESK) break;
        int d = OFFICE_PLACE[q->place].n; p = bigo_office_place(AT_DESK_SIDE, d); if (taken(o, p, f)) break;
        go_do(f, DO_VISIT, p, now); f->with = idx(o, q) + 1; return; }
    case DO_COPY: if ((p = free_place(o, AT_COPIER, f)) < 0) break; go_do(f, DO_COPY, p, now); return;
    case DO_COOLER: if ((p = free_place(o, AT_COOLER, f)) < 0) break; go_do(f, DO_COOLER, p, now); return;
    case DO_CHIEF: {
        BigoFolk *q = of_job(o, CITIZEN_JOB_CHIEF); if (!q || q == f || q->state != FOLK_DOES || q->what != DO_WORK || (p = free_place(o, AT_CHIEF_VISIT, f)) < 0) break;
        go_do(f, DO_CHIEF, p, now); f->with = idx(o, q) + 1; return; }
    case DO_ROUND: {
        static const int stop[6] = { ON_AISLE4, ON_ASSIST, ON_MEET_B2, ON_HALL2, ON_PATH, ON_AISLE3 };
        f->what = DO_ROUND; f->place = -1; go(f, stop[(f->rounds++ + idx(o, f)) % 6], -1, now); return; }
    case DO_AIR: if ((p = free_place(o, AT_BENCH, f)) < 0) break; go_do(f, DO_AIR, p, now); return;
    default: break;
    }
    if (f->state == FOLK_DOES && f->what == DO_WORK) work(o, f, now); else home(o, f, now);
}

/* they have got there */
static void there(BigoOfficeLife *o, BigoFolk *f, unsigned now) {
    f->since_ms = now;
    if (f->what == DO_LEAVE) {
        BigoFolk *q = with(o, f); if (q && q->state == FOLK_WITH) { q->state = FOLK_GONE; q->with = 0; o->left++; }
        f->state = FOLK_GONE; f->with = 0; o->left++; return;
    }
    if (f->what == DO_ROUND) { f->until_ms = now + 1800u + (unsigned)(roll(o) * 20); f->state = FOLK_DOES; return; }
    if (f->what == DO_FETCH) {
        BigoFolk *q = with(o, f);
        if (f->node == ON_CHIEF1) { int p = free_place(o, AT_CHIEF_VISIT, f); BigoFolk *c = of_job(o, CITIZEN_JOB_CHIEF); if (q && p >= 0 && c) { go_do(q, DO_CHIEF, p, now); q->with = idx(o, c) + 1; } else if (q) leave(o, q, now); f->with = 0; home(o, f, now); return; }
        if (!q || q->what != DO_WAIT) { home(o, f, now); return; }
        q->node = f->node; side_by_side(o, f, q); f->what = DO_FETCH; go(f, ON_CHIEF1, -1, now); return;
    }
    f->state = FOLK_DOES; if (f->place >= 0) { f->x = OFFICE_PLACE[f->place].x; f->y = OFFICE_PLACE[f->place].y; f->node = OFFICE_PLACE[f->place].node; }
    switch (f->what) {
    case DO_WORK: work(o, f, now); break;
    case DO_VISIT: case DO_CHIEF: { BigoFolk *q = with(o, f); if (!q || q->state != FOLK_DOES || q->what != DO_WORK || q->with) { f->with = 0; f->until_ms = now + 900u; break; } q->with = idx(o, f) + 1; q->until_ms = now + 60000u; f->until_ms = now + (unsigned)office_does_ms(f->what, roll(o)); o->chats++; break; }
    case DO_MEET: f->until_ms = now + 1000u; break;
    case DO_ASK: { BigoFolk *q = of_job(o, CITIZEN_JOB_RECEPTION); if (q && q->state == FOLK_DOES && q->what == DO_WORK) { q->with = idx(o, f) + 1; f->with = idx(o, q) + 1; q->until_ms = now + 60000u; } f->until_ms = now + (unsigned)office_ask_ms(roll(o)); break; }
    case DO_WAIT: f->until_ms = now + (unsigned)office_sofa_ms(roll(o)); break;
    case DO_CUP: f->until_ms = now + (unsigned)office_cup_ms(roll(o), f->with > 0); break;
    default: f->until_ms = now + (unsigned)office_does_ms(f->what, roll(o)); break;
    }
}
/* and they are done with it */
static void done(BigoOfficeLife *o, BigoFolk *f, unsigned now) {
    BigoFolk *q = with(o, f); int p;
    switch (f->what) {
    case DO_COFFEE:                       /* the cup goes to the table; if there is no room there, back to the desk */
        if ((p = free_place(o, AT_TABLE, f)) >= 0) { go_do(f, DO_CUP, p, now); f->holds = 1; return; }
        break;
    case DO_VISIT: case DO_CHIEF:
        if (q && q->with == idx(o, f) + 1) { q->with = 0; q->until_ms = now + (unsigned)office_work_ms(q->job, roll(o)); }
        f->with = 0; if (f->job == CITIZEN_JOB_NONE) { leave(o, f, now); return; } break;
    case DO_CUP: if (q && q->with == idx(o, f) + 1) q->with = 0; f->with = 0; break;
    case DO_MEET: if (meeting(o) && at_work(o, f)) { f->until_ms = now + 1000u; return; } if (f->job == CITIZEN_JOB_CHIEF) o->meetings++; break;
    case DO_ASK:
        if (q && q->with == idx(o, f) + 1) work(o, q, now);
        f->with = 0; if ((p = free_place(o, AT_SOFA, f)) >= 0) { go_do(f, DO_WAIT, p, now); return; }
        leave(o, f, now); return;
    case DO_WAIT: {                       /* the assistant comes for them; if nobody does, they give up */
        BigoFolk *a = of_job(o, CITIZEN_JOB_ASSISTANT), *c = of_job(o, CITIZEN_JOB_CHIEF);
        if (f->with && a && a->what == DO_FETCH) { f->until_ms = now + 4000u; return; }
        if (now - f->since_ms > 90000u) { leave(o, f, now); return; }
        if (a && c && a->state == FOLK_DOES && a->what == DO_WORK && !a->with && c->state == FOLK_DOES && c->what == DO_WORK && !c->with) { a->with = idx(o, f) + 1; f->with = idx(o, a) + 1; a->what = DO_FETCH; go(a, ON_LOBBY, -1, now); }
        f->until_ms = now + 4000u; return; }
    case DO_WORK: if (f->job == CITIZEN_JOB_NONE) { leave(o, f, now); return; } next_thing(o, f, now); return;
    default: break;
    }
    if (f->job == CITIZEN_JOB_NONE) { leave(o, f, now); return; }
    if (f->job == CITIZEN_JOB_SECURITY && f->what == DO_ROUND && f->rounds % 3) { next_thing(o, f, now); return; }
    if (!at_work(o, f)) { leave(o, f, now); return; }
    home(o, f, now);
}

/* ---- on their feet ----------------------------------------------------------------------------------------------------------------------------------------------- */
static float left_to_go(const BigoFolk *f) { float l = 0, x = f->x, y = f->y; for (int k = f->at; k < f->n; k++) { l += hypotf(f->way[k][0] - x, f->way[k][1] - y); x = f->way[k][0]; y = f->way[k][1]; } return l; }
/* a step along the way; 1 when they are at the end of it */
static int step(BigoFolk *f, float speed, float dt, float keep) {
    float left = speed * dt;
    while (f->at < f->n && left > 0.0f) {
        float dx = f->way[f->at][0] - f->x, dy = f->way[f->at][1] - f->y, d = hypotf(dx, dy);
        if (d <= left) { f->x = f->way[f->at][0]; f->y = f->way[f->at][1]; left -= d; f->at++; for (int k = 0; k < OFFICE_NODES; k++) if (fabsf(OFFICE_NODE[k][0] - f->x) < 0.01f && fabsf(OFFICE_NODE[k][1] - f->y) < 0.01f) f->node = k; continue; }
        f->vx = dx / d; f->vy = dy / d; f->x += f->vx * left; f->y += f->vy * left; left = 0;
    }
    float to = f->at + 1 >= f->n && f->n > 0 && hypotf(f->way[f->n - 1][0] - f->x, f->way[f->n - 1][1] - f->y) < 5.0f ? 0.0f : keep, k = dt * 4.0f; f->off += (to - f->off) * (k > 1 ? 1 : k);
    return f->at >= f->n;
}
static void face(BigoFolk *f, float yaw, float dt) { float d = yaw - f->yaw; while (d > 180) d -= 360; while (d < -180) d += 360; float k = dt * 9.0f; f->yaw += d * (k > 1 ? 1 : k); while (f->yaw > 180) f->yaw -= 360; while (f->yaw < -180) f->yaw += 360; }
static void look_at(BigoFolk *f, float wx, float wz, float dt) {      /* with the head: as far as a neck goes */
    float want = 0; if (wx < 1e8f) { want = atan2f(wx - f->wx, wz - f->wz) * 57.29578f - f->yaw; while (want > 180) want -= 360; while (want < -180) want += 360; if (fabsf(want) > 105.0f) want = 0; else want = want > 62 ? 62 : want < -62 ? -62 : want; }
    float k = dt * 6.0f; f->turn += (want - f->turn) * (k > 1 ? 1 : k);
}
static void put(const BigoOfficeLife *o, BigoFolk *f, const BigoCity *c) {      /* where that is in the world */
    float x = f->x + f->vy * f->off * -1.0f, y = f->y + f->vx * f->off, g;      /* to the right of the way they go (x runs to the right, y away from the street: right of +y is +x) */
    x = f->x + f->vy * f->off; y = f->y - f->vx * f->off;
    if (f->state == FOLK_DOES && f->what != DO_ROUND) { x = f->x; y = f->y; }
    bigo_office_at(&o->plan, x, y, &f->wx, &f->wz);
    if (bigo_office_inside(&o->plan, f->x, f->y) || (f->y > -1.0f && f->y < OFFICE_D && fabsf(f->x) < OFFICE_W * 0.5f + 0.5f)) f->wy = o->plan.at.oy + OFFICE_FLOOR;
    else f->wy = bigo_city_floor_y(c, f->wx, f->wz, o->plan.at.oy, &g) ? g : bigo_city_ground_y(c, f->wx, f->wz);
}

/* ---- trouble --------------------------------------------------------------------------------------------------------------------------------------------------------- */
static void flee(BigoOfficeLife *o, BigoFolk *f, float x, float y, unsigned now) {
    if (f->state == FOLK_RUNS && until(f->until_ms, now)) return;
    static const int out[3] = { ON_STREET_L, ON_STREET_R, ON_YARD2 }; int best = -1, w[OFFICE_NODES]; float bs = 1e9f;
    if (f->state == FOLK_DOES && f->place >= 0) f->node = OFFICE_PLACE[f->place].node;
    for (int k = 0; k < 3; k++) {         /* the shortest way out that does not go past it */
        int n = bigo_office_way(f->node, out[k], w, OFFICE_NODES); float l = 0, near_ = 1e9f, px = f->x, py = f->y;
        for (int i = 0; i < n; i++) {
            float ax = OFFICE_NODE[w[i]][0], ay = OFFICE_NODE[w[i]][1], d = hypotf(ax - px, ay - py);
            for (int j = 1; j <= 4; j++) { float t = (float)j * 0.25f, q = hypotf(px + (ax - px) * t - x, py + (ay - py) * t - y); if (q < near_) near_ = q; }
            l += d; px = ax; py = ay;
        }
        if (!n) continue;
        l += near_ < 9.0f ? 400.0f : near_ < 16.0f ? 90.0f : 0.0f; if (l < bs) { bs = l; best = out[k]; }
    }
    part(o, f, now); f->dread_x = x; f->dread_y = y; f->holds = 0; f->foe = 0;
    if (best < 0 || bs > 390.0f) { f->state = FOLK_HIDES; f->until_ms = now + (unsigned)office_alarm_ms(); return; }
    f->state = FOLK_RUNS; f->what = DO_LEAVE; go(f, best, -1, now); f->until_ms = now + 2500u;
}
void bigo_office_hurt(BigoRun *r, ServerState *s, int k, int amount, int yours, unsigned now) {
    BigoOfficeLife *o = &r->office; if (k < 0 || k >= o->n || amount <= 0) return;
    BigoFolk *f = &o->folk[k]; if (!here(f)) return;
    f->hp -= amount; (void)s;
    if (f->hp > 0) return;
    part(o, f, now); f->state = FOLK_DOWN; f->until_ms = now + (unsigned)office_dead_ms(); f->down_ms = yours ? 0 : now + (unsigned)folk_turn_ms(roll(o)); f->since_ms = now; f->holds = 0;
    if (yours) r->citizens_killed++; else o->bitten++;
    o->alarm_ms = now + (unsigned)office_alarm_ms();
}
int bigo_office_ray(const BigoRun *r, float ox, float oy, float oz, float dx, float dy, float dz, float range, float *at) {
    const BigoOfficeLife *o = &r->office; int hit = 0; float l = sqrtf(dx * dx + dy * dy + dz * dz); if (!o->on || l < 0.001f) return 0; dx /= l; dy /= l; dz /= l;
    for (int k = 0; k < o->n; k++) {
        const BigoFolk *f = &o->folk[k]; if (!here(f)) continue;
        float rx = f->wx - ox, rz = f->wz - oz, flat = dx * dx + dz * dz, t = flat > 1e-5f ? (rx * dx + rz * dz) / flat : 0.0f; if (t <= 0 || t >= range) continue;
        float px = ox + dx * t - f->wx, pz = oz + dz * t - f->wz, h = oy + dy * t - f->wy, tall = f->state == FOLK_HIDES ? HU(4.0f) : f->place >= 0 && f->state == FOLK_DOES && OFFICE_PLACE[f->place].sit ? HUMANOID_SEAT + HU(5.2f) : HU(7.4f);
        if (px * px + pz * pz < 1.15f * 1.15f && h > 0.0f && h < tall) { range = t; *at = t; hit = k + 1; }
    }
    return hit;
}
/* you fired, or something went off, there: whoever hears it */
void bigo_office_bang(BigoRun *r, float x, float z, unsigned now) { r->office.bang_x = x; r->office.bang_z = z; r->office.bang_ms = now ? now : 1u; }
void bigo_office_blast(BigoRun *r, ServerState *s, float x, float y, float z, float radius, int damage, unsigned now) {
    BigoOfficeLife *o = &r->office; if (!o->on) return;
    bigo_office_bang(r, x, z, now);
    for (int k = 0; k < o->n; k++) { const BigoFolk *f = &o->folk[k]; float d = sqrtf((f->wx - x) * (f->wx - x) + (f->wy + 3 - y) * (f->wy + 3 - y) + (f->wz - z) * (f->wz - z)); if (here(f) && d < radius) bigo_office_hurt(r, s, k, (int)((float)damage * (1.0f - 0.7f * d / radius)), 1, now); }
}
/* the nearest of them to one of the dead: what it might rather have than you */
int bigo_office_foe(const BigoRun *r, const PlayerState *p, float reach, float *x, float *z) {
    const BigoOfficeLife *o = &r->office; float best = reach * reach; int at = 0; if (!o->on) return 0;
    float px, py; bigo_office_in(&o->plan, p->x, p->z, &px, &py); int in = bigo_office_inside(&o->plan, px, py);
    for (int k = 0; k < o->n; k++) {
        const BigoFolk *f = &o->folk[k]; if (!here(f) || fabsf(f->wy - p->y) > 8.0f) continue;
        int fin = bigo_office_inside(&o->plan, f->x, f->y); float gx = f->wx, gz = f->wz, d2 = (gx - p->x) * (gx - p->x) + (gz - p->z) * (gz - p->z);
        if (d2 >= best) continue;
        if (fin && !in) {                 /* the glass is in the way: round by whichever door is nearer */
            float ax, az, bx, bz; bigo_office_at(&o->plan, 0, 3.0f, &ax, &az); bigo_office_at(&o->plan, 46.0f, 29.5f, &bx, &bz); float da = hypotf(ax - p->x, az - p->z), db = hypotf(bx - p->x, bz - p->z); if (da < db || py < 0) { gx = ax; gz = az; } else { gx = bx; gz = bz; }
        }
        best = d2; at = k + 1; *x = gx; *z = gz;
    }
    return at;
}
/* a shot at whom he has in his sights. One in four misses, and goes by three units to the side whoever is standing there: his own people in the
   lobby, or you.
   LEAVE IT AS IT IS. It has been taken for a bug. Founder, 2026-12-25: "YOU MUST NOT FIX THE PART WHERE HE LOOKS LIKE HE IS RANDOMLY FIRING AT HIS
   CREW OR AT THE PLAYER ITS META NEXT LEVEL". It is who he is (bigo_counsel.h); `make test-bigo-counsel` fails if he ever learns to look. */
void bigo_office_fires(BigoRun *r, ServerState *s, BigoFolk *f, unsigned now) {
    BigoOfficeLife *o = &r->office; const PlayerState *p = &s->players[f->foe];
    if (until(f->until_ms, now)) return;
    f->until_ms = now + (unsigned)office_guard_ms(roll(o)); f->shot = 1; o->shots++; o->shot_x = f->wx; o->shot_y = f->wy + HUMANOID_GUN; o->shot_z = f->wz; o->shot_ms = now;
    int hit = roll(o) < office_guard_pct() && !o->quiet; float miss = hit ? 0.0f : 3.0f;
    bigo_run_fx(r, BIGO_FX_SHOT, f->wx, f->wy + HUMANOID_GUN, f->wz, p->x + miss, p->y + HUMANOID_CHEST, p->z - miss, (float)hit, now, 160u);
    if (hit) witness_ai_npc_hit(s, f->foe, office_guard_dmg(), p->x - f->wx, p->z - f->wz, now);
}
static void guard(BigoRun *r, ServerState *s, BigoFolk *f, unsigned now, float dt) {
    BigoOfficeLife *o = &r->office; const PlayerState *p = f->foe > 0 ? &s->players[f->foe] : NULL; float far_ = (float)office_guard_u();
    if (!p || !p->active || p->state == STATE_DEAD || witness_ai_role_for_player(f->foe) != WITNESS_AI_ROLE_ZOMBIE || (p->x - f->wx) * (p->x - f->wx) + (p->z - f->wz) * (p->z - f->wz) > far_ * far_ * 1.3f) { f->foe = 0; f->state = FOLK_DOES; home(o, f, now); return; }
    f->holds = 3; f->place = -1; face(f, atan2f(p->x - f->wx, p->z - f->wz) * 57.29578f, dt);
    bigo_office_fires(r, s, f, now);
}
static void trouble(BigoRun *r, ServerState *s, unsigned now) {
    BigoOfficeLife *o = &r->office; float fear = (float)office_fear_u(), bang = (float)office_bang_u(), far_ = (float)office_guard_u();
    if (o->bang_ms) {
        float x, y, cx, cz; bigo_office_in(&o->plan, o->bang_x, o->bang_z, &x, &y); bigo_office_at(&o->plan, 0, OFFICE_D * 0.5f, &cx, &cz); int in = bigo_office_inside(&o->plan, x, y); o->bang_ms = 0;
        for (int k = 0; k < o->n; k++) { BigoFolk *f = &o->folk[k]; if (!calm(f) || hypotf(f->x - x, f->y - y) > (in ? bang * 1.6f : bang * 0.6f)) continue; o->alarm_ms = now + (unsigned)office_alarm_ms();
            if (f->job == CITIZEN_JOB_SECURITY) { part(o, f, now); f->state = FOLK_HIDES; f->dread_x = x; f->dread_y = y; f->holds = 3; f->until_ms = now + 5000u; } else flee(o, f, x, y, now); }
    }
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i];
        if (!p->active || p->state == STATE_DEAD || fabsf(p->y - o->plan.at.oy) > 11.0f || witness_ai_role_for_player(i) != WITNESS_AI_ROLE_ZOMBIE) continue;
        float x, y; bigo_office_in(&o->plan, p->x, p->z, &x, &y); if (fabsf(x) > 120 || fabsf(y - 20) > 110) continue;
        int in = bigo_office_inside(&o->plan, x, y);
        for (int k = 0; k < o->n; k++) {
            BigoFolk *f = &o->folk[k]; if (!here(f)) continue;
            float d = hypotf(f->x - x, f->y - y); int fin = bigo_office_inside(&o->plan, f->x, f->y), same = in == fin;
            if (d < (float)office_bite_cu() * 0.01f && fabsf(p->y - f->wy) < 7.0f && !until(f->bite_ms, now)) { f->bite_ms = now + (unsigned)office_bite_ms(); bigo_office_hurt(r, s, k, office_bite(), 0, now); if (!here(f)) continue; }
            if (f->job == CITIZEN_JOB_SECURITY && d < (same ? far_ : fear) && (same || d < 14.0f)) { if (f->state != FOLK_FIGHTS) { part(o, f, now); f->state = FOLK_FIGHTS; f->until_ms = now + 450u; f->foe = i; } else if (f->foe != i && f->foe > 0) { const PlayerState *q = &s->players[f->foe]; if (d + 6.0f < hypotf(q->x - f->wx, q->z - f->wz)) f->foe = i; } o->alarm_ms = now + (unsigned)office_alarm_ms(); continue; }
            if (f->state == FOLK_FIGHTS) continue;
            if (d < (same ? (in ? fear * 2.2f : fear) : fear * 0.55f)) { o->alarm_ms = now + (unsigned)office_alarm_ms(); if (f->state == FOLK_HIDES && d > 9.0f) { f->until_ms = now + 3000u; continue; } flee(o, f, x, y, now); }
        }
    }
}

/* ---- every frame --------------------------------------------------------------------------------------------------------------------------------------------------------- */
static void live(BigoRun *r, ServerState *s, const BigoCity *c, BigoFolk *f, unsigned now, float dt) {
    BigoOfficeLife *o = &r->office; const PlayerState *h = &s->players[0]; BigoFolk *q = with(o, f); float wx = 1e9f, wz = 0;
    f->shot = 0; f->speaks = 0;
    int hero = h->state != STATE_DEAD && !h->in_vehicle && fabsf(h->y - f->wy) < 8.0f; float hd = hypotf(h->x - f->wx, h->z - f->wz);
    switch (f->state) {
    case FOLK_GONE:
        if (o->stays && idx(o, f) == BIGO_COUNSEL && f->hp < 0 && !until(o->alarm_ms, now)) { f->hp = 0; f->back_ms = 0; arrive(o, f, now); return; }      /* it takes more than that */
        if (f->back_ms) { if (!until(f->back_ms, now) && !until(o->alarm_ms, now)) { f->back_ms = 0; if (at_work(o, f)) arrive(o, f, now); } return; }
        if (f->out && o->minute < f->out && o->minute > 600) return;
        if (f->job == CITIZEN_JOB_NONE) { if (!f->visited && o->minute >= office_comes(0, f->roll) && o->minute < office_comes(0, f->roll) + 25 && !until(o->alarm_ms, now)) { f->visited = 1; if ((int)(f->who * 31u >> 5 & 127u) * 100 / 128 < office_visits_pct()) arrive(o, f, now); } return; }
        if (at_work(o, f) && !until(o->alarm_ms, now) && f->hp >= 0) {
            int back = f->out; f->out = 0; arrive(o, f, now);
            if (back) for (int k = 0; k < o->n; k++) { BigoFolk *b = &o->folk[k]; if (b != f && b->state == FOLK_GONE && b->out && b->out == back && at_work(o, b)) { b->out = 0; born(o, b); b->x = f->x; b->y = f->y; b->node = f->node; side_by_side(o, f, b); o->came++; break; } }      /* and whoever they went with */
        }
        return;
    case FOLK_DOWN:
        if (f->down_ms && !until(f->down_ms, now)) { f->down_ms = 0; if (!o->quiet && witness_ai_spawn_turned(s, &f->look, f->wx, f->wy + 0.2f, f->wz, f->yaw, now) > 0) { o->turned++; f->state = FOLK_GONE; f->hp = -1; f->out = 0; } }
        else if (!f->down_ms && !until(f->until_ms, now)) { f->state = FOLK_GONE; f->hp = -1; }
        return;
    case FOLK_FIGHTS: guard(r, s, f, now, dt); put(o, f, c); look_at(f, 1e9f, 0, dt); return;
    case FOLK_HIDES: {
        float yx, yz; bigo_office_at(&o->plan, f->dread_x, f->dread_y, &yx, &yz); if (f->holds == 3) face(f, atan2f(yx - f->wx, yz - f->wz) * 57.29578f, dt);
        if (!until(f->until_ms, now) && !until(o->alarm_ms, now)) { f->state = FOLK_DOES; home(o, f, now); } put(o, f, c); look_at(f, 1e9f, 0, dt); return; }
    case FOLK_RUNS: {
        int end = step(f, (float)office_run_cu(f->roll) * 0.01f, dt, 0.6f); put(o, f, c); face(f, bigo_office_yaw(&o->plan, f->vx, f->vy), dt); look_at(f, 1e9f, 0, dt);
        if (end) { f->state = FOLK_GONE; f->back_ms = now + (unsigned)office_back_ms(roll(o)); if (f->job == CITIZEN_JOB_NONE) f->back_ms = 0; } return; }
    case FOLK_WITH: {      /* beside whoever leads: abreast where there is room, behind them through a door */
        if (!q || q->state != FOLK_WALKS) { if (q && q->state == FOLK_GONE) { f->state = FOLK_GONE; f->with = 0; return; } f->state = FOLK_WALKS; f->with = 0; if (f->job == CITIZEN_JOB_NONE) leave(o, f, now); else home(o, f, now); return; }
        int tight = bigo_office_inside(&o->plan, q->x, q->y) || (q->y > -12.0f && fabsf(q->x) < 8.0f); float side = tight ? 0.4f : 1.9f, back = tight ? 3.4f : 0.3f, gx = q->x - q->vx * back + q->vy * (side + q->off), gy = q->y - q->vy * back - q->vx * (side + q->off);
        float dx = gx - f->x, dy = gy - f->y, d = hypotf(dx, dy), most = (float)office_walk_cu(f->job, f->roll) * 0.0165f * dt; f->off = 0;
        if (d > 0.02f) { float u = d < most ? d : most; f->x += dx / d * u; f->y += dy / d * u; if (d > 0.5f) { f->vx = dx / d; f->vy = dy / d; } }
        f->node = q->node; put(o, f, c); face(f, d > 1.2f ? bigo_office_yaw(&o->plan, dx, dy) : q->yaw, dt); if (o->turn & 1) { f->speaks = 1; } look_at(f, q->wx, q->wz, dt); return; }
    case FOLK_WALKS: {
        /* you stand in their way: they wait, a little */
        float way_ = (float)office_way_cu() * 0.01f, hx, hy; bigo_office_in(&o->plan, h->x, h->z, &hx, &hy); hx -= f->x; hy -= f->y;
        if (hero && hd < way_ && hx * f->vx + hy * f->vy > 0.4f) { if (!f->wait_ms) f->wait_ms = now; if (now - f->wait_ms < (unsigned)office_polite_ms()) { look_at(f, h->x, h->z, dt); return; } } else if (hd > way_ * 1.6f) f->wait_ms = 0;
        float pace = (float)office_walk_cu(f->job, f->roll) * 0.01f;
        if (f->what == DO_LEAVE && q && q->state == FOLK_WALKS && q->what == DO_LEAVE) {      /* going out together: whoever is ahead waits for the other, and then they walk side by side */
            if (hypotf(f->x - q->x, f->y - q->y) < 6.5f && f->with > idx(o, f) + 1) { side_by_side(o, f, q); }
            else if (left_to_go(f) < left_to_go(q) - 3.0f) pace *= 0.45f;
        }
        int end = step(f, pace, dt, f->wait_ms ? 2.3f : f->what == DO_ROUND ? 0.4f : 0.9f); put(o, f, c); face(f, bigo_office_yaw(&o->plan, f->vx, f->vy), dt);
        if (q && q->state == FOLK_WITH && !(o->turn & 1)) { f->speaks = 1; look_at(f, q->wx, q->wz, dt); } else look_at(f, 1e9f, 0, dt);
        if (end) there(o, f, now);
        return; }
    default: break;
    }
    /* FOLK_DOES */
    const OfficePlace *p = f->place >= 0 ? &OFFICE_PLACE[f->place] : NULL; f->off = 0; f->vx = p ? p->dx : f->vx; f->vy = p ? p->dy : f->vy; put(o, f, c);
    float yaw = p ? bigo_office_yaw(&o->plan, p->dx, p->dy) : f->yaw;
    if (f->what == DO_MEET) {              /* one speaks, the others look at them */
        int n = 0, who = 0; for (int k = 0; k < o->n; k++) n += o->folk[k].state == FOLK_DOES && o->folk[k].what == DO_MEET;
        if (n > 1) { who = (o->turn * 7 / 3) % n; for (int k = 0; k < o->n; k++) if (o->folk[k].state == FOLK_DOES && o->folk[k].what == DO_MEET && who-- == 0) { if (&o->folk[k] == f) f->speaks = 1; else { wx = o->folk[k].wx; wz = o->folk[k].wz; } } }
    } else if (q && q->with == idx(o, f) + 1 && q->state == FOLK_DOES) {      /* the two of them, in turns */
        int mine = ((o->turn + (idx(o, f) < idx(o, q))) & 1); f->speaks = mine; wx = q->wx; wz = q->wz;
        if (!p || !p->sit) yaw = atan2f(q->wx - f->wx, q->wz - f->wz) * 57.29578f;
    } else if (hero && hd < 11.0f && f->what != DO_COPY) { wx = h->x; wz = h->z; }      /* that is you */
    if (hero && hd < 17.0f && f->job == CITIZEN_JOB_RECEPTION && f->what == DO_WORK && (!f->seen_ms || now - f->seen_ms > 40000u)) { f->seen_ms = now; f->waves = 1; }
    if (f->waves && now - f->seen_ms > 1600u) f->waves = 0;
    face(f, yaw, dt); look_at(f, wx, wz, dt);
    if (!until(f->until_ms, now) || (f->job == CITIZEN_JOB_SECURITY && f->what == DO_WORK && !at_work(o, f))) done(o, f, now);
}

void bigo_office_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now, float dt) {
    BigoOfficeLife *o = &r->office; const PlayerState *h = &s->players[0]; int minute = day_night_clock_minute_of_day(&s->story_clock);
    if (!c || !c->built) { o->on = 0; return; }
    if (o->on) {
        float x, z; bigo_office_at(&o->plan, 0, 0, &x, &z);
        if (hypotf(h->x - x, h->z - z) > LEFT_AT || abs(o->bx - c->cbx) > 1 || abs(o->bz - c->cbz) > 1) o->on = 0;
    }
    int away = bigo_counsel_away(r); o->stays = bigo_counsel_stays(r);
    if (!o->on) {
        if (until(o->look_ms, now)) return;
        o->look_ms = now + 700u; int bx = bigo_city_block_of(c, h->x), bz = bigo_city_block_of(c, h->z); float best = SEEN_FROM; BigoOffice p, q; int at[2] = { 0, 0 }, found = 0;
        for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) if (abs(bx + i - c->cbx) <= 1 && abs(bz + j - c->cbz) <= 1 && bigo_block_office(c, bx + i, bz + j, &q)) {
            float x, z; bigo_office_at(&q, 0, 0, &x, &z); float d = hypotf(h->x - x, h->z - z); if (d < best) { best = d; p = q; at[0] = bx + i; at[1] = bz + j; found = 1; }
        }
        if (!found) return;
        open_up(o, &p, at[0], at[1], minute, now); o->last_ms = now;
    }
    if (minute < o->minute - 60) new_day(o, o->day + 1);      /* midnight, or you slept */
    else if (minute > o->minute + 45) { int day = o->day; BigoOffice p = o->plan; open_up(o, &p, o->bx, o->bz, minute, now); o->day = day; }      /* the clock was put forward: they are where they would be */
    int was = meeting(o); o->minute = minute;
    if (!was && (was = meeting(o))) for (int k = 0; k < o->n; k++) { BigoFolk *f = &o->folk[k]; if (f->state == FOLK_DOES && f->what == DO_WORK && !f->with && asked(o, f, was)) f->until_ms = now + (unsigned)(roll(o) * 45); }      /* it is time */
    if (!until(o->turn_ms, now)) { o->turn = (o->turn + 1) & 0xffff; o->turn_ms = now + (unsigned)office_turn_ms(roll(o)); }
    if (away) { BigoFolk *f = &o->folk[BIGO_COUNSEL]; if (f->state != FOLK_GONE) part(o, f, now); f->state = FOLK_GONE; f->foe = 0; f->hp = f->back_ms = 0; }      /* he is out with you */
    trouble(r, s, now);
    for (int k = 0; k < o->n; k++) if (!away || k != BIGO_COUNSEL) live(r, s, c, &o->folk[k], now, dt);
}
