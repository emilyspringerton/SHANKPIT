#include <stdlib.h>   /* getenv -- the ladder's own save file (dw_ladder.h) */
#include "witness_ai.h"

#include <string.h>
#include <stdio.h>
#include <math.h>

#include "npc_archetype.h"
#include "zombie_values.h"
#include "witness_live.h"
#include "giant_bug_values.h"
#include "avian_values.h"
#include "pheromone_grenade.h" /* PgGrenade: the thrown canister the marker rides on */
#include "../common/pheromone.h" /* PheromoneMarker, pheromone_claim_slot/expire/find_nearest -- pure
    targeting primitive, BIG_O engine merge phase 5, no live consumer until this pass */
#include "../reflux/reflux_runtime.h" /* REFLUX_ACTION_ZOMBIE_SPAWNED/HARVESTED/MOOD_ESCALATED, WITNESS_ESCALATED */
#include "zombie_taxonomy.h" /* classes/levels: what kind of body this is, and what its DNA reads */
#include "shield_regen.h"    /* shield_regen_note_damage */
#include "bioslurry.h"       /* what a kill leaves on the ground */
#include "citizen_life.h"
#include "citizen_avatar.h"
#include "dw_ladder.h"   /* DEADWEIGHT: the citizens' ladder (rules are PARENA) */    /* citizens' own personalities, priorities and secrets */
#include "zombie_brain.h"   /* the OG train-mode net (brain_weights.h, from shank_brain_horde.pth) driving a
                               zombie's own body -- see that header's top comment for what it does NOT own */

/* Prototype for the PARENA-generated glue (reflux_mod.c, do-not-edit-by-hand) -- no shared .h
 * between generated units in this codebase, same convention world_alert_bridge.c's own identical
 * declaration already established. */
#include "citizen_actor.h"   /* MODE_ZOMBIES bodies: jump/crouch/slide/wield (PARENA citizen_actor_rules.prn) */

void reflux_dispatch(int action_type, int a, int b, int c);

/* Prototype for zombies_pheromone_rules.c (PARENA-generated, do-not-edit-by-hand) -- same
 * no-shared-header-between-generated-units convention as reflux_dispatch above. */
int zombies_pheromone_should_steer_to_marker(int hero_has_target);
int zombies_pheromone_should_hunt(int hunger_milli, int aggression_milli);
int zombies_pheromone_spares_thrower(int grace_ms, int thrower_alive);
/* The sandbox director (PARENA/stdlib/shankpit/zombie_director_rules.prn -> zombie_director_rules.c):
   how many zombies near the player, how fast they refill, what a chunk holds, and how hard they hunt. */
int zombie_director_target(int phase, int minutes_survived);
int zombie_director_spawn_gap_ms(int deficit);
int zombie_director_chunk_capacity(int density_pct, int recent_kills);
int zombie_director_kill_memory_ms(int phase);
int zombies_sense_floor_m(int phase);
int zombies_lock_memory_ms(int phase);
int zombies_pack_alert_m(int phase);
#include "zombie_chunks.h"

typedef struct {
    int active;
    int player_id;
    int npc_index;   /* index into g_sim.n[] */
    NpcBrain brain;
    unsigned int last_melee_ms; /* The Men only: cooldown for fighting zombies off */
    unsigned int dead_ms;        /* city orders: when it fell (0 = alive) */
    unsigned int notice_ms; float face_x, face_z;        /* STORY: he thinks he sees somebody, since; and the way he is looking */
    unsigned int pin_ms;                                 /* till then he shoots at what the hero went behind */
    unsigned int look_ms, eyes_ms, shot_ms, search_ms;   /* The Men hunting: next look, eyes on since (0 = none), last shot, end of this leg round the hero */
    float search_x, search_z;
    int blade, blade_key, blade_guard;                   /* a swordsman; the cut of the hero's he has made up his mind about; the side he will guard + 1, 0 = none */
    int hide, hide_shots, hide_none, hide_hp; unsigned int hide_ms, hide_look_ms; float hide_at[8]; int hide_via;     /* behind something (witness_ai_man_hides), the shots he has left up there, how often you were not there */
    unsigned int cut_ms, up_ms, read_ms, keep_ms;        /* his next cut; when he lets this one go; when he has read yours; how long he keeps his guard */
    unsigned int turn_ms;                                /* bitten to death: gets up again then, as one of them */
    unsigned int run_ms, fright_ms; float run_dx, run_dz;/* runs until then, that way; since when it is its own fright and not somebody else's */
    int buddy1;                                          /* out with: that slot + 1, 0 = nobody */
    WitnessManOrder order; int burst, bursts, step_side; unsigned int burst_ms, step_ms, swap_ms, fight_ms, idle_ms; float step_x, step_z;      /* The Men in a squad: what he was told; rounds left in this burst, bursts so far; the next one; where he steps to between them */
    unsigned int leave_ms; float leave_x, leave_z, leave_turn;      /* The Men, going: where he was a moment ago, and how far round from straight away he tries */
    CitizenLife life; /* this citizen's own persona/path/spy secret (citizen_life.h) */
    CitizenAvatar avatar; /* its body and wardrobe, derived from that persona (citizen_avatar.h) */
    int men_last_target_pid; /* The Men only (brain.archetype == NPC_ARCHETYPE_THE_MEN): the
        player_id this Man was hunting as of last tick, or -1. Lets the dispatch loop fire
        REFLUX_ACTION_MEN_DISPATCHED once per real new-target edge instead of every tick a Man
        spends still chasing the SAME target. Explicitly set in spawn_human, not left to memset's
        zero -- 0 is a real, reachable player_id (the hero's), unlike every other "-1 = none"
        sentinel in this file. */
} WitnessAiCitizen;

typedef struct {
    int active;
    int player_id;
    /* This body's class and level (zombie_taxonomy.h) -- rolled once at spawn and never again, so
       a level 9 BRUTE stays that body for its whole unlife, and its DNA reads the same whenever the
       lab gets to it. */
    int cls;
    int level;
    int strain;                  /* a host's specialisation on top of the body (witness_ai_set_strains), 0 = none */
    int owner;                   /* whose horde it is in (witness_ai_order_horde), 0 = nobody's: wild */
    float climb_y;               /* a climber: how high it was when it last got higher... */
    unsigned int climb_ms;       /* ...and when */
    unsigned int at_ms, other_ms, best_ms; float at_x, at_y, at_z, best;      /* ...where it last got anywhere, and until when it tries the other way (the stairs, or straight) */
    ZombieState zstate;
    unsigned int last_attack_ms; /* zombie perception/melee, see witness_ai.h's own doc comment */
    unsigned int last_tick_ms;   /* for zombie_tick_dt's real elapsed step (0 = first tick) */
    unsigned int lock_until_ms;  /* hero stays the target until this time (sense memory) */
    unsigned int wander_until_ms;/* current wander leg ends here */
    float wander_yaw;
    int wander_pause;            /* this leg is a stand-still */
    unsigned char harvested_reported; /* REFLUX_ACTION_ZOMBIE_HARVESTED fired once for this corpse */
    int prey_pid1;               /* infighting: player_id+1 of what this zombie is eating, 0 = none */
    unsigned int prey_until_ms;  /* gives up (re-picks) at this time */
    int grudge_pid1;             /* player_id+1 of whoever bit this zombie last (fights back), 0 = none */
    unsigned int grudge_until_ms;
    unsigned int last_prey_bite_ms;
    float target_dist;           /* distance to whatever this tick's target is (hero, marker or
                                    prey), or a large sentinel when it has none. Read by the
                                    movement pass to choose breach-vs-route -- see
                                    WITNESS_AI_ZOMBIE_BREACH_TARGET_RANGE. */
    int pher_owner_pid1;         /* player_id+1 whose canister recruited this zombie, 0 = none */
    unsigned int pher_grace_until_ms; /* ...and the fading memory that spares that player until here */
    unsigned int held_until_ms;  /* witness_ai_hold */
    CitizenAvatar who;           /* who it was */
    unsigned int person_ms;      /* next looks round for somebody */
    unsigned int look_ms; int sees;   /* STORY's noses: the next look for a clear line, and what the last one found */
} WitnessAiZombie;

/* Giant Zombie Bug -- founder real-time, 2026-09-22: "add giant zombie bugs (feral AI units)."
 * A genuinely separate entity type from WitnessAiZombie above, not a zombie variant -- its own
 * GiantBugState (giant_bug_values.h), its own real spawn/tick/role. */
typedef struct {
    int active;
    int player_id;
    GiantBugState bstate;
    int last_health;             /* combat/pain feedback, see witness_ai.h's own doc comment */
    unsigned int last_attack_ms;
} WitnessAiGiantBug;

#define WITNESS_AI_MAX_BIRDS 6
typedef struct {
    int active;
    int player_id;
    AvianState astate;
    float angle;      /* radians around the human */
    float radius;
    float speed;      /* rad/s */
    float alt;
} WitnessAiBird;
static WitnessAiBird g_birds[WITNESS_AI_MAX_BIRDS];
static WitnessWallHitFn g_wall_hit_hook;
typedef struct { float x, y, z, w, h, d; } WaiBox; /* layout-identical to physics.h's Box */
#define WAI_PLAYER_HEIGHT HUMANOID_TALL
static WitnessMapFn g_map_hook;
void witness_ai_set_map_hook(WitnessMapFn fn) { g_map_hook = fn; }
static WitnessFloorFn g_floor_hook;
void witness_ai_set_floor_hook(WitnessFloorFn fn) { g_floor_hook = fn; }
static WitnessRouteFn g_route_hook;
static unsigned int g_kill_mem_override;   /* witness_ai_set_kill_memory_ms; 0 = the PARENA rule */
void witness_ai_set_kill_memory_ms(unsigned int ms) { g_kill_mem_override = ms; }
static int g_target_bonus;   /* witness_ai_set_target_bonus */
void witness_ai_set_target_bonus(int n) { g_target_bonus = n; }
static int g_target_all = -1;
static WitnessNoses g_noses; static int g_noses_on; static unsigned int g_hero_shot_ms;
void witness_ai_set_noses(const WitnessNoses *n) { g_noses_on = n != NULL; if (n) g_noses = *n; }
void witness_ai_set_zombie_target(int n) { g_target_all = n; }
static const WitnessStrain *g_strains; static int g_strain_n; static int (*g_strain_roll)(unsigned int seed);
static int g_strain_bites[WITNESS_AI_STRAINS_MAX];
void witness_ai_set_strains(const WitnessStrain *t, int n, int (*roll)(unsigned int seed)) {
    g_strains = t; g_strain_n = n > WITNESS_AI_STRAINS_MAX ? WITNESS_AI_STRAINS_MAX : n; g_strain_roll = roll;
}
int witness_ai_take_strain_bites(int strain) {
    if (strain < 0 || strain >= WITNESS_AI_STRAINS_MAX) return 0;
    int n = g_strain_bites[strain];
    g_strain_bites[strain] = 0;
    return n;
}
static int g_bugs_unleashed;        /* witness_ai_set_bugs_unleashed: a host's feral bugs (no keyholder) */
static float g_bug_perception_m;    /* witness_ai_set_bug_perception: 0 = WITNESS_AI_BUG_PERCEPTION_RADIUS */
void witness_ai_set_bugs_unleashed(int on) { g_bugs_unleashed = on; }
void witness_ai_set_bug_perception(float m) { g_bug_perception_m = m; }
static WitnessFoeFn g_wai_foe = NULL;
void witness_ai_set_foe_hook(WitnessFoeFn fn) { g_wai_foe = fn; }
void witness_ai_set_route_hook(WitnessRouteFn fn) { g_route_hook = fn; }
/* the bearing a chaser takes: straight at (dx, dz) away, or the host's next waypoint */
/* PARENA folk_rules.prn: people, and what the dead want with them */
int folk_sees_u(void); int folk_hears_u(void); int folk_run_pct(int); int folk_calm_ms(void); int folk_shout_u(void);
int folk_prey_look_ms(void); int folk_prey_u(void); int folk_prey_pct(int); int folk_prey_ms(void); int folk_turn_ms(int); int folk_rise_ms(void);
int folk_pair_pct(void); int folk_pair_gap_cu(void);
static int g_way_known;                          /* the last bearing came from a host who knows the whole line to be clear (route hook: 2) */
static unsigned int g_known_ms[MAX_CLIENTS];     /* ...and who walks one of those this tick: no feelers for them */
static float wai_chase_bearing(const PlayerState *zp, float dx, float dz) {
    float wx, wz; int r = g_route_hook ? g_route_hook(zp->x, zp->y, zp->z, zp->x + dx, zp->z + dz, &wx, &wz) : 0;
    g_way_known = r == 2;
    if (r) { dx = wx - zp->x; dz = wz - zp->z; }
    return atan2f(dx, dz) * (180.0f / 3.14159f);
}
static int wai_map(const WaiBox **b) {
    const void *raw = NULL;
    if (!g_map_hook) { *b = NULL; return 0; }
    int n = g_map_hook(&raw);
    *b = (const WaiBox *)raw;
    return raw ? n : 0;
}
#define WAI_BODY_R 1.6f
static void wai_learn_reset(void);
static void wai_learn_clear_near(float x, float z);
static void wai_route_reset(void);
static signed char g_wai_side[MAX_CLIENTS];
/* city orders (witness_ai.h) */
static unsigned int zrand(void);
static int wai_line_clear(float x0, float y0, float z0, float x1, float y1, float z1);
static int wai_npc_damage(ServerState *s, int victim_pid, int dmg, float away_x, float away_z, unsigned int now_ms);
static WitnessCityOrders g_orders;
static int g_orders_on;
static float g_men_goal_x, g_men_goal_z;     /* where The Men are making for: the hero */
static int g_civ_turn;
static int g_turned[8], g_turned_n;                      /* those who have got up again since the host last asked */
static unsigned int g_man_held_ms[MAX_CLIENTS];
void witness_ai_hold_man(int pid, unsigned int until_ms) { if (pid > 0 && pid < MAX_CLIENTS) g_man_held_ms[pid] = until_ms; }
static unsigned char g_ai_killed[MAX_CLIENTS];
/* the owned hordes (witness_ai.h): one standing order per owner, and the scientists' own bodies */
typedef struct { int target; float x, z; } WaiHordeOrder;
static WaiHordeOrder g_horde_orders[WITNESS_AI_OWNERS_MAX + 1];
static int g_scientists[WITNESS_AI_OWNERS_MAX + 1];   /* by owner: the player slot, 0 = none */
static int g_rig, g_duck;                             /* BIG_O's bosses: their slots, 0 = none */
static int g_hounds[WITNESS_AI_HOUNDS_MAX];           /* and The Men's robot dogs */
static int g_raptors[WITNESS_AI_RAPTORS_MAX];         /* and what hatched */
static int g_sharks[WITNESS_AI_SHARKS_MAX];           /* and what the scientists made */
static int g_heli;                                    /* The Men's helicopter */
#define WAI_SHOTS 32
static WitnessManShot g_shots[WAI_SHOTS];
static int g_shot_head, g_shot_n;
void witness_ai_set_city_orders(const WitnessCityOrders *o) {
    if (!o) { g_orders_on = 0; g_shot_n = 0; return; }
    g_orders = *o; g_orders_on = 1;
}
int witness_ai_killed_by_ai(int pid) { return pid > 0 && pid < MAX_CLIENTS && g_ai_killed[pid]; }
int witness_ai_poll_man_shot(WitnessManShot *out) {
    if (g_shot_n <= 0) return 0;
    *out = g_shots[(g_shot_head + WAI_SHOTS - g_shot_n) % WAI_SHOTS];
    g_shot_n--;
    return 1;
}
static unsigned int g_zlast_spawn_ms;
static unsigned int g_zlast_civ_ms;    /* MODE_ZOMBIES: citizens/The Men spawn clock */
static unsigned int g_zrun_start_ms;   /* MODE_ZOMBIES: when the current run (life) began -- the pressure ramp */
static int g_zrun_started;
static int g_pack_alerts;             /* test/debug counter: zombies recruited by a pack alert */
void witness_ai_set_wall_hit_hook(WitnessWallHitFn fn) { g_wall_hit_hook = fn; }
static unsigned int g_zombie_claw_ms[MAX_CLIENTS];
static unsigned char g_wai_breach[MAX_CLIENTS];

#define WITNESS_AI_MAX_GIANT_BUGS 8
#define WITNESS_AI_BUG_EAT_RADIUS 4.0f

static WitnessSim g_sim;
static WitnessAiCitizen g_citizens[WITNESS_AI_MAX_CITIZENS];

/* The citizens' DEADWEIGHT ladder (dw_ladder.h): their own records, their own decks, and the
 * challenges they open on each other -- and on the player, who can answer or ignore them. Kept
 * here rather than in a second module because a citizen is the only thing that plays in it, and
 * this file already owns every citizen's lifetime. */
static DwLadder g_dw_ladder;
static DwStage g_dw_stage;
static int g_dw_ladder_ready = 0;
static WitnessAiZombie g_zombies[WITNESS_AI_MAX_ZOMBIES];
static WitnessAiGiantBug g_giant_bugs[WITNESS_AI_MAX_GIANT_BUGS];
static unsigned int g_last_sim_tick_ms;
static int g_have_last_sim_tick;

/* Pheromone command tool going live (2026-10-08, same-day continuation) -- see witness_ai_h's own
 * updated doc comment and witness_ai_try_throw_pheromone's below for the full account. The marker
 * pool itself (PheromoneMarker, packages/common/pheromone.h) was ported and tested in BIG_O engine
 * merge phase 5 with no live consumer; this is that consumer. */
#define WITNESS_AI_PHEROMONE_THROW_RANGE 12.0f      /* fixed throw distance, matches BIG_O's own
    "camera-forward x a fixed throw distance, no real projectile arc" v0 scope (NORTHSTAR.md section
    10) -- no projectile/arc/line-of-sight here either, same honest cut. */
#define WITNESS_AI_PHEROMONE_THROW_COOLDOWN_MS 2000u
#define WITNESS_AI_PHEROMONE_MARKER_LIFETIME_MS 30000u /* matches BIG_O's own "30s real expiry" */
/* How far a zombie can notice an active marker. Deliberately bigger than
 * WITNESS_AI_ZOMBIE_SENSE_BASE (20, ambient senses) but well under the max alertness-scaled,
 * already-hunting sense radius (~112) -- a considered, named judgment call: a thrown marker is a
 * strong, deliberate lure that should carry further than a zombie's own passive awareness, not an
 * unlimited-range summon. */
#define WITNESS_AI_PHEROMONE_DETECTION_RADIUS 60.0f
static PheromoneMarker g_pheromone_markers[PHEROMONE_MAX];
static PgGrenade g_pheromone_grenades[PHEROMONE_MAX]; /* slot i is the canister carrying marker i */
/* Who threw marker slot i (player_id+1, 0 = nobody). Kept in this parallel array rather than adding
 * an owner field to PheromoneMarker: that struct is ported BIG_O code (packages/common/pheromone.h)
 * with its own standalone test, and "whose canister is this" is a SHANKPIT-side fact about the live
 * game (the grace window), not part of the pure targeting primitive. An expired marker's slot stops
 * being readable the moment .active clears, so nothing here needs clearing on expiry. */
static int g_pheromone_owner1[PHEROMONE_MAX];
/* Player upgrade: extra milliseconds stacked onto every freshly-recruited marker's window. The
 * phone's tech tree (BP_APP_TECHTREE) buys it at +2000 ms per level; the host pushes the total in
 * the moment a level is bought. NOT cleared by witness_ai_reset -- it belongs to the player, not
 * to the population, and a level load must not silently refund their points. */
static unsigned int g_pheromone_grace_bonus_ms;

void witness_ai_set_pheromone_grace_bonus_ms(unsigned int ms) { g_pheromone_grace_bonus_ms = ms; }
unsigned int witness_ai_pheromone_grace_bonus_ms(void) { return g_pheromone_grace_bonus_ms; }
static unsigned int g_pheromone_last_step_ms;
static unsigned int g_pheromone_next_throw_ms[MAX_CLIENTS];

/* Player-zone trespass state ("full phone app parity, costume changes, add The Men" follow-up).
 * See witness_ai_tick's own VOXWORLD lab-circle block for what drives this. */
static int g_player_zone;
static unsigned int g_last_player_zone_check_ms;
static int g_have_last_player_zone_check;

/* Hardcoded VOXWORLD "lab" trespass circle, deliberately away from every citizen/zombie/The Men
 * spawn position witness_ai_seed_voxworld_encounter places below (x in roughly -60..60 there) --
 * same "hardcoded coordinates, no LevelZone/JSON authoring needed" precedent that function's own
 * doc comment already set. Real, separate follow-up (7c's own named gap): a level-authored
 * LevelZone would replace this the moment VOXWORLD has real JSON level data to read. */
#define WITNESS_AI_LAB_ZONE_CX 110.0f
#define WITNESS_AI_LAB_ZONE_CZ -260.0f
#define WITNESS_AI_LAB_ZONE_RADIUS 18.0f
static FILE *g_sim_log; /* witness_sim_tick's own real log sink -- /dev/null on a live server so
                            its per-tick "TICK -> N" line doesn't spam stdout every real second;
                            falls back to stdout if /dev/null can't be opened (never observed on
                            this repo's own Linux deployment target, but a safe, real fallback). */

#define WITNESS_AI_SIM_TICK_INTERVAL_MS 1000u

/* "wheelbarrow" carry state -- see witness_ai.h's own doc comment for the full real/honest scope. */
static int g_carried_id = -1;
static int g_lab_deliveries = 0;

/* Cake-smash distraction ("if the cake gets smashed it flies everywhere and causes a big
 * distraction and distracts from heavy zombie usage" -- founder real-time, 2026-09-22). 0 = not
 * active. See witness_ai_smash_cake and witness_ai_tick's own real vigilance-halving block.
 * WITNESS_AI_DISTRACTION_MS itself lives in witness_ai.h (public -- callers/tests need it). */
static unsigned int g_distraction_until_ms = 0;

static int find_free_player_slot(ServerState *s) {
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (!s->players[i].active) return i;
    }
    return -1;
}

/* Mirrors story_ai_spawn_enemy's own explicit field set exactly (packages/simulation/story_ai.c)
 * -- deliberately NOT a memset of the whole PlayerState, matching that proven-safe precedent
 * rather than assuming every field's zero value is a safe default. */
static void init_bot_player(ServerState *s, int slot, float x, float y, float z) {
    PlayerState *p = &s->players[slot];
    g_ai_killed[slot] = 0;
    p->id = slot;      /* (the game has set it; a test that wiped the table has not, and wai_over asks by it) */
    p->active = 1;
    p->is_bot = 1;
    p->scene_id = s->scene_id;
    p->team_id = -1;
    p->state = STATE_ALIVE;
    p->health = 100;
    p->shield = 0;
    p->x = x;
    p->z = z;
    p->y = y;
    p->vx = p->vy = p->vz = 0.0f;
    p->in_fwd = p->in_strafe = 0.0f;   /* a reused slot must not carry the last body's walk (2026-12-21) */
    p->in_jump = 0;
    p->in_vehicle = 0; p->vehicle_type = VEH_NONE;   /* ...nor his car (BIG_O: The Men drive, 2026-12-22) */
    p->in_drive_fwd = p->in_drive_steer = 0.0f;
    p->yaw = 180.0f;
    p->pitch = 0.0f;
    p->carried_flag_team_id = -1;
    p->body_scale = 0.0f;
    if (p->current_weapon == WPN_KATANA) p->current_weapon = WPN_MAGNUM;   /* ...nor his sword */
    p->in_shoot = p->in_ability2 = 0;
    memset(&p->sword, 0, sizeof p->sword);
}

/* witness_ai_hero_melee_hit -- shared shield-then-health hero damage + on-death entry, used by
 * both zombie and Giant Zombie Bug melee (2026-09-25 follow-up: real reuse instead of copy-pasting
 * the same block a second time for the bug). Same shield-then-health order story_boss_tick's own
 * attack block (local_game.h) already uses. away_x/away_z is the real direction to fling the
 * corpse on death (attacker-to-hero vector, same convention that call site already established).
 *
 * Deliberately NOT a call to physics.h's own phys_enter_death_state: that header defines its
 * functions non-static, so a second translation unit including it collides at link time
 * (confirmed live: `make server` failed with "multiple definition of phys_rand_f/accelerate/..."
 * against apps/server/src/main.c's own copy). This reimplements phys_enter_death_state's essential
 * fields directly instead, minus the attacker-reward bookkeeping (there is no attacker PlayerState
 * here, same as that call site's own NULL-attacker boss-kill case). Respawn delay 2000ms matches
 * mode_respawn_delay_ms's own real MODE_STORY/default value (local_game.h, private to that
 * translation unit) -- the hero is player 0, so local_game.h's own "i>0 dead players never
 * respawn" MODE_STORY convention doesn't zero this back out the way it would for a zombie/citizen/
 * bug. */
static void witness_ai_hero_melee_hit(ServerState *s, PlayerState *hero_p, int damage,
                                       float away_x, float away_z, unsigned int now_ms) {
    /* Real, damage-scaled hit ring -- matches katana_apply_damage's own real "defender knows it
       was hit" floor (physics.h, >= 15) rather than a flat, severity-blind value: a light zombie
       bite and a full-strength Giant Zombie Bug lunge should not look identical on screen. Capped
       at 30, the same real "kill/high dmg" ceiling draw_hud's own hit-ring code (apps/lobby/src/
       main.c) already treats as its red-double-ring tier (>=25). */
    int raw_damage = damage;
    if (hero_p->shield > 0) {
        if (hero_p->shield >= damage) { hero_p->shield -= damage; damage = 0; }
        else { damage -= hero_p->shield; hero_p->shield = 0; }
    }
    shield_regen_note_damage(hero_p, now_ms);   /* after the absorb: without it the next regen tick put the whole shield back */
    hero_p->health -= damage;
    {
        int fb = raw_damage < 15 ? 15 : (raw_damage > 30 ? 30 : raw_damage);
        hero_p->hit_feedback = fb;
    }
    if (hero_p->health > 0) return;

    hero_p->health = 0;
    hero_p->state = STATE_DEAD;
    hero_p->in_shoot = 0;
    hero_p->in_reload = 0;
    hero_p->in_use = 0;
    hero_p->in_jump = 0;
    hero_p->in_ability = 0;
    hero_p->is_shooting = 0;
    hero_p->dash_timer = 0;
    hero_p->death_time_ms = now_ms;
    hero_p->death_duration_ms = 2000u;
    hero_p->respawn_time = now_ms + 2000u;
    {
        float away_len = sqrtf(away_x * away_x + away_z * away_z);
        if (away_len > 0.0001f) {
            hero_p->death_dir_x = away_x / away_len;
            hero_p->death_dir_z = away_z / away_len;
        } else {
            hero_p->death_dir_x = 0.0f;
            hero_p->death_dir_z = 1.0f;
        }
    }
    hero_p->vx = hero_p->death_dir_x * 0.35f;
    hero_p->vz = hero_p->death_dir_z * 0.35f;
    hero_p->vy = 0.14f;
    if (s->game_mode == MODE_STORY || s->game_mode == MODE_STORY_CAVE) {
        s->story_phase = STORY_PHASE_FAILED;
        s->story_phase_start_ms = now_ms;
        s->match_over = 1;
    }
}

/* A citizen's display name, for the published ladder (dw_net.h). The ladder stores a pid, not a
 * name: the body is the only thing that knows what this persona calls itself, and reading it here
 * keeps the export a pure function of state that already exists. */
static const char *wai_citizen_name(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++)
        if (g_citizens[i].active && g_citizens[i].player_id == player_id)
            return citizen_life_handle(&g_citizens[i].life);
    return "";
}

const char *witness_ai_citizen_name(int player_id) { return wai_citizen_name(player_id); }

void witness_ai_reset(unsigned int seed, unsigned int now_ms) {
    witness_ai_set_strains(NULL, 0, NULL); memset(g_strain_bites, 0, sizeof g_strain_bites);
    memset(g_man_held_ms, 0, sizeof g_man_held_ms);
    citizen_actor_reset();   /* a new population must not inherit a dead body's jump cooldown */

    /* the DEADWEIGHT ladder starts empty with the world: citizens join it as they spawn, and it
       keeps its own records for as long as this world does */
    dw_ladder_reset(&g_dw_ladder, seed ^ 0x5bd1e995u);
    g_dw_ladder_ready = 1;
    /* the shim's own state: a new world does not inherit the last session's ticker, and a citizen's
       name is resolved from its body when the ladder is published */
    dw_net_reset();
    dw_net_set_name_lookup(wai_citizen_name);
    /* THE STAGE: the world's own bracket, published through the same snapshot WOTAN reads.
       Reset with the world so a new session does not inherit last night's champion. */
    dw_stage_reset(&g_dw_stage);
    dw_net_set_stage(&g_dw_stage);
    dw_ladder_set_hero(&g_dw_ladder, 0);   /* slot 0 is the local player in the sandbox */
    /* ...and the records come back off disk if a previous session left them there. Off unless
       SHANKPIT_LADDER_FILE names a file, so a normal run writes nothing (the same discipline the
       published snapshot follows); a world that wants a ladder with a memory sets it. */
    {
        const char *ladder_file = getenv("SHANKPIT_LADDER_FILE");
        dw_ladder_set_save_path(ladder_file);
        if (ladder_file && ladder_file[0]) dw_ladder_load(&g_dw_ladder, ladder_file, now_ms);
    }
    if (!g_sim_log) {
        g_sim_log = fopen("/dev/null", "w");
        if (!g_sim_log) g_sim_log = stdout;
    }
    /* WITNESS_SIM_MAX_PLAYERS real human "suspect" slots aren't this module's concern (a future
       hook wires the live human player into g_sim.p[0]) -- 1 is a safe, real minimum so
       witness_sim_init's own internal loops have at least one valid player index. */
    witness_sim_init(&g_sim, seed, 1, g_sim_log);
    memset(g_citizens, 0, sizeof(g_citizens));
    g_turned_n = 0;
    memset(g_zombies, 0, sizeof(g_zombies));
    memset(g_giant_bugs, 0, sizeof(g_giant_bugs));
    memset(g_birds, 0, sizeof(g_birds));
    memset(g_wai_breach, 0, sizeof(g_wai_breach));
    memset(g_wai_side, 0, sizeof(g_wai_side));
    wai_learn_reset();
    wai_route_reset(); /* a fresh population must not inherit the last one's planned paths --
                          found by the 2026-10-31 navigation test, which left a route half-walked
                          for a slot the next spawn then reused: the new zombie steered at the old
                          zombie's waypoints and never changed heading again. */
    witness_ai_set_city_orders(NULL);
    memset(g_ai_killed, 0, sizeof g_ai_killed);
    memset(g_scientists, 0, sizeof g_scientists);
    g_rig = g_duck = 0;
    memset(g_hounds, 0, sizeof g_hounds); memset(g_raptors, 0, sizeof g_raptors); memset(g_sharks, 0, sizeof g_sharks); g_heli = 0;
    for (int k = 0; k <= WITNESS_AI_OWNERS_MAX; k++) g_horde_orders[k] = (WaiHordeOrder){ -1, 0.0f, 0.0f };
    g_target_all = -1;
    g_have_last_sim_tick = 0;
    g_zlast_spawn_ms = 0;
    zchunks_reset();          /* the director's chunk memory belongs to this world */
    g_pack_alerts = 0;
    g_zrun_start_ms = 0; g_zrun_started = 0; g_zlast_civ_ms = 0;
    g_player_zone = ZONE_PUBLIC; /* matches witness_sim_init's own player-0 default */
    g_have_last_player_zone_check = 0;
    g_carried_id = -1;
    g_lab_deliveries = 0;
    g_distraction_until_ms = 0;
    memset(g_pheromone_markers, 0, sizeof(g_pheromone_markers));
    memset(g_pheromone_owner1, 0, sizeof(g_pheromone_owner1));
    memset(g_pheromone_grenades, 0, sizeof(g_pheromone_grenades));
    g_pheromone_last_step_ms = 0;
    memset(g_pheromone_next_throw_ms, 0, sizeof(g_pheromone_next_throw_ms));
}

