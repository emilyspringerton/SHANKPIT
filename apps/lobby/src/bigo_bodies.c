/* apps/lobby/src/bigo_bodies.c -- see bigo_bodies.h. */
#include "bigo_bodies.h"

#include "../../../packages/common/protocol.h"
#include "ink_model.h"
#include "ink_guns.h"
#include "../../../packages/simulation/bigo_squad.h"
#include "../../../packages/simulation/witness_ai.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

/* ---- shapes (ink_model.c): tapered bars with their corners cut and ink on their edges; the rim is the same shapes, fatter,
 * in one colour, drawn first without depth. Past CLOSE_BY a body drops what nobody could see: skin under cloth, fingers, teeth. */
#define CLOSE_BY 48.0f
static int g_far;
static const CitizenAvatar *g_who;                     /* whoever is being drawn, or was that once */
static float g_hair[3];
static float g_light = 1.0f, g_rim[4], g_rim_w = 0.13f;

static void box(float cx, float cy, float cz, float w, float h, float d, float r, float g, float b) { ink_light(g_light); ink_box(cx, cy, cz, w, h, d, INK_PLAIN, r, g, b); }
/* something that gives its own light: eyes, ice, a tank */
static void lit(float cx, float cy, float cz, float w, float h, float d, float r, float g, float b) { ink_light(-1.0f); ink_box(cx, cy, cz, w, h, d, INK_FLAT, r, g, b); ink_light(g_light); }
/* a limb or a trunk: from y0 to y1, w0 x d0 at y0 and w1 x d1 at y1, its y1 end moved oz forward */
static void bar(float cx, float cz, float y0, float y1, float w0, float d0, float w1, float d1, float oz, float cut, int side, int front, int back, const float c[3], float k) {
    const float rgb[3] = { c[0] * k, c[1] * k, c[2] * k };
    InkCells cells = { (unsigned char)side, (unsigned char)front, (unsigned char)back, INK_PLAIN };
    ink_light(g_light);
    ink_bar(1, cx, cz, y0, y1, w0, d0, w1, d1, 0, oz, cut, cells, rgb);
}
static float pick(int id, int k) { unsigned h = (unsigned)(id * 97 + k * 31 + 7) * 2654435761u; return (float)((h >> 12) & 1023u) / 1023.0f; }
#define C(a) (a)[0], (a)[1], (a)[2]

/* ---- the builds: what makes one body not another ---- */
typedef struct {
    const char *name;
    float hip, thigh_w, leg_w;               /* leg length and thickness */
    float torso_h, chest_w, waist_w, depth;  /* the trunk */
    float lean;                              /* degrees forward */
    float shoulder, arm_w, upper, lower;     /* half the shoulders' width, the arms */
    float head;                              /* side of the head */
    float reach_l, reach_r, spread, elbow;   /* how the arms are held: degrees forward from hanging, out, the bend */
    float stride, sway;                      /* degrees of leg swing at full pace; how much it rolls as it walks */
    float skin[3], cloth[3], legs[3], eyes[3];
} Build;

static int wears(int body);
static const Build k_build[BIGO_BODY_COUNT] = {
    [BIGO_BODY_MEN] = { "THE MEN", 3.35f, 0.62f, 0.55f, 2.25f, 1.75f, 1.35f, 0.80f, 0, 1.12f, 0.48f, 1.15f, 1.10f, 0.95f, -4, 84, 4, 6, 30, 0.5f,
        { 0.80f, 0.64f, 0.54f }, { 0.07f, 0.07f, 0.09f }, { 0.06f, 0.06f, 0.08f }, { 0.0f, 0.0f, 0.0f } },
    [BIGO_BODY_SHAMBLER] = { "SHAMBLER", 3.0f, 0.62f, 0.55f, 2.2f, 1.6f, 1.45f, 0.85f, 14, 1.0f, 0.45f, 1.2f, 1.15f, 1.0f, 8, 46, 5, 12, 16, 7,
        { 0.63f, 0.59f, 0.42f }, { 0.36f, 0.30f, 0.24f }, { 0.24f, 0.24f, 0.27f }, { 0.85f, 0.80f, 0.55f } },
    [BIGO_BODY_WALKER] = { "WALKER", 3.2f, 0.62f, 0.55f, 2.25f, 1.65f, 1.4f, 0.85f, 8, 1.05f, 0.45f, 1.2f, 1.15f, 1.0f, 78, 84, 3, 10, 24, 4,
        { 0.63f, 0.58f, 0.44f }, { 0.33f, 0.35f, 0.38f }, { 0.20f, 0.22f, 0.28f }, { 0.85f, 0.80f, 0.55f } },
    [BIGO_BODY_RUNNER] = { "RUNNER", 3.4f, 0.48f, 0.40f, 2.1f, 1.35f, 1.0f, 0.65f, 34, 0.88f, 0.34f, 1.2f, 1.2f, 0.9f, -30, -36, 10, 50, 52, 2,
        { 0.62f, 0.58f, 0.49f }, { 0.13f, 0.13f, 0.15f }, { 0.13f, 0.13f, 0.15f }, { 1.0f, 0.95f, 0.7f } },
    [BIGO_BODY_BRUTE] = { "BRUTE", 2.7f, 0.95f, 0.85f, 2.8f, 2.7f, 2.6f, 1.7f, 10, 1.7f, 0.78f, 1.4f, 1.35f, 0.95f, 30, 34, 16, 24, 16, 6,
        { 0.60f, 0.54f, 0.42f }, { 0.62f, 0.58f, 0.52f }, { 0.22f, 0.20f, 0.20f }, { 0.85f, 0.80f, 0.55f } },
    [BIGO_BODY_ALPHA] = { "ALPHA", 3.7f, 0.66f, 0.5f, 2.6f, 2.1f, 1.3f, 1.0f, 16, 1.35f, 0.5f, 1.5f, 1.5f, 1.1f, 28, 30, 18, 46, 30, 3,
        { 0.20f, 0.20f, 0.22f }, { 0.15f, 0.15f, 0.17f }, { 0.12f, 0.12f, 0.14f }, { 1.0f, 1.0f, 1.0f } },
    [BIGO_BODY_FROST] = { "FROST", 3.15f, 0.72f, 0.65f, 2.3f, 1.95f, 1.6f, 1.05f, 12, 1.2f, 0.58f, 1.2f, 1.2f, 1.0f, 60, 68, 8, 8, 20, 3,
        { 0.30f, 0.56f, 0.98f }, { 0.18f, 0.40f, 0.86f }, { 0.14f, 0.28f, 0.60f }, { 0.92f, 1.0f, 1.0f } },
    [BIGO_BODY_ROT] = { "ROT", 2.6f, 0.75f, 0.7f, 2.5f, 2.0f, 2.6f, 1.9f, 4, 1.15f, 0.46f, 1.15f, 1.1f, 1.0f, 24, 40, 20, 14, 16, 9,
        { 0.36f, 0.80f, 0.26f }, { 0.28f, 0.66f, 0.20f }, { 0.20f, 0.26f, 0.12f }, { 1.0f, 1.0f, 0.5f } },
    [BIGO_BODY_JITTER] = { "JITTER", 3.7f, 0.36f, 0.30f, 2.0f, 1.15f, 0.75f, 0.5f, 40, 0.72f, 0.26f, 1.35f, 1.4f, 0.85f, -52, -58, 12, 70, 60, 1,
        { 1.0f, 0.90f, 0.12f }, { 0.86f, 0.70f, 0.05f }, { 0.52f, 0.40f, 0.04f }, { 1.0f, 1.0f, 1.0f } },
    [BIGO_BODY_TITAN] = { "TITAN", 2.6f, 1.05f, 1.0f, 2.9f, 3.3f, 1.9f, 1.7f, 18, 2.0f, 0.95f, 1.75f, 1.8f, 0.9f, 16, 16, 14, 18, 18, 5,
        { 1.0f, 0.50f, 0.12f }, { 0.74f, 0.30f, 0.06f }, { 0.42f, 0.17f, 0.05f }, { 1.0f, 1.0f, 0.75f } },
    [BIGO_BODY_CLIMBER] = { "CLIMBER", 2.5f, 0.52f, 0.42f, 2.3f, 1.7f, 1.0f, 0.8f, 46, 1.05f, 0.42f, 1.9f, 2.0f, 0.9f, 62, 62, 16, 34, 34, 4,
        { 0.96f, 0.16f, 0.12f }, { 0.74f, 0.09f, 0.08f }, { 0.48f, 0.05f, 0.06f }, { 1.0f, 0.95f, 0.3f } },
    [BIGO_BODY_SCIENTIST] = { "SCIENTIST", 3.3f, 0.52f, 0.46f, 2.2f, 1.5f, 1.3f, 0.75f, 2, 0.98f, 0.44f, 1.15f, 1.1f, 0.98f, 6, 78, 5, 20, 28, 0.5f,
        { 0.86f, 0.72f, 0.62f }, { 0.94f, 0.95f, 0.97f }, { 0.20f, 0.22f, 0.28f }, { 0.0f, 0.0f, 0.0f } },
    [BIGO_BODY_CITIZEN] = { "CITIZEN", 3.25f, 0.56f, 0.50f, 2.15f, 1.55f, 1.35f, 0.80f, 0, 1.00f, 0.44f, 1.12f, 1.08f, 1.0f, 4, 6, 6, 14, 28, 1.0f,
        { 0.86f, 0.68f, 0.56f }, { 0.30f, 0.45f, 0.60f }, { 0.20f, 0.24f, 0.36f }, { 0.08f, 0.07f, 0.08f } },
    [BIGO_BODY_HANA] = { "HANA", 3.3f, 0.48f, 0.42f, 2.1f, 1.42f, 1.22f, 0.70f, 0, 0.92f, 0.40f, 1.06f, 1.04f, 0.98f, 3, 4, 5, 12, 24, 0.4f,
        { 0.93f, 0.80f, 0.71f }, { 0.16f, 0.17f, 0.21f }, { 0.09f, 0.09f, 0.11f }, { 0.05f, 0.04f, 0.05f } },
    [BIGO_BODY_YOU] = { "THE BIG O", 3.25f, 0.60f, 0.52f, 2.15f, 1.72f, 1.34f, 0.84f, 0, 1.08f, 0.47f, 1.14f, 1.10f, 0.96f, 4, 8, 6, 16, 30, 0.6f,
        { 0.44f, 0.60f, 0.42f }, { 0.27f, 0.21f, 0.36f }, { 0.15f, 0.15f, 0.20f }, { 1.0f, 0.42f, 0.10f } },
    [BIGO_BODY_SQUAD] = { "HIT SQUAD", 3.35f, 0.70f, 0.62f, 2.25f, 1.86f, 1.50f, 0.92f, 3, 1.20f, 0.56f, 1.15f, 1.10f, 0.95f, -4, 84, 4, 6, 30, 0.5f,
        { 0.13f, 0.13f, 0.15f }, { 0.13f, 0.14f, 0.18f }, { 0.11f, 0.12f, 0.15f }, { 0.0f, 0.0f, 0.0f } },
};
#define LIVING(b) ((b) == BIGO_BODY_MEN || (b) == BIGO_BODY_SCIENTIST || (b) == BIGO_BODY_CITIZEN || (b) == BIGO_BODY_HANA || (b) == BIGO_BODY_YOU || (b) == BIGO_BODY_SQUAD)
const char *bigo_body_name(int body) { return body >= 0 && body < BIGO_BODY_COUNT ? k_build[body].name : ""; }

/* what he can put on besides the coat: jacket (or trousers with a bib), sleeves, trousers */
static const struct { float cloth[3], arm[3], legs[3]; int boots; } k_wears[BIGO_WEARS_COUNT] = {
    [BIGO_WEARS_COAT] = { { 0.27f, 0.21f, 0.36f }, { 0.27f, 0.21f, 0.36f }, { 0.15f, 0.15f, 0.20f }, 1 },
    [BIGO_WEARS_SUIT] = { { 0.36f, 0.42f, 0.52f }, { 0.36f, 0.42f, 0.52f }, { 0.31f, 0.36f, 0.45f }, 0 },
    [BIGO_WEARS_SMOCK] = { { 0.90f, 0.91f, 0.93f }, { 0.90f, 0.91f, 0.93f }, { 0.22f, 0.25f, 0.32f }, 0 },
    [BIGO_WEARS_OVERALLS] = { { 0.20f, 0.36f, 0.62f }, { 0.74f, 0.72f, 0.66f }, { 0.20f, 0.36f, 0.62f }, 1 },
    [BIGO_WEARS_FIELD] = { { 0.40f, 0.42f, 0.26f }, { 0.40f, 0.42f, 0.26f }, { 0.50f, 0.43f, 0.30f }, 1 },
};
const float *bigo_wears_sleeve(int wears) { return wears > BIGO_WEARS_COAT && wears < BIGO_WEARS_COUNT ? k_wears[wears].arm : NULL; }
static const float *g_arm_cloth;      /* the sleeves, when they are not the colour of the rest */

/* ---- the walk: a phase per body, driven by the ground it covers ---- */
typedef struct { float x, z, phase, pace; unsigned ms; } Legs;
static Legs g_legs[BIGO_BODY_IDS];

static void walk(const Build *b, const BigoBodyPose *p, Legs *l) {
    float dt = (float)(p->now_ms - l->ms) * 0.001f;
    if (!l->ms || dt > 0.5f || dt < 0.0f) { l->x = p->x; l->z = p->z; l->ms = p->now_ms; l->pace = 0; return; }
    if (dt < 0.001f) return;                     /* drawn twice in a frame */
    float dx = p->x - l->x, dz = p->z - l->z, d = sqrtf(dx * dx + dz * dz), v = d / dt;
    l->x = p->x; l->z = p->z; l->ms = p->now_ms;
    if (d > 12.0f) return;
    float want = v / 22.0f; if (want > 1.0f) want = 1.0f;
    float k = dt * 8.0f; if (k > 1.0f) k = 1.0f;
    l->pace += (want - l->pace) * k;
    float turn = d * 6.2831853f / (6.4f * HU(b->hip) * sinf(b->stride * 0.0174533f)), most = 21.0f * dt;      /* the feet keep up with the ground, as far as legs that short can: three and a half strides a second */
    l->phase += turn < most ? turn : most;
    if (l->phase > 628.0f) l->phase -= 628.3185f;
}

/* what a body has on. Skin is skin all over; a suit has no holes in it; the rest have been wearing theirs since they died */
enum { WEAR_SKIN = 0, WEAR_SUIT, WEAR_RAGS };
static int wears(int body) {
    if (LIVING(body)) return WEAR_SUIT;
    return body == BIGO_BODY_SHAMBLER || body == BIGO_BODY_WALKER || body == BIGO_BODY_RUNNER || body == BIGO_BODY_BRUTE || body == BIGO_BODY_FROST ? WEAR_RAGS : WEAR_SKIN;
}

