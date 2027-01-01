#ifndef LOCAL_GAME_H
#define LOCAL_GAME_H

#include "../common/protocol.h"
#include "../common/physics.h"
#include "../common/shared_movement.h"
#include "drone_flight.h"   /* the two quadcopters (RECON / micro FLY) */
#include "airplane_flight.h" /* the fixed-wing C-110 transport */
#include "story_ai.h"
#include "story_buttons.h"
#include "witness_ai.h" /* BIG_O engine merge phase 7d -- MODE_STORY content cutover */
#include "hammer_tower.h" /* WPN_HAMMER's E power: the mini gatling tower the cast builds */
#include "bioslurry.h"    /* what a killed zombie leaves, and the DNA the lab reads off it */
#include "horse_rules.h"   /* the tölt mount's numbers -- PARENA mod, see horse_rules_host.h */
#include "horse_goals.h"   /* what a loose horse decides -- PARENA mod, see horse_goals_host.h */
#include "horse_poop.h"
#include "traffic.h"         /* city traffic: civilian cars on the level's streets (traffic.h) */
#include "police_patrol.h"   /* the automated cruiser's ring: a police car with nobody in it still drives */
#include "icecream_rules.h"   /* PARENA icecream rules: a vendor's park window, the tune, the window's numbers */
#include "citizen_actor.h"   /* MODE_ZOMBIES bodies: the inputs that make a citizen jump, slide, fight */    /* what comes out the other end -- PARENA mod, see horse_poop_host.h */
#include "humanness.h"     /* MISHRI's mood/reaction/aim layer -- the horse's mind, same primitives as story_ai */
#include "../reflux/reflux_runtime.h" /* REFLUX_ACTION_HORSE_* -- the family a horse dispatches (the dispatch itself is a hook, see below) */
#include "zombies_hud_bridge.h" /* BIG_O engine merge phase 8 -- the first real REFLUX subscriber
    for witness_ai.c's own MODE_ZOMBIES/MODE_SURVIVAL population events (zombie mood escalation,
    citizen witness escalation, Giant Zombie Bug feeding, The Men dispatch/resolve) */
#include <string.h>
#include <stdlib.h>
#include <time.h>

ServerState local_state;
int was_holding_jump = 0;
static int tdmb_last_kills[MAX_CLIENTS];

/*
 * Cutscene handshake flags — set/cleared by main.c (client renderer).
 * local_game.h tick reads these to drive phase transitions without
 * pulling CutsceneState into the simulation layer.
 *
 * g_story_cutscene_done:    set to 1 by renderer when CutsceneState.done
 *                           fires for the current cutscene; tick clears it
 *                           and advances the story phase.
 * g_story_outro_requested:  set to 1 by tick when AFTER_SWARM expires;
 *                           renderer reads this, starts outro cutscene, clears it.
 */
extern int g_story_cutscene_done;
extern int g_story_outro_requested;
/* g_shankpit_is_server -- S465 follow-up, founder real-time: "wire story_ai_tick into the
   server's own tick loop." Real, found-live gap this half of the fix closes: g_story_cutscene_
   done is real, honest "client renderer only" state (cutscene.h's own header comment: "Client-
   side only -- no network state") -- a DEDICATED server has no renderer to ever set it, so
   local_init_match's own STORY_PHASE_CUTSCENE start would leave story_phase stuck there forever
   on a headless process, and story_ai_tick/every other MODE_STORY tick function gates on
   STORY_PHASE_PLAYING. Each binary that includes this header defines its own real copy (same
   established per-binary-definition convention g_story_cutscene_done already uses) --
   apps/server/src/main.c sets it 1, apps/lobby/src/main.c and the story-swarm test harness set
   it 0. See local_init_match's own real use of this flag: the dedicated server skips straight to
   STORY_PHASE_PLAYING (no gameplay-blocking reason to wait on a per-CLIENT cutscene render that
   the server can't observe -- each connected client is still free to show its own local intro
   cutscene independently; this only affects the server's OWN authoritative phase gate). */
extern int g_shankpit_is_server;
#define SHANKPIT_HELI_DEBUG 0
#define TDMB_BLUE_TEAM 1
#define TDMB_RED_TEAM 0
#define TDMB_BLUE_BOTS 5
#define TDMB_RED_BOTS 6
#define TDMB_SCORE_LIMIT 25
#define CTFB_SCORE_LIMIT 3
#define CTFB_DROPPED_RETURN_MS 12000
#define CTFB_RESPAWN_DELAY_MS 3000
#define CTFB_USE_RADIUS 28.0f
#define CTFB_CAPTURE_RADIUS 40.0f
#define CTFB_CARRY_MELEE_DAMAGE 80
#define CTFB_CARRY_MELEE_COOLDOWN_MS 450
#define CTFB_RESPAWN_DEBUG_LOG 0
#define STORY_CUTSCENE_DURATION_MS 5000
#define STORY_BOSS_ATTACK_MIN_MS 2500U
#define STORY_BOSS_ATTACK_MAX_MS 4000U
#define STORY_BOSS_ATTACK_RADIUS 125.0f
#define STORY_RIFT_OPEN_DURATION_MS 1200U
#define STORY_RIFT_SPEW_INTERVAL_MS 180U
#define STORY_SWARM_CLEAR_TO_COMPLETE_MS 2500U

float rand_weight(void);

static int mode_uses_team_scores(int mode) {
    return mode == MODE_TDM || mode == MODE_TDMB || mode == MODE_TDMO || mode == MODE_CTFB;
}

static unsigned int mode_respawn_delay_ms(int mode) {
    switch (mode) {
        case MODE_CTFB: return CTFB_RESPAWN_DELAY_MS;
        default: return 2000;
    }
}

static int scene_random_tdmb_map(void) {
    static int seeded = 0;
    static const int tdmb_maps[] = {
        SCENE_DUST_COMPOUND,
        SCENE_OIL_TANKER,
        SCENE_STADIUM,
        SCENE_VOXWORLD,
        SCENE_POO_POO_ISLAND
    };
    if (!seeded) {
        srand((unsigned int)time(NULL));
        seeded = 1;
    }
    return tdmb_maps[rand() % (int)(sizeof(tdmb_maps) / sizeof(tdmb_maps[0]))];
}

/* scene_random_ctfb_map (2026-08-25, founder real-time: "that mode should pick voxworld or the
 * oil tanker not just the oil tanker" -- CTF-with-bots was hardcoded to SCENE_OIL_TANKER only,
 * never randomized like scene_random_tdmb_map() above already does for TDM-with-bots). Scoped to
 * exactly these two maps, not the full TDMB 5-map rotation: get_ctf_flag_home/
 * get_ctf_pedestal_anchor (packages/common/physics.h) only have real, purpose-built CTF flag/
 * pedestal placement for VOXWORLD and OIL_TANKER -- every other scene falls back to a generic
 * team-base marker never designed or tested as a CTF flag home. Same static-seeded rand()
 * pattern as scene_random_tdmb_map, deliberately not sharing its `seeded` flag so this can't be
 * skipped by TDMB having already seeded (or vice versa) -- srand() is idempotent to call twice,
 * cheap insurance against reordering either function's first call. */
static int scene_random_ctfb_map(void) {
    static int seeded = 0;
    static const int ctfb_maps[] = {
        SCENE_OIL_TANKER,
        SCENE_VOXWORLD
    };
    if (!seeded) {
        srand((unsigned int)time(NULL));
        seeded = 1;
    }
    return ctfb_maps[rand() % (int)(sizeof(ctfb_maps) / sizeof(ctfb_maps[0]))];
}

static const char *scene_name_debug(int scene_id) {
    switch (scene_id) {
        case SCENE_DUST_COMPOUND: return "DUST_COMPOUND";
        case SCENE_OIL_TANKER: return "OIL_TANKER";
        case SCENE_STADIUM: return "STADIUM";
        case SCENE_VOXWORLD: return "VOXWORLD";
        case SCENE_POO_POO_ISLAND: return "POO_POO_ISLAND";
        case SCENE_STORY_CAVE: return "STORY_CAVE";
        case SCENE_CITY: return "CITY";
        default: return "UNKNOWN";
    }
}

static int team_id_is_valid(int team_id) {
    return team_id == TDMB_BLUE_TEAM || team_id == TDMB_RED_TEAM;
}

typedef enum {
    CTF_BOT_INTENT_ATTACK_FLAG = 0,
    CTF_BOT_INTENT_RETURN_HOME = 1,
    CTF_BOT_INTENT_DEFEND_HOME = 2,
    CTF_BOT_INTENT_RECOVER_FLAG = 3,
    CTF_BOT_INTENT_CHASE_CARRIER = 4,
    CTF_BOT_INTENT_ESCORT = 5
} CtfBotIntent;

typedef struct {
    float mu_fwd;
    float mu_strafe;
    float mu_yaw_delta;
    float var_fwd;
    float var_strafe;
    float var_yaw_delta;
    int samples;
} HeadedBotPolicy;

static HeadedBotPolicy headed_policy[MAX_CLIENTS];

static void headed_policy_init(int bot_id) {
    if (bot_id < 0 || bot_id >= MAX_CLIENTS) return;
    memset(&headed_policy[bot_id], 0, sizeof(HeadedBotPolicy));
    headed_policy[bot_id].var_fwd = 1.0f;
    headed_policy[bot_id].var_strafe = 1.0f;
    headed_policy[bot_id].var_yaw_delta = 6.0f;
}

static void headed_policy_learn(int bot_id, float fwd, float strafe, float yaw_delta) {
    HeadedBotPolicy *p = &headed_policy[bot_id];
    p->samples++;
    float n = (float)p->samples;
    float pmf = p->mu_fwd, pms = p->mu_strafe, pmy = p->mu_yaw_delta;
    p->mu_fwd += (fwd - p->mu_fwd) / n;
    p->mu_strafe += (strafe - p->mu_strafe) / n;
    p->mu_yaw_delta += (yaw_delta - p->mu_yaw_delta) / n;
    p->var_fwd += (fwd - pmf) * (fwd - p->mu_fwd);
    p->var_strafe += (strafe - pms) * (strafe - p->mu_strafe);
    p->var_yaw_delta += (yaw_delta - pmy) * (yaw_delta - p->mu_yaw_delta);
}

static float headed_policy_predict(int bot_id, float mu, float variance_accum, float scale) {
    HeadedBotPolicy *p = &headed_policy[bot_id];
    if (p->samples < 2) return mu;
    float variance = variance_accum / (float)(p->samples - 1);
    if (variance < 0.0001f) variance = 0.0001f;
    return mu + rand_weight() * sqrtf(variance) * scale;
}

/* Reward signal shrinks variance (positive → exploit) or grows it (negative → explore). */
static void headed_policy_reinforce(int bot_id, float reward) {
    HeadedBotPolicy *p = &headed_policy[bot_id];
    if (p->samples < 2) return;
    float factor = (reward > 0.0f) ? 0.92f : 1.12f;
    p->var_fwd        *= factor;
    p->var_strafe     *= factor;
    p->var_yaw_delta  *= factor;
    if (p->var_fwd       < 0.01f) p->var_fwd       = 0.01f;
    if (p->var_strafe    < 0.01f) p->var_strafe    = 0.01f;
    if (p->var_yaw_delta < 0.05f) p->var_yaw_delta = 0.05f;
    if (p->var_fwd       > 4.0f)  p->var_fwd       = 4.0f;
    if (p->var_strafe    > 4.0f)  p->var_strafe    = 4.0f;
    if (p->var_yaw_delta > 12.0f) p->var_yaw_delta = 12.0f;
}

typedef struct {
    int bot_id;
    int my_team_id;
    int enemy_team_id;
    int has_enemy_flag;
    int my_flag_state;
    int enemy_flag_state;
    int my_flag_carrier_id;
    int enemy_flag_carrier_id;
    float dist_enemy_flag;
    float dist_own_flag;
    float dist_own_capture_zone;
    float dist_enemy_base;
    float dist_own_base;
    float nearest_enemy_dist;
    float nearest_ally_dist;
    int health;
    int current_weapon;
    int attack_suppressed_for_flag;
    int intent;
    int scene_id;
    float x, y, z, yaw;
    int team_score;
    int enemy_score;
} CtfBotObservation;

typedef struct {
    float total;
    float pickup;
    float return_reward;
    float capture;
    float carrier_kill;
    float objective_progress;
    float death_penalty;
    float stuck_penalty;
} CtfBotRewardBreakdown;

static int ctf_enemy_team(int team_id) { return team_id == 0 ? 1 : 0; }

void local_update(float fwd, float str, float yaw, float pitch, int shoot, int weapon_req, int jump, int crouch, int reload, int ability, int ability2, int bike, void *server_context, unsigned int cmd_time);
void update_entity(PlayerState *p, float dt, void *server_context, unsigned int cmd_time);
static inline void heli_spawn_defaults(HelicopterState *h, int id, int scene_id, float x, float y, float z);
static inline void buggy_spawn_defaults(BuggyState *b, int id, int scene_id, float x, float z, float yaw);
/* authored vehicle spawns (level_boxes.h vehicle_spawns) can place drones and the C-110 too, and
   scene_load runs before those definitions appear further down the include chain */
static inline void drone_spawn_defaults(DroneState *d, int id, int scene_id, int kind,
                                        float x, float y, float z, float yaw);
static inline void airplane_spawn_defaults(AirplaneState *a, int id, int scene_id,
                                          float x, float z, float yaw);
static inline BuggyState *buggy_find_nearby(int scene_id, float x, float y, float z, float radius);
static inline int buggy_try_enter(PlayerState *p, BuggyState *b);
static inline int buggy_try_exit(PlayerState *p, BuggyState *b);
static inline void buggy_tick_all(unsigned int now_ms);
/* A horse is an ACTOR: with a rider it does the rider's thing, without one it has its own
 * afternoon. The decisions (which goal, how long, how fast, how far, when it is spooked) are
 * PARENA's (horse_goals.h, generated from PARENA/stdlib/shankpit/horse_goals.prn); the mood that
 * colours them is MISHRI's (humanness.h -- the same HumannessLayer primitives story_ai.c uses), and
 * the moving is here. */

/* g_horse_reflux_hook -- optional REFLUX dispatch, installed by a host that links reflux_runtime.c
 * (apps/server, apps/lobby). Exactly the contract physics.h's own map-damage hooks already use: a
 * translation unit that only includes local_game.h (a test, a training harness) links nothing and
 * simply emits no events, instead of dragging the whole pub/sub runtime into every binary. The
 * host installs `reflux_host_dispatch` itself; local_game.h never names it. */
typedef void (*HorseRefluxHook)(int action_type, int a, int b, int c);
static HorseRefluxHook g_horse_reflux_hook __attribute__((unused)) = NULL;
static inline void horse_reflux_install(HorseRefluxHook hook) { g_horse_reflux_hook = hook; }
static inline void horse_reflux(int action_type, int a, int b, int c) {
    if (g_horse_reflux_hook) g_horse_reflux_hook(action_type, a, b, c);
}

/* One MISHRI mood layer per horse slot (indexed like local_state.horses). Kept out of HorseState
 * because it is the horse's own mind, not a replicated fact: every peer ticks its own, and putting
 * it on the wire would make two clients argue about a horse's mood. */
static HumannessState g_horse_mind[MAX_HORSES];
static unsigned char g_horse_mind_init[MAX_HORSES];
static int g_horse_turn_overshoot[MAX_HORSES];

/* One countdown per horse slot: when the next goal-driven pile is due, and when an eaten carrot is
 * due out the other end. Host-local like the mind -- the pile itself is replicated
 * (PACKET_HORSE_PILES), the wait for the next one is not this peer's business. */
static unsigned int g_horse_poop_at_ms[MAX_HORSES];
static unsigned int g_horse_poop_due_ms[MAX_HORSES];
/* Bumped whenever the set of piles changes (a drop, or an expiry). The wire bridge uses it to know
 * when the pile list is worth re-sending: piles never move, so an unchanged list is not news, but a
 * recycled slot or a vanished pile is. */
static unsigned int g_horse_pile_rev = 0;

/* horse_stamina_acc_add -- the fractional milli bar every stamina change goes through, so drain,
 * regen, grazing and a carrot all round the same way and never leave a 0.4 milli drip behind. */
static inline void horse_stamina_acc_add(HorseState *h, float amount) {
    h->stamina_acc += amount;
    if (h->stamina_acc >= 1.0f) {
        int whole = (int)h->stamina_acc;
        h->stamina_acc -= (float)whole;
        h->stamina_milli += whole;
        if (h->stamina_milli > HORSE_STAMINA_MAX_MILLI) h->stamina_milli = HORSE_STAMINA_MAX_MILLI;
    } else if (h->stamina_acc <= -1.0f) {
        int whole = (int)(-h->stamina_acc);
        h->stamina_acc += (float)whole;
        h->stamina_milli -= whole;
        if (h->stamina_milli < 0) h->stamina_milli = 0;
    }
}

static inline void horse_spawn_defaults(HorseState *h, int id, int scene_id, float x, float z, float yaw);
static inline HorseState *horse_find_nearby(int scene_id, float x, float y, float z, float radius);
static inline int horse_try_enter(PlayerState *p, HorseState *h);
static inline int horse_try_exit(PlayerState *p, HorseState *h);
static inline void horse_tick_all(unsigned int now_ms);
static void ctf_init_match_state(int scene_id);
void local_init_match(int num_players, int mode);

float rand_weight(void) { return ((float)(rand()%2000)/1000.0f) - 1.0f; } 
float rand_pos() { return ((float)(rand()%1000)/1000.0f); } 

void init_genome(BotGenome *g) {
    g->version = 2;
    g->w_aggro   = 0.5f + rand_weight() * 0.5f;
    g->w_strafe  = rand_weight();
    g->w_jump    = 0.05f + rand_pos() * 0.1f;
    g->w_slide   = 0.01f + rand_pos() * 0.05f;
    g->w_turret  = 5.0f + rand_pos() * 10.0f;
    g->w_repel   = 0.5f + rand_pos() * 1.5f;
    g->w_retreat = 0.5f + rand_pos() * 1.0f;
}

/* Two-parent crossover + per-gene mutation with clamping.
 * Loser receives a blend of winner and its own genome, then gets nudged.
 * This gives richer search than pure winner-copy + noise. */
void evolve_bot(PlayerState *loser, PlayerState *winner) {
    float a = 0.3f + rand_pos() * 0.4f; /* 30–70% winner contribution */
#define XOVER(f) loser->brain.f = a * winner->brain.f + (1.0f - a) * loser->brain.f
    XOVER(w_aggro); XOVER(w_strafe); XOVER(w_jump);
    XOVER(w_slide); XOVER(w_turret); XOVER(w_repel); XOVER(w_retreat);
#undef XOVER
    loser->brain.w_aggro   += rand_weight() * 0.15f;
    loser->brain.w_strafe  += rand_weight() * 0.15f;
    loser->brain.w_jump    += rand_weight() * 0.015f;
    loser->brain.w_slide   += rand_weight() * 0.01f;
    loser->brain.w_turret  += rand_weight() * 1.5f;
    loser->brain.w_repel   += rand_weight() * 0.2f;
    loser->brain.w_retreat += rand_weight() * 0.15f;
    /* clamp to sane ranges */
    if (loser->brain.w_aggro  < -1.0f) loser->brain.w_aggro  = -1.0f;
    if (loser->brain.w_aggro  >  1.5f) loser->brain.w_aggro  =  1.5f;
    if (loser->brain.w_turret <  1.0f) loser->brain.w_turret =  1.0f;
    if (loser->brain.w_turret > 25.0f) loser->brain.w_turret = 25.0f;
    if (loser->brain.w_repel  <  0.0f) loser->brain.w_repel  =  0.0f;
    if (loser->brain.w_repel  >  3.0f) loser->brain.w_repel  =  3.0f;
    if (loser->brain.w_retreat < 0.1f) loser->brain.w_retreat = 0.1f;
    if (loser->brain.w_retreat > 3.0f) loser->brain.w_retreat = 3.0f;
}

PlayerState* get_best_bot() {
    PlayerState *best = NULL;
    float max_score = -99999.0f;
    for(int i=1; i<MAX_CLIENTS; i++) {
        if (!local_state.players[i].active) continue;
        if (local_state.players[i].accumulated_reward > max_score) {
            max_score = local_state.players[i].accumulated_reward;
            best = &local_state.players[i];
        }
    }
    return best;
}

/* A level that wants no unmanned traffic: no automated police cruisers (whose siren starts the moment they
   move) and no ice cream truck. The CONSTRUCT garage sets it -- founder: "for shankpit OG can we have the
   siren not go off when we open the app?" -- because the garage is the boot scene and is meant to be empty.
   The host sets it before scene_load and every other level clears it. */
static int g_level_no_auto_traffic = 0;

