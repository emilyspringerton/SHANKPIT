#include "proc_tex.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void proctex_init(void) {
    /* deterministic generators do not require runtime init */
}

static float fracf(float v) {
    return v - floorf(v);
}

static float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

static float smoothstep01(float t) {
    return t * t * (3.0f - 2.0f * t);
}

static uint32_t hash_u32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

static float hash_2d(int x, int y, int seed) {
    /* Wrapping is the point of a hash, so the mixing happens in uint32_t. The previous int
       arithmetic overflowed on ordinary coordinates -- UBSan: "signed integer overflow: 6 * 374761393
       cannot be represented in type 'int'" -- which is undefined behaviour in C even though every
       compiler wrapped it the way this relies on. Unsigned multiplication and addition are defined
       to wrap, and produce the same bits, so every texture is byte-for-byte unchanged. */
    uint32_t h = hash_u32((uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)seed * 362437u);
    return (h & 0x00ffffffU) / 16777215.0f;
}

static float value_noise_2d(float x, float y, int seed) {
    int xi = (int)floorf(x);
    int yi = (int)floorf(y);
    float tx = smoothstep01(fracf(x));
    float ty = smoothstep01(fracf(y));

    float n00 = hash_2d(xi, yi, seed);
    float n10 = hash_2d(xi + 1, yi, seed);
    float n01 = hash_2d(xi, yi + 1, seed);
    float n11 = hash_2d(xi + 1, yi + 1, seed);

    float nx0 = lerpf(n00, n10, tx);
    float nx1 = lerpf(n01, n11, tx);
    return lerpf(nx0, nx1, ty);
}

static float fbm_2d(float x, float y, int seed) {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    for (int i = 0; i < 4; ++i) {
        sum += amp * value_noise_2d(x * freq, y * freq, seed + i * 67);
        freq *= 2.0f;
        amp *= 0.5f;
    }
    return sum;
}

int proc_tex_create(ProcTexture *t, int w, int h) {
    if (!t || w <= 0 || h <= 0) return 0;
    memset(t, 0, sizeof(*t));
    t->pixels = (unsigned char *)malloc((size_t)w * (size_t)h * 4u);
    if (!t->pixels) return 0;

    t->width = w;
    t->height = h;
    glGenTextures(1, &t->tex_id);
    if (t->tex_id == 0) {
        free(t->pixels);
        memset(t, 0, sizeof(*t));
        return 0;
    }

    glBindTexture(GL_TEXTURE_2D, t->tex_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);
    return 1;
}

void proc_tex_destroy(ProcTexture *t) {
    if (!t) return;
    if (t->tex_id != 0) {
        glDeleteTextures(1, &t->tex_id);
    }
    free(t->pixels);
    memset(t, 0, sizeof(*t));
}

/* Mipmaps, so a wall far away is an average of its bricks and not a few of them picked at random (the wavy moire the
 * city's brick had). Averaged here on the CPU: this build links GL 1.1, which has no glGenerateMipmap, and gl4es gets
 * the same levels. Needs power-of-two sizes; 0 = not one, and the texture keeps plain GL_LINEAR. */
static int proc_tex_build_mips(const ProcTexture *t) {
    int w = t->width, h = t->height;
    if ((w & (w - 1)) || (h & (h - 1))) return 0;
    unsigned char *a = (unsigned char *)malloc((size_t)w * (size_t)h * 4u);
    if (!a) return 0;
    memcpy(a, t->pixels, (size_t)w * (size_t)h * 4u);
    for (int level = 1; w > 1 || h > 1; level++) {
        int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1, sx = w > 1, sy = h > 1;
        for (int y = 0; y < nh; y++) for (int x = 0; x < nw; x++) for (int c = 0; c < 4; c++) {
            int x0 = x << sx, y0 = y << sy;   /* in place: a level is never read behind where it is written */
            int sum = a[(y0 * w + x0) * 4 + c] + a[(y0 * w + x0 + sx) * 4 + c] + a[((y0 + sy) * w + x0) * 4 + c] + a[((y0 + sy) * w + x0 + sx) * 4 + c];
            a[(y * nw + x) * 4 + c] = (unsigned char)((sum + 2) / 4);
        }
        w = nw; h = nh;
        glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, a);
    }
    free(a);
    return 1;
}

/* Anisotropic filtering keeps a street sharp along its length. 8x, or what the card has; 1 = it has none. */
#define PROC_TEX_ANISO 0x84FE       /* GL_TEXTURE_MAX_ANISOTROPY_EXT */
#define PROC_TEX_MAX_ANISO 0x84FF   /* GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT */
static float proc_tex_anisotropy(void) {
    static float have = -1.0f;
    if (have < 0.0f) {
        const char *ext = (const char *)glGetString(GL_EXTENSIONS);
        have = 1.0f;
        if (ext && strstr(ext, "texture_filter_anisotropic")) glGetFloatv(PROC_TEX_MAX_ANISO, &have);
        if (have > 8.0f) have = 8.0f;
        if (have < 1.0f) have = 1.0f;
    }
    return have;
}

void proc_tex_upload(ProcTexture *t) {
    if (!t || t->tex_id == 0 || !t->pixels) return;
    glBindTexture(GL_TEXTURE_2D, t->tex_id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->width, t->height, 0, GL_RGBA, GL_UNSIGNED_BYTE, t->pixels);
    if (proc_tex_build_mips(t)) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        float aniso = proc_tex_anisotropy();
        if (aniso > 1.0f) glTexParameterf(GL_TEXTURE_2D, PROC_TEX_ANISO, aniso);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

void proctex_upload_to_gl(ProcTexture *t) {
    proc_tex_upload(t);
}

void proctex_make_noise_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float u = (float)x / (float)w;
            float v = (float)y / (float)h;
            float grain = value_noise_2d(u * 26.0f, v * 26.0f, (int)seed);
            float scan = 0.9f + 0.1f * sinf(v * 130.0f + (float)(seed & 63U));
            float base = (0.45f + 0.55f * grain) * scan;
            if (base > 1.0f) base = 1.0f;
            unsigned char c = (unsigned char)(base * 255.0f);
            t->pixels[idx + 0] = c;
            t->pixels[idx + 1] = c;
            t->pixels[idx + 2] = c;
            t->pixels[idx + 3] = 255;
        }
    }
}

