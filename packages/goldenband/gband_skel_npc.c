// gband_skel_npc.c — see gband_skel_npc.h.
#include "gband_skel_npc.h"
#include "gband.h"
#include "gskel.h"
#include "gmesh.h"
#include "gseq.h"
#include "gpose.h"

#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int ready;
    GSkel skel;
    GMesh mesh;
    GSeqClip idle_clip, walk_clip;
    GSeq idle_seq, walk_seq;
    /* S470 -- both optional, see has_greet/has_dance. A kit that never loaded one keeps its own
       GSeqClip/GSeq zeroed and is never sampled -- gband_skel_npc_draw checks the flag first. */
    GSeqClip greet_clip, dance_clip;
    GSeq greet_seq, dance_seq;
    int has_greet, has_dance;
    /* The thirteen contract states, loaded only for an imported clipset. A built-in kit leaves these
       zeroed and keeps playing through the four-clip path above, so nothing about the fixed characters
       changes; an imported one gets the full state machine. */
    GSeqClip state_clips[GBAND_SKEL_NPC_STATE_COUNT];
    GSeq state_seqs[GBAND_SKEL_NPC_STATE_COUNT];
    int has_state[GBAND_SKEL_NPC_STATE_COUNT];
    int state_loaded_count;
    float *out_buf; /* owned, 6 floats per output vertex (pos+normal), sized to THIS kit's own mesh */
    uint32_t out_capacity_verts;
} GbandSkelNpcKit;

static GbandSkelNpcKit g_kits[GBAND_SKEL_NPC_MAX_KITS];
static int g_kit_count = 0;

static void init_single_clip_seq(GSeq *seq) {
    memset(seq, 0, sizeof(*seq));
    seq->steps[0].clip_index = 0;
    seq->steps[0].duration_seconds = -1.0f; /* the clip's own real duration */
    seq->step_count = 1;
    seq->blend_seconds = 0.0f; /* single, looping clip -- nothing to cross-fade into */
    seq->loop = 1;
}

/* load_kit_paths -- the real loader, with skeleton/mesh and clips allowed to live in different
 * directories. They are the same directory for every fixed kit (asset_dir == clip_dir); an imported
 * clip set keeps its clips under clipsets/<name>/ while the skin's .gskel/.gmesh stay in
 * assets/goldenband, which is exactly what the second public entry point below needs. */
