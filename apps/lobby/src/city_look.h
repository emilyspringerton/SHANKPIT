/* city_look.h -- what BIG_O's city is made of: brick, cast concrete, asphalt and pavement, and the years on them.
 *
 * Drawing only. Nothing here adds a box, moves one or changes what stops a bullet or a foot: the city is still
 * packages/world/bigo_city.c, and its boxes are the same. draw_map asks city_look_surface() what a box is and city_look_base()
 * for its texture; city_look_decor() then goes over the finished walls and streets once more with
 *   - weather: soot, rust and long cracks, repeating every 60 units where the bricks repeat every 12, and shifted and mirrored
 *     from one building to the next, so no two walls are the same wall
 *   - what somebody put there: windows, boards, roller doors, posters, paint; manholes, drains and patches in the street
 *     (ink_model.c's city sheet), dealt out from where the building stands, so they are the same every time you come back
 *   - soot at a wall's foot and under its coping, and the shade it throws on the pavement beside it
 *   - a coping and a plinth on the big plain buildings (0.45 units proud of the wall, so they read and are never in the way)
 *   - road paint, worn.
 * Fixed-function GL, so it is the same under gl4es. Textures: packages/render/proc_tex.c, made at start-up.
 */
#ifndef CITY_LOOK_H
#define CITY_LOOK_H

enum { CITY_NOT = 0, CITY_BRICK, CITY_CONCRETE, CITY_ASPHALT, CITY_PAVEMENT, CITY_SIDING, CITY_BOARDS, CITY_SHINGLE, CITY_GRASS, CITY_PUMP, CITY_STUCCO };   /* the last five: city_lots.h dresses them */

static ProcTexture g_city_brick_tex, g_city_concrete_tex, g_city_asphalt_tex, g_city_pavement_tex, g_city_siding_tex, g_city_weather_tex[3], g_city_yard_tex[4];
static int g_city_look_ready = 0;

static int city_look_texture(ProcTexture *t, int n) { return proc_tex_create(t, n, n); }
static void city_look_init(void) {
    if (g_city_look_ready) return;
    g_city_look_ready = -1;
    if (!city_look_texture(&g_city_brick_tex, 512) || !city_look_texture(&g_city_concrete_tex, 512) || !city_look_texture(&g_city_asphalt_tex, 512) ||
        !city_look_texture(&g_city_pavement_tex, 512) || !city_look_texture(&g_city_siding_tex, 512) || !city_look_texture(&g_city_weather_tex[0], 512) ||
        !city_look_texture(&g_city_weather_tex[1], 512) || !city_look_texture(&g_city_weather_tex[2], 1024) || !city_look_texture(&g_city_yard_tex[0], 512) || !city_look_texture(&g_city_yard_tex[1], 256) || !city_look_texture(&g_city_yard_tex[2], 256) || !city_look_texture(&g_city_yard_tex[3], 256)) return;
    proctex_make_city_brick_rgba(&g_city_brick_tex, 512, 512, 0x8823u, 12, 32);
    proctex_make_city_concrete_rgba(&g_city_concrete_tex, 512, 512, 0x1177u, 2, 3);
    proctex_make_city_ground_rgba(&g_city_asphalt_tex, 512, 512, 0x5117u, 0);
    proctex_make_city_ground_rgba(&g_city_pavement_tex, 512, 512, 0x6228u, 4);
    proctex_make_city_siding_rgba(&g_city_siding_tex, 512, 512, 0x5511u, 16, 2);
    for (int k = 0; k < 3; k++) proctex_make_city_weather_rgba(&g_city_weather_tex[k], k == 2 ? 1024 : 512, k == 2 ? 1024 : 512, 0x2b31u + 0x111u * (unsigned)k, k);
    for (int k = 0; k < 4; k++) proctex_make_city_yard_rgba(&g_city_yard_tex[k], k ? 256 : 512, k ? 256 : 512, 0x7a2du + (unsigned)k, k);
    ProcTexture *all[] = { &g_city_brick_tex, &g_city_concrete_tex, &g_city_asphalt_tex, &g_city_pavement_tex, &g_city_siding_tex, &g_city_weather_tex[0], &g_city_weather_tex[1], &g_city_weather_tex[2], &g_city_yard_tex[0], &g_city_yard_tex[1], &g_city_yard_tex[2], &g_city_yard_tex[3] };
    for (int i = 0; i < 12; i++) { proc_tex_upload(all[i]); free(all[i]->pixels); all[i]->pixels = NULL; }
    g_city_look_ready = 1;
}

