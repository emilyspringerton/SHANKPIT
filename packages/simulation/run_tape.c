/* run_tape.c -- see run_tape.h. The decisions are PARENA (run_tape_rules.c); this is the file and the state. */
#include "run_tape.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { REC_END = 0, REC_TICK = 1, REC_WORLD = 2, REC_ROW = 16, REC_GONE = 48, REC_EVENT = 80 };

static const TapeField *field_of(const TapeTable *t, int col, int *at) {
    for (int i = 0; i < t->n; i++) { int c = t->f[i].count > 0 ? t->f[i].count : 1; if (col < c) { *at = col; return &t->f[i]; } col -= c; }
    return NULL;
}
static int cols_of(const TapeTable *t) { int n = 0; for (int i = 0; i < t->n; i++) n += t->f[i].count > 0 ? t->f[i].count : 1; return n; }
static void col_name(const TapeField *f, int at, char out[64]) { if (f->count > 0) snprintf(out, 64, "%s.%d", f->name, at); else snprintf(out, 64, "%s", f->name); }
static int minus(int a, int b) { return (int)((unsigned)a - (unsigned)b); }   /* wraps, and wraps back */
static int plus(int a, int b) { return (int)((unsigned)a + (unsigned)b); }
static int whole(float v) { return v >= 2147483000.0f ? 2147483000 : v <= -2147483000.0f ? -2147483000 : v != v ? 0 : (int)lrintf(v); }

/* ---- writing ------------------------------------------------------------------------------------------------------------ */
static void flush(TapeOut *o) {
    if (o->nbuf && !o->failed && fwrite(o->buf, 1, (size_t)o->nbuf, o->file) != (size_t)o->nbuf) o->failed = 1;
    o->bytes += o->nbuf; o->nbuf = 0;
}
static void put(TapeOut *o, int byte) { if (o->nbuf == (int)sizeof o->buf) flush(o); o->buf[o->nbuf++] = (unsigned char)byte; }
static void put_n(TapeOut *o, int u) { int n = tape_byte_count(u); for (int i = 0; i < n; i++) put(o, tape_byte(u, i)); }

int tape_out_open(TapeOut *o, const char *path, const TapeTable *t, int nt, const TapeEvent *e, int ne, const char *head, unsigned now_ms) {
    memset(o, 0, sizeof *o);
    if (nt > TAPE_TABLES || ne > TAPE_EVENTS) return 0;
    o->file = fopen(path, "wb");
    if (!o->file) return 0;
    o->t = t; o->nt = nt; o->e = e; o->ne = ne;
    o->clock = o->start = o->world_at = tape_zero_ms();
    o->t0 = now_ms - (unsigned)o->clock;
    o->flush_at = o->clock + tape_flush_ms();
    fprintf(o->file, "SHANKPIT RUN TAPE %d\n%szero %d\n", tape_version(), head ? head : "", o->clock);
    for (int i = 0; i < nt; i++) {
        int n = o->cols[i] = cols_of(&t[i]);
        o->live[i] = -1;
        fprintf(o->file, "table %s %d %s\n", t[i].name, t[i].slots, t[i].tick ? "tick" : "world");
        for (int c = 0; c < n && n <= TAPE_COLS; c++) {
            int at = 0; char name[64]; const TapeField *f = field_of(&t[i], c, &at); if (!f) break;
            col_name(f, at, name);
            if (t[i].live && !strcmp(name, t[i].live)) o->live[i] = c;
            if (f->type == TAPE_MS) fprintf(o->file, "f %s t\n", name); else fprintf(o->file, "f %s %d\n", name, tape_scale(f->kind));
        }
        o->was[i] = n <= TAPE_COLS ? (int *)calloc((size_t)(t[i].slots * n), sizeof(int)) : NULL;
        if (!o->was[i] || (t[i].live && o->live[i] < 0)) o->failed = 1;
    }
    for (int i = 0; i < ne; i++) {
        fprintf(o->file, "event %s", e[i].name);
        for (int a = 0; a < e[i].n; a++) fprintf(o->file, " %s %d", e[i].arg[a], tape_scale(e[i].kind[a]));
        fprintf(o->file, "\n");
    }
    fprintf(o->file, "go\n");
    o->bytes = ftell(o->file);
    if (o->failed) { tape_out_close(o, NULL); return 0; }
    put(o, REC_TICK); put_n(o, 0);              /* what happens before the first tick has somewhere to go */
    return 1;
}
int tape_out_tick(TapeOut *o, unsigned now_ms) {
    int clock = (int)(now_ms - o->t0);
    if (!o->file || o->failed) return 0;
    if (clock < o->clock) clock = o->clock;
    put(o, REC_TICK); put_n(o, clock - o->clock);
    o->clock = clock;
    if (clock >= o->flush_at) { flush(o); if (fflush(o->file)) o->failed = 1; o->flush_at = clock + tape_flush_ms(); }
    if (clock < o->world_at) return 0;
    o->world_at += tape_world_ms();
    if (o->world_at <= clock) o->world_at = clock + tape_world_ms();
    return 1;
}
void tape_out_world(TapeOut *o) { if (o->file && !o->failed) put(o, REC_WORLD); }

