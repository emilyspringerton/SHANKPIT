/* bigo_job.c -- STORY's missions (bigo_job.h). What they are: PARENA story_jobs.prn -> story_jobs.c */
#include "bigo_run.h"
#include "witness_ai.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

int job_count(void); int job_num(int, int); char *job_say(int); char *job_goal(int, int);
int job_talk_u(void); int job_here_u(void); int job_line_ms(int); int job_ask_ms(void); int job_vanish_u(void); int job_spring_ms(void);
int story_home_block_x(void); int story_home_block_z(void); int story_star_at(int);

int bigo_job_door(const BigoCity *c, BigoFrame *f, float *u, float *v) {
    static BigoRowUnit q[BIGO_ROWS_MAX];
    for (int far_ = 0; far_ < 14; far_++) for (int j = -far_; j <= far_; j++) for (int i = -far_; i <= far_; i++) {
        if ((i < 0 ? -i : i) != far_ && (j < 0 ? -j : j) != far_) continue;
        int n = bigo_block_rows(c, story_home_block_x() + i, story_home_block_z() + j, q), best = -1;
        for (int k = 0; k < n && q[k].s.at.face == q[0].s.at.face; k++) if (!q[k].open && (best < 0 || fabsf(q[k].s.u) < fabsf(q[best].s.u))) best = k;
        if (best < 0) continue;
        float x, z;
        *f = q[best].s.at; *u = q[best].s.u; *v = q[best].s.v + q[best].s.d;
        bigo_frame_at(f, *u, *v + 5.0f, &x, &z); f->oy = bigo_city_ground_y(c, x, z);
        return 1;
    }
    return 0;
}

static void place(BigoStory *t, const BigoCity *c) {
    BigoJob *b = &t->job; BigoHouse h; float u, v, y;
    b->placed = 1;
    if (bigo_job_door(c, &b->door, &b->door_u, &b->door_v)) { bigo_frame_at(&b->door, b->door_u, b->door_v + 4.0f, &b->door_x, &b->door_z); b->door_y = b->door.oy; }
    else b->next = job_count();
    /* where she waits: on the pavement, a house down from yours */
    if (!bigo_story_house(c, &h)) { b->next = job_count(); return; }
    u = h.door - 22.0f; v = h.v - 0.5f;
    while (v > h.v - 60.0f) { bigo_frame_at(&h.at, u, v, &b->who_x, &b->who_z); if (bigo_city_street_y(c, b->who_x, b->who_z, &y)) break; v -= 0.5f; }
    bigo_frame_at(&h.at, u, v + 3.0f, &b->who_x, &b->who_z);
    b->who_y = bigo_city_ground_y(c, b->who_x, b->who_z); b->who_yaw = bigo_frame_out(&h.at);
}

static void speak(BigoJob *b, int from, int n, unsigned now_ms) {
    b->say = from; b->say_n = n; b->say_ms = now_ms; b->say_for = n > 0 ? (unsigned)job_line_ms((int)strlen(job_say(from))) : 0u;
}
static void ends(BigoRun *r, int how, int pay, unsigned now_ms) {
    BigoStory *t = &r->story; BigoJob *b = &t->job;
    b->end = how; b->end_job = b->next; b->end_pay = pay; b->end_ms = now_ms ? now_ms : 1u;
    b->on = b->sprung = 0; b->ask_ms = 0;
    if (how == BIGO_JOB_PAID) b->next++;
    b->day = t->day + (how == BIGO_JOB_TAKEN ? 0 : 1);
}

