/* bigo_sim.c -- `make sim-bigo`: BIG_O played by a bot, headless, to tune it.
 *
 * The real game: the generated city through the real physics, local_update (movement, the guns, the horde, the cars, the
 * shield), bigo_run_tick. Only brick damage, sound and drawing are missing. The bot plays with a person's limits: it sees
 * what is in front of it, reacts late, turns at a hand's speed, aims with an error, backs away from the crowd,
 * reloads, picks up shield packs, spends Flow, and plays the card it holds the way that card asks. Three skills. Nothing in
 * it knows the future. It does not drive or climb, so it never picks GETAWAY or CAR BOMB and says nothing about them.
 *
 * It takes a part or a power at random.
 *
 *   bigo_sim [seeds] [max seconds] [pick]     pick: -1 any (default), 0-2 that slot, 100+n always power n when offered (113+n
 *                                             part n), -2 no powers, parts only
 *   env HORDE=1 raises four at a time, HORDE=2 whenever it can (that is what brings THE DUCK), DUCK=1 (a line for each time he came),
 *   SWORD=1 (it plays with the katana: closes in, lets go near the beat, guards the side it reads), BLADES=pct (how many of The Men carry one; -1 nobody), HORDE=1 (it raises its horde whenever its biomatter pays for four),
 *   GIVE=n (start holding card n and take no other: compare one card with none, GIVE=-1),
 *   SKILL=0|1|2 (one skill only), TAPE=dir (every run on tape, as the client records yours: bigo_tape.h), CSV=1 (a line per run), CARDS=1 (how runs with each card went), FIRST=seed */
#include "../world/bigo_campus.h"
#include "../common/physics.h"
#include "rally_rules_host.h"
int street_car_pm(int kind, int what);   /* PARENA */
#include "local_game.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "shield_packs.h"
#include "bigo_tape.h"
#include "sword_world.h"
#include "sword_combo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int bigo_director_kill_memory_ms(void);
int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;   /* the host owns these */

static CustomLevelData L;
static BigoCity C;
static BigoRun R;
static unsigned g_rng = 1;
static int g_trace, g_horde, g_blade;
static float rnd(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (float)(g_rng & 0xFFFFFF) / 16777216.0f; }
static float rnds(void) { return rnd() * 2.0f - 1.0f; }
static float wrap(float a) { while (a > 180.0f) a -= 360.0f; while (a < -180.0f) a += 360.0f; return a; }

static void load(void) {
    static float f[12][LEVEL_BOXES_MAX];
    static int mi[LEVEL_BOXES_MAX];
    static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < L.count; i++) {
        const LevelBox *b = &L.boxes[i];
        const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z };
        for (int k = 0; k < 12; k++) f[k][i] = v[k];
        mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp;
    }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares);
    phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static int floor_hook(float x, float z, float *y) { return bigo_city_stand_y(&C, x, z, y); }
static int route_hook(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) {
    const PlayerState *h = &local_state.players[0]; int you = fabsf(h->x - tx) + fabsf(h->z - tz) < 12.0f;
    return bigo_city_route(&C, fx, fy, fz, tx, you ? h->y : 1e9f, tz, wx, wz);
}
static int bump_hook(float x, float y, float z) { return bigo_cars_bump(&local_state, x, y, z); }
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { katana_apply_damage(&s->players[0], &s->players[slot], amount, 0, now_ms, 3000u); }
static int sees(const PlayerState *a, float x, float y, float z) {
    float hx, hy, hz, nx, ny, nz;
    return !trace_map(a->x, a->y + EYE_HEIGHT, a->z, x, y, z, &hx, &hy, &hz, &nx, &ny, &nz);
}

/* a player: how good */
typedef struct { const char *name; int react_ms; float turn_deg_s, aim_err_deg; int look_m, beat_err_ms, read_pct; } Skill;   /* the last two: SWORD=1 */
static const Skill SKILLS[3] = { { "new", 550, 200.0f, 5.0f, 60, 260, 45 }, { "fair", 350, 320.0f, 2.6f, 85, 140, 70 }, { "good", 230, 520.0f, 1.3f, 110, 70, 88 } };

typedef struct { int target; unsigned seen_ms, next_think; float yaw, pitch, ex, ey, mvx, mvz; int stuck; float lx, lz; int crowd, touching; float near_m; int lead, come, guard; unsigned come_ms; float last_d; } Bot;
typedef struct { float fwd, str; int shoot, reload, jump, weapon, guard; } Pad;

