/* bigo_rivals.h -- the enemy SCIENTISTS of BIG_O, as actors.
 *
 * Founder 2026-12-22: "we need to add an enemy type scientist they are an actor level api in shankpit its basically this is
 * the multiplayer is there are enemy scientists that have their own zombie hordes".
 *
 * A scientist does what you do: harvests DNA from the ground, turns wild zombies into a horde of one strain, sends it at you
 * and at the other scientists. Each sits in a SEAT (0..BIGO_RIVALS_MAX-1), and a seat is driven only through this:
 *
 *     bigo_rival_observe(run, state, seat, &view)          what they can see, plain numbers
 *     bigo_rival_act(run, state, seat, &action, now)       one typed action; checked, then done, or refused with a reason
 *
 * A refused action changes nothing (the rule of docs/ACTOR_API_VS0.md and actor_scenario.h). Whoever fills in the actions is
 * the player in the seat. By default that is bigo_rival_brain, the PARENA rule rival-plan; bigo_rivals_set_policy puts
 * something else there: a script in a test, a bot, and when BIG_O's streets go online, the other player's client. View and
 * action are flat structs with no pointers, so they can go over a wire as they are. NOTHING SENDS THEM OVER ONE YET: today the
 * scientists are played by the rule, on your machine.
 *
 * The bodies are witness_ai's (role SCIENTIST, owned hordes); every number is PARENA: stdlib/shankpit/bigo_rival_rules.prn. */
#ifndef SHANKPIT_BIGO_RIVALS_H
#define SHANKPIT_BIGO_RIVALS_H

#include "bigo_run.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int seat, alive, plan;                /* plan: what they last said they are doing (BIGO_PLAN_*) */
    float x, y, z;
    int hp_pct, strain, dna;
    int horde, load, cap;                 /* bodies; what they weigh (a climber is two) against what this one can hold */
    int foe, sees_foe;                    /* the enemy they mind: 0 = you, else a player slot, -1 = nobody; a clear line to it */
    float foe_x, foe_z, foe_m;            /* 999 = nobody */
    int wild; float wild_x, wild_z, wild_m;      /* the nearest zombie of nobody's, -1 / 999 = none */
    int strand; float dna_x, dna_z, dna_m;       /* the nearest strand (an index), -1 / 999 = none */
    float noise_x, noise_z;               /* where the city says the shooting is */
    int can_raise, can_ray;               /* those clocks have run */
} BigoRivalView;

enum { BIGO_ACT_NONE = 0,
       BIGO_ACT_MOVE,                     /* walk to (x, z), by the streets */
       BIGO_ACT_RAISE,                    /* take wild zombie `target` into the horde */
       BIGO_ACT_HARVEST,                  /* take strand `target` */
       BIGO_ACT_RAY,                      /* the sidearm, at `target` (0 = you) */
       BIGO_ACT_ATTACK,                   /* the horde: go for `target` (0 = you) */
       BIGO_ACT_GUARD,                    /* the horde: come back */
       BIGO_ACT_SAY };                    /* target = BIGO_PLAN_*: what they are about (the HUD, and `plan` next time) */
typedef struct { int type, target; float x, z; } BigoRivalAction;

/* why not. 0 = done */
enum { BIGO_ACT_OK = 0, BIGO_ACT_DEAD, BIGO_ACT_BAD, BIGO_ACT_NO_TARGET, BIGO_ACT_TOO_FAR, BIGO_ACT_NOT_YET, BIGO_ACT_FULL,
       BIGO_ACT_NO_LINE };

#define BIGO_RIVAL_ACTS 6
/* the player in a seat: up to BIGO_RIVAL_ACTS actions for this view; how many */
typedef int (*BigoRivalPolicy)(const BigoRivalView *v, BigoRivalAction out[BIGO_RIVAL_ACTS], void *user);

int  bigo_rival_observe(const BigoRun *r, const ServerState *s, int seat, unsigned now_ms, BigoRivalView *out);   /* 0 = nobody there */
int  bigo_rival_act(BigoRun *r, ServerState *s, int seat, const BigoRivalAction *a, unsigned now_ms);              /* BIGO_ACT_OK or why not */
int  bigo_rival_brain(const BigoRivalView *v, BigoRivalAction out[BIGO_RIVAL_ACTS], void *user);                   /* the default player */
void bigo_rivals_set_policy(int seat, BigoRivalPolicy fn, void *user);   /* NULL = the default */

/* one scientist into an empty seat, now, with their first zombies (tests, a debug view). strain 0 = by the rule. Their slot or -1 */
int  bigo_rival_spawn_at(BigoRun *r, ServerState *s, int seat, int strain, float x, float y, float z, unsigned now_ms);
/* one who lives at (x, z) and stays there, alone: the rock in THE CRATER. In STORY too. He is gone when you are far away. His slot or -1; anybody like that about? */
int  bigo_rival_settle(BigoRun *r, ServerState *s, float x, float y, float z, int hp, unsigned now_ms);
int  bigo_rivals_settled(const BigoRun *r);
int  bigo_rival_seat_of(const BigoRun *r, int slot);   /* the seat of this body, -1 */
const char *bigo_rival_name(const BigoRival *v);

/* called by bigo_run_tick: arrivals, thinking, walking, the hordes' orders; and by its count of the dead */
void bigo_rivals_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms);
void bigo_rival_fell(BigoRun *r, ServerState *s, int slot, int yours, unsigned now_ms, int *xp, int *flow);

#ifdef __cplusplus
}
#endif

#endif /* SHANKPIT_BIGO_RIVALS_H */
