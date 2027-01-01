/* packages/reflux/reflux_runtime.h -- REFLUX, SHANKPIT's own real cross-mod/cross-object pub/sub
 * layer (S485, founder real-time: "all of these things proximity sensor button push looking a
 * certain way - these are all events that can be subscribed to for the designers to bring life
 * into the world - i want to follow the pub sub model ... we need to use the same pub sub mod as
 * ECOWAR" -> "bring in the ecowar pub sub mod" -> "but keep all of the code in shankpit"). A real,
 * native port of ECOWAR/packages/reflux/reflux_runtime.h (EMILY/BACKLOG.md SECTION 380/381) --
 * same API, same ABI, same PARENA stdlib file (stdlib/reflux/reflux.prn is already engine-
 * agnostic, a thin FFI shim over reflux_host_*), zero cross-repo dependency: this is SHANKPIT's
 * OWN copy of the runtime, with SHANKPIT's own log and SHANKPIT's own action-type constants,
 * matching the founder's own explicit "keep all of the code in shankpit" instruction.
 *
 * Real, checked-first constraint this design works within (same one ECOWAR's own doc names): VS0
 * (PARENA's current compiler) has no function pointers or closures -- a true push-callback/
 * subscriber-list dispatch table isn't buildable at the language level today. What's real and
 * buildable: a single, shared, append-only action log any mod (or, here, any native C
 * dispatcher/subscriber) can DISPATCH into and any OTHER one can POLL from, tracking its own
 * last-seen cursor. This is real, genuine inversion of control even without closures: a
 * dispatcher (a button) never needs to know who, if anyone, is listening; a subscriber (a door, a
 * vent, a bridge) never needs the dispatcher to know it exists -- the only real connection is the
 * shared log and an agreed-upon action-type constant, the same "both sides hardcode the same
 * literal, documented cross-reference" pattern protocol.h's own wire constants already use.
 *
 * Founder's own worked example, verbatim: "the bridge listens for a button the button has no idea
 * the bridge exists" -- REFLUX_ACTION_BUTTON_PRESSED is exactly that: dispatched once, by ID, by
 * whatever pressed a button; any number of subscribers (a door, a bridge rig, an NPC's own
 * scripted reaction) can independently poll for it filtered to that same button ID, with zero
 * coupling to each other or to the button itself beyond the shared action-type+ID convention.
 */
#ifndef SHANKPIT_REFLUX_RUNTIME_H
#define SHANKPIT_REFLUX_RUNTIME_H

/* Real, named action types every SHANKPIT dispatcher/subscriber pair agrees on by convention.
 * Payload convention (a, b, c) is per-action-type, documented at each dispatch site -- REFLUX
 * itself has no schema beyond the 3 raw I32 scalars (VS0's own scalar-only ABI). */

/* Dispatched by the button-interact handler (packages/simulation/story_buttons.h) on a real,
 * edge-triggered BTN_USE press within range of a placed button's own box. Payload: a = the
 * button's own author-assigned button_id, b = the pressing player's id, c unused (0). */
#define REFLUX_ACTION_BUTTON_PRESSED 1

/* Real, named, NOT YET DISPATCHED anywhere (S485 follow-up, proximity sensors -- founder
 * real-time: "sometimes they will open doors to fake motion detector doors - but mainly
 * proximity detection will be to queue events that drive the story"). Reserved here now so the
 * action-type numbering is stable once a real dispatcher lands, matching how REFLUX_ACTION_
 * BUTTON_PRESSED's own payload convention was documented before its first real subscriber
 * existed. Payload (once built): a = sensor_id, b = player_id, c unused (0). */
#define REFLUX_ACTION_PROXIMITY_ENTER 2
#define REFLUX_ACTION_PROXIMITY_EXIT  3

/* Real, named, NOT YET DISPATCHED anywhere (S485 follow-up, gaze/look-at triggers -- founder
 * real-time, citing Half-Life's own scripted_sequence: "half life would script certain scripted
 * sequences to only trigger when the player actually looks at the subject that is part of the
 * action"). Payload (once built): a = subject_id, b = player_id, c = dwell_ms (how long the
 * player had been looking when the threshold fired). */
#define REFLUX_ACTION_LOOK_AT 4

/* TYLER VALHANNA cold open (S536, episodes/vh01_valhanna_coldopen.md), packages/simulation/
 * tyler_coldopen.c -- dispatched once per scripted-sequence beat transition (Tyler/Hana wake,
 * Tyler reaches the printer, Hana pleads, Tyler feeds the paper back in, Tyler hits the button,
 * ...). This is the real "script it in with REFLUX" mechanism: the coordinator that drives
 * story_ai_trigger_scripted never knows or cares who's listening, and the client-side subtitle
 * renderer (apps/lobby/src/main.c) never knows or cares who dispatched it -- same dispatcher-
 * never-knows-the-subscriber shape REFLUX_ACTION_BUTTON_PRESSED already established. Payload:
 * a = beat id (see TylerBeat enum, tyler_coldopen.h), b/c unused (0). */
#define REFLUX_ACTION_TYLER_BEAT 5

