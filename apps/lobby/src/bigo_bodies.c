/* apps/lobby/src/bigo_bodies.c -- see bigo_bodies.h. */
#include "bigo_bodies.h"

#include "../../../packages/common/protocol.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

/* ---- boxes: flat-shaded by face; the rim is the same boxes, fatter, in one colour, drawn first without depth ---- */
static int g_hull;
static float g_light = 1.0f, g_rim[4], g_rim_w = 0.13f;

static void box(float cx, float cy, float cz, float w, float h, float d, float r, float g, float b) {
    static const float shade[6] = { 1.0f, 0.78f, 0.86f, 0.86f, 1.12f, 0.55f };   /* front, back, sides, top, bottom */
    float e = g_hull ? g_rim_w : 0.0f;
    float x0 = cx - w * 0.5f - e, x1 = cx + w * 0.5f + e, y0 = cy - h * 0.5f - e, y1 = cy + h * 0.5f + e, z0 = cz - d * 0.5f - e, z1 = cz + d * 0.5f + e;
    const float q[6][12] = {
        { x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1 }, { x0, y0, z0, x0, y1, z0, x1, y1, z0, x1, y0, z0 },
        { x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0 }, { x1, y0, z0, x1, y1, z0, x1, y1, z1, x1, y0, z1 },
        { x0, y1, z1, x1, y1, z1, x1, y1, z0, x0, y1, z0 }, { x0, y0, z1, x0, y0, z0, x1, y0, z0, x1, y0, z1 } };
    glBegin(GL_QUADS);
    for (int f = 0; f < 6; f++) {
        float k = shade[f] * g_light;
        if (!g_hull) glColor3f(r * k, g * k, b * k);
        for (int v = 0; v < 4; v++) glVertex3f(q[f][v * 3], q[f][v * 3 + 1], q[f][v * 3 + 2]);
    }
    glEnd();
}
/* something that gives its own light: eyes, ice, a tank */
static void lit(float cx, float cy, float cz, float w, float h, float d, float r, float g, float b) {
    float l = g_light;
    g_light = 1.0f; box(cx, cy, cz, w, h, d, r, g, b); g_light = l;
}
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
        { 0.50f, 0.53f, 0.46f }, { 0.36f, 0.30f, 0.24f }, { 0.24f, 0.24f, 0.27f }, { 0.85f, 0.80f, 0.55f } },
    [BIGO_BODY_WALKER] = { "WALKER", 3.2f, 0.62f, 0.55f, 2.25f, 1.65f, 1.4f, 0.85f, 8, 1.05f, 0.45f, 1.2f, 1.15f, 1.0f, 78, 84, 3, 10, 24, 4,
        { 0.54f, 0.54f, 0.50f }, { 0.33f, 0.35f, 0.38f }, { 0.20f, 0.22f, 0.28f }, { 0.85f, 0.80f, 0.55f } },
    [BIGO_BODY_RUNNER] = { "RUNNER", 3.4f, 0.48f, 0.40f, 2.1f, 1.35f, 1.0f, 0.65f, 34, 0.88f, 0.34f, 1.2f, 1.2f, 0.9f, -30, -36, 10, 50, 52, 2,
        { 0.58f, 0.56f, 0.52f }, { 0.13f, 0.13f, 0.15f }, { 0.13f, 0.13f, 0.15f }, { 1.0f, 0.95f, 0.7f } },
    [BIGO_BODY_BRUTE] = { "BRUTE", 2.7f, 0.95f, 0.85f, 2.8f, 2.7f, 2.6f, 1.7f, 10, 1.7f, 0.78f, 1.4f, 1.35f, 0.95f, 30, 34, 16, 24, 16, 6,
        { 0.52f, 0.50f, 0.47f }, { 0.62f, 0.58f, 0.52f }, { 0.22f, 0.20f, 0.20f }, { 0.85f, 0.80f, 0.55f } },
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
};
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

