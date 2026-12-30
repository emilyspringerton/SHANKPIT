/* bigo_squad.c -- see bigo_squad.h. */
#include "bigo_run.h"
#include "witness_ai.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* PARENA, generated into bigo_squad_rules.c */
int squad_kit(int level, int n); int squad_hp_pct(int kit); int squad_rounds(int kit); int squad_gap_ms(int kit); int squad_rest_ms(int kit, int level); int squad_damage(int kit, int level); int squad_hit_pct(int kit);
int squad_range(int kit); int squad_whole(int kit); int squad_mag(int kit); int squad_reload_ms(int kit); int squad_pace(int kit); int squad_slots(int level); int squad_rushes(int level); int squad_react_ms(int level);
int squad_turn_ms(void); int squad_job(int kit, int empty, int hurt, int sees, int slot, int anyone, int lost, int dist, int his, int rush); int squad_flank_deg(int roll); int squad_flank_u(int kit); int squad_go_ms(void);
int squad_come_u(void); int squad_fan_deg(void); int squad_step_u(void); int squad_near_u(void); int squad_bound_ms(void); int squad_sweep_u(void); int squad_pin_ms(void); int squad_hide_ms(void); int squad_flinch_pct(void);
int squad_flinch_again_ms(void); int squad_rush_ms(void); int squad_rush_rest_ms(void); int squad_lane_cu(void); int squad_nade_first_ms(int level); int squad_nade_gap_ms(int level); int squad_nade_min_u(void); int squad_nade_max_u(void);
int squad_nade_still_ms(void); int squad_nade_still_u(void); int squad_nade_hidden_ms(void); int squad_nade_mates_u(void); int squad_nade_wind_ms(void); int squad_nade_fly_ms(int dist); int squad_nade_fuse_ms(void); int squad_nade_u(void);
int squad_nade_damage(int level); int squad_nade_fall(int out); int squad_nade_wall_pct(void); int squad_nade_off_u(void); int squad_evade_u(void); int squad_evade_ms(void); int squad_say_ms(void); int squad_say_again_ms(void);
int squad_say_gap_ms(void); int squad_aim_ms(void); int squad_aim_lock_ms(void); int squad_aim_rest_ms(void); int squad_aim_off_cu(void); int squad_aim_damage(int level); int squad_shield_deg(void); int squad_shield_takes(int level); int squad_shield_turn(void);

#define RAD 0.0174533f
#define FALL 62.0f          /* how fast a thrown thing comes down */
static SquadFeelFn g_feel = NULL;
void bigo_squad_feel(SquadFeelFn fn) { g_feel = fn; }

static float len2(float x, float z) { return sqrtf(x * x + z * z); }
static int until(unsigned t, unsigned now) { return (int)(t - now); }
static unsigned roll(BigoRun *r, unsigned salt) { unsigned v = r->seed ^ salt ^ (r->last_tick_ms * 2654435761u); v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }

const char *bigo_squad_words(int say) {
    static const char *const W[SAY_COUNT] = { "", "THERE HE IS", "LEFT SIDE", "RIGHT SIDE", "HE IS BEHIND SOMETHING", "FRAG OUT", "CHANGING MAGAZINES", "WE LOST ONE", "I AM HIT", "MOVE UP", "GOING IN", "WHERE DID HE GO", "KEEP HIM THERE",
                                              "GET AWAY FROM IT", "HE IS SILENCED", "THE BIRD IS ON ITS WAY" };
    return say > 0 && say < SAY_COUNT ? W[say] : "";
}
const char *bigo_squad_kit_name(int kit) { static const char *const N[SQUAD_KITS] = { "", "suit", "lead", "pump", "rifle", "ram", "shield", "eye" }; return kit > 0 && kit < SQUAD_KITS ? N[kit] : ""; }
SquadMan *bigo_squad_man(BigoSquad *q, int slot) { for (int k = 0; k < SQUAD_MAX; k++) if (slot > 0 && q->man[k].slot == slot) return &q->man[k]; return NULL; }
int bigo_squad_shielded(const BigoSquad *q, const PlayerState *p, float dx, float dz) {
    if (!p || p->id <= 0 || p->id >= MAX_CLIENTS || q->look[p->id] != SQUAD_SHIELD || p->state == STATE_DEAD) return 0;
    float l = len2(dx, dz); if (l < 0.01f) return 0;
    return -(dx * sinf(p->yaw * RAD) + dz * cosf(p->yaw * RAD)) / l > cosf((float)squad_shield_deg() * RAD);
}

int bigo_squad_ward(BigoSquad *q, PlayerState *p, float dx, float dz, int damage) {
    SquadMan *m; if (damage <= 0 || !bigo_squad_shielded(q, p, dx, dz) || !(m = bigo_squad_man(q, p->id))) return damage;
    q->clangs++; m->shield -= damage;
    if (m->shield > 0) return 0;
    m->kit = SQUAD_RIFLE; q->look[p->id] = SQUAD_RIFLE; m->mag = squad_mag(m->kit); q->broke++;      /* in pieces: from now on he is one of the others */
    return 0;
}

