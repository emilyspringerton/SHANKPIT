/* bigo_counsel_test.c -- `make test-bigo-counsel`: STORY's second mission, BLACK DUCK, from the lobby of PLANK LEGAL to the morning after, headless
 * (bigo_counsel.h). The real city and its boxes, real legs and wheels, the office with everybody in it, THE DUCK and his eggs.
 *
 * And one thing that must not get better. Founder 2026-12-25: "YOU MUST NOT FIX THE PART WHERE HE LOOKS LIKE HE IS RANDOMLY FIRING AT HIS CREW OR
 * AT THE PLAYER ITS META NEXT LEVEL". who_is_it() counts it: he fires the most, and he fires past his own people. */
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
int story_city(void); int gunn_line(int); int gunn_lines(int); int gunn_num(int); int shell_again_ms(void); int shell_rite(int, int); char *shell_note(int, int); char *job_goal(int, int); char *job_say(int); char *bigo_office_name(int); char *bigo_shop_name(int); int duck_egg_black(int); int story_good_price(int); int office_guard_pct(void); int street_car_pm(int, int); int bigo_director_kill_memory_ms(void);
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static CustomLevelData L;
static BigoCity C;
static BigoRun R;
#define T R.story
#define J R.story.job
#define G R.story.counsel
#define D R.duck
#define O R.office
#define S local_state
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
static float hyp(float ax, float az, float bx, float bz) { return hypotf(ax - bx, az - bz); }
static float facing(float x, float z) { return atan2f(-(x - ME->x), -(z - ME->z)) * 57.29578f; }
static float g_yaw, g_fwd; static int g_shoot;
static void tick(void) {
    t += 16;
    if (bigo_city_needs_refresh(&C, ME->x, ME->z)) { bigo_city_build_at(&C, &L, ME->x, ME->z); load(); }
    local_update(g_fwd, 0, g_yaw, 0, g_shoot, WPN_MAGNUM, 0, 0, 0, 0, 0, 0, NULL, t);
    bigo_run_tick(&R, &local_state, &C, t);
}


