/* bigo_office_test.c -- `make test-bigo-office`: an office you can walk into, and the people in it, headless.
 *
 * Founder 2026-12-25: "start with a small office building so we can start building up affordances and citizen actors ... almost like an
 * aquarium where if we wanted to just watch the citizens we could". The plan against the real boxes: every line somebody walks is clear, you
 * can go in at both doors. Then whole days of it, watched all the time: who comes, what they do, whether anybody is ever stuck, in a wall or
 * in somebody else's chair. Then trouble. */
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


int office_cast_n(void); int office_cast(int); int bigo_office_story(int, int, int); int bigo_office_need_u(void);
#define P(i) (&local_state.players[i])
#define O R.office
static BigoOffice B;
/* what stands in the way of somebody at (x, y) in the building: a box of the level's between the knee and the head. Chairs and desks count */
static const Box *in_the_way(float x, float y, float r) {
    float wx, wz, fy = B.at.oy + OFFICE_FLOOR; bigo_office_at(&B, x, y, &wx, &wz);
    if (!bigo_office_inside(&B, x, y)) fy = bigo_city_ground_y(&C, wx, wz);
    for (int i = 0; i < map_count; i++) { const Box *b = &map_geo[i]; if (b->y - b->h * 0.5f < fy + 5.5f && b->y + b->h * 0.5f > fy + 0.95f && fabsf(b->x - wx) < b->w * 0.5f + r && fabsf(b->z - wz) < b->d * 0.5f + r) return b; }
    return NULL;
}
static int walk_to(PlayerState *p, float tx, float tz) {
    for (int k = 0; k < 500; k++) {
        float dx = tx - p->x, dz = tz - p->z, d = sqrtf(dx * dx + dz * dz); if (d < 1.0f) return 1;
        float sp = d < 0.42f ? d : 0.42f; p->vx = dx / d * sp; p->vz = dz / d * sp; p->vy -= 0.05f; if (p->vy < -2.0f) p->vy = -2.0f;
        p->x += p->vx; p->y += p->vy; p->z += p->vz; resolve_collision(p);
    }
    return 0;
}
static const char *job(int j) { static const char *n[7] = { "visitor", "desk", "security", "reception", "assistant", "chief", "shop" }; return n[j]; }
static void clock_to(int minute) { int at = day_night_clock_minute_of_day(&local_state.story_clock); day_night_clock_tick(&local_state.story_clock, (minute - at + 1440) % 1440); }
static void office_from(int minute) { memset(&O, 0, sizeof O); clock_to(minute); float x, z; bigo_office_at(&B, 0, -40, &x, &z); ME->x = x; ME->z = z; ME->y = bigo_city_ground_y(&C, x, z); ME->state = STATE_ALIVE; ME->health = 100; ME->in_vehicle = 0; }
static void frame(void) { t += 33; bigo_office_tick(&R, &local_state, &C, t, 0.033f); }

