/* sword_world_test.c -- `make test-sword-world`: the katana in the game it is played in. A flat world, but everything else is the
 * real thing: local_update (physics, the citizens' actors, the weapons), witness_ai's Men and zombies, a BIG_O run, the combo. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "sword_world.h"
#include "sword_combo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
static BigoRun R;
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
#define ME (&local_state.players[0])
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { katana_apply_damage(&s->players[0], &s->players[slot], amount, 0, now_ms, 3000u); }
static void floored(int slot, float dx, float dz, float push, unsigned until_ms) { bigo_throw_floor(&R, slot, dx, dz, push, until_ms); }
static unsigned t = 1000;
static int g_only = -1, g_only2 = -1;      /* nobody else stays */

static void start(int blades) {
    static float x[2] = { 0, 0 }, y[2] = { -5, -5 }, z[2] = { 0, 900 }, w[2] = { 800, 4 }, h[2] = { 10, 4 }, d[2] = { 800, 4 }, c[2] = { 1, 1 };
    static int m[2];
    t += 100000u; srand(7);
    local_init_match(1, MODE_ZOMBIES);
    phys_set_custom_level(x, y, z, w, h, d, c, c, c, m, 2, 1, 40);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    g_level_no_auto_traffic = 1;
    for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    ME->scene_id = local_state.scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE;
    local_state.story_phase = STORY_PHASE_PLAYING;
    phys_respawn(ME, t);
    ME->x = ME->z = 0; ME->y = 0; ME->vx = ME->vy = ME->vz = 0;
    witness_ai_reset(5, t);
    bigo_run_start(&R, 5u, t, 0, damage_hook);
    bigo_run_choose(&R, 0, t);
    memset(R.have, 0, sizeof R.have); R.blades = blades;
    R.start_ms = t - 95000u;                /* The Men are on the hunt */
    g_only = g_only2 = -1;
    groove_host_install(local_state.players, sword_combo_phase); groove_host_set_enabled(1); sword_combo_install();
    sword_world_install(&local_state); g_sword_world.down = sword_combo_down; g_sword_world.hurt = &R.blade_hurt; g_sword_world.floor_ = floored;
    g_sword.ev_n = 0;
}
/* one tick; guard: the side to hold, -1 none */
static void tick(float yaw, int shoot, int guard) {
    for (int i = 1; i < MAX_CLIENTS; i++) if (i != g_only && i != g_only2 && local_state.players[i].active) witness_ai_despawn_body(&local_state, i);
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) R.rivals[k].next_ms = 0xFFFFFFFFu;
    R.start_ms = t - 95000u; for (int k = 0; k < BIGO_WEAPONS; k++) R.next_fire_ms[k] = t + 60000u;   /* the backpack stays quiet */
    if (guard >= 0) ME->sword.want = (unsigned char)(guard + 1);
    t += 16;
    local_update(0, 0, yaw, 0, shoot, WPN_KATANA, 0, 0, 0, 0, guard >= 0, 0, NULL, t);
    bigo_run_tick(&R, &local_state, NULL, t);
    for (int k = 0; k < 9 && R.phase == BIGO_PHASE_OFFER; k++) { bigo_run_choose(&R, 0, t); memset(R.have, 0, sizeof R.have); }
}
static float facing(int id) { return atan2f(-(local_state.players[id].x - ME->x), -(local_state.players[id].z - ME->z)) * 57.29578f; }
static int man(float x, float z) { return witness_ai_spawn_the_men(&local_state, ZONE_PUBLIC, 85, 15, x, 0, z, t); }
static int events(int kind, unsigned from) { int n = 0; for (; from != g_sword.ev_n; from++) n += g_sword.ev[from % SWORD_EVENTS].kind == kind; return n; }