/* BIG_O engine merge phase 6 (EMILY/BACKLOG.md SECTION 536) -- real world-clock events, dispatched
 * by packages/simulation/world_alert_bridge.c on every real day_night_clock (phase 1) phase/
 * weather transition, matching PARENA/stdlib/shankpit/world_alerts_mod.prn's own expected action-
 * type numbering (copied verbatim from BIG_O's stdlib/big_o/world_alerts_mod.prn, which reserves
 * 103/104 for a zombie population). Payload: PHASE_CHANGED a=old phase b=new phase c=day number;
 * WEATHER_CHANGED a=old weather b=new weather c=0. */
#define REFLUX_ACTION_PHASE_CHANGED 101
#define REFLUX_ACTION_WEATHER_CHANGED 102

/* MODE_ZOMBIES/MODE_SURVIVAL population events -- founder real-time, 2026-10-08: "bring in all
 * the BIG_O affordances into shankpit zombies... we need it all evented with reflux" (no
 * smartphone bridge exists yet for this population -- unlike world_alert_bridge.c's own real
 * phone_notify consumer, there is deliberately no *_bridge.c here yet, same "the button has no
 * idea the bridge exists" shape, just with no real subscriber built so far). Dispatched directly
 * from packages/simulation/witness_ai.c at the real moment each state change happens, not by
 * polling a diff each tick (ZOMBIE_SPAWNED: witness_ai_spawn_zombie; ZOMBIE_HARVESTED: the
 * per-zombie tick loop's own STATE_DEAD edge, once per corpse; ZOMBIE_MOOD_ESCALATED: the same
 * tick loop's own mood edge, the instant a zombie crosses into witness_live_zombie_is_
 * witnessable_event(); WITNESS_ESCALATED: the citizen-witnessing loop's own state edge, the
 * instant a human crosses into {WS_SILENCING, WS_ENGAGE} -- the same real, reachable threshold
 * the dispatch loop right below it already uses to send The Men, not BIG_O/core/avian_live.h's
 * own literal WS_COMPROMISED threshold, which is unreachable from this call site: witness_live.h
 * always passes compromised=0, and witness_rules.c's generated witness_state()/npc_next_state()
 * only ever return WS_COMPROMISED when compromised==1). These were reserved-but-unused here until this
 * change -- SHANKPIT's own MODE_ZOMBIES population (witness_ai.c) now exists where the original
 * comment said it didn't. */
#define REFLUX_ACTION_ZOMBIE_SPAWNED 103        /* a = zombie's player_id, b/c unused (0) */
#define REFLUX_ACTION_ZOMBIE_HARVESTED 104      /* a = player_id, b = final ZombieMood, c unused */
#define REFLUX_ACTION_ZOMBIE_MOOD_ESCALATED 105 /* a = player_id, b = new ZombieMood (>=HUNTING), c unused */
#define REFLUX_ACTION_WITNESS_ESCALATED 106     /* a = citizen player_id, b = new WS_* state, c unused */

/* Same MODE_ZOMBIES/MODE_SURVIVAL population, continuing the 2026-10-08 "evented with reflux" pass
 * into the two entity families the first round named as still-open (witness_ai.h's own top doc
 * comment, EMILY/BACKLOG.md #4450): Giant Zombie Bug and The Men. Dispatched directly from
 * packages/simulation/witness_ai.c at the real moment each happens (GIANT_BUG_ATE_ZOMBIE: the
 * giant-bug tick loop's own real eaten_zi>=0 branch; MEN_DISPATCHED: the real edge where a Man
 * acquires a NEW hunt target it didn't have last tick, tracked per-Man so a Man that's still
 * chasing the same target doesn't re-fire every tick; MEN_RESOLVED: the dispatch/resolution loop's
 * own real resolved_count>0 branch). First real subscriber: packages/simulation/
 * zombies_hud_bridge.c (phase 8), which also finally gives REFLUX_ACTION_ZOMBIE_MOOD_ESCALATED/
 * WITNESS_ESCALATED above their first real consumer too -- see that file's own doc comment. */
#define REFLUX_ACTION_GIANT_BUG_ATE_ZOMBIE 107  /* a = bug player_id, b = eaten zombie's player_id, c unused */
#define REFLUX_ACTION_MEN_DISPATCHED 108        /* a = The Men player_id, b = target citizen player_id, c unused */
#define REFLUX_ACTION_MEN_RESOLVED 109           /* a = The Men player_id, b = resolved_count, c = zone */

/* Pheromone command tool (BIG_O/NORTHSTAR.md section 10, "tactical pheromone arrays... paint a
 * target") going live in MODE_ZOMBIES/MODE_SURVIVAL (2026-10-08, same-day continuation after the
 * REFLUX_ACTION_MEN_RESOLVED pass above). Dispatched from witness_ai_try_throw_pheromone the
 * instant a player's own throw is accepted (not rate-limited away by its own cooldown). Not in
 * zombies_awareness_rules.prn's 105-109 "should ping the HUD" range on purpose -- this is the
 * THROWING player's own deliberate action, not a new fact about the world noticing THEM, so it
 * never feeds the awareness compass/intensity readout that event family drives. */
#define REFLUX_ACTION_PHEROMONE_THROWN 110      /* a = thrower player_id, b = marker slot index, c unused */

