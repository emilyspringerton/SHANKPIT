/* devquest.c -- see devquest.h. Portable C99 + POSIX dirent (mingw ships dirent.h too). */
#define _POSIX_C_SOURCE 200809L
#include "devquest.h"
#include "../reflux/reflux_runtime.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h> /* mkdir(path) */
#endif

#define DQ_RESCAN_MS 2000u

const char *dq_status_name(DqStatus st) {
    switch (st) {
    case DQ_LOCKED: return "locked";
    case DQ_ACTIVE: return "active";
    case DQ_DONE: return "done";
    case DQ_UNWIRED: return "unwired";
    }
    return "?";
}

static void trim(char *s) {
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
    size_t i = 0;
    while (s[i] && isspace((unsigned char)s[i])) i++;
    if (i) memmove(s, s + i, n - i + 1);
}

static void copy(char *dst, size_t n, const char *src) {
    snprintf(dst, n, "%s", src ? src : "");
}

int dq_parse_file(const char *path, DevQuest *out) {
    FILE *f = fopen(path, "rb");
    char line[512];
    int in_body = 0;
    size_t cap = 0, len = 0;
    if (!f) return 0;
    memset(out, 0, sizeof *out);
    out->wired = 1;
    out->done_secs = -1;
    copy(out->file, sizeof out->file, path);
    copy(out->kind, sizeof out->kind, "learn");
    copy(out->world, sizeof out->world, "multiverse");
    while (fgets(line, sizeof line, f)) {
        if (in_body) {
            size_t l = strlen(line);
            if (len + l + 1 > cap) {
                size_t nc = cap ? cap * 2 : 1024;
                while (nc < len + l + 1) nc *= 2;
                char *nb = realloc(out->body, nc);
                if (!nb) break;
                out->body = nb;
                cap = nc;
            }
            memcpy(out->body + len, line, l);
            len += l;
            out->body[len] = 0;
            continue;
        }
        char tmp[512];
        copy(tmp, sizeof tmp, line);
        trim(tmp);
        if (strcmp(tmp, "---") == 0) { in_body = 1; continue; }
        if (!tmp[0] || tmp[0] == '#') continue;
        char *colon = strchr(tmp, ':');
        if (!colon) continue;
        *colon = 0;
        char *key = tmp, *val = colon + 1;
        trim(key);
        trim(val);
        if (!strcmp(key, "id")) copy(out->id, sizeof out->id, val);
        else if (!strcmp(key, "title")) copy(out->title, sizeof out->title, val);
        else if (!strcmp(key, "world")) copy(out->world, sizeof out->world, val);
        else if (!strcmp(key, "kind")) copy(out->kind, sizeof out->kind, val);
        else if (!strcmp(key, "requires")) copy(out->requires, sizeof out->requires, val);
        else if (!strcmp(key, "hint")) copy(out->hint, sizeof out->hint, val);
        else if (!strcmp(key, "check")) copy(out->check, sizeof out->check, val);
        else if (!strcmp(key, "author")) copy(out->author, sizeof out->author, val);
        else if (!strcmp(key, "order")) out->order = atoi(val);
        else if (!strcmp(key, "points")) out->points = atoi(val);
        else if (!strcmp(key, "event")) out->event = atoi(val);
        else if (!strcmp(key, "event_a")) { out->event_a = atoi(val); out->has_event_a = 1; }
        else if (!strcmp(key, "wired")) out->wired = !(val[0] == 'n' || val[0] == 'N' || val[0] == '0');
        else if (!strcmp(key, "repeat")) out->repeat_a = (val[0] == 'a' && val[1] == 0);
    }
    fclose(f);
    if (!out->id[0]) { free(out->body); out->body = NULL; return 0; }
    if (!out->title[0]) copy(out->title, sizeof out->title, out->id);
    if (out->points <= 0) out->points = dq_default_points(out->kind);
    return 1;
}

static int has_suffix(const char *s, const char *suf) {
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && strcmp(s + a - b, suf) == 0;
}

/* sort: world, then order, then id -- stable reading order in the journal */
static int cmp_quest(const void *x, const void *y) {
    const DevQuest *a = x, *b = y;
    int w = strcmp(a->world, b->world);
    if (w) return w;
    if (a->order != b->order) return a->order < b->order ? -1 : 1;
    return strcmp(a->id, b->id);
}

