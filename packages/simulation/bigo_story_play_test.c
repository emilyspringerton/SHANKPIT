/* bigo_story_play_test.c -- `make test-bigo-story-play`: somebody plays STORY's mission, THE BLACK CASE, from the bed to the door, headless.
 * The real everything: local_update (legs, guns, cars), the city, witness_ai's zombies and Men, a STORY of bigo_run. Whoever plays is
 * nobody special: they run where they are going and drive at 55. `make sim-bigo-story-play` plays more of them and prints a table.
 *
 * Founder 2026-12-24, of the first version: "the zombies agro too easily theres no way for me to complete the mission they run up to me and
 * then if that doesnt happen it seems like theres no way to avoid agring the men". So this is what has to be possible, and is measured. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "../world/bigo_lots.h"
#include "../world/bigo_ground.h"
#include "witness_ai.h"
#include "sword_world.h"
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
#define J R.story.job
#define ME (&local_state.players[0])
static unsigned t = 1000;
static int say;                       /* print what happens */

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
static float hyp(float ax, float az, float bx, float bz) { return hypotf(ax - bx, az - bz); }
static float facing(float x, float z) { return atan2f(-(x - ME->x), -(z - ME->z)) * 57.29578f; }
static float g_yaw, g_fwd; static int g_shoot;
static void tick(void) {
    t += 16;
    if (bigo_city_needs_refresh(&C, ME->x, ME->z)) { bigo_city_build_at(&C, &L, ME->x, ME->z); load(); }
    local_update(g_fwd, 0, g_yaw, 0, g_shoot, WPN_MAGNUM, 0, 0, 0, 0, 0, 0, NULL, t);
    bigo_run_tick(&R, &local_state, &C, t);
}

