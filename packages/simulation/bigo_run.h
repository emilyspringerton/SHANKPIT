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
 *   PLAY     the zombie city. Your gun is yours to aim; the BACKPACK fires when you do: each weapon in it (Pulse Laser,
 *            Railgun, Siege Cannon) on its own clock at the zombies around you. The rest of its PARTS are power-ups
 *            (Generator: damage, Amplifier: fire rate, ...), the Clone Vat and the Crypt put zombies on your side. Kills give
 *            XP and FLOW (0..300); Q spends all your Flow on the Ultimate at its tier (100 / 200 / 300). Crates give XP.
 *   OFFER    a level offers three parts: a new one, or a level of one you have. Every fifth level, a rooftop SHRINE and a
 *            dead SCIENTIST offer two POWERS beside one part: a power is a rule that changes how you play, and has a price.
 *            The world waits.
 *   STRAINS  the horde's specialists. Each leaves its DNA; enough of one strain and it is spliced into you.
 *   HORDE    bodies leave BIOMATTER; walk over it. E with the hammer out turns it into zombies of your own, there and then.
 *            The DNA you have collected decides which strains rise and how strong they are (bigo_horde.c).
 *            A red one (CLIMBER), yours or theirs, picks up one of its own and throws it into the other side (bigo_throw.c).
 *   RIVALS   enemy scientists do what you do: harvest DNA and breed hordes of their own (bigo_rivals.h).
 *   THE MEN  come to silence you: from 1:30, in squads on the run's clock, more and quicker every minute. They
 *            know where you are, shoot, and later drive. A hard enemy, no more: nothing calls them and nothing hides you.
 *   CARS     BEDROCK RACERS rally cars stand in the streets (F in and out): run the horde down; the bodywork takes most
 *            of what is thrown at you until it burns.
 *   TAXI     citizens flag you down (bigo_taxi.h): stop a car in the ring, take them where they are going, be quick.
 *   BIG RIG  a boss to every parking lot (bigo_rig.h): fifty metres of truck. He keeps to it.
 *   THE DUCK the raid boss (bigo_duck.h): the first time your horde is full, somebody arrives. Eggs, fear, and a legendary katana.
 *   DEAD     the run is over: time, kills, level, score, best. A new run is a new city seed.
 *
 * The host (apps/lobby) owns the world: it pauses the simulation while bigo_run_paused(), applies damage through the
 * hook (so the physics state stays in one translation unit), draws bigo_run's effects, clones, the HUD and the pickups.
 * Every number is PARENA: stdlib/shankpit/bigo_run_rules.prn -> bigo_run_rules.c. */
#ifndef SHANKPIT_BIGO_RUN_H
#define SHANKPIT_BIGO_RUN_H

#include "../common/protocol.h"
#include "../world/bigo_city.h"
#include "bigo_rig.h"
#include "bigo_duck.h"
#include "bigo_hound.h"
#include "bigo_raptor.h"
#include "bigo_shark.h"
#include "bigo_squad.h"
#include "bigo_heli.h"
#include "bigo_taxi.h"
#include "bigo_story.h"
#include "bigo_office.h"
#include "bigo_campus_life.h"
#include "bigo_clothes.h"
#include "bigo_lab.h"
#include "bigo_barista.h"
#include "bigo_sea.h"
#include "bigo_treasure.h"
#include "bigo_cozy.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { BIGO_PHASE_DRAFT = 0, BIGO_PHASE_PLAY, BIGO_PHASE_OFFER, BIGO_PHASE_DEAD, BIGO_PHASE_SHOP /* STORY: at a counter */, BIGO_PHASE_SNUG /* SNUGPIT: at a bench, a board, in your bag */ };
enum { BIGO_ULT_FINAL_SPARK = 0, BIGO_ULT_GLACIAL_PRISON, BIGO_ULT_UNBREAKABLE_WILL, BIGO_ULT_REQUIEM, BIGO_ULT_WISH,
       BIGO_ULT_MONSOON, BIGO_ULT_COUNT };
enum { BIGO_FX_LASER = 1, BIGO_FX_RAIL, BIGO_FX_SHELL, BIGO_FX_BEAM, BIGO_FX_RING, BIGO_FX_FREEZE, BIGO_FX_PICKUP, BIGO_FX_BITE, BIGO_FX_RISE, BIGO_FX_HUSK, BIGO_FX_SHOT, BIGO_FX_RAY, BIGO_FX_SLAM /* a body lands: radius; x1 = its strain */,
       BIGO_FX_SPLAT /* an egg: x1 0 broken, 1 hatched, 2 gone */, BIGO_FX_QUACK, BIGO_FX_YANK /* radius 1: it got you */, BIGO_FX_FIRE /* a baby dragon's breath */ };   /* RAY: a scientist's, radius = their strain */
/* the backpack's parts (the PARENA rules' numbers): three weapons, then the power-ups. They have levels. */
enum { BIGO_PART_LASER = 0, BIGO_PART_RAIL, BIGO_PART_CANNON, BIGO_PART_GENERATOR, BIGO_PART_AMPLIFIER, BIGO_PART_TITANIUM,
       BIGO_PART_BULWARK, BIGO_PART_MENDER, BIGO_PART_BATTERY, BIGO_PART_AETHER, BIGO_PART_CRYO, BIGO_PART_CLONE_VAT,
       BIGO_PART_CRYPT, BIGO_PART_COUNT };
#define BIGO_WEAPONS 3
/* the powers, cards (the PARENA rules' numbers; what each does and costs is written there). A card is a rule, not a stat. */
enum { BIGO_CARD_LAST_ROUND = 0, BIGO_CARD_DEADEYE, BIGO_CARD_SHARK, BIGO_CARD_BUTCHER,          /* how you fight: one at a time */
       BIGO_CARD_BORROWED_TIME, BIGO_CARD_BREAKER, BIGO_CARD_BLOOD_PRICE, BIGO_CARD_COLD_BLOOD,   /* how you survive */
       BIGO_CARD_GRAVEDIGGER, BIGO_CARD_PUBLIC_ENEMY, BIGO_CARD_GETAWAY, BIGO_CARD_CAR_BOMB, BIGO_CARD_METEOR,   /* what you are to the city */
       BIGO_CARD_COUNT };