/* ---- who is it? A day at the office with the dead about, and who fires at them, past whom ------------------------------------------------------------ */
static void who_is_it(void) {
    begin(7, "story 1\nday 5\nminute 540\n"); BigoOffice b; CHECK(bigo_block_office(&C, 0, -2, &b) && !strcmp(bigo_office_name(b.name), "PLANK LEGAL"), "the lawyers over the crossing from your block");
    float x, z; bigo_office_at(&b, 0, -30, &x, &z); bigo_city_build_at(&C, &L, x, z); load(); int shots[BIGO_FOLK_MAX] = { 0 }, past[BIGO_FOLK_MAX] = { 0 }, all = 0, hits = 0, off = 0;
    for (int m = 420; m < 1140; m++) {
        int at = day_night_clock_minute_of_day(&S.story_clock); day_night_clock_tick(&S.story_clock, (m - at + 1440) % 1440);
        for (int k = 0; k < 90; k++) {
            t += 33; if (m % 5 == 0 && !k) { float a = (float)(rand() % 628) * 0.01f, zx = x + sinf(a) * 60, zz = z + cosf(a) * 60; witness_ai_spawn_zombie(&S, zx, bigo_city_ground_y(&C, zx, zz) + 0.3f, zz, t); }
            ME->x = x; ME->z = z; ME->y = bigo_city_ground_y(&C, x, z); ME->health = 100; ME->state = STATE_ALIVE;
            for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active && witness_ai_role_for_player(i) == WITNESS_AI_ROLE_ZOMBIE) {      /* they make for whoever is nearest */
                PlayerState *p = &S.players[i]; float bx = x, bz = z, bd = 1e9f;
                for (int q = 0; q < O.n; q++) if (O.folk[q].state != FOLK_GONE && O.folk[q].state != FOLK_DOWN) { float d = hyp(O.folk[q].wx, O.folk[q].wz, p->x, p->z); if (d < bd) { bd = d; bx = O.folk[q].wx; bz = O.folk[q].wz; } }
                float d = hyp(bx, bz, p->x, p->z) + 0.01f; if (d > 4) { p->x += (bx - p->x) / d * 0.25f; p->z += (bz - p->z) / d * 0.25f; } if (p->health <= 0 || !(rand() % 4000)) witness_ai_despawn_body(&S, i);
            }
            int fx0 = R.fx_head; bigo_office_tick(&R, &S, &C, t, 0.033f);
            for (int q = 0; q < O.n; q++) {
                const BigoFolk *f = &O.folk[q]; if (!f->shot || f->foe <= 0) continue;
                const PlayerState *p = &S.players[f->foe]; shots[q]++; all++;
                for (int n = fx0; n != R.fx_head; n = (n + 1) % BIGO_FX_MAX) { const BigoFx *e = &R.fx[n]; if (e->kind != BIGO_FX_SHOT || fabsf(e->x0 - f->wx) > 0.01f) continue; if (e->radius > 0.5f) hits++; else off += fabsf(e->x1 - p->x - 3.0f) < 0.6f && fabsf(e->z1 - p->z + 3.0f) < 0.6f; }
                float lx = p->x + 3 - f->wx, lz = p->z - 3 - f->wz, l = hypotf(lx, lz); lx /= l; lz /= l;
                for (int o = 0; o < O.n; o++) if (o != q && O.folk[o].state != FOLK_GONE) { float al = (O.folk[o].wx - f->wx) * lx + (O.folk[o].wz - f->wz) * lz, by = fabsf((O.folk[o].wx - f->wx) * lz - (O.folk[o].wz - f->wz) * lx); if (al > 0 && al < l && by < 2.0f) { past[q]++; break; } }
            }
        }
    }
    int most = 0; for (int q = 0; q < O.n; q++) if (shots[q] > shots[most]) most = q;
    printf("  a day at the office: %d shots, %d of them his, %d past a colleague; %d hit, %d go three units wide\n", all, shots[BIGO_COUNSEL], past[BIGO_COUNSEL], hits, off);
    CHECK(most == BIGO_COUNSEL && O.folk[BIGO_COUNSEL].job == CITIZEN_JOB_SECURITY && shots[BIGO_COUNSEL] * 10 > all * 6, "he is the one who is always shooting: %d of %d", shots[BIGO_COUNSEL], all);
    CHECK(past[BIGO_COUNSEL] > 0, "and he looks as if he were shooting at his own people. LEAVE THAT ALONE (bigo_office_fires)");
    CHECK(office_guard_pct() == 72 && off > all / 10 && off < all / 2, "one in four goes wide, by as much as ever: %d of %d. LEAVE THAT ALONE", off, all);
}

