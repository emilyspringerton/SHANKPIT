/* bigo_heli.h -- The Men's helicopter (BIG_O).
 *
 * Founder 2026-12-25: "for 4 wrenches lets have them bring out the helicopter (give the helicopter a gatling gun like the big rig has that shows where he is
 * shooting and similar indicator for oncoming missiles from the helicopter". docs2/specs/BIGO_HELICOPTER.md.
 *
 * ONE OF THEM, over your head, from four wrenches on. It goes round you as low as the houses let it and still see you, and does two things about you, turn
 * about: the gun, whose fire is a ring on the ground that walks after you; and missiles, each of which has its ring before it has left. Break the line and
 * it has to find another place. It is a body like the others: a player slot (witness_ai role HELI, body_scale -1) with a shape of its own
 * (bigo_heli_ray), so your guns, your bow, your backpack and your rockets need not know what it is. Shot down it falls, and that is an explosion too.
 *
 * Every number: PARENA stdlib/shankpit/bigo_heli_rules.prn. It feels the city with rays (physics.h phys_solid_ray) and never flies through a wall. */
#ifndef SHANKPIT_BIGO_HELI_H
#define SHANKPIT_BIGO_HELI_H

#include "../common/protocol.h"
#include "../world/bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { HELI_NONE = 0, HELI_COMES, HELI_FIGHTS, HELI_LEAVES, HELI_FALLS, HELI_WRECK };
enum { HELI_FLIES = 0, HELI_GUN, HELI_MISSILES };
#define HELI_BOLTS 6

typedef struct { int on; float x, y, z, x0, y0, z0, to_x, to_y, to_z; unsigned t0, t1; } HeliBolt;      /* t0: it leaves; t1: it is there */
typedef struct {
    int state, slot, act, hp, max_hp, level;
    float x, y, z, yaw, vx, vy, vz;        /* its middle; the way its nose points (sin, cos), degrees; units a second */
    float pitch, bank;                     /* nose down, over to its right: degrees */
    float aim_x, aim_y, aim_z;             /* where its gun's fire falls */
    float spot_x, spot_y, spot_z;          /* where its light falls */
    int sees, lit;                         /* it has you in sight; its light is on */
    unsigned state_ms, act_ms, hurt_ms, dead_ms;
    int rounds, launched, hits, came, killed;      /* what it did (sounds, tests, the score) */
    HeliBolt bolt[HELI_BOLTS];
    /* its own business */
    float goal_x, goal_y, goal_z, spin; int side, last_hp, acts, salvo, blocked; unsigned next_ms, post_ms, rest_ms, shot_ms, salvo_ms, see_ms, seen_ms;
} BigoHeli;

typedef int (*HeliFeelFn)(const float o[3], const float d[3], float *t, float n[3]);      /* bigo_raptor.h's BigoFeelFn */
void bigo_heli_feel(HeliFeelFn fn);
int  bigo_heli_up(const BigoHeli *g);      /* there is one in the air that is not yet falling */
/* a ray (unit direction) against it: 0 a miss, 1 its body, 2 the glass or the tail rotor, 3 a rotor blade's worth of nothing (never); how far */
int  bigo_heli_ray(const BigoHeli *g, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist);
/* an explosion of yours at (x, y, z): what reaches it, 0 for none */
int  bigo_heli_splash(const BigoHeli *g, float x, float y, float z, float radius, int damage);
/* where its gun is, in the world */
void bigo_heli_muzzle(const BigoHeli *g, float at[3]);

#ifdef __cplusplus
}
#endif
#endif