/* The basement's shadow war (BIG_O/NORTHSTAR.md Sec.1/4; SHANKPIT docs2/specs/
 * BIGO_ENGINE_MERGE_NORTHSTAR.md Sec.3's own "entirely unstarted" gap) resolving a battle --
 * dispatched from shadow_war_deploy the instant a deterministic bot battle finishes (win, loss
 * or draw), matching every other meaningful-event-gets-a-REFLUX-action precedent in this file.
 * No subscriber yet -- same honest "reserved for a future HUD/league consumer" shape
 * REFLUX_ACTION_ZOMBIE_SPAWNED carried before zombies_hud_bridge.c became its first real one. */
#define REFLUX_ACTION_SHADOW_WAR_RESOLVED 111    /* a = player_id, b = SHADOW_WAR_RESULT_*, c = new elo */

/* The horse actors (packages/simulation/local_game.h's horse section, horse_api.h, horse_sync.h).
 * Founder real-time: "actors should be goal oriented... ensure it all syncs to the network via
 * reflux so other mods can interact". A horse is an actor with its own afternoon (graze, wander,
 * idle, go home, bolt), and every meaningful thing that happens to it is dispatched at the real
 * moment it happens -- by the tick, not by a diff -- exactly like the zombie population's own
 * family above. Payload conventions are per-action and fixed here so a mod on the other side of
 * the network agrees on them without reading the dispatcher.
 *
 * These are the first family with a real WIRE bridge (PACKET_HORSE_EVENTS + horse_sync.h): a
 * subscriber on a client sees a horse mounted on the server. horse_sync_apply_events validates the
 * type against reflux_action_is_horse before re-dispatching, so relayed rows can never fake an
 * unrelated event (a button press, a shadow war) on the receiving peer. */
#define REFLUX_ACTION_HORSE_SPAWNED 112          /* a = horse slot, b = scene_id, c = skin */
#define REFLUX_ACTION_HORSE_MOUNTED 113          /* a = horse slot, b = rider player_id, c unused */
#define REFLUX_ACTION_HORSE_DISMOUNTED 114       /* a = horse slot, b = rider player_id, c = speed milli */
#define REFLUX_ACTION_HORSE_JUMPED 115           /* a = horse slot, b = stamina after, c = jump vy milli */
#define REFLUX_ACTION_HORSE_FED 116              /* a = horse slot, b = carrots left, c = stamina after */
#define REFLUX_ACTION_HORSE_BLOWN 117            /* a = horse slot, b/c unused (0,0) */
#define REFLUX_ACTION_HORSE_GOAL_CHANGED 118     /* a = horse slot, b = HORSE_GOAL_*, c = duration ms */
#define REFLUX_ACTION_HORSE_STARTLED 119         /* a = horse slot, b = the player that spooked it */
/* A pile landed (packages/simulation/horse_poop.h). The event is for mods that want to REACT to a
 * drop; the pile itself travels as state (PACKET_HORSE_PILES), because a client that missed this
 * row still has to draw the paddock correctly. */
#define REFLUX_ACTION_HORSE_POOPED 120           /* a = horse slot, b = pile slot, c = lifetime ms */

#define REFLUX_ACTION_HORSE_FIRST REFLUX_ACTION_HORSE_SPAWNED
#define REFLUX_ACTION_HORSE_LAST  REFLUX_ACTION_HORSE_POOPED

/* Is this action type part of the horse family? The one predicate both the relay (horse_sync.h) and
 * any mod's own poll use, so the family's boundaries exist in exactly one place. */
static inline int reflux_action_is_horse(int action_type) {
    return action_type >= REFLUX_ACTION_HORSE_FIRST && action_type <= REFLUX_ACTION_HORSE_LAST;
}

/* MODE_ZOMBIES citizen bodies (packages/simulation/citizen_actor.h). Founder real-time: "lets make
 * the citizens in zombie mode more dynamic have them be able to jump ... crouch slide and slide
 * jump also wield weapons". Dispatched from citizen_actor_tick at the moment each thing happens --
 * a jump leaves the ground, a slide is entered, a slide becomes a jump, a weapon is drawn, a shot
 * is taken -- so a mod can watch a citizen fight without polling its PlayerState.
 *
 * RELAYED, not host-local: the dedicated server drains this family past an absolute cursor and
 * ships it as PACKET_CITIZEN_EVENTS (packages/simulation/citizen_sync.h), and each client
 * re-dispatches the rows into its own log. There is no citizen STATE packet, on purpose -- a
 * citizen's body is a PlayerState and already travels in the ordinary snapshot, so only the FACT
 * needs to cross the wire. Arriving rows are untrusted; reflux_action_is_citizen is the bound. */
#define REFLUX_ACTION_CITIZEN_JUMPED 121        /* a = citizen player_id, b = dist to threat milli, c = speed milli */
#define REFLUX_ACTION_CITIZEN_SLID 122          /* a = citizen player_id, b = speed milli, c unused */
#define REFLUX_ACTION_CITIZEN_SLIDE_JUMPED 123  /* a = citizen player_id, b = dist to threat milli, c = speed milli */
#define REFLUX_ACTION_CITIZEN_WIELDED 124       /* a = citizen player_id, b = WPN_*, c = dist to threat milli */
#define REFLUX_ACTION_CITIZEN_FIRED 125         /* a = citizen player_id, b = dist to threat milli, c = WPN_* */
/* The fight plan's own three moves (PARENA citizen_actor_rules.prn): a claw inside reach, hurt enough
 * to stop trading shots, hurt enough to leave. A mod that wants to react to a citizen defending
 * itself needs these as much as it needs the jump. */