/* ---- the player ---------------------------------------------------------------------------------------------------------------------------- */
typedef struct { int paid, dead, secs, hurt, zombies_on_you, men_saw, most_stars, by_men; const char *stuck; } Play;
enum { FOOT = 1, SHOOTS = 2, STOPS = 4 };      /* walks all the way; shoots the dead that come near; looks about for a while where They were told */
static Play g_p; static int g_hp;
static void go(int how) {
    tick();
    if (say && ME->in_vehicle) for (int k = 0; k < MAX_BUGGIES; k++) if (local_state.buggies[k].occupant_player_id == 0) { static int hull; const BuggyState *b = &local_state.buggies[k]; if (b->health < hull) printf("          hull %d -> %d at %.0f,%.0f, %d km/h, crashes %d\n", hull, b->health, b->x, b->z, R.cars.last_crash_kmh, R.cars.crashes); hull = b->health; }
    int hp = ME->health + ME->shield; if (hp < g_hp && say) { int n = 0, near_ = 0; float d0 = 999; for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&local_state, i) == 1) { float d = hypotf(local_state.players[i].x - ME->x, local_state.players[i].z - ME->z); near_ += d < 9; n += witness_ai_zombie_after_hero(i); if (d < d0) d0 = d; } printf("          -%d (men %d) %d zombies at you, %d after you, nearest %.0f, in car %d\n", g_hp - hp, R.hp_men, near_, n, d0, ME->in_vehicle); }
    if (hp < g_hp) { g_p.hurt += g_hp - hp; if (R.hp_men) g_p.by_men += g_hp - hp; } g_hp = hp;
    if (T.stars > g_p.most_stars) g_p.most_stars = T.stars;
    g_p.men_saw += witness_ai_men_watching(&local_state) > 0;
    int best = -1; float bd = 26.0f;
    for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&local_state, i) == 1) {
        const PlayerState *p = &local_state.players[i]; float d = hyp(p->x, p->z, ME->x, ME->z);
        if (d < 8.0f) g_p.zombies_on_you++;
        if (d < bd && fabsf(p->y - ME->y) < 6) { bd = d; best = i; }
    }
    g_shoot = 0;
    if ((how & SHOOTS) && best > 0 && !ME->in_vehicle) { g_yaw = facing(local_state.players[best].x, local_state.players[best].z); g_shoot = (t / 260u) & 1u; g_fwd = 0; }
}
static int over(void) { return ME->health <= 0 || ME->state == STATE_DEAD || R.phase == BIGO_PHASE_DEAD || J.end; }
/* on foot to there, along the streets when it is far; 1 there, 0 over, -1 not got there in time */
static int walk(float x, float z, float near_, int streets, int ms, int how) {
    float lx = ME->x, lz = ME->z; int still = 0, side = 0;
    for (int k = 0; k < ms / 16; k++) {
        if (over()) return 0;
        float d = hyp(x, z, ME->x, ME->z), gx = x, gz = z, wx, wz;
        if (d < near_) { g_fwd = 0; return 1; }
        if (streets && d > 60.0f && bigo_city_route(&C, ME->x, ME->y, ME->z, x, 1e9f, z, &wx, &wz)) { gx = wx; gz = wz; }
        g_yaw = facing(gx, gz) + (side > 0 ? 70.0f : side < 0 ? -70.0f : 0); g_fwd = 1.0f;
        go(how);
        if (k % 30 == 29) { if (hyp(lx, lz, ME->x, ME->z) < 2.0f) { still++; side = still & 1 ? 1 : -1; } else side = 0; lx = ME->x; lz = ME->z; }
    }
    return -1;
}
#define SAY(...) do { if (say) { printf("    %5.1fs %02d:%02d hp %3d+%3d wrenches %d%s  ", (double)(t - t0) * 0.001, day_night_clock_minute_of_day(&local_state.story_clock) / 60, day_night_clock_minute_of_day(&local_state.story_clock) % 60, ME->health, ME->shield, T.stars, T.blind ? " (lost)" : ""); printf(__VA_ARGS__); printf("\n"); } } while (0)
static unsigned t0;
static Play play(unsigned seed, int day, int hour, int how) {
    char saved[96]; snprintf(saved, sizeof saved, "story 1\nmoney 120\nday %d\nminute %d\n", day, hour * 60);
    memset(&g_p, 0, sizeof g_p); begin(seed, day ? saved : NULL); t0 = t; g_hp = 200; g_fwd = 0; g_yaw = ME->yaw; int got;
    #define FAILS(WHY) do { if (!J.end || J.end != BIGO_JOB_PAID) { g_p.stuck = (WHY); SAY("%s at %.0f,%.0f", (WHY), ME->x, ME->z); } goto done; } while (0)
    for (int k = 0; k < 40; k++) go(how);
    float out = (T.home_yaw) * 0.0174533f, ox = T.home_x - sinf(out) * 27.0f, oz = T.home_z - cosf(out) * 27.0f;
    SAY("up, day %d", T.day);
    if ((got = walk(ox, oz, 4, 0, 12000, how)) < 1) FAILS(got ? "in the house" : "died in the house");
    if ((got = walk(J.who_x, J.who_z, 10, 1, 30000, how)) < 1) FAILS(got ? "to her" : "died before her");
    for (int k = 0; k < 60 && !J.on; k++) go(how);
    if (!J.on) FAILS("she does not speak");
    SAY("she speaks");
    g_fwd = 0; for (int k = 0; k < 60 * 13 && J.say_n && !over() && g_p.hurt < 12; k++) go(how);      /* he does not stand there being bitten */
    if (over()) FAILS("died listening");
    if (!(how & FOOT)) {
        if ((got = walk(T.kerb_x, T.kerb_z, 9, 1, 30000, how)) < 1) FAILS(got ? "to the car" : "died before the car");
        int k = bigo_traffic_take(&R, &local_state, 14.0f, t); if (k < 0) FAILS("no car");
        buggy_try_enter(ME, &local_state.buggies[k]); g_fwd = 0; SAY("in the car");
        const BuggyState *b = &local_state.buggies[k]; float lx = b->x, lz = b->z; int back = 0, told = 0, stuck = 0, way = 1;
        for (int n = 0; n < 60 * 6 && hyp(b->x, b->z, T.kerb_x, T.kerb_z) < 25.0f; n++) { ME->in_drive_fwd = -0.8f; ME->in_drive_steer = n > 60 ? 0.7f : 0; go(how); if (over()) FAILS("died in the driveway"); }      /* out of the drive, backwards */
        for (int n = 0; ; n++) {
            if (over()) FAILS("died in the car");
            if (say && n % 300 == 299) SAY("at %.0f,%.0f, %.0f to go, %.0f km/h", b->x, b->z, hyp(J.door_x, J.door_z, b->x, b->z), hypotf(b->vx, b->vz) * 90);
            if (n > 60 * 150) FAILS("the drive");
            if (!ME->in_vehicle) FAILS("out of the car");
            if (b->health <= 75) { SAY("it is on fire"); break; }
            float d = hyp(J.door_x, J.door_z, b->x, b->z); if (d < 85.0f) break;
            bigo_taxi_drive(&C, b, J.door_x, J.door_z, 55, &ME->in_drive_fwd, &ME->in_drive_steer);
            if (n % 90 == 89) { if (hyp(lx, lz, b->x, b->z) < 3.0f && !back) { stuck++; back = 60 + 50 * (stuck % 5); way = stuck & 1 ? 1 : -1; } lx = b->x; lz = b->z; }
            if (back > 0) { back--; ME->in_drive_fwd = -1; ME->in_drive_steer = stuck < 2 ? -ME->in_drive_steer : 0.8f * way; }
            if (J.sprung && !told) { told = 1; SAY("They have been told, %.0f to go", d); if (how & STOPS) for (int q = 0; q < 60 * 6 && !over(); q++) { ME->in_drive_fwd = bigo_cars_kmh(b) > 3 ? -1 : 0; ME->in_drive_steer = 0; go(how); } }
            go(how);
        }
        for (int n = 0; n < 200 && bigo_cars_kmh(b) > 4; n++) { ME->in_drive_fwd = -1; ME->in_drive_steer = 0; go(how); if (over()) FAILS("died in the car"); }
        buggy_try_exit(ME, &local_state.buggies[k]); ME->in_drive_fwd = ME->in_drive_steer = 0; SAY("out of the car, %.0f from the door", hyp(J.door_x, J.door_z, ME->x, ME->z));
    }
    {   /* round to the yard: in at the side it is open on */
        float side = (float)C.pitch * 0.5f, ax, az, bx, bz; bigo_frame_at(&J.door, side, J.door_v + 14.0f, &ax, &az); bigo_frame_at(&J.door, -side, J.door_v + 14.0f, &bx, &bz);
        if (hyp(bx, bz, ME->x, ME->z) < hyp(ax, az, ME->x, ME->z)) { ax = bx; az = bz; }
        if ((got = walk(ax, az, 9, 1, how & FOOT ? 150000 : 40000, how)) < 1) FAILS(got ? "to the yard" : "died before the yard");
        SAY("at the yard");
        if ((got = walk(J.door_x, J.door_z, 6, 0, 20000, how)) < 1) FAILS(got ? "to the door" : "died in the yard");
    }
    SAY("at the door"); g_fwd = 0;
    for (int n = 0; n < 60 * 90 && !over(); n++) { go(how); if (n % 60 == 0) bigo_story_use(&R, &local_state, t); }
    if (J.end != BIGO_JOB_PAID) FAILS(over() ? "died at the door" : "the door stays shut");
    SAY("delivered");
done:
    g_p.paid = J.end == BIGO_JOB_PAID; g_p.dead = ME->health <= 0; g_p.secs = (int)((t - t0) / 1000u);
    return g_p;
}
static int row(const char *name, int n, int day, int hour, int how, int seed) {
    int paid = 0, dead = 0, hurt = 0, secs = 0, saw = 0, on = 0, men = 0; char why[256] = "";
    for (int k = 0; k < n; k++) {
        if (getenv("SAY")) { say = 1; printf("%s, seed %d\n", name, seed + k * 7919); }
        Play p = play((unsigned)(seed + k * 7919), day, hour, how);
        paid += p.paid; dead += p.dead; hurt += p.hurt; men += p.by_men; secs += p.paid ? p.secs : 0; saw += p.men_saw; on += p.zombies_on_you;
        if (p.stuck && strlen(why) < 200) { strcat(why, "; "); strcat(why, p.stuck); }
    }
    printf("  %-44s %2d of %2d delivered in %3d s, %2d died; hurt %3d (%3d by The Men); a zombie at you %4.1f s, in Their sight %4.1f s%s\n", name, paid, n, paid ? secs / paid : 0, dead, hurt / n, men / n, on * 0.016 / n, saw * 0.016 / n, why);
    fflush(stdout);
    return paid;
}