static inline void scene_load(int scene_id) {
    local_state.scene_id = scene_id;
    phys_set_scene(scene_id);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!local_state.players[i].active) continue;
        local_state.players[i].scene_id = scene_id;
        scene_force_spawn(&local_state.players[i]);
    }
    for (int hi = 0; hi < MAX_HELICOPTERS; hi++) {
        memset(&local_state.helicopters[hi], 0, sizeof(local_state.helicopters[hi]));
        local_state.helicopters[hi].id = hi;
        local_state.helicopters[hi].occupant_player_id = -1;
    }
    for (int bi = 0; bi < MAX_BUGGIES; bi++) {
        memset(&local_state.buggies[bi], 0, sizeof(local_state.buggies[bi]));
        local_state.buggies[bi].id = bi;
        local_state.buggies[bi].occupant_player_id = -1;
    }
    for (int di = 0; di < MAX_DRONES; di++) {
        memset(&local_state.drones[di], 0, sizeof(local_state.drones[di]));
        local_state.drones[di].id = di;
        local_state.drones[di].occupant_player_id = -1;
    }
    for (int ai = 0; ai < MAX_AIRPLANES; ai++) {
        memset(&local_state.airplanes[ai], 0, sizeof(local_state.airplanes[ai]));
        local_state.airplanes[ai].id = ai;
        local_state.airplanes[ai].occupant_player_id = -1;
    }
    /* A scene change used to leave every horse standing where the last level left it (nothing here
       cleared them). Cleared like every other vehicle, then re-spawned from the level's own pads. */
    for (int hri = 0; hri < MAX_HORSES; hri++) {
        memset(&local_state.horses[hri], 0, sizeof(local_state.horses[hri]));
        local_state.horses[hri].id = hri;
        local_state.horses[hri].occupant_player_id = -1;
    }
    /* The horses are gone, so what they left is gone too -- a new scene does not inherit the last
       one's paddock. (Horse piles are scene-scoped state, cleared exactly like the horses above.) */
    memset(local_state.piles, 0, sizeof(local_state.piles));
    for (int pi = 0; pi < MAX_HORSE_PILES; pi++) local_state.piles[pi].horse_id = -1;
    int pad_count = 0;
    const VehiclePad *pads = scene_vehicle_pads(scene_id, &pad_count);
    for (int i = 0; i < pad_count && i < MAX_BUGGIES; i++) {
        buggy_spawn_defaults(&local_state.buggies[i], i, scene_id, pads[i].x, pads[i].z, 180.0f);
        printf("[BUGGY] spawned id=%d scene=%d x=%.1f z=%.1f\n", i, scene_id, pads[i].x, pads[i].z);
    }
    if (scene_id == SCENE_CUSTOM_LEVEL) {
        /* #464: author-placed buggies (a buggy_spawn tile in the level or in a placed widget) */
        for (int i = 0; i < g_custom_level_buggy_count && i < MAX_BUGGIES; i++) {
            buggy_spawn_defaults(&local_state.buggies[i], i, scene_id, g_custom_level_buggy_x[i], g_custom_level_buggy_z[i], g_custom_level_buggy_yaw[i]);
            local_state.buggies[i].y = g_custom_level_buggy_y[i] + BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;
            printf("[BUGGY] spawned id=%d scene=%d (level) x=%.1f z=%.1f yaw=%.0f\n", i, scene_id, g_custom_level_buggy_x[i], g_custom_level_buggy_z[i], g_custom_level_buggy_yaw[i]);
        }
        /* Author-placed vehicles (level_boxes.h vehicle_spawns): one list, kind by name. Buggies in
           the legacy buggy_spawns list above keep their own slots, so a level that never used the
           new list loads exactly as before. Kind numbers are level_boxes.h's LEVEL_VEHICLE_*
           (0 buggy, 1 rocket, 2 heli, 3 recon, 4 fly, 5 plane). */
        {
            int hi = 0, di = 0, ai = 0, bi = g_custom_level_buggy_count;
            if (bi > MAX_BUGGIES) bi = MAX_BUGGIES;
            for (int vi = 0; vi < g_custom_level_vehicle_count; vi++) {
                int vk = g_custom_level_vehicle_kind[vi];
                float vx = g_custom_level_vehicle_x[vi];
                float vy = g_custom_level_vehicle_y[vi];
                float vz = g_custom_level_vehicle_z[vi];
                float vyaw = g_custom_level_vehicle_yaw[vi];
                int vorigin = g_custom_level_vehicle_origin[vi];
                /* 0 buggy, 1 rocket, 6 police, 7 ice cream -- level_boxes.h's LEVEL_VEHICLE_* numbering. Spelled as
                   numbers here for the same reason the comment above spells the rest out: this frame
                   lives below level_boxes.h and must not grow a dependency on it. */
                if (vk == 0 || vk == 1 || vk == 6 || vk == 7) {
                    if (bi >= MAX_BUGGIES) continue;
                    buggy_spawn_defaults(&local_state.buggies[bi], bi, scene_id, vx, vz, vyaw);
                    local_state.buggies[bi].y = vy + BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;
                    local_state.buggies[bi].rocket = (vk == 0) ? 0 : 1;
                    /* a police car is the SAME airframe with a siren (PARENA siren_rules.prn), not a
                       second vehicle: physics, tank and handling are the rocket car's, unchanged. */
                    local_state.buggies[bi].police = (vk == 6) ? 1 : 0;
                    /* an ice cream truck is the same airframe with a song (PARENA icecream_rules.prn) */
                    local_state.buggies[bi].ice_cream = (vk == 7) ? 1 : 0;
                    local_state.buggies[bi].origin = vorigin;   /* provenance: what a garage reads */
                    printf("[VEHICLE] %s id=%d scene=%d (level) x=%.1f z=%.1f yaw=%.0f\n",
                           vk == 6 ? "police car" : (vk == 7 ? "ice cream truck" :
                           (vk == 1 ? "rocket car" : "buggy")),
                           bi, scene_id, vx, vz, vyaw);
                    bi++;
                } else if (vk == 2) {
                    if (hi >= MAX_HELICOPTERS) continue;
                    heli_spawn_defaults(&local_state.helicopters[hi], hi, scene_id, vx, vy + 3.0f, vz);
                    local_state.helicopters[hi].yaw = vyaw;
                    local_state.helicopters[hi].grounded = 1;
                    printf("[VEHICLE] heli id=%d scene=%d (level) x=%.1f z=%.1f\n", hi, scene_id, vx, vz);
                    hi++;
                } else if (vk == 3 || vk == 4) {
                    if (di >= MAX_DRONES) continue;
                    drone_spawn_defaults(&local_state.drones[di], di, scene_id, vk == 4 ? 1 : 0,
                                         vx, vy + 2.5f, vz, vyaw);
                    printf("[VEHICLE] %s drone id=%d scene=%d (level) x=%.1f z=%.1f\n",
                           vk == 4 ? "mini fly" : "recon", di, scene_id, vx, vz);
                    di++;
                } else if (vk == 5) {
                    if (ai >= MAX_AIRPLANES) continue;
                    airplane_spawn_defaults(&local_state.airplanes[ai], ai, scene_id, vx, vz, vyaw);
                    printf("[VEHICLE] C-110 id=%d scene=%d (level) x=%.1f z=%.1f yaw=%.0f\n", ai, scene_id, vx, vz, vyaw);
                    ai++;
                }
            }
            /* AUTOMATED POLICE (founder: "add automated police cars to the real zombies world"). Two
               unmanned cruisers on a patrol ring anchored at the level's own first vehicle bay -- where
               vehicles already belong -- so the world has a force in it without a script and without
               spawning anything inside a wall. A level that authored police cars of its own gets no
               extras: authorship wins over the default, the same convention the rest of this block uses.
               Unmanned is not decorative: buggy_tick_all drives them (police_patrol.h) and PARENA's
               siren-trigger sounds them once they are moving. */
            {
                int authored_police = 0;
                for (int vi = 0; vi < g_custom_level_vehicle_count; vi++)
                    if (g_custom_level_vehicle_kind[vi] == 6) authored_police = 1;
                /* OFF for now (founder 2026-11-29: "no switch the cruisers off totally for now"): no level gets the
                   automated cruisers. Flip AUTO_POLICE_CRUISERS to 1 to bring them back. */
#ifndef AUTO_POLICE_CRUISERS
#define AUTO_POLICE_CRUISERS 0
#endif
                if (AUTO_POLICE_CRUISERS && !authored_police && !g_level_no_auto_traffic) {
                    float px = (g_custom_level_vehicle_count > 0) ? g_custom_level_vehicle_x[0] : 0.0f;
                    float pz = (g_custom_level_vehicle_count > 0) ? g_custom_level_vehicle_z[0] : 0.0f;
                    float py = (g_custom_level_vehicle_count > 0) ? g_custom_level_vehicle_y[0] : 12.0f;
                    for (int pi = 0; pi < 2 && bi < MAX_BUGGIES; pi++, bi++) {
                        buggy_spawn_defaults(&local_state.buggies[bi], bi, scene_id,
                                             px + 7.0f * (float)pi, pz + 9.0f, 180.0f);
                        local_state.buggies[bi].y = py + BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;
                        local_state.buggies[bi].rocket = 1;
                        local_state.buggies[bi].police = 1;
                        local_state.buggies[bi].tank = phys_rocket_tank_max();
                        /* ring centred a little ahead of the bay, so a cruiser pulls OUT of the nest */
                        police_patrol_set_anchor(bi, px, pz + 45.0f, 55.0f);
                        printf("[POLICE] automated cruiser id=%d scene=%d anchor=(%.1f,%.1f) r=55\n",
                               bi, scene_id, px, pz + 45.0f);
                    }
                }
            }
            /* AUTOMATED VENDOR (founder: "add ice cream trucks similar affordances to police vehicles"). One
               unmanned truck, so the jingle is heard COMING down the street before the truck is seen -- the
               affordance only exists if something is out there driving. It cruises the same authored lane
               the cruisers use (with its own direction, police_patrol.h) and PARENA's icecream-trigger
               silences it when it stops. A level that authored its own truck gets no extra. */
            {
                int authored_vendor = 0;
                for (int vi = 0; vi < g_custom_level_vehicle_count; vi++)
                    if (g_custom_level_vehicle_kind[vi] == 7) authored_vendor = 1;
                if (!authored_vendor && !g_level_no_auto_traffic && g_custom_level_vehicle_count > 0 && bi < MAX_BUGGIES) {
                    float vx0 = g_custom_level_vehicle_x[0];
                    float vz0 = g_custom_level_vehicle_z[0];
                    float vy0 = g_custom_level_vehicle_y[0];
                    buggy_spawn_defaults(&local_state.buggies[bi], bi, scene_id, vx0 - 6.0f, vz0 + 9.0f, 0.0f);
                    local_state.buggies[bi].y = vy0 + BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;
                    local_state.buggies[bi].rocket = 1;
                    local_state.buggies[bi].ice_cream = 1;
                    local_state.buggies[bi].tank = phys_rocket_tank_max();
                    police_patrol_set_anchor(bi, vx0, vz0 + 45.0f, 45.0f);
                    printf("[VENDOR] automated ice cream truck id=%d scene=%d anchor=(%.1f,%.1f)\n",
                           bi, scene_id, vx0, vz0 + 45.0f);
                    bi++;
                }
            }
        }
        /* Author-placed horses (level_boxes.h horse_spawns): a farm/paddock pad is an ordinary wall
           named horse_spawn / horse_spawn_<deg>, the same convention the buggy tile already uses, so
           the farms in nextown are authored in the level rather than hardcoded here. */
        for (int hri = 0; hri < g_custom_level_horse_count && hri < MAX_HORSES; hri++) {
            horse_spawn_defaults(&local_state.horses[hri], hri, scene_id,
                                 g_custom_level_horse_x[hri], g_custom_level_horse_z[hri],
                                 g_custom_level_horse_yaw[hri]);
            local_state.horses[hri].y = g_custom_level_horse_y[hri] + 1.15f;
            printf("[HORSE] spawned id=%d scene=%d (level) x=%.1f z=%.1f yaw=%.0f skin=unicorn\n",
                   hri, scene_id, g_custom_level_horse_x[hri], g_custom_level_horse_z[hri],
                   g_custom_level_horse_yaw[hri]);
        }
    }

    if (scene_id == SCENE_VOXWORLD) {
        float red_y = voxworld_heli_spawn_y(VOXWORLD_BASE_RED_X);
        float blue_y = voxworld_heli_spawn_y(VOXWORLD_BASE_BLUE_X);
        heli_spawn_defaults(&local_state.helicopters[0], 0, SCENE_VOXWORLD, VOXWORLD_HELI_RED_X, red_y, VOXWORLD_HELI_RED_Z);
        heli_spawn_defaults(&local_state.helicopters[1], 1, SCENE_VOXWORLD, VOXWORLD_HELI_BLUE_X, blue_y, VOXWORLD_HELI_BLUE_Z);
        local_state.helicopters[0].yaw = 90.0f;
        local_state.helicopters[1].yaw = 270.0f;
        local_state.helicopters[0].grounded = 1;
        local_state.helicopters[1].grounded = 1;
        local_state.helicopters[0].rotor_speed = 14.0f;
        local_state.helicopters[1].rotor_speed = 14.0f;
#if SHANKPIT_HELI_DEBUG
        printf("[HELI] scene=%d spawned=2 red=(%.1f,%.1f,%.1f) blue=(%.1f,%.1f,%.1f)\n",
               scene_id,
               local_state.helicopters[0].x, local_state.helicopters[0].y, local_state.helicopters[0].z,
               local_state.helicopters[1].x, local_state.helicopters[1].y, local_state.helicopters[1].z);
#endif
    }
    if (local_state.game_mode == MODE_CTFB) {
        ctf_init_match_state(scene_id);
    }
}

static inline void heli_spawn_defaults(HelicopterState *h, int id, int scene_id, float x, float y, float z) {
    memset(h, 0, sizeof(*h));
    h->active = 1;
    h->id = id;
    h->scene_id = scene_id;
    h->x = x; h->y = y; h->z = z;
    h->health = 250;
    h->occupant_player_id = -1;
    h->rotor_speed = 8.0f;
    h->yaw = 180.0f;
    h->collective = 500.0f;   /* hover setting (heli_rules.prn) */
}

static inline void buggy_spawn_defaults(BuggyState *b, int id, int scene_id, float x, float z, float yaw) {
    memset(b, 0, sizeof(*b));
    b->active = 1;
    b->id = id;
    b->scene_id = scene_id;
    b->x = x; b->z = z;
    b->yaw = yaw;
    b->occupant_player_id = -1;
    float gy = terrain_sample_height(&g_scene_terrain, x, z);
    if (gy < 0.0f) gy = 0.0f;
    b->y = gy + BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;
    b->grounded = 1;
    b->health = 300;
}

static inline BuggyState *buggy_find_nearby(int scene_id, float x, float y, float z, float radius) {
    float rr = radius * radius; BuggyState *best = NULL;
    for (int i = 0; i < MAX_BUGGIES; i++) {
        BuggyState *b = &local_state.buggies[i];
        if (!b->active || b->scene_id != scene_id) continue;
        float at[3] = { b->x, b->y, b->z }; if (b->boat && g_phys_boat_door) g_phys_boat_door(b, at);      /* (a ship: its wheel) */
        float dx = at[0] - x, dy = at[1] - y, dz = at[2] - z, d2 = dx*dx + dy*dy + dz*dz;
        if (d2 <= rr) { if (!b->boat) return b; best = b; rr = d2; }
    }
    return best;
}

static inline int buggy_try_enter(PlayerState *p, BuggyState *b) {
    if (!p || !b || !b->active || b->occupant_player_id >= 0) return 0;
    b->occupant_player_id = p->id;
    p->in_vehicle = 1;
    p->vehicle_type = VEH_BUGGY;
    p->x = b->x; p->y = b->y; p->z = b->z;
    p->vx = p->vy = p->vz = 0.0f;
    p->on_ground = b->grounded;
    printf("[BUGGY] enter player=%d buggy=%d\n", p->id, b->id);
    return 1;
}

static inline int buggy_try_exit(PlayerState *p, BuggyState *b) {
    if (!p || !b || b->occupant_player_id != p->id) return 0;
    float r = -b->yaw * 0.0174532925f;
    float right_x = cosf(r), right_z = sinf(r);
    int out = b->boat && g_phys_boat_out && g_phys_boat_out(p, b);      /* its deck, a pier it lies at */
    float offsets[3][2] = { { right_x * 3.2f, right_z * 3.2f }, { -right_x * 3.2f, -right_z * 3.2f }, { 0.0f, -3.2f } };
    for (int i = 0; i < 3 && !out; i++) {
        float px = b->x + offsets[i][0];
        float pz = b->z + offsets[i][1];
        float py = terrain_sample_height(&g_scene_terrain, px, pz);
        float road = b->y - (BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE);   /* a car on a deck or a terrace: out onto it, not under it */
        if (py < phys_floor_y()) py = phys_floor_y();
        if (py < road) py = road;
        if (!heli_point_collides(px, py + 1.0f, pz)) {
            p->x = px; p->z = pz; p->y = py;
            break;
        }
    }
    p->in_vehicle = 0;
    p->vehicle_type = VEH_NONE;
    p->on_ground = 1;
    b->occupant_player_id = -1;
    printf("[BUGGY] exit player=%d buggy=%d persisted=1 speed=%.2f\n", p->id, b->id, sqrtf(b->vx*b->vx + b->vz*b->vz));
    return 1;
}

/* ---- vehicle fire, authoritative -------------------------------------------------------------
 * vehicle_burn.h's ladder used to run only in the lobby, over a client-side shadow of each car's
 * hull (apps/lobby's vehicle_burn_client). That is enough to DRAW a burning car, but it means the
 * car never actually burns: the server's hull only ever changed from hits, and the detonation
 * damaged nobody, because the only blast was the local one. Running the same ladder on the
 * authoritative hull closes both: fire consumes the car here, the hull reaches 0 here, and the
 * blast is explode_splash on this side, so allies burn and the people standing next to the car
 * take the damage.
 *
 * Still exactly one ladder per car: the lobby keeps drawing from the replicated health, which now
 * falls on its own because the server is the one taking it down. */
#include "vehicle_burn.h"

static VehicleBurn g_local_buggy_burn[MAX_BUGGIES];

/* ---- vehicle components, authoritative ---------------------------------------------------------
 * Which part of each car is still there (vehicle_salvage.h). Lives beside the burn array, not inside
 * BuggyState: the wire header stays what the wire carries, exactly like g_local_buggy_burn and the
 * snap_* extrapolation scratch fields. The parts own the split; b->health is mirrored from them once
 * per tick, so every damage source that already writes health (a shot, a blast, a repair) is
 * reconciled without teaching each one about components. */
#include "vehicle_salvage.h"

static SalvageVehicle g_local_buggy_salvage[MAX_BUGGIES];

/* A part coming off is a fact this layer records and the HOST renders: vehicle_salvage.h never touches
 * entities. A host with a brick-body world (the lobby) installs one of these and spawns a body through
 * brick_bodies/grb; the dedicated server leaves it NULL on purpose, because it deliberately keeps no
 * broken-brick bodies at all (brick_world_discard_bodies) -- the wreck's parts are visual only. */
typedef void (*BuggyShardFn)(int comp, int material, float x, float y, float z,
                             float vx, float vy, float vz, unsigned int seed);
static BuggyShardFn g_buggy_shard_spawn = NULL;
static inline void buggy_set_shard_spawn(BuggyShardFn fn) { g_buggy_shard_spawn = fn; }

/* ... and what the part is WORTH, which is another host decision (vehicle_salvage_loot.h maps a tier
 * onto an existing consumable; a host with no ground items simply leaves this NULL). Same seam, same
 * reason: the rules layer decides the tier, the host decides the world. */
typedef void (*BuggyLootFn)(int comp, int tier, int quantity, float x, float y, float z,
                            int scene_id, unsigned int now_ms);
static BuggyLootFn g_buggy_loot_spawn = NULL;
static inline void buggy_set_loot_spawn(BuggyLootFn fn) { g_buggy_loot_spawn = fn; }

/* buggy_shard_throw -- throw ONE detached part from where it actually sat: the rules' integer local
 * offset rotated by the car's yaw, plus the car's own velocity and a seeded kick (never the clock, so
 * two hosts watching the same car throw it the same way). */
static inline void buggy_shard_throw(const BuggyState *b, const SalvageVehicle *sv, int comp) {
    if (!g_buggy_shard_spawn) return;
    float r = -b->yaw * 0.0174532925f;
    float fwd_x = sinf(r), fwd_z = -cosf(r);      /* forward, the same convention the wheels use */
    float right_x = cosf(r), right_z = sinf(r);
    float ox = (float)vehicle_salvage_offset_centi(sv, comp, 0) * 0.01f;
    float oy = (float)vehicle_salvage_offset_centi(sv, comp, 1) * 0.01f;
    float oz = (float)vehicle_salvage_offset_centi(sv, comp, 2) * 0.01f;
    float wx = b->x + right_x * ox + fwd_x * oz;
    float wy = b->y + oy + 0.35f;                  /* where the part sat, a little above the ground */
    float wz = b->z + right_z * ox + fwd_z * oz;
    unsigned int seed = vehicle_burn_hash((unsigned int)(sv->entity_id ? sv->entity_id : 1) * 2654435761u
                                          ^ (unsigned int)comp * 3266489917u);
    float h = (float)(vehicle_burn_hash(seed) & 0xFFFFu) / 65535.0f;
    float kick = (comp == SALVAGE_COMP_CHASSIS) ? 1.2f : 2.6f;   /* a light part flies further */
    g_buggy_shard_spawn(comp, vehicle_salvage_material(comp), wx, wy, wz,
                        b->vx + (h - 0.5f) * 2.0f * kick, 1.5f + h * 2.0f * kick,
                        b->vz + (0.5f - h) * kick, seed);
}

/* Forward declaration: explode_splash is defined further down (it needs the projectile and brick
   machinery). Same reason the header's own prototype block exists -- buggy_tick_all runs first. */
static void explode_splash(float ex, float ey, float ez, unsigned char scene_id, int owner_id, int damage,
                           float splash_radius, int weapon, unsigned int now_ms);

/* TEST HOOK (named, off by default): hold every vendor stopped so a scripted client can observe a sale
 * without waiting out the park clock. Set ONLY by apps/server's SHANKPIT_TEST_VENDOR_AT, never by a normal
 * run -- the same convention as SHANKPIT_TEST_ZOMBIE_PAIR, which is how this project already lets a script
 * stand where a player would. */
static int g_vendor_test_hold;

#ifndef TRAFFIC_TARGET_CARS
#define TRAFFIC_TARGET_CARS 8
#endif
/* TRAFFIC (traffic.h): the host half. Once a second it tops the streets around the players up to
   TRAFFIC_TARGET_CARS from the free buggy slots, and it removes a car once every player is far from it. A car a
   player gets into stops being traffic. Every tick it rebuilds what a car must not drive into: every other car
   and every player standing in the street. Needs a road graph (traffic_build, from the level load); a level
   with no streets, or the quiet CONSTRUCT garage, gets none. */
static TrafficObstacle g_traffic_obs[MAX_BUGGIES + MAX_CLIENTS];
static int g_traffic_obs_n;
static unsigned int g_traffic_ticks;

static inline void traffic_host_tick(void) {
    g_traffic_obs_n = 0;
    if (!g_traffic_enabled || g_level_no_auto_traffic || traffic_road_count() == 0) return;
    TrafficViewer viewers[MAX_CLIENTS];
    int nv = 0, scene = -1;
    for (int p = 0; p < MAX_CLIENTS; p++) {
        PlayerState *ps = &local_state.players[p];
        if (!ps->active) continue;
        if (!ps->is_bot && nv < MAX_CLIENTS) {
            viewers[nv].x = ps->x; viewers[nv].z = ps->z; viewers[nv].yaw = ps->yaw; nv++;
            if (scene < 0) scene = ps->scene_id;
        }
        if (!ps->in_vehicle && g_traffic_obs_n < MAX_BUGGIES + MAX_CLIENTS) {
            g_traffic_obs[g_traffic_obs_n].x = ps->x; g_traffic_obs[g_traffic_obs_n].z = ps->z; g_traffic_obs_n++;
        }
    }
    for (int i = 0; i < MAX_BUGGIES; i++) {
        BuggyState *b = &local_state.buggies[i];
        if (!b->active) { traffic_release(i); continue; }
        if (traffic_owns(i)) {
            if (b->occupant_player_id >= 0 || b->health <= 0) { traffic_release(i); }
            else if (traffic_should_despawn(i, b, viewers, nv)) { b->active = 0; traffic_release(i); continue; }
        }
        g_traffic_obs[g_traffic_obs_n].x = b->x; g_traffic_obs[g_traffic_obs_n].z = b->z; g_traffic_obs_n++;
    }
    if (nv == 0 || (g_traffic_ticks++ % 60u) != 0u || traffic_active_count() >= TRAFFIC_TARGET_CARS) return;
    int slot = -1;
    for (int i = 0; i < MAX_BUGGIES; i++) if (!local_state.buggies[i].active) { slot = i; break; }
    if (slot < 0) return;
    float x, y, z, yaw;
    int from, to, lane, next;
    if (!traffic_pick_spawn(viewers, nv, g_traffic_obs, g_traffic_obs_n, &x, &y, &z, &yaw, &from, &to, &lane, &next)) return;
    BuggyState *nb = &local_state.buggies[slot];
    buggy_spawn_defaults(nb, slot, scene < 0 ? 0 : scene, x, z, yaw);
    nb->y = y + BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;
    nb->rocket = 0; nb->police = 0; nb->ice_cream = 0;
    traffic_adopt(slot, from, to, lane, next);
}

