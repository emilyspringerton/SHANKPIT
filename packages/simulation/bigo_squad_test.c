/* bigo_squad_test.c -- `make test-bigo-squad`: The Men as a squad (bigo_squad.c, PARENA bigo_squad_rules) as the game runs them: real cities, the
 * engine's own movement and walls, headless.
 *   - who comes at how many wrenches, and with what;
 *   - only so many fire at once; the others go round, come nearer, get behind things; they do not shoot each other; nobody stands about;
 *   - they say what they do, one at a time;
 *   - a grenade lands where the ring is, only when you sit still, and can be walked away from; behind a wall it is worth little;
 *   - they run from yours;
 *   - you can win: and what a squad does to somebody who stands there, runs about, or uses cover.
 * `bigo_squad_test say [level] [seed]` prints a fight. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "cover.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_isles.h"
#include "../world/bigo_water.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int squad_kit(int, int); int squad_slots(int); int squad_rounds(int); int squad_damage(int, int); int squad_job(int, int, int, int, int, int, int, int, int, int); int squad_nade_fall(int); int squad_nade_u(void); int squad_nade_damage(int);
int squad_nade_fuse_ms(void); int squad_nade_gap_ms(int); int squad_hp_pct(int); int squad_range(int); int squad_mag(int); int squad_reload_ms(int); int squad_say_gap_ms(void); int squad_aim_ms(void); int squad_rest_ms(int, int);
int story_men_most(int); int story_men_squad(int); int bigo_men_squad(int, int); int bigo_men_max(int); int bigo_men_hp(int);

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d ", "bigo_squad_test.c", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static CustomLevelData L; static BigoRun R; static BigoCity C; static unsigned t = 1000;
#define ME (&local_state.players[0])
#define Q (R.squad)
static void hurt_hook(ServerState *s, int slot, int amount, unsigned now) { (void)now; s->players[slot].health -= amount; if (s->players[slot].health <= 0) { s->players[slot].health = 0; s->players[slot].state = STATE_DEAD; } }
static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_stand_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { return bigo_city_route(&C, fx, fy, fz, tx, ME->y, tz, wx, wz); }
static void load(void) {
    static float f[12][LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < L.count; i++) {
        const LevelBox *b = &L.boxes[i]; const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z };
        for (int k = 0; k < 12; k++) f[k][i] = v[k];
        mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp;
    }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares);
    phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    for (int i = 0; i < L.material_count; i++) g_custom_level_material_friction[i] = L.materials[i].friction;
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static float walls[24][6]; static int wall_n;
static void flat(void) {      /* a yard with whatever walls[] says in it */
    static float a[6][32], c[32]; static int m[32]; int n = 0; a[0][0] = 0; a[1][0] = -5; a[2][0] = 0; a[3][0] = 1600; a[4][0] = 10; a[5][0] = 1600; c[0] = 1; n = 1;
    for (int i = 0; i < wall_n; i++, n++) { for (int k = 0; k < 6; k++) a[k][n] = walls[i][k]; c[n] = 1; }
    memset(&C, 0, sizeof C); phys_set_custom_level(a[0], a[1], a[2], a[3], a[4], a[5], c, c, c, m, n, 1, 40); { static float o[3][32]; static unsigned char rp[32]; phys_set_custom_level_orient(o[0], o[1], o[2], rp, n); phys_set_custom_level_terrain(NULL, 0, 0, 0, 0, 0); } phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void wall(float x, float y, float z, float w, float h, float d) { const float v[6] = { x, y, z, w, h, d }; memcpy(walls[wall_n++], v, sizeof v); }