static int load_kit_paths(const char *asset_dir, const char *mesh_name, const char *clip_dir,
                          const char *idle_clip_name, const char *walk_clip_name,
                          const char *greet_clip_name, const char *dance_clip_name) {
    if (!asset_dir || !clip_dir || !mesh_name) return -1;
    if (g_kit_count >= GBAND_SKEL_NPC_MAX_KITS) return -1;
    GbandSkelNpcKit *kit = &g_kits[g_kit_count];
    memset(kit, 0, sizeof(*kit));

    char path[512], gband_path[512], manifest_path[512];

    snprintf(path, sizeof(path), "%s/%s.gskel", asset_dir, mesh_name);
    if (!gskel_init(path, &kit->skel)) return -1;
    snprintf(path, sizeof(path), "%s/%s.gmesh", asset_dir, mesh_name);
    if (!gmesh_init(path, &kit->mesh)) return -1;

    snprintf(gband_path, sizeof(gband_path), "%s/%s.gband", clip_dir, idle_clip_name);
    snprintf(manifest_path, sizeof(manifest_path), "%s/%s.gband.json", clip_dir, idle_clip_name);
    if (!gseq_clip_load(gband_path, manifest_path, &kit->idle_clip)) { gmesh_free(&kit->mesh); return -1; }

    snprintf(gband_path, sizeof(gband_path), "%s/%s.gband", clip_dir, walk_clip_name);
    snprintf(manifest_path, sizeof(manifest_path), "%s/%s.gband.json", clip_dir, walk_clip_name);
    if (!gseq_clip_load(gband_path, manifest_path, &kit->walk_clip)) { gseq_clip_free(&kit->idle_clip); gmesh_free(&kit->mesh); return -1; }

    /* S470 -- both real, optional gestures. A NULL name means this character has no real clip
       for that gesture (checked directly against the live asset library, not silently assumed);
       a non-NULL name that fails to load is a real error, same as idle/walk above -- if the
       caller named a clip, it must actually be there. */
    if (greet_clip_name) {
        snprintf(gband_path, sizeof(gband_path), "%s/%s.gband", clip_dir, greet_clip_name);
        snprintf(manifest_path, sizeof(manifest_path), "%s/%s.gband.json", clip_dir, greet_clip_name);
        if (!gseq_clip_load(gband_path, manifest_path, &kit->greet_clip)) {
            gseq_clip_free(&kit->idle_clip); gseq_clip_free(&kit->walk_clip); gmesh_free(&kit->mesh); return -1;
        }
        kit->has_greet = 1;
    }
    if (dance_clip_name) {
        snprintf(gband_path, sizeof(gband_path), "%s/%s.gband", clip_dir, dance_clip_name);
        snprintf(manifest_path, sizeof(manifest_path), "%s/%s.gband.json", clip_dir, dance_clip_name);
        if (!gseq_clip_load(gband_path, manifest_path, &kit->dance_clip)) {
            if (kit->has_greet) gseq_clip_free(&kit->greet_clip);
            gseq_clip_free(&kit->idle_clip); gseq_clip_free(&kit->walk_clip); gmesh_free(&kit->mesh); return -1;
        }
        kit->has_dance = 1;
    }

    init_single_clip_seq(&kit->idle_seq);
    init_single_clip_seq(&kit->walk_seq);
    if (kit->has_greet) init_single_clip_seq(&kit->greet_seq);
    if (kit->has_dance) init_single_clip_seq(&kit->dance_seq);

    kit->out_capacity_verts = kit->mesh.index_count;
    kit->out_buf = (float *)malloc((size_t)kit->out_capacity_verts * 6 * sizeof(float));
    if (!kit->out_buf) {
        if (kit->has_greet) gseq_clip_free(&kit->greet_clip);
        if (kit->has_dance) gseq_clip_free(&kit->dance_clip);
        gseq_clip_free(&kit->idle_clip); gseq_clip_free(&kit->walk_clip); gmesh_free(&kit->mesh); return -1;
    }

    kit->ready = 1;
    return g_kit_count++;
}

/* The thirteen contract names, in anim_state.h's own ANIM_* order. Kept here rather than included from
 * packages/simulation because this package must not depend on the simulation layer; `make test-anim-states`
 * asserts these strings equal anim_state_clip_name()'s, so a rename on either side fails a test instead of
 * silently making a clip unreachable. */
static const char *const g_state_names[GBAND_SKEL_NPC_STATE_COUNT] = {
    "anim_idle", "anim_walk", "anim_run", "anim_crouch_idle", "anim_crouch_walk",
    "anim_jump_start", "anim_in_air", "anim_slide", "anim_weapon_fire", "anim_reload",
    "anim_melee_swing", "anim_ability", "anim_climb_loop"
};

const char *gband_skel_npc_state_name(int state) {
    if (state < 0 || state >= GBAND_SKEL_NPC_STATE_COUNT) return NULL;
    return g_state_names[state];
}

/* manifest_loops -- does this clip loop? Read from the bundle's own manifest, which the binder fills from
 * anim_rules.prn (postures loop, actions are one-shot). Data-driven on purpose: packages/goldenband must
 * not depend on packages/simulation, so the alternative would be copying the loop table into this file.
 * Absent key keeps the old behaviour (loop), which is what a pre-metadata bundle assumed. */
static int manifest_loops(const char *manifest_path) {
    FILE *f = fopen(manifest_path, "rb");
    if (!f) return 1;
    char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    const char *k = strstr(buf, "\"loop\"");
    if (!k) return 1;
    k = strchr(k, ':');
    if (!k) return 1;
    k++;
    while (*k == ' ' || *k == '\t') k++;
    return (*k == 't' || *k == '1') ? 1 : 0;
}