static int city_look_is_ground(const Box *b) { return b->y - b->h * 0.5f < -29.0f && b->w > 20.0f && b->d > 20.0f; }   /* bigo_city.c GROUND_BOTTOM */

/* the box that i is a piece of: 0 = it is none, or the box is gone. Found once for a piece */
static int city_look_parent(int i, const Box *b) {
    static struct { float x, y, z; int of; } known[CUSTOM_LEVEL_SLOT_CAP];
    if (i <= g_custom_level_authored || i >= CUSTOM_LEVEL_SLOT_CAP) return 0;
    if (known[i].of > 0 && known[i].of <= g_custom_level_authored && g_custom_level_hidden[known[i].of] && known[i].x == b->x && known[i].y == b->y && known[i].z == b->z) return known[i].of;
    const float *o = g_custom_level_uv_off[i];       /* from the box's middle to this piece's */
    for (int k = 1; k <= g_custom_level_authored; k++) {
        const Box *g = &g_custom_level_orig_geo[k];
        if (g_custom_level_hidden[k] && fabsf(g->x + o[0] - b->x) < 0.05f && fabsf(g->y + o[1] - b->y) < 0.05f && fabsf(g->z + o[2] - b->z) < 0.05f) {
            known[i].x = b->x; known[i].y = b->y; known[i].z = b->z; known[i].of = k;
            return k;
        }
    }
    return 0;
}

/* a tree's trunk: city_props.h draws the whole tree, so draw_map leaves the box out */
static int city_look_is_bark(int i) {
    int mi = i < CUSTOM_LEVEL_SLOT_CAP ? g_custom_level_material_idx[i] : -1;
    return g_bigo_active && g_city_look_ready == 1 && phys_scene_id == SCENE_CUSTOM_LEVEL && mi >= 0 && mi < g_custom_level_material_count && !strcmp(g_custom_level_material_name[mi], "bark");
}
/* what box i of the level is; CITY_NOT = it keeps the level materials it has */
static int city_look_surface(int i, const Box *b, const BoxOrient *bo) {
    if (!g_bigo_active || g_city_look_ready != 1 || phys_scene_id != SCENE_CUSTOM_LEVEL || i >= CUSTOM_LEVEL_SLOT_CAP) return CITY_NOT;
    int mi = g_custom_level_material_idx[i];
    const char *m = mi >= 0 && mi < g_custom_level_material_count ? g_custom_level_material_name[mi] : "";
    if (!strcmp(m, "brick")) return CITY_BRICK;
    if (!strcmp(m, "clapboard")) return CITY_BOARDS;
    if (!strcmp(m, "shingle")) return CITY_SHINGLE;
    if (!strcmp(m, "pump")) return CITY_PUMP;
    if (!strcmp(m, "stucco")) return CITY_STUCCO;
    if (!strcmp(m, "plaster")) return CITY_CONCRETE;
    if (!strcmp(m, "metal") && !bo && b->w > 10.0f && b->d > 10.0f && b->h > 6.0f) return CITY_SIDING;   /* warehouses and containers, not railings */
    if (strcmp(m, "concrete")) return CITY_NOT;
    {   /* a street with a hole blown in it is still a street: a piece is what it came off */
        int k = city_look_parent(i, b);
        if (k) b = &g_custom_level_orig_geo[k];
    }
    float y;
    if (bo) return bo->ramp && b->w > 20.0f && bigo_city_street_y(&g_bigo_city, b->x, b->z, &y) ? CITY_ASPHALT : CITY_CONCRETE;
    if (!city_look_is_ground(b)) return CITY_CONCRETE;
    if (bigo_city_street_y(&g_bigo_city, b->x, b->z, &y)) return CITY_ASPHALT;
    int bx = bigo_city_block_of(&g_bigo_city, b->x), bz = bigo_city_block_of(&g_bigo_city, b->z), plan = bigo_block_plan_of(&g_bigo_city, bx, bz);
    return plan == BIGO_PLAN_HOUSES ? CITY_GRASS : plan != BIGO_PLAN_LOTS || bigo_city_district_of(&g_bigo_city, bx, bz) == BIGO_DISTRICT_PARK ? CITY_ASPHALT : CITY_PAVEMENT;
}

