/* devquest -- the command-line half of the quest log (docs/DEVQUEST_API.md is the contract).
 *
 * Built for humans AND agents: every command has --json, nothing prompts, exit codes are stable.
 *
 *   devquest list  [--json] [--world W]     every quest and its status for this player
 *   devquest next  [--json]                 the one quest to work on now
 *   devquest show  <id>                     the quest's doc text
 *   devquest new   <id> [--title T] [--world W] [--kind K] [--event N]    publish a quest (writes quests/<id>.quest)
 *   devquest check [<id>] [--json]          run `check:` commands; a passing one is recorded as complete
 *   devquest board [--json]                 the leaderboard from the completion record
 *
 * Identity (who gets the points): --player NAME or $DEVQUEST_PLAYER, else $USER. --agent MODEL or $DEVQUEST_MODEL
 * marks the participant as an agent and names the model (e.g. --agent deepseek-v3). Run from the SHANKPIT root:
 * quests/ and var/devquest/completions.jsonl are relative (override: --dir, --record).
 *
 * Exit codes: 0 ok, 1 usage, 2 no such quest, 3 a check ran and failed, 4 nothing to do.
 */
#include "../../packages/devquest/devquest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *opt(int argc, char **argv, const char *name) {
    for (int i = 1; i + 1 < argc; i++) if (strcmp(argv[i], name) == 0) return argv[i + 1];
    return NULL;
}
static int flag(int argc, char **argv, const char *name) {
    for (int i = 1; i < argc; i++) if (strcmp(argv[i], name) == 0) return 1;
    return 0;
}
/* first positional argument after the command (skips --opt value pairs) */
static const char *positional(int argc, char **argv) {
    for (int i = 2; i < argc; i++) {
        if (argv[i][0] == '-' && argv[i][1] == '-') {
            if (strcmp(argv[i], "--json") != 0 && i + 1 < argc) i++;
            continue;
        }
        return argv[i];
    }
    return NULL;
}

static void js(const char *s) { /* JSON string to stdout */
    putchar('"');
    for (; s && *s; s++) {
        if (*s == '"' || *s == '\\') { putchar('\\'); putchar(*s); }
        else if (*s == '\n') fputs("\\n", stdout);
        else if ((unsigned char)*s >= 0x20) putchar(*s);
    }
    putchar('"');
}

static void quest_json(const DevQuest *q, int with_body) {
    printf("{\"id\":"); js(q->id);
    printf(",\"title\":"); js(q->title);
    printf(",\"world\":"); js(q->world);
    printf(",\"kind\":"); js(q->kind);
    printf(",\"status\":"); js(dq_status_name(q->status));
    printf(",\"points\":%d,\"event\":%d", q->points, q->event);
    if (q->has_event_a) printf(",\"event_a\":%d", q->event_a);
    printf(",\"check\":"); js(q->check);
    printf(",\"requires\":"); js(q->requires);
    printf(",\"author\":"); js(q->author);
    printf(",\"hint\":"); js(q->hint);
    printf(",\"file\":"); js(q->file);
    if (with_body) { printf(",\"body\":"); js(q->body); }
    printf("}");
}

static int cmd_list(DevQuestLog *L, int argc, char **argv) {
    const char *world = opt(argc, argv, "--world");
    int json = flag(argc, argv, "--json"), first = 1;
    if (json) { printf("{\"schema\":%d,\"player\":", DQ_SCHEMA); js(L->player); printf(",\"quests\":["); }
    for (int i = 0; i < L->n; i++) {
        const DevQuest *q = &L->q[i];
        if (world && strcmp(world, q->world) != 0) continue;
        if (json) { if (!first) putchar(','); quest_json(q, 0); first = 0; continue; }
        printf("%-8s %-4d %-44s %s\n", dq_status_name(q->status), q->points, q->id, q->title);
    }
    if (json) printf("]}\n");
    else printf("\n%d done, %d active, %d unwired, %d locked  (player %s)\n", dq_count(L, DQ_DONE),
                dq_count(L, DQ_ACTIVE), dq_count(L, DQ_UNWIRED), dq_count(L, DQ_LOCKED), L->player);
    return 0;
}

static int cmd_next(DevQuestLog *L, int argc, char **argv) {
    int i = dq_current(L);
    if (flag(argc, argv, "--json")) {
        if (i < 0) { printf("null\n"); return 4; }
        quest_json(&L->q[i], 1); putchar('\n');
        return 0;
    }
    if (i < 0) { printf("No open quests. Publish one: devquest new <id>\n"); return 4; }
    const DevQuest *q = &L->q[i];
    printf("%s  [%s, %s, %d points]\n%s\n\n%s\n", q->title, q->world, dq_status_name(q->status), q->points, q->hint,
           q->body ? q->body : "");
    return 0;
}

