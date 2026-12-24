/* bigo_war_test.c -- `make test-bigo-war`: the rules of the war on the real city's streets.
 * `make sim-bigo-war`: scripted players fight whole matches (argv: sim [matches] [part]). */
#include "bigo_war.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int war_core_hp(void); int war_first_wave_ms(void); int war_wave_ms(void); int war_wave_size(int); int war_max_ms(void);
int war_kills_per_extra(void); int war_wave_extra_max(void);

static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static BigoWar w; static BigoCity city;
static int bites, bite_hp[WAR_HEROES_MAX];
static void on_bite(void *user, int h, int dmg, int strain) { (void)user; (void)strain; bites++; bite_hp[h] -= dmg; }
static void begin(unsigned seed) { bigo_city_init(&city, seed); static CustomLevelData lvl; bigo_city_build(&city, &lvl, 0, 0); bites = 0;
    for (int i = 0; i < WAR_HEROES_MAX; i++) bite_hp[i] = 100;
    bigo_war_start(&w, &city, seed, 1000, on_bite, NULL); }
static void run(int ms) { for (int t = 0; t < ms; t += 16) bigo_war_tick(&w, w.now_ms + 16); }
static void clear_units(void) { for (int i = 0; i < WAR_UNITS_MAX; i++) w.units[i].alive = 0; }
static WarUnit *put(int slot, int side, int strain, float x, float z, int hp) {
    WarUnit *u = &w.units[slot]; memset(u, 0, sizeof *u);
    u->alive = 1; u->side = side; u->strain = strain; u->hp = u->max_hp = hp; u->x = x; u->z = z; bigo_city_street_y(&city, x, z, &u->y); return u; }

