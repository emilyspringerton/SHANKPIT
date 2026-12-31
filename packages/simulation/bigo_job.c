/* bigo_job.c -- STORY's missions (bigo_job.h). What they are: PARENA story_jobs.prn -> story_jobs.c */
#include "bigo_run.h"
#include "witness_ai.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

int job_count(void); int job_order(int); int job_num(int, int); char *job_say(int); char *job_goal(int, int);
int lab_line(int); int lab_lines(int); int gunn_line(int); int gunn_lines(int); int job_talk_u(void); int job_here_u(void); int job_line_ms(int); int job_ask_ms(void); int job_vanish_u(void); int job_spring_ms(void);
int story_home_block_x(void); int story_home_block_z(void); int story_star_at(int); int story_quiet_u(void); int story_door_men_u(void);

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

void bigo_job_pick(BigoJob *b) { b->next = job_count(); for (int k = job_count() - 1; k >= 0; k--) if (!(b->done >> job_order(k) & 1u)) b->next = job_order(k); }
void bigo_job_done(BigoJob *b) { if (b->next < job_count()) b->done |= 1u << b->next; bigo_job_pick(b); }
static void speak(BigoJob *b, int from, int n, unsigned now_ms) {
    b->say = from; b->say_n = n; b->say_ms = now_ms; b->say_for = n > 0 ? (unsigned)job_line_ms((int)strlen(job_say(from))) : 0u;
}
void bigo_job_says(BigoRun *r, int when, unsigned now_ms) { speak(&r->story.job, gunn_line(when), gunn_lines(when), now_ms); }
void bigo_lab_says(BigoRun *r, int when, unsigned now_ms) { speak(&r->story.job, lab_line(when), lab_lines(when), now_ms); }
static void ends(BigoRun *r, int how, int pay, unsigned now_ms) {
    BigoStory *t = &r->story; BigoJob *b = &t->job;
    b->end = how; b->end_job = b->next; b->end_pay = pay; b->end_ms = now_ms ? now_ms : 1u;
    b->on = b->sprung = 0; b->ask_ms = 0;
    if (b->next == BIGO_LAB_JOB) { bigo_lab_lost(r); if (how != BIGO_JOB_TAKEN) t->lab = 0; }      /* (you woke up without it: you know where it is) */
    if (how == BIGO_JOB_PAID) bigo_job_done(b);
    b->day = t->day + (how == BIGO_JOB_TAKEN ? 0 : 1);
}

/* E at the door; 0 = you are not there */
int bigo_job_use(BigoRun *r, unsigned now_ms) {
    BigoStory *t = &r->story; BigoJob *b = &t->job; int j = b->next;
    if (t->at == BIGO_AT_JOB && t->counsel.open) return bigo_counsel_knock(r, now_ms);
    if (!b->on || t->at != BIGO_AT_JOB) return 0;
    if (b->state == 2) { if (!b->say_n || b->say != job_num(j, 6)) speak(b, job_num(j, 6), 1, now_ms); return 1; }
    b->open_ms = now_ms ? now_ms : 1u; t->at = BIGO_AT_NOWHERE;
    speak(b, job_num(j, 7), job_num(j, 8), now_ms);
    bigo_story_earn(r, job_num(j, 9), now_ms); t->heat = 0;      /* whoever is behind that door sees to it */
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
void bigo_job_woke(BigoRun *r, unsigned now_ms) { bigo_counsel_woke(r, now_ms); if (r->story.job.on) { speak(&r->story.job, 0, 0, now_ms); ends(r, BIGO_JOB_TAKEN, 0, now_ms); } }

/* the dead do not hang about where she waits, or at the door you are bringing it to: those who are after you are your business */
static void quiet(BigoRun *r, ServerState *s, const BigoJob *b) {
    const PlayerState *h = &s->players[0]; const BigoStory *t = &r->story; float most = (float)story_quiet_u();
    int shell = t->counsel.open, there = shell && t->counsel.stage >= BIGO_GUNN_SHELL;      /* (who comes to the office is GUNN's business) */
    float x = shell ? there ? b->door_x : t->home_x : b->state < 0 ? t->home_x : b->on ? b->door_x : b->who_x, z = shell ? there ? b->door_z : t->home_z : b->state < 0 ? t->home_z : b->on ? b->door_z : b->who_z;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i]; int kind = bigo_run_target_kind(s, i); float dx = p->x - x, dz = p->z - z, ex = p->x - t->home_x, ez = p->z - t->home_z, hx = p->x - h->x, hz = p->z - h->z;
        if ((dx * dx + dz * dz > most * most && ex * ex + ez * ez > most * most) || (kind != 1 && kind != 2) || i == r->rig.slot || i == r->duck.slot || r->duck.whelp[i] || p->state == STATE_DEAD || witness_ai_zombie_after_hero(i)) continue;
        if (hx * hx + hz * hz < 45.0f * 45.0f && witness_ai_clear_between(p, h)) continue;      /* not before your eyes */
        if (kind == 2) witness_ai_despawn_giant_bug(s, i); else witness_ai_despawn_body(s, i); r->alive[i] = 0; r->kind[i] = 0;
    }
}