/* what an offer holds: a card's number, or a part's after the cards */
#define BIGO_CHOICE_PART(p) (BIGO_CARD_COUNT + (p))
/* the strains (the PARENA rules' numbers) */
enum { BIGO_STRAIN_NONE = 0, BIGO_STRAIN_FROST, BIGO_STRAIN_ROT, BIGO_STRAIN_JITTER, BIGO_STRAIN_TITAN, BIGO_STRAIN_CLIMBER, BIGO_STRAINS };
#define BIGO_STRANDS_MAX 32
typedef struct { int strain; float x, y, z; unsigned until_ms; } BigoStrand;   /* strain 0 = a free slot */
enum { BIGO_SHOT_LASER = 0, BIGO_SHOT_SLUG, BIGO_SHOT_SHELL, BIGO_SHOT_KINDS };   /* = the weapons */
#define BIGO_CLONES_MAX 32   /* your zombies: the vat's three, the Crypt's ten, the Gravedigger's six, your horde's twelve */
enum { BIGO_ALLY_VAT = 0, BIGO_ALLY_RISEN, BIGO_ALLY_GRAVE, BIGO_ALLY_BROOD };
/* a throw in progress (bigo_throw.c). Who and what are "bodies": a player slot, or MAX_CLIENTS + k for clone k */
#define BIGO_THROWS_MAX 8
enum { BIGO_THROW_NONE = 0, BIGO_THROW_LIFT, BIGO_THROW_FLY };
typedef struct {
    int state, thrower, cargo, side;     /* side: -1 yours, 0 the wild horde, else that scientist's */
    int strain, dud;                     /* what lands; dud: it was dropped, or died on the way */
    int at;                              /* whom it is after: the fall bends that way a little */
    float x0, y0, z0, x1, y1, z1;        /* its flight */
    unsigned t0, t1;
} BigoThrow;
/* a TITAN has a car: over its head, then in the air */
typedef struct { int state, thrower, car, side, dud; float x0, y0, z0, x1, y1, z1, yaw; unsigned t0, t1; } BigoCarThrow;
#define BIGO_LUMPS_MAX 48
typedef struct { int amount; float x, y, z; unsigned until_ms; } BigoLump;   /* biomatter on the ground; amount 0 = a free slot */
/* what E would do now */
enum { BIGO_RAISE_OK = 0, BIGO_RAISE_NOT_NOW, BIGO_RAISE_FULL, BIGO_RAISE_BIOMATTER };
#define BIGO_BUGS_MAX 4

#define BIGO_OFFERS 3
#define BIGO_FX_MAX 96
#define BIGO_HERO_MAX_HEALTH 100

/* one of YOUR zombies (grown, risen from the Crypt, or the Gravedigger's): walks with the hero, goes for what the hero aims at, bites what comes
 * near, is bitten back (simulated here, no physics slot) */
