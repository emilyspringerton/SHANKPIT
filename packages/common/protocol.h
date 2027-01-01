#ifndef PROTOCOL_H
#define PROTOCOL_H

#ifndef _WIN32
#include <netinet/in.h>
#else
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include "humanoid.h"      /* how big a person is */
#include "../simulation/day_night_clock.h" /* DayNightClock -- ServerState.story_clock below,
    EMILY/BACKLOG.md SECTION 536 follow-up ("server-authoritative day/night sync") */

#define MAX_CLIENTS 70
#define MAX_WEAPONS 10
#define MAX_PROJECTILES 1024
#define MAX_HELICOPTERS 8
#define MAX_BUGGIES 16
#define MAX_DRONES 12
#define MAX_AIRPLANES 4
#define MAX_HORSES  8
/* How many piles the world holds at once (PARENA's horse_poop_rules.prn owns the number;
 * horse_test.c asserts the generated value matches this instead of assuming it). The host recycles
 * the oldest when it is full, so this is a memory bound, not a cap on how often horses produce. */
#define MAX_HORSE_PILES 24
#define LAG_HISTORY 64

#define SCENE_GARAGE_OSAKA 0
#define SCENE_STADIUM 1
#define SCENE_VOXWORLD 2
#define SCENE_DUST_COMPOUND 3
#define SCENE_CITY 4
#define SCENE_OIL_TANKER 5
#define SCENE_POO_POO_ISLAND 6
#define SCENE_STORY_CAVE 7
#define SCENE_RACE_TRACK 8   /* Bedrock Racers — StaticBackend, no Dragonfly dependency */
#define SCENE_CUSTOM_LEVEL 9 /* a level authored in NOCK's SHANKPIT level editor (EMILY/
                                 BACKLOG.md SECTION 459) and loaded via phys_set_custom_level --
                                 see packages/world/level_boxes.h's own doc comment */

#define PACKET_CONNECT 0
#define PACKET_USERCMD 1
#define PACKET_SNAPSHOT 2
#define PACKET_WELCOME  3
#define PACKET_VOXEL_DATA    4
#define PACKET_IMPACT        5
#define PACKET_SCENE_CHANGE  6
#define PACKET_DISCONNECT    7
/* 8, 9 reserved by BEDWARS_SPEC.md (PacketBedEvent, PacketResourcePickup) — not yet implemented */
#define PACKET_RACING_STATE  10
/* PACKET_PHEROMONE_THROW -- BIG_O engine merge phase 5 (EMILY/BACKLOG.md SECTION 536), ported in
 * from BIG_O's own PC_PACKET_PHEROMONE_THROW (day/packages/common/papercraft_protocol.h): client
 * -> server, a thrown pheromone marker (docs/DESIGN_DIGEST.md §6's "pheromone balls/darts"). Same
 * "reserved, not yet implemented" precedent as 8/9 above -- see PheromoneThrowPacket below and
 * packages/common/pheromone.h's own header comment for why: no live zombie/citizen NPC entity
 * array exists yet for a marker to steer (that's phase 7). Client-side derivation matches BIG_O's
 * own v0 (sender's own position + camera-forward * a fixed throw distance), not a real projectile. */
#define PACKET_PHEROMONE_THROW 11

/* PACKET_WORLD_CLOCK -- EMILY/BACKLOG.md SECTION 536 follow-up ("server-authoritative day/night
 * sync"), server -> client, MODE_STORY/MODE_STORY_CAVE only. A real, whole-state snapshot of
 * local_state.story_clock (not a delta), broadcast alongside PACKET_SNAPSHOT so a genuine
 * networked story client renders the SAME sky/weather every other connected client sees, instead
 * of ticking its own independent, silently-drifting local clock. Every other mode never sends
 * this at all -- a real, deliberate v0 cut named in this thread's own doc comments rather than
 * broadcasting a clock nobody's gameplay depends on. See NetWorldClock below (defined after
 * NetHeader). */
#define PACKET_WORLD_CLOCK 12

/* PACKET_BRICK_STATE -- destructible brick (packages/world/brick_fracture.h; founder real-time,
 * 2026-10-01: "i want brick to be destructable"). Server -> client. Carries up to
 * NET_BRICK_MAX_ENTRIES entries of "brick cell (parent box index, cell key) now has hp H". Entries
 * are absolute and idempotent -- applying one twice, late, or out of order cannot desync anything --
 * so the server sends each change a few times and cycles the whole damaged set in the background
 * (a late joiner or a dropped datagram heals itself) with no acknowledgement traffic. The client
 * validates every field (a packet is untrusted input) and never applies damage itself on a network
 * match: it only mirrors this. Custom-level (NOCK) maps only; any other scene sends nothing. */
#define PACKET_BRICK_STATE 13

/* PACKET_QUEUE_LEVEL -- card #481 ("ensure that the queue works intelligently it needs to start
 * tracking what level the user is actually on"). Server -> client, MODE_QUEUE only, sent once a
 * second to every welcomed client. Carries the registry id of the custom level the server is
 * simulating right now (-1 = built-in SCENE_OIL_TANKER fallback). Needed because every custom level
 * shares one scene_id (SCENE_CUSTOM_LEVEL) so neither PACKET_WELCOME nor PACKET_SNAPSHOT can tell
 * the client the level changed at a round boundary; the client used to latch its first fetch for
 * the whole connection and kept stale geometry. Absolute and idempotent, like PACKET_BRICK_STATE. */
#define PACKET_QUEUE_LEVEL 14

/* PACKET_SHIELD_PACKS -- card #541 (25% shield-pack drop on death in queue). Server -> client, MODE_QUEUE only.
 * The WHOLE set of shield packs currently lying in the world (not a delta), a few times a second to every
 * welcomed client, so a dropped datagram or a late joiner heals itself. The server alone rolls the drop and
 * grants the refill (see packages/simulation/shield_packs.h); a client only renders this list. */
#define PACKET_SHIELD_PACKS 15

/* PACKET_SPRAY_DECAL -- card #659 (founder real-time 2026-10-15: "ensure both the png spray and the
 * paint can show up on multiplayer on the other person's side"). A player's registry-PNG spray (the T
 * key) is a client-side decal, so before this it only ever existed on the sprayer's own screen. Client ->
 * server: "I sprayed spray_id at (x,y,z) on a surface with normal (nx,ny,nz)". Server validates and
 * relays the same struct to every OTHER welcomed client in the sender's scene, with hdr.client_id set to
 * the sender and hdr.scene_id taken from the server's own record of the sender (never trusted). Each
 * datagram is one self-contained decal, so a dropped one costs one decal and nothing else. The paint
 * can (WPN_SPRAYCAN) needs no packet: weapon, colour (ammo) and trigger (is_shooting) already ride
 * NetPlayer. */
#define PACKET_SPRAY_DECAL 16

/* PACKET_ZONE_STATE -- shared procedural zones (SHANKPIT ARCHIPELAGO phase 2). Server -> client, 1 Hz,
 * every welcomed client, any mode that has a zone loaded. It carries the zone's IDENTITY, not its
 * geometry: a client rebuilds the identical dungeon from the seed with
 * packages/simulation/proc_dungeon.h, the same "both sides independently build the same level" contract
 * `--level` already relies on. `state` is the zone registry's own 0 uninitialized / 1 active / 2 idle;
 * `idle_ms` is how long it has been empty, so a client can show the countdown. Absolute and idempotent,
 * like PACKET_BRICK_STATE: a dropped datagram or a late joiner heals on the next one. */
#define PACKET_ZONE_STATE 17

/* PACKET_EMPIRE_STATE -- the EMPIRE shared world on the wire (packages/simulation/empire_sync.h).
 * Server -> client, 1 Hz, every welcomed client on a world that has EMPIRE in it. It carries only the
 * MUTABLE half -- per-faction stockpiles, each resource node's remaining amount, each claim cell's owner
 * -- and never positions: both sides load the same authored level (or generate the same zone from one
 * seed), so every position is already known, and a hostile packet must not be able to move a resource
 * node or drag ground across the map. Entries are indexed by their position in that shared list, which
 * is why the counts travel too. Absolute and idempotent, like PACKET_BRICK_STATE: a dropped datagram or
 * a late joiner heals on the next one. */
#define PACKET_EMPIRE_STATE 18

/* PACKET_KIT_CALL -- the KIT's vehicle gadgets on the wire (packages/common/kit.h ->
 * packages/simulation/vehicle_call.h). Client -> server, one datagram per call: "the player pressed
 * the key bound to this call item". Before this the gadget keys were local/sandbox only -- in
 * STATE_GAME_NET they did nothing at all, because the server owns spawning (N1 in
 * docs/NAMED_NOT_DONE.md).
 *
 * The packet carries the ITEM, never a position or a vehicle id: the server decides whether the call
 * is allowed (alive, not already driving, off its cooldown, a free garage slot) and where the vehicle
 * appears, exactly the way it already owns every other vehicle. The spawned buggy / helicopter then
 * reaches every client through PACKET_SNAPSHOT's own NetBuggy / NetHelicopter rows -- no new
 * replication. A drone or the C-110 is accepted and spawned too, but those two are not in snapshots
 * yet (N2 in the same doc), so a remote client does not draw them.
 *
 * Fixed size and self-contained: a datagram is one call, or it is garbage. */
#define PACKET_KIT_CALL 19

/* PACKET_VEHICLE_STATE -- which part of each car is still there (packages/simulation/vehicle_salvage.h).
 * Server -> client, alongside PACKET_SNAPSHOT, every welcomed client, any mode with cars in it.
 *
 * Why a packet at all: `NetBuggy` carries the HULL, and the component split is NOT a function of the
 * hull -- the same 240-hull car can be intact-but-worn or missing an engine, depending on the order the
 * hits landed in. A client deriving parts from the replicated health would therefore be guessing, and
 * would show a part off a tick before the server agreed. This packet removes the guess by sending the
 * parts themselves.
 *
 * Absolute and idempotent, exactly like PACKET_BRICK_STATE: an entry says "car N currently has these
 * components at these hull points", so applying one twice, late, or out of order cannot desync. hp is
 * ABSOLUTE points in a byte (no component is over 120, and NET_VEHICLE_HP_MAX pins that), never a
 * fraction -- quantization error would make the client's component sum differ from the hull, and the
 * client's own reconcile would then invent damage. Masks are untrusted input and are clipped to the
 * components the car actually has. No shard velocities, ever: shards stay per-client cosmetic. */
#define PACKET_VEHICLE_STATE 20
/* PACKET_WOW_WIRE -- the macro/mod wire (packages/protocol/wow_server.h). ONE frame carries ONE
 * WOW_WIRE_* frame verbatim (targets, cast, macro definition, invoke, ack); the envelope only adds
 * a length, because the wire already has its own version byte and its own op byte. 64 bytes is more
 * than a two-clause macro definition needs, and a bigger definition is refused rather than fragmented. */
#define PACKET_WOW_WIRE 21

/* PACKET_HORSE_STATE -- the horse actors themselves (packages/simulation/horse_sync.h), server ->
 * client, alongside PACKET_SNAPSHOT, one packet per welcomed client holding only the horses in THAT
 * client's scene (the same per-scene filter PACKET_VEHICLE_STATE uses). Before this packet a horse
 * was simulated by whichever host loaded the level and drawn only there, so a second player in the
 * same town saw an empty paddock.
 *
 * Whole-scene set, absolute and idempotent: an entry says "slot N is this horse, here, doing this",
 * and any horse in the scene the packet does not mention is gone -- so a dropped datagram heals on
 * the next one and a late joiner sees the horses the moment it arrives. Quantities the bar and the
 * saddlebag need (stamina 0..1000, carrots, goal, skin) ride as bytes/shorts; every float is a real
 * world position, because a horse has no reason to move at fractional precision. */
#define PACKET_HORSE_STATE 22

/* PACKET_HORSE_EVENTS -- the horse family of REFLUX actions, relayed (see horse_sync.h). Server ->
 * client, sent only when new events exist. This is the "via REFLUX" half of horse sync: the server's
 * authoritative tick dispatches into REFLUX at the moment each thing happens (mounted, jumped, fed,
 * blown, startled, goal changed), a bridge drains that family, and a client re-dispatches each row
 * into its OWN REFLUX log on arrival -- so a mod listening on a client sees the same horse events a
 * mod listening on the server does, and neither one has to know the other exists.
 *
 * Types outside the horse family are refused on arrival, not trusted: a relayed event is still
 * untrusted input, and a client must not be able to make a mod think a door was pressed. */
#define PACKET_HORSE_EVENTS 23

/* PACKET_HORSE_INTERACT -- client -> server, one REQUEST against one horse slot (mount, dismount,
 * set-goal, feed). Small and self-contained, one datagram per key press or per mod call, the same
 * shape PACKET_KIT_CALL already uses for vehicle gadgets. The server decides: it is the one that
 * owns the horse, so it checks the caller is welcomed, alive, in the horse's scene, within the same
 * 5 m reach the local client's E-key uses, and that the horse is free (or, for a dismount, that the
 * caller is the one riding it). The whole policy is packages/simulation/horse_interact.h -- one
 * function, shared by the server and its test, so a remote request and a local key press cannot
 * diverge. Jump and carrot-in-the-saddle need no packet at all -- they are BTN_JUMP/BTN_ABILITY_2,
 * which already travel in UserCmd, and the server's own horse tick reads them for its occupant.
 *
 * NOT a spawn channel: creating a horse is not an interaction with an existing actor, and a client
 * that could mint animals could fill a map with them. Spawning stays authority-side (horse_api.h). */
