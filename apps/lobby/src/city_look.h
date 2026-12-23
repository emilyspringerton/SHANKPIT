/* city_look.h -- what BIG_O's city is made of: brick, cast concrete, asphalt and pavement, and the years on them.
 *
 * Drawing only. Nothing here adds a box, moves one or changes what stops a bullet or a foot: the city is still
 * packages/world/bigo_city.c, and its boxes are the same. draw_map asks city_look_surface() what a box is and city_look_base()
 * for its texture; city_look_decor() then goes over the finished walls and streets once more with
 *   - grime, a multiplier that repeats every 70 units where the bricks repeat every 12, so no wall looks tiled
 *   - soot at a wall's foot and under its coping, and the shade it throws on the pavement beside it
 *   - a coping and a plinth on the big plain buildings (0.45 units proud of the wall, so they read and are never in the way)
 *   - road paint, worn.
 * Fixed-function GL, so it is the same under gl4es. Textures: packages/render/proc_tex.c, made at start-up.
 */
#ifndef CITY_LOOK_H
#define CITY_LOOK_H

enum { CITY_NOT = 0, CITY_BRICK, CITY_CONCRETE, CITY_ASPHALT, CITY_PAVEMENT, CITY_SIDING };

static ProcTexture g_city_brick_tex, g_city_concrete_tex, g_city_asphalt_tex, g_city_pavement_tex, g_city_siding_tex, g_city_wall_grime_tex, g_city_ground_grime_tex;
static int g_city_look_ready = 0;

static int city_look_texture(ProcTexture *t) {
    enum { N = 512 };
    return proc_tex_create(t, N, N);
}
static void city_look_init(void) {
    if (g_city_look_ready) return;
    g_city_look_ready = -1;
    if (!city_look_texture(&g_city_brick_tex) || !city_look_texture(&g_city_concrete_tex) || !city_look_texture(&g_city_asphalt_tex) ||
        !city_look_texture(&g_city_pavement_tex) || !city_look_texture(&g_city_siding_tex) || !city_look_texture(&g_city_wall_grime_tex) || !city_look_texture(&g_city_ground_grime_tex)) return;
    proctex_make_city_brick_rgba(&g_city_brick_tex, 512, 512, 0x8823u, 12, 32);
    proctex_make_city_concrete_rgba(&g_city_concrete_tex, 512, 512, 0x1177u, 2, 3);
    proctex_make_city_ground_rgba(&g_city_asphalt_tex, 512, 512, 0x5117u, 0);
    proctex_make_city_ground_rgba(&g_city_pavement_tex, 512, 512, 0x6228u, 4);
    proctex_make_city_siding_rgba(&g_city_siding_tex, 512, 512, 0x5511u, 16, 2);
    proctex_make_city_grime_rgba(&g_city_wall_grime_tex, 512, 512, 0x2b31u, 0);
    proctex_make_city_grime_rgba(&g_city_ground_grime_tex, 512, 512, 0x3c05u, 1);
    ProcTexture *all[] = { &g_city_brick_tex, &g_city_concrete_tex, &g_city_asphalt_tex, &g_city_pavement_tex, &g_city_siding_tex, &g_city_wall_grime_tex, &g_city_ground_grime_tex };
    for (int i = 0; i < 7; i++) { proc_tex_upload(all[i]); free(all[i]->pixels); all[i]->pixels = NULL; }
    g_city_look_ready = 1;
}

static int city_look_is_ground(const Box *b) { return b->y - b->h * 0.5f < -29.0f && b->w > 20.0f && b->d > 20.0f; }   /* bigo_city.c GROUND_BOTTOM */

/* what box i of the level is; CITY_NOT = it keeps the level materials it has */
static int city_look_surface(int i, const Box *b, const BoxOrient *bo) {
    if (!g_bigo_active || g_city_look_ready != 1 || phys_scene_id != SCENE_CUSTOM_LEVEL || i >= CUSTOM_LEVEL_SLOT_CAP) return CITY_NOT;
    int mi = g_custom_level_material_idx[i];
    const char *m = mi >= 0 && mi < g_custom_level_material_count ? g_custom_level_material_name[mi] : "";
    if (!strcmp(m, "brick")) return CITY_BRICK;
    if (!strcmp(m, "plaster")) return CITY_CONCRETE;
    if (!strcmp(m, "metal") && !bo && b->w > 10.0f && b->d > 10.0f && b->h > 6.0f) return CITY_SIDING;   /* warehouses and containers, not railings */
    if (strcmp(m, "concrete")) return CITY_NOT;
    float y;
    if (bo) return bo->ramp && b->w > 20.0f && bigo_city_street_y(&g_bigo_city, b->x, b->z, &y) ? CITY_ASPHALT : CITY_CONCRETE;
    if (!city_look_is_ground(b)) return CITY_CONCRETE;
    if (bigo_city_street_y(&g_bigo_city, b->x, b->z, &y)) return CITY_ASPHALT;
    return bigo_city_district_of(&g_bigo_city, bigo_city_block_of(&g_bigo_city, b->x), bigo_city_block_of(&g_bigo_city, b->z)) == BIGO_DISTRICT_PARK ? CITY_ASPHALT : CITY_PAVEMENT;
}