static void leg(int body, const Build *b, const BigoBodyPose *p, float side, float swing, float knee) {
    static const float BROWN[3] = { 0.27f, 0.17f, 0.10f }, BLACK[3] = { 0.12f, 0.11f, 0.13f }; const float *BOOT = body == BIGO_BODY_YOU ? BLACK : BROWN; int boots = body == BIGO_BODY_CITIZEN || (body == BIGO_BODY_YOU && k_wears[p->look].boots);
    float up = b->hip * 0.52f, lo = b->hip - up, tw = b->thigh_w, lw = b->leg_w, shoe[3] = { 0.20f, 0.17f, 0.14f };
    int suit = wears(body) == WEAR_SUIT, hole = !suit && !g_far && (pick(p->id, 3) < 0.5f) == (side > 0), bare = !suit && !g_far;
    if (suit) shoe[0] = shoe[1] = shoe[2] = 0.07f;
    glPushMatrix();
    glTranslatef(side * (b->waist_w * 0.5f - tw * 0.45f), b->hip, 0.0f);
    glRotatef(side * ((suit ? 0.0f : 4.0f) + p->splay), 0, 0, 1);
    glRotatef(-swing - (86.0f - swing) * p->sit, 1, 0, 0); if (p->sit > 0) knee += (86.0f - knee) * p->sit;
    if (hole) bar(0, 0, -up, 0, tw * 0.80f, tw * 0.80f, tw * 0.94f, tw * 0.94f, 0, 0.45f, INK_SKIN, INK_SKIN, INK_SKIN, b->skin, 0.92f);
    bar(0, 0, -up - 0.04f, 0.10f, tw * 0.92f, tw * 0.94f, tw * 1.12f, tw * 1.14f, 0, 0.45f, INK_PANTS, hole ? INK_PANTS_HOLE : INK_PANTS, INK_CLOTH_BACK, b->legs, 1.0f);
    glTranslatef(0, -up, 0);
    glRotatef(knee, 1, 0, 0);
    if (bare) {
        bar(0, 0, -lo + 0.12f, 0.05f, lw * 0.62f, lw * 0.66f, lw * 0.92f, lw * 0.94f, 0, 0.45f, INK_ARM, INK_SKIN, INK_SKIN, b->skin, 0.86f);
        bar(0, 0, -lo + 0.10f, 0.08f, lw * 1.12f, lw * 1.14f, lw * 1.10f, lw * 1.12f, 0, 0.45f, INK_CUFF_RAG, INK_CUFF_RAG, INK_CUFF_RAG, b->legs, 0.86f);
    } else if (boots) {                          /* to the knee, and turned down there */
        bar(0, 0, -lo + 0.16f, 0.06f, lw * 1.02f, lw * 1.06f, lw * 1.18f, lw * 1.20f, 0, 0.45f, INK_SHOE, INK_SHOE, INK_SHOE, BOOT, 1.25f);
        if (!g_far) bar(0, 0, -0.34f, 0.04f, lw * 1.30f, lw * 1.32f, lw * 1.46f, lw * 1.48f, 0, 0.45f, INK_SHOE, INK_SHOE, INK_SHOE, BOOT, 1.6f);
        for (int i = 0; i < 3; i++) shoe[i] = BOOT[i];
    } else bar(0, 0, -lo + 0.16f, 0.06f, lw * 0.94f, lw * 0.98f, lw * 1.06f, lw * 1.08f, 0, 0.45f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, b->legs, 0.86f);
    if (body == BIGO_BODY_SQUAD && !g_far) { box(0, 0.02f, lw * 0.62f, lw * 1.05f, 0.52f, 0.20f, 0.20f, 0.21f, 0.24f); box(0, -lo * 0.55f, lw * 0.56f, lw * 0.80f, 0.62f, 0.10f, 0.17f, 0.18f, 0.21f); }
    bar(0, lw * 0.42f, -lo, -lo + 0.42f, lw * 1.22f, lw * 2.10f, lw * 0.96f, lw * 1.15f, -lw * 0.42f, 0.35f, INK_SHOE, INK_SHOE, INK_SHOE, body == BIGO_BODY_TITAN || body == BIGO_BODY_CLIMBER || body == BIGO_BODY_JITTER || body == BIGO_BODY_ROT ? b->skin : shoe, 1.0f);
    glPopMatrix();
}

/* a leg with its foot where it is told to be, under a hip that has come down: the knee goes forward */
static void leg_to(int body, const Build *b, const BigoBodyPose *p, float side, float down, float ahead) {
    float up = b->hip * 0.52f, lo = b->hip - up, d = sqrtf(down * down + ahead * ahead), most = up + lo - 0.01f, least = 0.62f; if (d > most) d = most; if (d < least) d = least;
    float a = acosf((up * up + d * d - lo * lo) / (2 * up * d)), k = acosf((up * up + lo * lo - d * d) / (2 * up * lo));
    leg(body, b, p, side, (atan2f(ahead, down) + a) * 57.29578f, 180.0f - k * 57.29578f);
}

/* one arm in the trunk's frame (the lean taken back out, so "forward" is forward). hand: what is at the end of it */
static float g_arm_out;                                /* degrees more to the side: a wave */
static void arm(int body, const Build *b, const BigoBodyPose *p, float side, float reach, float elbow) {
    const float *of = g_arm_cloth ? g_arm_cloth : b->cloth; float r = of[0], g = of[1], bl = of[2];
    int suit = wears(body) == WEAR_SUIT, sleeve = suit || body == BIGO_BODY_WALKER || body == BIGO_BODY_RUNNER, rag = body == BIGO_BODY_SHAMBLER || body == BIGO_BODY_FROST;
    const float cloth[3] = { r, g, bl }, aw = b->arm_w;
    glPushMatrix();
    glTranslatef(side * b->shoulder, b->torso_h - 0.25f, 0);
    glRotatef(-b->lean, 1, 0, 0);
    glRotatef(side * (b->spread + g_arm_out), 0, 0, 1);
    glRotatef(-reach, 1, 0, 0);
    /* the shoulder is the widest of it, the elbow the narrowest, and the forearm swells again: meat, not a post */
    if (sleeve) bar(0, 0, -b->upper, 0.20f, aw * 0.94f, aw * 0.96f, aw * 1.20f, aw * 1.24f, 0, 0.5f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, cloth, 1.0f);
    else {
        bar(0, 0, -b->upper, 0.22f, aw * 0.84f, aw * 0.88f, aw * 1.24f, aw * 1.30f, 0, 0.5f, INK_ARM, INK_SKIN, INK_SKIN, b->skin, 1.0f);
        if (rag && !g_far) bar(0, 0, -b->upper * 0.80f, 0.28f, aw * 1.10f, aw * 1.14f, aw * 1.38f, aw * 1.44f, 0, 0.5f, INK_SLEEVE_RAG, INK_SLEEVE_RAG, INK_SLEEVE_RAG, cloth, 1.0f);
    }
    glTranslatef(0, -b->upper, 0);
    glRotatef(-elbow, 1, 0, 0);
    if (sleeve) bar(0, 0, -b->lower, 0.10f, aw * 0.80f, aw * 0.82f, aw * 0.98f, aw * 1.02f, 0, 0.5f, suit || g_far ? INK_CLOTH : INK_CUFF_RAG, suit || g_far ? INK_CLOTH : INK_CUFF_RAG, INK_CLOTH_BACK, cloth, 0.94f);
    if (!sleeve || (!suit && !g_far)) {
        float in = sleeve ? 0.86f : 1.0f;
        bar(0, 0, -b->lower * 0.45f, 0.10f, aw * 1.08f * in, aw * 1.10f * in, aw * 0.86f * in, aw * 0.90f * in, 0, 0.5f, INK_SKIN, INK_SKIN, INK_SKIN, b->skin, 0.96f);
        bar(0, 0, -b->lower, -b->lower * 0.45f, aw * 0.72f * in, aw * 0.72f * in, aw * 1.08f * in, aw * 1.10f * in, 0, 0.5f, INK_ARM, INK_SKIN, INK_SKIN, b->skin, 0.92f);
    }
    glTranslatef(0, -b->lower, 0);
    float hw = b->arm_w * 0.95f;
    int hands = body != BIGO_BODY_SCIENTIST && body != BIGO_BODY_CLIMBER;
    if (hands && g_far) box(0, -0.18f, 0, hw * 1.05f, 0.5f, hw * 1.05f, C(b->skin));
    else if (hands) {                            /* a palm, four fingers half closed, a thumb: big, because they are for you */
        float k = suit ? 0.95f : body == BIGO_BODY_TITAN ? 1.45f : 1.18f, hh = aw * (suit ? 0.8f : 1.05f);
        bar(0, 0.02f, -hh, 0.05f, hw * 1.14f * k, hw * 1.02f * k, hw * 0.84f * k, hw * 0.80f * k, 0, 0.35f, INK_SKIN, INK_SKIN, INK_SKIN, b->skin, 1.0f);
        glPushMatrix();
        glTranslatef(0, -hh + 0.03f, 0.02f);
        glRotatef(-(suit ? 60.0f : 34.0f - 22.0f * p->attack), 1, 0, 0);
        bar(0, 0, -hh * 0.80f, 0.04f, hw * 1.00f * k, hw * 0.52f * k, hw * 1.12f * k, hw * 0.78f * k, 0, 0.2f, INK_FINGERS, INK_FINGERS, INK_FINGERS, b->skin, 0.94f);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(-side * hw * 0.50f * k, -hh * 0.35f, hw * 0.30f);
        glRotatef(-side * 24.0f, 0, 0, 1); glRotatef(-30.0f, 1, 0, 0);
        bar(0, 0, -hh * 0.72f, 0.06f, hw * 0.30f * k, hw * 0.32f * k, hw * 0.42f * k, hw * 0.46f * k, 0, 0.3f, INK_SKIN, INK_SKIN, INK_SKIN, b->skin, 0.98f);
        glPopMatrix();
    }
    if (body == BIGO_BODY_SCIENTIST) box(0, -0.16f, 0, hw, 0.4f, hw, p->mark[0] * 0.8f, p->mark[1] * 0.8f, p->mark[2] * 0.8f);   /* gloves */
    else if (!hands) box(0, -0.16f, 0, hw, 0.4f, hw, C(b->skin));
    if (body == BIGO_BODY_CLIMBER) {             /* claws */
        for (int i = -1; i <= 1; i++) box((float)i * 0.2f, -0.85f, 0.08f, 0.12f, 1.1f, 0.16f, 0.95f, 0.90f, 0.75f);
    }
    if (body == BIGO_BODY_CITIZEN && p->holds && !p->dead) {
        if (p->holds == BIGO_HOLDS_CUP && side < 0) { box(0, -0.42f, 0.30f, 0.34f, 0.34f, 0.42f, 0.93f, 0.92f, 0.88f); box(0, -0.42f, 0.53f, 0.28f, 0.28f, 0.04f, 0.26f, 0.15f, 0.08f); }
        else if (p->holds == BIGO_HOLDS_PAPERS && side > 0) { glPushMatrix(); glTranslatef(-0.20f, -0.35f, 0.30f); glRotatef(20.0f, 0, 1, 0); box(0, -0.25f, 0, 0.85f, 1.10f, 0.07f, 0.40f, 0.27f, 0.16f); box(0, -0.25f, 0.06f, 0.74f, 0.96f, 0.04f, 0.95f, 0.94f, 0.90f); glPopMatrix(); }
        else if (p->holds == BIGO_HOLDS_PISTOL && side < 0) { box(0, -0.55f, 0.18f, 0.18f, 0.95f, 0.26f, 0.16f, 0.16f, 0.18f); if (p->attack > 0.05f) lit(0, -1.25f, 0.2f, 0.45f * p->attack, 0.6f * p->attack, 0.45f * p->attack, 1.0f, 0.85f, 0.4f); }
        else if (p->holds == BIGO_HOLDS_CASE && side < 0) box(0, -1.05f, 0, 0.30f, 0.95f, 1.40f, 0.30f, 0.19f, 0.11f);
    }
    if (body == BIGO_BODY_ALPHA) for (int i = -1; i <= 1; i += 2) box((float)i * 0.15f, -0.6f, 0.05f, 0.1f, 0.6f, 0.12f, 0.85f, 0.82f, 0.74f);
    else if (body == BIGO_BODY_MEN && side < 0 && !p->ease) {  /* the pistol, along the arm */
        box(0, -0.55f, 0.18f, 0.18f, 0.95f, 0.26f, 0.16f, 0.16f, 0.18f);
        if (p->attack > 0.05f) lit(0, -1.25f, 0.2f, 0.45f * p->attack, 0.6f * p->attack, 0.45f * p->attack, 1.0f, 0.85f, 0.4f);
    } else if (body == BIGO_BODY_SCIENTIST && side < 0) {   /* the ray: a dish on a coil of their strain */
        box(0, -0.5f, 0.12f, 0.24f, 0.8f, 0.3f, 0.35f, 0.37f, 0.42f);
        lit(0, -0.95f, 0.12f, 0.5f, 0.16f, 0.5f, p->mark[0], p->mark[1], p->mark[2]);
        lit(0, -1.15f, 0.12f, 0.16f, 0.3f, 0.16f, 1, 1, 1);
    } else if (body == BIGO_BODY_FROST) for (int i = -1; i <= 1; i++) lit((float)i * hw * 0.34f, -aw * 1.75f - 0.08f * (float)(i & 1), hw * 0.42f, hw * 0.22f, 0.42f, hw * 0.24f, 0.75f, 0.95f, 1.0f);   /* its fingertips are ice */
    glPopMatrix();
}

/* an arm that ends where it is told to: shoulder, elbow, wrist. In the body's own frame */
static void arm_bar(const Build *b, const float a[3], const float c[3], float w0, float w1, int cell, const float rgb[3], float k) {
    float d[3] = { a[0] - c[0], a[1] - c[1], a[2] - c[2] }, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);   /* up the bar: from its far end to its near one */
    (void)b;
    if (l < 0.05f) return;
    for (int i = 0; i < 3; i++) d[i] /= l;
    float x[3] = { d[1], -d[0], 0 }, z[3], n = sqrtf(x[0] * x[0] + x[1] * x[1]);
    if (n < 0.05f) { x[0] = 1; x[1] = 0; n = 1; }
    x[0] /= n; x[1] /= n;
    z[0] = x[1] * d[2] - x[2] * d[1]; z[1] = x[2] * d[0] - x[0] * d[2]; z[2] = x[0] * d[1] - x[1] * d[0];
    float m[16] = { x[0], x[1], x[2], 0, d[0], d[1], d[2], 0, z[0], z[1], z[2], 0, a[0], a[1], a[2], 1 };
    glPushMatrix(); glMultMatrixf(m);
    bar(0, 0, -l, 0.12f, w0, w0, w1, w1, 0, 0.5f, cell, cell, cell, rgb, k);
    glPopMatrix();
}
static void arm_to(const Build *b, float side, const float to[3], float hip) {
    float s[3] = { side * b->shoulder, hip + b->torso_h - 0.25f, 0.0f }, d[3], l = 0, u = b->upper, w = b->lower, e[3];
    for (int i = 0; i < 3; i++) { d[i] = to[i] - s[i]; l += d[i] * d[i]; }
    l = sqrtf(l); if (l < 0.1f) return;
    for (int i = 0; i < 3; i++) d[i] /= l;
    float k = (l + 0.12f) / (u + w); if (k > 1.0f) { u *= k; w *= k; }          /* a reach is a stretch */
    float at = (u * u - w * w + l * l) / (2 * l), out = u * u - at * at; out = out > 0 ? sqrtf(out) : 0;
    float p[3] = { side * 0.55f, -1.0f, -0.35f }, q = p[0] * d[0] + p[1] * d[1] + p[2] * d[2], n = 0;   /* elbows go down and out */
    for (int i = 0; i < 3; i++) { p[i] -= d[i] * q; n += p[i] * p[i]; }
    n = n > 1e-4f ? sqrtf(n) : 1;
    for (int i = 0; i < 3; i++) e[i] = s[i] + d[i] * at + p[i] / n * out;
    arm_bar(b, s, e, b->arm_w * 0.94f, b->arm_w * 1.20f, INK_CLOTH, g_arm_cloth ? g_arm_cloth : b->cloth, 1.0f);
    arm_bar(b, e, to, b->arm_w * 0.78f, b->arm_w * 0.98f, INK_CLOTH, g_arm_cloth ? g_arm_cloth : b->cloth, 0.94f);
    box(to[0], to[1], to[2], b->arm_w * 0.95f, b->arm_w * 0.95f, b->arm_w * 0.95f, C(b->skin));
}

