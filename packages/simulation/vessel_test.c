/* vessel_test.c -- the boat's physics slice, headless (SP-ARCH-VES-001 §5, build step 2).
 *
 * No SDL, no GL, no sockets. It pins:
 *   0  the structure: pool and wire sizes, the probe limit, the PARENA rules equal the built-in defaults, a reset pool
 *      has no stale helm, and a NetVessel round trip is within its quantization;
 *   1  a skiff dropped into calm water settles at a draft where buoyancy carries her weight, stops moving, and sits
 *      LOWER when she is heavier (the sign-error catcher);
 *   2  full throttle accelerates her, she reaches a steady top speed the drag curve sets, and she rides higher at
 *      speed (planing lift reaches the probes); a stopped hull with full rudder does not pivot;
 *   4  two identical hulls given identical inputs for 1000 ticks of tempest are bit-for-bit identical (memcmp), at
 *      both substep branches, and stay finite and inside their attitude limits.
 *   3  under constant throttle and rudder she settles into a CIRCLE: the radius holds within 10%, and one full turn
 *      brings her back within 2 m of where it started (a spiral would mean the rudder is not proportional to flow);
 *   +  a keel driven onto a rising bottom grounds, stops, and does not climb the beach; half thrust astern backs her
 *      off; a scene's moorings float level, and a scene with no sea is not simulated.
 * Test 5 (boarding) arrives with vessel_interact.h (build step 4).
 *
 * make test-vessel
 */
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "vessel_rules_host.h"

static int g_fail = 0, g_pass = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); g_fail++; } else g_pass++; } while (0)

#define DT VESSEL_TICK_DT

static float speed_of(const VesselState *v) { return sqrtf(v->vel[0] * v->vel[0] + v->vel[1] * v->vel[1] + v->vel[2] * v->vel[2]); }

static int finite_state(const VesselState *v) {
    const float *f = v->pos;
    for (int i = 0; i < 3; i++) if (!isfinite(v->pos[i]) || !isfinite(v->vel[i]) || !isfinite(v->angvel[i])) return 0;
    for (int i = 0; i < 4; i++) if (!isfinite(v->q[i])) return 0;
    (void)f;
    return 1;
}

/* Run n ticks of one hull from tick t0; returns the tick after. */
static int run(VesselState *v, int t0, int n) {
    const VesselArchetype *A = vessel_archetype(v->archetype);
    for (int i = 0; i < n; i++) vessel_tick_one(v, A, DT, (double)(t0 + i) * DT);
    return t0 + n;
}

/* ---- 0: structure ----------------------------------------------------------------------------------------------- */
static int heavy_mass(int a) { (void)a; return 1400; }
static int too_many_probes(int a) { (void)a; return VESSEL_MAX_PROBES + 1; }

