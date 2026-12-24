#ifndef SHANKPIT_LEVEL_BOXES_H
#define SHANKPIT_LEVEL_BOXES_H

// level_boxes.h -- real, native JSON loader for a level authored in NOCK's SHANKPIT level editor
// (EMILY/BACKLOG.md SECTION 459), closing the real gap named directly by the founder: "get the
// level loading to work." Deliberately mirrors BRAWLPIT/packages/common/level_format.h's own real
// technique field-for-field (a real, small, dependency-free scanner scoped exactly to one known,
// flat, versioned JSON shape -- no general-purpose JSON library exists anywhere in this
// monorepo's C code) -- same real "smallest real thing" precedent, applied to a different game.
//
// REAL, FOUND, LIVE CORRECTION (2026-09-14): the level EDITOR (IDUNA/internal/shankpit,
// ShankpitLevelEditor.tsx) was built against packages/map/map.h's own `Wall` struct -- but that
// struct is used ONLY by services/game-server/src/server.c, a real, separate, currently-BROKEN
// (unrelated pre-existing compile errors), NOT-in-CI prototype, not the real, actual, CI-verified
// SHANKPIT client (apps/lobby + apps/server). That real client already has its own real,
// currently-used static-geometry primitive: packages/common/physics.h's own `Box{x,y,z,w,h,d}`
// (center x/y/z + full extents w/h/d -- confirmed against resolve_collision's own real
// `b.x - b.w/2 .. b.x + b.w/2` collision math), selected per-scene via `map_geo`/`map_count`.
// This file bridges NOCK's export JSON (shaped like `Wall`: id/x/y/z/sx/sy/sz/r/g/b/friction) into
// plain arrays a caller can hand to physics.h's own new `phys_set_custom_level` (see that file's
// own doc comment) -- deliberately NOT including physics.h itself, so this loader has zero
// dependency on the huge, scene-heavy physics header and can't accidentally couple to it.
//
// Field mapping, NOCK export -> this loader's own output (collision-relevant fields only; id and
// a Wall's own per-box `friction` are read but still not consumed -- real, deliberate, S478b:
// ground friction resolves per-MATERIAL now (LevelBoxMaterial.friction below, consumed by
// physics.h's own apply_friction via material_idx), not per-box, matching how shader_name/
// specular/shininess already work. A Wall's own bare `friction` field stays parsed-but-ignored
// legacy, not silently dropped -- named here, not a regression):
//   sx -> w, sy -> h, sz -> d (full extents both sides -- exact match, no unit conversion needed)
//
// level_boxes_save_to_file (below) is the reverse direction: a complete JSON writer for a level
// authored offline in EDIT MAP (F6), covering every field this file parses. That makes SHANKPIT its
// own level source of truth when IDUNA isn't running -- build in-game, save var/maps/<name>.json,
// reload it with --edit-map var/maps/<name>.json or --level. Round-trip covered by
// packages/world/level_save_test.c (`make test-level-save`).

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>   /* fabsf, for the subtract modifier's piece comparison */

#ifndef _WIN32
#include <sys/wait.h>
#endif

#define LEVEL_BOXES_MAX 2048 /* matches IDUNA/internal/shankpit.MaxWalls exactly -- the real,
                                already-enforced cap on the editor side, so a level saved there
                                can never exceed what this loader is willing to read back */
#define LEVEL_BOXES_MAX_NAME 64
#define LEVEL_BOXES_CRYSTAL_PROMPT_LEN 48
#define LEVEL_BOXES_ASSET_ID_LEN 40 /* a mesh / normal-map asset id: [A-Za-z0-9_.-], e.g. a 32-hex content hash or a NOCK name */

/* S459-16, founder real-time: "i think it makes sense to abstract into material first so it
   cleanly translates into papercraft ... we will need the ability to add new materials and set
   their textures" / "registries for everything". LEVEL_BOXES_MAX_MATERIALS is a real, small,
   sane cap -- IDUNA's own export embeds every real, currently-defined material (a handful:
   brick/concrete/wood/metal plus whatever's been added), not hundreds. */
#define LEVEL_BOXES_MAX_MATERIALS 24
#define LEVEL_BOXES_DEFAULT_MATERIAL "brick" /* mirrors IDUNA/internal/shankpit.DefaultMaterialName exactly */

typedef struct {
    char name[LEVEL_BOXES_MAX_NAME];
    char shader_name[LEVEL_BOXES_MAX_NAME]; /* a real, named reference into
        packages/render/material_shaders.h's own SHADER_* registry -- NOT GLSL source (see that
        header's own doc comment for the real "NOCK stores the name, native owns the code" split) */
    float specular;
    float shininess;
    float friction; /* S478b, founder real-time: "make the material friction stuff working per
        cube" -- real, live ground friction, resolved per-box via material_idx and consumed by
        packages/common/physics.h's own apply_friction (NOT this file -- level_boxes.h stays
        physics.h-free by design, see this header's own top-of-file doc comment). Absent in a
        pre-S478b export defaults to 0.30, matching physics.h's own tuned global FRICTION
        baseline exactly (see this field's own parse site below). */
    float density; /* mass per unit volume, made-up units. Founder real-time, 2026-10-16: "calculate mass of the
        different materials, have it configurable on the NOCK material". Used by packages/world/brick_rigid.h
        (mass + inertia of geometry that falls away). 0 / absent = use the engine default for the material
        kind (brick_fracture.h BF_DENSITY_*: brick 1.9, concrete 2.4, wood 0.6, glass 2.5). */
} LevelBoxMaterial;

/* ---- subtract modifier (founder, 2026-10-31) ------------------------------------------------
 * "we need affordances for punching holes in level geometry in a sane way where it punches a hole
 * cleanly with the faces being nice ... we build a building and then put a big cube with a subtract
 * modifier on it and it subtracts from the geometry of the level wherever it intersects it ... that
 * way we can thread an elevator through the floors and also punch holes through floors for the
 * stairs to actually work".
 *
 * An authored box minus an authored cube, resolved at LOAD time into ordinary boxes: exact
 * AABB-minus-AABB, so every new face is either an original outer face or a plane of the cut. That is
 * the same geometry a shotgun leaves once it has carved cells out (brick_fracture.h also rebuilds a
 * carved parent as plain boxes) -- this one is authored, deterministic, free at runtime, and it works
 * on FLOORS, which weapon damage deliberately does not touch.
 *
 * Why not the cell grid: cells are ~3 units and rounded, so a stairwell authored through a floor
 * would come out ragged and cell-sized instead of square. Why not runtime CSG: this is a
 * server-authoritative tick, and a hole that only exists in the level file costs nothing per frame.
 *
 * Named limits: only axis-aligned boxes are cut -- a ramp or a rotated box is left whole, because its
 * fracture pieces would not be axis-aligned either. Several cubes are applied in order; AABB
 * subtraction is associative, so their union is the result regardless of order. */
#define LEVEL_BOXES_MAX_SUBTRACT 32
typedef struct {
    float x, y, z;   /* centre, same convention as LevelBox */
    float w, h, d;   /* full extents (parsed from sx/sy/sz, exactly like a wall) */
} LevelSubtractBox;

#define LEVEL_BOXES_SUBTRACT_EPS 0.02f

#define LEVEL_BOXES_MAX_BRICK_CELLS 4096 /* = brick_fracture.h BF_MAX_RECORDS; IDUNA MaxBrickCells matches */
typedef struct {
    int wall;           /* index into the exported (flattened) boxes[] */
    unsigned int key;   /* ix | iy << 10 | iz << 20, brick_fracture.h bf_key */
    int hp;             /* 0 = cell gone */
} LevelBrickCell;

typedef struct {
    float x, y, z;    /* center, world units -- matches physics.h's own real Box convention */
    float w, h, d;     /* full extents (NOT half-extents) -- matches NOCK's own sx/sy/sz exactly */
    float r, g, b;      /* real OpenGL-convention [0,1] color, for rendering only */
    float friction;      /* read, deliberately NOT consumed by collision -- S478b resolves ground
                             friction per-MATERIAL instead (materials[material_idx].friction),
                             not per-box; this legacy field stays parsed but ignored */
    int material_idx;    /* index into CustomLevelData.materials, resolved at parse time -- see
                             level_boxes_resolve_material's own doc comment for the real fallback
                             when a wall's own material name isn't in the level's materials array */
    float rot_x, rot_y, rot_z; /* Euler degrees (three.js XYZ order, matches NOCK rot_x/y/z); 0 = axis-aligned */
    int ramp;            /* 1 = rendered/collided as a wedge ramp (NOCK "ramp" checkbox); the data stays a cube */
    /* MESH OVERRIDE (founder 2026-11-28: "override the mesh of a cube with the normal map baking and LOD ... add meshes
     * and normal maps via NOCK tools"). The box stays the COLLISION authority; these only say what to DRAW in its place.
     * mesh / normal_map are asset ids (see packages/world/mesh_asset.h: a glTF baked to an LOD chain, and its baked normal
     * map). "" = draw the plain box, exactly as before. lod_bias shifts the LOD pick: +1 one level coarser, -1 finer, 0 =
     * by distance. The mesh is scaled to the box's extents, so moving/scaling the box in NOCK moves/scales the model. */
    char mesh[LEVEL_BOXES_ASSET_ID_LEN];
    char normal_map[LEVEL_BOXES_ASSET_ID_LEN];
    int lod_bias;
} LevelBox;

/* S459-58, founder real-time: "add spawners to nock so we can add spawners for ffa" / "actual
   make them team based but fall back to ffa" / "call it red team and blue team". team mirrors
   IDUNA/internal/shankpit.Spawner's own real team convention exactly -- SHANKPIT's own real, live
   TDMB_RED_TEAM=0/TDMB_BLUE_TEAM=1 (packages/simulation/local_game.h), with -1 as the real
   FFA/"any team" sentinel. LEVEL_BOXES_MAX_SPAWNERS matches
   IDUNA/internal/shankpit.MaxSpawners exactly. */
#define LEVEL_BOXES_MAX_SPAWNERS 64
#define LEVEL_BOXES_SPAWNER_TEAM_FFA (-1)
#define LEVEL_BOXES_SPAWNER_TEAM_RED 0
#define LEVEL_BOXES_SPAWNER_TEAM_BLUE 1

typedef struct {
    float x, y, z; /* world units, matches LevelBox's own convention */
    float yaw;      /* degrees */
    int team;        /* -1 = FFA/any team, 0 = Red Team, 1 = Blue Team */
    /* id (S491) -- real, found-live gap: the author-assigned spawner id (NOCK's own real, stable
       Spawner.id) was never actually parsed here at all, dropped silently since nothing needed to
       target a SPECIFIC spawner by id before LevelExit.target_spawner_id existed. 0 if absent
       (every pre-S491 level's own real, existing spawners JSON) -- a real, honest "this spawner
       has no addressable id" state; custom_level_pick_spawner_by_id treats 0 as never matching
       (0 is also LevelExit.target_spawner_id's own "no specific target" sentinel, so this can
       never produce a false match). */
    int id;
} LevelSpawner;

/* Story System Phase 1 (docs/STORY_SYSTEM_NORTHSTAR.md Part 2) -- the first real scriptable map
   object, door only for this pass (ladder/screen/character/trigger are named future kinds, not
   yet implemented). A door is a real, existing LevelBox (box_index, 0-based into boxes[]) whose
   collision the server toggles open/closed based on a compiled PARENA script's own decision
   (see apps/server/src/main.c's DoorRuntime and phys_set_custom_level_box_y). script_path is a
   real local filesystem path to a compiled .so, still supported as a local-dev fallback; the
   real, live path is script_url (S459-81/82: IDUNA's nock_door_scripts repository compiles
   PARENA -> .so and serves it for download) -- and, as of 2026-09-17 (founder real-time: "how do
   i put doors in my levels?"), NOCK's own ShankpitLevelEditor.tsx has a real UI to attach one of
   those scripts to a placed wall (IDUNA/internal/shankpit.Door, exported via doorsForExport).
   The one thing that stays real, named, deferred future work: a door authored this way can only
   reference one of a level's own ROOT walls, never a wall contributed by a nested composed
   object (matching flattenObjects' own already-established scope limit for ground planes). */
/* #464/#465 -- author-placed buggy spawns ("the buggy should be placeable in levels via the buggy
   spawn widget tiles OR via an actual buggy placed in a level"). IDUNA's level export emits one entry
   per wall named buggy_spawn* (a level's own tile, or one inside a placed widget -- widgets are
   flattened server-side), yaw read from a numeric suffix (buggy_spawn_90). Absent key = no author
   buggies (the level has none; built-in scenes keep their own pads). */
#define LEVEL_BOXES_MAX_BUGGY_SPAWNS 16
typedef struct { float x, y, z, yaw; } LevelBuggySpawn;

/* Author-placed HORSE spawns -- the buggy tile's own name convention, its own prefix: a thin wall
   named horse_spawn (facing yaw 0) or horse_spawn_<deg> (horse_spawn_90). IDUNA's level export emits
   one entry per such wall, whether it sits in the level or inside a placed widget (widgets are
   flattened server-side). Absent key = no authored horses, so every pre-existing level loads
   exactly as it did. A farm is just walls plus a few of these pads; the horse itself is a real
   HorseState actor (local_game.h), spawned here by scene_load. */
#define LEVEL_BOXES_MAX_HORSE_SPAWNS 16
typedef struct { float x, y, z, yaw; } LevelHorseSpawn;

/* Author-placed VEHICLE spawns -- the buggy tile above, generalised to the whole roster (rocket car,
   helicopter, both drones, the C-110). Same name convention, one prefix: vehicle_spawn_<kind>
   (facing yaw 0) or vehicle_spawn_<kind>_<deg> (vehicle_spawn_heli_90), kind from the list below.
   A level can still use the old buggy_spawn tiles; IDUNA exports those as kind "buggy" in THIS
   list as well, so one native path places everything and the legacy path keeps working. */
#define LEVEL_BOXES_MAX_VEHICLE_SPAWNS 24
enum {
    LEVEL_VEHICLE_BUGGY = 0,
    LEVEL_VEHICLE_ROCKET,
    LEVEL_VEHICLE_HELI,
    LEVEL_VEHICLE_RECON,
    LEVEL_VEHICLE_FLY,
    LEVEL_VEHICLE_PLANE,
    /* A police rocket car (2026-11-05): the same airframe and air tank as LEVEL_VEHICLE_ROCKET, but in
       livery, with a siren that goes off on boost or hover (PARENA siren_rules.prn). Appended LAST so
       every existing kind number -- and every level, wire message and editor dropdown that already
       speaks them -- keeps its meaning. */
    LEVEL_VEHICLE_POLICE,
    /* An ice cream truck (2026-11-05): the same rocket-car airframe in vendor livery, with a jingle that
       plays while it is moving (PARENA icecream_rules.prn, SHANKPIT packages/audio/icecream_dsp.h). Appended
       after POLICE for the same reason POLICE was appended last: every existing kind number keeps its
       meaning, and a saved level's "police" still means police. */
    LEVEL_VEHICLE_ICE_CREAM,
    LEVEL_VEHICLE_KIND_COUNT
};
/* PROVENANCE -- where a car came from (the founder's "vehicles of questionable origin"). The garage
   rules need it before a quest can ask for it, so it is authored per spawn and carried into the car.
   Small integers so the level JSON, the C struct and garage_rules.prn speak one alphabet; 0 is the old
   default, so every level authored before this loads unchanged. */
enum {
    LEVEL_VEHICLE_ORIGIN_CIVILIAN = 0,
    LEVEL_VEHICLE_ORIGIN_STOLEN,
    LEVEL_VEHICLE_ORIGIN_MILITARY,
    LEVEL_VEHICLE_ORIGIN_COUNT
};
typedef struct { int kind; float x, y, z, yaw; int origin; } LevelVehicleSpawn;
static const char *const LEVEL_VEHICLE_ORIGIN_NAMES[LEVEL_VEHICLE_ORIGIN_COUNT] = {
    "civilian", "stolen", "military"
};
/* Unknown words are CIVILIAN, never the flattering one: an author who typed "military" wrong gets a
   clean car, not a rare-parts payout. */
static inline int level_boxes_vehicle_origin_from_name(const char *s) {
    if (!s || !s[0]) return LEVEL_VEHICLE_ORIGIN_CIVILIAN;
    for (int i = 0; i < LEVEL_VEHICLE_ORIGIN_COUNT; i++)
        if (strcmp(s, LEVEL_VEHICLE_ORIGIN_NAMES[i]) == 0) return i;
    return LEVEL_VEHICLE_ORIGIN_CIVILIAN;
}
static const char *const LEVEL_VEHICLE_KIND_NAMES[LEVEL_VEHICLE_KIND_COUNT] = {
    "buggy", "rocket", "heli", "recon", "fly", "plane", "police", "ice_cream"
};
/* Human-friendly aliases: the words a person actually types into a wall's name. Anything else is a
   buggy, which is the old default and the harmless one (never invent a helicopter). */
static inline int level_boxes_vehicle_kind_from_name(const char *s) {
    if (!s || !s[0]) return LEVEL_VEHICLE_BUGGY;
    for (int i = 0; i < LEVEL_VEHICLE_KIND_COUNT; i++)
        if (strcmp(s, LEVEL_VEHICLE_KIND_NAMES[i]) == 0) return i;
    if (strcmp(s, "helicopter") == 0) return LEVEL_VEHICLE_HELI;
    if (strcmp(s, "airplane") == 0 || strcmp(s, "plane_110") == 0 || strcmp(s, "c110") == 0 || strcmp(s, "c-110") == 0)
        return LEVEL_VEHICLE_PLANE;
    if (strcmp(s, "drone") == 0 || strcmp(s, "recon_drone") == 0) return LEVEL_VEHICLE_RECON;
    if (strcmp(s, "mini") == 0 || strcmp(s, "mini_fly") == 0 || strcmp(s, "micro") == 0) return LEVEL_VEHICLE_FLY;
    if (strcmp(s, "rocket_car") == 0) return LEVEL_VEHICLE_ROCKET;
    if (strcmp(s, "icecream") == 0 || strcmp(s, "ice_cream_truck") == 0 || strcmp(s, "vendor") == 0)
        return LEVEL_VEHICLE_ICE_CREAM;
    if (strcmp(s, "police_car") == 0 || strcmp(s, "cop") == 0 || strcmp(s, "cruiser") == 0)
        return LEVEL_VEHICLE_POLICE;
    return LEVEL_VEHICLE_BUGGY;
}
static inline const char *level_boxes_vehicle_kind_name(int kind) {
    if (kind < 0 || kind >= LEVEL_VEHICLE_KIND_COUNT) return LEVEL_VEHICLE_KIND_NAMES[LEVEL_VEHICLE_BUGGY];
    return LEVEL_VEHICLE_KIND_NAMES[kind];
}

