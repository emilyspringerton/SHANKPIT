/* mission_director.h -- BIG_O's missions in the world, on the SHANKPIT FPS server. First: Act I, Mission 1, "Clean Up
 * Your Math" (BIG_O docs/a1m1.md, Dr. Thorne's disciplinary reprimand).
 *
 * Founder real-time, 2026-12-20: "we have a sandbox world but we don't have anything that's going on in it right now.
 * We have missions, but we need to wire them all up." The mission's rulebook already existed -- mission.c: the
 * night-shift clock, the smock, the PIN, the drive, the escape, every fail -- but only as phone-menu buttons in local
 * story mode. This runs the same rulebook server-authoritatively in a real level, with real people in it:
 *
 *   BRIEFING  the night starts in the off-books basement; the brief is on screen; the clock waits (mis-briefing-ms).
 *   LIVE      the night-shift clock runs on the BIG_O clock (one minute a second, 23:00 -> 03:00). Everything is a place
 *             you walk to and press USE (F): the service elevator, the laundry chute (the smock), the Room 404 terminal
 *             (insert / swap the drive), the janitor's cart (a mop), the centrifuge terminal (upload). The PIN is read
 *             over the supervisor's shoulder: stand behind him at his terminal, look at the screen, hold USE.
 *   RESULT    MISSION COMPLETE or FAILED (mission.c's reason), then a fresh night.
 *
 * THE PEOPLE are bots in player slots, so every client already draws them: the SUPERVISOR keeps his shift
 * (mis-sup-on-duty: at the terminal, on break, back) and walks between his desk and the break room couch; three LAB
 * TECHS make their rounds of the Sector-2 benches and are witness_sim's NPCs -- they decide whether a wrong costume, a
 * swung knife or a lean over a shoulder is noticed, and Decorum (the brief's "security suspicion") follows. They walk
 * on vip_nav.h's grid, like PROTECT THE VIP's bots.
 *
 * Where a person stands decides their witness zone (mission_maps.prn's rectangles: the hallway is GENERATOR, Sector-2 is
 * LAB), and the zone is what mission.c's checks read -- so "the laundry chute is in the maintenance hallway" is now
 * literally true. Every number is PARENA (stdlib/shankpit/mission_rules.prn); the level is mission_maps.prn.
 *
 * Include AFTER physics.h, net_sim.h and local_game.h, in one translation unit (the server's main, a test): it owns
 * static state. */
#ifndef SHANKPIT_MISSION_DIRECTOR_H
#define SHANKPIT_MISSION_DIRECTOR_H

#include <string.h>
#include <stdarg.h>
#include <math.h>
#include "mission.h"
#include "mission_maps.h"
#include "vip_nav.h"

/* ---- the PARENA rules (mission_rules.c, generated) ---- */
int mis_ms_per_minute(void);
int mis_briefing_ms(void);
int mis_result_ms(void);
int mis_max_crew(void);
int mis_interact_cu(void);
int mis_surf_cu(void);
int mis_surf_hold_ms(void);
int mis_surf_behind_permille(void);
int mis_surf_look_permille(void);
int mis_observe_every_min(void);
int mis_observe_gap_ms(void);
int mis_gear_linger_ms(void);
int mis_sup_on_duty(int minute);
int mis_sup_walk_permille(void);
int mis_sup_arrive_cu(void);
int mis_tech_sight_cu(void);
int mis_tech_cone_permille(void);
int mis_tech_count(void);
int mis_tech_vigilance(int k);
int mis_tech_arrogance(int k);
int mis_tech_walk_permille(void);
int mis_tech_pause_ms(int k, int n);
int mis_xp_complete(void);
int mis_witness_seed(void);

#define MIS_TICK_MS 16u
#define MIS_MAX_TECH_WP 16
#define MIS_NPC_MAX NET_MIS_MAX_NPCS

typedef struct {
    int pid;                 /* the player slot it walks in */
    int kind;                /* MIS_NPC_* */
    int wnpc;                /* witness_sim NPC id (techs), -1 */
    int wp, stops;           /* tech: the waypoint it is walking to, how many it has stood at */
    unsigned int pause_until;
} MisNpc;

typedef struct {
    int active;
    int map;
    int phase;
    unsigned int phase_end;
    unsigned int last_ms;
    int minute_ms;                       /* real ms toward the next night minute */
    Mission m;
    WitnessSim ws;
    int crew_pid[WITNESS_SIM_MAX_PLAYERS];   /* witness slot -> player id, 0 = free */
    int wslot[MAX_CLIENTS];              /* player id -> witness slot, -1 */
    unsigned int gear_until[MAX_CLIENTS];
    int surf_ms[MAX_CLIENTS];
    int use_prev[MAX_CLIENTS];
    int seen_mask[MAX_CLIENTS];          /* which techs could see them last tick */
    unsigned int observe_at[MAX_CLIENTS];
    MisNpc npc[MIS_NPC_MAX];
    int npc_count;
    int sup_state;                       /* MIS_SUP_* */
    int last_minute_seen;
    char msg[96];
    int msg_pid;
    int msg_serial;
    int completes, fails;
    int night;                           /* nights started on this server */
    int decorum_start;
} MisGame;

static MisGame g_mis;
static VipNavGrid g_mis_grid;
static VipNavField g_mis_field_desk, g_mis_field_couch;
static VipNavField g_mis_field_tech[MIS_MAX_TECH_WP];

