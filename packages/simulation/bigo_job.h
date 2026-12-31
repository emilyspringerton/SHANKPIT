/* bigo_job.h -- STORY's missions (bigo_story.h): somebody waits, gives you something, and wants it at a door, unopened.
 *
 * What there is, who says what and what it pays is PARENA stdlib/shankpit/story_jobs.prn; the first is the founder's opening scene
 * (BIG_O/docs/OPENING_SCENE.md). She stands by your house until you talk to her and is gone when you look away. Part of the way there
 * somebody tells The Men; the door does not open with one of them close behind you and looking. You can look inside the case: then there is no pay, and
 * They all come. Dying, or looking, only means that she is back another morning. */
#ifndef SHANKPIT_BIGO_JOB_H
#define SHANKPIT_BIGO_JOB_H

#include "../world/bigo_lots.h"

enum { BIGO_JOB_PAID = 1, BIGO_JOB_CHECKED, BIGO_JOB_TAKEN, BIGO_JOB_SLEPT /* the second one's */ };                    /* how the last one ended */
typedef struct {
    int next, day;                             /* the one that waits, and not before this day; job_count() = there is none */
    unsigned done;                             /* those that are, a bit each; what comes next is the first of PARENA's job-order that is not */
    int on;                                    /* you have the case */
    int state;                                 /* job-goal's: 0 she waits, 1 bring it, 2 They are after you, 3 you are at the door; -1 nothing to do */
    int sprung; unsigned since_ms;             /* They have been told; when you got it */
    int say, say_n; unsigned say_ms, say_for;  /* the line on the screen (job-say) and how many more, since when and for how long; say_n 0 = nobody speaks */
    unsigned ask_ms, flash_ms, open_ms, end_ms;/* you asked to look inside; you did; the door opened; it ended */
    int end, end_job, end_pay;                 /* BIGO_JOB_*, of which, for how much */
    int who; float who_x, who_y, who_z, who_yaw;   /* she is there, and where */
    BigoFrame door; float door_u, door_v;      /* the door, in the back wall of a row of shops: its frame, with the yard's floor as its height */
    float door_x, door_y, door_z;              /* in front of it */
    float way_x, way_z; int way_side;          /* where to go for it now: the side of the block its yard is open on, and the door once you can see that */
    int placed; unsigned quiet_ms, way_ms;
} BigoJob;

/* the back door nearest to home that has ARCHIVIST on it; 0 if this city has no rows of shops near */
int bigo_job_door(const BigoCity *c, BigoFrame *f, float *u, float *v);
#endif