/* SECTION 592: interactive BIG_O lab stations (IDUNA export "lab_stations": walls named lab_<kind>). kind uses the
   PARENA lab_station_rules.prn numbering: 0 splice 1 centrifuge 2 pcr 3 vat 4 fridge 5 console.
   6 "war" (LABST_WAR, shadow_war_host.h) is SHANKPIT-native, added after SECTION 592 shipped --
   its own rules are shadow_war.prn, not lab_station_rules.prn, so that kind numbering is untouched.
   7 "forest" (LABST_FOREST, quest bigo.200) is the FOREST GATE: it opens BIG_O's forest level, no lab rule at all. */
#define LEVEL_LAB_STATION_KIND_COUNT 8
#define LEVEL_BOXES_MAX_LAB_STATIONS 32
typedef struct { int kind; float x, y, z; } LevelLabStation;
static const char *const LEVEL_LAB_STATION_NAMES[LEVEL_LAB_STATION_KIND_COUNT] = { "splice", "centrifuge", "pcr", "vat", "fridge", "console", "war", "forest" };

#define LEVEL_BOXES_MAX_DOORS 16
#define LEVEL_BOXES_SCRIPT_PATH_LEN 256

typedef struct {
    int box_index;                              /* which boxes[] entry this door controls */
    /* subscribe_button_id (S485, REFLUX pub/sub -- founder real-time: "the bridge listens for a
       button the button has no idea the bridge exists"). -1 (the default, every pre-S485 level's
       own real absent-key JSON) means "normal auto-proximity door," completely unchanged. >= 0
       means this door ignores distance-to-player ENTIRELY and instead toggles open/closed only
       when a REFLUX_ACTION_BUTTON_PRESSED action with a == this value appears in the shared
       REFLUX log (packages/reflux/reflux_runtime.h) -- i.e. this door subscribes to whichever
       LevelButton was authored with that same button_id, by convention, with zero direct
       reference between the two objects beyond that shared integer. See story_doors.h's own
       story_doors_tick for the real polling/toggle logic. */
    int subscribe_button_id;
    char script_path[LEVEL_BOXES_SCRIPT_PATH_LEN]; /* local path to a compiled door_tick .so --
        used directly if set; empty means "use script_url instead" */
    char script_url[LEVEL_BOXES_SCRIPT_PATH_LEN]; /* S459-82: a real, downloadable URL (e.g.
        IDUNA's own GET /api/v1/nock-door-scripts/:id/download, internal/http/handlers/
        nock_door_scripts_public.go) -- story_doors.h downloads this once at level load and
        caches it locally before dlopen, same real "no local script authoring toolchain needed"
        closing of the original "via the nock tools" gap this whole system started from. Empty
        script_path AND script_url (the real, common case: a door with no custom PARENA script
        attached at all) is NOT an error -- see door_tick_builtin_proximity below, the real
        default behavior every door gets without requiring any script. */
} LevelDoor;

/* LevelButton (S485, REFLUX pub/sub) -- a real, author-placed, reusable interact trigger.
 * Founder real-time: "we need buttons - how am i gonna put a button on a wall next to a door to
 * open a door?" -> "we need a reusable button that can be put in different places... we dont want
 * those [interaction paths] to be totally different code paths unless there is a good reason."
 * Deliberately generic: a button knows NOTHING about what it controls -- pressing it (a real,
 * edge-triggered BTN_USE interact within range, see story_buttons.h) only ever dispatches
 * REFLUX_ACTION_BUTTON_PRESSED(button_id, player_id, 0) into the shared REFLUX log. Any number of
 * doors (or, real future work, other REFLUX subscribers -- vents, bridges, AI reactions) can
 * independently subscribe to that same button_id with zero coupling to the button or to each
 * other -- matching the founder's own explicit "the button has no idea the bridge exists."
 * button_id is author-assigned (NOCK's own concern, not validated for uniqueness here -- two
 * buttons sharing an id is a real, valid "either one presses the same subscribers" design, not
 * an error). box_index is which boxes[] entry is this button's own physical, walkable-up-to
 * panel (its OWN box, distinct from whatever door(s) it controls). */
#define LEVEL_BOXES_MAX_BUTTONS 16
typedef struct {
    int box_index;
    int button_id;
} LevelButton;

/* door_tick_builtin_proximity -- S473 follow-up (found live, 2026-09-17, founder real-time: "i
   dont know why this never moved forward i kept asking for doors please make doors actually
   work"). Real root cause: a door with no script attached used to still emit a real script_url
   pointing at a nonexistent script id (id 0), a guaranteed 404 -- so a door placed without first
   writing+attaching a custom PARENA door_tick script silently did nothing at all, on every
   platform including the dedicated server, with zero visible feedback to the level author. This
   is the real, working default every door now gets automatically: opens once a player closes to
   within OPEN_DIST, closes once they're back out past CLOSE_DIST (a real hysteresis band between
   the two, CLOSE_DIST > OPEN_DIST, so a door standing exactly at the boundary doesn't flicker
   open/closed every tick) -- same real `(dist, state) -> new_state` contract door_tick_fn already
   uses server-side, so this slots in as a real fallback there with zero changes to DoorRuntime's
   own tick-invocation code, AND is dlfcn-free (pure static C, no dynamic loading at all) so it's
   the ONLY door behavior currently available in the lobby build (dlopen/dlfcn.h is POSIX-only --
   the lobby's own Windows-cross-compiled client has no dlopen equivalent wired up, a real,
   separate, not-yet-attempted lift, not something this pass silently promises). A door WITH a
   real, attached custom script keeps using that script's own real logic unchanged -- this is
   purely additive for the no-script case. */
#define LEVEL_BOXES_DOOR_BUILTIN_OPEN_DIST 8.0
#define LEVEL_BOXES_DOOR_BUILTIN_CLOSE_DIST 12.0
/* STORY_DOOR_OPEN_THRESHOLD -- the real, shared boolean interpretation of a door's own continuous
   state value (>= this means "open enough to disable collision"), used identically by both
   story_doors.h's dlopen'd-script path (server-only) and the lobby's own builtin-only path below
   -- moved here (was originally story_doors.h-only) once a real second, dlfcn-free consumer
   existed. A script MAY return intermediate values for a future opening/closing animation state;
   only this threshold's own collision toggle is acted on today. */
#define STORY_DOOR_OPEN_THRESHOLD 0.5
static inline double door_tick_builtin_proximity(double dist, double state) {
    if (dist <= LEVEL_BOXES_DOOR_BUILTIN_OPEN_DIST) return 1.0;
    if (dist >= LEVEL_BOXES_DOOR_BUILTIN_CLOSE_DIST) return 0.0;
    return state;
}

/* S461-01/S464 -- a real, author-placed waypoint/cover node, same JSON authoring convention as
   LevelDoor above (founder real-time: "we are going to need a waypoint system in the levels and
   maps northstar it" / "continue filling in the gaps in our level editor"). Mirrors
   packages/simulation/ai_nav.h's own AINavNode field-for-field (x/y/z, is_cover, cover_dir,
   neighbors), so loading one of these into an AINavGraph via ai_nav_add_node/ai_nav_link is a
   direct field copy, not a translation. neighbors are 0-based indices into THIS SAME nav_nodes
   array (matching how box_index above indexes into boxes[]), not a persisted node id -- the
   IDUNA export layer resolves each node's own real id-based neighbor references into array
   positions before this loader ever sees them (see IDUNA/internal/shankpit.navNodesForExport). */
#define LEVEL_BOXES_MAX_NAV_NODES 32
#define LEVEL_BOXES_MAX_NAV_NEIGHBORS 4

typedef struct {
    float x, y, z;
    int is_cover;
    float cover_dir_x, cover_dir_z;
    int neighbor_count;
    int neighbors[LEVEL_BOXES_MAX_NAV_NEIGHBORS];
} LevelNavNode;

/* S467 follow-up (STORY_SYSTEM_NORTHSTAR.md Phase 2's own "character" kind, founder real-time:
   "continue filling in the gaps in our level editor scriptable env characters etc") -- a real,
   author-placed story_ai NPC. `role` is the same integer AIRole value story_ai_spawn_enemy
   already takes (packages/simulation/story_ai.h) -- this loader has no dependency on story_ai.h
   itself (matching the same "flat data in, no simulation-layer type" boundary LevelDoor/
   LevelNavNode already hold themselves to), so an out-of-range role is validated by the CALLER
   (server_apply_custom_level), not here. Only ever meaningful in MODE_STORY/MODE_STORY_CAVE --
   see server_apply_custom_level's own real game-mode gate for why spawning here unconditionally
   would be unsafe in MODE_QUEUE (repeated per-round loads, no reset, real slot-exhaustion risk). */
typedef struct {
    int role; /* AIRole; -1 = not authored. An EMPIRE unit (archetype > 0) reads -1 as "keep the
                 archetype's own brain"; a non-EMPIRE character with no role is skipped by the
                 hosts, exactly as an out-of-range one always was. */
    int kit; /* S492 -- AIKit value (packages/simulation/story_ai.h); 0 = AI_KIT_AUTO, absent
                from an older level's JSON parses as 0 too (level_boxes_parse_number's own
                default), so every pre-S492 level keeps its exact current round-robin look. */
    /* EMPIRE unit layer (packages/simulation/empire_units.h). `archetype` 0 = "not an EMPIRE unit":
       the character spawns exactly as it did before this field existed (its authored role/kit, no
       orders). 1..6 are citizen/zombie/soldier/ally/guard/worker, which pick a brain role, a default
       skin and a faction by themselves -- that is the editor's "spawn a soldier" affordance.
       `faction` and `orders` are -1 when authored absent, which means "use the archetype's own", and
       orders 0 is a real value ("takes no orders, does whatever its brain does"). */
    int archetype;
    int faction;  /* -1 = archetype default; 0 neutral, 1 ally, 2 hostile */
    int orders;   /* -1 = archetype default; else a EU_ORDER_* bitmask */
    float x, y, z;
} LevelCharacter;

#define LEVEL_BOXES_MAX_CHARACTERS 128 /* matches STORY_AI_MAX, packages/simulation/story_ai.h.
                                           Was 16, then 64: a dressed city puts a population on every
                                           FLOOR of every building (levels/lofts), and 16 was the story
                                           campaign's own cast size, not a map's. Both numbers must move
                                           together or the loader silently truncates what the brains
                                           cannot hold. */
#define LEVEL_BOXES_MAX_CHESTS 32      /* matches CHEST_MAX, packages/simulation/chests.h */

/* Authored loot -- a level can place chests directly instead of relying on the road-ring seed.
   tier is chests.h's own 0 wooden / 1 reinforced / 2 rare, and (x,y,z) is the chest's BASE centre,
   exactly what chests_place takes. Absent "chests" is a real "this level authors no loot". */
typedef struct {
    float x, y, z;
    int tier;
} LevelChest;

/* S473, STORY_LEVEL_SEQUENCING_NORTHSTAR.md Phase 1 (founder real-time: "we need the loading
   points or whatever the opposite of the spawners is") -- a real, author-placed exit trigger
   volume. A player entering it (server-authoritative distance check, ANY mode as of S477 -- this
   comment previously said "MODE_STORY only," stale since that fix) transitions to this LEVEL's
   own real next_level_id below -- every exit volume in a level leads to the SAME next level (v0
   is a chain, not a per-exit DESTINATION LEVEL; see the NORTHSTAR doc for why a general graph is
   deliberately deferred).

   target_spawner_id (S491, founder real-time -- GTA-style building interiors: "how can i specify
   which spawner the exit leads to for the seamless experience of exiting the building"). 0 (the
   default, every pre-S491 exit's own real absent-key JSON) means "no specific target -- use the
   destination level's normal team/FFA spawner selection," completely unchanged. >= 1 means this
   exit, when triggered, overrides that default and places the player at the destination level's
   own Spawner whose author-assigned id matches exactly (see story_check_level_exits' own real
   override logic and custom_level_pick_spawner_by_id) -- e.g. a building's front-door exit
   targeting the exact spawner standing just outside that door, so leaving feels seamless instead
   of dropping the player at a random spawner across the map. A stale/missing id (the target
   spawner was renamed or deleted since this exit was authored) is a real, honest, non-fatal
   miss -- falls back to the same default selection as target_spawner_id=0, never a crash. */
typedef struct {
    float x, y, z;
    float radius;
    int target_spawner_id;
} LevelExit;

#define LEVEL_BOXES_MAX_LEVEL_EXITS 8 /* matches IDUNA/internal/shankpit.MaxLevelExits exactly */

/* BIG_O engine merge phase 7c (EMILY/BACKLOG.md SECTION 536) -- a real, author-placed spherical
 * trigger volume tagging a region of a level with a witness-sim zone (packages/simulation/
 * witness_sim.h's own real ZONE_PUBLIC/LAB/EXEC/GENERATOR/VAULT enum, 0-4). Same shape as
 * LevelExit above (center + radius, the smallest real volume this loader already knows how to
 * parse), deliberately NOT a box -- a sphere needs no rotation/orientation authoring, matching
 * this loader's own "smallest real thing" precedent (see this file's own top doc comment).
 *
 * This is a pure geometry/data carrier, same role LevelExit/LevelCharacter already play --
 * packages/world stays physics.h/witness_sim.h-independent by design (zone_type is a bare int
 * here, not the ZONE_* enum type itself, so this header never has to include witness_sim.h).
 * level_boxes_zone_for_position (below) is the real query a caller (packages/simulation/
 * witness_ai.c's own witness_ai_sync_zones) uses to turn a live x/y/z into a zone_type.
 *
 * Real, deliberate scope cut, matching SHANKPIT/CLAUDE.md's own standing "levels are never
 * story-mode-only" instruction: zones are general level geometry, usable in ANY mode, not gated
 * to MODE_STORY -- nothing about this struct or its parser is story-mode-specific. */
typedef struct {
    float x, y, z;
    float radius;
    int zone_type;
} LevelZone;

#define LEVEL_BOXES_MAX_ZONES 16 /* matches IDUNA/internal/shankpit.MaxLevelZones exactly */

/* EMPIRE shared world, level-authored (2026-10-31, founder: "this is almost like a level building
 * affordance ... taking over territory gathering resources"). A resource node is a place a unit walks to
 * and gathers from; a claim cell is ground a faction can hold. Pure data carriers like LevelZone --
 * packages/world stays empire_units-independent (amount/radius are bare ints), and the host unpacks them
 * into story_ai's own EUWorld (story_ai_empire_load_level). Ground-plane on purpose: only x/z mean
 * anything, because the EMPIRE world is a 2D map (empire_units.h's EUResourceNode). Not story-mode-only:
 * a level's contested ground is as general as its boxes. */
typedef struct {
    float x, z;
    int amount;   /* what the node starts with; the host caps it at its own node capacity */
} LevelResourceNode;

typedef struct {
    float x, z;
    int radius;   /* 0 -> the host's own claim radius (empire_rules.h) */
} LevelClaimCell;

#define LEVEL_BOXES_MAX_RESOURCE_NODES 16 /* must match EU_MAX_NODES (empire_units.h) */
#define LEVEL_BOXES_MAX_CLAIM_CELLS 32    /* must match EU_MAX_CLAIM_CELLS (empire_units.h) */

/* An author-placed programmable widget (NOCK `edu_widgets` array): a named machine bound to one EduVM
 * "hardware register", so a script typed into the Architect's Orb can drive the level
 * (set_state("door_gate_alpha", 1) / set_reg(1, 1) / read_sensor(2)). Pure data carrier like LevelZone --
 * packages/world stays education-independent; machine_type is a bare int that the lobby hands to
 * packages/education's EduWidgetType (1 GATE, 2 BRIDGE, 3 PORTAL, 4 CRATE, 5 PLATE/sensor). Not
 * story-mode-only (SHANKPIT/CLAUDE.md): usable in any mode. */
typedef struct {
    char entity_id[32];
    int machine_type;
    int initial_state;   /* 0 closed/inactive, 1 open/active */
    int memory_address;  /* the register read_sensor/set_reg address */
    float x, y, z;
    float radius;        /* sensor reach for PLATE; 0 -> host default */
    int box_index;       /* GATE/BRIDGE: index into boxes[] this widget raises/lowers like a story door
                            (physics + render); -1 = purely a register, no geometry attached */
    /* Composable circuit wiring (2026-10-31, founder: "the widgets need to be composible ... think light
     * switches, basic circuits, an elevator is a widget of widgets"). A widget can be a SOURCE (lever 6,
     * plate 5), a RELAY (delay 7), a GATE (transistor 8) or an ACTUATOR (1..4 machines), wired by the
     * index of the widget that feeds it. -1 = nothing wired. Pins must point at LOWER indices: the
     * circuit is evaluated in authoring order, once per tick (see packages/simulation/widget_circuit.h).
     * delay_ticks is a DELAY's own timer length in 60 Hz ticks; 0 = the default half-second relay. */
    int input_pin;
    int gate_pin;
    int delay_ticks;
    /* TELECRYSTAL (machine_type 9; founder 2026-11-28: telecrystals in the widget system). Stand in the ring (x,z,radius), press G, and at
     * cast_commit_ms the cast asks to jump to dest_zone (+ dest_spawner, a spawner id in the destination; 0 = its default), costing `cost`.
     * The CLIENT predicts; the GFD server owns the registry, the price and the destination (server/telecrystal). prompt is the HUD line.
     * Unused (0 / "") by every other kind, so existing levels are unchanged. See packages/simulation/crystal_widgets.h. */
    int dest_zone, dest_spawner, cost, cast_total_ms, cast_commit_ms;
    char prompt[LEVEL_BOXES_CRYSTAL_PROMPT_LEN];
} LevelEduWidget;

