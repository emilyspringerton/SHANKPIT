// garm.h -- a bolted-down arm in a game: its maker's masses, motors and limits, the moves somebody wrote for it, and the policies trained to keep to them.
//
// Founder real-time, 2026-12-26: "a robot barista ... behind Half-Life Coffee at the university", "driven by GOLDENBAND like the dogs". gquad.h is the
// robot that walks; this is the one that stays. Nothing here plays an animation back: the clip and its policy only say where six servos should try to be,
// sixty-four times a second, and the arm does what those motors, what it carries and whoever hits it make of that.
//
//   <dir>/<robot>.grobot           masses, inertias, joint limits (robots/<robot>.grobot.json)
//   <dir>/<robot>_profile.txt      the servo loop it was trained with, and what it was paid for
//   <dir>/<robot>_<clip>.gband     a move (gbtool robot bake-reach), .gband.json, .events: what happens when
//   <dir>/<robot>_<clip>.gpolicy   its policy (gbtrain); taken only if robot, clip and profile are the ones it was trained on
//
// SI units, z up, in the arm's own base frame; a game converts at its border. Same inputs, same floats.
#ifndef GOLDENBAND_GARM_H
#define GOLDENBAND_GARM_H

#include "grl.h"

#define GARM_CLIPS 8
#define GARM_EVENTS 96
#define GARM_TICKS 8192
#define GARM_BLEND 40

typedef struct { int tick; char name[24]; double value; } GArmEvent;
typedef struct {
    GBClip clip;
    float loads[GARM_TICKS];
    GrlEnv env;                       // bound to it: channels, reward id; its world is not used
    GrlPolicy pol;
    int has_pol, events;
    GArmEvent event[GARM_EVENTS];
} GArmClip;
typedef struct {
    GRobot robot;
    GrlRewardProfile prof;
    GArmClip clip[GARM_CLIPS];
    int clips, pols, ready;           // ready: robot and every clip asked for are there. pols: how many of them have their policy
} GArmKit;

typedef struct {
    GrlEnv env;
    int clip, tick, done;             // done: at the clip's last tick
    double lean[GROBOT_MAX_JOINTS];   // rad added to every joint's place: where it faces, a nod. Eased by the caller
    double carry[GROBOT_MAX_JOINTS];  // what is left of the pose the last clip was in when this one began
    int carried;                      // ticks since
    double off;                       // m its hand is from where it should be
    double torque;                    // share of the maker's limit, the hardest working joint now
} GArm;

// Returns ready. name: the robot's; clips: what comes after <name>_ in the files' names. The kit is big: keep it static.
int garm_kit_load(GArmKit *k, const char *dir, const char *name, const char *const *clips, int n);
void garm_kit_free(GArmKit *k);

void garm_start(const GArmKit *k, GArm *a, int clip, int tick);   // there, at rest, where the clip has it at that tick
void garm_play(const GArmKit *k, GArm *a, int clip);              // from now on that clip; from wherever it is, over GARM_BLEND ticks
// One tick of the clip's clock. wait: it holds the pose it is at (somebody is in the way). Returns 1 when the clip has come to its end.
int garm_tick(const GArmKit *k, GArm *a, int wait);
void garm_shove(GArm *a, int joint, const double impulse[3], const double at[3]);   // N*s at a point of that joint's link
// Where the frame of each joint's link is (as in the spec), from the angles the joints really have; and its hand.
void garm_frames(const GArmKit *k, const GArm *a, double pos[][3], double rot[][4]);
void garm_hand(const GArmKit *k, const GArm *a, double pos[3], double rot[4]);

#endif // GOLDENBAND_GARM_H