/* kind -1: the yard */
static float g_fwd, g_str, g_yaw, g_pitch; static int g_reload, g_shoot, g_weapon = WPN_AR, g_take, g_ability;
static void fresh(int kind, unsigned seed, int level) {
    g_fwd = g_str = g_yaw = g_pitch = 0; g_shoot = g_reload = g_ability = 0;
    t += 200000u; srand(seed);
    local_init_match(1, MODE_ZOMBIES);
    if (kind >= 0) { bigo_city_init_kind(&C, seed, kind); bigo_city_build_at(&C, &L, 0, 0); load(); } else flat();
    g_level_no_auto_traffic = 1; for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE; local_state.story_phase = STORY_PHASE_PLAYING;
    phys_respawn(ME, t); memset(&ME->cover, 0, sizeof ME->cover);
    witness_ai_reset(seed, t); witness_ai_set_map_hook(map_cb); if (kind >= 0) { witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb); } else { witness_ai_set_floor_hook(NULL); witness_ai_set_route_hook(NULL); }
    witness_ai_set_hide(cover_for_men()); bigo_squad_feel(phys_solid_ray); phys_set_cover_hook(cover_tick);
    bigo_run_start(&R, seed, t, 0, hurt_hook); bigo_run_choose(&R, 0, t); memset(R.have, 0, sizeof R.have); memset(R.part, 0, sizeof R.part); R.blades = -1;
    bigo_hounds_keep_in(1); for (int k = 0; k < BIGO_RIVALS_MAX; k++) R.rivals[k].next_ms = 0xFFFFFFFFu;
    ME->x = ME->z = 0; ME->y = 1; ME->vx = ME->vy = ME->vz = 0; ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE; ME->active = 1;
    if (kind >= 0) { float y; while (!bigo_city_street_y(&C, ME->x, ME->z, &y) && ME->x < 400) ME->x += 4.0f; ME->y = bigo_city_ground_y(&C, ME->x, ME->z) + 0.3f; }
    (void)level;
}
static int one_of_them(float x, float z) { float y = 0; if (C.built && !bigo_city_stand_y(&C, x, z, &y)) return 0; return witness_ai_spawn_the_men(&local_state, 0, 85, 15, x, y + 0.3f, z, t); }
static int g_shots, g_hits, g_blind; static float g_lx, g_lz;
/* a tick of the street: them, you, and nothing else in it (men_tick's orders, bigo_run.c, without its clock) */
static void tick(int level) {
    t += 16; R.now_ms = R.last_tick_ms = t; R.men_level = level;
    if (C.built && bigo_city_needs_refresh(&C, ME->x, ME->z)) { bigo_city_build_at(&C, &L, ME->x, ME->z); load(); }
    WitnessCityOrders o; memset(&o, 0, sizeof o); for (int i = 1; i < MAX_CLIENTS; i++) o.men += bigo_run_target_kind(&local_state, i) == 4;
    o.men_hp = bigo_men_hp(level); o.gap_ms = 900000; o.hunt = 1; o.together = 1; o.sight_m = 95; o.range_m = 70; o.react_ms = 700; o.cooldown_ms = 1400 - 100 * level; o.damage = 4 + level; o.hit_pct = 70;
    if (g_blind) { o.blind = 1; o.last_x = g_lx; o.last_z = g_lz; o.eyes_foot = 62; o.eyes_car = 44; o.eyes_low = 30; o.eyes_near = 14; o.notice_ms = 900; }      /* STORY: they have lost you */
    witness_ai_set_zombie_target(0); witness_ai_set_city_orders(&o);
    ME->in_cover = 0;
    local_update(g_fwd, g_str, g_yaw, g_pitch, g_shoot, g_weapon, 0, 0, g_reload, 0, g_ability, 0, NULL, t);
    bigo_squad_tick(&R, &local_state, C.built ? &C : NULL, 1, level, g_blind, g_lx, g_lz, t, 0.016f);
    WitnessManShot w; while (witness_ai_poll_man_shot(&w)) { g_shots++; g_hits += w.hit; }
}
static int until_ms(unsigned at) { return (int)(at - t); }
static int alive(void) { int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += bigo_run_target_kind(&local_state, i) == 4; return n; }
static const char *JOB[SQUAD_JOBS] = { "-", "fights", "goes round", "gets behind something", "pins", "comes nearer", "covers", "rushes", "looks for you", "aims", "comes", "throws", "runs from it", "sword" };

