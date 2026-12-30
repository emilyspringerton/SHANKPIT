/* bigo_rivals.c -- see bigo_rivals.h. */
#include "bigo_rivals.h"
#include "witness_ai.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* PARENA, generated into bigo_rival_rules.c */
int rival_seats(int);
int rival_gap_ms(void);
int rival_spawn_m(void);
int rival_hp(int);
int rival_strain(int, int);
int rival_strain_cost(int);
int rival_start_horde(void);
int rival_cap(int);
int rival_hordes_max(void);
int rival_lost_m(void);
int rival_foe_bias_pct(void);
int rival_raise_m(void);
int rival_raise_ms(void);
int rival_harvest_m(void);
int rival_ray_m(void);
int rival_ray_ms(void);
int rival_ray_damage(void);
int rival_ray_body_damage(void);
int rival_ray_hit_pct(void);
int rival_think_ms(void);
int rival_see_m(void);
int rival_standoff_m(void);
int rival_xp(void);
int rival_flow(void);
int rival_dna_drop(int);
int rival_corpse_ms(void);
int rival_walk_pct(void);
int rival_plan(int, int, int, int, int, int, int);
int bigo_zombie_tough_pct(int);

static struct { BigoRivalPolicy fn; void *user; } g_seat[BIGO_RIVALS_MAX];
void bigo_rivals_set_policy(int seat, BigoRivalPolicy fn, void *user) {
    if (seat < 0 || seat >= BIGO_RIVALS_MAX) return;
    g_seat[seat].fn = fn; g_seat[seat].user = user;
}

static unsigned h32(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static float d2_of(float ax, float az, float bx, float bz) { return (ax - bx) * (ax - bx) + (az - bz) * (az - bz); }
static int standing(const ServerState *s, int i) { return i >= 0 && i < MAX_CLIENTS && s->players[i].active && s->players[i].state != STATE_DEAD && s->players[i].health > 0; }

const char *bigo_rival_name(const BigoRival *v) {
    static const char *const n[8] = { "DR VOSS", "DR HALE", "DR MORI", "DR KANE", "DR ORLOV", "DR REYES", "DR LINDT", "DR ASH" };
    return n[v->name & 7];
}
int bigo_rival_seat_of(const BigoRun *r, int slot) {
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) if (slot > 0 && r->rivals[k].slot == slot) return k;
    return -1;
}

/* the owner number witness_ai knows seat k by */
#define OWNER(seat) ((seat) + 1)
static void count_horde(const ServerState *s, int seat, int *bodies, int *load) {
    *bodies = *load = 0;
    for (int i = 1; i < MAX_CLIENTS; i++)
        if (standing(s, i) && witness_ai_zombie_owner(i) == OWNER(seat)) { ++*bodies; *load += rival_strain_cost(witness_ai_zombie_strain(i)); }
}