/* ---- a citizen, who for now is a pirate (PARENA cav-fashion). g_who says which: their coat, their trousers, the one bright thing they
 * have on, their hat. At work the same, with a badge, an apron or gold on the shoulders */
static void rgb(int kind, float k, float out[3]) { citizen_avatar_rgb(g_who, kind, out); for (int i = 0; i < 3; i++) out[i] *= k; }
static void pirate(const Build *b, const BigoBodyPose *p) {
    static const float LINEN[3] = { 0.91f, 0.88f, 0.78f }, LEATHER[3] = { 0.34f, 0.21f, 0.12f }, BRASS[3] = { 0.86f, 0.66f, 0.24f }, STEEL[3] = { 0.62f, 0.64f, 0.67f };
    float h = b->torso_h, cd = b->depth, z = cd * 0.5f, coat[3], sash[3]; int job = g_who->job, top = g_who->top;
    rgb(0, 1.0f, coat); rgb(2, 1.0f, sash);
    int coated = top == 1 || top == 4 || top == 5;
    box(0, h * 0.62f, z + 0.02f, coated ? 0.50f : 0.62f, h * 0.70f, 0.06f, C(LINEN));                                         /* the shirt, open at the neck */
    box(0, h * 0.95f, z - 0.06f, 0.30f, 0.26f, 0.10f, C(b->skin));
    if (!coated) for (int k = 0; k < 4 && !g_far; k++) box(0, h * (0.36f + 0.15f * (float)k), 0, b->chest_w * 1.075f, 0.13f, cd * 1.03f, C(top == 0 ? LINEN : sash));      /* stripes */
    if (coated) {                                                                                                         /* a coat to the knee, open, its edges and cuffs in brass */
        const float *trim = top == 5 ? sash : BRASS; float sway = 4.0f * sinf((float)p->now_ms * 0.0017f + (float)p->id);
        for (int s = -1; s <= 1; s += 2) {
            glPushMatrix(); glTranslatef((float)s * b->waist_w * 0.30f, 0.0f, 0.0f); glRotatef((float)s * 5.0f, 0, 0, 1); glRotatef(sway * 0.4f + 78.0f * p->sit, -1, 0, 0);
            if (p->sit < 0.5f) { box(0, -0.85f, -0.02f, b->waist_w * 0.56f, 1.95f, cd + 0.26f, coat[0] * 0.90f, coat[1] * 0.90f, coat[2] * 0.90f); if (!g_far) box(0, -1.76f, -0.02f, b->waist_w * 0.58f, 0.12f, cd + 0.30f, C(trim)); }
            glPopMatrix();
            box((float)s * 0.34f, h * 0.52f, z + 0.05f, 0.12f, h * 0.92f, 0.06f, C(trim));
            if (!g_far) for (int k = 0; k < 3; k++) box((float)s * 0.52f, h * (0.34f + 0.22f * (float)k), z + 0.05f, 0.11f, 0.11f, 0.07f, C(BRASS));
        }
    }
    bar(0, 0, -0.16f, 0.30f, b->waist_w * 1.08f, cd * 1.08f, b->waist_w * 1.10f, cd * 1.10f, 0, 0.35f, INK_CLOTH, INK_CLOTH, INK_CLOTH, sash, 1.0f);      /* a sash, and its end */
    box(b->waist_w * 0.30f, -0.52f, z + 0.06f, 0.30f, 0.86f, 0.08f, sash[0] * 0.86f, sash[1] * 0.86f, sash[2] * 0.86f);
    if (g_far) return;
    box(-0.02f, 0.07f, z + 0.10f, 0.32f, 0.34f, 0.08f, C(BRASS));                                                            /* the buckle */
    if (job == CITIZEN_JOB_SECURITY) {                                                                                       /* a badge, and what he is there with */
        box(b->chest_w * 0.27f, h * 0.76f, z + 0.10f, 0.30f, 0.34f, 0.06f, C(BRASS));
        box(-b->waist_w * 0.5f - 0.16f, -0.30f, 0.06f, 0.18f, 0.75f, 0.42f, 0.14f, 0.12f, 0.11f);
    } else if (job == CITIZEN_JOB_CHIEF) for (int s = -1; s <= 1; s += 2) {                                                  /* gold on both shoulders */
        box((float)s * (b->shoulder - 0.06f), h - 0.02f, 0, 0.72f, 0.16f, 0.78f, C(BRASS)); for (int k = -1; k <= 1; k++) box((float)s * (b->shoulder + 0.24f), h - 0.20f, 0.24f * (float)k, 0.12f, 0.30f, 0.14f, 0.95f, 0.78f, 0.34f);
    } else if (job == CITIZEN_JOB_SHOP) box(0, h * 0.10f, z + 0.12f, b->waist_w * 0.92f, h * 1.05f, 0.06f, 0.86f, 0.84f, 0.78f);     /* an apron */
    else if (job == CITIZEN_JOB_RECEPTION) { box(0, h * 0.88f, z + 0.10f, 0.44f, 0.24f, 0.12f, C(LINEN)); box(0, h * 0.74f, z + 0.11f, 0.30f, 0.26f, 0.08f, 0.98f, 0.97f, 0.94f); }
    else if (job == CITIZEN_JOB_ASSISTANT || job == CITIZEN_JOB_DESK) box(-b->chest_w * 0.24f, h * 0.62f, z + 0.10f, 0.26f, 0.36f, 0.04f, 0.94f, 0.94f, 0.90f);     /* a pass on a string */
    if (job) return;
    glPushMatrix(); glTranslatef(0, h * 0.52f, 0); glRotatef(-40.0f, 0, 0, 1); box(0, 0, z + 0.09f, 0.20f, h * 1.20f, 0.06f, C(LEATHER)); box(0, 0, -z - 0.09f, 0.20f, h * 1.20f, 0.06f, C(LEATHER)); glPopMatrix();      /* a belt over one shoulder */
    if (g_who->carry == 1) {                                                                                                 /* a sack */
        bar(0, -z - 0.42f, h * 0.10f, h * 0.86f, 1.15f, 0.72f, 0.92f, 0.62f, 0, 0.6f, INK_CLOTH, INK_CLOTH, INK_CLOTH, LINEN, 0.72f); box(0, h * 0.92f, -z - 0.40f, 0.34f, 0.24f, 0.34f, C(LEATHER));
    } else if (g_who->carry == 2) {                                                                                          /* a cutlass at the hip */
        glPushMatrix(); glTranslatef(b->waist_w * 0.5f + 0.16f, -0.05f, 0.0f); glRotatef(28.0f - 50.0f * p->sit, 1, 0, 0);
        box(0, -1.05f, 0, 0.12f, 2.1f, 0.30f, C(LEATHER)); box(0, 0.10f, 0, 0.20f, 0.10f, 0.56f, C(BRASS)); box(0, 0.36f, 0, 0.13f, 0.46f, 0.15f, 0.22f, 0.15f, 0.10f); box(0, 0.32f, 0.22f, 0.08f, 0.50f, 0.08f, C(STEEL)); glPopMatrix();
    }
}
/* what is on their head. s: the head's side */
static void pirate_hat(const Build *b, float s) {
    static const float FELT[3] = { 0.16f, 0.13f, 0.13f }, BRASS[3] = { 0.86f, 0.66f, 0.24f }; float cloth[3], coat[3]; int cut = g_who->cut, job = g_who->job; (void)b;
    rgb(2, 1.0f, cloth); rgb(0, 0.55f, coat);
    if (cut == 1 || cut == 2) {                  /* three corners: a crown, and a brim turned up on three sides */
        const float *felt = job == CITIZEN_JOB_CHIEF ? coat : FELT, *edge = job == CITIZEN_JOB_CHIEF || job == CITIZEN_JOB_SECURITY ? BRASS : cloth;
        bar(0, -s * 0.02f, s * 0.92f, s * 1.42f, s * 1.10f, s * 1.12f, s * 0.86f, s * 0.88f, 0, 0.5f, INK_CLOTH, INK_CLOTH, INK_CLOTH, felt, 1.15f);
        for (int k = 0; k < 3; k++) {
            glPushMatrix(); glRotatef(60.0f + 120.0f * (float)k, 0, 1, 0); glTranslatef(0, s * 0.98f, s * 0.62f); glRotatef(24.0f, 1, 0, 0);
            box(0, s * 0.18f, 0, s * 1.62f, s * 0.42f, 0.10f, felt[0] * 1.1f, felt[1] * 1.1f, felt[2] * 1.1f); box(0, s * 0.40f, 0, s * 1.66f, 0.08f, 0.14f, C(edge)); glPopMatrix();
        }
        if (job == CITIZEN_JOB_CHIEF && !g_far) { glPushMatrix(); glTranslatef(s * 0.46f, s * 1.40f, -s * 0.20f); glRotatef(-34.0f, 1, 0, 0); glRotatef(-16.0f, 0, 0, 1); box(0, s * 0.42f, 0, 0.10f, s * 0.95f, s * 0.30f, 0.95f, 0.94f, 0.90f); glPopMatrix(); }      /* a feather */
        if (job == CITIZEN_JOB_SECURITY && !g_far) box(0, s * 1.16f, s * 0.60f, 0.26f, 0.28f, 0.08f, C(BRASS));
    } else if (cut == 0 || cut == 3) {           /* a scarf, tied at the side */
        bar(0, -s * 0.02f, s * 0.84f, s * 1.22f, s * 1.08f, s * 1.10f, s * 0.80f, s * 0.84f, 0, 0.5f, INK_CLOTH, INK_CLOTH, INK_CLOTH, cloth, 1.0f);
        if (!g_far) { box(-s * 0.56f, s * 0.86f, -s * 0.26f, 0.24f, 0.24f, 0.24f, cloth[0] * 0.85f, cloth[1] * 0.85f, cloth[2] * 0.85f);
            for (int k = 0; k < 2; k++) { glPushMatrix(); glTranslatef(-s * 0.60f, s * 0.82f, -s * 0.30f); glRotatef(-14.0f - 24.0f * (float)k, 0, 0, 1); glRotatef(18.0f + 14.0f * (float)k, 1, 0, 0); box(0, -0.34f, 0, 0.18f, 0.66f, 0.07f, C(cloth)); glPopMatrix(); } }
    }
}
/* the hair under it, and the beard. rot: 0..1, how much of it is gone */
static void pirate_hair(float s, float gone) {
    const float *hc = g_hair; int cut = g_who->cut; float f = s * 0.5f;
    if (cut == 4 || cut == 2) bar(0, -s * 0.05f, s * 0.70f, s * 1.13f, s * 1.02f, s * 1.03f, s * 0.74f, s * 0.78f, 0, 0.45f, INK_HAIR, INK_HAIR, INK_HAIR, hc, cut == 4 ? 0.75f : 1.0f);
    else bar(0, -s * 0.05f, s * 0.80f, s * 1.18f, s * 1.05f, s * 1.08f, s * 0.76f, s * 0.80f, 0, 0.45f, INK_HAIR, INK_HAIR, INK_HAIR, hc, 1.0f);
    if (gone > 0.5f) return;
    if (cut == 1) { bar(0, -s * 0.34f, -s * 0.36f, s * 0.92f, s * 1.10f, s * 0.42f, s * 1.10f, s * 0.60f, 0, 0.35f, INK_HAIR, INK_HAIR, INK_HAIR, hc, 0.92f); for (int i = -1; i <= 1; i += 2) box((float)i * s * 0.52f, s * 0.42f, -s * 0.04f, s * 0.12f, s * 0.95f, s * 0.42f, C(hc)); }
    else if (cut == 3) { bar(0, -s * 0.55f, s * 0.44f, s * 0.86f, s * 0.34f, s * 0.36f, s * 0.46f, s * 0.42f, 0, 0.6f, INK_HAIR, INK_HAIR, INK_HAIR, hc, 0.95f); bar(0, -s * 0.70f, -s * 0.30f, s * 0.52f, s * 0.12f, s * 0.12f, s * 0.26f, s * 0.24f, 0, 0.5f, INK_HAIR, INK_HAIR, INK_HAIR, hc, 0.9f); }
    else bar(0, -s * 0.40f, s * 0.30f, s * 0.92f, s * 0.92f, s * 0.26f, s * 1.02f, s * 0.36f, 0, 0.35f, INK_HAIR, INK_HAIR, INK_HAIR, hc, 0.92f);
    if (g_far && g_who->beard < 2) return;
    if (g_who->beard >= 1) for (int i = -1; i <= 1; i += 2) { glPushMatrix(); glTranslatef((float)i * s * 0.14f, s * 0.41f, f + 0.05f); glRotatef((float)i * -12.0f, 0, 0, 1); box(0, 0, 0, s * 0.28f, s * 0.10f, 0.10f, C(hc)); glPopMatrix(); }
    if (g_who->beard >= 2) { bar(0, f * 0.62f, g_who->beard == 3 ? -s * 0.34f : -s * 0.06f, s * 0.26f, s * (g_who->beard == 3 ? 0.40f : 0.62f), s * 0.34f, s * 0.86f, s * 0.60f, 0, 0.45f, INK_HAIR, INK_HAIR, INK_HAIR, hc, 0.95f);
        for (int i = -1; i <= 1; i += 2) box((float)i * s * 0.46f, s * 0.42f, s * 0.16f, s * 0.12f, s * 0.44f, s * 0.44f, C(hc)); }
}

