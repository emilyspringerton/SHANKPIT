/* bigo_cars.c -- the BEDROCK RACERS cars in BIG_O's streets (see bigo_run.h's BigoCars).
 *
 * Founder 2026-12-21: "the city should have the bedrock racer cars and it should let you drive them through the zombie
 * horde ... make sure the suspension allows you driving over stuff". The car is the race's own rally car (rally_car.h,
 * a BuggyState with rally = 1) with the long-travel suspension on (susp = 1); the host's ordinary vehicle tick drives it
 * and F gets you in and out. This file parks them (the same car in the same street for a seed), runs people down with
 * them, lets the bodywork take the driver's hits, and clears the wrecks. Numbers: PARENA bigo_run_rules.prn.
 *
 * Founder 2026-12-22: "cars can blow up if you shoot them or if you drive them into things with too much force ... some
 * enemies should drive cars and try to kill you (the men)". A crash is read off the car itself: speed gone between two
 * ticks that no tyre could have taken. The Men's cars are the same rally car with a Man in the seat; this file is his
 * hands (in_drive_fwd / in_drive_steer), the street grid is his map, and he still shoots (witness_ai).
 *
 * Founder 2026-12-23: "can we add a few new cars?" -- a street has a car of some kind in it, by the seed and the neighbourhood: the rally car, a
 * hatchback, a taxi, a pickup, a van, a muscle car, and since 2026-12-25 the long ones (car_box: how big each is, and its trailer). What each is like is PARENA street_car_rules.prn. */
#include "../world/bigo_campus.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "../world/bigo_lots.h"
#include "../world/bigo_ground.h"

#include <math.h>
#include <string.h>

int bigo_ram_min_kmh(void);
int bigo_ram_damage(int);
int bigo_ram_slow_pct(int);
int bigo_ram_hull(int);
int bigo_ram_gap_ms(void);
int bigo_car_hull(void);
int street_car_kinds(void); int street_car_pick(int); int street_car_pick_in(int, int); int street_car_men(void); int street_car_size(int, int); int street_car_pm(int, int); int street_car_hull(int); int street_car_ram_pct(int); int street_car_top_cu(int); int street_car_paint(int, int);
int bigo_car_block_pct(void);
int bigo_car_max(void);
int bigo_lot_car_max(void);
int bigo_car_wreck_ms(void);
int bigo_car_eject_damage(void);
int bigo_car_shot_pct(void);
int bigo_car_soak_pct(void);
int bigo_getaway_hull(void);
int bigo_getaway_crash_pct(void);
int bigo_bomb_ms(void);
int bigo_crash_min_kmh(void);
int bigo_crash_damage(int);
int bigo_bump_share_pct(void);
int bigo_blast_m(void);
int bigo_blast_damage(void);
int bigo_blast_hero_pct(void);
int bigo_blast_car_pct(void);
int bigo_men_hp(int);
int bigo_men_cars(int);
int bigo_men_car_gap_ms(int);
int bigo_men_car_kmh(int);
int bigo_men_car_ram_pct(void);
int street_car_men_van(void); int ride_call_ms(int level); int ride_van(int level, int n); int ride_seats(int van); int ride_come_u(void); int ride_kmh(int level); int ride_stop_u(void); int ride_near_u(void);
int ride_door_ms(void); int ride_out_ms(void); int ride_stuck_ms(void); int ride_vain_ms(void); int ride_kerb_u(void); int ride_long_ms(void); int ride_bail_pct(void); int ride_again_ms(void); int ride_keep(void); int ride_keep_ms(void);   /* bigo_squad_rules.prn */

#define CAR_KMH (0.5f / 0.016f * 3.6f)   /* units a tick -> km/h (rally_car.h: 0.5 m a unit, 16 ms a tick) */
#define CAR_RIDE 2.0f                    /* wheel radius + clearance: where the body stands over the road */
#define CAR_HALF_LEN 4.3f
#define CAR_HALF_WID 1.9f
#define BODY_R 1.5f

static float size_of(int kind, int what) { return (float)street_car_size(kind, what) * 0.01f; }
static unsigned h32(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }

/* the street from crossing (i, j) along +x (axis 0) or +z (axis 1), as a number that is never 0 */
static unsigned street_key(int i, int j, int axis) {
    return ((unsigned)(i + 4096) << 14 | (unsigned)(j + 4096) << 1 | (unsigned)axis) + 1u;
}

int bigo_cars_driven(const ServerState *s) {
    const PlayerState *h = &s->players[0];
    if (!h->in_vehicle || h->vehicle_type != VEH_BUGGY) return -1;
    for (int k = 0; k < MAX_BUGGIES; k++)
        if (s->buggies[k].active && s->buggies[k].occupant_player_id == 0) return k;
    return -1;
}

int fleet_shot_pct(int); int fleet_blast_pct(int); int fleet_crash_pct(int); int fleet_ram_pct(int); int fleet_sink_ms(int); int fleet_slick_ms(void); int fleet_patrol(void); int fleet_patrol_hold_u(void); int fleet_patrol_come_u(void); int fleet_gun(int, int);      /* bigo_fleet_rules.prn */
int bigo_cars_hull(const BuggyState *b) { return b->boat ? bigo_fleet_hull(b->boat) : b->street > 0 ? street_car_hull(b->street) : bigo_car_hull(); }
int bigo_cars_paint(const BuggyState *b) { return b->livery == 1 ? -1 : b->livery >= 2 ? b->livery - 2 : b->id & 7; }

int bigo_cars_kmh(const BuggyState *b) { return (int)(sqrtf(b->vx * b->vx + b->vz * b->vz) * CAR_KMH + 0.5f); }

int bigo_cars_bump(const ServerState *s, float x, float y, float z) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i];
        if (!p->active || (p->state != STATE_DEAD && p->health > 0)) continue;
        float dx = p->x - x, dz = p->z - z;
        if (dx * dx + dz * dz < 1.8f * 1.8f && fabsf(p->y - y) < 3.0f) return 1;
    }
    return 0;
}

static void park(BigoCars *c, ServerState *s, int slot, unsigned key, int kind, int livery, float x, float y, float z, float yaw) {
    BuggyState *b = &s->buggies[slot];
    memset(b, 0, sizeof *b);
    b->active = 1; b->id = slot; b->scene_id = s->scene_id;
    b->x = x; b->y = y + CAR_RIDE; b->z = z; b->yaw = yaw;
    b->occupant_player_id = -1;
    b->grounded = 1;
    b->rally = 1; b->susp = 1;
    b->street = kind; b->livery = livery;
    b->health = bigo_cars_hull(b);
    b->gear = 1; b->rpm = 950.0f; b->tow_yaw = yaw; b->tow_hx = x; b->tow_hz = z;      /* (a trailer: straight behind it) */
    c->home[slot] = key;
    c->wreck_ms[slot] = 0;
    c->mine[slot] = 1;
    c->yours[slot] = 0; c->seen_v[slot] = 0; c->foe[slot] = 0; c->ride[slot] = BIGO_RIDE_NONE; c->load[slot] = c->left[slot] = 0;
}

int bigo_cars_put(BigoRun *r, ServerState *s, unsigned key, int kind, int livery, float x, float y, float z, float yaw) {
    BigoCars *c = &r->cars; int slot = -1; float far_ = -1.0f;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k];
        if (!b->active || !c->mine[k] || b->occupant_player_id >= 0) continue;
        if (bigo_boat_decked(b->boat) && c->home[k] != key) continue;      /* (nothing puts a ship aside) */
        if ((key && c->home[k] == key) || (fabsf(b->x - x) < 9.0f && fabsf(b->z - z) < 9.0f) || bigo_cars_off(b, x, z) < size_of(kind, 0) + 0.5f) { b->active = 0; c->mine[k] = 0; }
    }
    for (int k = 0; k < MAX_BUGGIES && slot < 0; k++) if (!s->buggies[k].active) slot = k;
    if (slot < 0) for (int k = 0; k < MAX_BUGGIES; k++) {      /* the street is full: the one furthest away goes */
        const BuggyState *b = &s->buggies[k]; float dx = b->x - x, dz = b->z - z;
        if (c->mine[k] && b->occupant_player_id < 0 && !bigo_boat_decked(b->boat) && dx * dx + dz * dz > far_) { far_ = dx * dx + dz * dz; slot = k; }
    }
    if (slot >= 0) park(c, s, slot, key, kind, livery, x, y, z, yaw);
    return slot;
}

int story_car_pct(int);
static int soft(const BigoRun *r, int amount, int what) { return r->story.on && amount > 0 ? (amount * story_car_pct(what) + 99) / 100 : amount; }      /* a city you live in is kinder to cars */
static void lose(BuggyState *b, int amount) {
    if (amount <= 0) return;
    b->health -= amount;
    if (b->health < 0) b->health = 0;
}
/* ---- how big each is ------------------------------------------------------------------------------------------------ */
/* the box of a car on the road (part 0), and of what it pulls (part 1; 0: it pulls nothing). road: what it stands on; the cabin is the part
 * between c0 and c1 of its length that is higher than the bonnet */
typedef struct { float x, z, road, fx, fz, rx, rz, hl, hw, hood, top, c0, c1; } CarBox;
int street_car_hood_cu(int); int street_car_cabin_cu(int, int);
static int car_box(const BuggyState *b, int part, CarBox *o) {
    float a = -b->yaw * 0.0174533f; int look = b->street;
    if (part) {
        float hitch = size_of(b->street, 3); if (hitch <= 0.0f || b->boat) return 0;
        float hx = b->x - sinf(a) * hitch, hz = b->z + cosf(a) * hitch, mid = size_of(b->street, 6); a = -b->tow_yaw * 0.0174533f; look = street_car_kinds();
        o->x = hx - sinf(a) * mid; o->z = hz + cosf(a) * mid; o->road = b->y - CAR_RIDE - hitch * sinf(b->pitch * 0.0174533f) - mid * sinf(b->tow_pitch * 0.0174533f);
        o->hl = size_of(b->street, 5); o->hw = size_of(b->street, 7);
    } else if (b->boat) {
        const FleetKind *q = bigo_fleet_kind(b->boat); o->x = b->x; o->z = b->z; o->road = b->y - CAR_RIDE; o->hl = q->hl; o->hw = q->hw; o->fx = sinf(a); o->fz = -cosf(a); o->rx = cosf(a); o->rz = sinf(a); o->hood = q->deck; o->top = q->decked ? q->deck : 3.9f; o->c0 = o->c1 = 0.0f; return 1;
    } else { o->x = b->x; o->z = b->z; o->road = b->y - CAR_RIDE; o->hl = b->street > 0 ? size_of(b->street, 0) : CAR_HALF_LEN; o->hw = b->street > 0 ? size_of(b->street, 1) : CAR_HALF_WID; }
    o->fx = sinf(a); o->fz = -cosf(a); o->rx = cosf(a); o->rz = sinf(a);
    o->hood = (float)street_car_hood_cu(look) * 0.01f; o->top = (float)street_car_top_cu(look) * 0.01f; o->c0 = (float)street_car_cabin_cu(look, 0) * 0.01f; o->c1 = (float)street_car_cabin_cu(look, 1) * 0.01f;
    return 1;
}
float bigo_cars_half_len(int kind) { return size_of(kind, 0); }
float bigo_cars_tail(int kind) { return size_of(kind, 3) > 0.0f ? size_of(kind, 3) + size_of(kind, 6) + size_of(kind, 5) : size_of(kind, 0); }
/* how far (x, z) is from its bodywork, whatever is nearest: 0 inside it */
float bigo_cars_off(const BuggyState *b, float x, float z) {
    float best = 1e9f; CarBox q;
    for (int part = 0; part < 2; part++) {
        if (!car_box(b, part, &q)) continue;
        float dx = x - q.x, dz = z - q.z, u = fabsf(dx * q.fx + dz * q.fz) - q.hl, w = fabsf(dx * q.rx + dz * q.rz) - q.hw; u = u < 0 ? 0 : u; w = w < 0 ? 0 : w;
        float d = sqrtf(u * u + w * w); if (d < best) best = d;
    }
    return best;
}
static float falloff(float d, float reach) { return d >= reach ? 0.0f : 1.0f - 0.6f * d / reach; }

