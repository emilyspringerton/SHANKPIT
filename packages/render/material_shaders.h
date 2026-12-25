#ifndef MATERIAL_SHADERS_H
#define MATERIAL_SHADERS_H

// material_shaders.h -- SHANKPIT's real, native, compiled-in material shader registry (S459-16,
// founder real-time: "im sure somehow this is going to need to play with shaders too so build
// that in from day 1 ... we are trying to actually make this look like a real game" / "build the
// shaders in to the native and then refer to the shaders from NOCK directly? a shader registry
// too but for now it will just be like the ffi names or whatever not the real shader code" /
// "vs0 are any correct real shaders" / "build it in we dont have endless iterations").
//
// The real, load-bearing split this header exists to enforce: IDUNA/NOCK's own shankpit_materials
// table stores a material's own ShaderName (a plain string, e.g. "standard") -- NEVER GLSL
// source. This header is the one real place that name resolves to actual shader code. Adding a
// new named shader (VS1's own real, deferred "flourescent light" emissive material, founder:
// "if we could make a material and quickly turn it into a flourescent light that would be
// amazing... think of that as vs1") means adding a new SHADER_* constant + program here, and a
// matching new row in IDUNA's own real shader-name validation (internal/shankpit/
// material_store.go's own validShaderNames) -- NOT a schema change, NOT a NOCK code-editor field.
//
// SHADER_STANDARD (VS0, this pass's own real, complete, working shader): a real Blinn-Phong
// specular-highlight pass, additively blended on TOP of each box's own existing per-vertex CPU-
// computed lighting (apps/lobby's own retro_eval_brush_lighting_rgb pipeline, completely
// untouched) rather than replacing it -- same real "additive overlay, not a full lighting
// rewrite" technique weapon 7's own draw_flashlight_beam already proved safe and cheap. A
// material with near-zero specular (brick/concrete/wood) costs nothing extra: draw_material_
// specular_box's own caller skips the draw call entirely below MATERIAL_SPECULAR_DRAW_THRESHOLD.
//
// Same real gl_shader.c/DynamicVBO foundation gband_draw_skinned (S144-02) and weapon 7's own
// draw_flashlight_beam (S459-14) already proved -- genuinely reused, not reinvented a third time.

#include "gl_shader.h"
#include "reflection.h"   /* lightweight sphere-map reflection for metal / glass / mirror */

/* Reflection material constants, declared here because the specular pass below uses them and their
 * own definitions live with the rest of the reflection material further down this file (one
 * self-contained block per named shader, this file's established pattern). */
#define MATERIAL_REFLECT_MIRROR 0
#define MATERIAL_REFLECT_METAL  1
#define MATERIAL_REFLECT_GLASS  2
int mat_reflection_strength_permille(int kind);
static inline int draw_material_reflection_box(float x, float y, float z, float w, float h, float d, int kind);
#include "sky_weather.h" /* SKYW_GLSL_FOG: highlights fade into weather fog with the surface under them */
#include <math.h>
#include <string.h>

#define SHADER_STANDARD "standard"
#define MATERIAL_SPECULAR_DRAW_THRESHOLD 0.12f /* below this, the highlight is visually
    negligible -- brick(0.04)/concrete(0.03)/wood(0.06) all skip the draw call entirely;
    metal(0.85) always draws */

static GLuint g_material_shader_program = 0;
static DynamicVBO g_material_shader_vbo;
static int g_material_shader_ready = 0;

static const char *g_material_shader_vs_src =
    "#version 120\n"
    "attribute vec3 a_pos;\n"
    "attribute vec3 a_normal;\n"
    "uniform mat4 u_mvp;\n"
    "varying vec3 v_normal;\n"
    "varying vec3 v_world_pos;\n"
    "void main() {\n"
    "    v_normal = a_normal;\n"
    "    v_world_pos = a_pos;\n"
    "    gl_Position = u_mvp * vec4(a_pos, 1.0);\n"
    "}\n";

// Real Blinn-Phong specular term ONLY (no ambient/diffuse -- those are already baked into the
// box's own real, existing CPU-lit color this pass draws additively on top of). u_light_dir
// points FROM the surface TOWARD the light (already normalized by the caller, taken from
// RetroLightingState's own real sun_dir/moon_dir depending on day/night -- the exact same
// dominant light direction every other box already shades against, so the highlight lands on the
// correct side of a box, not an arbitrary fixed direction).
static const char *g_material_shader_fs_src =
    "#version 120\n"
    "uniform vec3 u_light_dir;\n"
    "uniform vec3 u_cam_pos;\n"
    "uniform float u_specular;\n"
    "uniform float u_shininess;\n"
    "varying vec3 v_normal;\n"
    "varying vec3 v_world_pos;\n"
    SKYW_GLSL_FOG
    "void main() {\n"
    "    vec3 n = normalize(v_normal);\n"
    "    vec3 v = normalize(u_cam_pos - v_world_pos);\n"
    "    vec3 l = normalize(u_light_dir);\n"
    "    vec3 h = normalize(l + v);\n"
    "    float spec = pow(max(dot(n, h), 0.0), u_shininess) * u_specular;\n"
    "    gl_FragColor = vec4(1.0, 0.97, 0.9, spec * skyw_fog());\n"
    "}\n";