void proctex_make_glitch_marks_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    memset(t->pixels, 0, (size_t)w * (size_t)h * 4u);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float n = value_noise_2d((float)x * 0.24f, (float)y * 0.24f, (int)(seed + 911));
            float diag = fracf((float)x * 0.07f + (float)y * 0.11f + (float)(seed & 255U) * 0.001f);
            if (n > 0.82f && diag > 0.35f && diag < 0.52f) {
                size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
                t->pixels[idx + 0] = 240;
                t->pixels[idx + 1] = 30;
                t->pixels[idx + 2] = 220;
                t->pixels[idx + 3] = 100;
            }
        }
    }
}

/* ---- Seamlessly-tileable noise (for real GL_REPEAT world-surface textures) ----
 *
 * value_noise_2d/fbm_2d above cut off at the texture's edges -- fine for a one-shot cosmetic
 * overlay, wrong for anything tiled across world geometry (a visible seam every repeat). These
 * wrap the integer lattice at `period` before hashing, so a texture generated with period equal
 * to its own cell count repeats with no seam. Doubling the period alongside frequency for each fbm
 * octave keeps every octave's own lattice wrapping at exactly the texture's edge, not just the
 * base one. */
static float value_noise_2d_tiled(float x, float y, int period, int seed) {
    int xi = (int)x, yi = (int)y;
    if ((float)xi > x) xi--;                /* floorf, without the call */
    if ((float)yi > y) yi--;
    float tx = smoothstep01(x - (float)xi);
    float ty = smoothstep01(y - (float)yi);
    int x0 = xi % period, y0 = yi % period; /* the four corners share these */
    if (x0 < 0) x0 += period;
    if (y0 < 0) y0 += period;
    int x1 = x0 + 1 == period ? 0 : x0 + 1, y1 = y0 + 1 == period ? 0 : y0 + 1;

    float nx0 = lerpf(hash_2d(x0, y0, seed), hash_2d(x1, y0, seed), tx);
    float nx1 = lerpf(hash_2d(x0, y1, seed), hash_2d(x1, y1, seed), tx);
    return lerpf(nx0, nx1, ty);
}

static float fbm_2d_tiled(float x, float y, int base_period, int seed) {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    int period = base_period;
    for (int i = 0; i < 3; ++i) {
        sum += amp * value_noise_2d_tiled(x * freq, y * freq, period, seed + i * 67);
        freq *= 2.0f;
        period *= 2;
        amp *= 0.5f;
    }
    return sum;
}

/* proctex_make_ground_rgba: a chunky, banded stone/dirt tile for real floor/terrain geometry.
 * `cells` noise cells span the tile so GL_REPEAT gives visible-but-seamless variation rather than
 * one giant blurry gradient; banding (not a smooth gradient) is deliberate -- it's what reads as
 * a real texture at a distance instead of a soft shading gradient, matching the blocky, chunky
 * look of period-appropriate (Quake/Half-Life-era) tile textures rather than a modern smooth one. */
void proctex_make_ground_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    const int cells = 6;
    const int bands = 5;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float u = ((float)x / (float)w) * (float)cells;
            float v = ((float)y / (float)h) * (float)cells;
            float n = fbm_2d_tiled(u, v, cells, (int)seed);
            float banded = floorf(n * (float)bands) / (float)bands;
            float shade = 0.55f + 0.45f * banded;
            if (shade > 1.0f) shade = 1.0f;
            /* Earthy stone/dirt tint -- distinct from the brick tint below on purpose, so a
             * floor and a wall never read as the exact same material by accident. */
            t->pixels[idx + 0] = (unsigned char)(shade * 168.0f);
            t->pixels[idx + 1] = (unsigned char)(shade * 150.0f);
            t->pixels[idx + 2] = (unsigned char)(shade * 122.0f);
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_wall_brick_rgba: a real running-bond brick pattern (standard half-brick offset on
 * alternating rows) for wall/box geometry, so walls read as a distinct built material from the
 * ground rather than sharing one generic "noisy tile" for everything. */
void proctex_make_wall_brick_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    const int cols = 8;
    const int rows = 4;
    const float mortar = 0.08f;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float u = (float)x / (float)w;
            float v = (float)y / (float)h;

            int row = (int)(v * (float)rows);
            float row_offset = (row % 2 == 0) ? 0.0f : (0.5f / (float)cols);
            float col_f = fracf(u * (float)cols + row_offset);
            float row_f = fracf(v * (float)rows);
            int is_mortar = (col_f < mortar) || (row_f < mortar);

            float brick_id_x = floorf(u * (float)cols + row_offset);
            float shade_n = hash_2d((int)brick_id_x, row, (int)seed);
            float brick_shade = 0.55f + 0.30f * shade_n;

            if (is_mortar) {
                unsigned char c = (unsigned char)(150.0f + 25.0f * shade_n);
                t->pixels[idx + 0] = c;
                t->pixels[idx + 1] = c;
                t->pixels[idx + 2] = c;
            } else {
                t->pixels[idx + 0] = (unsigned char)(brick_shade * 156.0f);
                t->pixels[idx + 1] = (unsigned char)(brick_shade * 90.0f);
                t->pixels[idx + 2] = (unsigned char)(brick_shade * 72.0f);
            }
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_concrete_rgba: mottled, low-contrast gray noise (no repeating pattern at all,
 * unlike brick's mortar grid) -- concrete reads as a flat, matte, poured surface. */
void proctex_make_concrete_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float n = hash_2d(x / 3, y / 3, (int)seed) * 0.5f + hash_2d(x, y, (int)seed + 71) * 0.5f;
            unsigned char c = (unsigned char)(120.0f + 40.0f * n);
            t->pixels[idx + 0] = c;
            t->pixels[idx + 1] = c;
            t->pixels[idx + 2] = (unsigned char)(c * 1.02f > 255.0f ? 255 : c * 1.02f);
            t->pixels[idx + 3] = 255;
        }
    }
}

/* Rock/stone. Layers three things that all wrap: strata on whole-cycle sines in u and v (so the top
 * edge continues the bottom edge), a blotch lattice quantised to 8 cells across the texture (so cell 8
 * is cell 0 again), and per-pixel grain that only breaks the surface up at close range. Grey-blue, with
 * darker crevices where the strata bands trough -- the flat-vertex-colour look this replaces had no
 * way to say "this wall is stone" at all. */
