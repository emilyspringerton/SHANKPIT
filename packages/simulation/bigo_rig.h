/* bigo_rig.h -- BIG RIG, the boss of BIG_O's parking lots: a semi that got up and walks.
 *
 * Founder 2026-12-23: "can we design a giant stompy trucky boss for the giant open parkinglot area / he should be giant and stompy
 * and have a ton of HP but he shouldnt really chase you out of his area too far but his area is huge".
 *
 * One to a lot (a PARK district, 624 metres a side), one lot at a time: the nearest. He kneels in the middle of it until you
 * come close or shoot him, fights you all over it, steps into the street round it and no further, and goes home when you have gone.
 * What he does and every number of it is PARENA (stdlib/shankpit/bigo_rig_rules.prn); this file walks him, places his feet,
 * and does the damage.
 *
 * HE IS A BODY LIKE THE OTHERS: a player slot (witness_ai role RIG), so the backpack, your horde, the Ultimates and the count
 * of the dead need not know him. Only two things are his own. His slot does not walk by the engine's physics: he moves when a
 * foot does, and this file puts him there. And he is far too big for the engine's two spheres, so his slot has a body_scale
 * below zero, which tells physics.h to ask bigo_rig_ray: the same joints the client draws (bigo_rig_pose), so what you see is
 * what you hit. His windscreen is his head. */
#ifndef SHANKPIT_BIGO_RIG_H
#define SHANKPIT_BIGO_RIG_H

#include "../common/protocol.h"
#include "../world/bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { BIGO_RIG_NONE = 0, BIGO_RIG_ASLEEP, BIGO_RIG_RISING, BIGO_RIG_FIGHT, BIGO_RIG_HOME /* walking back */, BIGO_RIG_KNEEL, BIGO_RIG_DOWN };
enum { BIGO_RIG_WALK = 0, BIGO_RIG_STOMP, BIGO_RIG_GUN, BIGO_RIG_LEAP };   /* what he is doing about you (rig-choose) */
#define BIGO_RIG_LOTS 12

typedef struct {
    int slot;                              /* his player slot; 0 = he has none (not here, or down) */
    int state, act;                        /* BIGO_RIG_*, and in a fight what he is doing */
    int hp, max_hp, mad;
    float x, y, z, yaw;                    /* between his feet, on the ground; (sin, cos) heading of his hips */
    float foot_x[2], foot_y[2], foot_z[2]; /* left, right: where each is now, off the ground while it swings */
    float crouch, lean, twist, arm, aim_pitch;   /* 0..1 down on his knees; degrees forward; his top against his hips; 0..1 the gun up; degrees */
    float spin;                            /* the barrels */
    float aim_x, aim_y, aim_z;             /* where the gun's fire is falling */
    float mark_x, mark_y, mark_z;          /* where a stomp or a leap will come down */
    unsigned state_ms, act_ms;             /* since when */
    unsigned mark_ms;                      /* when it lands; 0 = nothing is coming down */
    float ring_x, ring_y, ring_z, ring_m; unsigned ring_ms;   /* the ground running out from the last one; how far it goes; 0 = none */
    unsigned shook_ms; int shook;          /* the last time the ground shook, and how hard, for the client: rig-shake-permille's force */
    unsigned horn_ms, dead_ms;
    int steps, stomps, bursts, leaps;      /* what he did (sounds, tests) */
    /* his own business */
    int cell_x, cell_z;                    /* his lot, in districts */
    int swing;                             /* which foot is in the air, -1 none */
    unsigned swing_ms, swing_end_ms, land_ms;
    float fx0, fz0, fy0, fx1, fz1, fy1;    /* that foot: from, to */
    float bx0, bz0, bx1, bz1, yaw0, yaw1;  /* and what the rest of him does meanwhile */
    unsigned next_ms[4], shot_ms, hurt_ms, lost_ms, look_ms, mend_ms, crash_ms[MAX_BUGGIES];
    int kind_ring, ring_hit, again, stomper, last_hp, sees;
    float ring_was;
    int cleared[BIGO_RIG_LOTS][2], clears; /* lots whose rig is down: empty for the rest of the run */
    int woken, killed, noted, paid, booms;
} BigoRig;

/* his joints, in the world. [0] left, [1] right */
typedef struct {
    float hips[3], chest[3], cab[3];       /* middles */
    float hip[2][3], knee[2][3], ankle[2][3];
    float shoulder[2][3], elbow[2][3], hand[2][3], muzzle[3];   /* the right arm is the gun */
    float yaw, top_yaw, lean;              /* degrees */
} BigoRigPose;
void bigo_rig_pose(const BigoRig *g, BigoRigPose *p);

/* a ray (unit direction) against him: 0 a miss, 1 his body, 2 his windscreen, and how far */
int  bigo_rig_ray(const BigoRig *g, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist);
/* an explosion of yours at (x, y, z): what reaches him, 0 for none */
int  bigo_rig_splash(const BigoRig *g, float x, float y, float z, float radius, int damage);

const char *bigo_rig_name(void);
int  bigo_rig_fighting(const BigoRig *g);
/* the lot he belongs to, its edges */
void bigo_rig_lot(const BigoCity *c, int cell_x, int cell_z, float *x0, float *z0, float *x1, float *z1);
/* where to look for one: the middle of the nearest lot whose rig still stands, within max_m of (x, z); 0 = none */
int  bigo_rig_nearest(const BigoRig *g, const BigoCity *c, float x, float z, float max_m, float *lx, float *lz);

#ifdef __cplusplus
}
#endif
#endif
