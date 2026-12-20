/* vip_director.h -- PROTECT THE VIP on the SHANKPIT FPS server: 6v6, rounds, roles, extraction, breach charges, bots.
 *
 * Founder real-time, 2026-12-20: "can you work on something totally new in SHANKPIT engine? protect the VIP mode? give
 * it a full game treatment use shankpit fps server for server authoritative have it be 6 v 6 build out special levels
 * in the shankpit engine using the destructable terrain thoughtfully".
 *
 * shank_server --vip runs it (MODE_VIP). The server owns everything here; a client only draws PACKET_VIP_STATE. Every
 * number and decision is PARENA (stdlib/shankpit/vip_rules.prn -> vip_rules.c; the maps are vip_maps.prn, built by
 * vip_maps.h); this file is the state machine and the host half:
 *
 *   WARMUP     the seats fill: humans take a team (the one with fewer humans), bots take every empty seat to six a side.
 *              Anyone dead is back up two seconds later. Restarts when the first human arrives, so they get it all.
 *   FREEZE     every round: the walls stand again (brick_world_reset_match), the escort side's next player in the
 *              rotation is the VIP, everyone is on their spawn with their role's loadout and one breach charge, and
 *              nobody moves.
 *   LIVE       one life. The VIP walks; the round ends when the VIP holds an extraction zone long enough, dies, one
 *              side is wiped out or the clock runs out (vip-round-outcome).
 *   ROUND_END  the result on screen, points paid. After vip-half-rounds the sides swap (HALFTIME); first to
 *              vip-rounds-to-win takes the match; 6-6 plays a decider (vip-decider-escort-team escorts).
 *   MATCH_END  the MVP, then the next map in the rotation and a new warmup.
 *
 * BREACH CHARGES: hold USE (F) facing a breakable wall within reach for vip-breach-plant-ms; the charge sticks to the
 * wall, its fuse runs, and it goes off through local_game.h's explode_splash -- the same blast a rocket makes, so it
 * carves brick_world.h's cells (a hole a team walks through) and hurts anyone in the radius, owner included. The maps
 * put brick where a hole means a new route (vip_maps_gen.py's material language).
 *
 * THE BOTS fill every empty seat and play the objective: the VIP walks to the extraction that is shortest by path and
 * least watched; escorts screen round it; one escort and one assassin go and plant their side's authored breach; the
 * assassins split between the two zones and hunt what their team has seen. They see only what is in line of sight,
 * aim with a skill-dependent error and fire in bursts. They path on vip_nav.h's grid, which is rebuilt the moment a
 * wall comes down -- so a breach, once blown, is a route every bot uses.
 *
 * Include AFTER physics.h, net_sim.h, local_game.h and brick_world.h, in one translation unit (the server's main, a
 * test): it owns static state. */
#ifndef SHANKPIT_VIP_DIRECTOR_H
#define SHANKPIT_VIP_DIRECTOR_H

#include <string.h>
#include <math.h>
#include "vip_maps.h"
#include "vip_nav.h"

/* ---- the PARENA rules (vip_rules.c, generated) ---- */
int vip_team_size(void);
int vip_rounds_to_win(void);
int vip_half_rounds(void);
int vip_max_rounds(void);
int vip_warmup_ms(void);
int vip_freeze_ms(void);
int vip_round_ms(void);
int vip_round_end_ms(void);
int vip_halftime_ms(void);
int vip_match_end_ms(void);
int vip_health(void);
int vip_shield(void);
int vip_speed_permille(void);
int vip_weapon_allowed(int role, int weapon);
int vip_spawn_weapon(int role);
int vip_breach_charges(int role);
int vip_breach_fuse_ms(void);
int vip_breach_reach_cu(void);
int vip_breach_damage(void);
int vip_breach_radius_cu(void);
int vip_breach_plant_ms(void);
int vip_extract_hold_ms(void);
int vip_extract_decay_ms(void);
int vip_round_outcome(int vip_alive, int extracted, int escorts_alive, int assassins_alive, int ms_left);
int vip_escort_team(int round, int first_escort);
int vip_decider_escort_team(int kills_red, int kills_blue);
int vip_match_winner(int red, int blue, int rounds_played);
int vip_points_kill(void);
int vip_points_vip_kill(void);
int vip_points_extract(void);
int vip_points_escort_extract(void);
int vip_points_breach(void);
int vip_bot_engage_cu(void);
int vip_bot_aim_error_mdeg(int skill);
int vip_bot_reaction_ms(int skill);
int vip_bot_follow_cu(void);
int vip_bot_breachers(void);
int vip_bot_burst_ms(void);
int vip_bot_hold_zone_cu(void);
int vip_bot_retarget_ms(void);
int vip_bot_vip_lead_cells(void);
int vip_bot_vip_push_cu(void);
int vip_bot_holders_per_zone(void);

#define VIP_TICK_MS 16u
#define VIP_MAX_BOT_FIELDS 16

typedef struct {
    int active;
    float x, y, z, nx, nz;
    unsigned int blow_at;
    int owner, team;
} VipCharge;

/* a bot's working memory */
#define VIP_JOB_NONE    0
#define VIP_JOB_EXTRACT 1   /* the VIP: walk to an extraction */
#define VIP_JOB_FOLLOW  2   /* escort: screen the VIP */
#define VIP_JOB_BREACH  3   /* plant this side's authored breach */
#define VIP_JOB_HOLD    4   /* assassin: hold an extraction */
#define VIP_JOB_HUNT    5   /* go where the VIP was last seen */
typedef struct {
    int job, arg;                  /* arg: the zone, or the breach point */
    int breach_state;              /* 0 walking, 1 planting, 2 clearing out, 3 done */
    unsigned int job_until;        /* reconsider after this */
    unsigned int breach_deadline;
    float gx, gz;                  /* where it wants to be */
    int field;                     /* its slot in g_vip_bot_field, -1 none */
    unsigned int field_serial;
    float field_gx, field_gz;
    unsigned int field_at;
    int target;                    /* the enemy it is fighting, -1 none */
    unsigned int target_seen_at;   /* when it first saw this target (reaction time) */
    unsigned int burst_until, pause_until;
    float err_yaw, err_pitch;
    float last_x, last_z;
    unsigned int moved_at, unstick_until;
    float unstick_dir;
    int skill;
    unsigned int los_tick;         /* staggered sight checks */
    int visible[MAX_CLIENTS / 8 + 1];
} VipBot;

typedef struct {
    int active;
    int map;
    int phase;
    unsigned int phase_end;
    unsigned int round_deadline;
    unsigned int last_ms;
    int round;
    int first_escort;
    int escort_team;
    int score[2];
    int vip_pid;
    int vip_down;
    int round_winner;
    int reason;
    int match_winner;
    int mvp_pid;
    int extract_ms, extract_zone;
    int role[MAX_CLIENTS];
    int charges[MAX_CLIENTS];
    int points[MAX_CLIENTS];
    int prev_kills[MAX_CLIENTS];
    int kills_base[MAX_CLIENTS];
    int deaths_base[MAX_CLIENTS];
    int use_held_ms[MAX_CLIENTS];
    unsigned int dead_since[MAX_CLIENTS];
    int vip_rot[2];
    int match_kills[2];
    VipCharge ch[NET_VIP_MAX_CHARGES];
    float hx, hz;
    /* what the assassins know of the VIP */
    float vip_known_x, vip_known_z;
    unsigned int vip_known_at;
    int vip_goal_zone;             /* the zone the VIP is walking to (bots and the escorts' screen read it) */
    unsigned int rng;
    int had_human;
    int breaches_blown;            /* this match, for the log and the tests */
    int breaches_opened;
} VipGame;