/* ---- shooting them ------------------------------------------------------------------------------------------------- */
int bigo_cars_ray(const BigoRun *r, const ServerState *s, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist) {
    int best = -1;
    float bt = max_dist;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        const BuggyState *b = &s->buggies[k];
        if (!r->cars.mine[k] || !b->active || b->health <= 0 || b->occupant_player_id == 0) continue;
        if (bigo_boat_decked(b->boat)) { const float O[3] = { ox, oy, oz }, D[3] = { dx, dy, dz }; if (bigo_fleet_ray(b, O, D, &bt)) best = k; continue; }      /* a ship: whatever stands on it */
        for (int part = 0; part < 2; part++) {      /* into the car's own frame: right, up, forward */
        CarBox q; if (!car_box(b, part, &q)) continue;
        float px = ox - q.x, py = oy - q.road, pz = oz - q.z;
        float o[3] = { px * q.rx + pz * q.rz, py, px * q.fx + pz * q.fz }, d[3] = { dx * q.rx + dz * q.rz, dy, dx * q.fx + dz * q.fz };
        const float lo[3] = { -q.hw, 0.0f, -q.hl }, hi[3] = { q.hw, q.top, q.hl };
        float t0 = 0.0f, t1 = bt;
        for (int a = 0; a < 3 && t0 <= t1; a++) {
            if (fabsf(d[a]) < 1e-6f) { if (o[a] < lo[a] || o[a] > hi[a]) t1 = -1.0f; continue; }
            float u = (lo[a] - o[a]) / d[a], v = (hi[a] - o[a]) / d[a];
            if (u > v) { float w = u; u = v; v = w; }
            if (u > t0) t0 = u;
            if (v < t1) t1 = v;
        }
        if (t0 <= t1 && t0 < bt) { bt = t0; best = k; }
        }
    }
    if (best >= 0 && dist) *dist = bt;
    return best;
}

/* ---- solid ---------------------------------------------------------------------------------------------------------------------
 * A car that stands there, or creeps, is a thing like any other: nobody walks through it, you can stand on it, vault it and take cover
 * behind it (physics.h phys_set_solid_hooks). Two boxes: all of it up to the bonnet, and the cabin. One that is moving is run_down's. */
static const BigoRun *g_solid_run; static ServerState *g_solid_s;
void bigo_fleet_begin(BigoRun *r, ServerState *s);
void bigo_cars_solid(const BigoRun *r, ServerState *s) { g_solid_run = r; g_solid_s = s; bigo_fleet_begin((BigoRun *)r, s); }
static int solid(int k) {
    const BuggyState *b = &g_solid_s->buggies[k];
    return b->active && g_solid_run->cars.mine[k] && !b->boat && b->occupant_player_id != 0 && bigo_cars_kmh(b) < bigo_ram_min_kmh();
}
int bigo_cars_solid_ray(const float o[3], const float d[3], float *t, float n[3]) {
    int hit = bigo_fleet_solid_ray(o, d, t, n); if (!g_solid_run || !g_solid_s) return hit;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        const BuggyState *b = &g_solid_s->buggies[k]; if (!b->active || !solid(k)) continue;
        for (int piece = 0; piece < 2; piece++) {
        CarBox q_; if (!car_box(b, piece, &q_)) continue;
        float mx = q_.x - o[0], mz = q_.z - o[2], dd = d[0] * d[0] + d[2] * d[2], u = dd > 1e-6f ? (mx * d[0] + mz * d[2]) / dd : 0.0f; u = u < 0 ? 0 : u > *t ? *t : u;
        if ((mx - d[0] * u) * (mx - d[0] * u) + (mz - d[2] * u) * (mz - d[2] * u) > (q_.hl + 0.7f) * (q_.hl + 0.7f)) continue;       /* nowhere near it */
        float fx = q_.fx, fz = q_.fz, rx = q_.rx, rz = q_.rz;
        float p[3] = { -(mx * rx + mz * rz), o[1] - q_.road, -(mx * fx + mz * fz) }, v[3] = { d[0] * rx + d[2] * rz, d[1], d[0] * fx + d[2] * fz };
        for (int part = 0; part < 2; part++) {
            float lo[3] = { -q_.hw, -1.0f, -q_.hl }, hi[3] = { q_.hw, q_.hood, q_.hl }, t0 = 0.0f, t1 = *t; int ax = -1, side = 0, ok = 1;
            if (part) { hi[1] = q_.top; lo[2] = q_.c0; hi[2] = q_.c1; }
            for (int a = 0; a < 3 && ok; a++) {
                if (fabsf(v[a]) < 1e-6f) { if (p[a] < lo[a] || p[a] > hi[a]) ok = 0; continue; }
                float q = (lo[a] - p[a]) / v[a], w = (hi[a] - p[a]) / v[a]; int s0 = -1; if (q > w) { float h = q; q = w; w = h; s0 = 1; }
                if (q > t0) { t0 = q; ax = a; side = s0; }
                if (w < t1) t1 = w;
                if (t0 > t1) ok = 0;
            }
            if (!ok || ax < 0 || t0 >= *t) continue;
            *t = t0; hit = 1; n[0] = n[1] = n[2] = 0.0f;
            if (ax == 0) { n[0] = rx * (float)side; n[2] = rz * (float)side; } else if (ax == 2) { n[0] = fx * (float)side; n[2] = fz * (float)side; } else n[1] = (float)side;
        }
        }
    }
    return hit;
}
/* somebody so wide, his feet at y, is no longer in a car that stands there: which way he was put out. A car he is over, or on, or could step up on (step), is no wall */
int bigo_cars_out(float *px, float y, float *pz, float r, float step, float *nx, float *nz) {
    int out = 0; if (!g_solid_run || !g_solid_s) return 0;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        const BuggyState *b = &g_solid_s->buggies[k]; if (!b->active || (*px - b->x) * (*px - b->x) + (*pz - b->z) * (*pz - b->z) > 900.0f || !solid(k)) continue;
        for (int part = 0; part < 2; part++) {
            CarBox q; if (!car_box(b, part, &q)) continue;
            float dx = *px - q.x, dz = *pz - q.z, x = dx * q.rx + dz * q.rz, z = dx * q.fx + dz * q.fz, wide = q.hw + r, len = q.hl + r; if (fabsf(x) >= wide || fabsf(z) >= len || y + 4.0f < q.road) continue;
            if (y + step >= q.road + (z > q.c0 - r * 0.5f && z < q.c1 + r * 0.5f ? q.top : q.hood)) continue;
            float ox = wide - fabsf(x), oz = len - fabsf(z), s = ox < oz ? (x < 0 ? -1.0f : 1.0f) : (z < 0 ? -1.0f : 1.0f);
            if (ox < oz) { *nx = q.rx * s; *nz = q.rz * s; *px += *nx * ox; *pz += *nz * ox; } else { *nx = q.fx * s; *nz = q.fz * s; *px += *nx * oz; *pz += *nz * oz; }
            out = 1;
        }
    }
    return out;
}
void bigo_cars_solid_push(PlayerState *p, float was_y) {
    if (!g_solid_run || !g_solid_s || p->body_scale < 0.0f) return;
    bigo_fleet_push(p, was_y);
    for (int k = 0; k < MAX_BUGGIES; k++) {
        const BuggyState *b = &g_solid_s->buggies[k];
        if (!b->active || (p->x - b->x) * (p->x - b->x) + (p->z - b->z) * (p->z - b->z) > 900.0f || !solid(k)) continue;
        for (int part = 0; part < 2; part++) {
        CarBox q; if (!car_box(b, part, &q)) continue;
        float dx = p->x - q.x, dz = p->z - q.z, fx = q.fx, fz = q.fz, rx = q.rx, rz = q.rz, road = q.road, r = 0.97f;
        float x = dx * rx + dz * rz, z = dx * fx + dz * fz, wide = q.hw + r, len = q.hl + r;
        if (fabsf(x) >= wide || fabsf(z) >= len || p->y + HUMANOID_TALL < road) continue;
        int cabin = z > q.c0 - r * 0.5f && z < q.c1 + r * 0.5f;
        float top = road + (cabin ? q.top : q.hood);
        if (p->y >= top) continue;
        if (was_y >= top - 0.45f || (p->vy <= 0.0f && top - p->y < 0.6f) || (cabin && p->y > road + q.hood - 0.3f)) {      /* on it (off the bonnet, a step up) */
            if (p->vy < 0.0f || was_y < top) p->vy = p->vy > 0.0f ? p->vy : 0.0f;
            p->y = top; p->on_ground = 1; continue;
        }
        float ox = wide - fabsf(x), oz = len - fabsf(z), slip = p->id > 0 ? 0.10f : 0.0f;       /* out by the nearer side; the dead feel their way round it */
        if (ox < oz) { float s = x < 0 ? -1.0f : 1.0f, e = z < 0 ? -slip : slip; p->x += rx * ox * s + fx * e; p->z += rz * ox * s + fz * e; float v = (p->vx * rx + p->vz * rz) * s; if (v < 0) { p->vx -= rx * v * s; p->vz -= rz * v * s; } }
        else { float s = z < 0 ? -1.0f : 1.0f, e = x < 0 ? -slip : slip; p->x += fx * oz * s + rx * e; p->z += fz * oz * s + rz * e; float v = (p->vx * fx + p->vz * fz) * s; if (v < 0) { p->vx -= fx * v * s; p->vz -= fz * v * s; } }
        }
    }
}

