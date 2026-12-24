/* apps/lobby/src/bigo_bodies.c -- see bigo_bodies.h. */
#include "bigo_bodies.h"

#include "../../../packages/common/protocol.h"
#include "ink_model.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

/* ---- shapes (ink_model.c): tapered bars with their corners cut and ink on their edges; the rim is the same shapes, fatter,
 * in one colour, drawn first without depth. Past CLOSE_BY a body drops what nobody could see: skin under cloth, fingers, teeth. */
#define CLOSE_BY 48.0f
static int g_far;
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
};
#define LIVING(b) ((b) == BIGO_BODY_MEN || (b) == BIGO_BODY_SCIENTIST || (b) == BIGO_BODY_CITIZEN || (b) == BIGO_BODY_HANA)
const char *bigo_body_name(int body) { return body >= 0 && body < BIGO_BODY_COUNT ? k_build[body].name : ""; }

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
    l->phase += d * 6.2831853f / (6.4f * b->hip * sinf(b->stride * 0.0174533f));   /* the feet keep up with the ground, near enough */
    if (l->phase > 628.0f) l->phase -= 628.3185f;
}

/* what a body has on. Skin is skin all over; a suit has no holes in it; the rest have been wearing theirs since they died */
enum { WEAR_SKIN = 0, WEAR_SUIT, WEAR_RAGS };
static int wears(int body) {
    if (LIVING(body)) return WEAR_SUIT;
    return body == BIGO_BODY_SHAMBLER || body == BIGO_BODY_WALKER || body == BIGO_BODY_RUNNER || body == BIGO_BODY_BRUTE || body == BIGO_BODY_FROST ? WEAR_RAGS : WEAR_SKIN;
}

static void leg(int body, const Build *b, const BigoBodyPose *p, float side, float swing, float knee) {
    float up = b->hip * 0.52f, lo = b->hip - up, tw = b->thigh_w, lw = b->leg_w, shoe[3] = { 0.20f, 0.17f, 0.14f };
    int suit = wears(body) == WEAR_SUIT, hole = !suit && !g_far && (pick(p->id, 3) < 0.5f) == (side > 0), bare = !suit && !g_far;
    if (suit) shoe[0] = shoe[1] = shoe[2] = 0.07f;
    glPushMatrix();
    glTranslatef(side * (b->waist_w * 0.5f - tw * 0.45f), b->hip, 0.0f);
    glRotatef(side * (suit ? 0.0f : 4.0f), 0, 0, 1);
    glRotatef(-swing, 1, 0, 0);
    if (hole) bar(0, 0, -up, 0, tw * 0.80f, tw * 0.80f, tw * 0.94f, tw * 0.94f, 0, 0.45f, INK_SKIN, INK_SKIN, INK_SKIN, b->skin, 0.92f);
    bar(0, 0, -up - 0.04f, 0.10f, tw * 0.92f, tw * 0.94f, tw * 1.12f, tw * 1.14f, 0, 0.45f, INK_PANTS, hole ? INK_PANTS_HOLE : INK_PANTS, INK_CLOTH_BACK, b->legs, 1.0f);
    glTranslatef(0, -up, 0);
    glRotatef(knee, 1, 0, 0);
    if (bare) {
        bar(0, 0, -lo + 0.12f, 0.05f, lw * 0.62f, lw * 0.66f, lw * 0.92f, lw * 0.94f, 0, 0.45f, INK_ARM, INK_SKIN, INK_SKIN, b->skin, 0.86f);
        bar(0, 0, -lo + 0.10f, 0.08f, lw * 1.12f, lw * 1.14f, lw * 1.10f, lw * 1.12f, 0, 0.45f, INK_CUFF_RAG, INK_CUFF_RAG, INK_CUFF_RAG, b->legs, 0.86f);
    } else bar(0, 0, -lo + 0.16f, 0.06f, lw * 0.94f, lw * 0.98f, lw * 1.06f, lw * 1.08f, 0, 0.45f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, b->legs, 0.86f);
    bar(0, lw * 0.42f, -lo, -lo + 0.42f, lw * 1.22f, lw * 2.10f, lw * 0.96f, lw * 1.15f, -lw * 0.42f, 0.35f, INK_SHOE, INK_SHOE, INK_SHOE, body == BIGO_BODY_TITAN || body == BIGO_BODY_CLIMBER || body == BIGO_BODY_JITTER || body == BIGO_BODY_ROT ? b->skin : shoe, 1.0f);
    glPopMatrix();
}