void proctex_make_rock_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h || w <= 0 || h <= 0) return;
    const float two_pi = 6.283185307179586f;
    const float phase = (float)(seed % 13u) * 0.37f;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float u = (float)x / (float)w, v = (float)y / (float)h;
            float band = 0.5f + 0.5f * sinf(two_pi * (3.0f * v + 1.0f * u) + phase);
            int gx = (x * 8) / w, gy = (y * 8) / h;
            float blotch = hash_2d(gx % 8, gy % 8, (int)seed + 131);
            float grain = hash_2d(x, y, (int)seed) - 0.5f;
            float n = 0.55f * band + 0.30f * blotch + 0.15f * (grain + 0.5f);
            float crevice = band < 0.28f ? 0.72f : 1.0f;   /* dark seams where the strata trough */
            unsigned char c = (unsigned char)(58.0f + 104.0f * n * crevice);
            t->pixels[idx + 0] = (unsigned char)((float)c * 0.97f);
            t->pixels[idx + 1] = (unsigned char)((float)c * 0.98f);
            t->pixels[idx + 2] = c;
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_wood_rgba: horizontal plank rows with a darker seam between planks, plus a fine
 * horizontal grain-noise streak within each plank -- reads as a distinct built material from both
 * brick (vertical mortar joints) and concrete (no pattern at all). */
void proctex_make_wood_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    const int planks = 5;
    const float seam = 0.06f;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float v = (float)y / (float)h;
            int plank = (int)(v * (float)planks);
            float row_f = fracf(v * (float)planks);
            int is_seam = row_f < seam;
            float plank_shade = 0.6f + 0.25f * hash_2d(plank, 0, (int)seed);
            float grain = hash_2d(x / 2, plank, (int)seed + 13) * 0.15f;
            float shade = plank_shade + grain;
            if (is_seam) shade *= 0.45f;
            t->pixels[idx + 0] = (unsigned char)(shade * 168.0f);
            t->pixels[idx + 1] = (unsigned char)(shade * 118.0f);
            t->pixels[idx + 2] = (unsigned char)(shade * 74.0f);
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_metal_rgba: cool-gray brushed horizontal streaks -- a real base coat for the
 * "shiny/metal" material; the actual mirror-bright highlight is the specular shader pass, not
 * this texture (a flat metal texture under real specular lighting is the correct real-game look,
 * not a texture trying to fake shininess on its own). */
void proctex_make_metal_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float streak = hash_2d(x / 6, y, (int)seed) * 0.5f + hash_2d(x, y / 2, (int)seed + 5) * 0.5f;
            unsigned char c = (unsigned char)(150.0f + 55.0f * streak);
            t->pixels[idx + 0] = (unsigned char)(c * 0.92f);
            t->pixels[idx + 1] = (unsigned char)(c * 0.95f);
            t->pixels[idx + 2] = c;
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_ips_panel_rgba -- founder real-time, 2026-09-14: "can we design a material for an
 * IPS light its going to need a special shader build it in." A real, distinct texture for the new
 * SHADER_IPS_LIGHT material (packages/render/material_shaders.h) -- deliberately NOT reusing the
 * brick fallback material_texture_for_name would otherwise give an unrecognized name, since a
 * light fixture needs to visually read as a glowing panel, not brick with a tint. A fine pixel-
 * cell grid (real IPS/LCD panel reference: individual backlit cells behind a thin dark grid,
 * unlike brick's mortar joints or wood's plank seams) on a bright, cool white-blue base -- the
 * same real glow_color tone draw_material_emissive_box's own additive pass uses, so the texture
 * and the emissive overlay read as one consistent light source, not two different colors fighting.
 */
void proctex_make_ips_panel_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    const int cell = 6; /* pixel-cell size -- fine enough to read as a panel grid, not a checkerboard */
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            int gx = x % cell, gy = y % cell;
            int on_grid_line = (gx == 0 || gy == 0);
            float cell_shimmer = 0.92f + 0.08f * hash_2d(x / cell, y / cell, (int)seed);
            float base = on_grid_line ? 0.55f : 1.0f;
            float shade = base * cell_shimmer;
            t->pixels[idx + 0] = (unsigned char)(shade * 217.0f); /* 0.85 * 255 */
            t->pixels[idx + 1] = (unsigned char)(shade * 235.0f); /* 0.92 * 255 */
            t->pixels[idx + 2] = (unsigned char)(shade * 255.0f > 255.0f ? 255.0f : shade * 255.0f);
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_hps_bulb_rgba -- founder real-time, 2026-09-14: "can you do it again for a high
 * pressure sodium light." A real, distinct texture for the new SHADER_HPS_LIGHT material: a warm
 * amber/orange radial hotspot (real HPS lamps read as a bright point/dome, unlike IPS panel's own
 * flat, even backlit-cell grid) fading toward the edges, plus a little grain for a glass-like
 * texture. The actual FLICKER is a runtime, per-frame CPU term (draw_map's own hps_flicker,
 * material_shaders.h's own draw_material_hps_box) multiplied on top of this texture at render
 * time -- this texture is the lamp's own static "hot center, dimmer edge" shape, not the flicker
 * itself. */
void proctex_make_hps_bulb_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float u = (float)x / (float)w - 0.5f;
            float v = (float)y / (float)h - 0.5f;
            float r2 = u * u + v * v;
            float hotspot = 1.0f - r2 * 3.2f;
            if (hotspot < 0.0f) hotspot = 0.0f;
            if (hotspot > 1.0f) hotspot = 1.0f;
            float grain = hash_2d(x, y, (int)seed) * 0.10f;
            float shade = 0.5f + 0.5f * hotspot + grain;
            if (shade > 1.0f) shade = 1.0f;
            if (shade < 0.0f) shade = 0.0f;
            t->pixels[idx + 0] = (unsigned char)(shade * 255.0f);       /* sodium amber: strong red */
            t->pixels[idx + 1] = (unsigned char)(shade * 140.0f);       /* moderate green -> orange */
            t->pixels[idx + 2] = (unsigned char)(shade * 30.0f);        /* minimal blue -- real HPS spectrum has almost none */
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_institutional_tile_rgba -- the municipal district's `tile` material (functionally:
 * ceramic floor/wall tile over institutional masonry). PARENA authors the look in
 * stdlib/shankpit/textures/institutional_tile.prn; this is the native client's own implementation of
 * the same idea, the way proctex_make_wood_rgba is the native counterpart of a wood texture.
 *
 * A regular grid with a dark grout line on every cell edge and a small per-tile shade jitter -- a
 * courthouse floor, not a checkerboard. The grid is 8 cells per side of a 128px canvas (16px tiles),
 * and cell indices are hashed rather than random, so the same seed renders the same floor on every
 * host. The pattern wraps because the cell index does: x=w is cell 0 exactly as x=0 is.
 */
