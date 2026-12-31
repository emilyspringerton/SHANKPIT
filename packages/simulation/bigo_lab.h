/* bigo_lab.h -- THE LAB: four floors under the vault of NEWELL UNIVERSITY (B2 to B5), and STORY's third mission, BELOW THE VAULT (bigo_job.h has the first).
 *
 * Founder 2026-12-30: "can we add a high security lab mission? maybe make one of the university areas (the lab) high security and you have to sneak in",
 * "make a whole lab facility underground", "there should be multiple underground floors".
 *   THE FLOORS   are plans like any of the campus' (world/bigo_campus.h), storeys -2 to -5; the stair down is always at the far end. They are there in every
 *                city, in ARCADE as in STORY, whether somebody has sent you or not.
 *   THE DOORS    five of them are shut. They open for whoever has the pass, and for whoever works there: go in behind him, or wait until he comes out.
 *   THE PASSES   1 lies on a bench in LABORATORIES (the third floor), 2 in the office on B3, 3 in the control room on B4.
 *   THE EYE      fills while a guard or a camera has you before it: at once in your own coat, hardly at all in a smock or overalls (bigo_clothes.h) on the
 *                upper two, slowly further down. Full, and they shoot; in STORY The Men hear of it too. Behind something tall nobody sees you, behind
 *                something low if you crouch, and nobody hears a blade from behind.
 *   THE BOX      is in the QUIET ROOM. Hana wants it, at the door with ARCHIVIST on it. They look in after a while.
 * What is where, how fast, how far: PARENA stdlib/shankpit/lab_rules.prn; the mission's words: story_jobs.prn. */
#ifndef SHANKPIT_BIGO_LAB_H
#define SHANKPIT_BIGO_LAB_H
#include "../common/protocol.h"
#include "../world/bigo_city.h"

#define BIGO_LAB_JOB 2                 /* job_name's number for it */
#define LAB_CAMERAS_MAX 16
struct BigoRun;
/* = job-goal's from 4 on: what it is about before you have the box outside */
enum { BIGO_LAB_PASS = 4, BIGO_LAB_DOWN, BIGO_LAB_B3, BIGO_LAB_B4, BIGO_LAB_BOX, BIGO_LAB_OUT };
typedef struct {
    int depth;                         /* the storey of THE HELIX you are on if it is under the vault, -2 .. -5; else 0 */
    float y;                           /* how high you are over the campus' ground */
    unsigned passes;                   /* bit 0: pass 1 .. */
    int at;                            /* what you could pick up: 1 .. 3 a pass, 4 the box */
    int shut, shut_was; unsigned shut_ms;      /* 1 + the door you stand before and have no pass for */
    float eye; unsigned looked_ms;     /* how full it is, lab-full = they know; when anybody last had you in view */
    int by; float by_x, by_y, by_z;    /* who has you in view now: 0 nobody 1 a guard 2 a camera; where from */
    float cam[LAB_CAMERAS_MAX]; int cam_on[LAB_CAMERAS_MAX];      /* which way each points, the campus' own degrees; it has you */
    unsigned box_ms; int missed;       /* when you took it; they have looked in since */
    int been;                          /* you have been down there since you were asked */
    int raised, quiet;                 /* for the record: alarms, guards nobody heard go down */
} BigoLab;

void bigo_lab_tick(struct BigoRun *r, ServerState *s, const BigoCity *c, unsigned now_ms, float dt);      /* by bigo_campus_life_tick, after its people */
int  bigo_lab_use(struct BigoRun *r, ServerState *s, unsigned now_ms);         /* E: 1 you have it, 0 there is nothing of the lab's here */
int  bigo_lab_box_there(const struct BigoRun *r);
int  bigo_lab_goal(const struct BigoRun *r);                                  /* BIGO_LAB_*: what there is to do, once Hana has asked */
int  bigo_lab_where(const struct BigoRun *r, const BigoCity *c, float *x, float *y, float *z);      /* and where that is; 0 there is nowhere */
void bigo_lab_spot(int n, float *u, float *v, float *y);                      /* 1 .. 3 the passes, 4 the box: on the campus, from its ground */
int  bigo_lab_blade(struct BigoRun *r, const ServerState *s, int folk);       /* you strike that one: 1 nobody hears it */
void bigo_lab_lost(struct BigoRun *r);                                        /* you have not got the box any more: it is back in its place */
#endif
