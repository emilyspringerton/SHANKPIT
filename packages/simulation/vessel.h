#ifndef SHANKPIT_VESSEL_H
#define SHANKPIT_VESSEL_H

/* vessel.h -- a boat: a hull that floats on ocean.h's water, is pushed along the wave normal at each probe, steers by
 * a rudder that needs flow, and can capsize. SP-ARCH-VES-001 (docs/2026-12-09/SP-ARCH-VES-001_VESSEL_SPEC.md), step 2:
 * the physics slice, headless. Boarding/helm policy (vessel_interact.h), the server tick and the wire come after.
 *
 * Split, as usual: the DECISIONS (hull table, handling, limits) are PARENA's -- stdlib/shankpit/vessel_rules.prn,
 * emitted to vessel_rules.c and installed by vessel_rules_host.h. This header is the host: transforms, forces,
 * integration. With nothing installed it uses built-in defaults equal to the PARENA values, so a test that includes
 * only this header still runs (the airplane_flight.h precedent).
 *
 * Frame: world Y up. Hull-local x = right (starboard), y = up, z = forward. q (x,y,z,w) rotates hull-local into world;
 * the identity points the bow along world +Z. angvel is in the hull frame.
 *
 * Determinism (spec §2.5): one fixed dt, no clock reads, no allocation, substeps chosen from STATE, __builtin_sqrtf.
 * Compile the simulation path with -ffp-contract=off and never -ffast-math. vessel_pool_reset memsets the pool so the
 * padding is stable and memcmp on a VesselState is a real check. */

#include "protocol.h"
#include "ocean.h"

#define VESSEL_MAX_PROBES 8         /* must equal OCEAN_MAX_PROBES (asserted in vessel_test.c) */
#define VESSEL_ARCH_MAX   4         /* table capacity; the rules say how many exist (the skiff alone, for now) */
#define VESSEL_ARCH_SKIFF 0

#define VESSEL_WATER_KG_M3   1025.0f
#define VESSEL_HULL_BUOYANCY 0.408f /* ocean_vessel_forces' own buoyant-game-hull factor (ocean.h), kept equal */
#define VESSEL_ALT_CLAMP_M   50.0f
#define VESSEL_TICK_DT       0.016f /* = SHANKPIT_NET_FIXED_DT (net_sim.h): the tick the 0.98 vertical damping is per */  /* a hull thrown by a bad wave is clamped this far above the water: a clamp, not physics */

/* ---- the rules (PARENA, or the built-in defaults) ------------------------------------------------------------- */
typedef struct {
    int (*archetype_count)(void);
    int (*mass_kg)(int a);
    int (*hull_height_mm)(int a);
    int (*beam_mm)(int a);
    int (*length_mm)(int a);
    int (*hull_hp)(int a);
    int (*probe_count)(int a);
    int (*probe_fwd_mm)(int a, int i);
    int (*probe_right_mm)(int a, int i);
    int (*probe_area_cm2)(int a, int i);
    int (*max_speed_cm_s)(int a);
    int (*thrust_n)(int a);
    int (*rudder_torque_nm)(int a);
    int (*rudder_authority_permille)(int flow_cm_s);
    int (*keel_grip_permille)(int a);
    int (*throttle_rate_permille)(void);
    int (*rudder_rate_permille)(void);
    int (*rudder_centre_permille)(void);
    int (*planing_scale_permille)(int a);
    int (*max_pitch_cdeg)(int a);
    int (*max_roll_cdeg)(int a);
    int (*angular_damp_permille)(int a);
    int (*capsize_hold_ticks)(int a);
    int (*capsize_recover_ticks)(int a);
    int (*substep_threshold_cm_s)(int a);
    int (*disconnect_throttle_decay_permille)(void);
    int (*mount_reach_mm)(void);
    int (*dismount_clearance_mm)(void);
    int (*deck_max)(void);
    int (*scene_sea_state)(int scene);       /* -1 = no water in that scene */
    int (*moored_count)(int scene);
    int (*moored_x_mm)(int scene, int i);
    int (*moored_z_mm)(int scene, int i);
    int (*moored_yaw_cdeg)(int scene, int i);
    int (*beached_grip_permille)(int a);
    int (*anchor_rode_mm)(int a);
    int (*anchor_spring_n_per_m)(int a);
    int (*anchor_damp_ns_per_m)(int a);
    int (*anchor_drop_speed_cm_s)(int a);
} VesselRules;

