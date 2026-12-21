/* bigo_cars.c -- the BEDROCK RACERS cars in BIG_O's streets (see bigo_run.h's BigoCars).
 *
 * Founder 2026-12-21: "the city should have the bedrock racer cars and it should let you drive them through the zombie
 * horde ... make sure the suspension allows you driving over stuff". The car is the race's own rally car (rally_car.h,
 * a BuggyState with rally = 1) with the long-travel suspension on (susp = 1); the host's ordinary vehicle tick drives it
 * and F gets you in and out. This file parks them (the same car in the same street for a seed), runs people down with
 * them, lets the bodywork take the driver's hits, and clears the wrecks. Numbers: PARENA bigo_run_rules.prn. */
#include "bigo_run.h"
#include "witness_ai.h"

#include <math.h>
#include <string.h>

int bigo_ram_min_kmh(void);
int bigo_ram_damage(int);
int bigo_ram_slow_pct(int);
int bigo_ram_hull(int);
int bigo_ram_gap_ms(void);
int bigo_car_hull(void);
int bigo_car_block_pct(void);
int bigo_car_max(void);
int bigo_car_wreck_ms(void);
int bigo_car_eject_damage(void);

#define CAR_KMH (0.5f / 0.016f * 3.6f)   /* units a tick -> km/h (rally_car.h: 0.5 m a unit, 16 ms a tick) */
#define CAR_RIDE 2.0f                    /* wheel radius + clearance: where the body stands over the road */
#define CAR_HALF_LEN 4.3f
#define CAR_HALF_WID 1.9f
#define BODY_R 1.5f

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

static void park(BigoCars *c, ServerState *s, int slot, unsigned key, float x, float y, float z, float yaw) {
    BuggyState *b = &s->buggies[slot];
    memset(b, 0, sizeof *b);
    b->active = 1; b->id = slot; b->scene_id = s->scene_id;
    b->x = x; b->y = y + CAR_RIDE; b->z = z; b->yaw = yaw;
    b->occupant_player_id = -1;
    b->grounded = 1;
    b->health = bigo_car_hull();
    b->rally = 1; b->susp = 1;
    b->gear = 1; b->rpm = 950.0f;
    c->home[slot] = key;
    c->wreck_ms[slot] = 0;
    c->mine[slot] = 1;
}

static int street_has_car(const BigoCars *c, const ServerState *s, unsigned key, unsigned now_ms) {
    for (int k = 0; k < MAX_BUGGIES; k++) if (c->mine[k] && s->buggies[k].active && c->home[k] == key) return 1;
    for (int k = 0; k < BIGO_CARS_SPENT; k++) if (c->spent[k] == key && now_ms < c->spent_until_ms[k]) return 1;
    return 0;
}

static void park_streets(BigoCars *c, ServerState *s, const BigoCity *city, unsigned seed, unsigned now_ms) {
    const PlayerState *h = &s->players[0];
    int live = 0;
    for (int k = 0; k < MAX_BUGGIES; k++) live += c->mine[k] && s->buggies[k].active;
    float P = (float)city->pitch, half = (float)city->street * 0.5f, B = (float)city->block;
    int hi = (int)floorf(h->x / P + 0.5f), hj = (int)floorf(h->z / P + 0.5f);
    for (int di = -2; di <= 1 && live < bigo_car_max(); di++)
        for (int dj = -2; dj <= 1 && live < bigo_car_max(); dj++)
            for (int axis = 0; axis < 2 && live < bigo_car_max(); axis++) {
                int i = hi + di, j = hj + dj, first = i == 0 && j == 0 && axis == 1;
                unsigned key = street_key(i, j, axis), hh = h32(seed ^ key * 2654435761u);
                if (!first && (int)(hh % 100u) >= bigo_car_block_pct()) continue;
                /* on the flat landing past the crossing, at the kerb, nose down the street; one always waits by the start */
                float a = half + (first ? 8.0f : B * 0.125f), side = (hh & 0x100u) ? half - 4.0f : 4.0f - half;
                float x = (float)i * P + (axis ? side : a), z = (float)j * P + (axis ? a : side), y;
                float dx = x - h->x, dz = z - h->z, d2 = dx * dx + dz * dz;
                if (d2 > 260.0f * 260.0f || (c->opened && d2 < 90.0f * 90.0f)) continue;   /* none pops up beside you */
                if (street_has_car(c, s, key, now_ms) || !bigo_city_street_y(city, x, z, &y)) continue;
                int slot = -1;
                for (int k = 0; k < MAX_BUGGIES && slot < 0; k++) if (!s->buggies[k].active) slot = k;
                if (slot < 0) return;
                park(c, s, slot, key, x, y, z, axis ? 180.0f : 270.0f);
                live++;
            }
    c->opened = 1;
}