int dq_default_points(const char *kind) {
    if (!strcmp(kind, "learn")) return 10;
    if (!strcmp(kind, "bug")) return 50;
    if (!strcmp(kind, "feature")) return 100;
    return 25; /* story and anything new */
}

void dq_set_identity(DevQuestLog *log, const char *participant, const char *model, const char *commit) {
    copy(log->participant, sizeof log->participant, (participant && participant[0]) ? participant : "human");
    copy(log->model, sizeof log->model, model);
    copy(log->commit, sizeof log->commit, commit);
}

int dq_find(const DevQuestLog *log, const char *id) {
    for (int i = 0; i < log->n; i++)
        if (strcmp(log->q[i].id, id) == 0) return i;
    return -1;
}

/* A minimal reader for our own JSON lines: the value of "key":"..." on one line. */
static int json_str(const char *line, const char *key, char *out, size_t n) {
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\":\"", key);
    const char *p = strstr(line, pat);
    if (!p) return 0;
    p += strlen(pat);
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < n) {
        if (*p == '\\' && p[1]) p++;
        out[i++] = *p++;
    }
    out[i] = 0;
    return 1;
}

static long json_num(const char *line, const char *key, long dflt) {
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\":", key);
    const char *p = strstr(line, pat);
    return p ? strtol(p + strlen(pat), NULL, 10) : dflt;
}

static void load_record(DevQuestLog *log) {
    FILE *f = fopen(log->record_path, "rb");
    char line[1024], id[DQ_ID], player[48];
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        if (!json_str(line, "quest", id, sizeof id) || !json_str(line, "player", player, sizeof player)) continue;
        if (strcmp(player, log->player) != 0) continue;
        int i = dq_find(log, id);
        if (i < 0) continue;
        if (log->q[i].repeat_a && strstr(line, "\"a\":")) {
            DevQuest *r = &log->q[i];
            int a = (int)json_num(line, "a", 0), seen = 0;
            for (int k = 0; k < r->nreps; k++) seen |= r->reps[k] == a;
            if (!seen && r->nreps < DQ_REPS) r->reps[r->nreps++] = a;
        }
        if (log->q[i].status == DQ_DONE) continue;
        log->q[i].status = DQ_DONE;
        log->q[i].done_unix = json_num(line, "completed_unix", 0);
        log->q[i].done_secs = (int)json_num(line, "elapsed_s", -1);
    }
    fclose(f);
}

int dq_requires_met(const DevQuestLog *log, const DevQuest *q) {
    const char *p = q->requires;
    while (*p) {
        char id[DQ_ID];
        size_t n = 0;
        while (*p == ',' || *p == ' ' || *p == '\t') p++;
        while (*p && *p != ',' && *p != ' ' && *p != '\t') {
            if (n + 1 < sizeof id) id[n++] = *p;
            p++;
        }
        id[n] = 0;
        if (!n) continue;
        int req = dq_find(log, id);
        if (req < 0 || log->q[req].status != DQ_DONE) return 0; /* an unknown id locks: a typo must not unlock */
    }
    return 1;
}

/* LOCKED / ACTIVE / UNWIRED for everything not DONE; stamps active_since_ms on the transition */
static void refresh_status(DevQuestLog *log, unsigned now_ms) {
    for (int i = 0; i < log->n; i++) {
        DevQuest *q = &log->q[i];
        if (q->status == DQ_DONE) continue;
        DqStatus st;
        if (!dq_requires_met(log, q)) st = DQ_LOCKED;
        else st = q->wired ? DQ_ACTIVE : DQ_UNWIRED;
        if (st != DQ_LOCKED && q->status == DQ_LOCKED) {
            q->active_since_ms = now_ms ? now_ms : 1;
            if (log->reflux_attached && st == DQ_ACTIVE) reflux_host_dispatch(REFLUX_ACTION_QUEST_STARTED, i, 0, 0);
        }
        q->status = st;
    }
}