/* the katana in its hands: wind up as they come within a stride, let go near the line, and turn to steel what it reads in time */
static void bot_sword(Bot *b, const Skill *k, Pad *p, unsigned t, float d, float off) {
    PlayerState *h = &local_state.players[0];
    SwordState *w = &h->sword;
    float left; int who, at = 0, come = sword_incoming(local_state.players, h, &left, &who), period = sword_timer(h, t, &at);
    float closing = (b->last_d - d) / 0.016f; b->last_d = d;
    if (closing < 0 || closing > 60.0f) closing = 0;
    if (come != b->come) { b->come = come; b->come_ms = t; b->guard = rnd() * 100.0f < (float)k->read_pct ? come + 1 : (int)(rnd() * 3.99f) + 1; }
    if (come >= 0 && t - b->come_ms >= (unsigned)k->react_ms * 2u / 3u) { p->guard = 1; w->want = (unsigned char)b->guard; return; }
    float then = d - closing * 0.12f;                                   /* where it will be when the blade gets there */
    if (w->phase == SWORD_WIND || w->phase == SWORD_READY) {
        int line = period > 0 ? ((at - b->lead) % period + period) % period : 0, soon = period > 0 && period - line < 420;
        int go = then < 5.6f && off < 45.0f && (line < 24 || (!soon && (w->phase == SWORD_READY || d < 3.0f)) || w->t > 30);
        p->shoot = !go;
    } else if (d - closing * 0.35f < 6.5f && off < 90.0f) { p->shoot = 1; b->lead = (int)(rnds() * (float)k->beat_err_ms); }
}