/* Real, live cake-smash distraction: every active citizen/The Men's effective vigilance is halved
 * (witness_ai_tick's own write-back block below) for WITNESS_AI_DISTRACTION_MS -- lower vigilance
 * feeds directly into witness_rules.c's own real noticed(vigilance, conspicuous, roll) formula, so
 * a zombie event happening elsewhere during the window is genuinely less likely to be noticed.
 * Real, honest scope cut: a flat vigilance debuff on every managed NPC scene-wide, not a
 * spatial "everyone near the smash looks that way" simulation -- the real, separate, bigger lift
 * a true distraction-target mechanic would need. */
void witness_ai_smash_cake(unsigned int now_ms) {
    g_distraction_until_ms = now_ms + WITNESS_AI_DISTRACTION_MS;
    printf("[CAKE] smashed -- distraction active for %ums\n", WITNESS_AI_DISTRACTION_MS);
}

int witness_ai_distraction_active(unsigned int now_ms) {
    return now_ms < g_distraction_until_ms;
}

/* Shared by witness_ai_spawn_citizen/witness_ai_spawn_the_men -- identical slot/npc bookkeeping,
 * differing only in the archetype handed to npc_brain_init. Not exposed; callers use the two
 * named wrappers below so a role is always explicit at the call site. */
static int spawn_human(ServerState *s, NpcArchetype archetype, int zone, int base_vigilance,
                        int arrogance, float x, float y, float z, unsigned int now_ms) {
    if (!s) return -1;

    WitnessAiCitizen *c = NULL;
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (!g_citizens[i].active) { c = &g_citizens[i]; break; }
    }
    if (!c) return -1;

    int npc_index = witness_sim_add_npc(&g_sim, zone, base_vigilance, arrogance);
    if (npc_index < 0) {   /* the sim's list only ever grows: past sixteen people a world got nobody new, ever (2026-12-21).
                              Take the seat of someone who has gone. */
        for (int n = 0; n < g_sim.nnpcs && npc_index < 0; n++) {
            int held = 0;
            for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) held |= g_citizens[i].active && g_citizens[i].npc_index == n;
            if (!held) npc_index = n;
        }
        if (npc_index < 0 || zone < 0 || zone > 4) return -1;
        WitnessNpc *wn = &g_sim.n[npc_index];
        memset(wn, 0, sizeof *wn);
        wn->zone = zone; wn->vigilance = base_vigilance; wn->arrogance = arrogance; wn->state = WS_UNAWARE;
    }

    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;

    init_bot_player(s, slot, x, y, z);
    c->active = 1;
    c->player_id = slot;
    c->npc_index = npc_index;
    c->men_last_target_pid = -1;
    c->notice_ms = 0; c->face_x = c->face_z = 0;
    c->pin_ms = c->last_melee_ms = c->dead_ms = c->look_ms = c->eyes_ms = c->shot_ms = c->search_ms = 0;
    c->blade = c->blade_key = c->blade_guard = 0; c->cut_ms = c->up_ms = c->read_ms = c->keep_ms = 0;
    memset(&c->order, 0, sizeof c->order); c->burst = c->bursts = c->step_side = 0; c->burst_ms = c->step_ms = c->swap_ms = c->fight_ms = 0; c->hide = c->hide_shots = c->hide_none = c->hide_via = 0; c->hide_look_ms = c->hide_ms = 0;
    c->turn_ms = c->run_ms = c->fright_ms = 0; c->run_dx = c->run_dz = 0; c->buddy1 = 0;
    if (g_orders_on && archetype == NPC_ARCHETYPE_THE_MEN && g_orders.men_hp > 0) s->players[slot].health = g_orders.men_hp;
    int blades = 0; for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) blades += g_citizens[i].active && &g_citizens[i] != c && !g_citizens[i].dead_ms && g_citizens[i].blade;
    if (g_orders_on && archetype == NPC_ARCHETYPE_THE_MEN && g_orders.blade_pct > 0 && (!g_orders.blade_most || blades < g_orders.blade_most) && (int)(zrand() % 100u) < g_orders.blade_pct) {
        c->blade = 1;
        s->players[slot].current_weapon = WPN_KATANA; s->players[slot].sword.npc = 1;
    }
    npc_brain_init(&c->brain, archetype, now_ms);
    /* ...and a life of its own (citizen_life.h). Seeded from the slot and the archetype's own alertness
       so it is stable for the session: the same body is the same person, spy handle included. */
    citizen_life_roll(&c->life, (uint32_t)(slot + 1) * 2654435761u ^ (uint32_t)now_ms,
                      slot, arrogance, base_vigilance, x, z);
    /* ...and a body to wear it in (citizen_avatar.h). A FUNCTION of that persona -- its own stream,
       traits, path and slot -- never a second roll, so the citizen looks the same every time it is
       rebuilt and its wardrobe agrees with how it plays. */
    citizen_avatar_build(&c->avatar, c->life.rng, slot, c->life.path, c->life.industry,
                         c->life.commerce, c->life.ambition, c->life.bravery, c->life.sociability);
    /* ...and a seat in the DEADWEIGHT ladder (dw_ladder.h), if this body is a citizen rather than
       The Men. Its aggression is its own personality: bravery does most of it, ambition the rest. */
    if (g_dw_ladder_ready && archetype == NPC_ARCHETYPE_CITIZEN)
        dw_ladder_add_citizen(&g_dw_ladder, slot, c->life.path,
                              (c->life.bravery * 6 + c->life.ambition * 4) / 10, now_ms);
    return slot;
}

int witness_ai_spawn_citizen(ServerState *s, int zone, int base_vigilance, int arrogance,
                              float x, float y, float z, unsigned int now_ms) {
    return spawn_human(s, NPC_ARCHETYPE_CITIZEN, zone, base_vigilance, arrogance, x, y, z, now_ms);
}

int witness_ai_spawn_the_men(ServerState *s, int zone, int base_vigilance, int arrogance,
                              float x, float y, float z, unsigned int now_ms) {
    return spawn_human(s, NPC_ARCHETYPE_THE_MEN, zone, base_vigilance, arrogance, x, y, z, now_ms);
}

static void deactivate_managed_player(ServerState *s, int player_id);
int witness_ai_make_room(ServerState *s) {
    const PlayerState *h = &s->players[0]; int best = -1; float most = 0.0f;
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        const WitnessAiCitizen *c = &g_citizens[i]; if (!c->active) return 1;
        const PlayerState *p = &s->players[c->player_id]; float dx = p->x - h->x, dz = p->z - h->z, d2 = dx * dx + dz * dz; int dead = c->dead_ms || p->state == STATE_DEAD;
        if (!dead && (c->brain.archetype == NPC_ARCHETYPE_THE_MEN || d2 < 45.0f * 45.0f || p->in_vehicle)) continue;
        float score = d2 + (dead ? 1e8f : 0.0f); if (score > most) { most = score; best = i; }
    }
    if (best < 0) return 0;
    deactivate_managed_player(s, g_citizens[best].player_id); return 1;
}

/* a recorded crowd (witness_ai.h) */
static WitnessAiPuppet g_puppets[MAX_CLIENTS];
static WitnessAiPheromoneView g_puppet_scent[PHEROMONE_MAX];
static unsigned char g_puppet_scent_on[PHEROMONE_MAX];
static unsigned int g_puppet_scent_ms;
static int g_puppets_on;
static const WitnessAiPuppet *puppet(int pid) { return g_puppets_on && pid >= 0 && pid < MAX_CLIENTS ? &g_puppets[pid] : NULL; }
void witness_ai_puppets(int on) {
    memset(g_puppets, 0, sizeof g_puppets); memset(g_puppet_scent_on, 0, sizeof g_puppet_scent_on);
    g_puppet_scent_ms = 0; g_puppets_on = on;
}
WitnessAiPuppet *witness_ai_puppet(int player_id) { return g_puppets_on && player_id >= 0 && player_id < MAX_CLIENTS ? &g_puppets[player_id] : NULL; }
void witness_ai_look(int player_id, WitnessAiPuppet *out) {
    ZombieProfile z; const CitizenAvatar *av = witness_ai_looks(player_id);
    memset(out, 0, sizeof *out);
    out->role1 = witness_ai_role_for_player(player_id) + 1;
    if (av) out->avatar = *av;
    if (out->role1 != WITNESS_AI_ROLE_ZOMBIE + 1) return;
    witness_ai_zombie_profile(player_id, &z);
    out->strain = witness_ai_zombie_strain(player_id); out->owner = witness_ai_zombie_owner(player_id); out->cls = z.cls;
    out->hunger = witness_ai_zombie_hunger(player_id); out->prey = witness_ai_zombie_has_prey(player_id);
}
void witness_ai_puppet_scent(int i, const WitnessAiPheromoneView *v, unsigned int cooldown_ms) {
    g_puppet_scent_ms = cooldown_ms;
    if (i < 0 || i >= PHEROMONE_MAX) return;
    g_puppet_scent_on[i] = v != NULL;
    if (v) g_puppet_scent[i] = *v;
}

float witness_ai_move_yaw(int player_id, float yaw) {
    return witness_ai_role_for_player(player_id) == WITNESS_AI_ROLE_NONE ? yaw : yaw + 180.0f;
}

int witness_ai_role_for_player(int player_id) {
    if (g_puppets_on) { const WitnessAiPuppet *q = puppet(player_id); return q ? q->role1 - 1 : WITNESS_AI_ROLE_NONE; }
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (g_citizens[i].active && g_citizens[i].player_id == player_id) {
            return g_citizens[i].brain.archetype == NPC_ARCHETYPE_THE_MEN
                       ? WITNESS_AI_ROLE_THE_MEN : WITNESS_AI_ROLE_CITIZEN;
        }
    }
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (g_zombies[i].active && g_zombies[i].player_id == player_id) return WITNESS_AI_ROLE_ZOMBIE;
    }
    for (int i = 0; i < WITNESS_AI_MAX_GIANT_BUGS; i++) {
        if (g_giant_bugs[i].active && g_giant_bugs[i].player_id == player_id) return WITNESS_AI_ROLE_GIANT_BUG;
    }
    for (int i = 0; i < WITNESS_AI_MAX_BIRDS; i++) {
        if (g_birds[i].active && g_birds[i].player_id == player_id) return WITNESS_AI_ROLE_BIRD;
    }
    for (int k = 1; k <= WITNESS_AI_OWNERS_MAX; k++) if (player_id > 0 && g_scientists[k] == player_id) return WITNESS_AI_ROLE_SCIENTIST;
    if (player_id > 0 && g_rig == player_id) return WITNESS_AI_ROLE_RIG;
    if (player_id > 0 && g_duck == player_id) return WITNESS_AI_ROLE_DUCK;
    for (int k = 0; k < WITNESS_AI_HOUNDS_MAX; k++) if (player_id > 0 && g_hounds[k] == player_id) return WITNESS_AI_ROLE_HOUND;
    for (int k = 0; k < WITNESS_AI_RAPTORS_MAX; k++) if (player_id > 0 && g_raptors[k] == player_id) return WITNESS_AI_ROLE_RAPTOR;
    if (player_id > 0 && g_heli == player_id) return WITNESS_AI_ROLE_HELI;
    for (int k = 0; k < WITNESS_AI_SHARKS_MAX; k++) if (player_id > 0 && g_sharks[k] == player_id) return WITNESS_AI_ROLE_SHARK;
    return WITNESS_AI_ROLE_NONE;
}

int witness_ai_point_in_lab(float x, float z) {
    float dx = x - WITNESS_AI_LAB_ZONE_CX;
    float dz = z - WITNESS_AI_LAB_ZONE_CZ;
    return (dx * dx + dz * dz) <= (WITNESS_AI_LAB_ZONE_RADIUS * WITNESS_AI_LAB_ZONE_RADIUS);
}

int witness_ai_npc_in_combat(ServerState *s, int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        WitnessAiCitizen *c = &g_citizens[i];
        if (!c->active || c->player_id != player_id) continue;
        /* A Man walking to a hunt is in combat; the dispatch loop clears this to -1 the tick it has
           nothing left to resolve, so it is a live read and not a mood. */
        if (c->brain.archetype == NPC_ARCHETYPE_THE_MEN && c->men_last_target_pid >= 0) return 1;
        if (c->npc_index >= 0 && c->npc_index < WITNESS_SIM_MAX_NPCS) {
            int ws = g_sim.n[c->npc_index].state;
            if (ws == WS_SILENCING || ws == WS_ENGAGE || ws == WS_PANIC) return 1;
        }
        if (s && player_id >= 0 && player_id < MAX_CLIENTS) {
            const PlayerState *p = &s->players[player_id];
            if (p->is_shooting > 0) return 1;
            if (p->health < 100) return 1;   /* init_bot_player's own fresh-spawn value */
        }
        return 0;
    }
    return 0;
}

void witness_ai_set_player_costume(int costume) {
    witness_sim_set_costume(&g_sim, 0, costume);
}

WitnessSim *witness_ai_sim(void) { return &g_sim; }

int witness_ai_player_decorum(void) {
    return g_sim.p[0].decorum;
}

int witness_ai_player_decorum_band(void) {
    return witness_sim_decorum_band(g_sim.p[0].decorum);
}

void witness_ai_hold_hero_shield(ServerState *s, unsigned int now_ms) { shield_regen_note_damage(&s->players[0], now_ms); }
void witness_ai_fill_hero_shield(ServerState *s, unsigned int now_ms) {
    s->players[0].shield = 100;
    shield_regen_note_damage(&s->players[0], now_ms);   /* the new baseline, or the next tick puts the old shield back */
}

void witness_ai_hurt_hero(ServerState *s, int damage, float away_x, float away_z, unsigned int now_ms) {
    witness_ai_hero_melee_hit(s, &s->players[0], damage, away_x, away_z, now_ms);
}

/* Real despawn of one managed citizen/zombie -- same "only touch what I spawned" discipline
 * story_ai_despawn_all_characters (S480) already established, narrowed to a single slot. Frees
 * the real PlayerState slot for reuse (find_free_player_slot's own !active check), same as any
 * other bot leaving the match. */
static void deactivate_managed_player(ServerState *s, int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (g_citizens[i].active && g_citizens[i].player_id == player_id) {
            g_citizens[i].active = 0;
            break;
        }
    }
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (g_zombies[i].active && g_zombies[i].player_id == player_id) {
            g_zombies[i].active = 0;
            break;
        }
    }
    for (int i = 0; i < WITNESS_AI_MAX_BIRDS; i++) {
        if (g_birds[i].active && g_birds[i].player_id == player_id) { g_birds[i].active = 0; break; }
    }
    for (int i = 0; i < WITNESS_AI_MAX_GIANT_BUGS; i++) {
        if (g_giant_bugs[i].active && g_giant_bugs[i].player_id == player_id) { g_giant_bugs[i].active = 0; break; }
    }
    for (int k = 1; k <= WITNESS_AI_OWNERS_MAX; k++) if (g_scientists[k] == player_id) g_scientists[k] = 0;
    if (g_rig == player_id) g_rig = 0;
    if (g_duck == player_id) g_duck = 0;
    for (int k = 0; k < WITNESS_AI_HOUNDS_MAX; k++) if (g_hounds[k] == player_id) g_hounds[k] = 0;
    for (int k = 0; k < WITNESS_AI_RAPTORS_MAX; k++) if (g_raptors[k] == player_id) g_raptors[k] = 0;
    for (int k = 0; k < WITNESS_AI_SHARKS_MAX; k++) if (g_sharks[k] == player_id) g_sharks[k] = 0;
    if (g_heli == player_id) g_heli = 0;
    if (s && player_id > 0 && player_id < MAX_CLIENTS) s->players[player_id].active = 0;
}

void witness_ai_despawn_giant_bug(ServerState *s, int player_id) {
    if (witness_ai_role_for_player(player_id) == WITNESS_AI_ROLE_GIANT_BUG) deactivate_managed_player(s, player_id);
}

/* ---- the owned hordes ---- */
int witness_ai_spawn_scientist(ServerState *s, int owner, float x, float y, float z, int hp) {
    if (!s || owner < 1 || owner > WITNESS_AI_OWNERS_MAX || g_scientists[owner]) return -1;
    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;
    init_bot_player(s, slot, x, y, z);
    s->players[slot].health = hp;
    s->players[slot].current_weapon = WPN_MAGNUM;
    g_scientists[owner] = slot;
    return slot;
}
int witness_ai_spawn_rig(ServerState *s, float x, float y, float z) {
    if (!s || g_rig) return -1;
    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;
    init_bot_player(s, slot, x, y, z);
    s->players[slot].current_weapon = 0;
    return g_rig = slot;
}
int witness_ai_spawn_duck(ServerState *s, float x, float y, float z) {
    if (!s || g_duck) return -1;
    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;
    init_bot_player(s, slot, x, y, z);
    s->players[slot].current_weapon = 0;
    return g_duck = slot;
}
int witness_ai_spawn_hound(ServerState *s, float x, float y, float z) {
    int k = 0;
    while (k < WITNESS_AI_HOUNDS_MAX && g_hounds[k]) k++;
    if (!s || k == WITNESS_AI_HOUNDS_MAX) return -1;
    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;
    init_bot_player(s, slot, x, y, z);
    s->players[slot].current_weapon = 0;
    return g_hounds[k] = slot;
}
int witness_ai_spawn_raptor(ServerState *s, float x, float y, float z) {
    int k = 0;
    while (k < WITNESS_AI_RAPTORS_MAX && g_raptors[k]) k++;
    if (!s || k == WITNESS_AI_RAPTORS_MAX) return -1;
    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;
    init_bot_player(s, slot, x, y, z);
    s->players[slot].current_weapon = 0;
    return g_raptors[k] = slot;
}
int witness_ai_spawn_shark(ServerState *s, float x, float y, float z) {
    int k = 0;
    while (k < WITNESS_AI_SHARKS_MAX && g_sharks[k]) k++;
    if (!s || k == WITNESS_AI_SHARKS_MAX) return -1;
    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;
    init_bot_player(s, slot, x, y, z);
    s->players[slot].current_weapon = 0;
    return g_sharks[k] = slot;
}
int witness_ai_spawn_heli(ServerState *s, float x, float y, float z) {
    if (!s || g_heli) return -1;
    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;
    init_bot_player(s, slot, x, y, z);
    s->players[slot].current_weapon = 0;
    return g_heli = slot;
}
void witness_ai_despawn_body(ServerState *s, int player_id) { deactivate_managed_player(s, player_id); }
void witness_ai_hold(int player_id, unsigned int until_ms) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) if (g_zombies[i].active && g_zombies[i].player_id == player_id) g_zombies[i].held_until_ms = until_ms;
}
int witness_ai_zombie_owner(int player_id) {
    if (g_puppets_on) { const WitnessAiPuppet *q = puppet(player_id); return q ? q->owner : 0; }
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && g_zombies[i].player_id == player_id) return g_zombies[i].owner;
    return 0;
}
void witness_ai_set_zombie_owner(int player_id, int owner) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && g_zombies[i].player_id == player_id) {
            g_zombies[i].owner = owner > 0 && owner <= WITNESS_AI_OWNERS_MAX ? owner : 0;
            g_zombies[i].prey_pid1 = g_zombies[i].grudge_pid1 = 0;
            g_zombies[i].lock_until_ms = 0;
        }
}
void witness_ai_order_horde(int owner, int target_player_id, float x, float z) {
    if (owner < 1 || owner > WITNESS_AI_OWNERS_MAX) return;
    g_horde_orders[owner] = (WaiHordeOrder){ target_player_id, x, z };
}
/* whose side a body is on: an owner's number for a scientist and their horde, 0 for everybody else */
static int wai_side_of(int pid) {
    for (int k = 1; k <= WITNESS_AI_OWNERS_MAX; k++) if (pid > 0 && g_scientists[k] == pid) return k;
    return witness_ai_zombie_owner(pid);
}
int witness_ai_npc_hit(ServerState *s, int victim, int damage, float away_x, float away_z, unsigned int now_ms) {
    return wai_npc_damage(s, victim, damage, away_x, away_z, now_ms);
}
float witness_ai_bearing(const PlayerState *p, float dx, float dz) { return wai_chase_bearing(p, dx, dz); }
int witness_ai_clear_between(const PlayerState *a, const PlayerState *b) {
    return wai_line_clear(a->x, a->y + HUMANOID_EYES, a->z, b->x, b->y + HUMANOID_CHEST, b->z);
}
/* an owned zombie's own quarrel: the nearest body of another side within 14 m of it (their scientist first), -1 none */
static int wai_owned_quarrel(const ServerState *s, const WitnessAiZombie *z, const PlayerState *zp) {
    int pick = -1; float best = 14.0f * 14.0f;
    for (int k = 1; k <= WITNESS_AI_OWNERS_MAX; k++) {
        if (!g_scientists[k] || k == z->owner) continue;
        const PlayerState *o = &s->players[g_scientists[k]];
        float dx = o->x - zp->x, dz = o->z - zp->z, d2 = (dx * dx + dz * dz) * 0.5f;
        if (o->state != STATE_DEAD && d2 < best) { best = d2; pick = g_scientists[k]; }
    }
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (!g_zombies[i].active || !g_zombies[i].owner || g_zombies[i].owner == z->owner) continue;
        const PlayerState *o = &s->players[g_zombies[i].player_id];
        float dx = o->x - zp->x, dz = o->z - zp->z, d2 = dx * dx + dz * dz;
        if (o->state != STATE_DEAD && d2 < best) { best = d2; pick = g_zombies[i].player_id; }
    }
    return pick;
}

GiantBugState *witness_ai_bug_state(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_GIANT_BUGS; i++)
        if (g_giant_bugs[i].active && g_giant_bugs[i].player_id == player_id) return &g_giant_bugs[i].bstate;
    return NULL;
}

int witness_ai_try_pickup(ServerState *s, float px, float py, float pz, unsigned int now_ms) {
    (void)now_ms;
    if (!s || g_carried_id >= 0) return -1;

    int best_id = -1;
    float best_d2 = WITNESS_AI_PICKUP_RADIUS * WITNESS_AI_PICKUP_RADIUS;
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (!g_citizens[i].active) continue;
        PlayerState *cp = &s->players[g_citizens[i].player_id];
        float dx = cp->x - px, dy = cp->y - py, dz = cp->z - pz;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 <= best_d2) { best_d2 = d2; best_id = g_citizens[i].player_id; }
    }
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (!g_zombies[i].active) continue;
        PlayerState *zp = &s->players[g_zombies[i].player_id];
        float dx = zp->x - px, dy = zp->y - py, dz = zp->z - pz;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 <= best_d2) { best_d2 = d2; best_id = g_zombies[i].player_id; }
    }

    if (best_id >= 0) {
        g_carried_id = best_id;
        printf("[WHEELBARROW] picked up player=%d role=%d\n", best_id, witness_ai_role_for_player(best_id));
    }
    return best_id;
}

void witness_ai_drop_carried(void) {
    g_carried_id = -1;
}

int witness_ai_carried_player_id(void) {
    return g_carried_id;
}

int witness_ai_lab_deliveries(void) {
    return g_lab_deliveries;
}

/* Level collision for the canister: every map box after the floor slab (index 0, the ground plane
 * is handled analytically), axis-aligned like the rest of this file's AI geometry. */
static int wai_grenade_push(void *user, const float c[3], float r, float nrm[3], float *pen) {
    (void)user;
    const WaiBox *mg; int mc = wai_map(&mg);
    float best = 0.0f; int hit = 0;
    for (int i = 1; i < mc; i++) {
        const WaiBox *b = &mg[i];
        if (b->w <= 0.0f || b->h <= 0.0f || b->d <= 0.0f) continue;
        float n[3], d;
        if (pg_sphere_aabb(c, r, b->x, b->y, b->z, b->w, b->h, b->d, n, &d) && d > best) {
            best = d; nrm[0] = n[0]; nrm[1] = n[1]; nrm[2] = n[2]; hit = 1;
        }
    }
    *pen = best;
    return hit;
}

/* Shared non-hero damage: citizens, The Men and zombies all take hits through here (zombie-on-
 * zombie, zombie-on-citizen, Man-on-zombie). Death is the same permanent corpse a shot kill leaves
 * (local_game.h: dead i>0 players never respawn in MODE_ZOMBIES/SURVIVAL). Returns 1 if it killed. */
static int wai_npc_damage(ServerState *s, int victim_pid, int dmg, float away_x, float away_z, unsigned int now_ms) {
    if (victim_pid <= 0 || victim_pid >= MAX_CLIENTS) return 0;
    PlayerState *v = &s->players[victim_pid];
    if (!v->active || v->state == STATE_DEAD) return 0;
    v->health -= dmg;
    v->hit_feedback = dmg < 15 ? 15 : (dmg > 30 ? 30 : dmg);
    if (v->health > 0) return 0;
    v->health = 0;
    v->state = STATE_DEAD;
    g_ai_killed[victim_pid] = 1;
    v->in_shoot = v->in_reload = v->in_use = v->in_jump = v->in_ability = 0;
    v->is_shooting = 0;
    v->dash_timer = 0;
    v->death_time_ms = now_ms;
    v->death_duration_ms = 2000u;
    v->respawn_time = 0;
    float al = sqrtf(away_x * away_x + away_z * away_z);
    v->death_dir_x = al > 0.0001f ? away_x / al : 0.0f;
    v->death_dir_z = al > 0.0001f ? away_z / al : 1.0f;
    v->vx = v->death_dir_x * 0.30f;
    v->vz = v->death_dir_z * 0.30f;
    v->vy = 0.12f;
    return 1;
}

/* witness_ai_try_throw_pheromone -- the pheromone thrower. Self-rate-limited per player_id (so the
 * caller never needs its own edge-trigger state, see protocol.h's own in_pheromone doc comment).
 * It lobs a real canister (pheromone_grenade.h: mass, ballistic arc, bounces off floor and walls,
 * rolls to rest) from the thrower's hand along their view, inheriting their own velocity. The
 * marker zombies chase is bound to the canister: it follows the canister through the air and every
 * bounce, so the horde tracks it live, and the lifetime clock starts when it comes to rest
 * (witness_ai_pheromone_step). Returns 1 if one was thrown, 0 on cooldown or an inactive/dead
 * player_id. */
int witness_ai_try_throw_pheromone(ServerState *s, int player_id, unsigned int now_ms) {
    if (!s || player_id < 0 || player_id >= MAX_CLIENTS) return 0;
    PlayerState *p = &s->players[player_id];
    if (!p->active || p->state == STATE_DEAD) return 0;
    if (now_ms < g_pheromone_next_throw_ms[player_id]) return 0;
    g_pheromone_next_throw_ms[player_id] = now_ms + WITNESS_AI_PHEROMONE_THROW_COOLDOWN_MS;

    pheromone_marker_expire(g_pheromone_markers, PHEROMONE_MAX, now_ms);
    int slot = pheromone_claim_slot(g_pheromone_markers, PHEROMONE_MAX);
    float rad = p->yaw * 3.14159f / 180.0f;
    float org[3] = { p->x + sinf(rad) * 1.6f, p->y + HU(4.6f), p->z + cosf(rad) * 1.6f };
    float inh[3] = { p->vx * 60.0f, 0.0f, p->vz * 60.0f }; /* per-tick velocity -> units/s (64 Hz ~ 60) */
    pg_throw(&g_pheromone_grenades[slot], org, p->yaw, p->pitch, inh, PG_MASS_KG, PG_THROW_IMPULSE);
    g_pheromone_markers[slot].active = 1;
    g_pheromone_markers[slot].x = org[0];
    g_pheromone_markers[slot].z = org[2];
    g_pheromone_markers[slot].expires_at_ms = now_ms + (unsigned int)(PG_MAX_FLIGHT * 1000.0f) + WITNESS_AI_PHEROMONE_MARKER_LIFETIME_MS;
    g_pheromone_owner1[slot] = player_id + 1; /* whose canister it is -- see g_pheromone_owner1 */
    g_pheromone_last_step_ms = g_pheromone_last_step_ms ? g_pheromone_last_step_ms : now_ms;

    printf("[PHEROMONE] player=%d threw canister slot=%d mass=%.2fkg speed=%.1f\n",
           player_id, slot, PG_MASS_KG, pg_launch_speed(PG_MASS_KG, PG_THROW_IMPULSE));
    reflux_dispatch(REFLUX_ACTION_PHEROMONE_THROWN, player_id, slot, 0);
    return 1;
}

/* witness_ai_pheromone_step -- advances every canister, keeps its marker glued to it, and on the
 * tick one comes to rest starts the marker's real lifetime and startles every zombie in detection
 * range (the thud is a stimulus), so they turn and come. */
static void witness_ai_pheromone_step(ServerState *s, unsigned int now_ms) {
    float dt = g_pheromone_last_step_ms ? (float)(now_ms - g_pheromone_last_step_ms) / 1000.0f : 0.0f;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.25f) dt = 0.25f;
    g_pheromone_last_step_ms = now_ms;
    for (int i = 0; i < PHEROMONE_MAX; i++) {
        PgGrenade *g = &g_pheromone_grenades[i];
        if (!g->active) continue;
        if (!g_pheromone_markers[i].active) { g->active = 0; continue; } /* expired or evicted */
        if (pg_step(g, dt, wai_grenade_push, NULL, 0.0f)) {
            g_pheromone_markers[i].expires_at_ms = now_ms + WITNESS_AI_PHEROMONE_MARKER_LIFETIME_MS;
            for (int zi = 0; zi < WITNESS_AI_MAX_ZOMBIES; zi++) {
                WitnessAiZombie *z = &g_zombies[zi];
                if (!z->active) continue;
                PlayerState *zp = &s->players[z->player_id];
                if (zp->state == STATE_DEAD) continue;
                float dx = g->pos[0] - zp->x, dz = g->pos[2] - zp->z;
                if (dx * dx + dz * dz <= WITNESS_AI_PHEROMONE_DETECTION_RADIUS * WITNESS_AI_PHEROMONE_DETECTION_RADIUS)
                    zombie_get_agitated(&z->zstate, now_ms);
            }
            printf("[PHEROMONE] canister %d at rest at (%.1f, %.1f) after %d bounces\n", i, g->pos[0], g->pos[2], g->bounces);
        }
        g_pheromone_markers[i].x = g->pos[0];
        g_pheromone_markers[i].z = g->pos[2];
    }
}

