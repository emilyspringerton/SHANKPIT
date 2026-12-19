/* level_upload_test.c -- `make test-level-upload`: the client half of quest 36 "F1 Saves to NOCK".
 *
 * Against scripts/level_save_stub.py (IDUNA's POST /api/v1/shankpit-levels/saves stand-in; the server half is IDUNA's
 * internal/http/handlers/shankpit_levels_restore_test.go):
 *   the body is the WHOLE level: an edited box and carved bricks are in it, and it parses back as the same level;
 *   it arrives byte for byte, with the player's token;
 *   every outcome has a sentence for the screen: saved as what, not signed in, refused (with IDUNA's reason), offline.
 * Usage: level_upload_test <stub port> <dir the stub writes to> */
#include "level_upload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks = 0, failures = 0;
#define CHECK(c, m) do { checks++; if (!(c)) { printf("FAIL: %s\n", m); failures++; } else printf("PASS: %s\n", m); } while (0)

static char *slurp(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    rewind(f);
    char *b = (char *)malloc((size_t)sz + 1);
    size_t got = fread(b, 1, (size_t)sz, f);
    fclose(f);
    b[got] = 0;
    if (n) *n = got;
    return b;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s PORT DIR\n", argv[0]); return 2; }
    char url[128], bad_url[128], recv_path[512];
    snprintf(url, sizeof url, "http://127.0.0.1:%s/api/v1/shankpit-levels/saves", argv[1]);
    snprintf(bad_url, sizeof bad_url, "http://127.0.0.1:1/api/v1/shankpit-levels/saves");
    snprintf(recv_path, sizeof recv_path, "%s/received.json", argv[2]);

    static CustomLevelData lvl, back;
    CHECK(level_boxes_load_from_file("levels/starter.json", &lvl), "a checked-in level loads (levels/starter.json)");
    int n0 = lvl.count;
    /* an in-game edit (EDIT MAP places a box) and carved bricks */
    lvl.boxes[lvl.count] = lvl.boxes[0];
    lvl.boxes[lvl.count].x += 7.0f;
    lvl.boxes[lvl.count].h = 3.25f; /* the edit's signature */
    lvl.count++;
    lvl.brick_damage_count = 1;
    lvl.brick_damage[0].wall = 0; lvl.brick_damage[0].key = 5; lvl.brick_damage[0].hp = 1;

    size_t len = 0;
    char *body = level_upload_build_body(&lvl, 0, 1, &len);
    CHECK(body && strstr(body, "\"collection\":\"zombies\"") && strstr(body, "\"source_level_id\":0"), "the body names its collection and source");
    const char *lv = body ? strstr(body, "\"level\":") : NULL;
    CHECK(lv && level_boxes_parse_json(lv + 8, &back) && back.count == n0 + 1 && back.boxes[n0].h == 3.25f && back.boxes[n0].x == lvl.boxes[n0].x &&
          back.brick_damage_count == 1 && back.brick_damage[0].key == 5,
          "the whole level goes up: the edited box and the carved bricks parse back out of the body");

    LevelUploadResult r;
    level_upload_post(url, "", body, len, argv[2], &r);
    CHECK(!r.ok && strstr(r.say, "SIGN IN TO IDUNA"), "not signed in: says so, sends nothing");
    printf("  say: %s\n", r.say);

    level_upload_post(url, "good", body, len, argv[2], &r);
    printf("  say: %s\n", r.say);
    CHECK(r.ok && r.http == 201 && r.id == 42 && strcmp(r.name, "starter_20261219T000000Z") == 0, "signed in: stored, with its new id and name");
    CHECK(strcmp(r.say, "SAVED TO NOCK AS starter_20261219T000000Z (#42)") == 0, "the screen says where it went");
    size_t rn = 0;
    char *got = slurp(recv_path, &rn);
    CHECK(got && rn == len && memcmp(got, body, len) == 0, "IDUNA received the body byte for byte");
    free(got);

    level_upload_post(url, "stale", body, len, argv[2], &r);
    printf("  say: %s\n", r.say);
    CHECK(!r.ok && r.http == 401 && strstr(r.say, "SIGN-IN EXPIRED"), "refused: the screen gives IDUNA's reason");

    level_upload_post(bad_url, "good", body, len, argv[2], &r);
    printf("  say: %s\n", r.say);
    CHECK(!r.ok && strstr(r.say, "NO ANSWER"), "offline: says so");

    FILE *leftover = fopen("/dev/null", "rb"); if (leftover) fclose(leftover);
    char cfg[512]; snprintf(cfg, sizeof cfg, "%s/.f1_save.cfg", argv[2]);
    FILE *c = fopen(cfg, "rb");
    CHECK(c == NULL, "the token file is gone after the request");
    if (c) fclose(c);
    free(body);

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