static void bot(Bot *b, const Skill *k, Pad *p, unsigned t) {
    PlayerState *h = &local_state.players[0];
    float dt = 0.016f;
    memset(p, 0, sizeof *p); p->weapon = -1;
    int gun = g_blade ? WPN_KATANA : WPN_MAGNUM;
    if (h->current_weapon != gun) p->weapon = gun;
    if (t >= b->next_think) {   /* eight times a second: whom, and which way */
        b->next_think = t + 125u;
        b->near_m = 999.0f; b->touching = 0;
        int best = -1; float bd = (float)(k->look_m * k->look_m);
        float push_x = 0, push_z = 0; int crowd = 0;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            int kind = bigo_run_target_kind(&local_state, i);
            if (!kind || kind == 3) continue;
            const PlayerState *q = &local_state.players[i];
            float dx = q->x - h->x, dz = q->z - h->z, d2 = dx * dx + dz * dz, d = sqrtf(d2) + 0.1f;
            if (d < b->near_m) b->near_m = d;
            if (d < 16.0f) b->touching++;
            if (d < 45.0f) { push_x -= dx / d * (45.0f - d); push_z -= dz / d * (45.0f - d); crowd++; }
            float off = fabsf(wrap(atan2f(-dx, -dz) * 57.29578f - b->yaw));
            float cost = d2 * (off > 60.0f && d > 18.0f ? 4.0f : 1.0f) * (i == b->target ? 0.6f : 1.0f);
            if (cost < bd && sees(h, q->x, q->y + 3.0f, q->z)) { bd = cost; best = i; }
        }
        if (best != b->target) { b->target = best; b->seen_ms = t; }
        b->ex = b->ex * 0.6f + rnds() * k->aim_err_deg; b->ey = b->ey * 0.6f + rnds() * k->aim_err_deg * 0.6f;
        b->crowd = crowd;
        if (R.have[BIGO_CARD_BUTCHER] && h->health + h->shield > 70 && crowd < 9) { push_x = -push_x; push_z = -push_z; }   /* wade in */
        else if (g_blade && best > 0) {                                  /* a blade has to get there, and a step back is as good as a guard */
            const PlayerState *q = &local_state.players[best]; float d = sqrtf(bd) + 0.1f, dx = (q->x - h->x) / d, dz = (q->z - h->z) / d;
            float tired = h->health + h->shield < 60 || b->touching > 5 ? 1.0f : 0.0f, in = d > 5.0f ? 1.0f : d < 3.4f ? -0.7f : 0.0f;
            if (!tired) { push_x = dx * 60.0f * in - dz * 14.0f; push_z = dz * 60.0f * in + dx * 14.0f; crowd = crowd ? crowd : 1; }
        }
        /* go where it is open and away from them; with nobody near, stroll along the street */
        float best_s = -1e9f; b->mvx = b->mvz = 0;
        int pack = -1; float pd = 1600.0f;
        for (int i = 0; i < SHIELD_PACK_MAX && h->shield < 70; i++) {
            const ShieldPack *sp = shield_packs_get(i);
            float d2 = (sp->x - h->x) * (sp->x - h->x) + (sp->z - h->z) * (sp->z - h->z);
            if (sp->active && d2 < pd) { pd = d2; pack = i; }
        }
        int strand = -1; float sd = 1600.0f;
        for (int i = 0; i < BIGO_STRANDS_MAX && b->touching < 3; i++) {
            const BigoStrand *q = &R.strands[i];
            float d2 = (q->x - h->x) * (q->x - h->x) + (q->z - h->z) * (q->z - h->z);
            if (q->strain && d2 < sd) { sd = d2; strand = i; }
        }
        for (int a = 0; a < 12; a++) {
            float ax = sinf((float)a * 0.5235988f), az = cosf((float)a * 0.5235988f), hx, hy, hz, nx, ny, nz, open = 24.0f;
            if (trace_map(h->x, h->y + 3.0f, h->z, h->x + ax * 24.0f, h->y + 3.0f, h->z + az * 24.0f, &hx, &hy, &hz, &nx, &ny, &nz))
                open = sqrtf((hx - h->x) * (hx - h->x) + (hz - h->z) * (hz - h->z));
            float s = open * 0.6f + (crowd ? (ax * push_x + az * push_z) * 0.5f : 0.0f) + (ax * h->vx + az * h->vz) * 6.0f + rnd() * 2.0f;
            if (open < 6.0f) s -= 60.0f;
            if (pack >= 0) { const ShieldPack *sp = shield_packs_get(pack); float d = sqrtf(pd) + 0.1f; s += ((sp->x - h->x) * ax + (sp->z - h->z) * az) / d * 40.0f; }
            if (strand >= 0 && pack < 0) { const BigoStrand *q = &R.strands[strand]; float d = sqrtf(sd) + 0.1f; s += ((q->x - h->x) * ax + (q->z - h->z) * az) / d * 22.0f; }
            if (s > best_s) { best_s = s; b->mvx = ax; b->mvz = az; }
        }
        float mx = h->x - b->lx, mz = h->z - b->lz;
        b->stuck = mx * mx + mz * mz < 0.5f ? b->stuck + 1 : 0; b->lx = h->x; b->lz = h->z;
        if (b->stuck > 4) p->jump = 1;
    }
    float wy = atan2f(-b->mvx, -b->mvz) * 57.29578f, wp = 0.0f;
    if (b->target > 0 && bigo_run_target_kind(&local_state, b->target)) {
        const PlayerState *q = &local_state.players[b->target];
        float dx = q->x - h->x, dz = q->z - h->z, d = sqrtf(dx * dx + dz * dz) + 0.1f;
        wy = atan2f(-dx, -dz) * 57.29578f + b->ex;
        wp = atan2f(q->y + 3.0f - (h->y + EYE_HEIGHT), d) * 57.29578f + b->ey;
        float off = fabsf(wrap(wy - b->yaw));
        if (g_blade) bot_sword(b, k, p, t, d, off);
        else if (t - b->seen_ms >= (unsigned)k->react_ms && off < 4.0f + 200.0f / d) p->shoot = 1;
    } else if (h->ammo[WPN_MAGNUM] < 5) p->reload = 1;
    int hold = 0, stand = 0;
    if (R.have[BIGO_CARD_DEADEYE] && b->target > 0 && b->near_m > 22.0f) { stand = 1; hold = R.still_ms < 720.0f; }
    if (R.have[BIGO_CARD_COLD_BLOOD]) hold |= R.ambush ? b->near_m > 45.0f : (h->shield < 30 && b->near_m > 14.0f);   /* step back, ready the ambush, come back */
    if (R.have[BIGO_CARD_METEOR] && b->touching >= 2) p->jump = 1;
    if (hold) p->shoot = 0;
    float step = k->turn_deg_s * dt, dy = wrap(wy - b->yaw);
    b->yaw = wrap(b->yaw + (dy > step ? step : dy < -step ? -step : dy));
    b->pitch += (wp - b->pitch) * 0.2f;
    /* the way it wants to go, in its own frame */
    float r = -b->yaw * 0.0174533f, fx = sinf(r), fz = -cosf(r), rx = cosf(r), rz = sinf(r);
    p->fwd = b->mvx * fx + b->mvz * fz; p->str = b->mvx * rx + b->mvz * rz;
    if (stand) p->fwd = p->str = 0.0f;
    if (g_blade && b->target > 0 && b->last_d < 22.0f && b->touching < 6 && h->health + h->shield > 45) {   /* they are here: stand, half a step in or back */
        p->fwd = b->last_d > 6.0f ? 0.35f : b->last_d < 3.0f ? -0.6f : 0.0f; p->str = 0.0f; p->jump = 0;
    }
    if (R.have[BIGO_CARD_BLOOD_PRICE] && R.flow < 100 && h->health > 75 && b->touching >= 4) bigo_run_fire_ultimate(&R, &local_state, b->yaw + 180.0f, t);
    if (R.phase == BIGO_PHASE_PLAY && bigo_run_tier(&R) >= 1 && (h->health < 45 || bigo_run_tier(&R) >= 2)) bigo_run_fire_ultimate(&R, &local_state, b->yaw + 180.0f, t);
}