/* ---- the radio: one at a time, and nobody says the same thing twice in a row --------------------------------------------------------------------- */
static void say(BigoSquad *q, SquadMan *m, int what, unsigned now) {
    if (!m || what <= 0 || what >= SAY_COUNT || (q->said_ms[what] && now - q->said_ms[what] < (unsigned)squad_say_again_ms()) || (until(q->radio_ms, now) > 0 && what != SAY_NADE && what != SAY_RUN && what != SAY_SILENCED && what != SAY_DOWN)) return;
    q->said_ms[what] = m->say_ms = now ? now : 1u; m->say = what; q->radio_ms = now + (unsigned)squad_say_gap_ms(); q->said++;
}
static SquadMan *nearest(BigoSquad *q, const ServerState *s, float x, float z, const SquadMan *but) {
    SquadMan *best = NULL; float bd = 1e9f;
    for (int k = 0; k < SQUAD_MAX; k++) { SquadMan *m = &q->man[k]; if (!m->slot || m == but) continue; float d = len2(s->players[m->slot].x - x, s->players[m->slot].z - z); if (d < bd) { bd = d; best = m; } }
    return best;
}

/* ---- where to stand --------------------------------------------------------------------------------------------------------------------------------- */
static int stands(const BigoCity *c, float x, float z, float *y) { if (!c || !c->built) { *y = 0; return 1; } return bigo_city_stand_y(c, x, z, y); }
/* somewhere at `deg` round (hx, hz), `rad` off, or thereabouts: on the street, and with a clear line to it when there is such a place */
static int spot(const BigoCity *c, const PlayerState *mark, float deg, float rad, int line, float *ox, float *oz) {
    static const float TURN[5] = { 0, 15, -15, 32, -32 }, FAR_[3] = { 1.0f, 0.72f, 1.32f }; int have = 0; float y;
    for (int i = 0; i < 15; i++) {
        float a = (deg + TURN[i % 5]) * RAD, m = rad * FAR_[i / 5], x = mark->x + sinf(a) * m, z = mark->z + cosf(a) * m;
        if (!stands(c, x, z, &y)) continue;
        if (!have) { have = 1; *ox = x; *oz = z; if (!line) return 1; }
        PlayerState eye; memset(&eye, 0, sizeof eye); eye.x = x; eye.y = y; eye.z = z; eye.scene_id = mark->scene_id; eye.active = 1;
        if (witness_ai_clear_between(&eye, mark)) { *ox = x; *oz = z; return 1; }
    }
    return have;
}

/* ---- what they throw ------------------------------------------------------------------------------------------------------------------------------ */
/* a step of it: along, down, and off whatever it meets. 1 = it met something */
static int nade_step(SquadNade *g, float dt) {
    float o[3] = { g->x, g->y, g->z }, d[3], t = 1, n[3]; if (g->rests) return 0;
    g->vy -= FALL * dt; d[0] = g->vx * dt; d[1] = g->vy * dt; d[2] = g->vz * dt;
    int met = 0;
    if (g_feel) met = g_feel(o, d, &t, n);
    else if (g->y + d[1] < 0.3f && d[1] < 0) { met = 1; t = (0.3f - g->y) / d[1]; if (t < 0) t = 0; n[0] = n[2] = 0; n[1] = 1; }
    if (!met) { g->x += d[0]; g->y += d[1]; g->z += d[2]; return 0; }
    g->x += d[0] * t + n[0] * 0.25f; g->y += d[1] * t + n[1] * 0.25f; g->z += d[2] * t + n[2] * 0.25f; g->bounces++;
    float into = g->vx * n[0] + g->vy * n[1] + g->vz * n[2];
    g->vx = (g->vx - 1.32f * into * n[0]) * 0.46f; g->vy = (g->vy - 1.32f * into * n[1]) * (n[1] > 0.6f ? 1.0f : 0.6f); g->vz = (g->vz - 1.32f * into * n[2]) * 0.46f;
    if (n[1] > 0.6f && g->vy < 5.0f && len2(g->vx, g->vz) < 9.0f) { g->rests = 1; g->vx = g->vy = g->vz = 0; }
    return 1;
}
static void toss(SquadNade *g, const PlayerState *p, float x, float y, float z, int fly_ms) {
    float dx = x - p->x, dz = z - p->z, l = len2(dx, dz) + 0.01f, t = (float)fly_ms * 0.001f;
    memset(g, 0, sizeof *g);
    g->x = p->x + dx / l * 1.2f; g->y = p->y + HU(6.2f); g->z = p->z + dz / l * 1.2f; g->to_x = x; g->to_y = y; g->to_z = z;
    g->vx = (x - g->x) / t; g->vz = (z - g->z) / t; g->vy = (y - g->y) / t + 0.5f * FALL * t;
}
/* would it come down there? */
static int toss_good(const PlayerState *p, float x, float y, float z, int fly_ms) {
    SquadNade g; toss(&g, p, x, y, z, fly_ms);
    for (int k = 0; k < 60; k++) if (nade_step(&g, 0.04f)) return len2(g.x - x, g.z - z) < (float)squad_nade_off_u() && fabsf(g.y - y) < 7.0f;
    return 0;
}
static void hurt_hero(BigoRun *r, ServerState *s, int amount, float ax, float az, float up, unsigned now) {
    PlayerState *h = &s->players[0]; int car = bigo_cars_driven(s);
    if (h->state == STATE_DEAD || amount <= 0) return;
    if (car >= 0) { s->buggies[car].health -= amount * 2; if (s->buggies[car].health < 0) s->buggies[car].health = 0; }
    if (now < r->will_until_ms) return;
    r->hp_men = 1; r->blade_hurt = 1;      /* (it is The Men's: men_tick reads it) */
    witness_ai_hurt_hero(s, car >= 0 ? amount / 3 : amount, ax, az, now);
    if (up > 0.0f && !h->in_vehicle && h->state != STATE_DEAD) { float l = len2(ax, az) + 0.01f; h->vx += ax / l * up * 0.03f; h->vz += az / l * up * 0.03f; }
}
void bigo_squad_blast(BigoRun *r, ServerState *s, float x, float y, float z, float rad, int damage, unsigned now) {
    PlayerState *h = &s->players[0];
    float dx = h->x - x, dz = h->z - z, dy = h->y + 1.4f - y, d = sqrtf(dx * dx + dz * dz + dy * dy * 0.5f);
    if (d < rad && h->state != STATE_DEAD) {
        int amount = damage * squad_nade_fall((int)(d / rad * 100.0f)) / 100; const float o[3] = { x, y + 0.9f, z }, to[3] = { dx, h->y + (h->crouching || h->cover.on ? HUMANOID_LOW : HUMANOID_CHEST) - y - 0.9f, dz }; float t = 1, n[3];
        if (g_feel && !h->in_vehicle && g_feel(o, to, &t, n) && t < 0.97f) amount = amount * squad_nade_wall_pct() / 100;
        if (amount > 0) { hurt_hero(r, s, amount, dx, dz, 14.0f, now); r->squad.hits++; }
    }
    for (int i = 1; i < MAX_CLIENTS; i++) {      /* it does not ask who is standing there */
        int k = bigo_run_target_kind(s, i); if (k != 1 && k != 3) continue;
        const PlayerState *p = &s->players[i]; float px = p->x - x, pz = p->z - z, pd = len2(px, pz);
        if (pd < rad && fabsf(p->y - y) < 9.0f) witness_ai_npc_hit(s, i, damage * 4 * squad_nade_fall((int)(pd / rad * 100.0f)) / 100, px, pz, now);
    }
    if (r->blast) r->blast(x, y, z, rad * 0.62f, now);      /* (the host's fireball: there are more of these than of cars, and you are often close) */
    bigo_run_fx(r, BIGO_FX_SHELL, x, y, z, x, y + 0.6f, z, rad, now, 420u);
}
static void nades(BigoRun *r, ServerState *s, unsigned now, float dt) {
    BigoSquad *q = &r->squad;
    for (int k = 0; k < SQUAD_NADES; k++) {
        SquadNade *g = &q->nade[k]; if (!g->on) continue;
        for (float left = dt > 0.1f ? 0.1f : dt; left > 0.0005f; left -= 0.016f) nade_step(g, left < 0.016f ? left : 0.016f);
        if (g->bounces) g->on = 2;
        if (until(g->blow_ms, now) > 0) continue;
        g->on = 0; q->blew++;
        bigo_squad_blast(r, s, g->x, g->y, g->z, (float)squad_nade_u(), squad_nade_damage(g->level), now);
    }
}