static void leg(const Build *b, float side, float swing, float knee) {
    float up = b->hip * 0.52f, lo = b->hip - up;
    glPushMatrix();
    glTranslatef(side * (b->waist_w * 0.5f - b->thigh_w * 0.45f), b->hip, 0.0f);
    glRotatef(-swing, 1, 0, 0);
    box(0, -up * 0.5f, 0, b->thigh_w, up, b->thigh_w, C(b->legs));
    glTranslatef(0, -up, 0);
    glRotatef(knee, 1, 0, 0);
    box(0, -lo * 0.5f + 0.1f, 0, b->leg_w, lo - 0.2f, b->leg_w, b->legs[0] * 0.85f, b->legs[1] * 0.85f, b->legs[2] * 0.85f);
    box(0, -lo + 0.14f, b->leg_w * 0.35f, b->leg_w * 1.1f, 0.28f, b->leg_w * 1.9f, b->legs[0] * 0.5f, b->legs[1] * 0.5f, b->legs[2] * 0.5f);
    glPopMatrix();
}

/* one arm in the trunk's frame (the lean taken back out, so "forward" is forward). hand: what is at the end of it */
static void arm(int body, const Build *b, const BigoBodyPose *p, float side, float reach, float elbow) {
    float r = b->cloth[0], g = b->cloth[1], bl = b->cloth[2];
    int bare = body == BIGO_BODY_BRUTE || body == BIGO_BODY_JITTER || body == BIGO_BODY_CLIMBER || body == BIGO_BODY_TITAN || body == BIGO_BODY_ALPHA || body == BIGO_BODY_ROT;
    glPushMatrix();
    glTranslatef(side * b->shoulder, b->torso_h - 0.25f, 0);
    glRotatef(-b->lean, 1, 0, 0);
    glRotatef(side * b->spread, 0, 0, 1);
    glRotatef(-reach, 1, 0, 0);
    box(0, -b->upper * 0.5f, 0, b->arm_w, b->upper, b->arm_w, bare ? b->skin[0] : r, bare ? b->skin[1] : g, bare ? b->skin[2] : bl);
    glTranslatef(0, -b->upper, 0);
    glRotatef(-elbow, 1, 0, 0);
    box(0, -b->lower * 0.5f, 0, b->arm_w * 0.88f, b->lower, b->arm_w * 0.88f,
        bare || body == BIGO_BODY_SHAMBLER ? b->skin[0] * 0.9f : r, bare || body == BIGO_BODY_SHAMBLER ? b->skin[1] * 0.9f : g, bare || body == BIGO_BODY_SHAMBLER ? b->skin[2] * 0.9f : bl);
    glTranslatef(0, -b->lower, 0);
    float hw = b->arm_w * 0.95f;
    if (body == BIGO_BODY_SCIENTIST) box(0, -0.16f, 0, hw, 0.4f, hw, p->mark[0] * 0.8f, p->mark[1] * 0.8f, p->mark[2] * 0.8f);   /* gloves */
    else box(0, -0.16f, 0, hw, 0.4f, hw, C(b->skin));
    if (body == BIGO_BODY_CLIMBER) {             /* claws */
        for (int i = -1; i <= 1; i++) box((float)i * 0.2f, -0.85f, 0.08f, 0.12f, 1.1f, 0.16f, 0.95f, 0.90f, 0.75f);
    } else if (body == BIGO_BODY_TITAN) box(0, -0.35f, 0, hw * 1.5f, 0.9f, hw * 1.5f, b->cloth[0] * 1.2f, b->cloth[1] * 1.2f, b->cloth[2] * 1.2f);   /* fists */
    else if (body == BIGO_BODY_ALPHA) for (int i = -1; i <= 1; i += 2) box((float)i * 0.15f, -0.6f, 0.05f, 0.1f, 0.6f, 0.12f, 0.85f, 0.82f, 0.74f);
    else if (body == BIGO_BODY_MEN && side < 0) {  /* the pistol, along the arm */
        box(0, -0.55f, 0.18f, 0.18f, 0.95f, 0.26f, 0.16f, 0.16f, 0.18f);
        if (p->attack > 0.05f) lit(0, -1.25f, 0.2f, 0.45f * p->attack, 0.6f * p->attack, 0.45f * p->attack, 1.0f, 0.85f, 0.4f);
    } else if (body == BIGO_BODY_SCIENTIST && side < 0) {   /* the ray: a dish on a coil of their strain */
        box(0, -0.5f, 0.12f, 0.24f, 0.8f, 0.3f, 0.35f, 0.37f, 0.42f);
        lit(0, -0.95f, 0.12f, 0.5f, 0.16f, 0.5f, p->mark[0], p->mark[1], p->mark[2]);
        lit(0, -1.15f, 0.12f, 0.16f, 0.3f, 0.16f, 1, 1, 1);
    } else if (body == BIGO_BODY_FROST) lit(0, -0.45f, 0, hw * 1.25f, 0.55f, hw * 1.25f, 0.75f, 0.95f, 1.0f);   /* its hands are ice */
    glPopMatrix();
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
    case BIGO_BODY_SHAMBLER:
        box(-0.35f, h * 0.30f, cd * 0.5f + 0.02f, 0.6f, 0.7f, 0.05f, 0.34f, 0.12f, 0.10f);              /* a hole in him */
        box(0.45f, -0.15f, 0, 0.7f, 0.6f, cd + 0.12f, b->cloth[0] * 0.8f, b->cloth[1] * 0.8f, b->cloth[2] * 0.8f);   /* the shirt hangs out */
        break;
    case BIGO_BODY_WALKER:
        box(0, h * 0.98f, -cd * 0.45f, 1.1f, 0.5f, 0.5f, b->cloth[0] * 0.8f, b->cloth[1] * 0.8f, b->cloth[2] * 0.8f);   /* the hood, down */
        box(0, h * 0.25f, cd * 0.5f + 0.03f, 1.0f, 0.5f, 0.08f, b->cloth[0] * 0.75f, b->cloth[1] * 0.75f, b->cloth[2] * 0.75f);
        break;
    case BIGO_BODY_RUNNER:
        for (int s = -1; s <= 1; s += 2) box((float)s * (b->chest_w * 0.5f + 0.01f), h * 0.5f, 0, 0.05f, h * 0.9f, 0.2f, 0.85f, 0.85f, 0.88f);   /* stripes */
        break;
    case BIGO_BODY_BRUTE:
        box(0, h * 0.36f, cd * 0.5f + 0.1f, b->waist_w * 0.9f, h * 0.7f, 0.6f, 0.60f, 0.57f, 0.52f);    /* belly under a butcher's apron */
        box(0, -0.3f, cd * 0.5f + 0.1f, b->waist_w * 0.8f, 1.3f, 0.12f, 0.60f, 0.57f, 0.52f);
        box(0.3f, h * 0.35f, cd * 0.5f + 0.42f, 0.9f, 0.8f, 0.05f, 0.40f, 0.10f, 0.08f);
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
        box(0, h * 0.36f, 0.25f, b->waist_w * br, h * 0.62f, (cd + 0.5f) * br, b->skin[0] * 0.92f, b->skin[1] * 0.92f, b->skin[2] * 0.92f);
        for (int i = 0; i < 7; i++) {
            float k = 0.42f + 0.10f * sinf(t * 3.0f + (float)i * 1.7f);
            lit(bo[i][0] * 1.3f, h * bo[i][1], bo[i][2] * ((cd + 0.5f) * 0.5f) + (bo[i][2] > 0 ? 0.32f : 0.1f), k, k, k, 0.85f, 1.0f, 0.35f);
        }
        break; }
    case BIGO_BODY_JITTER:
        for (int i = 0; i < 4; i++) box(0, h * (0.22f + 0.2f * (float)i), cd * 0.5f + 0.02f, 0.85f, 0.09f, 0.06f, 0.45f, 0.34f, 0.02f);   /* ribs */
        break;
    case BIGO_BODY_TITAN:
        for (int s = -1; s <= 1; s += 2) {
            box((float)s * (b->shoulder - 0.1f), h + 0.15f, 0, 1.5f, 0.9f, 1.7f, b->cloth[0] * 1.15f, b->cloth[1] * 1.15f, b->cloth[2] * 1.15f);
            box((float)s * (b->shoulder + 0.1f), h + 0.85f, 0, 0.4f, 0.8f, 0.4f, 0.95f, 0.88f, 0.75f);
            box((float)s * 0.75f, h * 0.68f, cd * 0.5f + 0.08f, 1.3f, 0.9f, 0.25f, b->skin[0] * 1.1f, b->skin[1] * 1.1f, b->skin[2]);   /* chest */
        }
        lit(0, h * 0.45f, cd * 0.5f + 0.05f, 0.35f, 0.35f, 0.2f, 1.0f, 0.95f, 0.5f);
        break;
    case BIGO_BODY_CLIMBER:
        for (int i = 0; i < 4; i++) box(0, h * (0.2f + 0.24f * (float)i), -cd * 0.5f - 0.15f, 0.22f, 0.3f, 0.5f, 0.95f, 0.90f, 0.75f);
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
    else if (body > BIGO_BODY_MEN && body != BIGO_BODY_SCIENTIST) glRotatef(6.0f * sinf(t * 1.7f), 0, 0, 1);
    box(0, s * 0.55f, 0, s * 0.92f, s * 1.1f, s, C(b->skin));
    switch (body) {
    case BIGO_BODY_MEN:
        box(0, s * 0.68f, f, s * 0.86f, s * 0.2f, 0.06f, 0.02f, 0.02f, 0.03f);                          /* the glasses */
        box(0, s * 1.08f, 0, s * 1.55f, 0.1f, s * 1.6f, 0.05f, 0.05f, 0.06f);                           /* the hat */
        box(0, s * 1.33f, 0, s * 0.98f, 0.45f, s * 1.0f, 0.06f, 0.06f, 0.08f);
        box(0, s * 1.18f, 0, s * 1.0f, 0.12f, s * 1.02f, 0.30f, 0.05f, 0.05f);
        return;
    case BIGO_BODY_SCIENTIST:
        box(0, s * 1.12f, -0.08f, s * 1.05f, s * 0.3f, s * 1.05f, 0.80f, 0.80f, 0.84f);                 /* white hair, on end */
        for (int i = -1; i <= 1; i++) box((float)i * 0.34f, s * 1.38f, -0.1f, 0.22f, 0.4f, 0.3f, 0.84f, 0.84f, 0.88f);
        box(0, s * 0.68f, 0, s * 1.0f, s * 0.12f, s * 1.08f, 0.15f, 0.15f, 0.17f);                      /* goggles */
        for (int i = -1; i <= 1; i += 2) lit((float)i * s * 0.23f, s * 0.68f, f + 0.06f, s * 0.34f, s * 0.3f, 0.14f, p->mark[0], p->mark[1], p->mark[2]);
        return;
    case BIGO_BODY_WALKER: box(0, s * 0.7f, -0.12f, s * 1.08f, s * 1.0f, s * 0.95f, b->cloth[0], b->cloth[1], b->cloth[2]); break;
    case BIGO_BODY_SHAMBLER: box(0.1f, s * 1.1f, -0.1f, s * 0.8f, 0.16f, s * 0.8f, 0.18f, 0.15f, 0.12f); break;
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
    if (!p->dead) for (int i = -1; i <= 1; i += 2) lit((float)i * s * 0.22f, s * 0.68f, f, s * 0.2f, s * 0.14f, 0.05f, C(b->eyes));
    float jaw = 0.10f + 0.28f * p->attack;
    box(0, s * 0.24f, f, s * 0.5f, jaw, 0.05f, 0.16f, 0.02f, 0.02f);
}

