/* bow_test.c -- weapon 7, the bow, on the real engine: make test-bow
 *
 * The same calls the server makes each tick (update_weapons, update_projectiles). Checks: holding draws and letting go shoots, once; a touch
 * does not; half drawn it stays half drawn for as long as the right button is down, and only half as far is left from there; a full draw
 * flies further and faster and hurts more; an arrow meets whoever stands anywhere along its way, the nearest first, nobody behind a
 * wall, no friend; a head is a head; it drops; a quiver runs out and is filled; put away, the string is let down; what the others
 * see of the draw is in the byte that goes to them; a client replaying its past inputs shoots nothing twice. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "physics.h"
#include "net_sim.h"
#include "local_game.h"

int g_story_cutscene_done = 0;
int g_story_outro_requested = 0;
int g_shankpit_is_server = 1;

static int g_fail = 0, g_checks = 0;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  %s  ", __FILE__, __LINE__, #c); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static unsigned now = 10000;
#define ME (&local_state.players[1])
#define HIM (&local_state.players[2])
static void body(int i, float x, float z) {
    PlayerState *p = &local_state.players[i]; memset(p, 0, sizeof *p);
    p->id = i; p->active = 1; p->state = STATE_ALIVE; p->health = 1000; p->health_max = 1000; p->on_ground = 1; p->team_id = -1; p->carried_flag_team_id = -1;
    p->x = x; p->y = 0; p->z = z; p->scene_id = SCENE_CUSTOM_LEVEL;
}
static void fresh(float far_) {      /* he stands far_ units in front of me; yaw 0 looks along -z */
    memset(local_state.projectiles, 0, sizeof local_state.projectiles); memset(local_state.players, 0, sizeof local_state.players);
    body(1, 0, 0); body(2, 0, -far_); ME->current_weapon = WPN_BOW; ME->ammo[WPN_BOW] = 12; now += 5000;
}
static void tick(int fire, int hold) {
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    update_weapons(ME, local_state.players, local_state.projectiles, fire, 0, 0, hold, now, 3000); update_projectiles(now); now += 16;
}
static int arrows(void) { int n = 0; for (int i = 0; i < MAX_PROJECTILES; i++) n += local_state.projectiles[i].active; return n; }
static Projectile *arrow(void) { for (int i = 0; i < MAX_PROJECTILES; i++) if (local_state.projectiles[i].active) return &local_state.projectiles[i]; return NULL; }
static void shoot(int ticks) { for (int k = 0; k < ticks; k++) tick(1, 0); tick(0, 0); }
static int lost(int i) { return 1000 - local_state.players[i].health; }
static void fly(void) { for (int k = 0; k < 400 && arrows(); k++) tick(0, 0); }

