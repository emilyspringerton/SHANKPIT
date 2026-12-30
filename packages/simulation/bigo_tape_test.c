/* bigo_tape_test.c -- `make test-bigo-tape`: a run goes on tape and comes back (run_tape.c, bigo_tape.c, PARENA run_tape_rules).
 *   - PARENA's numbers: every kind of number goes into bytes and back, angles turn the short way, a jump is not a walk;
 *   - a real run (witness_ai's horde, the pack, the hands) comes back as it was, at every sample and in between;
 *   - what happened (the city built, shots at walls, blasts, crates taken) happens again, once, in order, at its time;
 *   - recording only looks: not a byte of the run is different after it;
 *   - a tape that was cut off plays up to the cut; one with bytes spoiled, or a field unknown or missing, is safe to play;
 *   - the shelf lists them, newest first, with what became of each;
 *   - it goes anywhere (bigo_reel.c): from any moment to any other, the world is the one that playing up to it gives, to the byte;
 *   - what a click, a tap and the list do (PARENA run_player_rules);
 *   - a day of STORY: what the screen shows of it comes back, its bar says what happened, its quiet can be passed over, its last line says
 *     how it was (or the note beside it, if nobody got to write one), and one that is kept stays. */
int rp_keep_ms(int); int rp_speeds(void); int rp_speed(int); int rp_speed_normal(void); int rp_speed_step(int, int); int rp_tap(int, int, int, int); int rp_tap_side(int, int); int rp_bar_ms(int, int, int); int rp_bar_px(int, int, int);
int rp_resume(int, int); int rp_watched_pm(int, int); int rp_heat_bars(void); int rp_picture_worth(int, int, int, int); int rl_before(int, int, int, int, int, int, int); int rl_scroll_max(int, int, int); int rl_fling(int, int);
int rp_mark_rank(int, int); int rp_busy(int, int, int, int, int, int); int rp_quiet_to(int, int); int rp_picture_day(int, int); int rl_night(int); int rl_wild(int, int, int); int rl_title(int, int, int, int, int, int, int, int); char *rl_title_name(int); int rl_sky(int, int);
int story_good_price(int); int tape_note_ms(void); int tape_worth_ms(int);
#include "bigo_reel.h"
#include "witness_ai.h"
#include "shield_packs.h"
#include "../reflux/reflux_runtime.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
static int map_cb(const void **b) { static float none[6]; *b = none; return 0; }

static ServerState S, V;             /* the run, and what the tape makes of it */
static BigoRun R, U;
static BigoCity C, G;
static BigoTapeHands H, K;
static unsigned t;
typedef struct { int at; PlayerState p[MAX_CLIENTS]; BuggyState b[MAX_BUGGIES]; Projectile q[8]; BigoRun r; BigoTapeHands h; int role[MAX_CLIENTS], strain[MAX_CLIENTS], cls[MAX_CLIENTS]; } Shot;
#define SHOTS 60
static Shot *shots;
static int nshots;
typedef struct { int built, hit, blast, boom; float last[7]; } Heard;
static Heard heard;
static void on_built(float x, float z, int s) { heard.built++; heard.last[0] = x; heard.last[1] = z; (void)s; }
static void on_hit(float a, float b, float c, float d, float e, float f, int w) { const float v[] = { a, b, c, d, e, f, (float)w }; heard.hit++; memcpy(heard.last, v, sizeof v); }
static void on_blast(float a, float b, float c, float r, int d, int w, int q) { (void)a; (void)b; (void)c; (void)r; (void)d; (void)w; (void)q; heard.blast++; }
static void on_boom(float a, float b, float c, float r, int w) { (void)a; (void)b; (void)c; (void)r; (void)w; heard.boom++; }
static const BigoTapeStage STAGE = { on_built, on_hit, on_blast, on_boom };
#define DIR_ "bin/tape_test"

