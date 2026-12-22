/* apoc_test.c -- `make test-apoc`: heroes, abilities, the rival. `make sim-apoc`: rival against rival, every hero (argv: sim
 * [matches] [part]). A tiny stand-in for the engine moves the bodies and fires the guns; the real one is tried in the client. */
#include "apoc.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int apoc_heroes(void); int apoc_kind(int, int); int apoc_cooldown_ms(int, int); int apoc_respawn_ms(void); int apoc_hero_kill_worth(void);
int apoc_level_kills(void); int war_core_hp(void);

static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static ApocMatch m; static ServerState s; static BigoCity city; static CustomLevelData lvl; static unsigned now;
static void hurt(ServerState *st, int slot, int by, int n, unsigned t) {
    PlayerState *p = &st->players[slot];
    int take = p->shield < n ? p->shield : n;
    p->shield -= take; p->health -= n - take;
    if (p->health <= 0) { p->health = 0; p->state = STATE_DEAD; p->respawn_time = t + (unsigned)apoc_respawn_ms(); if (by >= 0) st->players[by].kills++; }
}
static void engine(void) {      /* 16 ms of a very small SHANKPIT */
    for (int i = 0; i < 2; i++) {
        PlayerState *p = &s.players[i];
        if (p->state == STATE_DEAD) { if ((int)(now - p->respawn_time) >= 0) { p->state = STATE_ALIVE; p->health = 100; p->x = p->z = 0; } continue; }
        float r = -p->yaw * 0.0174533f, sp = now < p->stunned_until_ms ? 0.0f : 0.40f, y;
        float nx = p->x + (sinf(r) * p->in_fwd + cosf(r) * p->in_strafe) * sp + p->vx, nz = p->z + (-cosf(r) * p->in_fwd + sinf(r) * p->in_strafe) * sp + p->vz;
        if (bigo_city_street_y(&city, nx, nz, &y)) { p->x = nx; p->z = nz; p->y = y; }
        else if (bigo_city_street_y(&city, nx, p->z, &y)) p->x = nx; else if (bigo_city_street_y(&city, p->x, nz, &y)) p->z = nz;
        p->vx *= 0.8f; p->vz *= 0.8f;
        if (p->attack_cooldown > 0) p->attack_cooldown--;
        if (p->reload_timer > 0 && !--p->reload_timer) p->ammo[WPN_AR] = 30;
        if (p->in_reload && !p->reload_timer) p->reload_timer = 60;
        if (!p->in_shoot || p->attack_cooldown || p->reload_timer || p->ammo[WPN_AR] <= 0) continue;
        p->attack_cooldown = 6; p->ammo[WPN_AR]--;
        float q = p->pitch * 0.0174533f, dx = sinf(r) * cosf(q), dy = sinf(q), dz = -cosf(r) * cosf(q);
        if (apoc_shot(&m, &s, i, p->x, p->y + 2.59f, p->z, dx, dy, dz, 400, 20, NULL)) continue;
        PlayerState *f = &s.players[1 - i]; float t = (f->x - p->x) * dx + (f->z - p->z) * dz, ex = p->x + dx * t - f->x, ez = p->z + dz * t - f->z, h = p->y + 2.59f + dy * t - f->y;
        if (f->state != STATE_DEAD && t > 0 && t < 400 && ex * ex + ez * ez < 1.0f && h > 0 && h < 6.5f) hurt(&s, 1 - i, i, 20, now);
    }
}
static void step(int ms) { for (int t = 0; t < ms && !m.war.over; t += 16) { now += 16; apoc_think(&m, &s, now); engine(); apoc_tick(&m, &s, now); } }
static void begin(unsigned seed, int h0, int b0, int h1, int b1) {
    memset(&s, 0, sizeof s); now = 1000;
    bigo_city_init(&city, seed); bigo_city_build(&city, &lvl, 0, 0);
    for (int i = 0; i < 2; i++) { s.players[i].active = 1; s.players[i].id = i; s.players[i].state = STATE_ALIVE; s.players[i].health = 100; s.players[i].ammo[WPN_AR] = 30; }
    apoc_start(&m, &city, seed, now, hurt, NULL);
    apoc_add_hero(&m, 0, 0, h0, b0); apoc_add_hero(&m, 1, 1, h1, b1);
}
static void quiet(void) { m.war.next_wave_ms = m.war.next_neutral_ms = now + 100000000u; for (int i = 0; i < WAR_UNITS_MAX; i++) m.war.units[i].alive = 0; }
static WarUnit *put(int i, int side, float x, float z, int hp) { WarUnit *u = &m.war.units[i]; memset(u, 0, sizeof *u); u->alive = 1; u->side = side; u->x = x; u->z = z; u->hp = u->max_hp = hp; bigo_city_street_y(&city, x, z, &u->y); u->stun_until_ms = 0; return u; }
static void place(int i, float x, float z, float yaw) { PlayerState *p = &s.players[i]; p->x = x; p->z = z; bigo_city_street_y(&city, x, z, &p->y); p->yaw = yaw; p->pitch = 0; p->vx = p->vz = 0; }

