/* bigo_isle_test.c -- `make test-bigo-isles`: the islands in BIG_O's sea, headless.
 *
 * Founder 2026-12-25: "ok do islands". Hundreds of them in OLD PORTs and in STORY's sea against the real ground and the real boxes: where they
 * lie, that you can land, walk up and get at everything; then you on them through the real local_update: the bottle, the X, the crew, the
 * smuggler, The Men. docs2/specs/BIGO_ISLANDS.md. `./bin/bigo_isle_test say` lists STORY's. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "../world/bigo_lots.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_water.h"
#include "../world/bigo_isles.h"
#include "witness_ai.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
int story_city(void); int bigo_director_kill_memory_ms(void); int isle_dig_ms(void); int isle_crew(int, int); int isle_guards(int); int isle_folk(int); int isle_shelf_len_u(void); int isle_wanted_stars(void); int isle_dead(int, int, int);
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static CustomLevelData L, L2; static BigoCity C, C2; static BigoRun R;
#define ME (&local_state.players[0])
#define Q R.isles
static unsigned t = 1000;

static int map_cb(const void **b) { *b = map_geo; return map_count; }
static int floor_cb(float x, float z, float *y) { return bigo_city_stand_y(&C, x, z, y); }
static int route_cb(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz) { return bigo_city_route(&C, fx, fy, fz, tx, ME->y, tz, wx, wz); }
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { (void)now_ms; PlayerState *p = &s->players[slot]; p->health -= amount; if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; } }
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
static void at(float x, float z) { bigo_city_build_at(&C, &L, x, z); load(); }
static void begin(int story, float x, float y, float z, float yaw) {
    t += 200000u; srand(3);
    local_init_match(1, MODE_ZOMBIES); at(x, z);
    g_level_no_auto_traffic = 1;
    for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->in_vehicle = 0; ME->vehicle_type = VEH_NONE;
    local_state.story_phase = STORY_PHASE_PLAYING;
    phys_respawn(ME, t);
    witness_ai_reset(5u, t);
    witness_ai_set_map_hook(map_cb); witness_ai_set_floor_hook(floor_cb); witness_ai_set_route_hook(route_cb);
    witness_ai_set_kill_memory_ms((unsigned)bigo_director_kill_memory_ms());
    bigo_run_start(&R, C.seed, t, 0, damage_hook);
    if (story) { bigo_story_start(&R, &local_state, &C, NULL, t); at(x, z); } else bigo_run_choose(&R, 0, t);
    bigo_sea_begin(&R, &C); phys_set_water_hook(bigo_sea_body); phys_set_boat_hook(bigo_sea_boat); phys_set_vessel_hooks(bigo_fleet_door, bigo_fleet_seat, bigo_fleet_step_out, bigo_fleet_hull);
    ME->x = x; ME->y = y; ME->z = z; ME->yaw = yaw; ME->vx = ME->vy = ME->vz = 0; ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE;
}
static int g_offers;
static void tick(float fwd, float str, float yaw, float pitch, int jump) {
    ME->in_drive_fwd = ME->in_vehicle ? fwd : 0; ME->in_drive_steer = ME->in_vehicle ? str : 0;
    ME->health = 100; ME->shield = 100; R.hero_hp_last = 100;
    t += 16; local_update(fwd, str, yaw, pitch, 0, WPN_KNIFE, jump, 0, 0, 0, 0, 0, NULL, t);
    bigo_run_tick(&R, &local_state, &C, t); ME->health = 100; ME->state = STATE_ALIVE;
    for (int k = 0; k < 9 && R.phase == BIGO_PHASE_OFFER; k++) { g_offers++; bigo_run_choose(&R, 0, t); }
}
static int count(int kind) { int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += local_state.players[i].active && local_state.players[i].state != STATE_DEAD && bigo_run_target_kind(&local_state, i) == kind; return n; }
static void stood(PlayerState *p, float x, float y, float z) { memset(p, 0, sizeof *p); p->active = 1; p->scene_id = SCENE_CUSTOM_LEVEL; p->state = STATE_ALIVE; p->x = x; p->y = y; p->z = z; }
/* a body goes there in a straight line. how near it got */
static float walk_to(PlayerState *p, float tx, float tz, int most) {
    float d = 1e9f; for (int k = 0; k < most; k++) {
        float dx = tx - p->x, dz = tz - p->z; d = sqrtf(dx * dx + dz * dz); if (d < 1.2f) return d;
        float sp = d < 0.42f ? d : 0.42f; p->vx = dx / d * sp; p->vz = dz / d * sp; p->vy -= 0.05f; if (p->vy < -2.0f) p->vy = -2.0f;
        p->x += p->vx; p->y += p->vy; p->z += p->vz; resolve_collision(p);
    }
    return d;
}
static int in_box(float x, float y, float z, float r) { for (int i = 0; i < L.count; i++) { const LevelBox *b = &L.boxes[i]; if (b->ramp || !strcmp(L.materials[b->material_idx].name, "bark")) continue; if (fabsf(x - b->x) < b->w * 0.5f + r && fabsf(z - b->z) < b->d * 0.5f + r && fabsf(y - b->y) < b->h * 0.5f) return 1; } return 0; }