#define PACKET_HORSE_INTERACT 24

#define HORSE_INTERACT_MOUNT    0
#define HORSE_INTERACT_DISMOUNT 1
/* The two verbs a MOD needs, over the same request channel: "lead this horse home / send it
 * grazing / make it bolt" and "give it a carrot". `goal` (below) carries the HORSE_GOAL_* for
 * SET_GOAL and is ignored by every other action. */
#define HORSE_INTERACT_SET_GOAL 2
#define HORSE_INTERACT_FEED     3
#define HORSE_INTERACT_ACTION_COUNT 4

/* PACKET_HORSE_PILES -- what the horses in a client's scene have left on the ground
 * (packages/simulation/horse_sync.h). Server -> client, alongside PACKET_HORSE_STATE, with the same
 * per-scene filter and the same whole-scene, idempotent shape: the packet lists every live pile in
 * that scene, and a pile it does not mention is gone. Separate from the horse packet on purpose --
 * the horses are eight fixed slots and the paddock holds MAX_HORSE_PILES, and a pile is scenery
 * that a client must draw whether or not it was listening when it landed. It DOES also dispatch a
 * REFLUX action (REFLUX_ACTION_HORSE_POOPED) at the moment of the drop, for mods that want to
 * react rather than draw. */
#define PACKET_HORSE_PILES 25

/* PACKET_CITIZEN_EVENTS -- the MODE_ZOMBIES citizen REFLUX family, relayed
 * (packages/simulation/citizen_sync.h). Server -> client, mirroring PACKET_HORSE_EVENTS in shape but
 * deliberately with NO state companion: a citizen is a real PlayerState and its body already rides
 * PACKET_SNAPSHOT, so only the FACT that it jumped, slid, slide-jumped, drew a weapon or fired needs
 * to cross the wire. A row is untrusted on arrival and is refused unless reflux_action_is_citizen
 * accepts its type, so this packet can never fake another family. */
#define PACKET_CITIZEN_EVENTS 26

/* PACKET_CHAT -- World of Warcraft style chat channels (founder, 2026-11-17: "the telepresence app is shankpit
 * itself ... it will start with world of warcraft style chat channels for back channeling"). Both ways, one NetChat
 * per datagram. Client -> server: an op (say, yell, channel, whisper, join, leave, who, name) with its strings.
 * Server -> client: a message, a notice or a who list. The server never trusts `from`: it binds a display name to
 * the sender's slot and fills `from` itself. Ops, kinds, notice codes, numbering, routing and flood control are
 * PARENA (stdlib/shankpit/chat_channel_rules.prn -> packages/chat/chat_channel_rules.c); packages/chat/ is the
 * plumbing on both sides. Like PACKET_SPRAY_DECAL, a dropped datagram costs that one line; the client's hello
 * (op name) repeats until the server answers, so joining always completes. */
#define PACKET_CHAT 27
#define NET_CHAT_NAME 24   /* 23 characters + NUL: chan-name-max */
#define NET_CHAT_TEXT 201  /* 200 characters + NUL: chan-msg-max */

/* PACKET_VESSEL_INPUT -- client -> server, one datagram per helm input or boarding request (SP-ARCH-VES-001 §4.1,
 * docs/2026-12-09/SP-ARCH-VES-001_VESSEL_SPEC.md). Fire-and-forget like PACKET_HORSE_INTERACT: a lost datagram is
 * an input that did not happen, and the next snapshot shows the hull where it really is. `kind` is
 * VESSEL_INPUT_*; throttle/rudder/trim are read only for AXES and are -100..100. The server applies AXES only from
 * the hull's own helm (vessel_interact.h), so this is the one place a remote peer can touch a boat. */
#define PACKET_VESSEL_INPUT 28
#define VESSEL_INPUT_AXES     0
#define VESSEL_INPUT_MOUNT    1
#define VESSEL_INPUT_DISMOUNT 2
#define VESSEL_INPUT_HELM     3

/* PACKET_RACE_STATE -- BEDROCK RACERS (MODE_RACE). Server -> every welcomed client, 20 Hz. The race as the server
 * owns it: the phase and its clock, the countdown light, the track and sub-mode, and one row per car -- position,
 * lap, status, lap times, the engine's revs and gear (so every client hears every engine and draws every HUD from the
 * server's numbers, not its own guess). The cars' bodies ride PACKET_SNAPSHOT's NetBuggy rows like any car; a row
 * here names its buggy id so a client can pair them. Absolute and idempotent: a dropped datagram heals on the next.
 * Bots read this packet too (apps/racebot) -- it is all they need to drive. */
#define PACKET_RACE_STATE 29

/* PACKET_VIP_STATE -- PROTECT THE VIP (MODE_VIP, packages/simulation/vip_director.h). Server -> every welcomed client,
 * 20 Hz. The whole match as the server sees it: the map (the client builds it from the id, vip_maps.h -- geometry never
 * crosses the wire), the phase and its clock, the round, which team escorts, the score, the VIP and their health, the
 * extraction progress, every seat's team/role/alive/points, and the planted breach charges with their fuses. Absolute
 * and idempotent like PACKET_RACE_STATE: a dropped one costs nothing, the next one is complete. */
#define PACKET_VIP_STATE 30
#define VIP_PHASE_WARMUP    0
#define VIP_PHASE_FREEZE    1
#define VIP_PHASE_LIVE      2
#define VIP_PHASE_ROUND_END 3
#define VIP_PHASE_HALFTIME  4
#define VIP_PHASE_MATCH_END 5
#define VIP_ROLE_VIP      0
#define VIP_ROLE_ESCORT   1
#define VIP_ROLE_ASSASSIN 2
#define VIP_ROLE_NONE     3
/* why a round ended (NetVipState.reason) */
#define VIP_END_NONE        0
#define VIP_END_EXTRACTED   1
#define VIP_END_VIP_KILLED  2
#define VIP_END_ASSASSINS_DOWN 3
#define VIP_END_ESCORTS_DOWN   4
#define VIP_END_TIME        5
#define NET_VIP_MAX_SEATS   16
#define NET_VIP_MAX_CHARGES 12
#define NET_RACE_MAX_CARS 8
#define RACE_PHASE_LOBBY     0
#define RACE_PHASE_GRID      1
#define RACE_PHASE_COUNTDOWN 2
#define RACE_PHASE_RACING    3
#define RACE_PHASE_RESULTS   4
#define RACE_MODE_CIRCUIT     0
#define RACE_MODE_ELIMINATION 1
#define RACE_MODE_TIME_TRIAL  2
#define RACE_MODE_PRACTICE    3
#define RACE_CAR_RACING   0
#define RACE_CAR_FINISHED 1
#define RACE_CAR_OUT      2   /* eliminated */
#define RACE_CAR_DNF      3
#define RACE_CAR_WAITING  4   /* joined mid-race: in the next one */
#define RACE_CARF_BRAKING   1
#define RACE_CARF_WHEELSPIN 2
#define RACE_CARF_MANUAL    4
#define RACE_CARF_RECOVER   8   /* just put back on the track */
#define RACE_CARF_HELD      16  /* on the grid, held by the lights */
#define RACE_CARF_CLUTCH    32  /* the driver works the clutch (it can stall) */
#define RACE_CARF_STALLED   64  /* the engine is dead: clutch in to crank it */
#define RACE_CARF_CRANKING 128  /* the starter is turning it */

#define NET_EMPIRE_MAX_NODES 16 /* must match EU_MAX_NODES (empire_units.h) */
#define NET_EMPIRE_MAX_CELLS 32 /* must match EU_MAX_CLAIM_CELLS (empire_units.h) */
#define NET_ZONE_ID_MAX 32
#define NET_SHIELD_PACK_MAX 16

#define VOXEL_CHUNK_SIZE            16
#define VOXEL_MAX_BLOCKS_PER_CHUNK  1024
#define VOXEL_BLOCK_STONE           1
#define VOXEL_BLOCK_GRASS           2
#define VOXEL_BLOCK_DIRT            3
#define VOXEL_BLOCK_LOG             17
#define VOXEL_BLOCK_LEAF            18
#define VOXEL_CHUNK_CACHE_SIZE      32

typedef struct {
    int            active;
    int            chunk_x;
    int            chunk_z;
    int            block_count;
    unsigned char  bx[VOXEL_MAX_BLOCKS_PER_CHUNK];
    unsigned char  by[VOXEL_MAX_BLOCKS_PER_CHUNK];
    unsigned char  bz[VOXEL_MAX_BLOCKS_PER_CHUNK];
    unsigned short block_id[VOXEL_MAX_BLOCKS_PER_CHUNK];
} VoxelChunkCache;

#define STATE_ALIVE 0
#define STATE_DEAD  1
/* STATE_SPECTATOR -- defined since before this comment existed but, checked directly, never
 * actually read by any collision/gravity/render code anywhere in this file's own consumers
 * (packages/common/physics.h, packages/simulation/local_game.h) -- a real, honest gap, not a
 * working feature nobody happened to use. Made real for TYLER VALHANNA's cold open (S536, "you
 * are a floating orb like a wisp... no collision... flies through walls"): phys_tick_player
 * (physics.h) now skips AABB collision and gravity entirely when p->state==STATE_SPECTATOR,
 * and local_update/server_tick (local_game.h / apps/server/src/main.c) drive full 3D free-fly
 * movement (pitch-aware forward vector, not the ground-locked yaw-only vector every other state
 * uses) instead of the usual accelerate()+gravity path. This is a genuinely reusable engine
 * capability now, not a TYLER-only hack -- any future spectator/observer/ghost-camera need in
 * any mode gets it for free. */
#define STATE_SPECTATOR 2

#define WPN_KNIFE 0
#define WPN_MAGNUM 1
#define WPN_AR 2
#define WPN_SHOTGUN 3
#define WPN_SNIPER 4
#define WPN_KATANA 5
#define WPN_MISSILE 6
#define WPN_BOW 7 /* founder 2026-12-25: "can we add bow and arrow on 7 instead of the flashlight?" Hold fire and it
                     draws, let go and it shoots, as hard as it was drawn; the right button brings it to half draw and
                     holds it there. The arrow flies (Projectile), drops, and stays in what it hits. Numbers: PARENA
                     stdlib/shankpit/bow_rules.prn; host: bow_tick (physics.h), arrow_fly (local_game.h). */

#define WPN_HAMMER 8 /* card #447: a heavy melee tool. Slow swing, big player damage, and it is the one weapon
                         made for DEMOLITION: a swing also strikes the wall in front of you (reach
                         HAMMER_REACH in physics.h) through the map-damage surface hook, with PARENA's
                         brick_rules.prn multiplying its damage against masonry. No ammo, no reload. */

#define WPN_SPRAYCAN 9 /* founder real-time 2026-10-15: "a spray can ... as weapon 9; [] toggles through the
                           paint colors". Pure utility slot: 0 damage, no reload. Fire
                           (hold) sprays a cone of paint (client-side decals, packages/world/spraypaint.h);
                           BTN_PAINT_NEXT/PREV cycle the colour. The selected colour index lives in
                           ammo[WPN_SPRAYCAN] (ammo_max 0) so it already rides NetPlayer.ammo to every
                           client -- no wire change. */

#define SPRAY_COLOR_COUNT 7 /* cyan yellow magenta white black grey tan, see packages/world/spraypaint.h */

#define RELOAD_TIME_FULL 60
#define RELOAD_TIME_TACTICAL 42
#define SHIELD_REGEN_DELAY 180

/* Missile launcher (WPN_MISSILE) is SHANKPIT's first travelling-projectile
 * base weapon -- every other weapon is a hitscan raycast (see
 * update_weapons() in physics.h). It reuses the same Projectile/
 * spawn_projectile/update_projectiles pipeline the sniper's storm-charge
 * ultimate already exercises, plus a real splash-damage detonation
 * (explode_splash() in local_game.h) gated by Projectile.splash_radius so
 * the storm-charge shot (splash_radius left at 0) is untouched. */
#define MISSILE_SPLASH_RADIUS 6.0f

/* Assault rifle (WPN_AR) underbarrel grenade -- the AR's ability on E and on BTN_ABILITY_2. Tuned
 * against the 4.0 units/tick base speed spawn_projectile starts from: 2.2x is ~9 units/tick, i.e.
 * fast like a rocket but still visibly in flight (a rail gun would be instant), and
 * AR_GRENADE_GRAVITY drops it ~0.2 units/tick each tick so it arcs down over ~10 ticks (~0.16 s)
 * instead of flying dead straight. Damage sits between the old 60-point Frag Toss and a missile's
 * 130; the splash radius is the missile's 6.0 minus a margin, since a rifle grenade is the smaller
 * package. */
