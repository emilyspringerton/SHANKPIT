/* bigo_tape.c -- see bigo_tape.h. What a BIG_O run is, as tables. To record one more thing: a line here, and nothing else (the
 * file names its own fields, so old tapes still play). */
#include "bigo_tape.h"
#include "bigo_diary.h"
#include "day_night_clock.h"
#include "shield_packs.h"
#include "witness_ai.h"
#include "../reflux/reflux_runtime.h"
#include <dirent.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir(p, 0755)
#endif

/* ---- what is written down --------------------------------------------------------------------------------------------------
 * F(struct, base, member, type, how exact, between). The ones that move come first: a row says which eighths of it changed. */
#define F_(S, B, m, T, K, H, N) { #m, (unsigned)offsetof(S, m), B, T, K, H, N }
#define I(m)      F_(S, 0, m, TAPE_I32, TAPE_WHOLE, TAPE_STEP, 0)
#define INTS(m, n)  F_(S, 0, m, TAPE_I32, TAPE_WHOLE, TAPE_STEP, n)
#define U8N(m, n) F_(S, 0, m, TAPE_U8, TAPE_WHOLE, TAPE_STEP, n)
#define MS(m)     F_(S, 0, m, TAPE_MS, 0, TAPE_STEP, 0)
#define MSN(m, n) F_(S, 0, m, TAPE_MS, 0, TAPE_STEP, n)
#define AT(m)     F_(S, 0, m, TAPE_F32, TAPE_PLACE, TAPE_LERP, 0)       /* a place that moves */
#define PUT(m)    F_(S, 0, m, TAPE_F32, TAPE_PLACE, TAPE_STEP, 0)       /* a place that does not */
#define ANG(m)    F_(S, 0, m, TAPE_F32, TAPE_ANGLE, TAPE_TURN, 0)
#define SH(m)     F_(S, 0, m, TAPE_F32, TAPE_SHARE, TAPE_LERP, 0)
#define SHS(m)    F_(S, 0, m, TAPE_F32, TAPE_SHARE, TAPE_STEP, 0)
/* the same from the second struct */
#define I1(m)     F_(S1, 1, m, TAPE_I32, TAPE_WHOLE, TAPE_STEP, 0)
#define SH1(m)    F_(S1, 1, m, TAPE_F32, TAPE_SHARE, TAPE_LERP, 0)
#define ANG1(m)   F_(S1, 1, m, TAPE_F32, TAPE_ANGLE, TAPE_TURN, 0)

