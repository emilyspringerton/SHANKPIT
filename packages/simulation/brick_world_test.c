/* brick_world_test.c -- headless end-to-end test of destructible brick through the REAL engine
 * paths: physics.h's update_weapons (hitscan hook), its custom-level slot arrays, trace_map, and the
 * brick_world.h glue (blast hook, match reset, network apply). No SDL, no window.
 *
 *   gcc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -Ipackages/common \
 *       -Ipackages/simulation -Ipackages/world packages/simulation/brick_world_test.c \
 *       packages/simulation/brick_mod.c packages/world/terrain.c -lm
 */
#include "../common/physics.h"
#include "brick_world.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

/* physics.h's phys_respawn calls into local_game.h's bot evolution; this test never respawns. */
PlayerState *get_best_bot(void) { return NULL; }
void evolve_bot(PlayerState *a, PlayerState *b) { (void)a; (void)b; }

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)

/* solid at a point, using the live collision slots (exactly what resolve_collision/trace_map see) */
static int solid_at(float x, float y, float z) {
    for (int i = 1; i < map_count; i++) {
        Box b = map_geo[i];
        if (fabsf(x - b.x) < b.w * 0.5f && fabsf(y - b.y) < b.h * 0.5f && fabsf(z - b.z) < b.d * 0.5f) return 1;
    }
    return 0;
}

static CustomLevelData g_lvl;

static void load_level(void) {
    memset(&g_lvl, 0, sizeof(g_lvl));
    snprintf(g_lvl.materials[0].name, LEVEL_BOXES_MAX_NAME, "brick");
    snprintf(g_lvl.materials[1].name, LEVEL_BOXES_MAX_NAME, "metal");
    g_lvl.material_count = 2;
    /* 0: a brick wall 60 x 20 x 6 (20 x 7 x 2 cells) centred (0,10,0)
       1: a brick floor slab 100 x 2 x 100 (slab-like -> NOT destructible)
       2: a metal pillar (not brick -> NOT destructible)
       3: a brick door box (excluded by the door list) */
    LevelBox *b = g_lvl.boxes;
    b[0] = (LevelBox){ 0, 10, 0, 60, 20, 6, 0.6f, 0.6f, 0.6f, 0.3f, 0 };
    b[1] = (LevelBox){ 0, -1, 0, 100, 2, 100, 0.6f, 0.6f, 0.6f, 0.3f, 0 };
    b[2] = (LevelBox){ 80, 10, 0, 6, 20, 6, 0.6f, 0.6f, 0.6f, 0.3f, 1 };
    b[3] = (LevelBox){ -80, 10, 0, 10, 20, 2, 0.6f, 0.6f, 0.6f, 0.3f, 0 };
    g_lvl.count = 4;
    g_lvl.door_count = 1;
    g_lvl.doors[0].box_index = 3;

    float x[4], y[4], z[4], w[4], h[4], d[4], r[4], g[4], bl[4]; int mi[4];
    for (int i = 0; i < 4; i++) {
        x[i] = b[i].x; y[i] = b[i].y; z[i] = b[i].z; w[i] = b[i].w; h[i] = b[i].h; d[i] = b[i].d;
        r[i] = g[i] = bl[i] = 0.6f; mi[i] = b[i].material_idx;
    }
    char names[2][CUSTOM_LEVEL_MATERIAL_NAME_LEN] = { "brick", "metal" };
    char shaders[2][CUSTOM_LEVEL_MATERIAL_NAME_LEN] = { "standard", "standard" };
    float spec[2] = { 0, 0 }, shin[2] = { 1, 1 }, fric[2] = { 0.3f, 0.3f };
    phys_set_custom_level_materials(names, shaders, spec, shin, fric, 2);
    phys_set_custom_level(x, y, z, w, h, d, r, g, bl, mi, 4, 0, 1);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    brick_world_init_from_level(&g_lvl);
}

static void fire(PlayerState *p, int weapon, int ticks) {
    PlayerState targets[MAX_CLIENTS];
    Projectile projectiles[MAX_PROJECTILES];
    memset(targets, 0, sizeof(targets));
    memset(projectiles, 0, sizeof(projectiles));
    p->current_weapon = weapon;
    for (int t = 0; t < ticks; t++) {
        p->ammo[weapon] = 99;
        update_weapons(p, targets, projectiles, 1, 0, 0, 0, (unsigned int)t * 16u, 3000u);
    }
}

/* brick_world.h installs the AI hooks; this test links no witness_ai.c, so stand-ins for its setters. */
void witness_ai_set_wall_hit_hook(WitnessWallHitFn fn) { (void)fn; }
void witness_ai_set_map_hook(WitnessMapFn fn) { (void)fn; }

