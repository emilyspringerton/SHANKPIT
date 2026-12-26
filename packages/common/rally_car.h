/* rally_car.h -- BEDROCK RACERS' rally car: a real drivetrain on SHANKPIT's wheeled-car chassis.
 *
 * Founder real-time, 2026-12-19: "can we have real vehicles instead of the flying vehicles to start i want to race a
 * real rally car with gears and everything all parena based mods based dev".
 *
 * A rally car is a BuggyState with rally != 0 (the same slot, wall collision, ground support, networking and
 * occupancy every car already has; included from physics.h after buggy_settle_on_ground). What it adds:
 *   - an ENGINE with revs: the torque curve, idle, redline and the limiter's cut;
 *   - a five-speed SEQUENTIAL BOX + reverse with a final drive: the automatic shifts on PARENA's rpm points, or the
 *     driver shifts (manual = 1, BTN_GEAR_UP / BTN_GEAR_DOWN); a shift takes rally-shift-ticks with no drive;
 *     reverse engages from a standstill on the brake, first from reverse on the throttle;
 *   - THE CLUTCH (2026-12-20): touch the clutch control and the engine becomes its own spinning mass, joined to the box
 *     by a dry clutch the driver works (rally_clutch_drive below): it slips, it locks, off the throttle it is the engine
 *     braking, and let it bite with too few revs and the car drags the engine under its stall speed -- it dies. The
 *     starter (clutch in, or neutral) or a bump start brings it back. A clutch driver gets a neutral (RALLY_GEAR_N)
 *     between first and reverse. Until the clutch is touched the old self-slipping launch runs and nothing stalls;
 *   - TRACTION: the drive, the brakes and the cornering all draw on one grip budget (mu * m * g), mu from the surface
 *     under the car -- so the car spins its wheels off the line on gravel, and slides when it is asked to turn harder
 *     than the tyres hold. The handbrake locks the rears: it brakes and lets the tail come round.
 * Every number is PARENA (stdlib/shankpit/rally_rules.prn -> packages/simulation/rally_rules.c, installed by
 * rally_rules_host.h). With no rules installed a rally car drives as an ordinary buggy, so every test and binary that
 * includes physics.h and never races still links unchanged.
 *
 * Units: the world is SHANKPIT units and 16 ms ticks (velocities in units/tick). Internally this works in SI with
 * RALLY_M_PER_UNIT metres to a unit, so the numbers in rally_rules.prn read like a real car's. Deterministic: plain
 * float arithmetic in a fixed order, no clocks, no randomness -- the server and a client step the same car. */
#ifndef SHANKPIT_RALLY_CAR_H
#define SHANKPIT_RALLY_CAR_H

#include <math.h>

#define RALLY_M_PER_UNIT 0.5f          /* SHANKPIT's eye height is 2.59 units: a 1.3 m eye in a 1.75 m driver */
#define RALLY_WHEELBASE_M 2.5f
#define RALLY_G 9.81f
#define RALLY_AIR_DENSITY 1.2f
#define RALLY_PI 3.14159265358979323846f
#define RALLY_GEAR_N (-1)              /* neutral: only a clutch driver selects it (255 on the wire) */

