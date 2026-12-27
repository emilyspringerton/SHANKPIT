/* bigo_traffic.c -- see bigo_traffic.h. PARENA stdlib/shankpit/story_rules.prn -> story_rules.c */
#include "../world/bigo_campus.h"
#include "bigo_run.h"
#include "../world/bigo_ground.h"
#include "witness_ai.h"
#include "day_night_clock.h"

#include <math.h>
#include <string.h>

int traffic_cars(int); int traffic_kmh(void); int traffic_turn_kmh(void); int traffic_scared_kmh(void); int traffic_lane_cu(void); int traffic_take_kmh(void);
int traffic_patience_ms(void); int traffic_scared_ms(void); int traffic_turn(int);
int street_car_pick_in(int, int); int street_car_paint(int, int);

#define CAR_KMH (0.5f / 0.016f * 3.6f)
_Static_assert(sizeof ((BigoTraffic *)0)->d / sizeof(BigoDriver) == MAX_BUGGIES, "a driver to a car");

static unsigned roll(BigoTraffic *q) { q->rng = q->rng * 1664525u + 1013904223u; return q->rng >> 8; }
/* a point of their lane: so far along the street from the crossing behind them, that far right of its middle */
static void lane(const BigoCity *c, const BigoDriver *d, float along, float right, float *x, float *z) {
    float P = (float)c->pitch;
    *x = (float)d->i * P + (float)d->hx * along - (float)d->hz * right; *z = (float)d->j * P + (float)d->hz * along + (float)d->hx * right;
    bigo_street_bend_to(c, x, z);
}
/* and the other way round: where that place is along their street, and how far right of its middle */
static void street_at(const BigoCity *c, const BigoDriver *d, float x, float z, float *along, float *right) {
    float P = (float)c->pitch, X, Z;
    *along = (x - (float)d->i * P) * (float)d->hx + (z - (float)d->j * P) * (float)d->hz;
    lane(c, d, *along, 0.0f, &X, &Z);
    *right = (x - X) * -(float)d->hz + (z - Z) * (float)d->hx;
}
/* does anybody drive down that street from crossing (i, j)? Not down an alley */
static int drives(const BigoCity *c, int i, int j, int hx, int hz) { if (bigo_campus_mall(c, hx ? 0 : 1, hx < 0 ? i - 1 : i, hz < 0 ? j - 1 : j)) return 0; return bigo_street_tier(c, hx ? 0 : 1, hx ? j : i) > 0; }
/* how far right of the middle they keep: it goes with how wide the street is */
static float keeps(const BigoCity *c, const BigoDriver *d) { float half = bigo_street_half(c, d->hx ? 0 : 1, d->hx ? d->j : d->i), r = (float)traffic_lane_cu() * 0.01f * half / 14.0f; return r > 9.0f ? 9.0f : r; }
static int free_slot(const ServerState *s) { for (int i = MAX_CLIENTS - 1; i > 0; i--) if (!s->players[i].active) return i; return 0; }

static void gone(BigoDriver *d, ServerState *s, int k) {      /* the driver, not the car */
    if (d->man > 0) { PlayerState *p = &s->players[d->man]; p->active = 0; p->in_vehicle = 0; p->vehicle_type = VEH_NONE; p->in_drive_fwd = p->in_drive_steer = 0; if (s->buggies[k].occupant_player_id == d->man) s->buggies[k].occupant_player_id = -1; }
    memset(d, 0, sizeof *d);
}
/* out of the car, and on their feet beside it, on the side away from (x, z) */
static void step_out(BigoRun *r, ServerState *s, int k, float x, float z, unsigned now_ms) {
    const BuggyState *b = &s->buggies[k]; float rad = -b->yaw * 0.0174533f, rx = cosf(rad), rz = sinf(rad), side = (x - b->x) * rx + (z - b->z) * rz > 0 ? -5.0f : 5.0f;
    gone(&r->story.traffic.d[k], s, k);
    witness_ai_spawn_citizen(s, 0, 60, 20, b->x + rx * side, b->y - 1.8f, b->z + rz * side, now_ms);      /* (or, when the street is full, nobody) */
}