static float wob(int i, float f, float a) { return a * sinf((float)t * 0.001f * f + (float)i); }
/* twenty seconds of a run: a real horde and pack, and by hand everything witness_ai alone does not make (a car, a rocket, a throw) */
static int g_touched;
static const char *play(Shot *last) {
    static ServerState S0; static BigoRun R0;
    memset(&S, 0, sizeof S); memset(&H, 0, sizeof H); t = 500000u; nshots = 0; srand(3);
    S.game_mode = MODE_ZOMBIES;
    PlayerState *h = &S.players[0];
    h->active = 1; h->state = STATE_ALIVE; h->health = 100; h->on_ground = 1; h->current_weapon = WPN_MAGNUM; h->ammo[WPN_MAGNUM] = 8;
    day_night_clock_init(&S.story_clock, 7u, 22);
    witness_ai_reset(3u, t); witness_ai_set_map_hook(map_cb); shield_packs_reset();
    bigo_city_init(&C, 0xC17Eu); C.pickup_count = 1; C.pickups[0].id = 0xDEADBEEFu; C.pickups[0].x = 1e6f;
    bigo_run_start(&R, 77u, t, 0, NULL);
    CHECK(bigo_tape_start(DIR_, 0xC17Eu, 3, "test", t), "a tape opens"); bigo_tape_built(12.5f, -3.25f, 0);
    for (int k = 0; k < 20 * 62; k++) {
        t += 16u;
        bigo_tape_tick(t);
        if (k == 30) { bigo_run_choose(&R, 1, t); H.take = 2; }
        h->x = 3.0f * (float)k * 0.016f; h->z = wob(0, 0.7f, 4.0f); h->vx = 0.05f; h->yaw = wob(1, 1.0f, 200.0f); h->in_fwd = cosf((float)k * 0.1f); h->in_shoot = k & 32;
        H.cam_yaw = fmodf((float)k * 3.1f, 360.0f); H.cam_pitch = wob(2, 2.0f, 60.0f); H.buttons = tape_buttons(0, 0, k & 32, 0, 0, 0, 0, 0, 0); H.clothes = k / 200 % 5;      /* (he changes now and then) */
        if (k % 3 == 0) { witness_ai_zombies_tick(&S, t); witness_ai_tick(&S, t); }
        for (int i = 1; i < MAX_CLIENTS; i++) if (S.players[i].active && S.players[i].state != STATE_DEAD) { PlayerState *p = &S.players[i]; float a = p->yaw * 0.0174533f; p->x += sinf(a) * p->in_fwd * 0.1f; p->z += cosf(a) * p->in_fwd * 0.1f; }
        h->health = 100;
        if (R.phase == BIGO_PHASE_OFFER) { bigo_run_choose(&R, 0, t); H.take = 1; }
        bigo_run_tick(&R, &S, NULL, t);
        BuggyState *b = &S.buggies[3]; b->active = 1; b->id = 3; b->occupant_player_id = -1; b->x = 40.0f + wob(3, 0.5f, 20.0f); b->yaw = wob(4, 0.4f, 175.0f); b->rpm = 900.0f + wob(5, 3.0f, 800.0f); b->rally = 1; R.cars.mine[3] = 1;
        Projectile *q = &S.projectiles[5]; q->active = (k / 100) & 1; q->weapon = WPN_MISSILE; q->x = (float)(k % 100) * 0.9f; q->y = 2.0f;
        if (k == 400) { R.throws[2] = (BigoThrow){ BIGO_THROW_FLY, 4, 5, -1, 3, 0, 6, 1, 2, 3, 40, 5, 6, t, t + 900u }; R.z_down_ms[9] = t + 5000u; bigo_run_toast(&R, t, "WHAT A THROW"); }
        if (k == 460) R.throws[2].state = 0;
        if (k >= 200) {   /* the boss (there is no city here to keep him in: put where he is by hand) */
            BigoRig *g = &R.rig;
            g->state = BIGO_RIG_FIGHT; g->act = BIGO_RIG_STOMP; g->hp = 9000 - k; g->max_hp = 14000; g->mad = k > 600; g->x = 50.0f + 0.3f * (float)k * 0.016f * 20.0f; g->z = wob(7, 0.4f, 30.0f); g->yaw = 170.0f + wob(8, 0.5f, 20.0f);
            g->foot_x[0] = g->x - 7.5f; g->foot_x[1] = g->x + 7.5f; g->foot_y[1] = 8.0f + wob(9, 1.0f, 8.0f); g->crouch = 0.25f; g->mark_ms = t + 700u; g->ring_ms = 0; g->cleared[1][0] = -2; g->clears = 2;
        }
        if (k >= 300) {   /* a robot dog, by hand as well: turning over and over, every joint going */
            BigoHound *d = &R.hounds.dog[1]; float a = (float)k * 0.05f;
            memset(d, 0, sizeof *d); d->state = BIGO_HOUND_LIVE; d->hp = 200; d->max_hp = 235; d->act = BIGO_HOUND_CIRCLE; d->at.x = 20.0f + wob(11, 0.9f, 15.0f); d->at.y = 2.4f + wob(12, 2.0f, 0.6f); d->at.z = -8.0f;
            d->at.qx = 0.3f * sinf(a * 0.5f); d->at.qy = 0; d->at.qz = 0.95394f * sinf(a * 0.5f); d->at.qw = cosf(a * 0.5f);
            for (int j = 0; j < 12; j++) d->at.q[j] = wob(j, 6.0f, 1.2f);
            d->leg_left[2] = 40; d->steps = k; d->bark_ms = t - 100u; d->look = wob(13, 1.0f, 70.0f);
        }
        if (k >= 320) {   /* a raptor, by hand: round and round, its clip going through again and again */
            BigoRaptor *d = &R.raptors.one[2]; memset(d, 0, sizeof *d); d->state = BIGO_RAPTOR_LIVE; d->hp = 150; d->max_hp = 190; d->act = RAPTOR_FLANK; d->clip = RAPTOR_CLIP_RUN; d->was_clip = RAPTOR_CLIP_HOP; d->mix = 1; d->swing = 1.4f; d->x = -30.0f + wob(14, 1.2f, 20.0f); d->y = 3.0f; d->z = wob(15, 1.4f, 22.0f); d->v = 55;
            d->phase = fmodf((float)k * 0.016f * 1500.0f, 360.0f); d->lean = wob(16, 2.0f, 15.0f); d->steps = k / 8; d->call_ms = t - 200u;
        }
        if (k >= 340) {   /* a tigershark, by hand: it swims round, its fin out, and a ring is marked */
            BigoShark *d = &R.sharks.one[1]; memset(d, 0, sizeof *d); d->state = BIGO_SHARK_LIVE; d->hp = 500; d->max_hp = 620; d->act = SHARK_CIRCLES; d->move = SHARK_SWIMS; d->sea = 1; d->mix = d->swing = d->prone = 1; d->x = 60.0f + wob(17, 1.1f, 25.0f); d->y = -5.0f + wob(18, 2.0f, 0.4f); d->z = wob(19, 1.0f, 25.0f); d->v = 40;
            d->phase = fmodf((float)k * 0.016f * 90.0f, 360.0f); d->under = 1.3f + wob(20, 1.0f, 0.5f); d->dives = k / 100; d->ring_x = 12.5f; d->ring_z = -7.25f; d->ring_ms = t - 100u; d->land_ms = t + 900u;
        }
        if (k % 90 == 0) bigo_tape_hit(1.5f, 2.25f, -3.5f, 0.6f, 0.0f, -0.8f, WPN_MAGNUM);
        if (k == 900) bigo_tape_built(20.5f, 8.0f, 1);
        if (k == 500) { bigo_tape_blast(1, 2, 3, 8, 250, WPN_MISSILE, 0); bigo_tape_boom(1, 2, 3, 4, WPN_MISSILE); C.taken[C.taken_count++] = 0xDEADBEEFu; C.pickups[0].taken = 1; }
        if (k == 520) shield_packs_drop(5, 0, 5, 0, 0);
        if (k == 700) R.xp += bigo_run_xp_needed(&R);          /* a level: a card to take */
        S0 = S; R0 = R;
        bigo_tape_world(&S, &R, &C, &H);
        g_touched += memcmp(&S, &S0, sizeof S) || memcmp(&R, &R0, sizeof R);
        H.take = 0;
        if (k % 20 == 7 && nshots < SHOTS) {
            Shot *v = &shots[nshots++]; v->at = (k + 1) * 16; memcpy(v->p, S.players, sizeof v->p); memcpy(v->b, S.buggies, sizeof v->b); memcpy(v->q, S.projectiles, sizeof v->q); v->r = R; v->h = H;
            for (int i = 0; i < MAX_CLIENTS; i++) { WitnessAiPuppet w; witness_ai_look(i, &w); v->role[i] = w.role1; v->strain[i] = w.strain; v->cls[i] = w.cls; }
        }
    }
    last->r = R;
    return bigo_tape_stop(&R, BIGO_TAPE_LEFT);
}
/* a day of STORY, by hand: ninety seconds, from ten at night until bed. cut: the power goes at the end */
#define DAY_S 90
static BigoRun day_at[DAY_S]; static int day_min[DAY_S], day_touched;
static void live_a_day(void) {
    static ServerState S0; static BigoRun R0; PlayerState *h = &S.players[0]; BigoStory *q = &R.story;
    memset(&S, 0, sizeof S); memset(&H, 0, sizeof H); witness_ai_reset(3u, t); shield_packs_reset();
    S.game_mode = MODE_ZOMBIES; h->active = 1; h->state = STATE_ALIVE; h->health = 200; h->on_ground = 1; h->current_weapon = WPN_MAGNUM;
    day_night_clock_init(&S.story_clock, 7u, 8);
    bigo_city_init_kind(&C, 0x4858u, BIGO_KIND_CLASSIC);
    bigo_run_start(&R, 0x4858u, t, 0, NULL); bigo_story_start(&R, &S, &C, NULL, t); q->day = 3; q->money = 1000; q->money_ms = 0; R.phase = BIGO_PHASE_PLAY; R.hp_men = 0;
    day_night_clock_tick(&S.story_clock, (1320 - day_night_clock_minute_of_day(&S.story_clock) + 1440) % 1440); q->min_was = 1320;      /* ten at night */
    CHECK(bigo_tape_start_day(DIR_, 0x4858u, 0, "test", 3, day_night_clock_minute_of_day(&S.story_clock), q->home_x, q->home_z, t), "a day begins"); bigo_tape_built(q->home_x, q->home_z, 0);
    for (int k = 0; k < DAY_S * 1000 / 16; k++) {
        const int ms = k * 16, was = ms - 16; t += 16u; bigo_tape_tick(t); R.now_ms = t;
        #define AT_(T) (was < (T) && ms >= (T))
        #define PAYS(N) do { q->money += (N); q->money_plus = (N); q->money_ms = t; } while (0)
        h->x = q->home_x + 2.0f * (float)ms * 0.001f; h->z = q->home_z + wob(0, 0.7f, 4.0f); h->yaw = wob(1, 0.3f, 100.0f);
        if (k % 62 == 0) day_night_clock_tick(&S.story_clock, 2);                                                                   /* 22:00 to 01:00 */
        if (AT_(4000)) { q->stars = 1; q->star_ms = t; } if (AT_(9000)) { q->stars = 3; q->star_ms = t; R.kills += 6; } if (AT_(14000)) q->blind = 1; if (AT_(18000)) { q->stars = q->blind = 0; q->star_ms = t; q->did |= BIGO_DID_LOST; }
        if (AT_(24000)) { q->fares++; PAYS(85); }
        /* half a minute of nothing at all */
        if (AT_(52000)) { R.phase = BIGO_PHASE_SHOP; q->open = 1; q->at = BIGO_AT_SHOP; q->sign = BIGO_SIGN_PARTY; q->shelf[0] = BIGO_GOOD_GUN + WPN_SHOTGUN; q->shelf[1] = BIGO_GOOD_ARMOUR; q->shelf[2] = -1; }
        if (AT_(54000)) { q->owns |= 1u << WPN_SHOTGUN; PAYS(-story_good_price(BIGO_GOOD_GUN + WPN_SHOTGUN)); } if (AT_(55000)) { R.phase = BIGO_PHASE_PLAY; q->open = 0; q->at = q->sign = 0; }
        if (AT_(63000)) { q->job.on = 1; q->job.next = 0; q->job.state = 1; q->job.say = 0; q->job.say_n = 4; q->job.say_ms = t; } if (AT_(66000)) q->job.say_n = 0;
        if (AT_(70000)) { q->job.on = 0; q->job.next = 1; q->job.end = BIGO_JOB_PAID; q->job.end_job = 0; q->job.end_pay = 600; q->job.end_ms = t; PAYS(600); }
        if (AT_(76000)) { q->counsel.open = 1; q->counsel.stage = BIGO_GUNN_RIDES; q->counsel.shown = 1; q->counsel.him.look.coat[1] = 200; q->counsel.him.look.job = 3; } if (ms >= 76000 && ms < 80000) { q->counsel.him.wx = h->x + 3.0f; q->counsel.him.yaw = h->yaw; } if (AT_(80000)) { q->counsel.shown = 0; q->counsel.open = 0; }
        if (AT_(83000)) R.isles.dug[R.isles.dug_n++] = 77u;
        { int m = day_night_clock_minute_of_day(&S.story_clock); q->day += m < q->min_was; q->min_was = m; }
        S0 = S; R0 = R; bigo_tape_world(&S, &R, &C, &H); day_touched += memcmp(&S, &S0, sizeof S) || memcmp(&R, &R0, sizeof R);
        if (ms / 1000 < DAY_S && ms % 1000 < 16) { day_at[ms / 1000] = R; day_min[ms / 1000] = day_night_clock_minute_of_day(&S.story_clock); }
    }
}
static float turn_gap(float a, float b) { float d = fmodf(fabsf(a - b), 360.0f); return d > 180.0f ? 360.0f - d : d; }
/* plays all of a file from a clock that has nothing to do with the recorder's; how many frames it lasted */
static int roll(const char *path, int step) {
    unsigned seed = 0; int n = 0;
    memset(&V, 0, sizeof V); memset(&U, 0, sizeof U); memset(&K, 0, sizeof K); memset(&heard, 0, sizeof heard); bigo_city_init(&G, 1);
    if (!bigo_tape_open(path, &seed)) return -1;
    for (int at = 0; at < 400000; at += step, n++) if (!bigo_tape_play(at, 9000000u + (unsigned)at, &V, &U, &G, &K, &STAGE)) break;
    bigo_tape_close();
    return n;
}

