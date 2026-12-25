/* bigo_people_test.c -- `make test-bigo-people`: people and the dead in BIG_O's streets, headless: the real city, the real legs, the real AI.
 *
 * Founder 2026-12-25: "can we unify our citizens? ... our zombies could be all evolutions of real citizens. Zombies should ocasionally
 * attack the taxi fare citizens and the taxi fare citizen would run away ... the default citizen response to zombies should work". */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "../world/bigo_lots.h"
#include "../world/bigo_ground.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
int story_city(void); int street_car_pm(int, int); int bigo_director_kill_memory_ms(void);
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static CustomLevelData L;
static BigoCity C;
static BigoRun R;
#define T R.story
#define ME (&local_state.players[0])
static unsigned t = 1000;

static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_street_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { return bigo_city_route(&C, fx, fy, fz, tx, 1e9f, tz, wx, wz); }
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { (void)now_ms; PlayerState *p = &s->players[slot]; p->health -= amount; if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; } }
static void load(void) {
    static float f[12][LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX];
    for (int i = 0; i < L.count; i++) {
        const LevelBox *b = &L.boxes[i];
        const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z };
        for (int k = 0; k < 12; k++) f[k][i] = v[k];
        mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp;
    }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares);
    phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void begin(unsigned seed, const char *saved) {
    t += 200000u; srand(seed);
    local_init_match(1, MODE_ZOMBIES);
    bigo_city_init_kind(&C, (unsigned)story_city(), BIGO_KIND_CLASSIC);
    BigoStory home; memset(&home, 0, sizeof home); bigo_story_home(&C, &home);
    bigo_city_build_at(&C, &L, home.home_x, home.home_z); load();
    g_level_no_auto_traffic = 1;
    for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE;
    local_state.story_phase = STORY_PHASE_PLAYING;
    phys_respawn(ME, t);
    witness_ai_reset(seed, t);
    witness_ai_set_map_hook(map_cb); witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb);
    witness_ai_set_kill_memory_ms((unsigned)bigo_director_kill_memory_ms());
    bigo_run_start(&R, (unsigned)story_city(), t, 0, damage_hook);
    bigo_story_start(&R, &local_state, &C, saved, t);
    ME->x = T.home_x; ME->y = T.home_y; ME->z = T.home_z; ME->vx = ME->vy = ME->vz = 0; ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE;
}

