/* bigo_taxi.c -- see bigo_taxi.h. */
#include "bigo_run.h"
#include "../world/bigo_ground.h"
#include "witness_ai.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int taxi_waiting_max(void); int taxi_near_m(void); int taxi_far_m(void); int taxi_gone_m(void); int taxi_every_ms(void); int taxi_rest_ms(void);
int taxi_tier_pick(int); int taxi_blocks_min(int); int taxi_blocks_max(int); int taxi_ring_cu(void); int taxi_drop_cu(void);
int taxi_stop_kmh(void); int taxi_drop_kmh(void); int taxi_board_ms(void); int taxi_bye_ms(void); int taxi_time_ms(int, int);
int folk_fare_fear_u(void); int folk_fare_prey_pct(void); int folk_prey_ms(void);
int taxi_mood(int); int taxi_xp(int); int taxi_flow(int); int taxi_score(int); int taxi_tip_pct(int); int taxi_cab_pct(int); int taxi_streak_pct(int);

#define UNITS 2.0f                       /* to a metre */
#define KERB 3.0f                        /* from the edge of the street to where they stand */
#define HOP 3.2f                         /* how far they jump back */

static unsigned roll(BigoTaxi *t) { unsigned r = t->rng; r ^= r << 13; r ^= r >> 17; r ^= r << 5; return t->rng = r ? r : 1u; }
static float near2(float ax, float az, float bx, float bz) { return (ax - bx) * (ax - bx) + (az - bz) * (az - bz); }

/* ---- the way there ------------------------------------------------------------------------------------------------------ */
/* the crossings a point's street runs between: 1 when it stands on one, 2 when between two, on the street (rail) that way */
static int ends(const BigoCity *c, float x, float z, int ei[2], int ej[2], float *rx, float *rz) {
    float P = (float)c->pitch;
    int i = (int)floorf(x / P + 0.5f), j = (int)floorf(z / P + 0.5f);
    float dx = fabsf(x - (float)i * P), dz = fabsf(z - (float)j * P);
    if (dx <= bigo_street_half(c, 1, i) && dz <= bigo_street_half(c, 0, j)) { ei[0] = i; ej[0] = j; *rx = x; *rz = z; return 1; }
    if (dx <= dz) {                      /* on (or by) the street along z in column i */
        ei[0] = ei[1] = i; ej[0] = (int)floorf(z / P); ej[1] = ej[0] + 1; *rx = (float)i * P; *rz = z;
        if (!c->canal) {                                             /* down on the highway: to where it comes up. (A canal comes up nowhere) */
            while (bigo_highway_bridge(c, i, ej[0])) ej[0]--;
            while (bigo_highway_bridge(c, i, ej[1])) ej[1]++;
        }
    } else { ej[0] = ej[1] = j; ei[0] = (int)floorf(x / P); ei[1] = ei[0] + 1; *rx = x; *rz = (float)j * P; }
    return 2;
}