/* a number 0..1 that belongs to this building: the same one every time, whoever asks */
static float city_look_deal(const Box *b, int a, int k) {
    unsigned h = (unsigned)(int)floorf(b->x * 2.0f + 0.5f) * 73856093u ^ (unsigned)(int)floorf(b->z * 2.0f + 0.5f) * 19349663u ^ (unsigned)(a * 131 + k + 1) * 83492791u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    return (float)(h & 0xFFFFFu) / 1048575.0f;
}

/* its texture, how many times it repeats in a unit, and its tint: every building was somebody else's brick */
static GLuint city_look_base(int kind, int i, const Box *b, float *density, float rgb[3]) {
    static const float bricks[8][3] = { { 1.06f, 0.90f, 0.86f }, { 0.95f, 0.95f, 0.95f }, { 0.70f, 0.70f, 0.75f }, { 1.14f, 1.24f, 1.16f }, { 0.90f, 0.99f, 0.90f }, { 1.10f, 0.84f, 0.76f }, { 0.84f, 0.98f, 1.06f }, { 1.02f, 1.08f, 0.98f } };
    static const float slabs[5][3] = { { 0.96f, 0.95f, 0.95f }, { 1.02f, 0.98f, 0.90f }, { 0.92f, 0.96f, 1.00f }, { 0.88f, 0.87f, 0.87f }, { 1.05f, 1.04f, 1.00f } };
    const int mass = b->w > 14.0f && b->d > 14.0f && b->h > 14.0f;
    const float k = 0.92f + 0.12f * city_look_deal(b, 1, 0);
    rgb[0] = rgb[1] = rgb[2] = k;
    switch (kind) {
    case CITY_BRICK:    *density = 1.0f / 12.0f; if (mass) { const float *c = bricks[(int)(city_look_deal(b, 1, 1) * 7.99f)]; for (int n = 0; n < 3; n++) rgb[n] = k * c[n]; } return g_city_brick_tex.tex_id;
    case CITY_ASPHALT:  *density = 1.0f / 20.0f; rgb[0] = rgb[1] = 0.94f; rgb[2] = 0.95f; return g_city_asphalt_tex.tex_id;
    case CITY_PAVEMENT: *density = 1.0f / 18.0f; rgb[0] = rgb[1] = rgb[2] = 0.90f; return g_city_pavement_tex.tex_id;
    case CITY_SIDING:   *density = 1.0f / 16.0f;   /* the colour the city gave it: slate warehouses; red, blue and green containers */
        rgb[0] = 0.30f + g_custom_level_r[i]; rgb[1] = 0.30f + g_custom_level_g[i]; rgb[2] = 0.30f + g_custom_level_b[i];
        return g_city_siding_tex.tex_id;
    case CITY_BOARDS: case CITY_SHINGLE: case CITY_PUMP: case CITY_STUCCO:   /* the colour it was given, on something near white */
        rgb[0] = 1.06f * g_custom_level_r[i]; rgb[1] = 1.06f * g_custom_level_g[i]; rgb[2] = 1.06f * g_custom_level_b[i];
        *density = kind == CITY_BOARDS ? 1.0f / 13.0f : kind == CITY_SHINGLE ? 1.0f / 20.0f : 1.0f / 24.0f;
        return g_city_yard_tex[kind == CITY_BOARDS ? 1 : kind == CITY_SHINGLE ? 2 : 3].tex_id;
    case CITY_GRASS:    *density = 1.0f / 46.0f; rgb[0] = rgb[1] = rgb[2] = 1.02f; return g_city_yard_tex[0].tex_id;
    default:            *density = 1.0f / 16.0f; if (mass) { const float *c = slabs[(int)(city_look_deal(b, 1, 1) * 4.99f)]; for (int n = 0; n < 3; n++) rgb[n] = k * c[n]; } return g_city_concrete_tex.tex_id;
    }
}

/* ---- the second look over it ---------------------------------------------------------------------------------------- */
#define CITY_LOOK_MAX 2100
typedef struct { short i; unsigned char kind, ground, tall, broken, faces, big; Box b, whole; float dist, foot; } CityLookBox;   /* faces: which sides may wear a plinth (bit per face); whole: the wall a piece came from; big: that is a building */

typedef struct { const RetroLightingState *l; float lit[5][3]; } CityLookLight;   /* top, +z, -z, -x, +x */
static void city_look_color(const CityLookLight *L, int face, float k, float dist) {
    float r = L->lit[face][0] * k, g = L->lit[face][1] * k, b = L->lit[face][2] * k;
    retro_apply_fog_rgb(&r, &g, &b, L->l, dist);
    glColor3f(r, g, b);
}