/* ---- what they see ------------------------------------------------------------------------------------------------- */
int bigo_rival_observe(const BigoRun *r, const ServerState *s, int seat, unsigned now_ms, BigoRivalView *o) {
    memset(o, 0, sizeof *o);
    if (seat < 0 || seat >= BIGO_RIVALS_MAX || !r->rivals[seat].slot) return 0;
    const BigoRival *v = &r->rivals[seat];
    const PlayerState *p = &s->players[v->slot], *h = &s->players[0];
    o->seat = seat; o->plan = v->plan; o->alive = standing(s, v->slot);
    o->x = p->x; o->y = p->y; o->z = p->z;
    o->strain = v->strain; o->dna = v->dna;
    o->hp_pct = v->max_hp > 0 ? p->health * 100 / v->max_hp : 0;
    count_horde(s, seat, &o->horde, &o->load);
    int all = 0;
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) { int b, l; if (k != seat) { count_horde(s, k, &b, &l); all += b; } }
    o->cap = rival_cap(v->dna);
    if (o->cap > rival_hordes_max() - all) o->cap = rival_hordes_max() - all;
    if (o->cap < 0) o->cap = 0;
    o->foe = o->wild = o->strand = -1;
    o->foe_m = o->wild_m = o->dna_m = 999.0f;
    o->noise_x = h->x; o->noise_z = h->z;
    /* whom they mind: you, or a scientist who is nearer by enough */
    float best = 1e9f;
    if (standing(s, 0)) { best = sqrtf(d2_of(p->x, p->z, h->x, h->z)); if (best < (float)rival_see_m()) o->foe = 0; else best = 1e9f; }
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) {
        if (k == seat || !standing(s, r->rivals[k].slot) || !r->rivals[k].slot) continue;
        const PlayerState *q = &s->players[r->rivals[k].slot];
        float d = sqrtf(d2_of(p->x, p->z, q->x, q->z));
        if (d < (float)rival_see_m() && d * (float)rival_foe_bias_pct() / 100.0f < best) { best = d * (float)rival_foe_bias_pct() / 100.0f; o->foe = r->rivals[k].slot; }
    }
    if (o->foe >= 0) {
        const PlayerState *q = &s->players[o->foe];
        o->foe_x = q->x; o->foe_z = q->z; o->foe_m = sqrtf(d2_of(p->x, p->z, q->x, q->z));
        o->sees_foe = o->foe_m < (float)rival_see_m() && witness_ai_clear_between(p, q);
    }
    float bw = 999.0f * 999.0f, bd = bw;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (!standing(s, i) || witness_ai_role_for_player(i) != WITNESS_AI_ROLE_ZOMBIE || witness_ai_zombie_owner(i) ||
            witness_ai_zombie_strain(i) == BIGO_STRAIN_TITAN) continue;
        float d = d2_of(p->x, p->z, s->players[i].x, s->players[i].z);
        if (d < bw) { bw = d; o->wild = i; o->wild_x = s->players[i].x; o->wild_z = s->players[i].z; }
    }
    for (int k = 0; k < BIGO_STRANDS_MAX; k++) {
        const BigoStrand *t = &r->strands[k];
        float d = d2_of(p->x, p->z, t->x, t->z);
        if (t->strain && d < bd) { bd = d; o->strand = k; o->dna_x = t->x; o->dna_z = t->z; }
    }
    if (o->wild >= 0) o->wild_m = sqrtf(bw);
    if (o->strand >= 0) o->dna_m = sqrtf(bd);
    o->can_raise = now_ms - v->raise_ms >= (unsigned)rival_raise_ms() && o->load + rival_strain_cost(v->strain) <= o->cap;
    o->can_ray = now_ms - v->ray_ms >= (unsigned)rival_ray_ms();
    return 1;
}

/* ---- what they do -------------------------------------------------------------------------------------------------- */
static void take(BigoRun *r, ServerState *s, int seat, int slot, unsigned now_ms) {
    unsigned secs = (now_ms - r->start_ms) / 1000u;
    witness_ai_set_zombie_strain(s, slot, r->rivals[seat].strain);
    s->players[slot].health = s->players[slot].health * bigo_zombie_tough_pct((int)secs) / 100;
    witness_ai_set_zombie_owner(slot, OWNER(seat));
    r->alive[slot] = 1; r->kind[slot] = 1; r->strain_of[slot] = (unsigned char)r->rivals[seat].strain;
}

