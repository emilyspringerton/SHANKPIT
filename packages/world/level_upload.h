/* level_upload.h -- F1 saves the level being played to NOCK (BIG_O quest 36 "F1 Saves to NOCK", 2026-12-19).
 *
 * The whole level goes up, not only its brick damage: the client writes the level exactly as it holds it
 * (level_boxes_write_json -- the same complete file EDIT MAP's F6 writes, edits and carved bricks included) and POSTs
 * it to IDUNA's POST /api/v1/shankpit-levels/saves as the signed-in player. IDUNA stores it as a NEW registry level
 * "<name>_<UTC second>" owned by that player, so a level loaded from the live registry, the baked copy or a file can
 * all be saved the same way, and nothing anyone else made is ever overwritten.
 *
 * Every outcome is a sentence for the screen (LevelUploadResult.say): saved as what, or why not. The token never
 * appears on a command line: it goes to curl in a config file next to the request (0600 where the OS has it), deleted
 * as soon as curl returns. */
#ifndef SHANKPIT_LEVEL_UPLOAD_H
#define SHANKPIT_LEVEL_UPLOAD_H

#include "level_boxes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

#define LEVEL_UPLOAD_URL LEVEL_REGISTRY_BASE_URL "/saves"

typedef struct {
    int ok;          /* 1 = stored as a new registry level */
    int http;        /* HTTP status, 0 = no answer */
    int id;          /* the new level's registry id */
    char name[96];   /* the new level's name */
    char say[160];   /* what to show the player */
} LevelUploadResult;

/* The request body: {"source_level_id":N,"collection":"levels"|"zombies","level":<the level file>}. Caller frees. */
static inline char *level_upload_build_body(const CustomLevelData *lvl, int source_id, int zombies, size_t *len_out) {
    FILE *t = tmpfile();
    if (!t) return NULL;
    fprintf(t, "{\"source_level_id\":%d,\"collection\":\"%s\",\"level\":", source_id > 0 ? source_id : 0,
            zombies ? "zombies" : "levels");
    level_boxes_write_json(t, lvl);
    fprintf(t, "}\n");
    long n = ftell(t);
    if (n <= 0 || ferror(t)) { fclose(t); return NULL; }
    char *b = (char *)malloc((size_t)n + 1);
    if (!b) { fclose(t); return NULL; }
    rewind(t);
    size_t got = fread(b, 1, (size_t)n, t);
    fclose(t);
    b[got] = 0;
    if (len_out) *len_out = got;
    return b;
}

/* a JSON string value after "key": in [s, s+n) into out (no escapes expected in names/errors we show) */
static inline int level_upload_json_str(const char *s, const char *key, char *out, size_t cap) {
    char pat[48];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(s, pat);
    if (!p) return 0;
    p = strchr(p + strlen(pat), ':');
    if (!p) return 0;
    while (*++p == ' ') {}
    if (*p != '"') return 0;
    p++;
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < cap) {
        if (*p == '\\' && p[1]) p++;
        out[i++] = *p++;
    }
    out[i] = 0;
    return 1;
}

static inline void level_upload_upper(char *s) {
    for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 32);
}

/* POST body to url as the player holding token. dir is a writable directory for the two short-lived request files. */
static inline void level_upload_post(const char *url, const char *token, const char *body, size_t len, const char *dir,
                                     LevelUploadResult *r) {
    memset(r, 0, sizeof *r);
    if (!token || !token[0]) {
        snprintf(r->say, sizeof r->say, "NOT SAVED: SIGN IN TO IDUNA FIRST (LOBBY: LOGIN IDUNA)");
        return;
    }
    if (strchr(token, '"') || strchr(token, '\n') || strchr(url, '"')) {
        snprintf(r->say, sizeof r->say, "NOT SAVED: BAD SIGN-IN TOKEN, SIGN IN AGAIN");
        return;
    }
    char cfg[512], resp[512], code[512], cmd[1700];
    snprintf(cfg, sizeof cfg, "%s/.f1_save.cfg", dir);
    snprintf(resp, sizeof resp, "%s/.f1_save.resp", dir);
    snprintf(code, sizeof code, "%s/.f1_save.code", dir);
    FILE *c = fopen(cfg, "wb");
    if (!c) {
        snprintf(r->say, sizeof r->say, "NOT SAVED: CANNOT WRITE %s", dir);
        return;
    }
#ifndef _WIN32
    chmod(cfg, 0600);
#endif
    fprintf(c, "silent\nmax-time = 20\nrequest = \"POST\"\nurl = \"%s\"\nheader = \"Authorization: Bearer %s\"\n"
               "header = \"Content-Type: application/json\"\noutput = \"%s\"\nwrite-out = \"%%{http_code}\"\n",
            url, token, resp);
    fclose(c);
    remove(resp);
    snprintf(cmd, sizeof cmd, "curl -K \"%s\" --data-binary @- > \"%s\"", cfg, code);
    FILE *p = level_boxes_popen_write(cmd);
    if (!p) {
        remove(cfg);
        snprintf(r->say, sizeof r->say, "NOT SAVED: COULD NOT RUN CURL");
        return;
    }
    fwrite(body, 1, len, p);
    LEVEL_BOXES_PCLOSE(p);
    remove(cfg);

    FILE *cf = fopen(code, "rb");
    if (cf) { if (fscanf(cf, "%d", &r->http) != 1) r->http = 0; fclose(cf); }
    remove(code);
    char text[2048] = "";
    FILE *rf = fopen(resp, "rb");
    if (rf) { size_t n = fread(text, 1, sizeof text - 1, rf); text[n] = 0; fclose(rf); }
    remove(resp);

    char err[128] = "";
    level_upload_json_str(text, "error", err, sizeof err);
    level_upload_upper(err);
    if (r->http == 201) {
        const char *ip = strstr(text, "\"id\"");
        if (ip && (ip = strchr(ip, ':'))) r->id = atoi(ip + 1);
        level_upload_json_str(text, "name", r->name, sizeof r->name);
        r->ok = r->id > 0;
        if (r->ok) snprintf(r->say, sizeof r->say, "SAVED TO NOCK AS %s (#%d)", r->name, r->id);
        else snprintf(r->say, sizeof r->say, "NOT SAVED: IDUNA ANSWERED WITHOUT A LEVEL ID");
    } else if (r->http == 200 && strstr(text, "\"duplicate\"")) {
        snprintf(r->say, sizeof r->say, "NOTHING NEW: ALREADY SAVED THIS SECOND");
    } else if (r->http == 0) {
        snprintf(r->say, sizeof r->say, "NOT SAVED: NO ANSWER FROM IDUNA (OFFLINE?)");
    } else {
        snprintf(r->say, sizeof r->say, "NOT SAVED (%d): %.120s", r->http, err[0] ? err : "IDUNA REFUSED THE LEVEL");
    }
}

#endif