/* a wall face as a quad between two heights: face 1 +z, 2 -z, 3 -x, 4 +x. o = how far out of the wall; u, v = texture units a unit */
static void city_look_wall_at(const Box *b, int face, float y0, float y1, float o, float du, float dv, float ou, float ov, const float c0[4], const float c1[4]) {
    float x0 = b->x - b->w * 0.5f - o, x1 = b->x + b->w * 0.5f + o, z0 = b->z - b->d * 0.5f - o, z1 = b->z + b->d * 0.5f + o;
    float ax, az, bx, bz;
    if (face == 1)      { ax = x0; az = z1; bx = x1; bz = z1; }
    else if (face == 2) { ax = x1; az = z0; bx = x0; bz = z0; }
    else if (face == 3) { ax = x0; az = z0; bx = x0; bz = z1; }
    else                { ax = x1; az = z1; bx = x1; bz = z0; }
    float ua = (face <= 2 ? ax : az) * du + ou, ub = (face <= 2 ? bx : bz) * du + ou, va = y0 * dv + ov, vb = y1 * dv + ov;
    if (c0) glColor4fv(c0);
    glTexCoord2f(ua, va); glVertex3f(ax, y0, az); glTexCoord2f(ub, va); glVertex3f(bx, y0, bz);
    if (c1) glColor4fv(c1);
    glTexCoord2f(ub, vb); glVertex3f(bx, y1, bz); glTexCoord2f(ua, vb); glVertex3f(ax, y1, az);
}
static void city_look_wall(const Box *b, int face, float y0, float y1, float o, float du, float dv, const float c0[4], const float c1[4]) { city_look_wall_at(b, face, y0, y1, o, du, dv, 0, 0, c0, c1); }
/* the ground's weather lies askew to the grid of the streets, or the cracks would march along it */
static void city_look_slab(float x0, float z0, float x1, float z1, float y, float d) {
    const float c = 0.855f * d, s = 0.518f * d;
#define V(x, z) glTexCoord2f((x) * c - (z) * s, (x) * s + (z) * c); glVertex3f(x, y, z)
    V(x0, z1); V(x1, z1); V(x1, z0); V(x0, z0);
#undef V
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
/* paint, over a texture so that it is not one flat white */
static void city_look_paint(float x0, float z0, float x1, float z1, float y, float a) {
    glColor4f(1.0f, 0.98f, 0.92f, a * 1.25f);
    city_look_flat(x0, z0, x1, z1, y, 1.0f / 9.0f);
}

/* one thing on a wall: its middle at (along, y) of that face, w x h. Not where the wall has been shot away */
#define CITY_LOOK_NEAR 230.0f
static void city_look_put(const CityLookBox *q, const CityLookBox *list, int n, const CityLookLight *L, const float *cam, int face, float along, float y, float w, float h, int cell, float a) {
    static const float cans[6][3] = { { 0.18f, 0.80f, 0.86f }, { 0.94f, 0.28f, 0.58f }, { 0.92f, 0.76f, 0.16f }, { 0.48f, 0.84f, 0.26f }, { 0.90f, 0.88f, 0.84f }, { 0.92f, 0.36f, 0.16f } };
    const Box *b = &q->b;
    float sx = b->x, sz = b->z, tx = 0, tz = 0, o = 0.03f;
    if (face == 1)      { sz += b->d * 0.5f + o; tx = 1; }  else if (face == 2) { sz -= b->d * 0.5f + o; tx = -1; }
    else if (face == 3) { sx -= b->w * 0.5f + o; tz = 1; }  else                { sx += b->w * 0.5f + o; tz = -1; }
    float x = sx + tx * along, z = sz + tz * along, dx = x - cam[0], dy = y - cam[1], dz = z - cam[2], d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d > CITY_LOOK_NEAR) return;
    if (q->broken) {                                 /* a piece still has to be behind each corner of it */
        for (int c = 0; c < 4; c++) {
            float px = x + tx * w * (c & 1 ? 0.45f : -0.45f), pz = z + tz * w * (c & 1 ? 0.45f : -0.45f), py = y + h * (c & 2 ? 0.45f : -0.45f); int held = 0;
            for (int j = 0; j < n && !held; j++) if (list[j].big && !list[j].tall && (list[j].faces & (1 << face))) { const Box *p = &list[j].b; held = fabsf(px - p->x) < p->w * 0.5f + 0.1f && fabsf(py - p->y) < p->h * 0.5f + 0.1f && fabsf(pz - p->z) < p->d * 0.5f + 0.1f; }
            if (!held) return;
        }
    }
    float k = d < CITY_LOOK_NEAR * 0.7f ? a : a * (CITY_LOOK_NEAR - d) / (CITY_LOOK_NEAR * 0.3f), r = L->lit[face][0] * 1.15f, g = L->lit[face][1] * 1.15f, bl = L->lit[face][2] * 1.15f;
    if (cell == INK_TAG_BIGO || cell == INK_TAG_SKULL) { const float *c = cans[(int)(city_look_deal(b, face, 900 + (int)along) * 5.99f)]; r *= c[0]; g *= c[1]; bl *= c[2]; }
    retro_apply_fog_rgb(&r, &g, &bl, L->l, d);
    glColor4f(r, g, bl, k);
    float hx = tx * w * 0.5f, hz = tz * w * 0.5f, hh = h * 0.5f;
    ink_cell_uv(INK_SHEET_CITY, cell, 0, 0); glVertex3f(x - hx, y - hh, z - hz); ink_cell_uv(INK_SHEET_CITY, cell, 1, 0); glVertex3f(x + hx, y - hh, z + hz);
    ink_cell_uv(INK_SHEET_CITY, cell, 1, 1); glVertex3f(x + hx, y + hh, z + hz); ink_cell_uv(INK_SHEET_CITY, cell, 0, 1); glVertex3f(x - hx, y + hh, z - hz);
}
static void city_look_dress_wall(const CityLookBox *q, const CityLookBox *list, int n, const CityLookLight *L, const float *cam) {
    const Box *b = &q->b;
    if (q->dist > CITY_LOOK_NEAR) return;
    for (int f = 1; f <= 4; f++) {
        if (!city_look_faces(b, f, cam)) continue;
        float len = f <= 2 ? b->w : b->d, foot = q->foot + 2.2f, top = b->y + b->h * 0.5f - 1.5f, high = top - foot;
        int slots = (int)(len / 17.0f), id = f * 100;
        float step = slots ? len / (float)slots : len;
#define DEAL(k) city_look_deal(b, id, k)
#define PUT(at, up, w, h, cell) city_look_put(q, list, n, L, cam, f, at, foot + (up) + (h) * 0.5f, w, h, cell, 1.0f)
        /* along the street: a door, a shutter, posters, somebody's name */
        for (int i = 0; i < slots; i++) {
            float at = -len * 0.5f + step * ((float)i + 0.5f) + 3.0f * (DEAL(i * 4) - 0.5f), pick = DEAL(i * 4 + 1), more = DEAL(i * 4 + 2);
            if (q->kind == CITY_SIDING) {
                if (pick < 0.20f && high > 16.0f) { city_look_put(q, list, n, L, cam, f, at, q->foot + 7.0f, 14.0f, 14.0f, INK_ROLLER, 1.0f); if (high > 24.0f) PUT(at, 14.6f, 5.0f, 5.0f, INK_NUMBER); }
                else if (pick < 0.30f) city_look_put(q, list, n, L, cam, f, at, q->foot + 4.6f, 5.2f, 9.2f, INK_DOOR, 1.0f);
                else if (pick < 0.42f) PUT(at, 2.0f + 5.0f * more, 4.6f, 4.0f, INK_GRILLE);
                else if (pick < 0.54f && high > 15.0f) PUT(at, 5.0f + 3.0f * more, 9.0f, 9.0f, INK_NUMBER);
                else if (pick < 0.66f) PUT(at, 1.6f, 11.0f, 9.0f, more < 0.5f ? INK_TAG_BIGO : INK_TAG_SKULL);
                else if (pick < 0.74f) PUT(at, 2.0f, 7.0f, 5.4f, more < 0.5f ? INK_POSTER_O : INK_POSTER_MEN);
            } else {
                if (pick < 0.16f) city_look_put(q, list, n, L, cam, f, at, q->foot + 4.6f, 5.2f, 9.2f, INK_DOOR, 1.0f);
                else if (pick < 0.34f) PUT(at, 1.6f + more, 8.0f, 6.2f, more < 0.5f ? INK_POSTER_O : INK_POSTER_MEN);
                else if (pick < 0.50f) PUT(at, 1.4f, 13.0f, 9.5f, more < 0.55f ? INK_TAG_BIGO : INK_TAG_SKULL);
                else if (pick < 0.62f) PUT(at, 3.0f, 4.2f, 3.6f, INK_GRILLE);
            }
        }
        if (q->kind == CITY_SIDING) continue;
        /* above it, rows of windows: brick has them everywhere, bare concrete here and there. Nobody mended any */
        int rows = (int)((high - 14.0f) / 12.5f), cols = (int)(len / 11.5f);
        for (int r = 0; r < rows && r < 9; r++) for (int c = 0; c < cols; c++) {
            float have = DEAL(400 + r * 37 + c), what = DEAL(800 + r * 37 + c), column = DEAL(700 + c);
            if (column < (q->kind == CITY_BRICK ? 0.22f : 0.62f) || have < 0.16f) continue;
            PUT(-len * 0.5f + len / (float)cols * ((float)c + 0.5f), 13.5f + 12.5f * (float)r, 5.0f, 7.4f, what < 0.44f ? INK_BOARDED : INK_WINDOW);
        }
#undef PUT
#undef DEAL
    }
}
static void city_look_dress_ground(const CityLookBox *q, const CityLookLight *L, const float *cam) {
    static const unsigned char street[8] = { INK_MANHOLE, INK_PATCH, INK_CRACK, INK_STAIN, INK_STAIN, INK_LITTER, INK_DRAIN, INK_LITTER }, yard[8] = { INK_CRACK, INK_STAIN, INK_LITTER, INK_CRACK, INK_PATCH, INK_LITTER, INK_DRAIN, INK_STAIN };
    static const float size[INK_CITY_CELLS] = { [INK_MANHOLE] = 4.4f, [INK_PATCH] = 6.5f, [INK_CRACK] = 11.0f, [INK_STAIN] = 9.0f, [INK_DRAIN] = 4.6f, [INK_LITTER] = 5.0f };
    const Box *b = &q->b;
    const float reach = 150.0f;
    if (q->dist > reach) return;
    int count = (int)(b->w * b->d / 330.0f);
    if (count > 90) count = 90;
    if (count < 1) count = 1;
    for (int i = 0; i < count; i++) {
        float fx = city_look_deal(b, 50, i * 5), fz = city_look_deal(b, 50, i * 5 + 1), turn = 6.2832f * city_look_deal(b, 50, i * 5 + 2), pick = city_look_deal(b, 50, i * 5 + 3), k = 0.7f + 0.6f * city_look_deal(b, 50, i * 5 + 4);
        int cell = (q->kind == CITY_ASPHALT && b->w * b->d < 9000.0f ? street : yard)[(int)(pick * 7.99f)];
        float s = size[cell] * (cell == INK_MANHOLE || cell == INK_DRAIN ? 1.0f : k), half = s * 0.5f;
        if (cell == INK_DRAIN || cell == INK_PATCH || cell == INK_MANHOLE) turn = 1.5708f * floorf(turn);
        if (cell == INK_DRAIN) { if (b->d > b->w) { fx = fx < 0.5f ? 0.03f : 0.97f; turn = 1.5708f; } else { fz = fz < 0.5f ? 0.03f : 0.97f; turn = 0; } }
        float x = b->x + (fx - 0.5f) * (b->w - s * 1.42f), z = b->z + (fz - 0.5f) * (b->d - s * 1.42f), y = b->y + b->h * 0.5f + 0.015f, d = sqrtf((x - cam[0]) * (x - cam[0]) + (z - cam[2]) * (z - cam[2]));
        if (d > reach) continue;
        float a = d < reach * 0.6f ? 1.0f : (reach - d) / (reach * 0.4f), r = L->lit[0][0] * 1.15f, g = L->lit[0][1] * 1.15f, bl = L->lit[0][2] * 1.15f, c = cosf(turn) * half, n = sinf(turn) * half;
        retro_apply_fog_rgb(&r, &g, &bl, L->l, d);
        glColor4f(r, g, bl, a);
        ink_cell_uv(INK_SHEET_CITY, cell, 0, 0); glVertex3f(x - c + n, y, z + n + c); ink_cell_uv(INK_SHEET_CITY, cell, 1, 0); glVertex3f(x + c + n, y, z - n + c);
        ink_cell_uv(INK_SHEET_CITY, cell, 1, 1); glVertex3f(x + c - n, y, z - n - c); ink_cell_uv(INK_SHEET_CITY, cell, 0, 1); glVertex3f(x - c - n, y, z + n - c);
    }
}