typedef struct {
    int active, kind;          /* BIGO_ALLY_* */
    int strain, power;         /* your horde's: its strain (0 plain), and how strong its DNA makes it, in 100 */
    unsigned until_ms;         /* the Crypt's crumble then; 0 = never */
    float x, y, z, yaw;
    int hp, max_hp;
    int target;                /* player slot it is going for, -1 none */
    unsigned next_bite_ms;
    unsigned born_ms;
    unsigned think_ms;         /* your horde's: when it next looks round (bigo_horde.c) */
    float head;                /* the way it is going, (sin, cos) degrees; its step this frame */
    int going, stuck, side;    /* it has somewhere to go; how many looks it has got nowhere; which way round a wall */
    float lx, lz;              /* where it stood at the last look */
    unsigned held_ms, slow_ms, rot_ms;   /* in hands, in the air or knocked down; frozen; rotting; until */
    unsigned throw_ms;         /* a CLIMBER: when it may throw again */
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

/* the cars in the streets (bigo_cars.c): Bedrock Racers' rally car and, on the same wheels, the kinds in PARENA street_car_rules.prn */
#define BIGO_CARS_SPENT 16
typedef struct {
    int opened;                          /* the first streets have been parked */
    int most;                            /* no more than this many parked at a time; 0 = as many as ever */
    unsigned next_park_ms;
    unsigned char mine[MAX_BUGGIES];     /* a car this run parked */
    unsigned home[MAX_BUGGIES];          /* the street it stood in */
    unsigned wreck_ms[MAX_BUGGIES];
    unsigned spent[BIGO_CARS_SPENT], spent_until_ms[BIGO_CARS_SPENT];   /* streets whose car was wrecked: empty for a while */
    int spent_head;
    unsigned ram_until_ms[MAX_CLIENTS];
    int rammed, wrecked, wrecked_yours;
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
    int foes_came, foes_wrecked, boats_came;
    unsigned gun_ms[MAX_BUGGIES]; unsigned char gun_n[MAX_BUGGIES];      /* the gun in the bow of one of their boats: its next round; how many are left of this burst */
    unsigned hero_hit_ms;                       /* one of them ran you down */
    /* a squad on its way (2026-12-25): what its car is doing, who sits in it beside the driver, and since when */
    unsigned char ride[MAX_BUGGIES];            /* BIGO_RIDE_* */
    signed char load[MAX_BUGGIES], left[MAX_BUGGIES];   /* still in it; got out of it already */
    unsigned ride_ms[MAX_BUGGIES], ride_out_ms[MAX_BUGGIES], ride_slow_ms[MAX_BUGGIES], ride_best_ms[MAX_BUGGIES];
    float ride_best[MAX_BUGGIES];                      /* how near it has got to you, and since when it has not got nearer */
    unsigned call_ms, foot_until_ms, landed_ms; /* the next cars set off then (0: none called); no road to you: they walk, until; the last car that let them out */
    float landed_x, landed_z;
    int rides_came, rides_landed, call_tries;
} BigoCars;
enum { BIGO_RIDE_NONE, BIGO_RIDE_COMES, BIGO_RIDE_STOPS, BIGO_RIDE_STANDS };

/* petrol pumps (bigo_pumps.c): those with something on the way to them, and what went up a moment ago that may have reached one */
#define BIGO_PUMP_FUSES 12
typedef struct {
    struct { unsigned id, at_ms; unsigned char yours; } fuse[BIGO_PUMP_FUSES];     /* id 0: free */
    struct { float x, y, z, reach; unsigned char yours; } heat[8]; int heats;
    int blown, yours, chain; unsigned last_ms; /* yours: of those blown */        /* chain: how many went up one off another, this time */
} BigoPumps;

/* the enemy scientists (bigo_rivals.h drives them) */
#define BIGO_RIVALS_MAX 3
enum { BIGO_PLAN_BREED = 0, BIGO_PLAN_HARVEST, BIGO_PLAN_HUNT, BIGO_PLAN_FLEE, BIGO_PLAN_ROAM };
typedef struct {
    int slot;                                  /* their body's player slot, 0 = the seat is empty */
    int strain, name, dna, max_hp, plan;
    int horde, cap;                            /* how many they have, how many they can hold */
    int order;                                 /* the horde's: a body, 0 = the hero, -1 = by them */
    unsigned born_ms, dead_ms, next_think_ms, raise_ms, ray_ms;
    float x, y, z, move_x, move_z; int moving; /* where they are; where they are walking */
    unsigned next_ms;                          /* an empty seat: when the next may come */
    int raised, harvested, rays, rejected;     /* what they did (tests, the simulator) */
    int home; float home_x, home_z;            /* 1: this one has settled there (bigo_rival_settle), and does not come after you */
} BigoRival;

/* what the city makes of you, on the HUD */

/* applies `amount` damage to player `slot` (from the hero), the way the host's weapons do (it may kill) */
typedef void (*BigoDamageFn)(ServerState *s, int slot, int amount, unsigned now_ms);
/* a car went up here: the host draws the fireball, breaks the brick and plays it (the run did the damage) */
typedef void (*BigoBlastFn)(float x, float y, float z, float radius, unsigned now_ms);

typedef struct BigoRun {
    int phase;
    unsigned seed;
    unsigned start_ms, end_ms, now_ms;
    int kills, xp, level, flow, score, best_score;
    int ult;                                   /* BIGO_ULT_*, -1 until drafted */
    int choices[BIGO_OFFERS];                  /* DRAFT: ultimates; OFFER: BIGO_CARD_* or BIGO_CHOICE_PART(BIGO_PART_*); -1 = empty */
    int choice_count;
    int offer_from;                            /* 0 a level, 1 a shrine, 2 a scientist's notes, 3 what was left of BIG RIG */
    int offer_powers;                          /* this one is two powers beside a part */
    int pending_levels, pending_notes, pending_scrap;
    int part[BIGO_PART_COUNT];                 /* the backpack: each part's level, 0 = you do not have it */
    int last_part;                             /* the newest (the HUD lights it) */
    unsigned char have[BIGO_CARD_COUNT];       /* the cards you hold, 0 / 1 */
    int last_card;                             /* the newest (the HUD lights it) */
    unsigned next_fire_ms[BIGO_WEAPONS], next_public_ms;   /* each weapon's clock; the Public Enemy's own beams */
    unsigned vat_regrow_ms;                    /* the vat is growing one back until then */
    unsigned z_chill_ms[MAX_CLIENTS];          /* Cryo-Vent: slowed until */
    int max_hp;                                /* 100, until Borrowed Time takes its share */
    /* the cards' own state */
    int was_shooting, last_weapon, last_ammo;  /* the hero's gun last frame */
    float still_ms;                            /* Deadeye: how long you have stood */
    unsigned borrowed_until_ms; int borrowed_from;   /* Borrowed Time: the end of it, and your kills when it began */
    int shield_was, breaker_kills;             /* Breaker */
    unsigned blood_ms;                         /* Blood Price: when you last paid */
    unsigned held_ms; int ambush;              /* Cold Blood: since when you have held fire; the next shot is an ambush */
    int grave_count; int mark; unsigned mark_until_ms;   /* Gravedigger: kills since the last riser; what you aimed at */
    unsigned bleed_ms;                         /* Getaway */
    int bomb_car; unsigned bomb_ms[MAX_BUGGIES]; float bomb_vx[MAX_BUGGIES], bomb_vz[MAX_BUGGIES];   /* Car Bomb: the car you were in; cars on their way */
    int airborne; float air_peak;              /* Meteor */
    /* the harvest: strands on the ground, and what is in you, by strain (1..BIGO_STRAINS-1) */
    BigoStrand strands[BIGO_STRANDS_MAX];
    int dna[BIGO_STRAINS], spliced[BIGO_STRAINS], harvested[BIGO_STRAINS];
    unsigned char strain_of[MAX_CLIENTS];
    unsigned strain_seen_ms[BIGO_STRAINS];     /* the first time one came near: the HUD says what it is */
    int seen_strain;                           /* the newest of those, 0 none */
    BigoRival rivals[BIGO_RIVALS_MAX];
    int rivals_came, rivals_killed;
    unsigned frost_until_ms, rot_until_ms, rot_ms;       /* on you */
    unsigned z_frost_ms[MAX_CLIENTS], z_rot_ms[MAX_CLIENTS];   /* on them, until */
    float hx, hz;                              /* the hero last tick */
    int biomatter, biomatter_plus;             /* what you have; the last gain, and when (the HUD lights it) */
    unsigned biomatter_ms;
    BigoLump lumps[BIGO_LUMPS_MAX];
    int brood_raised;
    BigoThrow throws[BIGO_THROWS_MAX];
    BigoCarThrow car_throw;                    /* one at a time */
    unsigned car_grab_ms;                      /* no car is picked up again before this */
    int cars_thrown;
    unsigned z_throw_ms[MAX_CLIENTS];          /* their CLIMBERs: when each may throw again */
    unsigned z_down_ms[MAX_CLIENTS], c_down_ms[BIGO_CLONES_MAX];   /* knocked flat until */
    float z_kx[MAX_CLIENTS], z_kz[MAX_CLIENTS], c_kx[BIGO_CLONES_MAX], c_kz[BIGO_CLONES_MAX];   /* and sliding */
    int throws_yours, throws_theirs, throws_spoiled, bowled;       /* bowled: how many yours knocked down */
    unsigned z_brood_bit_ms[MAX_CLIENTS];      /* bitten by one of yours, when: it turns on them */
    unsigned z_brood_frost_ms[MAX_CLIENTS], z_brood_rot_ms[MAX_CLIENTS];   /* bitten by one of yours, until */
    int jet_want, jet_on; float jet_fuel;      /* the launcher's jets: the host sets want (right mouse); fuel in PARENA's units */
    int launcher;                              /* you found the rocket launcher (key 0) */
    BigoStrand launcher_drop;                  /* one lying where somebody fell; strain 1 = it is there */
    float climbed_ms;                          /* the CLIMBER in you: this climb so far */
    int card_used[BIGO_CARD_COUNT];            /* how often each did its thing this run (tests, the simulator, the log) */
    unsigned next_beat_ms;                     /* the once-a-second beat: the pack's noise */
    int xp_c, flow_c;                          /* hundredths carried between kills (running hot pays more) */
    unsigned char alive[MAX_CLIENTS];
    int hero_hp_last;
    unsigned freeze_until_ms; int freeze_shatter;
    float frozen_x[MAX_CLIENTS], frozen_z[MAX_CLIENTS];
    unsigned char frozen[MAX_CLIENTS];
    float last_x[MAX_CLIENTS], last_z[MAX_CLIENTS];
    unsigned will_until_ms; int will_tier; int will_hp;
    BigoClone clones[BIGO_CLONES_MAX];
    BigoBug bugs[BIGO_BUGS_MAX];
    unsigned next_bug_ms;
    int bugs_spawned, bugs_killed, bug_molts, bug_meals, risen;
    unsigned char kind[MAX_CLIENTS];           /* what each slot was last frame: 0 none, 1 zombie, 2 bug */
    unsigned last_tick_ms;
    int shots[BIGO_SHOT_KINDS];                /* what the pack fired that found a target this run */
    int clone_bites, crates, shrines;
    BigoFx fx[BIGO_FX_MAX];
    int fx_head;
    char toast[96];
    unsigned toast_until_ms;
    BigoDamageFn damage;
    BigoBlastFn blast;                         /* set by the host after bigo_run_start; NULL = silent */
    int packs_dropped, packs_taken;            /* shield packs (shield_packs.h): enemies leave them, they fill the shield */
    float pack_x, pack_y, pack_z;              /* where the last one was taken, for the client's effect */
    int music_going, music_chase, music_kills;  /* it has gotten going: Zombie Night, for good; and its drums, while they are close */
    int men_level;                             /* 0 not here yet, 1..5 with the clock */
    int men_silent;                            /* STORY: the last squad does not answer: the next one goes to see, though nobody has you in sight */
    int men_on, men_due, men_squads;           /* alive on the street (drivers too), still walking in, squads sent */
    unsigned next_men_ms;
    int citizens_killed, men_killed, men_shots;
    int turned;                                /* people who were bitten, and got up again */
    int hp_men;                                /* the hero's last hit was a Man's bullet, or his blade */
    int blades;                                /* how many in a hundred of The Men carry a katana: 0 what the rules say, -1 nobody (the bot, a debug view) */
    int blade_hurt;                            /* a Man's blade has just been in him (sword_world.h) */
    unsigned char person[MAX_CLIENTS];         /* last frame: 0 no, 1 citizen, 2 Man, 3 Man at the wheel (alive) */
    BigoSquad squad;                           /* The Men on foot, together (bigo_squad.h) */
    BigoHeli heli; unsigned heli_hit_ms;       /* and over your head (bigo_heli.h); when it last hurt you */
    BigoCars cars;
    BigoPumps pumps;
    BigoRig rig; unsigned rig_hit_ms;          /* the boss of the nearest parking lot (bigo_rig.h); when he last hurt you */
    BigoDuck duck; unsigned duck_hit_ms;       /* the raid boss (bigo_duck.h); when he or his last hurt you */
    BigoSharks sharks; unsigned shark_hit_ms;     /* the scientists' tigersharks (bigo_shark.h); when one last had you */
    BigoRaptors raptors; unsigned raptor_hit_ms;  /* what hatched when THE DUCK was down (bigo_raptor.h); when one last had its teeth in you */
    BigoHounds hounds; unsigned hound_hit_ms;  /* The Men's robot dogs (bigo_hound.h); when one last had its teeth in you */
    BigoTaxi taxi;                             /* fares (bigo_taxi.h) */
    int legend;                                /* the katana you were owed: BIGO_BLADE_*, 0 the plain one */
    BigoOfficeLife office;                     /* the people of the office you are near (bigo_office.h) */
    BigoCampusLife campus;                     /* and of the university (bigo_campus_life.h) */
    BigoBarista barista;                       /* and who makes the coffee there (bigo_barista.h) */
    BigoLab lab;                               /* under the university (bigo_lab.h) */
    BigoClothes clothes;                       /* what he has on, and who knows him in it (bigo_clothes.h) */
    BigoSea sea;                               /* the water, if this city has any (bigo_sea.h) */
    BigoIsles isles;                           /* the island you are on, and what is buried (bigo_treasure.h) */
    BigoStory story;                           /* STORY (bigo_story.h); .on is 0 in ARCADE */
    BigoCozy cozy;                             /* COZYTOWN, SNUGPIT until 2027-01-02 (bigo_cozy.h); .on is 0 in both */
    BigoSkate skate;                           /* and its skateboard (bigo_skate.h) */
} BigoRun;
/* how far the run has got, which is how hard it is */
static inline int bigo_run_secs(const BigoRun *r, unsigned now_ms) { return r->story.on ? r->story.secs : (int)((now_ms - r->start_ms) / 1000u); }

/* A new run (draft first). seed also seeds the city; best_score is carried in by the host. */
void bigo_run_start(BigoRun *r, unsigned seed, unsigned now_ms, int best_score, BigoDamageFn damage);
/* 1 while the world should stand still (draft, offer, dead) */
int  bigo_run_paused(const BigoRun *r);
/* take choice k (0..2) of the draft or the offer; 1 if taken */
int  bigo_run_choose(BigoRun *r, int k, unsigned now_ms);
/* one frame of the run (call after the world's own tick): kills, the pack, the hero's hits, ultimates, pickups, death.
 * hero = s->players[0]. city may be NULL (no pickups). */
void bigo_run_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms);
void bigo_sea_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms);      /* bigo_sea.c; bigo_run_tick calls it */
/* the islands (bigo_treasure.c) */
void bigo_treasure_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms);      /* by bigo_run_tick */
void bigo_treasure_orders(BigoRun *r, ServerState *s, unsigned now_ms);                          /* by bigo_run_tick: how many of whom are to be there */
void bigo_treasure_guard_fell(BigoRun *r);
int  bigo_treasure_use(BigoRun *r, ServerState *s, unsigned now_ms);                             /* E: 1 if you stand on an X (and now you dig) */
/* Q: spend all Flow on the drafted Ultimate (tier = flow / 100). aim_yaw in degrees. 1 if it fired */
int  bigo_run_fire_ultimate(BigoRun *r, ServerState *s, float aim_yaw, unsigned now_ms);

