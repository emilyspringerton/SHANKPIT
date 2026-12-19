/* rally_car_test.c -- BEDROCK RACERS' rally car drives like a real car: make test-rally-car
 *
 * The PARENA rules (rally_rules.prn) through rally_car.h on the real physics.h chassis: a standing start through the
 * automatic's gears, top speed, the limiter in first with the manual box, braking distance, reverse, the slower loose
 * surface, cornering and the handbrake, walls, and bit-for-bit determinism (the server and every client step it). */
#include "physics.h"
#include "rally_rules_host.h"
#include <stdio.h>
#include <string.h>

PlayerState *get_best_bot(void) { return NULL; }
void evolve_bot(PlayerState *a, PlayerState *b) { (void)a; (void)b; }
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)

#define DT 0.016f
static Box g_open[1];
static int g_surface = 0;
static int test_surface(float x, float z) { (void)x; (void)z; return g_surface; }

static void car_at_rest(BuggyState *b, int manual) {
    memset(b, 0, sizeof *b);
    b->active = 1; b->occupant_player_id = 0; b->grounded = 1; b->yaw = 0.0f;
    b->x = 5000.0f; b->z = 0.0f; b->y = BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;
    rally_car_reset(b, manual);
}
static void step(BuggyState *b, float fwd, float steer, int hb, int up, int down) {
    RallyInput in = rally_input_from_axes(fwd, steer, hb, up, down);
    simulate_rally_car_state(b, &in, DT);
}
/* ticks to reach kmh from rest at full throttle (or -1) */
static int time_to(int surface, float kmh, int *max_gear, float *max_rpm, int *spun) {
    BuggyState b; car_at_rest(&b, 0); g_surface = surface;
    *max_gear = 1; *max_rpm = 0; *spun = 0;
    for (int t = 0; t < 4000; t++) {
        step(&b, 1.0f, 0.0f, 0, 0, 0);
        if (b.gear > *max_gear) *max_gear = b.gear;
        if (b.rpm > *max_rpm) *max_rpm = b.rpm;
        if (b.wheelspin) (*spun)++;
        if (rally_speed_kmh(&b, DT) >= kmh) return t + 1;
    }
    return -1;
}