/* ---- the structural layer (structure.h) through the real glue ----------------------------------
 * A destructible post carrying a brick deck (nothing else touches it). 3 x 20 x 3 m of wood can hold
 * 12.6 million kg of column load; the 18 x 6 x 18 brick deck weighs 3,693 tonnes over a 9 m^2
 * footprint, so PARENA's answer is that this post cannot carry it. Nothing is SHOT here at all --
 * the cell-level flood has nothing to work with, which is exactly why the piece layer exists. */
static void load_struct_level(int pillar_material, int big_deck) {
    memset(&g_lvl, 0, sizeof(g_lvl));
    snprintf(g_lvl.materials[0].name, LEVEL_BOXES_MAX_NAME, "brick");
    snprintf(g_lvl.materials[1].name, LEVEL_BOXES_MAX_NAME, "concrete");
    snprintf(g_lvl.materials[2].name, LEVEL_BOXES_MAX_NAME, "wood");
    g_lvl.material_count = 3;
    LevelBox *b = g_lvl.boxes;
    b[0] = (LevelBox){ 0, -1, 0, 100, 2, 100, 0.6f, 0.6f, 0.6f, 0.3f, 0 };      /* floor slab: the anchor */
    b[1] = (LevelBox){ 0, 10, 0, 3, 20, 3, 0.6f, 0.6f, 0.6f, 0.3f, pillar_material };  /* the post under it */
    /* the deck it carries: 6 x 2 x 6 = 72 cells normally, or 6 x 8 x 6 = 288 cells when `big_deck`
       -- more than one chunk, so it has to come down in pieces rather than not at all */
    b[2] = big_deck ? (LevelBox){ 0, 32, 0, 18, 24, 18, 0.7f, 0.5f, 0.4f, 0.3f, 0 }
                    : (LevelBox){ 0, 23, 0, 18, 6, 18, 0.7f, 0.5f, 0.4f, 0.3f, 0 };
    g_lvl.count = 3;

    float x[3], y[3], z[3], w[3], h[3], d[3], r[3], g[3], bl[3]; int mi[3];
    for (int i = 0; i < 3; i++) {
        x[i] = b[i].x; y[i] = b[i].y; z[i] = b[i].z; w[i] = b[i].w; h[i] = b[i].h; d[i] = b[i].d;
        r[i] = g[i] = bl[i] = 0.6f; mi[i] = b[i].material_idx;
    }
    char names[3][CUSTOM_LEVEL_MATERIAL_NAME_LEN] = { "brick", "concrete", "wood" };
    char shaders[3][CUSTOM_LEVEL_MATERIAL_NAME_LEN] = { "standard", "standard", "standard" };
    float spec[3] = { 0, 0, 0 }, shin[3] = { 1, 1, 1 }, fric[3] = { 0.3f, 0.3f, 0.3f };
    phys_set_custom_level_materials(names, shaders, spec, shin, fric, 3);
    phys_set_custom_level(x, y, z, w, h, d, r, g, bl, mi, 3, 0, 1);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    brick_world_init_from_level(&g_lvl);
    brick_world_set_authority(1);
}

