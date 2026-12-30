#ifndef WITNESS_AI_H
#define WITNESS_AI_H

/* witness_ai.h -- BIG_O engine merge phase 7b (EMILY/BACKLOG.md SECTION 536, "MODE_STORY content
 * cutover"). The real live NPC population/tick loop phase 7a's own header named as its still-open
 * follow-up: this is the actual consumer of witness_live.h, and it composes FOUR already-shipped,
 * previously-standalone pieces into one genuinely working pipeline (same "compose, don't just
 * stand up another standalone primitive" discipline phase 6's world_alert_bridge already used),
 * without modifying any of their own files:
 *
 *   witness_sim.h (phase 2, ambient citizens' zone/decorum/witness-state)
 *     + npc_archetype.h (phase 3, per-citizen mood-modulated vigilance)
 *     + zombie_values.h (phase 3, per-zombie hunger/aggression/mood arc)
 *     + witness_live.h (phase 7a, the pure "loud zombie event -> witness-state transition" glue)
 *       --tick loop below composes all four-->  live citizen/zombie state, tested end to end.
 *
 * Checked before writing this: SHANKPIT already has the right shape for a "live NPC entity" --
 * it's not a new concept, it's story_ai.c's own real "bot occupies an actual PlayerState slot"
 * convention (story_ai_spawn_enemy, MAX_CLIENTS=70 slots), which every connected client already
 * renders/networks for free. This module reuses that exact convention for citizens and zombies,
 * completely independent of story_ai.c's own g_story_ai array (a citizen/zombie spawned here never
 * touches story_ai.c's own bookkeeping, and vice versa -- they just both allocate from the same
 * shared s->players[] slot pool).
 *
 * Real, deliberate scope cuts, named plainly, not papered over:
 *  - ~~No movement/patrol/wander AI~~ -- **closed 2026-09-25** for zombies (real flat-radius
 *    perception + chase + melee), citizens (real flee-from-a-hunting-zombie reaction), The Men
 *    (real dispatch/resolution chase), and Giant Zombie Bugs (real attack_drive/flee_drive-driven
 *    chase/melee/flee) -- see this header's own "Zombie perception/pursuit/melee + citizen flee
 *    reactions", "The Men's dispatch/resolution loop", and "Giant Zombie Bug combat + pain
 *    feedback" sections below for each.
 *  - ~~zombie_tick's own `has_target` is always passed 0~~ -- **closed 2026-09-25**: a zombie now
 *    genuinely perceives the hero within WITNESS_AI_ZOMBIE_PERCEPTION_RADIUS (flat (x,z), no real
 *    line-of-sight system exists yet -- same honest boundary this file's zone/witness radius
 *    checks already accept). witness_ai_force_zombie_mood is still real and still useful (an
 *    instant, deterministic bootstrap for tests/scripted encounter beats), just no longer the ONLY
 *    way a zombie ever reaches HUNTING/FRENZIED.
 *  - ~~No resolution/memory-wipe loop~~ -- **closed 2026-09-25**: a live The Men NPC now hunts
 *    down and walks to the nearest SILENCING/ENGAGE citizen (WITNESS_AI_MEN_RESPONSE_RADIUS) and
 *    resolves every hunting citizen in that same zone on arrival via the real, already-tested
 *    witness_sim_memory_wipe (see this header's own "The Men's dispatch/resolution loop" section
 *    below, and docs2/specs/BIGO_ENGINE_MERGE_NORTHSTAR.md §2m). PANIC is a real WS_* state
 *    witness_rules.c can still reach that this dispatch loop does NOT resolve (only SILENCING/
 *    ENGAGE, matching resolve_hunters' own real, unchanged scope) -- a citizen stuck at PANIC
 *    stays there, a real, separate, still-open gap.
 *    Citizen flee (also 2026-09-25) is a real, separate reaction layered on top of this state
 *    machine, not a replacement for it.
 *  - ~~No REFLUX eventing for this population; the avian coalition only had 2 of BIG_O/core/
 *    avian_live.h's 3 "observing the observer" channels~~ -- **closed 2026-10-08** (founder
 *    real-time: "bring in all the BIG_O affordances... we need it all evented with reflux").
 *    REFLUX_ACTION_ZOMBIE_SPAWNED/HARVESTED/MOOD_ESCALATED and WITNESS_ESCALATED (packages/
 *    reflux/reflux_runtime.h) now dispatch at the real moment each happens; the bird flock's own
 *    witness_ai_birds_tick now also alerts on a human witness_state crossing into {SILENCING,
 *    ENGAGE} (channel 3), not just a loud zombie event or a citizen's own vigilance spike.
 *  - ~~Giant Zombie Bug/The Men had no REFLUX events; no *_bridge.c consumer existed for any of
 *    this population's events (no smartphone to bridge to)~~ -- **closed 2026-10-08, same-day
 *    continuation** (founder real-time: "continue to bring in the BIG_O affordances into shankpit
 *    zombies... we need it all evented with reflux"). REFLUX_ACTION_GIANT_BUG_ATE_ZOMBIE/
 *    MEN_DISPATCHED/MEN_RESOLVED now dispatch at their own real call sites (the giant-bug tick
 *    loop's eaten_zi>=0 branch; the dispatch loop's own new-target edge, tracked per-Man so a Man
 *    chasing the same target doesn't re-fire every tick; the dispatch loop's own resolved_count>0
 *    branch). packages/simulation/zombies_hud_bridge.c is the real first subscriber for this
 *    whole event family (not just these two) -- a bottom-left HUD "awareness" compass+intensity
 *    readout (apps/lobby/src/main.c's draw_zombies_awareness_hud, ported math from BIG_O/
 *    NORTHSTAR.md §35's own bigo_awareness.h, packages/common/awareness_compass.h), wired into
 *    local_game.h's local_update alongside witness_ai_tick. Real, still-open, named plainly:
 *    this HUD line is written but not build/run-verified against a real SDL2/GL build in this
 *    sandbox (SDL2 dev headers aren't installed here, and apps/lobby's own `make lobby` has a
 *    separate, unrelated pre-existing blocker -- a missing EDITOR.GAME sibling checkout this
 *    session didn't create); the bridge's own real logic is fully build+test-verified
 *    (zombies_hud_bridge_test.c, standalone, same manual-build precedent world_alert_bridge_test.c
 *    already set -- neither has a Makefile target). **Correction, found while scoping the next
 *    slice (2026-10-08, later the same day):** this bullet originally also named costume/Decorum
 *    and the lab as still-open BIG_O gaps -- that was stale/wrong even at the time it was written.
 *    Both were already live in MODE_ZOMBIES from earlier commits this bullet simply hadn't
 *    checked against: the BIG_O phone's WARDROBE app (apps/lobby/src/main.c, `witness_ai_set_
 *    player_costume`/`witness_ai_player_decorum[_band]`, "full phone app parity" pass) and real,
 *    PARENA-ruled lab stations (SPLICE/CENTRIFUGE/PCR/VAT/FRIDGE/CONSOLE, packages/simulation/
 *    lab_station_host.c + PARENA/stdlib/big_o/lab_station_rules.prn, SECTION 591/592 LAB-4) --
 *    both gated live via `PHONE_SANDBOX()` (MODE_ZOMBIES || g_lab_active), both predating even the
 *    REFLUX-eventing pass two bullets up. Lesson: grep the live tree before writing a gap bullet,
 *    not just this file's own prior doc comment. ~~Pheromone command tool, never wired live~~ --
 *    **closed 2026-10-08, later the same day** (founder real-time: "continue full game"). New
 *    `BTN_PHEROMONE` (protocol.h) -> `shankpit_apply_usercmd_inputs` (net_sim.h) ->
 *    `witness_ai_try_throw_pheromone` (this file): any active player throws a marker along their
 *    own facing (cooldown-gated, no edge-trigger state needed), reusing packages/common/
 *    pheromone.h's own pure, previously-call-site-less primitives verbatim. A wandering (not
 *    already hero-locked) zombie now steers toward an active marker instead of the hero --
 *    zombies_pheromone_should_steer_to_marker (PARENA/stdlib/shankpit/zombies_pheromone_rules.prn)
 *    is the real decision of hero-lock-wins-if-present, matching this file's own "a hunt doesn't
 *    get cheaply interrupted" instinct. Real, live-found correctness bug caught and fixed in the
 *    same pass, not shipped broken: the melee block originally kept firing real hero damage off
 *    `hdist` even when `hdist` had been redirected to a marker's distance, not the hero's -- fixed
 *    with a separate `targeting_hero` flag that only the hero-sense branch sets, so melee can never
 *    fire from a zombie merely standing near a marker with no hero anywhere close. Real, still
 *    open, same honest scope BIG_O's own §10 named: no projectile/arc, no acoustic pingers/
 *    hormone emitter. **Correction, checked while scoping the next slice (2026-10-08, later the
 *    same day, "continue" after shadow war closed):** this bullet originally also claimed
 *    "citizens/The Men don't react to a commanded zombie" -- checked the real citizen-flee block
 *    (above this comment's own tick loop) and found that's false, and was already false the
 *    moment the pheromone pass landed: citizen flee keys ONLY on `z->zstate.mood ==
 *    HUNTING/FRENZIED` + distance, with zero regard for WHY a zombie is in that mood -- and a
 *    marker-recruited zombie's `has_target=1` feeds `zombie_tick_dt` the identical way a hero
 *    lock does (this file's own doc comment at the pheromone marker block says so explicitly:
 *    "a marker can legitimately drive mood escalation the exact same way hero-sensing already
 *    does"), so it escalates to HUNTING/FRENZIED by the same path and citizens flee it exactly as
 *    they would a hero-chasing zombie. The Men follow transitively: a HUNTING/FRENZIED zombie is
 *    a witnessable "loud event" (witness_live.h) regardless of cause, so nearby citizens witness
 *    it, escalate to SILENCING/ENGAGE the normal way, and The Men's own dispatch loop (which hunts
 *    witness state, never zombies directly) responds exactly as it already does for any other
 *    hunt. Lesson repeated from two bullets up: grep the real tick loop before writing a gap,
 *    not just the obvious new code added that same pass. ~~Basement shadow war, entirely
 *    unbuilt~~ -- **closed (bot-only v0), same-day continuation (2026-10-08, "continue full
 *    game")**. The LAB level's new 7th station, WAR TERMINAL (LABST_WAR, lab_station_host.c),
 *    deploys the player's whole clone roster (packages/common/phone.h's own Phone.clones[]/
 *    clone_traits[]) against a same-size deterministic bot army over the new shadow_war_host.{c,h}
 *    + PARENA/stdlib/big_o/shadow_war.prn (unit power, ADVANCE/HOLD/SCATTER multipliers, per-tick
 *    damage, the deploy gate -- all PARENA; Elo stays plain host C, same judgment call lab_sim.c's
 *    own float curves already made). Real, checked-first finding before writing any of it: this
 *    was genuinely unbuilt everywhere, not just here -- BIG_O's own NORTHSTAR.md still lists it
 *    "Deferred, named" too, and BIG_O/docs/SHIP_PLAN.md's own 2026-10-01 multi-agent attempt at
 *    this exact package (W1 shadow_war) left no artifact in either repo, confirmed via git log
 *    before starting, not assumed abandoned. Real, still open, named plainly, not the smaller
 *    thing this bullet's own title might suggest: this is bot-only, NOT the "two players'/crews'
 *    vector armies" competitive async PvP BIG_O/NORTHSTAR.md §1/§4 actually describes -- real
 *    cross-session human-vs-human matchmaking needs IDUNA-backed persistence (an Elo
 *    ladder/match queue), which SHIP_PLAN.md itself scoped as separate Phase-2/IDUNA integration
 *    work, not this package's own deliverable. "Quality" as a third unit dimension (SHIP_PLAN.md's
 *    own W1 sketch) has no real source in the lab yet (no amplification/tiering mechanic on a
 *    spliced clone exists) -- only base x trait is modeled. Aggregate army power only, no
 *    individual unit death or positional/grid combat. With this closed, there is no longer a
 *    single named BIG_O system left entirely unbuilt in this family -- remaining gaps are now all
 *    narrower, named follow-ups on already-live systems (see this doc comment throughout) rather
 *    than a whole missing system. See BIG_O/NORTHSTAR.md for the full account of what BIG_O itself
 *    still has that SHANKPIT doesn't. */