#define AR_GRENADE_DAMAGE 75
#define AR_GRENADE_SPEED_MULT 2.2f
#define AR_GRENADE_SPLASH_RADIUS 4.5f
#define AR_GRENADE_GRAVITY 0.22f
#define AR_GRENADE_COOLDOWN 260

/* Magnum (WPN_MAGNUM) secondary fire -- the pistol's spray, on BTN_ABILITY_2 (right mouse / controller
 * LT). Founder real-time: "can we have it so that the right click for the magnum (pistol) does rapid
 * fire high jitter full auto? it should basically turn into a spray and pray empty the mag ril
 * quick". Holding the bit fan-fires the revolver at a fixed interval far below its own 25-tick ROF:
 * 4 ticks is 15 rounds/s, so the 8-round cylinder is empty in 32 ticks (~0.53 s), and then the normal
 * auto-reload starts. MAGNUM_SPRAY_SPREAD is deliberately the widest player spread in the roster --
 * well past the AR's 0.04, past even the shotgun's 0.15 -- because the trade for that rate is that
 * most of the mag goes where it likes. Damage per round is unchanged: this is a mag dump, not a
 * weaker gun. */
#define MAGNUM_SPRAY_TICKS 4
#define MAGNUM_SPRAY_SPREAD 0.16f

/* HAMMER mini-tower -- weapon 8's E power (packages/simulation/hammer_tower.h). The cast is 3.0 s,
 * and for the first 2.6 s any movement breaks it; the last 0.4 s is the FFXI-style release where
 * you may start running and the cast still lands. 60 ticks/s, so 180 / 156 / 24. Deliberately a
 * root at the start ("when you first start casting you stop running if you are auto running") and
 * a spent cooldown on a broken cast, shortened to HAMMER_CAST_CANCEL_COOLDOWN so a fizzle is a
 * mistake you can retry rather than a two-minute timeout. */
#define HAMMER_CAST_TICKS 180
#define HAMMER_CAST_STILL_TICKS 156
#define HAMMER_CAST_FREE_TICKS (HAMMER_CAST_TICKS - HAMMER_CAST_STILL_TICKS)   /* 24 = 0.4 s */
#define HAMMER_CAST_COOLDOWN 600
#define HAMMER_CAST_CANCEL_COOLDOWN 90
#define HAMMER_CAST_MOVE_SPEED2 0.02f   /* (units/tick)^2 -- ~8.5 units/s: a walk breaks it, drift does not */

typedef struct {
    int active;
    unsigned int last_heard_ms;
} ClientMeta;

typedef struct {
    unsigned char type;
    unsigned char client_id;
    unsigned short sequence;
    unsigned int timestamp;
    unsigned char entity_count; 
    unsigned char scene_id;
} NetHeader;

/* PACKET_RACE_STATE's body (BEDROCK RACERS) -- see PACKET_RACE_STATE above. */
#pragma pack(push, 1)
typedef struct {
    unsigned char player_id;
    unsigned char buggy_id;
    unsigned char position;      /* 1-based; 0 = not placed */
    unsigned char status;        /* RACE_CAR_* */
    unsigned char lap;           /* laps completed */
    unsigned char gear;          /* 0 = R, 1..5 */
    unsigned char slip;          /* 0..255 */
    unsigned char flags;         /* RACE_CARF_* */
    unsigned short rpm;
    unsigned short kmh_x10;
    unsigned short surface;
    unsigned short points;
    float dist;                  /* race distance, units: laps * lap length + progress (orders the field) */
    float x, z, yaw;             /* the car, for a bot or a minimap that has no snapshot yet */
    unsigned int last_lap_ms;
    unsigned int best_lap_ms;
    unsigned int finish_ms;      /* race time at the flag */
} NetRaceCar;
typedef struct {
    NetHeader hdr;
    unsigned char phase;         /* RACE_PHASE_* */
    unsigned char mode;          /* RACE_MODE_* */
    unsigned char track;         /* race_tracks.prn id */
    unsigned char laps;          /* lap target (0 = none: a timed session) */
    unsigned char light;         /* countdown: 3, 2, 1, 0 = green */
    unsigned char car_count;
    unsigned char next_track;
    unsigned char reserved;
    unsigned int phase_ms;       /* ms into the phase */
    unsigned int phase_left_ms;  /* ms until the phase moves on by itself (0 = waits on something) */
    unsigned int race_ms;        /* the race clock (0 before the lights go out) */
    NetRaceCar cars[NET_RACE_MAX_CARS];
} NetRaceState;

/* PACKET_VIP_STATE's body (PROTECT THE VIP) -- see PACKET_VIP_STATE above. */
typedef struct {
    unsigned char pid;
    unsigned char team;          /* 0 red, 1 blue */
    unsigned char role;          /* VIP_ROLE_* this round */
    unsigned char alive;
    unsigned char kills;         /* this match */
    unsigned char deaths;
    unsigned char charges;       /* breach charges left this round */
    unsigned char bot;
    short points;
} NetVipSeat;
typedef struct {
    float x, y, z;
    float nx, nz;                /* the wall's outward normal: the client draws the charge flat on it */
    unsigned short fuse_ms;      /* until it blows */
    unsigned char team;
    unsigned char pad;
} NetVipCharge;
typedef struct {
    NetHeader hdr;
    unsigned char map;           /* vip_maps.prn id */
    unsigned char phase;         /* VIP_PHASE_* */
    unsigned char round;         /* 1-based; 0 in warmup */
    unsigned char escort_team;   /* who escorts this round */
    unsigned char score[2];      /* rounds won: red, blue */
    unsigned char vip_pid;       /* 255 = none */
    unsigned char round_winner;  /* team, 255 = none yet */
    unsigned char reason;        /* VIP_END_* */
    unsigned char match_winner;  /* team, 2 = draw, 255 = none */
    unsigned char extract_zone;  /* the zone the VIP stands in, 255 = none */
    unsigned char mvp_pid;       /* the match's best, at MATCH_END; 255 otherwise */
    unsigned int phase_left_ms;
    unsigned int round_left_ms;
    unsigned short extract_ms;   /* progress toward vip-extract-hold-ms */
    unsigned short extract_need_ms;
    short vip_health;
    short vip_health_max;
    unsigned char seat_count;
    unsigned char charge_count;
    unsigned char rounds_to_win;
    unsigned char half_rounds;
    NetVipSeat seats[NET_VIP_MAX_SEATS];
    NetVipCharge charges[NET_VIP_MAX_CHARGES];
} NetVipState;
#pragma pack(pop)

/* NetWorldClock -- see PACKET_WORLD_CLOCK's own doc comment above. A real, protocol-owned mirror
 * of DayNightClock's own broadcastable fields (everything except `rng`, which is a server-
 * internal weather-scheduling detail a client never needs) -- deliberately a separate type from
 * DayNightClock itself so the wire format doesn't leak the internal simulation struct across the
 * network boundary, same judgment this file's other Net* structs already make. */
typedef struct {
    NetHeader hdr;
    int minutes;
    int start_minute;
    unsigned char weather;
    int weather_ends;
} NetWorldClock;

/* NetQueueLevel -- see PACKET_QUEUE_LEVEL's own doc comment above. */
typedef struct {
    NetHeader hdr;
    int level_id;
} NetQueueLevel;

/* NetShieldPacks -- see PACKET_SHIELD_PACKS's own doc comment above. Send only the first `count` entries:
 * len = offsetof(NetShieldPacks, p) + count * sizeof(NetShieldPack). */
typedef struct { float x, y, z; } NetShieldPack;
typedef struct {
    NetHeader hdr;
    unsigned char count;
    unsigned char pad[3];
    NetShieldPack p[NET_SHIELD_PACK_MAX];
} NetShieldPacks;

/* NetSprayDecal -- see PACKET_SPRAY_DECAL's own doc comment above. */
typedef struct {
    NetHeader hdr;
    int spray_id;
    float x, y, z;
    float nx, ny, nz;
} NetSprayDecal;

/* NetZoneState -- see PACKET_ZONE_STATE's own doc comment above. A fixed-size, self-contained packet:
 * the seed and the id are the whole payload, because sending hundreds of boxes over UDP would be the
 * wrong answer when every client already has the generator. */
typedef struct {
    NetHeader hdr;
    char zone_id[NET_ZONE_ID_MAX];
    unsigned int seed;
    unsigned int idle_ms;   /* how long the zone has been empty (0 while occupied) */
    unsigned char players;
    unsigned char state;    /* zone_registry.h: 0 uninitialized, 1 active, 2 idle */
    unsigned short pad;
} NetZoneState;

/* NetEmpireState -- see PACKET_EMPIRE_STATE's own doc comment above. Both sides clamp the counts to
 * NET_EMPIRE_MAX_*; a packet claiming more entries than the struct holds is refused outright rather than
 * partially trusted. Amounts are counts, not floats: a node holds a small number of units.
 * stockpile is indexed EU_FACTION_NEUTRAL / _ALLY / _HOSTILE (empire_units.h), same order on both sides. */
typedef struct {
    NetHeader hdr;
    unsigned short stockpile[3];
    unsigned char node_count;
    unsigned char cell_count;
    unsigned short node_amount[NET_EMPIRE_MAX_NODES];
    unsigned char cell_owner[NET_EMPIRE_MAX_CELLS]; /* EU_FACTION_* */
} NetEmpireState;

/* NetKitCall -- see PACKET_KIT_CALL's own doc comment above. `item` is a KIT_ITEM_* call item
 * (packages/common/kit.h); the server re-checks it with kit_item_is_vehicle, so a hand-rolled value is
 * a refusal and never a spawn. The three pad bytes keep the payload word-aligned and the size fixed. */
typedef struct {
    NetHeader hdr;
    unsigned char item;
    unsigned char pad[3];
} NetKitCall;

/* NetWowWire -- see PACKET_WOW_WIRE's own doc comment above. The 64-byte array is a RECEIVE BOUND, not
 * what goes on the wire: a sender writes exactly `sizeof(NetHeader) + 1 + len` bytes -- 19 for a cast, 51
 * for a 38-byte AUTH frame -- and the receiver refuses any datagram where `header + 1 + len` exceeds the
 * size it actually got. Sending the whole struct was the old 80-byte habit; the trim is pinned by
 * packages/protocol/wow_wire_test.c's air-budget test and exercised over UDP by the E2E. */
typedef struct {
    NetHeader hdr;
    unsigned char len;
    unsigned char bytes[64];
} NetWowWire;

/* NetBrickState -- see PACKET_BRICK_STATE's own doc comment above. key_lo/key_hi are the two halves
 * of the 30-bit cell key (ix | iy<<10 | iz<<20) so the entry has no padding or endianness trap. */
#define NET_BRICK_MAX_ENTRIES 40
typedef struct {
    unsigned short parent;
    unsigned short key_lo;
    unsigned short key_hi;
    unsigned char hp;
    unsigned char pad;
} NetBrickEntry;

typedef struct {
    NetHeader hdr;
    unsigned char count;
    unsigned char pad[3];
    NetBrickEntry e[NET_BRICK_MAX_ENTRIES];
} NetBrickState;

/* NetVehicleState -- see PACKET_VEHICLE_STATE's own doc comment above. NET_VEHICLE_MAX_COMPONENTS must
 * match SALVAGE_MAX_COMPONENTS and NET_VEHICLE_MAX_ENTRIES must match MAX_BUGGIES; vehicle_salvage_test
 * asserts both. NET_VEHICLE_HP_MAX is the ceiling an entry's hp byte may carry (SALVAGE_HULL is 300 for
 * the WHOLE car, and no single component is above 120). */
#define NET_VEHICLE_MAX_COMPONENTS 5
#define NET_VEHICLE_MAX_ENTRIES    16
#define NET_VEHICLE_HP_MAX         255
typedef struct {
    unsigned char id;                                   /* buggy slot, 0..MAX_BUGGIES-1 */
    unsigned char kind;                                 /* 0 buggy, 1 rocket car */
    unsigned char alive_mask;                           /* bit per component, set = still attached */
    unsigned char detached_mask;                        /* cumulative: what has EVER come off */
    unsigned char hp[NET_VEHICLE_MAX_COMPONENTS];       /* absolute hull points, not a fraction */
    /* POLICE (2026-11-05). kind stays "what airframe" (0 buggy, 1 rocket car); a cruiser is a rocket car
       with bit 0 set, and bit 1 is its SIREN sounding right now. Both are state the server already
       simulates, so a remote cruiser is a cruiser on every client -- livery, lightbar and wail -- instead
       of a plain red car whose driver is visibly boosting in silence. Bits, not a second kind number,
       because "police" is not a different airframe and the salvage masks/hp layout must not move. */
    unsigned char flags;                                /* bit 0 police, bit 1 siren, bit 2 ice cream truck, bit 3 song */
    unsigned char pad[2];                               /* keeps the entry 16 bytes and aligned */
    unsigned int seed;                                  /* the car's identity, for the salvage roll */
} NetVehicleEntry;

typedef struct {
    NetHeader hdr;
    unsigned char count;
    unsigned char pad[3];
    NetVehicleEntry e[NET_VEHICLE_MAX_ENTRIES];
} NetVehicleState;