int job_count(void);
typedef BigoTapeHands Hands;
#define S PlayerState
#define S1 Hands
static const TapeField HERO[] = {
    AT(x), AT(y), AT(z), ANG1(cam_yaw), ANG1(cam_pitch), SH(vx), SH(vy), SH(vz),
    SHS(in_fwd), SHS(in_strafe), I1(buttons), ANG(yaw), ANG(pitch), SH(run_phase), SH(run_weight), I(on_ground),
    I(is_shooting), SH(recoil_anim), I(attack_cooldown), I(reload_timer), I(hit_feedback), I(health), I(shield), I(ability_cooldown),
    I(current_weapon), INTS(ammo, MAX_WEAPONS), I1(take), I1(ult), I1(paused), SH1(zoom), I1(scent_ms), I1(clothes),
    I(active), I(scene_id), I(state), I(kills), MS(last_kill_time_ms), I(crouching), I(health_max), I(shield_regen_base), MS(shield_regen_at_ms), I(third_person),
    I(in_vehicle), I(vehicle_type), SHS(in_drive_fwd), SHS(in_drive_steer), I(storm_charges), I(katana_slash_timer), I(dash_timer), I(hammer_cast_ticks),
    MS(last_hit_time), MS(death_time_ms), MS(death_duration_ms), SHS(death_dir_x), SHS(death_dir_z), MS(stunned_until_ms), MS(spray_heal_ms),
    I(combat_text_damage), MS(combat_text_time), F_(S, 0, combat_text_type, TAPE_U8, 0, 0, 0), I(anim_override), I(weapon_gated), F_(S, 0, weapon_owned_mask, TAPE_I32, 0, 0, 0), SHS(body_scale),
    F_(S, 0, sword.seen, TAPE_U8, 0, 0, 0), F_(S, 0, sword.grade, TAPE_U8, 0, 0, 0), F_(S, 0, sword.legend, TAPE_U8, 0, 0, 0), I(sword.tired),
    I(cover.on), I(cover.kind), I(cover.way), I(cover.shot), I(cover.outward), SHS(cover.nx), SHS(cover.nz), PUT(cover.top), SH(cover.out), F_(S, 0, cover.gun, TAPE_F32, TAPE_SHARE, TAPE_LERP, 3), F_(S, 0, cover.reach, TAPE_F32, TAPE_SHARE, TAPE_STEP, 3),
    I(cover.climb), SH(cover.climb_at), ANG(cover.climb_yaw), F_(S, 0, cover.lip, TAPE_F32, TAPE_PLACE, TAPE_STEP, 3), I(cover.took), I(cover.overs), I(cover.ups), I(cover.left_it), I(cover.running), SH(cover.spent),
};
#undef S1
typedef struct { WitnessAiPuppet is; unsigned down_ms, frost_ms, rot_ms; int kit; } BodyMore;
#define S1 BodyMore
static const TapeField BODY[] = {
    AT(x), AT(y), AT(z), ANG(yaw), ANG(pitch), I(anim_override), I(on_ground), I(health),
    I(is_shooting), SHS(recoil_anim), I(hit_feedback), I(combat_text_damage), MS(combat_text_time), F_(S, 0, combat_text_type, TAPE_U8, 0, 0, 0), I(shield), MS(last_hit_time),
    I(active), I(scene_id), I(is_bot), I(state), I(current_weapon), I(reload_timer), I(crouching), I(in_vehicle), F_(S, 0, sword.seen, TAPE_U8, 0, 0, 0),
    I(vehicle_type), I(health_max), SHS(body_scale), I(forced_kit), MS(death_time_ms), MS(death_duration_ms), SHS(death_dir_x), SHS(death_dir_z), MS(stunned_until_ms),
    { "role", offsetof(S1, is.role1), 1, TAPE_I32, 0, 0, 0 }, { "strain", offsetof(S1, is.strain), 1, TAPE_I32, 0, 0, 0 }, { "owner", offsetof(S1, is.owner), 1, TAPE_I32, 0, 0, 0 },
    { "class", offsetof(S1, is.cls), 1, TAPE_I32, 0, 0, 0 }, { "prey", offsetof(S1, is.prey), 1, TAPE_I32, 0, 0, 0 }, { "hunger", offsetof(S1, is.hunger), 1, TAPE_F32, TAPE_WHOLE, 0, 0 },
    { "down_ms", offsetof(S1, down_ms), 1, TAPE_MS, 0, 0, 0 }, { "frost_ms", offsetof(S1, frost_ms), 1, TAPE_MS, 0, 0, 0 }, { "rot_ms", offsetof(S1, rot_ms), 1, TAPE_MS, 0, 0, 0 },
    { "look", offsetof(S1, is.avatar.sex_bias), 1, TAPE_I32, 0, 0, 8 }, { "coat", offsetof(S1, is.avatar.coat), 1, TAPE_U8, 0, 0, 3 },
    { "pants", offsetof(S1, is.avatar.pants), 1, TAPE_U8, 0, 0, 3 }, { "accent", offsetof(S1, is.avatar.accent), 1, TAPE_U8, 0, 0, 3 },
    { "dress", offsetof(S1, is.avatar.tone), 1, TAPE_I32, 0, 0, 8 }, { "kit", offsetof(S1, kit), 1, TAPE_I32, 0, 0, 0 },
};
#undef S1
#undef S
typedef struct { int mine, foe; unsigned wreck_ms; int home; } CarMore;
#define S BuggyState
#define S1 CarMore
static const TapeField CAR[] = {
    AT(x), AT(y), AT(z), ANG(yaw), ANG(pitch), ANG(roll), SH(rpm), SH(steer_wheel),
    SH(vx), SH(vy), SH(vz), SH(steer), SH(throttle), SH(slip), I(gear), I(health),
    I(active), I(id), I(scene_id), I(occupant_player_id), I(grounded), I(rally), I(livery), I(susp), I(braking), I(wheelspin), I(surface), I(stalled), I(shift_ticks), I(origin), I(street), I(boat), ANG(tow_yaw), ANG(tow_pitch),
    I1(mine), I1(foe), I1(home) /* (which ship of the roads it is) */, { "wreck_ms", offsetof(S1, wreck_ms), 1, TAPE_MS, 0, 0, 0 },
};
#undef S1
#undef S
#define S Projectile
static const TapeField SHOT[] = { AT(x), AT(y), AT(z), SHS(vx), SHS(vy), SHS(vz), I(active), I(owner_id), I(weapon), SHS(splash_radius), F_(S, 0, scene_id, TAPE_U8, 0, 0, 0) };
#undef S
#define S BigoClone
static const TapeField ALLY[] = { AT(x), AT(y), AT(z), ANG(yaw), I(hp), I(target), MS(next_bite_ms), I(going), I(active), I(kind), I(strain), I(power), MS(until_ms), MS(born_ms), I(max_hp), MS(held_ms), MS(slow_ms), MS(rot_ms) };
#undef S
#define S BigoBug
static const TapeField BUG[] = { AT(x), AT(y), AT(z), ANG(yaw), SH(moving), SHS(molt), I(hp), I(slot), I(instar), I(max_hp), MS(dead_ms) };
#undef S
#define S BigoRival
static const TapeField RIVAL[] = { AT(x), AT(y), AT(z), I(moving), I(horde), I(plan), I(dna), I(slot), I(strain), I(name), I(max_hp), I(cap), MS(born_ms), MS(dead_ms), MS(raise_ms), MS(ray_ms) };
#undef S
#define S BigoStrand
static const TapeField STRAND[] = { I(strain), PUT(x), PUT(y), PUT(z), MS(until_ms) };
#undef S
#define S BigoLump
static const TapeField LUMP[] = { I(amount), PUT(x), PUT(y), PUT(z), MS(until_ms) };
#undef S
#define S BigoThrow
static const TapeField THROW[] = { I(state), I(thrower), I(cargo), I(side), I(strain), I(dud), I(at), PUT(x0), PUT(y0), PUT(z0), PUT(x1), PUT(y1), PUT(z1), MS(t0), MS(t1) };
#undef S
#define S BigoCarThrow
static const TapeField TOSS[] = { I(state), I(thrower), I(car), I(side), I(dud), PUT(x0), PUT(y0), PUT(z0), PUT(x1), PUT(y1), PUT(z1), SHS(yaw), MS(t0), MS(t1) };
#undef S
#define S BigoFx
static const TapeField FX[] = { I(kind), PUT(x0), PUT(y0), PUT(z0), PUT(x1), PUT(y1), PUT(z1), SHS(radius), MS(start_ms), MS(end_ms) };
#undef S
#define S ShieldPack
static const TapeField PACK[] = { I(active), PUT(x), PUT(y), PUT(z) };
#undef S
#define S BigoRig
#define F2(m) F_(S, 0, m, TAPE_F32, TAPE_PLACE, TAPE_LERP, 2)
static const TapeField RIG[] = {
    AT(x), AT(y), AT(z), ANG(yaw), F2(foot_x), F2(foot_y), F2(foot_z), SH(crouch), ANG(lean), ANG(twist), SH(arm), ANG(aim_pitch), ANG(spin), AT(aim_x), AT(aim_y), AT(aim_z),
    I(hp), I(act), AT(mark_x), AT(mark_y), AT(mark_z), MS(mark_ms), I(state), I(slot), I(max_hp), I(mad), MS(state_ms), MS(act_ms), PUT(ring_x), PUT(ring_y), PUT(ring_z), PUT(ring_m), MS(ring_ms), I(kind_ring),
    MS(shook_ms), I(shook), MS(horn_ms), MS(dead_ms), I(steps), I(stomps), I(bursts), I(leaps), I(cell_x), I(cell_z), I(woken), I(killed), I(clears), INTS(cleared, BIGO_RIG_LOTS * 2),
};
#undef F2
#undef S
#define S BigoDuck
static const TapeField DUCK[] = {
    AT(x), AT(y), AT(z), ANG(yaw), I(hp), I(act), AT(line_x), AT(line_z), I(state), I(phase), I(slot), I(max_hp), MS(state_ms), MS(act_ms), MS(act_end_ms), MS(quack_ms), MS(pull_until_ms),
    MS(fear_until_ms), SHS(fear_dx), SHS(fear_dz), SHS(would_dx), SHS(would_dz), MS(resist_ms), MS(quacked_ms), U8N(whelp, MAX_CLIENTS), MSN(breath_ms, MAX_CLIENTS),
    MS(smoke_ms), PUT(smoke_x), PUT(smoke_y), PUT(smoke_z), I(blade), PUT(chair_x), PUT(chair_y), PUT(chair_z), MS(hurt_ms), MS(dead_ms), I(came), I(killed),
    I(laid), I(hatched), I(broken), I(quacks), I(resisted), I(yanks), I(pulled), I(pecks), I(lifts), I(spat),
};
#undef S
#define S BigoEgg
static const TapeField EGG[] = { I(state), I(hp), PUT(x), PUT(y), PUT(z), PUT(x0), PUT(y0), PUT(z0), MS(at_ms), MS(end_ms), I(black) };
#undef S
#define S BigoSpit
static const TapeField SPIT[] = { I(on), AT(x), AT(y), AT(z), SHS(vx), SHS(vz) };
#undef S
#define S BigoHound
#define DIR(m)   F_(S, 0, m, TAPE_F32, TAPE_DIR, TAPE_LERP, 0)
static const TapeField HOUND[] = {      /* a dog is its pose: what its motors made of it that tick is not worked out again */
    AT(at.x), AT(at.y), AT(at.z), DIR(at.qx), DIR(at.qy), DIR(at.qz), DIR(at.qw), F_(S, 0, at.q, TAPE_F32, TAPE_SHARE, TAPE_LERP, 12), ANG(look), ANG(nod), SH(jaw), SH(hum), I(steps), I(step_leg),
    I(state), I(slot), I(hp), I(max_hp), I(act), I(skill), MS(bite_ms), MS(leap_ms), MS(bark_ms), MS(hurt_ms), MS(dead_ms), INTS(leg_left, 4), I(bites), I(leaps), I(barks), I(falls), I(hurts),
};
#undef S
#define S BigoRaptor
static const TapeField RAPTOR[] = {      /* and a raptor the same, and a clip and how far into it: its neck, and all of it up a wall */
    AT(at.x), AT(at.y), AT(at.z), DIR(at.qx), DIR(at.qy), DIR(at.qz), DIR(at.qw), F_(S, 0, at.q, TAPE_F32, TAPE_SHARE, TAPE_LERP, GBIPED_JOINTS), SH(limbs),
    AT(x), AT(y), AT(z), ANG(yaw), ANG(phase), ANG(pitch), ANG(lean), ANG(look), ANG(nod), SH(v), SH(mix), SH(swing), ANG(was_phase), I(clip), I(was_clip), I(steps),
    I(state), I(slot), I(hp), I(max_hp), I(act), I(move), I(bitten), MS(hurt_ms), MS(dead_ms), MS(call_ms), I(calls), I(snarls), I(hurts), I(leaps), I(bites), I(dodges), I(vaults), I(climbs),
};
#undef DIR
#undef S
#define S BigoShark
static const TapeField SHARK[] = {      /* a tigershark: a place, a clip and how far into it; how it lies in the water; the ring */
    AT(x), AT(y), AT(z), ANG(yaw), ANG(phase), ANG(pitch), ANG(lean), ANG(look), ANG(nod), ANG(roll), SH(v), SH(mix), SH(swing), SH(prone), SH(under), ANG(was_phase), I(clip), I(was_clip), I(steps),
    I(state), I(slot), I(hp), I(max_hp), I(act), I(move), I(sea), I(seat), I(wild), PUT(ring_x), PUT(ring_y), PUT(ring_z), MS(ring_ms), MS(land_ms), MS(hurt_ms), MS(dead_ms), MS(roar_ms),
    I(roars), I(hurts), I(bites), I(claws), I(slams), I(leaps), I(splashes), I(dives), I(rams),
};
#undef S
#define S SquadMan
static const TapeField SQUAD[] = { I(slot), I(kit), I(job), I(say), MS(say_ms), MS(job_ms), AT(aim_x), AT(aim_y), AT(aim_z), MS(aim_ms) };
#undef S
#define S SquadNade
static const TapeField NADE[] = { I(on), AT(x), AT(y), AT(z), PUT(to_x), PUT(to_y), PUT(to_z), MS(blow_ms), MS(thrown_ms), I(rests), I(bounces) };
#undef S
#define S BigoHeli
static const TapeField HELI[] = {
    AT(x), AT(y), AT(z), ANG(yaw), ANG(pitch), ANG(bank), AT(aim_x), AT(aim_y), AT(aim_z), AT(spot_x), AT(spot_y), AT(spot_z), I(hp), I(rounds), I(act), MS(act_ms),
    I(state), I(slot), I(max_hp), I(level), I(sees), I(lit), MS(state_ms), MS(hurt_ms), MS(dead_ms), I(launched), I(came), I(killed),
};
#undef S
#define S HeliBolt
static const TapeField BOLT[] = { I(on), AT(x), AT(y), AT(z), PUT(x0), PUT(y0), PUT(z0), PUT(to_x), PUT(to_y), PUT(to_z), MS(t0), MS(t1) };
#undef S
#define S BigoFare
static const TapeField FARE[] = { AT(x), AT(y), AT(z), ANG(yaw), SH(back), I(ms), I(state), I(tier), I(look), I(glad), PUT(stand_x), PUT(stand_y), PUT(stand_z), PUT(ring_x), PUT(ring_z), PUT(to_x), PUT(to_y), PUT(to_z), I(metres) };
#undef S
#define S BigoTaxi
static const TapeField TAXI[] = {
    AT(x), AT(y), AT(z), ANG(yaw), I(kmh), I(left_ms), I(riding), I(car), I(all_ms), I(at_wheel), I(kind), I(done), I(streak), I(best_streak), I(late), I(lost), I(xp), I(score),
    I(last), I(last_xp), I(last_mood), I(last_ago),
};
#undef S
#define S BigoIsles
static const TapeField ISLE[] = {
    I(at), I(kind), I(ring), I(a), I(b), MS(at_ms), I(on_x), MS(dig_ms), PUT(x), PUT(y), PUT(z), MS(chest_ms), PUT(cx), PUT(cy), PUT(cz), ANG(cyaw), I(cash), I(gun),
    I(map), I(map_a), I(map_b), PUT(map_x), PUT(map_z), INTS(dug, BIGO_DUG_MAX), I(dug_n), INTS(drunk, 32), I(drunk_n), I(guards),
};
#undef S
typedef struct { int on; WitnessAiPheromoneView v; } Scent;
#define S Scent
static const TapeField SCENT[] = { AT(v.x), AT(v.y), AT(v.z), SHS(v.spin), I(on), I(v.landed), SHS(v.age_s), SHS(v.detect_radius) };
#undef S
#define S DayNightClock
static const TapeField SKY[] = { I(minutes), I(start_minute), I(weather), I(weather_ends) };
#undef S
#define S BigoRun
static const TapeField RUN[] = {
    I(phase), I(kills), I(xp), I(level), I(flow), I(score), I(biomatter), SHS(jet_fuel),
    I(jet_on), I(jet_want), SHS(still_ms), MS(held_ms), I(ambush), MS(next_public_ms), I(xp_c), I(flow_c),
    MS(start_ms), MS(end_ms), MS(now_ms), I(best_score), I(ult), INTS(choices, BIGO_OFFERS), I(choice_count), I(offer_from), I(offer_powers), I(pending_levels), I(pending_notes),
    INTS(part, BIGO_PART_COUNT), I(last_part), U8N(have, BIGO_CARD_COUNT), I(last_card), MSN(next_fire_ms, BIGO_WEAPONS), MS(vat_regrow_ms), I(max_hp),
    MS(borrowed_until_ms), I(borrowed_from), I(shield_was), I(breaker_kills), MS(blood_ms), I(grave_count), I(mark), MS(mark_until_ms), I(bomb_car),
    INTS(dna, BIGO_STRAINS), INTS(spliced, BIGO_STRAINS), INTS(harvested, BIGO_STRAINS), MSN(strain_seen_ms, BIGO_STRAINS), I(seen_strain), I(rivals_came), I(rivals_killed),
    MS(frost_until_ms), MS(rot_until_ms), I(biomatter_plus), MS(biomatter_ms), I(brood_raised), I(cars_thrown), I(throws_yours), I(throws_theirs), I(throws_spoiled), I(bowled),
    I(launcher), I(launcher_drop.strain), PUT(launcher_drop.x), PUT(launcher_drop.y), PUT(launcher_drop.z), SHS(climbed_ms), INTS(card_used, BIGO_CARD_COUNT),
    MS(freeze_until_ms), MS(will_until_ms), I(will_tier), I(will_hp), I(bugs_spawned), I(bugs_killed), I(bug_molts), I(bug_meals), I(risen),
    INTS(shots, BIGO_SHOT_KINDS), I(clone_bites), I(crates), I(shrines), I(fx_head), MS(toast_until_ms), I(packs_dropped), I(packs_taken), PUT(pack_x), PUT(pack_y), PUT(pack_z),
    I(music_going), I(music_chase), I(men_level), I(men_on), I(men_due), I(men_squads), I(citizens_killed), I(men_killed), I(men_shots), I(hp_men), I(squad.threw), I(squad.clangs), I(squad.broke), MS(rig_hit_ms), MS(duck_hit_ms), MS(heli_hit_ms), MS(shark_hit_ms), I(legend),
    { "cars_rammed", offsetof(S, cars.rammed), 0, TAPE_I32, 0, 0, 0 }, { "cars_wrecked", offsetof(S, cars.wrecked), 0, TAPE_I32, 0, 0, 0 },
    { "toast", offsetof(S, toast), 0, TAPE_U8, 0, 0, 80 },
};
#undef S
/* what STORY adds to a run. Where the house, the door and the noodle shop are is not here: the city has them (bigo_story_stage) */
#define S BigoStory
#define HIM(NAME, m, T, C) { NAME, (unsigned)offsetof(S, counsel.him.look.m), 0, T, 0, 0, C }
static const TapeField STORY[] = {
    I(on), I(day), I(money), I(money_plus), MS(money_ms), I(owns), I(heat), I(stars), MS(star_ms), I(blind), PUT(last_x), PUT(last_z),
    I(at), I(sign), I(open), I(what), INTS(shelf, BIGO_SHELF), I(no_ms_good), MS(no_ms), I(car), I(fares), I(deaths), I(did),
    I(job.next), I(job.on), I(job.state), I(job.say), I(job.say_n), MS(job.say_ms), MS(job.ask_ms), MS(job.flash_ms), MS(job.open_ms), MS(job.end_ms), I(job.end), I(job.end_job), I(job.end_pay),
    I(lab), I(job.who), PUT(job.way_x), PUT(job.way_z), I(job.way_side),
    I(counsel.open), I(counsel.stage), I(counsel.shown), I(counsel.had), MS(counsel.shell_ms), MS(counsel.paid_ms), MS(counsel.shot_ms),
    AT(counsel.him.wx), AT(counsel.him.wy), AT(counsel.him.wz), ANG(counsel.him.yaw), I(counsel.him.foe),
    HIM("him_look", sex_bias, TAPE_I32, 8), HIM("him_coat", coat, TAPE_U8, 3), HIM("him_pants", pants, TAPE_U8, 3), HIM("him_accent", accent, TAPE_U8, 3), HIM("him_dress", tone, TAPE_I32, 8),
};
#undef HIM
#undef S
#define N(a) (int)(sizeof a / sizeof *a)
enum { T_HERO, T_BODY, T_CAR, T_SHOT, T_RUN, T_ALLY, T_BUG, T_RIVAL, T_STRAND, T_LUMP, T_THROW, T_TOSS, T_FX, T_PACK, T_SCENT, T_SKY, T_RIG, T_DUCK, T_EGG, T_SPIT, T_TAXI, T_FARE, T_ISLE, T_HOUND, T_RAPTOR, T_SQUAD, T_NADE, T_HELI, T_BOLT, T_SHARK, T_STORY, T_ALL };
static const TapeTable TABLES[T_ALL] = {
    { "hero", 1, 1, HERO, N(HERO), NULL },             { "body", MAX_CLIENTS, 0, BODY, N(BODY), "active" },
    { "car", MAX_BUGGIES, 0, CAR, N(CAR), "active" },  { "shot", MAX_PROJECTILES, 0, SHOT, N(SHOT), "active" },
    { "run", 1, 0, RUN, N(RUN), NULL },                { "ally", BIGO_CLONES_MAX, 0, ALLY, N(ALLY), "active" },
    { "bug", BIGO_BUGS_MAX, 0, BUG, N(BUG), "slot" },  { "rival", BIGO_RIVALS_MAX, 0, RIVAL, N(RIVAL), "slot" },
    { "strand", BIGO_STRANDS_MAX, 0, STRAND, N(STRAND), "strain" }, { "lump", BIGO_LUMPS_MAX, 0, LUMP, N(LUMP), "amount" },
    { "throw", BIGO_THROWS_MAX, 0, THROW, N(THROW), "state" },      { "toss", 1, 0, TOSS, N(TOSS), "state" },
    { "fx", BIGO_FX_MAX, 0, FX, N(FX), "kind" },       { "pack", SHIELD_PACK_MAX, 0, PACK, N(PACK), "active" },
    { "scent", 4, 0, SCENT, N(SCENT), "on" },          { "sky", 1, 0, SKY, N(SKY), NULL },
    { "rig", 1, 0, RIG, N(RIG), "state" },
    { "duck", 1, 0, DUCK, N(DUCK), "state" },          { "egg", BIGO_EGGS_MAX, 0, EGG, N(EGG), "state" },
    { "spit", BIGO_SPITS_MAX, 0, SPIT, N(SPIT), "on" },
    { "taxi", 1, 0, TAXI, N(TAXI), NULL },             { "fare", BIGO_FARES_MAX, 0, FARE, N(FARE), "state" },
    { "isle", 1, 0, ISLE, N(ISLE), NULL },             { "hound", BIGO_HOUNDS_MAX, 0, HOUND, N(HOUND), "state" },
    { "raptor", BIGO_RAPTORS_MAX, 0, RAPTOR, N(RAPTOR), "state" },
    { "squad", SQUAD_MAX, 0, SQUAD, N(SQUAD), "slot" }, { "nade", SQUAD_NADES, 0, NADE, N(NADE), "on" },
    { "heli", 1, 0, HELI, N(HELI), "state" }, { "bolt", HELI_BOLTS, 0, BOLT, N(BOLT), "on" },
    { "shark", BIGO_SHARKS_MAX, 0, SHARK, N(SHARK), "state" }, { "story", 1, 0, STORY, N(STORY), "on" },
};
enum { E_BUILT, E_HIT, E_BLAST, E_BOOM, E_TOOK, E_REFLUX, E_ALL };
#define P TAPE_PLACE
#define W TAPE_WHOLE
#define D TAPE_DIR
static const TapeEvent EVENTS[E_ALL] = {
    { "built", 3, { "x", "z", "stream" }, { P, P, W } },                                                    /* the city, around here */
    { "hit", 7, { "ox", "oy", "oz", "dx", "dy", "dz", "weapon" }, { P, P, P, D, D, D, W } },                /* a shot's line at the world */
    { "blast", 7, { "x", "y", "z", "radius", "damage", "weapon", "quiet" }, { P, P, P, P, W, W, W } },       /* it breaks brick */
    { "boom", 5, { "x", "y", "z", "radius", "weapon" }, { P, P, P, P, W } },                                 /* a fireball to look at */
    { "took", 2, { "hi", "lo" }, { W, W } },                                                                 /* a crate or a shrine, by its id in two halves */
    { "reflux", 4, { "type", "a", "b", "c" }, { W, W, W, W } },                                              /* what the mods told each other */
};
#undef P
#undef W
#undef D