static inline void buggy_tick_all(unsigned int now_ms) {
    traffic_host_tick();
    for (int i = 0; i < MAX_BUGGIES; i++) {
        BuggyState *b = &local_state.buggies[i];
        if (!b->active) continue;
        /* Adopt this car's component state on first sight. b->fitted is what says "a new car": the id is
           the slot's, so the next car in a wreck's slot has the wreck's id, and going by the id alone gave
           it the wreck's parts -- none, a hull of 0 -- and it blew up the moment it was parked (2026-12-23).
           A car first seen already at 240 hull has genuinely lost parts, but nobody SAW them go, so its
           detach bits throw no shards. */
        SalvageVehicle *sv = &g_local_buggy_salvage[i];
        int adopted = 0;
        if (!b->fitted || !sv->active || sv->entity_id != b->id + 1 || sv->kind != (b->rocket ? 1 : 0)) {
            vehicle_salvage_reset(sv, b->rocket ? 1 : 0, b->id + 1);
            adopted = 1;
        }
        /* The handling fold: what is left of this car multiplies into the SAME PARENA handling rules,
           set per car right before its own simulate call (a car is not a different mod). */
        phys_set_buggy_salvage_permille(
            vehicle_salvage_handling_permille(sv, SALVAGE_CH_DRIVE_FORCE),
            vehicle_salvage_handling_permille(sv, SALVAGE_CH_TOP_SPEED),
            vehicle_salvage_handling_permille(sv, SALVAGE_CH_TURN_RATE),
            vehicle_salvage_handling_permille(sv, SALVAGE_CH_GRIP));
        float throttle = 0.0f;
        float steer_intent = 0.0f;
        float lift = 0.0f;
        int boost = 0;
        if (b->occupant_player_id >= 0 && b->occupant_player_id < MAX_CLIENTS) {
            PlayerState *occ = &local_state.players[b->occupant_player_id];
            b->scene_id = occ->scene_id;
            /* While driving a buggy:
               - occ->yaw is the driver's desired look/steer yaw (camera yaw target)
               - b->yaw is the buggy body yaw */
            throttle = occ->in_fwd;
            steer_intent = buggy_chase_steer_intent(b, throttle, occ->yaw);
            /* The rocket car's own two keys (br_phys.prn's lift and boost). The ordinary buggy
               ignores both, so this is safe for every car in the list. */
            lift = occ->in_lift ? 1.0f : 0.0f;
            boost = occ->in_boost;
        } else {
            b->occupant_player_id = -1;
            /* An unmanned POLICE car drives itself around its ring (police_patrol.h). That is what makes
               the third arm of PARENA's siren-trigger -- a moving cruiser with nobody in it -- audible at
               all; every other empty car still sits where it was left. */
            if (traffic_owns(i)) {
                traffic_intent(i, b, g_traffic_obs, g_traffic_obs_n, &throttle, &steer_intent);
            } else if (b->police || b->ice_cream) {
                float pth = 0.0f, pst = 0.0f;
                police_patrol_intent(b, now_ms, &pth, &pst);
                /* An unmanned VENDOR pulls over on the town clock (PARENA icecream-parked-for): while its
                   slot's stop window is open it PULLS INTO A BAY -- steering out past the driving offset to
                   the kerb itself and stopping there (police_patrol_park_intent) -- which is what opens the
                   window that sells the cone. The SLOT is the truck's own id, so two vendors in one district
                   take turns rather than parking together and leaving the street with no open window between
                   them. A host with no measured road, or a lane-less ring, has no bay to pull into and stops
                   the truck where it stands, exactly as before. A cruiser never stops, so a police car is
                   unaffected whatever the rule says. */
                if (b->ice_cream && (g_vendor_test_hold ||
                                     icecream_parked_for((int)(now_ms % 3600000u), b->id))) {
                    if (police_patrol_has_lane(b->id) && police_patrol_park_offset() > 0.0f) {
                        float bth = 0.0f, bst = 0.0f;
                        police_patrol_park_intent(b, now_ms, &bth, &bst);
                        pth = bth;
                        pst = bst;
                    } else {
                        pth = 0.0f;   /* nowhere to pull into: hold the brakes where the beat left it */
                    }
                }
                throttle = pth;
                steer_intent = pst;
            }
        }
        phys_set_scene(b->scene_id);
        if (b->boat && g_phys_boat_hook) {
            const PlayerState *at = b->occupant_player_id >= 0 && b->occupant_player_id < MAX_CLIENTS ? &local_state.players[b->occupant_player_id] : NULL;
            float ox = b->x, oz = b->z;
            g_phys_boat_hook(b, at ? at->in_drive_fwd : 0.0f, at ? at->in_drive_steer : 0.0f);
            float dx = b->x - ox, dz = b->z - oz; b->x = ox; b->z = oz; buggy_move_xz_blocked(b, dx, dz);      /* a pier is a box like any other */
        } else if (b->rally && rally_rules_installed()) {
            /* BEDROCK RACERS rally car (rally_car.h): driven straight from the stick -- throttle/brake on the
               forward axis, steering on the strafe axis (+ = right), the handbrake on JUMP, the sequential box on
               the shift buttons. Touching a shift button hands the box to the driver for good (no menu toggle). */
            RallyInput rin = rally_input_from_axes(0.0f, 0.0f, 0, 0, 0);
            if (b->occupant_player_id >= 0 && b->occupant_player_id < MAX_CLIENTS) {
                PlayerState *occ = &local_state.players[b->occupant_player_id];
                rin = rally_input_from_axes(occ->in_drive_fwd, occ->in_drive_steer, occ->in_jump,
                                            occ->in_gear_up, occ->in_gear_down);
                if ((occ->in_gear_up || occ->in_gear_down) && !b->manual) b->manual = 1;
                rin.clutch = occ->in_clutch;
                /* touching the clutch hands it, and the box, to the driver for good: from then the engine can stall */
                if (occ->in_clutch > 0.05f && !b->clutch_manual) { b->clutch_manual = 1; b->manual = 1; }
            }
            simulate_rally_car_state(b, &rin, SHANKPIT_NET_FIXED_DT);
        } else
        simulate_buggy_state_ex(b, throttle, steer_intent, SHANKPIT_NET_FIXED_DT,
                                b->occupant_player_id >= 0 || b->police || b->ice_cream || traffic_owns(i), lift, boost);
        {
            /* Seeded from the car's own id, so its flicker and fuse are that car's on every host.
               Reset on a respawned/replacement car rather than inheriting a dead one's burn. */
            VehicleBurn *vb = &g_local_buggy_burn[i];
            if (!b->fitted || !vb->active || vb->seed != (unsigned int)b->id + 1u) {
                vehicle_burn_reset(vb, 0, (unsigned int)b->id + 1u);
                vb->hull = (float)b->health;
            }
            b->fitted = 1;   /* its parts (above) and its fire are its own now */
            /* The buggy's hull is an int; the burn ladder works in float. This used to pass
               `&b->health` to a `float *` -- a real type error (float bits written into an int), not a
               warning to live with. The ladder now runs on the shadow, re-seeded whenever something
               else changed the hull (a shot, a repair), and the hull is written back as whole points. */
            if ((int)ceilf(vb->hull) != b->health) vb->hull = (float)b->health;
            if (vehicle_burn_tick(vb, &vb->hull) && !(g_vehicle_blast_hook && g_vehicle_blast_hook(i))) {
                const VehicleBurnRules *br = vehicle_burn_rules();
                explode_splash(b->x, b->y + 1.0f, b->z, (unsigned char)b->scene_id, -1,
                               br->blast_damage, (float)br->blast_radius_milli / 1000.0f,
                               WPN_MISSILE, now_ms);
            }
            b->health = (int)ceilf(vb->hull);
        }
        {
            /* The parts follow the authoritative hull -- whichever of the three moved it (a shot, a
               repair, the ladder above), the split is reconciled HERE, and a part that came off on
               this tick is thrown as a shard. Conservation is what makes this safe to do every tick:
               sync returns the hull it could represent, and the car is set to exactly that, so the
               two can never drift apart. */
            unsigned int fresh = 0;
            /* The parts add up to 300. A street car of another hull (a van's 440, a big rig's 1150) keeps its own, and they follow it
               in proportion: until 2026-12-25 every one of them was cut down to 300 the first time it was looked at. */
            int full = b->boat && g_phys_boat_hull ? g_phys_boat_hull(b->boat) : (int)(street_size(b, STREET_HULL, 3.0f) * 100.0f + 0.5f), odd = b->street > 0 || (b->boat && g_phys_boat_hull), whole = full > 0 && odd ? (b->health * 300 + full - 1) / full : b->health;
            int kept = vehicle_salvage_sync(sv, whole, &fresh);
            if (full <= 0 || !odd) b->health = kept; else if (kept != whole) b->health = kept * full / 300;
            if (fresh && !adopted && !b->boat)      /* (no wheel flies off a boat) */
                for (int c = 0; c < SALVAGE_MAX_COMPONENTS; c++) {
                    if (!(fresh & (1u << c))) continue;
                    buggy_shard_throw(b, sv, c);
                    if (g_buggy_loot_spawn) {
                        /* the tier is the deterministic roll at THIS tick; quantity is condition, and a
                           part destroyed in place has none left -- 1 (the garage's intact unbolt is
                           what yields 3, and that is S4's, not this slice's) */
                        unsigned int tick = (unsigned int)((unsigned long long)now_ms * 64ull / 1000ull); /* ~64 Hz tick index */
                        g_buggy_loot_spawn(c, vehicle_salvage_tier(sv, c, tick),
                                           vehicle_salvage_quantity(sv, c), b->x, b->y + 0.5f, b->z,
                                           b->scene_id, now_ms);
                    }
                }
        }
        if (b->occupant_player_id >= 0 && b->occupant_player_id < MAX_CLIENTS) {
            PlayerState *occ = &local_state.players[b->occupant_player_id];
            occ->x = b->x; occ->y = b->y; occ->z = b->z;
            if (b->boat > 1 && g_phys_boat_seat) { float at[3]; g_phys_boat_seat(b, at); occ->x = at[0]; occ->y = at[1]; occ->z = at[2]; }
            occ->vx = occ->vy = occ->vz = 0.0f;
            occ->on_ground = b->grounded;
        }
    }
}

/* ── Icelandic horse (Toledo mount) ─────────────────────────────────────────
 * Tölt: 4-beat amble. Smooth, no gallop bounce. Max speed 8 m/s on terrain.
 * Cannot fire weapons while mounted. Hoof audio keyed to tolt_phase.
 * Historically: Tyler rode this breed in Toledo 1040–1051 CE (TYLER archive
 * entry, Valentina Alcântara / Dawud al-Muthanna manuscript, c. 1045 CE).
 * ─────────────────────────────────────────────────────────────────────────── */

#define HORSE_MAX_SPEED   8.0f      /* m/s — built-in tölt top speed (horse_rules.prn owns the real one) */
#define HORSE_ACCEL       4.5f      /* m/s² */
#define HORSE_DECEL       6.0f      /* m/s² (natural friction) */
#define HORSE_TURN_DEG_S  90.0f     /* yaw rate deg/s at speed */
#define HORSE_STRIDE_HZ   2.8f      /* strides per second at full tölt */
#define HORSE_EYE_OFFSET  1.55f     /* rider eye height above ground */
#define HORSE_BACK_HEIGHT 1.15f     /* seat height above the ground -- HorseState.y is this */
#define HORSE_GRAVITY_MPS2 11.0f    /* the hop's gravity, m/s² */
#define HORSE_JUMP_COOLDOWN_TICKS 24
#define HORSE_FEED_COOLDOWN_TICKS 40

static inline void horse_spawn_defaults(HorseState *h, int id, int scene_id,
                                        float x, float z, float yaw) {
    memset(h, 0, sizeof(*h));
    h->active = 1;
    h->id = id;
    h->scene_id = scene_id;
    h->x = x; h->z = z;
    h->yaw = yaw;
    h->occupant_player_id = -1;
    float gy = terrain_sample_height(&g_scene_terrain, x, z);
    if (gy < 0.0f) gy = 0.0f;
    h->y = gy + HORSE_BACK_HEIGHT;
    h->grounded = 1;
    h->health = 200;
    h->stamina_milli = HORSE_STAMINA_MAX_MILLI;   /* a fresh horse is not blown */
    h->carrots = HORSE_START_CARROTS;
    h->skin = HORSE_SKIN_UNICORN;                 /* every horse in the world is a unicorn */
    /* The paddock it belongs to is wherever it was placed; its own stream is seeded from the slot so
       two horses in the same farm do not make the same decisions in lockstep. */
    h->home_x = x;
    h->home_z = z;
    h->rng = 0x9e3779b9u ^ (unsigned int)(id + 1) * 2654435761u;
    h->goal = HORSE_GOAL_IDLE;
    h->goal_x = x;
    h->goal_z = z;
    h->goal_until_ms = 0;      /* first tick picks a real goal */
    h->goal_act_at_ms = 0;
    h->frightened = 0;
    h->blown = 0;
    if (id >= 0 && id < MAX_HORSES) {
        g_horse_mind_init[id] = 0;
        g_horse_turn_overshoot[id] = 0;
        g_horse_poop_at_ms[id] = 0;
        g_horse_poop_due_ms[id] = 0;
    }
    horse_reflux(REFLUX_ACTION_HORSE_SPAWNED, id, scene_id, (int)h->skin);
}

static inline HorseState *horse_find_nearby(int scene_id, float x, float y,
                                             float z, float radius) {
    float rr = radius * radius;
    for (int i = 0; i < MAX_HORSES; i++) {
        HorseState *h = &local_state.horses[i];
        if (!h->active || h->scene_id != scene_id) continue;
        float dx = h->x - x, dy = h->y - y, dz = h->z - z;
        if ((dx*dx + dy*dy + dz*dz) <= rr) return h;
    }
    return NULL;
}

static inline int horse_try_enter(PlayerState *p, HorseState *h) {
    if (!p || !h || !h->active || h->occupant_player_id >= 0) return 0;
    h->occupant_player_id = p->id;
    p->in_vehicle = 1;
    p->vehicle_type = VEH_HORSE;
    p->x = h->x; p->y = h->y + HORSE_EYE_OFFSET; p->z = h->z;
    p->vx = p->vy = p->vz = 0.0f;
    p->on_ground = h->grounded;
    printf("[HORSE] mount player=%d horse=%d\n", p->id, h->id);
    horse_reflux(REFLUX_ACTION_HORSE_MOUNTED, h->id, p->id, 0);
    return 1;
}

static inline int horse_try_exit(PlayerState *p, HorseState *h) {
    if (!p || !h || h->occupant_player_id != p->id) return 0;
    float r = -h->yaw * 0.0174532925f;
    float right_x = cosf(r), right_z = sinf(r);
    p->x = h->x + right_x * 2.5f;
    p->z = h->z + right_z * 2.5f;
    p->y = terrain_sample_height(&g_scene_terrain, p->x, p->z);
    if (p->y < 0.0f) p->y = 0.0f;
    p->in_vehicle = 0;
    p->vehicle_type = VEH_NONE;
    p->on_ground = 1;
    h->occupant_player_id = -1;
    printf("[HORSE] dismount player=%d horse=%d speed=%.2f\n", p->id, h->id, h->speed);
    /* Back to its own afternoon immediately: a dismounted horse that stood there for a second first
       looked broken, and the goal tick would otherwise wait out the rider's leftover deadline. */
    h->goal_until_ms = 0;
    horse_reflux(REFLUX_ACTION_HORSE_DISMOUNTED, h->id, p->id, (int)(h->speed * 1000.0f));
    return 1;
}

/* horse_nearest_player -- who, if anyone, has walked up to this loose horse (the spook input). A
 * player riding another horse does not spook it: horses are herd animals, not jumpy about their own. */
static inline int horse_nearest_player(const ServerState *st, int scene_id, float x, float z, float radius) {
    float rr = radius * radius;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &st->players[i];
        if (!p->active || p->state != STATE_ALIVE || p->scene_id != scene_id) continue;
        if (p->in_vehicle && p->vehicle_type == VEH_HORSE) continue;
        float dx = p->x - x, dz = p->z - z;
        if (dx * dx + dz * dz <= rr) return p->id;
    }
    return -1;
}

/* horse_rng -- the horse's own LCG. Small, deterministic, per-horse: the same seed and the same
 * ticks produce the same afternoon, which is what lets horse_test.c assert a decision instead of
 * watching one. Never the global rand(): two horses in one farm must not steer each other. */
static inline unsigned int horse_rng(unsigned int *state) {
    *state = (*state) * 1664525u + 1013904223u;
    return (*state) >> 8;
}

/* ── piles (packages/simulation/horse_poop.h): what a farm unavoidably produces ────────────── */

/* horse_pile_drop -- put one pile behind this horse's tail and say so on REFLUX. The position is
 * the horse's own origin pushed BACK along its heading (behind, not under its nose) with a little
 * sideways slop from its own RNG stream, sat on the terrain. When the paddock is full the OLDEST
 * pile is recycled: the one about to expire anyway is worth less than the one being looked at. */
static inline int horse_pile_drop(int slot, HorseState *h, unsigned int now_ms) {
    const HorsePoop *p = horse_poop();
    int idx = -1;
    for (int i = 0; i < MAX_HORSE_PILES; i++)
        if (!local_state.piles[i].active) { idx = i; break; }
    if (idx < 0) {
        unsigned int oldest_age = 0;
        idx = 0;
        for (int i = 0; i < MAX_HORSE_PILES; i++) {
            unsigned int age = now_ms - local_state.piles[i].born_ms;
            if (age >= oldest_age) { oldest_age = age; idx = i; }
        }
    }
    HorsePile *pile = &local_state.piles[idx];
    float rad = h->yaw * 0.0174532925f;
    float behind = (float)p->behind_milli() * 0.001f;
    float spread = (float)p->spread_milli() * 0.001f;
    float side = ((float)((int)(horse_rng(&h->rng) % 2001u) - 1000)) * 0.001f * spread;
    pile->active = 1;
    pile->scene_id = h->scene_id;
    pile->horse_id = h->id;
    pile->x = h->x - sinf(rad) * behind + cosf(rad) * side;
    pile->z = h->z - cosf(rad) * behind - sinf(rad) * side;
    float gy = terrain_sample_height(&g_scene_terrain, pile->x, pile->z);
    if (gy < 0.0f) gy = 0.0f;
    pile->y = gy;
    pile->born_ms = now_ms;
    g_horse_pile_rev++;
    horse_reflux(REFLUX_ACTION_HORSE_POOPED, slot, idx, p->lifetime_ms());
    return idx;
}

/* horse_piles_expire -- the paddock reclaims its own. Returns how many piles are still live. */
static inline int horse_piles_expire(unsigned int now_ms) {
    int lifetime = horse_poop()->lifetime_ms();
    if (lifetime < 0) lifetime = 0;
    int alive = 0;
    for (int i = 0; i < MAX_HORSE_PILES; i++) {
        HorsePile *p = &local_state.piles[i];
        if (!p->active) continue;
        if ((unsigned int)lifetime <= (unsigned int)(now_ms - p->born_ms)) {
            p->active = 0;
            g_horse_pile_rev++;
            continue;
        }
        alive++;
    }
    return alive;
}

/* horse_poop_tick -- a LOOSE horse's digestive clock, driven by the goal it is doing: grazing
 * produces, wandering produces slower, standing or bolting produces nothing. A horse with a rider is
 * doing the rider's thing instead, so horse_tick_all does not call this for one. */
static inline void horse_poop_tick(int slot, HorseState *h, unsigned int now_ms) {
    int interval = horse_poop()->interval_ms(h->goal);
    if (interval <= 0) { g_horse_poop_at_ms[slot] = 0; return; }
    unsigned int at = g_horse_poop_at_ms[slot];
    if (at == 0) { g_horse_poop_at_ms[slot] = now_ms + (unsigned int)interval; return; }
    if (now_ms >= at) {
        horse_pile_drop(slot, h, now_ms);
        g_horse_poop_at_ms[slot] = now_ms + (unsigned int)interval;
    }
}

/* horse_poop_after_carrot -- a carrot goes in the front and comes out the back. A carrot is
 * DIGESTION, not a goal: even a ridden or standing horse drops this one, which is why it has its own
 * deadline instead of riding the goal-driven interval above. */
static inline void horse_poop_after_carrot(HorseState *h, unsigned int now_ms) {
    if (!h || h->id < 0 || h->id >= MAX_HORSES) return;
    int delay = horse_poop()->after_carrot_ms();
    if (delay <= 0) return;
    g_horse_poop_due_ms[h->id] = now_ms + (unsigned int)delay;
}

static inline void horse_poop_carrot_tick(int slot, HorseState *h, unsigned int now_ms) {
    unsigned int at = g_horse_poop_due_ms[slot];
    if (at == 0 || now_ms < at) return;
    g_horse_poop_due_ms[slot] = 0;
    horse_pile_drop(slot, h, now_ms);
}

/* horse_goal_change -- commit to a goal: hold it for a PARENA-owned duration, choose where it is
 * trying to be (inside its own paddock, aimed a little wrong, MISHRI-style), and wait out a MISHRI
 * reaction window before acting on it. Dispatched to REFLUX at the moment the decision lands. */
static inline void horse_goal_change(int slot, HorseState *h, int goal, unsigned int now_ms) {
    const HorseGoals *g = horse_goals();
    HumannessState *mind = &g_horse_mind[slot];
    int duration_ms = g->goal_duration_ms(goal);
    if (duration_ms < 0) duration_ms = 0;
    int radius_milli = g->goal_radius_milli(goal);

    h->goal = goal;
    h->goal_until_ms = now_ms + (unsigned int)duration_ms;
    h->goal_act_at_ms = now_ms + humanness_reaction_delay_ms(mind, (uint32_t)g->goal_react_base_ms(goal));

    if (goal == HORSE_GOAL_IDLE) {
        h->goal_x = h->x;
        h->goal_z = h->z;
    } else if (goal == HORSE_GOAL_FLEE) {
        /* Flee is not "go to a place", it is "go away from here": a point 12 m behind its own
           nose, so it runs off along the heading it already had rather than through a fence corner. */
        float away = (h->yaw + 180.0f) * 0.0174532925f;
        h->goal_x = h->x + sinf(away) * 12.0f;
        h->goal_z = h->z + cosf(away) * 12.0f;
    } else if (goal == HORSE_GOAL_HOME || radius_milli <= 0) {
        h->goal_x = h->home_x;
        h->goal_z = h->home_z;
    } else {
        unsigned int r = horse_rng(&h->rng);
        float angle = (float)(r % 360u) +
                      humanness_aim_noise(mind, (float)g->goal_jitter_skill_permille() * 0.001f);
        float rad = angle * 0.0174532925f;
        float reach = (float)radius_milli * 0.001f;
        float dist = reach * (0.35f + (float)((r >> 9) % 66u) * 0.01f);
        h->goal_x = h->home_x + sinf(rad) * dist;
        h->goal_z = h->home_z + cosf(rad) * dist;
    }
    horse_reflux(REFLUX_ACTION_HORSE_GOAL_CHANGED, slot, goal, duration_ms);
}