static int cmd_show(DevQuestLog *L, int argc, char **argv) {
    const char *id = positional(argc, argv);
    int i = id ? dq_find(L, id) : -1;
    if (i < 0) { fprintf(stderr, "devquest: no quest '%s'\n", id ? id : ""); return 2; }
    if (flag(argc, argv, "--json")) { quest_json(&L->q[i], 1); putchar('\n'); return 0; }
    const DevQuest *q = &L->q[i];
    printf("%s\nid: %s  world: %s  kind: %s  status: %s  points: %d\n", q->title, q->id, q->world, q->kind,
           dq_status_name(q->status), q->points);
    if (q->event) printf("completes on: REFLUX %d%s\n", q->event, q->wired ? "" : "  (not dispatched by the engine yet)");
    if (q->check[0]) printf("completes on: `%s` exiting 0\n", q->check);
    printf("\n%s", q->body ? q->body : "");
    return 0;
}

static int cmd_new(DevQuestLog *L, int argc, char **argv) {
    const char *id = positional(argc, argv);
    if (!id) { fprintf(stderr, "usage: devquest new <id> [--title T] [--world W] [--kind K] [--event N]\n"); return 1; }
    const char *title = opt(argc, argv, "--title"), *world = opt(argc, argv, "--world"), *kind = opt(argc, argv, "--kind");
    const char *ev = opt(argc, argv, "--event");
    char path[512];
    if (!dq_write_template(L->dir, id, title ? title : id, world ? world : "bigo", kind ? kind : "feature",
                           ev ? atoi(ev) : 0, L->model[0] ? L->model : L->player, path, sizeof path)) {
        fprintf(stderr, "devquest: could not write %s (does it exist already?)\n", path);
        return 1;
    }
    printf("%s\n", path);
    return 0;
}

static int cmd_check(DevQuestLog *L, int argc, char **argv) {
    const char *only = positional(argc, argv);
    int json = flag(argc, argv, "--json"), ran = 0, failed = 0, first = 1;
    if (only && dq_find(L, only) < 0) { fprintf(stderr, "devquest: no quest '%s'\n", only); return 2; }
    if (json) printf("{\"schema\":%d,\"results\":[", DQ_SCHEMA);
    for (int i = 0; i < L->n; i++) {
        DevQuest *q = &L->q[i];
        if (!q->check[0] || q->status == DQ_DONE || q->status == DQ_LOCKED) continue;
        if (only && strcmp(only, q->id) != 0) continue;
        if (!json) printf("== %s: %s\n", q->id, q->check);
        fflush(stdout);
        char cmd[512];
        snprintf(cmd, sizeof cmd, "%s %s", q->check, json ? ">/dev/null 2>&1" : "");
        time_t t0 = time(NULL);
        int rc = system(cmd);
        int pass = rc == 0;
        ran++;
        if (pass) dq_complete(L, i, 0, "check"); else failed++;
        if (json) {
            if (!first) putchar(',');
            first = 0;
            printf("{\"quest\":"); js(q->id);
            printf(",\"passed\":%s,\"seconds\":%ld}", pass ? "true" : "false", (long)(time(NULL) - t0));
        } else printf("%s %s\n", pass ? "PASS" : "FAIL", q->id);
    }
    if (json) printf("]}\n");
    if (!ran) { if (!json) printf("No check quests open%s.\n", only ? " with that id" : ""); return 4; }
    return failed ? 3 : 0;
}

/* ---- leaderboard ---- */
typedef struct { char player[48], participant[16], model[48]; int points, quests; } Row;
typedef struct { char quest[DQ_ID], player[48]; int secs; } Fast;

static int json_str(const char *line, const char *key, char *out, size_t n) {
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\":\"", key);
    const char *p = strstr(line, pat);
    size_t i = 0;
    if (!p) { out[0] = 0; return 0; }
    for (p += strlen(pat); *p && *p != '"' && i + 1 < n; p++) { if (*p == '\\' && p[1]) p++; out[i++] = *p; }
    out[i] = 0;
    return 1;
}
static long json_num(const char *line, const char *key, long d) {
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\":", key);
    const char *p = strstr(line, pat);
    return p ? strtol(p + strlen(pat), NULL, 10) : d;
}
static int cmp_row(const void *a, const void *b) {
    const Row *x = a, *y = b;
    if (x->points != y->points) return y->points - x->points;
    return strcmp(x->player, y->player);
}