/* bodies in the city: 1 zombie, 2 giant bug, 3 citizen, 4 Man, 5 enemy scientist, 6 BIG RIG, 7 THE DUCK, 8 a robot dog, 0 nobody (dead, or not a body) */
int  bigo_run_target_kind(const ServerState *s, int slot);
/* the run's own hit on anybody (the pack, a car) */
void bigo_run_hit(BigoRun *r, ServerState *s, int slot, int amount, unsigned now_ms);
void bigo_run_toast(BigoRun *r, unsigned now_ms, const char *msg);
void bigo_run_pay(BigoRun *r, int xp, int flow);   /* for something you did */
void bigo_rig_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt);   /* bigo_rig.c; by bigo_run_tick */
/* The Men together (bigo_squad.c): by men_tick, when they are after you. blind: they only know where you were. An explosion of theirs, whatever of */
void bigo_squad_tick(BigoRun *r, ServerState *s, const BigoCity *city, int hunt, int level, int blind, float last_x, float last_z, unsigned now_ms, float dt);
void bigo_squad_blast(BigoRun *r, ServerState *s, float x, float y, float z, float rad, int damage, unsigned now_ms);
void bigo_squad_clear(BigoRun *r);
void bigo_squad_say(BigoRun *r, int say, unsigned now_ms);      /* one of them says it, whoever is nearest to you */
/* their helicopter (bigo_heli.c): by men_tick as well; the sky without it; one of it, there (a debug view) */
void bigo_heli_tick(BigoRun *r, ServerState *s, const BigoCity *city, int hunt, int level, int blind, float last_x, float last_z, unsigned now_ms, float dt);
void bigo_heli_clear(BigoRun *r, ServerState *s);
int  bigo_heli_debug(BigoRun *r, ServerState *s, const BigoCity *city, float x, float y, float z, int level, unsigned now_ms);
/* the raptors (bigo_raptor.c): by bigo_run_tick; how much of your stride one leaves you; the street without them; one of them, here (a debug view) */
void bigo_raptors_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt);
float bigo_raptor_grip(const BigoRun *r, unsigned now_ms);
void bigo_raptors_clear(BigoRun *r, ServerState *s);
/* the tigersharks (bigo_shark.c): by bigo_run_tick; the city without them; one of them, here: sea 1 in the water, seat: 1 + whose it is, 0 nobody's. Its slot, or 0 */
void bigo_sharks_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt);
void bigo_sharks_clear(BigoRun *r, ServerState *s);
void bigo_sharks_keeper_fell(BigoRun *r, int yours, unsigned now_ms);      /* the scientist of THE CRATER is dead */
int  bigo_shark_put(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, int sea, int seat, unsigned now_ms);
int  bigo_raptor_over(BigoRun *r, int slot, unsigned now_ms);      /* a car that is not yours is about to run it down: it goes over it */
void bigo_raptor_puppet(BigoRaptor *d);      /* a debug view has put it at x y z yaw, and all of it is its clip */
void bigo_raptor_knock(BigoRaptor *d, int over, unsigned now_ms);      /* into the air; over 1: off its feet */
int  bigo_raptor_debug(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, unsigned now_ms);
/* the dogs (bigo_hound.c): by bigo_run_tick; how much of your stride one leaves you; the street without them; one of them, here (a debug view) */
void bigo_hounds_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt);
float bigo_hound_grip(const BigoRun *r, unsigned now_ms);
void bigo_hounds_home(BigoRun *r, ServerState *s);    /* the ones that hunt you, not the ones that guard something */
void bigo_hounds_clear(BigoRun *r, ServerState *s);
int  bigo_hound_debug(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, unsigned now_ms);
void bigo_taxi_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt);  /* bigo_taxi.c; by bigo_run_tick */
/* somebody who can drive (the test, a debug view): the pedals and the wheel to get car b to (tx, tz) and stop there, braking for the corners */
void bigo_taxi_drive(const BigoCity *c, const BuggyState *b, float tx, float tz, int most_kmh, float *fwd, float *steer);
/* bigo_duck.c: by bigo_run_tick; and what of yours meets an egg (its number, bigo_duck_egg_ray's) */
void bigo_duck_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt);
int  bigo_duck_drives(BigoRun *r, const BigoCity *city, int k, unsigned now_ms, float dt);   /* clone k is afraid: it was moved */
void bigo_duck_hit_egg(BigoRun *r, int egg, int amount, int weapon, unsigned now_ms);      /* weapon: WPN_*, in your hand; -1 anything else */
void bigo_duck_again(BigoRun *r, ServerState *s, unsigned rest_ms);                          /* as if he had not been: he can come again */
void bigo_duck_splash(BigoRun *r, float x, float y, float z, float radius, int amount, unsigned now_ms);
void bigo_run_fx(BigoRun *r, int kind, float x0, float y0, float z0, float x1, float y1, float z1, float radius, unsigned now_ms, unsigned ms);
void bigo_run_strand(BigoRun *r, float x, float y, float z, int strain, unsigned now_ms);   /* a strand of DNA on the ground */