#include "../common/protocol.h"
#include "../world/level_boxes.h" /* CustomLevelData, level_boxes_zone_for_position -- phase 7c */
#include "witness_sim.h" /* WITNESS_SIM_MAX_NPCS */
#include "zombie_taxonomy.h" /* ZombieProfile -- classes/levels/DNA (2026-11-01 population pass) */
#include "citizen_life.h"    /* CitizenLife -- citizens' own personas, paths and secrets */
#include "citizen_avatar.h"
#include "dw_ladder.h"   /* DwLadder -- the citizens' DEADWEIGHT ladder */   /* CitizenAvatar -- the body citizen_avatar_build derives from that persona */
#include "dw_net.h"      /* the internet-of-SHANKPIT shim: publishing that ladder as JSON */

#define WITNESS_AI_MAX_CITIZENS WITNESS_SIM_MAX_NPCS /* bounded by WitnessSim's own npc array */
#define WITNESS_AI_MAX_ZOMBIES 40 /* was 16; the BIG_O sandbox director (2026-12-21) wants up to 40 near the player */

/* Resets all population state (citizens, zombies, the owned WitnessSim instance) and deactivates
 * any player slot this module itself previously spawned into -- safe to call on any story-mode
 * level load, same "only touch what I spawned" discipline story_ai_despawn_all_characters (S480)
 * already established. seed feeds the owned WitnessSim's RNG. */
void witness_ai_reset(unsigned int seed, unsigned int now_ms);

/* Spawns one ambient citizen into a free player slot (story_ai_spawn_enemy's own convention) and
 * registers it with the owned WitnessSim. base_vigilance/arrogance are WitnessNpc's own real 0-100
 * scale (witness_sim_add_npc's own params). Returns the player slot id, or -1 if either the player
 * slot table or the WitnessSim npc table (WITNESS_SIM_MAX_NPCS) is full. */
int witness_ai_spawn_citizen(ServerState *s, int zone, int base_vigilance, int arrogance,
                              float x, float y, float z, unsigned int now_ms);

/* Spawns one zombie into a free player slot. Fresh ZombieState (DORMANT, all-zero), same
 * zombie_state_init contract as zombie_values.h itself. Returns the player slot id, or -1. */
int witness_ai_spawn_zombie(ServerState *s, float x, float y, float z, unsigned int now_ms);

/* Real per-server-tick update: ticks every active citizen's NpcBrain (writing its real,
 * mood-modulated effective vigilance back into the owned WitnessSim's own npc entry) and every
 * active zombie's ZombieState, then runs the actual witness_live.h integration pass -- for every
 * zombie whose CURRENT mood counts as a loud event, counts every citizen within
 * WITNESS_LIVE_DETECTION_RADIUS (flat x,z) of it and updates each in-range citizen's own witness
 * state via witness_live_next_state_for_event. Safe to call every real tick, self-throttles the
 * owned WitnessSim's own ambient decorum decay to roughly once per second. */
void witness_ai_tick(ServerState *s, unsigned int now_ms);

/* Card #522 learned city map (roomba memory, see witness_ai.c): 0 unknown, 1 free (a mover stood there),
 * 2 blocked (a mover's whisker found a wall there, or it got physically stuck there). Shared by every mover
 * and cleared by witness_ai_reset. Exposed for tests and debug overlays. */
int witness_ai_learned_cell(float x, float z);
int witness_ai_learned_blocked_count(void);

/* witness_ai_zombies_tick -- MODE_ZOMBIES population: citizens by the day/night clock (2026-10-02), and
 * since 2026-12-21 the BIG_O sandbox DIRECTOR for zombies: the map is cut into 32 m chunks as the player
 * walks (zombie_chunks.h), a PARENA target (zombie_director_rules.prn: 14 by day up to 34 at night, plus a
 * ramp for time survived this life) of living zombies is kept within 4 chunks of the player, spawned 2-4
 * chunks out (never the player's own block or the next one), hidden behind buildings where possible,
 * weighted toward built-up chunks and away from recently cleared ones; zombies left behind past 6 chunks and
 * not chasing are recycled. Citizens and The Men spawn on a ring around the human (player 0) on open ground
 * only (never inside a building box) and never in view-distance pop-in range. Citizens wander; everything steers around walls
 * (wai_avoid_walls). Calls nothing but witness_ai_* spawn/despawn, so it is safe to call every
 * tick alongside witness_ai_tick; a real no-op outside MODE_ZOMBIES. */
