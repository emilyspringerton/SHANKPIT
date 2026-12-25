/* bigo_hound.h -- The Men's robot dogs (BIG_O).
 *
 * Founder 2026-12-25: "add robot dogs; use GOLDENBAND; use real servo data use RL powered animations". docs2/specs/BIGO_HOUNDS.md.
 *
 * NOTHING HERE IS PLAYED BACK. A dog is a GOLDENBAND robot (packages/goldenband/gquad.h): thirteen bodies and twelve servos with the
 * torque-speed curves their maker publishes, run in physics, and three policies trained on exactly that: going, leaping, getting up.
 * This file is the dog's will -- where it wants to be and how fast -- and the go-between: the city's ground under each foot, its walls
 * against its flanks, your bullets as blows on the part they hit, a shot leg as servos with less torque.
 *
 * IT IS A BODY (a player slot, witness_ai role HOUND, body_scale -1): guns, blades, the pack and your horde hit it as they hit anything,
 * with bigo_hound_ray for its shape. Dead it is a wreck without a slot, and lies there for a while.
 *
 * WHAT IT IS FOR: The Men lose you in the dark and behind walls. Their dogs do not: a nose counts as being seen, until you are in the
 * water or the dog is scrap. Every number: PARENA stdlib/shankpit/bigo_hound_rules.prn. */
#ifndef SHANKPIT_BIGO_HOUND_H
#define SHANKPIT_BIGO_HOUND_H

#include "../common/protocol.h"
#include "../goldenband/gquad.h"
#include "../world/bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BIGO_HOUNDS_MAX 4
enum { BIGO_HOUND_NONE = 0, BIGO_HOUND_LIVE, BIGO_HOUND_WRECK };
enum { BIGO_HOUND_PATROL = 0, BIGO_HOUND_HUNT, BIGO_HOUND_CIRCLE, BIGO_HOUND_SCENT, BIGO_HOUND_SHORE, BIGO_HOUND_HOME };      /* hound-act's numbers */

/* what there is to see of one, in the city's units; the tape keeps this and nothing else */
typedef struct {
    float x, y, z;                     /* the trunk */
    float qx, qy, qz, qw;              /* its turn, the robot's axes (x ahead, y left, z up) */
    float q[12];                       /* the joints */
} BigoHoundPose;

typedef struct {
    int state, slot, hp, max_hp, act, skill;
    BigoHoundPose at;
    float ground_y;                    /* under it */
    float look, nod, jaw;              /* the head, degrees off straight ahead, and up; the mouth, 0..1 */
    unsigned bite_ms, leap_ms, bark_ms, hurt_ms, dead_ms;
    int leg_left[4];                   /* percent of its torque */
    int steps, step_leg, bites, leaps, barks, falls, hurts;      /* what happened (sounds, tests) */
    float hum;                         /* what the motors are at, 0..1 */
    /* its own business */
    GQuad body; float model[704];
    float was[19], ax, az;             /* the step before, for the eye; where the robot's own zero is in the city */
    double acc;
    int guard, side, last_hp, hit_part, bitten, down, fast_ms;
    int leg_taken[4];
    float head, last_x, last_z, stuck_x, stuck_z, from_x, from_z, yaw;
    int drilled; float drill[3];       /* a debug view tells it what to do: m/s ahead, to the left, rad/s */
    unsigned knows_ms, look_ms, bite_at_ms, leap_at_ms, circle_ms, bark_at_ms, stuck_ms, came_ms;
} BigoHound;

typedef struct {
    BigoHound dog[BIGO_HOUNDS_MAX];
    int due, squads_seen, guard_isle;  /* still to come round the corner; whose squad was last given dogs; the island whose yard was filled */
    unsigned next_ms, grip_ms;         /* the next one comes then; one has you by the leg until */
    int scent;                         /* one of them has your scent, now */
    int came, killed, said;
} BigoHounds;

/* the robot itself (assets/goldenband/robot_dog): 1 if it is there, clips, policies and all */
int  bigo_hounds_ready(void);
void bigo_hounds_keep_in(int on);          /* 1: The Men come without them (the tests of everything else) */
int  bigo_hounds_alive(const BigoHounds *h);
/* a ray (unit direction) against dog k: 0 missed, 1 trunk, 2 head, 3..6 a leg (front left, front right, back left, back right); how far */
int  bigo_hound_ray(const BigoHound *d, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist);
BigoHound *bigo_hound_of(BigoHounds *h, int slot);
/* where its thirteen links are for the pose it is in: origins and axes (columns: ahead, left, up) in the city */
typedef struct { float o[3], x[3], y[3], z[3]; } BigoHoundLink;
void bigo_hound_links(const BigoHoundPose *p, BigoHoundLink out[GQUAD_LINKS]);
float bigo_hound_scale(void);

#ifdef __cplusplus
}
#endif
#endif
