/* bigo_duck.c -- see bigo_duck.h. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "shield_packs.h"
#include "../world/bigo_ground.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* PARENA, generated into bigo_duck_rules.c */
int duck_comes(int, int, int); int duck_warn_ms(void); int duck_arrive_m(void); int duck_size_pct(void); int duck_hp(int); int duck_phase(int, int);
int duck_walk_dm(void); int duck_orbit_m(void); int duck_orbit_deg(void); int duck_far_m(void); int duck_lost_ms(void);
int duck_lay_ms(void); int duck_lay_gap_ms(int); int duck_lay_count(int); int duck_lay_behind(int, int); int duck_lay_behind_m(void); int duck_float_ms(void);
int duck_egg_most(void); int duck_egg_hp(void); int duck_egg_tread_dm(void); int duck_egg_crack_ms(void); int duck_egg_cold_ms(void); int duck_egg_hp_left(int, int); int duck_egg_black(int);
int duck_quack_first_ms(void); int duck_quack_gap_ms(int); int duck_quack_wind_ms(int); int duck_quack_m(void); int duck_fear_ms(int); int duck_horde_fear_ms(void);
int duck_fear_bend(int, int); int duck_fear_lean_pct(void); int duck_fear_speed_pct(void); int duck_parry_ms(void);
int duck_yank_gap_ms(int); int duck_yank_wind_ms(void); int duck_yank_lock_pct(void); int duck_yank_m(void); int duck_yank_wide_dm(void); int duck_yank_to_m(void); int duck_yank_ms(void); int duck_yank_damage(void);
int duck_peck_gap_ms(void); int duck_peck_wind_ms(void); int duck_peck_m(void); int duck_peck_damage(int); int duck_peck_clone(void);
int duck_smoke_ms(void); int duck_smoke_to_m(void); int duck_smoke_eggs(int);
int duck_lift_gap_ms(void); int duck_lift_ms(void); int duck_lift_ring_m(void); int duck_lift_least(void); int duck_lift_quack_ms(void); int duck_lift_clone(void);
int duck_choose(int phase, int dist, int near_m, int sees, int quack_in, int yank_in, int peck_in, int lay_in, int lift_in, int eggs);
int whelp_hp(int); int whelp_size_pct(void); int whelp_most(void); int whelp_breath_gap_ms(void); int whelp_breath_wind_ms(void); int whelp_breath_m(void); int whelp_breath_damage(void); int whelp_stand_dm(void);
int whelp_spit_m(void); int whelp_spit_dm(void); int whelp_spit_ms(void); int whelp_spit_lead_pct(void); int whelp_spit_wide_dm(void); int whelp_spit_damage(void);
int duck_hit_cap(void); int duck_bow_ms(void); int duck_xp(int); int duck_flow(void); int duck_packs(void); int duck_blade(int);

#define RAD 0.0174533f
#define WIDE 3.7f        /* you cannot stand nearer his middle than this */

static float len2(float x, float z) { return sqrtf(x * x + z * z); }
static float wrap(float a) { while (a > 180.0f) a -= 360.0f; while (a < -180.0f) a += 360.0f; return a; }
static float toward(float v, float to, float step) { float d = wrap(to - v); return wrap(v + (d > step ? step : d < -step ? -step : d)); }
static int until(unsigned t, unsigned now_ms) { return (int)(t - now_ms); }
static unsigned h32(unsigned v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }
static float rnd(const BigoRun *r, unsigned salt, unsigned now_ms) { return (float)(h32(r->seed * 31u ^ salt * 2654435761u ^ now_ms) & 0xffffu) / 65535.0f; }

const char *bigo_duck_name(void) { return "THE DUCK"; }
const char *bigo_blade_name(int b) { static const char *const N[BIGO_BLADES] = { "KATANA", "MASAMUNE", "MURAMASA", "MIKAZUKI" }; return N[b > 0 && b < BIGO_BLADES ? b : 0]; }
const char *bigo_blade_line(int b) {
    static const char *const N[BIGO_BLADES] = { "", "IT GIVES BACK WHAT IT TAKES", "IT DOES NOT GO BACK WITHOUT BLOOD", "ON THE BEAT, THE MOON GOES WITH IT" };
    return N[b > 0 && b < BIGO_BLADES ? b : 0];
}
int bigo_duck_fighting(const BigoDuck *d) { return d->state == BIGO_DUCK_FIGHT; }
int bigo_duck_eggs(const BigoDuck *d) { int n = 0; for (int k = 0; k < BIGO_EGGS_MAX; k++) n += d->eggs[k].state != BIGO_EGG_NONE; return n; }
int bigo_duck_whelps(const BigoDuck *d) { int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += d->whelp[i] == 1; return n; }

/* what he says, once each a run */
enum { SAID_EGG = 1, SAID_QUACK = 2, SAID_HATCH = 4, SAID_GUARD = 8 };
static void say(BigoRun *r, int once, const char *line, unsigned now_ms) {
    if (once && r->duck.said & once) return;
    r->duck.said |= once;
    bigo_run_toast(r, now_ms, line);
}
static void act(BigoDuck *d, int what, unsigned now_ms, int ms) { d->act = what; d->act_ms = now_ms; d->act_end_ms = now_ms + (unsigned)ms; }

/* ---- the ground, and ways over it --------------------------------------------------------------------------------------------- */
static float ground(const BigoCity *c, float x, float z, float y) { float deck; return c && c->built ? (bigo_highway_deck(c, x, z, &deck) && y > deck - 9.0f ? deck : bigo_city_ground_y(c, x, z)) : y; }
static int street(const BigoCity *c, float x, float z) { float y; return !c || !c->built || bigo_city_street_y(c, x, z, &y); }
static int blocked(float x, float y, float z, float deg, float m) {
    static PlayerState eye;                /* the probe wants a body to look out of */
    eye.x = x; eye.y = y; eye.z = z;
    return witness_ai_wall_ahead(&eye, deg, m);
}
/* one step towards (tx, tz), by the street and round what is in the way. 1 = there */
static int walk_to(BigoDuck *d, const BigoCity *city, float tx, float tz, float step, unsigned now_ms) {
    static const float turn[7] = { 0, 28, 52, 78, 104, 130, 160 };
    float dx = tx - d->x, dz = tz - d->z, far_m = len2(dx, dz), wx, wz;
    if (far_m < 2.0f) return 1;
    if (now_ms >= d->look_ms) {
        d->look_ms = now_ms + 140u;
        if (city && city->built && bigo_city_route(city, d->x, d->y, d->z, tx, 1e9f, tz, &wx, &wz) && len2(wx - d->x, wz - d->z) > 3.0f) { dx = wx - d->x; dz = wz - d->z; }
        float want = atan2f(dx, dz) / RAD, probe = far_m < 9.0f ? far_m : 9.0f;
        d->head = want;
        for (int t = 0; t < 7; t++) {
            if (!blocked(d->x, d->y, d->z, want + turn[t] * (float)(d->side ? d->side : 1), probe)) { d->head = want + turn[t] * (float)(d->side ? d->side : 1); break; }
            if (t && !blocked(d->x, d->y, d->z, want - turn[t] * (float)(d->side ? d->side : 1), probe)) { d->head = want - turn[t] * (float)(d->side ? d->side : 1); break; }
        }
    }
    if (blocked(d->x, d->y, d->z, d->head, 4.0f + step)) { d->look_ms = now_ms; return 0; }
    d->x += sinf(d->head * RAD) * step; d->z += cosf(d->head * RAD) * step;
    return 0;
}

