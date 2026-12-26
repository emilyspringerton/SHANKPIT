/* bigo_horde.c -- BIG_O: biomatter off the dead, and the horde you raise with it (E with the hammer out). What rises, and how
 * strong it is, is the DNA you have collected. Then they mind themselves: each picks its own fight by its strain, finds its way
 * there and keeps out of your line of fire; the city horde turns on them. bigo_run.c does the biting. See bigo_run.h. Every
 * number, and which strain is next, is PARENA (stdlib/shankpit/bigo_run_rules.prn, YOUR OWN HORDE). */
#include "bigo_run.h"
#include "witness_ai.h"
#include "../world/bigo_ground.h"

#include <math.h>
#include <stdio.h>

int bigo_biomatter(int, int);
int bigo_lump_reach_dm(int);
int bigo_lump_life_ms(void);
int bigo_lump_merge_m(void);
int bigo_lump_near_m(void);
int bigo_brood_price(void);
int bigo_brood_max(void);
int bigo_brood_score(int, int);
int bigo_brood_leash_m(int);
int bigo_brood_want(int, int, int, int, int, int, int);
int bigo_city_turns(int, int, int);
int bigo_ally_speed(void);
int bigo_strain_speed_pct(int);

static float d2(float ax, float az, float bx, float bz) { return (ax - bx) * (ax - bx) + (az - bz) * (az - bz); }

/* ---- biomatter ------------------------------------------------------------------------------------------------------ */
void bigo_run_gain_biomatter(BigoRun *r, int n, unsigned now_ms) {
    if (n <= 0) return;
    r->biomatter_plus = r->biomatter_ms && now_ms - r->biomatter_ms < 900u ? r->biomatter_plus + n : n;
    r->biomatter_ms = now_ms;
    r->biomatter += n;
}

void bigo_run_lump(BigoRun *r, const ServerState *s, int kind, int strain, float x, float y, float z, unsigned now_ms) {
    int n = bigo_biomatter(kind, strain), best = 0;
    float reach2 = (float)(bigo_lump_near_m() * bigo_lump_near_m()), join2 = (float)(bigo_lump_merge_m() * bigo_lump_merge_m());
    if (n <= 0 || d2(x, z, s->players[0].x, s->players[0].z) > reach2) return;
    for (int k = 0; k < BIGO_LUMPS_MAX; k++) {
        BigoLump *q = &r->lumps[k];
        if (!q->amount || d2(q->x, q->z, x, z) > join2 || fabsf(q->y - y) > 4.0f) continue;
        q->amount += n; q->until_ms = now_ms + (unsigned)bigo_lump_life_ms();
        return;
    }
    for (int k = 0; k < BIGO_LUMPS_MAX; k++) {
        if (!r->lumps[k].amount) { best = k; break; }
        if (r->lumps[k].until_ms < r->lumps[best].until_ms) best = k;   /* full: the oldest goes */
    }
    r->lumps[best] = (BigoLump){ n, x, y, z, now_ms + (unsigned)bigo_lump_life_ms() };
}

/* the city's side: the nearest of yours to one of its zombies, if that is worth turning on (witness_ai's foe hook) */
static const BigoRun *g_mine;
static int city_foe(const ServerState *s, int pid, float hero_dist, float *x, float *z) {
    const PlayerState *p = &s->players[pid];
    float best = 1e9f; int at = -1;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) {
        const BigoClone *c = &g_mine->clones[k];
        if (!c->active || c->kind != BIGO_ALLY_BROOD || fabsf(c->y - p->y) > 8.0f) continue;
        float d = d2(c->x, c->z, p->x, p->z);
        if (d < best) { best = d; at = k; }
    }
    float ox, oz, near_ = at < 0 ? 34.0f : sqrtf(best) < 34.0f ? sqrtf(best) : 34.0f;      /* somebody at the office may be nearer */
    if (bigo_office_foe(g_mine, p, near_, &ox, &oz)) { if (hero_dist < 14.0f && !witness_ai_zombie_prey(pid)) return 0; *x = ox; *z = oz; return 1; }
    if (bigo_campus_foe(g_mine, p, near_, &ox, &oz)) { if (hero_dist < 14.0f && !witness_ai_zombie_prey(pid)) return 0; *x = ox; *z = oz; return 1; }
    if (at < 0) return 0;
    int bitten = g_mine->z_brood_bit_ms[pid] && g_mine->now_ms - g_mine->z_brood_bit_ms[pid] < 4000u;
    if (!bigo_city_turns((int)sqrtf(best), hero_dist > 9999.0f ? 9999 : (int)hero_dist, bitten)) return 0;
    *x = g_mine->clones[at].x; *z = g_mine->clones[at].z;
    return 1;
}
void bigo_horde_forget(void) { g_mine = NULL; witness_ai_set_foe_hook(NULL); }

