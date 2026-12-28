/* bigo_raptor.h -- the raptors (BIG_O).
 *
 * Founder 2026-12-25: "add velociraptor enemies that start spawning after you defeat duck / they should be coordinated high speed pack hunters".
 * docs2/specs/BIGO_RAPTORS.md.
 *
 * THE PACK HUNTS, not the raptor. They come up all round you, low and a long way off. One of them walks into your view and stays there; the others go
 * round. When they are where they want to be it calls, and the ones you are not looking at go for you, timed to arrive together: a leap, a bite or
 * two, through you and out the other side, and the next are already on their way. Kill one and they break off and begin again; the last of them runs to
 * fetch more. Everything they decide is PARENA stdlib/shankpit/bigo_raptor_rules.prn.
 *
 * IN STORY THEY LIVE HERE, before THE DUCK and all: a pack goes its own way through the streets, across yours, after whoever is slow, and leaves you alone
 * until you come too near or hurt one (RAPTORS_ROAM).
 *
 * ONE OF THEM is a body (a player slot, witness_ai role RAPTOR, body_scale -1) that runs on the world as it is, felt with rays: ground, roofs, cars. It
 * goes over what is lower than itself without slowing down, and up a wall when you are on top of it. Its look is a GOLDENBAND skeleton and thirteen
 * clips (assets/goldenband/raptor); this file only says which clip, and how far into it, and knows nothing about files. */
#ifndef SHANKPIT_BIGO_RAPTOR_H
#define SHANKPIT_BIGO_RAPTOR_H

#include "../common/protocol.h"
#include "../world/bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BIGO_RAPTORS_MAX 8
enum { BIGO_RAPTOR_NONE = 0, BIGO_RAPTOR_LIVE, BIGO_RAPTOR_DEAD };
enum { RAPTOR_STALK = 0, RAPTOR_BAIT, RAPTOR_FLANK, RAPTOR_CHARGE, RAPTOR_PEEL, RAPTOR_FLEE, RAPTOR_SHORE, RAPTOR_ROAM, RAPTOR_PREY };        /* raptor-pace's numbers */
enum { RAPTOR_FEET = 0, RAPTOR_AIR /* over something, or off something */, RAPTOR_LEAP /* at you */, RAPTOR_HOP /* out of your sights */, RAPTOR_CLIMBS, RAPTOR_TEARS, RAPTOR_REELS };
enum { RAPTOR_CLIP_IDLE = 0, RAPTOR_CLIP_WALK, RAPTOR_CLIP_RUN, RAPTOR_CLIP_HOP, RAPTOR_CLIP_JUMP, RAPTOR_CLIP_CLIMB, RAPTOR_CLIP_SNEAK, RAPTOR_CLIP_SNEAK_UP, RAPTOR_CLIP_SNAP,
       RAPTOR_CLIP_CALL, RAPTOR_CLIP_KICK, RAPTOR_CLIP_LOOK_BACK, RAPTOR_CLIP_DEATH, RAPTOR_CLIPS };                 /* raptor-clip-ms's numbers */
enum { RAPTORS_NONE = 0, RAPTORS_GATHER, RAPTORS_SET, RAPTORS_STRIKE, RAPTORS_BREAK, RAPTORS_ROAM /* about the city on its own business */ };

typedef struct {
    int state, slot, hp, max_hp, act, move;
    float x, y, z, yaw, v;                 /* its feet; heading (sin, cos), degrees; speed along it */
    float pitch, lean, look, nod;          /* nose up; into a turn; the head off straight ahead, and up: degrees */
    int clip, was_clip;                    /* which clip, and the one it comes from */
    float phase, was_phase, mix, swing;    /* how far into each, degrees of 360; how much of the new one; how far the legs swing, 1 as made */
    unsigned hurt_ms, dead_ms, call_ms;
    int calls, snarls, hurts, leaps, bites, steps, dodges, vaults, climbs, landed;      /* what happened (sounds, tests) */
    /* its own business */
    float t;                               /* into its clip, seconds */
    int side, station, last_hp, hit_part, bitten, tears, done, n, wary /* it has stopped, and looks at you */, eats;
    float want, pace, vy, fx, fz, goal_x, goal_z, stuck_x, stuck_z, wall_nx, wall_nz, stride;
    unsigned look_ms, dodge_ms, bite_ms, act_ms, move_ms, stuck_ms, came_ms, snarl_ms, other_ms;
} BigoRaptor;

typedef struct {
    BigoRaptor one[BIGO_RAPTORS_MAX];
    int loose;                             /* THE DUCK is down: they are out there */
    int packs, size, phase, due, on;       /* packs so far; how many this one was; RAPTORS_*; still to come round the corner; there is one */
    unsigned next_ms, phase_ms, strike_ms, grip_ms, came_ms;
    float come_deg;                        /* the side this pack comes from */
    int killed, fell, escaped, strikes, together;      /* together: how many were on their way at once in the last strike */
    /* STORY, THE DUCK not beaten: this pack lives here. Where its way leads, whom it is after, what is left of him, and since when you are too near */
    int by_you, roam, roams, leaving, mark, way_n, fed; float way_x, way_z, food_x, food_z; unsigned roam_ms, way_ms, mark_ms, next_mark_ms, feed_ms, near_ms, hunt_ms, stare_ms;
} BigoRaptors;

/* how they feel the world: the nearest solid thing along o .. o + d (physics.h phys_solid_ray). NULL: they do not come */
typedef int (*BigoFeelFn)(const float o[3], const float d[3], float *t, float n[3]);
void bigo_raptors_feel(BigoFeelFn fn);
float bigo_raptor_scale(void);             /* units to a metre of the model */
int  bigo_raptors_alive(const BigoRaptors *h);
BigoRaptor *bigo_raptor_of(BigoRaptors *h, int slot);
/* a ray (unit direction) against one: 0 missed, 1 the body, 2 the head, 3 the tail, 4 a leg; how far */
int  bigo_raptor_ray(const BigoRaptor *d, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist);

#ifdef __cplusplus
}
#endif
#endif