void witness_ai_zombies_tick(ServerState *s, unsigned int now_ms);
/* Director counters since witness_ai_reset (tests, debug HUD): zombies it spawned, zombies it recycled for
 * falling behind, and zombies recruited by a pack alert (one locks on -> its neighbours lock on). */
int witness_ai_director_spawned(void);
int witness_ai_director_recycled(void);
int witness_ai_pack_alerts(void);
/* A noise at player `who` (BIG_O: the backpack firing): every zombie within radius locks onto the hero and hunts until
 * until_ms -- the pack-alert path, called by the host instead of a zombie. */
/* Override how long a kill keeps its chunk quieter (zombie-director-kill-memory-ms): 0 = the PARENA rule. BIG_O sets
 * its own (bigo-director-kill-memory-ms): in a run the city must not empty around a player holding a street. */
void witness_ai_set_kill_memory_ms(unsigned int ms);
/* Extra live zombies the director wants on top of its own target (still capped at WITNESS_AI_MAX_ZOMBIES). BIG_O sets it
 * from the run clock every frame (bigo-director-bonus); 0 = none. */
void witness_ai_set_target_bonus(int n);
/* BIG_O (2026-12-21): the city's Giant Zombie Bugs are feral -- no The Men holds their key, so a host can let them hunt
 * and eat without one (0 restores the keyholder rule) -- and they hear the run's loud backpack from further than their
 * own 40 m (0 = that default). witness_ai_despawn_giant_bug clears a bug's slot (a corpse the host is done with);
 * witness_ai_bug_state is the live GiantBugState (the host's molt clock writes molt_pressure). */
void witness_ai_set_bugs_unleashed(int on);
void witness_ai_set_bug_perception(float m);
void witness_ai_despawn_giant_bug(ServerState *s, int player_id);
#include "giant_bug_values.h"
GiantBugState *witness_ai_bug_state(int player_id);
void witness_ai_alert_horde(ServerState *s, int who, float radius, unsigned int until_ms, unsigned int now_ms);
/* A managed zombie's current hunger meter (0..1), -1 if player_id isn't a zombie. */
float witness_ai_zombie_hunger(int player_id);

/* MODE_SURVIVAL (cards #482/#488) -- wave defence on SCENE_CITY. witness_ai_survival_tick spawns
 * each wave's always-hunting zombies hidden behind buildings near the hero (quota 4+3*wave, at most
 * 5+wave alive), clears corpses between waves and starts the next after a 6 s rest. _wave() is 0
 * until the first tick, _remaining() = zombies alive + still to spawn this wave (for the HUD).
 * Real no-op outside MODE_SURVIVAL. */
void witness_ai_survival_tick(ServerState *s, unsigned int now_ms);
void witness_ai_survival_reset(void);
int  witness_ai_survival_wave(void);
int  witness_ai_survival_remaining(const ServerState *s);
int  witness_ai_survival_quota(int wave);
int  witness_ai_survival_maxalive(int wave);

/* Wall-damage hook -- hunting zombies that are blocked by a building claw it (founder real-time,
 * 2026-10-02: "ensure that zombies can do damage to the buildings"). witness_ai.c can't include
 * brick_world.h (its non-static physics.h deps collide at link time in a second TU, see
 * witness_ai_hero_melee_hit's own note), so the host (apps/lobby, apps/server) installs this
 * callback pointing at brick_world_on_surface. Only brick is destructible in the engine today
 * (packages/world/brick_fracture.h BF_BRICK_KIND); a hit on any other material is a no-op there. */
typedef void (*WitnessWallHitFn)(int scene_id, float hx, float hy, float hz,
                                 float nx, float ny, float nz, int damage);
void witness_ai_set_wall_hit_hook(WitnessWallHitFn fn);

/* Map-geometry hook -- same reason (physics.h can't be included here): the host returns the
 * current collision boxes (physics.h's Box: 6 floats x,y,z,w,h,d, centre + full extents, index 0
 * a skip slot) and their count, live each call since scene loads swap the pointer. Without it the
 * AI is wall-blind (no steering, no clawing). */
typedef int (*WitnessMapFn)(const void **boxes);
void witness_ai_set_map_hook(WitnessMapFn fn);

/* Floor hook (optional; BIG_O 2026-12-21) -- for a level whose ground is not at y = 0 (BIG_O's terraced city). The
 * host answers "is (x, z) open street, and at what height is its surface": 1 + *y, or 0 for "not a place to stand".
 * With it set the zombie director and the citizen spawner look for spots at that surface (and spawn on it) and the
 * "hidden from the player" test runs at eye height; without it nothing changes (the flat-city y = 0 / 8 probes). */
typedef int (*WitnessFloorFn)(float x, float z, float *y);
void witness_ai_set_floor_hook(WitnessFloorFn fn);
/* Route hook (optional, same level): a chasing zombie at (fx, fz) bound for (tx, tz) asks the host where to head next;
 * 1 + (*wx, *wz) for a waypoint, 0 to go straight. BIG_O's city answers with the next crossing along its streets (every
 * street is flat or one ramp, so the street grid is always a way up a terrace). Unset: straight at the target, as ever.
 * 2: a waypoint again, and the whole line to it is known to be clear for a body (indoors: doors, stairs, between tables): it
 * is walked as it is, without feeling for walls on the way. */
typedef int (*WitnessRouteFn)(float fx, float fy, float fz, float tx, float tz, float *wx, float *wz);
void witness_ai_set_route_hook(WitnessRouteFn fn);
/* Foe hook (optional): is there something that is not in a player slot this zombie would rather fight than what it is after?
 * hero_dist is how far the hero is (1e9 when it is not after them). 1 + where it stands, or 0. BIG_O answers with the horde
 * the player raised (bigo_horde.c); the biting is the host's. */
typedef int (*WitnessFoeFn)(const ServerState *s, int player_id, float hero_dist, float *x, float *z);
void witness_ai_set_foe_hook(WitnessFoeFn fn);
/* Something has hold of this zombie, or has knocked it down (BIG_O's throws): until then it does nothing at all. */
void witness_ai_hold(int player_id, unsigned int until_ms);

/* ---- the street's standing orders from a host (BIG_O, founder 2026-12-22: "the men can just be a hard enemy that comes
 * and tries to silence you") -- NULL = none: citizens and The Men
 * behave as they always have. The numbers are the host's PARENA rules; this file only carries them out. */
typedef struct {
    int citizens, men;         /* how many of each to keep on the street */
    int men_hp;
    int gap_ms;                /* between arrivals */
    int hunt;                  /* The Men come for the hero: they know where he is, and shoot on sight */
    int blind; float last_x, last_z;   /* ...only where he was: they search round there until one of them sees him */
    float sight_m, range_m;
    float eyes_foot, eyes_car, eyes_low, eyes_near; int notice_ms;      /* STORY: how far one sees a hero he has not got yet, in front of him, on foot, in a car, crouched; this near all round; for so long before he is sure. eyes_foot 0 = sight_m, at once */
    int together;              /* a squad comes as one, out of the same street */
    int by_car;                /* ...or the host brings them (bigo_cars.c): nobody of The Men is put in the street here */
    int react_ms;              /* from first sight to the first shot */
    int cooldown_ms, damage, hit_pct;
    /* some of The Men carry a katana (sword.h) and come to you with it: this many in a hundred of those who arrive. The rest is
       how good they are, the host's rules again (PARENA sword_rules.prn, sword-foe-*); the last three take a level and a roll 0..99 */
    int blade_most;            /* and no more of them at once than this; 0 = as many as it comes to */
    int blade_pct, blade_level, blade_damage_pct, blade_wind_pct, blade_read_pct, blade_react_ms;
    int (*blade_rest_ms)(int level, int roll), (*blade_hold_ms)(int level, int roll), (*blade_side)(int roll);
} WitnessCityOrders;
void witness_ai_set_city_orders(const WitnessCityOrders *o);
int witness_ai_make_room(ServerState *s);              /* the world is full of people: one of the dead is cleared away, or whoever is furthest off goes home. 0: nobody could */
int witness_ai_men_watching(const ServerState *s);     /* how many of The Men have the hero in sight now */
/* STORY: how the city's own dead find the hero, instead of the director's "across a block, whatever it is doing" and hunger's scent.
 * Distances with a clear line; NULL = as ever. */
