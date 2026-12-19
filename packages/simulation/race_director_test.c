/* race_director_test.c -- BEDROCK RACERS end to end, headless: make test-race
 *
 * The real race director (race_director.h) over the real local_state, the real rally cars (rally_car.h through
 * buggy_tick_all, exactly the server's call), and a field of bots that drive the way bin/shank_racebot does
 * (racebot_drive.h) -- their sticks go in through shankpit_apply_usercmd_inputs, the same door a UDP UserCmd uses.
 * Every track, every mode: the lobby fills, the grid forms and holds, the lights go out, cars lap, the order is
 * right, the flag falls, results, and the rotation moves on. Plus the off-track recovery and the joiner-mid-race. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "physics.h"
#include "net_sim.h"
#include "kit.h"
#include "local_game.h"
#include "rally_rules_host.h"
#include "racebot_drive.h"
#include "race_director.h"

int g_story_cutscene_done = 0;
int g_story_outro_requested = 0;
int g_shankpit_is_server = 1;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)

static RacebotState g_bots[MAX_CLIENTS];
static unsigned int g_now = 1000;

static void add_racer(int i) {
    PlayerState *p = &local_state.players[i];
    memset(p, 0, sizeof *p);
    p->id = i; p->active = 1; p->state = STATE_ALIVE; p->health = 100;
    racebot_reset(&g_bots[i], i);
}

/* one server tick: bots think from what they can see, then the server's order of play */
static void tick(int bots_drive) {
    int can_go = g_race.phase == RACE_PHASE_RACING;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (!p->active || !bots_drive) continue;
        UserCmd cmd; memset(&cmd, 0, sizeof cmd);
        RaceEntrant *en = &g_race.e[i];
        if (en->seated) {
            BuggyState *b = &local_state.buggies[en->buggy];
            int grip = rally_surface_grip_permille(race_track_surface_at(&g_race.track, b->x, b->z));
            RacebotOut o = racebot_drive(&g_bots[i], &g_race.track, b->x, b->z, b->yaw,
                                         rally_speed_kmh(b, SHANKPIT_NET_FIXED_DT), grip, can_go, g_now);
            cmd.fwd = o.fwd; cmd.str = o.steer;
            if (o.handbrake) cmd.buttons |= BTN_JUMP;
        }
        cmd.yaw = p->yaw;
        shankpit_apply_usercmd_inputs(p, &cmd);
    }
    race_director_pre_tick(g_now);
    buggy_tick_all(g_now);
    race_director_post_tick(g_now);
    g_now += 16;
}

static int run_until_phase(int phase, int max_ticks) {
    for (int t = 0; t < max_ticks; t++) { if (g_race.phase == phase) return t; tick(1); }
    return -1;
}

static void reset_world(int mode, int track, int racers) {
    memset(&local_state.players, 0, sizeof local_state.players);
    race_director_init(mode, track, g_now);
    phys_set_scene(g_race.track.scene);
    for (int i = 1; i <= racers; i++) add_racer(i);
}

/* a full race; returns ticks of racing, fills best lap */
static int full_race(int mode, int track, int racers, unsigned int *best_lap) {
    reset_world(mode, track, racers);
    int lobby = run_until_phase(RACE_PHASE_GRID, 2000);
    CHECK(lobby >= 0);
    /* on the grid the cars are held: nobody moves while the engines rev */
    float x0 = local_state.buggies[g_race.e[1].buggy].x;
    int cd = run_until_phase(RACE_PHASE_RACING, 1000);
    CHECK(cd > 0);
    CHECK(fabsf(local_state.buggies[g_race.e[1].buggy].x - x0) < 0.01f);
    float rpm_held = local_state.buggies[g_race.e[1].buggy].rpm;
    CHECK(rpm_held > 2000.0f);       /* the bots revved on the line */
    int ticks = run_until_phase(RACE_PHASE_RESULTS, 60 * 60 * 15);
    *best_lap = 0;
    for (int i = 1; i <= racers; i++)
        if (g_race.e[i].best_lap_ms && (!*best_lap || g_race.e[i].best_lap_ms < *best_lap)) *best_lap = g_race.e[i].best_lap_ms;
    return ticks;
}