/* a shot meets a raptor and a tigershark in their own shape, as in the client (main.c bigo_body_ray) */
static int its_body(const PlayerState *t, float ox, float oy, float oz, float dx, float dy, float dz, float *dist) {
    int i = (int)(t - local_state.players), part; float l = sqrtf(dx * dx + dy * dy + dz * dz), at, n[3]; if (l < 0.001f) return 0;
    BigoRaptor *a = bigo_raptor_of(&R.raptors, i); BigoShark *b = a ? NULL : bigo_shark_of(&R.sharks, i); if (!a && !b) return 0;
    dx /= l; dy /= l; dz /= l; part = a ? bigo_raptor_ray(a, ox, oy, oz, dx, dy, dz, 420.0f, &at) : bigo_shark_ray(b, ox, oy, oz, dx, dy, dz, 420.0f, &at); if (!part) return 0;
    float o[3] = { ox, oy, oz }, d[3] = { dx * at, dy * at, dz * at }, k; if (phys_solid_ray(o, d, &k, n) && k < 0.98f) return 0;
    *dist = at; if (a) a->hit_part = part; else b->hit_part = part; return part == (a ? 2 : 3) ? 2 : 1;
}
typedef struct { int sharks, sharks_down, shark_died, shark_cost, shark_s; int d_hurt, d_his, d_h0, d_h1, d_raised, d_came, d_down, d_hatched, d_broken, d_quacks, d_by; float d_at, d_s; int d_hp, d_max; float secs; int helis, helis_down, heli_died, heli_rounds, heli_missiles, heli_hits, squad_hits; int rigs, rigs_down, rig_hurt, rig_died; float rig_s; int kills, level, squads, men, packs, died; float lvl_s[24], night_s, drums_s; int k60, k120; int have[BIGO_CARD_COUNT], used[BIGO_CARD_COUNT], part[BIGO_PART_COUNT], came, fell; int brood, thrown[4]; long matter; int hurt[2], dna[BIGO_STRAINS], spl[BIGO_STRAINS], rockets; float low; } Out;

static int generator(void) { return R.part[BIGO_PART_GENERATOR]; }
static void floored(int slot, float dx, float dz, float push, unsigned until_ms) { bigo_throw_floor(&R, slot, dx, dz, push, until_ms); }