/* one of The Men who are after you is right behind you */
static int shut(const BigoRun *r, const ServerState *s) {
    const PlayerState *h = &s->players[0]; float most = (float)story_door_men_u();
    if (r->story.stars <= 0 || r->story.blind) return 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i]; float dx = p->x - h->x, dz = p->z - h->z;
        if (bigo_run_target_kind(s, i) == 4 && !p->in_vehicle && p->state != STATE_DEAD && dx * dx + dz * dz < most * most && witness_ai_clear_between(p, h)) return 1;
    }
    return 0;
}

/* the way there: the door is in a back wall, and the street in front of the shops is no use to anybody. To where the yard opens on a
   side street, the nearer of the two; and to the door itself once there is nothing between you and it */
static void way(BigoJob *b, const BigoCity *c, const PlayerState *h) {
    static PlayerState there; float x[2], z[2], d[2];
    there = *h; there.x = b->door_x; there.y = b->door_y; there.z = b->door_z;
    float dx = h->x - b->door_x, dz = h->z - b->door_z;
    if (dx * dx + dz * dz < 12.0f * 12.0f || (dx * dx + dz * dz < 140.0f * 140.0f && witness_ai_clear_between(&there, h))) { b->way_x = b->door_x; b->way_z = b->door_z; b->way_side = 0; return; }
    for (int k = 0; k < 2; k++) { bigo_frame_at(&b->door, (k ? -0.5f : 0.5f) * (float)c->pitch, b->door_v + 14.0f, &x[k], &z[k]); d[k] = hypotf(x[k] - h->x, z[k] - h->z) - (b->way_side == k + 1 ? 24.0f : 0.0f); }
    int k = d[1] < d[0]; b->way_x = x[k]; b->way_z = z[k]; b->way_side = k + 1;
}