/* ---- eggs ------------------------------------------------------------------------------------------------------------------------ */
void bigo_duck_egg_at(const BigoEgg *e, unsigned now_ms, float *x, float *y, float *z) {
    *x = e->x; *y = e->y; *z = e->z;
    if (e->state != BIGO_EGG_FLIES || e->end_ms <= e->at_ms) return;
    float u = (float)(now_ms - e->at_ms) / (float)(e->end_ms - e->at_ms), s;
    u = u < 0 ? 0 : u > 1 ? 1 : u; s = u * u * (3.0f - 2.0f * u);
    float far_m = len2(e->x - e->x0, e->z - e->z0);
    *x = e->x0 + (e->x - e->x0) * s; *z = e->z0 + (e->z - e->z0) * s; *y = e->y0 + (e->y - e->y0) * s + sinf(3.14159f * u) * (7.0f + far_m * 0.12f);
}
static BigoEgg *egg_free(BigoDuck *d) { for (int k = 0; k < BIGO_EGGS_MAX; k++) if (d->eggs[k].state == BIGO_EGG_NONE) return &d->eggs[k]; return NULL; }
static int crowded(const BigoDuck *d, float x, float z) { for (int k = 0; k < BIGO_EGGS_MAX; k++) if (d->eggs[k].state && len2(d->eggs[k].x - x, d->eggs[k].z - z) < 4.6f) return 1; return 0; }
/* one more, at (x, z) or as near it as there is room. fly_ms: it gets there through the air */
static int egg_put(BigoRun *r, const BigoCity *city, float x, float z, int fly_ms, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    BigoEgg *e = bigo_duck_eggs(d) < duck_egg_most() ? egg_free(d) : NULL;
    if (!e) return 0;
    for (int t = 0; t < 14; t++) {
        float a = (float)t * 2.39996f, m = 1.9f * sqrtf((float)t) * 1.35f, px = x + sinf(a) * m, pz = z + cosf(a) * m;
        if (!street(city, px, pz) || crowded(d, px, pz)) continue;
        memset(e, 0, sizeof *e);
        e->x0 = d->x; e->y0 = d->y + 6.0f; e->z0 = d->z;
        e->x = px; e->z = pz; e->y = ground(city, px, pz, d->y);
        e->hp = duck_egg_hp(); e->at_ms = now_ms; e->black = duck_egg_black(d->laid);
        e->state = fly_ms > 0 ? BIGO_EGG_FLIES : BIGO_EGG_SITS; e->end_ms = now_ms + (unsigned)(fly_ms > 0 ? fly_ms : duck_egg_cold_ms());
        d->laid++;
        return 1;
    }
    return 0;
}
int bigo_duck_egg_ray(const BigoDuck *d, unsigned now_ms, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist) {
    int hit = 0; float best = max_dist;
    for (int k = 0; k < BIGO_EGGS_MAX; k++) {
        const BigoEgg *e = &d->eggs[k];
        float x, y, z;
        if (!e->state) continue;
        bigo_duck_egg_at(e, now_ms, &x, &y, &z);
        for (int b = 0; b < 2; b++) {      /* two balls, the lower one wider: an egg 3.4 tall */
            float cy = y + (b ? 2.35f : 1.3f), rad = b ? 1.05f : 1.45f, px = x - ox, py = cy - oy, pz = z - oz, along = px * dx + py * dy + pz * dz;
            float off2 = px * px + py * py + pz * pz - along * along;
            if (along < 0 || off2 > rad * rad) continue;
            float at = along - sqrtf(rad * rad - off2);
            if (at < 0) at = 0;
            if (at < best) { best = at; hit = k + 1; }
        }
    }
    if (hit && dist) *dist = best;
    return hit;
}
static void egg_break(BigoRun *r, BigoEgg *e, int weapon, unsigned now_ms) {
    float x, y, z; bigo_duck_egg_at(e, now_ms, &x, &y, &z);
    e->state = BIGO_EGG_NONE;
    r->duck.broken++;
    if (e->black && weapon > -2) bigo_counsel_egg(r, weapon, x, y, z, now_ms);
    bigo_run_fx(r, BIGO_FX_SPLAT, x, y, z, 0, 0, 0, 3.0f, now_ms, 900u);
}
void bigo_duck_hit_egg(BigoRun *r, int n, int amount, int weapon, unsigned now_ms) {
    if (n < 1 || n > BIGO_EGGS_MAX || !r->duck.eggs[n - 1].state || amount <= 0) return;
    BigoEgg *e = &r->duck.eggs[n - 1];
    e->hp = duck_egg_hp_left(e->hp, amount);
    if (e->hp <= 0) egg_break(r, e, weapon, now_ms);
}
void bigo_duck_splash(BigoRun *r, float x, float y, float z, float radius, int amount, unsigned now_ms) {
    for (int k = 0; k < BIGO_EGGS_MAX; k++) {
        float ex, ey, ez;
        if (!r->duck.eggs[k].state) continue;
        bigo_duck_egg_at(&r->duck.eggs[k], now_ms, &ex, &ey, &ez);
        float dx = ex - x, dy = ey + 1.5f - y, dz = ez - z;
        if (dx * dx + dy * dy + dz * dz < (radius + 1.4f) * (radius + 1.4f)) bigo_duck_hit_egg(r, k + 1, amount, -1, now_ms);
    }
}

