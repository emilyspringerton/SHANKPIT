/* packages/labterm/labterm.c -- see labterm.h. Plumbing between a PTY and PARENA's nk_term (wasm). */
#if !defined(_WIN32) && !defined(_XOPEN_SOURCE)
#define _XOPEN_SOURCE 600      /* posix_openpt, grantpt, unlockpt, ptsname */
#endif
#if !defined(_WIN32) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE        /* TIOCSCTTY, TIOCSWINSZ, killpg on glibc */
#endif
#include "labterm.h"
#include "../wasm_host/wasm_host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#endif

enum { F_INIT, F_FEED, F_KEY, F_RENDER, F_SCROLL, F_CELL, F_GLYPH, F_ROW, F_COL, F_VIEW };
static const char *const FN_NAME[10] = { "term_init", "term_feed", "term_key", "term_render", "term_scroll",
                                         "term_cell", "term_glyph_cp", "term_row", "term_col", "term_view" };
static const char *const FN_SIG[10]  = { "v()", "i(i)", "i(ii)", "i()", "v(i)", "i(ii)", "i(i)", "i()", "i()", "i()" };

static int call(LabTerm *t, int f, const int32_t *a, int n, int32_t *ret) {
    char msg[120];
    if (!t->inst || !t->fn[f]) return -1;
    if (wh_call_i32((wh_func *)t->fn[f], a, n, ret, msg, sizeof msg) != WH_OK) {
        snprintf(t->err, sizeof t->err, "terminal module: %s", msg);
        return -1;
    }
    return 0;
}

static int32_t get_addr(LabTerm *t, const char *name) {
    wh_func f; int32_t v = -1; char msg[120];
    if (wh_lookup((wh_instance *)t->inst, name, "i()", &f, msg, sizeof msg) != WH_OK) return -1;
    if (wh_call_i32(&f, NULL, 0, &v, msg, sizeof msg) != WH_OK) return -1;
    return v;
}

static uint8_t *mem(LabTerm *t, uint32_t addr, uint32_t len) {
    uint32_t size = 0;
    uint8_t *m = wh_memory((wh_instance *)t->inst, &size);
    if (!m || addr > size || len > size - addr) return NULL;
    return m + addr;
}

int lt_write(LabTerm *t, const void *bytes, size_t n) {
#ifdef _WIN32
    (void)t; (void)bytes; (void)n; return -1;
#else
    const char *p = (const char *)bytes;
    size_t done = 0;
    if (t->master_fd < 0) return -1;
    while (done < n) {
        ssize_t w = write(t->master_fd, p + done, n - done);
        if (w > 0) { done += (size_t)w; continue; }
        if (w < 0 && errno == EINTR) continue;
        if (w < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) { usleep(1000); continue; }
        return -1;
    }
    return (int)done;
#endif
}

/* bytes the module left at OUT go to the shell */
static void flush_out(LabTerm *t, int32_t n) {
    if (n <= 0) return;
    uint8_t *o = mem(t, t->out_addr, (uint32_t)n);
    if (o) lt_write(t, o, (size_t)n);
}