/* ---- recording ------------------------------------------------------------------------------------------------------------- */
static struct { TapeOut out; int on, due, taken, reflux; char path[128]; unsigned seed, dead_ms, now_ms, note_ms; int played_ms, story, minute; BigoDiary day; } R;

int bigo_tape_rolling(void) { return R.on; }

static char last_kept[128];
const char *bigo_tape_path(void) { return R.on ? R.path : NULL; }
const char *bigo_tape_last(void) { return !R.on && last_kept[0] ? last_kept : NULL; }
void bigo_tape_beside(const char *path, const char *ext, char *out, int size) {
    size_t n = strlen(path); if (n > 5 && !strcmp(path + n - 5, ".tape")) n -= 5;
    snprintf(out, (size_t)size, "%.*s%s", (int)n, path, ext);
}
int bigo_tape_remove(const char *dir, const char *file) {
    char p[320], b[320]; size_t n = strlen(file);
    if (n < 6 || strcmp(file + n - 5, ".tape") || strchr(file, '/') || strchr(file, '\\')) return 0;      /* a tape of this shelf, and nothing else */
    snprintf(p, sizeof p, "%s/%s", dir, file);
    if ((R.on && !strcmp(p, R.path)) || remove(p)) return 0;
    bigo_tape_beside(p, BIGO_TAPE_PICTURE, b, (int)sizeof b); remove(b); bigo_tape_beside(p, BIGO_TAPE_KEEP, b, (int)sizeof b); remove(b); bigo_tape_beside(p, BIGO_TAPE_NOTE, b, (int)sizeof b); remove(b);
    return 1;
}
static int kept(const char *tape) { char b[320]; struct stat st; bigo_tape_beside(tape, BIGO_TAPE_KEEP, b, (int)sizeof b); return !stat(b, &st); }
int bigo_tape_keep(const char *dir, const char *file, int on) {
    char p[320], b[320]; size_t n = strlen(file); struct stat st; FILE *f;
    if (n < 6 || strcmp(file + n - 5, ".tape") || strchr(file, '/') || strchr(file, '\\')) return 0;
    snprintf(p, sizeof p, "%s/%s", dir, file); if (stat(p, &st)) return 0;
    bigo_tape_beside(p, BIGO_TAPE_KEEP, b, (int)sizeof b);
    if (!on) { remove(b); return !kept(p); }
    if ((f = fopen(b, "wb")) == NULL) return 0;
    return !fclose(f);
}
/* a day of STORY says so in its name, so that nobody has to open it to know */
#define DAY_MARK "_day"
/* past PARENA's tape-keep-mb the oldest go, of STORY's days or of ARCADE's runs: a tape is named for when it began, so the names are in order */
static void make_room(const char *dir, int story) {
    enum { MANY = 4000 };
    static char name[MANY][48]; static long size[MANY]; int n = 0; double all = 0;
    DIR *d = opendir(dir); struct dirent *e; char p[320];
    if (!d) return;
    while ((e = readdir(d)) != NULL && n < MANY) {
        size_t len = strlen(e->d_name); struct stat st;
        if (len < 6 || len >= sizeof name[0] || strcmp(e->d_name + len - 5, ".tape") || (strstr(e->d_name, DAY_MARK) != NULL) != story) continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (stat(p, &st) || kept(p)) continue;
        int i = n++;
        for (; i > 0 && strcmp(name[i - 1], e->d_name) > 0; i--) { memcpy(name[i], name[i - 1], sizeof name[0]); size[i] = size[i - 1]; }
        snprintf(name[i], sizeof name[0], "%.47s", e->d_name); size[i] = (long)st.st_size; all += (double)st.st_size;
    }
    closedir(d);
    for (int i = 0; i < n && all > (double)tape_keep_mb(story) * 1048576.0; i++) {
        if (bigo_tape_remove(dir, name[i])) printf("[TAPE] past %d MB: the oldest %s goes, %s\n", tape_keep_mb(story), story ? "day" : "run", name[i]);
        all -= (double)size[i];
    }
}

