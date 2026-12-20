/* vip_director_test.c -- PROTECT THE VIP end to end, headless: make test-vip
 *
 * The real director (vip_director.h) on the real engine: the maps built from PARENA into real levels, real
 * destructible brick (brick_world.h), real movement and weapons (shankpit_simulate_movement_tick, update_projectiles,
 * the same calls the server makes each tick), and twelve bots playing whole matches. Checks:
 *   - every map builds, its breakable walls are live, and both extractions are reachable from the VIP's spawn;
 *   - a breach charge planted on brick opens a hole the nav grid walks through; on metal it will not plant;
 *   - the freeze holds everyone still; the walls stand again every round;
 *   - a full match on each map: both kinds of round result happen, the sides swap at half time, the match ends on
 *     the rules' score, the bots blow breaches, and neither side wins everything;
 *   - a human joining mid-round sits out until the next round and takes a bot's seat;
 *   - two runs of the same match are identical. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "physics.h"
#include "net_sim.h"
#include "kit.h"
#include "local_game.h"
#include "brick_world.h"
#include "vip_director.h"

int g_story_cutscene_done = 0;
int g_story_outro_requested = 0;
int g_shankpit_is_server = 1;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)

static unsigned int g_now = 1000;

/* one server tick, in the server's order */
static void tick(void) {
    vip_director_pre_tick(g_now);
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (!p->active) continue;
        phys_set_scene(p->scene_id);
        if (p->state != STATE_DEAD) shankpit_simulate_movement_tick(p, g_now);
        else update_entity(p, SHANKPIT_NET_FIXED_DT, NULL, g_now);
        p->use_was_down = p->in_use;
    }
    update_projectiles(g_now);
    vip_director_post_tick(g_now);
    g_now += VIP_TICK_MS;
}

static void fresh(int map) {
    srand(7);
    g_brick_rng = 0x9E3779B9u;   /* the brick layer's own scatter stream: a fresh match starts it fresh */
    local_init_match(1, MODE_VIP);
    local_state.players[0].active = 0;
    vip_director_init(map, g_now);
}

static int run_until_phase(int phase, int max_ticks) {
    for (int t = 0; t < max_ticks; t++) { if (g_vip.phase == phase) return t; tick(); }
    return -1;
}

/* the nav cell at (x, z) is open */
static int open_at(float x, float z) { return !g_vip_grid.blocked[vip_nav_cell(&g_vip_grid, x, z)]; }

typedef struct {
    int rounds, escort_wins, assassin_wins, extracted, vip_killed, assassins_down, escorts_down, timeouts;
    int swapped, winner, score[2], blown, opened;
    int score_trace[16];
} MatchStats;

static MatchStats play_match(int map, int max_ticks) {
    MatchStats s; memset(&s, 0, sizeof s);
    fresh(map);
    int first = -1, prev_round = 0, prev_phase = g_vip.phase;
    for (int t = 0; t < max_ticks; t++) {
        tick();
        if (g_vip.round != prev_round && g_vip.phase == VIP_PHASE_FREEZE) {
            if (first < 0) first = g_vip.escort_team;
            else if (g_vip.escort_team != first) s.swapped = 1;
            prev_round = g_vip.round;
        }
        if (g_vip.phase == VIP_PHASE_ROUND_END && prev_phase == VIP_PHASE_LIVE) {
            s.rounds++;
            int esc_won = g_vip.round_winner == g_vip.escort_team;
            if (esc_won) s.escort_wins++; else s.assassin_wins++;
            switch (g_vip.reason) {
            case VIP_END_EXTRACTED: s.extracted++; break;
            case VIP_END_VIP_KILLED: s.vip_killed++; break;
            case VIP_END_ASSASSINS_DOWN: s.assassins_down++; break;
            case VIP_END_ESCORTS_DOWN: s.escorts_down++; break;
            default: s.timeouts++; break;
            }
            if (s.rounds < 16) s.score_trace[s.rounds] = g_vip.score[0] * 100 + g_vip.score[1];
        }
        prev_phase = g_vip.phase;
        if (g_vip.phase == VIP_PHASE_MATCH_END) {
            s.winner = g_vip.match_winner;
            s.score[0] = g_vip.score[0]; s.score[1] = g_vip.score[1];
            s.blown = g_vip.breaches_blown; s.opened = g_vip.breaches_opened;
            return s;
        }
    }
    s.winner = -1;
    return s;
}