void proctex_make_institutional_tile_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    const int cells = 8;
    const int cw = w / cells > 0 ? w / cells : 1;
    const int ch = h / cells > 0 ? h / cells : 1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            int cx = x / cw, cy = y / ch;
            int gx = x % cw, gy = y % ch;
            /* the last 12% of a cell approaching each seam is grout */
            int grout = (gx >= cw - cw / 8 || gy >= ch - ch / 8);
            float tile_shine = 0.88f + 0.12f * hash_2d(cx, cy, (int)seed);
            float shade = grout ? 0.34f : tile_shine;
            /* the grout reads green-grey, the tile a colder institutional white */
            t->pixels[idx + 0] = (unsigned char)(shade * (grout ? 120.0f : 205.0f));
            t->pixels[idx + 1] = (unsigned char)(shade * (grout ? 128.0f : 212.0f));
            t->pixels[idx + 2] = (unsigned char)(shade * (grout ? 124.0f : 204.0f));
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_plaster_rgba -- the district's `plaster` material: warm off-white render over masonry.
 * A slow mottled cloud (fbm) plus a fine tooth, and nothing else -- plaster is the one wall in this city
 * that is not allowed to have a pattern, because it is the flat ground the tile and the woods read
 * against. Not asserted to tile seamlessly: a plaster wall is a noisy surface, so there is no seam for
 * the eye to catch at a box boundary. */
void proctex_make_plaster_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float u = (float)x / (float)w, v = (float)y / (float)h;
            float cloud = fbm_2d(u * 3.0f, v * 3.0f, (int)seed);
            float tooth = hash_2d(x / 2, y / 2, (int)seed + 31) * 0.06f;
            float shade = 0.74f + 0.16f * cloud + tooth;
            if (shade > 1.0f) shade = 1.0f;
            t->pixels[idx + 0] = (unsigned char)(shade * 238.0f);
            t->pixels[idx + 1] = (unsigned char)(shade * 231.0f);
            t->pixels[idx + 2] = (unsigned char)(shade * 214.0f);
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_marble_rgba -- the district's `marble` material (columns, daises, entablatures).
 * PARENA's courthouse_marble.prn is the authored look; this is the same two ideas: a pale warm base
 * with a slow cloud in it, and a few DARK wandering veins rather than a fine pattern, because value
 * contrast is what reads as expensive at distance in a fixed-function renderer. The vein frequency is
 * a whole number, so the veins wrap across the seam like the grout in the tile above. */
void proctex_make_marble_rgba(ProcTexture *t, int w, int h, uint32_t seed) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    const float veins = 3.0f;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float u = (float)x / (float)w, v = (float)y / (float)h;
            float warp = 0.35f * cosf(6.2831853f * 1.7f * v);          /* bends the veins, keeps them wrapped */
            float phase = veins * u + warp + 0.08f * v;
            float d = phase - floorf(phase) - 0.5f;
            if (d < 0.0f) d = -d;
            float vein = (0.5f - d) / 0.06f;
            if (vein < 0.0f) vein = 0.0f;
            if (vein > 1.0f) vein = 1.0f;
            /* whole-number frequencies: a 1.3 here would make the cloud not meet itself at x=w and put
               a brightness step on every box boundary (caught by the wrap assertion in the test) */
            float cloud = 0.5f * (1.0f + cosf(6.2831853f * (1.0f * u + 1.0f * v)));
            float base = 0.80f + 0.10f * cloud + 0.04f * (hash_2d(x, y, (int)seed) - 0.5f);
            float shade = base * (1.0f - 0.55f * vein);
            t->pixels[idx + 0] = (unsigned char)(shade * 247.0f);
            t->pixels[idx + 1] = (unsigned char)(shade * 242.0f);
            t->pixels[idx + 2] = (unsigned char)(shade * 234.0f);
            t->pixels[idx + 3] = 255;
        }
    }
}

/* proctex_make_wood_variant_rgba -- one board generator for the district's three WOOD SPECIES.
 * PARENA authors each species separately (stdlib/shankpit/textures/wood_{oak,pine,mahogany}.prn) and
 * they differ in exactly three numbers: how many boards across the tile, how many growth rings a board
 * shows, and the species' own colour. That is also what makes "multiple woods with different
 * densities" more than a word in the level file -- the materials carry density 720/580/460 kg/m^3, so
 * this generator is only the LOOK of the three bodies the physics already weighs differently.
 *
 * `planks` <= 0 or `rings` <= 0 falls back to the generic wood's own 5 boards, so a caller cannot make
 * an empty texture by passing nonsense.
 */
void proctex_make_wood_variant_rgba(ProcTexture *t, int w, int h, uint32_t seed,
                                    int planks, int rings,
                                    float tint_r, float tint_g, float tint_b) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    if (planks <= 0) planks = 5;
    if (rings <= 0) rings = 6;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 4u;
            float v = (float)y / (float)h;
            float row = v * (float)planks;
            int plank = (int)row;
            float row_f = row - (float)plank;
            int seam = row_f < 0.05f;
            /* the rings bow toward the ends of the board, which is what makes sawn timber read as
               figured rather than as a printed stripe */
            float bow = 0.10f * cosf(6.2831853f * ((float)x / (float)w));
            float phase = (float)rings * row_f + bow;
            float ring = 0.5f * (1.0f + cosf(6.2831853f * phase));
            float grain = (hash_2d(x, plank, (int)seed) - 0.5f) * 0.06f;
            float base = 0.72f + 0.20f * ring + grain;
            if (base > 1.0f) base = 1.0f;
            if (base < 0.0f) base = 0.0f;
            if (seam) base *= 0.55f;
            t->pixels[idx + 0] = (unsigned char)(base * tint_r * 255.0f);
            t->pixels[idx + 1] = (unsigned char)(base * tint_g * 255.0f);
            t->pixels[idx + 2] = (unsigned char)(base * tint_b * 255.0f);
            t->pixels[idx + 3] = 255;
        }
    }
}