static VipGame g_vip;
static VipBot g_vip_bot[MAX_CLIENTS];
static VipNavGrid g_vip_grid;
static VipNavField g_vip_zone_field[2];
static VipNavField g_vip_bot_field[VIP_MAX_BOT_FIELDS];
static int g_vip_bot_field_owner[VIP_MAX_BOT_FIELDS];

/* the host's hooks: how it puts a level into the world (the server's own apply also feeds sight, spawns...), and
   which player slots a bot may take (the server keeps slots bound to connected clients) */
static void (*g_vip_apply_level)(const CustomLevelData *lvl) = 0;
static int (*g_vip_slot_free)(int slot) = 0;
static inline void vip_director_set_hooks(void (*apply)(const CustomLevelData *), int (*slot_free)(int)) {
    g_vip_apply_level = apply;
    g_vip_slot_free = slot_free;
}

static inline unsigned int vip_rand(void) {
    g_vip.rng = g_vip.rng * 1664525u + 1013904223u;
    return g_vip.rng >> 8;
}
static inline float vip_randf(void) { return (float)(vip_rand() & 0xFFFF) / 65535.0f; }   /* 0..1 */

static inline int vip_team_valid(int t) { return t == 0 || t == 1; }
static inline int vip_alive(const PlayerState *p) { return p->active && p->state != STATE_DEAD && vip_team_valid(p->team_id); }
static inline int vip_escort_side(int team) { return team == g_vip.escort_team; }

/* ---- the level ---- */
static inline void vip_director_apply_level_default(const CustomLevelData *lvl) {
    static float x[LEVEL_BOXES_MAX], y[LEVEL_BOXES_MAX], z[LEVEL_BOXES_MAX], w[LEVEL_BOXES_MAX], h[LEVEL_BOXES_MAX],
                 d[LEVEL_BOXES_MAX], r[LEVEL_BOXES_MAX], g[LEVEL_BOXES_MAX], b[LEVEL_BOXES_MAX];
    static int mi[LEVEL_BOXES_MAX];
    for (int i = 0; i < lvl->count; i++) {
        x[i] = lvl->boxes[i].x; y[i] = lvl->boxes[i].y; z[i] = lvl->boxes[i].z;
        w[i] = lvl->boxes[i].w; h[i] = lvl->boxes[i].h; d[i] = lvl->boxes[i].d;
        r[i] = lvl->boxes[i].r; g[i] = lvl->boxes[i].g; b[i] = lvl->boxes[i].b;
        mi[i] = lvl->boxes[i].material_idx;
    }
    char names[LEVEL_BOXES_MAX_MATERIALS][CUSTOM_LEVEL_MATERIAL_NAME_LEN], shaders[LEVEL_BOXES_MAX_MATERIALS][CUSTOM_LEVEL_MATERIAL_NAME_LEN];
    float spec[LEVEL_BOXES_MAX_MATERIALS], shin[LEVEL_BOXES_MAX_MATERIALS], fric[LEVEL_BOXES_MAX_MATERIALS];
    for (int k = 0; k < lvl->material_count; k++) {
        snprintf(names[k], sizeof names[k], "%s", lvl->materials[k].name);
        snprintf(shaders[k], sizeof shaders[k], "%s", lvl->materials[k].shader_name);
        spec[k] = lvl->materials[k].specular; shin[k] = lvl->materials[k].shininess; fric[k] = lvl->materials[k].friction;
    }
    phys_set_custom_level_materials(names, shaders, spec, shin, fric, lvl->material_count);
    phys_set_custom_level(x, y, z, w, h, d, r, g, b, mi, lvl->count, lvl->ground_plane_enabled, lvl->ground_plane_squares);
    brick_world_init_from_level(lvl);
}

static inline void vip_nav_refresh(void) {
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    unsigned int serial = brick_world_commit_serial();
    if (g_vip_grid.built && g_vip_grid.serial == serial) return;
    vip_nav_build(&g_vip_grid, g_vip.hx, g_vip.hz, serial);
    for (int k = 0; k < 2 && k < vip_map_extract_count(g_vip.map); k++)
        vip_nav_field(&g_vip_grid, &g_vip_zone_field[k], (float)vip_map_extract(g_vip.map, k, 0),
                      (float)vip_map_extract(g_vip.map, k, 1));
}

static inline void vip_load_map(int map) {
    static CustomLevelData lvl;
    g_vip.map = vip_maps_clamp(map);
    vip_maps_build(&lvl, g_vip.map);
    if (g_vip_apply_level) g_vip_apply_level(&lvl);
    else vip_director_apply_level_default(&lvl);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    g_vip.hx = (float)vip_map_half_x(g_vip.map);
    g_vip.hz = (float)vip_map_half_z(g_vip.map);
    g_vip_grid.built = 0;
    vip_nav_refresh();
}

/* ---- seats ---- */
static inline int vip_count_team(int team, int humans_only, int bots_only) {
    int n = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &local_state.players[i];
        if (!p->active || p->team_id != team) continue;
        if (humans_only && p->is_bot) continue;
        if (bots_only && !p->is_bot) continue;
        n++;
    }
    return n;
}

static inline void vip_place(PlayerState *p, int side, int idx, unsigned int now) {
    int m = g_vip.map, c = vip_map_spawn_count(side);
    int k = idx % c, lap = idx / c;
    p->scene_id = SCENE_CUSTOM_LEVEL;
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    phys_respawn(p, now);
    p->scene_id = SCENE_CUSTOM_LEVEL;
    p->x = (float)vip_map_spawn(m, side, k, 0) + (float)lap * 5.0f;
    p->z = (float)vip_map_spawn(m, side, k, 1) + (float)lap * 3.0f;
    p->y = 0.5f;
    p->yaw = (float)vip_map_spawn(m, side, k, 2);
    p->pitch = 0.0f;
    p->vx = p->vy = p->vz = 0.0f;
    p->respawn_time = 0;
}

/* the role's loadout and health */
static inline void vip_equip(PlayerState *p, int role) {
    for (int w = 0; w < MAX_WEAPONS; w++) p->ammo[w] = WPN_STATS[w].ammo_max;
    p->current_weapon = vip_spawn_weapon(role);
    if (role == VIP_ROLE_VIP) {
        p->health = vip_health();
        p->shield = vip_shield();
        p->shield_regen_base = p->shield;
    }
}

static inline void vip_bot_reset(int i) {
    VipBot *b = &g_vip_bot[i];
    int skill = b->skill;
    memset(b, 0, sizeof *b);
    b->skill = skill;
    b->target = -1;
    b->field = -1;
    for (int k = 0; k < VIP_MAX_BOT_FIELDS; k++)
        if (g_vip_bot_field_owner[k] == i) { b->field = k; break; }
}

static inline int vip_spawn_bot(int team, unsigned int now) {
    for (int i = MAX_CLIENTS - 1; i >= 1; i--) {
        PlayerState *p = &local_state.players[i];
        if (p->active) continue;
        if (g_vip_slot_free && !g_vip_slot_free(i)) continue;
        memset(p, 0, sizeof *p);
        p->id = i;
        p->active = 1;
        p->is_bot = 1;
        p->team_id = team;
        p->scene_id = SCENE_CUSTOM_LEVEL;
        init_genome(&p->brain);
        g_vip.role[i] = VIP_ROLE_NONE;
        g_vip.points[i] = 0;
        g_vip.prev_kills[i] = 0;
        g_vip.kills_base[i] = 0;
        g_vip.deaths_base[i] = 0;
        g_vip_bot[i].skill = (int)(vip_rand() % 3) == 0 ? 2 : 1;   /* mostly NORMAL, a third HARD */
        vip_bot_reset(i);
        if (g_vip.phase == VIP_PHASE_WARMUP) {
            vip_place(p, team == g_vip.first_escort ? 0 : 1, vip_count_team(team, 0, 0) + 1, now);
        } else {
            p->state = STATE_DEAD;   /* a seat filled mid-round plays from the next round */
            p->health = 0;
            p->respawn_time = 0;
        }
        return i;
    }
    return -1;
}

