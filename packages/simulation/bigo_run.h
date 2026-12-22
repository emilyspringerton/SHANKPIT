/* bigo_run.h -- BIG_O's run: the action-roguelike loop over the zombie city, with a backpack that fires when you do.
 *
 * Founder 2026-12-21: "this is the megabonkification of shankpit ... there needs to be powerups ... a backpack that has
 * lazers cannons generators". After the first build: "the backpack system doesnt totally make sense lets not have it do
 * it spacially ... railgun gets powered automatically lazer powered automatically cannon automatically the generator
 * etc can be a power up like increased weapon damage add some more powerups ... remember we want to evolve this into a
 * game where we are also cloning the zombies that we are fighting and fighting with pets ... lets be really careful
 * with the game loop right now its fun".
 *
 * A RUN, start to finish:
 *   DRAFT    pick one Ultimate of three (DEADWEIGHT's Flow ultimates). The world waits.
 *   PLAY     the zombie city. Your gun is yours to aim; the BACKPACK fights on its own: each weapon in it (Pulse Laser,
 *            Railgun, Siege Cannon) is powered by itself and fires on its own clock at the zombies around you. The rest
 *            of D2's parts are power-ups (Generator: damage, Amplifier: fire rate, ...), and the Clone Vat grows
 *            zombie clones that fight beside you. Kills give XP and FLOW (0..300); Q spends all your Flow on the
 *            Ultimate at its tier (100 / 200 / 300). Crates give XP; rooftop SHRINES give a power-up outright.
 *   OFFER    a level (or a shrine) offers three items: a new weapon or power-up, or a level of one you have. The world
 *            waits.
 *   HEAT     the city answers what it SEES you do (0..600, five stars). A zombie killed in front of people is a little, a
 *            citizen or a Man is a lot. At one star The Men look for you, from two they shoot on sight, and every star
 *            sends more. It cools only out of their sight after a quiet spell: H silences the pack so you can lie low.
 *            Running hot pays more XP. (GTA3's loop on BIG_O's rule: "if they don't see it, it isn't real".)
 *   CARS     BEDROCK RACERS rally cars stand in the streets (F in and out): run the horde down; the bodywork takes most
 *            of what is thrown at you until it burns.
 *   DEAD     the run is over: time, kills, level, score, best. A new run is a new city seed.
 *
 * The host (apps/lobby) owns the world: it pauses the simulation while bigo_run_paused(), applies damage through the
 * hook (so the physics state stays in one translation unit), draws bigo_run's effects, clones, the HUD and the pickups.
 * Every number is PARENA: stdlib/shankpit/bigo_run_rules.prn -> bigo_run_rules.c. */
#ifndef SHANKPIT_BIGO_RUN_H
#define SHANKPIT_BIGO_RUN_H

#include "../common/protocol.h"
#include "../world/bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { BIGO_PHASE_DRAFT = 0, BIGO_PHASE_PLAY, BIGO_PHASE_OFFER, BIGO_PHASE_DEAD };
enum { BIGO_ULT_FINAL_SPARK = 0, BIGO_ULT_GLACIAL_PRISON, BIGO_ULT_UNBREAKABLE_WILL, BIGO_ULT_REQUIEM, BIGO_ULT_WISH,
       BIGO_ULT_MONSOON, BIGO_ULT_COUNT };
enum { BIGO_FX_LASER = 1, BIGO_FX_RAIL, BIGO_FX_SHELL, BIGO_FX_BEAM, BIGO_FX_RING, BIGO_FX_FREEZE, BIGO_FX_PICKUP, BIGO_FX_BITE, BIGO_FX_RISE, BIGO_FX_HUSK, BIGO_FX_SHOT };
/* the backpack: three weapons, then D2's other parts as power-ups (the PARENA rules' item numbers) */
enum { BIGO_ITEM_LASER = 0, BIGO_ITEM_RAIL, BIGO_ITEM_CANNON,
       BIGO_ITEM_GENERATOR, BIGO_ITEM_AMPLIFIER, BIGO_ITEM_TITANIUM, BIGO_ITEM_BULWARK, BIGO_ITEM_MENDER,
       BIGO_ITEM_BATTERY, BIGO_ITEM_AETHER, BIGO_ITEM_CRYO, BIGO_ITEM_CLONE_VAT, BIGO_ITEM_CRYPT, BIGO_ITEM_COUNT };
#define BIGO_WEAPONS 3
#define BIGO_CLONES_MAX 16   /* your zombies: three vat clones + the Crypt's risen */
#define BIGO_BUGS_MAX 4

#define BIGO_OFFERS 3
#define BIGO_FX_MAX 96
#define BIGO_HERO_MAX_HEALTH 100

/* one of YOUR zombies -- grown in the Clone Vat, or risen from the Crypt: walks with the hero, bites what comes near,
 * is bitten back (simulated here, no physics slot) */