/* THE BIG O in something else than his coat (BIGO_WEARS_*). The orange is his, whatever he has on */
#define HIS_ORANGE 0.98f, 0.46f, 0.12f
static void dress_you(const Build *b, const BigoBodyPose *p) {
    float h = b->torso_h, cd = b->depth, z = cd * 0.5f, t = (float)p->now_ms * 0.001f, sw = 0.08f * sinf(t * 1.9f), up = p->drop > 0 ? p->drop * 0.62f : 0.0f; const float *c = b->cloth;
    switch (p->look) {
    case BIGO_WEARS_SUIT:
        box(0, h * 0.62f, z + 0.03f, 0.56f, h * 0.70f, 0.07f, 0.95f, 0.95f, 0.93f); box(0, h * 0.58f, z + 0.08f, 0.17f, h * 0.56f, 0.05f, HIS_ORANGE); box(0, h * 0.90f, z + 0.10f, 0.24f, 0.16f, 0.07f, 0.84f, 0.36f, 0.08f);
        for (int s = -1; s <= 1; s += 2) { glPushMatrix(); glTranslatef((float)s * 0.36f, h * 0.64f, z + 0.07f); glRotatef((float)s * -14.0f, 0, 0, 1); box(0, 0, 0, 0.24f, h * 0.66f, 0.08f, c[0] * 1.22f, c[1] * 1.22f, c[2] * 1.22f); glPopMatrix(); }      /* lapels */
        box(0, -0.30f, 0, b->waist_w + 0.24f, 0.95f, cd + 0.20f, c[0] * 0.95f, c[1] * 0.95f, c[2] * 0.95f);
        if (!g_far) { box(b->chest_w * 0.34f, h * 0.70f, z + 0.10f, 0.26f, 0.12f, 0.05f, HIS_ORANGE); box(0, h * 0.16f, z + 0.12f, 0.10f, 0.10f, 0.05f, 0.14f, 0.15f, 0.18f); }      /* a handkerchief, a button */
        break;
    case BIGO_WEARS_SMOCK: {
        float low = -1.70f + up; if (low > -0.45f) low = -0.45f;
        bar(0, -0.02f, -0.30f, h * 0.20f, b->waist_w * 1.10f, cd * 1.02f, b->waist_w * 1.08f, cd * 1.02f, 0, 0.35f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, c, 0.96f);
        box(0, h * 0.42f, z + 0.03f, 0.50f, h * 1.16f, 0.06f, 0.18f, 0.24f, 0.34f); box(0, h * 0.62f, z + 0.07f, 0.13f, h * 0.50f, 0.04f, HIS_ORANGE);
        for (int s = -1; s <= 1; s += 2) {      /* open in front: two tails and two lapels */
            bar((float)s * b->waist_w * 0.36f, -cd * 0.06f, low, 0.10f, b->waist_w * 0.60f, cd * 1.38f, b->waist_w * 0.55f, cd * 1.10f, -0.12f - sw, 0.25f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, c, 0.96f);
            glPushMatrix(); glTranslatef((float)s * 0.36f, h * 0.66f, z + 0.06f); glRotatef((float)s * -11.0f, 0, 0, 1); box(0, 0, 0, 0.24f, h * 0.64f, 0.08f, 0.98f, 0.98f, 0.98f); glPopMatrix();
        }
        if (!g_far) {      /* pens in the pocket, a pass */
            box(b->chest_w * 0.33f, h * 0.60f, z + 0.10f, 0.36f, 0.36f, 0.05f, 0.80f, 0.82f, 0.86f); for (int i = 0; i < 3; i++) box(b->chest_w * 0.33f - 0.10f + 0.10f * (float)i, h * 0.60f + 0.24f, z + 0.12f, 0.05f, 0.18f, 0.05f, i == 1 ? 0.80f : 0.12f, i == 1 ? 0.12f : 0.16f, i == 1 ? 0.10f : 0.44f);
            box(-b->chest_w * 0.33f, h * 0.60f, z + 0.11f, 0.30f, 0.40f, 0.04f, HIS_ORANGE); box(-b->chest_w * 0.33f, h * 0.64f, z + 0.14f, 0.18f, 0.16f, 0.03f, 0.96f, 0.96f, 0.94f);
        }
        break; }
    case BIGO_WEARS_OVERALLS: {
        const float *a = k_wears[BIGO_WEARS_OVERALLS].arm; const float brass[3] = { 0.86f, 0.66f, 0.24f };
        bar(0, 0, h * 0.62f, h * 0.99f, b->chest_w * 1.03f, cd * 1.04f, b->chest_w * 1.09f, cd * 0.97f, 0, 0.35f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, a, 1.0f);      /* the shirt over the bib */
        box(0, h * 0.60f, z + 0.05f, b->chest_w * 0.62f, h * 0.50f, 0.07f, c[0] * 1.08f, c[1] * 1.08f, c[2] * 1.08f);
        for (int s = -1; s <= 1; s += 2) {      /* braces: up over the shoulders and crossed behind */
            box((float)s * b->chest_w * 0.26f, h * 0.88f, z + 0.05f, 0.20f, h * 0.34f, 0.08f, c[0] * 0.9f, c[1] * 0.9f, c[2] * 0.9f); box((float)s * b->chest_w * 0.26f, h * 1.03f, 0, 0.20f, 0.08f, cd * 1.06f, c[0] * 0.9f, c[1] * 0.9f, c[2] * 0.9f);
            glPushMatrix(); glTranslatef((float)s * 0.22f, h * 0.78f, -z - 0.05f); glRotatef((float)s * -20.0f, 0, 0, 1); box(0, 0, 0, 0.20f, h * 0.56f, 0.07f, c[0] * 0.9f, c[1] * 0.9f, c[2] * 0.9f); glPopMatrix();
            if (!g_far) box((float)s * b->chest_w * 0.26f, h * 0.76f, z + 0.11f, 0.16f, 0.16f, 0.05f, C(brass));
        }
        box(0, -0.10f, 0, b->waist_w * 1.10f, 0.52f, cd * 1.12f, c[0] * 0.92f, c[1] * 0.92f, c[2] * 0.92f);
        if (!g_far) {
            box(0, h * 0.58f, z + 0.10f, 0.50f, 0.34f, 0.04f, c[0] * 0.78f, c[1] * 0.78f, c[2] * 0.78f); box(0, h * 0.66f, z + 0.13f, 0.30f, 0.14f, 0.03f, HIS_ORANGE);      /* a pocket with his name over it */
            box(b->waist_w * 0.60f, -0.18f, z * 0.4f, 0.12f, 0.34f, 0.34f, C(brass)); for (int i = 0; i < 3; i++) box(b->waist_w * 0.62f, -0.46f, z * 0.4f - 0.11f + 0.11f * (float)i, 0.05f, 0.34f - 0.05f * (float)i, 0.07f, 0.72f, 0.73f, 0.76f);      /* the keys to everything */
            box(-b->waist_w * 0.34f, -0.36f, -z - 0.09f, 0.44f, 0.66f, 0.08f, 0.88f, 0.84f, 0.74f);      /* a rag out of the back pocket */
        }
        break; }
    case BIGO_WEARS_FIELD: {
        static const float VEST[3] = { 0.26f, 0.27f, 0.18f }, PACK[3] = { 0.42f, 0.31f, 0.19f }, STRAP[3] = { 0.20f, 0.16f, 0.11f };
        bar(0, 0, h * 0.18f, h * 0.92f, b->waist_w * 1.12f, cd * 1.16f, b->chest_w * 1.04f, cd * 1.12f, 0, 0.32f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, VEST, 1.0f);
        box(0, h * 0.58f, cd * 0.58f, 0.10f, h * 0.66f, 0.06f, HIS_ORANGE);      /* the zip */
        bar(0, 0, -0.20f, 0.16f, b->waist_w * 1.13f, cd * 1.16f, b->waist_w * 1.13f, cd * 1.16f, 0, 0.35f, INK_BELT, INK_BELT, INK_BELT, STRAP, 1.0f);
        bar(0, -cd * 0.62f - 0.34f, h * 0.10f, h * 0.98f, 1.22f, 0.72f, 1.08f, 0.60f, 0, 0.35f, INK_CLOTH, INK_CLOTH, INK_CLOTH, PACK, 1.0f);
        { glPushMatrix(); glTranslatef(0, h * 1.08f, -cd * 0.62f - 0.30f); box(0, 0, 0, 1.50f, 0.40f, 0.42f, 0.36f, 0.40f, 0.44f); for (int s = -1; s <= 1; s += 2) box((float)s * 0.44f, 0, 0, 0.10f, 0.44f, 0.46f, C(STRAP)); glPopMatrix(); }      /* a bedroll */
        if (!g_far) {
            for (int s = -1; s <= 1; s += 2) { box((float)s * b->chest_w * 0.30f, h * 0.72f, cd * 0.60f, 0.42f, 0.36f, 0.14f, VEST[0] * 1.25f, VEST[1] * 1.25f, VEST[2] * 1.25f); box((float)s * b->chest_w * 0.30f, h * 0.34f, cd * 0.60f, 0.46f, 0.42f, 0.18f, VEST[0] * 1.15f, VEST[1] * 1.15f, VEST[2] * 1.15f); box((float)s * b->chest_w * 0.44f, h * 0.99f, 0, 0.18f, 0.10f, cd * 1.18f, C(STRAP)); }
            for (int i = 0; i < 3; i++) lit(0.62f + 0.17f * (float)i, h * 0.40f, -cd * 0.62f - 0.34f, 0.10f, 0.52f, 0.20f, i == 1 ? 0.98f : 0.45f, i == 1 ? 0.46f : 0.90f, i == 1 ? 0.12f : 0.40f);      /* tubes of what he came for, down the side of the pack */
        }
        break; }
    default: break;
    }
}
/* and on his head: green all over, ears, and nothing up there but what goes with it */
static void head_you(const Build *b, const BigoBodyPose *p, float s, float f) {
    const float *k = b->skin, *c = b->cloth;
    if (p->look != BIGO_WEARS_OVERALLS) bar(0, -s * 0.02f, s * 0.84f, s * 1.14f, s * 0.90f, s * 0.95f, s * 0.60f, s * 0.68f, 0, 0.50f, INK_SKIN, INK_PLAIN, INK_PLAIN, k, 1.04f);
    for (int i = -1; i <= 1; i += 2) box((float)i * s * 0.51f, s * 0.58f, -s * 0.06f, s * 0.12f, s * 0.26f, s * 0.20f, k[0] * 0.9f, k[1] * 0.9f, k[2] * 0.9f);
    if (p->look == BIGO_WEARS_SMOCK) {      /* goggles, pushed up */
        box(0, s * 0.97f, 0, s * 1.00f, s * 0.11f, s * 1.04f, 0.15f, 0.15f, 0.17f);
        for (int i = -1; i <= 1; i += 2) { box((float)i * s * 0.22f, s * 0.98f, f, s * 0.36f, s * 0.24f, 0.12f, 0.20f, 0.21f, 0.24f); lit((float)i * s * 0.22f, s * 0.98f, f + 0.07f, s * 0.26f, s * 0.15f, 0.04f, 0.55f, 0.86f, 0.90f); }
    } else if (p->look == BIGO_WEARS_OVERALLS) {      /* a cap */
        bar(0, -s * 0.03f, s * 0.82f, s * 1.18f, s * 1.08f, s * 1.12f, s * 0.92f, s * 0.96f, 0, 0.45f, INK_CLOTH, INK_CLOTH, INK_CLOTH, c, 0.92f);
        box(0, s * 0.88f, f + s * 0.20f, s * 0.86f, 0.09f, s * 0.52f, c[0] * 0.70f, c[1] * 0.70f, c[2] * 0.70f); box(0, s * 1.04f, f - 0.01f, s * 0.30f, s * 0.20f, 0.06f, HIS_ORANGE);
    } else if (p->look == BIGO_WEARS_FIELD) {      /* a hat with a brim all round, and a lamp on it */
        static const float HAT[3] = { 0.46f, 0.42f, 0.29f };
        box(0, s * 0.95f, 0, s * 1.62f, 0.09f, s * 1.66f, C(HAT)); bar(0, 0, s * 0.94f, s * 1.36f, s * 1.06f, s * 1.10f, s * 0.86f, s * 0.90f, 0, 0.45f, INK_CLOTH, INK_CLOTH, INK_CLOTH, HAT, 1.06f);
        box(0, s * 1.03f, 0, s * 1.09f, s * 0.12f, s * 1.13f, 0.24f, 0.19f, 0.12f); box(0, s * 1.10f, f + 0.06f, s * 0.26f, s * 0.24f, 0.16f, 0.22f, 0.23f, 0.25f); lit(0, s * 1.10f, f + 0.15f, s * 0.18f, s * 0.16f, 0.04f, 1.0f, 0.95f, 0.72f);
    }
}