/* a seat for one more body: a free one, or the furthest of the wild ones gives up his */
static void make_room(BigoRun *r, ServerState *s) {
    int at = 0; float best = 45.0f * 45.0f;
    for (int i = 1; i < MAX_CLIENTS; i++) if (!s->players[i].active) return;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        float dx = s->players[i].x - s->players[0].x, dz = s->players[i].z - s->players[0].z;
        if (bigo_run_target_kind(s, i) == 1 && !r->duck.whelp[i] && !witness_ai_zombie_owner(i) && dx * dx + dz * dz > best) { best = dx * dx + dz * dz; at = i; }
    }
    if (at) { witness_ai_despawn_body(s, at); r->alive[at] = 0; }
}
static int hatch(BigoRun *r, ServerState *s, BigoEgg *e, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    if (bigo_duck_whelps(d) >= whelp_most()) return 0;
    make_room(r, s);
    int slot = witness_ai_spawn_zombie(s, e->x, e->y + 0.3f, e->z, now_ms);
    if (slot <= 0) return 0;
    witness_ai_set_zombie_strain(s, slot, 0);
    s->players[slot].health = whelp_hp(bigo_run_secs(r, now_ms));
    s->players[slot].body_scale = (float)whelp_size_pct() * 0.01f;
    s->players[slot].yaw = rnd(r, (unsigned)slot, now_ms) * 360.0f;
    d->whelp[slot] = 1; d->breath_ms[slot] = now_ms + 900u + (unsigned)(rnd(r, 7u, now_ms) * 1500.0f);
    d->b_fear_ms[slot] = 0;
    r->alive[slot] = 1; r->kind[slot] = 1; r->strain_of[slot] = 0;
    d->hatched++;
    bigo_run_fx(r, BIGO_FX_SPLAT, e->x, e->y, e->z, 1, 0, 0, 3.6f, now_ms, 900u);
    say(r, SAID_HATCH, "A DRAGON. SOMEBODY WAS NOT WATCHING THEIR STEP", now_ms);
    return 1;
}
static void tread(BigoRun *r, float x, float y, float z, unsigned now_ms) {
    float reach = (float)duck_egg_tread_dm() * 0.1f;
    for (int k = 0; k < BIGO_EGGS_MAX; k++) {
        BigoEgg *e = &r->duck.eggs[k];
        if (e->state != BIGO_EGG_SITS || len2(e->x - x, e->z - z) > reach || fabsf(e->y - y) > 4.0f) continue;
        e->state = BIGO_EGG_CRACKS; e->at_ms = now_ms; e->end_ms = now_ms + (unsigned)duck_egg_crack_ms();
    }
}
static void eggs_tick(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    const PlayerState *h = &s->players[0];
    for (int k = 0; k < BIGO_EGGS_MAX; k++) {
        BigoEgg *e = &d->eggs[k];
        if (!e->state || until(e->end_ms, now_ms) > 0) continue;
        if (e->state == BIGO_EGG_FLIES) { e->state = BIGO_EGG_SITS; e->at_ms = now_ms; e->end_ms = now_ms + (unsigned)duck_egg_cold_ms(); }
        else if (e->state == BIGO_EGG_CRACKS) { if (hatch(r, s, e, now_ms)) e->state = BIGO_EGG_NONE; else e->end_ms = now_ms + 400u; }
        else e->state = BIGO_EGG_NONE;     /* nobody came */
    }
    if (h->state != STATE_DEAD && !h->in_vehicle) tread(r, h->x, h->y, h->z, now_ms);
    if (h->in_vehicle) {                   /* wheels */
        float reach = 4.5f;
        for (int k = 0; k < BIGO_EGGS_MAX; k++) if (d->eggs[k].state == BIGO_EGG_SITS && len2(d->eggs[k].x - h->x, d->eggs[k].z - h->z) < reach) tread(r, d->eggs[k].x, d->eggs[k].y, d->eggs[k].z, now_ms);
    }
}

/* ---- fear ------------------------------------------------------------------------------------------------------------------------------- */
/* which way somebody standing at (x, z) runs: from him, and a little towards an egg */
static void run_from(const BigoRun *r, float x, float z, float jitter, float *dx, float *dz) {
    const BigoDuck *d = &r->duck;
    float away = atan2f(x - d->x, z - d->z) / RAD + jitter, best = 1e9f; int bend = 0;
    for (int k = 0; k < BIGO_EGGS_MAX; k++) {
        const BigoEgg *e = &d->eggs[k];
        if (e->state != BIGO_EGG_SITS) continue;
        float ex = e->x - x, ez = e->z - z, m = len2(ex, ez), off = wrap(atan2f(ex, ez) / RAD - away);
        if (m < 3.0f || m + fabsf(off) * 0.4f >= best) continue;
        int b = duck_fear_bend((int)off, (int)m);
        if (!b && fabsf(off) > 1.0f) continue;
        best = m + fabsf(off) * 0.4f; bend = b;
    }
    away += (float)bend;
    *dx = sinf(away * RAD); *dz = cosf(away * RAD);
}
int bigo_duck_fear_pad(const BigoDuck *d, unsigned now_ms, float yaw, float *fwd, float *str) {
    if (!d->fear_until_ms || until(d->fear_until_ms, now_ms) <= 0) return 0;
    float a = -yaw * RAD, fx = sinf(a), fz = -cosf(a), rx = cosf(a), rz = sinf(a);     /* the way the view looks, and its right */
    float lean = (float)duck_fear_lean_pct() * 0.01f, pace = (float)duck_fear_speed_pct() * 0.01f;
    float wx = d->fear_dx + (fx * *fwd + rx * *str) * lean, wz = d->fear_dz + (fz * *fwd + rz * *str) * lean, l = len2(wx, wz);
    if (l < 0.25f) { wx = d->fear_dx; wz = d->fear_dz; l = 1; }                        /* you cannot stand your ground */
    wx = wx / l * pace; wz = wz / l * pace;
    *fwd = wx * fx + wz * fz; *str = wx * rx + wz * rz;
    return 1;
}
static void quack(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    PlayerState *h = &s->players[0];
    float reach = (float)duck_quack_m();
    unsigned them = now_ms + (unsigned)duck_horde_fear_ms();
    d->quacks++; d->quacked_ms = now_ms;
    bigo_run_fx(r, BIGO_FX_QUACK, d->x, d->y + 8.0f, d->z, d->x, d->y, d->z, reach, now_ms, 700u);
    if (h->state != STATE_DEAD && len2(h->x - d->x, h->z - d->z) < reach && fabsf(h->y - d->y) < 45.0f) {
        float a = atan2f(d->x - h->x, d->z - h->z), fx = -sinf(h->yaw * RAD), fz = -cosf(h->yaw * RAD);
        int up = h->current_weapon == WPN_KATANA && h->sword.phase == SWORD_GUARD && h->sword.t * 16 <= duck_parry_ms() && fx * sinf(a) + fz * cosf(a) > 0.35f;
        if (up) { d->resisted++; d->resist_ms = now_ms; bigo_run_toast(r, now_ms, "THE QUACK GOES PAST YOU"); }
        else if (until(r->will_until_ms, now_ms) > 0 && r->will_until_ms) { d->resisted++; d->resist_ms = now_ms; }     /* Unbreakable Will */
        else {
            if (h->in_vehicle) {           /* out of the car: you do not drive like that */
                for (int k = 0; k < MAX_BUGGIES; k++) if (s->buggies[k].active && s->buggies[k].occupant_player_id == 0) s->buggies[k].occupant_player_id = -1;
                h->in_vehicle = 0; h->vehicle_type = VEH_NONE;
                h->x += cosf(h->yaw * RAD) * 5.0f; h->z -= sinf(h->yaw * RAD) * 5.0f;
            }
            run_from(r, h->x, h->z, 0.0f, &d->fear_dx, &d->fear_dz);
            d->fear_until_ms = now_ms + (unsigned)duck_fear_ms(d->phase);
            d->pull_until_ms = 0;
        }
    }
    for (int i = 1; i < MAX_CLIENTS; i++) {   /* the city's, and the scientists' */
        PlayerState *p = &s->players[i];
        if (bigo_run_target_kind(s, i) != 1 || len2(p->x - d->x, p->z - d->z) > reach) continue;
        run_from(r, p->x, p->z, (rnd(r, (unsigned)i, now_ms) - 0.5f) * 50.0f, &d->b_dx[i], &d->b_dz[i]);
        d->b_fear_ms[i] = them - (unsigned)(rnd(r, (unsigned)i * 3u, now_ms) * 900.0f);
    }
    for (int k = 0; k < BIGO_CLONES_MAX; k++) {   /* and yours */
        BigoClone *c = &r->clones[k];
        if (!c->active || len2(c->x - d->x, c->z - d->z) > reach) continue;
        run_from(r, c->x, c->z, (rnd(r, 900u + (unsigned)k, now_ms) - 0.5f) * 50.0f, &d->c_dx[k], &d->c_dz[k]);
        d->c_fear_ms[k] = them - (unsigned)(rnd(r, 700u + (unsigned)k, now_ms) * 900.0f);
        c->target = -1;
    }
    say(r, SAID_QUACK, "BOTH HORDES RUN. SO DO YOU. LEAN AWAY FROM THE EGGS", now_ms);
}
/* the ones who are running. A zombie is held where its own wits are concerned, and its body is sent off */
static void horde_runs(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &s->players[i];
        if (!d->b_fear_ms[i]) continue;
        if (until(d->b_fear_ms[i], now_ms) <= 0 || bigo_run_target_kind(s, i) != 1 || until(r->z_down_ms[i], now_ms) > 0) { d->b_fear_ms[i] = 0; continue; }
        witness_ai_hold(i, now_ms + 90u);
        p->vx = d->b_dx[i] * 0.66f; p->vz = d->b_dz[i] * 0.66f;
        p->yaw = atan2f(d->b_dx[i], d->b_dz[i]) / RAD;
        tread(r, p->x, p->y, p->z, now_ms);
    }
}
/* clone k of yours (bigo_run.c's clones_tick): 1 = it is running, and this moved it */
int bigo_duck_drives(BigoRun *r, const BigoCity *city, int k, unsigned now_ms, float dt) {
    BigoDuck *d = &r->duck;
    BigoClone *c = &r->clones[k];
    if (!d->c_fear_ms[k]) return 0;
    if (until(d->c_fear_ms[k], now_ms) <= 0) { d->c_fear_ms[k] = 0; return 0; }
    float deg = atan2f(d->c_dx[k], d->c_dz[k]) / RAD, step = 36.0f * dt, y;
    for (int t = 0; t < 5; t++) {
        float q = deg + (t & 1 ? 1.0f : -1.0f) * (float)((t + 1) / 2) * 50.0f;
        if (blocked(c->x, c->y, c->z, q, 2.0f + step)) continue;
        c->x += sinf(q * RAD) * step; c->z += cosf(q * RAD) * step; c->yaw = q;
        if (t) { d->c_dx[k] = sinf(q * RAD); d->c_dz[k] = cosf(q * RAD); }      /* along the wall, then */
        break;
    }
    c->going = 1; c->think_ms = 0;
    if (city && bigo_city_floor_y(city, c->x, c->z, c->y, &y)) c->y = y;
    tread(r, c->x, c->y, c->z, now_ms);
    return 1;
}