/* Built-in defaults: the PARENA skiff, value for value. vessel_test.c checks the installed rules agree. */
static int vd_count(void) { return 1; }
static int vd_mass(int a) { (void)a; return 700; }
static int vd_hull_h(int a) { (void)a; return 700; }
static int vd_beam(int a) { (void)a; return 1800; }
static int vd_len(int a) { (void)a; return 4500; }
static int vd_hp(int a) { (void)a; return 400; }
static int vd_probes(int a) { (void)a; return 4; }
static int vd_probe_fwd(int a, int i) { (void)a; return i < 2 ? 1600 : -1600; }
static int vd_probe_right(int a, int i) { (void)a; return i % 2 == 0 ? 700 : -700; }
static int vd_probe_area(int a, int i) { (void)a; (void)i; return 20000; }
static int vd_max_speed(int a) { (void)a; return 1100; }
static int vd_thrust(int a) { (void)a; return 9000; }
static int vd_rudder_torque(int a) { (void)a; return 900; }
static int vd_rudder_auth(int flow) { return flow <= 20 ? 0 : flow >= 400 ? 900 : flow * 900 / 400; }
static int vd_keel_grip(int a) { (void)a; return 2500; }
static int vd_throttle_rate(void) { return 800; }
static int vd_rudder_rate(void) { return 2500; }
static int vd_rudder_centre(void) { return 1500; }
static int vd_planing(int a) { (void)a; return 1000; }
static int vd_max_pitch(int a) { (void)a; return 2500; }
static int vd_max_roll(int a) { (void)a; return 3500; }
static int vd_ang_damp(int a) { (void)a; return 2500; }
static int vd_capsize_hold(int a) { (void)a; return 90; }
static int vd_capsize_recover(int a) { (void)a; return 300; }
static int vd_substep(int a) { (void)a; return 900; }
static int vd_decay(void) { return 600; }
static int vd_reach(void) { return 5000; }
static int vd_clearance(void) { return 600; }
static int vd_deck_max(void) { return 4; }
static int vd_sea(int scene) { return scene == 6 ? 1 : -1; }
static int vd_moored(int scene) { return scene == 6 ? 3 : 0; }
static int vd_moored_x(int scene, int i) { (void)scene; return -735000 + i * -14000; }
static int vd_moored_z(int scene, int i) { (void)scene; return -395000 + i * 9000; }
static int vd_moored_yaw(int scene, int i) { (void)scene; (void)i; return -11800; }
static int vd_beached(int a) { (void)a; return 3000; }
static int vd_rode(int a) { (void)a; return 3000; }
static int vd_anchor_k(int a) { (void)a; return 2000; }
static int vd_anchor_c(int a) { (void)a; return 1600; }
static int vd_anchor_drop(int a) { (void)a; return 30; }

static const VesselRules g_vessel_rules_default = {
    vd_count, vd_mass, vd_hull_h, vd_beam, vd_len, vd_hp, vd_probes, vd_probe_fwd, vd_probe_right, vd_probe_area,
    vd_max_speed, vd_thrust, vd_rudder_torque, vd_rudder_auth, vd_keel_grip, vd_throttle_rate, vd_rudder_rate,
    vd_rudder_centre, vd_planing, vd_max_pitch, vd_max_roll, vd_ang_damp, vd_capsize_hold, vd_capsize_recover,
    vd_substep, vd_decay, vd_reach, vd_clearance, vd_deck_max,
    vd_sea, vd_moored, vd_moored_x, vd_moored_z, vd_moored_yaw, vd_beached,
    vd_rode, vd_anchor_k, vd_anchor_c, vd_anchor_drop,
};
static const VesselRules *g_vessel_rules = &g_vessel_rules_default;

/* ---- the archetype table, built ONCE from the rules ------------------------------------------------------------ */
typedef struct {
    float right, fwd;       /* hull-local metres from the centre of mass, at the keel */
    float area_m2;
} VesselProbe;