/* its texture, how many times it repeats in a unit, and its tint: a little different from one building to the next */
static GLuint city_look_base(int kind, int i, const Box *b, float *density, float rgb[3]) {
    float v = 0.5f + 0.5f * sinf(b->x * 0.137f + b->z * 0.091f), w = 0.5f + 0.5f * sinf(b->x * 0.071f - b->z * 0.113f + 1.7f);
    float k = 0.86f + 0.16f * v;
    rgb[0] = k; rgb[1] = k; rgb[2] = k;
    switch (kind) {
    case CITY_BRICK:    *density = 1.0f / 12.0f; rgb[1] = k * (0.95f + 0.08f * w); rgb[2] = k * (0.95f + 0.12f * w); return g_city_brick_tex.tex_id;
    case CITY_ASPHALT:  *density = 1.0f / 20.0f; rgb[0] = rgb[1] = 0.94f; rgb[2] = 0.95f; return g_city_asphalt_tex.tex_id;
    case CITY_PAVEMENT: *density = 1.0f / 18.0f; rgb[0] = rgb[1] = rgb[2] = 0.90f; return g_city_pavement_tex.tex_id;
    case CITY_SIDING:   *density = 1.0f / 16.0f;   /* the colour the city gave it: slate warehouses; red, blue and green containers */
        rgb[0] = 0.30f + g_custom_level_r[i]; rgb[1] = 0.30f + g_custom_level_g[i]; rgb[2] = 0.30f + g_custom_level_b[i];
        return g_city_siding_tex.tex_id;
    default:            *density = 1.0f / 16.0f; rgb[2] = k * (0.98f + 0.05f * w); return g_city_concrete_tex.tex_id;
    }
}

/* ---- the second look over it ---------------------------------------------------------------------------------------- */
#define CITY_LOOK_MAX 2100
typedef struct { short i; unsigned char kind, ground, tall, broken, faces; Box b; float dist, foot; } CityLookBox;   /* faces: which sides may wear a plinth (bit per face) */

typedef struct { const RetroLightingState *l; float lit[5][3]; } CityLookLight;   /* top, +z, -z, -x, +x */
static void city_look_color(const CityLookLight *L, int face, float k, float dist) {
    float r = L->lit[face][0] * k, g = L->lit[face][1] * k, b = L->lit[face][2] * k;
    retro_apply_fog_rgb(&r, &g, &b, L->l, dist);
    glColor3f(r, g, b);
}