static inline int vip_remove_bot(int team) {
    /* the dead first: a bot that is still in the fight finishes the round */
    for (int pass = 0; pass < 2; pass++)
        for (int i = MAX_CLIENTS - 1; i >= 1; i--) {
            PlayerState *p = &local_state.players[i];
            if (!p->active || !p->is_bot || p->team_id != team) continue;
            if (pass == 0 && p->state != STATE_DEAD) continue;
            if (pass == 1 && g_vip.phase == VIP_PHASE_LIVE) return 0;
            if (i == g_vip.vip_pid) continue;
            memset(p, 0, sizeof *p);
            p->id = i;
            p->team_id = -1;
            g_vip.role[i] = VIP_ROLE_NONE;
            return 1;
        }
    return 0;
}

/* every human on a team, every team at vip-team-size with bots */
static inline void vip_population(unsigned int now) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (!p->active || p->is_bot || vip_team_valid(p->team_id)) continue;
        int h0 = vip_count_team(0, 1, 0), h1 = vip_count_team(1, 1, 0);
        p->team_id = h0 < h1 ? 0 : (h1 < h0 ? 1 : (vip_count_team(0, 0, 0) <= vip_count_team(1, 0, 0) ? 0 : 1));
    }
    int size = vip_team_size();
    for (int t = 0; t < 2; t++) {
        while (vip_count_team(t, 0, 0) > size && vip_count_team(t, 0, 1) > 0)
            if (!vip_remove_bot(t)) break;
        while (vip_count_team(t, 0, 0) < size)
            if (vip_spawn_bot(t, now) < 0) break;
    }
}

/* ---- rounds ---- */
static inline void vip_set_phase(int phase, unsigned int now, int ms) {
    g_vip.phase = phase;
    g_vip.phase_end = now + (unsigned int)(ms > 0 ? ms : 0);
}

static inline void vip_next_round(unsigned int now) {
    g_vip.round++;
    if (g_vip.round <= vip_half_rounds() * 2) g_vip.escort_team = vip_escort_team(g_vip.round, g_vip.first_escort);
    else g_vip.escort_team = vip_decider_escort_team(g_vip.match_kills[0], g_vip.match_kills[1]);
    brick_world_reset_match();
    vip_nav_refresh();
    vip_population(now);
    memset(g_vip.ch, 0, sizeof g_vip.ch);
    g_vip.extract_ms = 0;
    g_vip.extract_zone = -1;
    g_vip.round_winner = -1;
    g_vip.reason = VIP_END_NONE;
    g_vip.vip_down = 0;
    g_vip.vip_known_at = 0;
    /* the VIP: the next escort in the rotation (by seat), humans and bots alike */
    int list[MAX_CLIENTS], n = 0;
    for (int i = 1; i < MAX_CLIENTS; i++)
        if (local_state.players[i].active && local_state.players[i].team_id == g_vip.escort_team) list[n++] = i;
    g_vip.vip_pid = n > 0 ? list[g_vip.vip_rot[g_vip.escort_team] % n] : -1;
    g_vip.vip_rot[g_vip.escort_team]++;
    /* places, roles, kit */
    int ei = 1, ai = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (!p->active || !vip_team_valid(p->team_id)) continue;
        int escort = vip_escort_side(p->team_id);
        int role = i == g_vip.vip_pid ? VIP_ROLE_VIP : (escort ? VIP_ROLE_ESCORT : VIP_ROLE_ASSASSIN);
        g_vip.role[i] = role;
        vip_place(p, escort ? 0 : 1, role == VIP_ROLE_VIP ? 0 : (escort ? ei++ : ai++), now);
        vip_equip(p, role);
        g_vip.charges[i] = vip_breach_charges(role);
        g_vip.use_held_ms[i] = 0;
        g_vip.prev_kills[i] = p->kills;
        if (p->is_bot) vip_bot_reset(i);
    }
    if (g_vip.vip_pid > 0) {
        g_vip.vip_known_x = local_state.players[g_vip.vip_pid].x;
        g_vip.vip_known_z = local_state.players[g_vip.vip_pid].z;
    }
    vip_set_phase(VIP_PHASE_FREEZE, now, vip_freeze_ms());
}

static inline void vip_start_match(unsigned int now) {
    g_vip.round = 0;
    g_vip.score[0] = g_vip.score[1] = 0;
    g_vip.match_kills[0] = g_vip.match_kills[1] = 0;
    g_vip.match_winner = -1;
    g_vip.mvp_pid = -1;
    g_vip.breaches_blown = g_vip.breaches_opened = 0;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        g_vip.points[i] = 0;
        g_vip.kills_base[i] = local_state.players[i].kills;
        g_vip.deaths_base[i] = local_state.players[i].deaths;
    }
    vip_next_round(now);
}

static inline void vip_end_round(int winner, int reason, unsigned int now) {
    g_vip.round_winner = winner;
    g_vip.reason = reason;
    if (vip_team_valid(winner)) g_vip.score[winner]++;
    if (reason == VIP_END_EXTRACTED) {
        for (int i = 1; i < MAX_CLIENTS; i++) {
            PlayerState *p = &local_state.players[i];
            if (!vip_alive(p) || !vip_escort_side(p->team_id)) continue;
            g_vip.points[i] += i == g_vip.vip_pid ? vip_points_extract() : vip_points_escort_extract();
        }
    }
    for (int i = 0; i < NET_VIP_MAX_CHARGES; i++) g_vip.ch[i].active = 0;
    printf("[VIP] round %d on %s: %s wins (%s) -- %d:%d\n", g_vip.round, vip_maps_name(g_vip.map),
           winner == 0 ? "RED" : "BLUE",
           reason == VIP_END_EXTRACTED ? "the VIP got out" : reason == VIP_END_VIP_KILLED ? "the VIP is dead" :
           reason == VIP_END_ASSASSINS_DOWN ? "every assassin down" : reason == VIP_END_ESCORTS_DOWN ? "the escort wiped" :
           "time", g_vip.score[0], g_vip.score[1]);
    vip_set_phase(VIP_PHASE_ROUND_END, now, vip_round_end_ms());
}

/* ---- the public face ---- */
static inline void vip_director_init(int map, unsigned int now) {
    memset(&g_vip, 0, sizeof g_vip);
    memset(g_vip_bot, 0, sizeof g_vip_bot);
    for (int k = 0; k < VIP_MAX_BOT_FIELDS; k++) g_vip_bot_field_owner[k] = -1;
    g_vip.active = 1;
    g_vip.rng = 0x51C0FFEEu ^ (unsigned int)map;
    g_vip.vip_pid = -1;
    g_vip.round_winner = -1;
    g_vip.match_winner = -1;
    g_vip.mvp_pid = -1;
    g_vip.extract_zone = -1;
    g_vip.first_escort = 0;
    g_vip.escort_team = 0;
    for (int i = 0; i < MAX_CLIENTS; i++) g_vip.role[i] = VIP_ROLE_NONE;
    local_state.game_mode = MODE_VIP;
    scene_set_game_mode(MODE_VIP);
    vip_load_map(map);
    vip_set_phase(VIP_PHASE_WARMUP, now, vip_warmup_ms());
    g_vip.last_ms = now;
    printf("[VIP] PROTECT THE VIP on %s (%d boxes), %dv%d, first to %d\n", vip_maps_name(g_vip.map),
           vip_map_box_count(g_vip.map), vip_team_size(), vip_team_size(), vip_rounds_to_win());
}