/* E at the door; 0 = you are not there */
int bigo_job_use(BigoRun *r, unsigned now_ms) {
    BigoStory *t = &r->story; BigoJob *b = &t->job; int j = b->next;
    if (!b->on || t->at != BIGO_AT_JOB) return 0;
    if (t->stars > 0) { if (!b->say_n || b->say != job_num(j, 6)) speak(b, job_num(j, 6), 1, now_ms); return 1; }
    b->open_ms = now_ms ? now_ms : 1u; t->at = BIGO_AT_NOWHERE;
    speak(b, job_num(j, 7), job_num(j, 8), now_ms);
    bigo_story_earn(r, job_num(j, 9), now_ms);
    ends(r, BIGO_JOB_PAID, job_num(j, 9), now_ms);
    return 1;
}
/* Q with the case in your hand: once asks, twice looks. 0 = there is nothing to look into */
int bigo_job_check(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoStory *t = &r->story; BigoJob *b = &t->job; int j = b->next; const PlayerState *h = &s->players[0];
    if (!t->on || !b->on || r->phase != BIGO_PHASE_PLAY) return 0;
    if (!b->ask_ms || now_ms - b->ask_ms > (unsigned)job_ask_ms()) { b->ask_ms = now_ms ? now_ms : 1u; return 1; }
    b->flash_ms = now_ms ? now_ms : 1u;
    speak(b, job_num(j, 10), job_num(j, 11), now_ms);
    bigo_story_wanted(r, h->x, h->y, h->z, job_num(j, 12), now_ms);
    ends(r, BIGO_JOB_CHECKED, 0, now_ms);
    return 1;
}
/* you woke up at home, and the case is not there */
void bigo_job_woke(BigoRun *r, unsigned now_ms) { if (r->story.job.on) { speak(&r->story.job, 0, 0, now_ms); ends(r, BIGO_JOB_TAKEN, 0, now_ms); } }

void bigo_job_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoStory *t = &r->story; BigoJob *b = &t->job; const PlayerState *h = &s->players[0];
    if (!city || !city->built) return;
    if (!b->placed) place(t, city);
    if (b->say_n > 0 && now_ms - b->say_ms >= b->say_for) speak(b, b->say + 1, b->say_n - 1, now_ms);
    int j = b->next, alive = h->state != STATE_DEAD && h->health > 0;
    float dx = h->x - b->who_x, dz = h->z - b->who_z, d2 = dx * dx + dz * dz;
    b->state = -1;
    if (!b->on) {
        int waits = j < job_count() && t->day >= b->day;
        /* she is not one to be seen with The Men about, and nobody sees her come or go */
        if (!b->who) { if (waits && !t->stars && d2 > 30.0f * 30.0f) b->who = 1; }
        else if (!waits && d2 > (float)(job_vanish_u() * job_vanish_u())) {
            float a = h->yaw * 0.0174533f, l = sqrtf(d2);
            if (((-sinf(a)) * -dx + (-cosf(a)) * -dz) / l < 0.2f || l > 120.0f) b->who = 0;
        } else if (waits && t->stars > 0 && d2 > 60.0f * 60.0f) b->who = 0;
        if (!waits) return;
        b->state = 0;
        if (!b->who || !alive || h->in_vehicle || t->stars > 0 || d2 > (float)(job_talk_u() * job_talk_u()) || fabsf(h->y - b->who_y) > 8.0f) return;
        b->on = 1; b->sprung = 0; b->since_ms = now_ms; b->end = 0; b->ask_ms = 0; b->flash_ms = 0; b->open_ms = 0;
        speak(b, job_num(j, 0), job_num(j, 1), now_ms);
        return;
    }
    if (b->who && d2 > (float)(job_vanish_u() * job_vanish_u())) { float a = h->yaw * 0.0174533f, l = sqrtf(d2); if (((-sinf(a)) * -dx + (-cosf(a)) * -dz) / l < 0.2f || l > 120.0f) b->who = 0; }
    dx = h->x - b->door_x; dz = h->z - b->door_z; d2 = dx * dx + dz * dz;
    if (!b->sprung) {
        float ax = b->door_x - b->who_x, az = b->door_z - b->who_z, left = 1.0f - (float)job_num(j, 4) * 0.01f;
        if (d2 < (ax * ax + az * az) * left * left || now_ms - b->since_ms > (unsigned)job_spring_ms()) {
            b->sprung = 1;
            if (job_num(j, 5) > 0) bigo_story_wanted(r, h->x, h->y, h->z, job_num(j, 5), now_ms);
            speak(b, job_num(j, 2), job_num(j, 3), now_ms);
        }
    }
    int here = alive && !h->in_vehicle && d2 < (float)(job_here_u() * job_here_u()) && fabsf(h->y - b->door_y) < 8.0f;
    if (here) t->at = BIGO_AT_JOB; else if (t->at == BIGO_AT_JOB) t->at = BIGO_AT_NOWHERE;
    b->state = t->stars > 0 ? 2 : here ? 3 : 1;
}