static void plan_is_clear(const char *where) {
    int bad = 0;
    for (int e = 0; e < OFFICE_EDGES; e++) {
        const float *a = OFFICE_NODE[OFFICE_EDGE[e][0]], *b = OFFICE_NODE[OFFICE_EDGE[e][1]];
        for (int k = 0; k <= 40; k++) { float u = (float)k / 40.0f, x = a[0] + (b[0] - a[0]) * u, y = a[1] + (b[1] - a[1]) * u; const Box *q = in_the_way(x, y, 0.95f); if (q) { bad++; CHECK(0, "%s: from point %d to %d: something at (%.1f, %.1f), %.1f x %.1f x %.1f", where, OFFICE_EDGE[e][0], OFFICE_EDGE[e][1], x, y, q->w, q->h, q->d); break; } }
    }
    for (int p = 0; p < OFFICE_PLACES; p++) {      /* and from there to each place: a chair may be pulled back, a wall may not */
        const OfficePlace *q = &OFFICE_PLACE[p]; const float *a = OFFICE_NODE[(int)q->node];
        for (int k = 0; k <= 20; k++) { float u = (float)k / 20.0f, x = a[0] + (q->x - a[0]) * u, y = a[1] + (q->y - a[1]) * u; const Box *w = in_the_way(x, y, 0.35f); if (w && !(q->sit && hypotf(x - q->x, y - q->y) < 2.4f)) { bad++; CHECK(0, "%s: place %d (kind %d, %d): something at (%.1f, %.1f), %.1f x %.1f x %.1f", where, p, q->kind, q->n, x, y, w->w, w->h, w->d); break; } }
    }
    CHECK(!bad, "%s: %d ways are blocked", where, bad);
    for (int from = 0; from < OFFICE_NODES; from++) for (int to = 0; to < OFFICE_NODES; to++) { int w[OFFICE_NODES], n = bigo_office_way(from, to, w, OFFICE_NODES); CHECK(n > 0 && w[0] == from && w[n - 1] == to, "no way from %d to %d", from, to); }
    /* you: in at the front, through the hall, out at the side, and back */
    {
        static const int tour[] = { ON_PATH, ON_DOOR, ON_LOBBY, ON_LEFT, ON_AISLE0, ON_AISLE1, ON_AISLE2, ON_LANE, ON_MID_L, ON_MID, ON_CHIEF0, ON_CHIEF1, ON_CHIEF0, ON_HALL, ON_HALL2, ON_SIDE, ON_YARD, ON_SIDE, ON_HALL2, ON_HALL, ON_PASS2, ON_PASS, ON_MEET0, ON_MEET_F, ON_MEET0, ON_PASS, ON_LOBBY, ON_DOOR, ON_PATH };
        PlayerState p; memset(&p, 0, sizeof p); p.active = 1; p.state = STATE_ALIVE; p.scene_id = SCENE_CUSTOM_LEVEL; float x, z; bigo_office_at(&B, 0, -20, &x, &z); p.x = x; p.z = z; p.y = bigo_city_ground_y(&C, x, z) + 0.5f;
        for (unsigned k = 0; k < sizeof tour / sizeof tour[0]; k++) { bigo_office_at(&B, OFFICE_NODE[tour[k]][0], OFFICE_NODE[tour[k]][1], &x, &z); int ok = walk_to(&p, x, z); float ox, oy; bigo_office_in(&B, p.x, p.z, &ox, &oy); CHECK(ok, "%s: you do not get to point %d: you stand at (%.1f, %.1f), %.2f over the floor", where, tour[k], ox, oy, p.y - B.at.oy); if (!ok) break; if (tour[k] >= ON_DOOR && tour[k] != ON_YARD) CHECK(fabsf(p.y - B.at.oy) < 0.6f, "%s: at %d you stand %.1f over the floor", where, tour[k], p.y - B.at.oy); }
    }
}