int lt_open(LabTerm *t, const uint8_t *wasm, size_t wasm_len, char *const argv[], char *const envp[], const char *cwd) {
    memset(t, 0, sizeof *t);
    t->master_fd = -1;
    char msg[160];
    wh_instance *inst = NULL;
    if (wh_instantiate(wasm, wasm_len, NULL, 0, 0, &inst, msg, sizeof msg) != WH_OK) {
        snprintf(t->err, sizeof t->err, "terminal module did not load: %s", msg);
        return -1;
    }
    t->inst = inst;
    for (int i = 0; i < 10; i++) {
        wh_func *f = (wh_func *)calloc(1, sizeof *f);
        if (!f || wh_lookup(inst, FN_NAME[i], FN_SIG[i], f, msg, sizeof msg) != WH_OK) {
            free(f);
            snprintf(t->err, sizeof t->err, "terminal module: %s", msg);
            lt_close(t);
            return -1;
        }
        t->fn[i] = f;
    }
    int32_t in = get_addr(t, "term_in_addr"), out = get_addr(t, "term_out_addr"), fb = get_addr(t, "term_fb_addr");
    if (in < 0 || out < 0 || fb < 0 || !mem(t, (uint32_t)fb, LT_FB_W * LT_FB_H * 4)) {
        snprintf(t->err, sizeof t->err, "terminal module: its memory map is not the one nk_term.prn documents");
        lt_close(t);
        return -1;
    }
    t->in_addr = (uint32_t)in; t->out_addr = (uint32_t)out; t->fb_addr = (uint32_t)fb;
    if (call(t, F_INIT, NULL, 0, NULL) != 0) { lt_close(t); return -1; }

#ifdef _WIN32
    (void)argv; (void)envp; (void)cwd;
    snprintf(t->err, sizeof t->err, "the LAB terminal needs a PTY: Linux and macOS only for now");
    lt_close(t);
    return -1;
#else
    int m = posix_openpt(O_RDWR | O_NOCTTY);
    if (m < 0 || grantpt(m) != 0 || unlockpt(m) != 0) {
        snprintf(t->err, sizeof t->err, "no PTY: %s", strerror(errno));
        if (m >= 0) close(m);
        lt_close(t);
        return -1;
    }
    char slave[128];
    const char *sn = ptsname(m);
    snprintf(slave, sizeof slave, "%s", sn ? sn : "");
    struct winsize ws;
    memset(&ws, 0, sizeof ws);
    ws.ws_row = LT_ROWS; ws.ws_col = LT_COLS; ws.ws_xpixel = LT_FB_W; ws.ws_ypixel = LT_FB_H;
    pid_t pid = fork();
    if (pid < 0) {
        snprintf(t->err, sizeof t->err, "fork: %s", strerror(errno));
        close(m); lt_close(t); return -1;
    }
    if (pid == 0) {
        setsid();
        int s = open(slave, O_RDWR);
        if (s < 0) _exit(126);
#ifdef TIOCSCTTY
        ioctl(s, TIOCSCTTY, 0);
#endif
        ioctl(s, TIOCSWINSZ, &ws);
        dup2(s, 0); dup2(s, 1); dup2(s, 2);
        if (s > 2) close(s);
        close(m);
        for (int sig = 1; sig < 32; sig++) signal(sig, SIG_DFL);   /* the game ignores some; the shell must not */
        if (cwd && chdir(cwd) != 0) { fprintf(stderr, "labterm: cannot cd to %s\n", cwd); _exit(126); }
        if (envp) execve(argv[0], argv, envp); else execv(argv[0], argv);
        fprintf(stderr, "labterm: cannot run %s: %s\n", argv[0], strerror(errno));
        _exit(127);
    }
    fcntl(m, F_SETFL, fcntl(m, F_GETFL) | O_NONBLOCK);
    fcntl(m, F_SETFD, FD_CLOEXEC);
    t->master_fd = m;
    t->pid = (long)pid;
    return 0;
#endif
}

int lt_pump(LabTerm *t) {
#ifdef _WIN32
    (void)t; return -1;
#else
    if (t->master_fd < 0) return t->exited ? -1 : 0;
    int moved = 0;
    uint8_t buf[16384];
    for (int rounds = 0; rounds < 8; rounds++) {          /* at most 128 KiB a frame: a runaway `yes` cannot stall the game */
        ssize_t n = read(t->master_fd, buf, sizeof buf);
        if (n > 0) {
            uint8_t *in = mem(t, t->in_addr, (uint32_t)n);
            int32_t args[1] = { (int32_t)n }, reply = 0;
            if (!in) break;
            memcpy(in, buf, (size_t)n);
            if (call(t, F_FEED, args, 1, &reply) != 0) return -1;
            flush_out(t, reply);
            moved += (int)n;
            t->bytes_in += (unsigned long)n;
            continue;
        }
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
        /* EOF or EIO: every holder of the slave side is gone */
        close(t->master_fd);
        t->master_fd = -1;
        break;
    }
    if (t->pid > 0) {
        int st = 0;
        pid_t r = waitpid((pid_t)t->pid, &st, WNOHANG);
        if (r == (pid_t)t->pid) {
            t->exited = 1;
            t->exit_status = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + (WIFSIGNALED(st) ? WTERMSIG(st) : 0);
            t->pid = 0;
        }
    }
    if (moved) return moved;
    return (t->exited && t->master_fd < 0) ? -1 : 0;
#endif
}