static int come(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now_ms) {
    BigoTraffic *q = &r->story.traffic; const PlayerState *h = &s->players[0];
    float P = (float)c->pitch, lx = -sinf(h->yaw * 0.0174533f), lz = -cosf(h->yaw * 0.0174533f);
    int slot = -1; for (int k = 0; k < MAX_BUGGIES && slot < 0; k++) if (!s->buggies[k].active) slot = k;
    int man = free_slot(s); if (slot < 0 || !man) return 0;
    int ci = (int)floorf(h->x / P + 0.5f), cj = (int)floorf(h->z / P + 0.5f);
    for (int tries = 0; tries < 16; tries++) {
        BigoDriver d; memset(&d, 0, sizeof d);
        unsigned a = roll(q); static const int way[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
        d.i = ci - 2 + (int)(a % 5u); d.j = cj - 2 + (int)(a / 5u % 5u); d.hx = way[a / 25u % 4u][0]; d.hz = way[a / 25u % 4u][1];
        if (d.hz && bigo_highway(c, d.i)) continue;
        if (!drives(c, d.i, d.j, d.hx, d.hz)) continue;
        float h0 = bigo_street_half(c, d.hx ? 1 : 0, d.hx ? d.i : d.j), h1 = bigo_street_half(c, d.hx ? 1 : 0, d.hx ? d.i + d.hx : d.j + d.hz), along = h0 + 12.0f + (float)(a / 100u % 100u) * 0.01f * (P - h0 - h1 - 24.0f), x, z, y;
        lane(c, &d, along, keeps(c, &d), &x, &z);
        float dx = x - h->x, dz = z - h->z, dd = sqrtf(dx * dx + dz * dz);
        if (dd < 125.0f || dd > 235.0f || (dd < 190.0f && (dx * lx + dz * lz) / dd > 0.45f) || !bigo_city_street_y(c, x, z, &y)) continue;
        int taken = 0; for (int k = 0; k < MAX_BUGGIES; k++) taken |= s->buggies[k].active && fabsf(s->buggies[k].x - x) < 20.0f && fabsf(s->buggies[k].z - z) < 20.0f;
        if (taken) continue;
        int kind = street_car_pick_in(bigo_city_district_of(c, bigo_city_block_of(c, x), bigo_city_block_of(c, z)), (int)(roll(q) % 100u)); if (q->only) kind = q->only - 1;
        int k = bigo_cars_put(r, s, 0u, kind, 2 + street_car_paint(kind, (int)(roll(q) % 97u)), x, y, z, atan2f(-(float)d.hx, -(float)d.hz) * 57.29578f);
        if (k < 0) return 0;
        BuggyState *b = &s->buggies[k]; PlayerState *p = &s->players[man]; float v = (float)traffic_kmh() * 0.8f / CAR_KMH;
        p->active = 1; p->id = man; p->is_bot = 1; p->scene_id = s->scene_id; p->state = STATE_ALIVE; p->health = 100; p->shield = 0; p->x = x; p->y = y; p->z = z; p->vx = p->vy = p->vz = 0;
        p->in_vehicle = 1; p->vehicle_type = VEH_BUGGY; p->in_fwd = p->in_strafe = 0; p->in_shoot = p->in_jump = 0; p->in_drive_fwd = p->in_drive_steer = 0; p->in_gear_up = p->in_gear_down = 0; p->in_clutch = 0;
        b->occupant_player_id = man; b->vx = (float)d.hx * v; b->vz = (float)d.hz * v;
        d.man = man; d.hull = b->health; q->d[k] = d; q->came++;
        return 1;
    }
    return 0;
}

/* somebody or something in front of them, near enough to brake for. 2: it is you, on foot */
static int in_the_way(const BigoCity *c, const BigoDriver *d, const ServerState *s, int k, float fx, float fz, float rx, float rz, float reach, int round_) {
    const BuggyState *b = &s->buggies[k]; const PlayerState *h = &s->players[0]; float mine, side, a, q;      /* along the street as it bends, and right in front of the bonnet */
    street_at(c, d, b->x, b->z, &mine, &side);
    #define AHEAD(X, Z, WIDE, MORE) (dx = (X) - b->x, dz = (Z) - b->z, dx * dx + dz * dz < 60.0f * 60.0f && (f = dx * fx + dz * fz, w = dx * rx + dz * rz, street_at(c, d, (X), (Z), &a, &q), \
        (f > 1.0f && f < (round_ ? 7.4f : reach < 14.0f ? reach : 14.0f) + (MORE) && fabsf(w) < (WIDE) - (round_ ? 0.4f : 0.0f)) || (!round_ && a > mine + 2.0f && a < mine + reach + (MORE) && fabsf(q - side) < (WIDE) && f > 0.0f)))
    float dx, dz, f, w; const float nose = b->street > 5 ? bigo_cars_half_len(b->street) - 4.3f : 0.0f, wide = nose > 2.0f ? 0.6f : 0.0f; reach += nose;
    if (!h->in_vehicle && h->state != STATE_DEAD && fabsf(h->y - b->y) < 6.0f && AHEAD(h->x, h->z, 3.0f + wide, nose)) return 2;
    for (int i = 0; i < MAX_BUGGIES; i++) if (i != k && s->buggies[i].active && fabsf(s->buggies[i].y - b->y) < 5.0f && AHEAD(s->buggies[i].x, s->buggies[i].z, 3.7f + wide, 4.0f + nose + bigo_cars_tail(s->buggies[i].street) - 4.3f)) return 1;
    for (int i = 1; i < MAX_CLIENTS; i++) if (s->players[i].active && !s->players[i].in_vehicle && bigo_run_target_kind(s, i) == 3 && fabsf(s->players[i].y - b->y) < 6.0f && AHEAD(s->players[i].x, s->players[i].z, 2.8f + wide, nose)) return 1;
    #undef AHEAD
    return 0;
}

