/* cover_test.c -- `make test-cover`: taking cover, shooting from behind it, and climbing (cover.c), through the real local_update, headless.
 *
 * A yard of plain boxes first: a low wall, a high one, a corner, a crate, a platform, a turned box, a fence under a roof. Then a thousand runs of random
 * keys in it, which must never leave anybody inside a wall or stuck. Then BIG_O: a parked car, and The Men shooting at somebody behind one.
 * docs2/specs/COVER_AND_CLIMBING.md. */
#include "../common/physics.h"
#include "rally_rules_host.h"
#include "local_game.h"
#include "bigo_run.h"
#include "witness_ai.h"
#include "cover.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int g_shankpit_is_server = 0, g_story_cutscene_done = 0, g_story_outro_requested = 0;
int cover_kind(int); int cover_side(int, int, int, int, int); int cover_shot(int, int, int, int, int); int cover_stand_cu(int); int climb_kind(int, int, int, int); int climb_ms(int, int);
static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
#define ME (&local_state.players[0])
#define K (ME->cover)
static unsigned t = 1000;
static int g_only = -1;      /* nobody else about, but this one */

/* ---- the yard: x to the right, -z ahead (yaw 0 looks along -z) --------------------------------------------------------------------------------------- */
static float B[9][64]; static int M[64], N; static float OX[64], OY[64], OZ[64]; static unsigned char RP[64];
static int box(float x, float y0, float z, float w, float h, float d) {
    B[0][N] = x; B[1][N] = y0 + h * 0.5f; B[2][N] = z; B[3][N] = w; B[4][N] = h; B[5][N] = d; B[6][N] = B[7][N] = B[8][N] = 0.5f; OX[N] = OY[N] = OZ[N] = 0; return N++;
}
static void load(void) {
    phys_set_custom_level(B[0], B[1], B[2], B[3], B[4], B[5], B[6], B[7], B[8], M, N, 1, 4000);
    phys_set_custom_level_orient(OX, OY, OZ, RP, N); phys_set_custom_level_terrain(NULL, 0, 0, 1, 0, 0);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static void yard(void) {
    N = 0;
    box(0, 0, -20, 12, 3.4f, 1.2f);            /* 0 a low wall */
    box(40, 0, -20, 12, 14, 2);                 /* 1 a high one */
    box(80, 0, -20, 3.2f, 3.2f, 3.2f);          /* 2 a crate */
    box(120, 0, -20, 14, 7.4f, 14);             /* 3 a platform */
    OY[box(160, 0, -20, 12, 3.4f, 1.4f)] = 30;  /* 4 a wall that stands at an angle */
    box(200, 0, -20, 12, 3.4f, 1.0f); box(200, 5.0f, -20, 14, 1.0f, 8);       /* 5, 6 a low wall under a roof: no room over it */
    box(240, 0, -20, 12, 14, 2); box(247, 0, -14, 2, 14, 14);                /* 7, 8 the inside of a corner */
    box(280, 0, -20, 12, 1.3f, 1.2f);          /* 9 a kerb */
    box(320, 0, -20, 12, 19, 12);              /* 10 a house: its roof is a jump and a hand away */
    box(360, 0, -20, 12, 40, 12);              /* 11 a tower */
    load();
}
static void stand(float x, float y, float z, float yaw) {
    int can = 1; memset(&K, 0, sizeof K); K.can = can;
    ME->x = x; ME->y = y; ME->z = z; ME->yaw = yaw; ME->pitch = 0; ME->vx = ME->vy = ME->vz = 0; ME->health = 100; ME->shield = 100; ME->state = STATE_ALIVE; ME->crouching = 0; ME->on_ground = 1;
    ME->swims = 0; ME->in_vehicle = 0; ME->current_weapon = WPN_AR; ME->ammo[WPN_AR] = WPN_STATS[WPN_AR].ammo_max; ME->reload_timer = 0; ME->attack_cooldown = 0; ME->dash_timer = 0;
    ME->body_scale = 0; ME->weapon_gated = 0; was_holding_jump = 0;
}
static void step(float fwd, float str, int jump, int cover, int fire, int aim) {
    t += 16; ME->in_cover = cover; ME->health = 100;
    if (g_only >= -1) for (int i = 1; i < MAX_CLIENTS; i++) if (i != g_only) local_state.players[i].active = 0;
    local_update(fwd, str, ME->yaw, ME->pitch, fire, -1, jump, 0, 0, 0, aim, 0, NULL, t);
}
static void still(int n) { while (n-- > 0) step(0, 0, 0, 0, 0, 0); }
static int in_wall(float slack) {
    for (int i = 0; i < N; i++) {
        float dx = ME->x - B[0][i], dz = ME->z - B[2][i], a = OY[i] * 0.0174533f, x = dx * cosf(a) - dz * sinf(a), z = dx * sinf(a) + dz * cosf(a);
        if (fabsf(x) < B[3][i] * 0.5f + 0.97f - slack && fabsf(z) < B[5][i] * 0.5f + 0.97f - slack && ME->y < B[1][i] + B[4][i] * 0.5f - slack && ME->y + 3.2f > B[1][i] - B[4][i] * 0.5f + slack) return i + 1;
    }
    return 0;
}
static void seen(float at[3]) { at[0] = ME->x + K.mark[0]; at[1] = ME->y + K.mark[1]; at[2] = ME->z + K.mark[2]; }
static int take_it(float x, float z, float yaw) { stand(x, 0, z, yaw); still(3); step(0, 0, 0, 1, 0, 0); int n = 1; while (n++ < 40 && K.on == COVER_COMING) step(0, 0, 0, 0, 0, 0); return K.on; }

static void the_rules(void) {
    printf("== the rules ==\n");
    int was = 0, down = 0; for (int h = 0; h < 2000; h++) { int k = cover_kind(h); down += k < was; was = k; CHECK(k >= 0 && k <= 2, "kind(%d) %d", h, k); }
    CHECK(!down && cover_kind(130) == 0 && cover_kind(320) == 1 && cover_kind(1400) == 2, "a kerb is nothing, a wall is a wall");
    CHECK(cover_side(1, 9999, 9999, 0, 0) == 2 && cover_side(2, 9999, 9999, 0, 0) == 0, "in the middle: over a low one, no way out of a high one");
    CHECK(cover_side(2, 80, 9999, 0, 0) == -1 && cover_side(1, 9999, 80, 0, 0) == 1, "round the end you are at");
    CHECK(cover_side(2, 80, 90, 600, -1) == 1 && cover_side(2, 80, 90, -600, 1) == -1 && cover_side(2, 80, 90, 50, 1) == 1 && cover_side(2, 80, 90, 50, -1) == -1, "a pillar: the side you look to, and it does not flicker");
    CHECK(cover_shot(0, 1, 1, 900, 0) == 0 && cover_shot(2, 0, 1, 0, 0) == 1 && cover_shot(2, 1, 0, 0, 0) == 2 && cover_shot(2, 0, 1, 100, 1) == 1 && cover_shot(2, 0, 1, 400, 1) == 2, "what the trigger does");
    CHECK(climb_kind(340, 120, 340, 1) == 1 && climb_kind(340, 9800, 0, 1) == 2 && climb_kind(740, 1400, 740, 1) == 2 && climb_kind(1400, 200, 1400, 1) == 0 && climb_kind(130, 100, 130, 1) == 0, "over, up, or neither");
    for (int h = 0; h < 900; h += 10) CHECK(cover_stand_cu(h) >= 330 && cover_stand_cu(h) <= 567 && climb_ms(1, h) < climb_ms(2, 900) + 1, "stand %d", h);
}
static void in_and_along(void) {
    printf("== in, along it, and off it ==\n");
    CHECK(take_it(0, -16, 0) == COVER_HELD && K.kind == 1, "a low wall in front: on %d kind %d", K.on, K.kind);
    CHECK(fabsf(ME->z - (-19.4f + 0.97f + 0.12f)) < 0.03f && fabsf(ME->x) < 0.05f && K.nz > 0.99f, "you press to it: z %.2f", ME->z);
    CHECK(ME->crouching && K.hidden && fabsf(K.top - 3.4f) < 0.1f, "you kneel (%d), and its top is %.2f", ME->crouching, K.top);
    still(1); CHECK(K.took == 1 && K.way == 2, "way %d", K.way);
    int n = 0; while (n++ < 300 && K.on && K.right > 0.72f) step(0, 1, 0, 0, 0, 0);
    CHECK(K.on && fabsf(ME->x - 5.3f) < 0.2f && K.way == 1, "along it to the right end: x %.2f (n %d) way %d right %.2f", ME->x, n, K.way, K.right);
    for (int k = 0; k < 60; k++) step(0, 1, 0, 0, 0, 0);
    CHECK(K.on && ME->x < 6.0f, "and it stops you there: x %.2f", ME->x);
    n = 0; while (n++ < 400 && K.on && K.left > 0.72f) step(0, -1, 0, 0, 0, 0);
    CHECK(K.on && fabsf(ME->x + 5.3f) < 0.2f && K.way == -1, "and to the left: x %.2f way %d", ME->x, K.way);
    for (int k = 0; k < 10; k++) step(-1, 0, 0, 0, 0, 0);
    CHECK(K.on, "a nudge back is not leaving"); for (int k = 0; k < 14; k++) step(-1, 0, 0, 0, 0, 0);
    CHECK(!K.on && K.left_it == 1 && !ME->crouching, "pushing off it is"); still(10);
    CHECK(take_it(0, -16, 0) == COVER_HELD, "again"); step(0, 0, 0, 1, 0, 0); CHECK(!K.on, "the key again lets go");
    CHECK(take_it(40, -14, 0) == COVER_HELD && K.kind == 2 && !ME->crouching && K.way == 0, "a high wall: kind %d, standing, way %d", K.kind, K.way);
    CHECK(take_it(40, -15.5f, 180) == COVER_HELD, "with your back to it, it still takes you there");
    CHECK(!take_it(280, -16, 0), "a kerb is not cover"); CHECK(!take_it(0, 40, 0), "nor is the open");
    CHECK(take_it(80, -16.8f, 0) == COVER_HELD && K.left < 2 && K.right < 2, "a crate: %.2f %.2f", K.left, K.right);
    CHECK(take_it(160, -16, 0) == COVER_HELD && fabsf(fabsf(K.nx) - 0.5f) < 0.02f && fabsf(K.nz - 0.866f) < 0.02f, "a wall at an angle: %.2f %.2f", K.nx, K.nz);
    for (int k = 0; k < 40; k++) step(0, 1, 0, 0, 0, 0);
    CHECK(K.on && !in_wall(0.05f), "along that one too");
    CHECK(take_it(242, -16, 0) == COVER_HELD && K.right > 90, "the inside of a corner is no end: right %.1f", K.right);
    for (int k = 0; k < 200; k++) step(0, 1, 0, 0, 0, 0);
    CHECK(!in_wall(0.05f) && ME->x < 245.2f, "and you do not walk into it: x %.2f", ME->x);
    /* running with the key held: the first that comes */
    stand(0, 0, 10, 0); n = 0; while (n++ < 200 && K.on != COVER_HELD) step(1, 0, 0, 1, 0, 0);
    CHECK(K.on == COVER_HELD && n > 20, "running at it with the key held slams you into it (%d ticks)", n); for (int k = 0; k < 30; k++) step(1, 0, 0, 1, 0, 0); CHECK(K.on == COVER_HELD, "and holding on does not let go");
    /* nobody in it by accident */
    stand(0, 0, -16, 0); for (int k = 0; k < 100; k++) step(1, 0, 0, 0, 0, 0); CHECK(!K.on, "walking into a wall is walking into a wall");
}
static PlayerState *mark(int i, float x, float y, float z) {
    PlayerState *p = &local_state.players[i]; memset(p, 0, sizeof *p); p->id = i; p->active = 1; p->state = STATE_ALIVE; p->health = 100000; p->scene_id = SCENE_CUSTOM_LEVEL; p->x = x; p->y = y; p->z = z; p->is_bot = 0; g_only = i; return p;
}
static int shoot(int ticks, int fire, int aim, PlayerState *at) { int h = at->health; for (int k = 0; k < ticks; k++) { ME->ammo[WPN_AR] = 30; at->vx = at->vz = 0; step(0, 0, 0, 0, fire, aim); } return h - at->health; }
/* (a run counts its own damage: how many shots found it) */
static int lands(int ticks, PlayerState *at) { int n = 0; for (int k = 0; k < ticks; k++) { int was = ME->hit_feedback; ME->ammo[WPN_AR] = 30; at->health = 100000; step(0, 0, 0, 0, 1, 1); n += ME->hit_feedback > was; } return n; }
static void look_at(const PlayerState *p) {      /* as the client does: from where the gun will be */
    float x = ME->x + K.reach[0], y = ME->y + EYE_HEIGHT + K.reach[1], z = ME->z + K.reach[2], dx = p->x - x, dy = p->y + 2.0f - y, dz = p->z - z;
    ME->yaw = atan2f(-dx, -dz) * 57.29578f; ME->pitch = atan2f(dy, sqrtf(dx * dx + dz * dz)) * 57.29578f;
}
static void shooting(void) {
    printf("== shooting from it ==\n");
    PlayerState *m = mark(5, 0, 0, -60); float g[3], at[3];
    stand(0, 0, -16, 0); look_at(m); int open = shoot(60, 1, 0, m); CHECK(open == 0, "a wall stops a bullet: %d got through", open);
    m = mark(5, 0, 0, -60); stand(9, 0, -16, 0); look_at(m); open = shoot(60, 1, 0, m); CHECK(open > 100, "past its end nothing does: %d", open);
    take_it(0, -16, 0); m = mark(5, 0, 0, -60); look_at(m); still(3); look_at(m);
    CHECK(K.way == 2 && K.hidden, "way %d", K.way); seen(at); CHECK(at[1] < K.top, "what they can aim at is under its top: %.2f", at[1]);
    int none = shoot(30, 0, 1, m); CHECK(none == 0 && K.out > 0.99f && !K.hidden && !ME->crouching, "aiming brings you out: %.2f", K.out);
    phys_gun_at(ME, g); CHECK(g[1] > K.top + 0.4f && g[1] < 5.8f, "the gun is over it: %.2f", g[1]); seen(at); CHECK(at[1] > K.top, "and so is your head: %.2f", at[1]);
    look_at(m); int out = shoot(60, 1, 1, m); CHECK(out > 100, "and your shots land: %d", out);
    still(20); CHECK(K.out == 0.0f && K.hidden && ME->crouching, "letting go takes you back down");
    m = mark(5, 0, 0, -60); look_at(m); int blind = 0, hid = 1; for (int k = 0; k < 240; k++) { blind += shoot(1, 1, 0, m); hid &= K.hidden; } CHECK(hid, "a blind shot keeps you hidden"); CHECK(blind > 0 && blind < out * 4 * 6 / 10, "and mostly misses at this range: %d of %d", blind, out * 4);
    m = mark(5, 0, 0, -30); look_at(m); blind = 0; for (int k = 0; k < 240; k++) blind += shoot(1, 1, 0, m); CHECK(blind > out, "close by it is worth something: %d", blind);
    /* round the end of a high one */
    take_it(40, -14, 0); m = mark(5, 40, 0, -60); look_at(m); none = shoot(60, 1, 1, m); CHECK(none == 0 && K.out == 0 && K.shot == 0, "in the middle of a wall there is no shot: %d", none);
    int n = 0; while (n++ < 400 && K.right > 0.72f) { ME->yaw = 0; step(0, 1, 0, 0, 0, 0); } m = mark(5, 42, 0, -60); still(2); look_at(m);
    shoot(20, 0, 1, m); phys_gun_at(ME, g); CHECK(K.way == 1 && g[0] > 46.4f && g[0] < 49.0f, "round its end: gun at x %.2f", g[0]); look_at(m); out = shoot(60, 1, 1, m); CHECK(out >= 100, "lands: %d", out);
    /* a pillar's two sides */
    take_it(80, -16.8f, 0); ME->yaw = 30; still(3); int l = K.way; ME->yaw = -30; still(3); CHECK(l == -1 && K.way == 1, "a crate: the side you look to (%d, %d)", l, K.way);
    /* and with your back to the wall you shoot what comes up behind you */
    take_it(0, -16, 0); m = mark(5, 3, 0, 20); ME->yaw = 180; still(4); look_at(m); out = shoot(60, 1, 0, m); CHECK(K.outward && out > 100, "looking away from it: outward %d, %d", K.outward, out);
    mark(5, 0, 0, 0)->active = 0;
}
static int go(float x, float y, float z, float yaw, int ticks, float *hi) { stand(x, y, z, yaw); still(3); *hi = ME->y; int w = 0; for (int k = 0; k < ticks; k++) { step(!w || K.climb, 0, !w, 0, 0, 0); if (ME->y > *hi) *hi = ME->y; if (K.climb) w |= K.climb; } return w; }
/* the bow in cover: nobody shoots one blind, so pulling brings you out; what takes the trigger from you lets the string down, it shoots nothing */
static int arrows(void) { int n = 0; for (int i = 0; i < MAX_PROJECTILES; i++) n += local_state.projectiles[i].active && local_state.projectiles[i].weapon == WPN_BOW; return n; }
static void archer(void) {
    printf("== the bow ==\n");
    for (int thumb = 0; thumb < 2; thumb++) {
        memset(local_state.projectiles, 0, sizeof local_state.projectiles);
        take_it(0, -16, 0); PlayerState *m = mark(5, 0, 0, -60); look_at(m); still(3); look_at(m); K.thumb = thumb; ME->current_weapon = WPN_BOW; ME->ammo[WPN_BOW] = 12;
        int before = 0; m->health = 1000; for (int k = 0; k < 90; k++) { K.thumb = thumb; m->vx = m->vz = 0; step(0, 0, 0, 0, 1, 0); before += arrows(); }
        CHECK(before == 0 && ME->bow_draw == bow_full_ticks() && K.out > 0.99f, "holding it draws, and you are out (thumb %d): %d went off, drawn %d, out %.2f", thumb, before, ME->bow_draw, K.out);
        look_at(m); step(0, 0, 0, 0, 1, 0); step(0, 0, 0, 0, 0, 0); CHECK(arrows() == 1, "let go it shoots: %d", arrows());
        for (int k = 0; k < 40; k++) { m->vx = m->vz = 0; step(0, 0, 0, 0, 0, 0); } CHECK(m->health + m->shield <= 1100 - bow_damage(bow_full_ticks()), "over the wall and into him: %d and %d left of 1000 and 100", m->health, m->shield); CHECK(K.out == 0 && K.hidden, "and you are down again");
    }
    take_it(0, -16, 0); ME->current_weapon = WPN_BOW; ME->ammo[WPN_BOW] = 12; for (int k = 0; k < 60; k++) step(0, 0, 0, 0, 0, 1);
    CHECK(ME->bow_draw == bow_half_ticks() && K.out > 0.99f && !arrows(), "the right button: out, half drawn, and held there (%d)", ME->bow_draw);
    /* a drawn bow and the cover key; and a wall you climb */
    stand(0, 0, -15.5f, 0); ME->current_weapon = WPN_BOW; ME->ammo[WPN_BOW] = 12; int went; for (int k = 0; k < 60; k++) step(0, 0, 0, 0, 1, 0);
    step(0, 0, 0, 1, 1, 0); for (int k = 0; k < 10; k++) step(0, 0, 0, 0, 1, 0);
    went = 12 - ME->ammo[WPN_BOW]; CHECK(K.on && !went, "into cover with it drawn: %d went off", went);
    stand(0, 0, -15.5f, 0); ME->current_weapon = WPN_BOW; ME->ammo[WPN_BOW] = 12; int up = 0; for (int k = 0; k < 60; k++) step(0, 0, 0, 0, 1, 0);
    for (int k = 0; k < 60; k++) { step(1, 0, k > 5, 0, 1, 0); up |= K.climb; }
    went = 12 - ME->ammo[WPN_BOW]; CHECK(up && !went, "and over a wall (%d): %d went off", up, went);
    memset(local_state.projectiles, 0, sizeof local_state.projectiles); mark(5, 0, 0, 0)->active = 0;
}
static void climbing(void) {
    printf("== over it, and up it ==\n"); float hi;
    int w = go(0, 0, -17.2f, 0, 40, &hi); CHECK(w == 1 && ME->z < -21.3f && K.overs == 1, "a low wall: over it (%d), z %.2f", w, ME->z); CHECK(hi < 4.2f, "with a hand on it, not a leap: %.2f", hi);
    w = go(120, 0, -11.8f, 0, 60, &hi); CHECK((w & 2) && fabsf(hi - 7.4f) < 1.0f && K.ups == 1, "a platform: up onto it (%d), %.2f", w, hi); still(30); CHECK(fabsf(ME->y - 7.4f) < 0.1f && ME->on_ground, "and you stand on it: %.2f", ME->y);
    w = go(320, 0, -12.6f, 0, 170, &hi); still(40); CHECK((w & 2) && fabsf(ME->y - 19.0f) < 0.1f, "a house: a jump, then a hand on its edge: %.2f (%d)", ME->y, w);
    w = go(360, 0, -12.6f, 0, 200, &hi); CHECK(!w && hi < 24, "a tower: no (%d, %.2f)", w, hi);
    w = go(200, 0, -17.2f, 0, 30, &hi); CHECK(!w && !in_wall(0.05f), "no room over it: no (%d)", w);
    w = go(280, 0, -17.2f, 0, 30, &hi); CHECK(!w, "a kerb needs no hand");
    stand(0, 0, -16.6f, 0); still(2); for (int k = 0; k < 60; k++) step(0, 0, k < 3, 0, 0, 0); CHECK(!K.overs && !K.ups, "a jump on the spot is a jump");
    /* out of cover, over the top */
    take_it(0, -16, 0); step(1, 0, 1, 0, 0, 0); CHECK(K.climb == 1 && !K.on, "the jump key behind something low takes you over it"); for (int k = 0; k < 40; k++) step(0, 0, 0, 0, 0, 0); CHECK(ME->z < -21.3f && ME->on_ground, "z %.2f", ME->z);
    take_it(0, -16, 0); step(-1, 0, 1, 0, 0, 0); CHECK(!K.climb && !K.on, "pushing away from it, it is a jump"); still(60);
    /* no bullets in the hand that climbs */
    PlayerState *m = mark(5, 120, 0, 40); stand(120, 0, -11.8f, 0); still(2); int h = m->health; for (int k = 0; k < 12; k++) step(1, 0, 1, 0, 1, 0); CHECK(K.climb && m->health == h && ME->ammo[WPN_AR] >= 29, "and no shooting meanwhile"); m->active = 0;
}
static void at_random(void) {
    printf("== a thousand runs of random keys ==\n"); int stuck = 0, inside = 0, took = 0, over = 0, up = 0, fell = 0, held = 0; unsigned r = 12345;
#define RND(n) ((r = r * 1664525u + 1013904223u) >> 8) % (n)
    static const float at[11] = { 0, 40, 80, 120, 160, 200, 240, 280, 320, 360, 20 };
    for (int run = 0; run < 1000; run++) {
        float cx = at[RND(11)]; stand(cx + (float)(int)(RND(24)) - 12, 0, -20 + (float)(int)(RND(40)) - 20, (float)(RND(360))); if (in_wall(0)) continue;
        float fwd = 1, str = 0; int j = 0, c = 0, f = 0, a = 0;
        for (int k = 0; k < 400; k++) {
            if (RND(24) == 0) { fwd = (float)(int)(RND(3)) - 1; str = (float)(int)(RND(3)) - 1; }
            if (RND(20) == 0) j = !j;
            if (RND(16) == 0) c = !c;
            if (RND(14) == 0) f = !f;
            if (RND(30) == 0) a = !a;
            if (RND(10) == 0) ME->yaw = (float)(RND(360));
            step(fwd, str, j, c, f, a); held += K.on == COVER_HELD;
            if (K.on == COVER_HELD && in_wall(0.03f)) inside++;
            if (ME->y < -0.5f || ME->x != ME->x) fell++;
        }
        for (int k = 0; k < 60; k++) step(0, 0, 0, 0, 0, 0);
        if (K.on) step(0, 0, 0, 1, 0, 0);
        still(3); if (in_wall(0.08f)) { inside++; if (inside < 5) printf("  run %d: inside %d at %.2f %.2f %.2f\n", run, in_wall(0.08f), ME->x, ME->y, ME->z); }
        float most = 0; for (int q = 0; q < 4 && most < 1.0f; q++) { ME->yaw = (float)q * 90; float x = ME->x, z = ME->z; for (int k = 0; k < 30; k++) step(1, 0, 0, 0, 0, 0); float d = hypotf(ME->x - x, ME->z - z); if (d > most) most = d; }
        stuck += most < 1.0f; took += K.took; over += K.overs; up += K.ups;
    }
    printf("  taken %d, over %d, up %d, ticks behind something %d\n", took, over, up, held);
    CHECK(!inside && !stuck && !fell, "inside a wall %d, stuck %d, through the floor %d", inside, stuck, fell); CHECK(took > 200 && over > 30 && up > 30, "and it did all of it");
}
/* ---- BIG_O ------------------------------------------------------------------------------------------------------------------------------------------------ */
static BigoRun R; static BigoCity C;
static int map_cb(const void **b) { *b = map_geo; return map_count; }
static void damage_hook(ServerState *s, int slot, int amount, unsigned now_ms) { (void)now_ms; PlayerState *p = &s->players[slot]; p->health -= amount; if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; } }
static void cars(void) {
    printf("== a parked car ==\n"); g_only = -1; N = 0; box(0, -1, 0, 1, 0.5f, 1); load(); witness_ai_reset(3u, t); witness_ai_set_map_hook(map_cb);
    bigo_run_start(&R, 7u, t, 0, damage_hook); bigo_run_choose(&R, 0, t); bigo_cars_solid(&R, &local_state); phys_set_solid_hooks(bigo_cars_solid_ray, bigo_cars_solid_push);
    for (int kind = 0; kind < 6; kind++) for (int turn = 0; turn < 3; turn++) {
        memset(local_state.buggies, 0, sizeof local_state.buggies); memset(R.cars.mine, 0, sizeof R.cars.mine);
        float yaw = turn == 0 ? 0.0f : turn == 1 ? 90.0f : 37.0f, hi; int k = bigo_cars_put(&R, &local_state, 0x77u, kind, 1, 0, 0, -20, yaw); BuggyState *b = &local_state.buggies[k];
        float road = b->y - 2.0f; (void)road; char who[40]; snprintf(who, sizeof who, "car %d at %.0f", kind, yaw);
        stand(0, 0, -8, 0); for (int n = 0; n < 120; n++) step(1, 0, 0, 0, 0, 0); CHECK(turn == 2 || ME->z > -20 && ME->y < 0.3f, "%s: nobody walks through it: z %.2f y %.2f", who, ME->z, ME->y);
        CHECK(take_it(0, -11.0f, 0) == COVER_HELD || take_it(0, -13.5f, 0) == COVER_HELD, "%s: it is cover", who); float want = turn == 2 ? 0.9f : 0.99f; CHECK(K.kind == 1 && K.nz > 0.5f, "%s: kind %d n %.2f %.2f", who, K.kind, K.nx, K.nz); (void)want;
        PlayerState *m = mark(5, ME->x, 0, -70); ME->yaw = 0; still(2); look_at(m); shoot(20, 0, 1, m); look_at(m); int h = lands(150, m); if (!h) printf("  yaw %.1f pitch %.1f me %.2f %.2f n %.2f %.2f left %.2f right %.2f reach %.2f %.2f %.2f\n", ME->yaw, ME->pitch, ME->x, ME->z, K.nx, K.nz, K.left, K.right, K.reach[0], K.reach[1], K.reach[2]);
        CHECK(h >= 5, "%s: over it: %d (way %d gun %.2f top %.2f)", who, h, K.way, K.gun[1], K.top); m->active = 0;
        b->active = 0; still(10); CHECK(!K.on, "%s: it drove off, and so did your cover", who); b->active = 1;
        stand(0, 9, -20, 0); still(80); CHECK(ME->on_ground && ME->y > 1.9f && ME->y < 5.2f, "%s: you can stand on it: %.2f", who, ME->y);
        if (turn != 2) { int w = go(turn ? 0 : 0, 0, turn ? -16.9f : -14.5f, 0, 60, &hi); CHECK(w, "%s: and get over it, or up on it", who); }
    }
    memset(local_state.buggies, 0, sizeof local_state.buggies);
}
/* ---- the real city: every kind of it, what there is to hide behind and to climb, and random keys in it ------------------------------------------------------ */
static CustomLevelData L; static int g_kind0;
static void city_at(float x, float z) {
    static float f[12][LEVEL_BOXES_MAX]; static int mi[LEVEL_BOXES_MAX]; static unsigned char rp[LEVEL_BOXES_MAX]; bigo_city_build_at(&C, &L, x, z);
    for (int i = 0; i < L.count; i++) { const LevelBox *b = &L.boxes[i]; const float v[12] = { b->x, b->y, b->z, b->w, b->h, b->d, b->r, b->g, b->b, b->rot_x, b->rot_y, b->rot_z }; for (int k = 0; k < 12; k++) f[k][i] = v[k]; mi[i] = b->material_idx; rp[i] = (unsigned char)b->ramp; }
    phys_set_custom_level(f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], mi, L.count, L.ground_plane_enabled, L.ground_plane_squares); phys_set_custom_level_orient(f[9], f[10], f[11], rp, L.count);
    for (int i = 0; i < L.material_count; i++) g_custom_level_material_friction[i] = L.materials[i].friction;
    phys_set_custom_level_terrain(L.ground, L.ground_w, L.ground_h, L.ground_cell, L.ground_x, L.ground_z); phys_set_scene(SCENE_CUSTOM_LEVEL);
}
static int city_wall(float slack) {      /* is he in a box of the city's? (The ones that lie at an angle are ramps and roofs) */
    for (int i = 1; i < map_count; i++) { Box b = map_geo[i]; if (phys_box_orient(i)) continue;
        if (fabsf(ME->x - b.x) < b.w * 0.5f + 0.97f - slack && fabsf(ME->z - b.z) < b.d * 0.5f + 0.97f - slack && ME->y < b.y + b.h * 0.5f - 1.3f && ME->y + 3.0f > b.y - b.h * 0.5f) return i; }
    return 0;
}
static void the_city(int say, int runs) {
    printf("== the city ==\n"); g_only = -1; phys_set_solid_hooks(NULL, NULL); unsigned r = 777; int kinds = BIGO_KINDS;
    for (int kind = g_kind0; kind < kinds; kind++) {
        bigo_city_init_kind(&C, 7u + (unsigned)kind, kind); city_at(0, 0); int spots = 0, low = 0, high = 0, over = 0, up = 0, took = 0, inside = 0, under = 0, stuck = 0; float P = (float)C.pitch;
        for (int run = 0; run < runs; run++) {
            float x = (float)((int)(RND(3)) - 1) * P + (float)((int)(RND(30)) - 15), z = (float)((int)(RND(2000)) - 1000) * 0.001f * P, y; if (run & 1) { float q = x; x = z; z = q; }
            if (!bigo_city_street_y(&C, x, z, &y)) continue;
            city_at(x, z);      /* (what is small is only there near you) */
            stand(x, y + 0.3f, z, (float)(RND(360))); if (city_wall(0)) continue;
            still(20); spots++; for (int i = 1, w = 0; i < map_count && !w; i++) {      /* (the longer side of anything chest-high, one way or the other) */
                Box q = map_geo[i]; float g = bigo_city_ground_y(&C, q.x, q.z), top = q.y + q.h * 0.5f - g; if (top < 2.4f || top > 5.0f || fmaxf(q.w, q.d) < 3.0f || q.y - q.h * 0.5f > g + 1.6f) continue;
                if (hypotf(q.x - ME->x, q.z - ME->z) < 45.0f) { w = 1; low++; } }
            CoverSpot q; int k = 0; for (int d = 0; d < 8 && !k; d++) k = cover_look(ME, sinf((float)d * 0.785f), cosf((float)d * 0.785f), 28.0f, &q);
            high += k > 0;
            float fwd = 1, str = 0; int j = 0, c = 0, ups = 0, in = 0; float yaw0 = ME->yaw;
            for (int n = 0; n < 300; n++) {
                if (RND(40) == 0) { fwd = (RND(5)) ? 1.0f : -1.0f; str = (float)(int)(RND(3)) - 1; }
                if (RND(22) == 0) j = !j;
                if (RND(26) == 0) c = !c;
                if (RND(50) == 0) ME->yaw = yaw0 = (float)(RND(360));
                float wx = ME->x, wy = ME->y, wz = ME->z; step(fwd, str, j, c, 0, (n / 60) & 1);
                if (K.ups > ups) { ups = K.ups; if (say && K.to[1] - K.from[1] > 5.0f) printf("  kind %d: up from %.1f,%.1f,%.1f yaw %.0f to %.1f\n", kind, wx, wy, wz, yaw0, K.to[1]); }
                in = K.on == COVER_HELD && city_wall(0.10f) ? in + 1 : 0; if (in == 9) { inside++; if (say) printf("  kind %d: behind it, in box %d at %.2f %.2f %.2f\n", kind, city_wall(0.10f), ME->x, ME->y, ME->z); }
                if ((K.on || K.climb) && ME->y < bigo_city_ground_y(&C, ME->x, ME->z) - 1.5f) { under++; if (say) printf("  kind %d: under the ground (%.2f) at %.2f %.2f %.2f, on %d climb %d (from %.1f %.1f %.1f to %.1f %.1f %.1f), a tick ago %.2f %.2f %.2f\n", kind, bigo_city_ground_y(&C, ME->x, ME->z), ME->x, ME->y, ME->z, K.on, K.climb, K.from[0], K.from[1], K.from[2], K.to[0], K.to[1], K.to[2], wx, wy, wz); }
            }
            took += K.took; over += K.overs; up += K.ups; if (K.on) step(0, 0, 0, 1, 0, 0);
            for (int n = 0; n < 60; n++) step(0, 0, 0, 0, 0, 0);
            float most = 0; for (int a = 0; a < 6 && most < 1.2f; a++) { ME->yaw = (float)a * 60; float ox = ME->x, oz = ME->z; for (int n = 0; n < 34; n++) step(1, 0, n > 6 && n < 12, 0, 0, 0); float m = hypotf(ME->x - ox, ME->z - oz); if (m > most) most = m; }
            if (most < 1.2f) { stuck++; if (say) printf("  kind %d: stuck at %.2f %.2f %.2f\n", kind, ME->x, ME->y, ME->z); }
        }
        printf("  %-14s %3d places: something chest-high within 45 of %3d, a wall within 28 of %3d; taken %3d, over %3d, up %3d\n", bigo_city_kind_label(C.kind), spots, low, high, took, over, up);
        CHECK(spots > runs / 3 && high > spots / 5 && (low >= spots / 4 || kind == BIGO_KIND_GARDENS || kind == BIGO_KIND_SUNBELT), "%s: %d of %d places have something to hide behind", bigo_city_kind_label(C.kind), low, spots); CHECK(!inside && !under && !stuck, "%s: in a wall %d, under the ground %d, stuck %d", bigo_city_kind_label(C.kind), inside, under, stuck);
    }
}
static int under_fire(int ms, int *shots) {      /* what The Men do to you in so long */
    int lost = 0; *shots = 0; WitnessManShot s; while (witness_ai_poll_man_shot(&s)) {}
    for (int n = 0; n < ms / 16; n++) { ME->health = 100; ME->shield = 0; step(0, 0, 0, 0, 0, K.on && K.thumb); witness_ai_tick(&local_state, t); lost += 100 - ME->health; while (witness_ai_poll_man_shot(&s)) (*shots)++; }
    return lost;
}
static void the_men(void) {
    printf("== The Men shoot at you ==\n"); g_only = -2; local_state.game_mode = MODE_ZOMBIES; N = 0; box(0, 0, -20, 26, 3.4f, 1.4f); box(0, 0, -80, 200, 20, 2); box(0, 0, 40, 200, 20, 2); load();
    int lost[3], shots[3];
    for (int what = 0; what < 3; what++) {
        memset(local_state.players + 1, 0, sizeof local_state.players[0] * (MAX_CLIENTS - 1)); witness_ai_reset(5u, t); witness_ai_set_map_hook(map_cb);
        WitnessCityOrders o; memset(&o, 0, sizeof o); o.men = 3; o.men_hp = 9000; o.gap_ms = 900000; o.hunt = 1; o.sight_m = 200; o.range_m = 60; o.hit_pct = 60; o.damage = 5; o.cooldown_ms = 700; o.react_ms = 300; witness_ai_set_city_orders(&o);
        int ids[3]; for (int k = 0; k < 3; k++) { ids[k] = witness_ai_spawn_the_men(&local_state, 0, 60, 10, (float)(k * 6 - 6), 0, -62, t); }
        if (what) {      /* they have seen where he went: nobody sees over a wall taller than he is (humanoid.h) */
            int n; B[1][0] = -40; load(); stand(0, 0, -16, 0); under_fire(700, &n); B[1][0] = 1.7f; load(); take_it(0, -16, 0);
        } else { stand(0, 0, -17.6f, 0); ME->y = 0; }
        if (!what) { N = 1; B[1][0] = -5; load(); }
        K.thumb = what == 2; (void)ids; lost[what] = under_fire(what == 1 ? 2100 : 6000, &shots[what]);
        if (what == 1) { int more, l = 0; for (int n = 0; n < 12 && !l; n++) l = under_fire(1000, &more); CHECK(l > 0, "and in the end they come round it: %d", l); }
        if (!what) { B[1][0] = 1.7f; N = 3; load(); }
    }
    printf("  in the open %d hurt of %d shots, behind it %d of %d, out over it %d of %d\n", lost[0], shots[0], lost[1], shots[1], lost[2], shots[2]);
    CHECK(lost[0] > 40, "in the open they hurt you: %d", lost[0]); CHECK(lost[1] == 0, "behind it they do not: %d", lost[1]); CHECK(shots[1] > 0, "but they keep you there: %d shots", shots[1]); CHECK(lost[2] > 0 && lost[2] < lost[0], "looking over it, some of them: %d", lost[2]);
}
/* one of The Men with a wall near him, and you in the street */
typedef struct { int was[4], shots, hurt_down, hurt_up, up_low, kneel; float far_; } HideRun;
static int man_at(float x, float z, int pct) {
    static WitnessHide h; h = *cover_for_men(); h.pct = pct; memset(local_state.players + 1, 0, sizeof local_state.players[0] * (MAX_CLIENTS - 1)); witness_ai_reset(5u, t); witness_ai_set_map_hook(map_cb); witness_ai_set_hide(&h); witness_ai_set_zombie_target(0); local_state.story_phase = STORY_PHASE_PLAYING;
    WitnessCityOrders o; memset(&o, 0, sizeof o); o.men = 1; o.men_hp = 9000; o.gap_ms = 900000; o.hunt = 1; o.sight_m = 200; o.range_m = 70; o.hit_pct = 60; o.damage = 5; o.cooldown_ms = 700; o.react_ms = 300; witness_ai_set_city_orders(&o);
    WitnessManShot s; while (witness_ai_poll_man_shot(&s)) {}
    int c = witness_ai_spawn_the_men(&local_state, 0, 60, 10, x, 0, z, t); (void)c; for (int i = 1; i < MAX_CLIENTS; i++) if (local_state.players[i].active && witness_ai_role_for_player(i) == WITNESS_AI_ROLE_THE_MEN) return i; return 0;
}
static HideRun his(int id, int ticks, int fire) {
    HideRun r; memset(&r, 0, sizeof r); PlayerState *m = &local_state.players[id]; WitnessManShot s; float x0 = m->x, z0 = m->z;
    for (int n = 0; n < ticks; n++) {
        for (int i = 1; i < MAX_CLIENTS; i++) if (i != id && local_state.players[i].active) witness_ai_despawn_body(&local_state, i);      /* only the two of you */
        m->health = 9000; m->shield = 100; if (fire) { PlayerState head = *m; if (!m->crouching) head.y += witness_ai_eye_up(m) - 1.0f; look_at(&head); ME->ammo[WPN_AR] = 30; }
        int st = witness_ai_man_hides(id), hp = m->health + m->shield; step(0, 0, 0, 0, fire, 0); if (m->health + m->shield < hp) { if (st == 2 && witness_ai_man_hides(id) == 2 && m->crouching) r.hurt_down++; else if (st == 3) r.hurt_up++; }
        st = witness_ai_man_hides(id); r.was[st]++; r.kneel += m->crouching; if (st == 3 && m->crouching) r.up_low++;
        while (witness_ai_poll_man_shot(&s)) r.shots++; float d = hypotf(m->x - x0, m->z - z0); if (d > r.far_) r.far_ = d;
    }
    return r;
}
static void sees_you(int id) { PlayerState *m = &local_state.players[id]; float x = m->x, z = m->z; B[1][0] = -40; load(); his(id, 40, 0); B[1][0] = 1.7f; load(); m->x = x; m->z = z; m->vx = m->vz = 0; }      /* before there is a wall between you: it is taller than he is */
static void they_hide(void) {
    printf("== and take cover from you ==\n"); g_only = -2; local_state.game_mode = MODE_ZOMBIES; N = 0; box(3, 0, -48, 12, 3.4f, 1.4f); box(0, 0, -120, 260, 20, 2); box(0, 0, 60, 260, 20, 2); load();
    stand(0, 0, 0, 0); int id = man_at(0, -62, 100); PlayerState *m = &local_state.players[id]; sees_you(id); HideRun r = his(id, 1500, 0);
    printf("  a low wall: %d ticks in the open, %d running to it, %d down, %d up; %d shots; at %.1f %.1f\n", r.was[0], r.was[1], r.was[2], r.was[3], r.shots, m->x, m->z);
    CHECK(id && r.was[2] > 250 && r.was[3] > 150 && r.was[0] < 200, "he takes it"); CHECK(r.shots > 8, "and shoots over it: %d", r.shots); CHECK(!r.up_low && abs(r.kneel - r.was[2]) < 25, "kneeling when he is down, and only then: %d %d", r.kneel, r.up_low);
    CHECK(m->z < -48.7f - 0.9f && m->z > -52.0f && fabsf(m->x - 3) < 6.5f, "behind it: %.1f %.1f", m->x, m->z);
    r = his(id, 1500, 1); printf("  you shoot at him all the while: %d hits down, %d up; %d down, %d up\n", r.hurt_down, r.hurt_up, r.was[2], r.was[3]); CHECK(r.hurt_down == 0, "down there you do not hit him: %d", r.hurt_down); CHECK(r.hurt_up > 0, "up, you do: %d", r.hurt_up);
    ME->x = 3; ME->z = -72; r = his(id, 260, 0); CHECK(!witness_ai_man_hides(id) || m->z > -47.0f, "you come round it: so does he (%d at %.1f)", witness_ai_man_hides(id), m->z);
    stand(0, 0, 0, 0); id = man_at(0, -62, 100); m = &local_state.players[id]; sees_you(id); his(id, 400, 0); int had = witness_ai_man_hides(id); B[1][0] = -40; load(); r = his(id, 260, 0); CHECK(had && !witness_ai_man_hides(id), "it falls: %d, %d", had, witness_ai_man_hides(id)); B[1][0] = 1.7f; load();
    stand(0, 0, 0, 0); id = man_at(0, -62, 0); r = his(id, 900, 0); CHECK(!r.was[1] && !r.was[2] && r.shots > 5, "one who does not, stands there: %d shots", r.shots);
    /* round the end of a high one */
    N = 0; box(14, 0, -50, 22, 14, 2); box(0, 0, -120, 260, 20, 2); box(0, 0, 60, 260, 20, 2); load(); stand(0, 0, 0, 0); id = man_at(-3, -62, 100); m = &local_state.players[id]; r = his(id, 1800, 0);
    printf("  round a corner: %d open, %d running, %d behind it, %d out; %d shots; at %.1f %.1f\n", r.was[0], r.was[1], r.was[2], r.was[3], r.shots, m->x, m->z); CHECK(r.was[2] > 200 && r.was[3] > 100 && r.shots > 5 && !r.kneel, "he steps out of it to shoot");
    N = 0; box(0, 0, -120, 260, 20, 2); box(0, 0, 60, 260, 20, 2); load(); stand(0, 0, 0, 0); id = man_at(0, -62, 100); r = his(id, 600, 0); CHECK(!r.was[1] && !r.was[2] && r.shots > 3, "nothing to hide behind: he shoots where he stands (%d)", r.shots);
    witness_ai_set_hide(NULL); local_state.players[id].active = 0;
}
/* four of them come at you in a street, with what stands in it, and without */
static void they_hide_in_the_city(int runs) {
    printf("== in the city ==\n"); g_only = -2; local_state.game_mode = MODE_ZOMBIES; unsigned r = 4711; int kinds[3] = { 0, 4, 5 };
    for (int q = 0; q < 3; q++) for (int with = 0; with < 2; with++) {
        r = 4711u + (unsigned)q; bigo_city_init_kind(&C, 7u + (unsigned)kinds[q], kinds[q]); int st[4] = { 0 }, shots = 0, hurt = 0, inside = 0, under = 0, n = 0, stuck = 0; float P = (float)C.pitch;
        for (int run = 0; run < runs; run++) {
            float x = (float)((int)(RND(3)) - 1) * P, z = ((float)((int)(RND(1000))) * 0.001f - 0.5f) * P, y, my; if (!bigo_city_street_y(&C, x, z, &y)) continue; city_at(x, z);
            stand(x, y + 0.3f, z, 0); memset(local_state.players + 1, 0, sizeof local_state.players[0] * (MAX_CLIENTS - 1)); witness_ai_reset(5u + (unsigned)run, t); witness_ai_set_map_hook(map_cb); witness_ai_set_zombie_target(0); witness_ai_set_hide(with ? cover_for_men() : NULL); local_state.story_phase = STORY_PHASE_PLAYING;
            WitnessCityOrders o; memset(&o, 0, sizeof o); o.men = 4; o.men_hp = 9000; o.gap_ms = 900000; o.hunt = 1; o.sight_m = 200; o.range_m = 70; o.hit_pct = 45; o.damage = 5; o.cooldown_ms = 900; o.react_ms = 500; witness_ai_set_city_orders(&o);
            for (int k = 0; k < 4; k++) { float mx = x + (float)(k * 5 - 8), mz = z - 52 - (float)(k & 1) * 6; if (bigo_city_street_y(&C, mx, mz, &my)) witness_ai_spawn_the_men(&local_state, 0, 60, 10, mx, my + 0.3f, mz, t); }
            WitnessManShot s; while (witness_ai_poll_man_shot(&s)) {}
            float was[8][3] = { { 0 } }; int still_[8] = { 0 };
            for (int k = 0; k < 1250; k++) {
                ME->x = x; ME->z = z; ME->y = y + 0.1f; ME->shield = 100; step(0, 0, 0, 0, 0, 0); hurt += 200 - ME->health - ME->shield; ME->health = 100; ME->shield = 100; while (witness_ai_poll_man_shot(&s)) shots++;
                for (int i = 1, w = 0; i < MAX_CLIENTS && w < 8; i++) { PlayerState *m = &local_state.players[i]; if (!m->active || witness_ai_role_for_player(i) != WITNESS_AI_ROLE_THE_MEN) continue; int h = witness_ai_man_hides(i); st[h]++; n++;
                    if (h >= 2 && k % 25 == 0) { PlayerState me = *ME; ME->x = m->x; ME->y = m->y; ME->z = m->z; inside += city_wall(0.15f) != 0; *ME = me; under += m->y < bigo_city_ground_y(&C, m->x, m->z) - 1.5f; }
                    if (h == 1) { if (hypotf(m->x - was[w][0], m->z - was[w][2]) < 0.02f) still_[w]++; if (still_[w] > 190) { stuck++; still_[w] = 0; } } was[w][0] = m->x; was[w][2] = m->z; w++; }
            }
        }
        printf("  %-14s %s: of their time %2d%% in the open, %2d%% running to something, %2d%% behind it, %2d%% up or out of it; %d shots, %d hurt\n", bigo_city_kind_label(C.kind), with ? "hiding " : "as ever", n ? st[0] * 100 / n : 0, n ? st[1] * 100 / n : 0, n ? st[2] * 100 / n : 0, n ? st[3] * 100 / n : 0, shots, hurt);
        CHECK(!inside && !under && !stuck, "%s: %d in a wall, %d under the ground, %d ran on the spot", bigo_city_kind_label(C.kind), inside, under, stuck); if (with) CHECK((st[2] + st[3]) * 100 > n * 12 && shots > 60, "%s: they find something", bigo_city_kind_label(C.kind));
    }
    witness_ai_set_hide(NULL); memset(local_state.players + 1, 0, sizeof local_state.players[0] * (MAX_CLIENTS - 1)); witness_ai_reset(1u, t); local_state.game_mode = MODE_DEATHMATCH;
}
static float pace(int ticks, float fwd, float str, int run, int fire, int crouch) { float x = ME->x, z = ME->z; for (int k = 0; k < ticks; k++) { ME->in_boost = run; t += 16; for (int i = 1; i < MAX_CLIENTS; i++) local_state.players[i].active = 0; local_update(fwd, str, ME->yaw, 0, fire, -1, 0, crouch, 0, 0, 0, 0, NULL, t); } return hypotf(ME->x - x, ME->z - z) / ((float)ticks * 0.016f); }
static void running(void) {
    printf("== flat out ==\n"); g_only = -1; phys_set_run_hook(cover_run); local_state.game_mode = MODE_DEATHMATCH; N = 0; box(0, 0, -900, 40, 3.4f, 1.4f); load();
    stand(0, 0, 0, 0); pace(60, 1, 0, 0, 0, 0); float walk = pace(100, 1, 0, 0, 0, 0); pace(40, 1, 0, 1, 0, 0); float run = pace(100, 1, 0, 1, 0, 0); printf("  %.1f units a second, flat out %.1f\n", walk, run);
    CHECK(run > walk * 1.30f && run < walk * 1.46f && K.running && K.runs == 1, "faster: %.1f and %.1f", walk, run);
    int n = 140; while (K.running && n < 600) { pace(1, 1, 0, 1, 0, 0); n++; } CHECK(n > 250 && n < 275, "for so long: %d ticks", n); pace(20, 1, 0, 1, 0, 0); CHECK(!K.running && pace(40, 1, 0, 1, 0, 0) < walk * 1.05f, "then no more");
    n = 0; while (!K.running && n < 400) { pace(1, 1, 0, 1, 0, 0); n++; } CHECK(K.running && n < 120, "till some breath is back: %d", n);
    pace(400, 0, 0, 0, 0, 0); CHECK(K.spent == 0, "all of it, in the end: %.2f", K.spent);
    pace(20, 1, 0, 1, 0, 0); CHECK(K.running, "off again"); pace(2, 1, 0, 1, 1, 0); CHECK(!K.running, "a shot ends it"); pace(200, 0, 0, 0, 0, 0);
    pace(30, -1, 0, 1, 0, 0); CHECK(!K.running, "not backwards"); pace(30, 0, 1, 1, 0, 0); CHECK(!K.running, "nor sideways"); pace(30, 0.7f, 0.7f, 1, 0, 0); CHECK(K.running, "at a slant, yes"); pace(3, 1, 0, 1, 0, 1); CHECK(!K.running, "down is not running");
    ME->swims = 0; K.can = 0; pace(30, 1, 0, 1, 0, 0); CHECK(!K.running, "nobody who does not"); K.can = 1;
    /* into cover from it, and over a wall */
    N = 0; box(0, 0, -60, 40, 3.4f, 1.4f); load(); stand(0, 0, 0, 0); n = 0; while (K.on != COVER_HELD && n++ < 200) { ME->in_boost = 1; step(1, 0, 0, 1, 0, 0); } CHECK(K.on == COVER_HELD && !K.running && n < 90, "slams into what comes (%d ticks)", n); ME->in_boost = 0;
    stand(0, 0, 0, 0); n = 0; while (!K.overs && n++ < 200) { ME->in_boost = 1; step(1, 0, ME->z < -57.0f, 0, 0, 0); } CHECK(K.overs == 1, "and goes over it"); while (K.climb) step(1, 0, 0, 0, 0, 0); CHECK(ME->z < -60.6f, "z %.1f", ME->z); ME->in_boost = 0;
}
int main(int argc, char **argv) {
    int say = argc > 1 && !strcmp(argv[1], "say"); if (argc > 3) g_kind0 = atoi(argv[3]); (void)argv;
    local_init_match(1, MODE_DEATHMATCH); g_level_no_auto_traffic = 1; for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    local_state.scene_id = ME->scene_id = SCENE_CUSTOM_LEVEL; ME->active = 1; local_state.story_phase = STORY_PHASE_PLAYING; phys_set_cover_hook(cover_tick);
    yard(); the_rules(); in_and_along(); shooting(); climbing(); at_random(); cars(); running(); the_men(); they_hide(); the_city(say, argc > 2 ? atoi(argv[2]) : 40); they_hide_in_the_city(8);
    g_only = -1; memset(local_state.players + 1, 0, sizeof local_state.players[0] * (MAX_CLIENTS - 1)); local_state.game_mode = MODE_DEATHMATCH; yard(); archer();
    printf("cover: %d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