static void hit(BigoRun *r, ServerState *s, int k, int amount) {
    if (k < 0 || k >= MAX_BUGGIES || !r->cars.mine[k] || !s->buggies[k].active || s->buggies[k].health <= 0) return;
    lose(&s->buggies[k], soft(r, amount * bigo_car_shot_pct() / 100, s->buggies[k].occupant_player_id == 0 ? 2 : -1));
    r->cars.yours[k] = 1;
    r->cars.shot++;
}
/* (a bullet does little to a ship; a rocket does what it is for) */
void bigo_cars_shoot(BigoRun *r, ServerState *s, int k, int amount) { if (k >= 0 && k < MAX_BUGGIES) hit(r, s, k, s->buggies[k].boat ? (amount * fleet_shot_pct(s->buggies[k].boat) + 99) / 100 : amount); }

void bigo_cars_splash(BigoRun *r, ServerState *s, float x, float y, float z, float radius, int amount) {
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k];
        if (!b->active) continue;
        float dx = b->x - x, dy = b->y - y, dz = b->z - z;
        float d = sqrtf(dx * dx + dy * dy + dz * dz) - CAR_HALF_LEN, by = bigo_cars_off(b, x, z); if (b->boat) { float up = y - (b->y - CAR_RIDE), hi = bigo_fleet_kind(b->boat)->top; dy = up < 0 ? up : up > hi ? up - hi : 0.0f; } if ((b->street > 5 || b->boat) && d > sqrtf(by * by + dy * dy)) d = sqrtf(by * by + dy * dy);      /* (a long one is hit at its near end) */
        float f = falloff(d < 0.0f ? 0.0f : d, radius);
        if (f > 0.0f) hit(r, s, k, (int)((float)amount * f) * (b->boat ? fleet_blast_pct(b->boat) : 100) / 100);
    }
}

/* ---- going up ------------------------------------------------------------------------------------------------------- */
static void hurt_hero(BigoRun *r, ServerState *s, int amount, float ax, float az, unsigned now_ms) {
    if (amount <= 0 || now_ms < r->will_until_ms) return;   /* Unbreakable Will */
    witness_ai_hurt_hero(s, amount, ax, az, now_ms);
}

/* something went up at (x, y, z): everybody and everything within `reach`. car: the one it was, or -1; rider: who sat in it, or -1 */
void bigo_burst(BigoRun *r, ServerState *s, float x, float y, float z, float reach, int full, int yours, int car, int rider, unsigned now_ms) {
    BigoCars *c = &r->cars;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        PlayerState *p = &s->players[i];
        if (!p->active || p->state == STATE_DEAD || (i == 0 ? rider == 0 : !bigo_run_target_kind(s, i))) continue;
        if (p->in_vehicle && i != rider) continue;   /* in another car: the car takes it */
        float dx = p->x - x, dy = p->y - y, dz = p->z - z, d = sqrtf(dx * dx + dy * dy + dz * dz);
        float f = i == rider ? 1.0f : falloff(d, reach);
        if (f <= 0.0f) continue;
        int amount = i == rider ? 9999 : (int)((float)full * f);
        float nx = d > 0.1f ? dx / d : 0.0f, nz = d > 0.1f ? dz / d : 0.0f;
        p->vx = nx * f * 1.2f; p->vz = nz * f * 1.2f; p->vy = 0.25f + 0.4f * f;
        if (i == 0) hurt_hero(r, s, amount * bigo_blast_hero_pct() / 100, dx, dz, now_ms);
        else if (yours) bigo_run_hit(r, s, i, amount, now_ms);
        else {   /* The Men's own doing: nobody's kill */
            p->health -= amount;
            if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; c->not_yours[i] = 1; }
        }
        p->death_dir_x = nx; p->death_dir_z = nz;
    }
    for (int i = 0; i < BIGO_CLONES_MAX; i++) {
        BigoClone *q = &r->clones[i];
        if (!q->active) continue;
        float dx = q->x - x, dz = q->z - z, f = falloff(sqrtf(dx * dx + dz * dz), reach);
        q->hp -= (int)((float)full * f);
    }
    for (int j = 0; j < MAX_BUGGIES; j++) {   /* the next one along: it goes up on the next tick */
        BuggyState *q = &s->buggies[j];
        if (j == car || !c->mine[j] || !q->active || q->health <= 0) continue;
        float dx = q->x - x, dy = q->y - y, dz = q->z - z;
        float f = falloff(sqrtf(dx * dx + dy * dy + dz * dz), reach);
        if (f <= 0.0f) continue;
        lose(q, soft(r, (int)((float)full * f) * bigo_blast_car_pct() / 100, q->occupant_player_id == 0 ? 1 : -1));
        q->vy += 0.2f * f;
        if (yours) c->yours[j] = 1;
    }
    bigo_pumps_heat(r, x, y, z, reach, yours);
    if (r->blast) r->blast(x, y + 1.0f, z, reach, now_ms);
}

static void blow_up(BigoRun *r, ServerState *s, int k, unsigned now_ms) {
    BuggyState *b = &s->buggies[k];
    BigoCars *c = &r->cars;
    PlayerState *h = &s->players[0];
    int rider = b->occupant_player_id, foe = c->foe[k];
    int yours = c->yours[k] || rider == 0;
    b->occupant_player_id = -1;
    c->foe[k] = 0;
    c->foes_wrecked += foe > 0;
    for (; c->load[k] > 0; c->load[k]--) if (yours) { r->men_killed++; r->kills++; }      /* whoever still sat in it */
    c->ride[k] = BIGO_RIDE_NONE;
    if (rider == 0) {   /* thrown clear of it */
        h->in_vehicle = 0; h->vehicle_type = VEH_NONE;
        h->y = b->y; h->vy = 0.5f;
        if (now_ms >= r->will_until_ms) {
            h->health -= bigo_car_eject_damage();
            if (h->health <= 0) { h->health = 0; h->state = STATE_DEAD; }
        }
        bigo_run_toast(r, now_ms, b->boat ? "THE BOAT IS GONE" : "THE CAR IS GONE");
    }
    if (rider > 0 && rider < MAX_CLIENTS) s->players[rider].in_vehicle = 0;
    bigo_burst(r, s, b->x, b->y, b->z, (float)bigo_blast_m(), bigo_blast_damage(), yours, k, rider, now_ms);
    b->vy = 0.35f;   /* the shell jumps */
}

/* ---- hitting things: speed gone in one tick, and car against car ------------------------------------------------------ */
static void crash(BigoRun *r, ServerState *s, int k, int kmh, int share) {
    BuggyState *b = &s->buggies[k];
    if (r->cozy.on) return;      /* SNUGPIT: a bump, and that is all */
    int d = bigo_crash_damage(kmh) * share / 100;
    if (b->boat) d = d * fleet_crash_pct(b->boat) / 100;
    if (r->have[BIGO_CARD_GETAWAY] && b->occupant_player_id == 0) d = d * bigo_getaway_crash_pct() / 100;
    if (r->story.on) d = d * story_car_pct(0) / 100;
    if (d <= 0) return;
    lose(b, d);
    r->cars.crashes++; r->cars.last_crash_kmh = kmh;
    if (b->occupant_player_id == 0) r->cars.yours[k] = 1;
}

/* a car is discs along it: two for an ordinary one, more for a long one, and its trailer's. {x, z, radius} */
static float disc_end(const BuggyState *b) { return b->boat ? bigo_fleet_kind(b->boat)->hl : b->street <= 5 ? 2.2f : size_of(b->street, 3) > 0.0f ? size_of(b->street, 3) + size_of(b->street, 6) + size_of(b->street, 5) : size_of(b->street, 0); }
static int discs(const BuggyState *b, float (*out)[3]) {
    int n = 0; CarBox q;
    for (int part = 0; part < 2; part++) {
        if (!car_box(b, part, &q)) continue;
        int small = b->street <= 5 && b->boat <= BIGO_BOAT_JETSKI; float R = small ? 2.1f : q.hw + 0.1f, end = small ? 2.2f : q.hl - R; int m = small ? 2 : (int)ceilf(2.0f * end / (R * 1.7f)) + 1; if (m > 5) m = 5;
        for (int k = 0; k < m; k++) { float off = -end + 2.0f * end * (float)k / (float)(m - 1); out[n][0] = q.x + q.fx * off; out[n][1] = q.z + q.fz * off; out[n][2] = R; n++; }
    }
    return n;
}

static void crashes(BigoRun *r, ServerState *s) {
    BigoCars *c = &r->cars;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        const BuggyState *b = &s->buggies[k];
        if (!c->mine[k] || !b->active || b->health <= 0 || !c->seen_v[k]) continue;
        float dx = b->vx - c->pvx[k], dz = b->vz - c->pvz[k];
        crash(r, s, k, (int)(sqrtf(dx * dx + dz * dz) * CAR_KMH), 100);
    }
    /* each car is two discs, front and back */
    for (int i = 0; i < MAX_BUGGIES; i++) for (int j = i + 1; j < MAX_BUGGIES; j++) {
        BuggyState *a = &s->buggies[i], *b = &s->buggies[j];
        if (!c->mine[i] || !c->mine[j] || !a->active || !b->active || fabsf(a->y - b->y) > 3.5f) continue;
        if (bigo_boat_decked(a->boat) || bigo_boat_decked(b->boat)) continue;      /* (bigo_fleet.c, alongside) */
        float cx = b->x - a->x, cz = b->z - a->z, far_ = disc_end(a) + disc_end(b) + 5.1f;
        if (cx * cx + cz * cz > far_ * far_) continue;
        float at[2][10][3], deep = 0.0f, nx = 0.0f, nz = 0.0f; int na = discs(a, at[0]), nb = discs(b, at[1]);
        for (int u = 0; u < na; u++) for (int v = 0; v < nb; v++) {
            float dx = at[1][v][0] - at[0][u][0], dz = at[1][v][1] - at[0][u][1], d = sqrtf(dx * dx + dz * dz), both = at[0][u][2] + at[1][v][2];
            if (both - d > deep && d > 0.01f) { deep = both - d; nx = dx / d; nz = dz / d; }
        }
        if (deep <= 0.0f) continue;
        float ha = 0.5f; if (a->boat && b->boat) { float wa = bigo_fleet_kind(a->boat)->weight, wb = bigo_fleet_kind(b->boat)->weight; ha = wb / (wa + wb); } if (a->street > 5 || b->street > 5) { float wa = (float)street_car_pm(a->street, 0), wb = (float)street_car_pm(b->street, 0); ha = wb / (wa + wb); }      /* (a truck does not step aside for a hatchback) */
        a->x -= nx * deep * ha; a->z -= nz * deep * ha;
        b->x += nx * deep * (1.0f - ha); b->z += nz * deep * (1.0f - ha);
        float closing = (a->vx - b->vx) * nx + (a->vz - b->vz) * nz;
        if (closing <= 0.0f) continue;
        /* the light one is thrown, the heavy one hardly feels it */
        float ma = (float)street_car_pm(a->street, 0), mb = (float)street_car_pm(b->street, 0), push = closing * 1.2f / (ma + mb);
        a->vx -= nx * push * mb; a->vz -= nz * push * mb;
        b->vx += nx * push * ma; b->vz += nz * push * ma;
        int kmh = (int)(closing * CAR_KMH), hero = a->occupant_player_id == 0 || b->occupant_player_id == 0;
        crash(r, s, i, kmh, bigo_bump_share_pct()); crash(r, s, j, kmh, bigo_bump_share_pct());
        if (hero && kmh >= bigo_crash_min_kmh()) c->yours[i] = c->yours[j] = 1;
    }
}