int witness_ai_pheromone_view(int i, WitnessAiPheromoneView *out) {
    if (g_puppets_on) { if (i < 0 || i >= PHEROMONE_MAX || !out || !g_puppet_scent_on[i]) return 0; *out = g_puppet_scent[i]; return 1; }
    if (i < 0 || i >= PHEROMONE_MAX || !out || !g_pheromone_markers[i].active) return 0;
    const PgGrenade *g = &g_pheromone_grenades[i];
    if (!g->active) return 0;
    out->x = g->pos[0]; out->y = g->pos[1]; out->z = g->pos[2];
    out->spin = g->spin;
    out->landed = g->landed;
    out->age_s = g->age;
    out->trail_n = g->trail_n;
    for (int k = 0; k < g->trail_n; k++) { /* oldest first */
        const float *t = g->trail[(g->trail_head - g->trail_n + k + PG_TRAIL * 2) % PG_TRAIL];
        out->trail[k][0] = t[0]; out->trail[k][1] = t[1]; out->trail[k][2] = t[2];
    }
    out->detect_radius = WITNESS_AI_PHEROMONE_DETECTION_RADIUS;
    return 1;
}

unsigned int witness_ai_pheromone_cooldown_ms(int player_id, unsigned int now_ms) {
    if (g_puppets_on) return g_puppet_scent_ms;
    if (player_id < 0 || player_id >= MAX_CLIENTS) return 0;
    return now_ms < g_pheromone_next_throw_ms[player_id] ? g_pheromone_next_throw_ms[player_id] - now_ms : 0;
}

static ZombieProfile wai_zombie_profile_of(const WitnessAiZombie *z);
int witness_ai_zombie_strain(int player_id) {
    if (g_puppets_on) { const WitnessAiPuppet *q = puppet(player_id); return q ? q->strain : 0; }
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && g_zombies[i].player_id == player_id) return g_zombies[i].strain;
    return 0;
}
static void wai_wear_strain(ServerState *s, WitnessAiZombie *z, int strain) {
    z->strain = strain > 0 && strain < g_strain_n ? strain : 0;
    s->players[z->player_id].health = wai_zombie_profile_of(z).max_health;
    s->players[z->player_id].body_scale = z->strain ? (float)g_strains[z->strain].size_pct / 100.0f : 0.0f;
}
void witness_ai_set_zombie_strain(ServerState *s, int player_id, int strain) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && g_zombies[i].player_id == player_id) wai_wear_strain(s, &g_zombies[i], strain);
}
int witness_ai_spawn_zombie(ServerState *s, float x, float y, float z, unsigned int now_ms) {
    if (!s) return -1;

    WitnessAiZombie *zc = NULL;
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (!g_zombies[i].active) { zc = &g_zombies[i]; break; }
    }
    if (!zc) return -1;

    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;

    init_bot_player(s, slot, x, y, z);
    zc->active = 1;
    zc->player_id = slot;
    zc->last_attack_ms = 0;
    zc->last_tick_ms = 0; zc->lock_until_ms = 0; zc->wander_until_ms = 0; zc->wander_yaw = 0.0f; zc->wander_pause = 0;
    zc->harvested_reported = 0;
    zc->target_dist = 1.0e9f;   /* no target yet -- must not read as "the target is right here" to
                                   the movement pass's own breach-vs-route test */
    zc->pher_owner_pid1 = 0;
    zc->pher_grace_until_ms = 0;
    zc->owner = 0;
    zc->held_until_ms = 0;
    zc->prey_pid1 = zc->grudge_pid1 = 0;   /* 2026-12-22: a new body kept the last one's prey -- often its own reused slot, and
                                              it bit itself to death ("zombie 10 bit 10") */
    zc->look_ms = 0; zc->sees = 0; zc->person_ms = now_ms + (unsigned int)(slot % 7) * 230u;
    witness_ai_person((unsigned int)(slot + 1) * 40503u ^ now_ms, 0, &zc->who);
    zc->prey_until_ms = zc->grudge_until_ms = zc->last_prey_bite_ms = 0;
    zombie_state_init(&zc->zstate, now_ms);
    /* A real body, not one monster: class and level rolled from the slot and the clock, weighted
       by whether it is night, and its health read straight off that profile -- which is what makes
       the bioslurry and the DNA downstream of this mean something. */
    {
        int night = (day_night_clock_phase(&s->story_clock) == DNC_NIGHT) ? 1 : 0;
        ZombieProfile prof;
        zombie_taxonomy_roll(&prof, (uint32_t)(slot + 1) * 2654435761u ^ (uint32_t)now_ms, night);
        zc->cls = prof.cls;
        zc->level = prof.level;
        zc->climb_ms = 0; zc->climb_y = y; zc->at_ms = zc->other_ms = zc->best_ms = 0;
        int strain = g_strain_roll ? g_strain_roll((unsigned int)(slot + 1) * 40503u ^ now_ms * 2654435761u) : 0;
        wai_wear_strain(s, zc, strain);
    }
    /* not every zombie starts equally hungry -- desynchronises the wander->scent turn */
    zc->zstate.hunger = (float)((((unsigned int)slot * 2654435761u) ^ now_ms) % 40u) / 100.0f;
    reflux_dispatch(REFLUX_ACTION_ZOMBIE_SPAWNED, slot, 0, 0);
    return slot;
}

unsigned int witness_ai_zombie_grace_ms(int player_id, unsigned int now_ms) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && g_zombies[i].player_id == player_id)
            return g_zombies[i].pher_grace_until_ms > now_ms ? g_zombies[i].pher_grace_until_ms - now_ms : 0u;
    return 0u;
}

float witness_ai_zombie_aggression(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && g_zombies[i].player_id == player_id) return g_zombies[i].zstate.aggression;
    return -1.0f;
}

int witness_ai_zombie_after_hero(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) if (g_zombies[i].active && g_zombies[i].player_id == player_id) return g_zombies[i].lock_until_ms != 0 && (int)(g_zombies[i].lock_until_ms - g_zombies[i].last_tick_ms) > 0;
    return 0;
}
float witness_ai_zombie_hunger(int player_id) {
    if (g_puppets_on) { const WitnessAiPuppet *q = puppet(player_id); return q && q->role1 == WITNESS_AI_ROLE_ZOMBIE + 1 ? q->hunger : -1.0f; }
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && g_zombies[i].player_id == player_id) return g_zombies[i].zstate.hunger;
    return -1.0f;
}

int witness_ai_spawn_giant_bug(ServerState *s, float x, float y, float z, unsigned int now_ms) {
    if (!s) return -1;

    WitnessAiGiantBug *bc = NULL;
    for (int i = 0; i < WITNESS_AI_MAX_GIANT_BUGS; i++) {
        if (!g_giant_bugs[i].active) { bc = &g_giant_bugs[i]; break; }
    }
    if (!bc) return -1;

    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;

    init_bot_player(s, slot, x, y, z);
    bc->active = 1;
    bc->player_id = slot;
    bc->last_health = 100; /* matches init_bot_player's own real health baseline */
    bc->last_attack_ms = 0;
    giant_bug_state_init(&bc->bstate, now_ms);
    return slot;
}

/* "men are the custodians of the keys for the giant zombie feral ai bugs" -- founder real-time,
 * 2026-09-22. Real, honest, bounded scope: a giant bug's own tick loop below only lets it hunt/
 * eat while at least one live The Men NPC is present to hold the key -- with none active, a
 * spawned bug just sits DORMANT-equivalent (hunger still drifts, but attack/eat never fires).
 * The TRAPX Rogue Swarm Doctrine reference is real, named, and deliberately NOT modeled further
 * here -- that's GTA7's own separate faction-doctrine system, not something to guess at without
 * checking that repo first; a real, separate follow-up. */
int witness_ai_bug_command_authorized(void) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (g_citizens[i].active && g_citizens[i].brain.archetype == NPC_ARCHETYPE_THE_MEN) return 1;
    }
    return 0;
}

float witness_ai_bug_strength(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_GIANT_BUGS; i++) {
        if (g_giant_bugs[i].active && g_giant_bugs[i].player_id == player_id) return g_giant_bugs[i].bstate.strength;
    }
    return -1.0f;
}

float witness_ai_bug_speed(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_GIANT_BUGS; i++) {
        if (g_giant_bugs[i].active && g_giant_bugs[i].player_id == player_id) return g_giant_bugs[i].bstate.speed;
    }
    return -1.0f;
}

int witness_ai_citizen_zone(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (g_citizens[i].active && g_citizens[i].player_id == player_id) {
            return g_sim.n[g_citizens[i].npc_index].zone;
        }
    }
    return -1;
}

void witness_ai_sync_zones(ServerState *s, const CustomLevelData *level) {
    if (!s || !level) return;
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        WitnessAiCitizen *c = &g_citizens[i];
        if (!c->active) continue;
        PlayerState *cp = &s->players[c->player_id];
        int zt = level_boxes_zone_for_position(level, cp->x, cp->y, cp->z);
        if (zt >= 0) g_sim.n[c->npc_index].zone = zt; /* -1 (no authored zone here) keeps the last zone */
    }
}

void witness_ai_force_zombie_mood(int player_id, int mood) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (g_zombies[i].active && g_zombies[i].player_id == player_id) {
            g_zombies[i].zstate.mood = (ZombieMood)mood;
            return;
        }
    }
}

int witness_ai_citizen_state(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (g_citizens[i].active && g_citizens[i].player_id == player_id) {
            return g_sim.n[g_citizens[i].npc_index].state;
        }
    }
    return -1;
}

int witness_ai_citizen_vigilance(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (g_citizens[i].active && g_citizens[i].player_id == player_id) {
            return g_sim.n[g_citizens[i].npc_index].vigilance;
        }
    }
    return -1;
}

/* --- the birds: BIG_O's avian coalition as live flyers (see witness_ai.h) --- */
int witness_ai_bird_count(void) {
    int n = 0;
    for (int i = 0; i < WITNESS_AI_MAX_BIRDS; i++) if (g_birds[i].active) n++;
    return n;
}

int witness_ai_spawn_bird(ServerState *s, float x, float y, float z, unsigned int now_ms) {
    if (!s) return -1;
    WitnessAiBird *b = NULL;
    for (int i = 0; i < WITNESS_AI_MAX_BIRDS; i++) if (!g_birds[i].active) { b = &g_birds[i]; break; }
    if (!b) return -1;
    int slot = find_free_player_slot(s);
    if (slot < 0) return -1;
    init_bot_player(s, slot, x, y, z);
    s->players[slot].health = 5;
    b->active = 1;
    b->player_id = slot;
    avian_state_init(&b->astate, now_ms);
    b->angle = (float)(slot * 1.7f);
    b->radius = 38.0f + (float)((slot * 7) % 5) * 9.0f;
    b->speed = 0.22f + 0.05f * (float)(slot % 3);
    b->alt = 26.0f + (float)((slot * 5) % 4) * 6.0f;
    return slot;
}

static void witness_ai_birds_tick(ServerState *s, unsigned int now_ms) {
    static unsigned int last_ms;
    float dt = (last_ms == 0 || now_ms < last_ms) ? 0.0f : (float)(now_ms - last_ms) * 0.001f;
    if (dt > 0.25f) dt = 0.25f;
    last_ms = now_ms;
    PlayerState *hero = &s->players[0];
    if (!hero->active) return;

    int signaling = 0;
    for (int i = 0; i < WITNESS_AI_MAX_BIRDS; i++)
        if (g_birds[i].active && (g_birds[i].astate.mood == AVIAN_MOOD_SIGNALING || g_birds[i].astate.mood == AVIAN_MOOD_MOBBING)) signaling++;

    for (int i = 0; i < WITNESS_AI_MAX_BIRDS; i++) {
        WitnessAiBird *b = &g_birds[i];
        if (!b->active) continue;
        PlayerState *bp = &s->players[b->player_id];

        /* Observing the observer: BIG_O/core/avian_live.h's full 3-channel coalition, now ported
           in full (founder real-time 2026-10-08: "bring in all the features we dont have"). A
           bird never needs its own line of sight to the player -- it only needs to see (1) a
           zombie go loud [witness_live_zombie_is_witnessable_event's own HUNTING/FRENZIED gate],
           (2) a citizen's own effective vigilance spike [BIGO_AVIAN_OBSERVED_VIGILANCE_THRESHOLD
           =60], or (3) a human witness_state already escalate into {SILENCING, ENGAGE} -- channel
           3 was the one real gap left when this inline port only had channels 1/2; closed here
           with the same 90-unit radius the other two already use. Deliberately NOT BIG_O's own
           literal BIGO_AVIAN_WITNESS_ESCALATION_MIN=WS_COMPROMISED threshold -- see the
           REFLUX_ACTION_WITNESS_ESCALATED dispatch site below for why that exact value is
           unreachable on this call site, in BIG_O's own original logic too. No new struct/header
           needed since g_sim.n[].state is already this file's own real witness-state storage. */
        int alert = 0;
        for (int zi = 0; zi < WITNESS_AI_MAX_ZOMBIES && !alert; zi++) {
            if (!g_zombies[zi].active) continue;
            if (g_zombies[zi].zstate.mood < ZOMBIE_MOOD_HUNTING) continue;
            PlayerState *zp = &s->players[g_zombies[zi].player_id];
            float dx = zp->x - bp->x, dz = zp->z - bp->z;
            if (dx * dx + dz * dz < 90.0f * 90.0f) alert = 1;
        }
        for (int ci = 0; ci < WITNESS_AI_MAX_CITIZENS && !alert; ci++) {
            if (!g_citizens[ci].active) continue;
            if (npc_brain_effective_vigilance(&g_citizens[ci].brain) < 60) continue;
            PlayerState *cp = &s->players[g_citizens[ci].player_id];
            float dx = cp->x - bp->x, dz = cp->z - bp->z;
            if (dx * dx + dz * dz < 90.0f * 90.0f) alert = 1;
        }
        for (int ci = 0; ci < WITNESS_AI_MAX_CITIZENS && !alert; ci++) {
            if (!g_citizens[ci].active) continue;
            int wstate = g_sim.n[g_citizens[ci].npc_index].state;
            if (wstate != WS_SILENCING && wstate != WS_ENGAGE) continue;
            PlayerState *cp = &s->players[g_citizens[ci].player_id];
            float dx = cp->x - bp->x, dz = cp->z - bp->z;
            if (dx * dx + dz * dz < 90.0f * 90.0f) alert = 1;
        }
        if (alert) avian_get_alerted(&b->astate, now_ms);
        avian_tick(&b->astate, now_ms, signaling);

        /* A signaling flock's beacon pulls dormant/agitated zombies toward the human. */
        if (avian_beacon_strength(&b->astate) > 0.4f) {
            for (int zi = 0; zi < WITNESS_AI_MAX_ZOMBIES; zi++) {
                if (!g_zombies[zi].active || g_zombies[zi].zstate.mood >= ZOMBIE_MOOD_HUNTING) continue;
                zombie_get_agitated(&g_zombies[zi].zstate, now_ms);
            }
        }

        int mobbing = (b->astate.mood == AVIAN_MOOD_MOBBING);
        float rad = mobbing ? 10.0f : b->radius;
        float alt = mobbing ? 9.0f : b->alt;
        b->angle += b->speed * (mobbing ? 2.2f : 1.0f) * dt;
        float tx = hero->x + sinf(b->angle) * rad, tz = hero->z + cosf(b->angle) * rad;
        float ty = hero->y + alt + sinf(b->angle * 3.0f) * 2.0f;
        /* ease toward the orbit slot rather than snapping when the flock re-forms */
        float k = 1.0f - expf(-3.0f * dt);
        bp->x += (tx - bp->x) * k; bp->y += (ty - bp->y) * k; bp->z += (tz - bp->z) * k;
        bp->vx = bp->vy = bp->vz = 0.0f;
        bp->in_fwd = 0.0f;
        bp->yaw = (b->angle * 57.29578f) + 90.0f;
        bp->state = STATE_ALIVE;
        bp->health = 5;
    }
}

/* Wall awareness -- founder real-time, 2026-10-02: "make sure they dont run into the buildings
 * constantly make the citizens at least aware of the walls." Every mover in this file used to set
 * a bare straight-line yaw toward its goal (hero, away-from-zombie, a target citizen) and rely on
 * resolve_collision to stop it, so a citizen fleeing "away" from a zombie just pressed into the
 * nearest building face forever. wai_avoid_walls is a feeler (whisker) steer run as the LAST pass
 * of every tick: it probes the level's real collision boxes (map_geo, the same list the player's
 * own movement collides against, so brick-fracture holes open real doorways for the AI too) along
 * the intended heading, and if the way ahead is blocked picks the nearest-to-intended heading that
 * is clear, sticking to one side per mover so it slides along a wall instead of dithering. Fully
 * boxed in => stands still rather than grinding. Axis-aligned boxes only, same as the level data. */
static float wai_norm_yaw(float y) { while (y > 180.0f) y -= 360.0f; while (y < -180.0f) y += 360.0f; return y; }

static int wai_point_blocked(float x, float y, float z) {
    float feet = y, head = y + WAI_PLAYER_HEIGHT;
    const WaiBox *mg; int mc = wai_map(&mg);
    for (int i = 1; i < mc; i++) {
        const WaiBox *b = &mg[i];
        /* across first: in a city that turns away nearly every box, and this runs hundreds of times a frame */
        if (fabsf(x - b->x) >= b->w * 0.5f + WAI_BODY_R || fabsf(z - b->z) >= b->d * 0.5f + WAI_BODY_R) continue;
        if (b->w <= 0.0f || b->h <= 0.0f || b->d <= 0.0f) continue;
        if (b->y + b->h * 0.5f < feet + 1.2f) continue;  /* floor / step: walkable */
        if (b->y - b->h * 0.5f > head) continue;          /* overhead */
        return 1;
    }
    return 0;
}

/* where the part of a line still inside every slab so far (t0..t1) meets the next one; 0 when nothing is left */
static int wai_slab(float a, float d, float c, float half, float *t0, float *t1) {
    if (fabsf(d) < 1e-6f) return fabsf(a - c) < half;
    float u = (c - half - a) / d, v = (c + half - a) / d;
    if (u > v) { float w = u; u = v; v = w; }
    if (u > *t0) *t0 = u;
    if (v < *t1) *t1 = v;
    return *t0 < *t1;
}

/* a clear line from eye to eye: no box across it, however thin (it was sampled every 3 units and saw through roofs) */
static int wai_line_clear(float x0, float y0, float z0, float x1, float y1, float z1) {
    const WaiBox *mg; int mc = wai_map(&mg);
    float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
    for (int i = 1; i < mc; i++) {
        const WaiBox *b = &mg[i];
        if (b->w <= 0.0f || b->h <= 0.0f || b->d <= 0.0f) continue;
        float a = 0.01f, e = 0.99f;   /* not the very ends: an eye may touch what it leans on */
        if (wai_slab(x0, dx, b->x, b->w * 0.5f, &a, &e) && wai_slab(z0, dz, b->z, b->d * 0.5f, &a, &e) &&
            wai_slab(y0, dy, b->y, b->h * 0.5f, &a, &e)) return 0;
    }
    return 1;
}
static WitnessSolidFn g_solid_hook = NULL;
void witness_ai_set_solid_hook(WitnessSolidFn fn) { g_solid_hook = fn; }
/* what somebody sees of the hero: his chest; crouched, less; behind cover what is left of him (cover.c). Can he be seen from there? */
static void wai_hero_mark(const PlayerState *h, float at[3]) {
    int c = h->cover.on != 0;
    at[0] = h->x + (c ? h->cover.mark[0] : 0.0f); at[1] = h->y + (c ? h->cover.mark[1] : h->crouching && h->on_ground && !h->in_vehicle ? HUMANOID_LOW : HUMANOID_CHEST); at[2] = h->z + (c ? h->cover.mark[2] : 0.0f);
}
/* How high his eyes are over his feet, and his gun. One of The Men who comes up from behind something low pulls himself up on it: it may be taller than
 * he is (cover.c calls up to five units low), and he shoots over the top of it */
static float wai_over(const PlayerState *p) {      /* what he has to look over, over his feet; 0: nothing */
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) { const WitnessAiCitizen *c = &g_citizens[i];
        if (c->active && c->player_id == p->id) return !c->dead_ms && c->hide == 3 && c->hide_at[5] == 0.0f ? c->hide_at[2] - p->y : 0.0f; }
    return 0.0f;
}
float witness_ai_eye_up(const PlayerState *p) { float t = wai_over(p) + 1.0f; return p->crouching ? HU(4.6f) : t > HUMANOID_EYES ? t : HUMANOID_EYES; }
float witness_ai_gun_up(const PlayerState *p) { return p->crouching ? HUMANOID_GUN_LOW : HUMANOID_GUN + witness_ai_eye_up(p) - HUMANOID_EYES; }
static int wai_sees_hero(const PlayerState *from, const PlayerState *h) {
    float m[3], t = 0.98f, n[3]; wai_hero_mark(h, m);
    float eye = from->y + witness_ai_eye_up(from);
    if (!wai_line_clear(from->x, eye, from->z, m[0], m[1], m[2])) return 0;
    if (!g_solid_hook || h->in_vehicle) return 1;
    const float o[3] = { from->x, eye, from->z }, d[3] = { m[0] - o[0], m[1] - o[1], m[2] - o[2] };
    return !g_solid_hook(o, d, &t, n);
}
static WitnessGuardFn g_guard_hook = NULL;
void witness_ai_set_guard_hook(WitnessGuardFn fn) { g_guard_hook = fn; }
int witness_ai_guard_keeps(ServerState *s, int by, int damage, unsigned int now_ms) { return g_guard_hook && g_guard_hook(s, by, damage, now_ms); }

/* A swordsman who has got to you: 1 while it is swords. He keeps a blade's length off and goes round you; he winds up where you
 * can see it, and sometimes holds it there; when you wind up he needs a moment to read the side of it, and is not always right.
 * His hands are the same as yours (sword.h): this only says which side, and when to press and let go. */
static int wai_man_blade(ServerState *s, WitnessAiCitizen *man, PlayerState *mp, unsigned int now_ms) {
    const PlayerState *h = &s->players[0];
    const SwordState *hw = &h->sword;
    SwordState *w = &mp->sword;
    float dx = h->x - mp->x, dz = h->z - mp->z, d = sqrtf(dx * dx + dz * dz);
    mp->in_shoot = mp->in_ability2 = 0;
    if (h->in_vehicle || d > 11.0f || fabsf(h->y - mp->y) > 4.5f || h->scene_id != mp->scene_id ||
        !wai_sees_hero(mp, h)) { mp->pitch = 0; return 0; }
    w->npc = 1; w->pct = (short)g_orders.blade_damage_pct; w->slow = (short)g_orders.blade_wind_pct;
    mp->yaw = atan2f(dx, dz) * (180.0f / 3.14159f);
    mp->pitch = atan2f((h->y + 1.5f) - (mp->y + HU(4.3f)), d > 1.0f ? d : 1.0f) * (180.0f / 3.14159f);
    mp->in_fwd = d > 5.2f ? (d > 7.0f ? 0.85f : 0.5f) : d < 4.3f ? -0.5f : 0.0f;      /* far enough off that you see his hands */
    mp->in_strafe = d < 6.2f ? (((now_ms / 1700u + (unsigned)man->player_id) & 1u) ? 0.28f : -0.28f) : 0.0f;
    if (w->phase == SWORD_REEL || w->phase == SWORD_CUT) { mp->in_strafe = 0; if (w->phase == SWORD_REEL) mp->in_fwd = -0.2f; }

    /* yours: read it, or not */
    int coming = h->current_weapon == WPN_KATANA && d < 7.0f && (hw->phase == SWORD_WIND || hw->phase == SWORD_READY || hw->phase == SWORD_CUT);
    int key = hw->cuts + (hw->phase == SWORD_CUT ? 0 : 1);
    if (coming && key != man->blade_key) { man->blade_key = key; man->read_ms = now_ms + (unsigned)g_orders.blade_react_ms; }
    if (man->read_ms && now_ms >= man->read_ms) {
        man->read_ms = 0;
        if (coming) {
            int right = hw->side == SWORD_LEFT ? SWORD_RIGHT : hw->side == SWORD_RIGHT ? SWORD_LEFT : hw->side;
            int roll = (int)(zrand() % 100u);
            man->blade_guard = roll < g_orders.blade_read_pct ? right + 1 : roll < g_orders.blade_read_pct + 18 ? (int)(zrand() % 4u) + 1 : 0;
            man->keep_ms = now_ms + 900u;
        }
    }
    if (man->blade_guard && (now_ms >= man->keep_ms || (!coming && w->phase == SWORD_GUARD && w->t > 8))) man->blade_guard = 0;
    if (man->blade_guard && w->phase != SWORD_WIND && w->phase != SWORD_READY) {
        w->want = (unsigned char)man->blade_guard; mp->in_ability2 = 1; mp->in_strafe = 0;
        return 1;
    }
    /* his */
    if (w->phase == SWORD_WIND || w->phase == SWORD_READY) {
        mp->in_shoot = w->phase == SWORD_WIND || now_ms < man->up_ms || (d > 5.8f && now_ms < man->up_ms + 1200u);
        if (!mp->in_shoot) man->cut_ms = now_ms + (unsigned)g_orders.blade_rest_ms(g_orders.blade_level, (int)(zrand() % 100u));
        else if (d > 4.2f) mp->in_fwd = 0.45f;                                  /* he steps in with it */
    } else if (w->phase == SWORD_REST && d < 5.7f && now_ms >= man->cut_ms) {
        w->want = (unsigned char)(g_orders.blade_side((int)(zrand() % 100u)) + 1);
        man->up_ms = now_ms + 300u * (unsigned)g_orders.blade_wind_pct / 100u + (unsigned)g_orders.blade_hold_ms(g_orders.blade_level, (int)(zrand() % 100u));
        mp->in_shoot = 1;
    }
    return 1;
}
int witness_ai_men_watching(const ServerState *s) {
    int n = 0;
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) if (g_citizens[i].active && !g_citizens[i].dead_ms && g_citizens[i].eyes_ms && g_citizens[i].brain.archetype == NPC_ARCHETYPE_THE_MEN && s->players[g_citizens[i].player_id].state != STATE_DEAD) n++;
    return g_orders_on && g_orders.hunt ? n : 0;
}
static void wai_man_line(int pid, float x0, float y0, float z0, float x1, float y1, float z1, int hit) {
    WitnessManShot *sh = &g_shots[g_shot_head]; g_shot_head = (g_shot_head + 1) % WAI_SHOTS; if (g_shot_n < WAI_SHOTS) g_shot_n++;
    sh->x0 = x0; sh->y0 = y0; sh->z0 = z0; sh->x1 = x1; sh->y1 = y1; sh->z1 = z1; sh->hit = hit; sh->player_id = pid;
}
void witness_ai_man_shot_by_host(int pid, float x0, float y0, float z0, float x1, float y1, float z1, int hit) { wai_man_line(pid, x0, y0, z0, x1, y1, z1, hit); }
/* One shot at the hero, by the odds */
static void wai_man_fires(ServerState *s, WitnessAiCitizen *man, PlayerState *mp, unsigned int now_ms) {
    PlayerState *h = &s->players[0]; float dx = h->x - mp->x, dz = h->z - mp->z, d = sqrtf(dx * dx + dz * dz); const WitnessManOrder *o = man->order.what ? &man->order : NULL;
    man->shot_ms = now_ms;
    float v2 = h->vx * h->vx + h->vz * h->vz;
    float pct = o ? (float)o->hit_pct * (o->whole > 0.0f ? 1.0f : 1.0f - 0.5f * d / g_orders.range_m) : (float)g_orders.hit_pct * (1.0f - 0.5f * d / g_orders.range_m);
    if (v2 > 0.15f * 0.15f || h->in_vehicle) pct *= 0.6f;      /* a moving mark */
    if (h->cover.on == COVER_HELD) pct *= (float)h->cover.hit_pct * 0.01f;      /* not much of one */
    else if (h->cover.running) pct *= (float)h->cover.run_hit_pct * 0.01f;      /* head down */
    float mk[3]; wai_hero_mark(h, mk);
    int hit = (float)(zrand() % 100u) < pct, dmg = o ? o->damage : g_orders.damage;
    if (o && o->whole > 0.0f && d > o->whole) dmg = d >= o->range ? 0 : (int)((float)dmg * (o->range - d) / (o->range - o->whole) + 0.5f);
    if (dmg <= 0) hit = 0;
    float il = d > 0.1f ? 1.0f / d : 0.0f, x0 = mp->x + dx * il, y0 = mp->y + witness_ai_gun_up(mp), z0 = mp->z + dz * il;
    for (int k = o && o->whole > 0.0f ? 4 : 0; k >= 0; k--) {      /* a shotgun: a handful of lines, one of them the one that counts */
        float miss = hit && !k ? 0.0f : 2.0f + (float)(zrand() % 300u) * 0.01f; if (k & 1) miss = -miss;
        wai_man_line(man->player_id, x0, y0, z0, mk[0] - dz * il * miss, mk[1] - 0.2f + fabsf(miss) * 0.3f, mk[2] + dx * il * miss, hit && !k);
    }
    mp->recoil_anim = 1.0f;
    if (hit) witness_ai_hero_melee_hit(s, h, dmg, dx, dz, now_ms);
}
/* One at what the hero went behind */
static void wai_man_pins(ServerState *s, WitnessAiCitizen *man, PlayerState *mp, unsigned int now_ms) {
    PlayerState *h = &s->players[0]; float dx = h->x - mp->x, dz = h->z - mp->z, d = sqrtf(dx * dx + dz * dz); if (d < 1.0f) return;
    man->shot_ms = now_ms; WitnessManShot *sh = &g_shots[g_shot_head]; g_shot_head = (g_shot_head + 1) % WAI_SHOTS; if (g_shot_n < WAI_SHOTS) g_shot_n++;
    float il = 1.0f / d, off = (float)(zrand() % 500u) * 0.01f - 2.5f, k = (d - 1.1f - (zrand() % 3u ? 0.0f : -9.0f)) * il;      /* most into the front of it, some just over */
    sh->x0 = mp->x + dx * il; sh->y0 = mp->y + witness_ai_gun_up(mp); sh->z0 = mp->z + dz * il; sh->hit = 0; sh->player_id = man->player_id;
    sh->x1 = mp->x + dx * k - dz * il * off; sh->z1 = mp->z + dz * k + dx * il * off; sh->y1 = (h->cover.kind == 1 ? h->cover.top : h->y + HUMANOID_TALL) + (k > 1.0f ? 0.5f : -0.2f - (float)(zrand() % 160u) * 0.01f);
    mp->recoil_anim = 1.0f;
}
/* The next round of a burst, when it is time for one: at the hero, or at the place he was told. 1: that was the last of this one */
static int wai_man_burst(ServerState *s, WitnessAiCitizen *man, PlayerState *mp, unsigned int now_ms) {
    const WitnessManOrder *o = &man->order;
    if (o->hold && man->burst <= 0) return 0;
    if (man->burst <= 0) { if ((int)(now_ms - man->burst_ms) < 0) return 0; man->burst = o->rounds > 0 ? o->rounds : 1; }
    if ((int)(now_ms - man->shot_ms) < o->gap_ms) return 0;
    if (o->what == MAN_PIN) {
        float dx = o->x - mp->x, dz = o->z - mp->z, d = sqrtf(dx * dx + dz * dz), il = d > 0.1f ? 1.0f / d : 0.0f, off = (float)(zrand() % 500u) * 0.01f - 2.5f, up = (float)(zrand() % 260u) * 0.01f - 1.2f;
        man->shot_ms = now_ms; mp->recoil_anim = 1.0f;
        wai_man_line(man->player_id, mp->x + dx * il, mp->y + witness_ai_gun_up(mp), mp->z + dz * il, o->x - dz * il * off, o->y + up, o->z + dx * il * off, 0);
    } else wai_man_fires(s, man, mp, now_ms);
    if (--man->burst > 0) return 0;
    man->burst_ms = now_ms + (unsigned)o->rest_ms + zrand() % 260u; man->bursts++;
    return 1;
}
/* Behind something (WitnessHide): he runs to it, kneels or keeps his back to it, comes up or steps out, shoots, and goes back. 1: his feet and his hands
 * are busy with that. It ends when you come round it, when it is not there any more, and when you were not where he looked for you */