enum { BIGO_ALLY_VAT = 0, BIGO_ALLY_RISEN = 1 };
typedef struct {
    int active, kind;          /* BIGO_ALLY_* */
    float x, y, z, yaw;
    int hp, max_hp;
    int target;                /* player slot it is going for, -1 none */
    unsigned next_bite_ms;
    unsigned until_ms;         /* a risen one crumbles at this time (0 = stays) */
    unsigned born_ms;
} BigoClone;

/* a Giant Zombie Bug the run sent (witness_ai owns its body and its PARENA brain; the run owns its molt clock) */
typedef struct {
    int slot;                  /* player slot, 0 = free */
    int instar, max_hp;
    float molt;                /* 0..1 toward the next molt */
    int last_meals;            /* GiantBugState.meals last frame: more = it ate */
    unsigned dead_ms;          /* when it fell (0 = alive) */
    float x, y, z, yaw, moving;  /* for the draw */
    int hp;
} BigoBug;

typedef struct {
    int kind;                  /* BIGO_FX_* */
    float x0, y0, z0, x1, y1, z1;
    float radius;
    unsigned start_ms, end_ms;
} BigoFx;

/* the rally cars in the streets (bigo_cars.c) */
#define BIGO_CARS_SPENT 16
typedef struct {
    int opened;                          /* the first streets have been parked */
    unsigned next_park_ms;
    unsigned char mine[MAX_BUGGIES];     /* a car this run parked */
    unsigned home[MAX_BUGGIES];          /* the street it stood in */
    unsigned wreck_ms[MAX_BUGGIES];
    unsigned spent[BIGO_CARS_SPENT], spent_until_ms[BIGO_CARS_SPENT];   /* streets whose car was wrecked: empty for a while */
    int spent_head;
    unsigned ram_until_ms[MAX_CLIENTS];
    int rammed, wrecked;
    /* blowing up (2026-12-22) */
    unsigned char yours[MAX_BUGGIES];    /* you did this to it (shot it, drove it into something): the blast is yours */
    unsigned char seen_v[MAX_BUGGIES];
    float pvx[MAX_BUGGIES], pvz[MAX_BUGGIES];   /* its speed at the end of the last tick: what is missing now, it crashed off */
    int shot, crashes;
    int last_crash_kmh;
    unsigned char not_yours[MAX_CLIENTS];       /* run down by The Men: no kill, no XP */
    /* The Men at the wheel: the driver's slot, 0 = not one of theirs */
    int foe[MAX_BUGGIES];
    unsigned foe_stuck_ms[MAX_BUGGIES], foe_back_ms[MAX_BUGGIES], foe_run_ms[MAX_BUGGIES];
    unsigned next_foe_ms;
    int foes_came, foes_wrecked;
    unsigned hero_hit_ms;                       /* one of them ran you down */
} BigoCars;

/* what the city makes of you, on the HUD */
enum { BIGO_WANTED_NO = 0, BIGO_WANTED_SEEN, BIGO_WANTED_SEARCHING, BIGO_WANTED_COOLING };

/* applies `amount` damage to player `slot` (from the hero), the way the host's weapons do (it may kill) */
typedef void (*BigoDamageFn)(ServerState *s, int slot, int amount, unsigned now_ms);
/* a car went up here: the host draws the fireball, breaks the brick and plays it (the run did the damage) */
typedef void (*BigoBlastFn)(float x, float y, float z, float radius, unsigned now_ms);

typedef struct {
    int phase;
    unsigned seed;
    unsigned start_ms, end_ms, now_ms;
    int kills, xp, level, flow, score, best_score;
    int ult;                                   /* BIGO_ULT_*, -1 until drafted */
    int choices[BIGO_OFFERS];                  /* DRAFT: ultimates; OFFER: BIGO_ITEM_*; -1 = empty */
    int choice_count;
    int offer_from_shrine;
    int pending_levels;
    int have[BIGO_ITEM_COUNT];                 /* the level of each item in the backpack, 0 = not carried */
    int last_item;                             /* the newest pick (the HUD lights it) */
    unsigned next_fire_ms[BIGO_WEAPONS];
    unsigned next_beat_ms;                     /* the once-a-second beat: the pack's noise, the Mender */
    int xp_c, flow_c;                          /* hundredths carried between kills (Aether Ore, Battery) */
    unsigned char alive[MAX_CLIENTS];
    int hero_hp_last;
    unsigned freeze_until_ms; int freeze_shatter;
    float frozen_x[MAX_CLIENTS], frozen_z[MAX_CLIENTS];
    unsigned char frozen[MAX_CLIENTS];
    unsigned chill_until_ms[MAX_CLIENTS];      /* Cryo-Vent: slowed until */
    float last_x[MAX_CLIENTS], last_z[MAX_CLIENTS];
    unsigned will_until_ms; int will_tier; int will_hp;
    BigoClone clones[BIGO_CLONES_MAX];
    int clone_n;                               /* vat clones grown (alive or regrowing) */
    unsigned vat_regrow_ms;                    /* the vat's next clone */
    BigoBug bugs[BIGO_BUGS_MAX];
    unsigned next_bug_ms;
    int bugs_spawned, bugs_killed, bug_molts, bug_meals, risen;
    unsigned char kind[MAX_CLIENTS];           /* what each slot was last frame: 0 none, 1 zombie, 2 bug */
    unsigned last_tick_ms;
    int shots[BIGO_WEAPONS];                   /* by weapon: shots that found a target this run */
    int hits_soaked, clone_bites, crates, shrines;
    BigoFx fx[BIGO_FX_MAX];
    int fx_head;
    char toast[96];
    unsigned toast_until_ms;
    BigoDamageFn damage;
    BigoBlastFn blast;                         /* set by the host after bigo_run_start; NULL = silent */
    int heat, heat_c;                          /* 0..600, and hundredths being cooled off */
    int stars, stars_peak, wanted;             /* BIGO_WANTED_* */
    int quiet;                                 /* the pack is switched off (H) */
    int packs_dropped, packs_taken;            /* shield packs (shield_packs.h): enemies leave them, they fill the shield */
    float pack_x, pack_y, pack_z;              /* where the last one was taken, for the client's effect */
    unsigned chaos_ms;                         /* the last thing that made heat */
    int citizens_killed, men_killed, men_shots;
    int hp_men;                                /* the hero's last hit was a Man's bullet */
    unsigned char person[MAX_CLIENTS];         /* last frame: 0 no, 1 citizen, 2 Man (alive) */
    BigoCars cars;
} BigoRun;