/* one fight. how: 0 stands there, 1 runs up and down, 2 shoots back at whoever is nearest, 3 the same and keeps moving. What came of it */
typedef struct { int secs, dead, killed, shots, hurt, jobs[SQUAD_JOBS], n, most, stood, inside, under, left; } Fight;
static int alive(void);
static Fight fight(int kind, unsigned seed, int level, int men, int how, int secs, int say) {
    Fight f; memset(&f, 0, sizeof f); fresh(kind, seed, level); g_fwd = g_str = g_yaw = g_pitch = 0; g_shoot = g_ability = 0; tick(level);
    {   float a = (float)(seed % 628u) * 0.01f; int put = 0; for (int k = 0; k < 400 && put < men; k++) { float r = 96.0f + (float)(k % 5) * 5.0f, b = a + (float)(k / 5) * 0.05f; int s = one_of_them(ME->x + sinf(b) * r, ME->z + cosf(b) * r); if (s > 0) { put++; } } CHECK(put == men, "%d put down of %d", put, men); }
     float hx = ME->x, hz = ME->z; int hp = 0, was[SQUAD_MAX] = { 0 }; float px[MAX_CLIENTS] = { 0 }, pz[MAX_CLIENTS] = { 0 }; int still_[MAX_CLIENTS] = { 0 }; unsigned said = 0; g_shots = g_hits = 0; int put0 = alive();
    for (int i = 0; i < secs * 62; i++) {
        hp = ME->health + ME->shield; int best = 0; float bd = 1e9f; g_shoot = 0; g_reload = ME->ammo[g_weapon] <= 0 && (i & 7) == 0;
        for (int j = 1; j < MAX_CLIENTS; j++) if (bigo_run_target_kind(&local_state, j) == 4) { const PlayerState *p = &local_state.players[j]; float d = hypotf(p->x - ME->x, p->z - ME->z); if (d < bd && witness_ai_clear_between(ME, p)) { bd = d; best = j; } }
        if (how == 1 || how == 3) { int leg = (i / 70) & 3; g_fwd = leg == 0 ? 1 : leg == 2 ? -1 : 0; g_str = leg == 1 ? 1 : leg == 3 ? -1 : 0; }
        if (how >= 2 && best) {
            const PlayerState *p = &local_state.players[best]; float dx = p->x - ME->x, dz = p->z - ME->z; float want = atan2f(-dx, -dz) * 57.29578f + 2.6f * sinf((float)i * 0.09f) + 1.7f * sinf((float)i * 0.231f), off = want - g_yaw; while (off > 180) off -= 360; while (off < -180) off += 360;
            g_yaw += off > 4 ? 4 : off < -4 ? -4 : off; g_pitch = atan2f(p->y + (p->crouching ? 2.2f : 3.6f) - (ME->y + 5.0f), bd) * 57.29578f; g_shoot = fabsf(off) < 6.0f && (i % 90) < 60;
        }
        if (how == 0 || how == 2) { ME->x = hx; ME->z = hz; }
        tick(level); if (hypotf(ME->x - hx, ME->z - hz) > 60) { ME->x = hx; ME->z = hz; }
        int now_hp = ME->health + ME->shield; if (now_hp < hp) f.hurt += hp - now_hp;
        if (say) { if (now_hp < hp) printf("%6.2f                                   you: %d\n", i * 0.016, now_hp);
            for (int k = 0; k < SQUAD_MAX; k++) { SquadMan *m = &Q.man[k]; if (!m->slot) { was[k] = 0; continue; } const PlayerState *p = &local_state.players[m->slot]; WitnessManReport w; witness_ai_man_report(m->slot, t, &w);
                if (m->job != was[k]) { printf("%6.2f  %d %-6s %-22s %3.0f off, hp %d, %s%s mag %d\n", i * 0.016, k, bigo_squad_kit_name(m->kit), JOB[m->job], hypotf(p->x - ME->x, p->z - ME->z), p->health, w.sees ? "sees you" : "", w.hides ? " (hidden)" : "", m->mag); was[k] = m->job; }
                if (m->say_ms && m->say_ms == t) printf("%6.2f  %d says: %s\n", i * 0.016, k, bigo_squad_words(m->say)); }
            if (Q.said != (int)said) said = (unsigned)Q.said; }
        if (say) { static int n0; int n1 = alive(); if (n1 < n0) for (int j = 1; j < MAX_CLIENTS; j++) if (px[j] != 0 && bigo_run_target_kind(&local_state, j) != 4) { const PlayerState *p = &local_state.players[j]; printf("%6.2f  slot %d is gone: active %d state %d hp %d at %.0f %.0f %.0f (ground %.0f), last %.0f %.0f\n", i * 0.016, j, p->active, p->state, p->health, p->x, p->y, p->z, C.built ? bigo_city_ground_y(&C, p->x, p->z) : 0, px[j], pz[j]); px[j] = 0; } n0 = n1; }
        int firing = 0;
        for (int k = 0; k < SQUAD_MAX; k++) {
            SquadMan *m = &Q.man[k]; if (!m->slot) continue; const PlayerState *p = &local_state.players[m->slot]; int j = m->slot; f.jobs[m->job]++; f.n++;
            firing += m->job == SQUAD_FIGHT || m->job == SQUAD_PIN;
            if (C.built && p->y < bigo_city_ground_y(&C, p->x, p->z) - 2.0f) f.under++;
            if (m->job == SQUAD_FLANK || m->job == SQUAD_BOUND || m->job == SQUAD_COME || m->job == SQUAD_SWEEP) { if (hypotf(p->x - px[j], p->z - pz[j]) < 0.05f) { if (++still_[j] == 125) f.stood++; } else still_[j] = 0; } else still_[j] = 0;
            px[j] = p->x; pz[j] = p->z;
        }
        (void)firing; if (ME->state == STATE_DEAD) { if (!f.dead) { f.dead = 1; f.secs = i / 62; } if (say) break; break; }
        if (!alive()) { f.secs = i / 62; break; }
    }
    if (!f.secs) f.secs = secs; f.left = alive(); f.killed = put0 - f.left; f.shots = g_shots;
    return f;
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "say")) {
        int lv = argc > 2 ? atoi(argv[2]) : 1, how = argc > 4 ? atoi(argv[4]) : 3; unsigned seed = argc > 3 ? (unsigned)atoi(argv[3]) : 7u;
        Fight f = fight((int)(seed % 5u), seed, lv, story_men_most(lv), how, 60, 1);
        printf("%d s: %s, %d killed, %d left, %d shots, %d hurt; %d thrown, %d round, %d rushed, %d reloads\n", f.secs, f.dead ? "dead" : "alive", f.killed, f.left, f.shots, f.hurt, Q.threw, Q.flanked, Q.rushed, Q.reloaded);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "table")) {
        static const char *HOW[4] = { "stands there", "runs about", "shoots back", "both" };
        for (int lv = 1; lv <= 5; lv++) for (int how = 0; how < 4; how++) {
            int dead = 0, secs = 0, killed = 0, hurt = 0, shots = 0, threw = 0, n = 0, stood = 0, under = 0, fl = 0, sd = 0, j[SQUAD_JOBS] = { 0 }; int runs = argc > 2 ? atoi(argv[2]) : 8;
            for (int k = 0; k < runs; k++) { Fight f = fight(k % 5, 100u + (unsigned)k, lv, story_men_most(lv), how, 60, 0); dead += f.dead; secs += f.secs; killed += f.killed; hurt += f.hurt; shots += f.shots; threw += Q.threw; n += f.n; stood += f.stood; under += f.under; fl += Q.flanked; sd += Q.said; for (int q = 0; q < SQUAD_JOBS; q++) j[q] += f.jobs[q]; }
            printf("level %d, %-12s: dead %d of %d, %4.1f s, %4.1f killed of %d, %4.1f hp/s, %3d shots, %.1f thrown, stood %d under %d round %.1f said %.0f |", lv, HOW[how], dead, runs, (double)secs / runs, (double)killed / runs, story_men_most(lv), (double)hurt / (secs ? secs : 1), shots / runs, (double)threw / runs, stood, under, (double)fl / runs, (double)sd / runs);
            for (int q = 1; q < SQUAD_JOBS; q++) if (j[q]) printf(" %s %d%%", JOB[q], j[q] * 100 / (n ? n : 1)); printf("\n");
        }
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "yard")) {
        int lv = argc > 2 ? atoi(argv[2]) : 2, was[SQUAD_MAX] = { 0 }; wall_n = 0; fresh(-1, 21, lv); tick(lv); for (int k = 0; k < story_men_most(lv); k++) one_of_them((float)(k * 7 - 10), 60.0f);
        for (int i = 0; i < 2000; i++) { ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE; tick(lv); for (int k = 0; k < SQUAD_MAX; k++) { SquadMan *m = &Q.man[k]; if (!m->slot) continue; const PlayerState *p = &local_state.players[m->slot]; WitnessManReport w; witness_ai_man_report(m->slot, t, &w);
            if (m->job != was[k]) { was[k] = m->job; printf("%6.2f  %d %-6s %-22s at %.0f %.0f hp %d %s mag %d\n", i * 0.016, k, bigo_squad_kit_name(m->kit), JOB[m->job], p->x, p->z, p->health, w.sees ? "sees you" : "", m->mag); } if (m->say_ms == t && m->say) printf("%6.2f  %d says %s\n", i * 0.016, k, bigo_squad_words(m->say)); } }
        return 0;
    }
    printf("== who comes ==\n");
    for (int lv = 1; lv <= 5; lv++) {
        CHECK(story_men_squad(lv) == story_men_most(lv) && story_men_most(lv) >= (lv > 1 ? story_men_most(lv - 1) : 3), "%d wrenches: %d of them", lv, story_men_most(lv));
        CHECK(squad_slots(lv) < story_men_most(lv), "%d wrenches: not all of them may fire at once", lv); CHECK(story_men_most(lv) <= SQUAD_MAX && bigo_men_max(lv) + 1 <= SQUAD_MAX, "there is a place for everybody");
        int have[SQUAD_KITS] = { 0 }; for (int n = 0; n < story_men_most(lv); n++) { int k = squad_kit(lv, n); CHECK(k > 0 && k < SQUAD_KITS, "a kit"); have[k]++; CHECK((k >= SQUAD_RIFLE) == (lv >= 3), "level %d, %d: suits, and from three on armour", lv, n); }
        if (lv < 3) CHECK(have[SQUAD_LEAD] == 1 && have[SQUAD_PUMP] == 1 && have[SQUAD_SUIT] >= 1, "%d wrenches: somebody who gives the orders, a shotgun, and suits", lv);
        else CHECK(have[SQUAD_SHIELD] >= 1 && have[SQUAD_RAM] == 2 && have[SQUAD_EYE] == 1 && have[SQUAD_RIFLE] >= 2, "%d wrenches: a shield, two breachers, somebody far back, rifles", lv);
    }
    for (int kit = 1; kit < SQUAD_KITS; kit++) for (int hurt = 0; hurt < 2; hurt++) for (int empty = 0; empty < 2; empty++) for (int sees = 0; sees < 2; sees++) for (int d = 0; d < 160; d += 13) for (int lost = 0; lost < 20000; lost += 1700) {
        int j = squad_job(kit, empty, hurt, sees, 1, sees, sees ? 0 : lost, d, d & 1, 0); CHECK(j >= SQUAD_FIGHT && j <= SQUAD_COME, "a job (%d)", j);
        if (kit != SQUAD_SHIELD && (hurt || empty)) CHECK(j == SQUAD_COVER, "hurt or empty he gets out of it");
        if (!sees) CHECK(j != SQUAD_FIGHT && j != SQUAD_AIM, "nobody shoots at what he does not see");
    }
    CHECK(squad_nade_fall(0) == 100 && squad_nade_fall(100) == 0 && squad_nade_fall(60) < 100, "a grenade is worst where it lies");

    printf("== a fight in the street, wrench by wrench ==\n");
    int slow = argc > 1 && !strcmp(argv[1], "long");
    for (int lv = 1; lv <= 5; lv++) for (int how = 1; how < 4; how += 2) {
        int runs = slow ? 10 : 5, dead = 0, killed = 0, secs = 0, hurt = 0, shots = 0, stood = 0, under = 0, round_ = 0, said = 0, n = 0, in_open = 0, rel = 0;
        for (int k = 0; k < runs; k++) { Fight f = fight(k % 5, 100u + (unsigned)k * 7u, lv, story_men_most(lv), how, how == 1 ? 25 : 45, 0); dead += f.dead; killed += f.killed; secs += f.secs; hurt += f.hurt; shots += f.shots; stood += f.stood; under += f.under; round_ += Q.flanked; said += Q.said; n += f.n; in_open += f.jobs[SQUAD_FLANK] + f.jobs[SQUAD_COVER] + f.jobs[SQUAD_RUSH]; rel += Q.reloaded; }
        printf("  %d: %-11s %d of %d dead, %2d s, %.1f of %d down, %4.1f a second, %d shots; %d ways round, %d words\n", lv, how == 1 ? "running" : "fighting", dead, runs, secs / runs, (double)killed / runs, story_men_most(lv), (double)hurt / (secs + 1), shots / runs, round_, said);
        CHECK(shots > 20 * runs / 2 || how == 3, "level %d: they shoot (%d)", lv, shots); CHECK(stood <= runs / 2, "level %d: %d ran on the spot for two seconds", lv, stood); CHECK(under * 1000 <= n, "nobody under the street (%d of %d)", under, n); CHECK(in_open * 100 > n * 22, "level %d: they move (%d%% of the time)", lv, in_open * 100 / (n ? n : 1)); CHECK(said >= runs * 2, "level %d: and talk (%d)", lv, said);
        if (how == 1) CHECK(round_ >= runs / 2 && (lv < 3 ? rel > 0 : 1), "level %d: they come round you (%d)", lv, round_);
        if (how == 3 && lv <= 2) CHECK(dead * 2 <= runs && killed >= runs * 2, "level %d: somebody who shoots back and keeps moving wins that (%d dead, %d down)", lv, dead, killed);
        if (how == 1 && lv >= 4) CHECK(dead * 3 >= runs, "level %d: somebody who only runs up and down does not live (%d of %d)", lv, dead, runs);
    }

    printf("== only so many at once ==\n");
    for (int lv = 1; lv <= 5; lv++) {
        wall_n = 0; fresh(-1, 9u + (unsigned)lv, lv); tick(lv); for (int k = 0; k < story_men_most(lv); k++) one_of_them((float)(k * 7 - 20), 45.0f); int most = 0, with[SQUAD_MAX] = { 0 }, others = 0;
        for (int i = 0; i < 1500; i++) {
            unsigned char before[SQUAD_MAX]; int b0[SQUAD_MAX]; WitnessManReport w; for (int k = 0; k < SQUAD_MAX; k++) { b0[k] = Q.man[k].slot && witness_ai_man_report(Q.man[k].slot, t, &w) ? w.bursts : 0; before[k] = 0; } (void)before;
            ME->health = 100; ME->shield = 100; tick(lv); ME->state = STATE_ALIVE; int now_ = 0;
            for (int k = 0; k < SQUAD_MAX; k++) if (Q.man[k].slot && witness_ai_man_report(Q.man[k].slot, t, &w)) { if (w.bursts > b0[k]) with[k] = i + 1; now_ += (Q.man[k].kit == SQUAD_SUIT || Q.man[k].kit == SQUAD_LEAD || Q.man[k].kit == SQUAD_RIFLE) && with[k] && i - with[k] < 40; others += Q.man[k].job == SQUAD_FLANK; }
            if (now_ > most) most = now_;
        }
        CHECK(most <= squad_slots(lv) + 1 && most >= 1, "level %d: at most %d with a rifle inside two thirds of a second, %d may", lv, most, squad_slots(lv)); CHECK(others > 200, "level %d: while the others go round (%d)", lv, others);
    }

    printf("== not in one place ==\n");
    {
        wall_n = 0; fresh(-1, 15, 5); tick(5); for (int k = 0; k < 8; k++) one_of_them(20.0f, 50.0f); int on_top = 0, n = 0; for (int i = 0; i < 900; i++) { ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE; tick(5); if (i > 180) for (int a = 0; a < SQUAD_MAX; a++) for (int b = a + 1; b < SQUAD_MAX; b++) if (Q.man[a].slot && Q.man[b].slot) { const PlayerState *p = &local_state.players[Q.man[a].slot], *q = &local_state.players[Q.man[b].slot]; n++; on_top += hypotf(p->x - q->x, p->z - q->z) < 1.0f; } }
        CHECK(on_top * 100 < n, "eight out of one spot: %d of %d times two of them stood in each other", on_top, n);
    }
    printf("== the radio ==\n");
    {
        wall_n = 0; fresh(-1, 21, 2); tick(2); for (int k = 0; k < 4; k++) one_of_them((float)(k * 7 - 10), 60.0f); unsigned last = 0; int n = 0, close_ = 0, seen[SAY_COUNT] = { 0 };
        for (int i = 0; i < 3000; i++) { ME->health = 100; ME->shield = 100; tick(2); for (int k = 0; k < SQUAD_MAX; k++) if (Q.man[k].slot && Q.man[k].say_ms == t && Q.man[k].say) { if (last && t - last < (unsigned)squad_say_gap_ms() && Q.man[k].say != SAY_NADE && Q.man[k].say != SAY_DOWN) close_++; last = t; n++; seen[Q.man[k].say]++; } if (i == 2000) { hurt_hook(&local_state, Q.man[0].slot ? Q.man[0].slot : Q.man[1].slot, 9999, t); } }
        int kinds = 0; for (int k = 1; k < SAY_COUNT; k++) kinds += seen[k] > 0; CHECK(n > 8 && kinds >= 5 && close_ == 0, "%d words, %d different ones, never two at a time (%d)", n, kinds, close_);
        CHECK(seen[SAY_CONTACT] == 1 && seen[SAY_DOWN] == 1 && (seen[SAY_LEFT] || seen[SAY_RIGHT]), "they see you, they go round, they lose one (%d %d %d %d)", seen[SAY_CONTACT], seen[SAY_DOWN], seen[SAY_LEFT], seen[SAY_RIGHT]);
        for (int k = 1; k < SAY_COUNT; k++) CHECK(bigo_squad_words(k)[0], "a word for %d", k); CHECK(!bigo_squad_words(0)[0] && !bigo_squad_words(SAY_COUNT)[0], "and nothing for nothing");
    }

    printf("== a grenade ==\n");
    {   /* to somebody who sits still, and only to him */
        int threw = 0, moved = 0, off = 0, gone = 0; for (int q = 0; q < 6; q++) {
            wall_n = 0; fresh(-1, 30u + (unsigned)q, 2); tick(2); for (int k = 0; k < 4; k++) one_of_them((float)(k * 8 - 12), 52.0f);
            for (int i = 0; i < 1900; i++) {
                ME->health = 100; ME->shield = 100; g_fwd = q & 1 ? ((i / 40) & 1 ? 1.0f : -1.0f) : 0; g_yaw = (float)((i / 80) * 47 % 360); int had = Q.threw; tick(2); if (Q.threw > had) { if (q & 1) moved++; else threw++; }
                for (int k = 0; k < SQUAD_NADES; k++) { const SquadNade *g = &Q.nade[k]; if (g->on && g->rests && until_ms(g->blow_ms) < 200 && hypotf(g->x - g->to_x, g->z - g->to_z) > 9.0f) off++; if (g->on && g->thrown_ms == t) CHECK(hypotf(g->to_x - ME->x, g->to_z - ME->z) < 6.0f, "it is meant for you"); if (g->on && t - g->thrown_ms > 4000u) gone++; }
            }
        }
        g_fwd = 0; CHECK(threw >= 3 && moved <= 1 && !off && !gone, "%d at somebody who sits there, %d at somebody who does not; %d far from their ring, %d that never went off", threw, moved, off, gone);
    }
    {   /* what it does: near, at the edge, behind a wall, and to the one who walks away from it */
        int full = 0, edge = 0, hid = 0; for (int q = 0; q < 3; q++) {
            wall_n = 0; if (q == 2) wall(0, 3, 4.0f, 12, 6, 1); fresh(-1, 50, 2); tick(2); ME->x = 0; ME->z = 0; ME->y = 0; ME->health = 100; ME->shield = 100; float z = q == 0 ? 1.0f : q == 1 ? 8.0f : 7.0f;
            bigo_squad_blast(&R, &local_state, 0, 0.3f, z, (float)squad_nade_u(), squad_nade_damage(2), t); int lost = 200 - ME->health - ME->shield; if (q == 0) full = lost; else if (q == 1) edge = lost; else hid = lost; }
        CHECK(full == squad_nade_damage(2) && edge > 0 && edge < full * 2 / 3 && hid > 0 && hid < edge, "at your feet %d, at the edge %d, behind a wall %d", full, edge, hid);
        CHECK(full < 100, "one alone does not kill you"); CHECK(squad_nade_fuse_ms() > 2000, "and there is time to leave");
    }

    printf("== yours ==\n");
    {
        wall_n = 0; fresh(-1, 60, 2); tick(2); for (int k = 0; k < 4; k++) one_of_them((float)(k * 8 - 12), 40.0f); for (int i = 0; i < 120; i++) { ME->health = 100; ME->shield = 100; tick(2); }
        int s0 = 0; for (int k = 0; k < SQUAD_MAX && !s0; k++) if (Q.man[k].slot && Q.man[k].job != SQUAD_BLADE) s0 = Q.man[k].slot; Projectile *b = &local_state.projectiles[5]; memset(b, 0, sizeof *b); const PlayerState *p = &local_state.players[s0]; b->active = 1; b->owner_id = 0; b->splash_radius = 10; b->x = p->x; b->y = p->y + 40; b->z = p->z + 4; float x0 = p->x, z0 = p->z;
        for (int i = 0; i < 55; i++) { b->active = 1; b->vx = b->vy = b->vz = 0; b->y = 40; ME->health = 100; ME->shield = 100; tick(2); } b->active = 0; CHECK(Q.evaded >= 1 && hypotf(p->x - x0, p->z - z0) > 7.0f, "a rocket next to him: he runs from it (%d, %.1f away)", Q.evaded, hypotf(p->x - x0, p->z - z0));
    }

    printf("== the shield, and the red light ==\n");
    {
        wall_n = 0; fresh(-1, 70, 3); tick(3); for (int k = 0; k < 6; k++) one_of_them((float)(k * 8 - 20), 60.0f); tick(3); SquadMan *m = NULL, *eye = NULL; for (int k = 0; k < SQUAD_MAX; k++) { if (Q.man[k].kit == SQUAD_SHIELD) m = &Q.man[k]; if (Q.man[k].kit == SQUAD_EYE) eye = &Q.man[k]; }
        CHECK(m && eye, "both came"); if (m) { PlayerState *p = &local_state.players[m->slot]; p->yaw = 180;      /* he looks along -z, at you */
            CHECK(bigo_squad_shielded(&Q, p, 0, 1) && bigo_squad_shielded(&Q, p, 0.6f, 0.8f) && !bigo_squad_shielded(&Q, p, 1, 0.1f) && !bigo_squad_shielded(&Q, p, 0, -1), "in front of him it stops them, from the side and behind it does not");
            CHECK(bigo_squad_ward(&Q, p, 0, 1, 40) == 0 && bigo_squad_ward(&Q, p, 0, -1, 40) == 40 && Q.clangs == 1, "and says so"); int n = 0; while (m->kit == SQUAD_SHIELD && n < 100) { bigo_squad_ward(&Q, p, 0, 1, 40); n++; } CHECK(n > 5 && n < 30 && Q.broke == 1 && bigo_squad_ward(&Q, p, 0, 1, 40) == 40 && Q.look[p->id] == SQUAD_RIFLE, "it lasts for %d rounds, and then he is one of the others", n); }
        int hit0 = 0, hit1 = 0, n0 = 0, n1 = 0; for (int q = 0; q < 2; q++) { fresh(-1, 80u + (unsigned)q, 3); tick(3); for (int k = 0; k < 5; k++) one_of_them((float)(k * 8 - 16), 70.0f); tick(3); eye = NULL; for (int k = 0; k < SQUAD_MAX; k++) if (Q.man[k].kit == SQUAD_EYE) eye = &Q.man[k]; else if (Q.man[k].slot) hurt_hook(&local_state, Q.man[k].slot, 9999, t);
            if (!eye) { CHECK(0, "nobody far back"); continue; }
            for (int i = 0; i < 1500; i++) { ME->health = 100; ME->shield = 100; int lock = eye->aim_ms && t - eye->aim_ms > (unsigned)squad_aim_ms() - 400u; g_str = q ? (lock ? 1.0f : 0.0f) : 0; g_yaw = 0; int a0 = Q.aimed, hp = 200; tick(3); if (Q.aimed > a0) { int got = ME->health + ME->shield < hp - 5; if (q) { n1++; hit1 += got; } else { n0++; hit0 += got; } } } g_str = 0; }
        CHECK(n0 >= 3 && hit0 == n0 && n1 >= 3 && hit1 * 3 <= n1, "the red light: %d of %d hit somebody who stands there, %d of %d somebody who steps aside when it stops", hit0, n0, hit1, n1);
    }

    printf("== they have lost you ==\n");
    for (int kind = 0; kind < 5; kind += 2) {
        fresh(kind, 300u + (unsigned)kind, 2); float lx = ME->x, lz = ME->z, y, bx = 0, bz = 0, bd = 0; g_blind = 1; g_lx = lx; g_lz = lz;
        for (int k = 0; k < 200; k++) { float a = (float)k * 0.7f, m = 170.0f, x = lx + sinf(a) * m, z = lz + cosf(a) * m; if (bigo_city_street_y(&C, x, z, &y) && (float)k < 60) { bx = x; bz = z; bd = 1; break; } }
        tick(2); for (int k = 0, put = 0; k < 90 && put < 4; k++) { float a = (float)k * 0.41f; put += one_of_them(lx + sinf(a) * 80.0f, lz + cosf(a) * 80.0f) > 0; }
        ME->x = bx; ME->z = bz; ME->y = bigo_city_ground_y(&C, bx, bz) + 0.3f; int near_ = 0, n = 0, sweep = 0, shot = 0; (void)bd;
        for (int i = 0; i < 2200; i++) { ME->x = bx; ME->z = bz; ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE; tick(2); shot = g_shots; if (i > 900 && i % 20 == 0) for (int k = 0; k < SQUAD_MAX; k++) if (Q.man[k].slot) { const PlayerState *p = &local_state.players[Q.man[k].slot]; n++; near_ += hypotf(p->x - lx, p->z - lz) < 75.0f; sweep += Q.man[k].job == SQUAD_SWEEP; } }
        CHECK(n > 0 && near_ * 10 > n * 8 && sweep * 10 > n * 6, "city %d: they look for you where you were (%d of %d near it, %d looking)", kind, near_, n, sweep); (void)shot; g_blind = 0;
    }
    printf("== when it is over ==\n");
    {
        wall_n = 0; fresh(-1, 90, 2); tick(2); for (int k = 0; k < 4; k++) one_of_them((float)(k * 8 - 12), 40.0f); for (int i = 0; i < 60; i++) tick(2); CHECK(Q.here == 4, "four of them"); bigo_squad_tick(&R, &local_state, NULL, 0, 0, 0, 0, 0, t, 0.016f); CHECK(Q.here == 0 && !Q.man[0].slot, "they have given up: nobody gives orders");
        memset(ME, 0, 0); for (int i = 0; i < 30; i++) tick(2); CHECK(Q.here == 4, "and take them again"); ME->state = STATE_DEAD; ME->health = 0; bigo_squad_tick(&R, &local_state, NULL, 1, 2, 0, 0, 0, t, 0.016f); int said = 0; for (int k = 0; k < SQUAD_MAX; k++) said += Q.man[k].say == SAY_SILENCED; CHECK(said == 1, "one of them says so");
    }
    printf("bigo_squad_test: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