/* ---- the player ------------------------------------------------------------------------------------------------------------------------------------- */
static int g_blocked, g_steps; static float g_block_x, g_block_z;
/* is he in something? a box between the knee and the head */
static const Box *in_the_way(float x, float y, float z, float r) {
    for (int i = 0; i < map_count; i++) { const Box *b = &map_geo[i]; if (b->y - b->h * 0.5f < y + 5.5f && b->y + b->h * 0.5f > y + 0.95f && fabsf(b->x - x) < b->w * 0.5f + r && fabsf(b->z - z) < b->d * 0.5f + r) return b; }
    return NULL;
}
static void go(void) {
    tick(); ME->health = 100; ME->state = STATE_ALIVE; T.heat = 0;
    if (G.shown && (G.stage == BIGO_GUNN_OUT || G.stage == BIGO_GUNN_IN) && G.w < G.n - (G.stage == BIGO_GUNN_IN)) { g_steps++; if (in_the_way(G.him.wx, G.him.wy, G.him.wz, 0.6f)) { if (!g_blocked) { g_block_x = G.him.wx; g_block_z = G.him.wz; } g_blocked++; } }
}
static int say; static void tell(const char *w) { if (say) printf("    %5.1fs %s: stage %d, you %.0f,%.0f, him %.0f,%.0f, ring %.0f,%.0f, drop %.0f,%.0f duck %d\n", t * 0.001, w, G.stage, ME->x, ME->z, G.him.wx, G.him.wz, G.ring[0], G.ring[2], G.drop[0], G.drop[2], D.state); }
static int walk(float x, float z, float near_, int streets, int secs) {
    float lx = ME->x, lz = ME->z; int still = 0, side = 0;
    for (int k = 0; k < secs * 60; k++) {
        float d = hyp(x, z, ME->x, ME->z), gx = x, gz = z, wx, wz;
        if (d < near_) { g_fwd = 0; return 1; }
        if (streets && d > 60.0f && bigo_city_route(&C, ME->x, ME->y, ME->z, x, 1e9f, z, &wx, &wz)) { gx = wx; gz = wz; }
        g_yaw = facing(gx, gz) + (side > 0 ? 70.0f : side < 0 ? -70.0f : 0); g_fwd = 1.0f; go();
        if (k % 30 == 29) { if (hyp(lx, lz, ME->x, ME->z) < 2.0f) { still++; side = still & 1 ? 1 : -1; } else side = 0; lx = ME->x; lz = ME->z; }
    }
    g_fwd = 0; return 0;
}
static int drive(int k, float x, float z, float near_, int secs) {
    const BuggyState *b = &S.buggies[k]; float lx = b->x, lz = b->z; int back = 0, stuck = 0;
    for (int n = 0; n < secs * 60; n++) {
        float d = hyp(x, z, b->x, b->z); if (!ME->in_vehicle) return 0;
        if (d < near_) { for (int q = 0; q < 240 && bigo_cars_kmh(b) > 2; q++) { ME->in_drive_fwd = -1; ME->in_drive_steer = 0; go(); } ME->in_drive_fwd = 0; return 1; }
        bigo_taxi_drive(&C, b, x, z, d < 45 ? 16 : 50, &ME->in_drive_fwd, &ME->in_drive_steer);
        if (n % 90 == 89) { if (hyp(lx, lz, b->x, b->z) < 3.0f && !back) { stuck++; back = 60 + 50 * (stuck % 5); } lx = b->x; lz = b->z; }
        if (back > 0) { back--; ME->in_drive_fwd = -1; ME->in_drive_steer = stuck < 2 ? -ME->in_drive_steer : stuck & 1 ? 0.8f : -0.8f; }
        S.buggies[k].health = bigo_cars_hull(b); go(); if (say > 1 && n % 120 == 0) printf("      car %.0f,%.0f y %.1f yaw %.0f %d km/h, %.0f to go; pad %.1f %.1f\n", b->x, b->z, b->y, b->yaw, bigo_cars_kmh(b), d, ME->in_drive_fwd, ME->in_drive_steer);
    }
    return 0;
}
static void idle(int ms) { g_fwd = 0; for (int k = 0; k < ms / 16; k++) go(); }
static void put(float x, float z) { if (bigo_city_needs_refresh(&C, x, z)) { bigo_city_build_at(&C, &L, x, z); load(); } ME->x = x; ME->z = z; ME->y = bigo_city_ground_y(&C, x, z) + 0.3f; ME->vx = ME->vy = ME->vz = 0; T.next_look_ms = 0; }
static int a_car_at(float x, float y, float z, float yaw) { y = bigo_city_ground_y(&C, x, z); for (int k = 0; k < MAX_BUGGIES; k++) if (S.buggies[k].active && k != T.car - 1 && hyp(S.buggies[k].x, S.buggies[k].z, x, z) < 14) S.buggies[k].active = 0; return bigo_cars_put(&R, &S, 4242u, 1, 15, x, y, z, yaw); }
static int egg(int black) { for (int k = 0; k < BIGO_EGGS_MAX; k++) if (D.eggs[k].state == BIGO_EGG_SITS && !D.eggs[k].black == !black) return k + 1; return 0; }
static int breaks(int black, int weapon) { for (int n = 0; n < 60 * 150 && !egg(black); n++) { D.hp = S.players[D.slot].health = D.max_hp; go(); } int e = egg(black); if (e) bigo_duck_hit_egg(&R, e, 100, weapon, t); return e; }
static const char *const AGAIN = "story 1\nmoney 500\nowns 1\nday 3\nminute 600\njob 1\njobs 5\njobday 2\n";
static void reload(void) { char b[2560]; CHECK(bigo_story_save(&R, &S, b, sizeof b) > 0, "saved"); int keep = G.stage, next = J.next; begin(3, b); for (int k = 0; k < 4; k++) tick(); CHECK(J.next == next && (next != BIGO_COUNSEL_JOB || G.stage == (keep < BIGO_GUNN_WANTS ? 0 : keep)), "and read again: job %d stage %d, it was %d", J.next, G.stage, keep); }

