/* rally_rules_host.h -- installs BEDROCK RACERS' PARENA rally-car rules into physics.h (rally_car.h).
 * The rules live in PARENA/stdlib/shankpit/rally_rules.prn, generated into rally_rules.c (do not edit it;
 * `make regen-rally-rules`). A host that races (apps/lobby, apps/server, the rally test) includes this header, links
 * rally_rules.c and calls rally_rules_install() once at startup. With nothing installed a rally car drives as an
 * ordinary buggy, so everything else that includes physics.h links unchanged. */
#ifndef SHANKPIT_RALLY_RULES_HOST_H
#define SHANKPIT_RALLY_RULES_HOST_H

#include "physics.h"

int rally_mass_kg(void);
int rally_wheel_radius_mm(void);
int rally_final_drive_milli(void);
int rally_gear_count(void);
int rally_gear_ratio_milli(int gear);
int rally_idle_rpm(void);
int rally_redline_rpm(void);
int rally_limiter_rpm(void);
int rally_torque_nm(int rpm);
int rally_drivetrain_eff_permille(void);
int rally_auto_gear(int gear, int rpm, int rpm_below, int throttle_pm);
int rally_shift_ticks(void);
int rally_launch_rpm(void);
int rally_surface_grip_permille(int surface);
int rally_surface_roll_permille(int surface);
int rally_inertia_permille(int overall_milli);
int rally_cda_milli(void);
int rally_brake_g_permille(void);
int rally_engine_brake_nm(void);
int rally_steer_lock_mdeg(int kmh);
int rally_handbrake_rear_grip_permille(void);
int rally_slide_recovery_permille(void);
int rally_steer_on_milli(void);
int rally_steer_off_milli(void);
int rally_power_side_cost_permille(void);
int rally_yaw_headroom_permille(int kmh);
int rally_low_speed_grip_permille(int kmh, int surface);
int rally_engine_drag_nm(int rpm);
int rally_engine_inertia_gm2(void);
int rally_idle_assist_nm(int rpm);
int rally_stall_rpm(void);
int rally_crank_ticks(void);
int rally_crank_pedal_permille(void);
int rally_bump_start_rpm(void);
int rally_clutch_capacity_nm(void);
int rally_clutch_engage_permille(int pedal_pm);
int rally_clutch_press_milli(void);
int rally_clutch_release_milli(void);
int rally_clutch_shift_pedal_permille(void);
int rally_overrev_rpm(void);
int rally_susp_step_milli(void);
int rally_susp_travel_milli(void);
int rally_susp_gravity_milli(void);
int rally_susp_droop_milli(void);
int rally_susp_spring_milli(void);
int rally_susp_damp_milli(void);
int rally_susp_bump_milli(void);
int rally_street_grip_permille(int kmh, int surface);
int rally_street_headroom_permille(int kmh);
int rally_street_power_cost_permille(void);

static const PhysRallyRules g_phys_rally_rules_parena = {
    rally_mass_kg, rally_wheel_radius_mm, rally_final_drive_milli, rally_gear_count, rally_gear_ratio_milli,
    rally_idle_rpm, rally_redline_rpm, rally_limiter_rpm, rally_torque_nm, rally_drivetrain_eff_permille,
    rally_auto_gear, rally_shift_ticks, rally_launch_rpm, rally_surface_grip_permille, rally_surface_roll_permille,
    rally_inertia_permille, rally_cda_milli, rally_brake_g_permille, rally_engine_brake_nm, rally_steer_lock_mdeg,
    rally_handbrake_rear_grip_permille, rally_slide_recovery_permille, rally_steer_on_milli, rally_steer_off_milli,
    rally_power_side_cost_permille, rally_yaw_headroom_permille, rally_low_speed_grip_permille,
    rally_engine_drag_nm, rally_engine_inertia_gm2, rally_idle_assist_nm, rally_stall_rpm, rally_crank_ticks,
    rally_crank_pedal_permille, rally_bump_start_rpm, rally_clutch_capacity_nm, rally_clutch_engage_permille,
    rally_clutch_press_milli, rally_clutch_release_milli, rally_clutch_shift_pedal_permille, rally_overrev_rpm,
    rally_susp_step_milli, rally_susp_travel_milli, rally_susp_gravity_milli, rally_susp_droop_milli, rally_susp_spring_milli, rally_susp_damp_milli,
    rally_susp_bump_milli, rally_street_grip_permille, rally_street_headroom_permille, rally_street_power_cost_permille,
};

static inline void rally_rules_install(void) { phys_set_rally_rules(&g_phys_rally_rules_parena); }

#endif /* SHANKPIT_RALLY_RULES_HOST_H */