static void test_structure(void) {
    CHECK(NET_VESSEL_MAX_ENTRIES == MAX_VESSELS);
    CHECK(sizeof(NetVessel) == 48);
    CHECK(sizeof(NetVesselInput) == 20);
    CHECK(VESSEL_MAX_PROBES == OCEAN_MAX_PROBES);

    /* the PARENA table and the built-in defaults agree, value for value, for every hull, probe and flow */
    const VesselRules *p = &g_vessel_rules_parena, *d = &g_vessel_rules_default;
    CHECK(p->archetype_count() == d->archetype_count());
    for (int a = 0; a < d->archetype_count(); a++) {
        CHECK(p->mass_kg(a) == d->mass_kg(a)); CHECK(p->hull_height_mm(a) == d->hull_height_mm(a));
        CHECK(p->beam_mm(a) == d->beam_mm(a)); CHECK(p->length_mm(a) == d->length_mm(a)); CHECK(p->hull_hp(a) == d->hull_hp(a));
        CHECK(p->probe_count(a) == d->probe_count(a)); CHECK(p->probe_count(a) <= OCEAN_MAX_PROBES);
        for (int i = 0; i < p->probe_count(a); i++) {
            CHECK(p->probe_fwd_mm(a, i) == d->probe_fwd_mm(a, i)); CHECK(p->probe_right_mm(a, i) == d->probe_right_mm(a, i));
            CHECK(p->probe_area_cm2(a, i) == d->probe_area_cm2(a, i));
        }
        CHECK(p->max_speed_cm_s(a) == d->max_speed_cm_s(a)); CHECK(p->thrust_n(a) == d->thrust_n(a));
        CHECK(p->rudder_torque_nm(a) == d->rudder_torque_nm(a)); CHECK(p->keel_grip_permille(a) == d->keel_grip_permille(a));
        CHECK(p->planing_scale_permille(a) == d->planing_scale_permille(a));
        CHECK(p->max_pitch_cdeg(a) == d->max_pitch_cdeg(a)); CHECK(p->max_roll_cdeg(a) == d->max_roll_cdeg(a));
        CHECK(p->angular_damp_permille(a) == d->angular_damp_permille(a));
        CHECK(p->capsize_hold_ticks(a) == d->capsize_hold_ticks(a)); CHECK(p->capsize_recover_ticks(a) == d->capsize_recover_ticks(a));
        CHECK(p->substep_threshold_cm_s(a) == d->substep_threshold_cm_s(a));
    }
    int auth_ok = 1;
    for (int f = -50; f <= 600; f += 5) auth_ok &= p->rudder_authority_permille(f) == d->rudder_authority_permille(f);
    CHECK(auth_ok);
    CHECK(p->rudder_authority_permille(0) == 0);           /* a stopped hull cannot pivot, by construction */
    CHECK(p->throttle_rate_permille() == d->throttle_rate_permille()); CHECK(p->rudder_rate_permille() == d->rudder_rate_permille());
    CHECK(p->rudder_centre_permille() == d->rudder_centre_permille());
    CHECK(p->disconnect_throttle_decay_permille() == d->disconnect_throttle_decay_permille());
    CHECK(p->disconnect_throttle_decay_permille() >= 500);  /* full throttle reaches 0 within 2 s of the helm leaving */
    CHECK(p->mount_reach_mm() == d->mount_reach_mm()); CHECK(p->dismount_clearance_mm() == d->dismount_clearance_mm());
    CHECK(p->deck_max() == d->deck_max());
    int scenes_ok = 1;
    for (int sc = 0; sc < 16; sc++) {
        scenes_ok &= p->scene_sea_state(sc) == d->scene_sea_state(sc) && p->moored_count(sc) == d->moored_count(sc);
        for (int i = 0; i < p->moored_count(sc); i++)
            scenes_ok &= p->moored_x_mm(sc, i) == d->moored_x_mm(sc, i) && p->moored_z_mm(sc, i) == d->moored_z_mm(sc, i)
                      && p->moored_yaw_cdeg(sc, i) == d->moored_yaw_cdeg(sc, i);
    }
    CHECK(scenes_ok);
    CHECK(p->scene_sea_state(SCENE_POO_POO_ISLAND) >= 0 && p->scene_sea_state(SCENE_CITY) == -1);
    CHECK(p->beached_grip_permille(0) == d->beached_grip_permille(0));
    CHECK(p->anchor_rode_mm(0) == d->anchor_rode_mm(0) && p->anchor_spring_n_per_m(0) == d->anchor_spring_n_per_m(0));
    CHECK(p->anchor_damp_ns_per_m(0) == d->anchor_damp_ns_per_m(0) && p->anchor_drop_speed_cm_s(0) == d->anchor_drop_speed_cm_s(0));

    /* install refuses a table that would read past the probe array, and keeps the old one */
    CHECK(vessel_rules_install() == 0);
    VesselRules bad = g_vessel_rules_parena;
    bad.probe_count = too_many_probes;
    CHECK(vessel_set_rules(&bad) == -1);
    CHECK(vessel_archetype(VESSEL_ARCH_SKIFF)->probe_count == 4);
    CHECK(vessel_archetype(VESSEL_ARCH_MAX) == 0);

    /* a reset pool: everything zero, every helm empty, ids = slots */
    g_vessels[3].helm_player_id = 7; g_vessels[3].active = 1;
    vessel_pool_reset();
    int clean = 1;
    for (int i = 0; i < MAX_VESSELS; i++) clean &= !g_vessels[i].active && g_vessels[i].helm_player_id == -1 && g_vessels[i].id == i;
    CHECK(clean);

    /* the wire: pack then unpack stays within the quantization (spec §4.6) */
    VesselState v, back;
    memset(&v, 0, sizeof v); memset(&back, 0, sizeof back);
    v.id = 5; v.scene_id = 9; v.archetype = 0; v.flags = VESSEL_FLAG_ACTIVE | VESSEL_FLAG_HELMED; v.active = 1;
    v.helm_player_id = 3; v.sea = 2; v.health = 377; v.throttle = 0.61f; v.rudder = -0.33f;
    v.pos[0] = 1234.5678f; v.pos[1] = -0.4321f; v.pos[2] = -987.0004f;
    v.vel[0] = 3.217f; v.vel[1] = -0.054f; v.vel[2] = -7.789f;
    v.angvel[0] = 0.123f; v.angvel[1] = -0.456f; v.angvel[2] = 0.009f;
    v.yaw_deg = -123.456f; v.pitch_deg = 7.891f; v.roll_deg = -21.004f;
    vessel_q_from_ypr(v.yaw_deg, v.pitch_deg, v.roll_deg, v.q);
    NetVessel nv;
    net_vessel_pack(&v, &nv);
    net_vessel_unpack(&nv, &back);
    CHECK(back.id == 5 && back.scene_id == 9 && back.helm_player_id == 3 && back.sea == 2 && back.health == 377 && back.active);
    for (int k = 0; k < 3; k++) {
        CHECK(fabsf(back.pos[k] - v.pos[k]) <= 0.0005f + fabsf(v.pos[k]) * 1e-6f);
        CHECK(fabsf(back.vel[k] - v.vel[k]) <= 0.005f);
        CHECK(fabsf(back.angvel[k] - v.angvel[k]) <= 0.005f);
    }
    CHECK(fabsf(back.yaw_deg - v.yaw_deg) <= 0.005f && fabsf(back.pitch_deg - v.pitch_deg) <= 0.005f && fabsf(back.roll_deg - v.roll_deg) <= 0.005f);
    CHECK(fabsf(back.throttle - 0.61f) <= 0.005f && fabsf(back.rudder + 0.33f) <= 0.005f);
    /* the attitude rebuilt from the wire reads back as the same yaw/pitch/roll */
    float b[3][3], y, pt, r;
    vessel_basis(back.q, b);
    vessel_attitude(b, &y, &pt, &r);
    CHECK(fabsf(y - back.yaw_deg) < 0.01f && fabsf(pt - back.pitch_deg) < 0.01f && fabsf(r - back.roll_deg) < 0.01f);
    /* and the frame convention holds: identity faces +Z, starboard is +X */
    float id[4] = {0, 0, 0, 1}, fwd[3] = {0, 0, 1}, out[3];
    vessel_rotate(id, fwd, out);
    CHECK(out[2] == 1.0f);
    float q90[4];
    vessel_q_from_ypr(90.0f, 0.0f, 0.0f, q90);
    vessel_rotate(q90, fwd, out);
    CHECK(fabsf(out[0] - 1.0f) < 1e-6f && fabsf(out[2]) < 1e-6f);   /* yaw +90 = bow to starboard (+X) */
}

