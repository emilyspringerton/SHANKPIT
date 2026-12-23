/* sword_pose.h -- where a katana is, from the state of the one who holds it. The hit (sword.h) and the picture (ink_guns.c in
 * the first person, main.c's sword_draw_held on a body) both ask here, so the blade you see is the blade that cuts.
 *
 * A pose is in the holder's own view: yaw + right, pitch + up (radians), and how far the hands are pushed out. The numbers are
 * PARENA's: stdlib/shankpit/sword_rules.prn -> sword_rules.c. Pure: no physics, no GL. */
#ifndef SHANKPIT_SWORD_POSE_H
#define SHANKPIT_SWORD_POSE_H
#include "../common/protocol.h"
#include <math.h>

int sword_pick(int, int, int, int, int, int); int sword_pick_min(int); int sword_pick_ms(void); int sword_keep_pct(void);
int sword_wind_ms(int); int sword_hold_ms(void); int sword_cut_ms(int); int sword_recover_ms(int); int sword_feint_ms(void); int sword_ease(int);
int sword_yaw(int, int); int sword_pitch(int, int); int sword_reach_in(int, int); int sword_from_dm(void); int sword_tip_dm(void); int sword_body_dm(void); int sword_wall_pct(int);
int sword_base(int); int sword_ref_speed(int); int sword_speed_pct(int, int); int sword_closing_pct(int); int sword_zone_pct(int);
int sword_power_after(int, int); int sword_power_min(void); int sword_stagger_ms(int); int sword_shove_pct(int);
int sword_guard_side(int); int sword_guard_yaw(int); int sword_guard_pitch(int); int sword_guard_arc(void); int sword_guard_takes_pct(int);
int sword_parry_ms(void); int sword_parry_stun_ms(void); int sword_riposte_ms(void); int sword_riposte_pct(void);
int sword_tire_hit(int, int); int sword_tire_bite(int); int sword_tire_hold(void); int sword_rest_after_ms(void); int sword_rest_rate(void); int sword_broken_ms(void);
int sword_foe_pct(int); int sword_foe_damage_pct(int); int sword_foe_wind_pct(int); int sword_foe_read_pct(int); int sword_foe_react_ms(int);
int sword_foe_rest_ms(int, int); int sword_foe_hold_ms(int, int); int sword_foe_side(int); int sword_gen_pct(int);
int sword_combo_style(int, int, int); int sword_combo_grows(int); int sword_combo_wind_pct(int); int sword_combo_hold_ms(void); int sword_combo_floors(int); int sword_combo_lost(void);
int sword_timer_beats(int); int sword_timer_grade(int); int sword_timer_snap_ms(void); int sword_timer_scale_pct(int);
int legend_damage_pct(int); int legend_steal_pct(int); int legend_thirst(int); int legend_thirst_floor(void); int legend_wind_pct(int); int legend_reach_pct(int, int); int legend_extra_grade(int);   /* sword_legend_rules.prn */
int sword_extra(int); int sword_extra_side(int); int sword_extra_ms(void); int sword_extra_power(void);

#define SWORD_TICK_MS 16
#define SWORD_DECI 0.00174533f     /* a tenth of a degree */
typedef struct { float yaw, pitch, in; float edge[3]; } SwordPose;   /* edge: the way the sharp side faces (right, up, forward) */

