/* race_director.h -- BEDROCK RACERS' server-authoritative race: who is in which car, the lights, the laps, the
 * order, the flag, the results, the next track.
 *
 * Founder real-time, 2026-12-19: "a full racing game ... a game loop lobby all of it ... multiple game modes like we
 * have with brawlpit but lets make sure its server authoritative from the beginning in terms of bots just like how
 * shankpit queue works currently those are like real players".
 *
 * shank_server --race runs this over local_state (local_game.h). Every connected player -- a person in the lobby
 * client or a bin/shank_racebot process, the director cannot tell them apart and does not try -- is seated in a rally
 * car (rally_car.h). The director:
 *   - LOBBY: seats everybody on the grid, held, engines running; waits for racers (race-lobby-go)
 *   - GRID / COUNTDOWN: holds the cars on their slots (the engines rev), lights 3-2-1-GO
 *   - RACING: tracks every car's race distance along the PARENA centreline (lap counting that a shortcut cannot fool:
 *     the car's position is searched only near where it was), lap times, the running order, elimination, the flag;
 *     puts a car that is lost off the track, stuck, or asks (R) back on the line; bumps cars off each other
 *   - RESULTS: the order and the points, then the next track in the rotation and back to the LOBBY
 * Each step's WHEN and WHO is PARENA (race_rules.prn); the WHERE is PARENA (race_tracks.prn).
 *
 * Include after local_game.h. Hooks for the host (the server, or race_director_test):
 *   race_director_init(mode, track, now)   once
 *   race_director_pre_tick(now)            before the players' tick: adopts joiners, drops leavers, gates inputs
 *   (the host runs buggy_tick_all: the rally cars drive themselves from their occupants' inputs)
 *   race_director_post_tick(now)           after it: holds, laps, collisions, recovery, the phase machine
 *   race_director_pack(&NetRaceState, now) the 20 Hz packet */
#ifndef SHANKPIT_RACE_DIRECTOR_H
#define SHANKPIT_RACE_DIRECTOR_H

#include <string.h>
#include <stdio.h>
#include "race_track.h"

/* PARENA-generated (race_rules.c) */
int race_mode_count(void);
int race_max_racers(void);
int race_min_racers(int mode);
int race_lobby_ms(int mode);
int race_lobby_go(int mode, int racers, int open_ms);
int race_grid_ms(void);
int race_countdown_ms(void);
int race_countdown_light(int ms_left);
int race_laps(int mode, int track_laps, int racers);
int race_session_ms(int mode);
int race_dnf_grace_ms(void);
int race_should_end(int mode, int race_ms, int running, int finished, int since_first_finish_ms);
int race_results_ms(void);
int race_points(int pos);
int race_elim_cut(int mode, int lap, int running);
int race_cars_collide(int mode);
int race_recover_ms(void);
int race_stuck_ms(void);
int race_next_track(int track, int count);
int race_car_manual_default(void);

static const char *const g_race_mode_names[] = { "CIRCUIT", "ELIMINATION", "TIME TRIAL", "PRACTICE" };
static inline const char *race_mode_name(int m) { return (m >= 0 && m < 4) ? g_race_mode_names[m] : "RACE"; }

#define RACE_CAR_RADIUS 3.4f   /* units: a 4 m x 1.8 m hatch, as a circle for car-to-car contact */

typedef struct {
    int seated;               /* has a car */
    int buggy;                /* local_state.buggies slot */
    int grid_slot;
    int status;               /* RACE_CAR_* */
    int seg;                  /* last located segment */
    float dist;               /* race distance: (laps done) * lap + progress; negative behind the line at the start */
    int laps_done;
    unsigned int lap_start_ms, last_lap_ms, best_lap_ms, finish_ms;
    unsigned int off_since, stuck_since, recover_flash_until, reset_cooldown_until;
    int out_order;            /* elimination: 1 = first out */
    int position;
    int points;               /* this race's */
    int total_points;         /* this session's */
    int reload_prev;
} RaceEntrant;

