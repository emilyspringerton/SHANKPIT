/* sword_test.c -- `make test-sword`: the katana through the weapon tick the game runs (update_weapons). See sword.h. */
#include "../common/physics.h"
#include "sword.h"
#include <stdio.h>

PlayerState *get_best_bot(void) { return 0; }                 /* the host's: not in this program */
void evolve_bot(PlayerState *a, PlayerState *b) { (void)a; (void)b; }

static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static PlayerState P[MAX_CLIENTS];
static Projectile J[MAX_PROJECTILES];
static unsigned T = 10000;
static float bx[8], by[8], bz[8], bw[8], bh[8], bd[8], br[8]; static int bm[8], nb;
static void world(void) { phys_set_custom_level(bx, by, bz, bw, bh, bd, br, br, br, bm, nb, 1, 100); phys_set_scene(SCENE_CUSTOM_LEVEL); }
static void add(float x, float y, float z, float w, float h, float d) { bx[nb] = x; by[nb] = y; bz[nb] = z; bw[nb] = w; bh[nb] = h; bd[nb] = d; nb++; }
static void flat(void) { nb = 0; add(0, 0, -900, 2, 2, 2); world(); }
static PlayerState *body(int i, float x, float z, int hp) {
    PlayerState *p = &P[i];
    memset(p, 0, sizeof *p);
    p->id = i; p->active = 1; p->state = STATE_ALIVE; p->scene_id = SCENE_CUSTOM_LEVEL; p->x = x; p->z = z; p->health = hp; p->team_id = -1; p->on_ground = 1;
    p->current_weapon = WPN_MAGNUM;
    return p;
}
static PlayerState *me(void) { memset(P, 0, sizeof P); PlayerState *p = body(0, 0, 0, 100); p->current_weapon = WPN_KATANA; return p; }
/* everybody's tick: (dyaw, dpitch) turns number 0's view first; + right, + up. Whoever has a velocity keeps it */
static void tick(int shoot, int guard, float right, float up) {
    T += 16;
    P[0].yaw -= right; P[0].pitch += up;
    P[0].in_shoot = shoot; P[0].in_ability2 = guard;
    for (int i = 0; i < 8; i++) {
        PlayerState *p = &P[i];
        if (!p->active || p->state == STATE_DEAD) continue;
        p->x += p->vx; p->z += p->vz;
        if (i) { p->vx *= 0.75f; p->vz *= 0.75f; }             /* the ground */
        if (p->attack_cooldown > 0) p->attack_cooldown--;
        update_weapons(p, P, J, p->in_shoot > 0, 0, p->in_ability > 0, p->in_ability2 > 0, T, 3000);
    }
}
static void idle(int n) { while (n-- > 0) tick(0, 0, 0, 0); }
/* a whole cut: the flick that picks its side (undone while it is wound up, so the aim ends where it was), let go when ready */
static void cut(int side) {
    float r = side == SWORD_LEFT ? -2 : side == SWORD_RIGHT ? 2 : 0, u = side == SWORD_OVER ? 2 : side == SWORD_THRUST ? -2 : 0;
    idle(30);
    tick(0, 0, r, u); tick(1, 0, r, u);
    for (int i = 0; i < 16; i++) tick(1, 0, 0, 0);
    tick(1, 0, -2 * r, -2 * u);
    for (int i = 0; i < 12; i++) tick(1, 0, 0, 0);
    CHECK(P[0].sword.phase == SWORD_READY && P[0].sword.side == side, "wound up on side %d (phase %d side %d)", side, P[0].sword.phase, P[0].sword.side);
}
static void let_go(float turn, float vx, float vz) {
    P[0].vx = vx; P[0].vz = vz;
    for (int i = 0; i < 60; i++) tick(0, 0, i < 17 ? turn : 0, 0);
    P[0].vx = P[0].vz = 0;
}
static int one_cut(int side, float dist, float pitch, float turn, float run) {
    PlayerState *p = me(); (void)p;
    PlayerState *t = body(1, 0, -dist - run * 8, 5000);
    P[0].pitch = pitch;
    cut(side); let_go(turn, 0, -run);
    return 5000 - t->health;
}
/* number 1 swings at number 0 on a side, as an AI does; number 0 guards on `g` (-1 none, 4 the middle), up `early` ticks before the cut begins */
static int foe_cut(int side, int g, int early, int *phase1) {
    PlayerState *p = me(), *t = body(1, 0, -3.4f, 300);
    p->health = 1000;
    t->current_weapon = WPN_KATANA; t->yaw = 0; t->sword.npc = 1; t->sword.want = (unsigned char)(side + 1); t->pitch = -25;
    idle(20);
    t->in_shoot = 1; for (int i = 0; i < 30; i++) tick(0, 0, 0, 0);
    CHECK(t->sword.phase == SWORD_READY, "he winds up (%d)", t->sword.phase);
    float r = g == SWORD_LEFT ? -3 : g == SWORD_RIGHT ? 3 : 0, u = g == SWORD_OVER ? 3 : g == SWORD_THRUST ? -3 : 0;
    if (g >= 0) { tick(0, 1, r, u); for (int i = 0; i < early; i++) tick(0, 1, i == 0 ? -r : 0, i == 0 ? -u : 0); CHECK(p->sword.phase == SWORD_GUARD, "guard is up"); }
    t->in_shoot = 0;
    int hp = p->health; *phase1 = -1;
    for (int i = 0; i < 40; i++) { tick(0, g >= 0, 0, 0); if (*phase1 < 0 && t->sword.phase == SWORD_REEL) *phase1 = SWORD_REEL; }
    return hp - p->health;
}

