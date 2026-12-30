/* bigo_throw.c -- BIG_O: the red ones throw. A CLIMBER, yours or the city's or a scientist's, takes hold of one of its own, holds
 * it over its head, and throws it where the other side stands thickest. It is one set of rules for every side, and what comes of
 * it is not scripted anywhere: the landing carries the strain of whoever was thrown, bowls over who it hits, and drops a living
 * body among them; shoot the thrower and it drops its load, shoot the load and it lands dead.
 * Numbers and choices are PARENA (stdlib/shankpit/bigo_run_rules.prn, THE THROW). */
#include "bigo_run.h"
#include "witness_ai.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

int bigo_throw_gap_ms(void);
int bigo_throw_lift_ms(void);
int bigo_throw_grab_m(void);
int bigo_throw_fetch_m(void);
int bigo_throw_min_m(void);
int bigo_throw_max_m(void);
int bigo_throw_cargo(int);
int bigo_throw_want(int, int);
int bigo_throw_flight_ms(int);
int bigo_throw_arc_dm(int);
int bigo_throw_radius_dm(void);
int bigo_throw_damage(int);
int bigo_throw_cost(void);
int bigo_throw_down_ms(void);
int bigo_throw_hero_damage(void);
int bigo_throw_jitter_pct(void);
int bigo_throw_steer(void);
int bigo_titan_grab(int, int);
int bigo_titan_gap_ms(void);
int bigo_titan_lift_ms(void);
int bigo_titan_hull(void);
int bigo_titan_hero_damage(void);
int bigo_titan_radius_dm(void);
int bigo_titan_flight_ms(int);
int bigo_titan_arc_dm(int);
int bigo_frost_ms(void);
int bigo_rot_ms(void);
int bigo_brood_rot(int);

#define BODIES (MAX_CLIENTS + BIGO_CLONES_MAX)
#define YOURS (-1)
#define NOBODY (-2)
#define HANDS HU(5.4f) /* the feet of what it holds overhead: it lies flat, its middle HU(3.5) above them */

static float d2(float ax, float az, float bx, float bz) { return (ax - bx) * (ax - bx) + (az - bz) * (az - bz); }

/* ---- a body, whichever kind ------------------------------------------------------------------------------------------ */
typedef struct { int side, strain; float x, y, z; } Body;
/* 1 if it is there and alive. Zombies and your horde are bodies that throw and are thrown; NOBODY's side is a target only */
static int body(const BigoRun *r, const ServerState *s, int b, Body *o) {
    if (b >= MAX_CLIENTS) {
        const BigoClone *c = &r->clones[b - MAX_CLIENTS];
        if (!c->active || c->kind != BIGO_ALLY_BROOD) return 0;
        *o = (Body){ YOURS, c->strain, c->x, c->y, c->z };
        return 1;
    }
    int kind = bigo_run_target_kind(s, b);
    if (!kind || kind == 3) return 0;
    *o = (Body){ kind == 1 ? witness_ai_zombie_owner(b) : NOBODY, kind == 1 ? witness_ai_zombie_strain(b) : 0, s->players[b].x, s->players[b].y, s->players[b].z };
    return 1;
}
static void put(BigoRun *r, ServerState *s, int b, float x, float y, float z) {
    if (b >= MAX_CLIENTS) { BigoClone *c = &r->clones[b - MAX_CLIENTS]; c->x = x; c->y = y; c->z = z; return; }
    PlayerState *p = &s->players[b];
    p->x = x; p->y = y; p->z = z; p->vx = p->vy = p->vz = 0.0f; p->on_ground = 0;
}
static void hold(BigoRun *r, int b, unsigned until_ms) {
    if (b >= MAX_CLIENTS) r->clones[b - MAX_CLIENTS].held_ms = until_ms;
    else witness_ai_hold(b, until_ms);
}
static void face(BigoRun *r, ServerState *s, int b, float x, float z) {
    if (b >= MAX_CLIENTS) { BigoClone *c = &r->clones[b - MAX_CLIENTS]; c->yaw = atan2f(x - c->x, z - c->z) * 57.29578f; }
    else s->players[b].yaw = atan2f(x - s->players[b].x, z - s->players[b].z) * 57.29578f;
}
static int busy(const BigoRun *r, int b, unsigned now_ms) {
    if (r->car_throw.state == BIGO_THROW_LIFT && r->car_throw.thrower == b) return 1;
    for (int k = 0; k < BIGO_THROWS_MAX; k++) if (r->throws[k].state && (r->throws[k].cargo == b || (r->throws[k].thrower == b && r->throws[k].state == BIGO_THROW_LIFT))) return 1;
    return b >= MAX_CLIENTS ? now_ms < r->c_down_ms[b - MAX_CLIENTS] : now_ms < r->z_down_ms[b];
}
static float ground(const BigoCity *city, float x, float z, float y) { float g; return city && bigo_city_street_y(city, x, z, &g) && fabsf(g - y) < 12.0f ? g : y; }