int bigo_taxi_way(const BigoCity *c, float x, float z, float yaw, float tx, float tz, float *px, float *pz, int max, int *metres) {
    int ai[2], aj[2], bi[2], bj[2], n = 0;
    float ax, az, bx, bz, P = (float)c->pitch;
    int na = ends(c, x, z, ai, aj, &ax, &az), nb = ends(c, tx, tz, bi, bj, &bx, &bz);
    #define PUT(X, Z) do { if (n < max - 1) { px[n] = (X); pz[n++] = (Z); } } while (0)
    if (near2(x, z, ax, az) > 235.2f) PUT(ax, az);          /* off the road: back onto it first */
    /* a point is on column i's street, on row j's, or (at a crossing) on both: on the same one there is nothing to turn at */
    int a_z = na == 1 || ai[0] == ai[1], b_z = nb == 1 || bi[0] == bi[1], a_x = na == 1 || aj[0] == aj[1], b_x = nb == 1 || bj[0] == bj[1];
    if (!((a_z && b_z && ai[0] == bi[0]) || (a_x && b_x && aj[0] == bj[0]))) {
        float best = 1e9f, fx = sinf(-yaw * 0.0174533f), fz = -cosf(yaw * 0.0174533f);
        int ba = 0, bb = 0;
        for (int a = 0; a < na; a++) for (int b = 0; b < nb; b++) {
            float qx = (float)ai[a] * P, qz = (float)aj[a] * P, wx = (float)bi[b] * P, wz = (float)bj[b] * P;
            if (aj[a] != bj[b] && bigo_highway(c, ai[a]) && bigo_highway(c, bi[b])) continue;      /* (not by the highway: you go over it) */
            float d = fabsf(ax - qx) + fabsf(az - qz) + fabsf(qx - wx) + fabsf(qz - wz) + fabsf(wx - bx) + fabsf(wz - bz);
            if (na == 2 && yaw <= 360.0f && (qx - ax) * fx + (qz - az) * fz < 0.0f) d += 50.0f;      /* turning round is no way to start */
            if (d < best) { best = d; ba = a; bb = b; }
        }
        float qx = (float)ai[ba] * P, qz = (float)aj[ba] * P, wx = (float)bi[bb] * P, wz = (float)bj[bb] * P;
        PUT(qx, qz);
        if (ai[ba] != bi[bb] && aj[ba] != bj[bb]) {          /* one corner between them: on the way you were going, if there is a choice */
            int along_x = na == 2 ? aj[0] == aj[1] : nb == 2 ? bi[0] == bi[1] : 1;
            if (bigo_highway(c, along_x ? bi[bb] : ai[ba])) along_x = !along_x;
            if (along_x) PUT(wx, qz); else PUT(qx, wz);
        }
        if (ai[ba] != bi[bb] || aj[ba] != bj[bb]) PUT(wx, wz);
    }
    #undef PUT
    px[n] = tx; pz[n++] = tz;
    /* a point on the line between its neighbours is no corner */
    for (int k = 0; k + 1 < n; k++) {
        float lx = k ? px[k - 1] : ax, lz = k ? pz[k - 1] : az, ux = px[k] - lx, uz = pz[k] - lz, vx = px[k + 1] - px[k], vz = pz[k + 1] - pz[k];
        float ul = sqrtf(ux * ux + uz * uz), vl = sqrtf(vx * vx + vz * vz);
        if (ul > 1.0f && vl > 1.0f && (ux * vx + uz * vz) / (ul * vl) < 0.97f) continue;
        memmove(px + k, px + k + 1, sizeof(float) * (size_t)(n - k - 1)); memmove(pz + k, pz + k + 1, sizeof(float) * (size_t)(n - k - 1));
        n--; k--;
    }
    if (metres) {
        float d = 0, lx = x, lz = z;
        for (int k = 0; k < n; k++) { d += sqrtf(near2(lx, lz, px[k], pz[k])); lx = px[k]; lz = pz[k]; }
        *metres = (int)(d / UNITS + 0.5f);
    }
    return n;
}

void bigo_taxi_drive(const BigoCity *c, const BuggyState *b, float tx, float tz, int most_kmh, float *fwd, float *steer) {
    float px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY], rad = -b->yaw * 0.0174533f, fx = sinf(rad), fz = -cosf(rad), rx = cosf(rad), rz = sinf(rad);
    int n = bigo_taxi_way(c, b->x, b->z, b->yaw, tx, tz, px, pz, BIGO_TAXI_WAY, NULL), in = 0;
    float dx = px[0] - b->x, dz = pz[0] - b->z, d = sqrtf(dx * dx + dz * dz), v = (float)bigo_cars_kmh(b);
    if (n > 1 && d < 13.0f) { in = 1; dx = px[1] - b->x; dz = pz[1] - b->z; d = sqrtf(dx * dx + dz * dz); }     /* turning in */
    float err = d > 0.1f ? atan2f((dx * rx + dz * rz) / d, (dx * fx + dz * fz) / d) : 0.0f;
    float then = n > in + 1 ? 44.0f : 18.0f, at = d / UNITS - (n > in + 1 ? 4.0f : 2.0f);          /* how fast there, and how far to it */
    if (at < 0) at = 0;
    float want = sqrtf(then * then + 2.0f * 6.0f * at * 12.96f);                                   /* 6 m/s2 of brakes */
    if (want > (float)most_kmh) want = (float)most_kmh;
    if (fabsf(err) > 0.6f && want > 40.0f) want = 40.0f;
    *steer = err * 2.2f > 1.0f ? 1.0f : err * 2.2f < -1.0f ? -1.0f : err * 2.2f;
    *fwd = v < want ? 1.0f : v > want + 6.0f ? -1.0f : 0.0f;
}