typedef struct { float still, moving, shot, car; int memory_ms; float pack; int pace_pct, scent, bite_pct, looks; } WitnessNoses;
void witness_ai_set_noses(const WitnessNoses *n);
int  witness_ai_zombie_after_hero(int player_id);      /* 1: it has the hero, or still remembers where he was */
void witness_ai_set_zombie_target(int n);              /* so many in the streets round the hero, whatever the hour; -1 = the director's own */
/* teeth are about to land on the hero: 1 = they do not (a guard kept them off) */
/* solid things that are not the map's, for eyes (physics.h's PhysSolidRayHook: a street's parked cars). NULL: there are none */
typedef int (*WitnessSolidFn)(const float o[3], const float d[3], float *t, float n[3]);
void witness_ai_set_solid_hook(WitnessSolidFn fn);
/* One of The Men with a gun hides from you (cover.c fills this in from PARENA men-hide-*; docs2/specs/COVER_AND_CLIMBING.md). find: is there something
 * within reach of p that stands between him and (tx, tz)? at: where he kneels or stands, its face (at[3], at[4]: away from it), and how far he has to step
 * out to shoot, along (at[4], -at[3]); 0: he looks over it; at[6], at[7]: by way of there. NULL: they stand in the street, as ever */
typedef struct {
    int (*find)(const PlayerState *p, float tx, float tz, float reach, float at[8]);
    int pct, again_ms, run_ms, react_ms, hurt_ms, blind_ups; float reach, near_, apart; int (*down_ms)(int roll), (*shots)(int roll);
} WitnessHide;
void witness_ai_set_hide(const WitnessHide *h);
const WitnessHide *cover_for_men(void);                /* cover.c: the one there is */
float witness_ai_eye_up(const PlayerState *p);          /* his eyes over his feet; more when he pulls himself up on what he hid behind */
float witness_ai_gun_up(const PlayerState *p);          /* and the muzzle of his gun */
int  witness_ai_man_hides(int player_id);              /* 0 no, 1 running to it, 2 behind it, 3 up or out and shooting */
/* A SQUAD'S ORDERS (bigo_squad.c is their head; this file is their feet and hands). NULL: each hunts by himself, as ever. He keeps his own eyes, and what
 * is on him (a zombie, being frozen, a sword in his hand) still comes first. */
enum { MAN_FREE = 0, MAN_FIGHT /* stands off, fires a burst, is somewhere else for the next */, MAN_GO /* runs to (x, z) by the streets, his gun down */, MAN_PUSH /* comes at you, firing as he comes */,
       MAN_HIDE /* gets behind something, or just away, and stays there */, MAN_PIN /* fires at (x, y, z), whoever is there */, MAN_STAND /* stays, and looks that way */ };
typedef struct {
    int what; float x, y, z, pace, turn /* degrees a second while he pushes, 0 = at once */;
    int rounds, gap_ms, rest_ms, damage, hit_pct, react_ms; float range, whole;      /* his gun; whole: a shotgun is all of it up to here, and nothing at its range. 0: a bullet is a bullet */
    int kneel, hold /* not his turn, or one of theirs is in the way: he does not fire */, cover /* may look for something to get behind */;
} WitnessManOrder;
void witness_ai_man_order(int player_id, const WitnessManOrder *o);
typedef struct { int sees /* ms he has had you in sight, 0 = he has not */, hides, blade, held, bursts, fighting /* a zombie is on him */; } WitnessManReport;
int  witness_ai_man_report(int player_id, unsigned int now_ms, WitnessManReport *out);
void witness_ai_man_shot_by_host(int player_id, float x0, float y0, float z0, float x1, float y1, float z1, int hit);      /* one the host worked out itself: it is drawn and heard like theirs */
typedef int (*WitnessGuardFn)(ServerState *s, int by, int damage, unsigned int now_ms);
void witness_ai_set_guard_hook(WitnessGuardFn fn);
int  witness_ai_guard_keeps(ServerState *s, int by, int damage, unsigned int now_ms);   /* the same, for what bodies do that is not a bite */
/* one of The Men can do nothing until then (frozen solid) */
void witness_ai_hold_man(int player_id, unsigned int until_ms);
/* 1 if the last death of this slot was the AI's own work (a zombie's bite, a Man's fists), not the hero's */
int witness_ai_killed_by_ai(int player_id);
/* The Men's shots, oldest first: 1 and a shot, or 0 when there are no more (the host draws and hears them) */
typedef struct { float x0, y0, z0, x1, y1, z1; int hit, player_id; } WitnessManShot;
int witness_ai_poll_man_shot(WitnessManShot *out);
/* a host's own hit on the hero (a car, a blast), the way the AI's blows land: shield first, then health, then death */
void witness_ai_hurt_hero(ServerState *s, int damage, float away_x, float away_z, unsigned int now_ms);
void witness_ai_hold_hero_shield(ServerState *s, unsigned int now_ms);   /* call each tick: no recharge */
/* STRAINS: specialisations a host lays over the horde's bodies (BIG_O). roll(seed) picks one per spawn, 0 = none; the table
 * and the function must outlive the population. witness_ai_reset clears them, so no other mode has any. A strain that
 * climbs goes up walls and through them after the hero, senses twice as far, never loses them and is not fooled by hiding. */
#define WITNESS_AI_STRAINS_MAX 8
typedef struct { int hp_pct, speed_pct, bite_pct, size_pct, climbs; } WitnessStrain;
void witness_ai_set_strains(const WitnessStrain *table, int n, int (*roll)(unsigned int seed));
int  witness_ai_zombie_strain(int player_id);          /* 0 = none, or not a zombie */
void witness_ai_set_zombie_strain(ServerState *s, int player_id, int strain);   /* this one, now: a fresh body of it */
int  witness_ai_take_strain_bites(int strain);         /* bites this strain landed on the hero since last asked */
int  witness_ai_wall_ahead(const PlayerState *p, float yaw_deg, float reach);   /* a wall face within reach; (sin, cos) headings */
/* OWNED HORDES (BIG_O's enemy scientists, 2026-12-22). A zombie can belong to an owner, 1..WITNESS_AI_OWNERS_MAX. An owned one
 * is not the director's (it is neither counted nor recycled), does not come for noise or hunger, does not bite its own, and
 * follows its owner's one standing order: go for a body, or stand round a spot. Another horde or the hero right in its face,
 * and whoever just bit it, come first; a pheromone canister pulls it as it does any zombie. The owner's body is a player slot
 * of its own (role SCIENTIST): the host fills in its yaw and in_fwd as a player's input would, and walls are walked round. */