/* ---- who is here ---------------------------------------------------------------------------------------------------------------------------------- */
static void enlist(BigoRun *r, ServerState *s, int slot, int level, unsigned now) {
    BigoSquad *q = &r->squad; SquadMan *m = NULL; PlayerState *p = &s->players[slot]; WitnessManReport w;
    for (int k = 0; k < SQUAD_MAX && !m; k++) if (!q->man[k].slot) m = &q->man[k];
    if (!m || !witness_ai_man_report(slot, now, &w)) return;
    memset(m, 0, sizeof *m);
    m->slot = slot; m->kit = w.blade ? (level >= 3 ? SQUAD_RIFLE : SQUAD_SUIT) : squad_kit(level, q->came); if (!w.blade) q->came++;
    q->look[slot] = (unsigned char)m->kit;
    m->side = q->came & 1 ? 1 : -1; m->half = q->came >> 1 & 1; m->mag = squad_mag(m->kit); m->bursts = w.bursts; m->shield = squad_shield_takes(level);
    p->health = p->health * squad_hp_pct(m->kit) / 100; m->hp = m->max_hp = p->health;
    m->job = w.blade ? SQUAD_BLADE : SQUAD_NEW; m->job_ms = now; m->last_x = p->x; m->last_z = p->z; m->moved_ms = now;
}
static void roster(BigoRun *r, ServerState *s, int level, unsigned now) {
    BigoSquad *q = &r->squad; q->here = 0;
    for (int k = 0; k < SQUAD_MAX; k++) {
        SquadMan *m = &q->man[k]; if (!m->slot) continue;
        const PlayerState *p = &s->players[m->slot];
        if (bigo_run_target_kind(s, m->slot) == 4 && !p->in_vehicle) { q->here++; continue; }
        int fell = p->active && (p->state == STATE_DEAD || p->health <= 0); float x = p->x, z = p->z;
        memset(m, 0, sizeof *m);
        if (fell) say(q, nearest(q, s, x, z, m), SAY_DOWN, now);
    }
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (!s->players[i].active) q->look[i] = 0;
        if (bigo_run_target_kind(s, i) != 4 || s->players[i].in_vehicle || bigo_squad_man(q, i)) continue;
        if (!q->here) q->came = 0;
        enlist(r, s, i, level, now); if (bigo_squad_man(q, i)) q->here++;
    }
}