/* A new run (draft first). seed also seeds the city; best_score is carried in by the host. */
void bigo_run_start(BigoRun *r, unsigned seed, unsigned now_ms, int best_score, BigoDamageFn damage);
/* 1 while the world should stand still (draft, offer, dead) */
int  bigo_run_paused(const BigoRun *r);
/* take choice k (0..2) of the draft or the offer; 1 if taken */
int  bigo_run_choose(BigoRun *r, int k, unsigned now_ms);
/* one frame of the run (call after the world's own tick): kills, the pack, the hero's hits, ultimates, pickups, death.
 * hero = s->players[0]. city may be NULL (no pickups). */
void bigo_run_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms);
/* Q: spend all Flow on the drafted Ultimate (tier = flow / 100). aim_yaw in degrees. 1 if it fired */
int  bigo_run_fire_ultimate(BigoRun *r, ServerState *s, float aim_yaw, unsigned now_ms);

/* H: the backpack's weapons and its noise off / on. The new state */
int  bigo_run_toggle_quiet(BigoRun *r, unsigned now_ms);
/* bodies in the city: 1 zombie, 2 giant bug, 3 citizen, 4 Man, 0 nobody (dead, or not a body) */
int  bigo_run_target_kind(const ServerState *s, int slot);
/* the run's own hit on anybody (the pack, a car) */
void bigo_run_hit(BigoRun *r, ServerState *s, int slot, int amount, unsigned now_ms);
void bigo_run_toast(BigoRun *r, unsigned now_ms, const char *msg);

/* the cars. tick is called by bigo_run_tick */
void bigo_cars_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms);
int  bigo_cars_driven(const ServerState *s);           /* the car the hero is driving, -1 none */
int  bigo_cars_kmh(const BuggyState *b);
int  bigo_cars_foes(const BigoRun *r);                /* The Men's cars on the street */
/* a ray (unit direction) against the cars: the first within max_dist, its slot and *dist, or -1. The hero's own is skipped */
int  bigo_cars_ray(const BigoRun *r, const ServerState *s, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist);
/* you hit car k for this much on a body (a gun, a rocket) */
void bigo_cars_shoot(BigoRun *r, ServerState *s, int k, int amount);
/* one of your explosions (a rocket, a grenade) near cars */
void bigo_cars_splash(BigoRun *r, ServerState *s, float x, float y, float z, float radius, int amount);
void bigo_run_chaos(BigoRun *r, const ServerState *s, int gain, unsigned now_ms);
int  bigo_cars_bump(const ServerState *s, float x, float y, float z);   /* physics.h's bump hook: a body lies there */

int  bigo_run_tier(const BigoRun *r);              /* 0..3: what Q would fire now */
int  bigo_run_xp_needed(const BigoRun *r);
const char *bigo_run_ult_name(int ult);
const char *bigo_run_ult_blurb(int ult);
/* puts a Giant Zombie Bug of this instar (1-3) at a spot now (tests, a debug view, the lab to come); its slot or -1 */
int bigo_run_spawn_bug_at(BigoRun *r, ServerState *s, float x, float y, float z, int instar, unsigned now_ms);
const char *bigo_run_item_name(int item);
const char *bigo_run_item_blurb(int item);
int  bigo_run_item_max_level(int item);
int  bigo_run_is_weapon(int item);

#ifdef __cplusplus
}
#endif

#endif /* SHANKPIT_BIGO_RUN_H */