#define WITNESS_AI_OWNERS_MAX 3
int  witness_ai_spawn_scientist(ServerState *s, int owner, float x, float y, float z, int hp);   /* the slot or -1 */
int  witness_ai_spawn_rig(ServerState *s, float x, float y, float z);   /* the boss's slot, or -1 */
int  witness_ai_spawn_duck(ServerState *s, float x, float y, float z);  /* the other one's */
int  witness_ai_spawn_hound(ServerState *s, float x, float y, float z); /* a robot dog's, or -1 */
int  witness_ai_spawn_raptor(ServerState *s, float x, float y, float z);
int  witness_ai_spawn_shark(ServerState *s, float x, float y, float z);       /* a tigershark (bigo_shark.h), the same */
int  witness_ai_spawn_heli(ServerState *s, float x, float y, float z);
/* a round thing standing at (x, z), its feet at y, `tall` high: out of the walls it is in. 1 if it was moved; (nx, nz) the way */
int  witness_ai_push_out(float *x, float y, float *z, float radius, float tall, float *nx, float *nz);
void witness_ai_despawn_body(ServerState *s, int player_id);       /* any managed body: gone, its slot free */
int  witness_ai_zombie_owner(int player_id);                        /* 0 = wild, or not a zombie */
void witness_ai_set_zombie_owner(int player_id, int owner);         /* 0 lets it go */
void witness_ai_order_horde(int owner, int target_player_id, float x, float z);   /* target 0 = the hero, -1 = stand round (x, z) */
int  witness_ai_npc_hit(ServerState *s, int victim, int damage, float away_x, float away_z, unsigned int now_ms);   /* the AI's own hit on a body that is not the hero; 1 if it killed */
float witness_ai_bearing(const PlayerState *p, float dx, float dz);  /* the heading to walk toward (dx, dz) from here, by the streets */
int  witness_ai_clear_between(const PlayerState *a, const PlayerState *b);   /* a clear line, eye to chest */
void witness_ai_fill_hero_shield(ServerState *s, unsigned int now_ms);   /* a shield pack: full, and the regen clock knows */

/* The birds ("the birds should be there from day 1") -- BIG_O's avian coalition (avian_values.h)
 * as live, flying entities: they orbit the human, "observe the observer" (alarmed by hunting
 * zombies and wary citizens nearby), and a signaling flock's beacon wakes dormant zombies.
 * Kinematic (positioned directly each tick, no gravity). witness_ai_zombies_tick seeds a flock on
 * its very first call. Returns the player slot id or -1. */
int witness_ai_spawn_bird(ServerState *s, float x, float y, float z, unsigned int now_ms);
int witness_ai_bird_count(void);

/* witness_ai_sync_zones -- BIG_O engine merge phase 7c. Real, live consumer of
 * level_boxes_zone_for_position (packages/world/level_boxes.h): for every active citizen,
 * resolves its CURRENT PlayerState position against the given level's own authored zone volumes
 * and writes the result into the owned WitnessSim's npc entry (WitnessNpc.zone -- public field,
 * same direct-write convention witness_ai_tick already uses for .vigilance/.state). A citizen
 * standing outside every authored zone (or `level` is NULL -- no level data loaded, or a level
 * with no "zones" array at all) keeps its LAST zone rather than being silently reset to
 * ZONE_PUBLIC -- a real, deliberate choice: an unauthored gap in a level's zone coverage should
 * not read as a meaningful "the player stepped into public" fact.
 *
 * Deliberately a separate function from witness_ai_tick, not folded into it -- level data is
 * per-level (reloaded on `story_ai_reset`-style level transitions), while witness_ai_tick runs
 * every real server frame regardless of whether a level is even loaded; keeping them separate
 * means a caller with no CustomLevelData yet (or a non-story mode with no zones authored) can
 * still call witness_ai_tick every frame without this function ever needing a NULL-safe no-op
 * path baked into the hot loop. Real, honest, not wired into any live tick loop yet -- no caller
 * exists in apps/server or apps/lobby (that's 7d/7e, once a real MODE_STORY-replacing game loop
 * calls both this and witness_ai_tick together each frame). */
void witness_ai_sync_zones(ServerState *s, const CustomLevelData *level);

/* witness_ai_seed_voxworld_encounter -- BIG_O engine merge phase 7d (MODE_STORY content
 * cutover, "replace outright" per founder direction). The real replacement for
 * story_ai_seed_voxworld_encounter (story_ai.c) as MODE_STORY's VOXWORLD content: 4 ambient
 * citizens and 2 zombies instead of the old AI_ROLE_* combat squad/patrol encounter. A no-op for
 * any other scene (mirrors story_ai_seed_voxworld_encounter's own SCENE_VOXWORLD guard exactly).
 *
 * Real, deliberate, narrowly-scoped cutover -- what this does NOT touch, on purpose:
 *  - story_ai.c's own AI_ROLE_* roster and its general LevelCharacter/NOCK-authoring spawn path
 *    (server_apply_custom_level) stay completely alive and untouched -- that's real, general,
 *    cross-mode level-editor infrastructure other levels may use (SHANKPIT/CLAUDE.md's own
 *    standing "levels are never story-mode-only" instruction), not "MODE_STORY's content."
 *  - The VOXWORLD boss fight (StoryBossState, local_game.h) is a separate, hand-rolled system
 *    with no relationship to story_ai.c's AIController roster -- out of scope, untouched.
 *
 * Bootstraps one zombie straight into HUNTING (via witness_ai_force_zombie_mood below) --
 * real, honest reason: zombie_tick's own has_target is always 0 (no perception system exists
 * yet, see this header's own top doc comment), so a freshly-spawned zombie would otherwise sit
 * DORMANT forever with nothing for any citizen to ever witness. This is the same test/debug hook
 * witness_ai_test.c already exercises, now given its first real gameplay call site. */
void witness_ai_seed_voxworld_encounter(ServerState *s, unsigned int now_ms);

/* Test/debug hook: directly forces a zombie's mood, bypassing the real has_target-gated tick path
 * -- the same real, named boundary this header's own top doc comment already states (no
 * perception system exists yet to earn HUNTING/FRENZIED organically). */
void witness_ai_force_zombie_mood(int player_id, int mood);

/* Test/debug accessor: the current WS_* witness state of the citizen at this player_id, or -1 if
 * player_id doesn't resolve to an active citizen spawned by this module. */
int witness_ai_citizen_state(int player_id);

/* Test/debug accessor: the citizen's CURRENT WitnessNpc vigilance (npc_archetype's own real
 * mood-modulated value, written back by witness_ai_tick -- see witness_ai.c's own doc comment),
 * or -1 if player_id doesn't resolve to an active citizen spawned by this module. */
int witness_ai_citizen_vigilance(int player_id);

/* Test/debug accessor: the citizen's CURRENT WitnessNpc zone (a ZONE_* value, witness_sim.h),
 * or -1 if player_id doesn't resolve to an active citizen spawned by this module. */
int witness_ai_citizen_zone(int player_id);

/* --- "full phone app parity, costume changes, add The Men" (EMILY/BACKLOG.md SECTION 536
 * follow-up, founder real-time, 2026-09-22) -------------------------------------------------- */

/* Same "int with a -1 sentinel" convention as witness_ai_citizen_state/vigilance/zone above. A
 * caller (main.c's own mannequin-kit selector) needs to tell citizen/The Men/zombie apart to give
 * each a real, distinct visual identity -- see witness_ai.c's own doc comment on why this reuses
 * npc_archetype.h's existing NPC_ARCHETYPE_* distinction rather than inventing a new one. */
#define WITNESS_AI_ROLE_NONE -1
#define WITNESS_AI_ROLE_CITIZEN 0
#define WITNESS_AI_ROLE_THE_MEN 1
#define WITNESS_AI_ROLE_ZOMBIE 2
#define WITNESS_AI_ROLE_GIANT_BUG 3
#define WITNESS_AI_ROLE_BIRD 4
#define WITNESS_AI_ROLE_SCIENTIST 5
#define WITNESS_AI_ROLE_RIG 6          /* BIG_O's boss (bigo_rig.h): a slot and nothing else; he walks himself */
#define WITNESS_AI_ROLE_DUCK 7         /* and its raid boss (bigo_duck.h), the same */
#define WITNESS_AI_ROLE_HOUND 8        /* a robot dog of The Men's (bigo_hound.h): the same, and there can be four of them */
#define WITNESS_AI_HOUNDS_MAX 4
#define WITNESS_AI_ROLE_RAPTOR 9       /* one of a pack (bigo_raptor.h): the same */
#define WITNESS_AI_RAPTORS_MAX 8
#define WITNESS_AI_ROLE_SHARK 11      /* a scientist's tigershark (bigo_shark.h): the same */
#define WITNESS_AI_SHARKS_MAX 4
#define WITNESS_AI_ROLE_LAST 11       /* (the tape asks) */
#define WITNESS_AI_ROLE_HELI 10       /* The Men's helicopter (bigo_heli.h): the same, and one of it */
int witness_ai_role_for_player(int player_id);
/* The yaw to MOVE a slot by. witness_ai (and citizen_actor / citizen_life) steer with a heading whose forward is
 * (sin yaw, cos yaw) -- atan2f(dx, dz) points at the target, and every wall probe here walks that way. The engine moves
 * a body along shared_movement.h's basis, forward = (-sin yaw, -cos yaw) (story_ai's ai_angle_to is atan2f(-dx, -dz)
 * for that reason). So a managed slot's heading is turned 180 degrees where the host integrates movement; any other
 * slot's yaw passes through. Found 2026-12-21 (BIG_O): in the real client a chasing zombie faced the player and walked
 * straight away from them -- the headless tests integrate (sin, cos) and never saw it. */