/* a wall face as a quad between two heights: face 1 +z, 2 -z, 3 -x, 4 +x. o = how far out of the wall; u, v = texture units a unit */
static void city_look_wall(const Box *b, int face, float y0, float y1, float o, float du, float dv, const float c0[4], const float c1[4]) {
    float x0 = b->x - b->w * 0.5f - o, x1 = b->x + b->w * 0.5f + o, z0 = b->z - b->d * 0.5f - o, z1 = b->z + b->d * 0.5f + o;
    float ax, az, bx, bz;
    if (face == 1)      { ax = x0; az = z1; bx = x1; bz = z1; }
    else if (face == 2) { ax = x1; az = z0; bx = x0; bz = z0; }
    else if (face == 3) { ax = x0; az = z0; bx = x0; bz = z1; }
    else                { ax = x1; az = z1; bx = x1; bz = z0; }
    float ua = (face <= 2 ? ax : az) * du, ub = (face <= 2 ? bx : bz) * du;
    if (c0) glColor4fv(c0);
    glTexCoord2f(ua, y0 * dv); glVertex3f(ax, y0, az); glTexCoord2f(ub, y0 * dv); glVertex3f(bx, y0, bz);
    if (c1) glColor4fv(c1);
    glTexCoord2f(ub, y1 * dv); glVertex3f(bx, y1, bz); glTexCoord2f(ua, y1 * dv); glVertex3f(ax, y1, az);
}
static void city_look_flat(float x0, float z0, float x1, float z1, float y, float d) {
    glTexCoord2f(x0 * d, z1 * d); glVertex3f(x0, y, z1); glTexCoord2f(x1 * d, z1 * d); glVertex3f(x1, y, z1);
    glTexCoord2f(x1 * d, z0 * d); glVertex3f(x1, y, z0); glTexCoord2f(x0 * d, z0 * d); glVertex3f(x0, y, z0);
}
static int city_look_faces(const Box *b, int face, const float *cam) {   /* can the camera see this side? */
    return face == 1 ? cam[2] > b->z + b->d * 0.5f : face == 2 ? cam[2] < b->z - b->d * 0.5f : face == 3 ? cam[0] < b->x - b->w * 0.5f : cam[0] > b->x + b->w * 0.5f;
}
/* a band round a building: its sides (a bit per face), and its upper face when it goes all the way round */
static void city_look_band(const Box *b, float y0, float y1, float o, int faces, const CityLookLight *L, float k, float dist, const float *cam) {
    for (int f = 1; f <= 4; f++) if ((faces & (1 << f)) && city_look_faces(b, f, cam)) { city_look_color(L, f, k, dist); city_look_wall(b, f, y0, y1, o, 1.0f / 16.0f, 1.0f / 16.0f, NULL, NULL); }
    if (cam[1] <= y1 || faces != 0x1E) return;
    float x0 = b->x - b->w * 0.5f, x1 = b->x + b->w * 0.5f, z0 = b->z - b->d * 0.5f, z1 = b->z + b->d * 0.5f, in = 1.4f, d = 1.0f / 16.0f;
    city_look_color(L, 0, k, dist);
    city_look_flat(x0 - o, z0 - o, x1 + o, z0 + in, y1, d); city_look_flat(x0 - o, z1 - in, x1 + o, z1 + o, y1, d);
    city_look_flat(x0 - o, z0 + in, x0 + in, z1 - in, y1, d); city_look_flat(x1 - in, z0 + in, x1 + o, z1 - in, y1, d);
}
/* paint: the grime texture's own holes are where it has worn off */
static void city_look_paint(float x0, float z0, float x1, float z1, float y, float a) {
    glColor4f(0.80f, 0.79f, 0.74f, a);
    city_look_flat(x0, z0, x1, z1, y, 1.0f / 9.0f);
}