typedef struct {
    int mode;
    RaceTrack track;
    int phase;
    unsigned int phase_start_ms;
    unsigned int lobby_open_ms;   /* when the first racer arrived (0 = nobody yet) */
    unsigned int race_start_ms;   /* lights out */
    unsigned int first_finish_ms;
    int laps_target;
    int finished_count;
    int out_count;
    int leader_laps;              /* elimination: the leader's completed laps already acted on */
    int races_run;
    RaceEntrant e[MAX_CLIENTS];
} RaceDirector;

static RaceDirector g_race;

static inline unsigned int race_now_ms_rel(unsigned int now, unsigned int since) { return since ? now - since : 0u; }

/* the ground under (x,z) in the current scene: the terrain, floored at the zero plane every built-in race scene has */
static inline float race_ground_at(float x, float z) {
    float h = g_scene_terrain.active ? terrain_sample_height(&g_scene_terrain, x, z) : 0.0f;
    return h < 0.0f ? 0.0f : h;
}

/* the surface hook rally_car.h asks each tick */
static int race_director_surface(float x, float z) { return race_track_surface_at(&g_race.track, x, z); }

static inline void race_director_set_phase(int phase, unsigned int now) {
    g_race.phase = phase;
    g_race.phase_start_ms = now;
    printf("[RACE] phase %d (%s, %s)\n", phase, race_track_name(g_race.track.id), race_mode_name(g_race.mode));
}

static inline int race_director_load_track(int track_id) {
    if (!race_track_load(&g_race.track, track_id)) return 0;
    phys_set_rally_surface_fn(race_director_surface);
    return 1;
}

/* Put entrant i's car at (x,z,yaw), stopped, engine idling (the gearbox mode is the driver's and stays). */
static inline void race_director_place_car(int i, float x, float z, float yaw) {
    RaceEntrant *en = &g_race.e[i];
    BuggyState *b = &local_state.buggies[en->buggy];
    int manual = b->rally ? b->manual : race_car_manual_default();
    phys_set_scene(g_race.track.scene);
    b->x = x; b->z = z; b->yaw = yaw;
    b->vx = b->vy = b->vz = 0.0f;
    b->pitch = b->roll = 0.0f;
    float ground = race_ground_at(x, z);
    b->y = ground + BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;
    b->grounded = 1;
    rally_car_reset(b, manual);
    PlayerState *p = &local_state.players[i];
    p->x = b->x; p->y = b->y; p->z = b->z; p->yaw = yaw;
    p->vx = p->vy = p->vz = 0.0f;
}

/* Seat player i in a free car slot on grid slot k. */
static inline int race_director_seat(int i, int k) {
    RaceEntrant *en = &g_race.e[i];
    PlayerState *p = &local_state.players[i];
    if (!en->seated) {
        int slot = -1;
        for (int bi = 0; bi < MAX_BUGGIES; bi++) if (!local_state.buggies[bi].active) { slot = bi; break; }
        if (slot < 0) return 0;
        BuggyState *b = &local_state.buggies[slot];
        float gx, gz, gy;
        race_track_grid_slot(&g_race.track, k, &gx, &gz, &gy);
        buggy_spawn_defaults(b, slot, g_race.track.scene, gx, gz, gy);
        b->rally = 1;
        b->manual = race_car_manual_default();
        b->occupant_player_id = i;
        en->buggy = slot;
        en->seated = 1;
    }
    en->grid_slot = k;
    p->scene_id = g_race.track.scene;
    p->in_vehicle = 1;
    p->vehicle_type = VEH_BUGGY;
    p->state = STATE_ALIVE;
    p->health = 100;
    local_state.buggies[en->buggy].occupant_player_id = i;
    local_state.buggies[en->buggy].scene_id = g_race.track.scene;
    float gx, gz, gy;
    race_track_grid_slot(&g_race.track, k, &gx, &gz, &gy);
    race_director_place_car(i, gx, gz, gy);
    return 1;
}

static inline void race_director_unseat(int i) {
    RaceEntrant *en = &g_race.e[i];
    if (en->seated && en->buggy >= 0 && en->buggy < MAX_BUGGIES) {
        BuggyState *b = &local_state.buggies[en->buggy];
        memset(b, 0, sizeof *b);
        b->id = en->buggy;
        b->occupant_player_id = -1;
    }
    en->seated = 0;
    en->buggy = -1;
}

/* the racers (connected players, bots included) */
static inline int race_director_racer_count(void) {
    int n = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) if (local_state.players[i].active) n++;
    return n;
}