static inline int vip_director_map(void) { return g_vip.map; }
static inline int vip_director_active(void) { return g_vip.active; }

/* a human connects: a team now, a body in the warmup or at the next round */
static inline void vip_director_on_join(int pid, unsigned int now) {
    if (pid <= 0 || pid >= MAX_CLIENTS) return;
    PlayerState *p = &local_state.players[pid];
    p->scene_id = SCENE_CUSTOM_LEVEL;
    p->team_id = -1;
    p->is_bot = 0;
    g_vip.role[pid] = VIP_ROLE_NONE;
    g_vip.points[pid] = 0;
    g_vip.prev_kills[pid] = p->kills;
    g_vip.kills_base[pid] = p->kills;
    g_vip.deaths_base[pid] = p->deaths;
    vip_population(now);
    if (g_vip.phase == VIP_PHASE_WARMUP) {
        if (!g_vip.had_human) { g_vip.had_human = 1; vip_set_phase(VIP_PHASE_WARMUP, now, vip_warmup_ms()); }
        vip_place(p, p->team_id == g_vip.first_escort ? 0 : 1, vip_count_team(p->team_id, 0, 0), now);
    } else {
        p->state = STATE_DEAD;
        p->health = 0;
        p->respawn_time = 0;
    }
}

/* ---- breach charges ---- */
static inline void vip_plant(int pid, unsigned int now) {
    PlayerState *p = &local_state.players[pid];
    float reach = (float)vip_breach_reach_cu() * 0.01f;
    float r = -p->yaw * 0.0174533f, rp = p->pitch * 0.0174533f;
    float dx = sinf(r) * cosf(rp), dy = sinf(rp), dz = -cosf(r) * cosf(rp);
    float ey = p->y + EYE_HEIGHT;
    float hx, hy, hz, nx, ny, nz;
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    if (!trace_map_boxes(p->x, ey, p->z, p->x + dx * reach, ey + dy * reach, p->z + dz * reach, &hx, &hy, &hz, &nx, &ny, &nz))
        return;
    if (fabsf(ny) > 0.5f) return;                                     /* a floor or a roof, not a wall */
    int mat = vip_maps_material_at(g_vip.map, hx - nx * 0.6f, hy, hz - nz * 0.6f, 0.4f);
    if (mat < 0 || mat == VIP_MAT_METAL) return;                      /* metal never breaks */
    for (int k = 0; k < NET_VIP_MAX_CHARGES; k++) {
        VipCharge *c = &g_vip.ch[k];
        if (c->active) continue;
        c->active = 1;
        c->x = hx + nx * 0.25f; c->y = hy; c->z = hz + nz * 0.25f;
        c->nx = nx; c->nz = nz;
        c->blow_at = now + (unsigned int)vip_breach_fuse_ms();
        c->owner = pid;
        c->team = p->team_id;
        g_vip.charges[pid]--;
        g_vip.use_held_ms[pid] = 0;
        return;
    }
}

static inline void vip_blow(VipCharge *c, unsigned int now) {
    unsigned int before = brick_world_commit_serial();
    g_phys_blast_normal[0] = c->nx; g_phys_blast_normal[1] = 0.0f; g_phys_blast_normal[2] = c->nz;
    explode_splash(c->x, c->y, c->z, (unsigned char)SCENE_CUSTOM_LEVEL, c->owner, vip_breach_damage(),
                   (float)vip_breach_radius_cu() * 0.01f, WPN_MISSILE, now);
    g_phys_blast_normal[0] = g_phys_blast_normal[1] = g_phys_blast_normal[2] = 0.0f;
    g_vip.breaches_blown++;
    if (brick_world_commit_serial() != before) {
        g_vip.breaches_opened++;
        if (c->owner > 0 && c->owner < MAX_CLIENTS) g_vip.points[c->owner] += vip_points_breach();
    }
    c->active = 0;
}

/* ================================================================================================================
 * THE BOTS
 * ================================================================================================================ */
static inline float vip_yaw_to(float dx, float dz) { return atan2f(-dx, -dz) * (180.0f / 3.14159265f); }
static inline float vip_angle_diff(float a, float b) {
    float d = fmodf(a - b + 540.0f, 360.0f) - 180.0f;
    return d;
}

/* clear sight from a's eye to b's chest */
static inline int vip_can_see(const PlayerState *a, const PlayerState *b) {
    float ax = a->x, ay = a->y + EYE_HEIGHT, az = a->z;
    float bx = b->x, by = b->y + EYE_HEIGHT * 0.7f, bz = b->z;
    float hx, hy, hz, nx, ny, nz;
    if (!trace_map_boxes(ax, ay, az, bx, by, bz, &hx, &hy, &hz, &nx, &ny, &nz)) return 1;
    float d2 = (hx - ax) * (hx - ax) + (hz - az) * (hz - az);
    float t2 = (bx - ax) * (bx - ax) + (bz - az) * (bz - az);
    return d2 >= t2 - 1.0f;
}

static inline int vip_bot_field_slot(int pid) {
    VipBot *b = &g_vip_bot[pid];
    if (b->field >= 0 && g_vip_bot_field_owner[b->field] == pid) return b->field;
    for (int k = 0; k < VIP_MAX_BOT_FIELDS; k++) {
        int o = g_vip_bot_field_owner[k];
        if (o < 0 || !local_state.players[o].active || !local_state.players[o].is_bot) {
            g_vip_bot_field_owner[k] = pid;
            g_vip_bot_field[k].valid = 0;
            b->field = k;
            return k;
        }
    }
    return -1;
}

/* the VIP's choice: the zone nearest by path, avoiding one the assassins are seen standing on */
static inline int vip_pick_zone(const PlayerState *vip) {
    int best = 0, nz = vip_map_extract_count(g_vip.map);
    float best_score = 1e9f;
    for (int k = 0; k < nz && k < 2; k++) {
        int d = vip_nav_dist(&g_vip_grid, &g_vip_zone_field[k], vip->x, vip->z);
        if (d == VIP_NAV_FAR) continue;
        float ex = (float)vip_map_extract(g_vip.map, k, 0), ez = (float)vip_map_extract(g_vip.map, k, 1);
        float watch = 0.0f;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            const PlayerState *q = &local_state.players[i];
            if (!vip_alive(q) || vip_escort_side(q->team_id)) continue;
            float dx = q->x - ex, dz = q->z - ez;
            if (dx * dx + dz * dz < 60.0f * 60.0f && vip_can_see(vip, q)) watch += 30.0f;
        }
        float s = (float)d + watch;
        if (s < best_score) { best_score = s; best = k; }
    }
    return best;
}

