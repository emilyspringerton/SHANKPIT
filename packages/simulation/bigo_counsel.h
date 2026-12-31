/* bigo_counsel.h -- STORY's last mission, BLACK DUCK (number 1; PARENA job-order says which comes when): GUNN, of PLANK LEGAL, and what he wants.
 *
 * Founder 2026-12-25: "one of the lawyer pirates recruits you ... figure out who is the one that is always shooting at the zombies and
 * sometimes the crew ... have him take you to eat noodle shop you should have to drive him there and he tells you that he needs you to
 * bring him black duck eggshells. He rewards you with a rocket launcher ... somewhat mysterious like the ffxi quests".
 *
 * WHO. The guard at the front door, office_cast 1: three days of the office watched, and four shots in five are his, and every one of those
 * that goes by a colleague (`make test-bigo-counsel`). He is the same man all along: out of the office (bigo_office.c) and into this file
 * when he goes with you, back again when you have left him.
 *
 * HOW HE SHOOTS IS NOT A BUG. Founder, the same day: "YOU MUST NOT FIX THE PART WHERE HE LOOKS LIKE HE IS RANDOMLY FIRING AT HIS CREW OR AT
 * THE PLAYER ITS META NEXT LEVEL". bigo_office_fires is what it always was, he takes it with him wherever he goes, and nobody looks who
 * is in the way.
 *
 * WHAT IT TAKES, for whoever works on this; the player is not told, and is not to be:
 *   he waits in the lobby, day and night -> he is at the kerb -> your car -> the noodle shop three streets north -> "BLACK DUCK EGGSHELL"
 *   -> THE DUCK (a full horde brings him, and until you have a shell he can come again); two in seven of his eggs are black -> break a black one
 *   with the HAMMER, and the next black one with the KATANA (PARENA shell-rite) -> the door with ARCHIVIST on it -> "NO. YOU HAVE TO FIGURE IT
 *   OUT." -> sleep in your own bed. In the morning the shell is gone, the launcher is under 0, and there is a letter on your phone. */
#ifndef SHANKPIT_BIGO_COUNSEL_H
#define SHANKPIT_BIGO_COUNSEL_H

#include "bigo_office.h"
#include "../world/bigo_lots.h"

#define BIGO_COUNSEL_JOB 1             /* job_name's number for it */
#define BIGO_COUNSEL 1                 /* which of the office he is (office_cast) */
#define BIGO_COUNSEL_WAY (OFFICE_NODES + 8)
/* = job-goal's numbers. Saved: from WANTS on; before that he is at the office and you have not spoken */
enum { BIGO_GUNN_WAITS = 0, BIGO_GUNN_OUT, BIGO_GUNN_KERB, BIGO_GUNN_BOARDS, BIGO_GUNN_RIDES, BIGO_GUNN_IN, BIGO_GUNN_EATS, BIGO_GUNN_WANTS, BIGO_GUNN_SHELL, BIGO_GUNN_NO, BIGO_GUNN_STAGES };
typedef struct {
    int open;                          /* the mission is on: its day has come */
    int stage; unsigned stage_ms, last_ms;
    int placed;                        /* 1 there is an office and a noodle shop in this city, -1 there is not */
    int bx, bz; BigoOffice at;         /* the office */
    BigoShop shop;                     /* the noodle shop: the nearest one you can walk into */
    float door[3], pick[3], ring[3];   /* the office's door; where he waits at the kerb; where a car has to stop for him */
    float drop[3], seat[3];            /* the same before the shop; the stool he takes */
    BigoFolk him; int shown;           /* he is out here, in him.wx.. */
    float way[BIGO_COUNSEL_WAY][2]; int n, w;
    int car; int half;                 /* the car he is in; the talk on the way is done */
    unsigned shot_ms;
    int rite;                          /* shell-rite: what the last black egg left behind */
    int broken;                        /* black ones, since he asked */
    unsigned shell_ms, paid_ms; int had;      /* when you got it; when it was done, and whether you had a launcher already */
} BigoCounsel;
#endif
