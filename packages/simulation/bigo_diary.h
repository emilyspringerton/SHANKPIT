/* bigo_diary.h -- what there is to tell of a run, or of a day of STORY, for whoever looks at it as it goes by.
 *
 * Founder 2026-12-26: "we need to add story mode replays runs with nice affordances very thoughtful very demure". Two look: the recorder
 * (bigo_tape.c), so that a tape's last line says how the day was, and the reader that runs ahead of a tape being watched (bigo_reel.c),
 * for the marks on its bar. It only compares one look with the last. What a day is called, and which mark is the better one of two, is
 * PARENA run_player_rules.prn. */
#ifndef SHANKPIT_BIGO_DIARY_H
#define SHANKPIT_BIGO_DIARY_H
#include "bigo_run.h"

enum { BIGO_MARK_LEVEL = 1, BIGO_MARK_RIG, BIGO_MARK_RIG_DOWN, BIGO_MARK_DUCK, BIGO_MARK_DUCK_DOWN, BIGO_MARK_SWORD, BIGO_MARK_END,
       BIGO_MARK_STARS, BIGO_MARK_LOST, BIGO_MARK_FARE, BIGO_MARK_BOUGHT, BIGO_MARK_JOB, BIGO_MARK_JOB_END, BIGO_MARK_GUNN, BIGO_MARK_DUG, BIGO_MARK_ISLE, BIGO_MARK_MIDNIGHT, BIGO_MARK_BED };
/* arg: the level; the sword; 1 = The Men did it (END); how many wrenches; dollars (FARE); BIGO_GOOD_*, -1 not known; the job; the job * 8 +
 * BIGO_JOB_*; BIGO_GUNN_*; the island's kind; the day that begins */
typedef struct { int ms, kind, arg; } BigoMark;

typedef struct {
    int seen, story;
    int kills, level, rig, scrap, duck, beaten, sword, dead;
    int stars, fares, money, owns, job_on, stage, dug, isle, day, hp; unsigned end_ms;
    /* the day in figures */
    int earned, most, paid, done, down, digs, isles, bought, died;      /* dollars that came in; the most wrenches; fares; 1 + the job that was done; 1 THE DUCK, 2 BIG RIG; chests; 1 + the island; 1 + what was bought; times */
} BigoDiary;

#define BIGO_DIARY_NEWS 8
/* what is new since the last look: how many, into out (max may be 0) */
int bigo_diary_look(BigoDiary *d, const BigoRun *r, BigoMark *out, int max);
/* how much there is to see in STORY right now, 0 (nothing at all) .. 1000. hero: you. was: the look before this one's, hp included (call it before bigo_diary_look) */
int bigo_diary_busy(const BigoDiary *was, const BigoRun *r, const PlayerState *hero);
#endif