typedef struct {
    float mass_kg, hull_h, beam_m, len_m;
    float inertia;          /* mass x (len^2 + beam^2) / 12, floor 1: one scalar, the ocean.h shape */
    float max_speed_mps, thrust_n, rudder_torque_nm, keel_grip, planing_scale, ang_damp, beached_grip;
    float anchor_rode_m, anchor_k, anchor_c, anchor_drop_mps;
    float max_pitch_deg, max_roll_deg;
    int   hp, capsize_hold, capsize_recover, substep_cm_s;
    int   probe_count;
    VesselProbe probe[VESSEL_MAX_PROBES];
} VesselArchetype;

static VesselArchetype g_vessel_arch[VESSEL_ARCH_MAX];
static int g_vessel_arch_count = 0;

/* Builds the table from the current rules. Returns 0, or -1 if the rules ask for more hulls or probes than the host
 * can hold (the install refuses them rather than reading past an array). */
static inline int vessel_arch_build(void) {
    const VesselRules *r = g_vessel_rules;
    int n = r->archetype_count();
    if (n < 1 || n > VESSEL_ARCH_MAX) return -1;
    for (int a = 0; a < n; a++) {
        VesselArchetype *A = &g_vessel_arch[a];
        int pc = r->probe_count(a);
        if (pc < 1 || pc > VESSEL_MAX_PROBES || pc > OCEAN_MAX_PROBES) return -1;
        A->mass_kg = (float)r->mass_kg(a);
        A->hull_h = (float)r->hull_height_mm(a) / 1000.0f;
        A->beam_m = (float)r->beam_mm(a) / 1000.0f;
        A->len_m = (float)r->length_mm(a) / 1000.0f;
        A->inertia = A->mass_kg * (A->len_m * A->len_m + A->beam_m * A->beam_m) / 12.0f;
        if (A->inertia < 1.0f) A->inertia = 1.0f;
        A->max_speed_mps = (float)r->max_speed_cm_s(a) / 100.0f;
        A->thrust_n = (float)r->thrust_n(a);
        A->rudder_torque_nm = (float)r->rudder_torque_nm(a);
        A->keel_grip = (float)r->keel_grip_permille(a) / 1000.0f;
        A->planing_scale = (float)r->planing_scale_permille(a) / 1000.0f;
        A->ang_damp = (float)r->angular_damp_permille(a) / 1000.0f;
        A->beached_grip = (float)r->beached_grip_permille(a) / 1000.0f;
        A->anchor_rode_m = (float)r->anchor_rode_mm(a) / 1000.0f;
        A->anchor_k = (float)r->anchor_spring_n_per_m(a);
        A->anchor_c = (float)r->anchor_damp_ns_per_m(a);
        A->anchor_drop_mps = (float)r->anchor_drop_speed_cm_s(a) / 100.0f;
        A->max_pitch_deg = (float)r->max_pitch_cdeg(a) / 100.0f;
        A->max_roll_deg = (float)r->max_roll_cdeg(a) / 100.0f;
        A->hp = r->hull_hp(a);
        A->capsize_hold = r->capsize_hold_ticks(a);
        A->capsize_recover = r->capsize_recover_ticks(a);
        A->substep_cm_s = r->substep_threshold_cm_s(a);
        A->probe_count = pc;
        for (int i = 0; i < pc; i++) {
            A->probe[i].right = (float)r->probe_right_mm(a, i) / 1000.0f;
            A->probe[i].fwd = (float)r->probe_fwd_mm(a, i) / 1000.0f;
            A->probe[i].area_m2 = (float)r->probe_area_cm2(a, i) / 10000.0f;
        }
    }
    g_vessel_arch_count = n;
    return 0;
}

/* Install a rule set (NULL = the built-in defaults). Returns vessel_arch_build's answer; on -1 the defaults stay. */
static inline int vessel_set_rules(const VesselRules *r) {
    const VesselRules *old = g_vessel_rules;
    g_vessel_rules = r ? r : &g_vessel_rules_default;
    if (vessel_arch_build() != 0) {
        g_vessel_rules = old;
        vessel_arch_build();
        return -1;
    }
    return 0;
}

static inline const VesselArchetype *vessel_archetype(int a) {
    if (g_vessel_arch_count == 0) vessel_arch_build();
    if (a < 0 || a >= g_vessel_arch_count) return 0;
    return &g_vessel_arch[a];
}

