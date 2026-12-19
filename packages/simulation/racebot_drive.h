/* racebot_drive.h -- a BEDROCK RACERS bot's hands and feet: from where its car is to the stick it pushes.
 *
 * The bot is a real client (apps/racebot -> bin/shank_racebot): it sees only what PACKET_RACE_STATE and the snapshot
 * tell any player, and answers with an ordinary UserCmd (fwd = throttle/brake, str = steer, BTN_JUMP = handbrake).
 * This header does the measuring -- where along the line the car is, the heading to a lookahead point, the sharpest
 * turn inside the braking window -- and asks PARENA (racebot_rules.prn) what to do about it. rally_car_test-style
 * headless tests drive the same function, so a bot that laps in the test laps on the server.
 *
 * Output steer follows the UserCmd strafe axis: + = right. */
#ifndef SHANKPIT_RACEBOT_DRIVE_H
#define SHANKPIT_RACEBOT_DRIVE_H

#include "race_track.h"

/* PARENA-generated (racebot_rules.c) */
int racebot_lookahead(int kmh);
int racebot_brake_window(int kmh);
int racebot_corner_kmh(int turn_deg, int grip_pm, int skill_pm);
int racebot_throttle_pm(int kmh, int target_kmh);
int racebot_brake_pm(int kmh, int target_kmh);
int racebot_steer_pm(int err_ddeg);
int racebot_handbrake(int err_ddeg, int kmh);
int racebot_skill_pm(int slot);
int racebot_unstick_ms(void);
int racebot_reverse_ms(void);

typedef struct {
    int slot;                    /* which driver this is (skill), any small int */
    int seg;                     /* last located segment (-1 = unknown) */
    unsigned int stuck_since;
    unsigned int reverse_until;
    float target_kmh;            /* last decision, for logs */
} RacebotState;

typedef struct {
    float fwd;      /* -1..1: + throttle, - brake (and reverse from a standstill) */
    float steer;    /* -1..1, + = right */
    int handbrake;
} RacebotOut;

static inline void racebot_reset(RacebotState *s, int slot) {
    s->slot = slot; s->seg = -1; s->stuck_since = 0; s->reverse_until = 0; s->target_kmh = 0.0f;
}

/* grip_pm: the tyre grip of the surface under the car (rally_surface_grip_permille); can_go: the lights are green */
static inline RacebotOut racebot_drive(RacebotState *st, const RaceTrack *t, float x, float z, float yaw, float kmh,
                                       int grip_pm, int can_go, unsigned int now_ms) {
    RacebotOut o = { 0.0f, 0.0f, 0 };
    int seg; float frac;
    race_track_locate(t, x, z, st->seg, st->seg >= 0 ? 2 : 0, &seg, &frac);
    st->seg = seg;
    float s = race_track_s(t, seg, frac);
    int ikmh = (int)kmh;

    float tx, tz;
    race_track_point_at(t, s + (float)racebot_lookahead(ikmh), &tx, &tz, NULL);
    float want = race_yaw_of_dir(tx - x, tz - z);
    float err = race_wrap_deg(want - yaw);          /* + = the point is to the LEFT (yaw grows left) */
    int err_ddeg = (int)(err * 10.0f);

    float turn = race_track_turn_ahead(t, s, (float)racebot_brake_window(ikmh));
    int target = racebot_corner_kmh((int)turn, grip_pm, racebot_skill_pm(st->slot));
    /* pointing well off the line (after a spin, a recovery) -- go gently until it is straight again */
    if (fabsf(err) > 45.0f && target > 45) target = 45;
    st->target_kmh = (float)target;

    o.steer = -(float)racebot_steer_pm(err_ddeg) * 0.001f;   /* left error -> steer left (negative) */
    o.fwd = (float)(racebot_throttle_pm(ikmh, target) - racebot_brake_pm(ikmh, target)) * 0.001f;
    o.handbrake = racebot_handbrake(err_ddeg, ikmh);
    if (!can_go) { o.fwd = 0.6f; o.handbrake = 0; st->stuck_since = 0; return o; }   /* rev on the grid */

    /* stuck against something: back out, steering the other way */
    if (now_ms < st->reverse_until) {
        o.fwd = -1.0f; o.steer = -o.steer; o.handbrake = 0;
        return o;
    }
    if (o.fwd > 0.3f && kmh < 4.0f) {
        if (!st->stuck_since) st->stuck_since = now_ms ? now_ms : 1;
        else if (now_ms - st->stuck_since > (unsigned int)racebot_unstick_ms()) {
            st->reverse_until = now_ms + (unsigned int)racebot_reverse_ms();
            st->stuck_since = 0;
        }
    } else {
        st->stuck_since = 0;
    }
    return o;
}

#endif /* SHANKPIT_RACEBOT_DRIVE_H */