/* ---- the babies ----------------------------------------------------------------------------------------------------------------------------- */
static void spit(BigoDuck *d, const PlayerState *p, const PlayerState *h, float fx, float fz, unsigned now_ms) {
    for (int k = 0; k < BIGO_SPITS_MAX; k++) {
        BigoSpit *b = &d->spits[k];
        if (b->on) continue;
        float v = (float)whelp_spit_dm() * 0.1f, dx = h->x - p->x, dz = h->z - p->z, lead = (float)whelp_spit_lead_pct() * 0.01f * len2(dx, dz) / v * 62.5f;
        if (!h->in_vehicle) { dx += h->vx * lead; dz += h->vz * lead; }
        float dy = h->y - p->y, l = sqrtf(dx * dx + dy * dy + dz * dz) + 0.01f;
        *b = (BigoSpit){ 1, p->x + fx * 1.8f, p->y + 3.2f, p->z + fz * 1.8f, dx / l * v, dy / l * v, dz / l * v, now_ms + (unsigned)whelp_spit_ms(), p->id };
        d->spat++;
        return;
    }
}
static void spits_tick(BigoRun *r, ServerState *s, unsigned now_ms, float dt) {
    BigoDuck *d = &r->duck;
    PlayerState *h = &s->players[0];
    float wide = (float)whelp_spit_wide_dm() * 0.1f;
    for (int k = 0; k < BIGO_SPITS_MAX; k++) {
        BigoSpit *b = &d->spits[k];
        if (!b->on) continue;
        float v = len2(b->vx, b->vz), dx = h->x - b->x, dz = h->z - b->z;
        int done = until(b->end_ms, now_ms) <= 0 || (v > 0.1f && blocked(b->x, b->y - 2.6f, b->z, atan2f(b->vx, b->vz) / RAD, v * dt + 0.6f));
        b->x += b->vx * dt; b->y += b->vy * dt; b->z += b->vz * dt;
        if (!done && h->state != STATE_DEAD && len2(dx, dz) < wide + (h->in_vehicle ? 2.0f : 0.0f) && b->y > h->y - 0.8f && b->y < h->y + 4.4f) {
            done = 1;
            if (!h->in_vehicle && !(until(r->will_until_ms, now_ms) > 0 && r->will_until_ms) && !witness_ai_guard_keeps(s, b->by, whelp_spit_damage(), now_ms)) {
                witness_ai_hurt_hero(s, whelp_spit_damage(), b->vx, b->vz, now_ms);
                r->duck_hit_ms = now_ms; d->burnt++;
            }
        }
        for (int q = 0; q < BIGO_CLONES_MAX && !done; q++) {
            BigoClone *c = &r->clones[q];
            if (c->active && len2(c->x - b->x, c->z - b->z) < wide && fabsf(b->y - c->y - 3.0f) < 4.5f) { done = 1; c->hp -= whelp_spit_damage() * 2; }
        }
        if (done) { b->on = 0; bigo_run_fx(r, BIGO_FX_SPLAT, b->x, b->y - 1.0f, b->z, 3, 0, 0, 2.2f, now_ms, 420u); }
    }
}
static void whelps_tick(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    PlayerState *h = &s->players[0];
    float reach = (float)whelp_breath_m();
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &s->players[i];
        if (!d->whelp[i]) continue;
        if (!p->active || witness_ai_role_for_player(i) != WITNESS_AI_ROLE_ZOMBIE) { d->whelp[i] = 0; continue; }
        if (p->state == STATE_DEAD || p->health <= 0) { d->whelp[i] = 2; continue; }      /* it lies there, a dragon still */
        if (d->whelp[i] == 2) { d->whelp[i] = 0; continue; }                               /* its slot is somebody else's now */
        float dx = h->x - p->x, dz = h->z - p->z, m = len2(dx, dz);
        if (d->b_fear_ms[i]) continue;
        if (until(d->breath_ms[i], now_ms) > whelp_breath_wind_ms()) {
            if (m < (float)whelp_stand_dm() * 0.1f && fabsf(h->y - p->y) < 7.0f && until(r->z_down_ms[i], now_ms) <= 0) {      /* close enough: it backs off, facing you, each a little to its own side */
                float side = i % 3 == 0 ? 0.0f : i % 3 == 1 ? 0.5f : -0.5f, l = m + 0.01f;
                witness_ai_hold(i, now_ms + 60u);
                p->vx = (-dx + dz * side) / l * 0.30f; p->vz = (-dz - dx * side) / l * 0.30f; p->yaw = atan2f(dx, dz) / RAD;
            }
            continue;
        }
        if (until(d->breath_ms[i], now_ms) > 0) {          /* its throat is lit */
            if (m > (float)whelp_spit_m() || h->state == STATE_DEAD || (m <= reach && fabsf(h->y - p->y) > 7.0f) || (m > reach && blocked(p->x, p->y, p->z, atan2f(dx, dz) / RAD, m - 2.0f))) { d->breath_ms[i] = now_ms + (unsigned)whelp_breath_wind_ms() + 150u; continue; }
            witness_ai_hold(i, d->breath_ms[i]);
            p->yaw = atan2f(dx, dz) / RAD;
            continue;
        }
        float a = p->yaw * RAD, fx = sinf(a), fz = cosf(a);
        d->breath_ms[i] = now_ms + (unsigned)whelp_breath_gap_ms() + (unsigned)(rnd(r, (unsigned)i, now_ms) * 900.0f);
        if (m > reach) { spit(d, p, h, fx, fz, now_ms); continue; }
        bigo_run_fx(r, BIGO_FX_FIRE, p->x + fx * 1.8f, p->y + 3.0f, p->z + fz * 1.8f, p->x + fx * reach, p->y + 2.2f, p->z + fz * reach, 3.0f, now_ms, 520u);
        if (m < reach + 1.0f && (dx * fx + dz * fz) > 0.72f * m && !(until(r->will_until_ms, now_ms) > 0 && r->will_until_ms) && !witness_ai_guard_keeps(s, i, whelp_breath_damage(), now_ms)) {
            witness_ai_hurt_hero(s, whelp_breath_damage(), dx, dz, now_ms);
            r->duck_hit_ms = now_ms;
        }
        for (int k = 0; k < BIGO_CLONES_MAX; k++) {
            BigoClone *c = &r->clones[k];
            float cx = c->x - p->x, cz = c->z - p->z, cm = len2(cx, cz);
            if (c->active && cm < reach && (cx * fx + cz * fz) > 0.72f * cm) c->hp -= whelp_breath_damage() * 2;
        }
    }
}