/* ---- who is waiting ------------------------------------------------------------------------------------------------------- */
/* the far landing of the street from crossing (i, j) along +x (axis 0) or +z (axis 1): level ground, and no car is parked there */
static int spot(const BigoCity *c, int i, int j, int axis, int right, float in, float *x, float *y, float *z) {      /* in: from the kerb; under 1, that much of the way from it to the middle */
    float P = (float)c->pitch, h = bigo_street_half(c, axis, axis ? i : j), a = P - bigo_street_half(c, !axis, axis ? j + 1 : i + 1) - 22.5f; if (in < 1.0f) in *= h;
    float s = right ? h - in : in - h; if (h < 9.0f) return 0;            /* (nor from an alley) */
    *x = (float)i * P + (axis ? s : a); *z = (float)j * P + (axis ? a : s);
    if (axis && bigo_highway(c, i)) return 0;            /* nobody hails a cab down there */
    return bigo_city_street_y(c, *x, *z, y);
}
static unsigned street_of(int i, int j, int axis) { return ((unsigned)(i + 4096) << 14 | (unsigned)(j + 4096) << 1 | (unsigned)axis) + 1u; }

static int step_out(BigoTaxi *t, const BigoCity *c, float hx, float hz, int first) {
    int slot = -1, waiting = 0;
    for (int k = 0; k < BIGO_FARES_MAX; k++) { waiting += t->fare[k].state == BIGO_FARE_WAITS; if (!t->fare[k].state && slot < 0) slot = k; }
    if (slot < 0 || waiting >= taxi_waiting_max()) return 0;
    float P = (float)c->pitch, lo = (float)taxi_near_m() * UNITS, hi = (float)taxi_far_m() * UNITS;
    int ci = (int)floorf(hx / P + 0.5f), cj = (int)floorf(hz / P + 0.5f);
    for (int tries = 0; tries < 10; tries++) {
        unsigned r = roll(t);
        int i = first ? 0 : ci - 3 + (int)(r % 6u), j = first ? 0 : cj - 3 + (int)((r >> 4) % 6u), axis = first ? 1 : (int)((r >> 9) & 1u), right = (int)((r >> 10) & 1u), taken = 0;
        BigoFare f;
        memset(&f, 0, sizeof f);
        f.street = street_of(i, j, axis);
        for (int k = 0; k < BIGO_FARES_MAX; k++) taken |= t->fare[k].state && t->fare[k].street == f.street;
        for (int k = 0; k < BIGO_TAXI_RESTS; k++) taken |= t->rest_ms[k] > 0 && t->rest[k] == f.street;
        if (taken || !spot(c, i, j, axis, right, KERB, &f.stand_x, &f.stand_y, &f.stand_z)) continue;
        float d2 = near2(hx, hz, f.stand_x, f.stand_z);
        if (d2 < lo * lo || d2 > hi * hi) continue;
        float ry;
        spot(c, i, j, axis, right, 0.55f, &f.ring_x, &ry, &f.ring_z);
        f.tier = first ? 1 : taxi_tier_pick((int)((r >> 12) % 100u));
        int least = taxi_blocks_min(f.tier), most = taxi_blocks_max(f.tier), found = 0;
        for (int k = 0; k < 24 && !found; k++) {             /* somewhere that far along the streets, as near as makes no difference */
            unsigned q = roll(t);
            int n = least + (int)(q % (unsigned)(most - least + 1)), di = (int)((q >> 6) % (unsigned)(n + 1)), dj = n - di;
            if (q & 0x10000u) di = -di;
            if (q & 0x20000u) dj = -dj;
            int m; float wx[BIGO_TAXI_WAY], wz[BIGO_TAXI_WAY], y;
            if (street_of(i + di, j + dj, (int)((q >> 18) & 1u)) == f.street || !spot(c, i + di, j + dj, (int)((q >> 18) & 1u), (int)((q >> 19) & 1u), 0.6f, &f.to_x, &y, &f.to_z)) continue;
            f.to_y = y;
            bigo_taxi_way(c, f.ring_x, f.ring_z, 999.0f, f.to_x, f.to_z, wx, wz, BIGO_TAXI_WAY, &m);
            f.metres = m;
            found = (float)m * UNITS >= ((float)least - 0.3f) * P && (float)m * UNITS <= ((float)most + 0.3f) * P;
        }
        if (!found) continue;
        f.state = BIGO_FARE_WAITS; f.look = (int)((r >> 20) & 1023u);
        f.x = f.stand_x; f.y = f.stand_y; f.z = f.stand_z;
        f.yaw = atan2f(f.ring_x - f.x, f.ring_z - f.z) * 57.29578f;
        t->fare[slot] = f;
        return 1;
    }
    return 0;
}