/* open air between the hands and there? */
static int clear_to(float x0, float y0, float z0, float x1, float y1, float z1) {
    static PlayerState a, b;
    a.x = x0; a.y = y0 + 3.0f; a.z = z0; b.x = x1; b.y = y1 + 1.0f; b.z = z1;
    return witness_ai_clear_between(&a, &b);
}

/* one side's best place to throw at from (x, y, z): the body it would land on, -1 none worth it. Yours throw at anybody
   who is not yours; theirs at your horde, and at a horde with another master */
static int landing(const BigoRun *r, const ServerState *s, int side, float x, float y, float z) {
    float lo = (float)bigo_throw_min_m(), hi = (float)bigo_throw_max_m(), rad = (float)bigo_throw_radius_dm() / 10.0f;
    static Body all[BODIES]; static unsigned char foe[BODIES];
    int best = -1, top = 0;
    for (int b = 1; b < BODIES; b++) {
        foe[b] = (unsigned char)body(r, s, b, &all[b]);
        if (!foe[b]) continue;
        foe[b] = side == YOURS ? all[b].side != YOURS : all[b].side == YOURS || (all[b].side != NOBODY && all[b].side != side);
        if (foe[b] && all[b].y > y + 14.0f) foe[b] = 0;   /* up on a roof, or already in the air */
    }
    for (int b = 1; b < BODIES; b++) {
        if (!foe[b]) continue;
        float d = d2(all[b].x, all[b].z, x, z);
        if (d < lo * lo || d > hi * hi) continue;
        int crowd = 0;
        for (int o = 1; o < BODIES; o++) crowd += foe[o] && d2(all[o].x, all[o].z, all[b].x, all[b].z) < rad * rad;
        int v = bigo_throw_want(crowd, (int)sqrtf(d));
        if (v > top && clear_to(x, y, z, all[b].x, all[b].y, all[b].z)) { top = v; best = b; }
    }
    return best;
}

/* one of its own to throw, within m of it; -1 none */
static int something(const BigoRun *r, const ServerState *s, int me, const Body *m, float reach, unsigned now_ms) {
    int best = -1; float top = 0.0f;
    for (int b = 1; b < BODIES; b++) {
        Body o;
        if (b == me || !body(r, s, b, &o) || o.side != m->side || busy(r, b, now_ms)) continue;
        float d = sqrtf(d2(o.x, o.z, m->x, m->z));
        int like = bigo_throw_cargo(o.strain);
        if (!like || d > reach || fabsf(o.y - m->y) > 5.0f) continue;
        float v = (float)like * 3.0f + (reach - d) + 1.0f;
        if (v > top) { top = v; best = b; }
    }
    return best;
}

int bigo_throw_fetch(const BigoRun *r, const ServerState *s, int k, float *x, float *z) {
    const BigoClone *c = &r->clones[k];
    if (c->strain != BIGO_STRAIN_CLIMBER || r->now_ms < c->throw_ms) return 0;
    Body me, o;
    if (!body(r, s, MAX_CLIENTS + k, &me) || landing(r, s, YOURS, c->x, c->y, c->z) < 0) return 0;
    int b = something(r, s, MAX_CLIENTS + k, &me, (float)bigo_throw_fetch_m(), r->now_ms);
    if (b < 0 || !body(r, s, b, &o)) return 0;
    *x = o.x; *z = o.z;
    return 1;
}

/* how fast it is going, metres a second: a throw leads what it is thrown at */
static void going(const BigoRun *r, const ServerState *s, int b, float dt, float *vx, float *vz) {
    *vx = *vz = 0.0f;
    if (b >= MAX_CLIENTS) {
        const BigoClone *c = &r->clones[b - MAX_CLIENTS];
        if (c->going && r->now_ms >= c->held_ms && (c->target <= 0 || d2(c->x, c->z, s->players[c->target].x, s->players[c->target].z) > 25.0f)) { *vx = sinf(c->head * 0.0174533f) * 18.0f; *vz = cosf(c->head * 0.0174533f) * 18.0f; }
        return;
    }
    if (dt < 0.004f || !r->alive[b]) return;   /* last_x is where it stood last frame */
    *vx = (s->players[b].x - r->last_x[b]) / dt; *vz = (s->players[b].z - r->last_z[b]) / dt;
    if (*vx * *vx + *vz * *vz > 60.0f * 60.0f) *vx = *vz = 0.0f;
}