/* ---- what he does ------------------------------------------------------------------------------------------------------------------------------ */
static void hurt_hero(BigoRun *r, ServerState *s, int amount, float ax, float az, float shove, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    float l = len2(ax, az) + 0.01f;
    if (h->state == STATE_DEAD || (until(r->will_until_ms, now_ms) > 0 && r->will_until_ms)) return;
    witness_ai_hurt_hero(s, amount, ax, az, now_ms);
    r->duck_hit_ms = now_ms;
    if (!h->in_vehicle) { h->vx += ax / l * shove; h->vz += az / l * shove; }
}
static int sees(const BigoDuck *d, const PlayerState *h) {
    float dx = h->x - d->x, dz = h->z - d->z, m = len2(dx, dz);
    return m < 1.0f || !blocked(d->x, d->y + (h->y - d->y > 0 ? (h->y - d->y) * 0.5f : 0.0f), d->z, atan2f(dx, dz) / RAD, m - 1.0f);
}
/* a place for him, about this far from you, on that side of you, and with somewhere to walk to */
static int place_near(const ServerState *s, const BigoCity *city, float deg, float m, float *x, float *z) {
    const PlayerState *h = &s->players[0];
    for (int t = 0; t < 24; t++) {
        float a = (deg + (t & 1 ? 1.0f : -1.0f) * (float)((t % 12 + 1) / 2) * 30.0f) * RAD, q = m * (t < 12 ? 1.0f : 0.62f), px = h->x + sinf(a) * q, pz = h->z + cosf(a) * q;
        if (!street(city, px, pz) || !street(city, px + 4, pz) || !street(city, px - 4, pz) || !street(city, px, pz + 4) || !street(city, px, pz - 4)) continue;
        *x = px; *z = pz;
        return 1;
    }
    return 0;
}
static void put_slot(BigoDuck *d, ServerState *s) {
    PlayerState *p = &s->players[d->slot];
    p->x = d->x; p->y = d->y; p->z = d->z; p->yaw = d->yaw; p->vx = p->vy = p->vz = 0.0f; p->in_fwd = p->in_strafe = 0.0f; p->on_ground = 1;
    p->body_scale = (float)duck_size_pct() * 0.01f; p->pitch = 0;
}
static void leave_slot(BigoRun *r, ServerState *s) {
    BigoDuck *d = &r->duck;
    if (d->slot > 0) { r->alive[d->slot] = 0; r->kind[d->slot] = 0; witness_ai_despawn_body(s, d->slot); d->slot = 0; }
}
static void smoke(BigoRun *r, float x, float y, float z, unsigned now_ms) { BigoDuck *d = &r->duck; d->smoke_x = x; d->smoke_y = y; d->smoke_z = z; d->smoke_ms = now_ms ? now_ms : 1u; }

static int arrive(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    const PlayerState *h = &s->players[0];
    float x, z, ahead = atan2f(-sinf(h->yaw * RAD), -cosf(h->yaw * RAD)) / RAD;       /* where you are looking */
    if (!place_near(s, city, ahead, (float)duck_arrive_m(), &x, &z)) return 0;
    make_room(r, s);
    int slot = witness_ai_spawn_duck(s, x, ground(city, x, z, h->y), z);
    if (slot <= 0) return 0;
    d->slot = slot; d->x = x; d->z = z; d->y = ground(city, x, z, h->y);
    d->yaw = atan2f(h->x - x, h->z - z) / RAD; d->head = d->yaw; d->side = r->seed & 1u ? 1 : -1;
    d->max_hp = d->hp = d->last_hp = duck_hp(bigo_run_secs(r, now_ms));
    s->players[slot].health = d->hp;
    d->state = BIGO_DUCK_FIGHT; d->state_ms = now_ms; act(d, BIGO_DUCK_WALK, now_ms, 0);
    d->lay_ms = now_ms + 3200u; d->peck_ms = now_ms; d->yank_ms = now_ms + 6500u; d->quack_ms = now_ms + (unsigned)duck_quack_first_ms(); d->lift_ms = now_ms;
    d->lost_ms = d->stuck_ms = now_ms; d->stuck_x = x; d->stuck_z = z;
    r->alive[slot] = 1; r->kind[slot] = 7;
    put_slot(d, s);
    bigo_run_toast(r, now_ms, "THE DUCK: YOU'RE NOT GOING TO ASK HOW I GOT OUT HERE");
    return 1;
}
static void enough(BigoRun *r, ServerState *s, unsigned now_ms) {   /* he straightens his tie */
    BigoDuck *d = &r->duck;
    d->state = BIGO_DUCK_BOW; d->state_ms = d->dead_ms = now_ms; d->hp = 0; d->killed++;
    d->fear_until_ms = d->pull_until_ms = 0;
    for (int k = 0; k < BIGO_EGGS_MAX; k++) if (d->eggs[k].state) { egg_break(r, &d->eggs[k], -2, now_ms); d->broken--; }      /* (they go with him: nobody broke them) */
    for (int i = 1; i < MAX_CLIENTS; i++) if (d->whelp[i] == 1) {   /* they go with him */
        bigo_run_fx(r, BIGO_FX_SPLAT, s->players[i].x, s->players[i].y, s->players[i].z, 2, 0, 0, 3.0f, now_ms, 700u);
        witness_ai_despawn_body(s, i); r->alive[i] = 0; d->whelp[i] = 0;
    }
    memset(d->spits, 0, sizeof d->spits);
    memset(d->b_fear_ms, 0, sizeof d->b_fear_ms); memset(d->c_fear_ms, 0, sizeof d->c_fear_ms);
    leave_slot(r, s);
    r->kills++;
    bigo_run_toast(r, now_ms, "THE DUCK: FAIR");
}
/* STORY: you are dead, or he is wanted again (bigo_counsel.c). He, his eggs and his young are not there, and he comes the next time there is a
   crowd, but not before rest_ms. What he has already given is not taken back */