static inline void vip_bot_choose_job(int pid, unsigned int now) {
    PlayerState *p = &local_state.players[pid];
    VipBot *b = &g_vip_bot[pid];
    int role = g_vip.role[pid];
    int m = g_vip.map;
    b->job_until = now + (unsigned int)vip_bot_retarget_ms();
    if (role == VIP_ROLE_VIP) {
        int k = vip_pick_zone(p);
        g_vip.vip_goal_zone = k;
        b->job = VIP_JOB_EXTRACT;
        b->arg = k;
        b->gx = (float)vip_map_extract(m, k, 0);
        b->gz = (float)vip_map_extract(m, k, 1);
        return;
    }
    if (b->job == VIP_JOB_BREACH && b->breach_state < 3 && now < b->breach_deadline) return;   /* finish it */
    /* my place in my side's list decides the standing job */
    int idx = 0;
    for (int i = 1; i < pid; i++)
        if (local_state.players[i].active && local_state.players[i].team_id == p->team_id && g_vip.role[i] == role) idx++;
    int want_role = role == VIP_ROLE_ESCORT ? 1 : 2;
    int nb = vip_map_breach_count(m);
    /* breachers: the first vip-bot-breachers of each side, while the round is young and they still hold a charge */
    if (idx < vip_bot_breachers() && g_vip.charges[pid] > 0 && b->breach_state == 0 && nb > 0) {
        int cand[8], nc = 0;
        for (int k = 0; k < nb && nc < 8; k++) if (vip_map_breach(m, k, 2) == want_role) cand[nc++] = k;
        if (nc > 0) {
            int k = cand[(g_vip.round + pid) % nc];
            b->job = VIP_JOB_BREACH;
            b->arg = k;
            b->breach_state = 0;
            b->breach_deadline = now + 14000u;
            b->gx = (float)vip_map_breach(m, k, 3);
            b->gz = (float)vip_map_breach(m, k, 4);
            return;
        }
    }
    const PlayerState *vip = g_vip.vip_pid > 0 ? &local_state.players[g_vip.vip_pid] : 0;
    if (role == VIP_ROLE_ESCORT) {
        if (vip && vip_alive(vip)) {
            /* screen the VIP's own route: most of the escort walks AHEAD of the VIP along the path it will take (so a
               blown breach changes where they go too), staggered, one either side; the last one guards the rear */
            const VipNavField *zf = &g_vip_zone_field[g_vip.vip_goal_zone & 1];
            int n_esc = 0;
            for (int i = 1; i < MAX_CLIENTS; i++)
                if (local_state.players[i].active && local_state.players[i].team_id == p->team_id && g_vip.role[i] == VIP_ROLE_ESCORT) n_esc++;
            float ax, az;
            if (idx == n_esc - 1 && n_esc >= 3) {
                /* rear guard: a few cells behind, toward where the VIP came from */
                vip_nav_walk(&g_vip_grid, zf, vip->x, vip->z, 3, &ax, &az);
                ax = vip->x - (ax - vip->x);
                az = vip->z - (az - vip->z);
            } else {
                int ahead = 5 + (idx % 3) * 4;     /* 20, 36, 52 units up the route */
                vip_nav_walk(&g_vip_grid, zf, vip->x, vip->z, ahead, &ax, &az);
                /* one either side of the line */
                float rx = ax - vip->x, rz = az - vip->z, rl = sqrtf(rx * rx + rz * rz);
                if (rl > 0.1f) {
                    float side = (idx % 2) ? 7.0f : -7.0f;
                    ax += -rz / rl * side;
                    az += rx / rl * side;
                }
            }
            b->job = VIP_JOB_FOLLOW;
            b->gx = ax;
            b->gz = az;
            b->job_until = now + 300u;   /* the VIP moves: keep up */
        } else {
            b->job = VIP_JOB_HUNT;
            b->gx = 0.0f; b->gz = 0.0f;
        }
        return;
    }
    /* assassins: two hold each zone, the rest hunt what the team has seen */
    int hunters_from = 1 + 2 * vip_bot_holders_per_zone();
    if (idx >= 1 && idx < hunters_from) {
        int k = (idx - 1) % 2;
        float ex = (float)vip_map_extract(m, k, 0), ez = (float)vip_map_extract(m, k, 1);
        /* stand out in front of the zone, toward the middle of the map, spread */
        float ax = -ex, az = -ez, al = sqrtf(ax * ax + az * az);
        if (al > 0.1f) { ax /= al; az /= al; }
        float side = ((idx - 1) / 2) ? 0.55f : -0.55f;
        float ca = cosf(side), sa = sinf(side);
        float ox = ax * ca - az * sa, oz = ax * sa + az * ca;
        float rad = (float)vip_bot_hold_zone_cu() * 0.01f;
        b->job = VIP_JOB_HOLD;
        b->arg = k;
        b->gx = ex + ox * rad;
        b->gz = ez + oz * rad;
        /* the VIP is known to be heading for the other zone, and close: go and help */
        if (g_vip.vip_known_at && now - g_vip.vip_known_at < 5000u) {
            int other = 1 - k;
            float ox2 = (float)vip_map_extract(m, other, 0) - g_vip.vip_known_x, oz2 = (float)vip_map_extract(m, other, 1) - g_vip.vip_known_z;
            if (ox2 * ox2 + oz2 * oz2 < 120.0f * 120.0f) {
                b->job = VIP_JOB_HUNT;
                b->gx = g_vip.vip_known_x; b->gz = g_vip.vip_known_z;
            }
        }
        return;
    }
    b->job = VIP_JOB_HUNT;
    if (g_vip.vip_known_at) { b->gx = g_vip.vip_known_x; b->gz = g_vip.vip_known_z; }
    else {   /* not seen yet: push toward the escort's spawn along the middle */
        b->gx = (float)vip_map_spawn(m, 0, 0, 0) * 0.5f;
        b->gz = (float)vip_map_spawn(m, 0, 0, 1) * 0.5f;
    }
}

/* walk toward (tx, tz) while facing yaw: the stick in the player's frame */
static inline void vip_bot_stick(PlayerState *p, float dx, float dz, float speed) {
    float l = sqrtf(dx * dx + dz * dz);
    if (l < 0.001f) { p->in_fwd = p->in_strafe = 0.0f; return; }
    dx /= l; dz /= l;
    float y = p->yaw * 0.0174533f;
    float fx = -sinf(y), fz = -cosf(y), rx = cosf(y), rz = -sinf(y);
    p->in_fwd = (dx * fx + dz * fz) * speed;
    p->in_strafe = (dx * rx + dz * rz) * speed;
}

