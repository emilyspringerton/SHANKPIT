/* bigo_duck_test.c -- `make test-bigo-duck`: THE DUCK (bigo_duck.c), headless. A flat world, but the real everything else: local_update
 * (movement, the guns, the sword), witness_ai's zombies, your horde, a BIG_O run.
 *   - he comes the first time your horde is full, once a run, with a word before; not while BIG RIG is up;
 *   - he only ever walks, and slower than anybody; he puts eggs down round you;
 *   - an egg hatches when it is trodden on, by you or by anybody who is afraid; one that is shot in time does not;
 *   - the quack runs you, your horde and the city's; away from him; further off, with a sword up, or with Unbreakable Will, not you;
 *   - you can lean against it: enough to miss an egg;
 *   - the yank brings whoever stands on its line and misses whoever steps off it;
 *   - under 65 and 30 there is smoke, and he is somewhere else; under 30 the eggs go up and come down round you;
 *   - a baby dragon is a body: it bites, breathes, is shot, is counted;
 *   - an Ultimate that kills anything does not kill him; when he has had enough his eggs and his dragons go, and there is a katana on a
 *     chair; each of the three does what it says. */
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

int duck_hp(int); int duck_warn_ms(void); int duck_walk_dm(void); int duck_quack_m(void); int duck_hit_cap(void); int duck_egg_hp(void); int duck_fear_ms(int); int duck_lift_least(void); int duck_lift_ring_m(void);
int duck_yank_to_m(void); int whelp_hp(int); int duck_blade(int); int duck_egg_most(void); int duck_fear_bend(int, int);
int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
static BigoRun R;
static BigoDuck *D = &R.duck;
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
#define ME (&local_state.players[0])
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { katana_apply_damage(&s->players[0], &s->players[slot], amount, 0, now_ms, 3000u); }
static unsigned t = 1000;
static unsigned char g_keep[MAX_CLIENTS];
static int g_mortal, g_took, g_quiet;      /* you can be hurt to death; what you took; he does only what the test asks for */
static float g_fwd, g_str;
static int g_weapon = WPN_AR, g_guard, g_shoot;
static float dist(float ax, float az, float bx, float bz) { return hypotf(ax - bx, az - bz); }

static void start(void) {
    static float x[2] = { 0, 0 }, y[2] = { -5, -5 }, z[2] = { 0, 900 }, w[2] = { 1600, 4 }, h[2] = { 10, 4 }, d[2] = { 1600, 4 }, c[2] = { 1, 1 };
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
    memset(R.have, 0, sizeof R.have); memset(g_keep, 0, sizeof g_keep);
    groove_host_set_enabled(0); sword_world_install(&local_state);
    g_sword.ev_n = 0; g_mortal = g_took = g_quiet = 0; g_fwd = g_str = 0; g_weapon = WPN_AR; g_guard = g_shoot = 0;
}
static void tick(float yaw) {
    for (int i = 1; i < MAX_CLIENTS; i++) if (local_state.players[i].active && !g_keep[i] && i != D->slot && !D->whelp[i]) witness_ai_despawn_body(&local_state, i);
    for (int k = 0; k < BIGO_RIVALS_MAX; k++) R.rivals[k].next_ms = 0xFFFFFFFFu;
    for (int k = 0; k < BIGO_WEAPONS; k++) R.next_fire_ms[k] = t + 60000u;      /* the backpack stays quiet */
    R.next_bug_ms = 0xFFFFFFFFu; R.xp = 0;
    if (g_quiet) { D->lay_ms = D->yank_ms = D->peck_ms = D->lift_ms = t + 60000u; if (g_quiet > 1) D->quack_ms = t + 60000u; }
    t += 16;
    float fwd = g_fwd, str = g_str; int afraid = bigo_duck_fear_pad(D, t, yaw, &fwd, &str);
    if (g_guard) ME->sword.want = SWORD_MIDDLE + 1;
    int hp = ME->health + ME->shield;
    local_update(fwd, str, yaw, 0, afraid ? 0 : g_shoot, g_weapon, 0, 0, 0, 0, afraid ? 0 : g_guard, 0, NULL, t);
    bigo_run_tick(&R, &local_state, NULL, t);
    for (int k = 0; k < 9 && R.phase == BIGO_PHASE_OFFER; k++) { bigo_run_choose(&R, 0, t); memset(R.have, 0, sizeof R.have); }
    if (ME->health + ME->shield < hp) g_took += hp - ME->health - ME->shield;
    if (!g_mortal) { ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE; R.hero_hp_last = 100; }
}
static float facing(float x, float z) { return atan2f(-(x - ME->x), -(z - ME->z)) * 57.29578f; }
static void run_ms(int ms, float yaw) { for (int k = 0; k < ms / 16; k++) tick(yaw); }
static void horde(int n) { for (int k = 0; k < n; k++) bigo_run_raise(&R, BIGO_ALLY_BROOD, 0, 6.0f * sinf((float)k), 0, 6.0f * cosf((float)k), t); }
static void here(float x, float z) {      /* he is in the fight, there */
    D->due = 1;
    for (int k = 0; k < 900 && D->state != BIGO_DUCK_FIGHT; k++) tick(0);
    D->x = x; D->z = z; D->lost_ms = t;
}
static int egg_at(float x, float z) {
    for (int k = 0; k < BIGO_EGGS_MAX; k++) if (!D->eggs[k].state) { D->eggs[k] = (BigoEgg){ .state = BIGO_EGG_SITS, .hp = duck_egg_hp(), .x = x, .z = z, .at_ms = t, .end_ms = t + 90000u }; return k; }
    return -1;
}

