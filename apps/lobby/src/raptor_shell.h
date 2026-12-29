/* raptor_shell.h -- what a raptor is made of, on the outside: the machine that hangs on the founder's skeleton (bigo_raptor_draw.c poses it).
 *
 * Founder 2026-12-28: "we need to reskin the model so it looks like a robot raptor because it moves like a robot because it was trained to be one". */
#ifndef SHANKPIT_RAPTOR_SHELL_H
#define SHANKPIT_RAPTOR_SHELL_H
#include "../../../packages/goldenband/gskel.h"

typedef struct {
    int dead, hit;                 /* scorched, its lights out; hit: this moment */
    float left;                    /* of its health, 0..1: what is loose has gone, and there are sparks */
    float hot;                     /* 0 about its own business, 1 at you: its eyes */
    float call;                    /* 0..1: it cries, and the thing in its throat glows */
    float work;                    /* 0..1: how hard its motors work */
    int number;                    /* the marks on its flank */
    unsigned now_ms, dead_ms;
    float far_m;                   /* to the eye, for the thickness of the pen and what is worth drawing */
    float scale;                   /* units to its metre */
} RaptorLook;

int  raptor_shell_ready(const GSkel *k);      /* once: the plates are cut. 0: these are not its bones */
/* skin: a matrix for each bone, from where it was modelled to where it is (gpose_compute_skin_matrices). In the model's metres, z ahead, y up */
void raptor_shell_draw(const float skin[][16], const RaptorLook *l);
int  raptor_shell_corners(void);              /* how many corners all of it has (tests) */
#endif