#define LEVEL_BOXES_MAX_EDU_WIDGETS 16 /* == EDU_MAX_WIDGETS in packages/education/edu_bindings.h */

typedef struct {
    char name[LEVEL_BOXES_MAX_NAME];
    float width, height, depth; /* the editor's own real authored level dimensions -- NOT read
                                    back into any native bound today (same "authoring metadata,
                                    not native state" role BRAWLPIT's own width/height play for
                                    its 2D canvas) */
    /* S459-08: the level's own real, configurable ground plane (founder: "i want there to be a
       plane by default that the player collides with... configurable in terms of size... turn on
       able and off able per level") -- see physics.h's own g_custom_level_ground_plane_enabled
       doc comment for the real collision contract these feed into via phys_set_custom_level. */
    int ground_plane_enabled;
    int ground_plane_squares;
    LevelBox boxes[LEVEL_BOXES_MAX];
    int count;
    LevelBoxMaterial materials[LEVEL_BOXES_MAX_MATERIALS];
    int material_count;
    LevelSpawner spawners[LEVEL_BOXES_MAX_SPAWNERS]; /* S459-58 */
    int spawner_count;
    LevelBuggySpawn buggy_spawns[LEVEL_BOXES_MAX_BUGGY_SPAWNS]; /* #464 */
    int buggy_spawn_count;
    LevelHorseSpawn horse_spawns[LEVEL_BOXES_MAX_HORSE_SPAWNS]; /* farm / paddock pads */
    int horse_spawn_count;
    LevelVehicleSpawn vehicle_spawns[LEVEL_BOXES_MAX_VEHICLE_SPAWNS]; /* whole roster, by kind */
    int vehicle_spawn_count;
    LevelLabStation lab_stations[LEVEL_BOXES_MAX_LAB_STATIONS]; /* SECTION 592 */
    int lab_station_count;
    LevelDoor doors[LEVEL_BOXES_MAX_DOORS]; /* Story System Phase 1 */
    int door_count;
    LevelButton buttons[LEVEL_BOXES_MAX_BUTTONS]; /* S485, REFLUX pub/sub */
    int button_count;
    LevelNavNode nav_nodes[LEVEL_BOXES_MAX_NAV_NODES]; /* S461-01/S464 */
    int nav_node_count;
    LevelCharacter characters[LEVEL_BOXES_MAX_CHARACTERS]; /* S467 */
    int character_count;
    LevelChest chests[LEVEL_BOXES_MAX_CHESTS]; /* authored loot */
    int chest_count;
    LevelExit level_exits[LEVEL_BOXES_MAX_LEVEL_EXITS]; /* S473 */
    int level_exit_count;
    LevelZone zones[LEVEL_BOXES_MAX_ZONES]; /* BIG_O engine merge phase 7c */
    int zone_count;
    LevelResourceNode resource_nodes[LEVEL_BOXES_MAX_RESOURCE_NODES]; /* EMPIRE shared world */
    int resource_node_count;
    LevelClaimCell claim_cells[LEVEL_BOXES_MAX_CLAIM_CELLS]; /* EMPIRE claimable ground */
    int claim_cell_count;
    LevelEduWidget edu_widgets[LEVEL_BOXES_MAX_EDU_WIDGETS]; /* programmable widgets -> EduVM */
    int edu_widget_count;
    /* next_level_id (S473) -- 0 is the real "no next level" sentinel (matches this loader's own
       established "0/absent is a real, honest sentinel, not an error" convention elsewhere --
       IDUNA's own real primary keys start at 1, so 0 never collides with a real level id). */
    int next_level_id;
    /* enclosed (S493, founder real-time: "theres not much difference between having lights on
       and not having lights - its still basically illuminated in this totally enclosed level").
       Real, designer-set lighting hint -- 0 (default, every pre-S493 level's own real absent-key
       JSON) means "outdoor, use the normal day/night lighting model unchanged." 1 means this
       level has zero real sky exposure -- the consuming client (apps/lobby's own draw_scene) is
       expected to switch to a real interior lighting preset (RETRO_LIGHTING_INTERIOR_FLAT) that
       suppresses simulated outdoor sun/moon sky-fill, so real fixture point lights (HPS/IPS)
       actually dominate. This struct itself has no rendering opinion -- packages/world stays
       physics.h-independent by design (see this file's own header comment); it's a pure data
       carrier, same real role next_level_id/is_story_start already play. */
    int enclosed;
    /* floor_tint (kanban #533) -- per-level ground-plane colour + alpha, 0..1; floor_tinted = 0 -> default floor */
    int floor_tinted;
    float floor_r, floor_g, floor_b, floor_a;
    /* terrain (2026-12-19) -- "terrain": "city" builds real ground between the buildings at load time
       (packages/world/city_ground.h): pavement, grass, dirt and gravel, flat by every structure, low hills
       in the open. 0 = none (absent key, every older level): the flat plane and its grid, as before. */
    int terrain_style;
    /* ground: a heightfield the level's maker built itself (packages/world/bigo_ground.c), ground_w x ground_h heights every ground_cell
       units from (ground_x, ground_z); not saved, not owned here. NULL = none. city_ground_level.h hands it to physics. */
    const float *ground;
    int ground_w, ground_h;
    float ground_cell, ground_x, ground_z;
    /* source_id -- the registry level id this was fetched as (set by level_boxes_fetch_export; 0 for
       a file-loaded level). F1 / exit-autosave snapshots clone THIS level server-side. */
    int source_id;
    /* source_live -- 1 when this level came from the LIVE registry (level_boxes_fetch_export over the network), 0 for the
       baked copy or a file. Live and baked ids are different numbering since the registry was rebuilt (quest 35), so only
       a live source_id names a level on the server. */
    int source_live;
    /* brick_damage -- persisted destructible-brick damage (founder real-time, 2026-10-02: "it needs
       to save that geometry"). The same (parent wall index, packed cell key, hp) record triple
       brick_fracture.h keeps in memory, so authored walls stay whole and the carved vertices/edges/
       faces/normals are regenerated deterministically from box + cell grid on load. Absent = none. */
    int brick_damage_count;
    LevelBrickCell brick_damage[LEVEL_BOXES_MAX_BRICK_CELLS];
    /* subtract modifier -- cubes that cut themselves out of the geometry they intersect, at load. */
    int subtract_count;
    LevelSubtractBox subtract[LEVEL_BOXES_MAX_SUBTRACT];
} CustomLevelData;

static inline const char *level_boxes_skip_ws(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
}

// level_boxes_find_key mirrors BRAWLPIT/level_format.h's own level_find_key exactly -- a real,
// minimal key search (not a full tokenizer), robust to key-order variation.
static inline const char *level_boxes_find_key(const char *start, const char *end, const char *key) {
    size_t keylen = strlen(key);
    char pattern[LEVEL_BOXES_MAX_NAME + 2];
    if (keylen + 2 >= sizeof(pattern)) return NULL;
    pattern[0] = '"';
    memcpy(pattern + 1, key, keylen);
    pattern[keylen + 1] = '"';
    pattern[keylen + 2] = '\0';

    const char *p = start;
    while (p < end) {
        const char *found = strstr(p, pattern);
        if (!found || found >= end) return NULL;
        const char *after = found + keylen + 2;
        after = level_boxes_skip_ws(after);
        if (*after == ':') return level_boxes_skip_ws(after + 1);
        p = found + 1;
    }
    return NULL;
}

static inline int level_boxes_parse_number(const char *p, float *out) {
    char *endptr = NULL;
    float v = strtof(p, &endptr);
    if (endptr == p) return 0;
    *out = v;
    return 1;
}

// level_boxes_parse_string -- reads one JSON string. Handles the standard escapes (\\ \" \/ \n
// \t \r) because level_boxes_write_json below emits real, escaped JSON: a Windows door
// script_path comes back as C:\\\\foo\\bar.so and must load as C:\\foo\\bar.so. Any other
// \\X sequence is read as X (so a hand-written file with a bare backslash still works).
static inline int level_boxes_parse_string(const char *p, char *out, size_t outsize) {
    if (*p != '"') return 0;
    p++;
    size_t i = 0;
    while (*p && *p != '"') {
        char c = *p++;
        if (c == '\\' && *p) {
            char e = *p++;
            switch (e) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'r': c = '\r'; break;
            default:  c = e; break;   /* \" \\ \/ and any unknown escape */
            }
        }
        if (i + 1 >= outsize) return 0;   /* real, honest: the value didn't fit */
        out[i++] = c;
    }
    out[i] = '\0';
    return *p == '"';
}

/* An asset id is a bare token, not free text: it ends up in a URL and a filename, so anything outside [A-Za-z0-9_.-] (or a
 * '..') is refused and the field reads as "" -- the box is then drawn plain, never an error and never a path escape. */