/* so many wrenches, They come, and he goes round a few corners and sits down behind a house: how long until nobody is after him; -1 dead, -2 still */
static int lose_them(unsigned seed, int hour, int stars) {
    char saved[96]; snprintf(saved, sizeof saved, "story 1\nmoney 120\nday 3\nminute %d\n", hour * 60);
    memset(&g_p, 0, sizeof g_p); begin(seed, saved); t0 = t; g_hp = 200; g_fwd = 0; g_yaw = ME->yaw;
    walk(J.who_x, J.who_z, 14, 1, 20000, 0);
    bigo_story_wanted(&R, ME->x, ME->y, ME->z, stars, t);
    for (int k = 0; k < 60 * 6 && !over(); k++) go(0);
    unsigned from = t; SAY("on the run");
    static const float to[4][2] = { { 1, 0 }, { 1, 1 }, { 2, 1 }, { 2, 2 } };
    for (int k = 0; k < 4 && !over() && T.stars; k++) {
        float gx = T.home_x + (seed & 1 ? 1 : -1) * to[k][0] * (float)C.pitch, gz = T.home_z + (seed & 2 ? 1 : -1) * to[k][1] * (float)C.pitch;
        walk(gx, gz, 45, 1, 25000, 0); SAY("round corner %d", k + 1);
    }
    g_fwd = 0; for (int k = 0; k < 60 * 60 && !over() && T.stars; k++) go(0);
    SAY("%s", over() ? "dead" : T.stars ? "still" : "nobody"); return over() ? -1 : T.stars ? -2 : (int)((t - from) / 1000u);
}
static int loses(int n, int hour, int stars) {
    int got = 0, secs = 0, dead = 0;
    for (int k = 0; k < n; k++) { if (getenv("SAY")) { say = 1; printf("lose %d, seed %d\n", stars, k + 1); } int q = lose_them((unsigned)(k + 1), hour, stars); got += q >= 0; dead += q == -1; secs += q > 0 ? q : 0; }
    printf("  %d wrench%s on foot at %02d:00: %d of %d got away, in %d s; %d died\n", stars, stars > 1 ? "es" : "", hour, got, n, got ? secs / got : 0, dead); fflush(stdout);
    return got;
}