int main(void) {
    rally_rules_install();

    printf("== a swordsman of The Men ==\n");
    start(100); tick(0, 0, -1);
    int m = g_only = man(0, -40);
    PlayerState *mp = &local_state.players[m];
    CHECK(m > 0 && mp->current_weapon == WPN_KATANA && mp->sword.npc, "he carries it (slot %d, weapon %d)", m, mp->current_weapon);
    int winds = 0, cuts = 0, hurts = 0, was = 0, sides = 0, close = 0, warned = 0, hp_was = 200; float nearest = 99;
    for (int k = 0; k < 60 * 30; k++) {
        ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE; R.hero_hp_last = 100;
        tick(facing(m), 0, -1);
        float d = hypotf(mp->x - ME->x, mp->z - ME->z), left; if (d < nearest) nearest = d; close += d < 7.0f;
        int ph = mp->sword.phase;
        if (ph != was && ph == SWORD_WIND) { winds++; sides |= 1 << mp->sword.side; }
        if (ph != was && ph == SWORD_CUT) cuts++;
        if (ph == SWORD_WIND && sword_incoming(local_state.players, ME, &left, NULL) == sword_guard_side(mp->sword.side)) warned++;
        was = ph; hp_was = ME->health + ME->shield; hurts += hp_was < 200;
    }
    printf("   30 s: %d wind-ups, %d cuts, %d of them got me; nearest %.1f\n", winds, cuts, hurts, nearest);
    CHECK(mp->current_weapon == WPN_KATANA, "and keeps it");
    CHECK(winds >= 5 && cuts >= 5, "he winds up and cuts (%d, %d)", winds, cuts);
    CHECK(hurts >= cuts / 2, "and somebody who only stands there is cut (%d of %d)", hurts, cuts);
    CHECK((sides & 7) == 7, "from the left, the right and above (%x)", sides);
    CHECK(warned > 0, "and the HUD can say which side to guard while he winds up");
    CHECK(nearest > 2.5f && close > 600, "he fights at a blade's length (%.1f, %d ticks)", nearest, close);

    printf("== guard the side he cuts from ==\n");
    for (int right = 0; right < 2; right++) {
        start(100); tick(0, 0, -1); m = g_only = man(0, -12); mp = &local_state.players[m];
        int took = 0, kept = 0; unsigned e = g_sword.ev_n;
        for (int k = 0; k < 60 * 20; k++) {
            ME->health = 100; ME->shield = 100; R.hero_hp_last = 100; ME->sword.tired = 0;
            float left; int come = sword_incoming(local_state.players, ME, &left, NULL);
            int side = come < 0 ? -1 : right ? come : come < 2 ? 1 - come : (come + 1) % 4;
            tick(facing(m), 0, side);
            took += 200 - ME->health - ME->shield;
            for (; e != g_sword.ev_n; e++) { int kd = g_sword.ev[e % SWORD_EVENTS].kind; kept += g_sword.ev[e % SWORD_EVENTS].on == 0 && (kd == SWORD_EV_GUARDED || kd == SWORD_EV_PARRY); }
        }
        printf("   20 s of the %s side: %d damage, %d kept off\n", right ? "right" : "wrong", took, kept);
        if (right) CHECK(took == 0 && kept >= 3, "the right side keeps all of it off (%d damage, %d kept off)", took, kept);
        else CHECK(took > 60, "the wrong side keeps nothing off (%d)", took);
    }

    printf("== he can be killed with it, and it pays ==\n");
    start(100); tick(0, 0, -1); m = g_only = man(0, -5); mp = &local_state.players[m];
    int secs = 0, killed0 = R.men_killed;
    for (; secs < 60 * 40 && mp->state != STATE_DEAD; secs++) { ME->health = 100; ME->shield = 100; R.hero_hp_last = 100; tick(facing(m), secs % 45 < 25, -1); }
    for (int k = 0; k < 5; k++) tick(0, 0, -1);
    CHECK(R.men_killed == killed0 + 1, "cut down, and the run counts it (%d ticks, %d killed)", secs, R.men_killed);

    printf("== a Man with a gun ==\n");
    start(-1); tick(0, 0, -1); m = g_only = man(0, -40); mp = &local_state.players[m];
    for (int k = 0; k < 60 * 10; k++) { ME->health = 100; ME->shield = 100; R.hero_hp_last = 100; tick(facing(m), 0, -1); }
    CHECK(mp->current_weapon != WPN_KATANA && mp->sword.phase == SWORD_REST && R.men_shots > 0, "shoots, as he did (%d shots)", R.men_shots);

    printf("== a zombie ==\n");
    int most = 0, combo = 0, felled = 0;
    start(-1); tick(0, 0, -1);
    for (int n = 0; n < 8; n++) {
        int zed = g_only = witness_ai_spawn_zombie(&local_state, 0, 0, -4.5f, t), k;
        PlayerState *zp = &local_state.players[zed];
        CHECK(zed > 0, "one comes");
        for (k = 0; k < 60 * 12 && zp->active && zp->state != STATE_DEAD; k++) { ME->health = 100; ME->shield = 100; R.hero_hp_last = 100; tick(facing(zed), k % 40 < 22, -1); if (g_groove.f[0].combo > combo) combo = g_groove.f[0].combo; }
        felled += zp->state == STATE_DEAD || !zp->active; if (k > most) most = k;
        for (int q = 0; q < 24; q++) tick(0, 0, -1);      /* let the blade come to rest: nobody is born on it */
    }
    printf("   eight of them, %.1f s for the slowest; combo %d, %d kills, rank %d\n", (double)most * 0.016, combo, R.kills, g_groove.f[0].rank);
    CHECK(felled == 8 && R.kills >= 8, "all cut down, all counted (%d, %d)", felled, R.kills);
    CHECK(combo >= 3, "and one cut after another is a combo, in the groove system (%d)", combo);

    printf("== bites on a guard ==\n");
    for (int up = 0; up < 2; up++) {
        start(-1); tick(0, 0, -1); int zed = g_only = witness_ai_spawn_zombie(&local_state, 0, 0, -6.0f, t), took = 0; unsigned e = g_sword.ev_n; int kept = 0;
        for (int k = 0; k < 60 * 12; k++) {
            ME->health = 100; ME->shield = 100; R.hero_hp_last = 100; ME->sword.tired = 0;
            tick(facing(zed), 0, up ? SWORD_MIDDLE : -1);
            took += 200 - ME->health - ME->shield;
            for (; e != g_sword.ev_n; e++) kept += g_sword.ev[e % SWORD_EVENTS].kind == SWORD_EV_KEPT;
        }
        if (up) CHECK(took == 0 && kept >= 3, "held up, it keeps them off (%d damage, %d bites kept)", took, kept);
        else CHECK(took > 30, "with it down they bite (%d)", took);
    }

    printf("== the swing timer ==\n");
    for (int on = 0; on < 2; on++) {
        start(-1); tick(0, 0, -1); for (int k = 0; k < 60; k++) tick(0, 0, -1);
        int at = 0, period = sword_timer(ME, t, &at), guard_ = 0;
        CHECK(period >= 500, "there is one (%d ms)", period);
        while (guard_++ < 400) { sword_timer(ME, t, &at); int to = period - at; if (on ? to <= 24 : (to > period / 2 - 12 && to <= period / 2 + 12)) break; tick(0, 0, -1); }
        unsigned e = g_sword.ev_n;
        for (int k = 0; k < 3; k++) tick(0, 1, -1);
        int grade = ME->sword.grade;
        for (int k = 0; k < 90; k++) tick(0, 0, -1);
        int swings = events(SWORD_EV_SWING, e);
        if (on) CHECK(grade == 2 && swings == 2, "clicked on the line: perfect, and a slash more (grade %d, %d slashes)", grade, swings);
        else CHECK(grade == 0 && swings == 1, "clicked between: one cut (grade %d, %d slashes)", grade, swings);
    }
    {   start(-1); g_sword_online = 1; tick(0, 0, -1); int at, period = sword_timer(ME, t, &at); unsigned e = g_sword.ev_n;
        for (int k = 0; k < 3; k++) tick(0, 1, -1);
        for (int k = 0; k < 90; k++) tick(0, 0, -1);
        CHECK(period <= 0 && ME->sword.grade == 0 && events(SWORD_EV_SWING, e) == 1, "on a server there is none: a cut is a cut"); g_sword_online = 0; }
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