int bigo_rival_act(BigoRun *r, ServerState *s, int seat, const BigoRivalAction *a, unsigned now_ms) {
    if (seat < 0 || seat >= BIGO_RIVALS_MAX || !a) return BIGO_ACT_BAD;
    BigoRival *v = &r->rivals[seat];
    if (!v->slot || !standing(s, v->slot)) return BIGO_ACT_DEAD;
    PlayerState *p = &s->players[v->slot];
    int t = a->target;
    switch (a->type) {
    case BIGO_ACT_MOVE:
        if (!isfinite(a->x) || !isfinite(a->z)) return BIGO_ACT_BAD;
        v->move_x = a->x; v->move_z = a->z; v->moving = 1;
        return BIGO_ACT_OK;
    case BIGO_ACT_RAISE: {
        int bodies, load, all = 0, cap = rival_cap(v->dna);
        if (t < 1 || t >= MAX_CLIENTS || !standing(s, t) || witness_ai_role_for_player(t) != WITNESS_AI_ROLE_ZOMBIE ||
            witness_ai_zombie_owner(t) || witness_ai_zombie_strain(t) == BIGO_STRAIN_TITAN) return BIGO_ACT_NO_TARGET;
        if (d2_of(p->x, p->z, s->players[t].x, s->players[t].z) > (float)(rival_raise_m() * rival_raise_m())) return BIGO_ACT_TOO_FAR;
        if (now_ms - v->raise_ms < (unsigned)rival_raise_ms()) return BIGO_ACT_NOT_YET;
        for (int k = 0; k < BIGO_RIVALS_MAX; k++) if (k != seat) { count_horde(s, k, &bodies, &load); all += bodies; }
        if (cap > rival_hordes_max() - all) cap = rival_hordes_max() - all;
        count_horde(s, seat, &bodies, &load);
        if (load + rival_strain_cost(v->strain) > cap) return BIGO_ACT_FULL;
        take(r, s, seat, t, now_ms);
        v->raise_ms = now_ms; v->raised++;
        bigo_run_fx(r, BIGO_FX_RAY, p->x, p->y + HU(7.4f), p->z, s->players[t].x, s->players[t].y + HUMANOID_CHEST, s->players[t].z, (float)v->strain, now_ms, 500u);
        return BIGO_ACT_OK;
    }
    case BIGO_ACT_HARVEST:
        if (t < 0 || t >= BIGO_STRANDS_MAX || !r->strands[t].strain) return BIGO_ACT_NO_TARGET;
        if (d2_of(p->x, p->z, r->strands[t].x, r->strands[t].z) > (float)(rival_harvest_m() * rival_harvest_m())) return BIGO_ACT_TOO_FAR;
        bigo_run_fx(r, BIGO_FX_PICKUP, r->strands[t].x, r->strands[t].y, r->strands[t].z, r->strands[t].x, r->strands[t].y + 12.0f, r->strands[t].z, 1.0f, now_ms, 400u);
        r->strands[t].strain = 0;
        v->dna++; v->harvested++;
        return BIGO_ACT_OK;
    case BIGO_ACT_RAY: {
        if (t == v->slot || !standing(s, t) || witness_ai_zombie_owner(t) == OWNER(seat)) return BIGO_ACT_NO_TARGET;
        PlayerState *q = &s->players[t];
        float dx = q->x - p->x, dz = q->z - p->z, d = sqrtf(dx * dx + dz * dz);
        if (d > (float)rival_ray_m()) return BIGO_ACT_TOO_FAR;
        if (now_ms - v->ray_ms < (unsigned)rival_ray_ms()) return BIGO_ACT_NOT_YET;
        if (!witness_ai_clear_between(p, q)) return BIGO_ACT_NO_LINE;
        v->ray_ms = now_ms; v->rays++;
        p->recoil_anim = 1.0f;
        int pct = rival_ray_hit_pct();
        if (q->vx * q->vx + q->vz * q->vz > 0.15f * 0.15f || q->in_vehicle) pct = pct * 6 / 10;   /* a moving mark */
        int hit = (int)(h32(r->seed ^ now_ms ^ (unsigned)(v->slot * 7919)) % 100u) < pct;
        float il = d > 0.1f ? 1.0f / d : 0.0f, miss = hit ? 0.0f : 3.0f;
        bigo_run_fx(r, BIGO_FX_RAY, p->x + dx * il * HU(2.5f), p->y + HU(4.4f), p->z + dz * il * HU(2.5f), q->x - dz * il * miss, q->y + HUMANOID_CHEST + miss * 0.3f, q->z + dx * il * miss,
                    (float)v->strain, now_ms, 220u);
        if (hit && t == 0) witness_ai_hurt_hero(s, rival_ray_damage(), dx, dz, now_ms);
        else if (hit) witness_ai_npc_hit(s, t, rival_ray_body_damage(), dx, dz, now_ms);
        return BIGO_ACT_OK;
    }
    case BIGO_ACT_ATTACK:
        if (!standing(s, t) || t == v->slot || witness_ai_zombie_owner(t) == OWNER(seat)) return BIGO_ACT_NO_TARGET;
        v->order = t;
        return BIGO_ACT_OK;
    case BIGO_ACT_GUARD:
        v->order = -1;
        return BIGO_ACT_OK;
    case BIGO_ACT_SAY:
        if (t < BIGO_PLAN_BREED || t > BIGO_PLAN_ROAM) return BIGO_ACT_BAD;
        v->plan = t;
        return BIGO_ACT_OK;
    default:
        return BIGO_ACT_BAD;
    }
}

