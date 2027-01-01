#ifndef PHYSICS_H
#define PHYSICS_H
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "protocol.h"
#include "../world/terrain.h"
#include "obb.h"
#include "../simulation/slide_rules.h"
#include "../simulation/shield_regen.h" /* four seconds of vulnerability after a hit, then a ramping one-second tick */
#include "../simulation/combat_text.h" /* floating combat text numbers */

#ifndef PHYS_COMBAT_LOG
#define PHYS_COMBAT_LOG 0
#endif

// --- TUNING ---
#define GRAVITY_FLOAT 0.025f 
#define GRAVITY_DROP 0.075f  
#define JUMP_FORCE 0.95f
#define MAX_SPEED 0.95f
/* FLY_SPEED -- STATE_SPECTATOR's own real vertical fly-control rate (S536, TYLER VALHANNA's
 * "wisp"), packages/simulation/local_game.h's update_entity. Same order of magnitude as
 * MAX_SPEED -- a spectator that drifted noticeably slower vertically than it moves horizontally
 * would feel wrong, not a deliberate design choice. */
#define FLY_SPEED 0.95f
/* #543: per-tick velocity retention (0.80 = ~0.3s to stop at 60Hz) and vertical ease rate for the free-fly wisp / editor cam. */
#define SPECTATOR_DRAG 0.80f
#define SPECTATOR_VERT_EASE 0.35f
// FRICTION/STOP_SPEED -- S478a, founder real-time: "how hard would it be to increase the
// friction some at the edges of blocks by default so its a little easier to stick to platforms?
// right now the physics are so slippery it can be unreasonably hard to parkour." Doubled from the
// original 0.15/0.1 -- a real, global ground-friction bump (there is no literal "edge" concept in
// this physics code; every grounded player already decelerates via this one constant everywhere,
// see apply_friction below). Deliberately leaves SLIDE_FRICTION (the crouch-slide mechanic) alone
// -- that slipperiness is a real, intentional feature, not the bug being fixed here. See S478b for
// the separate, real per-material friction layered on top of this baseline.
#define FRICTION 0.30f
#define ACCEL 0.6f
#define STOP_SPEED 0.15f
#define SLIDE_FRICTION 0.01f 
#define CROUCH_SPEED 0.35f  
/* SLIDE_SLOPE_ACCEL -- how hard a hillside pushes a crouch-slide along, per tick at permille 1000 of
 * the PARENA curve (PARENA/stdlib/shankpit/slide_rules.prn). Deliberately small: it compounds over
 * the whole hill instead of firing once, and the rules' own speed cap (1.20 units/tick, above
 * MAX_SPEED's 0.95) is how fast a long steep slope is allowed to carry you. */
#define SLIDE_SLOPE_ACCEL 0.008f

// --- BUGGY TUNING ---
// Tuning target (60 Hz fixed step): ~3.7-4.2s 0->BUGGY_TOP_SPEED on flat ground at full throttle.
#define BUGGY_TOP_SPEED 6.24f
#define BUGGY_REVERSE_TOP_SPEED 1.8f
#define BUGGY_BASE_DRIVE_FORCE 0.0364f
#define BUGGY_COAST_FRICTION 0.0048f
#define BUGGY_BRAKE_FRICTION 0.022f
#define BUGGY_TURN_RATE_LOW 3.1f
#define BUGGY_TURN_RATE_HIGH 0.9f
#define BUGGY_LATERAL_GRIP 0.12f
#define BUGGY_TRANSMISSION_BAND1_END 0.22f
#define BUGGY_TRANSMISSION_BAND2_END 0.52f
#define BUGGY_TRANSMISSION_BAND3_END 0.78f
#define BUGGY_GRAVITY 0.15f
#define BUGGY_WHEELBASE 4.8f
#define BUGGY_TRACK_WIDTH 3.8f
#define BUGGY_WHEEL_RADIUS 1.05f
#define BUGGY_CHASSIS_CLEARANCE 0.95f
#define BUGGY_COLLIDE_R 2.0f
#define BUGGY_STEP_HEIGHT 0.6f
#define BUGGY_BODY_HEIGHT 3.0f

#define EYE_HEIGHT 2.59f    
#define PLAYER_WIDTH 0.97f  
#define PLAYER_HEIGHT HUMANOID_TALL            /* was 6.47: nobody is that tall any more (humanoid.h) */
#define PLAYER_CROUCH_HEIGHT 2.60f             /* the crouched eye is at 2.5 */
#define HEAD_SIZE 1.94f     
#define HEAD_OFFSET 2.42f   
#define MELEE_RANGE_SQ 250.0f 

#define KATANA_SLASH_RANGE 2.75f
#define KATANA_SLASH_ARC_DEG 88.0f
#define KATANA_SLASH_DAMAGE 40
#define KATANA_SLASH_COOLDOWN 28
#define KATANA_SLASH_ACTIVE_TICKS 6
#define KATANA_DASH_SPEED 5.8f
#define KATANA_DASH_TIME 8
#define KATANA_DASH_DAMAGE 50
#define KATANA_DASH_COOLDOWN 420
#define KATANA_DASH_UPWARD_LIMIT 0.35f
#define KATANA_DASH_HIT_RADIUS 3.3f
#define KATANA_DASH_HIT_RADIUS_SQ (KATANA_DASH_HIT_RADIUS * KATANA_DASH_HIT_RADIUS)
#define KATANA_DASH_HIT_MAX 8

// S459-52, real multikill mechanic -- see phys_enter_death_state's own doc comment for the full
// design/rationale. MULTIKILL_WINDOW_MS=4000 matches the real, well-known genre convention
// (Halo's own real multikill window) this naming is borrowed from. Bonus magnitudes are a real,
// deliberately super-linear escalation (not a flat per-extra-kill increment), sized against the
// existing +150.0 base-kill credit (phys_enter_death_state) and REWARD_FEEDBACK_SCALE=1/50 (both
// scripts/rl_env_packet.py and apps2/emily-bot/reward.go apply the same scale to
// accumulated_reward): double=+75 -> +1.5 final reward, triple=+250 -> +5.0, killtacular=+1000
// -> +20.0 -- each tier reads as a genuinely different-magnitude event during training, not just
// "one more kill" (+150 -> +3.0 on its own).
#define MULTIKILL_WINDOW_MS 4000
#define MULTIKILL_BONUS_DOUBLE 75.0f
#define MULTIKILL_BONUS_TRIPLE 250.0f
#define MULTIKILL_BONUS_KILLTACULAR 1000.0f

void evolve_bot(PlayerState *loser, PlayerState *winner);
PlayerState* get_best_bot();
void phys_respawn(PlayerState *p, unsigned int now);

typedef struct { float x, y, z, w, h, d; } Box;
typedef struct { float x, y; } Vec2;

// --- SCENES ---
static const Box map_geo_stadium[] = {
    /* Inner arena floor and under-slab: keep the center readable for combat + rally crossings. */
    {0.00, -6.00, 0.00, 1880.00, 8.00, 1880.00},
    {0.00, -1.00, 0.00, 900.00, 6.00, 900.00},

    /* Track runoff apron: broad low ring between the dirt loop and the hard stadium structure. */
    {0.00, 2.00, 760.00, 1260.00, 8.00, 120.00},
    {0.00, 2.00, -760.00, 1260.00, 8.00, 120.00},
    {760.00, 2.00, 0.00, 120.00, 8.00, 1260.00},
    {-760.00, 2.00, 0.00, 120.00, 8.00, 1260.00},
    {620.00, 2.00, 620.00, 260.00, 8.00, 260.00},
    {-620.00, 2.00, 620.00, 260.00, 8.00, 260.00},
    {620.00, 2.00, -620.00, 260.00, 8.00, 260.00},
    {-620.00, 2.00, -620.00, 260.00, 8.00, 260.00},

    /* Lower retaining wall: first hard collision ring, set well outside rally loop extremes. */
    {0.00, 20.00, 860.00, 1380.00, 30.00, 40.00},
    {0.00, 20.00, -860.00, 1380.00, 30.00, 40.00},
    {860.00, 20.00, 0.00, 40.00, 30.00, 1320.00},
    {-860.00, 20.00, 0.00, 40.00, 30.00, 1320.00},
    {760.00, 20.00, 760.00, 220.00, 30.00, 220.00},
    {-760.00, 20.00, 760.00, 220.00, 30.00, 220.00},
    {760.00, 20.00, -760.00, 220.00, 30.00, 220.00},
    {-760.00, 20.00, -760.00, 220.00, 30.00, 220.00},

    /* Recessed tunnel facades (dark vomitory look) without opening the collision boundary. */
    {-320.00, 16.00, 842.00, 90.00, 18.00, 8.00},
    {0.00, 16.00, 842.00, 100.00, 18.00, 8.00},
    {320.00, 16.00, 842.00, 90.00, 18.00, 8.00},
    {-280.00, 16.00, -842.00, 86.00, 18.00, 8.00},
    {280.00, 16.00, -842.00, 86.00, 18.00, 8.00},

    /* Mid concourse berm: second tier pushes outward/upward so the bowl reads as architecture. */
    {0.00, 44.00, 900.00, 1500.00, 24.00, 80.00},
    {0.00, 44.00, -900.00, 1500.00, 24.00, 80.00},
    {900.00, 44.00, 0.00, 80.00, 24.00, 1440.00},
    {-900.00, 44.00, 0.00, 80.00, 24.00, 1440.00},
    {820.00, 44.00, 820.00, 260.00, 24.00, 260.00},
    {-820.00, 44.00, 820.00, 260.00, 24.00, 260.00},
    {820.00, 44.00, -820.00, 260.00, 24.00, 260.00},
    {-820.00, 44.00, -820.00, 260.00, 24.00, 260.00},

    /* Upper seating silhouette: chunky stands mass enclosing the arena at gameplay scale. */
    {0.00, 76.00, 940.00, 1620.00, 30.00, 110.00},
    {0.00, 70.00, -940.00, 1540.00, 24.00, 96.00},
    {940.00, 72.00, 0.00, 108.00, 26.00, 1500.00},
    {-940.00, 72.00, 0.00, 108.00, 26.00, 1500.00},
    {860.00, 72.00, 860.00, 300.00, 30.00, 300.00},
    {-860.00, 72.00, 860.00, 300.00, 30.00, 300.00},
    {860.00, 72.00, -860.00, 300.00, 26.00, 300.00},
    {-860.00, 72.00, -860.00, 300.00, 26.00, 300.00},

    /* Main grandstand (north side) to give one side heavier visual weight. */
    {0.00, 106.00, 990.00, 940.00, 34.00, 120.00},
    {-420.00, 120.00, 1010.00, 260.00, 16.00, 80.00},
    {420.00, 120.00, 1010.00, 260.00, 16.00, 80.00},

    /* Corner towers / light support silhouettes for long-range breakup. */
    {980.00, 112.00, 920.00, 56.00, 80.00, 56.00},
    {-980.00, 112.00, 920.00, 56.00, 80.00, 56.00},
    {980.00, 108.00, -920.00, 52.00, 72.00, 52.00},
    {-980.00, 108.00, -920.00, 52.00, 72.00, 52.00}
};

// Bedrock Racers track (SCENE_RACE_TRACK) — a simple rectangular "donut" ring:
// drivable surface between the inner and outer wall squares. Checkpoints sit
// on the octagonal racing line at radius 150 (see checkpoint_triggers[]
// below), comfortably inside the ring between the inner (~70) and outer
// (~200) boundaries. No data-driven map format exists in this repo — this
// follows map_geo_stadium's exact hand-authored static-array style.
static const Box map_geo_racetrack[] = {
    /* Ground */
    {0.00, -2.00, 0.00, 420.00, 4.00, 420.00},

    /* Outer boundary wall */
    {0.00, 4.00, 200.00, 400.00, 12.00, 4.00},
    {0.00, 4.00, -200.00, 400.00, 12.00, 4.00},
    {200.00, 4.00, 0.00, 4.00, 12.00, 400.00},
    {-200.00, 4.00, 0.00, 4.00, 12.00, 400.00},

    /* Inner boundary wall (blocks the infield) */
    {0.00, 4.00, 70.00, 140.00, 12.00, 4.00},
    {0.00, 4.00, -70.00, 140.00, 12.00, 4.00},
    {70.00, 4.00, 0.00, 4.00, 12.00, 140.00},
    {-70.00, 4.00, 0.00, 4.00, 12.00, 140.00},

    /* Curbs near the diagonal checkpoints, for visual/collision flavor */
    {106.00, 0.50, 106.00, 12.00, 1.00, 12.00},
    {-106.00, 0.50, 106.00, 12.00, 1.00, 12.00},
    {-106.00, 0.50, -106.00, 12.00, 1.00, 12.00},
    {106.00, 0.50, -106.00, 12.00, 1.00, 12.00}
};

/* Checkpoint trigger volumes — order must match RacingModeConfig.Checkpoints
 * in apps2/server-go/racing.go (hand-kept in sync, same cross-language
 * convention used throughout this codebase). Reuses the existing Box shape
 * rather than inventing a new trigger-volume primitive. */
static const Box checkpoint_triggers[] = {
    {150.00, 10.00, 0.00, 40.00, 20.00, 40.00},
    {106.00, 10.00, 106.00, 40.00, 20.00, 40.00},
    {0.00, 10.00, 150.00, 40.00, 20.00, 40.00},
    {-106.00, 10.00, 106.00, 40.00, 20.00, 40.00},
    {-150.00, 10.00, 0.00, 40.00, 20.00, 40.00},
    {-106.00, 10.00, -106.00, 40.00, 20.00, 40.00},
    {0.00, 10.00, -150.00, 40.00, 20.00, 40.00},
    {106.00, 10.00, -106.00, 40.00, 20.00, 40.00}
};

static const Box map_geo_garage[] = {
    {0.00, -2.00, 0.00, 160.00, 4.00, 160.00},
    {0.00, -8.00, 0.00, 170.00, 2.00, 170.00},
    {0.00, 18.00, 0.00, 160.00, 4.00, 160.00},
    {60.00, 9.00, 0.00, 4.00, 18.00, 160.00},
    {-60.00, 9.00, 0.00, 4.00, 18.00, 160.00},
    {0.00, 9.00, 60.00, 160.00, 18.00, 4.00},
    {0.00, 9.00, -60.00, 160.00, 18.00, 4.00},
    {64.00, 9.00, 0.00, 4.00, 22.00, 170.00},
    {-64.00, 9.00, 0.00, 4.00, 22.00, 170.00},
    {0.00, 9.00, 64.00, 170.00, 22.00, 4.00},
    {0.00, 9.00, -64.00, 170.00, 22.00, 4.00},
    {0.00, 21.00, 64.50, 174.00, 2.00, 6.00},
    {0.00, 21.00, -64.50, 174.00, 2.00, 6.00},
    {64.50, 21.00, 0.00, 6.00, 2.00, 174.00},
    {-64.50, 21.00, 0.00, 6.00, 2.00, 174.00},
    {0.00, 9.00, 52.00, 14.00, 12.00, 2.00},
    {-10.00, 5.00, -20.00, 12.00, 4.00, 12.00},
    {10.00, 5.00, -20.00, 12.00, 4.00, 12.00}
};


#define CITY_MAX_BOXES 2048
static Box map_geo_voxworld[CITY_MAX_BOXES];
static int map_geo_voxworld_count = 0;
static int map_geo_voxworld_init = 0;
static Box map_geo_dust[CITY_MAX_BOXES];
static int map_geo_dust_count = 0;
static int map_geo_dust_init = 0;
static Box map_geo_tanker[CITY_MAX_BOXES];
static int map_geo_tanker_count = 0;
static int map_geo_tanker_init = 0;
static Box map_geo_poo_poo_island[CITY_MAX_BOXES];
static int map_geo_poo_poo_island_count = 0;
static int map_geo_poo_poo_island_init = 0;
static Box map_geo_story_cave[CITY_MAX_BOXES];
static int map_geo_story_cave_count = 0;
static int map_geo_story_cave_init = 0;

static const Box *map_geo = map_geo_stadium;
static int map_count = 0;

// SCENE_CUSTOM_LEVEL -- a level authored in NOCK's SHANKPIT level editor (EMILY/BACKLOG.md
// SECTION 459, founder real-time: "get the level loading to work"). Same real, established
// per-scene map_geo/map_count pattern every other scene above already uses -- deliberately a
// plain, separate, MUTABLE buffer (not one more `static const Box[]` compiled-in array) since
// this one's real contents come from a runtime-loaded file, not source code. Colors are real,
// separate parallel arrays (indexed the same as map_geo) since Box itself has no color field and
// every other scene's own geometry doesn't need one (hand-tuned per-scene rendering already
// exists elsewhere) -- only a NOCK-authored level carries real, per-box author-chosen color.
#define CUSTOM_LEVEL_MAX_BOXES 2048 /* matches packages/world/level_boxes.h's own LEVEL_BOXES_MAX
                                       and IDUNA/internal/shankpit.MaxWalls exactly -- the same
                                       real cap enforced at the editor's own save time */
// REAL, FOUND, LIVE BUG (2026-09-14, founder: "we have some kind of off by 1 error for the boxes
// if i have 2 i only get 1 if i have 3 i only get 1"): every shared map_geo/map_count consumer in
// this file (draw_map, trace_map_boxes, phys_sample_ground_height, and more) deliberately starts
// its loop at index 1, not 0 -- a real, established convention for the hand-authored scenes above,
// where map_geo[0] is always a large floor/under-slab box rendered/traced separately elsewhere so
// re-drawing/re-tracing it here would be redundant. A NOCK-authored custom level has no such
// "index 0 is a floor slab" box -- every box is real, author-placed geometry -- so that shared
// convention silently ate the FIRST box of every custom level (1 box -> 0 visible/collidable, 2 ->
// 1, 3 -> 2, etc; the founder's own "3 boxes -> only 1" report was a snapshot mid-investigation,
// the actual boundary is "loses exactly your first box every time" regardless of count). Fixed
// here, not in every shared loop (those loops and their skip-index-0 contract are real, load-
// bearing for every OTHER scene and must not change): custom-level boxes are copied starting at
// buffer index 1, leaving index 0 a real, deliberate, always-zeroed dummy box that the shared
// skip-index-0 loops were already going to skip anyway -- so this file's own +1-sized buffers
// need one extra slot of headroom over the real LEVEL_BOXES_MAX box count.
// CUSTOM_LEVEL_FRACTURE_SLOTS -- destructible brick (packages/world/brick_fracture.h, founder
// real-time 2026-10-01: "i want brick to be destructable"). When a brick box is carved, the
// surviving volume is re-expressed as a handful of ordinary boxes appended AFTER the authored
// ones in these same arrays, and the authored box is hidden -- so every consumer of map_geo
// (movement, hitscan, projectiles, lighting, material shaders) sees real geometry with a real hole
// in it and needs no change at all. The authored boxes keep slots 1..CUSTOM_LEVEL_MAX_BOXES; the
// pieces live above them; CUSTOM_LEVEL_SLOT_CAP is the real size of every slot-indexed array.
#define CUSTOM_LEVEL_FRACTURE_SLOTS 900
#define CUSTOM_LEVEL_SLOT_CAP (CUSTOM_LEVEL_MAX_BOXES + 1 + CUSTOM_LEVEL_FRACTURE_SLOTS)
static Box g_custom_level_geo[CUSTOM_LEVEL_SLOT_CAP];
// Oriented boxes / ramps (obb.h): g_custom_level_oriented[slot] != 0 means that slot has a real
// rotation and/or ramp shape in g_custom_level_orient[slot]; 0 (every plain cube, every fracture
// piece) keeps the exact original axis-aligned code path -- zero behaviour change for old levels.
static BoxOrient g_custom_level_orient[CUSTOM_LEVEL_SLOT_CAP];
static unsigned char g_custom_level_oriented[CUSTOM_LEVEL_SLOT_CAP];
// phys_box_orient -- orientation of map_geo[i] when the active geometry is a custom level and that
// box is rotated/ramped, else NULL.
static inline const BoxOrient *phys_box_orient(int i) {
    if (map_geo != g_custom_level_geo || i < 1 || i >= CUSTOM_LEVEL_SLOT_CAP) return NULL;
    return g_custom_level_oriented[i] ? &g_custom_level_orient[i] : NULL;
}
static float g_custom_level_r[CUSTOM_LEVEL_SLOT_CAP];
static float g_custom_level_g[CUSTOM_LEVEL_SLOT_CAP];
static float g_custom_level_b[CUSTOM_LEVEL_SLOT_CAP];
static int g_custom_level_count = 0;
static Box g_custom_level_orig_geo[CUSTOM_LEVEL_MAX_BOXES + 1]; // authored geometry as loaded (fracture reset)
static int g_custom_level_authored = 0;                         // authored box count n (slots 1..n)
static float g_custom_level_uv_off[CUSTOM_LEVEL_SLOT_CAP][3];   // texture-phase offset of a fracture piece (world units)
static unsigned char g_custom_level_hidden[CUSTOM_LEVEL_SLOT_CAP]; // 1 = authored box replaced by pieces: not drawn
// Story System Phase 1 (docs/STORY_SYSTEM_NORTHSTAR.md Part 2): the real, authored y of each
// custom-level box, independent of any open/closed offset a door script has temporarily applied
// to g_custom_level_geo[slot].y -- see phys_set_custom_level_box_y/phys_custom_level_box_pos.
static float g_custom_level_box_authored_y[CUSTOM_LEVEL_SLOT_CAP];

// S459-16, founder real-time: "i think it makes sense to abstract into material first so it
// cleanly translates into papercraft ... we will want materials for concrete and wood ... this
// is going to need to play with shaders too so build that in from day 1." Same real "small,
// separate parallel array, indexed the same as map_geo" pattern g_custom_level_r/g/b above already
// established -- g_custom_level_material_idx[i] is a real index into the small material-shading
// table below (NOT a duplicate name string per box; names only exist in the loader's own
// LevelBoxMaterial table, packages/world/level_boxes.h). #define'd here (not
// LEVEL_BOXES_MAX_MATERIALS from level_boxes.h) so physics.h keeps its own real, existing "zero
// dependency on the JSON-parsing loader" boundary -- the two constants are kept equal by hand.
#define CUSTOM_LEVEL_MAX_MATERIALS 24
#define CUSTOM_LEVEL_MATERIAL_NAME_LEN 32
static int g_custom_level_material_idx[CUSTOM_LEVEL_SLOT_CAP];
static char g_custom_level_material_name[CUSTOM_LEVEL_MAX_MATERIALS][CUSTOM_LEVEL_MATERIAL_NAME_LEN];
// g_custom_level_material_shader -- founder real-time, 2026-09-14: "can we design a material for
// an IPS light its going to need a special shader build it in." level_boxes.h already parsed each
// material's own real shader_name off the level JSON (LevelBoxMaterial's own field), but until now
// nothing carried it past the loader -- phys_set_custom_level_materials only ever copied
// name/specular/shininess, silently dropping shader_name on the floor before it ever reached the
// renderer. This closes that real gap: draw_map's own material pass now reads this to pick
// SHADER_STANDARD vs SHADER_IPS_LIGHT per box (packages/render/material_shaders.h).
static char g_custom_level_material_shader[CUSTOM_LEVEL_MAX_MATERIALS][CUSTOM_LEVEL_MATERIAL_NAME_LEN];
static float g_custom_level_material_specular[CUSTOM_LEVEL_MAX_MATERIALS];
static float g_custom_level_material_shininess[CUSTOM_LEVEL_MAX_MATERIALS];
// g_custom_level_material_friction -- S478b, founder real-time: "make the material friction
// stuff working per cube" -- real ground-friction decay constant per material, consumed by
// apply_friction below via resolve_collision's own per-box material_idx lookup (PlayerState's
// new ground_friction field). Same real "small, parallel array indexed by material slot"
// precedent as specular/shininess above.
static float g_custom_level_material_friction[CUSTOM_LEVEL_MAX_MATERIALS];
static int g_custom_level_material_count = 0;

// S459-08, founder real-time: "i want there to be a plane by default that the player collides
// with - the checkerboard in the level editor - that should constitute the plane for that
// level... configurable in terms of size... turn on able and off able per level." A real,
// per-level, persisted property (IDUNA/internal/shankpit.Level.GroundPlaneEnabled/Squares) --
// unlike every other scene's own unconditional "no terrain -> flat floor at y=0 everywhere"
// fallback in resolve_collision below, a custom level's own flat floor only exists where the
// author actually enabled it, and only inside its own real, bounded footprint.
// CUSTOM_LEVEL_GRID_CELL_SIZE matches IDUNA/internal/shankpit.GridCellSize (Go) and apps/lobby's
// own real, already-existing `#define GRID_SIZE 50.0f` exactly (founder: "the squares are always
// the same size" / "shankpit has it built in that the grid lights up when you touch it") -- kept
// in sync by hand across this Go/C/TS boundary.
#define CUSTOM_LEVEL_GRID_CELL_SIZE 50.0f
static int g_custom_level_ground_plane_enabled = 1;
static int g_custom_level_ground_plane_squares = 2;

// S459-58, founder real-time: "add spawners to nock so we can add spawners for ffa" / "actual
// make them team based but fall back to ffa" / "call it red team and blue team". Real,
// author-placed spawn points loaded from a level's own real "spawners" export field
// (packages/world/level_boxes.h's own LevelSpawner) -- a real, separate, parallel table from
// g_custom_level_geo, same "small, separate parallel array" precedent
// g_custom_level_material_idx/etc already established above. team uses SHANKPIT's own real, live
// TDMB_RED_TEAM=0/TDMB_BLUE_TEAM=1 convention (packages/simulation/local_game.h) with -1 as the
// real FFA/"any team" sentinel. CUSTOM_LEVEL_MAX_SPAWNERS matches
// IDUNA/internal/shankpit.MaxSpawners / LEVEL_BOXES_MAX_SPAWNERS exactly.
#define CUSTOM_LEVEL_MAX_SPAWNERS 64
#define CUSTOM_LEVEL_SPAWNER_TEAM_FFA (-1)
#define CUSTOM_LEVEL_SPAWNER_TEAM_RED 0
#define CUSTOM_LEVEL_SPAWNER_TEAM_BLUE 1
static float g_custom_level_spawner_x[CUSTOM_LEVEL_MAX_SPAWNERS];
static float g_custom_level_spawner_y[CUSTOM_LEVEL_MAX_SPAWNERS];
static float g_custom_level_spawner_z[CUSTOM_LEVEL_MAX_SPAWNERS];
static int g_custom_level_spawner_team[CUSTOM_LEVEL_MAX_SPAWNERS];
// g_custom_level_spawner_id (S491) -- the spawner's own real, author-assigned id (LevelSpawner.id,
// NOCK's own stable per-spawner identity), previously dropped entirely at this layer since nothing
// needed to target a SPECIFIC spawner by id before now. See custom_level_pick_spawner_by_id.
static int g_custom_level_spawner_id[CUSTOM_LEVEL_MAX_SPAWNERS];
static int g_custom_level_spawner_count = 0;

// phys_set_custom_level_spawners loads the level's own real, author-placed spawn points -- call
// this alongside phys_set_custom_level (order doesn't matter relative to that call, unlike
// phys_set_custom_level_materials, since spawners don't reference box/material indices). An
// empty/absent spawners array (count == 0, e.g. every pre-S459-58 level) is a real, honest, valid state
// -- scene_spawn_point's own SCENE_CUSTOM_LEVEL branch below falls back to the already-built
// S459-57 computed-scatter spawn logic in exactly that case.
static inline void phys_set_custom_level_spawners(const float *x, const float *y, const float *z,
                                                    const int *team, const int *id, int count) {
    int n = count > CUSTOM_LEVEL_MAX_SPAWNERS ? CUSTOM_LEVEL_MAX_SPAWNERS : count;
    for (int i = 0; i < n; i++) {
        g_custom_level_spawner_x[i] = x[i];
        g_custom_level_spawner_y[i] = y[i];
        g_custom_level_spawner_z[i] = z[i];
        g_custom_level_spawner_team[i] = team[i];
        g_custom_level_spawner_id[i] = id[i];
    }
    g_custom_level_spawner_count = n;
}

// phys_set_custom_level copies a loaded level's own boxes + ground plane config into the buffers
// above -- call this BEFORE phys_set_scene(SCENE_CUSTOM_LEVEL) so the geometry is already there
// the moment that scene is actually selected (matches every other scene's own "init then select"
// real call order, e.g. init_dust_compound_geo() before phys_set_scene(SCENE_DUST_COMPOUND)
// picks it up). Deliberately takes plain float arrays, not a CustomLevelData* -- keeps this file
// free of any dependency on packages/world/level_boxes.h's own JSON-parsing concerns; the caller
// (apps/server, apps/lobby) does the trivial field copy from a loaded CustomLevelData.
static inline void phys_set_custom_level(const float *x, const float *y, const float *z,
                                          const float *w, const float *h, const float *d,
                                          const float *r, const float *g, const float *b,
                                          const int *material_idx,
                                          int count, int ground_plane_enabled, int ground_plane_squares) {
    int n = count > CUSTOM_LEVEL_MAX_BOXES ? CUSTOM_LEVEL_MAX_BOXES : count;
    // index 0 is a deliberate, always-zeroed dummy -- see the doc comment on g_custom_level_geo's
    // own declaration above. Real boxes start at index 1, matching every shared map_geo consumer's
    // own established skip-index-0 convention instead of fighting it per-callsite.
    memset(&g_custom_level_geo[0], 0, sizeof(g_custom_level_geo[0]));
    g_custom_level_r[0] = g_custom_level_g[0] = g_custom_level_b[0] = 0.0f;
    g_custom_level_material_idx[0] = 0;
    g_custom_level_box_authored_y[0] = 0.0f;
    for (int i = 0; i < n; i++) {
        g_custom_level_geo[i + 1].x = x[i];
        g_custom_level_geo[i + 1].y = y[i];
        g_custom_level_box_authored_y[i + 1] = y[i]; // Story System Phase 1 -- real y, before any door offset
        g_custom_level_geo[i + 1].z = z[i];
        g_custom_level_geo[i + 1].w = w[i];
        g_custom_level_geo[i + 1].h = h[i];
        g_custom_level_geo[i + 1].d = d[i];
        g_custom_level_r[i + 1] = r[i];
        g_custom_level_g[i + 1] = g[i];
        g_custom_level_b[i + 1] = b[i];
        g_custom_level_material_idx[i + 1] = (material_idx && material_idx[i] >= 0 && material_idx[i] < g_custom_level_material_count)
            ? material_idx[i] : 0;
    }
    g_custom_level_count = n + 1;
    g_custom_level_authored = n;
    memcpy(g_custom_level_orig_geo, g_custom_level_geo, sizeof(Box) * (size_t)(n + 1));
    memset(g_custom_level_uv_off, 0, sizeof(g_custom_level_uv_off));
    memset(g_custom_level_hidden, 0, sizeof(g_custom_level_hidden));
    memset(g_custom_level_oriented, 0, sizeof(g_custom_level_oriented));
    g_custom_level_ground_plane_enabled = ground_plane_enabled;
    g_custom_level_ground_plane_squares = ground_plane_squares > 0 ? ground_plane_squares : 1;
}

// phys_set_custom_level_box_y -- Story System Phase 1 (docs/STORY_SYSTEM_NORTHSTAR.md Part 2):
// the one real, minimal mechanism a compiled door script's own decision turns into an actual
// collision change. Moves the box CUSTOM_LEVEL_DOOR_OPEN_Y_OFFSET world units below its real
// authored position when open (well outside any realistic play area, given resolve_collision's
// own real per-box AABB check at physics.h's line ~3067 needs w/h/d > 0 to safely no-op a box --
// relocating it out of range is the correct fix, not zeroing its extents), and restores the real
// authored y when closed. box_index is 0-based (matches LevelDoor.box_index); the actual
// g_custom_level_geo slot is box_index+1 per phys_set_custom_level's own established "index 0 is
// a dummy" convention.
// phys_set_custom_level_orient -- call right after phys_set_custom_level with per-box Euler degrees
// (NOCK rot_x/rot_y/rot_z) and ramp flags, both 0-based like the box arrays. Boxes with all-zero
// rotation and no ramp stay on the plain AABB path.
static inline void phys_set_custom_level_orient(const float *rx, const float *ry, const float *rz,
                                                const unsigned char *ramp, int count) {
    memset(g_custom_level_oriented, 0, sizeof(g_custom_level_oriented));
    int n = count > CUSTOM_LEVEL_MAX_BOXES ? CUSTOM_LEVEL_MAX_BOXES : count;
    for (int i = 0; i < n; i++) {
        float ax = rx ? rx[i] : 0.0f, ay = ry ? ry[i] : 0.0f, az = rz ? rz[i] : 0.0f;
        int rp = ramp ? ramp[i] : 0;
        if (ax == 0.0f && ay == 0.0f && az == 0.0f && !rp) continue;
        orient_from_euler_deg(&g_custom_level_orient[i + 1], ax, ay, az, rp);
        g_custom_level_oriented[i + 1] = 1;
    }
}
#define CUSTOM_LEVEL_DOOR_OPEN_Y_OFFSET 1000.0f
static inline void phys_set_custom_level_box_y(int box_index, int is_open) {
    if (box_index < 0 || box_index >= CUSTOM_LEVEL_MAX_BOXES) return;
    int slot = box_index + 1;
    if (slot >= g_custom_level_count) return;
    g_custom_level_geo[slot].y = is_open
        ? g_custom_level_box_authored_y[slot] - CUSTOM_LEVEL_DOOR_OPEN_Y_OFFSET
        : g_custom_level_box_authored_y[slot];
}

// phys_custom_level_box_pos -- real, current x/y/z of a custom-level box's own authored center
// (Story System Phase 1: what a door script's "distance to nearest player" input is measured
// against). Returns 0 (out/unwritten) for an out-of-range box_index.
static inline int phys_custom_level_box_pos(int box_index, float *x, float *y, float *z) {
    if (box_index < 0 || box_index >= CUSTOM_LEVEL_MAX_BOXES) return 0;
    int slot = box_index + 1;
    if (slot >= g_custom_level_count) return 0;
    *x = g_custom_level_geo[slot].x;
    *y = g_custom_level_box_authored_y[slot];
    *z = g_custom_level_geo[slot].z;
    return 1;
}

// ---- Author-placed vehicle spawns (level_boxes.h vehicle_spawns) ---------------------------------
// One list for every vehicle a map authors by hand, added when the roster grew past the buggy: the
// buggy tiles above still work, but a level can now place a rocket car, a helicopter, both drones and
// the C-110 too. kind uses level_boxes.h's LEVEL_VEHICLE_* numbering (0 buggy, 1 rocket, 2 heli,
// 3 recon, 4 fly, 5 plane) and is kept as a plain int here so this header stays independent of the
// level JSON loader, exactly as the buggy arrays above do.
#define CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS 24
static int g_custom_level_vehicle_kind[CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS];
static float g_custom_level_vehicle_x[CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS];
static float g_custom_level_vehicle_y[CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS];
static float g_custom_level_vehicle_z[CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS];
static float g_custom_level_vehicle_yaw[CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS];
static int g_custom_level_vehicle_count = 0;
/* PROVENANCE for author-placed vehicles: the level's own origin (level_boxes.h LEVEL_VEHICLE_ORIGIN_*),
   carried beside the spawn arrays. Its own setter on purpose, so the existing spawn signature -- and
   every caller of it -- stays exactly as it was. */
static int g_custom_level_vehicle_origin[CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS];
static inline void phys_set_custom_level_vehicle_origins(const int *origin, int count) {
    if (count < 0) count = 0;
    if (count > CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS) count = CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS;
    for (int i = 0; i < CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS; i++)
        g_custom_level_vehicle_origin[i] = (i < count && origin) ? origin[i] : 0;
}
static inline void phys_set_custom_level_vehicle_spawns(const int *kind, const float *x, const float *y,
                                                       const float *z, const float *yaw, int count) {
    if (count < 0) count = 0;
    if (count > CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS) count = CUSTOM_LEVEL_MAX_VEHICLE_SPAWNS;
    for (int i = 0; i < count; i++) {
        g_custom_level_vehicle_kind[i] = kind[i];
        g_custom_level_vehicle_x[i] = x[i];
        g_custom_level_vehicle_y[i] = y[i];
        g_custom_level_vehicle_z[i] = z[i];
        g_custom_level_vehicle_yaw[i] = yaw[i];
    }
    g_custom_level_vehicle_count = count;
}

// ---- Author-placed buggy spawns (#464: level_boxes.h buggy_spawns) ------------------------------
#define CUSTOM_LEVEL_MAX_BUGGY_SPAWNS 16
static float g_custom_level_buggy_x[CUSTOM_LEVEL_MAX_BUGGY_SPAWNS];
static float g_custom_level_buggy_y[CUSTOM_LEVEL_MAX_BUGGY_SPAWNS];
static float g_custom_level_buggy_z[CUSTOM_LEVEL_MAX_BUGGY_SPAWNS];
static float g_custom_level_buggy_yaw[CUSTOM_LEVEL_MAX_BUGGY_SPAWNS];
static int g_custom_level_buggy_count = 0;
static inline void phys_set_custom_level_buggy_spawns(const float *x, const float *y, const float *z, const float *yaw, int count) {
    if (count < 0) count = 0;
    if (count > CUSTOM_LEVEL_MAX_BUGGY_SPAWNS) count = CUSTOM_LEVEL_MAX_BUGGY_SPAWNS;
    for (int i = 0; i < count; i++) {
        g_custom_level_buggy_x[i] = x[i]; g_custom_level_buggy_y[i] = y[i];
        g_custom_level_buggy_z[i] = z[i]; g_custom_level_buggy_yaw[i] = yaw[i];
    }
    g_custom_level_buggy_count = count;
}

// ---- Author-placed horse spawns (level_boxes.h horse_spawns) -------------------------------------
// The buggy arrays above, on their own key: a farm pad in a level becomes a real HorseState actor in
// scene_load. Kept as plain floats so this header stays independent of the level JSON loader, exactly
// as the buggy and vehicle arrays do.
#define CUSTOM_LEVEL_MAX_HORSE_SPAWNS 16
static float g_custom_level_horse_x[CUSTOM_LEVEL_MAX_HORSE_SPAWNS];
static float g_custom_level_horse_y[CUSTOM_LEVEL_MAX_HORSE_SPAWNS];
static float g_custom_level_horse_z[CUSTOM_LEVEL_MAX_HORSE_SPAWNS];
static float g_custom_level_horse_yaw[CUSTOM_LEVEL_MAX_HORSE_SPAWNS];
static int g_custom_level_horse_count = 0;
static inline void phys_set_custom_level_horse_spawns(const float *x, const float *y, const float *z, const float *yaw, int count) {
    if (count < 0) count = 0;
    if (count > CUSTOM_LEVEL_MAX_HORSE_SPAWNS) count = CUSTOM_LEVEL_MAX_HORSE_SPAWNS;
    for (int i = 0; i < count; i++) {
        g_custom_level_horse_x[i] = x[i]; g_custom_level_horse_y[i] = y[i];
        g_custom_level_horse_z[i] = z[i]; g_custom_level_horse_yaw[i] = yaw[i];
    }
    g_custom_level_horse_count = count;
}

// ---- Destructible brick: fracture-piece slot API (packages/world/brick_fracture.h) ----------------
// phys_custom_level_fracture_begin -- every authored box back to its loaded geometry, the piece tail
// dropped. Call before re-adding the current set of pieces (the decomposition is a pure function of
// the cell state, so a full rebuild is both simple and deterministic).
static inline void phys_custom_level_fracture_begin(void) {
    int n = g_custom_level_authored;
    if (n <= 0) return;
    // Only the boxes a previous commit hid are restored -- door boxes (which move) are never
    // fracture parents, and must keep whatever open/closed offset their script last applied.
    for (int i = 1; i <= n; i++) {
        if (!g_custom_level_hidden[i]) continue;
        g_custom_level_geo[i] = g_custom_level_orig_geo[i];
        g_custom_level_box_authored_y[i] = g_custom_level_orig_geo[i].y;
        g_custom_level_hidden[i] = 0;
    }
    for (int i = n + 1; i < g_custom_level_count; i++) g_custom_level_hidden[i] = 0;
    g_custom_level_count = n + 1;
}

// phys_custom_level_hide_authored -- the authored box (0-based box_index) is replaced by pieces:
// relocated far out of range (same real technique door boxes use -- zeroing the extents would
// break resolve_collision's w/h/d > 0 assumption) and flagged so the renderer skips it.
static inline void phys_custom_level_hide_authored(int box_index) {
    if (box_index < 0 || box_index >= g_custom_level_authored) return;
    int slot = box_index + 1;
    g_custom_level_geo[slot].y = g_custom_level_orig_geo[slot].y - 100000.0f;
    g_custom_level_hidden[slot] = 1;
}

// phys_custom_level_add_piece -- one fracture piece (centre x,y,z; full extents w,h,d), inheriting
// colour and material from its authored parent. Returns the slot, or -1 when the slots are full.
static inline int phys_custom_level_add_piece(int parent_box_index, float x, float y, float z,
                                               float w, float h, float d, const float uvo[3]) {
    if (parent_box_index < 0 || parent_box_index >= g_custom_level_authored) return -1;
    if (g_custom_level_count >= CUSTOM_LEVEL_SLOT_CAP) return -1;
    int slot = g_custom_level_count++;
    int ps = parent_box_index + 1;
    g_custom_level_geo[slot].x = x; g_custom_level_geo[slot].y = y; g_custom_level_geo[slot].z = z;
    g_custom_level_geo[slot].w = w; g_custom_level_geo[slot].h = h; g_custom_level_geo[slot].d = d;
    g_custom_level_box_authored_y[slot] = y;
    g_custom_level_r[slot] = g_custom_level_r[ps];
    g_custom_level_g[slot] = g_custom_level_g[ps];
    g_custom_level_b[slot] = g_custom_level_b[ps];
    g_custom_level_material_idx[slot] = g_custom_level_material_idx[ps];
    g_custom_level_uv_off[slot][0] = uvo ? uvo[0] : 0.0f;
    g_custom_level_uv_off[slot][1] = uvo ? uvo[1] : 0.0f;
    g_custom_level_uv_off[slot][2] = uvo ? uvo[2] : 0.0f;
    g_custom_level_hidden[slot] = 0;
    return slot;
}

// ---- Map-damage hooks (destructible brick) --------------------------------------------------------
// physics.h resolves a shot/blast against PLAYERS; what a shot does to the MAP is owned by whoever
// installs these (packages/simulation/brick_world.h). Each is NULL by default = old behaviour
// exactly. Called from update_weapons (hitscan, once per trigger pull, with the UNSPREAD aim
// direction -- the hook owns pellet spread so the server stays the single authority) and from
// local_game.h's explosion / projectile-impact code.
typedef void (*PhysMapHitscanHook)(int scene_id, float ox, float oy, float oz, float dx, float dy, float dz, int weapon);
typedef void (*PhysMapBlastHook)(int scene_id, float x, float y, float z, float radius, int damage, int weapon);
typedef void (*PhysMapSurfaceHook)(int scene_id, float hx, float hy, float hz, float nx, float ny, float nz, int damage, int weapon);
static PhysMapHitscanHook g_phys_map_hitscan_hook = NULL;
static PhysMapBlastHook g_phys_map_blast_hook = NULL;
static PhysMapSurfaceHook g_phys_map_surface_hook = NULL;
/* g_phys_blast_normal, g_local_match_reset_hook and g_fx_explosion_hook are meant to exist in every
   translation unit that includes this header (NULL = nothing installed = the old behaviour), but each
   is only touched by an inline helper that some TUs never call, so those TUs would warn "defined but
   not used". The attribute says that is the contract, not a bug being hidden. */
/* g_phys_blast_normal -- outward normal of the surface a splash projectile just struck, valid only for
   the duration of that explode_splash call (zero for a proximity detonation); lets the map-damage
   hook centre the blast inside the wall instead of on its face. */
static float g_phys_blast_normal[3] __attribute__((unused)) = { 0.0f, 0.0f, 0.0f };
static inline void phys_set_map_damage_hooks(PhysMapHitscanHook hs, PhysMapBlastHook bl, PhysMapSurfaceHook sf) {
    g_phys_map_hitscan_hook = hs; g_phys_map_blast_hook = bl; g_phys_map_surface_hook = sf;
}
/* GFD job hooks (packages/simulation/stats_apply.h). A job changes the health a respawn grants and the
   cooldown a shot leaves behind; both decisions belong to the simulation layer, and this header must not
   depend on it. NULL by default, so a build that never installs them is exactly the engine that existed
   before they did -- same contract as the map-damage hooks above. Keyed off the player's own id. */
typedef int (*PhysPlayerStatsHook)(const PlayerState *p, int base_value);
static PhysPlayerStatsHook g_phys_stats_health_hook = NULL;
static PhysPlayerStatsHook g_phys_stats_rof_hook = NULL;
/* what spraying does to the one holding the can: shield_regen.h's spray_heal_tick, installed by local_game.h */
typedef void (*PhysSprayHook)(PlayerState *p, int max_health, unsigned int now_ms);
static PhysSprayHook g_phys_spray_hook = NULL;
static inline void phys_set_spray_hook(PhysSprayHook fn) { g_phys_spray_hook = fn; }
static inline void phys_set_player_stats_hooks(PhysPlayerStatsHook health, PhysPlayerStatsHook rof) {
    g_phys_stats_health_hook = health; g_phys_stats_rof_hook = rof;
}
/* Groove combat hooks (packages/simulation/groove_host.h; rules in PARENA stdlib/shankpit/groove_*_rules.prn).
   g_phys_groove_hook runs at the top of every update_weapons tick and returns 1 when it took the tick over (the
   knife's dance-fighting moves and the E beat-sync device); g_phys_weapon_hit_hook sees every hitscan gun hit and
   returns the damage to deal (the synced AR and the style-rank bonus), noting the hit for the style meter. Both
   NULL by default: a build that never installs them is the engine exactly as it was. */
typedef int (*PhysGrooveHook)(PlayerState *p, PlayerState *targets, int weapon, int shoot, int ability_press,
                              int ability2_press, unsigned int now_ms, unsigned int respawn_delay_ms);
typedef int (*PhysWeaponHitHook)(PlayerState *p, PlayerState *target, int weapon, int damage, unsigned int now_ms);
static PhysGrooveHook g_phys_groove_hook = NULL;
/* the katana as a sword (packages/simulation/sword.h installs it): every tick for everybody, 1 when it took the weapon over.
   With none installed the katana is the plain slash it was. */
static PhysGrooveHook g_phys_sword_hook __attribute__((unused)) = NULL;
static PhysWeaponHitHook g_phys_weapon_hit_hook = NULL;
static inline void phys_set_groove_hooks(PhysGrooveHook groove, PhysWeaponHitHook hit) {
    g_phys_groove_hook = groove; g_phys_weapon_hit_hook = hit;
}
/* what somebody holds up between himself and a shot (BIG_O: The Men's shield): how much of `damage`, coming along (dx, dz), gets through */
typedef int (*PhysWardHook)(PlayerState *target, float dx, float dz, int damage);
static PhysWardHook g_phys_ward_hook __attribute__((unused)) = NULL;
/* A body that two spheres cannot stand for (BIG_O's boss, fifty metres of legs and gun) has body_scale < 0, and whoever put it
   there answers for it: 0 a miss, 1 a hit, 2 its head, and how far along the ray. Explosions leave it to the map-blast hook. */
typedef int (*PhysBodyRayHook)(const PlayerState *target, float ox, float oy, float oz, float dx, float dy, float dz, float *dist);
static PhysBodyRayHook g_phys_body_ray_hook __attribute__((unused)) = NULL;
/* g_local_match_reset_hook -- called at the top of every local_init_match (packages/simulation/
   local_game.h) so world state that lives outside ServerState (destructible brick,
   packages/simulation/brick_world.h) is reset with the match instead of leaking a previous round's
   craters into the next. Declared here (not in local_game.h) so brick_world.h can install it from
   any translation unit that has physics.h. NULL = nothing to reset. */
static void (*g_local_match_reset_hook)(void) __attribute__((unused)) = NULL;
/* g_fx_explosion_hook -- presentation only, never simulation: local_game.h's explode_splash calls
 * it once per detonation so a client can draw the fireball. NULL (server, headless tests, any build
 * with nothing to draw) = exactly the old behaviour. */
typedef void (*PhysExplosionFxHook)(float x, float y, float z, float radius, int weapon);
static PhysExplosionFxHook g_fx_explosion_hook __attribute__((unused)) = NULL;
/* g_vehicle_blast_hook -- a car's burn ladder ran out (local_game.h buggy_tick_all). 1 = the host blows this one up itself
 * (BIG_O's street cars: bigo_cars.c), 0 / NULL = the ordinary explode_splash. */
typedef int (*PhysVehicleBlastHook)(int slot);
static PhysVehicleBlastHook g_vehicle_blast_hook __attribute__((unused)) = NULL;

// phys_set_custom_level_materials loads the level's own small material-shading table (S459-16) --
// call this BEFORE phys_set_custom_level so material_idx values passed to that call can already be
// validated/clamped against a real, current g_custom_level_material_count. Names are real, plain
// ASCII identifiers (brick/concrete/wood/metal/...), matched against apps/lobby's own static
// ProcTexture globals by name at render time -- see draw_map's own material-texture lookup.
static inline void phys_set_custom_level_materials(const char names[][CUSTOM_LEVEL_MATERIAL_NAME_LEN],
                                                     const char shaders[][CUSTOM_LEVEL_MATERIAL_NAME_LEN],
                                                     const float *specular, const float *shininess,
                                                     const float *friction, int count) {
    int n = count > CUSTOM_LEVEL_MAX_MATERIALS ? CUSTOM_LEVEL_MAX_MATERIALS : count;
    for (int i = 0; i < n; i++) {
        snprintf(g_custom_level_material_name[i], CUSTOM_LEVEL_MATERIAL_NAME_LEN, "%s", names[i]);
        snprintf(g_custom_level_material_shader[i], CUSTOM_LEVEL_MATERIAL_NAME_LEN, "%s", (shaders && shaders[i][0]) ? shaders[i] : "standard");
        g_custom_level_material_specular[i] = specular[i];
        g_custom_level_material_shininess[i] = shininess[i];
        // friction == NULL is a real, valid caller (a pre-S478b call site that hasn't been
        // updated to pass friction yet) -- falls back to the same 0.30 baseline
        // packages/world/level_boxes.h's own parser defaults an absent JSON "friction" key to,
        // so an un-migrated caller behaves identically to an un-migrated level export.
        g_custom_level_material_friction[i] = friction ? friction[i] : 0.30f;
    }
    g_custom_level_material_count = n;
}

#define GARAGE_KILL_Y -30.0f
#define GARAGE_BOUNDS_X 70.0f
#define GARAGE_BOUNDS_Z 70.0f

#define STADIUM_KILL_Y -140.0f
#define STADIUM_BOUNDS_X 1120.0f
#define STADIUM_BOUNDS_Z 1120.0f
#define STADIUM_TERRAIN_W 140
#define STADIUM_TERRAIN_H 140
#define STADIUM_CELL 14.0f
#define STADIUM_ORIGIN_X (-(STADIUM_TERRAIN_W * STADIUM_CELL * 0.5f))
#define STADIUM_ORIGIN_Z (-(STADIUM_TERRAIN_H * STADIUM_CELL * 0.5f))

#define VOXWORLD_KILL_Y -180.0f
#define VOXWORLD_TERRAIN_W 160
#define VOXWORLD_TERRAIN_H 96
#define VOXWORLD_CELL 18.0f
#define VOXWORLD_ORIGIN_X (-(VOXWORLD_TERRAIN_W * VOXWORLD_CELL * 0.5f))
#define VOXWORLD_ORIGIN_Z (-(VOXWORLD_TERRAIN_H * VOXWORLD_CELL * 0.5f))
#define VOXWORLD_LENGTH 2600.0f
#define VOXWORLD_HALF_LENGTH (VOXWORLD_LENGTH * 0.5f)
#define VOXWORLD_WIDTH 1400.0f
#define VOXWORLD_HALF_WIDTH (VOXWORLD_WIDTH * 0.5f)
#define VOXWORLD_BOUNDS_X (VOXWORLD_HALF_LENGTH + 250.0f)
#define VOXWORLD_BOUNDS_Z (VOXWORLD_HALF_WIDTH + 220.0f)
#define VOXWORLD_BASE_RED_X -1040.0f
#define VOXWORLD_BASE_BLUE_X 1040.0f
#define VOXWORLD_BASE_Z 0.0f
#define VOXWORLD_HELI_RED_X (VOXWORLD_BASE_RED_X - 24.0f)
#define VOXWORLD_HELI_RED_Z 34.0f
#define VOXWORLD_HELI_BLUE_X (-VOXWORLD_HELI_RED_X)
#define VOXWORLD_HELI_BLUE_Z (-VOXWORLD_HELI_RED_Z)
#define VOXWORLD_HELI_GROUNDED_OFFSET 1.3f
#define DUST_KILL_Y -90.0f
#define DUST_TERRAIN_W 92
#define DUST_TERRAIN_H 92
#define DUST_CELL 12.0f
#define DUST_ORIGIN_X (-(DUST_TERRAIN_W * DUST_CELL * 0.5f))
#define DUST_ORIGIN_Z (-(DUST_TERRAIN_H * DUST_CELL * 0.5f))
#define DUST_BOUNDS_X 560.0f
#define DUST_BOUNDS_Z 540.0f
#define DUST_ATTACK_SPAWN_X -430.0f
#define DUST_ATTACK_SPAWN_Z -210.0f
#define DUST_DEFEND_SPAWN_X 420.0f
#define DUST_DEFEND_SPAWN_Z 200.0f
#define DUST_MID_X 0.0f
#define DUST_MID_Z 0.0f
#define DUST_UNDERPASS_X 10.0f
#define DUST_UNDERPASS_Z -170.0f
#define DUST_A_SITE_X 250.0f
#define DUST_A_SITE_Z -140.0f
#define DUST_B_SITE_X 270.0f
#define DUST_B_SITE_Z 170.0f
#define DUST_BRIDGE_X 20.0f
#define DUST_BRIDGE_Z -20.0f

#define TANKER_KILL_Y -70.0f
#define TANKER_BOUNDS_X 360.0f
#define TANKER_BOUNDS_Z 240.0f
#define STORY_CAVE_KILL_Y -80.0f
#define STORY_CAVE_BOUNDS_X 120.0f
#define STORY_CAVE_BOUNDS_Z 1360.0f
#define POO_POO_ISLAND_KILL_Y -110.0f
#define POO_POO_ISLAND_TERRAIN_W 172
#define POO_POO_ISLAND_TERRAIN_H 172
#define POO_POO_ISLAND_CELL 14.0f
#define POO_POO_ISLAND_ORIGIN_X (-(POO_POO_ISLAND_TERRAIN_W * POO_POO_ISLAND_CELL * 0.5f))
#define POO_POO_ISLAND_ORIGIN_Z (-(POO_POO_ISLAND_TERRAIN_H * POO_POO_ISLAND_CELL * 0.5f))
#define POO_POO_ISLAND_BOUNDS_X 1240.0f
#define POO_POO_ISLAND_BOUNDS_Z 1240.0f

#define GARAGE_PORTAL_X 0.0f
#define GARAGE_PORTAL_Y 6.0f
#define GARAGE_PORTAL_Z 56.0f
#define GARAGE_PORTAL_RADIUS 6.0f
#define GARAGE_VOX_PORTAL_X 48.0f
#define GARAGE_VOX_PORTAL_Y 6.0f
#define GARAGE_VOX_PORTAL_Z 0.0f
#define GARAGE_VOX_PORTAL_RADIUS 6.5f
#define GARAGE_DUST_PORTAL_X -48.0f
#define GARAGE_DUST_PORTAL_Y 6.0f
#define GARAGE_DUST_PORTAL_Z -12.0f
#define GARAGE_DUST_PORTAL_RADIUS 6.0f
#define GARAGE_TANKER_PORTAL_X -48.0f
#define GARAGE_TANKER_PORTAL_Y 6.0f
#define GARAGE_TANKER_PORTAL_Z 0.0f
#define GARAGE_TANKER_PORTAL_RADIUS 6.0f
#define GARAGE_POO_POO_PORTAL_X 52.0f
#define GARAGE_POO_POO_PORTAL_Y 6.0f
#define GARAGE_POO_POO_PORTAL_Z -24.0f
#define GARAGE_POO_POO_PORTAL_RADIUS 6.5f
#define STADIUM_PORTAL_X 0.0f
#define STADIUM_PORTAL_Y 2.0f
#define STADIUM_PORTAL_Z 0.0f
#define STADIUM_PORTAL_RADIUS 16.0f
#define STADIUM_EDGE_PORTAL_X 406.0f
#define STADIUM_EDGE_PORTAL_Y 2.0f
#define STADIUM_EDGE_PORTAL_Z 0.0f
#define STADIUM_EDGE_PORTAL_RADIUS 14.0f
#define STADIUM_EDGE_TELEPORT_X -360.0f
#define STADIUM_EDGE_TELEPORT_Y 2.0f
#define STADIUM_EDGE_TELEPORT_Z 0.0f
#define VOXWORLD_PORTAL_X -360.0f
#define VOXWORLD_PORTAL_Y 2.0f
#define VOXWORLD_PORTAL_Z 0.0f
#define VOXWORLD_PORTAL_RADIUS 16.0f
#define DUST_PORTAL_X -470.0f
#define DUST_PORTAL_Y 6.0f
#define DUST_PORTAL_Z -210.0f
#define DUST_PORTAL_RADIUS 14.0f
#define TANKER_PORTAL_X 292.0f
#define TANKER_PORTAL_Y 6.0f
#define TANKER_PORTAL_Z 0.0f
#define TANKER_PORTAL_RADIUS 13.0f
#define POO_POO_ISLAND_PORTAL_X -880.0f
#define POO_POO_ISLAND_PORTAL_Y 7.0f
#define POO_POO_ISLAND_PORTAL_Z -160.0f
#define POO_POO_ISLAND_PORTAL_RADIUS 14.0f
#define PORTAL_ID_GARAGE_EXIT 0
#define PORTAL_ID_STADIUM_TO_VOXWORLD 1
#define PORTAL_ID_VOXWORLD_TO_STADIUM 2
#define PORTAL_ID_GARAGE_TO_VOXWORLD 3
#define PORTAL_ID_GARAGE_TO_DUST 4
#define PORTAL_ID_DUST_TO_GARAGE 5
#define PORTAL_ID_GARAGE_TO_TANKER 6
#define PORTAL_ID_TANKER_TO_GARAGE 7
#define PORTAL_ID_GARAGE_TO_POO_POO_ISLAND 8
#define PORTAL_ID_POO_POO_ISLAND_TO_GARAGE 9

#define POO_POO_HUB_X -280.0f
#define POO_POO_HUB_Z -90.0f
#define POO_POO_MARINA_X -610.0f
#define POO_POO_MARINA_Z -320.0f
#define POO_POO_LIGHTHOUSE_X 760.0f
#define POO_POO_LIGHTHOUSE_Z -520.0f
#define POO_POO_VOLCANO_X 640.0f
#define POO_POO_VOLCANO_Z 560.0f
#define POO_POO_BEACH_X -760.0f
#define POO_POO_BEACH_Z 310.0f

typedef struct {
    float x;
    float y;
    float z;
    const char *label;
} VehiclePad;

typedef struct {
    float x;
    float z;
    const char *label;
} VoxRouteAnchor;

typedef struct {
    float x, y, z;
    float scale;
    float yaw;
    float tint;
} BushProp;

static const VehiclePad garage_vehicle_pads[] = {
    {-30.0f, 0.0f, -30.0f, "FOXBODY '93"},
    {0.0f, 0.0f, -30.0f, "LANDSHIP"},
    {30.0f, 0.0f, -30.0f, "RESERVED"}
};

static const Vec2 voxworld_spawn_points_red[] = {
    {-1120.0f, -90.0f}, {-1090.0f, 90.0f}, {-980.0f, 0.0f},
    {-940.0f, -220.0f}, {-940.0f, 220.0f}, {-1180.0f, 0.0f}
};
static const Vec2 voxworld_spawn_points_blue[] = {
    {1120.0f, -90.0f}, {1090.0f, 90.0f}, {980.0f, 0.0f},
    {940.0f, -220.0f}, {940.0f, 220.0f}, {1180.0f, 0.0f}
};
static const Vec2 voxworld_spawn_points_ffa[] = {
    {-700.0f, -180.0f}, {-600.0f, 150.0f}, {-320.0f, 260.0f}, {-260.0f, -250.0f},
    {-40.0f, -200.0f}, {20.0f, 220.0f}, {260.0f, -260.0f}, {320.0f, 230.0f},
    {580.0f, -190.0f}, {690.0f, 170.0f}, {-170.0f, 470.0f}, {190.0f, -470.0f}
};
static const VehiclePad voxworld_vehicle_pads[] = {
    {-1000.0f, 0.0f, -85.0f, "RED WARTHOG"},
    {-1015.0f, 0.0f, 105.0f, "RED GHOST"},
    {1000.0f, 0.0f, 85.0f, "BLUE WARTHOG"},
    {1015.0f, 0.0f, -105.0f, "BLUE GHOST"}
};
static const Vec2 voxworld_flag_home_red = {-1080.0f, 0.0f};
static const Vec2 voxworld_flag_home_blue = {1080.0f, 0.0f};
static const Vec2 voxworld_teleporters[] = {
    {-1015.0f, 180.0f}, {1015.0f, -180.0f}
};
static const Vec2 voxworld_teleport_destinations[] = {
    {-120.0f, 470.0f}, {120.0f, -470.0f}
};
static const VoxRouteAnchor voxworld_route_anchors[] = {
    {0.0f, 0.0f, "CENTER LANE"},
    {0.0f, -500.0f, "LEFT CAVE CUT"},
    {0.0f, 500.0f, "RIGHT CLIFF SHELF"},
    {VOXWORLD_BASE_RED_X, 0.0f, "RED BASE"},
    {VOXWORLD_BASE_BLUE_X, 0.0f, "BLUE BASE"}
};

static const Vec2 dust_spawn_points_attack[] = {
    {-455.0f, -250.0f}, {-445.0f, -190.0f}, {-390.0f, -225.0f},
    {-360.0f, -165.0f}, {-330.0f, -260.0f}, {-300.0f, -200.0f}
};
static const Vec2 dust_spawn_points_defend[] = {
    {470.0f, 250.0f}, {450.0f, 180.0f}, {390.0f, 210.0f},
    {365.0f, 140.0f}, {330.0f, 260.0f}, {300.0f, 180.0f}
};
static const Vec2 dust_spawn_points_dm[] = {
    {-430.0f, -210.0f}, {-290.0f, -150.0f}, {-180.0f, -190.0f}, {-90.0f, -70.0f},
    {40.0f, -210.0f}, {120.0f, -20.0f}, {210.0f, -140.0f}, {290.0f, -10.0f},
    {-210.0f, 180.0f}, {-60.0f, 140.0f}, {110.0f, 200.0f}, {260.0f, 170.0f}
};
static const Vec2 tanker_spawn_points_dm[] = {
    {-260.0f, 0.0f}, {-210.0f, -90.0f}, {-205.0f, 92.0f}, {-120.0f, -140.0f},
    {-110.0f, 140.0f}, {-30.0f, -72.0f}, {-20.0f, 82.0f}, {80.0f, -155.0f},
    {90.0f, 155.0f}, {150.0f, -30.0f}, {155.0f, 35.0f}, {220.0f, 0.0f}
};
static const Vec2 tanker_spawn_points_red[] = {
    {-265.0f, -92.0f}, {-258.0f, 88.0f}, {-225.0f, 0.0f},
    {-190.0f, -130.0f}, {-185.0f, 128.0f}, {-150.0f, 0.0f}
};
static const Vec2 tanker_spawn_points_blue[] = {
    {265.0f, 92.0f}, {258.0f, -88.0f}, {225.0f, 0.0f},
    {190.0f, 130.0f}, {185.0f, -128.0f}, {150.0f, 0.0f}
};
static const Vec2 stadium_spawn_points_dm[] = {
    {-280.0f, -170.0f}, {-280.0f, 170.0f}, {-210.0f, -250.0f}, {-210.0f, 250.0f},
    {-120.0f, -180.0f}, {-120.0f, 180.0f}, {0.0f, -250.0f}, {0.0f, 250.0f},
    {120.0f, -180.0f}, {120.0f, 180.0f}, {210.0f, -250.0f}, {210.0f, 250.0f}
};
static const Vec2 stadium_spawn_points_red[] = {
    {-325.0f, -165.0f}, {-315.0f, 165.0f}, {-280.0f, 0.0f},
    {-240.0f, -245.0f}, {-240.0f, 245.0f}, {-190.0f, 0.0f}
};
static const Vec2 stadium_spawn_points_blue[] = {
    {325.0f, 165.0f}, {315.0f, -165.0f}, {280.0f, 0.0f},
    {240.0f, 245.0f}, {240.0f, -245.0f}, {190.0f, 0.0f}
};
static const VoxRouteAnchor dust_route_anchors[] = {
    {DUST_MID_X, DUST_MID_Z, "MID"},
    {DUST_UNDERPASS_X, DUST_UNDERPASS_Z, "UNDERPASS"},
    {DUST_BRIDGE_X, DUST_BRIDGE_Z, "BRIDGE"},
    {DUST_A_SITE_X, DUST_A_SITE_Z, "A SITE"},
    {DUST_B_SITE_X, DUST_B_SITE_Z, "B SITE"}
};
static const VoxRouteAnchor dust_objective_anchors[] = {
    {DUST_A_SITE_X, DUST_A_SITE_Z, "ALPHA"},
    {DUST_B_SITE_X, DUST_B_SITE_Z, "BRAVO"}
};
static const Vec2 poo_poo_island_spawn_points_red[] = {
    {-430.0f, -130.0f}, {-360.0f, -40.0f}, {-290.0f, -170.0f},
    {-520.0f, -260.0f}, {-660.0f, -320.0f}, {-760.0f, -220.0f}
};
static const Vec2 poo_poo_island_spawn_points_blue[] = {
    {500.0f, 420.0f}, {620.0f, 520.0f}, {760.0f, 470.0f},
    {760.0f, 340.0f}, {880.0f, 260.0f}, {580.0f, 300.0f}
};
static const Vec2 poo_poo_island_spawn_points_dm[] = {
    {-520.0f, -140.0f}, {-360.0f, -80.0f}, {-250.0f, -250.0f}, {-150.0f, 130.0f},
    {-720.0f, 230.0f}, {-810.0f, -340.0f}, {-610.0f, -330.0f}, {-100.0f, -20.0f},
    {140.0f, 180.0f}, {360.0f, 340.0f}, {620.0f, 560.0f}, {820.0f, -420.0f},
    {760.0f, 180.0f}, {540.0f, -120.0f}
};
static const VoxRouteAnchor poo_poo_island_route_anchors[] = {
    {-560.0f, -210.0f, "HUB LOOP WEST"},
    {-120.0f, -60.0f, "HUB LOOP EAST"},
    {240.0f, 160.0f, "GREEN BELT"},
    {510.0f, 340.0f, "VOLCANO APPROACH"},
    {770.0f, -210.0f, "COASTAL ROAD"},
    {-390.0f, 250.0f, "BEACH LOOP"}
};
static const VoxRouteAnchor poo_poo_island_landmark_anchors[] = {
    {POO_POO_HUB_X, POO_POO_HUB_Z, "TOWN PLAZA"},
    {POO_POO_MARINA_X, POO_POO_MARINA_Z, "MARINA"},
    {POO_POO_BEACH_X, POO_POO_BEACH_Z, "BEACH"},
    {POO_POO_LIGHTHOUSE_X, POO_POO_LIGHTHOUSE_Z, "LIGHTHOUSE"},
    {POO_POO_VOLCANO_X, POO_POO_VOLCANO_Z, "VOLCANO"}
};
static const VoxRouteAnchor poo_poo_island_hub_anchors[] = {
    {-350.0f, -120.0f, "TOWN NORTH"},
    {-300.0f, -180.0f, "FOUNTAIN PLAZA"},
    {-440.0f, -150.0f, "MARKET STREET"}
};
static const VoxRouteAnchor poo_poo_island_scenic_anchors[] = {
    {-800.0f, 320.0f, "RESORT BEACH"},
    {760.0f, -520.0f, "LIGHTHOUSE POINT"},
    {620.0f, 560.0f, "VOLCANO RIDGE"}
};
static const VoxRouteAnchor poo_poo_island_activity_anchors[] = {
    {-620.0f, -310.0f, "MARINA PAD"},
    {-160.0f, 30.0f, "LAKE ROUTE"},
    {300.0f, 220.0f, "HILL TRAIL"},
    {470.0f, 480.0f, "VOLCANO TRAIL"}
};

#define MAX_VOXWORLD_BUSHES 256
#define VOXWORLD_BUSH_DENSITY 1.0f
static BushProp g_voxworld_bushes[MAX_VOXWORLD_BUSHES];
static int g_voxworld_bush_count = 0;
static int g_voxworld_bushes_ready = 0;

float phys_rand_f() { return ((float)(rand()%1000)/500.0f) - 1.0f; }

static int g_phys_game_mode = MODE_DEATHMATCH;
static inline int phys_team_mode_enabled(void) {
    return g_phys_game_mode == MODE_TDM || g_phys_game_mode == MODE_CTF || g_phys_game_mode == MODE_TDMB || g_phys_game_mode == MODE_TDMO || g_phys_game_mode == MODE_CTFB || g_phys_game_mode == MODE_CTFO ||
           g_phys_game_mode == MODE_APOC || g_phys_game_mode == MODE_VIP;   /* PROTECT THE VIP: no friendly fire (vip_director.h) */
}

static inline int phys_is_friendly(const PlayerState *a, const PlayerState *b) {
    if (!a || !b) return 0;
    if (!phys_team_mode_enabled()) return 0;
    return a->team_id >= 0 && a->team_id == b->team_id;
}

static TerrainHeightfield g_scene_terrain;

static const Vec2 stadium_rally_loop[] = {
    {680.0f, -180.0f},
    {620.0f, 250.0f},
    {360.0f, 610.0f},
    {-90.0f, 700.0f},
    {-430.0f, 560.0f},
    {-690.0f, 250.0f},
    {-720.0f, -210.0f},
    {-500.0f, -600.0f},
    {-120.0f, -730.0f},
    {300.0f, -640.0f},
    {620.0f, -420.0f}
};

static inline float vox_hash_noise(float x, float z) {
    return sinf(x * 0.00431f + z * 0.00711f) * cosf(z * 0.00377f - x * 0.00623f);
}

static inline float stadium_height_at(float x, float z) {
    if (g_scene_terrain.active && g_scene_terrain.heights) {
        return terrain_sample_height(&g_scene_terrain, x, z);
    }
    return 0.0f;
}

static inline float stadium_point_to_segment_dist(float px, float pz, float ax, float az, float bx, float bz) {
    float vx = bx - ax;
    float vz = bz - az;
    float wx = px - ax;
    float wz = pz - az;
    float vv = vx * vx + vz * vz;
    float t = (vv > 0.0001f) ? ((wx * vx + wz * vz) / vv) : 0.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float cx = ax + vx * t;
    float cz = az + vz * t;
    float dx = px - cx;
    float dz = pz - cz;
    return sqrtf(dx * dx + dz * dz);
}

static inline float stadium_road_distance(float x, float z) {
    float best = 1e9f;
    int count = (int)(sizeof(stadium_rally_loop) / sizeof(stadium_rally_loop[0]));
    for (int i = 0; i < count; i++) {
        int next = (i + 1) % count;
        float d = stadium_point_to_segment_dist(
            x, z,
            stadium_rally_loop[i].x, stadium_rally_loop[i].y,
            stadium_rally_loop[next].x, stadium_rally_loop[next].y
        );
        if (d < best) best = d;
    }
    return best;
}

static inline float stadium_track_weight_at(float x, float z) {
    const float road_half_width = 64.0f;
    const float shoulder_width = 86.0f;
    float d = stadium_road_distance(x, z);
    if (d >= shoulder_width) return 0.0f;
    float t = 1.0f - (d - road_half_width) / (shoulder_width - road_half_width);
    if (d <= road_half_width) t = 1.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

static inline void vox_terrain_stamp(TerrainHeightfield *t, float cx, float cz, float radius, float target_h, float blend) {
    if (!t || !t->heights || radius <= 0.0f) return;
    float minx = cx - radius;
    float maxx = cx + radius;
    float minz = cz - radius;
    float maxz = cz + radius;
    int gx0 = (int)((minx - t->origin_x) / t->cell_size); if (gx0 < 0) gx0 = 0;
    int gz0 = (int)((minz - t->origin_z) / t->cell_size); if (gz0 < 0) gz0 = 0;
    int gx1 = (int)((maxx - t->origin_x) / t->cell_size); if (gx1 > t->width - 1) gx1 = t->width - 1;
    int gz1 = (int)((maxz - t->origin_z) / t->cell_size); if (gz1 > t->height - 1) gz1 = t->height - 1;
    for (int gz = gz0; gz <= gz1; gz++) {
        for (int gx = gx0; gx <= gx1; gx++) {
            float wx = t->origin_x + gx * t->cell_size;
            float wz = t->origin_z + gz * t->cell_size;
            float dx = wx - cx;
            float dz = wz - cz;
            float dist = sqrtf(dx * dx + dz * dz);
            if (dist > radius) continue;
            float falloff = 1.0f - (dist / radius);
            falloff = falloff * falloff * (3.0f - 2.0f * falloff);
            float cur = terrain_get_height(t, gx, gz);
            float target = cur + (target_h - cur) * blend * falloff;
            terrain_set_height(t, gx, gz, target);
        }
    }
}

static inline void vox_terrain_smooth(TerrainHeightfield *t, int passes, float alpha) {
    if (!t || !t->heights || passes <= 0) return;
    int n = t->width * t->height;
    float *scratch = (float*)malloc(sizeof(float) * (size_t)n);
    if (!scratch) return;
    for (int pass = 0; pass < passes; pass++) {
        for (int gz = 0; gz < t->height; gz++) {
            for (int gx = 0; gx < t->width; gx++) {
                float sum = 0.0f;
                int cnt = 0;
                for (int dz = -1; dz <= 1; dz++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        int sx = gx + dx; if (sx < 0) sx = 0; if (sx > t->width - 1) sx = t->width - 1;
                        int sz = gz + dz; if (sz < 0) sz = 0; if (sz > t->height - 1) sz = t->height - 1;
                        sum += terrain_get_height(t, sx, sz);
                        cnt++;
                    }
                }
                float cur = terrain_get_height(t, gx, gz);
                float avg = (cnt > 0) ? (sum / (float)cnt) : cur;
                scratch[gz * t->width + gx] = cur + (avg - cur) * alpha;
            }
        }
        for (int gz = 0; gz < t->height; gz++) {
            for (int gx = 0; gx < t->width; gx++) {
                terrain_set_height(t, gx, gz, scratch[gz * t->width + gx]);
            }
        }
    }
    free(scratch);
}

static inline void voxworld_add_box(float x, float y, float z, float w, float h, float d) {
    if (map_geo_voxworld_count >= CITY_MAX_BOXES) return;
    map_geo_voxworld[map_geo_voxworld_count++] = (Box){x, y, z, w, h, d};
}

static inline float voxworld_height_at(float x, float z) {
    if (g_scene_terrain.active && g_scene_terrain.heights) {
        return terrain_sample_height(&g_scene_terrain, x, z);
    }
    return 0.0f;
}

static inline float voxworld_base_roof_top_y(float base_x) {
    return voxworld_height_at(base_x, 0.0f) + 62.0f;
}

static inline float voxworld_heli_spawn_y(float base_x) {
    return voxworld_base_roof_top_y(base_x) + VOXWORLD_HELI_GROUNDED_OFFSET;
}

static inline void voxworld_add_stair_ramp(float x0, float z0, float x1, float z1,
                                           float width, float base_y, float rise, int steps) {
    if (steps < 2) steps = 2;
    float dx = x1 - x0;
    float dz = z1 - z0;
    float len = sqrtf(dx * dx + dz * dz);
    if (len < 0.1f) return;
    float dir_x = dx / len;
    float dir_z = dz / len;
    float step_len = len / (float)steps;
    float step_h = rise / (float)steps;
    for (int i = 0; i < steps; i++) {
        float t = ((float)i + 0.5f) / (float)steps;
        float cx = x0 + dir_x * (len * t);
        float cz = z0 + dir_z * (len * t);
        float cy = base_y + step_h * ((float)i + 0.5f);
        float box_w = (fabsf(dir_x) > fabsf(dir_z)) ? step_len : width;
        float box_d = (fabsf(dir_x) > fabsf(dir_z)) ? width : step_len;
        voxworld_add_box(cx, cy, cz, box_w + 1.0f, step_h + 0.5f, box_d + 1.0f);
    }
}

static inline void voxworld_build_base_geo(float base_x, int team_sign) {
    float front_x = base_x + (float)team_sign * 110.0f;
    float shell_h = voxworld_height_at(base_x, 0.0f);
    float front_h = voxworld_height_at(front_x, 0.0f);
    float roof_y = shell_h + 58.0f;
    float bay_y = shell_h + 18.0f;
    float room_y = shell_h + 24.0f;

    voxworld_add_box(base_x, shell_h + 8.0f, 0.0f, 170.0f, 16.0f, 150.0f);
    voxworld_add_box(base_x - (float)team_sign * 18.0f, room_y, 0.0f, 126.0f, 26.0f, 92.0f);
    voxworld_add_box(base_x, roof_y, 0.0f, 148.0f, 8.0f, 124.0f);
    voxworld_add_box(base_x - (float)team_sign * 62.0f, shell_h + 30.0f, -65.0f, 18.0f, 36.0f, 24.0f);
    voxworld_add_box(base_x - (float)team_sign * 62.0f, shell_h + 30.0f, 65.0f, 18.0f, 36.0f, 24.0f);

    voxworld_add_box(base_x + (float)team_sign * 34.0f, bay_y + 9.0f, -64.0f, 10.0f, 20.0f, 22.0f);
    voxworld_add_box(base_x + (float)team_sign * 34.0f, bay_y + 9.0f, 64.0f, 10.0f, 20.0f, 22.0f);
    voxworld_add_box(base_x + (float)team_sign * 68.0f, front_h + 10.0f, 0.0f, 38.0f, 14.0f, 64.0f);
    voxworld_add_box(base_x + (float)team_sign * 94.0f, front_h + 5.0f, -95.0f, 58.0f, 6.0f, 36.0f);
    voxworld_add_box(base_x + (float)team_sign * 94.0f, front_h + 5.0f, 95.0f, 58.0f, 6.0f, 36.0f);

    voxworld_add_box(base_x - (float)team_sign * 24.0f, shell_h + 44.0f, -10.0f, 14.0f, 26.0f, 44.0f);
    voxworld_add_box(base_x - (float)team_sign * 18.0f, shell_h + 53.0f, 0.0f, 42.0f, 8.0f, 34.0f);
    voxworld_add_box(base_x - (float)team_sign * 122.0f, shell_h + 22.0f, (float)team_sign * 165.0f, 34.0f, 20.0f, 52.0f);

    float back_x = base_x - (float)team_sign * 170.0f;
    float side_x = base_x - (float)team_sign * 114.0f;
    float rear_ground_h = voxworld_height_at(back_x, (float)team_sign * 128.0f);
    float side_mid_h = shell_h + 20.0f;
    float roof_edge_h = shell_h + 56.0f;

    voxworld_add_stair_ramp(back_x, (float)team_sign * 128.0f,
                            side_x, (float)team_sign * 128.0f,
                            28.0f,
                            rear_ground_h + 2.0f,
                            side_mid_h - (rear_ground_h + 2.0f),
                            5);
    voxworld_add_stair_ramp(side_x, (float)team_sign * 128.0f,
                            base_x - (float)team_sign * 62.0f, (float)team_sign * 78.0f,
                            24.0f,
                            side_mid_h,
                            (roof_edge_h - side_mid_h),
                            5);
    voxworld_add_stair_ramp(base_x - (float)team_sign * 62.0f, (float)team_sign * 78.0f,
                            base_x - (float)team_sign * 28.0f, (float)team_sign * 42.0f,
                            20.0f,
                            roof_edge_h,
                            (voxworld_base_roof_top_y(base_x) - roof_edge_h),
                            3);
}

static inline void init_voxworld_bloodgulch_geo(void) {
    if (map_geo_voxworld_init) return;
    map_geo_voxworld_init = 1;
    map_geo_voxworld_count = 0;

    voxworld_add_box(0.0f, -8.0f, 0.0f, 3400.0f, 10.0f, 2200.0f);
    voxworld_add_box(0.0f, 110.0f, VOXWORLD_BOUNDS_Z, 3400.0f, 260.0f, 16.0f);
    voxworld_add_box(0.0f, 110.0f, -VOXWORLD_BOUNDS_Z, 3400.0f, 260.0f, 16.0f);
    voxworld_add_box(VOXWORLD_BOUNDS_X, 110.0f, 0.0f, 16.0f, 260.0f, 2200.0f);
    voxworld_add_box(-VOXWORLD_BOUNDS_X, 110.0f, 0.0f, 16.0f, 260.0f, 2200.0f);

    voxworld_build_base_geo(VOXWORLD_BASE_RED_X, +1);
    voxworld_build_base_geo(VOXWORLD_BASE_BLUE_X, -1);

    for (int i = -2; i <= 2; i++) {
        float cx = (float)i * 280.0f;
        float cz = (i % 2 == 0) ? -120.0f : 120.0f;
        float cy = voxworld_height_at(cx, cz) + 8.0f;
        voxworld_add_box(cx, cy, cz, 42.0f, 16.0f, 36.0f);
    }
    for (int i = 0; i < 4; i++) {
        float side = (i < 2) ? -1.0f : 1.0f;
        float x = (i % 2 == 0) ? -380.0f : 380.0f;
        float z = side * 500.0f;
        float y = voxworld_height_at(x, z) + 10.0f;
        voxworld_add_box(x, y, z, 52.0f, 20.0f, 26.0f);
    }
    printf("[VOXWORLD] authored geo boxes=%d\n", map_geo_voxworld_count);
}

static inline float dust_height_at(float x, float z) {
    if (g_scene_terrain.active && g_scene_terrain.heights) {
        return terrain_sample_height(&g_scene_terrain, x, z);
    }
    return 0.0f;
}

static inline void dust_add_box(float x, float y, float z, float w, float h, float d) {
    if (map_geo_dust_count >= CITY_MAX_BOXES) return;
    map_geo_dust[map_geo_dust_count++] = (Box){x, y, z, w, h, d};
}

static inline void add_geo_stair_ramp(float x0, float z0, float x1, float z1,
                                      float width, float base_y, float rise, int steps) {
    if (steps < 2) steps = 2;
    float dx = x1 - x0;
    float dz = z1 - z0;
    float len = sqrtf(dx * dx + dz * dz);
    if (len < 0.1f) return;
    float dir_x = dx / len;
    float dir_z = dz / len;
    float step_len = len / (float)steps;
    float step_h = rise / (float)steps;
    for (int i = 0; i < steps; i++) {
        float t = ((float)i + 0.5f) / (float)steps;
        float cx = x0 + dir_x * (len * t);
        float cz = z0 + dir_z * (len * t);
        float cy = base_y + step_h * ((float)i + 0.5f);
        float box_w = (fabsf(dir_x) > fabsf(dir_z)) ? step_len : width;
        float box_d = (fabsf(dir_x) > fabsf(dir_z)) ? width : step_len;
        dust_add_box(cx, cy, cz, box_w + 1.0f, step_h + 0.4f, box_d + 1.0f);
    }
}

static inline void init_dust_compound_geo(void) {
    if (map_geo_dust_init) return;
    map_geo_dust_init = 1;
    map_geo_dust_count = 0;

    dust_add_box(0.0f, -10.0f, 0.0f, 1400.0f, 12.0f, 1400.0f);
    dust_add_box(0.0f, 100.0f, DUST_BOUNDS_Z, 1400.0f, 220.0f, 14.0f);
    dust_add_box(0.0f, 100.0f, -DUST_BOUNDS_Z, 1400.0f, 220.0f, 14.0f);
    dust_add_box(DUST_BOUNDS_X, 100.0f, 0.0f, 14.0f, 220.0f, 1200.0f);
    dust_add_box(-DUST_BOUNDS_X, 100.0f, 0.0f, 14.0f, 220.0f, 1200.0f);

    float mid_h = dust_height_at(DUST_MID_X, DUST_MID_Z);
    float under_h = dust_height_at(DUST_UNDERPASS_X, DUST_UNDERPASS_Z);
    float a_h = dust_height_at(DUST_A_SITE_X, DUST_A_SITE_Z);
    float b_h = dust_height_at(DUST_B_SITE_X, DUST_B_SITE_Z);
    float bridge_h = dust_height_at(DUST_BRIDGE_X, DUST_BRIDGE_Z) + 24.0f;

    dust_add_box(-120.0f, mid_h + 7.0f, 0.0f, 26.0f, 14.0f, 250.0f);
    dust_add_box(120.0f, mid_h + 7.0f, -15.0f, 26.0f, 14.0f, 250.0f);
    dust_add_box(0.0f, mid_h + 6.0f, 115.0f, 220.0f, 12.0f, 20.0f);
    dust_add_box(-10.0f, mid_h + 8.0f, -98.0f, 210.0f, 16.0f, 20.0f);
    dust_add_box(-30.0f, mid_h + 8.0f, -8.0f, 40.0f, 16.0f, 40.0f);

    dust_add_box(20.0f, bridge_h, -20.0f, 240.0f, 10.0f, 46.0f);
    dust_add_box(-95.0f, bridge_h + 10.0f, -20.0f, 26.0f, 20.0f, 46.0f);
    dust_add_box(135.0f, bridge_h + 10.0f, -20.0f, 26.0f, 20.0f, 46.0f);
    add_geo_stair_ramp(-230.0f, -20.0f, -95.0f, -20.0f, 46.0f, mid_h + 1.0f, bridge_h - (mid_h + 1.0f), 5);
    add_geo_stair_ramp(260.0f, -20.0f, 135.0f, -20.0f, 46.0f, a_h + 2.0f, bridge_h - (a_h + 2.0f), 5);

    dust_add_box(-10.0f, under_h + 3.0f, -170.0f, 120.0f, 7.0f, 150.0f);
    dust_add_box(-85.0f, under_h + 13.0f, -170.0f, 14.0f, 28.0f, 130.0f);
    dust_add_box(75.0f, under_h + 13.0f, -170.0f, 14.0f, 28.0f, 130.0f);
    add_geo_stair_ramp(-35.0f, -240.0f, -35.0f, -98.0f, 34.0f, under_h + 1.0f, 17.0f, 5);
    add_geo_stair_ramp(35.0f, -240.0f, 35.0f, -98.0f, 34.0f, under_h + 1.0f, 17.0f, 5);

    dust_add_box(250.0f, a_h + 5.0f, -140.0f, 170.0f, 10.0f, 140.0f);
    dust_add_box(320.0f, a_h + 14.0f, -115.0f, 32.0f, 22.0f, 32.0f);
    dust_add_box(225.0f, a_h + 10.0f, -210.0f, 80.0f, 20.0f, 16.0f);
    add_geo_stair_ramp(130.0f, -135.0f, 190.0f, -140.0f, 44.0f, mid_h + 1.0f, (a_h - mid_h) + 8.0f, 4);

    dust_add_box(270.0f, b_h + 5.0f, 170.0f, 160.0f, 10.0f, 150.0f);
    dust_add_box(340.0f, b_h + 17.0f, 210.0f, 22.0f, 32.0f, 70.0f);
    dust_add_box(210.0f, b_h + 17.0f, 225.0f, 22.0f, 32.0f, 70.0f);
    dust_add_box(285.0f, b_h + 13.0f, 88.0f, 90.0f, 26.0f, 14.0f);
    add_geo_stair_ramp(135.0f, 105.0f, 190.0f, 145.0f, 36.0f, mid_h + 2.0f, (b_h - mid_h) + 7.0f, 4);

    dust_add_box(-410.0f, dust_height_at(-410.0f, -210.0f) + 8.0f, -210.0f, 120.0f, 14.0f, 90.0f);
    dust_add_box(410.0f, dust_height_at(410.0f, 190.0f) + 8.0f, 200.0f, 120.0f, 14.0f, 90.0f);
    dust_add_box(-230.0f, dust_height_at(-230.0f, -55.0f) + 9.0f, -55.0f, 18.0f, 18.0f, 90.0f);
    dust_add_box(240.0f, dust_height_at(240.0f, 35.0f) + 9.0f, 35.0f, 18.0f, 18.0f, 90.0f);

    printf("[DUST] authored geo boxes=%d ramp_steps=%d\n", map_geo_dust_count, 23);
}


static inline void tanker_add_box(float x, float y, float z, float w, float h, float d) {
    if (map_geo_tanker_count >= CITY_MAX_BOXES) return;
    map_geo_tanker[map_geo_tanker_count++] = (Box){x, y, z, w, h, d};
}

static inline int get_ctf_pedestal_anchor(int scene_id, int team_id,
                                          float *center_x, float *center_y, float *center_z,
                                          float *size_x, float *size_y, float *size_z,
                                          float *top_y,
                                          float *flag_x, float *flag_y, float *flag_z);

static inline void init_oil_tanker_geo(void) {
    if (map_geo_tanker_init) return;
    map_geo_tanker_init = 1;
    map_geo_tanker_count = 0;

    tanker_add_box(0.0f, -3.0f, 0.0f, 620.0f, 6.0f, 420.0f);
    tanker_add_box(0.0f, 2.0f, 0.0f, 560.0f, 4.0f, 220.0f);
    tanker_add_box(0.0f, 2.0f, -145.0f, 520.0f, 4.0f, 44.0f);
    tanker_add_box(0.0f, 2.0f, 145.0f, 520.0f, 4.0f, 44.0f);

    tanker_add_box(-190.0f, 8.0f, 0.0f, 170.0f, 4.0f, 72.0f);
    tanker_add_box(-100.0f, 8.0f, 0.0f, 24.0f, 4.0f, 72.0f);
    tanker_add_box(-145.0f, 11.0f, 0.0f, 18.0f, 2.0f, 72.0f);

    tanker_add_box(190.0f, 11.0f, 0.0f, 120.0f, 6.0f, 96.0f);
    tanker_add_box(210.0f, 17.0f, 0.0f, 70.0f, 6.0f, 54.0f);
    tanker_add_box(225.0f, 22.0f, 0.0f, 34.0f, 4.0f, 30.0f);

    tanker_add_box(-260.0f, 2.0f, -110.0f, 58.0f, 4.0f, 58.0f);
    tanker_add_box(-230.0f, 2.0f, 120.0f, 58.0f, 4.0f, 58.0f);
    tanker_add_box(-90.0f, 2.0f, -100.0f, 66.0f, 4.0f, 40.0f);
    tanker_add_box(-40.0f, 2.0f, 105.0f, 66.0f, 4.0f, 40.0f);
    tanker_add_box(70.0f, 2.0f, -112.0f, 58.0f, 4.0f, 58.0f);
    tanker_add_box(95.0f, 2.0f, 98.0f, 58.0f, 4.0f, 58.0f);

    tanker_add_box(0.0f, 4.0f, -195.0f, 620.0f, 8.0f, 6.0f);
    tanker_add_box(0.0f, 4.0f, 195.0f, 620.0f, 8.0f, 6.0f);
    tanker_add_box(-305.0f, 4.0f, 0.0f, 6.0f, 8.0f, 420.0f);
    tanker_add_box(305.0f, 4.0f, 0.0f, 6.0f, 8.0f, 420.0f);

    tanker_add_box(-260.0f, 7.0f, -65.0f, 16.0f, 8.0f, 50.0f);
    tanker_add_box(-260.0f, 8.0f, -45.0f, 16.0f, 10.0f, 30.0f);
    tanker_add_box(-230.0f, 7.0f, 65.0f, 16.0f, 8.0f, 50.0f);
    tanker_add_box(-230.0f, 8.0f, 45.0f, 16.0f, 10.0f, 30.0f);

    for (int team = 0; team <= 1; team++) {
        float cx = 0.0f, cy = 0.0f, cz = 0.0f;
        float sx = 0.0f, sy = 0.0f, sz = 0.0f;
        if (!get_ctf_pedestal_anchor(SCENE_OIL_TANKER, team,
                                     &cx, &cy, &cz,
                                     &sx, &sy, &sz,
                                     NULL,
                                     NULL, NULL, NULL)) {
            continue;
        }
        tanker_add_box(cx, cy, cz, sx, sy, sz);
    }

    printf("[OIL_TANKER] authored geo boxes=%d\n", map_geo_tanker_count);
}

static inline float poo_poo_island_height_at(float x, float z) {
    if (g_scene_terrain.active && g_scene_terrain.heights) {
        return terrain_sample_height(&g_scene_terrain, x, z);
    }
    return 0.0f;
}

static inline void poo_poo_island_add_box(float x, float y, float z, float w, float h, float d) {
    if (map_geo_poo_poo_island_count >= CITY_MAX_BOXES) return;
    map_geo_poo_poo_island[map_geo_poo_poo_island_count++] = (Box){x, y, z, w, h, d};
}

static inline void init_poo_poo_island_geo(void) {
    if (map_geo_poo_poo_island_init) return;
    map_geo_poo_poo_island_init = 1;
    map_geo_poo_poo_island_count = 0;

    poo_poo_island_add_box(0.0f, -20.0f, 0.0f, 3000.0f, 20.0f, 3000.0f);
    poo_poo_island_add_box(0.0f, 140.0f, POO_POO_ISLAND_BOUNDS_Z, 2800.0f, 320.0f, 16.0f);
    poo_poo_island_add_box(0.0f, 140.0f, -POO_POO_ISLAND_BOUNDS_Z, 2800.0f, 320.0f, 16.0f);
    poo_poo_island_add_box(POO_POO_ISLAND_BOUNDS_X, 140.0f, 0.0f, 16.0f, 320.0f, 2800.0f);
    poo_poo_island_add_box(-POO_POO_ISLAND_BOUNDS_X, 140.0f, 0.0f, 16.0f, 320.0f, 2800.0f);

    float town_h = poo_poo_island_height_at(POO_POO_HUB_X, POO_POO_HUB_Z);
    float marina_h = poo_poo_island_height_at(POO_POO_MARINA_X, POO_POO_MARINA_Z);
    float beach_h = poo_poo_island_height_at(POO_POO_BEACH_X, POO_POO_BEACH_Z);
    float lighthouse_h = poo_poo_island_height_at(POO_POO_LIGHTHOUSE_X, POO_POO_LIGHTHOUSE_Z);
    float volcano_h = poo_poo_island_height_at(POO_POO_VOLCANO_X, POO_POO_VOLCANO_Z);

    poo_poo_island_add_box(-320.0f, town_h + 4.0f, -140.0f, 190.0f, 8.0f, 130.0f);
    poo_poo_island_add_box(-250.0f, town_h + 8.0f, -190.0f, 70.0f, 18.0f, 52.0f);
    poo_poo_island_add_box(-390.0f, town_h + 8.0f, -170.0f, 56.0f, 18.0f, 48.0f);
    poo_poo_island_add_box(-245.0f, town_h + 7.0f, -95.0f, 54.0f, 16.0f, 44.0f);
    poo_poo_island_add_box(-345.0f, town_h + 7.0f, -78.0f, 52.0f, 16.0f, 42.0f);
    poo_poo_island_add_box(-300.0f, town_h + 3.6f, -135.0f, 26.0f, 7.2f, 26.0f);

    poo_poo_island_add_box(-610.0f, marina_h + 3.0f, -320.0f, 190.0f, 6.0f, 130.0f);
    poo_poo_island_add_box(-690.0f, marina_h + 2.5f, -370.0f, 24.0f, 5.0f, 110.0f);
    poo_poo_island_add_box(-640.0f, marina_h + 2.5f, -392.0f, 24.0f, 5.0f, 90.0f);
    poo_poo_island_add_box(-545.0f, marina_h + 2.5f, -370.0f, 22.0f, 5.0f, 100.0f);
    poo_poo_island_add_box(-560.0f, marina_h + 7.0f, -250.0f, 60.0f, 14.0f, 48.0f);

    poo_poo_island_add_box(-760.0f, beach_h + 0.9f, 310.0f, 210.0f, 1.8f, 130.0f);
    poo_poo_island_add_box(-850.0f, beach_h + 2.4f, 260.0f, 42.0f, 4.8f, 42.0f);
    poo_poo_island_add_box(-640.0f, beach_h + 2.8f, 350.0f, 44.0f, 5.6f, 44.0f);
    poo_poo_island_add_box(-530.0f, beach_h + 2.0f, 285.0f, 72.0f, 4.0f, 18.0f);

    poo_poo_island_add_box(760.0f, lighthouse_h + 22.0f, -520.0f, 30.0f, 44.0f, 30.0f);
    poo_poo_island_add_box(760.0f, lighthouse_h + 52.0f, -520.0f, 20.0f, 16.0f, 20.0f);
    poo_poo_island_add_box(760.0f, lighthouse_h + 60.0f, -520.0f, 28.0f, 4.0f, 28.0f);
    poo_poo_island_add_box(700.0f, lighthouse_h + 8.0f, -450.0f, 84.0f, 16.0f, 24.0f);

    poo_poo_island_add_box(640.0f, volcano_h + 35.0f, 560.0f, 170.0f, 70.0f, 170.0f);
    poo_poo_island_add_box(640.0f, volcano_h + 76.0f, 560.0f, 80.0f, 12.0f, 80.0f);
    poo_poo_island_add_box(640.0f, volcano_h + 82.0f, 560.0f, 42.0f, 4.0f, 42.0f);

    poo_poo_island_add_box(-80.0f, poo_poo_island_height_at(-80.0f, 80.0f) + 6.0f, 80.0f, 130.0f, 6.0f, 24.0f);
    poo_poo_island_add_box(55.0f, poo_poo_island_height_at(55.0f, 140.0f) + 7.0f, 140.0f, 26.0f, 14.0f, 130.0f);
    poo_poo_island_add_box(560.0f, poo_poo_island_height_at(560.0f, 120.0f) + 8.0f, 120.0f, 180.0f, 16.0f, 24.0f);

    printf("[POO_POO_ISLAND] authored geo boxes=%d landmarks=%d routes=%d scenic=%d\n",
           map_geo_poo_poo_island_count,
           (int)(sizeof(poo_poo_island_landmark_anchors) / sizeof(VoxRouteAnchor)),
           (int)(sizeof(poo_poo_island_route_anchors) / sizeof(VoxRouteAnchor)),
           (int)(sizeof(poo_poo_island_scenic_anchors) / sizeof(VoxRouteAnchor)));
}

static inline void story_cave_add_box(float x, float y, float z, float w, float h, float d) {
    if (map_geo_story_cave_count >= CITY_MAX_BOXES) return;
    map_geo_story_cave[map_geo_story_cave_count++] = (Box){x, y, z, w, h, d};
}

static inline void init_story_cave_geo(void) {
    if (map_geo_story_cave_init) return;
    map_geo_story_cave_init = 1;
    map_geo_story_cave_count = 0;

    story_cave_add_box(0.0f, -8.0f, 0.0f, 220.0f, 8.0f, 2600.0f);
    story_cave_add_box(0.0f, 29.0f, 0.0f, 220.0f, 8.0f, 2600.0f);
    story_cave_add_box(110.0f, 11.0f, 0.0f, 6.0f, 38.0f, 2600.0f);
    story_cave_add_box(-110.0f, 11.0f, 0.0f, 6.0f, 38.0f, 2600.0f);
    story_cave_add_box(0.0f, 11.0f, 1305.0f, 220.0f, 38.0f, 8.0f);
    story_cave_add_box(0.0f, 11.0f, -1305.0f, 220.0f, 38.0f, 8.0f);

    story_cave_add_box(-46.0f, 2.0f, -980.0f, 72.0f, 20.0f, 96.0f);
    story_cave_add_box(48.0f, 2.0f, -620.0f, 82.0f, 20.0f, 110.0f);
    story_cave_add_box(-44.0f, 2.0f, -260.0f, 72.0f, 20.0f, 102.0f);
    story_cave_add_box(48.0f, 2.0f, 120.0f, 84.0f, 20.0f, 116.0f);
    story_cave_add_box(-50.0f, 2.0f, 480.0f, 78.0f, 20.0f, 100.0f);
    story_cave_add_box(48.0f, 2.0f, 830.0f, 80.0f, 20.0f, 110.0f);

    story_cave_add_box(0.0f, 5.0f, -710.0f, 38.0f, 10.0f, 36.0f);
    story_cave_add_box(0.0f, 5.0f, -160.0f, 38.0f, 10.0f, 36.0f);
    story_cave_add_box(0.0f, 5.0f, 360.0f, 38.0f, 10.0f, 36.0f);
    story_cave_add_box(0.0f, 6.0f, 1090.0f, 76.0f, 12.0f, 44.0f);
    printf("[STORY_CAVE] authored geo boxes=%d\n", map_geo_story_cave_count);
}

static int phys_scene_id = SCENE_STADIUM;
static TerrainHeightfield g_scene_terrain = {0};
static int g_last_ground_source_terrain = 0;
static int g_scene_terrain_scene_id = -1;
static inline void init_voxworld_bloodgulch_terrain(void);
static inline void init_dust_compound_terrain(void);
static inline void init_dust_compound_geo(void);
static inline void init_oil_tanker_geo(void);
static inline void voxworld_build_bushes(void);

/* ---- SCENE_CITY (restored 2026-10-02, card T62892945) -------------------------------------------
 * The procedural cityscape from before the 2026-02-14 "Update physics.h/local_game.h/main.c"
 * commits removed it (ported from 655b209): a district grid of towers with alleys, ramps and
 * ruins, an elevated highway ring with ramps, and curbside hydrants. Geometry + level entry only;
 * the old city alive-sim (huntsman, field agents) is a separate, later card. */
#define CITY_SEED 1337
#define CITYSCAPE_MAX_BOXES 8192
#define CITY_MAX_PROPS 512
static Box map_geo_city[CITYSCAPE_MAX_BOXES];
static int map_geo_city_count = 0;
static int map_geo_city_init = 0;
static Box map_geo_city_props[CITY_MAX_PROPS];
static int map_geo_city_props_count = 0;
#define CITY_KILL_Y -120.0f
#define CITY_SOFT_X 2400.0f
#define CITY_SOFT_Z 2400.0f
#define CITY_HARD_X 3200.0f
#define CITY_HARD_Z 3200.0f
#define CITY_EDGE_PUSH 0.035f
#define CITY_EDGE_FRICTION 0.975f
#define CITY_GRID_RADIUS 12
#define CITY_BLOCK_SIZE 230.0f
#define CITY_ROAD_SIZE 54.0f
#define CITY_DISTRICTS 5
#define HYDRANT_COUNT_MAX 320
#define HYDRANT_SPACING_MIN 22.0f
#define HYDRANT_CURB_OFFSET 2.0f
#define HYDRANT_HEIGHT 1.0f
#define HYDRANT_RADIUS 0.35f
static inline unsigned int city_geo_hash(unsigned int x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}


static inline int city_hydrant_blocked(float x, float z) {
    for (int i = 1; i < map_geo_city_count; i++) {
        Box b = map_geo_city[i];
        float b_bottom = b.y - b.h * 0.5f;
        if (b_bottom > HYDRANT_HEIGHT + 1.5f) continue;
        if (fabsf(x - b.x) < (b.w * 0.5f + HYDRANT_RADIUS) &&
            fabsf(z - b.z) < (b.d * 0.5f + HYDRANT_RADIUS)) {
            return 1;
        }
    }
    return 0;
}


static inline void init_city_geo(void) {
    if (map_geo_city_init) return;
    map_geo_city_init = 1;
    map_geo_city_count = 0;
    map_geo_city_props_count = 0;

    const float block = CITY_BLOCK_SIZE;
    const float road = CITY_ROAD_SIZE;
    const float pitch = block + road;
    const float world_extent = (CITY_GRID_RADIUS + 2) * pitch;
    const float HIGHWAY_Y = 34.0f;
    const float HIGHWAY_W = 18.0f;
    const float HIGHWAY_THICK = 2.5f;
    const float RING_R = 520.0f;
    const float SEG_LEN = 80.0f;

#define PUSH_CITY_BOX(...) do { \
    if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES) { \
        map_geo_city[map_geo_city_count++] = (__VA_ARGS__); \
    } \
} while (0)

    PUSH_CITY_BOX((Box){0.0f, -2.0f, 0.0f, world_extent * 2.0f, 4.0f, world_extent * 2.0f});

    for (int gx = -CITY_GRID_RADIUS; gx <= CITY_GRID_RADIUS; gx++) {
        for (int gz = -CITY_GRID_RADIUS; gz <= CITY_GRID_RADIUS; gz++) {
            float cx = gx * pitch;
            float cz = gz * pitch;
            if ((abs(gx) <= 1 && gz == 0) || (abs(gz) <= 1 && gx == 0)) continue;

            int district = abs((gx * 131 + gz * 197 + CITY_SEED * 17) ^ (gx * 53 - gz * 61)) % CITY_DISTRICTS;
            float district_h_min = 20.0f;
            float district_h_var = 50.0f;
            float district_density = 1.0f;
            float alley_bias = 0.0f;
            float landmark_prob = 0.03f;

            if (district == 0) { district_h_min = 42.0f; district_h_var = 95.0f; district_density = 1.2f; landmark_prob = 0.11f; }
            else if (district == 1) { district_h_min = 18.0f; district_h_var = 42.0f; district_density = 1.0f; alley_bias = 0.07f; landmark_prob = 0.04f; }
            else if (district == 2) { district_h_min = 12.0f; district_h_var = 28.0f; district_density = 0.75f; alley_bias = 0.18f; landmark_prob = 0.06f; }
            else if (district == 3) { district_h_min = 14.0f; district_h_var = 36.0f; district_density = 0.65f; alley_bias = 0.26f; landmark_prob = 0.03f; }
            else { district_h_min = 36.0f; district_h_var = 70.0f; district_density = 0.9f; alley_bias = 0.09f; landmark_prob = 0.12f; }

            float n1 = sinf((float)(gx * 17 + gz * 31 + CITY_SEED) * 0.13f);
            float n2 = cosf((float)(gx * 11 - gz * 23 + CITY_SEED) * 0.19f);
            float n3 = sinf((float)(gx * 37 + gz * 13 + CITY_SEED) * 0.29f);
            float h = district_h_min + (n1 + 1.0f) * (district_h_var * 0.6f) + (n2 + 1.0f) * (district_h_var * 0.4f);
            float w = 34.0f + (fabsf(n1) * 54.0f);
            float d = 34.0f + (fabsf(n2) * 54.0f);

            if (n3 > (0.58f - alley_bias)) continue;
            if (district_density < 1.0f && n1 > district_density) continue;

            if (district == 2 && fabsf(n2) > 0.82f) continue; // market plazas

            PUSH_CITY_BOX((Box){cx, h * 0.5f, cz, w, h, d});
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && (gx + gz) % 3 == 0) {
                map_geo_city[map_geo_city_count++] = (Box){cx + 0.35f * block, (h * 0.35f), cz - 0.3f * block, w * 0.55f, h * 0.7f, d * 0.55f};
            }
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && district == 0 && n3 < -0.72f) {
                map_geo_city[map_geo_city_count++] = (Box){cx - 0.26f * block, h + 26.0f, cz + 0.22f * block, 24.0f, h * 0.9f, 24.0f};
            }
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && district == 1 && ((gx + gz) % 4 == 0)) { // ramps
                map_geo_city[map_geo_city_count++] = (Box){cx + 0.44f * block, 4.0f, cz, 32.0f, 8.0f, 72.0f};
            }
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && district == 3 && ((gx * gz) % 5 == 0)) { // tunnels/ruins
                map_geo_city[map_geo_city_count++] = (Box){cx, 5.0f, cz - 0.45f * block, 120.0f, 10.0f, 20.0f};
            }
            if (map_geo_city_count + 1 < CITYSCAPE_MAX_BOXES && fabsf(n2) < landmark_prob) {
                float tower_h = h + 80.0f + fabsf(n1) * 120.0f;
                map_geo_city[map_geo_city_count++] = (Box){cx, tower_h * 0.5f, cz, 22.0f, tower_h, 22.0f};
            }
        }
    }

    // Elevated ring-highway loop (rounded-square), supports, ramps, and guardrails.
    const float ring_inner = RING_R - SEG_LEN;
    const float guard_h = 3.0f;
    const float guard_w = 1.5f;
    const float guard_y = HIGHWAY_Y + (HIGHWAY_THICK * 0.5f) + (guard_h * 0.5f);
    const float PILLAR_SPACING = 64.0f;
    const int corner_steps = 4;

    const float straight_len = 2.0f * ring_inner;
    // Ring straights: north/south (east-west lanes), east/west (north-south lanes).
    PUSH_CITY_BOX((Box){0.0f, HIGHWAY_Y, -RING_R, straight_len, HIGHWAY_THICK, HIGHWAY_W});
    PUSH_CITY_BOX((Box){0.0f, HIGHWAY_Y, RING_R, straight_len, HIGHWAY_THICK, HIGHWAY_W});
    PUSH_CITY_BOX((Box){RING_R, HIGHWAY_Y, 0.0f, HIGHWAY_W, HIGHWAY_THICK, straight_len});
    PUSH_CITY_BOX((Box){-RING_R, HIGHWAY_Y, 0.0f, HIGHWAY_W, HIGHWAY_THICK, straight_len});

    // Guardrails on ring straights.
    PUSH_CITY_BOX((Box){0.0f, guard_y, -RING_R - (HIGHWAY_W * 0.5f), straight_len, guard_h, guard_w});
    PUSH_CITY_BOX((Box){0.0f, guard_y, -RING_R + (HIGHWAY_W * 0.5f), straight_len, guard_h, guard_w});
    PUSH_CITY_BOX((Box){0.0f, guard_y, RING_R - (HIGHWAY_W * 0.5f), straight_len, guard_h, guard_w});
    PUSH_CITY_BOX((Box){0.0f, guard_y, RING_R + (HIGHWAY_W * 0.5f), straight_len, guard_h, guard_w});
    PUSH_CITY_BOX((Box){RING_R - (HIGHWAY_W * 0.5f), guard_y, 0.0f, guard_w, guard_h, straight_len});
    PUSH_CITY_BOX((Box){RING_R + (HIGHWAY_W * 0.5f), guard_y, 0.0f, guard_w, guard_h, straight_len});
    PUSH_CITY_BOX((Box){-RING_R - (HIGHWAY_W * 0.5f), guard_y, 0.0f, guard_w, guard_h, straight_len});
    PUSH_CITY_BOX((Box){-RING_R + (HIGHWAY_W * 0.5f), guard_y, 0.0f, guard_w, guard_h, straight_len});

    // Corner staircase segments to round the square loop.
    const float corner_span = SEG_LEN * 0.56f;
    for (int i = 0; i < corner_steps; i++) {
        float t = (float)(i + 1) / (float)(corner_steps + 1);
        float a = ring_inner + (RING_R - ring_inner) * t;
        float b = -RING_R + (RING_R - ring_inner) * t;
        PUSH_CITY_BOX((Box){a, HIGHWAY_Y, b, corner_span, HIGHWAY_THICK, corner_span});   // NE
        PUSH_CITY_BOX((Box){a, HIGHWAY_Y, -b, corner_span, HIGHWAY_THICK, corner_span});  // SE
        PUSH_CITY_BOX((Box){-a, HIGHWAY_Y, b, corner_span, HIGHWAY_THICK, corner_span});  // NW
        PUSH_CITY_BOX((Box){-a, HIGHWAY_Y, -b, corner_span, HIGHWAY_THICK, corner_span}); // SW
    }

    // Elevated spurs heading toward the city core.
    const float spur_len = 220.0f;
    const float spur_center = (RING_R - spur_len) * 0.5f;
    PUSH_CITY_BOX((Box){0.0f, HIGHWAY_Y, -spur_center, HIGHWAY_W, HIGHWAY_THICK, spur_len});
    PUSH_CITY_BOX((Box){0.0f, HIGHWAY_Y, spur_center, HIGHWAY_W, HIGHWAY_THICK, spur_len});
    PUSH_CITY_BOX((Box){spur_center, HIGHWAY_Y, 0.0f, spur_len, HIGHWAY_THICK, HIGHWAY_W});
    PUSH_CITY_BOX((Box){-spur_center, HIGHWAY_Y, 0.0f, spur_len, HIGHWAY_THICK, HIGHWAY_W});

    // Pillars along the ring straights and spurs.
    const float pillar_w = 4.0f;
    for (float x = -ring_inner; x <= ring_inner; x += PILLAR_SPACING) {
        PUSH_CITY_BOX((Box){x, HIGHWAY_Y * 0.5f, -RING_R, pillar_w, HIGHWAY_Y, pillar_w});
        PUSH_CITY_BOX((Box){x, HIGHWAY_Y * 0.5f, RING_R, pillar_w, HIGHWAY_Y, pillar_w});
    }
    for (float z = -ring_inner; z <= ring_inner; z += PILLAR_SPACING) {
        PUSH_CITY_BOX((Box){RING_R, HIGHWAY_Y * 0.5f, z, pillar_w, HIGHWAY_Y, pillar_w});
        PUSH_CITY_BOX((Box){-RING_R, HIGHWAY_Y * 0.5f, z, pillar_w, HIGHWAY_Y, pillar_w});
    }
    for (float z = -spur_len + 10.0f; z <= -20.0f; z += PILLAR_SPACING) {
        PUSH_CITY_BOX((Box){0.0f, HIGHWAY_Y * 0.5f, z, pillar_w, HIGHWAY_Y, pillar_w});
        PUSH_CITY_BOX((Box){0.0f, HIGHWAY_Y * 0.5f, -z, pillar_w, HIGHWAY_Y, pillar_w});
    }
    for (float x = -spur_len + 10.0f; x <= -20.0f; x += PILLAR_SPACING) {
        PUSH_CITY_BOX((Box){x, HIGHWAY_Y * 0.5f, 0.0f, pillar_w, HIGHWAY_Y, pillar_w});
        PUSH_CITY_BOX((Box){-x, HIGHWAY_Y * 0.5f, 0.0f, pillar_w, HIGHWAY_Y, pillar_w});
    }

    // Intentional on/off-ramps as vertical stair-steps (collision-friendly).
    const int ramp_steps = 14;
    const float ramp_thick = 1.8f;
    const float ramp_step_len = 22.0f;
    const float ground_y = 2.0f;
    const float lane_sep = 14.0f;

    // North ramps (approach/depart along +Z outside loop).
    for (int k = 0; k < ramp_steps; k++) {
        float t = (float)k / (float)(ramp_steps - 1);
        float y_up = ground_y + (HIGHWAY_Y - ground_y) * t;
        float y_dn = HIGHWAY_Y - (HIGHWAY_Y - ground_y) * t;
        float z = (-RING_R - 180.0f) + (180.0f * t);
        PUSH_CITY_BOX((Box){lane_sep, y_up, z, 10.0f, ramp_thick, ramp_step_len});
        PUSH_CITY_BOX((Box){-lane_sep, y_dn, z, 10.0f, ramp_thick, ramp_step_len});
    }

    // South ramps.
    for (int k = 0; k < ramp_steps; k++) {
        float t = (float)k / (float)(ramp_steps - 1);
        float y_up = ground_y + (HIGHWAY_Y - ground_y) * t;
        float y_dn = HIGHWAY_Y - (HIGHWAY_Y - ground_y) * t;
        float z = (RING_R + 180.0f) - (180.0f * t);
        PUSH_CITY_BOX((Box){-lane_sep, y_up, z, 10.0f, ramp_thick, ramp_step_len});
        PUSH_CITY_BOX((Box){lane_sep, y_dn, z, 10.0f, ramp_thick, ramp_step_len});
    }

    // East ramps.
    for (int k = 0; k < ramp_steps; k++) {
        float t = (float)k / (float)(ramp_steps - 1);
        float y_up = ground_y + (HIGHWAY_Y - ground_y) * t;
        float y_dn = HIGHWAY_Y - (HIGHWAY_Y - ground_y) * t;
        float x = (RING_R + 180.0f) - (180.0f * t);
        PUSH_CITY_BOX((Box){x, y_up, -lane_sep, ramp_step_len, ramp_thick, 10.0f});
        PUSH_CITY_BOX((Box){x, y_dn, lane_sep, ramp_step_len, ramp_thick, 10.0f});
    }

    // West ramps.
    for (int k = 0; k < ramp_steps; k++) {
        float t = (float)k / (float)(ramp_steps - 1);
        float y_up = ground_y + (HIGHWAY_Y - ground_y) * t;
        float y_dn = HIGHWAY_Y - (HIGHWAY_Y - ground_y) * t;
        float x = (-RING_R - 180.0f) + (180.0f * t);
        PUSH_CITY_BOX((Box){x, y_up, lane_sep, ramp_step_len, ramp_thick, 10.0f});
        PUSH_CITY_BOX((Box){x, y_dn, -lane_sep, ramp_step_len, ramp_thick, 10.0f});
    }


    const float curb = road * 0.5f + HYDRANT_CURB_OFFSET;
    const float road_extent = (CITY_GRID_RADIUS + 1) * pitch;
    const float intersection_clear = 16.0f;

    for (int line = -CITY_GRID_RADIUS; line <= CITY_GRID_RADIUS && map_geo_city_props_count < HYDRANT_COUNT_MAX; line++) {
        float road_center = line * pitch;
        int max_step = (int)((road_extent * 2.0f) / HYDRANT_SPACING_MIN);

        for (int step = 0; step <= max_step && map_geo_city_props_count < HYDRANT_COUNT_MAX; step++) {
            float along = -road_extent + step * HYDRANT_SPACING_MIN;
            unsigned int base_h = city_geo_hash((unsigned int)(line * 92821 + step * 68917 + CITY_SEED * 197));
            float jitter = ((float)(base_h & 1023u) / 1023.0f - 0.5f) * 8.0f;
            float z = along + jitter;
            float nearest_cross = roundf(z / pitch) * pitch;
            if (fabsf(z - nearest_cross) < intersection_clear) continue;

            if ((base_h & 7u) >= 2u) continue;
            int side = (base_h & 8u) ? 1 : -1;
            float x = road_center + side * curb;
            if (!city_hydrant_blocked(x, z) && map_geo_city_props_count < CITY_MAX_PROPS) {
                map_geo_city_props[map_geo_city_props_count++] = (Box){x, HYDRANT_HEIGHT * 0.5f, z, HYDRANT_RADIUS * 2.0f, HYDRANT_HEIGHT, HYDRANT_RADIUS * 2.0f};
            }

            unsigned int ortho_h = city_geo_hash(base_h ^ 0x9e3779b9u);
            if ((ortho_h & 1u) != 0u) continue;

            float x2 = z;
            float z2 = road_center + (((ortho_h & 2u) != 0u) ? curb : -curb);
            float nearest_cross_x = roundf(x2 / pitch) * pitch;
            if (fabsf(x2 - nearest_cross_x) < intersection_clear) continue;
            if (!city_hydrant_blocked(x2, z2) && map_geo_city_props_count < CITY_MAX_PROPS) {
                map_geo_city_props[map_geo_city_props_count++] = (Box){x2, HYDRANT_HEIGHT * 0.5f, z2, HYDRANT_RADIUS * 2.0f, HYDRANT_HEIGHT, HYDRANT_RADIUS * 2.0f};
            }
        }
    }

    if (map_geo_city_props_count > HYDRANT_COUNT_MAX) map_geo_city_props_count = HYDRANT_COUNT_MAX;
    printf("HYDRANTS: %d\n", map_geo_city_props_count);
    /* props (hydrants) are plain small boxes appended to the one collision/render array */
    for (int pi = 0; pi < map_geo_city_props_count && map_geo_city_count < CITYSCAPE_MAX_BOXES; pi++)
        map_geo_city[map_geo_city_count++] = map_geo_city_props[pi];

#undef PUSH_CITY_BOX

    if (map_geo_city_count > CITYSCAPE_MAX_BOXES - 256) {
        printf("[city] warning: box usage high %d/%d\n", map_geo_city_count, CITYSCAPE_MAX_BOXES);
    }
}

static inline float voxworld_bush_hash01(int x, int z, int salt) {
    uint32_t h = (uint32_t)x * 374761393u ^ (uint32_t)z * 668265263u ^ (uint32_t)salt * 362437u;
    h ^= h >> 13;
    h *= 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0x00FFFFFFu) / 16777215.0f;
}

static inline float voxworld_bush_dist2(float x0, float z0, float x1, float z1) {
    float dx = x0 - x1;
    float dz = z0 - z1;
    return dx * dx + dz * dz;
}

static inline int voxworld_point_is_near_reserved_area(float x, float z) {
    const float base_clear_r = 310.0f;
    if (voxworld_bush_dist2(x, z, VOXWORLD_BASE_RED_X, VOXWORLD_BASE_Z) < base_clear_r * base_clear_r) return 1;
    if (voxworld_bush_dist2(x, z, VOXWORLD_BASE_BLUE_X, VOXWORLD_BASE_Z) < base_clear_r * base_clear_r) return 1;
    if (voxworld_bush_dist2(x, z, VOXWORLD_HELI_RED_X, VOXWORLD_HELI_RED_Z) < 140.0f * 140.0f) return 1;
    if (voxworld_bush_dist2(x, z, VOXWORLD_HELI_BLUE_X, VOXWORLD_HELI_BLUE_Z) < 140.0f * 140.0f) return 1;

    if (voxworld_bush_dist2(x, z, voxworld_flag_home_red.x, voxworld_flag_home_red.y) < 170.0f * 170.0f) return 1;
    if (voxworld_bush_dist2(x, z, voxworld_flag_home_blue.x, voxworld_flag_home_blue.y) < 170.0f * 170.0f) return 1;

    for (int i = 0; i < (int)(sizeof(voxworld_vehicle_pads) / sizeof(voxworld_vehicle_pads[0])); i++) {
        if (voxworld_bush_dist2(x, z, voxworld_vehicle_pads[i].x, voxworld_vehicle_pads[i].z) < 95.0f * 95.0f) return 1;
    }
    for (int i = 0; i < (int)(sizeof(voxworld_spawn_points_red) / sizeof(voxworld_spawn_points_red[0])); i++) {
        if (voxworld_bush_dist2(x, z, voxworld_spawn_points_red[i].x, voxworld_spawn_points_red[i].y) < 80.0f * 80.0f) return 1;
    }
    for (int i = 0; i < (int)(sizeof(voxworld_spawn_points_blue) / sizeof(voxworld_spawn_points_blue[0])); i++) {
        if (voxworld_bush_dist2(x, z, voxworld_spawn_points_blue[i].x, voxworld_spawn_points_blue[i].y) < 80.0f * 80.0f) return 1;
    }
    for (int i = 0; i < (int)(sizeof(voxworld_spawn_points_ffa) / sizeof(voxworld_spawn_points_ffa[0])); i++) {
        if (voxworld_bush_dist2(x, z, voxworld_spawn_points_ffa[i].x, voxworld_spawn_points_ffa[i].y) < 62.0f * 62.0f) return 1;
    }
    for (int i = 0; i < (int)(sizeof(voxworld_teleporters) / sizeof(voxworld_teleporters[0])); i++) {
        if (voxworld_bush_dist2(x, z, voxworld_teleporters[i].x, voxworld_teleporters[i].y) < 120.0f * 120.0f) return 1;
    }
    for (int i = 0; i < (int)(sizeof(voxworld_teleport_destinations) / sizeof(voxworld_teleport_destinations[0])); i++) {
        if (voxworld_bush_dist2(x, z, voxworld_teleport_destinations[i].x, voxworld_teleport_destinations[i].y) < 130.0f * 130.0f) return 1;
    }
    if (fabsf(z) < 96.0f && fabsf(x) < 900.0f) return 1;
    return 0;
}

static inline int voxworld_point_is_good_for_bush(TerrainHeightfield *t, float x, float z) {
    if (!t || !t->heights || !terrain_contains_world(t, x, z)) return 0;
    if (voxworld_point_is_near_reserved_area(x, z)) return 0;
    float nx = 0.0f, ny = 1.0f, nz = 0.0f;
    terrain_sample_normal(t, x, z, &nx, &ny, &nz);
    if (ny < 0.66f) return 0;
    if (ny > 0.998f && fabsf(z) < 130.0f) return 0;

    float y = terrain_sample_height(t, x, z);
    for (int i = 0; i < map_geo_voxworld_count; i++) {
        const Box *b = &map_geo_voxworld[i];
        float pad_w = b->w * 0.54f + 5.0f;
        float pad_d = b->d * 0.54f + 5.0f;
        if (fabsf(x - b->x) <= pad_w && fabsf(z - b->z) <= pad_d) {
            float top = b->y + b->h * 0.5f;
            if (y <= top + 8.0f) return 0;
        }
    }
    return 1;
}

static inline void voxworld_clear_bushes(void) {
    g_voxworld_bush_count = 0;
}

static inline void voxworld_build_bushes(void) {
    TerrainHeightfield *t = &g_scene_terrain;
    voxworld_clear_bushes();
    if (!t || !t->heights) return;

    const float min_x = -VOXWORLD_HALF_LENGTH + 110.0f;
    const float max_x = VOXWORLD_HALF_LENGTH - 110.0f;
    const float min_z = -VOXWORLD_HALF_WIDTH + 85.0f;
    const float max_z = VOXWORLD_HALF_WIDTH - 85.0f;
    const float spacing = 98.0f;
    const float target = 170.0f * VOXWORLD_BUSH_DENSITY;

    int gxmax = (int)((max_x - min_x) / spacing);
    int gzmax = (int)((max_z - min_z) / spacing);
    for (int gz = 0; gz <= gzmax; gz++) {
        for (int gx = 0; gx <= gxmax; gx++) {
            if (g_voxworld_bush_count >= MAX_VOXWORLD_BUSHES) break;

            int key_x = gx - 241;
            int key_z = gz + 619;
            float jx = (voxworld_bush_hash01(key_x, key_z, 11) - 0.5f) * spacing * 0.72f;
            float jz = (voxworld_bush_hash01(key_x, key_z, 29) - 0.5f) * spacing * 0.72f;
            float x = min_x + (float)gx * spacing + jx;
            float z = min_z + (float)gz * spacing + jz;

            if (!voxworld_point_is_good_for_bush(t, x, z)) continue;
            float nx = 0.0f, ny = 1.0f, nz = 0.0f;
            terrain_sample_normal(t, x, z, &nx, &ny, &nz);
            float side_pref = fminf(1.0f, fmaxf(0.0f, (fabsf(z) - 180.0f) / 420.0f));
            float slope_pref = fminf(1.0f, fmaxf(0.0f, (0.95f - ny) / 0.3f));
            float flank_pref = fminf(1.0f, fmaxf(0.0f, (fabsf(x) - 360.0f) / 900.0f));
            float route_avoid = fminf(1.0f, fmaxf(0.0f, (fabsf(z) - 140.0f) / 360.0f));
            float placement_score = 0.20f + side_pref * 0.34f + slope_pref * 0.24f + flank_pref * 0.20f + route_avoid * 0.16f;
            placement_score += fmaxf(0.0f, -vox_hash_noise(x * 0.9f, z * 0.9f)) * 0.12f;
            float roll = voxworld_bush_hash01(key_x, key_z, 47);
            float target_factor = target / 170.0f;
            if (roll > placement_score * target_factor) continue;

            BushProp *b = &g_voxworld_bushes[g_voxworld_bush_count++];
            b->x = x;
            b->z = z;
            b->y = terrain_sample_height(t, x, z) + 0.15f;
            b->scale = (0.80f + voxworld_bush_hash01(key_x, key_z, 59) * 0.62f) * (0.88f + side_pref * 0.22f);
            b->yaw = voxworld_bush_hash01(key_x, key_z, 83) * 360.0f;
            b->tint = voxworld_bush_hash01(key_x, key_z, 101);
        }
    }
    g_voxworld_bushes_ready = 1;
    printf("[VOXWORLD] bushes built count=%d density=%.2f\n", g_voxworld_bush_count, VOXWORLD_BUSH_DENSITY);
}

static inline void init_poo_poo_island_terrain(void);
static inline void init_stadium_terrain(void);

/* The BUILT-IN scene's own collision boxes -- the very array that stops a bullet (map_geo_garage and its
 * siblings). Exposed for AI sight (packages/simulation/sight.h): the built-in maps always had real geometry,
 * they simply never had a list a sight test could read, which is why a clerk in the garage could shoot
 * through its walls. Call after phys_set_scene/scene_load; the pointer is the scene's own static array, so
 * a caller must copy what it keeps (story_ai_set_sight does). */
static inline const Box *phys_scene_boxes(int *out_count) {
    if (out_count) *out_count = map_count;
    return map_geo;
}

static inline void phys_custom_level_terrain_restore(void);
static inline void phys_set_scene(int scene_id) {
    phys_scene_id = scene_id;
    if (scene_id == SCENE_GARAGE_OSAKA) {
        map_geo = map_geo_garage;
        map_count = (int)(sizeof(map_geo_garage) / sizeof(Box));
        g_scene_terrain.active = 0;
    } else if (scene_id == SCENE_DUST_COMPOUND) {
        init_dust_compound_terrain();
        init_dust_compound_geo();
        map_geo = map_geo_dust;
        map_count = map_geo_dust_count;
        g_scene_terrain.active = (g_scene_terrain.heights != NULL);
    } else if (scene_id == SCENE_CITY) {
        init_city_geo();
        map_geo = map_geo_city;
        map_count = map_geo_city_count;
        g_scene_terrain.active = 0;
    } else if (scene_id == SCENE_OIL_TANKER) {
        init_oil_tanker_geo();
        map_geo = map_geo_tanker;
        map_count = map_geo_tanker_count;
        g_scene_terrain.active = 0;
    } else if (scene_id == SCENE_POO_POO_ISLAND) {
        init_poo_poo_island_terrain();
        init_poo_poo_island_geo();
        map_geo = map_geo_poo_poo_island;
        map_count = map_geo_poo_poo_island_count;
        g_scene_terrain.active = (g_scene_terrain.heights != NULL);
    } else if (scene_id == SCENE_STORY_CAVE) {
        init_story_cave_geo();
        map_geo = map_geo_story_cave;
        map_count = map_geo_story_cave_count;
        g_scene_terrain.active = 0;
    } else if (scene_id == SCENE_VOXWORLD) {
        init_voxworld_bloodgulch_terrain();
        init_voxworld_bloodgulch_geo();
        if (!g_voxworld_bushes_ready) voxworld_build_bushes();
        map_geo = map_geo_voxworld;
        map_count = map_geo_voxworld_count;
        g_scene_terrain.active = (g_scene_terrain.heights != NULL);
    } else if (scene_id == SCENE_STADIUM) {
        init_stadium_terrain();
        map_geo = map_geo_stadium;
        map_count = (int)(sizeof(map_geo_stadium) / sizeof(Box));
        g_scene_terrain.active = (g_scene_terrain.heights != NULL);
    } else if (scene_id == SCENE_RACE_TRACK) {
        map_geo = map_geo_racetrack;
        map_count = (int)(sizeof(map_geo_racetrack) / sizeof(Box));
        g_scene_terrain.active = 0;
    } else if (scene_id == SCENE_CUSTOM_LEVEL) {
        map_geo = g_custom_level_geo;
        map_count = g_custom_level_count;
        // A level with "terrain": "city" has its own ground (phys_set_custom_level_terrain); every other
        // custom level is still flat ground at y=0:
        phys_custom_level_terrain_restore();
        // NOCK's own editor has no terrain/height concept yet (v0
                                      // was explicitly geometry-only) -- a custom level always
                                      // starts on flat ground (y=0), matching resolve_collision's
                                      // own real "no terrain -> ground_floor=0.0f" fallback.
    } else {
        map_geo = map_geo_stadium;
        map_count = (int)(sizeof(map_geo_stadium) / sizeof(Box));
        g_scene_terrain.active = 0;
    }
}

// phys_set_custom_level_terrain -- the custom level's own ground heightfield ("terrain": "city",
// packages/world/city_ground.h), copied into g_scene_terrain so resolve_collision, horses and everything else that
// already samples the scene terrain stands on it. heights == NULL clears it (a level without terrain: the flat plane
// as before). Call alongside phys_set_custom_level; order relative to phys_set_scene does not matter.
static int g_custom_level_terrain_on = 0;
static TerrainHeightfield g_custom_level_terrain = {0};   /* our own copy: another scene may reuse g_scene_terrain */
static float g_custom_level_terrain_top = 0.0f;           /* its highest point: what flies over that meets none of it */
static float g_custom_level_terrain_low = 0.0f;           /* its lowest, or 0: a level's ground may go on below 0 (BIG_O's sea bed) */
/* Water, where a host has some (BIG_O, bigo_sea.c). The body hook: called for every player on foot instead of this tick's gravity; it changes
 * their velocity and returns 0 (dry), 1 (wading) or 2 (swimming: no gravity, no jump off the bottom). The boat hook moves a BuggyState that is
 * a boat (b->boat): throttle and steering -1..1. NULL = there is no water */
/* Taking cover and climbing (packages/simulation/cover.c): 0 nothing to do with it, 1 it holds on to a wall (no walking, no jump of its own; it still
   falls), 2 it is climbing (no gravity and no walls either). */
#define PHYS_SHOT_RANGE 700.0f
#define PHYS_SHOT_SLACK 1.6f
typedef int (*PhysCoverHook)(PlayerState *p, unsigned int now_ms);
static PhysCoverHook g_phys_cover_hook = NULL;
/* how fast a body on its own feet goes this tick, as a part of the ordinary: cover.c's run. busy: its hands are, with a gun */
typedef float (*PhysRunHook)(PlayerState *p, float fwd, int busy);
static PhysRunHook g_phys_run_hook = NULL;
static inline void phys_set_run_hook(PhysRunHook fn) { g_phys_run_hook = fn; }
static inline void phys_set_cover_hook(PhysCoverHook fn) { g_phys_cover_hook = fn; }
static inline int phys_held(const PlayerState *p) { return p->cover.on || p->cover.climb; }
/* Solid things that are not the map's: a street's parked cars. ray: along o + t * d, t in 0..*t, the nearest of them (then *t and its face); push:
   out of them, or onto one. */
typedef int (*PhysSolidRayHook)(const float o[3], const float d[3], float *t, float n[3]);
typedef void (*PhysSolidPushHook)(PlayerState *p, float prev_y);
static PhysSolidRayHook g_phys_solid_ray_hook = NULL;
static PhysSolidPushHook g_phys_solid_push_hook = NULL;
static inline void phys_set_solid_hooks(PhysSolidRayHook ray, PhysSolidPushHook push) { g_phys_solid_ray_hook = ray; g_phys_solid_push_hook = push; }
int trace_map(float x1, float y1, float z1, float x2, float y2, float z2, float *out_x, float *out_y, float *out_z, float *nx, float *ny, float *nz);
/* the nearest of both along o .. o + d: how far as a part of d, and its face. (Not static: cover.c asks too) */
int phys_solid_ray(const float o[3], const float d[3], float *t, float n[3]) {
    float h[3], m[3]; int hit = 0; *t = 1.0f;
    if (trace_map(o[0], o[1], o[2], o[0] + d[0], o[1] + d[1], o[2] + d[2], &h[0], &h[1], &h[2], &m[0], &m[1], &m[2])) {
        float dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        *t = dd > 1e-9f ? ((h[0] - o[0]) * d[0] + (h[1] - o[1]) * d[1] + (h[2] - o[2]) * d[2]) / dd : 0.0f; hit = 1;
        n[0] = m[0]; n[1] = m[1]; n[2] = m[2];
    }
    if (g_phys_solid_ray_hook && g_phys_solid_ray_hook(o, d, t, n)) hit = 1;
    return hit;
}
/* where a body's gun is, and the eye behind it: usually EYE_HEIGHT over its feet; behind cover it is held round the end of it, or over the top */
static inline void phys_gun_at(const PlayerState *p, float at[3]) { at[0] = p->x + p->cover.gun[0]; at[1] = p->y + EYE_HEIGHT + p->cover.gun[1]; at[2] = p->z + p->cover.gun[2]; }
typedef int (*PhysWaterHook)(PlayerState *p);
static PhysWaterHook g_phys_water_hook = NULL;
static inline void phys_set_water_hook(PhysWaterHook fn) { g_phys_water_hook = fn; }
/* A board under them (BIG_O's SNUGPIT, bigo_skate.c): called for every player on foot before anything else moves them. 0: they are on their feet, and nothing
 * here is any different. 1: it has set their velocity, gravity and all; they still meet what is there. 2: it has put them where they are, on an edge */
enum { PHYS_RIDES_NOT = 0, PHYS_RIDES, PHYS_RIDES_AN_EDGE };
typedef int (*PhysBoardHook)(PlayerState *p, unsigned int now_ms);
static PhysBoardHook g_phys_board_hook = NULL;
static inline void phys_set_board_hook(PhysBoardHook fn) { g_phys_board_hook = fn; }
typedef void (*PhysBoatHook)(BuggyState *b, float throttle, float steer);
static PhysBoatHook g_phys_boat_hook = NULL;
static inline void phys_set_boat_hook(PhysBoatHook fn) { g_phys_boat_hook = fn; }
/* a vessel is bigger than a car (BIG_O, bigo_fleet.h): where its wheel is (you get in there), where whoever has the wheel is, where you are when
 * you let go of it (0: as out of a car), and what its hull stands */
typedef void (*PhysBoatSpotHook)(const BuggyState *b, float o[3]); typedef int (*PhysBoatOutHook)(PlayerState *p, const BuggyState *b); typedef int (*PhysBoatHullHook)(int boat);
static PhysBoatSpotHook g_phys_boat_door = NULL, g_phys_boat_seat = NULL; static PhysBoatOutHook g_phys_boat_out = NULL; static PhysBoatHullHook g_phys_boat_hull = NULL;
static inline void phys_set_vessel_hooks(PhysBoatSpotHook door, PhysBoatSpotHook seat, PhysBoatOutHook out, PhysBoatHullHook hull) { g_phys_boat_door = door; g_phys_boat_seat = seat; g_phys_boat_out = out; g_phys_boat_hull = hull; }
/* where the world ends, downwards: 0, but for a level whose own ground is lower than that somewhere */
static inline float phys_floor_y(void) { return phys_scene_id == SCENE_CUSTOM_LEVEL && g_custom_level_terrain_on ? g_custom_level_terrain_low : 0.0f; }
static inline void phys_custom_level_terrain_restore(void) {
    if (!g_custom_level_terrain_on || !g_custom_level_terrain.heights) { g_scene_terrain.active = 0; return; }
    if (g_scene_terrain_scene_id != SCENE_CUSTOM_LEVEL || !g_scene_terrain.heights) {
        const TerrainHeightfield *c = &g_custom_level_terrain;
        if (!terrain_init(&g_scene_terrain, c->width, c->height, c->cell_size, c->origin_x, c->origin_z)) {
            g_scene_terrain.active = 0;
            return;
        }
        memcpy(g_scene_terrain.heights, c->heights, (size_t)c->width * (size_t)c->height * sizeof(float));
        g_scene_terrain_scene_id = SCENE_CUSTOM_LEVEL;
    }
    g_scene_terrain.active = 1;
}
static inline void phys_set_custom_level_terrain(const float *heights, int w, int h, float cell, float ox, float oz) {
    g_custom_level_terrain_on = 0;
    terrain_free(&g_custom_level_terrain);
    if (g_scene_terrain_scene_id == SCENE_CUSTOM_LEVEL) g_scene_terrain_scene_id = -1;   /* stale: rebuild on restore */
    if (heights && w > 1 && h > 1 && terrain_init(&g_custom_level_terrain, w, h, cell, ox, oz)) {
        memcpy(g_custom_level_terrain.heights, heights, (size_t)w * (size_t)h * sizeof(float));
        g_custom_level_terrain_on = 1;
        g_custom_level_terrain_top = heights[0]; g_custom_level_terrain_low = 0.0f;
        for (int i = 0; i < w * h; i++) { if (heights[i] > g_custom_level_terrain_top) g_custom_level_terrain_top = heights[i]; if (heights[i] < g_custom_level_terrain_low) g_custom_level_terrain_low = heights[i]; }
    }
    if (phys_scene_id == SCENE_CUSTOM_LEVEL) phys_custom_level_terrain_restore();
}

// phys_custom_level_fracture_commit -- call after a fracture rebuild: map_count is a snapshot taken
// by phys_set_scene, so if the custom level is the active scene it must be refreshed here.
static inline void phys_custom_level_fracture_commit(void) {
    if (map_geo == g_custom_level_geo) map_count = g_custom_level_count;
}

static inline TerrainHeightfield* scene_active_terrain(void) {
    return g_scene_terrain.active ? &g_scene_terrain : NULL;
}

static inline const BushProp *voxworld_get_bushes(int *out_count) {
    if (out_count) *out_count = g_voxworld_bush_count;
    return g_voxworld_bushes;
}

static inline int phys_last_grounded_on_terrain(void) {
    return g_last_ground_source_terrain;
}

static inline void scene_set_game_mode(int mode) {
    g_phys_game_mode = mode;
}

static inline void init_voxworld_bloodgulch_terrain(void) {
    if (g_scene_terrain_scene_id == SCENE_VOXWORLD && g_scene_terrain.heights) {
        g_scene_terrain.active = 1;
        return;
    }
    if (g_scene_terrain.heights) terrain_free(&g_scene_terrain);
    if (!terrain_init(&g_scene_terrain, VOXWORLD_TERRAIN_W, VOXWORLD_TERRAIN_H, VOXWORLD_CELL, VOXWORLD_ORIGIN_X, VOXWORLD_ORIGIN_Z)) return;
    terrain_clear(&g_scene_terrain, 0.0f);
    g_voxworld_bushes_ready = 0;
    g_voxworld_bush_count = 0;

    for (int gz = 0; gz < g_scene_terrain.height; gz++) {
        for (int gx = 0; gx < g_scene_terrain.width; gx++) {
            float wx = g_scene_terrain.origin_x + gx * g_scene_terrain.cell_size;
            float wz = g_scene_terrain.origin_z + gz * g_scene_terrain.cell_size;

            float cross = fabsf(wz) / VOXWORLD_HALF_WIDTH;
            if (cross > 1.0f) cross = 1.0f;
            float side = 8.0f + 108.0f * cross * cross;
            float lane = -10.0f + 4.0f * sinf(wx * 0.0031f);

            float end_t = fabsf(wx) / VOXWORLD_HALF_LENGTH;
            if (end_t > 1.0f) end_t = 1.0f;
            float end_raise = 7.0f * end_t * end_t;

            float h = side + lane + end_raise;

            float center_lumps = 0.0f;
            center_lumps += 7.5f * expf(-((wx + 260.0f) * (wx + 260.0f)) / (2.0f * 180.0f * 180.0f)) * expf(-(wz * wz) / (2.0f * 140.0f * 140.0f));
            center_lumps -= 6.0f * expf(-((wx - 120.0f) * (wx - 120.0f)) / (2.0f * 150.0f * 150.0f)) * expf(-((wz + 80.0f) * (wz + 80.0f)) / (2.0f * 110.0f * 110.0f));
            center_lumps += 6.5f * expf(-((wx - 320.0f) * (wx - 320.0f)) / (2.0f * 170.0f * 170.0f)) * expf(-((wz - 120.0f) * (wz - 120.0f)) / (2.0f * 120.0f * 120.0f));
            h += center_lumps;

            if (wz < -340.0f && fabsf(wx) < 1180.0f) {
                float cave_t = (fabsf(wz + 490.0f) / 170.0f);
                if (cave_t < 1.0f) {
                    float cave_cut = (1.0f - cave_t);
                    h -= 26.0f * cave_cut * cave_cut;
                }
            }
            if (wz > 310.0f && fabsf(wx) < 1220.0f) {
                float shelf_t = fabsf(wz - 480.0f) / 190.0f;
                if (shelf_t < 1.0f) {
                    float shelf = 1.0f - shelf_t;
                    h += 20.0f * shelf * shelf;
                }
            }
            if (fabsf(wx - VOXWORLD_BASE_RED_X) < 260.0f || fabsf(wx - VOXWORLD_BASE_BLUE_X) < 260.0f) {
                float base = 12.0f * expf(-(wz * wz) / (2.0f * 240.0f * 240.0f));
                h += base;
            }

            h += vox_hash_noise(wx, wz) * 1.6f;
            terrain_set_height(&g_scene_terrain, gx, gz, h);
        }
    }

    vox_terrain_stamp(&g_scene_terrain, VOXWORLD_BASE_RED_X, 0.0f, 220.0f, 20.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, VOXWORLD_BASE_BLUE_X, 0.0f, 220.0f, 20.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, VOXWORLD_BASE_RED_X + 130.0f, 0.0f, 140.0f, 14.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, VOXWORLD_BASE_BLUE_X - 130.0f, 0.0f, 140.0f, 14.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, -260.0f, -500.0f, 130.0f, -6.0f, 0.75f);
    vox_terrain_stamp(&g_scene_terrain, 260.0f, -500.0f, 130.0f, -6.0f, 0.75f);
    vox_terrain_stamp(&g_scene_terrain, -260.0f, 480.0f, 140.0f, 28.0f, 0.75f);
    vox_terrain_stamp(&g_scene_terrain, 260.0f, 480.0f, 140.0f, 28.0f, 0.75f);
    vox_terrain_smooth(&g_scene_terrain, 2, 0.42f);

    printf("[VOXWORLD] terrain initialized %dx%d cell=%.1f origin=(%.1f, %.1f)\n",
           g_scene_terrain.width, g_scene_terrain.height, g_scene_terrain.cell_size,
           g_scene_terrain.origin_x, g_scene_terrain.origin_z);
    g_scene_terrain_scene_id = SCENE_VOXWORLD;
}

static inline void init_dust_compound_terrain(void) {
    if (g_scene_terrain_scene_id == SCENE_DUST_COMPOUND && g_scene_terrain.heights) {
        g_scene_terrain.active = 1;
        return;
    }
    if (g_scene_terrain.heights) terrain_free(&g_scene_terrain);
    if (!terrain_init(&g_scene_terrain, DUST_TERRAIN_W, DUST_TERRAIN_H, DUST_CELL, DUST_ORIGIN_X, DUST_ORIGIN_Z)) return;
    terrain_clear(&g_scene_terrain, 2.0f);
    for (int gz = 0; gz < g_scene_terrain.height; gz++) {
        for (int gx = 0; gx < g_scene_terrain.width; gx++) {
            float wx = g_scene_terrain.origin_x + gx * g_scene_terrain.cell_size;
            float wz = g_scene_terrain.origin_z + gz * g_scene_terrain.cell_size;
            float h = 5.0f;
            h += 2.2f * sinf(wx * 0.0065f) + 1.8f * cosf(wz * 0.0072f);
            h += 0.7f * sinf((wx + wz) * 0.015f);
            h += 0.018f * wx;
            float mid_shape = expf(-(wz * wz) / (2.0f * 190.0f * 190.0f));
            h += 4.5f * mid_shape;
            float underpass = expf(-((wx - 5.0f) * (wx - 5.0f)) / (2.0f * 120.0f * 120.0f)) * expf(-((wz + 170.0f) * (wz + 170.0f)) / (2.0f * 120.0f * 120.0f));
            h -= 14.0f * underpass;
            float a_terrace = expf(-((wx - DUST_A_SITE_X) * (wx - DUST_A_SITE_X)) / (2.0f * 180.0f * 180.0f)) * expf(-((wz - DUST_A_SITE_Z) * (wz - DUST_A_SITE_Z)) / (2.0f * 180.0f * 180.0f));
            float b_terrace = expf(-((wx - DUST_B_SITE_X) * (wx - DUST_B_SITE_X)) / (2.0f * 170.0f * 170.0f)) * expf(-((wz - DUST_B_SITE_Z) * (wz - DUST_B_SITE_Z)) / (2.0f * 170.0f * 170.0f));
            h += 7.0f * a_terrace;
            h += 6.0f * b_terrace;
            terrain_set_height(&g_scene_terrain, gx, gz, h);
        }
    }
    vox_terrain_stamp(&g_scene_terrain, DUST_ATTACK_SPAWN_X, DUST_ATTACK_SPAWN_Z, 120.0f, 4.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, DUST_DEFEND_SPAWN_X, DUST_DEFEND_SPAWN_Z, 120.0f, 14.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, DUST_MID_X, DUST_MID_Z, 220.0f, 8.0f, 0.7f);
    vox_terrain_stamp(&g_scene_terrain, DUST_UNDERPASS_X, DUST_UNDERPASS_Z, 130.0f, -9.0f, 1.0f);
    vox_terrain_smooth(&g_scene_terrain, 2, 0.5f);
    printf("[DUST] terrain initialized %dx%d cell=%.1f origin=(%.1f, %.1f)\n",
           g_scene_terrain.width, g_scene_terrain.height, g_scene_terrain.cell_size,
           g_scene_terrain.origin_x, g_scene_terrain.origin_z);
    g_scene_terrain_scene_id = SCENE_DUST_COMPOUND;
}

static inline void init_stadium_terrain(void) {
    if (g_scene_terrain_scene_id == SCENE_STADIUM && g_scene_terrain.heights) {
        g_scene_terrain.active = 1;
        return;
    }
    if (g_scene_terrain.heights) terrain_free(&g_scene_terrain);
    if (!terrain_init(&g_scene_terrain, STADIUM_TERRAIN_W, STADIUM_TERRAIN_H, STADIUM_CELL, STADIUM_ORIGIN_X, STADIUM_ORIGIN_Z)) return;
    terrain_clear(&g_scene_terrain, 10.0f);

    for (int gz = 0; gz < g_scene_terrain.height; gz++) {
        for (int gx = 0; gx < g_scene_terrain.width; gx++) {
            float wx = g_scene_terrain.origin_x + gx * g_scene_terrain.cell_size;
            float wz = g_scene_terrain.origin_z + gz * g_scene_terrain.cell_size;

            float r = sqrtf(wx * wx + wz * wz);
            float ring = fminf(1.0f, fmaxf(0.0f, (r - 320.0f) / 600.0f));
            float h = 7.5f + ring * 20.0f;

            h += sinf(wx * 0.0052f) * 2.3f;
            h += cosf(wz * 0.0059f) * 2.1f;
            h += sinf((wx - wz) * 0.0083f) * 1.4f;

            float north_ridge = expf(-((wx + 140.0f) * (wx + 140.0f)) / (2.0f * 360.0f * 360.0f))
                              * expf(-((wz - 580.0f) * (wz - 580.0f)) / (2.0f * 210.0f * 210.0f));
            float west_bowl = expf(-((wx + 650.0f) * (wx + 650.0f)) / (2.0f * 260.0f * 260.0f))
                            * expf(-((wz + 40.0f) * (wz + 40.0f)) / (2.0f * 340.0f * 340.0f));
            float southeast_berm = expf(-((wx - 550.0f) * (wx - 550.0f)) / (2.0f * 300.0f * 300.0f))
                                 * expf(-((wz + 520.0f) * (wz + 520.0f)) / (2.0f * 250.0f * 250.0f));
            h += north_ridge * 22.0f;
            h -= west_bowl * 12.0f;
            h += southeast_berm * 14.0f;

            float core_flat = expf(-(wx * wx) / (2.0f * 300.0f * 300.0f)) * expf(-(wz * wz) / (2.0f * 300.0f * 300.0f));
            h = h * (1.0f - core_flat) + 3.0f * core_flat;

            float road = stadium_track_weight_at(wx, wz);
            if (road > 0.0f) {
                float road_profile = 5.5f + 1.4f * sinf(wx * 0.004f + wz * 0.003f);
                h = h * (1.0f - road * 0.88f) + road_profile * road * 0.88f;
                float d = stadium_road_distance(wx, wz);
                float shoulder = 1.0f - fminf(1.0f, fabsf(d - 64.0f) / 28.0f);
                if (shoulder > 0.0f) h += shoulder * 3.4f;
            }

            h += vox_hash_noise(wx * 0.7f, wz * 0.7f) * 1.0f;
            terrain_set_height(&g_scene_terrain, gx, gz, h);
        }
    }

    /* Keep the recognizable stadium center flat while raising selected outer sections for rally flow. */
    vox_terrain_stamp(&g_scene_terrain, 0.0f, 0.0f, 325.0f, 3.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, -120.0f, 620.0f, 210.0f, 36.0f, 0.8f);
    vox_terrain_stamp(&g_scene_terrain, 580.0f, -520.0f, 240.0f, 26.0f, 0.7f);
    vox_terrain_stamp(&g_scene_terrain, -680.0f, 220.0f, 220.0f, 18.0f, 0.7f);
    vox_terrain_smooth(&g_scene_terrain, 3, 0.44f);

    printf("[STADIUM] terrain initialized %dx%d cell=%.1f origin=(%.1f, %.1f)\n",
           g_scene_terrain.width, g_scene_terrain.height, g_scene_terrain.cell_size,
           g_scene_terrain.origin_x, g_scene_terrain.origin_z);
    g_scene_terrain_scene_id = SCENE_STADIUM;
}

static inline void init_poo_poo_island_terrain(void) {
    if (g_scene_terrain_scene_id == SCENE_POO_POO_ISLAND && g_scene_terrain.heights) {
        g_scene_terrain.active = 1;
        return;
    }
    if (g_scene_terrain.heights) terrain_free(&g_scene_terrain);
    if (!terrain_init(&g_scene_terrain, POO_POO_ISLAND_TERRAIN_W, POO_POO_ISLAND_TERRAIN_H,
                      POO_POO_ISLAND_CELL, POO_POO_ISLAND_ORIGIN_X, POO_POO_ISLAND_ORIGIN_Z)) return;
    terrain_clear(&g_scene_terrain, -8.0f);
    for (int gz = 0; gz < g_scene_terrain.height; gz++) {
        for (int gx = 0; gx < g_scene_terrain.width; gx++) {
            float wx = g_scene_terrain.origin_x + gx * g_scene_terrain.cell_size;
            float wz = g_scene_terrain.origin_z + gz * g_scene_terrain.cell_size;
            float radius_n = sqrtf(wx * wx + wz * wz) / 1180.0f;
            float island_mask = 1.0f - fminf(1.0f, radius_n);
            island_mask = island_mask * island_mask * (3.0f - 2.0f * island_mask);
            float h = -22.0f + island_mask * 38.0f;
            h += sinf(wx * 0.0055f + wz * 0.0023f) * 2.0f;
            h += cosf(wz * 0.0047f - wx * 0.0017f) * 1.7f;
            h += sinf((wx + wz) * 0.008f) * 1.1f;
            float town = expf(-((wx - POO_POO_HUB_X) * (wx - POO_POO_HUB_X)) / (2.0f * 240.0f * 240.0f))
                       * expf(-((wz - POO_POO_HUB_Z) * (wz - POO_POO_HUB_Z)) / (2.0f * 220.0f * 220.0f));
            float marina = expf(-((wx - POO_POO_MARINA_X) * (wx - POO_POO_MARINA_X)) / (2.0f * 180.0f * 180.0f))
                         * expf(-((wz - POO_POO_MARINA_Z) * (wz - POO_POO_MARINA_Z)) / (2.0f * 160.0f * 160.0f));
            float beach = expf(-((wx - POO_POO_BEACH_X) * (wx - POO_POO_BEACH_X)) / (2.0f * 250.0f * 250.0f))
                        * expf(-((wz - POO_POO_BEACH_Z) * (wz - POO_POO_BEACH_Z)) / (2.0f * 190.0f * 190.0f));
            float volcano = expf(-((wx - POO_POO_VOLCANO_X) * (wx - POO_POO_VOLCANO_X)) / (2.0f * 260.0f * 260.0f))
                          * expf(-((wz - POO_POO_VOLCANO_Z) * (wz - POO_POO_VOLCANO_Z)) / (2.0f * 250.0f * 250.0f));
            float lighthouse = expf(-((wx - POO_POO_LIGHTHOUSE_X) * (wx - POO_POO_LIGHTHOUSE_X)) / (2.0f * 180.0f * 180.0f))
                             * expf(-((wz - POO_POO_LIGHTHOUSE_Z) * (wz - POO_POO_LIGHTHOUSE_Z)) / (2.0f * 180.0f * 180.0f));
            h += town * 15.0f + marina * 6.0f;
            h -= beach * 9.0f;
            h += lighthouse * 11.0f;
            h += volcano * 66.0f;
            h += island_mask * vox_hash_noise(wx * 0.8f, wz * 0.8f) * 1.5f;
            terrain_set_height(&g_scene_terrain, gx, gz, h);
        }
    }
    vox_terrain_stamp(&g_scene_terrain, POO_POO_HUB_X, POO_POO_HUB_Z, 250.0f, 18.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, POO_POO_MARINA_X, POO_POO_MARINA_Z, 180.0f, 9.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, POO_POO_BEACH_X, POO_POO_BEACH_Z, 260.0f, 2.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, -60.0f, 100.0f, 240.0f, 24.0f, 0.7f);
    vox_terrain_stamp(&g_scene_terrain, 320.0f, 250.0f, 260.0f, 34.0f, 0.8f);
    vox_terrain_stamp(&g_scene_terrain, POO_POO_VOLCANO_X, POO_POO_VOLCANO_Z, 280.0f, 68.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, POO_POO_VOLCANO_X, POO_POO_VOLCANO_Z, 120.0f, 86.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, POO_POO_LIGHTHOUSE_X, POO_POO_LIGHTHOUSE_Z, 140.0f, 28.0f, 1.0f);
    vox_terrain_stamp(&g_scene_terrain, 710.0f, -410.0f, 120.0f, 22.0f, 0.9f);
    vox_terrain_smooth(&g_scene_terrain, 3, 0.46f);
    printf("[POO_POO_ISLAND] terrain initialized %dx%d cell=%.1f origin=(%.1f, %.1f)\n",
           g_scene_terrain.width, g_scene_terrain.height, g_scene_terrain.cell_size,
           g_scene_terrain.origin_x, g_scene_terrain.origin_z);
    g_scene_terrain_scene_id = SCENE_POO_POO_ISLAND;
}

static inline int scene_get_team_base_marker(int scene_id, int team_id,
                                             float *x, float *y, float *z,
                                             float *sx, float *sy, float *sz) {
    if (scene_id == SCENE_VOXWORLD) {
        *x = (team_id == 0) ? VOXWORLD_BASE_RED_X : VOXWORLD_BASE_BLUE_X;
        *z = VOXWORLD_BASE_Z;
        *y = voxworld_height_at(*x, *z) + 9.0f;
        *sx = 22.0f; *sy = 8.0f; *sz = 22.0f;
        return 1;
    }
    if (scene_id == SCENE_DUST_COMPOUND) {
        *x = (team_id == 0) ? -430.0f : 430.0f;
        *z = (team_id == 0) ? -220.0f : 220.0f;
        *y = dust_height_at(*x, *z) + 8.0f;
        *sx = 24.0f; *sy = 14.0f; *sz = 24.0f;
        return 1;
    }
    if (scene_id == SCENE_OIL_TANKER) {
        *x = (team_id == 0) ? -270.0f : 270.0f;
        *z = 0.0f;
        *y = 9.0f;
        *sx = 26.0f; *sy = 12.0f; *sz = 22.0f;
        return 1;
    }
    if (scene_id == SCENE_POO_POO_ISLAND) {
        *x = (team_id == 0) ? -540.0f : 620.0f;
        *z = (team_id == 0) ? -220.0f : 460.0f;
        *y = poo_poo_island_height_at(*x, *z) + 9.0f;
        *sx = 26.0f; *sy = 14.0f; *sz = 26.0f;
        return 1;
    }
    if (scene_id == SCENE_STADIUM) {
        *x = (team_id == 0) ? -310.0f : 310.0f;
        *z = 0.0f;
        *y = stadium_height_at(*x, *z) + 8.0f;
        *sx = 24.0f; *sy = 12.0f; *sz = 24.0f;
        return 1;
    }
    return 0;
}

static inline int get_ctf_pedestal_anchor(int scene_id, int team_id,
                                          float *center_x, float *center_y, float *center_z,
                                          float *size_x, float *size_y, float *size_z,
                                          float *top_y,
                                          float *flag_x, float *flag_y, float *flag_z) {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float sx = 0.0f, sy = 0.0f, sz = 0.0f;

    if (scene_id == SCENE_OIL_TANKER) {
        x = (team_id == 0) ? -270.0f : 270.0f;
        z = 0.0f;
        sx = 18.0f; sy = 6.0f; sz = 18.0f;
        y = 7.0f;
    } else if (!scene_get_team_base_marker(scene_id, team_id, &x, &y, &z, &sx, &sy, &sz)) {
        return 0;
    } else {
        sx = fmaxf(14.0f, sx * 0.5f);
        sy = fmaxf(6.0f, sy * 0.5f);
        sz = fmaxf(14.0f, sz * 0.5f);
    }

    float pedestal_top_y = y + sy * 0.5f;
    float home_flag_x = x;
    float home_flag_y = pedestal_top_y + 6.0f;
    float home_flag_z = z;

    if (center_x) *center_x = x;
    if (center_y) *center_y = y;
    if (center_z) *center_z = z;
    if (size_x) *size_x = sx;
    if (size_y) *size_y = sy;
    if (size_z) *size_z = sz;
    if (top_y) *top_y = pedestal_top_y;
    if (flag_x) *flag_x = home_flag_x;
    if (flag_y) *flag_y = home_flag_y;
    if (flag_z) *flag_z = home_flag_z;
    return 1;
}

static inline int get_ctf_flag_home(int scene_id, int team_id, float *x, float *y, float *z) {
    if (get_ctf_pedestal_anchor(scene_id, team_id,
                                NULL, NULL, NULL,
                                NULL, NULL, NULL,
                                NULL,
                                x, y, z)) return 1;
    if (scene_id == SCENE_VOXWORLD) {
        *x = (team_id == 0) ? voxworld_flag_home_red.x : voxworld_flag_home_blue.x;
        *z = (team_id == 0) ? voxworld_flag_home_red.y : voxworld_flag_home_blue.y;
        *y = voxworld_height_at(*x, *z) + 8.0f;
        return 1;
    }
    float sx = 0.0f, sy = 0.0f, sz = 0.0f;
    if (scene_get_team_base_marker(scene_id, team_id, x, y, z, &sx, &sy, &sz)) return 1;
    return 0;
}

static inline int get_ctf_capture_zone(int scene_id, int team_id, float *x, float *y, float *z, float *radius) {
    if (!get_ctf_flag_home(scene_id, team_id, x, y, z)) return 0;
    if (radius) *radius = (scene_id == SCENE_OIL_TANKER) ? 42.0f : 46.0f;
    return 1;
}

// custom_level_pick_spawner (S459-58) -- real, author-placed spawn-point selection for
// SCENE_CUSTOM_LEVEL, team/FFA-aware. `team` is CUSTOM_LEVEL_SPAWNER_TEAM_RED/_BLUE for a real
// team-mode player, or CUSTOM_LEVEL_SPAWNER_TEAM_FFA for an FFA player -- founder real-time:
// "actual make them team based but fall back to ffa": prefer a spawner tagged for the player's
// own real team; if none exists, fall back to an FFA-tagged spawner (the real fallback for both
// FFA matches AND a team match missing that team's own spawner); if the level has no matching
// spawner of EITHER kind, return 0 so the caller falls back to the already-built S459-57
// computed-scatter logic -- a real, honest "author placed zero usable spawners" case, never a
// crash or an out-of-bounds read. Deterministic per-slot selection (not random) so multiple
// players spread across whatever real spawners exist instead of clustering by chance, same real
// reasoning as scene_spawn_point's own golden-angle scatter.
static inline int custom_level_pick_spawner(int team, int slot, float *out_x, float *out_y, float *out_z) {
    if (g_custom_level_spawner_count <= 0) return 0;
    int team_matches[CUSTOM_LEVEL_MAX_SPAWNERS];
    int team_match_count = 0;
    int ffa_matches[CUSTOM_LEVEL_MAX_SPAWNERS];
    int ffa_match_count = 0;
    for (int i = 0; i < g_custom_level_spawner_count; i++) {
        if (g_custom_level_spawner_team[i] == team) {
            team_matches[team_match_count++] = i;
        } else if (g_custom_level_spawner_team[i] == CUSTOM_LEVEL_SPAWNER_TEAM_FFA) {
            ffa_matches[ffa_match_count++] = i;
        }
    }
    int idx;
    if (team_match_count > 0) {
        idx = team_matches[((slot % team_match_count) + team_match_count) % team_match_count];
    } else if (ffa_match_count > 0) {
        idx = ffa_matches[((slot % ffa_match_count) + ffa_match_count) % ffa_match_count];
    } else {
        return 0;
    }
    *out_x = g_custom_level_spawner_x[idx];
    *out_y = g_custom_level_spawner_y[idx];
    *out_z = g_custom_level_spawner_z[idx];
    return 1;
}

// custom_level_pick_spawner_by_id (S491, founder real-time -- GTA-style building interiors: "how
// can i specify which spawner the exit leads to for the seamless experience of exiting the
// building"). A real, minimal, additive sibling to custom_level_pick_spawner above -- not a
// replacement, not team/FFA-aware at all (a specifically-targeted exit doesn't care about team
// balance, it cares about one exact author-placed spot). spawner_id <= 0 (LevelExit's own "no
// specific target" sentinel) or no matching spawner found (a stale reference -- the target was
// renamed/deleted since this exit was authored) both return 0, the same real, honest "no match"
// contract every other pick function here already uses -- the caller falls back to the normal
// team/FFA selection, never crashes or silently mis-teleports.
static inline int custom_level_pick_spawner_by_id(int spawner_id, float *out_x, float *out_y, float *out_z) {
    if (spawner_id <= 0) return 0;
    for (int i = 0; i < g_custom_level_spawner_count; i++) {
        if (g_custom_level_spawner_id[i] == spawner_id) {
            *out_x = g_custom_level_spawner_x[i];
            *out_y = g_custom_level_spawner_y[i];
            *out_z = g_custom_level_spawner_z[i];
            return 1;
        }
    }
    return 0;
}

static inline void scene_spawn_point(int scene_id, int slot, float *out_x, float *out_y, float *out_z) {
    if (scene_id == SCENE_GARAGE_OSAKA) {
        float offsets[] = {-20.0f, 0.0f, 20.0f, -10.0f, 10.0f};
        int idx = slot % 5;
        *out_x = offsets[idx];
        *out_y = 2.0f;
        *out_z = 20.0f;
        return;
    }
    if (scene_id == SCENE_VOXWORLD) {
        const Vec2 *pts = voxworld_spawn_points_ffa;
        int count = (int)(sizeof(voxworld_spawn_points_ffa) / sizeof(Vec2));
        int idx = slot % count;
        *out_x = pts[idx].x;
        *out_z = pts[idx].y;
        *out_y = voxworld_height_at(*out_x, *out_z) + 6.0f;
        return;
    }
    if (scene_id == SCENE_DUST_COMPOUND) {
        int count = (int)(sizeof(dust_spawn_points_dm) / sizeof(Vec2));
        int idx = slot % count;
        *out_x = dust_spawn_points_dm[idx].x;
        *out_z = dust_spawn_points_dm[idx].y;
        *out_y = dust_height_at(*out_x, *out_z) + 5.5f;
        return;
    }
    if (scene_id == SCENE_CITY) {
        init_city_geo();
        const float pitch = CITY_BLOCK_SIZE + CITY_ROAD_SIZE;
        static const int anchors[][2] = {
            {0, 0}, {2, -1}, {-3, 2}, {4, 3}, {-4, -2}, {1, 4}, {-2, -4}, {6, 0}, {0, -6}
        };
        int idx = abs(slot) % (int)(sizeof(anchors) / sizeof(anchors[0]));
        *out_x = anchors[idx][0] * pitch;
        *out_y = 6.0f;
        *out_z = anchors[idx][1] * pitch;
        for (int attempt = 0; attempt < 8; attempt++) {
            int collision = 0;
            for (int i = 1; i < map_geo_city_count; i++) {
                Box b = map_geo_city[i];
                if (fabsf(*out_x - b.x) < (b.w * 0.5f + 6.0f) && fabsf(*out_z - b.z) < (b.d * 0.5f + 6.0f) && 6.0f < b.y + b.h * 0.5f) {
                    collision = 1;
                    break;
                }
            }
            if (!collision) break;
            *out_x += 0.5f * pitch;
            *out_z -= 0.35f * pitch;
        }
        return;
    }
    if (scene_id == SCENE_OIL_TANKER) {
        int count = (int)(sizeof(tanker_spawn_points_dm) / sizeof(Vec2));
        int idx = slot % count;
        *out_x = tanker_spawn_points_dm[idx].x;
        *out_z = tanker_spawn_points_dm[idx].y;
        *out_y = 6.0f;
        return;
    }
    if (scene_id == SCENE_POO_POO_ISLAND) {
        int count = (int)(sizeof(poo_poo_island_spawn_points_dm) / sizeof(Vec2));
        int idx = slot % count;
        *out_x = poo_poo_island_spawn_points_dm[idx].x;
        *out_z = poo_poo_island_spawn_points_dm[idx].y;
        *out_y = poo_poo_island_height_at(*out_x, *out_z) + 6.0f;
        return;
    }
    if (scene_id == SCENE_STADIUM) {
        int count = (int)(sizeof(stadium_spawn_points_dm) / sizeof(Vec2));
        int idx = slot % count;
        *out_x = stadium_spawn_points_dm[idx].x;
        *out_z = stadium_spawn_points_dm[idx].y;
        *out_y = stadium_height_at(*out_x, *out_z) + 6.0f;
        return;
    }
    if (scene_id == SCENE_STORY_CAVE) {
        *out_x = 0.0f;
        *out_y = 6.0f;
        *out_z = -1180.0f;
        return;
    }
    // S459-57, real, found-live bug: QUEUE uses SCENE_CUSTOM_LEVEL, which had no real case of its
    // own here -- it fell into this generic catch-all, meant as a real, harmless "unknown scene,
    // don't crash" fallback for scenes that genuinely have no map (drop from directly above, or a
    // random point up to 500 units out in an arbitrary direction). Founder real-time: "joined
    // queue no bots visible" -- confirmed live via a real diagnostic client connected straight to
    // the production server: real, server-authoritative player positions up to ~1500 units apart
    // on NEWPIT, a real, moderate-sized level (~325x320 units, live-verified via its own real
    // export JSON) that the 500-unit-radius fallback routinely spawned players well outside of
    // entirely. Real fix: compute an actual spawn point from the CURRENTLY LOADED custom level's
    // own real geometry (g_custom_level_geo, set by phys_set_custom_level) instead of a made-up
    // universal radius -- a real bounding-box center plus a real, deterministic per-slot scatter
    // (golden-angle spacing, not true randomness, so slots spread apart from each other instead of
    // clustering by chance) confined to 60% of the level's own real half-extent, well inside its
    // actual footprint. Falls back to the old generic behavior only if no custom level is
    // currently loaded at all (g_custom_level_count <= 1, i.e. only the dummy index-0 entry) --
    // a real, honest "nothing to compute a real point from" case, not silently pretending one.
    // S459-58: no PlayerState/team available at this call site (plain scene_id+slot), so only a
    // real FFA-tagged spawner can be used here -- team-aware selection happens in
    // scene_spawn_for_player below, which has the real player and calls custom_level_pick_spawner
    // directly before ever reaching this function for SCENE_CUSTOM_LEVEL.
    if (scene_id == SCENE_CUSTOM_LEVEL && custom_level_pick_spawner(CUSTOM_LEVEL_SPAWNER_TEAM_FFA, slot, out_x, out_y, out_z)) {
        return;
    }
    if (scene_id == SCENE_CUSTOM_LEVEL && g_custom_level_count > 1) {
        float min_x = 1e9f, max_x = -1e9f, min_z = 1e9f, max_z = -1e9f, max_y = -1e9f;
        for (int i = 1; i < g_custom_level_count; i++) {
            Box *b = &g_custom_level_geo[i];
            float bx0 = b->x - b->w / 2.0f, bx1 = b->x + b->w / 2.0f;
            float bz0 = b->z - b->d / 2.0f, bz1 = b->z + b->d / 2.0f;
            if (bx0 < min_x) min_x = bx0;
            if (bx1 > max_x) max_x = bx1;
            if (bz0 < min_z) min_z = bz0;
            if (bz1 > max_z) max_z = bz1;
            float top = b->y + b->h / 2.0f;
            if (top > max_y) max_y = top;
        }
        float center_x = (min_x + max_x) / 2.0f;
        float center_z = (min_z + max_z) / 2.0f;
        float half_w = (max_x - min_x) / 2.0f;
        float half_d = (max_z - min_z) / 2.0f;
        float radius = (half_w < half_d ? half_w : half_d) * 0.6f;
        // Golden-angle spacing (~2.399963 rad) -- a real, standard, deterministic technique for
        // scattering N points with no two ever landing close together, unlike slot*constant
        // (which can degenerate into overlapping rings for common small N) or true randomness
        // (which this file's own doc comment above already named as the real bug being fixed).
        float ang = (float)slot * 2.399963f;
        *out_x = center_x + cosf(ang) * radius;
        *out_z = center_z + sinf(ang) * radius;
        *out_y = max_y + 6.0f;
        return;
    }
    if (slot % 2 == 0) {
        *out_x = 0.0f; *out_z = 0.0f; *out_y = 80.0f;
    } else {
        float ang = phys_rand_f() * 6.28f;
        *out_x = sinf(ang) * 500.0f;
        *out_z = cosf(ang) * 500.0f;
        *out_y = 20.0f;
    }
}

static inline void scene_spawn_for_player(PlayerState *p, float *out_x, float *out_y, float *out_z) {
    // S459-58: real, author-placed spawn points for SCENE_CUSTOM_LEVEL, team/FFA-aware -- founder
    // real-time: "add spawners to nock so we can add spawners for ffa" / "actual make them team
    // based but fall back to ffa" / "call it red team and blue team". Only reachable here (not
    // scene_spawn_point directly) because PlayerState's own real team_id is needed to prefer a
    // team-matching spawner -- same real team_mode/team fallback convention every other scene
    // below already uses (spectator/unset team_id falls back to an id-parity split).
    if (p->scene_id == SCENE_CUSTOM_LEVEL) {
        int team_mode = phys_team_mode_enabled();
        int team = CUSTOM_LEVEL_SPAWNER_TEAM_FFA;
        if (team_mode) {
            team = p->team_id;
            if (team != CUSTOM_LEVEL_SPAWNER_TEAM_RED && team != CUSTOM_LEVEL_SPAWNER_TEAM_BLUE) team = (p->id % 2);
        }
        if (custom_level_pick_spawner(team, p->id + (int)(p->deaths * 3), out_x, out_y, out_z)) return;
        // No usable spawner of either kind (team or FFA) -- real, honest fall-through to the
        // already-built S459-57 computed-scatter logic inside scene_spawn_point.
        scene_spawn_point(p->scene_id, p->id, out_x, out_y, out_z);
        return;
    }
    if (p->scene_id != SCENE_VOXWORLD && p->scene_id != SCENE_DUST_COMPOUND &&
        p->scene_id != SCENE_OIL_TANKER && p->scene_id != SCENE_STADIUM &&
        p->scene_id != SCENE_POO_POO_ISLAND && p->scene_id != SCENE_CITY) {
        scene_spawn_point(p->scene_id, p->id, out_x, out_y, out_z);
        return;
    }
    const Vec2 *pts = voxworld_spawn_points_ffa;
    int count = (int)(sizeof(voxworld_spawn_points_ffa) / sizeof(Vec2));
    int team_mode = phys_team_mode_enabled();
    int team = p->team_id;
    if (team_mode && (team != 0 && team != 1)) team = (p->id % 2);

    if (p->scene_id == SCENE_DUST_COMPOUND) {
        pts = dust_spawn_points_dm;
        count = (int)(sizeof(dust_spawn_points_dm) / sizeof(Vec2));
    } else if (p->scene_id == SCENE_OIL_TANKER) {
        pts = tanker_spawn_points_dm;
        count = (int)(sizeof(tanker_spawn_points_dm) / sizeof(Vec2));
    } else if (p->scene_id == SCENE_STADIUM) {
        pts = stadium_spawn_points_dm;
        count = (int)(sizeof(stadium_spawn_points_dm) / sizeof(Vec2));
    } else if (p->scene_id == SCENE_POO_POO_ISLAND) {
        pts = poo_poo_island_spawn_points_dm;
        count = (int)(sizeof(poo_poo_island_spawn_points_dm) / sizeof(Vec2));
    }

    if (team_mode && p->scene_id == SCENE_VOXWORLD) {
        if (team == 0) {
            pts = voxworld_spawn_points_red;
            count = (int)(sizeof(voxworld_spawn_points_red) / sizeof(Vec2));
        } else if (team == 1) {
            pts = voxworld_spawn_points_blue;
            count = (int)(sizeof(voxworld_spawn_points_blue) / sizeof(Vec2));
        }
    } else if (team_mode && p->scene_id == SCENE_DUST_COMPOUND) {
        if (team == 0) {
            pts = dust_spawn_points_attack;
            count = (int)(sizeof(dust_spawn_points_attack) / sizeof(Vec2));
        } else if (team == 1) {
            pts = dust_spawn_points_defend;
            count = (int)(sizeof(dust_spawn_points_defend) / sizeof(Vec2));
        }
    } else if (team_mode && p->scene_id == SCENE_OIL_TANKER) {
        if (team == 0) {
            pts = tanker_spawn_points_red;
            count = (int)(sizeof(tanker_spawn_points_red) / sizeof(Vec2));
        } else if (team == 1) {
            pts = tanker_spawn_points_blue;
            count = (int)(sizeof(tanker_spawn_points_blue) / sizeof(Vec2));
        }
    } else if (team_mode && p->scene_id == SCENE_STADIUM) {
        if (team == 0) {
            pts = stadium_spawn_points_red;
            count = (int)(sizeof(stadium_spawn_points_red) / sizeof(Vec2));
        } else if (team == 1) {
            pts = stadium_spawn_points_blue;
            count = (int)(sizeof(stadium_spawn_points_blue) / sizeof(Vec2));
        }
    } else if (team_mode && p->scene_id == SCENE_POO_POO_ISLAND) {
        if (team == 0) {
            pts = poo_poo_island_spawn_points_red;
            count = (int)(sizeof(poo_poo_island_spawn_points_red) / sizeof(Vec2));
        } else if (team == 1) {
            pts = poo_poo_island_spawn_points_blue;
            count = (int)(sizeof(poo_poo_island_spawn_points_blue) / sizeof(Vec2));
        }
    }

    int idx = (p->id + (int)(p->deaths * 3)) % count;
    *out_x = pts[idx].x;
    *out_z = pts[idx].y;
    *out_y = (p->scene_id == SCENE_DUST_COMPOUND)
        ? (dust_height_at(*out_x, *out_z) + 5.5f)
        : (p->scene_id == SCENE_OIL_TANKER
            ? 6.0f
            : (p->scene_id == SCENE_STADIUM
                ? (stadium_height_at(*out_x, *out_z) + 6.0f)
                : (p->scene_id == SCENE_POO_POO_ISLAND ? (poo_poo_island_height_at(*out_x, *out_z) + 6.0f)
                                                        : (voxworld_height_at(*out_x, *out_z) + 6.0f))));

    if (team_mode && (p->scene_id == SCENE_OIL_TANKER || p->scene_id == SCENE_STADIUM) && p->deaths == 0) {
        printf("[%s] team spawn sets red=%d blue=%d\n",
               p->scene_id == SCENE_OIL_TANKER ? "OIL_TANKER" : "STADIUM",
               p->scene_id == SCENE_OIL_TANKER ? (int)(sizeof(tanker_spawn_points_red) / sizeof(Vec2)) : (int)(sizeof(stadium_spawn_points_red) / sizeof(Vec2)),
               p->scene_id == SCENE_OIL_TANKER ? (int)(sizeof(tanker_spawn_points_blue) / sizeof(Vec2)) : (int)(sizeof(stadium_spawn_points_blue) / sizeof(Vec2)));
    }
}

static inline void scene_force_spawn(PlayerState *p) {
    float sx = 0.0f, sy = 0.0f, sz = 0.0f;
    phys_set_scene(p->scene_id);
    scene_spawn_for_player(p, &sx, &sy, &sz);
    p->x = sx; p->y = sy; p->z = sz;
    p->vx = 0.0f; p->vy = 0.0f; p->vz = 0.0f;
}

static inline void scene_safety_check(PlayerState *p) {
    if (!isfinite(p->x) || !isfinite(p->y) || !isfinite(p->z)) {
        scene_force_spawn(p);
        return;
    }
    if (p->scene_id == SCENE_GARAGE_OSAKA) {
        if (p->y < GARAGE_KILL_Y ||
            p->x < -GARAGE_BOUNDS_X || p->x > GARAGE_BOUNDS_X ||
            p->z < -GARAGE_BOUNDS_Z || p->z > GARAGE_BOUNDS_Z) {
            scene_force_spawn(p);
        }
        return;
    }
    if (p->scene_id == SCENE_STADIUM) {
        if (p->y < STADIUM_KILL_Y ||
            p->x < -STADIUM_BOUNDS_X || p->x > STADIUM_BOUNDS_X ||
            p->z < -STADIUM_BOUNDS_Z || p->z > STADIUM_BOUNDS_Z) {
            scene_force_spawn(p);
        }
        return;
    }
    if (p->scene_id == SCENE_VOXWORLD) {
        if (p->y < VOXWORLD_KILL_Y ||
            p->x < -VOXWORLD_BOUNDS_X || p->x > VOXWORLD_BOUNDS_X ||
            p->z < -VOXWORLD_BOUNDS_Z || p->z > VOXWORLD_BOUNDS_Z) {
            scene_force_spawn(p);
        }
        return;
    }
    if (p->scene_id == SCENE_DUST_COMPOUND) {
        if (p->y < DUST_KILL_Y ||
            p->x < -DUST_BOUNDS_X || p->x > DUST_BOUNDS_X ||
            p->z < -DUST_BOUNDS_Z || p->z > DUST_BOUNDS_Z) {
            scene_force_spawn(p);
        }
        return;
    }
    if (p->scene_id == SCENE_CITY) {
        if (p->y < CITY_KILL_Y) {
            scene_force_spawn(p);
            return;
        }
        float out_x = fabsf(p->x) - CITY_SOFT_X;
        float out_z = fabsf(p->z) - CITY_SOFT_Z;
        if (out_x > 0.0f) {
            float dir = (p->x > 0.0f) ? -1.0f : 1.0f;
            p->vx += dir * CITY_EDGE_PUSH * (1.0f + out_x / 320.0f);
            p->vx *= CITY_EDGE_FRICTION;
            p->vz *= 0.992f;
        }
        if (out_z > 0.0f) {
            float dir = (p->z > 0.0f) ? -1.0f : 1.0f;
            p->vz += dir * CITY_EDGE_PUSH * (1.0f + out_z / 320.0f);
            p->vz *= CITY_EDGE_FRICTION;
            p->vx *= 0.992f;
        }
        return;
    }
    if (p->scene_id == SCENE_OIL_TANKER) {
        if (p->y < TANKER_KILL_Y ||
            p->x < -TANKER_BOUNDS_X || p->x > TANKER_BOUNDS_X ||
            p->z < -TANKER_BOUNDS_Z || p->z > TANKER_BOUNDS_Z) {
            scene_force_spawn(p);
        }
        return;
    }
    if (p->scene_id == SCENE_POO_POO_ISLAND) {
        if (p->y < POO_POO_ISLAND_KILL_Y ||
            p->x < -POO_POO_ISLAND_BOUNDS_X || p->x > POO_POO_ISLAND_BOUNDS_X ||
            p->z < -POO_POO_ISLAND_BOUNDS_Z || p->z > POO_POO_ISLAND_BOUNDS_Z) {
            scene_force_spawn(p);
        }
        return;
    }
    if (p->scene_id == SCENE_STORY_CAVE) {
        if (p->y < STORY_CAVE_KILL_Y ||
            p->x < -STORY_CAVE_BOUNDS_X || p->x > STORY_CAVE_BOUNDS_X ||
            p->z < -STORY_CAVE_BOUNDS_Z || p->z > STORY_CAVE_BOUNDS_Z) {
            scene_force_spawn(p);
        }
    }
}

static inline int scene_portal_active(int scene_id) {
    return scene_id == SCENE_GARAGE_OSAKA || scene_id == SCENE_STADIUM ||
           scene_id == SCENE_VOXWORLD || scene_id == SCENE_DUST_COMPOUND ||
           scene_id == SCENE_OIL_TANKER || scene_id == SCENE_POO_POO_ISLAND;
}

static inline int portal_resolve_destination(int current_scene, int portal_id, int slot,
                                             int *out_scene, float *out_x, float *out_y, float *out_z) {
    if (!out_scene || !out_x || !out_y || !out_z) return 0;
    if (current_scene == SCENE_GARAGE_OSAKA && portal_id == PORTAL_ID_GARAGE_EXIT) {
        *out_scene = SCENE_STADIUM;
        scene_spawn_point(*out_scene, slot, out_x, out_y, out_z);
        return 1;
    }
    if (current_scene == SCENE_STADIUM && portal_id == PORTAL_ID_GARAGE_EXIT) {
        *out_scene = SCENE_GARAGE_OSAKA;
        scene_spawn_point(*out_scene, slot, out_x, out_y, out_z);
        return 1;
    }
    if (current_scene == SCENE_GARAGE_OSAKA && portal_id == PORTAL_ID_GARAGE_TO_VOXWORLD) {
        *out_scene = SCENE_VOXWORLD;
        *out_x = -420.0f;
        *out_y = 8.0f;
        *out_z = 180.0f;
        return 1;
    }
    if (current_scene == SCENE_GARAGE_OSAKA && portal_id == PORTAL_ID_GARAGE_TO_DUST) {
        *out_scene = SCENE_DUST_COMPOUND;
        *out_x = DUST_ATTACK_SPAWN_X + 20.0f;
        *out_y = 9.0f;
        *out_z = DUST_ATTACK_SPAWN_Z;
        return 1;
    }
    if (current_scene == SCENE_GARAGE_OSAKA && portal_id == PORTAL_ID_GARAGE_TO_TANKER) {
        *out_scene = SCENE_OIL_TANKER;
        *out_x = -265.0f;
        *out_y = 6.0f;
        *out_z = 0.0f;
        return 1;
    }
    if (current_scene == SCENE_GARAGE_OSAKA && portal_id == PORTAL_ID_GARAGE_TO_POO_POO_ISLAND) {
        *out_scene = SCENE_POO_POO_ISLAND;
        *out_x = POO_POO_HUB_X;
        *out_y = poo_poo_island_height_at(POO_POO_HUB_X, POO_POO_HUB_Z) + 7.0f;
        *out_z = POO_POO_HUB_Z;
        return 1;
    }
    if (current_scene == SCENE_STADIUM && portal_id == PORTAL_ID_STADIUM_TO_VOXWORLD) {
        *out_scene = SCENE_VOXWORLD;
        *out_x = STADIUM_EDGE_TELEPORT_X;
        *out_y = STADIUM_EDGE_TELEPORT_Y;
        *out_z = STADIUM_EDGE_TELEPORT_Z;
        return 1;
    }
    if (current_scene == SCENE_VOXWORLD && portal_id == PORTAL_ID_VOXWORLD_TO_STADIUM) {
        *out_scene = SCENE_STADIUM;
        *out_x = STADIUM_EDGE_PORTAL_X - 20.0f;
        *out_y = STADIUM_EDGE_PORTAL_Y;
        *out_z = STADIUM_EDGE_PORTAL_Z;
        return 1;
    }
    if (current_scene == SCENE_DUST_COMPOUND && portal_id == PORTAL_ID_DUST_TO_GARAGE) {
        *out_scene = SCENE_GARAGE_OSAKA;
        *out_x = GARAGE_DUST_PORTAL_X + 10.0f;
        *out_y = GARAGE_DUST_PORTAL_Y;
        *out_z = GARAGE_DUST_PORTAL_Z;
        return 1;
    }
    if (current_scene == SCENE_OIL_TANKER && portal_id == PORTAL_ID_TANKER_TO_GARAGE) {
        *out_scene = SCENE_GARAGE_OSAKA;
        *out_x = GARAGE_TANKER_PORTAL_X + 10.0f;
        *out_y = GARAGE_TANKER_PORTAL_Y;
        *out_z = GARAGE_TANKER_PORTAL_Z;
        return 1;
    }
    if (current_scene == SCENE_POO_POO_ISLAND && portal_id == PORTAL_ID_POO_POO_ISLAND_TO_GARAGE) {
        *out_scene = SCENE_GARAGE_OSAKA;
        *out_x = GARAGE_POO_POO_PORTAL_X - 10.0f;
        *out_y = GARAGE_POO_POO_PORTAL_Y;
        *out_z = GARAGE_POO_POO_PORTAL_Z;
        return 1;
    }
    return 0;
}

static inline void scene_portal_info(int scene_id, float *out_x, float *out_y, float *out_z, float *out_radius) {
    if (scene_id == SCENE_GARAGE_OSAKA) {
        *out_x = GARAGE_PORTAL_X;
        *out_y = GARAGE_PORTAL_Y;
        *out_z = GARAGE_PORTAL_Z;
        *out_radius = GARAGE_PORTAL_RADIUS;
    } else if (scene_id == SCENE_STADIUM) {
        *out_x = STADIUM_PORTAL_X;
        *out_y = STADIUM_PORTAL_Y;
        *out_z = STADIUM_PORTAL_Z;
        *out_radius = STADIUM_PORTAL_RADIUS;
    } else if (scene_id == SCENE_VOXWORLD) {
        *out_x = VOXWORLD_PORTAL_X;
        *out_y = VOXWORLD_PORTAL_Y;
        *out_z = VOXWORLD_PORTAL_Z;
        *out_radius = VOXWORLD_PORTAL_RADIUS;
    } else if (scene_id == SCENE_DUST_COMPOUND) {
        *out_x = DUST_PORTAL_X;
        *out_y = DUST_PORTAL_Y;
        *out_z = DUST_PORTAL_Z;
        *out_radius = DUST_PORTAL_RADIUS;
    } else if (scene_id == SCENE_OIL_TANKER) {
        *out_x = TANKER_PORTAL_X;
        *out_y = TANKER_PORTAL_Y;
        *out_z = TANKER_PORTAL_Z;
        *out_radius = TANKER_PORTAL_RADIUS;
    } else if (scene_id == SCENE_POO_POO_ISLAND) {
        *out_x = POO_POO_ISLAND_PORTAL_X;
        *out_y = POO_POO_ISLAND_PORTAL_Y;
        *out_z = POO_POO_ISLAND_PORTAL_Z;
        *out_radius = POO_POO_ISLAND_PORTAL_RADIUS;
    } else {
        *out_x = 0.0f; *out_y = 0.0f; *out_z = 0.0f; *out_radius = 0.0f;
    }
}

static inline const VehiclePad *scene_vehicle_pads(int scene_id, int *out_count) {
    if (scene_id == SCENE_GARAGE_OSAKA) {
        if (out_count) *out_count = (int)(sizeof(garage_vehicle_pads) / sizeof(VehiclePad));
        return garage_vehicle_pads;
    }
    if (scene_id == SCENE_VOXWORLD) {
        if (out_count) *out_count = (int)(sizeof(voxworld_vehicle_pads) / sizeof(VehiclePad));
        return voxworld_vehicle_pads;
    }
    if (out_count) *out_count = 0;
    return NULL;
}

static inline const Vec2 *voxworld_get_flag_homes(int *out_count) {
    /* clang rejects a static initializer built from another const object's members (gcc folds it); fill at call time */
    static Vec2 homes[2];
    homes[0].x = voxworld_flag_home_red.x;  homes[0].y = voxworld_flag_home_red.y;
    homes[1].x = voxworld_flag_home_blue.x; homes[1].y = voxworld_flag_home_blue.y;
    if (out_count) *out_count = 2;
    return homes;
}

static inline const VoxRouteAnchor *voxworld_get_route_anchors(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(voxworld_route_anchors) / sizeof(VoxRouteAnchor));
    return voxworld_route_anchors;
}

static inline const VoxRouteAnchor *dust_get_route_anchors(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(dust_route_anchors) / sizeof(VoxRouteAnchor));
    return dust_route_anchors;
}

static inline const VoxRouteAnchor *dust_get_objective_anchors(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(dust_objective_anchors) / sizeof(VoxRouteAnchor));
    return dust_objective_anchors;
}

static inline const Vec2 *dust_get_spawn_points_attack(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(dust_spawn_points_attack) / sizeof(Vec2));
    return dust_spawn_points_attack;
}

static inline const Vec2 *dust_get_spawn_points_defend(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(dust_spawn_points_defend) / sizeof(Vec2));
    return dust_spawn_points_defend;
}

static inline const Vec2 *dust_get_spawn_points_dm(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(dust_spawn_points_dm) / sizeof(Vec2));
    return dust_spawn_points_dm;
}

static inline const Vec2 *poo_poo_island_get_spawn_points(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(poo_poo_island_spawn_points_dm) / sizeof(Vec2));
    return poo_poo_island_spawn_points_dm;
}

static inline const VoxRouteAnchor *poo_poo_island_get_route_anchors(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(poo_poo_island_route_anchors) / sizeof(VoxRouteAnchor));
    return poo_poo_island_route_anchors;
}

static inline const VoxRouteAnchor *poo_poo_island_get_landmark_anchors(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(poo_poo_island_landmark_anchors) / sizeof(VoxRouteAnchor));
    return poo_poo_island_landmark_anchors;
}

static inline const VoxRouteAnchor *poo_poo_island_get_hub_anchors(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(poo_poo_island_hub_anchors) / sizeof(VoxRouteAnchor));
    return poo_poo_island_hub_anchors;
}

static inline const VoxRouteAnchor *poo_poo_island_get_scenic_anchors(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(poo_poo_island_scenic_anchors) / sizeof(VoxRouteAnchor));
    return poo_poo_island_scenic_anchors;
}

static inline const VoxRouteAnchor *poo_poo_island_get_activity_anchors(int *out_count) {
    if (out_count) *out_count = (int)(sizeof(poo_poo_island_activity_anchors) / sizeof(VoxRouteAnchor));
    return poo_poo_island_activity_anchors;
}

static inline int scene_portal_triggered(PlayerState *p, int *out_portal_id) {
    if (!scene_portal_active(p->scene_id)) return 0;

    if (p->scene_id == SCENE_GARAGE_OSAKA) {
        float dx_vox = p->x - GARAGE_VOX_PORTAL_X;
        float dz_vox = p->z - GARAGE_VOX_PORTAL_Z;
        float dist_sq_vox = dx_vox * dx_vox + dz_vox * dz_vox;
        if (dist_sq_vox <= (GARAGE_VOX_PORTAL_RADIUS * GARAGE_VOX_PORTAL_RADIUS)) {
            if (out_portal_id) *out_portal_id = PORTAL_ID_GARAGE_TO_VOXWORLD;
            return 1;
        }
        float dx_tanker = p->x - GARAGE_TANKER_PORTAL_X;
        float dz_tanker = p->z - GARAGE_TANKER_PORTAL_Z;
        float dist_sq_tanker = dx_tanker * dx_tanker + dz_tanker * dz_tanker;
        if (dist_sq_tanker <= (GARAGE_TANKER_PORTAL_RADIUS * GARAGE_TANKER_PORTAL_RADIUS)) {
            if (out_portal_id) *out_portal_id = PORTAL_ID_GARAGE_TO_TANKER;
            return 1;
        }
        float dx_dust = p->x - GARAGE_DUST_PORTAL_X;
        float dz_dust = p->z - GARAGE_DUST_PORTAL_Z;
        float dist_sq_dust = dx_dust * dx_dust + dz_dust * dz_dust;
        if (dist_sq_dust <= (GARAGE_DUST_PORTAL_RADIUS * GARAGE_DUST_PORTAL_RADIUS)) {
            if (out_portal_id) *out_portal_id = PORTAL_ID_GARAGE_TO_DUST;
            return 1;
        }
        float dx_poo = p->x - GARAGE_POO_POO_PORTAL_X;
        float dz_poo = p->z - GARAGE_POO_POO_PORTAL_Z;
        float dist_sq_poo = dx_poo * dx_poo + dz_poo * dz_poo;
        if (dist_sq_poo <= (GARAGE_POO_POO_PORTAL_RADIUS * GARAGE_POO_POO_PORTAL_RADIUS)) {
            if (out_portal_id) *out_portal_id = PORTAL_ID_GARAGE_TO_POO_POO_ISLAND;
            return 1;
        }
    }

    if (p->scene_id == SCENE_STADIUM) {
        float dx_main = p->x - STADIUM_PORTAL_X;
        float dz_main = p->z - STADIUM_PORTAL_Z;
        float dist_sq_main = dx_main * dx_main + dz_main * dz_main;
        if (dist_sq_main <= (STADIUM_PORTAL_RADIUS * STADIUM_PORTAL_RADIUS)) {
            if (out_portal_id) *out_portal_id = PORTAL_ID_GARAGE_EXIT;
            return 1;
        }

        float dx_edge = p->x - STADIUM_EDGE_PORTAL_X;
        float dz_edge = p->z - STADIUM_EDGE_PORTAL_Z;
        float dist_sq_edge = dx_edge * dx_edge + dz_edge * dz_edge;
        if (dist_sq_edge <= (STADIUM_EDGE_PORTAL_RADIUS * STADIUM_EDGE_PORTAL_RADIUS)) {
            if (out_portal_id) *out_portal_id = PORTAL_ID_STADIUM_TO_VOXWORLD;
            return 1;
        }
        return 0;
    }

    float portal_x = 0.0f, portal_y = 0.0f, portal_z = 0.0f, portal_radius = 0.0f;
    scene_portal_info(p->scene_id, &portal_x, &portal_y, &portal_z, &portal_radius);
    if (portal_radius <= 0.0f) return 0;
    float dx = p->x - portal_x;
    float dz = p->z - portal_z;
    float dist_sq = dx * dx + dz * dz;
    if (dist_sq <= (portal_radius * portal_radius)) {
        if (out_portal_id) {
            *out_portal_id = (p->scene_id == SCENE_VOXWORLD)
                ? PORTAL_ID_VOXWORLD_TO_STADIUM
                : (p->scene_id == SCENE_DUST_COMPOUND
                    ? PORTAL_ID_DUST_TO_GARAGE
                    : (p->scene_id == SCENE_OIL_TANKER
                        ? PORTAL_ID_TANKER_TO_GARAGE
                        : (p->scene_id == SCENE_POO_POO_ISLAND ? PORTAL_ID_POO_POO_ISLAND_TO_GARAGE : PORTAL_ID_GARAGE_EXIT)));
        }
        return 1;
    }
    return 0;
}

static inline int scene_near_vehicle_pad(int scene_id, float x, float z, float max_dist, int *out_idx) {
    int count = 0;
    const VehiclePad *pads = scene_vehicle_pads(scene_id, &count);
    if (!pads || count == 0) return 0;
    float best_dist_sq = max_dist * max_dist;
    int best_idx = -1;
    for (int i = 0; i < count; i++) {
        float dx = x - pads[i].x;
        float dz = z - pads[i].z;
        float dist_sq = dx * dx + dz * dz;
        if (dist_sq <= best_dist_sq) {
            best_dist_sq = dist_sq;
            best_idx = i;
        }
    }
    if (best_idx >= 0) {
        if (out_idx) *out_idx = best_idx;
        return 1;
    }
    return 0;
}

static inline void apply_friction_2d(Vec2 *vel, float friction, float dt) {
    float speed = sqrtf(vel->x * vel->x + vel->y * vel->y);
    if (speed <= 0.0001f) return;
    float drop = speed * friction * dt;
    float newspeed = speed - drop;
    if (newspeed < 0.0f) newspeed = 0.0f;
    float ratio = newspeed / speed;
    vel->x *= ratio;
    vel->y *= ratio;
}

static inline float norm_yaw_deg(float yaw) {
    while (yaw >= 360.0f) yaw -= 360.0f;
    while (yaw < 0.0f) yaw += 360.0f;
    return yaw;
}

static inline float clamp_pitch_deg(float pitch) {
    if (pitch > 89.0f) pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;
    return pitch;
}

static inline float angle_diff(float a, float b) {
    float d = a - b;
    while (d < -180) d += 360;
    while (d > 180) d -= 360;
    return d;
}

void reflect_vector(float *vx, float *vy, float *vz, float nx, float ny, float nz) {
    float dot = (*vx * nx) + (*vy * ny) + (*vz * nz);
    *vx = *vx - 2.0f * dot * nx;
    *vy = *vy - 2.0f * dot * ny;
    *vz = *vz - 2.0f * dot * nz;
}

static inline void katana_forward_dir(float yaw_deg, float pitch_deg, float *out_x, float *out_y, float *out_z) {
    float r = -yaw_deg * 0.0174533f;
    float rp = pitch_deg * 0.0174533f;
    float dx = sinf(r) * cosf(rp);
    float dy = sinf(rp);
    float dz = -cosf(r) * cosf(rp);
    if (dy > KATANA_DASH_UPWARD_LIMIT) dy = KATANA_DASH_UPWARD_LIMIT;
    if (dy < -KATANA_DASH_UPWARD_LIMIT) dy = -KATANA_DASH_UPWARD_LIMIT;
    float len = sqrtf(dx*dx + dy*dy + dz*dz);
    if (len < 0.0001f) { dx = 0.0f; dy = 0.0f; dz = -1.0f; len = 1.0f; }
    *out_x = dx / len; *out_y = dy / len; *out_z = dz / len;
}

static inline int katana_dash_target_seen(const PlayerState *p, int target_id) {
    for (int i = 0; i < p->dash_hit_count && i < KATANA_DASH_HIT_MAX; i++) {
        if (p->dash_hit_targets[i] == target_id) return 1;
    }
    return 0;
}

static inline void katana_dash_remember_target(PlayerState *p, int target_id) {
    if (p->dash_hit_count >= KATANA_DASH_HIT_MAX) return;
    p->dash_hit_targets[p->dash_hit_count++] = target_id;
}

static inline void phys_set_death_direction(PlayerState *target, float incoming_x, float incoming_z) {
    float away_x = incoming_x;
    float away_z = incoming_z;
    float len = sqrtf(away_x * away_x + away_z * away_z);
    if (len < 0.0001f) {
        float vel_len = sqrtf(target->vx * target->vx + target->vz * target->vz);
        if (vel_len > 0.01f) {
            away_x = target->vx / vel_len;
            away_z = target->vz / vel_len;
        } else {
            float yaw_rad = -target->yaw * 0.0174533f;
            away_x = -sinf(yaw_rad);
            away_z = cosf(yaw_rad);
        }
    } else {
        away_x /= len;
        away_z /= len;
    }
    target->death_dir_x = away_x;
    target->death_dir_z = away_z;
}

static inline void phys_enter_death_state(PlayerState *attacker, PlayerState *target, unsigned int now_ms, unsigned int respawn_delay_ms, float incoming_x, float incoming_z) {
    const float DEATH_PLANAR_CARRY = 0.10f;
    const float DEATH_PLANAR_PUSH = 0.35f;
    const float DEATH_UPWARD_LAUNCH = 0.14f;

    if (!target || target->state == STATE_DEAD) return;
    if (attacker) {
        attacker->kills++;
        attacker->accumulated_reward += 150.0f;
        attacker->hit_feedback = 30;
        // S459-52, real multikill tracking -- founder real-time: "add double kills to SHANKPIT
        // and then make the bot double kill aware in terms of rewards (spike)" / "same for
        // tripple kill" / "same for killtacular (4)". Real, standard Halo-style rolling window:
        // a kill lands within MULTIKILL_WINDOW_MS of the attacker's own previous kill extends
        // the real streak; otherwise it starts a fresh one at 1. Deliberately NOT reset by the
        // attacker's own death in between (a real kill-RATE streak, not a life streak -- matches
        // the real genre convention this naming is borrowed from). accumulated_reward's own real
        // +150 base-kill credit above stays exactly as-is; the multikill bonus is a SEPARATE,
        // additive spike layered on top (see the escalating tier table below), not a replacement.
        if (attacker->last_kill_time_ms != 0 && now_ms >= attacker->last_kill_time_ms &&
            (now_ms - attacker->last_kill_time_ms) <= MULTIKILL_WINDOW_MS) {
            attacker->kill_streak++;
        } else {
            attacker->kill_streak = 1;
        }
        attacker->last_kill_time_ms = now_ms;
        // Escalating spike, per the founder's own explicit real-time tuning: "make sure double
        // kill has a healthy reward tho" (not token), "and a tripple somewhere in the middle",
        // "way more rewards for a killtacular" -- a real, deliberately super-linear ladder, not a
        // flat per-extra-kill increment, so a killtacular reads as a genuinely different-magnitude
        // event during training, not just "one more kill." Founder-acknowledged real, current
        // constraint named directly: "im aware that in 4 player pvp killtacular is impossible
        // thats fine implement it still 4 player is just what we are doing right now" -- built
        // for the real mechanic regardless of today's population cap.
        if (attacker->kill_streak == 2) attacker->accumulated_reward += MULTIKILL_BONUS_DOUBLE;
        else if (attacker->kill_streak == 3) attacker->accumulated_reward += MULTIKILL_BONUS_TRIPLE;
        else if (attacker->kill_streak >= 4) attacker->accumulated_reward += MULTIKILL_BONUS_KILLTACULAR;
    }
    target->deaths++;
    target->state = STATE_DEAD;
    target->health = 0;
    target->in_shoot = 0;
    target->in_reload = 0;
    target->in_use = 0;
    target->in_jump = 0;
    target->in_ability = 0;
    target->is_shooting = 0;
    target->attack_cooldown = 0;
    target->reload_timer = 0;
    target->dash_timer = 0;
    target->dash_vx = target->dash_vy = target->dash_vz = 0.0f;
    target->stunned_until_ms = 0;
    target->stun_immune_until_ms = 0;
    target->death_time_ms = now_ms;
    target->death_duration_ms = respawn_delay_ms;
    target->respawn_time = now_ms + respawn_delay_ms;
    phys_set_death_direction(target, incoming_x, incoming_z);
    target->vx = target->vx * DEATH_PLANAR_CARRY + target->death_dir_x * DEATH_PLANAR_PUSH;
    target->vz = target->vz * DEATH_PLANAR_CARRY + target->death_dir_z * DEATH_PLANAR_PUSH;
    target->vy = DEATH_UPWARD_LAUNCH;
}

static inline void katana_apply_damage(PlayerState *attacker, PlayerState *target, int damage, int hit_feedback, unsigned int now_ms, unsigned int respawn_delay_ms) {
    if (!target->active || target->state == STATE_DEAD) return;
    attacker->hit_feedback = hit_feedback;
    /* Defender knows it was hit — drives w_repel evasive strafe in bot_think. */
    if (target->hit_feedback < 15) target->hit_feedback = 15;
    int total_damage = damage;
    int shield_hit = 0;
    if (target->shield > 0) {
        if (target->shield >= damage) { target->shield -= damage; shield_hit = damage; damage = 0; }
        else { shield_hit = target->shield; damage -= target->shield; target->shield = 0; }
    }
    /* AFTER the absorb: the regen baseline is the shield this hit left behind, and this instant is
     * t=0 for the four seconds. Reporting it before the subtraction would hand the shield back. */
    shield_regen_note_damage(target, now_ms);
    int health_hit = damage;
    target->health -= damage;
    if (shield_hit > 0 && health_hit <= 0) {
        combat_text_note_shield(target, shield_hit, now_ms);
    } else if (health_hit > 0) {
        combat_text_note_damage(target, health_hit, now_ms);
    }
    attacker->accumulated_reward += (float)total_damage * 0.5f;
    if (target->health <= 0) {
        float incoming_x = target->x - attacker->x;
        float incoming_z = target->z - attacker->z;
        phys_enter_death_state(attacker, target, now_ms, respawn_delay_ms, incoming_x, incoming_z);
    }
}

static inline void katana_try_slash(PlayerState *p, PlayerState *targets, unsigned int now_ms, unsigned int respawn_delay_ms) {
    float fx, fy, fz;
    katana_forward_dir(p->yaw, p->pitch, &fx, &fy, &fz);
    float origin_x = p->x;
    float origin_y = p->y + 2.0f;
    float origin_z = p->z;
    float min_dot = cosf((KATANA_SLASH_ARC_DEG * 0.5f) * 0.0174533f);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        PlayerState *target = &targets[i];
        if (target == p) continue;
        if (!target->active || target->state == STATE_DEAD) continue;
        if (target->scene_id != p->scene_id) continue;
        if (phys_is_friendly(p, target)) continue;
        float tx = target->x - origin_x;
        float ty = (target->y + 2.0f) - origin_y;
        float tz = target->z - origin_z;
        float dist_sq = tx*tx + ty*ty + tz*tz;
        if (dist_sq > (KATANA_SLASH_RANGE * KATANA_SLASH_RANGE)) continue;
        float dist = sqrtf(dist_sq);
        if (dist <= 0.0001f) continue;
        float inv_dist = 1.0f / dist;
        float dot = fx * (tx * inv_dist) + fy * (ty * inv_dist) + fz * (tz * inv_dist);
        if (dot < min_dot) continue;
        katana_apply_damage(p, target, KATANA_SLASH_DAMAGE, 12, now_ms, respawn_delay_ms);
        target->vx += fx * 0.35f;
        target->vz += fz * 0.35f;
    }
}

static inline int katana_try_start_dash(PlayerState *p) {
    if (p->current_weapon != WPN_KATANA) return 0;
    if (p->ability_cooldown > 0 || p->dash_timer > 0 || p->in_vehicle) return 0;
    float dx, dy, dz;
    katana_forward_dir(p->yaw, p->pitch, &dx, &dy, &dz);
    p->dash_timer = KATANA_DASH_TIME;
    p->ability_cooldown = KATANA_DASH_COOLDOWN;
    p->dash_vx = dx * KATANA_DASH_SPEED;
    p->dash_vy = dy * KATANA_DASH_SPEED * 0.45f;
    p->dash_vz = dz * KATANA_DASH_SPEED;
    p->dash_hit_count = 0;
    for (int i = 0; i < KATANA_DASH_HIT_MAX; i++) p->dash_hit_targets[i] = -1;
    p->recoil_anim = 0.45f;
    p->is_shooting = 4;
    return 1;
}

static inline void katana_update_dash_damage(PlayerState *p, PlayerState *targets, unsigned int now_ms, unsigned int respawn_delay_ms) {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        PlayerState *target = &targets[i];
        if (target == p) continue;
        if (!target->active || target->state == STATE_DEAD) continue;
        if (target->scene_id != p->scene_id) continue;
        if (phys_is_friendly(p, target)) continue;
        if (katana_dash_target_seen(p, i)) continue;
        float dx = target->x - p->x;
        float dy = (target->y + 2.0f) - (p->y + 2.0f);
        float dz = target->z - p->z;
        float dist_sq = dx*dx + dy*dy + dz*dz;
        if (dist_sq > KATANA_DASH_HIT_RADIUS_SQ) continue;
        katana_dash_remember_target(p, i);
        katana_apply_damage(p, target, KATANA_DASH_DAMAGE, 18, now_ms, respawn_delay_ms);
        target->vx += p->dash_vx * 0.08f;
        target->vz += p->dash_vz * 0.08f;
    }
}

/* where the segment from (x1, y1, z1) along (dx, dy, dz) first goes under the scene's terrain, as a fraction of it; 0 = it does not, up to
   max_t. A segment that starts underground is let out: it meets nothing. */
static inline int phys_trace_terrain(float x1, float y1, float z1, float dx, float dy, float dz, float max_t, float *out_t) {
    const TerrainHeightfield *t = &g_scene_terrain;
    float top = g_custom_level_terrain_top, y2 = y1 + dy * max_t, from = 0.0f, flat = sqrtf(dx * dx + dz * dz) * max_t;
    if (!t->active || !t->heights || (y1 > top && y2 > top)) return 0;
    if (y1 > top) from = (y1 - top) / (y1 - y2) * max_t;                    /* (nothing to meet before it is down there) */
    int n = (int)(flat / (t->cell_size * 0.5f)) + 1;
    if (n > 512) n = 512;
    float lo = from, step = (max_t - from) / (float)n;
    #define UNDER(T) (terrain_contains_world(t, x1 + dx * (T), z1 + dz * (T)) && y1 + dy * (T) < terrain_sample_height(t, x1 + dx * (T), z1 + dz * (T)))
    if (UNDER(from)) return 0;
    for (int i = 1; i <= n; i++) {
        float at = from + step * (float)i;
        if (!UNDER(at)) { lo = at; continue; }
        float hi = at;
        for (int k = 0; k < 10; k++) { float mid = (lo + hi) * 0.5f; if (UNDER(mid)) hi = mid; else lo = mid; }
        *out_t = lo;
        return 1;
    }
    #undef UNDER
    return 0;
}


// trace_map_boxes -- S459-74, real, found-live bug: this used to test ONLY whether the segment's
// own far ENDPOINT (x2,y2,z2 -- always exactly SPRAY_PLACE_RANGE/FLASHLIGHT_RANGE units out along
// the look direction) happened to land inside some box's volume -- never an actual ray/segment-
// vs-box intersection test at all. Founder real-time: "its really unreliable to do a spray you
// have to hit the button over and over... if i run along a wall i can spray it a bunch as i pass
// but if i look right at it i have to like run up and back and spray a bunch and itll finally
// take" -- exactly what that bug produces: facing a wall dead-on only "hits" at the one specific
// standoff distance where the fixed-40-units-out point happens to fall inside the wall's own
// real volume; walking alongside a wall makes that point wander in and out of it by chance. The
// same function backed the old flashlight beam's own real wall-clamping too (see draw_flashlight_beam
// above), so this fixes both.
//
// Real fix: a genuine closest-hit segment-vs-AABB test using the standard slab method (same real
// algorithm already correctly proven in scripts/rl_env_packet.py's own raycast()/_slab(), and
// S459-73's own 200k-random-trial-verified inlined C-equivalent math -- ported here, not
// reinvented) -- walks every box, finds the real intersection fraction t in [0,1] along the
// segment for each, and keeps the SMALLEST (closest) real hit, computing the real face normal
// from which axis produced it. Falls back to the existing terrain/floor check (unchanged, a
// real, separate, not-yet-along-segment concern) only when no box is actually hit.
static inline int trace_map_boxes(float x1, float y1, float z1, float x2, float y2, float z2,
              float *out_x, float *out_y, float *out_z, float *nx, float *ny, float *nz) {
    float dx = x2 - x1, dy = y2 - y1, dz = z2 - z1;
    const float eps = 1e-6f;
    float best_t = 1.0f; // fraction along the segment, 1.0 = the full segment length (no hit yet)
    int hit = 0;
    float best_nx = 0.0f, best_ny = 0.0f, best_nz = 0.0f;

    for (int i = 1; i < map_count; i++) {
        Box b = map_geo[i];
        const BoxOrient *bo = phys_box_orient(i);
        if (bo) {
            float ot, on[3];
            if (obb_segment_hit(b.x, b.y, b.z, b.w, b.h, b.d, bo, x1, y1, z1, dx, dy, dz, best_t, &ot, on) && ot < best_t) {
                best_t = ot; hit = 1;
                best_nx = on[0]; best_ny = on[1]; best_nz = on[2];
            }
            continue;
        }
        float lo_x = b.x - b.w / 2.0f, hi_x = b.x + b.w / 2.0f;
        float lo_y = b.y - b.h / 2.0f, hi_y = b.y + b.h / 2.0f;
        float lo_z = b.z - b.d / 2.0f, hi_z = b.z + b.d / 2.0f;
        float tmin = 0.0f, tmax = best_t;
        int axis_hit = -1;
        float sign = 0.0f;
        int ok = 1;

        if (fabsf(dx) < eps) {
            if (!(x1 >= lo_x && x1 <= hi_x)) ok = 0;
        } else {
            float t1 = (lo_x - x1) / dx, t2 = (hi_x - x1) / dx;
            float s = -1.0f;
            if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; s = 1.0f; }
            if (t1 > tmin) { tmin = t1; axis_hit = 0; sign = s; }
            if (t2 < tmax) tmax = t2;
            if (tmin > tmax) ok = 0;
        }
        if (ok) {
            if (fabsf(dy) < eps) {
                if (!(y1 >= lo_y && y1 <= hi_y)) ok = 0;
            } else {
                float t1 = (lo_y - y1) / dy, t2 = (hi_y - y1) / dy;
                float s = -1.0f;
                if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; s = 1.0f; }
                if (t1 > tmin) { tmin = t1; axis_hit = 1; sign = s; }
                if (t2 < tmax) tmax = t2;
                if (tmin > tmax) ok = 0;
            }
        }
        if (ok) {
            if (fabsf(dz) < eps) {
                if (!(z1 >= lo_z && z1 <= hi_z)) ok = 0;
            } else {
                float t1 = (lo_z - z1) / dz, t2 = (hi_z - z1) / dz;
                float s = -1.0f;
                if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; s = 1.0f; }
                if (t1 > tmin) { tmin = t1; axis_hit = 2; sign = s; }
                if (t2 < tmax) tmax = t2;
                if (tmin > tmax) ok = 0;
            }
        }

        if (ok && axis_hit >= 0 && tmin >= 0.0f && tmin < best_t) {
            best_t = tmin;
            hit = 1;
            best_nx = (axis_hit == 0) ? sign : 0.0f;
            best_ny = (axis_hit == 1) ? sign : 0.0f;
            best_nz = (axis_hit == 2) ? sign : 0.0f;
        }
    }

    /* a custom level's own hills: walked along at half a cell, then halved down to where it goes under. (Everybody else's terrain keeps
       the check of the far end below.) */
    if (phys_scene_id == SCENE_CUSTOM_LEVEL && g_custom_level_terrain_on && g_scene_terrain.active) {
        float t;
        if (phys_trace_terrain(x1, y1, z1, dx, dy, dz, best_t, &t)) {
            hit = 1; best_t = t;
            terrain_sample_normal(&g_scene_terrain, x1 + dx * t, z1 + dz * t, &best_nx, &best_ny, &best_nz);
        }
    }

    if (hit) {
        *out_x = x1 + dx * best_t;
        *out_y = y1 + dy * best_t;
        *out_z = z1 + dz * best_t;
        *nx = best_nx; *ny = best_ny; *nz = best_nz;
        return 1;
    }

    float terrain_ground = 0.0f;
    int terrain_ok = 0;
    if (g_scene_terrain.active && terrain_contains_world(&g_scene_terrain, x2, z2)) {
        terrain_ground = terrain_sample_height(&g_scene_terrain, x2, z2);
        terrain_ok = 1;
    }
    if (y2 < phys_floor_y() || (terrain_ok && y2 < terrain_ground)) {
        *nx = 0.0f; *ny = 1.0f; *nz = 0.0f;
        *out_x = x2;
        *out_y = (terrain_ok ? terrain_ground : phys_floor_y()) + 0.1f;
        *out_z = z2;
        return 1;
    }
    return 0;
}

int trace_map(float x1, float y1, float z1, float x2, float y2, float z2,
              float *out_x, float *out_y, float *out_z, float *nx, float *ny, float *nz) {
    return trace_map_boxes(x1, y1, z1, x2, y2, z2, out_x, out_y, out_z, nx, ny, nz);
}

/* ---- what somebody on wheels asks of a level (bigo_skate.c) ------------------------------------------------------------------------------------
 * The highest thing to stand on under (x, y, z), no more than `down` below it: how high, and its face. 0 nothing, 1 the ground, 2 a box. (Not static:
 * nor is phys_solid_ray) */
int phys_under(float x, float y, float z, float down, float *at, float n[3]) {
    int got = 0; float best = y - down; n[0] = n[2] = 0.0f; n[1] = 1.0f;
    if (g_scene_terrain.active && g_scene_terrain.heights && terrain_contains_world(&g_scene_terrain, x, z)) {
        float h = terrain_sample_height(&g_scene_terrain, x, z); if (h < phys_floor_y()) h = phys_floor_y();
        if (h >= best && h <= y + 0.01f) { best = h; got = 1; terrain_sample_normal(&g_scene_terrain, x, z, &n[0], &n[1], &n[2]); }
    }
    for (int i = 1; i < map_count; i++) {
        const Box *b = &map_geo[i]; const BoxOrient *o = phys_box_orient(i); float t, m[3], top;
        if (!o) {
            if (fabsf(x - b->x) > b->w * 0.5f || fabsf(z - b->z) > b->d * 0.5f) continue;
            top = b->y + b->h * 0.5f; if (top < best || top > y) continue;
            best = top; got = 2; n[0] = n[2] = 0.0f; n[1] = 1.0f; continue;
        }
        float r = obb_bound_radius(b->w, b->h, b->d); if (fabsf(x - b->x) > r || fabsf(z - b->z) > r || b->y - r > y || b->y + r < best) continue;
        if (!obb_segment_hit(b->x, b->y, b->z, b->w, b->h, b->d, o, x, y, z, 0.0f, -down, 0.0f, 1.0f, &t, m)) continue;
        top = y - down * t; if (top < best) continue;
        best = top; got = 2; n[0] = m[0]; n[1] = m[1]; n[2] = m[2];
    }
    *at = best; return got;
}
/* An edge that something ends in, near p and along the unit way (wx, wz): the side of a ledge's top, of a ramp, a whole rail if it is a thin one. No more than
 * `reach` to the side, lo..hi over p; cs: how much along it (a cosine); at least `longest` long, with nothing for `drop` below it on one side, and room over it.
 * a, b: its ends, b the way you go. 1 = there is one; the nearest */
int phys_edge_near(const float p[3], float wx, float wz, float reach, float lo, float hi, float cs, float longest, float drop, float a[3], float b[3]) {
    float best = 1e9f;
    for (int i = 1; i < map_count; i++) {
        const Box *q = &map_geo[i]; const BoxOrient *o = phys_box_orient(i); float R = obb_bound_radius(q->w, q->h, q->d) + reach;
        if (fabsf(p[0] - q->x) > R || fabsf(p[2] - q->z) > R || q->y + R < p[1] + lo || q->y - R > p[1] + hi) continue;
        BoxOrient flat; if (!o) { orient_identity(&flat); o = &flat; }
        const float half[3] = { q->w * 0.5f, q->h * 0.5f, q->d * 0.5f }; int up = 1, n = 0; float seg[4][2][3], side[4][3];
        if (!o->ramp) for (int k = 0; k < 3; k++) if (fabsf(o->m[3 + k]) > fabsf(o->m[3 + up]) + 1e-4f) up = k;
        const int u = (up + 1) % 3, v = (up + 2) % 3; const float s = o->ramp || o->m[3 + up] > 0.0f ? 1.0f : -1.0f;
        for (int e = 0; e < 4; e++) {      /* each side of its top: along u or v, the other one at its end */
            const int l = e < 2 ? u : v, c = e < 2 ? v : u; const float w = e & 1 ? 1.0f : -1.0f; float end[3] = { 0, 0, 0 }, m[3] = { 0, 0, 0 };
            if (o->ramp && e < 2 ? u == 0 && w < 0 : o->ramp && v == 0 && w < 0) continue;      /* (the foot of a ramp is no edge) */
            if (half[l] * 2.0f < longest) continue;
            const int thin = half[c] < 0.6f; if (thin && (e & 1)) continue;      /* (a rail: down the middle of it) */
            end[up] = half[up] * s; end[c] = thin ? 0.0f : half[c] * w; m[c] = w;
            for (int k = 0; k < 2; k++) { end[l] = half[l] * (k ? 1.0f : -1.0f); float at[3] = { end[0], end[1], end[2] }; if (o->ramp) at[1] = at[2] / half[2] * half[1]; orient_vec_to_world(o, at, seg[n][k]); seg[n][k][0] += q->x; seg[n][k][1] += q->y; seg[n][k][2] += q->z; }
            orient_vec_to_world(o, m, side[n]); side[n][1] = thin ? 1.0f : 0.0f; n++;
        }
        for (int e = 0; e < n; e++) {
            const float *s0 = seg[e][0], *s1 = seg[e][1]; float dx = s1[0] - s0[0], dz = s1[2] - s0[2], dy = s1[1] - s0[1], l = sqrtf(dx * dx + dz * dz); if (l < longest * 0.8f || fabsf(dy) > l) continue;
            dx /= l; dz /= l; const float c = dx * wx + dz * wz; if (fabsf(c) < cs) continue;
            float t = (p[0] - s0[0]) * dx + (p[2] - s0[2]) * dz; if (t < 0.0f || t > l) continue;
            const float ex = s0[0] + dx * t, ez = s0[2] + dz * t, ey = s0[1] + dy * t / l, off = sqrtf((p[0] - ex) * (p[0] - ex) + (p[2] - ez) * (p[2] - ez)), h = ey - p[1];
            if (off > reach || h < lo || h > hi || off + 0.5f * fabsf(h) >= best) continue;
            float at, nn[3], ox = side[e][0], oz = side[e][2], ol = sqrtf(ox * ox + oz * oz); if (ol < 1e-4f) { ox = -dz; oz = dx; ol = 1.0f; } ox /= ol; oz /= ol;
            int open = !phys_under(ex + ox * 0.65f, ey + 0.3f, ez + oz * 0.65f, 0.3f + drop, &at, nn) || (side[e][1] > 0.5f && !phys_under(ex - ox * 0.65f, ey + 0.3f, ez - oz * 0.65f, 0.3f + drop, &at, nn));
            if (!open || phys_under(ex - ox * 0.06f, ey + 2.6f, ez - oz * 0.06f, 2.3f, &at, nn)) continue;
            best = off + 0.5f * fabsf(h); for (int k = 0; k < 3; k++) { a[k] = c > 0 ? s0[k] : s1[k]; b[k] = c > 0 ? s1[k] : s0[k]; }
        }
    }
    return best < 1e8f;
}

static inline float phys_sample_ground_height(float x, float z, int *out_source_terrain) {
    float h = 0.0f;
    int source_terrain = 0;
    if (g_scene_terrain.active && terrain_contains_world(&g_scene_terrain, x, z)) {
        h = terrain_sample_height(&g_scene_terrain, x, z);
        source_terrain = 1;
    }
    for (int i = 1; i < map_count; i++) {
        Box b = map_geo[i];
        const BoxOrient *bo = phys_box_orient(i);
        if (bo) {
            float oy;
            if (obb_ground_y(b.x, b.y, b.z, b.w, b.h, b.d, bo, x, z, &oy) && (oy > h || !source_terrain)) {
                h = oy;
                source_terrain = 0;
            }
            continue;
        }
        if (x > b.x - b.w/2 && x < b.x + b.w/2 && z > b.z - b.d/2 && z < b.z + b.d/2) {
            float top = b.y + b.h / 2.0f;
            if (top > h || !source_terrain) {
                h = top;
                source_terrain = 0;
            }
        }
    }
    if (out_source_terrain) *out_source_terrain = source_terrain;
    return h;
}

int check_hit_location(float ox, float oy, float oz, float dx, float dy, float dz, PlayerState *target) {
    if (!target->active) return 0;
    if (target->body_scale < 0.0f) { float at = 0.0f; return g_phys_body_ray_hook ? g_phys_body_ray_hook(target, ox, oy, oz, dx, dy, dz, &at) : 0; }
    float tx = target->x; float tz = target->z;
    float big = target->body_scale > 0.0f && !target->in_vehicle ? target->body_scale : 1.0f;
    float h_size = target->in_vehicle ? 4.0f : HEAD_SIZE * big;
    float h_off = target->in_vehicle ? 2.0f : HEAD_OFFSET * big;
    float head_y = target->y + h_off;
    float vx = tx - ox, vy = head_y - oy, vz = tz - oz;
    float t = vx*dx + vy*dy + vz*dz;
    if (t > 0) {
        float cx = ox + dx*t, cy = oy + dy*t, cz = oz + dz*t;
        float dist_sq = (tx-cx)*(tx-cx) + (head_y-cy)*(head_y-cy) + (tz-cz)*(tz-cz);
        if (dist_sq < (h_size*h_size)) return 2;
    }
    float body_y = target->y + 2.0f * big;
    vx = tx - ox; vy = body_y - oy; vz = tz - oz;
    t = vx*dx + vy*dy + vz*dz;
    if (t > 0) {
        float cx = ox + dx*t, cy = oy + dy*t, cz = oz + dz*t;
        float dist_sq = (tx-cx)*(tx-cx) + (body_y-cy)*(body_y-cy) + (tz-cz)*(tz-cz);
        if (dist_sq < 7.2f * big * big) return 1; 
    }
    return 0;
}

/* phys_hammer_strike -- one hammer swing (#447): melee against players like the knife, plus a strike on
   the wall in front of the swinger. The wall part goes through the same map-damage surface hook zombie
   claws use (brick_world_on_surface); with no hook installed (clients, tests) it is just a melee swing. */
#define HAMMER_REACH 7.5f
static inline int phys_try_melee_strike(PlayerState *attacker, PlayerState *targets, int base_damage, int hit_feedback, int allow_headshot_multiplier, unsigned int now_ms, unsigned int respawn_delay_ms);
static inline int trace_map_boxes(float x1, float y1, float z1, float x2, float y2, float z2,
              float *out_x, float *out_y, float *out_z, float *nx, float *ny, float *nz);
static inline int phys_hammer_strike(PlayerState *p, PlayerState *targets, unsigned int now_ms, unsigned int respawn_delay_ms) {
    int hit = phys_try_melee_strike(p, targets, WPN_STATS[WPN_HAMMER].dmg, 16, 0, now_ms, respawn_delay_ms); /* no headshot bonus: two honest hits kill */
    if (g_phys_map_surface_hook) {
        float r = -p->yaw * 0.0174533f, rp = p->pitch * 0.0174533f;
        float dx = sinf(r) * cosf(rp), dy = sinf(rp), dz = -cosf(r) * cosf(rp);
        float ey = p->y + EYE_HEIGHT;
        float hx, hy, hz, nx, ny, nz;
        if (trace_map_boxes(p->x, ey, p->z, p->x + dx * HAMMER_REACH, ey + dy * HAMMER_REACH, p->z + dz * HAMMER_REACH,
                            &hx, &hy, &hz, &nx, &ny, &nz)) {
            g_phys_map_surface_hook(p->scene_id, hx, hy, hz, nx, ny, nz, WPN_STATS[WPN_HAMMER].dmg, WPN_HAMMER);
            hit = 1;
        }
    }
    return hit;
}

static inline int phys_try_melee_strike(PlayerState *attacker, PlayerState *targets, int base_damage, int hit_feedback, int allow_headshot_multiplier, unsigned int now_ms, unsigned int respawn_delay_ms) {
    float r = -attacker->yaw * 0.0174533f;
    float rp = attacker->pitch * 0.0174533f;
    float dx = sinf(r) * cosf(rp);
    float dy = sinf(rp);
    float dz = -cosf(r) * cosf(rp);
    int hit_any = 0;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (attacker == &targets[i]) continue;
        if (!targets[i].active || targets[i].state == STATE_DEAD) continue;
        if (targets[i].scene_id != attacker->scene_id) continue;
        if (phys_is_friendly(attacker, &targets[i])) continue;

        float kx = attacker->x - targets[i].x;
        float ky = attacker->y - targets[i].y;
        float kz = attacker->z - targets[i].z;
        if (targets[i].body_scale < 0.0f) {   /* its host knows where its nearest foot is */
            float at = 0.0f;
            if (!g_phys_body_ray_hook || !g_phys_body_ray_hook(&targets[i], attacker->x, attacker->y + EYE_HEIGHT, attacker->z, dx, dy, dz, &at) || at > 9.0f) continue;
        } else if ((kx*kx + ky*ky + kz*kz) > MELEE_RANGE_SQ + 22.0f) continue;

        int hit_type = check_hit_location(attacker->x, attacker->y + EYE_HEIGHT, attacker->z, dx, dy, dz, &targets[i]);
        if (hit_type <= 0) continue;

        int damage = base_damage;
        attacker->hit_feedback = hit_feedback;
        if (allow_headshot_multiplier && hit_type == 2 && targets[i].shield <= 0) {
            damage *= 3;
            attacker->hit_feedback = 20;
        }
        katana_apply_damage(attacker, &targets[i], damage, attacker->hit_feedback, now_ms, respawn_delay_ms);
        hit_any = 1;
    }

    return hit_any;
}

/* ---- crouch-slide on terrain (founder 2026-10-31: "sliding down a hill accelerates you") ------- */
/* The surface under the player as permille of normal.y (1000 = flat, 0 = no heightfield), plus the
 * horizontal DOWNHILL direction (unit length, zero when the surface is flat or absent). The downhill
 * direction of a heightfield is the negative horizontal part of its normal -- gravity runs along the
 * gradient, which is exactly what a skateboard feels and what a slide previously could not. */
static inline int phys_slide_surface_permille(const PlayerState *p,
                                              float *out_downhill_x, float *out_downhill_z) {
    float nx = 0.0f, ny = 1.0f, nz = 0.0f, dl;
    if (out_downhill_x) *out_downhill_x = 0.0f;
    if (out_downhill_z) *out_downhill_z = 0.0f;
    if (!p || !g_scene_terrain.active || !g_scene_terrain.heights) return 0;
    if (!terrain_contains_world(&g_scene_terrain, p->x, p->z)) return 0;
    terrain_sample_normal(&g_scene_terrain, p->x, p->z, &nx, &ny, &nz);
    dl = sqrtf(nx * nx + nz * nz);
    if (dl > 0.0001f) {
        /* terrain_sample_normal builds its normal from (h_left - h_right, 2*step, ...), i.e. it points
         * AGAINST the height gradient -- so on a ramp rising toward +x the normal leans toward -x, and
         * downhill is the normal's own horizontal part, NOT its negative. (The first draft negated it
         * and a slide accelerated uphill; the test caught it.) */
        if (out_downhill_x) *out_downhill_x = nx / dl;
        if (out_downhill_z) *out_downhill_z = nz / dl;
    }
    return (int)(ny * 1000.0f);
}

/* phys_slide_slope_tick -- one tick of a slide on a hill: gravity down the gradient, capped.
 *
 * A no-op on flat ground (normal.y at or above the rules' own 990 threshold), off any heightfield,
 * standing up, in a vehicle, or in the air -- so every existing slide, walk and fall stays
 * bit-identical, and only a crouch-slide on a real slope gains anything. Returns 1 when it moved the
 * player's velocity, which is what the test and a debug readout look at.
 *
 * Deliberately terrain-only: a rotated box ramp has a face normal per box, not a field under the
 * player, and sampling one box would make the slide depend on which box the loop reached first. */
static inline int phys_slide_slope_tick(PlayerState *p) {
    float dx = 0.0f, dz = 0.0f, speed, cap;
    int ny_pm, speed_pm, align_pm, accel_pm;
    float accel;
    if (!p || p->in_vehicle || !p->crouching || !p->on_ground) return 0;
    ny_pm = phys_slide_surface_permille(p, &dx, &dz);
    if (ny_pm <= 0 || ny_pm >= 990) return 0;
    cap = (float)g_slide_rules.speed_cap_milli() / 1000.0f;
    speed = sqrtf(p->vx * p->vx + p->vz * p->vz);
    speed_pm = (int)(speed * 1000.0f);
    if (speed_pm >= g_slide_rules.speed_cap_milli()) return 0;
    align_pm = 1000;
    if (speed > 0.0001f) align_pm = (int)(((p->vx * dx + p->vz * dz) / speed) * 1000.0f);
    accel_pm = g_slide_rules.accel_permille(ny_pm, align_pm, speed_pm);
    if (accel_pm <= 0) return 0;
    accel = SLIDE_SLOPE_ACCEL * (float)accel_pm / 1000.0f;
    p->vx += dx * accel;
    p->vz += dz * accel;
    speed = sqrtf(p->vx * p->vx + p->vz * p->vz);
    if (speed > cap && speed > 0.0001f) {          /* clamp the vector, not one component */
        p->vx *= cap / speed;
        p->vz *= cap / speed;
    }
    return 1;
}

void apply_friction(PlayerState *p) {
    if (p->dash_timer > 0) return;
    float speed = sqrtf(p->vx*p->vx + p->vz*p->vz);
    if (speed < 0.001f) { p->vx = 0; p->vz = 0; return; }
    
    float drop = 0;
    if (!p->in_vehicle && p->on_ground) {
        // S478b -- ground_friction is resolve_collision's own real, per-tick resolved value
        // (the box/material actually being stood on, or the global FRICTION baseline for
        // flat-floor/terrain ground which has no material). Replaces the flat FRICTION constant
        // this used to always read directly.
        float ground_fric = p->ground_friction;
        if (p->crouching) {
            float sdx = 0.0f, sdz = 0.0f;
            int slope_pm = phys_slide_surface_permille(p, &sdx, &sdz);
            int on_slope = (slope_pm > 0 && slope_pm < 990);
            int heading_downhill = on_slope && (p->vx * sdx + p->vz * sdz) > 0.0f;
            /* A slope keeps less of the slide's drag, which is the other half of letting a hill win:
             * the same 1% scrub that makes a flat slide glide would otherwise cancel the slope's own
             * acceleration, and a downhill slide would still grind to a stop. Flat ground keeps 1000
             * permille -- exactly the old behaviour. */
            if (speed > 0.75f || heading_downhill) {
                float slide_drag = SLIDE_FRICTION;
                if (heading_downhill)
                    slide_drag *= (float)g_slide_rules.scrub_permille(slope_pm) / 1000.0f;
                drop = speed * slide_drag;
            } else {
                /* The crouch-walk stop: heavy drag, so letting go of a slide actually stops you.
                 * A slide that starts from rest on a hill has to use the slide branch above instead,
                 * or this 90%/tick scrub pins it at a crawl (the second bug the test caught). */
                drop = speed * (ground_fric * 3.0f);
            }
        } else {
            float control = (speed < STOP_SPEED) ? STOP_SPEED : speed;
            drop = control * ground_fric;
        }
    }
    float newspeed = speed - drop;
    if (newspeed < 0) newspeed = 0;
    newspeed /= speed;
    p->vx *= newspeed; p->vz *= newspeed;
}

static inline float buggy_drive_force_for_speed(float speed_norm) {
    if (speed_norm < 0.0f) speed_norm = 0.0f;
    if (speed_norm > 1.0f) speed_norm = 1.0f;

    if (speed_norm < BUGGY_TRANSMISSION_BAND1_END) {
        float t = speed_norm / BUGGY_TRANSMISSION_BAND1_END;
        return 1.30f + (0.92f - 1.30f) * t;
    }
    if (speed_norm < BUGGY_TRANSMISSION_BAND2_END) {
        float t = (speed_norm - BUGGY_TRANSMISSION_BAND1_END) /
                  (BUGGY_TRANSMISSION_BAND2_END - BUGGY_TRANSMISSION_BAND1_END);
        return 0.92f + (0.62f - 0.92f) * t;
    }
    if (speed_norm < BUGGY_TRANSMISSION_BAND3_END) {
        float t = (speed_norm - BUGGY_TRANSMISSION_BAND2_END) /
                  (BUGGY_TRANSMISSION_BAND3_END - BUGGY_TRANSMISSION_BAND2_END);
        return 0.62f + (0.84f - 0.62f) * t;
    }

    float t = (speed_norm - BUGGY_TRANSMISSION_BAND3_END) / (1.0f - BUGGY_TRANSMISSION_BAND3_END);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    t = t * t * (3.0f - 2.0f * t); // smoothstep taper
    return 0.84f + (0.06f - 0.84f) * t;
}

/* ---- Programmable buggy handling (#468) -----------------------------------------------------------
   How the buggy FEELS -- transmission curve, top speeds, steering, grip -- is a PARENA mod
   (PARENA/stdlib/shankpit/buggy_rules.prn, generated into packages/simulation/buggy_rules.c and
   installed by buggy_rules_install in packages/simulation/buggy_rules_host.h). physics.h keeps the
   integration, collision and wheel support. With nothing installed (every test that just includes this
   header) the original built-in constants below are used, so behaviour is unchanged. Rules are
   fixed-point: speeds/turn in milli-units, curves in permille. Inputs are clamped here, never in the mod. */
typedef struct {
    int (*top_speed_milli)(void);
    int (*reverse_top_speed_milli)(void);
    int (*drive_force_permille)(int speed_permille);
    int (*turn_rate_milli)(int abs_norm_permille);
    int (*steer_authority_permille)(int abs_norm_permille);
    int (*lateral_grip_permille)(int abs_norm_permille);
} PhysBuggyRules;
static const PhysBuggyRules *g_phys_buggy_rules = NULL;
static inline void phys_set_buggy_rules(const PhysBuggyRules *r) { g_phys_buggy_rules = r; }

/* ---- salvage multipliers --------------------------------------------------------------------------
   What is LEFT of a car (packages/simulation/vehicle_salvage.h's stack) multiplies into whatever the
   handling rules say, so a car with no engine is a smaller drive force and not a second physics path.
   Kept BESIDE g_phys_buggy_rules rather than inside it because the rules are one mod for every car
   while this is per-car state the host sets around each simulate call -- a missing engine does not
   make a different mod. Channel order matches SALVAGE_CH_*: 0 drive, 1 top speed, 2 turn, 3 grip.
   1000 = intact, and a process that never sets it is bit-identical to before (see the scale below). */
#define PH_BUGGY_SALVAGE_CHANNELS 4
static int g_phys_buggy_salvage[PH_BUGGY_SALVAGE_CHANNELS] = { 1000, 1000, 1000, 1000 };
static inline void phys_set_buggy_salvage_permille(int drive, int top, int turn, int grip) {
    const int in[PH_BUGGY_SALVAGE_CHANNELS] = { drive, top, turn, grip };
    for (int i = 0; i < PH_BUGGY_SALVAGE_CHANNELS; i++)
        g_phys_buggy_salvage[i] = in[i] < 0 ? 0 : (in[i] > 1000 ? 1000 : in[i]);
}
static inline int phys_buggy_salvage_permille(int channel) {
    if (channel < 0 || channel >= PH_BUGGY_SALVAGE_CHANNELS) return 1000;
    return g_phys_buggy_salvage[channel];
}
/* Exact passthrough at 1000, so an intact car -- and every test that never touches this -- is unchanged. */
static inline float phys_buggy_salvage_scale(int channel, float v) {
    int p = phys_buggy_salvage_permille(channel);
    return p == 1000 ? v : v * ((float)p * 0.001f);
}

static inline int buggy_norm_permille(float n) {
    if (n < 0.0f) n = 0.0f;
    if (n > 1.0f) n = 1.0f;
    return (int)(n * 1000.0f + 0.5f);
}
static inline float buggy_top_speed(void) {
    float out = BUGGY_TOP_SPEED;
    if (g_phys_buggy_rules && g_phys_buggy_rules->top_speed_milli) {
        float v = (float)g_phys_buggy_rules->top_speed_milli() * 0.001f;
        if (v > 0.1f) out = v;
    }
    return phys_buggy_salvage_scale(1, out);
}
static inline float buggy_reverse_top_speed(void) {
    float out = BUGGY_REVERSE_TOP_SPEED;
    if (g_phys_buggy_rules && g_phys_buggy_rules->reverse_top_speed_milli) {
        float v = (float)g_phys_buggy_rules->reverse_top_speed_milli() * 0.001f;
        if (v > 0.05f) out = v;
    }
    /* reverse is the same engine: losing it costs reverse as much as forward */
    return phys_buggy_salvage_scale(1, out);
}
static inline float buggy_drive_force(float speed_norm) {
    float out;
    if (g_phys_buggy_rules && g_phys_buggy_rules->drive_force_permille) {
        float v = (float)g_phys_buggy_rules->drive_force_permille(buggy_norm_permille(speed_norm)) * 0.001f;
        out = v < 0.0f ? 0.0f : v;
    } else {
        out = buggy_drive_force_for_speed(speed_norm);
    }
    return phys_buggy_salvage_scale(0, out);
}
static inline float buggy_turn_rate(float abs_norm) {
    float out;
    if (g_phys_buggy_rules && g_phys_buggy_rules->turn_rate_milli)
        out = (float)g_phys_buggy_rules->turn_rate_milli(buggy_norm_permille(abs_norm)) * 0.001f;
    else
        out = BUGGY_TURN_RATE_LOW + (BUGGY_TURN_RATE_HIGH - BUGGY_TURN_RATE_LOW) * abs_norm;
    return phys_buggy_salvage_scale(2, out);
}
static inline float buggy_steer_authority(float abs_norm) {
    float out;
    if (g_phys_buggy_rules && g_phys_buggy_rules->steer_authority_permille)
        out = (float)g_phys_buggy_rules->steer_authority_permille(buggy_norm_permille(abs_norm)) * 0.001f;
    else
        out = 0.38f + 0.62f * abs_norm;
    /* steering authority is the turn channel: wheels off, the car answers the stick less */
    return phys_buggy_salvage_scale(2, out);
}
static inline float buggy_lateral_grip(float abs_norm) {
    float out;
    if (g_phys_buggy_rules && g_phys_buggy_rules->lateral_grip_permille)
        out = (float)g_phys_buggy_rules->lateral_grip_permille(buggy_norm_permille(abs_norm)) * 0.001f;
    else
        out = BUGGY_LATERAL_GRIP * (0.62f + 0.68f * abs_norm);
    return phys_buggy_salvage_scale(3, out);
}

/* ---- LONG-TRAVEL SUSPENSION (2026-12-21, BuggyState.susp) ---------------------------------------------------------
   Founder: "make sure the suspension allows you driving over stuff". The numbers are PARENA (rally_rules.prn
   rally-susp-*, read once by phys_set_rally_rules); with none installed, or on a car without the flag, every wheeled car
   keeps the old rigid ride. The bump hook is what lies in the road that is not a box (BIG_O's bodies): it returns 1 when
   something is under (x, z) at ground height y. */
typedef struct { float step, travel, gravity, droop, spring, damp, bump; } PhysSusp;
static PhysSusp g_phys_susp;
typedef int (*VehicleBumpFn)(float x, float y, float z);
static VehicleBumpFn g_vehicle_bump_fn = NULL;
static inline void phys_set_vehicle_bump_fn(VehicleBumpFn fn) { g_vehicle_bump_fn = fn; }
static inline int buggy_sprung(const BuggyState *b) { return b->susp && g_phys_susp.spring > 0.0f; }
/* how big a street car is (PARENA street_car_rules.prn's street-car-size, through street-car-pm: `what` from 10 on), hundredths of a unit: a
   school bus is not a hatchback. Installed with the rest of the kinds (phys_set_street_car_rules); without it, or for any other car, `was`. */
static int (*g_street_size_fn)(int kind, int what) = NULL;
enum { STREET_HALF_LEN = 10, STREET_HALF_WID, STREET_AXLES, STREET_HITCH, STREET_TOW, STREET_TOW_HALF_LEN, STREET_TOW_MID, STREET_TOW_HALF_WID, STREET_TALL, STREET_HULL };
static inline float street_size(const BuggyState *b, int what, float was) { return g_street_size_fn && b->street > 0 && buggy_sprung(b) ? (float)g_street_size_fn(b->street, what) * 0.01f : was; }
static inline float buggy_wheelbase(const BuggyState *b) { return street_size(b, STREET_AXLES, BUGGY_WHEELBASE); }
static inline float buggy_step_height(const BuggyState *b) { return buggy_sprung(b) ? g_phys_susp.step : BUGGY_STEP_HEIGHT; }

/* the road under (wx, wz) for something whose wheels stand at `foot`; *walled when that is inside a wall */
static inline float buggy_road_y(const BuggyState *b, float wx, float wz, float foot, int *walled) {
    float h = terrain_sample_height(&g_scene_terrain, wx, wz);
    if (h < phys_floor_y()) h = phys_floor_y();
    /* Box tops are ground too: a wheel over a platform, ramp piece or curb rides on it when the
       top is within reach (BUGGY_STEP_HEIGHT above the current wheel bottom) -- the same
       threshold buggy_move_xz_blocked uses to decide a box is a step, not a wall. A box above that
       (a bridge, a ceiling) is ignored, so the buggy drives under it. */
    float reach = foot + buggy_step_height(b) + 0.15f;
    for (int bi = 1; bi < map_count; bi++) {
        const Box bx = map_geo[bi];
        if (bx.w <= 0.0f || bx.d <= 0.0f || bx.h <= 0.0f) continue;
        float top = bx.y + bx.h / 2;
        const BoxOrient *bo = phys_box_orient(bi);
        if (bo) {   /* a ramp or a turned box: its real surface under the wheel, not its bounding slab */
            if (top + bx.w + bx.d <= h || !obb_ground_y(bx.x, bx.y, bx.z, bx.w, bx.h, bx.d, bo, wx, wz, &top)) continue;
            if (top > reach && top - bx.h * 1.5f <= reach) *walled = 1;
            if (top > h && top <= reach) h = top;
            continue;
        }
        if (top <= h) continue;
        if (fabsf(wx - bx.x) > bx.w / 2 || fabsf(wz - bx.z) > bx.d / 2) continue;
        if (top > reach) { if (bx.y - bx.h / 2 <= reach) *walled = 1; continue; }
        h = top;
    }
    return h;
}

static inline void buggy_sample_wheel_heights(const BuggyState *b, float heights[4]) {
    float r = -b->yaw * (3.14159265358979323846f / 180.0f);
    float fwd_x = sinf(r), fwd_z = -cosf(r);
    float right_x = cosf(r), right_z = sinf(r);
    const float half_wb = buggy_wheelbase(b) * 0.5f;
    const float half_tw = BUGGY_TRACK_WIDTH * 0.5f;
    const float ox[4] = { half_wb,  half_wb, -half_wb, -half_wb };
    const float oz[4] = { -half_tw, half_tw, -half_tw,  half_tw };
    int walled = 0;   /* wheels the sample put inside a wall */
    for (int i = 0; i < 4; i++) {
        float wx = b->x + fwd_x * ox[i] + right_x * oz[i];
        float wz = b->z + fwd_z * ox[i] + right_z * oz[i];
        int in_wall = 0; float h = buggy_road_y(b, wx, wz, b->y - (BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE), &in_wall);
        walled |= in_wall << i;
        if (buggy_sprung(b) && g_vehicle_bump_fn && g_vehicle_bump_fn(wx, h, wz)) h += g_phys_susp.bump;
        heights[i] = h;
    }
    if (walled) {
        /* The nose reaches further than the body is stopped at, so against a wall the front wheels sample inside it. A
           building stands on the ground and that is still the answer; a terrace's retaining wall IS the ground of the
           street above, nothing lies under it, and the wheels read the bottom of the world: the car sank through the
           road it stood on (2026-12-23). A wheel in a wall stands as low as the car's other wheels, no lower. */
        float low = b->y - (BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE);
        for (int i = 0, any = 0; i < 4; i++) if (!(walled >> i & 1)) { if (!any || heights[i] < low) low = heights[i]; any = 1; }
        for (int i = 0; i < 4; i++) if ((walled >> i & 1) && heights[i] < low) heights[i] = low;
    }
}

/* buggy_move_xz_blocked -- horizontal move of a buggy against the scene's map_geo boxes. The buggy
   had NO wall collision at all (it drove straight through every box; only on-foot players went through
   resolve_collision), and at BUGGY_TOP_SPEED a single tick covers ~6 units, more than a thin wall, so
   the move is substepped. A box blocks when its top is above the wheels' step height and its bottom
   is below the chassis roof; the buggy is pushed out along the shallower axis and loses that
   velocity component (a wall hit scrubs speed). Shared sim: server and local play both run this via
   simulate_buggy_state, so multiplayer is authoritative. Walls carved by brick destruction are just
   map_geo boxes too, so a blasted hole is drivable. */
/* a disc of radius R at (x, z), from `bottom` (already a step up) to `top`, against one box: how deep, and which way out */
static inline int buggy_disc_push(int i, float x, float z, float R, float bottom, float top, float n[3], float *pen) {
    const Box *bx = &map_geo[i];
    if (bx->w <= 0.0f || bx->d <= 0.0f || bx->h <= 0.0f) return 0;
    float reach = R + 0.5f * (bx->w + bx->d);
    if (fabsf(x - bx->x) > reach || fabsf(z - bx->z) > reach) return 0;
    const BoxOrient *bo = phys_box_orient(i);
    if (bo) return obb_sphere_push(bx->x, bx->y, bx->z, bx->w, bx->h, bx->d, bo, x, bottom + R, z, R, n, pen) && fabsf(n[1]) <= 0.5f;
    if (bx->y + bx->h / 2 <= bottom || bx->y - bx->h / 2 >= top) return 0;
    float ox = (R + bx->w / 2) - fabsf(x - bx->x), oz = (R + bx->d / 2) - fabsf(z - bx->z);
    if (ox <= 0.0f || oz <= 0.0f) return 0;
    n[0] = n[1] = n[2] = 0.0f;
    if (ox < oz) { n[0] = x > bx->x ? 1.0f : -1.0f; *pen = ox; } else { n[2] = z > bx->z ? 1.0f : -1.0f; *pen = oz; }
    return 1;
}
/* a long one (a bus, a truck: street_size) is a row of discs from its nose to its tail: what one of them meets pushes the body away and turns
   it, so that a tail that swings into a corner of a house comes round it instead of going through */
static int g_buggy_near[256], g_buggy_near_n = 0;
static inline void buggy_gather(float x, float z, float reach) {
    g_buggy_near_n = 0;
    for (int i = 1; i < map_count && g_buggy_near_n < 256; i++) {
        const Box *bx = &map_geo[i]; float r = reach + 0.75f * (bx->w + bx->d);
        if (fabsf(x - bx->x) < r && fabsf(z - bx->z) < r) g_buggy_near[g_buggy_near_n++] = i;
    }
}
static inline void buggy_long_push(BuggyState *b, float hl, float R) {
    float bottom = b->y - (BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE), top = bottom + street_size(b, STREET_TALL, BUGGY_BODY_HEIGHT), foot = bottom + buggy_step_height(b), end = hl - R;
    int discs = (int)ceilf(2.0f * end / (R * 1.5f)) + 1;
    for (int k = 0; k < discs; k++) {
        float off = discs > 1 ? end - 2.0f * end * (float)k / (float)(discs - 1) : 0.0f;
        for (int q = 0; q < g_buggy_near_n; q++) {
            const int i = g_buggy_near[q];
            float r = -b->yaw * (3.14159265358979323846f / 180.0f), fx = sinf(r), fz = -cosf(r), n[3], pen;
            if (!buggy_disc_push(i, b->x + fx * off, b->z + fz * off, R, foot, top, n, &pen)) continue;
            float arm = off * (cosf(r) * n[0] + sinf(r) * n[2]), k2 = 3.0f / (hl * hl), give = pen / (1.0f + arm * arm * k2);
            b->x += n[0] * give; b->z += n[2] * give;
            b->yaw = norm_yaw_deg(b->yaw - arm * k2 * give * 57.29578f);
            float vn = b->vx * n[0] + b->vz * n[2];
            if (vn < 0.0f) { float keep = 1.0f / (1.0f + arm * arm * k2); b->vx -= vn * keep * n[0]; b->vz -= vn * keep * n[2]; }
        }
    }
}
/* what hangs on it: the trailer's axles follow the hitch. It swings round what it meets as far as it can; against something it cannot get
   round it holds the truck back */
static inline void buggy_tow(BuggyState *b) {
    float hitch = street_size(b, STREET_HITCH, 0.0f); if (hitch <= 0.0f) return;
    float L = street_size(b, STREET_TOW, 1.0f), hl = street_size(b, STREET_TOW_HALF_LEN, 1.0f), mid = street_size(b, STREET_TOW_MID, 1.0f), R = street_size(b, STREET_TOW_HALF_WID, 1.0f);
    float r = -b->yaw * (3.14159265358979323846f / 180.0f), hx = b->x - sinf(r) * hitch, hz = b->z + cosf(r) * hitch, a;
    if (!b->tow_on) { b->tow_on = 1; b->tow_yaw = b->yaw; b->tow_pitch = b->pitch; b->tow_hx = hx; b->tow_hz = hz; }
    a = -b->tow_yaw * (3.14159265358979323846f / 180.0f);
    float ax = b->tow_hx - sinf(a) * L, az = b->tow_hz + cosf(a) * L, dx = hx - ax, dz = hz - az;
    if ((hx - b->tow_hx) * (hx - b->tow_hx) + (hz - b->tow_hz) * (hz - b->tow_hz) < L * L * 0.25f && dx * dx + dz * dz > 0.01f) a = atan2f(dx, -dz);
    float bottom = b->y - (BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE), foot = bottom + buggy_step_height(b) + 0.8f, top = bottom + street_size(b, STREET_TALL, BUGGY_BODY_HEIGHT); int stuck = 0;
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 5; k++) {
        float at = mid - (hl - R) + 2.0f * (hl - R) * (float)k / 4.0f; if (at < 3.0f) continue;      /* (over the hitch it cannot turn away) */
        for (int q = 0; q < g_buggy_near_n; q++) {
            const int i = g_buggy_near[q];
            float fx = sinf(a), fz = -cosf(a), n[3], pen;
            if (!buggy_disc_push(i, hx - fx * at, hz - fz * at, R, foot, top, n, &pen)) continue;
            float side = -(cosf(a) * n[0] + sinf(a) * n[2]);      /* which way the turn takes that place */
            if (fabsf(side) < 0.35f) { stuck |= n[0] * b->vx + n[2] * b->vz < 0.0f; continue; }
            float turn = pen / (side * at); a += turn > 0.12f ? 0.12f : turn < -0.12f ? -0.12f : turn; stuck |= pass;
        }
    }
    float yaw = norm_yaw_deg(-a * 57.29578f), fold = norm_yaw_deg(yaw - b->yaw); if (fold > 180.0f) fold -= 360.0f;
    if (fold > 78.0f || fold < -78.0f) { yaw = norm_yaw_deg(b->yaw + (fold > 0 ? 78.0f : -78.0f)); a = -yaw * (3.14159265358979323846f / 180.0f); }
    if (stuck) { b->vx *= 0.93f; b->vz *= 0.93f; }
    b->tow_yaw = yaw; b->tow_hx = hx; b->tow_hz = hz;
    int walled = 0; float road = buggy_road_y(b, hx - sinf(a) * L, hz + cosf(a) * L, bottom - hitch * sinf(b->pitch / 57.29578f) - (L * sinf(b->tow_pitch / 57.29578f)), &walled);
    float at_hitch = b->y - hitch * sinf(b->pitch / 57.29578f) - (BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE), want = atan2f(at_hitch - road, L) * 57.29578f; want = want > 26.0f ? 26.0f : want < -26.0f ? -26.0f : want;
    if (!walled) b->tow_pitch += (want - b->tow_pitch) * 0.2f;
}

static inline void buggy_move_xz_blocked(BuggyState *b, float dx, float dz) {
    float hl = street_size(b, STREET_HALF_LEN, 0.0f);
    if (hl > 4.4f) {
        float go = sqrtf(dx * dx + dz * dz); int n = (int)(go / 1.0f) + 1; if (n > 8) n = 8;
        buggy_gather(b->x, b->z, hl + go + 4.0f + 2.0f * street_size(b, STREET_TOW_HALF_LEN, 0.0f));
        for (int s = 0; s < n; s++) { b->x += dx / (float)n; b->z += dz / (float)n; buggy_long_push(b, hl, street_size(b, STREET_HALF_WID, BUGGY_COLLIDE_R)); }
        buggy_tow(b);
        return;
    }
    float dist = sqrtf(dx * dx + dz * dz);
    int steps = (int)(dist / 1.0f) + 1;
    if (steps > 16) steps = 16;
    float sx = dx / (float)steps, sz = dz / (float)steps;
    for (int s = 0; s < steps; s++) {
        b->x += sx; b->z += sz;
        float bottom = b->y - (BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE);
        float top = bottom + BUGGY_BODY_HEIGHT;
        for (int i = 1; i < map_count; i++) {
            Box bx = map_geo[i];
            if (bx.w <= 0.0f || bx.d <= 0.0f || bx.h <= 0.0f) continue;
            const BoxOrient *bo = phys_box_orient(i);
            if (bo) {   /* a ramp or a turned box: its steep faces are walls, its slope is a road (the wheels ride it) */
                float n[3], pen;
                if (!obb_sphere_push(bx.x, bx.y, bx.z, bx.w, bx.h, bx.d, bo, b->x, bottom + buggy_step_height(b) + BUGGY_COLLIDE_R,
                                     b->z, BUGGY_COLLIDE_R, n, &pen) || fabsf(n[1]) > 0.5f) continue;
                b->x += n[0] * pen; b->z += n[2] * pen;
                float vn = b->vx * n[0] + b->vz * n[2];
                if (vn < 0.0f) { b->vx -= vn * n[0]; b->vz -= vn * n[2]; }
                continue;
            }
            if (bx.y + bx.h / 2 <= bottom + buggy_step_height(b)) continue;
            if (bx.y - bx.h / 2 >= top) continue;
            float ox = (BUGGY_COLLIDE_R + bx.w / 2) - fabsf(b->x - bx.x);
            float oz = (BUGGY_COLLIDE_R + bx.d / 2) - fabsf(b->z - bx.z);
            if (ox <= 0.0f || oz <= 0.0f) continue;
            if (ox < oz) {
                b->x += (b->x > bx.x) ? ox : -ox;
                b->vx = 0.0f;
            } else {
                b->z += (b->z > bx.z) ? oz : -oz;
                b->vz = 0.0f;
            }
        }
    }
}

/* ---- The ROCKET CAR (Bedrock Racers port) --------------------------------------------------------
   Founder 2026-10-31: "the rocket car implementation is in bedrock racers". It is: that car is
   PARENA/stdlib/bedrockracers/web/br_phys.prn, a 6-DOF thruster platform whose fans let it drive
   walls and ceilings. This chassis has no separate strafe/attitude axes (the driver's camera is the
   steering, same as the buggy) and no wall driving, so what is ported is the part that makes that car
   feel like that car: ONE AIR TANK that pays for everything (lift 26/s, boost 22/s, refills 34/s, and
   48/s on a surface), the rear-nozzle boost that scales with what is left in it, and the fan
   suspension that holds the belly off the surface instead of riding wheels. Its two COMMANDS are
   ported too, because without them it cannot do what that car does: LIFT (the four nozzles climb
   while the key is held) and BOOST (the rear nozzle, on its own key, with its own ceiling). Only
   the strafe and attitude axes are missing, and only because this chassis has no axes for them:
   the driver's camera is the steering, exactly as it is for the buggy.
   Every number is a PARENA mod again (PARENA/stdlib/shankpit/rocket_car_rules.prn, generated into
   packages/simulation/rocket_car_rules.c, installed by rocket_car_rules_host.h) -- same convention as
   the buggy handling above: with nothing installed the built-in defaults here are used, so every test
   that just includes this header is unchanged. */
typedef struct {
    int (*top_speed_milli)(void);
    int (*reverse_top_speed_milli)(void);
    int (*drive_permille)(void);
    int (*tank_max)(void);
    int (*lift_spend)(void);
    int (*boost_spend)(void);
    int (*refill_spend)(void);
    int (*surface_refill_spend)(void);
    int (*hover_height_milli)(void);
    int (*boost_permille)(int tank);
    int (*hover_accel_milli)(int err_milli);
    int (*tank_step)(int tank, int spend);
    int (*tank_fill)(int tank, int gain);
    /* appended -- keep these LAST, in the order rocket_car_rules_host.h's initializer lists them */
    int (*lift_accel_milli)(void);
    int (*boost_accel_milli)(void);
} PhysRocketRules;
static const PhysRocketRules *g_phys_rocket_rules = NULL;
static inline void phys_set_rocket_rules(const PhysRocketRules *r) { g_phys_rocket_rules = r; }

#define ROCKET_TOP_SPEED 9.2f           /* units/tick -- vs the buggy's 6.24 */
#define ROCKET_REVERSE_TOP_SPEED 2.2f
#define ROCKET_DRIVE 1.7f               /* drive-force multiplier over the buggy's base */
#define ROCKET_TANK_MAX 10000           /* centi-units of air */
#define ROCKET_HOVER_HEIGHT 2.6f        /* belly height above the surface the fans hold */
#define ROCKET_LIFT_ACCEL 0.23f         /* units/tick of climb from the four lift nozzles at full */
#define ROCKET_BOOST_ACCEL 0.10f        /* units/tick the rear nozzle adds on the boost key */
#define ROCKET_BOOST_TOP 1.35f          /* the boost's own ceiling, as a multiple of the top speed */
#define ROCKET_CLIMB_CAP 1.4f           /* units/tick -- the nozzles are rate-limited, not a missile */

static inline int phys_rocket_tank_max(void) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->tank_max) {
        int v = g_phys_rocket_rules->tank_max();
        if (v > 0) return v;
    }
    return ROCKET_TANK_MAX;
}
static inline float phys_rocket_top_speed(void) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->top_speed_milli) {
        float v = (float)g_phys_rocket_rules->top_speed_milli() * 0.001f;
        if (v > 0.1f) return v;
    }
    return ROCKET_TOP_SPEED;
}
static inline float phys_rocket_reverse_top_speed(void) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->reverse_top_speed_milli) {
        float v = (float)g_phys_rocket_rules->reverse_top_speed_milli() * 0.001f;
        if (v > 0.05f) return v;
    }
    return ROCKET_REVERSE_TOP_SPEED;
}
static inline float phys_rocket_drive_scale(void) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->drive_permille) {
        float v = (float)g_phys_rocket_rules->drive_permille() * 0.001f;
        if (v > 0.1f) return v;
    }
    return ROCKET_DRIVE;
}
static inline float phys_rocket_hover_height(void) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->hover_height_milli) {
        float v = (float)g_phys_rocket_rules->hover_height_milli() * 0.001f;
        if (v > 0.1f) return v;
    }
    return ROCKET_HOVER_HEIGHT;
}
static inline float phys_rocket_lift_accel(void) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->lift_accel_milli) {
        float v = (float)g_phys_rocket_rules->lift_accel_milli() * 0.001f;
        if (v > 0.01f) return v;
    }
    return ROCKET_LIFT_ACCEL;
}
static inline float phys_rocket_boost_accel(void) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->boost_accel_milli) {
        float v = (float)g_phys_rocket_rules->boost_accel_milli() * 0.001f;
        if (v > 0.005f) return v;
    }
    return ROCKET_BOOST_ACCEL;
}
static inline int phys_rocket_boost_permille(int tank) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->boost_permille) return g_phys_rocket_rules->boost_permille(tank);
    if (tank < 0) tank = 0;
    if (tank > ROCKET_TANK_MAX) tank = ROCKET_TANK_MAX;
    return (tank * 1300) / ROCKET_TANK_MAX;
}
static inline int phys_rocket_hover_accel_milli(int err_milli) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->hover_accel_milli) return g_phys_rocket_rules->hover_accel_milli(err_milli);
    int a = (err_milli * 3) / 1;   /* 3000 permille stiffness of the height error */
    if (a > 1200) a = 1200;
    if (a < -900) a = -900;
    return a;
}
static inline int phys_rocket_tank_step(int tank, int spend) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->tank_step) return g_phys_rocket_rules->tank_step(tank, spend);
    if (spend < 0) spend = 0;
    tank -= spend;
    return tank < 0 ? 0 : tank;
}
static inline int phys_rocket_tank_fill(int tank, int gain) {
    if (g_phys_rocket_rules && g_phys_rocket_rules->tank_fill) return g_phys_rocket_rules->tank_fill(tank, gain);
    if (gain < 0) gain = 0;
    tank += gain;
    return tank > ROCKET_TANK_MAX ? ROCKET_TANK_MAX : tank;
}
static inline int phys_rocket_lift_drain(int dt_scale_milli) {
    int base = 433;
    if (g_phys_rocket_rules && g_phys_rocket_rules->lift_spend) base = g_phys_rocket_rules->lift_spend();
    return base * dt_scale_milli / 1000;
}
static inline int phys_rocket_boost_drain(int dt_scale_milli) {
    int base = 367;
    if (g_phys_rocket_rules && g_phys_rocket_rules->boost_spend) base = g_phys_rocket_rules->boost_spend();
    return base * dt_scale_milli / 1000;
}
static inline int phys_rocket_refill_gain(int surface, int dt_scale_milli) {
    int base = surface ? 800 : 567;
    if (g_phys_rocket_rules) {
        if (surface && g_phys_rocket_rules->surface_refill_spend) base = g_phys_rocket_rules->surface_refill_spend();
        else if (!surface && g_phys_rocket_rules->refill_spend) base = g_phys_rocket_rules->refill_spend();
    }
    return base * dt_scale_milli / 1000;
}

/* simulate_rocket_car_state -- one tick of a buggy with b->rocket set. Same integration shell as
   simulate_buggy_state (steering through the camera-derived steer intent, the same wall resolution),
   plus the tank and the fan suspension. An empty tank leaves the car sitting on its belly at the
   ordinary buggy clearance instead of hovering -- the br_phys "never helpless, but not a rocket"
   rule; it refills and floats again a couple of seconds later. */
static inline void simulate_rocket_car_state(BuggyState *b, float throttle, float steer, float dt, int apply_input,
                                             float lift_cmd, int boost_cmd) {
    if (throttle > 1.0f) throttle = 1.0f;
    if (throttle < -1.0f) throttle = -1.0f;
    if (steer > 1.0f) steer = 1.0f;
    if (steer < -1.0f) steer = -1.0f;
    float dt_scale = dt / 0.016f;
    if (dt_scale < 0.0f) dt_scale = 0.0f;
    int dts_milli = (int)(dt_scale * 1000.0f + 0.5f);
    if (!apply_input) { throttle = 0.0f; steer = 0.0f; }
    /* LIFT and BOOST are BR's own two commands (br_phys.prn: "Space: LIFT, the four nozzles" and
       "boost: the rear nozzle, along the car's forward axis"). A car with nobody in it has neither. */
    float lift = (apply_input && lift_cmd > 0.0f) ? (lift_cmd > 1.0f ? 1.0f : lift_cmd) : 0.0f;
    int boost = (apply_input && boost_cmd) ? 1 : 0;

    float r = -b->yaw * (3.14159265358979323846f / 180.0f);
    float fwd_x = sinf(r), fwd_z = -cosf(r);
    float right_x = cosf(r), right_z = sinf(r);
    float forward_speed = b->vx * fwd_x + b->vz * fwd_z;
    float lateral_speed = b->vx * right_x + b->vz * right_z;
    /* the rear nozzle's boost opens the ceiling as well as the thrust: br_phys's boosted top speed
       is 340 against the car's 190. */
    float top = phys_rocket_top_speed() * (boost ? ROCKET_BOOST_TOP : 1.0f);
    float speed_norm = fabsf(forward_speed) / top;
    if (speed_norm > 1.0f) speed_norm = 1.0f;

    /* the tank pays for the drive: the rear nozzle burns while the throttle is open OR the boost key
       is down (22/s, br_phys's own boost spend), and air refills when it is not. had_air is the tank
       as the tick found it: br_phys's air-tick! will not START a burn from an empty tank, however
       much has trickled back in by the time the nozzle is asked for. */
    const int had_air = (b->tank > 0);
    int burning = (throttle > 0.01f || (boost && had_air)) && had_air;
    float thrust_scale = 1.0f;
    if (burning) {
        b->tank = phys_rocket_tank_step(b->tank, phys_rocket_boost_drain(dts_milli));
        /* the booster is its own nozzle: holding it open on top of the throttle burns it wider */
        if (boost && b->tank > 0) b->tank = phys_rocket_tank_step(b->tank, phys_rocket_boost_drain(dts_milli));
        thrust_scale += (float)phys_rocket_boost_permille(b->tank) * 0.001f;
    } else {
        b->tank = phys_rocket_tank_fill(b->tank, phys_rocket_refill_gain(b->grounded, dts_milli));
    }

    if (throttle > 0.01f) {
        float drive = BUGGY_BASE_DRIVE_FORCE * phys_rocket_drive_scale() * buggy_drive_force(speed_norm)
                      * throttle * dt_scale * thrust_scale;
        forward_speed += drive;
    } else if (throttle < -0.01f) {
        if (forward_speed > 0.03f) {
            float brake_strength = 1.0f + (forward_speed / top) * 0.55f;
            forward_speed -= BUGGY_BRAKE_FRICTION * (-throttle) * brake_strength * dt_scale;
            if (forward_speed < 0.0f) forward_speed = 0.0f;
        } else {
            float rev_norm = fabsf(forward_speed) / phys_rocket_reverse_top_speed();
            if (rev_norm > 1.0f) rev_norm = 1.0f;
            forward_speed += throttle * BUGGY_BASE_DRIVE_FORCE * 0.72f * buggy_drive_force(rev_norm) * dt_scale;
        }
    } else if (forward_speed > 0.0f) {
        forward_speed -= BUGGY_COAST_FRICTION * dt_scale * 0.55f;   /* it coasts: the fans don't drag */
        if (forward_speed < 0.0f) forward_speed = 0.0f;
    }

    /* BOOST: the rear nozzle, straight along the nose (br_phys fly-sub!'s 270, drive-sub!'s 285).
       It is a separate key from the throttle because it is a separate nozzle: throttle is the drive,
       boost is the shove. An empty tank has nothing to shove with. */
    if (boost && had_air && forward_speed < top) {
        forward_speed += phys_rocket_boost_accel() * dt_scale;
    }

    if (forward_speed > top) forward_speed = top;
    if (forward_speed < -phys_rocket_reverse_top_speed()) forward_speed = -phys_rocket_reverse_top_speed();

    float abs_norm = fabsf(forward_speed) / top;
    if (abs_norm > 1.0f) abs_norm = 1.0f;
    float steer_sign = (forward_speed < -0.03f) ? -1.0f : 1.0f;
    float steer_response = apply_input ? 0.22f : 0.10f;
    b->steer += (steer - b->steer) * steer_response * dt_scale;
    if (b->steer > 1.0f) b->steer = 1.0f;
    if (b->steer < -1.0f) b->steer = -1.0f;
    b->yaw = norm_yaw_deg(b->yaw + b->steer * buggy_turn_rate(abs_norm) * buggy_steer_authority(abs_norm)
                                          * steer_sign * dt_scale);
    float grip = buggy_lateral_grip(abs_norm) * dt_scale;
    if (grip > 1.0f) grip = 1.0f;
    lateral_speed *= (1.0f - grip);

    float r2 = -b->yaw * (3.14159265358979323846f / 180.0f);
    b->vx = sinf(r2) * forward_speed + cosf(r2) * lateral_speed;
    b->vz = -cosf(r2) * forward_speed + sinf(r2) * lateral_speed;
    buggy_move_xz_blocked(b, b->vx, b->vz);

    float heights[4];
    buggy_sample_wheel_heights(b, heights);
    float support_avg = (heights[0] + heights[1] + heights[2] + heights[3]) * 0.25f;
    float rest = support_avg + phys_rocket_hover_height();

    /* THE FANS hold the belly at the hover height, free -- in br_phys only the nozzles, the jets and
       the boost cost air, the fans are what they are called. THE FOUR LIFT NOZZLES are the commanded
       part: with the lift key held and air left, they climb instead of holding (the spring is off, so
       the car leaves the surface the way BR's car does) and pay 26/s out of the tank; released, the
       spring catches it again and settles it back down. */
    const int lifting = (lift > 0.02f && b->tank > 0);
    /* THE SIREN'S TWO KEYS (founder: "when you are boosting or hitting space for hover the siren is
       triggered by those things"). This records the COMMAND only; siren_rules.prn decides whether a
       police car sounds, and which siren, so the rule is not copied into the integration. */
    b->siren = (b->police && (boost || lifting)) ? 1 : 0;
    /* THE ICE CREAM TRUCK'S SONG (founder: "add ice cream trucks ... song affordances"). Same split as the
       siren: this records whether the truck is MOVING (a parked vendor blaring its jingle all night is a
       noise complaint, not an affordance), and PARENA's icecream-trigger decides whether that means the song
       plays. A civilian car is silent because ice_cream is 0. */
    b->song = (b->ice_cream && (fabsf(b->vx) + fabsf(b->vz) > 0.5f)) ? 1 : 0;
    if (lifting) b->tank = phys_rocket_tank_step(b->tank, phys_rocket_lift_drain(dts_milli));
    float err_milli = (rest - b->y) * 1000.0f;
    float fan = (b->tank > 0) ? 1.0f : 0.0f;
    float accel;
    if (lifting) {
        accel = phys_rocket_lift_accel() * lift * fan;
    } else {
        accel = (float)phys_rocket_hover_accel_milli((int)err_milli) * 0.001f * fan;
    }
    b->vy += accel - BUGGY_GRAVITY * 0.55f * dt_scale;
    b->vy *= 0.86f;
    if (b->vy > ROCKET_CLIMB_CAP) b->vy = ROCKET_CLIMB_CAP;
    b->y += b->vy;

    float floor_y = support_avg + BUGGY_CHASSIS_CLEARANCE;
    if (b->y < floor_y) { b->y = floor_y; b->vy = 0.0f; }
    b->grounded = (b->y <= rest + 0.15f) ? 1 : 0;

    float front_avg = 0.5f * (heights[0] + heights[1]);
    float rear_avg = 0.5f * (heights[2] + heights[3]);
    float left_avg = 0.5f * (heights[0] + heights[2]);
    float right_avg = 0.5f * (heights[1] + heights[3]);
    float target_pitch = atanf((front_avg - rear_avg) / BUGGY_WHEELBASE) * (180.0f / 3.14159265358979323846f);
    float target_roll = atanf((left_avg - right_avg) / BUGGY_TRACK_WIDTH) * (180.0f / 3.14159265358979323846f);
    if (target_pitch > 28.0f) target_pitch = 28.0f;
    if (target_pitch < -28.0f) target_pitch = -28.0f;
    if (target_roll > 22.0f) target_roll = 22.0f;
    if (target_roll < -22.0f) target_roll = -22.0f;
    b->pitch += (target_pitch - b->pitch) * 0.35f;
    b->roll += (target_roll - b->roll) * 0.35f;
}

/* simulate_buggy_state_ex -- the full signature: lift is the four nozzles' command (0..1) and boost is
   the rear nozzle's key. Only the rocket profile reads them today; the ordinary buggy ignores both,
   so a caller that has no such keys can keep using the five-argument form below. */
/* buggy_settle_on_ground -- gravity, the blocked xz move, and the four-wheel ground support/pitch/roll every wheeled
   car shares (the buggy, and the BEDROCK RACERS rally car in rally_car.h). Factored out of simulate_buggy_state_ex
   unchanged. */
static inline void buggy_settle_on_springs(BuggyState *b, float dt_scale) {
    const PhysSusp *S = &g_phys_susp;
    buggy_move_xz_blocked(b, b->vx, b->vz);
    float h[4];
    buggy_sample_wheel_heights(b, h);
    float front = 0.5f * (h[0] + h[1]), rear = 0.5f * (h[2] + h[3]), left = 0.5f * (h[0] + h[2]), right = 0.5f * (h[1] + h[3]);
    float ride = 0.5f * (front + rear) + BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;   /* where the body stands at rest */
    b->vy -= S->gravity * dt_scale;
    float squash = ride + S->gravity / S->spring - b->y;    /* how far the springs are compressed (a little, at rest) */
    b->grounded = squash + S->droop > 0.0f ? 1 : 0;         /* past full droop the wheels are off the road */
    if (squash > 0.0f) {
        /* the damper works between the body and the ROAD: over a crest the body keeps the climb it had, and flies */
        float r = -b->yaw * (3.14159265358979323846f / 180.0f);
        float climb = (front - rear) / buggy_wheelbase(b) * (b->vx * sinf(r) - b->vz * cosf(r));
        climb = climb > 0.6f ? 0.6f : (climb < -0.6f ? -0.6f : climb);
        b->vy += S->spring * squash * dt_scale;
        b->vy -= (b->vy - climb) * S->damp * dt_scale;
    }
    b->y += b->vy * dt_scale;
    if (b->y < ride - S->travel) { b->y = ride - S->travel; if (b->vy < 0.0f) b->vy = 0.0f; }   /* the bump stops */
    if (b->grounded) {
        float tp = atanf((front - rear) / buggy_wheelbase(b)) * (180.0f / 3.14159265358979323846f);
        float tr = atanf((left - right) / BUGGY_TRACK_WIDTH) * (180.0f / 3.14159265358979323846f);
        tp = tp > 28.0f ? 28.0f : (tp < -28.0f ? -28.0f : tp);
        tr = tr > 22.0f ? 22.0f : (tr < -22.0f ? -22.0f : tr);
        b->pitch += (tp - b->pitch) * 0.22f;
        b->roll += (tr - b->roll) * 0.22f;
    } else {
        b->pitch *= 0.995f;
        b->roll *= 0.995f;
    }
}

static inline void buggy_settle_on_ground(BuggyState *b, float dt_scale) {
    if (buggy_sprung(b)) { buggy_settle_on_springs(b, dt_scale); return; }
    if (!b->grounded) b->vy -= BUGGY_GRAVITY * dt_scale;
    b->y += b->vy;
    buggy_move_xz_blocked(b, b->vx, b->vz);

    float heights[4];
    buggy_sample_wheel_heights(b, heights);
    float front_avg = 0.5f * (heights[0] + heights[1]);
    float rear_avg = 0.5f * (heights[2] + heights[3]);
    float left_avg = 0.5f * (heights[0] + heights[2]);
    float right_avg = 0.5f * (heights[1] + heights[3]);
    float target_pitch = atanf((front_avg - rear_avg) / BUGGY_WHEELBASE) * (180.0f / 3.14159265358979323846f);
    float target_roll = atanf((left_avg - right_avg) / BUGGY_TRACK_WIDTH) * (180.0f / 3.14159265358979323846f);
    if (target_pitch > 28.0f) target_pitch = 28.0f;
    if (target_pitch < -28.0f) target_pitch = -28.0f;
    if (target_roll > 22.0f) target_roll = 22.0f;
    if (target_roll < -22.0f) target_roll = -22.0f;
    float support_avg = (heights[0] + heights[1] + heights[2] + heights[3]) * 0.25f;
    float support_y = support_avg + BUGGY_WHEEL_RADIUS + BUGGY_CHASSIS_CLEARANCE;
    if (b->y <= support_y + 0.15f) {
        b->y = support_y;
        b->vy = 0.0f;
        b->grounded = 1;
        b->pitch += (target_pitch - b->pitch) * 0.35f;
        b->roll += (target_roll - b->roll) * 0.35f;
    } else {
        b->grounded = 0;
        b->pitch *= 0.995f;
        b->roll *= 0.995f;
    }
}

#include "rally_car.h"

static inline void simulate_buggy_state_ex(BuggyState *b, float throttle, float steer, float dt, int apply_input,
                                           float lift, int boost) {
    if (!b || !b->active) return;
    if (b->rocket) { simulate_rocket_car_state(b, throttle, steer, dt, apply_input, lift, boost); return; }
    if (b->rally && rally_rules_installed()) {   /* BEDROCK RACERS: the drive comes from rally_tick_input, not here */
        RallyInput ri = rally_input_from_axes(apply_input ? throttle : 0.0f, apply_input ? steer : 0.0f, 0, 0, 0);
        simulate_rally_car_state(b, &ri, dt);
        return;
    }
    b->siren = 0;   /* an ordinary buggy has no siren, whatever the last car in this slot was */
    b->song = 0;    /* and no jingle either */

    if (throttle > 1.0f) throttle = 1.0f;
    if (throttle < -1.0f) throttle = -1.0f;
    if (steer > 1.0f) steer = 1.0f;
    if (steer < -1.0f) steer = -1.0f;

    float dt_scale = dt / 0.016f;
    if (dt_scale < 0.0f) dt_scale = 0.0f;

    if (!apply_input) {
        throttle = 0.0f;
        steer = 0.0f;
    }

    float r = -b->yaw * (3.14159265358979323846f / 180.0f);
    float fwd_x = sinf(r);
    float fwd_z = -cosf(r);
    float right_x = cosf(r);
    float right_z = sinf(r);

    float forward_speed = b->vx * fwd_x + b->vz * fwd_z;
    float lateral_speed = b->vx * right_x + b->vz * right_z;
    float speed_norm = fabsf(forward_speed) / buggy_top_speed();
    if (speed_norm > 1.0f) speed_norm = 1.0f;

    if (throttle > 0.01f) {
        float drive = BUGGY_BASE_DRIVE_FORCE * buggy_drive_force(speed_norm) * throttle * dt_scale;
        forward_speed += drive;
    } else if (throttle < -0.01f) {
        if (forward_speed > 0.03f) {
            float brake_strength = 1.0f + (forward_speed / buggy_top_speed()) * 0.55f;
            forward_speed -= BUGGY_BRAKE_FRICTION * (-throttle) * brake_strength * dt_scale;
            if (forward_speed < 0.0f) forward_speed = 0.0f;
        } else {
            float rev_norm = fabsf(forward_speed) / buggy_reverse_top_speed();
            if (rev_norm > 1.0f) rev_norm = 1.0f;
            float rev_force = BUGGY_BASE_DRIVE_FORCE * 0.72f * buggy_drive_force(rev_norm);
            forward_speed += throttle * rev_force * dt_scale;
        }
    } else {
        if (forward_speed > 0.0f) {
            forward_speed -= BUGGY_COAST_FRICTION * dt_scale;
            if (forward_speed < 0.0f) forward_speed = 0.0f;
        } else if (forward_speed < 0.0f) {
            forward_speed += (BUGGY_COAST_FRICTION * 1.15f) * dt_scale;
            if (forward_speed > 0.0f) forward_speed = 0.0f;
        }
    }

    if (forward_speed > buggy_top_speed()) forward_speed = buggy_top_speed();
    if (forward_speed < -buggy_reverse_top_speed()) forward_speed = -buggy_reverse_top_speed();

    float abs_norm = fabsf(forward_speed) / buggy_top_speed();
    if (abs_norm > 1.0f) abs_norm = 1.0f;

    float steer_rate = buggy_turn_rate(abs_norm);
    float steer_authority = buggy_steer_authority(abs_norm);
    float steer_sign = (forward_speed < -0.03f) ? -1.0f : 1.0f;
    float steer_response = apply_input ? 0.22f : 0.10f;
    b->steer += (steer - b->steer) * steer_response * dt_scale;
    if (b->steer > 1.0f) b->steer = 1.0f;
    if (b->steer < -1.0f) b->steer = -1.0f;
    b->yaw = norm_yaw_deg(b->yaw + b->steer * steer_rate * steer_authority * steer_sign * dt_scale);

    float grip = buggy_lateral_grip(abs_norm) * dt_scale;
    if (grip > 1.0f) grip = 1.0f;
    lateral_speed *= (1.0f - grip);

    float r2 = -b->yaw * (3.14159265358979323846f / 180.0f);
    float new_fwd_x = sinf(r2);
    float new_fwd_z = -cosf(r2);
    float new_right_x = cosf(r2);
    float new_right_z = sinf(r2);
    b->vx = new_fwd_x * forward_speed + new_right_x * lateral_speed;
    b->vz = new_fwd_z * forward_speed + new_right_z * lateral_speed;

    buggy_settle_on_ground(b, dt_scale);
}

/* every existing caller (the server's cars, the heli tests, the buggy wall test) drives with throttle
   and steer alone; they get the five-argument form and no lift or boost. */
static inline void simulate_buggy_state(BuggyState *b, float throttle, float steer, float dt, int apply_input) {
    simulate_buggy_state_ex(b, throttle, steer, dt, apply_input, 0.0f, 0);
}

/* buggy_chase_steer_intent -- warthog-style steering (#542): the buggy rotates toward the camera heading
   (cam_yaw), so the camera is the "wheel" and the orbit camera (lobby draw_scene) keeps the buggy framed.
   Steers whenever the driver is on the throttle OR the buggy is still rolling (a coasting buggy used to
   ignore the camera). simulate_buggy_state flips the wheel when reversing, so the intent is flipped here
   to keep the net rotation toward the camera instead of away from it. Returns -1..1. */
static inline float buggy_chase_steer_intent(const BuggyState *b, float throttle, float cam_yaw) {
    float yaw_err = norm_yaw_deg(cam_yaw - b->yaw);
    if (yaw_err > 180.0f) yaw_err -= 360.0f;
    if (yaw_err < -180.0f) yaw_err += 360.0f;
    float intent = yaw_err / 50.0f;
    float yr = -b->yaw * (3.14159265358979323846f / 180.0f);
    float fwd_spd = b->vx * sinf(yr) + b->vz * -cosf(yr);
    if (fabsf(throttle) < 0.05f && fabsf(fwd_spd) < 0.3f) intent = 0.0f;
    if (fwd_spd < -0.03f) intent = -intent;
    if (intent > 1.0f) intent = 1.0f;
    if (intent < -1.0f) intent = -1.0f;
    return intent;
}

static inline void simulate_buggy_drive(PlayerState *p, float throttle, float steer, float dt) {
    if (!p || !p->in_vehicle) return;
    BuggyState temp = {0};
    temp.active = 1;
    temp.x = p->x; temp.y = p->y; temp.z = p->z;
    temp.vx = p->vx; temp.vy = p->vy; temp.vz = p->vz;
    temp.yaw = p->yaw;
    temp.grounded = p->on_ground;
    simulate_buggy_state(&temp, throttle, steer, dt, 1);
    p->x = temp.x; p->y = temp.y; p->z = temp.z;
    p->vx = temp.vx; p->vy = temp.vy; p->vz = temp.vz;
    p->yaw = temp.yaw;
    p->on_ground = temp.grounded;
}

void accelerate(PlayerState *p, float wish_x, float wish_z, float wish_speed, float accel) {
    float speed = sqrtf(p->vx*p->vx + p->vz*p->vz);
    if (p->crouching && speed > 0.75f && p->on_ground) return;
    if (p->crouching && p->on_ground && speed < 0.75f && wish_speed > CROUCH_SPEED) wish_speed = CROUCH_SPEED;
    float current_speed = (p->vx * wish_x) + (p->vz * wish_z);
    float add_speed = wish_speed - current_speed;
    if (add_speed <= 0) return;
    float acc_speed = accel * MAX_SPEED; 
    if (acc_speed > add_speed) acc_speed = add_speed;
    p->vx += acc_speed * wish_x; p->vz += acc_speed * wish_z;
}

/* phys_resolve_oriented -- player vs one rotated/ramped box: four stacked spheres (feet to head,
   radius = player half-width) pushed out of the inflated polytope. Walkable surfaces (normal.y >
   0.5, i.e. under ~60 degrees -- ramps, tilted tops) lift the player straight up so they climb
   instead of being shoved backwards; ceilings push down; steep faces act as walls. Returns 1 if
   the player landed on it this call. */
/* a sill: an edge this low is walked over by whoever is not on the way up. (Floors lie 0.1 over the ground so that they show, and that alone
   kept everybody out of every house and shop of BIG_O's city.) Under anything a level is built to be stopped by */
#define PHYS_SILL_UP 0.5f
#define PHYS_RAMP_STEP_UP 0.75f /* max lip stepped onto when leaving a ramp/rotated cube */
static inline int phys_resolve_oriented(PlayerState *p, const Box *b, const BoxOrient *o, float pw, float ph) {
    int landed = 0;
    float ys[4] = { pw, ph / 3.0f, 2.0f * ph / 3.0f, ph - pw };
    for (int iter = 0; iter < 3; iter++) {
        int moved = 0;
        for (int k = 0; k < 4; k++) {
            float n[3], depth;
            if (!obb_sphere_push(b->x, b->y, b->z, b->w, b->h, b->d, o, p->x, p->y + ys[k], p->z, pw, n, &depth)) continue;
            moved = 1;
            if (n[1] > 0.5f) {
                p->y += depth / n[1];
                if (p->vy < 0.0f) p->vy = 0.0f;
                p->on_ground = 1;
                landed = 1;
            } else if (n[1] < -0.5f) {
                p->y -= depth / -n[1];
                if (p->vy > 0.0f) p->vy = 0.0f;
            } else {
                p->x += n[0] * depth;
                p->z += n[2] * depth;
                float vn = p->vx * n[0] + p->vz * n[2];
                if (vn < 0.0f) { p->vx -= vn * n[0]; p->vz -= vn * n[2]; }
            }
        }
        if (!moved) break;
    }
    return landed;
}

void resolve_collision(PlayerState *p) {
    float pw = p->in_vehicle ? 3.0f : PLAYER_WIDTH;
    float ph = p->in_vehicle ? 3.0f : (p->crouching ? PLAYER_CROUCH_HEIGHT : PLAYER_HEIGHT);
    p->on_ground = 0;
    // S478b real, per-tick default: the flat-floor/terrain landing branches below have no
    // material concept (only SCENE_CUSTOM_LEVEL boxes do -- see the per-box loop's own real
    // material_idx lookup further down), so they keep this global baseline. Set unconditionally,
    // every tick, so a player who just left a sticky/slick custom-level box doesn't keep its
    // stale friction value after stepping onto ordinary ground.
    p->ground_friction = FRICTION;
    g_last_ground_source_terrain = 0;
    // Real, found-live bug (founder real-time: "i made a level with an embeded level and for
    // some reason when i jump it teleports me outside the walls"): the per-box loop below used
    // to recompute `prev_y = p->y - p->vy` fresh for EACH overlapping box, to tell "was I above
    // this box's top last frame" (landing) apart from "did I walk into its side" (push-out).
    // That approximation is only valid using the ORIGINAL per-tick vy -- but the landing branch
    // itself zeroes p->vy (`p->vy = 0`) the moment the FIRST overlapping box resolves as a
    // landing. With two or more boxes overlapping the player in the same tick (real, common with
    // tightly-nested/"embedded" level geometry -- an inner room's walls sitting close to an
    // outer room's), every box checked AFTER the first one recomputed prev_y from the
    // ALREADY-ZEROED vy, i.e. prev_y = p->y - 0 = p->y (the CURRENT, already-corrected position,
    // not the true previous one) -- a meaningless comparison that could misclassify a real
    // side-on collision as "was already above the box," skipping the horizontal push-out branch
    // entirely and letting the player's position stand wherever the FIRST box's resolution left
    // it, even if that's past/outside a wall the second box should have blocked. Captured once,
    // here, before the loop can touch vy, so every box in the loop uses the real, same
    // frame-start value.
    float frame_prev_y = p->y - p->vy;

    float ground_floor = 0.0f;
    int terrain_ok = 0;
    if (g_scene_terrain.active && terrain_contains_world(&g_scene_terrain, p->x, p->z)) {
        terrain_ok = 1;
        ground_floor = terrain_sample_height(&g_scene_terrain, p->x, p->z);
        if (ground_floor < phys_floor_y()) ground_floor = phys_floor_y();
    }
    // S459-08: SCENE_CUSTOM_LEVEL's own real, configurable ground plane -- see
    // g_custom_level_ground_plane_enabled's own doc comment above. Every other scene keeps this
    // at 1 unconditionally (no change to their own existing "no terrain -> flat floor at y=0
    // everywhere" behavior).
    int custom_level_floor_ok = 1;
    if (phys_scene_id == SCENE_CUSTOM_LEVEL) {
        if (!g_custom_level_ground_plane_enabled) {
            custom_level_floor_ok = 0;
        } else {
            float half = (g_custom_level_ground_plane_squares * CUSTOM_LEVEL_GRID_CELL_SIZE) / 2.0f;
            if (p->x < -half || p->x > half || p->z < -half || p->z > half) custom_level_floor_ok = 0;
        }
    }
    if (custom_level_floor_ok && (p->y < phys_floor_y() || (terrain_ok && p->y < ground_floor))) {
        p->y = terrain_ok ? ground_floor : phys_floor_y();
        p->vy = 0.0f;
        p->on_ground = 1;
        g_last_ground_source_terrain = terrain_ok ? 1 : 0;
    } else if (custom_level_floor_ok && terrain_ok && p->vy <= 0.0f && !p->rides) {
        /* Step-down snap: keep the player glued to downslopes without requiring
           them to fall back through the surface after each horizontal step. (Not
           on a board: bigo_skate.c sees to that, and on concrete a hand's breadth
           over the ground this put him down through it, against a ramp's foot.) */
        float above = p->y - ground_floor;
        if (above >= 0.0f && above < 0.55f) {
            p->y = ground_floor;
            p->vy = 0.0f;
            p->on_ground = 1;
            g_last_ground_source_terrain = 1;
        }
    }
    /* Rotated cubes / ramps first, so the plain-cube pass below knows whether the player is
       standing on a slope (see the step-up in its side-face branch). No-op without oriented boxes. */
    int on_oriented = 0;
    for(int i=1; i<map_count; i++) {
        const BoxOrient *bo = phys_box_orient(i);
        if (!bo) continue;
        Box b = map_geo[i];
        if (phys_resolve_oriented(p, &b, bo, pw, ph)) {
            on_oriented = 1;
            g_last_ground_source_terrain = 0;
            p->ground_friction = g_custom_level_material_friction[g_custom_level_material_idx[i]];
        }
    }
    for(int i=1; i<map_count; i++) {
        Box b = map_geo[i];
        if (phys_box_orient(i)) continue;
        if (p->x + pw > b.x - b.w/2 && p->x - pw < b.x + b.w/2 &&
            p->z + pw > b.z - b.d/2 && p->z - pw < b.z + b.d/2) {
            if (p->y < b.y + b.h/2 && p->y + ph > b.y - b.h/2) {
                if (frame_prev_y >= b.y + b.h/2) {
                    p->y = b.y + b.h/2; p->vy = 0; p->on_ground = 1;
                    g_last_ground_source_terrain = 0;
                    // S478b real, per-box ground friction -- only SCENE_CUSTOM_LEVEL boxes carry
                    // a real material_idx (g_custom_level_material_idx is populated exclusively
                    // by phys_set_custom_level; every other built-in scene's own map_geo array
                    // has no parallel material table at all). Landing on more than one box in
                    // the same tick (real, see frame_prev_y's own doc comment above) means
                    // whichever box's landing branch runs LAST wins -- same real "last one wins"
                    // convention p->y itself already has in that same scenario.
                    if (phys_scene_id == SCENE_CUSTOM_LEVEL) {
                        p->ground_friction = g_custom_level_material_friction[g_custom_level_material_idx[i]];
                    }
                } else if ((on_oriented && b.y + b.h/2 - p->y <= PHYS_RAMP_STEP_UP) || (p->vy <= 0.0f && b.y + b.h/2 - p->y <= PHYS_SILL_UP)) {
                    /* Walking off the top of a ramp onto a plain cube: the slope only reaches full
                       height at its very edge, but this box's face blocks one player-width earlier,
                       leaving a small lip. Step up onto it instead of stalling at the seam. */
                    p->y = b.y + b.h/2; p->vy = 0; p->on_ground = 1;
                    g_last_ground_source_terrain = 0;
                    p->ground_friction = g_custom_level_material_friction[g_custom_level_material_idx[i]];
                } else {
                    float dx = p->x - b.x; float dz = p->z - b.z;
                    float w = (b.w > 0.1f) ? b.w : 1.0f;
                    float d = (b.d > 0.1f) ? b.d : 1.0f;
                    if (fabs(dx)/w > fabs(dz)/d) { 
                        p->vx = 0; p->x = (dx > 0) ? b.x + b.w/2 + pw : b.x - b.w/2 - pw;
                    } else { 
                        p->vz = 0; p->z = (dz > 0) ? b.z + b.d/2 + pw : b.z - b.d/2 - pw;
                    }
                }
            }
        }
    }
}

/* Wall ride (founder real-time 2026-10-15: "holding ctrl for crouch implement wall ride just like
   lucio from overwatch except momentum with shankpit ... we dont want to change ANYTHING about how
   that physics currently works, we just want to allow you to magnet to the wall via ctrl crouch
   slide"). Purely additive: phys_wall_ride_probe only reports a wall; update_entity only consults
   it for a player who is airborne AND holding crouch, a state that previously had no special
   handling at all (the crouch-slide checks in apply_friction/accelerate are all on_ground-gated),
   so every existing ground/air/slide path is bit-for-bit unchanged. */
#define PHYS_WALL_RIDE_REACH 0.18f      /* how far past the player's own radius a wall still magnets */
#define PHYS_WALL_RIDE_MIN_SPEED 0.30f  /* slower than this along the wall and you just fall off */
#define PHYS_WALL_RIDE_PULL 0.03f       /* gentle per-tick pull into the wall to keep contact */

/* Finds the nearest steep, side-on wall face within reach of the player (axis-aligned cubes and
   rotated/ramped boxes alike). Returns 1 and the horizontal unit normal (pointing from the wall
   toward the player) if found. Ground tops/ceilings (|n.y| large) never count as walls. */
static inline int phys_wall_ride_probe(const PlayerState *p, float *out_nx, float *out_nz) {
    float pw = PLAYER_WIDTH + PHYS_WALL_RIDE_REACH;
    float ph = p->crouching ? PLAYER_CROUCH_HEIGHT : PLAYER_HEIGHT;
    float best = 1e30f, bnx = 0.0f, bnz = 0.0f;
    int found = 0;
    for (int i = 1; i < map_count; i++) {
        const Box b = map_geo[i];
        const BoxOrient *bo = phys_box_orient(i);
        if (bo) {
            float ys[2] = { ph * 0.35f, ph * 0.75f };
            for (int k = 0; k < 2; k++) {
                float n[3], depth;
                if (!obb_sphere_push(b.x, b.y, b.z, b.w, b.h, b.d, bo, p->x, p->y + ys[k], p->z, pw, n, &depth)) continue;
                if (fabsf(n[1]) > 0.5f) continue;
                float hl = sqrtf(n[0] * n[0] + n[2] * n[2]);
                if (hl < 0.001f) continue;
                float score = -depth;
                if (score < best) { best = score; bnx = n[0] / hl; bnz = n[2] / hl; found = 1; }
            }
            continue;
        }
        if (p->y >= b.y + b.h / 2 || p->y + ph <= b.y - b.h / 2) continue; /* above/below: not a side face */
        float dx = p->x - b.x, dz = p->z - b.z;
        float ex = b.w / 2 + pw - fabsf(dx), ez = b.d / 2 + pw - fabsf(dz);
        if (ex <= 0.0f || ez <= 0.0f) continue;                           /* out of reach */
        if (fabsf(dx) - b.w / 2 < -pw * 0.5f && fabsf(dz) - b.d / 2 < -pw * 0.5f) continue; /* inside the box */
        /* nearest face = smaller penetration of the inflated box (same axis choice resolve_collision uses) */
        float score = (ex < ez) ? -ex : -ez;
        if (score < best) {
            best = score; found = 1;
            if (ex < ez) { bnx = (dx > 0.0f) ? 1.0f : -1.0f; bnz = 0.0f; }
            else         { bnx = 0.0f; bnz = (dz > 0.0f) ? 1.0f : -1.0f; }
        }
    }
    if (!found) return 0;
    *out_nx = bnx; *out_nz = bnz;
    return 1;
}

/* One wall-ride tick: call after apply_friction, in place of this tick's gravity. Returns 1 if the
   player is magnetised to a wall (caller then skips gravity). Keeps horizontal momentum (with the
   same low SLIDE_FRICTION drag the ground crouch-slide uses, so holding ctrl sustains it and it
   bleeds off to the point you fall), cancels any component into the wall and pulls gently into it. */
static inline int phys_wall_ride_tick(PlayerState *p) {
    if (!p->crouching || p->on_ground || p->in_vehicle) return 0;
    float nx, nz;
    if (!phys_wall_ride_probe(p, &nx, &nz)) return 0;
    float into = p->vx * nx + p->vz * nz;
    float tx = p->vx - into * nx, tz = p->vz - into * nz;   /* velocity along the wall */
    float speed = sqrtf(tx * tx + tz * tz);
    if (speed < PHYS_WALL_RIDE_MIN_SPEED) return 0;
    float keep = 1.0f - SLIDE_FRICTION;
    p->vx = tx * keep - nx * PHYS_WALL_RIDE_PULL;
    p->vz = tz * keep - nz * PHYS_WALL_RIDE_PULL;
    p->vy = 0.0f;
    return 1;
}

void phys_respawn(PlayerState *p, unsigned int now) {
    p->active = 1; p->state = STATE_ALIVE;
    /* A job's health pool when one is installed (stats_apply.h); the engine's own 100 otherwise. */
    p->health = g_phys_stats_health_hook ? g_phys_stats_health_hook(p, 100) : 100;
    p->shield = 100; p->respawn_time = 0; p->in_vehicle = 0;
    /* A fresh body must not inherit the clock of the hit that killed the last one. */
    p->shield_regen_base = p->shield; p->shield_regen_at_ms = now; p->shield_regen_timer = 0;
    p->katana_slash_timer = 0;
    memset(&p->sword, 0, sizeof p->sword);
    p->dash_timer = 0;
    p->dash_vx = p->dash_vy = p->dash_vz = 0.0f;
    p->dash_hit_count = 0;
    p->use_was_down = 0;
    // S459-48, real, found-live production bug: SCENE_CUSTOM_LEVEL (QUEUE's own real level,
    // S459-41) was missing from this whitelist -- every QUEUE death->respawn cycle was silently
    // resetting scene_id back to SCENE_GARAGE_OSAKA, kicking the player OUT of NEWPIT (or
    // whichever level is admin-flagged default) on every single respawn. Found while diagnosing
    // why a real Python RL client (scripts/rl_env_packet.py) never received a valid post-spawn
    // snapshot -- checked this whitelist directly rather than assuming, since QUEUE connect's own
    // separate bug (see server_handle_packet's MODE_QUEUE branch, also fixed this same commit)
    // meant the FIRST spawn never even reached this function, but every ongoing respawn-after-
    // death for the standing bot pool already had been hitting this exact bug live.
    if (p->scene_id != SCENE_GARAGE_OSAKA && p->scene_id != SCENE_STADIUM &&
        p->scene_id != SCENE_VOXWORLD && p->scene_id != SCENE_DUST_COMPOUND &&
        p->scene_id != SCENE_OIL_TANKER && p->scene_id != SCENE_POO_POO_ISLAND &&
        p->scene_id != SCENE_CITY && p->scene_id != SCENE_CUSTOM_LEVEL) {
        p->scene_id = SCENE_GARAGE_OSAKA;
    }
    scene_spawn_for_player(p, &p->x, &p->y, &p->z);
    p->current_weapon = WPN_MAGNUM;
    for(int i=0; i<MAX_WEAPONS; i++) p->ammo[i] = WPN_STATS[i].ammo_max;
    p->storm_charges = 0;
    p->carried_flag_team_id = -1;
    p->ctf_melee_cooldown_ms = 0;
    p->ability_cooldown = 0;
    p->hammer_cast_ticks = 0;
    p->hammer_tower_ready = 0;
    p->portal_cooldown_until_ms = 0;
    p->stunned_until_ms = 0;
    p->stun_immune_until_ms = 0;
    p->death_time_ms = 0;
    p->death_duration_ms = 0;
    p->death_dir_x = 0.0f;
    p->death_dir_z = 0.0f;
    if (p->is_bot) {
        PlayerState *winner = get_best_bot();
        if (winner && winner != p) evolve_bot(p, winner);
        p->accumulated_reward = 0.0f; /* reset after selection so next life competes on its own merit */
    }
}

static inline void spawn_projectile(Projectile *projectiles, PlayerState *p, int damage, int bounces, float speed_mult, float splash_radius, float gravity, int weapon) {
    for(int i=0; i<MAX_PROJECTILES; i++) {
        if (!projectiles[i].active) {
            Projectile *proj = &projectiles[i];
            proj->active = 1;
            proj->owner_id = p->id;
            proj->damage = damage;
            proj->bounces_left = bounces;
            proj->scene_id = (unsigned char)p->scene_id;
            proj->splash_radius = splash_radius;
            proj->gravity = gravity;
            proj->weapon = weapon;

            float r = -p->yaw * 0.0174533f; float rp = p->pitch * 0.0174533f;
            float speed = 4.0f * speed_mult;
            proj->vx = sinf(r) * cosf(rp) * speed;
            proj->vy = sinf(rp) * speed;
            proj->vz = -cosf(r) * cosf(rp) * speed;
            float gun[3]; phys_gun_at(p, gun);
            proj->x = gun[0];
            proj->y = gun[1];
            proj->z = gun[2];
            return;
        }
    }
}

/* The bow (weapon 7; PARENA bow_rules.prn). Hold the trigger to draw, let go to shoot; the right button holds it half drawn. The draw
 * is also p->sword.seen, a byte that already goes to every client and onto a run's tape: what everybody else's hands are drawn from. */
#include "bow_rules.h"
/* what a shot of this weapon does to a thing of the host's (the hitscan hook is only told which weapon): an arrow, what it was drawn to */
static int g_phys_arrow_damage = 0;
static inline int phys_shot_damage(int w) { return w == WPN_BOW && g_phys_arrow_damage > 0 ? g_phys_arrow_damage : WPN_STATS[w].dmg; }
/* one step of an arrow's flight, o + d * len: 1 if it met something of the host's that is neither wall nor body (a chest) */
typedef int (*PhysArrowHook)(int scene_id, const float o[3], const float d[3], float len, int damage);
static PhysArrowHook g_phys_arrow_hook = NULL;
static inline void phys_set_arrow_hook(PhysArrowHook fn) { g_phys_arrow_hook = fn; }
static int g_phys_replaying = 0;   /* a client running its own past inputs again (reconciliation): nothing is let go twice */
static inline void bow_tick(PlayerState *p, Projectile *projectiles, int shoot, int reload, int hold) {
    int was = p->bow_pulled, pull = shoot && p->state != STATE_DEAD;
    p->bow_pulled = 0;
    if (p->reload_timer == 1) p->ammo[WPN_BOW] = WPN_STATS[WPN_BOW].ammo_max;
    if (reload && p->reload_timer == 0 && p->bow_draw == 0 && p->ammo[WPN_BOW] < WPN_STATS[WPN_BOW].ammo_max) p->reload_timer = RELOAD_TIME_TACTICAL;
    if (p->ammo[WPN_BOW] <= 0 && p->reload_timer == 0) p->reload_timer = RELOAD_TIME_FULL;      /* the next quiver */
    if (p->reload_timer > 0 || p->attack_cooldown > 0) { p->bow_draw = 0; p->sword.seen = 0; return; }   /* no arrow on the string yet */
    if (bow_looses(p->bow_draw, was, pull) && !g_phys_replaying) {
        int d = p->bow_draw;
        spawn_projectile(projectiles, p, bow_damage(d), 0, (float)bow_speed_pm(d) * 0.001f / 4.0f, 0.0f, (float)bow_drop_pm() * 0.001f, WPN_BOW);
        p->ammo[WPN_BOW]--;
        p->is_shooting = 5; p->recoil_anim = 0.35f + 0.65f * (float)bow_drawn_pm(d) * 0.001f;
        p->attack_cooldown = g_phys_stats_rof_hook ? g_phys_stats_rof_hook(p, bow_nock_ticks()) : bow_nock_ticks();
        p->bow_draw = 0; p->sword.seen = 0;
        return;
    }
    p->bow_draw = bow_pull(p->bow_draw, pull ? 1 : 0, hold ? 1 : 0);
    p->bow_pulled = pull;
    p->sword.seen = (unsigned char)p->bow_draw;
}

void update_weapons(PlayerState *p, PlayerState *targets, Projectile *projectiles, int shoot, int reload, int ability_press, int ability2_press, unsigned int now_ms, unsigned int respawn_delay_ms) {
    if (p->in_vehicle) return; 
    if (p->reload_timer > 0) p->reload_timer--;
    if (p->attack_cooldown > 0) p->attack_cooldown--;
    if (p->is_shooting > 0) p->is_shooting--;
    if (p->ability_cooldown > 0) p->ability_cooldown--;

    /* WPN_HAMMER's E cast -- the mini tower (packages/simulation/hammer_tower.h). The timer, the
     * still requirement and the FFXI release live here rather than in the simulation layer so the
     * offline match and the dedicated server run the identical rule; only the tower itself is a
     * simulation-layer object.
     *
     * 180 ticks = 3.0 s. For the first 156 (2.6 s) ANY movement breaks the cast -- input or actual
     * velocity, so sliding off a ledge counts the same as walking. The last 24 ticks (0.4 s) are
     * the release window: you may start running and it still lands, which is the FFXI behaviour the
     * founder asked for by name. While the still requirement holds you are rooted, which is what
     * makes "when you first start casting you stop running if you are auto running" true even for
     * momentum you did not ask for. */
    if (p->hammer_cast_ticks > 0) {
        int still_required = p->hammer_cast_ticks > HAMMER_CAST_FREE_TICKS;
        int moving = (p->in_fwd > 0.05f || p->in_fwd < -0.05f ||
                      p->in_strafe > 0.05f || p->in_strafe < -0.05f ||
                      p->in_jump != 0 ||
                      (p->vx * p->vx + p->vz * p->vz) > HAMMER_CAST_MOVE_SPEED2);
        if (moving && still_required) {
            p->hammer_cast_ticks = 0;
            p->hammer_tower_ready = 0;
            if (p->ability_cooldown > HAMMER_CAST_CANCEL_COOLDOWN)
                p->ability_cooldown = HAMMER_CAST_CANCEL_COOLDOWN;
        } else {
            p->hammer_cast_ticks--;
            if (still_required) { p->vx = 0.0f; p->vz = 0.0f; }
            if (p->hammer_cast_ticks == 0) p->hammer_tower_ready = 1;
        }
    }
    // S459-66, real, found-live bug: founder real-time report of a "false positive" red kill
    // ring on the sniper, followed by a real one -- hit_feedback (the wire field driving the
    // red double-ring kill marker, apps/lobby's own draw_hud >=25 check) was NEVER reset back to
    // 0 anywhere in this codebase, server or client, once set (10/15/20/30 at the various real
    // hit/kill call sites above). A real kill (hit_feedback=30) therefore stayed on the
    // attacker's own PlayerState and kept broadcasting on every snapshot (~31Hz,
    // SERVER_SNAPSHOT_INTERVAL_TICKS) until their NEXT hit landed -- so the next real shot,
    // whatever its own actual outcome, visually looked like an immediate second kill ring (the
    // stale 30 still being sent), only for a genuinely new kill's own real hit_feedback=30 to
    // arrive right after, reading as two kill rings for one real kill. Fixed the same way every
    // other real per-tick timer in this function already decays.
    if (p->hit_feedback > 0) p->hit_feedback--;

    if (p->katana_slash_timer > 0) p->katana_slash_timer--;
    if (p->dash_timer > 0) {
        p->vx = p->dash_vx;
        p->vy = p->dash_vy;
        p->vz = p->dash_vz;
        katana_update_dash_damage(p, targets, now_ms, respawn_delay_ms);
        p->dash_timer--;
        p->is_shooting = 2;
        if (p->dash_timer <= 0) {
            p->dash_timer = 0;
            p->dash_vx = p->dash_vy = p->dash_vz = 0.0f;
        }
    }

    int w = p->current_weapon;
    if (w != WPN_BOW && (p->bow_draw || p->bow_pulled)) { p->bow_draw = p->bow_pulled = 0; p->sword.seen = 0; }   /* put away: the string is let down */
    /* Groove combat (see g_phys_groove_hook): ticks the fighter, and takes over the knife when enabled. */
    if (g_phys_groove_hook &&
        g_phys_groove_hook(p, targets, w, shoot, ability_press, ability2_press, now_ms, respawn_delay_ms)) return;
    if (g_phys_sword_hook &&
        g_phys_sword_hook(p, targets, w, shoot, ability_press, ability2_press, now_ms, respawn_delay_ms)) return;
    if (w == WPN_SPRAYCAN) {
        /* Spray can: colour cycle on the rising edge of [ / ] (ammo[WPN_SPRAYCAN] = colour index
           0..SPRAY_COLOR_COUNT-1), is_shooting held while the trigger is down so every client
           (NetPlayer.is_shooting) knows to paint. The decals themselves are client-side. */
        int cur = (p->in_paint_next ? 1 : 0) | (p->in_paint_prev ? 2 : 0);
        int rise = cur & ~p->paint_btn_prev;
        p->paint_btn_prev = cur;
        int c = p->ammo[WPN_SPRAYCAN];
        if (c < 0 || c >= SPRAY_COLOR_COUNT) c = 0;
        if (rise & 1) c = (c + 1) % SPRAY_COLOR_COUNT;
        if (rise & 2) c = (c + SPRAY_COLOR_COUNT - 1) % SPRAY_COLOR_COUNT;
        p->ammo[WPN_SPRAYCAN] = c;
        if (shoot) p->is_shooting = 3;
        /* spraying heals (PARENA shield_regen_rules.prn: spray-heal-*), up to the body's own maximum */
        if (shoot && g_phys_spray_hook && p->state != STATE_DEAD)
            g_phys_spray_hook(p, p->health_max > 0 ? p->health_max :
                                 g_phys_stats_health_hook ? g_phys_stats_health_hook(p, 100) : 100, now_ms);
        return;
    }
    if (w == WPN_BOW) { bow_tick(p, projectiles, shoot, reload, ability2_press); return; }
    /* Secondary fire (BTN_ABILITY_2: right mouse, controller left trigger) is genuinely a second
     * input, not a copy of E: the sniper's zoom is the same right mouse button, so folding RMB into
     * the BTN_ABILITY_1 bit would spend the storm charges every time someone scoped. Two weapons
     * read it: the AR's grenade (E fires the same thing, so both reach one cooldown) and the
     * magnum's spray, which is a firing mode rather than an ability -- see magnum_spray below. */
    int secondary_press = ability2_press && w == WPN_AR;
    if (ability_press || secondary_press) {
        if (w == WPN_KATANA) {
            katana_try_start_dash(p);
        } else if (w == WPN_SNIPER) {
            if (p->ability_cooldown == 0 && p->storm_charges == 0) {
                p->storm_charges = 5;
                p->ability_cooldown = 480;
            }
        } else if (w == WPN_AR && p->ability_cooldown == 0) {
            /* Underbarrel grenade -- the AR's ability on E AND on right mouse / controller LT.
             * Founder real-time: "the traditional right click thing where it fires a grenade like
             * if its an m4 or whatever with the grenade powerup attached ... it should be fast like
             * soldier 76 rocket and it should be a bit of like an arch down like its not so fast
             * that its instant like a rail gun." The old 0.7x lob read as a thrown rock; 2.2x is
             * ~9 units/tick (fast, but a real flight you can watch), and AR_GRENADE_GRAVITY pulls
             * it down every tick in update_projectiles so it arcs. Detonation is the existing
             * spawn_projectile/explode_splash pipeline: linear falloff on players, and the blast
             * hook carves destructible brick with WPN_AR's own x2 multiplier (brick_rules.prn)
             * rather than the missile's x5 -- a grenade should open a hole, not delete a wall. */
            spawn_projectile(projectiles, p, AR_GRENADE_DAMAGE, 0, AR_GRENADE_SPEED_MULT,
                             AR_GRENADE_SPLASH_RADIUS, AR_GRENADE_GRAVITY, WPN_AR);
            combat_text_note_damage(p, AR_GRENADE_DAMAGE, now_ms);
            combat_text_note_damage(p, AR_GRENADE_DAMAGE, now_ms);
            p->ability_cooldown = AR_GRENADE_COOLDOWN;
        } else if (w == WPN_HAMMER) {
            /* Mini tower. The cast starts here and pays the cooldown up front, so holding E for the
             * whole 3 s cannot start a second one; a broken cast refunds most of it (see the timer
             * block above). Nothing is built in this function -- hammer_tower_ready is what
             * local_game.h's tick consumes. */
            if (p->ability_cooldown == 0 && p->hammer_cast_ticks == 0) {
                p->hammer_cast_ticks = HAMMER_CAST_TICKS;
                p->hammer_tower_ready = 0;
                p->ability_cooldown = HAMMER_CAST_COOLDOWN;
                p->vx = 0.0f; p->vz = 0.0f;      /* you plant your feet to build */
                p->in_fwd = 0.0f; p->in_strafe = 0.0f;
                p->is_shooting = 0;
                p->recoil_anim = 0.0f;
            }
        } else if (w == WPN_SHOTGUN && p->ability_cooldown == 0) {
            /* Ground Slam (S181-05): same real pipeline as Frag Toss above,
             * tuned for a close-range high-damage/bigger-splash burst
             * instead of a lobbed grenade -- matches a tank archetype's
             * melee-range AOE, not a ranged special. First real use:
             * story_ai.c's Gore Brute. */
            spawn_projectile(projectiles, p, 90, 0, 1.2f, 6.0f, 0.0f, WPN_SHOTGUN);
            combat_text_note_damage(p, 90, now_ms);
            p->ability_cooldown = 340;
        } else if (p->ability_cooldown == 0 && p->storm_charges == 0) {
            /* Fallback for any weapon without a dedicated ability above
             * (knife, magnum, missile) -- unchanged pre-existing behavior. */
            p->storm_charges = 5;
            p->ability_cooldown = 480;
        }
    }

    /* A cast roots you: no reload and no swing until it lands or breaks. */
    if (p->hammer_cast_ticks > 0) return;

    if (reload && p->reload_timer == 0 && w != WPN_KNIFE && w != WPN_KATANA && w != WPN_HAMMER) {
        if (p->ammo[w] < WPN_STATS[w].ammo_max) {
            if (p->ammo[w] > 0) p->reload_timer = RELOAD_TIME_TACTICAL;
            else p->reload_timer = RELOAD_TIME_FULL; 
        }
    }
    if (p->reload_timer == 1) p->ammo[w] = WPN_STATS[w].ammo_max;
    if (p->dash_timer > 0) return;
    /* Magnum secondary fire: the right mouse / LT bit fan-fires the revolver instead of acting as an
     * ability. Founder real-time: "can we have it so that the right click for the magnum (pistol)
     * does rapid fire high jitter full auto? it should basically turn into a spray and pray empty the
     * mag ril quick". The bit is HELD, not edge-detected (net_sim.h copies the button state every
     * tick), so this is true full auto: every tick the cylinder is off cooldown it fires again,
     * with or without the left mouse held. It pays with the magnum's own 8-round magazine at
     * MAGNUM_SPRAY_TICKS -- the mag is gone in about half a second -- and with MAGNUM_SPRAY_SPREAD's
     * wild jitter. Each round is still the magnum's own 45, so a point-blank dump is genuinely
     * lethal: the price is the whole mag and the reload, not a hidden damage nerf. */
    int magnum_spray = (w == WPN_MAGNUM) && ability2_press;
    if ((shoot || magnum_spray) && p->attack_cooldown == 0 && p->reload_timer == 0) {
        if (p->storm_charges > 0 && w == WPN_SNIPER) {
            int storm_damage = (int)(WPN_STATS[w].dmg * 0.7f);
            spawn_projectile(projectiles, p, storm_damage, 1, 1.5f, 0.0f, 0.0f, WPN_SNIPER);
            p->storm_charges--;
            p->attack_cooldown = 8;
            p->recoil_anim = 0.5f;
            return;
        }
        if (w != WPN_KNIFE && w != WPN_KATANA && w != WPN_HAMMER && p->ammo[w] <= 0) p->reload_timer = RELOAD_TIME_FULL;
        else {
            p->is_shooting = 5; p->recoil_anim = 1.0f;
            /* Haste is a multiplier on the weapon's own ROF, never a rewrite of it -- a knife stays a
               knife. No job installed: the ROF exactly as authored. The spray interval rides the same
               hook, so a fast job fan-fires faster instead of the two numbers disagreeing. */
            int rof = magnum_spray ? MAGNUM_SPRAY_TICKS : WPN_STATS[w].rof;
            p->attack_cooldown = g_phys_stats_rof_hook ? g_phys_stats_rof_hook(p, rof) : rof;
            if (w != WPN_KNIFE && w != WPN_KATANA && w != WPN_HAMMER) p->ammo[w]--;
            if (w == WPN_KATANA) {
                p->katana_slash_timer = KATANA_SLASH_ACTIVE_TICKS;
                p->recoil_anim = 0.35f;
                katana_try_slash(p, targets, now_ms, respawn_delay_ms);
                return;
            }
            if (w == WPN_KNIFE) {
                if (g_phys_map_hitscan_hook) { /* melee still reaches world props (loot chests); brick_world ignores WPN_KNIFE */
                    float kr = -p->yaw * 0.0174533f, kp = p->pitch * 0.0174533f;
                    g_phys_map_hitscan_hook(p->scene_id, p->x, p->y + EYE_HEIGHT, p->z, sinf(kr) * cosf(kp), sinf(kp), -cosf(kr) * cosf(kp), w);
                }
                phys_try_melee_strike(p, targets, WPN_STATS[w].dmg, 10, 1, now_ms, respawn_delay_ms);
                return;
            }
            if (w == WPN_HAMMER) {
                p->recoil_anim = 0.8f;
                if (g_phys_map_hitscan_hook) {      /* as the knife does: a chest, an egg of THE DUCK's (brick_world has it from the surface hook, and ignores this one) */
                    float kr = -p->yaw * 0.0174533f, kp = p->pitch * 0.0174533f;
                    g_phys_map_hitscan_hook(p->scene_id, p->x, p->y + EYE_HEIGHT, p->z, sinf(kr) * cosf(kp), sinf(kp), -cosf(kr) * cosf(kp), w);
                }
                phys_hammer_strike(p, targets, now_ms, respawn_delay_ms);
                return;
            }
            if (w == WPN_MISSILE) {
                spawn_projectile(projectiles, p, WPN_STATS[w].dmg, 0, 1.0f, MISSILE_SPLASH_RADIUS, 0.0f, WPN_MISSILE);
            combat_text_note_damage(p, WPN_STATS[w].dmg, now_ms);
                combat_text_note_damage(p, WPN_STATS[w].dmg, now_ms);
                return;
            }

            float r = -p->yaw * 0.0174533f; float rp = p->pitch * 0.0174533f;
            float dx = sinf(r) * cosf(rp); float dy = sinf(rp); float dz = -cosf(r) * cosf(rp);
            float gun[3], wall = 1e9f; phys_gun_at(p, gun);
            float spr = magnum_spray ? MAGNUM_SPRAY_SPREAD : WPN_STATS[w].spr;
            if (p->cover.shot == 1 && !p->cover.outward) {      /* blind, an arm round the end of it: the holes go where the shots go */
                float wide = p->cover.wide; spr += wide * 0.25f;
                dx += phys_rand_f() * wide; dy += phys_rand_f() * wide * 0.6f; dz += phys_rand_f() * wide;
                float l = sqrtf(dx * dx + dy * dy + dz * dz); dx /= l; dy /= l; dz /= l;
            }
            if (g_phys_map_hitscan_hook) g_phys_map_hitscan_hook(p->scene_id, gun[0], gun[1], gun[2], dx, dy, dz, w);
            {   /* a wall stops a bullet. (Each pellet of a spread shot goes by the middle of it) */
                float d[3] = { dx * PHYS_SHOT_RANGE, dy * PHYS_SHOT_RANGE, dz * PHYS_SHOT_RANGE }, n[3], at;
                if (phys_solid_ray(gun, d, &at, n)) wall = at * PHYS_SHOT_RANGE;
            }
            if (spr > 0) {
                dx += phys_rand_f() * spr;
                dy += phys_rand_f() * spr;
                dz += phys_rand_f() * spr;
            }

            for(int i=0; i<MAX_CLIENTS; i++) {
                if (p == &targets[i]) continue;
                if (!targets[i].active || targets[i].state == STATE_DEAD) continue;
                if (targets[i].scene_id != p->scene_id) continue;
                if (phys_is_friendly(p, &targets[i])) continue;
                {   float tx = targets[i].x - gun[0], tz = targets[i].z - gun[2];      /* (as wide as a body is, it may stick out from behind one) */
                    if (targets[i].body_scale >= 0.0f && !targets[i].in_vehicle && sqrtf(tx * tx + tz * tz) > wall + PHYS_SHOT_SLACK) continue; }
                int hit_type = check_hit_location(gun[0], gun[1], gun[2], dx, dy, dz, &targets[i]);
                if (hit_type > 0) {
#if PHYS_COMBAT_LOG
                    printf("[HIT] dmg=%d target=%d\n", WPN_STATS[w].dmg, i);
#endif
                    int damage = WPN_STATS[w].dmg;
                    if (hit_type == 2 && targets[i].shield <= 0) { damage *= 3; p->hit_feedback = 20;
                    } else { p->hit_feedback = 10; }
                    if (g_phys_ward_hook) damage = g_phys_ward_hook(&targets[i], dx, dz, damage);
                    if (g_phys_weapon_hit_hook && damage > 0) damage = g_phys_weapon_hit_hook(p, &targets[i], w, damage, now_ms);
                    katana_apply_damage(p, &targets[i], damage, p->hit_feedback, now_ms, respawn_delay_ms);
                    combat_text_note_damage(p, damage, now_ms);
                    if (damage > 0) combat_text_note_damage(p, damage, now_ms);
                }
            }
        }
    }
}

void phys_store_history(ServerState *server, int client_id, unsigned int now) {
    if (client_id < 0 || client_id >= MAX_CLIENTS) return;
    int slot = (now / 16) % LAG_HISTORY; 
    server->history[client_id][slot].active = 1;
    server->history[client_id][slot].timestamp = now;
    server->history[client_id][slot].x = server->players[client_id].x;
    server->history[client_id][slot].y = server->players[client_id].y;
    server->history[client_id][slot].z = server->players[client_id].z;
}

int phys_resolve_rewind(ServerState *server, int client_id, unsigned int target_time, float *out_pos) {
    LagRecord *hist = server->history[client_id];
    for(int i=0; i<LAG_HISTORY; i++) {
        if (!hist[i].active) continue;
        if (hist[i].timestamp == target_time) { 
            out_pos[0] = hist[i].x; out_pos[1] = hist[i].y; out_pos[2] = hist[i].z;
            return 1;
        }
    }
    return 0;
}
#endif