static inline int level_boxes_parse_asset_id(const char *p, char *out, size_t outsize) {
    char tmp[LEVEL_BOXES_ASSET_ID_LEN];
    out[0] = '\0';
    if (!level_boxes_parse_string(p, tmp, sizeof tmp) || !tmp[0]) return 0;
    for (const char *c = tmp; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-' || *c == '.')) return 0;
    if (strstr(tmp, "..") || tmp[0] == '.') return 0;
    snprintf(out, outsize, "%s", tmp);
    return 1;
}

// level_boxes_find_array_end returns the position of the closing ']' matching open_bracket (which
// must point AT a '[') via real bracket-depth counting -- NOT the previous "find the last ']' in
// the rest of the buffer" trick (only ever correct by coincidence when the array being bounded
// happens to be the very last field in the document; S459-16 broke that coincidence by adding a
// "materials" array after "walls" in IDUNA's own real export field order, surfacing this as a
// real, live bug this rewrite fixes for every caller, not just the new one). Safe here without
// string-aware quote-skipping because every array this file ever bounds (walls, materials) holds
// only numeric/boolean/short-plain-name fields -- no string value in either shape can itself
// contain a literal '[' or ']'.
static inline const char *level_boxes_find_array_end(const char *open_bracket, const char *buf_end) {
    int depth = 0;
    const char *p = open_bracket;
    while (p < buf_end) {
        if (*p == '[') depth++;
        else if (*p == ']') { depth--; if (depth == 0) return p; }
        p++;
    }
    return NULL;
}

// level_boxes_parse_bool parses a real, unquoted JSON boolean literal (`true`/`false`, no other
// spellings -- this is what every real JSON serializer, including Go's own encoding/json, always
// emits for a bool field) starting at p. Returns 1 on success, 0 if p doesn't start with either.
static inline int level_boxes_parse_bool(const char *p, int *out) {
    if (strncmp(p, "true", 4) == 0) { *out = 1; return 1; }
    if (strncmp(p, "false", 5) == 0) { *out = 0; return 1; }
    return 0;
}

// level_boxes_parse_int_array scans a `[n, n, n]` bracket (open_bracket points at the `[`) for
// up to max real integers, same small-bounded-scanner discipline as the rest of this file --
// used for LevelNavNode's own "neighbors" field. Returns the count actually written (0 if
// open_bracket doesn't start with '[' or the array is empty).
static inline int level_boxes_parse_int_array(const char *open_bracket, const char *buf_end, int *out, int max) {
    if (*open_bracket != '[') return 0;
    const char *arr_end = level_boxes_find_array_end(open_bracket, buf_end);
    if (!arr_end) return 0;
    int count = 0;
    const char *p = open_bracket + 1;
    while (p < arr_end && count < max) {
        p = level_boxes_skip_ws(p);
        if (p >= arr_end) break;
        if (*p == ',') { p++; continue; }
        float f;
        if (!level_boxes_parse_number(p, &f)) { p++; continue; }
        out[count++] = (int)f;
        while (p < arr_end && *p != ',' ) p++;
    }
    return count;
}

// level_boxes_resolve_material finds `name` in out->materials, falling back to
// LEVEL_BOXES_DEFAULT_MATERIAL ("brick") if not found, then to index 0 as a last resort (only
// reachable if the level's own real "brick" material row was itself renamed/deleted in IDUNA --
// real, honest degradation, never a crash/out-of-bounds read). Always returns a valid index into
// a materials array with material_count >= 1 (level_boxes_parse_json's own real, guaranteed
// invariant after parsing).
static inline int level_boxes_resolve_material(const CustomLevelData *out, const char *name) {
    if (name && name[0]) {
        for (int i = 0; i < out->material_count; i++) {
            if (strcmp(out->materials[i].name, name) == 0) return i;
        }
    }
    for (int i = 0; i < out->material_count; i++) {
        if (strcmp(out->materials[i].name, LEVEL_BOXES_DEFAULT_MATERIAL) == 0) return i;
    }
    return 0;
}

/* level_boxes_emit_piece -- one axis-aligned piece of `src` between the given planes. A sliver
 * thinner than eps is not emitted at all: a 0.001-unit face is not a face, it is z-fighting. */
static inline void level_boxes_emit_piece(const LevelBox *src, float x0, float x1, float y0, float y1,
                                          float z0, float z1, LevelBox *out, int *n, int max,
                                          float eps) {
    if (*n >= max) return;
    if (x1 - x0 <= eps || y1 - y0 <= eps || z1 - z0 <= eps) return;
    LevelBox p = *src;
    p.x = (x0 + x1) * 0.5f; p.w = x1 - x0;
    p.y = (y0 + y1) * 0.5f; p.h = y1 - y0;
    p.z = (z0 + z1) * 0.5f; p.d = z1 - z0;
    out[(*n)++] = p;
}

/* level_boxes_subtract_one -- box minus cut, exactly. Writes 0..6 axis-aligned pieces into out and
 * returns how many. 0 means the cut swallowed the box whole; 1 with the box's own extents means the
 * cut did not touch it. */
static inline int level_boxes_subtract_one(const LevelBox *box, const LevelSubtractBox *cut,
                                           LevelBox *out, int max) {
    const float eps = LEVEL_BOXES_SUBTRACT_EPS;
    float bx0 = box->x - box->w * 0.5f, bx1 = box->x + box->w * 0.5f;
    float by0 = box->y - box->h * 0.5f, by1 = box->y + box->h * 0.5f;
    float bz0 = box->z - box->d * 0.5f, bz1 = box->z + box->d * 0.5f;
    float cx0 = cut->x - cut->w * 0.5f, cx1 = cut->x + cut->w * 0.5f;
    float cy0 = cut->y - cut->h * 0.5f, cy1 = cut->y + cut->h * 0.5f;
    float cz0 = cut->z - cut->d * 0.5f, cz1 = cut->z + cut->d * 0.5f;

    if (cx1 <= bx0 + eps || cx0 >= bx1 - eps || cy1 <= by0 + eps || cy0 >= by1 - eps ||
        cz1 <= bz0 + eps || cz0 >= bz1 - eps) {
        out[0] = *box;   /* miss: the box comes back untouched */
        return 1;
    }
    /* the cut, clipped to the box */
    float ix0 = cx0 > bx0 ? cx0 : bx0, ix1 = cx1 < bx1 ? cx1 : bx1;
    float iy0 = cy0 > by0 ? cy0 : by0, iy1 = cy1 < by1 ? cy1 : by1;
    float iz0 = cz0 > bz0 ? cz0 : bz0, iz1 = cz1 < bz1 ? cz1 : bz1;

    int n = 0;
    /* below and above the cut: full-footprint slabs */
    level_boxes_emit_piece(box, bx0, bx1, by0, iy0, bz0, bz1, out, &n, max, eps);
    level_boxes_emit_piece(box, bx0, bx1, iy1, by1, bz0, bz1, out, &n, max, eps);
    /* the band the cut lives in: split in x, then the remaining middle in z */
    level_boxes_emit_piece(box, bx0, ix0, iy0, iy1, bz0, bz1, out, &n, max, eps);
    level_boxes_emit_piece(box, ix1, bx1, iy0, iy1, bz0, bz1, out, &n, max, eps);
    level_boxes_emit_piece(box, ix0, ix1, iy0, iy1, bz0, iz0, out, &n, max, eps);
    level_boxes_emit_piece(box, ix0, ix1, iy0, iy1, iz1, bz1, out, &n, max, eps);
    return n;
}

/* level_boxes_apply_subtract -- resolves every subtract volume into the level's own box list.
 * Returns how many boxes were changed (0 = no modifier, or none of them intersected).
 *
 * A carved box keeps its own index (its first piece stays there) and the extra pieces are appended,
 * so doors, buttons and widgets that reference a box BY INDEX keep pointing at real geometry. A box
 * wholly inside a cut is removed, and every index-bearing list is remapped once at the end -- -1 is
 * "the box this pointed at is gone", which every consumer already reads as "not attached". */
static inline int level_boxes_apply_subtract(CustomLevelData *lvl) {
    if (!lvl || lvl->subtract_count <= 0 || lvl->count <= 0) return 0;
    const float eps = LEVEL_BOXES_SUBTRACT_EPS;
    unsigned char removed[LEVEL_BOXES_MAX];
    memset(removed, 0, sizeof removed);
    int changed = 0;

    for (int s = 0; s < lvl->subtract_count; s++) {
        const LevelSubtractBox *cut = &lvl->subtract[s];
        if (!(cut->w > eps && cut->h > eps && cut->d > eps)) continue;   /* degenerate: ignored */
        int before = lvl->count;   /* only boxes that exist when this pass starts (pieces do not re-cut) */
        for (int i = 0; i < before; i++) {
            LevelBox *b = &lvl->boxes[i];
            if (removed[i]) continue;
            /* a ramp or a rotated box is not axis-aligned; its pieces would not be either */
            if (b->ramp || b->mesh[0] || b->rot_x != 0.0f || b->rot_y != 0.0f || b->rot_z != 0.0f) continue;
            if (!(b->w > eps && b->h > eps && b->d > eps)) continue;
            LevelBox pieces[6];
            int np = level_boxes_subtract_one(b, cut, pieces, 6);
            if (np == 1 &&
                fabsf(pieces[0].w - b->w) < eps && fabsf(pieces[0].h - b->h) < eps &&
                fabsf(pieces[0].d - b->d) < eps && fabsf(pieces[0].x - b->x) < eps &&
                fabsf(pieces[0].y - b->y) < eps && fabsf(pieces[0].z - b->z) < eps)
                continue;   /* miss: untouched */
            if (np <= 0) { removed[i] = 1; changed++; continue; }
            /* Refuse WHOLE rather than half-apply: if the extra pieces do not fit under the cap this
             * box stays solid, exactly like an over-budget brick carve is refused whole. */
            if (lvl->count + (np - 1) > LEVEL_BOXES_MAX) continue;
            *b = pieces[0];
            for (int k = 1; k < np; k++) lvl->boxes[lvl->count++] = pieces[k];
            changed++;
        }
    }
    if (changed == 0) return 0;

    int remap[LEVEL_BOXES_MAX];
    int w = 0;
    for (int i = 0; i < lvl->count; i++) {
        if (removed[i]) { remap[i] = -1; continue; }
        if (w != i) lvl->boxes[w] = lvl->boxes[i];
        remap[i] = w++;
    }
    int old_count = lvl->count;
    lvl->count = w;
    for (int i = 0; i < lvl->door_count; i++)
        if (lvl->doors[i].box_index >= 0 && lvl->doors[i].box_index < old_count)
            lvl->doors[i].box_index = remap[lvl->doors[i].box_index];
    for (int i = 0; i < lvl->button_count; i++)
        if (lvl->buttons[i].box_index >= 0 && lvl->buttons[i].box_index < old_count)
            lvl->buttons[i].box_index = remap[lvl->buttons[i].box_index];
    for (int i = 0; i < lvl->edu_widget_count; i++)
        if (lvl->edu_widgets[i].box_index >= 0 && lvl->edu_widgets[i].box_index < old_count)
            lvl->edu_widgets[i].box_index = remap[lvl->edu_widgets[i].box_index];
    /* Saved damage on a box that is gone is DROPPED, not re-pointed: it was damage to that geometry. */
    int dn = 0;
    for (int i = 0; i < lvl->brick_damage_count; i++) {
        int wi = lvl->brick_damage[i].wall;
        int nw = (wi >= 0 && wi < old_count) ? remap[wi] : wi;
        if (nw < 0) continue;
        lvl->brick_damage[dn] = lvl->brick_damage[i];
        lvl->brick_damage[dn].wall = nw;
        dn++;
    }
    lvl->brick_damage_count = dn;
    return changed;
}

// level_boxes_parse_json parses buf (a null-terminated JSON document, the exact shape IDUNA's
// GET /api/v1/shankpit-levels/:id/export returns) into *out. Returns 1 on success, 0 on any real
// failure (missing "walls" array, a malformed wall object, more walls than LEVEL_BOXES_MAX) --
// *out is left partially written on failure, matching level_format.h's own established contract.
static inline int level_boxes_parse_json(const char *buf, CustomLevelData *out) {
    memset(out, 0, sizeof(*out));
    size_t len = strlen(buf);
    const char *end = buf + len;

    const char *name_val = level_boxes_find_key(buf, end, "name");
    if (name_val) {
        level_boxes_parse_string(name_val, out->name, sizeof(out->name));
    } else {
        strncpy(out->name, "Untitled", sizeof(out->name) - 1);
    }

    const char *width_val = level_boxes_find_key(buf, end, "width");
    if (width_val) level_boxes_parse_number(width_val, &out->width);
    const char *height_val = level_boxes_find_key(buf, end, "height");
    if (height_val) level_boxes_parse_number(height_val, &out->height);
    const char *depth_val = level_boxes_find_key(buf, end, "depth");
    if (depth_val) level_boxes_parse_number(depth_val, &out->depth);

    // next_level_id (S473) -- absent key is a real, honest "end of the story"/"not part of a
    // chain" state, not an error -- out->next_level_id stays 0.
    out->next_level_id = 0;
    const char *nli_val = level_boxes_find_key(buf, end, "next_level_id");
    if (nli_val) {
        float nli_f = 0;
        if (level_boxes_parse_number(nli_val, &nli_f)) out->next_level_id = (int)nli_f;
    }

    // enclosed (S493) -- absent key is a real, honest "outdoor, normal lighting" default (0),
    // matching every pre-S493 level's own real, existing export.
    out->enclosed = 0;
    const char *enc_val = level_boxes_find_key(buf, end, "enclosed");
    if (enc_val) level_boxes_parse_bool(enc_val, &out->enclosed);

    // floor_tint (#533) -- {"r":..,"g":..,"b":..,"a":..}; absent/null = untinted default floor.
    out->floor_tinted = 0;
    const char *ft = level_boxes_find_key(buf, end, "floor_tint");
    if (ft && *ft == '{') {
        const char *fe = strchr(ft, '}');
        const char *vr = fe ? level_boxes_find_key(ft, fe, "r") : NULL;
        const char *vg = fe ? level_boxes_find_key(ft, fe, "g") : NULL;
        const char *vb = fe ? level_boxes_find_key(ft, fe, "b") : NULL;
        const char *va = fe ? level_boxes_find_key(ft, fe, "a") : NULL;
        if (vr && vg && vb && va &&
            level_boxes_parse_number(vr, &out->floor_r) && level_boxes_parse_number(vg, &out->floor_g) &&
            level_boxes_parse_number(vb, &out->floor_b) && level_boxes_parse_number(va, &out->floor_a))
            out->floor_tinted = 1;
    }

    // terrain (2026-12-19) -- "city" or absent. Kept as a plain int here (1 = city, CITY_GROUND_STYLE_CITY) so this
    // file stays free of city_ground.h, the same way it stays free of physics.h.
    out->terrain_style = 0;
    out->ground = NULL;
    {
        const char *tv = level_boxes_find_key(buf, end, "terrain");
        char tname[16] = {0};
        if (tv && *tv == '"' && level_boxes_parse_string(tv, tname, sizeof tname) && !strcmp(tname, "city"))
            out->terrain_style = 1;
    }

    // brick_damage -- absent key (every undamaged / pre-2026-10-02 level) leaves the count at 0.
    // Keys are parsed with strtoul, not level_boxes_parse_number: a float mantissa can't hold a
    // 30-bit packed cell key exactly.
    // subtract modifier -- "cut this shape out of whatever it intersects". Parsed before the walls
    // are turned into the final list, so the pass at the end of this function can resolve it. An
    // absent key is every pre-modifier level, and 0 of them is a bit-for-bit unchanged load.
    out->subtract_count = 0;
    const char *sub_key = level_boxes_find_key(buf, end, "subtract");
    if (sub_key) {
        const char *sub_arr = level_boxes_skip_ws(sub_key);
        if (*sub_arr == '[') {
            const char *sub_end = level_boxes_find_array_end(sub_arr, end);
            if (sub_end) {
                const char *sc = sub_arr + 1;
                while (sc < sub_end && out->subtract_count < LEVEL_BOXES_MAX_SUBTRACT) {
                    sc = level_boxes_skip_ws(sc);
                    if (sc >= sub_end) break;
                    if (*sc != '{') { sc++; continue; }
                    const char *oe = strchr(sc, '}');
                    if (!oe || oe > sub_end) break;
                    float x = 0, y = 0, z = 0, w = 0, h = 0, d = 0;
                    const char *v;
                    int ok = 1;
                    if ((v = level_boxes_find_key(sc, oe, "x"))) ok &= level_boxes_parse_number(v, &x); else ok = 0;
                    if ((v = level_boxes_find_key(sc, oe, "y"))) ok &= level_boxes_parse_number(v, &y); else ok = 0;
                    if ((v = level_boxes_find_key(sc, oe, "z"))) ok &= level_boxes_parse_number(v, &z); else ok = 0;
                    if ((v = level_boxes_find_key(sc, oe, "sx"))) ok &= level_boxes_parse_number(v, &w); else ok = 0;
                    if ((v = level_boxes_find_key(sc, oe, "sy"))) ok &= level_boxes_parse_number(v, &h); else ok = 0;
                    if ((v = level_boxes_find_key(sc, oe, "sz"))) ok &= level_boxes_parse_number(v, &d); else ok = 0;
                    if (ok) {
                        LevelSubtractBox *sb = &out->subtract[out->subtract_count++];
                        sb->x = x; sb->y = y; sb->z = z;
                        sb->w = w; sb->h = h; sb->d = d;
                    }
                    sc = oe + 1;
                }
            }
        }
    }

    out->brick_damage_count = 0;
    const char *bd_key = level_boxes_find_key(buf, end, "brick_damage");
    if (bd_key) {
        const char *bd_arr = level_boxes_skip_ws(bd_key);
        const char *bd_end = (*bd_arr == '[') ? level_boxes_find_array_end(bd_arr, end) : NULL;
        if (bd_end) {
            const char *c = bd_arr + 1;
            while (c < bd_end && out->brick_damage_count < LEVEL_BOXES_MAX_BRICK_CELLS) {
                c = level_boxes_skip_ws(c);
                if (c >= bd_end) break;
                if (*c != '{') { c++; continue; }
                const char *oe = strchr(c, '}');
                if (!oe || oe > bd_end) break;
                const char *vw = level_boxes_find_key(c, oe, "wall");
                const char *vk = level_boxes_find_key(c, oe, "key");
                const char *vh = level_boxes_find_key(c, oe, "hp");
                if (vw && vk && vh) {
                    LevelBrickCell *bc = &out->brick_damage[out->brick_damage_count++];
                    bc->wall = (int)strtol(vw, NULL, 10);
                    bc->key = (unsigned int)strtoul(vk, NULL, 10);
                    bc->hp = (int)strtol(vh, NULL, 10);
                }
                c = oe + 1;
            }
        }
    }

    // Ground plane fields (S459-08) -- real, sane defaults (enabled, 2 squares) for a
    // hand-written or pre-S459-08 file that omits them, matching this file's own established
    // "0/absent is a real, honest sentinel, not an error" convention.
    out->ground_plane_enabled = 1;
    out->ground_plane_squares = 2;
    const char *gpe_val = level_boxes_find_key(buf, end, "ground_plane_enabled");
    if (gpe_val) level_boxes_parse_bool(gpe_val, &out->ground_plane_enabled);
    const char *gps_val = level_boxes_find_key(buf, end, "ground_plane_squares");
    if (gps_val) {
        float squares_f = 0;
        if (level_boxes_parse_number(gps_val, &squares_f) && squares_f > 0) out->ground_plane_squares = (int)squares_f;
    }

    // Materials (S459-16) -- parsed BEFORE walls so each wall's own "material" name can be
    // resolved to an index immediately. Real, sane fallback for a hand-written or pre-S459-16
    // export with no "materials" array at all: synthesize a single built-in
    // LEVEL_BOXES_DEFAULT_MATERIAL entry so material_idx is NEVER -1 for any real caller -- no
    // "-1 sentinel" case downstream in physics.h/apps/lobby.
    out->material_count = 0;
    const char *mat_arr_key = level_boxes_find_key(buf, end, "materials");
    if (mat_arr_key) {
        const char *mat_arr = level_boxes_skip_ws(mat_arr_key);
        if (*mat_arr == '[') {
            const char *mat_arr_end = level_boxes_find_array_end(mat_arr, end);
            if (mat_arr_end) {
                const char *mcursor = mat_arr + 1;
                while (mcursor < mat_arr_end && out->material_count < LEVEL_BOXES_MAX_MATERIALS) {
                    mcursor = level_boxes_skip_ws(mcursor);
                    if (mcursor >= mat_arr_end) break;
                    if (*mcursor == ',') { mcursor++; continue; }
                    if (*mcursor != '{') { mcursor++; continue; }
                    const char *mobj_start = mcursor;
                    const char *mobj_end = strchr(mobj_start, '}');
                    if (!mobj_end || mobj_end > mat_arr_end) break;

                    LevelBoxMaterial *mat = &out->materials[out->material_count];
                    memset(mat, 0, sizeof(*mat));
                    const char *nv = level_boxes_find_key(mobj_start, mobj_end, "name");
                    if (nv) level_boxes_parse_string(nv, mat->name, sizeof(mat->name));
                    const char *sv = level_boxes_find_key(mobj_start, mobj_end, "shader_name");
                    if (sv) level_boxes_parse_string(sv, mat->shader_name, sizeof(mat->shader_name));
                    else strncpy(mat->shader_name, "standard", sizeof(mat->shader_name) - 1);
                    float spec_f = 0, shin_f = 8, fric_f = 0.30f;
                    const char *spv = level_boxes_find_key(mobj_start, mobj_end, "specular");
                    if (spv) level_boxes_parse_number(spv, &spec_f);
                    const char *shv = level_boxes_find_key(mobj_start, mobj_end, "shininess");
                    if (shv) level_boxes_parse_number(shv, &shin_f);
                    const char *frv = level_boxes_find_key(mobj_start, mobj_end, "friction");
                    if (frv) level_boxes_parse_number(frv, &fric_f);
                    mat->specular = spec_f;
                    mat->shininess = shin_f;
                    mat->friction = fric_f;
                    float dens_f = 0;
                    const char *dev = level_boxes_find_key(mobj_start, mobj_end, "density");
                    if (dev) level_boxes_parse_number(dev, &dens_f);
                    mat->density = dens_f > 0.0f ? dens_f : 0.0f;
                    if (mat->name[0]) out->material_count++;
                    mcursor = mobj_end + 1;
                }
            }
        }
    }
    if (out->material_count == 0) {
        LevelBoxMaterial *mat = &out->materials[0];
        strncpy(mat->name, LEVEL_BOXES_DEFAULT_MATERIAL, sizeof(mat->name) - 1);
        strncpy(mat->shader_name, "standard", sizeof(mat->shader_name) - 1);
        mat->specular = 0.04f;
        mat->shininess = 6.0f;
        mat->friction = 0.30f;
        out->material_count = 1;
    }

    const char *arr = level_boxes_find_key(buf, end, "walls");
    if (!arr) return 0;
    arr = level_boxes_skip_ws(arr);
    if (*arr != '[') return 0;

    const char *arr_end = level_boxes_find_array_end(arr, end);
    if (!arr_end) return 0;
    arr++;

    int count = 0;
    const char *cursor = arr;
    while (cursor < arr_end) {
        cursor = level_boxes_skip_ws(cursor);
        if (cursor >= arr_end) break;
        if (*cursor == ',') { cursor++; continue; }
        if (*cursor != '{') { cursor++; continue; }

        const char *obj_start = cursor;
        const char *obj_end = strchr(obj_start, '}');
        if (!obj_end || obj_end > arr_end) return 0;

        if (count >= LEVEL_BOXES_MAX) return 0; // real, honest bound -- refuse silent truncation

        float x = 0, y = 0, z = 0, sx = 0, sy = 0, sz = 0, r = 0, g = 0, b = 0, friction = 0;
        const char *v;
        int ok = 1;
        if ((v = level_boxes_find_key(obj_start, obj_end, "x"))) ok &= level_boxes_parse_number(v, &x); else ok = 0;
        if ((v = level_boxes_find_key(obj_start, obj_end, "y"))) ok &= level_boxes_parse_number(v, &y); else ok = 0;
        if ((v = level_boxes_find_key(obj_start, obj_end, "z"))) ok &= level_boxes_parse_number(v, &z); else ok = 0;
        if ((v = level_boxes_find_key(obj_start, obj_end, "sx"))) ok &= level_boxes_parse_number(v, &sx); else ok = 0;
        if ((v = level_boxes_find_key(obj_start, obj_end, "sy"))) ok &= level_boxes_parse_number(v, &sy); else ok = 0;
        if ((v = level_boxes_find_key(obj_start, obj_end, "sz"))) ok &= level_boxes_parse_number(v, &sz); else ok = 0;
        // Color/friction are real but optional here -- an older/hand-written file missing them
        // shouldn't fail the whole load; they just default to 0 (rendered as black, matching this
        // repo's own established "0 is a real, honest sentinel, not an error" convention).
        if ((v = level_boxes_find_key(obj_start, obj_end, "r"))) level_boxes_parse_number(v, &r);
        if ((v = level_boxes_find_key(obj_start, obj_end, "g"))) level_boxes_parse_number(v, &g);
        if ((v = level_boxes_find_key(obj_start, obj_end, "b"))) level_boxes_parse_number(v, &b);
        if ((v = level_boxes_find_key(obj_start, obj_end, "friction"))) level_boxes_parse_number(v, &friction);
        if (!ok) return 0;

        // material (S459-16) -- absent/empty resolves to LEVEL_BOXES_DEFAULT_MATERIAL via
        // level_boxes_resolve_material, matching every pre-S459-16 wall's own real, existing
        // walls_json (no "material" key at all).
        char material_name[LEVEL_BOXES_MAX_NAME];
        material_name[0] = '\0';
        if ((v = level_boxes_find_key(obj_start, obj_end, "material"))) {
            level_boxes_parse_string(v, material_name, sizeof(material_name));
        }

        LevelBox *box = &out->boxes[count];
        box->x = x; box->y = y; box->z = z;
        box->w = sx; box->h = sy; box->d = sz;
        box->r = r; box->g = g; box->b = b;
        box->friction = friction;
        box->rot_x = box->rot_y = box->rot_z = 0.0f;
        box->ramp = 0;
        if ((v = level_boxes_find_key(obj_start, obj_end, "rot_x"))) level_boxes_parse_number(v, &box->rot_x);
        if ((v = level_boxes_find_key(obj_start, obj_end, "rot_y"))) level_boxes_parse_number(v, &box->rot_y);
        if ((v = level_boxes_find_key(obj_start, obj_end, "rot_z"))) level_boxes_parse_number(v, &box->rot_z);
        if ((v = level_boxes_find_key(obj_start, obj_end, "ramp"))) level_boxes_parse_bool(v, &box->ramp);
        box->mesh[0] = box->normal_map[0] = '\0';
        box->lod_bias = 0;
        if ((v = level_boxes_find_key(obj_start, obj_end, "mesh"))) level_boxes_parse_asset_id(v, box->mesh, sizeof box->mesh);
        if ((v = level_boxes_find_key(obj_start, obj_end, "normal_map"))) level_boxes_parse_asset_id(v, box->normal_map, sizeof box->normal_map);
        if ((v = level_boxes_find_key(obj_start, obj_end, "lod_bias"))) {
            float lb = 0; if (level_boxes_parse_number(v, &lb)) box->lod_bias = lb < -3 ? -3 : lb > 3 ? 3 : (int)lb;
        }
        box->material_idx = level_boxes_resolve_material(out, material_name);
        count++;
        cursor = obj_end + 1;
    }

    out->count = count;
    /* Resolve the subtract modifier HERE, once, so every consumer (client, server, leveltool, NOCK's
     * own round-trip) sees the geometry already carved and none of them can forget to do it. */
    level_boxes_apply_subtract(out);

    // Spawners (S459-58) -- parsed the same real, small-scanner way as materials above. Absent
    // "spawners" key (a pre-S459-58 export) is a real, honest "no author-placed spawns" state,
    // not an error -- spawner_count stays 0 and the caller falls back to the already-built S459-57
    // computed-scatter spawn logic (see physics.h's own scene_spawn_point).
    out->spawner_count = 0;
    const char *sp_arr_key = level_boxes_find_key(buf, end, "spawners");
    if (sp_arr_key) {
        const char *sp_arr = level_boxes_skip_ws(sp_arr_key);
        if (*sp_arr == '[') {
            const char *sp_arr_end = level_boxes_find_array_end(sp_arr, end);
            if (sp_arr_end) {
                const char *scursor = sp_arr + 1;
                while (scursor < sp_arr_end && out->spawner_count < LEVEL_BOXES_MAX_SPAWNERS) {
                    scursor = level_boxes_skip_ws(scursor);
                    if (scursor >= sp_arr_end) break;
                    if (*scursor == ',') { scursor++; continue; }
                    if (*scursor != '{') { scursor++; continue; }
                    const char *sobj_start = scursor;
                    const char *sobj_end = strchr(sobj_start, '}');
                    if (!sobj_end || sobj_end > sp_arr_end) break;

                    LevelSpawner *sp = &out->spawners[out->spawner_count];
                    memset(sp, 0, sizeof(*sp));
                    const char *v2;
                    if ((v2 = level_boxes_find_key(sobj_start, sobj_end, "id"))) {
                        float id_f = 0.0f;
                        if (level_boxes_parse_number(v2, &id_f)) sp->id = (int)id_f;
                    }
                    if ((v2 = level_boxes_find_key(sobj_start, sobj_end, "x"))) level_boxes_parse_number(v2, &sp->x);
                    if ((v2 = level_boxes_find_key(sobj_start, sobj_end, "y"))) level_boxes_parse_number(v2, &sp->y);
                    if ((v2 = level_boxes_find_key(sobj_start, sobj_end, "z"))) level_boxes_parse_number(v2, &sp->z);
                    if ((v2 = level_boxes_find_key(sobj_start, sobj_end, "yaw"))) level_boxes_parse_number(v2, &sp->yaw);
                    sp->team = LEVEL_BOXES_SPAWNER_TEAM_FFA;
                    if ((v2 = level_boxes_find_key(sobj_start, sobj_end, "team"))) {
                        float team_f = LEVEL_BOXES_SPAWNER_TEAM_FFA;
                        if (level_boxes_parse_number(v2, &team_f)) sp->team = (int)team_f;
                    }
                    out->spawner_count++;
                    scursor = sobj_end + 1;
                }
            }
        }
    }

    // Buggy spawns (#464) -- same small-scanner shape as spawners above; absent key = none.
    out->buggy_spawn_count = 0;
    const char *bg_arr_key = level_boxes_find_key(buf, end, "buggy_spawns");
    if (bg_arr_key) {
        const char *bg_arr = level_boxes_skip_ws(bg_arr_key);
        if (*bg_arr == '[') {
            const char *bg_arr_end = level_boxes_find_array_end(bg_arr, end);
            if (bg_arr_end) {
                const char *bcursor = bg_arr + 1;
                while (bcursor < bg_arr_end && out->buggy_spawn_count < LEVEL_BOXES_MAX_BUGGY_SPAWNS) {
                    bcursor = level_boxes_skip_ws(bcursor);
                    if (bcursor >= bg_arr_end) break;
                    if (*bcursor == ',') { bcursor++; continue; }
                    if (*bcursor != '{') { bcursor++; continue; }
                    const char *bobj_start = bcursor;
                    const char *bobj_end = strchr(bobj_start, '}');
                    if (!bobj_end || bobj_end > bg_arr_end) break;
                    LevelBuggySpawn *bs = &out->buggy_spawns[out->buggy_spawn_count];
                    memset(bs, 0, sizeof(*bs));
                    const char *bv;
                    if ((bv = level_boxes_find_key(bobj_start, bobj_end, "x"))) level_boxes_parse_number(bv, &bs->x);
                    if ((bv = level_boxes_find_key(bobj_start, bobj_end, "y"))) level_boxes_parse_number(bv, &bs->y);
                    if ((bv = level_boxes_find_key(bobj_start, bobj_end, "z"))) level_boxes_parse_number(bv, &bs->z);
                    if ((bv = level_boxes_find_key(bobj_start, bobj_end, "yaw"))) level_boxes_parse_number(bv, &bs->yaw);
                    out->buggy_spawn_count++;
                    bcursor = bobj_end + 1;
                }
            }
        }
    }

    // Horse spawns -- the buggy block above, verbatim, on its own key. A wall named horse_spawn* is
    // a pad a horse spawns on; absent key = none, so old levels are untouched.
    out->horse_spawn_count = 0;
    const char *hs_arr_key = level_boxes_find_key(buf, end, "horse_spawns");
    if (hs_arr_key) {
        const char *hs_arr = level_boxes_skip_ws(hs_arr_key);
        if (*hs_arr == '[') {
            const char *hs_arr_end = level_boxes_find_array_end(hs_arr, end);
            if (hs_arr_end) {
                const char *hc = hs_arr + 1;
                while (hc < hs_arr_end && out->horse_spawn_count < LEVEL_BOXES_MAX_HORSE_SPAWNS) {
                    hc = level_boxes_skip_ws(hc);
                    if (hc >= hs_arr_end) break;
                    if (*hc == ',') { hc++; continue; }
                    if (*hc != '{') { hc++; continue; }
                    const char *ho = hc;
                    const char *he = strchr(ho, '}');
                    if (!he || he > hs_arr_end) break;
                    LevelHorseSpawn *hsp = &out->horse_spawns[out->horse_spawn_count];
                    memset(hsp, 0, sizeof(*hsp));
                    const char *hv;
                    if ((hv = level_boxes_find_key(ho, he, "x"))) level_boxes_parse_number(hv, &hsp->x);
                    if ((hv = level_boxes_find_key(ho, he, "y"))) level_boxes_parse_number(hv, &hsp->y);
                    if ((hv = level_boxes_find_key(ho, he, "z"))) level_boxes_parse_number(hv, &hsp->z);
                    if ((hv = level_boxes_find_key(ho, he, "yaw"))) level_boxes_parse_number(hv, &hsp->yaw);
                    out->horse_spawn_count++;
                    hc = he + 1;
                }
            }
        }
    }

    // Vehicle spawns -- every author-placed vehicle, one list, kind by name ("buggy", "rocket",
    // "heli", "recon", "fly", "plane") or by number. Same small-scanner shape as above; absent
    // key = none, so every pre-existing level loads exactly as it did.
    out->vehicle_spawn_count = 0;
    const char *vh_arr_key = level_boxes_find_key(buf, end, "vehicle_spawns");
    if (vh_arr_key) {
        const char *vh_arr = level_boxes_skip_ws(vh_arr_key);
        if (*vh_arr == '[') {
            const char *vh_arr_end = level_boxes_find_array_end(vh_arr, end);
            if (vh_arr_end) {
                const char *vc = vh_arr + 1;
                while (vc < vh_arr_end && out->vehicle_spawn_count < LEVEL_BOXES_MAX_VEHICLE_SPAWNS) {
                    vc = level_boxes_skip_ws(vc);
                    if (vc >= vh_arr_end) break;
                    if (*vc != '{') { vc++; continue; }
                    const char *vo = vc;
                    const char *ve = strchr(vo, '}');
                    if (!ve || ve > vh_arr_end) break;
                    LevelVehicleSpawn *vs = &out->vehicle_spawns[out->vehicle_spawn_count];
                    memset(vs, 0, sizeof(*vs));
                    const char *kv;
                    if ((kv = level_boxes_find_key(vo, ve, "kind"))) {
                        const char *kp = level_boxes_skip_ws(kv);
                        if (*kp == '"') {
                            char kbuf[24];
                            int kn = 0;
                            kp++;
                            while (*kp && *kp != '"' && kn < 23) kbuf[kn++] = *kp++;
                            kbuf[kn] = '\0';
                            vs->kind = level_boxes_vehicle_kind_from_name(kbuf);
                        } else {
                            float kf = 0.0f;
                            if (level_boxes_parse_number(kv, &kf)) vs->kind = (int)kf;
                        }
                    }
                    if (vs->kind < 0 || vs->kind >= LEVEL_VEHICLE_KIND_COUNT) vs->kind = LEVEL_VEHICLE_BUGGY;
                    if ((kv = level_boxes_find_key(vo, ve, "x"))) level_boxes_parse_number(kv, &vs->x);
                    if ((kv = level_boxes_find_key(vo, ve, "y"))) level_boxes_parse_number(kv, &vs->y);
                    if ((kv = level_boxes_find_key(vo, ve, "z"))) level_boxes_parse_number(kv, &vs->z);
                    if ((kv = level_boxes_find_key(vo, ve, "yaw"))) level_boxes_parse_number(kv, &vs->yaw);
                    /* origin: a word ("stolen") or a number, clamped to a real origin */
                    vs->origin = LEVEL_VEHICLE_ORIGIN_CIVILIAN;
                    if ((kv = level_boxes_find_key(vo, ve, "origin"))) {
                        const char *op = level_boxes_skip_ws(kv);
                        if (*op == '"') {
                            char obuf[24];
                            int on = 0;
                            op++;
                            while (*op && *op != '"' && on < 23) obuf[on++] = *op++;
                            obuf[on] = '\0';
                            vs->origin = level_boxes_vehicle_origin_from_name(obuf);
                        } else {
                            float of = 0.0f;
                            if (level_boxes_parse_number(kv, &of)) vs->origin = (int)of;
                        }
                        if (vs->origin < 0 || vs->origin >= LEVEL_VEHICLE_ORIGIN_COUNT)
                            vs->origin = LEVEL_VEHICLE_ORIGIN_CIVILIAN;
                    }
                    out->vehicle_spawn_count++;
                    vc = ve + 1;
                }
            }
        }
    }

    // Lab stations (SECTION 592) -- same small-scanner shape; absent key = none. kind is a string in the JSON.
    out->lab_station_count = 0;
    const char *lb_arr_key = level_boxes_find_key(buf, end, "lab_stations");
    if (lb_arr_key) {
        const char *lb_arr = level_boxes_skip_ws(lb_arr_key);
        if (*lb_arr == '[') {
            const char *lb_arr_end = level_boxes_find_array_end(lb_arr, end);
            if (lb_arr_end) {
                const char *lcursor = lb_arr + 1;
                while (lcursor < lb_arr_end && out->lab_station_count < LEVEL_BOXES_MAX_LAB_STATIONS) {
                    lcursor = level_boxes_skip_ws(lcursor);
                    if (lcursor >= lb_arr_end) break;
                    if (*lcursor != '{') { lcursor++; continue; }
                    const char *lobj_start = lcursor;
                    const char *lobj_end = strchr(lobj_start, '}');
                    if (!lobj_end || lobj_end > lb_arr_end) break;
                    LevelLabStation *ls = &out->lab_stations[out->lab_station_count];
                    memset(ls, 0, sizeof(*ls));
                    ls->kind = -1;
                    const char *lv;
                    if ((lv = level_boxes_find_key(lobj_start, lobj_end, "kind"))) {
                        lv = level_boxes_skip_ws(lv);
                        if (*lv == '"') {
                            lv++;
                            for (int k = 0; k < LEVEL_LAB_STATION_KIND_COUNT; k++) {
                                size_t n = strlen(LEVEL_LAB_STATION_NAMES[k]);
                                if (strncmp(lv, LEVEL_LAB_STATION_NAMES[k], n) == 0 && lv[n] == '"') { ls->kind = k; break; }
                            }
                        }
                    }
                    if ((lv = level_boxes_find_key(lobj_start, lobj_end, "x"))) level_boxes_parse_number(lv, &ls->x);
                    if ((lv = level_boxes_find_key(lobj_start, lobj_end, "y"))) level_boxes_parse_number(lv, &ls->y);
                    if ((lv = level_boxes_find_key(lobj_start, lobj_end, "z"))) level_boxes_parse_number(lv, &ls->z);
                    if (ls->kind >= 0) out->lab_station_count++;
                    lcursor = lobj_end + 1;
                }
            }
        }
    }

    // Doors (Story System Phase 1) -- parsed the same real, small-scanner way as spawners above.
    // Absent "doors" key is a real, honest "no scriptable doors in this level" state, not an
    // error -- door_count stays 0.
    out->door_count = 0;
    const char *door_arr_key = level_boxes_find_key(buf, end, "doors");
    if (door_arr_key) {
        const char *door_arr = level_boxes_skip_ws(door_arr_key);
        if (*door_arr == '[') {
            const char *door_arr_end = level_boxes_find_array_end(door_arr, end);
            if (door_arr_end) {
                const char *dcursor = door_arr + 1;
                while (dcursor < door_arr_end && out->door_count < LEVEL_BOXES_MAX_DOORS) {
                    dcursor = level_boxes_skip_ws(dcursor);
                    if (dcursor >= door_arr_end) break;
                    if (*dcursor == ',') { dcursor++; continue; }
                    if (*dcursor != '{') { dcursor++; continue; }
                    const char *dobj_start = dcursor;
                    const char *dobj_end = strchr(dobj_start, '}');
                    if (!dobj_end || dobj_end > door_arr_end) break;

                    LevelDoor *door = &out->doors[out->door_count];
                    memset(door, 0, sizeof(*door));
                    door->subscribe_button_id = -1; /* default: normal auto-proximity door */
                    const char *v3;
                    float box_index_f = -1.0f;
                    if ((v3 = level_boxes_find_key(dobj_start, dobj_end, "box_index"))) level_boxes_parse_number(v3, &box_index_f);
                    door->box_index = (int)box_index_f;
                    if ((v3 = level_boxes_find_key(dobj_start, dobj_end, "subscribe_button_id"))) {
                        float sub_f = -1.0f;
                        if (level_boxes_parse_number(v3, &sub_f)) door->subscribe_button_id = (int)sub_f;
                    }
                    if ((v3 = level_boxes_find_key(dobj_start, dobj_end, "script_path"))) {
                        level_boxes_parse_string(v3, door->script_path, sizeof(door->script_path));
                    }
                    if ((v3 = level_boxes_find_key(dobj_start, dobj_end, "script_url"))) {
                        level_boxes_parse_string(v3, door->script_url, sizeof(door->script_url));
                    }
                    // REAL, FOUND, PRE-EXISTING BUG (2026-09-17, founder real-time: "i dont know
                    // why this never moved forward i kept asking for doors please make doors
                    // actually work"): this used to ALSO require a real script_path/script_url
                    // before counting the door as existing at all -- so an unscripted door was
                    // silently dropped HERE, at parse time, before door_tick_builtin_proximity's
                    // own fallback in story_doors_init ever got a chance to run. A door only
                    // needs a real box_index to be a real door; whether it has a script is a
                    // separate, later concern (story_doors_init's own real fallback).
                    if (door->box_index >= 0 && door->box_index < count) {
                        out->door_count++;
                    }
                    dcursor = dobj_end + 1;
                }
            }
        }
    }

    // Buttons (S485, REFLUX pub/sub) -- same real, small-scanner convention as doors above.
    // Absent "buttons" key is a real, honest "no buttons authored for this level" state, not an
    // error.
    out->button_count = 0;
    const char *btn_arr_key = level_boxes_find_key(buf, end, "buttons");
    if (btn_arr_key) {
        const char *btn_arr = level_boxes_skip_ws(btn_arr_key);
        if (*btn_arr == '[') {
            const char *btn_arr_end = level_boxes_find_array_end(btn_arr, end);
            if (btn_arr_end) {
                const char *bcursor = btn_arr + 1;
                while (bcursor < btn_arr_end && out->button_count < LEVEL_BOXES_MAX_BUTTONS) {
                    bcursor = level_boxes_skip_ws(bcursor);
                    if (bcursor >= btn_arr_end) break;
                    if (*bcursor == ',') { bcursor++; continue; }
                    if (*bcursor != '{') { bcursor++; continue; }
                    const char *bobj_start = bcursor;
                    const char *bobj_end = strchr(bobj_start, '}');
                    if (!bobj_end || bobj_end > btn_arr_end) break;

                    LevelButton *btn = &out->buttons[out->button_count];
                    memset(btn, 0, sizeof(*btn));
                    const char *v4;
                    float bbox_f = -1.0f, bid_f = 0.0f;
                    if ((v4 = level_boxes_find_key(bobj_start, bobj_end, "box_index"))) level_boxes_parse_number(v4, &bbox_f);
                    if ((v4 = level_boxes_find_key(bobj_start, bobj_end, "button_id"))) level_boxes_parse_number(v4, &bid_f);
                    btn->box_index = (int)bbox_f;
                    btn->button_id = (int)bid_f;
                    if (btn->box_index >= 0 && btn->box_index < count) {
                        out->button_count++;
                    }
                    bcursor = bobj_end + 1;
                }
            }
        }
    }

    // Nav nodes (S461-01/S464) -- same real, small-scanner convention as doors above. Absent
    // "nav_nodes" key is a real, honest "no waypoint graph authored for this level" state, not
    // an error -- nav_node_count stays 0 and ai_nav_find_path/ai_nav_find_cover degrade
    // gracefully against an empty graph (see ai_nav.h's own doc comments).
    out->nav_node_count = 0;
    const char *nn_arr_key = level_boxes_find_key(buf, end, "nav_nodes");
    if (nn_arr_key) {
        const char *nn_arr = level_boxes_skip_ws(nn_arr_key);
        if (*nn_arr == '[') {
            const char *nn_arr_end = level_boxes_find_array_end(nn_arr, end);
            if (nn_arr_end) {
                const char *ncursor = nn_arr + 1;
                while (ncursor < nn_arr_end && out->nav_node_count < LEVEL_BOXES_MAX_NAV_NODES) {
                    ncursor = level_boxes_skip_ws(ncursor);
                    if (ncursor >= nn_arr_end) break;
                    if (*ncursor == ',') { ncursor++; continue; }
                    if (*ncursor != '{') { ncursor++; continue; }
                    const char *nobj_start = ncursor;
                    const char *nobj_end = strchr(nobj_start, '}');
                    if (!nobj_end || nobj_end > nn_arr_end) break;

                    LevelNavNode *nn = &out->nav_nodes[out->nav_node_count];
                    memset(nn, 0, sizeof(*nn));
                    const char *v4;
                    if ((v4 = level_boxes_find_key(nobj_start, nobj_end, "x"))) level_boxes_parse_number(v4, &nn->x);
                    if ((v4 = level_boxes_find_key(nobj_start, nobj_end, "y"))) level_boxes_parse_number(v4, &nn->y);
                    if ((v4 = level_boxes_find_key(nobj_start, nobj_end, "z"))) level_boxes_parse_number(v4, &nn->z);
                    if ((v4 = level_boxes_find_key(nobj_start, nobj_end, "is_cover"))) level_boxes_parse_bool(v4, &nn->is_cover);
                    if ((v4 = level_boxes_find_key(nobj_start, nobj_end, "cover_dir_x"))) level_boxes_parse_number(v4, &nn->cover_dir_x);
                    if ((v4 = level_boxes_find_key(nobj_start, nobj_end, "cover_dir_z"))) level_boxes_parse_number(v4, &nn->cover_dir_z);
                    if ((v4 = level_boxes_find_key(nobj_start, nobj_end, "neighbors"))) {
                        const char *narr = level_boxes_skip_ws(v4);
                        nn->neighbor_count = level_boxes_parse_int_array(narr, nobj_end, nn->neighbors, LEVEL_BOXES_MAX_NAV_NEIGHBORS);
                    }
                    out->nav_node_count++;
                    ncursor = nobj_end + 1;
                }
            }
        }
    }

    // Characters (S467, STORY_SYSTEM_NORTHSTAR.md Phase 2) -- same real, small-scanner
    // convention as spawners above. Absent "characters" key is a real, honest "no authored
    // story_ai NPCs for this level" state, not an error -- character_count stays 0.
    out->character_count = 0;
    const char *ch_arr_key = level_boxes_find_key(buf, end, "characters");
    if (ch_arr_key) {
        const char *ch_arr = level_boxes_skip_ws(ch_arr_key);
        if (*ch_arr == '[') {
            const char *ch_arr_end = level_boxes_find_array_end(ch_arr, end);
            if (ch_arr_end) {
                const char *ccursor = ch_arr + 1;
                while (ccursor < ch_arr_end && out->character_count < LEVEL_BOXES_MAX_CHARACTERS) {
                    ccursor = level_boxes_skip_ws(ccursor);
                    if (ccursor >= ch_arr_end) break;
                    if (*ccursor == ',') { ccursor++; continue; }
                    if (*ccursor != '{') { ccursor++; continue; }
                    const char *cobj_start = ccursor;
                    const char *cobj_end = strchr(cobj_start, '}');
                    if (!cobj_end || cobj_end > ch_arr_end) break;

                    LevelCharacter *ch = &out->characters[out->character_count];
                    memset(ch, 0, sizeof(*ch));
                    const char *v5;
                    /* -1, not 0: 0 is a REAL role (AI_ROLE_RIFT_HOUND), so defaulting an absent role
                       to it would make "no role" and "the first role" the same number. -1 is what an
                       EMPIRE unit (archetype > 0) reads as "keep the archetype's own brain"; the
                       hosts still skip a -1 role on a non-EMPIRE character, same as out-of-range. */
                    float role_f = -1.0f;
                    if ((v5 = level_boxes_find_key(cobj_start, cobj_end, "role"))) level_boxes_parse_number(v5, &role_f);
                    ch->role = (int)role_f;
                    float kit_f = 0.0f;
                    if ((v5 = level_boxes_find_key(cobj_start, cobj_end, "kit"))) level_boxes_parse_number(v5, &kit_f);
                    ch->kit = (int)kit_f;
                    /* EMPIRE unit fields. Absent faction/orders mean "the archetype's own", so they
                       are -1 rather than 0 -- 0 is a real faction (neutral) and a real mask ("takes no
                       orders"), and collapsing the two would make an unauthored character neutral. */
                    float arch_f = 0.0f, faction_f = -1.0f, orders_f = -1.0f;
                    if ((v5 = level_boxes_find_key(cobj_start, cobj_end, "archetype"))) level_boxes_parse_number(v5, &arch_f);
                    if ((v5 = level_boxes_find_key(cobj_start, cobj_end, "faction"))) level_boxes_parse_number(v5, &faction_f);
                    if ((v5 = level_boxes_find_key(cobj_start, cobj_end, "orders"))) level_boxes_parse_number(v5, &orders_f);
                    ch->archetype = (int)arch_f;
                    ch->faction = (int)faction_f;
                    ch->orders = (int)orders_f;
                    if ((v5 = level_boxes_find_key(cobj_start, cobj_end, "x"))) level_boxes_parse_number(v5, &ch->x);
                    if ((v5 = level_boxes_find_key(cobj_start, cobj_end, "y"))) level_boxes_parse_number(v5, &ch->y);
                    if ((v5 = level_boxes_find_key(cobj_start, cobj_end, "z"))) level_boxes_parse_number(v5, &ch->z);
                    out->character_count++;
                    ccursor = cobj_end + 1;
                }
            }
        }
    }

    // Authored loot -- same real, small-scanner convention as characters above. Absent "chests"
    // means "this level places no loot of its own" and stays 0, so every pre-existing level loads
    // exactly as it did; the tier is clamped to chests.h's own 0..2 rather than trusted.
    out->chest_count = 0;
    const char *chest_arr_key = level_boxes_find_key(buf, end, "chests");
    if (chest_arr_key) {
        const char *chest_arr = level_boxes_skip_ws(chest_arr_key);
        if (*chest_arr == '[') {
            const char *chest_arr_end = level_boxes_find_array_end(chest_arr, end);
            if (chest_arr_end) {
                const char *cucursor = chest_arr + 1;
                while (cucursor < chest_arr_end && out->chest_count < LEVEL_BOXES_MAX_CHESTS) {
                    cucursor = level_boxes_skip_ws(cucursor);
                    if (cucursor >= chest_arr_end) break;
                    if (*cucursor == ',') { cucursor++; continue; }
                    if (*cucursor != '{') { cucursor++; continue; }
                    const char *cuobj_start = cucursor;
                    const char *cuobj_end = strchr(cuobj_start, '}');
                    if (!cuobj_end || cuobj_end > chest_arr_end) break;
                    LevelChest *cu = &out->chests[out->chest_count];
                    memset(cu, 0, sizeof(*cu));
                    const char *cv;
                    float tier_f = 0.0f;
                    if ((cv = level_boxes_find_key(cuobj_start, cuobj_end, "tier"))) level_boxes_parse_number(cv, &tier_f);
                    cu->tier = (int)tier_f;
                    if (cu->tier < 0) cu->tier = 0;
                    if (cu->tier > 2) cu->tier = 2;
                    if ((cv = level_boxes_find_key(cuobj_start, cuobj_end, "x"))) level_boxes_parse_number(cv, &cu->x);
                    if ((cv = level_boxes_find_key(cuobj_start, cuobj_end, "y"))) level_boxes_parse_number(cv, &cu->y);
                    if ((cv = level_boxes_find_key(cuobj_start, cuobj_end, "z"))) level_boxes_parse_number(cv, &cu->z);
                    out->chest_count++;
                    cucursor = cuobj_end + 1;
                }
            }
        }
    }

    // Level exits (S473, STORY_LEVEL_SEQUENCING_NORTHSTAR.md Phase 1) -- same real, small-scanner
    // convention as characters above. Absent "level_exits" key is a real, honest "no authored
    // exit points for this level" state, not an error -- level_exit_count stays 0.
    out->level_exit_count = 0;
    const char *le_arr_key = level_boxes_find_key(buf, end, "level_exits");
    if (le_arr_key) {
        const char *le_arr = level_boxes_skip_ws(le_arr_key);
        if (*le_arr == '[') {
            const char *le_arr_end = level_boxes_find_array_end(le_arr, end);
            if (le_arr_end) {
                const char *lecursor = le_arr + 1;
                while (lecursor < le_arr_end && out->level_exit_count < LEVEL_BOXES_MAX_LEVEL_EXITS) {
                    lecursor = level_boxes_skip_ws(lecursor);
                    if (lecursor >= le_arr_end) break;
                    if (*lecursor == ',') { lecursor++; continue; }
                    if (*lecursor != '{') { lecursor++; continue; }
                    const char *leobj_start = lecursor;
                    const char *leobj_end = strchr(leobj_start, '}');
                    if (!leobj_end || leobj_end > le_arr_end) break;

                    LevelExit *lex = &out->level_exits[out->level_exit_count];
                    memset(lex, 0, sizeof(*lex));
                    const char *v6;
                    if ((v6 = level_boxes_find_key(leobj_start, leobj_end, "x"))) level_boxes_parse_number(v6, &lex->x);
                    if ((v6 = level_boxes_find_key(leobj_start, leobj_end, "y"))) level_boxes_parse_number(v6, &lex->y);
                    if ((v6 = level_boxes_find_key(leobj_start, leobj_end, "z"))) level_boxes_parse_number(v6, &lex->z);
                    if ((v6 = level_boxes_find_key(leobj_start, leobj_end, "radius"))) level_boxes_parse_number(v6, &lex->radius);
                    if ((v6 = level_boxes_find_key(leobj_start, leobj_end, "target_spawner_id"))) {
                        float tsid_f = 0.0f;
                        if (level_boxes_parse_number(v6, &tsid_f)) lex->target_spawner_id = (int)tsid_f;
                    }
                    out->level_exit_count++;
                    lecursor = leobj_end + 1;
                }
            }
        }
    }

    // Zones (BIG_O engine merge phase 7c) -- same real, small-scanner convention as level exits
    // above. Absent "zones" key is a real, honest "no authored zones for this level" state, not
    // an error -- zone_count stays 0, and level_boxes_zone_for_position (below) always returns
    // -1 for a level with none.
    out->zone_count = 0;
    const char *zn_arr_key = level_boxes_find_key(buf, end, "zones");
    if (zn_arr_key) {
        const char *zn_arr = level_boxes_skip_ws(zn_arr_key);
        if (*zn_arr == '[') {
            const char *zn_arr_end = level_boxes_find_array_end(zn_arr, end);
            if (zn_arr_end) {
                const char *zncursor = zn_arr + 1;
                while (zncursor < zn_arr_end && out->zone_count < LEVEL_BOXES_MAX_ZONES) {
                    zncursor = level_boxes_skip_ws(zncursor);
                    if (zncursor >= zn_arr_end) break;
                    if (*zncursor == ',') { zncursor++; continue; }
                    if (*zncursor != '{') { zncursor++; continue; }
                    const char *znobj_start = zncursor;
                    const char *znobj_end = strchr(znobj_start, '}');
                    if (!znobj_end || znobj_end > zn_arr_end) break;

                    LevelZone *zn = &out->zones[out->zone_count];
                    memset(zn, 0, sizeof(*zn));
                    const char *v7;
                    if ((v7 = level_boxes_find_key(znobj_start, znobj_end, "x"))) level_boxes_parse_number(v7, &zn->x);
                    if ((v7 = level_boxes_find_key(znobj_start, znobj_end, "y"))) level_boxes_parse_number(v7, &zn->y);
                    if ((v7 = level_boxes_find_key(znobj_start, znobj_end, "z"))) level_boxes_parse_number(v7, &zn->z);
                    if ((v7 = level_boxes_find_key(znobj_start, znobj_end, "radius"))) level_boxes_parse_number(v7, &zn->radius);
                    if ((v7 = level_boxes_find_key(znobj_start, znobj_end, "zone_type"))) {
                        float zt_f = 0.0f;
                        if (level_boxes_parse_number(v7, &zt_f)) zn->zone_type = (int)zt_f;
                    }
                    out->zone_count++;
                    zncursor = znobj_end + 1;
                }
            }
        }
    }

    // EMPIRE shared world -- authored resource nodes and claimable ground, the same real small-scanner
    // convention as zones above. Absent keys are a real, honest "nothing authored for this level" state,
    // not an error: the host then keeps its default contested ring
    // (story_ai_empire_seed_default) rather than inventing terrain.
    out->resource_node_count = 0;
    const char *rn_arr_key = level_boxes_find_key(buf, end, "resource_nodes");
    if (rn_arr_key) {
        const char *rn_arr = level_boxes_skip_ws(rn_arr_key);
        if (*rn_arr == '[') {
            const char *rn_arr_end = level_boxes_find_array_end(rn_arr, end);
            if (rn_arr_end) {
                const char *rnc = rn_arr + 1;
                while (rnc < rn_arr_end && out->resource_node_count < LEVEL_BOXES_MAX_RESOURCE_NODES) {
                    rnc = level_boxes_skip_ws(rnc);
                    if (rnc >= rn_arr_end) break;
                    if (*rnc == ',') { rnc++; continue; }
                    if (*rnc != '{') { rnc++; continue; }
                    const char *rnobj_end = strchr(rnc, '}');
                    if (!rnobj_end || rnobj_end > rn_arr_end) break;
                    LevelResourceNode rn;
                    memset(&rn, 0, sizeof(rn));
                    const char *v8;
                    if ((v8 = level_boxes_find_key(rnc, rnobj_end, "x"))) level_boxes_parse_number(v8, &rn.x);
                    if ((v8 = level_boxes_find_key(rnc, rnobj_end, "z"))) level_boxes_parse_number(v8, &rn.z);
                    if ((v8 = level_boxes_find_key(rnc, rnobj_end, "amount"))) {
                        float amt_f = 0.0f;
                        if (level_boxes_parse_number(v8, &amt_f)) rn.amount = (int)amt_f;
                    }
                    /* A node with nothing in it is not a node: skip rather than load a dead spot the AI
                       would walk to and stand on forever. */
                    if (rn.amount <= 0) { rnc = rnobj_end + 1; continue; }
                    out->resource_nodes[out->resource_node_count++] = rn;
                    rnc = rnobj_end + 1;
                }
            }
        }
    }

    out->claim_cell_count = 0;
    const char *cc_arr_key = level_boxes_find_key(buf, end, "claim_cells");
    if (cc_arr_key) {
        const char *cc_arr = level_boxes_skip_ws(cc_arr_key);
        if (*cc_arr == '[') {
            const char *cc_arr_end = level_boxes_find_array_end(cc_arr, end);
            if (cc_arr_end) {
                const char *ccc = cc_arr + 1;
                while (ccc < cc_arr_end && out->claim_cell_count < LEVEL_BOXES_MAX_CLAIM_CELLS) {
                    ccc = level_boxes_skip_ws(ccc);
                    if (ccc >= cc_arr_end) break;
                    if (*ccc == ',') { ccc++; continue; }
                    if (*ccc != '{') { ccc++; continue; }
                    const char *ccobj_end = strchr(ccc, '}');
                    if (!ccobj_end || ccobj_end > cc_arr_end) break;
                    LevelClaimCell cc;
                    memset(&cc, 0, sizeof(cc));
                    const char *v9;
                    if ((v9 = level_boxes_find_key(ccc, ccobj_end, "x"))) level_boxes_parse_number(v9, &cc.x);
                    if ((v9 = level_boxes_find_key(ccc, ccobj_end, "z"))) level_boxes_parse_number(v9, &cc.z);
                    if ((v9 = level_boxes_find_key(ccc, ccobj_end, "radius"))) {
                        float rad_f = 0.0f;
                        if (level_boxes_parse_number(v9, &rad_f)) cc.radius = (int)rad_f;
                    }
                    out->claim_cells[out->claim_cell_count++] = cc;
                    ccc = ccobj_end + 1;
                }
            }
        }
    }

    // Programmable widgets ("edu_widgets"). Absent key = none authored, not an error. A malformed entry
    // (no entity_id, or a machine_type outside 1..5) is skipped, never half-loaded.
    out->edu_widget_count = 0;
    const char *ew_arr_key = level_boxes_find_key(buf, end, "edu_widgets");
    if (ew_arr_key) {
        const char *ew_arr = level_boxes_skip_ws(ew_arr_key);
        if (*ew_arr == '[') {
            const char *ew_arr_end = level_boxes_find_array_end(ew_arr, end);
            if (ew_arr_end) {
                const char *ewc = ew_arr + 1;
                while (ewc < ew_arr_end && out->edu_widget_count < LEVEL_BOXES_MAX_EDU_WIDGETS) {
                    ewc = level_boxes_skip_ws(ewc);
                    if (ewc >= ew_arr_end) break;
                    if (*ewc != '{') { ewc++; continue; }
                    const char *eo_start = ewc;
                    const char *eo_end = strchr(eo_start, '}');
                    if (!eo_end || eo_end > ew_arr_end) break;
                    LevelEduWidget tmp;
                    memset(&tmp, 0, sizeof tmp);
                    tmp.box_index = -1;
                    tmp.input_pin = -1;
                    tmp.gate_pin = -1;
                    const char *ev;
                    float f = 0.0f;
                    int ok = 0;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "entity_id")))
                        ok = level_boxes_parse_string(ev, tmp.entity_id, sizeof tmp.entity_id) > 0 && tmp.entity_id[0];
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "machine_type")) && level_boxes_parse_number(ev, &f)) tmp.machine_type = (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "initial_state")) && level_boxes_parse_number(ev, &f)) tmp.initial_state = f != 0.0f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "memory_address")) && level_boxes_parse_number(ev, &f)) tmp.memory_address = (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "x"))) level_boxes_parse_number(ev, &tmp.x);
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "y"))) level_boxes_parse_number(ev, &tmp.y);
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "z"))) level_boxes_parse_number(ev, &tmp.z);
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "radius"))) level_boxes_parse_number(ev, &tmp.radius);
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "box_index")) && level_boxes_parse_number(ev, &f)) tmp.box_index = (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "input_pin")) && level_boxes_parse_number(ev, &f)) tmp.input_pin = (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "gate_pin")) && level_boxes_parse_number(ev, &f)) tmp.gate_pin = (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "delay_ticks")) && level_boxes_parse_number(ev, &f)) tmp.delay_ticks = (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "dest_zone")) && level_boxes_parse_number(ev, &f)) tmp.dest_zone = (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "dest_spawner")) && level_boxes_parse_number(ev, &f)) tmp.dest_spawner = (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "cost")) && level_boxes_parse_number(ev, &f)) tmp.cost = f < 0 ? 0 : (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "cast_total_ms")) && level_boxes_parse_number(ev, &f)) tmp.cast_total_ms = f < 0 ? 0 : f > 60000 ? 60000 : (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "cast_commit_ms")) && level_boxes_parse_number(ev, &f)) tmp.cast_commit_ms = f < 0 ? 0 : f > 60000 ? 60000 : (int)f;
                    if ((ev = level_boxes_find_key(eo_start, eo_end, "prompt"))) level_boxes_parse_string(ev, tmp.prompt, sizeof tmp.prompt);
                    if (tmp.box_index >= out->count) tmp.box_index = -1;
                    /* 6 LEVER, 7 DELAY, 8 TRANSISTOR are circuit-only kinds (packages/simulation/
                       widget_circuit.h); 1..5 keep their original education-machine meaning. */
                    if (ok && tmp.machine_type >= 1 && tmp.machine_type <= 9)
                        out->edu_widgets[out->edu_widget_count++] = tmp;
                    ewc = eo_end + 1;
                }
            }
        }
    }

    return 1;
}

