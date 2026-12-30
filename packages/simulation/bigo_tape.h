/* bigo_tape.h -- a BIG_O run on tape (run_tape.h): what is written of the world, and how it is put back.
 *
 * RECORDING is a listener: it reads ServerState, BigoRun and witness_ai's crowd after each tick and changes nothing, so a run
 * plays the same with it or without. The client records every run (var/runs/, `bigo_tape_start`); bigo_sim does with TAPE=dir.
 * PLAYING writes the same structs back, so the ordinary renderer and HUD draw it: the host stops the simulation, calls
 * bigo_tape_play once a frame, and does what the events say (the city was built around here, this wall was hit).
 *
 * For the learner: table `hero` is every tick -- what was seen of yourself, and what your hands did: in_fwd, in_strafe, cam_yaw,
 * cam_pitch, buttons (PARENA tape-buttons), current_weapon, `take` 1..3 for the card taken, `ult`. `body`, `car`, `shot` and the
 * rest are the world, every tape-world-ms. `run` has score, kills, xp, flow, the cards on offer. scripts/run_tape.py reads it. */
#ifndef SHANKPIT_BIGO_TAPE_H
#define SHANKPIT_BIGO_TAPE_H

#include "bigo_run.h"
#include "run_tape.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BIGO_TAPE_DIR "var/runs"
#define BIGO_TAPE_PICTURE ".ppm"      /* beside a tape, by the same name: what it looked like (run_shelf.h) */
#define BIGO_TAPE_KEEP    ".keep"     /* it is there: this one never goes to make room */
#define BIGO_TAPE_NOTE    ".now"      /* while it rolls: what its last line would say. It stays only where nobody got to write one */

/* what only the host knows about the player */
typedef struct {
    float cam_yaw, cam_pitch;          /* where they look (degrees) */
    float zoom;                        /* the third-person arm, units; 0 = through their eyes */
    int buttons;                       /* tape_buttons */
    int take, ult;                     /* since the last tick: the card taken (1..3), the Ultimate fired (its tier) */
    int paused;                        /* the pause menu was up */
    int scent_ms;                      /* until they can throw scent again */
    int clothes;                       /* what THE BIG O has on (the phone's WARDROBE) */
} BigoTapeHands;

/* ---- recording: one at a time ---- */
enum { BIGO_TAPE_DIED = 1, BIGO_TAPE_LEFT, BIGO_TAPE_DISK, BIGO_TAPE_SLEPT /* STORY: in your own bed */ };      /* why it ended */
int  bigo_tape_start(const char *dir, unsigned seed, int kind, const char *who, unsigned now_ms);   /* the city: its seed and its kind. who: "player", "bot". 1 if it rolls */
/* A day of STORY: from when you wake until you sleep, die or leave. day and minute: which, and the hour it begins; (x, z): where the city is
 * built as it does. The tape is an ordinary one with those in its head, and a table `story` */
int  bigo_tape_start_day(const char *dir, unsigned seed, int kind, const char *who, int day, int minute, float x, float z, unsigned now_ms);
int  bigo_tape_rolling(void);
void bigo_tape_tick(unsigned now_ms);                                              /* before the tick: what happens now is in it */
void bigo_tape_world(const ServerState *s, const BigoRun *r, const BigoCity *c, const BigoTapeHands *h);   /* after it */
const char *bigo_tape_last(void);                                                  /* the last one that was kept, NULL: the run since then was not, or is still going */
const char *bigo_tape_path(void);                                                  /* the one it is writing, NULL */
const char *bigo_tape_stop(const BigoRun *r, int why);                             /* its file; NULL = nothing worth keeping */
/* what happened, from the hooks that hear it */
void bigo_tape_built(float x, float z, int stream);                                /* the city was built around here */
void bigo_tape_hit(float ox, float oy, float oz, float dx, float dy, float dz, int weapon);
void bigo_tape_blast(float x, float y, float z, float radius, int damage, int weapon, int quiet);
void bigo_tape_boom(float x, float y, float z, float radius, int weapon);          /* a fireball */

/* ---- playing: one at a time ---- */
typedef struct {
    void (*built)(float x, float z, int stream);
    void (*hit)(float ox, float oy, float oz, float dx, float dy, float dz, int weapon);
    void (*blast)(float x, float y, float z, float radius, int damage, int weapon, int quiet);
    void (*boom)(float x, float y, float z, float radius, int weapon);
} BigoTapeStage;
int  bigo_tape_open(const char *path, unsigned *seed);
int  bigo_tape_kind(void);                                      /* which kind of city the one that is open was played in, for bigo_city_init_kind */
unsigned bigo_tape_sea_ms(int at_ms);                           /* the waves' clock at_ms into it */
int  bigo_tape_day(float *x, float *z);                         /* the day of STORY that is open, and around where its city is built first; 0: a run of ARCADE */
/* the world as it was at_ms into the tape, on a clock that says now_ms. Only forward. 1 = still going, 0 = that was the end */
int  bigo_tape_play(int at_ms, unsigned now_ms, ServerState *s, BigoRun *r, BigoCity *c, BigoTapeHands *h, const BigoTapeStage *stage);
void bigo_tape_close(void);
int  bigo_tape_goto(int at_ms, const TapeKeep *from);           /* bigo_reel.h finds the keep. NULL: from where it is, only forward. 1 = there; bigo_tape_play next */
/* what the tables are, for another reader of the same file */
int  bigo_tape_read_open(TapeIn *in, const char *path);
int  bigo_tape_read_run(TapeIn *in, BigoRun *r);                /* the run, STORY, the isles, BIG RIG and THE DUCK as they were at its clock */
int  bigo_tape_read_hero(TapeIn *in, PlayerState *p, int *minute);      /* you; and the hour in the city, in minutes */
enum { BIGO_TOLD_NOTHING = 0, BIGO_TOLD_BUILT, BIGO_TOLD_HIT, BIGO_TOLD_BLAST, BIGO_TOLD_TOOK, BIGO_TOLD_OTHER };
int  bigo_tape_read_told(TapeIn *in, TapeHappened *h);          /* the next thing that happened up to its clock: BIGO_TOLD_*, nothing more */
void bigo_tape_took(BigoCity *c, const TapeHappened *h);        /* a crate, a shrine or a pump is gone */

/* ---- the shelf ---- */
typedef struct {
    char file[64];
    long long began;                   /* unix seconds */
    unsigned seed; int kind;
    long bytes;
    int ms, kills, level, score, why;  /* ms -1: it was cut off, and nobody wrote the rest down. why 0: it was cut off; what is here is from the note beside it */
    int kept;                          /* it stays */
    /* a day of STORY; day 0: a run of ARCADE */
    int day, minute, to_day, to_minute;                       /* when it began, by the city's clock, and when it was over */
    int earned, stars, fares, job, down, dug, isle, bought;   /* as in BigoDiary: earned, most, paid, done, down, digs, isles, bought */
} BigoTapeInfo;
int  bigo_tape_list(const char *dir, BigoTapeInfo *out, int max);                  /* the newest first; how many */
int  bigo_tape_remove(const char *dir, const char *file);                          /* it, and what is beside it. 1 = gone */
int  bigo_tape_keep(const char *dir, const char *file, int on);                    /* it stays, whatever happens to the others; or no longer. 1 = done */
void bigo_tape_beside(const char *path, const char *ext, char *out, int size);     /* the same name with another end */

#ifdef __cplusplus
}
#endif
#endif /* SHANKPIT_BIGO_TAPE_H */