/* ---- one of them ---------------------------------------------------------------------------------------------------------------------------------- */
static void job(SquadMan *m, int what, unsigned now) { if (m->job == what) return; m->job = what; m->job_ms = now; m->tries = 0; if (what != SQUAD_AIM) m->aim_ms = 0; }
static void go(SquadMan *m, float x, float z, const PlayerState *p, unsigned now) { m->goal_x = x; m->goal_z = z; m->from_x = p->x; m->from_z = p->z; m->last_x = p->x; m->last_z = p->z; m->moved_ms = now; }
/* one of theirs is between him and the mark */
static int in_the_way(const BigoSquad *q, const ServerState *s, const SquadMan *m, float x, float z) {
    const PlayerState *p = &s->players[m->slot]; float dx = x - p->x, dz = z - p->z, l = len2(dx, dz), w = (float)squad_lane_cu() * 0.01f; if (l < 1.0f) return 0;
    for (int k = 0; k < SQUAD_MAX; k++) {
        const SquadMan *o = &q->man[k]; if (!o->slot || o == m) continue;
        const PlayerState *b = &s->players[o->slot]; float ox = b->x - p->x, oz = b->z - p->z, along = (ox * dx + oz * dz) / l;
        if (along > 1.0f && along < l - 1.0f && fabsf(ox * dz - oz * dx) / l < w && fabsf(b->y - p->y) < 5.0f) return 1;
    }
    return 0;
}
typedef struct { const PlayerState *h; PlayerState mark; int there, blind, anyone, lost, level, waiting; } Known;      /* mark: the hero, where they think he is */

static void goal_round(BigoRun *r, ServerState *s, const BigoCity *city, SquadMan *m, const Known *w, unsigned now) {
    BigoSquad *q = &r->squad; const PlayerState *p = &s->players[m->slot]; float at = atan2f(p->x - w->mark.x, p->z - w->mark.z) / RAD, x, z; int right = 0, left = 0;
    for (int k = 0; k < SQUAD_MAX; k++) if (q->man[k].slot && &q->man[k] != m && q->man[k].job == SQUAD_FLANK) { if (q->man[k].side > 0) right++; else left++; }
    m->side = right > left ? -1 : left > right ? 1 : m->tries ? -m->side : m->side ? m->side : 1; m->tries++;
    float deg = (float)squad_flank_deg((int)(roll(r, (unsigned)m->slot * 77u + 5u) % 100u));
    if (!spot(city, &w->mark, at + deg * (float)m->side, (float)squad_flank_u(m->kit), 1, &x, &z)) { x = w->mark.x; z = w->mark.z; }
    go(m, x, z, p, now);
}
static void goal_near(BigoRun *r, ServerState *s, const BigoCity *city, SquadMan *m, const Known *w, unsigned now) {      /* nearer, on his own side of the street */
    const PlayerState *p = &s->players[m->slot]; float dx = p->x - w->mark.x, dz = p->z - w->mark.z, d = len2(dx, dz), at = atan2f(dx, dz) / RAD, x, z, to = d - (float)squad_step_u(); (void)r;
    if (to < (float)squad_near_u() - 4.0f) to = (float)squad_near_u() - 4.0f;
    if (!spot(city, &w->mark, at + 11.0f * (float)m->side, to, 1, &x, &z)) { x = w->mark.x; z = w->mark.z; }
    go(m, x, z, p, now);
}
static void goal_come(BigoRun *r, ServerState *s, const BigoCity *city, SquadMan *m, int k, const Known *w, unsigned now) {      /* they fan out on their way to you */
    BigoSquad *q = &r->squad; const PlayerState *p = &s->players[m->slot]; float cx = 0, cz = 0, x, z; int n = 0; static const signed char FAN[8] = { 0, 1, -1, 2, -2, 3, -3, 0 };
    for (int i = 0; i < SQUAD_MAX; i++) if (q->man[i].slot) { cx += s->players[q->man[i].slot].x; cz += s->players[q->man[i].slot].z; n++; }
    float at = atan2f(cx / (float)n - w->mark.x, cz / (float)n - w->mark.z) / RAD + (float)(squad_fan_deg() * FAN[k & 7]);
    if (!spot(city, &w->mark, at, (float)squad_come_u(), 0, &x, &z)) { x = w->mark.x; z = w->mark.z; }
    go(m, x, z, p, now);
}
static void goal_sweep(BigoRun *r, ServerState *s, const BigoCity *city, SquadMan *m, const Known *w, unsigned now) {
    const PlayerState *p = &s->players[m->slot]; unsigned v = roll(r, (unsigned)m->slot * 131u + (unsigned)m->tries++); float x, z, rad = 9.0f + (float)squad_sweep_u() * (float)(v % 100u) * 0.01f;
    if (!spot(city, &w->mark, (float)(v >> 8 & 511u) * 0.705f, rad, 0, &x, &z)) { x = w->mark.x; z = w->mark.z; }
    go(m, x, z, p, now);
}