static inline void vip_bot_think(int pid, unsigned int now) {
    PlayerState *p = &local_state.players[pid];
    VipBot *b = &g_vip_bot[pid];
    p->in_fwd = p->in_strafe = 0.0f;
    p->in_shoot = 0;
    p->in_jump = 0;
    p->in_use = 0;
    p->in_reload = 0;
    p->crouching = 0;
    if (!vip_alive(p)) return;
    int role = g_vip.role[pid];
    int live = g_vip.phase == VIP_PHASE_LIVE || g_vip.phase == VIP_PHASE_WARMUP;
    if (!live) return;

    /* ---- sight: who can I see (staggered: every fourth tick per bot) ---- */
    if (((now / VIP_TICK_MS) + (unsigned int)pid) % 4u == 0u) {
        memset(b->visible, 0, sizeof b->visible);
        float range = (float)vip_bot_engage_cu() * 0.01f;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            const PlayerState *q = &local_state.players[i];
            if (i == pid || !vip_alive(q) || q->team_id == p->team_id) continue;
            float dx = q->x - p->x, dz = q->z - p->z;
            if (dx * dx + dz * dz > range * range) continue;
            if (vip_can_see(p, q)) {
                b->visible[i >> 3] |= 1 << (i & 7);
                if (i == g_vip.vip_pid) {   /* the assassins share it */
                    g_vip.vip_known_x = q->x; g_vip.vip_known_z = q->z; g_vip.vip_known_at = now;
                }
            }
        }
    }
    /* the target: the VIP if an assassin can see them, else the nearest visible enemy */
    int target = -1;
    float tbest = 1e9f;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (!(b->visible[i >> 3] & (1 << (i & 7)))) continue;
        const PlayerState *q = &local_state.players[i];
        if (!vip_alive(q) || q->team_id == p->team_id) continue;
        float dx = q->x - p->x, dz = q->z - p->z, d = dx * dx + dz * dz;
        if (role == VIP_ROLE_ASSASSIN && i == g_vip.vip_pid) d *= 0.15f;
        if (d < tbest) { tbest = d; target = i; }
    }
    if (target != b->target) { b->target = target; b->target_seen_at = now; b->burst_until = 0; b->pause_until = 0; }

    /* ---- the job ---- */
    if (now >= b->job_until || b->job == VIP_JOB_NONE) vip_bot_choose_job(pid, now);
    float gx = b->gx, gz = b->gz;
    int planting = 0;
    if (b->job == VIP_JOB_BREACH) {
        int m = g_vip.map, k = b->arg;
        float wx = (float)vip_map_breach(m, k, 0), wz = (float)vip_map_breach(m, k, 1);
        float sx = (float)vip_map_breach(m, k, 3), sz = (float)vip_map_breach(m, k, 4);
        float dsx = sx - p->x, dsz = sz - p->z;
        if (now >= b->breach_deadline || g_vip.charges[pid] <= 0) {
            if (b->breach_state < 2) b->breach_state = 3;
        }
        if (b->breach_state == 0 && dsx * dsx + dsz * dsz < 3.0f * 3.0f) b->breach_state = 1;
        if (b->breach_state == 1) {
            if (g_vip.charges[pid] <= 0) { b->breach_state = 2; b->breach_deadline = now + (unsigned int)vip_breach_fuse_ms() + 400u; }
            else {
                planting = 1;
                p->yaw = vip_yaw_to(wx - p->x, wz - p->z);
                p->pitch = -8.0f;
                p->in_use = 1;
                gx = p->x; gz = p->z;
            }
        }
        if (b->breach_state == 2) {
            /* step back from the wall and wait for it */
            float ax = sx - wx, az = sz - wz, al = sqrtf(ax * ax + az * az);
            if (al > 0.1f) { ax /= al; az /= al; }
            gx = sx + ax * 16.0f; gz = sz + az * 16.0f;
            if (now >= b->breach_deadline) { b->breach_state = 3; b->job_until = now; }
        }
        if (b->breach_state == 3) { b->job = VIP_JOB_NONE; b->job_until = now; }
    }

    /* the VIP does not walk into a lane alone: it goes when an escort is ahead of it on the route (or none is left,
       or the clock says go now) */
    int hold = 0;
    float back_x = 0.0f, back_z = 0.0f;
    if (role == VIP_ROLE_VIP && g_vip.phase == VIP_PHASE_LIVE) {
        const VipNavField *zf = &g_vip_zone_field[b->arg & 1];
        int mine = vip_nav_dist(&g_vip_grid, zf, p->x, p->z), lead = 0, alive = 0;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            const PlayerState *q = &local_state.players[i];
            if (i == pid || !vip_alive(q) || q->team_id != p->team_id) continue;
            alive++;
            int d = vip_nav_dist(&g_vip_grid, zf, q->x, q->z);
            if (d != VIP_NAV_FAR && d + vip_bot_vip_lead_cells() < mine) lead++;
        }
        int left = now >= g_vip.round_deadline ? 0 : (int)(g_vip.round_deadline - now);
        float push = (float)vip_bot_vip_push_cu() * 0.01f / VIP_NAV_CELL;
        int near_zone = (float)mine <= push;
        if (alive > 0 && lead == 0 && left > 40000 && !near_zone) hold = 1;
        /* under the guns and not at the door: back away from the nearest enemy it can see, the escort takes the fight */
        if (target >= 0 && !near_zone && alive > 0 && left > 25000) {
            const PlayerState *q = &local_state.players[target];
            back_x = p->x - q->x; back_z = p->z - q->z;
            hold = 2;
        }
    }

    /* ---- the path ---- */
    float mx = 0.0f, mz = 0.0f;
    int moving = 0;
    if (!hold) {
        float dgx = gx - p->x, dgz = gz - p->z;
        float arrive = b->job == VIP_JOB_EXTRACT ? 1.0f : 4.0f;
        if (!planting && dgx * dgx + dgz * dgz > arrive * arrive) {
            int slot = vip_bot_field_slot(pid);
            if (slot >= 0) {
                VipNavField *f = &g_vip_bot_field[slot];
                float fdx = gx - b->field_gx, fdz = gz - b->field_gz;
                int stale = !f->valid || b->field_serial != g_vip_grid.serial || fdx * fdx + fdz * fdz > 36.0f;
                if (stale && (now - b->field_at >= 250u || b->field_serial != g_vip_grid.serial || !f->valid)) {
                    vip_nav_field(&g_vip_grid, f, gx, gz);
                    b->field_serial = g_vip_grid.serial;
                    b->field_gx = gx; b->field_gz = gz;
                    b->field_at = now;
                }
                float tx, tz;
                if (vip_nav_next(&g_vip_grid, f, p->x, p->z, 10, &tx, &tz)) {
                    mx = tx - p->x; mz = tz - p->z; moving = 1;
                } else {
                    mx = dgx; mz = dgz; moving = 1;   /* the last few units, or no path: straight at it */
                }
            }
        }
    }
    /* stuck: hardly moved in a second while trying to -> hop and slide sideways for a moment */
    if (moving) {
        float ddx = p->x - b->last_x, ddz = p->z - b->last_z;
        if (ddx * ddx + ddz * ddz > 1.0f) { b->last_x = p->x; b->last_z = p->z; b->moved_at = now; }
        else if (now - b->moved_at > 1000u && now >= b->unstick_until) {
            b->unstick_until = now + 500u;
            b->unstick_dir = (vip_rand() & 1) ? 1.0f : -1.0f;
            b->moved_at = now;
        }
    } else {
        b->last_x = p->x; b->last_z = p->z; b->moved_at = now;
    }

    /* ---- fight ---- */
    int weapon = role == VIP_ROLE_VIP ? WPN_MAGNUM : WPN_AR;
    if (target >= 0 && !planting) {
        const PlayerState *q = &local_state.players[target];
        float dx = q->x - p->x, dz = q->z - p->z, dist = sqrtf(dx * dx + dz * dz);
        if (role == VIP_ROLE_ESCORT && dist < 16.0f) weapon = WPN_SHOTGUN;
        if (role == VIP_ROLE_ASSASSIN && dist > 90.0f && b->job == VIP_JOB_HOLD) weapon = WPN_SNIPER;
        float aim_yaw = vip_yaw_to(dx, dz);
        float dy = (q->y + EYE_HEIGHT * 0.7f) - (p->y + EYE_HEIGHT);
        float aim_pitch = atan2f(dy, dist > 0.1f ? dist : 0.1f) * (180.0f / 3.14159265f);
        if (now >= b->burst_until && now >= b->pause_until) {
            /* a new burst: a fresh error, skill-sized */
            float e = (float)vip_bot_aim_error_mdeg(b->skill) * 0.001f;
            b->err_yaw = (vip_randf() * 2.0f - 1.0f) * e;
            b->err_pitch = (vip_randf() * 2.0f - 1.0f) * e * 0.5f;
            b->burst_until = now + (unsigned int)vip_bot_burst_ms();
            b->pause_until = b->burst_until + (unsigned int)vip_bot_burst_ms() / 2u;
        }
        float want = aim_yaw + b->err_yaw;
        float turn = vip_angle_diff(want, p->yaw);
        float rate = b->skill >= 2 ? 14.0f : 10.0f;
        if (turn > rate) turn = rate;
        if (turn < -rate) turn = -rate;
        p->yaw += turn;
        p->pitch = aim_pitch + b->err_pitch;
        int reacted = now - b->target_seen_at >= (unsigned int)vip_bot_reaction_ms(b->skill);
        if (reacted && now < b->burst_until && fabsf(vip_angle_diff(want, p->yaw)) < 6.0f) p->in_shoot = 1;
    } else if (!planting) {
        /* no fight: look where I walk */
        if (moving) {
            float want = vip_yaw_to(mx, mz);
            float turn = vip_angle_diff(want, p->yaw);
            if (turn > 12.0f) turn = 12.0f;
            if (turn < -12.0f) turn = -12.0f;
            p->yaw += turn;
        }
        p->pitch *= 0.8f;
    }
    p->yaw = fmodf(p->yaw + 360.0f, 360.0f);
    if (!vip_weapon_allowed(role, weapon)) weapon = vip_spawn_weapon(role);
    p->current_weapon = weapon;
    if (p->ammo[weapon] <= 0) p->in_reload = 1;

    /* ---- move ---- */
    if (moving) {
        float speed = target >= 0 && role != VIP_ROLE_VIP ? 0.75f : 1.0f;
        if (now < b->unstick_until) {
            float l = sqrtf(mx * mx + mz * mz);
            if (l > 0.01f) { float sx = -mz / l * b->unstick_dir, sz = mx / l * b->unstick_dir; mx = mx / l * 0.3f + sx; mz = mz / l * 0.3f + sz; }
            p->in_jump = 1;
        }
        vip_bot_stick(p, mx, mz, speed);
        /* a fighting bot works sideways a little so it is not a standing target */
        if (target >= 0 && role != VIP_ROLE_VIP) p->in_strafe += sinf((float)now * 0.004f + (float)pid) * 0.4f;
    } else if (hold == 2) {
        vip_bot_stick(p, back_x, back_z, 0.7f);   /* the VIP gives ground (the stick, in the frame it now faces) */
    } else if (target >= 0 && !planting) {
        p->in_strafe = sinf((float)now * 0.004f + (float)pid) * 0.6f;
    }
}