static int sim(int n, int part) {
    static const char *nm[] = { "UNICORN", "DUCK", "DOC", "MORRIGAN", "GARY", "BELETH", "MICHAEL", "GUNNR" };
    int left = 0, right = 0, total = 0;
    for (int h = part == 2 ? 4 : 0; h < (part == 1 ? 4 : 8); h++) {
        int win = 0, lose = 0, broke = 0; double secs = 0, casts[3] = {0}, deaths = 0, kills = 0;
        for (int k = 0; k < n; k++) for (int side = 0; side < 2; side++) {
            int foe = (h + 1 + k * 3) % 8; if (foe == h) foe = (foe + 1) % 8;
            begin(300u + (unsigned)k, side ? foe : h, 1, side ? h : foe, 1);
            step(700000);
            if (m.war.winner == side) win++; else if (m.war.winner == 1 - side) lose++;
            left += m.war.winner == 0; right += m.war.winner == 1; total++;
            secs += (m.war.now_ms - m.war.start_ms) / 1000.0; broke += !m.war.side[0].core_hp || !m.war.side[1].core_hp;
            for (int c = 0; c < 3; c++) casts[c] += m.heroes[side].casts[c];
            deaths += m.heroes[side].deaths; kills += m.war.side[side].kills;
        }
        double t = n * 2;
        printf("%-9s won %2d lost %2d | %3.0f s, core broken %2d | casts Q %.0f E %.0f F %.0f | kills %.0f deaths %.1f\n", nm[h], win, lose, secs / t, broke, casts[0] / t, casts[1] / t, casts[2] / t, kills / t, deaths / t);
    }
    printf("left won %d, right %d, of %d\n", left, right, total);
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "sim")) return sim(argc > 2 ? atoi(argv[2]) : 2, argc > 3 ? atoi(argv[3]) : 0);
    CHECK(apoc_heroes() == APOC_HEROES, "names and numbers: %d %d", apoc_heroes(), APOC_HEROES);
    for (int h = 0; h < APOC_HEROES; h++) for (int k = 0; k < 3; k++) CHECK(apoc_kind(h, k) >= APOC_BOLT && apoc_kind(h, k) <= APOC_FUSE && apoc_cooldown_ms(h, k) >= 3000 && APOC_NAMES[h].ability[k][0], "%d %d", h, k);
    /* nothing moves until the heroes are chosen; then both stand at their bases, looking at each other */
    begin(1, -1, 0, 3, 1); step(3000); CHECK(!m.started && !apoc_cast(&m, &s, 0, 0, now), "waits"); apoc_choose(&m, 0, 99); CHECK(m.heroes[0].hero < 0, "no hero 99");
    apoc_choose(&m, 0, 4); apoc_choose(&m, 0, 5); CHECK(m.heroes[0].hero == 4, "chosen once"); step(32); CHECK(m.started && s.players[0].x < -300 && s.players[1].x > 300, "at the bases: %.0f %.0f", s.players[0].x, s.players[1].x);
    { float fx = -sinf(s.players[0].yaw * 0.0174533f), gx = -sinf(s.players[1].yaw * 0.0174533f); CHECK(fx > 0.9f && gx < -0.9f, "facing: %.1f %.1f", fx, gx); }
    /* every ability of every hero, on a body and on a player in front of them */
    for (int h = 0; h < APOC_HEROES; h++) for (int k = 0; k < 3; k++) {
        begin(2, h, 0, 0, 0); step(32); quiet();
        place(0, 0, 0, -90); place(1, 20, 0, 90); s.players[0].health = 50; s.players[0].shield = 0; s.players[1].shield = 0;
        put(0, 1, 14, 2, 500); put(1, 0, 6, -2, 500)->hp = 100; put(2, 1, 60, 150, 500);
        int kind = apoc_kind(h, k); float x0 = s.players[0].x;
        CHECK(apoc_cast(&m, &s, 0, k, now) == 1, "%s casts", APOC_NAMES[h].ability[k]); CHECK(!apoc_cast(&m, &s, 0, k, now), "%s cools down", APOC_NAMES[h].ability[k]);
        CHECK(m.war.units[1].hp >= 100, "%s spares your own", APOC_NAMES[h].ability[k]);
        int hp0 = m.war.units[0].hp, hero0 = s.players[1].health;
        if (kind == APOC_DASH || kind == APOC_ZONE || kind == APOC_FUSE) { m.war.units[0].stun_until_ms = m.war.units[1].stun_until_ms = now + 9000; step(2500); hp0 = m.war.units[0].hp; hero0 = s.players[1].health; if (kind == APOC_DASH) CHECK(s.players[0].x > x0 + 15, "%s goes %.0f", APOC_NAMES[h].ability[k], s.players[0].x - x0); }
        if (kind <= APOC_BURST || kind == APOC_FUSE) CHECK(hp0 < 500 || hero0 < 100, "%s hurts: %d %d", APOC_NAMES[h].ability[k], hp0, hero0);
        if (kind == APOC_HEAL) CHECK(s.players[0].health > 50, "%s heals", APOC_NAMES[h].ability[k]);
        if (kind == APOC_SHIELD) CHECK(s.players[0].shield >= 80, "%s shields", APOC_NAMES[h].ability[k]);
        if (kind == APOC_BLINK) CHECK(fabsf(s.players[0].x - 6) < 1, "%s goes to the front", APOC_NAMES[h].ability[k]);
        CHECK(m.war.units[2].hp == 500, "%s: not round the corner", APOC_NAMES[h].ability[k]);
        CHECK(hero0 >= 1 || kind == APOC_ZONE, "%s alone does not kill a whole player: %d", APOC_NAMES[h].ability[k], hero0);
        m.war.now_ms = now; CHECK(m.heroes[0].ready_ms[k] > now || kind == APOC_DASH || kind == APOC_FUSE || kind == APOC_ZONE, "cooldown runs");
    }
    /* the veil: the horde walks past */
    begin(3, 1, 0, 0, 0); step(32); quiet(); place(0, 0, 0, -90); place(1, 400, 0, 90); s.players[0].shield = 0; put(0, WAR_NEUTRAL, 10, 0, 500); apoc_cast(&m, &s, 0, 1, now); step(3000); CHECK(s.players[0].health == 100, "veiled: %d", s.players[0].health);
    step(4000); CHECK(s.players[0].health < 100, "and then not: %d", s.players[0].health);
    /* guns: a body, a wall of nothing, the core only with your horde there, no shooting your own */
    begin(4, 4, 0, 0, 0); step(32); quiet(); place(0, 0, 0, -90); place(1, 300, 0, 90); put(0, 1, 30, 0, 100); put(1, 0, 15, 0, 100); float at = 0;
    CHECK(apoc_shot(&m, &s, 0, 0, s.players[0].y + 2.6f, 0, 1, 0, 0, 200, 40, &at) && m.war.units[0].hp == 60 && m.war.units[1].hp == 100 && fabsf(at - 30) < 0.1f, "the shot: %d at %.1f", m.war.units[0].hp, at);
    CHECK(!apoc_shot(&m, &s, 0, 0, s.players[0].y + 2.6f, 0, -1, 0, 0, 200, 40, &at) && !apoc_shot(&m, &s, 0, 0, s.players[0].y + 2.6f, 0, 1, 0, 0, 20, 40, &at), "behind, too far"); CHECK(!apoc_shot(&m, &s, 7, 0, 0, 0, 1, 0, 0, 200, 40, &at), "a stranger");
    place(0, m.war.core_x[1] - 60, 0, -90); quiet(); { float y = s.players[0].y + 2.6f; CHECK(!apoc_shot(&m, &s, 0, s.players[0].x, y, 0, 1, 0, 0, 200, 40, &at) && m.war.side[1].core_hp == war_core_hp(), "alone at the core");
        put(1, 0, m.war.core_x[1] - 20, 9, 100); CHECK(apoc_shot(&m, &s, 0, s.players[0].x, y, 0, 1, 0, 0, 200, 40, &at) && m.war.side[1].core_hp == war_core_hp() - 40, "with the horde: %d", m.war.side[1].core_hp); }
    quiet(); put(0, 1, 5, 0, 100); put(1, 0, -5, 0, 100); apoc_splash(&m, &s, 0, 0, m.war.units[0].y + 2, 0, 12, 90); CHECK(m.war.units[0].hp < 60 && m.war.units[1].hp == 100, "a rocket");
    /* dying: back at the base after the wait, and it is worth a wave to them */
    begin(5, 0, 0, 1, 0); step(32); quiet(); place(1, 0, 0, 90); int bank = m.war.side[0].kills_banked; hurt(&s, 1, 0, 500, now); step(64); CHECK(m.heroes[1].deaths == 1 && m.war.side[0].kills_banked == bank + apoc_hero_kill_worth(), "worth %d", m.war.side[0].kills_banked - bank);
    step(apoc_respawn_ms() + 100); CHECK(s.players[1].state == STATE_ALIVE && s.players[1].x > 300 && s.players[1].health == 100, "back at %.0f", s.players[1].x); CHECK(m.heroes[1].deaths == 1, "died once");
    /* levels */
    m.war.side[0].kills = apoc_level_kills() * 3; CHECK(apoc_level(&m, 0) == 3 && apoc_level(&m, 1) == 0, "levels"); m.war.side[0].kills = 100000; CHECK(apoc_level(&m, 0) < 50, "a last one");
    /* the rival plays: gets to the fight, kills, uses what it has */
    begin(6, 0, 0, 5, 1); step(60000); CHECK(m.war.side[1].kills > 10 && m.heroes[1].casts[0] > 2, "the rival: %d kills, %d casts", m.war.side[1].kills, m.heroes[1].casts[0]);
    begin(7, 3, 1, 4, 1); step(60000); ApocMatch *a = malloc(sizeof m); memcpy(a, &m, sizeof m); begin(7, 3, 1, 4, 1); step(60000); CHECK(!memcmp(a->war.units, m.war.units, sizeof m.war.units) && a->war.side[0].kills == m.war.side[0].kills, "the same seed, the same match"); free(a);
    /* standing still loses: their horde walks the avenue and breaks the core */
    for (int g = 0; g < 2; g++) {
        begin(g ? 0x5EED : 9, 3, 0, 5, 1); step(330000); unsigned t = (m.war.now_ms - m.war.start_ms) / 1000u;
        CHECK(m.war.over && m.war.winner == 1 && !m.war.side[0].core_hp, "idle: over %d winner %d after %u s, core %d, bodies %d %d", m.war.over, m.war.winner, t, m.war.side[0].core_hp, bigo_war_count(&m.war, 0), bigo_war_count(&m.war, 1));
        printf("standing still: lost after %u s\n", t);
    }
    printf("apoc: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