static int start(const char *dir, unsigned seed, int kind, const char *who, int day, int minute, float x, float z, unsigned now_ms) {
    char head[320], story[96] = ""; time_t t = time(NULL); struct tm *lt = localtime(&t);
    if (R.on) bigo_tape_stop(NULL, BIGO_TAPE_LEFT);
    memset(&R, 0, sizeof R); last_kept[0] = 0;
    if (!strncmp(dir, "var/", 4)) make_dir("var");
    make_dir(dir);
    make_room(dir, day > 0);
    char when[32] = "0", mark[24] = "";
    if (day > 0) { snprintf(mark, sizeof mark, DAY_MARK "%d", day % 100000); snprintf(story, sizeof story, "day %d\nminute %d\nhome %.1f %.1f\n", day, minute, x, z); }
    if (lt) strftime(when, sizeof when, "%Y%m%d_%H%M%S", lt);
    snprintf(R.path, sizeof R.path, "%.64s/%s_%08x%s.tape", dir, when, seed, mark);
    snprintf(head, sizeof head, "game BIG_O\nseed %08x\nkind %d\nsea %u\nisles 1\nkerbs 1\ncampus 1\npark 1\nbegan %lld\nwho %.32s\ntick_ms 16\n%s", seed, kind, now_ms % 3600000u, (long long)t, who, story);      /* sea: where in their hour the waves are */
    if (!tape_out_open(&R.out, R.path, TABLES, T_ALL, EVENTS, E_ALL, head, now_ms)) { printf("[TAPE] cannot write %s: this run is not recorded\n", R.path); return 0; }
    R.on = 1; R.seed = seed; R.now_ms = now_ms; R.reflux = reflux_host_total_dispatched(); R.story = day > 0; R.minute = minute; R.note_ms = now_ms;
    reflux_host_dispatch(tape_act_started(), (int)seed, 0, 0);
    return 1;
}
int bigo_tape_start(const char *dir, unsigned seed, int kind, const char *who, unsigned now_ms) { return start(dir, seed, kind, who, 0, 0, 0, 0, now_ms); }
int bigo_tape_start_day(const char *dir, unsigned seed, int kind, const char *who, int day, int minute, float x, float z, unsigned now_ms) { return start(dir, seed, kind, who, day > 0 ? day : 1, minute, x, z, now_ms); }
/* the last line, as it is now */
static int last_line(char *s, int size, const BigoRun *r, int why) {
    int ms = R.out.clock - R.out.start, n = snprintf(s, (size_t)size, "ms %d kills %d level %d score %d why %d", ms, r ? r->kills : 0, r ? r->level + 1 : 0, r ? r->score : 0, why); const BigoDiary *d = &R.day;
    if (R.story && n > 0 && n < size) n += snprintf(s + n, (size_t)(size - n), " day %d minute %d earned %d stars %d fares %d job %d down %d dug %d isle %d bought %d", d->day, R.minute, d->earned, d->most, d->paid, d->done, d->down, d->digs, d->isles, d->bought);
    return ms;
}
static void note(const BigoRun *r) {
    char s[240], b[160]; FILE *f; bigo_tape_beside(R.path, BIGO_TAPE_NOTE, b, (int)sizeof b);
    last_line(s, (int)sizeof s, r, 0);
    if ((f = fopen(b, "wb")) != NULL) { fprintf(f, "%s\n", s); fclose(f); }
}
void bigo_tape_tick(unsigned now_ms) {
    if (!R.on) return;
    R.now_ms = now_ms;
    R.due = tape_out_tick(&R.out, now_ms);
}
static void event(int e, const float *a) { if (R.on) tape_out_event(&R.out, e, a); }
void bigo_tape_built(float x, float z, int stream) { const float a[] = { x, z, (float)stream }; event(E_BUILT, a); }
void bigo_tape_hit(float ox, float oy, float oz, float dx, float dy, float dz, int weapon) { const float a[] = { ox, oy, oz, dx, dy, dz, (float)weapon }; event(E_HIT, a); }
void bigo_tape_blast(float x, float y, float z, float radius, int damage, int weapon, int quiet) { const float a[] = { x, y, z, radius, (float)damage, (float)weapon, (float)quiet }; event(E_BLAST, a); }
void bigo_tape_boom(float x, float y, float z, float radius, int weapon) { const float a[] = { x, y, z, radius, (float)weapon }; event(E_BOOM, a); }