/* horse_goal_tick -- one tick of a LOOSE horse's own afternoon. Called only when nobody is riding:
 * with a rider the horse is doing the rider's thing instead. */
static inline void horse_goal_tick(int slot, HorseState *h, unsigned int now_ms, float max_speed) {
    const HorseGoals *g = horse_goals();
    const float dt = SHANKPIT_NET_FIXED_DT;
    HumannessState *mind = &g_horse_mind[slot];

    if (!g_horse_mind_init[slot]) {
        humanness_state_init(mind, now_ms);
        g_horse_mind_init[slot] = 1;
        g_horse_turn_overshoot[slot] = 0;
    }
    humanness_tick_mood(mind, now_ms);

    float spook_radius = (float)g->startle_radius_milli() * 0.001f;
    int spooker = horse_nearest_player(&local_state, h->scene_id, h->x, h->z, spook_radius);
    if (spooker >= 0 && !h->frightened) {
        h->frightened = 1;
        humanness_get_startled(mind, now_ms);
        horse_goal_change(slot, h, HORSE_GOAL_FLEE, now_ms);
        horse_reflux(REFLUX_ACTION_HORSE_STARTLED, slot, spooker, 0);
    }

    float dx = h->goal_x - h->x, dz = h->goal_z - h->z;
    float dist = sqrtf(dx * dx + dz * dz);
    float reached = (float)g->goal_reached_milli() * 0.001f;

    if (h->goal_until_ms == 0 || now_ms >= h->goal_until_ms ||
        (dist <= reached && h->goal != HORSE_GOAL_IDLE)) {
        int next;
        if (h->frightened && spooker >= 0) {
            next = HORSE_GOAL_FLEE;          /* still spooked -- keep running */
        } else {
            if (h->frightened) h->frightened = 0;  /* it got away, and it knows it */
            int roll = (int)(horse_rng(&h->rng) % 1000u);
            next = g->goal_pick(roll, h->stamina_milli, (int)mind->mood);
        }
        horse_goal_change(slot, h, next, now_ms);
        dx = h->goal_x - h->x;
        dz = h->goal_z - h->z;
        dist = sqrtf(dx * dx + dz * dz);
    }

    /* A goal is a heading and a pace, not a path -- and nothing happens during the reaction window. */
    float wanted = 0.0f;
    if (now_ms >= h->goal_act_at_ms && h->goal != HORSE_GOAL_IDLE && dist > reached) {
        wanted = (float)g->goal_speed_milli(h->goal) * 0.001f;
        if (wanted > max_speed) wanted = max_speed;
        float target_yaw = atan2f(dx, dz) * 57.2957795f;
        humanness_smooth_turn_step(&h->yaw, target_yaw, HORSE_TURN_DEG_S * 0.5f, dt, mind,
                                   &g_horse_turn_overshoot[slot]);
    }

    /* A loose horse does not spend stamina working: standing it gets it back, and a grazing horse
       gets it back faster -- that is what the grass is for. The Zelda wheel refills by walking away
       and eating, not only by the carrots in your bag. */
    if (h->goal == HORSE_GOAL_GRAZE && dist <= reached) {
        horse_stamina_acc_add(h, (float)g->graze_restore_milli((int)mind->mood) * dt);
    } else if (fabsf(h->speed) < 0.5f) {
        horse_stamina_acc_add(h, (float)horse_rules()->stamina_regen_milli() * dt);
    }

    if (h->stamina_milli > 0) h->blown = 0;

    /* Ease into and out of the walk; the shared movement tail below integrates it. */
    if (wanted > h->speed) {
        h->speed += HORSE_ACCEL * dt;
        if (h->speed > wanted) h->speed = wanted;
    } else {
        float decel = HORSE_DECEL * dt;
        if (h->speed > wanted) { h->speed -= decel; if (h->speed < wanted) h->speed = wanted; }
    }
    if (h->speed > max_speed) h->speed = max_speed;

    /* Fences are real. A goal can only place a TARGET, never a wall, so the step we are about to take
       is traced against the map and, if something is in the way, the horse turns along it instead of
       walking through it -- a paddock horse slides down its own fence rather than ghosting into the
       barn. Boxed in on both sides, it stops and waits: shoving through is what the old behaviour did. */
    if (fabsf(h->speed) > 0.05f) {
        float step = h->speed * dt;
        float rad_h = h->yaw * 0.0174532925f;
        float hx, hy, hz, nxn, nyn, nzn;
        float nx = h->x + sinf(rad_h) * step;
        float nz = h->z + cosf(rad_h) * step;
        if (trace_map_boxes(h->x, h->y, h->z, nx, h->y, nz, &hx, &hy, &hz, &nxn, &nyn, &nzn)) {
            int cleared = 0;
            for (int side = 0; side < 2 && !cleared; side++) {
                float try_yaw = h->yaw + (side == 0 ? 90.0f : -90.0f);
                float try_rad = try_yaw * 0.0174532925f;
                float tx = h->x + sinf(try_rad) * step * 2.0f;
                float tz = h->z + cosf(try_rad) * step * 2.0f;
                if (!trace_map_boxes(h->x, h->y, h->z, tx, h->y, tz, &hx, &hy, &hz, &nxn, &nyn, &nzn)) {
                    h->yaw = try_yaw;
                    cleared = 1;
                }
            }
            if (!cleared) h->speed = 0.0f;
        }
    }
}

static inline void horse_tick_all(unsigned int now_ms) {
    const float dt = SHANKPIT_NET_FIXED_DT;
    const HorseRules *rules = horse_rules();
    horse_piles_expire(now_ms);   /* the paddock reclaims piles older than PARENA's lifetime */
    for (int i = 0; i < MAX_HORSES; i++) {
        HorseState *h = &local_state.horses[i];
        if (!h->active) continue;

        float throttle = 0.0f;
        float yaw_target = h->yaw;
        PlayerState *rider = NULL;
        if (h->occupant_player_id >= 0 && h->occupant_player_id < MAX_CLIENTS) {
            rider = &local_state.players[h->occupant_player_id];
            h->scene_id = rider->scene_id;
            throttle = rider->in_fwd;
            yaw_target = rider->yaw;
        } else {
            h->occupant_player_id = -1;
        }

        if (h->jump_cooldown > 0) h->jump_cooldown--;
        if (h->feed_cooldown > 0) h->feed_cooldown--;

        /* Fatigue: a blown horse moves at a fraction of its top speed, not zero -- the Zelda wheel
           empties and the sprint drops to a jog. The fraction itself is a rule, not a constant. */
        float max_speed = (float)rules->max_speed_milli() * (float)rules->fatigue_permille(h->stamina_milli) / 1000000.0f;
        if (max_speed < 0.5f) max_speed = 0.5f;

        if (!rider) {
            /* Nobody on its back: the horse has its own afternoon (MISHRI mood + PARENA goals). */
            horse_goal_tick(i, h, now_ms, max_speed);
        } else {
        /* Smooth yaw toward rider look direction — horse turns by leaning */
        float yaw_err = yaw_target - h->yaw;
        while (yaw_err >  180.0f) yaw_err -= 360.0f;
        while (yaw_err < -180.0f) yaw_err += 360.0f;
        float speed_frac = h->speed / max_speed;
        float turn_rate = HORSE_TURN_DEG_S * speed_frac;
        float yaw_delta = yaw_err * turn_rate * dt * 0.05f;
        if (fabsf(yaw_delta) > fabsf(yaw_err)) yaw_delta = yaw_err;
        h->yaw += yaw_delta;

        /* Tölt acceleration: smooth ramp, no discrete gait transition */
        if (throttle > 0.05f) {
            h->speed += HORSE_ACCEL * throttle * dt;
            if (h->speed > max_speed) h->speed = max_speed;
        } else if (throttle < -0.05f) {
            h->speed += throttle * HORSE_ACCEL * dt; /* rein back */
            if (h->speed < -2.0f) h->speed = -2.0f;
        } else {
            float decel = HORSE_DECEL * dt;
            if (h->speed > 0.0f) { h->speed -= decel; if (h->speed < 0.0f) h->speed = 0.0f; }
            else if (h->speed < 0.0f) { h->speed += decel; if (h->speed > 0.0f) h->speed = 0.0f; }
        }
        if (h->speed > max_speed) h->speed = max_speed;

        /* Stamina: tölt burns it, standing still refills it, a carrot tops it back up. */
        float spd = fabsf(h->speed);
        if (h->grounded && spd < 0.5f) {
            h->stamina_acc += (float)rules->stamina_regen_milli() * dt;
        } else if (spd >= 0.5f) {
            h->stamina_acc -= (float)rules->tolt_drain_milli((int)(spd * 1000.0f)) * dt;
        }
        if (h->stamina_acc >= 1.0f) {
            int whole = (int)h->stamina_acc;
            h->stamina_acc -= (float)whole;
            h->stamina_milli += whole;
            if (h->stamina_milli > HORSE_STAMINA_MAX_MILLI) h->stamina_milli = HORSE_STAMINA_MAX_MILLI;
        } else if (h->stamina_acc <= -1.0f) {
            int whole = (int)(-h->stamina_acc);
            h->stamina_acc += (float)whole;
            h->stamina_milli -= whole;
            if (h->stamina_milli < 0) h->stamina_milli = 0;
            /* Edge-triggered: a spent horse says so ONCE, not once per tick while it stays empty. */
            if (h->stamina_milli == 0 && !h->blown) {
                h->blown = 1;
                horse_reflux(REFLUX_ACTION_HORSE_BLOWN, i, 0, 0);
            }
        }

        /* A carrot: BTN_ABILITY_2 (right mouse / LT) while mounted. Weapons are already disabled
           under a rider, so that button is free -- feed instead of fire. */
        if (rider && rider->in_ability2 && h->feed_cooldown == 0 &&
            h->carrots > 0 && h->stamina_milli < HORSE_STAMINA_MAX_MILLI) {
            h->carrots--;
            h->stamina_milli += rules->carrot_restore_milli();
            if (h->stamina_milli > HORSE_STAMINA_MAX_MILLI) h->stamina_milli = HORSE_STAMINA_MAX_MILLI;
            h->feed_cooldown = HORSE_FEED_COOLDOWN_TICKS;
            printf("[HORSE] carrot horse=%d carrots=%d stamina=%d\n", h->id, h->carrots, h->stamina_milli);
            horse_reflux(REFLUX_ACTION_HORSE_FED, i, h->carrots, h->stamina_milli);
            horse_poop_after_carrot(h, now_ms);   /* it comes out the other end in a moment */
        }
        } /* end rider-driven */

        /* Move along yaw */
        float rad = h->yaw * 0.0174532925f;
        h->vx = sinf(rad) * h->speed;
        h->vz = cosf(rad) * h->speed;
        h->x += h->vx * dt;
        h->z += h->vz * dt;

        float gy = terrain_sample_height(&g_scene_terrain, h->x, h->z);
        if (gy < 0.0f) gy = 0.0f;
        float target_y = gy + HORSE_BACK_HEIGHT;

        /* The jump: a hop with real gravity, NOT the rocket car's flight. Space is BTN_JUMP, which
           the rider's own PlayerState already carries every tick. */
        if (rider && rider->in_jump && h->jump_cooldown == 0 &&
            rules->can_jump(h->stamina_milli, h->grounded)) {
            h->jump_vy = (float)rules->jump_speed_milli() / 1000.0f;
            h->stamina_milli -= rules->jump_cost_milli();
            if (h->stamina_milli < 0) h->stamina_milli = 0;
            h->jump_cooldown = HORSE_JUMP_COOLDOWN_TICKS;
            h->grounded = 0;
            printf("[HORSE] jump horse=%d stamina=%d\n", h->id, h->stamina_milli);
            horse_reflux(REFLUX_ACTION_HORSE_JUMPED, i, h->stamina_milli, (int)(h->jump_vy * 1000.0f));
            if (h->stamina_milli == 0 && !h->blown) {
                h->blown = 1;
                horse_reflux(REFLUX_ACTION_HORSE_BLOWN, i, 0, 0);
            }
        }

        if (!h->grounded || h->jump_vy > 0.0f) {
            h->jump_vy -= HORSE_GRAVITY_MPS2 * dt;
            h->y += h->jump_vy * dt;
            if (h->y <= target_y && h->jump_vy <= 0.0f) {
                h->y = target_y;
                h->jump_vy = 0.0f;
                h->grounded = 1;
            }
        } else {
            /* Terrain follow — no bounce; tölt is smooth */
            h->y += (target_y - h->y) * 8.0f * dt;
            h->grounded = (h->y <= target_y + 0.05f);
        }

        /* Advance tölt phase — drives hoof audio via player model */
        h->tolt_phase += HORSE_STRIDE_HZ * (h->speed / max_speed) * dt;
        if (h->tolt_phase >= 1.0f) h->tolt_phase -= 1.0f;
        if (h->tolt_phase < 0.0f) h->tolt_phase += 1.0f;

        /* Sync rider position */
        if (rider) {
            rider->x = h->x;
            rider->y = h->y + HORSE_EYE_OFFSET;
            rider->z = h->z;
            rider->vx = rider->vy = rider->vz = 0.0f;
            rider->on_ground = h->grounded;
            /* Weapons disabled while mounted — tölt mount is not a war horse */
            rider->is_shooting = 0;
        }

        /* What comes out the other end. A carrot is on its own deadline (a ridden horse drops it
           too); the goal-driven interval only applies while nobody is on its back. */
        horse_poop_carrot_tick(i, h, now_ms);
        if (!rider) horse_poop_tick(i, h, now_ms);
    }
}

static inline HelicopterState *heli_find_nearby(int scene_id, float x, float y, float z, float radius) {
    float rr = radius * radius;
    for (int i = 0; i < MAX_HELICOPTERS; i++) {
        HelicopterState *h = &local_state.helicopters[i];
        if (!h->active || h->scene_id != scene_id) continue;
        float dx = h->x - x, dy = h->y - y, dz = h->z - z;
        if ((dx * dx + dy * dy + dz * dz) <= rr) return h;
    }
    return NULL;
}

static inline int heli_try_place_player(PlayerState *p, HelicopterState *h, float ox, float oz) {
    float px = h->x + ox;
    float pz = h->z + oz;
    if (!heli_point_collides(px, h->y + 1.0f, pz) && !heli_point_collides(px, h->y + 2.0f, pz)) {
        p->x = px; p->y = h->y; p->z = pz;
        return 1;
    }
    return 0;
}

static inline void scene_request_transition(int scene_id) {
    if (local_state.transition_timer > 0) return;
    local_state.pending_scene = scene_id;
    local_state.transition_timer = 12;
}

static inline void scene_tick_transition() {
    if (local_state.transition_timer <= 0) return;
    local_state.transition_timer--;
    if (local_state.transition_timer == 0 && local_state.pending_scene >= 0) {
        scene_load(local_state.pending_scene);
        local_state.pending_scene = -1;
    }
}

static void ctf_training_on_episode_begin(void) {}
static void ctf_training_on_step(unsigned int now_ms) { (void)now_ms; }
static void ctf_training_on_episode_end(int winning_team) { (void)winning_team; }

static void ctf_add_reward(int player_id, float amount, const char *reason, CtfBotRewardBreakdown *b) {
    if (player_id < 0 || player_id >= MAX_CLIENTS) return;
    PlayerState *p = &local_state.players[player_id];
    if (!p->active || !p->is_bot) return;
    p->ctf_cumulative_reward += amount;
    p->ctf_last_reward = amount;
    p->accumulated_reward += amount;
    if (b) b->total += amount;
    if (local_state.game_mode == MODE_HEADED_BOT)
        headed_policy_reinforce(player_id, amount);
    if (reason && (amount != 0.0f)) {
        printf("[CTFB_REWARD] bot=%d reason=%s amount=%.2f total=%.2f\n", player_id, reason, amount, p->ctf_cumulative_reward);
    }
}

static void ctf_reset_flag(int team_id) {
    CtfFlagState *f = &local_state.ctf.flags[team_id];
    f->state = FLAG_AT_HOME;
    f->carrier_id = -1;
    f->x = f->home_x; f->y = f->home_y; f->z = f->home_z;
    f->dropped_until_ms = 0;
}

static void ctf_init_match_state(int scene_id) {
    memset(&local_state.ctf, 0, sizeof(local_state.ctf));
    local_state.ctf.active = 1;
    local_state.ctf.scene_id = scene_id;
    local_state.ctf.score_limit = CTFB_SCORE_LIMIT;
    for (int team = 0; team < 2; team++) {
        CtfFlagState *f = &local_state.ctf.flags[team];
        f->owning_team_id = team;
        f->scene_id = scene_id;
        if (!get_ctf_flag_home(scene_id, team, &f->home_x, &f->home_y, &f->home_z)) {
            float sx, sy, sz, ex, ey, ez;
            if (scene_get_team_base_marker(scene_id, team, &sx, &sy, &sz, &ex, &ey, &ez)) {
                f->home_x = sx; f->home_y = sy; f->home_z = sz;
            }
        }
        ctf_reset_flag(team);
    }
}

static void ctf_drop_flag_from_carrier(int player_id, unsigned int now_ms) {
    if (player_id < 0 || player_id >= MAX_CLIENTS) return;
    PlayerState *p = &local_state.players[player_id];
    if (p->carried_flag_team_id < 0 || p->carried_flag_team_id > 1) return;
    CtfFlagState *flag = &local_state.ctf.flags[p->carried_flag_team_id];
    flag->state = FLAG_DROPPED;
    flag->carrier_id = -1;
    flag->x = p->x; flag->y = p->y + 2.0f; flag->z = p->z;
    flag->dropped_until_ms = now_ms + CTFB_DROPPED_RETURN_MS;
    flag->last_interaction_ms = now_ms;
    p->carried_flag_team_id = -1;
}


static void build_ctf_bot_observation(int bot_id, CtfBotObservation *out) {
    memset(out, 0, sizeof(*out));
    PlayerState *p = &local_state.players[bot_id];
    int my_team = p->team_id;
    int enemy = ctf_enemy_team(my_team);
    CtfFlagState *my_flag = &local_state.ctf.flags[my_team];
    CtfFlagState *enemy_flag = &local_state.ctf.flags[enemy];
    out->bot_id = bot_id; out->my_team_id = my_team; out->enemy_team_id = enemy;
    out->has_enemy_flag = (p->carried_flag_team_id == enemy);
    out->my_flag_state = my_flag->state; out->enemy_flag_state = enemy_flag->state;
    out->my_flag_carrier_id = my_flag->carrier_id; out->enemy_flag_carrier_id = enemy_flag->carrier_id;
    float dx = enemy_flag->x - p->x, dz = enemy_flag->z - p->z;
    out->dist_enemy_flag = sqrtf(dx*dx + dz*dz);
    dx = my_flag->x - p->x; dz = my_flag->z - p->z;
    out->dist_own_flag = sqrtf(dx*dx + dz*dz);
    float cx, cy, cz, cr = CTFB_CAPTURE_RADIUS;
    if (get_ctf_capture_zone(p->scene_id, my_team, &cx, &cy, &cz, &cr)) {
        dx = cx - p->x; dz = cz - p->z; out->dist_own_capture_zone = sqrtf(dx*dx + dz*dz);
    }
    out->health = p->health;
    out->current_weapon = p->current_weapon;
    out->attack_suppressed_for_flag = out->has_enemy_flag;
    out->team_score = local_state.team_scores[my_team];
    out->enemy_score = local_state.team_scores[enemy];
}

static int select_ctf_bot_intent(PlayerState *me) {
    int my_team = me->team_id;
    int enemy = ctf_enemy_team(my_team);
    CtfFlagState *my_flag = &local_state.ctf.flags[my_team];
    CtfFlagState *enemy_flag = &local_state.ctf.flags[enemy];
    if (me->carried_flag_team_id == enemy) return CTF_BOT_INTENT_RETURN_HOME;
    if (my_flag->state == FLAG_CARRIED) return CTF_BOT_INTENT_CHASE_CARRIER;
    if (my_flag->state == FLAG_DROPPED) return CTF_BOT_INTENT_RECOVER_FLAG;
    if (enemy_flag->state == FLAG_CARRIED && team_id_is_valid(enemy_flag->carrier_id)) return CTF_BOT_INTENT_ESCORT;
    return CTF_BOT_INTENT_ATTACK_FLAG;
}

static void ctf_handle_use_interactions(PlayerState *p, unsigned int now_ms) {
    if (!p->in_use || p->use_was_down) return;
    int my_team = p->team_id;
    int enemy = ctf_enemy_team(my_team);
    CtfFlagState *enemy_flag = &local_state.ctf.flags[enemy];
    CtfFlagState *my_flag = &local_state.ctf.flags[my_team];
    if (p->carried_flag_team_id < 0 && enemy_flag->state != FLAG_CARRIED) {
        float dx = enemy_flag->x - p->x, dz = enemy_flag->z - p->z;
        if ((dx*dx + dz*dz) <= (CTFB_USE_RADIUS * CTFB_USE_RADIUS)) {
            enemy_flag->state = FLAG_CARRIED;
            enemy_flag->carrier_id = p->id;
            enemy_flag->last_interaction_ms = now_ms;
            p->carried_flag_team_id = enemy;
            ctf_add_reward(p->id, 80.0f, "pickup_enemy_flag", NULL);
            return;
        }
    }
    if (my_flag->state == FLAG_DROPPED) {
        float dx = my_flag->x - p->x, dz = my_flag->z - p->z;
        if ((dx*dx + dz*dz) <= (CTFB_USE_RADIUS * CTFB_USE_RADIUS)) {
            ctf_reset_flag(my_team);
            my_flag->last_interaction_ms = now_ms;
            ctf_add_reward(p->id, 40.0f, "return_own_flag", NULL);
            return;
        }
    }
}

static void ctf_tick_flags(unsigned int now_ms) {
    if (!local_state.ctf.active) return;
    for (int t = 0; t < 2; t++) {
        CtfFlagState *f = &local_state.ctf.flags[t];
        if (f->state == FLAG_CARRIED) {
            if (f->carrier_id < 0 || f->carrier_id >= MAX_CLIENTS || !local_state.players[f->carrier_id].active || local_state.players[f->carrier_id].state == STATE_DEAD) {
                f->state = FLAG_DROPPED;
                f->carrier_id = -1;
                f->dropped_until_ms = now_ms + CTFB_DROPPED_RETURN_MS;
            } else {
                PlayerState *carrier = &local_state.players[f->carrier_id];
                f->x = carrier->x; f->y = carrier->y + 10.0f; f->z = carrier->z;
            }
        } else if (f->state == FLAG_DROPPED && now_ms >= f->dropped_until_ms) {
            ctf_reset_flag(t);
        }
    }
}