static void (*g_mis_apply_level)(const CustomLevelData *lvl) = 0;
static int (*g_mis_slot_free)(int slot) = 0;
static inline void mis_director_set_hooks(void (*apply)(const CustomLevelData *), int (*slot_free)(int)) {
    g_mis_apply_level = apply;
    g_mis_slot_free = slot_free;
}

/* one line to one player (or 255, everyone), on the HUD and in the server log */
static inline void mis_say(int pid, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_mis.msg, sizeof g_mis.msg, fmt, ap);
    va_end(ap);
    g_mis.msg_pid = pid;
    g_mis.msg_serial++;
    printf("[MISSION] t+%dm %s%s\n", g_mis.m.minutes, pid == 255 ? "" : "(to you) ", g_mis.msg);
}

static inline float mis_yaw_to(float dx, float dz) { return atan2f(-dx, -dz) * (180.0f / 3.14159265f); }
static inline float mis_dist2(float ax, float az, float bx, float bz) { float dx = ax - bx, dz = az - bz; return dx * dx + dz * dz; }
static inline int mis_near_pt(const PlayerState *p, int pt, float r) {
    return mis_dist2(p->x, p->z, mis_pt_x(g_mis.map, pt), mis_pt_z(g_mis.map, pt)) <= r * r;
}

/* ---- the level ---- */
static inline void mis_apply_level_default(const CustomLevelData *lvl) {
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
}

static inline void mis_load_map(int map) {
    static CustomLevelData lvl;
    g_mis.map = mis_maps_clamp(map);
    mis_maps_build(&lvl, g_mis.map);
    if (g_mis_apply_level) g_mis_apply_level(&lvl);
    else mis_apply_level_default(&lvl);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    /* the people's walk grid and a distance field to every place they go */
    vip_nav_build(&g_mis_grid, (float)mis_map_half_x(g_mis.map), (float)mis_map_half_z(g_mis.map), 0u);
    vip_nav_field(&g_mis_grid, &g_mis_field_desk, mis_pt_x(g_mis.map, MIS_PT_SUP_DESK), mis_pt_z(g_mis.map, MIS_PT_SUP_DESK));
    vip_nav_field(&g_mis_grid, &g_mis_field_couch, mis_pt_x(g_mis.map, MIS_PT_SUP_COUCH), mis_pt_z(g_mis.map, MIS_PT_SUP_COUCH));
    int n = mis_map_tech_count(g_mis.map);
    for (int k = 0; k < n && k < MIS_MAX_TECH_WP; k++)
        vip_nav_field(&g_mis_grid, &g_mis_field_tech[k], (float)mis_map_tech(g_mis.map, k, 0), (float)mis_map_tech(g_mis.map, k, 1));
}

static inline void mis_put(PlayerState *p, float x, float z, float yaw, unsigned int now) {
    p->scene_id = SCENE_CUSTOM_LEVEL;
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    if (p->state == STATE_DEAD) phys_respawn(p, now);
    p->scene_id = SCENE_CUSTOM_LEVEL;
    p->x = x; p->z = z; p->y = 0.5f;
    p->yaw = yaw; p->pitch = 0.0f;
    p->vx = p->vy = p->vz = 0.0f;
    p->respawn_time = 0;
}

/* a crew member to the basement, dressed for the office */
static inline void mis_place_crew(int pid, unsigned int now) {
    PlayerState *p = &local_state.players[pid];
    int n = mis_map_spawn_count(g_mis.map), w = g_mis.wslot[pid];
    int k = (w >= 0 ? w : pid) % (n > 0 ? n : 1);
    mis_put(p, (float)mis_map_spawn(g_mis.map, k, 0), (float)mis_map_spawn(g_mis.map, k, 1), (float)mis_map_spawn(g_mis.map, k, 2), now);
    p->current_weapon = WPN_KNIFE;
    g_mis.surf_ms[pid] = 0;
    g_mis.gear_until[pid] = 0;
    g_mis.seen_mask[pid] = 0;
    g_mis.observe_at[pid] = 0;
    if (w >= 0) {
        WitnessPlayer *wp = &g_mis.ws.p[w];
        wp->present = 1; wp->zone = ZONE_PUBLIC; wp->costume = COS_SUIT; wp->token = 0; wp->gear = 0;
        wp->decorum = g_mis.decorum_start; wp->hunted = 0; wp->cancelled = 0;
    }
}

/* ---- the night shift: a supervisor and the lab techs, in player slots from the top ---- */
static inline int mis_spawn_npc(int kind, unsigned int now) {
    if (g_mis.npc_count >= MIS_NPC_MAX) return -1;
    for (int i = MAX_CLIENTS - 1; i >= 1; i--) {
        PlayerState *p = &local_state.players[i];
        if (p->active) continue;
        if (g_mis_slot_free && !g_mis_slot_free(i)) continue;
        memset(p, 0, sizeof *p);
        p->id = i;
        p->active = 1;
        p->is_bot = 1;
        p->team_id = 0;
        p->scene_id = SCENE_CUSTOM_LEVEL;
        init_genome(&p->brain);
        phys_respawn(p, now);
        MisNpc *n = &g_mis.npc[g_mis.npc_count++];
        memset(n, 0, sizeof *n);
        n->pid = i;
        n->kind = kind;
        n->wnpc = -1;
        return i;
    }
    return -1;
}