void bigo_tape_world(const ServerState *s, const BigoRun *r, const BigoCity *c, const BigoTapeHands *h) {
    if (!R.on) return;
    TapeOut *o = &R.out;
#define ROW(t, slot, a, b) do { const void *const base_[TAPE_BASES] = { a, b, NULL }; tape_out_row(o, t, slot, base_); } while (0)
    ROW(T_HERO, 0, &s->players[0], h);
    if (r->phase == BIGO_PHASE_PLAY) R.played_ms = (int)(R.now_ms - r->start_ms);
    for (int n = 0; c && R.taken < c->taken_count && n < 60; R.taken++, n++) { const float a[] = { (float)(c->taken[R.taken] >> 16), (float)(c->taken[R.taken] & 65535u) }; event(E_TOOK, a); }
    {   /* the mods' own log goes by: it holds 256 */
        int all = reflux_host_total_dispatched(), old = reflux_host_oldest_abs();
        if (R.reflux < old) R.reflux = old;
        for (; R.reflux < all; R.reflux++) {
            int i = reflux_host_index_for_abs(R.reflux);
            const float a[] = { (float)reflux_host_action_type_at(i), (float)reflux_host_action_a_at(i), (float)reflux_host_action_b_at(i), (float)reflux_host_action_c_at(i) };
            if (i >= 0) event(E_REFLUX, a);
        }
    }
    if (!R.due) return;
    tape_out_world(o);
    ROW(T_RUN, 0, r, NULL);
    for (int i = 1; i < MAX_CLIENTS; i++) {
        BodyMore m; memset(&m, 0, sizeof m);
        if (s->players[i].active) { witness_ai_look(i, &m.is); m.down_ms = r->z_down_ms[i]; m.frost_ms = r->z_frost_ms[i]; m.rot_ms = r->z_rot_ms[i]; m.kit = r->squad.look[i]; }
        ROW(T_BODY, i, &s->players[i], &m);
    }
    for (int i = 0; i < MAX_BUGGIES; i++) { CarMore m = { r->cars.mine[i], r->cars.foe[i], r->cars.wreck_ms[i], (int)r->cars.home[i] }; ROW(T_CAR, i, &s->buggies[i], &m); }
    for (int i = 0; i < MAX_PROJECTILES; i++) ROW(T_SHOT, i, &s->projectiles[i], NULL);
    for (int i = 0; i < BIGO_CLONES_MAX; i++) ROW(T_ALLY, i, &r->clones[i], NULL);
    for (int i = 0; i < BIGO_BUGS_MAX; i++) ROW(T_BUG, i, &r->bugs[i], NULL);
    for (int i = 0; i < BIGO_RIVALS_MAX; i++) ROW(T_RIVAL, i, &r->rivals[i], NULL);
    for (int i = 0; i < BIGO_STRANDS_MAX; i++) ROW(T_STRAND, i, &r->strands[i], NULL);
    for (int i = 0; i < BIGO_LUMPS_MAX; i++) ROW(T_LUMP, i, &r->lumps[i], NULL);
    for (int i = 0; i < BIGO_THROWS_MAX; i++) ROW(T_THROW, i, &r->throws[i], NULL);
    ROW(T_TOSS, 0, &r->car_throw, NULL);
    for (int i = 0; i < BIGO_FX_MAX; i++) ROW(T_FX, i, &r->fx[i], NULL);
    for (int i = 0; i < SHIELD_PACK_MAX; i++) ROW(T_PACK, i, shield_packs_get(i), NULL);
    for (int i = 0; i < 4; i++) { Scent v; memset(&v, 0, sizeof v); v.on = witness_ai_pheromone_view(i, &v.v); ROW(T_SCENT, i, &v, NULL); }
    ROW(T_SKY, 0, &s->story_clock, NULL);
    ROW(T_RIG, 0, &r->rig, NULL);
    ROW(T_DUCK, 0, &r->duck, NULL);
    for (int i = 0; i < BIGO_EGGS_MAX; i++) ROW(T_EGG, i, &r->duck.eggs[i], NULL);
    for (int i = 0; i < BIGO_SPITS_MAX; i++) ROW(T_SPIT, i, &r->duck.spits[i], NULL);
    ROW(T_TAXI, 0, &r->taxi, NULL);
    for (int i = 0; i < BIGO_FARES_MAX; i++) ROW(T_FARE, i, &r->taxi.fare[i], NULL);
    ROW(T_ISLE, 0, &r->isles, NULL);
    for (int i = 0; i < BIGO_HOUNDS_MAX; i++) ROW(T_HOUND, i, &r->hounds.dog[i], NULL);
    for (int i = 0; i < BIGO_RAPTORS_MAX; i++) ROW(T_RAPTOR, i, &r->raptors.one[i], NULL);
    for (int i = 0; i < BIGO_SHARKS_MAX; i++) ROW(T_SHARK, i, &r->sharks.one[i], NULL);
    for (int i = 0; i < SQUAD_MAX; i++) ROW(T_SQUAD, i, &r->squad.man[i], NULL);
    for (int i = 0; i < SQUAD_NADES; i++) ROW(T_NADE, i, &r->squad.nade[i], NULL);
    ROW(T_HELI, 0, &r->heli, NULL);
    for (int i = 0; i < HELI_BOLTS; i++) ROW(T_BOLT, i, &r->heli.bolt[i], NULL);
    ROW(T_STORY, 0, &r->story, NULL);
#undef ROW
    bigo_diary_look(&R.day, r, NULL, 0); R.minute = day_night_clock_minute_of_day(&s->story_clock);
    if (R.now_ms - R.note_ms >= (unsigned)tape_note_ms()) { R.note_ms = R.now_ms; note(r); }
    if (r->phase != BIGO_PHASE_DEAD) R.dead_ms = 0; else if (!R.dead_ms) R.dead_ms = R.now_ms;
    if (o->failed) { bigo_tape_stop(r, BIGO_TAPE_DISK); return; }
    if (R.dead_ms && tape_over((int)(R.now_ms - R.dead_ms))) bigo_tape_stop(r, BIGO_TAPE_DIED);
}
const char *bigo_tape_stop(const BigoRun *r, int why) {
    char *const path = last_kept;
    char end[240], b[160];
    if (!R.on) return NULL;
    R.on = 0; path[0] = 0;
    int ms = last_line(end, (int)sizeof end, r, why);
    long bytes = tape_out_close(&R.out, end);
    bigo_tape_beside(R.path, BIGO_TAPE_NOTE, b, (int)sizeof b); if (bytes >= 0) remove(b);
    if (R.played_ms < tape_worth_ms(R.story)) { remove(R.path); remove(b); bigo_tape_beside(R.path, BIGO_TAPE_PICTURE, b, (int)sizeof b); remove(b); return NULL; }
    snprintf(path, sizeof last_kept, "%s", R.path);
    if (bytes < 0) printf("[TAPE] the disk is full: %s stops short\n", path);
    else printf("[TAPE] saved %s: %d s, %ld KB\n", path, ms / 1000, bytes / 1024);
    reflux_host_dispatch(tape_act_saved(), (int)R.seed, ms, r ? r->score : 0);
    return path;
}