void bigo_duck_again(BigoRun *r, ServerState *s, unsigned rest_ms) {
    BigoDuck *d = &r->duck; int killed = d->killed;
    for (int i = 1; i < MAX_CLIENTS; i++) if (d->whelp[i]) { witness_ai_despawn_body(s, i); r->alive[i] = 0; }
    if (d->slot) leave_slot(r, s);
    memset(d, 0, sizeof *d); d->killed = killed; d->rest_ms = rest_ms ? rest_ms : 1u;
}
static void pays(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    const PlayerState *h = &s->players[0];
    smoke(r, d->x, d->y, d->z, now_ms);
    d->state = BIGO_DUCK_GONE; d->state_ms = now_ms;
    d->blade = duck_blade((int)(h32(r->seed ^ 0xD0Cu ^ (unsigned)r->kills) & 0xffffffu));
    d->chair_x = d->x; d->chair_z = d->z; d->chair_y = d->y;
    float a0 = atan2f(h->x - d->x, h->z - d->z);
    for (int k = 0; k < duck_packs(); k++) {
        float a = a0 + ((float)k - (float)(duck_packs() - 1) * 0.5f) * 0.7f, x = d->x + sinf(a) * 9.0f, z = d->z + cosf(a) * 9.0f;
        shield_packs_drop(x, ground(city, x, z, d->y) + 1.0f, z, h->x, h->z);
        r->packs_dropped++;
    }
    bigo_run_toast(r, now_ms, "YOU ARE OWED SOMETHING NOW. IT IS ON THE CHAIR");
}

static void yank(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    PlayerState *h = &s->players[0];
    float fx = d->line_x - d->x, fz = d->line_z - d->z, l = len2(fx, fz) + 0.01f, dx = h->x - d->x, dz = h->z - d->z;
    fx /= l; fz /= l;
    float along = dx * fx + dz * fz, off = fabsf(dx * fz - dz * fx);
    d->yanks++;
    int got = h->state != STATE_DEAD && !h->in_vehicle && along > 0 && along < (float)duck_yank_m() + 4.0f && off < (float)duck_yank_wide_dm() * 0.1f && sees(d, h);
    bigo_run_fx(r, BIGO_FX_YANK, d->x, d->y + 11.0f, d->z, got ? h->x : d->x + fx * (float)duck_yank_m(), got ? h->y + HUMANOID_CHEST : d->y + 2.0f, got ? h->z : d->z + fz * (float)duck_yank_m(), (float)got, now_ms, 450u);
    if (!got) return;
    d->pulled++;
    d->pull_until_ms = now_ms + (unsigned)duck_yank_ms();
    hurt_hero(r, s, duck_yank_damage(), -fx, -fz, 0.0f, now_ms);
}
static void peck(BigoRun *r, ServerState *s, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    PlayerState *h = &s->players[0];
    float reach = (float)duck_peck_m() + 1.5f, fx = sinf(d->yaw * RAD), fz = cosf(d->yaw * RAD), dx = h->x - d->x, dz = h->z - d->z, m = len2(dx, dz);
    d->pecks++;
    bigo_run_fx(r, BIGO_FX_SLAM, d->x + fx * 7.0f, d->y, d->z + fz * 7.0f, 0.8f, 0, 0, 5.0f, now_ms, 350u);
    if (m < reach && dx * fx + dz * fz > 0.3f * m && fabsf(h->y - d->y) < 9.0f) hurt_hero(r, s, duck_peck_damage(d->phase), dx, dz, 1.1f, now_ms);
    for (int k = 0; k < BIGO_CLONES_MAX; k++) {
        BigoClone *c = &r->clones[k];
        float cx = c->x - d->x, cz = c->z - d->z, cm = len2(cx, cz) + 0.01f;
        if (!c->active || cm > reach || cx * fx + cz * fz < 0.3f * cm) continue;
        c->hp -= duck_peck_clone();
        if (c->hp > 0) bigo_throw_floor(r, MAX_CLIENTS + k, cx / cm, cz / cm, 9.0f, now_ms + 800u);
    }
}
/* total telekinesis: every egg there is, and the ones he had about him, into a ring round you */
static void lift(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms) {
    BigoDuck *d = &r->duck;
    const PlayerState *h = &s->players[0];
    int n = 0, at = 0, ms = duck_lift_ms();
    d->lifts++;
    for (int k = 0; k < BIGO_EGGS_MAX; k++) n += d->eggs[k].state == BIGO_EGG_SITS || d->eggs[k].state == BIGO_EGG_FLIES;
    for (; n < duck_lift_least(); n++) if (!egg_put(r, city, d->x, d->z, 100, now_ms)) break;
    for (int k = 0; k < BIGO_EGGS_MAX; k++) {
        BigoEgg *e = &d->eggs[k];
        float x, y, z;
        if (e->state != BIGO_EGG_SITS && e->state != BIGO_EGG_FLIES) continue;
        bigo_duck_egg_at(e, now_ms, &x, &y, &z);
        float a = ((float)at + 0.5f) * 6.2831853f / (float)(n > 0 ? n : 1), m = (float)duck_lift_ring_m(), px = 0, pz = 0;
        at++;
        int ok = 0;
        for (int t = 0; t < 4 && !ok; t++, m -= 3.2f) { px = h->x + sinf(a) * m; pz = h->z + cosf(a) * m; ok = street(city, px, pz); }   /* a wall there: nearer in */
        if (!ok) { px = x; pz = z; }
        e->x0 = x; e->y0 = y; e->z0 = z; e->x = px; e->z = pz; e->y = ground(city, px, pz, d->y);
        e->state = BIGO_EGG_FLIES; e->at_ms = now_ms; e->end_ms = now_ms + (unsigned)ms;
    }
    for (int k = 0; k < BIGO_CLONES_MAX; k++) {   /* and yours go up with them, and come down */
        BigoClone *c = &r->clones[k];
        float cx = c->x - d->x, cz = c->z - d->z, m = len2(cx, cz) + 0.01f;
        if (!c->active || m > (float)duck_quack_m()) continue;
        c->hp -= duck_lift_clone();
        if (c->hp > 0) bigo_throw_floor(r, MAX_CLIENTS + k, cx / m, cz / m, 16.0f, now_ms + (unsigned)ms);
    }
}