/* ---- the default player: the PARENA plan, turned into actions ------------------------------------------------------- */
int bigo_rival_brain(const BigoRivalView *v, BigoRivalAction out[BIGO_RIVAL_ACTS], void *user) {
    int n = 0, plan = rival_plan(v->load, v->cap, v->hp_pct, (int)v->foe_m, (int)v->dna_m, (int)v->wild_m, v->plan);
    float away_x = v->x - v->foe_x, away_z = v->z - v->foe_z, l = sqrtf(away_x * away_x + away_z * away_z) + 0.01f;
    (void)user;
    out[n++] = (BigoRivalAction){ BIGO_ACT_SAY, plan, 0, 0 };
    switch (plan) {
    case BIGO_PLAN_BREED: out[n++] = (BigoRivalAction){ BIGO_ACT_MOVE, 0, v->wild_x, v->wild_z }; break;
    case BIGO_PLAN_HARVEST: out[n++] = (BigoRivalAction){ BIGO_ACT_MOVE, 0, v->dna_x, v->dna_z }; break;
    case BIGO_PLAN_HUNT: {   /* behind the horde */
        float r = (float)rival_standoff_m();
        out[n++] = (BigoRivalAction){ BIGO_ACT_MOVE, 0, v->foe_x + away_x / l * r, v->foe_z + away_z / l * r };
        break;
    }
    case BIGO_PLAN_FLEE: out[n++] = (BigoRivalAction){ BIGO_ACT_MOVE, 0, v->x + away_x / l * 60.0f, v->z + away_z / l * 60.0f }; break;
    default: out[n++] = (BigoRivalAction){ BIGO_ACT_MOVE, 0, v->noise_x, v->noise_z }; break;
    }
    out[n++] = plan == BIGO_PLAN_HUNT || (plan == BIGO_PLAN_FLEE && v->horde) ? (BigoRivalAction){ BIGO_ACT_ATTACK, v->foe, 0, 0 }
                                                                             : (BigoRivalAction){ BIGO_ACT_GUARD, 0, 0, 0 };
    if (v->can_raise && plan != BIGO_PLAN_FLEE && v->wild_m <= (float)rival_raise_m()) out[n++] = (BigoRivalAction){ BIGO_ACT_RAISE, v->wild, 0, 0 };
    if (v->dna_m <= (float)rival_harvest_m()) out[n++] = (BigoRivalAction){ BIGO_ACT_HARVEST, v->strand, 0, 0 };
    if (v->can_ray && v->sees_foe && v->foe_m <= (float)rival_ray_m()) out[n++] = (BigoRivalAction){ BIGO_ACT_RAY, v->foe, 0, 0 };
    return n;
}

/* ---- coming and going ----------------------------------------------------------------------------------------------- */
int bigo_rival_spawn_at(BigoRun *r, ServerState *s, int seat, int strain, float x, float y, float z, unsigned now_ms) {
    if (seat < 0 || seat >= BIGO_RIVALS_MAX || r->rivals[seat].slot) return -1;
    BigoRival *v = &r->rivals[seat];
    int secs = (int)((now_ms - r->start_ms) / 1000u);
    unsigned salt = h32(r->seed ^ (unsigned)r->rivals_came * 40503u ^ 0x5C1E17u);
    for (int tries = 0; tries < 12 && strain <= 0; tries++) {   /* not one another scientist breeds */
        strain = rival_strain((int)(h32(salt + (unsigned)tries) % 100u), secs);
        for (int k = 0; k < BIGO_RIVALS_MAX && tries < 11; k++) if (r->rivals[k].slot && r->rivals[k].strain == strain) { strain = 0; break; }
    }
    int slot = witness_ai_spawn_scientist(s, OWNER(seat), x, y, z, rival_hp(secs));
    if (slot <= 0) return -1;
    memset(v, 0, sizeof *v);
    v->slot = slot; v->strain = strain; v->max_hp = rival_hp(secs);
    v->name = (int)(salt >> 8) & 7;
    for (int again = 1; again; ) {   /* nor one called the same */
        again = 0;
        for (int k = 0; k < BIGO_RIVALS_MAX; k++) if (k != seat && r->rivals[k].slot && r->rivals[k].name == v->name) { v->name = (v->name + 1) & 7; again = 1; }
    }
    v->plan = BIGO_PLAN_ROAM; v->order = -1;
    v->born_ms = now_ms; v->x = x; v->y = y; v->z = z;
    r->alive[slot] = 1; r->kind[slot] = 5;
    r->rivals_came++;
    for (int k = 0; k < rival_start_horde(); k++) {
        float a = (float)k * 2.1f;
        int b = witness_ai_spawn_zombie(s, x + sinf(a) * 5.0f, y, z + cosf(a) * 5.0f, now_ms + (unsigned)k * 97u);
        if (b > 0) take(r, s, seat, b, now_ms);
    }
    return slot;
}