float witness_ai_move_yaw(int player_id, float yaw);

/* Is this citizen/The Men NPC in a fight right now? 1/0, and 0 for anything that is not one of
 * those two roles (a zombie is always a valid target and does not need asking).
 *
 * The definition, so callers do not invent their own: a live hunt (the witness state machine at
 * SILENCING / ENGAGE / PANIC), a Man that has a dispatch target it is walking to, somebody shooting,
 * or somebody hurt (health below the 100 a fresh NPC spawns with). It exists for the hammer's mini
 * tower (packages/simulation/hammer_tower.h), whose founder-set rule is "the men if the men are in
 * combat or citizens if the citizens are in combat" -- an innocent bystander must not be shot. */
int witness_ai_npc_in_combat(ServerState *s, int player_id);

/* 1 when (x,z) is inside the engine's one hardcoded "the lab is here" circle (VOXWORLD), the same
 * landmark the trespass/carry mechanics already use. Exposed so the host does not have to copy the
 * coordinate -- the bioslurry delivery rule reads it. */
int witness_ai_point_in_lab(float x, float z);

/* A live zombie's own class/level/stats (zombie_taxonomy.h), or an all-zero profile when
 * player_id is not one of this module's zombies. This is how a host reads "what did I just kill"
 * -- for the HUD, for the lab, for a reward. */
void witness_ai_zombie_profile(int player_id, ZombieProfile *out);

/* A live citizen's own life (citizen_life.h), or NULL. The spy flag and the handle live here, so a
 * host can reveal one, greet it by name, or report on it without re-deriving any of it. */
const CitizenLife *witness_ai_citizen_life(int player_id);

/* Spawns one member of The Men (npc_archetype.h's NPC_ARCHETYPE_THE_MEN -- high base_vigilance,
 * focused mood bias, already real and tested since phase 3, never actually spawned anywhere until
 * now) into a free player slot. Same shape/contract as witness_ai_spawn_citizen, sharing that
 * function's own internal spawn_human helper (witness_ai.c) -- not a duplicate implementation.
 * Returns the player slot id, or -1. */
int witness_ai_spawn_the_men(ServerState *s, int zone, int base_vigilance, int arrogance,
                              float x, float y, float z, unsigned int now_ms);

/* Wires the phone's own real WARDROBE selection (packages/common/phone.h, phase 6) into the
 * live human player's WitnessSim slot (g_sim.p[0] -- already allocated by witness_ai_reset's own
 * nplayers=1 call, previously never driven with real data; this is that hook). Idempotent, cheap
 * to call every frame the phone is open. */
void witness_ai_set_player_costume(int costume);

/* Real, live readout of the human player's own decorum meter -- witness_ai_tick's own hardcoded
 * VOXWORLD "lab" trespass circle (witness_ai.c, no LevelZone/JSON authoring exists for this scene
 * yet, same "hardcoded coordinates" precedent witness_ai_seed_voxworld_encounter's own citizen/
 * zombie placement already set) calls witness_sim_enter on the player's behalf when they cross
 * into it, which is what actually moves this number. Raw WitnessPlayer.decorum and its BAND_* per
 * witness_sim_decorum_band, respectively. */
/* The owned WitnessSim (live NPC witnesses + player slot 0) -- for mission.h to run against. */
WitnessSim *witness_ai_sim(void);
int witness_ai_player_decorum(void);
int witness_ai_player_decorum_band(void);

/* --- "wheelbarrow" -- carry a whole zombie or citizen back to your lab (founder real-time,
 * 2026-09-22: "cannon - add wheelbarrow for carrying whole zombies or citizens back to your
 * lab") ----------------------------------------------------------------------------------------
 * Real, honest scope cut: no literal wheelbarrow prop/model exists (a new 3D asset, a real,
 * separate art task) -- "wheelbarrow" is this mechanic's flavor name, the carry itself is the
 * real feature. Delivery target is the SAME hardcoded VOXWORLD "lab" trespass circle the costume
 * mechanic already uses (witness_ai.c's own WITNESS_AI_LAB_ZONE_*) -- there is no real lab scene
 * to walk into yet (BACKLOG's own "the lab" follow-up, still entirely unstarted), so this reuses
 * the one real, hardcoded "the lab is here" location this engine merge already has rather than
 * inventing a second one. */
#define WITNESS_AI_PICKUP_RADIUS 4.0f

/* Finds the nearest active citizen or zombie (spawned by this module) within
 * WITNESS_AI_PICKUP_RADIUS of (px,py,pz) and marks it carried. No-op (returns -1) if something is
 * already being carried -- one at a time, matching CTF's own real one-flag-per-team precedent
 * (local_game.h's own carried_flag_team_id). Returns the picked-up player_id, or -1. */
int witness_ai_try_pickup(ServerState *s, float px, float py, float pz, unsigned int now_ms);

/* Releases whatever is currently carried in place (no delivery credit -- that only happens by
 * walking the carried NPC into the lab circle, see witness_ai_tick's own real delivery check).
 * Safe to call when nothing is carried. */
void witness_ai_drop_carried(void);

/* The currently-carried player_id, or -1 if nothing is being carried. */
int witness_ai_carried_player_id(void);

/* Real, live count of specimens delivered to the lab circle so far this session -- the one real
 * number STATUS/LAB (the phone app UI's own still-generic screens) could show once either grows a
 * real reason to display it; not wired into either screen yet (honest, named, not this pass). */
int witness_ai_lab_deliveries(void);

/* --- cake-smash distraction (founder real-time, 2026-09-22: "if the cake gets smashed it flies
 * everywhere and causes a big distraction and distracts from heavy zombie usage") -------------
 * Halves every active citizen/The Men's effective vigilance for WITNESS_AI_DISTRACTION_MS, which
 * feeds directly into witness_rules.c's own real noticed() formula -- a zombie event elsewhere
 * during the window is genuinely less likely to be noticed. Triggered by CARGO smashing FOOD_CAKE
 * specifically (phone.h's own BP_FX_SMASH_CAKE), not eaten like the other 16 food items. */
#define WITNESS_AI_DISTRACTION_MS 8000u
void witness_ai_smash_cake(unsigned int now_ms);

/* Real, live accessor: is a distraction currently active? Test/debug + a future HUD readout. */
int witness_ai_distraction_active(unsigned int now_ms);

/* --- Zombie perception/pursuit/melee + citizen flee reactions (founder real-time, 2026-09-25:
 * "add more affordances from the big_o spec bring the game to life in shankpit as a v_0 just
 * like the most awesome visceral agency zombie fighting citizens reacting all the things") -----
 * This closes witness_ai.h's own top-doc-comment "has_target is always passed 0" and "no movement/
 * patrol/wander AI" scope cuts, for zombies and citizens specifically (The Men's own dispatch loop
 * and Giant Zombie Bug combat are each their own separate section below, same day). A zombie now
 * genuinely perceives the hero (flat (x,z)
 * radius, no line-of-sight system exists yet -- same honest boundary this file's own zone/witness
 * radius checks already accept), chases via the SAME generic accelerate()/collision pipeline
 * story_ai.c's own bots already move through (sets p->yaw/p->in_fwd, local_game.h's per-player
 * loop does the rest for any i>0 active player in MODE_STORY), and melees the hero on contact.
 * A citizen within WITNESS_AI_CITIZEN_FLEE_RADIUS of a HUNTING/FRENZIED zombie runs directly away
 * from it, the same movement pipeline, independent of (and faster-reacting than) the witness_sim
 * state-machine escalation above -- that state machine still drives the narrative (DENIAL/PANIC/
 * SILENCING), this drives what the player actually SEES the citizen's body do. */