/* your own horde (bigo_horde.c) */
void bigo_run_gain_biomatter(BigoRun *r, int n, unsigned now_ms);
void bigo_run_lump(BigoRun *r, const ServerState *s, int kind, int strain, float x, float y, float z, unsigned now_ms);   /* a body fell */
int  bigo_run_horde(const BigoRun *r);                                     /* how many of yours walk */
int  bigo_run_horde_max(void);
int  bigo_run_raise_check(const BigoRun *r, const ServerState *s, int *n);  /* BIGO_RAISE_*, and how many E would raise now */
int  bigo_run_raise_horde(BigoRun *r, ServerState *s, unsigned now_ms);     /* E with the hammer out; how many rose. Says why not */
int  bigo_run_raise_price(void);                                           /* biomatter for one */
void bigo_run_raise_list(const BigoRun *r, int *strain, int n);            /* the strains of the next n your DNA raises */
void bigo_horde_tick(BigoRun *r, ServerState *s, unsigned now_ms);         /* called by bigo_run_tick: walking over biomatter */
void bigo_horde_forget(void);                                              /* the run is over: the city stops looking for them */
/* clone k of your horde chooses its fight and goes to it (bigo_run_tick); how far off its target is now, 1e9 with none */
float bigo_horde_step(BigoRun *r, ServerState *s, const BigoCity *city, int k, unsigned now_ms, float dt);
void bigo_throw_floor(BigoRun *r, int b, float dx, float dz, float push, unsigned until_ms);   /* body b (below): knocked flat, sliding along (dx, dz) */
void bigo_throw_cars(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms);   /* TITANs and cars; by bigo_run_tick */
float bigo_run_jet_left(const BigoRun *r);   /* 0..1 of the tank */
/* throws. b is a body: a player slot, or MAX_CLIENTS + k for clone k */
void bigo_throw_wait(BigoRun *r, unsigned ms);   /* the run stood still (a card offer): what is in the air waits */
void bigo_throw_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt, int beat);   /* by bigo_run_tick */
int  bigo_throw_fetch(const BigoRun *r, const ServerState *s, int k, float *x, float *z);   /* clone k, a red one, would go and fetch one to throw: 1 + where */
void bigo_throw_pose(const BigoRun *r, int b, unsigned now_ms, float *lift, float *tumble);  /* 0..1 arms overhead; degrees head over heels */
float bigo_throw_ground(const BigoRun *r, int b, float y);   /* the ground under it, for what it drops */
/* one more of yours (BIGO_ALLY_*), 1 if there was room */
int  bigo_run_raise(BigoRun *r, int kind, int strain, float x, float y, float z, unsigned now_ms);