/* ---- 1: equilibrium draft in calm water ------------------------------------------------------------------------- */
static float settle_draft(float *out_y, float *out_imbalance, float *out_vy, float *out_creep) {
    vessel_pool_reset();
    int i = vessel_spawn(VESSEL_ARCH_SKIFF, 0, 0.0f, 5.0f, 0.0f, 0.0f, OCEAN_SEA_CALM);
    VesselState *v = &g_vessels[i];
    const VesselArchetype *A = vessel_archetype(v->archetype);
    int t = run(v, 0, 800);
    float y800 = v->pos[1];
    t = run(v, t, 100);
    VesselWater W;
    vessel_water(v, A, (double)t * DT, &W);
    float weight = A->mass_kg * OCEAN_GRAVITY_MPS2;
    *out_y = v->pos[1];
    *out_imbalance = fabsf(W.force[1] - weight) / weight;
    *out_vy = fabsf(v->vel[1]);
    *out_creep = fabsf(v->pos[1] - y800);
    return A->mass_kg;
}

static float g_rest_y;   /* test 2 compares the planing height against this */

static void test_draft(void) {
    float y, imb, vy, creep;
    vessel_rules_install();
    settle_draft(&y, &imb, &vy, &creep);
    printf("  draft: rest y %.4f m (keel %.3f m under), lift/weight off by %.4f, |vy| %.5f, creep %.5f m\n",
           y, 0.35f - y, imb, vy, creep);
    CHECK(imb < 0.02f);
    CHECK(vy < 0.02f);
    CHECK(creep < 0.01f);
    CHECK(y < 5.0f && y > -0.35f);                 /* it fell, and it floats (centre above the water) */
    g_rest_y = y;

    VesselRules heavy = g_vessel_rules_parena;
    heavy.mass_kg = heavy_mass;
    CHECK(vessel_set_rules(&heavy) == 0);
    float y2;
    settle_draft(&y2, &imb, &vy, &creep);
    printf("  draft: doubled mass sits at %.4f m\n", y2);
    CHECK(y2 < y - 0.05f);                          /* heavier sits lower: monotonic, catches a buoyancy sign error */
    CHECK(imb < 0.02f);
    vessel_rules_install();
}

