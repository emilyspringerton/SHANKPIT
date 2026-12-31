/* bigo_lab.c -- see bigo_lab.h. Every number: PARENA lab_rules.prn -> lab_rules.c */
#include "bigo_run.h"

#include <math.h>
#include <string.h>

int lab_doors(void); int lab_door(int, int); int lab_passes(void); int lab_pass(int, int); int lab_cameras(void); int lab_camera(int, int); int lab_camera_deg(int, int); int lab_camera_cos(void); int lab_camera_reach(void);
int lab_rate(int, int, int, int); int lab_camera_rate(int, int, int); int lab_calm(void); int lab_calm_ms(void); int lab_full(void); int lab_stars(int); int lab_quiet(int); int lab_missed_ms(void); int lab_near_u(void); int lab_prize_xp(void);
int campus_cross_ms(void); int campus_alarm_ms(void); int clothes_staff(int);

#define DEG 57.29578f
static int until(unsigned ms, unsigned now) { return ms && (int)(ms - now) > 0; }
static void cell_at(int s, int i, int j, float *u, float *v, float *y) { const CampusHouse *h = bigo_campus_house(CAMPUS_HELIX); *u = h->u0 + ((float)i + 0.5f) * CAMPUS_CELL; *v = h->v0 + ((float)j + 0.5f) * CAMPUS_CELL; *y = CAMPUS_STOREY * (float)s; }
void bigo_lab_spot(int n, float *u, float *v, float *y) { cell_at(lab_pass(n, 0), lab_pass(n, 1), lab_pass(n, 2), u, v, y); *y += (float)lab_pass(n, 3) * 0.1f; }
static int asked(const BigoRun *r) { return r->story.on && r->story.job.next == BIGO_LAB_JOB && r->story.lab; }
static int has_box(const BigoRun *r) { return r->story.on && r->story.job.next == BIGO_LAB_JOB && r->story.job.on; }
/* STORY: until you have brought it somewhere; ARCADE: once a run */
int bigo_lab_box_there(const BigoRun *r) { return r->story.on ? !(r->story.job.done >> BIGO_LAB_JOB & 1u) && !has_box(r) : !r->lab.box_ms; }
void bigo_lab_lost(BigoRun *r) { r->lab.box_ms = 0; r->lab.missed = 0; r->lab.been = 0; }

/* they know. In STORY The Men hear of it, and they all know what you have on */
static void alarm(BigoRun *r, const PlayerState *h, int what, unsigned now) {
    BigoCampusLife *o = &r->campus; BigoStory *t = &r->story; int stars = lab_stars(what);
    o->cross_ms = now + (unsigned)campus_cross_ms(); o->alarm_ms = now + (unsigned)campus_alarm_ms(); r->lab.raised++;
    if (what == 0) { o->eyes_ms = now ? now : 1u; bigo_clothes_remember(r); }
    if (t->on && t->stars < stars) bigo_story_wanted(r, h->x, h->y, h->z, stars, now);
    bigo_run_toast(r, now, what ? "THEY HAVE LOOKED IN THE QUIET ROOM" : "THEY KNOW YOU ARE HERE");
}

/* the doors: they slide for a pass, and for whoever walks through on his business */
static void doors(BigoRun *r, float u, float v, float y, int alive, unsigned now, float dt) {
    BigoCampusLife *o = &r->campus; BigoLab *l = &r->lab; l->shut = 0;
    for (int k = 0; k < lab_doors() && k < CAMPUS_SEALS; k++) {
        float a, b, h, want = 0; int s = lab_door(k, 0), axis = lab_door(k, 3), level = lab_door(k, 4); cell_at(s, lab_door(k, 1), lab_door(k, 2), &a, &b, &h); if (axis) b += CAMPUS_CELL * 0.5f; else a += CAMPUS_CELL * 0.5f;
        float d = hypotf(u - a, v - b); int here = alive && fabsf(y - h) < 5.0f;
        if (here && d < 10.0f && (r->lab.passes >> (level - 1) & 1u)) want = 1; else if (here && d < (float)lab_near_u() + 1.0f && o->seal[k] < 0.5f) l->shut = 1 + k;
        for (int i = 0; i < CAMPUS_FOLK && want <= 0; i++) { const CampusFolk *f = &o->folk[i]; if ((f->state == CAMPUS_WALKS || f->state == CAMPUS_RUNS) && fabsf(f->y - h) < 5.0f && hypotf(f->u - a, f->v - b) < 8.0f) want = 1; }
        if (o->seal[k] > 0.3f && here && fabsf(axis ? u - a : v - b) < 1.7f && fabsf(axis ? v - b : u - a) < 4.0f && (r->lab.passes >> (level - 1) & 1u)) want = 1;      /* not on somebody */
        o->seal[k] += want > 0 ? dt * 2.2f : -dt * 1.3f; if (o->seal[k] > 1) o->seal[k] = 1; if (o->seal[k] < 0) o->seal[k] = 0;
        for (int e = 0; e < 2; e++) bigo_campus_shut(CAMPUS_HELIX, s, lab_door(k, 1) + (axis ? 0 : e), lab_door(k, 2) + (axis ? e : 0), k * 2 + e, o->seal[k] < 0.4f);
    }
    if (l->shut != l->shut_was) { l->shut_was = l->shut; l->shut_ms = now ? now : 1u; }
}