/* what he does next. slots, rushes: how many more may */
static void think(BigoRun *r, ServerState *s, const BigoCity *city, SquadMan *m, int k, const WitnessManReport *is, const Known *w, int *slots, int *rushes, unsigned now) {
    BigoSquad *q = &r->squad; const PlayerState *p = &s->players[m->slot]; int was = m->job, d = (int)len2(p->x - w->mark.x, p->z - w->mark.z);
    int busy = now - m->job_ms < 260u, mine = was == SQUAD_FIGHT || was == SQUAD_PIN, turned = 0;
    if (was == SQUAD_THROW || was == SQUAD_EVADE) return;      /* (it ends by itself) */
    int empty = m->mag <= 0, hurt = until(m->hurt_ms, now) > 0;
    if (was == SQUAD_COVER && (empty || hurt)) return;
    if (was == SQUAD_FLANK || was == SQUAD_BOUND || was == SQUAD_SWEEP || was == SQUAD_COME) {      /* on his way: he gets there first, unless */
        float left = len2(m->goal_x - p->x, m->goal_z - p->z); int there = left < 3.2f, late = now - m->job_ms > (unsigned)squad_go_ms(), stuck = 0;
        if (len2(p->x - m->last_x, p->z - m->last_z) > 2.5f) { m->last_x = p->x; m->last_z = p->z; m->moved_ms = now; } else if (now - m->moved_ms > 1100u) stuck = 1;
        if (was == SQUAD_FLANK) {
            if (there || late || stuck || (is->sees > 500 && now - m->job_ms > 1500u && *slots > 0)) { if (there) q->flanked++; m->flank_ms = now; }
            else if (!empty && !hurt) { if (len2(m->goal_x - w->mark.x, m->goal_z - w->mark.z) > 1.7f * (float)squad_flank_u(m->kit) && now - m->job_ms > 900u) { goal_round(r, s, city, m, w, now); } return; }
        } else if (was == SQUAD_COME) { if (!there && !late && !stuck && !is->sees && !empty && !hurt && d > squad_come_u()) return; }
        else if (was == SQUAD_BOUND) { if (!there && !late && !stuck && !is->sees && !empty && !hurt && now - m->job_ms < (unsigned)squad_bound_ms()) return; }
        else if (!there && !late && !stuck && !is->sees && !w->anyone && !empty && !hurt) return;
        if (stuck) m->tries++;
        busy = 0;
    }
    if (busy && !empty && !hurt) return;
    if (was == SQUAD_FIGHT && q->here > 1 && now - m->turn_ms > (unsigned)(squad_turn_ms() + (w->waiting ? 0 : 1500))) turned = 1;      /* he has had his turn here: he goes somewhere else, and whoever waits for one may have it */
    if (was == SQUAD_RUSH && m->kit != SQUAD_SHIELD && now - m->job_ms > (unsigned)squad_rush_ms()) { m->rush_ms = now + (unsigned)squad_rush_rest_ms(); m->flank_ms = 0; }
    int slot = (mine && !turned) || (*slots > 0 && !turned), rush = until(m->rush_ms, now) <= 0 && (was == SQUAD_RUSH || *rushes > 0);
    int next = squad_job(m->kit, empty, hurt, is->sees > 0, slot, w->anyone, w->lost, d, ((now / (unsigned)squad_bound_ms()) & 1u) == (unsigned)m->half, rush);
    if (next == SQUAD_FLANK && is->sees && !turned && now - m->flank_ms < 2400u && m->flank_ms) next = SQUAD_FIGHT;      /* he has just come round: he stays there, and keeps his head down till there is room */
    if (next == SQUAD_FIGHT && was == SQUAD_RUSH) m->flank_ms = now;
    if ((next == SQUAD_FIGHT || next == SQUAD_PIN) && !mine && *slots > 0) { (*slots)--; m->turn_ms = now; }
    else if (mine && (next != SQUAD_FIGHT && next != SQUAD_PIN)) (*slots)++;
    if (next == SQUAD_RUSH && was != SQUAD_RUSH && m->kit != SQUAD_SHIELD) (*rushes)--;
    if (next == was && next != SQUAD_FLANK && next != SQUAD_BOUND && next != SQUAD_SWEEP && next != SQUAD_COME) return;
    m->job = -1; job(m, next, now);
    switch (next) {
    case SQUAD_FLANK: goal_round(r, s, city, m, w, now); say(q, m, m->side > 0 ? SAY_RIGHT : SAY_LEFT, now); break;
    case SQUAD_BOUND: goal_near(r, s, city, m, w, now); say(q, m, SAY_FORWARD, now); break;
    case SQUAD_SWEEP: goal_sweep(r, s, city, m, w, now); break;
    case SQUAD_COME: goal_come(r, s, city, m, k, w, now); break;
    case SQUAD_COVER: if (hurt) say(q, m, SAY_HIT, now); else say(q, m, SAY_RELOAD, now); break;
    case SQUAD_PIN: q->pinned++; say(q, m, w->h->cover.hidden ? SAY_COVERED : SAY_PIN, now); break;
    case SQUAD_RUSH: if (m->kit != SQUAD_SHIELD) { q->rushed++; say(q, m, SAY_RUSH, now); } break;
    default: break;
    }
}
/* and how: his orders */
static void orders(BigoRun *r, ServerState *s, SquadMan *m, const WitnessManReport *is, const Known *w, int may, unsigned now) {
    BigoSquad *q = &r->squad; WitnessManOrder o; int kit = m->kit, lv = w->level;
    memset(&o, 0, sizeof o);
    o.x = w->mark.x; o.y = w->mark.y + HUMANOID_CHEST; o.z = w->mark.z; o.pace = (float)squad_pace(kit) * 0.01f;
    o.rounds = squad_rounds(kit); o.gap_ms = squad_gap_ms(kit); o.rest_ms = squad_rest_ms(kit, lv); o.damage = squad_damage(kit, lv); o.hit_pct = squad_hit_pct(kit); o.react_ms = squad_react_ms(lv);
    o.range = (float)squad_range(kit); o.whole = (float)squad_whole(kit);
    switch (m->job) {
    case SQUAD_FIGHT: o.what = MAN_FIGHT; o.cover = kit != SQUAD_PUMP && kit != SQUAD_RAM; o.kneel = m->half || kit == SQUAD_RIFLE; o.hold = !may || in_the_way(q, s, m, w->mark.x, w->mark.z); break;
    case SQUAD_PIN: o.what = MAN_PIN; o.x = q->seen_x; o.y = q->seen_y + (w->h->cover.on ? 2.6f : 3.4f); o.z = q->seen_z; o.hold = in_the_way(q, s, m, o.x, o.z); break;
    case SQUAD_RUSH: o.what = MAN_PUSH; if (kit == SQUAD_SHIELD) o.turn = (float)squad_shield_turn(); o.hold = m->mag <= 0 || in_the_way(q, s, m, w->mark.x, w->mark.z); break;
    case SQUAD_COVER: o.what = MAN_HIDE; break;
    case SQUAD_WATCH: case SQUAD_AIM: case SQUAD_THROW: o.what = MAN_STAND; o.kneel = m->job != SQUAD_THROW; break;
    case SQUAD_FLANK: case SQUAD_BOUND: case SQUAD_SWEEP: case SQUAD_COME: case SQUAD_EVADE: o.what = MAN_GO; o.x = m->goal_x; o.z = m->goal_z; break;
    default: break;
    }
    (void)is; (void)now;
    witness_ai_man_order(m->slot, o.what ? &o : NULL);
}