int lt_key(LabTerm *t, int code, int mods) {
    int32_t a[2] = { code, mods }, n = 0;
    if (call(t, F_KEY, a, 2, &n) != 0) return -1;
    flush_out(t, n);
    return n;
}

int lt_text(LabTerm *t, const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        int cp = *p++, more = 0;
        if (cp >= 0xF0) { cp &= 0x07; more = 3; }
        else if (cp >= 0xE0) { cp &= 0x0F; more = 2; }
        else if (cp >= 0xC0) { cp &= 0x1F; more = 1; }
        for (; more > 0 && (*p & 0xC0) == 0x80; more--) cp = (cp << 6) | (*p++ & 0x3F);
        if (lt_key(t, cp, 0) < 0) return -1;
    }
    return 0;
}

const uint8_t *lt_render(LabTerm *t) {
    int32_t changed = 0;
    if (call(t, F_RENDER, NULL, 0, &changed) != 0 || !changed) return NULL;
    return mem(t, t->fb_addr, LT_FB_W * LT_FB_H * 4);
}

void lt_scroll(LabTerm *t, int delta) {
    int32_t a[1] = { delta };
    call(t, F_SCROLL, a, 1, NULL);
}

int lt_row_text(LabTerm *t, int r, char *out, size_t cap) {
    size_t n = 0, last = 0;
    if (!cap) return 0;
    for (int c = 0; c < LT_COLS && n + 1 < cap; c++) {
        int32_t a[2] = { r, c }, g = 0, cp = 0;
        if (call(t, F_CELL, a, 2, &g) != 0) break;
        if (g) { int32_t ga[1] = { g }; if (call(t, F_GLYPH, ga, 1, &cp) != 0) cp = '?'; }
        char ch = (g == 0 || cp == 0) ? ' ' : (cp >= 32 && cp < 127) ? (char)cp : '?';
        out[n++] = ch;
        if (ch != ' ') last = n;
    }
    out[last] = 0;
    return (int)last;
}

size_t lt_screen_text(LabTerm *t, char *out, size_t cap) {
    size_t n = 0;
    for (int r = 0; r < LT_ROWS && n + LT_COLS + 2 < cap; r++) {
        n += (size_t)lt_row_text(t, r, out + n, cap - n);
        out[n++] = '\n';
    }
    if (n < cap) out[n] = 0;
    return n;
}

void lt_cursor(LabTerm *t, int *row, int *col) {
    int32_t r = 0, c = 0;
    call(t, F_ROW, NULL, 0, &r);
    call(t, F_COL, NULL, 0, &c);
    if (row) *row = r;
    if (col) *col = c;
}

void lt_close(LabTerm *t) {
#ifndef _WIN32
    if (t->master_fd >= 0) { close(t->master_fd); t->master_fd = -1; }
    if (t->pid > 0) {
        pid_t pid = (pid_t)t->pid;
        kill(-pid, SIGHUP);
        kill(pid, SIGHUP);
        for (int i = 0; i < 50 && waitpid(pid, NULL, WNOHANG) == 0; i++) usleep(10000);
        if (waitpid(pid, NULL, WNOHANG) == 0) { kill(-pid, SIGKILL); waitpid(pid, NULL, 0); }
        t->pid = 0;
    }
#endif
    for (int i = 0; i < 10; i++) { free(t->fn[i]); t->fn[i] = NULL; }
    if (t->inst) { wh_destroy((wh_instance *)t->inst); t->inst = NULL; }
}