/* Loads as many of the thirteen as the bundle actually holds. A partial bundle is legal (the binder can
 * bind a subset): whatever loads is usable, whatever does not simply is not offered, and the draw path
 * falls back to idle. Returns how many loaded. */
static int load_state_clips(GbandSkelNpcKit *kit, const char *clip_dir) {
    char gb[512], mj[512];
    if (!kit || !clip_dir) return 0;
    for (int s = 0; s < GBAND_SKEL_NPC_STATE_COUNT; s++) {
        snprintf(gb, sizeof gb, "%s/%s.gband", clip_dir, g_state_names[s]);
        snprintf(mj, sizeof mj, "%s/%s.gband.json", clip_dir, g_state_names[s]);
        if (!gseq_clip_load(gb, mj, &kit->state_clips[s])) continue;
        init_single_clip_seq(&kit->state_seqs[s]);
        /* ...and the clip's own loop flag, because a fire/reload/swing that wraps back to frame 0 reads as
           a glitch instead of a finished action. gseq holds the final pose when loop is 0. */
        kit->state_seqs[s].loop = manifest_loops(mj);
        kit->has_state[s] = 1;
        kit->state_loaded_count++;
    }
    return kit->state_loaded_count;
}

int gband_skel_npc_load_kit(const char *asset_dir, const char *mesh_name,
                             const char *idle_clip_name, const char *walk_clip_name,
                             const char *greet_clip_name, const char *dance_clip_name) {
    return load_kit_paths(asset_dir, mesh_name, asset_dir,
                          idle_clip_name, walk_clip_name, greet_clip_name, dance_clip_name);
}

/* gband_skel_npc_load_clipset -- an imported, contract-named bundle as a real kit.
 *
 * The set directory holds anim_idle..anim_climb_loop plus skin.json, which names the .gskel/.gmesh
 * in the parent directory the clips were made against. That indirection is the whole point: a clip
 * is channel data and channels only mean something against one skeleton, so a bundle that does not
 * declare its mesh cannot be drawn and is refused rather than silently attached to a stranger's rig.
 *
 * Which four of the thirteen the current draw path samples: idle, walk, melee swing (greet) and
 * ability (dance). The other nine are loaded and loadable -- packages/simulation/anim_clipset.h is
 * the full-13 selector -- but gband_skel_npc_draw still drives GSeq, so this is "your skin, playing
 * its own idle/walk and two gestures", not yet "your skin playing all thirteen states".
 */
/* json_string_value -- pull one "key": "value" string out of a small JSON file. Same one-key,
 * one-shape scan the level readers use; not a general parser. */
static int json_string_value(const char *buf, const char *key, char *out, size_t out_sz) {
    if (!buf || !key || !out || out_sz < 2) return 0;
    char needle[64];
    snprintf(needle, sizeof needle, "\"%s\"", key);
    const char *p = strstr(buf, needle);
    if (!p) return 0;
    p = strchr(p, ':');
    if (!p) return 0;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '"') p++;
    size_t k = 0;
    while (*p && *p != '"' && k < out_sz - 1) out[k++] = *p++;
    out[k] = '\0';
    return k > 0;
}

