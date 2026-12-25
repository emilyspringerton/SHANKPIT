// gquad.h — GOLDEN BAND's four-legged robots: a datasheet robot that is not bolted down, driven by
// servo targets that are `clip + reach * policy`, fifty times a second.
//
// Founder real-time, 2026-12-25: "add robot dogs; use GOLDENBAND; use real servo data use RL powered
// animations". HQ-SPEC-SIM-100 §1: "the animator's clip is the spec; physics is the implementation;
// the policy is the compiled artifact." Nothing here plays an animation back: the clip and the
// policy only say where each servo should try to go, and what the robot does is what twelve motors
// with their maker's torque-speed curves, gravity and the ground make of that.
//
//   robot   .grobot v2   masses, inertias, joint frames, servo curves (robots/b2.grobot.json)
//   clips   .gband       authored gaits, one cycle each, and a leap (scripts/dog_assets.sh)
//   nets    .gpolicy v2  trained by tools/gbdog on exactly this file's gquad_eyes/gquad_act
//
// The physics, the servo law, the network and the gait rules are PARENA (stdlib/goldenband), generated
// into gquad_rules.c. This file only loads, wires and keeps books. No heap apart from gb_init's clips.
// Units are SI and z is up; a game converts at its own border. The same inputs give the same floats.
#ifndef GOLDENBAND_GQUAD_H
#define GOLDENBAND_GQUAD_H

#include <stdint.h>
#include "gband.h"
#include "gpol.h"
#include "grobot.h"

#define GQUAD_EYES 64
#define GQUAD_JOINTS 12
#define GQUAD_LINKS 13

enum { GQUAD_CLIP_STAND, GQUAD_CLIP_WALK, GQUAD_CLIP_TROT, GQUAD_CLIP_RUN, GQUAD_CLIP_LEAP, GQUAD_CLIP_STEP, GQUAD_CLIPS };
// What it is busy with. GO follows a wanted speed, LEAP and RISE run their own nets, LIMP has its motors off.
typedef enum { GQUAD_GO, GQUAD_LEAP, GQUAD_RISE, GQUAD_LIMP, GQUAD_NETS = GQUAD_LIMP } GQuadSkill;

// The world as a robot meets it: height and unit normal of the ground at (x, y).
typedef void (*GQuadGround)(void *ctx, double x, double y, double *z, double n[3]);

typedef struct {
    GRobot robot;
    float model[704], limp[704];                 // the rules' MODEL buffer; limp: motors off, gears dragging
    double home[GQUAD_JOINTS];
    double stand_height;                         // m, trunk over the ground in the standing clip
    GBClip clip[GQUAD_CLIPS];
    unsigned char down[GQUAD_CLIPS][256][4];     // which feet a clip has on the ground at a tick
    GPolNet net[GQUAD_NETS];
    int has_net[GQUAD_NETS];
    int ready;                                   // robot, clips and all three nets are there
} GQuadKit;

typedef struct {
    float s[128], w[1088];                       // the rules' STATE and WORK buffers
    float last[GQUAD_JOINTS];                    // the policy's last answer
    float ref[GQUAD_JOINTS];                     // where the clip wants the joints now
    unsigned char ref_down[4];
    double want[3];                              // m/s ahead, m/s to the left, rad/s: what it is told
    double eased[3];                             // the same as it is given to the policy
    double cycle;                                // of the gait, 0..1
    int gait, was_gait, fade;                    // fade: ticks left of the change between two gaits
    GQuadSkill skill;
    int t;                                       // ticks in this skill
    int upright;                                 // ticks upright in a row while rising
    double leap, leap_speed;                     // m to go; m/s ahead when it began
    double up, height;                           // trunk's up against the ground's, m over the ground
    double ground_n[3];
    double load[4];                              // N on each foot
    int step[4];                                 // this foot came down this tick
} GQuad;

// Loads <dir>/dog.grobot, dog_{stand,walk,trot,run,leap,step}.gband and dog_{go,leap,rise}.gpolicy. Returns 1 when all are
// there. Without the nets (a trainer's start) it returns 0 but the kit can be used with gquad_act.
int gquad_kit_load(GQuadKit *k, const char *dir);
void gquad_kit_free(GQuadKit *k);
// The servo law and the ground can be varied for training: strength scales the torque curves, grip the friction, mass the trunk.
void gquad_kit_vary(const GQuadKit *k, float model[704], double strength, double grip, double mass);
// A leg that has been hurt: `left` (0..1) of its servos' torque, in a model of this robot's own (start from gquad_kit_vary).
void gquad_leg_left(const GQuadKit *k, float model[704], int leg, double left);

void gquad_place(const GQuadKit *k, GQuad *q, double x, double y, double z, double yaw); // standing, feet on z
void gquad_want(GQuad *q, double ahead, double left, double turn);
int gquad_leap(GQuad *q, double metres);          // only when it goes on its feet; as far as its speed allows (gbg_leap_least..most)
double gquad_speed(const GQuad *q);               // m/s ahead
void gquad_limp(GQuad *q);
void gquad_rise(GQuad *q);
void gquad_shove(const GQuadKit *k, GQuad *q, const double impulse[3], const double at[3]); // N*s at a point, world
void gquad_shift(GQuad *q, double dx, double dy, double dz);                                // the world moved, or a wall was met

void gquad_eyes(const GQuadKit *k, const GQuad *q, float eyes[GQUAD_EYES]);
// One step of the policy's clock (1/50 s): answer is what the net said. model: NULL for the kit's own.
void gquad_act(const GQuadKit *k, const float *model, GQuad *q, const float answer[GQUAD_JOINTS], GQuadGround ground, void *ctx);
// eyes -> net -> act, and what to do when it has fallen, landed or got up. model: NULL for the kit's own.
void gquad_tick(const GQuadKit *k, const float *model, GQuad *q, GQuadGround ground, void *ctx);

// Just the pose in q->s (place, turn, joints): works out where its links are, for gquad_link. Nothing moves.
void gquad_look(const GQuadKit *k, GQuad *q);
// Where link l (0 trunk, 1..12 hip/thigh/calf of FL FR RL RR) is: its origin and its axes as columns.
void gquad_link(const GQuad *q, int l, double pos[3], double axes[9]);
double gquad_yaw(const GQuad *q);
// PARENA quad_gait.prn: policy steps a second; how far a leap can go from this speed, m; how long one takes, steps
int gbg_ticks(void);
double gbg_leap_least(double speed);
double gbg_leap_most(double speed);
int gbg_leap_ticks(void);

#endif // GOLDENBAND_GQUAD_H