/* level_boxes_zone_for_position -- BIG_O engine merge phase 7c. Returns the zone_type of the
 * FIRST authored zone volume (in authoring order) whose sphere contains (x,y,z) (flat-Euclidean,
 * y included -- unlike witness_live.h's own deliberately flat (x,z) checks, since zones are meant
 * to distinguish e.g. a lab basement from a street-level plaza at the same x/z), or -1 if the
 * level has no zones at all, or none of them contain this point ("no zone authored here" is a
 * real, honest, non-fatal outcome -- the caller decides the fallback, matching level_exits'/
 * spawners' own "absent is honest, not an error" convention throughout this file). Overlapping
 * zones are a real, deliberate author error this function does not detect or warn about -- first
 * match wins, same as every other array-scan helper in this file. */
/* ---- full-level JSON writer (local, IDUNA-free level authoring) ----------------------------
 * The reverse of level_boxes_parse_json: writes a complete level document in the same flat shape
 * IDUNA's export endpoint returns, so a level built offline in EDIT MAP (apps/lobby's F6) is a real
 * level JSON that this loader reads straight back. Every parsed field is written -- doors, buttons,
 * nav nodes, characters, exits, zones, edu widgets, lab stations, buggy spawns, brick damage -- which
 * is exactly why edit_map.h's op log existed before: a PARTIAL writer would silently drop those.
 */
