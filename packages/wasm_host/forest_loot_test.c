/* packages/wasm_host/forest_loot_test.c -- the forest's loot, end to end: the COMMITTED forest module
 * (assets/levels/forest/forest_level.wasm, PARENA stdlib/big_o/forest) driven headless through level_host.h, and the
 * host relay that turns its claims into lab state (packages/simulation/forest_loot_host.c).
 *
 *   make test-forest-loot      quest bigo.220 "Harvest":
 *     a zombie you put down leaves DNA on its body; nothing is credited before you take it;
 *     walking over the body dispatches FOREST_DNA_PICKED_UP (3304: slot, base, amount) once, and the body is empty;
 *     the relay credits the phone's lab samples (Phone.samples[base] += amount) and dispatches the host-only
 *       ZOMBIE_DNA_HARVESTED (3320) with the same payload, once (a second pump credits nothing);
 *     a forged claim (base out of 0-2, an absurd amount) is refused and credits nothing;
 *     the bridge refuses nothing from the module: it only ever dispatches its own family.
 *
 *   make test-forest-crystals  quest bigo.230 "It Glints" (this program with the argument `crystals`):
 *     zombies are put down until one drops a crystal (the PARENA drop rule, a quarter at the edge); it falls, bounces
 *       and comes to rest, and only then dispatches FOREST_CRYSTAL_LANDED (3305: suffix 0-5, depth 1), once;
 *     the relay turns that into the host-only LOOT_CRYSTAL_DROPPED (3321: suffix, depth), once;
 *     walking over it dispatches FOREST_CRYSTAL_PICKED_UP (3306) and the relay adds it to Phone.crystals[suffix];
 *     forged claims (suffix 9, depth 0) are refused. */
#include "level_host.h"
#include "../reflux/reflux_runtime.h"
#include "../simulation/forest_loot_host.h"
#include "../simulation/level_manager_rules.h"

#include <stdio.h>
#include <string.h>

static int failures = 0, checks = 0;
#define CHECK(c, m) do { checks++; if (!(c)) { printf("FAIL: %s\n", m); failures++; } else printf("PASS: %s\n", m); } while (0)

#define FOREST_WASM "assets/levels/forest/forest_level.wasm"
#define G_BASE 135168u /* forest_level.prn fo-g-base */
#define G_PX 6
#define G_FACING 9
#define G_KILLS 18
#define G_DNA 20
#define G_DROPS 23
#define G_CRYSTALS 24
#define C_BASE 266240u /* forest_crystals.prn fc-base, 32 bytes a slot */
enum { CO_ST = 0, CO_X = 4, CO_SUFFIX = 20 };
#define Z_BASE 262144u /* forest_zombies.prn fz-base, 64 bytes a slot */
enum { ZO_ST = 0, ZO_X = 4, ZO_STRAIN = 48, ZO_DNA = 52 };

static level_host h;

static uint8_t *mem(void) {
    uint32_t size = 0;
    uint8_t *m = level_host_memory(&h, &size);
    return (m && size >= Z_BASE + 64u * 6u) ? m : NULL;
}
static int32_t gw(int k) {
    int32_t v = -999;
    uint8_t *m = mem();
    if (m) memcpy(&v, m + G_BASE + 4u * (uint32_t)k, sizeof v);
    return v;
}
static int32_t zi(int s, int off) {
    int32_t v = -999;
    uint8_t *m = mem();
    if (m) memcpy(&v, m + Z_BASE + 64u * (uint32_t)s + (uint32_t)off, sizeof v);
    return v;
}
static float zf(int s, int off) {
    float v = -999.0f;
    uint8_t *m = mem();
    if (m) memcpy(&v, m + Z_BASE + 64u * (uint32_t)s + (uint32_t)off, sizeof v);
    return v;
}
static int32_t ci(int s, int off) {
    int32_t v = -999;
    uint8_t *m = mem();
    if (m) memcpy(&v, m + C_BASE + 32u * (uint32_t)s + (uint32_t)off, sizeof v);
    return v;
}
static float cf(int s, int off) {
    float v = -999.0f;
    uint8_t *m = mem();
    if (m) memcpy(&v, m + C_BASE + 32u * (uint32_t)s + (uint32_t)off, sizeof v);
    return v;
}
static int count_rows(int type) {
    int i, n = 0;
    for (i = 0; i < reflux_host_log_size(); i++) n += reflux_host_action_type_at(i) == type;
    return n;
}
static int newest_is(int type, int a, int b, int c) {
    int i;
    for (i = reflux_host_log_size() - 1; i >= 0; i--)
        if (reflux_host_action_type_at(i) == type)
            return reflux_host_action_a_at(i) == a && reflux_host_action_b_at(i) == b && reflux_host_action_c_at(i) == c;
    return 0;
}
static void steps(int n) { while (n-- > 0) level_host_frame(&h, 16667); }
static void key(int code, int down) { level_host_key(&h, code, down); }

