/* bigo_rig_test.c -- `make test-bigo-rig`: BIG RIG (bigo_rig.c), headless, in the real generated city.
 *   - one to a parking lot, asleep in the middle of the nearest one; none where there is no lot near;
 *   - he wakes when you come close, and when you shoot him from far off; he has the health PARENA says;
 *   - he never leaves his lot by more than the leash or stands on a building, whatever you do outside of it; when you have
 *     gone he goes home, kneels and mends;
 *   - a foot on the ground stays where it is; he is slower than you;
 *   - every attack hurts whoever stands still and misses whoever does the right thing: run from the foot, jump the ring,
 *     keep running from the gun or put a wall between, leave the place he leaps at;
 *   - what is under his feet is flat: zombies, yours, cars; a car driven into his foot;
 *   - you hit what you see: windscreen, body, and the gap between his legs;
 *   - an Ultimate that kills anything does not kill him; ice slows him;
 *   - when he falls he pays, once, and his lot is empty for the rest of the run. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "shield_packs.h"
#include "day_night_clock.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

int rig_hp(int); int rig_leash_m(void); int rig_wake_m(void); int rig_forget_m(void); int rig_hit_cap(void); int rig_packs(void); int rig_foot_damage(void);
int rig_stomp_damage(void); int rig_ring_damage(int); int rig_leap_damage(void); int rig_seek_m(void);

static ServerState S;
static BigoRun R;
static BigoCity C;
static CustomLevelData L;
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
typedef struct { float x, y, z, w, h, d; } TBox;
static TBox boxes[2];
static int map_cb(const void **b) { *b = boxes; return 2; }
static unsigned t;
static BigoRig *G = &R.rig;
#define H (&S.players[0])

/* a city that starts in a parking lot */
static unsigned lot_seed(void) {
    static unsigned found; BigoCity c;
    for (unsigned q = 1; !found && q < 500; q++) { bigo_city_init(&c, q); if (bigo_city_district_of(&c, 0, 0) == BIGO_DISTRICT_PARK) found = q; }
    return found;
}
static float dist(float ax, float az, float bx, float bz) { return sqrtf((ax - bx) * (ax - bx) + (az - bz) * (az - bz)); }
static float gy(float x, float z) { return bigo_city_ground_y(&C, x, z); }
static void stand(float x, float z) { H->x = x; H->z = z; H->y = gy(x, z); H->on_ground = 1; H->vx = H->vy = H->vz = 0; }