int main(void) {
    rally_rules_install();

    printf("== the first time your horde is full ==\n");
    start(); horde(bigo_run_horde_max() - 1); run_ms(1000, 0);
    CHECK(D->state == BIGO_DUCK_NONE, "one short, and nobody comes");
    horde(1); tick(0);
    CHECK(bigo_run_horde(&R) == bigo_run_horde_max() && D->state == BIGO_DUCK_COMING && strstr(R.toast, "VERY GLAD"), "full: somebody is about to arrive (%d of yours, state %d)", bigo_run_horde(&R), D->state);
    run_ms(duck_warn_ms() - 300, 0); CHECK(D->state == BIGO_DUCK_COMING, "you have the time you were given");
    run_ms(900, 0);
    CHECK(D->state == BIGO_DUCK_FIGHT && D->slot > 0 && witness_ai_role_for_player(D->slot) == WITNESS_AI_ROLE_DUCK && bigo_run_target_kind(&local_state, D->slot) == 7, "then he is there (slot %d)", D->slot);
    CHECK(D->z < -40.0f, "where you are looking, down the street (%.0f, %.0f)", D->x, D->z);
    CHECK(D->max_hp >= duck_hp(0) && D->max_hp <= duck_hp(30), "with the health PARENA says (%d)", D->max_hp);

    printf("== unhurried ==\n");
    float top = 0, px = D->x, pz = D->z, nearest = 999; int most = 0;
    for (int k = 0; k < 60 * 25; k++) {
        tick(facing(D->x, D->z));
        float v = dist(D->x, D->z, px, pz) / 0.016f; px = D->x; pz = D->z;
        if (D->act != BIGO_DUCK_SMOKE && v < 200 && v > top) top = v;
        float m = dist(D->x, D->z, ME->x, ME->z); if (m < nearest) nearest = m;
        if (bigo_duck_eggs(D) > most) most = bigo_duck_eggs(D);
    }
    printf("   25 s: %.1f m/s at the most, came to %.1f m, %d eggs laid, %d quacks, %d yanks, %d pecks; %d hatched; he has %d of %d\n", top, nearest, D->laid, D->quacks, D->yanks, D->pecks, D->hatched, D->hp, D->max_hp);
    CHECK(top <= (float)duck_walk_dm() * 0.1f * 1.15f, "he only walks (%.1f)", top);
    CHECK(D->laid >= 4 && most >= 2, "and puts eggs down (%d)", D->laid);
    CHECK(D->quacks >= 1 && D->hp < D->max_hp, "quacks; and your horde has been at him");
    CHECK(D->came == 1, "once");

    printf("== an egg ==\n");
    start(); here(0, -40); g_quiet = 2;
    int e = egg_at(6, 0); run_ms(500, 0);
    CHECK(D->eggs[e].state == BIGO_EGG_SITS && !D->hatched, "sits there");
    ME->x = 5; tick(0); CHECK(D->eggs[e].state == BIGO_EGG_CRACKS, "you tread on it: it cracks");
    ME->x = -20; run_ms(1200, 0);
    CHECK(D->hatched == 1 && !D->eggs[e].state && bigo_duck_whelps(D) == 1, "and there is a dragon (%d)", D->hatched);
    int w = 0; for (int i = 1; i < MAX_CLIENTS; i++) if (D->whelp[i]) w = i;
    PlayerState *wp = &local_state.players[w];
    CHECK(bigo_run_target_kind(&local_state, w) == 1 && wp->health <= whelp_hp(0) * 2 && wp->body_scale < 0.8f, "a small one, that anything can hit (%d hp)", wp->health);
    float gap = 0; g_took = 0; run_ms(4000, 0); for (int k = 0; k < 600; k++) { tick(0); gap += dist(wp->x, wp->z, ME->x, ME->z) / 600.0f; }
    CHECK(gap > 6.0f && gap < 15.0f, "it keeps off a little, where its fire reaches and its face is not in yours (%.1f)", gap);
    run_ms(2000, 0); CHECK(g_took > 15, "it comes for you, and breathes (%d)", g_took);
    /* fire, from further off than its breath */
    int spat = D->spat, burnt = D->burnt; g_took = 0;
    for (int k = 0; k < 900; k++) { wp->x = ME->x + 30.0f; wp->z = ME->z; tick(0); }
    CHECK(D->spat >= spat + 3 && D->burnt >= burnt + 3 && g_took > 25, "thirty metres off it spits, and hits whoever stands there (%d, %d hit, %d)", D->spat - spat, D->burnt - burnt, g_took);
    spat = D->spat; burnt = D->burnt; g_fwd = 1;      /* running, and turning back as each one leaves */
    for (int k = 0, had = D->spat; k < 1200; k++) { wp->x = ME->x + 30.0f; wp->z = ME->z; if (D->spat > had) { had = D->spat; g_fwd = -g_fwd; } tick(0); }
    CHECK(D->spat >= spat + 4 && D->burnt - burnt <= (D->spat - spat) / 4, "change your mind and they miss (%d spat, %d hit)", D->spat - spat, D->burnt - burnt); g_fwd = 0;
    g_weapon = WPN_KATANA; run_ms(800, -90); g_guard = 1; run_ms(400, -90); g_took = 0; burnt = D->burnt; spat = D->spat;
    for (int k = 0; k < 300; k++) { wp->x = ME->x + 30.0f; wp->z = ME->z; tick(-90); }
    CHECK(D->spat > spat && D->burnt == burnt && !g_took, "a guard turns it (%d spat, %d took)", D->spat - spat, g_took);
    g_guard = 0; g_weapon = WPN_AR; run_ms(500, 0);
    int kills = R.kills; bigo_run_hit(&R, &local_state, w, 9999, t); tick(0); CHECK(R.kills == kills + 1 && D->whelp[w] == 2, "dead, it counts, and lies there a dragon");
    e = egg_at(30, 0); int was = D->broken; float at = 0;
    CHECK(bigo_duck_egg_ray(D, t, 0, 3.9f, 0, 1, 0, 0, 100, &at) == 0 && bigo_duck_egg_ray(D, t, 0, 1.6f, 0, 1, 0, 0, 100, &at) == e + 1 && at > 27 && at < 30, "a shot meets it where it is (%.1f)", at);
    CHECK(bigo_duck_egg_ray(D, t, 0, 1.6f, 0, 1, 0, 0, 20, &at) == 0, "and not past its reach");
    bigo_duck_hit_egg(&R, e + 1, duck_egg_hp() / 2, -1, t); CHECK(D->eggs[e].state, "half of that does not break it");
    bigo_duck_hit_egg(&R, e + 1, duck_egg_hp(), -1, t); run_ms(1500, 0);
    CHECK(!D->eggs[e].state && D->broken == was + 1 && D->hatched == 1, "broken: nothing comes out");
    e = egg_at(5, 4); ME->x = 5; ME->z = 3; tick(0); was = D->hatched; CHECK(D->eggs[e].state == BIGO_EGG_CRACKS, "one more under your foot");
    ME->z = -20; bigo_duck_splash(&R, 5, 1, 4, 6.0f, 100, t); run_ms(1500, 0); CHECK(D->hatched == was, "broken while it cracks: in time");
    for (int k = 0; k < 40; k++) { D->x = (float)k; D->act = BIGO_DUCK_LAY; D->act_end_ms = t; tick(0); }
    CHECK(bigo_duck_eggs(D) <= duck_egg_most(), "there are only so many (%d)", bigo_duck_eggs(D));

    printf("== the quack ==\n");
    start(); horde(6); g_keep[0] = 1;
    int z1 = witness_ai_spawn_zombie(&local_state, 20, 0, -20, t), z2 = witness_ai_spawn_zombie(&local_state, 100, 0, 60, t); g_keep[z1] = g_keep[z2] = 1;
    here(0, -30); g_quiet = 1; D->quack_ms = t;
    for (int k = 0; k < 400 && !D->quacks; k++) { tick(facing(D->x, D->z)); local_state.players[z1].x = 20; local_state.players[z1].z = -20; ME->x = ME->z = 0; }
    CHECK(D->quacks == 1 && D->fear_until_ms, "he quacks");
    float mx = 0, mz = 0; PlayerState *zp = &local_state.players[z1]; float zd = dist(zp->x, zp->z, D->x, D->z), cd = 0, cd1 = 0; int n = 0;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) if (R.clones[k].active) { cd += dist(R.clones[k].x, R.clones[k].z, D->x, D->z); n++; }
    g_shoot = 1; g_fwd = 1; int ammo = ME->ammo[WPN_AR];
    run_ms(duck_fear_ms(0) - 100, facing(D->x, D->z));   /* you hold forward, at him, and the trigger */
    mx = ME->x; mz = ME->z;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) if (R.clones[k].active) cd1 += dist(R.clones[k].x, R.clones[k].z, D->x, D->z);
    printf("   you ran %.0f m, a zombie %.0f, yours %.0f each\n", dist(mx, mz, 0, 0), dist(zp->x, zp->z, D->x, D->z) - zd, (cd1 - cd) / (float)n);
    CHECK(mz > 12.0f && fabsf(mx) < 12.0f, "you run from him, whatever you hold (%.0f, %.0f)", mx, mz);
    CHECK(ME->ammo[WPN_AR] == ammo, "and do not shoot");
    CHECK(dist(zp->x, zp->z, D->x, D->z) > zd + 25.0f, "so does the city's");
    CHECK((cd1 - cd) / (float)n > 25.0f, "so do yours");
    g_fwd = 0; g_shoot = 0; run_ms(700, 0); CHECK(!bigo_duck_fear_pad(D, t, 0, &mx, &mz), "then you are yourself again");
    run_ms(2600, 0); int busy = 0; for (int k = 0; k < BIGO_CLONES_MAX; k++) busy += R.clones[k].active && D->c_fear_ms[k]; CHECK(!busy && !D->b_fear_ms[z1], "and so are they");

    printf("== run into the eggs, or round them ==\n");
    for (int lean = 0; lean < 2; lean++) {
        start(); here(0, -30); g_quiet = 1; D->quack_ms = t; int put = 0;
        for (int k = 0; k < 400 && !D->quacks; k++) { if (D->act == BIGO_DUCK_QUACK && !put) { put = 1; egg_at(2.0f, 20.0f); } ME->x = ME->z = 0; D->x = 0; D->z = -30; tick(0); }
        g_str = lean ? -1.0f : 0.0f;      /* looking at him; the egg is behind you and a little to that side */
        run_ms(duck_fear_ms(0), 0);
        if (lean) CHECK(!D->hatched && ME->x < -4.0f, "lean, and you miss it (%d, %.1f m aside)", D->hatched, ME->x);
        else { run_ms(900, 0); CHECK(D->hatched == 1, "do nothing, and there is a dragon (%d)", D->hatched); }
    }
    CHECK(duck_fear_bend(30, 20) == 30 && duck_fear_bend(-50, 20) == -38 && duck_fear_bend(80, 20) == 0 && duck_fear_bend(10, 90) == 0, "he bends you towards one, so far and no further");
    start(); horde(3); here(0, -30); g_quiet = 1; D->quack_ms = t;
    for (int k = 0; k < 400 && !D->quacks; k++) { if (D->act == BIGO_DUCK_QUACK && (int)(D->act_end_ms - t) < 40) for (int q = 0; q < BIGO_CLONES_MAX; q++) if (R.clones[q].active && !D->laid) { egg_at(R.clones[q].x, R.clones[q].z + 14.0f); D->laid++; } tick(0); }
    ME->x = -60; run_ms(3000, 0); CHECK(D->hatched >= 1, "yours hatch them too, when they are afraid (%d)", D->hatched);

    printf("== out of it ==\n");
    start(); here(0, -30); g_quiet = 1; D->quack_ms = t;
    for (int k = 0; k < 400 && !D->quacks; k++) { ME->x = 0; ME->z = D->act == BIGO_DUCK_QUACK ? D->z + (float)duck_quack_m() + 4.0f : 0; tick(0); }
    CHECK(!D->fear_until_ms, "outside the ring: nothing");
    for (int up = 0; up < 3; up++) {      /* up in time, up all along, turned away */
        start(); here(0, -30); g_quiet = 1; D->quack_ms = t; g_weapon = WPN_KATANA; run_ms(200, 0);
        for (int k = 0; k < 400 && !D->quacks; k++) { ME->x = ME->z = 0; g_guard = up == 1 || (D->act == BIGO_DUCK_QUACK && (int)(D->act_end_ms - t) < 300); tick(up == 2 ? 180.0f : 0.0f); }
        CHECK((D->resisted == 1 && !D->fear_until_ms) == (up == 0), up == 0 ? "a sword up just in time: it goes past you (%d)" : up == 1 ? "held up all along: it does not (%d)" : "nor with your back to him (%d)", D->resisted);
    }
    start(); here(0, -30); g_quiet = 1; D->quack_ms = t; for (int k = 0; k < 400 && !D->quacks; k++) { R.will_until_ms = t + 1000u; tick(0); }
    CHECK(!D->fear_until_ms && D->resisted == 1, "nor with Unbreakable Will");

    printf("== the yank ==\n");
    for (int step = 0; step < 2; step++) {
        start(); here(0, -50); g_quiet = 2; D->act = BIGO_DUCK_WALK; ME->x = ME->z = 0;
        for (int k = 0; k < 40 && D->act != BIGO_DUCK_YANK; k++) { g_quiet = 0; D->quack_ms = D->lay_ms = D->peck_ms = t + 60000u; D->yank_ms = t; tick(0); }
        CHECK(D->act == BIGO_DUCK_YANK, "he makes a line of it");
        for (int k = 0; k < 200 && !D->yanks; k++) { int late = (int)(t - D->act_ms) > 700; g_str = step && late ? 1.0f : 0.0f; tick(facing(D->x, D->z)); }
        g_str = 0; run_ms(900, 0);
        float m = dist(ME->x, ME->z, D->x, D->z);
        if (step) CHECK(!D->pulled && m > 30, "step off it, and it misses (%.0f m off)", m);
        else CHECK(D->pulled == 1 && m < (float)duck_yank_to_m() + 14.0f, "stand there, and you are over here (%.0f m off)", m);
    }

    printf("== 65, and 30 ==\n");
    start(); here(0, -30); g_quiet = 2;
    float x0 = D->x, z0 = D->z;
    local_state.players[D->slot].health = D->last_hp = D->max_hp * 64 / 100; tick(0);
    CHECK(D->phase == 1 && D->act == BIGO_DUCK_SMOKE && D->smoke_ms && bigo_duck_eggs(D) >= 2, "smoke, and eggs where he was");
    run_ms(1600, 0); CHECK(D->act != BIGO_DUCK_SMOKE && dist(D->x, D->z, x0, z0) > 20.0f, "and he is over there (%.0f m)", dist(D->x, D->z, x0, z0));
    memset(D->eggs, 0, sizeof D->eggs);
    local_state.players[D->slot].health = D->last_hp = D->max_hp * 29 / 100; tick(0); g_quiet = 0; CHECK(D->phase == 2, "again");
    for (int k = 0; k < 400 && !D->lifts; k++) { D->yank_ms = D->lay_ms = D->peck_ms = t + 60000u; tick(0); }
    float cx = ME->x, cz = ME->z; int flying = 0, round = 0;
    for (int k = 0; k < BIGO_EGGS_MAX; k++) flying += D->eggs[k].state == BIGO_EGG_FLIES;
    CHECK(D->lifts == 1 && flying >= duck_lift_least(), "every egg goes up (%d)", flying);
    run_ms(2100, 0);
    for (int k = 0; k < BIGO_EGGS_MAX; k++) if (D->eggs[k].state == BIGO_EGG_SITS) { float m = dist(D->eggs[k].x, D->eggs[k].z, cx, cz); round += m > 7 && m < (float)duck_lift_ring_m() + 6; }
    CHECK(round >= duck_lift_least() - 1, "and comes down round you (%d)", round);
    int q0 = D->quacks; run_ms(5200, 0); CHECK(D->quacks == q0 + 1, "and then he quacks (%d)", D->quacks - q0);

    printf("== he has had enough ==\n");
    bigo_run_hit(&R, &local_state, D->slot, 99999, t); tick(0);
    CHECK(D->state == BIGO_DUCK_FIGHT && D->max_hp * 29 / 100 - D->hp <= duck_hit_cap() + 200, "not from one hit (%d left)", D->hp);
    egg_at(40, 40); kills = R.kills; int level = R.level;
    local_state.players[D->slot].health = D->last_hp = 1; bigo_run_hit(&R, &local_state, D->slot, 500, t); tick(0); tick(0);
    CHECK(D->state == BIGO_DUCK_BOW && D->killed == 1 && !bigo_duck_eggs(D) && !bigo_duck_whelps(D) && !D->slot && R.kills == kills + 1, "he straightens his tie; eggs and dragons go with him");
    run_ms(3200, 0);
    CHECK(D->state == BIGO_DUCK_GONE && D->blade >= 1 && D->blade <= 3 && R.packs_dropped >= 3 && strstr(R.toast, "OWED"), "and there is something on a chair (%d)", D->blade);
    CHECK(!R.legend, "not yours yet"); (void)level;
    int b = D->blade; ME->x = D->chair_x + 2; ME->z = D->chair_z; ME->y = D->chair_y; g_weapon = -1; tick(0); tick(0);
    CHECK(R.legend == b && !D->blade && ME->current_weapon == WPN_KATANA && ME->sword.legend == b && strstr(R.toast, bigo_blade_name(b)), "%s", bigo_blade_name(b));
    horde(12); run_ms(9000, 0); CHECK(D->state == BIGO_DUCK_GONE && D->came == 1, "he does not come twice");
    int seen[4] = { 0 }; for (int k = -50; k < 50; k++) seen[duck_blade(k * 7919)]++; CHECK(!seen[0] && seen[1] > 15 && seen[2] > 15 && seen[3] > 15, "any of the three (%d %d %d)", seen[1], seen[2], seen[3]);

    printf("== the three ==\n");
    int dmg[4], heal[4], cost[4], wind[4]; float reach[4];
    for (int k = 0; k < 4; k++) {
        start(); R.legend = k; g_weapon = WPN_KATANA; g_mortal = 1; run_ms(600, 0);
        int zed = witness_ai_spawn_zombie(&local_state, 0, 0, -4.4f, t); g_keep[zed] = 1; PlayerState *q = &local_state.players[zed]; witness_ai_set_zombie_strain(&local_state, zed, 0); tick(0);
        q->health = 5000; q->shield = 0; ME->health = 50; ME->shield = 100; R.hero_hp_last = 50; wind[k] = 0;
        ME->sword.tap = 0; g_sword_online = 1;        /* no timer in this part */
        for (int i = 0; i < 80; i++) { q->x = 0; q->z = -4.4f; q->vx = q->vz = 0; q->shield = 0; witness_ai_hold(zed, t + 100u); g_shoot = i < 3; tick(0); wind[k] += ME->sword.phase == SWORD_WIND; }
        dmg[k] = 5000 - q->health; heal[k] = ME->health - 50;
        witness_ai_despawn_body(&local_state, zed); g_keep[zed] = 0; ME->health = 80; R.hero_hp_last = 80; int h0 = ME->health;
        for (int i = 0; i < 80; i++) { g_shoot = i < 3; tick(0); }
        cost[k] = h0 - ME->health;
        /* on the beat, how far does it reach */
        g_sword.beat = sword_combo_beat; g_sword_online = 0; reach[k] = 0;
        for (float far_m = 4.0f; far_m < 14.0f; far_m += 0.5f) {
            zed = witness_ai_spawn_zombie(&local_state, 0, 0, -far_m, t); g_keep[zed] = 1; q = &local_state.players[zed]; witness_ai_set_zombie_strain(&local_state, zed, 0); tick(0); q->health = 5000;
            int at_ = 0, per = sword_timer(ME, t, &at_), guard_ = 0;
            while (guard_++ < 300) { q->x = 0; q->z = -far_m; witness_ai_hold(zed, t + 100u); sword_timer(ME, t, &at_); if (per - at_ <= 20) break; g_shoot = 0; tick(0); }
            for (int i = 0; i < 60; i++) { q->x = 0; q->z = -far_m; q->vx = q->vz = 0; witness_ai_hold(zed, t + 100u); g_shoot = i < 3; tick(0); }
            if (q->health < 5000) reach[k] = far_m;
            witness_ai_despawn_body(&local_state, zed); g_keep[zed] = 0; ME->health = 80; R.hero_hp_last = 80; tick(0);
        }
        g_sword.beat = NULL;
        printf("   %-9s %d damage, gives back %d, an empty cut costs %d, %d ticks to wind up, reaches %.1f on the beat\n", bigo_blade_name(k), dmg[k], heal[k], cost[k], wind[k], reach[k]);
    }
    CHECK(dmg[0] > 20 && dmg[1] > dmg[0] && dmg[2] > dmg[0] * 18 / 10 && dmg[3] >= dmg[0], "each cuts as deep as it should");
    CHECK(heal[1] > 3 && !heal[0] && !heal[2] && !heal[3], "MASAMUNE gives some back");
    CHECK(cost[2] > 0 && !cost[0] && !cost[1] && !cost[3], "MURAMASA takes yours if it gets nobody's");
    CHECK(wind[3] < wind[0] && reach[3] > reach[0] * 1.6f && reach[1] <= reach[0] + 0.6f, "MIKAZUKI is quick, and on the beat it reaches");

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