typedef struct PhysRallyRules {
    int (*mass_kg)(void);
    int (*wheel_radius_mm)(void);
    int (*final_drive_milli)(void);
    int (*gear_count)(void);
    int (*gear_ratio_milli)(int gear);
    int (*idle_rpm)(void);
    int (*redline_rpm)(void);
    int (*limiter_rpm)(void);
    int (*torque_nm)(int rpm);
    int (*drivetrain_eff_permille)(void);
    int (*auto_gear)(int gear, int rpm, int rpm_below, int throttle_pm);
    int (*shift_ticks)(void);
    int (*launch_rpm)(void);
    int (*surface_grip_permille)(int surface);
    int (*surface_roll_permille)(int surface);
    int (*inertia_permille)(int overall_milli);
    int (*cda_milli)(void);
    int (*brake_g_permille)(void);
    int (*engine_brake_nm)(void);
    int (*steer_lock_mdeg)(int kmh);
    int (*handbrake_rear_grip_permille)(void);
    int (*slide_recovery_permille)(void);
    int (*steer_on_milli)(void);    /* wheel wind-on, thousandths of full lock per second */
    int (*steer_off_milli)(void);   /* and back toward centre */
    int (*power_side_cost_permille)(void);   /* traction circle: side grip the drive/brakes use up at full budget */
    int (*yaw_headroom_permille)(int kmh);   /* how far past its grip the car may rotate, by speed */
    int (*low_speed_grip_permille)(int kmh, int surface); /* extra sideways grip in slow corners (2026-12-21) */
    /* the clutch, engine braking and stalling (2026-12-20) */
    int (*engine_drag_nm)(int rpm);          /* friction + pumping off the throttle, at the crank */
    int (*engine_inertia_gm2)(void);
    int (*idle_assist_nm)(int rpm);          /* the ECU holding idle */
    int (*stall_rpm)(void);
    int (*crank_ticks)(void);
    int (*crank_pedal_permille)(void);
    int (*bump_start_rpm)(void);
    int (*clutch_capacity_nm)(void);
    int (*clutch_engage_permille)(int pedal_pm);
    int (*clutch_press_milli)(void);
    int (*clutch_release_milli)(void);
    int (*clutch_shift_pedal_permille)(void);
    int (*overrev_rpm)(void);
    /* long-travel suspension (2026-12-21): world units in thousandths, per tick */
    int (*susp_step_milli)(void);
    int (*susp_travel_milli)(void);
    int (*susp_gravity_milli)(void);
    int (*susp_droop_milli)(void);
    int (*susp_spring_milli)(void);
    int (*susp_damp_milli)(void);
    int (*susp_bump_milli)(void);
    /* the street setup (2026-12-22): what a sprung car uses instead of the race car's grip, headroom and power cost */
    int (*street_grip_permille)(int kmh, int surface);
    int (*street_headroom_permille)(int kmh);
    int (*street_power_cost_permille)(void);
} PhysRallyRules;

static const PhysRallyRules *g_phys_rally_rules = 0;
static inline void phys_set_rally_rules(const PhysRallyRules *r) {
    g_phys_rally_rules = r;
    memset(&g_phys_susp, 0, sizeof g_phys_susp);
    if (!r || !r->susp_step_milli) return;
    g_phys_susp.step = (float)r->susp_step_milli() * 0.001f;
    g_phys_susp.travel = (float)r->susp_travel_milli() * 0.001f;
    g_phys_susp.gravity = (float)r->susp_gravity_milli() * 0.001f;
    g_phys_susp.droop = (float)r->susp_droop_milli() * 0.001f;
    g_phys_susp.spring = (float)r->susp_spring_milli() * 0.001f;
    g_phys_susp.damp = (float)r->susp_damp_milli() * 0.001f;
    g_phys_susp.bump = (float)r->susp_bump_milli() * 0.001f;
}
static inline int rally_rules_installed(void) { return g_phys_rally_rules != 0; }

/* The surface under a point (rally_rules' ids: 0 tarmac, 1 dirt, 2 gravel, 3 grass, 4 sand). The race host sets this
   per track; unset, everything is tarmac. */
typedef int (*RallySurfaceFn)(float x, float z);
static RallySurfaceFn g_rally_surface_fn = 0;
static inline void phys_set_rally_surface_fn(RallySurfaceFn fn) { g_rally_surface_fn = fn; }
static inline int rally_surface_at(float x, float z) { return g_rally_surface_fn ? g_rally_surface_fn(x, z) : 0; }

/* The other cars in the street (BIG_O, 2026-12-23): the same car with other weights. pm(kind, what) is thousandths of the rally
   car's own (PARENA street_car_rules.prn, street-car-pm). A race car, or no rules: exactly 1, so nothing it does changes. */
enum { STREET_MASS = 0, STREET_POWER, STREET_GRIP, STREET_LOCK, STREET_DRAG, STREET_BRAKE, STREET_GEAR };
typedef int (*StreetCarFn)(int kind, int what);
static StreetCarFn g_street_car_fn = 0;
static inline void phys_set_street_car_rules(StreetCarFn fn) { g_street_car_fn = fn; g_street_size_fn = fn; }
static inline float street_car_k(const BuggyState *b, int what) {
    return g_street_car_fn && b->street > 0 && buggy_sprung(b) ? (float)g_street_car_fn(b->street, what) * 0.001f : 1.0f;
}