/* A fresh grid: everyone seated, in join order, held, the race fields cleared. */
static inline void race_director_form_grid(unsigned int now) {
    int k = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        RaceEntrant *en = &g_race.e[i];
        if (!local_state.players[i].active) continue;
        if (k >= race_max_racers()) { en->status = RACE_CAR_WAITING; continue; }
        if (!race_director_seat(i, k)) { en->status = RACE_CAR_WAITING; continue; }
        float gs = 18.0f + 13.0f * (float)(k / 2) + ((k & 1) ? 6.5f : 0.0f);
        en->status = RACE_CAR_RACING;
        en->dist = -gs;
        en->seg = g_race.track.n - 1;
        en->laps_done = 0;
        en->lap_start_ms = en->last_lap_ms = en->best_lap_ms = en->finish_ms = 0;
        en->off_since = en->stuck_since = en->recover_flash_until = 0;
        en->out_order = 0;
        en->position = k + 1;
        en->points = 0;
        k++;
    }
    g_race.finished_count = 0;
    g_race.out_count = 0;
    g_race.leader_laps = 0;
    g_race.first_finish_ms = 0;
    g_race.race_start_ms = 0;
    g_race.laps_target = race_laps(g_race.mode, g_race.track.laps, k);
    (void)now;
}

static inline void race_director_init(int mode, int track_id, unsigned int now) {
    memset(&g_race, 0, sizeof g_race);
    for (int i = 0; i < MAX_CLIENTS; i++) g_race.e[i].buggy = -1;
    if (mode < 0 || mode >= race_mode_count()) mode = RACE_MODE_CIRCUIT;
    if (track_id < 0 || track_id >= race_track_count()) track_id = 0;
    g_race.mode = mode;
    race_director_load_track(track_id);
    /* the race owns the cars: nothing else parked in its scene */
    for (int bi = 0; bi < MAX_BUGGIES; bi++) {
        memset(&local_state.buggies[bi], 0, sizeof local_state.buggies[bi]);
        local_state.buggies[bi].id = bi;
        local_state.buggies[bi].occupant_player_id = -1;
    }
    for (int hi = 0; hi < MAX_HELICOPTERS; hi++) local_state.helicopters[hi].active = 0;
    race_director_set_phase(RACE_PHASE_LOBBY, now);
    printf("[RACE] BEDROCK RACERS: %s on %s (%.0f-unit lap, scene %d)\n", race_mode_name(mode),
           race_track_name(track_id), g_race.track.total, g_race.track.scene);
}

/* ---- pre-tick: adopt joiners, drop leavers, nobody leaves the car or fires ---- */
static inline void race_director_pre_tick(unsigned int now) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        RaceEntrant *en = &g_race.e[i];
        if (!p->active) {
            if (en->seated) {
                race_director_unseat(i);
                printf("[RACE] client %d left\n", i);
            }
            memset(en, 0, sizeof *en);
            en->buggy = -1;
            continue;
        }
        p->in_use = 0; p->use_was_down = 0;           /* the car is the game: no getting out */
        p->in_shoot = 0; p->in_ability = 0; p->in_ability2 = 0; p->in_pheromone = 0;
        p->state = STATE_ALIVE;
        p->health = 100;
        if (!en->seated) {
            if (g_race.phase == RACE_PHASE_LOBBY || g_race.mode == RACE_MODE_PRACTICE) {
                int used[NET_RACE_MAX_CARS * 4] = {0}, k = 0;
                for (int j = 1; j < MAX_CLIENTS; j++) if (g_race.e[j].seated && g_race.e[j].grid_slot < (int)(sizeof used / sizeof used[0])) used[g_race.e[j].grid_slot] = 1;
                while (k < race_max_racers() && used[k]) k++;
                if (k < race_max_racers() && race_director_seat(i, k)) {
                    en->status = RACE_CAR_RACING;
                    float gs = 18.0f + 13.0f * (float)(k / 2) + ((k & 1) ? 6.5f : 0.0f);
                    en->dist = -gs; en->seg = g_race.track.n - 1;
                    en->lap_start_ms = (g_race.phase == RACE_PHASE_RACING) ? now : 0;
                    printf("[RACE] client %d seated on grid slot %d\n", i, k);
                    if (!g_race.lobby_open_ms) g_race.lobby_open_ms = now ? now : 1;
                } else {
                    en->status = RACE_CAR_WAITING;
                }
            } else if (en->status != RACE_CAR_WAITING) {
                en->status = RACE_CAR_WAITING;   /* the next race */
                p->scene_id = g_race.track.scene;
                printf("[RACE] client %d joined mid-race: waiting for the next one\n", i);
            }
        }
        if (en->status == RACE_CAR_WAITING && !en->seated) {
            /* a spectator in the stands: parked above the start line, out of everyone's way */
            float sx, sz, sy;
            race_track_point_at(&g_race.track, 0.0f, &sx, &sz, &sy);
            p->scene_id = g_race.track.scene;
            p->in_vehicle = 0;
            p->x = sx; p->z = sz; p->y = race_ground_at(sx, sz) + 40.0f;
            p->vx = p->vy = p->vz = 0.0f;
            p->in_fwd = p->in_strafe = 0.0f;
        }
    }
}