/* NetHorseState / NetHorseEntry -- see PACKET_HORSE_STATE's own doc comment above.
 * NET_HORSE_MAX_ENTRIES must match MAX_HORSES; horse_test.c asserts it. `occupant` is a short so the
 * "nobody is riding" case is expressible as -1 rather than a magic 255. `stamina` is milli 0..1000
 * (HORSE_STAMINA_MAX_MILLI), clipped on arrival. `goal` is HORSE_GOAL_* and is clipped the same
 * way. No float compresses the occupancy fields: a horse is a 40-byte entry, and a town has eight. */
#define NET_HORSE_MAX_ENTRIES 8
typedef struct {
    unsigned char  slot;      /* horse slot, 0..MAX_HORSES-1 */
    unsigned char  goal;      /* HORSE_GOAL_* */
    unsigned char  skin;      /* HORSE_SKIN_* */
    unsigned char  ground;    /* 1 = hooves down */
    short          occupant;  /* rider player id, -1 = loose */
    unsigned short stamina;   /* 0..HORSE_STAMINA_MAX_MILLI */
    unsigned char  carrots;
    unsigned char  pad;
    float x, y, z;
    float yaw;
    float speed;              /* m/s along yaw, for the leg swing */
} NetHorseEntry;

typedef struct {
    NetHeader hdr;
    unsigned char count;
    unsigned char pad[3];
    NetHorseEntry e[NET_HORSE_MAX_ENTRIES];
} NetHorseState;

/* NetHorseEvents -- see PACKET_HORSE_EVENTS' own doc comment above. One row per relayed REFLUX
 * action, type + the three I32 scalars REFLUX itself carries. */
#define NET_HORSE_EVENT_MAX 8
typedef struct {
    int type;   /* REFLUX_ACTION_HORSE_* */
    int a, b, c;
} NetHorseEvent;

typedef struct {
    NetHeader hdr;
    unsigned char count;
    unsigned char pad[3];
    NetHorseEvent e[NET_HORSE_EVENT_MAX];
} NetHorseEvents;

/* NetCitizenEvents -- see PACKET_CITIZEN_EVENTS' own doc comment above. Same shape as NetHorseEvents
 * (a type plus the three I32 scalars REFLUX carries); the family predicate, not the packet, is what
 * bounds what a peer is allowed to say. */
#define NET_CITIZEN_EVENT_MAX 8
typedef struct {
    int type;   /* REFLUX_ACTION_CITIZEN_* */
    int a, b, c;
} NetCitizenEvent;

typedef struct {
    NetHeader hdr;
    unsigned char count;
    unsigned char pad[3];
    NetCitizenEvent e[NET_CITIZEN_EVENT_MAX];
} NetCitizenEvents;

/* NetHorseInteract -- see PACKET_HORSE_INTERACT's own doc comment above. `goal` is read only for
 * HORSE_INTERACT_SET_GOAL (HORSE_GOAL_*), and is clipped on arrival like every other untrusted
 * field: an out-of-range goal is a refusal, never a horse told to do something undefined. */
typedef struct {
    NetHeader hdr;
    unsigned char slot;    /* horse slot the player is asking about */
    unsigned char action;  /* HORSE_INTERACT_* */
    unsigned char goal;    /* HORSE_GOAL_* for SET_GOAL; 0 otherwise */
    unsigned char pad;
} NetHorseInteract;

/* NetVesselInput -- see PACKET_VESSEL_INPUT. 20 bytes (NetHeader is 12 once aligned); asserted in vessel_test.c. */
typedef struct {
    NetHeader hdr;
    unsigned char vessel_id;     /* pool slot, 0..MAX_VESSELS-1 */
    unsigned char kind;          /* VESSEL_INPUT_* */
    signed char   throttle;      /* -100..100 -> -1.00..1.00 */
    signed char   rudder;        /* -100..100 */
    signed char   trim;          /* -100..100 */
    unsigned char buttons;       /* bit0 dismount; bits 1-7 reserved and ignored */
    unsigned short client_tick;  /* the client's input counter: the server only uses it to drop stale input */
} NetVesselInput;

/* NetChat -- see PACKET_CHAT's own doc comment above. Every string is NUL-terminated by the receiver before use
 * (never trusted to be), and `from` on a client -> server packet is ignored: the server fills it from the name
 * it bound to the sender's slot. */
typedef struct {
    NetHeader hdr;
    unsigned char op;      /* chat_channel_rules.prn op-* */
    unsigned char kind;    /* chk-* on a message */
    unsigned char code;    /* note-* on a notice */
    unsigned char number;  /* unused on the wire today: channel numbers are each client's own (WoW-style) */
    char channel[NET_CHAT_NAME];
    char from[NET_CHAT_NAME];
    char to[NET_CHAT_NAME];
    char text[NET_CHAT_TEXT];
} NetChat;

/* NetHorsePiles -- see PACKET_HORSE_PILES' own doc comment above. `horse` is the slot that dropped
 * it, or -1 when the sender does not know -- the same short-with--1 convention NetHorseEntry.occupant
 * uses, so "no horse" is expressible rather than a magic 255. 16 bytes an entry, MAX_HORSE_PILES of
 * them: a full paddock is one comfortable datagram. */
#define NET_HORSE_PILE_MAX MAX_HORSE_PILES
typedef struct {
    float x, y, z;
    short horse;          /* horse slot that dropped it, -1 = unknown */
    unsigned char pad[2];
} NetHorsePileEntry;

typedef struct {
    NetHeader hdr;
    unsigned char count;
    unsigned char pad[3];
    NetHorsePileEntry e[NET_HORSE_PILE_MAX];
} NetHorsePiles;

typedef struct {
    unsigned int sequence;
    unsigned int timestamp;
    unsigned short msec;
    float fwd; float str;
    float yaw; float pitch;    
    unsigned int buttons;
    int weapon_idx;
} UserCmd;

#define BTN_JUMP   1
#define BTN_ATTACK 2
#define BTN_CROUCH 4
#define BTN_RELOAD 8
#define BTN_USE    16
#define BTN_ABILITY_1 32
#define BTN_VEHICLE_2 64
#define BTN_ULTIMATE 128   /* Bedrock Racers — spend ultimate charge (racing scene only) */
#define BTN_PHEROMONE 256  /* MODE_ZOMBIES/MODE_SURVIVAL pheromone marker throw (G key, apps/lobby),
    BIG_O/NORTHSTAR.md section 10's own command tool. Deliberately its own bit, not reused off
    BTN_USE -- BTN_USE already carries generic door/button/CTF-flag interact semantics
    (story_buttons.h), and this is a dedicated, always-available tool, not a context interact. */

#define BTN_PAINT_NEXT 512   /* ']' -- next spray-can colour (edge-detected in update_weapons) */
#define BTN_PAINT_PREV 1024  /* '[' -- previous spray-can colour */
#define BTN_GEAR_UP   4096   /* BEDROCK RACERS: sequential shift up (E / right bumper) -- rally car only */
#define BTN_GEAR_DOWN 8192   /* BEDROCK RACERS: sequential shift down (Q / left bumper) -- rally car only */
/* BEDROCK RACERS: the clutch pedal, 0 (foot off) .. 15 (floored), in bits 14-17 -- C held = 15, a pad's right stick pulled
   back = analog. Rally car only; the car rate-limits the pedal (PARENA rally-clutch-press/release-milli). */
#define BTN_CLUTCH_SHIFT 14
#define BTN_CLUTCH_MASK  (15u << BTN_CLUTCH_SHIFT)
#define BTN_ABILITY_2 2048   /* secondary fire -- right mouse button, and the controller's LEFT
    trigger (fire is the right trigger, so the left one was the only unclaimed shoulder/shoulder-
    adjacent control). Deliberately its own bit rather than reusing BTN_ABILITY_1: the sniper's zoom
    IS the right mouse button, so folding RMB into the E bit would spend the sniper's storm charges
    every time someone scoped. Two weapons read this bit today: the assault rifle's underbarrel
    grenade and the magnum's spray (update_weapons in physics.h); any future secondary gets it for
    free. */

#define VEH_NONE  0
#define VEH_BUGGY 1
#define VEH_BIKE  2
#define VEH_HELICOPTER 3
#define VEH_HORSE 4   /* Icelandic tölt mount — Toledo 1040 CE */
#define VEH_DRONE 5   /* quadcopter -- packages/simulation/drone_flight.h (RECON and the micro FLY) */
#define VEH_AIRPLANE 6 /* fixed-wing transport -- packages/simulation/airplane_flight.h */

/* Bedrock Racers item slots — held one at a time, consumed via BTN_ABILITY_1 */
#define RACE_ITEM_NONE  0
#define RACE_ITEM_BOOST 1
#define RACE_ITEM_SHIELD 2
#define RACE_ITEM_TRAP  3

/* Documents the PACKET_RACING_STATE per-racer wire layout (8 bytes, packed,
 * no padding): client_id(1) lap(1) checkpoint_idx(1) item_slot(1)
 * ultimate_charge(1) speed(4, LE float). This struct would NOT match that
 * layout if cast directly onto the buffer — the compiler pads after the 5th
 * char to align `speed`, growing it to 12 bytes. Parse the wire format by
 * hand (see net_process_racing_state() in apps2/lobby/src/main.c), not via
 * a cast to this type. */
typedef struct {
    unsigned char client_id;
    unsigned char lap;
    unsigned char checkpoint_idx;
    unsigned char item_slot;
    unsigned char ultimate_charge; /* 0-100 */
    float speed;
} RacingTelemetry;

typedef struct {
    int id;
    int dmg; int rof; int cnt; float spr; int ammo_max;
} WeaponStats;

static const WeaponStats WPN_STATS[MAX_WEAPONS] = {
    {WPN_KNIFE,   200, 20, 1, 0.0f,  0},
    {WPN_MAGNUM,  45, 25, 1, 0.0f,  8},
    {WPN_AR,      20, 6,  1, 0.04f, 30},
    {WPN_SHOTGUN, 128, 17, 8, 0.15f, 8},
    {WPN_SNIPER,  101, 52, 1, 0.0f,  5},
    {WPN_KATANA,   40, 28, 1, 0.0f,  0},
    {WPN_MISSILE, 130, 95, 1, 0.0f,  3},
    {WPN_BOW,    110, 24, 1, 0.0f,  12},   /* at full draw; the rest is bow_rules.prn's */
    {WPN_HAMMER,  70, 42, 1, 0.0f,  0},
    {WPN_SPRAYCAN, 0, 1, 0, 0.0f,  0}
};

typedef struct {
    int active; float x, y, z; float vx, vy, vz; int owner_id;
    int bounces_left;
    int damage;
    unsigned char scene_id;
    float splash_radius; /* 0 = point damage (existing behavior); >0 = AOE detonation, see explode_splash() */
    /* gravity -- units/tick^2 pulling the projectile down, 0 = dead straight (every weapon but the
     * AR underbarrel grenade). Integrated in update_projectiles (local_game.h) so the arc is the
     * same on every host that runs the sim. */
    float gravity;
    /* weapon -- which weapon fired it, handed to explode_splash so the blast carries the right id
     * into the map-damage hook: an AR grenade carves brick with the AR multiplier, a missile with
     * the rocket multiplier (PARENA/stdlib/shankpit/brick_rules.prn). */
    int weapon;
} Projectile;

