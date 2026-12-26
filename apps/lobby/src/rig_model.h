/* rig_model.h -- a rigged GOLDENBAND model, posed on the CPU and drawn with gl* calls: a skeleton (.gskel), a skin (.gmesh) in a few plain colours
 * (.gmat, linear), and as many clips (.gband) as whoever loads it names. The raptors, the enemy scientists and the tigersharks are drawn with it.
 *
 * A POSE is asked of a clip by how far into it, in degrees of 360; poses run into each other (rig_mix), a part of the body can do something else than
 * the rest (rig_over), a bone can turn further than its clip says (rig_turn) or swing wider (rig_wider). THE PEN LINE round it is the same skin once
 * more, a little fatter, behind. It knows nothing about who is drawn, or why. */
#ifndef SHANKPIT_RIG_MODEL_H
#define SHANKPIT_RIG_MODEL_H
#include "../../../packages/goldenband/gband.h"
#include "../../../packages/goldenband/gmesh.h"
#include "../../../packages/goldenband/gskel.h"

#define RIG_VERTS_MAX 1800
#define RIG_BONES_MAX 32
#define RIG_INKS_MAX 16
#define RIG_CLIPS_MAX 20
typedef struct { GBClip c; short at[256]; } RigClip;        /* at: which of a pose's numbers a channel is: bone * 7 + 0..3 the turn, 4..6 the place */
typedef struct {
    int tried, ready, clips, inks;
    GSkel skel; GMesh skin, line; RigClip clip[RIG_CLIPS_MAX];
    float ink[RIG_INKS_MAX][3]; char ink_name[RIG_INKS_MAX][16];      /* as a screen has them, 0..1 */
    unsigned char of[RIG_VERTS_MAX];                        /* which ink a corner has */
} RigModel;
typedef struct { float q[RIG_BONES_MAX * 4], t[RIG_BONES_MAX * 3]; } RigPose;
typedef struct {
    float yaw, lies;                        /* degrees it is turned by, and tipped forward by, for the light */
    float hurt, dim;                        /* how far to white; how bright, 1 = as it is */
    int glow;                               /* an ink that needs no light, -1 none */
    const float *paint[RIG_INKS_MAX];       /* another colour for an ink, NULL = its own */
    float line[3], line_m;                  /* the pen: its colour, and how thick in the model's metres; 0 = none */
} RigInk;

/* base: "assets/goldenband/raptor/raptor"; name[]: the clips, `<base>_<name>.gband`. Once: afterwards it only says whether it is there */
int  rig_load(RigModel *m, const char *base, const char *const *name, int names);
int  rig_bone(const RigModel *m, const char *name);
int  rig_ink(const RigModel *m, const char *name);
void rig_sample(const RigModel *m, int clip, float deg, RigPose *out);
void rig_mix(const RigModel *m, RigPose *a, const RigPose *b, float k);                  /* a, k of the way to b */
void rig_over(const RigModel *m, RigPose *a, const RigPose *b, int bone, float k);       /* the same, from `bone` outwards only */
void rig_turn(RigPose *p, int bone, float yaw, float pitch);                            /* further, after what the clip does: yaw to its left, pitch up */
void rig_tilt(RigPose *p, int bone, float deg);                                          /* over to its left */
void rig_wider(RigPose *p, int bone, float k);                                          /* the same swing, k times as far */
void rig_ink_plain(RigInk *k);
/* at the origin, feet on y = 0, facing +z, in metres: the caller has moved, turned and scaled. State: rig_begin .. rig_end round any number of them */
void rig_begin(void);
void rig_draw(const RigModel *m, const RigPose *p, const RigInk *k);
void rig_end(void);
#endif
