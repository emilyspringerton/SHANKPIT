/* mission_director_test.c -- BIG_O Act I Mission 1 in the world, end to end, headless: make test-mission
 *
 * The real director (mission_director.h) on the real engine: SECTOR-2 built from PARENA into a real level, real
 * movement (shankpit_simulate_movement_tick, the server's own call), the real rulebook (mission.c) and witness sim.
 * A scripted crew member walks the building on the nav grid and presses USE where a player would. Checks:
 *   - the level builds; every place the mission needs is reachable on foot from where you arrive;
 *   - the clean run: elevator, smock, Sector-2, the PIN over the supervisor's shoulder, the drive on his break, the
 *     swap, the mop, the elevator down, the upload -- MISSION COMPLETE, then a fresh night;
 *   - the supervisor keeps his shift (desk, couch, desk) and the techs walk their rounds;
 *   - he comes back to a drive in his terminal: FAILED; the window closes at 03:00: FAILED;
 *   - the rules hold in the world: no chute without being in the hallway, no Sector-2 credit without the smock, no
 *     elevator out without the mop, a stranger on the lab floor is noticed;
 *   - two runs of the clean night are identical. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "physics.h"
#include "net_sim.h"
#include "kit.h"
#include "local_game.h"
#include "mission_director.h"

int g_story_cutscene_done = 0;
int g_story_outro_requested = 0;
int g_shankpit_is_server = 1;

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)

static unsigned int g_now = 1000;
static const int ME = 1;

static void tick(void) {
    mis_director_pre_tick(g_now);
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (!p->active) continue;
        phys_set_scene(p->scene_id);
        if (p->state != STATE_DEAD) shankpit_simulate_movement_tick(p, g_now);
        else update_entity(p, SHANKPIT_NET_FIXED_DT, NULL, g_now);
        p->use_was_down = p->in_use;
    }
    mis_director_post_tick(g_now);
    g_now += MIS_TICK_MS;
}

static PlayerState *me(void) { return &local_state.players[ME]; }

static void fresh(void) {
    srand(7);
    g_now = 1000;
    local_init_match(1, MODE_MISSION);
    local_state.players[0].active = 0;
    mis_director_init(0, g_now);
    PlayerState *p = me();
    memset(p, 0, sizeof *p);
    p->id = ME;
    p->active = 1;
    p->scene_id = SCENE_CUSTOM_LEVEL;
    phys_respawn(p, g_now);
    mis_director_on_join(ME, g_now);
}

static void idle(int ticks) {
    for (int t = 0; t < ticks; t++) { me()->in_fwd = me()->in_strafe = 0.0f; me()->in_use = 0; tick(); }
}

/* walk to (x, z) on the nav grid at a run; 1 once there */
static VipNavField g_f;
static int walk_to(float x, float z, float arrive, int max_ticks) {
    vip_nav_field(&g_mis_grid, &g_f, x, z);
    for (int t = 0; t < max_ticks; t++) {
        PlayerState *p = me();
        p->in_use = 0;
        if (mis_walk(p, &g_f, x, z, arrive, 1.0f)) { p->in_fwd = p->in_strafe = 0.0f; tick(); return 1; }
        tick();
    }
    printf("  walk_to(%.0f, %.0f) stuck at (%.1f, %.1f)\n", x, z, me()->x, me()->z);
    return 0;
}
static int walk_pt(int pt, float arrive) { return walk_to(mis_pt_x(0, pt), mis_pt_z(0, pt), arrive, 1500); }
static void press(void) { me()->in_use = 1; tick(); me()->in_use = 0; tick(); }
static int wslot(void) { return g_mis.wslot[ME]; }