#define REFLUX_ACTION_CITIZEN_DODGED 126        /* a = citizen player_id, b = dist to threat milli, c = +/-1 side */
#define REFLUX_ACTION_CITIZEN_TOOK_COVER 127    /* a = citizen player_id, b = dist to threat milli, c = health milli */
#define REFLUX_ACTION_CITIZEN_RETREATED 128     /* a = citizen player_id, b = health milli, c = dist to threat milli */

#define REFLUX_ACTION_CITIZEN_FIRST REFLUX_ACTION_CITIZEN_JUMPED
#define REFLUX_ACTION_CITIZEN_LAST  REFLUX_ACTION_CITIZEN_RETREATED

/* Is this action type part of the citizen family? One predicate in one place, the same shape
 * reflux_action_is_horse uses, so a future relay validates against the family rather than
 * re-listing its members. */
static inline int reflux_action_is_citizen(int action_type) {
    return action_type >= REFLUX_ACTION_CITIZEN_FIRST && action_type <= REFLUX_ACTION_CITIZEN_LAST;
}

/* Levels: untrusted WASM modules the level shell runs inside the world (T0, founder real-time
 * 2026-11-08: "Boot the SHANKPIT world plus BRAWLPIT as WASM, BRAWLPIT in the foreground. Shift+M
 * toggles to the world view and pauses BRAWLPIT."; contract docs/T0_LEVEL_WASM_CONTRACT.md section 2).
 * Two RESERVED families, so the trust boundary is one range check rather than a list of members:
 *
 *   1000-1099  level lifecycle. Dispatched ONLY by the host's level manager (trusted). A module's
 *              reflux_host_dispatch import refuses this whole range, so untrusted code can never
 *              fake "level closed" or "level loaded" to another mod.
 *   1100-1199  BRAWLPIT's own family: the only types the BRAWLPIT module's dispatch import accepts.
 *
 * FIRST/LAST here bound the reserved range, which is wider than the members defined so far (unlike the
 * horse and citizen families, whose FIRST/LAST are their first and last members): a new member needs
 * no change to the check a relay or the import bridge makes. Lifecycle payload a is always the level
 * id; BRAWLPIT is level 1. A mod polls these exactly like any other row. */
#define REFLUX_LEVEL_BRAWLPIT 1                  /* level id, lifecycle payload a */

#define REFLUX_ACTION_LEVEL_LOADED 1000          /* a = level id, b = level_api(), c = generation (1 = first load) */
#define REFLUX_ACTION_LEVEL_SHOWN 1001           /* a = level id: the level is in the foreground */
#define REFLUX_ACTION_LEVEL_HIDDEN 1002          /* a = level id: the world is in the foreground (Shift+M) */
#define REFLUX_ACTION_LEVEL_CLOSED 1003          /* a = level id, b = 0 the player closed it (Shift+X), 1 a trap */
#define REFLUX_ACTION_LEVEL_LOAD_FAILED 1004     /* a = level id, b = REFLUX_LEVEL_FAIL_* stage, c = wh_status (0 = the call ran, its answer was refused) */
#define REFLUX_ACTION_LEVEL_SWAPPED 1005         /* a = level id, b = generation: a recompiled module took over */

/* LEVEL_LOAD_FAILED payload b: the step that refused the module */
#define REFLUX_LEVEL_FAIL_READ 1                 /* the .wasm file is missing or unreadable */
#define REFLUX_LEVEL_FAIL_BIND 2                 /* instantiate, an import, or an export (wrong name or signature) */
#define REFLUX_LEVEL_FAIL_API 3                  /* level_api() is not the surface this host speaks */
#define REFLUX_LEVEL_FAIL_ENTER 4                /* level_enter() returned nonzero, or trapped */

#define REFLUX_ACTION_LEVEL_FIRST 1000
#define REFLUX_ACTION_LEVEL_LAST  1099

#define REFLUX_ACTION_BP_MATCH_STARTED 1100      /* a = mode (0 vs CPU, 1 local 2P, 2 free-for-all, 3 practice), b = stage id, c = fighters */
#define REFLUX_ACTION_BP_MATCH_ENDED 1101        /* a = winner slot (-1 none), b = sim frames, c = mode */
/* a fighter with a move set of its own is in the roster (DevQuest bigo.400 "Add a Fighter", the design doc's
 * brawlpit.character.added). Dispatched once per level instance, on its first tick, for every fighter whose move
 * set AND animation set differ from every other fighter's (PARENA stdlib/brawlpit/bp_data.prn own-moveset?);
 * fighters that differ only in stats are never announced. a = fighter id, b = move slots (of 6) in which it
 * differs from the fighter nearest to it, c = roster size. */
#define REFLUX_ACTION_BP_CHARACTER_ADDED 1102