/* The Men are in the street because of you, or not at all: nobody has called them, none; they have just lost you, they look round and go */
typedef struct { int before, left, secs, popped, still; } Street;
static Street street(unsigned seed, int stars) {
    Street q; memset(&q, 0, sizeof q); char saved[96]; snprintf(saved, sizeof saved, "story 1\nmoney 120\nday 3\nminute %d\n", 23 * 60);
    begin(seed, saved); t0 = t; g_hp = 200; g_fwd = 0; g_yaw = ME->yaw; walk(J.who_x, J.who_z, 14, 1, 20000, 0);
    #define SAFE() (ME->health = 100, ME->shield = 100, ME->state = STATE_ALIVE)
    #define MEN(I) (bigo_run_target_kind(&local_state, I) == 4 && !local_state.players[I].in_vehicle)
    for (int k = 0; k < 60 * 40; k++) { SAFE(); go(0); int n = 0; for (int i = 1; i < MAX_CLIENTS; i++) n += MEN(i); if (n > q.before && !T.stars) q.before = n; }
    bigo_story_wanted(&R, ME->x, ME->y, ME->z, stars, t);
    for (int k = 0; k < 60 * 40; k++) { SAFE(); go(0); }
    T.heat = 0;      /* and they have lost you */
    float x[MAX_CLIENTS], z[MAX_CLIENTS], dist[MAX_CLIENTS]; int was[MAX_CLIENTS], still[MAX_CLIENTS]; memset(was, 0, sizeof was); memset(still, 0, sizeof still);
    for (int k = 0; k < 60 * 90; k++) {
        SAFE(); go(0); T.heat = 0; int n = 0;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            const PlayerState *p = &local_state.players[i]; int is = MEN(i);
            if (was[i] && !is && p->state != STATE_DEAD && dist[i] < 60.0f) q.popped++;
            if (is) { still[i] = was[i] && hyp(x[i], z[i], p->x, p->z) < 0.02f ? still[i] + 1 : 0; if (still[i] > q.still) q.still = still[i]; x[i] = p->x; z[i] = p->z; dist[i] = hyp(p->x, p->z, ME->x, ME->z); n++; }
            was[i] = is;
        }
        if (k == 0) q.left = n;
        if (n) q.secs = k / 60 + 1;
    }
    if (say) printf("  seed %u, %d wrenches: %d before; %d when they lost you, gone in %d s, %d before your eyes, stood %d s at most\n", seed, stars, q.before, q.left, q.secs, q.popped, q.still / 60);
    return q;
}