int main(void) {
    local_init_match(1, MODE_RACE);
    local_state.game_mode = MODE_RACE;
    rally_rules_install();

    /* ---- the tracks load from PARENA and are sane ---- */
    for (int t = 0; t < race_track_count(); t++) {
        RaceTrack rt;
        CHECK(race_track_load(&rt, t));
        printf("track %d %-13s scene %d, %2d points, lap %.0f units (%.2f km), half-width %.0f, %d laps\n", t,
               race_track_name(t), rt.scene, rt.n, rt.total, rt.total * RALLY_M_PER_UNIT / 1000.0f, rt.half_w, rt.laps);
        CHECK(rt.total > 600.0f);
        /* the grid is behind the line and on the track */
        for (int k = 0; k < 8; k++) {
            float gx, gz, gy;
            race_track_grid_slot(&rt, k, &gx, &gz, &gy);
            CHECK(race_track_locate(&rt, gx, gz, -1, 0, NULL, NULL) < rt.half_w);
        }
    }

    /* ---- every track, a 6-car CIRCUIT race to the flag ---- */
    for (int t = 0; t < race_track_count(); t++) {
        unsigned int best = 0;
        int ticks = full_race(RACE_MODE_CIRCUIT, t, 6, &best);
        int finished = 0, dnf = 0, pos_seen = 0;
        for (int i = 1; i <= 6; i++) {
            if (g_race.e[i].status == RACE_CAR_FINISHED) finished++;
            if (g_race.e[i].status == RACE_CAR_DNF) dnf++;
            pos_seen |= 1 << g_race.e[i].position;
        }
        printf("%-13s CIRCUIT: race %.1f s, %d finished, %d DNF, best lap %.2f s (avg %.0f km/h)\n",
               race_track_name(t), ticks * 0.016f, finished, dnf, best / 1000.0f,
               best ? g_race.track.total * RALLY_M_PER_UNIT / (best / 1000.0f) * 3.6f : 0.0f);
        CHECK(ticks > 0);
        CHECK(finished >= 5);                      /* the bots can drive every track */
        CHECK(pos_seen == 0x7e);                   /* positions 1..6, each once */
        /* P1 has the shortest finish time, and the order matches the times */
        for (int i = 1; i <= 6; i++) for (int j = 1; j <= 6; j++)
            if (g_race.e[i].status == RACE_CAR_FINISHED && g_race.e[j].status == RACE_CAR_FINISHED &&
                g_race.e[i].position < g_race.e[j].position) CHECK(g_race.e[i].finish_ms <= g_race.e[j].finish_ms);
        for (int i = 1; i <= 6; i++) if (g_race.e[i].position == 1) CHECK(g_race.e[i].total_points == 25);
        /* a lap is a realistic rally lap: 40-180 km/h average */
        float avg = g_race.track.total * RALLY_M_PER_UNIT / (best / 1000.0f) * 3.6f;
        CHECK(best > 0 && avg > 40.0f && avg < 180.0f);
        /* results -> the rotation moves to the next track, back in the lobby, cars cleared */
        int nxt = race_next_track(t, race_track_count());
        CHECK(run_until_phase(RACE_PHASE_LOBBY, 2000) >= 0);
        CHECK(g_race.track.id == nxt);
    }

    /* ---- ELIMINATION: the last car each lap is out until one is left ---- */
    {
        unsigned int best;
        int ticks = full_race(RACE_MODE_ELIMINATION, 1, 4, &best);
        int outs = 0, winners = 0;
        for (int i = 1; i <= 4; i++) {
            if (g_race.e[i].status == RACE_CAR_OUT) outs++;
            if (g_race.e[i].status == RACE_CAR_FINISHED) { winners++; CHECK(g_race.e[i].position == 1); }
        }
        printf("ELIMINATION on %s: %.1f s, %d out, %d winner, laps target %d\n", race_track_name(1), ticks * 0.016f,
               outs, winners, g_race.laps_target);
        CHECK(outs == 3 && winners == 1);
        for (int i = 1; i <= 4; i++)    /* first out is last */
            if (g_race.e[i].status == RACE_CAR_OUT) CHECK(g_race.e[i].position == 5 - g_race.e[i].out_order);
    }

    /* ---- TIME TRIAL: a timed session, best lap wins, cars pass through each other ---- */
    {
        unsigned int best;
        int ticks = full_race(RACE_MODE_TIME_TRIAL, 1, 3, &best);
        printf("TIME TRIAL: session %.1f s, best lap %.2f s\n", ticks * 0.016f, best / 1000.0f);
        CHECK(ticks * 16 >= race_session_ms(RACE_MODE_TIME_TRIAL) - 100);
        for (int i = 1; i <= 3; i++) if (g_race.e[i].position == 1) CHECK(g_race.e[i].best_lap_ms == best);
    }

    /* ---- PRACTICE: straight onto the track, never ends; a car pushed off the world comes back ---- */
    {
        reset_world(RACE_MODE_PRACTICE, 0, 2);
        for (int t = 0; t < 20; t++) tick(1);
        CHECK(g_race.phase == RACE_PHASE_RACING);
        for (int t = 0; t < 60 * 30; t++) tick(1);
        CHECK(g_race.phase == RACE_PHASE_RACING);
        BuggyState *b = &local_state.buggies[g_race.e[1].buggy];
        b->x += 600.0f;                                  /* dumped way off the track */
        float d0 = g_race.e[1].dist;
        for (int t = 0; t < 60 * 4; t++) tick(1);
        float off = race_track_locate(&g_race.track, b->x, b->z, -1, 0, NULL, NULL);
        printf("PRACTICE recovery: back %.1f units off the line, race distance %.0f -> %.0f\n", off, d0, g_race.e[1].dist);
        CHECK(off < g_race.track.half_w);
        CHECK(fabsf(g_race.e[1].dist - d0) < 400.0f);  /* no free progress from the teleport */
        /* a newcomer mid-practice gets a car at once */
        add_racer(5);
        tick(1);
        CHECK(g_race.e[5].seated);
    }

    /* ---- a joiner mid-CIRCUIT waits for the next race; a leaver's car is removed ---- */
    {
        reset_world(RACE_MODE_CIRCUIT, 2, 3);
        run_until_phase(RACE_PHASE_RACING, 3000);
        for (int t = 0; t < 120; t++) tick(1);
        add_racer(6);
        tick(1);
        CHECK(!g_race.e[6].seated && g_race.e[6].status == RACE_CAR_WAITING);
        int bslot = g_race.e[2].buggy;
        local_state.players[2].active = 0;
        tick(1);
        CHECK(!local_state.buggies[bslot].active);
        NetRaceState rs;
        race_director_pack(&rs, g_now);
        CHECK(rs.car_count == 3 && rs.phase == RACE_PHASE_RACING && rs.track == 2);
        int saw6 = 0;
        for (int k = 0; k < rs.car_count; k++) if (rs.cars[k].player_id == 6) { saw6 = 1; CHECK(rs.cars[k].status == RACE_CAR_WAITING); }
        CHECK(saw6);
    }

    if (g_fail) { printf("race_director_test: %d FAILED\n", g_fail); return 1; }
    printf("race_director_test OK\n");
    return 0;
}