#define REFLUX_ACTION_BP_FIRST 1100
#define REFLUX_ACTION_BP_LAST  1199

/* The level manager's own family: never accepted from a module. */
static inline int reflux_action_is_level(int action_type) {
    return action_type >= REFLUX_ACTION_LEVEL_FIRST && action_type <= REFLUX_ACTION_LEVEL_LAST;
}

/* BRAWLPIT's family: the bound the BRAWLPIT module's dispatch import enforces. */
static inline int reflux_action_is_brawlpit(int action_type) {
    return action_type >= REFLUX_ACTION_BP_FIRST && action_type <= REFLUX_ACTION_BP_LAST;
}

/* 1200-1299: groove combat (founder 2026-11-18: "smooth criminal style fighting ... all reflux powered"). The rules
 * are PARENA (stdlib/shankpit/groove_combat_rules.prn); packages/simulation/groove_combat.h dispatches these. Every
 * move a fighter starts, every hit, every combo step and every freeze is on the log, so a HUD, a crowd, a scorer or
 * a level script reacts to the fight without touching the combat code. Move ids are GC_MOVE_*, grades GC_GRADE_*. */
#define REFLUX_ACTION_COMBAT_FIRST 1200
#define REFLUX_ACTION_COMBAT_MOVE_STARTED 1200   /* a = player_id, b = GC_MOVE_*, c = GC_GRADE_* (0 off, 1 good, 2 perfect) */
#define REFLUX_ACTION_COMBAT_HIT 1201            /* a = attacker player_id, b = victim player_id, c = damage dealt */
#define REFLUX_ACTION_COMBAT_COMBO 1202          /* a = player_id, b = combo count (>= 2), c = style after */
#define REFLUX_ACTION_COMBAT_FREEZE 1203         /* a = player_id, b = fighters staggered, c = style spent */
#define REFLUX_ACTION_COMBAT_EVADED 1204         /* a = evader player_id, b = attacker player_id, c = GC_MOVE_* evading */
#define REFLUX_ACTION_COMBAT_KNOCKDOWN 1205      /* a = attacker player_id, b = victim player_id, c = GC_MOVE_* */
#define REFLUX_ACTION_COMBAT_RANK_CHANGED 1206   /* a = player_id, b = rank (0 D .. 6 SSS), c = style */
#define REFLUX_ACTION_COMBAT_SYNC_LOCKED 1207    /* a = player_id, b = BPM x10, c = tap confidence x1000 (the knife sync device) */
#define REFLUX_ACTION_COMBAT_SYNC_EXPIRED 1208   /* a = player_id, b = BPM x10 that lapsed, c unused */
#define REFLUX_ACTION_COMBAT_BPM_DETECTED 1209   /* a = source id (a deck), b = BPM x10, c = confidence x1000 */
#define REFLUX_ACTION_COMBAT_LAST 1299

static inline int reflux_action_is_combat(int action_type) {
    return action_type >= REFLUX_ACTION_COMBAT_FIRST && action_type <= REFLUX_ACTION_COMBAT_LAST;
}

/* 2000-2999: RESERVED for the Collection of Value (founder's WoW Forever addons, 2026-11-13). Not dispatched
 * by this host; reserved here so no SHANKPIT family is ever numbered into it and a relay between hosts never
 * sees two meanings for one type. Ten types per addon number 1..100 (addon n: 2000 + (n-1)*10 .. +9); the
 * definition and its tests live in PARENA/stdlib/collection/ids.prn. */
#define REFLUX_ACTION_COLLECTION_FIRST 2000
#define REFLUX_ACTION_COLLECTION_LAST  2999

static inline int reflux_action_is_collection(int action_type) {
    return action_type >= REFLUX_ACTION_COLLECTION_FIRST && action_type <= REFLUX_ACTION_COLLECTION_LAST;
}

/* 3070-3079: Self Found (the Collection's transaction tracker, PARENA/stdlib/collection/selffound.prn). 3070/3071
 * are dispatched inside WoW; 3072-3075 are the Collection feed, which packages/collection/ (the stream overlay)
 * dispatches into THIS host. Outside 2000-2999 because Self Found has no spec addon number (BOARD.md "Extra REFLUX
 * ranges"). */
#define REFLUX_ACTION_SELFFOUND_FIRST 3070
#define REFLUX_ACTION_SELFFOUND_LAST  3079

static inline int reflux_action_is_selffound(int action_type) {
    return action_type >= REFLUX_ACTION_SELFFOUND_FIRST && action_type <= REFLUX_ACTION_SELFFOUND_LAST;
}

/* 1200-1219: chat channels (WoW-style; SHANKPIT as the telepresence app, packages/chat/). 1200 message, 1201 joined,
 * 1202 left, 1203 notice (client), 1204 routed (server), 1205 a General line queued for the global bridge, 1206 lines
 * shown from another world (server; PARENA/stdlib/shankpit/chat_bridge_rules.prn). Payloads are in
 * PARENA/stdlib/shankpit/chat_channel_rules.prn (rx-chat-*). Text never rides REFLUX: a row's c is the seq of a
 * text the chat client holds. */