static inline void material_shader_init(void) {
    if (!gl_shader_load_extensions()) {
        SDL_Log("material_shaders: GL extension loading failed -- specular pass disabled");
        return;
    }
    GLuint vs = gl_compile_shader(GL_VERTEX_SHADER, g_material_shader_vs_src);
    GLuint fs = gl_compile_shader(GL_FRAGMENT_SHADER, g_material_shader_fs_src);
    g_material_shader_program = gl_link_program(vs, fs);
    if (!g_material_shader_program) {
        SDL_Log("material_shaders: shader link failed -- specular pass disabled");
        return;
    }
    if (!gl_dynamic_vbo_init(&g_material_shader_vbo, 48)) { /* one box = 6 faces * 6 verts (2 tris) = 36 */
        SDL_Log("material_shaders: dynamic VBO init failed -- specular pass disabled");
        return;
    }
    g_material_shader_ready = 1;
    SDL_Log("material_shaders: SHADER_STANDARD (Blinn-Phong specular) ready");
}

// draw_material_specular_box draws one box's own real specular highlight, additively, on top of
// whatever's already been rendered there this frame (the caller draws the base lit+textured box
// FIRST, then this). x/y/z/w/h/d match physics.h's own real Box convention (center + full
// extents). mvp is camera-only (model is identity, the 36 verts below are already world-space --
// same "bake the transform into the verts" contract draw_flashlight_beam established).
static inline void draw_material_specular_box(float x, float y, float z, float w, float h, float d,
                                                float specular, float shininess,
                                                const float *mvp16, const float *light_dir,
                                                const float *cam_pos) {
    if (!g_material_shader_ready) return;
    if (specular < MATERIAL_SPECULAR_DRAW_THRESHOLD) return;

    float hw = w * 0.5f, hh = h * 0.5f, hd = d * 0.5f;
    // 6 faces, 2 triangles each, real per-face outward normals -- CCW winding matching every
    // other box-drawing call site's own existing GL_QUADS winding in this file (top/bottom/front/
    // back/left/right, same face order as draw_map's own textured box for easy visual comparison).
    float verts[36 * 6];
    int vi = 0;
#define V(px, py, pz, nx, ny, nz) \
    verts[vi++] = x + (px); verts[vi++] = y + (py); verts[vi++] = z + (pz); \
    verts[vi++] = (nx); verts[vi++] = (ny); verts[vi++] = (nz);
    /* top (+y) */
    V(-hw, hh, hd, 0, 1, 0) V(hw, hh, hd, 0, 1, 0) V(hw, hh, -hd, 0, 1, 0)
    V(-hw, hh, hd, 0, 1, 0) V(hw, hh, -hd, 0, 1, 0) V(-hw, hh, -hd, 0, 1, 0)
    /* bottom (-y) */
    V(-hw, -hh, -hd, 0, -1, 0) V(hw, -hh, -hd, 0, -1, 0) V(hw, -hh, hd, 0, -1, 0)
    V(-hw, -hh, -hd, 0, -1, 0) V(hw, -hh, hd, 0, -1, 0) V(-hw, -hh, hd, 0, -1, 0)
    /* front (+z) */
    V(-hw, -hh, hd, 0, 0, 1) V(hw, -hh, hd, 0, 0, 1) V(hw, hh, hd, 0, 0, 1)
    V(-hw, -hh, hd, 0, 0, 1) V(hw, hh, hd, 0, 0, 1) V(-hw, hh, hd, 0, 0, 1)
    /* back (-z) */
    V(hw, -hh, -hd, 0, 0, -1) V(-hw, -hh, -hd, 0, 0, -1) V(-hw, hh, -hd, 0, 0, -1)
    V(hw, -hh, -hd, 0, 0, -1) V(-hw, hh, -hd, 0, 0, -1) V(hw, hh, -hd, 0, 0, -1)
    /* left (-x) */
    V(-hw, -hh, -hd, -1, 0, 0) V(-hw, -hh, hd, -1, 0, 0) V(-hw, hh, hd, -1, 0, 0)
    V(-hw, -hh, -hd, -1, 0, 0) V(-hw, hh, hd, -1, 0, 0) V(-hw, hh, -hd, -1, 0, 0)
    /* right (+x) */
    V(hw, -hh, hd, 1, 0, 0) V(hw, -hh, -hd, 1, 0, 0) V(hw, hh, -hd, 1, 0, 0)
    V(hw, -hh, hd, 1, 0, 0) V(hw, hh, -hd, 1, 0, 0) V(hw, hh, hd, 1, 0, 0)
#undef V

    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    gl_use_program(g_material_shader_program);
    gl_uniform_matrix4fv(gl_get_uniform_location(g_material_shader_program, "u_mvp"), mvp16);
    gl_uniform3fv(gl_get_uniform_location(g_material_shader_program, "u_light_dir"), light_dir);
    gl_uniform3fv(gl_get_uniform_location(g_material_shader_program, "u_cam_pos"), cam_pos);
    gl_uniform1f(gl_get_uniform_location(g_material_shader_program, "u_specular"), specular);
    gl_uniform1f(gl_get_uniform_location(g_material_shader_program, "u_shininess"), shininess);
    gl_dynamic_vbo_draw(&g_material_shader_vbo, verts, 36, GL_TRIANGLES);
    gl_use_program(0);
    /* Metal is the material this pass's own threshold already identifies (specular 0.85 against
     * brick's 0.04), so a strongly specular surface gets the environment reflection too. Everything
     * below the threshold returned above and never reaches this line. */
    if (specular >= 0.6f)
        draw_material_reflection_box(x, y, z, w, h, d, MATERIAL_REFLECT_METAL);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
}

