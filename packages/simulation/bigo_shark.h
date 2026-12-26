/* bigo_shark.h -- the tigersharks (BIG_O).
 *
 * The founder's model, 2026-12-26 (tigershark_rigged.glb, with scientist_rigged.glb): a shark on two legs, wrapped hands, claws, a tail.
 * docs2/specs/BIGO_TIGERSHARK.md. The enemy scientists made them, and there are two places to meet one:
 *
 *   AT HIS HEELS   The second scientist of a run brings one, and every other one after him. It stands between you and him, comes for you when you get near either of them,
 *                  goes back when you are far from him; when he is dead there is nobody to call it back.
 *   IN THE SEA     Swim too long in OLD PORT's sea or STORY's, and a fin comes and goes round you. Then it goes under. It rams a boat that is slow, and
 *                  follows you some way up the beach.
 *   THE CRATER     The island that is a ring with the sea in it (bigo_isles.h): a scientist has settled on the rock in its middle, in STORY as well, and what
 *                  swims round it is his.
 *
 * ON ITS FEET it is a brawler, a little faster than you flat out for as long as its breath lasts: a bite that carries it fifteen units, two claws, and a jump kick with a ring on the ground where it will come down. After each it goes
 * round you for a moment, side on: its gills are where it is soft, its back is shark skin. In deep water it lies down and swims.
 *
 * One of them is a body (a player slot, witness_ai role SHARK, body_scale -1), as the raptors are, and like them this file only says which clip of
 * assets/goldenband/shark, and how far into it. Every number is PARENA stdlib/shankpit/bigo_shark_rules.prn. */
#ifndef SHANKPIT_BIGO_SHARK_H
#define SHANKPIT_BIGO_SHARK_H

#include "../common/protocol.h"
#include "../world/bigo_city.h"
#include "bigo_raptor.h"     /* BigoFeelFn */

#ifdef __cplusplus
extern "C" {
#endif

#define BIGO_SHARKS_MAX 4
enum { BIGO_SHARK_NONE = 0, BIGO_SHARK_LIVE, BIGO_SHARK_DEAD };
enum { SHARK_HEEL = 0, SHARK_CHARGE, SHARK_PROWL, SHARK_HOME /* back to the water */,                                           /* shark-pace's numbers */
       SHARK_COMES = 10, SHARK_CIRCLES, SHARK_DIVES, SHARK_STRIKES, SHARK_OFF, SHARK_TRAILS /* a boat */ };                    /* shark-swim-pace's, and 10 */
enum { SHARK_FEET = 0, SHARK_AIR, SHARK_BITES, SHARK_CLAWS, SHARK_KICKS, SHARK_LEAPS /* up to where you are */, SHARK_CLIMBS, SHARK_REELS, SHARK_SWIMS };
enum { SHARK_CLIP_IDLE = 0, SHARK_CLIP_WALK, SHARK_CLIP_RUN, SHARK_CLIP_HOP, SHARK_CLIP_JUMP, SHARK_CLIP_FLIP, SHARK_CLIP_CLIMB, SHARK_CLIP_SNEAK, SHARK_CLIP_BITE,
       SHARK_CLIP_CLAWS, SHARK_CLIP_KICK, SHARK_CLIP_LOOK_BACK, SHARK_CLIP_DEATH, SHARK_CLIPS };                                 /* shark-clip-ms's numbers */

typedef struct {
    int state, slot, hp, max_hp, act, move;
    int sea, seat, wild, pen;              /* it lives in the water; in THE CRATER's (pen); 1 + the scientist's seat, 0 nobody's; he is dead */
    float x, y, z, yaw, v;                 /* its feet; heading (sin, cos), degrees; speed along it */
    float pitch, lean, look, nod;          /* nose up; into a turn; the head off straight ahead, and up: degrees */
    float prone, under, roll;              /* 1 it lies in the water and swims; how far under the surface its back is; belly up */
    int clip, was_clip;
    float phase, was_phase, mix, swing;
    float ring_x, ring_y, ring_z; unsigned ring_ms, land_ms;      /* where it will come down; since when that is marked, and when: 0 = nowhere */
    unsigned hurt_ms, dead_ms, roar_ms;
    int roars, hurts, bites, claws, slams, leaps, steps, splashes, dives, reels, rams, vaults, climbs, soft;      /* what happened (sounds, tests); soft: hits in the gills */
    /* its own business */
    float t;
    int side, last_hp, hit_part, done, n, hot, attacks, laps, dunked;
    float want, vy, fx, fz, goal_x, goal_z, stuck_x, stuck_z, wall_nx, wall_nz, wet_x, wet_z, sea_x, sea_z, pen_x, pen_z, pen_r;      /* where it last swam, and which way the sea is from there */
    unsigned act_ms, move_ms, look_ms, think_ms, kick_ms, rest_ms, reel_ms, hot_ms, stuck_ms, other_ms, dry_ms, slow_ms, snarl_ms, came_ms, maker_born, tired_ms; float run_s, hot_v; struct { float x, z; unsigned until_ms; } via; struct { int side; unsigned until_ms; } hug;
} BigoShark;

typedef struct {
    BigoShark one[BIGO_SHARKS_MAX];
    int came, killed, hinted, sea_came, cost, lived_s;      /* cost: what they took off you; lived_s: how long the dead ones lived, together */
    unsigned next_ms;                      /* the sea's */
    unsigned seen[3], owes_ms[3];          /* the scientists it has looked at (BigoRival.born_ms); one of them brings one, then */
    float wet;                             /* how long you have been in deep water, seconds */
    unsigned crater, look_ms, done[8]; int done_n;      /* THE CRATER you are at (BigoIsle.id), 0 = none; those where he is dead */
    float crater_x, crater_z;
} BigoSharks;

void bigo_sharks_feel(BigoFeelFn fn);      /* the world, as bigo_raptors_feel. NULL: they do not come */
float bigo_shark_scale(void);              /* units to a metre of the model */
int  bigo_sharks_alive(const BigoSharks *h);
BigoShark *bigo_shark_of(BigoSharks *h, int slot);
/* a ray (unit direction) against one: 0 missed, 1 the body, 2 the head, 3 the gills, 4 an arm or a leg, 5 the tail, 6 its back; how far */
int  bigo_shark_ray(const BigoShark *d, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist);

#ifdef __cplusplus
}
#endif
#endif