static void fight(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt) {
    BigoDuck *d = &r->duck;
    PlayerState *h = &s->players[0], *me = &s->players[d->slot];
    if (!me->active || witness_ai_role_for_player(d->slot) != WITNESS_AI_ROLE_DUCK) { d->slot = 0; d->state = BIGO_DUCK_GONE; return; }   /* a reset */
    if (d->last_hp - me->health > duck_hit_cap()) {                    /* whatever it was (a car, a rocket, all of you at once): not that much at a time */
        me->health = d->last_hp - duck_hit_cap();
        if (me->health > 0) me->state = STATE_ALIVE;
    }
    if (me->state == STATE_DEAD || me->health <= 0) { enough(r, s, now_ms); return; }
    if (me->health < d->last_hp) d->hurt_ms = now_ms;
    d->hp = d->last_hp = me->health;
    if (r->freeze_until_ms && now_ms < r->freeze_until_ms && r->frozen[d->slot]) {   /* ice slows him: his clock runs at a third */
        unsigned hold = (unsigned)(dt * 667.0f);
        d->act_ms += hold; d->act_end_ms += hold; d->quack_ms += hold; d->yank_ms += hold; d->lay_ms += hold; d->lift_ms += hold; d->peck_ms += hold;
        dt *= 0.33f;
    }
    float dx = h->x - d->x, dz = h->z - d->z, m = len2(dx, dz), look = atan2f(dx, dz) / RAD, want = look;
    int ph = duck_phase(d->hp, d->max_hp), you = h->state != STATE_DEAD;
    d->sees = sees(d, h);
    if (m < (float)duck_far_m() && fabsf(h->y - d->y) < 14.0f) d->lost_ms = now_ms;

    if (ph > d->phase && d->act != BIGO_DUCK_SMOKE) {                /* 65, and 30 */
        d->phase = ph;
        for (int k = 0; k < duck_smoke_eggs(ph); k++) egg_put(r, city, d->x + sinf((float)k * 2.1f) * 4.0f, d->z + cosf((float)k * 2.1f) * 4.0f, 0, now_ms);
        smoke(r, d->x, d->y, d->z, now_ms);
        act(d, BIGO_DUCK_SMOKE, now_ms, duck_smoke_ms()); d->gone_down = 0;
        bigo_run_toast(r, now_ms, ph == 1 ? "THE DUCK: THAT PART WASN'T THE PIZZA TALKING" : "THE DUCK: FOR THE RECORD, I AM THE CHOSEN ONE");
        if (ph == 2) d->lift_ms = now_ms + (unsigned)duck_smoke_ms() + 1200u;
    } else if (d->act == BIGO_DUCK_WALK && you && now_ms - d->lost_ms > (unsigned)duck_lost_ms()) {   /* you have got away. You have not */
        smoke(r, d->x, d->y, d->z, now_ms);
        act(d, BIGO_DUCK_SMOKE, now_ms, duck_smoke_ms()); d->gone_down = 0; d->lost_ms = now_ms;
    }

    switch (d->act) {
    case BIGO_DUCK_WALK: {
        float close_by = m;
        for (int k = 0; k < BIGO_CLONES_MAX; k++) if (r->clones[k].active) { float q = len2(r->clones[k].x - d->x, r->clones[k].z - d->z); if (q < close_by) close_by = q; }
        int what = !you ? 0 : duck_choose(d->phase, (int)m, (int)close_by, d->sees, until(d->quack_ms, now_ms), until(d->yank_ms, now_ms), until(d->peck_ms, now_ms), until(d->lay_ms, now_ms), until(d->lift_ms, now_ms), bigo_duck_eggs(d));
        if (what == BIGO_DUCK_LAY) act(d, what, now_ms, duck_lay_ms());
        else if (what == BIGO_DUCK_QUACK) act(d, what, now_ms, duck_quack_wind_ms(d->phase));
        else if (what == BIGO_DUCK_YANK) { act(d, what, now_ms, duck_yank_wind_ms()); d->line_x = h->x; d->line_z = h->z; }
        else if (what == BIGO_DUCK_PECK) act(d, what, now_ms, duck_peck_wind_ms());
        else if (what == BIGO_DUCK_LIFT) { act(d, what, now_ms, duck_lift_ms()); lift(r, s, city, now_ms); }
        if (what) break;
        /* round you, unhurried; from a long way off, to you */
        float a = (atan2f(-dx, -dz) / RAD + (float)(d->side * duck_orbit_deg())) * RAD, orbit = (float)duck_orbit_m(), step = (float)duck_walk_dm() * 0.1f * dt;
        float tx = m > orbit * 1.9f ? h->x : h->x + sinf(a) * orbit, tz = m > orbit * 1.9f ? h->z : h->z + cosf(a) * orbit;
        if (!street(city, tx, tz)) d->side = -d->side;
        walk_to(d, city, tx, tz, step, now_ms);
        if (now_ms - d->stuck_ms > 2500u) {
            if (len2(d->x - d->stuck_x, d->z - d->stuck_z) < 4.0f) d->side = -d->side;
            d->stuck_ms = now_ms; d->stuck_x = d->x; d->stuck_z = d->z;
        }
        want = m < orbit * 1.9f ? look + wrap(d->head - look) * 0.45f : d->head;       /* he keeps an eye on you */
        break; }
    case BIGO_DUCK_LAY:
        want = d->head;
        if (until(d->act_end_ms, now_ms) > 0) break;
        for (int k = 0; k < duck_lay_count(d->phase); k++) {
            if (duck_lay_behind(d->phase, k)) egg_put(r, city, h->x + dx / (m + 0.01f) * (float)duck_lay_behind_m(), h->z + dz / (m + 0.01f) * (float)duck_lay_behind_m(), duck_float_ms(), now_ms);
            else egg_put(r, city, d->x - sinf(d->yaw * RAD) * 4.6f, d->z - cosf(d->yaw * RAD) * 4.6f, 0, now_ms);
        }
        d->lay_ms = now_ms + (unsigned)duck_lay_gap_ms(d->phase);
        say(r, SAID_EGG, "THE DUCK: THEY'RE NOT MINE. I'M MINDING THEM", now_ms);
        act(d, BIGO_DUCK_WALK, now_ms, 0);
        break;
    case BIGO_DUCK_QUACK:
        run_from(r, h->x, h->z, 0.0f, &d->would_dx, &d->would_dz);
        if (until(d->act_end_ms, now_ms) > 0) break;
        quack(r, s, now_ms);
        d->quack_ms = now_ms + (unsigned)duck_quack_gap_ms(d->phase);
        if (until(d->yank_ms, now_ms) < 3500) d->yank_ms = now_ms + 3500u;
        d->side = -d->side;
        act(d, BIGO_DUCK_WALK, now_ms, 0);
        break;
    case BIGO_DUCK_YANK:
        if ((int)(now_ms - d->act_ms) * 100 < duck_yank_wind_ms() * duck_yank_lock_pct()) { d->line_x = h->x; d->line_z = h->z; }
        want = atan2f(d->line_x - d->x, d->line_z - d->z) / RAD;
        if (until(d->act_end_ms, now_ms) > 0) break;
        yank(r, s, now_ms);
        d->yank_ms = now_ms + (unsigned)duck_yank_gap_ms(d->phase);
        act(d, BIGO_DUCK_WALK, now_ms, 0);
        break;
    case BIGO_DUCK_PECK: {
        float best = m; int at = -1;
        for (int k = 0; k < BIGO_CLONES_MAX; k++) if (r->clones[k].active) { float q = len2(r->clones[k].x - d->x, r->clones[k].z - d->z); if (q < best) { best = q; at = k; } }
        if (at >= 0 && m > (float)duck_peck_m()) want = atan2f(r->clones[at].x - d->x, r->clones[at].z - d->z) / RAD;
        if (until(d->act_end_ms, now_ms) > 0) break;
        peck(r, s, now_ms);
        d->peck_ms = now_ms + (unsigned)duck_peck_gap_ms();
        act(d, BIGO_DUCK_WALK, now_ms, 0);
        break; }
    case BIGO_DUCK_LIFT:
        if (until(d->act_end_ms, now_ms) > 0) break;
        d->lift_ms = now_ms + (unsigned)duck_lift_gap_ms();
        d->quack_ms = now_ms + (unsigned)duck_lift_quack_ms();
        if (until(d->yank_ms, now_ms) < 6000) d->yank_ms = now_ms + 6000u;
        act(d, BIGO_DUCK_WALK, now_ms, 0);
        break;
    default: {   /* smoke: half of it going, half of it coming */
        float x, z;
        if (!d->gone_down && (int)(now_ms - d->act_ms) * 2 > duck_smoke_ms()) {
            d->gone_down = 1;
            if (place_near(s, city, m > (float)duck_far_m() ? atan2f(-sinf(h->yaw * RAD), -cosf(h->yaw * RAD)) / RAD : look, (float)duck_smoke_to_m(), &x, &z)) { d->x = x; d->z = z; d->y = ground(city, x, z, h->y); }
            smoke(r, d->x, d->y, d->z, now_ms);
        }
        if (until(d->act_end_ms, now_ms) > 0) break;
        act(d, BIGO_DUCK_WALK, now_ms, 0);
        break; }
    }
    d->yaw = toward(d->yaw, want, (d->act == BIGO_DUCK_WALK ? 120.0f : 230.0f) * dt);
    {   float gy = ground(city, d->x, d->z, d->y), k = dt * 9.0f; d->y += (gy - d->y) * (k > 1 ? 1 : k); }

    /* you, on your way to him */
    if (d->pull_until_ms) {
        if (until(d->pull_until_ms, now_ms) <= 0 || m < (float)duck_yank_to_m() || h->state == STATE_DEAD || h->in_vehicle) { d->pull_until_ms = 0; h->vx *= 0.3f; h->vz *= 0.3f; }
        else { h->vx = -dx / m * 2.3f; h->vz = -dz / m * 2.3f; if (h->y > d->y + 6.0f) h->vy = -0.4f; }
    }
    if (you && !h->in_vehicle && m < WIDE && fabsf(h->y - d->y) < 18.0f) {   /* you go round him */
        float q = m < 0.05f ? 1.0f : m;
        h->x = d->x + (m < 0.05f ? 1.0f : dx / q) * WIDE; h->z = d->z + (m < 0.05f ? 0.0f : dz / q) * WIDE;
    }
    put_slot(d, s);
}