/* the university (bigo_campus_life.h): the same, and its lifts, its counters, its gold */
void bigo_campus_life_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now_ms, float dt);
int  bigo_campus_ray(const BigoRun *r, float ox, float oy, float oz, float dx, float dy, float dz, float range, float *at);
void bigo_campus_hurt(BigoRun *r, ServerState *s, int k, int amount, int yours, unsigned now_ms);
void bigo_campus_bang(BigoRun *r, const BigoCity *c, float x, float y, float z, unsigned now_ms);
/* its robot barista (bigo_barista.h). u, v, y: you, on the campus; guest: somebody else would like a coffee */
void bigo_barista_tick(BigoBarista *b, float u, float v, float y, int house, int storey, int alive, int guest, unsigned now_ms, float dt);
int  bigo_barista_use(BigoRun *r, ServerState *s, unsigned now_ms);                      /* E before it: 1 the coffee is yours, 2 it is ordered, -1 you cannot pay, 0 nothing */
int  bigo_barista_shot(BigoRun *r, const BigoCity *c, float ox, float oy, float oz, float dx, float dy, float dz, float range, int damage, float hit[3], unsigned now_ms);      /* 1: it met the arm, there */
void bigo_barista_blast(BigoRun *r, const BigoCity *c, float x, float y, float z, float radius, int damage, unsigned now_ms);
void bigo_campus_blast(BigoRun *r, ServerState *s, const BigoCity *c, float x, float y, float z, float radius, int damage, unsigned now_ms);
int  bigo_campus_foe(const BigoRun *r, const PlayerState *zombie, float reach, float *x, float *z);
int  bigo_campus_use(BigoRun *r, ServerState *s, unsigned now_ms);                                   /* E: 1 you got something, -1 you did not, 0 there is nothing here */
int  bigo_campus_open_now(const BigoRun *r);                                                          /* somebody stands behind the counter you are at */
int  bigo_campus_lift_go(BigoRun *r, int lift, int storey, unsigned now_ms);
int  bigo_campus_lift_house(int lift);
void bigo_campus_lift_at(int lift, float *u, float *v, int *gate);                                    /* its middle; which side its gate is on, +1 or -1 along u */
void bigo_campus_solid(const BigoCampusLife *o, const BigoCity *c);                                  /* whose lifts bigo_campus_solid_push is about; NULL: nobody's */
void bigo_campus_solid_push(PlayerState *p, float was_y);                                             /* for physics.h phys_set_solid_hooks, after the cars' */
float bigo_campus_pace(const BigoRun *r, unsigned now_ms);                                            /* wide awake: how much faster you run */
void bigo_campus_gold_at(int k, float *u, float *v); int bigo_campus_golds(void);
/* the office (bigo_office.h) */
void bigo_office_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now_ms, float dt);      /* by bigo_run_tick; and by the host while a tape plays */
int  bigo_office_ray(const BigoRun *r, float ox, float oy, float oz, float dx, float dy, float dz, float range, float *at);      /* 1 + whom a shot meets */
void bigo_office_fires(BigoRun *r, ServerState *s, BigoFolk *f, unsigned now_ms);                 /* at f->foe, if his gun is ready */
void bigo_office_hurt(BigoRun *r, ServerState *s, int k, int amount, int yours, unsigned now_ms);
void bigo_office_bang(BigoRun *r, float x, float z, unsigned now_ms);                             /* a shot was fired there */
void bigo_office_blast(BigoRun *r, ServerState *s, float x, float y, float z, float radius, int damage, unsigned now_ms);
int  bigo_office_foe(const BigoRun *r, const PlayerState *zombie, float reach, float *x, float *z);      /* 1 + the nearest of them to it, and where to go for them */