/* ---- the sea, cell by cell -------------------------------------------------------------------------------------------------------------------- */
static int g_seen[BIGO_ISLES], g_built[BIGO_ISLES];
static void the_sea(unsigned seed, int kind, int say) {
    bigo_city_init_kind(&C, seed, kind); float P = (float)C.pitch; char name[48];
    CHECK(C.isles && bigo_isle(&C, 0, 0) != NULL && bigo_isle(&C, -1, 0) != NULL && bigo_isle(&C, -1, 1) == NULL && bigo_isle(&C, -2, 0) == NULL, "seed %u: no island off the first pier", seed);
    int n = 0, cells = 0;
    for (int a = -1; a < 7; a++) for (int b = -5; b <= 5; b++) {      /* (-1, 0: the skate park) */
        cells += a >= 0; const BigoIsle *w = bigo_isle(&C, a, b); if (!w) continue; BigoIsle q = *w; n += a >= 0; g_seen[q.kind]++; bigo_isle_name(&q, name, (int)sizeof name);
        if (say) printf("  %2d,%2d %-22s %-14s at (%5.0f, %5.0f), %3.0f across, %2.0f high, X at (%.0f, %.0f)\n", a, b, name, bigo_isle_label(q.kind), q.x, q.z, 2 * q.r, q.high, q.tx, q.tz);
        #define WHO "seed %u, %d,%d %s (%s)"
        #define IT seed, a, b, name, bigo_isle_label(q.kind)
        CHECK(q.x - (q.kind == BIGO_ISLE_PARK ? bigo_isle_rim(&q, -1, 0) + 112.0f : q.reach) > ((float)C.coast + 1.0f) * P, WHO ": its shelf starts at %.0f, on the shore's own", IT, q.x - q.reach);
        /* its outline: land inside of it, water outside, and nothing but the bed beyond its reach */
        int bad = 0, dry = 0; float steep = 0;
        for (int k = 0; k < 48; k++) {
            float e = 0.1309f * (float)k, c = cosf(e), s = sinf(e), r = bigo_isle_rim(&q, c, s); if (r < 30.0f) { bad++; continue; }
            int gap = q.kind == BIGO_ISLE_CRATER && c * q.gap_x + s * q.gap_z > 0.80f;
            if (!gap && bigo_isle_land(&C, q.x + c * (r - 14.0f), q.z + s * (r - 14.0f)) < 0.5f) dry++;
            if (bigo_isle_land(&C, q.x + c * (r + 6.0f), q.z + s * (r + 6.0f)) > 0.05f) bad++;
            for (float d = 10.0f; d < r; d += 4.0f) { float y0 = bigo_isle_land(&C, q.x + c * d, q.z + s * d), y1 = bigo_isle_land(&C, q.x + c * (d + 4.0f), q.z + s * (d + 4.0f)); steep = fmaxf(steep, fabsf(y1 - y0) / 4.0f); }
        }
        CHECK(!bad && dry < 2, WHO ": its outline is wrong in %d places, wet inside in %d", IT, bad, dry);
        CHECK(steep < 1.95f, WHO ": %.2f steep", IT, steep);
        CHECK(bigo_isle_near(&C, q.x, q.z) && bigo_isle_near(&C, q.x, q.z)->id == q.id && bigo_isle_on(&C, q.tx, q.tz) && bigo_isle_on(&C, q.tx, q.tz)->id == q.id, WHO ": who am I", IT);
        /* the jetty goes from land to where a boat floats */
        CHECK(bigo_isle_land(&C, q.jx1, q.jz) > 2.0f && bigo_isle_land(&C, q.jx0, q.jz) < -4.0f && q.jx1 - q.jx0 > 40.0f && q.jx1 - q.jx0 < 190.0f, WHO ": its jetty is %.0f long, from %.1f to %.1f", IT, q.jx1 - q.jx0, bigo_isle_land(&C, q.jx1, q.jz), bigo_isle_land(&C, q.jx0, q.jz));
        CHECK(q.ty > 2.8f && fabsf(bigo_isle_land(&C, q.tx, q.tz) - q.ty) < 0.01f, WHO ": its X is at %.1f", IT, q.ty);
        if (q.by > 0) CHECK(bigo_isle_land(&C, q.bx, q.bz) < -3.0f, WHO ": its bottle lies on the sand (%.1f)", IT, bigo_isle_land(&C, q.bx, q.bz));
        if (q.kind == BIGO_ISLE_CRATER) { float low = -99; for (float d = 40.0f; d < q.reach; d += 3.0f) low = fmaxf(low, bigo_isle_land(&C, q.x + q.gap_x * d, q.z + q.gap_z * d)); CHECK(low < -2.5f, WHO ": a boat does not get in (%.1f)", IT, low); }
        /* what stands on it, once for every so many of a kind */
        if (g_built[q.kind] >= 5) continue; g_built[q.kind]++;
        at(q.jx1, q.jz); PlayerState p;
        CHECK(L.count < 1900, WHO ": %d boxes", IT, L.count);
        stood(&p, q.jx0 + 6.0f, q.jy + 0.2f, q.jz); float d = walk_to(&p, q.jx1 + 5.0f, q.jz, 900); CHECK(d < 1.5f && p.y > 2.0f, WHO ": from the end of the jetty one gets to %.0f units from land (%.0f, %.1f)", IT, d, p.x, p.y);
        if (q.pads) { float x, z; for (int k = 1; k <= 8 && bigo_isle_path(&q, (float)k / 8.0f * (q.kind == BIGO_ISLE_POST ? 1.0f : q.kind == BIGO_ISLE_HAVEN ? 0.90f : q.kind == BIGO_ISLE_ROCK ? 0.72f : 0.86f), &x, &z); k++) d = walk_to(&p, x, z, 700); CHECK(d < 5.0f, WHO ": the way up ends %.0f units short (%.0f, %.1f, %.0f)", IT, d, p.x, p.y, p.z); }
        CHECK(!in_box(q.tx, q.ty + 2.0f, q.tz, 2.0f), WHO ": something stands on its X", IT);
        int buried = 0, high = 0, mine = 0; for (int k = 0; k < C.pickup_count; k++) { const BigoPickup *u = &C.pickups[k]; if (hypotf(u->x - q.x, u->z - q.z) > q.r * 1.3f) continue; mine++; buried += in_box(u->x, u->y + 0.4f, u->z, 0.3f); high += u->y < bigo_city_ground_y(&C, u->x, u->z) - 0.5f; }
        CHECK(mine >= 1 && !buried && !high, WHO ": of %d things to find %d are in a wall and %d under the ground", IT, mine, buried, high);
        for (int bx = (int)floorf(q.x / P) - 3; bx <= (int)floorf(q.x / P) + 1; bx++) for (int bz = (int)floorf(q.z / P) - 2; bz <= (int)floorf(q.z / P) + 2; bz++) { BigoMooring m[BIGO_MOORINGS_MAX]; int c = bigo_moorings(&C, bx, bz, m, BIGO_MOORINGS_MAX); for (int k = 0; k < c; k++) if (m[k].x > q.jx0 - 2.0f && m[k].x < q.jx1 && fabsf(m[k].z - q.jz) < 14.0f) { mine += 100; CHECK(bigo_city_ground_y(&C, m[k].x, m[k].z) < -1.6f && !in_box(m[k].x, 0.5f, m[k].z, 1.6f), WHO ": a boat lies in %.1f of water", IT, -bigo_city_ground_y(&C, m[k].x, m[k].z)); } }
        CHECK(mine >= 200, WHO ": %d boats at its jetty", IT, mine / 100);
    }
    CHECK(n * 100 >= cells * 60 && n * 100 <= cells * 92, "seed %u: %d islands in %d cells", seed, n, cells);
}
/* the city and its shore are what they were */
static void the_rest_as_it_was(unsigned seed, int kind) {
    bigo_city_init_kind(&C, seed, kind | BIGO_KIND_BARE); bigo_city_init_kind(&C2, seed, kind | BIGO_KIND_NO_ISLES);      /* (and neither has the kerbs' barriers) */
    CHECK(C2.coast == C.coast && !C2.isles && bigo_isle(&C2, 0, 0) == NULL && !bigo_isle_on(&C2, 3300, 0), "a sea without islands has some");
    float P = (float)C.pitch; int off = 0; for (int k = -3; k <= 3; k += 3) {
        bigo_city_build_at(&C, &L, ((float)C.coast - 2.5f) * P, (float)k * P * 2.0f); bigo_city_build_at(&C2, &L2, ((float)C.coast - 2.5f) * P, (float)k * P * 2.0f);
        off += L.count != L2.count || memcmp(L.boxes, L2.boxes, sizeof(LevelBox) * (size_t)L.count) != 0;
        for (int i = 0; i < 4000; i++) { float x = ((float)C.coast - 3.0f + 5.0f * (float)(i % 80) / 80.0f) * P, z = (float)(i / 80 - 25) * 31.0f; float y0 = bigo_ground_shape(&C, x, z), y1 = bigo_ground_shape(&C2, x, z); off += memcmp(&y0, &y1, sizeof y0) != 0; }
    }
    CHECK(!off, "seed %u: the city and its shore changed in %d places", seed, off);
}