static int number_of(const TapeOut *o, const TapeField *f, int at, const void *base) {
    const char *p = (const char *)base + f->off;
    switch (f->type) {
    case TAPE_U8:  return ((const unsigned char *)p)[at];
    case TAPE_F32: return whole(((const float *)(const void *)p)[at] * (float)tape_scale(f->kind));
    case TAPE_MS:  { unsigned v = ((const unsigned *)(const void *)p)[at]; int c = (int)(v - o->t0); return v ? (c ? c : 1) : 0; }
    default:       return ((const int *)(const void *)p)[at];
    }
}
void tape_out_row(TapeOut *o, int table, int slot, const void *const base[TAPE_BASES]) {
    int now[TAPE_COLS], n = o->cols[table], *was = o->was[table] + slot * n, c = 0, groups = 0, any = 0;
    unsigned char mask[TAPE_COLS / 8];
    if (!o->file || o->failed) return;
    const TapeTable *t = &o->t[table];
    for (int i = 0; i < t->n; i++) { int k = t->f[i].count > 0 ? t->f[i].count : 1; for (int at = 0; at < k; at++) now[c++] = base[t->f[i].base] ? number_of(o, &t->f[i], at, base[t->f[i].base]) : 0; }
    int live = o->live[table] < 0 || now[o->live[table]] != 0, lived = o->live[table] < 0 || was[o->live[table]] != 0;
    if (!live) { if (lived) { put(o, REC_GONE + table); put_n(o, slot); memset(was, 0, sizeof(int) * (size_t)n); } return; }
    memset(mask, 0, sizeof mask);
    for (c = 0; c < n; c++) if (now[c] != was[c]) { mask[c >> 3] |= (unsigned char)(1 << (c & 7)); groups |= (int)(1u << (c >> 3)); any = 1; }
    if (!any) return;
    put(o, REC_ROW + table); put_n(o, slot); put_n(o, groups);
    for (int g = 0; g * 8 < n; g++) if (mask[g]) put(o, mask[g]);
    for (c = 0; c < n; c++) if (now[c] != was[c]) { put_n(o, tape_zig(minus(now[c], was[c]))); was[c] = now[c]; }
}
void tape_out_event(TapeOut *o, int event, const float *arg) {
    if (!o->file || o->failed || event < 0 || event >= o->ne) return;
    put(o, REC_EVENT + event);
    for (int a = 0; a < o->e[event].n; a++) put_n(o, tape_zig(whole(arg[a] * (float)tape_scale(o->e[event].kind[a]))));
}
long tape_out_close(TapeOut *o, const char *end) {
    if (o->file) {
        if (end && !o->failed) { put(o, REC_END); flush(o); fprintf(o->file, "\nEND %s\n", end); }
        if (fclose(o->file)) o->failed = 1;
    }
    for (int i = 0; i < TAPE_TABLES; i++) { free(o->was[i]); o->was[i] = NULL; }
    o->file = NULL;
    return o->failed ? -1 : o->bytes;
}