static const WitnessHide *g_hide = NULL;
void witness_ai_set_hide(const WitnessHide *h) { g_hide = h; }
int witness_ai_man_hides(int pid) { for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) if (g_citizens[i].active && g_citizens[i].player_id == pid) return g_citizens[i].dead_ms ? 0 : g_citizens[i].hide; return 0; }
static void wai_man_unhides(WitnessAiCitizen *man, PlayerState *mp, unsigned int look_ms) { man->hide = 0; man->hide_look_ms = look_ms; mp->crouching = 0; }
static int wai_man_hide(ServerState *s, WitnessAiCitizen *man, PlayerState *mp, float d, unsigned int now_ms) {
    PlayerState *h = &s->players[0]; float *at = man->hide_at, dx = h->x - mp->x, dz = h->z - mp->z; int low = at[5] == 0.0f;
    if (!man->hide) {
        if (!g_hide || !g_hide->find || man->blade || !man->eyes_ms || d < g_hide->near_ || d > g_orders.range_m || !mp->on_ground || (int)(now_ms - man->hide_look_ms) < 0 || (man->order.what != MAN_HIDE && (int)((unsigned)man->player_id * 37u % 100u) >= g_hide->pct)) return 0;
        man->hide_look_ms = now_ms + (unsigned)g_hide->again_ms + zrand() % 400u;
        if (!g_hide->find(mp, h->x, h->z, g_hide->reach, at)) return 0;
        for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) { const WitnessAiCitizen *o = &g_citizens[i]; if (o != man && o->active && o->hide && !o->dead_ms && fabsf(o->hide_at[0] - at[0]) + fabsf(o->hide_at[1] - at[1]) < g_hide->apart) return 0; }
        man->hide = 1; man->hide_ms = now_ms + (unsigned)g_hide->run_ms; man->hide_none = 0; low = at[5] == 0.0f; man->hide_via = fabsf(at[6] - mp->x) + fabsf(at[7] - mp->z) > 2.0f;
    }
    float ux = h->x - at[0], uz = h->z - at[1], ul = sqrtf(ux * ux + uz * uz), sx = at[0] - mp->x, sz = at[1] - mp->z, sl = sqrtf(sx * sx + sz * sz);
    if (h->state == STATE_DEAD || h->scene_id != mp->scene_id || ul < g_hide->near_ * 0.6f || ul > g_orders.range_m * 1.3f || at[3] * ux + at[4] * uz > -0.15f * ul) { wai_man_unhides(man, mp, now_ms + 500u); return 0; }
    mp->in_strafe = 0.0f; mp->in_shoot = 0; man->search_ms = 0; man->pin_ms = 0;
    if (man->hide == 1) {
        mp->crouching = 0;
        if (man->hide_via) { float vx = at[6] - mp->x, vz = at[7] - mp->z, vl = sqrtf(vx * vx + vz * vz); if (vl < 1.6f) man->hide_via = 0; else { sx = vx; sz = vz; sl = vl + 4.0f; } }
        if (sl < 1.0f) { man->hide = 2; man->hide_hp = mp->health + mp->shield; man->hide_ms = now_ms + (unsigned)g_hide->down_ms((int)(zrand() % 60u)); }
        else if ((int)(now_ms - man->hide_ms) > 0) { wai_man_unhides(man, mp, now_ms + 2500u); return 0; }
        else { mp->yaw = atan2f(sx, sz) * (180.0f / 3.14159f); mp->in_fwd = sl > 3.0f ? 1.0f : 0.55f; return 1; }
    }
    int hp = mp->health + mp->shield, hurt = hp < man->hide_hp; man->hide_hp = hp;
    mp->yaw = atan2f(dx, dz) * (180.0f / 3.14159f); mp->in_fwd = 0.0f;
    if (man->hide == 2) {
        mp->crouching = low;
        if (low && now_ms >= man->look_ms) {      /* down on his knee and he sees you: then you see him. It is no use any more */
            man->look_ms = now_ms + 250u; if (wai_sees_hero(mp, h) && h->cover.on == 0) { wai_man_unhides(man, mp, now_ms + 200u); return 0; }
        }
        if (hurt && (int)(man->hide_ms - now_ms) < g_hide->hurt_ms) man->hide_ms = now_ms + (unsigned)g_hide->hurt_ms;
        if (man->order.what == MAN_HIDE || man->order.hold) { if ((int)(man->hide_ms - now_ms) < 250) man->hide_ms = now_ms + 250u; }      /* he was told to stay down */
        if ((int)(now_ms - man->hide_ms) >= 0) { man->hide = 3; man->hide_ms = now_ms; man->hide_shots = man->order.what ? 1 + (int)(zrand() % 2u) : g_hide->shots((int)(zrand() % 100u)); man->eyes_ms = 0; }
    }
    float ox = 0, oz = 0; if (man->hide == 3 && !low) { ox = at[4] * at[5]; oz = -at[3] * at[5]; }      /* a step to the side, and back */
    float gx = at[0] + ox - mp->x, gz = at[1] + oz - mp->z, gl = sqrtf(gx * gx + gz * gz), v = 0.26f; if (gl > 4.5f) { wai_man_unhides(man, mp, now_ms + 800u); return 0; }      /* thrown out of it */
    if (gl > 0.05f) { if (gl < v) v = gl; mp->x += gx / gl * v; mp->z += gz / gl * v; mp->vx = mp->vz = 0.0f; }
    if (man->hide != 3) return 1;
    mp->crouching = 0;
    int see = wai_sees_hero(mp, h);
    if (see && !man->eyes_ms) man->eyes_ms = now_ms ? now_ms : 1u;
    if (!see) man->eyes_ms = 0;
    int spent = 0;
    if (man->order.what) { if (man->eyes_ms && gl < 0.8f && (int)(now_ms - man->eyes_ms) >= g_hide->react_ms) { man->hide_none = 0; man->hide_ms = now_ms; if (wai_man_burst(s, man, mp, now_ms)) { spent = --man->hide_shots <= 0; } } }
    else if (man->eyes_ms && gl < 0.8f && (int)(now_ms - man->eyes_ms) >= g_hide->react_ms && (int)(now_ms - man->shot_ms) >= g_orders.cooldown_ms) { wai_man_fires(s, man, mp, now_ms); man->hide_none = 0; spent = --man->hide_shots <= 0; }
    else if (!see && h->cover.hidden && gl < 0.8f && (int)(now_ms - man->hide_ms) >= g_hide->react_ms && man->hide_shots > 0 && (int)(now_ms - man->shot_ms) >= h->cover.pin_gap_ms) { wai_man_pins(s, man, mp, now_ms); man->hide_shots--; }      /* he knows where you are */
    int waited = (int)(now_ms - man->hide_ms) > 1500 + (gl > 0.8f ? 800 : 0) && !man->eyes_ms; if (waited && ++man->hide_none >= g_hide->blind_ups) { wai_man_unhides(man, mp, now_ms + 4000u); return 0; }
    if (spent || waited || hurt) { man->hide = 2; man->hide_ms = now_ms + (unsigned)g_hide->down_ms((int)(zrand() % 100u)) + (hurt ? (unsigned)g_hide->hurt_ms : 0u); if (!man->eyes_ms && !waited) man->eyes_ms = now_ms ? now_ms : 1u; }
    return 1;
}
static int wai_heading_clear(const PlayerState *p, float yaw_deg, float look);
void witness_ai_man_order(int pid, const WitnessManOrder *o) {
    WitnessAiCitizen *m = NULL; for (int i = 0; i < WITNESS_AI_MAX_CITIZENS && !m; i++) if (g_citizens[i].active && g_citizens[i].player_id == pid) m = &g_citizens[i];
    if (!m) return;
    if (!o) { m->order.what = MAN_FREE; m->burst = 0; return; }
    if (o->what != m->order.what) { m->burst = 0; m->step_ms = 0; if ((int)(m->burst_ms - m->shot_ms) > 4000) m->burst_ms = m->shot_ms; }
    m->order = *o;
}
int witness_ai_man_report(int pid, unsigned int now_ms, WitnessManReport *out) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        const WitnessAiCitizen *m = &g_citizens[i]; if (!m->active || m->player_id != pid || m->brain.archetype != NPC_ARCHETYPE_THE_MEN) continue;
        out->sees = m->eyes_ms ? (int)(now_ms - m->eyes_ms) + 1 : 0; out->hides = m->hide; out->blade = m->blade; out->bursts = m->bursts;
        out->held = g_man_held_ms[pid] && (int)(g_man_held_ms[pid] - now_ms) > 0; out->fighting = m->fight_ms && now_ms - m->fight_ms < 300u;
        return 1;
    }
    return 0;
}
/* What the squad told him. d: how far the hero is. 1: done; 0: he does as he always did (he is on his way there) */
static int wai_man_ordered(ServerState *s, WitnessAiCitizen *man, PlayerState *mp, float d, unsigned int now_ms) {
    const WitnessManOrder *o = &man->order; const PlayerState *h = &s->players[0]; const float DEG = 180.0f / 3.14159f; float hx = h->x - mp->x, hz = h->z - mp->z, ox = o->x - mp->x, oz = o->z - mp->z, ol = sqrtf(ox * ox + oz * oz);
    if (man->hide && o->what != MAN_FIGHT && o->what != MAN_HIDE) wai_man_unhides(man, mp, now_ms + 600u);
    man->search_ms = man->pin_ms = 0; if (!man->hide) mp->crouching = 0;
    mp->pitch = 0.0f;
    switch (o->what) {
    case MAN_FIGHT: {
        if (!man->eyes_ms) return 0;
        if (o->cover && !man->hide && man->burst <= 0 && wai_man_hide(s, man, mp, d, now_ms)) return 1;
        mp->yaw = atan2f(hx, hz) * DEG; mp->pitch = atan2f(h->y + HUMANOID_CHEST - (mp->y + witness_ai_gun_up(mp)), d > 1.0f ? d : 1.0f) * DEG;
        float want = d > o->range * 0.86f ? 0.85f : d < 13.0f ? -0.8f : 0.0f;
        if (o->hold && man->burst <= 0 && (int)(now_ms - man->step_ms) >= 0) { man->step_ms = now_ms + 500u + zrand() % 500u; man->step_side = zrand() % 4u ? man->step_side : -man->step_side; }
        if (!man->step_side) man->step_side = zrand() & 1u ? 1 : -1;
        if ((int)(man->step_ms - now_ms) > 0 && man->burst <= 0) {      /* between two bursts he is not where he was */
            if ((int)(now_ms - man->swap_ms) >= 0) { float mx = mp->x - man->step_x, mz = mp->z - man->step_z; if (man->swap_ms && now_ms - man->swap_ms < 400u && mx * mx + mz * mz < 1.0f) man->step_side = -man->step_side; man->swap_ms = now_ms + 260u; man->step_x = mp->x; man->step_z = mp->z; }
            mp->in_strafe = 0.95f * (float)man->step_side; mp->in_fwd = want;
            return 1;
        }
        mp->in_fwd = want; mp->crouching = o->kneel && d > 26.0f && want == 0.0f;
        if (mp->crouching) { if (!wai_sees_hero(mp, h)) mp->crouching = 0; }
        if ((int)(now_ms - man->eyes_ms) < o->react_ms) return 1;
        if (wai_man_burst(s, man, mp, now_ms)) { man->step_ms = now_ms + 420u + zrand() % 560u; if (zrand() % 3u == 0) man->step_side = -man->step_side; man->swap_ms = 0; }
        return 1; }
    case MAN_PUSH: {
        int see = man->eyes_ms != 0; float was = mp->yaw;
        mp->yaw = see && d < o->range ? atan2f(hx, hz) * DEG : wai_chase_bearing(mp, ox, oz); mp->in_fwd = see && d < 7.0f ? (d < 4.5f ? -0.4f : 0.0f) : o->pace;
        if (see && d < o->range) { mp->pitch = atan2f(h->y + HUMANOID_CHEST - (mp->y + witness_ai_gun_up(mp)), d > 1.0f ? d : 1.0f) * DEG; if ((int)(now_ms - man->eyes_ms) >= o->react_ms) wai_man_burst(s, man, mp, now_ms); if (wai_heading_clear(mp, mp->yaw, 4.0f) == 0) mp->yaw = wai_chase_bearing(mp, ox, oz); }
        if (o->turn > 0.0f) { float off = mp->yaw - was, most = o->turn * 0.016f; while (off > 180.0f) off -= 360.0f; while (off < -180.0f) off += 360.0f; if (fabsf(off) > most) { mp->yaw = was + (off > 0 ? most : -most); if (fabsf(off) > 50.0f) mp->in_fwd = 0.0f; } }
        return 1; }
    case MAN_GO:
        if (ol < 2.2f) { mp->in_fwd = 0.0f; mp->yaw = atan2f(hx, hz) * DEG; return 1; }
        mp->yaw = ol < 9.0f ? atan2f(ox, oz) * DEG : wai_chase_bearing(mp, ox, oz); mp->in_fwd = ol < 5.0f ? 0.55f : o->pace;
        return 1;
    case MAN_HIDE: {
        if (wai_man_hide(s, man, mp, d, now_ms)) return 1;
        if (man->eyes_ms && d < 60.0f) {      /* nothing here: away from you, and a little to the side */
            float a = atan2f(-hx, -hz) + 0.6f * (float)(man->player_id & 1 ? 1 : -1); float back = a * DEG; if (!wai_heading_clear(mp, back, 6.0f)) back = wai_heading_clear(mp, back + 70.0f, 6.0f) ? back + 70.0f : back - 70.0f;
            mp->yaw = back; mp->in_fwd = 0.95f;
        } else { mp->crouching = 1; mp->in_fwd = 0.0f; mp->yaw = atan2f(hx, hz) * DEG; }
        return 1; }
    case MAN_PIN:
        mp->yaw = atan2f(ox, oz) * DEG; mp->in_fwd = 0.0f; mp->crouching = 0; wai_man_burst(s, man, mp, now_ms);
        return 1;
    case MAN_STAND:
        mp->yaw = atan2f(ox, oz) * DEG; mp->in_fwd = 0.0f; mp->crouching = o->kneel;
        return 1;
    default: return 0;
    }
}
/* One Man on the hunt. He knows where the hero is and comes by the streets; three times a second he looks for a clear line,
 * and with one he stands off and fires after a beat. Close with no line (a roof, a wall) he works his way round. */
static void wai_man_hunt(ServerState *s, WitnessAiCitizen *man, PlayerState *mp, unsigned int now_ms) {
    PlayerState *h = &s->players[0];
    float dx = h->x - mp->x, dz = h->z - mp->z, d = sqrtf(dx * dx + dz * dz);
    mp->in_strafe = 0.0f;
    if ((int)(g_man_held_ms[man->player_id] - now_ms) > 0 && g_man_held_ms[man->player_id]) { mp->in_fwd = 0.0f; man->eyes_ms = 0; mp->in_shoot = mp->in_ability2 = 0; if (man->hide) wai_man_unhides(man, mp, now_ms); return; }
    g_men_goal_x = g_orders.blind ? g_orders.last_x : h->x; g_men_goal_z = g_orders.blind ? g_orders.last_z : h->z;
    if (man->blade && wai_man_blade(s, man, mp, now_ms)) { man->search_ms = 0; if (!man->eyes_ms) man->eyes_ms = now_ms ? now_ms : 1u; return; }
    if (man->order.what && !man->blade && man->hide && (man->order.what == MAN_FIGHT || man->order.what == MAN_HIDE)) { if (wai_man_hide(s, man, mp, d, now_ms)) return; }
    else if (!man->order.what && man->hide && wai_man_hide(s, man, mp, d, now_ms)) return;
    if (now_ms >= man->look_ms) {
        man->look_ms = now_ms + (man->order.what ? 200u : 300u);
        float reach = g_orders.sight_m;
        if (g_orders.eyes_foot > 0.0f && !man->eyes_ms) {      /* he has not got you: he sees what is in front of him, and not for ever far */
            reach = h->in_vehicle ? g_orders.eyes_car : h->crouching ? g_orders.eyes_low : g_orders.eyes_foot;
            float fx = sinf(mp->yaw * 0.0174533f), fz = cosf(mp->yaw * 0.0174533f);
            if (d > g_orders.eyes_near && d > 0.1f && (dx * fx + dz * fz) / d < 0.17f) reach = 0.0f;
        }
        int see = h->scene_id == mp->scene_id && d <= reach && wai_sees_hero(mp, h);
        if (!see && man->eyes_ms && h->cover.hidden && !man->pin_ms) man->pin_ms = now_ms + (unsigned)(h->cover.pin_ms * (6 + man->player_id % 5) / 10);      /* he saw where you went */
        if (see || !h->cover.on) man->pin_ms = 0;
        if (!see) man->eyes_ms = man->notice_ms = 0;
        else if (!man->eyes_ms) {
            if (!man->notice_ms) man->notice_ms = now_ms ? now_ms : 1u;
            if (g_orders.eyes_foot <= 0.0f || (int)(now_ms - man->notice_ms) >= g_orders.notice_ms || d < 8.0f) man->eyes_ms = now_ms ? now_ms : 1u;
        }
    }
    if (man->order.what && !man->blade && wai_man_ordered(s, man, mp, d, now_ms)) return;
    if (!man->eyes_ms && man->pin_ms && (int)(man->pin_ms - now_ms) > 0 && h->cover.on && d <= g_orders.range_m && d > 9.0f && !man->blade) {      /* he keeps you there, till he comes round it */
        mp->yaw = atan2f(dx, dz) * (180.0f / 3.14159f); mp->in_fwd = 0.0f; mp->in_strafe = ((now_ms / 1500u + (unsigned)man->player_id) & 1u) ? 0.3f : -0.3f; man->search_ms = 0;
        if (now_ms - man->shot_ms >= (unsigned)h->cover.pin_gap_ms + zrand() % 400u) {
            wai_man_pins(s, man, mp, now_ms);
        }
        return;
    }
    if (man->eyes_ms && !man->hide && wai_man_hide(s, man, mp, d, now_ms)) return;
    if (man->eyes_ms) {
        man->search_ms = 0;
        if (d <= g_orders.range_m && !man->blade) {
            mp->yaw = atan2f(dx, dz) * (180.0f / 3.14159f);
            mp->in_fwd = d > g_orders.range_m * 0.6f ? 0.6f : (d < 12.0f ? -0.5f : 0.0f);
            mp->in_strafe = ((now_ms / 1100u + (unsigned)man->player_id) & 1u) ? 0.45f : -0.45f;
            if (now_ms - man->eyes_ms >= (unsigned)g_orders.react_ms && now_ms - man->shot_ms >= (unsigned)g_orders.cooldown_ms) {
                wai_man_fires(s, man, mp, now_ms);
            }
            return;
        }
    }
    float gx = g_men_goal_x - mp->x, gz = g_men_goal_z - mp->z;
    if (gx * gx + gz * gz < 9.0f * 9.0f || (man->search_ms && now_ms < man->search_ms)) {
        if (!man->search_ms || now_ms >= man->search_ms) {
            man->search_ms = now_ms + 4000u;
            float a = (float)(zrand() % 6283u) * 0.001f, r = 15.0f + (float)(zrand() % 30u);
            man->search_x = g_men_goal_x + sinf(a) * r; man->search_z = g_men_goal_z + cosf(a) * r;
        }
        gx = man->search_x - mp->x; gz = man->search_z - mp->z;
        if (gx * gx + gz * gz < 4.0f * 4.0f) { mp->in_fwd = 0.0f; return; }
    }
    mp->yaw = wai_chase_bearing(mp, gx, gz);
    mp->in_fwd = 0.95f;
}

/* Nobody to look for any more (founder 2026-12-30: "they shouldnt really just be standing in the street unless they just lost you"): he looks round
 * where he is for a few seconds, and then he walks off, away from you. The director takes him out of the world where you do not see it. */
#define MEN_LOOK_MS 7000u
#define MEN_GONE_MS 40000u      /* he found no way out: wherever you are not looking will do */
static void wai_man_leaves(ServerState *s, WitnessAiCitizen *man, PlayerState *mp, unsigned int now_ms) {
    const PlayerState *h = &s->players[0]; unsigned look = MEN_LOOK_MS + (unsigned)(man->player_id % 5) * 600u;      /* (not all at once) */
    if (!man->idle_ms) { man->idle_ms = now_ms ? now_ms : 1u; man->leave_ms = 0; man->leave_turn = 0.0f; }
    man->eyes_ms = man->notice_ms = man->search_ms = man->pin_ms = 0; mp->in_shoot = mp->in_ability2 = 0; mp->crouching = 0;
    if (now_ms - man->idle_ms < look) { mp->yaw += sinf((float)(now_ms - man->idle_ms) * 0.0011f + (float)man->player_id) * 1.1f; return; }
    float dx = mp->x - h->x, dz = mp->z - h->z, d = sqrtf(dx * dx + dz * dz); if (d < 0.5f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
    /* (founder's test, 2027-01-01: one walked at a ledge for half a minute.) No nearer to anywhere in a second and a half: another way, a little further round each time */
    if (!man->leave_ms || now_ms - man->leave_ms > 1500u) { float gx = mp->x - man->leave_x, gz = mp->z - man->leave_z; if (man->leave_ms && gx * gx + gz * gz < 3.0f * 3.0f) man->leave_turn = man->leave_turn > 0.0f ? -man->leave_turn : 0.9f - man->leave_turn; man->leave_ms = now_ms ? now_ms : 1u; man->leave_x = mp->x; man->leave_z = mp->z; }
    { float c = cosf(man->leave_turn), n = sinf(man->leave_turn), ax = dx / d, az = dz / d; mp->yaw = wai_chase_bearing(mp, (ax * c - az * n) * 120.0f, (ax * n + az * c) * 120.0f); } mp->in_fwd = 0.6f;
}
/* may he be taken out of the world: not before your eyes */
static int wai_man_unseen(const PlayerState *h, const PlayerState *mp, unsigned int idle_ms, unsigned int now_ms) {
    float dx = mp->x - h->x, dz = mp->z - h->z, d2 = dx * dx + dz * dz, a = h->yaw * 0.0174533f;
    if (d2 > 170.0f * 170.0f) return 1;
    if (d2 < (idle_ms && now_ms - idle_ms > MEN_GONE_MS ? 25.0f * 25.0f : 70.0f * 70.0f)) return 0;
    return (-sinf(a) * dx - cosf(a) * dz) < 0.3f * sqrtf(d2) || !wai_line_clear(h->x, h->y + HUMANOID_EYES, h->z, mp->x, mp->y + HUMANOID_CHEST, mp->z);
}

/* two of them do not stand in one place: each gives a little, unless there is a wall */
static void wai_men_apart(ServerState *s, const WitnessAiCitizen *man, PlayerState *mp) {
    if (man->hide > 1 || !mp->on_ground) return;
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        const WitnessAiCitizen *o = &g_citizens[i]; if (o == man || !o->active || o->dead_ms || o->brain.archetype != NPC_ARCHETYPE_THE_MEN) continue;
        const PlayerState *q = &s->players[o->player_id]; if (q->state == STATE_DEAD || q->in_vehicle || fabsf(q->y - mp->y) > 4.0f) continue;
        float dx = mp->x - q->x, dz = mp->z - q->z, d = sqrtf(dx * dx + dz * dz), room = 3.0f; if (d >= room) continue;
        if (d < 0.05f) { float a = (float)man->player_id * 2.4f; dx = sinf(a); dz = cosf(a); d = 1.0f; }
        float k = 0.16f * (1.0f - (d < room ? d : room) / room) + 0.03f, x = mp->x + dx / d * k, z = mp->z + dz / d * k, wide = 1.0f / d;
        if (!wai_point_blocked(x + dx * wide, mp->y, z + dz * wide)) { mp->x = x; mp->z = z; }
    }
}
static int wai_heading_clear(const PlayerState *p, float yaw_deg, float look) {
    float r = yaw_deg * 0.0174533f;
    float sx = sinf(r), cz = cosf(r);
    for (float d = 2.0f; d <= look + 0.01f; d += 2.0f) {
        if (wai_point_blocked(p->x + sx * d, p->y, p->z + cz * d)) return 0;
    }
    return 1;
}

/* wai_probe_wall -- first solid face along (yaw) from the mover, mid-body height. Fills the hit
 * point and outward (toward-mover) normal; returns 1 if a face is within maxd. Axis-aligned boxes:
 * slab entry on the dominant axis of travel gives the exact face. */
static int wai_probe_wall(const PlayerState *p, float yaw_deg, float maxd,
                          float *hx, float *hy, float *hz, float *nx, float *nz) {
    float r = yaw_deg * 0.0174533f, dx = sinf(r), dz = cosf(r);
    float best_t = maxd + 1.0f; int hit = 0;
    float ymid = p->y + WAI_PLAYER_HEIGHT * 0.5f;
    const WaiBox *mg; int mc = wai_map(&mg);
    for (int i = 1; i < mc; i++) {
        const WaiBox *b = &mg[i];
        if (b->w <= 0.0f || b->h <= 0.0f || b->d <= 0.0f) continue;
        if (b->y + b->h * 0.5f < p->y + 1.2f || b->y - b->h * 0.5f > p->y + WAI_PLAYER_HEIGHT) continue;
        float lo[2] = { b->x - b->w * 0.5f, b->z - b->d * 0.5f };
        float hi[2] = { b->x + b->w * 0.5f, b->z + b->d * 0.5f };
        float o[2] = { p->x, p->z }, d[2] = { dx, dz };
        float t0 = 0.0f, t1 = maxd; int axis_in = -1; float sgn = 0.0f;
        int ok = 1;
        for (int a = 0; a < 2 && ok; a++) {
            if (fabsf(d[a]) < 1e-5f) { if (o[a] < lo[a] || o[a] > hi[a]) ok = 0; continue; }
            float ta = (lo[a] - o[a]) / d[a], tb = (hi[a] - o[a]) / d[a];
            float sg = d[a] > 0 ? -1.0f : 1.0f;
            if (ta > tb) { float t = ta; ta = tb; tb = t; }
            if (ta > t0) { t0 = ta; axis_in = a; sgn = sg; }
            if (tb < t1) t1 = tb;
            if (t0 > t1) ok = 0;
        }
        if (!ok || axis_in < 0 || t0 >= best_t) continue;
        best_t = t0; hit = 1;
        *hx = p->x + dx * t0; *hz = p->z + dz * t0; *hy = ymid;
        *nx = (axis_in == 0) ? sgn : 0.0f; *nz = (axis_in == 1) ? sgn : 0.0f;
    }
    return hit;
}

#define WAI_ZOMBIE_CLAW_REACH 3.2f
#define WAI_ZOMBIE_CLAW_COOLDOWN_MS 450u
#define WAI_ZOMBIE_CLAW_DAMAGE 28

/* A hunting zombie whose straight line to its target is walled off tears the wall down instead of
 * steering around it (relentless). Returns 1 if it is breaching this tick (caller skips avoidance). */
static int wai_zombie_breach(ServerState *s, PlayerState *zp, int id, unsigned int now_ms) {
    if (!g_wall_hit_hook) return 0;
    float hx, hy, hz, nx, nz;
    if (!wai_probe_wall(zp, zp->yaw, WAI_ZOMBIE_CLAW_REACH + WAI_BODY_R, &hx, &hy, &hz, &nx, &nz)) return 0;
    zp->in_fwd = 0.0f;                      /* plant and claw */
    zp->anim_override = 1;                  /* GBAND_SKEL_NPC_ANIM_GREET slot == zombie_attack clip */
    if (now_ms - g_zombie_claw_ms[id] >= WAI_ZOMBIE_CLAW_COOLDOWN_MS) {
        g_zombie_claw_ms[id] = now_ms;
        g_wall_hit_hook(zp->scene_id, hx, hy, hz, nx, 0.0f, nz, WAI_ZOMBIE_CLAW_DAMAGE);
        wai_learn_clear_near(hx - nx * 1.0f, hz - nz * 1.0f);   /* the face may be gone now */
    }
    (void)s;
    return 1;
}

/* Learned city map -- card #522 (founder real-time: "the characters in zombie mode are constantly getting
 * stuck on the walls they should learn where the rooms are like a roomba to avoid hitting them they should
 * learn the city little by little"). The whisker steer above only reacts to what is straight ahead, so a
 * mover that walks into a concave pocket (a courtyard, a dead-end alley, a room whose door is behind it)
 * grinds there forever. This is the roomba memory: ONE coarse grid shared by every mover, filled in only by
 * what movers actually experience -- a cell a mover stands in is FREE, a cell its whisker found a wall in or
 * where it got physically stuck is BLOCKED. Nobody reads the level geometry to build the map ahead of time,
 * so the city is learned bump by bump and every mover benefits from every other mover's bumps. When the way
 * ahead is blocked, A* over the learned map (unknown cells cost a little extra, blocked cells are walls)
 * picks a route and the mover commits to it for a moment so it cannot dither at a corner. */