static inline int mis_supervisor_pid(void) {
    for (int k = 0; k < g_mis.npc_count; k++) if (g_mis.npc[k].kind == MIS_NPC_SUPERVISOR) return g_mis.npc[k].pid;
    return -1;
}

/* everyone where the night starts: the crew in the basement, the supervisor at his terminal, the techs on their rounds */
static inline void mis_new_night(unsigned int now) {
    mission_start(&g_mis.m);
    witness_sim_init(&g_mis.ws, (uint32_t)mis_witness_seed() + (uint32_t)g_mis.night * 7919u, WITNESS_SIM_MAX_PLAYERS, NULL);
    g_mis.decorum_start = g_mis.ws.p[0].decorum;
    for (int w = 0; w < WITNESS_SIM_MAX_PLAYERS; w++) g_mis.ws.p[w].present = g_mis.crew_pid[w] > 0;
    int tech = 0;
    for (int k = 0; k < g_mis.npc_count; k++) {
        MisNpc *n = &g_mis.npc[k];
        PlayerState *p = &local_state.players[n->pid];
        p->current_weapon = WPN_KNIFE;
        if (n->kind == MIS_NPC_SUPERVISOR) {
            mis_put(p, mis_pt_x(g_mis.map, MIS_PT_SUP_DESK), mis_pt_z(g_mis.map, MIS_PT_SUP_DESK), mis_pt_w(g_mis.map, MIS_PT_SUP_DESK), now);
        } else {
            int nwp = mis_map_tech_count(g_mis.map);
            n->wnpc = witness_sim_add_npc(&g_mis.ws, ZONE_LAB, mis_tech_vigilance(tech), mis_tech_arrogance(tech));
            n->wp = (tech * 3) % (nwp > 0 ? nwp : 1);
            n->stops = 0;
            n->pause_until = now + (unsigned int)mis_tech_pause_ms(tech, 0);
            mis_put(p, (float)mis_map_tech(g_mis.map, n->wp, 0), (float)mis_map_tech(g_mis.map, n->wp, 1), 180.0f, now);
            tech++;
        }
    }
    g_mis.sup_state = MIS_SUP_AT_DESK;
    for (int i = 1; i < MAX_CLIENTS; i++) if (g_mis.wslot[i] >= 0) mis_place_crew(i, now);
    g_mis.minute_ms = 0;
    g_mis.last_minute_seen = 0;
    g_mis.night++;
    g_mis.phase = MIS_PHASE_BRIEFING;
    g_mis.phase_end = now + (unsigned int)mis_briefing_ms();
    mis_say(255, "DR. THORNE: GET THE SEQUENCE OFF THE ROOM 404 TERMINAL BEFORE 03:00. TAKE THE ELEVATOR UP.");
}

static inline void mis_director_init(int map, unsigned int now) {
    memset(&g_mis, 0, sizeof g_mis);
    for (int i = 0; i < MAX_CLIENTS; i++) g_mis.wslot[i] = -1;
    g_mis.active = 1;
    g_mis.msg_pid = 255;
    local_state.game_mode = MODE_MISSION;
    scene_set_game_mode(MODE_MISSION);
    mis_load_map(map);
    mis_spawn_npc(MIS_NPC_SUPERVISOR, now);
    for (int k = 0; k < mis_tech_count() && g_mis.npc_count < MIS_NPC_MAX; k++) mis_spawn_npc(MIS_NPC_TECH, now);
    mis_new_night(now);
    g_mis.last_ms = now;
    printf("[MISSION] CLEAN UP YOUR MATH on %s (%d boxes), crew of %d, %d on the night shift\n", mis_maps_name(g_mis.map),
           mis_map_box_count(g_mis.map), mis_max_crew(), g_mis.npc_count);
}

static inline int mis_director_active(void) { return g_mis.active; }
static inline int mis_director_map(void) { return g_mis.map; }

/* a human connects: a witness slot if the crew has room, and the basement */
static inline void mis_director_on_join(int pid, unsigned int now) {
    if (pid <= 0 || pid >= MAX_CLIENTS) return;
    PlayerState *p = &local_state.players[pid];
    p->scene_id = SCENE_CUSTOM_LEVEL;
    p->team_id = 0;
    p->is_bot = 0;
    g_mis.wslot[pid] = -1;
    int cap = mis_max_crew() < WITNESS_SIM_MAX_PLAYERS ? mis_max_crew() : WITNESS_SIM_MAX_PLAYERS;
    for (int w = 0; w < cap; w++)
        if (g_mis.crew_pid[w] <= 0) { g_mis.crew_pid[w] = pid; g_mis.wslot[pid] = w; break; }
    mis_place_crew(pid, now);
    if (g_mis.wslot[pid] < 0) mis_say(pid, "THE CREW IS FULL: YOU ARE WATCHING THIS NIGHT");
    else mis_say(pid, "DR. THORNE: SMOCK FROM THE LAUNDRY CHUTE. PIN OVER THE SUPERVISOR'S SHOULDER. DRIVE IN ON HIS BREAK.");
}

static inline void mis_director_on_leave(int pid) {
    if (pid <= 0 || pid >= MAX_CLIENTS) return;
    int w = g_mis.wslot[pid];
    if (w >= 0) { g_mis.crew_pid[w] = 0; g_mis.ws.p[w].present = 0; }
    g_mis.wslot[pid] = -1;
}