/* ---- playing ------------------------------------------------------------------------------------------------------------------ */
static TapeIn Q;
static int g_open;

int bigo_tape_open(const char *path, unsigned *seed) {
    bigo_tape_close();
    if (!tape_in_open(&Q, path, TABLES, T_ALL, EVENTS, E_ALL)) return 0;
    if (strcmp(tape_in_head(&Q, "game"), "BIG_O")) { tape_in_close(&Q); return 0; }
    *seed = (unsigned)strtoul(tape_in_head(&Q, "seed"), NULL, 16);
    g_open = 1;
    witness_ai_puppets(1);
    reflux_host_dispatch(tape_act_played(), (int)*seed, 0, 0);
    return 1;
}
int bigo_tape_kind(void) { const char *k = g_open ? tape_in_head(&Q, "kind") : NULL, *w; int kind = k && *k ? atoi(k) : 0; w = g_open ? tape_in_head(&Q, "sea") : NULL; if (!w || !*w) return kind | BIGO_KIND_DRY; w = tape_in_head(&Q, "isles"); if (!w || !*w) return kind | BIGO_KIND_NO_ISLES; w = tape_in_head(&Q, "kerbs"); if (!w || !*w) return kind | BIGO_KIND_BARE; w = tape_in_head(&Q, "campus"); if (!w || !*w) return kind | BIGO_KIND_NO_CAMPUS; w = tape_in_head(&Q, "park"); return kind | (w && *w ? 0 : BIGO_KIND_NO_PARK); }      /* (one that does not say is from before there were kinds, or before there was water) */
unsigned bigo_tape_sea_ms(int at_ms) { const char *w = g_open ? tape_in_head(&Q, "sea") : NULL; return ((w && *w ? (unsigned)strtoul(w, NULL, 10) : 0u) + (unsigned)(at_ms > 0 ? at_ms : 0)) % 3600000u; }
int bigo_tape_day(float *x, float *z) {
    int day = g_open ? atoi(tape_in_head(&Q, "day")) : 0;
    if (day > 0 && (!x || !z || sscanf(tape_in_head(&Q, "home"), "%f %f", x, z) == 2)) return day;
    if (x) *x = 0.0f;
    if (z) *z = 0.0f;
    return day;
}
void bigo_tape_close(void) { if (!g_open) return; g_open = 0; tape_in_close(&Q); witness_ai_puppets(0); }

void bigo_tape_took(BigoCity *c, const TapeHappened *h) {
    unsigned id = (unsigned)h->arg[0] << 16 | (unsigned)h->arg[1];
    if (c->taken_count < BIGO_CITY_TAKEN_MAX) c->taken[c->taken_count++] = id;
    for (int i = 0; i < c->pickup_count; i++) if (c->pickups[i].id == id) c->pickups[i].taken = 1;
    for (int i = 0; i < c->pump_count; i++) if (c->pumps[i].id == id) c->pumps[i].gone = 1;
}
int bigo_tape_goto(int at_ms, const TapeKeep *from) { return g_open && tape_in_goto(&Q, from, Q.start + (at_ms > 0 ? at_ms : 0)); }
int bigo_tape_read_open(TapeIn *in, const char *path) {
    if (!tape_in_open(in, path, TABLES, T_ALL, EVENTS, E_ALL)) return 0;
    if (!strcmp(tape_in_head(in, "game"), "BIG_O")) return 1;
    tape_in_close(in); return 0;
}
int bigo_tape_read_run(TapeIn *in, BigoRun *r) {
    void *const run[TAPE_BASES] = { r, NULL, NULL }, *const rig[TAPE_BASES] = { &r->rig, NULL, NULL }, *const duck[TAPE_BASES] = { &r->duck, NULL, NULL }, *const story[TAPE_BASES] = { &r->story, NULL, NULL }, *const isle[TAPE_BASES] = { &r->isles, NULL, NULL }, *const taxi[TAPE_BASES] = { &r->taxi, NULL, NULL };
    int ok = tape_in_row(in, T_RUN, 0, run, 0u);
    tape_in_row(in, T_RIG, 0, rig, 0u); tape_in_row(in, T_DUCK, 0, duck, 0u);
    tape_in_row(in, T_STORY, 0, story, 0u); tape_in_row(in, T_ISLE, 0, isle, 0u); tape_in_row(in, T_TAXI, 0, taxi, 0u);
    return ok;
}
int bigo_tape_read_hero(TapeIn *in, PlayerState *p, int *minute) {
    DayNightClock sky; memset(&sky, 0, sizeof sky); void *const hero[TAPE_BASES] = { p, NULL, NULL }, *const clock[TAPE_BASES] = { &sky, NULL, NULL };
    tape_in_row(in, T_SKY, 0, clock, 0u); if (minute) *minute = ((day_night_clock_minute_of_day(&sky) % 1440) + 1440) % 1440;
    return tape_in_row(in, T_HERO, 0, hero, 0u);
}
int bigo_tape_read_told(TapeIn *in, TapeHappened *h) {
    if (!tape_in_happened(in, h)) return BIGO_TOLD_NOTHING;
    switch (h->kind) { case E_BUILT: return BIGO_TOLD_BUILT; case E_HIT: return BIGO_TOLD_HIT; case E_BLAST: return BIGO_TOLD_BLAST; case E_TOOK: return BIGO_TOLD_TOOK; default: return BIGO_TOLD_OTHER; }
}

