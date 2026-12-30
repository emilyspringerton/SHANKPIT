/* apoc.h -- APOCALYPSE_CITY: BIG_O's guns, REDGARDEN's heroes, your horde against theirs.
 *
 * Founder 2026-12-22: "i want a hybrid of both games i want the shooter but lets bring in the heroes too! adding 3 additional
 * abilities is already supported in our UI system ... add this to SHANKPIT as a second game mode after play".
 *
 * One match: the war (bigo_war.h: waves, DNA, cores, the neutral dead) and up to WAR_HEROES_MAX heroes. A hero is an ordinary
 * player slot, so guns, shields, jumping and dying are the engine's own; this adds who they are, three abilities on Q / E / F,
 * and a rival that plays when nobody is in the seat (it only sets a player's inputs, like a human's would be).
 *
 * No globals, no SDL, no sockets: apps/lobby runs it offline and a server can own it as it is. The host ticks the engine, then
 * calls apoc_tick, reports what guns hit, and draws. Numbers: PARENA, stdlib/shankpit/apoc_rules.prn. */
#ifndef APOC_H
#define APOC_H
#include "../common/protocol.h"
#include "bigo_war.h"
#include "apoc_names.h"

enum { APOC_BOLT = 1, APOC_DASH, APOC_PULL, APOC_ZONE, APOC_BURST, APOC_HEAL, APOC_SHIELD, APOC_BLINK, APOC_VEIL, APOC_FUSE };

typedef struct {
    int slot, hero, bot;               /* hero -1: not chosen yet (nothing of theirs moves) */
    unsigned ready_ms[3], veil_until_ms, dash_until_ms;
    float dash_x, dash_z; int dash_k; unsigned char dash_hit[WAR_UNITS_MAX], dash_hit_hero[WAR_HEROES_MAX];
    int was_alive, deaths, hero_kills, casts[3];
    float heal_acc;
    /* the rival's mind */
    unsigned think_ms, cast_ms, burst_ms; int shooting, foe_unit, foe_hero;   /* foe_*: -1 none */
    float err_yaw, err_pitch; float px, pz; unsigned stuck_ms; int side_step;
} ApocHero;

#define APOC_ZONES 24
typedef struct { int kind, side, by, k; float x, y, z, radius; unsigned until_ms, tick_ms; } ApocZone;   /* kind 0 none, APOC_ZONE, APOC_FUSE */

/* something to draw: an ability landed (kind APOC_*, 0 = a kill) */
#define APOC_FX 48
typedef struct { int kind, side; float x, y, z, x2, y2, z2, radius; unsigned at_ms; } ApocFx;

/* the engine's own way of hurting player `slot` (shield, death, credit); by_slot -1: the horde */
typedef void (*ApocHurtFn)(ServerState *s, int slot, int by_slot, int amount, unsigned now_ms);
/* 1 if nothing solid stands between two points */
typedef int (*ApocClearFn)(float x0, float y0, float z0, float x1, float y1, float z1);

typedef struct {
    BigoWar war;
    int started;                       /* everybody has a hero: the war is on */
    int hero_count;                    /* heroes[i] is war.heroes[i] */
    ApocHero heroes[WAR_HEROES_MAX];
    ApocZone zones[APOC_ZONES];
    ApocFx fx[APOC_FX]; int fx_head;
    ApocHurtFn hurt; ApocClearFn clear;
    ServerState *s;                    /* valid during a tick or a call */
    unsigned rng;
} ApocMatch;

void apoc_start(ApocMatch *m, const BigoCity *city, unsigned seed, unsigned now_ms, ApocHurtFn hurt, ApocClearFn clear);
int  apoc_add_hero(ApocMatch *m, int slot, int side, int hero, int bot);   /* its index, or -1 */
void apoc_choose(ApocMatch *m, int h, int hero);
/* the rival's inputs, before the engine ticks */
void apoc_think(ApocMatch *m, ServerState *s, unsigned now_ms);
/* after the engine has ticked */
void apoc_tick(ApocMatch *m, ServerState *s, unsigned now_ms);
int  apoc_cast(ApocMatch *m, ServerState *s, int h, int k, unsigned now_ms);   /* k: 0 Q, 1 E, 2 F. 1 if it went off */
int  apoc_level(const ApocMatch *m, int h);
void apoc_base(const ApocMatch *m, int side, float *x, float *y, float *z, float *yaw);
/* a ray from player `slot` (unit direction) against the horde and the other core; 1 if it hit (damage 0: only asks). Bodies: 0.1 .. 6.5 up, 1.7 wide */
int  apoc_shot(ApocMatch *m, ServerState *s, int slot, float ox, float oy, float oz, float dx, float dy, float dz, float range, int damage, float *at);
void apoc_splash(ApocMatch *m, ServerState *s, int slot, float x, float y, float z, float radius, int damage);
#define APOC_UNIT_R 1.7f
#define APOC_UNIT_H HU(7.0f)
#define APOC_CORE_R 7.0f
#define APOC_CORE_H 26.0f
#endif