static void play(unsigned seed, const Skill *k, int max_s, int pick, Out *o) {
    memset(o, 0, sizeof *o);
    g_rng = seed * 2654435761u | 1u;
    srand(seed);
    static unsigned t = 1000;
    t += 100000u;
    local_init_match(1, MODE_ZOMBIES);
    bigo_city_init(&C, seed * 7919u); bigo_city_build(&C, &L, 0, 0); load();
    g_level_no_auto_traffic = 1;
    for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    PlayerState *h = &local_state.players[0];
    h->scene_id = SCENE_CUSTOM_LEVEL; h->in_vehicle = 0; h->vehicle_type = VEH_NONE;
    local_state.scene_id = SCENE_CUSTOM_LEVEL;
    local_state.story_phase = STORY_PHASE_PLAYING;
    phys_respawn(h, t);
    bigo_city_spawn(&C, &h->x, &h->y, &h->z);
    h->health = BIGO_HERO_MAX_HEALTH;
    witness_ai_reset(seed, t);
    bigo_raptors_feel(getenv("NO_RAPTORS") ? NULL : phys_solid_ray); bigo_sharks_feel(getenv("NO_SHARKS") ? NULL : phys_solid_ray); g_phys_body_ray_hook = its_body;
    bigo_squad_feel(phys_solid_ray); bigo_heli_feel(phys_solid_ray);      /* what they throw meets the city, and it flies round the houses */
    bigo_run_start(&R, seed, t, 0, damage_hook);
    R.blades = getenv("BLADES") ? atoi(getenv("BLADES")) : 0;
    phys_set_vehicle_bump_fn(bump_hook);
    witness_ai_set_floor_hook(floor_hook); witness_ai_set_route_hook(route_hook);
    witness_ai_set_kill_memory_ms((unsigned)bigo_director_kill_memory_ms());
    bigo_run_choose(&R, (int)(rnd() * 2.99f), t);
    int give = getenv("GIVE") ? atoi(getenv("GIVE")) : -2;
    if (give >= 0) bigo_run_give(&R, give);
    Bot b; memset(&b, 0, sizeof b); b.target = -1; b.yaw = h->yaw;
    char who[24]; snprintf(who, sizeof who, "bot %s", k->name);
    if (getenv("TAPE") && bigo_tape_start(getenv("TAPE"), C.seed, C.kind, who, t)) bigo_tape_built(0, 0, 0);
    BigoTapeHands hand; memset(&hand, 0, sizeof hand);
    unsigned played = 0; int hp = h->health + h->shield;
    while (R.phase != BIGO_PHASE_DEAD && played < (unsigned)max_s * 1000u) {
        if (R.phase == BIGO_PHASE_OFFER) {
            int c = (int)(rnd() * (float)R.choice_count);
            for (int n = 0; n < 8 && (R.choices[c] == BIGO_CARD_GETAWAY || R.choices[c] == BIGO_CARD_CAR_BOMB); n++) c = (c + 1) % R.choice_count;
            if (pick >= 100) for (int i = 0; i < R.choice_count; i++) if (R.choices[i] == pick - 100) c = i;
            if (pick >= 0 && pick < R.choice_count) c = pick;
            if (!bigo_run_choose(&R, c, t)) { printf("RUN STUCK: count %d choices %d %d %d c %d\n", R.choice_count, R.choices[0], R.choices[1], R.choices[2], c); break; }
            hand.take = c + 1;
            if (pick == -2 || give > -2) { memset(R.have, 0, sizeof R.have); if (give >= 0) bigo_run_give(&R, give); }
            continue;
        }
        t += 16u; played += 16u;
        if (g_trace && played % 10000u < 16u) printf("RUN %us hp %d+%d kills %d lvl %d wall %.1f\n", played / 1000u, h->health, h->shield, R.kills, R.level, (double)clock() / CLOCKS_PER_SEC);
        bigo_tape_tick(t);
        int flow_was = R.flow;
        Pad p; bot(&b, k, &p, t);
        if (flow_was >= 100 && R.flow <= flow_was - 100) hand.ult = flow_was / 100;
        if (bigo_duck_fear_pad(&R.duck, t, b.yaw, &p.fwd, &p.str)) p.shoot = p.jump = p.guard = p.reload = 0;
        local_update(p.fwd, p.str, b.yaw, b.pitch, p.shoot, p.weapon, p.jump, 0, p.reload, 0, p.guard, 0, NULL, t);
        int lv = R.level, had = R.biomatter, rise = 0;
        if (g_horde && played % 480u < 16u && (bigo_run_raise_check(&R, &local_state, &rise), rise >= (g_horde > 1 ? 1 : 4))) { bigo_run_raise_horde(&R, &local_state, t); had = R.biomatter; }
        if (g_trace && g_blade) {   /* what the blade did */
            static unsigned at; for (; at != g_sword.ev_n; at++) { const SwordEvent *e = &g_sword.ev[at % SWORD_EVENTS]; static const char *const N[9] = { "", "swing", "flesh", "guarded", "parry", "wall", "broken", "kept", "wind" };
                if (e->kind == SWORD_EV_SWING && b.target > 0) { const PlayerState *q = &local_state.players[b.target]; float dx = q->x - h->x, dz = q->z - h->z;
                    printf("AT %.2f target %.1f m, %.0f deg off, going %.1f m/s, dy %.1f, side %d len %d\n", (double)played / 1000.0, sqrtf(dx * dx + dz * dz), wrap(atan2f(-dx, -dz) * 57.29578f - b.yaw), sqrtf(q->vx * q->vx + q->vz * q->vz) / 0.016f, q->y - h->y, h->sword.side, h->sword.len); }
                printf("SW %.2f %s by %d on %d dmg %d hp %d\n", (double)played / 1000.0, N[e->kind], e->by, e->on, e->damage, e->on >= 0 && e->on < MAX_CLIENTS ? local_state.players[e->on].health : 0); }
            if (played % 1008u < 16u) printf("SW %.2f me hp %d+%d phase %d near %.1f crowd %d touching %d combo %d\n", (double)played / 1000.0, h->health, h->shield, h->sword.phase, b.near_m, b.crowd, b.touching, g_groove.f[0].combo);
        }
        bigo_run_tick(&R, &local_state, &C, t);
        o->matter += R.biomatter - had;
        for (; lv < R.level && lv < 24; lv++) o->lvl_s[lv] = (float)played / 1000.0f;
        if (played == 60000u) o->k60 = R.kills;
        if (played == 120000u) o->k120 = R.kills;
        int now = h->health + h->shield;
        if (now < hp) { if (R.rig_hit_ms == t) o->rig_hurt += hp - now; else o->hurt[R.hp_men ? 1 : 0] += hp - now; }
        if (bigo_rig_fighting(&R.rig)) o->rig_s += 0.016f;
        if (h->health < 40) o->low += 0.016f;
        if (R.duck.came && !o->d_came) { o->d_came = 1; o->d_at = (float)played / 1000.0f; }
        if (bigo_duck_fighting(&R.duck)) { if (!o->d_max) { o->d_h0 = bigo_run_horde(&R); o->d_raised = -R.brood_raised; } o->d_h1 = bigo_run_horde(&R); if (now < hp) { o->d_hurt += hp - now; if (R.duck_hit_ms == t) o->d_his += hp - now; } o->d_s += 0.016f; o->d_hp = R.duck.hp; o->d_max = R.duck.max_hp; }
        hp = now;
        if (R.music_going && o->night_s <= 0) o->night_s = (float)played / 1000.0f;
        if (R.music_going && R.music_chase) o->drums_s += 0.016f;
        if (bigo_city_needs_refresh(&C, h->x, h->z) || bigo_campus_needs(&C, h->x, h->y, h->z)) { C.fy = h->y; bigo_city_build_at(&C, &L, h->x, h->z); load(); bigo_tape_built(h->x, h->z, 1); }
        hand.cam_yaw = b.yaw; hand.cam_pitch = b.pitch; hand.buttons = tape_buttons(p.jump, 0, p.shoot, p.reload, 0, rise >= 4, 0, 0, 0);
        bigo_tape_world(&local_state, &R, &C, &hand);
        hand.take = hand.ult = 0;
    }
    bigo_tape_stop(&R, R.phase == BIGO_PHASE_DEAD ? BIGO_TAPE_DIED : BIGO_TAPE_LEFT);
    o->secs = (float)played / 1000.0f; o->kills = R.kills; o->level = R.level; o->squads = R.men_squads; o->men = R.men_killed; o->packs = R.packs_taken;
    o->died = R.phase == BIGO_PHASE_DEAD; o->rockets = R.launcher;
    for (int i = 0; i < BIGO_STRAINS; i++) { o->dna[i] = R.harvested[i]; o->spl[i] = R.spliced[i]; }
    for (int i = 0; i < BIGO_PART_COUNT; i++) o->part[i] = R.part[i];
    o->brood = R.brood_raised; o->thrown[0] = R.throws_yours; o->thrown[1] = R.bowled; o->thrown[2] = R.throws_theirs; o->thrown[3] = R.throws_spoiled;
    o->d_down = R.duck.killed; o->d_hatched = R.duck.hatched; o->d_broken = R.duck.broken; o->d_quacks = R.duck.quacks; o->d_by = o->died && bigo_duck_fighting(&R.duck);
    o->helis = R.heli.came; o->helis_down = R.heli.killed; o->heli_died = o->died && R.heli_hit_ms && R.end_ms - R.heli_hit_ms < 1200u; o->heli_rounds = R.heli.rounds; o->heli_missiles = R.heli.launched; o->heli_hits = R.heli.hits; o->squad_hits = R.squad.hits;
    o->sharks = R.sharks.came; o->sharks_down = R.sharks.killed; o->shark_died = o->died && R.shark_hit_ms && R.end_ms - R.shark_hit_ms < 1200u; o->shark_cost = R.sharks.cost; o->shark_s = R.sharks.lived_s;
    o->rigs = R.rig.woken; o->rigs_down = R.rig.killed; o->rig_died = o->died && R.rig_hit_ms && R.end_ms - R.rig_hit_ms < 1200u;
    o->came = R.rivals_came; o->fell = R.rivals_killed;
    for (int i = 0; i < BIGO_CARD_COUNT; i++) { o->have[i] = R.have[i]; o->used[i] = R.card_used[i]; }
}