typedef struct {
    unsigned char id; 
    unsigned char scene_id;
    unsigned char is_bot;
    signed char team_id;
    unsigned int last_seq;
    float x, y, z; float yaw, pitch;
    unsigned char current_weapon;
    unsigned char state;
    unsigned char health;
    unsigned char shield;
    unsigned char is_shooting;
    unsigned char crouching;
    float reward_feedback; 
    unsigned char ammo;
    unsigned char in_vehicle;
    signed char carried_flag_team_id;
    unsigned char hit_feedback; 
    unsigned char storm_charges;
    unsigned short kills;
    unsigned short deaths;
    unsigned short death_elapsed_ms;
    unsigned short death_duration_ms;
    float death_dir_x;
    float death_dir_z;
    // reload_timer / ability_cooldown -- S459-47, founder real-time (SHANKPIT bot-league
    // observation feedback): "also gun reload state" + "make sure the features understand that
    // there are 2 different cooldowns" (WPN_SNIPER's storm-charge activation and WPN_KATANA's
    // dash both gate on the SAME server-side PlayerState.ability_cooldown timer -- see
    // packages/common/physics.h's katana_try_start_dash/update_weapons: activating sniper storm
    // sets ability_cooldown=480 AND grants storm_charges=5; the katana dash can't fire again
    // until that same shared cooldown reaches 0, even though storm_charges (unspent sniper
    // "ultimate ammo") persists independently and stays available whenever the player switches
    // back to the sniper -- these are two real, distinct, independently-tracked resources, not
    // one). Neither field existed on the wire before this commit -- a real, honest gap named in
    // docs/BOT_TRAINING_NORTHSTAR.md's first draft, closed here. Raw server ticks remaining (0 =
    // ready), not pre-normalized, so a consumer can scale against whichever real constant is
    // relevant (RELOAD_TIME_FULL/RELOAD_TIME_TACTICAL for reload_timer; the real, weapon-specific
    // ability cooldown constants in physics.h -- 260/340/420/480 -- for ability_cooldown).
    unsigned short reload_timer;
    unsigned short ability_cooldown;
    // kill_streak -- S459-52, real multikill mechanic (see PlayerState.kill_streak's own doc
    // comment in this same file for the full design). The real, persistent, rolling-window kill
    // count -- a consumer (the reward function, a future client-side "DOUBLE KILL" HUD callout)
    // detects a NEW multikill by combining this with the existing `kills` delta: kills increased
    // this tick AND kill_streak >= 2 means a real double-kill-or-higher just landed, with
    // kill_streak itself telling you which tier.
    unsigned char kill_streak;
    // vx/vy/vz -- S459-69, real fix for jump "rubberbanding" (S459-65/67/68's own real, named
    // root cause and the lesson from S459-68's failed attempt at reconstructing it without wire
    // support: velocity cannot be safely estimated from two position samples across an arbitrary
    // network interval when acceleration isn't constant in between -- jumping is exactly that
    // case, gravity + the instant JUMP_FORCE impulse mean vy swings hard and fast every tick).
    // The real, correct fix: put the server's own EXACT velocity on the wire so
    // client_reconcile_local_player can set it directly, not guess it. Real, honest cost: 12
    // bytes per player per snapshot -- negligible against this protocol's own real measured sizes
    // (a typical few-hundred-byte snapshot, nowhere near MTU, see S459-65/66's own investigation).
    float vx, vy, vz;
    // anim_override -- S470, real wire counterpart to PlayerState's own field of the same name
    // (see its doc comment for the full 0/1/2 GREET/DANCE convention). Only ever non-zero for a
    // story_ai-controlled bot mid-greet; a real, honest 1 byte/player/snapshot cost, same
    // "negligible against this protocol's own real measured sizes" reasoning vx/vy/vz's own
    // comment above already gives.
    unsigned char anim_override;
    // forced_kit -- wire counterpart to PlayerState's own field of the same name (S492). Same
    // real 1 byte/player/snapshot cost as anim_override above; 0 = auto, 1..5 = an explicit kit.
    unsigned char forced_kit;
    // third_person -- wire counterpart to PlayerState's own field of the same name (S536, engine
    // merge continuation). Same real 1 byte/player/snapshot cost as forced_kit above. Deliberately
    // a SEPARATE flag from forced_kit, not folded into it -- MODE_TYLER's own Duck phase was the
    // first real caller and originally gated the camera directly on "forced_kit==AI_KIT_LEELA",
    // but camera perspective and character skin are two independent concerns (a future mode could
    // want third-person on the player's own default skin, or a forced skin viewed in first person)
    // -- see draw_scene's own camera-selection block in apps/lobby/src/main.c for the real,
    // generalized consumer.
    unsigned char third_person;
    // shield_regen_since_ms -- the shield regen clock (PARENA stdlib/shankpit/shield_regen_rules.prn:
    // four seconds vulnerable after the last hit, then a one-second tick worth 1..10). Milliseconds
    // since the hit that started the current clock, already capped at the host's ten-minute ceiling.
    // Deliberately the ELAPSED number and not a deadline: it is clock-free, so a client re-anchors it
    // on its own clock (SDL_GetTicks) and the prediction tick, the HUD countdown and a training client
    // all read one number instead of each keeping a private, drifting copy. 4 bytes/player/snapshot.
    unsigned int shield_regen_since_ms;
    // Floating combat text (PARENA-based): damage numbers shown above actors.
    signed short combat_text_damage;
    unsigned int combat_text_time;
    unsigned char combat_text_type;
    /* what the others see of a katana: phase (3 bits), side (2, a guard in the middle is REST's side 1), how far on (3).
       It sits in what was padding: the struct is as long as before. */
    unsigned char sword;
} NetPlayer;

typedef struct {
    unsigned char id;
    unsigned char scene_id;
    unsigned char active;
    unsigned char grounded;
    float x, y, z;
    float vx, vy, vz;
    float yaw;
    float pitch_visual;
    float roll_visual;
    float rotor_angle;
    float rotor_speed;
    unsigned char health;
    signed char occupant_player_id;
} NetHelicopter;

typedef struct {
    unsigned char id;
    unsigned char scene_id;
    unsigned char active;
    unsigned char grounded;
    float x, y, z;
    float vx, vy, vz;
    float yaw;
    float pitch;
    float roll;
    float steer;
    signed char occupant_player_id;
} NetBuggy;

typedef struct {
    int version;
    float w_aggro;
    float w_strafe; float w_jump; float w_slide; float w_turret; float w_repel;
    float w_retreat; /* health-aware retreat multiplier (activated when hp < 30%) */
} BotGenome;

/* the katana in hand (packages/simulation/sword.h; every number is PARENA's sword_rules.prn). All zeroes is a rested blade. */
enum { SWORD_REST = 0, SWORD_WIND, SWORD_READY, SWORD_CUT, SWORD_RECOVER, SWORD_GUARD, SWORD_REEL };
enum { SWORD_LEFT = 0, SWORD_RIGHT, SWORD_OVER, SWORD_THRUST, SWORD_MIDDLE };
typedef struct {
    unsigned char phase, side;              /* SWORD_*; which side the cut comes from, or the guard is on */
    unsigned char live, was_shoot, queued;  /* it was out last tick; the trigger last tick; a press that waits for the end of this */
    unsigned char how;                      /* RECOVER: from what (sword-recover-ms) */
    unsigned char npc, want;                /* an AI's hands: it faces (sin yaw, cos yaw), and asks for side want - 1 */
    unsigned char stopped, last;            /* wound up: let go already; cutting: it is through. The side of the cut before */
    unsigned char hit[16];                  /* who this cut has had, one bit a slot */
    short bodies;                           /* and how many */
    unsigned char scraped;                  /* it has struck sparks off a wall already */
    unsigned char legend, fed;              /* 0, or which legendary katana (sword_legend_rules.prn); this swing has drawn blood */
    unsigned char seen;                     /* sword_pack of all this, each tick: what a recording and the others get */
    unsigned char grade, tap, extra;        /* the swing timer: how near the line this cut was played (2 dead on), the last press was; a second cut to come */
    short t, len, press;                    /* ticks into the phase, its length, ticks since the press */
    short pct, slow;                        /* an AI's damage and wind-up in percent, 0 = as written */
    int tired, rest_ticks;                  /* 0 fresh .. 1000 the guard breaks (hundredths); since the last blow on it */
    int riposte;                            /* ticks left to answer in */
    int power, cuts;                        /* what is left in the blade; how many cuts were begun (a swing's number) */
    float mx, my, yaw0, pitch0;             /* how the view has just moved; where it was last tick */
    float from[3];                          /* the pose this phase began in: yaw, pitch (radians), reach */
    float ox, oy, oz, oyaw, opitch, of;     /* the sweep: where all of it was last tick */
} SwordState;

/* Taking cover and climbing (packages/simulation/cover.c; docs2/specs/COVER_AND_CLIMBING.md). Local sim only, not on the wire. Left and
   right are as you face the wall. */
enum { COVER_OFF = 0, COVER_COMING, COVER_HELD };
typedef struct CoverState {
    int on;                     /* COVER_* */
    int kind;                   /* 1 something low, to kneel behind and shoot over; 2 a wall */
    int way;                    /* the way out: -1 round its left end, 1 round its right, 2 over it, 0 none from here */
    int shot;                   /* what the trigger does now: 0 nothing, 1 a blind shot, 2 you are out, or coming out */
    int outward;                /* you look away from it: everything as in the open */
    float nx, nz, top;          /* out of the wall, towards you; the height of its top, world */
    float left, right;          /* how far it goes on to either side of you, units; 99 = no end near */
    float out, wide;            /* 0 tucked in .. 1 out; how wide a blind shot goes */
    float reach[3], gun[3];     /* where the gun (and the eye) is when you are out, and where it is now, both from where it usually is */
    int hidden; float mark[3];  /* nobody in front sees you; what there is of you to see and to aim at, from your feet */
    int hit_pct, pin_ms, pin_gap_ms;                        /* how much of their chance is left, out of it; how long they shoot at it once you are gone, how often */
    int climb;                  /* 0, 1 going over something, 2 going up onto it */
    float from[3], lip[3], to[3], climb_at, climb_yaw;      /* from .. over the lip .. to; how far along, 0..1 */
    int climb_ms;
    int near_kind, near_climb;  /* what there is right in front of you: for the prompt */
    int took, overs, ups, left_it;                          /* how often so far: the client plays their sounds */
    int thumb, can;             /* set by the host: they play on glass; this body takes cover and climbs at all (0: it does not) */
    int want, key_was, jump_was, lost, shoved, look_in, edges_in;
    unsigned fire_ms, away_ms, rest_ms, dry_ms;
    float px, py, pz;
    int running, runs, run_hit_pct; float spent;            /* flat out (cover_run); how much of your breath is gone, 0..1 */
} CoverState;