int gband_skel_npc_load_clipset(const char *set_dir) {
    if (!set_dir) return -1;
    char skin_path[512];
    snprintf(skin_path, sizeof(skin_path), "%.*s/skin.json", (int)sizeof(skin_path) - 11, set_dir);
    FILE *f = fopen(skin_path, "rb");
    if (!f) {
        fprintf(stderr, "clipset %s: no skin.json -- refusing (a bundle must name its mesh)\n", set_dir);
        return -1;
    }
    char buf[2048];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';

    char mesh[64];
    if (!json_string_value(buf, "mesh", mesh, sizeof mesh)) {
        fprintf(stderr, "clipset %s: skin.json names no mesh -- refusing\n", set_dir);
        return -1;
    }

    /* The set sits at <assets_root>/clipsets/<name>/ -- ONE level deeper than the .gskel/.gmesh it was
       made against -- so the mesh directory is the set's grandparent (plus skin.json's own "assets"
       field, which says which directory there). Stripping only the set name (the old behaviour) left
       asset_dir pointing at ".../clipsets", where no .gskel exists, so every import failed at
       gskel_init with a bundle that looked perfectly complete on disk. */
    char assets[64] = "";
    json_string_value(buf, "assets", assets, sizeof assets);

    char root[512];
    snprintf(root, sizeof root, "%.*s", (int)sizeof root - 1, set_dir);
    char *slash = strrchr(root, '/');   /* .../clipsets/mike -> .../clipsets */
    if (!slash) return -1;
    *slash = '\0';
    char *slash2 = strrchr(root, '/');  /* .../clipsets      -> ... */
    if (slash2) *slash2 = '\0';

    /* Two levels up from the set IS the mesh directory (<assets_root>/<assets>): "assets/goldenband/
       clipsets/mike" -> "assets/goldenband". skin.json's "assets" names that same directory, so it is
       checked rather than appended (appending it produced "assets/goldenband/goldenband", which is how
       a complete-looking bundle failed to load). */
    char asset_dir[512];
    snprintf(asset_dir, sizeof asset_dir, "%.*s", (int)sizeof asset_dir - 1, root);
    if (assets[0]) {
        char expect[96];
        snprintf(expect, sizeof expect, "/%s", assets);
        size_t el = strlen(expect), al = strlen(asset_dir);
        if (al < el || strcmp(asset_dir + al - el, expect) != 0)
            fprintf(stderr, "clipset %s: skin.json says assets='%s' but the set sits in '%s' -- "
                            "using the set's own location\n", set_dir, assets, asset_dir);
    }

    int kit = load_kit_paths(asset_dir, mesh, set_dir,
                             "anim_idle", "anim_walk", "anim_melee_swing", "anim_ability");
    if (kit < 0) {
        fprintf(stderr, "clipset %s: %s/%s.gskel+.gmesh with idle/walk/melee/ability did not load\n",
                set_dir, asset_dir, mesh);
        return kit;
    }
    /* ...and then the rest of the thirteen, which is the whole point of an imported set: the four clips
       above are the minimum a body needs to be drawable, not the whole state machine. A bundle that
       binds fewer keeps working through the four-clip path. */
    {
        int n = load_state_clips(&g_kits[kit], set_dir);
        if (n > 0)
            fprintf(stderr, "clipset %s: kit %d, %d/%d states loaded\n",
                    set_dir, kit, n, GBAND_SKEL_NPC_STATE_COUNT);
    }
    return kit;
}

void gband_skel_npc_shutdown(void) {
    for (int i = 0; i < g_kit_count; i++) {
        GbandSkelNpcKit *kit = &g_kits[i];
        if (!kit->ready) continue;
        gseq_clip_free(&kit->idle_clip);
        gseq_clip_free(&kit->walk_clip);
        if (kit->has_greet) gseq_clip_free(&kit->greet_clip);
        if (kit->has_dance) gseq_clip_free(&kit->dance_clip);
        for (int s = 0; s < GBAND_SKEL_NPC_STATE_COUNT; s++)
            if (kit->has_state[s]) gseq_clip_free(&kit->state_clips[s]);
        gmesh_free(&kit->mesh);
        free(kit->out_buf);
        kit->out_buf = NULL;
        kit->ready = 0;
    }
    g_kit_count = 0;
}

int gband_skel_npc_kit_ready(int kit_index) {
    if (kit_index < 0 || kit_index >= g_kit_count) return 0;
    return g_kits[kit_index].ready;
}