/* ---- post-tick pieces ---- */
static inline void race_director_hold_on_grid(int i) {
    RaceEntrant *en = &g_race.e[i];
    BuggyState *b = &local_state.buggies[en->buggy];
    float gx, gz, gy;
    race_track_grid_slot(&g_race.track, en->grid_slot, &gx, &gz, &gy);
    float rpm = b->rpm; int gear = b->gear, manual = b->manual;
    b->x = gx; b->z = gz; b->yaw = gy;
    b->vx = b->vz = 0.0f;
    b->rpm = rpm; b->manual = manual;
    b->gear = b->clutch_manual ? (gear == 0 ? RALLY_GEAR_N : gear) : (gear < 1 ? 1 : gear);
    PlayerState *p = &local_state.players[i];
    p->x = b->x; p->z = b->z;
}

/* Put a lost car back on the line where it was, pointing the right way. */
static inline void race_director_recover(int i, unsigned int now) {
    RaceEntrant *en = &g_race.e[i];
    float s = fmodf(en->dist, g_race.track.total);
    if (s < 0.0f) s += g_race.track.total;
    float x, z, yaw;
    race_track_point_at(&g_race.track, s - 6.0f, &x, &z, &yaw);
    /* not on top of another car */
    for (int j = 1; j < MAX_CLIENTS; j++) {
        if (j == i || !g_race.e[j].seated) continue;
        BuggyState *o = &local_state.buggies[g_race.e[j].buggy];
        float dx = o->x - x, dz = o->z - z;
        if (dx * dx + dz * dz < (RACE_CAR_RADIUS * 3.0f) * (RACE_CAR_RADIUS * 3.0f)) {
            float r = -yaw * (3.14159265358979323846f / 180.0f);
            x += cosf(r) * RACE_CAR_RADIUS * 3.0f; z += sinf(r) * RACE_CAR_RADIUS * 3.0f;
            break;
        }
    }
    race_director_place_car(i, x, z, yaw);
    en->off_since = en->stuck_since = 0;
    en->recover_flash_until = now + 1500;
    en->reset_cooldown_until = now + 2000;
}