void bigo_horde_tick(BigoRun *r, ServerState *s, unsigned now_ms) {
    g_mine = r;
    witness_ai_set_foe_hook(bigo_run_horde(r) || r->office.on || r->campus.on ? city_foe : NULL);
    const PlayerState *h = &s->players[0];
    float reach = (float)bigo_lump_reach_dm(h->in_vehicle) / 10.0f;
    int had = r->biomatter;
    for (int k = 0; k < BIGO_LUMPS_MAX; k++) {
        BigoLump *q = &r->lumps[k];
        if (!q->amount) continue;
        if (now_ms >= q->until_ms) { q->amount = 0; continue; }
        if (h->state == STATE_DEAD || d2(q->x, q->z, h->x, h->z) > reach * reach || fabsf(q->y - h->y) > 8.0f) continue;
        bigo_run_gain_biomatter(r, q->amount, now_ms);
        q->amount = 0;
    }
    if (!r->brood_raised && had < bigo_brood_price() && r->biomatter >= bigo_brood_price())   /* the first time: how */
        bigo_run_toast(r, now_ms, "BIOMATTER: KNIFE OR HAMMER OUT (1, 8), E RAISES YOUR HORDE");
}

/* ---- the horde ------------------------------------------------------------------------------------------------------ */
int bigo_run_horde(const BigoRun *r) { int n = 0; for (int k = 0; k < BIGO_CLONES_MAX; k++) n += r->clones[k].active && r->clones[k].kind == BIGO_ALLY_BROOD; return n; }
int bigo_run_horde_max(void) { return bigo_brood_max(); }
int bigo_run_raise_price(void) { return bigo_brood_price(); }

int bigo_run_raise_check(const BigoRun *r, const ServerState *s, int *n) {
    const PlayerState *h = &s->players[0];
    int room = bigo_brood_max() - bigo_run_horde(r), pays = r->biomatter / bigo_brood_price(), seats = 0;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) seats += !r->clones[k].active;
    if (room > seats) room = seats;
    *n = 0;
    if (r->phase != BIGO_PHASE_PLAY || h->state == STATE_DEAD || h->in_vehicle) return BIGO_RAISE_NOT_NOW;
    if (room <= 0) return BIGO_RAISE_FULL;
    if (pays <= 0) return BIGO_RAISE_BIOMATTER;
    *n = pays < room ? pays : room;
    return BIGO_RAISE_OK;
}

void bigo_run_raise_list(const BigoRun *r, int *strain, int n) {
    int walking[BIGO_STRAINS] = { 0 };
    for (int k = 0; k < BIGO_CLONES_MAX; k++) if (r->clones[k].active && r->clones[k].kind == BIGO_ALLY_BROOD) walking[r->clones[k].strain]++;
    for (int i = 0; i < n; i++) {
        int best = 0, top = 0;
        for (int g = 1; g < BIGO_STRAINS; g++) { int v = bigo_brood_score(r->harvested[g], walking[g]); if (v > top) { top = v; best = g; } }
        strain[i] = best; walking[best]++;
    }
}

int bigo_run_raise_horde(BigoRun *r, ServerState *s, unsigned now_ms) {
    const PlayerState *h = &s->players[0];
    int n, k[BIGO_CLONES_MAX], why = bigo_run_raise_check(r, s, &n), rose = 0;
    char msg[96];
    if (why == BIGO_RAISE_BIOMATTER) { snprintf(msg, sizeof msg, "%d MORE BIOMATTER: TAKE IT FROM THE DEAD", bigo_brood_price() - r->biomatter); bigo_run_toast(r, now_ms, msg); }
    if (why == BIGO_RAISE_FULL) bigo_run_toast(r, now_ms, "YOUR HORDE IS FULL");
    if (why != BIGO_RAISE_OK) return 0;
    bigo_run_raise_list(r, k, n);
    for (int i = 0; i < n; i++) {   /* beside and behind you, never in your face; close in where a wall is near */
        float deg = h->yaw - 110.0f + 220.0f * ((float)i + 0.5f) / (float)n, a = deg * 0.0174533f, d = witness_ai_wall_ahead(h, deg, 10.0f) ? 1.5f : 8.0f;
        float x = h->x + sinf(a) * d, z = h->z + cosf(a) * d;
        if (!bigo_run_raise(r, BIGO_ALLY_BROOD, k[i], x, h->y, z, now_ms)) break;
        bigo_run_fx(r, BIGO_FX_RISE, x, h->y, z, x, h->y + 8.0f, z, 2.5f, now_ms, 600u);
        rose++;
    }
    r->biomatter -= rose * bigo_brood_price();
    r->brood_raised += rose;
    snprintf(msg, sizeof msg, "%d RISE FOR YOU", rose);
    bigo_run_toast(r, now_ms, msg);
    return rose;
}