/* ---- walking: down a distance field, at a walk ---- */
static inline void mis_stick(PlayerState *p, float dx, float dz, float speed) {
    float l = sqrtf(dx * dx + dz * dz);
    if (l < 0.001f) { p->in_fwd = p->in_strafe = 0.0f; return; }
    dx /= l; dz /= l;
    float y = p->yaw * 0.0174533f;
    float fx = -sinf(y), fz = -cosf(y), rx = cosf(y), rz = -sinf(y);
    p->in_fwd = (dx * fx + dz * fz) * speed;
    p->in_strafe = (dx * rx + dz * rz) * speed;
}
/* one step toward the goal of field f; 1 once within `arrive` of (gx, gz) */
static inline int mis_walk(PlayerState *p, const VipNavField *f, float gx, float gz, float arrive, float speed) {
    if (mis_dist2(p->x, p->z, gx, gz) <= arrive * arrive) { p->in_fwd = p->in_strafe = 0.0f; return 1; }
    float tx = gx, tz = gz;
    if (!vip_nav_next(&g_mis_grid, f, p->x, p->z, 6, &tx, &tz)) { tx = gx; tz = gz; }
    p->yaw = mis_yaw_to(tx - p->x, tz - p->z);
    mis_stick(p, tx - p->x, tz - p->z, speed);
    return 0;
}

/* the supervisor keeps his shift; standing up and sitting back down are what mission.c hears */
static inline void mis_supervisor_think(MisNpc *n, unsigned int now) {
    PlayerState *p = &local_state.players[n->pid];
    int m = g_mis.map, live = g_mis.phase == MIS_PHASE_LIVE;
    int duty = live ? mis_sup_on_duty(g_mis.m.minutes) : 1;
    float arrive = (float)mis_sup_arrive_cu() * 0.01f, speed = (float)mis_sup_walk_permille() * 0.001f;
    (void)now;
    switch (g_mis.sup_state) {
    case MIS_SUP_AT_DESK:
        p->yaw = mis_pt_w(m, MIS_PT_SUP_DESK);
        p->in_fwd = p->in_strafe = 0.0f;
        if (!duty) {
            mission_supervisor(&g_mis.m, &g_mis.ws, 0);
            g_mis.sup_state = MIS_SUP_TO_BREAK;
            mis_say(255, "THE SUPERVISOR LOGS OUT AND HEADS FOR HIS BREAK");
        }
        break;
    case MIS_SUP_TO_BREAK:
        if (mis_walk(p, &g_mis_field_couch, mis_pt_x(m, MIS_PT_SUP_COUCH), mis_pt_z(m, MIS_PT_SUP_COUCH), arrive, speed))
            g_mis.sup_state = MIS_SUP_ON_BREAK;
        break;
    case MIS_SUP_ON_BREAK:
        p->yaw = mis_pt_w(m, MIS_PT_SUP_COUCH);
        p->in_fwd = p->in_strafe = 0.0f;
        if (duty) {
            g_mis.sup_state = MIS_SUP_TO_DESK;
            mis_say(255, "THE SUPERVISOR IS WALKING BACK TO ROOM 404");
        }
        break;
    default:   /* MIS_SUP_TO_DESK */
        if (mis_walk(p, &g_mis_field_desk, mis_pt_x(m, MIS_PT_SUP_DESK), mis_pt_z(m, MIS_PT_SUP_DESK), arrive, speed)) {
            g_mis.sup_state = MIS_SUP_AT_DESK;
            p->x = mis_pt_x(m, MIS_PT_SUP_DESK); p->z = mis_pt_z(m, MIS_PT_SUP_DESK);
            p->vx = p->vz = 0.0f;
            mission_supervisor(&g_mis.m, &g_mis.ws, 1);   /* a foreign drive in his terminal fails the next minute */
            mis_say(255, g_mis.m.drive_in ? "THE SUPERVISOR SITS DOWN -- AND SEES A DRIVE IN HIS TERMINAL" : "THE SUPERVISOR LOGS BACK IN");
        }
        break;
    }
}

/* a lab tech walks the benches, stands at each a few seconds, moves on */
static inline void mis_tech_think(MisNpc *n, int k, unsigned int now) {
    static const int stride[4] = { 1, 3, 7, 9 };
    PlayerState *p = &local_state.players[n->pid];
    int nwp = mis_map_tech_count(g_mis.map);
    if (nwp <= 0) return;
    float gx = (float)mis_map_tech(g_mis.map, n->wp, 0), gz = (float)mis_map_tech(g_mis.map, n->wp, 1);
    if (n->pause_until) {
        p->in_fwd = p->in_strafe = 0.0f;
        if (now < n->pause_until) return;
        n->pause_until = 0;
        n->wp = (n->wp + stride[k & 3]) % nwp;
        return;
    }
    if (mis_walk(p, &g_mis_field_tech[n->wp], gx, gz, 2.5f, (float)mis_tech_walk_permille() * 0.001f)) {
        n->stops++;
        n->pause_until = now + (unsigned int)mis_tech_pause_ms(k, n->stops);
    }
}