/* ---- 2: straight-line acceleration to steady-state planing ------------------------------------------------------- */
static void test_planing(void) {
    vessel_rules_install();
    vessel_pool_reset();
    int i = vessel_spawn(VESSEL_ARCH_SKIFF, 0, 0.0f, 0.0f, 0.0f, 0.0f, OCEAN_SEA_CALM);
    VesselState *v = &g_vessels[i];
    int t = run(v, 0, 900);                          /* settle first, unmanned */

    /* a stopped hull with the wheel hard over does not turn: no flow, no authority. Compared against the same hull
     * with the wheel centred, so the check is exact: the wheel changes nothing, not "turns less than some epsilon"
     * (the probes' own torque sum carries ~1e-6 rad/s of float noise either way). */
    v->helm_player_id = 0; v->throttle_cmd = 0.0f;
    VesselState still = *v;
    v->rudder_cmd = 1.0f;
    still.rudder_cmd = 0.0f;
    run(&still, t, 60);
    t = run(v, t, 60);
    printf("  zero-speed rudder: flow %.4f cm/s, wheel %.2f, yaw rate %.3g vs %.3g rad/s with the wheel centred\n",
           v->flow_cm_s, v->rudder, v->angvel[1], still.angvel[1]);
    CHECK(v->rudder > 0.99f);                        /* the wheel is over ... */
    CHECK(fabsf(v->flow_cm_s) <= 20.0f);
    CHECK(v->angvel[1] == still.angvel[1] && v->yaw_deg == still.yaw_deg &&
          memcmp(v->pos, still.pos, sizeof v->pos) == 0 && memcmp(v->q, still.q, sizeof v->q) == 0);  /* ... and it changes nothing */
    v->rudder_cmd = 0.0f;
    t = run(v, t, 120);

    v->throttle_cmd = 1.0f;
    float speeds[1201];
    speeds[0] = speed_of(v);
    int increasing = 1;
    float ymax = -1e9f, ysum = 0.0f;
    for (int k = 1; k <= 1200; k++) {
        t = run(v, t, 1);
        speeds[k] = speed_of(v);
        if (k <= 100 && !(speeds[k] > speeds[k - 1])) increasing = 0;
        if (k > 1000) { ysum += v->pos[1]; if (v->pos[1] > ymax) ymax = v->pos[1]; }
    }
    float vf = speeds[1200], yrun = ysum / 200.0f;
    printf("  planing: top speed %.3f m/s (%.1f km/h), flow %.0f cm/s, v(600) %.3f, ride height %.4f m vs rest %.4f m, x drift %.4f m\n",
           vf, vf * 3.6f, v->flow_cm_s, speeds[600], yrun, g_rest_y, v->pos[0]);
    CHECK(increasing);
    CHECK(speeds[600] > 0.9f * vf);
    CHECK(fabsf(speeds[1200] - speeds[1100]) < 0.005f * vf);
    CHECK(vf < (float)vessel_max_speed_cm_s(0) / 100.0f);   /* the drag curve caps her, not the hard clamp */
    CHECK(yrun > g_rest_y + 0.05f);                          /* planing lift reached the probes */
    CHECK(v->pos[2] > 50.0f && fabsf(v->pos[0]) < 0.01f);    /* straight ahead along +Z */
    CHECK(finite_state(v));

    /* the helm walks away: throttle reaches zero within 2 s, rudder centred, still afloat */
    v->helm_player_id = -1;
    t = run(v, t, 125);
    CHECK(v->throttle == 0.0f && v->rudder == 0.0f);
    CHECK(!(v->flags & VESSEL_FLAG_HELMED));
    t = run(v, t, 900);
    CHECK(speed_of(v) < 0.1f && v->pos[1] > -0.35f);
}