static int hero_near(const PlayerState *h, float x, float z, float m) { return h->state != STATE_DEAD && !h->in_vehicle && d2(h->x, h->z, x, z) < m * m; }
/* knocked flat, and sliding away from (dx, dz)'s middle */
static void floor_it(BigoRun *r, int b, float dx, float dz, float d, unsigned until) {
    float push = (26.0f - 2.5f * d) / (d + 0.3f);
    if (b >= MAX_CLIENTS) { int k = b - MAX_CLIENTS; r->c_kx[k] = dx * push; r->c_kz[k] = dz * push; r->c_down_ms[k] = until; }
    else { r->z_kx[b] = dx * push; r->z_kz[b] = dz * push; r->z_down_ms[b] = until; }
    hold(r, b, until);
}
void bigo_throw_floor(BigoRun *r, int b, float dx, float dz, float push, unsigned until) {
    if (b >= MAX_CLIENTS) { int k = b - MAX_CLIENTS; r->c_kx[k] = dx * push; r->c_kz[k] = dz * push; r->c_down_ms[k] = until; }
    else { r->z_kx[b] = dx * push; r->z_kz[b] = dz * push; r->z_down_ms[b] = until; }
    hold(r, b, until);
}

/* ---- the landing ----------------------------------------------------------------------------------------------------- */
static void slam(BigoRun *r, ServerState *s, BigoThrow *t, unsigned now_ms) {
    float rad = (float)bigo_throw_radius_dm() / 10.0f;
    int strain = t->dud ? 0 : t->strain, dmg = bigo_throw_damage(r->level), n = 0, down = bigo_throw_down_ms();
    if (strain == BIGO_STRAIN_JITTER) dmg = dmg * bigo_throw_jitter_pct() / 100;
    if (t->dud) dmg /= 2;
    for (int b = 1; b < BODIES; b++) {
        Body o;
        if (b == t->cargo || !body(r, s, b, &o) || o.side == t->side || busy(r, b, now_ms) || fabsf(o.y - t->y1) > 6.0f) continue;
        if (t->side != YOURS && o.side == NOBODY) continue;   /* the city does not aim at The Men, a scientist or a bug */
        float dx = o.x - t->x1, dz = o.z - t->z1, d = sqrtf(dx * dx + dz * dz);
        if (d > rad) continue;
        n++;
        if (b >= MAX_CLIENTS) {
            int k = b - MAX_CLIENTS;
            BigoClone *c = &r->clones[k];
            c->hp -= dmg;
            if (c->hp < 1) c->hp = 1;   /* the next bite is the end of it: bigo_run.c buries them */
            floor_it(r, b, dx, dz, d, now_ms + (unsigned)down);
            if (strain == BIGO_STRAIN_FROST) c->slow_ms = now_ms + 2u * (unsigned)bigo_frost_ms();
            if (strain == BIGO_STRAIN_ROT) c->rot_ms = now_ms + (unsigned)bigo_rot_ms();
            continue;
        }
        if (o.side != NOBODY) floor_it(r, b, dx, dz, d, now_ms + (unsigned)down);   /* a zombie goes down; the big ones and people with guns only feel it */
        if (t->side != YOURS) continue;   /* their quarrels are not your kills */
        if (strain == BIGO_STRAIN_FROST) r->z_brood_frost_ms[b] = now_ms + 2u * (unsigned)bigo_frost_ms();
        if (strain == BIGO_STRAIN_ROT) r->z_brood_rot_ms[b] = now_ms + (unsigned)bigo_rot_ms();
        r->z_brood_bit_ms[b] = now_ms;
        bigo_run_hit(r, s, b, dmg, now_ms);
    }
    PlayerState *h = &s->players[0];
    float hd = sqrtf(d2(h->x, h->z, t->x1, t->z1));
    if (t->side != YOURS && hd < rad && fabsf(h->y - t->y1) < 6.0f && h->state != STATE_DEAD && !h->in_vehicle) {   /* you stood in it */
        int v = bigo_throw_hero_damage(), sh = h->shield < v ? h->shield : v;
        h->shield -= sh; h->health -= v - sh;
        if (h->health < 1) h->health = 1;   /* it does not finish you: what lands with it may */
        h->vx += (h->x - t->x1) / (hd + 0.3f) * 0.9f; h->vz += (h->z - t->z1) / (hd + 0.3f) * 0.9f;
        if (strain == BIGO_STRAIN_FROST) r->frost_until_ms = now_ms + (unsigned)bigo_frost_ms();
        if (strain == BIGO_STRAIN_ROT) { r->rot_ms = now_ms; r->rot_until_ms = now_ms + (unsigned)bigo_rot_ms(); }
    }
    if (t->side == YOURS) {
        r->bowled += n;
        if (n >= 4) { char m[48]; snprintf(m, sizeof m, "STRIKE! %d DOWN", n); bigo_run_toast(r, now_ms, m); }
    }
    bigo_run_fx(r, BIGO_FX_SLAM, t->x1, t->y1, t->z1, (float)strain, 0, 0, rad, now_ms, 650u);
}