/* What the driver asks for this tick. throttle and brake 0..1, steer -1..1 (positive = turn RIGHT, the way a strafe-
   right key or a stick pushed right reads; SHANKPIT's yaw grows to the LEFT, so the sim turns it into -yaw), the
   handbrake, and this tick's shift buttons (held state; the car edge-detects them). */
typedef struct {
    float throttle;
    float brake;
    float steer;
    int handbrake;
    int shift_up;
    int shift_down;
    float clutch;     /* the pedal the driver asks for, 0 (foot off) .. 1 (floored); the car moves the pedal at foot speed */
} RallyInput;

/* One stick axis (forward > 0, back < 0) to throttle/brake. In reverse the pedals swap: back drives, forward brakes --
   which is how every arcade racer's single "accelerate / brake-reverse" pair feels right. Gear is read from the car
   at simulate time, so this only splits the axis by sign; simulate_rally_car_state swaps them in reverse. */
static inline RallyInput rally_input_from_axes(float fwd, float steer, int handbrake, int shift_up, int shift_down) {
    RallyInput in;
    in.throttle = fwd > 0.0f ? (fwd > 1.0f ? 1.0f : fwd) : 0.0f;
    in.brake = fwd < 0.0f ? (fwd < -1.0f ? 1.0f : -fwd) : 0.0f;
    in.steer = steer > 1.0f ? 1.0f : (steer < -1.0f ? -1.0f : steer);
    in.handbrake = handbrake ? 1 : 0;
    in.shift_up = shift_up ? 1 : 0;
    in.shift_down = shift_down ? 1 : 0;
    in.clutch = 0.0f;
    return in;
}

/* A fresh rally car at rest in first (in neutral for a clutch driver), engine idling. clutch_manual is the driver's and
   stays, like the box. */
static inline void rally_car_reset(BuggyState *b, int manual) {
    b->rally = 1;
    b->rocket = 0;
    b->rpm = g_phys_rally_rules ? (float)g_phys_rally_rules->idle_rpm() : 950.0f;
    b->gear = b->clutch_manual ? RALLY_GEAR_N : 1;
    b->clutch_pedal = 0.0f;
    b->clutch_locked = 0;
    b->stalled = 0;
    b->crank_ticks = 0;
    b->shift_ticks = 0;
    b->manual = manual ? 1 : 0;
    b->shift_prev = 0;
    b->reverse_hold = 0;
    b->surface = 0;
    b->steer_wheel = 0.0f;
    b->slip = 0.0f;
    b->wheelspin = 0;
    b->braking = 0;
    b->steer = 0.0f;
    b->throttle = 0.0f;
}

/* metres per second along the car's nose (negative = rolling backwards) */
static inline float rally_forward_ms(const BuggyState *b, float dt) {
    float r = -b->yaw * (RALLY_PI / 180.0f);
    return (b->vx * sinf(r) + b->vz * -cosf(r)) * RALLY_M_PER_UNIT / dt;
}
static inline float rally_speed_kmh(const BuggyState *b, float dt) {
    return fabsf(rally_forward_ms(b, dt)) * 3.6f;
}

/* the engine speed a gear would turn at this road speed (the wheels driving the engine) */
static inline float rally_rpm_for_gear(const PhysRallyRules *R, int gear, float v_ms) {
    float ratio = (float)R->gear_ratio_milli(gear) * 0.001f * (float)R->final_drive_milli() * 0.001f;
    float r = (float)R->wheel_radius_mm() * 0.001f;
    return fabsf(v_ms) / (2.0f * RALLY_PI * r) * 60.0f * ratio;
}

/* THE CLUTCH. The engine (b->rpm, its own inertia) and the gearbox's input shaft (the wheels through the gear) meet at
   the clutch. While they slip the clutch passes at most what the pedal lets it -- and never more than the tyres can push
   back, past which the wheels spin -- each way: the engine pulls the car (drive) or the car pulls the engine (engine
   braking, or a stall). When their speeds meet and the clutch can carry the engine's torque, they lock and turn together.
   Returns the drive force along the nose (N) and says whether the wheels spin; the caller finishes the engine with
   rally_clutch_settle once the car's new speed is known. */