void proc_tex_fill_emily_vibe(ProcTexture *t, float seed, float t_sec) {
    if (!t || !t->pixels) return;

    const float drift_x = t_sec * 0.05f;
    const float drift_y = t_sec * 0.03f;
    const int iseed = (int)(seed * 4096.0f);

    for (int y = 0; y < t->height; ++y) {
        for (int x = 0; x < t->width; ++x) {
            size_t idx = ((size_t)y * (size_t)t->width + (size_t)x) * 4u;
            float u = (float)x / (float)t->width;
            float v = (float)y / (float)t->height;

            float fog = fbm_2d(u * 2.5f + drift_x, v * 2.5f + drift_y, iseed);
            float grain = value_noise_2d(u * 28.0f + drift_x * 5.0f, v * 28.0f + drift_y * 4.0f, iseed + 1009);

            float stripe_n = value_noise_2d((u + v) * 16.0f + t_sec * 0.1f, (v - u) * 8.0f, iseed + 2203);
            float diag = fracf((u * 11.0f + v * 15.0f) + t_sec * 0.08f);
            float glitch = (stripe_n > 0.74f && diag > 0.35f && diag < 0.6f) ? 1.0f : 0.0f;

            float r = 0.05f + 0.10f * fog + 0.05f * grain;
            float g = 0.22f + 0.45f * fog + 0.08f * grain;
            float b = 0.28f + 0.52f * fog + 0.08f * grain;

            r += 0.30f * glitch;
            g += 0.02f * glitch;
            b += 0.22f * glitch;

            if (r > 1.0f) r = 1.0f;
            if (g > 1.0f) g = 1.0f;
            if (b > 1.0f) b = 1.0f;

            t->pixels[idx + 0] = (unsigned char)(r * 255.0f);
            t->pixels[idx + 1] = (unsigned char)(g * 255.0f);
            t->pixels[idx + 2] = (unsigned char)(b * 255.0f);
            t->pixels[idx + 3] = 255;
        }
    }
}

/* ---- the BIG_O city's surfaces (city_look.h draws them) -------------------------------------------------------------
 * Bigger and dirtier than the level defaults above, all tiling. Weathering that must not repeat every few metres is not in
 * here: it is the two `grime` textures, multiplied over everything at a much larger scale. */
static unsigned char city_u8(float v) { return (unsigned char)(v < 0.0f ? 0.0f : v > 255.0f ? 255.0f : v); }
static void city_put(ProcTexture *t, int x, int y, float r, float g, float b) {
    unsigned char *p = &t->pixels[((size_t)y * (size_t)t->width + (size_t)x) * 4u];
    p[0] = city_u8(r); p[1] = city_u8(g); p[2] = city_u8(b); p[3] = 255;
}
static float city_step(float a, float b, float v) {
    float t = (v - a) / (b - a);
    return smoothstep01(t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t);
}

/* running bond, `cols` bricks across (even) and `rows` courses up (even) */
void proctex_make_city_brick_rgba(ProcTexture *t, int w, int h, uint32_t seed, int cols, int rows) {
    if (!t || !t->pixels || t->width != w || t->height != h || cols <= 0 || rows <= 0) return;
    float bw = (float)w / (float)cols, bh = (float)h / (float)rows;   /* a brick, in texels */
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float u = (float)x / (float)w, v = (float)y / (float)h;
        int row = (int)(v * (float)rows);
        float cx = u * (float)cols + ((row & 1) ? 0.5f : 0.0f);
        int col = (int)cx % cols;
        float ex = fracf(cx) * bw, ey = fracf(v * (float)rows) * bh;   /* texels into the brick */
        float wob = value_noise_2d_tiled(u * 64.0f, v * 64.0f, 64, (int)seed + 5) - 0.5f;
        float edge = fminf(fminf(ex, bw - ex), fminf(ey, bh - ey)) + wob * 1.2f;
        float face = city_step(0.7f, 2.1f, edge);
        float a = hash_2d(col, row, (int)seed), b = hash_2d(col, row, (int)seed + 31), k = hash_2d(col, row, (int)seed + 77);
        float grain = hash_2d(x, y, (int)seed + 9) - 0.5f, pit = value_noise_2d_tiled(u * 128.0f, v * 128.0f, 128, (int)seed + 3) - 0.5f;
        float lum = 0.80f + 0.26f * a + 0.14f * pit + 0.10f * grain;
        if (k > 0.96f) lum *= 0.74f;                 /* an overburnt one, here and there */
        if (ey > bh - 3.2f) lum *= 1.08f;            /* its upper edge takes the light, its lower one is in shade */
        if (ey < 3.2f) lum *= 0.86f;
        float br = (146.0f + 14.0f * (b - 0.5f)) * lum, bg = (100.0f + 18.0f * (b - 0.5f)) * lum, bb = (84.0f + 12.0f * (b - 0.5f)) * lum;
        float m = 96.0f + 26.0f * pit + 18.0f * grain;
        city_put(t, x, y, m * 1.02f + (br - m * 1.02f) * face, m * 0.97f + (bg - m * 0.97f) * face, m * 0.90f + (bb - m * 0.90f) * face);
    }
}

/* cast concrete: panels with open joints, the tie holes, pores, rust and water below them */
void proctex_make_city_concrete_rgba(ProcTexture *t, int w, int h, uint32_t seed, int across, int up) {
    if (!t || !t->pixels || t->width != w || t->height != h || across <= 0 || up <= 0) return;
    float pw = (float)w / (float)across, ph = (float)h / (float)up;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float u = (float)x / (float)w, v = (float)y / (float)h;
        int px = (int)((float)x / pw), py = (int)((float)y / ph);
        float ex = (float)x - (float)px * pw, ey = (float)y - (float)py * ph;
        float cloud = fbm_2d_tiled(u * 6.0f, v * 6.0f, 6, (int)seed) / 0.875f - 0.5f;
        float fine = value_noise_2d_tiled(u * 96.0f, v * 96.0f, 96, (int)seed + 11) - 0.5f, grain = hash_2d(x, y, (int)seed + 71) - 0.5f;
        float lum = 1.0f + 0.34f * cloud + 0.10f * fine + 0.07f * grain + 0.10f * (hash_2d(px, py, (int)seed + 2) - 0.5f);
        float run = value_noise_2d_tiled(u * 48.0f, v * 2.0f, 48, (int)seed + 19);      /* water marks: narrow, long, from the joint down */
        lum -= 0.16f * city_step(0.62f, 0.95f, run) * (ey / ph);
        if (value_noise_2d_tiled(u * 128.0f, v * 128.0f, 128, (int)seed + 23) > 0.90f) lum *= 0.84f;   /* pores */
        float joint = fminf(fminf(ex, pw - ex), fminf(ey, ph - ey));
        lum *= 0.52f + 0.48f * city_step(0.2f, 2.2f, joint);
        if (ey > ph - 4.5f && ey < ph - 1.5f) lum *= 1.06f;
        float hx = fabsf(fabsf(ex - pw * 0.5f) - pw * 0.27f), hy = fabsf(fabsf(ey - ph * 0.5f) - ph * 0.27f), hd = sqrtf(hx * hx + hy * hy);
        lum *= 0.45f + 0.55f * city_step(1.6f, 3.2f, hd);
        city_put(t, x, y, 154.0f * lum, 154.0f * lum, 151.0f * lum);
    }
}