/* ---- their own AI ---------------------------------------------------------------------------------------------------- */
#define LOOK_MS 180u   /* how often each looks round; they do not all look in the same frame */

/* open ground that way? (sin, cos) degrees */
static int blocked(const BigoClone *c, float deg, float m) {
    static PlayerState body;   /* the probe wants a body to look out of */
    body.x = c->x; body.y = c->y; body.z = c->z;
    return witness_ai_wall_ahead(&body, deg, m);
}

static int choose_fight(const BigoRun *r, const ServerState *s, int k) {
    const BigoClone *c = &r->clones[k];
    const PlayerState *h = &s->players[0];
    float leash = (float)bigo_brood_leash_m(c->strain);
    int best = -1, top = 0;
    if (r->mark && r->mark != r->heli.slot) return r->mark;   /* the GRAVEDIGGER points, all of yours go */
    for (int i = 1; i < MAX_CLIENTS; i++) {
        int kind = bigo_run_target_kind(s, i), on = 0; if (kind == 9) kind = 0;
        if (!kind || kind == 3) continue;
        const PlayerState *q = &s->players[i];
        float hero = d2(q->x, q->z, h->x, h->z);
        if (hero > leash * leash) continue;
        for (int o = 0; o < BIGO_CLONES_MAX; o++) on += o != k && r->clones[o].active && r->clones[o].target == i;
        int marked = c->strain == BIGO_STRAIN_FROST ? r->now_ms < r->z_brood_frost_ms[i] : c->strain == BIGO_STRAIN_ROT ? r->now_ms < r->z_brood_rot_ms[i] : 0;
        int v = bigo_brood_want(c->strain, kind, (int)sqrtf(d2(q->x, q->z, c->x, c->z)), (int)sqrtf(hero), on, marked, i == c->target);
        if (v > top) { top = v; best = i; }
    }
    return best;
}

/* where it wants to be: at its enemy, each from its own side, or on watch round you -- never between you and what you aim at */
static void choose_place(const BigoRun *r, const ServerState *s, int k, float *x, float *z) {
    const BigoClone *c = &r->clones[k];
    const PlayerState *h = &s->players[0];
    float a = (float)k * 2.399f;
    if (bigo_throw_fetch(r, s, k, x, z)) return;   /* a red one with something to throw at: first something to throw */
    if (c->target > 0) {
        *x = s->players[c->target].x + sinf(a) * 2.0f; *z = s->players[c->target].z + cosf(a) * 2.0f;
        return;
    }
    float rr = 15.0f + (float)(k % 3) * 4.0f, yaw = h->yaw * 0.0174533f, fx = -sinf(yaw), fz = -cosf(yaw);
    float dx = sinf(a) * rr, dz = cosf(a) * rr, along = dx * fx + dz * fz, side = dx * fz - dz * fx;
    float wide = c->strain == BIGO_STRAIN_TITAN ? 20.0f : 9.0f;   /* there is a lot of a TITAN */
    if (along > 0.0f && fabsf(side) < wide) side = side < 0.0f ? -wide : wide;
    *x = h->x + fx * along + fz * side; *z = h->z + fz * along - fx * side;
}

