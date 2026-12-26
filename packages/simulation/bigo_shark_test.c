/* bigo_shark_test.c -- `make test-bigo-shark`: the tigersharks (bigo_shark.c, PARENA bigo_shark_rules) as the game runs them, headless.
 *   - the first scientist of a run comes alone, the second brings one, and every other after him; it stands between you and him, comes for you, goes back, and when he is
 *     dead nobody holds it;
 *   - on its feet: the bite, the claws, and the kick, which comes down where the ring was, when it said, and not on you if you are gone from there;
 *   - its gills are soft, its back is not; enough at once and it reels;
 *   - in the sea: the fin first, round you, then under, then up at you; a slow boat it rams, a fast one it does not catch; it comes up the beach after you and goes back;
 *   - never in a wall, under the street, or up on the land without its feet; and what this file believes about the thirteen clips is true of the clips. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "bigo_rivals.h"
#include "witness_ai.h"
#include "cover.h"
#include "../goldenband/gband.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_water.h"
#include "../world/bigo_isles.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int shark_clip_ms(int); int shark_most(void); int shark_guards(void); int shark_with(int); int shark_tired_pct(void); int shark_hp(int, int); int shark_pace(int, int, int); int shark_turn(int); int shark_move(int, int, int, int, int); int shark_kick_dmg(int); int shark_kick_ms(int, int);
int shark_rest_ms(int, int); int shark_part_pct(int); int shark_reel_at(void); int shark_sea_first_ms(int); int shark_sea_circle_u(int, int); int shark_sea_circle_ms(int); int shark_sea_dive_ms(void); int shark_swim_pace(int); int shark_beach_u(void); int shark_lose_u(void);
int shark_bite_dmg(void); int shark_claw_dmg(void); int shark_sea_bite(void); int shark_boat_slow_pct(void); int water_boat_top_mu(void);

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
static int fails, checks, say;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d ", "bigo_shark_test.c", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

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
    static int begun = 0; if (!begun) { local_init_match(1, MODE_ZOMBIES); begun = 1; }
    memset(local_state.players + 1, 0, sizeof local_state.players[0] * (MAX_CLIENTS - 1));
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
#define H (R.sharks)
static float gap(const BigoShark *d) { return hypotf(d->x - hero()->x, d->z - hero()->z); }
static float turned(float a) { while (a > 180) a -= 360; while (a < -180) a += 360; return a; }
static int sound(const BigoShark *d) { return isfinite(d->x) && isfinite(d->y) && isfinite(d->z) && isfinite(d->yaw) && isfinite(d->t) && isfinite(d->pitch) && d->clip >= 0 && d->clip < SHARK_CLIPS && d->t >= 0 && d->t * 1000.0f <= (float)shark_clip_ms(d->clip) + 1.0f && d->phase >= 0 && d->phase <= 360.5f && d->mix >= 0 && d->mix <= 1; }
static int in_wall(const BigoShark *d) { for (int i = 1; i < map_count; i++) { Box b = map_geo[i]; if (phys_box_orient(i)) continue; if (fabsf(d->x - b.x) < b.w * 0.5f - 0.3f && fabsf(d->z - b.z) < b.d * 0.5f - 0.3f && d->y + 2.4f < b.y + b.h * 0.5f && d->y + 5.0f > b.y - b.h * 0.5f) return i; } return 0; }
static float water(float x, float z) { return R.sea.on ? bigo_sea_y(&R.sea, &C, x, z) : -1e9f; }
static struct { int hurt, hits, bad, wall, under, ashore, dry; float top; } W;
static void tick(int n) {
    for (; n > 0; n--) {
        T += 16; R.now_ms = T; PlayerState *h = hero(); int hp = h->health + h->shield; if (R.sea.on) R.sea.sec += 0.016;
        bigo_sharks_tick(&R, &local_state, C.built ? &C : NULL, T, 0.016f); int lost = hp - h->health - h->shield; if (lost > 0) { W.hurt += lost; W.hits++; } h->vx = h->vz = h->vy = 0;
        for (int k = 0; k < BIGO_SHARKS_MAX; k++) {
            const BigoShark *d = &H.one[k]; if (!d->state) continue; W.bad += !sound(d); if (!sound(d) && say) printf("    unsound: move %d clip %d t %.3f phase %.1f mix %.2f\n", d->move, d->clip, d->t, d->phase, d->mix); if (d->state != BIGO_SHARK_LIVE) continue;
            if (d->v > W.top) W.top = d->v;
            if (d->move == SHARK_FEET) { int w = in_wall(d); W.wall += w != 0; if (w && say) { printf("    in a wall: at %.1f %.1f %.1f, box %d\n", d->x, d->y, d->z, w); say--; } }
            if (C.built && d->move != SHARK_SWIMS && d->y < bigo_city_ground_y(&C, d->x, d->z) - 1.2f) { W.under++; if (say) { printf("    under: move %d act %d at %.1f %.1f %.1f, ground %.1f\n", d->move, d->act, d->x, d->y, d->z, bigo_city_ground_y(&C, d->x, d->z)); say--; } }
            if (d->move == SHARK_SWIMS && water(d->x, d->z) - bigo_city_ground_y(&C, d->x, d->z) < 2.0f) W.ashore++;
        }
    }
}
static void untouched(int on) { hero()->health = 100; hero()->shield = on ? 1000000 : 0; }
static BigoShark *one(float x, float z, float yaw, int sea, int seat) { int slot = bigo_shark_put(&R, &local_state, C.built ? &C : NULL, x, z, yaw, sea, seat, T); return bigo_shark_of(&H, slot); }
static void shot(BigoShark *d, int part, int amount) { d->hit_part = part; local_state.players[d->slot].health -= amount; }
static int bot(const BigoRivalView *v, BigoRivalAction *out, void *user) { (void)v; (void)out; (void)user; return 0; }
static int scientist(int seat, float x, float z) { bigo_rivals_set_policy(seat, bot, NULL); float y = C.built ? bigo_city_ground_y(&C, x, z) : 0; int slot = bigo_rival_spawn_at(&R, &local_state, seat, 1, x, y, z, T); for (int i = 1; i < MAX_CLIENTS; i++) if (local_state.players[i].active && i != slot && witness_ai_role_for_player(i) == WITNESS_AI_ROLE_ZOMBIE) witness_ai_despawn_body(&local_state, i); return slot; }
static BigoShark *living(int sea) { for (int k = 0; k < BIGO_SHARKS_MAX; k++) if (H.one[k].state == BIGO_SHARK_LIVE && H.one[k].sea == sea) return &H.one[k]; return NULL; }

static void rules(void) {
    printf("== rules ==\n");
    CHECK(shark_most() <= BIGO_SHARKS_MAX && shark_most() <= WITNESS_AI_SHARKS_MAX && shark_guards() < shark_most(), "room for them, and for the sea's");
    for (int n = 0; n < 12; n++) CHECK(shark_hp(n, 0) >= 1000 && shark_hp(n, 0) <= 2500 && shark_rest_ms(n, 0) >= 700 && shark_rest_ms(n, 1) < shark_rest_ms(n, 0), "number %d", n);
    CHECK(shark_pace(SHARK_CHARGE, 40, 0) > 57 && shark_pace(SHARK_CHARGE, 40, 0) * shark_tired_pct() / 100 < 42 && shark_pace(SHARK_CHARGE, 40, 1) > shark_pace(SHARK_CHARGE, 40, 0), "faster than you, until it is out of breath"); CHECK(!shark_with(1) && shark_with(2) && !shark_with(3) && shark_with(4), "every other one");
    CHECK(shark_swim_pace(0) > 25 && shark_swim_pace(5) < water_boat_top_mu() * 625 / 10000, "in the water it is faster than you and slower than a boat flat out");
    int seen[5] = { 0 }; for (int m = 0; m < 6000; m += 50) for (int roll = 0; roll < 100; roll += 7) for (int k = 0; k < 2; k++) { int a = shark_move(m, 10, 0, roll, k); CHECK(a >= 0 && a <= 4 && (a != 3 || (k && m > 1700 && m < 5700)) && (a != 1 || m < 1600) && (a != 2 || m < 1600), "%d at %d", a, m); seen[a]++; CHECK(shark_move(m, 90, 0, roll, k) % 3 == 0 && shark_move(m, 130, 0, roll, k) == 0, "not sideways, but the kick"); }
    CHECK(seen[1] && seen[2] && seen[3], "it does all of it"); CHECK(shark_move(2000, 10, 900, 50, 1) == 4 && shark_move(2000, 10, 900, 50, 0) == 0, "up to where you are");
    int was = 99; for (int m = 0; m < 900; m += 20) { int d = shark_kick_dmg(m); CHECK(d <= was && d >= 0 && d <= 30, "kick at %d: %d", m, d); was = d; } CHECK(!shark_kick_dmg(660), "a step out of the ring and it is nothing");
    was = 99; for (int ms = 0; ms < 8000; ms += 100) { int u = shark_sea_circle_u(ms, 6800); CHECK(u <= was && u >= 14 && u <= 40, "%d", u); was = u; }
    static const char *name[SHARK_CLIPS] = { "idle_stand", "walk", "run", "hop", "jump", "jump_flip", "climb", "sneak1", "attack1", "attack2", "attack3", "idle_check_behind", "death" };
    for (int k = 0; k < SHARK_CLIPS; k++) { char path[160]; GBClip c; memset(&c, 0, sizeof c); snprintf(path, sizeof path, "assets/goldenband/shark/shark_%s.gband", name[k]); int ok = gb_init(path, &c); int ms = ok ? (int)(c.duration_ticks - 1) * 1000 / (int)c.tick_rate : 0; CHECK(ok && gb_verify(&c) && abs(ms - shark_clip_ms(k)) <= 34, "%s: %d ms, the rules say %d", name[k], ms, shark_clip_ms(k)); if (ok) gb_free(&c); }
}
static void whose(void) {
    printf("== whose it is ==\n"); fresh(-1, 7); untouched(1); scientist(0, 120, 0); tick(400); CHECK(!H.came, "the first scientist of a run comes alone");
    scientist(1, 0, -110); tick(100); CHECK(!H.came, "not at once"); tick(120); BigoShark *d = living(0); CHECK(d && d->seat == 2 && H.came == 1 && !strcmp(R.toast, "HE BROUGHT A SHARK"), "the second brings one: %s", R.toast); if (!d) return;
    PlayerState *his = &local_state.players[R.rivals[1].slot]; tick(300); float a = hypotf(d->x - his->x, d->z - his->z); CHECK(d->act == SHARK_HEEL && a > 5 && a < 13 && d->z > his->z + 4, "it stands %.1f from him, on your side", a); CHECK(!W.hurt, "and does nothing to you up there");
    hero()->z = -35; tick(40); CHECK(d->act == SHARK_CHARGE && H.hinted, "you are near: %d", d->act); int n = 0; while (!W.hurt && n < 700) { tick(1); n++; } CHECK(W.hurt, "it is on you after %d ms", n * 16);
    hero()->x = 200; hero()->z = 90; tick(260); CHECK(d->act == SHARK_HEEL, "you ran: it goes back"); tick(400); a = hypotf(d->x - his->x, d->z - his->z); CHECK(a < 14, "%.0f from him", a);
    shot(d, 1, 30); hero()->x = 100; hero()->z = -20; tick(2); CHECK(d->act == SHARK_CHARGE || d->act == SHARK_HEEL, "-");
    R.rivals[1].dead_ms = T; tick(3); CHECK(d->wild && !strcmp(R.toast, "NOBODY HOLDS THE SHARK NOW"), "he is dead: %s", R.toast); hero()->x = 190; hero()->z = 120; memset(&W, 0, sizeof W); n = 0; while (!W.hurt && n < 1500) { tick(1); n++; } CHECK(W.hurt, "now it comes however far you run (%d ms)", n * 16);
    int slot = d->slot, kills = R.kills, xp = R.xp; shot(d, 2, 5000); tick(2); CHECK(d->state == BIGO_SHARK_DEAD && R.kills == kills + 1 && R.xp != xp && !local_state.players[slot].active && H.killed == 1, "dead, and yours"); tick(1000); CHECK(!d->state, "and gone");
    CHECK(!W.bad, "%d unsound", W.bad); bigo_sharks_clear(&R, &local_state); CHECK(!bigo_sharks_alive(&H), "cleared");
}
static void fight(void) {
    printf("== the fight, on a plain ==\n"); int kinds[5] = { 0 }, seenring = 0, missed = 0, offring = 0, late = 0, slams = 0, hurt = 0; float reach = 0;
    for (unsigned seed = 1; seed <= 12; seed++) {
        fresh(-1, seed); untouched(1); memset(&W, 0, sizeof W); BigoShark *d = one(40, 0, -90, 0, 0); CHECK(d != NULL, "one"); if (!d) return; d->wild = 1; int was = 0; float rx = 0, rz = 0, was_gap = 0; unsigned land = 0;
        for (int i = 0; i < 2600; i++) {
            int mv = d->move, sl = d->slams; hurt = W.hurt; tick(1);
            if (d->move != mv && d->move >= SHARK_BITES && d->move <= SHARK_KICKS) { kinds[d->move - SHARK_BITES + 1]++; was = d->move; if (seed & 1) { hero()->x += (float)(i % 3 - 1) * 9.0f; was_gap = 0; } }
            if (d->ring_ms) { seenring = 1; rx = d->ring_x; rz = d->ring_z; land = d->land_ms; }
            if (d->slams != sl) { slams++; offring += gap(d) > 4.6f && hypotf(d->x - rx, d->z - rz) > 1.6f; late += abs((int)(T - land)) > 130; float m = gap(d); if (m > 6.6f) { missed++; CHECK(W.hurt == hurt, "the kick from %.1f off cost %d", m, W.hurt - hurt); } }
            if (d->move == SHARK_BITES && d->v > 1) reach = fmaxf(reach, d->v);
            if (gap(d) < 4.2f && was_gap >= 4.2f && (d->move == SHARK_FEET || d->move == SHARK_BITES || d->move == SHARK_CLAWS)) W.under++; was_gap = gap(d);
            if (i % 260 == 259) { hero()->x = (float)((i * 7) % 90) - 45.0f; hero()->z = (float)((i * 13) % 70) - 35.0f; was_gap = 0; }
        }
        (void)was; CHECK(W.hurt > 40, "seed %u: it costs you (%d)", seed, W.hurt); CHECK(!W.bad && !W.under, "unsound %d, inside you %d", W.bad, W.under);
    }
    printf("  %d bites, %d claws, %d kicks (%d came down where you no longer were)\n", kinds[1], kinds[2], kinds[3], missed); CHECK(kinds[1] > 8 && kinds[2] > 8 && kinds[3] > 8 && seenring && missed, "all three");
    CHECK(slams > 8 && !offring && !late, "%d slams: %d not in the ring, %d not when it said", slams, offring, late);
    /* you can get out of the ring: from its middle, at a walk */
    float T0 = (float)(440 + shark_kick_ms(19, 0)) * 0.001f; CHECK(T0 * 42.0f > 6.5f * 2, "%.2f s to walk out", T0);
    /* somebody who backs away from it at a walk is bitten; somebody who steps aside when it goes back on its heels is not */
    for (int side = 0; side < 2; side++) {
        fresh(-1, 31); untouched(1); int bites = 0, hit = 0; for (int k = 0; k < 24; k++) {
            bigo_sharks_clear(&R, &local_state); hero()->x = hero()->z = 0; memset(&W, 0, sizeof W); BigoShark *b = one(24, 0, -90, 0, 0); if (!b) break; b->wild = 1; b->kick_ms = T + 60000u; b->v = 40; int mv = 0; float vx = -0.67f, vz = 0;
            for (int n = 0; n < 200 && mv < 2; n++) { if (side && b->move == SHARK_BITES && b->t > 0.10f) { vx = 0; vz = k & 1 ? 0.67f : -0.67f; } hero()->x += vx; hero()->z += vz; hero()->vx = vx; hero()->vz = vz; T += 16; R.now_ms = T; int hp = hero()->shield; bigo_sharks_tick(&R, &local_state, NULL, T, 0.016f); hero()->vx = hero()->vz = 0; if (b->move == SHARK_BITES) mv = 1; else if (mv) mv = 2; if (mv && hero()->shield < hp) { hit++; mv = 2; } }
            bites += mv > 0;
        }
        printf("  %s: %d of %d bites land\n", side ? "stepping aside" : "backing away at a walk", hit, bites); CHECK(bites >= 12 && (side ? hit * 3 <= bites : hit * 10 >= bites * 7), "%d of %d", hit, bites);
    }
    /* a house between you: it comes over the roof, and down where the ring is */
    {   static float x[2] = { 0, 0 }, y[2] = { -5, 6 }, z[2] = { 0, 0 }, w[2] = { 1600, 60 }, h[2] = { 10, 12 }, d2[2] = { 1600, 16 }, c[2] = { 1, 1 }; static int m[2]; int over = 0, in = 0, n = 0, off = 0;
        for (int k = 0; k < 10; k++) {
            fresh(-1, 60u + (unsigned)k); phys_set_custom_level(x, y, z, w, h, d2, c, c, c, m, 2, 1, 40); untouched(1); hero()->x = (float)(k * 2 - 9); hero()->z = 16; memset(&W, 0, sizeof W); BigoShark *b = one((float)(k * 3 - 13), -14, 0, 0, 0); if (!b) continue; b->wild = 1; b->kick_ms = T; float top = 0;
            for (n = 0; n < 260 && !b->slams; n++) { tick(1); top = fmaxf(top, b->y); if (b->ring_ms) off = hypotf(b->ring_x - hero()->x, b->ring_z - hero()->z) > 5; } if (say > 5) printf("    slams %d top %.1f at %.1f %.1f %.1f n %d move %d\n", b->slams, top, b->x, b->y, b->z, n, b->move); over += b->slams && top > 12.0f && b->z > 8.0f; in += W.wall;
        }
        printf("  a house twelve high between you: %d of 10 come over it\n", over); CHECK(over >= 7 && in < 12 && !off, "%d over, %d ticks in the wall", over, in); }
    /* how much of the time it leaves you alone, against somebody who stands still */
    fresh(-1, 99); untouched(1); memset(&W, 0, sizeof W); BigoShark *d = one(20, 0, -90, 0, 0); int prowls = 0, n = 0; for (; n < 3000; n++) { tick(1); prowls += d->act == SHARK_PROWL; } printf("  standing still: %.1f health a second; it goes round you %d%% of the time\n", (float)W.hurt / ((float)n * 0.016f), prowls * 100 / n); CHECK(W.hurt * 1000 / (n * 16) < 24, "%d a second", W.hurt * 1000 / (n * 16)); CHECK(prowls * 100 / n > 18, "%d%%", prowls * 100 / n);
}
static void struck(void) {
    printf("== what you do to it ==\n"); fresh(-1, 3); untouched(1); BigoShark *d = one(0, -20, 0, 0, 0); if (!d) { CHECK(0, "one"); return; } tick(1); int hp = d->hp; shot(d, 3, 20); tick(1); int gill = hp - d->hp; hp = d->hp; shot(d, 6, 20); tick(1); int back = hp - d->hp; CHECK(gill == 20 * shark_part_pct(3) / 100 && back == 20 * shark_part_pct(6) / 100 && gill > 5 * back, "gills %d, back %d", gill, back);
    /* by a ray: from all round, at each height */
    fresh(-1, 4); d = one(0, 0, 0, 0, 0); d->yaw = 0; int got[7] = { 0 }; for (int k = 0; k < SHARK_CLIPS; k++) for (int a = 0; a < 360; a += 5) for (int u = 1; u < 20; u++) for (int e = -6; e <= 6; e += 2) {
        d->clip = k; d->t = 0.4f; float an = (float)a * 0.0174533f, y = d->y + 0.44f * (float)u, at = 0, sx = cosf(an) * (float)e * 0.25f, sz = -sinf(an) * (float)e * 0.25f; int p = bigo_shark_ray(d, d->x + sinf(an) * 30 + sx, y, d->z + cosf(an) * 30 + sz, -sinf(an), 0, -cosf(an), 100, &at); CHECK(p >= 0 && p <= 6 && (!p || (at > 20 && at < 36)), "part %d at %.1f", p, at); got[p]++; if (p == 3) CHECK(1, "-"); }
    CHECK(got[1] && got[2] && got[3] && got[4] && got[5] && got[6], "body %d head %d gills %d limbs %d tail %d back %d", got[1], got[2], got[3], got[4], got[5], got[6]); d->clip = SHARK_CLIP_IDLE; d->t = 0;
    { float at; float S = bigo_shark_scale(); int side = bigo_shark_ray(d, 30, d->y + 1.74f * S, d->z + 0.05f * S, -1, 0, 0, 100, &at), front = bigo_shark_ray(d, 0, d->y + 1.74f * S, 30, 0, 0, -1, 100, &at); CHECK(side == 3 && front == 2, "side on you see its gills (%d), from in front its teeth (%d)", side, front); }
    CHECK(!bigo_shark_ray(d, 30, d->y + 12.0f, 0, -1, 0, 0, 100, NULL), "over its head");
    /* it reels, and not for ever */
    fresh(-1, 5); untouched(1); d = one(0, -40, 0, 0, 0); tick(30); shot(d, 1, shark_reel_at() + 5); tick(2); CHECK(d->move == SHARK_REELS && d->reels == 1, "that was enough"); tick(90); CHECK(d->move != SHARK_REELS, "it is up"); shot(d, 1, shark_reel_at() + 5); tick(2); CHECK(d->move != SHARK_REELS, "not again so soon"); CHECK(!W.bad, "sound");
}
static void streets(void) {
    printf("== in the streets ==\n"); static const int kind[4] = { 0, 1, 2, 3 }; static const char *const name[4] = { "MILL TOWN", "OLD PORT", "city 2", "city 3" };
    for (int c = 0; c < 4; c++) {
        fresh(kind[c], 40u + (unsigned)c); untouched(1); bigo_sea_begin(&R, &C); memset(&W, 0, sizeof W); say = 3; float x, z, y; int reached = 0, tries = 0, long_ = 0;
        for (int t = 0; t < 90 && tries < 9; t++) {
            float a = (float)t * 2.4f, m = 55.0f + (float)(t % 4) * 12.0f; x = hero()->x + sinf(a) * m; z = hero()->z + cosf(a) * m; if (!bigo_city_street_y(&C, x, z, &y)) continue;
            BigoShark *d = one(x, z, a * 57.3f + 180, 0, 0); if (!d) continue; d->wild = 1; tries++; int was = W.hurt, n = 0; while (W.hurt == was && n < 1200) { tick(1); n++; } reached += W.hurt != was; long_ += n > 700; tick(120); bigo_sharks_clear(&R, &local_state);
        }
        printf("  %-14s %d of %d reach you (%d slowly), %d hurt; %d ticks in a wall, %d under the street\n", name[c], reached, tries, long_, W.hurt, W.wall, W.under);
        CHECK(tries >= 5 && reached == tries, "%d of %d", reached, tries); CHECK(W.wall < 12 && !W.under && !W.bad, "walls %d under %d unsound %d", W.wall, W.under, W.bad);
    }
}
/* out in the sea of OLD PORT */
static float deep(float x, float z) { float t = water(x, z); return t < -1e8f ? 0 : t - bigo_city_ground_y(&C, x, z); }
static int out(float want) {      /* the hero, in water that deep */
    int coast = bigo_coast(&C); if (coast == BIGO_NO_COAST) return 0;
    PlayerState *h = hero(); float y; (void)y; for (int i = 0; i < 900; i++) { if (deep(h->x, h->z) > want && deep(h->x + 60, h->z) > want && deep(h->x, h->z + 50) > want && deep(h->x, h->z - 50) > want) { h->y = water(h->x, h->z) - 1.9f; return 1; } h->x += 4.0f; }
    return 0;
}
static void sea(void) {
    printf("== in the sea ==\n"); int bit = 0, laps = 0, warned = 0, dived = 0, still = 0; unsigned first = 0;
    for (unsigned seed = 1; seed <= 6; seed++) {
        fresh(1, seed); untouched(1); bigo_sea_begin(&R, &C); R.sea.on = 1; if (!out(16.0f)) { CHECK(0, "no sea in OLD PORT %u", seed); continue; } memset(&W, 0, sizeof W);
        R.sea.swims = 0; tick(700); CHECK(!H.came, "not while you are not in it"); R.sea.swims = 2; int n = 0; while (!H.came && n < 1500) { hero()->y = water(hero()->x, hero()->z) - 1.9f; tick(1); n++; } first = (unsigned)n * 16u; CHECK(H.came == 1 && !strcmp(R.toast, "SOMETHING IS IN THE WATER"), "seed %u: %s", seed, R.toast);
        BigoShark *d = living(1); if (!d) continue; CHECK(gap(d) > 40, "a way off: %.0f", gap(d)); int fin = 0, was = d->act; unsigned dive = 0;
        for (n = 0; n < 5200 && !(seed & 1 && W.hits > 3); n++) {
            hero()->y = water(hero()->x, hero()->z) - 1.9f; if (n % 5 == 0) hero()->z += 0.4f * (float)(seed % 3); int hits = W.hits; tick(1); if (d->state != BIGO_SHARK_LIVE) break; fin += d->act == SHARK_CIRCLES && d->under < 2.2f; if (d->act == SHARK_DIVES && was != SHARK_DIVES) { dive = T; dived++; }
            if (W.hits != hits) { bit++; warned += dive && T - dive > 900u && T - dive < 4500u; } was = d->act;
        }
        laps += d->laps; still += fin > 150; CHECK(d->move == SHARK_SWIMS && d->prone > 0.99f && !W.ashore, "it swims, and not on the land (%d)", W.ashore); CHECK(!W.bad, "unsound %d", W.bad);
    }
    printf("  after %.1f s in it; %d times under, %d bites, all after a dive: %d\n", (float)first * 0.001f, dived, bit, warned); CHECK(bit >= 8 && warned == bit && still == 6 && laps >= bit, "%d bites, %d warned, %d fins, %d laps", bit, warned, still, laps);
    /* up the beach: you stand on the sand */
    fresh(1, 3); untouched(1); bigo_sea_begin(&R, &C); R.sea.on = 1; CHECK(out(14.0f), "sea"); PlayerState *h = hero(); float sx = h->x; R.sea.swims = 2; BigoShark *d = NULL; for (int n = 0; n < 1500 && !(d = living(1)); n++) { h->y = water(h->x, h->z) - 1.9f; tick(1); }
    int coast = 0; if (d) { for (int n = 0; n < 420; n++) { h->y = water(h->x, h->z) - 1.9f; tick(1); } while (deep(h->x, h->z) > 0.5f && coast++ < 900) { h->x -= 0.40f; h->y = fmaxf(water(h->x, h->z) - 1.9f, bigo_city_ground_y(&C, h->x, h->z)); R.sea.swims = deep(h->x, h->z) > 2.2f ? 2 : 0; tick(1); }
        for (int k = 0; k < 40; k++) { h->x -= 0.4f; h->y = bigo_city_ground_y(&C, h->x, h->z); R.sea.swims = 0; tick(1); } memset(&W, 0, sizeof W); int feet = 0, n = 0; float far_ = 0; for (; n < 900 && !W.hurt; n++) { tick(1); if (d->state == BIGO_SHARK_LIVE && d->move != SHARK_SWIMS) { feet++; far_ = fmaxf(far_, hypotf(d->x - d->wet_x, d->z - d->wet_z)); } }
        printf("  up the beach after you: %d ticks on its feet, %.0f units from the water, %d hurt\n", feet, far_, W.hurt); CHECK(feet > 5 && W.hurt, "it comes up the beach (from %.0f to %.0f)", sx, h->x);
        h->x -= 150; h->y = bigo_city_ground_y(&C, h->x, h->z); n = 0; while (d->state == BIGO_SHARK_LIVE && n < 3000) { tick(1); n++; if (d->state == BIGO_SHARK_LIVE && d->move != SHARK_SWIMS) far_ = fmaxf(far_, hypotf(d->x - d->wet_x, d->z - d->wet_z)); } CHECK(!d->state && far_ < (float)shark_beach_u() + 14.0f, "it went back in and lost you (%d ms, %.0f units out)", n * 16, far_); CHECK((int)(H.next_ms - T) > 10000, "not again at once"); }
    /* a boat: flat out it is left behind, slow it is rammed */
    for (int slow = 0; slow < 2; slow++) {
        fresh(1, 5); untouched(1); bigo_sea_begin(&R, &C); R.sea.on = 1; CHECK(out(16.0f), "sea"); h = hero(); BuggyState *b = &local_state.buggies[2]; memset(b, 0, sizeof *b); b->id = 2; b->active = 1; b->boat = 1; b->health = 260; b->occupant_player_id = 0; b->x = h->x; b->z = h->z; h->in_vehicle = 1; h->vehicle_type = VEH_BUGGY; memset(&W, 0, sizeof W);
        d = one(h->x + 50, h->z, -90, 1, 0); float v = (float)water_boat_top_mu() * 0.001f * (slow ? 0.15f : 0.95f); int rams = 0; float bx = b->x, bz = b->z; for (int n = 0; n < 1500; n++) { float a = (float)n * (slow ? 0.004f : 0.012f); b->vx = sinf(a) * v; b->vz = cosf(a) * v; bx += b->vx; bz += b->vz; b->x = bx; b->z = bz; b->y = 1; h->x = b->x; h->z = b->z; h->y = 1; tick(1); if (!d || d->state != BIGO_SHARK_LIVE) break; rams = d->rams; }
        printf("  a boat %s: rammed %d times, its hull at %d\n", slow ? "drifting" : "flat out", rams, b->health); CHECK(slow ? rams >= 2 && b->health < 200 : !rams, "%s: %d", slow ? "slow" : "fast", rams); h->in_vehicle = 0; b->active = 0;
    }
}
/* THE CRATER: he on the rock, they round it */
static int penned(void) { int n = 0; for (int k = 0; k < BIGO_SHARKS_MAX; k++) n += H.one[k].state == BIGO_SHARK_LIVE && H.one[k].pen; return n; }
static int keeper(void) { for (int k = 0; k < BIGO_RIVALS_MAX; k++) if (R.rivals[k].slot && R.rivals[k].home) return R.rivals[k].slot; return 0; }
static void whole(int n) { for (; n > 0; n--) { tick(1); bigo_rivals_tick(&R, &local_state, &C, T); } }
static void the_crater(void) {
    printf("== THE CRATER ==\n"); int found = 0;
    for (unsigned seed = 1; seed <= 12 && found < 3; seed++) {
        fresh(1, seed); untouched(1); bigo_sea_begin(&R, &C); R.sea.on = 1; const BigoIsle *p = NULL; BigoIsle q; for (int a = 0; a < 4 && !p; a++) for (int b = -3; b <= 3 && !p; b++) { p = bigo_isle(&C, a, b); if (p && p->kind != BIGO_ISLE_CRATER) p = NULL; } if (!p) continue; q = *p; found++;
        int story = found == 2; R.story.on = story; R.story.at = BIGO_AT_NOWHERE; int cash = R.story.money; PlayerState *h = hero(); bigo_city_build_at(&C, &L, q.x, q.z); load(); memset(&W, 0, sizeof W);
        #define AT_(DX, DZ) do { h->x = q.x + (DX); h->z = q.z + (DZ); float w_ = water(h->x, h->z), g_ = bigo_city_ground_y(&C, h->x, h->z); h->y = w_ - g_ > 2.2f ? w_ - 1.9f : g_; R.sea.swims = w_ - g_ > 2.2f ? 2 : 0; } while (0)
        AT_(q.gap_x * (q.r + 200.0f), q.gap_z * (q.r + 200.0f)); whole(60); CHECK(!keeper() && !penned(), "nobody till you are near"); AT_(q.gap_x * (q.r + 70.0f), q.gap_z * (q.r + 70.0f)); whole(60); int slot = keeper(); CHECK(slot && penned() == 2 && !strcmp(R.toast, "THIS IS WHERE THEY ARE MADE"), "seed %u: he %d, sharks %d: %s", seed, slot, penned(), R.toast); if (!slot) continue;
        PlayerState *his = &local_state.players[slot]; CHECK(hypotf(his->x - q.x, his->z - q.z) < 7.0f && his->y > 3.0f, "on the rock: %.1f from its middle, %.1f up", hypotf(his->x - q.x, his->z - q.z), his->y);
        float most = 0, least = 1e9f; for (int n = 0; n < 1200; n++) { whole(1); for (int k = 0; k < BIGO_SHARKS_MAX; k++) if (H.one[k].state == BIGO_SHARK_LIVE && H.one[k].pen) { float m = hypotf(H.one[k].x - q.x, H.one[k].z - q.z); most = fmaxf(most, m); least = fminf(least, m); } } CHECK(most < 48.0f && least > 14.0f && !W.ashore, "round the rock, %.0f to %.0f from it", least, most); CHECK(!W.hurt || W.hurt < 90, "outside it only his ray reaches you (%d)", W.hurt);
        /* into the lagoon */
        memset(&W, 0, sizeof W); int n = 0, bit = 0; for (; n < 1500 && bit < 3; n++) { AT_(q.gap_x * 30.0f, q.gap_z * 30.0f); int hurt = W.hurt; whole(1); bit += W.hurt - hurt >= shark_sea_bite(); } CHECK(bit >= 3, "in the lagoon: %d bites in %d ms", bit, n * 16);
        /* up on the rock with him: they come out after you */
        memset(&W, 0, sizeof W); int feet = 0; for (n = 0; n < 1500; n++) { AT_(q.gap_x * 5.0f, q.gap_z * 5.0f); whole(1); for (int k = 0; k < BIGO_SHARKS_MAX; k++) feet += H.one[k].state == BIGO_SHARK_LIVE && H.one[k].move != SHARK_SWIMS; } CHECK(feet > 30, "on the rock they come up to you (%d)", feet); CHECK(!W.bad && !W.under, "unsound %d under %d", W.bad, W.under);
        /* away and back; then he is dead, and that is for good */
        AT_(q.gap_x * (q.r + 300.0f), q.gap_z * (q.r + 300.0f)); whole(80); CHECK(!keeper() && !penned() && !H.crater, "you left: nobody (%d, %d)", keeper(), penned()); AT_(q.gap_x * (q.r + 60.0f), q.gap_z * (q.r + 60.0f)); whole(60); CHECK(keeper() && penned() == 2, "and they are there again"); slot = keeper();
        if (slot) { int xp, flow; bigo_rival_fell(&R, &local_state, slot, 1, T, &xp, &flow); CHECK(story ? R.story.money > cash : R.story.money == cash, "STORY pays for him (%d)", R.story.money - cash); } AT_(q.gap_x * (q.r + 320.0f), q.gap_z * (q.r + 320.0f)); whole(700); AT_(q.gap_x * (q.r + 60.0f), q.gap_z * (q.r + 60.0f)); whole(80); CHECK(!keeper() && !penned(), "he is dead: nobody comes back"); R.story.on = 0;
    }
    CHECK(found == 3, "craters in OLD PORT: %d", found);
}
static void trace(void) {
    fresh(1, 3); untouched(1); bigo_sea_begin(&R, &C); R.sea.on = 1; out(14.0f); PlayerState *h = hero(); R.sea.swims = 2; BigoShark *d = NULL; for (int n = 0; n < 1500 && !(d = living(1)); n++) { h->y = water(h->x, h->z) - 1.9f; tick(1); }
    for (int x = 0; x < 160; x += 8) printf("%.0f: ground %.1f water %.1f\n", h->x - x, bigo_city_ground_y(&C, h->x - x, h->z), water(h->x - x, h->z));
    for (int n = 0; n < 420; n++) { h->y = water(h->x, h->z) - 1.9f; tick(1); } for (int c = 0; deep(h->x, h->z) > 0.5f && c < 900; c++) { h->x -= 0.40f; h->y = fmaxf(water(h->x, h->z) - 1.9f, bigo_city_ground_y(&C, h->x, h->z)); R.sea.swims = deep(h->x, h->z) > 2.2f ? 2 : 0; tick(1); }
    for (int n = 0; n < 1600; n++) { if (n < 40) h->x -= 0.4f; h->y = bigo_city_ground_y(&C, h->x, h->z); tick(1); if (n % 20 == 0) printf("%5d move %d act %d at %.1f %.1f %.1f yaw %.0f v %.1f deep %.1f wet %.1f %.1f goal %.0f %.0f | you %.1f %.1f gap %.1f hurt %d\n", n * 16, d->move, d->act, d->x, d->y, d->z, d->yaw, d->v, deep(d->x, d->z), d->wet_x, d->wet_z, d->goal_x, d->goal_z, h->x, h->z, gap(d), W.hurt); }
}
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0); say = getenv("SAY") ? 9 : 0; bigo_sharks_feel(phys_solid_ray); if (argc > 1) { trace(); return 0; } setvbuf(stdout, NULL, _IOLBF, 0); say = getenv("SAY") ? 9 : 0; bigo_sharks_feel(phys_solid_ray); rules(); whose(); fight(); struck(); streets(); sea(); the_crater();
    printf("bigo_shark_test: %d checks, %d failures\n", checks, fails); return fails != 0;
}