static inline float rally_clutch_drive(BuggyState *b, const PhysRallyRules *R, float v, float throttle, int shifting,
                                       float grip_n, float dt) {
    const float wr = (float)R->wheel_radius_mm() * 0.001f;
    const float eff = (float)R->drivetrain_eff_permille() * 0.001f;
    const float inertia = (float)R->engine_inertia_gm2() * 0.001f;
    const int in_gear = b->gear != RALLY_GEAR_N;
    const float ratio = in_gear ? (float)R->gear_ratio_milli(b->gear) * 0.001f * (float)R->final_drive_milli() * 0.001f * street_car_k(b, STREET_GEAR) : 0.0f;
    const float dir = b->gear == 0 ? -1.0f : 1.0f;
    const float to_rpm = 60.0f / (2.0f * RALLY_PI);
    /* the speed the wheels would turn the engine at through this gear (negative = rolling against it) */
    float shaft_rpm = in_gear ? dir * v / wr * ratio * to_rpm : 0.0f;
    int rpm_i = (int)b->rpm;
    /* a dog-box shift cuts the ignition and opens the drive */
    float th = (!b->stalled && !shifting) ? throttle : 0.0f;
    float te = b->stalled ? -(float)R->engine_drag_nm(rpm_i)
                          : th * (float)R->torque_nm(rpm_i) - (1.0f - th) * (float)R->engine_drag_nm(rpm_i)
                            + (float)R->idle_assist_nm(rpm_i);
    if (b->rpm <= 0.0f && te < 0.0f) te = 0.0f;                        /* a stopped engine does not turn backwards */
    int pedal_pm = (int)(b->clutch_pedal * 1000.0f + 0.5f);
    float cap = (in_gear && !shifting) ? (float)R->clutch_capacity_nm() * (float)R->clutch_engage_permille(pedal_pm) * 0.001f : 0.0f;
    float tyre_cap = (ratio > 0.0f) ? grip_n * wr / (ratio * eff) : 0.0f;     /* crank torque the tyres can push back */
    float link = cap < tyre_cap ? cap : tyre_cap;
    float tc;                                                          /* crank torque through the clutch, + drives the car */
    if (b->clutch_locked && cap > 0.0f && fabsf(te) <= link) {
        tc = te;
    } else {
        b->clutch_locked = 0;
        float slip = b->rpm - shaft_rpm;
        tc = slip > 0.0f ? link : (slip < 0.0f ? -link : 0.0f);
        float d_rpm = (te - tc) / inertia * dt * to_rpm;
        /* the plates meet this tick: lock, if the clutch can carry what the engine makes */
        if (cap > 0.0f && fabsf(te) <= link && ((slip > 0.0f && b->rpm + d_rpm <= shaft_rpm) || (slip < 0.0f && b->rpm + d_rpm >= shaft_rpm)
                                                 || fabsf(slip) < 15.0f)) {
            b->clutch_locked = 1;
            tc = te;
        } else {
            b->rpm += d_rpm;
        }
    }
    b->wheelspin = (!b->clutch_locked && cap > tyre_cap && fabsf(tc) >= tyre_cap * 0.999f && th > 0.05f && tc > 0.0f) ? 1 : 0;
    float drive = dir * tc * ratio * eff / wr;
    if (drive > grip_n) drive = grip_n;
    if (drive < -grip_n) drive = -grip_n;
    return drive;
}

