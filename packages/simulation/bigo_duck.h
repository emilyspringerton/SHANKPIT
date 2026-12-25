/* bigo_duck.h -- THE DUCK, BIG_O's raid boss.
 *
 * Founder 2026-12-23: "bring in DUCK the hero from apocalpyse city ... as a raid boss have him have a fear mechanic where both hordes
 * are feared by duck periodically and he walks around putting down dragon eggs so he is trying to basically fear you into the eggs
 * to hatch the baby dragons; this should be like a serious raid boss have it drop one of the three legendary katanas"; "the first
 * time you max your horde that should trigger duck basically".
 *
 * Who he is, what he says and every number: PARENA stdlib/shankpit/bigo_duck_rules.prn (and TYLER/multiverse_heroes.md 103). This
 * file walks him, keeps the eggs, runs everybody who is afraid, and does the damage.
 *
 * HE IS A BODY (a player slot, witness_ai role DUCK, three times your size): guns, blades, the backpack and your horde hit him as they
 * hit anything. AN EGG is not one: it is a place, and bigo_duck_egg_ray says when a shot meets it. A BABY DRAGON is one of
 * witness_ai's zombies with a mark on its slot: it walks, bites, is shot and is counted like them; its breath, and what it spits, are this file's.
 *
 * FEAR takes your legs and your hands, never your eyes: whoever reads the pad asks bigo_duck_fear_pad what it says instead. */
#ifndef SHANKPIT_BIGO_DUCK_H
#define SHANKPIT_BIGO_DUCK_H

#include "../common/protocol.h"
#include "../world/bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { BIGO_DUCK_NONE = 0, BIGO_DUCK_COMING /* you have been told */, BIGO_DUCK_FIGHT, BIGO_DUCK_BOW /* he has had enough */, BIGO_DUCK_GONE };
enum { BIGO_DUCK_WALK = 0, BIGO_DUCK_LAY, BIGO_DUCK_QUACK, BIGO_DUCK_YANK, BIGO_DUCK_PECK, BIGO_DUCK_LIFT, BIGO_DUCK_SMOKE };   /* duck-choose's numbers */
enum { BIGO_EGG_NONE = 0, BIGO_EGG_SITS, BIGO_EGG_FLIES, BIGO_EGG_CRACKS };
enum { BIGO_BLADE_NONE = 0, BIGO_BLADE_MASAMUNE, BIGO_BLADE_MURAMASA, BIGO_BLADE_MIKAZUKI, BIGO_BLADES };   /* = SwordState.legend */
#define BIGO_EGGS_MAX 24
#define BIGO_SPITS_MAX 20
#define BIGO_DUCK_ALLIES 32      /* = BIGO_CLONES_MAX */

typedef struct {
    int state, hp;
    float x, y, z;                         /* where it is; flying: where it is going */
    float x0, y0, z0;                      /* and where from */
    unsigned at_ms, end_ms;                /* since when; when it lands, or hatches */
    int black;                             /* one of the black ones (bigo_counsel.h) */
} BigoEgg;
typedef struct { int on; float x, y, z, vx, vy, vz; unsigned end_ms; int by; } BigoSpit;      /* a ball of fire, metres a second, and whose */

typedef struct {
    int state, act, phase;
    int slot, hp, max_hp;
    float x, y, z, yaw;                    /* (sin, cos) heading */
    unsigned state_ms, act_ms, act_end_ms;
    unsigned lay_ms, quack_ms, yank_ms, peck_ms, lift_ms;    /* when each is ready again */
    float line_x, line_z;                  /* the yank: where its line points */
    unsigned pull_until_ms;                /* you are on your way to him */
    unsigned fear_until_ms; float fear_dx, fear_dz;          /* you, running, and which way */
    float would_dx, would_dz;              /* he is drawing breath: the way you would run from here */
    unsigned resist_ms, quacked_ms;        /* you turned it aside; the last one */
    BigoEgg eggs[BIGO_EGGS_MAX];
    unsigned char whelp[MAX_CLIENTS];      /* that body is a baby dragon */
    unsigned breath_ms[MAX_CLIENTS];       /* it breathes then: its throat glows for a while before */
    BigoSpit spits[BIGO_SPITS_MAX];
    unsigned smoke_ms; float smoke_x, smoke_y, smoke_z;      /* the last smoke bomb */
    int blade; float chair_x, chair_y, chair_z;              /* what he left: a katana across a folding chair; 0 = nothing there */
    unsigned hurt_ms, dead_ms;
    int came, due, killed; unsigned rest_ms;      /* rest: not again before then */
    int laid, hatched, broken, quacks, resisted, yanks, pulled, pecks, lifts, spat, burnt;   /* what happened (sounds, tests, the end card) */
    /* his own business */
    int side, last_hp, sees, said, gone_down, paid;
    unsigned lost_ms, look_ms, stuck_ms;
    float head, stuck_x, stuck_z;
    unsigned b_fear_ms[MAX_CLIENTS]; float b_dx[MAX_CLIENTS], b_dz[MAX_CLIENTS];             /* theirs */
    unsigned c_fear_ms[BIGO_DUCK_ALLIES]; float c_dx[BIGO_DUCK_ALLIES], c_dz[BIGO_DUCK_ALLIES];   /* yours */
} BigoDuck;

const char *bigo_duck_name(void);
const char *bigo_blade_name(int blade);
const char *bigo_blade_line(int blade);                       /* what it does, for the HUD */
int  bigo_duck_fighting(const BigoDuck *d);
/* you are afraid: what your pad says now, for a view that looks along yaw (degrees, the engine's own). What it said still counts a
 * little. 1 = so it is, and the hands are empty: no shot, no jump, no ability */
int  bigo_duck_fear_pad(const BigoDuck *d, unsigned now_ms, float yaw, float *fwd, float *str);
/* a ray (unit direction) against the eggs: the first within max_dist, 1 + its number, and how far. 0 = none */
int  bigo_duck_egg_ray(const BigoDuck *d, unsigned now_ms, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist);
void bigo_duck_egg_at(const BigoEgg *e, unsigned now_ms, float *x, float *y, float *z);   /* where it is, in the air too */
int  bigo_duck_eggs(const BigoDuck *d);
int  bigo_duck_whelps(const BigoDuck *d);

#ifdef __cplusplus
}
#endif
#endif
