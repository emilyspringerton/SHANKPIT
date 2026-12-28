/* bigo_raptor_test.c -- `make test-bigo-raptors`: the raptors (bigo_raptor.c, PARENA bigo_raptor_rules) as the game runs them, headless.
 *   - they come when THE DUCK is down and not before, a pack at a time, more each time, and the last of one goes for the next;
 *   - they hunt together: all round you, one in front, the ones you are not looking at first, two or three at once and at the same moment;
 *   - they are faster than you, go over what is low and up what is not, and are never in a wall, under the street or in the sea;
 *   - a shot meets the part it is drawn on; they get out of your sights; a big hit knocks them over; dead they lie there;
 *   - what this file believes about the thirteen clips is true of the clips. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "cover.h"
#include "../goldenband/gband.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_water.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int raptor_pack(int, int); int raptor_most(void); int raptor_hp(int); int raptor_pace(int, int); int raptor_turn(int, int); int raptor_at_once(int); int raptor_clip_ms(int); int raptor_first_ms(void); int raptor_gap_ms(int, int); int raptor_soon_ms(void);
int raptor_dead_ms(void); int raptor_leap_ms(int); int raptor_station_deg(int); int raptor_part_pct(int); int raptor_leap_bite(int);
int raptor_clock_pct(void); int street_car_kinds(void); int raptor_roam_first_ms(void); int raptor_roam_gap_ms(void); int raptor_roam_pack(int); int raptor_notice_u(int); int raptor_notice_ms(void);

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
static int fails, checks, say;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d ", "bigo_raptor_test.c", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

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
/* them alone: nobody walks the hero, no zombies, no Men */
#define H (R.raptors)
static float gap(const BigoRaptor *d) { return hypotf(d->x - hero()->x, d->z - hero()->z); }
static float turned(float a) { while (a > 180) a -= 360; while (a < -180) a += 360; return a; }
static float off(const BigoRaptor *d) { return fabsf(turned(atan2f(d->x - hero()->x, d->z - hero()->z) * 57.29578f - hero()->yaw - 180.0f)); }
static int sound(const BigoRaptor *d) { return isfinite(d->x) && isfinite(d->y) && isfinite(d->z) && isfinite(d->yaw) && isfinite(d->t) && d->clip >= 0 && d->clip < RAPTOR_CLIPS && d->t >= 0 && d->t * 1000.0f <= (float)raptor_clip_ms(d->clip) + 1.0f && d->mix >= 0 && d->mix <= 1 && d->phase >= 0 && d->phase <= 360; }
static int in_wall(const BigoRaptor *d) { for (int i = 1; i < map_count; i++) { Box b = map_geo[i]; if (phys_box_orient(i)) continue; if (fabsf(d->x - b.x) < b.w * 0.5f - 0.2f && fabsf(d->z - b.z) < b.d * 0.5f - 0.2f && d->y + 2.0f < b.y + b.h * 0.5f && d->y + 2.4f > b.y - b.h * 0.5f) return i; } return 0; }
static struct { int hurt, bad, wall, under, wet, strikes, together, behind, charged, spread, spreads, hits, close; float top; } W;
static void tick(int n) {
    for (; n > 0; n--) {
        T += 16; R.now_ms = T; PlayerState *h = hero(); int hp = h->health + h->shield, was[BIGO_RAPTORS_MAX]; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) was[k] = H.one[k].act;
        bigo_raptors_tick(&R, &local_state, C.built ? &C : NULL, T, 0.016f); int lost = hp - h->health - h->shield; if (lost > 0) { W.hurt += lost; W.hits++; } h->vx = h->vz = 0;
        for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {
            const BigoRaptor *d = &H.one[k]; if (!d->state) continue; W.bad += !sound(d); if (d->state != BIGO_RAPTOR_LIVE) continue;
            if (d->v > W.top) W.top = d->v; if (d->act == RAPTOR_CHARGE && was[k] != RAPTOR_CHARGE) { W.charged++; W.behind += off(d) > 75.0f; }
            if (d->move != RAPTOR_AIR && d->move != RAPTOR_LEAP && d->move != RAPTOR_HOP) W.wall += in_wall(d) != 0; if (C.built) { const int in = d->move == RAPTOR_CLIMBS ? d->y < bigo_city_ground_y(&C, d->x, d->z) - 1.2f : d->at.y < bigo_city_ground_y(&C, d->at.x, d->at.z) - 0.2f; /* (fallen, its hips lie on the street) */ if (say && in) printf("    under: act %d move %d at %.1f %.2f %.1f ground %.2f vy %.1f v %.1f for %u\n", d->act, d->move, d->x, d->y, d->z, bigo_city_ground_y(&C, d->x, d->z), d->vy, d->v, T - d->move_ms); W.under += in; W.wet += !bigo_sea_dry(&C, d->x, d->z); }
        }
    }
}
static void untouched(int on) { hero()->health = 100; hero()->shield = on ? 100000 : 0; }
static BigoRaptor *one(float x, float z, float yaw) { int had = bigo_raptors_alive(&H); if (!bigo_raptor_debug(&R, &local_state, C.built ? &C : NULL, x, z, yaw, T)) return NULL; (void)had; BigoRaptor *b = NULL; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state == BIGO_RAPTOR_LIVE && H.one[k].came_ms == T && hypotf(H.one[k].x - x, H.one[k].z - z) < 0.5f) b = &H.one[k]; return b; }
/* up there; and going, so fast */
static void lift(BigoRaptor *d, float y) { float S = bigo_raptor_scale(); gbiped_shift(&d->body, 0, 0, (y - d->y) / S); d->was[1] += y - d->y; d->at.y += y - d->y; d->y = y; }
static void dash(BigoRaptor *d, float v) { float a = (d->yaw - 90) * 0.0174533f, U = bigo_raptor_scale() * raptor_clock_pct() * 0.01f; d->body.s[7] = v / U * cosf(a); d->body.s[8] = v / U * sinf(a); d->v = v; }
static void ring(int n, float m) { for (int k = 0; k < n; k++) { float a = 6.2831853f * (float)k / (float)n; one(hero()->x + sinf(a) * m, hero()->z + cosf(a) * m, a * 57.29578f + 180.0f); } H.on = 1; H.size = n; H.packs = 2; }
static void kill_one(BigoRaptor *d) { local_state.players[d->slot].health = 0; }
static void aim(const BigoRaptor *d, float up) { PlayerState *h = hero(); float dx = d->x - h->x, dy = d->y + up - h->y - 2.6f, dz = d->z - h->z; h->yaw = atan2f(-dx, -dz) * 57.29578f; h->pitch = atan2f(dy, hypotf(dx, dz)) * 57.29578f; }