/* stand behind the supervisor, eyes on his screen, hold USE until the PIN is known (a caught lean-in means: again) */
static int surf(void) {
    float bx = mis_pt_x(0, MIS_PT_SUP_DESK) - 9.0f, bz = mis_pt_z(0, MIS_PT_SUP_DESK) + 1.5f;
    if (!walk_to(bx, bz, 1.5f, 1500)) return 0;
    for (int tries = 0; tries < 12 && !g_mis.m.pin_known; tries++) {
        PlayerState *p = me();
        int waited = 0;   /* a player watches the HUD's "SEEN BY" and leans in when it reads zero */
        while (mis_watchers(ME) > 0 && waited < 60 * 8) { idle(1); waited++; }
        if (tries == 0) printf("  surf try %d: waited %d ticks for no eyes (%d watching)\n", tries, waited, mis_watchers(ME));
        p->yaw = mis_yaw_to(mis_pt_x(0, MIS_PT_TERMINAL) - p->x, mis_pt_z(0, MIS_PT_TERMINAL) - p->z);
        if (!mis_can_surf(ME)) {
            const PlayerState *sv = &local_state.players[mis_supervisor_pid()];
            printf("  no surf: me (%.1f,%.1f yaw %.0f) sup (%.1f,%.1f yaw %.0f) state %d pin %d\n", p->x, p->z, p->yaw,
                   sv->x, sv->z, sv->yaw, g_mis.sup_state, g_mis.m.pin_known);
        }
        CHECK(mis_can_surf(ME));
        for (int t = 0; t < 400 && !g_mis.m.pin_known; t++) {
            me()->in_fwd = me()->in_strafe = 0.0f; me()->in_use = 1; tick();
            if (g_mis.surf_ms[ME] == 0 && t > 10) break;   /* a try finished: caught, or done */
        }
        me()->in_use = 0;
        idle(60);   /* straighten up before trying again */
    }
    return g_mis.m.pin_known;
}

static int run_clean_night(int verbose) {
    fresh();
    if (verbose) g_mis.ws.out = stdout;
    CHECK(wslot() == 0);
    /* up */
    CHECK(walk_pt(MIS_PT_ELEVATOR_BOTTOM, 4.0f));
    press();
    CHECK(fabsf(me()->z - mis_pt_z(0, MIS_PT_ARRIVE_TOP)) < 3.0f && fabsf(me()->x - mis_pt_x(0, MIS_PT_ARRIVE_TOP)) < 3.0f);
    CHECK(g_mis.ws.p[0].zone == ZONE_GENERATOR);
    /* the smock */
    CHECK(walk_pt(MIS_PT_LAUNDRY_CHUTE, 4.0f));
    press();
    CHECK(g_mis.m.has_smock && g_mis.ws.p[0].costume == COS_LAB_SMOCK);
    /* the PIN: in through the Sector-2 door, across the floor into Room 404, behind him */
    CHECK(surf());
    CHECK(g_mis.m.in_sector2);
    if (verbose) printf("  PIN at night minute %d (phase %d), decorum %d\n", g_mis.m.minutes, g_mis.phase, g_mis.ws.p[0].decorum);
    /* wait (out of his way, by the glass) for his break */
    walk_to(70.0f, -40.0f, 2.0f, 800);
    int waited = 0;
    while (g_mis.m.supervisor_present && waited < 60 * 70) { idle(1); waited++; }
    CHECK(!g_mis.m.supervisor_present);
    CHECK(walk_pt(MIS_PT_TERMINAL, 4.0f));
    press();
    CHECK(g_mis.m.drive_in);
    for (int t = 0; t < 60 * 20 && g_mis.m.transfer_pct < 100; t++) idle(1);
    CHECK(g_mis.m.transfer_pct == 100);
    press();
    CHECK(g_mis.m.data_stolen && !g_mis.m.drive_in);
    if (verbose) printf("  data at night minute %d, supervisor state %d\n", g_mis.m.minutes, g_mis.sup_state);
    /* the elevator will not take a lab tech out */
    CHECK(walk_pt(MIS_PT_ELEVATOR_TOP, 4.0f));
    press();
    CHECK(!g_mis.m.escaped && me()->z > 50.0f);
    /* the mop, then out */
    CHECK(walk_pt(MIS_PT_MOP, 4.0f));
    press();
    CHECK(g_mis.ws.p[0].costume == COS_JANITOR);
    CHECK(walk_pt(MIS_PT_ELEVATOR_TOP, 4.0f));
    press();
    CHECK(g_mis.m.escaped);
    CHECK(me()->x > 170.0f);   /* in the basement */
    CHECK(walk_pt(MIS_PT_CENTRIFUGE, 4.0f));
    press();
    CHECK(g_mis.m.state == M_COMPLETE);
    idle(4);
    CHECK(g_mis.phase == MIS_PHASE_RESULT && g_mis.completes == 1);
    int done_at = g_mis.m.minutes;
    if (verbose) printf("  COMPLETE at night minute %d (%02d:%02d), decorum %d\n", done_at, (23 + done_at / 60) % 24, done_at % 60, g_mis.ws.p[0].decorum);
    /* a fresh night */
    idle((int)(mis_result_ms() / MIS_TICK_MS) + 4);
    CHECK(g_mis.phase == MIS_PHASE_BRIEFING && g_mis.m.state == M_ACTIVE && g_mis.night == 2);
    CHECK(g_mis.ws.p[0].costume == COS_SUIT && me()->x > 170.0f);
    return done_at;
}