static void ctf_try_capture(PlayerState *p, unsigned int now_ms) {
    int my_team = p->team_id;
    int enemy = ctf_enemy_team(my_team);
    if (p->carried_flag_team_id != enemy) return;
    CtfFlagState *my_flag = &local_state.ctf.flags[my_team];
    if (my_flag->state != FLAG_AT_HOME) return;
    float cx, cy, cz, radius = CTFB_CAPTURE_RADIUS;
    if (!get_ctf_capture_zone(p->scene_id, my_team, &cx, &cy, &cz, &radius)) return;
    float dx = cx - p->x, dz = cz - p->z;
    if ((dx*dx + dz*dz) > (radius * radius)) return;
    local_state.team_scores[my_team]++;
    local_state.ctf.capture_scores[my_team] = local_state.team_scores[my_team];
    local_state.ctf.event_counter++;
    ctf_add_reward(p->id, 500.0f, "capture_flag", NULL);
    ctf_reset_flag(enemy);
    p->carried_flag_team_id = -1;
    if (local_state.team_scores[my_team] >= local_state.score_limit) {
        local_state.match_over = 1;
        local_state.winning_team = my_team;
        ctf_training_on_episode_end(my_team);
    }
    (void)now_ms;
}

static void ctf_try_carry_melee(PlayerState *attacker, unsigned int now_ms) {
    if (attacker->carried_flag_team_id < 0) return;
    if (attacker->ctf_melee_cooldown_ms > now_ms) return;
    /* Reuse knife melee envelope (trace + range gate); CTFB keeps its own damage/cooldown as source of truth. */
    attacker->ctf_melee_cooldown_ms = now_ms + CTFB_CARRY_MELEE_COOLDOWN_MS;
    attacker->is_shooting = 3;
    phys_try_melee_strike(attacker, local_state.players, CTFB_CARRY_MELEE_DAMAGE, 16, 0, now_ms, mode_respawn_delay_ms(local_state.game_mode));
}

static float story_boss_weapon_damage(int weapon) {
    if (weapon >= 0 && weapon < MAX_WEAPONS) return (float)WPN_STATS[weapon].dmg;
    return 8.0f;
}

static void story_clear_swarm(void) {
    memset(local_state.story_swarm, 0, sizeof(local_state.story_swarm));
    memset(&local_state.story_rift, 0, sizeof(local_state.story_rift));
}

/* Humanness Phase 2, real correction (docs/HUMANNESS_NORTHSTAR.md): found live that
   packages/simulation/story_ai.c's own AIController/story_ai_tick system -- the one this
   Phase 2 pass originally wired humanness into -- is NOT the code path that actually runs in a
   real playthrough. story_swarm_tick below is the real, live enemy AI for MODE_STORY (called
   from the real per-tick update path, ~line 1856). g_story_swarm_humanness/g_story_swarm_
   overshoot are a real, index-parallel side array (StoryEnemy itself lives in
   packages/common/protocol.h, the shared wire-protocol header -- keeping HumannessState out of
   it avoids giving `common` a real dependency on `simulation`, the wrong direction for this
   repo's own existing layering, story_ai.h already depends on protocol.h, not the reverse). */
static HumannessState g_story_swarm_humanness[STORY_MAX_SWARM_ENEMIES];
static int g_story_swarm_overshoot[STORY_MAX_SWARM_ENEMIES];

static void story_enemy_setup_stats(StoryEnemy *enemy, int type) {
    enemy->type = type;
    enemy->active = 1;
    enemy->dying = 0;
    enemy->death_ms = 0;
    enemy->hurt_flash_until_ms = 0;
    if (type == STORY_ENEMY_RIFT_HOUND) {
        enemy->radius = 16.0f; enemy->height = 30.0f; enemy->max_health = 120.0f;
        enemy->speed = 1.55f; enemy->attack_radius = 34.0f; enemy->damage = 8;
    } else if (type == STORY_ENEMY_SHAMBLER_TROOPER) {
        enemy->radius = 19.0f; enemy->height = 40.0f; enemy->max_health = 180.0f;
        enemy->speed = 1.2f; enemy->attack_radius = 36.0f; enemy->damage = 11;
    } else {
        enemy->radius = 25.0f; enemy->height = 54.0f; enemy->max_health = 320.0f;
        enemy->speed = 0.9f; enemy->attack_radius = 42.0f; enemy->damage = 18;
    }
    enemy->health = enemy->max_health;
}

static int story_spawn_enemy(int type, float x, float y, float z, unsigned int now_ms) {
    for (int i = 0; i < STORY_MAX_SWARM_ENEMIES; i++) {
        StoryEnemy *enemy = &local_state.story_swarm[i];
        if (enemy->active) continue;
        memset(enemy, 0, sizeof(*enemy));
        story_enemy_setup_stats(enemy, type);
        enemy->x = x; enemy->z = z;
        float gy = voxworld_height_at(x, z);
        if (gy < 0.0f) gy = y;
        enemy->y = gy;
        enemy->yaw = 0.0f;
        enemy->spawn_ms = now_ms;
        enemy->last_attack_ms = now_ms;
        humanness_state_init(&g_story_swarm_humanness[i], now_ms); /* Humanness Phase 2 */
        g_story_swarm_overshoot[i] = 0;
        return 1;
    }
    return 0;
}

static int story_enemy_count_alive(void) {
    int alive = 0;
    for (int i = 0; i < STORY_MAX_SWARM_ENEMIES; i++) {
        if (local_state.story_swarm[i].active) alive++;
    }
    return alive;
}

static void story_begin_rift_opening(unsigned int now_ms, float boss_x, float boss_y, float boss_z) {
    StoryBossState *boss = &local_state.story_boss;
    boss->active = 0;
    boss->defeated = 1;
    boss->health = 0.0f;
    local_state.story_phase = STORY_PHASE_RIFT_OPENING;
    local_state.story_phase_start_ms = now_ms;
    story_clear_swarm();
    StoryRiftState *rift = &local_state.story_rift;
    rift->active = 1;
    rift->x = boss_x;
    rift->z = boss_z + 76.0f;
    rift->y = voxworld_height_at(rift->x, rift->z) + 18.0f;
    rift->yaw = 180.0f;
    rift->radius = 18.0f;
    rift->opened_ms = now_ms;
    rift->next_spew_ms = now_ms + STORY_RIFT_OPEN_DURATION_MS;
    rift->last_spew_ms = now_ms;
    rift->spew_count = 0;
    rift->wave_spawned = 0;
    rift->pulse_seed = (unsigned int)(fabsf(boss_x) * 31.0f + fabsf(boss_z) * 17.0f) + now_ms;
    printf("[STORY] boss defeated; rift opening\n");
    (void)boss_y;
}

static int story_target_is_in_cone(const PlayerState *hero, float target_x, float target_y, float target_z, float max_dist, float cone_dot) {
    float to_x = target_x - hero->x;
    float to_y = target_y - (hero->y + EYE_HEIGHT);
    float to_z = target_z - hero->z;
    float dist = sqrtf(to_x * to_x + to_y * to_y + to_z * to_z);
    if (dist <= 0.001f || dist > max_dist) return 0;
    float r = -hero->yaw * 0.0174533f;
    float rp = hero->pitch * 0.0174533f;
    float fx = sinf(r) * cosf(rp);
    float fy = sinf(rp);
    float fz = -cosf(r) * cosf(rp);
    float inv = 1.0f / dist;
    float dot = fx * (to_x * inv) + fy * (to_y * inv) + fz * (to_z * inv);
    return dot >= cone_dot;
}

static void story_swarm_apply_player_hit(PlayerState *hero, unsigned int now_ms) {
    if (local_state.story_phase != STORY_PHASE_SWARM) return;
    int weapon = hero->current_weapon;
    float max_dist = 420.0f;
    float cone_dot = 0.9f;
    if (weapon == WPN_SNIPER) cone_dot = 0.86f;
    else if (weapon == WPN_SHOTGUN) cone_dot = 0.94f;
    else if (weapon == WPN_KNIFE || weapon == WPN_KATANA || weapon == WPN_HAMMER) { max_dist = 26.0f; cone_dot = 0.70f; }
    StoryEnemy *best = NULL;
    float best_dist = 100000.0f;
    for (int i = 0; i < STORY_MAX_SWARM_ENEMIES; i++) {
        StoryEnemy *enemy = &local_state.story_swarm[i];
        if (!enemy->active || enemy->dying) continue;
        float ty = enemy->y + enemy->height * 0.55f;
        if (!story_target_is_in_cone(hero, enemy->x, ty, enemy->z, max_dist, cone_dot)) continue;
        float dx = enemy->x - hero->x;
        float dz = enemy->z - hero->z;
        float d = dx * dx + dz * dz;
        if (d < best_dist) { best_dist = d; best = enemy; }
    }
    if (!best) return;
    float dmg = story_boss_weapon_damage(weapon);
    best->health -= dmg;
    best->hurt_flash_until_ms = now_ms + 110;
    if (best->health <= 0.0f) {
        best->health = 0.0f;
        best->dying = 1;
        best->death_ms = now_ms;
        best->active = 0;
        hero->hit_feedback = 25;
    } else {
        hero->hit_feedback = 10;
    }
}

static void story_boss_apply_player_hit(PlayerState *hero, unsigned int now_ms) {
    StoryBossState *boss = &local_state.story_boss;
    if ((local_state.game_mode != MODE_STORY && local_state.game_mode != MODE_STORY_CAVE) ||
        local_state.story_phase != STORY_PHASE_PLAYING) return;
    if (!boss->active || boss->defeated || hero->state == STATE_DEAD) return;
    /* CAVE-001: the archive source cannot be destroyed — it predates the weapon */
    if (boss->indestructible) { hero->hit_feedback = 2; return; }
    int weapon = hero->current_weapon;
    float max_dist = 560.0f;
    float cone_dot = 0.93f;
    if (weapon == WPN_SNIPER) cone_dot = 0.88f;
    else if (weapon == WPN_SHOTGUN) cone_dot = 0.95f;
    else if (weapon == WPN_KNIFE || weapon == WPN_KATANA || weapon == WPN_HAMMER) {
        max_dist = 24.0f;
        cone_dot = 0.72f;
    }
    if (!story_target_is_in_cone(hero, boss->x, boss->y + 36.0f, boss->z, max_dist, cone_dot)) return;
    float dmg = story_boss_weapon_damage(weapon);
    /* question-state: boss is partially outside the archive — takes 10% damage */
    if (boss->question_state == 1) dmg *= 0.10f;
    boss->health -= dmg;
    if (boss->health < 0.0f) boss->health = 0.0f;
    boss->hurt_flash_until_ms = now_ms + 130;
    static unsigned int next_damage_log_ms = 0;
    if (now_ms >= next_damage_log_ms) {
        printf("[STORY] boss damaged %.1f hp=%.1f/%.1f\n", dmg, boss->health, boss->max_health);
        next_damage_log_ms = now_ms + 350;
    }
    if (boss->health <= 0.0f) {
        story_begin_rift_opening(now_ms, boss->x, boss->y, boss->z);
    }
}

static void story_boss_tick(PlayerState *hero, unsigned int now_ms) {
    StoryBossState *boss = &local_state.story_boss;
    if ((local_state.game_mode != MODE_STORY && local_state.game_mode != MODE_STORY_CAVE) ||
        local_state.story_phase != STORY_PHASE_PLAYING) return;
    if (!boss->active || boss->defeated || hero->state == STATE_DEAD) return;
    unsigned int cooldown = STORY_BOSS_ATTACK_MIN_MS + (unsigned int)(((boss->x + boss->z) < 0.0f ? -boss->z : boss->z));
    cooldown = STORY_BOSS_ATTACK_MIN_MS + (cooldown % (STORY_BOSS_ATTACK_MAX_MS - STORY_BOSS_ATTACK_MIN_MS + 1U));
    if (now_ms - boss->last_attack_ms < cooldown) return;
    boss->last_attack_ms = now_ms;
    boss->hurt_flash_until_ms = now_ms + 180;
    float dx = hero->x - boss->x;
    float dz = hero->z - boss->z;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist <= STORY_BOSS_ATTACK_RADIUS) {
        int damage = 26;
        if (hero->shield > 0) {
            if (hero->shield >= damage) { hero->shield -= damage; damage = 0; }
            else { damage -= hero->shield; hero->shield = 0; }
        }
        shield_regen_note_damage(hero, now_ms);   /* after the absorb: this is the new baseline */
        hero->health -= damage;
        if (hero->health <= 0) {
            hero->health = 0;
            phys_enter_death_state(NULL, hero, now_ms, mode_respawn_delay_ms(local_state.game_mode), 0.0f, 0.0f);
            local_state.story_phase = STORY_PHASE_FAILED;
            local_state.story_phase_start_ms = now_ms;
            local_state.match_over = 1;
        }
    }
}

/* ── Mechanism Reader — TYLER archive frequency reader ─────────────────
 *
 * Tyler's archive mechanism measures Goetia Hz at sites.  In story mode:
 *   - Baseline: Stolas 7.83 Hz with slow oscillation
 *   - Boss active: frequency climbs toward 14–18 Hz (LIMINAL/FAREWELL)
 *   - Enemies nearby: +0.3 Hz per active enemy
 *   - Question-state: collapses toward 0 (ZERO_TAXONOMY — mechanism finds
 *     its own source and cannot classify itself)
 *   - After question resolved: snaps back to Stolas baseline
 *
 * The "archive_pressure" field maps 0..1: how intensely the site is being
 * observed.  At 1.0 the site is fully in the archive; at 0 it is invisible.
 */

#define STOLAS_BASE_HZ               7.83f
#define QUESTION_STATE_HP_THRESHOLD  0.33f  /* trigger question-state at 33% */
#define QUESTION_OBS_RADIUS          32.0f  /* player must get this close to resolve */
#define QUESTION_MIN_ACTIVE_MS       4000U  /* can't resolve instantly */
#define CAVE_ENDURE_DURATION_MS      90000U /* CAVE-001: endure 90s — cannot close, only survive */

static float mechanism_derive_hz(unsigned int now_ms) {
    const StoryBossState *boss = &local_state.story_boss;
    const StoryRiftState *rift = &local_state.story_rift;
    PlayerState *hero = &local_state.players[0];

    /* base oscillation around Stolas 7.83 */
    float t = (float)now_ms * 0.0006f;
    float hz = STOLAS_BASE_HZ + sinf(t * 0.71f) * 0.38f + sinf(t * 1.3f) * 0.19f;

    if (boss->active && !boss->defeated) {
        /* boss proximity spike */
        float dx = hero->x - boss->x, dz = hero->z - boss->z;
        float dist = sqrtf(dx*dx + dz*dz);
        float prox = (dist < 400.0f) ? (1.0f - dist / 400.0f) : 0.0f;
        float boss_pct = (boss->max_health > 0.0f) ? (boss->health / boss->max_health) : 0.0f;
        float intensity = prox * (1.0f + (1.0f - boss_pct) * 6.0f);
        hz += intensity * 7.5f;
    } else if (rift->active) {
        /* rift open: high-frequency farewell reading */
        hz += 10.0f + sinf(t * 2.1f) * 2.0f;
    }

    /* enemy presence: +0.3 Hz each */
    for (int i = 0; i < STORY_MAX_SWARM_ENEMIES; i++) {
        if (local_state.story_swarm[i].active) hz += 0.3f;
    }

    return hz;
}

static SiteClass mechanism_classify(float hz, int question_state, int zero_reading) {
    if (zero_reading || question_state == 1) return SITE_CLASS_ZERO_TAXONOMY;
    if (hz < 2.0f)  return SITE_CLASS_ZERO_TAXONOMY;
    if (hz < 6.0f)  return SITE_CLASS_PASSAGE;
    if (hz < 8.5f)  return SITE_CLASS_WITNESS;
    if (hz < 12.0f) return SITE_CLASS_DWELLING;
    if (hz < 18.0f) return SITE_CLASS_LIMINAL;
    return SITE_CLASS_FAREWELL;
}

static void mechanism_tick(unsigned int now_ms) {
    MechanismReading *m = &local_state.mechanism;
    int phase = local_state.story_phase;
    if (phase == STORY_PHASE_CUTSCENE || phase == STORY_PHASE_OUTRO) return;

    /* CAVE-001: mechanism always at zero — it cannot read its own source.
     * Stolas 7.83 IS the cave's frequency; the mechanism recognizes itself
     * and returns nothing.  No classification is possible. */
    if (local_state.game_mode == MODE_STORY_CAVE) {
        if (now_ms - m->last_tick_ms < 32U) return;
        m->last_tick_ms = now_ms;
        m->zero_reading = 1;
        m->question_state = 0;
        m->site_class = SITE_CLASS_ZERO_TAXONOMY;
        /* hz oscillates near Stolas but collapses to 0 — the source reading */
        float t = (float)now_ms * 0.0004f;
        m->signal_hz = STOLAS_BASE_HZ * (0.04f + 0.03f * sinf(t * 0.3f));
        m->archive_pressure = 0.02f + 0.015f * sinf(t * 0.7f + 1.2f);
        return;
    }

    /* tick at ~30Hz max */
    if (now_ms - m->last_tick_ms < 32U) return;
    m->last_tick_ms = now_ms;

    const StoryBossState *boss = &local_state.story_boss;

    /* question-state active → mechanism collapses toward zero */
    if (boss->question_state == 1) {
        m->question_state = 1;
        /* fade out toward 0 over 2 seconds */
        float age_s = (float)(now_ms - boss->question_entered_ms) * 0.001f;
        float fade = 1.0f - age_s * 0.5f;
        if (fade < 0.0f) fade = 0.0f;
        m->signal_hz = STOLAS_BASE_HZ * fade * (0.8f + sinf((float)now_ms * 0.007f) * 0.2f);
        m->zero_reading = (fade < 0.15f) ? 1 : 0;
        m->archive_pressure = fade * 0.25f;
    } else if (boss->question_state == 2) {
        /* resolved: snap back to Stolas baseline with a ping */
        m->question_state = 0;
        m->zero_reading = 0;
        float age_s = (float)(now_ms - boss->question_resolved_ms) * 0.001f;
        float recovery = age_s * 2.0f;
        if (recovery > 1.0f) recovery = 1.0f;
        m->signal_hz = STOLAS_BASE_HZ * recovery + mechanism_derive_hz(now_ms) * recovery;
        m->archive_pressure = recovery;
    } else {
        m->question_state = 0;
        m->zero_reading = 0;
        m->signal_hz = mechanism_derive_hz(now_ms);
        /* archive_pressure: 0 at idle, spikes near boss */
        const StoryBossState *b = &local_state.story_boss;
        if (b->active) {
            float boss_pct = (b->max_health > 0.0f) ? (b->health / b->max_health) : 0.0f;
            m->archive_pressure = 0.3f + (1.0f - boss_pct) * 0.7f;
        } else if (local_state.story_rift.active) {
            m->archive_pressure = 1.0f;
        } else {
            m->archive_pressure = 0.08f + sinf((float)now_ms * 0.0004f) * 0.06f;
        }
    }
    m->site_class = mechanism_classify(m->signal_hz, m->question_state, m->zero_reading);
}

/* question-state: triggered at 33% boss health; resolved by approaching observation point */
static void story_boss_question_state_tick(PlayerState *hero, unsigned int now_ms) {
    StoryBossState *boss = &local_state.story_boss;
    if (!boss->active || boss->defeated) return;
    if (local_state.story_phase != STORY_PHASE_PLAYING) return;

    float hp_pct = (boss->max_health > 0.0f) ? (boss->health / boss->max_health) : 1.0f;

    /* enter question-state at 33% */
    if (boss->question_state == 0 && hp_pct <= QUESTION_STATE_HP_THRESHOLD) {
        boss->question_state = 1;
        boss->question_entered_ms = now_ms;
        /* observation point: 60 units in front of boss, toward rift */
        boss->observation_x = boss->x;
        boss->observation_z = boss->z + 60.0f;
        printf("[STORY] boss question-state entered — player must file observation\n");
    }

    /* check resolution: player reaches observation point */
    if (boss->question_state == 1 &&
        now_ms - boss->question_entered_ms >= QUESTION_MIN_ACTIVE_MS) {
        float dx = hero->x - boss->observation_x;
        float dz = hero->z - boss->observation_z;
        float dist = sqrtf(dx*dx + dz*dz);
        if (dist <= QUESTION_OBS_RADIUS) {
            boss->question_state = 2;
            boss->question_resolved_ms = now_ms;
            printf("[STORY] question-state RESOLVED — boss fully vulnerable\n");
        }
    }
}

/* CAVE-001 endurance: player cannot close this breach — only endure it.
 * When cave_endure_until_ms expires, trigger the outro cutscene.
 * The cave does not close. The form stays open. */
static void story_cave_endure_tick(unsigned int now_ms) {
    if (local_state.game_mode != MODE_STORY_CAVE) return;
    if (local_state.story_phase != STORY_PHASE_PLAYING) return;
    if (local_state.cave_endure_until_ms == 0) {
        local_state.cave_endure_until_ms = now_ms + CAVE_ENDURE_DURATION_MS;
        printf("[CAVE] endurance started — %u ms\n", CAVE_ENDURE_DURATION_MS);
    }
    if (now_ms >= local_state.cave_endure_until_ms) {
        local_state.story_phase          = STORY_PHASE_OUTRO;
        local_state.story_phase_start_ms = now_ms;
        g_story_outro_requested          = 1;
        printf("[CAVE] endurance complete — entering outro\n");
    }
}

static void story_swarm_spawn_wave(unsigned int now_ms) {
    StoryRiftState *rift = &local_state.story_rift;
    if (!rift->active || rift->wave_spawned) return;
    const int types[3] = { STORY_ENEMY_RIFT_HOUND, STORY_ENEMY_SHAMBLER_TROOPER, STORY_ENEMY_GORE_BRUTE };
    for (int i = 0; i < 3; i++) {
        float a = (float)i * 2.09439f + (float)(rift->pulse_seed % 360) * 0.0174533f;
        float d = rift->radius + 22.0f + (float)(i * 8);
        float sx = rift->x + cosf(a) * d;
        float sz = rift->z + sinf(a) * d;
        story_spawn_enemy(types[i], sx, rift->y, sz, now_ms);
        rift->last_spew_ms = now_ms;
        rift->spew_count++;
    }
    rift->wave_spawned = 1;
    printf("[STORY] swarm wave spawned (hound+trooper+brute)\n");
}