#define WAI_CELL 3.0f
#define WAI_GRID 256
#define WAI_GRID_HALF 128
#define WAI_WIN 24                 /* planner window: +-24 cells (72 m) around the mover */
#define WAI_STUCK_CHECK_MS 800u
#define WAI_STUCK_MIN_MOVE 1.0f
#define WAI_COMMIT_MS 1200u
enum { WAI_UNKNOWN = 0, WAI_FREE = 1, WAI_BLOCKED = 2 };
static unsigned char g_wai_cell[WAI_GRID * WAI_GRID];
static float g_wai_lx[MAX_CLIENTS], g_wai_lz[MAX_CLIENTS];
static unsigned int g_wai_lchk[MAX_CLIENTS], g_wai_commit_until[MAX_CLIENTS];
static float g_wai_commit_yaw[MAX_CLIENTS];
static unsigned int g_wai_now;
static float g_wai_rx[MAX_CLIENTS][48], g_wai_rz[MAX_CLIENTS][48];
static int g_wai_rn[MAX_CLIENTS], g_wai_ri[MAX_CLIENTS];
static unsigned int g_wai_route_until[MAX_CLIENTS];
static float g_wai_gx[MAX_CLIENTS], g_wai_gz[MAX_CLIENTS];
static unsigned char g_wai_blocked_drop[MAX_CLIENTS];

/* Clears every mover's route bookkeeping. Split out (rather than inlined into witness_ai_reset,
 * which sits 600 lines above these arrays) so a reset really is a reset: route state is per player
 * slot and OUTLIVES deactivate_managed_player, so a slot handed to a new zombie otherwise walks the
 * previous occupant's waypoints with a fixed heading. */
static void wai_route_reset(void) {
    memset(g_wai_rn, 0, sizeof(g_wai_rn));
    memset(g_wai_ri, 0, sizeof(g_wai_ri));
    memset(g_wai_route_until, 0, sizeof(g_wai_route_until));
    memset(g_wai_blocked_drop, 0, sizeof(g_wai_blocked_drop));
    memset(g_wai_commit_until, 0, sizeof(g_wai_commit_until));
    memset(g_wai_commit_yaw, 0, sizeof(g_wai_commit_yaw));
    memset(g_wai_lchk, 0, sizeof(g_wai_lchk));
}

static void wai_learn_reset(void) {
    memset(g_wai_cell, 0, sizeof g_wai_cell); memset(g_wai_lchk, 0, sizeof g_wai_lchk); memset(g_wai_commit_until, 0, sizeof g_wai_commit_until);
    memset(g_wai_blocked_drop, 0, sizeof g_wai_blocked_drop); memset(g_wai_rn, 0, sizeof g_wai_rn); memset(g_wai_ri, 0, sizeof g_wai_ri); memset(g_wai_route_until, 0, sizeof g_wai_route_until);
}
static int wai_cell_xz(float x, float z, int *cx, int *cz) {
    int ix = (int)floorf(x / WAI_CELL) + WAI_GRID_HALF, iz = (int)floorf(z / WAI_CELL) + WAI_GRID_HALF;
    if (ix < 0 || iz < 0 || ix >= WAI_GRID || iz >= WAI_GRID) return 0;
    *cx = ix; *cz = iz; return 1;
}
static void wai_learn_mark(float x, float z, int kind) {
    int cx, cz; if (!wai_cell_xz(x, z, &cx, &cz)) return;
    unsigned char *c = &g_wai_cell[cz * WAI_GRID + cx];
    if (kind == WAI_BLOCKED) *c = WAI_BLOCKED;
    else if (*c == WAI_UNKNOWN) *c = WAI_FREE;          /* standing on a border cell never erases a wall; only a breach does */
}
/* a wall was just torn down at (x,z): forget the walls around it so the next bump re-learns the gap */
static void wai_learn_clear_near(float x, float z) {
    int cx, cz; if (!wai_cell_xz(x, z, &cx, &cz)) return;
    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
        int ix = cx + dx, iz = cz + dz;
        if (ix >= 0 && iz >= 0 && ix < WAI_GRID && iz < WAI_GRID) g_wai_cell[iz * WAI_GRID + ix] = WAI_UNKNOWN;
    }
}
int witness_ai_learned_cell(float x, float z) {
    int cx, cz; return wai_cell_xz(x, z, &cx, &cz) ? g_wai_cell[cz * WAI_GRID + cx] : WAI_UNKNOWN;
}
int witness_ai_learned_blocked_count(void) {
    int n = 0; for (int i = 0; i < WAI_GRID * WAI_GRID; i++) if (g_wai_cell[i] == WAI_BLOCKED) n++; return n;
}

/* A* over the learned map from (sx,sz) toward (gx,gz) inside the window. Fills out_x/out_z with the route's
 * waypoints (cell centres, every 2nd cell, start excluded) and returns how many (0 = no route improves on
 * standing still). If the goal cell is walled off inside the window it routes to the reachable cell closest
 * to the goal (the frontier), which is what lets a mover back out of a pocket. */
#define WAI_ROUTE_MAX 48
static int wai_plan_route(float sx, float sz, float gx, float gz, float *out_x, float *out_z) {
    int scx, scz; if (!wai_cell_xz(sx, sz, &scx, &scz)) return 0;
    int W = 2 * WAI_WIN + 1;
    static float g[(2 * WAI_WIN + 1) * (2 * WAI_WIN + 1)];
    static short parent[(2 * WAI_WIN + 1) * (2 * WAI_WIN + 1)];
    static unsigned char state[(2 * WAI_WIN + 1) * (2 * WAI_WIN + 1)]; /* 0 new, 1 open, 2 closed */
    memset(state, 0, sizeof state);
    int gcx = (int)floorf(gx / WAI_CELL) + WAI_GRID_HALF, gcz = (int)floorf(gz / WAI_CELL) + WAI_GRID_HALF;
    int s_i = WAI_WIN * W + WAI_WIN;
    g[s_i] = 0.0f; parent[s_i] = -1; state[s_i] = 1;
    int best_i = s_i; float best_h = 1e9f;
    for (;;) {
        int cur = -1; float cur_f = 1e30f;
        for (int i = 0; i < W * W; i++) { /* open-set scan: 2401 cells, only runs when blocked */
            if (state[i] != 1) continue;
            int dx = i % W - WAI_WIN + scx - gcx, dz = i / W - WAI_WIN + scz - gcz;
            float f = g[i] + sqrtf((float)(dx * dx + dz * dz));
            if (f < cur_f) { cur_f = f; cur = i; }
        }
        if (cur < 0) break;
        state[cur] = 2;
        int ox = cur % W - WAI_WIN, oz = cur / W - WAI_WIN;
        { int dx = ox + scx - gcx, dz = oz + scz - gcz; float h = sqrtf((float)(dx * dx + dz * dz));
          if (h < best_h - 0.001f) { best_h = h; best_i = cur; }
          if (dx == 0 && dz == 0) break; }
        for (int d = 0; d < 8; d++) {
            static const int ddx[8] = {1,-1,0,0,1,1,-1,-1}, ddz[8] = {0,0,1,-1,1,-1,1,-1};
            int nx = ox + ddx[d], nz = oz + ddz[d];
            if (nx < -WAI_WIN || nx > WAI_WIN || nz < -WAI_WIN || nz > WAI_WIN) continue;
            int wx = scx + nx, wz = scz + nz;
            if (wx < 0 || wz < 0 || wx >= WAI_GRID || wz >= WAI_GRID) continue;
            unsigned char k = g_wai_cell[wz * WAI_GRID + wx];
            if (k == WAI_BLOCKED) continue;
            if (d >= 4) { /* no cutting a corner between two walls */
                if (g_wai_cell[(scz + oz) * WAI_GRID + wx] == WAI_BLOCKED || g_wai_cell[wz * WAI_GRID + (scx + ox)] == WAI_BLOCKED) continue;
            }
            int ni = (nz + WAI_WIN) * W + (nx + WAI_WIN);
            if (state[ni] == 2) continue;
            float step = (d >= 4 ? 1.414f : 1.0f) * (k == WAI_UNKNOWN ? 1.25f : 1.0f);
            if (state[ni] == 0 || g[cur] + step < g[ni]) { g[ni] = g[cur] + step; parent[ni] = (short)cur; state[ni] = 1; }
        }
    }
    if (best_i == s_i) return 0;
    int route[(2 * WAI_WIN + 1) * (2 * WAI_WIN + 1)]; int rn = 0, walk_i = best_i;
    while (walk_i != s_i && walk_i >= 0 && rn < (int)(sizeof route / sizeof route[0])) { route[rn++] = walk_i; walk_i = parent[walk_i]; }
    int n = 0;
    for (int k = rn - 1; k >= 0 && n < WAI_ROUTE_MAX; k -= (k > 1 ? 2 : 1)) {   /* start -> goal order, every 2nd cell, always keep the last */
        int ti = route[k];
        out_x[n] = ((ti % W - WAI_WIN + scx - WAI_GRID_HALF) + 0.5f) * WAI_CELL;
        out_z[n] = ((ti / W - WAI_WIN + scz - WAI_GRID_HALF) + 0.5f) * WAI_CELL;
        n++;
    }
    return n;
}

static int wai_start_route(const PlayerState *p, int id, float gx, float gz) {
    g_wai_gx[id] = gx; g_wai_gz[id] = gz;
    g_wai_rn[id] = wai_plan_route(p->x, p->z, gx, gz, g_wai_rx[id], g_wai_rz[id]);
    g_wai_ri[id] = 0;
    g_wai_route_until[id] = g_wai_now + 9000u;
    return g_wai_rn[id] > 0;
}
/* Steer at the next waypoint of the mover's route. Returns 0 (route dropped) when it ran out, timed out, or
 * the next hop is walled off for real. */
static int wai_follow_route(PlayerState *p, int id) {
    while (g_wai_ri[id] < g_wai_rn[id]) {
        float dx = g_wai_rx[id][g_wai_ri[id]] - p->x, dz = g_wai_rz[id][g_wai_ri[id]] - p->z;
        if (dx * dx + dz * dz > 2.5f * 2.5f) break;
        g_wai_ri[id]++;
    }
    if (g_wai_ri[id] >= g_wai_rn[id] || g_wai_now >= g_wai_route_until[id]) { g_wai_rn[id] = g_wai_ri[id] = 0; return 0; }
    float yaw = atan2f(g_wai_rx[id][g_wai_ri[id]] - p->x, g_wai_rz[id][g_wai_ri[id]] - p->z) * (180.0f / 3.14159f);
    if (!wai_heading_clear(p, yaw, 3.0f)) { g_wai_rn[id] = g_wai_ri[id] = 0; g_wai_blocked_drop[id] = 1; return 0; }
    p->yaw = wai_norm_yaw(yaw);
    return 1;
}

static void wai_sense(const PlayerState *p) {
    int pcx, pcz;   /* proximity ring, like a roomba's bump sensors: feel every cell within 5 cells (15 m) */
    if (wai_cell_xz(p->x, p->z, &pcx, &pcz))
        for (int dz = -5; dz <= 5; dz++) for (int dx = -5; dx <= 5; dx++) {
            float wx = ((pcx + dx) - WAI_GRID_HALF + 0.5f) * WAI_CELL, wz = ((pcz + dz) - WAI_GRID_HALF + 0.5f) * WAI_CELL;
            if (wai_point_blocked(wx, p->y, wz)) wai_learn_mark(wx, wz, WAI_BLOCKED);
        }
    for (int a = -90; a <= 90; a += 15) {   /* and a whisker fan for the longer reach */
        float r = (p->yaw + (float)a) * 0.0174533f, sx = sinf(r), cz = cosf(r);
        for (float d = 2.0f; d <= 14.0f; d += 1.5f)
            if (wai_point_blocked(p->x + sx * d, p->y, p->z + cz * d)) { wai_learn_mark(p->x + sx * d, p->z + cz * d, WAI_BLOCKED); break; }
    }
}

/* relentless: a zombie that can claw walls down (the wall-hit hook exists) walks the straight line and tears
 * through, it does not plan a detour -- it only routes (via the stuck detector) when clawing gets it nowhere. */
static void wai_avoid_walls(PlayerState *p, int id, int relentless) {
    if (p->state == STATE_DEAD) return;
    if (g_known_ms[id] && g_known_ms[id] == g_wai_now) { g_wai_rn[id] = g_wai_ri[id] = 0; g_wai_commit_until[id] = 0; g_wai_lchk[id] = 0; return; }   /* the host knows this way: walk it */
    wai_learn_mark(p->x, p->z, WAI_FREE);               /* roomba: where I stand is open floor */
    if (p->in_fwd <= 0.0f) { g_wai_lchk[id] = 0; return; }
    float intended = p->yaw;                              /* the heading the chase/flee logic wants */

    /* Stuck detector: walking (in_fwd) but not getting anywhere => the cell ahead is a wall I did not
       see (a thin box, a prop, another body wedging me). Learn it and commit to a detour for a moment. */
    if (g_wai_lchk[id] == 0) { g_wai_lchk[id] = g_wai_now ? g_wai_now : 1u; g_wai_lx[id] = p->x; g_wai_lz[id] = p->z; }
    else if (g_wai_now - g_wai_lchk[id] >= WAI_STUCK_CHECK_MS) {
        float mx = p->x - g_wai_lx[id], mz = p->z - g_wai_lz[id];
        if (sqrtf(mx * mx + mz * mz) < WAI_STUCK_MIN_MOVE && g_wai_now >= g_wai_commit_until[id]) {
            float r = p->yaw * 0.0174533f;
            wai_learn_mark(p->x + sinf(r) * WAI_CELL, p->z + cosf(r) * WAI_CELL, WAI_BLOCKED);
            wai_start_route(p, id, p->x + sinf(r) * 60.0f, p->z + cosf(r) * 60.0f);
            g_wai_commit_yaw[id] = wai_norm_yaw(p->yaw + ((id & 1) ? 110.0f : -110.0f));   /* no route: shoulder out sideways */
            g_wai_commit_until[id] = g_wai_now + WAI_COMMIT_MS;
        }
        g_wai_lchk[id] = g_wai_now; g_wai_lx[id] = p->x; g_wai_lz[id] = p->z;
    }
    /* A learned route is being walked: stay on it (the straight line to the goal is the local minimum that
       put us here). If a hop turns out to be walled off for real, learn that and re-route at once -- never
       fall back to the straight line, that is what walks a mover back into the pocket. */
    if (g_wai_ri[id] < g_wai_rn[id] && wai_follow_route(p, id)) return;
    for (int tries = 0; g_wai_blocked_drop[id] && tries < 3; tries++) {
        g_wai_blocked_drop[id] = 0;
        wai_sense(p);
        if (wai_start_route(p, id, g_wai_gx[id], g_wai_gz[id]) && wai_follow_route(p, id)) return;
    }
    g_wai_blocked_drop[id] = 0;
    if (g_wai_now < g_wai_commit_until[id]) {             /* committed detour: hold it until it runs out or runs into a wall */
        if (wai_heading_clear(p, g_wai_commit_yaw[id], 3.0f)) {   /* only the next few metres: the detour bends around the wall */ p->yaw = wai_norm_yaw(g_wai_commit_yaw[id]); return; }
        g_wai_commit_until[id] = 0;
    }

    float look = 6.0f + 6.0f * p->in_fwd;
    if (wai_heading_clear(p, p->yaw, look)) { g_wai_side[id] = 0; return; }

    /* Blocked ahead: sweep the whiskers across a fan to learn the wall's face (every blocked sample along
       each ray becomes a BLOCKED cell), then ask the learned map for a route. */
    if (!relentless) {
        wai_sense(p);
        float r = p->yaw * 0.0174533f;
        if (wai_start_route(p, id, p->x + sinf(r) * 60.0f, p->z + cosf(r) * 60.0f) && wai_follow_route(p, id)) return;
    }
    (void)intended;
    if (g_wai_side[id] == 0) g_wai_side[id] = (id & 1) ? 1 : -1;
    static const float offs[] = { 30.0f, 60.0f, 90.0f, 125.0f, 160.0f };
    for (int k = 0; k < 5; k++) {
        for (int pass = 0; pass < 2; pass++) {
            float sgn = (pass == 0) ? (float)g_wai_side[id] : -(float)g_wai_side[id];
            float y = p->yaw + sgn * offs[k];
            if (wai_heading_clear(p, y, look)) {
                p->yaw = wai_norm_yaw(y);
                if (pass == 1) g_wai_side[id] = (signed char)-g_wai_side[id];
                return;
            }
        }
    }
    p->in_fwd = 0.0f; /* boxed in: stand, don't grind into the wall */
}

/* wai_find_prey -- the nearest living thing a starving zombie will bite: any other zombie, citizen
 * or Man in its scene within `radius`. A grudge target (whoever bit it last) wins if it is in reach.
 * Returns the victim's player_id or -1. */
static int wai_find_prey(ServerState *s, int self_pid, int grudge_pid, float radius, int exempt_pid) {
    PlayerState *me = &s->players[self_pid];
    float best = radius * radius; int pick = -1, side = wai_side_of(self_pid);
    if (grudge_pid == exempt_pid) grudge_pid = -1; /* an old grudge is not a way round the grace window */
    if (grudge_pid > 0 && grudge_pid < MAX_CLIENTS) {
        PlayerState *g = &s->players[grudge_pid];
        float dx = g->x - me->x, dz = g->z - me->z;
        if (g->active && g->state != STATE_DEAD && g->scene_id == me->scene_id && dx * dx + dz * dz <= radius * radius) return grudge_pid;
    }
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (!g_zombies[i].active || g_zombies[i].player_id == self_pid || g_zombies[i].player_id == exempt_pid) continue;
        if (side && g_zombies[i].owner == side) continue;   /* its own horde */
        PlayerState *o = &s->players[g_zombies[i].player_id];
        if (o->state == STATE_DEAD || o->scene_id != me->scene_id) continue;
        float dx = o->x - me->x, dz = o->z - me->z, d2 = dx * dx + dz * dz;
        if (d2 <= best) { best = d2; pick = g_zombies[i].player_id; }
    }
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (!g_citizens[i].active || g_citizens[i].player_id == exempt_pid) continue;
        PlayerState *o = &s->players[g_citizens[i].player_id];
        if (o->state == STATE_DEAD || o->scene_id != me->scene_id) continue;
        float dx = o->x - me->x, dz = o->z - me->z, d2 = dx * dx + dz * dz;
        if (d2 <= best) { best = d2; pick = g_citizens[i].player_id; }
    }
    return pick;
}

static WitnessAiZombie *wai_zombie_by_pid(int pid) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && g_zombies[i].player_id == pid) return &g_zombies[i];
    return NULL;
}

/* The pack (BIG_O sandbox director, 2026-12-21): the moment one zombie locks on to the hero, every living
   zombie within radius of IT locks on too, for the same memory window. A horde comes as a horde. Zombies
   already locked keep their own (longer or equal) window. */
int witness_ai_pack_alerts(void) { return g_pack_alerts; }
static void wai_pack_alert(ServerState *s, const PlayerState *caller, float radius, unsigned int until_ms, unsigned int now_ms) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        WitnessAiZombie *o = &g_zombies[i];
        if (!o->active || o->owner) continue;   /* somebody's horde does not come for noise, it comes when it is sent */
        PlayerState *op = &s->players[o->player_id];
        if (op == caller || op->state == STATE_DEAD || op->scene_id != caller->scene_id) continue;
        float dx = op->x - caller->x, dz = op->z - caller->z;
        if (dx * dx + dz * dz > radius * radius) continue;
        if (o->lock_until_ms != 0 && (int)(o->lock_until_ms - now_ms) > 0) continue;
        o->lock_until_ms = until_ms;
        /* called in by the pack it HUNTS at once -- agitated alone would stand and stare, because the chase
           only runs from HUNTING up (found by the director's own pack test) */
        zombie_get_agitated(&o->zstate, now_ms);
        if (o->zstate.mood < ZOMBIE_MOOD_HUNTING) o->zstate.mood = ZOMBIE_MOOD_HUNTING;
        g_pack_alerts++;
    }
}

void witness_ai_alert_horde(ServerState *s, int who, float radius, unsigned int until_ms, unsigned int now_ms) {
    if (!s || who < 0 || who >= MAX_CLIENTS || !s->players[who].active) return;
    wai_pack_alert(s, &s->players[who], radius, until_ms, now_ms);
}

int witness_ai_zombie_prey(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) if (g_zombies[i].active && g_zombies[i].player_id == player_id) return g_zombies[i].prey_pid1 > 1 ? g_zombies[i].prey_pid1 - 1 : 0;
    return 0;
}
int witness_ai_zombie_has_prey(int player_id) {
    if (g_puppets_on) { const WitnessAiPuppet *q = puppet(player_id); return q && q->prey; }
    WitnessAiZombie *z = wai_zombie_by_pid(player_id);
    return z && z->prey_pid1 != 0;
}

/* wai_nearest_marker_slot -- which marker slot pheromone_find_nearest would pick, or -1. Same
 * search and radius rule as that pure primitive (packages/common/pheromone.h), returning the INDEX
 * instead of just the position because the caller needs to know WHOSE canister it is: the thrower's
 * own fading immunity hangs off that. Kept here rather than widening the ported primitive's
 * signature, which its own standalone test already covers as-is. */
static int wai_nearest_marker_slot(float x, float z, float radius) {
    int best = -1;
    float best_d2 = radius * radius;
    for (int i = 0; i < PHEROMONE_MAX; i++) {
        if (!g_pheromone_markers[i].active) continue;
        float dx = g_pheromone_markers[i].x - x, dz = g_pheromone_markers[i].z - z;
        float d2 = dx * dx + dz * dz;
        if (d2 <= best_d2) { best_d2 = d2; best = i; }
    }
    return best;
}

/* This body's derived stats -- the one place anything reads a zombie's class, so the melee damage
 * and the pace cannot quietly disagree with the taxonomy. */
static ZombieProfile wai_zombie_profile_of(const WitnessAiZombie *z) {
    ZombieProfile p;
    zombie_taxonomy_profile(&p, z ? z->cls : ZCLASS_WALKER, z ? z->level : 1);
    if (z && z->strain > 0 && z->strain < g_strain_n) {
        const WitnessStrain *g = &g_strains[z->strain];
        p.max_health = p.max_health * g->hp_pct / 100;
        p.melee_damage = p.melee_damage * g->bite_pct / 100;
        p.move_permille = p.move_permille * g->speed_pct / 100;
    }
    return p;
}

void witness_ai_zombie_profile(int player_id, ZombieProfile *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (g_puppets_on) { const WitnessAiPuppet *q = puppet(player_id); if (q) out->cls = q->cls; return; }
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (!g_zombies[i].active || g_zombies[i].player_id != player_id) continue;
        *out = wai_zombie_profile_of(&g_zombies[i]);
        return;
    }
}

DwLadder *witness_ai_deadweight(void) { return g_dw_ladder_ready ? &g_dw_ladder : NULL; }

const CitizenAvatar *witness_ai_citizen_avatar(int player_id) {
    if (g_puppets_on) { const WitnessAiPuppet *q = puppet(player_id); return q && q->role1 == WITNESS_AI_ROLE_CITIZEN + 1 ? &q->avatar : NULL; }
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (!g_citizens[i].active || g_citizens[i].player_id != player_id) continue;
        return &g_citizens[i].avatar;
    }
    return NULL;
}

const CitizenAvatar *witness_ai_looks(int player_id) {
    if (g_puppets_on) { const WitnessAiPuppet *q = puppet(player_id); return q && q->role1 && q->avatar.height_mm ? &q->avatar : NULL; }
    const CitizenAvatar *a = witness_ai_citizen_avatar(player_id);
    for (int i = 0; !a && i < WITNESS_AI_MAX_ZOMBIES; i++) if (g_zombies[i].active && g_zombies[i].player_id == player_id) a = &g_zombies[i].who;
    return a;
}

void witness_ai_person(unsigned int who, int job, CitizenAvatar *out) {
    CitizenLife l; int slot = (int)(who % 61u);
    citizen_life_roll(&l, who * 2654435761u ^ 0x5EE0u, slot, 25, 40, 0.0f, 0.0f);
    citizen_avatar_build(out, l.rng, slot, l.path, l.industry, l.commerce, l.ambition, l.bravery, l.sociability);
    citizen_avatar_dress(out, job, (int)((who * 40503u >> 7) & 0xffffu));
}

static WitnessAiCitizen *wai_citizen_by_pid(int pid) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) if (g_citizens[i].active && g_citizens[i].player_id == pid) return &g_citizens[i];
    return NULL;
}
int witness_ai_spawn_person(ServerState *s, const CitizenAvatar *who, float x, float y, float z, float yaw, unsigned int now_ms) {
    int id = witness_ai_spawn_citizen(s, ZONE_PUBLIC, 45, 25, x, y, z, now_ms);
    if (id <= 0) return -1;
    s->players[id].yaw = yaw;
    wai_citizen_by_pid(id)->avatar = *who;
    return id;
}
int witness_ai_poll_turned(void) {
    if (!g_turned_n) return 0;
    int id = g_turned[0]; g_turned_n--; memmove(g_turned, g_turned + 1, sizeof g_turned[0] * (size_t)g_turned_n);
    return id;
}
int witness_ai_spawn_turned(ServerState *s, const CitizenAvatar *who, float x, float y, float z, float yaw, unsigned int now_ms) {
    int id = witness_ai_spawn_zombie(s, x, y, z, now_ms);
    if (id <= 0) return -1;
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) if (g_zombies[i].active && g_zombies[i].player_id == id) {
        g_zombies[i].who = *who; g_zombies[i].zstate.mood = ZOMBIE_MOOD_HUNTING; g_zombies[i].held_until_ms = now_ms + (unsigned int)folk_rise_ms();
    }
    s->players[id].yaw = yaw;
    if (g_turned_n < (int)(sizeof g_turned / sizeof g_turned[0])) g_turned[g_turned_n++] = id;
    return id;
}
void witness_ai_set_prey(int zombie_id, int victim_id, unsigned int until_ms) {
    WitnessAiZombie *z = NULL;
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) if (g_zombies[i].active && g_zombies[i].player_id == zombie_id) z = &g_zombies[i];
    if (!z || victim_id < 0 || victim_id >= MAX_CLIENTS) return;
    z->prey_pid1 = victim_id + 1; z->prey_until_ms = until_ms;
    if (z->zstate.mood < ZOMBIE_MOOD_HUNTING) z->zstate.mood = ZOMBIE_MOOD_HUNTING;
}
void witness_ai_startle(const ServerState *s, int player_id, float from_x, float from_z, unsigned int now_ms) {
    WitnessAiCitizen *c = wai_citizen_by_pid(player_id);
    if (!c) return;
    c->fright_ms = now_ms; c->run_ms = now_ms + (unsigned int)folk_calm_ms();
    c->run_dx = s->players[player_id].x - from_x; c->run_dz = s->players[player_id].z - from_z;
}
int witness_ai_running(int player_id) { const WitnessAiCitizen *c = wai_citizen_by_pid(player_id); return c && c->run_ms && (int)(c->run_ms - g_wai_now) > 0; }
int witness_ai_buddy(int player_id) { const WitnessAiCitizen *c = wai_citizen_by_pid(player_id); return c && c->buddy1 ? c->buddy1 - 1 : 0; }

/* the bitten get up. The body goes, and one of the dead stands where it lay */
static void wai_turn(ServerState *s, unsigned int now_ms) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        WitnessAiCitizen *c = &g_citizens[i];
        if (!c->active || !c->turn_ms || (int)(now_ms - c->turn_ms) < 0) continue;
        const PlayerState *p = &s->players[c->player_id];
        c->turn_ms = 0;
        if (!p->active || p->state != STATE_DEAD) continue;
        CitizenAvatar who = c->avatar; float x = p->x, y = p->y, z = p->z, yaw = p->yaw;
        int room = 0; for (int k = 0; k < WITNESS_AI_MAX_ZOMBIES; k++) room |= !g_zombies[k].active;
        if (!room) continue;
        deactivate_managed_player(s, c->player_id);
        witness_ai_spawn_turned(s, &who, x, y, z, yaw, now_ms);
    }
}

const CitizenLife *witness_ai_citizen_life(int player_id) {
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (!g_citizens[i].active || g_citizens[i].player_id != player_id) continue;
        return &g_citizens[i].life;
    }
    return NULL;
}

static int wai_climbs(const WitnessAiZombie *z) { return z->strain > 0 && z->strain < g_strain_n && g_strains[z->strain].climbs; }

/* A climber after the hero: straight at them. A wall in the way: up it, while they are above; level with them it tears
 * through instead (four times the horde's claws); a ceiling over it, the same. Where nothing can be torn it goes round. */
static void wai_climb(ServerState *s, WitnessAiZombie *z, PlayerState *zp, PlayerState *h, float dx, float dz, unsigned int now_ms) {
    int id = z->player_id;
    float hx, hy, hz, nx, nz, yaw = atan2f(dx, dz) * (180.0f / 3.14159f), up = h->y - zp->y;
    g_wai_breach[id] = 0;
    if (zp->anim_override == 1) zp->anim_override = 0;
    if (!wai_probe_wall(zp, yaw, WAI_BODY_R + 2.5f, &hx, &hy, &hz, &nx, &nz)) {
        if (z->climb_ms && !zp->on_ground && up > -4.0f) zp->vy = 0.1f;   /* over the edge, not back down it */
        else z->climb_ms = 0;
        if (up < 6.0f || !zp->on_ground) { zp->yaw = yaw; zp->in_strafe = 0.0f; if (zp->in_fwd < 0.6f) zp->in_fwd = 0.6f; g_wai_breach[id] = zp->on_ground ? 0 : 1; }
        return;
    }
    if (!z->climb_ms) { z->climb_ms = now_ms ? now_ms : 1u; z->climb_y = zp->y; }
    if (zp->y > z->climb_y + 0.5f) { z->climb_y = zp->y; z->climb_ms = now_ms; }
    int stopped = now_ms - z->climb_ms > 700u;
    if (up > 1.5f && !stopped) {
        zp->yaw = yaw; zp->in_fwd = 0.5f; zp->in_strafe = 0.0f;
        zp->vy = 0.32f;
        g_wai_breach[id] = 1;   /* the wall pass must not turn it away */
        return;
    }
    if (!g_wall_hit_hook) { if (stopped && now_ms - z->climb_ms > 3000u) z->climb_ms = 0; return; }
    zp->yaw = yaw; zp->in_fwd = 0.0f; zp->in_strafe = 0.0f;
    if (!zp->on_ground) zp->vy = 0.0f;   /* it hangs there */
    zp->anim_override = 1;
    g_wai_breach[id] = 1;
    if (now_ms - g_zombie_claw_ms[id] >= WAI_ZOMBIE_CLAW_COOLDOWN_MS) {
        g_zombie_claw_ms[id] = now_ms;
        g_wall_hit_hook(zp->scene_id, hx, hy, hz, nx, 0.0f, nz, WAI_ZOMBIE_CLAW_DAMAGE * 4);
        wai_learn_clear_near(hx - nx * 1.0f, hz - nz * 1.0f);
        if (stopped) z->climb_ms = 0;
    }
    (void)s;
}