/* ---- reading: a file is somebody else's word for it, so every number is checked ---- */
static int get(TapeIn *in) { return getc(in->file); }
static int get_n(TapeIn *in, int *ok) {
    int u = 0;
    for (int i = 0; i < 5; i++) { int c = get(in); if (c < 0) { *ok = 0; return 0; } u = tape_gather(u, c, i); if (!(c & 128)) return u; }
    *ok = 0; return 0;
}
static int line_in(FILE *f, char *s, int cap) { if (!fgets(s, cap, f)) return 0; size_t n = strlen(s); if (!n || s[n - 1] != '\n') return 0; s[n - 1] = 0; if (n > 1 && s[n - 2] == '\r') s[n - 2] = 0; return 1; }

int tape_in_open(TapeIn *in, const char *path, const TapeTable *t, int nt, const TapeEvent *e, int ne) {
    static char fcol[TAPE_TABLES][TAPE_COLS][28];
    char s[1024];
    int v = 0, ok = 0;
    memset(in, 0, sizeof *in);
    in->t = t; in->nt = nt; in->e = e; in->ne = ne; in->next = -1;
    in->file = fopen(path, "rb");
    if (!in->file) return 0;
    if (!line_in(in->file, s, sizeof s) || sscanf(s, "SHANKPIT RUN TAPE %d", &v) != 1 || v < 1 || v > tape_version()) { tape_in_close(in); return 0; }
    in->clock = tape_zero_ms();
    for (int lines = 0; lines < 6000 && line_in(in->file, s, sizeof s); lines++) {
        char a[28], b[16]; int slots = 0;
        if (!strcmp(s, "go")) { ok = 1; break; }
        if (sscanf(s, "table %23s %d %15s", a, &slots, b) == 3) {
            if (in->ft >= TAPE_TABLES || slots < 1 || slots > 4096) break;
            int k = in->ft++;
            snprintf(in->fname[k], sizeof in->fname[k], "%.23s", a); in->fslots[k] = slots; in->ftick[k] = !strcmp(b, "tick");
            if (in->ftick[k] && slots != 1) break;
        } else if (in->ft && s[0] == 'f' && sscanf(s, "f %27s %15s", a, b) == 2) {
            int k = in->ft - 1, c = in->fcols[k];
            if (c >= TAPE_COLS) break;
            snprintf(fcol[k][c], sizeof fcol[k][c], "%.27s", a);
            in->fscale[k][c] = !strcmp(b, "t") ? 0 : atoi(b);
            if (in->fscale[k][c] < 0) break;
            in->fcols[k]++;
        } else if (!strncmp(s, "event ", 6)) {
            if (in->fe >= TAPE_EVENTS) break;
            int k = in->fe++, mine = -1; char *w = strtok(s + 6, " ");
            for (int i = 0; w && i < ne; i++) if (!strcmp(e[i].name, w)) mine = i;
            in->emap[k] = mine;
            while ((w = strtok(NULL, " ")) != NULL && in->fargs[k] < TAPE_ARGS) {
                int x = in->fargs[k]++, to = -1;
                for (int i = 0; mine >= 0 && i < e[mine].n; i++) if (!strcmp(e[mine].arg[i], w)) to = i;
                in->amap[k][x] = to; w = strtok(NULL, " ");
                in->fescale[k][x] = w && atoi(w) > 0 ? atoi(w) : 1;
            }
        } else if (!in->ft) {
            if (sscanf(s, "zero %d", &v) == 1) in->clock = v;
            size_t have = strlen(in->head), more = strlen(s);
            if (have + more + 2 < sizeof in->head) { memcpy(in->head + have, s, more); in->head[have + more] = '\n'; in->head[have + more + 1] = 0; }
        }
    }
    in->start = in->ta = in->tb = in->clock;
    for (int k = 0; ok && k < in->ft; k++) {
        size_t n = (size_t)(in->ftick[k] ? TAPE_HANDS : in->fslots[k]) * (size_t)(in->fcols[k] ? in->fcols[k] : 1);
        in->a[k] = (int *)calloc(n, sizeof(int)); in->b[k] = (int *)calloc(n, sizeof(int));
        if (!in->a[k] || !in->b[k]) ok = 0;
    }
    if (!ok) { tape_in_close(in); return 0; }
    for (int i = 0; i < nt; i++) {              /* by name: the two may not be the same build */
        in->tmap[i] = in->live[i] = -1;
        for (int k = 0; k < in->ft; k++) if (!strcmp(in->fname[k], t[i].name) && in->ftick[k] == t[i].tick) in->tmap[i] = k;
        for (int c = 0, n = cols_of(&t[i]); c < n && c < TAPE_COLS; c++) {
            int at = 0; char name[64]; const TapeField *f = field_of(&t[i], c, &at); if (!f) break;
            col_name(f, at, name);
            in->cmap[i][c] = -1;
            if (in->tmap[i] >= 0) for (int x = 0; x < in->fcols[in->tmap[i]]; x++) if (!strcmp(fcol[in->tmap[i]][x], name)) in->cmap[i][c] = x;
            if (t[i].live && !strcmp(t[i].live, name)) in->live[i] = in->cmap[i][c];
        }
    }
    return 1;
}
void tape_in_close(TapeIn *in) {
    if (in->file) fclose(in->file);
    in->file = NULL;
    for (int k = 0; k < TAPE_TABLES; k++) { free(in->a[k]); free(in->b[k]); in->a[k] = in->b[k] = NULL; }
}
const char *tape_in_head(const TapeIn *in, const char *name) {
    static char out[256];
    size_t n = strlen(name);
    for (const char *p = in->head; *p; ) {
        const char *e = strchr(p, '\n'); size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len > n && !strncmp(p, name, n) && p[n] == ' ') { len -= n + 1; if (len >= sizeof out) len = sizeof out - 1; memcpy(out, p + n + 1, len); out[len] = 0; return out; }
        if (!e) break;
        p = e + 1;
    }
    return "";
}