/* ---- eyes: a tech witnesses only what they can see ---- */
static inline int mis_clear_sight(float ax, float ay, float az, float bx, float by, float bz) {
    for (int hop = 0; hop < 3; hop++) {   /* through glass, up to twice */
        float hx, hy, hz, nx, ny, nz;
        if (!trace_map_boxes(ax, ay, az, bx, by, bz, &hx, &hy, &hz, &nx, &ny, &nz)) return 1;
        float dx = bx - ax, dy = by - ay, dz = bz - az, l = sqrtf(dx * dx + dy * dy + dz * dz);
        if (mis_dist2(hx, hz, ax, az) >= mis_dist2(bx, bz, ax, az) - 1.0f) return 1;
        if (l < 0.01f || mis_maps_material_at(g_mis.map, hx - nx * 0.5f, hy, hz - nz * 0.5f, 0.3f) != VIP_MAT_GLASS) return 0;
        ax = hx + dx / l * 3.0f; ay = hy + dy / l * 3.0f; az = hz + dz / l * 3.0f;   /* past the pane */
    }
    return 0;
}
static inline int mis_tech_sees(const MisNpc *n, const PlayerState *p) {
    const PlayerState *t = &local_state.players[n->pid];
    float dx = p->x - t->x, dz = p->z - t->z, d = sqrtf(dx * dx + dz * dz), r = (float)mis_tech_sight_cu() * 0.01f;
    if (d > r) return 0;
    if (d > 2.0f) {
        float ty = t->yaw * 0.0174533f;
        if ((-sinf(ty) * dx - cosf(ty) * dz) / d < (float)mis_tech_cone_permille() * 0.001f) return 0;
    }
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    return mis_clear_sight(t->x, t->y + EYE_HEIGHT, t->z, p->x, p->y + EYE_HEIGHT * 0.7f, p->z);
}
/* how many techs can see this crew member now */
static inline int mis_watchers(int pid) {
    int c = 0;
    for (int k = 0; k < g_mis.npc_count; k++)
        if (g_mis.npc[k].kind == MIS_NPC_TECH && mis_tech_sees(&g_mis.npc[k], &local_state.players[pid])) c++;
    return c;
}
/* before any witness check on this crew member: the techs who can see them stand in their zone, the rest nowhere */
static inline void mis_witness_view(int pid) {
    int w = g_mis.wslot[pid];
    if (w < 0) return;
    for (int k = 0; k < g_mis.npc_count; k++) {
        const MisNpc *n = &g_mis.npc[k];
        if (n->kind != MIS_NPC_TECH || n->wnpc < 0) continue;
        g_mis.ws.n[n->wnpc].zone = mis_tech_sees(n, &local_state.players[pid]) ? g_mis.ws.p[w].zone : ZONE_VAULT;
    }
}

static inline int wp_zone_lab(int w) { return g_mis.ws.p[w].zone == ZONE_LAB; }

/* a tech who just got eyes on you takes a look (a wrong costume or a swung knife is noticed then and there) */
static inline void mis_glance(int pid, unsigned int now) {
    int w = g_mis.wslot[pid];
    if (w < 0 || !wp_zone_lab(w) || !g_mis.ws.p[w].present || g_mis.ws.p[w].cancelled || g_mis.m.state != M_ACTIVE) {
        g_mis.seen_mask[pid] = 0;
        return;
    }
    int mask = 0;
    for (int k = 0; k < g_mis.npc_count; k++)
        if (g_mis.npc[k].kind == MIS_NPC_TECH && mis_tech_sees(&g_mis.npc[k], &local_state.players[pid])) mask |= 1 << k;
    int fresh = mask & ~g_mis.seen_mask[pid];
    g_mis.seen_mask[pid] = mask;
    if (!fresh || now < g_mis.observe_at[pid]) return;
    g_mis.observe_at[pid] = now + (unsigned int)mis_observe_gap_ms();
    mis_witness_view(pid);
    if (witness_sim_observe(&g_mis.ws, w) > 0) mis_say(pid, "A TECH LOOKS STRAIGHT AT YOU");
}

/* ---- the crew's hands ---- */
static inline int mis_can_surf(int pid) {
    const PlayerState *p = &local_state.players[pid];
    int sp = mis_supervisor_pid();
    if (sp < 0 || g_mis.sup_state != MIS_SUP_AT_DESK || g_mis.m.pin_known) return 0;
    const PlayerState *s = &local_state.players[sp];
    float dx = p->x - s->x, dz = p->z - s->z, d = sqrtf(dx * dx + dz * dz), r = (float)mis_surf_cu() * 0.01f;
    if (d > r || d < 0.5f) return 0;
    float sy = s->yaw * 0.0174533f, sfx = -sinf(sy), sfz = -cosf(sy);
    if ((sfx * dx + sfz * dz) / d > (float)mis_surf_behind_permille() * 0.001f) return 0;    /* not at his back */
    float tx = mis_pt_x(g_mis.map, MIS_PT_TERMINAL) - p->x, tz = mis_pt_z(g_mis.map, MIS_PT_TERMINAL) - p->z;
    float tl = sqrtf(tx * tx + tz * tz);
    if (tl < 0.5f) return 0;
    float py = p->yaw * 0.0174533f, pfx = -sinf(py), pfz = -cosf(py);
    return (pfx * tx + pfz * tz) / tl >= (float)mis_surf_look_permille() * 0.001f;           /* eyes on the screen */
}