#define REFLUX_ACTION_CHAT_FIRST   1200
#define REFLUX_ACTION_CHAT_MESSAGE 1200
#define REFLUX_ACTION_CHAT_JOINED  1201
#define REFLUX_ACTION_CHAT_LEFT    1202
#define REFLUX_ACTION_CHAT_NOTICE  1203
#define REFLUX_ACTION_CHAT_ROUTED  1204
#define REFLUX_ACTION_CHAT_LAST    1219

static inline int reflux_action_is_chat(int action_type) {
    return action_type >= REFLUX_ACTION_CHAT_FIRST && action_type <= REFLUX_ACTION_CHAT_LAST;
}

/* 3200-3299: DEVQUEST, the in-engine quest log that teaches the engine (packages/devquest/devquest.h, 2026-12-17).
 * The quest engine dispatches 3200-3203 itself; quests complete on ANY action type, these included. 3210+ are
 * engine moments that exist only so a quest can be completed by them (dispatched at the real moment, documented
 * at the dispatch site). An id below that is RESERVED has no dispatcher yet: the quest that waits on it is a
 * feature quest, and wiring the dispatcher is how you finish it. */
#define REFLUX_ACTION_DEVQUEST_FIRST 3200
#define REFLUX_ACTION_QUEST_STARTED 3200      /* a = quest index, b/c unused */
#define REFLUX_ACTION_QUEST_COMPLETED 3201    /* a = quest index, b = elapsed seconds since it started, c unused */
#define REFLUX_ACTION_QUEST_PUBLISHED 3202    /* a = quest index: a quest file appeared that was not there at boot */
#define REFLUX_ACTION_QUEST_LOG_OPENED 3203   /* a = 1 opened, 0 closed (the J journal) */
#define REFLUX_ACTION_ORB_RAN 3210            /* a = Orb slot, b = 1 the script compiled and ran, 0 it did not */
#define REFLUX_ACTION_ZOMBIE_HEARD_NOISE 3220 /* RESERVED: a = zombie player_id, b = noise source player_id, c = loudness */
#define REFLUX_ACTION_GFD_LOGGED_IN 3230      /* RESERVED: a = player_id, b = GFD scene_id */
#define REFLUX_ACTION_BOOK_WRITTEN 3231       /* RESERVED: a = player_id, b = page count */
#define REFLUX_ACTION_DEV_SERVER_READY 3240   /* a = UDP port the --dev server answered on, b = its pid (shank_lobby --dev) */
#define REFLUX_ACTION_MOD_FORKED 3241         /* RESERVED: a = player_id, b = new mod index */
/* the LAB terminal (packages/labterm): a sandbox shell inside the game, and a second server to test against */
#define REFLUX_ACTION_LAB_TERMINAL_OPENED 3250 /* a = 1 the first time this session, 0 after; b = shell pid */
#define REFLUX_ACTION_LAB_SERVER_UP 3251       /* a = UDP port that came up (the sandbox server, 6972 by default) */
#define REFLUX_ACTION_LAB_SERVER_DOWN 3252     /* a = UDP port that went away */
#define REFLUX_ACTION_LAB_JOINED 3253          /* this client joined a server with --join: a = port, b = my client id */
#define REFLUX_ACTION_DEVQUEST_LAST 3299

static inline int reflux_action_is_devquest(int action_type) {
    return action_type >= REFLUX_ACTION_DEVQUEST_FIRST && action_type <= REFLUX_ACTION_DEVQUEST_LAST;
}

/* 1300-1399: engine scenes (host only). Quest 24 "Open Scenes" (quests/bigo.510.open-scenes.quest) replaces the #define
 * scene ids in protocol.h with scenes registered by name at runtime; built-in scenes register the same way, and the
 * wire carries a name or a stable id agreed on join. The design doc's engine.scene.registered. */
#define REFLUX_ACTION_SCENE_FIRST 1300
#define REFLUX_ACTION_SCENE_REGISTERED 1300      /* RESERVED engine.scene.registered: a = stable scene id, b = 1 built-in / 0 runtime, c = scenes registered */
#define REFLUX_ACTION_SCENE_LAST 1399

/* 3300-3399: BIG_O, the Steam slice's core loop (forest -> loot -> lab -> clone/enchant -> deeper forest), one id per
 * quest in the "BIG_O Steam slice" DevQuest chain (quests/bigo.2xx-3xx, BIG_O/docs/CORE_LOOP_AND_LOOT.md). The design
 * doc proposed dotted names (bigo.forest.entered ...); REFLUX ids are numbers, so each dotted name is the comment on
 * its id below and in its quest file. RESERVED = no dispatcher yet: building the dispatcher is that quest.
 *
 *   3300-3319  the FOREST level's own family: the only types the forest WASM module's dispatch import accepts
 *              (reflux_action_is_forest), the same trust split BRAWLPIT has with 1100-1199. The host may dispatch
 *              these too (zombies may end up host-side).
 *   3320-3399  host-only: loot, the lab, enchanting and trade happen in trusted engine code. */