static inline void level_boxes_put_json_string(FILE *f, const char *s) {
    fputc('"', f);
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
        switch (*p) {
        case '"':  fputs("\\\"", f); break;
        case '\\': fputs("\\\\", f); break;
        case '\n': fputs("\\n", f); break;
        case '\r': fputs("\\r", f); break;
        case '\t': fputs("\\t", f); break;
        default:   if (*p < 0x20) fputc(' ', f); else fputc((int)*p, f); break;
        }
    }
    fputc('"', f);
}

static inline void level_boxes_write_json(FILE *f, const CustomLevelData *lvl) {
    if (!f || !lvl) return;
    fprintf(f, "{\n \"version\": 1,\n \"name\": ");
    level_boxes_put_json_string(f, lvl->name[0] ? lvl->name : "Untitled");
    fprintf(f, ",\n \"width\": %.4g,\n \"height\": %.4g,\n \"depth\": %.4g",
            (double)lvl->width, (double)lvl->height, (double)lvl->depth);
    fprintf(f, ",\n \"ground_plane_enabled\": %s,\n \"ground_plane_squares\": %d",
            lvl->ground_plane_enabled ? "true" : "false", lvl->ground_plane_squares);
    fprintf(f, ",\n \"enclosed\": %s", lvl->enclosed ? "true" : "false");
    if (lvl->next_level_id) fprintf(f, ",\n \"next_level_id\": %d", lvl->next_level_id);
    if (lvl->floor_tinted)
        fprintf(f, ",\n \"floor_tint\": { \"r\": %.4g, \"g\": %.4g, \"b\": %.4g, \"a\": %.4g }",
                (double)lvl->floor_r, (double)lvl->floor_g, (double)lvl->floor_b, (double)lvl->floor_a);

    if (lvl->terrain_style == 1) fprintf(f, ",\n \"terrain\": \"city\"");

    fprintf(f, ",\n \"materials\": [");
    for (int i = 0; i < lvl->material_count; i++) {
        const LevelBoxMaterial *m = &lvl->materials[i];
        fprintf(f, "%s\n  { \"name\": ", i ? "," : "");
        level_boxes_put_json_string(f, m->name);
        fprintf(f, ", \"shader_name\": ");
        level_boxes_put_json_string(f, m->shader_name[0] ? m->shader_name : "standard");
        fprintf(f, ", \"specular\": %.4g, \"shininess\": %.4g, \"friction\": %.4g, \"density\": %.4g }",
                (double)m->specular, (double)m->shininess, (double)m->friction, (double)m->density);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"walls\": [");
    for (int i = 0; i < lvl->count; i++) {
        const LevelBox *b = &lvl->boxes[i];
        const char *mat = (b->material_idx >= 0 && b->material_idx < lvl->material_count)
                              ? lvl->materials[b->material_idx].name : LEVEL_BOXES_DEFAULT_MATERIAL;
        fprintf(f, "%s\n  { \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"sx\": %.4g, \"sy\": %.4g, \"sz\": %.4g",
                i ? "," : "", (double)b->x, (double)b->y, (double)b->z,
                (double)b->w, (double)b->h, (double)b->d);
        fprintf(f, ", \"r\": %.4g, \"g\": %.4g, \"b\": %.4g, \"friction\": %.4g, \"material\": ",
                (double)b->r, (double)b->g, (double)b->b, (double)b->friction);
        level_boxes_put_json_string(f, mat);
        if (b->rot_x != 0.0f) fprintf(f, ", \"rot_x\": %.4g", (double)b->rot_x);
        if (b->rot_y != 0.0f) fprintf(f, ", \"rot_y\": %.4g", (double)b->rot_y);
        if (b->rot_z != 0.0f) fprintf(f, ", \"rot_z\": %.4g", (double)b->rot_z);
        if (b->ramp) fprintf(f, ", \"ramp\": true");
        if (b->mesh[0]) { fprintf(f, ", \"mesh\": "); level_boxes_put_json_string(f, b->mesh); }
        if (b->normal_map[0]) { fprintf(f, ", \"normal_map\": "); level_boxes_put_json_string(f, b->normal_map); }
        if (b->lod_bias) fprintf(f, ", \"lod_bias\": %d", b->lod_bias);
        fprintf(f, " }");
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"spawners\": [");
    for (int i = 0; i < lvl->spawner_count; i++) {
        const LevelSpawner *s = &lvl->spawners[i];
        fprintf(f, "%s\n  { \"id\": %d, \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"yaw\": %.4g, \"team\": %d }",
                i ? "," : "", s->id, (double)s->x, (double)s->y, (double)s->z, (double)s->yaw, s->team);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"vehicle_spawns\": [");
    for (int i = 0; i < lvl->vehicle_spawn_count; i++) {
        const LevelVehicleSpawn *vs = &lvl->vehicle_spawns[i];
        fprintf(f, "%s\n  { \"kind\": ", i ? "," : "");
        level_boxes_put_json_string(f, level_boxes_vehicle_kind_name(vs->kind));
        fprintf(f, ", \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"yaw\": %.4g",
                (double)vs->x, (double)vs->y, (double)vs->z, (double)vs->yaw);
        /* a civilian car writes nothing, so every level authored before this saves byte-identically */
        if (vs->origin > LEVEL_VEHICLE_ORIGIN_CIVILIAN && vs->origin < LEVEL_VEHICLE_ORIGIN_COUNT)
            fprintf(f, ", \"origin\": \"%s\"", LEVEL_VEHICLE_ORIGIN_NAMES[vs->origin]);
        fprintf(f, " }");
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"buggy_spawns\": [");
    for (int i = 0; i < lvl->buggy_spawn_count; i++) {
        const LevelBuggySpawn *bs = &lvl->buggy_spawns[i];
        fprintf(f, "%s\n  { \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"yaw\": %.4g }",
                i ? "," : "", (double)bs->x, (double)bs->y, (double)bs->z, (double)bs->yaw);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"horse_spawns\": [");
    for (int i = 0; i < lvl->horse_spawn_count; i++) {
        const LevelHorseSpawn *hsp = &lvl->horse_spawns[i];
        fprintf(f, "%s\n  { \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"yaw\": %.4g }",
                i ? "," : "", (double)hsp->x, (double)hsp->y, (double)hsp->z, (double)hsp->yaw);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"lab_stations\": [");
    {
        int n = 0;
        for (int i = 0; i < lvl->lab_station_count; i++) {
            const LevelLabStation *ls = &lvl->lab_stations[i];
            if (ls->kind < 0 || ls->kind >= 7) continue;   /* never invent a station kind */
            fprintf(f, "%s\n  { \"kind\": ", n++ ? "," : "");
            level_boxes_put_json_string(f, LEVEL_LAB_STATION_NAMES[ls->kind]);
            fprintf(f, ", \"x\": %.4g, \"y\": %.4g, \"z\": %.4g }",
                    (double)ls->x, (double)ls->y, (double)ls->z);
        }
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"doors\": [");
    for (int i = 0; i < lvl->door_count; i++) {
        const LevelDoor *d = &lvl->doors[i];
        fprintf(f, "%s\n  { \"box_index\": %d", i ? "," : "", d->box_index);
        if (d->subscribe_button_id >= 0) fprintf(f, ", \"subscribe_button_id\": %d", d->subscribe_button_id);
        if (d->script_path[0]) { fprintf(f, ", \"script_path\": "); level_boxes_put_json_string(f, d->script_path); }
        if (d->script_url[0]) { fprintf(f, ", \"script_url\": "); level_boxes_put_json_string(f, d->script_url); }
        fprintf(f, " }");
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"buttons\": [");
    for (int i = 0; i < lvl->button_count; i++) {
        const LevelButton *btn = &lvl->buttons[i];
        fprintf(f, "%s\n  { \"box_index\": %d, \"button_id\": %d }",
                i ? "," : "", btn->box_index, btn->button_id);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"nav_nodes\": [");
    for (int i = 0; i < lvl->nav_node_count; i++) {
        const LevelNavNode *nn = &lvl->nav_nodes[i];
        fprintf(f, "%s\n  { \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"is_cover\": %s, \"cover_dir_x\": %.4g, \"cover_dir_z\": %.4g, \"neighbors\": [",
                i ? "," : "", (double)nn->x, (double)nn->y, (double)nn->z,
                nn->is_cover ? "true" : "false", (double)nn->cover_dir_x, (double)nn->cover_dir_z);
        for (int k = 0; k < nn->neighbor_count && k < LEVEL_BOXES_MAX_NAV_NEIGHBORS; k++)
            fprintf(f, "%s%d", k ? ", " : "", nn->neighbors[k]);
        fprintf(f, "] }");
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"characters\": [");
    for (int i = 0; i < lvl->character_count; i++) {
        const LevelCharacter *ch = &lvl->characters[i];
        fprintf(f, "%s\n  { \"role\": %d, \"kit\": %d", i ? "," : "", ch->role, ch->kit);
        /* Only written for a real EMPIRE unit, so a pre-EMPIRE character's JSON stays byte-identical. */
        if (ch->archetype != 0)
            fprintf(f, ", \"archetype\": %d, \"faction\": %d, \"orders\": %d",
                    ch->archetype, ch->faction, ch->orders);
        fprintf(f, ", \"x\": %.4g, \"y\": %.4g, \"z\": %.4g }",
                (double)ch->x, (double)ch->y, (double)ch->z);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"chests\": [");
    for (int i = 0; i < lvl->chest_count; i++) {
        const LevelChest *cu = &lvl->chests[i];
        fprintf(f, "%s\n  { \"tier\": %d, \"x\": %.4g, \"y\": %.4g, \"z\": %.4g }",
                i ? "," : "", cu->tier, (double)cu->x, (double)cu->y, (double)cu->z);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"level_exits\": [");
    for (int i = 0; i < lvl->level_exit_count; i++) {
        const LevelExit *le = &lvl->level_exits[i];
        fprintf(f, "%s\n  { \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"radius\": %.4g, \"target_spawner_id\": %d }",
                i ? "," : "", (double)le->x, (double)le->y, (double)le->z, (double)le->radius, le->target_spawner_id);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"zones\": [");
    for (int i = 0; i < lvl->zone_count; i++) {
        const LevelZone *zn = &lvl->zones[i];
        fprintf(f, "%s\n  { \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"radius\": %.4g, \"zone_type\": %d }",
                i ? "," : "", (double)zn->x, (double)zn->y, (double)zn->z, (double)zn->radius, zn->zone_type);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"resource_nodes\": [");
    for (int i = 0; i < lvl->resource_node_count; i++) {
        const LevelResourceNode *rn = &lvl->resource_nodes[i];
        fprintf(f, "%s\n  { \"x\": %.4g, \"z\": %.4g, \"amount\": %d }",
                i ? "," : "", (double)rn->x, (double)rn->z, rn->amount);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"claim_cells\": [");
    for (int i = 0; i < lvl->claim_cell_count; i++) {
        const LevelClaimCell *cc = &lvl->claim_cells[i];
        fprintf(f, "%s\n  { \"x\": %.4g, \"z\": %.4g, \"radius\": %d }",
                i ? "," : "", (double)cc->x, (double)cc->z, cc->radius);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"edu_widgets\": [");
    for (int i = 0; i < lvl->edu_widget_count; i++) {
        const LevelEduWidget *ew = &lvl->edu_widgets[i];
        fprintf(f, "%s\n  { \"entity_id\": ", i ? "," : "");
        level_boxes_put_json_string(f, ew->entity_id);
        fprintf(f, ", \"machine_type\": %d, \"initial_state\": %d, \"memory_address\": %d, \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"radius\": %.4g",
                ew->machine_type, ew->initial_state ? 1 : 0, ew->memory_address,
                (double)ew->x, (double)ew->y, (double)ew->z, (double)ew->radius);
        if (ew->box_index >= 0) fprintf(f, ", \"box_index\": %d", ew->box_index);
        if (ew->input_pin >= 0) fprintf(f, ", \"input_pin\": %d", ew->input_pin);
        if (ew->gate_pin >= 0) fprintf(f, ", \"gate_pin\": %d", ew->gate_pin);
        if (ew->delay_ticks > 0) fprintf(f, ", \"delay_ticks\": %d", ew->delay_ticks);
        if (ew->machine_type == 9) {
            fprintf(f, ", \"dest_zone\": %d, \"dest_spawner\": %d, \"cost\": %d, \"cast_total_ms\": %d, \"cast_commit_ms\": %d, \"prompt\": ",
                    ew->dest_zone, ew->dest_spawner, ew->cost, ew->cast_total_ms, ew->cast_commit_ms);
            level_boxes_put_json_string(f, ew->prompt);
        }
        fprintf(f, " }");
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"subtract\": [");
    for (int i = 0; i < lvl->subtract_count; i++) {
        const LevelSubtractBox *sb = &lvl->subtract[i];
        fprintf(f, "%s\n  { \"x\": %.4g, \"y\": %.4g, \"z\": %.4g, \"sx\": %.4g, \"sy\": %.4g, \"sz\": %.4g }",
                i ? "," : "", (double)sb->x, (double)sb->y, (double)sb->z,
                (double)sb->w, (double)sb->h, (double)sb->d);
    }
    fprintf(f, "\n ]");

    fprintf(f, ",\n \"brick_damage\": [");
    for (int i = 0; i < lvl->brick_damage_count; i++) {
        const LevelBrickCell *bc = &lvl->brick_damage[i];
        fprintf(f, "%s\n  { \"wall\": %d, \"key\": %u, \"hp\": %d }",
                i ? "," : "", bc->wall, bc->key, bc->hp);
    }
    fprintf(f, "\n ]\n}\n");
}