/* Advance one car's race distance from where its car is now. */
static inline void race_director_track_car(int i, unsigned int now) {
    RaceEntrant *en = &g_race.e[i];
    BuggyState *b = &local_state.buggies[en->buggy];
    const RaceTrack *t = &g_race.track;
    int seg; float frac;
    float off = race_track_locate(t, b->x, b->z, en->seg, 2, &seg, &frac);
    float s_new = race_track_s(t, seg, frac);
    float s_old = fmodf(en->dist, t->total);
    if (s_old < 0.0f) s_old += t->total;
    float ds = s_new - s_old;
    if (ds < -t->total * 0.5f) ds += t->total;
    if (ds > t->total * 0.5f) ds -= t->total;
    if (off <= t->offtrack) {          /* only progress made on (or near) the track counts */
        en->dist += ds;
        en->seg = seg;
    }

    /* lost / stuck / asked: back on the line */
    unsigned int recover = (unsigned int)race_recover_ms();
    if (off > t->offtrack) { if (!en->off_since) en->off_since = now; }
    else en->off_since = 0;
    float kmh = rally_speed_kmh(b, SHANKPIT_NET_FIXED_DT);
    PlayerState *p = &local_state.players[i];
    int wants_go = fabsf(p->in_drive_fwd) > 0.3f;
    if (wants_go && kmh < 3.0f) { if (!en->stuck_since) en->stuck_since = now; }
    else en->stuck_since = 0;
    int flipped = fabsf(b->roll) > 70.0f || fabsf(b->pitch) > 70.0f;
    int reload_edge = p->in_reload && !en->reload_prev;
    en->reload_prev = p->in_reload;
    if ((en->off_since && now - en->off_since > recover) ||
        (en->stuck_since && now - en->stuck_since > (unsigned int)race_stuck_ms()) || flipped ||
        (reload_edge && now >= en->reset_cooldown_until) || b->y < -200.0f) {
        race_director_recover(i, now);
    }

    /* laps */
    int laps = en->dist >= 0.0f ? (int)(en->dist / t->total) : -1;
    if (laps > en->laps_done && laps >= 1) {
        unsigned int lap_ms = now - en->lap_start_ms;
        en->last_lap_ms = lap_ms;
        if (!en->best_lap_ms || lap_ms < en->best_lap_ms) en->best_lap_ms = lap_ms;
        en->lap_start_ms = now;
        en->laps_done = laps;
        printf("[RACE] client %d lap %d in %.3f s%s\n", i, laps, lap_ms / 1000.0f,
               en->best_lap_ms == lap_ms ? " (best)" : "");
        if (g_race.laps_target > 0 && laps >= g_race.laps_target && g_race.mode == RACE_MODE_CIRCUIT) {
            en->status = RACE_CAR_FINISHED;
            en->finish_ms = now - g_race.race_start_ms;
            g_race.finished_count++;
            if (!g_race.first_finish_ms) g_race.first_finish_ms = now;
            printf("[RACE] client %d FINISHED P%d at %.3f s\n", i, g_race.finished_count, en->finish_ms / 1000.0f);
        }
    } else if (laps > en->laps_done) {
        en->laps_done = laps < 0 ? 0 : laps;   /* crossing the line for the first time starts lap 1 */
    }
}

/* Cars bump: push apart and trade the closing speed (inelastic). */
static inline void race_director_collide(void) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        RaceEntrant *a = &g_race.e[i];
        if (!a->seated || a->status == RACE_CAR_OUT) continue;
        for (int j = i + 1; j < MAX_CLIENTS; j++) {
            RaceEntrant *c = &g_race.e[j];
            if (!c->seated || c->status == RACE_CAR_OUT) continue;
            BuggyState *A = &local_state.buggies[a->buggy], *C = &local_state.buggies[c->buggy];
            float dx = C->x - A->x, dz = C->z - A->z, d2 = dx * dx + dz * dz;
            float min = RACE_CAR_RADIUS * 2.0f;
            if (d2 >= min * min || d2 < 1e-6f) continue;
            float d = sqrtf(d2), nx = dx / d, nz = dz / d, push = (min - d) * 0.5f;
            A->x -= nx * push; A->z -= nz * push;
            C->x += nx * push; C->z += nz * push;
            float rel = (C->vx - A->vx) * nx + (C->vz - A->vz) * nz;
            if (rel < 0.0f) {
                float imp = -rel * 0.65f;      /* restitution 0.3, equal masses */
                A->vx -= nx * imp; A->vz -= nz * imp;
                C->vx += nx * imp; C->vz += nz * imp;
            }
        }
    }
}