static void body_once(int body, const Build *b, const BigoBodyPose *p, const Legs *l) {
    float s = sinf(l->phase), c = cosf(l->phase), pace = p->dead ? 0.0f : l->pace, t = (float)p->now_ms * 0.001f + (float)p->id * 1.3f;
    float swing = b->stride * (0.35f + 0.65f * pace) * (pace > 0.02f ? 1.0f : 0.0f);
    float idle = p->dead ? 0.0f : sinf(t * 1.6f);
    int zombie = body != BIGO_BODY_MEN && body != BIGO_BODY_SCIENTIST;
    glPushMatrix();
    glTranslatef(0, 0.10f * fabsf(s) * pace, 0);
    if (body == BIGO_BODY_JITTER && !p->dead) glTranslatef(0.07f * sinf(t * 61.0f), 0, 0.05f * sinf(t * 47.0f));   /* it cannot stand still */
    glRotatef(b->sway * s * (0.3f + 0.7f * pace), 0, 0, 1);
    if (p->airborne && !p->dead) { leg(b, 1, 30.0f + 14.0f * s, 46); leg(b, -1, -8.0f - 14.0f * s, 34); }
    else {
        leg(b, 1, swing * s, swing * 0.9f * (c > 0 ? c : 0) + 4.0f);
        leg(b, -1, -swing * s, swing * 0.9f * (c < 0 ? -c : 0) + 4.0f);
    }
    glTranslatef(0, b->hip, 0);
    glRotatef(b->lean * (0.6f + 0.4f * pace) + idle * 1.5f + 14.0f * p->attack * (float)zombie, 1, 0, 0);
    box(0, b->torso_h * 0.24f, 0, b->waist_w, b->torso_h * 0.48f, b->depth * 0.92f, b->cloth[0] * 0.92f, b->cloth[1] * 0.92f, b->cloth[2] * 0.92f);
    box(0, b->torso_h * 0.72f, 0, b->chest_w, b->torso_h * 0.56f, b->depth, C(b->cloth));
    dress(body, b, p);
    float al = b->reach_l + idle * 4.0f - swing * 0.35f * s, ar = b->reach_r - idle * 4.0f + swing * 0.35f * s;
    if (!zombie) ar = b->reach_r + p->pitch + 10.0f * p->attack + idle;        /* the gun hand follows the aim */
    else if (p->attack > 0.0f) { al += (100.0f - al) * p->attack; ar += (100.0f - ar) * p->attack; }
    if (body == BIGO_BODY_CLIMBER && p->airborne && !p->dead) { al = 140.0f + 35.0f * sinf(t * 9.0f); ar = 140.0f - 35.0f * sinf(t * 9.0f); }   /* hand over hand */
    if (p->dead) { al *= 0.4f; ar *= 0.4f; }
    if (p->tumble > 0.0f && !p->dead) { al = 120.0f + 50.0f * sinf(t * 17.0f); ar = 120.0f - 50.0f * sinf(t * 17.0f); }   /* it flails */
    al += (172.0f - al) * p->lift; ar += (172.0f - ar) * p->lift;
    float el = b->elbow * (1.0f - 0.7f * p->lift);
    arm(body, b, p, 1, al, el);
    arm(body, b, p, -1, ar, zombie ? el : 4.0f);
    head(body, b, p);
    glPopMatrix();
}

void bigo_body_draw(int body, const BigoBodyPose *p) {
    if (body < 0 || body >= BIGO_BODY_COUNT || p->id < 0 || p->id >= BIGO_BODY_IDS) return;
    const Build *b = &k_build[body];
    Legs *l = &g_legs[p->id];
    walk(b, p, l);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    glPushMatrix();
    glScalef(p->scale, p->scale, p->scale);
    if (p->tumble > 0.0f) { glTranslatef(0, 3.5f, 0); glRotatef(p->tumble, 1, 0, 0); glTranslatef(0, -3.5f, 0); }
    else if (p->tumble < 0.0f) { glTranslatef(0, -p->tumble * 0.012f, 0); glRotatef(p->tumble, 1, 0, 0); }
    g_light = p->light;
    if (p->rim[3] > 0.0f) {
        g_rim_w = 0.12f / p->scale;
        memcpy(g_rim, p->rim, sizeof g_rim);
        glColor3f(g_rim[0], g_rim[1], g_rim[2]);
        glDepthMask(GL_FALSE);
        g_hull = 1; body_once(body, b, p, l); g_hull = 0;
        glDepthMask(GL_TRUE);
    }
    body_once(body, b, p, l);
    glPopMatrix();
    glPopAttrib();
}