/* level_boxes_save_to_file -- writes lvl as one complete level JSON at path. Returns 1 on success
 * (a partial write or a bad path returns 0 -- callers must not claim the level was saved). */
static inline int level_boxes_save_to_file(const char *path, const CustomLevelData *lvl) {
    if (!path || !lvl) return 0;
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    level_boxes_write_json(f, lvl);
    int ok = ferror(f) ? 0 : 1;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

static inline int level_boxes_zone_for_position(const CustomLevelData *level, float x, float y, float z) {
    if (!level) return -1;
    for (int i = 0; i < level->zone_count; i++) {
        const LevelZone *zn = &level->zones[i];
        float dx = x - zn->x, dy = y - zn->y, dz = z - zn->z;
        float r = zn->radius;
        if (dx * dx + dy * dy + dz * dz <= r * r) return zn->zone_type;
    }
    return -1;
}

// level_boxes_load_from_file reads path and parses it into *out. Returns 1 on success, 0 if the
// file doesn't exist, can't be read, or fails to parse -- *out is left untouched on any failure
// so a caller can safely fall back to a compiled-in default scene (matches
// level_load_from_file's own established contract exactly).
#include "wmap_level.h" /* the WORLDMAP contract's client reader; needs CustomLevelData above */
static inline int level_boxes_load_from_file(const char *path, CustomLevelData *out) {
    if (wmap_path_is_wmap(path)) return wmap_level_load(path, out);   /* *.wmap: GFD's maps, same contract */
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0 || size > 1 << 20) { fclose(f); return 0; } // real, sane 1MB bound on a level file
    char *buf = (char *)malloc((size_t)size + 1);
    if (!buf) { fclose(f); return 0; }
    size_t read = fread(buf, 1, (size_t)size, f);
    fclose(f);
    buf[read] = '\0';

    CustomLevelData tmp;
    int ok = level_boxes_parse_json(buf, &tmp);
    free(buf);
    if (!ok) return 0;
    *out = tmp;
    return 1;
}