/* what each wears on the trunk and the head, in the trunk's frame (0 = the hips, y up, +z forward) */
static void dress(int body, const Build *b, const BigoBodyPose *p) {
    float h = b->torso_h, cd = b->depth, t = (float)p->now_ms * 0.001f + (float)p->id * 0.7f;
    switch (body) {
    case BIGO_BODY_MEN:
        box(0, h * 0.66f, cd * 0.5f + 0.03f, 0.5f, h * 0.62f, 0.07f, 0.92f, 0.92f, 0.95f);              /* shirt */
        if (p->kit == SQUAD_LEAD) {                                                                      /* the one who gives the orders: a red tie, a set on his shoulder and its aerial */
            box(0, h * 0.60f, cd * 0.5f + 0.08f, 0.16f, h * 0.56f, 0.05f, 0.62f, 0.07f, 0.07f);
            box(b->chest_w * 0.42f, h * 0.90f, cd * 0.42f, 0.30f, 0.46f, 0.20f, 0.18f, 0.19f, 0.18f); box(b->chest_w * 0.50f, h * 1.42f, cd * 0.30f, 0.05f, 1.10f, 0.05f, 0.30f, 0.31f, 0.33f);
        } else box(0, h * 0.60f, cd * 0.5f + 0.08f, 0.16f, h * 0.56f, 0.05f, 0.05f, 0.05f, 0.06f);       /* tie */
        box(0, -0.45f, 0, b->waist_w + 0.25f, 1.3f, cd + 0.2f, b->cloth[0], b->cloth[1], b->cloth[2]);  /* the coat's skirt */
        break;
    case BIGO_BODY_SQUAD: {                       /* the shirt and the tie are still under there */
        static const float PLATE[3] = { 0.19f, 0.21f, 0.24f }, POUCH[3] = { 0.24f, 0.25f, 0.24f };
        box(0, h * 0.94f, cd * 0.5f + 0.02f, 0.46f, h * 0.18f, 0.08f, 0.90f, 0.90f, 0.92f); box(0, h * 0.90f, cd * 0.5f + 0.07f, 0.15f, h * 0.24f, 0.05f, 0.58f, 0.06f, 0.06f);
        bar(0, 0, h * 0.20f, h * 0.86f, b->waist_w * 1.14f, cd * 1.22f, b->chest_w * 1.00f, cd * 1.20f, 0, 0.30f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, PLATE, 1.0f);
        bar(0, 0, -0.14f, 0.24f, b->waist_w * 1.12f, cd * 1.16f, b->waist_w * 1.12f, cd * 1.16f, 0, 0.35f, INK_BELT, INK_BELT, INK_BELT, POUCH, 1.0f);
        for (int s = -1; s <= 1; s += 2) bar((float)s * (b->shoulder + 0.02f), 0, h - 0.42f, h + 0.12f, 0.70f, 0.80f, 0.58f, 0.66f, 0, 0.35f, INK_PLAIN, INK_PLAIN, INK_PLAIN, PLATE, 1.12f);
        if (!g_far) {
            for (int i = 0; i < 3; i++) box(0.44f * (float)(i - 1), h * 0.34f, cd * 0.66f, 0.36f, 0.50f, 0.20f, C(POUCH));
            if (p->kit == SQUAD_RAM) for (int i = 0; i < 6; i++) box(-0.52f + 0.21f * (float)i, h * 0.64f, cd * 0.62f, 0.11f, 0.30f, 0.12f, 0.66f, 0.13f, 0.10f);      /* shells across his chest */
            else box(b->chest_w * 0.26f, h * 0.68f, cd * 0.62f, 0.34f, 0.30f, 0.06f, 0.84f, 0.84f, 0.86f);
            box(0, h * 0.62f, -cd * 0.62f, 0.92f, 0.34f, 0.06f, 0.88f, 0.88f, 0.90f);                    /* a white bar on the back, so that they know each other */
        }
        if (p->kit == SQUAD_EYE) box(0, h * 0.95f, -0.02f, b->chest_w * 0.92f, 0.34f, cd * 1.10f, 0.30f, 0.31f, 0.27f);
        box(0, -0.42f, 0, b->waist_w + 0.18f, 0.62f, cd + 0.16f, b->cloth[0], b->cloth[1], b->cloth[2]);
        break; }
    case BIGO_BODY_WALKER:
        if (g_who) break;
        bar(0, -cd * 0.42f, h * 0.76f, h * 1.10f, 0.8f, 0.42f, 1.24f, 0.66f, 0, 0.5f, INK_CLOTH, INK_CLOTH, INK_CLOTH, b->cloth, 0.82f);   /* the hood, down */
        bar(0, cd * 0.55f, h * 0.12f, h * 0.36f, 1.12f, 0.12f, 0.78f, 0.12f, 0, 0, INK_CLOTH, INK_CLOTH, INK_CLOTH, b->cloth, 0.86f);
        break;
    case BIGO_BODY_RUNNER:
        for (int s = -1; s <= 1; s += 2) box((float)s * (b->chest_w * 0.5f + 0.01f), h * 0.5f, 0, 0.05f, h * 0.9f, 0.2f, 0.85f, 0.85f, 0.88f);   /* stripes */
        break;
    case BIGO_BODY_BRUTE:
        {   /* a belly under a butcher's apron */
            const float ap[3] = { 0.62f, 0.58f, 0.51f };
            bar(0, cd * 0.34f, h * 0.02f, h * 0.60f, b->waist_w * 0.88f, cd * 0.86f, b->waist_w * 0.74f, cd * 0.62f, 0, 0.45f, INK_CLOTH, INK_APRON, INK_CLOTH, ap, 1.0f);
            bar(0, cd * 0.40f, -1.15f, h * 0.06f, b->waist_w * 0.78f, cd * 0.62f, b->waist_w * 0.90f, cd * 0.80f, 0, 0.30f, INK_CUFF_RAG, INK_APRON, INK_CUFF_RAG, ap, 0.92f);
        }
        break;
    case BIGO_BODY_ALPHA:
        for (int i = 0; i < 5; i++) box(0, h * (0.15f + 0.2f * (float)i), -cd * 0.5f - 0.3f, 0.2f, 0.28f, 0.8f - 0.08f * (float)i, 0.85f, 0.82f, 0.74f);   /* the spine is out */
        for (int s = -1; s <= 1; s += 2) box((float)s * b->shoulder, h + 0.35f, 0, 0.26f, 0.9f, 0.26f, 0.85f, 0.82f, 0.74f);
        break;
    case BIGO_BODY_FROST: {                       /* a rack of ice on the back, a pauldron of it */
        static const float sp[6][4] = { { -0.6f, 0.95f, 1.9f, -16 }, { 0.0f, 1.05f, 2.5f, 0 }, { 0.6f, 0.95f, 1.8f, 16 }, { -0.35f, 0.55f, 1.3f, -28 }, { 0.4f, 0.5f, 1.4f, 26 }, { 0.0f, 0.4f, 1.2f, 6 } };
        for (int i = 0; i < 6; i++) {
            glPushMatrix();
            glTranslatef(sp[i][0], h * sp[i][1], -cd * 0.5f);
            glRotatef(-42.0f - (float)(i % 3) * 6.0f, 1, 0, 0); glRotatef(-sp[i][3], 0, 0, 1);
            lit(0, sp[i][2] * 0.32f, 0, 0.42f, sp[i][2] * 0.65f, 0.42f, 0.62f, 0.88f, 1.0f);
            lit(0, sp[i][2] * 0.78f, 0, 0.22f, sp[i][2] * 0.45f, 0.22f, 0.90f, 0.98f, 1.0f);
            glPopMatrix();
        }
        lit(b->shoulder, h + 0.05f, 0, 0.95f, 0.45f, 0.95f, 0.70f, 0.92f, 1.0f);
        break; }
    case BIGO_BODY_ROT: {                         /* swollen, and the boils breathe */
        static const float bo[7][3] = { { -0.7f, 0.35f, 1 }, { 0.6f, 0.55f, 1 }, { 0.1f, 0.15f, 1 }, { -0.5f, 0.8f, -1 }, { 0.6f, 0.4f, -1 }, { 0.0f, 0.62f, -1 }, { 0.2f, 0.85f, 1 } };
        float br = 1.0f + 0.05f * sinf(t * 2.2f);
        bar(0, 0.22f, -0.10f, h * 0.36f, b->waist_w * 0.86f, cd * 0.86f, b->waist_w * 1.04f * br, (cd + 0.5f) * br, 0, 0.55f, INK_SKIN, INK_SKIN, INK_SKIN, b->skin, 0.90f);
        bar(0, 0.22f, h * 0.34f, h * 0.74f, b->waist_w * 1.04f * br, (cd + 0.5f) * br, b->waist_w * 0.72f, cd * 0.86f, 0, 0.55f, INK_SKIN, INK_SKIN, INK_SKIN, b->skin, 0.98f);
        for (int i = 0; i < 7; i++) {
            float k = 0.42f + 0.10f * sinf(t * 3.0f + (float)i * 1.7f);
            {   /* a boil: round, near enough, and lit from inside */
                const float y = h * bo[i][1], z = bo[i][2] * ((cd + 0.3f) * 0.5f) * (bo[i][1] > 0.6f ? 0.82f : 1.0f) + 0.20f, c[3] = { 0.85f, 1.0f, 0.35f };
                InkCells cells = { INK_PLAIN, INK_FLAT, INK_FLAT, INK_PLAIN };
                ink_light(-1.0f); ink_bar(2, bo[i][0] * 1.15f, y, z - k * 0.5f, z + k * 0.5f, k * (bo[i][2] > 0 ? 1.3f : 0.7f), k * (bo[i][2] > 0 ? 1.3f : 0.7f), k * (bo[i][2] > 0 ? 0.7f : 1.3f), k * (bo[i][2] > 0 ? 0.7f : 1.3f), 0, 0, 1.0f, cells, c); ink_light(g_light);
            }
        }
        break; }
    case BIGO_BODY_JITTER:
        break;
    case BIGO_BODY_TITAN:
        for (int s = -1; s <= 1; s += 2) {
            bar((float)s * (b->shoulder - 0.1f), 0, h - 0.35f, h + 0.62f, 1.62f, 1.80f, 0.96f, 1.10f, 0, 0.45f, INK_SKIN, INK_SKIN, INK_SKIN, b->cloth, 1.2f);
            { const float bone[3] = { 0.95f, 0.88f, 0.75f }; bar((float)s * (b->shoulder + 0.1f), 0, h + 0.45f, h + 1.35f, 0.46f, 0.46f, 0.10f, 0.10f, 0, 0.5f, INK_BONE, INK_BONE, INK_BONE, bone, 1.0f); }
        }
        lit(0, h * 0.45f, cd * 0.5f + 0.05f, 0.35f, 0.35f, 0.2f, 1.0f, 0.95f, 0.5f);
        break;
    case BIGO_BODY_CLIMBER:
        for (int i = 0; i < 4; i++) box(0, h * (0.2f + 0.24f * (float)i), -cd * 0.5f - 0.15f, 0.22f, 0.3f, 0.5f, 0.95f, 0.90f, 0.75f);
        break;
    case BIGO_BODY_CITIZEN: pirate(b, p); break;
    case BIGO_BODY_HANA:                         /* the coat, to below the knee, open on a white shirt */
        box(0, -0.95f, -0.04f, b->waist_w + 0.34f, 2.3f, cd + 0.30f, 0.14f, 0.15f, 0.19f);
        box(0, -0.95f, cd * 0.5f + 0.13f, 0.26f, 2.2f, 0.05f, 0.07f, 0.07f, 0.09f);
        box(0, h * 0.66f, cd * 0.5f + 0.03f, 0.40f, h * 0.62f, 0.06f, 0.94f, 0.94f, 0.92f);
        for (int s = -1; s <= 1; s += 2) { glPushMatrix(); glTranslatef((float)s * 0.27f, h * 0.70f, cd * 0.5f + 0.07f); glRotatef((float)s * -13.0f, 0, 0, 1); box(0, 0, 0, 0.20f, h * 0.66f, 0.06f, 0.20f, 0.21f, 0.26f); glPopMatrix(); }
        box(0, 0.10f, cd * 0.5f + 0.05f, b->waist_w * 1.04f, 0.20f, 0.07f, 0.08f, 0.08f, 0.10f);
        if (p->look) {                           /* the case hangs by her knee */
            box(-b->shoulder - 0.42f, -1.55f, 0.08f, 0.52f, 1.45f, 2.05f, 0.035f, 0.035f, 0.045f);
            box(-b->shoulder - 0.42f, -0.72f, 0.08f, 0.14f, 0.14f, 0.70f, 0.48f, 0.48f, 0.50f); for (int e = -1; e <= 1; e += 2) box(-b->shoulder - 0.70f, -1.05f, 0.08f + 0.62f * (float)e, 0.06f, 0.24f, 0.22f, 0.70f, 0.66f, 0.50f);
        }
        break;
    case BIGO_BODY_YOU: {                        /* the coat, open in front and slit behind, a strap across, and the mark on the back */
        if (p->look) { dress_you(b, p); break; }
        const float *c = b->cloth; float low = -1.55f + (p->drop > 0 ? p->drop * 0.62f : 0.0f), sw = 0.10f * sinf(t * 1.9f); if (low > -0.35f) low = -0.35f;
        for (int s = -1; s <= 1; s += 2) {
            const float side[3] = { c[0] * 0.92f, c[1] * 0.92f, c[2] * 0.92f };
            bar((float)s * b->waist_w * 0.36f, -cd * 0.10f, low, 0.10f, b->waist_w * 0.62f, cd * 1.42f, b->waist_w * 0.56f, cd * 1.10f, -0.16f - sw, 0.25f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, side, 1.0f);
            glPushMatrix(); glTranslatef((float)s * 0.33f, h * 0.60f, cd * 0.5f + 0.05f); glRotatef((float)s * -10.0f, 0, 0, 1); box(0, 0, 0, 0.30f, h * 0.78f, 0.10f, c[0] * 1.25f, c[1] * 1.22f, c[2] * 1.22f); glPopMatrix();      /* its lapels */
        }
        box(0, h * 0.52f, cd * 0.5f + 0.02f, 0.44f, h * 0.90f, 0.06f, 0.13f, 0.13f, 0.15f);                                      /* a black shirt */
        if (!g_far) {
            glPushMatrix(); glTranslatef(0, h * 0.55f, cd * 0.5f + 0.09f); glRotatef(38.0f, 0, 0, 1); box(0, 0, 0, 0.17f, h * 1.16f, 0.10f, 0.24f, 0.17f, 0.11f); glPopMatrix();
            for (int i = 0; i < 3; i++) box(-b->waist_w * 0.40f + 0.34f * (float)i, -0.10f, cd * 0.62f, 0.24f, 0.36f, 0.18f, 0.24f, 0.17f, 0.11f);      /* what a man carries on his belt */
        }
        box(0, 0.10f, 0, b->waist_w * 1.12f, 0.20f, cd * 1.14f, 0.20f, 0.14f, 0.10f);
        if (ink_in_hull()) break;
        for (int i = 0; i < 12; i++) {           /* the O */
            float a = ((float)i + 0.5f) * 0.5235988f, x = cosf(a) * 0.52f, y = sinf(a) * 0.52f;
            glPushMatrix(); glTranslatef(x, h * 0.56f + y, -cd * 0.5f - 0.05f); glRotatef(a * 57.29578f, 0, 0, 1); box(0, 0, 0, 0.17f, 0.31f, 0.05f, 0.98f, 0.46f, 0.12f); glPopMatrix();
        }
        break; }
    case BIGO_BODY_SCIENTIST: {
        float gl = 0.75f + 0.25f * sinf(t * 4.0f);
        box(0, -0.75f, -0.05f, b->waist_w + 0.35f, 1.9f, cd + 0.3f, 0.88f, 0.89f, 0.92f);               /* the coat, to the knee */
        box(0, h * 0.5f, cd * 0.5f + 0.03f, 0.42f, h * 0.95f, 0.06f, 0.22f, 0.24f, 0.30f);
        box(0, h * 0.55f, cd * 0.5f + 0.07f, 0.16f, h * 0.7f, 0.05f, p->mark[0], p->mark[1], p->mark[2]);
        box(0, h * 0.55f, -cd * 0.5f - 0.45f, 1.15f, 1.9f, 0.8f, 0.30f, 0.32f, 0.36f);                  /* the tank */
        lit(0, h * 0.55f, -cd * 0.5f - 0.52f, 0.85f, 1.5f, 0.85f, p->mark[0] * gl, p->mark[1] * gl, p->mark[2] * gl);
        lit(0, h * 0.55f + 1.35f, -cd * 0.5f - 0.45f, 0.12f, 0.9f, 0.12f, p->mark[0], p->mark[1], p->mark[2]);
        break; }
    default: break;
    }
}