/* distance to the nearest edge of a tiling field of cells: the cracks */
static float city_cell_edge(float x, float y, int period, int seed) {
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float d1 = 9.0f, d2 = 9.0f;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        int cx = xi + i, cy = yi + j, wx = ((cx % period) + period) % period, wy = ((cy % period) + period) % period;
        float dx = (float)cx + 0.15f + 0.7f * hash_2d(wx, wy, seed) - x, dy = (float)cy + 0.15f + 0.7f * hash_2d(wx, wy, seed + 1) - y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
    }
    return d2 - d1;
}

/* asphalt (slabs = 0), or a pavement of `slabs` flags across; both cracked */
void proctex_make_city_ground_rgba(ProcTexture *t, int w, int h, uint32_t seed, int slabs) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float u = (float)x / (float)w, v = (float)y / (float)h;
        float wx = value_noise_2d_tiled(u * 16.0f, v * 16.0f, 16, (int)seed + 41) - 0.5f, wy = value_noise_2d_tiled(u * 16.0f, v * 16.0f, 16, (int)seed + 42) - 0.5f;
        float jx = value_noise_2d_tiled(u * 64.0f, v * 64.0f, 64, (int)seed + 43) - 0.5f, jy = value_noise_2d_tiled(u * 64.0f, v * 64.0f, 64, (int)seed + 44) - 0.5f;
        float cloud = fbm_2d_tiled(u * 5.0f, v * 5.0f, 5, (int)seed) / 0.875f - 0.5f;
        float grain = hash_2d(x, y, (int)seed + 71) - 0.5f, chip = hash_2d(x / 2, y / 2, (int)seed + 72);
        float lum = 1.0f + 0.22f * cloud + (slabs ? 0.12f : 0.24f) * grain;
        if (!slabs && chip > 0.93f) lum *= 1.22f;      /* stones in the tar */
        if (!slabs && chip < 0.06f) lum *= 0.80f;
        /* a few long cracks, and crazing where the surface has given way */
        float big = city_cell_edge(u * 3.0f + wx * 0.7f + jx * 0.07f, v * 3.0f + wy * 0.7f + jy * 0.07f, 3, (int)seed + 50);
        float where = value_noise_2d_tiled(u * 5.0f, v * 5.0f, 5, (int)seed + 61);
        float crack = 0.6f * (1.0f - city_step(0.002f, 0.010f, big)) * city_step(0.62f, 0.74f, where);
        float net = city_cell_edge(u * 14.0f + wx * 1.2f + jx * 0.12f, v * 14.0f + wy * 1.2f + jy * 0.12f, 14, (int)seed + 52);
        float give = value_noise_2d_tiled(u * 4.0f, v * 4.0f, 4, (int)seed + 62);
        float craze = (1.0f - city_step(0.01f, 0.06f, net)) * 0.6f * city_step(slabs ? 0.82f : 0.74f, 0.90f, give);
        float open = crack > craze ? crack : craze;
        if (slabs) {
            float sw = (float)w / (float)slabs, ex = fmodf((float)x, sw), ey = fmodf((float)y, sw);
            float joint = fminf(fminf(ex, sw - ex), fminf(ey, sw - ey));
            lum *= 0.62f + 0.38f * city_step(0.3f, 2.4f, joint);
            lum *= 1.0f + 0.14f * (hash_2d((int)((float)x / sw), (int)((float)y / sw), (int)seed + 8) - 0.5f);
        }
        lum *= 1.0f - 0.50f * open;
        if (slabs) city_put(t, x, y, 150.0f * lum, 149.0f * lum, 145.0f * lum);
        else       city_put(t, x, y, 112.0f * lum, 112.0f * lum, 113.0f * lum);
    }
}

/* painted steel siding, near white so a tint gives it its colour: `ribs` across, `sheets` up, rust at the laps and screws */
void proctex_make_city_siding_rgba(ProcTexture *t, int w, int h, uint32_t seed, int ribs, int sheets) {
    if (!t || !t->pixels || t->width != w || t->height != h || ribs <= 0 || sheets <= 0) return;
    float rw = (float)w / (float)ribs, sh = (float)h / (float)sheets;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float u = (float)x / (float)w, v = (float)y / (float)h, r = fmodf((float)x, rw) / rw, ey = fmodf((float)y, sh);
        float cloud = fbm_2d_tiled(u * 5.0f, v * 5.0f, 5, (int)seed) / 0.875f, fine = value_noise_2d_tiled(u * 96.0f, v * 96.0f, 96, (int)seed + 11) - 0.5f;
        float grain = hash_2d(x, y, (int)seed + 71) - 0.5f, lum = r < 0.42f ? 1.0f : r < 0.56f ? 0.66f : r < 0.88f ? 0.84f : 1.12f;   /* crest, shaded side, pan, lit side */
        lum *= 0.90f + 0.20f * cloud + 0.05f * fine + 0.05f * grain;
        if (ey > sh - 2.5f) lum *= 0.55f;
        float down = 1.0f - ey / sh;                                                    /* 0 at the lap above, 1 at the sheet's foot */
        float run = value_noise_2d_tiled(u * 32.0f, v * 2.0f, 32, (int)seed + 19), patch = fbm_2d_tiled(u * 9.0f, v * 9.0f, 9, (int)seed + 33) / 0.875f;
        float rust = city_step(0.62f, 0.92f, run) * (1.0f - city_step(0.02f, 0.30f, down)) * 0.7f; (void)patch;
        if (rust > 0.9f) rust = 0.9f;
        float pr = 200.0f * lum, pg = 202.0f * lum, pb = 204.0f * lum, k = 0.55f + 0.6f * lum;
        city_put(t, x, y, pr + (124.0f * k - pr) * rust, pg + (76.0f * k - pg) * rust, pb + (50.0f * k - pb) * rust);
    }
}