int main(int argc, char **argv) {
    int say = argc > 1;
    begin(5, NULL);
    /* ---- the building ---- */
    CHECK(bigo_office_story(story_city(), 0, -2) == 1 && bigo_block_office(&C, 0, -2, &B), "STORY has no office"); if (!B.su) return 1;
    bigo_city_build_at(&C, &L, B.at.ox, B.at.oz); load();
    printf("office: %.0f by %.0f, %d storeys, %d bays, %d boxes in the level; %.0f from your door\n", B.su, B.sv, B.storeys, bigo_office_bays(&B), L.count, hypotf(B.at.ox - T.home_x, B.at.oz - T.home_z));
    plan_is_clear("STORY");

    /* ---- three days of it, a minute a second ---- */
    {
        for (int i = 1; i < MAX_CLIENTS; i++) if (P(i)->active) witness_ai_despawn_body(&local_state, i);
        office_from(360); int most = 0, stuck[BIGO_FOLK_MAX] = { 0 }, walls = 0, twice = 0, talk = 0, frames = 0, walk = 0, sit = 0, pairs = 0, seen[7] = { 0 }, day_n[3] = { 0 }, jump = 0; float lx[BIGO_FOLK_MAX], ly[BIGO_FOLK_MAX]; memset(lx, 0, sizeof lx); memset(ly, 0, sizeof ly);
        int was_state[BIGO_FOLK_MAX] = { 0 };
        for (int f = 0; f < 3 * 1440 * 30; f++) {
            if (f % 30 == 0) day_night_clock_tick(&local_state.story_clock, 1);
            frame(); int m = O.minute, n = 0, day = O.day > 2 ? 2 : O.day;
            if (f % 10) continue;
            for (int k = 0; k < O.n; k++) {
                const BigoFolk *q = &O.folk[k]; if (q->state == FOLK_GONE) { stuck[k] = 0; was_state[k] = 0; continue; }
                n++; seen[q->job]++; frames++; talk += q->speaks; walk += q->state == FOLK_WALKS; sit += q->state == FOLK_DOES && q->place >= 0 && OFFICE_PLACE[q->place].sit; pairs += q->state == FOLK_WITH;
                float mv = hypotf(q->x - lx[k], q->y - ly[k]); if (was_state[k] && mv > 5.5f) { jump++; if (jump < 6) CHECK(0, "%s %d jumped %.1f at %02d:%02d (state %d what %d)", job(q->job), k, mv, m / 60, m % 60, q->state, q->what); }
                if (q->state == FOLK_WALKS || q->state == FOLK_WITH) { if (mv < 0.05f) stuck[k]++; else stuck[k] = 0; if (stuck[k] == 40) CHECK(0, "%s %d stands still on the way to %d at %02d:%02d, at (%.1f, %.1f)", job(q->job), k, q->what, m / 60, m % 60, q->x, q->y); } else stuck[k] = 0;
                if (q->state == FOLK_WALKS && in_the_way(q->x, q->y, 0.05f) && !(q->at + 1 >= q->n) && q->at > 1) { walls++; if (walls < 4) CHECK(0, "%s %d walks through something at (%.1f, %.1f)", job(q->job), k, q->x, q->y); }
                if (q->state == FOLK_DOES && q->place >= 0) for (int j = 0; j < k; j++) if (O.folk[j].state == FOLK_DOES && O.folk[j].place == q->place && t - q->since_ms > 3000u && t - O.folk[j].since_ms > 3000u) { twice++; if (twice < 4) CHECK(0, "%s %d and %s %d are both at place %d", job(q->job), k, job(O.folk[j].job), j, q->place); }
                lx[k] = q->x; ly[k] = q->y; was_state[k] = q->state;
            }
            if (n > most) most = n;
            if (m >= 650 && m < 690 && n > day_n[day]) day_n[day] = n;
            if (m == 200) CHECK(n == 1, "%d people at 03:20", n);
            if (m == 660) CHECK(n >= 10, "%d people at 11:00", n);
            if (m == 1260) CHECK(n <= 1, "%d people at 21:00", n);
            if (say && f % 300 == 0 && O.day == 0) { printf("%02d:%02d ", m / 60, m % 60); for (int k = 0; k < O.n; k++) { const BigoFolk *q = &O.folk[k]; printf(q->state == FOLK_GONE ? " -- " : "%c%d%s ", "GwDuRHFX"[q->state], q->what, q->speaks ? "*" : q->with ? "," : " "); } printf("\n"); }
        }
        printf("office: three days: at most %d there; of what they do %d%% sitting, %d%% walking, %d%% speaking, %d%% beside somebody; %d words at somebody's desk, %d coffees, %d meetings, %d lunches, %d came, %d went\n", most, sit * 100 / frames, walk * 100 / frames, talk * 100 / frames, pairs * 100 / frames, O.chats, O.coffees, O.meetings, O.lunches, O.came, O.left);
        CHECK(O.day == 3 || O.day == 2, "day %d", O.day); CHECK(O.meetings >= 6, "%d meetings", O.meetings); CHECK(O.chats >= 40, "%d chats", O.chats); CHECK(O.coffees >= 25, "%d coffees", O.coffees); CHECK(O.lunches >= 6, "%d lunches", O.lunches); CHECK(pairs > 0, "nobody walks with anybody");
        CHECK(walk * 100 / frames >= 8 && walk * 100 / frames <= 60, "%d%% of them walk", walk * 100 / frames); CHECK(seen[0] > 0, "nobody ever visits"); CHECK(O.bitten == 0 && O.shots == 0, "trouble out of nowhere");
    }

    /* ---- one of the dead at the door ---- */
    {
        int ran = 0, hid = 0, shot = 0, killed = 0, bit = 0, turned = 0, back = 0, games = 6;
        for (int g = 0; g < games; g++) {
            for (int i = 1; i < MAX_CLIENTS; i++) if (P(i)->active) witness_ai_despawn_body(&local_state, i);
            office_from(640 + g); for (int f = 0; f < 90; f++) frame();
            int before = 0; for (int k = 0; k < O.n; k++) before += O.folk[k].state != FOLK_GONE;
            float x, z; bigo_office_at(&B, g & 1 ? 47.0f : 0.0f, g & 1 ? 29.5f : 3.0f, &x, &z); int zed[2]; for (int q = 0; q < 2; q++) { zed[q] = witness_ai_spawn_zombie(&local_state, x + (float)q * 2.0f, B.at.oy + 0.3f, z, t); }
            CHECK(before >= 9, "%d at work", before); int r_ = 0, h_ = 0;
            for (int f = 0; f < 30 * 25; f++) {
                for (int q = 0; q < 2; q++) { PlayerState *p = P(zed[q]); float fx, fz; if (p->state == STATE_DEAD || !p->active) continue; if (bigo_office_foe(&R, p, 60.0f, &fx, &fz)) { float dx = fx - p->x, dz = fz - p->z, d = hypotf(dx, dz) + 0.01f; p->x += dx / d * 0.30f; p->z += dz / d * 0.30f; } }      /* (they walk at it, walls or no walls) */
                frame(); int r = 0, h = 0; for (int k = 0; k < O.n; k++) { r += O.folk[k].state == FOLK_RUNS; h += O.folk[k].state == FOLK_HIDES; } if (r > r_) r_ = r; if (h > h_) h_ = h;
            }
            ran += r_; hid += h_; shot += O.shots; bit += O.bitten; turned += O.turned; for (int q = 0; q < 2; q++) killed += P(zed[q])->state == STATE_DEAD;
            for (int i = 1; i < MAX_CLIENTS; i++) if (P(i)->active) witness_ai_despawn_body(&local_state, i);
            for (int f = 0; f < 30 * 110; f++) frame(); int after = 0; for (int k = 0; k < O.n; k++) after += O.folk[k].state != FOLK_GONE && O.folk[k].state != FOLK_DOWN; back += after;
        }
        printf("office: %d times two of the dead at a door: %.1f ran, %.1f got down, the guards fired %.1f and killed %.1f, %.1f bitten, %.1f turned; %.1f back at work two minutes later\n", games, (float)ran / games, (float)hid / games, (float)shot / games, (float)killed / games, (float)bit / games, (float)turned / games, (float)back / games);
        CHECK(ran >= games * 4, "%d ran in %d", ran, games); CHECK(shot > games * 3 && killed >= games, "%d shots, %d killed", shot, killed); CHECK(back >= games * 7, "%d back in %d", back, games);
        CHECK(R.citizens_killed == 0, "that is not your doing");
    }
    /* ---- you ---- */
    {
        for (int i = 1; i < MAX_CLIENTS; i++) if (P(i)->active) witness_ai_despawn_body(&local_state, i);
        office_from(640); for (int f = 0; f < 60; f++) frame();
        int k = -1; for (int i = 0; i < O.n; i++) if (O.folk[i].job == CITIZEN_JOB_DESK && O.folk[i].state == FOLK_DOES && O.folk[i].what == DO_WORK) k = i;
        CHECK(k >= 0, "nobody is at a desk");
        if (k >= 0) {
            const BigoFolk *q = &O.folk[k]; float at = 0; int hit = bigo_office_ray(&R, q->wx - 2.5f, q->wy + 3.0f, q->wz, 1, 0, 0, 60, &at); CHECK(hit == k + 1 && fabsf(at - 2.5f) < 1.5f, "a shot at %d met %d at %.1f", k + 1, hit, at);
            CHECK(!bigo_office_ray(&R, q->wx - 20, q->wy + 9.0f, q->wz, 1, 0, 0, 60, &at) || at > 0, "over their heads");
            bigo_office_bang(&R, q->wx - 10, q->wz, t); frame(); int moved = 0; for (int i = 0; i < O.n; i++) moved += O.folk[i].state == FOLK_RUNS || O.folk[i].state == FOLK_HIDES; CHECK(moved >= 8, "a gun goes off and %d look up", moved);
            int was = R.citizens_killed; bigo_office_hurt(&R, &local_state, k, 500, 1, t); CHECK(q->state == FOLK_DOWN && R.citizens_killed == was + 1, "state %d", q->state);
            for (int f = 0; f < 30 * 40; f++) frame(); CHECK(q->state == FOLK_GONE, "still lies there"); int up = 0; for (int i = 1; i < MAX_CLIENTS; i++) up += P(i)->active && witness_ai_role_for_player(i) == WITNESS_AI_ROLE_ZOMBIE; CHECK(!up, "a shot one got up");
        }
        /* far away nobody is there; and back again they are */
        ME->x += 2000; frame(); CHECK(!O.on, "it goes on without you"); ME->x -= 2000; for (int f = 0; f < 30; f++) frame(); int n = 0; for (int i = 0; i < O.n; i++) n += O.folk[i].state != FOLK_GONE; CHECK(O.on && n >= 9, "%d there when you come back", n);
    }
    /* ---- the other cities ---- */
    {
        int with_ = 0, all = 0, blocks = 0;
        for (int kind = 1; kind <= 8; kind++) for (unsigned seed = 1; seed <= 6; seed++) { static BigoCity c; bigo_city_init_kind(&c, seed * 7919u, kind); int n = 0; for (int x = -7; x <= 7; x++) for (int z = -7; z <= 7; z++) { BigoOffice q; if (bigo_block_office(&c, x, z, &q)) { n++; CHECK(q.su >= (float)bigo_office_need_u() - 0.1f && q.sv >= (float)bigo_office_need_u() - 0.1f, "kind %d: one of %.0f by %.0f", kind, q.su, q.sv); } } all++; with_ += n > 0; blocks += n; }
        for (int kind = 1; kind <= 8; kind++) {      /* and it stands as well in each kind of city, whatever its streets are like */
            int found = 0; char where[32];
            for (unsigned seed = 1; seed <= 40 && !found; seed++) { bigo_city_init_kind(&C, seed * 7919u, kind); for (int x = -7; x <= 7 && !found; x++) for (int z = -7; z <= 7 && !found; z++) if (bigo_block_office(&C, x, z, &B)) { found = 1; bigo_city_build_at(&C, &L, B.at.ox, B.at.oz); load(); snprintf(where, sizeof where, "kind %d", kind); plan_is_clear(where); } }
            if (!found) printf("office: kind %d has none\n", kind);
        }
        printf("office: %d of %d ARCADE cities have one within seven blocks, %.1f of them on average\n", with_, all, (float)blocks / (float)all); CHECK(with_ * 2 > all, "%d of %d", with_, all);
    }
    printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