/* ---- 4: bitwise determinism in a tempest -------------------------------------------------------------------------- */
static void script(VesselState *v, int k) {
    v->throttle_cmd = (k / 150) % 2 ? 1.0f : 0.4f;
    v->rudder_cmd = (k / 90) % 3 == 0 ? 0.0f : ((k / 90) % 3 == 1 ? 0.7f : -0.5f);
}

static void determinism(int sea, int helmed, int *out_substepped) {
    VesselState a[2], b[2];                  /* the second element of each is a tripwire that must stay untouched */
    memset(a, 0, sizeof a); memset(b, 0, sizeof b);
    vessel_pool_reset();
    int i = vessel_spawn(VESSEL_ARCH_SKIFF, 0, 10.0f, 0.0f, -4.0f, 30.0f, sea);
    a[0] = g_vessels[i]; b[0] = g_vessels[i];
    a[0].helm_player_id = b[0].helm_player_id = helmed ? 0 : -1;
    const VesselArchetype *A = vessel_archetype(VESSEL_ARCH_SKIFF);
    int max_sub = 1, in_limits = 1;
    for (int k = 0; k < 1000; k++) {
        script(&a[0], k); script(&b[0], k);
        int sub = (a[0].sea >= OCEAN_SEA_STORM || fabsf(a[0].flow_cm_s) > (float)A->substep_cm_s) ? 2 : 1;
        if (sub > max_sub) max_sub = sub;
        vessel_tick_one(&a[0], A, DT, (double)k * DT);
        vessel_tick_one(&b[0], A, DT, (double)k * DT);
        if (fabsf(a[0].pitch_deg) > A->max_pitch_deg + 1e-3f || fabsf(a[0].roll_deg) > A->max_roll_deg + 1e-3f) in_limits = 0;
    }
    CHECK(memcmp(&a[0], &b[0], sizeof a[0]) == 0);
    CHECK(memcmp(&a[1], &b[1], sizeof a[1]) == 0);
    CHECK(finite_state(&a[0]));
    CHECK(in_limits);
    CHECK(fabsf(a[0].pos[0] - 10.0f) + fabsf(a[0].pos[2] + 4.0f) > 1.0f);   /* it actually went somewhere */
    *out_substepped = max_sub;
    printf("  determinism: sea %d, %s, substeps up to %d, end (%.2f, %.2f, %.2f) yaw %.1f pitch %.1f roll %.1f%s\n",
           sea, helmed ? "helmed" : "adrift", max_sub, a[0].pos[0], a[0].pos[1], a[0].pos[2],
           a[0].yaw_deg, a[0].pitch_deg, a[0].roll_deg, (a[0].flags & VESSEL_FLAG_CAPSIZED) ? " CAPSIZED" : "");
}

static void test_determinism(void) {
    vessel_rules_install();
    int sub;
    determinism(OCEAN_SEA_TEMPEST, 1, &sub);
    CHECK(sub == 2);                                 /* the storm branch */
    determinism(OCEAN_SEA_SWELL, 1, &sub);
    CHECK(sub == 1);                                 /* the one-step branch: a swell, under the flow threshold */
    determinism(OCEAN_SEA_TEMPEST, 0, &sub);         /* adrift in a tempest: the waves alone move her */
}

