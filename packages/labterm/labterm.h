/* packages/labterm/labterm.h -- a real terminal inside the game: a shell on a PTY, drawn by PARENA's terminal.
 *
 * Founder real-time 2026-12-17: "give affordances in the lab for the user to complete the tasks in a sandbox and they
 * can boot a real second server to test against, give a ... terminal with vim and make".
 *
 * The terminal itself is PARENA, not this file: PARENA/stdlib/netkit/term/nk_term.prn (the Netkit SSH terminal,
 * 82 checks incl. a pyte differential), compiled to apps/netkit/nkterm.wasm and run here by packages/wasm_host
 * (wasm3). It parses every byte (CSI, SGR, scroll regions, alt screen, DEC graphics, cursor reports), encodes every
 * key, and paints its own 800x544 RGBA framebuffer. This file is plumbing only (INV-1.2):
 *     PTY bytes  -> wasm IN, term_feed   -> any reply bytes it produced go back to the PTY
 *     a key      -> term_key             -> the bytes it produced go to the PTY
 *     term_render -> framebuffer pointer -> the caller uploads it as a texture
 * Grid: 100 x 34, fixed by the module; the PTY is told exactly that size, TERM=xterm (what nk_term speaks).
 *
 * POSIX only (posix_openpt). On Windows lt_open fails with a message; the game says so on screen.
 * Strict C99, no globals; one LabTerm per terminal.
 */
#ifndef SHANKPIT_LABTERM_H
#define SHANKPIT_LABTERM_H

#include <stddef.h>
#include <stdint.h>

#define LT_COLS 100
#define LT_ROWS 34
#define LT_FB_W 800
#define LT_FB_H 544

/* nk_term's key codes (nk_term.prn term-key): a Unicode scalar for text, these above U+10FFFF for the rest */
enum {
    LT_KEY_ENTER = 1114113, LT_KEY_BACKSPACE, LT_KEY_UP, LT_KEY_DOWN, LT_KEY_PGUP, LT_KEY_PGDN, LT_KEY_TAB,
    LT_KEY_ESC, LT_KEY_LEFT, LT_KEY_RIGHT, LT_KEY_HOME, LT_KEY_END, LT_KEY_DELETE, LT_KEY_INSERT,
    LT_KEY_F1 /* .. F12 = LT_KEY_F1 + 11 */
};
enum { LT_MOD_CTRL = 1, LT_MOD_ALT = 2, LT_MOD_SHIFT = 4 };

typedef struct LabTerm {
    void *inst;                 /* wh_instance* */
    void *fn[10];               /* wh_func*: init feed key render scroll cell glyph_cp row col view */
    int master_fd;              /* PTY master, -1 when none */
    long pid;                   /* the shell, 0 when none */
    int exited, exit_status;
    uint32_t in_addr, out_addr, fb_addr;
    unsigned long bytes_in;     /* total bytes the shell has written to us */
    char err[256];
} LabTerm;

/* Load the terminal module (the file's bytes), start argv[0] on a fresh PTY with `envp` (NULL = inherit) in `cwd`
   (NULL = here). 0 on success; otherwise -1 and t->err says why. */
int lt_open(LabTerm *t, const uint8_t *wasm, size_t wasm_len, char *const argv[], char *const envp[], const char *cwd);

/* Move whatever the shell wrote into the terminal. Never blocks. Returns bytes moved, 0 if none, -1 once the shell
   has exited (t->exited, t->exit_status set). */
int lt_pump(LabTerm *t);

/* A key (LT_KEY_* or a Unicode scalar) with LT_MOD_* bits, or UTF-8 text typed as-is. */
int lt_key(LabTerm *t, int code, int mods);
int lt_text(LabTerm *t, const char *utf8);
/* Raw bytes straight to the shell (paste, autopilot). */
int lt_write(LabTerm *t, const void *bytes, size_t n);

/* The 800x544 RGBA framebuffer if anything changed since the last call, else NULL. */
const uint8_t *lt_render(LabTerm *t);

/* Scroll the local history (positive = back). */
void lt_scroll(LabTerm *t, int delta);

/* Screen row `r` (0..LT_ROWS-1) as ASCII text, trailing blanks trimmed (non-ASCII shows as '?'). */
int lt_row_text(LabTerm *t, int r, char *out, size_t cap);
/* The whole screen, one row per line. Returns bytes written. */
size_t lt_screen_text(LabTerm *t, char *out, size_t cap);
void lt_cursor(LabTerm *t, int *row, int *col);

/* SIGHUP the shell's process group, reap it, free everything. Safe on a closed LabTerm. */
void lt_close(LabTerm *t);

#endif
