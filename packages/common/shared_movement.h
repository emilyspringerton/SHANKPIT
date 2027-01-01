#ifndef SHANKPIT_SHARED_MOVEMENT_H
#define SHANKPIT_SHARED_MOVEMENT_H

#include <math.h>

#ifndef SHANKPIT_PI
#define SHANKPIT_PI 3.14159265358979323846f
#endif

typedef struct MoveIntent {
    float forward;
    float strafe;
    float control_yaw_deg;
    int wants_jump;
    int wants_sprint;
} MoveIntent;

typedef struct MoveWish {
    float dir_x;
    float dir_z;
    float magnitude;
    int wants_jump;
    int wants_sprint;
} MoveWish;

typedef struct YawBasis {
    float fwd_x;
    float fwd_z;
    float right_x;
    float right_z;
} YawBasis;

static inline YawBasis shankpit_yaw_basis_from_deg(float yaw_deg) {
    float r = -yaw_deg * (SHANKPIT_PI / 180.0f);

    YawBasis b;
    b.fwd_x = sinf(r);
    b.fwd_z = -cosf(r);
    b.right_x = cosf(r);
    b.right_z = sinf(r);
    return b;
}

static inline float shankpit_clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline MoveWish shankpit_move_wish_from_intent(MoveIntent in) {
    MoveWish w;
    w.dir_x = 0.0f;
    w.dir_z = 0.0f;
    w.magnitude = 0.0f;
    w.wants_jump = in.wants_jump;
    w.wants_sprint = in.wants_sprint;

    in.forward = shankpit_clampf(in.forward, -1.0f, 1.0f);
    in.strafe = shankpit_clampf(in.strafe, -1.0f, 1.0f);

    YawBasis b = shankpit_yaw_basis_from_deg(in.control_yaw_deg);

    float x = b.fwd_x * in.forward + b.right_x * in.strafe;
    float z = b.fwd_z * in.forward + b.right_z * in.strafe;

    float len2 = x * x + z * z;
    if (len2 > 1e-8f) {
        float len = sqrtf(len2);
        w.dir_x = x / len;
        w.dir_z = z / len;

        float raw_mag = sqrtf(in.forward * in.forward + in.strafe * in.strafe);
        w.magnitude = (raw_mag > 1.0f) ? 1.0f : raw_mag;
    }

    return w;
}

/* ---- in water ------------------------------------------------------------------------------------------------------------------------
 * One tick (16 ms) of somebody in water (BIG_O's sea and canals; docs2/specs/BIGO_WATER_AND_COAST.md). deep: the surface less their feet,
 * units. Pure: the surface comes from the caller (bigo_water.h over ocean.h), the numbers from PARENA (bigo_water_rules.prn), and nothing
 * here collides with anything: the caller moves the body and stands it on what is there, as on land. */
typedef struct ShankpitWater {
    float wade, swim, stand, hang;             /* depths: where it slows you, where you swim, how little of it is still swimming, where you float */
    float run, wade_least;                     /* full speed on land; what is left of it where you begin to swim (0..1) */
    float speed, gain, rise, dive, leap;       /* units a tick */
    float buoy, damp, coast;                   /* the lift back to where you float; what a tick leaves of an up or down speed; of the way you have on */
    float look_dive_deg, look_level_deg;       /* looking no further up or down than this is straight ahead: at the top, and well under */
    float lift_all, lift_none;                 /* how far under where they float it lifts them with all it has, and not at all */
} ShankpitWater;
enum { SHANKPIT_DRY = 0, SHANKPIT_WADES, SHANKPIT_SWIMS };

/* what is left of full speed, wading this deep */
static inline float shankpit_wade_keep(const ShankpitWater *w, float deep) {
    if (deep <= w->wade) return 1.0f;
    float t = shankpit_clampf((deep - w->wade) / (w->swim - w->wade), 0.0f, 1.0f);
    return 1.0f - (1.0f - w->wade_least) * t;
}
/* stay: theirs, kept between ticks: 1 once they went down because they wanted to, and then they stay where they stop; 0 and the water
 * brings whoever fell in up again. was: what it returned the tick before. in: which way they want to go; pitch: how far up they look; up, down: the keys; up_now: up went down
 * this tick; bed: they stand on something. Returns what they do now: from SWIMS on the caller leaves gravity out */