/* Running order: finished by time, then on the road by distance, then the eliminated (last out = best). */
static inline void race_director_order(void) {
    int ids[MAX_CLIENTS], n = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) if (g_race.e[i].seated && g_race.e[i].status != RACE_CAR_WAITING) ids[n++] = i;
    for (int a = 0; a < n; a++) for (int b2 = a + 1; b2 < n; b2++) {
        RaceEntrant *x = &g_race.e[ids[a]], *y = &g_race.e[ids[b2]];
        int swap;
        int xr = x->status == RACE_CAR_FINISHED ? 0 : (x->status == RACE_CAR_OUT || x->status == RACE_CAR_DNF ? 2 : 1);
        int yr = y->status == RACE_CAR_FINISHED ? 0 : (y->status == RACE_CAR_OUT || y->status == RACE_CAR_DNF ? 2 : 1);
        if (g_race.mode == RACE_MODE_TIME_TRIAL || g_race.mode == RACE_MODE_PRACTICE)   /* the timed modes: best lap */
            swap = y->best_lap_ms && (!x->best_lap_ms || y->best_lap_ms < x->best_lap_ms);
        else if (xr != yr) swap = yr < xr;
        else if (xr == 0) swap = y->finish_ms < x->finish_ms;
        else if (xr == 2) swap = y->out_order > x->out_order;
        else swap = y->dist > x->dist;
        if (swap) { int t = ids[a]; ids[a] = ids[b2]; ids[b2] = t; }
    }
    for (int k = 0; k < n; k++) g_race.e[ids[k]].position = k + 1;
}

static inline int race_director_running(void) {
    int n = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) if (g_race.e[i].seated && g_race.e[i].status == RACE_CAR_RACING) n++;
    return n;
}

static inline void race_director_finish_race(unsigned int now) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        RaceEntrant *en = &g_race.e[i];
        if (!en->seated) continue;
        if (en->status == RACE_CAR_RACING) {
            /* timed modes end with everyone still running: that is a classification, not a DNF */
            if (g_race.mode == RACE_MODE_CIRCUIT) en->status = RACE_CAR_DNF;
            else { en->status = RACE_CAR_FINISHED; en->finish_ms = now - g_race.race_start_ms; }
        }
    }
    race_director_order();
    for (int i = 1; i < MAX_CLIENTS; i++) {
        RaceEntrant *en = &g_race.e[i];
        if (!en->seated) continue;
        en->points = (en->status == RACE_CAR_DNF) ? 0 : race_points(en->position);
        en->total_points += en->points;
        printf("[RACE] result P%d client %d status %d best %.3f points %d\n", en->position, i, en->status,
               en->best_lap_ms / 1000.0f, en->points);
    }
    g_race.races_run++;
    race_director_set_phase(RACE_PHASE_RESULTS, now);
}