/* ---- a throw, from hands to ground ------------------------------------------------------------------------------------ */
static void drop(BigoRun *r, BigoThrow *t, const Body *at, const BigoCity *city, unsigned now_ms) {   /* it slips: straight down, a dud */
    t->state = BIGO_THROW_FLY; t->dud = 1;
    t->x0 = t->x1 = at->x; t->z0 = t->z1 = at->z; t->y0 = at->y; t->y1 = ground(city, at->x, at->z, at->y - HANDS);
    t->t0 = now_ms; t->t1 = now_ms + 420u;
    r->throws_spoiled++;
}

static void carry_on(BigoRun *r, ServerState *s, const BigoCity *city, BigoThrow *t, unsigned now_ms, float dt) {
    Body who, what;
    int alive = body(r, s, t->cargo, &what), slot = t->cargo < MAX_CLIENTS;
    if (!alive) {
        if (!slot || !s->players[t->cargo].active) { t->state = BIGO_THROW_NONE; return; }   /* it is gone altogether */
        const PlayerState *p = &s->players[t->cargo];
        what = (Body){ t->side, t->strain, p->x, p->y, p->z };
    }
    if (t->state == BIGO_THROW_LIFT) {
        if (!alive || !body(r, s, t->thrower, &who) || now_ms < (t->thrower >= MAX_CLIENTS ? r->c_down_ms[t->thrower - MAX_CLIENTS] : r->z_down_ms[t->thrower])) { drop(r, t, &what, city, now_ms); return; }
        hold(r, t->thrower, now_ms + 120u); hold(r, t->cargo, now_ms + 120u);
        if (now_ms < t->t1) {
            float u = (float)(now_ms - t->t0) / (float)(t->t1 - t->t0) * 1.6f, e;
            if (u > 1.0f) u = 1.0f;
            e = u * u * (3.0f - 2.0f * u);
            put(r, s, t->cargo, t->x0 + (who.x - t->x0) * e, t->y0 + (who.y + HANDS - t->y0) * e, t->z0 + (who.z - t->z0) * e);
            return;
        }
        int b = landing(r, s, t->side, who.x, who.y, who.z);
        Body at;
        if (b >= 0 && body(r, s, b, &at)) {
            float vx, vz, fly = (float)bigo_throw_flight_ms((int)sqrtf(d2(who.x, who.z, at.x, at.z))) / 1000.0f;
            going(r, s, b, dt, &vx, &vz);
            float ax = at.x + vx * fly, az = at.z + vz * fly;
            if (d2(ax, az, who.x, who.z) < 25.0f || !clear_to(who.x, who.y, who.z, ax, at.y, az)) { ax = at.x + vx * fly * 0.4f; az = at.z + vz * fly * 0.4f; }   /* it comes straight at the thrower, or round a corner */
            t->at = b; t->x1 = ax; t->z1 = az; t->y1 = ground(city, ax, az, at.y);
        }   /* they moved: aim again; none left: where they were */
        face(r, s, t->thrower, t->x1, t->z1);
        t->x0 = who.x; t->y0 = who.y + HANDS; t->z0 = who.z;
        t->t0 = now_ms; t->t1 = now_ms + (unsigned)bigo_throw_flight_ms((int)sqrtf(d2(t->x0, t->z0, t->x1, t->z1)));
        t->state = BIGO_THROW_FLY;
        if (t->side == YOURS) r->throws_yours++; else r->throws_theirs++;
    }
    if (!alive) t->dud = 1;
    if (alive) hold(r, t->cargo, now_ms + 120u);
    Body aim;
    if (now_ms < t->t1 && !t->dud && t->at && body(r, s, t->at, &aim)) {   /* bent after them, no more than a body could */
        float left = (float)(t->t1 - now_ms) / 1000.0f, vx, vz, can = (float)bigo_throw_steer() * dt;
        going(r, s, t->at, dt, &vx, &vz);
        float ex = aim.x + vx * left - t->x1, ez = aim.z + vz * left - t->z1, e = sqrtf(ex * ex + ez * ez);
        if (e > can) { ex *= can / e; ez *= can / e; }
        if (e < 24.0f) { t->x1 += ex; t->z1 += ez; }
    }
    if (now_ms < t->t1) {
        float u = (float)(now_ms - t->t0) / (float)(t->t1 - t->t0), dist = sqrtf(d2(t->x0, t->z0, t->x1, t->z1));
        float arc = dist < 1.0f ? 0.0f : (float)bigo_throw_arc_dm((int)dist) / 10.0f;
        put(r, s, t->cargo, t->x0 + (t->x1 - t->x0) * u, t->y0 + (t->y1 - t->y0) * u * (dist < 1.0f ? u : 1.0f) + arc * 4.0f * u * (1.0f - u), t->z0 + (t->z1 - t->z0) * u);
        return;
    }
    put(r, s, t->cargo, t->x1, t->y1, t->z1);
    if (slot) s->players[t->cargo].on_ground = 1;
    if (!(t->dud && d2(t->x0, t->z0, t->x1, t->z1) < 1.0f)) slam(r, s, t, now_ms);
    if (alive) {   /* up, and at them */
        hold(r, t->cargo, t->dud ? now_ms + 900u : now_ms);
        if (!slot) {
            BigoClone *c = &r->clones[t->cargo - MAX_CLIENTS];
            c->hp -= bigo_throw_cost(); if (c->hp < 1) c->hp = 1;
            c->think_ms = 0; c->target = -1; c->next_bite_ms = now_ms; c->stuck = 0;
        } else if (t->side != YOURS && s->players[t->cargo].health > bigo_throw_cost()) s->players[t->cargo].health -= bigo_throw_cost();
    }
    t->state = BIGO_THROW_NONE;
}