/* ================================================================================================================
 * THE TICK
 * ================================================================================================================ */

/* before the players move: the bots decide, the freeze holds, charges are planted */
static inline void vip_director_pre_tick(unsigned int now) {
    if (!g_vip.active) return;
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    vip_nav_refresh();
    if (g_vip.phase == VIP_PHASE_WARMUP) vip_population(now);
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (!p->active) continue;
        if (p->is_bot) vip_bot_think(i, now);
        if (g_vip.phase == VIP_PHASE_FREEZE || g_vip.phase == VIP_PHASE_ROUND_END || g_vip.phase == VIP_PHASE_HALFTIME ||
            g_vip.phase == VIP_PHASE_MATCH_END) {
            p->in_fwd = p->in_strafe = 0.0f;
            p->in_shoot = 0; p->in_jump = 0; p->in_use = 0; p->in_ability = 0; p->in_ability2 = 0;
            if (g_vip.phase == VIP_PHASE_FREEZE) { p->vx = 0.0f; p->vz = 0.0f; }
            continue;
        }
        if (g_vip.phase != VIP_PHASE_LIVE || !vip_alive(p)) { g_vip.use_held_ms[i] = 0; continue; }
        int role = g_vip.role[i];
        if (!vip_weapon_allowed(role, p->current_weapon)) p->current_weapon = vip_spawn_weapon(role);
        if (g_vip.charges[i] > 0 && p->in_use) {
            g_vip.use_held_ms[i] += (int)VIP_TICK_MS;
            if (g_vip.use_held_ms[i] >= vip_breach_plant_ms()) vip_plant(i, now);
        } else {
            g_vip.use_held_ms[i] = 0;
        }
    }
}

/* after the players moved and shot: the VIP's pace, the charges, the kills, the extraction, the round */
static inline void vip_director_post_tick(unsigned int now) {
    if (!g_vip.active) return;
    unsigned int dt = now - g_vip.last_ms;
    if (dt > 100u) dt = 100u;
    g_vip.last_ms = now;
    phys_set_scene(SCENE_CUSTOM_LEVEL);

    /* kills: every point and every team total comes from the engine's own kill count */
    int vip_was_alive = g_vip.vip_pid > 0 && !g_vip.vip_down;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (!p->active) continue;
        int dk = p->kills - g_vip.prev_kills[i];
        if (dk > 0 && g_vip.phase == VIP_PHASE_LIVE && vip_team_valid(p->team_id)) {
            g_vip.points[i] += dk * vip_points_kill();
            g_vip.match_kills[p->team_id] += dk;
            if (vip_was_alive && g_vip.vip_pid > 0 && local_state.players[g_vip.vip_pid].state == STATE_DEAD &&
                g_vip.role[i] == VIP_ROLE_ASSASSIN)
                g_vip.points[i] += vip_points_vip_kill() - vip_points_kill();
        }
        g_vip.prev_kills[i] = p->kills;
        if (p->state == STATE_DEAD) { if (!g_vip.dead_since[i]) g_vip.dead_since[i] = now; }
        else g_vip.dead_since[i] = 0;
    }

    switch (g_vip.phase) {
    case VIP_PHASE_WARMUP:
        /* back up two seconds after a warmup death */
        for (int i = 1; i < MAX_CLIENTS; i++) {
            PlayerState *p = &local_state.players[i];
            if (!p->active || !vip_team_valid(p->team_id) || p->state != STATE_DEAD) continue;
            if (g_vip.dead_since[i] && now - g_vip.dead_since[i] >= 2000u)
                vip_place(p, p->team_id == g_vip.first_escort ? 0 : 1, (int)(vip_rand() % 6u), now);
        }
        if (now >= g_vip.phase_end) vip_start_match(now);
        break;
    case VIP_PHASE_FREEZE:
        if (now >= g_vip.phase_end) {
            vip_set_phase(VIP_PHASE_LIVE, now, vip_round_ms());
            g_vip.round_deadline = now + (unsigned int)vip_round_ms();
        }
        break;
    case VIP_PHASE_LIVE: {
        PlayerState *vip = g_vip.vip_pid > 0 ? &local_state.players[g_vip.vip_pid] : 0;
        /* the VIP's pace */
        if (vip && vip_alive(vip)) {
            float cap = MAX_SPEED * (float)vip_speed_permille() * 0.001f;
            float s = sqrtf(vip->vx * vip->vx + vip->vz * vip->vz);
            if (s > cap && s > 0.0001f) { vip->vx *= cap / s; vip->vz *= cap / s; }
        }
        if (vip && vip->state == STATE_DEAD) g_vip.vip_down = 1;
        /* the charges */
        for (int k = 0; k < NET_VIP_MAX_CHARGES; k++)
            if (g_vip.ch[k].active && now >= g_vip.ch[k].blow_at) vip_blow(&g_vip.ch[k], now);
        /* extraction */
        int zone = -1;
        if (vip && vip_alive(vip)) {
            for (int k = 0; k < vip_map_extract_count(g_vip.map); k++) {
                float dx = vip->x - (float)vip_map_extract(g_vip.map, k, 0), dz = vip->z - (float)vip_map_extract(g_vip.map, k, 1);
                float r = (float)vip_map_extract(g_vip.map, k, 2);
                if (dx * dx + dz * dz <= r * r) { zone = k; break; }
            }
        }
        g_vip.extract_zone = zone;
        if (zone >= 0) g_vip.extract_ms += (int)dt;
        else {
            g_vip.extract_ms -= (int)((long)dt * vip_extract_decay_ms() / 1000);
            if (g_vip.extract_ms < 0) g_vip.extract_ms = 0;
        }
        int extracted = g_vip.extract_ms >= vip_extract_hold_ms();
        /* who is standing */
        int esc = 0, ass = 0;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            const PlayerState *p = &local_state.players[i];
            if (!vip_alive(p)) continue;
            if (vip_escort_side(p->team_id)) esc++; else ass++;
        }
        int ms_left = now >= g_vip.round_deadline ? 0 : (int)(g_vip.round_deadline - now);
        int vip_alive_now = vip && vip_alive(vip);
        int out = vip_round_outcome(vip_alive_now, extracted, esc, ass, ms_left);
        if (out) {
            int winner = out == 1 ? g_vip.escort_team : 1 - g_vip.escort_team;
            int reason = extracted ? VIP_END_EXTRACTED : !vip_alive_now ? (esc == 0 ? VIP_END_ESCORTS_DOWN : VIP_END_VIP_KILLED)
                       : ass == 0 ? VIP_END_ASSASSINS_DOWN : esc == 0 ? VIP_END_ESCORTS_DOWN : VIP_END_TIME;
            vip_end_round(winner, reason, now);
        }
        break;
    }
    case VIP_PHASE_ROUND_END:
        if (now >= g_vip.phase_end) {
            int mw = vip_match_winner(g_vip.score[0], g_vip.score[1], g_vip.round);
            if (mw >= 0) {
                g_vip.match_winner = mw;
                int best = -1, bp = -1000000;
                for (int i = 1; i < MAX_CLIENTS; i++)
                    if (local_state.players[i].active && vip_team_valid(local_state.players[i].team_id) && g_vip.points[i] > bp) {
                        bp = g_vip.points[i]; best = i;
                    }
                g_vip.mvp_pid = best;
                printf("[VIP] match on %s: %s %d:%d (MVP slot %d, %d points; %d charges, %d opened a wall)\n",
                       vip_maps_name(g_vip.map), mw == 0 ? "RED wins" : mw == 1 ? "BLUE wins" : "a draw",
                       g_vip.score[0], g_vip.score[1], best, bp, g_vip.breaches_blown, g_vip.breaches_opened);
                vip_set_phase(VIP_PHASE_MATCH_END, now, vip_match_end_ms());
            } else if (g_vip.round == vip_half_rounds()) {
                vip_set_phase(VIP_PHASE_HALFTIME, now, vip_halftime_ms());
            } else {
                vip_next_round(now);
            }
        }
        break;
    case VIP_PHASE_HALFTIME:
        if (now >= g_vip.phase_end) vip_next_round(now);
        break;
    case VIP_PHASE_MATCH_END:
        if (now >= g_vip.phase_end) {
            /* the next map, the next match */
            vip_load_map(g_vip.map + 1);
            g_vip.first_escort = 1 - g_vip.first_escort;
            for (int i = 1; i < MAX_CLIENTS; i++) {
                PlayerState *p = &local_state.players[i];
                if (!p->active || !vip_team_valid(p->team_id)) continue;
                g_vip.role[i] = VIP_ROLE_NONE;
                vip_place(p, p->team_id == g_vip.first_escort ? 0 : 1, (int)(vip_rand() % 6u), now);
            }
            g_vip.match_winner = -1;
            g_vip.mvp_pid = -1;
            g_vip.round = 0;
            g_vip.score[0] = g_vip.score[1] = 0;
            vip_set_phase(VIP_PHASE_WARMUP, now, vip_warmup_ms() / 2);
        }
        break;
    }
}