int main(int argc, char **argv) {
    (void)argv; say = argc - 1; rally_rules_install(); phys_set_street_car_rules(street_car_pm); sword_world_install(&local_state);
    if (!say) { printf("== who is it ==\n"); who_is_it(); }

    printf("== the lobby ==\n");
    begin(1, "story 1\nmoney 500\nday 3\nminute 600\njob 0\n"); idle(300); CHECK(!G.open && J.state == 0 && J.who, "first things first: she waits, and nobody asks for you at the office");
    begin(1, "story 1\nmoney 500\nday 3\nminute 600\njob 1\njobs 5\njobday 4\n"); idle(300); CHECK(!G.open && J.state == -1 && J.next == 1, "not before tomorrow");
    begin(1, AGAIN); idle(300); CHECK(G.open && G.placed == 1 && G.stage == BIGO_GUNN_WAITS && J.state == 0 && !strcmp(job_goal(1, 0), "PLANK LEGAL WANTS A WORD"), "today: placed %d, stage %d", G.placed, G.stage);
    float x, y, z; CHECK(bigo_counsel_where(&R, &x, &y, &z) && hyp(x, z, G.door[0], G.door[2]) < 1, "and where: the office's door");
    CHECK(G.bx == 0 && G.bz == -2 && !strcmp(bigo_shop_name(G.shop.what), "NOODLES") && G.drop[2] - G.ring[2] < -2.3f * (float)C.pitch && G.drop[2] - G.ring[2] > -3.7f * (float)C.pitch, "noodles, three streets north (%.0f %.0f from the office's kerb)", G.drop[0] - G.ring[0], G.drop[2] - G.ring[2]);
    if (say) { float ax, az, bx, bz, y1; bigo_office_at(&G.at, 0, -14, &ax, &az); bigo_office_at(&G.at, 7.6f, 3.4f, &bx, &bz); printf("    path %.1f,%.1f door %.1f,%.1f,%.1f his post %.1f,%.1f kerb %.1f,%.1f,%.1f\n", ax, az, G.door[0], G.door[1], G.door[2], bx, bz, G.pick[0], G.pick[1], G.pick[2]); bigo_frame_at(&G.shop.at, G.shop.u, G.shop.v - 6, &ax, &az); y1 = bigo_city_ground_y(&C, ax, az); printf("    shop: before it %.1f,%.1f,%.1f seat %.1f,%.1f,%.1f ring %.1f,%.1f,%.1f; the case's door %.1f,%.1f,%.1f home %.1f,%.1f,%.1f\n", ax, y1, az, G.seat[0], G.seat[1], G.seat[2], G.drop[0], G.drop[1], G.drop[2], J.door_x, J.door_y, J.door_z, T.home_x, T.home_y, T.home_z); }
    { int m; float px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY]; bigo_taxi_way(&C, G.ring[0], G.ring[2], 999, G.drop[0], G.drop[2], px, pz, BIGO_TAXI_WAY, &m); printf("  %d m to the noodle shop\n", m); CHECK(m > 200 && m < 700, "a drive, not an expedition: %d m", m); }
    /* he is there at night too, and the night guard has the other door */
    put(G.pick[0] - 90, G.ring[2]); day_night_clock_tick(&S.story_clock, 13 * 60); idle(3000);      /* (from up the street: he does his rounds, and speaks to whoever he comes by) */
    { const BigoFolk *f = &O.folk[BIGO_COUNSEL]; CHECK(O.on && O.stays && f->state != FOLK_GONE, "at eleven at night he is still there: %d %d %d", O.on, O.stays, f->state);
      int close_ = 0; for (int k = 0; k < 60 * 40; k++) { go(); const BigoFolk *q = &O.folk[13]; close_ += q->state == FOLK_DOES && q->what == DO_WORK && f->state == FOLK_DOES && f->what == DO_WORK && hyp(f->wx, f->wz, q->wx, q->wz) < 2; } CHECK(!close_, "and nobody stands in his shoes (%d)", close_);
      int up = f->state != FOLK_GONE && f->state != FOLK_DOWN;      /* (the dead are about: he may be on the floor just now, and then it is the door) */
      CHECK(bigo_counsel_where(&R, &x, &y, &z) && hyp(x, z, up ? f->wx : G.door[0], up ? f->wz : G.door[2]) < 0.1f, "the mark is over his head: him %.0f %.0f state %d, the mark %.0f %.0f", f->wx, f->wz, f->state, x, z); }

    printf("== you walk in ==\n");
    begin(2, AGAIN); idle(200); put(G.pick[0], G.pick[2]); idle(600);
    { float ax, az; bigo_office_at(&G.at, 0, -20, &ax, &az); CHECK(walk(ax, az, 3, 0, 12), "to the path"); bigo_office_at(&G.at, 0, 4, &ax, &az);
      for (int k = 0; k < 600 && G.stage == BIGO_GUNN_WAITS; k++) { g_yaw = facing(ax, az); g_fwd = hyp(ax, az, ME->x, ME->z) > 2; go(); } g_fwd = 0; }
    CHECK(G.stage == BIGO_GUNN_OUT && J.say == gunn_line(0) && J.say_n && !strcmp(job_say(J.say), "THOSE WERE NOT AIMED AT YOU."), "he speaks: stage %d line %d", G.stage, J.say);
    tick(); CHECK(O.folk[BIGO_COUNSEL].state == FOLK_GONE && G.shown, "there is one of him, not two"); reload(); CHECK(!G.shown && G.stage == 0, "a save with him on the way: he is back at his door");

    printf("== the whole of it, on foot and at the wheel ==\n");
    begin(2, AGAIN); idle(200); put(G.pick[0], G.pick[2]); idle(400); bigo_office_at(&G.at, 0, -6, &x, &z); walk(x, z, 3, 0, 12); bigo_office_at(&G.at, 1, 4, &x, &z); walk(x, z, 3, 0, 8); idle(100); CHECK(G.stage == BIGO_GUNN_OUT, "hello: %d", G.stage);
    unsigned t0 = t; while (G.stage == BIGO_GUNN_OUT && t - t0 < 30000) go(); CHECK(G.stage == BIGO_GUNN_KERB && t - t0 < 14000, "he is at the kerb in %.1f s", (double)(t - t0) * 0.001);
    CHECK(!g_blocked && g_steps > 60, "and went through nothing: %d of %d steps, first at %.1f %.1f", g_blocked, g_steps, g_block_x, g_block_z); g_blocked = g_steps = 0;
    CHECK(!in_the_way(G.ring[0], G.ring[1], G.ring[2], 2.5f) && !in_the_way(G.drop[0], G.drop[1], G.drop[2], 2.5f), "there is room for a car in both rings");
    /* one of the dead by the kerb: he fires, from here too */
    { int z1 = witness_ai_spawn_zombie(&S, G.pick[0] + 22, G.pick[1] + 1, G.pick[2] + 6, t); unsigned was = G.shot_ms; for (int k = 0; k < 400 && z1 > 0 && G.shot_ms == was; k++) go(); CHECK(z1 > 0 && G.shot_ms != was, "he has his gun with him"); if (z1 > 0) witness_ai_despawn_body(&S, z1); }
    int k = a_car_at(G.ring[0] - 60, 0, G.ring[2], 270); CHECK(k >= 0, "a car");
    put(S.buggies[k].x + 5, S.buggies[k].z); buggy_try_enter(ME, &S.buggies[k]); idle(100); CHECK(ME->in_vehicle && G.stage == BIGO_GUNN_KERB, "you have a car, and he waits");
    tell("at the wheel"); CHECK(drive(k, G.ring[0], G.ring[2], 8, 60), "to his kerb"); idle(1500); CHECK(G.stage == BIGO_GUNN_RIDES && J.say == gunn_line(1), "in he gets: stage %d, %.1f from the ring's middle", G.stage, hyp(S.buggies[k].x, S.buggies[k].z, G.ring[0], G.ring[2]));
    CHECK(bigo_counsel_rides(&R) && bigo_counsel_where(&R, &x, &y, &z) && hyp(x, z, G.drop[0], G.drop[2]) < 0.1f, "the mark is at the noodle shop");
    t0 = t; int half = 0; for (int n = 0; n < 4 && !half; n++) { drive(k, G.drop[0], G.drop[2] - (n ? 0.0f : 4.0f) /* (short of it: there is a bench between there and the door) */, 6, 120); half = 1; } int secs = (int)(t - t0) / 1000;
    idle(600); CHECK(G.half, "he has talked on the way"); CHECK(G.stage == BIGO_GUNN_IN || G.stage == BIGO_GUNN_EATS, "there, in %d s: stage %d", secs, G.stage); printf("  the drive takes %d s\n", secs);
    t0 = t; while (G.stage == BIGO_GUNN_IN && t - t0 < 20000) go(); CHECK(G.stage == BIGO_GUNN_EATS && !g_blocked, "he sits down, %.1f s, %d of %d steps in something, first at %.1f %.1f", (double)(t - t0) * 0.001, g_blocked, g_steps, g_block_x, g_block_z);
    CHECK(in_the_way(G.seat[0], G.seat[1] - 0.6f, G.seat[2], 0.1f), "on a stool, not on air");
    CHECK(!strcmp(job_goal(1, J.state), "GO IN AND SIT WITH HIM"), "you too");
    buggy_try_exit(ME, &S.buggies[k]); idle(300);
    { float ax, az; const BigoFrame *f = &G.shop.at; bigo_frame_at(f, G.shop.u, G.shop.v - 5, &ax, &az); CHECK(walk(ax, az, 3, 0, 20), "to the door"); bigo_frame_at(f, G.shop.u, G.shop.v + 24, &ax, &az); ME->health = 30; CHECK(walk(ax, az, 3, 0, 12), "in"); }
    ME->health = 30; idle(4000); CHECK(G.stage == BIGO_GUNN_WANTS && J.say >= gunn_line(4), "he says what he wants: stage %d, %.1f from him", G.stage, hyp(ME->x, ME->z, G.seat[0], G.seat[2]));
    CHECK(!strcmp(job_goal(1, J.state), "BRING HIM A BLACK DUCK EGGSHELL") && !bigo_counsel_where(&R, &x, &y, &z), "and nobody marks where");
    idle(20000); CHECK(!J.say_n && G.shown, "he goes on eating"); put(G.drop[0] + 200, G.drop[2] + 200); idle(200); CHECK(!G.shown, "and when you have gone he is at work again");

    printf("== nobody is told ==\n");
    { static const char *const no[] = { "HAMMER", "KATANA", "SLICE", "BED", "SLEEP", "SWORD", "SMASH" }; int told = 0; for (int i = gunn_line(0); job_say(i)[0]; i++) for (unsigned q = 0; q < sizeof no / sizeof no[0]; q++) told += strstr(job_say(i), no[q]) != NULL;
      for (int st = 0; st < BIGO_GUNN_STAGES; st++) for (unsigned q = 0; q < sizeof no / sizeof no[0]; q++) told += strstr(job_goal(1, st), no[q]) != NULL; for (int a = 0; a < 2; a++) for (int b = 0; b < 3; b++) for (unsigned q = 0; q < sizeof no / sizeof no[0]; q++) told += strstr(shell_note(a, b), no[q]) != NULL;
      CHECK(!told, "how it is done is said nowhere (%d)", told); }

    printf("== the eggs ==\n");
    reload(); { int n = 0, run = 0, most = 0; for (int q = 0; q < 700; q++) { int b = duck_egg_black(q); n += b; run = b ? 0 : run + 1; if (run > most) most = run; } CHECK(n == 200 && most <= 4, "two in seven are black, and never more than four between: %d, %d", n, most); }
    put(T.home_x + 60, T.home_z - 260); D.due = 1; for (int n = 0; n < 60 * 40 && D.state != BIGO_DUCK_FIGHT; n++) go(); CHECK(D.state == BIGO_DUCK_FIGHT, "THE DUCK: %d", D.state);
    #define ALIVE D.hp = S.players[D.slot].health = D.max_hp
    ALIVE; CHECK(breaks(1, WPN_KATANA) && G.stage == BIGO_GUNN_WANTS && !G.rite, "a katana alone: yolk");
    ALIVE; CHECK(breaks(1, WPN_HAMMER) && G.rite == 1 && G.stage == BIGO_GUNN_WANTS, "a hammer: something"); CHECK(!strcmp(R.toast, "THE OTHER BLACK ONES HEARD THAT"), "you may notice: %s", R.toast);
    ALIVE; CHECK(breaks(0, WPN_KATANA) && G.rite == 1, "one that is not black is nobody's business");
    ALIVE; CHECK(breaks(1, WPN_MAGNUM) && !G.rite && !strcmp(R.toast, "THEY HAVE FORGOTTEN IT"), "a bullet, and it is gone");
    ALIVE; CHECK(breaks(1, WPN_KATANA) && G.stage == BIGO_GUNN_WANTS, "now the katana does nothing"); ALIVE; CHECK(breaks(1, WPN_HAMMER) && breaks(1, WPN_HAMMER) && G.rite == 1, "two with the hammer are as good as one");
    ALIVE; CHECK(breaks(1, WPN_KATANA) && G.stage == BIGO_GUNN_SHELL && bigo_counsel_cargo(&R) && !strcmp(R.toast, "BLACK DUCK EGGSHELL"), "hammer, then katana: the shell (%d, %s)", G.stage, R.toast);
    ALIVE; CHECK(breaks(1, WPN_HAMMER) && !G.rite, "one is all he asked for"); printf("  %d black ones broken\n", G.broken);

    printf("== he can come again ==\n");
    { int was = D.killed; G.stage = BIGO_GUNN_WANTS; for (int n = 0; n < 60 * 90 && D.state != BIGO_DUCK_GONE; n++) { if (D.state == BIGO_DUCK_FIGHT) S.players[D.slot].health = 0; go(); } CHECK(D.state == BIGO_DUCK_GONE && D.killed == was + 1, "down he goes"); D.blade = 0;
      int money = T.money; idle(22000); CHECK(D.state == BIGO_DUCK_NONE && !D.came && D.killed == was + 1 && T.money - money < 100, "twenty seconds, and he might never have been: %d %d", D.state, D.came);
      CHECK(bigo_counsel_crowd(&R) == 6 && bigo_run_horde_max() == 12, "half a horde is a crowd here"); for (int q = 0; q < 6; q++) { R.clones[q].active = 1; R.clones[q].hp = 100; R.clones[q].kind = BIGO_ALLY_BROOD; R.clones[q].x = ME->x + 4; R.clones[q].y = ME->y; R.clones[q].z = ME->z; }
      idle(500); CHECK(!D.due, "not at once"); D.rest_ms = t; idle(100); CHECK(D.came, "but with a crowd, after a while: %d of %d", bigo_run_horde(&R), bigo_counsel_crowd(&R)); }
    G.stage = BIGO_GUNN_SHELL;

    printf("== you die of him ==\n");
    { memset(&D, 0, sizeof D); D.due = 1; for (int n = 0; n < 60 * 40 && D.state != BIGO_DUCK_FIGHT; n++) go(); CHECK(D.state == BIGO_DUCK_FIGHT, "again"); ME->health = 0; ME->state = STATE_DEAD; for (int q = 0; q < 5; q++) tick(); put(T.home_x, T.home_z); bigo_story_wake(&R, &S, 1, t); CHECK(D.state == BIGO_DUCK_NONE && !D.slot && G.stage == BIGO_GUNN_SHELL, "he is not in your garden in the morning, and you still have it: %d %d", D.state, G.stage); }
    reload();

    printf("== the door ==\n");
    { int n = T.did; ME->x = T.home_x; ME->z = T.home_z; ME->y = T.home_y; T.next_look_ms = 0; idle(300); CHECK(T.at == BIGO_AT_BED && bigo_story_use(&R, &S, t) && G.stage == BIGO_GUNN_SHELL && (T.did & BIGO_DID_SLEPT), "sleep now, and nothing comes of it: %d (%d)", G.stage, n); }
    put(J.door_x, J.door_z); ME->y = J.door_y; idle(200); CHECK(T.at == BIGO_AT_JOB && !strcmp(job_goal(1, J.state), "TAKE IT TO THE DOOR"), "the same door: at %d", T.at);
    CHECK(bigo_story_use(&R, &S, t) && G.stage == BIGO_GUNN_NO && !strcmp(job_say(J.say), "NO.") && J.say_n == 2 && !J.open_ms && J.next == BIGO_COUNSEL_JOB, "no"); go(); CHECK(!strcmp(job_goal(1, J.state), "FIGURE IT OUT") && bigo_counsel_cargo(&R), "figure it out: it is still with you");
    idle(9000); T.next_look_ms = 0; idle(200); CHECK(bigo_story_use(&R, &S, t) && J.say == gunn_line(6) && J.say_n == 1, "again: no"); reload();

    printf("== your own bed ==\n");
    { int day = T.day, had = bigo_story_owns(&R, WPN_MISSILE), money = T.money; CHECK(!had, "no launcher so far"); ME->x = T.home_x; ME->z = T.home_z; ME->y = T.home_y; T.next_look_ms = 0; idle(300);
      CHECK(T.at == BIGO_AT_BED && bigo_story_use(&R, &S, t), "good night"); CHECK(!bigo_counsel_cargo(&R) && J.next == 3 && J.end == BIGO_JOB_SLEPT && G.paid_ms && !G.had, "it is gone, and it is done: job %d", J.next);
      CHECK(bigo_story_owns(&R, WPN_MISSILE) && R.launcher && ME->ammo[WPN_MISSILE] == WPN_STATS[WPN_MISSILE].ammo_max && T.money == money, "a rocket launcher, loaded"); go(); CHECK(J.state == -1 && !G.open, "nothing more to do on day %d", day); reload(); CHECK(bigo_story_owns(&R, WPN_MISSILE) && J.next == 3 && !G.open, "for good"); }
    begin(4, "story 1\nmoney 100\nowns 64\nday 5\nminute 1200\njob 1\njobs 5\njobday 2\ngunn 9\n"); idle(300); CHECK(G.stage == BIGO_GUNN_NO && T.at == BIGO_AT_BED && bigo_story_use(&R, &S, t) && G.had && T.money == 100 + story_good_price(16), "you had one: money, $%d", T.money);
    CHECK(T.heat == 0 && J.end_pay == story_good_price(16), "as much as one costs");

    printf("== it goes wrong ==\n");
    #define RIDING do { begin(6, AGAIN); idle(200); put(G.pick[0], G.pick[2]); idle(1200); bigo_office_at(&G.at, 2, 5, &x, &z); put(x, z); ME->y = G.at.at.oy + 0.4f; idle(100); while (G.stage == BIGO_GUNN_OUT) go(); k = a_car_at(G.ring[0], 0, G.ring[2], 270); put(S.buggies[k].x + 5, S.buggies[k].z); buggy_try_enter(ME, &S.buggies[k]); idle(1500); CHECK(G.stage == BIGO_GUNN_RIDES, "riding: %d", G.stage); } while (0)
    RIDING; S.buggies[k].health = 0; for (int q = 0; q < 200 && G.stage == BIGO_GUNN_RIDES; q++) tick(); CHECK(G.stage == BIGO_GUNN_WAITS && !G.shown, "the car is gone: he walks back"); go(); go(); CHECK(O.stays, "and is at his door");
    RIDING; ME->health = 0; ME->state = STATE_DEAD; tick(); put(T.home_x, T.home_z); bigo_story_wake(&R, &S, 1, t); go(); CHECK(G.stage == BIGO_GUNN_WAITS && !G.shown && J.state == 0, "you are dead: he waits for you");
    RIDING; { int f = 0; for (int q = 0; q < BIGO_FARES_MAX; q++) if (!R.taxi.fare[q].state) { BigoFare *a = &R.taxi.fare[q]; memset(a, 0, sizeof *a); a->state = BIGO_FARE_WAITS; a->tier = 1; a->stand_x = a->ring_x = S.buggies[k].x; a->stand_z = a->ring_z = S.buggies[k].z; a->stand_y = S.buggies[k].y - 1; f = 1; break; } idle(1200); CHECK(f && !R.taxi.riding, "nobody else gets in with him"); }
    /* somebody kills him: it takes more than that */
    begin(6, AGAIN); idle(200); put(G.pick[0], G.pick[2]); idle(1200); bigo_office_hurt(&R, &S, BIGO_COUNSEL, 9999, 1, t); go(); CHECK(O.folk[BIGO_COUNSEL].state == FOLK_DOWN && bigo_counsel_where(&R, &x, &y, &z), "down"); { int up = 0; for (int q = 0; q < 60 * 120 && !up; q++) { go(); up = O.folk[BIGO_COUNSEL].state == FOLK_DOES || O.folk[BIGO_COUNSEL].state == FOLK_WALKS; } CHECK(up, "and there he is again"); }

    printf("== ARCADE knows nothing of it ==\n");
    memset(&R, 0, sizeof R); bigo_run_start(&R, 5, t, 0, damage_hook); bigo_counsel_egg(&R, WPN_HAMMER, 0, 0, 0, t); CHECK(!G.rite && !bigo_counsel_away(&R) && !bigo_counsel_stays(&R) && !bigo_counsel_where(&R, &x, &y, &z), "a black egg is an egg");
    printf("\nbigo_counsel_test: %d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