static void structure_collapse_test(void) {
    /* a wood post: the rules say it cannot hold the deck, so the deck comes down with it -- on load,
       before the first frame, with no damage involved */
    load_struct_level(2, 0);
    CHECK(g_brick_active == 1);
    CHECK(g_brick.parent[1].kind == BF_KIND_WOOD && g_brick.parent[2].kind == BF_KIND_BRICK);
    CHECK(brick_world_structure_is_active() == 1);
    CHECK(g_brick_struct.node_count == 2 && g_brick_struct.joint_count == 1);
    CHECK(g_brick.parent[1].removed == 7);        /* the post: 1 x 7 x 1 cells, all of it */
    CHECK(g_brick.parent[2].removed == 72);       /* the deck: 6 x 2 x 6 cells, all of it */
    CHECK(!solid_at(0.0f, 10.0f, 0.0f));          /* neither is standing in the collision world */
    CHECK(!solid_at(0.0f, 23.0f, 0.0f));
    CHECK(g_brick.chunk_count == 2);              /* and both fell as rigid chunks, not as dust */

    /* the same deck on a concrete post holds: same geometry, different material, different verdict */
    load_struct_level(1, 0);
    CHECK(g_brick.parent[1].kind == BF_KIND_CONCRETE);
    CHECK(g_brick.parent[1].removed == 0 && g_brick.parent[2].removed == 0);
    CHECK(solid_at(0.0f, 10.0f, 0.0f) && solid_at(0.0f, 23.0f, 0.0f));
    CHECK(brick_world_structure_failed() == 0);
    CHECK(brick_world_structure_unsupported() == 0);

    /* a deck too big to be one body (288 cells): it must fall in pieces, not hang there because the
       chunk budget cannot hold it. 6 x 8 x 6 cells split along the 8-cell axis -> 2 slabs. */
    load_struct_level(2, 1);
    CHECK(g_brick.parent[1].removed == 7);
    CHECK(g_brick.parent[2].removed == 288);
    CHECK(g_brick.chunk_count == 3);                       /* the post, then the deck in two slabs */
    for (int i = 0; i < g_brick.chunk_count; i++) CHECK(g_brick.chunk[i].n <= BF_CHUNK_CELLS);
    CHECK(!solid_at(0.0f, 10.0f, 0.0f) && !solid_at(0.0f, 32.0f, 0.0f));

    /* a support shot down to a stub is a WEAKER support, not one that holds until its last cell goes:
       the graph's strength (and so its capacity) follows the cells that are left */
    load_struct_level(1, 0);
    int post_node = -1;
    for (int i = 0; i < g_brick_struct.node_count; i++) if (g_brick_struct.node[i].parent == 1) post_node = i;
    CHECK(post_node >= 0);
    brick_world_structure_sync();
    CHECK(g_brick_struct.node[post_node].strength == 1.0f);
    for (int iy = 1; iy < 7; iy++) bf_set_cell_hp(&g_brick, 1, bf_key(0, iy, 0), 0, 1);   /* leave the base */
    brick_world_structure_sync();
    CHECK(fabsf(g_brick_struct.node[post_node].strength - 1.0f / 7.0f) < 1e-4f);
    brick_world_flush(1);
    CHECK(!solid_at(0.0f, 23.0f, 0.0f));         /* the deck goes with the pier, whichever layer sees it */

    /* the wall-only level has no two touching pieces at all, so the layer stays off and costs nothing */
    load_level();
    CHECK(brick_world_structure_is_active() == 0);
}

/* A glass pane standing on a floor: knock a ring out of it and the disc left in the middle has lost every
   connection, so through the REAL glue it must become a rigid chunk body (mass = density x volume) that falls
   and tumbles instead of hanging in the air. */
static void glass_chunk_test(void) {
    memset(&g_lvl, 0, sizeof(g_lvl));
    snprintf(g_lvl.materials[0].name, LEVEL_BOXES_MAX_NAME, "brick");
    snprintf(g_lvl.materials[1].name, LEVEL_BOXES_MAX_NAME, "glass");
    g_lvl.material_count = 2;
    LevelBox *b = g_lvl.boxes;
    b[0] = (LevelBox){ 0, -1, 0, 100, 2, 100, 0.6f, 0.6f, 0.6f, 0.3f, 0 };        /* floor slab: the anchor */
    b[1] = (LevelBox){ 0, 7.5f, 0, 15, 15, 0.6f, 0.6f, 0.8f, 0.9f, 0.3f, 1 };    /* glass pane: 5 x 5 x 1 cells */
    g_lvl.count = 2;
    g_lvl.materials[1].density = 0.0f;                                            /* absent in the NOCK export -> engine default */
    float x[2], y[2], z[2], w[2], h[2], d[2], r[2], g[2], bl[2]; int mi[2];
    for (int i = 0; i < 2; i++) {
        x[i] = b[i].x; y[i] = b[i].y; z[i] = b[i].z; w[i] = b[i].w; h[i] = b[i].h; d[i] = b[i].d;
        r[i] = g[i] = bl[i] = 0.6f; mi[i] = b[i].material_idx;
    }
    char names[2][CUSTOM_LEVEL_MATERIAL_NAME_LEN] = { "brick", "glass" };
    char shaders[2][CUSTOM_LEVEL_MATERIAL_NAME_LEN] = { "standard", "glass" };
    float spec[2] = { 0, 0 }, shin[2] = { 1, 1 }, fric[2] = { 0.3f, 0.3f };
    phys_set_custom_level_materials(names, shaders, spec, shin, fric, 2);
    phys_set_custom_level(x, y, z, w, h, d, r, g, bl, mi, 2, 0, 1);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    brick_world_init_from_level(&g_lvl);
    brick_world_set_authority(1);
    CHECK(g_brick_active == 1 && g_brick.parent[1].active && g_brick.parent[1].kind == BF_KIND_GLASS);
    CHECK(solid_at(0.0f, 7.5f, 0.0f));

    /* the ring: the four cells around the centre one go through the real damage path (a bullet each) */
    brick_world_tick(5000u);
    const int ring[4][2] = { { 1, 2 }, { 3, 2 }, { 2, 1 }, { 2, 3 } };
    for (int i = 0; i < 4; i++) bf_set_cell_hp(&g_brick, 1, bf_key(ring[i][0], ring[i][1], 0), 0, 1);
    CHECK(brick_world_flush(1) == 1);
    CHECK(g_brick.chunk_count == 1 && g_brick.chunk[0].n == 1);
    CHECK(!solid_at(0.0f, 7.5f, 0.0f));                          /* the disc is out of the static collision at once */
    CHECK(bb_active_count(&g_brick_bodies) == 0);
    brick_world_tick(5016u);
    CHECK(g_brick.chunk_count == 0);
    int chunk_slot = -1;
    for (int i = 0; i < BB_MAX; i++) if (g_brick_bodies.slot[i].active && g_brick_bodies.slot[i].big) chunk_slot = i;
    CHECK(chunk_slot >= 0);
    if (chunk_slot >= 0) {
        CHECK(fabs(bb_slot_mass(&g_brick_bodies, chunk_slot) - 2500.0 * 3.0 * 3.0 * 0.6) < 1.0);
        CHECK(g_brick_bodies.slot[chunk_slot].kind == BF_KIND_GLASS);
        const GrbBody *gb = &g_brick_bodies.world.bodies[chunk_slot];
        double w0 = fabs(gb->omega[0]) + fabs(gb->omega[1]) + fabs(gb->omega[2]);
        CHECK(w0 > 0.01);                                        /* it spawns with a tumble, not a dead-straight drop */
        double y_start = gb->pos[1];
        for (int i = 0; i < 40; i++) brick_world_tick(5016u + 16u * (unsigned)(i + 1));
        CHECK(gb->pos[1] < y_start - 0.5);                       /* falling */
        for (int i = 0; i < 150; i++) brick_world_tick(5700u + 16u * (unsigned)i);
        CHECK(fabs(gb->pos[1] - 3.3) < 0.05);                   /* lies flat ON the pane's surviving bottom row (top y=3, half thickness 0.3): supported, not hovering */
        printf("glass chunk: %.0f kg, spawned spinning %.2f rad/s, fell from y=%.1f to rest at y=%.2f\n",
               bb_slot_mass(&g_brick_bodies, chunk_slot), w0, y_start, gb->pos[1]);
    }
}