/* ---- The Men at the wheel ------------------------------------------------------------------------------------------- */
int bigo_cars_foes(const BigoRun *r) {
    int n = 0;
    for (int k = 0; k < MAX_BUGGIES; k++) n += r->cars.foe[k] > 0;
    return n;
}
static int riding(const BigoCars *c, int k) { return c->ride[k] == BIGO_RIDE_COMES || c->ride[k] == BIGO_RIDE_STOPS; }
int bigo_cars_hunters(const BigoRun *r) { int n = 0; for (int k = 0; k < MAX_BUGGIES; k++) n += r->cars.foe[k] > 0 && !riding(&r->cars, k); return n; }
int bigo_rides_aboard(const BigoRun *r) { int n = 0; for (int k = 0; k < MAX_BUGGIES; k++) if (riding(&r->cars, k)) n += r->cars.load[k]; return n; }
int bigo_rides_coming(const BigoRun *r) { if (r->cars.call_ms) return 1; for (int k = 0; k < MAX_BUGGIES; k++) if (riding(&r->cars, k)) return 1; return 0; }
int bigo_rides_on(const BigoRun *r, const BigoCity *city, unsigned now_ms) { return city && city->built && !r->isles.at && !r->sea.swims && !r->sea.under && (int)(r->cars.foot_until_ms - now_ms) <= 0; }

static int driving_man(const ServerState *s, int slot) {
    return slot > 0 && bigo_run_target_kind(s, slot) == 4 && s->players[slot].in_vehicle;
}

static void foe_out(BigoCars *c, ServerState *s, int k) {   /* he gets out: a Man on foot like the others */
    BuggyState *b = &s->buggies[k];
    PlayerState *p = &s->players[c->foe[k]];
    float rad = -b->yaw * 0.0174533f;
    p->in_vehicle = 0; p->vehicle_type = VEH_NONE;
    p->in_drive_fwd = p->in_drive_steer = 0.0f; p->in_jump = 0;
    p->x = b->x - cosf(rad) * 4.0f; p->z = b->z - sinf(rad) * 4.0f; p->y = b->y - CAR_RIDE + 0.2f;
    p->health = p->health * (100 - bigo_car_soak_pct()) / 100;
    if (p->health < 1) p->health = 1;
    b->occupant_player_id = -1;
    c->foe[k] = 0;
}

/* he and his car, gone from the world */
static void foe_gone(BigoRun *r, ServerState *s, int k) {
    BigoCars *c = &r->cars; int man = c->foe[k];
    if (man > 0 && driving_man(s, man)) { witness_ai_despawn_body(s, man); r->alive[man] = 0; r->kind[man] = 0; }
    s->buggies[k].occupant_player_id = -1; s->buggies[k].active = 0; c->mine[k] = 0; c->foe[k] = 0; c->ride[k] = BIGO_RIDE_NONE; c->load[k] = 0;
}
void bigo_cars_foes_gone(BigoRun *r, ServerState *s) { for (int k = 0; k < MAX_BUGGIES; k++) if (r->cars.foe[k] || riding(&r->cars, k)) foe_gone(r, s, k); r->cars.call_ms = 0; }
/* STORY, and nobody is after you any more: he drives away, and is gone when he is far off or behind your back */
static int foe_calm(const BigoRun *r) { return r->story.on && !r->story.stars; }
static int foe_left(const ServerState *s, int k) {
    const PlayerState *h = &s->players[0]; float a = h->yaw * 0.0174533f, dx = s->buggies[k].x - h->x, dz = s->buggies[k].z - h->z, d2 = dx * dx + dz * dz;
    return d2 > 230.0f * 230.0f || (d2 > 90.0f * 90.0f && -dx * sinf(a) - dz * cosf(a) < 0.0f);
}

/* a place for one more car of theirs: an empty one, or that of a parked car a long way off that nobody looks at */
static int foe_seat(const BigoCars *c, const ServerState *s) {
    int slot = -1; float most = 90.0f * 90.0f;
    for (int k = 0; k < MAX_BUGGIES; k++) if (!s->buggies[k].active) return k;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        const BuggyState *b = &s->buggies[k]; float dx = b->x - s->players[0].x, dz = b->z - s->players[0].z, d2 = dx * dx + dz * dz;
        if (c->mine[k] && b->occupant_player_id < 0 && !c->foe[k] && !riding(c, k) && !c->yours[k] && !b->boat && d2 > most && foe_left(s, k)) { most = d2; slot = k; }
    }
    return slot;
}

/* one of their cars, streets away, with a Man at the wheel. ride: 0 it hunts you; else that kind + 1, with `load` more in it */
static int foe_spawn(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, int ride, int load) {
    BigoCars *c = &r->cars;
    PlayerState mark = s->players[0]; const PlayerState *h = &mark; int blind = r->story.on && r->story.blind;
    if (ride && blind) { mark.x = r->story.last_x; mark.y = r->story.last_y; mark.z = r->story.last_z; }      /* they come to where you were */
    int slot = foe_seat(c, s);
    if (slot < 0) return 0;
    float lx = -sinf(h->yaw * 0.0174533f), lz = -cosf(h->yaw * 0.0174533f);
    for (int tries = 0; tries < 24; tries++) {
        unsigned hh = h32(r->seed ^ now_ms * 2654435761u ^ (unsigned)tries * 40503u);
        float a = (float)(hh % 6283u) * 0.001f, d = ride ? (float)ride_come_u() * (1.0f + (float)((hh >> 13) % 34u) * 0.01f) : 150.0f + (float)((hh >> 13) % 60u);
        float x = h->x + sinf(a) * d, z = h->z + cosf(a) * d, y = h->y, wx = h->x, wz = h->z;
        if (city && city->built) {   /* onto the nearest street */
            float P = (float)city->pitch, gx = floorf(x / P + 0.5f) * P, gz = floorf(z / P + 0.5f) * P;
            if (fabsf(x - gx) < fabsf(z - gz)) x = gx; else z = gz;
            if (tries < 20 && (bigo_street_tier(city, 1, (int)floorf(x / P + 0.5f)) == 0 && x == gx)) continue;
            if (tries < 20 && (bigo_street_tier(city, 0, (int)floorf(z / P + 0.5f)) == 0 && z == gz)) continue;      /* (their cars come by road) */
            if (!bigo_city_street_y(city, x, z, &y)) continue;
            if (!bigo_city_route(city, x, y, z, h->x, h->y, h->z, &wx, &wz)) { wx = h->x; wz = h->z; }
        }
        float dx = x - h->x, dz = z - h->z, dd = sqrtf(dx * dx + dz * dz);
        if (dd < (ride ? 150.0f : 120.0f) || dd > (ride ? 275.0f : 250.0f)) continue;
        if (ride) { float ox = x - s->players[0].x, oz = z - s->players[0].z; if (ox * ox + oz * oz < 110.0f * 110.0f) continue; }
        if (tries < 16 && (dx * lx + dz * lz) / dd > 0.5f) continue;   /* not in front of your eyes, if there is a choice */
        int taken = 0;
        for (int k = 0; k < MAX_BUGGIES; k++) {
            float ox = s->buggies[k].x - x, oz = s->buggies[k].z - z;
            taken |= s->buggies[k].active && ox * ox + oz * oz < 20.0f * 20.0f;
        }
        if (taken) continue;
        int man = witness_ai_spawn_the_men(s, 0, 85, 15, x, y, z, now_ms); if (man <= 0 && witness_ai_make_room(s)) man = witness_ai_spawn_the_men(s, 0, 85, 15, x, y, z, now_ms);
        if (man <= 0) return 0;
        r->person[man] = 3;
        PlayerState *p = &s->players[man];
        park(c, s, slot, 0u, ride ? ride - 1 : street_car_men(), 1, x, y, z, atan2f(-(wx - x), -(wz - z)) * 57.29578f);   /* The Men drive black */
        BuggyState *b = &s->buggies[slot];
        b->occupant_player_id = man;
        p->in_vehicle = 1; p->vehicle_type = VEH_BUGGY;
        p->health = bigo_men_hp(r->men_level) * 100 / (100 - bigo_car_soak_pct());   /* the bodywork is between you and him */
        c->foe[slot] = man;
        c->foe_stuck_ms[slot] = now_ms; c->foe_back_ms[slot] = c->foe_run_ms[slot] = 0;
        if (ride) { c->ride[slot] = BIGO_RIDE_COMES; c->load[slot] = (signed char)load; c->ride_ms[slot] = c->ride_slow_ms[slot] = now_ms; c->ride_best_ms[slot] = 0; c->rides_came++; return 1; }
        if (!c->foes_came++) bigo_run_toast(r, now_ms, "THE MEN ARE DRIVING");
        return 1;
    }
    return 0;
}