/* After the car has moved: a locked engine turns with the wheels; then stalling, the starter and bump starts. */
static inline void rally_clutch_settle(BuggyState *b, const PhysRallyRules *R, float v_new) {
    if (b->clutch_locked && b->gear != RALLY_GEAR_N) {
        float ratio = (float)R->gear_ratio_milli(b->gear) * 0.001f * (float)R->final_drive_milli() * 0.001f * street_car_k(b, STREET_GEAR);
        float dir = b->gear == 0 ? -1.0f : 1.0f;
        b->rpm = dir * v_new / ((float)R->wheel_radius_mm() * 0.001f) * ratio * (60.0f / (2.0f * RALLY_PI));
    }
    if (b->rpm < 0.0f) b->rpm = 0.0f;
    if (b->rpm > (float)R->overrev_rpm()) b->rpm = (float)R->overrev_rpm();
    int pedal_pm = (int)(b->clutch_pedal * 1000.0f + 0.5f);
    if (!b->stalled) {
        if (b->rpm < (float)R->stall_rpm()) { b->stalled = 1; b->crank_ticks = 0; }    /* it dies */
        return;
    }
    /* dead: the car rolling in gear, clutch out, spins it fast enough to fire */
    if (b->gear != RALLY_GEAR_N && R->clutch_engage_permille(pedal_pm) > 500 && b->rpm >= (float)R->bump_start_rpm()) {
        b->stalled = 0; b->crank_ticks = 0;
        return;
    }
    /* the starter: clutch in (or in neutral) and hold it */
    if (pedal_pm >= R->crank_pedal_permille() || b->gear == RALLY_GEAR_N) {
        b->crank_ticks++;
        if (b->rpm < 260.0f) b->rpm = 260.0f;                           /* the starter turning it over */
        if (b->crank_ticks >= R->crank_ticks()) { b->stalled = 0; b->crank_ticks = 0; b->rpm = (float)R->idle_rpm(); }
    } else {
        b->crank_ticks = 0;
    }
}