static void city_look_decor(const RetroLightingState *lighting, const float *cam) {
    static CityLookBox list[CITY_LOOK_MAX];
    const float reach = 420.0f;
    int n = 0;
    if (!g_bigo_active || g_city_look_ready != 1 || phys_scene_id != SCENE_CUSTOM_LEVEL) return;
    for (int i = 1; i < map_count && i < CUSTOM_LEVEL_SLOT_CAP && n < CITY_LOOK_MAX; i++) {
        /* A wall that has been shot through is hidden and drawn as pieces. It keeps its coping, from the shape it had; the pieces
           that still stand at its foot, in its face, keep their stretch of plinth and soot. */
        const int piece = i > g_custom_level_authored, broken = g_custom_level_hidden[i] != 0;
        const Box *b = broken ? &g_custom_level_orig_geo[i] : &map_geo[i];
        if (phys_box_orient(i)) continue;
        int kind = city_look_surface(i, b, NULL);
        if (!kind) continue;
        float dx = fabsf(cam[0] - b->x) - b->w * 0.5f, dz = fabsf(cam[2] - b->z) - b->d * 0.5f;
        if (dx < 0.0f) dx = 0.0f;
        if (dz < 0.0f) dz = 0.0f;
        float dist = sqrtf(dx * dx + dz * dz);
        int ground = city_look_is_ground(b);
        CityLookBox *q = &list[n];
        q->tall = (unsigned char)(!ground && !piece && b->w > 22.0f && b->d > 22.0f && b->h > 12.0f);
        q->faces = q->tall && !broken ? 0x1E : 0;
        q->foot = b->y - b->h * 0.5f;
        if (piece) {
            const float *o = g_custom_level_uv_off[i];   /* from the wall's middle to this piece's */
            Box w = { 0 };
            for (int k = 1; k <= g_custom_level_authored; k++) {
                const Box *g = &g_custom_level_orig_geo[k];
                if (g_custom_level_hidden[k] && fabsf(g->x + o[0] - b->x) < 0.05f && fabsf(g->y + o[1] - b->y) < 0.05f && fabsf(g->z + o[2] - b->z) < 0.05f) { w = *g; break; }
            }
            if (w.w > 22.0f && w.d > 22.0f && w.h > 12.0f) {
                q->foot = w.y - w.h * 0.5f;
                if (fabsf(b->z + b->d * 0.5f - w.z - w.d * 0.5f) < 0.05f) q->faces |= 1 << 1;
                if (fabsf(b->z - b->d * 0.5f - w.z + w.d * 0.5f) < 0.05f) q->faces |= 1 << 2;
                if (fabsf(b->x - b->w * 0.5f - w.x + w.w * 0.5f) < 0.05f) q->faces |= 1 << 3;
                if (fabsf(b->x + b->w * 0.5f - w.x - w.w * 0.5f) < 0.05f) q->faces |= 1 << 4;
            }
        }
        if (dist > reach || (broken && !q->tall) || (!ground && !q->faces && !broken && (b->h < 5.0f || (b->w < 6.0f && b->d < 6.0f)))) continue;
        q->i = (short)i; q->b = *b; q->kind = (unsigned char)kind; q->ground = (unsigned char)ground; q->broken = (unsigned char)broken; q->dist = dist;
        n++;
    }
    CityLookLight L; L.l = lighting;
    retro_eval_brush_lighting_rgb(lighting, 0.0f, 1.0f, 0.0f, 0.72f, &L.lit[0][0], &L.lit[0][1], &L.lit[0][2]);
    retro_eval_brush_lighting_rgb(lighting, 0.0f, 0.0f, 1.0f, 0.64f, &L.lit[1][0], &L.lit[1][1], &L.lit[1][2]);
    retro_eval_brush_lighting_rgb(lighting, 0.0f, 0.0f, -1.0f, 0.62f, &L.lit[2][0], &L.lit[2][1], &L.lit[2][2]);
    retro_eval_brush_lighting_rgb(lighting, -1.0f, 0.0f, 0.0f, 0.60f, &L.lit[3][0], &L.lit[3][1], &L.lit[3][2]);
    retro_eval_brush_lighting_rgb(lighting, 1.0f, 0.0f, 0.0f, 0.60f, &L.lit[4][0], &L.lit[4][1], &L.lit[4][2]);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_POLYGON_BIT | GL_CURRENT_BIT);
    glDisable(GL_CULL_FACE); glDisable(GL_LIGHTING);
    glEnable(GL_TEXTURE_2D);
    glDepthFunc(GL_LEQUAL);

    /* copings and plinths: solid */
    glDisable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D, g_city_concrete_tex.tex_id);
    glBegin(GL_QUADS);
    for (int j = 0; j < n; j++) {
        const Box *b = &list[j].b;
        if (list[j].tall) city_look_band(b, b->y + b->h * 0.5f - 1.5f, b->y + b->h * 0.5f + 0.12f, 0.45f, 0x1E, &L, list[j].kind == CITY_BRICK ? 0.82f : 0.70f, list[j].dist, cam);
        float y0 = b->y - b->h * 0.5f, y1 = b->y + b->h * 0.5f, up = list[j].foot + 2.2f;
        if (list[j].faces && y0 < up - 0.05f) city_look_band(b, y0, y1 < up ? y1 : up, 0.30f, list[j].faces, &L, 0.56f, list[j].dist, cam);
    }
    glEnd();

    /* everything from here multiplies what is there: dst * (1 - a + a * texture) */
    glEnable(GL_BLEND); glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f, -2.0f);
    glBlendFunc(GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA);
    for (int ground = 0; ground <= 1; ground++) {
        glBindTexture(GL_TEXTURE_2D, ground ? g_city_ground_grime_tex.tex_id : g_city_wall_grime_tex.tex_id);
        glBegin(GL_QUADS);
        for (int j = 0; j < n; j++) {
            if (list[j].ground != ground || list[j].broken) continue;
            const Box *b = &list[j].b;
            float k = 1.0f - list[j].dist / reach;            /* the haze takes it */
            k *= ground ? 0.60f : list[j].kind == CITY_BRICK ? 0.72f : 0.62f;
            float c[4] = { k, k, k, k };
            if (ground) { glColor4fv(c); city_look_flat(b->x - b->w * 0.5f, b->z - b->d * 0.5f, b->x + b->w * 0.5f, b->z + b->d * 0.5f, b->y + b->h * 0.5f, 1.0f / 83.0f); }
            else for (int f = 1; f <= 4; f++) if (city_look_faces(b, f, cam)) city_look_wall(b, f, b->y - b->h * 0.5f, b->y + b->h * 0.5f, 0.0f, 1.0f / 71.0f, 1.0f / 57.0f, c, c);
        }
        glEnd();
    }

    /* soot and shade: plain black, more or less of it */
    glDisable(GL_TEXTURE_2D);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glShadeModel(GL_SMOOTH);
    glBegin(GL_QUADS);
    for (int j = 0; j < n; j++) {
        const Box *b = &list[j].b;
        const float k = 1.0f - list[j].dist / reach, none[4] = { 0, 0, 0, 0 }, lip[4] = { 0, 0, 0, 0.42f * k }, shade[4] = { 0, 0, 0, 0.50f * k };
        const float foot = list[j].foot, top = b->y + b->h * 0.5f, lo = foot + 2.2f, hi = foot + 14.0f;   /* soot: from lo, gone at hi */
        float y0 = b->y - b->h * 0.5f, y1 = top;
        if (y0 < lo) y0 = lo;
        if (y1 > hi) y1 = hi;
        const float s0[4] = { 0.02f, 0.02f, 0.03f, 0.46f * k * (hi - y0) / (hi - lo) }, s1[4] = { 0.02f, 0.02f, 0.03f, 0.46f * k * (hi - y1) / (hi - lo) };
        for (int f = 1; f <= 4; f++) if (city_look_faces(b, f, cam)) {
            if ((list[j].faces & (1 << f)) && y1 > y0) city_look_wall(b, f, y0, y1, 0.0f, 0, 0, s0, s1);
            if (list[j].tall && !list[j].broken) city_look_wall(b, f, top - 5.0f, top - 1.5f, 0.0f, 0, 0, none, lip);
        }
        if (!list[j].tall) continue;
        float o = 0.3f, r = 7.0f, x0 = b->x - b->w * 0.5f - o, x1 = b->x + b->w * 0.5f + o, z0 = b->z - b->d * 0.5f - o, z1 = b->z + b->d * 0.5f + o, y = foot + 0.02f;
        float ring[5][4] = { { x0, z0, x0 - r, z0 - r }, { x1, z0, x1 + r, z0 - r }, { x1, z1, x1 + r, z1 + r }, { x0, z1, x0 - r, z1 + r }, { x0, z0, x0 - r, z0 - r } };
        if (cam[1] > foot) for (int s = 0; s < 4; s++) {
            glColor4fv(shade); glVertex3f(ring[s][0], y, ring[s][1]); glVertex3f(ring[s + 1][0], y, ring[s + 1][1]);
            glColor4fv(none);  glVertex3f(ring[s + 1][2], y, ring[s + 1][3]); glVertex3f(ring[s][2], y, ring[s][3]);
        }
    }
    glEnd();

    /* road paint: kerb lines and a broken middle on the streets, bays on a park's lot */
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, g_city_ground_grime_tex.tex_id);
    glBegin(GL_QUADS);
    for (int j = 0; j < n; j++) {
        if (!list[j].ground || list[j].kind != CITY_ASPHALT || list[j].dist > 240.0f) continue;
        const Box *b = &list[j].b;
        float x0 = b->x - b->w * 0.5f, x1 = b->x + b->w * 0.5f, z0 = b->z - b->d * 0.5f, z1 = b->z + b->d * 0.5f, y = b->y + b->h * 0.5f + 0.02f;
        float a = 0.42f * (1.0f - list[j].dist / 240.0f);
        if (b->w > 100.0f && b->d > 100.0f) {
            for (float z = z0 + 10.0f; z < z1 - 8.0f; z += 11.0f) { city_look_paint(x0 + 8.0f, z, x0 + 30.0f, z + 0.5f, y, a); city_look_paint(x1 - 30.0f, z, x1 - 8.0f, z + 0.5f, y, a); }
            city_look_paint(x0 + 30.0f, z0 + 10.0f, x0 + 30.5f, z1 - 8.0f, y, a); city_look_paint(x1 - 30.5f, z0 + 10.0f, x1 - 30.0f, z1 - 8.0f, y, a);
        } else if (b->d > b->w * 1.2f) {
            city_look_paint(x0 + 1.2f, z0, x0 + 1.7f, z1, y, a); city_look_paint(x1 - 1.7f, z0, x1 - 1.2f, z1, y, a);
            for (float z = z0 + 3.0f; z < z1 - 6.0f; z += 14.0f) city_look_paint(b->x - 0.3f, z, b->x + 0.3f, z + 6.0f, y, a * 1.3f);
        } else if (b->w > b->d * 1.2f) {
            city_look_paint(x0, z0 + 1.2f, x1, z0 + 1.7f, y, a); city_look_paint(x0, z1 - 1.7f, x1, z1 - 1.2f, y, a);
            for (float x = x0 + 3.0f; x < x1 - 6.0f; x += 14.0f) city_look_paint(x, b->z - 0.3f, x + 6.0f, b->z + 0.3f, y, a * 1.3f);
        }
    }
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glPopAttrib();
}
#endif