/* ---- the bottom ------------------------------------------------------------------------------------------------
 * The host says where the seabed is (terrain height, world metres, at x/z in a scene); NULL = bottomless, which is
 * what a headless test gets unless it installs one. A keel below it sets VESSEL_FLAG_GROUNDED: the hull is lifted
 * out of the ground, keeps no downward speed, loses horizontal speed at vessel-beached-grip, and gets half thrust
 * and no planing -- a beached boat can be wiggled off, not driven up the beach. */
typedef float (*VesselGroundFn)(int scene_id, float x, float z);
static VesselGroundFn g_vessel_ground = 0;
static inline void vessel_set_ground(VesselGroundFn fn) { g_vessel_ground = fn; }

/* ---- the pool -------------------------------------------------------------------------------------------------- */
static VesselState g_vessels[MAX_VESSELS];

/* Zero everything, padding included, and mark every helm empty (no stale helm_player_id survives a restart). */
static inline void vessel_pool_reset(void) {
    __builtin_memset(g_vessels, 0, sizeof g_vessels);
    for (int i = 0; i < MAX_VESSELS; i++) { g_vessels[i].id = (unsigned char)i; g_vessels[i].helm_player_id = -1; }
}

/* A fresh hull at rest, level, bow along +Z rotated by yaw_deg. Returns its slot, or -1 if the pool is full or the
 * archetype unknown. */
static inline int vessel_spawn(int archetype, int scene_id, float x, float y, float z, float yaw_deg, int sea) {
    const VesselArchetype *A = vessel_archetype(archetype);
    if (!A) return -1;
    for (int i = 0; i < MAX_VESSELS; i++) {
        VesselState *v = &g_vessels[i];
        if (v->active) continue;
        __builtin_memset(v, 0, sizeof *v);
        v->id = (unsigned char)i;
        v->active = 1;
        v->flags = VESSEL_FLAG_ACTIVE;
        v->scene_id = (unsigned char)scene_id;
        v->archetype = (unsigned char)archetype;
        v->sea = (unsigned char)sea;
        v->helm_player_id = -1;
        v->pos[0] = x; v->pos[1] = y; v->pos[2] = z;
        vessel_q_from_ypr(yaw_deg, 0.0f, 0.0f, v->q);
        v->yaw_deg = yaw_deg;
        v->health = A->hp;
        return i;
    }
    return -1;
}

/* ---- math ------------------------------------------------------------------------------------------------------ */
/* Rotate a hull-local vector into world by q. */
static inline void vessel_rotate(const float q[4], const float in[3], float out[3]) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    /* t = 2 * cross(q.xyz, v); out = v + w t + cross(q.xyz, t) */
    float tx = 2.0f * (y * in[2] - z * in[1]);
    float ty = 2.0f * (z * in[0] - x * in[2]);
    float tz = 2.0f * (x * in[1] - y * in[0]);
    out[0] = in[0] + w * tx + (y * tz - z * ty);
    out[1] = in[1] + w * ty + (z * tx - x * tz);
    out[2] = in[2] + w * tz + (x * ty - y * tx);
}