int bigo_tape_play(int at_ms, unsigned now_ms, ServerState *s, BigoRun *r, BigoCity *c, BigoTapeHands *h, const BigoTapeStage *stage) {
    TapeHappened e;
    if (!g_open) return 0;
    const unsigned zero = now_ms - (unsigned)(Q.start + at_ms);   /* what the host's clock said at the tape's 0 */
    tape_in_seek(&Q, Q.start + at_ms);
    while (tape_in_happened(&Q, &e)) {
        const float *a = e.arg;
        switch (e.kind) {
        case E_BUILT: if (stage->built) stage->built(a[0], a[1], (int)a[2]); break;
        case E_HIT:   if (stage->hit) stage->hit(a[0], a[1], a[2], a[3], a[4], a[5], (int)a[6]); break;
        case E_BLAST: if (stage->blast) stage->blast(a[0], a[1], a[2], a[3], (int)a[4], (int)a[5], (int)a[6]); break;
        case E_BOOM:  if (stage->boom) stage->boom(a[0], a[1], a[2], a[3], (int)a[4]); break;
        case E_TOOK: bigo_tape_took(c, &e); break;
        default: break;
        }
    }
#define ROW(t, slot, a, b) do { void *const base_[TAPE_BASES] = { a, b, NULL }; tape_in_row(&Q, t, slot, base_, zero); } while (0)
    ROW(T_HERO, 0, &s->players[0], h); r->hx = s->players[0].x; r->hz = s->players[0].z;      /* (how far it is to anything is told from there) */
    ROW(T_RUN, 0, r, NULL);
    r->toast[sizeof r->toast - 1] = 0;
    if ((int)(now_ms - r->start_ms) < 0) r->start_ms = now_ms;   /* it began within this very sample */
    /* these index arrays */
    if (r->phase < 0 || r->phase > BIGO_PHASE_SHOP) r->phase = BIGO_PHASE_PLAY;
    if (r->ult < -1 || r->ult >= BIGO_ULT_COUNT) r->ult = -1;
    for (int i = 0; i < BIGO_OFFERS; i++) if (r->choices[i] < -1 || r->choices[i] >= BIGO_CARD_COUNT + BIGO_PART_COUNT) r->choices[i] = -1;
    if (r->choice_count < 0 || r->choice_count > BIGO_OFFERS) r->choice_count = 0;
    if (r->last_part < -1 || r->last_part >= BIGO_PART_COUNT) r->last_part = -1;
    if (r->last_card < -1 || r->last_card >= BIGO_CARD_COUNT) r->last_card = -1;
    if (r->seen_strain < 0 || r->seen_strain >= BIGO_STRAINS) r->seen_strain = 0;
    if (r->bomb_car < -1 || r->bomb_car >= MAX_BUGGIES) r->bomb_car = -1;
    if (r->mark < -1 || r->mark >= MAX_CLIENTS) r->mark = -1;
    r->fx_head = ((r->fx_head % BIGO_FX_MAX) + BIGO_FX_MAX) % BIGO_FX_MAX;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        BodyMore m; memset(&m, 0, sizeof m); PlayerState *p = &s->players[i];
        if (i) ROW(T_BODY, i, p, &m);
        p->id = i;
        if (p->current_weapon < 0 || p->current_weapon >= MAX_WEAPONS) p->current_weapon = 0;
        if (!i) continue;
        if (m.is.role1 < 0 || m.is.role1 > WITNESS_AI_ROLE_LAST + 1) m.is.role1 = 0;
        if (m.is.strain < 0 || m.is.strain >= BIGO_STRAINS) m.is.strain = 0;
        if (m.is.cls < 0 || m.is.cls >= ZCLASS_COUNT) m.is.cls = 0;
        *witness_ai_puppet(i) = m.is;
        r->z_down_ms[i] = m.down_ms; r->z_frost_ms[i] = m.frost_ms; r->z_rot_ms[i] = m.rot_ms;
        r->strain_of[i] = (unsigned char)m.is.strain; r->squad.look[i] = (unsigned char)(m.kit > 0 && m.kit < SQUAD_KITS ? m.kit : 0);
    }
    for (int i = 0; i < MAX_BUGGIES; i++) {
        CarMore m; memset(&m, 0, sizeof m);
        ROW(T_CAR, i, &s->buggies[i], &m);
        r->cars.mine[i] = (unsigned char)m.mine; r->cars.foe[i] = m.foe > 0 && m.foe < MAX_CLIENTS ? m.foe : 0; r->cars.wreck_ms[i] = m.wreck_ms; r->cars.home[i] = (unsigned)m.home;
        if (!s->buggies[i].active) s->buggies[i].occupant_player_id = -1;
    }
    for (int i = 0; i < MAX_PROJECTILES; i++) { ROW(T_SHOT, i, &s->projectiles[i], NULL); if (s->projectiles[i].weapon < 0 || s->projectiles[i].weapon >= MAX_WEAPONS) s->projectiles[i].weapon = 0; }
    for (int i = 0; i < BIGO_CLONES_MAX; i++) { BigoClone *k = &r->clones[i]; ROW(T_ALLY, i, k, NULL); if (k->strain < 0 || k->strain >= BIGO_STRAINS) k->strain = 0; }
    for (int i = 0; i < BIGO_BUGS_MAX; i++) { BigoBug *b = &r->bugs[i]; ROW(T_BUG, i, b, NULL); if (b->slot < 0 || b->slot >= MAX_CLIENTS) b->slot = 0; if (b->instar < 0 || b->instar > 3) b->instar = 1; }
    for (int i = 0; i < BIGO_RIVALS_MAX; i++) { BigoRival *v = &r->rivals[i]; ROW(T_RIVAL, i, v, NULL); if (v->slot < 0 || v->slot >= MAX_CLIENTS) v->slot = 0; if (v->strain < 0 || v->strain >= BIGO_STRAINS) v->strain = 0; if (v->plan < 0 || v->plan > BIGO_PLAN_ROAM) v->plan = 0; if (v->name < 0) v->name = 0; }
    for (int i = 0; i < BIGO_STRANDS_MAX; i++) { ROW(T_STRAND, i, &r->strands[i], NULL); if (r->strands[i].strain < 0 || r->strands[i].strain >= BIGO_STRAINS) r->strands[i].strain = 0; }
    for (int i = 0; i < BIGO_LUMPS_MAX; i++) ROW(T_LUMP, i, &r->lumps[i], NULL);
    for (int i = 0; i < BIGO_THROWS_MAX; i++) { ROW(T_THROW, i, &r->throws[i], NULL); if (r->throws[i].strain < 0 || r->throws[i].strain >= BIGO_STRAINS) r->throws[i].strain = 0; }
    ROW(T_TOSS, 0, &r->car_throw, NULL);
    if (r->car_throw.car < 0 || r->car_throw.car >= MAX_BUGGIES) r->car_throw.state = 0;
    for (int i = 0; i < BIGO_FX_MAX; i++) ROW(T_FX, i, &r->fx[i], NULL);
    {   float xyz[SHIELD_PACK_MAX * 3]; int n = 0, same = 1; ShieldPack p;
        for (int i = 0; i < SHIELD_PACK_MAX; i++) { memset(&p, 0, sizeof p); ROW(T_PACK, i, &p, NULL); if (p.active) { xyz[n * 3] = p.x; xyz[n * 3 + 1] = p.y; xyz[n * 3 + 2] = p.z; n++; } }
        for (int i = 0; i < SHIELD_PACK_MAX && same; i++) { const ShieldPack *o = shield_packs_get(i); same = i < n ? o->active && o->x == xyz[i * 3] && o->z == xyz[i * 3 + 2] : !o->active; }
        if (!same) shield_packs_set_all(xyz, n);
    }
    for (int i = 0; i < 4; i++) { Scent v; memset(&v, 0, sizeof v); ROW(T_SCENT, i, &v, NULL); witness_ai_puppet_scent(i, v.on ? &v.v : NULL, (unsigned)(h->scent_ms > 0 ? h->scent_ms : 0)); }
    ROW(T_SKY, 0, &s->story_clock, NULL);
    if ((int)s->story_clock.weather < 0 || s->story_clock.weather > DNC_STORM) s->story_clock.weather = DNC_CLEAR;
    ROW(T_RIG, 0, &r->rig, NULL);
    if (r->rig.slot < 0 || r->rig.slot >= MAX_CLIENTS) r->rig.slot = 0;
    if (r->rig.state < 0 || r->rig.state > BIGO_RIG_DOWN) r->rig.state = BIGO_RIG_NONE;
    if (r->rig.clears < 0) r->rig.clears = 0;
    ROW(T_DUCK, 0, &r->duck, NULL);
    if (r->duck.slot < 0 || r->duck.slot >= MAX_CLIENTS) r->duck.slot = 0;
    if (r->duck.state < 0 || r->duck.state > BIGO_DUCK_GONE) r->duck.state = BIGO_DUCK_NONE;
    if (r->duck.blade < 0 || r->duck.blade >= BIGO_BLADES) r->duck.blade = 0;
    if (r->legend < 0 || r->legend >= BIGO_BLADES) r->legend = 0;
    if (s->players[0].sword.legend >= BIGO_BLADES) s->players[0].sword.legend = 0;
    for (int i = 0; i < BIGO_EGGS_MAX; i++) { BigoEgg *e = &r->duck.eggs[i]; ROW(T_EGG, i, e, NULL); if (e->state < 0 || e->state > BIGO_EGG_CRACKS) e->state = 0; }
    for (int i = 0; i < BIGO_SPITS_MAX; i++) ROW(T_SPIT, i, &r->duck.spits[i], NULL);
    ROW(T_TAXI, 0, &r->taxi, NULL);
    if (r->taxi.riding < 0 || r->taxi.riding > BIGO_FARES_MAX) r->taxi.riding = 0;
    for (int i = 0; i < BIGO_FARES_MAX; i++) { BigoFare *f = &r->taxi.fare[i]; ROW(T_FARE, i, f, NULL); if (f->state < 0 || f->state > BIGO_FARE_LEAVES) f->state = 0; if (f->tier < 1 || f->tier > 3) f->tier = 1; }
    ROW(T_ISLE, 0, &r->isles, NULL);
    {   BigoIsles *t = &r->isles; if (t->kind < 0 || t->kind >= BIGO_ISLES || t->a < -1) t->at = 0; if (t->dug_n < 0) t->dug_n = 0; if (t->drunk_n < 0) t->drunk_n = 0; }
    for (int i = 0; i < BIGO_HOUNDS_MAX; i++) {
        BigoHound *d = &r->hounds.dog[i]; ROW(T_HOUND, i, d, NULL);
        if (d->state < 0 || d->state > BIGO_HOUND_WRECK) d->state = BIGO_HOUND_NONE;
        if (d->slot < 0 || d->slot >= MAX_CLIENTS) d->slot = 0;
        float l = d->at.qx * d->at.qx + d->at.qy * d->at.qy + d->at.qz * d->at.qz + d->at.qw * d->at.qw;      /* between two rows, or out of a spoiled one */
        if (!(l > 0.01f && l < 100.0f)) { d->at.qx = d->at.qy = d->at.qz = 0; d->at.qw = 1; }
        else { l = 1.0f / sqrtf(l); d->at.qx *= l; d->at.qy *= l; d->at.qz *= l; d->at.qw *= l; }
    }
    for (int i = 0; i < BIGO_RAPTORS_MAX; i++) {
        BigoRaptor *d = &r->raptors.one[i]; ROW(T_RAPTOR, i, d, NULL);
        if (d->state < 0 || d->state > BIGO_RAPTOR_DEAD) d->state = BIGO_RAPTOR_NONE;
        if (d->slot < 0 || d->slot >= MAX_CLIENTS) d->slot = 0;
        if (d->clip < 0 || d->clip >= RAPTOR_CLIPS) d->clip = 0;
        if (d->was_clip < 0 || d->was_clip >= RAPTOR_CLIPS) d->was_clip = 0;
        if (!(d->mix >= 0.0f && d->mix <= 1.0f)) d->mix = 1.0f;
        if (!(d->swing > 0.0f && d->swing < 3.0f)) d->swing = 1.0f;
        if (!(d->limbs >= 0.0f && d->limbs <= 1.0f)) d->limbs = 1.0f;
        float l = d->at.qx * d->at.qx + d->at.qy * d->at.qy + d->at.qz * d->at.qz + d->at.qw * d->at.qw;
        if (!(l > 0.01f && l < 100.0f)) { d->at.qx = d->at.qy = d->at.qz = 0; d->at.qw = 1; }
        else { l = 1.0f / sqrtf(l); d->at.qx *= l; d->at.qy *= l; d->at.qz *= l; d->at.qw *= l; }
    }
    for (int i = 0; i < BIGO_SHARKS_MAX; i++) {
        BigoShark *d = &r->sharks.one[i]; ROW(T_SHARK, i, d, NULL);
        if (d->state < 0 || d->state > BIGO_SHARK_DEAD) d->state = BIGO_SHARK_NONE;
        if (d->slot < 0 || d->slot >= MAX_CLIENTS) d->slot = 0;
        if (d->clip < 0 || d->clip >= SHARK_CLIPS) d->clip = 0;
        if (d->was_clip < 0 || d->was_clip >= SHARK_CLIPS) d->was_clip = 0;
        if (d->seat < 0 || d->seat > BIGO_RIVALS_MAX) d->seat = 0;
        if (!(d->mix >= 0.0f && d->mix <= 1.0f)) d->mix = 1.0f;
        if (!(d->prone >= 0.0f && d->prone <= 1.0f)) d->prone = d->move == SHARK_SWIMS ? 1.0f : 0.0f;
        if (!(d->swing > 0.0f && d->swing < 3.0f)) d->swing = 1.0f;
    }
    for (int i = 0; i < SQUAD_MAX; i++) {
        SquadMan *m = &r->squad.man[i]; ROW(T_SQUAD, i, m, NULL);
        if (m->slot < 0 || m->slot >= MAX_CLIENTS) m->slot = 0;
        if (m->kit < 0 || m->kit >= SQUAD_KITS) m->kit = 0;
        if (m->job < 0 || m->job >= SQUAD_JOBS) m->job = 0;
        if (m->say < 0 || m->say >= SAY_COUNT) m->say = 0;
    }
    for (int i = 0; i < SQUAD_NADES; i++) { SquadNade *g = &r->squad.nade[i]; ROW(T_NADE, i, g, NULL); if (g->on < 0 || g->on > 2) g->on = 0; }
    ROW(T_HELI, 0, &r->heli, NULL);
    if (r->heli.state < 0 || r->heli.state > HELI_WRECK) r->heli.state = HELI_NONE;
    if (r->heli.slot < 0 || r->heli.slot >= MAX_CLIENTS) r->heli.slot = 0;
    if (r->heli.act < 0 || r->heli.act > HELI_MISSILES) r->heli.act = HELI_FLIES;
    if (r->heli.level < 1 || r->heli.level > 5) r->heli.level = 4;
    for (int i = 0; i < HELI_BOLTS; i++) { HeliBolt *b = &r->heli.bolt[i]; ROW(T_BOLT, i, b, NULL); if (b->on && (int)(b->t1 - b->t0) <= 0) b->on = 0; }
    {   BigoStory *q = &r->story; BigoJob *j = &q->job; BigoCounsel *g = &q->counsel; ROW(T_STORY, 0, q, NULL);
        if (q->stars < 0 || q->stars > 5) q->stars = 0;
        if (q->at < 0 || q->at > BIGO_AT_JOB) q->at = BIGO_AT_NOWHERE;
        for (int i = 0; i < BIGO_SHELF; i++) if (q->shelf[i] < -1 || q->shelf[i] >= BIGO_GOOD_GUN + MAX_WEAPONS || (!q->on && q->shelf[i] == 0)) q->shelf[i] = -1;
        if (q->no_ms_good < 0 || q->no_ms_good >= BIGO_SHELF) q->no_ms_good = 0;
        if (q->car < 0 || q->car > MAX_BUGGIES) q->car = 0;
        if (r->phase == BIGO_PHASE_SHOP && !q->on) r->phase = BIGO_PHASE_PLAY;
        if (j->next < 0 || j->next > job_count()) j->next = job_count();
        if (j->say < 0) j->say = j->say_n = 0;
        if (j->end_job < 0 || j->end_job >= job_count() || j->end < 0 || j->end > BIGO_JOB_SLEPT) j->end = j->end_job = 0;
        if (g->stage < 0 || g->stage >= BIGO_GUNN_STAGES) g->stage = BIGO_GUNN_WAITS;
        if (g->him.foe < 0 || g->him.foe >= MAX_CLIENTS) g->him.foe = 0; }