/* ---- a squad comes by car ------------------------------------------------------------------------------------------ */
/* the next one gets out, on the one side and then the other. 0: there is no room for him in the world just now */
static int step_out(BigoRun *r, ServerState *s, const BigoCity *city, int k, unsigned now_ms) {
    BigoCars *c = &r->cars; const BuggyState *b = &s->buggies[k]; CarBox q; car_box(b, 0, &q);
    for (int t = 0; t < 4; t++) {      /* front and back doors, left and right: whichever is not against a wall */
        int n = c->left[k] + t; float side = (n & 1) ? 1.0f : -1.0f, along = (n & 2) ? -0.45f : 0.15f, out = q.hw + 2.4f, x = q.x + q.rx * side * out + q.fx * q.hl * along, z = q.z + q.rz * side * out + q.fz * q.hl * along, y = q.road;
        if (t < 3 && city && city->built && (!bigo_city_stand_y(city, x, z, &y) || fabsf(y - q.road) > 4.0f)) continue;
        int man = witness_ai_spawn_the_men(s, 0, 85, 15, x, y + 0.2f, z, now_ms); if (man <= 0 && witness_ai_make_room(s)) man = witness_ai_spawn_the_men(s, 0, 85, 15, x, y + 0.2f, z, now_ms);
        if (man <= 0) return 0;
        r->person[man] = 2;
        s->players[man].yaw = atan2f(-(s->players[0].x - x), -(s->players[0].z - z)) * 57.29578f;
        c->left[k]++; c->load[k]--; return 1;
    }
    return 0;
}
/* the kerb nearest to (x, z), when that is off the road: a car goes no further. 0: it is on it, or there is none */
static int kerb(const BigoCity *city, float x, float z, float *kx, float *kz) {
    float y, best = 1e9f; if (!city || !city->built || bigo_city_street_y(city, x, z, &y)) return 0;
    float P = (float)city->pitch; int i = (int)floorf(x / P), j = (int)floorf(z / P);
    for (int n = 0; n < 4; n++) {
        int line = n < 2 ? i + n : j + n - 2; float qx = n < 2 ? (float)line * P : x, qz = n < 2 ? z : (float)line * P, d = fabsf(qx - x) + fabsf(qz - z);
        if (d < best && bigo_street_tier(city, n < 2, line) != 0 && bigo_city_street_y(city, qx, qz, &y)) { best = d; *kx = qx; *kz = qz; }
    }
    return best < 1e8f;
}
static void ride_stop(BigoCars *c, int k, unsigned now_ms) { c->ride[k] = BIGO_RIDE_STOPS; c->ride_ms[k] = now_ms; c->ride_out_ms[k] = 0; }
/* on the road: is this the place to get out? */
static void ride_there(BigoRun *r, ServerState *s, const BigoCity *city, int k, unsigned now_ms) {
    BigoCars *c = &r->cars; const BuggyState *b = &s->buggies[k]; const PlayerState *h = &s->players[0]; int blind = r->story.on && r->story.blind, mine = bigo_cars_driven(s);
    float dx = (blind ? r->story.last_x : h->x) - b->x, dz = (blind ? r->story.last_z : h->z) - b->z, d = sqrtf(dx * dx + dz * dz);
    if (bigo_cars_kmh(b) > 7) c->ride_slow_ms[k] = now_ms;
    if (b->health * 100 < bigo_cars_hull(b) * ride_bail_pct() || !c->foe[k]) { ride_stop(c, k, now_ms); return; }
    if (now_ms - c->ride_slow_ms[k] > (unsigned)ride_stuck_ms() && d < 170.0f) { ride_stop(c, k, now_ms); return; }
    if (!blind && mine >= 0 && bigo_cars_kmh(&s->buggies[mine]) > 22 && now_ms - c->ride_ms[k] < 3u * (unsigned)ride_long_ms()) return;      /* you drive: so do they, for as long as you do */
    float kx, kz; if (kerb(city, b->x + dx, b->z + dz, &kx, &kz)) { float ex = kx - b->x, ez = kz - b->z, e = sqrtf(ex * ex + ez * ez); if (e < (float)ride_kerb_u()) { ride_stop(c, k, now_ms); return; } }
    if (!c->ride_best_ms[k] || d < c->ride_best[k] - 6.0f) { c->ride_best[k] = d; c->ride_best_ms[k] = now_ms; }
    else if (now_ms - c->ride_best_ms[k] > (unsigned)ride_vain_ms() && d < 130.0f) { ride_stop(c, k, now_ms); return; }
    int sees = !blind && witness_ai_clear_between(&s->players[c->foe[k]], h);
    if (d < (float)(sees ? ride_stop_u() : ride_near_u()) || (now_ms - c->ride_ms[k] > (unsigned)ride_long_ms() && d < 200.0f)) ride_stop(c, k, now_ms);
}
void bigo_rides_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoCars *c = &r->cars; int on = r->men_level > 0 && bigo_rides_on(r, city, now_ms), stands = 0, oldest = -1;
    if (r->men_due <= 0 || r->men_level <= 0) { c->call_ms = 0; c->call_tries = 0; }
    else if (on && !c->call_ms) { c->call_ms = now_ms + (unsigned)ride_call_ms(r->men_level); if (!c->call_ms) c->call_ms = 1u; c->call_tries = 0; }
    if (on && c->call_ms && (int)(now_ms - c->call_ms) >= 0 && r->story.on && r->story.blind) {      /* you are a long way from where they are sent: they look there, and find nobody */
        float dx = r->story.last_x - s->players[0].x, dz = r->story.last_z - s->players[0].z; if (dx * dx + dz * dz > 330.0f * 330.0f) { r->men_due = 0; c->call_ms = 0; }
    }
    if (on && c->call_ms && (int)(now_ms - c->call_ms) >= 0) {
        for (int n = 0; r->men_due > 0 && n < 4; n++) {
            int van = ride_van(r->men_level, n), take = ride_seats(van); if (take > r->men_due) take = r->men_due;
            if (!foe_spawn(r, s, city, now_ms + (unsigned)n * 97u, 1 + (van ? street_car_men_van() : street_car_men()), take - 1)) break;
            r->men_due -= take;
        }
        if (r->men_due > 0) {      /* no street for it just now: again in a moment; and if there is none at all, they walk */
            c->call_ms = now_ms + 700u; if (++c->call_tries > 9) { c->call_ms = 0; c->call_tries = 0; c->foot_until_ms = now_ms + 6000u; }
        } else c->call_ms = 0;
    }
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k]; if (!c->ride[k]) continue;
        if (!c->mine[k] || !b->active || b->health <= 0) { if (!b->active || !c->mine[k]) c->ride[k] = BIGO_RIDE_NONE; continue; }
        if (c->ride[k] == BIGO_RIDE_STANDS) {
            if (b->occupant_player_id >= 0) { c->ride[k] = BIGO_RIDE_NONE; continue; }      /* you have it now */
            stands++; if (oldest < 0 || c->ride_ms[k] < c->ride_ms[oldest]) oldest = k;
            if (now_ms - c->ride_ms[k] > (unsigned)ride_keep_ms() && foe_left(s, k)) { b->active = 0; c->mine[k] = 0; c->ride[k] = BIGO_RIDE_NONE; stands--; if (oldest == k) oldest = -1; }
            continue;
        }
        if (foe_calm(r)) { if (!c->foe[k]) { c->ride[k] = BIGO_RIDE_STANDS; c->ride_ms[k] = now_ms; c->load[k] = 0; } continue; }      /* they have lost you: he drives off with them */
        if (c->ride[k] == BIGO_RIDE_COMES) { ride_there(r, s, city, k, now_ms); continue; }
        if (!c->ride_out_ms[k]) { if (bigo_cars_kmh(b) > 7 && now_ms - c->ride_ms[k] < 3000u) continue; c->ride_out_ms[k] = now_ms + (unsigned)ride_door_ms(); }
        if ((int)(now_ms - c->ride_out_ms[k]) < 0) continue;
        c->ride_out_ms[k] = now_ms + (unsigned)ride_out_ms();
        if (c->load[k] > 0 && !step_out(r, s, city, k, now_ms) && now_ms - c->ride_ms[k] > 9000u) c->load[k] = 0;      /* (the world is full: they stay in it) */
        if (c->load[k] > 0) continue;
        if (c->foe[k]) foe_out(c, s, k);      /* and he after them */
        c->ride[k] = BIGO_RIDE_STANDS; c->ride_ms[k] = now_ms; c->rides_landed++; c->landed_ms = now_ms; c->landed_x = b->x; c->landed_z = b->z;
    }
    if (stands > ride_keep() && oldest >= 0) { float dx = s->buggies[oldest].x - s->players[0].x, dz = s->buggies[oldest].z - s->players[0].z; if (dx * dx + dz * dz > 40.0f * 40.0f && foe_left(s, oldest)) { s->buggies[oldest].active = 0; c->mine[oldest] = 0; c->ride[oldest] = BIGO_RIDE_NONE; } }
}