/* A streamed refresh (BIG_O's city): the hole you shot is still in the wall, at the wall's new index, and a building that
 * the load rules would bring down stays up until somebody hits it. */
static void apply_level(const CustomLevelData *l) {
    static float x[8], y[8], z[8], w[8], h[8], d[8], c[8]; static int mi[8];
    for (int i = 0; i < l->count; i++) {
        const LevelBox *b = &l->boxes[i];
        x[i] = b->x; y[i] = b->y; z[i] = b->z; w[i] = b->w; h[i] = b->h; d[i] = b->d; c[i] = 0.6f; mi[i] = b->material_idx;
    }
    phys_set_custom_level(x, y, z, w, h, d, c, c, c, mi, l->count, 0, 1);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
    brick_world_init_from_level(l);
}
static void stream_test(void) {
    static CustomLevelData next;
    load_level();
    PlayerState p;
    memset(&p, 0, sizeof p);
    p.active = 1; p.scene_id = SCENE_CUSTOM_LEVEL; p.state = STATE_ALIVE;
    p.x = 1.5f; p.y = 10.0f - EYE_HEIGHT; p.z = -40.0f; p.yaw = 180.0f;
    for (int i = 0; i < 60 && solid_at(1.5f, 10.0f, -1.5f); i++) fire(&p, WPN_MAGNUM, 26);
    CHECK(!solid_at(1.5f, 10.0f, -1.5f));
    next = g_lvl;
    next.door_count = 0;
    next.boxes[0] = g_lvl.boxes[2]; next.boxes[2] = g_lvl.boxes[0];   /* the wall is now box 2 */
    brick_world_stream_begin(&g_lvl, &next);
    apply_level(&next);
    brick_world_stream_end();
    CHECK(next.brick_damage_count > 0);
    CHECK(!solid_at(1.5f, 10.0f, -1.5f));          /* the hole */
    CHECK(solid_at(-20.0f, 10.0f, -1.5f));         /* the rest of the wall */
    CHECK(solid_at(80.0f, 10.0f, 0.0f));

    load_struct_level(0, 0);                       /* a brick post: holds its deck */
    next = g_lvl;
    next.boxes[1].material_idx = 2;                /* the same post in wood cannot: as a LEVEL, it falls at load */
    apply_level(&next);
    CHECK(!solid_at(0.0f, 10.0f, 0.0f));
    apply_level(&g_lvl);                           /* (whole again) */
    CHECK(solid_at(0.0f, 10.0f, 0.0f) && g_brick.rec_count == 0);
    brick_world_stream_begin(&g_lvl, &next);
    apply_level(&next);
    brick_world_stream_end();
    CHECK(solid_at(0.0f, 10.0f, 0.0f) && solid_at(0.0f, 23.0f, 0.0f));   /* streamed in, it stands */
    brick_world_on_blast(SCENE_CUSTOM_LEVEL, 0.0f, 10.0f, -2.0f, 12.0f, 4000, WPN_AR);
    CHECK(!solid_at(0.0f, 10.0f, 0.0f));           /* the post is blown out... */
    CHECK(!solid_at(0.0f, 23.0f, 0.0f));           /* ...and the deck, on nothing now, comes down */
    printf("streaming: damage follows the wall, nothing collapses until it is hit\n");
}

