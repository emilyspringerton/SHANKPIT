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
 *   RIVALS   enemy scientists do what you do: harvest DNA and breed hordes of their own (bigo_rivals.h).
 *   HEAT     the city answers what it SEES you do (0..600, five stars). A zombie killed in front of people is a little, a
 *            citizen or a Man is a lot. At one star The Men look for you, from two they shoot on sight, and every star
 *            sends more. It heals like the shield: 4 s with no eyes on you (The Men, the crows) and no gunfire, then faster and faster.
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
enum { BIGO_FX_LASER = 1, BIGO_FX_RAIL, BIGO_FX_SHELL, BIGO_FX_BEAM, BIGO_FX_RING, BIGO_FX_FREEZE, BIGO_FX_PICKUP, BIGO_FX_BITE, BIGO_FX_RISE, BIGO_FX_HUSK, BIGO_FX_SHOT, BIGO_FX_RAY };   /* RAY: a scientist's, radius = their strain */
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
#define BIGO_CLONES_MAX 20   /* your zombies: the vat's three, the Crypt's ten, the Gravedigger's */
enum { BIGO_ALLY_VAT = 0, BIGO_ALLY_RISEN, BIGO_ALLY_GRAVE };
#define BIGO_BUGS_MAX 4

#define BIGO_OFFERS 3
#define BIGO_FX_MAX 96
#define BIGO_HERO_MAX_HEALTH 100

/* one of YOUR zombies (grown, risen from the Crypt, or the Gravedigger's): walks with the hero, goes for what the hero aims at, bites what comes
 * near, is bitten back (simulated here, no physics slot) */
typedef struct {
    int active, kind;          /* BIGO_ALLY_* */
    unsigned until_ms;         /* the Crypt's crumble then; 0 = never */
    float x, y, z, yaw;
    int hp, max_hp;
    int target;                /* player slot it is going for, -1 none */
    unsigned next_bite_ms;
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
} BigoRival;

/* what the city makes of you, on the HUD */
enum { BIGO_WANTED_NO = 0, BIGO_WANTED_SEEN, BIGO_WANTED_SEARCHING, BIGO_WANTED_COOLING, BIGO_WANTED_CROWS };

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
    int choices[BIGO_OFFERS];                  /* DRAFT: ultimates; OFFER: BIGO_CARD_* or BIGO_CHOICE_PART(BIGO_PART_*); -1 = empty */
    int choice_count;
    int offer_from;                            /* 0 a level, 1 a shrine, 2 a scientist's notes */
    int offer_powers;                          /* this one is two powers beside a part */
    int pending_levels, pending_notes;
    int part[BIGO_PART_COUNT];                 /* the backpack: each part's level, 0 = you do not have it */
    int last_part;                             /* the newest (the HUD lights it) */
    unsigned char have[BIGO_CARD_COUNT];       /* the cards you hold, 0 / 1 */
    int last_card;                             /* the newest (the HUD lights it) */
    unsigned next_fire_ms[BIGO_WEAPONS], next_star_ms;   /* each weapon's clock; the Public Enemy's own beams */
    unsigned vat_regrow_ms;                    /* the vat is growing one back until then */
    unsigned z_chill_ms[MAX_CLIENTS];          /* Cryo-Vent: slowed until */
    int max_hp;                                /* 100, until Borrowed Time takes its share */
    /* the cards' own state */
    int was_shooting, last_weapon, last_ammo;  /* the hero's gun last frame */
    float still_ms;                            /* Deadeye: how long you have stood */
    unsigned borrowed_until_ms; int borrowed_from;   /* Borrowed Time: the end of it, and your kills when it began */
    int shield_was, breaker_kills;             /* Breaker */
    unsigned blood_ms;                         /* Blood Price: when you last paid */
    unsigned held_ms; int hidden;              /* Cold Blood: since when you have held fire; the horde has lost you */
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
    int heat;                                  /* 0..600 */
    int stars, stars_peak, wanted;             /* BIGO_WANTED_* */
    int cool_ticks, crow_sees;                 /* ticks of cooling landed; a crow has you */
    unsigned crow_look_ms, gunfire_ms;
    int packs_dropped, packs_taken;            /* shield packs (shield_packs.h): enemies leave them, they fill the shield */
    float pack_x, pack_y, pack_z;              /* where the last one was taken, for the client's effect */
    unsigned chaos_ms;                         /* the last eyes on you, shot fired or thing they saw: cooling counts from here */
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

/* bodies in the city: 1 zombie, 2 giant bug, 3 citizen, 4 Man, 5 enemy scientist, 0 nobody (dead, or not a body) */
int  bigo_run_target_kind(const ServerState *s, int slot);
/* the run's own hit on anybody (the pack, a car) */
void bigo_run_hit(BigoRun *r, ServerState *s, int slot, int amount, unsigned now_ms);
void bigo_run_toast(BigoRun *r, unsigned now_ms, const char *msg);
void bigo_run_fx(BigoRun *r, int kind, float x0, float y0, float z0, float x1, float y1, float z1, float radius, unsigned now_ms, unsigned ms);
void bigo_run_strand(BigoRun *r, float x, float y, float z, int strain, unsigned now_ms);   /* a strand of DNA on the ground */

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