#define REFLUX_ACTION_BIGO_FIRST 3300
#define REFLUX_ACTION_FOREST_FIRST 3300
#define REFLUX_ACTION_FOREST_ENTERED 3300        /* bigo.forest.entered: a = depth tier (1 = the edge), b = visits this session */
#define REFLUX_ACTION_FOREST_ZOMBIE_ENGAGED 3301 /* bigo.forest.zombie_engaged (forest_zombies.prn, a zombie's first lunge): a = zombie, b = depth tier */
#define REFLUX_ACTION_FOREST_DEPTH_REACHED 3302  /* RESERVED bigo.forest.depth_reached: a = depth tier (>= 2), b = strongest clone tier */
#define REFLUX_ACTION_FOREST_TREES_GENERATED 3303 /* bigo.forest.trees_generated (quest 22 Grove, PARENA grove.prn): a = trees, b = seed & 0x7fffffff, c = depth tier */
#define REFLUX_ACTION_FOREST_DNA_PICKED_UP 3304 /* quest bigo.220: the walker took a body's DNA: a = zombie slot, b = DNA base (0-2),
                                                  * c = amount. The module's claim only: forest_loot_host.c validates it, credits the
                                                  * phone's lab samples and dispatches the host-only 3320 ZOMBIE_DNA_HARVESTED */
#define REFLUX_ACTION_FOREST_CRYSTAL_LANDED 3305 /* quest bigo.230: a dropped crystal came to rest: a = suffix id (0-5), b = depth tier.
                                                   * forest_loot_host.c relays it as the host-only 3321 LOOT_CRYSTAL_DROPPED */
#define REFLUX_ACTION_FOREST_CRYSTAL_PICKED_UP 3306 /* the walker took a crystal: a = suffix id, b = depth tier; forest_loot_host.c
                                                      * adds it to Phone.crystals[suffix] (carried home by quest bigo.260) */
#define REFLUX_ACTION_FOREST_LAST 3319
#define REFLUX_ACTION_ZOMBIE_DNA_HARVESTED 3320  /* bigo.zombie.dna_harvested (forest_loot_host.c, from 3304): a = zombie, b = DNA base (0-2), c = amount */
#define REFLUX_ACTION_LOOT_CRYSTAL_DROPPED 3321  /* bigo.loot.crystal_dropped (forest_loot_host.c, from 3305): a = crystal suffix id, b = depth tier */
#define REFLUX_ACTION_LOOT_ITEM_GENERATED 3322   /* RESERVED bigo.loot.item_generated: a = archetype, b = tier, c = suffix */
#define REFLUX_ACTION_LOOT_PROGRAMMED_DROPPED 3323 /* RESERVED bigo.loot.programmed_dropped: a = programmed item id */
#define REFLUX_ACTION_LAB_RETURNED_WITH_LOOT 3340 /* RESERVED bigo.lab.returned_with_loot: a = DNA carried, b = crystals carried */
#define REFLUX_ACTION_LAB_CLONE_CREATED 3341     /* RESERVED bigo.lab.clone_created: a = clone slot, b = DNA base */
#define REFLUX_ACTION_ENCHANT_ITEM 3342          /* RESERVED bigo.enchant.item: a = item id, b = suffix id */
#define REFLUX_ACTION_ENCHANT_PET 3343           /* RESERVED bigo.enchant.pet: a = clone slot, b = suffix id */
#define REFLUX_ACTION_TRADE_LOCAL_COMPLETED 3360 /* RESERVED bigo.trade.local_completed: a = giver, b = taker, c = item id */
/* DevQuests 13 and up (quests/bigo.4xx-5xx, BIG_O/docs/CORE_LOOP_AND_LOOT.md "DevQuests 13 and up") */
#define REFLUX_ACTION_SETTINGS_READY 3370        /* RESERVED bigo.settings.ready (17): a = settings schema, b = 1 loaded from disk / 0 defaults */
#define REFLUX_ACTION_SAVE_RESTORED 3371         /* RESERVED bigo.save.restored (17): a = save slot, b = save schema, c = 1 settings came back too */
#define REFLUX_ACTION_COSMETIC_EQUIPPED 3372     /* RESERVED bigo.cosmetic.equipped (18): a = the game it was made in (REFLUX_LEVEL_*; 1 BRAWLPIT), b = cosmetic id */
#define REFLUX_ACTION_COSMETIC_CREATED 3373      /* RESERVED bigo.cosmetic.created (19): a = kind (0 hat), b = cosmetic id, c = quest that granted the tool */
#define REFLUX_ACTION_LIFEQUEST_COMPLETED 3374   /* RESERVED bigo.lifequest.completed (20): a = life quest id, b = soulbound reward id. Honour system:
                                                  * the one completion a player claims by hand, by design */
#define REFLUX_ACTION_LAB_BOOTED 3375            /* RESERVED bigo.lab.booted (23): a = interactables in the lab, b = scene id of the Warehouse */
#define REFLUX_ACTION_NOCK_REGISTRY_RESTORED 3376 /* nock.registry.restored (quest 35 Bring the Maps Home): the ZOMBIES sandbox loaded nextown from the
                                                  LIVE registry (apps/lobby lobby_zombies_find_level): a = its live level id, b = 1 the zombies default / 2 main nextown */