int main(void) {
    phys_set_scene(SCENE_CITY);
    map_geo = g_open; map_count = 1;
    phys_set_rally_surface_fn(test_surface);

    /* ---- with no rules installed a rally car is just a buggy (nothing that never races changes) ---- */
    {
        BuggyState b; memset(&b, 0, sizeof b);
        b.active = 1; b.grounded = 1; b.x = 5000; b.y = BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE; b.rally = 1;
        for (int i = 0; i < 100; i++) simulate_buggy_state(&b, 1.0f, 0.0f, DT, 1);
        CHECK(b.z < -20.0f);          /* it drove, on the buggy model */
        CHECK(b.gear == 0 && b.rpm == 0.0f);
    }
    rally_rules_install();

    /* ---- standing start on tarmac: the automatic goes up through the box, never over the limiter ---- */
    int g1, g2, s1, s2; float r1, r2;
    int t100 = time_to(0, 100.0f, &g1, &r1, &s1);
    printf("tarmac 0-100 km/h: %.2f s, top gear used %d, max rpm %.0f, wheelspin ticks %d\n", t100 * DT, g1, r1, s1);
    CHECK(t100 > 0 && t100 * DT > 4.0f && t100 * DT < 7.5f);  /* a 300-hp four-wheel-drive hatch: ~4.5-6 s */
    CHECK(g1 >= 3);                                           /* 1st tops out ~65 km/h, 2nd ~100 */
    CHECK(r1 <= (float)rally_limiter_rpm() + 61.0f);

    /* ---- the same launch on gravel: wheelspin, slower ---- */
    int tg = time_to(2, 100.0f, &g2, &r2, &s2);
    printf("gravel 0-100 km/h: %.2f s, wheelspin ticks %d\n", tg * DT, s2);
    CHECK(tg > t100);
    CHECK(s2 > s1);

    /* ---- top speed in fifth after a minute flat out; and the rpm/gear agree with the wheels ---- */
    {
        BuggyState b; car_at_rest(&b, 0); g_surface = 0;
        for (int t = 0; t < 60 * 63; t++) step(&b, 1.0f, 0.0f, 0, 0, 0);
        float kmh = rally_speed_kmh(&b, DT);
        float want = rally_rpm_for_gear(g_phys_rally_rules, b.gear, rally_forward_ms(&b, DT));
        printf("flat out a minute: %.1f km/h in gear %d at %.0f rpm (wheels say %.0f)\n", kmh, b.gear, b.rpm, want);
        CHECK(b.gear == 5);
        CHECK(kmh > 165.0f && kmh < 230.0f);
        CHECK(fabsf(b.rpm - want) < 150.0f);
        CHECK(fabsf(b.x - 5000.0f) < 0.5f);   /* straight, no steer: no drift sideways */

        /* ---- braking from that speed down to 100, then 100 -> 0: tyre-limited distance ---- */
        while (rally_speed_kmh(&b, DT) > 100.0f) step(&b, -1.0f, 0.0f, 0, 0, 0);
        float z0 = b.z; int t = 0;
        while (rally_forward_ms(&b, DT) > 0.01f && t < 2000) { step(&b, -1.0f, 0.0f, 0, 0, 0); t++; }
        float metres = fabsf(b.z - z0) * RALLY_M_PER_UNIT;
        printf("tarmac 100-0 km/h: %.1f m in %.2f s, ended in gear %d\n", metres, t * DT, b.gear);
        CHECK(metres > 30.0f && metres < 50.0f);    /* v^2 / (2 * 1.05 g) = 37.4 m */
        CHECK(b.gear <= 2);                         /* the automatic came down the box as it slowed */

        /* ---- keep holding the brake at a standstill: reverse engages and the car backs up ---- */
        for (int i = 0; i < 120; i++) step(&b, -1.0f, 0.0f, 0, 0, 0);
        CHECK(b.gear == 0);
        CHECK(rally_forward_ms(&b, DT) < -1.0f);
        /* ...and the throttle brakes the reverse, then pulls away in first again */
        for (int i = 0; i < 200; i++) step(&b, 1.0f, 0.0f, 0, 0, 0);
        CHECK(b.gear >= 1);
        CHECK(rally_forward_ms(&b, DT) > 1.0f);
    }

    /* ---- the manual box: stays in first and bounces off the limiter; one press = one gear ---- */
    {
        BuggyState b; car_at_rest(&b, 1); g_surface = 0;
        float peak = 0;
        for (int t = 0; t < 600; t++) { step(&b, 1.0f, 0.0f, 0, 0, 0); if (b.rpm > peak) peak = b.rpm; }
        float kmh1 = rally_speed_kmh(&b, DT);
        printf("manual, held in 1st: %.1f km/h, peak %.0f rpm\n", kmh1, peak);
        CHECK(b.gear == 1);
        CHECK(kmh1 > 55.0f && kmh1 < 75.0f);         /* 7600 rpm in 1st ~ 65 km/h */
        CHECK(peak >= (float)rally_redline_rpm());
        for (int t = 0; t < 30; t++) step(&b, 1.0f, 0.0f, 0, 1, 0);   /* hold "up" for half a second */
        CHECK(b.gear == 2);                                            /* edge-triggered: one gear */
        for (int t = 0; t < 30; t++) step(&b, 1.0f, 0.0f, 0, 0, 0);
        for (int t = 0; t < 3; t++) step(&b, 1.0f, 0.0f, 0, 1, 0);
        CHECK(b.gear == 3);
        /* a shift is a quarter second with no drive: speed does not rise during it */
        float before = rally_forward_ms(&b, DT);
        for (int t = 0; t < 10; t++) step(&b, 1.0f, 0.0f, 0, 0, 0);
        CHECK(rally_forward_ms(&b, DT) <= before + 0.01f);
        /* no reverse on the move */
        for (int t = 0; t < 40; t++) { step(&b, 0.0f, 0.0f, 0, 0, (t % 4) < 2); }
        CHECK(b.gear >= 1);
    }

    /* ---- cornering: full lock at 60 km/h turns, the handbrake swings it harder and slides ---- */
    {
        float yaw_turn = 0, yaw_hb = 0, slip_turn = 0, slip_hb = 0;
        for (int hb = 0; hb < 2; hb++) {
            BuggyState b; car_at_rest(&b, 0); g_surface = 1;
            while (rally_speed_kmh(&b, DT) < 60.0f) step(&b, 1.0f, 0.0f, 0, 0, 0);
            float y0 = b.yaw, sl = 0;
            for (int t = 0; t < 40; t++) { step(&b, 0.3f, 1.0f, hb, 0, 0); if (b.slip > sl) sl = b.slip; }
            float d = norm_yaw_deg(b.yaw - y0); if (d > 180) d -= 360;
            if (hb) { yaw_hb = d; slip_hb = sl; } else { yaw_turn = d; slip_turn = sl; }
        }
        printf("dirt, 60 km/h, full lock 0.64 s: turned %.1f deg (slip %.2f); with handbrake %.1f deg (slip %.2f)\n",
               yaw_turn, slip_turn, yaw_hb, slip_hb);
        CHECK(fabsf(yaw_turn) > 15.0f);
        CHECK(fabsf(yaw_hb) > fabsf(yaw_turn) * 1.3f);
        CHECK(slip_hb > 0.4f);
        CHECK(yaw_turn * yaw_hb > 0.0f);   /* same direction */
        CHECK(yaw_turn < 0.0f);           /* steer +1 is RIGHT: SHANKPIT yaw grows to the left */
    }

    /* ---- power through a corner on dirt: full throttle, half lock. The car turns and the path follows the nose (founder
       2026-12-19: "half of the time it feels like the power is coming out the back instead of the front") ---- */
    {
        BuggyState b; car_at_rest(&b, 0); g_surface = 1;
        while (rally_speed_kmh(&b, DT) < 50.0f) step(&b, 1.0f, 0.0f, 0, 0, 0);
        float y0 = b.yaw, worst = 0.0f;
        for (int t = 0; t < 94; t++) {   /* 1.5 s */
            step(&b, 1.0f, 0.5f, 0, 0, 0);
            float r = -b.yaw * (RALLY_PI / 180.0f);
            float fwd = (b.vx * sinf(r) - b.vz * cosf(r)), lat = (b.vx * cosf(r) + b.vz * sinf(r));
            float ang = fabsf(atan2f(lat, fwd)) * 180.0f / RALLY_PI;   /* nose vs path */
            if (ang > worst) worst = ang;
        }
        float d = norm_yaw_deg(b.yaw - y0); if (d > 180) d -= 360;
        printf("dirt, power on, half lock 1.5 s: turned %.1f deg, worst nose-vs-path %.1f deg, %.0f km/h\n",
               d, worst, rally_speed_kmh(&b, DT));
        CHECK(d < -20.0f);           /* it turns, to the right */
        CHECK(worst < 12.0f);        /* and the car goes where it points: no power push wide */
    }

    /* ---- the slide goes the right way: a hard right turn throws the car's mass to the LEFT of its nose ---- */
    {
        BuggyState b; car_at_rest(&b, 0); g_surface = 2;
        while (rally_speed_kmh(&b, DT) < 90.0f) step(&b, 1.0f, 0.0f, 0, 0, 0);
        float minlat = 0, maxlat = 0;
        for (int t = 0; t < 30; t++) {
            step(&b, 1.0f, 1.0f, 1, 0, 0);
            float r = -b.yaw * (RALLY_PI / 180.0f);
            float lat = (b.vx * cosf(r) + b.vz * sinf(r)) * RALLY_M_PER_UNIT / DT;   /* + = sliding right */
            if (lat < minlat) minlat = lat;
            if (lat > maxlat) maxlat = lat;
        }
        printf("right-hand handbrake turn at 90 on gravel: sideways %.2f .. %.2f m/s\n", minlat, maxlat);
        CHECK(minlat < -2.0f);          /* the tail steps out: the car moves left relative to its nose */
        CHECK(maxlat < 0.5f);
    }

    /* ---- a wall stops it: the shared buggy collision ---- */
    {
        static Box wall[2];
        wall[1] = (Box){5000, 5, -200, 60, 10, 0.5f};
        map_geo = wall; map_count = 2;
        BuggyState b; car_at_rest(&b, 0); g_surface = 0;
        for (int t = 0; t < 600; t++) step(&b, 1.0f, 0.0f, 0, 0, 0);
        printf("wall: stopped at z %.1f\n", b.z);
        CHECK(b.z > -200.0f && b.z < -190.0f);
        map_geo = g_open; map_count = 1;
    }

    /* ---- determinism: two runs of the same inputs are bit-identical ---- */
    {
        BuggyState a, c; car_at_rest(&a, 0); car_at_rest(&c, 0); g_surface = 1;
        for (int t = 0; t < 2000; t++) {
            float s = sinf(t * 0.013f), f = (t % 300) < 250 ? 1.0f : -0.6f;
            int hb = (t % 500) > 470;
            step(&a, f, s, hb, 0, 0); step(&c, f, s, hb, 0, 0);
        }
        CHECK(memcmp(&a, &c, sizeof a) == 0);
    }

    if (g_fail) { printf("rally_car_test: %d FAILED\n", g_fail); return 1; }
    printf("rally_car_test OK\n");
    return 0;
}