static inline int shankpit_water_step(const ShankpitWater *w, float deep, int was, MoveIntent in, float pitch_deg, int up, int down, int up_now, int bed, int *stay,
                                      float *vx, float *vy, float *vz) {
    int swims = deep >= w->swim || (was == SHANKPIT_SWIMS && deep >= (bed ? w->hang : w->stand));
    if (!swims) {
        *stay = 0;
        if (deep < w->wade || !bed) return SHANKPIT_DRY;             /* (in the air over it, or half way out of it) */
        float most = w->run * shankpit_wade_keep(w, deep), v = sqrtf(*vx * *vx + *vz * *vz);
        if (v > most) { float k = most / v; k = k > 0.80f ? k : 0.80f; *vx *= k; *vz *= k; }      /* running in, it takes a few steps to slow you */
        return SHANKPIT_WADES;
    }
    MoveWish to = shankpit_move_wish_from_intent(in);
    float level = 1.0f, climb = 0.0f, flat = w->look_dive_deg + (w->look_level_deg - w->look_dive_deg) * shankpit_clampf((deep - w->hang) / 2.0f, 0.0f, 1.0f);
    float past = shankpit_clampf(fabsf(pitch_deg), 0.0f, 89.0f) - flat;
    if (past > 0.0f && in.forward != 0.0f) {      /* you go where you look: past what is still straight ahead, and from nothing */
        float p = past / (89.0f - flat) * (89.0f * SHANKPIT_PI / 180.0f); level = cosf(p); climb = (pitch_deg < 0.0f ? -sinf(p) : sinf(p)) * shankpit_clampf(in.forward, -1.0f, 1.0f);
    }
    if (to.magnitude > 0.0f) {
        float wx = to.dir_x * to.magnitude * w->speed * level, wz = to.dir_z * to.magnitude * w->speed * level, dx = wx - *vx, dz = wz - *vz, d = sqrtf(dx * dx + dz * dz);
        float k = d > w->gain ? w->gain / d : 1.0f; *vx += dx * k; *vz += dz * k;
    } else { *vx *= w->coast; *vz *= w->coast; }
    int top = deep <= w->hang + 0.35f;                                                     /* their eyes are over it */
    if (up_now && top) { *vy = w->leap; *stay = 0; return SHANKPIT_DRY; }                                  /* out of the water */
    float want = 0.0f; int asked = 0;
    if (up) { want = w->rise; asked = 1; }
    if (down) { want = -w->dive; asked = 1; }
    if (!asked && climb != 0.0f && !(top && climb > 0.0f)) { want = climb * w->speed; asked = 1; }
    if (asked && want < 0.0f) *stay = 1;
    if (asked && !(top && want > 0.0f)) { float d = want - *vy; *vy += d > w->gain ? w->gain : d < -w->gain ? -w->gain : d; }
    else {      /* the water carries them back to where they float; or, once they have dived, holds them where they are */
        float lift = shankpit_clampf(deep - w->hang, -1.2f, 2.5f) * w->buoy;
        if (*stay) lift *= shankpit_clampf((w->lift_none - (deep - w->hang)) / (w->lift_none - w->lift_all), 0.0f, 1.0f);
        *vy = (*vy + lift) * w->damp;
    }
    if (top && *vy >= 0.0f && !down) *stay = 0;
    float left = (deep - w->hang) * 0.35f + 0.10f; if (left < 0.0f) left = 0.0f;
    if (*vy > left && deep < w->hang + 1.5f) *vy = left;                                             /* and nobody shoots out of it that did not mean to */
    return SHANKPIT_SWIMS;
}

#endif