float bigo_horde_step(BigoRun *r, ServerState *s, const BigoCity *city, int k, unsigned now_ms, float dt) {
    BigoClone *c = &r->clones[k];
    const PlayerState *h = &s->players[0];
    if ((d2(c->x, c->z, h->x, h->z) > 130.0f * 130.0f || c->stuck > 25) && bigo_sea_dry(city, h->x + 4.0f, h->z)) {   /* left behind, or walled in: up again at your side */
        c->x = h->x + 4.0f; c->z = h->z; c->y = h->y; c->target = -1; c->stuck = 0; c->think_ms = 0;
    }
    if (c->target > 0) { int kind = bigo_run_target_kind(s, c->target); if (!kind || kind == 3 || kind == 9) { c->target = -1; c->think_ms = 0; } }
    float x, z, wx, wz;
    if (now_ms >= c->think_ms) {
        c->think_ms = now_ms + LOOK_MS + (unsigned)(k % 5) * 9u;
        c->target = choose_fight(r, s, k);
        choose_place(r, s, k, &x, &z);
        if (city && c->target <= 0) bigo_highway_keep(city, h->x, h->y, h->z, &x, z);        /* (at your side is at your level) */
        float far2 = d2(c->x, c->z, x, z);
        c->going = far2 > 1.5f * 1.5f;
        c->stuck = c->going && far2 > 36.0f && d2(c->x, c->z, c->lx, c->lz) < 0.25f ? c->stuck + 1 : 0;
        c->lx = c->x; c->lz = c->z;
        if (city && bigo_city_route(city, c->x, c->y, c->z, x, h->y, z, &wx, &wz) && d2(c->x, c->z, wx, wz) > 9.0f) { x = wx; z = wz; }   /* round the block, by the street */
        float want = atan2f(x - c->x, z - c->z) * 57.29578f, probe = sqrtf(d2(c->x, c->z, x, z));
        if (probe > 7.0f) probe = 7.0f;
        if (c->going) {
            static const float turn[6] = { 30, 55, 80, 105, 135, 165 };
            c->head = want;
            if (!blocked(c, want, probe)) c->side = 0;
            else {   /* a wall: along it, and keep to the side it began with until the way is clear */
                int found = 0;
                if (!c->side) c->side = k & 1 ? -1 : 1;
                for (int f = 0; f < 2 && !found; f++) {
                    for (int t = 0; t < 6 && !found; t++)
                        if (!blocked(c, want + (float)c->side * turn[t], probe < 4.0f ? probe : 4.0f)) { c->head = want + (float)c->side * turn[t]; found = 1; }
                    if (!found) c->side = -c->side;
                }
            }
        }
    }
    float mx = 0, mz = 0, speed = (float)(bigo_ally_speed() * bigo_strain_speed_pct(c->strain)) / 100.0f * (now_ms < c->slow_ms ? 0.6f : 1.0f), near_m = 1e9f;
    if (c->target > 0) near_m = sqrtf(d2(c->x, c->z, s->players[c->target].x, s->players[c->target].z));
    if (c->going && !(c->target > 0 && near_m < 3.0f)) { mx = sinf(c->head * 0.0174533f) * speed; mz = cosf(c->head * 0.0174533f) * speed; }
    for (int o = 0; o < BIGO_CLONES_MAX; o++) {   /* elbow room */
        const BigoClone *q = &r->clones[o];
        float e = d2(c->x, c->z, q->x, q->z);
        if (o == k || !q->active || e > 9.0f) continue;
        e = sqrtf(e) + 0.01f;
        mx += (c->x - q->x + (o < k ? 0.02f : -0.02f)) / e * (3.0f - e) * 5.0f; mz += (c->z - q->z) / e * (3.0f - e) * 5.0f;
    }
    {   /* out of your face, and out of your line of fire */
        float yaw = h->yaw * 0.0174533f, fx = -sinf(yaw), fz = -cosf(yaw), dx = c->x - h->x, dz = c->z - h->z;
        float along = dx * fx + dz * fz, side = dx * fz - dz * fx, big = c->strain == BIGO_STRAIN_TITAN ? 2.0f : 1.0f, room = 5.0f * big;
        if (along > -3.0f && along < 14.0f * big && fabsf(side) < room) {
            float p = (side < 0.0f ? -1.0f : 1.0f) * speed * 0.8f;
            mx += fz * p; mz -= fx * p;
        }
    }
    float len = sqrtf(mx * mx + mz * mz);
    if (len > 0.5f) {
        float deg = atan2f(mx, mz) * 57.29578f, step = (len > speed * 1.2f ? speed * 1.2f : len) * dt;
        if (!blocked(c, deg, 1.4f + step)) { c->x += mx / len * step; c->z += mz / len * step; }
        if (c->target <= 0) c->yaw = deg;
    }
    if (c->target > 0) {   /* it looks at what it is fighting */
        c->yaw = near_m < 9.0f ? atan2f(s->players[c->target].x - c->x, s->players[c->target].z - c->z) * 57.29578f : c->head;
        near_m = sqrtf(d2(c->x, c->z, s->players[c->target].x, s->players[c->target].z));
    }
    return near_m;
}