#define MAX_NPC_SLOTS 256   /* player slots (MAX_CLIENTS, 70), then APOCALYPSE_CITY's bodies. At 32 a body in a higher slot was never drawn */
static GSeqPlayer g_idle_players[MAX_NPC_SLOTS];
static GSeqPlayer g_walk_players[MAX_NPC_SLOTS];
static GSeqPlayer g_greet_players[MAX_NPC_SLOTS]; /* S470 -- only sampled when kit->has_greet */
static GSeqPlayer g_dance_players[MAX_NPC_SLOTS]; /* S470 -- only sampled when kit->has_dance */
static int g_players_init[MAX_NPC_SLOTS];
static int g_slot_kit[MAX_NPC_SLOTS]; /* which kit_index this slot's own players were last bound to */
static float g_prev_x[MAX_NPC_SLOTS];
static float g_prev_z[MAX_NPC_SLOTS];
static int g_has_prev[MAX_NPC_SLOTS];
/* Same real epsilon gband_mesh_rig.c's own MOVE_EPSILON already uses -- kept in sync by hand
   (no shared header between the two siblings), matching how SHANKPIT_GRID_CELL_SIZE is already
   hand-kept in sync across a different real boundary elsewhere in this monorepo. */
#define GBAND_SKEL_NPC_MOVE_EPSILON 0.02f

static float g_npc_scale = 1.0f;
void gband_skel_npc_set_scale(float s) { g_npc_scale = (s > 0.01f) ? s : 1.0f; }

void gband_skel_npc_draw(int kit_index, int npc_slot, float npc_x, float npc_y, float npc_z, float facing_rad, float dt_ms,
                          int anim_override,
                          const Mat4 *vp,
                          void (*draw_skinned)(const float *verts6, int vert_count,
                                                const Mat4 *mvp, const Mat4 *model)) {
    if (kit_index < 0 || kit_index >= g_kit_count) return;
    GbandSkelNpcKit *kit = &g_kits[kit_index];
    if (!kit->ready) return;
    if (npc_slot < 0 || npc_slot >= MAX_NPC_SLOTS) return;

    /* Real, deliberate re-init on a kit change for this slot -- a respawned NPC assigned a
       different look (or, defensively, any stale slot reuse) must never sample its new kit's
       skeleton with an animation player still bound to the OLD kit's own clip data. Greet/dance
       players are only ever initialized (and later advanced/sampled) when this kit actually has
       a real clip loaded for that slot -- an uninitialized GSeqPlayer over a zeroed GSeqClip is
       never touched. */
    if (!g_players_init[npc_slot] || g_slot_kit[npc_slot] != kit_index) {
        gseq_player_init(&g_idle_players[npc_slot], &kit->idle_seq, &kit->idle_clip);
        gseq_player_init(&g_walk_players[npc_slot], &kit->walk_seq, &kit->walk_clip);
        if (kit->has_greet) gseq_player_init(&g_greet_players[npc_slot], &kit->greet_seq, &kit->greet_clip);
        if (kit->has_dance) gseq_player_init(&g_dance_players[npc_slot], &kit->dance_seq, &kit->dance_clip);
        g_players_init[npc_slot] = 1;
        g_slot_kit[npc_slot] = kit_index;
        g_has_prev[npc_slot] = 0; /* real fresh start -- a position delta across a kit swap isn't a real "walked" signal */
    }

    int walking = 0;
    if (g_has_prev[npc_slot]) {
        float mdx = npc_x - g_prev_x[npc_slot];
        float mdz = npc_z - g_prev_z[npc_slot];
        walking = (mdx * mdx + mdz * mdz) > (GBAND_SKEL_NPC_MOVE_EPSILON * GBAND_SKEL_NPC_MOVE_EPSILON);
    }
    g_prev_x[npc_slot] = npc_x;
    g_prev_z[npc_slot] = npc_z;
    g_has_prev[npc_slot] = 1;

    /* Every real track this kit has always advances, even ones not currently sampled, so
       switching back never causes a visible time-jump (same real reason this file's own header
       comment already names for idle/walk). */
    gseq_player_advance(&g_idle_players[npc_slot], dt_ms / 1000.0f);
    gseq_player_advance(&g_walk_players[npc_slot], dt_ms / 1000.0f);
    if (kit->has_greet) gseq_player_advance(&g_greet_players[npc_slot], dt_ms / 1000.0f);
    if (kit->has_dance) gseq_player_advance(&g_dance_players[npc_slot], dt_ms / 1000.0f);

    /* S470 -- anim_override forces a specific gesture regardless of movement, falling back to
       idle if this particular kit has no real clip loaded for the requested gesture (e.g. the
       founder's own mannequin has a real Dance_Loop but no real greet clip today) rather than
       drawing nothing or silently sampling an uninitialized player. */
    GSeqPlayer *active;
    if (anim_override == GBAND_SKEL_NPC_ANIM_GREET && kit->has_greet) active = &g_greet_players[npc_slot];
    else if (anim_override == GBAND_SKEL_NPC_ANIM_DANCE && kit->has_dance) active = &g_dance_players[npc_slot];
    else if (anim_override != GBAND_SKEL_NPC_ANIM_AUTO) active = &g_idle_players[npc_slot];
    else active = walking ? &g_walk_players[npc_slot] : &g_idle_players[npc_slot];

    float pose_rot[GSKEL_MAX_JOINTS * 4];
    float pose_trans[GSKEL_MAX_JOINTS * 3];
    gseq_player_sample_pose(active, &kit->skel, pose_rot, pose_trans);

    float skin[GSKEL_MAX_JOINTS][16];
    gpose_compute_skin_matrices(&kit->skel, pose_rot, pose_trans, skin);

    /* Bake the NPC's own world transform (position + facing) into every joint's skin matrix,
       the same "vertices already come out world-space" contract gband_mesh_rig_draw's own
       comment documents -- mvp collapses to just vp for the draw call below. */
    Mat4 npc_world_t = mat4_translate(npc_x, npc_y, npc_z);
    Mat4 npc_rot = mat4_rotate_y(facing_rad);
    Mat4 npc_world = mat4_multiply(&npc_world_t, &npc_rot);
    if (g_npc_scale != 1.0f) {
        Mat4 sc = mat4_scale(g_npc_scale, g_npc_scale, g_npc_scale);
        npc_world = mat4_multiply(&npc_world, &sc);
    }
    for (uint32_t j = 0; j < kit->skel.joint_count; j++) {
        Mat4 sj;
        memcpy(sj.m, skin[j], sizeof(sj.m));
        Mat4 baked = mat4_multiply(&npc_world, &sj);
        memcpy(skin[j], baked.m, sizeof(baked.m));
    }

    uint32_t vert_count = gpose_skin_mesh(&kit->mesh, skin, kit->out_buf);
    if (vert_count > kit->out_capacity_verts) vert_count = kit->out_capacity_verts; /* defensive */

    Mat4 identity = mat4_identity();
    Mat4 mvp = mat4_multiply(vp, &identity);
    draw_skinned(kit->out_buf, (int)vert_count, &mvp, &identity);
}