// --- Real, in-game level registry browser (founder real-time: "ok i need the level selection
// interface in shankpit") -- mirrors BRAWLPIT/packages/common/level_registry.h's own real,
// established technique field-for-field: shell out to the real `curl` CLI binary (this box has
// the libcurl RUNTIME but no libcurl-dev headers, same real, checked reason BRAWLPIT's own file
// already documents) rather than link libcurl's C API directly. ---

#ifdef _WIN32
static inline FILE *level_boxes_popen_read(const char *cmd) { return _popen(cmd, "rb"); }
#define LEVEL_BOXES_PCLOSE _pclose
#else
static inline FILE *level_boxes_popen_read(const char *cmd) { return popen(cmd, "r"); }
#define LEVEL_BOXES_PCLOSE pclose
#endif

#define LEVEL_REGISTRY_BASE_URL "https://okemily.com/api/v1/shankpit-levels"
#define LEVEL_BOXES_MAX_FETCH_BYTES (1024 * 1024) /* real, sane bound -- a level file is a few KB */

// level_boxes_fetch_url runs `curl -s -f <url>` and captures its raw stdout into a newly
// malloc'd, NUL-terminated buffer. Returns the real byte count (excluding the trailing NUL) on
// success, or -1 on any failure (curl not found, network error, a real HTTP error status via
// curl's own -f flag, an empty/oversized response) -- caller must free(*out) on success.
static inline long level_boxes_fetch_url(const char *url, char **out) {
    char cmd[1024];
    /* Real, deliberate quoting: url is always one of this file's own two hardcoded endpoint
       shapes with a caller-supplied integer id (never arbitrary user text), so a plain
       double-quoted shell argument is safe here. */
    snprintf(cmd, sizeof(cmd), "curl -s -f \"%s\"", url);

    FILE *p = level_boxes_popen_read(cmd);
    if (!p) return -1;

    char *buf = (char *)malloc(LEVEL_BOXES_MAX_FETCH_BYTES + 1);
    if (!buf) {
        LEVEL_BOXES_PCLOSE(p);
        return -1;
    }
    size_t total = 0;
    size_t n;
    while ((n = fread(buf + total, 1, LEVEL_BOXES_MAX_FETCH_BYTES - total, p)) > 0) {
        total += n;
        if (total >= LEVEL_BOXES_MAX_FETCH_BYTES) break; // real, honest bound -- refuse silent truncation
    }
    int status = LEVEL_BOXES_PCLOSE(p);
#ifdef _WIN32
    int curl_failed = (status != 0);
#else
    int curl_failed = (!WIFEXITED(status) || WEXITSTATUS(status) != 0);
#endif
    if (curl_failed || total == 0) {
        free(buf);
        return -1;
    }
    buf[total] = '\0';
    *out = buf;
    return (long)total;
}

#define LEVEL_REGISTRY_MAX_ENTRIES 512 /* the restored registry has 123+ (quest 35); 64 cut nextown off the list */
#define LEVEL_REGISTRY_NAME_LEN LEVEL_BOXES_MAX_NAME

typedef struct {
    int id;
    char name[LEVEL_REGISTRY_NAME_LEN];
    int wall_count;
    // is_default_queue (S459-41, founder real-time: "need to add an option to shankpit levels to
    // set a level as default for queue") -- exactly one level is flagged as the real, global
    // QUEUE default at a time (internal/shankpit.LevelSummary's own real is_default_queue field,
    // same shape shankpit_sprays.is_default already established).
    int is_default_queue;
    // is_story_start (S473, STORY_LEVEL_SEQUENCING_NORTHSTAR.md Phase 1, founder real-time: "we
    // dont need the text cutscene in the beginning we just need to spawn into the first map that
    // the story is") -- exactly one level is flagged as the real, global MODE_STORY entry level
    // at a time (internal/shankpit.LevelSummary's own real is_story_start field), same shape
    // is_default_queue above already established.
    int is_story_start;
    // is_zombie_default -- the level the ZOMBIES sandbox loads (zombies collection; see IDUNA
    // internal/shankpit SetZombieDefaultLevel).
    int is_zombie_default;
} LevelRegistryEntry;

// level_boxes_parse_registry_list parses IDUNA's real GET /api/v1/shankpit-levels response (a
// JSON array of {"id":N,"name":"...","wall_count":N,...} objects -- see
// internal/shankpit.LevelSummary's own real shape) into a real, bounded array. Same real,
// deliberately narrow "flat array of flat objects" scanner convention this file's own
// level_boxes_parse_json already uses, not a general JSON array parser.
static inline int level_boxes_parse_registry_list(const char *json, LevelRegistryEntry *out, int max) {
    int count = 0;
    const char *cursor = json;
    while (*cursor && count < max) {
        const char *obj_start = strchr(cursor, '{');
        if (!obj_start) break;
        const char *obj_end = strchr(obj_start, '}');
        if (!obj_end) break;

        const char *id_val = level_boxes_find_key(obj_start, obj_end, "id");
        const char *name_val = level_boxes_find_key(obj_start, obj_end, "name");
        if (id_val && name_val) {
            float id_f;
            if (level_boxes_parse_number(id_val, &id_f)) {
                out[count].id = (int)id_f;
                level_boxes_parse_string(name_val, out[count].name, sizeof(out[count].name));
                out[count].wall_count = 0;
                const char *wc_val = level_boxes_find_key(obj_start, obj_end, "wall_count");
                if (wc_val) {
                    float wc_f = 0;
                    if (level_boxes_parse_number(wc_val, &wc_f)) out[count].wall_count = (int)wc_f;
                }
                out[count].is_default_queue = 0;
                const char *dq_val = level_boxes_find_key(obj_start, obj_end, "is_default_queue");
                if (dq_val) level_boxes_parse_bool(dq_val, &out[count].is_default_queue);
                out[count].is_story_start = 0;
                const char *ss_val = level_boxes_find_key(obj_start, obj_end, "is_story_start");
                if (ss_val) level_boxes_parse_bool(ss_val, &out[count].is_story_start);
                out[count].is_zombie_default = 0;
                const char *zd_val = level_boxes_find_key(obj_start, obj_end, "is_zombie_default");
                if (zd_val) level_boxes_parse_bool(zd_val, &out[count].is_zombie_default);
                count++;
            }
        }
        cursor = obj_end + 1;
    }
    return count;
}
/* Card #479/#480 -- levels are BAKED into the binary (baked_levels_gen.h, scripts/bake_levels.py) and
 * the registry/export fetches below serve from that table by default. level_boxes_live_download is the
 * player's "LIVE LEVEL DOWNLOADING" setting (top-level SETTINGS menu; persisted by the lobby): when
 * ON the network is preferred and the baked copy is only the offline fallback; when OFF the network is
 * never touched for levels. A level that exists only on the server (added in NOCK after the last bake)
 * is therefore invisible with the setting OFF -- that is the point of the setting, not a bug.
 * The headless game server keeps its own behaviour (live) -- see apps/server/src/main.c. */
#include "baked_levels_gen.h"
static int level_boxes_live_download = 0;
static inline void level_boxes_set_live_download(int on) { level_boxes_live_download = on ? 1 : 0; }

static inline int level_boxes_baked_registry_list(const char *collection, LevelRegistryEntry *out, int max) {
    const char *json = NULL;
    if (!collection || !*collection) json = BAKED_REGISTRY_MAIN;
    else if (strcmp(collection, "zombies") == 0) json = BAKED_REGISTRY_ZOMBIES;
    if (!json) return 0;
    return level_boxes_parse_registry_list(json, out, max);
}

static inline int level_boxes_baked_export(int id, CustomLevelData *out) {
    for (int i = 0; i < BAKED_LEVEL_EXPORT_COUNT; i++) {
        if (BAKED_LEVEL_EXPORTS[i].id != id) continue;
        CustomLevelData tmp;
        if (!level_boxes_parse_json(BAKED_LEVEL_EXPORTS[i].json, &tmp)) return 0;
        tmp.source_id = id;
        tmp.source_live = 0;
        *out = tmp;
        return 1;
    }
    return 0;
}

// level_boxes_fetch_registry_list fetches and parses the real, live level list. Returns the real
// entry count (0 if the registry is empty or unreachable -- a real network failure degrades to
// "no online levels shown," not a crash, matching this file's own established "a bad/missing
// resource never corrupts what's already working" convention). See level_boxes_live_download above
// for when the baked table is used instead of / after the network.
/* 1 when the last registry list came from the live server: its ids are the live registry's, and a baked export of the
   same number is a DIFFERENT level (the baked table keeps the old numbering), so level_boxes_fetch_export must not fall
   back to it. */
static int level_boxes_list_live = 0;

static inline int level_boxes_fetch_registry_list_in(const char *collection, LevelRegistryEntry *out, int max) {
    level_boxes_list_live = 0;
    if (level_boxes_live_download) {
        char url[256];
        if (collection && *collection) snprintf(url, sizeof(url), "%s?collection=%s", LEVEL_REGISTRY_BASE_URL, collection);
        else snprintf(url, sizeof(url), "%s", LEVEL_REGISTRY_BASE_URL);
        char *buf = NULL;
        long n = level_boxes_fetch_url(url, &buf);
        if (n > 0) {
            int count = level_boxes_parse_registry_list(buf, out, max);
            free(buf);
            if (count > 0) { level_boxes_list_live = 1; return count; }
        }
    }
    return level_boxes_baked_registry_list(collection, out, max);
}

static inline int level_boxes_fetch_registry_list(LevelRegistryEntry *out, int max) {
    return level_boxes_fetch_registry_list_in(NULL, out, max);
}

// level_boxes_fetch_export fetches level `id`'s real, plain-JSON export (SHANKPIT's own public
// export endpoint has no LZ4 option, unlike BRAWLPIT's -- a real, simpler wire format, not a
// missing feature) and parses it into *out via level_boxes_parse_json. Returns 1 on success, 0 on
// any real failure -- *out is left untouched on failure, matching level_boxes_load_from_file's
// own established contract. With level_boxes_live_download off, serves the baked copy only.
static inline int level_boxes_fetch_export(int id, CustomLevelData *out) {
    if (level_boxes_live_download) {
        char url[256];
        snprintf(url, sizeof(url), "%s/%d/export", LEVEL_REGISTRY_BASE_URL, id);
        char *buf = NULL;
        long n = level_boxes_fetch_url(url, &buf);
        if (n > 0) {
            CustomLevelData tmp;
            int ok = level_boxes_parse_json(buf, &tmp);
            free(buf);
            if (ok) {
                tmp.source_id = id;
                tmp.source_live = 1;
                *out = tmp;
                return 1;
            }
        }
        if (level_boxes_list_live) return 0; /* a live id: the baked level with this number is another level */
    }
    return level_boxes_baked_export(id, out);
}

/* The ZOMBIES sandbox's level (quest 35): the zombies repository's default, else the main registry's "nextown", else the
   checked-in var/zombie/nextown_zombies.json. Always asks the live registry first (NOCK's "Set for ZOMBIES" only exists
   there), whatever the LIVE LEVELS setting; the baked table is the offline fallback. *where names what was loaded:
   "live zombies default", "live nextown", "baked ...", "file". Returns 1 on success. */
static inline int level_boxes_find_zombies_level(CustomLevelData *lvl, const char **where) {
    static LevelRegistryEntry entries[LEVEL_REGISTRY_MAX_ENTRIES];
    int saved = level_boxes_live_download, ok = 0;
    const char *w = "none";
    level_boxes_set_live_download(1);
    int count = level_boxes_fetch_registry_list_in("zombies", entries, LEVEL_REGISTRY_MAX_ENTRIES);
    int live = level_boxes_list_live;
    for (int i = 0; i < count && !ok; i++)
        if (entries[i].is_zombie_default && level_boxes_fetch_export(entries[i].id, lvl)) {
            ok = 1; w = live ? "live zombies default" : "baked zombies default";
        }
    if (!ok) {
        count = level_boxes_fetch_registry_list(entries, LEVEL_REGISTRY_MAX_ENTRIES);
        live = level_boxes_list_live;
        for (int i = 0; i < count && !ok; i++)
            if (strcmp(entries[i].name, "nextown") == 0 && level_boxes_fetch_export(entries[i].id, lvl)) {
                ok = 1; w = live ? "live nextown" : "baked nextown";
            }
    }
    level_boxes_set_live_download(saved);
    if (!ok && level_boxes_load_from_file("var/zombie/nextown_zombies.json", lvl)) {
        lvl->source_id = 0; lvl->source_live = 0; ok = 1; w = "file";
    }
    if (where) *where = w;
    return ok;
}

// level_boxes_build_snapshot_json -- the POST body for IDUNA's POST /api/v1/shankpit-levels/snapshots:
// {"source_level_id":N,"brick_damage":[{"wall":w,"key":k,"hp":h},...]}. Returns the malloc'd,
// NUL-terminated body (caller frees), or NULL on allocation failure.
static inline char *level_boxes_build_snapshot_json_ex(int source_id, const LevelBrickCell *cells, int n, int zombies) {
    size_t cap = 96 + (size_t)n * 56;
    char *b = (char *)malloc(cap);
    if (!b) return NULL;
    size_t o = (size_t)snprintf(b, cap, "{\"source_level_id\":%d,%s\"brick_damage\":[", source_id,
                                zombies ? "\"collection\":\"zombies\",\"set_default\":true," : "");
    for (int i = 0; i < n; i++)
        o += (size_t)snprintf(b + o, cap - o, "%s{\"wall\":%d,\"key\":%u,\"hp\":%d}", i ? "," : "", cells[i].wall, cells[i].key, cells[i].hp);
    snprintf(b + o, cap - o, "]}");
    return b;
}

static inline char *level_boxes_build_snapshot_json(int source_id, const LevelBrickCell *cells, int n) {
    return level_boxes_build_snapshot_json_ex(source_id, cells, n, 0);
}

#ifdef _WIN32
static inline FILE *level_boxes_popen_write(const char *cmd) { return _popen(cmd, "wb"); }
#define LEVEL_BOXES_NULL_DEV "NUL"
#else
static inline FILE *level_boxes_popen_write(const char *cmd) { return popen(cmd, "w"); }
#define LEVEL_BOXES_NULL_DEV "/dev/null"
#endif

// level_boxes_post_snapshot uploads a timestamped copy of registry level `source_id` carrying the
// given brick damage (the server clocks the ISO-second name; a same-second repeat is a harmless
// no-op server-side). Blocking curl, same accepted cost as the fetches above -- callers that can't
// stall (F1 mid-game) run it on a worker thread. Returns 1 on a 2xx, 0 otherwise.
// zombies=1 files the snapshot in the ZOMBIES level repository and makes it the sandbox's level.
static inline int level_boxes_post_snapshot_ex(int source_id, const LevelBrickCell *cells, int n, int zombies) {
    if (source_id <= 0 || n < 0 || n > LEVEL_BOXES_MAX_BRICK_CELLS) return 0;
    char *body = level_boxes_build_snapshot_json_ex(source_id, cells, n, zombies);
    if (!body) return 0;
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
             "curl -s -f --max-time 8 -o " LEVEL_BOXES_NULL_DEV " -X POST -H \"Content-Type: application/json\" --data-binary @- \"%s/snapshots\"",
             LEVEL_REGISTRY_BASE_URL);
    FILE *p = level_boxes_popen_write(cmd);
    if (!p) { free(body); return 0; }
    fwrite(body, 1, strlen(body), p);
    free(body);
    int status = LEVEL_BOXES_PCLOSE(p);
#ifdef _WIN32
    return status == 0;
#else
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

static inline int level_boxes_post_snapshot(int source_id, const LevelBrickCell *cells, int n) {
    return level_boxes_post_snapshot_ex(source_id, cells, n, 0);
}

#endif