/* a yard: 0 a lawn nobody has cut, 1 painted boards one over the next, 2 shingles in rows, 3 stucco. All but the lawn are near white: a tint gives the colour */
void proctex_make_city_yard_rgba(ProcTexture *t, int w, int h, uint32_t seed, int kind) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float u = (float)x / (float)w, v = (float)y / (float)h;
        float cloud = fbm_2d_tiled(u * 5.0f, v * 5.0f, 5, (int)seed) / 0.875f, grain = hash_2d(x, y, (int)seed + 71) - 0.5f;
        if (kind == 0) {
            float blade = hash_2d(x, y / 3, (int)seed + 5) - 0.5f, tuft = value_noise_2d_tiled(u * 40.0f, v * 40.0f, 40, (int)seed + 9), bare = city_step(0.66f, 0.80f, fbm_2d_tiled(u * 7.0f, v * 7.0f, 7, (int)seed + 33) / 0.875f);
            float lum = 0.78f + 0.34f * cloud + 0.20f * blade + 0.16f * (tuft - 0.5f), dry = value_noise_2d_tiled(u * 9.0f, v * 9.0f, 9, (int)seed + 21);
            float r = (104.0f + 34.0f * dry) * lum, g = (142.0f + 8.0f * dry) * lum, b = 62.0f * lum, d = 0.86f + 0.2f * grain;
            city_put(t, x, y, r + (142.0f * d - r) * bare, g + (118.0f * d - g) * bare, b + (82.0f * d - b) * bare);
        } else if (kind == 1) {
            float bh = (float)h / 12.0f, ey = fmodf((float)y, bh); int row = (int)((float)y / bh);
            float wood = value_noise_2d_tiled(u * 8.0f, v * 160.0f, 160, (int)seed + 3) - 0.5f, lum = 0.94f + 0.10f * (hash_2d(row, 1, (int)seed) - 0.5f) + 0.10f * wood + 0.10f * (cloud - 0.5f) + 0.03f * grain;
            if (ey > bh - 3.0f) lum *= 0.62f;                                    /* in the shade of the board above */
            else if (ey < 2.0f) lum *= 1.07f;
            int joint = (int)(hash_2d(row, 7, (int)seed) * (float)w); if (x == joint || x == (joint + w / 2) % w) lum *= 0.74f;
            float peel = city_step(0.72f, 0.80f, fbm_2d_tiled(u * 11.0f, v * 11.0f, 11, (int)seed + 40) / 0.875f) * 0.55f;   /* and the paint coming off */
            city_put(t, x, y, 236.0f * lum + (168.0f - 236.0f) * peel, 236.0f * lum + (150.0f - 236.0f) * peel, 234.0f * lum + (128.0f - 234.0f) * peel);
        } else if (kind == 3) {
            float lump = value_noise_2d_tiled(u * 60.0f, v * 60.0f, 60, (int)seed + 3) - 0.5f, stain = city_step(0.56f, 0.86f, fbm_2d_tiled(u * 6.0f, v * 6.0f, 6, (int)seed + 14) / 0.875f);
            float lum = 0.95f + 0.10f * (cloud - 0.5f) + 0.07f * lump + 0.05f * grain - 0.16f * stain;
            city_put(t, x, y, 236.0f * lum, 235.0f * lum, 230.0f * lum);
        } else {
            float rh = (float)h / 16.0f, ey = fmodf((float)y, rh); int row = (int)((float)y / rh); float sw = (float)w / 14.0f, xx = (float)x + (row & 1 ? sw * 0.5f : 0.0f); int col = (int)(xx / sw) % 14;
            float ex = fmodf(xx, sw), one = hash_2d(col, row, (int)seed), lum = 0.80f + 0.30f * one + 0.14f * (cloud - 0.5f) + 0.12f * grain, low = 2.0f * hash_2d(col, row, (int)seed + 4);
            if (ey < 2.5f + low) lum *= 0.55f;
            if (ex < 1.6f) lum *= 0.62f;
            city_put(t, x, y, 214.0f * lum, 212.0f * lum, 208.0f * lum);
        }
    }
}

void proctex_make_city_facade_rgba(ProcTexture *t, int w, int h, uint32_t seed, int kind, int lit) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float u = (float)x / (float)w * 4.0f, v = (float)y / (float)h * 4.0f, r = 0, g = 0, b = 0, a = 0;      /* v goes up the wall */
        int col, row = (int)v; float fv = v - (float)row, fu, grain = hash_2d(x, y, (int)seed + 71) - 0.5f;
        if (kind == 0) {        /* two sashes to a bay */
            col = (int)(u * 2.0f); fu = u * 2.0f - (float)col; float deal = hash_2d(col, row, (int)seed), deal2 = hash_2d(col, row, (int)seed + 9);
            float dx = fabsf(fu - 0.5f), y0 = 0.17f, y1 = 0.80f;
            int in = dx < 0.27f && fv > y0 && fv < y1, frame = dx < 0.33f && fv > y0 - 0.02f && fv < y1 + 0.03f, sill = dx < 0.38f && fv > y0 - 0.07f && fv <= y0 - 0.02f, head = dx < 0.40f && fv >= y1 + 0.03f && fv < y1 + 0.11f;
            int bar = in && (fabsf(fv - 0.49f) < 0.018f || dx < 0.018f);
            if (in && !bar) {
                float up = (fv - y0) / (y1 - y0), sky = up > 0.52f ? 0.30f + 0.35f * up : 0.10f; r = 34 + 92 * sky; g = 44 + 116 * sky; b = 54 + 128 * sky; a = 255;
                if (deal2 < 0.34f && up > 0.55f + 0.35f * deal) { r = 206; g = 196; b = 172; }          /* a blind, part of the way down */
                if (deal > 0.93f) { r = 120 + 12 * grain; g = 92; b = 60; }                             /* boards */
                if (lit) { if (deal < 0.36f && deal <= 0.93f) { float k = 0.75f + 0.25f * up; r = 255 * k; g = (deal2 < 0.3f ? 232 : 196) * k; b = (deal2 < 0.3f ? 200 : 118) * k; } else r = g = b = 0; }
            } else if (frame) { r = 226; g = 222; b = 210; a = 255; }
            else if (sill || head) { float k = 0.86f + 0.2f * grain; r = 206 * k; g = 200 * k; b = 186 * k; a = 255; if (sill && fv < y0 - 0.055f) { r *= 0.6f; g *= 0.6f; b *= 0.6f; } }
            else if (fv >= y0 - 0.14f && fv < y0 - 0.07f && dx < 0.38f) { r = g = b = 20; a = 90; }     /* the shade under the sill */
            if (lit && !(in && !bar)) { r = g = b = 0; a = 255; }
            if (lit) a = 255;
        } else {                /* mullions, a pane a third of a bay wide, a band at each floor */
            col = (int)(u * 3.0f); fu = u * 3.0f - (float)col; float deal = hash_2d(col, row, (int)seed), cloud = fbm_2d_tiled((float)x / (float)w * 5.0f, (float)y / (float)h * 5.0f, 5, (int)seed + 3) / 0.875f;
            float k = 0.22f + 0.40f * cloud + 0.14f * (deal - 0.5f) + 0.20f * fv, blue = 1.0f; a = 255;      /* the sky in it, a different piece in each pane */
            if (fv < 0.16f) { k = 0.34f + 0.04f * grain; blue = 0; }                         /* the floor behind it */
            if (fu < 0.07f || fu > 0.965f) { k = 0.80f; blue = 0; }
            if (fv < 0.02f || (fv > 0.155f && fv < 0.18f)) { k = 0.80f; blue = 0; }
            r = (232 - 26 * blue) * k; g = (240 + 6 * blue) * k; b = (244 + 22 * blue) * k;
            if (lit) { int in = fv > 0.18f && fu >= 0.07f && fu <= 0.965f; if (in && hash_2d(col / 2, row, (int)seed + 5) < 0.30f) { float q = 0.55f + 0.45f * fv; r = 250 * q; g = 222 * q; b = 158 * q; } else r = g = b = 0; }
        }
        unsigned char *p = &t->pixels[((size_t)y * (size_t)w + (size_t)x) * 4u];
        p[0] = city_u8(r); p[1] = city_u8(g); p[2] = city_u8(b); p[3] = city_u8(a);
    }
}