static void story_swarm_tick(PlayerState *hero, unsigned int now_ms) {
    if (local_state.game_mode != MODE_STORY) return;
    if (local_state.story_phase == STORY_PHASE_RIFT_OPENING) {
        StoryRiftState *rift = &local_state.story_rift;
        if (rift->active) {
            float t = (float)(now_ms - rift->opened_ms) / (float)STORY_RIFT_OPEN_DURATION_MS;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            rift->radius = 18.0f + t * 74.0f;
        }
        if (now_ms - local_state.story_phase_start_ms >= STORY_RIFT_OPEN_DURATION_MS) {
            local_state.story_phase = STORY_PHASE_SWARM;
            local_state.story_phase_start_ms = now_ms;
            story_swarm_spawn_wave(now_ms);
        }
        return;
    }
    if (local_state.story_phase != STORY_PHASE_SWARM) return;
    for (int i = 0; i < STORY_MAX_SWARM_ENEMIES; i++) {
        StoryEnemy *enemy = &local_state.story_swarm[i];
        if (!enemy->active) continue;
        float dx = hero->x - enemy->x;
        float dz = hero->z - enemy->z;
        float dist = sqrtf(dx * dx + dz * dz);
        humanness_tick_mood(&g_story_swarm_humanness[i], now_ms); /* Humanness Phase 2 */
        if (dist > 0.001f) {
            float inv = 1.0f / dist;
            enemy->vx = dx * inv * enemy->speed;
            enemy->vz = dz * inv * enemy->speed;
            enemy->x += enemy->vx;
            enemy->z += enemy->vz;
            /* Humanness Phase 2: real, mood-scaled turn speed + genuine occasional overshoot
               instead of an instant yaw snap -- the live enemy previously turned to face the
               player with zero smoothing at all, a real gap this fixes. */
            float target_yaw = atan2f(dx, dz) * (180.0f / 3.14159f);
            humanness_smooth_turn_step(&enemy->yaw, target_yaw, 300.0f, 1.0f / 60.0f,
                                        &g_story_swarm_humanness[i], &g_story_swarm_overshoot[i]);
        }
        enemy->y = voxworld_height_at(enemy->x, enemy->z);
        /* Humanness Phase 2: the fixed 850ms attack cooldown now gets real jitter instead of
           firing on a metronome. */
        if (dist <= enemy->attack_radius &&
            now_ms - enemy->last_attack_ms >= humanness_reaction_delay_ms(&g_story_swarm_humanness[i], 850U)) {
            enemy->last_attack_ms = now_ms;
            int damage = enemy->damage;
            if (hero->shield > 0) {
                if (hero->shield >= damage) { hero->shield -= damage; damage = 0; }
                else { damage -= hero->shield; hero->shield = 0; }
            }
            shield_regen_note_damage(hero, now_ms);   /* after the absorb: this is the new baseline */
            hero->health -= damage;
            if (hero->health <= 0) {
                hero->health = 0;
                phys_enter_death_state(NULL, hero, now_ms, mode_respawn_delay_ms(local_state.game_mode), 0.0f, 0.0f);
                local_state.story_phase = STORY_PHASE_FAILED;
                local_state.story_phase_start_ms = now_ms;
                local_state.match_over = 1;
                return;
            }
        }
    }
    if (story_enemy_count_alive() == 0) {
        local_state.story_phase = STORY_PHASE_AFTER_SWARM;
        local_state.story_phase_start_ms = now_ms;
        local_state.story_rift.active = 0;
        printf("[STORY] swarm cleared; story continued\n");
    }
}

// --- BOT AI ---
// commander_posture_multiplier -- S459-35, founder real-time: "WE NEED THE FULL FRACTAL COMMANDER
// STUFF FOR SHANKPIT" / "THERE WONT ALWAYS BE TEAMS BUT WE WILL BE TRAINING TEAMS SOLDIER
// COMMANDER FRACTAL HEIRARCHY." Checked directly before building anything: the REAL, currently-
// built "fractal commander" anywhere in this monorepo is NOT a multi-level RL hierarchy (commander
// -> commander-soldiers -> soldiers) -- REDGARDEN's own NORTHSTAR.md §26.3 states plainly "the
// full hierarchical-RL version above stays unbuilt -- it needs a restructured, learned training
// loop." What IS real and live there is `commander_posture_multiplier()`: one flat, rule-based
// (not learned) team-wide posture scalar derived from the live resource race, applied to
// individual bot patience/aggression. BRAWLPIT's own `commander_posture()` (packages/common/
// commander.h) ports the SAME real pattern for a no-team 1v1 context. This is that same real
// pattern's third port, for SHANKPIT's own real teams (MODE_TDMO, TDMB_BLUE_TEAM/TDMB_RED_TEAM) --
// the honest v0: a team meaningfully ahead on score plays PATIENT (protects the lead, matches
// REDGARDEN's own real MOBA-precedent framing); a team meaningfully behind plays AGGRESSIVE
// (can't afford to wait passively while falling further behind). The full learned multi-level
// hierarchy stays real, named, future work -- not attempted here, matching REDGARDEN's own
// honest status for the exact same idea.
#define COMMANDER_POSTURE_NEUTRAL    0
#define COMMANDER_POSTURE_AGGRESSIVE 1
#define COMMANDER_POSTURE_PATIENT    2
#define COMMANDER_SCORE_LEAD_THRESHOLD 3 /* real, tunable -- kills/captures of daylight before a team's own posture shifts */

static int commander_posture_multiplier(int team_id) {
    if (!team_id_is_valid(team_id)) return COMMANDER_POSTURE_NEUTRAL;
    int enemy = (team_id == TDMB_BLUE_TEAM) ? TDMB_RED_TEAM : TDMB_BLUE_TEAM;
    int lead = local_state.team_scores[team_id] - local_state.team_scores[enemy];
    if (lead >= COMMANDER_SCORE_LEAD_THRESHOLD) return COMMANDER_POSTURE_PATIENT;
    if (lead <= -COMMANDER_SCORE_LEAD_THRESHOLD) return COMMANDER_POSTURE_AGGRESSIVE;
    return COMMANDER_POSTURE_NEUTRAL;
}

void bot_think(int bot_idx, PlayerState *players, float dt, float *out_fwd, float *out_yaw, int *out_buttons) {
    PlayerState *me = &players[bot_idx];
    if (me->state == STATE_DEAD || local_state.match_over) { *out_buttons = 0; return; }
    if (local_state.game_mode == MODE_STORY) { *out_buttons = 0; *out_fwd = 0.0f; *out_yaw = me->yaw; return; }
    if (local_state.game_mode == MODE_CTFB && local_state.ctf.active && team_id_is_valid(me->team_id)) {
        CtfBotObservation obs;
        build_ctf_bot_observation(bot_idx, &obs);
        (void)obs;
        int intent = select_ctf_bot_intent(me);
        me->ctf_bot_intent = intent;
        int my_team = me->team_id;
        int enemy = ctf_enemy_team(my_team);
        float tx = 0.0f, tz = 0.0f;
        if (intent == CTF_BOT_INTENT_RETURN_HOME) {
            float cy, cr;
            get_ctf_capture_zone(me->scene_id, my_team, &tx, &cy, &tz, &cr);
        } else if (intent == CTF_BOT_INTENT_CHASE_CARRIER && local_state.ctf.flags[my_team].carrier_id >= 0) {
            PlayerState *carrier = &players[local_state.ctf.flags[my_team].carrier_id];
            tx = carrier->x; tz = carrier->z;
        } else if (intent == CTF_BOT_INTENT_RECOVER_FLAG) {
            tx = local_state.ctf.flags[my_team].x;
            tz = local_state.ctf.flags[my_team].z;
        } else if (intent == CTF_BOT_INTENT_ESCORT && local_state.ctf.flags[enemy].carrier_id >= 0) {
            PlayerState *carrier = &players[local_state.ctf.flags[enemy].carrier_id];
            tx = carrier->x; tz = carrier->z;
        } else {
            tx = local_state.ctf.flags[enemy].x;
            tz = local_state.ctf.flags[enemy].z;
        }
        float dx = tx - me->x;
        float dz = tz - me->z;
        float target_yaw = atan2f(dx, dz) * (180.0f / 3.14159f);
        float diff = angle_diff(target_yaw, *out_yaw);
        if (diff > 8.0f) diff = 8.0f;
        if (diff < -8.0f) diff = -8.0f;
        *out_yaw += diff;
        *out_fwd = 0.9f;
        float dist_sq = dx*dx + dz*dz;
        if (dist_sq < (CTFB_USE_RADIUS * CTFB_USE_RADIUS)) *out_buttons |= BTN_USE;
    }

    int team_mode = (local_state.game_mode == MODE_TDM || local_state.game_mode == MODE_CTF || local_state.game_mode == MODE_TDMB || local_state.game_mode == MODE_TDMO || local_state.game_mode == MODE_CTFB);
    int target_idx = -1;
    float min_dist = 9999.0f;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (i == bot_idx) continue;
        if (!players[i].active) continue;
        if (players[i].state == STATE_DEAD) continue;
        if (players[i].scene_id != me->scene_id) continue;
        if (team_mode && players[i].team_id == me->team_id) continue;
        
        float dx = players[i].x - me->x;
        float dz = players[i].z - me->z;
        float dist = sqrtf(dx*dx + dz*dz);
        
        if (i == 0 || dist < min_dist) { 
            if (i == 0 && (!team_mode || players[0].team_id != me->team_id)) dist *= 0.5f;
            if (dist < min_dist) { min_dist = dist; target_idx = i; }
        }
    }

    if (target_idx != -1) {
        PlayerState *t = &players[target_idx];
        float dx = t->x - me->x;
        float dz = t->z - me->z;
        float target_yaw = atan2f(dx, dz) * (180.0f / 3.14159f);

        float turn_speed = ((me->brain.w_turret > 1.0f) ? me->brain.w_turret : 10.0f) * (dt * 60.0f);
        float diff = angle_diff(target_yaw, *out_yaw);
        if (diff > turn_speed) diff = turn_speed;
        if (diff < -turn_speed) diff = -turn_speed;
        *out_yaw += diff;

        *out_buttons |= BTN_ATTACK;

        /* Health-aware positioning: retreat aggressively when hp < 30% */
        float health_frac = (float)me->health / 100.0f;
        /* commander_posture_multiplier (S459-35): a team meaningfully ahead plays more patient
           (retreats at a higher health threshold, holds off engaging until closer), a team
           meaningfully behind plays more aggressive (retreats later, engages from further out) --
           same real, tunable shape REDGARDEN's own commander_posture_multiplier() applies to its
           own ARENA_BOT_DAMAGED_TOWER_PATIENCE_BONUS. team_mode gates it the same way the rest of
           this function's own team-vs-FFA branching already does -- MODE_QUEUE (no teams) always
           reads COMMANDER_POSTURE_NEUTRAL since team_id_is_valid is false outside a team mode. */
        int posture = team_mode ? commander_posture_multiplier(me->team_id) : COMMANDER_POSTURE_NEUTRAL;
        float retreat_threshold = (posture == COMMANDER_POSTURE_PATIENT) ? 0.45f
                                 : (posture == COMMANDER_POSTURE_AGGRESSIVE) ? 0.18f
                                 : 0.3f;
        float engage_range = (posture == COMMANDER_POSTURE_AGGRESSIVE) ? 22.0f
                            : (posture == COMMANDER_POSTURE_PATIENT) ? 10.0f
                            : 15.0f;
        if (health_frac < retreat_threshold) {
            *out_fwd = -me->brain.w_aggro * me->brain.w_retreat;
        } else if (min_dist > engage_range) {
            *out_fwd = me->brain.w_aggro;
        } else if (min_dist < 5.0f) {
            *out_fwd = -me->brain.w_aggro;
        } else {
            *out_fwd = 0.2f;
        }

        /* w_repel: evasive strafe burst when taking fire */
        *out_yaw += me->brain.w_strafe * (600.0f * dt);
        if (me->hit_feedback > 0)
            *out_yaw += me->brain.w_repel * (300.0f * dt);
        if (local_state.game_mode == MODE_HEADED_BOT) {
            float pf = headed_policy_predict(bot_idx, headed_policy[bot_idx].mu_fwd, headed_policy[bot_idx].var_fwd, 0.65f);
            float ps = headed_policy_predict(bot_idx, headed_policy[bot_idx].mu_strafe, headed_policy[bot_idx].var_strafe, 0.65f);
            float py = headed_policy_predict(bot_idx, headed_policy[bot_idx].mu_yaw_delta, headed_policy[bot_idx].var_yaw_delta, 0.8f);
            if (pf > 1.0f) pf = 1.0f;
            if (pf < -1.0f) pf = -1.0f;
            if (ps > 1.0f) ps = 1.0f;
            if (ps < -1.0f) ps = -1.0f;
            *out_fwd = 0.35f * (*out_fwd) + 0.65f * pf;
            me->vx += ps * (2.4f * dt);
            *out_yaw += py;
            headed_policy_learn(bot_idx, *out_fwd, ps, py);
        }
        if (me->on_ground && (rand()%1000 < (me->brain.w_jump * 1000.0f))) *out_buttons |= BTN_JUMP;
        if (me->on_ground && (rand()%1000 < (me->brain.w_slide * 1000.0f))) *out_buttons |= BTN_CROUCH;
        if (me->ammo[me->current_weapon] <= 0) *out_buttons |= BTN_RELOAD;
    } else {
        *out_yaw += 120.0f * dt;
        *out_fwd = 0.5f;
    }

    /* Per-tick shaping for training modes: survival + engagement density. */
    int training_mode = (local_state.game_mode == MODE_EVOLUTION  ||
                         local_state.game_mode == MODE_TDMB        ||
                         local_state.game_mode == MODE_CTFB        ||
                         local_state.game_mode == MODE_HEADED_BOT);
    if (training_mode) {
        me->accumulated_reward += 0.05f;                      /* alive = good */
        if (target_idx != -1 && min_dist < 25.0f)
            me->accumulated_reward += 0.1f;                   /* in combat = better */
    }
}

// --- UPDATE LOOP ---
void update_entity(PlayerState *p, float dt, void *server_context, unsigned int cmd_time) {
    if (!p->active) return;

    phys_set_scene(p->scene_id);

    /* Shield regen: the shield comes back four seconds after the last hit, then in one-second ticks
     * that ramp from 1 point to 10 (PARENA stdlib/shankpit/shield_regen_rules.prn). A pure function
     * of (shield at last hit, ms since), so ticking every frame cannot double-count and a dropped
     * frame costs nothing. cmd_time is this tick's real clock, the same one the damage sites use. */
    if (p->state == STATE_ALIVE) shield_regen_tick(p, cmd_time);

    /* a bow that was drawn when you got in, were stunned or fell is let down: it does not go off by itself, then or later */
    if ((p->bow_draw || p->bow_pulled) && (p->state == STATE_DEAD || p->in_vehicle || cmd_time < p->stunned_until_ms)) { p->bow_draw = p->bow_pulled = 0; p->sword.seen = 0; }

    if (p->state == STATE_DEAD) {
        p->in_shoot = 0;
        p->in_reload = 0;
        p->in_use = 0;
        p->in_jump = 0;
        p->in_ability = 0;
        apply_friction(p);
        p->vy -= GRAVITY_DROP;
        p->y += p->vy;
        resolve_collision(p);
        p->x += p->vx;
        p->z += p->vz;
        if (p->hit_feedback > 0) p->hit_feedback--;
        if (p->recoil_anim > 0.0f) p->recoil_anim -= 0.1f;
        if (p->recoil_anim < 0.0f) p->recoil_anim = 0.0f;
        return;
    }

    if (p->state == STATE_SPECTATOR) {
        /* Real, honest v0 free-fly (S536, TYLER VALHANNA's "wisp" -- packages/common/protocol.h's
         * own doc comment on STATE_SPECTATOR). No gravity, no collision -- p->vx/p->vz were
         * already set by this tick's own accelerate() call (same caller convention every other
         * state uses), so this branch's only real job is: integrate them with zero drag from a
         * wall that no longer exists for this player, and add vertical fly control. Deliberately
         * NOT pitch-driven (p->pitch is a real wire field but, checked directly, no UserCmd-apply
         * site anywhere in this codebase actually copies it in from the client -- a real, separate,
         * pre-existing gap, not something to silently fix as a side effect here): BTN_JUMP/
         * crouching give real, simple up/down control instead, the same convention a spectator/
         * noclip mode in most engines already uses. */
        p->x += p->vx;
        p->z += p->vz;
        /* #543 (founder: no friction, you keep flying after letting go of WASD): exponential drag
         * after integrating, so accelerate() still refills to full speed while a key is held
         * (top speed unchanged) but release eases to a stop in ~0.3s. Vertical eases toward its
         * target the same way instead of snapping. Snap-to-zero below a floor so it truly stops. */
        p->vx *= SPECTATOR_DRAG; p->vz *= SPECTATOR_DRAG;
        if (fabsf(p->vx) < 0.005f) p->vx = 0.0f;
        if (fabsf(p->vz) < 0.005f) p->vz = 0.0f;
        {
            float vy_target = p->in_jump ? FLY_SPEED : (p->crouching ? -FLY_SPEED : 0.0f);
            p->vy += (vy_target - p->vy) * SPECTATOR_VERT_EASE;
            if (fabsf(p->vy) < 0.005f && vy_target == 0.0f) p->vy = 0.0f;
            p->y += p->vy;
        }
        p->on_ground = 0;
        if (p->recoil_anim > 0.0f) p->recoil_anim -= 0.1f;
        if (p->recoil_anim < 0.0f) p->recoil_anim = 0.0f;
        return;
    }

    if (cmd_time < p->stunned_until_ms) {
        p->in_fwd = 0.0f;
        p->in_strafe = 0.0f;
        p->in_jump = 0;
        p->in_shoot = 0;
        p->in_reload = 0;
        p->in_use = 0;
        p->in_ability = 0;
        p->vx = 0.0f;
        p->vz = 0.0f;
    }

    /* on a board (bigo_skate.c): there is no getting behind anything, nor climbing, and it is no crouch-slide */
    p->rides = g_phys_board_hook && p->dash_timer <= 0 ? g_phys_board_hook(p, cmd_time) : 0;
    /* behind something, or on the way over it (cover.c) */
    int held = g_phys_cover_hook && p->dash_timer <= 0 && !p->rides ? g_phys_cover_hook(p, cmd_time) : 0;
    if (held == 2 || p->rides == PHYS_RIDES_AN_EDGE) {
        if (p->recoil_anim > 0) p->recoil_anim -= 0.1f;
        if (p->recoil_anim < 0) p->recoil_anim = 0;
        if (p->hit_feedback > 0) p->hit_feedback--;
        p->bow_pulled = 0;      /* your hands are on the wall: the string is let down */
        update_weapons(p, local_state.players, local_state.projectiles, 0, p->in_reload > 0, 0, 0, cmd_time, mode_respawn_delay_ms(local_state.game_mode));
        scene_safety_check(p);
        return;
    }

    if (p->swims < 2 && !p->rides) apply_friction(p);      /* (along the sea bed you swim: what your feet would do there held you to a crawl) */
    /* A crouch-slide on a hillside gains speed down its gradient (PARENA slide_rules.prn): the surface
       normal was read for friction above, and this is the same slope pulling the slide along. No-op on
       flat ground, standing up, in a vehicle, or in the air, so nothing else moves. */
    if (!p->rides) phys_slide_slope_tick(p);
    float g = (p->in_jump) ? GRAVITY_FLOAT : GRAVITY_DROP;
    /* Wall ride (phys_wall_ride_tick): airborne + crouch held against a wall magnets you to it and
       replaces this tick's gravity; every other state falls through to the original line. */
    int wall_riding = (p->dash_timer <= 0 && !held && !p->rides && p->state == STATE_ALIVE) ? phys_wall_ride_tick(p) : 0;
    p->swims = g_phys_water_hook && !p->in_vehicle && p->state == STATE_ALIVE ? g_phys_water_hook(p) : 0;
    if (p->dash_timer <= 0 && !wall_riding && p->swims < 2 && !p->rides) p->vy -= g; 
    p->y += p->vy;
    
    float was_y = p->y - p->vy;
    resolve_collision(p);
    if (g_phys_solid_push_hook && p->state == STATE_ALIVE && !p->in_vehicle) g_phys_solid_push_hook(p, was_y);
    if (p->dash_timer > 0) {
        float nx = 0.0f, ny = 0.0f, nz = 0.0f;
        float hit_x = 0.0f, hit_y = 0.0f, hit_z = 0.0f;
        float next_x = p->x + p->vx;
        float next_y = p->y;
        float next_z = p->z + p->vz;
        if (trace_map(p->x, p->y + 1.0f, p->z, next_x, next_y + 1.0f, next_z, &hit_x, &hit_y, &hit_z, &nx, &ny, &nz)) {
            p->x = hit_x;
            p->z = hit_z;
            p->dash_timer = 0;
            p->dash_vx = p->dash_vy = p->dash_vz = 0.0f;
            p->vx = 0.0f; p->vy = 0.0f; p->vz = 0.0f;
        } else {
            p->x = next_x;
            p->z = next_z;
        }
    } else {
        p->x += p->vx;
        p->z += p->vz;
    }

    if (p->recoil_anim > 0) p->recoil_anim -= 0.1f;
    if (p->recoil_anim < 0) p->recoil_anim = 0;
    if (p->hit_feedback > 0) p->hit_feedback--;

    phys_set_spray_hook(spray_heal_tick);   /* the spray can heals, in every mode, here and on the server */
    update_weapons(p, local_state.players, local_state.projectiles, p->in_shoot > 0, p->in_reload > 0, p->in_ability > 0, p->in_ability2 > 0, cmd_time, mode_respawn_delay_ms(local_state.game_mode));
    scene_safety_check(p);
}

static void apply_projectile_damage(PlayerState *owner, PlayerState *target, int damage, unsigned int now_ms, float hit_vx, float hit_vz) {
    if (!target->active || target->state == STATE_DEAD) return;
    int team_mode = (local_state.game_mode == MODE_TDM || local_state.game_mode == MODE_CTF || local_state.game_mode == MODE_TDMB || local_state.game_mode == MODE_TDMO || local_state.game_mode == MODE_CTFB);
    if (owner && team_mode && owner->team_id == target->team_id) return;
    if (target->shield > 0) {
        if (target->shield >= damage) { target->shield -= damage; damage = 0; }
        else { damage -= target->shield; target->shield = 0; }
    }
    shield_regen_note_damage(target, now_ms);   /* after the absorb: this is the new baseline */
    int damage_taken = damage;
    target->health -= damage;
    if (owner && damage_taken > 0) combat_text_note_damage((PlayerState *)owner, damage_taken, now_ms);
    /* Per-damage reward: accurate shooting is rewarded independent of kill. */
    if (owner && owner->is_bot && damage > 0)
        owner->accumulated_reward += (float)damage * 0.5f;
    if (target->health <= 0) {
        if (local_state.game_mode == MODE_CTFB) {
            int carried_flag_team_id = target->carried_flag_team_id;
            ctf_drop_flag_from_carrier(target->id, now_ms);
            if (owner && local_state.ctf.flags[target->team_id].carrier_id == target->id) ctf_add_reward(owner->id, 100.0f, "kill_enemy_carrier", NULL);
            if (carried_flag_team_id >= 0) ctf_add_reward(target->id, -100.0f, "died_with_flag", NULL);
        }
        /* phys_enter_death_state awards the kill reward (+150). No separate bonus here. */
        phys_enter_death_state(owner, target, now_ms, mode_respawn_delay_ms(local_state.game_mode), hit_vx, hit_vz);
        if (owner && owner->is_bot && local_state.game_mode == MODE_HEADED_BOT)
            headed_policy_reinforce(owner->id, 150.0f);
    }

    if (now_ms >= target->stun_immune_until_ms) {
        unsigned int stun_end = now_ms + 100;
        if (stun_end > target->stunned_until_ms) target->stunned_until_ms = stun_end;
        target->stun_immune_until_ms = now_ms + 250;
    }
}