int main(void) {
    printf("== numbers into bytes and back ==\n");
    {
        const int v[] = { 0, 1, -1, 63, 64, -64, -65, 8191, 8192, -8193, 1048576, -1048577, 134217728, 2147483647, -2147483647 - 1 };
        for (int i = 0; i < (int)(sizeof v / sizeof *v); i++) {
            int u = tape_zig(v[i]), n = tape_byte_count(u), g = 0, more = 1;
            for (int k = 0; k < n; k++) { int b = tape_byte(u, k); CHECK(b >= 0 && b < 256 && more, "a byte (%d)", b); more = b & 128; g = tape_gather(g, b, k); }
            CHECK(!more && tape_unzig(g) == v[i], "%d came back as %d in %d bytes", v[i], tape_unzig(g), n);
        }
        CHECK(tape_turn(350 * 64, 10 * 64, 512, 64) == 360 * 64 && tape_turn(10 * 64, 350 * 64, 512, 64) == 0, "350 to 10 degrees goes through 0");
        CHECK(tape_blend(100, 200, 512) == 150 && tape_between(1025, 1000, 1050) == 512 && tape_between(1000, 1000, 1050) == 0, "half way is half way");
        CHECK(tape_between(5000, 1000, 9000) == 0 && tape_between(8950, 1000, 9000) == 512, "after a hang it moves at the end, not all along");
        CHECK(tape_jumped(30 * 256, 256) && !tape_jumped(-20 * 256, 256), "30 units in a sample is a jump, 20 is not");
        CHECK(tape_act_started() == REFLUX_ACTION_RUN_TAPE_STARTED && tape_act_saved() == REFLUX_ACTION_RUN_TAPE_SAVED && tape_act_played() == REFLUX_ACTION_RUN_TAPE_PLAYED, "REFLUX and PARENA agree on the numbers");
    }

    shots = calloc(SHOTS, sizeof *shots);
    static Shot with;
    char path[128];
    printf("== recording ==\n");
    int says = reflux_host_total_dispatched();
    const char *file = play(&with);
    CHECK(file != NULL, "it was kept"); if (!file) return 1;
    snprintf(path, sizeof path, "%s", file);
    CHECK(g_touched == 0, "it only looks: not a byte of the run is different after it (%d times)", g_touched);
    CHECK(says >= 0 && reflux_host_action_type_at(reflux_host_index_for_abs(reflux_host_total_dispatched() - 1)) == REFLUX_ACTION_RUN_TAPE_SAVED, "and says so on REFLUX");

    printf("== it comes back as it was ==\n");
    {
        unsigned seed = 0; int s = 0, bodies = 0, took = 0, packs = 0, off = 0; float worst = 0;
        CHECK(bigo_tape_open(path, &seed) && seed == 0xC17Eu && bigo_tape_kind() == 3 && bigo_tape_sea_ms(1000) > 1000u, "it opens, seed %x, kind %d", seed, bigo_tape_kind());
        for (int at = 0; at <= 20 * 62 * 16 && s < nshots; at += 8) {
            const unsigned now = 9000000u + (unsigned)at;
            int on = bigo_tape_play(at, now, &V, &U, &G, &K, &STAGE);
            CHECK(on || at > 19000, "still going at %d", at);
            took |= K.take; packs |= shield_packs_active_count();
            if (at != shots[s].at) continue;
            const Shot *w = &shots[s++]; const unsigned shift = now - (500000u + (unsigned)at);   /* its clock to mine */
            /* the hands are written every tick: exact here, whatever the world is doing */
            CHECK(fabsf(V.players[0].x - w->p[0].x) < 0.005f && turn_gap(K.cam_yaw, w->h.cam_yaw) < 0.02f && K.buttons == w->h.buttons && K.clothes == w->h.clothes && fabsf(V.players[0].in_fwd - w->p[0].in_fwd) < 0.002f, "the hands at %d ms", at);
            for (int i = 1; i < MAX_CLIENTS; i++) {
                const PlayerState *a = &w->p[i], *b = &V.players[i];
                if (!a->active || !b->active) continue;   /* one sample's difference in when they came and went */
                bodies++;
                float d = hypotf(a->x - b->x, a->z - b->z);
                if (d > (w->role[i] == WITNESS_AI_ROLE_BIRD + 1 ? 4.0f : 0.45f)) off++; else if (w->role[i] != WITNESS_AI_ROLE_BIRD + 1 && d > worst) worst = d;   /* a body thrown or put somewhere else is a sample late */
                CHECK(b->id == i && witness_ai_role_for_player(i) == w->role[i] - 1 && witness_ai_zombie_strain(i) == w->strain[i], "body %d is what it was (role %d, was %d)", i, witness_ai_role_for_player(i), w->role[i] - 1);
                ZombieProfile z; witness_ai_zombie_profile(i, &z);
                CHECK(z.cls == w->cls[i], "and of its class (%d, was %d)", z.cls, w->cls[i]);
            }
            CHECK(V.buggies[3].active && fabsf(V.buggies[3].x - w->b[3].x) < 0.05f && turn_gap(V.buggies[3].yaw, w->b[3].yaw) < 0.8f && U.cars.mine[3], "the car (%.2f, was %.2f)", V.buggies[3].x, w->b[3].x);
            CHECK(abs(U.kills - w->r.kills) <= 1 && U.phase == w->r.phase && U.ult == w->r.ult && !memcmp(U.part, w->r.part, sizeof U.part), "the run: %d kills, was %d", U.kills, w->r.kills);
            CHECK(U.start_ms - w->r.start_ms == shift, "its times are on my clock");
            {   const BigoRig *a = &w->r.rig, *b = &U.rig;
                CHECK(b->state == a->state, "BIG RIG is there when he was (%d, was %d)", b->state, a->state);
                if (a->state && b->state) CHECK(abs(a->hp - b->hp) <= 4 && b->act == a->act && fabsf(a->x - b->x) < 0.4f && fabsf(a->foot_x[1] - b->foot_x[1]) < 0.4f && fabsf(a->foot_y[1] - b->foot_y[1]) < 0.6f && turn_gap(a->yaw, b->yaw) < 1.5f && b->cleared[1][0] == -2 &&
                      abs((int)(b->mark_ms - a->mark_ms - shift)) <= 60, "and as he was: %d hp (%d), at %.1f (%.1f), a foot %.1f up (%.1f)", b->hp, a->hp, b->x, a->x, b->foot_y[1], a->foot_y[1]); }
            {   const BigoHound *a = &w->r.hounds.dog[1], *b = &U.hounds.dog[1]; float turn = fabsf(a->at.qx * b->at.qx + a->at.qy * b->at.qy + a->at.qz * b->at.qz + a->at.qw * b->at.qw), joint = 0;
                for (int j = 0; j < 12; j++) joint = fmaxf(joint, fabsf(a->at.q[j] - b->at.q[j]));
                CHECK(b->state == a->state, "the dog is there when it was (%d, was %d)", b->state, a->state);
                if (a->state && b->state) CHECK(fabsf(a->at.x - b->at.x) < 0.3f && fabsf(a->at.y - b->at.y) < 0.1f && turn > 0.9995f && joint < 0.12f && b->leg_left[2] == 40 && b->act == a->act && abs((int)(b->bark_ms - a->bark_ms - shift)) <= 60,
                      "in the pose it was in: %.2f off, turned %.5f, a joint %.3f off", fabsf(a->at.x - b->at.x), turn, joint); }
            {   const BigoRaptor *a = &w->r.raptors.one[2], *b = &U.raptors.one[2]; CHECK(b->state == a->state, "the raptor is there when it was (%d, was %d)", b->state, a->state);
                if (a->state && b->state) CHECK(hypotf(a->x - b->x, a->z - b->z) < 0.4f && b->clip == a->clip && turn_gap(a->phase, b->phase) < 14.0f && turn_gap(a->lean, b->lean) < 1.5f && b->act == a->act && abs((int)(b->call_ms - a->call_ms - shift)) <= 60, "where it was, as it was: %.2f off, %.0f of its clip (%.0f)", hypotf(a->x - b->x, a->z - b->z), b->phase, a->phase); }
            {   const BigoShark *a = &w->r.sharks.one[1], *b = &U.sharks.one[1]; CHECK(b->state == a->state, "the shark is there when it was (%d, was %d)", b->state, a->state);
                if (a->state && b->state) CHECK(hypotf(a->x - b->x, a->z - b->z) < 0.5f && b->clip == a->clip && turn_gap(a->phase, b->phase) < 4.0f && fabsf(a->under - b->under) < 0.06f && b->prone > 0.99f && b->move == a->move && b->act == a->act && b->sea == 1 && fabsf(b->ring_x - 12.5f) < 0.01f && abs((int)(b->land_ms - a->land_ms - shift)) <= 60, "where it swam: %.2f off, %.2f under (%.2f)", hypotf(a->x - b->x, a->z - b->z), b->under, a->under); }
            if (w->r.throws[2].state) CHECK(U.throws[2].state == BIGO_THROW_FLY && U.throws[2].t1 - w->r.throws[2].t1 == shift && fabsf(U.throws[2].x1 - 40.0f) < 0.01f && !strcmp(U.toast, "WHAT A THROW"), "the throw and the toast");
        }
        CHECK(s == nshots && bodies > 200, "%d looks, %d bodies", s, bodies);
        CHECK(off * 100 <= bodies, "nobody is out of place: %d of %d", off, bodies);
        printf("   %d looks at %d bodies: at most %.2f units out of place, and %d in the middle of being moved\n", s, bodies, worst, off);
        CHECK(took == 3, "the cards taken are there (%d)", took);
        CHECK(packs, "and the shield pack");
        CHECK(heard.built == 2 && fabsf(heard.last[0] - 1.5f) < 0.01f && heard.hit == 14 && heard.blast == 1 && heard.boom == 1, "each thing happens once (%d built, %d hits, %d blasts, %d booms)", heard.built, heard.hit, heard.blast, heard.boom);
        CHECK(G.taken_count == 1 && G.taken[0] == 0xDEADBEEFu, "the crate that was taken");
        bigo_tape_close();
        CHECK(witness_ai_role_for_player(1) != WITNESS_AI_ROLE_NONE || !S.players[1].active, "the living have their own names again");
    }

    printf("== going anywhere ==\n");
    {
        enum { STOPS = 24 }; typedef struct { ServerState v; BigoRun u; BigoTapeHands k; } World;
        World *w = calloc(STOPS, sizeof *w), *g = calloc(1, sizeof *g); unsigned seed; int at[STOPS], wrong = 0, steps = 0, len = 20 * 62 * 16; float x, z; const unsigned now = 9000000u;
        for (int i = 0; i < STOPS; i++) at[i] = 40 + i * (len - 200) / STOPS + i % 7;
        #define FROM_NOTHING() do { memset(&V, 0, sizeof V); memset(&U, 0, sizeof U); memset(&K, 0, sizeof K); bigo_city_init(&G, 1); G.pickup_count = 1; G.pickups[0].id = 0xDEADBEEFu; } while (0)
        CHECK(bigo_tape_open(path, &seed), "it opens"); FROM_NOTHING();
        for (int i = 0; i < STOPS; i++) { for (int m = i ? at[i - 1] + 16 : 0; m < at[i]; m += 16) bigo_tape_play(m, now, &V, &U, &G, &K, &STAGE); bigo_tape_play(at[i], now, &V, &U, &G, &K, &STAGE); w[i].v = V; w[i].u = U; w[i].k = K; }
        bigo_tape_close();
        CHECK(bigo_tape_open(path, &seed) && bigo_reel_open(path, len), "and the reader that runs ahead");
        FROM_NOTHING(); memset(&heard, 0, sizeof heard);
        for (int i = 0; i < STOPS * 6; i++) {                /* there and back, before it has read ahead and after */
            int k = (i * 11 + i / STOPS * 5) % STOPS; V = w[(k + 9) % STOPS].v;
            CHECK(bigo_reel_goto(at[k], &G, &x, &z), "to %d ms", at[k]); bigo_tape_play(at[k], now, &V, &U, &G, &K, &STAGE);
            wrong += memcmp(&V.players, &w[k].v.players, sizeof V.players) || memcmp(&V.buggies, &w[k].v.buggies, sizeof V.buggies) || memcmp(&V.projectiles, &w[k].v.projectiles, sizeof V.projectiles) || U.kills != w[k].u.kills || U.phase != w[k].u.phase ||
                     memcmp(&U.fx, &w[k].u.fx, sizeof U.fx) || memcmp(&U.rig, &w[k].u.rig, sizeof U.rig) || memcmp(&U.hounds, &w[k].u.hounds, sizeof U.hounds) || memcmp(&U.raptors, &w[k].u.raptors, sizeof U.raptors) || memcmp(&U.sharks, &w[k].u.sharks, sizeof U.sharks) || memcmp(&U.throws, &w[k].u.throws, sizeof U.throws) || strcmp(U.toast, w[k].u.toast) || memcmp(&K, &w[k].k, sizeof K);
        }
        CHECK(wrong == 0, "the same world, whichever way it came there (%d of %d were not)", wrong, STOPS * 6);
        CHECK(heard.hit == 0 && heard.blast == 0 && heard.built == 0 && heard.boom == 0, "and nothing on the way is told as news (%d %d %d %d)", heard.hit, heard.blast, heard.built, heard.boom);
        while (bigo_reel_step()) steps++;
        const BigoReel *r = bigo_reel(); int kills = 0; for (int i = 0; i < r->secs; i++) kills += r->kills[i];
        CHECK(r->done && abs(r->len - len) < 600 && abs(kills - (with.r.kills - w[0].u.kills)) <= 1, "all of it is read: %d ms, %d deaths (%d)", r->len, kills, with.r.kills);
        CHECK(bigo_reel_goto(len - 300, &G, &x, &z) && fabsf(x - 20.5f) < 0.01f && fabsf(z - 8.0f) < 0.01f && G.taken_count == 1 && G.pickups[0].taken, "at the end the city stands where it was last built (%.1f) and the crate is gone", x);
        CHECK(bigo_reel_harm(len - 300, x, z, &STAGE) == 15 && heard.hit == 14 && heard.blast == 1, "with every hole in its walls (%d hits, %d blasts)", heard.hit, heard.blast);
        CHECK(bigo_reel_goto(10, &G, &x, &z) && fabsf(x - 12.5f) < 0.01f && G.taken_count == 0 && !G.pickups[0].taken && bigo_reel_harm(10, x, z, &STAGE) == 0, "and at the beginning it is whole, and round %.1f", x);
        bigo_tape_play(10, now, &V, &U, &G, &K, &STAGE); heard.hit = 0;
        for (int m = 26; m < len; m += 16) bigo_tape_play(m, now, &V, &U, &G, &K, &STAGE);
        CHECK(heard.hit == 14, "played on from there it happens again (%d)", heard.hit);
        bigo_tape_close(); bigo_reel_close(); free(w); free(g);
    }

    printf("== a click, a tap, the list ==\n");
    {
        CHECK(rp_speed(rp_speed_normal()) == 1000 && rp_speed_step(0, -1) == 0 && rp_speed_step(rp_speeds() - 1, 1) == rp_speeds() - 1, "the speeds");
        CHECK(rp_bar_ms(-5, 1216, 900000) == 0 && rp_bar_ms(9999, 1216, 900000) == 900000 && rp_bar_px(0, 1216, 0) == 0, "the bar has two ends");
        for (int len = 3000; len < 8000000; len = len * 3 / 2) for (int px = 0; px <= 1216; px += 152) CHECK(abs(rp_bar_px(rp_bar_ms(px, 1216, len), 1216, len) - px) <= 6, "%d of a run of %d ms is %d", px, len, rp_bar_px(rp_bar_ms(px, 1216, len), 1216, len));
        CHECK(rp_tap(0, 0, 0, 0) == 1 && rp_tap(0, 0, 1, 0) == 2 && rp_tap(-1, 1, 1, 0) == 4 && rp_tap(1, 1, 0, 0) == 5 && rp_tap(0, 1, 1, 0) == 2 && rp_tap(1, 1, 1, 1) == 3, "a finger shows and hides them, two on a side skip; a mouse plays and holds");
        CHECK(rp_tap_side(100, 1280) == -1 && rp_tap_side(640, 1280) == 0 && rp_tap_side(1200, 1280) == 1, "the sides");
        CHECK(rp_resume(3000, 60000) == 0 && rp_resume(30000, 60000) == 29000 && rp_resume(59000, 60000) == 0, "it goes on where you left it, unless that was the beginning or the end");
        CHECK(rp_watched_pm(0, 60000) == 0 && abs(rp_watched_pm(30000, 60000) - 500) < 80 && rp_watched_pm(60000, 60000) == 1000, "half seen is half red (%d)", rp_watched_pm(30000, 60000));
        CHECK(rl_before(0, 0, -1, 5, 9, 1, 2) && !rl_before(1, 0, -1, 5, 9, 1, 2) && !rl_before(2, 0, -1, 5, 9, 1, 2) && rl_before(1, 0, -1, 7, 7, 1, 2), "newest, best, longest, and the newer of two alike");
        CHECK(rl_scroll_max(3, 116, 600) == 0 && rl_scroll_max(10, 116, 600) == 560, "it scrolls as far as there is something");
        int v = 3000, ms = 0; while (v && ms < 20000) { v = rl_fling(v, 16); ms += 16; } CHECK(!v && ms > 300 && ms < 3000, "let go of, it stops after %d ms", ms);
        CHECK(rp_picture_worth(9, 3, 0, 0) > rp_picture_worth(2, 0, 0, 0) && rp_picture_worth(2, 0, 1, 0) > rp_picture_worth(9, 3, 0, 0), "a crowd is a better picture than a street, a boss than a crowd");
    }

    printf("== cut off, spoiled, from another build ==\n");
    {
        FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
        unsigned char *all = malloc((size_t)n), *bad = malloc((size_t)n + 4096); size_t got = fread(all, 1, (size_t)n, f); fclose(f);
        const char *p2 = DIR_ "/20000101_000000_00000001.tape"; int full = roll(path, 16), half; long go = 0;
        for (long i = 0; i + 3 < n; i++) if (!memcmp(all + i, "\ngo\n", 4)) { go = i + 4; break; }
        printf("   %ld bytes for 20 s, %ld of them say what is in it\n", n, go);
        CHECK((long)got == n && full > 1200 && n < 400000, "%d frames", full);
#define FILE_(data, len) do { FILE *o_ = fopen(p2, "wb"); fwrite(data, 1, (size_t)(len), o_); fclose(o_); } while (0)
        FILE_(all, go + (n - go) / 2); half = roll(p2, 16);
        CHECK(half > full / 4 && half < full, "half a tape plays half a run (%d of %d frames)", half, full);
        FILE_(all, go / 2); CHECK(roll(p2, 16) == -1, "half a top is no tape");
        FILE_("hello", 5); CHECK(roll(p2, 16) == -1, "nor is this");
        unsigned rng = 12345u;
        for (int k = 0; k < 60; k++) {                       /* anything at all, under ASan and UBSan */
            memcpy(bad, all, (size_t)n);
            for (int j = 0; j < 1 + k; j++) { rng = rng * 1664525u + 1013904223u; bad[(k & 3) ? go + (long)(rng % (unsigned)(n - go)) : (long)(rng % (unsigned)go)] = (unsigned char)(rng >> 24); }
            FILE_(bad, n); roll(p2, 48);
            unsigned sd; float bx, bz; if (bigo_tape_open(p2, &sd) && bigo_reel_open(p2, -1)) { for (int j = 0; j < 6; j++) if (bigo_reel_goto((int)(rng >> 8 & 0x7FFFu) * (j & 1) + j * 700, &G, &bx, &bz)) bigo_tape_play(j * 700, 9000000u, &V, &U, &G, &K, &STAGE); for (int j = 0; j < rp_heat_bars(); j++) CHECK(bigo_reel_heat(j) >= 0 && bigo_reel_heat(j) <= 1000, "a height"); } bigo_tape_close(); bigo_reel_close();
        }
        /* another build: it calls one field by another name and has a table of its own */
        memcpy(bad, all, (size_t)n);
        for (long i = 0; i + 8 < go; i++) if (!memcmp(bad + i, "\nf health ", 10)) memcpy(bad + i, "\nf wealth ", 10);
        FILE_(bad, n); unsigned seed; CHECK(bigo_tape_open(p2, &seed), "it opens all the same");
        memset(&V, 0, sizeof V); V.players[0].health = 5; bigo_tape_play(5000, 9000000u, &V, &U, &G, &K, &STAGE);
        CHECK(V.players[0].health == 0 && V.players[0].x > 10.0f, "what it does not have is 0 and the rest is there (x %.1f)", V.players[0].x);
        bigo_tape_close();
        FILE_(all, go + (n - go) / 2);                       /* leave the short one on the shelf */
        free(all); free(bad);
    }

    printf("== the shelf ==\n");
    {
        BigoTapeInfo l[64]; int n = bigo_tape_list(DIR_, l, 64), short_ = -1;
        CHECK(n >= 2, "%d on it", n);
        CHECK(n > 0 && l[0].ms > 19000 && l[0].ms < 21000 && l[0].kills == with.r.kills && l[0].score == with.r.score && l[0].why == BIGO_TAPE_LEFT && l[0].seed == 0xC17Eu && l[0].began > 1700000000LL, "the newest first: %d ms, %d kills", l[0].ms, l[0].kills);
        for (int i = 0; i < n; i++) if (!strncmp(l[i].file, "20000101", 8)) short_ = i;
        CHECK(short_ == n - 1 && l[short_].ms == -1, "the cut one says so, and is the oldest");
        unsigned sd; char p3[160], pic[160]; snprintf(p3, sizeof p3, "%s/%s", DIR_, l[short_].file); bigo_tape_beside(p3, BIGO_TAPE_PICTURE, pic, (int)sizeof pic);
        CHECK(!strcmp(pic, DIR_ "/20000101_000000_00000001.ppm"), "its picture is beside it: %s", pic); { FILE *f = fopen(pic, "wb"); if (f) fclose(f); }
        CHECK(bigo_tape_open(p3, &sd) && bigo_reel_open(p3, -1), "it can be looked through"); while (bigo_reel_step()) { } CHECK(bigo_reel()->len > 5000 && bigo_reel()->len < 15000, "and says how long it is when it has been (%d)", bigo_reel()->len); bigo_tape_close(); bigo_reel_close();
        CHECK(!bigo_tape_remove(DIR_, "../bigo_tape_test") && !bigo_tape_remove(DIR_, "x.ppm") && !bigo_tape_remove(DIR_, "/etc/x.tape"), "only a tape can be thrown away");
        CHECK(bigo_tape_remove(DIR_, l[short_].file) && bigo_tape_list(DIR_, l, 64) == n - 1 && fopen(pic, "rb") == NULL, "thrown away, and its picture with it");
        CHECK(bigo_tape_list(DIR_, l, 1) == 1 && strncmp(l[0].file, "20000101", 8), "with room for one it is the newest");
        remove(DIR_ "/20000101_000000_00000001.tape"); remove(path);
        /* somebody who changed their mind */
        t += 100000u; bigo_run_start(&R, 5u, t, 0, NULL);
        CHECK(bigo_tape_start(DIR_, 5u, 0, "test", t), "another");
        for (int k = 0; k < 100; k++) { t += 16; bigo_tape_tick(t); bigo_tape_world(&S, &R, &C, &H); }
        CHECK(bigo_tape_stop(&R, BIGO_TAPE_LEFT) == NULL && bigo_tape_list(DIR_, l, 64) == n - 2, "a run nobody played is not kept");
    }

    printf("== a day of STORY ==\n");
    {
        BigoTapeInfo l[64]; char p[200], note[200], keep[200]; unsigned seed; const char *f; t = 700000u; int before = bigo_tape_list(DIR_, l, 64); float x, z;
        live_a_day(); CHECK(day_touched == 0, "looking changes nothing (%d)", day_touched);
        snprintf(p, sizeof p, "%s", bigo_tape_path()); bigo_tape_beside(p, BIGO_TAPE_NOTE, note, (int)sizeof note); bigo_tape_beside(p, BIGO_TAPE_KEEP, keep, (int)sizeof keep);
        CHECK(strstr(p, "_day3.tape") != NULL, "its name says so: %s", p);
        { FILE *q = fopen(note, "rb"); CHECK(q != NULL, "while it rolls there is a note of how it goes"); if (q) fclose(q); }
        f = bigo_tape_stop(&R, BIGO_TAPE_SLEPT); CHECK(f && !strcmp(f, p), "it is kept"); { FILE *q = fopen(note, "rb"); CHECK(q == NULL, "and the note is gone with the last line written"); if (q) fclose(q); }
        CHECK(bigo_tape_list(DIR_, l, 64) == before + 1 && l[0].day == 3 && l[0].minute == 1320 && l[0].to_day == 4 && abs(l[0].to_minute - 60) <= 3, "day 3, 22:00, to day 4, 01:00 (%d %d, %d %d)", l[0].day, l[0].minute, l[0].to_day, l[0].to_minute);
        CHECK(l[0].earned == 685 && l[0].stars == 3 && l[0].fares == 1 && l[0].job == 1 && l[0].dug == 1 && l[0].bought == 1 + BIGO_GOOD_GUN + WPN_SHOTGUN && l[0].kills == 6 && l[0].why == BIGO_TAPE_SLEPT && !l[0].kept, "what became of it ($%d, %d wrenches, %d fares, job %d, dug %d, bought %d)", l[0].earned, l[0].stars, l[0].fares, l[0].job, l[0].dug, l[0].bought);
        /* it comes back */
        memset(&V, 0, sizeof V); memset(&U, 0, sizeof U); memset(&K, 0, sizeof K); bigo_city_init_kind(&G, 0x4858u, BIGO_KIND_CLASSIC);
        CHECK(bigo_tape_open(p, &seed) && seed == 0x4858u && (bigo_tape_kind() & 255) == BIGO_KIND_CLASSIC && bigo_tape_day(&x, &z) == 3 && fabsf(x - R.story.home_x) < 0.06f && fabsf(z - R.story.home_z) < 0.06f, "it opens: day %d, at home %.1f %.1f", bigo_tape_day(&x, &z), x, z);
        bigo_story_stage(&U, &G); CHECK(U.story.home_x == R.story.home_x && U.story.job.placed && U.story.counsel.placed == 1 && !U.story.on, "the city says where everything is");
        const unsigned now = 9000000u; int wrong = 0;
        for (int i = 1; i < DAY_S; i++) {
            const BigoStory *a = &day_at[i].story, *b = &U.story; int at = i * 1000 + 80; for (int m = at - 984; m <= at; m += 16) bigo_tape_play(m, now + (unsigned)m, &V, &U, &G, &K, &STAGE);
            const int same = b->on == 1 && b->day == a->day && b->money == a->money && b->money_plus == a->money_plus && b->owns == a->owns && b->stars == a->stars && b->blind == a->blind && b->at == a->at && b->sign == a->sign && b->open == a->open && b->shelf[0] == a->shelf[0]
                && b->did == a->did && b->fares == a->fares && b->job.on == a->job.on && b->job.next == a->job.next && b->job.state == a->job.state && b->job.say_n == a->job.say_n && b->job.end == a->job.end && b->job.end_pay == a->job.end_pay && U.phase == day_at[i].phase
                && b->counsel.stage == a->counsel.stage && b->counsel.shown == a->counsel.shown && b->counsel.him.look.coat[1] == a->counsel.him.look.coat[1] && b->counsel.him.look.job == a->counsel.him.look.job && fabsf(b->counsel.him.wx - a->counsel.him.wx) < 0.4f
                && b->home_x == a->home_x && U.hx == V.players[0].x && U.hz == V.players[0].z && abs(day_night_clock_minute_of_day(&V.story_clock) - day_min[i]) <= 2;
            if (!same && !wrong++) printf("   on %d phase %d %d at %d %d sign %d %d open %d %d shelf %d %d next %d %d say %d %d end %d %d min_was\n", b->on, U.phase, day_at[i].phase, b->at, a->at, b->sign, a->sign, b->open, a->open, b->shelf[0], a->shelf[0], b->job.next, a->job.next, b->job.say_n, a->job.say_n, b->job.end, a->job.end), printf("   at %d s: day %d %d, $%d %d, stars %d %d, stage %d %d, him %.2f %.2f, minute %d %d\n", i, b->day, a->day, b->money, a->money, b->stars, a->stars, b->counsel.stage, a->counsel.stage, b->counsel.him.wx, a->counsel.him.wx, day_night_clock_minute_of_day(&V.story_clock), day_min[i]);
            if (a->job.end_ms) CHECK(abs((int)(b->job.end_ms - now) - 70000) < 60, "its times are on my clock (%d)", (int)(b->job.end_ms - now));
        }
        CHECK(wrong == 0, "what the screen shows of it is what it was, all day (%d of %d seconds were not)", wrong, DAY_S);
        bigo_tape_close();
        /* what its bar says */
        CHECK(bigo_reel_open(p, l[0].ms), "the reader that runs ahead"); CHECK(bigo_reel_quiet(30000, NULL) == 0, "does not say what it has not read"); while (bigo_reel_step()) { }
        const BigoReel *r = bigo_reel(); static const int want[] = { BIGO_MARK_STARS, 1, BIGO_MARK_STARS, 3, BIGO_MARK_LOST, 0, BIGO_MARK_FARE, 85, BIGO_MARK_BOUGHT, BIGO_GOOD_GUN + WPN_SHOTGUN, BIGO_MARK_MIDNIGHT, 4, BIGO_MARK_JOB, 0, BIGO_MARK_JOB_END, BIGO_JOB_PAID, BIGO_MARK_GUNN, BIGO_GUNN_RIDES, BIGO_MARK_DUG, 0, BIGO_MARK_BED, 0 };
        CHECK(r->story && r->marks == (int)(sizeof want / sizeof *want) / 2, "eleven things happened (%d)", r->marks);
        for (int i = 0; i < r->marks && i < (int)(sizeof want / sizeof *want) / 2; i++) CHECK(r->mark[i].kind == want[i * 2] && r->mark[i].arg == want[i * 2 + 1] && (!i || r->mark[i].ms > r->mark[i - 1].ms), "mark %d is %d, %d (%d, %d at %d)", i, want[i * 2], want[i * 2 + 1], r->mark[i].kind, r->mark[i].arg, r->mark[i].ms);
        CHECK(bigo_reel_hour(0) == 1322 && abs(bigo_reel_hour(45000) - (1322 + 90)) <= 4 && bigo_reel_hour(80000) < 60, "and what time it was (%d, %d, %d)", bigo_reel_hour(0), bigo_reel_hour(45000), bigo_reel_hour(80000));
        int since = 0, to = bigo_reel_quiet(30000, &since); CHECK(to >= 51000 && to <= 52300 && since >= 4000 && since <= 6300, "half a minute of nothing: since %d, until %d", since, to);
        CHECK(bigo_reel_quiet(10000, NULL) == 0 && bigo_reel_quiet(53000, NULL) == 0, "but not with Them after you, nor at a counter");
        CHECK(bigo_reel_heat((int)(9.4f / (float)DAY_S * (float)rp_heat_bars())) > 500 && bigo_reel_heat((int)(15.0f / (float)DAY_S * (float)rp_heat_bars())) > 100 && bigo_reel_heat((int)(40.0f / (float)DAY_S * (float)rp_heat_bars())) == 0, "the curve stands where They were and lies where nothing was");
        bigo_reel_close();
        /* to keep one */
        CHECK(bigo_tape_keep(DIR_, l[0].file, 1) && bigo_tape_list(DIR_, l, 64) == before + 1 && l[0].kept && !bigo_tape_keep(DIR_, "nothing.tape", 1) && !bigo_tape_keep(DIR_, "../x.tape", 1), "it can be marked to stay");
        CHECK(bigo_tape_keep(DIR_, l[0].file, 0) && bigo_tape_list(DIR_, l, 64) == before + 1 && !l[0].kept, "and not to"); bigo_tape_keep(DIR_, l[0].file, 1);
        CHECK(bigo_tape_remove(DIR_, l[0].file) && fopen(keep, "rb") == NULL && bigo_tape_list(DIR_, l, 64) == before, "thrown away, and all that was beside it");
        /* the app is closed in the middle of a day: no last line, but the note */
        t += 100000u; live_a_day(); snprintf(p, sizeof p, "%s", bigo_tape_path()); bigo_tape_beside(p, BIGO_TAPE_NOTE, note, (int)sizeof note);
        { static char all[1 << 20]; char q[200]; FILE *a = fopen(p, "rb"), *b; size_t n = a ? fread(all, 1, sizeof all, a) : 0; if (a) fclose(a); snprintf(q, sizeof q, "%s/21000101_000000_00004858_day3.tape", DIR_); b = fopen(q, "wb"); if (b) { fwrite(all, 1, n, b); fclose(b); }
          a = fopen(note, "rb"); n = a ? fread(all, 1, sizeof all, a) : 0; if (a) fclose(a); bigo_tape_beside(q, BIGO_TAPE_NOTE, note, (int)sizeof note); b = fopen(note, "wb"); if (b) { fwrite(all, 1, n, b); fclose(b); } }
        bigo_tape_stop(&R, BIGO_TAPE_LEFT); bigo_tape_list(DIR_, l, 64);
        CHECK(!strncmp(l[0].file, "2100", 4) && l[0].why == 0 && l[0].ms >= DAY_S * 1000 - tape_note_ms() - 100 && l[0].ms <= DAY_S * 1000 && l[0].stars == 3 && l[0].earned == 685 && l[0].to_day == 4, "cut off, and still it says how it was (%d ms, why %d, $%d)", l[0].ms, l[0].why, l[0].earned);
        snprintf(p, sizeof p, "%s/%s", DIR_, l[0].file); CHECK(bigo_reel_open(p, -1), "and it can be looked through"); while (bigo_reel_step()) { } CHECK(bigo_reel()->marks >= 9 && bigo_reel()->len >= l[0].ms - 100, "to where it ends (%d marks, %d ms)", bigo_reel()->marks, bigo_reel()->len); bigo_reel_close();
        bigo_tape_remove(DIR_, l[0].file); bigo_tape_remove(DIR_, l[1].file);
        t += 100000u; memset(&R, 0, sizeof R); bigo_run_start(&R, 5u, t, 0, NULL); R.story.on = 1; R.phase = BIGO_PHASE_PLAY; bigo_tape_start_day(DIR_, 5u, 0, "test", 1, 480, 0, 0, t);
        for (int k = 0; k < 600; k++) { t += 16; bigo_tape_tick(t); bigo_tape_world(&S, &R, &C, &H); }
        CHECK(tape_worth_ms(1) > tape_worth_ms(0) && bigo_tape_stop(&R, BIGO_TAPE_LEFT) == NULL && bigo_tape_list(DIR_, l, 64) == before, "ten seconds out of the door are no day");
        /* PARENA */
        CHECK(rp_mark_rank(BIGO_MARK_STARS, 5) > rp_mark_rank(BIGO_MARK_STARS, 2) && rp_mark_rank(BIGO_MARK_END, 0) > rp_mark_rank(BIGO_MARK_JOB_END, 0) && rp_mark_rank(BIGO_MARK_JOB_END, 0) > rp_mark_rank(BIGO_MARK_FARE, 0), "the better mark");
        CHECK(rp_busy(0, 0, 0, 0, 0, 0) == 0 && rp_busy(0, 5, 0, 0, 0, 0) > rp_busy(0, 5, 1, 0, 0, 0) && rp_busy(9, 5, 0, 1, 1, 1) == 1000, "how much there is to see");
        CHECK(rp_quiet_to(10000, 60000) == 57500 && rp_quiet_to(10000, 20000) == -1, "a way over the quiet, to a moment before");
        CHECK(rp_picture_day(6, 2) < 0 && rp_picture_day(6, 5) > rp_picture_day(4, 0) && rp_picture_day(5, 0) > rp_picture_day(0, 0), "its picture");
        CHECK(rl_night(22) && rl_night(2) && !rl_night(8) && rl_wild(5, 0, 0) > rl_wild(4, 900, 90000) && rl_wild(2, 10, 0) > rl_wild(2, 9, 90000), "a night; the wildest");
        for (int j = 0; j < 2; j++) for (int d = 0; d < 3; d++) for (int g = 0; g < 2; g++) for (int st = 0; st < 6; st++) for (int fa = 0; fa < 5; fa++) { int w = rl_title(j, d, g, st, g, st * 12, fa, d == 1); CHECK(w == 1 ? j == 1 : rl_title_name(w)[0] != 0, "a day has a name (%d)", w); }
        CHECK(rl_title(0, 0, 0, 0, 0, 0, 0, 0) == 0 && !strcmp(rl_title_name(0), "A QUIET DAY"), "a quiet one too");
        for (int m = 0; m < 1440; m++) for (int c = 0; c < 3; c++) CHECK(rl_sky(m, c) >= 0 && rl_sky(m, c) <= 255 && abs(rl_sky(m, c) - rl_sky((m + 1) % 1440, c)) <= 4, "the light goes over into the next minute's (%d)", m);
    }
    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