/* ---- a ride ------------------------------------------------------------------------------------------------------------------ */
static void rest(BigoTaxi *t, unsigned street) { int k = t->rest_head++ % BIGO_TAXI_RESTS; t->rest[k] = street; t->rest_ms[k] = taxi_rest_ms(); }
static void ended(BigoTaxi *t, int how, int xp, int mood) { t->last = how; t->last_xp = xp; t->last_mood = mood; t->last_ago = 0; t->riding = 0; t->left_ms = 0; }

/* out they get, beside the car, on the side of the kerb nearest (or where it stands) */
static void out(BigoFare *f, const BuggyState *b, int glad, const BigoCity *c) {
    float rad = -b->yaw * 0.0174533f, y = b->y - 2.0f;
    f->x = b->x - cosf(rad) * 4.6f; f->z = b->z - sinf(rad) * 4.6f;
    if (c && c->built) bigo_city_street_y(c, f->x, f->z, &y);
    f->y = y; f->state = BIGO_FARE_LEAVES; f->glad = glad; f->ms = 0; f->back = 0;
    f->yaw = atan2f(b->x - f->x, b->z - f->z) * 57.29578f;
}

/* one of the dead comes: nobody waits for a taxi then. They are a citizen like any other, and run like one */
static int fright(BigoTaxi *t, BigoFare *f, ServerState *s, unsigned now_ms) {
    float best = (float)(folk_fare_fear_u() * folk_fare_fear_u()); int by = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i];
        if (!p->active || p->state == STATE_DEAD || fabsf(p->y - f->y) > 9.0f) continue;
        float d2 = near2(p->x, p->z, f->x, f->z);
        if (d2 >= best || witness_ai_role_for_player(i) != WITNESS_AI_ROLE_ZOMBIE || witness_ai_zombie_owner(i)) continue;
        best = d2; by = i;
    }
    if (!by) return 0;
    CitizenAvatar who; witness_ai_person((unsigned)f->look, 0, &who);
    int id = witness_ai_spawn_person(s, &who, f->x, f->y + 0.2f, f->z, f->yaw, now_ms);
    if (id <= 0) return 0;                       /* (no room in the street: they stay, and hope) */
    witness_ai_startle(s, id, s->players[by].x, s->players[by].z, now_ms);
    if ((int)(roll(t) % 100u) < folk_fare_prey_pct() && !witness_ai_zombie_after_hero(by)) witness_ai_set_prey(by, id, now_ms + (unsigned)folk_prey_ms());
    rest(t, f->street); f->state = BIGO_FARE_NONE; t->frights++;
    return id;
}

