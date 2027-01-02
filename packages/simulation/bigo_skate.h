/* bigo_skate.h -- a skateboard: it rolls, it pops, it goes round, and its trucks sit on an edge.
 *
 * Founder 2027-01-01: "can we bring skateboarding to SHANKPIT? there is an implementation in GF; we can add it to snugpit or something", "the GF
 * implementation is limited no ollie or grinding yet", "ollie grind kickflip is enough". GF's board (gf/tools/skater.py) is what this one looks like; GF's
 * shark only looks as if he rode it, and walks. Here the board is what moves you:
 *   PUSH      W, and it rolls on. S is a foot on the ground. A and D steer, as they steer a car: the board goes where its nose points
 *             The push button (a click, a controller's X; in the air it is the kickflip): a push each, and only that gets you flat out
 *   HILLS     it runs down them and slows up them; off the end of a ramp you fly the way you were going
 *   OLLIE     the jump key, when you let go of it. Held, you wind up, and it is a higher one
 *   KICKFLIP  the jump key again in the air, or a click
 *   SPIN      A and D in the air turn you and the board, as long as you hold them. Nothing else does. Half way round you land switch; across, and it is SKETCHY
 *   VERT      a wall that is a quarter of a circle (the park's). Up it, straight up into the air, and down it again: backwards, unless you turned. W in the curve is a pump
 *   SWITCH    off a wall, or back down a bank, it does not roll backwards: you turn round and ride the other way, other foot first
 *   SLIDE     pull back while you steer, and it comes round across the way you go, like a car on its handbrake. Let go, and it goes where its nose points
 *   GRIND     come down along an edge. Any edge of anything: the slab's ledge and rail, the jetty, a bench, a wall in town
 * H gets you on and off it. Only SNUGPIT lets you (bigo_cozy.c). Nobody is hurt on it: what goes wrong is SKETCHY, and costs you your way.
 * docs2/specs/BIGO_SKATE.md is the whole of it. Numbers: PARENA bigo_skate_rules.prn. It asks physics.h for three things, so that whoever links a run without
 * it still can (bigo_skate_begin). */
#ifndef SHANKPIT_BIGO_SKATE_H
#define SHANKPIT_BIGO_SKATE_H
#include "../common/protocol.h"
#include "../world/bigo_city.h"

enum { SKATE_ON_SAND = 0, SKATE_ON_GRASS, SKATE_ON_ROCK, SKATE_ON_PATH, SKATE_ON_HARD };
enum { SKATE_OLLIE = 0, SKATE_KICKFLIP, SKATE_GRIND, SKATE_SKETCHY, SKATE_DOUBLE, SKATE_SPIN = 20 };      /* skate-word's numbers; a spin is its degrees, line_m */
/* what has just happened, for the ears; the host sets heard back to 0 */
enum { SKATE_HEARD_ON = 1, SKATE_HEARD_OFF = 2, SKATE_HEARD_PUSH = 4, SKATE_HEARD_POP = 8, SKATE_HEARD_FLIP = 16, SKATE_HEARD_CATCH = 32, SKATE_HEARD_LAND = 64, SKATE_HEARD_GRIND = 128, SKATE_HEARD_LEAVE = 256, SKATE_HEARD_BUMP = 512, SKATE_HEARD_SKETCHY = 1024, SKATE_HEARD_SLIDE = 2048 };
#define SKATE_LINE 12

typedef struct {
    int on;                                    /* you are on it */
    float head, v;                             /* where its nose points (degrees, as PlayerState.yaw); how fast it goes there, units a tick. Below 0: backwards */
    float steer;                               /* -1..1, eased: how far you lean into it */
    int ground;                                /* SKATE_ON_* */
    float tilt, bank;                          /* of what it stands on, along it and across (rise per unit) */
    int air, popped, ramp, jump_was;           /* ticks since it was last on something; that was an ollie; and it was off a slope: less pulls at it */
    int wind;                                  /* ticks the jump key has been down, on the ground (0: it is not) */
    int slide; float slip;                     /* ticks into a power slide (0: none); how far round from the way it goes its nose is, degrees */
    float sx, sz, y, climb;                    /* the way we sent it last tick; how high it was then, and how much that was up */
    int foot, foot_was, foot_on, foot_next;    /* the host: the push button is down. It was; it went down on the ground; and a press that waits for its push, ticks */
    int strong;                                /* this push is the button's */
    int sw, bumped;                            /* the other foot is in front; ticks since you ran into something, downwards */
    int vert, vair; float arc, along, va, vs, over, most, nose;      /* on wall vert - 1 (0: none), and over the top of it. How far round the curve (radians), along it; how fast, along and
                                                * up; how high over the lip, and the most of that; where the nose points on it, degrees round from straight up, to the right */
    float whirl, spun, fall; int skid;         /* in the air: how fast you turn, degrees a tick to the right, and how far round that was; how fast you came down; and it came down across the way it goes */
    int push, kick;                            /* ticks into a push (0: none); the foot is off the board */
    int flip, flipped;                         /* ticks into a kickflip (0: none); how many since you left the ground */
    int want_flip;                             /* the host: a click */
    int sketchy;                               /* ticks left of it */
    int grind, again; float a[3], b[3], at, side, metres;      /* an edge, and how far along it; ticks until the next; which side of it you came from; how far you have slid */
    int line[SKATE_LINE], lines; float line_m[SKATE_LINE];     /* the tricks since you were last on the ground, and how long each grind was */
    unsigned line_ms, done_ms; int done;       /* since when; and it has been landed (1), or nearly (2), then */
    int ollies, flips, grinds, best_cm;        /* kept: how often, and the longest grind, hundredths of a metre */
    int landed;                                /* for the mode: how many tricks that was; it sets it back to 0 */
    int did;                                   /* bits: you have pushed, popped, flipped, ground, slid, pushed with the button, spun. What is not done yet is still explained */
    int heard; unsigned on_ms;
} BigoSkate;

typedef int (*SkateUnderFn)(float x, float y, float z, float down, float *at, float n[3]);      /* physics.h phys_under */
typedef int (*SkateEdgeFn)(const float p[3], float wx, float wz, float reach, float lo, float hi, float cs, float longest, float drop, float a[3], float b[3]);      /* physics.h phys_edge_near */
/* whose board the hook moves, and what it stands on. NULL: nobody's */
void bigo_skate_begin(void *run, const BigoCity *city, SkateUnderFn under, SkateEdgeFn edge);
int  bigo_skate_body(PlayerState *p, unsigned int now);      /* physics.h phys_set_board_hook */
/* on to it, or off: 1 you are on it now, 0 off, -1 not here (in the water, in the air, at the wheel) */
int  bigo_skate_toggle(void *run, PlayerState *p, unsigned int now);
void bigo_skate_off(void *run, PlayerState *p);
/* the words for what you are doing, or have just done; 0 none. how: 1 still at it, 2 landed, 3 sketchy. fade 0..1 */
int  bigo_skate_says(const BigoSkate *k, unsigned int now, char *out, int size, float *fade);
#endif