/* STORY (bigo_story.c). start: after bigo_run_start and with the city there; saved: what bigo_story_save wrote last time, or NULL */
void bigo_story_start(BigoRun *r, ServerState *s, const BigoCity *city, const char *saved, unsigned now_ms);
void bigo_story_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms, float dt);      /* by bigo_run_tick */
int  bigo_story_has(const BigoRun *r, const ServerState *s, int what);                             /* BIGO_HAS_*: 1 in ARCADE */
int  bigo_story_use(BigoRun *r, ServerState *s, unsigned now_ms);                                  /* E: 1 if it was for this */
int  bigo_story_buy(BigoRun *r, ServerState *s, int k, unsigned now_ms);                           /* the k'th thing on the shelf; 1 if you have it now */
void bigo_story_leave_shop(BigoRun *r, unsigned now_ms);
void bigo_story_home(const BigoCity *city, BigoStory *t);                                          /* finds the house: home_* */
void bigo_story_stage(BigoRun *r, const BigoCity *city);                                           /* all that STORY has from its city (the house, the door, GUNN's office and the noodle shop), for whoever plays a tape of it */
void bigo_job_stage(BigoStory *t, const BigoCity *city); void bigo_counsel_stage(BigoCounsel *g, const BigoCity *city);
void bigo_story_wake(BigoRun *r, ServerState *s, int died, unsigned now_ms);                       /* in your bed, at eight; the city must be there */
int  bigo_story_save(const BigoRun *r, const ServerState *s, char *out, int n);                    /* bytes written, 0 if it did not fit */
int  bigo_story_price(int good);
int  bigo_story_owns(const BigoRun *r, int weapon);                                                /* 1 in ARCADE, but for the launcher */
void bigo_story_crime(BigoRun *r, const ServerState *s, int what, unsigned now_ms);
void bigo_story_earn(BigoRun *r, int money, unsigned now_ms);
void bigo_story_told(BigoRun *r, float x, float y, float z, int stars, unsigned now_ms);           /* They have been told that you were there. Where you are now they do not know */
void bigo_story_wanted(BigoRun *r, float x, float y, float z, int stars, unsigned now_ms);         /* They have been told that you are there: at least that many */
int  bigo_story_house(const BigoCity *city, BigoHouse *h);                                         /* yours; 0 = this city has none */
void bigo_job_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms);             /* the missions (bigo_job.h), by bigo_story_tick */
int  bigo_job_use(BigoRun *r, unsigned now_ms);
int  bigo_job_check(BigoRun *r, ServerState *s, unsigned now_ms);                                  /* Q: look into the case. The first time only asks */
void bigo_job_woke(BigoRun *r, unsigned now_ms);
void bigo_job_done(BigoJob *b); void bigo_job_pick(BigoJob *b);                                       /* that one is; which is next */
void bigo_lab_says(BigoRun *r, int when, unsigned now_ms);                                         /* the third mission: PARENA lab-line */
void bigo_lab_carry(BigoRun *r, unsigned now_ms);                                                  /* you have the box: from here on it is a case like the first one */
void bigo_job_says(BigoRun *r, int when, unsigned now_ms);                                         /* GUNN: PARENA gunn-line */
/* the second mission (bigo_counsel.h) */
void bigo_counsel_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms);         /* by bigo_job_tick, once it is his turn */
void bigo_counsel_egg(BigoRun *r, int weapon, float x, float y, float z, unsigned now_ms);         /* a black one is broken: with that in your hand, or -1 */
int  bigo_counsel_knock(BigoRun *r, unsigned now_ms);
void bigo_counsel_slept(BigoRun *r, ServerState *s, unsigned now_ms);
void bigo_counsel_woke(BigoRun *r, unsigned now_ms);
int  bigo_counsel_away(const BigoRun *r);                                                          /* he is out with you, not in the office */
int  bigo_counsel_stays(const BigoRun *r);                                                         /* he is in this office, waiting for you */
int  bigo_counsel_rides(const BigoRun *r);                                                         /* he has the other seat */
int  bigo_counsel_crowd(const BigoRun *r);                                                         /* how big a horde brings THE DUCK: a full one, or less when GUNN has asked for him */
int  bigo_counsel_cargo(const BigoRun *r);                                                         /* you have the shell */
int  bigo_counsel_where(const BigoRun *r, float *x, float *y, float *z);                           /* where it goes on; 0: nobody says */
void bigo_traffic_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now_ms);            /* people driving about (bigo_traffic.h), by bigo_story_tick */
int  bigo_traffic_take(BigoRun *r, ServerState *s, float reach, unsigned now_ms);                  /* F: the slot of the car you may get into now; whoever was in it is out */
void bigo_traffic_clear(BigoRun *r, ServerState *s);
int  bigo_story_sleep_to(const ServerState *s);                                                    /* the hour your bed takes you to now */

/* SNUGPIT (bigo_cozy.c). start: like bigo_story_start; 0 = this city has no haven */
int  bigo_cozy_start(BigoRun *r, ServerState *s, const BigoCity *city, const char *saved, unsigned now_ms);
extern unsigned bigo_cozy_fresh;                                                                  /* what a new town is rolled from: the host's, a different number every time. 0: always the same one */
int  bigo_cozy_home(const BigoCity *city, BigoIsle *out);                                          /* the island you live on */
void bigo_cozy_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms, float dt);        /* by bigo_run_tick */
int  bigo_cozy_use(BigoRun *r, ServerState *s, unsigned now_ms);                                   /* E: 1 if it was for this */
int  bigo_cozy_kind(BigoRun *r, ServerState *s, unsigned now_ms);                                  /* Q */
int  bigo_cozy_choose(BigoRun *r, const PlayerState *you, int k, unsigned now_ms);                 /* 1, 2, 3 while a neighbour talks to you (k 0..2): 1 if there was such a thing to say */
void bigo_cozy_dug(BigoRun *r, unsigned now_ms);                                                   /* by bigo_treasure.c: you have dug it out */
int  bigo_cozy_near(const BigoRun *r, const BigoCity *city, const PlayerState *hero, unsigned now_ms); /* what you are about, for the music: 0 nothing in particular 1 the garden 2 your own door 3 work 4 somebody 5 the sea, or another island 6 the town (cozy_music.h, COZY_NEAR_*) */
void bigo_cozy_bag(BigoRun *r, unsigned now_ms);                                                   /* B: opens it, or closes what is open */
void bigo_cozy_close(BigoRun *r, unsigned now_ms);
void bigo_cozy_move(BigoRun *r, int by, int page);                                                 /* up and down the lines, from page to page */
int  bigo_cozy_do(BigoRun *r, ServerState *s, int all, unsigned now_ms);                           /* the line you are on: 1 done, 0 it did not come right, -1 it cannot be */
int  bigo_cozy_price(const BigoRun *r, int good, int fine);                                        /* what one fetches, where you are now */
int  bigo_cozy_fav(const BigoRun *r, int made);                                                    /* what is wanted today: 0 something found, 1 something made */