/* ---- 3: a circle under constant rudder + throttle ------------------------------------------------------------- */
static void test_turning_circle(void) {
    vessel_rules_install();
    vessel_set_ground(0);
    vessel_pool_reset();
    int i = vessel_spawn(VESSEL_ARCH_SKIFF, 0, 0.0f, 0.0f, 0.0f, 0.0f, OCEAN_SEA_CALM);
    VesselState *v = &g_vessels[i];
    int t = run(v, 0, 900);
    v->helm_player_id = 0; v->throttle_cmd = 0.8f; v->rudder_cmd = 0.5f;
    t = run(v, t, 600);                                  /* up to speed and into the turn */
    float x0 = v->pos[0], z0 = v->pos[2], prev = v->yaw_deg, turned = 0.0f;
    float rmin = 1e9f, rmax = 0.0f, closest_after_half = 1e9f;
    int ticks = 0;
    while (turned < 360.0f && ticks < 1800) {
        t = run(v, t, 1);
        ticks++;
        float d = v->yaw_deg - prev;
        if (d > 180.0f) d -= 360.0f;
        if (d < -180.0f) d += 360.0f;
        turned += d;
        prev = v->yaw_deg;
        if (ticks % 30 == 0) {
            float r = speed_of(v) / fabsf(v->angvel[1]);
            if (r < rmin) rmin = r;
            if (r > rmax) rmax = r;
        }
        if (turned > 180.0f) {
            float dx = v->pos[0] - x0, dz = v->pos[2] - z0, dist = sqrtf(dx * dx + dz * dz);
            if (dist < closest_after_half) closest_after_half = dist;
        }
    }
    printf("  turning circle: 360 deg in %d ticks (%.1f s), radius %.2f..%.2f m at %.2f m/s, closes within %.2f m\n",
           ticks, ticks * DT, rmin, rmax, speed_of(v), closest_after_half);
    CHECK(turned >= 360.0f);                               /* to starboard: +rudder turns the bow toward +X */
    CHECK(rmax <= rmin * 1.2f);                            /* within +-10% of the middle */
    CHECK(closest_after_half < 2.0f);                      /* a circle, not a spiral */
    CHECK(finite_state(v));
}

/* ---- the bottom, moorings, scenes without water ------------------------------------------------------------------ */
static float beach(int scene, float x, float z) { (void)scene; (void)x; return z < 30.0f ? -10.0f : -10.0f + (z - 30.0f) * 0.25f; }

