/* devquest.h -- the quest log that teaches the engine (2026-12-17).
 *
 * A quest is a plain text file in a quests/ folder: a few `key: value` header lines, a `---`, then the in-game
 * doc text. The engine reads the folder at boot and again every couple of seconds, so a quest you write (or pull)
 * shows up in the running game without a rebuild -- publishing a quest is just saving a file.
 *
 * A quest completes in one of two ways, both PROVEN rather than clicked:
 *   event: <REFLUX action type>   the running game dispatched that action (optionally with payload a == event_a)
 *   check: <shell command>        `devquest check` ran it and it exited 0 (a bug quest ships a test that fails
 *                                 today and passes once the bug is fixed)
 *
 * Every completion is appended to a JSON-lines record (var/devquest/completions.jsonl by default): quest id,
 * world, player, how it was proven, wall-clock time, and how long it took from the moment the quest became
 * active. That record is the leaderboard's source; `devquest board` reads it.
 *
 * The same file format and this same C file serve every game in the multiverse (`world:` says which one a quest
 * belongs to) -- it has no SDL, no GL and no game structs, only REFLUX. See quests/README.md for the format and
 * docs/DEVQUESTS.md for how the engine uses it.
 */
#ifndef DEVQUEST_H
#define DEVQUEST_H

#define DQ_SCHEMA 1   /* quest file + completion record version, docs/DEVQUEST_API.md */
#define DQ_MAX 96
#define DQ_ID 64
#define DQ_REQ 256  /* `requires:` holds up to four ids, comma-separated */
#define DQ_REPS 32   /* distinct payloads a repeatable quest remembers (`repeat: a`) */

typedef enum {
    DQ_LOCKED = 0,  /* its `requires:` quest is not done yet */
    DQ_ACTIVE,      /* can be completed now */
    DQ_DONE,        /* in the completion record for this player */
    DQ_UNWIRED      /* `wired: no` -- nothing in the engine dispatches its event yet; wiring it IS the quest */
} DqStatus;

typedef struct {
    char id[DQ_ID];
    char title[96];
    char world[24];      /* bigo, shankpit, gfd, parena, multiverse ... */
    char kind[16];       /* learn, bug, feature, story */
    char requires[DQ_REQ];   /* quest ids, comma-separated; ALL must be done (one id in most files) */
    char hint[200];      /* one line for the HUD tracker */
    char check[200];     /* shell command for `devquest check` (empty: event-only) */
    char author[48];
    char file[256];
    int order;           /* sort key inside a world */
    int event;           /* REFLUX action type that completes it, 0 = none */
    int event_a;         /* payload filter, used when has_event_a */
    int has_event_a;
    int wired;           /* 0 = `wired: no` */
    int points;          /* leaderboard points; 0 in the file = the kind's default (dq_default_points) */
    int repeat_a;        /* `repeat: a`: every DISTINCT event payload a completes it once more (e.g. one per new
                          * fighter). It is DONE (and unlocks what requires it) after the first; it keeps listening. */
    int reps[DQ_REPS];   /* the payloads already credited to this player */
    int nreps;
    char *body;          /* the in-game doc text (malloc'd, may be NULL) */

    DqStatus status;
    unsigned active_since_ms; /* session ms when it became ACTIVE/UNWIRED (0 = not yet) */
    long done_unix;
    int done_secs;            /* elapsed seconds recorded at completion (-1 = unknown, e.g. a previous session) */
    int published;            /* appeared after boot (counts for the "publish a quest" quest) */
} DevQuest;

typedef struct {
    DevQuest q[DQ_MAX];
    int n;
    char dir[256];
    char record_path[256];
    char player[48];
    char participant[16];     /* "human" or "agent" */
    char model[48];           /* agent model name, empty for humans */
    char commit[48];          /* git commit the work was done on (check quests), may be empty */
    int reflux_cursor;        /* absolute REFLUX cursor, see reflux_host_total_dispatched() */
    int reflux_attached;      /* 0 = no REFLUX in this process (the CLI) */
    unsigned last_scan_ms;
    char toast[160];
    unsigned toast_until_ms;
    int session_completed;
    int lost_rows;            /* REFLUX rows overtaken before we read them */
} DevQuestLog;

/* Load every *.quest file in `dir`, mark what `player` already finished from `record_path`. reflux: 1 to listen to
 * this process's REFLUX log (the game), 0 for tools. Returns the number of quests loaded (0 is not an error). */
int dq_init(DevQuestLog *log, const char *dir, const char *record_path, const char *player, int reflux, unsigned now_ms);
void dq_free(DevQuestLog *log);

/* Who is playing, for the record (see docs/DEVQUEST_API.md): participant "human"/"agent", model, git commit. */
void dq_set_identity(DevQuestLog *log, const char *participant, const char *model, const char *commit);
int dq_default_points(const char *kind);

/* Read new REFLUX rows, complete matching quests, rescan the folder every 2 s for published quests. */
void dq_tick(DevQuestLog *log, unsigned now_ms);

/* Re-read the folder now; returns how many new quests appeared. */
int dq_rescan(DevQuestLog *log, unsigned now_ms);

/* Record a completion (how: "event" or "check"). Returns 1 if newly completed, 0 if it was already done. */
int dq_complete(DevQuestLog *log, int idx, unsigned now_ms, const char *how);
/* the same for a `repeat: a` quest and the event payload a; 0 if that a was already credited */
int dq_complete_a(DevQuestLog *log, int idx, unsigned now_ms, const char *how, int a);

/* The quest the tracker should show: the first ACTIVE one in order, else the first UNWIRED one, else -1. */
int dq_current(const DevQuestLog *log);
int dq_find(const DevQuestLog *log, const char *id);
/* 1 when every quest `requires:` names is in the log and done (no requires: always 1) */
int dq_requires_met(const DevQuestLog *log, const DevQuest *q);
int dq_count(const DevQuestLog *log, DqStatus st);
const char *dq_status_name(DqStatus st);

/* Parse one quest file (exposed for tests and the CLI). Returns 1 on success. */
int dq_parse_file(const char *path, DevQuest *out);

/* Write a new quest file from a template; returns 1 on success (fails if the file exists). */
int dq_write_template(const char *dir, const char *id, const char *title, const char *world, const char *kind,
                      int event, const char *author, char *out_path, int out_n);
#endif