/* ---- the thirteen-state draw path ------------------------------------------------------------- */
/* One player per NPC slot, re-initialized when the STATE changes (a loop rewinds to its own start, which
 * is what the selector in anim_clipset.h does too) or when this slot is drawn with another kit. */
static GSeqPlayer g_state_players[MAX_NPC_SLOTS];
static int g_state_player_state[MAX_NPC_SLOTS];
static int g_state_player_kit[MAX_NPC_SLOTS];
static int g_state_player_init[MAX_NPC_SLOTS];

int gband_skel_npc_state_loaded(int kit_index, int state) {
    if (kit_index < 0 || kit_index >= g_kit_count) return 0;
    if (!g_kits[kit_index].ready) return 0;
    if (state < 0 || state >= GBAND_SKEL_NPC_STATE_COUNT) return 0;
    return g_kits[kit_index].has_state[state];
}

int gband_skel_npc_resolve_state(int kit_index, int want) {
    if (kit_index < 0 || kit_index >= g_kit_count || !g_kits[kit_index].ready) return -1;
    GbandSkelNpcKit *kit = &g_kits[kit_index];
    if (kit->state_loaded_count <= 0) return -1;
    if (want >= 0 && want < GBAND_SKEL_NPC_STATE_COUNT && kit->has_state[want]) return want;
    if (kit->has_state[0]) return 0;
    for (int s = 0; s < GBAND_SKEL_NPC_STATE_COUNT; s++)
        if (kit->has_state[s]) return s;
    return -1;
}