/* ---- on the water ---------------------------------------------------------------------------------------------------- */
/* are you out there: past the piers of a city on the sea, in the water, on it, or on an island? */
static int at_sea(const BigoRun *r, const ServerState *s, const BigoCity *city) { const PlayerState *h = &s->players[0]; return r->sea.on && city && city->coast > 0 && h->x > (float)(city->coast * city->pitch) + 176.0f; }
static float shoal(const BigoCity *city, float x, float z) { return bigo_city_ground_y(city, x, z); }
static int foe_afloat(const BigoRun *r) { int n = 0; for (int k = 0; k < MAX_BUGGIES; k++) n += r->cars.foe[k] > 0 && r->cars.ride[k] == BIGO_RIDE_NONE; return n; }
/* a boat of theirs, a way off, with a Man at the wheel */
static int patrol_spawn(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoCars *c = &r->cars; const PlayerState *h = &s->players[0]; int slot = foe_seat(c, s); if (slot < 0) return 0;
    float lx = -sinf(h->yaw * 0.0174533f), lz = -cosf(h->yaw * 0.0174533f); const FleetKind *K = bigo_fleet_kind(fleet_patrol());
    for (int t = 0; t < 30; t++) {
        unsigned q = h32(r->seed ^ now_ms * 2654435761u ^ (unsigned)t * 77551u); float a = (float)(q % 6283u) * 0.001f, d = (float)fleet_patrol_come_u() + (float)((q >> 13) % 50u), x = h->x + sinf(a) * d, z = h->z + cosf(a) * d;
        if (x < (float)(city->coast * city->pitch) + 190.0f || (t < 20 && (sinf(a) * lx + cosf(a) * lz) > 0.45f)) continue;
        float yaw = atan2f(-(h->x - x), -(h->z - z)) * 57.29578f; if (shoal(city, x, z) > -5.0f || bigo_fleet_shut(city, K, x, z, yaw)) continue;
        int taken = 0; for (int k = 0; k < MAX_BUGGIES; k++) { const BuggyState *b = &s->buggies[k]; if (b->active && bigo_cars_off(b, x, z) < 24.0f) taken = 1; } if (taken) continue;
        int man = witness_ai_spawn_the_men(s, 0, 85, 15, x, 1.0f, z, now_ms); if (man <= 0 && witness_ai_make_room(s)) man = witness_ai_spawn_the_men(s, 0, 85, 15, x, 1.0f, z, now_ms); if (man <= 0) return 0;
        r->person[man] = 3; PlayerState *p = &s->players[man]; park(c, s, slot, 0u, 0, 1, x, 0.0f, z, yaw); BuggyState *b = &s->buggies[slot]; b->rally = 0; b->susp = 0; b->boat = fleet_patrol(); b->health = bigo_cars_hull(b); b->occupant_player_id = man; r->sea.afloat[slot] = 0; r->sea.fleet.way[slot] = r->sea.fleet.mine[slot] = 0;
        p->in_vehicle = 1; p->vehicle_type = VEH_BUGGY; p->health = bigo_men_hp(r->men_level) * 100 / (100 - bigo_car_soak_pct());
        c->foe[slot] = man; c->foe_stuck_ms[slot] = now_ms; c->foe_back_ms[slot] = c->foe_run_ms[slot] = 0; if (!c->boats_came++) bigo_run_toast(r, now_ms, "THE MEN HAVE BOATS"); return 1;
    }
    return 0;
}
/* the gun in its bow: bursts, most of them into the water round you or into what you sit in */
static void patrol_gun(BigoRun *r, ServerState *s, int k, float d, unsigned now_ms) {
    BigoCars *c = &r->cars; const PlayerState *h = &s->players[0]; const BuggyState *b = &s->buggies[k]; int lv = r->men_level < 1 ? 1 : r->men_level > 4 ? 4 : r->men_level;
    if (foe_calm(r) || h->state == STATE_DEAD || d > (float)fleet_gun(0, lv) || (r->story.on && r->story.blind)) { c->gun_n[k] = 0; return; }
    if (!c->gun_n[k]) { if (!c->gun_ms[k] || (int)(now_ms - c->gun_ms[k]) > 6000) c->gun_ms[k] = now_ms + 900u + 350u * (unsigned)(k % 4); if ((int)(now_ms - c->gun_ms[k]) < 0) return; c->gun_n[k] = (unsigned char)fleet_gun(1, lv); }
    if ((int)(now_ms - c->gun_ms[k]) < 0) return;
    FleetAt f; float m[3], n[3], t = 0.97f; bigo_fleet_at(b, &f); bigo_fleet_spot(&f, 0.0f, 7.2f, 6.5f, m); const float to[3] = { h->x, h->y + HUMANOID_CHEST, h->z }, dir[3] = { to[0] - m[0], to[1] - m[1], to[2] - m[2] };
    if (!bigo_fleet_solid_ray(m, dir, &t, n)) {      /* (not through a ship) */
        int mine = bigo_cars_driven(s); float v = mine >= 0 ? sqrtf(s->buggies[mine].vx * s->buggies[mine].vx + s->buggies[mine].vz * s->buggies[mine].vz) : 0.0f; unsigned q = h32(now_ms * 2654435761u ^ (unsigned)k * 7919u ^ r->seed); int roll = (int)(q % 100u), pct = fleet_gun(v > 0.5f ? 5 : 4, lv), hit = roll < pct;
        float miss = hit ? 0.0f : (2.2f + (float)((q >> 8) % 400u) * 0.01f) * (q & 128u ? 1.0f : -1.0f), l = d > 1.0f ? 1.0f / d : 1.0f;
        witness_ai_man_shot_by_host(c->foe[k], m[0], m[1], m[2], to[0] - dir[2] * l * miss, hit ? to[1] : 0.4f, to[2] + dir[0] * l * miss, hit);
        if (hit) hurt_hero(r, s, soft(r, fleet_gun(6, lv), 3), dir[0], dir[2], now_ms);
        else { bigo_sea_splash(r, to[0] - dir[2] * l * miss, to[2] + dir[0] * l * miss, 0.18f); if (mine >= 0 && (int)((q >> 17) % 100u) < fleet_gun(7, lv)) lose(&s->buggies[mine], soft(r, fleet_gun(6, lv), 2) * (s->buggies[mine].boat ? fleet_shot_pct(s->buggies[mine].boat) : 100) / 100); }
    }
    c->gun_ms[k] = now_ms + (unsigned)(--c->gun_n[k] ? fleet_gun(2, lv) : fleet_gun(3, lv));
}
/* and his hands: at you, and then round you, never where it gets shallow */
static void patrol_drive(BigoRun *r, ServerState *s, const BigoCity *city, int k, unsigned now_ms) {
    BigoCars *c = &r->cars; const PlayerState *h = &s->players[0]; BuggyState *b = &s->buggies[k]; PlayerState *p = &s->players[c->foe[k]]; float rad = -b->yaw * 0.0174533f, fx = sinf(rad), fz = -cosf(rad), rx = cosf(rad), rz = sinf(rad), v = sqrtf(b->vx * b->vx + b->vz * b->vz);
    float tx = h->x, tz = h->z, dx = tx - b->x, dz = tz - b->z, d = sqrtf(dx * dx + dz * dz) + 0.01f, hold = (float)fleet_patrol_hold_u() * (1.0f + 0.35f * (float)(k % 3)), way = k & 1 ? 1.0f : -1.0f, want = 1.0f; int ship = bigo_fleet_deck_of(r, 0), mine = bigo_cars_driven(s);
    if (ship >= 0) hold += bigo_fleet_kind(s->buggies[ship].boat)->hw; else if (mine >= 0 && s->buggies[mine].boat) hold += bigo_fleet_kind(s->buggies[mine].boat)->hw * 0.8f;
    patrol_gun(r, s, k, d, now_ms); p->in_jump = 0; if (foe_calm(r)) { dx = -dx; dz = -dz; } else if (d < hold * 2.2f) { float t = (d - hold) / hold; t = t < -1 ? -1 : t > 1 ? 1 : t; float ox = -dz / d * way, oz = dx / d * way; dx = dx / d * t + ox * (1.0f - 0.6f * fabsf(t)); dz = dz / d * t + oz * (1.0f - 0.6f * fabsf(t)); want = mine >= 0 ? 1.0f : 0.62f; }
    /* what lies ahead: it looks three ways, further the faster it goes */
    float look = 26.0f + v * 34.0f, best = -1e9f, gx = dx, gz = dz, l = sqrtf(dx * dx + dz * dz) + 0.01f, cs = 1, sn = 0; dx /= l; dz /= l;
    for (int t = 0; t < 9; t++) {
        float a = (float)((t + 1) / 2) * 0.42f * (t & 1 ? 1.0f : -1.0f); cs = cosf(a); sn = sinf(a); float ux = dx * cs - dz * sn, uz = dx * sn + dz * cs, bad = 0;
        for (int e = 1; e <= 2; e++) { float x = b->x + ux * look * 0.5f * (float)e, z = b->z + uz * look * 0.5f * (float)e; if (shoal(city, x, z) > -3.2f || x < (float)(city->coast * city->pitch) + 176.0f) bad += 2.0f; for (int j = 0; j < MAX_BUGGIES; j++) if (j != k && s->buggies[j].active && bigo_boat_decked(s->buggies[j].boat) && bigo_cars_off(&s->buggies[j], x, z) < 7.0f) bad += 1.5f; }
        float good = -bad - fabsf(a) * 0.35f; if (good > best) { best = good; gx = ux; gz = uz; }
    }
    float err = atan2f(gx * rx + gz * rz, gx * fx + gz * fz), steer = err * 1.9f, drive = fabsf(err) > 1.2f ? 0.45f : want; if (v > 0.05f) c->foe_stuck_ms[k] = now_ms;
    if (now_ms < c->foe_back_ms[k]) { drive = -1.0f; steer = -steer; } else if (now_ms - c->foe_stuck_ms[k] > 1500u) { c->foe_back_ms[k] = now_ms + 1600u; c->foe_stuck_ms[k] = now_ms + 1600u; }
    p->in_drive_fwd = drive; p->in_drive_steer = steer > 1 ? 1 : steer < -1 ? -1 : steer; p->in_gear_up = p->in_gear_down = 0; p->in_clutch = 0.0f;
}

/* his hands on the wheel for one tick */
static void foe_drive(BigoRun *r, ServerState *s, const BigoCity *city, int k, unsigned now_ms) {
    BigoCars *c = &r->cars;
    const PlayerState *h = &s->players[0];
    BuggyState *b = &s->buggies[k];
    PlayerState *p = &s->players[c->foe[k]];
    float rad = -b->yaw * 0.0174533f, fx = sinf(rad), fz = -cosf(rad), rx = cosf(rad), rz = sinf(rad);
    int kmh = bigo_cars_kmh(b);
    p->in_jump = 0; p->in_gear_up = p->in_gear_down = 0; p->in_clutch = 0.0f;
    if (c->ride[k] == BIGO_RIDE_STOPS && !foe_calm(r)) { p->in_drive_fwd = kmh > 7 ? -1.0f : 0.0f; p->in_drive_steer = 0.0f; p->in_jump = kmh > 3; return; }      /* here: everybody out */
    if (b->health <= 75 && !riding(c, k)) {   /* on fire: pull up and get out */
        p->in_drive_fwd = kmh > 8 ? -1.0f : 0.0f; p->in_drive_steer = 0.0f;
        if (kmh <= 8) foe_out(c, s, k);
        return;
    }
    /* where to: along the streets, then straight at you with a little lead; to where you were, when that is all they know */
    float tox = h->x, toy = h->y, toz = h->z; int blind = r->story.on && r->story.blind; if (blind) { tox = r->story.last_x; toy = r->story.last_y; toz = r->story.last_z; }
    int calm = foe_calm(r), mine_ = bigo_cars_driven(s);
    if (calm) { float ax = b->x - h->x, az = b->z - h->z, al = sqrtf(ax * ax + az * az); if (al < 1.0f) { ax = fx; az = fz; al = 1.0f; } tox = b->x + ax / al * 260.0f; toz = b->z + az / al * 260.0f; toy = b->y; blind = 1; }
    int by_road = 0; if (c->ride[k] == BIGO_RIDE_COMES && !calm && mine_ < 0) { float kx, kz; if (kerb(city, tox, toz, &kx, &kz)) { tox = kx; toz = kz; by_road = 1; } }
    float hd = sqrtf((tox - b->x) * (tox - b->x) + (toz - b->z) * (toz - b->z));
    float hvx = blind || by_road ? 0 : h->vx, hvz = blind ? 0 : h->vz;
    int mine = bigo_cars_driven(s);
    if (mine >= 0 && !blind) { hvx = s->buggies[mine].vx; hvz = s->buggies[mine].vz; }
    float speed = sqrtf(b->vx * b->vx + b->vz * b->vz), lead = speed > 0.1f ? hd / speed * 0.6f : 0.0f;
    if (lead > 40.0f) lead = 40.0f;
    float gx = tox + hvx * lead, gz = toz + hvz * lead, want = calm ? 45.0f : (float)(riding(c, k) && mine < 0 ? ride_kmh(r->men_level) : bigo_men_car_kmh(r->men_level));
    if (riding(c, k) && mine < 0 && !calm) { float to = hd - (by_road ? 0.0f : (float)ride_stop_u()), slow = 24.0f + (to > 0 ? to : 0) * 0.9f; if (want > slow) want = slow; }      /* it does not come sliding in */
    float wx, wz;
    int routed = city && city->built && hd > (by_road ? 12.0f : 45.0f) && bigo_city_route(city, b->x, b->y, b->z, tox, toy, toz, &wx, &wz);
    if (routed) {
        float nx, nz, tx = wx - b->x, tz = wz - b->z, td = sqrtf(tx * tx + tz * tz);
        gx = wx; gz = wz;
        if (td < 75.0f && bigo_city_route(city, wx, b->y, wz, tox, toy, toz, &nx, &nz)) {   /* a corner is coming: slow for it */
            float ux = nx - wx, uz = nz - wz, ul = sqrtf(ux * ux + uz * uz);
            if (ul > 1.0f && td > 1.0f && (ux * tx + uz * tz) / (ul * td) < 0.7f) want = 42.0f;
        }
    }
    float dx = gx - b->x, dz = gz - b->z, dl = sqrtf(dx * dx + dz * dz);
    if (dl < 0.1f) dl = 0.1f;
    float err = atan2f((dx * rx + dz * rz) / dl, (dx * fx + dz * fz) / dl);   /* + = to the right */
    if (!routed && hd < 32.0f && fabsf(err) > 0.9f && now_ms >= c->foe_run_ms[k]) c->foe_run_ms[k] = now_ms + 1100u;   /* past you: run out, then come round */
    float steer = err * 1.8f, drive;
    if (now_ms < c->foe_run_ms[k]) steer = 0.0f;
    else if (fabsf(err) > 0.7f && want > 38.0f) want = 38.0f;
    steer = steer > 1.0f ? 1.0f : steer < -1.0f ? -1.0f : steer;
    drive = (float)kmh < want ? 1.0f : (float)kmh > want + 12.0f ? -0.7f : 0.0f;
    if (kmh > 7) c->foe_stuck_ms[k] = now_ms;
    if (now_ms < c->foe_back_ms[k]) { drive = -1.0f; steer = -steer; }
    else if (now_ms - c->foe_stuck_ms[k] > 1300u) { c->foe_back_ms[k] = now_ms + 1500u; c->foe_stuck_ms[k] = now_ms + 1500u; }
    p->in_drive_fwd = drive; p->in_drive_steer = steer;
}