static inline void mis_report(int pid, int rc, const char *ok) {
    if (rc != 0) mis_say(pid, "%s", g_mis.m.last_msg[0] ? g_mis.m.last_msg : "NOT NOW");
    else mis_say(pid, "%s", ok);
    g_mis.m.last_msg[0] = '\0';
}

/* USE at a place: what each one does */
static inline void mis_use(int pid, unsigned int now) {
    PlayerState *p = &local_state.players[pid];
    int w = g_mis.wslot[pid], m = g_mis.map;
    float r = (float)mis_interact_cu() * 0.01f;
    if (w < 0) { mis_say(pid, "YOU ARE WATCHING: THE CREW IS FULL"); return; }
    if (mis_near_pt(p, MIS_PT_ELEVATOR_BOTTOM, r)) {
        mis_put(p, mis_pt_x(m, MIS_PT_ARRIVE_TOP), mis_pt_z(m, MIS_PT_ARRIVE_TOP), mis_pt_w(m, MIS_PT_ARRIVE_TOP), now);
        mis_say(pid, "SERVICE ELEVATOR: MAINTENANCE LEVEL");
    } else if (mis_near_pt(p, MIS_PT_ELEVATOR_TOP, r)) {
        if (g_mis.m.data_stolen && !g_mis.m.escaped) {
            int rc = mission_exit(&g_mis.m, &g_mis.ws, w);
            mis_report(pid, rc, "OUT THROUGH THE SERVICE ELEVATOR WITH THE DATA. UPLOAD IT AT THE CENTRIFUGE.");
            if (rc != 0) return;
        } else {
            mis_say(pid, "SERVICE ELEVATOR: THE BASEMENT");
        }
        mis_put(p, mis_pt_x(m, MIS_PT_ARRIVE_BOTTOM), mis_pt_z(m, MIS_PT_ARRIVE_BOTTOM), mis_pt_w(m, MIS_PT_ARRIVE_BOTTOM), now);
    } else if (mis_near_pt(p, MIS_PT_LAUNDRY_CHUTE, r)) {
        mis_report(pid, mission_acquire_smock(&g_mis.m, &g_mis.ws, w), "LEVEL-2 LAB TECH SMOCK ON. SECTOR-2 WILL LET YOU IN.");
    } else if (mis_near_pt(p, MIS_PT_MOP, r)) {
        mis_report(pid, mission_grab_mop(&g_mis.m, &g_mis.ws, w), "A MOP AND A JANITOR'S VEST. THE ELEVATOR IS YOURS -- THE LAB FLOOR IS NOT.");
    } else if (mis_near_pt(p, MIS_PT_TERMINAL, mis_pt_w(m, MIS_PT_TERMINAL))) {
        if (g_mis.m.data_stolen) mis_say(pid, "THE DRIVE IS IN YOUR POCKET. GET OUT.");
        else if (g_mis.m.drive_in) mis_report(pid, mission_swap_drive(&g_mis.m, &g_mis.ws, w), "DRIVE SWAPPED: FA_REPRESSOR_LOOPS_WGS.FA IS YOURS");
        else mis_report(pid, mission_insert_drive(&g_mis.m, &g_mis.ws, w), "DRIVE IN. COPYING AT 10% A MINUTE -- BEFORE HE COMES BACK.");
    } else if (mis_near_pt(p, MIS_PT_CENTRIFUGE, mis_pt_w(m, MIS_PT_CENTRIFUGE))) {
        mis_report(pid, mission_upload(&g_mis.m, &g_mis.ws, w), "UPLOADED. THE EMBRYOS ARE PATCHED.");
    } else if (mis_near_pt(p, MIS_PT_BRIEF_TERMINAL, mis_pt_w(m, MIS_PT_BRIEF_TERMINAL))) {
        mis_say(pid, "THORNE: SMOCK, SECTOR-2, ROOM 404. HIS PIN OVER HIS SHOULDER. DRIVE IN ON HIS BREAK. MOP. ELEVATOR. UPLOAD.");
    }
}

/* where you stand is your witness zone; the techs look at whoever walks onto their floor */
static inline void mis_track_zone(int pid) {
    PlayerState *p = &local_state.players[pid];
    int w = g_mis.wslot[pid];
    if (w < 0 || !g_mis.ws.p[w].present || g_mis.ws.p[w].cancelled) return;
    int z = mis_maps_zone_at(g_mis.map, p->x, p->z);
    int smock = g_mis.ws.p[w].costume == COS_LAB_SMOCK;
    if (z == g_mis.ws.p[w].zone) {
        if (z == ZONE_LAB && smock && !g_mis.m.in_sector2 && g_mis.m.state == M_ACTIVE) mission_enter_sector2(&g_mis.m, &g_mis.ws, w);
        return;
    }
    int seen;
    g_mis.ws.p[w].zone = z;     /* the view is taken from where they now stand */
    mis_witness_view(pid);
    g_mis.ws.p[w].zone = -1;    /* so witness_sim_enter still logs the move */
    if (z == ZONE_LAB && smock && !g_mis.m.in_sector2 && g_mis.m.state == M_ACTIVE) seen = mission_enter_sector2(&g_mis.m, &g_mis.ws, w);
    else seen = witness_sim_enter(&g_mis.ws, w, z);
    if (seen > 0) mis_say(pid, z == ZONE_LAB ? "A TECH LOOKS UP FROM THE BENCH. YOU DON'T BELONG IN HERE." : "SOMEONE SAW YOU.");
}