/* AOE detonation for splash-radius projectiles (currently only WPN_MISSILE).
 * Point-damage weapons (hitscan storm-charge sniper shot) never set
 * splash_radius, so they never reach this path -- see update_projectiles(). */
static void explode_splash(float ex, float ey, float ez, unsigned char scene_id, int owner_id, int damage, float splash_radius, int weapon, unsigned int now_ms) {
    /* Destructible brick (packages/simulation/brick_world.h): a blast carves the map as well as
       hurting players. NULL unless a host installed the hooks, so every other build is unchanged.
       `weapon` is the projectile's own id, not a hardcoded WPN_MISSILE: PARENA's brick_rules.prn
       multiplies by weapon (missile x5, AR x2), so an AR grenade opens a hole where a rocket
       deletes the wall -- which is exactly the difference the two should have. */
    if (g_phys_map_blast_hook) g_phys_map_blast_hook((int)scene_id, ex, ey, ez, splash_radius, damage, weapon);
    /* Presentation hook (a client draws the fireball); NULL on the server and in tests. */
    if (g_fx_explosion_hook) g_fx_explosion_hook(ex, ey, ez, splash_radius, weapon);
    PlayerState *owner = NULL;
    if (owner_id >= 0 && owner_id < MAX_CLIENTS && local_state.players[owner_id].active) {
        owner = &local_state.players[owner_id];
    }
    for (int t = 0; t < MAX_CLIENTS; t++) {
        PlayerState *target = &local_state.players[t];
        if (!target->active || target->state == STATE_DEAD || target->body_scale < 0.0f) continue;   /* (the blast hook's own) */
        if (target->scene_id != scene_id) continue;
        float dx = target->x - ex;
        float dy = (target->y + EYE_HEIGHT) - ey;
        float dz = target->z - ez;
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist > splash_radius) continue;
        /* linear falloff: 100% damage at the epicenter, 40% at the rim */
        int splash_damage = (int)((float)damage * (1.0f - (dist / splash_radius) * 0.6f));
        if (splash_damage <= 0) continue;
        apply_projectile_damage(owner, target, splash_damage, now_ms, dx, dz);
    }
}

#define ARROW_STUCK -1      /* Projectile.bounces_left of an arrow that ended in a wall: the client leaves it there */
/* One tick of an arrow's flight. It goes nine units a tick, so what it meets is looked for all along the way, with the same bodies a
 * bullet meets (check_hit_location, or the host's own shape), the nearest first and none behind a wall. */
static void arrow_fly(Projectile *p, unsigned int now_ms) {
    p->vy -= p->gravity;
    float len = sqrtf(p->vx * p->vx + p->vy * p->vy + p->vz * p->vz), hx, hy, hz, nx, ny, nz, best = len;
    if (len < 0.001f) { p->active = 0; return; }
    float dx = p->vx / len, dy = p->vy / len, dz = p->vz / len;
    int wall = trace_map(p->x, p->y, p->z, p->x + p->vx, p->y + p->vy, p->z + p->vz, &hx, &hy, &hz, &nx, &ny, &nz), who = -1, part = 0;
    if (wall) best = sqrtf((hx - p->x) * (hx - p->x) + (hy - p->y) * (hy - p->y) + (hz - p->z) * (hz - p->z));
    PlayerState *owner = p->owner_id >= 0 && p->owner_id < MAX_CLIENTS && local_state.players[p->owner_id].active ? &local_state.players[p->owner_id] : NULL;
    const float o[3] = { p->x, p->y, p->z }, d[3] = { dx, dy, dz };
    float block = best;      /* a parked car: nobody is hit through it (the host finds the car there itself, and stops the arrow) */
    if (g_phys_solid_ray_hook) { const float step[3] = { p->vx, p->vy, p->vz }; float t = best / len, n[3]; if (g_phys_solid_ray_hook(o, step, &t, n) && t * len < best) block = t * len; }
    for (int t = 0; t < MAX_CLIENTS; t++) {
        PlayerState *q = &local_state.players[t];
        if (!q->active || q->state == STATE_DEAD || t == p->owner_id || q->scene_id != p->scene_id || (owner && phys_is_friendly(owner, q))) continue;
        float at = (q->x - p->x) * dx + (q->y + 3.0f - p->y) * dy + (q->z - p->z) * dz; int got;
        if (q->body_scale < 0.0f) { at = 0.0f; got = g_phys_body_ray_hook ? g_phys_body_ray_hook(q, p->x, p->y, p->z, dx, dy, dz, &at) : 0; }
        else got = at > 0.0f && at <= best ? check_hit_location(p->x, p->y, p->z, dx, dy, dz, q) : 0;
        if (got > 0 && at <= best && (at <= block || q->in_vehicle || q->body_scale < 0.0f)) { best = at; who = t; part = got; }
    }
    if (g_phys_arrow_hook && g_phys_arrow_hook((int)p->scene_id, o, d, best < block ? best : block, p->damage)) { if (owner) owner->hit_feedback = 10; p->active = 0; return; }
    if (who >= 0) {
        PlayerState *q = &local_state.players[who];
        int damage = part == 2 && q->shield <= 0 ? p->damage * bow_head_pct() / 100 : p->damage;
        p->x += dx * best; p->y += dy * best; p->z += dz * best; p->active = 0;
        if (!owner) { apply_projectile_damage(NULL, q, damage, now_ms, p->vx, p->vz); return; }
        owner->hit_feedback = damage > p->damage ? 20 : 10;
        if (g_phys_ward_hook) damage = g_phys_ward_hook(q, dx, dz, damage);
        if (g_phys_weapon_hit_hook && damage > 0) damage = g_phys_weapon_hit_hook(owner, q, WPN_BOW, damage, now_ms);
        katana_apply_damage(owner, q, damage, owner->hit_feedback, now_ms, mode_respawn_delay_ms(local_state.game_mode));
        combat_text_note_damage(owner, damage, now_ms);
        return;
    }
    if (wall) {      /* chests, trees, pumps, people of the host's own: whatever a shot finds between here and the wall */
        g_phys_arrow_damage = p->damage;
        if (g_phys_map_hitscan_hook) g_phys_map_hitscan_hook((int)p->scene_id, p->x, p->y, p->z, dx, dy, dz, WPN_BOW);
        g_phys_arrow_damage = 0;
        p->x = hx; p->y = hy; p->z = hz; p->bounces_left = ARROW_STUCK; p->active = 0;
        return;
    }
    p->x += p->vx; p->y += p->vy; p->z += p->vz;
    if (p->x > 4000 || p->x < -4000 || p->z > 4000 || p->z < -4000 || p->y < -100.0f) p->active = 0;
}

static void update_projectiles(unsigned int now_ms) {
    for (int i=0; i<MAX_PROJECTILES; i++) {
        Projectile *p = &local_state.projectiles[i];
        if (!p->active) continue;

        phys_set_scene(p->scene_id);
        if (p->weapon == WPN_BOW) { arrow_fly(p, now_ms); continue; }

        /* gravity -- the AR grenade's arc (Projectile.gravity, 0 for every other weapon so their
           shots stay dead straight exactly as before). Applied before the step so the tick's own
           trace_map segment bends with it; the map trace still stops it on the first surface. */
        if (p->gravity != 0.0f) p->vy -= p->gravity;

        float next_x = p->x + p->vx;
        float next_y = p->y + p->vy;
        float next_z = p->z + p->vz;

        float hit_x, hit_y, hit_z, nx, ny, nz;
        if (trace_map(p->x, p->y, p->z, next_x, next_y, next_z, &hit_x, &hit_y, &hit_z, &nx, &ny, &nz)) {
            if (p->bounces_left > 0) {
                reflect_vector(&p->vx, &p->vy, &p->vz, nx, ny, nz);
                p->x = hit_x; p->y = hit_y; p->z = hit_z;
                p->bounces_left--;
            } else {
                p->x = hit_x; p->y = hit_y; p->z = hit_z;
                if (p->splash_radius > 0.0f) {
                    /* hand the struck face's normal to the map-damage hook so a blast carves INTO the
                       wall rather than centring on its surface (reset right after: a proximity
                       detonation has no surface) */
                    g_phys_blast_normal[0] = nx; g_phys_blast_normal[1] = ny; g_phys_blast_normal[2] = nz;
                    explode_splash(p->x, p->y, p->z, p->scene_id, p->owner_id, p->damage, p->splash_radius, p->weapon, now_ms);
                    g_phys_blast_normal[0] = g_phys_blast_normal[1] = g_phys_blast_normal[2] = 0.0f;
                } else if (g_phys_map_surface_hook) {
                    /* a point-damage projectile (the storm-charged sniper round) striking the map */
                    g_phys_map_surface_hook((int)p->scene_id, hit_x, hit_y, hit_z, nx, ny, nz, p->damage, WPN_SNIPER);
                }
                p->active = 0;
            }
        } else {
            p->x = next_x; p->y = next_y; p->z = next_z;
        }

        if (p->active && p->splash_radius <= 0.0f) {
            for (int t = 0; t < MAX_CLIENTS; t++) {
                PlayerState *target = &local_state.players[t];
                if (!target->active || target->state == STATE_DEAD) continue;
                if (t == p->owner_id) continue;
                if (target->scene_id != p->scene_id) continue;
                float dx = target->x - p->x;
                float dy = (target->y + EYE_HEIGHT) - p->y;
                float dz = target->z - p->z;
                float dist_sq = dx * dx + dy * dy + dz * dz;
                if (dist_sq < 4.0f) {
                    PlayerState *owner = NULL;
                    if (p->owner_id >= 0 && p->owner_id < MAX_CLIENTS &&
                        local_state.players[p->owner_id].active) {
                        owner = &local_state.players[p->owner_id];
                    }
                    apply_projectile_damage(owner, target, p->damage, now_ms, p->vx, p->vz);
                    p->active = 0;
                    break;
                }
            }
        } else if (p->active) {
            /* splash weapons detonate on proximity, not just direct contact */
            for (int t = 0; t < MAX_CLIENTS; t++) {
                PlayerState *target = &local_state.players[t];
                if (!target->active || target->state == STATE_DEAD) continue;
                if (t == p->owner_id) continue;
                if (target->scene_id != p->scene_id) continue;
                float dx = target->x - p->x;
                float dy = (target->y + EYE_HEIGHT) - p->y;
                float dz = target->z - p->z;
                if (dx * dx + dy * dy + dz * dz < 4.0f) {
                    explode_splash(p->x, p->y, p->z, p->scene_id, p->owner_id, p->damage, p->splash_radius, p->weapon, now_ms);
                    p->active = 0;
                    break;
                }
            }
        }

        if (p->x > 4000 || p->x < -4000 || p->z > 4000 || p->z < -4000 || p->y > 2000 || p->y < -100.0f) p->active = 0;
    }
}

