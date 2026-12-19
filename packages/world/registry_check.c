/* registry_check.c -- the live checks for BIG_O quests 35 and 36, against the real registry (okemily.com).
 *
 *   registry_check restore   `make check-registry` (quest 35 "Bring the Maps Home"): the live registry lists nextown and
 *                            LAB, and the game's own ZOMBIES lookup (level_boxes_find_zombies_level, what the lobby calls)
 *                            loads nextown from the LIVE registry, not the baked copy or the file.
 *   registry_check save      `make check-level-save` (quest 36 "F1 Saves to NOCK"), needs IDUNA_TOKEN (a signed-in
 *                            player's token): change the level the sandbox plays (one new box, one carved brick), save it
 *                            the way F1 does (level_upload.h), then open the saved level from the registry as NOCK and
 *                            the game do (GET .../export) and find the change. The saved level stays in the registry as a
 *                            worked example (SHANKPIT/CLAUDE.md "Level Registry Doubles as Living Documentation"). */
#include "level_upload.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int checks = 0, failures = 0;
#define CHECK(c, m) do { checks++; if (!(c)) { printf("FAIL: %s\n", m); failures++; } else printf("PASS: %s\n", m); } while (0)

static int listed(const LevelRegistryEntry *e, int n, const char *name, int *id) {
    for (int i = 0; i < n; i++)
        if (strcmp(e[i].name, name) == 0) { if (id) *id = e[i].id; return 1; }
    return 0;
}

static int restore_check(void) {
    static LevelRegistryEntry e[LEVEL_REGISTRY_MAX_ENTRIES];
    static CustomLevelData lvl;
    int nid = 0, lid = 0;
    level_boxes_set_live_download(1);
    int n = level_boxes_fetch_registry_list(e, LEVEL_REGISTRY_MAX_ENTRIES);
    printf("  live registry: %d levels (%s)\n", n, level_boxes_list_live ? "live" : "NOT live: the baked table answered");
    CHECK(level_boxes_list_live && listed(e, n, "nextown", &nid), "the live registry lists nextown");
    CHECK(level_boxes_list_live && listed(e, n, "LAB", &lid), "the live registry lists LAB");
    CHECK(nid > 0 && level_boxes_fetch_export(nid, &lvl) && lvl.source_live && strcmp(lvl.name, "nextown") == 0,
          "nextown's export comes from the live registry");
    const char *where = "none";
    level_boxes_set_live_download(0); /* the game's default setting: the ZOMBIES lookup must still go live */
    int ok = level_boxes_find_zombies_level(&lvl, &where);
    printf("  ZOMBIES loads '%s' (#%d, %d boxes) from %s\n", ok ? lvl.name : "-", lvl.source_id, lvl.count, where);
    CHECK(ok && strcmp(where, "live zombies default") == 0 && lvl.source_live && strncmp(lvl.name, "nextown", 7) == 0,
          "the ZOMBIES sandbox loads nextown from the live registry (its zombies default), not the baked copy");
    printf("%d checks, %d failures", checks, failures);
    if (!failures) printf(" -- quest bigo.620 can be claimed (with REFLUX 3376 from the lobby)");
    printf("\n");
    return failures ? 1 : 0;
}

static int save_check(void) {
    const char *token = getenv("IDUNA_TOKEN");
    if (!token || !*token) {
        printf("check-level-save needs IDUNA_TOKEN: a signed-in player's IDUNA token (sign in in the lobby with LOGIN IDUNA,\n"
               "or at https://okemily.com/api/v1/auth/sso/login), e.g. IDUNA_TOKEN=... make check-level-save\n");
        return 1;
    }
    static CustomLevelData lvl, back;
    const char *where = "none";
    CHECK(level_boxes_find_zombies_level(&lvl, &where) && lvl.count > 0 && lvl.count < LEVEL_BOXES_MAX,
          "load the level the ZOMBIES sandbox plays");
    printf("  editing '%s' from %s (%d boxes)\n", lvl.name, where, lvl.count);
    int n0 = lvl.count;
    lvl.boxes[n0] = lvl.boxes[0];
    lvl.boxes[n0].x = 7.5f; lvl.boxes[n0].z = -7.5f; lvl.boxes[n0].h = 3.25f; /* the change, findable by shape */
    lvl.count++;
    lvl.brick_damage_count = 1;
    lvl.brick_damage[0].wall = 0; lvl.brick_damage[0].key = 7; lvl.brick_damage[0].hp = 1;
    size_t len = 0;
    char *body = level_upload_build_body(&lvl, lvl.source_live ? lvl.source_id : 0, 1, &len);
    LevelUploadResult r;
    const char *url = getenv("SHANKPIT_LEVEL_SAVES_URL");
    level_upload_post(url && *url ? url : LEVEL_UPLOAD_URL, token, body ? body : "", len, ".", &r);
    free(body);
    printf("  F1 says: %s\n", r.say);
    CHECK(r.ok && r.id > 0, "F1's save is stored as a new registry level");
    level_boxes_set_live_download(1);
    level_boxes_list_live = 1; /* r.id is a live id */
    int got = r.ok && level_boxes_fetch_export(r.id, &back);
    int found = 0;
    for (int i = 0; got && i < back.count; i++)
        if (back.boxes[i].h == 3.25f && back.boxes[i].x == 7.5f && back.boxes[i].z == -7.5f) found = 1;
    CHECK(got && back.source_live && found && back.count == n0 + 1, "opened from the registry, the saved level has the change");
    CHECK(got && back.brick_damage_count == 1 && back.brick_damage[0].key == 7, "and the carved brick");
    printf("%d checks, %d failures", checks, failures);
    if (!failures) printf(" -- quest bigo.630 can be claimed (with REFLUX 3377 from the lobby's F1)");
    printf("\n");
    return failures ? 1 : 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "save") == 0) return save_check();
    return restore_check();
}