#define REFLUX_ACTION_NOCK_LEVEL_SAVED 3377      /* nock.level.saved (quest 36 F1 Saves to NOCK): F1 stored the whole level as a new registry level
                                                  (packages/world/level_upload.h): a = new level id, b = live level it was loaded from (0 baked/file), c = boxes */
#define REFLUX_ACTION_FOREST_PLAYER_KILLED 3380  /* RESERVED bigo.forest.player_killed (25): a = victim, b = killer (-1 the forest), c = stacks dropped */
#define REFLUX_ACTION_FOREST_INSTANCE_SPAWNED 3381 /* RESERVED bigo.forest.instance_spawned (26): a = instance id, b = instances running, c = players in the full one */
/* a run on tape (packages/simulation/bigo_tape.c; the numbers are PARENA's, run_tape_rules.prn tape-act-*, and the test holds the two together) */
#define REFLUX_ACTION_RUN_TAPE_STARTED 3390      /* bigo.run_tape.started: a = the city's seed */
#define REFLUX_ACTION_RUN_TAPE_SAVED 3391        /* bigo.run_tape.saved: a = seed, b = how long (ms), c = score */
#define REFLUX_ACTION_RUN_TAPE_PLAYED 3392       /* bigo.run_tape.played: a = seed. Somebody is watching it */
#define REFLUX_ACTION_BIGO_LAST 3399

/* forest level id: lifecycle payload a (LOADED/SHOWN/HIDDEN/CLOSED), next to REFLUX_LEVEL_BRAWLPIT (1) */
#define REFLUX_LEVEL_FOREST 2
/* the games of the city's arcade (level_shell.h LS_LEVEL_*): they are shown, hidden and closed like the others, and say nothing themselves */
#define REFLUX_LEVEL_SHANKPIT460 3
#define REFLUX_LEVEL_BEDROCK_RACERS 4
#define REFLUX_LEVEL_GF_ARCADE 5

static inline int reflux_action_is_bigo(int action_type) {
    return action_type >= REFLUX_ACTION_BIGO_FIRST && action_type <= REFLUX_ACTION_BIGO_LAST;
}

static inline int reflux_action_is_forest(int action_type) {
    return action_type >= REFLUX_ACTION_FOREST_FIRST && action_type <= REFLUX_ACTION_FOREST_LAST;
}

#define REFLUX_LOG_CAPACITY 256

typedef struct {
    int action_type;
    int a, b, c; /* real, action-specific scalar payload -- matches VS0's own scalar-only ABI */
} RefluxAction;

typedef struct {
    RefluxAction actions[REFLUX_LOG_CAPACITY];
    int total_dispatched; /* every dispatch ever, even past capacity */
} RefluxLog;

void reflux_log_reset(RefluxLog *log);
void reflux_log_dispatch(RefluxLog *log, int action_type, int a, int b, int c);

/* Number of actions currently retained (min(total_dispatched, CAPACITY)). */
int reflux_log_length(const RefluxLog *log);

/* index 0 = oldest still-retained action, reflux_log_length()-1 = most recent. NULL if index is
 * out of that range. */
const RefluxAction *reflux_log_at(const RefluxLog *log, int index);

/* ---- The one, real, per-server-process REFLUX log + its PARENA-callable host wrappers --------
 * reflux_host_* are the real functions PARENA/stdlib/reflux/reflux.prn's own #target inline-c
 * bodies call into by name -- same call-by-name FFI convention story_doors.h's dlopen'd door
 * scripts already use, applied to a shared log instead of a per-door door_tick export. Real,
 * deliberate scope: one global log per running server process (SHANKPIT has no per-match arena
 * boundary the way ECOWAR does -- a level load/reload does NOT reset this log, since a level
 * transition mid-server-run is a real, normal event here, not a match boundary). A future
 * per-level-instance log is real, later work if cross-level event bleed ever becomes a real
 * problem -- not assumed a problem today. */
void reflux_host_reset(void);
void reflux_host_dispatch(int action_type, int a, int b, int c);
int reflux_host_log_size(void);

/* Absolute dispatch count, and absolute number -> the retained index the accessors below take
 * (-1 once that action has been overwritten, or if it is not dispatched yet). Needed by any
 * cursor-based subscriber: reflux_host_log_size() SATURATES at REFLUX_LOG_CAPACITY, so a cursor
 * taken from it goes permanently silent after 256 dispatches -- a real bug horse_sync.h's own
 * cursor had, found while finishing the relay. */
int reflux_host_total_dispatched(void);
int reflux_host_index_for_abs(int abs_index);

/* Absolute number of the OLDEST row still retained (== total_dispatched while the ring has not
 * wrapped). A cursor below this has been overtaken: the rows between the two are gone, and a
 * subscriber can now say so instead of silently skipping them. That is the honest answer to the
 * ring's one remaining bound -- capacity is a real limit of a ring, but losing events must not be
 * invisible. */
int reflux_host_oldest_abs(void);
int reflux_host_action_type_at(int index); /* -1 if index out of range */
int reflux_host_action_a_at(int index);    /* 0 if index out of range */
int reflux_host_action_b_at(int index);    /* 0 if index out of range */
int reflux_host_action_c_at(int index);    /* 0 if index out of range */

#endif /* SHANKPIT_REFLUX_RUNTIME_H */