/* ---- you, on them ------------------------------------------------------------------------------------------------------------------------------------ */
static int find(int kind, BigoIsle *out) { for (int a = 0; a < 5; a++) for (int b = -5; b <= 5; b++) { const BigoIsle *q = bigo_isle(&C, a, b); if (q && q->kind == kind) { *out = *q; return 1; } } return 0; }
static void treasure(int story) {
    printf("== %s: a bottle, an X, a crew ==\n", story ? "STORY" : "ARCADE");
    if (story) bigo_city_init_kind(&C, (unsigned)story_city(), 0); else bigo_city_init_kind(&C, 7919u, BIGO_KIND_PORT);
    /* the first bottle there is off a jetty; you swim to it */
    BigoIsle q; memset(&q, 0, sizeof q); for (int a = 0; a < 5 && !q.is; a++) for (int b = -4; b <= 4 && !q.is; b++) { const BigoIsle *w = bigo_isle(&C, a, b); if (w && w->by > 0) q = *w; }
    begin(story, q.bx - 40.0f, -1.9f, q.bz, 270.0f); for (int k = 0; k < 20; k++) tick(0, 0, 270, 0, 0);
    CHECK(Q.bottles >= 1 && !Q.map, "%d bottles near one", Q.bottles); for (int k = 0; k < 300 && !Q.map; k++) tick(1, 0, 270, 0, 0);
    CHECK(Q.map && Q.bottled == 1 && bigo_treasure_mapped(&Q), "swimming to it gives no map (at %.0f, it is at %.0f)", ME->x, q.bx);
    const BigoIsle *to = bigo_isle(&C, Q.map_a, Q.map_b); CHECK(to && to->id == Q.map && to->tx == Q.map_x && to->tz == Q.map_z, "the map is of nowhere"); if (!to) return; q = *to;
    int had = Q.bottles; for (int k = 0; k < 30; k++) tick(0, 0, 270, 0, 0); CHECK(Q.bottles < had || Q.bottled == 1, "the bottle is still there");
    /* to the X. E next to it does nothing; on it you dig, and walking off stops it */
    int money = R.story.money; g_offers = 0; int xp = R.xp + R.level * 1000; (void)xp;
    begin(story, q.tx + 9.0f, q.ty + 0.4f, q.tz, 90.0f); money = R.story.money; for (int k = 0; k < 30; k++) tick(0, 0, 90, 0, 0); CHECK(!Q.on_x && !bigo_treasure_use(&R, &local_state, t) && Q.at == q.id && Q.landed == 1, "beside the X: on it %d, at %u", Q.on_x, Q.at);
    for (int k = 0; k < 60 && !Q.on_x; k++) tick(1, 0, 90, 0, 0); for (int k = 0; k < 20; k++) tick(0, 0, 90, 0, 0);
    CHECK(Q.on_x && bigo_treasure_use(&R, &local_state, t), "on the X there is nothing to dig"); for (int k = 0; k < 60; k++) tick(0, 0, 90, 0, 0); CHECK(Q.dig_ms, "digging stops by itself");
    for (int k = 0; k < 60; k++) tick(1, 0, 90, 0, 0); CHECK(!Q.dig_ms && !Q.dug_n, "walking off does not stop it (dug %d)", Q.dug_n);
    for (int k = 0; k < 90 && !Q.on_x; k++) tick(1, 0, 270, 0, 0); for (int k = 0; k < 20; k++) tick(0, 0, 270, 0, 0);
    CHECK(bigo_treasure_use(&R, &local_state, t), "back on it"); unsigned from = t; int before = R.turned; for (int k = 0; k < 900 && !Q.dug_n; k++) tick(0, 0, 270, 0, 0);
    CHECK(Q.dug_n == 1 && t - from >= (unsigned)isle_dig_ms() && t - from < (unsigned)isle_dig_ms() + 100u && Q.chest_ms && bigo_treasure_done(&Q, q.id) && !Q.on_x, "after %u ms %d are dug", t - from, Q.dug_n);
    if (story) CHECK(Q.cash >= 400 && R.story.money == money + Q.cash && (R.story.did & BIGO_DID_DUG), "it paid $%d: $%d from $%d", Q.cash, R.story.money, money);
    int crew = Q.crew_all; for (int k = 0; k < 500; k++) tick(0, 0, 270, 0, 0);
    if (!story) CHECK(g_offers >= 1, "ARCADE offered nothing");
    CHECK(crew >= 2 && !Q.crew && R.turned - before >= crew, "a crew of %d: %d got up", crew, R.turned - before);
    CHECK(!bigo_treasure_use(&R, &local_state, t), "it can be dug twice");
    if (story) {      /* kept with the game */
        char b[2560]; int n = bigo_story_save(&R, &local_state, b, (int)sizeof b); CHECK(n > 0 && strstr(b, "\ndug "), "the save does not know it"); BigoRun *r2 = calloc(1, sizeof *r2); bigo_run_start(r2, C.seed, t, 0, damage_hook); bigo_story_start(r2, &local_state, &C, b, t); CHECK(r2->isles.dug_n == 1 && bigo_treasure_done(&r2->isles, q.id), "loaded, %d are dug", r2->isles.dug_n);
        for (int k = 0; k < 200; k++) r2->isles.dug[r2->isles.dug_n++ % BIGO_DUG_MAX] = 4000000000u + (unsigned)k; if (r2->isles.dug_n > BIGO_DUG_MAX) r2->isles.dug_n = BIGO_DUG_MAX + r2->isles.dug_n % BIGO_DUG_MAX; n = bigo_story_save(r2, &local_state, b, (int)sizeof b); CHECK(n > 0 && n < (int)sizeof b, "with everything dug it does not fit: %d", n); free(r2);
    }
}
static void who_is_there(void) {
    printf("== who is there ==\n"); BigoIsle q;
    bigo_city_init_kind(&C, (unsigned)story_city(), 0);
    if (find(BIGO_ISLE_HAVEN, &q)) {
        float x, z; bigo_isle_at(&q, -8.0f, 36.0f, &x, &z); begin(1, q.fx + 6.0f, q.fy + 0.4f, q.fz + 6.0f, 0.0f); int folk = 0, dead = 0, wet = 0; for (int k = 0; k < 2600; k++) { tick(0, 0, 0, 0, 0); int n = count(3); if (n > folk) folk = n; n = count(1); if (n > dead) dead = n; for (int i = 1; i < MAX_CLIENTS; i++) if (local_state.players[i].active && bigo_run_target_kind(&local_state, i) == 3 && local_state.players[i].y < -2.7f) wet++; }
        CHECK(folk >= isle_folk(BIGO_ISLE_HAVEN) - 2 && dead <= 1 && wet < 200, "the haven: %d pirates, %d of the dead, %d looks at one in deep water", folk, dead, wet);
        ME->x = x; ME->z = z; ME->y = q.pad[0].y + 0.6f; for (int k = 0; k < 40; k++) tick(0, 0, 0, 0, 0); CHECK(R.story.at == BIGO_AT_SHOP && R.story.sign == BIGO_SIGN_PARTY, "in their hall you are at %d", R.story.at); R.story.money = 5000;
        CHECK(bigo_story_use(&R, &local_state, t) && R.phase == BIGO_PHASE_SHOP && bigo_story_buy(&R, &local_state, 0, t) && R.story.money < 5000, "the smuggler sells nothing"); bigo_story_leave_shop(&R, t);
        ME->x = q.fx; ME->z = q.fz - 20.0f; for (int k = 0; k < 40; k++) tick(0, 0, 0, 0, 0); CHECK(R.story.at == BIGO_AT_NOWHERE, "outside you are at %d", R.story.at);
    }
    if (find(BIGO_ISLE_POST, &q)) {
        begin(1, q.pad[0].x - 48.0f, q.pad[0].y + 0.4f, q.pad[0].z, 270.0f); int men = 0, stars = 0; unsigned from = t, seen = 0; for (int k = 0; k < 3200; k++) { float yaw = (float)(k / 200 % 4) * 90.0f; tick(k % 200 < 120 ? 1 : 0, 0, yaw, 0, 0); int n = count(4); if (n > men) men = n; if (R.story.stars > stars) { stars = R.story.stars; if (!seen) seen = t - from; } }
        printf("  the outpost: %d of The Men, %d stars after %u ms, %d shots\n", men, stars, seen, R.men_shots);
        CHECK(men >= isle_guards(BIGO_ISLE_POST) - 1 && stars >= isle_wanted_stars() && R.men_shots > 0, "the outpost: %d of The Men, %d stars, %d shots", men, stars, R.men_shots);
        for (int k = 0; k < 40 && Q.guards > 0; k++) { for (int i = 1; i < MAX_CLIENTS; i++) if (local_state.players[i].active && local_state.players[i].state != STATE_DEAD && bigo_run_target_kind(&local_state, i) == 4) bigo_run_hit(&R, &local_state, i, 999, t); for (int e = 0; e < 60; e++) tick(0, 0, 0, 0, 0); }
        CHECK(Q.guards == 0 && Q.cleared_n == 1, "%d guards are left after all of them fell", Q.guards);
    }
    if (find(BIGO_ISLE_WOOD, &q)) {
        begin(1, q.pad[0].x, q.pad[0].y + 0.4f, q.pad[0].z + 8.0f, 0.0f); int most = 0; for (int k = 0; k < 2600; k++) { tick(0, 0, 0, 0, 0); int n = count(1); if (n > most) most = n; }
        CHECK(most >= isle_dead(BIGO_ISLE_WOOD, 0, 1) - 3 && count(3) == 0, "the wood by day: %d of the dead (%d are wanted), %d people", most, isle_dead(BIGO_ISLE_WOOD, 0, 1), count(3));
    }
    bigo_city_init_kind(&C, 7919u, BIGO_KIND_PORT);
    if (find(BIGO_ISLE_CAY, &q)) { begin(0, q.x, bigo_isle_land(&C, q.x, q.z) + 0.4f, q.z, 0.0f); R.start_ms = t - 120000u; int most = 0; for (int k = 0; k < 2600; k++) { tick(0, 0, 0, 0, 0); int n = count(1); if (n > most) most = n; } CHECK(most >= 5, "ARCADE lets up on an island: %d of the dead", most); }
}
/* yours do not swim: while you are out they wait, and when you land they are with you */
static void your_horde(void) {
    printf("== your horde ==\n"); bigo_city_init_kind(&C, 7919u, BIGO_KIND_PORT); float X = (float)C.coast * (float)C.pitch; const BigoIsle *w = bigo_isle(&C, 0, 0); BigoIsle q = *w; begin(0, X, 4.3f, 60.0f, 270.0f);
    for (int k = 0; k < 6; k++) bigo_run_raise(&R, BIGO_ALLY_BROOD, 0, X + 6.0f * (float)(k % 3), 4.0f, 70.0f + 5.0f * (float)k, t); for (int k = 0; k < 60; k++) tick(0, 0, 270, 0, 0);
    int n = 0, wet = 0, jumps = 0; float px[BIGO_CLONES_MAX], pz[BIGO_CLONES_MAX]; ME->x = X + 420.0f; ME->y = -1.9f; ME->z = -260.0f; at(ME->x, ME->z); for (int i = 0; i < BIGO_CLONES_MAX; i++) { px[i] = R.clones[i].x; pz[i] = R.clones[i].z; }
    for (int k = 0; k < 900; k++) { tick(0, 0, 270, 0, 0); for (int i = 0; i < BIGO_CLONES_MAX; i++) if (R.clones[i].active) { const BigoClone *c = &R.clones[i]; wet += bigo_city_ground_y(&C, c->x, c->z) < -3.2f && c->y < 0.5f; jumps += hypotf(c->x - px[i], c->z - pz[i]) > 20.0f; px[i] = c->x; pz[i] = c->z; } }
    for (int i = 0; i < BIGO_CLONES_MAX; i++) n += R.clones[i].active; CHECK(n >= 5 && !wet && !jumps, "at sea: %d of them, %d looks at one in deep water, %d jumps", n, wet, jumps);
    ME->x = q.jx1 + 14.0f; ME->z = q.jz; ME->y = bigo_isle_land(&C, ME->x, ME->z) + 0.4f; ME->swims = 0; at(ME->x, ME->z); for (int k = 0; k < 300; k++) tick(0, 0, 270, 0, 0);
    int with = 0; for (int i = 0; i < BIGO_CLONES_MAX; i++) with += R.clones[i].active && hypotf(R.clones[i].x - ME->x, R.clones[i].z - ME->z) < 90.0f; CHECK(with >= n - 1, "landed, %d of %d are with you", with, n);
}
/* out to one in a boat, along the coast of it, and home */
static void a_crossing(void) {
    printf("== a crossing ==\n"); bigo_city_init_kind(&C, 7919u, BIGO_KIND_PORT); BigoPier p; int bz = 0; while (!bigo_pier(&C, bz, &p)) bz++;
    begin(0, p.sx1 + 9.0f, p.y + 0.3f, p.z, 270.0f); for (int k = 0; k < 90; k++) tick(0, 0, 270, 0, 0); int slot = -1; for (int k = 0; k < MAX_BUGGIES; k++) if (local_state.buggies[k].active && local_state.buggies[k].boat && !bigo_boat_decked(local_state.buggies[k].boat)) slot = k; CHECK(slot >= 0, "no boat at the pier"); if (slot < 0) return;
    BuggyState *b = &local_state.buggies[slot]; b->boat = BIGO_BOAT_SKIFF; b->health = bigo_cars_hull(b); b->y = 1.5f; R.sea.afloat[slot] = 0; buggy_try_enter(ME, b); const BigoIsle *w = bigo_isle(&C, 0, 0); BigoIsle q = *w; int ticks = 0; float d = 1e9f;
    for (; ticks < 6000; ticks++) {      /* round nothing: straight for the end of its jetty, the bow kept on it */
        float tx = q.jx0 - 6.0f, tz = q.jz + (float)q.jway * 14.0f, dx = tx - b->x, dz = tz - b->z; d = sqrtf(dx * dx + dz * dz); if (d < 9.0f) break; float want = atan2f(-dx, -dz) * 57.29578f, off = want - b->yaw; while (off > 180) off -= 360; while (off < -180) off += 360;
        if (ticks % 40 == 0) at(b->x, b->z); tick(d < 60.0f ? 0.35f : 1.0f, off > 4 ? -1.0f : off < -4 ? 1.0f : 0, b->yaw, 0, 0);
    }
    CHECK(d < 9.0f && b->health > 0 && ME->in_vehicle, "by boat to %.0f units from the first island's jetty in %.0f s (hull %d)", d, (float)ticks * 0.016f, b->health); printf("  %.0f s to the first island\n", (float)ticks * 0.016f);
}
int main(int argc, char **argv) {
    int say = argc > 1 && !strcmp(argv[1], "say"); rally_rules_install();
    printf("== the sea ==\n"); the_sea((unsigned)story_city(), 0, say); if (say) return 0;
    for (unsigned s = 1; s <= 12; s++) the_sea(s * 7919u, BIGO_KIND_PORT, 0);
    the_sea((unsigned)story_city(), BIGO_KIND_SLAB, 0);      /* COZYTOWN's: the only one with the town */
    printf("  "); for (int k = 0; k < BIGO_ISLES; k++) { printf("%s %d%s", bigo_isle_label(k), g_seen[k], k + 1 < BIGO_ISLES ? ", " : "\n"); CHECK(k == BIGO_ISLE_TOWN ? g_seen[k] == 1 && g_built[k] == 1 : g_seen[k] >= 12 && g_built[k] >= 4, "only %d of %s", g_seen[k], bigo_isle_label(k)); }
    the_rest_as_it_was((unsigned)story_city(), 0); for (unsigned s = 1; s <= 4; s++) the_rest_as_it_was(s * 7919u, BIGO_KIND_PORT);
    a_crossing(); your_horde(); treasure(1); treasure(0); who_is_there();
    printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