/* is somebody beside them or just ahead in the lane they mean to go back to? */
static int lane_taken(const BigoCity *c, const BigoDriver *d, const ServerState *s, int k, float right) {
    float mine, side, a, q; street_at(c, d, s->buggies[k].x, s->buggies[k].z, &mine, &side);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i]; if (!p->active || p->in_vehicle || p->state == STATE_DEAD || (i && bigo_run_target_kind(s, i) != 3)) continue;
        street_at(c, d, p->x, p->z, &a, &q); if (a > mine - 6.0f && a < mine + 20.0f && fabsf(q - right) < 4.0f && fabsf(p->y - s->buggies[k].y) < 6.0f) return 1;
    }
    for (int i = 0; i < MAX_BUGGIES; i++) if (i != k && s->buggies[i].active && fabsf(s->buggies[i].y - s->buggies[k].y) < 6.0f) { street_at(c, d, s->buggies[i].x, s->buggies[i].z, &a, &q); if (a > mine - 9.0f && a < mine + 22.0f && fabsf(q - right) < 4.0f) return 1; }
    return 0;
}

static void drive(BigoRun *r, ServerState *s, const BigoCity *c, int k, int ms, unsigned now_ms) {
    BigoTraffic *q = &r->story.traffic; BigoDriver *d = &q->d[k]; BuggyState *b = &s->buggies[k]; PlayerState *p = &s->players[d->man];
    float P = (float)c->pitch, half = bigo_street_half(c, d->hx ? 1 : 0, d->hx ? d->i + d->hx : d->j + d->hz), rad = -b->yaw * 0.0174533f, fx = sinf(rad), fz = -cosf(rad), rx = cosf(rad), rz = sinf(rad), v = (float)bigo_cars_kmh(b);
    int scared = now_ms < d->scared_ms;
    float along = (b->x - (float)d->i * P) * (float)d->hx + (b->z - (float)d->j * P) * (float)d->hz;
    int ni = d->i + d->hx, nj = d->j + d->hz;
    if (!d->turn && along > P * 0.4f) {      /* which way at the next one. Nobody turns off a bridge, or onto the highway */
        int want = traffic_turn((int)(roll(q) % 100u)), onto = d->hx && bigo_highway(c, ni), side = (bigo_highway(c, ni) && !d->hz) || bigo_street_tier(c, d->hx ? 1 : 0, d->hx ? ni : nj) == 0;
        d->turn = onto || side ? 1 : want + 1;
        if (bigo_campus(c)) {      /* the university's walks are nobody's road: whichever way there is (1 on, 2 right, 3 left) */
            int go[4]; for (int t = 1; t <= 3; t++) { int hx = t == 1 ? d->hx : t == 2 ? -d->hz : d->hz, hz = t == 1 ? d->hz : t == 2 ? d->hx : -d->hx; go[t] = drives(c, ni, nj, hx, hz) && !(hz && t > 1 && bigo_highway(c, ni)); }
            if (!go[d->turn]) d->turn = go[1] ? 1 : go[2] ? 2 : go[3] ? 3 : 1;
        }
    }
    float leave = d->turn == 2 ? P - half + 3.0f : d->turn == 3 ? P - 4.0f : P;
    if (d->turn && along >= leave) {
        int hx = d->hx, hz = d->hz;
        if (d->turn == 2) { d->hx = -hz; d->hz = hx; } else if (d->turn == 3) { d->hx = hz; d->hz = -hx; }
        d->i = ni; d->j = nj; d->turn = 0; d->tries = 0;
        along = (b->x - (float)d->i * P) * (float)d->hx + (b->z - (float)d->j * P) * (float)d->hz;
    }
    /* the road in front: a point of the lane a second or so away */
    float gx, gz, right = keeps(c, d), want = (float)(scared ? traffic_scared_kmh() : traffic_kmh());
    if (d->round_ms > 0 && (d->round_ms -= ms) < 500 && lane_taken(c, d, s, k, right)) d->round_ms = 500;      /* not back in before they are past */
    if (d->round_ms > 0) { right = -2.5f; if (want > 17.0f) want = 17.0f; }
    lane(c, d, along + (d->round_ms > 0 ? 6.5f : 8.0f) + v * 0.17f, right, &gx, &gz);
    float dx = gx - b->x, dz = gz - b->z, dl = sqrtf(dx * dx + dz * dz); if (dl < 0.1f) dl = 0.1f;
    float err = atan2f((dx * rx + dz * rz) / dl, (dx * fx + dz * fz) / dl), steer = err * 2.0f, corner = P - half - along;
    if (d->turn > 1 && corner < 60.0f) { float most = (float)traffic_turn_kmh() + (corner > 0 ? corner * 0.6f : 0.0f); if (want > most) want = most; }
    if (fabsf(err) > 0.45f && want > (float)traffic_turn_kmh() + 4.0f) want = (float)traffic_turn_kmh() + 4.0f;
    int who = scared || d->back_ms > 0 ? 0 : in_the_way(c, d, s, k, fx, fz, rx, rz, 11.5f + v * 0.30f + (d->wait_ms > 0 ? 3.0f : 0.0f), d->round_ms > 0);      /* (going round somebody: only what is right in front of the bonnet) */
    if (who) {
        d->wait_ms += ms; want = 0.0f;
        if (d->wait_ms > 1100 && now_ms - d->honk_ms > 2600u) d->honk_ms = now_ms;
        if (d->wait_ms > traffic_patience_ms()) { d->wait_ms = 0; d->round_ms = 5600; d->back_ms = 1300; }      /* back a little, and round */
    } else if (d->wait_ms > 0) d->wait_ms -= ms;
    float pedal = v < want - 2.0f ? (scared ? 1.0f : 0.75f) : v > want + 5.0f ? -0.8f : 0.0f;
    if (want <= 0.0f) pedal = v > 3.0f ? -1.0f : 0.0f;
    if (d->back_ms > 0) { d->back_ms -= ms; pedal = v > 16.0f ? 0.0f : -1.0f; steer = d->round_ms > 0 ? 0.0f : -steer; }
    else if (want > 6.0f && v < 4.0f) { d->stuck_ms += ms; if (d->stuck_ms > 1800) { d->stuck_ms = 0; d->back_ms = 1300; d->tries++; } }
    else if (v > 9.0f) d->stuck_ms = 0;
    p->in_jump = want <= 0.0f && d->back_ms <= 0 && v < 4.0f;      /* the handbrake */
    p->in_drive_fwd = pedal; p->in_drive_steer = steer > 1.0f ? 1.0f : steer < -1.0f ? -1.0f : steer;
}

