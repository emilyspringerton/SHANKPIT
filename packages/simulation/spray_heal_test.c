/* spray_heal_test.c -- the spray can heals you while you spray, and nothing else about it changed (make test-spray-heal). */
#include <stdio.h>
#include <string.h>
#include "../common/physics.h"

/* bot training lives in the server; nothing here respawns a bot */
PlayerState *get_best_bot(void) { return NULL; }
void evolve_bot(PlayerState *loser, PlayerState *winner) { (void)loser; (void)winner; }

static int g_checks, g_fail;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { g_fail++; printf("FAIL %d  ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static PlayerState ps[MAX_CLIENTS];
static unsigned t = 5000;
static void hero(int weapon, int health) {
    memset(ps, 0, sizeof ps);
    ps[0].active = 1; ps[0].state = STATE_ALIVE; ps[0].health = health; ps[0].team_id = -1; ps[0].current_weapon = weapon;
    ps[0].spray_heal_ms = t;
}
static void run(int ms, int shoot) {
    for (int i = 0; i < ms; i += 16) update_weapons(&ps[0], ps, NULL, shoot, 0, 0, 0, t += 16, 3000);
}
int main(void) {
    hero(WPN_SPRAYCAN, 40); run(2000, 1);
    CHECK(ps[0].health == 40, "no hook, no heal: the old can (%d)", ps[0].health);
    phys_set_spray_hook(spray_heal_tick);
    hero(WPN_SPRAYCAN, 40); run(4000, 1);
    CHECK(ps[0].health >= 69 && ps[0].health <= 73, "about 8 a second: 40 -> %d in 4 s", ps[0].health);
    CHECK(ps[0].is_shooting == 3 && ps[0].ammo[WPN_SPRAYCAN] == 0 && ps[0].shield == 0, "still paints, no ammo, no shield");
    run(8000, 1);
    CHECK(ps[0].health == 100, "stops at full (%d)", ps[0].health);
    hero(WPN_SPRAYCAN, 40); run(4000, 0);
    CHECK(ps[0].health == 40, "holding it is not spraying (%d)", ps[0].health);
    hero(WPN_FLASHLIGHT, 40); run(4000, 1);
    CHECK(ps[0].health == 40, "no other tool heals (%d)", ps[0].health);
    hero(WPN_SPRAYCAN, 90); ps[0].health_max = 140; run(9000, 1);
    CHECK(ps[0].health == 140, "up to the body's own maximum (%d)", ps[0].health);
    hero(WPN_SPRAYCAN, 75); ps[0].health_max = 80; run(4000, 1);
    CHECK(ps[0].health == 80, "...a lower one too (%d)", ps[0].health);
    hero(WPN_SPRAYCAN, 260); run(1000, 1);
    CHECK(ps[0].health == 260, "more than full is left alone (%d)", ps[0].health);
    hero(WPN_SPRAYCAN, 0); ps[0].state = STATE_DEAD; run(1000, 1);
    CHECK(ps[0].health == 0, "it does not raise the dead (%d)", ps[0].health);
    printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