static void city_look_light(CityLookLight *L) {
    const RetroLightingState *l = L->l;
    retro_eval_brush_lighting_rgb(l, 0.0f, 1.0f, 0.0f, 0.72f, &L->lit[0][0], &L->lit[0][1], &L->lit[0][2]);
    retro_eval_brush_lighting_rgb(l, 0.0f, 0.0f, 1.0f, 0.64f, &L->lit[1][0], &L->lit[1][1], &L->lit[1][2]);
    retro_eval_brush_lighting_rgb(l, 0.0f, 0.0f, -1.0f, 0.62f, &L->lit[2][0], &L->lit[2][1], &L->lit[2][2]);
    retro_eval_brush_lighting_rgb(l, -1.0f, 0.0f, 0.0f, 0.60f, &L->lit[3][0], &L->lit[3][1], &L->lit[3][2]);
    retro_eval_brush_lighting_rgb(l, 1.0f, 0.0f, 0.0f, 0.60f, &L->lit[4][0], &L->lit[4][1], &L->lit[4][2]);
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
        if (!kind || kind >= CITY_BOARDS) continue;
        float dx = fabsf(cam[0] - b->x) - b->w * 0.5f, dz = fabsf(cam[2] - b->z) - b->d * 0.5f;
        if (dx < 0.0f) dx = 0.0f;
        if (dz < 0.0f) dz = 0.0f;
        float dist = sqrtf(dx * dx + dz * dz);
        int ground = city_look_is_ground(b);
        CityLookBox *q = &list[n];
        q->tall = (unsigned char)(!ground && !piece && b->w > 22.0f && b->d > 22.0f && b->h > 12.0f);
        q->faces = q->tall && !broken ? 0x1E : 0;
        q->foot = b->y - b->h * 0.5f;
        q->whole = *b; q->big = q->tall;
        if (piece) {
            int of = city_look_parent(i, b);
            Box w = { 0 };
            if (of) w = g_custom_level_orig_geo[of];
            if (w.w > 22.0f && w.d > 22.0f && w.h > 12.0f) {
                q->foot = w.y - w.h * 0.5f; q->whole = w; q->big = 1;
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
    CityLookLight L; L.l = lighting; city_look_light(&L);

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

    /* a flat roof is not made of its walls */
    glBindTexture(GL_TEXTURE_2D, g_city_asphalt_tex.tex_id);
    glBegin(GL_QUADS);
    for (int j = 0; j < n; j++) {
        const Box *b = &list[j].b;
        if (!list[j].tall || list[j].broken || cam[1] < b->y + b->h * 0.5f) continue;
        city_look_color(&L, 0, 0.74f, list[j].dist);
        city_look_flat(b->x - b->w * 0.5f + 1.3f, b->z - b->d * 0.5f + 1.3f, b->x + b->w * 0.5f - 1.3f, b->z + b->d * 0.5f - 1.3f, b->y + b->h * 0.5f + 0.05f, 1.0f / 23.0f);
    }
    glEnd();

    /* weather. Premultiplied: colour + what is there * (1 - alpha) */
    glEnable(GL_BLEND); glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.0f, -2.0f);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    for (int w = 0; w < 3; w++) {
        glBindTexture(GL_TEXTURE_2D, g_city_weather_tex[w].tex_id);
        glBegin(GL_QUADS);
        for (int j = 0; j < n; j++) {
            if ((list[j].ground ? 2 : list[j].kind == CITY_SIDING ? 1 : 0) != w || list[j].broken) continue;
            const Box *b = &list[j].b, *o = &list[j].whole;
            float k = 1.0f - list[j].dist / reach;            /* the haze takes it */
            k *= w == 2 ? 0.95f : w == 1 ? 1.0f : list[j].kind == CITY_BRICK ? 0.74f : 0.68f;
            if (w == 2) { glColor4f(L.lit[0][0] * k, L.lit[0][1] * k, L.lit[0][2] * k, k); city_look_slab(b->x - b->w * 0.5f, b->z - b->d * 0.5f, b->x + b->w * 0.5f, b->z + b->d * 0.5f, b->y + b->h * 0.5f, 1.0f / 61.0f); continue; }
            float ou = 0, ov = 0, du = 1.0f / 61.0f, dv = 1.0f / 53.0f;
            if (list[j].big) { ou = city_look_deal(o, 0, 1); ov = city_look_deal(o, 0, 2); if (city_look_deal(o, 0, 3) < 0.5f) du = -du; du *= 0.8f + 0.5f * city_look_deal(o, 0, 4); }
            for (int f = 1; f <= 4; f++) if (city_look_faces(b, f, cam)) {
                const float c[4] = { L.lit[f][0] * k, L.lit[f][1] * k, L.lit[f][2] * k, k };
                city_look_wall_at(b, f, b->y - b->h * 0.5f, b->y + b->h * 0.5f, 0.0f, du, dv, ou + 0.37f * (float)f, ov, c, c);
            }
        }
        glEnd();
    }
    if (ink_sheet(INK_SHEET_CITY)) {
        glBindTexture(GL_TEXTURE_2D, ink_sheet(INK_SHEET_CITY));
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glPolygonOffset(-2.0f, -4.0f);
        glBegin(GL_QUADS);
        for (int j = 0; j < n; j++) {
            if (list[j].tall) city_look_dress_wall(&list[j], list, n, &L, cam);
            else if (list[j].ground) city_look_dress_ground(&list[j], &L, cam);
        }
        glEnd();
        glPolygonOffset(-1.0f, -2.0f);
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
    glBindTexture(GL_TEXTURE_2D, g_city_pavement_tex.tex_id);
    glBegin(GL_QUADS);
    for (int j = 0; j < n; j++) {
        if (!list[j].ground || list[j].kind != CITY_ASPHALT || list[j].dist > 240.0f) continue;
        const Box *b = &list[j].b;
        float x0 = b->x - b->w * 0.5f, x1 = b->x + b->w * 0.5f, z0 = b->z - b->d * 0.5f, z1 = b->z + b->d * 0.5f, y = b->y + b->h * 0.5f + 0.02f;
        float a = 0.42f * (1.0f - list[j].dist / 240.0f);
        if (b->w > 100.0f && b->d > 100.0f) {
            if (bigo_block_plan_of(&g_bigo_city, bigo_city_block_of(&g_bigo_city, b->x), bigo_city_block_of(&g_bigo_city, b->z)) != BIGO_PLAN_LOTS) continue;   /* it paints its own */
            for (float z = z0 + 10.0f; z < z1 - 8.0f; z += 11.0f) { city_look_paint(x0 + 8.0f, z, x0 + 30.0f, z + 0.5f, y, a); city_look_paint(x1 - 30.0f, z, x1 - 8.0f, z + 0.5f, y, a); }
            city_look_paint(x0 + 30.0f, z0 + 10.0f, x0 + 30.5f, z1 - 8.0f, y, a); city_look_paint(x1 - 30.5f, z0 + 10.0f, x1 - 30.0f, z1 - 8.0f, y, a);
        } else if (b->d > b->w * 1.2f) {
            city_look_paint(x0 + 1.2f, z0, x0 + 1.7f, z1, y, a); city_look_paint(x1 - 1.7f, z0, x1 - 1.2f, z1, y, a);
            for (float z = z0 + 14.0f; z < z1 - 16.0f; z += 14.0f) city_look_paint(b->x - 0.3f, z, b->x + 0.3f, z + 6.0f, y, a * 1.3f);
            for (int e = 0; e < 2; e++) if (city_look_deal(b, 9, e) < 0.6f) for (float x = x0 + 3.0f; x < x1 - 3.0f; x += 3.4f) city_look_paint(x, e ? z1 - 9.0f : z0 + 3.0f, x + 1.7f, e ? z1 - 3.0f : z0 + 9.0f, y, a * 1.3f);
        } else if (b->w > b->d * 1.2f) {
            city_look_paint(x0, z0 + 1.2f, x1, z0 + 1.7f, y, a); city_look_paint(x0, z1 - 1.7f, x1, z1 - 1.2f, y, a);
            for (float x = x0 + 14.0f; x < x1 - 16.0f; x += 14.0f) city_look_paint(x, b->z - 0.3f, x + 6.0f, b->z + 0.3f, y, a * 1.3f);
            for (int e = 0; e < 2; e++) if (city_look_deal(b, 9, e) < 0.6f) for (float z = z0 + 3.0f; z < z1 - 3.0f; z += 3.4f) city_look_paint(e ? x1 - 9.0f : x0 + 3.0f, z, e ? x1 - 3.0f : x0 + 9.0f, z + 1.7f, y, a * 1.3f);
        }
    }
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glPopAttrib();
}
#endif