static void foes(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoCars *c = &r->cars;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        int man = c->foe[k];
        if (!man) continue;
        BuggyState *b = &s->buggies[k];
        if (!b->active || b->health <= 0) continue;   /* the wreck loop has it */
        if (!driving_man(s, man) || b->occupant_player_id != man) {   /* shot at the wheel, or gone: the car rolls on, empty */
            if (b->occupant_player_id == man) b->occupant_player_id = -1;
            if (s->players[man].state == STATE_DEAD) s->players[man].in_vehicle = 0;
            c->foe[k] = 0; if (c->ride[k] == BIGO_RIDE_COMES) ride_stop(c, k, now_ms);      /* (the others get out of it where it comes to rest) */
            continue;
        }
        if (foe_calm(r) && foe_left(s, k)) { foe_gone(r, s, k); continue; }
        if (b->boat) { float ox = b->x - s->players[0].x, oz = b->z - s->players[0].z; if (ox * ox + oz * oz > 420.0f * 420.0f || (!at_sea(r, s, city) && foe_left(s, k))) { foe_gone(r, s, k); continue; } patrol_drive(r, s, city, k, now_ms); continue; }      /* (you are ashore: they cannot follow) */
        foe_drive(r, s, city, k, now_ms);
    }
    if (!bigo_men_cars(r->men_level) || (r->story.on && r->story.blind)) return;      /* (STORY: they do not find you by driving up to you) */
    if (!c->next_foe_ms) c->next_foe_ms = now_ms + 3000u;
    if (at_sea(r, s, city)) {      /* their cars are no use to them there */
        if (now_ms >= c->next_foe_ms && foe_afloat(r) < bigo_men_cars(r->men_level)) c->next_foe_ms = now_ms + (patrol_spawn(r, s, city, now_ms) ? (unsigned)bigo_men_car_gap_ms(r->men_level) : 1000u);
        return;
    }
    if (now_ms >= c->next_foe_ms && bigo_cars_hunters(r) < bigo_men_cars(r->men_level)) {
        c->next_foe_ms = now_ms + (foe_spawn(r, s, city, now_ms, 0, 0) ? (unsigned)bigo_men_car_gap_ms(r->men_level) : 1000u);
    }
}

static int street_has_car(const BigoCars *c, const ServerState *s, unsigned key, unsigned now_ms) {
    for (int k = 0; k < MAX_BUGGIES; k++) if (c->mine[k] && s->buggies[k].active && c->home[k] == key) return 1;
    for (int k = 0; k < BIGO_CARS_SPENT; k++) if (c->spent[k] == key && now_ms < c->spent_until_ms[k]) return 1;
    return 0;
}

/* and in the driveways and the car parks round you (bigo_lots.c says where, and what), the nearest first */
static void park_lots(BigoCars *c, ServerState *s, const BigoCity *city, unsigned now_ms) {
    const PlayerState *h = &s->players[0];
    int hx = bigo_city_block_of(city, h->x), hz = bigo_city_block_of(city, h->z), live = 0;
    for (int k = 0; k < MAX_BUGGIES; k++) live += c->mine[k] && s->buggies[k].active && c->home[k] && !c->foe[k] && !s->buggies[k].boat;
    while (live < (c->most ? c->most : bigo_car_max() + bigo_lot_car_max())) {
        BigoCarSpot best = { 0 }; float bd = 1e18f; int slot = -1;
        for (int k = 0; k < MAX_BUGGIES && slot < 0; k++) if (!s->buggies[k].active) slot = k;
        if (slot < 0) return;
        for (int n = 0; n < 9; n++) {
            BigoCarSpot q[16]; int m = bigo_city_car_spots(city, hx - 1 + n % 3, hz - 1 + n / 3, q, 16);
            for (int i = 0; i < m; i++) {
                float dx = q[i].x - h->x, dz = q[i].z - h->z, d2 = dx * dx + dz * dz;
                if (d2 > bd || d2 > 230.0f * 230.0f || (c->opened && d2 < 90.0f * 90.0f) || street_has_car(c, s, q[i].key, now_ms)) continue;
                int near_ = 0;      /* somebody has left one there */
                for (int k = 0; k < MAX_BUGGIES && !near_; k++) near_ = s->buggies[k].active && fabsf(s->buggies[k].x - q[i].x) < 9.0f && fabsf(s->buggies[k].z - q[i].z) < 9.0f;
                if (!near_) { best = q[i]; bd = d2; }
            }
        }
        if (bd > 1e17f) return;
        park(c, s, slot, best.key, best.kind, 2 + street_car_paint(best.kind, (int)(best.h % 97u)), best.x, best.y, best.z, best.yaw);
        live++;
    }
}

static void park_streets(BigoCars *c, ServerState *s, const BigoCity *city, unsigned seed, unsigned now_ms) {
    const PlayerState *h = &s->players[0];
    int live = 0, all = c->most ? c->most / 2 : bigo_car_max();
    for (int k = 0; k < MAX_BUGGIES; k++) live += c->mine[k] && s->buggies[k].active && c->home[k] && !c->foe[k] && !s->buggies[k].boat;
    float P = (float)city->pitch;
    int hi = (int)floorf(h->x / P + 0.5f), hj = (int)floorf(h->z / P + 0.5f);
    for (int di = -2; di <= 1 && live < all; di++)
        for (int dj = -2; dj <= 1 && live < all; dj++)
            for (int axis = 0; axis < 2 && live < all; axis++) {
                int i = hi + di, j = hj + dj, first = i == 0 && j == 0 && axis == 1;
                unsigned key = street_key(i, j, axis), hh = h32(seed ^ key * 2654435761u);
                if (!first && (int)(hh % 100u) >= bigo_car_block_pct()) continue;
                /* on the flat landing past the crossing, at the kerb, nose down the street; one always waits by the start */
                float half = bigo_street_half(city, axis, axis ? i : j), across = bigo_street_half(city, !axis, axis ? j : i); if (half < 9.0f) continue;      /* (nobody leaves a car in an alley) */
                float a = across + (first ? 8.0f : 22.5f), side = (hh & 0x100u) ? half - 4.0f : 4.0f - half;
                float x = (float)i * P + (axis ? side : a), z = (float)j * P + (axis ? a : side), y;
                bigo_street_bend_to(city, &x, &z);
                if (axis && city->canal && bigo_highway(city, i)) continue;
                if (bigo_campus_mall(city, axis, i, j)) continue;
                if (axis && bigo_highway(city, i)) { x = (float)i * P + (hh & 0x100u ? 8.6f : -8.6f); z = (float)j * P + P * 0.5f; }      /* left on the highway's hard shoulder */
                float dx = x - h->x, dz = z - h->z, d2 = dx * dx + dz * dz;
                if (d2 > 260.0f * 260.0f || (c->opened && d2 < 90.0f * 90.0f)) continue;   /* none pops up beside you */
                if (street_has_car(c, s, key, now_ms) || !bigo_city_street_y(city, x, z, &y)) continue;
                int slot = -1;
                for (int k = 0; k < MAX_BUGGIES && slot < 0; k++) if (!s->buggies[k].active) slot = k;
                if (slot < 0) return;
                /* the same car in the same street, in the same paint; what is bigger than a van stands only where a lane is left beside it */
                int kind = street_car_pick_in(bigo_city_district_of(city, bigo_city_block_of(city, x + 1.0f), bigo_city_block_of(city, z + 1.0f)), (int)((hh >> 9) % 100u)), big = size_of(kind, 1) > 2.2f;
                if (big && (half < 13.0f || first)) { kind = 1 + (int)(hh >> 5 & 3u); big = 0; }
                if (big) { float more = size_of(kind, 3) > 0.0f ? 12.0f : size_of(kind, 0) - 6.0f, in = hh & 0x100u ? -0.8f : 0.8f; if (axis) { z += more; x += in; } else { x += more; z += in; } if (!bigo_city_street_y(city, x, z, &y)) continue; }
                park(c, s, slot, key, kind, 2 + street_car_paint(kind, (int)((hh >> 17) % 97u)), x, y, z, axis ? 180.0f : 270.0f);
                live++;
            }
    park_lots(c, s, city, now_ms);
    c->opened = 1;
}