/* one arm in the trunk's frame (the lean taken back out, so "forward" is forward). hand: what is at the end of it */
static float g_arm_out;                                /* degrees more to the side: a wave */
static void arm(int body, const Build *b, const BigoBodyPose *p, float side, float reach, float elbow) {
    float r = b->cloth[0], g = b->cloth[1], bl = b->cloth[2];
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
    if (body == BIGO_BODY_ALPHA) for (int i = -1; i <= 1; i += 2) box((float)i * 0.15f, -0.6f, 0.05f, 0.1f, 0.6f, 0.12f, 0.85f, 0.82f, 0.74f);
    else if (body == BIGO_BODY_MEN && side < 0) {  /* the pistol, along the arm */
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
    arm_bar(b, s, e, b->arm_w * 0.94f, b->arm_w * 1.20f, INK_CLOTH, b->cloth, 1.0f);
    arm_bar(b, e, to, b->arm_w * 0.78f, b->arm_w * 0.98f, INK_CLOTH, b->cloth, 0.94f);
    box(to[0], to[1], to[2], b->arm_w * 0.95f, b->arm_w * 0.95f, b->arm_w * 0.95f, C(b->skin));
}

/* what each wears on the trunk and the head, in the trunk's frame (0 = the hips, y up, +z forward) */
static void dress(int body, const Build *b, const BigoBodyPose *p) {
    float h = b->torso_h, cd = b->depth, t = (float)p->now_ms * 0.001f + (float)p->id * 0.7f;
    switch (body) {
    case BIGO_BODY_MEN:
        box(0, h * 0.66f, cd * 0.5f + 0.03f, 0.5f, h * 0.62f, 0.07f, 0.92f, 0.92f, 0.95f);              /* shirt */
        box(0, h * 0.60f, cd * 0.5f + 0.08f, 0.16f, h * 0.56f, 0.05f, 0.05f, 0.05f, 0.06f);             /* tie */
        box(0, -0.45f, 0, b->waist_w + 0.25f, 1.3f, cd + 0.2f, b->cloth[0], b->cloth[1], b->cloth[2]);  /* the coat's skirt */
        break;
    case BIGO_BODY_WALKER:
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
    case BIGO_BODY_CITIZEN: {                    /* an open jacket or a stripe, and something to carry */
        float k = 0.55f + 0.3f * (float)(p->look / 7 % 3);
        if (p->look & 1) box(0, h * 0.52f, cd * 0.5f + 0.03f, 0.46f, h * 0.9f, 0.06f, 0.93f, 0.92f, 0.88f);
        else box(0, h * 0.62f, 0, b->chest_w * 1.08f, 0.34f, cd * 1.06f, 0.93f, 0.91f, 0.86f);
        if (p->look & 2) {                       /* a backpack, its straps over the shoulders */
            box(0, h * 0.52f, -cd * 0.5f - 0.34f, 1.10f, 1.55f, 0.66f, 0.80f * k, 0.30f * k, 0.22f * k); box(0, h * 0.34f, -cd * 0.5f - 0.70f, 0.78f, 0.62f, 0.16f, 0.66f * k, 0.24f * k, 0.18f * k);
            for (int s = -1; s <= 1; s += 2) box((float)s * 0.50f, h * 0.72f, cd * 0.5f + 0.05f, 0.18f, h * 0.55f, 0.08f, 0.62f * k, 0.22f * k, 0.16f * k);
        } else {                                 /* a bag at the hip, its strap across */
            box(b->waist_w * 0.5f + 0.26f, -0.30f, 0, 0.36f, 0.95f, 1.0f, 0.46f * k, 0.32f * k, 0.18f * k);
            glPushMatrix(); glTranslatef(0, h * 0.5f, cd * 0.5f + 0.05f); glRotatef(38.0f, 0, 0, 1); box(0, 0, 0, 0.16f, h * 1.15f, 0.07f, 0.36f * k, 0.25f * k, 0.14f * k); glPopMatrix();
        }
        break; }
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
    if (body == BIGO_BODY_SHAMBLER) glRotatef(22.0f, 0, 0, 1);
    else if (body == BIGO_BODY_JITTER) glRotatef(p->dead ? 0 : 14.0f * sinf(t * 23.0f), 0, 1, 0);
    else if (!LIVING(body)) glRotatef(6.0f * sinf(t * 1.7f), 0, 0, 1);
    if (LIVING(body) || g_far) {
        bar(0, 0, 0, s * 0.62f, s * 0.70f, s * 0.80f, s * 0.92f, s, 0, 0.40f, INK_SKIN, INK_PLAIN, INK_HEAD, b->skin, 1.0f);
        bar(0, 0, s * 0.60f, s * 1.10f, s * 0.92f, s, s * 0.72f, s * 0.78f, 0, 0.45f, INK_SKIN, INK_PLAIN, INK_PLAIN, b->skin, 1.04f);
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
    case BIGO_BODY_CITIZEN: {
        static const float hair[5][3] = { { 0.14f, 0.11f, 0.10f }, { 0.36f, 0.22f, 0.12f }, { 0.78f, 0.60f, 0.30f }, { 0.55f, 0.20f, 0.10f }, { 0.62f, 0.62f, 0.64f } };
        const float *hc = hair[p->look / 3 % 5];
        int cap = p->look / 5 % 3;
        for (int i = -1; i <= 1; i += 2) { box((float)i * s * 0.22f, s * 0.66f, f, s * 0.20f, s * 0.20f, 0.04f, 0.95f, 0.95f, 0.93f); box((float)i * s * 0.22f, s * 0.65f, f + 0.03f, s * 0.10f, s * 0.15f, 0.04f, C(b->eyes)); }
        box(0, s * 0.30f, f, s * 0.36f, s * (0.10f + 0.10f * p->wave), 0.05f, 0.42f, 0.12f, 0.12f);     /* calling */
        if (cap == 0) {                                                                                 /* a cap, the peak at the front */
            bar(0, 0, s * 0.92f, s * 1.30f, s * 1.08f, s * 1.10f, s * 0.80f, s * 0.84f, 0, 0.40f, INK_CLOTH, INK_CLOTH, INK_CLOTH, b->cloth, 1.12f);
            box(0, s * 0.95f, s * 0.72f, s * 0.86f, 0.09f, s * 0.50f, b->cloth[0] * 0.8f, b->cloth[1] * 0.8f, b->cloth[2] * 0.8f);
        } else {                                                                                        /* hair: short, or down to the shoulders */
            bar(0, -s * 0.04f, s * 0.82f, s * 1.24f, s * 1.08f, s * 1.12f, s * 0.78f, s * 0.82f, 0, 0.45f, INK_HAIR, INK_HAIR, INK_HAIR, hc, 1.0f);
            bar(0, -s * 0.42f, s * (cap == 1 ? 0.30f : -0.30f), s * 0.90f, s * 1.02f, s * 0.34f, s * 1.08f, s * 0.36f, 0, 0.35f, INK_HAIR, INK_HAIR, INK_HAIR, hc, 0.92f);
        }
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
    case BIGO_BODY_SCIENTIST:
        box(0, s * 1.12f, -0.08f, s * 1.05f, s * 0.3f, s * 1.05f, 0.80f, 0.80f, 0.84f);                 /* white hair, on end */
        for (int i = -1; i <= 1; i++) box((float)i * 0.34f, s * 1.38f, -0.1f, 0.22f, 0.4f, 0.3f, 0.84f, 0.84f, 0.88f);
        box(0, s * 0.68f, 0, s * 1.0f, s * 0.12f, s * 1.08f, 0.15f, 0.15f, 0.17f);                      /* goggles */
        for (int i = -1; i <= 1; i += 2) lit((float)i * s * 0.23f, s * 0.68f, f + 0.06f, s * 0.34f, s * 0.3f, 0.14f, p->mark[0], p->mark[1], p->mark[2]);
        return;
    case BIGO_BODY_WALKER:                       /* hood up: round the face, never over it */
        bar(0, -s * 0.16f, s * 0.02f, s * 0.86f, s * 0.96f, s * 0.86f, s * 1.16f, s * 1.02f, 0, 0.40f, INK_CLOTH, INK_CLOTH, INK_CLOTH_BACK, b->cloth, 0.96f);
        bar(0, -s * 0.12f, s * 0.84f, s * 1.26f, s * 1.16f, s * 1.10f, s * 0.66f, s * 0.70f, -s * 0.10f, 0.45f, INK_CLOTH, INK_CLOTH, INK_CLOTH, b->cloth, 1.0f);
        break;
    case BIGO_BODY_SHAMBLER:                      /* some still have their hair */
        if (!g_far && pick(p->id, 4) < 0.45f) { const float hair[3] = { 0.17f, 0.14f, 0.11f }; bar(0, -s * 0.05f, s * 0.70f, s * 1.18f, s * 1.02f, s * 1.02f, s * 0.70f, s * 0.74f, 0, 0.45f, INK_HAIR, INK_FLAT + INK_HAIR, INK_HAIR, hair, 1.0f); }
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
    if (p->airborne && !p->dead) { leg(body, b, p, 1, 30.0f + 14.0f * s, 46); leg(body, b, p, -1, -8.0f - 14.0f * s, 34); }
    else {
        leg(body, b, p, 1, swing * s, swing * 0.9f * (c > 0 ? c : 0) + 4.0f);
        leg(body, b, p, -1, -swing * s, swing * 0.9f * (c < 0 ? -c : 0) + 4.0f);
    }
    glTranslatef(0, b->hip, 0);
    glRotatef(b->lean * (0.6f + 0.4f * pace) + idle * 1.5f + 14.0f * p->attack * (float)zombie, 1, 0, 0);
    trunk(body, b, p);
    dress(body, b, p);
    float al = b->reach_l + idle * 4.0f - swing * 0.35f * s, ar = b->reach_r - idle * 4.0f + swing * 0.35f * s;
    if (!zombie) ar = b->reach_r + p->pitch + 10.0f * p->attack + idle;        /* the gun hand follows the aim */
    else if (p->attack > 0.0f) { al += (100.0f - al) * p->attack; ar += (100.0f - ar) * p->attack; }
    if (body == BIGO_BODY_CLIMBER && p->airborne && !p->dead) { al = 140.0f + 35.0f * sinf(t * 9.0f); ar = 140.0f - 35.0f * sinf(t * 9.0f); }   /* hand over hand */
    if (p->dead) { al *= 0.4f; ar *= 0.4f; }
    if (p->tumble > 0.0f && !p->dead) { al = 120.0f + 50.0f * sinf(t * 17.0f); ar = 120.0f - 50.0f * sinf(t * 17.0f); }   /* it flails */
    al += (172.0f - al) * p->lift; ar += (172.0f - ar) * p->lift;
    float el = b->elbow * (1.0f - 0.7f * p->lift);
    if (p->blade && !p->dead) {                                                /* both hands on the hilt, one behind the other */
        float near_[3], far_[3];
        for (int i = 0; i < 3; i++) { far_[i] = p->grip[i] - p->along[i] * 0.30f; near_[i] = p->grip[i] - p->along[i] * 0.88f; }
        glPushMatrix(); glRotatef(-(b->lean * (0.6f + 0.4f * pace) + idle * 1.5f), 1, 0, 0); glTranslatef(0, -b->hip, 0);
        arm_to(b, -1, far_, b->hip); arm_to(b, 1, near_, b->hip);
        glPopMatrix();
    } else {
    arm(body, b, p, 1, al, el);
    if (p->wave > 0.0f && !p->dead) { ar += (170.0f - ar) * p->wave; g_arm_out = -p->wave * (16.0f + 26.0f * sinf(t * 11.0f)); }
    arm(body, b, p, -1, ar, zombie ? el : 4.0f);
    g_arm_out = 0.0f;
    }
    head(body, b, p);
    glPopMatrix();
}

void bigo_body_draw(int body, const BigoBodyPose *p) {
    if (body < 0 || body >= BIGO_BODY_COUNT || p->id < 0 || p->id >= BIGO_BODY_IDS) return;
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
    if (body == BIGO_BODY_CITIZEN) {
        static const float skin[5][3] = { { 0.90f, 0.72f, 0.60f }, { 0.80f, 0.60f, 0.46f }, { 0.62f, 0.43f, 0.31f }, { 0.44f, 0.29f, 0.21f }, { 0.95f, 0.80f, 0.70f } };
        static const float shirt[8][3] = { { 0.78f, 0.22f, 0.20f }, { 0.16f, 0.50f, 0.54f }, { 0.86f, 0.62f, 0.16f }, { 0.48f, 0.30f, 0.62f }, { 0.88f, 0.44f, 0.56f }, { 0.24f, 0.42f, 0.74f }, { 0.36f, 0.56f, 0.28f }, { 0.90f, 0.48f, 0.18f } };
        static const float pants[4][3] = { { 0.22f, 0.29f, 0.44f }, { 0.20f, 0.20f, 0.23f }, { 0.55f, 0.47f, 0.34f }, { 0.34f, 0.36f, 0.40f } };
        unsigned q = (unsigned)p->look;
        memcpy(mine.skin, skin[q % 5u], sizeof mine.skin); memcpy(mine.cloth, shirt[q / 5u % 8u], sizeof mine.cloth); memcpy(mine.legs, pants[q / 11u % 4u], sizeof mine.legs);
    }
    b = &mine;
    ink_begin(INK_SHEET_BODY, p->light);
    g_far = ink_distance() > CLOSE_BY;
    glPushMatrix();
    glScalef(p->scale, p->scale, p->scale);
    if (p->tumble > 0.0f) { glTranslatef(0, 3.5f, 0); glRotatef(p->tumble, 1, 0, 0); glTranslatef(0, -3.5f, 0); }
    else if (p->tumble < 0.0f) { glTranslatef(0, -p->tumble * 0.012f, 0); glRotatef(p->tumble, 1, 0, 0); }
    g_light = p->light;
    if (p->rim[3] > 0.0f) {
        float w = 0.035f + 0.0026f * ink_distance();      /* a pen line close up, and still a line far off */
        g_rim_w = (w > 0.12f ? 0.12f : w) / p->scale;
        memcpy(g_rim, p->rim, sizeof g_rim);
        glColor3f(g_rim[0], g_rim[1], g_rim[2]);
        glDepthMask(GL_FALSE);
        int was = g_far;
        ink_hull(1, g_rim_w); g_far = 1; ink_square(ink_distance() > 14.0f); body_once(body, b, p, l); ink_hull(0, 0); g_far = was;   /* its outline needs no fingers */
        glDepthMask(GL_TRUE);
    }
    ink_square(g_far);
    body_once(body, b, p, l);
    glPopMatrix();
    ink_end();
}