void bigo_duck_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt) {
    BigoDuck *d = &r->duck;
    PlayerState *h = &s->players[0];
    h->sword.legend = (unsigned char)r->legend;
    if (d->state == BIGO_DUCK_NONE) {
        if (duck_comes(bigo_run_horde(r), bigo_counsel_crowd(r), d->came) && (!d->rest_ms || until(d->rest_ms, now_ms) <= 0)) d->due = 1;     /* the first time your horde is full */
        if (!d->due || bigo_rig_fighting(&r->rig) || h->state == STATE_DEAD) return;      /* one at a time */
        d->came = 1; d->state = BIGO_DUCK_COMING; d->state_ms = now_ms;
        bigo_run_toast(r, now_ms, "SOMEBODY IS ABOUT TO ARRIVE, AND WE ARE VERY GLAD");
        return;
    }
    if (d->state == BIGO_DUCK_COMING && (int)(now_ms - d->state_ms) >= duck_warn_ms() && !arrive(r, s, city, now_ms)) d->state_ms += 400u;   /* no street there: try again */
    if (d->state == BIGO_DUCK_FIGHT) fight(r, s, city, now_ms, dt);
    if (d->state == BIGO_DUCK_FIGHT) { horde_runs(r, s, now_ms); eggs_tick(r, s, now_ms); whelps_tick(r, s, now_ms); spits_tick(r, s, now_ms, dt); }
    if (d->state == BIGO_DUCK_BOW) d->yaw = toward(d->yaw, atan2f(h->x - d->x, h->z - d->z) / RAD, 260.0f * dt);      /* to you */
    if (d->state == BIGO_DUCK_BOW && !d->paid && (int)(now_ms - d->state_ms) * 2 >= duck_bow_ms()) {   /* the cards come first: then there is a chair to look at */
        d->paid = 1;
        bigo_run_pay(r, duck_xp(bigo_run_xp_needed(r)), duck_flow());
    }
    if (d->state == BIGO_DUCK_BOW && (int)(now_ms - d->state_ms) >= duck_bow_ms()) pays(r, s, city, now_ms);
    if (d->blade && h->state != STATE_DEAD && len2(h->x - d->chair_x, h->z - d->chair_z) < 4.5f && fabsf(h->y - d->chair_y) < 7.0f && d->state == BIGO_DUCK_GONE) {
        char msg[80];
        r->legend = d->blade; d->blade = 0;
        h->sword.legend = (unsigned char)r->legend; h->current_weapon = WPN_KATANA;
        snprintf(msg, sizeof msg, "%s: %s", bigo_blade_name(r->legend), bigo_blade_line(r->legend));
        bigo_run_toast(r, now_ms, msg);
        bigo_run_fx(r, BIGO_FX_PICKUP, d->chair_x, d->chair_y + 2.0f, d->chair_z, d->chair_x, d->chair_y + 34.0f, d->chair_z, 3.0f, now_ms, 1100u);
    }
}