/* Load the folder. keep: quests already in the log keep their state (rescan); new ones are appended. */
static int scan_dir(DevQuestLog *log, unsigned now_ms, int mark_published) {
    DIR *d = opendir(log->dir);
    struct dirent *e;
    int added = 0;
    if (!d) return 0;
    while ((e = readdir(d)) != NULL && log->n < DQ_MAX) {
        if (e->d_name[0] == '.' || !has_suffix(e->d_name, ".quest")) continue;
        char path[512];
        snprintf(path, sizeof path, "%s/%s", log->dir, e->d_name);
        DevQuest q;
        if (!dq_parse_file(path, &q)) continue;
        if (dq_find(log, q.id) >= 0) { free(q.body); continue; }
        q.status = DQ_LOCKED;
        q.published = mark_published;
        log->q[log->n++] = q;
        added++;
    }
    closedir(d);
    if (!added) return 0;
    /* keep ids stable across the sort for the "published" dispatch below */
    char new_ids[DQ_MAX][DQ_ID];
    int nn = 0;
    for (int i = 0; i < log->n; i++)
        if (log->q[i].status == DQ_LOCKED && log->q[i].active_since_ms == 0 && mark_published && log->q[i].published)
            copy(new_ids[nn++], DQ_ID, log->q[i].id);
    qsort(log->q, (size_t)log->n, sizeof log->q[0], cmp_quest);
    load_record(log);
    refresh_status(log, now_ms);
    if (log->reflux_attached)
        for (int k = 0; k < nn; k++) reflux_host_dispatch(REFLUX_ACTION_QUEST_PUBLISHED, dq_find(log, new_ids[k]), 0, 0);
    return added;
}

int dq_init(DevQuestLog *log, const char *dir, const char *record_path, const char *player, int reflux, unsigned now_ms) {
    memset(log, 0, sizeof *log);
    copy(log->dir, sizeof log->dir, dir);
    copy(log->record_path, sizeof log->record_path, record_path);
    copy(log->player, sizeof log->player, (player && player[0]) ? player : "player");
    copy(log->participant, sizeof log->participant, "human");
    log->reflux_attached = reflux;
    if (reflux) log->reflux_cursor = reflux_host_total_dispatched();
    scan_dir(log, now_ms, 0);
    log->last_scan_ms = now_ms;
    return log->n;
}

void dq_free(DevQuestLog *log) {
    for (int i = 0; i < log->n; i++) { free(log->q[i].body); log->q[i].body = NULL; }
    log->n = 0;
}

int dq_rescan(DevQuestLog *log, unsigned now_ms) {
    log->last_scan_ms = now_ms;
    return scan_dir(log, now_ms, 1);
}

static void mkdirs_for(const char *file) {
    char p[256];
    copy(p, sizeof p, file);
    for (char *s = p + 1; *s; s++) {
        if (*s != '/') continue;
        *s = 0;
#ifdef _WIN32
        mkdir(p);
#else
        mkdir(p, 0755);
#endif
        *s = '/';
    }
}

static void json_escape(char *out, size_t n, const char *in) {
    size_t o = 0;
    for (; *in && o + 2 < n; in++) {
        if (*in == '"' || *in == '\\') out[o++] = '\\';
        if ((unsigned char)*in < 0x20) continue;
        out[o++] = *in;
    }
    out[o] = 0;
}

int dq_complete(DevQuestLog *log, int idx, unsigned now_ms, const char *how) {
    return dq_complete_a(log, idx, now_ms, how, INT_MIN);
}