/* walk until the walker is within `near` px of x (or gives up) */
static void walk_to(float x, float near) {
    int i;
    for (i = 0; i < 2000; i++) {
        float dx = x - (float)gw(G_PX);
        if (dx < near && dx > -near) break;
        key(dx > 0 ? 'd' : 'a', 1);
        steps(1);
        key(dx > 0 ? 'd' : 'a', 0);
    }
}

/* walk up to slot s and swing until it is down */
static void kill_slot(int s) {
    int i;
    for (i = 0; i < 80 && zi(s, ZO_ST) == 1; i++) {
        float dx = zf(s, ZO_X) - (float)gw(G_PX);
        if (dx > 40.0f || dx < 0.0f || gw(G_FACING) != 1) {
            walk_to(zf(s, ZO_X) - 30.0f, 4.0f);
            key('d', 1); steps(1); key('d', 0); /* face it */
        }
        key(' ', 1); steps(1); key(' ', 0); steps(19);
    }
}

/* quest bigo.230: put zombies down until a crystal drops and lands, then take it */
static void crystals(ForestLoot *fl, Phone *ph) {
    int kills = 0, seen_falling = 0, i, s, slot = -1, suffix;
    for (kills = 0; kills < 16 && count_rows(REFLUX_ACTION_FOREST_CRYSTAL_LANDED) == 0; kills++) {
        int best = -1;
        float bd = 1e9f;
        for (s = 0; s < 6; s++) {
            float dd = zf(s, ZO_X) - (float)gw(G_PX);
            if (zi(s, ZO_ST) == 1 && (dd < 0 ? -dd : dd) < bd) { bd = dd < 0 ? -dd : dd; best = s; }
        }
        if (best < 0) { steps(60); continue; }
        kill_slot(best);
        for (i = 0; i < 120 && count_rows(REFLUX_ACTION_FOREST_CRYSTAL_LANDED) == 0; i++) {
            for (s = 0; s < 4; s++) seen_falling |= ci(s, CO_ST) == 1;
            steps(1);
        }
    }
    printf("  %d kills, %d crystal(s) dropped\n", gw(G_KILLS), gw(G_DROPS));
    CHECK(gw(G_DROPS) >= 1 && gw(G_DROPS) <= gw(G_KILLS), "a put-down zombie drops a crystal (some do, never more than one each)");
    CHECK(seen_falling, "it falls before it rests");
    for (s = 0; s < 4; s++) if (ci(s, CO_ST) == 2) slot = s;
    CHECK(slot >= 0 && count_rows(REFLUX_ACTION_FOREST_CRYSTAL_LANDED) == 1, "it comes to rest on the ground");
    if (slot < 0) return;
    suffix = ci(slot, CO_SUFFIX);
    CHECK(suffix >= 0 && suffix < 6 && newest_is(REFLUX_ACTION_FOREST_CRYSTAL_LANDED, suffix, 1, 0),
          "FOREST_CRYSTAL_LANDED (3305: its suffix, depth 1)");
    steps(60);
    CHECK(count_rows(REFLUX_ACTION_FOREST_CRYSTAL_LANDED) == 1, "a resting crystal does not land again");

    forest_loot_pump(fl, ph);
    CHECK(count_rows(REFLUX_ACTION_LOOT_CRYSTAL_DROPPED) == 1 && newest_is(REFLUX_ACTION_LOOT_CRYSTAL_DROPPED, suffix, 1, 0),
          "the relay dispatches LOOT_CRYSTAL_DROPPED (3321: suffix, depth 1), quest bigo.230's event");
    CHECK(ph->crystals[suffix] == 0, "nothing is carried before you take it");
    forest_loot_pump(fl, ph);
    CHECK(count_rows(REFLUX_ACTION_LOOT_CRYSTAL_DROPPED) == 1, "a second pump does not drop it again");

    walk_to(cf(slot, CO_X), 6.0f);
    steps(2);
    CHECK(count_rows(REFLUX_ACTION_FOREST_CRYSTAL_PICKED_UP) == 1 &&
              newest_is(REFLUX_ACTION_FOREST_CRYSTAL_PICKED_UP, suffix, 1, 0) && ci(slot, CO_ST) == 0 &&
              gw(G_CRYSTALS) == 1,
          "walking over it takes it: FOREST_CRYSTAL_PICKED_UP (3306), gone from the ground, counted on the HUD");
    forest_loot_pump(fl, ph);
    CHECK(ph->crystals[suffix] == 1 && fl->crystals == 1, "the relay adds it to Phone.crystals[suffix]");

    reflux_host_dispatch(REFLUX_ACTION_FOREST_CRYSTAL_LANDED, 9, 1, 0);
    reflux_host_dispatch(REFLUX_ACTION_FOREST_CRYSTAL_PICKED_UP, 0, 0, 0);
    i = fl->refused;
    forest_loot_pump(fl, ph);
    CHECK(fl->refused == i + 2 && count_rows(REFLUX_ACTION_LOOT_CRYSTAL_DROPPED) == 1 && ph->crystals[0] == (suffix == 0),
          "forged claims (suffix 9, depth 0) are refused");
}