int main(void) {
    load_level();
    CHECK(g_brick_active == 1);
    /* only the wall qualifies: slab, metal pillar and the door box are excluded */
    CHECK(g_brick.parent[0].active == 1);
    CHECK(g_brick.parent_count == 1 || !g_brick.parent[1].active);
    for (int i = 1; i < g_brick.parent_count; i++) CHECK(!g_brick.parent[i].active);
    CHECK(g_brick.parent[0].n[0] == 20 && g_brick.parent[0].n[2] == 2);

    PlayerState p;
    memset(&p, 0, sizeof(p));
    p.active = 1; p.scene_id = SCENE_CUSTOM_LEVEL; p.state = STATE_ALIVE;
    p.x = 1.5f; p.y = 10.0f - EYE_HEIGHT; p.z = -40.0f;   /* x = a cell-column centre, not a seam */
    p.yaw = 180.0f; p.pitch = 0.0f;                       /* aim +z, straight at the wall */

    float hx, hy, hz, nx, ny, nz;
    CHECK(solid_at(1.5f, 10.0f, -1.5f) && solid_at(1.5f, 10.0f, 1.5f));
    CHECK(trace_map(1.5f, 10, -40, 1.5f, 10, 40, &hx, &hy, &hz, &nx, &ny, &nz) == 1 && fabsf(hz + 3.0f) < 1e-3f);
    int slots_before = map_count;

    /* 1. a networked client never carves: authority off, shoot a lot, nothing changes */
    brick_world_set_authority(0);
    fire(&p, WPN_MAGNUM, 400);
    CHECK(g_brick.rec_count == 0 && map_count == slots_before && solid_at(1.5f, 10.0f, -1.5f));
    brick_world_set_authority(1);

    /* 2. a magnum hits the same spot until it is through the 6-thick (2-cell) wall.
          Per hit: 45 -> 22 after the 50% brick resistance; an 80 HP cell survives 3, dies on the 4th;
          two cells deep -> 8 hits (neighbours take falloff damage too and may fall earlier). */
    int shots = 0;
    for (int i = 0; i < 60 && (solid_at(1.5f, 10.0f, -1.5f) || solid_at(1.5f, 10.0f, 1.5f)); i++) { fire(&p, WPN_MAGNUM, 26); shots++; }
    CHECK(!solid_at(1.5f, 10.0f, -1.5f) && !solid_at(1.5f, 10.0f, 1.5f));   /* breached at the aim point */
    CHECK(shots >= 4 && shots <= 20);
    CHECK(g_brick.parent[0].removed >= 2);
    CHECK(map_count > slots_before - 1 && g_custom_level_hidden[1] == 1);   /* authored wall hidden, pieces added */
    /* the bullet now flies through the hole to the far side */
    int through = !trace_map(1.5f, 10, -40, 1.5f, 10, 40, &hx, &hy, &hz, &nx, &ny, &nz) || hz > 3.0f;
    CHECK(through);
    /* the rest of the wall is intact: a point well off to the side is still solid */
    CHECK(solid_at(25.5f, 10.0f, 0.5f) && solid_at(-25.5f, 5.0f, 1.0f));
    /* excluded boxes are untouched: floor slab, metal pillar, door box */
    CHECK(solid_at(0.5f, -1.0f, 30.5f) && solid_at(80.5f, 10.5f, 0.5f) && solid_at(-80.5f, 10.5f, 0.5f));
    CHECK(g_custom_level_hidden[2] == 0 && g_custom_level_hidden[3] == 0 && g_custom_level_hidden[4] == 0);
    /* geometric invariant on the live piece set: pieces + gone cells == the wall */
    {
        float vol = 0.0f;
        for (int i = 0; i < g_brick.piece_count; i++) vol += g_brick.piece[i].w * g_brick.piece[i].h * g_brick.piece[i].d;
        const BfParent *wp = &g_brick.parent[0];
        float cell = wp->cell[0] * wp->cell[1] * wp->cell[2];
        CHECK(fabsf(vol + (float)wp->removed * cell - 60.0f * 20.0f * 6.0f) < 60.0f * 20.0f * 6.0f * 1e-3f);
    }

    /* 2b. shot-out cells shed the cheap flakes (lobby side), not bodies: brick_world_tick queues nothing */
    {
        CHECK(g_brick.shard_count > 0);
        brick_world_tick(1000u);
        CHECK(g_brick.shard_count == 0);
        CHECK(bb_active_count(&g_brick_bodies) == 0);
    }

    /* 3. a missile blast on the face of an undamaged stretch: carves a crater, not a pinhole */
    int removed_before = g_brick.parent[0].removed;
    g_phys_blast_normal[0] = 0.0f; g_phys_blast_normal[1] = 0.0f; g_phys_blast_normal[2] = -1.0f;   /* struck the -z face */
    g_phys_map_blast_hook(SCENE_CUSTOM_LEVEL, 20.0f, 10.0f, -3.0f, MISSILE_SPLASH_RADIUS, 130, WPN_MISSILE);
    g_phys_blast_normal[2] = 0.0f;
    CHECK(g_brick.parent[0].removed >= removed_before + 6);
    CHECK(!solid_at(19.5f, 10.0f, -1.5f) && !solid_at(19.5f, 10.0f, 1.5f));   /* a rocket goes right through a 2-cell wall */
    /* blades do nothing to brick */
    int rec_now = g_brick.rec_count;
    fire(&p, WPN_KNIFE, 100); fire(&p, WPN_KATANA, 100);
    CHECK(g_brick.rec_count == rec_now);

    /* 3b. the hammer (#447): out of reach it does nothing; in reach a couple of swings open a 2-cell wall */
    {
        PlayerState h = p;
        h.x = -22.5f; h.z = -3.0f - (HAMMER_REACH + 6.0f);        /* too far: the wall face is 13.5 away */
        int rc = g_brick.rec_count;
        fire(&h, WPN_HAMMER, 43 * 4);
        CHECK(g_brick.rec_count == rc && solid_at(-22.5f, 10.0f, -1.5f));
        h.z = -3.0f - 3.0f;                                       /* 3 units from the face: in reach, and the second layer (6 away) too */
        int swings = 0;
        for (int i = 0; i < 12 && (solid_at(-22.5f, 10.0f, -1.5f) || solid_at(-22.5f, 10.0f, 1.5f)); i++) { fire(&h, WPN_HAMMER, 43); swings++; }
        CHECK(!solid_at(-22.5f, 10.0f, -1.5f) && !solid_at(-22.5f, 10.0f, 1.5f));
        CHECK(swings >= 2 && swings <= 6);                        /* masonry takes honest swings, not one tap */
        printf("hammer: opened the wall in %d swings\n", swings);
    }

    /* 4. network: what the server would send, applied to a freshly reset world, rebuilds the exact
          same geometry (the order and the repeats do not matter) */
    BfPiece snap[BF_MAX_PIECES]; int snap_n = g_brick.piece_count;
    memcpy(snap, g_brick.piece, sizeof(BfPiece) * (size_t)snap_n);
    int removed_total = g_brick.parent[0].removed;
    NetBrickEntry all[2048]; int na = 0;
    for (int round = 0; round < 80 && na + NET_BRICK_MAX_ENTRIES <= 2048; round++) {
        int n = brick_world_net_collect(all + na, NET_BRICK_MAX_ENTRIES, 1000u + (unsigned)round * 300u);
        na += n;
    }
    CHECK(na >= removed_total);
    brick_world_reset_match();                                   /* every wall whole again */
    CHECK(g_brick.rec_count == 0 && g_brick.piece_count == 0 && g_custom_level_hidden[1] == 0);
    CHECK(solid_at(1.5f, 10.0f, -1.5f) && map_count == slots_before);
    brick_world_set_authority(0);                                /* now act as a mirroring client */
    for (int i = na - 1; i >= 0; i -= NET_BRICK_MAX_ENTRIES) {   /* deliver in reverse chunks */
        NetBrickState pkt; memset(&pkt, 0, sizeof(pkt));
        pkt.hdr.type = PACKET_BRICK_STATE;
        int c = 0;
        for (int k = i; k > i - NET_BRICK_MAX_ENTRIES && k >= 0; k--) pkt.e[c++] = all[k];
        pkt.count = (unsigned char)c;
        brick_world_net_apply(&pkt, (int)(sizeof(NetHeader) + 4 + (size_t)c * sizeof(NetBrickEntry)));
    }
    CHECK(g_brick.parent[0].removed == removed_total);
    CHECK(g_brick.piece_count == snap_n && memcmp(g_brick.piece, snap, sizeof(BfPiece) * (size_t)snap_n) == 0);
    CHECK(!solid_at(1.5f, 10.0f, -1.5f) && !solid_at(19.5f, 10.0f, -1.5f));
    /* the mirror never rebroadcasts */
    CHECK(g_brick.net_count == 0);

    /* 5. hostile packets: short, over-count, bad parent, bad key, bad hp -- no crash, no change */
    {
        int serial = brick_world_commit_serial(); int rem = g_brick.parent[0].removed;
        NetBrickState bad; memset(&bad, 0, sizeof(bad));
        bad.count = 250;                                          /* claims far more than arrived */
        brick_world_net_apply(&bad, (int)sizeof(NetHeader) + 4);
        brick_world_net_apply(&bad, 3);
        brick_world_net_apply(&bad, 0);
        bad.count = 3;
        bad.e[0].parent = 77; bad.e[0].hp = 10;                    /* no such parent */
        bad.e[1].parent = 0; bad.e[1].key_lo = 0xFFFF; bad.e[1].key_hi = 0xFFFF; bad.e[1].hp = 10;
        bad.e[2].parent = 0; bad.e[2].key_lo = 1; bad.e[2].hp = 200;   /* hp above max */
        brick_world_net_apply(&bad, (int)(sizeof(NetHeader) + 4 + 3 * sizeof(NetBrickEntry)));
        CHECK(g_brick.parent[0].removed == rem);
        CHECK((int)brick_world_commit_serial() == serial);
    }

    /* 6. hooks are scene-gated: another scene's shots must never touch the level */
    brick_world_set_authority(1);
    brick_world_reset_match();
    int ra = g_brick.rec_count;
    g_phys_map_blast_hook(SCENE_STADIUM, 0.0f, 10.0f, -3.0f, 6.0f, 130, WPN_MISSILE);
    CHECK(g_brick.rec_count == ra);

    /* 7. reload a level: parents re-derived, no stale damage */
    g_phys_map_blast_hook(SCENE_CUSTOM_LEVEL, 0.0f, 10.0f, -3.0f, 6.0f, 130, WPN_MISSILE);
    CHECK(g_brick.rec_count > 0);
    load_level();
    CHECK(g_brick.rec_count == 0 && g_brick.piece_count == 0 && solid_at(1.5f, 10.0f, -1.5f));

    /* 8. persisted damage round trip (F1 snapshot / exit autosave): carve, export the records, build
          the upload body, parse it back the way the loader parses a registry export, reload the level
          with those records and require the SAME holes (and the same geometry) with zero re-shooting */
    {
        load_level();
        brick_world_set_authority(1);
        memset(&p, 0, sizeof(p));
        p.active = 1; p.scene_id = SCENE_CUSTOM_LEVEL; p.state = STATE_ALIVE;
        p.x = 1.5f; p.y = 10.0f - EYE_HEIGHT; p.z = -40.0f; p.yaw = 180.0f; p.pitch = 0.0f;
        for (int i = 0; i < 40 && (solid_at(1.5f, 10.0f, -1.5f) || solid_at(1.5f, 10.0f, 1.5f)); i++) fire(&p, WPN_MAGNUM, 26);
        g_phys_blast_normal[2] = -1.0f;
        g_phys_map_blast_hook(SCENE_CUSTOM_LEVEL, 20.0f, 10.0f, -3.0f, MISSILE_SPLASH_RADIUS, 130, WPN_MISSILE);
        g_phys_blast_normal[2] = 0.0f;
        CHECK(!solid_at(1.5f, 10.0f, -1.5f) && !solid_at(19.5f, 10.0f, 1.5f));
        int removed_a = g_brick.parent[0].removed, pieces_a = g_brick.piece_count;
        static LevelBrickCell cells[LEVEL_BOXES_MAX_BRICK_CELLS];
        int n = brick_world_export_damage(cells, LEVEL_BOXES_MAX_BRICK_CELLS);
        CHECK(n > 0 && n == g_brick.rec_count);

        char *body = level_boxes_build_snapshot_json(7, cells, n);
        CHECK(body != NULL && strstr(body, "\"source_level_id\":7") != NULL);
        char *doc = (char *)malloc(strlen(body) + 16);
        sprintf(doc, "{\"walls\":[],%s", body + 1);
        static CustomLevelData parsed;
        CHECK(level_boxes_parse_json(doc, &parsed) == 1);
        CHECK(parsed.brick_damage_count == n);
        int same = 1;
        for (int i = 0; i < n; i++)
            same &= (parsed.brick_damage[i].wall == cells[i].wall && parsed.brick_damage[i].key == cells[i].key && parsed.brick_damage[i].hp == cells[i].hp);
        CHECK(same);   /* includes 30-bit keys: strtoul, not float */
        free(doc); free(body);

        load_level();                          /* fresh, undamaged */
        CHECK(solid_at(1.5f, 10.0f, -1.5f) && g_brick.rec_count == 0);
        g_lvl.brick_damage_count = parsed.brick_damage_count;
        memcpy(g_lvl.brick_damage, parsed.brick_damage, sizeof(LevelBrickCell) * (size_t)n);
        brick_world_init_from_level(&g_lvl);   /* what the server / lobby do on a snapshot load */
        CHECK(!solid_at(1.5f, 10.0f, -1.5f) && !solid_at(1.5f, 10.0f, 1.5f) && !solid_at(19.5f, 10.0f, 1.5f));
        CHECK(g_brick.parent[0].removed == removed_a && g_brick.piece_count == pieces_a);
        CHECK(solid_at(25.5f, 10.0f, 0.5f));
        /* hostile damage records are ignored, not trusted: bad wall, inactive parent, out-of-grid key */
        load_level();   /* real loads call phys_set_custom_level first, which resets the committed slots */
        g_lvl.brick_damage_count = 3;
        g_lvl.brick_damage[0] = (LevelBrickCell){ 99, 1, 0 };
        g_lvl.brick_damage[1] = (LevelBrickCell){ 1, 1, 0 };
        g_lvl.brick_damage[2] = (LevelBrickCell){ 0, 0x3FFFFFFFu, 0 };
        brick_world_init_from_level(&g_lvl);
        CHECK(g_brick.rec_count == 0 && solid_at(1.5f, 10.0f, -1.5f));
        g_lvl.brick_damage_count = 0;
    }

    /* 9. zombie claws (witness_ai -> brick_world_ai_wall_hit): repeated claw hits on a brick face open a hole */
    {
        load_level();
        brick_world_set_authority(1);
        CHECK(solid_at(1.5f, 10.0f, -1.5f));
        int swings = 0;
        for (; swings < 200 && solid_at(1.5f, 10.0f, -1.5f); swings++)
            brick_world_ai_wall_hit(SCENE_CUSTOM_LEVEL, 1.5f, 10.0f, -2.0f, 0.0f, 0.0f, -1.0f, 28);
        CHECK(!solid_at(1.5f, 10.0f, -1.5f));
        CHECK(swings > 1 && swings < 200);
        printf("zombie claw: hole after %d swings\n", swings);
        /* a hit with no wall behind it is a harmless no-op */
        int rc = g_brick.rec_count;
        brick_world_ai_wall_hit(SCENE_CUSTOM_LEVEL, 500.0f, 10.0f, 500.0f, 0.0f, 0.0f, -1.0f, 28);
        CHECK(g_brick.rec_count == rc);
    }

    /* 10. the municipal district's materials (tools/build_municipal_district.py) carve like what they
       are. This is the check that keeps a courthouse from being installed as bedrock: an unrecognised
       material name resolves to -1 and brick_world_init_from_level treats it as a STATIC ANCHOR, so
       tile/plaster/marble/wood_{oak,pine,mahogany} silently becoming indestructible would look like a
       level that simply never takes damage. The three woods share BF_KIND_WOOD on purpose -- what makes
       them different weights is their own density, which the material table carries. */
    {
        CHECK(brick_world_kind_for_material("tile") == BF_KIND_BRICK);
        CHECK(brick_world_kind_for_material("marble") == BF_KIND_CONCRETE);
        CHECK(brick_world_kind_for_material("plaster") == BF_KIND_CONCRETE);
        CHECK(brick_world_kind_for_material("wood_oak") == BF_KIND_WOOD);
        CHECK(brick_world_kind_for_material("wood_pine") == BF_KIND_WOOD);
        CHECK(brick_world_kind_for_material("wood_mahogany") == BF_KIND_WOOD);
        /* unchanged, and deliberately so: a metal frame and a light fixture are still not carvable */
        CHECK(brick_world_kind_for_material("metal") == -1);
        CHECK(brick_world_kind_for_material("hps_light") == -1);
        CHECK(brick_world_kind_for_material("nonsense") == -1);
        printf("municipal materials: tile=brick marble=concrete plaster=concrete woods=wood\n");
    }

    structure_collapse_test();
    stream_test();
    glass_chunk_test();
    if (g_fail) { printf("brick_world_test: %d FAILED\n", g_fail); return 1; }
    printf("brick_world_test: all checks passed (magnum breach in %d bursts)\n", shots);
    return 0;
}