static int beat120(const PlayerState *p, unsigned now, int *b, int *at) { (void)p; *b = 500; *at = (int)now; return 1; }
static int beat90(const PlayerState *p, unsigned now, int *b, int *at) { (void)p; *b = 667; *at = (int)now; return 1; }

int main(void) {
    flat();
    {   printf("== without the hook the katana is what it was ==\n");
        me(); body(1, 0, -2.2f, 100); tick(1, 0, 0, 0);
        CHECK(P[1].health == 60, "the old slash (%d)", P[1].health); }
    sword_host_install();

    printf("== the side you move is the side it comes from ==\n");
    me(); for (int s = 0; s < 4; s++) { cut(s); let_go(0, 0, 0); CHECK(P[0].sword.phase == SWORD_REST, "and rests (%d)", P[0].sword.phase); }
    me(); idle(20); tick(1, 0, 0, 0); CHECK(P[0].sword.side == SWORD_RIGHT, "still: right first"); idle(70); tick(1, 0, 0, 0); CHECK(P[0].sword.side == SWORD_LEFT, "then left"); idle(70);
    P[0].in_strafe = 1; tick(1, 0, 0, 0); CHECK(P[0].sword.side == SWORD_RIGHT, "stepping right: right"); idle(70); P[0].in_strafe = 0;
    tick(1, 0, 0, 0); for (int i = 0; i < 5; i++) tick(1, 0, 0, 2.0f);
    CHECK(P[0].sword.side == SWORD_OVER && P[0].sword.phase == SWORD_WIND, "a thumb: pressed, then dragged up (%d)", P[0].sword.side);

    printf("== the clock ==\n");
    me(); idle(20); tick(1, 0, 0, 0); idle(8); CHECK(P[0].sword.phase == SWORD_WIND, "a tap still has to wind up"); idle(14); CHECK(P[0].sword.phase == SWORD_CUT && P[0].sword.cuts == 1, "and then cuts by itself (%d)", P[0].sword.phase);
    me(); idle(20); for (int i = 0; i < 200; i++) tick(1, 0, 0, 0); CHECK(P[0].sword.phase == SWORD_READY && !P[0].sword.cuts, "held, it stays up"); tick(0, 0, 0, 0); CHECK(P[0].sword.phase == SWORD_CUT, "let go, it falls");
    for (int i = 0; i < 6; i++) tick(0, 0, 0, 0);
    tick(1, 0, 0, 0); for (int i = 0; i < 28; i++) tick(1, 0, 0, 0); CHECK(P[0].sword.phase == SWORD_WIND || P[0].sword.phase == SWORD_READY, "a press during a cut is the next cut (%d)", P[0].sword.phase);
    me(); idle(20); for (int i = 0; i < 12; i++) tick(1, 0, 0, 0); for (int i = 0; i < 12; i++) tick(1, 1, 0, 0); CHECK(P[0].sword.phase == SWORD_GUARD && !P[0].sword.cuts, "guarding takes a cut back (%d)", P[0].sword.phase);
    me(); P[0].is_bot = 1; idle(20); for (int i = 0; i < 300; i++) tick(1, 0, 0, 0); CHECK(P[0].sword.cuts >= 4, "a bot on the trigger keeps cutting (%d)", P[0].sword.cuts);

    printf("== what it does ==\n");
    int plain[4], c;
    for (int s = 0; s < 4; s++) plain[s] = one_cut(s, 3.4f, 0, 0, 0);
    printf("   standing: left %d right %d over %d thrust %d\n", plain[0], plain[1], plain[2], plain[3]);
    for (int s = 0; s < 2; s++) CHECK(plain[s] >= 45 && plain[s] <= 100, "a side cut (%d)", plain[s]);
    CHECK(abs(plain[0] - plain[1]) <= 8, "either way the same (%d, %d)", plain[0], plain[1]);
    CHECK(plain[2] > plain[1], "from overhead it is heavier (%d)", plain[2]);
    CHECK(plain[3] >= 30, "a thrust standing (%d)", plain[3]);
    c = one_cut(SWORD_LEFT, 3.4f, 0, 2.0f, 0); printf("   turned into it %d", c); CHECK(c > plain[0] * 115 / 100, "turning with the cut (%d over %d)", c, plain[0]);
    c = one_cut(SWORD_LEFT, 3.4f, 0, -4.0f, 0); printf(", away from it %d", c); CHECK(c < plain[0] * 85 / 100, "turning against it (%d under %d)", c, plain[0]);
    c = one_cut(SWORD_LEFT, 3.4f, 0, 0, 0.5f); printf(", running in %d", c); CHECK(c > plain[0] * 115 / 100, "running in (%d over %d)", c, plain[0]);
    c = one_cut(SWORD_THRUST, 4.0f, 0, 0, 0.5f); printf(", a thrust running in %d", c); CHECK(c > plain[3] * 150 / 100, "a thrust on the run (%d over %d)", c, plain[3]);
    c = one_cut(SWORD_LEFT, 3.2f, 42, 0, 0); printf(", at the head %d\n", c); CHECK(c > plain[0] * 150 / 100, "aimed at the head (%d)", c);
    CHECK(one_cut(SWORD_LEFT, 5.4f, 0, 0, 0) > 0, "the tip reaches"); CHECK(one_cut(SWORD_LEFT, 6.4f, 0, 0, 0) == 0, "and no further"); CHECK(one_cut(SWORD_LEFT, -3.0f, 0, 0, 0) == 0, "not behind you");
    CHECK(one_cut(SWORD_OVER, 3.4f, 0, 0, 0) > 0, "overhead");
    {   me(); body(1, 3.0f, -1.6f, 5000); cut(SWORD_OVER); let_go(0, 0, 0); CHECK(P[1].health == 5000, "overhead does not cut what is beside you (%d)", 5000 - P[1].health); }

    printf("== through them ==\n");
    for (int hp = 20; hp <= 2000; hp += 1980) {
        me(); for (int i = 0; i < 5; i++) { float a = ((float)i - 2) * 0.42f; body(1 + i, sinf(a) * 3.4f, -cosf(a) * 3.4f, hp); }
        cut(SWORD_LEFT); let_go(0, 0, 0);
        int n = 0; for (int i = 1; i <= 5; i++) n += P[i].health < hp;
        printf("   five with %d each: %d cut\n", hp, n);
        if (hp == 20) CHECK(n == 5, "all of the weak (%d)", n); else CHECK(n == 3 && P[1].health < P[3].health, "three of the strong, each less than the last (%d)", n);
    }

    printf("== walls ==\n");
    nb = 0; add(0, 0, -900, 2, 2, 2); add(3.2f, 5, 0, 2, 10, 20); world();
    {   unsigned e = g_sword.ev_n; me(); body(1, 0, -3.4f, 5000); cut(SWORD_LEFT); let_go(0, 0, 0); CHECK(P[1].health < 5000, "the wall on the right stops it after the body, not before"); int w = 0; for (; e < g_sword.ev_n; e++) w |= g_sword.ev[e % SWORD_EVENTS].kind == SWORD_EV_WALL; CHECK(w, "and rings"); }
    for (int near = 0; near < 2; near++) {      /* its face 3 m to the right: the tip scrapes. 1 m: it stops there */
        nb = 0; add(0, 0, -900, 2, 2, 2); add(near ? 2.0f : 4.0f, 5, 0, 2, 10, 20); world();
        unsigned e = g_sword.ev_n; int rang = 0, stopped = 0;
        me(); cut(SWORD_LEFT); let_go(0, 0, 0);
        for (; e < g_sword.ev_n; e++) if (g_sword.ev[e % SWORD_EVENTS].kind == SWORD_EV_WALL) { rang++; stopped |= g_sword.ev[e % SWORD_EVENTS].damage; }
        CHECK(rang >= 1 && rang <= 1 + near && stopped == near, near ? "a wall against you stops it (%d, %d)" : "one the tip meets rings once and does not (%d, %d)", rang, stopped);
    }
    nb = 0; add(0, 0, -900, 2, 2, 2); add(0, 5, -2.0f, 20, 10, 0.4f); world();
    CHECK(one_cut(SWORD_OVER, 3.4f, 0, 0, 0) == 0 && one_cut(SWORD_THRUST, 3.4f, 0, 0, 0) == 0, "nobody is cut through a wall");
    flat();

    printf("== the guard ==\n");
    int ph, open = foe_cut(SWORD_LEFT, -1, 0, &ph);
    printf("   his cut, no guard: %d\n", open); CHECK(open > 20, "it lands (%d)", open);
    for (int s = 0; s < 4; s++) {
        int need = sword_guard_side(s), other = need == SWORD_LEFT ? SWORD_RIGHT : SWORD_LEFT;
        c = foe_cut(s, need, 25, &ph); CHECK(c == 0 && ph != SWORD_REEL, "side %d held off on %d (%d)", s, need, c);
        c = foe_cut(s, other, 25, &ph); CHECK(c >= open * 60 / 100, "side %d goes through a guard on %d (%d)", s, other, c);
        c = foe_cut(s, need, 1, &ph); CHECK(c == 0 && ph == SWORD_REEL, "side %d parried: he reels (%d, %d)", s, c, ph);
    }
    c = foe_cut(SWORD_LEFT, SWORD_MIDDLE, 25, &ph); CHECK(c > 0 && c <= open * 60 / 100, "no side at all: about half (%d of %d)", c, open);
    {   /* answering: the next cut winds up quicker */
        foe_cut(SWORD_LEFT, SWORD_RIGHT, 25, &ph); P[0].sword.riposte = 40; for (int i = 0; i < 12; i++) idle(1);
        P[0].sword.riposte = 40; tick(1, 0, 0, 0); CHECK(P[0].sword.len < sword_wind_ms(0) / SWORD_TICK_MS * 70 / 100, "a riposte (%d ticks)", P[0].sword.len); }
    {   /* claws: any side, from the front, until it is too tired */
        PlayerState *p = me(); idle(20); for (int i = 0; i < 10; i++) tick(0, 1, 0, 0);
        CHECK(sword_keeps_off(p, 0, -3, 12, T) && !sword_keeps_off(p, 0, 3, 12, T), "from the front and not from behind");
        int n = 1; while (n < 100 && p->sword.phase == SWORD_GUARD) { if (!sword_keeps_off(p, 1, -3, 12, T)) break; n++; }
        printf("   %d bites and the guard breaks\n", n); CHECK(n >= 6 && n <= 14 && p->sword.phase == SWORD_REEL, "it breaks (%d, phase %d)", n, p->sword.phase);
        idle(300); CHECK(p->sword.tired == 0, "and rests (%d)", p->sword.tired); }
    {   /* the first cut wins: he is hit while he winds up */
        PlayerState *t; me(); t = body(1, 0, -3.4f, 3000); t->current_weapon = WPN_KATANA; t->sword.npc = 1; t->sword.want = 1; cut(SWORD_RIGHT); t->in_shoot = 1; for (int i = 0; i < 8; i++) tick(1, 0, 0, 0);
        idle(12);
        CHECK(t->sword.phase == SWORD_REEL && !t->sword.cuts, "cut before he could (%d)", t->sword.phase); }

    printf("== the swing timer ==\n");
    g_sword.beat = beat120;
    {   int at, period = sword_timer(me(), 20000, &at); CHECK(period == 1000 && at == 0, "two beats of 120 (%d, at %d)", period, at); }
    CHECK(sword_timer_beats(667) == 1 && sword_timer_beats(333) == 2 && sword_timer_beats(1000) == 1, "beats to a swing");
    for (int off = -400; off <= 500; off += 20) {                /* a click this far from the line */
        me(); PlayerState *t = body(1, 0, -3.4f, 90000);
        T = 19000 - 16 * 30; idle(30); while (T + 16 <= 20000u + (unsigned)off) idle(1);
        tick(1, 0, 0, 0); int late = (int)T - 20000, want = sword_timer_grade(late), up = sword_timer_grade(late + 16), hits = 0, hp = t->health, first = 0;
        if (up > want) want = up;                              /* the button comes up a tick later, and that counts as well */
        for (int i = 0; i < 75; i++) { idle(1); if (t->health < hp) { hits++; if (!first) first = i; hp = t->health; } }
        CHECK(P[0].sword.cuts == (want == 2 ? 2 : 1) && hits == P[0].sword.cuts, "clicked %d ms off: %d cuts, %d landed (grade %d)", late, P[0].sword.cuts, hits, want);
        if (want) CHECK(first < 18, "on the line it comes at once (%d ticks)", first); else CHECK(first > 18, "off it, it winds up (%d ticks)", first);
    }
    {   /* held, and let go on the line */
        me(); body(1, 0, -3.4f, 90000); T = 19300; idle(5); while (T < 19990) tick(1, 0, 0, 0); CHECK(P[0].sword.phase == SWORD_READY, "held up"); idle(60); CHECK(P[0].sword.cuts == 2, "let go on the line: two cuts (%d)", P[0].sword.cuts); }
    {   /* on every line for ten of them, at both of BIG_O's tempos: there is always time for the next */
        for (int k = 0; k < 2; k++) {
            g_sword.beat = k ? beat90 : beat120; me(); body(1, 0, -3.4f, 900000); T = 18000; idle(20); int perfect = 0, clicks = 0, at, was = 0;
            for (int i = 0; i < 2000 && clicks < 10; i++) { int period = sword_timer(&P[0], T + 16, &at); (void)period; int line = at < was; was = at; tick(line, 0, 0, 0); if (line) { clicks++; } }
            idle(60); perfect = P[0].sword.cuts - clicks; CHECK(perfect == 10, "%s: ten clicks on ten lines, %d second cuts", k ? "90 a minute" : "120", perfect);
        } }
    g_sword.beat = NULL;

    printf("== what the others see ==\n");
    {   me(); SwordState o; memset(&o, 0, sizeof o); int bad = 0; idle(20);
        for (int i = 0; i < 260; i++) {
            tick(i % 70 < 25, i > 150, i % 70 < 2 ? (float)(i % 3 - 1) * 2 : 0, i > 200 && i < 203 ? 3 : 0);
            sword_unpack(&o, sword_pack(&P[0].sword)); o.t++;
            SwordPose a, b; sword_pose(&P[0].sword, 0, &a); sword_pose(&o, 0, &b);
            bad += o.phase != P[0].sword.phase || (o.phase != SWORD_REST && o.side != P[0].sword.side) || (o.phase == SWORD_CUT && fabsf(a.yaw - b.yaw) + fabsf(a.pitch - b.pitch) > 0.9f);
        }
        CHECK(!bad, "one byte carries it (%d ticks off)", bad); }

    printf("\n%d checks, %d failures\n", g_checks, g_fail);
    return g_fail != 0;
}