void bigo_traffic_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now_ms) {
    BigoTraffic *q = &r->story.traffic; const PlayerState *h = &s->players[0];
    if (!c || !c->built) return;
    if (!q->rng) q->rng = 0x7A11u ^ now_ms;
    int ms = q->last_ms ? (int)(now_ms - q->last_ms) : 0, n = 0; if (ms < 0 || ms > 100) ms = 16; q->last_ms = now_ms;
    int bang = r->cars.wrecked != q->wrecked_was, w = h->current_weapon, shot = h->is_shooting > 0 && !h->in_vehicle && (w == WPN_MAGNUM || w == WPN_AR || w == WPN_SHOTGUN || w == WPN_SNIPER || w == WPN_MISSILE);
    q->wrecked_was = r->cars.wrecked;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BigoDriver *d = &q->d[k]; BuggyState *b = &s->buggies[k];
        if (!d->man) continue;
        if (!b->active || !r->cars.mine[k] || b->health <= 0 || b->occupant_player_id != d->man || !s->players[d->man].active) { gone(d, s, k); continue; }      /* it went up, or it is yours now */
        float dx = b->x - h->x, dz = b->z - h->z, d2 = dx * dx + dz * dz;
        if (d2 > 290.0f * 290.0f || (d->tries > 3 && d2 > 90.0f * 90.0f)) { gone(d, s, k); b->active = 0; r->cars.mine[k] = 0; continue; }
        if (b->health <= 75) { step_out(r, s, k, b->x, b->z, now_ms); continue; }      /* it is on fire */
        if (b->health < d->hull || (bang && d2 < 130.0f * 130.0f) || (shot && d2 < 55.0f * 55.0f)) d->scared_ms = now_ms + (unsigned)traffic_scared_ms();
        d->hull = b->health; n++;
        drive(r, s, c, k, ms, now_ms);
    }
    if (now_ms >= q->next_ms) { q->next_ms = now_ms + (n < traffic_cars((int)day_night_clock_phase(&s->story_clock)) && come(r, s, c, now_ms) ? 900u : 400u); }
}