static void test_beaching_and_moorings(void) {
    vessel_rules_install();
    vessel_set_ground(beach);                              /* 10 m deep, then a 1:4 beach rising from z = 30 */
    vessel_pool_reset();
    int i = vessel_spawn(VESSEL_ARCH_SKIFF, 0, 0.0f, 0.0f, 0.0f, 0.0f, OCEAN_SEA_CALM);
    VesselState *v = &g_vessels[i];
    int t = run(v, 0, 300);
    CHECK(!(v->flags & VESSEL_FLAG_GROUNDED));             /* floating in deep water touches nothing */
    v->helm_player_id = 0; v->throttle_cmd = 1.0f;
    int grounded_at = -1;
    for (int k = 0; k < 1500; k++) { t = run(v, t, 1); if (grounded_at < 0 && (v->flags & VESSEL_FLAG_GROUNDED)) grounded_at = k; }
    printf("  beaching: grounded after %d ticks at z %.2f, y %.2f, speed %.3f m/s\n", grounded_at, v->pos[2], v->pos[1], speed_of(v));
    CHECK(grounded_at > 0);
    CHECK(v->flags & VESSEL_FLAG_GROUNDED);
    CHECK(v->pos[2] < 80.0f);                              /* she does not drive up the beach (the ground is 2.5 m up by z = 80) */
    CHECK(speed_of(v) < 1.0f);
    v->throttle_cmd = -1.0f;                               /* astern, at half thrust while aground */
    t = run(v, t, 900);
    printf("  beaching: astern for 14 s -> z %.2f, %s\n", v->pos[2], (v->flags & VESSEL_FLAG_GROUNDED) ? "still aground" : "afloat");
    CHECK(!(v->flags & VESSEL_FLAG_GROUNDED));
    vessel_set_ground(0);

    /* moorings: the island's skiffs float level where the rules put them; the city has no sea */
    vessel_pool_reset();
    CHECK(vessel_moor_scene(SCENE_CITY) == 0);
    int n = vessel_moor_scene(SCENE_POO_POO_ISLAND);
    CHECK(n == vessel_moored_count(SCENE_POO_POO_ISLAND) && n > 0);
    for (int k = 0; k < 600; k++) vessel_tick_scene(SCENE_POO_POO_ISLAND, DT, (double)k * DT);
    int level = 1, apart = 1;
    for (int a = 0; a < n; a++) {
        level &= fabsf(g_vessels[a].pitch_deg) < 10.0f && fabsf(g_vessels[a].roll_deg) < 10.0f && g_vessels[a].pos[1] > -1.0f && g_vessels[a].pos[1] < 1.0f;
        level &= fabsf(g_vessels[a].yaw_deg - (float)vessel_moored_yaw_cdeg(SCENE_POO_POO_ISLAND, a) / 100.0f) < 5.0f;
        for (int b = a + 1; b < n; b++) {
            float dx = g_vessels[a].pos[0] - g_vessels[b].pos[0], dz = g_vessels[a].pos[2] - g_vessels[b].pos[2];
            apart &= sqrtf(dx * dx + dz * dz) > 8.0f;
        }
    }
    CHECK(level);
    CHECK(apart);
    CHECK(g_vessels[0].sea == vessel_scene_sea_state(SCENE_POO_POO_ISLAND));
    /* the anchor: unattended for twenty minutes of swell, a moored skiff stays on her rode (unanchored, the swell
     * carries one ~37 m an hour) */
    for (int k = 600; k < 75000; k++) vessel_tick_scene(SCENE_POO_POO_ISLAND, DT, (double)k * DT);
    float worst = 0.0f;
    for (int a2 = 0; a2 < n; a2++) {
        float dx = g_vessels[a2].pos[0] - g_vessels[a2].anchor[0], dz = g_vessels[a2].pos[2] - g_vessels[a2].anchor[1];
        float d = sqrtf(dx * dx + dz * dz);
        if (d > worst) worst = d;
        CHECK(g_vessels[a2].flags & VESSEL_FLAG_ANCHORED);
    }
    printf("  anchor: after 20 min of swell the farthest skiff is %.2f m from her anchor (rode %.1f m)\n", worst,
           (float)vessel_anchor_rode_mm(0) / 1000.0f);
    CHECK(worst < (float)vessel_anchor_rode_mm(0) / 1000.0f + 0.5f);
    /* a helm weighs it and can motor away; left alone and at rest, she drops it where she lies */
    VesselState *m = &g_vessels[0];
    m->helm_player_id = 0; m->throttle_cmd = 1.0f;
    for (int k = 0; k < 625; k++) vessel_tick_scene(SCENE_POO_POO_ISLAND, DT, (double)(75000 + k) * DT);
    float gone = sqrtf((m->pos[0] - m->anchor[0]) * (m->pos[0] - m->anchor[0]) + (m->pos[2] - m->anchor[1]) * (m->pos[2] - m->anchor[1]));
    CHECK(!(m->flags & VESSEL_FLAG_ANCHORED) && gone > 20.0f);
    m->helm_player_id = -1;
    for (int k = 0; k < 1500; k++) vessel_tick_scene(SCENE_POO_POO_ISLAND, DT, (double)(76000 + k) * DT);
    float here = sqrtf((m->pos[0] - m->anchor[0]) * (m->pos[0] - m->anchor[0]) + (m->pos[2] - m->anchor[1]) * (m->pos[2] - m->anchor[1]));
    printf("  anchor: weighed, motored %.1f m off, abandoned -> anchored again %.2f m from where she dropped it\n", gone, here);
    CHECK((m->flags & VESSEL_FLAG_ANCHORED) && here < 3.5f);

    int c = vessel_spawn(VESSEL_ARCH_SKIFF, SCENE_CITY, 5.0f, 3.0f, 5.0f, 0.0f, 0);
    VesselState before = g_vessels[c];
    vessel_tick_scene(SCENE_CITY, DT, 0.0);
    CHECK(memcmp(&before, &g_vessels[c], sizeof before) == 0);   /* no sea there: not simulated, not moved */
}

int main(void) {
    test_structure();
    test_draft();
    test_planing();
    test_turning_circle();
    test_determinism();
    test_beaching_and_moorings();
    printf("vessel: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