/* a cut, 0..1 of the way through it (time, not angle) */
static inline void sword_cut_pose(int side, float f, SwordPose *o) {
    int t = sword_ease((int)(f * 1000.0f + 0.5f));
    o->yaw = (float)sword_yaw(side, t) * SWORD_DECI; o->pitch = (float)sword_pitch(side, t) * SWORD_DECI; o->in = (float)sword_reach_in(side, t) * 0.1f;
    o->edge[0] = side == SWORD_LEFT ? 1.0f : side == SWORD_RIGHT ? -1.0f : 0.0f; o->edge[1] = side >= SWORD_OVER ? -1.0f : -0.25f; o->edge[2] = side >= SWORD_OVER ? 0.0f : 0.15f;
}
static inline void sword_guard_pose(int side, SwordPose *o) {
    o->yaw = (float)sword_guard_yaw(side) * SWORD_DECI; o->pitch = (float)sword_guard_pitch(side) * SWORD_DECI; o->in = 0.25f;
    o->edge[0] = 0; o->edge[1] = side == SWORD_OVER ? 0.6f : 0.0f; o->edge[2] = 1.0f;
}
static inline void sword_mix(SwordPose *o, const float from[3], float k) {
    k = k < 0 ? 0 : k > 1 ? 1 : k; k = k * k * (3 - 2 * k);
    o->yaw = from[0] + (o->yaw - from[0]) * k; o->pitch = from[1] + (o->pitch - from[1]) * k; o->in = from[2] + (o->in - from[2]) * k;
}
/* how it is held now; ahead: a part of a tick further on, for a picture between two */
static inline void sword_pose(const SwordState *w, float ahead, SwordPose *o) {
    float t = (float)w->t + ahead, f = w->len > 0 ? t / (float)w->len : 1.0f;
    if (f > 1) f = 1;
    o->yaw = 0.20f; o->pitch = 0.80f; o->in = 0.0f; o->edge[0] = 0; o->edge[1] = -0.7f; o->edge[2] = 0.7f;   /* at rest: before you, point up */
    if (w->npc) { o->yaw = 0.95f; o->pitch = -0.42f; o->in = 0.2f; }   /* an AI's: low and to his right, where you see all of it, and see it leave */
    switch (w->phase) {
    case SWORD_WIND: sword_cut_pose(w->side, 0.0f, o); sword_mix(o, w->from, f); break;
    case SWORD_READY: sword_cut_pose(w->side, 0.0f, o); break;
    case SWORD_CUT: sword_cut_pose(w->side, f, o); break;
    case SWORD_GUARD: sword_guard_pose(w->side, o); sword_mix(o, w->from, t / 5.0f); break;
    case SWORD_REEL: o->yaw = 0.75f; o->pitch = -0.45f; sword_mix(o, w->from, t / 9.0f); break;
    case SWORD_RECOVER: sword_mix(o, w->from, f); break;
    default: sword_mix(o, w->from, w->len > 0 ? f : 1.0f); break;
    }
}
/* the blade as a direction, (right, up, forward) of the view */
static inline void sword_blade_dir(const SwordPose *o, float d[3]) {
    float cp = cosf(o->pitch);
    d[0] = sinf(o->yaw) * cp; d[1] = sinf(o->pitch); d[2] = cosf(o->yaw) * cp;
}

/* what the others see (NetPlayer.sword) */
static inline unsigned char sword_pack(const SwordState *w) {
    int f = w->len > 0 ? w->t * 8 / w->len : 7, side = w->side == SWORD_MIDDLE ? 0 : w->side;
    if (f > 7) f = 7;
    if (w->phase == SWORD_GUARD) f = w->side == SWORD_MIDDLE ? 1 : 0;
    return (unsigned char)(w->phase | side << 3 | f << 5);
}
static inline void sword_unpack(SwordState *w, unsigned char b) {
    int phase = b & 7, side = b >> 3 & 3, f = b >> 5;
    if (phase > SWORD_REEL) phase = SWORD_REST;
    if (phase == SWORD_GUARD && f) side = SWORD_MIDDLE;
    if (phase != w->phase || side != w->side) {
        SwordPose o; sword_pose(w, 0, &o);
        w->from[0] = o.yaw; w->from[1] = o.pitch; w->from[2] = o.in;
        w->phase = (unsigned char)phase; w->side = (unsigned char)side; w->t = 0;
        w->len = (short)((phase == SWORD_WIND ? sword_wind_ms(side) : phase == SWORD_CUT ? sword_cut_ms(side) : phase == SWORD_RECOVER || phase == SWORD_REST ? sword_recover_ms(0) : 0) / SWORD_TICK_MS);
        if (phase == SWORD_CUT) w->cuts++;
    }
    if (w->len > 0 && phase != SWORD_GUARD) { int at = f * w->len / 8; if (w->t < at) w->t = (short)at; }
}
#endif
