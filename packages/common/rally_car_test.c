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
/* the clutch driver's step: the pedal the driver asks for, 0 (foot off) .. 1 (floored) */
static void cstep(BuggyState *b, float fwd, int up, int down, float clutch) {
    RallyInput in = rally_input_from_axes(fwd, 0.0f, 0, up, down);
    in.clutch = clutch;
    simulate_rally_car_state(b, &in, DT);
}
/* a clutch driver's car on the grid: neutral, engine idling */
static void clutch_car(BuggyState *b) {
    car_at_rest(b, 1);
    b->clutch_manual = 1;
    rally_car_reset(b, 1);
}
/* clutch in, select first (an edge on the up button), clutch still in */
static void into_first(BuggyState *b) {
    for (int t = 0; t < 12; t++) cstep(b, 0.0f, 0, 0, 1.0f);
    cstep(b, 0.0f, 1, 0, 1.0f);
    cstep(b, 0.0f, 0, 0, 1.0f);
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

    /* ---- low-speed turn (founder 2026-12-20: "less understeer at low speeds"): at 30 km/h on full lock the path bends as
       tight as the tyres allow (v^2 / mu g), not wider ---- */
    for (int surf = 0; surf < 2; surf++) {
        BuggyState b; car_at_rest(&b, 0); g_surface = surf;
        for (int t = 0; t < 600 && rally_speed_kmh(&b, DT) < 30.0f; t++) step(&b, 0.5f, 0.0f, 0, 0, 0);
        float v0 = rally_forward_ms(&b, DT), h0 = atan2f(b.vx, b.vz), dist = 0;
        for (int t = 0; t < 40; t++) { dist += sqrtf(b.vx * b.vx + b.vz * b.vz) * RALLY_M_PER_UNIT; step(&b, 0.25f, 1.0f, 0, 0, 0); }
        float dh = fabsf(atan2f(b.vx, b.vz) - h0); if (dh > RALLY_PI) dh = 2.0f * RALLY_PI - dh;
        float r = dist / dh, limit = v0 * v0 / ((float)rally_surface_grip_permille(surf) * 0.001f * RALLY_G);
        printf("%s, 30 km/h, full lock: path radius %.1f m (tyre limit %.1f m)\n", surf ? "dirt" : "tarmac", r, limit);
        CHECK(r < limit * 1.06f);   /* the old flat 1150 gave 7.8 and 10.1 m */
        /* 2026-12-21 ("still a lot of understeer at lower speeds"): slow corners get extra side grip,
           rally-low-speed-grip-permille -- tighter than the bare tyre limit, dirt still wider than tarmac */
        CHECK(r < limit * 0.92f);   /* before it: 7.0 m tarmac, 9.3 m dirt; now 6.0 and 6.9 */
    }
    g_surface = 0;

    /* ==== THE CLUTCH (2026-12-20): a clutch driver can stall it ==== */
    g_surface = 0;
    {   /* a fresh clutch car sits in neutral, idling */
        BuggyState b; clutch_car(&b);
        for (int t = 0; t < 120; t++) cstep(&b, 0.0f, 0, 0, 0.0f);
        printf("clutch: neutral idle %.0f rpm, gear %d, stalled %d\n", b.rpm, b.gear, b.stalled);
        CHECK(b.gear == RALLY_GEAR_N && !b.stalled);
        CHECK(fabsf(b.rpm - (float)rally_idle_rpm()) < 250.0f);
        /* blipping the throttle in neutral revs it freely, and it falls back to idle */
        float peak = 0;
        for (int t = 0; t < 20; t++) { cstep(&b, 1.0f, 0, 0, 0.0f); if (b.rpm > peak) peak = b.rpm; }
        for (int t = 0; t < 200; t++) cstep(&b, 0.0f, 0, 0, 0.0f);
        printf("clutch: blip in neutral peaks %.0f rpm, settles %.0f\n", peak, b.rpm);
        CHECK(peak > 3500.0f && peak <= (float)rally_limiter_rpm() + 300.0f);
        CHECK(fabsf(b.rpm - (float)rally_idle_rpm()) < 250.0f && !b.stalled);
    }
    {   /* dump the clutch in first with no throttle: it stalls, and the car hardly moves */
        BuggyState b; clutch_car(&b); into_first(&b);
        CHECK(b.gear == 1 && !b.stalled);
        int died = -1;
        for (int t = 0; t < 120; t++) { cstep(&b, 0.0f, 0, 0, 0.0f); if (b.stalled && died < 0) died = t; }
        printf("clutch: dumped at idle -> stalled after %d ticks, moved %.2f units\n", died, -b.z);
        CHECK(died >= 0 && died < 60);
        CHECK(-b.z < 3.0f);
        /* dead: no throttle does anything */
        float z0 = b.z;
        for (int t = 0; t < 60; t++) cstep(&b, 1.0f, 0, 0, 0.0f);
        CHECK(b.stalled && fabsf(b.z - z0) < 0.5f);
        /* the starter: clutch in and hold it -- it fires after rally-crank-ticks */
        int fired = -1;
        for (int t = 0; t < 120; t++) { cstep(&b, 0.0f, 0, 0, 1.0f); if (!b.stalled && fired < 0) fired = t; }
        printf("clutch: starter fired after %d ticks (rule %d)\n", fired, rally_crank_ticks());
        CHECK(fired >= rally_crank_ticks() - 12 && fired <= rally_crank_ticks() + 12);
        CHECK(fabsf(b.rpm - (float)rally_idle_rpm()) < 250.0f);
    }
    {   /* a proper launch: revs up, let it out -- no stall, and it is quick */
        BuggyState b; clutch_car(&b); into_first(&b);
        for (int t = 0; t < 40; t++) cstep(&b, 0.55f, 0, 0, 1.0f);
        float launch_rpm = b.rpm;
        int t100 = -1, stalled = 0, gear = 1;
        for (int t = 0; t < 1500; t++) {
            /* clutchless upshifts on the sequential box at 7000 */
            int up = b.clutch_locked && b.rpm > 7000.0f && b.shift_ticks == 0 && b.gear < 5;
            cstep(&b, t < 30 ? 0.8f : 1.0f, up, 0, 0.0f);
            if (b.stalled) stalled = 1;
            if (b.gear > gear) gear = b.gear;
            if (rally_speed_kmh(&b, DT) >= 100.0f) { t100 = t; break; }
        }
        printf("clutch: launch from %.0f rpm -> 100 km/h in %.2f s (gear %d), stalled %d\n", launch_rpm, t100 * DT, gear, stalled);
        CHECK(launch_rpm > 2500.0f);
        CHECK(!stalled && t100 > 0 && t100 * DT < 8.0f);
    }
    {   /* a slow, careful release at idle creeps away in first without stalling */
        BuggyState b; clutch_car(&b); into_first(&b);
        int stalled = 0;
        /* ease it to just past the bite, hold it there while the car gets rolling, then let it out */
        for (int t = 0; t < 60; t++) { cstep(&b, 0.0f, 0, 0, 1.0f - 0.44f * t / 60.0f); if (b.stalled) stalled = 1; }
        for (int t = 0; t < 150; t++) { cstep(&b, 0.0f, 0, 0, 0.56f); if (b.stalled) stalled = 1; }
        for (int t = 0; t < 60; t++) { cstep(&b, 0.0f, 0, 0, 0.56f - 0.56f * t / 60.0f); if (b.stalled) stalled = 1; }
        for (int t = 0; t < 120; t++) { cstep(&b, 0.0f, 0, 0, 0.0f); if (b.stalled) stalled = 1; }
        printf("clutch: slow release at idle -> %.1f km/h, %.0f rpm, stalled %d\n", rally_speed_kmh(&b, DT), b.rpm, stalled);
        CHECK(!stalled && rally_speed_kmh(&b, DT) > 3.0f);
    }
    {   /* engine braking: off the throttle in gear slows the car harder than coasting with the clutch in, and harder
           still a gear lower; stopping in gear without the clutch stalls it, with the clutch in it idles */
        float lost[3];
        for (int k = 0; k < 3; k++) {
            BuggyState b; clutch_car(&b); into_first(&b);
            for (int t = 0; t < 40; t++) cstep(&b, 0.6f, 0, 0, 1.0f);
            for (int t = 0; t < 2000 && rally_speed_kmh(&b, DT) < 82.0f; t++) {
                int up = b.rpm > 6000.0f && b.shift_ticks == 0 && b.gear < 3;
                cstep(&b, 1.0f, up, 0, 0.0f);
            }
            CHECK(b.gear == 3);
            if (k == 2) { cstep(&b, 0.0f, 0, 1, 1.0f); for (int t = 0; t < 20; t++) cstep(&b, 0.0f, 0, 0, t < 6 ? 1.0f : 0.0f); }
            float v0 = rally_speed_kmh(&b, DT);
            float peak = 0;
            for (int t = 0; t < 125; t++) { cstep(&b, 0.0f, 0, 0, k == 0 ? 1.0f : 0.0f); if (b.rpm > peak) peak = b.rpm; }
            lost[k] = v0 - rally_speed_kmh(&b, DT);
            printf("clutch: 2 s off the throttle from %.0f km/h %s: -%.1f km/h (gear %d, peak %.0f rpm)\n", v0,
                   k == 0 ? "clutch in" : k == 1 ? "in 3rd" : "down to 2nd", lost[k], b.gear, peak);
            if (k == 2) CHECK(b.gear == 2 && !b.stalled);
        }
        CHECK(lost[1] > lost[0] * 1.3f);
        CHECK(lost[2] > lost[1] * 1.2f);
    }
    {   /* braking to a stop in gear: without the clutch it dies, with it it idles */
        for (int k = 0; k < 2; k++) {
            BuggyState b; clutch_car(&b); into_first(&b);
            for (int t = 0; t < 40; t++) cstep(&b, 0.6f, 0, 0, 1.0f);
            for (int t = 0; t < 120; t++) cstep(&b, 1.0f, 0, 0, 0.0f);
            for (int t = 0; t < 300; t++) cstep(&b, -1.0f, 0, 0, (k == 1 && rally_speed_kmh(&b, DT) < 25.0f) ? 1.0f : 0.0f);
            printf("clutch: braked to a stop %s: stalled %d, %.0f rpm\n", k ? "clutch in" : "in gear", b.stalled, b.rpm);
            CHECK(rally_speed_kmh(&b, DT) < 1.0f);
            CHECK(b.stalled == (k == 0));
        }
    }
    {   /* a bump start: dead in second at 30 km/h, clutch in, let it out -- it fires */
        BuggyState b; clutch_car(&b); into_first(&b);
        for (int t = 0; t < 40; t++) cstep(&b, 0.6f, 0, 0, 1.0f);
        for (int t = 0; t < 60; t++) cstep(&b, 1.0f, 0, 0, 0.0f);
        cstep(&b, 1.0f, 1, 0, 0.0f);
        for (int t = 0; t < 20; t++) cstep(&b, 1.0f, 0, 0, 0.0f);
        CHECK(b.gear == 2);
        b.stalled = 1; b.crank_ticks = 0;                       /* kill it (as if it had stalled) */
        for (int t = 0; t < 10; t++) cstep(&b, 0.0f, 0, 0, 1.0f);
        int fired = 0;
        for (int t = 0; t < 40; t++) { cstep(&b, 0.0f, 0, 0, 0.0f); if (!b.stalled) { fired = 1; break; } }
        printf("clutch: bump start at %.0f km/h in 2nd: fired %d (%.0f rpm)\n", rally_speed_kmh(&b, DT), fired, b.rpm);
        CHECK(fired);
    }
    {   /* R - N - 1: down from first goes to neutral, then reverse (at a standstill), which backs the car up */
        BuggyState b; clutch_car(&b); into_first(&b);
        cstep(&b, 0.0f, 0, 1, 1.0f); cstep(&b, 0.0f, 0, 0, 1.0f);
        CHECK(b.gear == RALLY_GEAR_N);
        cstep(&b, 0.0f, 0, 1, 1.0f); cstep(&b, 0.0f, 0, 0, 1.0f);
        CHECK(b.gear == 0);
        for (int t = 0; t < 30; t++) cstep(&b, -0.5f, 0, 0, 1.0f);
        for (int t = 0; t < 150; t++) cstep(&b, -0.6f, 0, 0, 0.0f);
        CHECK(rally_forward_ms(&b, DT) < -1.0f && !b.stalled);
    }
    {   /* a clutch car is just as deterministic */
        BuggyState a, c; clutch_car(&a); clutch_car(&c); g_surface = 1;
        for (int t = 0; t < 2000; t++) {
            float f = (t % 400) < 300 ? 1.0f : -0.7f, cl = (t % 400) < 40 ? 1.0f : 0.0f;
            int up = (t % 400) == 20, dn = (t % 400) == 380;
            cstep(&a, f, up, dn, cl); cstep(&c, f, up, dn, cl);
        }
        CHECK(memcmp(&a, &c, sizeof a) == 0);
    }

    if (g_fail) { printf("rally_car_test: %d FAILED\n", g_fail); return 1; }
    printf("rally_car_test OK\n");
    return 0;
}