int bigo_rival_settle(BigoRun *r, ServerState *s, float x, float y, float z, int hp, unsigned now_ms) {
    int seat = BIGO_RIVALS_MAX - 1; while (seat >= 0 && r->rivals[seat].slot) seat--;
    int slot = seat < 0 ? -1 : bigo_rival_spawn_at(r, s, seat, 0, x, y, z, now_ms); if (slot <= 0) return -1;
    BigoRival *v = &r->rivals[seat]; r->rivals_came--; v->home = 1; v->home_x = x; v->home_z = z; v->max_hp = hp; s->players[slot].health = s->players[slot].health_max = hp;
    for (int i = 1; i < MAX_CLIENTS; i++) if (i != slot && witness_ai_zombie_owner(i) == OWNER(seat)) { r->alive[i] = 0; witness_ai_despawn_body(s, i); }
    return slot;
}
int bigo_rivals_settled(const BigoRun *r) { for (int k = 0; k < BIGO_RIVALS_MAX; k++) if (r->rivals[k].slot && r->rivals[k].home) return 1; return 0; }
/* what he does there: he stands on it, looks at you, and has his ray */
static int stays(const BigoRival *me, const BigoRivalView *v, BigoRivalAction out[BIGO_RIVAL_ACTS]) {
    int n = 0; float dx = v->x - me->home_x, dz = v->z - me->home_z;
    out[n++] = (BigoRivalAction){ BIGO_ACT_SAY, v->foe == 0 && v->foe_m < 110.0f ? BIGO_PLAN_HUNT : BIGO_PLAN_ROAM, 0, 0 };
    if (dx * dx + dz * dz > 25.0f) out[n++] = (BigoRivalAction){ BIGO_ACT_MOVE, 0, me->home_x, me->home_z };
    if (v->can_ray && v->sees_foe && v->foe >= 0 && v->foe_m <= (float)rival_ray_m()) out[n++] = (BigoRivalAction){ BIGO_ACT_RAY, v->foe, 0, 0 };
    return n;
}

/* a street `dist` metres from the hero; 0 = none found */
static int street_out(const BigoRun *r, const ServerState *s, BigoCity *city, float dist, unsigned salt, float *x, float *y, float *z) {
    const PlayerState *h = &s->players[0];
    salt = h32(r->seed ^ salt);
    for (int tries = 0; tries < 16; tries++) {
        float a = (float)((salt + (unsigned)tries * 40503u) % 6283u) / 1000.0f;
        *x = h->x + sinf(a) * dist; *z = h->z + cosf(a) * dist; *y = h->y;
        if (!city || bigo_city_street_y(city, *x, *z, y)) return 1;
    }
    return 0;
}

static void say(BigoRun *r, const char *fmt, const BigoRival *v, unsigned now_ms) {
    char msg[96];
    snprintf(msg, sizeof msg, fmt, bigo_rival_name(v), bigo_run_strain_name(v->strain));
    bigo_run_toast(r, now_ms, msg);
}

void bigo_rival_fell(BigoRun *r, ServerState *s, int slot, int yours, unsigned now_ms, int *xp, int *flow) {
    int seat = bigo_rival_seat_of(r, slot);
    if (seat < 0 || r->rivals[seat].dead_ms) return;
    BigoRival *v = &r->rivals[seat];
    const PlayerState *p = &s->players[slot];
    v->dead_ms = now_ms ? now_ms : 1u;
    if (v->home) bigo_sharks_keeper_fell(r, yours, now_ms);
    int n = rival_dna_drop(v->dna);
    for (int k = 0; k < n; k++) {   /* what they had harvested, round where they fell */
        float a = (float)k * 2.399f, rr = 1.5f + (float)k * 0.5f;
        bigo_run_strand(r, p->x + sinf(a) * rr, p->y, p->z + cosf(a) * rr, v->strain, now_ms);
    }
    for (int i = 1; i < MAX_CLIENTS; i++) if (witness_ai_zombie_owner(i) == OWNER(seat)) witness_ai_set_zombie_owner(i, 0);   /* nobody's now */
    *xp = rival_xp(); *flow = rival_flow();
    say(r, yours ? "%s IS DEAD. THE %s HORDE IS NOBODY'S" : "%s FELL TO ANOTHER HORDE. %s DNA LIES THERE", v, now_ms);
}

