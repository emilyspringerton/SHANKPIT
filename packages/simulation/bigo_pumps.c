/* bigo_pumps.c -- the pumps at BIG_O's petrol stations (packages/world/bigo_lots.c stands them there).
 *
 * Founder 2026-12-24, in the spec that came with the painting: "destructible pumps ... chain". One that is shot, driven into or caught in
 * a blast goes up the way a car does (bigo_burst: the kills are yours if it was you), and whatever else is near it goes a moment later.
 * The city remembers which are gone (bigo_city_pump_gone) and leaves a stump. Numbers: PARENA bigo_city_rules.prn. */
#include "bigo_run.h"

#include <math.h>
#include <string.h>

int bigo_pump_blast_u(void); int bigo_pump_damage(void); int bigo_pump_chain_u(void); int bigo_pump_fuse_ms(int); int bigo_pump_ram_kmh(void);

#define PUMP_R 1.35f                     /* half of it across, near enough for a bullet */
#define PUMP_H 5.8f
#define CAR_KMH (0.5f / 0.016f * 3.6f)   /* as bigo_cars.c */

int bigo_pumps_ray(const BigoCity *city, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist) {
    int best = -1; float bt = max_dist;
    for (int k = 0; city && k < city->pump_count; k++) {
        const BigoPump *p = &city->pumps[k];
        if (p->gone) continue;
        const float o[3] = { ox - p->x, oy - p->y, oz - p->z }, d[3] = { dx, dy, dz }, lo[3] = { -PUMP_R, 0.0f, -PUMP_R }, hi[3] = { PUMP_R, PUMP_H, PUMP_R };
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
    if (best >= 0 && dist) *dist = bt;
    return best;
}

static void fuse(BigoPumps *q, const BigoPump *p, unsigned at_ms, int yours) {
    int spot = -1;
    if (p->gone) return;
    for (int i = 0; i < BIGO_PUMP_FUSES; i++) {
        if (q->fuse[i].id == p->id) { q->fuse[i].yours |= (unsigned char)yours; return; }
        if (!q->fuse[i].id && spot < 0) spot = i;
    }
    if (spot < 0) return;
    q->fuse[spot].id = p->id; q->fuse[spot].at_ms = at_ms; q->fuse[spot].yours = (unsigned char)yours;
}
void bigo_pumps_shoot(BigoRun *r, const BigoCity *city, int k, unsigned now_ms) {
    if (city && k >= 0 && k < city->pump_count) fuse(&r->pumps, &city->pumps[k], now_ms, 1);
}
void bigo_pumps_heat(BigoRun *r, float x, float y, float z, float reach, int yours) {
    BigoPumps *q = &r->pumps; int i = q->heats < 8 ? q->heats++ : 7;
    q->heat[i].x = x; q->heat[i].y = y; q->heat[i].z = z; q->heat[i].reach = reach; q->heat[i].yours = (unsigned char)yours;
}

void bigo_pumps_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms) {
    BigoPumps *q = &r->pumps;
    if (!city || !city->built) { q->heats = 0; return; }
    if (now_ms - q->last_ms > 1500u) q->chain = 0;
    for (int k = 0; k < city->pump_count; k++) {
        const BigoPump *p = &city->pumps[k];
        if (p->gone) continue;
        for (int i = 0; i < q->heats; i++) {        /* what went up near it: it takes a moment */
            float dx = q->heat[i].x - p->x, dy = q->heat[i].y - p->y - 2.0f, dz = q->heat[i].z - p->z;
            if (dx * dx + dy * dy + dz * dz < q->heat[i].reach * q->heat[i].reach * 0.64f) fuse(q, p, now_ms + (unsigned)bigo_pump_fuse_ms((int)(p->id % 100u)), q->heat[i].yours);
        }
        for (int j = 0; j < MAX_BUGGIES; j++) {     /* driven into: by the speed it had, the pump has already stopped it */
            const BuggyState *b = &s->buggies[j];
            if (!r->cars.mine[j] || !b->active || b->health <= 0 || !r->cars.seen_v[j]) continue;
            float rad = -b->yaw * 0.0174533f, fx = sinf(rad), fz = -cosf(rad), dx = p->x - b->x, dz = p->z - b->z;
            if (fabsf(dx * fx + dz * fz) > 6.6f || fabsf(dx * -fz + dz * fx) > 3.9f || fabsf(b->y - p->y) > 7.0f) continue;
            float v0 = sqrtf(r->cars.pvx[j] * r->cars.pvx[j] + r->cars.pvz[j] * r->cars.pvz[j]), v1 = sqrtf(b->vx * b->vx + b->vz * b->vz);
            if ((int)((v0 > v1 ? v0 : v1) * CAR_KMH) >= bigo_pump_ram_kmh()) fuse(q, p, now_ms, b->occupant_player_id == 0 || r->cars.yours[j]);
        }
    }
    q->heats = 0;                                    /* (what goes up below is felt on the next tick) */
    for (int i = 0; i < BIGO_PUMP_FUSES; i++) {
        if (!q->fuse[i].id || (int)(now_ms - q->fuse[i].at_ms) < 0) continue;
        unsigned id = q->fuse[i].id; int yours = q->fuse[i].yours;
        q->fuse[i].id = 0;
        for (int k = 0; k < city->pump_count; k++) {
            BigoPump *p = &city->pumps[k];
            if (p->id != id || p->gone) continue;
            bigo_city_pump_gone(city, k);
            q->blown++; q->yours += yours != 0; q->chain++; q->last_ms = now_ms;
            bigo_burst(r, s, p->x, p->y + 2.0f, p->z, (float)bigo_pump_blast_u(), bigo_pump_damage(), yours, -1, -1, now_ms);
            bigo_pumps_heat(r, p->x, p->y + 2.0f, p->z, (float)bigo_pump_chain_u() * 1.25f, yours);   /* (0.8 of it reaches a pump) */
        }
    }
}