static void head(int body, const Build *b, const BigoBodyPose *p) {
    float s = b->head, f = s * 0.5f + 0.03f, t = (float)p->now_ms * 0.001f + (float)p->id;
    glTranslatef(0, b->torso_h + 0.12f, body == BIGO_BODY_CLIMBER || body == BIGO_BODY_TITAN ? b->depth * 0.45f : 0.05f);
    glRotatef(-b->lean * 0.9f, 1, 0, 0);
    if (LIVING(body) && p->turn != 0.0f) glRotatef(p->turn, 0, 1, 0);
    if (p->cower > 0) glRotatef(34.0f * p->cower, 1, 0, 0);
    if (body == BIGO_BODY_SHAMBLER) glRotatef(22.0f, 0, 0, 1);
    else if (body == BIGO_BODY_JITTER) glRotatef(p->dead ? 0 : 14.0f * sinf(t * 23.0f), 0, 1, 0);
    else if (!LIVING(body)) glRotatef(6.0f * sinf(t * 1.7f), 0, 0, 1);
    if (LIVING(body) || g_far) {
        bar(0, 0, 0, s * 0.62f, s * 0.70f, s * 0.80f, s * 0.92f, s, 0, 0.40f, INK_SKIN, INK_PLAIN, body == BIGO_BODY_YOU ? INK_SKIN : INK_HEAD, b->skin, 1.0f);      /* (his has no hole in it) */
        if (body == BIGO_BODY_YOU) bar(0, 0, s * 0.60f, s * 0.90f, s * 0.92f, s, s * 0.88f, s * 0.92f, 0, 0.45f, INK_SKIN, INK_PLAIN, INK_PLAIN, b->skin, 0.90f);
        else bar(0, 0, s * 0.60f, s * 1.10f, s * 0.92f, s, s * 0.72f, s * 0.78f, 0, 0.45f, INK_SKIN, INK_PLAIN, INK_PLAIN, b->skin, 1.04f);
    } else {
        /* a skull: a crown, a face that narrows to the teeth, and a jaw of its own that drops when it bites */
        float drop = 9.0f + 20.0f * p->attack + (p->dead ? 8.0f : 3.0f * sinf(t * 2.3f));
        const float eye[3] = { 0.07f, 0.05f, 0.05f }, gum[3] = { 0.30f, 0.05f, 0.05f }, tooth[3] = { 0.82f, 0.76f, 0.58f };
        bar(0, 0, s * 0.30f, s * 0.86f, s * 0.76f, s * 0.84f, s * 0.96f, s * 1.02f, 0, 0.38f, INK_HEAD, INK_FACE, INK_HEAD, b->skin, 1.0f);
        bar(0, -s * 0.02f, s * 0.84f, s * 1.14f, s * 0.95f, s * 1.00f, s * 0.60f, s * 0.66f, 0, 0.50f, INK_SKIN, INK_SKIN, INK_SKIN, b->skin, 1.05f);
        for (int i = -1; i <= 1; i += 2) {                                                   /* the brow comes down in the middle */
            glPushMatrix(); glTranslatef((float)i * s * 0.23f, s * 0.79f, f - 0.04f); glRotatef((float)i * 15.0f, 0, 0, 1);
            box(0, 0, 0, s * 0.42f, s * 0.13f, 0.18f, b->skin[0] * 1.02f, b->skin[1] * 1.02f, b->skin[2] * 1.02f); glPopMatrix();
            box((float)i * s * 0.47f, s * 0.56f, -s * 0.04f, s * 0.10f, s * 0.24f, s * 0.20f, b->skin[0] * 0.9f, b->skin[1] * 0.9f, b->skin[2] * 0.9f);
        }
        if (!ink_in_hull()) {
            bar(0, 0, s * 0.10f, s * 0.36f, s * 0.60f, s * 0.80f, s * 0.68f, s * 0.86f, 0, 0.30f, INK_PLAIN, INK_PLAIN, INK_PLAIN, gum, 1.0f);   /* the mouth behind the teeth */
            bar(0, f - s * 0.10f, s * 0.24f, s * 0.34f, s * 0.42f, 0.10f, s * 0.46f, 0.12f, 0, 0, INK_TEETH, INK_TEETH, INK_TEETH, tooth, 1.0f);
            for (int i = -1; i <= 1; i += 2) box((float)i * s * 0.22f, s * 0.66f, f - 0.02f, s * 0.28f, s * 0.19f, 0.04f, C(eye));
        }
        glPushMatrix();
        glTranslatef(0, s * 0.30f, -s * 0.22f); glRotatef(drop, 1, 0, 0);
        bar(0, s * 0.26f, -s * 0.34f, -s * 0.10f, s * 0.56f, s * 0.72f, s * 0.72f, s * 0.84f, 0, 0.42f, INK_SKIN, INK_SKIN, INK_SKIN, b->skin, 0.96f);
        if (!ink_in_hull()) bar(0, s * 0.62f, -s * 0.12f, -s * 0.02f, s * 0.44f, 0.10f, s * 0.40f, 0.08f, 0, 0, INK_TEETH, INK_TEETH, INK_TEETH, tooth, 0.95f);
        glPopMatrix();
    }
    switch (body) {
    case BIGO_BODY_MEN:
        box(0, s * 0.68f, f, s * 0.86f, s * 0.2f, 0.06f, 0.02f, 0.02f, 0.03f);                          /* the glasses */
        box(0, s * 1.08f, 0, s * 1.55f, 0.1f, s * 1.6f, 0.05f, 0.05f, 0.06f);                           /* the hat */
        box(0, s * 1.33f, 0, s * 0.98f, 0.45f, s * 1.0f, 0.06f, 0.06f, 0.08f);
        box(0, s * 1.18f, 0, s * 1.0f, 0.12f, s * 1.02f, 0.30f, 0.05f, 0.05f);
        return;
    case BIGO_BODY_SQUAD: {                      /* a mask, a strip of face, the glasses all the same, and a helmet */
        static const float HAT[3] = { 0.17f, 0.18f, 0.21f };
        box(0, s * 0.66f, f - 0.01f, s * 0.80f, s * 0.26f, 0.05f, 0.78f, 0.62f, 0.52f);
        if (p->kit == SQUAD_EYE) { box(0, s * 0.68f, f + 0.03f, s * 0.90f, s * 0.20f, 0.06f, 0.02f, 0.02f, 0.03f); box(-s * 0.22f, s * 0.68f, f + 0.14f, s * 0.30f, s * 0.30f, 0.26f, 0.10f, 0.10f, 0.11f); if (!p->dead) lit(-s * 0.22f, s * 0.68f, f + 0.28f, s * 0.18f, s * 0.18f, 0.04f, 1.0f, 0.10f, 0.08f); }
        else box(0, s * 0.68f, f + 0.03f, s * 0.90f, s * 0.20f, 0.06f, 0.02f, 0.02f, 0.03f);
        bar(0, -s * 0.03f, s * 0.80f, s * 1.10f, s * 1.18f, s * 1.24f, s * 1.10f, s * 1.14f, 0, 0.45f, INK_PLAIN, INK_PLAIN, INK_PLAIN, HAT, 1.0f);
        bar(0, -s * 0.03f, s * 1.10f, s * 1.34f, s * 1.10f, s * 1.14f, s * 0.66f, s * 0.72f, 0, 0.45f, INK_PLAIN, INK_PLAIN, INK_PLAIN, HAT, 1.10f);
        for (int i = -1; i <= 1; i += 2) box((float)i * s * 0.56f, s * 0.60f, -s * 0.06f, s * 0.14f, s * 0.56f, s * 0.52f, HAT[0] * 0.9f, HAT[1] * 0.9f, HAT[2] * 0.9f);
        if (p->kit == SQUAD_SHIELD) box(0, s * 0.56f, f + 0.16f, s * 1.06f, s * 0.86f, 0.06f, 0.30f, 0.38f, 0.42f);      /* a visor over all of it */
        else if (!g_far) box(0, s * 1.02f, f + 0.12f, s * 0.44f, s * 0.20f, 0.10f, 0.30f, 0.31f, 0.33f);
        return; }
    case BIGO_BODY_CITIZEN: {
        float open_ = 0.10f + 0.10f * p->wave + 0.22f * p->cower + (p->talk > 0 ? 0.13f * p->talk * fabsf(sinf(t * 9.0f) * sinf(t * 5.3f)) : 0.0f), blink = sinf(t * 0.9f + 2.0f * sinf(t * 0.37f)) > 0.992f ? 0.15f : 1.0f;
        for (int i = -1; i <= 1; i += 2) {
            if (g_who->patch == (i < 0 ? 1 : 2)) { box((float)i * s * 0.22f, s * 0.65f, f + 0.01f, s * 0.28f, s * 0.26f, 0.06f, 0.05f, 0.05f, 0.06f); continue; }
            box((float)i * s * 0.22f, s * 0.66f, f, s * 0.21f, s * 0.19f * blink, 0.04f, 0.95f, 0.95f, 0.93f); box((float)i * s * 0.22f + s * 0.02f * p->turn * 0.05f, s * 0.65f, f + 0.03f, s * 0.10f, s * 0.15f * blink, 0.04f, C(b->eyes));
            box((float)i * s * 0.22f, s * 0.82f + 0.04f * p->cower, f + 0.02f, s * 0.26f, s * 0.07f, 0.07f, g_hair[0] * 0.8f, g_hair[1] * 0.8f, g_hair[2] * 0.8f);
        }
        if (g_who->patch) { glPushMatrix(); glTranslatef(0, s * 0.80f, 0); glRotatef(g_who->patch == 1 ? 14.0f : -14.0f, 0, 0, 1); box(0, 0, 0, s * 1.02f, s * 0.06f, s * 1.08f, 0.05f, 0.05f, 0.06f); glPopMatrix(); }
        bar(0, f - 0.02f, s * 0.42f, s * 0.70f, s * 0.20f, 0.26f, s * 0.13f, 0.12f, 0, 0.3f, INK_SKIN, INK_PLAIN, INK_SKIN, b->skin, 1.02f);                 /* a nose */
        box(0, s * 0.27f, f, s * 0.34f, s * open_, 0.05f, 0.42f, 0.12f, 0.12f);
        if (!g_far) box(-s * 0.50f, s * 0.36f, -s * 0.02f, 0.09f, 0.16f, 0.09f, 0.90f, 0.72f, 0.28f);                                                      /* a ring in the ear */
        pirate_hair(s, 0.0f); pirate_hat(b, s);
        return; }
    case BIGO_BODY_HANA: {                       /* cut straight: over the brow, and at the jaw */
        static const float hc[3] = { 0.075f, 0.065f, 0.085f };
        for (int i = -1; i <= 1; i += 2) { box((float)i * s * 0.22f, s * 0.60f, f, s * 0.20f, s * 0.17f, 0.04f, 0.96f, 0.96f, 0.95f); box((float)i * s * 0.22f, s * 0.60f, f + 0.03f, s * 0.11f, s * 0.15f, 0.04f, C(b->eyes)); }
        box(0, s * 0.27f, f, s * 0.24f, s * 0.05f, 0.05f, 0.56f, 0.20f, 0.20f);
        bar(0, -s * 0.02f, s * 0.84f, s * 1.24f, s * 1.14f, s * 1.16f, s * 0.80f, s * 0.86f, 0, 0.45f, INK_HAIR, INK_HAIR, INK_HAIR, hc, 1.0f);
        box(0, s * 0.80f, f + 0.02f, s * 1.02f, s * 0.20f, 0.10f, hc[0], hc[1], hc[2]);
        for (int i = -1; i <= 1; i += 2) box((float)i * s * 0.53f, s * 0.50f, s * 0.02f, s * 0.14f, s * 0.80f, s * 0.92f, hc[0], hc[1], hc[2]);
        box(0, s * 0.48f, -s * 0.50f, s * 1.10f, s * 0.86f, s * 0.20f, hc[0], hc[1], hc[2]);
        return; }
    case BIGO_BODY_YOU:                          /* a hood round it, a hard mouth, and two coals */
        box(0, s * 0.28f, f, s * 0.42f, s * 0.07f, 0.05f, b->skin[0] * 0.42f, b->skin[1] * 0.38f, b->skin[2] * 0.40f);
        for (int i = -1; i <= 1; i += 2) { glPushMatrix(); glTranslatef((float)i * s * 0.22f, s * 0.80f, f + 0.02f); glRotatef((float)i * 14.0f, 0, 0, 1); box(0, 0, 0, s * 0.32f, s * 0.08f, 0.08f, b->skin[0] * 0.66f, b->skin[1] * 0.66f, b->skin[2] * 0.66f); glPopMatrix(); }
        bar(0, f - 0.02f, s * 0.42f, s * 0.68f, s * 0.20f, 0.22f, s * 0.12f, 0.10f, 0, 0.3f, INK_SKIN, INK_PLAIN, INK_SKIN, b->skin, 1.02f);
        if (p->look) { head_you(b, p, s, f); break; }
        bar(0, -s * 0.18f, -s * 0.06f, s * 0.86f, s * 1.10f, s * 0.92f, s * 1.24f, s * 1.10f, 0, 0.42f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, b->cloth, 0.96f);
        bar(0, -s * 0.04f, s * 0.84f, s * 1.32f, s * 1.26f, s * 1.22f, s * 0.64f, s * 0.74f, -s * 0.10f, 0.45f, INK_CLOTH, INK_CLOTH, INK_CLOTH, b->cloth, 1.0f);
        for (int i = -1; i <= 1; i += 2) box((float)i * s * 0.55f, s * 0.38f, s * 0.30f, s * 0.18f, s * 1.10f, s * 0.44f, b->cloth[0] * 0.9f, b->cloth[1] * 0.9f, b->cloth[2] * 0.9f);
        break;
    case BIGO_BODY_SCIENTIST:
        box(0, s * 1.12f, -0.08f, s * 1.05f, s * 0.3f, s * 1.05f, 0.80f, 0.80f, 0.84f);                 /* white hair, on end */
        for (int i = -1; i <= 1; i++) box((float)i * 0.34f, s * 1.38f, -0.1f, 0.22f, 0.4f, 0.3f, 0.84f, 0.84f, 0.88f);
        box(0, s * 0.68f, 0, s * 1.0f, s * 0.12f, s * 1.08f, 0.15f, 0.15f, 0.17f);                      /* goggles */
        for (int i = -1; i <= 1; i += 2) lit((float)i * s * 0.23f, s * 0.68f, f + 0.06f, s * 0.34f, s * 0.3f, 0.14f, p->mark[0], p->mark[1], p->mark[2]);
        return;
    case BIGO_BODY_WALKER:                       /* hood up: round the face, never over it */
        if (g_who) break;
        bar(0, -s * 0.16f, s * 0.02f, s * 0.86f, s * 0.96f, s * 0.86f, s * 1.16f, s * 1.02f, 0, 0.40f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, b->cloth, 0.96f);
        bar(0, -s * 0.12f, s * 0.84f, s * 1.26f, s * 1.16f, s * 1.10f, s * 0.66f, s * 0.70f, -s * 0.10f, 0.45f, INK_CLOTH, INK_CLOTH, INK_CLOTH, b->cloth, 1.0f);
        break;
    case BIGO_BODY_SHAMBLER:                      /* some still have their hair */
        if (!g_who && !g_far && pick(p->id, 4) < 0.45f) { const float hair[3] = { 0.17f, 0.14f, 0.11f }; bar(0, -s * 0.05f, s * 0.70f, s * 1.18f, s * 1.02f, s * 1.02f, s * 0.70f, s * 0.74f, 0, 0.45f, INK_HAIR, INK_FLAT + INK_HAIR, INK_HAIR, hair, 1.0f); }
        break;
    case BIGO_BODY_RUNNER: box(0, s * 0.95f, 0, s * 0.98f, 0.14f, s * 1.04f, 0.75f, 0.12f, 0.12f); break;   /* a headband */
    case BIGO_BODY_ALPHA:
        for (int i = -1; i <= 1; i += 2) box((float)i * s * 0.38f, s * 1.35f, 0, 0.18f, 0.7f, 0.18f, 0.85f, 0.82f, 0.74f);
        break;
    case BIGO_BODY_TITAN:
        for (int i = -1; i <= 1; i += 2) box((float)i * s * 0.55f, s * 1.0f, 0.1f, 0.24f, 0.7f, 0.24f, 0.95f, 0.88f, 0.75f);
        break;
    case BIGO_BODY_FROST: lit(0, s * 1.15f, -0.1f, s * 0.7f, 0.3f, s * 0.7f, 0.70f, 0.92f, 1.0f); break;
    default: break;
    }
    if (g_who && (wears(body) == WEAR_RAGS)) {   /* the hair they had, and as often as not the hat */
        pirate_hair(s, pick(p->id, 9));
        if (body != BIGO_BODY_RUNNER && (g_who->job || pick(p->id, 10) < 0.6f)) { glPushMatrix(); glTranslatef(0, s * 0.03f, -s * 0.06f); glRotatef(9.0f * (pick(p->id, 11) - 0.5f) * 2.0f, 0, 0, 1); pirate_hat(b, s); glPopMatrix(); }
    }
    if (!p->dead) for (int i = -1; i <= 1; i += 2) lit((float)i * s * 0.22f, s * 0.67f, f + 0.01f, s * 0.17f, s * 0.10f, 0.05f, C(b->eyes));
    if (g_far) box(0, s * 0.24f, f, s * 0.5f, 0.10f + 0.28f * p->attack, 0.05f, 0.16f, 0.02f, 0.02f);
}

/* hips, belly, chest and neck; over them what is left of a shirt, torn off one shoulder or full of holes */
static void trunk(int body, const Build *b, const BigoBodyPose *p) {
    float h = b->torso_h, ww = b->waist_w, cw = b->chest_w, d = b->depth, belly = ww > cw ? ww / cw : 1.0f;
    int wear = wears(body), diag = pick(p->id, 1) < 0.55f;
    bar(0, 0, -0.42f, h * 0.14f, ww * 0.94f, d * 0.92f, ww * 1.04f, d * 0.98f, 0, 0.35f, INK_BELT, INK_BELT, INK_BELT, b->legs, 1.12f);
    if (wear == WEAR_SUIT || body == BIGO_BODY_RUNNER || (g_far && wear == WEAR_RAGS)) {
        bar(0, 0, h * 0.08f, h * 0.52f, ww * 0.98f, d * 0.92f, ww * 1.06f, d * 0.98f, 0, 0.35f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, b->cloth, 0.94f);
        bar(0, 0, h * 0.48f, h, ww * 1.06f, d, cw * 1.06f, d * 0.92f, 0, 0.35f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, b->cloth, 1.0f);
    } else {
        bar(0, 0, h * 0.08f, h * 0.54f, ww * 0.90f, d * 0.84f, ww * 1.00f * belly, d * 0.96f, 0, 0.45f, INK_SKIN, INK_ABS, INK_BACK, b->skin, 0.94f);
        bar(0, 0, h * 0.48f, h * 0.98f, ww * 0.98f, d * 0.92f, cw * 1.04f, d * 0.96f, 0, 0.40f, INK_SKIN, INK_CHEST, INK_BACK, b->skin, 1.0f);
        if (wear == WEAR_RAGS) {
            ink_mirror(pick(p->id, 2) < 0.5f);
            bar(0, 0, h * 0.02f, h * 1.02f, ww * 1.08f, d * 1.06f, cw * 1.12f, d * 1.08f, 0, 0.38f, INK_SIDE_RAG, diag ? INK_SHIRT_DIAG : INK_SHIRT_RAG, diag ? INK_SIDE_RAG : INK_SHIRT_RAG, b->cloth, 1.0f);
            ink_mirror(0);
        }
    }
    if (g_who && wear == WEAR_RAGS) { float sash[3]; rgb(2, 0.62f, sash); bar(0, 0, -0.14f, 0.26f, ww * 1.09f, d * 1.09f, ww * 1.10f, d * 1.10f, 0, 0.35f, INK_CLOTH, INK_CLOTH, INK_CLOTH, sash, 1.0f); box(ww * 0.30f, -0.50f, d * 0.55f, 0.28f, 0.80f, 0.07f, sash[0] * 0.85f, sash[1] * 0.85f, sash[2] * 0.85f); }
    /* the slope from the shoulders up into the neck */
    bar(0, 0.02f, h * 0.94f, h + 0.26f, cw * 0.92f, d * 0.82f, b->head * 0.62f, b->head * 0.62f, d * 0.12f, 0.45f, wear == WEAR_SUIT ? INK_CLOTH : INK_SKIN, wear == WEAR_SUIT ? INK_CLOTH : INK_SKIN, INK_SKIN, wear == WEAR_SUIT ? b->cloth : b->skin, 0.90f);
}

