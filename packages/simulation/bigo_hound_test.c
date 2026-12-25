/* bigo_hound_test.c -- `make test-bigo-hounds`: The Men's robot dogs (bigo_hound.c, PARENA bigo_hound_rules) as the game runs them: real
 * policies, real servos, the real city, headless.
 *   - they come with The Men, so many and no more; they find you, leap, bite, hang on and let go;
 *   - they stand on the ground, stay out of the walls and out of the sea, and end in no broken number;
 *   - a shot meets the bone it is drawn on; a hit shoves, a shot leg loses its servos, on their backs they get up again, dead they lie there;
 *   - STORY: the nose finds you where The Men's eyes do not, and water takes your scent. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_isles.h"
#include "../world/bigo_water.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int hound_squad(int, int); int hound_most(void); int hound_hp(int); int hound_nose_u(int); int hound_act(int, int, int, int, int, int); int hound_pace(int, int); int hound_leg_left(int); int hound_guards(void);
int hound_leap_bite(int); int hound_bite(int); int hound_wreck_ms(void); int hound_far_u(void);

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d ", "bigo_hound_test.c", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static CustomLevelData L; static BigoRun R; static BigoCity C; static unsigned T = 1000;
static PlayerState *hero(void) { return &local_state.players[0]; }
static void hurt_hook(ServerState *s, int slot, int amount, unsigned now) { (void)now; s->players[slot].health -= amount; if (s->players[slot].health <= 0) { s->players[slot].health = 0; s->players[slot].state = STATE_DEAD; } }
static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_stand_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { return bigo_city_route(&C, fx, fy, fz, tx, hero()->y, tz, wx, wz); }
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
static void flat(void) {
    static float x[2] = { 0, 0 }, y[2] = { -5, -5 }, z[2] = { 0, 900 }, w[2] = { 1600, 4 }, h[2] = { 10, 4 }, d[2] = { 1600, 4 }, c[2] = { 1, 1 }; static int m[2];
    memset(&C, 0, sizeof C); phys_set_custom_level(x, y, z, w, h, d, c, c, c, m, 2, 1, 40); phys_set_scene(SCENE_CUSTOM_LEVEL);
}
/* kind -1: a flat world */
static void fresh(int kind, unsigned seed) {
    T += 200000u; srand(7);
    local_init_match(1, MODE_ZOMBIES);
    if (kind >= 0) { bigo_city_init_kind(&C, seed, kind); bigo_city_build_at(&C, &L, 0, 104.0f); load(); } else flat();
    g_level_no_auto_traffic = 1; for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    PlayerState *h = hero(); local_state.scene_id = h->scene_id = SCENE_CUSTOM_LEVEL; h->in_vehicle = 0; h->vehicle_type = VEH_NONE; local_state.story_phase = STORY_PHASE_PLAYING;
    phys_respawn(h, T);
    witness_ai_reset(5u, T); witness_ai_set_map_hook(map_cb); if (kind >= 0) { witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb); }
    bigo_run_start(&R, seed, T, 0, hurt_hook); bigo_run_choose(&R, 0, T); memset(R.have, 0, sizeof R.have);
    h->x = h->z = h->y = 0; h->vx = h->vy = h->vz = 0; h->health = 100; h->shield = 0; h->state = STATE_ALIVE; h->active = 1;
    if (kind >= 0) { float y; h->z = 104.0f; while (!bigo_city_street_y(&C, h->x, h->z, &y) && h->x < 400) h->x += 4.0f; h->y = bigo_city_ground_y(&C, h->x, h->z); }
    R.last_tick_ms = T;
}
/* the dogs alone: nobody walks the hero, no zombies, no Men */
static void tick(int n) { for (; n > 0; n--) { T += 16; R.now_ms = T; bigo_hounds_tick(&R, &local_state, C.built ? &C : NULL, T, 0.016f); } }
static BigoHound *one(float x, float z, float yaw) { if (!bigo_hound_debug(&R, &local_state, C.built ? &C : NULL, x, z, yaw, T)) return NULL; BigoHound *best = NULL; for (int k = 0; k < BIGO_HOUNDS_MAX; k++) { BigoHound *d = &R.hounds.dog[k]; if (d->state == BIGO_HOUND_LIVE && (!best || d->came_ms >= best->came_ms)) best = d; } return best; }
static float gap(const BigoHound *d) { float dx = d->at.x - hero()->x, dz = d->at.z - hero()->z; return sqrtf(dx * dx + dz * dz); }
static int sound(const BigoHound *d) { int ok = isfinite(d->at.x) && isfinite(d->at.y) && isfinite(d->at.z) && isfinite(d->at.qw); for (int j = 0; j < 12; j++) ok &= isfinite(d->at.q[j]) && fabsf(d->at.q[j]) < 6.0f; return ok; }

