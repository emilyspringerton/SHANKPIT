/* vessel_rules_host.h -- installs the PARENA boat rules into vessel.h (SP-ARCH-VES-001 §1.5).
 * Rules live in PARENA/stdlib/shankpit/vessel_rules.prn, generated into vessel_rules.c (do not edit it;
 * scripts/gen_vessel_rules.sh, or `make regen-vessel-rules`). A host that floats boats (apps/server, apps/lobby)
 * includes this header, links vessel_rules.c, and calls vessel_rules_install() once at startup. With nothing
 * installed, vessel.h's built-in defaults are used, so a test that just includes vessel.h is unchanged. */
#ifndef SHANKPIT_VESSEL_RULES_HOST_H
#define SHANKPIT_VESSEL_RULES_HOST_H

#include "vessel.h"

/* PARENA-generated (vessel_rules.c) */
int vessel_archetype_count(void);
int vessel_mass_kg(int a);
int vessel_hull_height_mm(int a);
int vessel_beam_mm(int a);
int vessel_length_mm(int a);
int vessel_hull_hp(int a);
int vessel_probe_count(int a);
int vessel_probe_fwd_mm(int a, int i);
int vessel_probe_right_mm(int a, int i);
int vessel_probe_area_cm2(int a, int i);
int vessel_max_speed_cm_s(int a);
int vessel_thrust_n(int a);
int vessel_rudder_torque_nm(int a);
int vessel_rudder_authority_permille(int flow_cm_s);
int vessel_keel_grip_permille(int a);
int vessel_throttle_rate_permille(void);
int vessel_rudder_rate_permille(void);
int vessel_rudder_centre_permille(void);
int vessel_planing_scale_permille(int a);
int vessel_max_pitch_cdeg(int a);
int vessel_max_roll_cdeg(int a);
int vessel_angular_damp_permille(int a);
int vessel_capsize_hold_ticks(int a);
int vessel_capsize_recover_ticks(int a);
int vessel_substep_threshold_cm_s(int a);
int vessel_disconnect_throttle_decay_permille(void);
int vessel_mount_reach_mm(void);
int vessel_dismount_clearance_mm(void);
int vessel_deck_max(void);
int vessel_scene_sea_state(int scene);
int vessel_moored_count(int scene);
int vessel_moored_x_mm(int scene, int i);
int vessel_moored_z_mm(int scene, int i);
int vessel_moored_yaw_cdeg(int scene, int i);
int vessel_beached_grip_permille(int a);
int vessel_anchor_rode_mm(int a);
int vessel_anchor_spring_n_per_m(int a);
int vessel_anchor_damp_ns_per_m(int a);
int vessel_anchor_drop_speed_cm_s(int a);

static const VesselRules g_vessel_rules_parena = {
    vessel_archetype_count, vessel_mass_kg, vessel_hull_height_mm, vessel_beam_mm, vessel_length_mm, vessel_hull_hp,
    vessel_probe_count, vessel_probe_fwd_mm, vessel_probe_right_mm, vessel_probe_area_cm2,
    vessel_max_speed_cm_s, vessel_thrust_n, vessel_rudder_torque_nm, vessel_rudder_authority_permille,
    vessel_keel_grip_permille, vessel_throttle_rate_permille, vessel_rudder_rate_permille, vessel_rudder_centre_permille,
    vessel_planing_scale_permille, vessel_max_pitch_cdeg, vessel_max_roll_cdeg, vessel_angular_damp_permille,
    vessel_capsize_hold_ticks, vessel_capsize_recover_ticks, vessel_substep_threshold_cm_s,
    vessel_disconnect_throttle_decay_permille, vessel_mount_reach_mm, vessel_dismount_clearance_mm, vessel_deck_max,
    vessel_scene_sea_state, vessel_moored_count, vessel_moored_x_mm, vessel_moored_z_mm, vessel_moored_yaw_cdeg,
    vessel_beached_grip_permille, vessel_anchor_rode_mm, vessel_anchor_spring_n_per_m, vessel_anchor_damp_ns_per_m,
    vessel_anchor_drop_speed_cm_s,
};

/* Returns 0, or -1 if the PARENA table asks for more hulls or probes than the host holds (the defaults then stay). */
static inline int vessel_rules_install(void) { return vessel_set_rules(&g_vessel_rules_parena); }

#endif /* SHANKPIT_VESSEL_RULES_HOST_H */