static inline void race_director_post_tick(unsigned int now) {
    unsigned int in_phase = now - g_race.phase_start_ms;
    switch (g_race.phase) {
    case RACE_PHASE_LOBBY: {
        int racers = race_director_racer_count();
        if (racers == 0) g_race.lobby_open_ms = 0;
        else if (!g_race.lobby_open_ms) g_race.lobby_open_ms = now;
        for (int i = 1; i < MAX_CLIENTS; i++) if (g_race.e[i].seated) race_director_hold_on_grid(i);
        if (g_race.mode == RACE_MODE_PRACTICE && racers > 0) {
            race_director_form_grid(now);
            g_race.race_start_ms = now;
            for (int i = 1; i < MAX_CLIENTS; i++) if (g_race.e[i].seated) g_race.e[i].lap_start_ms = now;
            race_director_set_phase(RACE_PHASE_RACING, now);
        } else if (race_lobby_go(g_race.mode, racers, (int)race_now_ms_rel(now, g_race.lobby_open_ms))) {
            race_director_form_grid(now);
            race_director_set_phase(RACE_PHASE_GRID, now);
        }
        break;
    }
    case RACE_PHASE_GRID:
        for (int i = 1; i < MAX_CLIENTS; i++) if (g_race.e[i].seated) race_director_hold_on_grid(i);
        if ((int)in_phase >= race_grid_ms()) race_director_set_phase(RACE_PHASE_COUNTDOWN, now);
        break;
    case RACE_PHASE_COUNTDOWN:
        for (int i = 1; i < MAX_CLIENTS; i++) if (g_race.e[i].seated) race_director_hold_on_grid(i);
        if ((int)in_phase >= race_countdown_ms()) {
            g_race.race_start_ms = now;
            for (int i = 1; i < MAX_CLIENTS; i++) if (g_race.e[i].seated) g_race.e[i].lap_start_ms = now;
            race_director_set_phase(RACE_PHASE_RACING, now);
        }
        break;
    case RACE_PHASE_RACING: {
        for (int i = 1; i < MAX_CLIENTS; i++) {
            RaceEntrant *en = &g_race.e[i];
            if (!en->seated) continue;
            if (en->status == RACE_CAR_RACING) race_director_track_car(i, now);
            else {   /* finished or out: the car coasts to a stop and sits out of the way */
                BuggyState *b = &local_state.buggies[en->buggy];
                b->vx *= 0.97f; b->vz *= 0.97f;
                local_state.players[i].in_drive_fwd = 0.0f;
            }
        }
        if (race_cars_collide(g_race.mode)) race_director_collide();
        race_director_order();
        /* elimination: when the leader completes a lap, the last car still running is out */
        if (g_race.mode == RACE_MODE_ELIMINATION) {
            int leader_laps = 0;
            for (int i = 1; i < MAX_CLIENTS; i++)
                if (g_race.e[i].seated && g_race.e[i].status == RACE_CAR_RACING && g_race.e[i].laps_done > leader_laps)
                    leader_laps = g_race.e[i].laps_done;
            while (leader_laps > g_race.leader_laps) {
                g_race.leader_laps++;
                int running = race_director_running();
                if (!race_elim_cut(g_race.mode, g_race.leader_laps, running)) continue;
                int last = -1;
                for (int i = 1; i < MAX_CLIENTS; i++) {
                    RaceEntrant *en = &g_race.e[i];
                    if (!en->seated || en->status != RACE_CAR_RACING) continue;
                    if (last < 0 || en->dist < g_race.e[last].dist) last = i;
                }
                if (last >= 0) {
                    g_race.e[last].status = RACE_CAR_OUT;
                    g_race.e[last].out_order = ++g_race.out_count;
                    printf("[RACE] ELIMINATED client %d after lap %d\n", last, g_race.leader_laps);
                }
            }
            if (race_director_running() == 1) {   /* the last car running wins */
                for (int i = 1; i < MAX_CLIENTS; i++) {
                    RaceEntrant *en = &g_race.e[i];
                    if (en->seated && en->status == RACE_CAR_RACING && g_race.out_count > 0) {
                        en->status = RACE_CAR_FINISHED;
                        en->finish_ms = now - g_race.race_start_ms;
                        g_race.finished_count++;
                        if (!g_race.first_finish_ms) g_race.first_finish_ms = now;
                    }
                }
            }
        }
        int race_ms = (int)(now - g_race.race_start_ms);
        if (race_should_end(g_race.mode, race_ms, race_director_running(), g_race.finished_count,
                            (int)race_now_ms_rel(now, g_race.first_finish_ms))) {
            race_director_finish_race(now);
        }
        break;
    }
    case RACE_PHASE_RESULTS:
        for (int i = 1; i < MAX_CLIENTS; i++) {
            RaceEntrant *en = &g_race.e[i];
            if (!en->seated) continue;
            BuggyState *b = &local_state.buggies[en->buggy];
            b->vx *= 0.95f; b->vz *= 0.95f;
        }
        if ((int)in_phase >= race_results_ms()) {
            int next = race_next_track(g_race.track.id, race_track_count());
            for (int i = 1; i < MAX_CLIENTS; i++) race_director_unseat(i);
            race_director_load_track(next);
            for (int i = 1; i < MAX_CLIENTS; i++) {
                int keep = g_race.e[i].total_points;
                memset(&g_race.e[i], 0, sizeof g_race.e[i]);
                g_race.e[i].buggy = -1;
                g_race.e[i].total_points = keep;
                local_state.players[i].scene_id = g_race.track.scene;
            }
            g_race.lobby_open_ms = 0;
            race_director_set_phase(RACE_PHASE_LOBBY, now);
            printf("[RACE] next: %s (scene %d)\n", race_track_name(next), g_race.track.scene);
        }
        break;
    }
}

/* The scene the race is in (the server's match scene follows it across the rotation). */
static inline int race_director_scene(void) { return g_race.track.scene; }