/* ================================================================================================================
 * THE TICK
 * ================================================================================================================ */

/* before the players move: the night shift decides, the crew's hands act */
static inline void mis_director_pre_tick(unsigned int now) {
    if (!g_mis.active) return;
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    for (int w = 0; w < WITNESS_SIM_MAX_PLAYERS; w++) {   /* a crew member who left frees the seat */
        int pid = g_mis.crew_pid[w];
        if (pid > 0 && (!local_state.players[pid].active || local_state.players[pid].is_bot)) mis_director_on_leave(pid);
    }
    int tech = 0;
    for (int k = 0; k < g_mis.npc_count; k++) {
        MisNpc *n = &g_mis.npc[k];
        PlayerState *p = &local_state.players[n->pid];
        p->in_fwd = p->in_strafe = 0.0f;
        p->in_shoot = 0; p->in_jump = 0; p->in_use = 0; p->in_reload = 0; p->crouching = 0;
        p->in_ability = 0; p->in_ability2 = 0;
        p->current_weapon = WPN_KNIFE;
        if (!p->active) continue;
        if (n->kind == MIS_NPC_SUPERVISOR) mis_supervisor_think(n, now);
        else mis_tech_think(n, tech++, now);
    }
    int need = mis_surf_hold_ms();
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (!p->active || p->is_bot) continue;
        p->current_weapon = WPN_KNIFE;           /* a stealth job: you brought a knife, not a rifle */
        if (g_mis.phase == MIS_PHASE_RESULT) {
            p->in_fwd = p->in_strafe = 0.0f;
            p->in_shoot = 0; p->in_jump = 0; p->in_use = 0;
            g_mis.use_prev[i] = 0;
            continue;
        }
        int w = g_mis.wslot[i];
        if (w >= 0) {
            if (p->in_shoot) g_mis.gear_until[i] = now + (unsigned int)mis_gear_linger_ms();
            int gear = now < g_mis.gear_until[i];
            if (gear != g_mis.ws.p[w].gear) witness_sim_set_gear(&g_mis.ws, w, gear);
        }
        int surfing = w >= 0 && g_mis.m.state == M_ACTIVE && mis_can_surf(i);
        int pressed = p->in_use && !g_mis.use_prev[i];
        if (surfing && p->in_use) {
            if (pressed) mis_say(i, "HOLD F: READING HIS SCREEN OVER HIS SHOULDER...");
            g_mis.surf_ms[i] += (int)MIS_TICK_MS;
            if (g_mis.surf_ms[i] >= need) {
                g_mis.surf_ms[i] = 0;
                mis_witness_view(i);
                mis_report(i, mission_surf(&g_mis.m, &g_mis.ws, w), "8-DIGIT MASTER PIN: GOT IT. NOW WAIT FOR HIS BREAK.");
            }
        } else {
            g_mis.surf_ms[i] = 0;
            if (pressed) mis_use(i, now);
        }
        g_mis.use_prev[i] = p->in_use;
    }
}

/* after the players moved: zones, the night-shift clock, the result */
static inline void mis_director_post_tick(unsigned int now) {
    if (!g_mis.active) return;
    unsigned int dt = now - g_mis.last_ms;
    if (dt > 100u) dt = 100u;
    g_mis.last_ms = now;
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    /* nobody dies on this job, but a body that somehow did starts the night over in the basement */
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (p->active && !p->is_bot && p->state == STATE_DEAD) mis_place_crew(i, now);
    }
    switch (g_mis.phase) {
    case MIS_PHASE_BRIEFING:
        for (int i = 1; i < MAX_CLIENTS; i++) if (g_mis.wslot[i] >= 0) mis_track_zone(i);
        if (now >= g_mis.phase_end) {
            g_mis.phase = MIS_PHASE_LIVE;
            g_mis.phase_end = 0;
            mis_say(255, "23:00. THE NIGHT SHIFT BEGINS. THE WINDOW CLOSES AT 03:00.");
        }
        break;
    case MIS_PHASE_LIVE: {
        for (int i = 1; i < MAX_CLIENTS; i++) if (g_mis.wslot[i] >= 0) { mis_track_zone(i); mis_glance(i, now); }
        g_mis.minute_ms += (int)dt;
        int mpm = mis_ms_per_minute(), every = mis_observe_every_min();
        while (g_mis.minute_ms >= mpm && g_mis.m.state == M_ACTIVE) {
            g_mis.minute_ms -= mpm;
            int pct = g_mis.m.transfer_pct;
            mission_tick(&g_mis.m, &g_mis.ws, 1);
            if (pct < 100 && g_mis.m.transfer_pct >= 100 && g_mis.m.state == M_ACTIVE) mis_say(255, "COPY AT 100%: SWAP THE DRIVE OUT");
            if (every > 0 && g_mis.m.minutes % every == 0 && g_mis.m.state == M_ACTIVE)
                for (int w = 0; w < WITNESS_SIM_MAX_PLAYERS; w++) {
                    int pid = g_mis.crew_pid[w];
                    if (pid <= 0 || !g_mis.ws.p[w].present || g_mis.ws.p[w].zone != ZONE_LAB) continue;
                    mis_witness_view(pid);
                    if (witness_sim_observe(&g_mis.ws, w) > 0) mis_say(pid, "THE TECHS ARE WATCHING YOU");
                }
        }
        if (g_mis.m.state != M_ACTIVE) {
            g_mis.phase = MIS_PHASE_RESULT;
            g_mis.phase_end = now + (unsigned int)mis_result_ms();
            if (g_mis.m.state == M_COMPLETE) {
                g_mis.completes++;
                mis_say(255, "MISSION COMPLETE: CLEAN UP YOUR MATH (%02d:%02d, +%d XP)", (23 + g_mis.m.minutes / 60) % 24,
                        g_mis.m.minutes % 60, mis_xp_complete());
            } else {
                g_mis.fails++;
                mis_say(255, "MISSION FAILED: %s", g_mis.m.fail_reason);
            }
        }
        break;
    }
    default:   /* MIS_PHASE_RESULT */
        if (now >= g_mis.phase_end) mis_new_night(now);
        break;
    }
}