/* What years do, to lay over the rest: soot and rust in colour, alpha = how much of the wall is left behind it (premultiplied,
 * so one pass both darkens and colours). It repeats every 60 units or so, shifted and mirrored from one building to the next. */
void proctex_make_city_weather_rgba(ProcTexture *t, int w, int h, uint32_t seed, int kind) {
    if (!t || !t->pixels || t->width != w || t->height != h) return;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float u = (float)x / (float)w, v = (float)y / (float)h, r = 0.05f, g = 0.05f, b = 0.055f;
        float blot = fbm_2d_tiled(u * 4.0f, v * 4.0f, 4, (int)seed) / 0.875f, small = fbm_2d_tiled(u * 16.0f, v * 16.0f, 16, (int)seed + 9) / 0.875f;
        float a = 0.36f * city_step(0.36f, 0.80f, blot) + 0.12f * city_step(0.45f, 0.85f, small);
        if (kind == 0) {
            a += 0.22f * city_step(0.55f, 0.95f, value_noise_2d_tiled(u * 40.0f, v * 2.0f, 40, (int)seed + 21)) + 0.10f * city_step(0.6f, 0.95f, value_noise_2d_tiled(u * 96.0f, v * 4.0f, 96, (int)seed + 22));
            float crack = city_step(0.55f, 0.68f, value_noise_2d_tiled(u * 4.0f, v * 4.0f, 4, (int)seed + 61));
            if (0.75f * crack > a) {                                   /* there could be one here: go and look */
                float wx = value_noise_2d_tiled(u * 16.0f, v * 16.0f, 16, (int)seed + 41) - 0.5f, wy = value_noise_2d_tiled(u * 16.0f, v * 16.0f, 16, (int)seed + 42) - 0.5f;
                crack *= 1.0f - city_step(0.002f, 0.018f, city_cell_edge(u * 3.0f + wx * 0.6f, v * 3.0f + wy * 0.6f, 3, (int)seed + 50));
                if (0.75f * crack > a) a = 0.75f * crack;
            }
        } else if (kind == 1) {
            float e = 0.10f * (value_noise_2d_tiled(u * 64.0f, v * 64.0f, 64, (int)seed + 5) - 0.5f), where = fbm_2d_tiled(u * 7.0f, v * 7.0f, 7, (int)seed + 33) / 0.875f + e;
            float drip = 0.0f;                                         /* it runs down from where it has eaten through */
            const float streak = city_step(0.40f, 0.62f, value_noise_2d_tiled(u * 80.0f, v * 3.0f, 80, (int)seed + 8)), jog = value_noise_2d_tiled(u * 90.0f, 0.5f, 90, (int)seed + 7) * 1.6f;
            for (int k = 1; k <= 5 && drip <= 0.0f && streak > 0.0f && where < 0.70f; k++) { float vv = v + 0.016f * (float)k * (0.4f + jog); vv -= floorf(vv); if (fbm_2d_tiled(u * 7.0f, vv * 7.0f, 7, (int)seed + 33) / 0.875f + e > 0.665f) drip = 1.0f - 0.17f * (float)k; }
            float rust = city_step(0.60f, 0.70f, where), run = 0.55f * drip * streak;
            float k = rust > run ? rust : run, deep = city_step(0.70f, 0.80f, where);
            if (k > 0.0f) { float l = 0.85f + 0.3f * small; r = (0.05f * a + (0.45f - 0.22f * deep) * l * k) / (a + k); g = (0.05f * a + (0.24f - 0.12f * deep) * l * k) / (a + k); b = (0.055f * a + (0.14f - 0.06f * deep) * l * k) / (a + k); a = a * (1.0f - k) + 0.88f * k; }
        } else {
            a *= 0.62f;
            float where = value_noise_2d_tiled(u * 6.0f, v * 6.0f, 6, (int)seed + 61), crack = city_step(0.46f, 0.66f, where);
            if (0.72f * crack > a) {
                float wx = value_noise_2d_tiled(u * 12.0f, v * 12.0f, 12, (int)seed + 41) - 0.5f, wy = value_noise_2d_tiled(u * 12.0f, v * 12.0f, 12, (int)seed + 42) - 0.5f;
                float jx = value_noise_2d_tiled(u * 60.0f, v * 60.0f, 60, (int)seed + 43) - 0.5f, jy = value_noise_2d_tiled(u * 60.0f, v * 60.0f, 60, (int)seed + 44) - 0.5f;
                crack *= 1.0f - city_step(0.001f, 0.006f + 0.010f * where, city_cell_edge(u * 5.0f + wx * 0.8f + jx * 0.06f, v * 5.0f + wy * 0.8f + jy * 0.06f, 5, (int)seed + 50));
                if (0.72f * crack > a) a = 0.72f * crack;
            }
        }
        if (a > 0.95f) a = 0.95f;
        unsigned char *p = &t->pixels[((size_t)y * (size_t)w + (size_t)x) * 4u];
        p[0] = city_u8(255.0f * r * a); p[1] = city_u8(255.0f * g * a); p[2] = city_u8(255.0f * b * a); p[3] = city_u8(255.0f * a);
    }
}
