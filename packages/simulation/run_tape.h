/* run_tape.h -- a tape: tables of numbers over time, in a file that says what is in it.
 *
 * Founder 2026-12-23: "can we rig it up so that the runs get recorded as data so we can watch them again in the client ... as data
 * for ML ... it should be done via PARENA mods". The rules (the clock, how often, how exact, how a number becomes bytes, what is
 * between two samples) are PARENA: stdlib/shankpit/run_tape_rules.prn. This file holds the state and the file. It knows
 * nothing of the game; bigo_tape.c says what the tables are.
 *
 * THE FILE. Lines of text first, so that any reader in any language knows every table, field and scale without this source:
 *
 *     SHANKPIT RUN TAPE 1
 *     seed 5eed1234                          what the recorder wanted to say: name, a space, the rest
 *     zero 60000
 *     table hero 1 tick                      name, slots, and tick (written every tick) or world (every tape-world-ms)
 *     f x 256                                a field, and how many steps make one of it (the value is number / steps)
 *     f death_time_ms t                      t: a time on the tape's own clock; 0 = never
 *     event hit x 256 y 256 weapon 1         a thing that happened, and its arguments
 *     go
 *
 * then bytes. Numbers are PARENA's tape-zig + seven bits a byte. One record after another:
 *
 *     1  dt             a tick of the simulation, dt ms after the last. What follows happened in it
 *     2                 this tick has a sample of the world: rows not mentioned did not change
 *     16+t slot groups masks numbers   a row of table t: which fields changed (groups: a bit for each eight fields with a change;
 *                       a mask byte for each of those; then the difference of each one)
 *     48+t slot         a row went away: all zeros
 *     80+e numbers      event e and its arguments
 *     0                 the end, then one line of text: "END ms 123456 kills 57 ..."
 *
 * A tape that was cut off (a crash, the phone closed the app) has no end and plays up to where it stops. A field the reader
 * does not know is skipped and one the tape does not have stays 0, so an old tape still plays in a new build. */
#ifndef SHANKPIT_RUN_TAPE_H
#define SHANKPIT_RUN_TAPE_H

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* PARENA: run_tape_rules.c */
int tape_version(void); int tape_zero_ms(void); int tape_world_ms(void); int tape_flush_ms(void); int tape_tail_ms(void);
int tape_worth_ms(int story); int tape_keep_mb(int story); int tape_note_ms(void); int tape_scale(int kind);
int tape_zig(int v); int tape_unzig(int u); int tape_byte_count(int u); int tape_byte(int u, int i); int tape_gather(int sofar, int byte, int i);
int tape_between(int now, int was, int next); int tape_blend(int a, int b, int at); int tape_turn(int a, int b, int at, int scale);
int tape_jumped(int d, int scale);
int tape_buttons(int jump, int crouch, int fire, int reload, int use, int ability, int second, int scent, int jets);
int tape_over(int dead_ms);
int tape_act_started(void); int tape_act_saved(void); int tape_act_played(void);

#define TAPE_TABLES 32
#define TAPE_EVENTS 32
#define TAPE_ARGS   10
#define TAPE_COLS   256      /* a table's fields, arrays counted one by one */
#define TAPE_BASES  3

enum { TAPE_I32 = 0, TAPE_U8, TAPE_F32, TAPE_MS };                    /* what it is in memory. MS: an unsigned time, 0 = never */
enum { TAPE_WHOLE = 0, TAPE_PLACE, TAPE_ANGLE, TAPE_SHARE, TAPE_DIR };  /* how exact: PARENA's tape-scale */
enum { TAPE_STEP = 0, TAPE_LERP, TAPE_TURN };                         /* between two samples: the old one, a blend, the short way round */

typedef struct { const char *name; unsigned off; unsigned char base, type, kind, how; int count; } TapeField;
typedef struct {
    const char *name;
    int slots;
    int tick;                 /* 1 = one row, written every tick; 0 = with the world */
    const TapeField *f; int n;
    const char *live;         /* the field that says there is anything in the row; NULL = always */
} TapeTable;
typedef struct { const char *name; int n; const char *arg[TAPE_ARGS]; unsigned char kind[TAPE_ARGS]; } TapeEvent;   /* kind: how exact, as above */