static int cmd_board(DevQuestLog *L, int argc, char **argv) {
    static Row rows[512];
    static Fast fast[DQ_MAX];
    static char seen[4096][DQ_ID + 72];
    int nr = 0, nf = 0, ns = 0, json = flag(argc, argv, "--json");
    FILE *f = fopen(L->record_path, "rb");
    char line[1024];
    while (f && fgets(line, sizeof line, f)) {
        char q[DQ_ID], p[48], part[16], model[48], key[DQ_ID + 72];
        if (!json_str(line, "quest", q, sizeof q) || !json_str(line, "player", p, sizeof p)) continue;
        json_str(line, "participant", part, sizeof part);
        json_str(line, "model", model, sizeof model);
        /* a repeatable quest's lines carry "a": each distinct a is its own credit */
        if (strstr(line, "\"a\":")) snprintf(key, sizeof key, "%s|%s|%ld", p, q, json_num(line, "a", 0));
        else snprintf(key, sizeof key, "%s|%s", p, q);
        int dup = 0;
        for (int i = 0; i < ns; i++) if (!strcmp(seen[i], key)) { dup = 1; break; }
        if (dup) continue; /* one completion per player per quest */
        if (ns < 4096) snprintf(seen[ns++], sizeof seen[0], "%s", key);
        int pts = (int)json_num(line, "points", 0), secs = (int)json_num(line, "elapsed_s", -1);
        int r = -1;
        for (int i = 0; i < nr; i++) if (!strcmp(rows[i].player, p)) { r = i; break; }
        if (r < 0 && nr < 512) {
            r = nr++;
            memset(&rows[r], 0, sizeof rows[r]);
            snprintf(rows[r].player, sizeof rows[r].player, "%s", p);
            snprintf(rows[r].participant, sizeof rows[r].participant, "%s", part[0] ? part : "human");
            snprintf(rows[r].model, sizeof rows[r].model, "%s", model);
        }
        if (r >= 0) { rows[r].points += pts; rows[r].quests++; }
        if (secs >= 0) {
            int k = -1;
            for (int i = 0; i < nf; i++) if (!strcmp(fast[i].quest, q)) { k = i; break; }
            if (k < 0 && nf < DQ_MAX) { k = nf++; snprintf(fast[k].quest, sizeof fast[k].quest, "%s", q); fast[k].secs = -1; }
            if (k >= 0 && (fast[k].secs < 0 || secs < fast[k].secs)) {
                fast[k].secs = secs;
                snprintf(fast[k].player, sizeof fast[k].player, "%s", p);
            }
        }
    }
    if (f) fclose(f);
    qsort(rows, (size_t)nr, sizeof rows[0], cmp_row);
    if (json) {
        printf("{\"schema\":%d,\"players\":[", DQ_SCHEMA);
        for (int i = 0; i < nr; i++) {
            if (i) putchar(',');
            printf("{\"rank\":%d,\"player\":", i + 1); js(rows[i].player);
            printf(",\"participant\":"); js(rows[i].participant);
            printf(",\"model\":"); js(rows[i].model);
            printf(",\"points\":%d,\"quests\":%d}", rows[i].points, rows[i].quests);
        }
        printf("],\"fastest\":[");
        for (int i = 0; i < nf; i++) {
            if (i) putchar(',');
            printf("{\"quest\":"); js(fast[i].quest);
            printf(",\"player\":"); js(fast[i].player);
            printf(",\"seconds\":%d}", fast[i].secs);
        }
        printf("]}\n");
        return 0;
    }
    printf("RANK  POINTS  QUESTS  PLAYER\n");
    for (int i = 0; i < nr; i++) {
        char who[128];
        if (!strcmp(rows[i].participant, "agent"))
            snprintf(who, sizeof who, "%s  (agent%s%s)", rows[i].player, rows[i].model[0] ? ": " : "", rows[i].model);
        else snprintf(who, sizeof who, "%s", rows[i].player);
        printf("%4d  %6d  %6d  %s\n", i + 1, rows[i].points, rows[i].quests, who);
    }
    if (nf) {
        printf("\nFASTEST\n");
        for (int i = 0; i < nf; i++) printf("  %-44s %5ds  %s\n", fast[i].quest, fast[i].secs, fast[i].player);
    }
    if (!nr) printf("(no completions yet in %s)\n", L->record_path);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2 || !strcmp(argv[1], "-h") || !strcmp(argv[1], "--help")) {
        fprintf(stderr, "usage: devquest list|next|show|new|check|board [--json] [--player P] [--agent MODEL]\n"
                        "       see docs/DEVQUEST_API.md\n");
        return 1;
    }
    const char *dir = opt(argc, argv, "--dir"), *rec = opt(argc, argv, "--record");
    const char *player = opt(argc, argv, "--player"), *agent = opt(argc, argv, "--agent");
    if (!player) player = getenv("DEVQUEST_PLAYER");
    if (!player || !*player) player = getenv("USER");
    if (!agent) agent = getenv("DEVQUEST_MODEL");
    char commit[48] = "";
    FILE *g = popen("git rev-parse --short HEAD 2>/dev/null", "r");
    if (g) { if (fgets(commit, sizeof commit, g)) commit[strcspn(commit, "\n")] = 0; pclose(g); }

    static DevQuestLog L;
    dq_init(&L, dir ? dir : "quests", rec ? rec : "var/devquest/completions.jsonl", player, 0, 0);
    dq_set_identity(&L, (agent && *agent) ? "agent" : "human", agent, commit);

    const char *c = argv[1];
    int rc;
    if (!strcmp(c, "list")) rc = cmd_list(&L, argc, argv);
    else if (!strcmp(c, "next")) rc = cmd_next(&L, argc, argv);
    else if (!strcmp(c, "show")) rc = cmd_show(&L, argc, argv);
    else if (!strcmp(c, "new")) rc = cmd_new(&L, argc, argv);
    else if (!strcmp(c, "check")) rc = cmd_check(&L, argc, argv);
    else if (!strcmp(c, "board")) rc = cmd_board(&L, argc, argv);
    else { fprintf(stderr, "devquest: unknown command '%s'\n", c); rc = 1; }
    dq_free(&L);
    return rc;
}