typedef struct {
    int id;
    int scene_id;
    int active; int is_bot;
    int team_id;
    float x, y, z; float vx, vy, vz; float yaw, pitch; int on_ground;
    // ground_friction -- S478b, founder real-time: "make the material friction stuff working per
    // cube" -- resolved by resolve_collision (physics.h) every tick a landing branch sets
    // on_ground, from whichever box's own material the player is actually standing on (falls
    // back to physics.h's own global FRICTION constant for the flat-floor/terrain case, which
    // has no material). apply_friction reads this instead of the flat global constant. Not
    // networked (NetPlayer, protocol.h's own wire struct) -- a real, server/lobby-only physics
    // input, same class as e.g. dash_vx/dash_vy/dash_vz above, never something a client needs to
    // see.
    float ground_friction;
    float in_fwd;
    float in_strafe;
    int in_jump; int in_shoot; int in_reload; int crouching; int in_use; int in_bike;
    int in_pheromone; /* BTN_PHEROMONE, see its own doc comment above -- MODE_ZOMBIES/MODE_SURVIVAL
        only; witness_ai_try_throw_pheromone reads this and self-rate-limits, so holding the key is
        safe and simply re-throws on its own cooldown (same "no edge-trigger needed" reasoning
        in_use's own story-button consumer needs a rising edge for, this doesn't). */
    int use_was_down; int bike_was_down;
    int in_ability;
    int in_ability2; /* BTN_ABILITY_2 -- secondary fire (AR underbarrel grenade) */
    int in_roll;     /* -1/0/+1 -- a commanded barrel roll in the C-110 (J / left-arrow, L / right-arrow).
                        LOCAL input only: it is read by local_game.h's airplane tick, not carried in
                        UserCmd/snapshots. A networked match rolls on the pilot's screen and the
                        attitude is what replicates, not the keypress. */
    int in_lift;     /* the ROCKET CAR's four lift nozzles (Space). LOCAL input only, exactly like
                        in_roll: it is read by local_game.h's buggy tick and never carried in
                        UserCmd/snapshots -- what replicates is where the car ends up, not the key. */
    int in_boost;    /* the ROCKET CAR's rear nozzle (Shift). LOCAL input only, same reasoning. */
    int in_paint_next; int in_paint_prev; int paint_btn_prev; /* spray can colour cycle, see WPN_SPRAYCAN */
    /* BEDROCK RACERS rally car: shift buttons, and the stick/keys before shankpit_apply_usercmd_inputs normalises
       fwd/strafe into a unit walk vector (a car wants full throttle AND full lock at once). */
    int in_gear_up; int in_gear_down;
    float in_clutch;   /* the clutch pedal the driver asks for, 0 (foot off) .. 1 (floored), from BTN_CLUTCH_MASK */
    float in_drive_fwd; float in_drive_steer;
    int current_weapon; int ammo[MAX_WEAPONS];
    int reload_timer; int attack_cooldown;
    int is_shooting; int jump_timer;
    int health; int shield; int shield_regen_timer; int state;
    // Shield regen (PARENA stdlib/shankpit/shield_regen_rules.prn, host half in
    // packages/simulation/shield_regen.h): the shield held when damage last landed, and when it
    // landed (ms). That pair IS the counter -- a hit rewrites both, which is what makes "the four
    // seconds restart". Pure function of the pair, so the tick never double-counts.
    int shield_regen_base; unsigned int shield_regen_at_ms;
    int kills; int deaths; int hit_feedback; float recoil_anim;
    // kill_streak / last_kill_time_ms -- S459-52, founder real-time: "add double kills to
    // SHANKPIT and then make the bot double kill aware in terms of rewards (spike)" / "same for
    // tripple kill" / "same for killtacular (4)" / "im aware that in 4 player pvp killtacular is
    // impossible thats fine implement it still 4 player is just what we are doing right now."
    // Real, standard multikill mechanic (Halo's own real naming/window convention: consecutive
    // kills land within MULTIKILL_WINDOW_MS of each other, tracked PER ATTACKER regardless of
    // that attacker's own deaths in between -- a real kill-RATE streak, not a life streak).
    // kill_streak is the real, persistent count of kills landed within the current rolling
    // window; last_kill_time_ms is when the most recent one landed. Both live on PlayerState
    // (server-authoritative, like every other combat stat here) and reach the wire via
    // NetPlayer.kill_streak (protocol.h) -- see phys_enter_death_state's own doc comment in
    // physics.h for exactly where this updates.
    int kill_streak;
    unsigned int last_kill_time_ms;
    int level;
    int xp;
    int xp_to_next;
    unsigned int last_xp_award_time;
    int in_vehicle;
    int vehicle_type;
    int bike_gear;
    int vehicle_cooldown;
    unsigned int portal_cooldown_until_ms;
    float accumulated_reward; 
    BotGenome brain;
    unsigned int last_hit_time;
    unsigned int respawn_time;
    unsigned int death_time_ms;
    unsigned int death_duration_ms;
    float death_dir_x;
    float death_dir_z;
    int storm_charges;
    int ability_cooldown;
    int katana_slash_timer;
    int dash_timer;
    float dash_vx;
    float dash_vy;
    float dash_vz;
    int dash_hit_count;
    int dash_hit_targets[8];
    unsigned int stunned_until_ms;
    unsigned int stun_immune_until_ms;
    float run_phase;
    float run_weight;
    int carried_flag_team_id;
    unsigned int ctf_last_flag_event_ms;
    unsigned int ctf_melee_cooldown_ms;
    int ctf_bot_intent;
    float ctf_cumulative_reward;
    float ctf_last_reward;
    unsigned int ctf_last_stuck_ms;
    float ctf_last_objective_progress;
    /* Bedrock Racers — only meaningful while scene_id == SCENE_RACE_TRACK,
     * populated from PACKET_RACING_STATE (net_process_racing_state()). */
    int race_lap;
    int race_checkpoint_idx;
    int race_item_slot;
    int race_ultimate_charge;
    /* anim_override -- S470, founder real-time: "have them wave to the player when the player
       gets close and then dance before resuming patrol." story_ai.c's own ai_run_greet is the
       only writer (via ai_reset_input's own per-tick reset to 0, same convention as every other
       per-tick AI input field on this struct); the client-side render path
       (draw_player_skin_mannequin -> gband_skel_npc_draw) is the only reader. 0 = auto (the
       existing movement-driven idle/walk pick), 1 = GREET, 2 = DANCE -- kept in sync BY HAND
       with GOLDENBAND's own GBAND_SKEL_NPC_ANIM_* constants (gband_skel_npc.h), same class of
       manual cross-module sync gband_skel_npc.c's own GBAND_SKEL_NPC_MOVE_EPSILON comment
       already documents (no shared header between story_ai.c and gband_skel_npc.h by design). */
    int anim_override;
    /* forced_kit -- S492's own real, named "deeper gap" closed: a NOCK-authored LevelCharacter's
       chosen robot model, set once at story_ai_spawn_enemy() and never touched again (unlike
       anim_override above, which is a real per-tick value) -- distinct from AIRole (behavior).
       0 = auto (the existing connection-order round-robin / witness_ai role-based pick in
       draw_player_skin_mannequin), 1..5 = an explicit MANNEQUIN/STAN/MIKE/LEELA/GEORGE choice,
       kept in sync BY HAND with internal/shankpit.AIKit* (IDUNA) and this same file's own
       draw_player_skin_mannequin kits[5] array order -- same class of manual cross-boundary sync
       AIRole's own comment above already accepts. */
    int forced_kit;
    /* third_person -- S536, the BIG_O<->SHANKPIT/PAPERCRAFT engine-merge track's own continuation
       past the MODE_TYLER demo pass. That pass proved PAPERCRAFT's real orbit-camera formula
       (PAPERCRAFT/apps/client/src/main.c) ported cleanly into this engine's pre-existing cx/cz/
       cam_y third-person mechanism (already live for vehicles/death-cam), but gated the whole
       thing on "MODE_TYLER && forced_kit==AI_KIT_LEELA" -- a demo-shaped hack, not a real engine
       capability, since it hard-coded BOTH a specific game mode AND a specific character skin as
       the trigger for a genuinely mode-agnostic, skin-agnostic camera choice. This field is the
       fix: a real, standalone, server-authoritative third-person toggle any mode can set on any
       player independent of forced_kit, matching forced_kit's own "0 = auto/off" convention (0 =
       first person, 1 = third person). tyler_apply_phase_override (apps/server/src/main.c) is
       still the only real caller this pass (the Duck phase sets it alongside, not instead of,
       forced_kit=AI_KIT_LEELA) -- the real target consumer is MODE_STORY's own not-yet-built
       night/social-stealth register (BIGO_ENGINE_MERGE_NORTHSTAR.md's own "night" phase), which can
       now set this flag directly whenever it lands, without needing a third camera branch. */
    int third_person;
    /* card #487 (survival guns as world items): when weapon_gated, only weapons whose bit is set in
       weapon_owned_mask can be equipped (local_update). 0/0 = every weapon, i.e. all other modes, unchanged. */
    int weapon_gated;
    unsigned int weapon_owned_mask;
    /* hammer_cast_ticks -- remaining ticks of WPN_HAMMER's E cast (0 = not casting), and
       hammer_tower_ready, raised exactly once when a cast lands and consumed by local_game.h's
       tick, which actually builds the tower (physics.h cannot see the NPC population, see
       packages/simulation/hammer_tower.h). Pure simulation state, never on the wire -- the same
       class as in_roll/in_lift/in_boost above. */
    int hammer_cast_ticks;
    int hammer_tower_ready;
    /* Floating combat text: last damage dealt/taken for on-actor display. */
    int combat_text_damage;
    unsigned int combat_text_time;
    unsigned char combat_text_type; /* 0 = damage, 1 = heal, 2 = shield */
    float body_scale; /* how big a target this body is; 0 = the ordinary size (BIG_O's titans are bigger); below 0 = the host says what hits it (physics.h g_phys_body_ray_hook) */
    int health_max;             /* this body's own maximum health; 0 = the ordinary one (BIG_O's hero has his own) */
    unsigned int spray_heal_ms; /* when the spray can last gave health */
    SwordState sword;           /* the katana: not on the wire but for NetPlayer.sword, what others see of it */
    int bow_draw, bow_pulled;   /* the bow: ticks drawn, and was the trigger held last tick. sword.seen carries the draw to the others */
    int swims;                  /* 0 dry, 1 wading, 2 swimming (physics.h g_phys_water_hook); local sim only */
    int rides;                  /* a skateboard: 0 none, 1 it rolls or is in the air, 2 on an edge (physics.h g_phys_board_hook); local sim only */
    int in_cover;               /* the cover key; local sim only */
    CoverState cover;
} PlayerState;

typedef struct {
    int active; unsigned int timestamp;
    float x, y, z;
    float vx, vy, vz;
} LagRecord;

typedef struct {
    float forward;
    float yaw;
    float strafe;
    int ascend;
    int descend;
} HeliInputState;

typedef struct {
    int active;
    int id;
    int scene_id;
    float x, y, z;
    float vx, vy, vz;
    float yaw;
    float pitch_visual;
    float roll_visual;
    float rotor_angle;
    float rotor_speed;
    float collective;
    int health;
    int occupant_player_id;
    int grounded;
    HeliInputState input;
    /* flight-model state (heli_rules.prn via net_sim.h); server/local only, not on the wire -- the
       clients draw pitch_visual/roll_visual, which are derived from these */
    float att_pitch, att_roll;   /* degrees, + = nose down / banked right */
    float yaw_rate;              /* degrees per tick, + = turning right */
} HelicopterState;

typedef struct {
    int active;
    int id;
    int scene_id;
    float x, y, z;
    float vx, vy, vz;
    float yaw;
    float pitch;
    float roll;
    float steer;
    float throttle;
    int health;
    int occupant_player_id;
    int grounded;
    /* extrapolation anchor — not serialised, local client only */
    float snap_x, snap_y, snap_z;
    float snap_vx, snap_vy, snap_vz;
    float snap_yaw;
    float snap_yaw_rate_dps; /* deg/s measured from consecutive snapshots */
    unsigned int snap_recv_ms;
    /* ROCKET CAR (Bedrock Racers port; physics.h simulate_rocket_car_state). rocket != 0 runs the
       rocket profile instead of the ordinary buggy one, and tank is its air supply in centi-units
       (0..rocket_tank_max(), 10000 by default). Appended after the snap_* extrapolation scratch
       fields, which are already client-local only, so the replicated fields above are untouched. */
    int rocket;
    int tank;
    /* ORIGIN (LEVEL_VEHICLE_ORIGIN_*): a civilian car unless the level said otherwise. Local sim
       only for now -- PACKET_VEHICLE_STATE carries parts, not provenance, and a garage reads it on
       the authority. Appended here for the same reason rocket/tank are: the replicated fields above
       stay untouched. */
    int origin;
    /* POLICE (LEVEL_VEHICLE_POLICE): a rocket car in livery with a siren. police is the KIND, siren is
       the DRIVER'S COMMAND this tick (boost or lift held, written by simulate_rocket_car_state).
       Whether it actually sounds, and which siren, is PARENA's rule (siren_rules.prn siren-trigger),
       applied by the host that owns the speaker -- a silent dedicated server still simulates both bits.
       Appended after origin for the same reason rocket/tank/origin were: the replicated fields above
       stay untouched. */
    int police;
    int siren;
    /* ICE CREAM (LEVEL_VEHICLE_ICE_CREAM): a vendor truck. ice_cream is the KIND; song is whether its jingle
       is sounding this tick -- a moving vendor, per PARENA's icecream-trigger -- and is written by
       simulate_rocket_car_state so a remote host hears the song the server is simulating. Carried in
       NetVehicleEntry.flags bit 2/3 for the same reason police/siren are: kind is the airframe, these are
       state. Appended last, as rocket/tank/origin/police were, so the replicated fields stay untouched. */
    int ice_cream;
    int song;
    /* RALLY (BEDROCK RACERS, 2026-12-19; packages/common/rally_car.h + PARENA rally_rules.prn). rally != 0 runs the
       rally car: a real drivetrain (engine rpm, a five-speed sequential box + reverse, the automatic or the driver's
       shifts), tyre grip per surface and a handbrake. Appended last for the same reason every kind above was: the
       replicated fields stay untouched; PACKET_RACE_STATE carries rpm/gear to the clients. */
    int rally;
    float rpm;            /* engine revs */
    int gear;             /* 0 = reverse, 1..5 forward */
    int shift_ticks;      /* > 0 while a shift is in progress (no drive) */
    int manual;           /* 1 = the driver shifts (gear up / gear down), 0 = the automatic */
    int shift_prev;       /* last tick's shift buttons (bit 0 up, bit 1 down), for edge detection */
    int reverse_hold;     /* ticks the brake has been held at a standstill (engages reverse) */
    int surface;          /* rally_rules surface id under the car this tick */
    float steer_wheel;    /* the road-wheel angle the driver has wound on, -1..1 of lock */
    float slip;           /* 0..1: how hard the tyres are sliding (sideways or spinning) -- sound and smoke */
    int wheelspin;        /* 1 when the drive exceeded traction this tick */
    int braking;          /* 1 when the brakes or handbrake are on (brake lights) */
    /* THE CLUTCH (2026-12-20, rally_car.h): appended last for the same reason. clutch_manual != 0 once the driver has
       touched the clutch: from then the engine is its own spinning mass joined to the box by the clutch, and it can stall. */
    int clutch_manual;
    float clutch_pedal;   /* where the pedal is, 0 (foot off, engaged) .. 1 (floored, free) */
    int clutch_locked;    /* 1 while the engine and the gearbox turn together (no slip) */
    int stalled;          /* 1 = the engine is dead */
    int crank_ticks;      /* how long the starter has been turning it */
    /* LONG-TRAVEL SUSPENSION (2026-12-21, BIG_O's street cars): susp != 0 puts the body on springs (physics.h
       buggy_settle_on_springs) that climb kerbs, crates and bodies. Appended last, local sim only, as above. */
    int susp;
    int livery;           /* BIG_O: 0 = by id, 1 = The Men's black, 2 and up = paint livery - 2 (bigo_cars_paint; drawing only) */
    /* 0 on a car just put down (every spawn zeroes the struct). Its parts and its fire live beside this array, by slot, and
       a slot is used again and again: buggy_tick_all (local_game.h) gives a car with fitted == 0 whole parts and a cold fire
       before anything else, then sets it. Appended last, local sim only, as above. */
    int fitted;
    int street;           /* which street car it is (PARENA street_car_rules.prn): 0 the rally car, 1.. a taxi, a van... Needs susp; local sim only */
    int boat;             /* it floats, and nothing else of the above drives it (physics.h g_phys_boat_hook); local sim only */
    int tow_on;           /* a big rig's trailer (physics.h buggy_tow): it has been hung on; which way it points and leans, and where the hitch was */
    float tow_yaw, tow_pitch, tow_hx, tow_hz;
} BuggyState;