#undef ROW
    return !tape_in_over(&Q);
}

/* ---- the shelf ---------------------------------------------------------------------------------------------------------------- */
static int newest_first(const void *a, const void *b) { return strcmp(((const BigoTapeInfo *)b)->file, ((const BigoTapeInfo *)a)->file); }
int bigo_tape_list(const char *dir, BigoTapeInfo *out, int max) {
    DIR *d = opendir(dir); struct dirent *e; int n = 0;
    if (!d) return 0;
    while ((e = readdir(d)) != NULL) {
        BigoTapeInfo t; char p[320], line[256]; struct stat st; FILE *f; size_t len = strlen(e->d_name);
        memset(&t, 0, sizeof t);
        if (len < 6 || len >= sizeof t.file || strcmp(e->d_name + len - 5, ".tape")) continue;
        snprintf(t.file, sizeof t.file, "%.63s", e->d_name);
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (R.on && !strcmp(p, R.path)) continue;                /* it is still being written */
        if (stat(p, &st) || (f = fopen(p, "rb")) == NULL) continue;
        t.bytes = (long)st.st_size;
        int ok = fgets(line, sizeof line, f) && !strncmp(line, "SHANKPIT RUN TAPE ", 18);
        for (int i = 0; ok && i < 24 && fgets(line, sizeof line, f) && strncmp(line, "table ", 6); i++) {
            if (!strncmp(line, "day ", 4)) t.day = t.to_day = atoi(line + 4);
            if (!strncmp(line, "minute ", 7)) t.minute = t.to_minute = atoi(line + 7);
            if (!strncmp(line, "seed ", 5)) t.seed = (unsigned)strtoul(line + 5, NULL, 16);
            if (!strncmp(line, "kind ", 5)) t.kind = atoi(line + 5);
            if (!strncmp(line, "began ", 6)) t.began = strtoll(line + 6, NULL, 10);
        }
        fclose(f);
        if (!ok) continue;
        t.ms = -1; t.kept = kept(p);
        int there = tape_end_line(p, line, sizeof line);
        if (!there) { char b[320]; bigo_tape_beside(p, BIGO_TAPE_NOTE, b, (int)sizeof b); if ((f = fopen(b, "rb")) != NULL) { there = fgets(line, sizeof line, f) != NULL && strchr(line, '\n') != NULL; fclose(f); } }
        if (there) {
            t.ms = tape_word(line, "ms", -1); t.kills = tape_word(line, "kills", 0); t.level = tape_word(line, "level", 0); t.score = tape_word(line, "score", 0); t.why = tape_word(line, "why", 0);
            if (t.day > 0) {
                t.to_day = tape_word(line, "day", t.day); t.to_minute = tape_word(line, "minute", t.minute); t.earned = tape_word(line, "earned", 0); t.stars = tape_word(line, "stars", 0); t.fares = tape_word(line, "fares", 0);
                t.job = tape_word(line, "job", 0); t.down = tape_word(line, "down", 0); t.dug = tape_word(line, "dug", 0); t.isle = tape_word(line, "isle", 0); t.bought = tape_word(line, "bought", 0);
            }
        }
        if (n < max) out[n++] = t;
        else { int old = 0; for (int i = 1; i < n; i++) if (strcmp(out[i].file, out[old].file) < 0) old = i; if (strcmp(t.file, out[old].file) > 0) out[old] = t; }
    }
    closedir(d);
    qsort(out, (size_t)n, sizeof *out, newest_first);
    return n;
}