// SHADER_IPS_LIGHT (founder real-time, 2026-09-14: "can we design a material for an IPS light its
// going to need a special shader build it in") -- a real, unlit EMISSIVE pass, genuinely
// different from SHADER_STANDARD's additive-highlight-on-top-of-lit-color treatment: a light
// fixture shouldn't itself go dark on its unlit side the way an ordinary wall correctly does.
// draw_map's own material pass (apps/lobby/src/main.c) forces this box's base per-face lit_r/g/b
// to full bright BEFORE texturing for ips_light boxes (skipping the normal day/night darkening
// entirely), and this pass then adds a real, soft, view-independent glow on top -- a cool white-
// blue tone matching a real IPS display panel's own backlight color, with a gentle center-hotspot
// falloff (fresnel-ish, brighter face-on than at grazing angles, same real "v of view dir vs
// normal" idea the specular pass above already uses for its own highlight) so a flat panel reads
// as glowing, not just flat-painted.
#define SHADER_IPS_LIGHT "ips_light"

static GLuint g_ips_light_shader_program = 0;
static DynamicVBO g_ips_light_shader_vbo;
static int g_ips_light_shader_ready = 0;

static const char *g_ips_light_fs_src =
    "#version 120\n"
    "uniform vec3 u_cam_pos;\n"
    "uniform vec3 u_glow_color;\n"
    "uniform float u_intensity;\n"
    "varying vec3 v_normal;\n"
    "varying vec3 v_world_pos;\n"
    "void main() {\n"
    "    vec3 n = normalize(v_normal);\n"
    "    vec3 v = normalize(u_cam_pos - v_world_pos);\n"
    "    float facing = max(dot(n, v), 0.0);\n"
    "    float glow = mix(0.55, 1.0, facing);\n"
    "    gl_FragColor = vec4(u_glow_color * u_intensity * glow, 1.0);\n"
    "}\n";

static inline void ips_light_shader_init(void) {
    if (!gl_shader_load_extensions()) {
        SDL_Log("material_shaders: GL extension loading failed -- ips_light pass disabled");
        return;
    }
    GLuint vs = gl_compile_shader(GL_VERTEX_SHADER, g_material_shader_vs_src);
    GLuint fs = gl_compile_shader(GL_FRAGMENT_SHADER, g_ips_light_fs_src);
    g_ips_light_shader_program = gl_link_program(vs, fs);
    if (!g_ips_light_shader_program) {
        SDL_Log("material_shaders: ips_light shader link failed -- pass disabled");
        return;
    }
    if (!gl_dynamic_vbo_init(&g_ips_light_shader_vbo, 48)) {
        SDL_Log("material_shaders: ips_light VBO init failed -- pass disabled");
        return;
    }
    g_ips_light_shader_ready = 1;
    SDL_Log("material_shaders: SHADER_IPS_LIGHT (emissive panel) ready");
}