void bigo_cars_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoCars *c = &r->cars;
    PlayerState *h = &s->players[0];

    /* wrecks, and cars left far behind */
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k];
        if (!c->mine[k]) continue;
        if (!b->active) { c->mine[k] = 0; continue; }
        if (b->health <= 0) {
            if (!c->wreck_ms[k]) {
                c->wreck_ms[k] = now_ms ? now_ms : 1u;
                c->wrecked++;
                int q = c->spent_head++ % BIGO_CARS_SPENT;
                c->spent[q] = c->home[k]; c->spent_until_ms[q] = now_ms + 90000u;
                if (b->occupant_player_id == 0) {   /* thrown clear of it */
                    b->occupant_player_id = -1;
                    h->in_vehicle = 0; h->vehicle_type = VEH_NONE;
                    h->y = b->y; h->vy = 0.5f;
                    h->health -= bigo_car_eject_damage();
                    if (h->health <= 0) { h->health = 0; h->state = STATE_DEAD; }
                    bigo_run_toast(r, now_ms, "THE CAR IS GONE");
                }
            }
            b->vx *= 0.9f; b->vz *= 0.9f;
            if (now_ms - c->wreck_ms[k] >= (unsigned)bigo_car_wreck_ms()) { b->active = 0; c->mine[k] = 0; }
            continue;
        }
        float dx = b->x - h->x, dz = b->z - h->z;
        if (b->occupant_player_id < 0 && dx * dx + dz * dz > 330.0f * 330.0f) { b->active = 0; c->mine[k] = 0; }
    }
    if (city && city->built && now_ms >= c->next_park_ms) {
        c->next_park_ms = now_ms + 1000u;
        park_streets(c, s, city, r->seed, now_ms);
    }

    /* running them down: whatever the bodywork is on top of, faster than a walk */
    int k = bigo_cars_driven(s);
    if (k < 0) return;
    BuggyState *b = &s->buggies[k];
    float rad = -b->yaw * 0.0174533f, fx = sinf(rad), fz = -cosf(rad), rx = cosf(rad), rz = sinf(rad);
    for (int i = 1; i < MAX_CLIENTS; i++) {
        int kind = bigo_run_target_kind(s, i);
        if (!kind || now_ms < c->ram_until_ms[i]) continue;
        PlayerState *p = &s->players[i];
        float dx = p->x - b->x, dz = p->z - b->z, dy = p->y - (b->y - CAR_RIDE);
        float grow = kind == 2 ? 3.0f : BODY_R;
        if (fabsf(dx * fx + dz * fz) > CAR_HALF_LEN + grow || fabsf(dx * rx + dz * rz) > CAR_HALF_WID + grow || fabsf(dy) > 5.0f) continue;
        int kmh = bigo_cars_kmh(b);
        if (kmh < bigo_ram_min_kmh()) break;
        float bvx = b->vx, bvz = b->vz;
        c->ram_until_ms[i] = now_ms + (unsigned)bigo_ram_gap_ms();
        c->rammed++;
        bigo_run_hit(r, s, i, bigo_ram_damage(kmh), now_ms);
        if (kind != 2) {   /* thrown up the way the car was going */
            p->vx = bvx * 0.9f; p->vz = bvz * 0.9f; p->vy = 0.35f + 0.1f * sqrtf(bvx * bvx + bvz * bvz);
            float v = sqrtf(bvx * bvx + bvz * bvz);
            if (v > 0.001f) { p->death_dir_x = bvx / v; p->death_dir_z = bvz / v; }
        }
        float keep = (float)(100 - bigo_ram_slow_pct(kind)) / 100.0f;
        b->vx *= keep; b->vz *= keep;
        b->health -= bigo_ram_hull(kind);
        if (b->health < 0) b->health = 0;
    }
}