/* a red one with its hands free, something in reach and somewhere to throw it */
static void try_throw(BigoRun *r, ServerState *s, int b, unsigned *next_ms, unsigned now_ms) {
    Body me, o, at;
    if (now_ms < *next_ms || !body(r, s, b, &me) || me.strain != BIGO_STRAIN_CLIMBER) return;
    *next_ms = now_ms + 260u + (unsigned)(b % 7) * 20u;   /* look again soon */
    if (busy(r, b, now_ms) || me.side == NOBODY) return;
    int k = 0;
    while (k < BIGO_THROWS_MAX && r->throws[k].state) k++;
    if (k == BIGO_THROWS_MAX) return;
    int load = something(r, s, b, &me, (float)bigo_throw_grab_m(), now_ms);
    if (load < 0) return;
    int to = landing(r, s, me.side, me.x, me.y, me.z);
    if (to < 0 || !body(r, s, load, &o) || !body(r, s, to, &at)) return;
    r->throws[k] = (BigoThrow){ BIGO_THROW_LIFT, b, load, me.side, o.strain, 0, 0, o.x, o.y, o.z, at.x, at.y, at.z, now_ms, now_ms + (unsigned)bigo_throw_lift_ms() };
    face(r, s, b, at.x, at.z);
    *next_ms = now_ms + (unsigned)bigo_throw_gap_ms();
    if (me.side != YOURS && !r->throws_theirs && d2(me.x, me.z, s->players[0].x, s->players[0].z) < 70.0f * 70.0f)
        bigo_run_toast(r, now_ms, "A RED ONE IS THROWING: SHOOT IT AND IT DROPS THEM");
}

void bigo_throw_wait(BigoRun *r, unsigned ms) {
    for (int k = 0; k < BIGO_THROWS_MAX; k++) { r->throws[k].t0 += ms; r->throws[k].t1 += ms; }
    r->car_throw.t0 += ms; r->car_throw.t1 += ms;
}