static int cmpf(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static float med(float *v, int n) { if (!n) return 0; qsort(v, (size_t)n, sizeof *v, cmpf); return v[n / 2]; }

int main(int argc, char **argv) {
    int seeds = argc > 1 ? atoi(argv[1]) : 12, max_s = argc > 2 ? atoi(argv[2]) : 420, pick = argc > 3 ? atoi(argv[3]) : -1;
    int only = getenv("SKILL") ? atoi(getenv("SKILL")) : -1, first = getenv("FIRST") ? atoi(getenv("FIRST")) : 1;
    if (seeds > 256) seeds = 256;
    static Out o[256];
    setvbuf(stdout, NULL, _IOLBF, 0);
    phys_set_street_car_rules(street_car_pm);
    rally_rules_install();   /* without them The Men's cars never leave the kerb */
    int trace = getenv("TRACE") != NULL; g_trace = trace; g_horde = getenv("HORDE") ? atoi(getenv("HORDE")) : 0; g_blade = getenv("SWORD") != NULL;
    if (g_blade) { groove_host_install(local_state.players, sword_combo_phase); groove_host_set_enabled(1); sword_combo_install(); }
    sword_world_install(&local_state); g_sword_world.down = sword_combo_down;
    g_sword_world.hurt = &R.blade_hurt; g_sword_world.generator = generator; g_sword_world.floor_ = floored;
    for (int sk = 0; sk < 3; sk++) {
        if (only >= 0 && sk != only) continue;
        for (int i = 0; i < seeds; i++) {
            play((unsigned)(first + i), &SKILLS[sk], max_s, pick, &o[i]);
            if (getenv("CSV")) printf("RUN %s seed %d: %.0f s%s, %d kills, level %d, first card %.0f s, second %.0f s, %d squads (%d Men killed), hurt %d by the horde %d by The Men\n",
                SKILLS[sk].name, first + i, o[i].secs, o[i].died ? "" : " (alive)", o[i].kills, o[i].level + 1, o[i].lvl_s[0], o[i].lvl_s[1], o[i].squads, o[i].men, o[i].hurt[0], o[i].hurt[1]);
        }
        float v[256]; int n = 0, dead = 0, d60 = 0; long hz = 0, hm = 0;
        for (int i = 0; i < seeds; i++) { v[n++] = o[i].secs; dead += o[i].died; d60 += o[i].died && o[i].secs < 60.0f; hz += o[i].hurt[0]; hm += o[i].hurt[1]; }
        float q1, q3, m = med(v, n); q1 = v[n / 4]; q3 = v[n * 3 / 4];
        { float sq = 0, mk = 0; for (int i = 0; i < seeds; i++) { sq += (float)o[i].squads; mk += (float)o[i].men; }
          printf("   The Men: %.1f squads a run, %.1f of them killed\n", sq / (float)seeds, mk / (float)seeds); }
        printf("SKILL %-4s  lives %.0f s (quarter under %.0f, quarter over %.0f), %d of %d died, %d inside a minute; %ld%% of the damage from The Men\n",
               SKILLS[sk].name, m, q1, q3, dead, seeds, d60, hz + hm ? hm * 100 / (hz + hm) : 0);
        printf("   offer n at (s, runs that got it):");
        for (int l = 0; l < 12; l++) { n = 0; for (int i = 0; i < seeds; i++) if (o[i].lvl_s[l] > 0) v[n++] = o[i].lvl_s[l]; if (n) { m = med(v, n); printf(" %d:%.0f(%d)", l + 1, m, n); } }
        n = 0; for (int i = 0; i < seeds; i++) if (o[i].k60) v[n++] = (float)o[i].k60;
        m = med(v, n); printf("\n   kills by 60 s %.0f", m);
        n = 0; for (int i = 0; i < seeds; i++) if (o[i].k120) v[n++] = (float)o[i].k120;
        m = med(v, n); printf(", by 120 s %.0f\n", m);
        printf("   Zombie Night comes in at (s):");
        { float dr = 0, nt = 0; for (int i = 0; i < seeds; i++) { printf(" %.0f", o[i].night_s); if (o[i].night_s > 0) { dr += o[i].drums_s; nt += o[i].secs - o[i].night_s; } }
          printf("; its drums play %.0f%% of it\n", (double)(100.0f * dr / (nt + 0.01f))); }
        printf("   DNA a run:");
        for (int k = 1; k < BIGO_STRAINS; k++) { int u = 0, w = 0; for (int i = 0; i < seeds; i++) { u += o[i].dna[k]; w += o[i].spl[k]; } printf(" %s %.1f (%.1f spliced)", bigo_run_strain_name(k), (double)u / seeds, (double)w / seeds); }
        { int u = 0; for (int i = 0; i < seeds; i++) u += o[i].rockets; printf("; launcher found in %d\n", u); }
        { int u = 0, w = 0, c = 0; for (int i = 0; i < seeds; i++) { u += o[i].came; w += o[i].fell; for (int k = 0; k < BIGO_CARD_COUNT; k++) c += o[i].have[k]; }
          printf("   scientists a run: %.1f came, %.1f killed; powers held at the end %.1f; parts:", (double)u / seeds, (double)w / seeds, (double)c / seeds);
          for (int k = 0; k < BIGO_PART_COUNT; k++) { int l = 0; for (int i = 0; i < seeds; i++) l += o[i].part[k]; printf(" %s %.1f", bigo_run_part_name(k), (double)l / seeds); }
          printf("\n"); }
        { float b = 0, m2 = 0, sec = 0; for (int i = 0; i < seeds; i++) { b += (float)o[i].brood; m2 += (float)o[i].matter; sec += o[i].secs; }
          printf("   your horde: %.1f raised a run; %.0f biomatter a minute", b / (float)seeds, m2 * 60.0f / (sec + 1.0f));
          for (int k = 0; k < 4; k++) { float v2 = 0; for (int i = 0; i < seeds; i++) v2 += (float)o[i].thrown[k]; printf("%s %.1f%s", k ? "," : "; throws:", v2 / (float)seeds, k == 0 ? " yours" : k == 1 ? " bowled over" : k == 2 ? " theirs" : " spoiled\n"); } }
        { int c = 0, d = 0, k = 0, n = 0, m2 = 0, h = 0, g = 0; for (int i = 0; i < seeds; i++) { c += o[i].helis; d += o[i].helis_down; k += o[i].heli_died; n += o[i].heli_rounds; m2 += o[i].heli_missiles; h += o[i].heli_hits; g += o[i].squad_hits; }
          printf("   their helicopter: came %d times in %d runs, shot down %d, killed the player %d; %d rounds and %d missiles, of which %d hit; %d grenades that hurt\n", c, seeds, d, k, n, m2, h, g); }
        { int c = 0, d = 0, k = 0, m2 = 0, e = 0, l = 0; for (int i = 0; i < seeds; i++) { e += o[i].shark_cost; l += o[i].shark_s; c += o[i].sharks; d += o[i].sharks_down; k += o[i].shark_died; m2 += o[i].sharks > 0; } printf("   tigersharks: %d in %d of %d runs, killed %d, they killed the player %d times; one lives %.0f s and costs %.0f health\n", c, m2, seeds, d, k, (float)l / (float)(d ? d : 1), (float)e / (float)(c ? c : 1)); }
        { int w = 0, d = 0, h = 0, k = 0, m2 = 0; float sec = 0; for (int i = 0; i < seeds; i++) { w += o[i].rigs; m2 += o[i].rigs > 0; d += o[i].rigs_down; h += o[i].rig_hurt; k += o[i].rig_died; sec += o[i].rig_s; }
          printf("   BIG RIG: woken in %d of %d runs, scrapped %d, killed the player %d; %.0f s of fight and %.0f damage for each one woken\n", m2, seeds, d, k, sec / (float)(w ? w : 1), (float)h / (float)(w ? w : 1)); }
        { int c = 0, w = 0, by = 0, e = 0, q = 0; float sec = 0, at = 0, left = 0; int nl = 0;
          for (int i = 0; i < seeds; i++) if (o[i].d_came) { c++; w += o[i].d_down; by += o[i].d_by; e += o[i].d_hatched; q += o[i].d_quacks; sec += o[i].d_s; at += o[i].d_at; if (!o[i].d_down && o[i].d_max) { left += (float)o[i].d_hp / (float)o[i].d_max; nl++; } }
          if (c) printf("   THE DUCK: came in %d of %d runs (at %.0f s), beaten %d, the run ended with him there %d (he had %.0f%% left); %.0f s of fight, %.1f quacks and %.1f dragons each time\n", c, seeds, at / (float)c, w, by, nl ? 100.0f * left / (float)nl : 0.0f, sec / (float)c, (float)q / (float)c, (float)e / (float)c);
          if (getenv("DUCK")) for (int i = 0; i < seeds; i++) if (o[i].d_came) printf("   duck seed %d: at %.0f s, %.0f s of it, %d/%d, %s, %d quacks, %d dragons; you lost %d (%d to him); your horde %d to %d; run %.0f s level %d\n", first + i, o[i].d_at, o[i].d_s, o[i].d_hp, o[i].d_max, o[i].d_down ? "beaten" : o[i].d_by ? "died to him" : "?", o[i].d_quacks, o[i].d_hatched, o[i].d_hurt, o[i].d_his, o[i].d_h0, o[i].d_h1, o[i].secs, o[i].level + 1); }
        if (getenv("GIVE")) { int g = atoi(getenv("GIVE")); long u = 0; for (int i = 0; g >= 0 && i < seeds; i++) u += o[i].used[g];
            printf("   GIVE %s: used %.1f times a run\n", bigo_run_card_name(g), (double)u / seeds); }
        if (getenv("CARDS"))
            for (int c = 0; c < BIGO_CARD_COUNT; c++) {
                float w[256], x[256]; int a = 0, z = 0;
                for (int i = 0; i < seeds; i++) if (o[i].have[c]) w[a++] = o[i].secs; else x[z++] = o[i].secs;
                float mw = med(w, a), mx = med(x, z);
                printf("   %-20s in %3d runs: lived %.0f s, without it %.0f s\n", bigo_run_card_name(c), a, mw, mx);
            }
    }
    return 0;
}