int main(void) {
    printf("== rules ==\n");
    int most = 0; for (int l = 0; l <= 5; l++) { CHECK(hound_squad(l, 1) <= hound_squad(l, 0) && hound_squad(l, 0) <= hound_most(), "level %d", l); if (l) CHECK(hound_squad(l, 0) >= most && hound_hp(l) > 100, "more as it goes on"); most = hound_squad(l, 0); }
    CHECK(hound_most() <= BIGO_HOUNDS_MAX && hound_squad(0, 0) == 0 && hound_squad(1, 0) == 1 && hound_squad(1, 1) == 0, "one with the first squad in ARCADE, none with the first star");
    CHECK(hound_act(2, 1, 0, 0, 0, 0) == BIGO_HOUND_HUNT && hound_act(2, 1, 0, 1, 0, 0) == BIGO_HOUND_CIRCLE && hound_act(2, 0, 3000, 0, 0, 0) == BIGO_HOUND_SCENT && hound_act(2, 1, 0, 0, 1, 0) == BIGO_HOUND_SHORE && hound_act(0, 0, 50000, 0, 0, 0) == BIGO_HOUND_HOME && hound_act(0, 0, 50000, 0, 0, 1) == BIGO_HOUND_PATROL, "what it does");
    CHECK(hound_leg_left(0) == 100 && hound_leg_left(500) == 25 && hound_nose_u(0) > hound_nose_u(1) && hound_nose_u(2) == 0, "legs and noses");
    for (int a = 0; a < 6; a++) for (int d = 0; d < 200; d += 9) CHECK(hound_pace(a, d) >= 0 && hound_pace(a, d) <= 600, "the maker's top speed is 6 m/s");

    CHECK(bigo_hounds_ready(), "the robot, its clips and its three policies are in assets/goldenband/robot_dog");
    if (!bigo_hounds_ready()) { printf("%d checks, %d failures\n", checks, fails); return 1; }

    printf("== it finds you ==\n");
    for (int t = 0; t < 6; t++) {
        fresh(-1, 7u + (unsigned)t); R.men_level = 3;
        float a = (float)t * 1.05f; BigoHound *d = one(sinf(a) * 60.0f, cosf(a) * 60.0f, (float)(t * 97 % 360));
        CHECK(d != NULL, "one is put down"); if (!d) continue;
        int hp = hero()->health, near = -1; for (int i = 0; i < 700; i++) { tick(1); if (near < 0 && gap(d) < 8.0f) near = i; hero()->state = STATE_ALIVE; if (hero()->health < 30) hero()->health = 100; CHECK(sound(d), "a broken number"); if (!sound(d)) break; }
        CHECK(near > 0 && near < 420, "trial %d: 60 off, at your heels after %.1f s", t, (double)near * 0.016);
        CHECK(d->bites > 0, "trial %d: and bites (%d bites, %d leaps, %d falls, health %d)", t, d->bites, d->leaps, d->falls, hp);
        CHECK(d->state == BIGO_HOUND_LIVE && d->steps > 60 && d->barks > 1, "%d footfalls, %d barks", d->steps, d->barks);
    }
    {   /* a leap that lands has you by the leg, and lets go */
        fresh(-1, 5); R.men_level = 2; int held = 0, leapt = 0, dogs = 0;
        for (int k = 0; k < 3; k++) dogs += one(-12.0f + 12.0f * (float)k, 34.0f, 180.0f) != NULL;
        for (int i = 0; i < 1200; i++) { tick(1); hero()->state = STATE_ALIVE; if (hero()->health < 40) hero()->health = 100; if (bigo_hound_grip(&R, T) < 0.9f) held++; }
        for (int k = 0; k < BIGO_HOUNDS_MAX; k++) leapt += R.hounds.dog[k].leaps;
        CHECK(dogs == 3 && leapt >= 3 && held > 30 && held < 900, "%d leaps, by the leg for %.1f s of 19", leapt, (double)held * 0.016);
        tick(60); int was = held; (void)was;
        CHECK(R.hound_hit_ms > 0, "and what bit you is known");
    }
    printf("== a real city ==\n");
    for (int kind = 0; kind < BIGO_KINDS; kind += 2) {
        fresh(kind, 1000u + (unsigned)kind); R.men_level = 4; int put = 0, in = 0, under = 0, wet = 0, n = 0; float far_ = 0;
        for (int k = 0; k < 4; k++) { float x, y, z; for (int t = 0; t < 60; t++) { float a = (float)(k * 90 + t * 17) * 0.0174533f; x = hero()->x + sinf(a) * 46.0f; z = hero()->z + cosf(a) * 46.0f; if (bigo_city_street_y(&C, x, z, &y)) { put += one(x, z, (float)(t * 40)) != NULL; break; } } }
        for (int i = 0; i < 900; i++) {
            tick(1); hero()->state = STATE_ALIVE; if (hero()->health < 40) hero()->health = 100;
            if (i < 420) { hero()->x += sinf((float)i * 0.004f) * 0.25f; hero()->z += cosf((float)i * 0.004f) * 0.25f; } hero()->y = bigo_city_ground_y(&C, hero()->x, hero()->z);
            for (int k = 0; k < BIGO_HOUNDS_MAX; k++) {
                const BigoHound *d = &R.hounds.dog[k]; if (d->state != BIGO_HOUND_LIVE) continue;
                n++; float x = d->at.x, z = d->at.z, nx, nz; if (witness_ai_push_out(&x, d->ground_y, &z, 0.35f, 2.5f, &nx, &nz)) in++;
                float g = bigo_city_ground_y(&C, d->at.x, d->at.z); if (d->at.y < g - 0.2f) under++; if (d->at.y > g + 12.0f) under++;
                if (!bigo_sea_dry(&C, d->at.x, d->at.z)) wet++;
                if (!sound(d)) { CHECK(0, "city %d: a broken number", kind); i = 900; break; }
            }
        }
        for (int k = 0; k < BIGO_HOUNDS_MAX; k++) if (R.hounds.dog[k].state == BIGO_HOUND_LIVE) far_ += gap(&R.hounds.dog[k]) < 60.0f;
        if (far_ < 2) for (int k = 0; k < BIGO_HOUNDS_MAX; k++) { BigoHound *d = &R.hounds.dog[k]; printf("  city %d: dog %d state %d act %d skill %d at %.0f %.0f, %.0f off, going %.1f, falls %d\n", kind, k, d->state, d->act, d->body.skill, d->at.x, d->at.z, gap(d), gquad_speed(&d->body), d->falls); }
        CHECK(put == 4, "city %d: four put down (%d)", kind, put);
        CHECK(in * 100 <= n, "city %d: out of the walls (%d of %d ticks in one)", kind, in, n);
        CHECK(under * 200 <= n && wet == 0, "city %d: on the ground (%d of %d not), out of the sea (%d)", kind, under, n, wet);
        CHECK(far_ >= 2, "city %d: %.0f of them have found their way to you", kind, far_);
    }
    printf("== what you do to it ==\n");
    {   /* a ray from the side, up and down it and along it: legs, trunk, head */
        fresh(-1, 9); BigoHound *d = one(0, 20, 90.0f); int seen[8] = { 0 }, miss = 0; if (!d) return 1;
        d->drilled = 1; tick(60);
        for (float x = -6; x <= 6; x += 0.1f) for (float y = 0; y <= 6; y += 0.1f) { float at = 0; int p = bigo_hound_ray(d, d->at.x + x, y, d->at.z - 25.0f, 0, 0, 1, 100.0f, &at); seen[p]++; if (p && (at < 20.0f || at > 28.0f)) miss++; }
        CHECK(seen[1] > 150 && seen[2] > 20 && seen[3] > 40 && seen[5] > 40 && seen[3] > seen[4] && seen[5] > seen[6] && miss == 0, "trunk %d, head %d, its left legs %d %d, behind them %d %d", seen[1], seen[2], seen[3], seen[5], seen[4], seen[6]);
        CHECK(!bigo_hound_ray(d, d->at.x, 12.0f, d->at.z - 25.0f, 0, 0, 1, 100.0f, NULL) && !bigo_hound_ray(d, d->at.x, 2.0f, d->at.z - 25.0f, 0, 0, -1, 100.0f, NULL), "over it and behind you: nothing");
        /* a leg */
        PlayerState *p = &local_state.players[d->slot]; int hp = p->health;
        for (int i = 0; i < 3; i++) { d->hit_part = 2; bigo_run_hit(&R, &local_state, d->slot, 40, T); tick(20); }
        CHECK(d->leg_left[0] < 40 && d->leg_left[1] == 100 && p->health <= hp - 81 && p->health > 0, "three rounds in the front left: %d%% of its torque left, health %d of %d", d->leg_left[0], p->health, hp);
        CHECK(d->model[16 + 18] < 0.45f * 164.0f && d->model[16 + 96 + 18] > 150.0f, "and it is the servos of that leg");
    }
    {   /* a blow puts it down; it gets up again; belly up it takes more */
        int up = 0, down = 0; float took = 0;
        for (int t = 0; t < 8; t++) {
            fresh(-1, 20u + (unsigned)t); BigoHound *d = one(0, 20, 0); d->drilled = 1; tick(60);
            const double J[3] = { 60.0 * sin(t), 340.0, 150 }, at[3] = { d->body.s[0], d->body.s[1], d->body.s[2] + 0.35 }; gquad_shove(NULL, &d->body, J, at);
            int fell = 0, i = 0; for (; i < 700; i++) { tick(1); if (d->skill == GQUAD_RISE) fell = 1; if (fell && d->skill == GQUAD_GO) break; }
            down += fell; if (fell && i < 700) { up++; took += (float)i * 0.016f; }
        }
        CHECK(down >= 6 && up == down, "knocked over %d times of 8, up again %d, in %.1f s", down, up, (double)(up ? took / (float)up : 0));
        fresh(-1, 31); BigoHound *d = one(0, 20, 0); d->drilled = 1; tick(30); gquad_rise(&d->body); d->body.up = -0.9; PlayerState *p = &local_state.players[d->slot]; int hp = p->health; p->health -= 20; tick(1);
        CHECK(hp - p->health > 28, "on its back 20 is %d", hp - p->health);
    }
    {   /* dead: a kill, a wreck, no slot, then nothing */
        fresh(-1, 12); R.men_level = 2; BigoHound *d = one(0, 14, 180); tick(30); int slot = d->slot, k = R.kills;
        CHECK(bigo_run_target_kind(&local_state, slot) == 8 && witness_ai_role_for_player(slot) == WITNESS_AI_ROLE_HOUND && bigo_hound_of(&R.hounds, slot) == d, "a body like any other");
        for (int i = 0; i < 9 && d->state == BIGO_HOUND_LIVE; i++) { bigo_run_hit(&R, &local_state, slot, 60, T); tick(1); }
        CHECK(d->state == BIGO_HOUND_WRECK && d->slot == 0 && R.kills == k + 1 && R.hounds.killed == 1 && !local_state.players[slot].active, "a wreck, and one kill (%d)", R.kills - k);
        tick(230); CHECK(d->at.y - d->ground_y < 2.2f && sound(d), "it lies there (%.2f over the ground)", (double)(d->at.y - d->ground_y));
        float x = d->at.x, z = d->at.z; tick(300); CHECK(d->at.x == x && d->at.z == z, "and does not stir");
        tick(hound_wreck_ms() / 16); CHECK(d->state == BIGO_HOUND_NONE, "cleared away");
    }
    printf("== with The Men ==\n");
    {
        fresh(-1, 40); R.men_level = 3; R.men_squads = 1; tick(1200);
        CHECK(R.hounds.came == hound_squad(3, 0) && bigo_hounds_alive(&R.hounds) == R.hounds.came, "a squad brings %d (%d)", hound_squad(3, 0), R.hounds.came);
        hero()->health = 100; hero()->state = STATE_ALIVE; tick(600); CHECK(R.hounds.came == hound_squad(3, 0), "and no more until the next");
        for (int k = 0; k < BIGO_HOUNDS_MAX; k++) if (R.hounds.dog[k].slot) { local_state.players[R.hounds.dog[k].slot].health = 0; break; }
        tick(5); R.men_squads = 2; tick(900); CHECK(bigo_hounds_alive(&R.hounds) == hound_squad(3, 0), "which makes up for the dead");
        hero()->x += 1000.0f; tick(1); CHECK(bigo_hounds_alive(&R.hounds) == 0 && R.hounds.due > 0, "left behind, they are somewhere else");
        bigo_hounds_clear(&R, &local_state); CHECK(R.hounds.due == 0, "cleared");
        int left = 0; for (int i = 1; i < MAX_CLIENTS; i++) left += witness_ai_role_for_player(i) == WITNESS_AI_ROLE_HOUND; CHECK(left == 0, "no slots left over (%d)", left);
    }
    printf("== a nose ==\n");
    {
        fresh(0, 18520); R.story.on = 1; R.story.stars = 2; R.story.blind = 1; R.men_level = 2; R.men_squads = R.hounds.squads_seen = 3;
        BigoHound *d = one(hero()->x + 30, hero()->z, 0); tick(3); CHECK(d && R.hounds.scent == 1 && d->act == BIGO_HOUND_HUNT, "they have lost you; it has not");
        R.sea.swims = 1; tick(3); CHECK(R.hounds.scent == 0, "swimming you have no scent"); R.sea.swims = 0;
        hero()->x += 90; tick(5); CHECK(R.hounds.scent == 0 && d->act == BIGO_HOUND_SCENT, "out of its reach it goes where you were");
        tick(700); CHECK(bigo_hounds_alive(&R.hounds) == 1, "and looks for you");
        R.story.stars = 0; R.men_level = 0; hero()->x += 60; tick(3000); CHECK(bigo_hounds_alive(&R.hounds) == 0, "nobody is after you any more: it goes home");
    }
    printf("bigo_hound_test: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