void bigo_taxi_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now_ms, float dt) {
    BigoTaxi *t = &r->taxi;
    const PlayerState *h = &s->players[0];
    int ms = (int)(dt * 1000.0f + 0.5f), d = bigo_cars_driven(s);
    if (!c || !c->built || c->pitch <= 0) return;
    if (!t->rng) t->rng = r->seed * 2654435761u ^ 0x7A1Cu;
    if (!t->rng) t->rng = 1u;
    if (d >= 0 && (!r->cars.mine[d] || s->buggies[d].health <= 0 || s->buggies[d].boat)) d = -1;      /* (nobody hails a boat) */
    t->at_wheel = d >= 0;
    t->kmh = d >= 0 ? bigo_cars_kmh(&s->buggies[d]) : 0;
    t->kind = d >= 0 ? s->buggies[d].street : 0;
    t->x = d >= 0 ? s->buggies[d].x : h->x; t->y = d >= 0 ? s->buggies[d].y : h->y; t->z = d >= 0 ? s->buggies[d].z : h->z;
    t->yaw = d >= 0 ? s->buggies[d].yaw : h->yaw;
    for (int k = 0; k < BIGO_TAXI_RESTS; k++) if (t->rest_ms[k] > 0) t->rest_ms[k] -= ms;
    int look = (t->look_ms -= ms) <= 0; if (look) t->look_ms = 300;

    t->next_ms -= ms;
    if (t->last_ago < 60000) t->last_ago += ms;
    if (t->next_ms <= 0) {
        t->next_ms = taxi_every_ms();
        if (!t->opened) { t->opened = 1; if (h->x * h->x + h->z * h->z < 40.0f * 40.0f) step_out(t, c, h->x, h->z, 1); }   /* one waits down the first street */
        else step_out(t, c, h->x, h->z, 0);
    }

    float gone = (float)taxi_gone_m() * UNITS, ring = (float)taxi_ring_cu() / 100.0f;
    for (int k = 0; k < BIGO_FARES_MAX; k++) {
        BigoFare *f = &t->fare[k];
        if (!f->state) continue;
        f->ms += ms;
        if (f->state == BIGO_FARE_WAITS) {
            if (near2(h->x, h->z, f->stand_x, f->stand_z) > gone * gone) { f->state = BIGO_FARE_NONE; continue; }
            if (look && fright(t, f, s, now_ms)) continue;
            /* back from a car that is not stopping */
            float want = 0.0f;
            for (int q = 0; q < MAX_BUGGIES; q++) {
                const BuggyState *b = &s->buggies[q];
                if (!b->active || bigo_cars_kmh(b) < 22) continue;
                float ahead = near2(b->x + b->vx * 18.0f, b->z + b->vz * 18.0f, f->stand_x, f->stand_z), here = near2(b->x, b->z, f->stand_x, f->stand_z);
                if (here < 13.0f * 13.0f || ahead < 11.0f * 11.0f) want = 1.0f;
            }
            float step = dt * (want > f->back ? 7.0f : 1.6f), ox = f->stand_x - f->ring_x, oz = f->stand_z - f->ring_z, ol = sqrtf(ox * ox + oz * oz);
            f->back += want > f->back ? (want - f->back < step ? want - f->back : step) : (f->back - want < step ? want - f->back : -step);
            if (ol > 0.01f) { f->x = f->stand_x + ox / ol * HOP * f->back; f->z = f->stand_z + oz / ol * HOP * f->back; }
            f->y = f->stand_y;
            if (d >= 0) f->yaw = atan2f(t->x - f->x, t->z - f->z) * 57.29578f;
            if (d >= 0 && !t->riding && !bigo_counsel_rides(r) && t->kmh < taxi_stop_kmh() && near2(t->x, t->z, f->ring_x, f->ring_z) < ring * ring && fabsf(t->y - f->stand_y) < 6.0f) {
                f->state = BIGO_FARE_BOARDS; f->ms = 0;
                t->riding = 1 + k; t->car = d;
            }
        } else if (f->state == BIGO_FARE_LEAVES) {
            if (f->ms > 1200 && f->ms - ms < 4000) {          /* off along the kerb, and one last look */
                float a = f->yaw * 0.0174533f;
                f->x -= sinf(a) * 5.0f * dt; f->z -= cosf(a) * 5.0f * dt;
                float y; if (bigo_city_street_y(c, f->x, f->z, &y) && fabsf(y - f->y) < 2.0f) f->y = y; else { f->x += sinf(a) * 5.0f * dt; f->z += cosf(a) * 5.0f * dt; }
            }
            if (f->ms > taxi_bye_ms()) f->state = BIGO_FARE_NONE;
        }
    }
    if (!t->riding) return;

    BigoFare *f = &t->fare[t->riding - 1];
    BuggyState *b = &s->buggies[t->car];
    if (!r->cars.mine[t->car] || !b->active || b->health <= 0) {       /* she blew up, or you left her behind */
        if (f->state == BIGO_FARE_BOARDS) { f->state = BIGO_FARE_WAITS; f->ms = 0; t->riding = 0; return; }
        f->state = BIGO_FARE_NONE;
        t->streak = 0; t->lost++;
        ended(t, BIGO_TAXI_LOST, 0, 0);
        bigo_run_toast(r, now_ms, "YOU LOST YOUR FARE");
        return;
    }
    if (f->state == BIGO_FARE_BOARDS) {
        if (near2(b->x, b->z, f->ring_x, f->ring_z) > 4.0f * ring * ring) { f->state = BIGO_FARE_WAITS; f->ms = 0; t->riding = 0; return; }   /* you drove off without them */
        float u = (float)f->ms / (float)taxi_board_ms(); if (u > 1.0f) u = 1.0f;
        f->x = f->stand_x + (b->x - f->stand_x) * u; f->z = f->stand_z + (b->z - f->stand_z) * u;
        f->y = f->stand_y + sinf(u * 3.14159f) * 3.0f;
        f->yaw = atan2f(b->x - f->stand_x, b->z - f->stand_z) * 57.29578f;
        if (u < 1.0f) return;
        float wx[BIGO_TAXI_WAY], wz[BIGO_TAXI_WAY]; int m;
        bigo_taxi_way(c, b->x, b->z, b->yaw, f->to_x, f->to_z, wx, wz, BIGO_TAXI_WAY, &m);
        f->state = BIGO_FARE_RIDES; f->ms = 0; f->metres = m;
        t->all_ms = t->left_ms = taxi_time_ms(m, f->tier);
        rest(t, f->street);
        char msg[64];
        snprintf(msg, sizeof msg, "NEXT STOP: %s", bigo_city_district_name(bigo_city_district_of(c, bigo_city_block_of(c, f->to_x), bigo_city_block_of(c, f->to_z))));
        bigo_run_toast(r, now_ms, msg);
        return;
    }
    f->x = b->x; f->y = b->y; f->z = b->z;
    t->left_ms -= ms;
    float drop = (float)taxi_drop_cu() / 100.0f;
    if (near2(b->x, b->z, f->to_x, f->to_z) < drop * drop && fabsf(b->y - f->to_y) < 8.0f && bigo_cars_kmh(b) < taxi_drop_kmh()) {
        int mood = taxi_mood(t->left_ms * 100 / (t->all_ms > 0 ? t->all_ms : 1)), pct = taxi_tip_pct(mood) * taxi_cab_pct(b->street) / 100 * taxi_streak_pct(t->streak) / 100;
        int xp = (taxi_xp(f->tier) * pct + 50) / 100, score = taxi_score(f->tier) * pct / 100;
        t->done++; t->streak++; t->xp += xp; t->score += score;
        if (t->streak > t->best_streak) t->best_streak = t->streak;
        bigo_run_pay(r, xp, taxi_flow(f->tier) * pct / 100);
        out(f, b, 1, c);
        ended(t, BIGO_TAXI_PAID, xp, mood);
        bigo_run_fx(r, BIGO_FX_PICKUP, f->x, f->y, f->z, f->x, f->y + 30.0f, f->z, 3.0f, now_ms, 700u);
    } else if (t->left_ms <= 0) {
        out(f, b, 0, c);
        t->streak = 0; t->late++;
        ended(t, BIGO_TAXI_LATE, 0, 0);
        bigo_run_toast(r, now_ms, "TOO SLOW: THEY GOT OUT");
    }
}
