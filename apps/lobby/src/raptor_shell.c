/* raptor_shell.c -- see raptor_shell.h.
 *
 * An original machine on the founder's own bones. Her raptor's outline and its greens are kept, as enamel on steel; what is under it is what the physics
 * says is under it (GOLDENBAND robots/raptor.rig.json): a motor wherever a joint is driven -- two side by side at the hip, the knee, the toes and the root
 * of the tail, so those are the wide ones -- and none at the tail's end, which has springs there and is a steel whip here. The rams, the hoses, the blades
 * down its back and its face are for show.
 *
 * Every piece is a bar of ink_model.c on the truck sheet, given in the model's metres as it stands in its bind pose (z ahead, y up, x to its left), on the
 * bone that carries it. They are cut once (ink_bake_*): afterwards a raptor is one matrix and two arrays a bone. */
#include "raptor_shell.h"
#include "ink_model.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef const float Rgb[3];
static Rgb GREEN = { 0.36f, 0.50f, 0.25f }, LIGHT = { 0.46f, 0.60f, 0.31f }, DARK = { 0.15f, 0.21f, 0.15f }, SAND = { 0.76f, 0.68f, 0.47f }, GUN = { 0.33f, 0.34f, 0.37f }, METAL = { 0.55f, 0.57f, 0.60f },
           BRASS = { 0.92f, 0.60f, 0.20f }, RUBBER = { 0.15f, 0.15f, 0.16f }, STEEL = { 0.86f, 0.88f, 0.90f }, EMBER = { 0.55f, 0.20f, 0.12f };

enum { HIPS, SPINE, CHEST, NECK1, NECK2, HEAD, JAW, TAIL1, TAIL2, TAIL3, THIGH, SHIN = THIGH + 2, FOOT = SHIN + 2, TOES = FOOT + 2, SICKLE = TOES + 2, UPPER = SICKLE + 2, FORE = UPPER + 2, HAND = FORE + 2, FINGERS = HAND + 2, PARTS = FINGERS + 2 };
static const char *const BONE[PARTS] = { "hips", "spine", "chest", "neck1", "neck2", "head", "jaw", "tail1", "tail2", "tail3", "thigh_L", "thigh_R", "shin_L", "shin_R", "foot_L", "foot_R", "toes_L", "toes_R",
    "sickle_L", "sickle_R", "upperarm_L", "upperarm_R", "forearm_L", "forearm_R", "hand_L", "hand_R", "fingers_L", "fingers_R" };
#define PENS 5
static const float PEN[PENS] = { 0.0030f, 0.0055f, 0.0085f, 0.0145f, 0.026f };          /* metres of the model: how thick the line is, near to far */
#define CORNERS 15000
static struct {
    int tried, ready, bone[PARTS], n, pens;
    InkVert v[CORNERS]; unsigned char hit[CORNERS][4], burnt[CORNERS][4]; float line[PENS][CORNERS][3];
    struct { int from, big, all; } part[PARTS];                               /* its corners: where they begin, how many are seen from afar, how many there are */
} X;