int main(void) {
    /* ---- the level, and every place on foot ---- */
    fresh();
    CHECK(map_count >= mis_map_box_count(0));
    CHECK(g_mis.npc_count == 1 + mis_tech_count());
    CHECK(mis_supervisor_pid() > 0);
    {
        VipNavField f;
        vip_nav_field(&g_mis_grid, &f, mis_pt_x(0, MIS_PT_ARRIVE_TOP), mis_pt_z(0, MIS_PT_ARRIVE_TOP));
        static const int up[] = { MIS_PT_LAUNDRY_CHUTE, MIS_PT_MOP, MIS_PT_ELEVATOR_TOP, MIS_PT_TERMINAL, MIS_PT_SUP_DESK, MIS_PT_SUP_COUCH };
        for (unsigned k = 0; k < sizeof up / sizeof up[0]; k++) {
            int d = vip_nav_dist(&g_mis_grid, &f, mis_pt_x(0, up[k]), mis_pt_z(0, up[k]));
            printf("hallway -> point %d: %d cells\n", up[k], d);
            CHECK(d != VIP_NAV_FAR);
        }
        for (int k = 0; k < mis_map_tech_count(0); k++)
            CHECK(vip_nav_dist(&g_mis_grid, &f, (float)mis_map_tech(0, k, 0), (float)mis_map_tech(0, k, 1)) != VIP_NAV_FAR);
        /* the basement is sealed: only the elevator reaches it */
        CHECK(vip_nav_dist(&g_mis_grid, &f, mis_pt_x(0, MIS_PT_CENTRIFUGE), mis_pt_z(0, MIS_PT_CENTRIFUGE)) == VIP_NAV_FAR);
        CHECK(mis_maps_zone_at(0, mis_pt_x(0, MIS_PT_LAUNDRY_CHUTE), mis_pt_z(0, MIS_PT_LAUNDRY_CHUTE)) == ZONE_GENERATOR);
        CHECK(mis_maps_zone_at(0, mis_pt_x(0, MIS_PT_TERMINAL), mis_pt_z(0, MIS_PT_TERMINAL)) == ZONE_LAB);
        CHECK(mis_maps_zone_at(0, mis_pt_x(0, MIS_PT_CENTRIFUGE), mis_pt_z(0, MIS_PT_CENTRIFUGE)) == ZONE_PUBLIC);
    }

    /* ---- eyes: in front sees, behind does not, concrete blocks, glass does not ---- */
    {
        fresh();
        MisNpc *n = &g_mis.npc[1];
        PlayerState *t = &local_state.players[n->pid], *p = me();
        t->x = -35.0f; t->z = -17.0f; t->y = 0.5f; t->yaw = -90.0f;           /* facing east down an aisle */
        p->x = -10.0f; p->z = -17.0f; p->y = 0.5f;
        int front = mis_tech_sees(n, p);
        p->x = -60.0f;
        int behind = mis_tech_sees(n, p);
        t->x = 30.0f; t->z = -40.0f; t->yaw = -90.0f;                          /* on the floor, looking at Room 404 */
        p->x = 70.0f; p->z = -40.0f;
        int glass = mis_tech_sees(n, p);
        t->x = 0.0f; t->z = 40.0f; t->yaw = 180.0f;                            /* facing the hallway wall */
        p->x = 0.0f; p->z = 62.0f;
        int wall = mis_tech_sees(n, p);
        printf("eyes: front %d behind %d through glass %d through concrete %d\n", front, behind, glass, wall);
        CHECK(front && !behind && glass && !wall);
    }

    /* ---- the shift and the rounds: an hour of night with nobody doing anything ---- */
    {
        fresh();
        int sp = mis_supervisor_pid(), tech_pid = g_mis.npc[1].pid;
        float tx0 = local_state.players[tech_pid].x, tz0 = local_state.players[tech_pid].z, travelled = 0.0f;
        int saw_break = 0, saw_back = 0;
        for (int t = 0; t < (int)((mis_briefing_ms() + 75 * mis_ms_per_minute()) / MIS_TICK_MS); t++) {
            idle(1);
            const PlayerState *tp = &local_state.players[tech_pid];
            travelled += sqrtf(mis_dist2(tp->x, tp->z, tx0, tz0)); tx0 = tp->x; tz0 = tp->z;
            if (g_mis.sup_state == MIS_SUP_ON_BREAK) saw_break = 1;
            if (saw_break && g_mis.sup_state == MIS_SUP_AT_DESK) saw_back = 1;
        }
        printf("shift: break %d, back %d, a tech walked %.0f units, supervisor at (%.0f, %.0f)\n", saw_break, saw_back,
               travelled, local_state.players[sp].x, local_state.players[sp].z);
        CHECK(saw_break && saw_back);
        CHECK(travelled > 200.0f);
        CHECK(g_mis.m.state == M_ACTIVE);   /* an idle crew in the basement is not noticed and fails nothing */
    }

    /* ---- the rules in the world ---- */
    {
        fresh();
        walk_pt(MIS_PT_ELEVATOR_BOTTOM, 4.0f); press();
        /* no smock: the floor is not yours, and somebody notices a suit among the smocks */
        int start = g_mis.ws.p[0].decorum;
        walk_to(-35.0f, -17.0f, 3.0f, 1500);
        CHECK(g_mis.ws.p[0].zone == ZONE_LAB && !g_mis.m.in_sector2);
        int seen_ticks = 0, total = (int)(mis_briefing_ms() / MIS_TICK_MS) + (int)(20 * mis_ms_per_minute() / MIS_TICK_MS);
        for (int t = 0; t < total; t++) { idle(1); if (mis_watchers(ME) > 0) seen_ticks++; }
        printf("  watched %d of %d ticks; me at (%.0f, %.0f) zone %d\n", seen_ticks, total, me()->x, me()->z, g_mis.ws.p[0].zone);
        printf("a suit on the lab floor: decorum %d -> %d\n", start, g_mis.ws.p[0].decorum);
        CHECK(g_mis.ws.p[0].decorum < start || g_mis.m.state == M_FAILED);
        /* the chute is in the hallway: USE in the lab does nothing */
        CHECK(!g_mis.m.has_smock);
    }

    /* ---- he comes back to a drive in his terminal ---- */
    {
        fresh();
        walk_pt(MIS_PT_ELEVATOR_BOTTOM, 4.0f); press();
        walk_pt(MIS_PT_LAUNDRY_CHUTE, 4.0f); press();
        CHECK(surf());
        walk_to(70.0f, -40.0f, 2.0f, 800);
        while (g_mis.m.supervisor_present && g_mis.m.minutes < 70) idle(1);
        walk_pt(MIS_PT_TERMINAL, 4.0f); press();
        CHECK(g_mis.m.drive_in);
        /* swap it? no: walk off and leave it in */
        walk_to(-35.0f, 8.0f, 3.0f, 1500);
        while (g_mis.phase == MIS_PHASE_LIVE && g_mis.m.minutes < 120) idle(1);
        printf("drive left in: %s (%s) at minute %d\n", mission_state_name(g_mis.m.state), g_mis.m.fail_reason, g_mis.m.minutes);
        CHECK(g_mis.m.state == M_FAILED && strstr(g_mis.m.fail_reason, "supervisor") != NULL);
    }

    /* ---- the window closes ---- */
    {
        fresh();
        idle((int)((mis_briefing_ms() + (M_WINDOW_MIN + 2) * mis_ms_per_minute()) / MIS_TICK_MS));
        CHECK(g_mis.m.state == M_FAILED && strstr(g_mis.m.fail_reason, "window") != NULL);
        CHECK(g_mis.fails == 1);
    }

    /* ---- the clean night, twice ---- */
    int a = run_clean_night(1);
    int b = run_clean_night(0);
    printf("clean nights finished at minute %d and %d\n", a, b);
    CHECK(a == b && a > 0 && a < M_WINDOW_MIN);

    /* ---- the wire ---- */
    {
        NetMissionState s;
        mis_director_pack(&s, g_now);
        CHECK(s.hdr.type == PACKET_MISSION_STATE && s.crew_count == 1 && s.npc_count == 1 + mis_tech_count());
        CHECK(s.crew[0].pid == ME && s.crew[0].wslot == 0);
        printf("PACKET_MISSION_STATE is %d bytes\n", (int)sizeof s);
    }

    if (g_fail) { printf("mission_director_test: %d FAILED\n", g_fail); return 1; }
    printf("mission_director_test: OK\n");
    return 0;
}