/* the body, as its player's input: toward where they last said, by the streets */
static void walk(BigoRival *v, PlayerState *p, const ServerState *s) {
    float dx = v->move_x - p->x, dz = v->move_z - p->z, d2 = dx * dx + dz * dz;
    p->in_strafe = 0.0f;
    if (v->moving && d2 > 9.0f) {
        p->yaw = witness_ai_bearing(p, dx, dz);
        p->in_fwd = (float)rival_walk_pct() / 100.0f;
        return;
    }
    p->in_fwd = 0.0f; v->moving = 0;
    int face = v->order >= 0 ? v->order : 0;   /* stood still: they look at who it is about */
    p->yaw = atan2f(s->players[face].x - p->x, s->players[face].z - p->z) * 57.29578f;
}

void bigo_rivals_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms) {
    int secs = (int)((now_ms - r->start_ms) / 1000u), want = r->story.on ? 0 : rival_seats(secs), sitting = 0;
    const PlayerState *h = &s->players[0];
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) {
        BigoRival *v = &r->rivals[k];
        if (!v->slot) continue;
        PlayerState *p = &s->players[v->slot];
        if (!p->active || witness_ai_role_for_player(v->slot) != WITNESS_AI_ROLE_SCIENTIST) { memset(v, 0, sizeof *v); continue; }   /* a reset */
        if (v->dead_ms || !standing(s, v->slot)) {
            p->in_fwd = p->in_strafe = 0.0f;
            if (v->dead_ms && now_ms - v->dead_ms >= (unsigned)rival_corpse_ms()) {
                witness_ai_despawn_body(s, v->slot);
                memset(v, 0, sizeof *v);
                v->next_ms = now_ms + (unsigned)rival_gap_ms();
            }
            continue;
        }
        sitting += !v->home;
        if (v->home && d2_of(p->x, p->z, h->x, h->z) > (float)(rival_lost_m() * rival_lost_m())) { r->alive[v->slot] = 0; witness_ai_despawn_body(s, v->slot); memset(v, 0, sizeof *v); continue; }      /* he is at home, and you are not there */
        if (d2_of(p->x, p->z, h->x, h->z) > (float)(rival_lost_m() * rival_lost_m())) {   /* you drove off: they turn up nearer, all of them */
            float x, y, z;
            if (street_out(r, s, city, (float)rival_spawn_m() * 1.3f, now_ms ^ (unsigned)v->slot, &x, &y, &z)) {
                for (int i = 1; i < MAX_CLIENTS; i++) if (standing(s, i) && witness_ai_zombie_owner(i) == OWNER(k)) {
                    float a = (float)i * 2.399f;
                    s->players[i].x = x + sinf(a) * 6.0f; s->players[i].z = z + cosf(a) * 6.0f; s->players[i].y = y + 0.5f;
                }
                p->x = x; p->y = y + 0.5f; p->z = z; v->moving = 0;
            }
        }
        if (now_ms >= v->next_think_ms) {
            BigoRivalView o;
            BigoRivalAction act[BIGO_RIVAL_ACTS];
            v->next_think_ms = now_ms + (unsigned)rival_think_ms();
            if (bigo_rival_observe(r, s, k, now_ms, &o)) {
                v->horde = o.horde; v->cap = o.cap;
                int n = v->home ? stays(v, &o, act) : (g_seat[k].fn ? g_seat[k].fn : bigo_rival_brain)(&o, act, g_seat[k].user);
                for (int i = 0; i < n && i < BIGO_RIVAL_ACTS; i++) if (bigo_rival_act(r, s, k, &act[i], now_ms) != BIGO_ACT_OK) v->rejected++;
            }
        }
        if (v->order >= 0 && !standing(s, v->order)) v->order = -1;
        walk(v, p, s);
        witness_ai_order_horde(OWNER(k), v->order, p->x, p->z);
        v->x = p->x; v->y = p->y; v->z = p->z;
    }
    if (sitting >= want || h->state == STATE_DEAD) return;
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) {   /* one a tick at most */
        BigoRival *v = &r->rivals[k];
        float x, y, z;
        if (v->slot || now_ms < v->next_ms) continue;
        if (!street_out(r, s, city, (float)rival_spawn_m(), now_ms ^ 0x5C1u, &x, &y, &z)) return;
        if (bigo_rival_spawn_at(r, s, k, 0, x, y + 0.5f, z, now_ms) > 0) say(r, "%s IS IN THE CITY, WITH A %s HORDE", v, now_ms);
        else v->next_ms = now_ms + 2000u;
        return;
    }
}