/* the box is in your hands. They do not hear of it on the way down the street, as with the first: only once you are well away */
void bigo_lab_carry(BigoRun *r, unsigned now_ms) {
    BigoJob *b = &r->story.job; b->on = 1; b->sprung = 0; b->since_ms = now_ms; b->end = 0; b->ask_ms = 0; b->flash_ms = 0; b->open_ms = 0; b->way_side = 0; b->way_ms = 0; bigo_lab_says(r, 2, now_ms);
}
void bigo_job_stage(BigoStory *t, const BigoCity *city) { if (!t->job.placed) place(t, city); }
void bigo_job_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoStory *t = &r->story; BigoJob *b = &t->job; const PlayerState *h = &s->players[0];
    if (!city || !city->built) return;
    if (!b->placed) place(t, city);
    if (b->say_n > 0 && now_ms - b->say_ms >= b->say_for) speak(b, b->say + 1, b->say_n - 1, now_ms);
    if (now_ms >= b->quiet_ms) { b->quiet_ms = now_ms + 500u; quiet(r, s, b); }
    int his = b->next == BIGO_COUNSEL_JOB && t->day >= b->day, carry = his && t->counsel.stage >= BIGO_GUNN_SHELL;
    if ((b->on || carry) && now_ms >= b->way_ms) { b->way_ms = now_ms + 200u; way(b, city, h); }
    int j = b->next, alive = h->state != STATE_DEAD && h->health > 0;
    float dx = h->x - b->who_x, dz = h->z - b->who_z, d2 = dx * dx + dz * dz;
    b->state = -1;
    if (!b->on) {
        int waits = j < job_count() && j != BIGO_COUNSEL_JOB && t->day >= b->day && !(j == BIGO_LAB_JOB && t->lab);
        /* she is not one to be seen with The Men about, and nobody sees her come or go */
        if (!b->who) { if (waits && !t->stars && d2 > 30.0f * 30.0f) b->who = 1; }
        else if (!waits && d2 > (float)(job_vanish_u() * job_vanish_u())) {
            float a = h->yaw * 0.0174533f, l = sqrtf(d2);
            if (((-sinf(a)) * -dx + (-cosf(a)) * -dz) / l < 0.2f || l > 120.0f) b->who = 0;
        } else if (waits && t->stars > 0 && d2 > 60.0f * 60.0f) b->who = 0;
        t->counsel.open = 0;
        if (his) {
            bigo_counsel_tick(r, s, city, now_ms);
            if (t->counsel.stage < BIGO_GUNN_SHELL) return;      /* the door: the same one */
            dx = h->x - b->door_x; dz = h->z - b->door_z;
            if (alive && !h->in_vehicle && dx * dx + dz * dz < (float)(job_here_u() * job_here_u()) && fabsf(h->y - b->door_y) < 8.0f) t->at = BIGO_AT_JOB; else if (t->at == BIGO_AT_JOB) t->at = BIGO_AT_NOWHERE;
            return;
        }
        if (j == BIGO_LAB_JOB && t->lab) { b->state = bigo_lab_goal(r); return; }
        if (!waits) return;
        b->state = 0;
        if (!b->who || !alive || h->in_vehicle || t->stars > 0 || d2 > (float)(job_talk_u() * job_talk_u()) || fabsf(h->y - b->who_y) > 8.0f) return;
        if (j == BIGO_LAB_JOB) { t->lab = 1; r->lab.been = 0; b->end = 0; b->state = bigo_lab_goal(r); speak(b, job_num(j, 0), job_num(j, 1), now_ms); return; }      /* she has nothing to give you: you are to get it */
        b->on = 1; b->sprung = 0; b->since_ms = now_ms; b->end = 0; b->ask_ms = 0; b->flash_ms = 0; b->open_ms = 0; b->way_side = 0; way(b, city, h);
        speak(b, job_num(j, 0), job_num(j, 1), now_ms);
        return;
    }
    if (b->who && d2 > (float)(job_vanish_u() * job_vanish_u())) { float a = h->yaw * 0.0174533f, l = sqrtf(d2); if (((-sinf(a)) * -dx + (-cosf(a)) * -dz) / l < 0.2f || l > 120.0f) b->who = 0; }
    dx = h->x - b->door_x; dz = h->z - b->door_z; d2 = dx * dx + dz * dz;
    if (!b->sprung) {
        float ax = b->door_x - b->who_x, az = b->door_z - b->who_z, left = 1.0f - (float)job_num(j, 4) * 0.01f;
        if (d2 < (ax * ax + az * az) * left * left || (j != BIGO_LAB_JOB && now_ms - b->since_ms > (unsigned)job_spring_ms())) {
            b->sprung = 1;
            if (job_num(j, 5) > 0) bigo_story_told(r, h->x, h->y, h->z, job_num(j, 5), now_ms);
            speak(b, job_num(j, 2), job_num(j, 3), now_ms);
        }
    }
    int here = alive && !h->in_vehicle && d2 < (float)(job_here_u() * job_here_u()) && fabsf(h->y - b->door_y) < 8.0f;
    if (here) t->at = BIGO_AT_JOB; else if (t->at == BIGO_AT_JOB) t->at = BIGO_AT_NOWHERE;
    b->state = here && shut(r, s) ? 2 : here ? 3 : j == BIGO_LAB_JOB && r->lab.depth ? BIGO_LAB_OUT : 1;
}