int witness_ai_push_out(float *x, float y, float *z, float r, float tall, float *nx, float *nz) {
    const WaiBox *mg; int mc = wai_map(&mg), moved = 0;
    for (int i = 1; i < mc; i++) {
        const WaiBox *b = &mg[i];
        if (b->w <= 0.0f || b->h <= 0.0f || b->d <= 0.0f || b->y + b->h * 0.5f < y + 1.2f || b->y - b->h * 0.5f > y + tall) continue;
        float x0 = b->x - b->w * 0.5f, x1 = b->x + b->w * 0.5f, z0 = b->z - b->d * 0.5f, z1 = b->z + b->d * 0.5f;
        if (*x < x0 - r || *x > x1 + r || *z < z0 - r || *z > z1 + r) continue;
        float cx = *x < x0 ? x0 : *x > x1 ? x1 : *x, cz = *z < z0 ? z0 : *z > z1 ? z1 : *z, dx = *x - cx, dz = *z - cz, m = sqrtf(dx * dx + dz * dz);
        if (m >= r) continue;
        if (m > 0.001f) { dx /= m; dz /= m; }
        else {      /* its middle is inside: out by the nearest face */
            float w = *x - x0, e = x1 - *x, n = *z - z0, s = z1 - *z, least = w; dx = -1.0f; dz = 0.0f;
            if (e < least) { least = e; dx = 1.0f; }
            if (n < least) { least = n; dx = 0.0f; dz = -1.0f; }
            if (s < least) { least = s; dx = 0.0f; dz = 1.0f; }
            m = -least;
        }
        *x += dx * (r - m); *z += dz * (r - m); *nx = dx; *nz = dz; moved = 1;
    }
    return moved;
}
int witness_ai_wall_ahead(const PlayerState *p, float yaw_deg, float reach) {
    float a, b, c, d, e;
    return wai_probe_wall(p, yaw_deg, reach, &a, &b, &c, &d, &e);
}