int main(int argc, char **argv) {
    int matches_per_map = argc > 1 ? atoi(argv[1]) : 1;

    /* ---- every map builds into a live level ---- */
    for (int m = 0; m < vip_map_count(); m++) {
        fresh(m);
        CHECK(brick_world_is_active());
        CHECK(map_count > vip_map_box_count(m));
        float vx = (float)vip_map_spawn(m, 0, 0, 0), vz = (float)vip_map_spawn(m, 0, 0, 1);
        for (int k = 0; k < vip_map_extract_count(m); k++) {
            int d = vip_nav_dist(&g_vip_grid, &g_vip_zone_field[k], vx, vz);
            printf("%-9s VIP spawn -> extraction %d: %d cells (%.0f units)\n", vip_maps_name(m), k, d, d * VIP_NAV_CELL);
            CHECK(d != VIP_NAV_FAR && d > 40);
        }
        /* assassins can reach the VIP's spawn too */
        VipNavField f;
        vip_nav_field(&g_vip_grid, &f, vx, vz);
        CHECK(vip_nav_dist(&g_vip_grid, &f, (float)vip_map_spawn(m, 1, 0, 0), (float)vip_map_spawn(m, 1, 0, 1)) != VIP_NAV_FAR);
        /* every authored breach stands against a breakable wall, with its stand point open */
        for (int k = 0; k < vip_map_breach_count(m); k++) {
            float wx = (float)vip_map_breach(m, k, 0), wz = (float)vip_map_breach(m, k, 1);
            int mat = vip_maps_material_at(m, wx, 5.0f, wz, 0.5f);
            CHECK(mat == VIP_MAT_BRICK || mat == VIP_MAT_WOOD || mat == VIP_MAT_CONCRETE);
            CHECK(open_at((float)vip_map_breach(m, k, 3), (float)vip_map_breach(m, k, 4)));
        }
    }

    /* ---- a breach charge on brick opens a walkable hole; on metal it never plants ---- */
    {
        fresh(0);
        /* the warmup has filled the seats; take an escort-side bot and make it a human standing at the north breach */
        run_until_phase(VIP_PHASE_LIVE, 2000);
        CHECK(g_vip.phase == VIP_PHASE_LIVE);
        int pid = -1;
        for (int i = 1; i < MAX_CLIENTS; i++)
            if (local_state.players[i].active && g_vip.role[i] == VIP_ROLE_ESCORT) { pid = i; break; }
        CHECK(pid > 0);
        PlayerState *p = &local_state.players[pid];
        p->is_bot = 0;   /* drive it by hand */
        float wx = (float)vip_map_breach(0, 0, 0), wz = (float)vip_map_breach(0, 0, 1);
        float sx = (float)vip_map_breach(0, 0, 3), sz = (float)vip_map_breach(0, 0, 4);
        CHECK(!open_at(wx, wz));
        unsigned int serial0 = brick_world_commit_serial();
        p->x = sx; p->z = sz; p->y = 0.5f; p->vx = p->vz = 0.0f;
        p->yaw = vip_yaw_to(wx - sx, wz - sz); p->pitch = -5.0f;
        int planted_at = -1;
        for (int t = 0; t < 60; t++) {
            p->x = sx; p->z = sz; p->in_use = 1; p->in_fwd = p->in_strafe = 0.0f;
            p->yaw = vip_yaw_to(wx - sx, wz - sz); p->pitch = -5.0f;
            tick();
            if (planted_at < 0 && g_vip.charges[pid] == 0) planted_at = t;
        }
        printf("breach: planted after %d ticks (rule %d ms)\n", planted_at, vip_breach_plant_ms());
        CHECK(planted_at >= vip_breach_plant_ms() / (int)VIP_TICK_MS - 2 && planted_at <= vip_breach_plant_ms() / (int)VIP_TICK_MS + 2);
        /* walk away and let it blow */
        p->in_use = 0;
        p->z = sz + (sz > wz ? 30.0f : -30.0f);
        for (int t = 0; t < (vip_breach_fuse_ms() + 400) / (int)VIP_TICK_MS && g_vip.phase == VIP_PHASE_LIVE; t++) {
            p->in_use = 0; p->in_fwd = p->in_strafe = 0.0f; tick();
        }
        vip_nav_refresh();
        printf("breach: wall cell open after the blast: %d (serial %u -> %u), opened %d\n", open_at(wx, wz), serial0,
               brick_world_commit_serial(), g_vip.breaches_opened);
        CHECK(brick_world_commit_serial() != serial0);
        CHECK(g_vip.breaches_opened >= 1);
        CHECK(open_at(wx, wz));
        /* metal: the boundary */
        int pid2 = -1;
        for (int i = 1; i < MAX_CLIENTS; i++)
            if (i != pid && local_state.players[i].active && g_vip.role[i] == VIP_ROLE_ESCORT && g_vip.charges[i] > 0 &&
                local_state.players[i].state != STATE_DEAD) { pid2 = i; break; }
        CHECK(pid2 > 0);
        if (pid2 > 0) {
            PlayerState *q = &local_state.players[pid2];
            q->is_bot = 0;
            for (int t = 0; t < 40 && g_vip.phase == VIP_PHASE_LIVE; t++) {
                q->x = -354.0f; q->z = 0.0f; q->y = 0.5f; q->yaw = 90.0f; q->pitch = 0.0f; q->in_use = 1;
                q->vx = q->vz = 0.0f;
                tick();
            }
            CHECK(g_vip.charges[pid2] == 1);
        }
    }

    /* ---- the freeze holds, the walls stand again every round ---- */
    {
        fresh(1);
        run_until_phase(VIP_PHASE_FREEZE, 2000);
        CHECK(g_vip.phase == VIP_PHASE_FREEZE && g_vip.round == 1);
        float x0[MAX_CLIENTS], z0[MAX_CLIENTS];
        for (int i = 0; i < MAX_CLIENTS; i++) { x0[i] = local_state.players[i].x; z0[i] = local_state.players[i].z; }
        for (int t = 0; t < 100; t++) tick();
        float worst = 0.0f;
        int team_n[2] = { 0, 0 }, vip_n = 0;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            PlayerState *p = &local_state.players[i];
            if (!p->active) continue;
            float d = fabsf(p->x - x0[i]) + fabsf(p->z - z0[i]);
            if (d > worst) worst = d;
            if (vip_team_valid(p->team_id)) team_n[p->team_id]++;
            if (g_vip.role[i] == VIP_ROLE_VIP) vip_n++;
        }
        printf("freeze: worst drift %.2f units; teams %d v %d, %d VIP\n", worst, team_n[0], team_n[1], vip_n);
        CHECK(worst < 0.5f);
        CHECK(team_n[0] == vip_team_size() && team_n[1] == vip_team_size());
        CHECK(vip_n == 1);
        CHECK(g_vip.role[g_vip.vip_pid] == VIP_ROLE_VIP && local_state.players[g_vip.vip_pid].team_id == g_vip.escort_team);
        CHECK(local_state.players[g_vip.vip_pid].health == vip_health());
        /* damage a wall, end the round, check it is whole again in the next */
        run_until_phase(VIP_PHASE_LIVE, 1000);
        brick_world_on_blast(SCENE_CUSTOM_LEVEL, -320.0f, 6.0f, -60.0f, 9.0f, 600, WPN_MISSILE);
        LevelBrickCell cells[64];
        int dmg = brick_world_export_damage(cells, 64);
        CHECK(dmg > 0);
        vip_end_round(g_vip.escort_team, VIP_END_TIME, g_now);
        int r = g_vip.round;
        for (int t = 0; t < 2000 && g_vip.round == r; t++) tick();
        int after = brick_world_export_damage(cells, 64);
        printf("walls: %d damaged cells before the round ended, %d after the next began\n", dmg, after);
        CHECK(after == 0);
    }

    /* ---- a human joining mid-round sits out, then takes a bot's seat ---- */
    {
        fresh(0);
        run_until_phase(VIP_PHASE_LIVE, 2000);
        int slot = -1;
        for (int i = 1; i < MAX_CLIENTS; i++) if (!local_state.players[i].active) { slot = i; break; }
        PlayerState *h = &local_state.players[slot];
        memset(h, 0, sizeof *h);
        h->id = slot; h->active = 1; h->is_bot = 0; h->state = STATE_ALIVE; h->health = 100;
        vip_director_on_join(slot, g_now);
        CHECK(h->state == STATE_DEAD && vip_team_valid(h->team_id));
        int r = g_vip.round;
        for (int t = 0; t < 20000 && g_vip.round == r; t++) tick();
        CHECK(g_vip.round == r + 1);
        CHECK(h->state != STATE_DEAD);
        CHECK(vip_count_team(h->team_id, 0, 0) == vip_team_size());
        CHECK(vip_count_team(h->team_id, 1, 0) == 1);
        printf("join: slot %d sat out round %d, plays round %d on team %d as role %d\n", slot, r, g_vip.round, h->team_id,
               g_vip.role[slot]);
    }

    /* ---- whole matches ---- */
    int all_extract = 0, all_kill = 0, all_esc = 0, all_ass = 0, all_open = 0;
    for (int m = 0; m < vip_map_count(); m++) {
        for (int k = 0; k < matches_per_map; k++) {
            g_now = 1000u + (unsigned int)k * 7919u;
            MatchStats s = play_match(m, 400000);
            printf("%-9s match %d: %s %d:%d in %d rounds | escorts won %d, assassins %d | extracted %d, VIP killed %d, "
                   "assassins wiped %d, escort wiped %d, time %d | charges %d, walls opened %d | swapped %d\n",
                   vip_maps_name(m), k, s.winner == 0 ? "RED" : s.winner == 1 ? "BLUE" : "NONE", s.score[0], s.score[1],
                   s.rounds, s.escort_wins, s.assassin_wins, s.extracted, s.vip_killed, s.assassins_down, s.escorts_down,
                   s.timeouts, s.blown, s.opened, s.swapped);
            CHECK(s.winner == 0 || s.winner == 1);
            CHECK(s.score[0] == vip_rounds_to_win() || s.score[1] == vip_rounds_to_win());
            CHECK(s.rounds >= vip_rounds_to_win());
            if (s.rounds > vip_half_rounds()) CHECK(s.swapped);
            all_extract += s.extracted; all_kill += s.vip_killed + s.escorts_down;
            all_esc += s.escort_wins; all_ass += s.assassin_wins; all_open += s.opened;
        }
    }
    printf("all matches: escorts won %d rounds, assassins %d; %d extractions, %d VIP deaths; %d walls opened\n",
           all_esc, all_ass, all_extract, all_kill, all_open);
    CHECK(all_extract > 0);
    CHECK(all_kill > 0);
    CHECK(all_open > 0);
    /* neither side should win everything: between a fifth and four fifths of rounds to the escorts */
    CHECK(all_esc * 5 >= all_esc + all_ass && all_esc * 5 <= 4 * (all_esc + all_ass));

    /* ---- the same match twice is the same match ---- */
    {
        g_now = 5000;
        MatchStats a = play_match(1, 400000);
        g_now = 5000;
        MatchStats b = play_match(1, 400000);
        CHECK(a.rounds == b.rounds && a.score[0] == b.score[0] && a.score[1] == b.score[1]);
        CHECK(memcmp(a.score_trace, b.score_trace, sizeof a.score_trace) == 0);
        printf("determinism: %d:%d in %d rounds, twice\n", a.score[0], a.score[1], a.rounds);
    }

    if (g_fail) { printf("vip_director_test: %d FAILED\n", g_fail); return 1; }
    printf("vip_director_test OK\n");
    return 0;
}