// draw_material_emissive_box -- same real 36-vert box-with-outward-normals shape
// draw_material_specular_box already builds (kept as a literal, separate copy rather than a
// shared helper -- the two functions' own uniform sets genuinely differ, and this whole file's
// own established pattern is one self-contained function per named shader, not a shared/branching
// one). mvp is camera-only, same "bake the transform into the verts" contract as every other real
// box-drawing call site in this codebase.
static inline void draw_material_emissive_box(float x, float y, float z, float w, float h, float d,
                                                const float *mvp16, const float *cam_pos) {
    if (!g_ips_light_shader_ready) return;

    float hw = w * 0.5f, hh = h * 0.5f, hd = d * 0.5f;
    float verts[36 * 6];
    int vi = 0;
#define V(px, py, pz, nx, ny, nz) \
    verts[vi++] = x + (px); verts[vi++] = y + (py); verts[vi++] = z + (pz); \
    verts[vi++] = (nx); verts[vi++] = (ny); verts[vi++] = (nz);
    V(-hw, hh, hd, 0, 1, 0) V(hw, hh, hd, 0, 1, 0) V(hw, hh, -hd, 0, 1, 0)
    V(-hw, hh, hd, 0, 1, 0) V(hw, hh, -hd, 0, 1, 0) V(-hw, hh, -hd, 0, 1, 0)
    V(-hw, -hh, -hd, 0, -1, 0) V(hw, -hh, -hd, 0, -1, 0) V(hw, -hh, hd, 0, -1, 0)
    V(-hw, -hh, -hd, 0, -1, 0) V(hw, -hh, hd, 0, -1, 0) V(-hw, -hh, hd, 0, -1, 0)
    V(-hw, -hh, hd, 0, 0, 1) V(hw, -hh, hd, 0, 0, 1) V(hw, hh, hd, 0, 0, 1)
    V(-hw, -hh, hd, 0, 0, 1) V(hw, hh, hd, 0, 0, 1) V(-hw, hh, hd, 0, 0, 1)
    V(hw, -hh, -hd, 0, 0, -1) V(-hw, -hh, -hd, 0, 0, -1) V(-hw, hh, -hd, 0, 0, -1)
    V(hw, -hh, -hd, 0, 0, -1) V(-hw, hh, -hd, 0, 0, -1) V(hw, hh, -hd, 0, 0, -1)
    V(-hw, -hh, -hd, -1, 0, 0) V(-hw, -hh, hd, -1, 0, 0) V(-hw, hh, hd, -1, 0, 0)
    V(-hw, -hh, -hd, -1, 0, 0) V(-hw, hh, hd, -1, 0, 0) V(-hw, hh, -hd, -1, 0, 0)
    V(hw, -hh, hd, 1, 0, 0) V(hw, -hh, -hd, 1, 0, 0) V(hw, hh, -hd, 1, 0, 0)
    V(hw, -hh, hd, 1, 0, 0) V(hw, hh, -hd, 1, 0, 0) V(hw, hh, hd, 1, 0, 0)
#undef V

    static const float glow_color[3] = {0.75f, 0.88f, 1.0f}; /* cool white-blue, real IPS-panel backlight tone */
    const float intensity = 0.55f; /* additive -- kept moderate since the base pass is already forced full-bright */

    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    gl_use_program(g_ips_light_shader_program);
    gl_uniform_matrix4fv(gl_get_uniform_location(g_ips_light_shader_program, "u_mvp"), mvp16);
    gl_uniform3fv(gl_get_uniform_location(g_ips_light_shader_program, "u_cam_pos"), cam_pos);
    gl_uniform3fv(gl_get_uniform_location(g_ips_light_shader_program, "u_glow_color"), glow_color);
    gl_uniform1f(gl_get_uniform_location(g_ips_light_shader_program, "u_intensity"), intensity);
    gl_dynamic_vbo_draw(&g_ips_light_shader_vbo, verts, 36, GL_TRIANGLES);
    gl_use_program(0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
}

// SHADER_HPS_LIGHT (founder real-time, 2026-09-14: "can you do it again for a high pressure
// sodium light with a flicker like in this video" -- the referenced YouTube link couldn't
// actually be fetched/watched from here, so this is built from well-documented real HPS
// behavior instead: a dying/cycling HPS bulb repeatedly strikes, brightens, dims, nearly
// extinguishes, and restrikes over a few real seconds -- a slow, semi-chaotic pulse, not a fast
// strobe). Same real unlit-emissive treatment SHADER_IPS_LIGHT established, plus TWO real,
// genuinely new things: a warm amber/orange sodium-vapor color (real HPS lamps emit an almost-
// monochromatic yellow-orange, the sodium D line at ~589nm) and an animated flicker -- draw_map's
// own per-frame hps_flicker (a sum of a few sine waves at different, non-harmonic frequencies,
// the same real "avoid a too-regular/fake pulse" idea any real flicker effect needs) is CPU-
// computed ONCE per frame (not per box, not per fragment) and passed in here as u_intensity,
// exactly the same "compute once, pass as a uniform" discipline flashlight_face_boost/
// material_light_dir already established elsewhere in this codebase -- also multiplied into the
// box's own BASE texture tint in draw_map, so the whole fixture (texture AND glow) pulses
// together, not just the additive overlay while the base stays static.
#define SHADER_HPS_LIGHT "hps_light"

static GLuint g_hps_light_shader_program = 0;
static DynamicVBO g_hps_light_shader_vbo;
static int g_hps_light_shader_ready = 0;

static const char *g_hps_light_fs_src =
    "#version 120\n"
    "uniform vec3 u_cam_pos;\n"
    "uniform vec3 u_glow_color;\n"
    "uniform float u_intensity;\n"
    "varying vec3 v_normal;\n"
    "varying vec3 v_world_pos;\n"
    "void main() {\n"
    "    vec3 n = normalize(v_normal);\n"
    "    vec3 v = normalize(u_cam_pos - v_world_pos);\n"
    "    float facing = max(dot(n, v), 0.0);\n"
    "    float glow = mix(0.5, 1.0, facing);\n"
    "    gl_FragColor = vec4(u_glow_color * u_intensity * glow, 1.0);\n"
    "}\n";

static inline void hps_light_shader_init(void) {
    if (!gl_shader_load_extensions()) {
        SDL_Log("material_shaders: GL extension loading failed -- hps_light pass disabled");
        return;
    }
    GLuint vs = gl_compile_shader(GL_VERTEX_SHADER, g_material_shader_vs_src);
    GLuint fs = gl_compile_shader(GL_FRAGMENT_SHADER, g_hps_light_fs_src);
    g_hps_light_shader_program = gl_link_program(vs, fs);
    if (!g_hps_light_shader_program) {
        SDL_Log("material_shaders: hps_light shader link failed -- pass disabled");
        return;
    }
    if (!gl_dynamic_vbo_init(&g_hps_light_shader_vbo, 48)) {
        SDL_Log("material_shaders: hps_light VBO init failed -- pass disabled");
        return;
    }
    g_hps_light_shader_ready = 1;
    SDL_Log("material_shaders: SHADER_HPS_LIGHT (flickering sodium lamp) ready");
}

// draw_material_hps_box -- same real 36-vert box shape draw_material_emissive_box already
// builds, kept as its own literal copy for the same "one self-contained function per named
// shader" reason. flicker is the caller's own per-frame hps_flicker value in [0,1] -- this
// function doesn't compute time/randomness itself, matching this codebase's own established
// "CPU computes once per frame, GLSL just receives the number" discipline.
static inline void draw_material_hps_box(float x, float y, float z, float w, float h, float d,
                                          const float *mvp16, const float *cam_pos, float flicker) {
    if (!g_hps_light_shader_ready) return;

    float hw = w * 0.5f, hh = h * 0.5f, hd = d * 0.5f;
    float verts[36 * 6];
    int vi = 0;
#define V(px, py, pz, nx, ny, nz) \
    verts[vi++] = x + (px); verts[vi++] = y + (py); verts[vi++] = z + (pz); \
    verts[vi++] = (nx); verts[vi++] = (ny); verts[vi++] = (nz);
    V(-hw, hh, hd, 0, 1, 0) V(hw, hh, hd, 0, 1, 0) V(hw, hh, -hd, 0, 1, 0)
    V(-hw, hh, hd, 0, 1, 0) V(hw, hh, -hd, 0, 1, 0) V(-hw, hh, -hd, 0, 1, 0)
    V(-hw, -hh, -hd, 0, -1, 0) V(hw, -hh, -hd, 0, -1, 0) V(hw, -hh, hd, 0, -1, 0)
    V(-hw, -hh, -hd, 0, -1, 0) V(hw, -hh, hd, 0, -1, 0) V(-hw, -hh, hd, 0, -1, 0)
    V(-hw, -hh, hd, 0, 0, 1) V(hw, -hh, hd, 0, 0, 1) V(hw, hh, hd, 0, 0, 1)
    V(-hw, -hh, hd, 0, 0, 1) V(hw, hh, hd, 0, 0, 1) V(-hw, hh, hd, 0, 0, 1)
    V(hw, -hh, -hd, 0, 0, -1) V(-hw, -hh, -hd, 0, 0, -1) V(-hw, hh, -hd, 0, 0, -1)
    V(hw, -hh, -hd, 0, 0, -1) V(-hw, hh, -hd, 0, 0, -1) V(hw, hh, -hd, 0, 0, -1)
    V(-hw, -hh, -hd, -1, 0, 0) V(-hw, -hh, hd, -1, 0, 0) V(-hw, hh, hd, -1, 0, 0)
    V(-hw, -hh, -hd, -1, 0, 0) V(-hw, hh, hd, -1, 0, 0) V(-hw, hh, -hd, -1, 0, 0)
    V(hw, -hh, hd, 1, 0, 0) V(hw, -hh, -hd, 1, 0, 0) V(hw, hh, -hd, 1, 0, 0)
    V(hw, -hh, hd, 1, 0, 0) V(hw, hh, -hd, 1, 0, 0) V(hw, hh, hd, 1, 0, 0)
#undef V

    static const float glow_color[3] = {1.0f, 0.55f, 0.10f}; /* warm sodium amber -- almost no blue, real HPS spectrum */
    const float intensity = 0.6f * flicker;

    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    gl_use_program(g_hps_light_shader_program);
    gl_uniform_matrix4fv(gl_get_uniform_location(g_hps_light_shader_program, "u_mvp"), mvp16);
    gl_uniform3fv(gl_get_uniform_location(g_hps_light_shader_program, "u_cam_pos"), cam_pos);
    gl_uniform3fv(gl_get_uniform_location(g_hps_light_shader_program, "u_glow_color"), glow_color);
    gl_uniform1f(gl_get_uniform_location(g_hps_light_shader_program, "u_intensity"), intensity);
    gl_dynamic_vbo_draw(&g_hps_light_shader_vbo, verts, 36, GL_TRIANGLES);
    gl_use_program(0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
}

// ---- lightweight environment reflection (metal / glass / mirror) --------------------------------
// Founder: "we want to implement basic reflection in metal and glass materials i guess make a mirror
// material? it needs to be lightweight". One procedural 64x64 sphere map, and ONE extra additive draw
// per reflective surface: no render target, no cube map, no shader, no per-frame CPU work. The
// STRENGTHS are PARENA's (material_rules.prn's mat-reflection-strength-permille), so how mirror-like a
// material is can be retuned without touching the renderer.
#define MATERIAL_REFLECT_MIRROR 0
#define MATERIAL_REFLECT_METAL  1
#define MATERIAL_REFLECT_GLASS  2

int mat_reflection_strength_permille(int kind);   /* PARENA: mirror / metal / glass, permille 0-1000 */

// The sheen for one box. Call AFTER the base pass AND after gl_use_program(0): this is
// fixed-function sphere mapping (it reads vertex normals), not a shader, and it does nothing if the
// material's own strength is 0 -- which is why brick, concrete and wood cost exactly nothing.
static inline int draw_material_reflection_box(float x, float y, float z, float w, float h, float d, int kind) {
    static const float mirror_tint[3] = { 1.00f, 1.00f, 1.02f };
    static const float metal_tint[3]  = { 0.88f, 0.93f, 1.00f };
    static const float glass_tint[3]  = { 0.70f, 0.98f, 1.00f };
    const float *tint = mirror_tint;
    int strength = mat_reflection_strength_permille(kind);
    if (strength <= 0) return 0;
    if (kind == MATERIAL_REFLECT_METAL) tint = metal_tint;
    else if (kind == MATERIAL_REFLECT_GLASS) tint = glass_tint;
    return reflection_draw_box(x, y, z, w, h, d, strength, tint);
}

// draw_material_mirror_box -- a mirrored surface. A near-black base so the environment IS the
// surface, then the reflection over it. Selected for a level material whose shader_name is
// SHADER_MIRROR (packages/render/material_draw.h decides, draw_map collects and draws it after the
// glass pass instead of through the ordinary opaque box pass).
static inline void draw_material_mirror_box(float x, float y, float z, float w, float h, float d) {
    float hw = w * 0.5f, hh = h * 0.5f, hd = d * 0.5f;
    glColor3f(0.06f, 0.07f, 0.08f);
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(x - hw, y + hh, z + hd); glVertex3f(x + hw, y + hh, z + hd);
    glVertex3f(x + hw, y + hh, z - hd); glVertex3f(x - hw, y + hh, z - hd);
    glNormal3f(0.0f, -1.0f, 0.0f);
    glVertex3f(x - hw, y - hh, z - hd); glVertex3f(x + hw, y - hh, z - hd);
    glVertex3f(x + hw, y - hh, z + hd); glVertex3f(x - hw, y - hh, z + hd);
    glNormal3f(0.0f, 0.0f, 1.0f);
    glVertex3f(x - hw, y - hh, z + hd); glVertex3f(x + hw, y - hh, z + hd);
    glVertex3f(x + hw, y + hh, z + hd); glVertex3f(x - hw, y + hh, z + hd);
    glNormal3f(0.0f, 0.0f, -1.0f);
    glVertex3f(x + hw, y - hh, z - hd); glVertex3f(x - hw, y - hh, z - hd);
    glVertex3f(x - hw, y + hh, z - hd); glVertex3f(x + hw, y + hh, z - hd);
    glNormal3f(-1.0f, 0.0f, 0.0f);
    glVertex3f(x - hw, y - hh, z - hd); glVertex3f(x - hw, y - hh, z + hd);
    glVertex3f(x - hw, y + hh, z + hd); glVertex3f(x - hw, y + hh, z - hd);
    glNormal3f(1.0f, 0.0f, 0.0f);
    glVertex3f(x + hw, y - hh, z + hd); glVertex3f(x + hw, y - hh, z - hd);
    glVertex3f(x + hw, y + hh, z - hd); glVertex3f(x + hw, y + hh, z + hd);
    glEnd();
    draw_material_reflection_box(x, y, z, w, h, d, MATERIAL_REFLECT_MIRROR);
}

// SHADER_GLASS (founder real-time, 2026-10-02: "add a new one for glass (add a shader with glass
// transparency slight cyan tint - but make the tint parena programmable)"). A box whose material
// uses this shader is NOT drawn by draw_map's opaque textured pass at all; draw_map collects those
// boxes and draws them AFTER every opaque box, farthest first, through this pass: alpha-blended,
// depth-write off (so glass never hides what is behind it), with a mild fresnel boost so panes
// read brighter edge-on, plus a small specular glint from the dominant light. The RGBA tint is NOT
// a constant here -- it comes from PARENA's on-glass-tint (stdlib/shankpit/brick_rules.prn, linked
// in via packages/simulation/brick_mod.c, regenerated by scripts/gen_brick_mod.sh): edit four
// numbers there and every glass box retints, no shader or host change.
#define SHADER_GLASS "glass"

// SHADER_MIRROR -- the authored word for a mirrored surface (E3: before this the mirror pass existed
// but nothing selected it, so a level that named one drew as an ordinary brick-textured box). The
// name lives in packages/render/material_draw.h's own SHADER_NAME_MIRROR; this one is the render pass
// side of the same word, kept in step by hand like SHADER_GLASS above.
#define SHADER_MIRROR "mirror"

int on_glass_tint(int channel); /* PARENA: 0 R, 1 G, 2 B, 3 A, each 0-255 */

static GLuint g_glass_shader_program = 0;
static DynamicVBO g_glass_shader_vbo;
static int g_glass_shader_ready = 0;

static const char *g_glass_fs_src =
    "#version 120\n"
    "uniform vec3 u_cam_pos;\n"
    "uniform vec3 u_light_dir;\n"
    "uniform vec4 u_tint;\n"
    "varying vec3 v_normal;\n"
    "varying vec3 v_world_pos;\n"
    "void main() {\n"
    "    vec3 n = normalize(v_normal);\n"
    "    vec3 v = normalize(u_cam_pos - v_world_pos);\n"
    "    float facing = abs(dot(n, v));\n"
    "    float fresnel = pow(1.0 - facing, 3.0);\n"
    "    vec3 h = normalize(normalize(u_light_dir) + v);\n"
    "    float glint = pow(max(dot(n, h), 0.0), 96.0) * 0.6;\n"
    "    float a = clamp(u_tint.a + fresnel * 0.35 + glint, 0.0, 0.85);\n"
    "    gl_FragColor = vec4(u_tint.rgb + vec3(glint), a);\n"
    "}\n";

static inline void glass_shader_init(void) {
    if (!gl_shader_load_extensions()) {
        SDL_Log("material_shaders: GL extension loading failed -- glass pass disabled");
        return;
    }
    GLuint vs = gl_compile_shader(GL_VERTEX_SHADER, g_material_shader_vs_src);
    GLuint fs = gl_compile_shader(GL_FRAGMENT_SHADER, g_glass_fs_src);
    g_glass_shader_program = gl_link_program(vs, fs);
    if (!g_glass_shader_program) {
        SDL_Log("material_shaders: glass shader link failed -- pass disabled");
        return;
    }
    if (!gl_dynamic_vbo_init(&g_glass_shader_vbo, 48)) {
        SDL_Log("material_shaders: glass VBO init failed -- pass disabled");
        return;
    }
    g_glass_shader_ready = 1;
    SDL_Log("material_shaders: SHADER_GLASS (transparent, PARENA-tinted) ready");
}

// draw_material_glass_box -- same 36-vert box-with-outward-normals shape the passes above build
// (a deliberate per-shader copy, see draw_material_emissive_box's own note). Draws nothing and
// returns 0 if the pass isn't ready, so the caller can fall back to the opaque path.
// tint: r g b a, 0..1. sheen 0: it does not mirror the room -- a shop window, an office front (material "pane"), which
// is there to be looked through.
static inline int draw_material_glass_box_as(float x, float y, float z, float w, float h, float d,
                                             const float *mvp16, const float *light_dir, const float *cam_pos, const float *tint, int sheen) {
    if (!g_glass_shader_ready) return 0;

    float hw = w * 0.5f, hh = h * 0.5f, hd = d * 0.5f;
    float verts[36 * 6];
    int vi = 0;
#define V(px, py, pz, nx, ny, nz) \
    verts[vi++] = x + (px); verts[vi++] = y + (py); verts[vi++] = z + (pz); \
    verts[vi++] = (nx); verts[vi++] = (ny); verts[vi++] = (nz);
    V(-hw, hh, hd, 0, 1, 0) V(hw, hh, hd, 0, 1, 0) V(hw, hh, -hd, 0, 1, 0)
    V(-hw, hh, hd, 0, 1, 0) V(hw, hh, -hd, 0, 1, 0) V(-hw, hh, -hd, 0, 1, 0)
    V(-hw, -hh, -hd, 0, -1, 0) V(hw, -hh, -hd, 0, -1, 0) V(hw, -hh, hd, 0, -1, 0)
    V(-hw, -hh, -hd, 0, -1, 0) V(hw, -hh, hd, 0, -1, 0) V(-hw, -hh, hd, 0, -1, 0)
    V(-hw, -hh, hd, 0, 0, 1) V(hw, -hh, hd, 0, 0, 1) V(hw, hh, hd, 0, 0, 1)
    V(-hw, -hh, hd, 0, 0, 1) V(hw, hh, hd, 0, 0, 1) V(-hw, hh, hd, 0, 0, 1)
    V(hw, -hh, -hd, 0, 0, -1) V(-hw, -hh, -hd, 0, 0, -1) V(-hw, hh, -hd, 0, 0, -1)
    V(hw, -hh, -hd, 0, 0, -1) V(-hw, hh, -hd, 0, 0, -1) V(hw, hh, -hd, 0, 0, -1)
    V(-hw, -hh, -hd, -1, 0, 0) V(-hw, -hh, hd, -1, 0, 0) V(-hw, hh, hd, -1, 0, 0)
    V(-hw, -hh, -hd, -1, 0, 0) V(-hw, hh, hd, -1, 0, 0) V(-hw, hh, -hd, -1, 0, 0)
    V(hw, -hh, hd, 1, 0, 0) V(hw, -hh, -hd, 1, 0, 0) V(hw, hh, -hd, 1, 0, 0)
    V(hw, -hh, hd, 1, 0, 0) V(hw, hh, -hd, 1, 0, 0) V(hw, hh, hd, 1, 0, 0)
#undef V

    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gl_use_program(g_glass_shader_program);
    gl_uniform_matrix4fv(gl_get_uniform_location(g_glass_shader_program, "u_mvp"), mvp16);
    gl_uniform3fv(gl_get_uniform_location(g_glass_shader_program, "u_cam_pos"), cam_pos);
    gl_uniform3fv(gl_get_uniform_location(g_glass_shader_program, "u_light_dir"), light_dir);
    gl_uniform4fv(gl_get_uniform_location(g_glass_shader_program, "u_tint"), tint);
    gl_dynamic_vbo_draw(&g_glass_shader_vbo, verts, 36, GL_TRIANGLES);
    gl_use_program(0);
    /* A pane reflects the room a little too -- fixed-function, additive, one extra draw. */
    if (sheen) draw_material_reflection_box(x, y, z, w, h, d, MATERIAL_REFLECT_GLASS);
    glDepthMask(GL_TRUE);
    return 1;
}
static inline int draw_material_glass_box(float x, float y, float z, float w, float h, float d,
                                          const float *mvp16, const float *light_dir, const float *cam_pos) {
    float tint[4] = { (float)on_glass_tint(0) / 255.0f, (float)on_glass_tint(1) / 255.0f,
                      (float)on_glass_tint(2) / 255.0f, (float)on_glass_tint(3) / 255.0f };
    return draw_material_glass_box_as(x, y, z, w, h, d, mvp16, light_dir, cam_pos, tint, 1);
}

// draw_light_glow_billboard -- founder real-time, 2026-09-14: "ok cool but it looks like a
// square can you do some gausian blur or something? vinyetting/ i dunno" -- the per-box wall
// lighting fixture_light_face_contribution adds (apps/lobby/src/main.c) is real per-box FLAT
// shading, so its own halo is necessarily blocky/square at box granularity; a true framebuffer
// gaussian blur/bloom post-process is real, separate, much larger work (an offscreen render
// target + a real multi-pass blur shader, nothing like this codebase's existing single-pass
// forward-rendering pipeline). This is the real, standard, MUCH cheaper alternative every classic
// forward-renderer uses for the same complaint: a soft, camera-facing, round glow BILLBOARD
// (additively blended, alpha falls off radially from center) at each light fixture's own
// position -- the same real "additive overlay on top of the existing pipeline, not a rewrite of
// it" technique this whole file already uses throughout. Reads as a soft round glow regardless of
// the underlying per-box wall halo's own blockiness, since the billboard is what actually draws
// the dominant, up-close "this is a light" visual cue (same real relationship the flashlight's own
// cone mesh + separate wall-lighting term already have).
static GLuint g_light_glow_program = 0;
static DynamicVBO g_light_glow_vbo;
static int g_light_glow_ready = 0;

static const char *g_light_glow_vs_src =
    "#version 120\n"
    "attribute vec3 a_pos;\n"
    "attribute vec3 a_normal;\n" /* .xy = local billboard UV in [-1,1], centered */
    "uniform mat4 u_mvp;\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "    v_uv = a_normal.xy;\n"
    "    gl_Position = u_mvp * vec4(a_pos, 1.0);\n"
    "}\n";

static const char *g_light_glow_fs_src =
    "#version 120\n"
    "uniform vec3 u_color;\n"
    "uniform float u_intensity;\n"
    "varying vec2 v_uv;\n"
    "void main() {\n"
    "    float r = length(v_uv);\n"
    "    float alpha = 1.0 - smoothstep(0.0, 1.0, r);\n"
    "    alpha = alpha * alpha;\n" /* extra softening -- a round, gently-fading glow, not a hard-edged disc */
    "    gl_FragColor = vec4(u_color * u_intensity, alpha);\n"
    "}\n";

static inline void light_glow_shader_init(void) {
    if (!gl_shader_load_extensions()) {
        SDL_Log("material_shaders: GL extension loading failed -- light glow billboard disabled");
        return;
    }
    GLuint vs = gl_compile_shader(GL_VERTEX_SHADER, g_light_glow_vs_src);
    GLuint fs = gl_compile_shader(GL_FRAGMENT_SHADER, g_light_glow_fs_src);
    g_light_glow_program = gl_link_program(vs, fs);
    if (!g_light_glow_program) {
        SDL_Log("material_shaders: light glow shader link failed -- disabled");
        return;
    }
    if (!gl_dynamic_vbo_init(&g_light_glow_vbo, 6)) {
        SDL_Log("material_shaders: light glow VBO init failed -- disabled");
        return;
    }
    g_light_glow_ready = 1;
    SDL_Log("material_shaders: light glow billboard ready");
}

// cam_right/cam_up: the LOCAL VIEWER's own camera right/up vectors (derived from cam_yaw/
// cam_pitch the same way draw_flashlight_beam derives its own right/up, just facing the real
// current camera instead of a player's aim) -- a billboard always faces whoever is rendering,
// unlike a world-anchored mesh, so the caller passes these in rather than this function deriving
// its own facing from the light source (which has no "facing" of its own to derive from at all).
static inline void draw_light_glow_billboard(float cx, float cy, float cz, float radius,
                                              const float *color, float intensity,
                                              const float *mvp16,
                                              const float *cam_right, const float *cam_up) {
    if (!g_light_glow_ready) return;
    if (intensity <= 0.001f) return;

    float verts[GL_SHADER_VBO_FLOATS_PER_VERT * 6];
    int vi = 0;
#define GV(u, v) \
    verts[vi++] = cx + cam_right[0] * (u) * radius + cam_up[0] * (v) * radius; \
    verts[vi++] = cy + cam_right[1] * (u) * radius + cam_up[1] * (v) * radius; \
    verts[vi++] = cz + cam_right[2] * (u) * radius + cam_up[2] * (v) * radius; \
    verts[vi++] = (u); verts[vi++] = (v); verts[vi++] = 0.0f;
    GV(-1.0f, -1.0f) GV(1.0f, -1.0f) GV(1.0f, 1.0f)
    GV(-1.0f, -1.0f) GV(1.0f, 1.0f) GV(-1.0f, 1.0f)
#undef GV

    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    gl_use_program(g_light_glow_program);
    gl_uniform_matrix4fv(gl_get_uniform_location(g_light_glow_program, "u_mvp"), mvp16);
    gl_uniform3fv(gl_get_uniform_location(g_light_glow_program, "u_color"), color);
    gl_uniform1f(gl_get_uniform_location(g_light_glow_program, "u_intensity"), intensity);
    gl_dynamic_vbo_draw(&g_light_glow_vbo, verts, 6, GL_TRIANGLES);
    gl_use_program(0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
}

#endif