void bigo_throw_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt, int beat) {
    static PlayerState probe;
    for (int k = 0; k < BIGO_THROWS_MAX; k++) if (r->throws[k].state) carry_on(r, s, city, &r->throws[k], now_ms, dt);
    if (bigo_run_horde(r) || r->rivals_came)   /* the wild horde alone has nobody to throw at */
        for (int b = 1; b < BODIES; b++) try_throw(r, s, b, b >= MAX_CLIENTS ? &r->clones[b - MAX_CLIENTS].throw_ms : &r->z_throw_ms[b], now_ms);
    for (int b = 1; b < BODIES; b++) {   /* whoever was bowled over slides */
        int k = b - MAX_CLIENTS, mine = k >= 0;
        if (now_ms >= (mine ? r->c_down_ms[k] : r->z_down_ms[b])) continue;
        float *kx = mine ? &r->c_kx[k] : &r->z_kx[b], *kz = mine ? &r->c_kz[k] : &r->z_kz[b];
        float v = sqrtf(*kx * *kx + *kz * *kz);
        if (v < 0.5f || (mine && !r->clones[k].active) || (!mine && !s->players[b].active)) continue;
        probe.x = mine ? r->clones[k].x : s->players[b].x; probe.y = mine ? r->clones[k].y : s->players[b].y; probe.z = mine ? r->clones[k].z : s->players[b].z;
        if (witness_ai_wall_ahead(&probe, atan2f(*kx, *kz) * 57.29578f, 1.5f + v * dt)) *kx = *kz = 0.0f;
        else if (mine) { r->clones[k].x += *kx * dt; r->clones[k].z += *kz * dt; }
        else { s->players[b].x += *kx * dt; s->players[b].z += *kz * dt; }
        float keep = 1.0f - 3.5f * dt; if (keep < 0.0f) keep = 0.0f;
        *kx *= keep; *kz *= keep;
    }
    if (beat) for (int k = 0; k < BIGO_CLONES_MAX; k++) if (r->clones[k].active && now_ms < r->clones[k].rot_ms && r->clones[k].hp > bigo_brood_rot(0)) r->clones[k].hp -= bigo_brood_rot(0);
}

/* ---- a TITAN and a car -------------------------------------------------------------------------------------------------- */
#define CAR_OVER HU(14.5f) /* a TITAN's reach, and the wheels */
#define CAR_RIDE 2.0f

/* where to throw it: where the other side stands thickest, else down the open street, 0 = nowhere */
static int car_landing(const BigoRun *r, const ServerState *s, const BigoCity *city, int side, float x, float y, float z, float *lx, float *ly, float *lz) {
    Body o;
    int b = landing(r, s, side, x, y, z);
    if (b >= 0 && body(r, s, b, &o)) { *lx = o.x; *lz = o.z; *ly = ground(city, o.x, o.z, o.y); return 1; }
    for (int m = 0; m < 3; m++)
        for (int q = 0; q < 12; q++) {
            float a = (float)(((r->now_ms / 97u) % 12u) + (unsigned)q) * 0.5235988f, d = 46.0f - 13.0f * (float)m, g = y;
            float tx = x + sinf(a) * d, tz = z + cosf(a) * d;
            if (city && !bigo_city_street_y(city, tx, tz, &g)) continue;
            if (fabsf(g - y) > 14.0f || !clear_to(x, y, z, tx, g, tz)) continue;
            *lx = tx; *ly = g; *lz = tz;
            return 1;
        }
    return 0;
}

static void car_at(BigoRun *r, ServerState *s, int k, float x, float y, float z) {   /* it, and you in it */
    BuggyState *b = &s->buggies[k];
    PlayerState *h = &s->players[0];
    b->x = x; b->y = y; b->z = z; b->vx = b->vy = b->vz = 0.0f; b->grounded = 0;
    r->cars.seen_v[k] = 0;   /* its speed is not a crash */
    if (b->occupant_player_id == 0) { h->x = x; h->y = y; h->z = z; h->vx = h->vy = h->vz = 0.0f; }
}