/* The basis: rows are the hull's right, up and forward axes in world. Built once per step, never per probe. */
static inline void vessel_basis(const float q[4], float b[3][3]) {
    static const float ax[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (int i = 0; i < 3; i++) vessel_rotate(q, ax[i], b[i]);
}

static inline void vessel_local_to_world(const VesselState *v, const float local[3], float out[3]) {
    float w[3];
    vessel_rotate(v->q, local, w);
    out[0] = v->pos[0] + w[0]; out[1] = v->pos[1] + w[1]; out[2] = v->pos[2] + w[2];
}

static inline float vessel_dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static inline float vessel_clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline float vessel_slew(float cur, float target, float rate_per_s, float dt) {
    float step = rate_per_s * dt;
    if (target > cur + step) return cur + step;
    if (target < cur - step) return cur - step;
    return target;
}

/* yaw (atan2 of the bow's heading), pitch (bow up +) and roll (starboard up +), degrees, from the basis. */
static inline void vessel_attitude(float b[3][3], float *yaw, float *pitch, float *roll) {
    const float r2d = 57.29577951308232f;
    *yaw = __builtin_atan2f(b[2][0], b[2][2]) * r2d;
    *pitch = __builtin_asinf(vessel_clampf(b[2][1], -1.0f, 1.0f)) * r2d;
    *roll = __builtin_atan2f(b[0][1], b[1][1]) * r2d;
}

/* ---- forces ---------------------------------------------------------------------------------------------------- */
/* What the water does to the hull right now: force (world N) and torque (world N m) from every wet probe, pushed
 * along the surface normal with the full 3-D lever arm (spec §2.3), plus how wet she is (0..1, averaged over all
 * probes). Exposed so a test can ask "does this float?" without integrating. */
typedef struct {
    float force[3], torque[3];
    float lift_n;           /* sum of the probe force magnitudes */
    float submerged;        /* mean submerged fraction over all probes */
} VesselWater;

static inline float vessel_probe_force_n(float depth_m, float area_m2, float submerged) {
    return depth_m * area_m2 * VESSEL_WATER_KG_M3 * OCEAN_GRAVITY_MPS2 * VESSEL_HULL_BUOYANCY * submerged;
}

static inline void vessel_water(const VesselState *v, const VesselArchetype *A, double t, VesselWater *out) {
    __builtin_memset(out, 0, sizeof *out);
    float speed_mm = __builtin_fabsf(v->flow_cm_s) * 10.0f;
    float rise = (v->flags & VESSEL_FLAG_GROUNDED) ? 0.0f
               : (float)ocean_planing_lift_mm((int)speed_mm) * A->planing_scale / 1000.0f;
    int hull_mm = (int)(A->hull_h * 1000.0f + 0.5f);
    for (int i = 0; i < A->probe_count; i++) {
        const VesselProbe *P = &A->probe[i];
        float local[3] = {P->right, -A->hull_h * 0.5f, P->fwd};   /* the keel under this probe */
        float w[3];
        vessel_local_to_world(v, local, w);
        float surface = ocean_height_m(w[0], w[2], (float)t, v->sea);
        float depth = surface - w[1] + rise;
        if (depth <= 0.0f) continue;                                /* a probe in the air is not a force */
        float sub = (float)ocean_submerged_permille((int)(depth * 1000.0f), hull_mm) / 1000.0f;
        float mag = vessel_probe_force_n(depth, P->area_m2, sub);
        float n[3];
        ocean_normal_m(w[0], w[2], (float)t, v->sea, n);
        float f[3] = {mag * n[0], mag * n[1], mag * n[2]};
        float r[3] = {w[0] - v->pos[0], w[1] - v->pos[1], w[2] - v->pos[2]};
        out->force[0] += f[0]; out->force[1] += f[1]; out->force[2] += f[2];
        out->torque[0] += r[1] * f[2] - r[2] * f[1];
        out->torque[1] += r[2] * f[0] - r[0] * f[2];
        out->torque[2] += r[0] * f[1] - r[1] * f[0];
        out->lift_n += mag;
        out->submerged += sub;
    }
    out->submerged /= (float)A->probe_count;
}

/* ---- the tick -------------------------------------------------------------------------------------------------- */
/* One integration step of length dt at ocean time t (spec §2.2 steps 2-11). Commands are slewed by the caller.
 * Returns 1 if the roll ended this step held at the archetype's limit (the capsize counter's input). */
static inline int vessel_step(VesselState *v, const VesselArchetype *A, float dt, double t) {
    float b[3][3];
    vessel_basis(v->q, b);                                          /* 2: the basis, once */
    v->flow_cm_s = vessel_dot(v->vel, b[2]) * 100.0f;               /* 3: flow */

    VesselWater W;                                                  /* 4-5: buoyancy along the normal */
    vessel_water(v, A, t, &W);
    float F[3] = {W.force[0], W.force[1], W.force[2]};
    float T[3] = {W.torque[0], W.torque[1], W.torque[2]};
    int capsized = (v->flags & VESSEL_FLAG_CAPSIZED) != 0;
    int wet = W.lift_n > 0.0f;

    /* 7: thrust. Half with the keel aground. Run up DRY, a hull can still be wiggled off -- but only toward deeper
     * ground (the thrust's horizontal direction against the bottom's slope), so a beached skiff backs into the water
     * and never motors across land. */
    int aground = (v->flags & VESSEL_FLAG_GROUNDED) != 0;
    if ((wet || aground) && !capsized) {
        float thrust = A->thrust_n * v->throttle * (aground ? 0.5f : 1.0f);
        int push = 1;
        if (!wet && g_vessel_ground) {
            const float e = 0.5f;
            float gx = g_vessel_ground(v->scene_id, v->pos[0] + e, v->pos[2]) - g_vessel_ground(v->scene_id, v->pos[0] - e, v->pos[2]);
            float gz = g_vessel_ground(v->scene_id, v->pos[0], v->pos[2] + e) - g_vessel_ground(v->scene_id, v->pos[0], v->pos[2] - e);
            push = (b[2][0] * thrust) * -gx + (b[2][2] * thrust) * -gz > 0.0f;   /* downhill = toward the water */
        }
        if (push) { F[0] += b[2][0] * thrust; F[1] += b[2][1] * thrust; F[2] += b[2][2] * thrust; }
    }
    if (wet && !capsized) {                                         /* 8: rudder, proportional to flow (body yaw) */
        int auth = g_vessel_rules->rudder_authority_permille((int)__builtin_fabsf(v->flow_cm_s));
        float tau = (float)auth / 1000.0f * v->rudder * (v->flow_cm_s / 100.0f) * A->rudder_torque_nm;
        T[0] += b[1][0] * tau; T[1] += b[1][1] * tau; T[2] += b[1][2] * tau;
    }
    F[1] -= A->mass_kg * OCEAN_GRAVITY_MPS2;                        /* 9: gravity */
    if (v->flags & VESSEL_FLAG_ANCHORED) {                          /* the rode: free inside it, spring + damper past it */
        float dx = v->pos[0] - v->anchor[0], dz = v->pos[2] - v->anchor[1];
        float d = __builtin_sqrtf(dx * dx + dz * dz);
        if (d > A->anchor_rode_m) {
            float ux = dx / d, uz = dz / d;
            float out = v->vel[0] * ux + v->vel[2] * uz;            /* speed away from the anchor */
            float pull = A->anchor_k * (d - A->anchor_rode_m) + (out > 0.0f ? A->anchor_c * out : 0.0f);
            F[0] -= ux * pull; F[2] -= uz * pull;
        }
    }

    /* 10: semi-implicit Euler */
    for (int k = 0; k < 3; k++) v->vel[k] += F[k] / A->mass_kg * dt;
    if (wet) {                                                      /* 6: drag, split along and across the hull */
        float fwd = vessel_dot(v->vel, b[2]);
        float side = vessel_dot(v->vel, b[0]);
        int drag = ocean_drag_permille((int)(__builtin_fabsf(fwd) * 1000.0f), (int)(W.submerged * 1000.0f));
        float kf = vessel_clampf((float)drag / 1000.0f * dt, 0.0f, 1.0f);
        float ks = vessel_clampf(A->keel_grip * dt, 0.0f, 1.0f);
        for (int k = 0; k < 3; k++) v->vel[k] -= b[2][k] * fwd * kf + b[0][k] * side * ks;
        v->vel[1] *= 1.0f - 0.02f * (dt / VESSEL_TICK_DT); /* ocean.h's 0.98 per tick, per tick of dt */
    }
    float sp2 = vessel_dot(v->vel, v->vel);
    if (sp2 > A->max_speed_mps * A->max_speed_mps) {
        float s = A->max_speed_mps / __builtin_sqrtf(sp2);
        for (int k = 0; k < 3; k++) v->vel[k] *= s;
    }
    for (int k = 0; k < 3; k++) v->pos[k] += v->vel[k] * dt;
    {
        float top = ocean_height_m(v->pos[0], v->pos[2], (float)t, v->sea) + VESSEL_ALT_CLAMP_M;
        if (v->pos[1] > top) { v->pos[1] = top; if (v->vel[1] > 0.0f) v->vel[1] = 0.0f; }
    }
    if (g_vessel_ground) {                                          /* the bottom (see vessel_set_ground) */
        float pen = 0.0f;
        for (int i = 0; i < A->probe_count; i++) {
            float local[3] = {A->probe[i].right, -A->hull_h * 0.5f, A->probe[i].fwd}, w[3];
            vessel_local_to_world(v, local, w);
            float d = g_vessel_ground(v->scene_id, w[0], w[2]) - w[1];
            if (d > pen) pen = d;
        }
        if (pen > 0.0f) {
            v->flags |= VESSEL_FLAG_GROUNDED;
            v->pos[1] += pen;
            if (v->vel[1] < 0.0f) v->vel[1] = 0.0f;
            float k = vessel_clampf(A->beached_grip * dt, 0.0f, 1.0f);
            v->vel[0] -= v->vel[0] * k; v->vel[2] -= v->vel[2] * k;
        } else {
            v->flags &= (unsigned char)~VESSEL_FLAG_GROUNDED;
        }
    }

    /* angular: torque into the hull frame, one scalar inertia, damping, then q += 0.5 q (x) w dt */
    float Tb[3] = {vessel_dot(T, b[0]), vessel_dot(T, b[1]), vessel_dot(T, b[2])};
    float damp = vessel_clampf(A->ang_damp * dt, 0.0f, 1.0f);
    for (int k = 0; k < 3; k++) {
        v->angvel[k] += Tb[k] / A->inertia * dt;
        v->angvel[k] -= v->angvel[k] * damp;
    }
    {
        float *q = v->q, wx = v->angvel[0], wy = v->angvel[1], wz = v->angvel[2];
        float h = 0.5f * dt;
        float nx = q[0] + h * (q[3] * wx + q[1] * wz - q[2] * wy);
        float ny = q[1] + h * (q[3] * wy + q[2] * wx - q[0] * wz);
        float nz = q[2] + h * (q[3] * wz + q[0] * wy - q[1] * wx);
        float nw = q[3] - h * (q[0] * wx + q[1] * wy + q[2] * wz);
        float len = __builtin_sqrtf(nx * nx + ny * ny + nz * nz + nw * nw);
        if (len > 1e-12f) { q[0] = nx / len; q[1] = ny / len; q[2] = nz / len; q[3] = nw / len; }
        else { q[0] = q[1] = q[2] = 0.0f; q[3] = 1.0f; }
    }

    /* 11: clamp attitude AND bleed the rate pushing past it, or a hull in a tempest rings at the clamp for ever */
    vessel_basis(v->q, b);
    float yaw, pitch, roll;
    vessel_attitude(b, &yaw, &pitch, &roll);
    int clamped = 0;
    if (pitch > A->max_pitch_deg || pitch < -A->max_pitch_deg) {
        pitch = vessel_clampf(pitch, -A->max_pitch_deg, A->max_pitch_deg);
        v->angvel[0] = 0.0f;
        clamped = 1;
    }
    int roll_at_limit = 0;
    if (roll >= A->max_roll_deg || roll <= -A->max_roll_deg) {
        roll = vessel_clampf(roll, -A->max_roll_deg, A->max_roll_deg);
        v->angvel[2] = 0.0f;
        clamped = 1;
        roll_at_limit = 1;
    }
    if (clamped) vessel_q_from_ypr(yaw, pitch, roll, v->q);
    v->yaw_deg = yaw; v->pitch_deg = pitch; v->roll_deg = roll;
    return roll_at_limit;
}

/* Capsize bookkeeping, once per tick (not per substep, so the hold is counted in ticks whatever the weather). */
static inline void vessel_capsize_update(VesselState *v, const VesselArchetype *A, int roll_at_limit) {
    if (!(v->flags & VESSEL_FLAG_CAPSIZED)) {
        if (roll_at_limit) {
            if (++v->capsize_ticks >= A->capsize_hold) { v->flags |= VESSEL_FLAG_CAPSIZED; v->capsize_ticks = 0; }
        } else {
            v->capsize_ticks = 0;
        }
    } else {
        /* recoverable: rights herself once roll has stayed under half the limit long enough */
        if (__builtin_fabsf(v->roll_deg) < A->max_roll_deg * 0.5f) {
            if (++v->capsize_ticks >= A->capsize_recover) { v->flags &= (unsigned char)~VESSEL_FLAG_CAPSIZED; v->capsize_ticks = 0; }
        } else {
            v->capsize_ticks = 0;
        }
    }
}

/* One simulated tick for one hull (spec §2.2): slew the commands, pick the substep count from state, step,
 * then the capsize and helm memos. */
static inline void vessel_tick_one(VesselState *v, const VesselArchetype *A, float dt, double ocean_t_s) {
    if (!v->active || !A || dt <= 0.0f) return;
    const VesselRules *r = g_vessel_rules;

    /* 1: command slew. Unmanned or capsized: throttle decays to zero and the rudder centres. */
    int manned = v->helm_player_id >= 0 && !(v->flags & VESSEL_FLAG_CAPSIZED);
    float thr_cmd = manned ? vessel_clampf(v->throttle_cmd, -1.0f, 1.0f) : 0.0f;
    float rud_cmd = manned ? vessel_clampf(v->rudder_cmd, -1.0f, 1.0f) : 0.0f;
    float thr_rate = (float)(manned ? r->throttle_rate_permille() : r->disconnect_throttle_decay_permille()) / 1000.0f;
    float rud_rate = (float)(rud_cmd != 0.0f ? r->rudder_rate_permille() : r->rudder_centre_permille()) / 1000.0f;
    v->throttle = vessel_clampf(vessel_slew(v->throttle, thr_cmd, thr_rate, dt), -1.0f, 1.0f);
    v->rudder = vessel_clampf(vessel_slew(v->rudder, rud_cmd, rud_rate, dt), -1.0f, 1.0f);

    /* the anchor: a helm weighs it; an unmanned hull that has come to rest drops it where she lies */
    if (v->helm_player_id >= 0) {
        v->flags &= (unsigned char)~VESSEL_FLAG_ANCHORED;
    } else if (!(v->flags & VESSEL_FLAG_ANCHORED) && v->throttle == 0.0f &&
               v->vel[0] * v->vel[0] + v->vel[2] * v->vel[2] < A->anchor_drop_mps * A->anchor_drop_mps) {
        v->flags |= VESSEL_FLAG_ANCHORED;
        v->anchor[0] = v->pos[0]; v->anchor[1] = v->pos[2];
    }

    /* 2.4: two half-steps in a storm or above the archetype's flow threshold -- from STATE, so both sides agree */
    int sub = (v->sea >= OCEAN_SEA_STORM || __builtin_fabsf(v->flow_cm_s) > (float)A->substep_cm_s) ? 2 : 1;
    float h = dt / (float)sub;
    int at_limit = 0;
    for (int s = 0; s < sub; s++) at_limit |= vessel_step(v, A, h, ocean_t_s + (double)h * (double)s);
    vessel_capsize_update(v, A, at_limit);

    /* 12: memos */
    if (v->helm_player_id < 0) v->flags &= (unsigned char)~VESSEL_FLAG_HELMED;
    else v->flags |= VESSEL_FLAG_HELMED;
}

/* The sea a scene has, from the rules: OCEAN_SEA_*, or -1 for none. */
static inline int vessel_scene_sea(int scene_id) { return g_vessel_rules->scene_sea_state(scene_id); }

/* Every active hull in scene_id, in slot order (the order is part of the determinism contract). The host calls it
 * once per scene with water, after pointing its terrain at that scene (so the ground callback answers for it). A hull
 * in a scene with no water is not simulated: it stays where it is. */
static inline void vessel_tick_scene(int scene_id, float dt, double ocean_t_s) {
    int sea = vessel_scene_sea(scene_id);
    if (sea < 0) return;
    for (int i = 0; i < MAX_VESSELS; i++) {
        VesselState *v = &g_vessels[i];
        if (!v->active || v->scene_id != scene_id) continue;
        v->sea = (unsigned char)sea;
        vessel_tick_one(v, vessel_archetype(v->archetype), dt, ocean_t_s);
    }
}

/* Moor a scene's skiffs where the rules say, floating at the waterline. Returns how many were placed. */
static inline int vessel_moor_scene(int scene_id) {
    int sea = vessel_scene_sea(scene_id), placed = 0;
    if (sea < 0) return 0;
    for (int i = 0; i < g_vessel_rules->moored_count(scene_id); i++) {
        float x = (float)g_vessel_rules->moored_x_mm(scene_id, i) / 1000.0f;
        float z = (float)g_vessel_rules->moored_z_mm(scene_id, i) / 1000.0f;
        float yaw = (float)g_vessel_rules->moored_yaw_cdeg(scene_id, i) / 100.0f;
        int slot = vessel_spawn(VESSEL_ARCH_SKIFF, scene_id, x, 0.0f, z, yaw, sea);
        if (slot < 0) continue;
        g_vessels[slot].flags |= VESSEL_FLAG_ANCHORED;          /* moored = on her anchor at the mooring */
        g_vessels[slot].anchor[0] = x; g_vessels[slot].anchor[1] = z;
        placed++;
    }
    return placed;
}

#endif /* SHANKPIT_VESSEL_H */
