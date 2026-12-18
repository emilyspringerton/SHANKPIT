/* devquest_test.c -- the quest engine headless (make test-devquest). Real files in a temp folder, the real REFLUX
 * log, the real completion record. */
#include "devquest.h"
#include "../reflux/reflux_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fails++; printf("FAIL: %s\n", msg); } else printf("ok:   %s\n", msg); } while (0)

static void write_file(const char *dir, const char *name, const char *text) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "wb");
    fputs(text, f);
    fclose(f);
}

static int count_lines(const char *path) {
    FILE *f = fopen(path, "rb");
    int n = 0, c;
    if (!f) return 0;
    while ((c = fgetc(f)) != EOF) n += c == '\n';
    fclose(f);
    return n;
}

static int count_action(int type) {
    int n = 0;
    for (int i = 0; i < reflux_host_log_size(); i++) n += reflux_host_action_type_at(i) == type;
    return n;
}

int main(void) {
    char dir[] = "/tmp/devquest_test_XXXXXX";
    if (!mkdtemp(dir)) { perror("mkdtemp"); return 1; }
    char rec[600];
    snprintf(rec, sizeof rec, "%s/var/completions.jsonl", dir);

    write_file(dir, "a.quest", "id: t.a\ntitle: First\nworld: test\nkind: learn\norder: 1\nevent: 9001\n---\nBody A\n");
    write_file(dir, "b.quest", "id: t.b\ntitle: Second\nworld: test\norder: 2\nrequires: t.a\nevent: 9002\nevent_a: 7\n---\n");
    write_file(dir, "c.quest", "id: t.c\nworld: test\norder: 3\nkind: feature\nevent: 9003\nwired: no\npoints: 250\n---\n");
    write_file(dir, "d.quest", "id: t.d\nworld: test\norder: 4\nkind: bug\ncheck: true\n---\n");
    write_file(dir, "r.quest", "id: t.r\nworld: test\norder: 5\nrequires: t.a, t.b\nevent: 9006\n---\n");
    write_file(dir, "notes.txt", "id: not.a.quest\n");

    reflux_host_reset();
    DevQuestLog L;
    int n = dq_init(&L, dir, rec, "tester", 1, 1000);
    dq_set_identity(&L, "agent", "test-model", "abc123");
    CHECK(n == 5, "loads exactly the five .quest files");
    CHECK(dq_find(&L, "t.a") == 0 && dq_find(&L, "t.d") == 3, "sorted by world then order");
    CHECK(L.q[0].body && strstr(L.q[0].body, "Body A"), "body text after --- is kept");
    CHECK(L.q[0].status == DQ_ACTIVE && L.q[1].status == DQ_LOCKED, "requires: locks the second quest");
    CHECK(L.q[2].status == DQ_UNWIRED, "wired: no marks the quest unwired");
    CHECK(L.q[2].points == 250 && L.q[0].points == 10 && L.q[3].points == 50, "points: explicit, and the kind defaults");
    CHECK(dq_current(&L) == 0, "the tracker shows the first active quest");

    reflux_host_dispatch(9001, 0, 0, 0);
    dq_tick(&L, 4000);
    CHECK(L.q[0].status == DQ_DONE, "its REFLUX event completes the quest");
    CHECK(L.q[0].done_secs == 3, "elapsed time is measured from when it became active");
    CHECK(L.q[1].status == DQ_ACTIVE, "completing it unlocks the quest that requires it");
    CHECK(L.q[4].status == DQ_LOCKED, "requires: a, b stays locked while only a is done");
    CHECK(count_action(REFLUX_ACTION_QUEST_COMPLETED) == 1, "completion dispatches QUEST_COMPLETED");
    CHECK(count_action(REFLUX_ACTION_QUEST_STARTED) == 3, "QUEST_STARTED for the two active at boot and the one just unlocked");
    CHECK(strstr(L.toast, "First") != NULL, "a completion toast names the quest");

    reflux_host_dispatch(9002, 3, 0, 0);
    dq_tick(&L, 4100);
    CHECK(L.q[1].status == DQ_ACTIVE, "event_a filters: the wrong payload does not complete");
    reflux_host_dispatch(9002, 7, 0, 0);
    dq_tick(&L, 4200);
    CHECK(L.q[1].status == DQ_DONE, "the right payload does");
    CHECK(L.q[4].status == DQ_ACTIVE, "requires: a, b unlocks once both are done");

    reflux_host_dispatch(9003, 0, 0, 0);
    dq_tick(&L, 4300);
    CHECK(L.q[2].status == DQ_DONE, "an unwired quest completes once somebody wires its event");

    CHECK(dq_complete(&L, 3, 4400, "check") == 1 && dq_complete(&L, 3, 4500, "check") == 0, "completes once only");
    CHECK(count_lines(rec) == 4, "one record line per completion");

    FILE *f = fopen(rec, "rb");
    char line[1024] = "";
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    CHECK(strstr(line, "\"schema\":1") && strstr(line, "\"quest\":\"t.a\"") && strstr(line, "\"player\":\"tester\"") &&
          strstr(line, "\"participant\":\"agent\"") && strstr(line, "\"model\":\"test-model\"") &&
          strstr(line, "\"points\":10") && strstr(line, "\"commit\":\"abc123\""), "the record carries the v1 fields");

    /* publishing: a new file appears while running */
    write_file(dir, "e.quest", "id: t.e\nworld: test\norder: 5\nevent: 9005\n---\n");
    dq_tick(&L, 5000); /* < 2 s since the last scan: not yet */
    CHECK(dq_find(&L, "t.e") < 0, "the folder is not rescanned every frame");
    dq_tick(&L, 7000);
    int e = dq_find(&L, "t.e");
    CHECK(e >= 0 && L.q[e].published && L.q[e].status == DQ_ACTIVE, "a published quest appears within 2 s, active");
    CHECK(count_action(REFLUX_ACTION_QUEST_PUBLISHED) == 1, "publishing dispatches QUEST_PUBLISHED");
    dq_free(&L);

    /* a new session: progress comes back from the record, per player */
    DevQuestLog M;
    dq_init(&M, dir, rec, "tester", 0, 0);
    CHECK(M.q[dq_find(&M, "t.b")].status == DQ_DONE && M.q[dq_find(&M, "t.e")].status == DQ_ACTIVE,
          "progress reloads from the completion record");
    dq_free(&M);
    dq_init(&M, dir, rec, "someone-else", 0, 0);
    CHECK(dq_count(&M, DQ_DONE) == 0, "another player starts fresh");
    dq_free(&M);

    /* repeat: a -- one credit per distinct payload (quest 13, one per new fighter) */
    {
        char dir2[] = "/tmp/devquest_rep_XXXXXX";
        char rec2[600];
        if (!mkdtemp(dir2)) { perror("mkdtemp"); return 1; }
        snprintf(rec2, sizeof rec2, "%s/var/completions.jsonl", dir2);
        write_file(dir2, "r.quest", "id: t.rep\nworld: test\norder: 1\nkind: feature\nevent: 9100\nrepeat: a\n---\n");
        write_file(dir2, "s.quest", "id: t.after\nworld: test\norder: 2\nrequires: t.rep\nevent: 9101\n---\n");
        reflux_host_reset();
        DevQuestLog R;
        dq_init(&R, dir2, rec2, "tester", 1, 1000);
        CHECK(R.q[0].repeat_a == 1, "repeat: a parses");
        reflux_host_dispatch(9100, 10, 0, 0);
        dq_tick(&R, 1100);
        CHECK(R.q[0].status == DQ_DONE && R.q[1].status == DQ_ACTIVE, "the first payload completes it and unlocks what requires it");
        reflux_host_dispatch(9100, 10, 0, 0);
        dq_tick(&R, 1200);
        CHECK(count_lines(rec2) == 1, "the same payload again is not another completion");
        reflux_host_dispatch(9100, 11, 0, 0);
        dq_tick(&R, 1300);
        CHECK(count_lines(rec2) == 2 && strstr(R.toast, "AGAIN") != NULL, "a new payload completes it again");
        FILE *rf = fopen(rec2, "rb");
        char l1[1024] = "", l2[1024] = "";
        if (rf) { if (!fgets(l1, sizeof l1, rf)) l1[0] = 0; if (!fgets(l2, sizeof l2, rf)) l2[0] = 0; fclose(rf); }
        CHECK(strstr(l1, "\"a\":10") && strstr(l2, "\"a\":11"), "each record line carries its payload a");
        dq_free(&R);
        dq_init(&R, dir2, rec2, "tester", 1, 2000);
        CHECK(R.q[0].status == DQ_DONE && R.q[0].nreps == 2, "the credited payloads reload from the record");
        reflux_host_dispatch(9100, 11, 0, 0);
        dq_tick(&R, 2100);
        CHECK(count_lines(rec2) == 2, "and a reloaded payload is not credited twice");
        dq_free(&R);
    }

    char path[600];
    CHECK(dq_write_template(dir, "t.new", "New one", "test", "feature", 42, "me", path, sizeof path) == 1, "template written");
    CHECK(dq_write_template(dir, "t.new", "New one", "test", "feature", 42, "me", path, sizeof path) == 0, "never overwrites");
    DevQuest q;
    CHECK(dq_parse_file(path, &q) && q.event == 42 && !strcmp(q.author, "me") && q.points == 100, "the template parses");
    free(q.body);

    char cmd[700];
    snprintf(cmd, sizeof cmd, "rm -rf %s", dir);
    if (system(cmd) != 0) printf("(could not remove %s)\n", dir);
    printf(fails ? "\n%d FAILED\n" : "\nall devquest checks pass\n", fails);
    return fails ? 1 : 0;
}