int main(int argc, char **argv) {
    level_desc d;
    Phone ph;
    ForestLoot fl;
    int base, amount, before, cap;
    int crystal_mode = argc > 1 && strcmp(argv[1], "crystals") == 0;

    reflux_host_reset();
    memset(&d, 0, sizeof d);
    memset(&ph, 0, sizeof ph);
    d.name = "THE FOREST";
    d.module_path = FOREST_WASM;
    d.level_id = REFLUX_LEVEL_FOREST;
    d.accepts = reflux_action_is_forest;
    level_host_init(&h, &d, lm_st_loading(), 4242);
    forest_loot_init(&fl);
    steps(2);
    CHECK(level_host_state(&h) == lm_st_fg() && mem() != NULL, "the committed forest module loads into the foreground");

    if (crystal_mode) {
        crystals(&fl, &ph);
        CHECK(level_host_rejected(&h) == 0, "the bridge refused nothing: the module stays inside its family");
        level_host_shutdown(&h);
        printf("\n%d checks, %d failures%s\n", checks, failures,
               failures ? "" : " -- quest bigo.230 can be claimed: bin/devquest check bigo.230.it-glints");
        return failures ? 1 : 0;
    }

    /* ---- quest bigo.220 Harvest ---- */
    kill_slot(0);
    CHECK(zi(0, ZO_ST) == 2 && gw(G_KILLS) >= 1, "zombie 0 is put down: a body on the ground");
    base = zi(0, ZO_STRAIN);
    amount = zi(0, ZO_DNA);
    CHECK(amount >= 1 && amount <= 2 && base >= 0 && base <= 2, "the body holds DNA: 1-2 strands of its base (0-2)");
    forest_loot_pump(&fl, &ph);
    CHECK(ph.samples[0] + ph.samples[1] + ph.samples[2] == 0 && count_rows(REFLUX_ACTION_ZOMBIE_DNA_HARVESTED) == 0,
          "nothing is credited before you take it");

    walk_to(zf(0, ZO_X), 10.0f);
    steps(2);
    CHECK(count_rows(REFLUX_ACTION_FOREST_DNA_PICKED_UP) == 1 &&
              newest_is(REFLUX_ACTION_FOREST_DNA_PICKED_UP, 0, base, amount),
          "walking over the body: FOREST_DNA_PICKED_UP (3304: slot 0, its base, its amount)");
    CHECK(zi(0, ZO_DNA) == 0 && gw(G_DNA) == amount, "the body is empty and the HUD counts the strands");
    walk_to(zf(0, ZO_X) - 60.0f, 4.0f);
    walk_to(zf(0, ZO_X), 4.0f);
    steps(2);
    CHECK(count_rows(REFLUX_ACTION_FOREST_DNA_PICKED_UP) == 1, "walking over it again takes nothing");

    forest_loot_pump(&fl, &ph); /* (a crystal this zombie dropped may be relayed too: quest bigo.230) */
    CHECK(fl.dna == amount && ph.samples[base] == amount,
          "the relay credits the phone's lab samples: samples[base] += amount");
    CHECK(count_rows(REFLUX_ACTION_ZOMBIE_DNA_HARVESTED) == 1 &&
              newest_is(REFLUX_ACTION_ZOMBIE_DNA_HARVESTED, 0, base, amount),
          "and dispatches ZOMBIE_DNA_HARVESTED (3320: slot 0, base, amount)");
    CHECK(forest_loot_pump(&fl, &ph) == 0 && ph.samples[base] == amount &&
              count_rows(REFLUX_ACTION_ZOMBIE_DNA_HARVESTED) == 1,
          "a second pump credits nothing (each claim once)");

    before = ph.samples[0] + ph.samples[1] + ph.samples[2];
    reflux_host_dispatch(REFLUX_ACTION_FOREST_DNA_PICKED_UP, 0, 7, 1);
    reflux_host_dispatch(REFLUX_ACTION_FOREST_DNA_PICKED_UP, 0, 1, 500);
    CHECK(forest_loot_pump(&fl, &ph) == 0 && fl.refused == 2 && ph.samples[0] + ph.samples[1] + ph.samples[2] == before,
          "forged claims (base 7, amount 500) are refused and credit nothing");

    cap = labst_max_samples();
    ph.samples[2] = cap;
    reflux_host_dispatch(REFLUX_ACTION_FOREST_DNA_PICKED_UP, 1, 2, 2);
    forest_loot_pump(&fl, &ph);
    CHECK(ph.samples[2] == cap, "the lab's sample cap holds (labst_max_samples)");

    CHECK(level_host_rejected(&h) == 0, "the bridge refused nothing: the module stays inside its family");

    level_host_shutdown(&h);
    printf("\n%d checks, %d failures%s\n", checks, failures,
           failures ? "" : " -- quest bigo.220 can be claimed: bin/devquest check bigo.220.harvest");
    return failures ? 1 : 0;
}