/* the red light (squad-aim-*): it finds you, it stays on you, it stops moving, and then he fires along it */
static void aims(BigoRun *r, ServerState *s, SquadMan *m, const WitnessManReport *is, const Known *w, float dt, unsigned now) {
    BigoSquad *q = &r->squad; const PlayerState *p = &s->players[m->slot], *h = w->h; float cx = h->x + (h->cover.on ? h->cover.mark[0] : 0), cy = h->y + (h->cover.on ? h->cover.mark[1] : h->crouching ? HUMANOID_LOW : HUMANOID_CHEST), cz = h->z + (h->cover.on ? h->cover.mark[2] : 0);
    if (m->job != SQUAD_AIM || !is->sees || is->held || is->fighting || h->state == STATE_DEAD) { if (m->aim_ms) { m->aim_ms = 0; if (m->turn_ms < now + 900u) m->turn_ms = now + 900u; } return; }
    if (!m->aim_ms) {
        if (until(m->turn_ms, now) > 0) return;
        float a = (float)(roll(r, (unsigned)m->slot) % 628u) * 0.01f; m->aim_ms = now ? now : 1u; m->aim_x = cx + 9.0f * sinf(a); m->aim_y = cy + 2.0f; m->aim_z = cz + 9.0f * cosf(a);
    }
    int t = (int)(now - m->aim_ms);
    if (t < squad_aim_ms() - squad_aim_lock_ms()) { float k = dt * (t < 500 ? 5.0f : 11.0f); if (k > 1) k = 1; m->aim_x += (cx - m->aim_x) * k; m->aim_y += (cy - m->aim_y) * k; m->aim_z += (cz - m->aim_z) * k; return; }
    if (t < squad_aim_ms()) return;
    float ox = p->x, oy = p->y + witness_ai_gun_up(p), oz = p->z, dx = m->aim_x - ox, dy = m->aim_y - oy, dz = m->aim_z - oz, l = sqrtf(dx * dx + dy * dy + dz * dz) + 0.001f; dx /= l; dy /= l; dz /= l;
    float vx = cx - ox, vy = cy - oy, vz = cz - oz, along = vx * dx + vy * dy + vz * dz, ex = vx - dx * along, ey = (vy - dy * along) * 0.6f, ez = vz - dz * along;
    int hit = along > 0 && sqrtf(ex * ex + ey * ey + ez * ez) < (float)squad_aim_off_cu() * 0.01f && witness_ai_clear_between(p, h); float far_ = hit ? along : l + 40.0f;
    witness_ai_man_shot_by_host(m->slot, ox + dx, oy, oz + dz, ox + dx * far_, oy + dy * far_, oz + dz * far_, hit);
    s->players[m->slot].recoil_anim = 1.0f; m->aim_ms = 0; m->turn_ms = now + (unsigned)squad_aim_rest_ms(); m->mag--; q->aimed++;
    if (hit) hurt_hero(r, s, squad_aim_damage(w->level), dx, dz, 0.0f, now);
}