static void fresh(unsigned seed) {
    memset(&S, 0, sizeof S); memset(boxes, 0, sizeof boxes);
    S.game_mode = MODE_ZOMBIES;
    H->active = 1; H->state = STATE_ALIVE; H->health = 100; H->on_ground = 1; H->current_weapon = WPN_AR;
    day_night_clock_init(&S.story_clock, 7u, 10);
    witness_ai_reset(3u, 0);
    t += 100000u;
    bigo_city_init(&C, seed); bigo_city_build(&C, &L, 0, 0);
    bigo_run_start(&R, seed, t, 0, NULL);
    bigo_run_choose(&R, 0, t);
    R.part[BIGO_PART_LASER] = 0;
    stand(0, 0);
}
/* one tick; you are kept alive and nobody else is about */
static int g_hurt, g_mortal;
static int g_nan, g_out, g_slid, g_checked;
static float g_top;
static void tick(void) {
    static float fx[2], fz[2], rx, rz; static int was_state;
    t += 16; R.xp = 0;
    if (!g_mortal) { g_hurt += 100 - H->health; H->health = 100; H->state = STATE_ALIVE; R.hero_hp_last = 100; }
    int down0 = G->swing != 0 && G->act != BIGO_RIG_LEAP, down1 = G->swing != 1 && G->act != BIGO_RIG_LEAP;
    fx[0] = G->foot_x[0]; fx[1] = G->foot_x[1]; fz[0] = G->foot_z[0]; fz[1] = G->foot_z[1]; rx = G->x; rz = G->z; was_state = G->state;
    int sw = G->swing, act = G->act;
    while (R.phase == BIGO_PHASE_OFFER) bigo_run_choose(&R, 0, t);   /* a crate, a shrine */
    R.part[BIGO_PART_LASER] = R.part[BIGO_PART_RAIL] = R.part[BIGO_PART_CANNON] = R.part[BIGO_PART_CLONE_VAT] = 0;
    bigo_run_tick(&R, &S, &C, t);
    if (!g_mortal) { g_hurt += 100 - H->health; H->health = 100; H->state = STATE_ALIVE; R.hero_hp_last = 100; }
    if (G->state == BIGO_RIG_NONE || G->state != was_state) return;
    g_checked++;
    if (!(G->x == G->x) || !(G->foot_y[0] == G->foot_y[0]) || !(G->yaw == G->yaw) || fabsf(G->y) > 300.0f) g_nan++;
    if (act != BIGO_RIG_LEAP && G->act != BIGO_RIG_LEAP && sw == G->swing) {
        if (down0 && sw != 0 && dist(fx[0], fz[0], G->foot_x[0], G->foot_z[0]) > 0.001f) g_slid++;
        if (down1 && sw != 1 && dist(fx[1], fz[1], G->foot_x[1], G->foot_z[1]) > 0.001f) g_slid++;
    }
    float v = dist(rx, rz, G->x, G->z) / 0.016f;
    if (act != BIGO_RIG_LEAP && v > g_top) g_top = v;
    float x0, z0, x1, z1, lim = (float)rig_leash_m() + 0.1f;
    bigo_rig_lot(&C, G->cell_x, G->cell_z, &x0, &z0, &x1, &z1);
    if (G->x < x0 - lim || G->x > x1 + lim || G->z < z0 - lim || G->z > z1 + lim) g_out++;
}
static void run(unsigned ms) { for (unsigned e = t + ms; t < e; ) tick(); }
static void quiet(void) { for (int i = 1; i < MAX_CLIENTS; i++) if (i != G->slot && S.players[i].active) witness_ai_despawn_body(&S, i); }   /* the street's own people */
static void middle(float *x, float *z) { float x1, z1; bigo_rig_lot(&C, G->cell_x, G->cell_z, x, z, &x1, &z1); *x = (*x + x1) * 0.5f; *z = (*z + z1) * 0.5f; }
/* he is up, facing you `d` metres off, with everything ready but only `what` allowed */
static void face_off(float d, int what) {
    float mx, mz;
    fresh(lot_seed());
    run(1100);
    middle(&mx, &mz);
    stand(mx + d, mz); G->yaw = 90.0f;
    S.players[G->slot].health -= 1; run(16);
    run(2800);
    for (int k = 1; k < 4; k++) G->next_ms[k] = k == what ? t : t + 600000u;
    g_hurt = 0;
}