/* the cars. tick is called by bigo_run_tick */
void bigo_cars_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms);
int  bigo_cars_put(BigoRun *r, ServerState *s, unsigned key, int kind, int livery, float x, float y, float z, float yaw);   /* one just there, instead of what is in the way and of the last one with that key; its slot, -1 none */
int  bigo_cars_driven(const ServerState *s);           /* the car the hero is driving, -1 none */
int  bigo_cars_kmh(const BuggyState *b);
int  bigo_cars_hull(const BuggyState *b);             /* what it stands when it is whole */
int  bigo_cars_paint(const BuggyState *b);            /* PARENA street-paint-pm's number, -1 The Men's black. The car's own: whoever is in it */
void bigo_cars_show(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, float ahead, float turn, int only);   /* a debug view: one of each, in a row, so far ahead and turned so; only >= 0: that kind alone */
void bigo_cars_foes_gone(BigoRun *r, ServerState *s);   /* and none of them any more: you woke up at home (STORY) */
float bigo_cars_half_len(int kind); float bigo_cars_tail(int kind); float bigo_cars_off(const BuggyState *b, float x, float z);      /* how long it is, and how far that place is from its bodywork */
int  bigo_rides_coming(const BigoRun *r);            /* called, or on the road, or getting out */
int  bigo_rides_aboard(const BigoRun *r);            /* in cars that are still on their way, drivers not counted */
int  bigo_rides_on(const BigoRun *r, const BigoCity *city, unsigned now_ms);   /* they come by car here */
void bigo_rides_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms);   /* bigo_run.c's men_tick: r->men_due sets off */
int  bigo_cars_hunters(const BigoRun *r);            /* the ones that mean to run you down */
int  bigo_cars_foes(const BigoRun *r);                /* The Men's cars on the street */
/* a ray (unit direction) against the cars: the first within max_dist, its slot and *dist, or -1. The hero's own is skipped */
int  bigo_cars_ray(const BigoRun *r, const ServerState *s, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist);
/* you hit car k for this much on a body (a gun, a rocket) */
int  bigo_cars_out(float *x, float y, float *z, float r, float step, float *nx, float *nz);   /* out of a car that stands there; 0: he was in none */
void bigo_cars_solid(const BigoRun *r, ServerState *s);        /* whose cars these are, for physics.h phys_set_solid_hooks */
int  bigo_cars_solid_ray(const float o[3], const float d[3], float *t, float n[3]);
void bigo_cars_solid_push(PlayerState *p, float was_y);
void bigo_cars_shoot(BigoRun *r, ServerState *s, int k, int amount);
/* one of your explosions (a rocket, a grenade) near cars */
void bigo_cars_splash(BigoRun *r, ServerState *s, float x, float y, float z, float radius, int amount);
/* the bang itself, for a car or a pump: everybody within reach, the horde, the cars, the pumps */
void bigo_burst(BigoRun *r, ServerState *s, float x, float y, float z, float reach, int full, int yours, int car, int rider, unsigned now_ms);
/* petrol pumps: shot, rammed or caught in a blast one goes up like a car, and lights the next. tick is called by bigo_run_tick, before the cars' */
void bigo_pumps_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms);
void bigo_pumps_heat(BigoRun *r, float x, float y, float z, float reach, int yours);      /* something went up here */
int  bigo_pumps_ray(const BigoCity *city, float ox, float oy, float oz, float dx, float dy, float dz, float max_dist, float *dist);   /* the pump a shot meets, -1 none */
void bigo_pumps_shoot(BigoRun *r, const BigoCity *city, int pump, unsigned now_ms);
int  bigo_cars_bump(const ServerState *s, float x, float y, float z);   /* physics.h's bump hook: a body lies there */

int  bigo_run_tier(const BigoRun *r);              /* 0..3: what Q would fire now */
int  bigo_run_xp_needed(const BigoRun *r);
const char *bigo_run_ult_name(int ult);
const char *bigo_run_ult_blurb(int ult);
/* puts a Giant Zombie Bug of this instar (1-3) at a spot now (tests, a debug view, the lab to come); its slot or -1 */
int bigo_run_spawn_bug_at(BigoRun *r, ServerState *s, float x, float y, float z, int instar, unsigned now_ms);
/* the backpack's parts */
const char *bigo_run_part_name(int part);
const char *bigo_run_part_blurb(int part);         /* what it does */
int  bigo_run_part_max(int part);
void bigo_run_give_part(BigoRun *r, int part, unsigned now_ms);   /* a level of it now, no offer */
int  bigo_run_choice_part(int choice);             /* an OFFER choice's part, -1 if it is a card */
const char *bigo_run_card_name(int card);
const char *bigo_run_card_rule(int card);          /* what it does */
const char *bigo_run_card_price(int card);         /* what it costs */
int  bigo_run_card_kind(int card);                 /* 0 how you fight, 1 how you survive, 2 what you are to the city */
int  bigo_run_fight_card(const BigoRun *r);        /* the one FIGHT card held, -1 none */
/* the card's state for the HUD: writes a few words, or "" ; returns 1 when it is ready / lit */
int  bigo_run_card_status(const BigoRun *r, const ServerState *s, int card, unsigned now_ms, char *out, int n);
void bigo_run_give(BigoRun *r, int card);          /* take a card now, no offer (tests, the simulator, a debug view) */
const char *bigo_run_strain_name(int strain);
const char *bigo_run_splice_text(int strain);      /* what it does in you */
const char *bigo_run_strain_text(int strain);      /* what one of them does to you */
const char *bigo_run_strain_look(int strain);      /* how to know one */
int  bigo_run_dna_need(const BigoRun *r, int strain);   /* strands to the next splice; 0 = no more */
int  bigo_run_growth_pct(const BigoRun *r);

#ifdef __cplusplus
}
#endif

#endif /* SHANKPIT_BIGO_RUN_H */