static float g_car_at; static int g_chest;      /* a wall right across, that far along z; and what a chest at z -15 was hit for */
static int a_car(const float o[3], const float d[3], float *t, float n[3]) {
    if (d[2] >= 0) return 0;
    float at = (g_car_at - o[2]) / d[2]; if (at < 0 || at > *t) return 0;
    *t = at; n[0] = n[1] = 0; n[2] = 1; return 1;
}
static int a_chest(int scene, const float o[3], const float d[3], float len, int damage) {
    (void)scene; if (o[2] < -15 || o[2] + d[2] * len > -15) return 0;
    g_chest += damage; return 1;
}
int main(void) {
    local_init_match(1, MODE_DEATHMATCH);
    CHECK(MAX_WEAPONS > WPN_BOW && WPN_STATS[WPN_BOW].id == WPN_BOW && WPN_BOW == 7, "it is weapon 7");
    CHECK(WPN_STATS[WPN_BOW].dmg == bow_damage(bow_full_ticks()) && WPN_STATS[WPN_BOW].rof == bow_nock_ticks(), "the table says what the rules say (%d)", bow_damage(bow_full_ticks()));

    /* the draw */
    fresh(400); shoot(3); CHECK(arrows() == 0 && ME->ammo[WPN_BOW] == 12, "a touch does not shoot");
    fresh(400); for (int k = 0; k < 200; k++) tick(1, 0);
    CHECK(arrows() == 0 && ME->bow_draw == bow_full_ticks(), "held it stays drawn (%d)", ME->bow_draw);
    CHECK(ME->sword.seen == bow_full_ticks(), "and the others see it (%d)", ME->sword.seen);
    tick(0, 0); CHECK(arrows() == 1 && ME->ammo[WPN_BOW] == 11 && ME->is_shooting == 5 && ME->bow_draw == 0, "let go it shoots");
    for (int k = 0; k < 10; k++) tick(0, 0);
    CHECK(ME->ammo[WPN_BOW] == 11, "once");
    for (int k = 0; k < bow_nock_ticks(); k++) tick(1, 0);
    CHECK(ME->bow_draw > 0 && ME->bow_draw < 15, "the next one waits until it is on the string (%d)", ME->bow_draw);

    /* half drawn, and held there */
    fresh(400); for (int k = 0; k < 600; k++) tick(0, 1);
    CHECK(ME->bow_draw == bow_half_ticks() && arrows() == 0 && ME->is_shooting == 0, "ten seconds half drawn (%d)", ME->bow_draw);
    int n = 0; while (ME->bow_draw < bow_full_ticks() && n < 100) { tick(1, 1); n++; }
    CHECK(n == bow_full_ticks() - bow_half_ticks(), "from there it is the other half (%d ticks)", n);
    tick(0, 1); CHECK(arrows() == 1, "and it shoots with the right button still down");
    fresh(400); for (int k = 0; k < 60; k++) tick(0, 1);
    for (int k = 0; k < 20; k++) tick(0, 0);
    CHECK(ME->bow_draw == 0 && arrows() == 0, "let go of that button and it comes down, nothing shot");

    /* what it does: every distance, so that no step of its flight can jump over a body */
    int full = 0, soft = 0; float v_full, v_soft;
    fresh(400); shoot(bow_full_ticks()); v_full = -arrow()->vz; fresh(400); shoot(bow_least_ticks()); v_soft = -arrow()->vz;
    CHECK(v_full > 2.0f * v_soft && v_full > 8.0f, "a full draw is faster (%.1f, %.1f)", (double)v_full, (double)v_soft);
    for (int d = 3; d <= 90; d++) {
        fresh((float)d); shoot(bow_full_ticks()); fly(); full = lost(2);
        CHECK(full == bow_damage(bow_full_ticks()) || full == bow_damage(bow_full_ticks()) * bow_head_pct() / 100, "%d units off: %d", d, full);
        CHECK(ME->hit_feedback >= 0 && HIM->state == STATE_ALIVE, "he is hurt once");
    }
    fresh(12); shoot(bow_least_ticks()); fly(); soft = lost(2); CHECK(soft > 0 && soft * 2 < full, "a soft one hurts less (%d, %d)", soft, full);

    fresh(30); body(3, 0, -15); shoot(bow_full_ticks()); fly(); CHECK(lost(3) > 0 && lost(2) == 0, "the nearest of two");
    fresh(30); HIM->x = 9; shoot(bow_full_ticks()); fly(); CHECK(lost(2) == 0, "nine units to the side is a miss");
    fresh(8); HIM->y = 0; ME->pitch = atan2f(HEAD_OFFSET - EYE_HEIGHT, 8.0f) * 57.29578f; shoot(bow_full_ticks()); fly();
    CHECK(lost(2) == bow_damage(bow_full_ticks()) * bow_head_pct() / 100, "the head (%d)", lost(2));

    /* it drops: aimed level from a height at something far off */
    fresh(900); ME->y = 200; shoot(bow_full_ticks()); float y0 = arrow()->y, x = 0; for (int k = 0; k < 40 && arrow(); k++) { x = arrow()->y; tick(0, 0); }
    CHECK(y0 - x > 10.0f && y0 - x < 30.0f, "it falls %.0f units in 40 ticks", (double)(y0 - x));

    /* a quiver, putting it away, and a replay */
    fresh(400); ME->ammo[WPN_BOW] = 1; shoot(20); CHECK(ME->ammo[WPN_BOW] == 0, "the last one");
    for (int k = 0; k < 5; k++) tick(0, 0);
    CHECK(ME->reload_timer > 0, "then for more");
    for (int k = 0; k < 90; k++) tick(1, 0);
    CHECK(ME->ammo[WPN_BOW] == 12 && ME->bow_draw > 0, "twelve again (%d), and drawing", ME->ammo[WPN_BOW]);
    ME->current_weapon = WPN_AR; tick(0, 0); CHECK(ME->bow_draw == 0 && ME->sword.seen == 0, "put away it is let down");
    int before = arrows(); ME->current_weapon = WPN_BOW; tick(0, 0); CHECK(arrows() == before, "and does not go off when you take it out again");
    fresh(400); g_phys_replaying = 1; shoot(30); g_phys_replaying = 0; CHECK(arrows() == 0 && ME->ammo[WPN_BOW] == 12, "a replay shoots nothing");
    fresh(400); for (int k = 0; k < 30; k++) tick(1, 0);
    ME->state = STATE_DEAD; tick(1, 0); CHECK(ME->is_shooting == 0 || arrows() <= 1, "dead hands");

    /* what the host has in the way: a parked car (solid), a chest (neither wall nor body), and how hard a wall's own things are hit */
    phys_set_solid_hooks(a_car, NULL); fresh(30); g_car_at = -20; shoot(bow_full_ticks());
    for (int k = 0; k < 40 && arrows(); k++) { tick(0, 0); if (arrow() && arrow()->z < g_car_at) arrow()->active = 0; }      /* (the host ends it there, after the tick) */
    CHECK(lost(2) == 0, "nobody is hit through a car (%d)", lost(2));
    fresh(30); g_car_at = -40; shoot(bow_full_ticks()); fly(); CHECK(lost(2) > 0, "in front of one he is"); phys_set_solid_hooks(NULL, NULL);
    phys_set_arrow_hook(a_chest); fresh(30); g_chest = 0; shoot(bow_least_ticks() + 5); int hard = arrow()->damage; fly();
    CHECK(g_chest == hard && lost(2) == 0, "a chest on its way takes it, as hard as it was drawn (%d, %d)", g_chest, hard); CHECK(ME->hit_feedback == 10, "and you know"); phys_set_arrow_hook(NULL);
    CHECK(phys_shot_damage(WPN_BOW) == WPN_STATS[WPN_BOW].dmg && phys_shot_damage(WPN_AR) == WPN_STATS[WPN_AR].dmg, "between arrows the table counts");
    /* drawn, and then something happens to you: it does not go off by itself, then or when it is over */
    for (int what = 0; what < 3; what++) {
        fresh(400); for (int k = 0; k < 50; k++) tick(1, 0);
        ME->in_shoot = 1; if (what == 0) ME->state = STATE_DEAD; else if (what == 1) { ME->in_vehicle = 1; ME->vehicle_type = VEH_BUGGY; } else ME->stunned_until_ms = now + 500;
        update_entity(ME, 0.016f, NULL, now); ME->state = STATE_ALIVE; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE; ME->stunned_until_ms = 0; ME->in_shoot = 0;
        tick(0, 0); CHECK(ME->ammo[WPN_BOW] == 12 && !arrows() && ME->bow_draw == 0, "let down, not let go (%d): %d arrows left", what, ME->ammo[WPN_BOW]);
    }

    printf("bow: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail != 0;
}