/* ---- who notices you: a street, one of the dead so far off, and you: walking by, crouched, firing --------------------------------------------- */
static int notices(int hour, float far_, int walks, int low, int shot, int away) {
    char saved[96]; snprintf(saved, sizeof saved, "story 1\nmoney 120\nday 2\nminute %d\n", hour * 60);
    begin(5, saved); for (int k = 0; k < 10; k++) tick();
    float sx = T.kerb_x, sz = T.kerb_z, best = 0, ux = 1, uz = 0;      /* the way the street runs from your kerb */
    for (int a = 0; a < 4; a++) { float n = 0, y; while (n < 80 && bigo_city_street_y(&C, sx + (a == 0 ? n : a == 1 ? -n : 0), sz + (a == 2 ? n : a == 3 ? -n : 0), &y)) n += 4; if (n > best) { best = n; ux = a == 0 ? 1 : a == 1 ? -1 : 0; uz = a == 2 ? 1 : a == 3 ? -1 : 0; } }
    for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(&local_state, i)) witness_ai_despawn_body(&local_state, i);
    float zx = sx + ux * far_, zz = sz + uz * far_, zy = bigo_city_ground_y(&C, zx, zz), hy = bigo_city_ground_y(&C, sx, sz); int z = witness_ai_spawn_zombie(&local_state, zx, zy + 1, zz, t), after = 0;
    for (int n = 0; n < 60 * 3 && !after; n++) {
        local_state.players[z].x = zx; local_state.players[z].z = zz; local_state.players[z].yaw = atan2f(sx - zx, sz - zz) * 57.29578f + (away ? 180.0f : 0); ME->x = sx; ME->z = sz; if (n == 0) ME->y = hy + 1; ME->health = 100;
        t += 16; local_update(walks ? 1.0f : 0, 0, facing(zx, zz) + 90.0f, 0, shot && n > 60 && (n & 16), WPN_MAGNUM, 0, low, 0, 0, 0, 0, NULL, t); bigo_run_tick(&R, &local_state, &C, t);
        after = n > 5 && witness_ai_zombie_after_hero(z);
    }
    return after;
}

/* a minute and a half about your own streets, on foot or standing about, no gun: how many of the dead come after you, and what it costs */
static int strolls(int n, int hour, int stands) {
    int came = 0, hurt = 0, dead = 0, at = 0;
    for (int k = 0; k < n; k++) {
        char saved[96]; snprintf(saved, sizeof saved, "story 1\nmoney 120\nday 2\nminute %d\n", hour * 60);
        memset(&g_p, 0, sizeof g_p); begin((unsigned)(40 + k), saved); t0 = t; g_hp = 200; g_fwd = 0; J.next = 99; unsigned char on[MAX_CLIENTS] = { 0 };
        float x0 = T.home_x + (float)(k % 3 - 1) * (float)C.pitch, z0 = T.home_z + (float)(k % 2) * (float)C.pitch, y0; for (int q = 0; q < 200 && !bigo_city_street_y(&C, x0, z0, &y0); q++) x0 += 1.0f;
        ME->x = x0; ME->z = z0; ME->y = y0 + 1.0f; int leg = 0;
        for (int f = 0; f < 60 * 90 && !over(); f++) {
            if (!stands) { static const float to[4][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { 0, 0 } }; float gx = x0 + to[leg][0] * (float)C.pitch, gz = z0 + to[leg][1] * (float)C.pitch, wx, wz;
                if (hyp(gx, gz, ME->x, ME->z) < 40.0f) leg = (leg + 1) % 4;
                if (bigo_city_route(&C, ME->x, ME->y, ME->z, gx, 1e9f, gz, &wx, &wz)) { gx = wx; gz = wz; } g_yaw = facing(gx, gz); g_fwd = 1.0f; }
            go(0); for (int i = 1; i < MAX_CLIENTS; i++) { int a = witness_ai_zombie_after_hero(i); came += a && !on[i]; on[i] = (unsigned char)a; }
        }
        hurt += g_p.hurt; dead += over(); at += g_p.zombies_on_you;
    }
    printf("  %s at %02d:00, 90 s: %.1f of the dead come after you, %.1f s with one at you, hurt %d; %d of %d died\n", stands ? "standing about" : "walking about", hour, (double)came / n, at * 0.016 / n, hurt / n, dead, n); fflush(stdout);
    return hurt / n;
}