static void body_once(int body, const Build *b, const BigoBodyPose *p, const Legs *l) {
    float s = sinf(l->phase), c = cosf(l->phase), pace = p->dead ? 0.0f : l->pace, t = (float)p->now_ms * 0.001f + (float)p->id * 1.3f;
    float swing = b->stride * (0.35f + 0.65f * pace) * (pace > 0.02f ? 1.0f : 0.0f);
    float idle = p->dead ? 0.0f : sinf(t * 1.6f);
    int zombie = !LIVING(body);
    glPushMatrix();
    glTranslatef(0, 0.10f * fabsf(s) * pace, 0);
    if (body == BIGO_BODY_JITTER && !p->dead) glTranslatef(0.07f * sinf(t * 61.0f), 0, 0.05f * sinf(t * 47.0f));   /* it cannot stand still */
    glRotatef(b->sway * s * (0.3f + 0.7f * pace), 0, 0, 1);
    if (p->sit > 0) glTranslatef(0, -(b->hip * 0.52f - 0.06f) * p->sit, 0);
    if (p->cower > 0 && p->sit <= 0) {           /* down on one knee */
        glTranslatef(0, -b->hip * 0.42f * p->cower, 0);
        leg(body, b, p, 1, 82.0f * p->cower, 88.0f * p->cower); leg(body, b, p, -1, 2.0f, 84.0f * p->cower);
    }
    else if (p->fold > 0.0f) { float k = p->fold; leg(body, b, p, 1, 20.0f + 78.0f * k, 14.0f + 84.0f * k); leg(body, b, p, -1, 10.0f + 62.0f * k, 14.0f + 96.0f * k); }
    else if (p->drop > 0.02f && !p->dead) {      /* down, and it can walk like that: each foot comes up and goes ahead in turn */
        float far_ = p->drop > b->hip - 0.5f ? b->hip - 0.5f : p->drop, h = b->hip - far_, st = 0.55f * pace, wide = far_ / b->hip;
        glTranslatef(0, -far_, 0);
        if (p->feet || p->splay > 0.0f) { const float o = 1.0f / cosf(p->splay * 0.0174533f); leg_to(body, b, p, 1, (h + (p->feet & 2 ? p->foot[1][0] : 0)) * o, p->feet & 2 ? p->foot[1][1] : 0.0f); leg_to(body, b, p, -1, (h + (p->feet & 1 ? p->foot[0][0] : 0)) * o, p->feet & 1 ? p->foot[0][1] : 0.0f); }
        else { leg_to(body, b, p, 1, h - 0.30f * (c > 0 ? c : 0) * pace, 0.42f * wide + st * s); leg_to(body, b, p, -1, h - 0.30f * (c < 0 ? -c : 0) * pace, -0.30f * wide - st * s); }
    }
    else if (p->airborne && !p->dead) { leg(body, b, p, 1, 30.0f + 14.0f * s, 46); leg(body, b, p, -1, -8.0f - 14.0f * s, 34); }
    else {
        leg(body, b, p, 1, swing * s, swing * 0.9f * (c > 0 ? c : 0) + 4.0f);
        leg(body, b, p, -1, -swing * s, swing * 0.9f * (c < 0 ? -c : 0) + 4.0f);
    }
    glTranslatef(0, b->hip, 0);
    glRotatef(b->lean * (0.6f + 0.4f * pace) + idle * 1.5f + 14.0f * p->attack * (float)zombie + 24.0f * p->cower + (body == BIGO_BODY_CITIZEN ? 9.0f * pace * pace + 5.0f * p->type : 0.0f) + p->bend, 1, 0, 0);
    if (p->roll != 0.0f) glRotatef(p->roll, 0, 0, 1);
    trunk(body, b, p);
    dress(body, b, p);
    float al = b->reach_l + idle * 4.0f - swing * 0.35f * s, ar = b->reach_r - idle * 4.0f + swing * 0.35f * s;
    if (body == BIGO_BODY_YOU) { al = b->reach_l + idle * 3.0f - swing * 0.85f * s; ar = b->reach_r - idle * 3.0f + swing * 0.85f * s; }
    else if (!zombie) ar = b->reach_r + p->pitch + 10.0f * p->attack + idle;        /* the gun hand follows the aim */
    else if (p->attack > 0.0f) { al += (100.0f - al) * p->attack; ar += (100.0f - ar) * p->attack; }
    if (body == BIGO_BODY_CLIMBER && p->airborne && !p->dead) { al = 140.0f + 35.0f * sinf(t * 9.0f); ar = 140.0f - 35.0f * sinf(t * 9.0f); }   /* hand over hand */
    if (body == BIGO_BODY_CITIZEN) {                                           /* ordinary hands: they swing, work, talk, carry */
        float run = pace > 0.55f ? (pace - 0.55f) / 0.45f : 0.0f;
        al = b->reach_l + idle * 3.0f - swing * 0.85f * s - 6.0f * run; ar = b->reach_r - idle * 3.0f + swing * 0.85f * s - 6.0f * run;
        if (p->type > 0) { al += (34.0f + 2.0f * sinf(t * 23.0f) - al) * p->type; ar += (34.0f + 2.0f * sinf(t * 19.0f + 1.0f) - ar) * p->type; }
        if (p->talk > 0) { float g = sinf(t * 3.1f) * sinf(t * 1.27f); al += (26.0f + 22.0f * g - al) * p->talk * 0.8f; ar += (38.0f + 30.0f * sinf(t * 2.3f + 0.8f) - ar) * p->talk; }
        if (p->holds == BIGO_HOLDS_CUP) { float sip = (sinf(t * 0.7f) - 0.70f) * 8.0f; ar = 6.0f + 40.0f * (sip < 0 ? 0 : sip > 1 ? 1 : sip); }
        else if (p->holds == BIGO_HOLDS_PAPERS) al = 8.0f;
        else if (p->holds == BIGO_HOLDS_PISTOL) ar = 88.0f + p->pitch + 12.0f * p->attack;
        if (p->cower > 0) { al += (150.0f - al) * p->cower; ar += (150.0f - ar) * p->cower; }
    }
    if (body == BIGO_BODY_MEN && p->ease) { al = 30.0f + idle * 2.0f; ar = 33.0f + idle * 2.0f; }
    if (p->dead) { al *= 0.4f; ar *= 0.4f; }
    if (p->tumble > 0.0f && !p->dead) { al = 120.0f + 50.0f * sinf(t * 17.0f); ar = 120.0f - 50.0f * sinf(t * 17.0f); }   /* it flails */
    al += (172.0f - al) * p->lift; ar += (172.0f - ar) * p->lift;
    float el = b->elbow * (1.0f - 0.7f * p->lift), er = zombie ? el : 4.0f;
    if (body == BIGO_BODY_MEN && p->ease) el = er = 46.0f;
    if (body == BIGO_BODY_CITIZEN) {
        float run = pace > 0.55f ? (pace - 0.55f) / 0.45f : 0.0f; el = er = 12.0f + 62.0f * run + 58.0f * p->type * (1.0f - run); if (p->cower > 0) { el += (96.0f - el) * p->cower; er = el; }
        if (p->talk > 0) { el += 46.0f * p->talk; er += (58.0f + 22.0f * sinf(t * 2.9f)) * p->talk; }
        if (p->holds == BIGO_HOLDS_CUP) er = 84.0f; else if (p->holds == BIGO_HOLDS_PAPERS) el = 74.0f; else if (p->holds == BIGO_HOLDS_PISTOL) er = 4.0f;
    }
    if (p->blade && !p->dead) {                                                /* both hands on the hilt, one behind the other */
        float near_[3], far_[3];
        for (int i = 0; i < 3; i++) { far_[i] = p->grip[i] - p->along[i] * 0.30f; near_[i] = p->grip[i] - p->along[i] * 0.88f; }
        glPushMatrix(); glRotatef(-(b->lean * (0.6f + 0.4f * pace) + idle * 1.5f), 1, 0, 0); glTranslatef(0, -b->hip, 0);
        arm_to(b, -1, far_, b->hip); arm_to(b, 1, near_, b->hip);
        glPopMatrix();
    } else if (body == BIGO_BODY_CITIZEN && p->holds >= BIGO_HOLDS_TRAY && !p->dead && p->cower <= 0) {      /* a tray before them; a bowl, and a spoon between it and the mouth; a phone */
        float hip = b->hip, up = hip + b->torso_h * 0.40f, mouth = hip + b->torso_h + 0.52f, bob = 0.03f * s * pace, beat = fmodf(t * 0.31f, 1.0f), k = beat < 0.34f ? 0 : beat < 0.48f ? (beat - 0.34f) / 0.14f : beat < 0.62f ? 1 : beat < 0.76f ? (0.76f - beat) / 0.14f : 0; k = k * k * (3.0f - 2.0f * k); unsigned dish = p->id % 4u;
        static const float SOUP[4][3] = { { 0.86f, 0.62f, 0.24f }, { 0.74f, 0.24f, 0.13f }, { 0.44f, 0.60f, 0.22f }, { 0.93f, 0.82f, 0.50f } };
        glPushMatrix(); glRotatef(-(b->lean * (0.6f + 0.4f * pace) + idle * 1.5f + 9.0f * pace * pace), 1, 0, 0); glTranslatef(0, -hip, 0);
        if (p->holds == BIGO_HOLDS_TRAY) {
            const float l_[3] = { 0.72f, up + bob, 1.02f }, r_[3] = { -0.72f, up + bob, 1.02f }; arm_to(b, 1, l_, hip); arm_to(b, -1, r_, hip);
            box(0, up + 0.10f + bob, 1.20f, 1.70f, 0.07f, 1.10f, 0.62f, 0.34f, 0.18f); box(-0.25f, up + 0.28f + bob, 1.22f, 0.66f, 0.28f, 0.66f, 0.95f, 0.94f, 0.90f); box(-0.25f, up + 0.43f + bob, 1.22f, 0.54f, 0.04f, 0.54f, SOUP[dish][0], SOUP[dish][1], SOUP[dish][2]); box(0.48f, up + 0.33f + bob, 1.05f, 0.28f, 0.40f, 0.28f, 0.30f, 0.56f, 0.72f); box(0.44f, up + 0.16f + bob, 1.48f, 0.40f, 0.06f, 0.26f, 0.96f, 0.95f, 0.90f);
        } else if (p->holds == BIGO_HOLDS_FOOD) {
            const float l_[3] = { 0.34f, up - 0.02f, 0.92f }, r_[3] = { -0.10f + 0.02f * k, up + 0.34f + (mouth - up - 0.52f) * k, 1.02f - 0.30f * k }; arm_to(b, 1, l_, hip); arm_to(b, -1, r_, hip);
            box(0.06f, up + 0.14f, 1.02f, 0.72f, 0.30f, 0.72f, 0.95f, 0.94f, 0.90f); box(0.06f, up + 0.30f, 1.02f, 0.60f, 0.04f, 0.60f, SOUP[dish][0], SOUP[dish][1], SOUP[dish][2]); box(r_[0] + 0.05f, r_[1] + 0.02f, r_[2] - 0.20f, 0.07f, 0.07f, 0.46f, 0.80f, 0.82f, 0.86f); if (k > 0.05f) box(r_[0] + 0.05f, r_[1] + 0.06f, r_[2] - 0.42f, 0.16f, 0.08f, 0.16f, SOUP[dish][0], SOUP[dish][1], SOUP[dish][2]);
        } else {
            const float r_[3] = { -0.16f, up + 0.66f, 0.98f }; arm_to(b, -1, r_, hip); box(r_[0], r_[1] + 0.28f, r_[2], 0.34f, 0.62f, 0.07f, 0.05f, 0.05f, 0.07f); lit(r_[0], r_[1] + 0.29f, r_[2] - 0.045f, 0.28f, 0.52f, 0.02f, 0.62f, 0.80f, 1.0f);
        }
        glPopMatrix(); if (p->holds == BIGO_HOLDS_PHONE) arm(body, b, p, 1, al, el);
    } else if (p->hands && !p->dead) {                                         /* each where it has something to hold; one that has nothing hangs */
        float hip = b->hip - (p->fold > 0 ? 0.0f : p->drop > b->hip - 0.5f ? b->hip - 0.5f : p->drop);
        glPushMatrix(); if (p->roll != 0.0f) glRotatef(-p->roll, 0, 0, 1);
        glRotatef(-(b->lean * (0.6f + 0.4f * pace) + idle * 1.5f + p->bend), 1, 0, 0); glTranslatef(0, -hip, 0);
        if (p->hands & 1) arm_to(b, -1, p->hand[0], hip);
        if (p->hands & 2) arm_to(b, 1, p->hand[1], hip);
        glPopMatrix();
        if (!(p->hands & 1)) arm(body, b, p, -1, ar, er);
        if (!(p->hands & 2)) arm(body, b, p, 1, al, el);
    } else {
    arm(body, b, p, 1, al, el);
    if (p->wave > 0.0f && !p->dead) { ar += (170.0f - ar) * p->wave; g_arm_out = -p->wave * (16.0f + 26.0f * sinf(t * 11.0f)); }
    arm(body, b, p, -1, ar, er);
    g_arm_out = 0.0f;
    }
    head(body, b, p);
    glPopMatrix();
}

