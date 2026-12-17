/* packages/labterm/labterm_test.c -- the LAB terminal end to end: PARENA's nk_term (apps/netkit/nkterm.wasm, run by
 * wasm3) on a real PTY, driving a real /bin/sh, vim and make. Asserts on what the terminal shows (read back out of
 * the module's own grid) and on the files those programs leave behind.
 *   make test-labterm
 */
#define _XOPEN_SOURCE 700
#define _DEFAULT_SOURCE
#include "labterm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (c) printf("ok:   " __VA_ARGS__); else { fails++; printf("FAIL: " __VA_ARGS__); } printf("\n"); } while (0)

static uint8_t *slurp(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = (uint8_t *)malloc((size_t)len);
    if (b && fread(b, 1, (size_t)len, f) != (size_t)len) { free(b); b = NULL; }
    fclose(f);
    *n = (size_t)len;
    return b;
}

static double now_s(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec / 1e9; }

/* pump until `needle` is on screen (or the shell exits / time runs out) */
static int wait_for(LabTerm *t, const char *needle, double secs) {
    static char screen[LT_ROWS * (LT_COLS + 2) + 1];
    double end = now_s() + secs;
    while (now_s() < end) {
        int r = lt_pump(t);
        lt_screen_text(t, screen, sizeof screen);
        if (strstr(screen, needle)) return 1;
        if (r < 0) return 0;
        if (r == 0) usleep(5000);
    }
    fprintf(stderr, "--- screen while waiting for \"%s\" ---\n%s---\n", needle, screen);
    return 0;
}

static void settle(LabTerm *t, double secs) {
    double end = now_s() + secs;
    while (now_s() < end) { if (lt_pump(t) <= 0) usleep(5000); }
}