/* ---- how a piece is given ---------------------------------------------------------------------------------------------------------------------------- */
#define C1(a) ((InkCells){ (a), (a), (a), (a) })
#define C2(a, b) ((InkCells){ (a), (a), (a), (b) })
#define C4(a, b, c, d) ((InkCells){ (a), (b), (c), (d) })
typedef struct { float x, y, z; } P3;
/* from a to b: `w` across and `d` deep at each end, deep the way `face` looks (its front cell is there). Not a mirror: the other leg is given with its own x */
static void bar(P3 a, P3 b, P3 face, float w0, float d0, float w1, float d1, float cut, InkCells c, Rgb rgb) {
    float y[3] = { b.x - a.x, b.y - a.y, b.z - a.z }, l = sqrtf(y[0] * y[0] + y[1] * y[1] + y[2] * y[2]), z[3] = { face.x, face.y, face.z }, k, m[16] = { 0 };
    for (int i = 0; i < 3; i++) y[i] /= l;
    k = z[0] * y[0] + z[1] * y[1] + z[2] * y[2]; for (int i = 0; i < 3; i++) z[i] -= k * y[i];
    k = 1.0f / sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]); for (int i = 0; i < 3; i++) z[i] *= k;
    m[0] = y[1] * z[2] - y[2] * z[1]; m[1] = y[2] * z[0] - y[0] * z[2]; m[2] = y[0] * z[1] - y[1] * z[0]; memcpy(m + 4, y, 12); memcpy(m + 8, z, 12); m[12] = a.x; m[13] = a.y; m[14] = a.z; m[15] = 1;
    ink_bake_at(m); ink_bar(1, 0, 0, 0, l, w0, d0, w1, d1, 0, 0, cut, c, rgb);
}
static const P3 UP = { 0, 1, 0 }, AHEAD = { 0, 0, 1 };
/* a motor: its axle across, from x0 to x1, `y` up and `z` ahead */
static void motor(float x0, float x1, float y, float z, float dia, int face, Rgb rgb) { bar((P3){ x0, y, z }, (P3){ x1, y, z }, UP, dia, dia, dia, dia, 1.0f, C2(INK_FRAME, face), rgb); }
/* a cylinder and the rod that comes out of it */
static void ram(P3 a, P3 b, float dia) {
    P3 m = { (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f };
    bar(a, m, AHEAD, dia, dia, dia, dia, 1.0f, C1(INK_FRAME), GUN); bar(m, b, AHEAD, dia * 0.6f, dia * 0.6f, dia * 0.6f, dia * 0.6f, 1.0f, C1(INK_RAM), STEEL);
}
/* one of the blades down its back: it stands at (y, z), leans back, and is thin */
static void blade(float y, float z, float h, float back, float deep, Rgb rgb) { bar((P3){ 0, y, z }, (P3){ 0, y + h, z - back }, AHEAD, 0.014f, deep, 0.004f, deep * 0.30f, 0.0f, C1(INK_GREASE), rgb); }

/* ---- the machine: `fine` is what nobody misses from thirty metres ---------------------------------------------------------------------------------------- */
static void piece(int p, int fine) {
    const int two = p >= THIGH; const float s = two && (p - THIGH) % 2 ? -1.0f : 1.0f; const int q = two ? THIGH + (p - THIGH) / 2 * 2 : p;
    #define V(x_, y_, z_) ((P3){ (x_), (y_), (z_) })
    #define M(x_, y_, z_) ((P3){ s * (x_), (y_), (z_) })
    switch (q) {
    case HIPS:
        if (!fine) {
            bar(V(0, .572f, -.130f), V(0, .578f, .090f), UP, .120f, .150f, .135f, .175f, .40f, C2(INK_FRAME, INK_FRAME), GUN);
            bar(V(0, .655f, -.142f), V(0, .668f, .098f), UP, .112f, .076f, .150f, .092f, .55f, C4(INK_BODYWORK, INK_PAINT, INK_PAINT, INK_BODYWORK), GREEN);           /* a saddle of plate */
            bar(V(0, .478f, -.085f), V(0, .470f, .075f), UP, .075f, .045f, .105f, .060f, .50f, C1(INK_BODYWORK), SAND);                                                 /* and a belly pan */
            motor(-.056f, .056f, .585f, -.132f, .098f, INK_HUB, BRASS);                                                                                                  /* the tail's root: two, one behind the other */
            blade(.690f, .075f, .070f, .050f, .072f, DARK); blade(.688f, -.005f, .066f, .050f, .068f, DARK); blade(.680f, -.082f, .058f, .048f, .062f, DARK);
        } else for (int k = -1; k <= 1; k += 2) {
            bar(V(.070f * k, .520f, .010f), V(.070f * k, .520f, .108f), UP, .066f, .066f, .066f, .066f, 1.0f, C2(INK_FRAME, INK_HUB), METAL);                             /* the motors that lift a hip sideways look ahead */
            bar(V(.080f * k, .640f, -.105f), V(.086f * k, .650f, -.020f), UP, .020f, .030f, .020f, .034f, .30f, C1(INK_HAZARD), BRASS);
        }
        break;
    case SPINE:
        if (!fine) bar(V(0, .574f, .060f), V(0, .580f, .205f), UP, .118f, .160f, .122f, .165f, .70f, C2(INK_TREAD, INK_TREAD), RUBBER);                                  /* bellows, where it bends */
        else { bar(V(0, .575f, .092f), V(0, .575f, .104f), UP, .128f, .172f, .128f, .172f, .70f, C1(INK_RAM), METAL); bar(V(0, .578f, .150f), V(0, .578f, .162f), UP, .130f, .176f, .130f, .176f, .70f, C1(INK_RAM), METAL); }
        break;
    case CHEST:
        if (!fine) {
            bar(V(0, .588f, .178f), V(0, .606f, .395f), UP, .182f, .205f, .122f, .155f, .42f, C4(INK_LOUVRE, INK_PAINT, INK_PAINT, INK_FRAME), GREEN);                    /* ribs: the air goes in between them */
            bar(V(0, .672f, .172f), V(0, .694f, .418f), UP, .150f, .064f, .096f, .056f, .55f, C4(INK_BODYWORK, INK_PAINT, INK_PAINT, INK_BODYWORK), LIGHT);
            bar(V(0, .498f, .190f), V(0, .532f, .404f), UP, .118f, .060f, .084f, .052f, .50f, C1(INK_BODYWORK), SAND);
            bar(V(0, .712f, .205f), V(0, .722f, .330f), UP, .074f, .046f, .066f, .042f, .40f, C2(INK_LOUVRE, INK_FRAME), GUN);                                          /* the battery */
            blade(.712f, .392f, .062f, .044f, .058f, DARK);
        } else for (int k = -1; k <= 1; k += 2) {
            bar(V(.060f * k, .520f, .395f), V(.052f * k, .650f, .425f), AHEAD, .022f, .022f, .022f, .022f, 1.0f, C1(INK_TREAD), RUBBER);                                 /* hoses, up into its neck */
            bar(V(.050f * k, .708f, .345f), V(.040f * k, .716f, .395f), UP, .016f, .022f, .014f, .020f, .5f, C1(INK_HAZARD), BRASS);
        }
        break;
    case NECK1:
        if (!fine) {
            bar(V(0, .622f, .392f), V(0, .802f, .528f), AHEAD, .060f, .066f, .048f, .054f, .80f, C1(INK_FRAME), GUN);
            bar(V(0, .668f, .372f), V(0, .762f, .440f), V(0, .6f, -.8f), .076f, .034f, .064f, .030f, .50f, C1(INK_PAINT), GREEN);                                         /* two shells down the nape */
            bar(V(0, .764f, .434f), V(0, .842f, .490f), V(0, .6f, -.8f), .064f, .030f, .054f, .026f, .50f, C1(INK_BODYWORK), LIGHT);
            bar(V(0, .604f, .438f), V(0, .770f, .562f), AHEAD, .034f, .026f, .028f, .024f, 1.0f, C1(INK_TREAD), RUBBER);
        } else { for (int k = -1; k <= 1; k += 2) ram(V(.044f * k, .628f, .418f), V(.036f * k, .792f, .540f), .020f); bar(V(0, .735f, .398f), V(0, .775f, .345f), AHEAD, .012f, .050f, .004f, .014f, 0, C1(INK_GREASE), DARK); }
        break;
    case NECK2:
        if (!fine) { motor(-.036f, .036f, .800f, .525f, .070f, INK_HUB, METAL); bar(V(0, .805f, .528f), V(0, .900f, .588f), AHEAD, .044f, .048f, .046f, .048f, .80f, C1(INK_FRAME), GUN); bar(V(0, .845f, .492f), V(0, .925f, .545f), V(0, .6f, -.8f), .054f, .026f, .060f, .024f, .50f, C1(INK_BODYWORK), GREEN); }
        break;
    case HEAD:
        if (!fine) {
            bar(V(0, .906f, .552f), V(0, .912f, .690f), UP, .080f, .088f, .098f, .094f, .45f, C4(INK_PAINT, INK_BODYWORK, INK_FRAME, INK_FRAME), GREEN);                   /* a helmet */
            bar(V(0, .898f, .684f), V(0, .877f, .862f), UP, .080f, .058f, .036f, .034f, .42f, C4(INK_FRAME, INK_FRAME, INK_FRAME, INK_LOUVRE), METAL);                    /* and a muzzle of bare steel */
            bar(V(0, .932f, .680f), V(0, .899f, .842f), UP, .066f, .020f, .030f, .014f, .40f, C1(INK_PAINT), LIGHT);
            for (int k = -1; k <= 1; k += 2) {
                bar(V(.049f * k, .918f, .622f), V(.043f * k, .912f, .722f), UP, .008f, .036f, .008f, .026f, .2f, C1(INK_GREASE), RUBBER);                                 /* what the eye sits in */
                bar(V(.040f * k, .962f, .600f), V(.042f * k, .932f, .735f), UP, .034f, .022f, .020f, .012f, .3f, C1(INK_GREASE), DARK);                                   /* a brow: it is never pleased */
                bar(V(.030f * k, .944f, .590f), V(.050f * k, .984f, .470f), UP, .010f, .046f, .004f, .010f, 0, C1(INK_GREASE), DARK);                                     /* blades swept back from it */
                motor(k > 0 ? .038f : -.060f, k > 0 ? .060f : -.038f, .860f, .662f, .050f, INK_HUB, BRASS);                                                                 /* what shuts its mouth */
            }
            bar(V(0, .950f, .605f), V(0, 1.004f, .480f), UP, .012f, .054f, .004f, .012f, 0, C1(INK_GREASE), DARK);
        } else {
            bar(V(0, .872f, .655f), V(0, .864f, .725f), UP, .056f, .010f, .050f, .010f, 0, C1(INK_RADIATOR), EMBER);                                                      /* where its voice comes from */
            for (int k = -1; k <= 1; k += 2) {
                for (int t = 0; t < 6; t++) { float f = (float)t / 5.0f, z = .706f + .148f * f, x = (.037f - .019f * f) * k, y = .874f - .010f * f; bar(V(x, y, z), V(x * .92f, y - (t == 1 ? .030f : .021f), z + .003f), AHEAD, .009f, .014f, .001f, .002f, 0, C1(INK_GREASE), STEEL); }
                bar(V(.018f * k, .900f, .826f), V(.016f * k, .898f, .846f), UP, .012f, .008f, .010f, .006f, 0, C1(INK_GREASE), RUBBER);
            }
            bar(V(0, .934f, .700f), V(0, .908f, .800f), UP, .016f, .010f, .010f, .008f, 0, C1(INK_HAZARD), BRASS);
        }
        break;
    case JAW:
        if (!fine) { bar(V(0, .846f, .650f), V(0, .815f, .838f), UP, .072f, .026f, .032f, .020f, .35f, C1(INK_FRAME), METAL); bar(V(0, .828f, .680f), V(0, .802f, .812f), UP, .054f, .016f, .028f, .014f, .4f, C1(INK_BODYWORK), GREEN); }
        else for (int k = -1; k <= 1; k += 2) for (int t = 0; t < 5; t++) { float f = (float)t / 4.0f, z = .712f + .112f * f, x = (.029f - .014f * f) * k, y = .846f - .020f * f; bar(V(x, y, z), V(x * .94f, y + .018f, z + .002f), AHEAD, .008f, .012f, .001f, .002f, 0, C1(INK_GREASE), STEEL); }
        break;
    case TAIL1:
        if (!fine) {
            bar(V(0, .585f, -.145f), V(0, .602f, -.415f), UP, .050f, .060f, .036f, .042f, .90f, C1(INK_TREAD), RUBBER);
            bar(V(0, .586f, -.182f), V(0, .590f, -.250f), UP, .092f, .104f, .082f, .092f, .50f, C4(INK_PAINT, INK_PAINT, INK_PAINT, INK_FRAME), GREEN);                      /* it goes on in rings, green and dark */
            bar(V(0, .591f, -.264f), V(0, .595f, -.322f), UP, .080f, .090f, .071f, .079f, .50f, C2(INK_BODYWORK, INK_FRAME), DARK);
            bar(V(0, .596f, -.336f), V(0, .601f, -.394f), UP, .069f, .077f, .060f, .066f, .50f, C4(INK_PAINT, INK_PAINT, INK_PAINT, INK_FRAME), GREEN);
            blade(.632f, -.196f, .044f, .044f, .052f, DARK); blade(.632f, -.350f, .030f, .036f, .040f, DARK);
        } else for (int k = -1; k <= 1; k += 2) ram(V(.044f * k, .582f, -.150f), V(.030f * k, .600f, -.410f), .015f);
        break;
    case TAIL2:
        if (!fine) {
            motor(-.036f, .036f, .603f, -.420f, .058f, INK_HUB, BRASS);
            bar(V(0, .603f, -.430f), V(0, .610f, -.775f), UP, .032f, .036f, .018f, .020f, .90f, C1(INK_TREAD), RUBBER);
            bar(V(0, .604f, -.462f), V(0, .606f, -.530f), UP, .056f, .062f, .050f, .055f, .50f, C2(INK_BODYWORK, INK_FRAME), DARK); bar(V(0, .606f, -.548f), V(0, .608f, -.620f), UP, .048f, .053f, .041f, .045f, .50f, C2(INK_PAINT, INK_FRAME), GREEN);
            bar(V(0, .608f, -.640f), V(0, .610f, -.706f), UP, .039f, .043f, .033f, .036f, .50f, C2(INK_BODYWORK, INK_FRAME), DARK); bar(V(0, .610f, -.722f), V(0, .611f, -.768f), UP, .031f, .034f, .026f, .029f, .50f, C2(INK_PAINT, INK_FRAME), GREEN);
        }
        break;
    case TAIL3:                                                                                                                                                         /* no motor goes this far: a spring, and a whip */
        if (!fine) { bar(V(0, .611f, -.775f), V(0, .623f, -1.125f), UP, .020f, .020f, .007f, .007f, 1.0f, C1(INK_RAM), STEEL); bar(V(0, .623f, -1.110f), V(0, .625f, -1.160f), UP, .018f, .018f, .006f, .006f, 1.0f, C1(INK_RAM), BRASS); }
        else for (int t = 0; t < 4; t++) bar(V(0, .612f, -.792f - .040f * t), V(0, .612f, -.806f - .040f * t), UP, .031f - .002f * t, .031f - .002f * t, .031f - .002f * t, .031f - .002f * t, 1.0f, C1(INK_RAM), METAL);
        break;
    case THIGH:
        if (!fine) {
            motor(s * .080f, s * .160f, .570f, 0, .150f, INK_HUB, METAL);                                                                                                /* two motors side by side: a wide hip */
            motor(s * .158f, s * .172f, .570f, 0, .104f, INK_HUB, BRASS);
            bar(M(.116f, .555f, .002f), M(.120f, .325f, .052f), AHEAD, .050f, .086f, .040f, .056f, .45f, C1(INK_FRAME), GUN);
            bar(M(.150f, .512f, -.002f), M(.143f, .366f, .034f), AHEAD, .030f, .118f, .024f, .074f, .60f, C4(INK_PAINT, INK_BODYWORK, INK_BODYWORK, INK_FRAME), GREEN);     /* the thigh's shell */
            bar(M(.118f, .500f, .078f), M(.120f, .378f, .096f), AHEAD, .056f, .024f, .040f, .018f, .45f, C1(INK_BODYWORK), LIGHT);
        } else {
            ram(M(.122f, .535f, -.082f), M(.120f, .340f, -.008f), .034f);
            bar(M(.150f, .356f, .040f), M(.150f, .332f, .048f), AHEAD, .020f, .060f, .020f, .056f, .4f, C1(INK_HAZARD), BRASS);
            bar(M(.1655f, .470f, -.040f), M(.1635f, .446f, .056f), M(1, 0, 0), .026f, .004f, .018f, .004f, 0, C1(INK_GREASE), DARK); bar(M(.1635f, .424f, -.018f), M(.1610f, .404f, .056f), M(1, 0, 0), .020f, .004f, .013f, .004f, 0, C1(INK_GREASE), DARK);      /* her raptor's stripes */
        }
        break;
    case SHIN:
        if (!fine) {
            motor(s * .084f, s * .154f, .310f, .055f, .100f, INK_HUB, METAL); motor(s * .152f, s * .164f, .310f, .055f, .066f, INK_HUB, BRASS);
            bar(M(.120f, .300f, .046f), M(.120f, .165f, -.070f), AHEAD, .034f, .050f, .028f, .036f, .50f, C1(INK_FRAME), GUN);
            bar(M(.122f, .318f, -.002f), M(.121f, .200f, -.092f), V(0, .65f, -.76f), .052f, .042f, .030f, .020f, .55f, C1(INK_PAINT), GREEN);                              /* a calf */
            bar(M(.120f, .352f, .100f), M(.120f, .284f, .106f), AHEAD, .052f, .020f, .038f, .016f, .50f, C1(INK_BODYWORK), LIGHT);                                        /* and a knee pad */
        } else ram(M(.106f, .268f, .066f), M(.110f, .160f, -.040f), .018f);
        break;
    case FOOT:
        if (!fine) {
            motor(s * .090f, s * .150f, .157f, -.078f, .078f, INK_HUB, METAL);
            bar(M(.120f, .150f, -.068f), M(.120f, .042f, .010f), AHEAD, .030f, .036f, .036f, .030f, .45f, C1(INK_FRAME), GUN);
            bar(M(.120f, .148f, -.036f), M(.120f, .066f, .026f), V(0, .6f, .8f), .036f, .016f, .040f, .014f, .45f, C1(INK_BODYWORK), LIGHT);
        } else { motor(s * .149f, s * .157f, .157f, -.078f, .050f, INK_HUB, BRASS); ram(M(.120f, .128f, -.092f), M(.120f, .034f, -.018f), .015f); }
        break;
    case TOES:
        if (!fine) {
            motor(s * .080f, s * .160f, .034f, .015f, .046f, INK_HUB, BRASS);
            bar(M(.120f, .017f, -.032f), M(.120f, .014f, .020f), UP, .044f, .028f, .058f, .028f, .30f, C1(INK_TREAD), RUBBER);
            for (int t = 0; t < 3; t++) {
                const float x0 = .106f + .016f * t, x1 = .097f + .033f * t, x2 = .088f + .045f * t, l = t == 1 ? 1.0f : .93f;
                bar(M(x0, .026f, .018f), M(x1, .019f, .122f * l), UP, .026f, .026f, .022f, .020f, .35f, C2(INK_FRAME, INK_FRAME), GUN);
                bar(M(x1, .022f, .112f * l), M(x2, .005f, .174f * l), UP, .018f, .022f, .003f, .004f, .20f, C1(INK_RAM), STEEL);
            }
        } else for (int t = 0; t < 3; t++) { const float x0 = .108f + .015f * t, x1 = .098f + .032f * t; bar(M(x0, .033f, .040f), M(x1, .028f, .104f), UP, .022f, .010f, .018f, .008f, .4f, C1(INK_BODYWORK), GREEN); }
        break;
    case SICKLE:                                                                                                                                                        /* the claw it is known for: ground steel */
        if (!fine) {
            motor(s * .084f, s * .102f, .024f, .038f, .032f, INK_HUB, BRASS);
            bar(M(.093f, .024f, .034f), M(.086f, .068f, .056f), AHEAD, .014f, .030f, .013f, .024f, .25f, C1(INK_RAM), STEEL); bar(M(.086f, .066f, .056f), M(.080f, .088f, .092f), AHEAD, .013f, .024f, .009f, .014f, .25f, C1(INK_RAM), STEEL);
            bar(M(.080f, .087f, .090f), M(.076f, .080f, .128f), UP, .009f, .014f, .002f, .002f, .1f, C1(INK_RAM), STEEL);
        }
        break;
    case UPPER:
        if (!fine) {
            bar(M(.104f, .600f, .284f), M(.104f, .600f, .352f), UP, .058f, .058f, .058f, .058f, 1.0f, C2(INK_FRAME, INK_HUB), BRASS);
            bar(M(.104f, .600f, .318f), M(.250f, .600f, .318f), UP, .030f, .034f, .022f, .026f, .50f, C1(INK_FRAME), GUN); bar(M(.130f, .617f, .318f), M(.236f, .613f, .318f), UP, .044f, .018f, .034f, .014f, .45f, C1(INK_BODYWORK), GREEN);
        }
        break;
    case FORE:
        if (!fine) { bar(M(.250f, .600f, .296f), M(.250f, .600f, .340f), UP, .038f, .038f, .038f, .038f, 1.0f, C2(INK_FRAME, INK_HUB), METAL); bar(M(.250f, .600f, .318f), M(.380f, .600f, .318f), UP, .020f, .024f, .018f, .020f, .50f, C1(INK_FRAME), GUN); }
        else ram(M(.262f, .583f, .318f), M(.372f, .588f, .318f), .012f);
        break;
    case HAND: if (!fine) bar(M(.376f, .600f, .318f), M(.446f, .599f, .318f), UP, .026f, .020f, .042f, .018f, .40f, C1(INK_FRAME), METAL); break;
    case FINGERS:
        if (!fine) for (int t = -1; t <= 1; t++) { const float z = .318f + .012f * t, z1 = .318f + .046f * t, z2 = .318f + .066f * t; bar(M(.440f, .599f, z), M(.498f, .600f, z1), UP, .012f, .014f, .010f, .012f, .3f, C1(INK_FRAME), GUN); bar(M(.494f, .601f, z1), M(.560f, .584f, z2), UP, .011f, .014f, .002f, .002f, .1f, C1(INK_RAM), STEEL); }
        break;
    default: break;
    }
}

int raptor_shell_corners(void) { return X.ready ? X.n : 0; }
int raptor_shell_ready(const GSkel *k) {
    if (X.tried) return X.ready;
    X.tried = 1; ink_init(); for (int p = 0; p < PARTS; p++) if ((X.bone[p] = gskel_find_joint(k, BONE[p])) < 0) { fprintf(stderr, "[raptor] no bone %s: no shell\n", BONE[p]); return 0; }
    static InkVert fat[CORNERS]; ink_bake_begin(INK_SHEET_RIG, X.v, CORNERS);
    for (int p = 0; p < PARTS; p++) { X.part[p].from = ink_bake_count(); piece(p, 0); X.part[p].big = ink_bake_count() - X.part[p].from; piece(p, 1); X.part[p].all = ink_bake_count() - X.part[p].from; }
    X.n = ink_bake_count(); ink_bake_end(); if (X.n > CORNERS) { fprintf(stderr, "[raptor] its shell has more than %d corners\n", CORNERS); return 0; }
    for (int i = 0; i < X.n; i++) {
        const unsigned char *c = X.v[i].rgb; const float grey = 0.30f * c[0] + 0.55f * c[1] + 0.15f * c[2];
        for (int j = 0; j < 3; j++) { float h = c[j] * 1.15f + 74.0f, b = (grey * 0.62f + c[j] * 0.38f) * 0.58f + (j == 0 ? 14.0f : j == 1 ? 5.0f : 0.0f); X.hit[i][j] = (unsigned char)(h > 255 ? 255 : h); X.burnt[i][j] = (unsigned char)b; }
        X.hit[i][3] = X.burnt[i][3] = 255;
    }
    for (int w = 0; w < PENS; w++) {      /* the same again, fatter: the pen line */
        ink_bake_begin(INK_SHEET_RIG, fat, CORNERS); ink_hull(1, PEN[w]); for (int p = 0; p < PARTS; p++) { piece(p, 0); piece(p, 1); }
        const int n = ink_bake_count(); ink_hull(0, 0); ink_bake_end(); if (n != X.n) { fprintf(stderr, "[raptor] its outline has %d corners, it has %d\n", n, X.n); return 0; }
        for (int i = 0; i < n; i++) memcpy(X.line[w][i], fat[i].at, 12);
    }
    return X.ready = 1;
}

/* ---- on the screen --------------------------------------------------------------------------------------------------------------------------------------------- */
static void lamp(float x, float y, float z, float w, float h, float d, float r, float g, float b) { ink_light(-1.0f); ink_box(x, y, z, w, h, d, INK_GREASE, r, g, b); }
static void on(const float skin[][16], int part) { glPushMatrix(); glMultMatrixf(skin[X.bone[part]]); }
static void lights(const float skin[][16], const RaptorLook *l) {
    const float t = (float)l->now_ms * 0.001f, beat = 0.80f + 0.20f * sinf(t * (3.0f + 9.0f * l->hot) + (float)l->number), hit = l->hit ? 0.5f : 0.0f;
    const float r = 1.0f, g = 0.70f - 0.52f * l->hot + hit, b = 0.14f - 0.06f * l->hot + hit;
    on(skin, HEAD);
    for (int k = -1; k <= 1; k += 2) { lamp(.0535f * k, .916f, .668f, .006f, .018f, .054f, r * beat, g * beat, b * beat); lamp(.0555f * k, .917f, .676f, .006f, .009f, .020f, 1.0f, .96f - .3f * l->hot, .74f - .3f * l->hot); }
    if (l->call > 0.02f) lamp(0, .862f, .690f, .044f, .010f, .056f, 1.0f, .30f + .45f * l->call, .08f + .2f * l->call);
    glPopMatrix();
    if (l->far_m > 130.0f) return;
    on(skin, CHEST);      /* how much is left in it, along the battery */
    for (int k = 0; k < 4; k++) { const int full = l->left * 4.0f > (float)k + 0.05f; lamp(0, .7415f + .0022f * k, .222f + .030f * k, .020f, .008f, .017f, full ? .35f + .65f * l->work : .20f, full ? .85f - .35f * l->work : .05f, full ? .22f : .04f); }
    if (l->far_m < 60.0f) for (int k = -1; k <= 1; k += 2) for (int m = 0; m < 1 + l->number % 5; m++) {      /* the marks on its flank: which of them it is */
        ink_light(0.95f); ink_box(.0885f * k, .600f, .222f + .017f * m, .006f, .044f, .007f, INK_GREASE, .92f, .90f, .80f); }
    glPopMatrix();
    on(skin, TAIL3); if (((l->now_ms / 90u + (unsigned)l->number * 5u) % 11u) < 5u) lamp(0, .636f, -1.128f, .011f, .012f, .026f, 1.0f, .16f, .08f); glPopMatrix();
}
static void sparks(const float skin[][16], const RaptorLook *l) {
    static const struct { short part; float x, y, z; } AT[5] = { { CHEST, .085f, .600f, .30f }, { THIGH + 1, -.150f, .440f, .02f }, { TAIL1, .03f, .60f, -.257f }, { SHIN, .150f, .310f, .055f }, { NECK1, -.03f, .720f, .47f } };
    unsigned v = (l->now_ms / 55u) * 2654435761u + (unsigned)l->number * 977u; v ^= v >> 13; if (v % 7u > (l->dead ? 2u : l->left < 0.25f ? 3u : 1u)) return;
    const int w = (int)(v >> 8) % 5; on(skin, AT[w].part);
    for (int n = 0; n < 5; n++) { const float a = (float)((v >> (n * 5)) & 31u) * 0.2f, m = 0.015f + 0.016f * (float)((v >> (n * 3)) & 3u); lamp(AT[w].x + sinf(a) * m, AT[w].y + cosf(a) * m, AT[w].z + sinf(a * 1.7f) * m, .005f, .020f, .005f, 1.0f, .86f, .36f); }
    glPopMatrix();
}
void raptor_shell_draw(const float skin[][16], const RaptorLook *l) {
    if (!X.ready) return;
    const int all = l->far_m < 95.0f; const float near_by = 0.012f + 0.0034f * l->far_m, off = 0.030f + 0.00115f * l->far_m, want = (near_by < off ? near_by : off) / l->scale; int pen = 0; while (pen < PENS - 1 && PEN[pen] * 1.25f < want) pen++;
    ink_begin(INK_SHEET_RIG, 1.0f);
    glEnableClientState(GL_VERTEX_ARRAY);
    if (l->far_m < 300.0f) {      /* the line, then the machine over it */
        ink_hull(1, 0); glColor3f(0.03f, 0.035f, 0.04f); glDepthMask(GL_FALSE); glVertexPointer(3, GL_FLOAT, 0, X.line[pen]);
        for (int p = 0; p < PARTS; p++) { on(skin, p); glDrawArrays(GL_TRIANGLES, X.part[p].from, all ? X.part[p].all : X.part[p].big); glPopMatrix(); }
        glDepthMask(GL_TRUE); ink_hull(0, 0);
    }
    glEnableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(InkVert), X.v[0].at); glTexCoordPointer(2, GL_FLOAT, sizeof(InkVert), X.v[0].uv);
    if (l->dead) glColorPointer(4, GL_UNSIGNED_BYTE, 4, X.burnt); else if (l->hit) glColorPointer(4, GL_UNSIGNED_BYTE, 4, X.hit); else glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(InkVert), X.v[0].rgb);
    for (int p = 0; p < PARTS; p++) { if (!X.part[p].all) continue; on(skin, p); glDrawArrays(GL_TRIANGLES, X.part[p].from, all ? X.part[p].all : X.part[p].big); glPopMatrix(); }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    if (!l->dead) lights(skin, l);
    if (l->far_m < 130.0f && (l->dead ? l->now_ms - l->dead_ms < 7000u : l->left < 0.5f)) sparks(skin, l);
    ink_light(1.0f); ink_end();
}