/* one of The Men with a long gun: at his shoulder along his aim, or low across him while he runs. Where the grip is, and which way it points */
static int kit_gun(int kit) { return kit == SQUAD_PUMP || kit == SQUAD_RAM ? WPN_SHOTGUN : kit == SQUAD_RIFLE ? WPN_AR : kit == SQUAD_EYE ? WPN_SNIPER : kit == SQUAD_SHIELD ? WPN_MAGNUM : INK_SMG; }
static float gun_at(const Build *b, const BigoBodyPose *p, const Legs *l, float at[3], float to[3]) {
    float sh = b->hip + b->torso_h - 0.42f - p->drop, a = p->aim, pt = p->pitch * 0.0174533f, s = kit_gun(p->kit) == INK_SMG ? 0.74f : p->kit == SQUAD_SHIELD ? 0.62f : 0.66f, sway = 0.10f * sinf(l->phase) * l->pace;
    const float up[3] = { -0.50f, sh - 0.12f + 0.4f * sinf(pt), 1.05f - 0.16f * p->kick }, low[3] = { -0.66f + sway, sh - 1.12f, 0.72f }, u[3] = { 0.03f, sinf(pt), cosf(pt) }, d[3] = { 0.52f, -0.34f + 0.3f * sway, 0.76f };
    float n = 0; for (int i = 0; i < 3; i++) { at[i] = low[i] + (up[i] - low[i]) * a; to[i] = d[i] + (u[i] - d[i]) * a; n += to[i] * to[i]; }
    n = sqrtf(n); for (int i = 0; i < 3; i++) to[i] /= n;
    if (p->kit == SQUAD_SHIELD) { at[0] = -1.05f; at[1] = sh + 0.02f; at[2] = 1.25f - 0.14f * p->kick; to[0] = 0.05f; to[1] = sinf(pt); to[2] = cosf(pt); }
    return s;
}
static void gun_draw(const Build *b, const BigoBodyPose *p, const Legs *l) {
    float at[3], z[3], s = gun_at(b, p, l, at, z), x[3] = { z[2], 0, -z[0] }, n = sqrtf(x[0] * x[0] + x[2] * x[2]) + 1e-4f; x[0] /= n; x[2] /= n;
    const float y[3] = { z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0] };
    const float m[16] = { x[0], x[1], x[2], 0, y[0], y[1], y[2], 0, z[0], z[1], z[2], 0, at[0], at[1], at[2], 1 };
    InkGunPose g; memset(&g, 0, sizeof g); g.recoil = p->kick; g.light = p->light;
    glPushMatrix(); glMultMatrixf(m); glScalef(s, s, s); ink_gun_draw(kit_gun(p->kit), &g); glPopMatrix();
    if (p->kick > 0.05f) {      /* the fire at the end of it */
        float e = s * (kit_gun(p->kit) == INK_SMG ? 1.5f : p->kit == SQUAD_SHIELD ? 1.3f : 2.3f), k = (0.5f + 0.5f * p->kick) * (p->kit == SQUAD_PUMP || p->kit == SQUAD_RAM ? 1.5f : 1.0f);
        ink_begin(INK_SHEET_BODY, p->light); lit(at[0] + z[0] * e, at[1] + z[1] * e + 0.12f, at[2] + z[2] * e, 0.55f * k, 0.55f * k, 0.90f * k, 1.0f, 0.86f, 0.42f); lit(at[0] + z[0] * e, at[1] + z[1] * e + 0.12f, at[2] + z[2] * e, 1.15f * k, 0.18f, 0.20f, 1.0f, 0.62f, 0.18f); ink_end();
    }
}
/* and the shield: a slab as high as he is when he goes down behind it, with a slit of glass */
static void shield_draw(const Build *b, const BigoBodyPose *p) {
    float top = b->hip + b->torso_h + 0.35f - p->drop, lean = 7.0f; static const float SLAB[3] = { 0.16f, 0.17f, 0.20f };
    ink_begin(INK_SHEET_BODY, p->light); g_light = p->light;
    glPushMatrix(); glTranslatef(0.28f, 0.55f, 1.45f); glRotatef(-lean, 1, 0, 0);
    if (p->rim[3] > 0.0f) { glColor3f(p->rim[0], p->rim[1], p->rim[2]); glDepthMask(GL_FALSE); ink_hull(1, 0.10f); box(0, top * 0.5f, 0, 2.7f, top, 0.16f, 1, 1, 1); ink_hull(0, 0); glDepthMask(GL_TRUE); }
    bar(0, 0, 0, top, 2.55f, 0.16f, 2.55f, 0.16f, 0, 0.0f, INK_PLAIN, INK_CLOTH, INK_CLOTH, SLAB, 1.0f);
    for (int s = -1; s <= 1; s += 2) box((float)s * 1.22f, top * 0.5f, 0.10f, 0.14f, top, 0.10f, 0.30f, 0.31f, 0.34f);
    box(0, 0.10f, 0.10f, 2.55f, 0.16f, 0.10f, 0.30f, 0.31f, 0.34f); box(0, top - 0.06f, 0.10f, 2.55f, 0.16f, 0.10f, 0.30f, 0.31f, 0.34f);
    lit(0, top * 0.80f, 0.06f, 1.70f, 0.46f, 0.12f, 0.36f, 0.50f, 0.56f);
    for (int i = 0; i < 4 && !g_far; i++) { glPushMatrix(); glTranslatef(-0.72f + 0.48f * (float)i, top * 0.40f, 0.10f); glRotatef(-32.0f, 0, 0, 1); box(0, 0, 0, 0.17f, 0.66f, 0.04f, 0.86f, 0.86f, 0.88f); glPopMatrix(); }
    glPopMatrix(); ink_end();
}

void bigo_body_draw(int body, const BigoBodyPose *p0) {
    BigoBodyPose armed; const BigoBodyPose *p = p0; int gun = p0->kit > 0 && p0->kit < SQUAD_KITS && !p0->dead && !p0->blade && (body == BIGO_BODY_MEN || body == BIGO_BODY_SQUAD);
    if (gun && p0->id >= 0 && p0->id < BIGO_BODY_IDS) {
        float at[3], to[3], s; armed = *p0; p = &armed; s = gun_at(&k_build[body], p, &g_legs[p->id], at, to); armed.hands = 3; armed.attack = 0;
        for (int i = 0; i < 3; i++) { armed.hand[0][i] = at[i] - to[i] * 0.42f * s; armed.hand[1][i] = at[i] + to[i] * (kit_gun(p->kit) == INK_SMG ? 0.72f : 0.98f) * s; } armed.hand[0][1] -= 0.20f * s;
        if (p->kit == SQUAD_SHIELD) { armed.hand[1][0] = 0.40f; armed.hand[1][1] = k_build[body].hip + 0.9f - p->drop; armed.hand[1][2] = 1.30f; }
    }
    if (body < 0 || body >= BIGO_BODY_COUNT || p->id < 0 || p->id >= BIGO_BODY_IDS) return;
    if (body == BIGO_BODY_YOU && (p->look < 0 || p->look >= BIGO_WEARS_COUNT)) { if (p != &armed) { armed = *p; p = &armed; } armed.look = 0; }
    const Build *b = &k_build[body];
    Legs *l = &g_legs[p->id];
    walk(b, p, l);
    /* no two of the plain dead alike: a shade of skin, a shirt and trousers of their own, picked by whose body it is */
    Build mine = *b;
    if (body == BIGO_BODY_SHAMBLER || body == BIGO_BODY_WALKER || body == BIGO_BODY_BRUTE) {
        static const float shirt[6][3] = { { 0.36f, 0.30f, 0.24f }, { 0.27f, 0.32f, 0.42f }, { 0.44f, 0.22f, 0.19f }, { 0.30f, 0.34f, 0.24f }, { 0.46f, 0.43f, 0.37f }, { 0.21f, 0.21f, 0.24f } };
        static const float pants[4][3] = { { 0.24f, 0.23f, 0.26f }, { 0.31f, 0.26f, 0.21f }, { 0.20f, 0.24f, 0.33f }, { 0.28f, 0.29f, 0.25f } };
        float tone = 0.92f + 0.16f * pick(p->id, 5), warm = 0.05f * (pick(p->id, 6) - 0.5f);
        for (int i = 0; i < 3; i++) { static const float olive[3] = { 0.97f, 0.98f, 0.80f }; mine.skin[i] *= tone * olive[i]; mine.cloth[i] = shirt[(int)(pick(p->id, 7) * 5.99f)][i]; mine.legs[i] = pants[(int)(pick(p->id, 8) * 3.99f)][i]; }
        mine.skin[0] += warm; mine.skin[2] -= warm;
    }
    if (body == BIGO_BODY_YOU && p->look) { memcpy(mine.cloth, k_wears[p->look].cloth, sizeof mine.cloth); memcpy(mine.legs, k_wears[p->look].legs, sizeof mine.legs); g_arm_cloth = k_wears[p->look].arm; }
    /* who it is; and if it is one of the dead, who it was: their clothes with the dirt of it on them, their skin gone the colour the dead are */
    CitizenAvatar nobody; g_who = p->who;
    if (body == BIGO_BODY_CITIZEN && !g_who) { witness_ai_person((unsigned)p->look, 0, &nobody); g_who = &nobody; }
    if (body != BIGO_BODY_CITIZEN && LIVING(body)) g_who = NULL;
    if (g_who) {
        float skin[3], coat[3], legs[3]; int living = body == BIGO_BODY_CITIZEN, strain = body >= BIGO_BODY_FROST && body <= BIGO_BODY_CLIMBER;
        citizen_avatar_face(g_who, skin, g_hair); citizen_avatar_rgb(g_who, 0, coat); citizen_avatar_rgb(g_who, 1, legs);
        if (living) {
            memcpy(mine.skin, skin, sizeof skin); memcpy(mine.legs, legs, sizeof legs);
            for (int i = 0; i < 3; i++) mine.cloth[i] = coat[i];
            if (g_who->top == 0 || g_who->top == 3) for (int i = 0; i < 3; i++) mine.cloth[i] = 0.45f * coat[i] + 0.50f;      /* in their shirt sleeves */
            float bulk = citizen_avatar_scale(g_who, CITIZEN_AVATAR_PART_TORSO), wide = 1.0f + (citizen_avatar_scale(g_who, CITIZEN_AVATAR_PART_SHOULDER) - 1.15f) * 0.6f, head_ = citizen_avatar_scale(g_who, CITIZEN_AVATAR_PART_HEAD);
            mine.waist_w *= bulk; mine.depth *= 0.4f + 0.6f * bulk; mine.chest_w *= 0.5f * bulk + 0.5f * wide; mine.shoulder *= wide; mine.arm_w *= 0.5f + 0.5f * bulk; mine.head *= 0.5f + 0.5f * head_;
        } else {
            float dirt = strain ? 0.0f : 1.0f, keep = strain ? 0.30f : 0.62f;      /* (a strain is known by its colour, first of all) */
            for (int i = 0; i < 3; i++) {
                float grey = 0.33f * (coat[0] + coat[1] + coat[2]), lg = 0.33f * (legs[0] + legs[1] + legs[2]);
                mine.cloth[i] = mine.cloth[i] * (1.0f - keep) + keep * (0.62f * coat[i] + 0.20f * grey) * (1.0f - 0.14f * dirt);
                mine.legs[i] = mine.legs[i] * (1.0f - keep) + keep * (0.70f * legs[i] + 0.20f * lg);
                if (!strain && body != BIGO_BODY_ALPHA) mine.skin[i] = mine.skin[i] * 0.72f + skin[i] * 0.24f;
                g_hair[i] = g_hair[i] * 0.70f + 0.04f;
            }
        }
    }
    b = &mine;
    ink_begin(INK_SHEET_BODY, p->light);
    g_far = ink_distance() > CLOSE_BY;
    glPushMatrix();
    { float tall = g_who && !(body >= BIGO_BODY_FROST && body <= BIGO_BODY_CLIMBER) ? 0.4f + 0.6f * (float)g_who->height_mm / 1735.0f : 1.0f; if (!p->framed) tall *= HUMANOID_SIZE; if (p->up > 0.0f || p->sit > 0.0f) glTranslatef(0, p->up + HUMANOID_SEAT * p->sit, 0); glScalef(p->scale * tall, p->scale * tall, p->scale * tall); }
    if (p->crate) { const float h = p->up / HUMANOID_SIZE / p->scale; for (int i = 0; i < 3; i++) box(0, -h * (0.17f + 0.33f * (float)i), 0, 2.9f, h * 0.29f, 2.3f, 0.52f, 0.37f, 0.22f); box(0, -h * 0.5f, 0, 2.7f, h * 0.98f, 2.1f, 0.34f, 0.23f, 0.13f); }
    if (p->tumble > 0.0f) { glTranslatef(0, 3.5f, 0); glRotatef(p->tumble, 1, 0, 0); glTranslatef(0, -3.5f, 0); }
    else if (p->tumble < 0.0f) { glTranslatef(0, -p->tumble * 0.012f, 0); glRotatef(p->tumble, 1, 0, 0); }
    g_light = p->light;
    if (p->rim[3] > 0.0f) {
        float w = 0.035f + 0.0026f * ink_distance();      /* a pen line close up, and still a line far off */
        g_rim_w = 0.62f * (w > 0.12f ? 0.12f : w) / (p->scale * HUMANOID_SIZE);      /* (thinner than on the big ones, or it is all line) */
        memcpy(g_rim, p->rim, sizeof g_rim);
        glColor3f(g_rim[0], g_rim[1], g_rim[2]);
        glDepthMask(GL_FALSE);
        int was = g_far;
        ink_hull(1, g_rim_w); g_far = 1; ink_square(ink_distance() > 14.0f); body_once(body, b, p, l); ink_hull(0, 0); g_far = was;   /* its outline needs no fingers */
        glDepthMask(GL_TRUE);
    }
    ink_square(g_far);
    body_once(body, b, p, l);
    ink_end(); g_arm_cloth = NULL;
    if (gun) { gun_draw(b, p, l); if (p->kit == SQUAD_SHIELD) shield_draw(b, p); }
    ink_square(0);
    glPopMatrix();
}

void bigo_bodies_show(int which, unsigned now_ms) {
    if (which == 4) {      /* The Men, by what they carry: in front with it up, behind with it down */
        for (int k = 0; k < 14; k++) {
            BigoBodyPose q; memset(&q, 0, sizeof q); q.id = BIGO_BODY_FOLK + k; q.now_ms = now_ms; q.scale = 1.0f; q.light = 1.0f; q.kit = 1 + k % 7; q.aim = k < 7 ? 1.0f : 0.0f; q.kick = k < 7 && (now_ms / 700u) % 7u == (unsigned)k ? 0.8f : 0.0f; if (k == 12) q.drop = 2.5f, q.bend = 14.0f;
            glPushMatrix(); glTranslatef(((float)(k % 7) - 3.0f) * 4.6f, 0, k < 7 ? 0.0f : -7.0f); glRotatef(k < 7 ? 24.0f : -20.0f, 0, 1, 0); bigo_body_draw(q.kit >= SQUAD_RIFLE ? BIGO_BODY_SQUAD : BIGO_BODY_MEN, &q); glPopMatrix();
        }
        return;
    }
    static CitizenAvatar a[8]; static int have;
    if (have != which) { have = which; for (int k = 0; k < 8; k++) witness_ai_person(40u + (unsigned)k * 17u, which == 2 ? 1 + k % 6 : 0, &a[k]); }
    for (int k = 0; k < 8; k++) for (int dead = 0; dead < (which == 3 ? 2 : 1); dead++) {
        if (which == 3 && k > 4) continue;
        BigoBodyPose q; memset(&q, 0, sizeof q);
        q.id = BIGO_BODY_FOLK + k + 10 * dead; q.now_ms = now_ms; q.scale = 1.0f; q.light = 1.0f; q.who = &a[k];
        if (which == 2) { q.sit = k == 0 || k == 2 || k == 6; q.type = k == 0 || k == 6; q.talk = k == 2 || k == 4; q.holds = k == 3 ? BIGO_HOLDS_PAPERS : k == 4 ? BIGO_HOLDS_CUP : k == 1 ? BIGO_HOLDS_PISTOL : 0; q.cower = k == 7 ? 1.0f : 0.0f; }
        float x = ((float)k - (which == 3 ? 2.0f : 3.5f)) * 4.4f, z = dead ? 7.0f : 0.0f;
        glPushMatrix(); glTranslatef(which == 3 ? x + (dead ? 2.0f : 0.0f) : x, 0, z);
        bigo_body_draw(which == 3 && dead ? BIGO_BODY_SHAMBLER + k : BIGO_BODY_CITIZEN, &q); glPopMatrix();
    }
}