/* ---- scripted players ---- */
typedef struct { int side, dps, pref; float x, z; int hp; unsigned dead_until, shot; int deaths; } Bot;
static void bot_step(Bot *b, int h) {   /* pref: a strain to hunt first, 0 anything, -1 stays at home, -2 only pushes */
    WarHero *p = &w.heroes[h];
    b->hp = bite_hp[h];
    if (b->hp <= 0 && p->active) { p->active = 0; b->dead_until = w.now_ms + 6000; b->deaths++; }
    if (!p->active) { if ((int)(w.now_ms - b->dead_until) < 0) return;
        p->active = 1; p->side = b->side; bite_hp[h] = 100; b->x = w.core_x[b->side]; b->z = w.core_z[b->side]; }
    int best = -1; float bd = 1e18f;
    if (b->pref != -1) for (int i = 0; i < WAR_UNITS_MAX; i++) {
        WarUnit *u = &w.units[i];
        if (!u->alive || u->side == b->side) continue;
        float dx = u->x - b->x, dz = u->z - b->z, d = sqrtf(dx * dx + dz * dz);
        if (b->pref == -2 && d > 60.0f) continue;
        if (b->pref > 0 && u->strain == b->pref) d *= 0.4f;
        if (d < bd) { bd = d; best = i; }
    }
    int foe = 1 - b->side;
    float tx = b->pref == -1 ? b->x : w.core_x[foe], tz = b->pref == -1 ? b->z : w.core_z[foe];
    if (best >= 0) { tx = w.units[best].x; tz = w.units[best].z; }
    float dx = tx - b->x, dz = tz - b->z, d = sqrtf(dx * dx + dz * dz);
    if (d > 50.0f) { float wx, wz; if (bigo_city_route(&city, b->x, 1e9f, b->z, tx, 1e9f, tz, &wx, &wz)) { dx = wx - b->x; dz = wz - b->z; }
        float n = sqrtf(dx * dx + dz * dz); if (n > 0.1f) { b->x += dx / n * 0.35f; b->z += dz / n * 0.35f; } }   /* 22 units/s */
    else if ((int)(w.now_ms - b->shot) >= 0 && b->pref != -1) { b->shot = w.now_ms + 200;
        if (best >= 0) bigo_war_hit(&w, best, b->dps / 5, b->side); else bigo_war_shoot_core(&w, foe, b->dps / 5); }
    if (d < 25.0f && best >= 0 && d > 0.1f) { b->x -= (tx - b->x) / d * 0.25f; b->z -= (tz - b->z) / d * 0.25f; }   /* back off */
    p->x = b->x; p->z = b->z; bigo_city_street_y(&city, b->x, b->z, &p->y);
}
typedef struct { int win[3]; double secs, kills[2], spl[2], deaths[2]; int early; int peak; } Tally;
static unsigned seed0;
static Tally play(int n, int dps0, int pref0, int dps1, int pref1) {
    Tally t; memset(&t, 0, sizeof t);
    for (int m = 0; m < n; m++) {
        begin(seed0 + (unsigned)m);
        Bot b[2]; memset(b, 0, sizeof b);
        b[0].side = 0; b[0].dps = dps0; b[0].pref = pref0; b[1].side = 1; b[1].dps = dps1; b[1].pref = pref1;
        while (!w.over) { bigo_war_tick(&w, w.now_ms + 16); int o = (int)(w.now_ms / 16) & 1; bot_step(&b[o], o); bot_step(&b[1 - o], 1 - o);
            int c = bigo_war_count(&w, 0) + bigo_war_count(&w, 1) + bigo_war_count(&w, 2); if (c > t.peak) t.peak = c; }
        t.win[w.winner < 0 ? 2 : w.winner]++; t.secs += (w.now_ms - w.start_ms) / 1000.0 / n;
        t.early += !w.side[0].core_hp || !w.side[1].core_hp;
        for (int s = 0; s < 2; s++) { t.kills[s] += (double)w.side[s].kills / n; t.deaths[s] += (double)b[s].deaths / n;
            for (int k = 1; k < WAR_STRAINS; k++) t.spl[s] += (double)w.side[s].spliced[k] / n; }
    }
    return t;
}
static void show(const char *name, Tally t) {
    printf("%-34s left %2d right %2d draw %d | %3.0f s, core broken %d | kills %.0f/%.0f splices %.1f/%.1f deaths %.1f/%.1f | peak bodies %d\n", name,
           t.win[0], t.win[1], t.win[2], t.secs, t.early, t.kills[0], t.kills[1], t.spl[0], t.spl[1], t.deaths[0], t.deaths[1], t.peak);
}
static unsigned seed0 = 100;
static int sim(int n, int part) {   /* part 1, 2: half the list each, to run side by side */
    if (part >= 3) { seed0 = part == 3 ? 100 : 500; show("equal: is either side favoured?", play(n, 150, 0, 150, 0)); return 0; }
    if (part != 2) {
    show("equal, both farm", play(n, 150, 0, 150, 0));
    show("better aim (150 v 100)", play(n, 150, 0, 100, 0));
    show("better aim, other side", play(n, 100, 0, 150, 0));
    show("farms v stays at home", play(n, 150, 0, 150, -1));
    show("farms v only pushes", play(n, 150, 0, 150, -2));
    }
    if (part != 1) {
    static const char *nm[] = {"", "FROST", "ROT", "JITTER", "TITAN", "CLIMBER"};
    for (int k = 1; k < WAR_STRAINS; k++) { char s[64]; snprintf(s, sizeof s, "hunts %s v takes anything", nm[k]); show(s, play(n, 150, k, 150, 0)); }
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "sim")) return sim(argc > 2 ? atoi(argv[2]) : 20, argc > 3 ? atoi(argv[3]) : 0);
    int mk[WAR_STRAINS], total;
    /* the waves come on time, the same for both */
    begin(7); run(war_first_wave_ms() - 200); CHECK(!bigo_war_count(&w, 0) && !bigo_war_count(&w, 1), "no wave before its time");
    run(400); CHECK(w.side[0].sent == war_wave_size(0) && w.side[1].sent == w.side[0].sent, "waves %d %d", w.side[0].sent, w.side[1].sent);
    /* they meet in the middle, and nobody walks through a building */
    int off = 0, met = 0; float worst = 0;
    for (int t = 0; t < 60000; t += 16) { bigo_war_tick(&w, w.now_ms + 16);
        for (int i = 0; i < WAR_UNITS_MAX; i++) { const WarUnit *u = &w.units[i]; float y; if (!u->alive || u->strain == 5) continue;
            if (!bigo_city_street_y(&city, u->x, u->z, &y)) off++; else if (fabsf(y - u->y) > 0.01f) worst = 1;
            if (u->side < 2 && fabsf(u->x) < 60.0f) met = 1; } }
    CHECK(!off, "%d unit frames off the streets", off); CHECK(!worst, "feet on the street"); CHECK(met, "the waves reach the middle");
    /* left alone the two hordes hold each other */
    CHECK(abs(w.side[0].core_hp - w.side[1].core_hp) < war_core_hp() / 4, "even: %d %d", w.side[0].core_hp, w.side[1].core_hp);
    /* kills walk in the next wave, capped; leftovers carry over */
    begin(8); bigo_war_next_wave(&w, 0, mk); int base = mk[0];
    for (int k = 0; k < 7; k++) { put(100, WAR_NEUTRAL, 0, 0, 0, 10); CHECK(bigo_war_hit(&w, 100, 10, 0) == 1, "a kill"); }
    total = bigo_war_next_wave(&w, 0, mk); CHECK(total == base + 7 / war_kills_per_extra(), "seven kills: %d of %d", total, base);
    clear_units(); run(war_first_wave_ms() + 32); CHECK(w.side[0].kills_banked == 7 % war_kills_per_extra(), "banked %d", w.side[0].kills_banked);
    w.side[0].kills_banked = 500; CHECK(bigo_war_next_wave(&w, 0, mk) == war_wave_size(10) + war_wave_extra_max(), "the cap");
    /* three red ones and your wave climbs */
    begin(9); for (int k = 0; k < 3; k++) { put(100, WAR_NEUTRAL, 5, 0, 0, 10); bigo_war_hit(&w, 100, 10, 1); }
    CHECK(w.side[1].spliced[5] == 1 && w.side[1].dna[5] == 0, "spliced"); total = bigo_war_next_wave(&w, 1, mk); CHECK(mk[5] >= 1 && mk[5] < total, "climbers %d of %d", mk[5], total);
    bigo_war_next_wave(&w, 0, mk); CHECK(!mk[5], "and theirs does not");
    /* four splices at most: a fifth pushes out the oldest */
    for (int k = 1; k < 5; k++) for (int i = 0; i < 3; i++) { put(100, WAR_NEUTRAL, k, 0, 0, 10); bigo_war_hit(&w, 100, 10, 1); }
    CHECK(!w.side[1].spliced[5] && w.side[1].spliced[1] == 1 && w.side[1].spliced[4] == 1 && w.side[1].spliced_n == 4, "the red one made room");
    /* a core laughs at a player who comes alone */
    clear_units(); CHECK(!bigo_war_shoot_core(&w, 0, 50) && w.side[0].core_hp == war_core_hp(), "alone"); put(1, 1, 0, w.core_x[0] + 20, 0, 60); CHECK(bigo_war_shoot_core(&w, 0, 50) && w.side[0].core_hp == war_core_hp() - 50, "with a horde");
    for (int k = 1; k < WAR_STRAINS; k++) w.side[1].spliced[k] = 3;
    total = bigo_war_next_wave(&w, 1, mk); int sum = 0, all = 1; for (int k = 0; k < WAR_STRAINS; k++) { sum += mk[k]; if (k && !mk[k]) all = 0; }
    CHECK(sum == total && all, "all five colours share: %d of %d", sum, total);
    /* no friendly fire, no hitting the dead, no nonsense */
    begin(10); put(5, 0, 0, 0, 0, 50); CHECK(!bigo_war_hit(&w, 5, 60, 0) && w.units[5].hp == 50, "own horde"); CHECK(bigo_war_hit(&w, 5, 60, 1) && !bigo_war_hit(&w, 5, 60, 1), "once");
    CHECK(!bigo_war_hit(&w, -1, 5, 0) && !bigo_war_hit(&w, WAR_UNITS_MAX, 5, 0) && !bigo_war_hit(&w, 5, 5, 2), "bounds");
    /* three teams: the neutral dead bite both, and each side bites the other's player and not its own */
    for (int side = 0; side < 3; side++) for (int hero = 0; hero < 2; hero++) {
        begin(11); w.next_neutral_ms = w.next_wave_ms = w.now_ms + 1000000; w.heroes[3] = (WarHero){1, hero, 0, 0, 0}; bigo_city_street_y(&city, 0, 0, &w.heroes[3].y);
        put(0, side, 0, 20, 0, 60); run(4000); CHECK((bites > 0) == (side != hero), "side %d v hero %d: %d bites", side, hero, bites); }
    /* out of sight, the city's own stay where they are */
    begin(12); w.next_neutral_ms = w.next_wave_ms = w.now_ms + 1000000; put(0, WAR_NEUTRAL, 0, 30, 0, 60); run(3000); CHECK(w.units[0].x == 30.0f, "neutral waits");
    /* strains: frost slows, rot outlives the biter, a red one goes straight across the block */
    begin(13); w.next_neutral_ms = w.next_wave_ms = w.now_ms + 1000000; put(0, 0, 1, 0, 0, 60); put(1, 1, 0, 4, 0, 600); run(100); CHECK((int)(w.units[1].frost_until_ms - w.now_ms) > 0, "frost");
    w.units[0].alive = 0; put(0, 0, 2, 0, 0, 60); put(1, 1, 0, 4, 0, 600); run(100); w.units[0].alive = 0; int hp = w.units[1].hp; run(2500); CHECK(w.units[1].hp < hp, "rot %d -> %d", hp, w.units[1].hp);
    clear_units(); put(0, 0, 5, 0, 208, 60); run(5000); { float y; CHECK(!bigo_city_street_y(&city, w.units[0].x, w.units[0].z, &y), "climber over the block"); }
    /* the core breaks, once, and the clock decides otherwise */
    bigo_war_hit_core(&w, 1, 999999); run(32); CHECK(w.over && w.winner == 0 && !w.side[1].core_hp, "left wins"); bigo_war_hit_core(&w, 0, 999999); CHECK(w.side[0].core_hp > 0, "over is over");
    begin(14); w.side[0].core_hp -= 1; w.start_ms = w.now_ms - (unsigned)war_max_ms(); run(32); CHECK(w.over && w.winner == 1, "time: the healthier core");
    begin(14); w.side[0].kills = 1; w.start_ms = w.now_ms - (unsigned)war_max_ms(); run(32); CHECK(w.over && w.winner == 0, "then the kills");
    /* the wire: a full war fits a packet, survives the trip, and rubbish is refused whole */
    begin(15); run(90000); w.side[0].spliced[3] = 2; w.side[1].dna[4] = 5; static unsigned char buf[WAR_WIRE_MAX + 8]; static BigoWar c; bigo_war_start(&c, &city, 15, 1000, NULL, NULL);
    int len = bigo_war_pack(&w, buf, sizeof buf); CHECK(len > WAR_WIRE_HEADER && bigo_war_unpack(&c, buf, len), "round trip");
    float err = 0; int same = 1; for (int i = 0; i < WAR_UNITS_MAX; i++) { const WarUnit *a = &w.units[i], *b = &c.units[i]; if (a->alive != b->alive) { same = 0; continue; } if (!a->alive) continue;
        same &= a->side == b->side && a->strain == b->strain; float e = fabsf(a->x - b->x) + fabsf(a->y - b->y) + fabsf(a->z - b->z); if (e > err) err = e; }
    CHECK(same && err < 0.4f, "bodies the same, off by %.3f", err); CHECK(c.side[0].spliced[3] == 2 && c.side[1].dna[4] == 5 && c.side[1].core_hp == w.side[1].core_hp && !c.over && c.winner == -1, "sides the same");
    for (int i = 0; i < WAR_UNITS_MAX; i++) put(i, i % 3, i % 6, (float)i, 0, 60);
    len = bigo_war_pack(&w, buf, sizeof buf); CHECK(len == WAR_WIRE_MAX && len <= 1200, "full: %d bytes", len); CHECK(!bigo_war_pack(&w, buf, 100), "too small a buffer");
    BigoWar before = c; CHECK(!bigo_war_unpack(&c, buf, len - 1) && !bigo_war_unpack(&c, buf, 3), "cut short"); buf[WAR_WIRE_HEADER + 1] = 0xff; CHECK(!bigo_war_unpack(&c, buf, len) && !memcmp(&before, &c, sizeof c), "refused untouched");
    /* a full table: the waves push out the city's own, the same number on each side */
    begin(17); for (int i = 0; i < WAR_UNITS_MAX; i++) put(i, WAR_NEUTRAL, 0, 0, 0, 60);
    w.next_wave_ms = w.now_ms + 1; run(16); CHECK(w.side[0].sent == war_wave_size(0) && w.side[1].sent == war_wave_size(0), "full: %d %d", w.side[0].sent, w.side[1].sent);
    /* the same seed is the same war */
    begin(16); run(120000); BigoWar a = w; begin(16); run(120000); CHECK(!memcmp(a.units, w.units, sizeof a.units) && !memcmp(a.side, w.side, sizeof a.side), "deterministic");
    printf("bigo_war: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