/* who looks at you, and how full the eye is */
static void eye(BigoRun *r, const PlayerState *h, float u, float v, float y, float G, const BigoCampus *q, unsigned now, float dt) {
    BigoCampusLife *o = &r->campus; BigoLab *l = &r->lab; int staff = bigo_clothes_works_there(r), creeps = h->crouching != 0, best = 0; l->by = 0;
    if (o->watched) { best = lab_rate(staff, l->depth, (int)o->watched_d, creeps); if (best > 0) { const CampusFolk *f = &o->folk[o->watched - 1]; l->by = 1; l->by_x = f->wx; l->by_y = f->wy + HUMANOID_EYES; l->by_z = f->wz; } }
    for (int k = 0; k < lab_cameras() && k < LAB_CAMERAS_MAX; k++) {
        l->cam[k] = (float)lab_camera(k, 3) + (float)lab_camera_deg(k, (int)(now & 0x3fffffffu)); l->cam_on[k] = 0; if (lab_camera(k, 0) != l->depth) continue;
        float a, b, c, e = l->cam[k] / DEG; cell_at(l->depth, lab_camera(k, 1), lab_camera(k, 2), &a, &b, &c); float du = u - a, dv = v - b, d = hypotf(du, dv) + 0.01f;
        if (d > (float)lab_camera_reach() || (du * sinf(e) + dv * cosf(e)) / d < 0.01f * (float)lab_camera_cos() || !bigo_campus_looks(a, b, u, v, y) || bigo_campus_hides(a, b, u, v, y, creeps)) continue;
        int rate = lab_camera_rate(staff, l->depth, creeps); l->cam_on[k] = 1; if (rate <= best) continue;
        best = rate; l->by = 2; bigo_campus_at(q, a, b, &l->by_x, &l->by_z); l->by_y = G + c + 9.6f;
    }
    if (best > 0) { l->looked_ms = now ? now : 1u; l->eye += (float)best * dt; }
    else if (!l->looked_ms || now - l->looked_ms > (unsigned)lab_calm_ms()) l->eye -= (float)lab_calm() * dt;
    if (l->eye < 0) l->eye = 0;
    if (until(o->cross_ms, now)) {      /* they are looking for you already: as long as one of them has you they go on */
        if (o->eyes_ms && now - o->eyes_ms < 300u && (int)(o->cross_ms - now) < campus_cross_ms() / 2) o->cross_ms = now + (unsigned)campus_cross_ms() / 2;
        if (l->eye > (float)lab_full() * 0.6f) l->eye = (float)lab_full() * 0.6f;
    } else if (l->eye >= (float)lab_full()) { l->eye = (float)lab_full() * 0.6f; alarm(r, h, 0, now); }
}