/* ---- VESSEL (SP-ARCH-VES-001) ---------------------------------------------------------------------------------
 * A boat on the archipelago's water. Decisions in PARENA (stdlib/shankpit/vessel_rules.prn -> vessel_rules.c),
 * integration in packages/simulation/vessel.h, the water in ocean.h. VesselState is POD and self-contained so it can
 * be memcpy'd and memcmp'd (the determinism test does exactly that).
 * Frame: world Y is up. Hull-local x = right, y = up, z = forward; q rotates hull-local into world, so the identity
 * quaternion points the bow along world +Z. */
#define MAX_VESSELS 24
#define NET_VESSEL_MAX_ENTRIES 24   /* must equal MAX_VESSELS (asserted in vessel_test.c) */
#define VEH_VESSEL 7                /* next free VEH_* after VEH_AIRPLANE */

#define VESSEL_FLAG_ACTIVE   1
#define VESSEL_FLAG_GROUNDED 2      /* keel on the bottom: half thrust, no planing (set by the host's terrain query) */
#define VESSEL_FLAG_CAPSIZED 4      /* roll held at the limit: helm dead, throttle to zero, deck unwalkable */
#define VESSEL_FLAG_HELMED   8      /* someone has the wheel */
#define VESSEL_FLAG_ANCHORED 16     /* on her anchor at `anchor` (dropped at rest when unmanned, weighed by a helm) */

typedef struct {
    unsigned char id;               /* pool slot */
    unsigned char scene_id;
    unsigned char active;
    unsigned char archetype;        /* VESSEL_ARCH_* -- indexes the PARENA archetype table */
    unsigned char flags;            /* VESSEL_FLAG_* */
    unsigned char sea;              /* OCEAN_SEA_*, the sea this hull floats in (the host sets it from the scene) */
    unsigned short capsize_ticks;   /* ticks held at the roll limit; while capsized, ticks spent upright */
    int   helm_player_id;           /* -1 = unmanned; the ONLY authority over the hull */
    float pos[3];                   /* world metres, centre of mass */
    float vel[3];                   /* world metres/second */
    float q[4];                     /* unit quaternion x,y,z,w -- CANONICAL attitude, hull-local -> world */
    float angvel[3];                /* hull frame, radians/second */
    float throttle;                 /* -1..1, slewed toward throttle_cmd */
    float rudder;                   /* -1..1, slewed toward rudder_cmd */
    float trim;                     /* -1..1 */
    float throttle_cmd, rudder_cmd; /* the helm's last input (vessel_interact applies AXES here) */
    float flow_cm_s;                /* forward flow, cm/s, written by the tick */
    float yaw_deg, pitch_deg, roll_deg; /* memos of q, written ONLY by vessel_tick_one */
    int   health;
    float anchor[2];                /* world x/z the anchor holds; read only while VESSEL_FLAG_ANCHORED */
} VesselState;

/* NetVessel -- one hull in PACKET_SNAPSHOT's fourth count-prefixed section (after buggies). Quantized: mm, centi-
 * degrees, cm/s, centi-rad/s. 48 bytes, asserted. Pack/unpack through the helpers below, both directions. */
typedef struct {
    unsigned char id, scene_id, archetype, flags;
    signed char helm_player, sea, throttle, rudder;
    int  x, y, z;
    unsigned short yaw;
    short pitch, roll;
    short vx, vy, vz;
    short wx, wy, wz;
    unsigned short speed, health;
    unsigned char pad[6];
} NetVessel;

static inline int net_vessel_clamp_i(long v, long lo, long hi) { return (int)(v < lo ? lo : v > hi ? hi : v); }
static inline long net_vessel_round(float f) { return (long)(f < 0.0f ? f - 0.5f : f + 0.5f); }
static inline int   net_vessel_m_to_mm(float m)    { return net_vessel_clamp_i(net_vessel_round(m * 1000.0f), -2147483647L, 2147483647L); }
static inline float net_vessel_mm_to_m(int mm)     { return (float)mm / 1000.0f; }
static inline int   net_vessel_cdeg_to_i(float deg) { return net_vessel_clamp_i(net_vessel_round(deg * 100.0f), -32767, 32767); }
static inline float net_vessel_i_to_cdeg(int cdeg) { return (float)cdeg / 100.0f; }
static inline unsigned short net_vessel_yaw_to_u(float deg) {
    long c = net_vessel_round(deg * 100.0f) % 36000L;
    if (c < 0) c += 36000L;
    return (unsigned short)c;
}
static inline short net_vessel_centi(float v) { return (short)net_vessel_clamp_i(net_vessel_round(v * 100.0f), -32767, 32767); }

static inline void net_vessel_pack(const VesselState *v, NetVessel *out) {
    unsigned i;
    for (i = 0; i < sizeof *out; i++) ((unsigned char *)out)[i] = 0;
    out->id = v->id; out->scene_id = v->scene_id; out->archetype = v->archetype; out->flags = v->flags;
    out->helm_player = (signed char)(v->helm_player_id < 0 ? -1 : v->helm_player_id);
    out->sea = (signed char)v->sea;
    out->throttle = (signed char)net_vessel_clamp_i(net_vessel_round(v->throttle * 100.0f), -100, 100);
    out->rudder = (signed char)net_vessel_clamp_i(net_vessel_round(v->rudder * 100.0f), -100, 100);
    out->x = net_vessel_m_to_mm(v->pos[0]); out->y = net_vessel_m_to_mm(v->pos[1]); out->z = net_vessel_m_to_mm(v->pos[2]);
    out->yaw = net_vessel_yaw_to_u(v->yaw_deg);
    out->pitch = (short)net_vessel_cdeg_to_i(v->pitch_deg); out->roll = (short)net_vessel_cdeg_to_i(v->roll_deg);
    out->vx = net_vessel_centi(v->vel[0]); out->vy = net_vessel_centi(v->vel[1]); out->vz = net_vessel_centi(v->vel[2]);
    out->wx = net_vessel_centi(v->angvel[0]); out->wy = net_vessel_centi(v->angvel[1]); out->wz = net_vessel_centi(v->angvel[2]);
    {
        float sp2 = v->vel[0] * v->vel[0] + v->vel[1] * v->vel[1] + v->vel[2] * v->vel[2];
        out->speed = (unsigned short)net_vessel_clamp_i(net_vessel_round(__builtin_sqrtf(sp2) * 100.0f), 0, 65535);
    }
    out->health = (unsigned short)net_vessel_clamp_i(v->health, 0, 65535);
}

/* Hull attitude from the three memo angles (degrees): q = yaw about world +Y, then pitch (nose up +), then roll
 * (starboard up +). The ONE definition both vessel.h's attitude clamp and the wire's unpack use. */
static inline void vessel_q_from_ypr(float yaw_deg, float pitch_deg, float roll_deg, float q[4]) {
    const float k = 3.14159265358979f / 360.0f;            /* degrees -> half-angle radians */
    float cy = __builtin_cosf(yaw_deg * k), sy = __builtin_sinf(yaw_deg * k);
    float cp = __builtin_cosf(-pitch_deg * k), sp = __builtin_sinf(-pitch_deg * k);   /* nose up = -X rotation */
    float cr = __builtin_cosf(roll_deg * k), sr = __builtin_sinf(roll_deg * k);
    /* qy (0,sy,0,cy) * qx (sp,0,0,cp) */
    float ax = cy * sp, ay = sy * cp, az = -sy * sp, aw = cy * cp;
    /* * qz (0,0,sr,cr) */
    q[0] = ax * cr + ay * sr;
    q[1] = ay * cr - ax * sr;
    q[2] = aw * sr + az * cr;
    q[3] = aw * cr - az * sr;
}

/* net_vessel_unpack -- the client's half: everything the wire carries, back into a VesselState. Fields the wire does
 * not carry (commands, capsize_ticks, trim) are left as they were, so a predicted hull keeps its own. */
static inline void net_vessel_unpack(const NetVessel *in, VesselState *v) {
    v->id = in->id; v->scene_id = in->scene_id; v->archetype = in->archetype; v->flags = in->flags;
    v->active = (unsigned char)((in->flags & VESSEL_FLAG_ACTIVE) ? 1 : 0);
    v->helm_player_id = in->helm_player < 0 ? -1 : in->helm_player;
    v->sea = (unsigned char)(in->sea < 0 ? 0 : in->sea);
    v->throttle = (float)in->throttle / 100.0f; v->rudder = (float)in->rudder / 100.0f;
    v->pos[0] = net_vessel_mm_to_m(in->x); v->pos[1] = net_vessel_mm_to_m(in->y); v->pos[2] = net_vessel_mm_to_m(in->z);
    v->yaw_deg = (float)in->yaw / 100.0f;
    if (v->yaw_deg > 180.0f) v->yaw_deg -= 360.0f;
    v->pitch_deg = net_vessel_i_to_cdeg(in->pitch); v->roll_deg = net_vessel_i_to_cdeg(in->roll);
    v->vel[0] = (float)in->vx / 100.0f; v->vel[1] = (float)in->vy / 100.0f; v->vel[2] = (float)in->vz / 100.0f;
    v->angvel[0] = (float)in->wx / 100.0f; v->angvel[1] = (float)in->wy / 100.0f; v->angvel[2] = (float)in->wz / 100.0f;
    v->health = in->health;
    vessel_q_from_ypr(v->yaw_deg, v->pitch_deg, v->roll_deg, v->q);
}

/* A QUADCOPTER (packages/simulation/drone_flight.h). Two airframes share this state: DRONE_KIND_RECON
 * (a stable 2.5 kg camera) and DRONE_KIND_FLY (a 45 g micro). The flight model lives in the header's
 * simulate step and takes its numbers from PARENA (stdlib/shankpit/drone_rules.prn); this struct is
 * only what a driver, a draw call and a snapshot need. pitch/roll/rotor_angle are presentation, the
 * same split HelicopterState's own pitch_visual/roll_visual uses. */
typedef struct {
    int active;
    int id;
    int scene_id;
    int kind;              /* DRONE_KIND_RECON / DRONE_KIND_FLY */
    float x, y, z;
    float vx, vy, vz;
    float yaw;
    float pitch, roll;
    float rotor_angle;
    float health;
    int occupant_player_id;
    unsigned int flight_ticks;
    /* destroyed = killed by a shard hit (drone_shard_contact) and no longer simulated; the host spawns
       the pop. gimbal_* is the head's offset from the airframe, clamped to this airframe's own mechanical
       limits -- a gimbal is a mechanism, not free look (PARENA drone-gimbal-*-milli). */
    int destroyed;
    float gimbal_yaw, gimbal_pitch;
} DroneState;

/* A FIXED-WING transport (packages/simulation/airplane_flight.h, airdata from
 * PARENA/stdlib/shankpit/airplane_rules.prn). Unlike every other vehicle here it cannot hover: lift comes
 * from airspeed, so the state carries the LEVER (throttle holds where you leave it), the airframe attitude,
 * and a cached airspeed the HUD and tests read. */
typedef struct {
    int active;
    int id;
    int scene_id;
    float x, y, z;
    float vx, vy, vz;
    float yaw, pitch, roll;
    /* Attitude RATES, in degrees/tick. Bedrock Racers' cold-gas model (br_phys.prn fly-sub!): the rate
       chases the stick and STOPS when the stick is released, which is what stops a gentle tap turning
       into a permanent bank-and-turn. Pure simulation state -- never serialized. */
    float pitch_rate, yaw_rate;
    float throttle;      /* lever position, 0..1000 */
    float prop_angle;
    float airspeed;      /* cached, units/tick */
    float health;
    int occupant_player_id;
    int flaps;
    int grounded;
    /* FLIGHT-0/1 (airplane_flight.h): aileron roll rate (deg/tick), wheel-brake state and the stall
       warning (permille). Local simulation state, appended so existing field offsets are unchanged. */
    float roll_rate;
    int brake_on;
    int stall_warn;
} AirplaneState;

/* Icelandic horse — Toledo mount. Tölt gait: 4-beat amble, smooth at speed.
 * No gallop bounce; good on rough terrain. Cannot fire weapons while mounted.
 * Named for the TYLER archive: Tyler rode this breed in Toledo, 1040–1051 CE.
 * Speed cap: 8 m/s (tölt); acceleration: smooth (no gear shift). */
#define HORSE_STAMINA_MAX_MILLI 1000 /* the whole bar */
#define HORSE_START_CARROTS     2    /* carrots a freshly spawned horse carries */
#define HORSE_SKIN_UNICORN      0    /* white coat, pale mane/tail, one tapered horn */

/* What a loose horse is doing (packages/simulation/horse_goals.prn decides WHICH; this is the shared
 * vocabulary, and horse_test.c checks PARENA's own return values against these five). A horse with a
 * rider is doing the rider's thing instead -- the goal is what it does with its own afternoon. */