/* ---- the wire ---- */
static inline void vip_director_pack(NetVipState *s, unsigned int now) {
    memset(s, 0, sizeof *s);
    s->hdr.type = PACKET_VIP_STATE;
    s->map = (unsigned char)g_vip.map;
    s->phase = (unsigned char)g_vip.phase;
    s->round = (unsigned char)g_vip.round;
    s->escort_team = (unsigned char)g_vip.escort_team;
    s->score[0] = (unsigned char)g_vip.score[0];
    s->score[1] = (unsigned char)g_vip.score[1];
    s->vip_pid = g_vip.vip_pid > 0 ? (unsigned char)g_vip.vip_pid : 255;
    s->round_winner = vip_team_valid(g_vip.round_winner) ? (unsigned char)g_vip.round_winner : 255;
    s->reason = (unsigned char)g_vip.reason;
    s->match_winner = g_vip.match_winner >= 0 ? (unsigned char)g_vip.match_winner : 255;
    s->extract_zone = g_vip.extract_zone >= 0 ? (unsigned char)g_vip.extract_zone : 255;
    s->mvp_pid = g_vip.mvp_pid > 0 ? (unsigned char)g_vip.mvp_pid : 255;
    s->phase_left_ms = now < g_vip.phase_end ? g_vip.phase_end - now : 0;
    s->round_left_ms = g_vip.phase == VIP_PHASE_LIVE ? (now < g_vip.round_deadline ? g_vip.round_deadline - now : 0)
                     : (g_vip.phase == VIP_PHASE_FREEZE ? (unsigned int)vip_round_ms() : 0);
    s->extract_ms = (unsigned short)(g_vip.extract_ms > 65535 ? 65535 : g_vip.extract_ms);
    s->extract_need_ms = (unsigned short)vip_extract_hold_ms();
    if (g_vip.vip_pid > 0) {
        const PlayerState *v = &local_state.players[g_vip.vip_pid];
        s->vip_health = (short)(v->state == STATE_DEAD ? 0 : v->health + v->shield);
        s->vip_health_max = (short)(vip_health() + vip_shield());
    }
    s->rounds_to_win = (unsigned char)vip_rounds_to_win();
    s->half_rounds = (unsigned char)vip_half_rounds();
    int n = 0;
    for (int t = 0; t < 2; t++)
        for (int i = 1; i < MAX_CLIENTS && n < NET_VIP_MAX_SEATS; i++) {
            const PlayerState *p = &local_state.players[i];
            if (!p->active || p->team_id != t) continue;
            NetVipSeat *st = &s->seats[n++];
            st->pid = (unsigned char)i;
            st->team = (unsigned char)t;
            st->role = (unsigned char)g_vip.role[i];
            st->alive = p->state != STATE_DEAD;
            int k = p->kills - g_vip.kills_base[i], d = p->deaths - g_vip.deaths_base[i];
            st->kills = (unsigned char)(k < 0 ? 0 : (k > 255 ? 255 : k));
            st->deaths = (unsigned char)(d < 0 ? 0 : (d > 255 ? 255 : d));
            st->charges = (unsigned char)(g_vip.charges[i] < 0 ? 0 : g_vip.charges[i]);
            st->bot = (unsigned char)(p->is_bot ? 1 : 0);
            st->points = (short)g_vip.points[i];
        }
    s->seat_count = (unsigned char)n;
    int c = 0;
    for (int k = 0; k < NET_VIP_MAX_CHARGES; k++) {
        const VipCharge *ch = &g_vip.ch[k];
        if (!ch->active) continue;
        NetVipCharge *w = &s->charges[c++];
        w->x = ch->x; w->y = ch->y; w->z = ch->z; w->nx = ch->nx; w->nz = ch->nz;
        w->fuse_ms = (unsigned short)(now < ch->blow_at ? (ch->blow_at - now > 65535u ? 65535u : ch->blow_at - now) : 0);
        w->team = (unsigned char)ch->team;
    }
    s->charge_count = (unsigned char)c;
}

#endif /* SHANKPIT_VIP_DIRECTOR_H */
