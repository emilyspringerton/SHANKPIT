/* bigo_run_test.c -- `make test-bigo-run`: BIG_O's run, headless, against real witness_ai zombies.
 *
 *   - a run opens on the Ultimate draft, paused; a choice starts the city;
 *   - the starting pack (D2's Generator -> Pulse Laser) fires on D2's own one-second clock at the nearest zombie;
 *   - D2's circuit decides: an unfed laser never fires; the auto-packer puts a laser where a generator feeds it and its
 *     lane is clear, a Mender where it is fed, armour on the back row;
 *   - kills give XP and Flow; a level pauses the world on an offer of three parts, and the part taken is packed;
 *   - a Mender heals you; a hit lands on the pack's back row and armour there soaks part of it;
 *   - each Ultimate does what it says at its tier; Flow is spent;
 *   - with only the starting pack and a hero standing in the sandbox, the director's zombies come and the pack kills them;
 *   - death ends the run with a score. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "day_night_clock.h"
#include "shared_movement.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static ServerState S;
static BigoRun R;
static int g_fail = 0, g_checks = 0;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } else if (0) {} } while (0)

typedef struct { float x, y, z, w, h, d; } TBox;
static TBox boxes[1];
static int map_cb(const void **b) { *b = boxes; return 1; }

static void walk(float dt) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &S.players[i];
        if (!p->active || p->state == STATE_DEAD) continue;
        float r = p->yaw * 0.0174533f;
        p->x += sinf(r) * p->in_fwd * 9.0f * dt;
        p->z += cosf(r) * p->in_fwd * 9.0f * dt;
    }
}

/* the engine's own move: shared_movement.h's basis, the yaw handed through witness_ai_move_yaw as local_game.h /
   the server do -- the path that, without the conversion, walked a chasing zombie straight away from the player */
static void walk_engine(float dt) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &S.players[i];
        if (!p->active || p->state == STATE_DEAD) continue;
        MoveIntent in = { .forward = p->in_fwd, .strafe = p->in_strafe, .control_yaw_deg = witness_ai_move_yaw(i, p->yaw) };
        MoveWish w = shankpit_move_wish_from_intent(in);
        p->x += w.dir_x * w.magnitude * 9.0f * dt;
        p->z += w.dir_z * w.magnitude * 9.0f * dt;
    }
}

static void fresh_world(int hour) {
    memset(&S, 0, sizeof S);
    S.game_mode = MODE_ZOMBIES;
    S.players[0].active = 1; S.players[0].state = STATE_ALIVE; S.players[0].health = 100;
    day_night_clock_init(&S.story_clock, 7u, hour);
    witness_ai_reset(3u, 0);
}

static int zombie_at(float x, float z, unsigned now) {
    int slot = witness_ai_spawn_zombie(&S, x, 0.0f, z, now);
    if (slot > 0) S.players[slot].health = 100;
    return slot;
}

static int count_zombies(void) {
    int n = 0;
    for (int i = 1; i < MAX_CLIENTS; i++)
        if (S.players[i].active && S.players[i].state != STATE_DEAD && witness_ai_role_for_player(i) == WITNESS_AI_ROLE_ZOMBIE) n++;
    return n;
}

static int placed(const Dw2Ship *p, int item) {
    int n = 0;
    for (int q = 0; q < p->placement_n; q++) n += p->placements[q].item_id == item;
    return n;
}