#define WITNESS_AI_ZOMBIE_PERCEPTION_RADIUS 45.0f
/* Wander/hunger AI (MODE_ZOMBIES + MODE_SURVIVAL, founder 2026-10-04 "zombie AI isn't really working
 * ... wander around more, hunger meter and values from BIG_O"): a zombie senses the hero within
 * SENSE_BASE + SENSE_PER_ALERTNESS * zombie_effective_alertness (so mood/hunger/aggression widen it),
 * holds a lock for LOCK_MEMORY_MS after losing sight, otherwise wanders; hunger >= 0.4 biases wander
 * legs toward the hero ("scent"), and landing a hit feeds it (FEED_HUNGER). */
#define WITNESS_AI_ZOMBIE_SENSE_BASE 20.0f
#define WITNESS_AI_ZOMBIE_SENSE_PER_ALERTNESS 0.5f
#define WITNESS_AI_ZOMBIE_LOCK_MEMORY_MS 6000u
#define WITNESS_AI_ZOMBIE_FEED_HUNGER 0.3f
#define WITNESS_AI_ZOMBIE_MELEE_RANGE 3.0f
#define WITNESS_AI_ZOMBIE_ATTACK_COOLDOWN_MS 1100u
#define WITNESS_AI_ZOMBIE_MELEE_DAMAGE 14
#define WITNESS_AI_CITIZEN_FLEE_RADIUS 30.0f

/* The Men's dispatch/resolution loop (2026-09-25 follow-up, same pass) -- closes this header's own
 * long-standing "no resolution/memory-wipe loop" scope cut. A live The Men NPC now hunts down and
 * walks to the nearest SILENCING/ENGAGE citizen in its own scene within
 * WITNESS_AI_MEN_RESPONSE_RADIUS, and on arrival (WITNESS_LIVE_DISPATCH_ARRIVAL_RADIUS,
 * witness_live.h -- a real, previously-unused constant) resolves every hunting citizen in that
 * SAME zone via witness_sim_memory_wipe (witness_sim.c, phase 2, real and tested since before this
 * file existed, just never given a live caller before now). See witness_ai.c's own doc comment on
 * the dispatch loop itself for the full account. */
/* 220.0f, not a tight "nearby only" radius -- checked against the real seeded VOXWORLD encounter
 * (witness_ai_seed_voxworld_encounter): The Men are stationed guarding the lab circle at
 * (cx+110,cz), while the 4 ambient citizens sit ~75-155 units away at the encounter's own
 * spatial footprint. A tighter, "more realistic" radius would make this whole mechanic
 * invisible in the one real, live seeded encounter that exists -- same "make it real, not just
 * theoretically wired" bar the rest of this pass holds itself to. */
#define WITNESS_AI_MEN_RESPONSE_RADIUS 220.0f

/* Giant Zombie Bug combat + pain feedback (same-day follow-up, 2026-09-25) -- closes a real,
 * previously-unnamed gap: the player could already SHOOT a giant bug (generic hitscan, no role
 * exclusion, same as every other witness_ai NPC), but nothing ever fed that damage back into
 * GiantBugState.pain, so giant_bug_attack_drive/flee_drive/swarm_drive (real, PARENA-computed,
 * live since this entity type was added) never had a real input to react to, and a bug never
 * fought back or fled -- it just sat there being shot. witness_ai_tick now tracks each bug's last
 * observed health, feeds any drop into pain (a real, if approximate, "how hurt am I" proxy -- no
 * more precise damage-source hook exists yet), and drives real chase+melee (attack_drive) or real
 * retreat (flee_drive) against the hero, gated by the SAME witness_ai_bug_command_authorized "The
 * Men hold the key" check the eat-a-zombie mechanic already uses -- an unauthorized bug (no live
 * The Men NPC) stays DORMANT-equivalent for combat too, matching this whole entity's own existing
 * "leashed asset" design intent, not a new rule invented for this. */
#define WITNESS_AI_BUG_PERCEPTION_RADIUS 40.0f
#define WITNESS_AI_BUG_MELEE_RANGE 3.5f
#define WITNESS_AI_BUG_ATTACK_COOLDOWN_MS 1400u
#define WITNESS_AI_BUG_BASE_MELEE_DAMAGE 18
/* Thresholds checked empirically against the real PARENA-generated network (giant_bug_brain.c is
 * do-not-edit-by-hand, no formula to read directly) -- only hunger (ambient, giant_bug_tick) and
 * pain (new, this pass) are actually driven by anything in this file; heat_scent/ground_vibration/
 * hive_signal/light_aversion stay real, honest, always-0.0 dead fields (no heat/hive/light system
 * exists anywhere in this engine to feed them). Probed range with only those two live: a fresh
 * spawn (hunger 0.3, pain 0) reads attack=4/flee=0; hunger+pain both maxed at 1.0 tops out at
 * attack=32/flee=16. 12/6 sits inside that real reachable range -- roughly "the bug has taken
 * real, sustained damage" before it turns aggressive, not a hair-trigger. Named honestly: flee
 * never actually wins the priority check under hunger+pain alone (attack_drive dominates
 * flee_drive at every probed point) -- light_aversion is what would make flee competitive, and
 * nothing feeds it yet. The flee branch is real, live code, just not reachable from these two
 * sensors alone -- a future light/exposure system is the real, separate follow-up that would
 * change that, not a bug in this logic. */
#define WITNESS_AI_BUG_ATTACK_DRIVE_THRESHOLD 12
#define WITNESS_AI_BUG_FLEE_DRIVE_THRESHOLD 6

/* --- Giant Zombie Bugs (founder real-time, 2026-09-22: "add giant zombie bugs (feral AI units)
 * they need a totally unique value system vector based deliberately non human 64 layer hand
 * written llm" -> "use parena" -> "if they eat a strong zombie they get stronger if they eat a
 * fast zombie they get faster" -> "men are the custodians of the keys for the giant zombie feral
 * ai bugs"). See giant_bug_values.h's own doc comment for the full account -- a genuinely
 * separate entity type from the regular zombies above, its own PARENA-computed value network
 * (PARENA/stdlib/shankpit/giant_bug_brain.prn), real eat-to-grow mechanic, and a real
 * authorization gate (witness_ai_bug_command_authorized) requiring a live The Men NPC. ------- */

/* Spawns one Giant Zombie Bug into a free player slot with a fresh GiantBugState (real 1.0
 * strength/speed baseline). Same shape/contract as witness_ai_spawn_zombie. Returns the player
 * slot id, or -1. */
int witness_ai_spawn_giant_bug(ServerState *s, float x, float y, float z, unsigned int now_ms);

/* "The Men are the custodians of the keys" -- true only while at least one live The Men NPC is
 * active. witness_ai_tick's own real per-tick loop gates giant-bug hunting/eating on this. */
int witness_ai_bug_command_authorized(void);

/* Test/debug accessors: the current, real, live strength/speed of the giant bug at this
 * player_id (grows permanently from giant_bug_eat_zombie), or -1.0f if player_id doesn't resolve
 * to an active giant bug spawned by this module. */
float witness_ai_bug_strength(int player_id);
float witness_ai_bug_speed(int player_id);

/* --- Pheromone command tool going live (founder real-time, 2026-10-08: "continue full game") --
 * see this header's own top doc comment for the full account. Throws a marker along player_id's
 * own current facing, WITNESS_AI_PHEROMONE_THROW_RANGE ahead (witness_ai.c). Self-rate-limited
 * per player_id -- safe to call every tick a player's own input flag (protocol.h's in_pheromone)
 * is set, no caller-side edge-trigger bookkeeping needed. Returns 1 if a marker was actually
 * thrown, 0 if on cooldown or player_id doesn't resolve to an active, alive player. */
int witness_ai_try_throw_pheromone(ServerState *s, int player_id, unsigned int now_ms);

/* Renderer view of one pheromone canister (slot i in 0..3): position, tumble angle, a short motion
 * trail (oldest first), whether it has come to rest, and the radius zombies can smell it from.
 * Returns 0 if that slot has nothing live. */