void bigo_lab_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now, float dt) {
    BigoLab *l = &r->lab; const PlayerState *h = &s->players[0]; const BigoCampus *q = c && c->built ? bigo_campus(c) : NULL; l->depth = 0; l->at = 0; l->shut = 0; if (!q || !r->campus.on) { l->eye = 0; l->by = 0; return; }
    float u, v, G = bigo_campus_y(c), y = h->y - G; int st = 0, alive = h->state != STATE_DEAD && !h->in_vehicle; bigo_campus_uv(q, h->x, h->z, &u, &v); int in = bigo_campus_in(u, v, y, &st, NULL, NULL) == CAMPUS_HELIX;
    l->y = y; if (in && st < -1) l->depth = st;
    doors(r, u, v, y, alive && in, now, dt);
    if (alive && in) for (int n = 1; n <= lab_passes() + 1; n++) {
        if (n <= lab_passes() ? (int)(l->passes >> (n - 1) & 1u) : !bigo_lab_box_there(r) || (r->story.on && !asked(r))) continue;
        float a, b, e; bigo_lab_spot(n, &a, &b, &e); if (hypotf(u - a, v - b) < (float)lab_near_u() && fabsf(y - (e - 3.0f)) < 5.0f) l->at = n;
    }
    if (l->depth && alive && !r->campus.quiet) eye(r, h, u, v, y, G, q, now, dt); else { l->by = 0; l->eye -= (float)lab_calm() * dt; if (l->eye < 0) l->eye = 0; }
    if (l->depth && asked(r) && !l->been && !r->story.job.on) { l->been = 1; bigo_lab_says(r, 1, now); }
    if (l->box_ms && !l->missed && l->depth && now - l->box_ms > (unsigned)lab_missed_ms()) { l->missed = 1; alarm(r, h, 1, now); if (has_box(r)) bigo_lab_says(r, 3, now); }
    if (l->box_ms && !l->depth && !l->missed) l->missed = 1;      /* you are out of it: let them look */
}
int bigo_lab_use(BigoRun *r, ServerState *s, unsigned now) {
    BigoLab *l = &r->lab; if (!l->at) return 0;
    int n = l->at; l->at = 0;
    if (n <= lab_passes()) {
        l->passes |= 1u << (n - 1); bigo_run_toast(r, now, n == 1 ? "PASS 1: THE DOOR IN THE VAULT" : n == 2 ? "PASS 2: DOWN TO B4" : "PASS 3: B5, AND THE QUIET ROOM");
        if (n == 1 && asked(r)) bigo_lab_says(r, 0, now);
        return 1;
    }
    l->box_ms = now ? now : 1u; l->missed = 0; (void)s;
    if (r->story.on) bigo_lab_carry(r, now); else bigo_run_gain_biomatter(r, lab_prize_xp(), now);
    return 1;
}
int bigo_lab_goal(const BigoRun *r) {
    const BigoLab *l = &r->lab; if (has_box(r)) return BIGO_LAB_OUT;
    return !(l->passes & 1u) ? BIGO_LAB_PASS : (l->passes & 4u) ? l->depth ? BIGO_LAB_BOX : BIGO_LAB_DOWN : !l->depth ? BIGO_LAB_DOWN : (l->passes & 2u) ? BIGO_LAB_B4 : BIGO_LAB_B3;
}
/* on your own floor the thing itself; otherwise the next door or stair on the way to it */
int bigo_lab_where(const BigoRun *r, const BigoCity *c, float *x, float *y, float *z) {
    const BigoCampus *q = c && c->built ? bigo_campus(c) : NULL; const CampusHouse *h = bigo_campus_house(CAMPUS_HELIX); if (!q || !asked(r)) return 0;
    float u, v, a, b, e, G = bigo_campus_y(c); bigo_campus_uv(q, r->hx, r->hz, &u, &v); int st = 0, in = bigo_campus_in(u, v, r->lab.y, &st, NULL, NULL) == CAMPUS_HELIX, goal = bigo_lab_goal(r);
    int n = goal == BIGO_LAB_PASS ? 1 : goal == BIGO_LAB_B3 ? 2 : goal == BIGO_LAB_B4 ? 3 : goal == BIGO_LAB_BOX ? 4 : 0, to = n ? lab_pass(n, 0) : goal == BIGO_LAB_OUT ? 0 : -2;
    if (!in) { if (goal == BIGO_LAB_OUT) return 0; a = (h->u0 + h->u1) * 0.5f; b = h->v1 + 4.0f; e = 4.0f; }                                /* the doors of the tower */
    else if (n && st == to) { bigo_lab_spot(n, &a, &b, &e); if (n == 4) { e += 2.0f; } }
    else if (to > st) {
        if (st >= 0) { a = h->u0 + 13.5f * CAMPUS_CELL; b = h->v0 + 15.0f * CAMPUS_CELL; e = CAMPUS_STOREY * (float)st + 5.0f; }              /* the lifts */
        else if (st == -1) cell_at(-1, 37, 9, &a, &b, &e); else if (st & 1) cell_at(st, 37, 4, &a, &b, &e); else cell_at(st, 1, 27, &a, &b, &e);      /* the foot of the stair you came by */
        if (st < 0) e += 5.0f;
    } else if (st > 0) { a = h->u0 + 13.5f * CAMPUS_CELL; b = h->v0 + 15.0f * CAMPUS_CELL; e = CAMPUS_STOREY * (float)st + 5.0f; }
    else if (st == 0) { cell_at(0, 37, 1, &a, &b, &e); e += 5.0f; }                                                                          /* the cloakroom's stair */
    else { int k = -1 - st; if (k >= lab_doors()) return 0; cell_at(st, lab_door(k, 1), lab_door(k, 2), &a, &b, &e); a += lab_door(k, 3) ? 0 : CAMPUS_CELL * 0.5f; e += 6.0f; }
    bigo_campus_at(q, a, b, x, z); *y = G + e; return 1;
}
/* somebody who has not seen you, from behind, down there */
int bigo_lab_blade(BigoRun *r, const ServerState *s, int k) {
    const CampusFolk *f = &r->campus.folk[k]; if (!r->lab.depth || f->job != CAMPUS_GUARD || !lab_quiet(s->players[0].current_weapon) || f->foe < 0 || r->campus.watched == k + 1) return 0;
    r->lab.quiet++; return 1;
}