/* night minutes until the supervisor next stands up or comes back (-1: not before the window closes) */
static inline int mis_sup_change_min(void) {
    int now_duty = mis_sup_on_duty(g_mis.m.minutes);
    for (int t = g_mis.m.minutes + 1; t <= M_WINDOW_MIN; t++) if (mis_sup_on_duty(t) != now_duty) return t - g_mis.m.minutes;
    return -1;
}

/* ---- the wire ---- */
static inline void mis_director_pack(NetMissionState *s, unsigned int now) {
    memset(s, 0, sizeof *s);
    s->hdr.type = PACKET_MISSION_STATE;
    s->map = (unsigned char)g_mis.map;
    s->phase = (unsigned char)g_mis.phase;
    s->state = (unsigned char)g_mis.m.state;
    s->mphase = (unsigned char)mission_phase(&g_mis.m);
    s->minutes = (unsigned short)g_mis.m.minutes;
    s->window_min = (unsigned short)M_WINDOW_MIN;
    const Mission *m = &g_mis.m;
    s->flags = (unsigned char)((m->has_smock ? MIS_F_SMOCK : 0) | (m->in_sector2 ? MIS_F_IN_SECTOR2 : 0) |
                               (m->supervisor_present ? MIS_F_SUP_PRESENT : 0) | (m->pin_known ? MIS_F_PIN : 0) |
                               (m->drive_in ? MIS_F_DRIVE_IN : 0) | (m->data_stolen ? MIS_F_STOLEN : 0) |
                               (m->escaped ? MIS_F_ESCAPED : 0));
    s->transfer_pct = (unsigned char)m->transfer_pct;
    s->phase_left_ms = g_mis.phase_end > now ? g_mis.phase_end - now : 0;
    s->surf_need_ms = (unsigned short)mis_surf_hold_ms();
    s->sup_change_min = (short)mis_sup_change_min();
    s->msg_pid = (unsigned char)g_mis.msg_pid;
    s->msg_serial = (unsigned char)g_mis.msg_serial;
    s->completes = (unsigned char)(g_mis.completes > 255 ? 255 : g_mis.completes);
    s->fails = (unsigned char)(g_mis.fails > 255 ? 255 : g_mis.fails);
    snprintf(s->msg, sizeof s->msg, "%s", g_mis.msg);
    snprintf(s->fail_reason, sizeof s->fail_reason, "%s", m->fail_reason);
    int c = 0;
    for (int i = 1; i < MAX_CLIENTS && c < NET_MIS_MAX_CREW; i++) {
        const PlayerState *p = &local_state.players[i];
        if (!p->active || p->is_bot) continue;
        NetMisCrew *cr = &s->crew[c++];
        int w = g_mis.wslot[i];
        cr->pid = (unsigned char)i;
        cr->wslot = (unsigned char)(w >= 0 ? w : 255);
        if (w >= 0) {
            const WitnessPlayer *wp = &g_mis.ws.p[w];
            cr->zone = (unsigned char)wp->zone;
            cr->costume = (unsigned char)wp->costume;
            cr->decorum = (unsigned char)(wp->decorum < 0 ? 0 : (wp->decorum > 255 ? 255 : wp->decorum));
            cr->band = (unsigned char)witness_sim_decorum_band(wp->decorum);
            cr->gear = (unsigned char)wp->gear;
            cr->flags = (unsigned char)((wp->hunted ? 1 : 0) | (wp->cancelled ? 2 : 0));
        }
        cr->surf_ms = (unsigned short)(g_mis.surf_ms[i] > 65535 ? 65535 : g_mis.surf_ms[i]);
        cr->watchers = (unsigned short)(w >= 0 && wp_zone_lab(w) ? mis_watchers(i) : 0);
    }
    s->crew_count = (unsigned char)c;
    for (int k = 0; k < g_mis.npc_count && k < NET_MIS_MAX_NPCS; k++) {
        const MisNpc *n = &g_mis.npc[k];
        NetMisNpc *o = &s->npcs[k];
        o->pid = (unsigned char)n->pid;
        o->kind = (unsigned char)n->kind;
        o->state = (unsigned char)(n->kind == MIS_NPC_SUPERVISOR ? g_mis.sup_state
                                   : (n->wnpc >= 0 ? g_mis.ws.n[n->wnpc].state : 0));
    }
    s->npc_count = (unsigned char)(g_mis.npc_count < NET_MIS_MAX_NPCS ? g_mis.npc_count : NET_MIS_MAX_NPCS);
}

#endif /* SHANKPIT_MISSION_DIRECTOR_H */