void witness_ai_tick(ServerState *s, unsigned int now_ms) {
    if (!s) return;
    g_wai_now = now_ms;
    if (g_dw_ladder_ready) dw_ladder_tick(&g_dw_ladder, now_ms);
    /* THE STAGE, on the world's own clock: opened when the population can field a bracket, played one match
       per interval, and replaced only after its champion has stood for a minute. dw_stage_play refuses a
       match a person is in (-2), so a stage can never play a game on somebody's behalf. */
    if (g_dw_ladder_ready) {
        if (!g_dw_stage.active) {
            if (g_dw_ladder.count >= DW_STAGE_SIZE) dw_stage_open(&g_dw_stage, &g_dw_ladder, now_ms);
        } else if (!g_dw_stage.over) {
            if (!g_dw_stage.last_ms || now_ms - g_dw_stage.last_ms >= DW_STAGE_INTERVAL_MS) {
                dw_stage_play(&g_dw_stage, &g_dw_ladder, now_ms);
            }
        } else if (now_ms - g_dw_stage.ended_ms >= DW_STAGE_COOLDOWN_MS) {
            dw_stage_reset(&g_dw_stage);
        }
    }
    /* a duel somebody is WATCHING is read one round per its own clock (dw_ladder.h) -- driven from
       the world's tick, so a watched match advances with the world and not with a phone's frames */
    if (g_dw_ladder_ready) dw_ladder_watch_step(&g_dw_ladder, now_ms);
    /* publish at most every 2 s (or promptly after a match) -- a no-op unless SHANKPIT_NET_SNAPSHOT
       names a file, so a normal run still writes nothing at all */
    if (g_dw_ladder_ready) dw_net_publish(&g_dw_ladder, now_ms);
    witness_ai_pheromone_step(s, now_ms);

    if (!g_have_last_sim_tick || now_ms - g_last_sim_tick_ms >= WITNESS_AI_SIM_TICK_INTERVAL_MS) {
        witness_sim_tick(&g_sim, 1);
        g_last_sim_tick_ms = now_ms;
        g_have_last_sim_tick = 1;
    }

    int distracted = witness_ai_distraction_active(now_ms);
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        WitnessAiCitizen *c = &g_citizens[i];
        if (!c->active) continue;
        npc_brain_tick(&c->brain, now_ms);
        int vig = npc_brain_effective_vigilance(&c->brain);
        if (distracted) vig /= 2; /* cake-smash distraction, see witness_ai_smash_cake's own doc comment */
        g_sim.n[c->npc_index].vigilance = vig;
    }

    PlayerState *hero_p = &s->players[0];
    int hero_live = hero_p->active && hero_p->state != STATE_DEAD;
    {   int w = hero_p->current_weapon;      /* noise */
        if (hero_p->is_shooting > 0 && !hero_p->in_vehicle && (w == WPN_MAGNUM || w == WPN_AR || w == WPN_SHOTGUN || w == WPN_SNIPER || w == WPN_MISSILE)) g_hero_shot_ms = now_ms ? now_ms : 1u;
    }

    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        WitnessAiZombie *z = &g_zombies[i];
        if (!z->active) continue;
        PlayerState *zp = &s->players[z->player_id];
        if (zp->state == STATE_DEAD) { /* corpse stays put, see
            local_game.h's own MODE_STORY "i>0 dead players never respawn" convention -- a killed
            zombie is a real, permanent kill, not a respawn-timer no-op. */
            zp->in_fwd = 0.0f;
            if (!z->harvested_reported) { /* fire exactly once per corpse, see this struct field's doc comment */
                zchunk_note_kill(zp->x, zp->z, now_ms); /* the director's "this street was cleared" memory */
                reflux_dispatch(REFLUX_ACTION_ZOMBIE_HARVESTED, z->player_id, (int)z->zstate.mood, 0);
                /* BIOSLURRY: the body may leave a canister where it fell (bioslurry.h). Chances are
                   the body's own, and the roll is a function of it, so a kill is reproducible. */
                {
                    ZombieProfile prof;
                    zombie_taxonomy_profile(&prof, z->cls, z->level);
                    if (zombie_taxonomy_slurry_roll((uint32_t)(z->player_id + 1) * 2654435761u ^ (uint32_t)now_ms, &prof))
                        bioslurry_drop(zp->scene_id, zp->x, zp->y, zp->z, z->cls, z->level, now_ms);
                }
                z->harvested_reported = 1;
            }
            continue;
        }

        if (z->held_until_ms) {   /* in somebody's hands, in the air, or on its back */
            if ((int)(z->held_until_ms - now_ms) > 0) { zp->in_fwd = zp->in_strafe = 0.0f; g_wai_breach[z->player_id] = 0; z->last_tick_ms = now_ms; continue; }
            z->held_until_ms = 0;
        }

        /* Real perception: flat (x,z) radius against the hero, same honest "no line-of-sight
           system yet" boundary the rest of this file's zone/witness radius checks already accept.
           Closes witness_ai.h's own top-doc-comment "has_target is always 0" scope cut. */
        int has_target = 0;
        int targeting_hero = 0; /* distinct from has_target: stays 0 if the marker branch below
            redirects hdx/hdz/hdist at a thrown marker instead -- witness_ai_hero_melee_hit must
            never fire off a distance that's actually measured to a marker, not the hero. */
        float hdx = 0.0f, hdz = 0.0f, hdist = 0.0f;
        /* The fading memory (founder 2026-10-31). A zombie that took THIS hero's canister does not
           perceive the hero at all while the window lasts -- not a mood, a countdown, and one that
           runs out: the same hunger the canister fed it then walks it back to the thrower. Player 0
           is always the hero (story_ai.c's own convention), so pher_owner_pid1==1 is "mine". The
           moment it lapses the owner is cleared, so a later marker from anyone is judged fresh. */
        int grace_ms = (z->pher_grace_until_ms > now_ms) ? (int)(z->pher_grace_until_ms - now_ms) : 0;
        int grace_hero = zombies_pheromone_spares_thrower(grace_ms, z->pher_owner_pid1 == 1 && hero_live);
        if (grace_ms == 0) z->pher_owner_pid1 = 0;
        int wander_mode = (s->game_mode == MODE_ZOMBIES || s->game_mode == MODE_SURVIVAL);
        if (z->owner) {
            /* SOMEBODY'S: it does as it is told. Its order's target, or its place by its owner; the hero in its face, another
               horde in its face, and whoever just bit it come before the order. A canister still pulls it (below). */
            const WaiHordeOrder *o = &g_horde_orders[z->owner];
            float mx = hero_p->x - zp->x, mz = hero_p->z - zp->z, md = sqrtf(mx * mx + mz * mz);
            int hero_seen = hero_live && zp->scene_id == hero_p->scene_id;
            int quarrel = wai_owned_quarrel(s, z, zp);
            int prey = quarrel > 0 ? quarrel : o->target > 0 ? o->target : 0;
            if (z->grudge_pid1 > 1 && (int)(z->grudge_until_ms - now_ms) > 0 && wai_side_of(z->grudge_pid1 - 1) != z->owner) prey = z->grudge_pid1 - 1;
            if (prey && (!s->players[prey].active || s->players[prey].state == STATE_DEAD)) prey = 0;
            z->prey_pid1 = 0;
            if (hero_seen && !grace_hero && md < 26.0f && (!prey || quarrel <= 0)) { hdx = mx; hdz = mz; hdist = md; has_target = targeting_hero = 1; }
            else if (prey) {
                hdx = s->players[prey].x - zp->x; hdz = s->players[prey].z - zp->z; hdist = sqrtf(hdx * hdx + hdz * hdz);
                has_target = 1; z->prey_pid1 = prey + 1;
            } else if (o->target == 0 && hero_seen && !grace_hero) { hdx = mx; hdz = mz; hdist = md; has_target = targeting_hero = 1; }
            if (has_target && z->zstate.mood < ZOMBIE_MOOD_HUNTING) z->zstate.mood = ZOMBIE_MOOD_HUNTING;
        } else if (hero_live && zp->scene_id == hero_p->scene_id && !grace_hero) {
            hdx = hero_p->x - zp->x;
            hdz = hero_p->z - zp->z;
            hdist = sqrtf(hdx * hdx + hdz * hdz);
            if (wander_mode) {
                /* Sense radius grows with the zombie's own alertness (mood + hunger + aggression, the
                   PARENA formula); a locked zombie keeps tracking out to 1.6x and remembers for
                   LOCK_MEMORY_MS. Outside that it wanders (below) instead of always knowing where the
                   hero is -- hunger "scent" still walks it home eventually. */
                float sense = WITNESS_AI_ZOMBIE_SENSE_BASE +
                              WITNESS_AI_ZOMBIE_SENSE_PER_ALERTNESS * (float)zombie_effective_alertness(&z->zstate);
                if (z->zstate.mood >= ZOMBIE_MOOD_HUNTING) sense *= 1.6f;
                unsigned int lock_mem = WITNESS_AI_ZOMBIE_LOCK_MEMORY_MS;
                if (s->game_mode == MODE_ZOMBIES) {
                    /* the BIG_O sandbox director (2026-12-21): a zombie hears you across a block whatever
                       its mood, remembers you longer, and calls the pack (PARENA zombie_director_rules) */
                    int ph = (int)day_night_clock_phase(&s->story_clock);
                    float floor_m = (float)zombies_sense_floor_m(ph);
                    if (sense < floor_m) sense = floor_m;
                    lock_mem = (unsigned int)zombies_lock_memory_ms(ph);
                }
                float pack = (float)zombies_pack_alert_m((int)day_night_clock_phase(&s->story_clock));
                int had = z->lock_until_ms != 0 && (int)(z->lock_until_ms - now_ms) > 0;
                if (g_noses_on && s->game_mode == MODE_ZOMBIES) {      /* STORY: with its eyes, or by the noise you make */
                    int bang = g_hero_shot_ms && now_ms - g_hero_shot_ms < 900u;
                    float v2 = hero_p->vx * hero_p->vx + hero_p->vz * hero_p->vz;
                    sense = hero_p->in_vehicle ? g_noses.car : hero_p->crouching || v2 < 0.08f * 0.08f ? g_noses.still : g_noses.moving;
                    if (had) sense = (sense > g_noses.moving ? sense : g_noses.moving) * 1.25f;
                    else if (hdist > 0.1f && (hdx * sinf(zp->yaw * 0.0174533f) + hdz * cosf(zp->yaw * 0.0174533f)) / hdist < 0.2f) sense *= 0.4f;      /* behind its back */
                    if (hdist <= sense && now_ms >= z->look_ms) {
                        z->look_ms = now_ms + 260u; z->sees = hdist < 5.0f || had ? g_noses.looks : z->sees + 1;
                        if (hdist >= 5.0f && !wai_sees_hero(zp, hero_p)) z->sees = 0;
                    } else if (hdist > sense) z->sees = 0;
                    if (z->sees < g_noses.looks) sense = 0.0f;
                    if (bang && sense < g_noses.shot) sense = g_noses.shot;
                    lock_mem = (unsigned int)g_noses.memory_ms; pack = g_noses.pack;
                }
                if (wai_climbs(z)) { sense *= 2.0f; lock_mem = 60000u; }   /* it hunts you down */
                if (hdist <= sense) {
                    int was_locked = z->lock_until_ms != 0 && (int)(z->lock_until_ms - now_ms) > 0;
                    z->lock_until_ms = now_ms + lock_mem;
                    if (!was_locked && s->game_mode == MODE_ZOMBIES)
                        if (pack > 0.0f) wai_pack_alert(s, zp, pack, now_ms + lock_mem, now_ms);
                }
                has_target = (z->lock_until_ms != 0 && (int)(z->lock_until_ms - now_ms) > 0);
            } else {
                has_target = hdist <= WITNESS_AI_ZOMBIE_PERCEPTION_RADIUS;
            }
            targeting_hero = has_target;
        }

        /* Pheromone marker targeting (2026-10-08, same-day continuation) -- a thrown marker can
           recruit a zombie that has no hero lock at all (BIG_O/NORTHSTAR.md section 10's own "lure
           from a distance" framing); zombies_pheromone_should_steer_to_marker (PARENA, see this
           file's own prototype comment near the top) is the real decision of whether the hero lock
           above wins instead -- deliberately checked AFTER the hero block so has_target already
           reflects whichever the hero-sense computed, and BEFORE zombie_tick_dt below so a marker
           can legitimately drive mood escalation the exact same way hero-sensing already does (BIG_O's
           own v0 "escalates it to FRENZIED" behavior). No change to z->lock_until_ms here: a marker is
           a stationary world object re-checked fresh every tick via pheromone_find_nearest, it needs
           no memory of its own the way a moving hero does. */
        if (wander_mode) {
            pheromone_marker_expire(g_pheromone_markers, PHEROMONE_MAX, now_ms);
            int mslot = wai_nearest_marker_slot(zp->x, zp->z, WITNESS_AI_PHEROMONE_DETECTION_RADIUS);
            if (mslot >= 0 && zombies_pheromone_should_steer_to_marker(has_target)) {
                hdx = g_pheromone_markers[mslot].x - zp->x;
                hdz = g_pheromone_markers[mslot].z - zp->z;
                hdist = sqrtf(hdx * hdx + hdz * hdz);
                has_target = 1;
                /* A lure FEEDS. Without this a canister was a pure steering override: it walked a
                   horde around the map and left it exactly as harmless as it found it. Rate is
                   per second against the real tick delta, clamped so a hitch cannot teleport the
                   meter to 1.0 in one frame. */
                float mdt = z->last_tick_ms ? (float)(now_ms - z->last_tick_ms) / 1000.0f : 0.05f;
                if (mdt < 0.0f) mdt = 0.0f;
                if (mdt > 0.5f) mdt = 0.5f;
                z->zstate.hunger += WITNESS_AI_PHEROMONE_HUNGER_PER_SEC * mdt;
                if (z->zstate.hunger > 1.0f) z->zstate.hunger = 1.0f;
                z->zstate.aggression += WITNESS_AI_PHEROMONE_AGGRESSION_PER_SEC * mdt;
                if (z->zstate.aggression > 1.0f) z->zstate.aggression = 1.0f;
                /* ...and it remembers whose it was, which is what buys the thrower its window. */
                if (g_pheromone_owner1[mslot] > 0) {
                    z->pher_owner_pid1 = g_pheromone_owner1[mslot];
                    z->pher_grace_until_ms = now_ms + WITNESS_AI_PHEROMONE_GRACE_MS + g_pheromone_grace_bonus_ms;
                }
            }
        }
        /* Hunger infighting: with the hero out of sense, a STARVING zombie (or one that was just
           bitten) goes for the nearest zombie / citizen / Man instead of wandering. It holds that
           prey for up to 10 s, bites on contact (feeding itself), and the victim fights back. A
           prey inside arm's reach beats a pheromone pull -- a horde piled on a canister turns on
           itself. */
        if (wander_mode && !targeting_hero && !z->owner) {
            /* "attack the player and the citizens when they are hungry or aggressive" -- one
               PARENA decision over both meters, so the aggression a pheromone canister feeds is a
               real targeting input and not just a number that sat there climbing. */
            int hungry_or_angry = zombies_pheromone_should_hunt((int)(z->zstate.hunger * 1000.0f),
                                                               (int)(z->zstate.aggression * 1000.0f));
            int grudge = z->grudge_pid1 && (int)(z->grudge_until_ms - now_ms) > 0;
            /* somebody walks by: now and then that is what it wants */
            if (!z->prey_pid1 && s->game_mode == MODE_ZOMBIES && (int)(now_ms - z->person_ms) >= 0) {
                z->person_ms = now_ms + (unsigned int)folk_prey_look_ms();
                int near_one = 0; float best = (float)(folk_prey_u() * folk_prey_u());
                for (int ci = 0; ci < WITNESS_AI_MAX_CITIZENS; ci++) {
                    if (!g_citizens[ci].active) continue;
                    PlayerState *o = &s->players[g_citizens[ci].player_id];
                    float ox = o->x - zp->x, oz = o->z - zp->z, d2 = ox * ox + oz * oz;
                    if (o->state == STATE_DEAD || o->in_vehicle || o->scene_id != zp->scene_id || fabsf(o->y - zp->y) > 9.0f || d2 >= best) continue;
                    best = d2; near_one = g_citizens[ci].player_id;
                }
                if (near_one && (int)(zrand() % 100u) < folk_prey_pct(g_noses_on)) {
                    z->prey_pid1 = near_one + 1; z->prey_until_ms = now_ms + (unsigned int)folk_prey_ms();
                    if (z->zstate.mood < ZOMBIE_MOOD_HUNTING) z->zstate.mood = ZOMBIE_MOOD_HUNTING;
                }
            }
            if (!grudge) z->grudge_pid1 = 0;
            if (z->prey_pid1) {
                PlayerState *pp = &s->players[z->prey_pid1 - 1];
                float ddx = pp->x - zp->x, ddz = pp->z - zp->z;
                int keep = pp->active && pp->state != STATE_DEAD && pp->scene_id == zp->scene_id &&
                           ddx * ddx + ddz * ddz <= (WITNESS_AI_ZOMBIE_PREY_RADIUS * 1.5f) * (WITNESS_AI_ZOMBIE_PREY_RADIUS * 1.5f) &&
                           (int)(z->prey_until_ms - now_ms) > 0 &&
                           !(grace_hero && z->prey_pid1 == 1); /* never keep MY hero as prey in my window */
                if (!keep) z->prey_pid1 = 0;
            }
            if (!z->prey_pid1 && (hungry_or_angry || grudge)) {
                int pid = wai_find_prey(s, z->player_id, grudge ? z->grudge_pid1 - 1 : -1,
                                        WITNESS_AI_ZOMBIE_PREY_RADIUS, grace_hero || g_noses_on ? 0 : -1);      /* (STORY: a hungry one does not find you by hunger alone) */
                if (pid > 0) {
                    z->prey_pid1 = pid + 1;
                    z->prey_until_ms = now_ms + 10000u;
                    zombie_get_agitated(&z->zstate, now_ms);
                }
            }
            if (z->prey_pid1) {
                PlayerState *pp = &s->players[z->prey_pid1 - 1];
                float pdx = pp->x - zp->x, pdz = pp->z - zp->z, pd = sqrtf(pdx * pdx + pdz * pdz);
                if (!has_target || pd <= WITNESS_AI_ZOMBIE_MELEE_RANGE * 2.0f) {
                    hdx = pdx; hdz = pdz; hdist = pd;
                    has_target = 1;
                }
            }
        }
        if (g_wai_foe) {   /* the player's own horde: it turns on them (witness_ai_set_foe_hook) */
            float fx, fz;
            if (g_wai_foe(s, z->player_id, hero_live ? sqrtf((hero_p->x - zp->x) * (hero_p->x - zp->x) + (hero_p->z - zp->z) * (hero_p->z - zp->z)) : 1.0e9f, &fx, &fz)) {
                hdx = fx - zp->x; hdz = fz - zp->z; hdist = sqrtf(hdx * hdx + hdz * hdz);
                has_target = 1; targeting_hero = 0;
                if (z->zstate.mood < ZOMBIE_MOOD_HUNTING) z->zstate.mood = ZOMBIE_MOOD_HUNTING;
            }
        }
        /* ---- THE OG TRAIN-MODE NET (zombie_brain.h). One forward pass over the 8 features
           shank_brain_horde.pth was trained on, fed from THIS body's own frame and shaped by its
           class (PARENA/stdlib/shankpit/zombie_brain_rules.prn). It produces an INTENT and nothing
           more: pheromone steering, the hero lock, hunger infighting, the melee range/cooldown/damage
           below and the class's own pace all still decide what actually happens.

           Off in MODE_SURVIVAL (its zombies are a different, slower thing) and behind
           SHANKPIT_ZOMBIE_BRAIN=0, and `used_net == 0` leaves the hand-tuned chase exactly as it was --
           there is one implementation of the old behaviour, not two. */
        ZombieIntent brain;
        memset(&brain, 0, sizeof brain);
        ZombieProfile brain_prof = wai_zombie_profile_of(z);
        {
            static int brain_env = -1;
            if (brain_env < 0) {
                const char *e = getenv("SHANKPIT_ZOMBIE_BRAIN");
                brain_env = (e && *e) ? atoi(e) : 1;
            }
            zombie_brain_enabled = brain_env && (s->game_mode == MODE_ZOMBIES);
            ZombieBrainCtx bctx;
            bctx.x = zp->x;
            bctx.z = zp->z;
            bctx.yaw_deg = zp->yaw;
            bctx.health_frac = (brain_prof.max_health > 0)
                                   ? (float)zp->health / (float)brain_prof.max_health
                                   : 0.0f;
            bctx.target_x = zp->x + hdx;
            bctx.target_z = zp->z + hdz;
            bctx.target_dist = has_target ? hdist : 1.0e9f;
            bctx.cls = z->cls;
            bctx.level = z->level;
            if (has_target) brain = zombie_brain_think(&bctx);   /* everything below reads it only then */
        }
        z->target_dist = has_target ? hdist : 1.0e9f; /* see the movement pass's breach-vs-route test */
        {
            float dt = z->last_tick_ms ? (float)(now_ms - z->last_tick_ms) / 1000.0f : 0.05f;
            if (dt > 1.0f) dt = 1.0f;
            z->last_tick_ms = now_ms;
            ZombieMood prev_mood = z->zstate.mood;
            zombie_tick_dt(&z->zstate, now_ms, has_target, dt);
            /* REFLUX_ACTION_ZOMBIE_MOOD_ESCALATED -- the exact instant this zombie becomes a real
               "loud event" (witness_live_zombie_is_witnessable_event's own HUNTING/FRENZIED gate),
               fired once on the DORMANT/AGITATED -> HUNTING/FRENZIED edge, not every tick it stays
               there. Founder real-time 2026-10-08: "we need it all evented with reflux." */
            if (prev_mood < ZOMBIE_MOOD_HUNTING && z->zstate.mood >= ZOMBIE_MOOD_HUNTING) {
                reflux_dispatch(REFLUX_ACTION_ZOMBIE_MOOD_ESCALATED, z->player_id, (int)z->zstate.mood, 0);
            }
        }

        if (z->owner && !has_target) {   /* at heel: a place of its own round where its owner wants it */
            const WaiHordeOrder *o = &g_horde_orders[z->owner];
            float a = (float)z->player_id * 2.399f, rr = 7.0f + (float)(z->player_id % 4) * 2.5f;
            float gx = o->x + sinf(a) * rr - zp->x, gz = o->z + cosf(a) * rr - zp->z, gd = sqrtf(gx * gx + gz * gz);
            z->target_dist = 500.0f;   /* it plans a way round walls, it does not claw through them */
            g_wai_breach[z->player_id] = 0;
            zp->in_strafe = 0.0f;
            if (gd > 4.0f) { zp->yaw = wai_chase_bearing(zp, gx, gz); zp->in_fwd = gd > 20.0f ? 0.95f : 0.5f; } else zp->in_fwd = 0.0f;
            continue;
        }
        if (wander_mode && !has_target) {
            /* Wander legs of 3-7 s: a random heading, ~30% of them standing still (less when hungry);
               when hunger >= 0.4 a leg is aimed at the hero with probability = hunger. */
            if (z->wander_until_ms == 0 || (int)(now_ms - z->wander_until_ms) >= 0) {
                unsigned int h = now_ms * 2654435761u + (unsigned int)z->player_id * 40503u;
                h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
                float hunger = z->zstate.hunger;
                z->wander_yaw = (float)(h % 360u) - 180.0f;
                z->wander_pause = (int)((h >> 9) % 100u) < (int)(30.0f * (1.0f - hunger));
                if (hero_live && hunger >= 0.4f && !(g_noses_on && !g_noses.scent) && (int)((h >> 17) % 100u) < (int)(hunger * 100.0f)) {
                    z->wander_yaw = atan2f(hdx, hdz) * (180.0f / 3.14159f) + (float)((int)((h >> 5) % 61u) - 30);
                    z->wander_pause = 0;
                }
                else if (hunger >= WITNESS_AI_ZOMBIE_STARVING_HUNGER) {
                    /* starving: smell the nearest zombie / citizen / Man much further out than it
                       can bite, and drift toward it (a wider "scent" than the 45-unit hunt radius) */
                    int sp = wai_find_prey(s, z->player_id, -1, WITNESS_AI_ZOMBIE_PREY_RADIUS * 3.0f,
                                           grace_hero || g_noses_on ? 0 : -1);
                    if (sp > 0) {
                        z->wander_yaw = atan2f(s->players[sp].x - zp->x, s->players[sp].z - zp->z) * (180.0f / 3.14159f) +
                                        (float)((int)((h >> 5) % 41u) - 20);
                        z->wander_pause = 0;
                    }
                }
                z->wander_until_ms = now_ms + 3000u + (h >> 20) % 4000u;
            }
            zp->in_fwd = z->wander_pause ? 0.0f : (z->zstate.mood == ZOMBIE_MOOD_AGITATED ? 0.4f : 0.22f);
            if (!z->wander_pause) zp->yaw = z->wander_yaw;
            g_wai_breach[z->player_id] = 0;
            continue;
        }

        /* right over you, or under you, a storey off: that is not there yet (test-bigo-campus-life, 2026-12-30: it stood on the floor above the vault for ever). If the host knows a
           way round, by the stairs, it is still on it. And a CLIMBER, who goes straight at you and up what is in between, has the stairs too when you are below it */
        int storey = 0, down = wai_climbs(z) && hero_p->y < zp->y + 1.5f && (hero_p->y < zp->y - 7.0f || (g_known_ms[z->player_id] && now_ms - g_known_ms[z->player_id] < 200u));      /* (and all the way down: half way it turned round and went up again) */
        /* (and under a ceiling it cannot go straight at you: 1 of them in 12 stood under your feet for ever, 2027-01-01.) Nowhere in two seconds: the other way for a while, the stairs or straight */
        int round = 0;      /* it goes by the way there is, whether all of it is clear or not */
        if (wander_mode && targeting_hero && has_target && wai_climbs(z)) {
            float mx = zp->x - z->at_x, my = zp->y - z->at_y, mz = zp->z - z->at_z;
            if (!z->at_ms || mx * mx + my * my + mz * mz > 2.0f * 2.0f || (hdist <= WITNESS_AI_ZOMBIE_MELEE_RANGE && fabsf(hero_p->y - zp->y) < 7.0f)) { z->at_ms = now_ms ? now_ms : 1u; z->at_x = zp->x; z->at_y = zp->y; z->at_z = zp->z; }
            else if (now_ms - z->at_ms > 2000u) { z->other_ms = z->other_ms && (int)(z->other_ms - now_ms) > 0 ? 0u : (now_ms + 25000u) | 1u; z->at_ms = 0; z->best_ms = 0; }
            /* ...nor any nearer in four (it went up a wall, over, down again under your feet, and up the same wall) */
            float off = hdist + 3.0f * fabsf(hero_p->y - zp->y); if (z->other_ms && (int)(z->other_ms - now_ms) > 0) { down = !down; round = down; z->best_ms = 0; }
            else if (!z->best_ms || off < z->best - 1.0f || off < 12.0f) { z->best_ms = now_ms ? now_ms : 1u; z->best = off; }
            else if (!down && now_ms - z->best_ms > 4000u) { z->other_ms = (now_ms + 25000u) | 1u; z->best_ms = 0; }
            if (z->at_ms && now_ms - z->at_ms > 1000u && zp->on_ground && fabsf(hero_p->y - zp->y) < 7.0f) zp->vy = 0.5f;      /* held up by a step: over it */
        }
        if (wander_mode && targeting_hero && has_target && (down || (!wai_climbs(z) && hdist <= WITNESS_AI_ZOMBIE_MELEE_RANGE && fabsf(hero_p->y - zp->y) >= 7.0f))) {
            (void)wai_chase_bearing(zp, hdx, hdz); storey = g_way_known;
        }

        /* Chase via the SAME generic accelerate() pipeline story_ai.c's own bots already move
           through -- local_game.h's per-player loop applies p->in_fwd/p->yaw for any active i>0
           player in MODE_STORY, no separate movement system needed here. */
        if (has_target && (z->zstate.mood == ZOMBIE_MOOD_HUNTING || z->zstate.mood == ZOMBIE_MOOD_FRENZIED ||
                           brain.attack) &&
            (hdist > WITNESS_AI_ZOMBIE_MELEE_RANGE || storey || round)) {
            /* A RUNNER closes faster than a WALKER and a BRUTE lumbers -- the class's own pace
               (move_permille, 1000 = the old single zombie's speed). */
            float class_speed = (float)brain_prof.move_permille / 1000.0f;
            if (brain.used_net) {
                /* THE NET'S STEERING. Yaw is a RATE now rather than a snap to the target bearing, capped by
                   the class's own turn limit (a BRUTE physically cannot pivot like a RUNNER), and forward is
                   the net's own choice scaled by the class's pace. Two zombies of one class disagree because
                   their observations differ; two classes disagree because one observation is read
                   differently. That is the "dynamic" being bought, and it costs one forward pass. */
                /* THE BEARING STILL DECIDES WHERE, THE NET DECIDES HOW -- see zombie_brain.h's own mapping
                   note for the measurement behind this split (fed raw, the net walks a zombie backwards). So
                   the heading stays the target bearing, which converges, and the net's yaw arrives as a
                   class-capped weave on top of it; its forward channel is a commitment in 0.55..1. */
                zp->yaw = wai_chase_bearing(zp, hdx, hdz);
                if (!g_way_known) zp->yaw += brain.yaw_delta_deg;      /* (no weaving in a doorway) */
                zp->in_fwd = brain.fwd * class_speed;
                zp->in_strafe = g_way_known ? 0.0f : brain.strafe;
                /* the net may commit from AGITATED, before the mood arc would have -- "already charging" is
                   a thing the hand-tuned chase could not express, and it is what makes a lunge feel decided */
                if (brain.attack && z->zstate.mood < ZOMBIE_MOOD_HUNTING) {
                    zombie_get_agitated(&z->zstate, now_ms);
                }
            } else {
                zp->yaw = wai_chase_bearing(zp, hdx, hdz);
                zp->in_fwd = ((z->zstate.mood == ZOMBIE_MOOD_FRENZIED) ? 1.0f : 0.7f) * class_speed;
            }
            if (storey && zp->in_fwd < 0.55f * class_speed) zp->in_fwd = 0.55f * class_speed;
            g_known_ms[z->player_id] = g_way_known ? now_ms : 0u;
            if (g_way_known || (!targeting_hero && hdist < 11.0f)) {      /* a runner went round and round whoever stood still, or a doorway, four units off, and never got there: what is not the way it faces goes out of its stride */
                float nx = sinf(zp->yaw * 0.0174533f), nz = cosf(zp->yaw * 0.0174533f), on = zp->vx * nx + zp->vz * nz, sx = zp->vx - nx * on, sz = zp->vz - nz * on;
                zp->vx -= sx * 0.35f; zp->vz -= sz * 0.35f; if (on < 0) { zp->vx -= nx * on * 0.35f; zp->vz -= nz * on * 0.35f; }
            }
            if (g_noses_on && targeting_hero && !wai_climbs(z)) { zp->in_fwd *= (float)g_noses.pace_pct * 0.01f; zp->in_strafe *= (float)g_noses.pace_pct * 0.01f; }
            if (wai_climbs(z) && targeting_hero && !storey && !round) { wai_climb(s, z, zp, hero_p, hdx, hdz, now_ms); continue; }
            g_wai_breach[z->player_id] = (unsigned char)wai_zombie_breach(s, zp, z->player_id, now_ms);
            if (!g_wai_breach[z->player_id] && zp->anim_override == 1) zp->anim_override = 0;
        } else {
            zp->in_fwd = 0.0f;
            g_wai_breach[z->player_id] = 0;
        }

        /* Melee: real, direct hero damage on contact, same shield-then-health order and
           STORY_PHASE_FAILED-on-death handling story_boss_tick's own attack block already
           establishes -- a zombie is a real, second source of lethal threat in VOXWORLD now, not
           just a background prop. targeting_hero (not just has_target) guards this -- a zombie
           that's merely standing on a thrown marker's own (x,z) must never register as hdist to
           the hero being in range. */
        /* ...and the net can commit a lunge the mood arc has not caught up to yet (brain.attack). Range,
           cooldown and damage are untouched: the net decides WHEN, the rules decide WHAT HAPPENS. */
        if (targeting_hero && has_target &&
            (z->zstate.mood == ZOMBIE_MOOD_HUNTING || z->zstate.mood == ZOMBIE_MOOD_FRENZIED || brain.attack) &&
            hdist <= WITNESS_AI_ZOMBIE_MELEE_RANGE * (zp->body_scale > 1.0f ? zp->body_scale : 1.0f) &&
            (!wander_mode || fabsf(hero_p->y - zp->y) < 7.0f) &&   /* not through the floor of the roof you are on */
            now_ms - z->last_attack_ms >= WITNESS_AI_ZOMBIE_ATTACK_COOLDOWN_MS) {
            z->last_attack_ms = now_ms;
            zombie_get_agitated(&z->zstate, now_ms); /* landing a hit is a real stimulus */
            if (g_guard_hook && g_guard_hook(s, z->player_id, wai_zombie_profile_of(z).melee_damage, now_ms)) continue;
            z->zstate.hunger -= WITNESS_AI_ZOMBIE_FEED_HUNGER; /* ...and a feeding one */
            if (z->zstate.hunger < 0.0f) z->zstate.hunger = 0.0f;
            witness_ai_hero_melee_hit(s, hero_p, wai_zombie_profile_of(z).melee_damage * (g_noses_on ? g_noses.bite_pct : 100) / 100, hdx, hdz, now_ms);
            g_strain_bites[z->strain]++;
        }
    }

    /* Infighting bites -- resolved after movement so every zombie's chase this tick is in. */
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        WitnessAiZombie *z = &g_zombies[i];
        if (!z->active || !z->prey_pid1 || z->held_until_ms) continue;
        PlayerState *zp = &s->players[z->player_id], *pp = &s->players[z->prey_pid1 - 1];
        if (zp->state == STATE_DEAD || pp->state == STATE_DEAD) { z->prey_pid1 = 0; continue; }
        if (z->zstate.mood != ZOMBIE_MOOD_HUNTING && z->zstate.mood != ZOMBIE_MOOD_FRENZIED) continue;
        float dx = pp->x - zp->x, dz = pp->z - zp->z;
        if (dx * dx + dz * dz > WITNESS_AI_ZOMBIE_MELEE_RANGE * WITNESS_AI_ZOMBIE_MELEE_RANGE) continue;
        if (now_ms - z->last_prey_bite_ms < WITNESS_AI_ZOMBIE_ATTACK_COOLDOWN_MS) continue;
        z->last_prey_bite_ms = now_ms;
        z->zstate.hunger -= WITNESS_AI_ZOMBIE_PREY_FEED;
        if (z->zstate.hunger < 0.0f) z->zstate.hunger = 0.0f;
        int vpid = z->prey_pid1 - 1;
        int killed = wai_npc_damage(s, vpid, WITNESS_AI_ZOMBIE_PREY_DAMAGE, dx, dz, now_ms);
        printf("[INFIGHT] zombie %d bit %d%s\n", z->player_id, vpid, killed ? " (killed)" : "");
        WitnessAiZombie *vz = wai_zombie_by_pid(vpid);
        if (vz && !killed) { /* a bitten zombie turns on its attacker */
            vz->grudge_pid1 = z->player_id + 1;
            vz->grudge_until_ms = now_ms + 8000u;
            zombie_get_agitated(&vz->zstate, now_ms);
        }
        if (killed) {
            WitnessAiCitizen *was = wai_citizen_by_pid(vpid);
            if (was) was->turn_ms = now_ms + (unsigned int)folk_turn_ms((int)(zrand() % 100u));
            z->prey_pid1 = 0;
            z->zstate.hunger -= 0.3f;
            if (z->zstate.hunger < 0.0f) z->zstate.hunger = 0.0f;
        }
    }

    /* Citizen flee: runs away from the nearest HUNTING/FRENZIED zombie within
       WITNESS_AI_CITIZEN_FLEE_RADIUS, independent of (and faster-reacting than) the witness_sim
       state-machine escalation below -- that state machine drives the narrative, this drives what
       the player actually sees the citizen's body do. Closes this file's own "no movement/wander
       AI" scope cut for citizens. */
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        WitnessAiCitizen *c = &g_citizens[i];
        if (!c->active) continue;
        PlayerState *cp = &s->players[c->player_id];
        if (cp->state == STATE_DEAD) {
            cp->in_fwd = 0.0f;
            /* forget the body: skip doesn't tick it, and a slot reused by a zombie must never be
               driven by a citizen's leftover slide/jump (citizen_actor.h's g_actors[slot]) */
            citizen_actor_tick(c->player_id, cp, 0, 0.0f, 0.0f, now_ms);
            continue;
        }

        float away_dx = 0.0f, away_dz = 0.0f, best = 1.0e9f;
        int fleeing = 0;
        /* Any hunting zombie, not just one inside flee range: citizen_actor.h's policy wants to know
           how close the nearest problem is even when the body is not running from it yet. -1 = none. */
        float nearest_d2 = -1.0f;
        /* ...and WHICH WAY it is, because the fight plan steers by the bearing: a dodge steps off
           the line of a swing, a cover keeps the zombie in front while it gives ground, and a
           retreat turns away from it. Distance alone cannot express any of those. */
        float nearest_dx = 0.0f, nearest_dz = 0.0f;
        /* The street (PARENA folk_rules): one that hunts is heard from a long way off, and one that only stands there is reason enough
           from nearer. (Until 2026-12-25 they let a quiet one walk right up to them, and STORY's are quiet nearly always.) */
        int street = s->game_mode == MODE_ZOMBIES;
        float hears = street ? (float)folk_hears_u() : WITNESS_AI_CITIZEN_FLEE_RADIUS, sees = street ? (float)folk_sees_u() : 0.0f;
        for (int zi = 0; zi < WITNESS_AI_MAX_ZOMBIES; zi++) {
            WitnessAiZombie *z = &g_zombies[zi];
            if (!z->active) continue;
            int hunts = z->zstate.mood == ZOMBIE_MOOD_HUNTING || z->zstate.mood == ZOMBIE_MOOD_FRENZIED;
            if (!hunts && !street) continue;
            PlayerState *zp = &s->players[z->player_id];
            if (zp->state == STATE_DEAD || zp->scene_id != cp->scene_id) continue;
            float dx = cp->x - zp->x, dz = cp->z - zp->z;
            float d2 = dx * dx + dz * dz, reach = hunts ? hears : sees;
            if (hunts && (nearest_d2 < 0.0f || d2 < nearest_d2)) {
                nearest_d2 = d2;
                nearest_dx = -dx;   /* dx above is citizen - zombie; the actor wants TOWARD it */
                nearest_dz = -dz;
            }
            if (d2 > reach * reach) continue;
            /* away from all of them, the nearest most */
            float d = sqrtf(d2) + 0.1f; away_dx += dx / (d * d); away_dz += dz / (d * d); fleeing = 1;
            if (d2 < best) best = d2;
        }
        if (street && c->brain.archetype != NPC_ARCHETYPE_THE_MEN) {
            if (fleeing) {
                if (!c->run_ms || (int)(c->run_ms - now_ms) <= 0) c->fright_ms = now_ms;
                c->run_ms = now_ms + (unsigned int)folk_calm_ms(); c->run_dx = away_dx; c->run_dz = away_dz;
            } else if (!c->run_ms || (int)(c->run_ms - now_ms) <= 0) {
                c->run_ms = c->fright_ms = 0;
                for (int k = 0; k < WITNESS_AI_MAX_CITIZENS && !c->run_ms; k++) {      /* somebody runs past: so does this one */
                    const WitnessAiCitizen *o = &g_citizens[k];
                    if (o == c || !o->active || !o->fright_ms || (int)(o->run_ms - now_ms) <= 0) continue;
                    float ox = s->players[o->player_id].x - cp->x, oz = s->players[o->player_id].z - cp->z, near_ = (float)folk_shout_u();
                    if (ox * ox + oz * oz > near_ * near_) continue;
                    c->run_ms = now_ms + (unsigned int)folk_calm_ms(); c->run_dx = o->run_dx; c->run_dz = o->run_dz;
                }
            }
            fleeing = c->run_ms != 0; away_dx = c->run_dx; away_dz = c->run_dz;
        }

        cp->anim_override = 0;
        if (fleeing) {
            float al = sqrtf(away_dx * away_dx + away_dz * away_dz) + 1.0e-6f;
            away_dx /= al; away_dz /= al;
            cp->yaw = atan2f(away_dx, away_dz) * (180.0f / 3.14159f);
            if (street) {      /* down the street if that is anywhere near away; and nobody runs through whoever chases them */
                float by = wai_chase_bearing(cp, away_dx * 90.0f, away_dz * 90.0f), rad = by * 0.0174533f;
                if (sinf(rad) * away_dx + cosf(rad) * away_dz > 0.25f) cp->yaw = by;
            }
            cp->in_fwd = street ? (float)folk_run_pct(c->fright_ms ? (int)(now_ms - c->fright_ms) : 0) * 0.01f : 0.85f;
            c->life.goal_until_ms = 0; c->life.home_x = cp->x; c->life.home_z = cp->z;      /* and is not going back there */
        } else if (s->game_mode == MODE_ZOMBIES && c->brain.archetype != NPC_ARCHETYPE_THE_MEN) {
            /* Sandbox wander is now an actual life (citizen_life.h): a persona with a path -- a
               crafter working its own corner, a trader between posts, a duelist looking for
               trouble, an endgame player on a long trip to the one place worth being -- walking to
               where it means to be. A spy picks vantage points and holds them. Fleeing (above)
               still wins: a citizen in a fight runs before it lives its afternoon. */
            const PlayerState *bp = c->buddy1 ? &s->players[c->buddy1 - 1] : NULL;
            const WitnessAiCitizen *bc = bp ? wai_citizen_by_pid(c->buddy1 - 1) : NULL;
            if (bp && (!bc || !bp->active || bp->state == STATE_DEAD || bc->buddy1 != c->player_id + 1)) { c->buddy1 = 0; bp = NULL; }
            if (bp && c->player_id > c->buddy1 - 1) {      /* the one who walks beside: abreast, at the other's pace */
                float rad = bp->yaw * 0.0174533f, gap = (float)folk_pair_gap_cu() * 0.01f;
                float gx = bp->x + cosf(rad) * gap - cp->x, gz = bp->z - sinf(rad) * gap - cp->z, gd = sqrtf(gx * gx + gz * gz);
                if (gd > 45.0f) c->buddy1 = 0;             /* lost them */
                if (bp->in_fwd > 0.02f || gd > gap * 1.6f) {
                    cp->yaw = gd > 1.2f ? atan2f(gx + sinf(rad) * 6.0f, gz + cosf(rad) * 6.0f) * (180.0f / 3.14159f) : bp->yaw;
                    cp->in_fwd = bp->in_fwd + (gd > 1.2f ? (gd - 1.2f) * 0.05f : 0.0f); if (cp->in_fwd > 0.7f) cp->in_fwd = 0.7f;
                } else cp->in_fwd = 0.0f;
            } else citizen_life_tick(&c->life, cp, now_ms);
            if (bp && cp->in_fwd <= 0.02f) {               /* they stand together: they talk, in turns */
                float bx = bp->x - cp->x, bz = bp->z - cp->z;
                if (bx * bx + bz * bz < 7.0f * 7.0f) {
                    cp->yaw = atan2f(bx, bz) * (180.0f / 3.14159f);
                    if ((((now_ms / 2600u) ^ (unsigned int)(c->player_id > c->buddy1 - 1)) & 1u) != 0u) cp->anim_override = WITNESS_AI_ANIM_TALK;
                }
            }
        } else {
            cp->in_fwd = 0.0f;
        }

        /* What the body does about it (citizen_actor.h + PARENA citizen_actor_rules.prn): jump,
           crouch, slide, slide-jump, draw and fire. It writes the SAME input fields a human writes
           (in_jump / crouching / in_shoot / current_weapon), so the shared update_entity physics in
           local_game.h is what actually moves the citizen -- there is no second movement system.
           MODE_ZOMBIES only: MODE_STORY's population is scripted and its bodies belong to story_ai.c,
           and MODE_SURVIVAL's are the wave enemies, not bystanders. */
        if (s->game_mode == MODE_ZOMBIES) {
            int threat = (nearest_d2 >= 0.0f) ? 1 : 0;
            if (c->blade) citizen_actor_release(c->player_id);      /* a swordsman's hands and feet are his own (wai_man_blade) */
            else citizen_actor_tick(c->player_id, cp, threat, nearest_dx, nearest_dz, now_ms);
        }
    }

    wai_turn(s, now_ms);

    /* Giant Zombie Bug tick + real "eat a nearby zombie" consumption -- gated by
       witness_ai_bug_command_authorized's own real "The Men hold the key" check. */
    {
        int live_bugs = 0;
        for (int i = 0; i < WITNESS_AI_MAX_GIANT_BUGS; i++) if (g_giant_bugs[i].active) live_bugs++;
        int authorized = g_bugs_unleashed || witness_ai_bug_command_authorized();   /* BIG_O's city: feral, no keyholder */
        float perceive = g_bug_perception_m > 0.0f ? g_bug_perception_m : WITNESS_AI_BUG_PERCEPTION_RADIUS;

        for (int i = 0; i < WITNESS_AI_MAX_GIANT_BUGS; i++) {
            WitnessAiGiantBug *bug = &g_giant_bugs[i];
            if (!bug->active) continue;
            PlayerState *bp = &s->players[bug->player_id];
            if (bp->state == STATE_DEAD) { bp->in_fwd = 0.0f; continue; } /* real, permanent kill --
                same "corpse stays, no respawn" convention as zombies/citizens above. */

            /* Real pain feedback: the player could already shoot a bug (generic hitscan, no role
               exclusion), but nothing ever fed that damage into GiantBugState.pain before this --
               giant_bug_attack_drive/flee_drive had a real input that never moved. No precise
               damage-source hook exists yet, so this is a real, honest proxy: any health drop
               since last tick becomes pain, same 0..1 scale every other bstate field uses. */
            if (bp->health < bug->last_health) {
                float hurt = (float)(bug->last_health - bp->health) / 100.0f;
                bug->bstate.pain += hurt;
                if (bug->bstate.pain > 1.0f) bug->bstate.pain = 1.0f;
            }
            bug->last_health = bp->health;

            int has_target = 0;
            int eaten_zi = -1;
            if (authorized) {
                for (int zi = 0; zi < WITNESS_AI_MAX_ZOMBIES; zi++) {
                    WitnessAiZombie *z = &g_zombies[zi];
                    if (!z->active) continue;
                    PlayerState *zp = &s->players[z->player_id];
                    float dx = zp->x - bp->x, dy = zp->y - bp->y, dz = zp->z - bp->z;
                    if (dx * dx + dy * dy + dz * dz <= WITNESS_AI_BUG_EAT_RADIUS * WITNESS_AI_BUG_EAT_RADIUS) {
                        has_target = 1;
                        eaten_zi = zi;
                        break;
                    }
                }
            }

            giant_bug_tick(&bug->bstate, now_ms, has_target, live_bugs - 1);

            if (eaten_zi >= 0) {
                WitnessAiZombie *prey = &g_zombies[eaten_zi];
                giant_bug_eat_zombie(&bug->bstate, &prey->zstate, now_ms);
                printf("[GIANT BUG] player=%d ate zombie player=%d -- strength=%.2f speed=%.2f\n",
                       bug->player_id, prey->player_id, bug->bstate.strength, bug->bstate.speed);
                /* REFLUX_ACTION_GIANT_BUG_ATE_ZOMBIE -- fired exactly once per real meal, the same
                   instant this entity's own real eat-to-grow mechanic fires, not on a timer.
                   Founder real-time 2026-10-08 continuation: "Giant Zombie Bug/The Men REFLUX
                   events" (EMILY/BACKLOG.md #4450's own named still-open item). */
                reflux_dispatch(REFLUX_ACTION_GIANT_BUG_ATE_ZOMBIE, bug->player_id, prey->player_id, 0);
                prey->active = 0;
                s->players[prey->player_id].active = 0;
            }

            /* Real chase/flee/melee against the hero, PARENA-decided (giant_bug_attack_drive/
               flee_drive), gated by the SAME "The Men hold the key" authorization the eat mechanic
               already uses -- an unauthorized bug stays DORMANT-equivalent for combat too, matching
               this entity's own "leashed asset" design intent rather than inventing a new rule. */
            bp->in_fwd = 0.0f;
            bp->in_strafe = 0.0f;   /* a bug never strafes -- and a reused slot can carry a flanking zombie's strafe (BIG_O
                                       2026-12-21: a fresh bug slid steadily away from the hero, in_fwd 0) */
            if (authorized && hero_live && bp->scene_id == hero_p->scene_id) {
                float bdx = hero_p->x - bp->x, bdz = hero_p->z - bp->z;
                float bdist = sqrtf(bdx * bdx + bdz * bdz);
                int flee_drive = giant_bug_flee_drive(&bug->bstate);
                int attack_drive = giant_bug_attack_drive(&bug->bstate);

                if (bdist <= perceive &&
                    flee_drive >= WITNESS_AI_BUG_FLEE_DRIVE_THRESHOLD && flee_drive > attack_drive) {
                    bp->yaw = atan2f(-bdx, -bdz) * (180.0f / 3.14159f); /* directly away */
                    bp->in_fwd = 0.8f;
                } else if (bdist <= perceive &&
                           attack_drive >= WITNESS_AI_BUG_ATTACK_DRIVE_THRESHOLD) {
                    if (bdist > WITNESS_AI_BUG_MELEE_RANGE) {
                        bp->yaw = atan2f(bdx, bdz) * (180.0f / 3.14159f);
                        /* speed grows permanently from eating zombies (giant_bug_eat_zombie) --
                           a real, live reward for the "if they eat a fast zombie they get faster"
                           founder ask, now visible in how hard this bug is to outrun. */
                        bp->in_fwd = 0.6f + 0.1f * (bug->bstate.speed - 1.0f);
                        if (bp->in_fwd > 1.0f) bp->in_fwd = 1.0f;
                    } else if (now_ms - bug->last_attack_ms >= WITNESS_AI_BUG_ATTACK_COOLDOWN_MS) {
                        bug->last_attack_ms = now_ms;
                        /* strength grows permanently the same way -- a bug that has eaten hits
                           harder, a real, live payoff for the same mechanic. */
                        int damage = (int)((float)WITNESS_AI_BUG_BASE_MELEE_DAMAGE * bug->bstate.strength);
                        if (!g_guard_hook || !g_guard_hook(s, bug->player_id, damage, now_ms)) witness_ai_hero_melee_hit(s, hero_p, damage, bdx, bdz, now_ms);
                    }
                }
            }
        }
    }

    for (int zi = 0; zi < WITNESS_AI_MAX_ZOMBIES; zi++) {
        WitnessAiZombie *z = &g_zombies[zi];
        if (!z->active) continue;
        if (!witness_live_zombie_is_witnessable_event(z->zstate.mood)) continue;

        PlayerState *zp = &s->players[z->player_id];
        int count = 0;
        for (int ci = 0; ci < WITNESS_AI_MAX_CITIZENS; ci++) {
            WitnessAiCitizen *c = &g_citizens[ci];
            if (!c->active) continue;
            PlayerState *cp = &s->players[c->player_id];
            if (witness_live_in_range(zp->x, zp->z, cp->x, cp->z, WITNESS_LIVE_DETECTION_RADIUS)) count++;
        }
        if (count == 0) continue;

        for (int ci = 0; ci < WITNESS_AI_MAX_CITIZENS; ci++) {
            WitnessAiCitizen *c = &g_citizens[ci];
            if (!c->active) continue;
            PlayerState *cp = &s->players[c->player_id];
            if (!witness_live_in_range(zp->x, zp->z, cp->x, cp->z, WITNESS_LIVE_DETECTION_RADIUS)) continue;

            WitnessNpc *wn = &g_sim.n[c->npc_index];
            int prev_wstate = wn->state;
            wn->state = witness_live_next_state_for_event(wn->state, count, wn->arrogance, 0);
            /* REFLUX_ACTION_WITNESS_ESCALATED -- fired once on the real edge into {SILENCING,
               ENGAGE}, not every tick a citizen stays there. Deliberately NOT BIG_O/core/
               avian_live.h's own literal BIGO_AVIAN_WITNESS_ESCALATION_MIN=WS_COMPROMISED
               threshold: witness_live_next_state_for_event always passes compromised=0 to
               npc_next_state (by design, see witness_live.h's own doc comment -- "no forced-
               compromise mechanic live here"), and npc_next_state/witness_state's own real,
               checked logic (witness_rules.c) only ever returns WS_COMPROMISED when compromised==1
               -- so that exact threshold is dead/unreachable on this call site (plausibly in
               BIG_O's own original too, since this is the same generated witness_rules.c, "logic
               unchanged"). {SILENCING, ENGAGE} is the real, reachable, already-load-bearing
               threshold in THIS codebase instead: it's the exact same test the dispatch loop
               below already uses to decide a citizen needs The Men. */
            if (prev_wstate != WS_SILENCING && prev_wstate != WS_ENGAGE &&
                (wn->state == WS_SILENCING || wn->state == WS_ENGAGE)) {
                reflux_dispatch(REFLUX_ACTION_WITNESS_ESCALATED, c->player_id, wn->state, 0);
            }
        }
    }

    /* The Men's dispatch/resolution loop -- closes witness_ai.h's own long-standing "no
     * resolution/memory-wipe loop" scope cut. Founder real-time (2026-09-25 follow-up to "add more
     * affordances... citizens reacting all the things"): a citizen escalated to SILENCING/ENGAGE
     * by the loop above previously stayed there FOREVER (witness_live_next_state_for_event's own
     * documented persistence rule) -- nothing in this engine ever called the real resolved=1 path
     * that witness_sim_memory_wipe already implements (phase 2, witness_sim.c, real and tested
     * since before this file existed, just never given a live caller). Each live "The Men" NPC
     * (spawn_human's NPC_ARCHETYPE_THE_MEN, tracked in the same g_citizens[] pool as ordinary
     * citizens) now hunts down the nearest SILENCING/ENGAGE citizen in its own scene within
     * WITNESS_AI_MEN_RESPONSE_RADIUS, walks to it via the same generic accelerate() pipeline every
     * other NPC in this file now uses, and once within WITNESS_LIVE_DISPATCH_ARRIVAL_RADIUS
     * (witness_live.h's own real, previously-unused constant) resolves EVERY hunting citizen in
     * that same zone with one witness_sim_memory_wipe call -- matching witness_sim.c's own real
     * "cleanup crew sweeps a whole zone, not one person at a time" shape (resolve_hunters takes a
     * zone, not an npc index). Idle when nothing needs cleaning up (in_fwd forced to 0), same
     * "stand guard" default the rest of this file's NPCs already fall back to. */
    for (int mi = 0; mi < WITNESS_AI_MAX_CITIZENS; mi++) {
        WitnessAiCitizen *man = &g_citizens[mi];
        if (!man->active || man->brain.archetype != NPC_ARCHETYPE_THE_MEN) continue;
        PlayerState *mp = &s->players[man->player_id];
        if (mp->state == STATE_DEAD) { mp->in_fwd = 0.0f; continue; }
        if (man->blade) mp->in_shoot = mp->in_ability2 = 0;

        /* The Men fight zombies off: the nearest live zombie within WITNESS_AI_MEN_FIGHT_RADIUS is
           closed on and hit in melee. Takes priority over the memory-wipe sweep below. The zombie
           is angered at the Man (grudge) so it fights back. */
        {
            int zbest = -1; float fr = g_orders_on && g_orders.hunt ? 6.0f : WITNESS_AI_MEN_FIGHT_RADIUS;   /* on the hunt: only what is on him */
            float zd2 = fr * fr;
            for (int zi = 0; zi < WITNESS_AI_MAX_ZOMBIES; zi++) {
                if (!g_zombies[zi].active) continue;
                PlayerState *zq = &s->players[g_zombies[zi].player_id];
                if (zq->state == STATE_DEAD || zq->scene_id != mp->scene_id) continue;
                float dx = zq->x - mp->x, dz = zq->z - mp->z, d2 = dx * dx + dz * dz;
                if (d2 <= zd2) { zd2 = d2; zbest = zi; }
            }
            if (zbest >= 0) {
                PlayerState *zq = &s->players[g_zombies[zbest].player_id];
                float dx = zq->x - mp->x, dz = zq->z - mp->z; man->fight_ms = now_ms ? now_ms : 1u;
                mp->yaw = atan2f(dx, dz) * (180.0f / 3.14159f);
                if (zd2 > WITNESS_AI_ZOMBIE_MELEE_RANGE * WITNESS_AI_ZOMBIE_MELEE_RANGE) {
                    mp->in_fwd = 0.8f;
                } else {
                    mp->in_fwd = 0.0f;
                    if (now_ms - man->last_melee_ms >= WITNESS_AI_ZOMBIE_ATTACK_COOLDOWN_MS) {
                        man->last_melee_ms = now_ms;
                        int killed = wai_npc_damage(s, g_zombies[zbest].player_id, WITNESS_AI_MEN_MELEE_DAMAGE, dx, dz, now_ms);
                        printf("[INFIGHT] Man %d hit zombie %d%s\n", man->player_id, g_zombies[zbest].player_id, killed ? " (killed)" : "");
                        if (!killed) {
                            g_zombies[zbest].grudge_pid1 = man->player_id + 1;
                            g_zombies[zbest].grudge_until_ms = now_ms + 8000u;
                            zombie_get_agitated(&g_zombies[zbest].zstate, now_ms);
                        }
                    }
                }
                continue;
            }
        }

        if (g_orders_on) mp->in_strafe = 0.0f;
        if (g_orders_on && g_orders.hunt && hero_live) { man->idle_ms = 0; wai_man_hunt(s, man, mp, now_ms); if (g_orders.together) wai_men_apart(s, man, mp); continue; }
        if (man->hide) wai_man_unhides(man, mp, now_ms);

        int target_ci = -1;
        float best_d2 = WITNESS_AI_MEN_RESPONSE_RADIUS * WITNESS_AI_MEN_RESPONSE_RADIUS;
        float target_dx = 0.0f, target_dz = 0.0f, target_dist = 0.0f;
        for (int ci = 0; ci < WITNESS_AI_MAX_CITIZENS; ci++) {
            WitnessAiCitizen *c = &g_citizens[ci];
            if (!c->active || c->brain.archetype == NPC_ARCHETYPE_THE_MEN) continue;
            int wstate = g_sim.n[c->npc_index].state;
            if (wstate != WS_SILENCING && wstate != WS_ENGAGE) continue;
            PlayerState *cp = &s->players[c->player_id];
            if (cp->state == STATE_DEAD || cp->scene_id != mp->scene_id) continue;
            float dx = cp->x - mp->x, dz = cp->z - mp->z;
            float d2 = dx * dx + dz * dz;
            if (d2 <= best_d2) {
                best_d2 = d2; target_ci = ci; target_dx = dx; target_dz = dz;
                target_dist = sqrtf(d2);
            }
        }

        if (target_ci < 0) { mp->in_fwd = 0.0f; man->men_last_target_pid = -1; if (g_orders_on && hero_live && !mp->in_vehicle) wai_man_leaves(s, man, mp, now_ms); continue; }
        man->idle_ms = 0;

        /* REFLUX_ACTION_MEN_DISPATCHED -- fired once on the real edge where this Man acquires a
           NEW hunt target (no target before, or a different citizen than last tick), not every
           tick spent still closing on the same one. Founder real-time 2026-10-08 continuation:
           "Giant Zombie Bug/The Men REFLUX events" (EMILY/BACKLOG.md #4450). */
        {
            int target_pid = g_citizens[target_ci].player_id;
            if (target_pid != man->men_last_target_pid) {
                reflux_dispatch(REFLUX_ACTION_MEN_DISPATCHED, man->player_id, target_pid, 0);
                man->men_last_target_pid = target_pid;
            }
        }

        if (target_dist <= WITNESS_LIVE_DISPATCH_ARRIVAL_RADIUS) {
            mp->in_fwd = 0.0f;
            int zone = g_sim.n[g_citizens[target_ci].npc_index].zone;
            int resolved_count = witness_sim_memory_wipe(&g_sim, zone);
            if (resolved_count > 0) {
                printf("[THE MEN] player=%d resolved %d hunting NPC(s) in zone=%s\n",
                       man->player_id, resolved_count, witness_sim_zone_name(zone));
                /* REFLUX_ACTION_MEN_RESOLVED -- fired exactly on this real sweep, matching the
                   printf's own existing resolved_count>0 gate (no separate edge-tracking needed:
                   witness_sim_memory_wipe already moves every resolved citizen out of
                   {SILENCING, ENGAGE}, so a zone with nothing left to resolve naturally returns 0
                   on the next sweep instead of re-firing every tick). */
                reflux_dispatch(REFLUX_ACTION_MEN_RESOLVED, man->player_id, resolved_count, zone);
            }
        } else {
            mp->yaw = atan2f(target_dx, target_dz) * (180.0f / 3.14159f);
            mp->in_fwd = 0.75f;
        }
    }

    /* Player-zone trespass check ("costume changes" follow-up). Self-throttled to roughly once
     * per second, matching the ambient sim tick's own cadence above. player_id 0 is always the
     * hero (story_ai.c's own convention, and witness_sim_init's own nplayers=1 slot). */
    if (!g_have_last_player_zone_check || now_ms - g_last_player_zone_check_ms >= 1000u) {
        g_have_last_player_zone_check = 1;
        g_last_player_zone_check_ms = now_ms;
        if (s->scene_id == SCENE_VOXWORLD) {
            PlayerState *hero = &s->players[0];
            float dx = hero->x - WITNESS_AI_LAB_ZONE_CX;
            float dz = hero->z - WITNESS_AI_LAB_ZONE_CZ;
            int in_lab = (dx * dx + dz * dz) <= (WITNESS_AI_LAB_ZONE_RADIUS * WITNESS_AI_LAB_ZONE_RADIUS);
            int zone = in_lab ? ZONE_LAB : ZONE_PUBLIC;
            if (zone != g_player_zone) {
                witness_sim_enter(&g_sim, 0, zone);
                g_player_zone = zone;
            }
        }
    }

    /* "wheelbarrow" carry: trail the carried NPC just behind the hero every tick (same real
     * "pinned to the carrier" shape CTF's own carried_flag_team_id uses, just position instead of
     * a UI flag), then check delivery into the same hardcoded lab circle above. Real, deliberate
     * choice: delivery only checks scene==SCENE_VOXWORLD + the lab circle, same as the zone check
     * above -- there is no other real "lab" location anywhere yet. */
    if (g_carried_id > 0 && g_carried_id < MAX_CLIENTS && s->players[g_carried_id].active) {
        PlayerState *hero = &s->players[0];
        PlayerState *cargo = &s->players[g_carried_id];
        float yaw_rad = hero->yaw * 0.0174533f;
        cargo->x = hero->x - sinf(yaw_rad) * 2.0f;
        cargo->z = hero->z + cosf(yaw_rad) * 2.0f;
        cargo->y = hero->y;
        cargo->vx = cargo->vy = cargo->vz = 0.0f;

        if (s->scene_id == SCENE_VOXWORLD) {
            float dx = cargo->x - WITNESS_AI_LAB_ZONE_CX;
            float dz = cargo->z - WITNESS_AI_LAB_ZONE_CZ;
            if (dx * dx + dz * dz <= WITNESS_AI_LAB_ZONE_RADIUS * WITNESS_AI_LAB_ZONE_RADIUS) {
                printf("[WHEELBARROW] delivered player=%d to the lab (total=%d)\n",
                       g_carried_id, g_lab_deliveries + 1);
                deactivate_managed_player(s, g_carried_id);
                g_carried_id = -1;
                g_lab_deliveries++;
            }
        }
    }

    witness_ai_birds_tick(s, now_ms);

    /* Wall awareness pass -- see wai_avoid_walls. Runs last so it steers whatever heading the
       flee/chase/men/bug logic above settled on. */
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++)
        if (g_citizens[i].active && !g_citizens[i].hide) wai_avoid_walls(&s->players[g_citizens[i].player_id], g_citizens[i].player_id, 0);
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && !g_wai_breach[g_zombies[i].player_id]) {
            /* Breach, or route around? "Zombies shouldnt just walk into walls ... sometimes they
               should but that is when they are trying to break walls down" (founder 2026-10-31).
               This used to pass `g_wall_hit_hook != NULL`, i.e. relentless whenever the host had a
               wall-hit hook installed -- which the real game always does -- so wai_avoid_walls
               skipped route planning for EVERY zombie and the whole horde ground the straight line
               into the nearest face and clawed it from a hundred metres away. Now a zombie only
               means it when its target is close (WITNESS_AI_ZOMBIE_BREACH_TARGET_RANGE); otherwise
               it plans a route exactly the way a citizen already does, and the breach path above
               (g_wai_breach, which skips this pass entirely) stays what it always was: the zombie
               stops, plants, and tears the wall down. */
            /* A zombie with NO target is not breaching anything and has no goal worth planning a
             * path TO: the stuck detector's own "walk 60 m the way I was already facing" detour then
             * just pins its heading, which is what a wandering zombie must never have (found by the
             * 2026-10-31 navigation test: the far-zombie wander test stopped changing heading
             * entirely). It keeps the old straight-line behaviour -- still steering around walls
             * through the fan sweep below, just not planning routes to nowhere. */
            int target_far = g_zombies[i].target_dist > WITNESS_AI_ZOMBIE_BREACH_TARGET_RANGE;
            int has_goal = g_zombies[i].target_dist < 1.0e8f;
            int breach_intent = g_wall_hit_hook != NULL &&
                                (!has_goal || (g_zombies[i].zstate.mood >= ZOMBIE_MOOD_HUNTING && !target_far));
            wai_avoid_walls(&s->players[g_zombies[i].player_id], g_zombies[i].player_id, breach_intent);
        }
    for (int i = 0; i < WITNESS_AI_MAX_GIANT_BUGS; i++)
        if (g_giant_bugs[i].active) wai_avoid_walls(&s->players[g_giant_bugs[i].player_id], g_giant_bugs[i].player_id, 0);
    for (int k = 1; k <= WITNESS_AI_OWNERS_MAX; k++) {
        PlayerState *sp = g_scientists[k] ? &s->players[g_scientists[k]] : NULL;
        if (sp && sp->state == STATE_DEAD) sp->in_fwd = sp->in_strafe = 0.0f;
        else if (sp) wai_avoid_walls(sp, g_scientists[k], 0);
    }
}