int dq_complete_a(DevQuestLog *log, int idx, unsigned now_ms, const char *how, int a) {
    if (idx < 0 || idx >= log->n) return 0;
    DevQuest *q = &log->q[idx];
    int rep = q->repeat_a && a != INT_MIN, again = 0;
    if (rep) {
        for (int k = 0; k < q->nreps; k++) if (q->reps[k] == a) return 0;
        if (q->nreps >= DQ_REPS) return 0;
        q->reps[q->nreps++] = a;
        again = q->status == DQ_DONE;
    } else if (q->status == DQ_DONE) {
        return 0;
    }
    long now = (long)time(NULL);
    int secs = q->active_since_ms && now_ms >= q->active_since_ms ? (int)((now_ms - q->active_since_ms) / 1000u) : -1;
    q->status = DQ_DONE;
    q->done_unix = now;
    q->done_secs = secs;
    log->session_completed++;

    mkdirs_for(log->record_path);
    FILE *f = fopen(log->record_path, "ab");
    if (f) {
        char id[DQ_ID * 2], world[48], player[96], h[32], part[32], model[96], commit[96];
        json_escape(id, sizeof id, q->id);
        json_escape(world, sizeof world, q->world);
        json_escape(player, sizeof player, log->player);
        json_escape(h, sizeof h, how ? how : "event");
        json_escape(part, sizeof part, log->participant);
        json_escape(model, sizeof model, log->model);
        json_escape(commit, sizeof commit, log->commit);
        char rep_a[24] = "";
        if (rep) snprintf(rep_a, sizeof rep_a, ",\"a\":%d", a); /* the repeat key: one credit per distinct a */
        fprintf(f, "{\"schema\":%d,\"quest\":\"%s\",\"world\":\"%s\",\"kind\":\"%s\",\"points\":%d,"
                   "\"player\":\"%s\",\"participant\":\"%s\",\"model\":\"%s\",\"how\":\"%s\",\"commit\":\"%s\","
                   "\"completed_unix\":%ld,\"elapsed_s\":%d%s}\n",
                DQ_SCHEMA, id, world, q->kind, q->points, player, part, model, h, commit, now, secs, rep_a);
        fclose(f);
    }
    snprintf(log->toast, sizeof log->toast, again ? "QUEST COMPLETE AGAIN: %s" : "QUEST COMPLETE: %s", q->title);
    log->toast_until_ms = now_ms + 6000u;
    if (log->reflux_attached) reflux_host_dispatch(REFLUX_ACTION_QUEST_COMPLETED, idx, secs < 0 ? 0 : secs, 0);
    refresh_status(log, now_ms); /* quests that required this one unlock now */
    return 1;
}

void dq_tick(DevQuestLog *log, unsigned now_ms) {
    if (log->reflux_attached) {
        int total = reflux_host_total_dispatched();
        int oldest = reflux_host_oldest_abs();
        if (log->reflux_cursor < oldest) { log->lost_rows += oldest - log->reflux_cursor; log->reflux_cursor = oldest; }
        while (log->reflux_cursor < total) {
            int ix = reflux_host_index_for_abs(log->reflux_cursor++);
            if (ix < 0) continue;
            int type = reflux_host_action_type_at(ix), a = reflux_host_action_a_at(ix);
            for (int i = 0; i < log->n; i++) {
                DevQuest *q = &log->q[i];
                /* an UNWIRED quest completes too: its event firing is the proof somebody wired it */
                /* a repeatable quest keeps listening once DONE: each new payload a is another completion */
                if (q->event != type) continue;
                if (q->status != DQ_ACTIVE && q->status != DQ_UNWIRED && !(q->repeat_a && q->status == DQ_DONE)) continue;
                if (q->has_event_a && q->event_a != a) continue;
                if (q->repeat_a) dq_complete_a(log, i, now_ms, "event", a);
                else dq_complete(log, i, now_ms, "event");
            }
            total = reflux_host_total_dispatched(); /* completions dispatch too; they can complete quests */
        }
    }
    if (now_ms - log->last_scan_ms >= DQ_RESCAN_MS) dq_rescan(log, now_ms);
}

int dq_current(const DevQuestLog *log) {
    for (int i = 0; i < log->n; i++) if (log->q[i].status == DQ_ACTIVE) return i;
    for (int i = 0; i < log->n; i++) if (log->q[i].status == DQ_UNWIRED) return i;
    return -1;
}

int dq_count(const DevQuestLog *log, DqStatus st) {
    int c = 0;
    for (int i = 0; i < log->n; i++) c += log->q[i].status == st;
    return c;
}

int dq_write_template(const char *dir, const char *id, const char *title, const char *world, const char *kind,
                      int event, const char *author, char *out_path, int out_n) {
    char path[512];
    struct stat st;
    snprintf(path, sizeof path, "%s/%s.quest", dir, id);
    if (out_path) snprintf(out_path, (size_t)out_n, "%s", path);
    if (stat(path, &st) == 0) return 0;
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f,
            "id: %s\n"
            "title: %s\n"
            "world: %s\n"
            "kind: %s\n"
            "order: 900\n"
            "author: %s\n"
            "event: %d\n"
            "%s"
            "hint: One line the HUD tracker shows while this quest is active.\n"
            "---\n"
            "What the player is doing and why it matters.\n"
            "\n"
            "Steps:\n"
            "  1. ...\n"
            "\n"
            "How it completes: the engine dispatches REFLUX action %d.\n",
            id, title, world, kind, author ? author : "anonymous", event,
            event ? "" : "# check: make some-test-target   (or set event: to a REFLUX action id)\n", event);
    fclose(f);
    return 1;
}