/* ---- writing ---- */
typedef struct {
    FILE *file;
    const TapeTable *t; int nt;
    const TapeEvent *e; int ne;
    int cols[TAPE_TABLES], live[TAPE_TABLES];
    int *was[TAPE_TABLES];    /* the last row written, slots x cols */
    unsigned t0;              /* the host's clock when the tape's said tape-zero-ms */
    int clock, start, world_at, flush_at;
    long bytes;
    int failed;               /* the disk is full or gone: it stopped writing */
    unsigned char buf[4096]; int nbuf;
} TapeOut;
/* head: extra lines for the top ("seed 5eed\nbuild 1681\n"). 1 if the file is open */
int  tape_out_open(TapeOut *o, const char *path, const TapeTable *t, int nt, const TapeEvent *e, int ne, const char *head, unsigned now_ms);
int  tape_out_tick(TapeOut *o, unsigned now_ms);     /* a tick begins; 1 = the world is due in it */
void tape_out_world(TapeOut *o);                     /* before the world's rows */
void tape_out_row(TapeOut *o, int table, int slot, const void *const base[TAPE_BASES]);
void tape_out_event(TapeOut *o, int event, const float *arg);
long tape_out_close(TapeOut *o, const char *end);    /* end: "ms 1234 kills 5"; how big it is */

/* ---- reading ---- */
typedef struct { int clock, kind, n; float arg[TAPE_ARGS]; } TapeHappened;
#define TAPE_HANDS 64         /* ticks held between the world's samples */
#define TAPE_HAPPENED 512
typedef struct {
    FILE *file;
    const TapeTable *t; int nt;             /* what the caller knows */
    const TapeEvent *e; int ne;
    /* what the file has, by its own numbers */
    int ft, fslots[TAPE_TABLES], fcols[TAPE_TABLES], ftick[TAPE_TABLES], fscale[TAPE_TABLES][TAPE_COLS];   /* scale 0 = a time */
    char fname[TAPE_TABLES][24];
    int fe, fargs[TAPE_EVENTS], fescale[TAPE_EVENTS][TAPE_ARGS], emap[TAPE_EVENTS], amap[TAPE_EVENTS][TAPE_ARGS];
    int tmap[TAPE_TABLES], cmap[TAPE_TABLES][TAPE_COLS], live[TAPE_TABLES];   /* the caller's table and field -> the file's, -1 = not on it */
    int *a[TAPE_TABLES], *b[TAPE_TABLES];   /* the world before now and after */
    int ta, tb;
    int hands_at[TAPE_HANDS], hands;        /* the ticked rows since: kept in a ring, a[] of a ticked table is TAPE_HANDS rows */
    TapeHappened ev[TAPE_HAPPENED]; int ev_in, ev_out;
    int clock, start, ended, next;          /* next: the record that is waiting, -1 none */
    int deaf;                               /* what happened before this is not told: you came here by a jump */
    char head[2048];
} TapeIn;
int  tape_in_open(TapeIn *in, const char *path, const TapeTable *t, int nt, const TapeEvent *e, int ne);
void tape_in_close(TapeIn *in);
const char *tape_in_head(const TapeIn *in, const char *name);   /* the rest of that line, "" if there is none (a static buffer) */
void tape_in_seek(TapeIn *in, int clock);                       /* reads on until it has what is on both sides of clock. Only forward */
int  tape_in_happened(TapeIn *in, TapeHappened *out);           /* the next event up to the clock; 0 = no more */
/* writes the row as it was at the clock into the caller's structs; 1 = there is something in it. base[k] NULL: those fields are skipped.
 * ms_at_zero: what the caller's clock said at the tape's 0, for the times */
int  tape_in_row(TapeIn *in, int table, int slot, void *const base[TAPE_BASES], unsigned ms_at_zero);
int  tape_in_over(const TapeIn *in);                            /* the clock is past the last sample */
/* Going back. A tape is read forwards; so put the whole state by now and then, and to go anywhere take the last one before it and
 * read on. A keep made by one reader is good in any other of the same file. */
typedef struct { int clock, hands, next; long at; int *row, n; } TapeKeep;   /* row: table, slot, its columns; only rows with something in them */
int  tape_in_keep(const TapeIn *in, TapeKeep *out);             /* where the reader has read to (its clock is that sample's). 1 = kept */
void tape_keep_drop(TapeKeep *k);
int  tape_in_goto(TapeIn *in, const TapeKeep *k, int clock);    /* k: from there, NULL: from where it is. clock: not before either. Nothing that happened on the way is told */
/* the line after the end, "" for a tape that was cut off. No open tape needed */
int  tape_end_line(const char *path, char *out, int cap);
int  tape_word(const char *line, const char *name, int otherwise);   /* the number after name in "ms 123 kills 5" */

#ifdef __cplusplus
}
#endif
#endif /* SHANKPIT_RUN_TAPE_H */
