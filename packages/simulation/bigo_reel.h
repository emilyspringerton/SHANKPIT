/* bigo_reel.h -- what a run on tape is like to look through (bigo_tape.h).
 *
 * Founder 2026-12-25: "give some controls on the playback screen like it's a youtube video". A tape is read forwards only, so a second
 * reader runs ahead of the one that plays: it puts the whole state by every few seconds (to go back is to take one of those and read
 * on), and notes what is on the way: levels, bosses, how many died in each second, where the city was built, every shot at a wall.
 * The numbers are PARENA run_player_rules.prn. One at a time, like the tape that plays. */
#ifndef SHANKPIT_BIGO_REEL_H
#define SHANKPIT_BIGO_REEL_H
#include "bigo_tape.h"

enum { BIGO_MARK_LEVEL = 1, BIGO_MARK_RIG, BIGO_MARK_RIG_DOWN, BIGO_MARK_DUCK, BIGO_MARK_DUCK_DOWN, BIGO_MARK_SWORD, BIGO_MARK_END };
typedef struct { int ms, kind, arg; } BigoMark;                 /* arg: the level, or the sword */
#define BIGO_MARKS_MAX 96
typedef struct {
    int len;                                                    /* how long it is, ms: 0 until all of a tape that was cut short has been read */
    int read_ms, done;                                          /* it has been read up to here; all of it */
    BigoMark mark[BIGO_MARKS_MAX]; int marks;
    unsigned short *kills; int secs, cap;                       /* in each second */
    int most;                                                   /* rp-heat-bars of them: the busiest */
} BigoReel;

int  bigo_reel_open(const char *path, int len_ms);              /* len_ms: what the shelf says, -1 not known */
void bigo_reel_close(void);
int  bigo_reel_step(void);                                      /* reads a second or so more. 1 = there is more to read */
const BigoReel *bigo_reel(void);
int  bigo_reel_heat(int bar);                                   /* 0..1000, of rp-heat-bars along the whole */
int  bigo_reel_mark_at(int ms);                                 /* the mark this moment comes after, -1 none */
/* The tape that plays goes there. c: what has been taken by then is taken. (x, z): around where the city stood. Reads ahead first if it
 * has to. 1 = there: build the city, then bigo_reel_harm */
int  bigo_reel_goto(int at_ms, BigoCity *c, float *x, float *z);
int  bigo_reel_harm(int at_ms, float x, float z, const BigoTapeStage *stage);   /* the shots and blasts by then, round there, the oldest first; how many */

#endif