void gband_skel_npc_draw_state(int kit_index, int npc_slot, float npc_x, float npc_y, float npc_z,
                               float facing_rad, float dt_ms, int state,
                               const Mat4 *vp,
                               void (*draw_skinned)(const float *verts6, int vert_count,
                                                    const Mat4 *mvp, const Mat4 *model)) {
    if (kit_index < 0 || kit_index >= g_kit_count) return;
    if (npc_slot < 0 || npc_slot >= MAX_NPC_SLOTS) return;
    GbandSkelNpcKit *kit = &g_kits[kit_index];
    if (!kit->ready) return;
    int resolved = gband_skel_npc_resolve_state(kit_index, state);
    if (resolved < 0) return;   /* no state clips at all: the caller should have used gband_skel_npc_draw */

    if (!g_state_player_init[npc_slot] || g_state_player_kit[npc_slot] != kit_index ||
        g_state_player_state[npc_slot] != resolved) {
        gseq_player_init(&g_state_players[npc_slot], &kit->state_seqs[resolved], &kit->state_clips[resolved]);
        g_state_player_init[npc_slot] = 1;
        g_state_player_kit[npc_slot] = kit_index;
        g_state_player_state[npc_slot] = resolved;
    }
    gseq_player_advance(&g_state_players[npc_slot], dt_ms / 1000.0f);

    float pose_rot[GSKEL_MAX_JOINTS * 4];
    float pose_trans[GSKEL_MAX_JOINTS * 3];
    gseq_player_sample_pose(&g_state_players[npc_slot], &kit->skel, pose_rot, pose_trans);

    float skin[GSKEL_MAX_JOINTS][16];
    gpose_compute_skin_matrices(&kit->skel, pose_rot, pose_trans, skin);

    Mat4 npc_world_t = mat4_translate(npc_x, npc_y, npc_z);
    Mat4 npc_rot = mat4_rotate_y(facing_rad);
    Mat4 npc_world = mat4_multiply(&npc_world_t, &npc_rot);
    if (g_npc_scale != 1.0f) {
        Mat4 sc = mat4_scale(g_npc_scale, g_npc_scale, g_npc_scale);
        npc_world = mat4_multiply(&npc_world, &sc);
    }
    for (uint32_t j = 0; j < kit->skel.joint_count; j++) {
        Mat4 sj;
        memcpy(sj.m, skin[j], sizeof(sj.m));
        Mat4 baked = mat4_multiply(&npc_world, &sj);
        memcpy(skin[j], baked.m, sizeof(baked.m));
    }

    uint32_t vert_count = gpose_skin_mesh(&kit->mesh, skin, kit->out_buf);
    if (vert_count > kit->out_capacity_verts) vert_count = kit->out_capacity_verts;
    Mat4 identity = mat4_identity();
    Mat4 mvp = mat4_multiply(vp, &identity);
    draw_skinned(kit->out_buf, (int)vert_count, &mvp, &identity);
}

const GSkel *gband_skel_npc_kit_skel(int kit_index) {
    if (kit_index < 0 || kit_index >= g_kit_count || !g_kits[kit_index].ready) return NULL;
    return &g_kits[kit_index].skel;
}

void gband_skel_npc_draw_skin(int kit_index, const float (*skin)[16], const Mat4 *vp,
                              void (*draw_skinned)(const float *verts6, int vert_count,
                                                   const Mat4 *mvp, const Mat4 *model)) {
    if (kit_index < 0 || kit_index >= g_kit_count || !skin) return;
    GbandSkelNpcKit *kit = &g_kits[kit_index];
    if (!kit->ready) return;
    uint32_t vert_count = gpose_skin_mesh(&kit->mesh, skin, kit->out_buf);
    if (vert_count > kit->out_capacity_verts) vert_count = kit->out_capacity_verts;
    Mat4 identity = mat4_identity();
    Mat4 mvp = mat4_multiply(vp, &identity);
    draw_skinned(kit->out_buf, (int)vert_count, &mvp, &identity);
}