static void car_lands(BigoRun *r, ServerState *s, BigoCarThrow *t, unsigned now_ms) {
    BuggyState *c = &s->buggies[t->car];
    PlayerState *h = &s->players[0];
    float rad = (float)bigo_titan_radius_dm() / 10.0f, dist = sqrtf(d2(t->x0, t->z0, t->x1, t->z1)) + 0.01f;
    int dmg = bigo_throw_damage(r->level) * 3 / 2, down = bigo_throw_down_ms();
    c->pitch = c->roll = 0.0f;
    if (t->dud) return;
    c->vx = (t->x1 - t->x0) / dist * 0.35f; c->vz = (t->z1 - t->z0) / dist * 0.35f;   /* it rolls on */
    c->health -= bigo_titan_hull() * (t->side == YOURS ? 2 : 1); if (c->health < 0) c->health = 0;
    if (t->side == YOURS) r->cars.yours[t->car] = 1;
    if (c->occupant_player_id == 0) witness_ai_hurt_hero(s, bigo_titan_hero_damage(), c->vx, c->vz, now_ms);
    else if (hero_near(h, t->x1, t->z1, rad)) witness_ai_hurt_hero(s, bigo_titan_hero_damage(), h->x - t->x1, h->z - t->z1, now_ms);
    for (int b = 1; b < BODIES; b++) {   /* it does not care whose they are */
        Body o;
        if (b == t->thrower || !body(r, s, b, &o) || busy(r, b, now_ms) || fabsf(o.y - t->y1) > 6.0f || (b < MAX_CLIENTS && s->players[b].in_vehicle)) continue;
        float dx = o.x - t->x1, dz = o.z - t->z1, d = sqrtf(dx * dx + dz * dz);
        if (d > rad) continue;
        if (o.side != NOBODY) floor_it(r, b, dx, dz, d, now_ms + (unsigned)down);
        if (o.side == t->side) continue;
        if (b >= MAX_CLIENTS) { BigoClone *q = &r->clones[b - MAX_CLIENTS]; q->hp -= dmg; if (q->hp < 1) q->hp = 1; }
        else if (t->side == YOURS) bigo_run_hit(r, s, b, dmg, now_ms);
    }
    bigo_run_fx(r, BIGO_FX_SLAM, t->x1, t->y1, t->z1, (float)BIGO_STRAIN_TITAN, 0, 0, rad, now_ms, 900u);
}

void bigo_throw_cars(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoCarThrow *t = &r->car_throw;
    Body me;
    if (!t->state) {
        if (now_ms < r->car_grab_ms) return;
        for (int k = 0; k < MAX_BUGGIES && !t->state; k++) {
            const BuggyState *c = &s->buggies[k];
            int you = c->occupant_player_id == 0, men = r->cars.foe[k] > 0;   /* theirs want yours; yours want The Men's */
            if (!c->active || c->health <= 0 || (!you && !men)) continue;
            for (int b = 1; b < BODIES; b++) {
                if (!body(r, s, b, &me) || me.strain != BIGO_STRAIN_TITAN || me.side == NOBODY || (me.side == YOURS) != men || busy(r, b, now_ms)) continue;
                if (fabsf(me.y - (c->y - CAR_RIDE)) > 5.0f || !bigo_titan_grab((int)(sqrtf(d2(me.x, me.z, c->x, c->z)) * 10.0f), bigo_cars_kmh(c))) continue;
                *t = (BigoCarThrow){ BIGO_THROW_LIFT, b, k, me.side, 0, c->x, c->y, c->z, 0, 0, 0, c->yaw, now_ms, now_ms + (unsigned)bigo_titan_lift_ms() };
                bigo_run_toast(r, now_ms, you ? "A TITAN HAS YOUR CAR" : "YOUR TITAN HAS THEIR CAR");
                break;
            }
        }
        return;
    }
    BuggyState *c = &s->buggies[t->car];
    if (!c->active || c->health <= 0) { t->state = BIGO_THROW_NONE; r->car_grab_ms = now_ms + (unsigned)bigo_titan_gap_ms(); return; }   /* it went up in its hands */
    float u = now_ms < t->t1 ? (float)(now_ms - t->t0) / (float)(t->t1 - t->t0) : 1.0f;
    if (t->state == BIGO_THROW_LIFT) {
        int there = body(r, s, t->thrower, &me) && now_ms >= (t->thrower >= MAX_CLIENTS ? r->c_down_ms[t->thrower - MAX_CLIENTS] : r->z_down_ms[t->thrower]);
        if (!there || (u >= 1.0f && !car_landing(r, s, city, t->side, me.x, me.y, me.z, &t->x1, &t->y1, &t->z1))) {   /* it went down, or there is nowhere: the car drops */
            r->throws_spoiled += !there;
            t->dud = 1; t->x0 = t->x1 = c->x; t->z0 = t->z1 = c->z; t->y0 = c->y; t->y1 = ground(city, c->x, c->z, there ? me.y : c->y > CAR_OVER ? c->y - CAR_OVER : 0.0f);
            t->t0 = now_ms; t->t1 = now_ms + 500u; t->state = BIGO_THROW_FLY;
            return;
        }
        hold(r, t->thrower, now_ms + 120u);
        if (u < 1.0f) {
            float e = u * 1.6f > 1.0f ? 1.0f : u * 1.6f;
            e = e * e * (3.0f - 2.0f * e);
            car_at(r, s, t->car, t->x0 + (me.x - t->x0) * e, t->y0 + (me.y + CAR_OVER - t->y0) * e, t->z0 + (me.z - t->z0) * e);
            c->yaw = t->yaw; c->roll = 14.0f * sinf((float)now_ms * 0.02f) * e;   /* it rocks */
            return;
        }
        face(r, s, t->thrower, t->x1, t->z1);
        t->x0 = me.x; t->y0 = me.y + CAR_OVER; t->z0 = me.z;
        t->t0 = now_ms; t->t1 = now_ms + (unsigned)bigo_titan_flight_ms((int)sqrtf(d2(t->x0, t->z0, t->x1, t->z1)));
        t->state = BIGO_THROW_FLY; u = 0.0f;
        r->cars_thrown++;
    }
    float dist = sqrtf(d2(t->x0, t->z0, t->x1, t->z1)), arc = t->dud ? 0.0f : (float)bigo_titan_arc_dm((int)dist) / 10.0f, y1 = t->y1 + CAR_RIDE;
    car_at(r, s, t->car, t->x0 + (t->x1 - t->x0) * u, t->y0 + (y1 - t->y0) * u * (t->dud ? u : 1.0f) + arc * 4.0f * u * (1.0f - u), t->z0 + (t->z1 - t->z0) * u);
    if (!t->dud) { c->pitch = 360.0f * u; c->roll = 40.0f * sinf(u * 6.2831853f); }
    if (u >= 1.0f) {
        car_lands(r, s, t, now_ms);
        t->state = BIGO_THROW_NONE;
        r->car_grab_ms = now_ms + (unsigned)bigo_titan_gap_ms();
    }
}