/* F: the nearest car you could have, whoever is in it; they get out. Its slot, -1 none */
int bigo_traffic_take(BigoRun *r, ServerState *s, float reach, unsigned now_ms) {
    const PlayerState *h = &s->players[0]; int best = -1; float bd = reach * reach;
    if (!r->story.on || h->in_vehicle) return -1;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        const BuggyState *b = &s->buggies[k]; float at[3]; bigo_fleet_door(b, at); float dx = at[0] - h->x, dy = at[1] - h->y, dz = at[2] - h->z, d2 = dx * dx + dy * dy + dz * dz;      /* (a ship: its wheel) */
        if (!b->active || !r->cars.mine[k] || b->health <= 0 || d2 > bd) continue;
        if (b->occupant_player_id >= 0 && (!r->story.traffic.d[k].man || bigo_cars_kmh(b) > traffic_take_kmh())) continue;
        best = k; bd = d2;
    }
    if (best >= 0 && s->buggies[best].occupant_player_id >= 0) {
        step_out(r, s, best, h->x, h->z, now_ms);
        r->story.traffic.taken++; bigo_story_crime(r, s, BIGO_CRIME_TAKE, now_ms);
        s->buggies[best].vx *= 0.3f; s->buggies[best].vz *= 0.3f;
    }
    return best;
}
void bigo_traffic_clear(BigoRun *r, ServerState *s) { for (int k = 0; k < MAX_BUGGIES; k++) if (r->story.traffic.d[k].man) { gone(&r->story.traffic.d[k], s, k); s->buggies[k].active = 0; r->cars.mine[k] = 0; } }