static inline void race_director_pack(NetRaceState *rs, unsigned int now) {
    memset(rs, 0, sizeof *rs);
    rs->hdr.type = PACKET_RACE_STATE;
    rs->hdr.timestamp = now;
    rs->hdr.scene_id = (unsigned char)g_race.track.scene;
    rs->phase = (unsigned char)g_race.phase;
    rs->mode = (unsigned char)g_race.mode;
    rs->track = (unsigned char)g_race.track.id;
    rs->laps = (unsigned char)(g_race.laps_target > 255 ? 255 : g_race.laps_target);
    rs->next_track = (unsigned char)race_next_track(g_race.track.id, race_track_count());
    unsigned int in_phase = now - g_race.phase_start_ms;
    rs->phase_ms = in_phase;
    int left = 0;
    if (g_race.phase == RACE_PHASE_LOBBY && g_race.lobby_open_ms) left = race_lobby_ms(g_race.mode) - (int)(now - g_race.lobby_open_ms);
    else if (g_race.phase == RACE_PHASE_GRID) left = race_grid_ms() - (int)in_phase;
    else if (g_race.phase == RACE_PHASE_COUNTDOWN) left = race_countdown_ms() - (int)in_phase;
    else if (g_race.phase == RACE_PHASE_RESULTS) left = race_results_ms() - (int)in_phase;
    else if (g_race.phase == RACE_PHASE_RACING && race_session_ms(g_race.mode) > 0)
        left = race_session_ms(g_race.mode) - (int)(now - g_race.race_start_ms);
    else if (g_race.phase == RACE_PHASE_RACING && g_race.first_finish_ms)
        left = race_dnf_grace_ms() - (int)(now - g_race.first_finish_ms);
    rs->phase_left_ms = left > 0 ? (unsigned int)left : 0u;
    rs->light = (unsigned char)(g_race.phase == RACE_PHASE_COUNTDOWN ? race_countdown_light(race_countdown_ms() - (int)in_phase)
                                : (g_race.phase == RACE_PHASE_GRID ? 4 : 0));
    rs->race_ms = (g_race.phase == RACE_PHASE_RACING || g_race.phase == RACE_PHASE_RESULTS) && g_race.race_start_ms
                  ? (g_race.phase == RACE_PHASE_RESULTS ? g_race.phase_start_ms - g_race.race_start_ms : now - g_race.race_start_ms) : 0u;
    int n = 0;
    for (int i = 1; i < MAX_CLIENTS && n < NET_RACE_MAX_CARS; i++) {
        RaceEntrant *en = &g_race.e[i];
        if (!local_state.players[i].active) continue;
        NetRaceCar *c = &rs->cars[n++];
        c->player_id = (unsigned char)i;
        c->status = (unsigned char)en->status;
        c->position = (unsigned char)en->position;
        c->lap = (unsigned char)(en->laps_done < 0 ? 0 : (en->laps_done > 255 ? 255 : en->laps_done));
        c->points = (unsigned short)en->total_points;
        c->dist = en->dist;
        c->last_lap_ms = en->last_lap_ms;
        c->best_lap_ms = en->best_lap_ms;
        c->finish_ms = en->finish_ms;
        if (en->seated) {
            BuggyState *b = &local_state.buggies[en->buggy];
            c->buggy_id = (unsigned char)en->buggy;
            c->gear = (unsigned char)b->gear;
            c->rpm = (unsigned short)(b->rpm < 0 ? 0 : b->rpm);
            c->kmh_x10 = (unsigned short)(rally_speed_kmh(b, SHANKPIT_NET_FIXED_DT) * 10.0f);
            c->slip = (unsigned char)(b->slip * 255.0f);
            c->surface = (unsigned short)b->surface;
            c->flags = (unsigned char)((b->braking ? RACE_CARF_BRAKING : 0) | (b->wheelspin ? RACE_CARF_WHEELSPIN : 0) |
                                       (b->manual ? RACE_CARF_MANUAL : 0) | (now < en->recover_flash_until ? RACE_CARF_RECOVER : 0) |
                                       (b->clutch_manual ? RACE_CARF_CLUTCH : 0) | (b->stalled ? RACE_CARF_STALLED : 0) |
                                       (b->stalled && b->crank_ticks > 0 ? RACE_CARF_CRANKING : 0) |
                                       (g_race.phase <= RACE_PHASE_COUNTDOWN ? RACE_CARF_HELD : 0));
            c->x = b->x; c->z = b->z; c->yaw = b->yaw;
        } else {
            c->buggy_id = 255;
        }
    }
    rs->car_count = (unsigned char)n;
}

#endif /* SHANKPIT_RACE_DIRECTOR_H */