int main(int argc, char **argv) {
    rally_rules_install(); phys_set_street_car_rules(street_car_pm); sword_world_install(&local_state);
    if (argc > 1 && !strcmp(argv[1], "one")) { say = 1; Play p = play(argc > 5 ? (unsigned)atoi(argv[5]) : 1u, atoi(argv[2]), atoi(argv[3]), atoi(argv[4])); printf("paid %d dead %d %d s hurt %d\n", p.paid, p.dead, p.secs, p.hurt); return 0; }
    int n = argc > 2 && !strcmp(argv[1], "sim") ? atoi(argv[2]) : 0;
    if (n) {
        row("the first morning, by car", n, 0, 8, 0, 11); row("day 2, by car", n, 2, 9, 0, 12); row("day 2, by car, shoots zombies", n, 2, 9, SHOOTS, 13); row("day 2, by car, stops when They are told", n, 2, 9, STOPS, 14);
        row("day 2, on foot", n, 2, 9, FOOT, 15); row("day 5, by car", n, 5, 12, 0, 16); row("dusk, by car", n, 2, 19, 0, 17); row("night, by car", n, 2, 23, 0, 18); row("night, on foot, shoots", n, 2, 23, FOOT | SHOOTS, 19);
        for (int k = 1; k <= 4; k++) loses(n, 11, k);
        loses(n, 23, 2);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "stroll")) { for (int k = 0; k < 6; k++) strolls(8, k / 2 == 0 ? 11 : k / 2 == 1 ? 19 : 23, k & 1); return 0; }
    if (argc > 1 && !strcmp(argv[1], "street")) { say = 1; for (int k = 1; k <= 4; k++) for (int w = 1; w <= 3; w += 2) street((unsigned)k, w); return 0; }
    if (argc > 1 && !strcmp(argv[1], "lose")) { for (int k = 1; k <= 4; k++) loses(8, 11, k); loses(8, 23, 2); return 0; }
    static const struct { int hour; float far_; int walks, low, shot, away, want; const char *say; } q[] = {
        { 10, 20, 1, 0, 0, 0, 0, "by day you walk past" }, { 10, 11, 1, 0, 0, 0, 1, "but not under its nose" }, { 10, 11, 1, 0, 0, 1, 0, "behind its back, you do" }, { 10, 11, 1, 1, 0, 0, 0, "and crouched" }, { 10, 40, 0, 0, 1, 0, 1, "a shot it hears" },
        { 23, 20, 1, 0, 0, 0, 1, "at night it sees farther" }, { 23, 40, 1, 0, 0, 0, 0, "but not for ever" }, { 23, 20, 1, 1, 0, 0, 0, "and not somebody crouched" } };
    for (int k = 0; k < 8; k++) { int got = notices(q[k].hour, q[k].far_, q[k].walks, q[k].low, q[k].shot, q[k].away); CHECK(got == q[k].want, "%s: %.0f away at %02d:00, %d", q[k].say, q[k].far_, q[k].hour, got); }
    CHECK(row("the first morning, by car", 4, 0, 8, 0, 11) == 4, "anybody's first mission");
    CHECK(row("day 2, by car", 4, 2, 9, 0, 12) == 4, "by day");
    CHECK(row("day 2, on foot", 4, 2, 9, FOOT, 15) >= 3, "on foot"); CHECK(row("night, by car", 4, 2, 23, 0, 18) >= 3, "even by night");
    CHECK(strolls(4, 11, 0) < 60, "you can be about by day without a gun"); CHECK(loses(4, 11, 1) == 4, "one wrench is lost by walking away from it"); CHECK(loses(4, 11, 2) >= 2, "two take some doing");
    {   int before = 0, left = 0, late = 0, popped = 0, still = 0;
        for (int k = 1; k <= 3; k++) { Street a = street((unsigned)k, k == 2 ? 3 : 1); before += a.before; left += a.left; if (a.secs > late) late = a.secs; popped += a.popped; if (a.still > still) still = a.still; }
        printf("  The Men: %d in the street before anybody called; %d when they lost you, the last gone after %d s; stood %d s at most\n", before, left, late, still / 60);
        CHECK(before == 0, "none of The Men stands in the street before he is called (%d)", before); CHECK(left > 2, "they had come (%d)", left);
        CHECK(late < 60 && still < 60 * 16, "they look round and go: the last after %d s, stood %d s at most", late, still / 60); CHECK(!popped, "and not before your eyes (%d)", popped);
    }
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
