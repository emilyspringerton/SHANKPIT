// gbiped.h — GOLDEN BAND's two-legged robots with a tail: gquad.h's scheme on another body.
//
// Founder real-time, 2026-12-26: "you know how we used Golden Band to animate the robot dogs? ... I want to do the same
// treatment, but for the velociraptors." The founder's own model says where the joints are and what the parts weigh, her
// clips how it goes, and a real two-legged robot's motors how strong it is (robots/raptor.rig.json, gbtool robot import-rig).
// Nothing here plays an animation back: servo target = clip + reach * policy, fifty times a second, and the rest is physics.
//
//   robot   .grobot v2   seventeen links, sixteen joints: roll yaw hip knee ankle toe of each leg, two at each half of the tail
//   clips   .gband       a cycle of each gait and two poses of a jump, with foot contacts, hip height and lean beside the angles
//   nets    .gpolicy v2  trained by tools/gbraptor on exactly this file's gbiped_eyes/gbiped_act
//
// Physics (any tree of joints), servo law, network and gait rules are PARENA (stdlib/goldenband), generated into gquad_rules.c.
// No heap apart from gb_init's clips. SI units, z up. The same inputs give the same floats.
#ifndef GOLDENBAND_GBIPED_H
#define GOLDENBAND_GBIPED_H

#include <stdint.h>
#include "gband.h"
#include "gpol.h"
#include "grobot.h"

#define GBIPED_EYES 80
#define GBIPED_JOINTS 16
#define GBIPED_ANSWERS 14   // the tail's end has springs and no will
#define GBIPED_LINKS 17
#define GBIPED_MODEL 1344
#define GBIPED_STATE 208
#define GBIPED_WORK 3088

enum { GBIPED_CLIP_STAND, GBIPED_CLIP_WALK, GBIPED_CLIP_RUN, GBIPED_CLIP_SPRINT, GBIPED_CLIP_SNEAK, GBIPED_CLIP_TUCK, GBIPED_CLIP_REACH, GBIPED_CLIPS };
// GO follows a wanted speed, through the air too; RISE gets it on its feet; LIMP has its motors off.
typedef enum { GBIPED_GO, GBIPED_RISE, GBIPED_LIMP, GBIPED_NETS = GBIPED_LIMP } GBipedSkill;

// The world as a robot meets it: height and unit normal of the ground at (x, y).
typedef void (*GBipedGround)(void *ctx, double x, double y, double *z, double n[3]);

typedef struct {
    GRobot robot;
    float model[GBIPED_MODEL], limp[GBIPED_MODEL]; // the rules' MODEL buffer; limp: motors off, muscles slack
    double home[GBIPED_JOINTS];
    double stand_height;                           // m, hips over the ground in the standing clip
    GBClip clip[GBIPED_CLIPS];
    double mid[GBIPED_CLIPS][2], duty[GBIPED_CLIPS]; // the middle of each foot's stance in a cycle, and how much of it that is
    GPolNet net[GBIPED_NETS];
    int has_net[GBIPED_NETS];
    int ready;                                     // robot, clips and both nets are there
} GBipedKit;

typedef struct {
    float s[GBIPED_STATE], w[GBIPED_WORK];         // the rules' STATE and WORK buffers
    float last[GBIPED_ANSWERS];                    // the policy's last answer
    float ref[GBIPED_JOINTS];                      // where the clip wants the joints now
    double ref_height, ref_lean;                   // and the hips over the ground, and how far forward the trunk leans
    unsigned char ref_down[2];                     // and which feet are on the ground
    double want[3], eased[3];                      // m/s ahead, m/s to the left, rad/s: what it is told; and as it is given to the policy
    int low;                                       // told to keep low: it sneaks
    double cycle;                                  // of the gait, 0..1
    int gait, was_gait, fade;
    GBipedSkill skill;
    int t;                                         // ticks in this skill
    int upright;                                   // ticks upright in a row while rising
    int air;                                       // ticks since it left the ground for a jump or off an edge, 0: it goes on its feet
    double land_in;                                // s, until its feet are down again
    double up, height;                             // trunk's up against the ground's, m over the ground
    double ground_n[3];
    int down[2];                                   // this foot touches
    int step[2];                                   // it came down this tick
} GBiped;

// Loads <dir>/raptor.grobot, raptor_{stand,walk,run,sprint,sneak,tuck,reach}.gband and raptor_{go,rise}.gpolicy. Returns 1 when
// all are there; without the nets (a trainer's start) 0, but the kit can be used with gbiped_act.
int gbiped_kit_load(GBipedKit *k, const char *dir);
void gbiped_kit_free(GBipedKit *k);
// strength scales the torque curves, grip the friction, mass the trunk
void gbiped_kit_vary(const GBipedKit *k, float model[GBIPED_MODEL], double strength, double grip, double mass);
void gbiped_leg_left(const GBipedKit *k, float model[GBIPED_MODEL], int leg, double left); // a hurt leg: this much of its torque

void gbiped_place(const GBipedKit *k, GBiped *q, double x, double y, double z, double yaw); // standing, feet on z
void gbiped_want(GBiped *q, double ahead, double left, double turn);
void gbiped_launch(GBiped *q, const double v[3]); // off the ground with this speed, m/s, world axes
double gbiped_speed(const GBiped *q);             // m/s ahead
double gbiped_yaw(const GBiped *q);
void gbiped_limp(GBiped *q);
void gbiped_rise(GBiped *q);
void gbiped_shove(GBiped *q, const double impulse[3], const double at[3]); // N*s at a point, world
void gbiped_shift(GBiped *q, double dx, double dy, double dz);             // the world moved, or a wall was met

void gbiped_eyes(const GBipedKit *k, const GBiped *q, float eyes[GBIPED_EYES]);
// One step of the policy's clock (1/50 s): answer is what the net said. model: NULL for the kit's own.
void gbiped_act(const GBipedKit *k, const float *model, GBiped *q, const float answer[GBIPED_ANSWERS], GBipedGround ground, void *ctx);
// eyes -> net -> act, and what to do when it has fallen or got up. model: NULL for the kit's own.
void gbiped_tick(const GBipedKit *k, const float *model, GBiped *q, GBipedGround ground, void *ctx);

// Just the pose in q->s (place, turn, joints): works out where its links are, for gbiped_link. Nothing moves.
void gbiped_look(const GBipedKit *k, GBiped *q);
// Link l (0 trunk, 1.. the child of joint l-1): its origin and its axes as columns.
void gbiped_link(const GBiped *q, int l, double pos[3], double axes[9]);

#endif // GOLDENBAND_GBIPED_H