/* ---- for the picture --------------------------------------------------------------------------------------------------- */
void bigo_throw_pose(const BigoRun *r, int b, unsigned now_ms, float *lift, float *tumble) {
    *lift = *tumble = 0.0f;
    if (r->car_throw.state && r->car_throw.thrower == b && now_ms >= r->car_throw.t0) {
        const BigoCarThrow *t = &r->car_throw;
        float u = (float)(now_ms - t->t0) / (float)(t->t1 - t->t0) * (t->state == BIGO_THROW_LIFT ? 1.6f : 3.0f);
        if (u > 1.0f) u = 1.0f;
        *lift = t->state == BIGO_THROW_LIFT ? u : 1.0f - u;
    }
    for (int k = 0; k < BIGO_THROWS_MAX; k++) {
        const BigoThrow *t = &r->throws[k];
        if (!t->state || now_ms < t->t0) continue;
        float u = t->t1 > t->t0 ? (float)(now_ms - t->t0) / (float)(t->t1 - t->t0) : 1.0f;
        if (u > 1.0f) u = 1.0f;
        if (t->thrower == b) *lift = t->state == BIGO_THROW_LIFT ? (u * 1.6f < 1.0f ? u * 1.6f : 1.0f) : u < 0.4f ? 1.0f - u * 2.5f : 0.0f;
        if (t->cargo == b) { *tumble = t->state == BIGO_THROW_LIFT ? 90.0f * (u * 1.6f < 1.0f ? u * 1.6f : 1.0f) : t->dud ? 90.0f : 90.0f + 630.0f * u; return; }
    }
    unsigned until = b >= MAX_CLIENTS ? r->c_down_ms[b - MAX_CLIENTS] : r->z_down_ms[b];   /* on its back, then up */
    if (now_ms < until) { float left = (float)(until - now_ms) / 350.0f; *tumble = -85.0f * (left > 1.0f ? 1.0f : left); }
}
float bigo_throw_ground(const BigoRun *r, int b, float y) {
    for (int k = 0; k < BIGO_THROWS_MAX; k++) if (r->throws[k].state && r->throws[k].cargo == b) return r->throws[k].y1;
    return y;
}