int folk_turn_ms(int); int folk_rise_ms(void);
#define P(i) (&local_state.players[i])
static float hyp(float ax, float az, float bx, float bz) { return hypotf(ax - bx, az - bz); }
static int zombies_on; static float up_x, up_z;
/* one frame. The hero is a long way up over the place, and nobody comes for him */
static void tick(void) {
    t += 16;
    local_update(0, 0, 0, 0, 0, WPN_MAGNUM, 0, 0, 0, 0, 0, 0, NULL, t);
    ME->x = up_x; ME->z = up_z; ME->y = 400.0f; ME->vx = ME->vy = ME->vz = 0; ME->health = 100; ME->state = STATE_ALIVE;
    witness_ai_tick(&local_state, t);
    if (zombies_on) bigo_run_tick(&R, &local_state, &C, t);
}
static void alone(void) {      /* and nobody else comes, while the run does not say so */
    for (int i = 1; i < MAX_CLIENTS; i++) if (P(i)->active) witness_ai_despawn_body(&local_state, i);
    WitnessCityOrders o; memset(&o, 0, sizeof o); o.gap_ms = 1000000; witness_ai_set_city_orders(&o); witness_ai_set_zombie_target(0); zombies_on = 0;
}
/* a street spot (x, z) and the ground there */
static float street(float x, float z) { float y = 0; CHECK(bigo_city_street_y(&C, x, z, &y), "(%.0f, %.0f) is not in a street", x, z); return y + 0.3f; }
static int zombie(float x, float z, int hunting) {
    int id = witness_ai_spawn_zombie(&local_state, x, street(x, z), z, t);
    if (hunting) witness_ai_force_zombie_mood(id, ZOMBIE_MOOD_HUNTING);
    return id;
}
static int person(unsigned who, float x, float z) {
    CitizenAvatar a; witness_ai_person(who, 0, &a);
    return witness_ai_spawn_person(&local_state, &a, x, street(x, z), z, 0, t);
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    begin(5, NULL);
    float P_ = (float)C.pitch; up_x = 0; up_z = P_ * 0.5f; alone(); tick();

    /* 1. the same person every time, and not the same as the next one */
    {
        CitizenAvatar a, b, c; int same = 0;
        for (unsigned k = 0; k < 300; k++) { witness_ai_person(k, 0, &a); witness_ai_person(k, 0, &b); witness_ai_person(k + 1, 0, &c); CHECK(citizen_avatar_equal(&a, &b), "who %u changed", k); same += citizen_avatar_equal(&a, &c); }
        CHECK(same == 0, "%d pairs of people look alike", same);
        for (int job = 1; job <= CITIZEN_JOB_SHOP; job++) { witness_ai_person(77, 0, &a); witness_ai_person(77, job, &b); CHECK(a.tone == b.tone && a.hair == b.hair && a.height_mm == b.height_mm && b.job == job, "job %d made somebody else of them", job); }
    }

    /* 2. a quiet one near: they go. Across the street from one that hunts: they go sooner. Nobody near: they live their lives */
    for (int hunting = 0; hunting < 2; hunting++) {
        int ran = 0, alive = 0; float got = 0;
        for (int k = 0; k < 8; k++) {
            alone();
            float z = P_ * 0.5f + 8.0f * (float)k - 30.0f, off = hunting ? 34.0f : 17.0f;
            int who = person((unsigned)k * 7u + 3u, 2.0f, z), zed = zombie(-2.0f, z - off, hunting);
            float x0 = P(who)->x, z0 = P(who)->z, far_ = 0;
            for (int f = 0; f < 60 * 5; f++) { tick(); ran += f == 40 && witness_ai_running(who); float d = hyp(P(who)->x, P(who)->z, P(zed)->x, P(zed)->z); if (P(who)->state != STATE_DEAD && d > far_) far_ = d; }
            alive += P(who)->state != STATE_DEAD; got += hyp(P(who)->x, P(who)->z, x0, z0) / 8.0f;
        }
        printf("people: a %s zombie %s: %d of 8 ran, %d lived, %.0f units on average\n", hunting ? "hunting" : "quiet", hunting ? "across the street" : "close by", ran, alive, got);
        CHECK(ran == 8, "%d of 8 ran", ran); CHECK(alive >= 6, "%d of 8 lived five seconds", alive); CHECK(got > 25.0f, "they got %.0f units away", got);
    }
    alone();
    { int who = person(5, 2.0f, P_ * 0.5f); for (int f = 0; f < 120; f++) tick(); CHECK(!witness_ai_running(who), "they run from nothing"); }

    /* 3. bitten to death: down, and up again where they fell, in their own clothes */
    {
        alone();
        int who = person(41, 2.0f, P_ * 0.5f), zed = zombie(0.0f, P_ * 0.5f - 3.0f, 1), up = 0; CitizenAvatar was = *witness_ai_looks(who); float x = 0, z = 0; unsigned fell = 0;
        zombies_on = 1;
        witness_ai_set_prey(zed, who, t + 60000u); P(who)->health = 16;
        for (int f = 0; f < 60 * 12 && !up; f++) {
            if (!fell) { P(who)->x = 2.0f; P(who)->z = P_ * 0.5f; }            /* (held there) */
            tick();
            if (!fell && P(who)->state == STATE_DEAD) { fell = t; x = P(who)->x; z = P(who)->z; }
            up = R.turned;
        }
        CHECK(fell != 0, "it never bit them"); CHECK(up == 1, "%d got up", up);
        CHECK(t - fell >= (unsigned)folk_turn_ms(0) && t - fell < (unsigned)folk_turn_ms(99) + 200u, "after %u ms", t - fell);
        int found = 0;
        for (int i = 1; i < MAX_CLIENTS; i++) if (P(i)->active && i != zed && witness_ai_role_for_player(i) == WITNESS_AI_ROLE_ZOMBIE && P(i)->state != STATE_DEAD && witness_ai_looks(i) && citizen_avatar_equal(witness_ai_looks(i), &was)) {
            found = 1; CHECK(hyp(P(i)->x, P(i)->z, x, z) < 3.0f, "%.1f from where they fell", hyp(P(i)->x, P(i)->z, x, z)); CHECK(R.z_down_ms[i] > t, "it is on its feet at once");
        }
        CHECK(found, "nobody in those clothes"); CHECK(R.citizens_killed == 0 && T.stars == 0, "that is not your doing");
    }

    /* 4. fares: one of the dead comes near, and they are in the street like anybody, running, as themselves */
    {
        int ran = 0, was_prey = 0, lived = 0, n = 12;
        for (int k = 0; k < n; k++) {
            alone(); zombies_on = 1;
            memset(&R.taxi, 0, sizeof R.taxi); R.taxi.rng = 77u + (unsigned)k * 13u; R.taxi.next_ms = 1000000; R.taxi.opened = 1;
            BigoFare *f = &R.taxi.fare[3];
            f->state = BIGO_FARE_WAITS; f->tier = 1; f->look = 100 + k * 31; f->street = 9; f->stand_x = f->x = 11.0f; f->stand_z = f->z = P_ * 0.5f; f->ring_x = 5.0f; f->ring_z = f->z; f->stand_y = f->y = street(f->x, f->z) - 0.3f;
            for (int q = 0; q < 40; q++) tick();
            CHECK(f->state == BIGO_FARE_WAITS, "they left for no reason"); if (f->state != BIGO_FARE_WAITS) continue;
            CitizenAvatar who; witness_ai_person((unsigned)f->look, 0, &who);
            int zed = zombie(4.0f, P_ * 0.5f - 24.0f, 0), id = 0; (void)zed;
            for (int q = 0; q < 60; q++) tick();
            for (int i = 1; i < MAX_CLIENTS; i++) if (P(i)->active && witness_ai_role_for_player(i) == WITNESS_AI_ROLE_CITIZEN && citizen_avatar_equal(witness_ai_looks(i), &who)) id = i;
            CHECK(f->state == BIGO_FARE_NONE && id, "the fare still waits (state %d, body %d)", f->state, id); if (!id) continue;
            ran += witness_ai_running(id); was_prey += witness_ai_zombie_has_prey(zed);
            for (int q = 0; q < 60 * 6; q++) tick();
            lived += P(id)->active && P(id)->state != STATE_DEAD;
        }
        printf("people: %d of %d fares ran, %d were what it came for, %d lived\n", ran, n, was_prey, lived);
        CHECK(ran == n, "%d of %d ran", ran, n); CHECK(was_prey >= n / 3 && lived >= n / 2, "%d were its prey, %d lived", was_prey, lived);
    }

    /* 5. left to itself, by day and by night: people come, some of them two by two; and the dead go for one now and then, and not all the time */
    for (int night = 0; night < 2; night++) {
        alone(); begin(11, night ? "minute 1300\nday 3\n" : NULL); zombies_on = 1; up_x = T.home_x; up_z = T.home_z;
        int seen = 0, pairs = 0, talks = 0, near_ = 0, frames = 0, hunted = 0, dead = 0, runs = 0;
        for (int f = 0; f < 60 * 180; f++) {
            tick();
            if (f % 30) continue;
            frames++;
            for (int i = 1; i < MAX_CLIENTS; i++) {
                if (!P(i)->active || P(i)->state == STATE_DEAD) continue;
                if (witness_ai_role_for_player(i) == WITNESS_AI_ROLE_ZOMBIE) { dead++; int q = witness_ai_zombie_prey(i); hunted += q > 0 && witness_ai_role_for_player(q) == WITNESS_AI_ROLE_CITIZEN; continue; }
                if (witness_ai_role_for_player(i) != WITNESS_AI_ROLE_CITIZEN) continue;
                seen++; runs += witness_ai_running(i); int b = witness_ai_buddy(i);
                if (b > i) { pairs++; near_ += hyp(P(i)->x, P(i)->z, P(b)->x, P(b)->z) < 12.0f; }
                talks += P(i)->anim_override == WITNESS_AI_ANIM_TALK;
            }
        }
        printf("people: three minutes by your house, %s: %.1f in the street (%.1f running), %.1f pairs (%d%% abreast), somebody talks %d%% of the time; %.1f of the dead, %.1f after somebody; %d turned, %d fares ran\n", night ? "by night" : "by day",
               (float)seen / (float)frames, (float)runs / (float)frames, (float)pairs / (float)frames, pairs ? near_ * 100 / pairs : 0, talks * 50 / frames, (float)dead / (float)frames, (float)hunted / (float)frames, R.turned, R.taxi.frights);
        if (!night) { CHECK(seen > frames, "nobody is out"); CHECK(pairs > 0 && near_ * 100 / (pairs ? pairs : 1) > 65, "they do not keep together: %d of %d", near_, pairs); CHECK(talks > 0, "nobody talks"); }
        else { CHECK(hunted > 0, "the dead want nobody"); CHECK(R.turned < 12, "%d turned in three minutes", R.turned); }
    }
    printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