static inline void simulate_rally_car_state(BuggyState *b, const RallyInput *in, float dt) {
    const PhysRallyRules *R = g_phys_rally_rules;
    if (!b || !b->active || !R || dt <= 0.0f) return;
    const float to_ms = RALLY_M_PER_UNIT / dt;          /* units/tick -> m/s */
    const float m = (float)R->mass_kg() * street_car_k(b, STREET_MASS);
    const float power = street_car_k(b, STREET_POWER);
    const float wr = (float)R->wheel_radius_mm() * 0.001f;
    const float gearing = street_car_k(b, STREET_GEAR);
    const float fd = (float)R->final_drive_milli() * 0.001f * gearing;
    const float idle = (float)R->idle_rpm();
    const float limiter = (float)R->limiter_rpm();
    const int ngear = R->gear_count();

    float yr = -b->yaw * (RALLY_PI / 180.0f);
    float fx = sinf(yr), fz = -cosf(yr), rx = cosf(yr), rz = sinf(yr);
    float v = (b->vx * fx + b->vz * fz) * to_ms;          /* forward, m/s */
    float vlat = (b->vx * rx + b->vz * rz) * to_ms;       /* sideways, m/s (positive = sliding right) */

    b->surface = rally_surface_at(b->x, b->z);
    float mu = (float)R->surface_grip_permille(b->surface) * 0.001f;
    float roll = (float)R->surface_roll_permille(b->surface) * 0.001f;
    float grip_n = b->grounded ? mu * m * RALLY_G : 0.0f;   /* the whole tyre budget, newtons */

    /* ---- the clutch pedal: the foot moves it at its own speed ---- */
    const int clutch_mode = b->clutch_manual;
    if (clutch_mode) {
        float want_p = in->clutch < 0.0f ? 0.0f : (in->clutch > 1.0f ? 1.0f : in->clutch);
        float rate = (float)(want_p > b->clutch_pedal ? R->clutch_press_milli() : R->clutch_release_milli()) * 0.001f * dt;
        float dp = want_p - b->clutch_pedal;
        b->clutch_pedal += dp > rate ? rate : (dp < -rate ? -rate : dp);
    } else {
        b->clutch_pedal = 0.0f;
    }
    const int clutch_in = clutch_mode && (int)(b->clutch_pedal * 1000.0f + 0.5f) >= R->clutch_shift_pedal_permille();

    /* ---- the gearbox: the driver's shifts (edge), reverse, the automatic ---- */
    int up = in->shift_up && !(b->shift_prev & 1);
    int down = in->shift_down && !(b->shift_prev & 2);
    b->shift_prev = (in->shift_up ? 1 : 0) | (in->shift_down ? 2 : 0);
    /* in a forward gear the throttle pedal drives; in reverse the pedals swap (the "back" stick drives) */
    float fwd_throttle = b->gear == 0 ? in->brake : in->throttle;
    int target = b->gear;
    if (b->shift_ticks <= 0) {
        if (clutch_mode) {
            /* R - N - 1 - 2 - 3 - 4 - 5 */
            if (up && b->gear < ngear) target = b->gear == 0 ? RALLY_GEAR_N : (b->gear == RALLY_GEAR_N ? 1 : b->gear + 1);
            if (down) target = b->gear == RALLY_GEAR_N ? 0 : (b->gear == 1 ? RALLY_GEAR_N : (b->gear > 1 ? b->gear - 1 : b->gear));
            if (target == 0 && b->gear != 0 && fabsf(v) > 1.5f) target = b->gear;   /* no reverse on the move */
        } else if (b->manual) {
            if (up && b->gear < ngear) target = b->gear + 1;
            if (down && b->gear > 0) target = b->gear - 1;
            if (target == 0 && fabsf(v) > 1.5f) target = b->gear;          /* no reverse on the move */
        } else {
            float rpm_below = b->gear > 1 ? rally_rpm_for_gear(R, b->gear - 1, v * gearing) : 0.0f;
            target = R->auto_gear(b->gear, (int)b->rpm, (int)rpm_below, (int)(fwd_throttle * 1000.0f));
        }
    }
    /* reverse from a standstill on the brake, and back to first on the throttle -- both boxes (a clutch driver selects
       reverse himself) */
    if (clutch_mode) {
        b->reverse_hold = 0;
    } else if (b->gear >= 1 && in->brake > 0.5f && in->throttle < 0.05f && fabsf(v) < 0.6f) {
        if (++b->reverse_hold > 20) { target = 0; b->reverse_hold = 0; }
    } else if (b->gear == 0 && in->throttle > 0.5f && fabsf(v) < 0.6f) {
        target = 1;
        b->reverse_hold = 0;
    } else {
        b->reverse_hold = 0;
    }
    if (target != b->gear) {
        /* into or out of reverse is a clutch-in move, not a sequential shift: no delay */
        b->shift_ticks = (target <= 0 || b->gear <= 0 || clutch_in) ? 0 : R->shift_ticks();
        if (clutch_mode) b->clutch_locked = 0;
        b->gear = target;
    }
    float throttle = b->gear == 0 ? in->brake : in->throttle;
    float brake = b->gear == 0 ? in->throttle : in->brake;
    int shifting = b->shift_ticks > 0;
    if (shifting) b->shift_ticks--;

    float dir = b->gear == 0 ? -1.0f : 1.0f;
    float ratio = b->gear == RALLY_GEAR_N ? 0.0f : (float)R->gear_ratio_milli(b->gear) * 0.001f * fd;
    float drive = 0.0f;
    if (clutch_mode) {
        drive = rally_clutch_drive(b, R, v, throttle, shifting, grip_n, dt) * power;
        if (drive > grip_n) drive = grip_n;
        if (drive < -grip_n) drive = -grip_n;
    } else {
    /* ---- the engine ---- */
    float wheel_rpm_engine = rally_rpm_for_gear(R, b->gear, v * gearing);
    float launch = (float)R->launch_rpm();
    float target_rpm;
    if (shifting) {
        target_rpm = wheel_rpm_engine > idle ? wheel_rpm_engine : idle;     /* revs drop onto the new gear */
    } else if (wheel_rpm_engine < launch && throttle > 0.05f) {
        /* the clutch slips off the line: the revs sit at the launch point, the full torque arrives */
        float slip_rpm = idle + throttle * (launch - idle);
        target_rpm = wheel_rpm_engine > slip_rpm ? wheel_rpm_engine : slip_rpm;
    } else {
        target_rpm = wheel_rpm_engine > idle ? wheel_rpm_engine : idle;
    }
    if (b->wheelspin && throttle > 0.05f) target_rpm += 900.0f * throttle;  /* spinning wheels let the revs flare */
    if (target_rpm > limiter + 60.0f) target_rpm = limiter + 60.0f;
    b->rpm += (target_rpm - b->rpm) * (shifting ? 0.35f : 0.5f);
    if (b->rpm < idle * 0.9f) b->rpm = idle * 0.9f;

    /* ---- longitudinal forces (newtons along the nose) ---- */
    float eff = (float)R->drivetrain_eff_permille() * 0.001f;
    if (!shifting && throttle > 0.0f && b->rpm < limiter) {
        drive = dir * throttle * (float)R->torque_nm((int)b->rpm) * power * ratio * eff / wr;
    } else if (!shifting && throttle <= 0.0f && fabsf(v) > 0.5f) {
        /* engine braking: the engine's drag at these revs, back through the gear */
        drive = -(v > 0.0f ? 1.0f : -1.0f) * (float)R->engine_drag_nm((int)b->rpm) * ratio / wr;
    }
    b->wheelspin = 0;
    float long_budget = grip_n;
    if (fabsf(drive) > long_budget) {
        b->wheelspin = throttle > 0.0f;
        drive = drive > 0.0f ? long_budget : -long_budget;
    }
    }
    float brake_f = 0.0f;
    b->braking = (brake > 0.05f || in->handbrake) ? 1 : 0;
    if (brake > 0.0f || in->handbrake) {
        float ask = (float)R->brake_g_permille() * 0.001f * street_car_k(b, STREET_BRAKE) * m * RALLY_G * brake;
        if (in->handbrake) ask += 0.45f * m * RALLY_G;           /* the locked rears */
        if (ask > grip_n) ask = grip_n;
        brake_f = ask;
    }
    float cda = (float)R->cda_milli() * 0.001f * street_car_k(b, STREET_DRAG);
    float resist = 0.5f * RALLY_AIR_DENSITY * cda * v * v + (fabsf(v) > 0.05f ? roll * m * RALLY_G : 0.0f);
    float stop = brake_f + resist;                                  /* both only ever oppose motion */
    /* the rotating parts make the car heavier to accelerate only while the tyres hold: spinning wheels are decoupled from
       the body, and every newton of tyre force they make goes into the car (founder 2026-12-19: "on the dirt stadium course
       i have like no torque" -- spinning in first, the car got 65% of what the dirt can give) */
    int coupled = clutch_mode ? (b->clutch_locked && !b->wheelspin) : !b->wheelspin;
    float m_eff = coupled ? m * (float)R->inertia_permille((int)(ratio * 1000.0f)) * 0.001f : m;
    float v_new = v + drive / m_eff * dt;
    if (v_new > 0.0f) { v_new -= stop / m * dt; if (v_new < 0.0f) v_new = 0.0f; }
    else if (v_new < 0.0f) { v_new += stop / m * dt; if (v_new > 0.0f) v_new = 0.0f; }
    if (!b->grounded) v_new = v;                                    /* no traction in the air */
    if (clutch_mode) rally_clutch_settle(b, R, v_new);

    /* ---- steering: wind the wheel on, the lock shrinks with speed ---- */
    float want = in->steer;
    float rate = (fabsf(want) > fabsf(b->steer_wheel) && want * b->steer_wheel >= 0.0f)   /* returns faster */
               ? (float)R->steer_on_milli() * 0.001f : (float)R->steer_off_milli() * 0.001f;
    float d = want - b->steer_wheel, step = rate * dt;
    b->steer_wheel += d > step ? step : (d < -step ? -step : d);
    float lock = (float)R->steer_lock_mdeg((int)(fabsf(v_new) * 3.6f)) * 0.001f * (RALLY_PI / 180.0f) * street_car_k(b, STREET_LOCK);
    float delta = b->steer_wheel * lock;
    /* the yaw the front wheels ask for, capped by what the tyres can corner at (with headroom: a rally car can be
       thrown past its grip, and the slide below is what happens then) */
    float omega = v_new * tanf(delta) / RALLY_WHEELBASE_M;          /* rad/s, positive = turning right */
    /* slow corners get extra sideways grip (only sideways: the drive and the brakes keep mu), so a slow hairpin is not
       a boat; it fades out by 70 km/h (rally-low-speed-grip-permille) */
    const int street = buggy_sprung(b), kmh_i = (int)(fabsf(v_new) * 3.6f);
    float mu_side = mu * (float)(street ? R->street_grip_permille(kmh_i, b->surface) : R->low_speed_grip_permille(kmh_i, b->surface)) * 0.001f * street_car_k(b, STREET_GRIP);
    float headroom = (float)(street ? R->street_headroom_permille(kmh_i) : R->yaw_headroom_permille(kmh_i)) * 0.001f;
    float omega_cap = headroom * (mu_side * RALLY_G) / (fabsf(v_new) > 3.0f ? fabsf(v_new) : 3.0f);
    if (omega > omega_cap) omega = omega_cap;
    if (omega < -omega_cap) omega = -omega_cap;
    /* the handbrake swings the tail: extra rotation into the turn while the rears are locked and the car is moving */
    if (in->handbrake && fabsf(v_new) > 4.0f) omega += b->steer_wheel * 1.1f * (v_new > 0.0f ? 1.0f : -1.0f);
    if (!b->grounded) omega *= 0.15f;
    float dyaw = -omega * dt * (180.0f / RALLY_PI);                 /* right turn = yaw shrinks */
    b->yaw = norm_yaw_deg(b->yaw + dyaw);

    /* ---- the slide: the velocity keeps its direction while the body turns, then the tyres pull it round ---- */
    /* re-express the (unchanged) world velocity in the new heading: with r = -yaw, turning by a = dyaw moves the
       basis by -a, so f1 = f0 cos a - r0 sin a ... worked out in rally_car_test's slide-direction check */
    float a = dyaw * (RALLY_PI / 180.0f);
    float v2 = v_new * cosf(a) - vlat * sinf(a);
    float vlat2 = v_new * sinf(a) + vlat * cosf(a);
    /* traction circle: what the drive and brakes spend is not there for the sides */
    float used = grip_n > 1.0f ? (fabsf(drive) + brake_f) / grip_n : 1.0f;
    if (used > 1.0f) used = 1.0f;
    float side_frac = sqrtf(1.0f - (float)(street ? R->street_power_cost_permille() : R->power_side_cost_permille()) * 0.001f * used * used);
    float rear = in->handbrake ? (float)R->handbrake_rear_grip_permille() * 0.001f : 1.0f;
    float side_grip = mu_side * RALLY_G * side_frac * (0.5f + 0.5f * rear);   /* m/s^2 the tyres can take out sideways */
    float kill = side_grip * dt * (1.0f + (float)R->slide_recovery_permille() * 0.001f);
    if (!b->grounded) kill = 0.0f;
    float vlat_before = vlat2;
    if (vlat2 > 0.0f) { vlat2 -= kill; if (vlat2 < 0.0f) vlat2 = 0.0f; }
    else { vlat2 += kill; if (vlat2 > 0.0f) vlat2 = 0.0f; }
    /* the grip that straightened the slide out pushed the car along its nose a little (energy into forward motion,
       the "drive out of the drift"), never more than it took away */
    if (vlat_before != vlat2 && v2 > 0.0f) v2 += 0.15f * fabsf(vlat_before - vlat2);

    float slide = fabsf(vlat2) / 6.0f;                              /* 6 m/s of sideways is a full slide */
    float spin = b->wheelspin ? 0.6f : 0.0f;
    float s = slide > spin ? slide : spin;
    if (in->handbrake && fabsf(v2) > 3.0f && s < 0.5f) s = 0.5f;
    b->slip = s > 1.0f ? 1.0f : s;

    /* ---- back to world units/tick, then the shared ground support ---- */
    yr = -b->yaw * (RALLY_PI / 180.0f);
    fx = sinf(yr); fz = -cosf(yr); rx = cosf(yr); rz = sinf(yr);
    b->vx = (fx * v2 + rx * vlat2) / to_ms;
    b->vz = (fz * v2 + rz * vlat2) / to_ms;
    b->steer = -b->steer_wheel;   /* BuggyState.steer is in yaw terms (+ = left), as the renderer reads it */
    b->throttle = throttle;
    buggy_settle_on_ground(b, dt / 0.016f);
}

#endif /* SHANKPIT_RALLY_CAR_H */