static void rules(void) {
    printf("== rules ==\n");
    int was = 0; for (int n = 0; n < 12; n++) { int p = raptor_pack(n, 0); if (p > raptor_most()) p = raptor_most(); CHECK(p >= was && p >= 3 && raptor_pack(n, 1) >= 3 && raptor_pack(n, 1) <= 5, "pack %d is %d", n, p); was = p; CHECK(raptor_hp(n + 1) >= raptor_hp(n) && raptor_gap_ms(n, 0) >= 20000 && raptor_gap_ms(n, 1) > 100000, "%d", n); }
    CHECK(raptor_most() <= BIGO_RAPTORS_MAX && raptor_most() <= WITNESS_AI_RAPTORS_MAX, "room for them");
    CHECK(raptor_pace(RAPTOR_CHARGE, 40) > 60 && raptor_pace(RAPTOR_STALK, 1) == 0 && raptor_pace(RAPTOR_BAIT, 1) == 0, "faster than you flat out (57)");
    for (int v = 0; v < 90; v += 5) CHECK(raptor_turn(v, 0) >= 130 && raptor_turn(v, 1) > raptor_turn(v, 0) - 1, "turn at %d", v);
    CHECK(raptor_at_once(1) == 1 && raptor_at_once(4) == 2 && raptor_at_once(8) == 3, "two at once, then three");
    static const char *name[RAPTOR_CLIPS] = { "idle_stand", "walk", "run", "hop", "jump", "climb", "sneak1", "sneak2", "attack1", "attack2", "attack3", "idle_check_behind", "death" };
    for (int k = 0; k < RAPTOR_CLIPS; k++) { char path[160]; GBClip c; memset(&c, 0, sizeof c); snprintf(path, sizeof path, "assets/goldenband/raptor/raptor_%s.gband", name[k]); int ok = gb_init(path, &c); int ms = ok ? (int)(c.duration_ticks - 1) * 1000 / (int)c.tick_rate : 0; CHECK(ok && gb_verify(&c) && abs(ms - raptor_clip_ms(k)) <= 34 && c.num_channels == 115, "%s: %d ms, the rules say %d", name[k], ms, raptor_clip_ms(k)); if (ok) gb_free(&c); }
}
static void when(void) {
    printf("== when they come ==\n"); fresh(-1, 7); tick(2000); CHECK(!H.loose && !H.packs, "not while THE DUCK has not been"); R.duck.came = 1; R.duck.state = BIGO_DUCK_FIGHT; tick(500); CHECK(!H.loose, "nor while he is here"); R.duck.killed = 1; R.duck.state = BIGO_DUCK_BOW; tick(50); CHECK(!H.loose, "nor while he takes his bow");
    R.duck.state = BIGO_DUCK_GONE; untouched(1); tick(1); CHECK(H.loose, "then they are loose"); int n = 1; while (!H.packs && n < 3000) { tick(1); n++; } CHECK(abs(n * 16 - raptor_first_ms()) < 100, "the first after %d ms", n * 16); CHECK(!strcmp(R.toast, "ONE OF HIS EGGS WAS NOT A DRAGON"), "%s", R.toast);
    tick(10); CHECK(bigo_raptors_alive(&H) == raptor_pack(0, 0) && !H.due, "%d of them", bigo_raptors_alive(&H)); float least = 1e9f; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state) least = fminf(least, gap(&H.one[k])); CHECK(least > 60.0f, "a long way off: %.0f", least);
    /* one dies, the pack breaks off; two die, the last one runs for it and gets away */
    tick(700); int left = 0; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state == BIGO_RAPTOR_LIVE) { kill_one(&H.one[k]); break; } int kills = R.kills; tick(2); CHECK(H.phase == RAPTORS_BREAK && bigo_raptors_alive(&H) == 2 && R.kills == kills + 1, "one down: they break off (%d, %d)", H.phase, bigo_raptors_alive(&H));
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state == BIGO_RAPTOR_LIVE) { kill_one(&H.one[k]); break; } tick(2); BigoRaptor *last = NULL; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state == BIGO_RAPTOR_LIVE) last = &H.one[k];
    CHECK(last && last->act == RAPTOR_FLEE && !strcmp(R.toast, "THE LAST ONE IS GOING FOR MORE"), "the last one: %s", R.toast); n = 0; while (bigo_raptors_alive(&H) && n < 600) { tick(1); n++; } CHECK(!bigo_raptors_alive(&H) && n < 400, "gone in %d ticks", n);
    n = 0; while (H.packs < 2 && n < 4000) { tick(1); n++; } CHECK(abs(n * 16 - raptor_soon_ms()) < 200, "and back with others after %d ms", n * 16); tick(20); left = bigo_raptors_alive(&H); CHECK(left == raptor_pack(1, 0), "%d", left);
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state == BIGO_RAPTOR_LIVE) kill_one(&H.one[k]); tick(3); CHECK(!bigo_raptors_alive(&H) && !strcmp(R.toast, "THE PACK IS DEAD"), "all of them: %s", R.toast); n = 0; while (H.packs < 3 && n < 4000) { tick(1); n++; } CHECK(abs(n * 16 - raptor_gap_ms(2, 0)) < 200, "a longer rest: %d ms", n * 16);
    bigo_raptors_clear(&R, &local_state); CHECK(!bigo_raptors_alive(&H) && !H.due, "and the street without them");
}
static void hunt(void) {
    printf("== how they hunt, on a plain ==\n"); int behind = 0, charged = 0, all_ = 0, full = 0;
    for (int size = 3; size <= 8; size++) {
        fresh(-1, 7u + (unsigned)size); untouched(1); ring(size, 105.0f); hero()->yaw = 40; memset(&W, 0, sizeof W); int sets = 0, bait_seen = 0, bait_n = 0, round_ = 0, two = 0; unsigned first = 0;
        int n = 0; while (H.phase != RAPTORS_STRIKE && n < 1200) { tick(1); n++; sets += H.phase == RAPTORS_SET; } unsigned set_ms = (unsigned)n * 16u; (void)first;
        for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state && (H.one[k].act == RAPTOR_BAIT || (H.one[k].act == RAPTOR_CHARGE && off(&H.one[k]) < 40))) bait_n++; else if (H.one[k].state) round_ += off(&H.one[k]) > 60;
        CHECK(sets > 10 && n < 900 && !W.hurt, "%d: they take %u ms to get round you, and nobody bites before", size, set_ms); CHECK(bait_n == 1 && round_ >= size - 1, "%d: one in front (%d), the others not (%d)", size, bait_n, round_);
        int struck = 0; for (n = 0; n < 60 * 30; n++) { untouched(1); hero()->shield = 100000; int s0 = H.strikes; tick(1); if (H.strikes > s0) { struck++; two += H.together == raptor_at_once(size); } for (int k = 0; k < BIGO_RAPTORS_MAX; k++) bait_seen += H.one[k].state && H.one[k].act == RAPTOR_BAIT && off(&H.one[k]) < 40; }
        int leaps = 0, bites = 0, landed = 0; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) { leaps += H.one[k].leaps; bites += H.one[k].bites; landed += H.one[k].landed; }
        printf("  %d of them: round you after %.1f s; in 30 s %d strikes, %d at full strength, %d of %d from where you do not look, %d leaps (%d landed), %d bites, %d hurt, top speed %.0f; one in front %d%% of the time\n", size, (float)set_ms * 0.001f, struck, two, W.behind, W.charged, leaps, landed, bites, W.hurt, W.top, bait_seen * 100 / 1800);
        all_ += struck; full += two; CHECK(struck >= 6 && two * 2 >= struck, "they come together: %d of %d", two, struck); behind += W.behind; charged += W.charged; CHECK(W.behind * 2 >= W.charged, "from where you do not look: %d of %d", W.behind, W.charged); CHECK(landed * 10 >= leaps * 5 && W.hurt > 38 * size, "standing still is no good: %d of %d leaps, %d", landed, leaps, W.hurt); CHECK(!W.bad, "%d broken numbers", W.bad); CHECK(W.top > 58 && W.top < 85, "fast: %.0f", W.top);
        CHECK(bigo_raptors_alive(&H) == size, "nobody lost");
    }
    CHECK(full * 5 >= all_ * 4, "all in all, four strikes in five at full strength: %d of %d", full, all_);
    CHECK(behind * 4 >= charged * 3, "all in all, three in four from where you do not look: %d of %d", behind, charged);
    /* you run for it, flat out and straight on, with Shift: that is 57 */
    int caught = 0, after = 0; for (int q = 0; q < 6; q++) { fresh(-1, 60u + (unsigned)q); untouched(1); PlayerState *h = hero(); for (int k = 0; k < 4; k++) one((float)(k * 9 - 14), -58, 0); H.on = 1; H.size = 4; H.packs = 2; H.phase = RAPTORS_STRIKE; h->yaw = 180; memset(&W, 0, sizeof W); int n = 0; while (!W.hits && n++ < 62 * 25) { untouched(1); h->shield = 100000; h->z += 57.0f * 0.016f; h->vz = 57.0f * 0.016f; tick(1); if (h->z > 700) { h->z -= 1400; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state) { H.one[k].az -= 1400; H.one[k].z -= 1400; H.one[k].at.z -= 1400; H.one[k].was[2] -= 1400; } } } caught += W.hits > 0; after += n; }
    printf("  you run for it at 57, they start 58 behind: %d of 6 times one has you, after %.1f s\n", caught, after * 0.016f / 6); CHECK(caught >= 4, "you cannot outrun them: %d of 6", caught);
    /* two of them, one near and one far: they get to you at the same moment */
    int same = 0, pairs = 0; for (int q = 0; q < 12; q++) {
        fresh(-1, 40u + (unsigned)q); untouched(1); BigoRaptor *a = one(28, -8, 270), *b = one(-52, 6, 90); one(3, -36, 0); H.on = 1; H.size = 3; H.packs = 2; H.phase = RAPTORS_STRIKE; hero()->yaw = 0; int t0 = -1, t1 = -1; a->act = b->act = RAPTOR_FLANK;
        for (int n = 0; n < 200; n++) { tick(1); if (t0 < 0 && a->leaps + a->bites) t0 = n; if (t1 < 0 && b->leaps + b->bites) t1 = n; } if (t0 >= 0 && t1 >= 0) { pairs++; same += abs(t0 - t1) < 32; } if (say) printf("  %d %d\n", t0, t1); }
    CHECK(pairs >= 10 && same * 10 >= pairs * 7, "28 and 52 units off, they leap within half a second of each other: %d of %d", same, pairs);
}
static void alone(void) {
    printf("== one of them ==\n"); PlayerState *h = hero(); BigoRaptor *d; float at;
    /* the parts of it, for a shot */
    fresh(-1, 3); untouched(1); d = one(0, -30, 90); h->x = h->z = 0; d->move = RAPTOR_FEET; const float S = bigo_raptor_scale(); CHECK(bigo_raptor_ray(d, 0, 0.57f * S, 0, 0, 0, -1, 100, &at) == 1 && fabsf(at - 29) < 1.2f, "the body, %.1f off", at);
    d->clip = RAPTOR_CLIP_IDLE; CHECK(bigo_raptor_ray(d, 0.66f * S, 0.86f * S, 0, 0, 0, -1, 100, &at) == 2, "the head"); CHECK(bigo_raptor_ray(d, -0.8f * S, 0.6f * S, 0, 0, 0, -1, 100, &at) == 3, "the tail"); CHECK(bigo_raptor_ray(d, 0, 0.15f * S, 0, 0, 0, -1, 100, &at) == 4, "a leg"); CHECK(!bigo_raptor_ray(d, 0, 1.2f * S, 0, 0, 0, -1, 100, &at) && !bigo_raptor_ray(d, 0, 0.57f * S, 0, 0, 0, -1, 20, &at) && !bigo_raptor_ray(d, 0, 0.57f * S, 0, 0, 0, 1, 100, &at), "over it, short of it, behind you: nothing");
    int hp = local_state.players[d->slot].health; d->hit_part = 3; local_state.players[d->slot].health -= 40; tick(1); CHECK(hp - local_state.players[d->slot].health == 40 * raptor_part_pct(3) / 100, "the tail is not much of it: %d", hp - local_state.players[d->slot].health);
    /* a big hit: off its feet, and up again */
    d->hit_part = 1; local_state.players[d->slot].health -= 90; tick(1); CHECK(d->move == RAPTOR_REELS, "knocked over"); tick(120); CHECK(d->move != RAPTOR_REELS && d->state == BIGO_RAPTOR_LIVE, "and up again");
    /* your sights: it is not there any more; it does that with a gun, not a knife */
    int moved[2] = { 0, 0 }; for (int g = 0; g < 2; g++) for (int q = 0; q < 30; q++) { fresh(-1, 90u + (unsigned)q); untouched(1); d = one((float)q * 0.5f, -45, 0); one(40, 30, 0); one(-40, 30, 0); H.size = 3; H.packs = 3; h->current_weapon = g ? WPN_KNIFE : WPN_AR; tick(80); for (int n = 0; n < 40; n++) { aim(d, 3.0f); tick(1); } moved[g] += d->dodges > 0; }
    printf("  in your sights: %d of 30 jump aside; with a knife %d\n", moved[0], moved[1]); CHECK(moved[0] >= 12 && !moved[1], "%d %d", moved[0], moved[1]);
    /* dead: it falls, pays, lies there, and goes */
    fresh(-1, 5); untouched(1); d = one(10, -20, 0); dash(d, 60); int kills = R.kills, xp = R.xp + R.level; kill_one(d); tick(2); CHECK(d->state == BIGO_RAPTOR_DEAD && R.kills == kills + 1 && R.xp + R.level > xp && d->clip == RAPTOR_CLIP_DEATH, "dead, and paid for: %d %d->%d %d->%d %d", d->state, kills, R.kills, xp, R.xp + R.level, d->clip); tick(200); CHECK(d->state == BIGO_RAPTOR_DEAD && d->t > 2.4f && fabsf(d->y) < 0.1f && d->v < 1, "it lies there: t %.2f y %.2f", d->t, d->y); tick(raptor_dead_ms() / 16); CHECK(d->state == BIGO_RAPTOR_NONE, "and is gone");
    /* in the water you are safe, and in a car half of it gets through */
    fresh(-1, 6); h->shield = 0; h->health = 100; d = one(6, 6, 225); d->act = RAPTOR_CHARGE; H.phase = RAPTORS_STRIKE; H.on = 1; H.packs = 1; int n = 0; while (h->health == 100 && n++ < 300) tick(1); CHECK(h->health < 100 && h->health >= 100 - 2 * raptor_leap_bite(0), "a bite: %d left", h->health);
}
static void slab(float *f[9], int *n, float x, float y0, float z, float w, float h, float d) { const float v[9] = { x, y0 + h * 0.5f, z, w, h, d, 0.5f, 0.5f, 0.5f }; for (int k = 0; k < 9; k++) f[k][*n] = v[k]; (*n)++; }
static void obstacles(void) {
    printf("== over it, and up it ==\n"); static float b[9][8]; static int m[8]; float *f[9]; for (int k = 0; k < 9; k++) f[k] = b[k]; PlayerState *h = hero(); BigoRaptor *d; int n = 0;
    #define YARD(...) do { n = 0; slab(f, &n, 0, -10, 0, 1600, 10, 1600); __VA_ARGS__; phys_set_custom_level(b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], m, n, 1, 40); phys_set_scene(SCENE_CUSTOM_LEVEL); } while (0)
    /* a wall as high as a car, right across its way */
    fresh(-1, 11); YARD(slab(f, &n, 0, 0, -30, 120, 3.6f, 1.2f)); untouched(1); d = one(0, -70, 0); d->act = RAPTOR_CHARGE; H.phase = RAPTORS_STRIKE; H.on = 1; H.packs = 1; memset(&W, 0, sizeof W); int k = 0; while (!d->bites && k++ < 260) { tick(1); if (say && k % 5 == 0) printf("   %d act %d move %d z %.1f y %.1f v %.1f vy %.1f\n", k, d->act, d->move, d->z, d->y, d->v, d->vy); } CHECK(d->vaults == 1 && d->bites && !W.wall && k < 150, "over a wall in its way, without slowing down: %d vaults, %d ticks, in it %d", d->vaults, k, W.wall);
    /* a house between you: round it */
    fresh(-1, 12); YARD(slab(f, &n, 0, 0, -35, 40, 30, 14)); untouched(1); d = one(0, -80, 0); memset(&W, 0, sizeof W); k = 0; while (!d->bites && k++ < 900) { H.phase = RAPTORS_STRIKE; H.on = 1; H.packs = 1; tick(1); } CHECK(d->bites && !W.wall, "round a house: %d ticks, in the wall %d", k, W.wall);
    /* you are on the roof: up it comes */
    for (int tall = 12; tall <= 36; tall += 12) { fresh(-1, 13u + (unsigned)tall); YARD(slab(f, &n, 0, 0, 0, 44, (float)tall, 44)); untouched(1); h->x = h->z = 0; h->y = (float)tall; d = one(0, -60, 0); memset(&W, 0, sizeof W); k = 0; float top = 0; while (!d->bites && k++ < 1500) { H.phase = RAPTORS_STRIKE; H.on = 1; H.packs = 1; h->x = h->z = 0; h->y = (float)tall; tick(1); if (d->y > top) top = d->y; } CHECK(d->climbs >= 1 && d->bites && !W.wall, "up %d units: %d climbs, got to %.1f, %d bites after %d ticks, in the wall %d", tall, d->climbs, top, d->bites, k, W.wall); }
    /* into a parked car, from every side and at every pace, on its feet and thrown: a car is not a hill, and nothing fires it into the sky */
    { int up = 0, runs = 0, lost = 0, through = 0; float most = 0;
      for (int q = 0; q < 72; q++) {
        fresh(-1, 200u + (unsigned)q); YARD(); untouched(1); h->x = 90; bigo_cars_solid(&R, &local_state); phys_set_solid_hooks(bigo_cars_solid_ray, NULL); BuggyState *b = &local_state.buggies[0]; memset(b, 0, sizeof *b); b->active = 1; b->scene_id = SCENE_CUSTOM_LEVEL; b->x = 0; b->z = 0; b->y = 2; b->grounded = 1; b->street = 1 + q % 24 % street_car_kinds(); b->yaw = b->tow_yaw = (float)(q * 25); b->health = 100; b->occupant_player_id = -1; R.cars.mine[0] = 1;
        d = one((float)(q % 9 - 4), -40, 0); d->drilled = 1; d->drill[0] = 2.0f + (float)(q % 6); d->drill[1] = d->drill[2] = 0; H.phase = RAPTORS_SET; H.on = 1; H.packs = 1; float top = 0; int inside = 0;
        for (k = 0; k < 260 && d->z < 60; k++) { H.phase = RAPTORS_SET; H.phase_ms = T; if (q % 4 == 3 && d->z > -14 && !d->fell && d->body.skill == GBIPED_GO && d->move == RAPTOR_FEET && k < 200) bigo_raptor_knock(d, 1, T); tick(1); if (d->state != BIGO_RAPTOR_LIVE) break; if (d->y > top) top = d->y; float at, o[3] = { d->x, d->at.y + 6, d->z }, dn[3] = { 0, -14, 0 }, nn[3]; inside += phys_solid_ray(o, dn, &at, nn) && o[1] - 14 * at > d->at.y + 0.3f; }
        runs++; lost += d->state != BIGO_RAPTOR_LIVE; if (top > most) most = top; up += top > 7.5f; through += inside > 40; if (say) printf("   car %d (kind %d): top %.1f inside %d at z %.1f after %d\n", q, b->street, top, inside, d->z, k);
      }
      local_state.buggies[0].active = 0; phys_set_solid_hooks(NULL, NULL); bigo_cars_solid(NULL, NULL); printf("  %d runs into a parked car: the highest %.1f units up, %d stuck in it\n", runs, most, through); CHECK(!up && !lost && through <= 2, "into a car: %d of %d go up like a rocket (%.0f), %d gone, %d in it", up, runs, most, lost, through); }
    /* and off a roof it jumps */
    fresh(-1, 15); YARD(slab(f, &n, 0, 0, -60, 40, 20, 40)); untouched(1); d = one(0, -60, 0); lift(d, 20); memset(&W, 0, sizeof W); k = 0; while (!d->bites && k++ < 900) { H.phase = RAPTORS_STRIKE; H.on = 1; H.packs = 1; tick(1); } CHECK(d->bites, "down off a roof: %d ticks", k);
    /* behind a wall: they come at the side that is open */
    fresh(-1, 16); YARD(slab(f, &n, 0, 0, -4, 30, 14, 2)); untouched(1); ring(5, 100); h->x = 0; h->z = 0; h->yaw = 180; memset(&W, 0, sizeof W); h->cover.on = COVER_HELD; h->cover.nx = 0; h->cover.nz = 1; int front = 0, all = 0; for (k = 0; k < 1800; k++) { untouched(1); h->shield = 100000; h->vx = h->vz = 0; tick(1); if (H.phase == RAPTORS_STRIKE) for (int i = 0; i < 8; i++) if (H.one[i].state && H.one[i].act != RAPTOR_PEEL) { all++; front += H.one[i].z > -6; } } CHECK(front * 10 > all * 7 && W.hurt > 50, "in cover: %d%% of them on the open side", all ? front * 100 / all : 0); h->cover.on = 0;
}
/* STORY: they live here, THE DUCK or no DUCK. They leave you alone, you see them, they are after whoever is slow; come too near, or hurt one, and it is you */
static int roaming(int ms) { hero()->health = 100; hero()->shield = 100000; int n = 0; while (!(bigo_raptors_alive(&H) && !H.due) && n < ms / 16) { tick(1); n++; } return n * 16; }
static BigoRaptor *nearest(void) { BigoRaptor *b = NULL; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state == BIGO_RAPTOR_LIVE && (!b || gap(&H.one[k]) < gap(b))) b = &H.one[k]; return b; }
static void at_home(void) {
    printf("== STORY: they live here ==\n"); PlayerState *h = hero(); static const int kinds[4] = { 0, 1, 4, 5 };
    fresh(-1, 21); tick(4000); CHECK(!H.on && !H.roams, "not in ARCADE");
    fresh(-1, 21); R.story.on = 1; int ms = roaming(60000); CHECK(abs(ms - raptor_roam_first_ms()) < 200 && H.roam && !H.loose && H.roams == 1 && !H.packs && bigo_raptors_alive(&H) == raptor_roam_pack(0), "the first after %d ms, %d of them", ms, bigo_raptors_alive(&H)); CHECK(!strcmp(R.toast, "SOMETHING FAST IS IN THE CITY"), "%s", R.toast);
    memset(&W, 0, sizeof W); int view = 0, n; float least = 1e9f; for (n = 0; n < 60 * 60; n++) { tick(1); BigoRaptor *d = nearest(); if (!d) break; least = fminf(least, gap(d)); for (int k = 0; k < BIGO_RAPTORS_MAX; k++) if (H.one[k].state && off(&H.one[k]) < 38.0f && gap(&H.one[k]) < 95.0f) { view++; break; } }
    CHECK(!W.hurt && H.phase == RAPTORS_ROAM && !H.strikes, "a minute, and nobody has bitten you (%d)", W.hurt); CHECK(view > 60 * 15 && least > (float)raptor_notice_u(0), "before your eyes for %.0f s, never nearer than %.0f", view / 62.5f, least);
    /* then they go, and others come */
    n = 0; while (bigo_raptors_alive(&H) && n++ < 62 * 60) tick(1); CHECK(!bigo_raptors_alive(&H), "gone after %d s more", n / 62); ms = roaming(100000); CHECK(abs(ms - raptor_roam_gap_ms()) < 400 && H.roams == 2, "others after %d", ms);
    /* somebody slow */
    fresh(-1, 22); R.story.on = 1; h->shield = 100000; ring(3, 80); H.roam = 1; H.phase = RAPTORS_NONE; int z = witness_ai_spawn_zombie(&local_state, 30, 0, 60, T); CHECK(z > 0, "somebody"); tick(1); H.next_mark_ms = T; n = 0; int leapt = 0; while (bigo_run_target_kind(&local_state, z) && n++ < 62 * 40) { tick(1); leapt |= H.mark == z; } CHECK(leapt && !bigo_run_target_kind(&local_state, z), "after %d s they have him", n / 62);
    int fed = 0; for (int k = 0; k < 300; k++) { tick(1); for (int i = 0; i < 8; i++) fed += H.one[i].state && H.one[i].eats; } CHECK(H.fed == 1 && fed > 100 && !W.hurt, "and stand over him: %d", fed);
    /* you, too near: a look first */
    fresh(-1, 23); R.story.on = 1; h->shield = 100000; ring(3, 80); H.roam = 1; H.phase = RAPTORS_NONE; tick(100); int calls_ = 0; BigoRaptor *d = nearest(); h->x = d->x + 20; h->z = d->z; for (n = 0; n < 80; n++) { tick(1); calls_ |= d->wary; } CHECK(calls_ && H.phase == RAPTORS_ROAM, "a look at you, no more");
    for (n = 0; n < 200; n++) { d = nearest(); h->x = d->x + 11; h->z = d->z; tick(1); } CHECK(H.phase == RAPTORS_ROAM, "stand still, however near, and they go their way");
    for (n = 0; n < 200 && H.phase == RAPTORS_ROAM; n++) { d = nearest(); h->x = d->x + 10; h->z = d->z; h->vx = 0.6f; tick(1); } CHECK(H.phase != RAPTORS_ROAM && n * 16 > raptor_notice_ms() && !strcmp(R.toast, "THE PACK HAS SEEN YOU"), "nearer, and they come: %d ms, %s", n * 16, R.toast); memset(&W, 0, sizeof W); tick(62 * 25); CHECK(W.hurt > 0, "and bite: %d", W.hurt);
    /* or one is hurt; or they get nowhere, and give it up */
    fresh(-1, 24); R.story.on = 1; h->shield = 100000; ring(4, 80); H.roam = 1; H.phase = RAPTORS_NONE; tick(60); d = nearest(); d->hit_part = 1; local_state.players[d->slot].health -= 20; tick(1); CHECK(H.phase != RAPTORS_ROAM, "a shot: %d", H.phase);
    for (n = 0; n < 62 * 80 && H.phase != RAPTORS_ROAM; n++) { h->state = STATE_ALIVE; h->x += 0.95f; tick(1); R.raptor_hit_ms = 0; } CHECK(H.phase == RAPTORS_ROAM && !strcmp(R.toast, "THEY HAVE LOST INTEREST"), "%d s of running: %s", n / 62, R.toast);
    /* THE DUCK goes down: from then on they hunt */
    fresh(-1, 25); R.story.on = 1; R.duck.killed = 1; R.duck.state = BIGO_DUCK_GONE; h->shield = 100000; ms = roaming(60000); CHECK(!H.roam && H.packs == 1 && H.loose, "after him it is a hunt"); tick(62 * 12); CHECK(H.phase != RAPTORS_ROAM, "");
    /* in four kinds of city, three streets in each */
    for (int q = 0; q < 4; q++) {
        memset(&W, 0, sizeof W); int view = 0, moved = 0, alive = 0, seen = 0, hunted = 0;
        for (int st = 0; st < 3; st++) {
            fresh(kinds[q], 31u + (unsigned)(q + st * 7)); R.story.on = 1; h->yaw = 90.0f * (float)st; roaming(60000); int here = 0;
            for (n = 0; n < 62 * 60; n++) { untouched(1); h->shield = 100000; tick(1); int v = 0; for (int k = 0; k < 8; k++) if (H.one[k].state == BIGO_RAPTOR_LIVE) { alive++; moved += H.one[k].v > 9; v |= off(&H.one[k]) < 38.0f && gap(&H.one[k]) < 95.0f; } here += v; }
            view += here; seen += here > 62 * 2; hunted += H.phase != RAPTORS_ROAM;
        }
        printf("  %-14s in front of you %.0f s of 180, in %d streets of 3; going %d%% of the time; hunting you in %d\n", bigo_city_kind_label(C.kind), view / 62.0f, seen, alive ? moved * 100 / alive : 0, hunted);
        CHECK(view > 62 * 15 && seen >= 2 && alive && moved * 3 > alive && !W.bad && !W.under && !W.wet && W.wall * 1000 <= alive * 4, "%s: view %d moved %d of %d bad %d under %d wet %d wall %d", bigo_city_kind_label(C.kind), view, moved, alive, W.bad, W.under, W.wet, W.wall);
    }
}
static void city(int runs) {
    printf("== in the city ==\n"); static const int kinds[4] = { 0, 1, 4, 5 };
    for (int q = 0; q < 4; q++) {
        int strikes = 0, bites = 0, leaps = 0, climbs = 0, vaults = 0, far_ = 0, seen = 0; memset(&W, 0, sizeof W);
        for (int run = 0; run < runs; run++) {
            fresh(kinds[q], 7u + (unsigned)(run * 13 + q)); PlayerState *h = hero(); H.loose = 1; H.next_ms = T + 100; float yaw = 0, x = h->x, z = h->z;
            for (int k = 0; k < 60 * 40; k++) {
                if (k % 200 == 0) yaw = (float)(rand() % 360); h->yaw = yaw; untouched(1); h->shield = 100000; h->vx = h->vz = 0;
                if ((k / 400) & 1) { float nx = h->x - sinf(yaw * 0.0174533f) * 0.6f, nz = h->z - cosf(yaw * 0.0174533f) * 0.6f, y; if (bigo_city_street_y(&C, nx, nz, &y) && hypotf(nx - x, nz - z) < 140) { h->vx = nx - h->x; h->vz = nz - h->z; h->x = nx; h->z = nz; h->y = y; } }
                tick(1); if (bigo_raptors_alive(&H) && H.phase >= RAPTORS_SET) for (int i = 0; i < 8; i++) if (H.one[i].state == BIGO_RAPTOR_LIVE) { seen++; far_ += gap(&H.one[i]) > 110; }
                if (say && H.phase && k % 300 == 0) { printf("    %d.%d %5d phase %d:", kinds[q], run, k, H.phase); for (int i = 0; i < 8; i++) if (H.one[i].state) printf(" [a%d m%d %.0f v%.0f]", H.one[i].act, H.one[i].move, gap(&H.one[i]), H.one[i].v); printf("\n"); }
            }
            strikes += H.strikes; for (int i = 0; i < 8; i++) { bites += H.one[i].bites; leaps += H.one[i].leaps; climbs += H.one[i].climbs; vaults += H.one[i].vaults; }
        }
        printf("  %-14s %d packs: %d strikes, %d leaps, %d bites, %d hurt, %d vaults, %d climbs; %d%% of them left behind; %d in a wall, %d under it, %d in the sea\n", bigo_city_kind_label(C.kind), runs, strikes, leaps, bites, W.hurt, vaults, climbs, seen ? far_ * 100 / seen : 0, W.wall, W.under, W.wet);
        CHECK(strikes >= runs * 6 && bites >= runs * 6, "%s: %d strikes, %d bites in %d runs", bigo_city_kind_label(C.kind), strikes, bites, runs); CHECK(!W.bad && !W.under && !W.wet && W.wall * 1000 <= seen * 4, "%s: broken %d under %d wet %d wall %d of %d", bigo_city_kind_label(C.kind), W.bad, W.under, W.wet, W.wall, seen); CHECK(far_ * 5 < seen, "%s: they keep up", bigo_city_kind_label(C.kind));
    }
}
int main(int argc, char **argv) {
    say = argc > 1; (void)argv; setvbuf(stdout, NULL, _IOLBF, 0); bigo_raptors_feel(phys_solid_ray); rules(); when(); hunt(); alone(); obstacles(); at_home(); city(2);
    printf("bigo_raptor_test: %d checks, %d failures\n", checks, fails); return fails != 0;
}