/* one tick and everything in it. 1 = it had a sample of the world */
static int read_tick(TapeIn *in) {
    int ok = 1, world = 0, hand = -1, rec = in->next >= 0 ? in->next : get(in);
    in->next = -1;
    if (rec != REC_TICK) { in->ended = 1; return 0; }
    int dt = get_n(in, &ok);
    if (!ok || dt < 0) { in->ended = 1; return 0; }
    int clock = plus(in->hands ? in->hands_at[(in->hands - 1) % TAPE_HANDS] : in->start, dt);
    hand = in->hands % TAPE_HANDS;
    for (int k = 0; k < in->ft; k++) if (in->ftick[k]) {   /* the ticked row starts as the last one */
        size_t n = sizeof(int) * (size_t)in->fcols[k]; int *row = in->a[k] + hand * in->fcols[k];
        if (in->hands) memcpy(row, in->a[k] + ((in->hands - 1) % TAPE_HANDS) * in->fcols[k], n); else memset(row, 0, n);
    }
    in->hands_at[hand] = clock; in->hands++;
    for (;;) {
        rec = get(in);
        if (rec == REC_TICK) { in->next = rec; break; }
        if (rec == REC_WORLD) {
            if (!world) { for (int k = 0; k < in->ft; k++) if (!in->ftick[k]) memcpy(in->a[k], in->b[k], sizeof(int) * (size_t)(in->fslots[k] * in->fcols[k])); in->ta = in->tb; }
            world = 1; continue;
        }
        if (rec >= REC_ROW && rec < REC_ROW + in->ft) {
            int k = rec - REC_ROW, slot = get_n(in, &ok), groups = get_n(in, &ok), n = in->fcols[k]; unsigned char mask[TAPE_COLS / 8];
            if (!ok || slot < 0 || slot >= in->fslots[k]) { in->ended = 1; break; }
            int *row = in->ftick[k] ? in->a[k] + hand * n : in->b[k] + slot * n;
            memset(mask, 0, sizeof mask);
            for (int g = 0; g < TAPE_COLS / 8; g++) if ((unsigned)groups >> g & 1u) { int m = get(in); if (m < 0) ok = 0; else mask[g] = (unsigned char)m; }
            for (int c = 0; ok && c < TAPE_COLS; c++) if (mask[c >> 3] >> (c & 7) & 1) { int d = tape_unzig(get_n(in, &ok)); if (c >= n) ok = 0; else if (ok) row[c] = plus(row[c], d); }
            if (!ok) { in->ended = 1; break; }
            continue;
        }
        if (rec >= REC_GONE && rec < REC_GONE + in->ft) {
            int k = rec - REC_GONE, slot = get_n(in, &ok), n = in->fcols[k];
            if (!ok || slot < 0 || slot >= in->fslots[k]) { in->ended = 1; break; }
            memset(in->ftick[k] ? in->a[k] + hand * n : in->b[k] + slot * n, 0, sizeof(int) * (size_t)n);
            continue;
        }
        if (rec >= REC_EVENT && rec < REC_EVENT + in->fe) {
            int k = rec - REC_EVENT; TapeHappened h; memset(&h, 0, sizeof h);
            h.clock = clock; h.kind = in->emap[k];
            for (int x = 0; x < in->fargs[k]; x++) { int v = tape_unzig(get_n(in, &ok)); if (in->amap[k][x] >= 0) h.arg[in->amap[k][x]] = (float)v / (float)in->fescale[k][x]; }
            if (!ok) { in->ended = 1; break; }
            if (h.kind >= 0 && clock > in->deaf && in->ev_in - in->ev_out < TAPE_HAPPENED) { h.n = in->e[h.kind].n; in->ev[in->ev_in++ % TAPE_HAPPENED] = h; }
            continue;
        }
        in->ended = 1;                          /* the end, or nonsense */
        break;
    }
    if (world) in->tb = clock;
    return world;
}
void tape_in_seek(TapeIn *in, int clock) {
    if (!in->file || clock < in->clock) return;
    in->clock = clock;
    while (!in->ended && in->tb < clock) read_tick(in);
}
int tape_in_keep(const TapeIn *in, TapeKeep *out) {
    int n = 0; memset(out, 0, sizeof *out);
    if (!in->file || in->ended) return 0;
    for (int pass = 0; pass < 2; pass++) {
        n = 0;
        for (int k = 0; k < in->ft; k++) {
            int c = in->fcols[k], rows = in->ftick[k] ? in->hands > 0 : in->fslots[k];
            for (int i = 0; i < rows; i++) {
                const int *r = in->ftick[k] ? in->a[k] + ((in->hands - 1) % TAPE_HANDS) * c : in->b[k] + i * c; int any = 0;
                for (int x = 0; x < c && !any; x++) any = r[x] != 0;
                if (!any) continue;
                if (pass) { out->row[n] = k; out->row[n + 1] = i; memcpy(out->row + n + 2, r, sizeof(int) * (size_t)c); }
                n += 2 + c;
            }
        }
        if (!pass && !(out->row = (int *)malloc(sizeof(int) * (size_t)(n ? n : 1)))) return 0;
    }
    out->n = n; out->clock = in->tb; out->hands = in->hands ? in->hands_at[(in->hands - 1) % TAPE_HANDS] : 0; out->next = in->next; out->at = ftell(in->file);
    return 1;
}
void tape_keep_drop(TapeKeep *k) { free(k->row); memset(k, 0, sizeof *k); }
int tape_in_goto(TapeIn *in, const TapeKeep *k, int clock) {
    if (!in->file) return 0;
    if (k) {
        if (k->clock > clock || fseek(in->file, k->at, SEEK_SET)) return 0;
        for (int t = 0; t < in->ft; t++) {
            size_t n = sizeof(int) * (size_t)(in->ftick[t] ? TAPE_HANDS : in->fslots[t]) * (size_t)in->fcols[t];
            memset(in->a[t], 0, n); memset(in->b[t], 0, n);
        }
        for (int i = 0; i < k->n; ) {
            int t = k->row[i], slot = k->row[i + 1], c = in->fcols[t];
            memcpy(in->a[t] + slot * c, k->row + i + 2, sizeof(int) * (size_t)c); memcpy(in->b[t] + slot * c, k->row + i + 2, sizeof(int) * (size_t)c);
            i += 2 + c;
        }
        in->ta = in->tb = in->clock = k->clock; in->hands = k->hands ? 1 : 0; in->hands_at[0] = k->hands; in->next = k->next; in->ended = 0;
    } else if (clock < in->clock) return 0;
    in->ev_in = in->ev_out = 0; in->deaf = clock;
    tape_in_seek(in, clock);
    return 1;
}
int tape_in_over(const TapeIn *in) { return in->ended && in->clock >= (in->hands ? in->hands_at[(in->hands - 1) % TAPE_HANDS] : in->start); }
int tape_in_happened(TapeIn *in, TapeHappened *out) {
    if (in->ev_out == in->ev_in || (in->ev[in->ev_out % TAPE_HAPPENED].clock > in->clock && !in->ended)) return 0;
    *out = in->ev[in->ev_out++ % TAPE_HAPPENED];
    return 1;
}
int tape_in_row(TapeIn *in, int table, int slot, void *const base[TAPE_BASES], unsigned ms_at_zero) {
    const TapeTable *t = &in->t[table];
    static const int none[TAPE_COLS];
    int k = in->tmap[table], n = k >= 0 ? in->fcols[k] : 0, was = in->ta, next = in->tb, live, c = 0;
    const int *a = none, *b = none;
    if (k >= 0 && slot >= 0 && slot < in->fslots[k]) {
        if (in->ftick[k]) {                     /* the last tick up to now, and the one after it */
            int oldest = in->hands > TAPE_HANDS ? in->hands - TAPE_HANDS : 0, i = in->hands - 1;
            if (i < 0) return 0;
            while (i > oldest && in->hands_at[i % TAPE_HANDS] > in->clock) i--;
            int j = i + 1 < in->hands ? i + 1 : i;
            a = in->a[k] + (i % TAPE_HANDS) * n; b = in->a[k] + (j % TAPE_HANDS) * n; was = in->hands_at[i % TAPE_HANDS]; next = in->hands_at[j % TAPE_HANDS];
        } else { a = in->a[k] + slot * n; b = in->b[k] + slot * n; }
    }
    if (in->clock >= next) a = b;
    live = t->live ? in->live[table] >= 0 && a[in->live[table]] != 0 : k >= 0;
    int at = a == b ? 0 : tape_between(in->clock, was, next), blend = at > 0 && live && (!t->live || b[in->live[table]] == a[in->live[table]]);
    for (int i = 0, x = 0; blend && i < t->n; i++) {   /* it did not walk there */
        int m = t->f[i].count > 0 ? t->f[i].count : 1;
        for (int q = 0; q < m; q++, x++) { int fc = in->cmap[table][x]; if (fc >= 0 && t->f[i].how == TAPE_LERP && t->f[i].kind == TAPE_PLACE && tape_jumped(minus(b[fc], a[fc]), in->fscale[k][fc])) blend = 0; }
    }
    for (int i = 0; i < t->n; i++) {
        const TapeField *f = &t->f[i]; int m = f->count > 0 ? f->count : 1;
        for (int q = 0; q < m; q++, c++) {
            int fc = in->cmap[table][c], v = fc >= 0 && live ? a[fc] : 0;
            if (!base[f->base]) continue;
            if (fc >= 0 && blend && f->how == TAPE_LERP) v = tape_blend(v, b[fc], at);
            if (fc >= 0 && blend && f->how == TAPE_TURN) v = tape_turn(v, b[fc], at, in->fscale[k][fc] ? in->fscale[k][fc] : 1);
            void *p = (char *)base[f->base] + f->off;
            switch (f->type) {
            case TAPE_U8:  ((unsigned char *)p)[q] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v); break;
            case TAPE_F32: ((float *)p)[q] = fc >= 0 && in->fscale[k][fc] > 0 ? (float)v / (float)in->fscale[k][fc] : 0.0f; break;
            case TAPE_MS:  ((unsigned *)p)[q] = v ? ms_at_zero + (unsigned)v : 0u; break;
            default:       ((int *)p)[q] = v; break;
            }
        }
    }
    return live;
}

int tape_end_line(const char *path, char *out, int cap) {
    char s[257]; FILE *f = fopen(path, "rb"); size_t n;
    out[0] = 0;
    if (!f) return 0;
    if (fseek(f, -256, SEEK_END)) rewind(f);
    n = fread(s, 1, 256, f); s[n] = 0; fclose(f);
    if (!n || s[n - 1] != '\n') return 0;
    s[--n] = 0;
    for (size_t i = n; i-- > 1; ) {
        if (s[i] == '\n' || s[i] == 0) return 0;
        if (s[i - 1] == '\n' && !strncmp(s + i, "END ", 4)) { snprintf(out, (size_t)cap, "%s", s + i + 4); return 1; }
    }
    return 0;
}
int tape_word(const char *line, const char *name, int otherwise) {
    size_t n = strlen(name);
    for (const char *p = line; (p = strstr(p, name)) != NULL; p += n) if ((p == line || p[-1] == ' ') && p[n] == ' ') return atoi(p + n + 1);
    return otherwise;
}