typedef struct {
    float x, y, z, spin, age_s, detect_radius;
    int landed, trail_n;
    float trail[10][3];
} WitnessAiPheromoneView;
int witness_ai_pheromone_view(int i, WitnessAiPheromoneView *out);
/* Milliseconds until this player can throw again (0 = ready), for the HUD. */
unsigned int witness_ai_pheromone_cooldown_ms(int player_id, unsigned int now_ms);

/* --- a recorded crowd (bigo_tape.h) -------------------------------------------------------------------------------------
 * While a tape plays nobody here thinks: what each slot is comes off the tape, and every question below answers from that. */
typedef struct {
    int role1;                  /* WITNESS_AI_ROLE_* + 1: 0 = nobody of ours */
    int strain, owner, cls, prey;
    float hunger;
    CitizenAvatar avatar;
} WitnessAiPuppet;
void witness_ai_puppets(int on);                             /* on: all nobody; off: the living again */
WitnessAiPuppet *witness_ai_puppet(int player_id);           /* to write what it is; NULL = no such slot, or not on */
void witness_ai_look(int player_id, WitnessAiPuppet *out);   /* what the living are, to write down */
void witness_ai_puppet_scent(int i, const WitnessAiPheromoneView *v, unsigned int cooldown_ms);   /* v NULL: nothing there; i -1: only the cooldown */

/* --- the lure that feeds, and the thrower's fading memory (founder 2026-10-31) ------------------
 * "the zombies dont seem to respond to ferimone balls it should make them hungry and somewhat
 * aggressive also it should guide them to the spot also they should attack the player and the
 * citizens when they are hungry or aggressive there should be some threshold where they dont
 * attack you if your pherimone caused their hunger and agression but that should be like a fading
 * memory your zombies wont attack you at first but they forget pretty quick and they will target
 * you for the next snack after your window runs out so you need to be intentional with your
 * phermone balls"
 *
 * A marker used to do exactly one thing: redirect the steering of a zombie that had no hero lock.
 * It now does three. It FEEDS whoever comes to it -- hunger and aggression climb while a zombie is
 * steering to a canister, so a lure genuinely makes a horde dangerous instead of merely moving it,
 * and the "hungry or aggressive -> go eat somebody" rule (zombies_pheromone_should_hunt, PARENA)
 * then has something real to act on. It stays the target until the zombie arrives. And the zombie
 * that took YOUR canister is barred from eating YOU for WITNESS_AI_PHEROMONE_GRACE_MS -- a real
 * countdown, not a mood: when it expires the very hunger your canister created sends the zombie
 * back for you. That window covers the thrower ONLY. Citizens and other zombies were never
 * spared, so a lured horde eats the neighbourhood and remembers you late -- which is the whole
 * reason the throw has to be deliberate. The bar itself is zombies_pheromone_spares_thrower
 * (PARENA), see that rule's own comment for why both halves of it must hold. */
#define WITNESS_AI_PHEROMONE_GRACE_MS 9000u          /* how long a recruited zombie remembers you */
#define WITNESS_AI_PHEROMONE_HUNGER_PER_SEC 0.40f    /* what standing at your canister feeds it */
#define WITNESS_AI_PHEROMONE_AGGRESSION_PER_SEC 0.30f
/* Breach-vs-route: a zombie only ploughs into a wall it MEANS to break when its current target is
 * this close; further out it routes around the building the way a citizen already does. Without
 * this the whole horde walked the straight line into a face and clawed from 100 m out. */
#define WITNESS_AI_ZOMBIE_BREACH_TARGET_RANGE 70.0f

/* Milliseconds of thrower-immunity this zombie still has (0 = none left, it has forgotten you).
 * Test/debug + a future HUD readout, same convention as witness_ai_pheromone_cooldown_ms. */
unsigned int witness_ai_zombie_grace_ms(int player_id, unsigned int now_ms);

/* Host-set bonus added to every freshly-recruited marker's window. The phone's own tech tree
 * (BP_APP_TECHTREE's PHEROMONE IMMUNITY line, packages/common/phone.h) buys this at +2000 ms per
 * level, five levels deep, and the host pushes the total here the moment a level is bought -- so
 * a player's upgrade is felt on the very next canister, not after a reload. Deliberately not reset
 * by witness_ai_reset: it is a player's upgrade, not population state. */
void witness_ai_set_pheromone_grace_bonus_ms(unsigned int ms);
unsigned int witness_ai_pheromone_grace_bonus_ms(void);
/* This zombie's current aggression meter (0..1), -1 if player_id isn't a zombie. The sibling of
 * witness_ai_zombie_hunger, needed because both now independently make a zombie hunt. */
float witness_ai_zombie_aggression(int player_id);

/* Hunger infighting (MODE_ZOMBIES/MODE_SURVIVAL): a zombie whose hunger reaches
 * WITNESS_AI_ZOMBIE_STARVING_HUNGER with the hero out of sense turns on the nearest zombie,
 * citizen or Man in range and bites; whoever it bites fights back. 1 = this zombie is hunting prey. */
#define WITNESS_AI_ZOMBIE_STARVING_HUNGER 0.70f
#define WITNESS_AI_ZOMBIE_PREY_RADIUS 45.0f
#define WITNESS_AI_ZOMBIE_PREY_DAMAGE 16
#define WITNESS_AI_ZOMBIE_PREY_FEED 0.06f /* per bite: a meal is many bites, not one */
#define WITNESS_AI_MEN_FIGHT_RADIUS 14.0f
#define WITNESS_AI_MEN_MELEE_DAMAGE 22
int witness_ai_zombie_has_prey(int player_id);
int witness_ai_zombie_prey(int player_id);              /* the slot of who it is after instead of the hero, 0 = nobody */


/* A citizen's own body and wardrobe (citizen_avatar.h), built from the persona citizen_life_roll
 * just rolled -- so the citizen LOOKS like the way it plays, and can be rebuilt identically from
 * the same seed. Returns NULL if player_id doesn't resolve to an active citizen spawned by this
 * module. */
const CitizenAvatar *witness_ai_citizen_avatar(int player_id);
/* PEOPLE (founder 2026-12-25: "can we unify our citizens? ... our zombies could be all evolutions of real citizens"). There is one kind of
 * person. This is who number `who` is, dressed for a job (CITIZEN_JOB_*): a fare at the kerb, somebody at a desk, whoever a zombie was */
void witness_ai_person(unsigned int who, int job, CitizenAvatar *out);
/* what somebody looks like, or looked like before they turned: a citizen, one of The Men, a zombie; NULL = neither */
const CitizenAvatar *witness_ai_looks(int player_id);
/* that very person into the street, or up again as one of the dead (where they fell, in their own clothes). The slot, or -1 */
int witness_ai_spawn_person(ServerState *s, const CitizenAvatar *who, float x, float y, float z, float yaw, unsigned int now_ms);
int witness_ai_spawn_turned(ServerState *s, const CitizenAvatar *who, float x, float y, float z, float yaw, unsigned int now_ms);
int witness_ai_poll_turned(void);                      /* the slot of one who has just got up, oldest first; 0 = no more */
void witness_ai_set_prey(int zombie_id, int victim_id, unsigned int until_ms);      /* that one, until then */
void witness_ai_startle(const ServerState *s, int player_id, float from_x, float from_z, unsigned int now_ms);   /* a citizen runs from there now */
int witness_ai_running(int player_id);                 /* 1: a citizen who runs from the dead now */
int witness_ai_buddy(int player_id);                   /* who a citizen is out with: a slot, 0 = nobody */
#define WITNESS_AI_ANIM_TALK 3                         /* PlayerState.anim_override of somebody who talks */


/* The citizens' DEADWEIGHT ladder (dw_ladder.h), or NULL before the population exists. The player's
 * own end of it: dw_ladder_pending_for(ladder, your_player_id) is a challenge waiting to be
 * answered, and dw_ladder_accept(ladder, slot, now) plays it and records the result. */
DwLadder *witness_ai_deadweight(void);

/* A citizen's display name for a player id ("" when that pid is not a citizen). The ladder speaks in
 * pids and member indices; a screen speaks in people, and this is the only place the two meet --
 * dw_play.h deliberately has no names of its own. */
const char *witness_ai_citizen_name(int player_id);

#endif