void local_update(float fwd, float str, float yaw, float pitch, int shoot, int weapon_req, int jump, int crouch, int reload, int ability, int ability2, int bike, void *server_context, unsigned int cmd_time) {
    PlayerState *p0 = &local_state.players[0];
    const float dt = SHANKPIT_NET_FIXED_DT;
    if (local_state.game_mode == MODE_STORY || local_state.game_mode == MODE_STORY_CAVE || local_state.game_mode == MODE_ZOMBIES || local_state.game_mode == MODE_SURVIVAL || local_state.game_mode == MODE_APOC) {
        /* EMILY/BACKLOG.md SECTION 536 follow-up ("server-authoritative day/night sync"): this IS
         * the authoritative tick for a local (non-networked) story match -- same real-time-to-sim-
         * minutes rate (DAY_NIGHT_MINUTES_PER_REAL_SEC) the old client-local render-loop tick used,
         * just moved into the real authoritative update path instead of the renderer. A stale
         * `last_ms` from a previous match (reset via local_init_match) produces at most one
         * clamped ~1-second-equivalent tick, same harmless-first-frame precedent the original
         * render-loop code already accepted. */
        static unsigned int dnc_last_ms = 0;
        static float dnc_accum_minutes = 0.0f; /* real, found-live bug (2026-09-25): a bare
            (int)(dt_sec * DAY_NIGHT_MINUTES_PER_REAL_SEC) truncates to 0 on every normal-
            framerate call (a single ~16ms frame is 0.016 real seconds, always < the 1.0 needed
            for even one whole minute at a 1:1 rate) -- this clock has likely never actually
            advanced in real gameplay via this exact mechanism. Fixed by carrying the fractional
            remainder forward instead of discarding it each call, same real fix applied to
            apps/lobby's own fallback tick and apps/server's own dedicated-server tick below. */
        float dnc_dt_sec = (dnc_last_ms == 0 || cmd_time < dnc_last_ms) ? 0.0f : (float)(cmd_time - dnc_last_ms) * 0.001f;
        if (dnc_dt_sec > 1.0f) dnc_dt_sec = 1.0f;
        dnc_last_ms = cmd_time;
        dnc_accum_minutes += dnc_dt_sec * DAY_NIGHT_MINUTES_PER_REAL_SEC;
        int dnc_minutes = (int)dnc_accum_minutes;
        if (dnc_minutes > 0) {
            day_night_clock_tick(&local_state.story_clock, dnc_minutes);
            dnc_accum_minutes -= (float)dnc_minutes;
        }

        if (local_state.story_phase == STORY_PHASE_CUTSCENE ||
            local_state.story_phase == STORY_PHASE_OUTRO) {
            /* Lock all player inputs during cutscene/outro */
            fwd = 0.0f; str = 0.0f; shoot = 0; jump = 0; crouch = 0; reload = 0; ability = 0;
            if (local_state.story_phase == STORY_PHASE_CUTSCENE) {
                /* Camera slowly faces boss position during intro cutscene */
                float dx = local_state.story_boss.x - p0->x;
                float dz = local_state.story_boss.z - p0->z;
                yaw   = atan2f(dx, dz) * (180.0f / 3.14159f);
                pitch = -5.0f;
            }
            /* Phase advance is driven by g_story_cutscene_done set by the
             * client renderer (main.c) after CutsceneState.done fires. */
            if (g_story_cutscene_done) {
                g_story_cutscene_done = 0;
                if (local_state.story_phase == STORY_PHASE_CUTSCENE) {
                    local_state.story_phase          = STORY_PHASE_PLAYING;
                    local_state.story_phase_start_ms = cmd_time;
                } else { /* OUTRO */
                    local_state.story_phase          = STORY_PHASE_COMPLETE;
                    local_state.story_phase_start_ms = cmd_time;
                }
            }
        } else if (local_state.story_phase == STORY_PHASE_COMPLETE ||
                   local_state.story_phase == STORY_PHASE_FAILED) {
            fwd = 0.0f; str = 0.0f; shoot = 0; jump = 0; crouch = 0; reload = 0; ability = 0;
        } else if (local_state.story_phase == STORY_PHASE_AFTER_SWARM) {
            /* Brief hold then enter outro cutscene instead of jumping to COMPLETE */
            if (cmd_time - local_state.story_phase_start_ms >= STORY_SWARM_CLEAR_TO_COMPLETE_MS) {
                local_state.story_phase          = STORY_PHASE_OUTRO;
                local_state.story_phase_start_ms = cmd_time;
                g_story_outro_requested          = 1;
            }
        }
    }
    if (local_state.match_over && (local_state.game_mode == MODE_TDMB || local_state.game_mode == MODE_CTFB ||
        local_state.game_mode == MODE_STORY || local_state.game_mode == MODE_STORY_CAVE)) {
        fwd = 0.0f; str = 0.0f; shoot = 0; jump = 0; crouch = 0; reload = 0; ability = 0;
    }
    scene_tick_transition();
    if (local_state.transition_timer > 0) {
        fwd = 0.0f;
        str = 0.0f;
        shoot = 0;
        jump = 0;
        crouch = 0;
        reload = 0;
        ability = 0;
    }
    if (!(local_state.game_mode == MODE_STORY &&
          (local_state.story_phase == STORY_PHASE_CUTSCENE ||
           local_state.story_phase == STORY_PHASE_OUTRO))) {
        p0->yaw = yaw; p0->pitch = pitch;
    }
    p0->in_fwd = fwd;
    p0->in_strafe = str;
    p0->in_bike = bike;
    if (weapon_req >= 0 && weapon_req < MAX_WEAPONS &&
        (!p0->weapon_gated || (p0->weapon_owned_mask & (1u << weapon_req)))) p0->current_weapon = weapon_req;
    if (p0->weapon_gated && !(p0->weapon_owned_mask & (1u << p0->current_weapon))) p0->current_weapon = WPN_KNIFE;
    if (p0->state == STATE_DEAD) {
        fwd = 0.0f; str = 0.0f; shoot = 0; jump = 0; crouch = 0; reload = 0; ability = 0; bike = 0;
    }
    if (p0->state != STATE_DEAD && !(p0->in_vehicle && p0->vehicle_type == VEH_HELICOPTER) &&
        !(p0->in_vehicle && p0->vehicle_type == VEH_BUGGY) &&
        !(p0->in_vehicle && p0->vehicle_type == VEH_HORSE)) {
        {
            MoveIntent move_intent = {
                .forward = fwd,
                .strafe = str,
                .control_yaw_deg = yaw,
                .wants_jump = jump,
                .wants_sprint = 0
            };
            MoveWish move_wish = shankpit_move_wish_from_intent(move_intent);
            float pace = g_phys_run_hook ? g_phys_run_hook(p0, fwd, shoot || ability2 || crouch) : 1.0f;
            if (p0->swims < 2 && !phys_held(p0) && !p0->rides) accelerate(p0, move_wish.dir_x, move_wish.dir_z, move_wish.magnitude * MAX_SPEED * pace, ACCEL * pace);      /* (a swimmer's way: the water hook) */
        }
    }
    
    int fresh_jump_press = (jump && !was_holding_jump);
    // --- PHASE 485: TUNED SLIDE JUMP ---
    if (p0->state != STATE_DEAD && jump && p0->on_ground && p0->swims < 2 && !phys_held(p0) && !p0->rides) {
        float speed = sqrtf(p0->vx*p0->vx + p0->vz*p0->vz);
        if (p0->crouching && speed > 0.5f && fresh_jump_press) {
            float boost_mult = 1.0f + (0.25f / speed);
            if (boost_mult > 1.4f) boost_mult = 1.4f;
            if (boost_mult < 1.02f) boost_mult = 1.02f;
            p0->vx *= boost_mult;
            p0->vz *= boost_mult;
        }
        p0->y += 0.1f;
        p0->vy += JUMP_FORCE;
    }
    p0->in_shoot = shoot; p0->in_reload = reload; p0->crouching = crouch;
    p0->in_jump = jump; 
    p0->in_ability = ability;
    p0->in_ability2 = ability2;   /* BTN_ABILITY_2 (right mouse / controller LT) -- AR grenade only */
    /* p0->in_roll is NOT set here: a barrel roll is a C-110 attitude the pilot commands, so the lobby
       writes local_state.players[0].in_roll directly (main.c) and the airplane tick below reads it.
       Deliberately not a new local_update parameter -- that signature has six callers across apps/
       and tests/, and none of them has any business knowing about a plane's roll axis. */
    was_holding_jump = jump;
    
    for (int hi = 0; hi < MAX_HELICOPTERS; hi++) {
        HelicopterState *h = &local_state.helicopters[hi];
        if (!h->active) continue;
        if (h->occupant_player_id >= 0 && h->occupant_player_id < MAX_CLIENTS) {
            PlayerState *occ = &local_state.players[h->occupant_player_id];
            h->input.forward = occ->in_fwd;
            h->input.yaw = occ->in_strafe;
            h->input.strafe = occ->in_ability ? 1.0f : (occ->in_bike ? -1.0f : 0.0f);   /* E = right, Q = left */
            h->input.ascend = occ->in_jump;
            h->input.descend = occ->crouching;
            heli_simulate_step(h, SHANKPIT_NET_FIXED_DT);
            occ->x = h->x; occ->y = h->y; occ->z = h->z;
            occ->yaw = h->yaw; occ->vx = occ->vy = occ->vz = 0.0f;
            occ->on_ground = h->grounded;
        } else {
            h->input.forward = 0.0f; h->input.yaw = 0.0f; h->input.strafe = 0.0f;
            h->input.ascend = 0; h->input.descend = 0;
            heli_simulate_step(h, SHANKPIT_NET_FIXED_DT);
        }
    }

    /* Drones (drone_flight.h). Same occupant-driven shape the helicopter loop above uses, but the
       model underneath is the opposite one: a quadcopter applies translational thrust to velocity
       immediately, so the pilot's stick IS the motion, and the storm buffets each airframe by its own
       PARENA rule (drone_set_storm, fed by the host's sky). A parked drone with no pilot just settles
       -- it hovers where it was left, which is what makes it usable as a camera. */
    for (int di = 0; di < MAX_DRONES; di++) {
        DroneState *d = &local_state.drones[di];
        if (!d->active) continue;
        float fwd = 0.0f, strafe = 0.0f, ascend = 0.0f, turn = 0.0f;
        if (d->occupant_player_id >= 0 && d->occupant_player_id < MAX_CLIENTS) {
            PlayerState *occ = &local_state.players[d->occupant_player_id];
            d->scene_id = occ->scene_id;
            fwd = occ->in_fwd;
            strafe = occ->in_strafe;
            ascend = (occ->in_jump ? 1.0f : 0.0f) - (occ->crouching ? 1.0f : 0.0f);
            float yaw_err = norm_yaw_deg(occ->yaw - d->yaw);
            if (yaw_err > 180.0f) yaw_err -= 360.0f;
            if (yaw_err < -180.0f) yaw_err += 360.0f;
            turn = yaw_err / 45.0f;
            if (turn > 1.0f) turn = 1.0f;
            if (turn < -1.0f) turn = -1.0f;
        }
        drone_simulate_step(d, fwd, strafe, ascend, turn, drone_storm_permille(), SHANKPIT_NET_FIXED_DT);
        if (d->occupant_player_id >= 0 && d->occupant_player_id < MAX_CLIENTS) {
            PlayerState *occ = &local_state.players[d->occupant_player_id];
            occ->x = d->x; occ->y = d->y; occ->z = d->z;
            occ->vx = occ->vy = occ->vz = 0.0f;
            occ->on_ground = 0;
        }
    }

    /* The fixed-wing transport (airplane_flight.h): on the wheels W/S is the THROTTLE, rocket-car style
       (S brakes back to idle), so a taxi is just holding W; in the air W/S is the elevator. SPACE/CTRL
       trims the throttle lever and holds it. A/D is the RUDDER (pedals in the air, nosewheel steering on
       the roll), J/L and the arrow keys are a commanded barrel roll, and the pilot's heading is a tiller
       assist at walking pace. It is the one vehicle here that cannot hover. */
    for (int ai = 0; ai < MAX_AIRPLANES; ai++) {
        AirplaneState *a = &local_state.airplanes[ai];
        if (!a->active) continue;
        float elevator = 0.0f, rudder = 0.0f, tiller_yaw = a->yaw;
        int roll_dir = 0, throttle_up = 0, throttle_down = 0;
        if (a->occupant_player_id >= 0 && a->occupant_player_id < MAX_CLIENTS) {
            PlayerState *occ = &local_state.players[a->occupant_player_id];
            a->scene_id = occ->scene_id;
            elevator = occ->in_fwd;
            rudder = occ->in_strafe;
            roll_dir = occ->in_roll;
            tiller_yaw = occ->yaw;
            throttle_up = occ->in_jump;
            throttle_down = occ->crouching;
        }
        {   /* FLIGHT-0/1: the local pilot's shaped stick/pedal/lever axes when the host provides them */
            const AirplaneControls *pc = airplane_pilot_for(a->occupant_player_id);
            if (pc) airplane_step(a, pc, SHANKPIT_NET_FIXED_DT);
            else airplane_simulate_step(a, elevator, rudder, roll_dir, tiller_yaw, throttle_up, throttle_down, SHANKPIT_NET_FIXED_DT);
        }
        if (a->occupant_player_id >= 0 && a->occupant_player_id < MAX_CLIENTS) {
            PlayerState *occ = &local_state.players[a->occupant_player_id];
            occ->x = a->x; occ->y = a->y; occ->z = a->z;
            occ->vx = occ->vy = occ->vz = 0.0f;
            occ->on_ground = a->grounded;
        }
    }

    /* MODE_TYLER (TYLER VALHANNA cold open, local single-player): the two scripted actors are
       story_ai NPCs, so they need the same story_ai_tick the story modes get. Only the story_ai
       tick -- not witness_ai_tick (VOXWORLD's citizens/zombies, nothing seeded here). */
    if (local_state.game_mode == MODE_TYLER && local_state.story_phase == STORY_PHASE_PLAYING) {
        story_ai_tick(&local_state, cmd_time);
    }
    if (local_state.game_mode == MODE_ZOMBIES) {
        witness_ai_zombies_tick(&local_state, cmd_time);
        witness_ai_tick(&local_state, cmd_time);
        zombies_hud_bridge_tick(&local_state, cmd_time);
    }
    if (local_state.game_mode == MODE_SURVIVAL) {
        witness_ai_survival_tick(&local_state, cmd_time);
        witness_ai_tick(&local_state, cmd_time);
        zombies_hud_bridge_tick(&local_state, cmd_time);
    }
    if ((local_state.game_mode == MODE_STORY || local_state.game_mode == MODE_STORY_CAVE) &&
        local_state.story_phase == STORY_PHASE_PLAYING) {
        story_ai_tick(&local_state, cmd_time);
        /* BIG_O engine merge phase 7d -- ticks the witness/zombie population
           witness_ai_seed_voxworld_encounter spawns above. Safe no-op when nothing is spawned
           (MODE_STORY_CAVE, or any scene other than VOXWORLD). */
        witness_ai_tick(&local_state, cmd_time);
    }

    for(int i=0; i<MAX_CLIENTS; i++) {
        PlayerState *p = &local_state.players[i];
        if (!p->active) continue;
        if (p->state == STATE_DEAD) {
            if ((local_state.game_mode == MODE_STORY || local_state.game_mode == MODE_STORY_CAVE ||
                 local_state.game_mode == MODE_TYLER || local_state.game_mode == MODE_ZOMBIES || local_state.game_mode == MODE_SURVIVAL) && i > 0) {
                p->respawn_time = 0;
                continue;
            }
            if (p->in_vehicle && p->vehicle_type == VEH_BUGGY) {
                for (int bi = 0; bi < MAX_BUGGIES; bi++) {
                    if (local_state.buggies[bi].active && local_state.buggies[bi].occupant_player_id == i) {
                        local_state.buggies[bi].occupant_player_id = -1;
                    }
                }
                p->in_vehicle = 0;
                p->vehicle_type = VEH_NONE;
            }
            if (p->in_vehicle && p->vehicle_type == VEH_HORSE) {
                for (int hi = 0; hi < MAX_HORSES; hi++) {
                    if (local_state.horses[hi].active && local_state.horses[hi].occupant_player_id == i) {
                        local_state.horses[hi].occupant_player_id = -1;
                    }
                }
                p->in_vehicle = 0;
                p->vehicle_type = VEH_NONE;
            }
            if (p->respawn_time != 0 && cmd_time >= p->respawn_time) {
                phys_respawn(p, cmd_time);
                p->respawn_time = 0;
                p->carried_flag_team_id = -1;
                p->in_shoot = 0;
                p->in_reload = 0;
                p->in_use = 0;
                p->in_jump = 0;
                p->in_ability = 0;
                p->is_shooting = 0;
                p->attack_cooldown = 0;
                p->reload_timer = 0;
                p->stunned_until_ms = 0;
                p->stun_immune_until_ms = 0;
#if CTFB_RESPAWN_DEBUG_LOG
                printf("[CTFB] respawn player %d at %u\n", p->id, cmd_time);
#endif
            }
        }
        if (p->in_vehicle && (p->vehicle_type == VEH_HELICOPTER || p->vehicle_type == VEH_BUGGY || p->vehicle_type == VEH_HORSE)) {
            p->use_was_down = p->in_use;
            continue;
        }
        if (i > 0 && p->active && p->state != STATE_DEAD) {
            if ((local_state.game_mode == MODE_STORY || local_state.game_mode == MODE_STORY_CAVE ||
                 local_state.game_mode == MODE_TYLER || local_state.game_mode == MODE_ZOMBIES || local_state.game_mode == MODE_SURVIVAL ||
                 local_state.game_mode == MODE_APOC) &&
                local_state.story_phase == STORY_PHASE_PLAYING) {
                if (!p->in_vehicle) {
                    MoveIntent bot_move_intent = {
                        .forward = p->in_fwd,
                        .strafe = p->in_strafe,
                        .control_yaw_deg = witness_ai_move_yaw(i, p->yaw),   /* witness heading -> engine basis */
                        .wants_jump = p->in_jump,
                        .wants_sprint = 0
                    };
                    MoveWish bot_move_wish = shankpit_move_wish_from_intent(bot_move_intent);
                    accelerate(p, bot_move_wish.dir_x, bot_move_wish.dir_z, bot_move_wish.magnitude * MAX_SPEED, ACCEL);
                }
                if (p->in_jump && p->on_ground) { p->y += 0.1f; p->vy += JUMP_FORCE; }
            } else {
                float b_fwd=0, b_yaw=p->yaw;
                int b_btns=0;
                bot_think(i, local_state.players, dt, &b_fwd, &b_yaw, &b_btns);
                p->yaw = b_yaw;
                if (!p->in_vehicle) {
                    float brad = b_yaw * 3.14159f / 180.0f;
                    float bx = sinf(brad) * b_fwd;
                    float bz = cosf(brad) * b_fwd;
                    accelerate(p, bx, bz, MAX_SPEED, ACCEL);
                }
                p->in_shoot = (b_btns & BTN_ATTACK);
                p->in_jump = (b_btns & BTN_JUMP);
                p->in_reload = (b_btns & BTN_RELOAD);
                p->crouching = (b_btns & BTN_CROUCH);
                p->in_use = ((b_btns & BTN_USE) != 0);
                p->in_ability = 0;
                if ((b_btns & BTN_JUMP) && p->on_ground) { p->y += 0.1f; p->vy += JUMP_FORCE; }
            }
        }
        if (local_state.game_mode == MODE_CTFB) {
            ctf_handle_use_interactions(p, cmd_time);
            if (p->in_shoot && p->carried_flag_team_id >= 0) {
                ctf_try_carry_melee(p, cmd_time);
                p->in_shoot = 0;
            }
        }
        // Pheromone command tool (2026-10-08, "continue full game") -- any active player's own
        // BTN_PHEROMONE (protocol.h) reaches here already decoded into p->in_pheromone, by either
        // shankpit_apply_usercmd_inputs (real network path, server + lobby-as-client) or this
        // mode's own local/offline direct assignment (apps/lobby's STATE_GAME_LOCAL block). Self-
        // rate-limited inside witness_ai_try_throw_pheromone, so calling this every tick the flag
        // is held is correct, not spammy.
        if ((local_state.game_mode == MODE_ZOMBIES || local_state.game_mode == MODE_SURVIVAL) && p->in_pheromone) {
            witness_ai_try_throw_pheromone(&local_state, i, cmd_time);
        }
        // S485, REFLUX pub/sub buttons -- deliberately unconditional, NOT gated to one game_mode
        // (S481c's own resolved policy: a general level feature never hard-codes to a single
        // mode). Runs after CTFB's own use-interaction handling above so a CTFB flag pickup and a
        // REFLUX button press never fight over the same in_use/use_was_down edge in one tick --
        // both read p->in_use, only the first one this tick to match something actually acts.
        story_buttons_handle_use_interactions(p, cmd_time);
        phys_set_scene(p->scene_id);
        /* MODE_ZOMBIES citizen bodies: turn this tick's PARENA-chosen action into inputs (jump
           impulse, crouch/slide, trigger) just before the shared physics runs, so it wins over any
           generic bot input written earlier in the same tick. A no-op for every other body. */
        if (!witness_ai_man_hides(i)) citizen_actor_apply(i, p, cmd_time);      /* (behind something his knees are his own) */
        update_entity(p, 0.016f, server_context, cmd_time);
        if (local_state.game_mode == MODE_CTFB) ctf_try_capture(p, cmd_time);
        p->use_was_down = p->in_use;
    }
    /* WPN_HAMMER's mini tower. The cast itself finishes inside update_weapons (physics.h), which
       raises hammer_tower_ready; building the body belongs here because only this layer can see
       the NPC population the tower has to shoot. Works the same in a local match and on a
       dedicated server, since both run this function. */
    for (int tq = 0; tq < MAX_CLIENTS; tq++) {
        PlayerState *caster = &local_state.players[tq];
        if (!caster->hammer_tower_ready) continue;
        caster->hammer_tower_ready = 0;
        if (caster->state == STATE_DEAD) continue;
        float tower_x = 0.0f, tower_y = 0.0f, tower_z = 0.0f;
        if (!hammer_tower_place_for_owner(caster, &tower_x, &tower_y, &tower_z)) continue;
        hammer_tower_spawn(&local_state, tq, tower_x, tower_y, tower_z, caster->yaw, cmd_time);
    }
    hammer_tower_tick(&local_state, cmd_time);

    /* BIOSLURRY (bioslurry.h): walking over a canister picks it up, and carrying it into the lab
       delivers one -- the read is a roll against the dead body's own grade, so a shambler is
       usually a wasted trip and an alpha usually is not. Deliberately automatic on arrival: this
       engine has no lab-station interaction for a floor item yet, and "bring it back to the lab"
       is the whole rule the founder asked for. */
    bioslurry_collect(&local_state, cmd_time);
    for (int bs = 0; bs < MAX_CLIENTS; bs++) {
        PlayerState *carrier = &local_state.players[bs];
        if (!carrier->active || carrier->state == STATE_DEAD) continue;
        if (bioslurry_carried(bs) <= 0) continue;
        if (carrier->scene_id != SCENE_VOXWORLD) continue;
        if (!witness_ai_point_in_lab(carrier->x, carrier->z)) continue;
        bioslurry_deliver(bs, cmd_time);
    }
    buggy_tick_all(cmd_time);
    horse_tick_all(cmd_time);
    update_projectiles(cmd_time);
    if ((local_state.game_mode == MODE_STORY || local_state.game_mode == MODE_STORY_CAVE) &&
        (local_state.story_phase == STORY_PHASE_PLAYING || local_state.story_phase == STORY_PHASE_SWARM)) {
        if (p0->is_shooting >= 5 || (p0->current_weapon == WPN_KNIFE && p0->in_shoot) || (p0->current_weapon == WPN_KATANA && p0->in_shoot) || (p0->current_weapon == WPN_HAMMER && p0->in_shoot)) {
            if (local_state.story_phase == STORY_PHASE_PLAYING) story_boss_apply_player_hit(p0, cmd_time);
            else story_swarm_apply_player_hit(p0, cmd_time);
        }
    }
    if (local_state.game_mode == MODE_STORY) {
        story_boss_tick(p0, cmd_time);
        story_boss_question_state_tick(p0, cmd_time);
        story_swarm_tick(p0, cmd_time);
        mechanism_tick(cmd_time);
    }
    if (local_state.game_mode == MODE_STORY_CAVE) {
        story_boss_tick(p0, cmd_time);
        story_cave_endure_tick(cmd_time);
        mechanism_tick(cmd_time);
    }
    if (local_state.game_mode == MODE_CTFB) {
        ctf_tick_flags(cmd_time);
        ctf_training_on_step(cmd_time);
    }
    if (mode_uses_team_scores(local_state.game_mode)) {
        for (int i = 0; i < MAX_CLIENTS; i++) {
            PlayerState *pp = &local_state.players[i];
            int prev = tdmb_last_kills[i];
            if (pp->kills > prev && team_id_is_valid(pp->team_id)) {
                int delta = pp->kills - prev;
                if (local_state.game_mode != MODE_CTFB) local_state.team_scores[pp->team_id] += delta;
                if (!local_state.match_over && local_state.score_limit > 0 && local_state.team_scores[pp->team_id] >= local_state.score_limit) {
                    local_state.match_over = 1;
                    local_state.winning_team = pp->team_id;
                }
            }
            tdmb_last_kills[i] = pp->kills;
        }
    }
}

static int local_game_ai_map(const void **boxes) { *boxes = map_geo; return map_count; }

void local_init_match(int num_players, int mode) {
    witness_ai_set_map_hook(local_game_ai_map); /* AI wall awareness works on every scene, not only custom levels */
    if (g_local_match_reset_hook) g_local_match_reset_hook();
    memset(&local_state, 0, sizeof(ServerState));
    memset(tdmb_last_kills, 0, sizeof(tdmb_last_kills));
    local_state.game_mode = mode;
    scene_set_game_mode(mode);
    local_state.pending_scene = -1;
    local_state.transition_timer = 0;
    local_state.winning_team = -1;
    local_state.score_limit = (mode == MODE_TDMB || mode == MODE_TDMO || mode == MODE_HEADED_BOT) ? TDMB_SCORE_LIMIT : (mode == MODE_CTFB ? CTFB_SCORE_LIMIT : 0);
    /* g_shankpit_is_server: the dedicated server skips straight to PLAYING -- see this flag's
       own doc comment above for why STORY_PHASE_CUTSCENE would otherwise never end there. */
    local_state.story_phase = (!g_shankpit_is_server && (mode == MODE_STORY || mode == MODE_STORY_CAVE)) ? STORY_PHASE_CUTSCENE : STORY_PHASE_PLAYING;
    local_state.story_phase_start_ms = 0;
    /* EMILY/BACKLOG.md SECTION 536 follow-up ("server-authoritative day/night sync"): a real,
     * fresh clock seeded per match for MODE_STORY/MODE_STORY_CAVE only -- every other mode leaves
     * story_clock zeroed (from the memset above) and never reads it authoritatively, see
     * apps/lobby's own render-loop doc comment for the real per-mode fallback story. Reset per
     * entry is a deliberate change from an earlier "one persistent, whole-session instance"
     * exception this clock used to be -- now consistent with every other ServerState field this
     * function already resets (story_phase, story_boss, story_rift, ...). */
    if (mode == MODE_STORY || mode == MODE_STORY_CAVE || mode == MODE_ZOMBIES || mode == MODE_SURVIVAL || mode == MODE_APOC) {
        day_night_clock_init(&local_state.story_clock, (unsigned int)time(NULL), 8);
    }
    story_clear_swarm();

    if (mode == MODE_TDMB || mode == MODE_HEADED_BOT) {
        num_players = 1 + TDMB_BLUE_BOTS + TDMB_RED_BOTS;
        local_state.scene_id = scene_random_tdmb_map();
        if (mode == MODE_HEADED_BOT) printf("[HEADED_BOT] random map selected: %s\n", scene_name_debug(local_state.scene_id));
        else printf("[TDMB] random map selected: %s\n", scene_name_debug(local_state.scene_id));
    } else if (mode == MODE_CTFB) {
        num_players = 1 + TDMB_BLUE_BOTS + TDMB_RED_BOTS;
        local_state.scene_id = scene_random_ctfb_map();
        printf("[CTFB] random map selected: %s\n", scene_name_debug(local_state.scene_id));
    } else if (mode == MODE_STORY) {
        num_players = 1;
        local_state.scene_id = SCENE_VOXWORLD;
        printf("[STORY] starting Voxworld boss encounter\n");
    } else if (mode == MODE_STORY_CAVE) {
        num_players = 1;
        local_state.scene_id = SCENE_STORY_CAVE;
        local_state.cave_endure_until_ms = 0;
        printf("[CAVE] starting CAVE-001 endurance encounter\n");
    } else if (mode == MODE_ZOMBIES) {
        /* ZOMBIES sandbox: one human, the population is the day/night lifecycle's job
           (witness_ai_zombies_tick). scene_id is a placeholder -- the caller loads the zombie level. */
        num_players = 1;
        local_state.scene_id = SCENE_GARAGE_OSAKA;
        printf("[ZOMBIES] starting zombie sandbox (MODE_ZOMBIES)\n");
    } else if (mode == MODE_SURVIVAL) {
        /* SURVIVAL (cards #482/#488): one human on the built-in city, waves of zombies. */
        num_players = 1;
        local_state.scene_id = SCENE_CITY;
        printf("[SURVIVAL] starting wave defence on SCENE_CITY (MODE_SURVIVAL)\n");
    } else if (mode == MODE_TYLER) {
        /* TYLER VALHANNA cold open: one real player (the wisp) plus the two scripted NPCs the
           level's own Characters spawn. No bot-fill, no scoring. scene_id is a placeholder --
           the caller (apps/lobby lobby_start_tyler_mode) loads the real Iceland level on top. */
        num_players = 1;
        local_state.scene_id = SCENE_GARAGE_OSAKA;
        printf("[TYLER] starting VALHANNA cold open (MODE_TYLER)\n");
    } else {
        local_state.scene_id = SCENE_GARAGE_OSAKA;
    }

    phys_set_scene(local_state.scene_id);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        local_state.players[i].id = i;
    }

    local_state.players[0].active = 1;
    local_state.players[0].is_bot = 0;
    local_state.players[0].team_id = (mode == MODE_TDMB || mode == MODE_TDMO || mode == MODE_CTFB) ? TDMB_BLUE_TEAM : ((mode == MODE_TDM || mode == MODE_CTF) ? 0 : -1);
    local_state.players[0].scene_id = local_state.scene_id;
    local_state.players[0].carried_flag_team_id = -1;
    phys_respawn(&local_state.players[0], 0);
    local_state.players[0].yaw = 0.0f;
    local_state.players[0].pitch = 0.0f;
    local_state.players[0].current_weapon = WPN_AR;

    for(int i=1; i<num_players; i++) {
        local_state.players[i].active = 1;
        local_state.players[i].is_bot = 1;
        headed_policy_init(i);
        if (mode == MODE_TDMB || mode == MODE_CTFB || mode == MODE_HEADED_BOT) {
            local_state.players[i].team_id = (i <= TDMB_BLUE_BOTS) ? TDMB_BLUE_TEAM : TDMB_RED_TEAM;
        } else {
            local_state.players[i].team_id = (mode == MODE_TDM || mode == MODE_CTF || mode == MODE_TDMO) ? (i % 2) : -1;
        }
        local_state.players[i].scene_id = local_state.scene_id;
        local_state.players[i].carried_flag_team_id = -1;
        phys_respawn(&local_state.players[i], i*100);
        init_genome(&local_state.players[i].brain);
    }
    scene_load(local_state.scene_id);
    hammer_tower_reset();   /* every match starts with an empty world: towers belong to the fight
                               that built them, not to the process */
    bioslurry_reset();      /* ...and no leftover canisters from the last match */
    if (mode == MODE_ZOMBIES) { witness_ai_reset((unsigned int)time(NULL), 0); citizen_actor_reset(); zombies_hud_bridge_reset(); }
    if (mode == MODE_SURVIVAL) { witness_ai_reset((unsigned int)time(NULL), 0); witness_ai_survival_reset(); zombies_hud_bridge_reset(); }
    if (mode == MODE_STORY) {
        story_ai_reset(&local_state);
        /* BIG_O engine merge phase 7d, MODE_STORY content cutover ("replace outright" per founder
           direction) -- witness_ai_seed_voxworld_encounter replaces
           story_ai_seed_voxworld_encounter as VOXWORLD's real content: ambient citizens + zombies
           instead of the old AI_ROLE_* combat squad. story_ai_seed_voxworld_encounter itself stays
           dead code (its only call site) -- see docs2/specs/BIGO_ENGINE_MERGE_NORTHSTAR.md phase
           7d for the full account of what is and isn't touched by this cutover.

           Founder real-time (2026-09-25): "add the robots and stuff back to SHANKPIT story mode
           transition all the new BIG_O zombie stuff in too add it all into SHANKPIT VOXWORLD
           story" -- both rosters now coexist rather than one replacing the other:
           story_ai_seed_voxworld_robots (the S470 wandering AI_ROLE_WANDERING_BOT ambient
           encounter, its northeast-quadrant footprint clear of witness_ai's own placements below)
           alongside witness_ai_seed_voxworld_encounter (BIG_O's citizens/zombies/The Men/Giant
           Zombie Bug). Neither call was ever meant to be exclusive with the other -- only with
           the deleted combat-squad encounter both replaced in turn. */
        witness_ai_reset((unsigned int)time(NULL), 0);
        witness_ai_seed_voxworld_encounter(&local_state, 0);
        story_ai_seed_voxworld_robots(&local_state, 0);
        StoryBossState *boss = &local_state.story_boss;
        boss->active = 1;
        boss->defeated = 0;
        boss->indestructible = 0;
        boss->x = 0.0f;
        boss->z = -420.0f;
        boss->y = voxworld_height_at(boss->x, boss->z) + 42.0f;
        boss->yaw = 180.0f;
        boss->max_health = 1000.0f;
        boss->health = boss->max_health;
        boss->last_attack_ms = 0;
        boss->hurt_flash_until_ms = 0;
        printf("[STORY] boss spawned at %.1f/%.1f/%.1f hp=%.1f\n", boss->x, boss->y, boss->z, boss->max_health);
    }
    if (mode == MODE_TYLER) {
        story_ai_reset(&local_state); /* clean g_story_ai table; the level load spawns Tyler+Hana */
        local_state.story_boss.active = 0;
    }
    if (mode == MODE_STORY_CAVE) {
        story_ai_reset(&local_state);
        StoryBossState *boss = &local_state.story_boss;
        boss->active = 1;
        boss->defeated = 0;
        boss->indestructible = 1;   /* cannot be killed — predates the weapon */
        boss->x = 0.0f;
        boss->z = -120.0f;
        boss->y = 2.0f;
        boss->yaw = 180.0f;
        boss->max_health = 0.0f;    /* no health bar */
        boss->health = 0.0f;
        boss->last_attack_ms = 0;
        boss->hurt_flash_until_ms = 0;
        printf("[CAVE] cave entity active at %.1f/%.1f/%.1f (indestructible)\n", boss->x, boss->y, boss->z);
    }
    if (mode == MODE_CTFB) {
        ctf_init_match_state(local_state.scene_id);
        ctf_training_on_episode_begin();
    }
}

#endif