int main(void) {
    float mx, mz, x0, z0, x1, z1;
    witness_ai_set_map_hook(map_cb);

    printf("== one to a lot, asleep ==\n");
    fresh(lot_seed()); run(1100);
    CHECK(G->state == BIGO_RIG_ASLEEP && G->slot > 0, "a lot is right here: he is in it (%d)", G->state);
    middle(&mx, &mz);
    CHECK(dist(G->x, G->z, mx, mz) < 1.0f && G->crouch > 0.99f, "in the middle, on his knees");
    CHECK(bigo_run_target_kind(&S, G->slot) == 6 && S.players[G->slot].body_scale < 0.0f, "a body like the others, but his own shape");
    { BigoRigPose p; bigo_rig_pose(G, &p); CHECK(p.cab[1] - G->y < 28.0f && p.cab[1] - G->y > 14.0f, "kneeling he is half his height (%.0f)", p.cab[1] - G->y); }
    run(20000);
    CHECK(G->state == BIGO_RIG_ASLEEP, "nobody near: he sleeps");
    {   /* a city with no lot in reach */
        unsigned far_seed = 0; float lx, lz; BigoRig none; memset(&none, 0, sizeof none);
        for (unsigned q = 1; q < 200 && !far_seed; q++) { bigo_city_init(&C, q); if (!bigo_rig_nearest(&none, &C, 0, 0, (float)rig_seek_m() + 100.0f, &lx, &lz)) far_seed = q; }
        fresh(far_seed); run(3000);
        CHECK(far_seed && G->state == BIGO_RIG_NONE && !G->slot, "no lot near, no BIG RIG");
    }

    printf("== waking ==\n");
    fresh(lot_seed()); run(1100); middle(&mx, &mz);
    stand(mx + (float)rig_wake_m() + 6.0f, mz); run(500);
    CHECK(G->state == BIGO_RIG_ASLEEP, "not yet");
    stand(mx + (float)rig_wake_m() - 4.0f, mz); run(100);
    CHECK(G->state == BIGO_RIG_RISING && G->horn_ms, "close enough: the horn, and up he gets");
    CHECK(G->max_hp == rig_hp((int)((t - R.start_ms) / 1000u)) && S.players[G->slot].health == G->max_hp && G->max_hp >= 14000, "a ton of it (%d)", G->max_hp);
    run(3000);
    { BigoRigPose p; bigo_rig_pose(G, &p); CHECK(G->state == BIGO_RIG_FIGHT && p.cab[1] - G->y > 36.0f, "standing: his cab is %.0f up", p.cab[1] - G->y); }
    fresh(lot_seed()); run(1100);
    S.players[G->slot].health -= 20; run(48);
    CHECK(G->state == BIGO_RIG_RISING, "a shot from anywhere wakes him");

    printf("== his lot ==\n");
    g_nan = g_out = g_slid = g_checked = 0; g_top = 0;
    fresh(lot_seed()); run(1100); S.players[G->slot].health -= 1;
    bigo_rig_lot(&C, G->cell_x, G->cell_z, &x0, &z0, &x1, &z1);
    int on_roof = 0;
    for (int k = 0; k < 9000; k++) {   /* two and a half minutes round and round outside of it, sixty metres off */
        float u = fmodf((float)k * 0.016f * 50.0f, 4.0f * (x1 - x0 + 120.0f)), w = x1 - x0 + 120.0f;
        float x = u < w ? x0 - 60 + u : u < 2 * w ? x1 + 60 : u < 3 * w ? x1 + 60 - (u - 2 * w) : x0 - 60, z = u < w ? z0 - 60 : u < 2 * w ? z0 - 60 + u - w : u < 3 * w ? z1 + 60 : z1 + 60 - (u - 3 * w);
        stand(x, z); tick();
        if (k % 500 == 0) quiet();
        float y;
        for (int c = 0; c < 4; c++) { float px = G->x + (c & 1 ? 9.0f : -9.0f), pz = G->z + (c & 2 ? 9.0f : -9.0f);
            if (!bigo_city_street_y(&C, px, pz, &y) && bigo_city_district_of(&C, bigo_city_block_of(&C, px), bigo_city_block_of(&C, pz)) != BIGO_DISTRICT_PARK) on_roof++; }
    }
    CHECK(G->steps > 60, "he follows you round (%d steps)", G->steps);
    CHECK(!g_out && !on_roof, "and never leaves it (%d ticks out, %d on somebody's block)", g_out, on_roof);
    CHECK(!g_nan && !g_slid, "a foot on the ground stays there (%d slid of %d, %d nan)", g_slid, g_checked, g_nan);
    CHECK(g_top < 75.0f, "his top speed, at the top of a step, %.0f", g_top);
    { float ax = G->x, az = G->z, far_m = 0; int st = G->steps; unsigned from = t; G->next_ms[1] = G->next_ms[2] = t + 600000u;
      stand(x0 + 20.0f, z0 + 20.0f); if (dist(ax, az, H->x, H->z) < 200.0f) stand(x1 - 20.0f, z1 - 20.0f);
      ax = G->x; az = G->z; st = G->steps; from = t; run(8000); far_m = dist(ax, az, G->x, G->z) * 1000.0f / (float)(t - from);
      CHECK(far_m > 12.0f && far_m < 30.0f, "he walks %.0f metres a second (%d steps); you run 55", far_m, G->steps - st); }
    S.players[G->slot].health = G->max_hp / 2 + 900;
    run(200);
    stand(x1 + 420.0f, (z0 + z1) * 0.5f);
    run(5000);
    CHECK(G->state == BIGO_RIG_HOME, "you have gone: he goes home (%d)", G->state);
    run(45000); quiet();
    middle(&mx, &mz);
    CHECK(G->state == BIGO_RIG_KNEEL && dist(G->x, G->z, mx, mz) < 22.0f, "to the middle, and kneels (%d, %.0f off)", G->state, dist(G->x, G->z, mx, mz));
    run(40000);
    CHECK(G->hp == G->max_hp, "and is whole again (%d of %d)", G->hp, G->max_hp);
    stand(mx + 60.0f, mz); run(3200);
    CHECK(G->state == BIGO_RIG_FIGHT, "come back and he is up again");
    stand(x1 + (float)rig_forget_m() + 100.0f, mz); run(2000);
    CHECK((G->state == BIGO_RIG_NONE && !G->slot) || dist(G->x, G->z, mx, mz) > 100.0f, "far enough and he is forgotten, his seat free");

    printf("== the stomp ==\n");
    face_off(24.0f, BIGO_RIG_STOMP);
    run(1600);
    CHECK(G->stomps == 1 && g_hurt >= rig_stomp_damage(), "stand under it: %d", g_hurt);
    face_off(24.0f, BIGO_RIG_STOMP);
    for (int k = 0; k < 140; k++) { if (k > 45 && k < 75) stand(H->x, H->z + 0.8f); tick(); }   /* half a second's run, late */
    CHECK(G->stomps == 1 && g_hurt == rig_ring_damage(1), "run from the foot: only the ring (%d)", g_hurt);
    face_off(24.0f, BIGO_RIG_STOMP);
    for (int k = 0; k < 140; k++) {
        if (k > 45 && k < 75) stand(H->x, H->z + 0.8f);
        if (G->ring_ms) { H->y = gy(H->x, H->z) + 6.0f; H->on_ground = 0; }
        tick();
    }
    CHECK(G->stomps == 1 && g_hurt == 0, "and jump the ring: nothing (%d)", g_hurt);
    face_off(80.0f, BIGO_RIG_STOMP); G->next_ms[1] = t + 600000u; run(300);
    { int st = G->steps; run(3000); CHECK(G->steps > st && !G->stomps, "too far for it: he walks up to you"); }

    printf("== the gun ==\n");
    face_off(110.0f, BIGO_RIG_GUN);
    run(3800);
    CHECK(G->bursts > 20 && g_hurt > 40, "stand in it: %d from %d rounds", g_hurt, G->bursts);
    { int still = g_hurt;
      face_off(110.0f, BIGO_RIG_GUN);
      for (int k = 0; k < 240; k++) { float a = 90.0f + (float)k * 0.016f * 28.0f; stand(G->x + sinf(a * 0.0174533f) * 110.0f, G->z + cosf(a * 0.0174533f) * 110.0f); tick(); }   /* round him, at a run */
      CHECK(G->bursts > 20 && g_hurt < still / 4, "keep running: %d", g_hurt); }
    face_off(110.0f, BIGO_RIG_GUN);
    boxes[1] = (TBox){ H->x - 8.0f, H->y + 10.0f, H->z, 3.0f, 60.0f, 60.0f };
    G->next_ms[2] = t + 400u; run(300); g_hurt = 0;
    run(4000);
    CHECK(g_hurt == 0, "a wall stops it (%d; sees %d, %.0f off)", g_hurt, G->sees, dist(G->x, G->z, H->x, H->z));
    boxes[1] = (TBox){ 0 };

    printf("== mad: the leap ==\n");
    face_off(150.0f, BIGO_RIG_LEAP);
    run(1500);
    CHECK(!G->leaps && !G->mad, "whole, he does not");
    S.players[G->slot].health = G->max_hp * 48 / 100; run(900);
    CHECK(G->mad, "half of him gone: mad");
    G->next_ms[1] = G->next_ms[2] = t + 600000u; g_hurt = 0;
    run(3400);
    CHECK(G->leaps == 1 && g_hurt >= rig_leap_damage(), "stand there: %d", g_hurt);
    face_off(100.0f, BIGO_RIG_LEAP);
    S.players[G->slot].health = G->max_hp * 48 / 100; run(900); g_hurt = 0;
    { float px = H->x, pz = H->z, top = 0;
      for (int k = 0; k < 220; k++) {
          if (G->act == BIGO_RIG_LEAP && t - G->act_ms > 1000u) { if (dist(H->x, H->z, px, pz) < 60.0f) stand(H->x, H->z + 0.8f); if (G->ring_ms) { H->y = gy(H->x, H->z) + 6.0f; H->on_ground = 0; } }
          G->next_ms[1] = G->next_ms[2] = t + 600000u;
          int was = G->leaps;
          tick(); if (G->y > top) top = G->y;
          if (G->leaps > was) CHECK(dist(G->x, G->z, px, pz) < 14.0f, "and comes down where you were (%.0f off)", dist(G->x, G->z, px, pz));
      }
      CHECK(G->leaps == 1 && g_hurt == 0, "leave it and jump the ring: nothing (%d)", g_hurt);
      CHECK(top - gy(px, pz) > 45.0f, "he goes up (%.0f)", top - gy(px, pz));
    }
    {   /* you stand well outside: he comes down at the edge, not on somebody's roof */
        face_off(100.0f, BIGO_RIG_LEAP);
        bigo_rig_lot(&C, G->cell_x, G->cell_z, &x0, &z0, &x1, &z1);
        while (G->swing >= 0) tick();
        G->x = x1 - 60.0f; G->foot_x[0] = G->foot_x[1] = G->x; G->foot_z[0] = G->z + 7.5f; G->foot_z[1] = G->z - 7.5f;
        stand(x1 + 90.0f, G->z); g_out = 0;
        S.players[G->slot].health = G->max_hp * 48 / 100; run(4400);
        CHECK(G->leaps >= 1 && !g_out && G->x <= x1 + (float)rig_leash_m(), "a leap keeps to his lot too (%.0f past the edge)", G->x - x1);
    }

    printf("== under his feet ==\n");
    face_off(24.0f, BIGO_RIG_STOMP);
    {
        int z = witness_ai_spawn_zombie(&S, H->x + 1.0f, H->y, H->z + 1.0f, t), was = R.kills;
        bigo_run_raise(&R, BIGO_ALLY_BROOD, 0, H->x - 1.0f, H->y, H->z - 1.0f, t);
        BuggyState *b = &S.buggies[0];
        memset(b, 0, sizeof *b); b->active = 1; b->health = 300; b->occupant_player_id = -1; b->x = H->x + 4.0f; b->y = H->y + 1.0f; b->z = H->z; R.cars.mine[0] = 1;
        float hx = H->x, hz = H->z;
        for (int k = 0; k < 110; k++) { S.players[z].x = hx + 1.0f; S.players[z].z = hz + 1.0f; if (R.clones[0].active) { R.clones[0].x = hx - 1.0f; R.clones[0].z = hz - 1.0f; } tick(); if (G->stomps) break; }
        run(64);
        CHECK(G->stomps == 1 && (!S.players[z].active || S.players[z].state == STATE_DEAD || witness_ai_role_for_player(z) < 0), "a zombie under it is flat");
        CHECK(R.kills == was + 1, "you led it there: it counts (%d)", R.kills - was);
        CHECK(!R.clones[0].active, "so is one of yours");
        CHECK(b->health <= 0, "and a car (%d)", b->health);
    }
    face_off(60.0f, 0);
    {
        BuggyState *b = &S.buggies[0]; int hp = G->hp;
        run(400); while (G->swing >= 0) tick();
        memset(b, 0, sizeof *b); b->active = 1; b->health = 300; b->occupant_player_id = 0; b->x = G->foot_x[0]; b->z = G->foot_z[0] + 8.0f; b->y = G->foot_y[0] + 1.0f; b->vz = -1.0f; R.cars.mine[0] = 1; R.cars.pvx[0] = 0.0f; R.cars.pvz[0] = -1.0f;
        H->in_vehicle = 1;
        hp = S.players[G->slot].health; tick();
        CHECK(S.players[G->slot].health < hp - 300 && b->health < 300 && b->health > 0 && b->vz > 0.0f, "a car into his foot: %d off him, %d off her", hp - S.players[G->slot].health, 300 - b->health);
        H->in_vehicle = 0;
    }
    face_off(60.0f, 0);
    { stand(G->foot_x[1] + 0.5f, G->foot_z[1]); if (G->swing < 0) { tick(); CHECK(dist(H->x, H->z, G->foot_x[1], G->foot_z[1]) > 5.5f, "his feet are solid (%.1f)", dist(H->x, H->z, G->foot_x[1], G->foot_z[1])); } }

    printf("== you hit what you see ==\n");
    face_off(60.0f, 0);
    {
        BigoRigPose p; float at = 0, ox = G->x + 80.0f * sinf(G->yaw * 0.0174533f), oz = G->z + 80.0f * cosf(G->yaw * 0.0174533f), oy = G->y + 3.0f;
        for (int i = 0; i < 2; i++) { G->foot_x[i] = G->x - cosf(G->yaw * 0.0174533f) * (i ? 7.5f : -7.5f); G->foot_z[i] = G->z + sinf(G->yaw * 0.0174533f) * (i ? 7.5f : -7.5f); G->foot_y[i] = G->y; }
        G->twist = 0; bigo_rig_pose(G, &p);
#define AIM(X, Y, Z) ({ float dx = (X) - ox, dy = (Y) - oy, dz = (Z) - oz, l = sqrtf(dx * dx + dy * dy + dz * dz); bigo_rig_ray(G, ox, oy, oz, dx / l, dy / l, dz / l, 400.0f, &at); })
        float s1 = sinf(p.top_yaw * 0.0174533f), c1 = cosf(p.top_yaw * 0.0174533f);
        CHECK(AIM(p.cab[0] + s1 * 7.0f, p.cab[1] + 2.6f, p.cab[2] + c1 * 7.0f) == 2 && at > 60.0f && at < 100.0f, "his windscreen, %.0f off", at);
        CHECK(AIM(p.chest[0], p.chest[1], p.chest[2]) == 1, "his chest");
        CHECK(AIM(p.knee[0][0], p.knee[0][1], p.knee[0][2]) == 1 && AIM(p.ankle[1][0], p.ankle[1][1], p.ankle[1][2]) == 1, "his legs");
        CHECK(AIM(p.muzzle[0], p.muzzle[1], p.muzzle[2]) == 1, "his gun");
        CHECK(AIM(G->x, G->y + 6.0f, G->z) == 0, "not the gap between his legs");
        CHECK(AIM(G->x + 40.0f * c1, G->y + 20.0f, G->z - 40.0f * s1) == 0 && AIM(G->x, G->y + 90.0f, G->z) == 0, "not the air beside or over him");
        CHECK(bigo_rig_ray(G, ox, oy, oz, 0, 0, 1, 10.0f, &at) == 0, "nor further than a shot goes");
        CHECK(bigo_rig_splash(G, G->foot_x[0], G->foot_y[0] + 1.0f, G->foot_z[0], 18.0f, 130) > 100 && bigo_rig_splash(G, G->x + 60.0f, G->y, G->z, 18.0f, 130) == 0, "a rocket at his foot; not one across the street");
    }

    printf("== the big ones ==\n");
    face_off(60.0f, 0);
    { int hp = S.players[G->slot].health; bigo_run_hit(&R, &S, G->slot, 9999, t); CHECK(hp - S.players[G->slot].health == rig_hit_cap(), "what kills anything takes %d of him", hp - S.players[G->slot].health); }
    face_off(150.0f, 0);
    { float ax = G->x, az = G->z, a, b;
      run(4000); a = dist(ax, az, G->x, G->z);
      face_off(150.0f, 0); ax = G->x; az = G->z;
      R.freeze_until_ms = t + 4000u; R.frozen[G->slot] = 1; R.frozen_x[G->slot] = G->x; R.frozen_z[G->slot] = G->z; run(4000); b = dist(ax, az, G->x, G->z);
      CHECK(b > 5.0f && b < a * 0.6f, "ice slows him: %.0f metres, not %.0f", b, a); }

    printf("== down ==\n");
    face_off(60.0f, 0);
    {
        int kills = R.kills, slot = G->slot, xp0;
        R.flow = 0; xp0 = R.level;
        S.players[slot].health = 0; S.players[slot].state = STATE_DEAD;
        t += 16; bigo_run_tick(&R, &S, &C, t);
        CHECK(G->state == BIGO_RIG_DOWN && !G->slot && !S.players[slot].active, "down, and his seat is free");
        CHECK(R.kills == kills + 1 && R.phase == BIGO_PHASE_PLAY && R.level == xp0, "nobody stops the world while he falls");
        while (!G->paid && t - G->dead_ms < 6000u) { t += 16; R.hero_hp_last = H->health = 100; bigo_run_tick(&R, &S, &C, t); }
        CHECK(R.kills >= kills + 1 && R.flow == 300 && R.level >= xp0 + 2, "he pays: flow %d, %d levels", R.flow, R.level - xp0);
        CHECK(R.phase == BIGO_PHASE_OFFER && R.offer_powers && R.offer_from == 3, "and a choice of powers");
        CHECK(R.launcher_drop.strain == 1, "and the launcher");
        int packs = 0; for (int k = 0; k < SHIELD_PACK_MAX; k++) packs += shield_packs_get(k)->active;
        CHECK(packs == rig_packs(), "and %d shield packs", packs);
        int cx = G->cell_x, cz = G->cell_z; g_nan = 0;
        for (int k = 0; k < 4000; k++) { tick(); if (k % 300 == 0) quiet(); }
        CHECK(!g_nan && G->killed == 1 && G->state != BIGO_RIG_DOWN, "his wreck lies there a minute (%d)", G->state);
        run(5000);
        CHECK(G->state == BIGO_RIG_NONE || G->cell_x != cx || G->cell_z != cz, "and the lot stays empty: if there is one, it is another lot's");
        for (int k = 0; k < 8 && R.phase != BIGO_PHASE_DEAD; k++) {   /* a card still to choose may heal; and BORROWED TIME needs more than 1 to lend on */
            R.max_hp = 1; H->health = 0; H->state = STATE_DEAD; g_mortal = 1; tick(); g_mortal = 0; }
        CHECK(R.phase == BIGO_PHASE_DEAD && R.score >= 2500, "it is in the score (%d)", R.score);
    }
    printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