/* ---- together ------------------------------------------------------------------------------------------------------------------------------------- */
static void throws(BigoRun *r, ServerState *s, const Known *w, unsigned now) {
    BigoSquad *q = &r->squad; const PlayerState *h = w->h; int on = 0; SquadMan *best = NULL; float bd = 1e9f;
    for (int k = 0; k < SQUAD_NADES; k++) on += q->nade[k].on != 0;
    for (int k = 0; k < SQUAD_MAX; k++) {      /* the arm that is already back */
        SquadMan *m = &q->man[k]; if (!m->slot || m->job != SQUAD_THROW) continue;
        on++; if (now - m->job_ms < (unsigned)squad_nade_wind_ms()) continue;
        const PlayerState *p = &s->players[m->slot]; SquadNade *g = NULL; for (int i = 0; i < SQUAD_NADES; i++) if (!q->nade[i].on) g = &q->nade[i];
        int d = (int)len2(m->goal_x - p->x, m->goal_z - p->z);
        if (g) { toss(g, p, m->goal_x, w->mark.y, m->goal_z, squad_nade_fly_ms(d)); g->on = 1; g->thrown_ms = now ? now : 1u; g->blow_ms = now + (unsigned)squad_nade_fuse_ms(); g->level = w->level; q->threw++; }
        s->players[m->slot].recoil_anim = 1.0f; job(m, SQUAD_NEW, now); m->job_ms = now - 1000u;
    }
    if (on || until(q->nade_ms, now) > 0 || !w->there || (!w->anyone && w->lost > 5000)) return;
    if (now - q->still_ms < (unsigned)squad_nade_still_ms() && !(q->hidden_ms && now - q->hidden_ms > (unsigned)squad_nade_hidden_ms())) return;
    float tx = w->mark.x, tz = w->mark.z;
    for (int k = 0; k < SQUAD_MAX; k++) {
        const SquadMan *m = &q->man[k]; if (!m->slot) continue;
        if (len2(s->players[m->slot].x - tx, s->players[m->slot].z - tz) < (float)squad_nade_mates_u()) return;      /* one of theirs would be in it */
    }
    for (int k = 0; k < SQUAD_MAX; k++) {
        SquadMan *m = &q->man[k]; if (!m->slot || m->kit == SQUAD_SHIELD || m->kit == SQUAD_EYE || m->job == SQUAD_BLADE || m->job == SQUAD_COVER || m->job == SQUAD_EVADE || m->job == SQUAD_RUSH) continue;
        const PlayerState *p = &s->players[m->slot]; float d = len2(p->x - tx, p->z - tz); WitnessManReport is; if (d < (float)squad_nade_min_u() || d > (float)squad_nade_max_u() || !p->on_ground || !witness_ai_man_report(m->slot, now, &is) || is.held || is.fighting) continue;
        float cost = d + (m->job == SQUAD_FIGHT ? 14.0f : 0.0f) - (m->kit == SQUAD_LEAD ? 20.0f : 0.0f); if (cost < bd && toss_good(p, tx, w->mark.y, tz, squad_nade_fly_ms((int)d))) { bd = cost; best = m; }
    }
    if (!best) { q->nade_ms = now + 700u; return; }
    job(best, SQUAD_THROW, now); best->goal_x = tx; best->goal_z = tz; q->nade_ms = now + (unsigned)squad_nade_gap_ms(w->level); say(q, best, SAY_NADE, now);
    (void)h;
}