int main(void) {
    size_t wl = 0;
    uint8_t *wasm = slurp("apps/netkit/nkterm.wasm", &wl);
    if (!wasm) { printf("FAIL: apps/netkit/nkterm.wasm missing (run from the SHANKPIT root)\n"); return 1; }

    char dir[] = "/tmp/labterm_test_XXXXXX";
    if (!mkdtemp(dir)) { perror("mkdtemp"); return 1; }
    char envterm[] = "TERM=xterm", envhome[300], envpath[] = "PATH=/usr/local/bin:/usr/bin:/bin", envps1[] = "PS1=lab$ ",
         envlc[] = "LC_ALL=C";
    snprintf(envhome, sizeof envhome, "HOME=%s", dir);
    char *envp[] = { envterm, envhome, envpath, envps1, envlc, NULL };

    /* 1. a shell: output, cursor position, and a reply (the cursor report) going back through the PTY */
    {
        LabTerm t;
        char sh[] = "/bin/sh", i[] = "-i";
        char *argv[] = { sh, i, NULL };
        int ok = lt_open(&t, wasm, wl, argv, envp, dir) == 0;
        CHECK(ok, "nkterm.wasm loads in wasm3 and /bin/sh starts on a PTY%s%s", ok ? "" : ": ", ok ? "" : t.err);
        if (!ok) return 1;
        CHECK(wait_for(&t, "lab$", 5), "the prompt appears");
        lt_text(&t, "stty size; echo \"$TERM\"; printf 'a\\033[5;10Hxyz\\n'\r");
        CHECK(wait_for(&t, "34 100", 5), "the shell sees a 34x100 terminal (stty size)");
        CHECK(wait_for(&t, "xterm", 5), "TERM=xterm reaches the shell");
        char row[LT_COLS + 1];
        settle(&t, 0.3);
        lt_row_text(&t, 4, row, sizeof row);
        CHECK(strncmp(row, "         xyz", 12) == 0, "CSI 5;10H moves the cursor: row 5 reads \"%s\"", row);
        /* the terminal must answer a cursor-position request: `read` it back out of the shell */
        lt_text(&t, "clear; stty -icanon -echo; printf '\\033[6n'; dd bs=1 count=6 2>/dev/null | od -c | head -1; stty sane\r");
        CHECK(wait_for(&t, "033   [   1   ;   1   R", 5), "a cursor report (CSI 6n) goes back to the program");
        lt_text(&t, "exit 3\r");
        double end = now_s() + 5;
        while (!t.exited && now_s() < end) { lt_pump(&t); usleep(5000); }
        CHECK(t.exited && t.exit_status == 3, "the shell exits and its status is reported (%d)", t.exit_status);
        lt_close(&t);
    }

    /* 2. vim: full-screen, then an edit saved to disk */
    {
        LabTerm t;
        char sh[] = "/bin/sh", i[] = "-i";
        char *argv[] = { sh, i, NULL };
        lt_open(&t, wasm, wl, argv, envp, dir);
        wait_for(&t, "lab$", 5);
        lt_text(&t, "vim -u NONE -N -i NONE notes.txt\r");
        CHECK(wait_for(&t, "\"notes.txt\" [New]", 8), "vim starts full screen on the PARENA terminal");
        lt_text(&t, "ihello from the lab");
        lt_key(&t, LT_KEY_ENTER, 0);
        lt_text(&t, "second linX");
        lt_key(&t, LT_KEY_BACKSPACE, 0);
        lt_text(&t, "e");
        lt_key(&t, LT_KEY_ESC, 0);
        lt_key(&t, LT_KEY_UP, 0);
        lt_text(&t, "A!");
        lt_key(&t, LT_KEY_ESC, 0);
        CHECK(wait_for(&t, "hello from the lab!", 5), "typing, Enter, Backspace, Esc and an arrow key all reach vim");
        lt_text(&t, ":wq\r");
        CHECK(wait_for(&t, "lab$", 5), "vim writes and quits back to the shell");
        char path[400], buf[200] = {0};
        snprintf(path, sizeof path, "%s/notes.txt", dir);
        FILE *f = fopen(path, "r");
        size_t n = f ? fread(buf, 1, sizeof buf - 1, f) : 0;
        if (f) fclose(f);
        buf[n] = 0;
        CHECK(strcmp(buf, "hello from the lab!\nsecond line\n") == 0, "the file vim saved is exactly what was typed");

        /* 3. make: a Makefile written in the terminal, built in the terminal */
        lt_text(&t, "printf 'hi: hi.c\\n\\tcc -o hi hi.c\\n' > Makefile; printf 'int main(void){return 7;}\\n' > hi.c\r");
        lt_text(&t, "make && ./hi; echo \"exit=$?\"\r");
        CHECK(wait_for(&t, "exit=7", 20), "make builds a program and it runs, all inside the terminal");
        lt_close(&t);
        CHECK(t.pid == 0 && t.inst == NULL, "lt_close stops the shell and frees the module");
    }

    /* 4. rendering: the module paints its own framebuffer, and only when something changed */
    {
        LabTerm t;
        char sh[] = "/bin/sh", i[] = "-i";
        char *argv[] = { sh, i, NULL };
        lt_open(&t, wasm, wl, argv, envp, dir);
        wait_for(&t, "lab$", 5);
        const uint8_t *fb = lt_render(&t);
        int lit = 0;
        for (int p = 0; fb && p < LT_FB_W * LT_FB_H; p += 7) lit += fb[p * 4] > 150;
        CHECK(fb != NULL && lit > 10, "term_render paints the 800x544 framebuffer (%d bright samples)", lit);
        CHECK(lt_render(&t) == NULL, "nothing changed, so nothing is repainted");
        lt_close(&t);
    }

    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf %s", dir);
    if (system(cmd) != 0) fprintf(stderr, "note: could not remove %s\n", dir);
    free(wasm);
    printf("%s (%d/%d)\n", fails ? "FAILED" : "ALL PASS", checks - fails, checks);
    return fails ? 1 : 0;
}