int main(void) {
    witness_ai_set_map_hook(map_cb);
    unsigned t = 1000;

    printf("== a run opens on the draft ==\n");
    fresh_world(10);
    bigo_run_start(&R, 42u, t, 0, NULL);
    CHECK(R.phase == BIGO_PHASE_DRAFT && bigo_run_paused(&R) && R.choice_count == 3, "draft phase with three ultimates");
    CHECK(R.choices[0] != R.choices[1] && R.choices[1] != R.choices[2] && R.choices[0] != R.choices[2], "three distinct ultimates");
    CHECK(placed(&R.pack, DW2_ITEM_GENERATOR) == 1 && placed(&R.pack, DW2_ITEM_PULSE_LASER) == 1, "starting pack: generator + laser");
    CHECK(bigo_run_choose(&R, 1, t) && R.phase == BIGO_PHASE_PLAY && R.ult == R.choices[1], "drafting starts the run");

    printf("== the pack fires on D2's clock at the nearest zombie ==\n");
    {
        int near = zombie_at(30.0f, 0.0f, t), far = zombie_at(80.0f, 0.0f, t);
        int hn = S.players[near].health, hf = S.players[far].health;
        bigo_run_tick(&R, &S, NULL, t + 500);
        CHECK(S.players[near].health == hn, "nothing before the first second");
        bigo_run_tick(&R, &S, NULL, t + 1000);
        CHECK(R.shots[DW2_SHOT_LASER] == 1, "one laser shot after one second (%d)", R.shots[DW2_SHOT_LASER]);
        CHECK(S.players[near].health < hn && S.players[far].health == hf, "the nearest took it (near %d->%d, far %d)", hn,
              S.players[near].health, S.players[far].health);
        int before = R.kills;
        for (int k = 2; k < 12 && S.players[near].state != STATE_DEAD; k++) bigo_run_tick(&R, &S, NULL, t + 1000u * (unsigned)k);
        CHECK(S.players[near].state == STATE_DEAD, "the laser kills the near zombie");
        bigo_run_tick(&R, &S, NULL, t + 12000);
        CHECK(R.kills > before && R.flow > 0 && (R.xp > 0 || R.level > 0), "a kill gives XP and flow (kills %d xp %d flow %d)", R.kills, R.xp, R.flow);
        t += 13000;
    }

    printf("== D2's circuit decides ==\n");
    {
        Dw2Ship p;
        int row, col, rot;
        dw2_ship_init(&p);
        dw2_ship_place(&p, DW2_ITEM_GENERATOR, 2, 2, 0);
        dw2_ship_start_combat(&p);
        CHECK(bigo_run_best_spot(&p, DW2_ITEM_PULSE_LASER, &row, &col, &rot), "a laser fits");
        dw2_ship_place(&p, DW2_ITEM_PULSE_LASER, row, col, rot);
        dw2_ship_start_combat(&p);
        Dw2Ship d; Dw2EventLog log; int fired = 0;
        for (int k = 0; k < 3; k++) {
            dw2_ship_init(&d); dw2_ship_start_combat(&d); log.n = 0;
            dw2_ship_tick(&p, &d, &log);
            for (int e = 0; e < log.n; e++) fired += log.ev[e].type == DW2_EV_FIRE;
        }
        CHECK(fired >= 2, "the auto-packed laser is fed and fires (%d shots in 3 s, at row %d col %d rot %d)", fired, row, col, rot);
        printf("   laser packed at row %d col %d turn %d: %d shots in 3 s\n", row, col, rot, fired);

        Dw2Ship u;   /* a laser with no generator never fires */
        dw2_ship_init(&u); dw2_ship_place(&u, DW2_ITEM_PULSE_LASER, 0, 0, 0); dw2_ship_start_combat(&u);
        fired = 0;
        for (int k = 0; k < 3; k++) {
            dw2_ship_init(&d); dw2_ship_start_combat(&d); log.n = 0;
            dw2_ship_tick(&u, &d, &log);
            for (int e = 0; e < log.n; e++) fired += log.ev[e].type == DW2_EV_FIRE;
        }
        CHECK(fired == 0, "an unfed laser fired %d times", fired);

        bigo_run_starting_pack(&p);
        CHECK(bigo_run_best_spot(&p, DW2_ITEM_BULWARK, &row, &col, &rot) && row == DW2_GRID_H - 1, "armour goes on the back row (row %d)", row);
    }

    printf("== a level pauses on an offer; the part taken is packed ==\n");
    {
        int before = R.pack.placement_n;
        R.xp += bigo_run_xp_needed(&R);
        bigo_run_tick(&R, &S, NULL, t);
        CHECK(R.phase == BIGO_PHASE_OFFER && bigo_run_paused(&R) && R.choice_count == 3, "an offer of three (phase %d, %d)", R.phase, R.choice_count);
        int item = R.choices[0];
        printf("   offered: %s / %s / %s\n", bigo_run_item_name(R.choices[0]), bigo_run_item_name(R.choices[1]), bigo_run_item_name(R.choices[2]));
        CHECK(bigo_run_choose(&R, 0, t) && R.phase == BIGO_PHASE_PLAY, "taking it resumes");
        CHECK(R.pack.placement_n == before + 1 && R.pack.placements[R.last_placed].item_id == item, "the part is in the pack");
    }

    printf("== a Mender heals you; armour on the back row soaks a hit ==\n");
    {
        BigoRun M;
        fresh_world(10);
        bigo_run_start(&M, 9u, t, 0, NULL);
        bigo_run_choose(&M, 0, t);
        dw2_ship_init(&M.pack);
        dw2_ship_place(&M.pack, DW2_ITEM_GENERATOR, 3, 1, 0);
        dw2_ship_place(&M.pack, DW2_ITEM_MENDER, 3, 2, 0);
        for (int c = 0; c < DW2_GRID_W; c++) dw2_ship_place(&M.pack, DW2_ITEM_BULWARK, 5, c, 0);
        dw2_ship_start_combat(&M.pack);
        S.players[0].health = 50;
        M.hero_hp_last = 50;
        bigo_run_tick(&M, &S, NULL, t + 1000);
        CHECK(S.players[0].health > 50, "the Mender healed (%d)", S.players[0].health);
        int hp = S.players[0].health;
        S.players[0].health -= 20;
        bigo_run_tick(&M, &S, NULL, t + 1100);
        CHECK(S.players[0].health > hp - 20 && M.pack_hits_soaked == 1, "armour soaked part of the hit (%d -> %d)", hp, S.players[0].health);
        float hull = 0.0f;
        for (int c = 0; c < DW2_GRID_W; c++) hull += M.pack.cell_hp[dw2_cell(5, c)];
        CHECK(hull < 6.0f * 45.0f, "the back row took the hit (%.1f of 270)", (double)hull);
    }

    printf("== the bow is out of reach: hits never tear off the starting pack ==\n");
    {
        BigoRun B;
        fresh_world(10);
        bigo_run_start(&B, 11u, t, 0, NULL);
        bigo_run_choose(&B, 0, t);
        S.players[0].health = 100; B.hero_hp_last = 100;
        for (int k = 0; k < 40; k++) {
            S.players[0].health -= 2;
            bigo_run_tick(&B, &S, NULL, t + 100u + (unsigned)k * 10u);
            if (S.players[0].health < 30) { S.players[0].health = 100; B.hero_hp_last = 100; }
        }
        CHECK(B.pack.dead == 0 && B.parts_lost == 0, "the bow lost parts (dead mask %llx, %d lost)",
              (unsigned long long)B.pack.dead, B.parts_lost);
    }

    printf("== the ultimates ==\n");
    for (int u = 0; u < BIGO_ULT_COUNT; u++) {
        BigoRun U;
        fresh_world(10);
        bigo_run_start(&U, 5u, t, 0, NULL);
        bigo_run_choose(&U, 0, t);
        U.ult = u;
        int front = zombie_at(0.0f, 40.0f, t), behind = zombie_at(0.0f, -40.0f, t), side = zombie_at(45.0f, 0.0f, t);
        float sx = S.players[side].x;
        S.players[0].health = 40; U.hero_hp_last = 40;
        CHECK(!bigo_run_fire_ultimate(&U, &S, 0.0f, t), "%s: no Flow, no ultimate", bigo_run_ult_name(u));
        U.flow = 300;
        CHECK(bigo_run_tier(&U) == 3 && bigo_run_fire_ultimate(&U, &S, 0.0f, t) && U.flow == 0, "%s fires at 300 and spends it", bigo_run_ult_name(u));
        switch (u) {
        case BIGO_ULT_FINAL_SPARK:
            CHECK(S.players[front].state == STATE_DEAD && S.players[behind].state != STATE_DEAD, "the beam kills down the aim only");
            break;
        case BIGO_ULT_GLACIAL_PRISON:
            S.players[side].x += 25.0f;
            bigo_run_tick(&U, &S, NULL, t + 100);
            CHECK(fabsf(S.players[side].x - sx) < 0.01f, "frozen in place");
            bigo_run_tick(&U, &S, NULL, t + 20000);
            CHECK(S.players[side].state == STATE_DEAD, "at 300 the frozen shatter");
            break;
        case BIGO_ULT_UNBREAKABLE_WILL:
            S.players[0].health -= 30;
            bigo_run_tick(&U, &S, NULL, t + 200);
            CHECK(S.players[0].health >= 40, "nothing hurts you (%d)", S.players[0].health);
            break;
        case BIGO_ULT_REQUIEM:
            CHECK(count_zombies() == 0, "the great equalizer: %d left", count_zombies());
            break;
        case BIGO_ULT_WISH:
            CHECK(S.players[0].health == BIGO_HERO_MAX_HEALTH, "healed to full (%d)", S.players[0].health);
            break;
        default:
            CHECK(S.players[side].x > sx + 5.0f || S.players[side].state == STATE_DEAD, "thrown away from you");
            break;
        }
    }

    printf("== the sandbox: the director's zombies come, the starting pack kills them ==\n");
    {
        BigoRun P;
        fresh_world(23);
        t = 2000;
        bigo_run_start(&P, 77u, t, 0, NULL);
        bigo_run_choose(&P, 0, t);
        int max_alive = 0, offers = 0;
        for (int k = 0; k < 90 * 20; k++) {
            t += 50;
            witness_ai_zombies_tick(&S, t); witness_ai_tick(&S, t); walk(0.05f);
            S.players[0].health = 100; S.players[0].state = STATE_ALIVE;   /* an immortal hero: measuring the pack */
            P.hero_hp_last = 100;
            bigo_run_tick(&P, &S, NULL, t);
            if (P.phase == BIGO_PHASE_OFFER) { bigo_run_choose(&P, 0, t); offers++; }
            int n = count_zombies();
            if (n > max_alive) max_alive = n;
        }
        printf("   90 s at night: %d zombies at most, pack fired %d laser / %d rail / %d shell, %d kills, level %d, %d offers, pack %d parts\n",
               max_alive, P.shots[1], P.shots[2], P.shots[3], P.kills, P.level, offers, P.pack.placement_n);
        CHECK(P.kills >= 10, "the pack should kill steadily (%d kills)", P.kills);
        CHECK(P.level >= 2 && P.pack.placement_n >= 4, "levels and parts come (level %d, %d parts)", P.level, P.pack.placement_n);
    }

    printf("== the pack is loud: 100 s in, a zombie out of sense range comes ==\n");
    {
        BigoRun L;
        fresh_world(10);
        t = 500000;
        bigo_run_start(&L, 3u, t, 0, NULL);
        bigo_run_choose(&L, 0, t);
        dw2_ship_init(&L.pack); dw2_ship_start_combat(&L.pack);   /* a silent-weapon pack: only the noise matters */
        L.start_ms = t - 100000u;   /* 100 s into the run: the pack is heard 160 m out (60 m at the start) */
        int z = zombie_at(150.0f, 0.0f, t);
        float d0 = S.players[z].x;
        for (int k = 0; k < 20 * 12; k++) {
            t += 50;
            witness_ai_tick(&S, t); walk_engine(0.05f);
            S.players[0].health = 100; S.players[0].state = STATE_ALIVE; L.hero_hp_last = 100;
            bigo_run_tick(&L, &S, NULL, t);
        }
        CHECK(S.players[z].x < d0 - 40.0f, "the zombie 150 m out should have come, moved the engine's way (%.0f -> %.0f)", (double)d0, (double)S.players[z].x);
        printf("   a zombie 150 m out, beyond its 38 m sense range: %.0f -> %.0f m in 12 s\n", (double)d0, (double)S.players[z].x);
    }

    printf("== death ends the run ==\n");
    S.players[0].health = 0; S.players[0].state = STATE_DEAD;
    bigo_run_tick(&R, &S, NULL, t);
    CHECK(R.phase == BIGO_PHASE_DEAD && R.score > 0 && R.best_score >= R.score, "dead, scored (%d)", R.score);

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