/* once a tick, when they are after you: men_tick calls it. blind: they only know where you were */
void bigo_squad_tick(BigoRun *r, ServerState *s, const BigoCity *city, int hunt, int level, int blind, float last_x, float last_z, unsigned now, float dt) {
    BigoSquad *q = &r->squad; const PlayerState *h = &s->players[0]; Known w; WitnessManReport is[SQUAD_MAX];
    nades(r, s, now, dt);
    if (!hunt) { for (int k = 0; k < SQUAD_MAX; k++) if (q->man[k].slot) { witness_ai_man_order(q->man[k].slot, NULL); memset(&q->man[k], 0, sizeof q->man[k]); } q->here = q->came = 0; q->seen_ms = q->met_ms = 0; for (int i = 1; i < MAX_CLIENTS; i++) if (!s->players[i].active) q->look[i] = 0; return; }
    q->level = level;
    roster(r, s, level, now);
    if (!q->here) { q->met_ms = q->seen_ms = 0; q->sees = 0; return; }

    memset(&w, 0, sizeof w); memset(is, 0, sizeof is);
    int dead = h->state == STATE_DEAD || h->health <= 0; SquadMan *seer = NULL;
    q->sees = 0;
    for (int k = 0; k < SQUAD_MAX; k++) if (q->man[k].slot) { witness_ai_man_report(q->man[k].slot, now, &is[k]); if (is[k].sees && !dead) { q->sees++; if (!seer) seer = &q->man[k]; } }
    int lost = q->seen_ms ? (int)(now - q->seen_ms) : 1000000;
    if (q->sees) {
        if (lost > 6000) { say(q, seer, SAY_CONTACT, now); if (!q->met_ms || lost > 20000) { q->met_ms = now ? now : 1u; q->nade_ms = now + (unsigned)squad_nade_first_ms(level); } }
        q->seen_x = h->x; q->seen_y = h->y; q->seen_z = h->z; q->seen_ms = now ? now : 1u; lost = 0;
    } else if (lost > 3600 && lost < 3700) say(q, nearest(q, s, q->seen_x, q->seen_z, NULL), SAY_LOST, now);
    if (len2(h->x - q->still_x, h->z - q->still_z) > (float)squad_nade_still_u() || !q->still_ms) { q->still_x = h->x; q->still_z = h->z; q->still_ms = now ? now : 1u; }
    if (!h->cover.hidden) q->hidden_ms = 0; else if (!q->hidden_ms) q->hidden_ms = now ? now : 1u;
    w.h = h; w.mark = *h; w.there = !dead; w.blind = blind && !q->sees; w.anyone = q->sees > 0; w.lost = !w.blind && lost > 9000 ? 9000 : lost; w.level = level;
    if (w.blind) { w.mark.x = last_x; w.mark.z = last_z; }
    if (dead) { say(q, nearest(q, s, h->x, h->z, NULL), SAY_SILENCED, now); for (int k = 0; k < SQUAD_MAX; k++) if (q->man[k].slot) { q->man[k].aim_ms = 0; witness_ai_man_order(q->man[k].slot, NULL); } return; }

    /* a rocket of yours, a grenade: they do not stand there and look at it */
    float ex = 0, ez = 0; int coming = 0;
    for (int i = 0; i < MAX_PROJECTILES; i++) { const Projectile *b = &s->projectiles[i]; if (b->active && b->owner_id == 0 && b->splash_radius > 2.0f) { ex = b->x; ez = b->z; coming = 1; for (int k = 0; k < SQUAD_MAX; k++) {
        SquadMan *m = &q->man[k]; if (!m->slot || m->job == SQUAD_EVADE || m->job == SQUAD_BLADE || m->kit == SQUAD_SHIELD || is[k].held) continue;
        const PlayerState *p = &s->players[m->slot]; float dx = p->x - ex, dz = p->z - ez, d = len2(dx, dz); if (d > (float)squad_evade_u()) continue;
        if (len2(b->vx, b->vz) > 0.05f) { float vl = len2(b->vx, b->vz), side = dx * b->vz - dz * b->vx; dx = (side >= 0 ? b->vz : -b->vz) / vl; dz = (side >= 0 ? -b->vx : b->vx) / vl; d = 1.0f; }      /* out of its way, not along it */
        if (d < 0.1f) { dx = 1; d = 1; }
        job(m, SQUAD_EVADE, now); go(m, p->x + dx / d * 17.0f, p->z + dz / d * 17.0f, p, now); q->evaded++; say(q, m, SAY_RUN, now);
    } } }
    (void)coming;

    int slots = squad_slots(level), rushes = squad_rushes(level);
    for (int k = 0; k < SQUAD_MAX; k++) {
        SquadMan *m = &q->man[k]; if (!m->slot) continue;
        PlayerState *p = &s->players[m->slot];
        if (is[k].blade) m->job = SQUAD_BLADE;
        if (is[k].bursts != m->bursts) { m->mag -= is[k].bursts - m->bursts; m->bursts = is[k].bursts; if (m->mag <= 0 && !m->reload_ms) { m->reload_ms = now + (unsigned)squad_reload_ms(m->kit); q->reloaded++; } }
        if (m->mag <= 0 && !m->reload_ms) m->reload_ms = now + (unsigned)squad_reload_ms(m->kit);
        if (m->reload_ms && until(m->reload_ms, now) <= 0) { m->reload_ms = 0; m->mag = squad_mag(m->kit); }
        if (p->health < m->hp) { if (now - m->flank_ms > 100000u) m->flank_ms = 0; m->hurt += m->hp - p->health; m->say = m->say; m->think_ms = now; }
        else if (m->hurt > 0 && (now / 100u) != ((now - (unsigned)(dt * 1000.0f)) / 100u)) { m->hurt -= m->max_hp / 26 + 1; if (m->hurt < 0) m->hurt = 0; }
        m->hp = p->health;
        if (m->hurt * 100 > m->max_hp * squad_flinch_pct() && until(m->flinch_ms, now) <= 0 && m->job != SQUAD_BLADE) { m->hurt = 0; m->hurt_ms = now + (unsigned)squad_hide_ms(); m->flinch_ms = now + (unsigned)squad_flinch_again_ms(); }
        if (m->job == SQUAD_EVADE && now - m->job_ms > (unsigned)squad_evade_ms()) job(m, SQUAD_NEW, now);
        if (m->job == SQUAD_FIGHT || m->job == SQUAD_PIN) slots--;
        if (m->job == SQUAD_RUSH && m->kit != SQUAD_SHIELD) rushes--;
        if (is[k].sees && (m->job == SQUAD_FLANK ? now - m->job_ms > 1500u : m->job != SQUAD_FIGHT && m->job != SQUAD_RUSH && m->job != SQUAD_AIM && m->job != SQUAD_COVER)) w.waiting++;
    }
    /* nobody runs ahead of the one with the shield, and nobody stands about */
    int may[SQUAD_MAX], left = squad_slots(level); memset(may, 0, sizeof may);
    for (int k = 0; k < SQUAD_MAX; k++) {
        SquadMan *m = &q->man[k]; if (!m->slot || m->job == SQUAD_BLADE) continue;
        int due = until(m->think_ms, now) <= 0; if (due || (m->mag <= 0 && m->job != SQUAD_COVER) || (until(m->hurt_ms, now) > 0 && m->job != SQUAD_COVER)) { m->think_ms = now + 280u + (unsigned)(k * 13); if (!is[k].held) think(r, s, city, m, k, &is[k], &w, &slots, &rushes, now); }
    }
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < SQUAD_MAX; k++) {      /* those who can see you first */
        SquadMan *m = &q->man[k]; if (m->slot && !may[k] && left > 0 && (m->job == SQUAD_FIGHT || m->job == SQUAD_PIN) && ((is[k].sees > 0) != (pass > 0))) { may[k] = 1; left--; }
    }
    throws(r, s, &w, now);
    for (int k = 0; k < SQUAD_MAX; k++) { SquadMan *m = &q->man[k]; if (!m->slot) continue; aims(r, s, m, &is[k], &w, dt, now); orders(r, s, m, &is[k], &w, may[k], now); }
}
void bigo_squad_say(BigoRun *r, int what, unsigned now) { for (int k = 0; k < SQUAD_MAX; k++) if (r->squad.man[k].slot) { r->squad.radio_ms = now; say(&r->squad, &r->squad.man[k], what, now); return; } }
void bigo_squad_clear(BigoRun *r) { memset(&r->squad, 0, sizeof r->squad); }