/* --- MODE_ZOMBIES day/night population lifecycle (see witness_ai.h) --- */
static unsigned int g_zrng = 0x2545F491u;
static unsigned int zrand(void) { g_zrng ^= g_zrng << 13; g_zrng ^= g_zrng >> 17; g_zrng ^= g_zrng << 5; return g_zrng; }
/* Card #486: is the straight (x,z) line hero -> (x,z) walled off? Sampled every 3 units at ground
   level, same honest "boxes only, no real raycast" model the rest of this file uses. */
static int zombies_hidden_from(const PlayerState *hero, float x, float z) {
    float dx = x - hero->x, dz = z - hero->z, d = sqrtf(dx * dx + dz * dz);
    float eye = g_floor_hook ? hero->y + HUMANOID_EYES : 0.0f;   /* a terraced level: the hero's own eye line */
    for (float t = 3.0f; t < d; t += 3.0f) {
        if (wai_point_blocked(hero->x + dx * (t / d), eye, hero->z + dz * (t / d))) return 1;
    }
    return 0;
}
/* hide != 0: prefer a spot with a building between it and the hero (spawn "behind buildings", out of
   sight), falling back to any open spot if none is found. */
static int zombies_ring_spot_ex(const PlayerState *hero, float rmin, float rmax, int hide, float *ox, float *oz) {
    for (int t = 0; t < (hide ? 40 : 12); t++) {
        float a = (float)(zrand() % 3600u) * (6.2831853f / 3600.0f);
        float r = rmin + (float)(zrand() % 1000u) * 0.001f * (rmax - rmin);
        float x = hero->x + sinf(a) * r, z = hero->z + cosf(a) * r;
        if (g_floor_hook) { float fy; if (!g_floor_hook(x, z, &fy) || wai_point_blocked(x, fy + 2.0f, z)) continue; }
        else if (wai_point_blocked(x, 8.0f, z) || wai_point_blocked(x, 0.0f, z)) continue;
        if (hide && !zombies_hidden_from(hero, x, z)) continue;
        *ox = x; *oz = z; return 1;
    }
    return hide ? zombies_ring_spot_ex(hero, rmin, rmax, 0, ox, oz) : 0;
}
static int zombies_ring_spot(const PlayerState *hero, float rmin, float rmax, float *ox, float *oz) {
    return zombies_ring_spot_ex(hero, rmin, rmax, 0, ox, oz);
}

/* --- the BIG_O sandbox director (founder 2026-12-21: "chunking the map so we can add more enemies closer
   to the player ... more like an action roguelike ... more aggressive zombies and more of them") ---
   The city is cut into 32 m chunks as the player walks (zombie_chunks.c). The director keeps a target number
   of living zombies within ZDIR_REACH chunks of the player (PARENA: by phase, plus a ramp for every two
   minutes this life has lasted), spawns into chunks ZDIR_SPAWN_MIN..ZDIR_SPAWN_MAX rings out -- never the
   player's own block or the one next to it -- weighted by what each chunk can still hold (PARENA: built-up
   blocks hold more, recent kills hold fewer), and recycles living zombies that fell behind past ZDIR_RECYCLE
   rings and are not chasing anyone, so the slots follow the player through the city. */
#define ZDIR_REACH 4
#define ZDIR_SPAWN_MIN 2
#define ZDIR_SPAWN_MAX 4
#define ZDIR_RECYCLE 6
static int zdir_blocked(float x, float z) {
    if (g_floor_hook) {   /* a terraced level: open means the host's street, clear a body's height above its surface */
        float fy;
        return !g_floor_hook(x, z, &fy) || wai_point_blocked(x, fy + 2.0f, z) || wai_point_blocked(x, fy + 5.0f, z);
    }
    return wai_point_blocked(x, 2.0f, z) || wai_point_blocked(x, 8.0f, z);
}
static float zdir_spawn_y(float x, float z) { float fy; return (g_floor_hook && g_floor_hook(x, z, &fy)) ? fy + 1.0f : 8.0f; }
static int g_zdir_spawned, g_zdir_recycled; /* test/debug counters */
int witness_ai_director_spawned(void) { return g_zdir_spawned; }
int witness_ai_director_recycled(void) { return g_zdir_recycled; }

/* a spawn spot inside chunk (cx, cz): open ground; hidden from the hero unless allow_open */
static int zdir_spot_in_chunk(const PlayerState *hero, int cx, int cz, int allow_open, float *ox, float *oz) {
    float fx = 0, fz = 0; int have_open = 0;
    for (int t = 0; t < 10; t++) {
        float x = ((float)cx + (float)(zrand() % 1000u) * 0.001f) * ZCHUNK_SIZE;
        float z = ((float)cz + (float)(zrand() % 1000u) * 0.001f) * ZCHUNK_SIZE;
        if (zdir_blocked(x, z)) continue;
        if (zombies_hidden_from(hero, x, z)) { *ox = x; *oz = z; return 1; }
        if (!have_open) { fx = x; fz = z; have_open = 1; }
    }
    if (allow_open && have_open) { *ox = fx; *oz = fz; return 1; }
    return 0;
}

/* Where the director puts the next zombie. Candidates are the chunks in the spawn band with room left
   (PARENA capacity minus the living zombies already in them); a few weighted draws look for a spot behind a
   building; only if none has cover does it accept open ground, and then only 3+ chunks (96 m+) out, so a
   body never pops into view next to the player. */
typedef struct { int cx, cz, room, ring; } ZdirCand;
static int zdir_pick_spot(ServerState *s, const PlayerState *hero, int hcx, int hcz, int phase, unsigned int now_ms,
                          float *ox, float *oz) {
    enum { N = (2 * ZDIR_SPAWN_MAX + 1) * (2 * ZDIR_SPAWN_MAX + 1) };
    ZdirCand cand[N];
    int live_in[2 * ZDIR_SPAWN_MAX + 1][2 * ZDIR_SPAWN_MAX + 1];
    memset(live_in, 0, sizeof live_in);
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (!g_zombies[i].active) continue;
        PlayerState *zp = &s->players[g_zombies[i].player_id];
        if (zp->state == STATE_DEAD) continue;
        int zcx, zcz;
        zchunk_coord(zp->x, zp->z, &zcx, &zcz);
        int ix = zcx - hcx + ZDIR_SPAWN_MAX, iz = zcz - hcz + ZDIR_SPAWN_MAX;
        if (ix >= 0 && iz >= 0 && ix <= 2 * ZDIR_SPAWN_MAX && iz <= 2 * ZDIR_SPAWN_MAX) live_in[ix][iz]++;
    }
    unsigned int kill_mem = g_kill_mem_override ? g_kill_mem_override : (unsigned int)zombie_director_kill_memory_ms(phase);
    int n = 0, total = 0;
    for (int dx = -ZDIR_SPAWN_MAX; dx <= ZDIR_SPAWN_MAX; dx++)
        for (int dz = -ZDIR_SPAWN_MAX; dz <= ZDIR_SPAWN_MAX; dz++) {
            int ring = zchunk_ring(dx, dz, 0, 0);
            if (ring < ZDIR_SPAWN_MIN) continue;
            ZChunk *c = zchunk_get(hcx + dx, hcz + dz, now_ms);
            zchunk_measure(c, zdir_blocked);
            int room = zombie_director_chunk_capacity(c->density_pct, zchunk_recent_kills(c, now_ms, kill_mem)) -
                       live_in[dx + ZDIR_SPAWN_MAX][dz + ZDIR_SPAWN_MAX];
            if (room <= 0) continue;
            cand[n].cx = hcx + dx; cand[n].cz = hcz + dz; cand[n].room = room; cand[n].ring = ring;
            total += room; n++;
        }
    if (total == 0) return 0;
    for (int draw = 0; draw < 6; draw++) {
        int roll = (int)(zrand() % (unsigned int)total), k = 0;
        while (k < n - 1 && roll >= cand[k].room) { roll -= cand[k].room; k++; }
        if (zdir_spot_in_chunk(hero, cand[k].cx, cand[k].cz, 0, ox, oz)) return 1;
    }
    for (int k = 0; k < n; k++) {
        int j = (int)(zrand() % (unsigned int)n);
        if (cand[j].ring >= 3 && zdir_spot_in_chunk(hero, cand[j].cx, cand[j].cz, 1, ox, oz)) return 1;
    }
    return 0;
}

void witness_ai_zombies_tick(ServerState *s, unsigned int now_ms) {
    if (!s || s->game_mode != MODE_ZOMBIES) return;
    PlayerState *hero = &s->players[0];
    if (!hero->active) return;

    /* The birds are there from day 1: the first call seeds the whole flock, and the flock is
       topped back up whenever one is lost, regardless of time of day. */
    while (witness_ai_bird_count() < 5) {
        float bx = hero->x + (float)((int)(zrand() % 60u) - 30), bz = hero->z + (float)((int)(zrand() % 60u) - 30);
        if (witness_ai_spawn_bird(s, bx, hero->y + 30.0f, bz, now_ms) < 0) break;
    }

    /* A run is one life: death restarts the pressure ramp. */
    if (!g_zrun_started || hero->state == STATE_DEAD) { g_zrun_start_ms = now_ms; g_zrun_started = 1; }
    int minutes = (int)((now_ms - g_zrun_start_ms) / 60000u);

    int phase = (int)day_night_clock_phase(&s->story_clock);
    int want_z = zombie_director_target(phase, minutes) + g_target_bonus;   /* + a host's pressure (BIG_O's run clock) */
    int want_c;
    switch (phase) {
        case DNC_DAWN:  want_c = 5; break;
        case DNC_DAY:   want_c = 8; break;
        case DNC_DUSK:  want_c = 5; break;
        default:        want_c = 2; break; /* night */
    }
    if (g_target_all >= 0) want_z = g_target_all;                          /* STORY: the host says how many */
    if (want_z > WITNESS_AI_MAX_ZOMBIES) want_z = WITNESS_AI_MAX_ZOMBIES;
    int want_m = 2;
    if (g_orders_on) {
        want_c = g_orders.citizens; want_m = g_orders.men;
        /* the street is kept: bodies are cleared, and Men left far behind come round again */
        for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
            WitnessAiCitizen *c = &g_citizens[i];
            if (!c->active) continue;
            PlayerState *cp = &s->players[c->player_id];
            float dx = cp->x - hero->x, dz = cp->z - hero->z, d2 = dx * dx + dz * dz;
            if (cp->state == STATE_DEAD) {
                if (!c->dead_ms) c->dead_ms = now_ms ? now_ms : 1u;
                if (now_ms - c->dead_ms > 15000u || (d2 > 60.0f * 60.0f && now_ms - c->dead_ms > 1000u)) deactivate_managed_player(s, c->player_id);
            } else if (d2 > (cp->in_vehicle ? 420.0f * 420.0f : 220.0f * 220.0f)) deactivate_managed_player(s, c->player_id);
        }
    }

    int hcx, hcz;
    zchunk_coord(hero->x, hero->z, &hcx, &hcz);

    int nz = 0, nc = 0, nm = 0;
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (!g_zombies[i].active || g_zombies[i].owner) continue;   /* an owned horde is on top of the city's own */
        PlayerState *zp = &s->players[g_zombies[i].player_id];
        if (zp->state == STATE_DEAD) continue;
        int zcx, zcz;
        zchunk_coord(zp->x, zp->z, &zcx, &zcz);
        if (zchunk_ring(zcx, zcz, hcx, hcz) <= ZDIR_REACH) nz++;
    }
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) {
        if (!g_citizens[i].active) continue;
        if (g_orders_on && (g_citizens[i].dead_ms || s->players[g_citizens[i].player_id].state == STATE_DEAD)) continue;   /* a body holds no place (not in its first tick either: one of the living was sent home for it) */
        if (g_citizens[i].brain.archetype == NPC_ARCHETYPE_THE_MEN) nm++; else nc++;
    }

    /* Cull: corpses are cleaned up (slot freed) once the hero is well away; zombies left behind past the
       recycle ring and not chasing anyone are recycled; surplus zombies "burn at dawn" and surplus citizens
       "go home" -- only ever out of the hero's sight. */
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++) {
        if (!g_zombies[i].active) continue;
        PlayerState *zp = &s->players[g_zombies[i].player_id];
        float dx = zp->x - hero->x, dz = zp->z - hero->z, d2 = dx * dx + dz * dz;
        if (zp->state == STATE_DEAD) {
            if (d2 > 40.0f * 40.0f) deactivate_managed_player(s, g_zombies[i].player_id);
            continue;
        }
        if (g_zombies[i].owner) continue;   /* its owner keeps it (or lets it go) */
        int zcx, zcz;
        zchunk_coord(zp->x, zp->z, &zcx, &zcz);
        int ring = zchunk_ring(zcx, zcz, hcx, hcz);
        int chasing = g_zombies[i].lock_until_ms != 0 && (int)(g_zombies[i].lock_until_ms - now_ms) > 0;
        if (ring > ZDIR_RECYCLE && !chasing) { deactivate_managed_player(s, g_zombies[i].player_id); g_zdir_recycled++; continue; }
        if (nz > want_z && d2 > 70.0f * 70.0f && ring <= ZDIR_REACH) { deactivate_managed_player(s, g_zombies[i].player_id); nz--; }
    }
    for (int i = 0; i < WITNESS_AI_MAX_CITIZENS && nc > want_c; i++) {
        if (!g_citizens[i].active || g_citizens[i].brain.archetype == NPC_ARCHETYPE_THE_MEN) continue;
        PlayerState *cp = &s->players[g_citizens[i].player_id];
        float dx = cp->x - hero->x, dz = cp->z - hero->z;
        if (dx * dx + dz * dz > 70.0f * 70.0f) { deactivate_managed_player(s, g_citizens[i].player_id); nc--; }
    }

    for (int i = 0; g_orders_on && i < WITNESS_AI_MAX_CITIZENS && nm > want_m; i++) {   /* stood down: out of sight only */
        if (!g_citizens[i].active || g_citizens[i].dead_ms || g_citizens[i].brain.archetype != NPC_ARCHETYPE_THE_MEN) continue;
        PlayerState *mp = &s->players[g_citizens[i].player_id];
        if (!mp->in_vehicle && wai_man_unseen(hero, mp, g_citizens[i].idle_ms, now_ms)) { deactivate_managed_player(s, g_citizens[i].player_id); nm--; }
    }

    /* zombies on the director's own pace; citizens and The Men on their own 2.5 s clock, so a refilling horde
       never starves the street of people (found in the real client: no citizen for the first minute) */
    int deficit = want_z - nz;
    float x, z;
    if (deficit > 0 && hero->state != STATE_DEAD &&
        now_ms - g_zlast_spawn_ms >= (unsigned int)zombie_director_spawn_gap_ms(deficit)) {
        g_zlast_spawn_ms = now_ms;
        if (zdir_pick_spot(s, hero, hcx, hcz, phase, now_ms, &x, &z)) {
            int id = witness_ai_spawn_zombie(s, x, zdir_spawn_y(x, z), z, now_ms);
            if (id > 0) { if (!g_noses_on) witness_ai_force_zombie_mood(id, ZOMBIE_MOOD_HUNTING); g_zdir_spawned++; }
        }
    }
    if (now_ms - g_zlast_civ_ms < (g_orders_on ? (unsigned int)g_orders.gap_ms : 2500u)) return;
    g_zlast_civ_ms = now_ms;
    PlayerState told = *hero; told.x = g_orders.last_x; told.z = g_orders.last_z;      /* The Men who only know where you were come to there */
    if (g_orders_on && g_orders.hunt && g_orders.together && !g_orders.by_car && nm < want_m) {      /* a squad: all of them, out of one street */
        if (zombies_ring_spot_ex(g_orders.blind ? &told : hero, 85.0f, 160.0f, 1, &x, &z)) {
            for (int k = 0; k < want_m - nm && k < 9; k++) {
                static const signed char BY[9][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 } };
                float sx = x + 4.5f * (float)BY[k][0], sz = z + 4.5f * (float)BY[k][1], sy; if (g_floor_hook && !g_floor_hook(sx, sz, &sy)) { sx = x; sz = z; }
                if (witness_ai_spawn_the_men(s, ZONE_PUBLIC, 85, 15, sx, zdir_spawn_y(sx, sz), sz, now_ms) > 0) continue;
                int far_ = -1; float most = 35.0f * 35.0f;      /* the street is full: whoever is furthest off goes home, and he comes the next time */
                for (int i = 0; i < WITNESS_AI_MAX_CITIZENS; i++) if (g_citizens[i].active && g_citizens[i].brain.archetype != NPC_ARCHETYPE_THE_MEN) { const PlayerState *cp = &s->players[g_citizens[i].player_id]; float dx = cp->x - hero->x, dz = cp->z - hero->z; if (dx * dx + dz * dz > most) { most = dx * dx + dz * dz; far_ = i; } }
                if (far_ >= 0) deactivate_managed_player(s, g_citizens[far_].player_id);
                break;
            }
        }
        return;
    }
    if (nc < want_c && !(g_orders_on && g_orders.hunt && !g_orders.by_car && nm < want_m && (g_civ_turn++ & 1)) && zombies_ring_spot(hero, 60.0f, 150.0f, &x, &z)) {
        int one = witness_ai_spawn_citizen(s, ZONE_PUBLIC, 30 + (int)(zrand() % 30u), 20 + (int)(zrand() % 30u), x, zdir_spawn_y(x, z), z, now_ms);
        if (one > 0 && nc + 1 < want_c && (int)(zrand() % 100u) < folk_pair_pct()) {      /* out with somebody */
            int two = witness_ai_spawn_citizen(s, ZONE_PUBLIC, 40, 30, x + 3.0f, zdir_spawn_y(x + 3.0f, z), z, now_ms);
            if (two > 0) { wai_citizen_by_pid(one)->buddy1 = two + 1; wai_citizen_by_pid(two)->buddy1 = one + 1; }
        }
    } else if (nm < want_m && !(g_orders_on && g_orders.by_car) && zombies_ring_spot(g_orders_on && g_orders.hunt && g_orders.blind ? &told : hero, 80.0f, 160.0f, &x, &z)) {
        witness_ai_spawn_the_men(s, ZONE_PUBLIC, 85, 15, x, zdir_spawn_y(x, z), z, now_ms);
    }
}

void witness_ai_seed_voxworld_encounter(ServerState *s, unsigned int now_ms) {
    if (!s || s->scene_id != SCENE_VOXWORLD) return;

    float cx = 0.0f;
    float cz = -260.0f;

    /* Ambient citizens -- same spatial footprint as the old story_ai_seed_voxworld_encounter's
       own enemy placement, so this plays out in the same real space, not an arbitrary new one. */
    witness_ai_spawn_citizen(s, ZONE_PUBLIC, 40, 30, cx - 42.0f, 8.0f, cz - 20.0f, now_ms);
    witness_ai_spawn_citizen(s, ZONE_PUBLIC, 45, 25, cx + 38.0f, 8.0f, cz + 16.0f, now_ms);
    witness_ai_spawn_citizen(s, ZONE_PUBLIC, 35, 40, cx + 4.0f, 8.0f, cz - 54.0f, now_ms);
    witness_ai_spawn_citizen(s, ZONE_PUBLIC, 50, 20, cx - 4.0f, 8.0f, cz + 46.0f, now_ms);

    int z1 = witness_ai_spawn_zombie(s, cx + 60.0f, 8.0f, cz - 90.0f, now_ms);
    witness_ai_spawn_zombie(s, cx - 60.0f, 8.0f, cz - 10.0f, now_ms);

    /* Real, honest bootstrap -- see this function's own header doc comment for why. */
    if (z1 > 0) witness_ai_force_zombie_mood(z1, ZOMBIE_MOOD_HUNTING);

    /* The Men -- "full phone app parity, costume changes, add The Men" follow-up. Stationed near
     * the hardcoded WITNESS_AI_LAB_ZONE_* trespass circle above (110, -260): a real, in-fiction
     * reason to be there (guarding the lab), not an arbitrary placement. High base_vigilance (85)
     * matches npc_archetype.h's own real archetype default; low arrogance (15) since The Men are
     * professional/focused, not swaggering. Does NOT wire up server_tick_dispatch's own SILENCING
     * -> resolved dispatch/sanitize loop (BIG_O core/witness_live.h's own real, separate,
     * still-not-ported follow-up -- see "the men carry pagers" design note, BIG_O/NORTHSTAR.md
     * S11 item 6) -- this is the archetype/spawn/visual half only. */
    witness_ai_spawn_the_men(s, ZONE_PUBLIC, 85, 15, cx + 110.0f, 8.0f, cz, now_ms);

    /* Giant Zombie Bug ("feral AI units" -- founder real-time, 2026-09-22) -- placed well clear
     * of the lab circle (110,-260 r18), the food-pickup ring (0,-260 r~70), and the Lost and
     * Found (-150,-260 r12): a real, distinct patch of the same VOXWORLD space, not overlapping
     * any existing landmark. Stays DORMANT-equivalent (see witness_ai_bug_command_authorized's
     * own doc comment) until The Men spawned above are active, which they are here. */
    witness_ai_spawn_giant_bug(s, cx + 150.0f, 8.0f, cz - 150.0f, now_ms);

    printf("[WITNESS] voxworld encounter seeded: 4 citizens, 2 zombies (1 HUNTING), 1 The Men, 1 Giant Zombie Bug\n");
}


/* --- MODE_SURVIVAL: wave defence on the built-in city (card #482/#488) ---
 * Waves of always-hunting zombies, spawned hidden behind buildings near the hero. A wave is
 * `quota` zombies, at most `maxalive` on the field at once; when the quota is spawned and the last
 * one is dead the next wave starts after an intermission. No day/night, citizens, birds or The
 * Men -- this is the pure fight; MODE_ZOMBIES is the sandbox. Hero death is handled where the
 * zombie melee lands (witness_ai_hero_melee_hit), same as every other mode. */
static struct { int wave, spawned, kills_total; unsigned int next_spawn_ms, wave_start_ms; int started; } g_surv;
#define SURV_INTERMISSION_MS 6000u
#define SURV_SPAWN_GAP_MS 15000u /* founder 2026-10-04: one new zombie every 15 s (was 1100) */

int witness_ai_survival_quota(int wave) { return 4 + 3 * (wave < 1 ? 1 : wave); }
int witness_ai_survival_maxalive(int wave) {
    int m = 5 + (wave < 1 ? 1 : wave);
    return m > WITNESS_AI_MAX_ZOMBIES ? WITNESS_AI_MAX_ZOMBIES : m;
}
void witness_ai_survival_reset(void) { memset(&g_surv, 0, sizeof g_surv); }
int witness_ai_survival_wave(void) { return g_surv.wave; }
int witness_ai_survival_remaining(const ServerState *s) {
    int alive = 0;
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && s->players[g_zombies[i].player_id].state != STATE_DEAD) alive++;
    int left = witness_ai_survival_quota(g_surv.wave) - g_surv.spawned;
    return alive + (left > 0 ? left : 0);
}

void witness_ai_survival_tick(ServerState *s, unsigned int now_ms) {
    if (!s || s->game_mode != MODE_SURVIVAL) return;
    PlayerState *hero = &s->players[0];
    if (!hero->active || hero->state == STATE_DEAD) return;
    if (!g_surv.started) {
        g_surv.started = 1; g_surv.wave = 1; g_surv.spawned = 0;
        g_surv.wave_start_ms = now_ms; g_surv.next_spawn_ms = now_ms + SURV_INTERMISSION_MS / 2;
    }
    int alive = 0;
    for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
        if (g_zombies[i].active && s->players[g_zombies[i].player_id].state != STATE_DEAD) alive++;
    int quota = witness_ai_survival_quota(g_surv.wave);

    if (g_surv.spawned >= quota && alive == 0) {
        /* wave cleared: free the corpses, rest, then the next wave */
        for (int i = 0; i < WITNESS_AI_MAX_ZOMBIES; i++)
            if (g_zombies[i].active) deactivate_managed_player(s, g_zombies[i].player_id);
        g_surv.wave++; g_surv.spawned = 0;
        g_surv.wave_start_ms = now_ms;
        g_surv.next_spawn_ms = now_ms + SURV_INTERMISSION_MS;
        return;
    }
    if (g_surv.spawned < quota && alive < witness_ai_survival_maxalive(g_surv.wave) && now_ms >= g_surv.next_spawn_ms) {
        float x, z;
        if (zombies_ring_spot_ex(hero, 60.0f, 130.0f, 1, &x, &z)) {
            int id = witness_ai_spawn_zombie(s, x, 8.0f, z, now_ms);
            if (id > 0) {
                witness_ai_force_zombie_mood(id, ZOMBIE_MOOD_HUNTING);
                g_surv.spawned++;
            }
        }
        g_surv.next_spawn_ms = now_ms + SURV_SPAWN_GAP_MS;
    }
}