enum {
    HORSE_GOAL_GRAZE = 0,   /* nose down near the trough, slowly refilling the bar */
    HORSE_GOAL_WANDER,      /* drifting somewhere within its paddock */
    HORSE_GOAL_IDLE,        /* standing, looking at things */
    HORSE_GOAL_HOME,        /* walking back to the pad it was placed on */
    HORSE_GOAL_FLEE,        /* a player got too close */
    HORSE_GOAL_COUNT
};
typedef struct {
    int  active;
    int  id;
    int  scene_id;
    float x, y, z;
    float vx, vy, vz;
    float yaw;
    float speed;          /* current scalar speed along yaw direction */
    float tolt_phase;     /* 0..1, cycles once per stride — drives hoof audio */
    int  occupant_player_id;
    int  grounded;
    int  health;
    /* LOCAL SIM ONLY -- no packet carries a horse yet (the mount is spawned and simulated by
       whichever host loaded the level), so these never cross the wire. Stamina is the carrot-fed
       bar that replaced the old unlimited tölt; jump_vy is the hop's vertical velocity, which is
       what makes this a horse and not the rocket car (no flight, just a jump). */
    int   stamina_milli;   /* 0..HORSE_STAMINA_MAX_MILLI */
    float stamina_acc;     /* fractional drain/regen carried between ticks */
    int   carrots;         /* carrots in the saddlebag; one refills part of the bar */
    float jump_vy;         /* m/s, >0 while rising */
    int   jump_cooldown;   /* ticks until the next hop */
    int   feed_cooldown;   /* ticks until the next carrot */
    unsigned char skin;    /* HORSE_SKIN_* */

    /* The horse's own afternoon (packages/simulation/horse_goals.prn + horse_goal_tick). These ARE
       replicated (PACKET_HORSE_STATE): goal is what the horse is visibly doing and it is what other
       mods react to, and a client that invented its own goal for a horse would animate a different
       animal than the server is simulating. rng and goal_until_ms are deliberately host-local --
       they are this peer's own decision clock, not a fact about the horse. */
    int   goal;                 /* HORSE_GOAL_* */
    float goal_x, goal_z;       /* where it is trying to be */
    unsigned int goal_until_ms; /* re-pick deadline */
    unsigned int goal_act_at_ms;/* MISHRI reaction window before it acts on a new goal */
    float home_x, home_z;       /* the pad it was placed on: the paddock it stays in */
    unsigned int rng;           /* its own stream -- never the global one, never shared */
    int   frightened;           /* STARTLED latch, cleared once the flee is over */
    int   blown;                /* latched at empty so REFLUX_ACTION_HORSE_BLOWN fires once */
} HorseState;

/* A pile a horse left behind (packages/simulation/horse_poop.h drives WHEN, local_game.h's horse
 * tick places and expires it). Scenery, not an actor: it does not move or think, and it expires --
 * but it is real, authoritative state that every client in the scene sees, and
 * REFLUX_ACTION_HORSE_POOPED fires the moment one lands so a mod can fertilize a field, attract
 * flies, or pay a farmhand for clearing the paddock. born_ms is host-local (it only drives the
 * lifetime here); clients draw whatever pile the state packet describes. */
typedef struct {
    int active;
    int scene_id;
    int horse_id;           /* which slot dropped it, -1 when unknown */
    float x, y, z;
    unsigned int born_ms;
} HorsePile;

typedef enum {
    FLAG_AT_HOME = 0,
    FLAG_CARRIED = 1,
    FLAG_DROPPED = 2
} FlagState;

typedef struct {
    int owning_team_id;
    int scene_id;
    float home_x, home_y, home_z;
    float x, y, z;
    int state;
    int carrier_id;
    unsigned int dropped_until_ms;
    unsigned int last_interaction_ms;
} CtfFlagState;

typedef struct {
    int active;
    int scene_id;
    int score_limit;
    int capture_scores[2];
    CtfFlagState flags[2];
    unsigned int event_counter;
} CtfMatchState;

/* MODE_QUEUE=108 -- S459-34, founder real-time: "set up a bot queue... 3 bots - 4 player games...
 * network queue... architect the bots the same way the bots work for brawlpit... packet level
 * bots just like brawlpit." A real, networked, non-team free-for-all mode (same generic non-TDMO
 * connect path MODE_DEATHMATCH/MODE_CTF already use -- see server_handle_packet, no team
 * assignment needed) whose population is filled by REAL packet-level bot client PROCESSES (see
 * apps2/emily-bot, launched via ops/shankpit-bot-pool.sh), not an in-process PlayerState puppet
 * the way MODE_TDMO's own tdmo_spawn_bot_on_team is -- the server never drives a QUEUE bot's
 * inputs itself; a QUEUE bot connects, sends real PacketUserCmd, and is completely
 * indistinguishable from a real human client on the wire, matching BRAWLPIT's own real
 * rl_bot_pool.py precedent (a standing pool of real UDP clients queuing through the same real
 * matchmaker packets humans use) more literally than BRAWLPIT's own ORDINARY matchmaker bot-fill
 * (which is actually the same in-process-puppet pattern TDMO already uses here). */
/* MODE_RACE=111 -- BEDROCK RACERS, founder real-time 2026-12-19: rally cars with real gearboxes racing on PARENA
 * tracks, server-authoritative from the first tick (packages/simulation/race_director.h; shank_server --race). The
 * sub-mode (CIRCUIT / ELIMINATION / TIME TRIAL / PRACTICE) and the track ride PACKET_RACE_STATE, not the GameMode. */
/* MODE_ZOMBIES=110 -- founder real-time, 2026-10-02: ZOMBIES is the basic sandbox (replaces the
 * FIND CTF menu tile). A persistent level (default: nextown) with a real day/night lifecycle
 * (story_clock) driving a witness_ai population -- citizens by day, zombies rising at dusk and
 * burning off at dawn, The Men cleaning up witnesses. Destruction (brick damage) is saved back to
 * the IDUNA "zombies" level collection. See witness_ai_zombies_tick. Uses the story-mode plumbing
 * MODE_TYLER already borrows (story_phase PLAYING, i>0 corpses never respawn). */
/* MODE_TYLER=109 -- TYLER VALHANNA cold open (episodes/vh01_valhanna_coldopen.md), founder
 * real-time: "bring it to life with the shankpit engine... write a new game mode called TYLER...
 * this is a demo for BIG_O" (S536 BIG_O<->SHANKPIT engine merge track, docs2/specs/
 * BIGO_ENGINE_MERGE_NORTHSTAR.md). Two real, distinct phases sharing one game mode number (the
 * level transition between them is what actually changes what the player controls, not the mode
 * itself -- same "mode stays constant, level/state changes" shape MODE_STORY already uses across
 * VOXWORLD vs MODE_STORY_CAVE's own separate mode number, except here both phases deliberately
 * share MODE_TYLER since neither is a combat encounter needing its own bot-fill/scoring rules):
 * phase 1 (level tyler_1986_iceland) -- the player is a spectator-state "wisp" (see
 * STATE_SPECTATOR below) watching an AI_MODE_SCRIPTED Tyler+Hana sequence; phase 2 (level
 * construct) -- the player controls the Duck (gband_skel_npc "Leela" kit) in third person. See
 * packages/simulation/tyler_coldopen.h for the scripted-sequence coordinator. */
typedef enum { MODE_DEATHMATCH=0, MODE_TDM=1, MODE_SURVIVAL=2, MODE_CTF=3, MODE_ODDBALL=4, MODE_LOCAL=98, MODE_NET=99, MODE_EVOLUTION=100, MODE_TDMB=101, MODE_TDMO=102, MODE_CTFB=103, MODE_CTFO=104, MODE_STORY=105, MODE_HEADED_BOT=106, MODE_STORY_CAVE=107, MODE_QUEUE=108, MODE_TYLER=109, MODE_ZOMBIES=110, MODE_RACE=111, MODE_VIP=112, MODE_APOC=113 /* APOCALYPSE_CITY (apoc.h) */ } GameMode;
typedef enum {
    STORY_PHASE_CUTSCENE = 0,    /* intro cutscene (TYLER episode — Tyler arrives) */
    STORY_PHASE_PLAYING = 1,
    STORY_PHASE_RIFT_OPENING = 2,
    STORY_PHASE_SWARM = 3,
    STORY_PHASE_AFTER_SWARM = 4,
    STORY_PHASE_FAILED = 5,
    STORY_PHASE_COMPLETE = 6,
    STORY_PHASE_OUTRO = 7        /* outro cutscene (Tyler files zero-reading observation) */
} StoryPhase;

#define STORY_MAX_SWARM_ENEMIES 24

typedef enum {
    STORY_ENEMY_NONE = 0,
    STORY_ENEMY_RIFT_HOUND = 1,
    STORY_ENEMY_SHAMBLER_TROOPER = 2,
    STORY_ENEMY_GORE_BRUTE = 3
} StoryEnemyType;

/* ── Mechanism Reader — TYLER lore tool ───────────────────────────────
 * Tyler's archive mechanism measures Goetia frequencies at sites.
 * In story mode the mechanism ticks continuously, producing a Hz reading
 * and a site taxonomy class.  When the boss enters question-state the
 * reading collapses to zero (the mechanism cannot read itself).
 *
 * Site taxonomy mirrors the TYLER archive classification system:
 *   UNCLASSIFIED → baseline, no pattern detected
 *   DWELLING / WITNESS / FAREWELL / PASSAGE / LIMINAL → standard types
 *   ZERO_TAXONOMY → the cave phenomenon; mechanism returns nothing
 */
typedef enum {
    SITE_CLASS_UNCLASSIFIED = 0,
    SITE_CLASS_DWELLING,
    SITE_CLASS_WITNESS,
    SITE_CLASS_FAREWELL,
    SITE_CLASS_PASSAGE,
    SITE_CLASS_LIMINAL,
    SITE_CLASS_ZERO_TAXONOMY   /* mechanism returns no reading */
} SiteClass;

typedef struct {
    float     signal_hz;          /* current Goetia frequency (Stolas baseline 7.83) */
    SiteClass site_class;         /* derived taxonomy from frequency pattern          */
    int       question_state;     /* 1 = question-state active (boss phase)           */
    int       zero_reading;       /* 1 = mechanism returning nothing                  */
    float     archive_pressure;   /* 0..1 — how much the site is "being recorded"     */
    unsigned int last_tick_ms;
} MechanismReading;

/* Boss question-state phase:
 * - Triggered at 33% health
 * - Boss becomes semi-invulnerable (10% damage only)
 * - Mechanism reading collapses to zero
 * - Resolved when player reaches observation_x/z (the rift core)
 * - Once resolved, boss fully vulnerable again and mechanism rereads
 */
typedef struct {
    int active;
    int defeated;
    int indestructible;           /* 1 = cannot be killed (CAVE-001 entity) */
    float x, y, z;
    float yaw;
    float health;
    float max_health;
    unsigned int last_attack_ms;
    unsigned int hurt_flash_until_ms;
    /* question-state fields */
    int question_state;           /* 0=off 1=active 2=resolved */
    float observation_x, observation_z; /* point player must reach */
    unsigned int question_entered_ms;
    unsigned int question_resolved_ms;
} StoryBossState;

typedef struct {
    int active;
    int type;
    float x, y, z;
    float vx, vy, vz;
    float yaw;
    float radius;
    float height;
    float health;
    float max_health;
    float speed;
    float attack_radius;
    int damage;
    unsigned int spawn_ms;
    unsigned int last_attack_ms;
    unsigned int hurt_flash_until_ms;
    unsigned int death_ms;
    int dying;
} StoryEnemy;

typedef struct {
    int active;
    float x, y, z;
    float yaw;
    float radius;
    unsigned int opened_ms;
    unsigned int next_spew_ms;
    int spew_count;
    int wave_spawned;
    unsigned int pulse_seed;
    unsigned int last_spew_ms;
} StoryRiftState;

typedef struct {
    PlayerState players[MAX_CLIENTS];
    Projectile projectiles[MAX_PROJECTILES];
    HelicopterState helicopters[MAX_HELICOPTERS];
    BuggyState buggies[MAX_BUGGIES];
    DroneState drones[MAX_DRONES];
    AirplaneState airplanes[MAX_AIRPLANES];
    HorseState horses[MAX_HORSES];
    HorsePile piles[MAX_HORSE_PILES];
    LagRecord history[MAX_CLIENTS][LAG_HISTORY];
    int server_tick;
    int game_mode;
    int scene_id;
    int pending_scene;
    int transition_timer;
    int team_scores[2];
    int score_limit;
    int match_over;
    int winning_team;
    int story_phase;
    unsigned int story_phase_start_ms;
    StoryBossState story_boss;
    StoryRiftState story_rift;
    StoryEnemy story_swarm[STORY_MAX_SWARM_ENEMIES];
    MechanismReading mechanism;   /* TYLER archive mechanism — frequency reader */
    unsigned int cave_endure_until_ms; /* CAVE-001: endurance win condition timestamp */
    DayNightClock story_clock; /* EMILY/BACKLOG.md SECTION 536 follow-up ("server-authoritative
        day/night sync") -- authoritative for MODE_STORY/MODE_STORY_CAVE only (local_init_match
        seeds it, apps/server's own per-tick loop and local_game.h's local_update both advance
        it); every other mode ticks its own client-local fallback instead, see apps/lobby's own
        render-loop doc comment near its real use. */
    CtfMatchState ctf;
    struct sockaddr_in clients[MAX_CLIENTS];
    ClientMeta client_meta[MAX_CLIENTS];
} ServerState;

#endif