void bigo_cars_show(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, float ahead, float turn, int only) {
    float rad = -yaw * 0.0174533f, fx = sinf(rad), fz = -cosf(rad), rx = cosf(rad), rz = sinf(rad), y = s->players[0].y;
    for (int k = 0; k < MAX_BUGGIES; k++) if (r->cars.mine[k]) { s->buggies[k].active = 0; r->cars.mine[k] = 0; }
    for (int kind = 0; kind < street_car_kinds() && kind < MAX_BUGGIES; kind++) {
        float at = only >= 0 ? 0.0f : ((float)kind - 0.5f * (float)(street_car_kinds() - 1)) * 7.0f, px = x + fx * ahead + rx * at, pz = z + fz * ahead + rz * at;
        if (only >= 0 && kind != only) continue;
        if (city && city->built) bigo_city_street_y(city, px, pz, &y);
        park(&r->cars, s, kind, 0xC0u + (unsigned)kind, kind, kind == street_car_men() ? 1 : 2 + street_car_paint(kind, kind), px, y, pz, yaw + turn);
    }
}

/* STORY: people jump out of your way. (What you do to those who do not make it is still your doing) */
int story_aside_u(void); int story_aside_kmh(void); int story_aside_cu(void);
static void aside(BigoRun *r, ServerState *s, int k) {
    const BuggyState *b = &s->buggies[k]; float v = sqrtf(b->vx * b->vx + b->vz * b->vz);
    if ((!r->story.on && !r->cozy.on) || b->occupant_player_id != 0 || bigo_cars_kmh(b) < story_aside_kmh()) return;
    float fx = b->vx / v, fz = b->vz / v, out = (float)story_aside_cu() * 0.01f;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &s->players[i]; float dx = p->x - b->x, dz = p->z - b->z, on = dx * fx + dz * fz, side = dz * fx - dx * fz;
        if (on < 0.0f || on > (float)story_aside_u() || fabsf(side) > (b->street > 5 ? size_of(b->street, 1) : CAR_HALF_WID) + BODY_R + 1.5f || fabsf(p->y - b->y) > 6.0f || p->in_vehicle || bigo_run_target_kind(s, i) != 3) continue;
        float to = side < 0.0f ? -1.0f : 1.0f;
        p->vx = -fz * to * out; p->vz = fx * to * out; if (p->on_ground) p->vy = 0.16f;
    }
}

/* running them down: whatever the bodywork is on top of, faster than a walk. Yours, or one of The Men's (who will run you
   down too, and whose kills are nobody's) */
static void run_down(BigoRun *r, ServerState *s, int k, unsigned now_ms) {
    BigoCars *c = &r->cars;
    BuggyState *b = &s->buggies[k];
    int foe = b->occupant_player_id != 0;
    if (r->cozy.on) return;      /* SNUGPIT: nobody is run down */
    for (int i = foe ? 0 : 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &s->players[i];
        int kind = i == 0 ? (p->state != STATE_DEAD && p->health > 0 ? 3 : 0) : bigo_run_target_kind(s, i);
        if (!kind || kind == 6 || p->in_vehicle || now_ms < c->ram_until_ms[i] || bigo_fleet_deck_of(r, i) == k) continue;   /* (BIG RIG's feet: bigo_rig.c) */
        float grow = kind == 2 ? 3.0f : BODY_R; int on = 0; CarBox q;
        for (int part = 0; part < 2 && !on; part++) if (car_box(b, part, &q)) {
            float dx = p->x - q.x, dz = p->z - q.z; on = fabsf(dx * q.fx + dz * q.fz) <= q.hl + grow && fabsf(dx * q.rx + dz * q.rz) <= q.hw + grow && fabsf(p->y - q.road) <= 5.0f;
        }
        if (!on) continue;
        int kmh = bigo_cars_kmh(b);
        if (kmh < bigo_ram_min_kmh()) break;
        if (foe && bigo_raptor_over(r, i, now_ms)) continue;
        float bvx = b->vx, bvz = b->vz, v = sqrtf(bvx * bvx + bvz * bvz);
        c->ram_until_ms[i] = now_ms + (unsigned)bigo_ram_gap_ms() * (i == 0 ? 3u : 1u);
        if (i == 0) {
            hurt_hero(r, s, soft(r, kmh * bigo_men_car_ram_pct() / 100, 3), bvx, bvz, now_ms);
            c->hero_hit_ms = now_ms;
        } else if (foe) {
            p->health -= bigo_ram_damage(kmh) * (b->boat ? fleet_ram_pct(b->boat) : street_car_ram_pct(b->street)) / 100;
            if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; c->not_yours[i] = 1; }
        } else {
            c->rammed++;
            bigo_run_hit(r, s, i, bigo_ram_damage(kmh) * (b->boat ? fleet_ram_pct(b->boat) : street_car_ram_pct(b->street)) / 100, now_ms);
        }
        if (kind != 2) {   /* thrown up the way the car was going */
            p->vx = bvx * 0.9f; p->vz = bvz * 0.9f; p->vy = 0.35f + 0.1f * v;
            if (v > 0.001f) { p->death_dir_x = bvx / v; p->death_dir_z = bvz / v; }
        }
        int heavy = street_car_pm(b->street, 0); float keep = 1.0f - (float)bigo_ram_slow_pct(kind) / 100.0f * (heavy > 2100 ? 2100.0f / (float)heavy : 1.0f);      /* (a bus hardly feels one) */
        b->vx *= keep; b->vz *= keep;
        if (!foe && kind == 1 && r->have[BIGO_CARD_GETAWAY]) {   /* GETAWAY: the road mends her */
            b->health += bigo_getaway_hull();
            if (b->health > bigo_cars_hull(b)) b->health = bigo_cars_hull(b);
            r->card_used[BIGO_CARD_GETAWAY]++;
        } else if (!bigo_boat_decked(b->boat)) lose(b, heavy > 2100 ? (bigo_ram_hull(kind) + 1) / 2 : bigo_ram_hull(kind));
    }
}

/* CAR BOMB: a car you leave goes on the way it was going until it meets something, and goes up there */
static void bombs(BigoRun *r, ServerState *s, unsigned now_ms) {
    int d = bigo_cars_driven(s), k = r->bomb_car;
    if (r->have[BIGO_CARD_CAR_BOMB] && k >= 0 && d != k && r->cars.mine[k] && s->buggies[k].active && s->buggies[k].health > 0 &&
        s->buggies[k].occupant_player_id < 0) {
        r->bomb_ms[k] = now_ms ? now_ms : 1u;
        r->bomb_vx[k] = r->cars.pvx[k]; r->bomb_vz[k] = r->cars.pvz[k];
        r->card_used[BIGO_CARD_CAR_BOMB]++;
        bigo_run_toast(r, now_ms, "GET CLEAR");
    }
    r->bomb_car = d;
    for (k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k];
        if (!r->bomb_ms[k]) continue;
        if (!r->cars.mine[k] || !b->active || b->health <= 0 || b->occupant_player_id >= 0) { r->bomb_ms[k] = 0; continue; }
        float v = sqrtf(r->bomb_vx[k] * r->bomb_vx[k] + r->bomb_vz[k] * r->bomb_vz[k]);
        int met = now_ms - r->bomb_ms[k] >= (unsigned)bigo_bomb_ms();
        if (now_ms - r->bomb_ms[k] > 100u && v > 0.15f && sqrtf(b->vx * b->vx + b->vz * b->vz) < v * 0.6f) met = 1;   /* a wall */
        for (int i = 1; i < MAX_CLIENTS && !met && v > 0.15f; i++) {
            const PlayerState *p = &s->players[i];
            float dx = p->x - b->x, dz = p->z - b->z;
            met = bigo_run_target_kind(s, i) && dx * dx + dz * dz < 36.0f && fabsf(p->y - b->y) < 8.0f;
        }
        for (int j = 0; j < MAX_BUGGIES && !met; j++) {
            float dx = s->buggies[j].x - b->x, dz = s->buggies[j].z - b->z;
            met = j != k && r->cars.mine[j] && s->buggies[j].active && dx * dx + dz * dz < 81.0f;
        }
        if (met) { b->health = 0; r->cars.yours[k] = 1; r->bomb_ms[k] = 0; continue; }
        b->vx = r->bomb_vx[k]; b->vz = r->bomb_vz[k];
    }
}

void bigo_cars_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoCars *c = &r->cars;
    PlayerState *h = &s->players[0];

    crashes(r, s);
    bombs(r, s, now_ms);
    /* wrecks, and cars left far behind */
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k];
        if (!c->mine[k]) continue;
        if (!b->active) { c->mine[k] = 0; continue; }
        if (b->health <= 0) {
            if (!c->wreck_ms[k]) {
                c->wreck_ms[k] = now_ms ? now_ms : 1u;
                c->wrecked++; c->wrecked_yours += c->yours[k] != 0;
                int q = c->spent_head++ % BIGO_CARS_SPENT;
                c->spent[q] = c->home[k]; c->spent_until_ms[q] = now_ms + 90000u;
                blow_up(r, s, k, now_ms);
            }
            if (!bigo_boat_decked(b->boat)) { b->vx *= 0.9f; b->vz *= 0.9f; }
            if (now_ms - c->wreck_ms[k] >= (unsigned)(!bigo_boat_decked(b->boat) ? bigo_car_wreck_ms() : bigo_fleet_kind(b->boat)->big ? fleet_slick_ms() + 90000 : fleet_sink_ms(b->boat) + 2000)) { b->active = 0; c->mine[k] = 0; }
            continue;
        }
        float dx = b->x - h->x, dz = b->z - h->z;
        if (b->occupant_player_id < 0 && !(bigo_boat_decked(b->boat) && (bigo_ship_key(c->home[k]) || r->sea.fleet.mine[k])) && dx * dx + dz * dz > 330.0f * 330.0f) { b->active = 0; c->mine[k] = 0; }
    }
    if (city && city->built && now_ms >= c->next_park_ms) {
        c->next_park_ms = now_ms + 1000u;
        park_streets(c, s, city, r->seed, now_ms);
    }
    foes(r, s, city, now_ms);

    for (int k = 0; k < MAX_BUGGIES; k++)
        if (c->mine[k] && s->buggies[k].active && s->buggies[k].health > 0 && s->buggies[k].occupant_player_id >= 0) { aside(r, s, k); run_down(r, s, k, now_ms); }
    for (int k = 0; k < MAX_BUGGIES; k++) {   /* what the cars are doing now, for the next tick's crashes */
        c->seen_v[k] = (unsigned char)(c->mine[k] && s->buggies[k].active);
        c->pvx[k] = s->buggies[k].vx; c->pvz[k] = s->buggies[k].vz;
    }
}
