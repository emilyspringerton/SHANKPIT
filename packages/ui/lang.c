/* packages/ui/lang.c -- see lang.h. The languages, the letters and every phrase are PARENA (lang_rules.c, glyphs.c, words.c); here
 * is the looking up: a table by the English line, and for a line with gaps in it, trying it against each until one fits; and the
 * same for the letters of a sheet, the longest first. */
#include "lang.h"
#include <stdlib.h>
#include <string.h>

int   words_count(void);
char *words_get(int i, int l);
int   glyph_pages(int sheet);
char *glyph_page(int sheet, int page);

#define SLOTS 2048                      /* a power of two, well over the phrases */
#define GAPPED 256
#define CACHE 256
#define LINE 128                        /* what the game writes a line into */
#define GAPS 8
#define LETTERS 2048                    /* to a sheet */
#define LETTER_SLOTS 4096
#define LETTER_CPS 8                    /* the longest: four consonants and what goes with them */

static int g_lang, g_gapped_n, g_sheet = -1;
static short g_slot[SLOTS], g_gapped[GAPPED];
static struct { char key[LINE], out[LINE * 4]; int known; } g_cache[CACHE];

static unsigned hash_n(const char *s, int n) {
    unsigned h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h ^ (unsigned char)s[i]) * 16777619u;
    return h;
}
static int is_gap(const char *p) { return p[0] == '%' && (p[1] == 'd' || p[1] == 's' || p[1] == '*'); }
static int plain_len(const char *p) {   /* how much of a phrase is words: the one that says most is tried first */
    int n = 0;
    while (*p) if (is_gap(p)) p += 2; else { p++; n++; }
    return n;
}
static void build(void) {
    static int built;
    if (built) return;
    built = 1;
    memset(g_slot, 0xff, sizeof g_slot);
    for (int i = 0; i < words_count(); i++) {
        const char *en = words_get(i, 0), *p = en;
        unsigned h = hash_n(en, (int)strlen(en)) & (SLOTS - 1);
        while (g_slot[h] >= 0) h = (h + 1) & (SLOTS - 1);
        g_slot[h] = (short)i;
        while (*p && !is_gap(p)) p++;
        if (!*p || g_gapped_n >= GAPPED) continue;
        int k = g_gapped_n++, mine = plain_len(en);
        while (k > 0 && plain_len(words_get(g_gapped[k - 1], 0)) < mine) { g_gapped[k] = g_gapped[k - 1]; k--; }
        g_gapped[k] = (short)i;
    }
}
static int find(const char *s, int n) {
    for (unsigned h = hash_n(s, n) & (SLOTS - 1); g_slot[h] >= 0; h = (h + 1) & (SLOTS - 1)) {
        const char *en = words_get(g_slot[h], 0);
        if (!strncmp(en, s, (size_t)n) && !en[n]) return g_slot[h];
    }
    return -1;
}

typedef struct { const char *at; int n, word; } Gap;
static int digit(char c) { return c >= '0' && c <= '9'; }
/* does s fit phrase p, and what is in its gaps */
static int fits(const char *p, const char *s, Gap *g, int left) {
    for (; *p; p++, s++) {
        if (is_gap(p)) {
            int n = 0;
            if (!left) return 0;
            if (p[1] == 'd') {
                if (!digit(*s) && !((*s == '+' || *s == '-') && digit(s[1]))) return 0;
                for (n = 1; digit(s[n]) || (s[n] && strchr(".:/+-", s[n])); n++) {}
            } else n = (int)strlen(s);
            for (; n > 0; n--) {
                if (p[1] == 'd' && !digit(s[n - 1])) continue;
                g->at = s; g->n = n; g->word = p[1] == 's' ? find(s, n) : -1;
                if (p[1] == 's' && g->word < 0) continue;
                if (fits(p + 2, s + n, g + 1, left - 1)) return 1;
            }
            return 0;
        }
        if (*p != *s) return 0;
    }
    return !*s;
}
static void fill(char *out, int cap, const char *p, const Gap *g) {
    int n = 0;
    while (*p && n < cap - 1) {
        if (!is_gap(p)) { out[n++] = *p++; continue; }
        const char *w = g->word >= 0 ? words_get(g->word, g_lang) : g->at;
        int m = g->word >= 0 ? (int)strlen(w) : g->n;
        if (m > cap - 1 - n) m = cap - 1 - n;
        memcpy(out + n, w, (size_t)m);
        n += m; p += 2; g++;
    }
    out[n] = 0;
}

void lang_set(int l) {
    build();
    g_lang = l > 0 && l < lang_count() ? l : 0;
    memset(g_cache, 0, sizeof g_cache);
    lang_letters(-1);
}
int lang_get(void) { return g_lang; }
int lang_from_code(const char *code) {
    for (int l = 0; code && l < lang_count(); l++) if (!strcmp(code, lang_code(l))) return l;
    return -1;
}

const char *tr(const char *s) {
    if (!g_lang || !s || !*s) return s;
    int n = (int)strlen(s), k = find(s, n);
    if (k >= 0) return words_get(k, g_lang);
    if (n >= LINE) return s;
    k = (int)(hash_n(s, n) & (CACHE - 1));
    if (strcmp(g_cache[k].key, s)) {
        Gap g[GAPS];
        memcpy(g_cache[k].key, s, (size_t)n + 1);
        g_cache[k].known = 0;
        for (int i = 0; i < g_gapped_n && !g_cache[k].known; i++)
            if (fits(words_get(g_gapped[i], 0), s, g, GAPS)) { fill(g_cache[k].out, (int)sizeof g_cache[k].out, words_get(g_gapped[i], g_lang), g); g_cache[k].known = 1; }
    }
    return g_cache[k].known ? g_cache[k].out : s;
}

unsigned lang_next(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    unsigned c = *p;
    int more = c >= 0xF0 && c < 0xF8 ? 3 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xC2 && c < 0xE0 ? 1 : 0;
    if (!c) return 0;
    if (c >= 0x80) {
        if (!more) { (*s)++; return ' '; }             /* half a letter: a line cut short */
        c &= 0x3Fu >> more;
        for (int i = 1; i <= more; i++) {
            if ((p[i] & 0xC0) != 0x80) { *s += i; return ' '; }
            c = c << 6 | (p[i] & 0x3Fu);
        }
    }
    *s += more + 1;
    return c;
}

/* ---- the sheets ---- */
static LangGlyph g_letter[LANG_SHEETS][LETTERS];
static short     g_letter_slot[LANG_SHEETS][LETTER_SLOTS];
static int       g_letters_n[LANG_SHEETS], g_letter_cps[LANG_SHEETS];

static int cps(const char *s, int n) { int k = 0; for (int i = 0; i < n; i++) k += (s[i] & 0xC0) != 0x80; return k; }
static void read_sheet(int sheet) {
    LangGlyph *all = g_letter[sheet];
    int n = 0, x = 1, y = 1, row = 0, up = sheet_texels(sheet), gap = up > 1 ? 2 : 4;
    memset(g_letter_slot[sheet], 0xff, sizeof g_letter_slot[sheet]);
    for (int k = 0; k < glyph_pages(sheet); k++) {
        for (const char *p = glyph_page(sheet, k); *p && n < LETTERS; ) {
            LangGlyph *g = &all[n];
            char *q;
            g->text = p; g->text_n = (short)strcspn(p, " "); p += g->text_n;
            g->adv = (short)strtol(p, &q, 10); g->left = (short)strtol(q, &q, 10); g->top = (short)strtol(q, &q, 10);
            g->w = (short)strtol(q, &q, 10); g->h = (short)strtol(q, &q, 10);
            p = q + (*q == ' ');
            g->rows = p; p += strcspn(p, " "); p += *p == ' ';
            if (x + g->w * up + gap > LANG_ATLAS_W) { x = 1; y += row + gap; row = 0; }
            g->ax = (short)x; g->ay = (short)y;
            x += g->w * up + gap;
            if (row < g->h * up) row = g->h * up;
            unsigned h = hash_n(g->text, g->text_n) & (LETTER_SLOTS - 1);
            while (g_letter_slot[sheet][h] >= 0) h = (h + 1) & (LETTER_SLOTS - 1);
            g_letter_slot[sheet][h] = (short)n++;
            int c = cps(g->text, g->text_n);
            if (c > g_letter_cps[sheet]) g_letter_cps[sheet] = c;
        }
    }
    g_letters_n[sheet] = n;
}
void lang_letters(int l) {
    g_sheet = lang_sheet(l < 0 ? g_lang : l);
    if (g_sheet >= LANG_SHEETS) g_sheet = -1;
    if (g_sheet >= 0 && !g_letters_n[g_sheet]) read_sheet(g_sheet);
}
int lang_letters_sheet(void) { return g_sheet; }

const LangGlyph *lang_glyph(const char **s) {
    const char *p = *s;
    int end[LETTER_CPS], n = 0, most;
    if (g_sheet < 0 || !((unsigned char)*p & 0x80)) return NULL;
    most = g_letter_cps[g_sheet] < LETTER_CPS ? g_letter_cps[g_sheet] : LETTER_CPS;
    for (int i = 1; n < most; i++) if ((p[i] & 0xC0) != 0x80) { end[n++] = i; if (!((unsigned char)p[i] & 0x80)) break; }
    while (n-- > 0)
        for (unsigned h = hash_n(p, end[n]) & (LETTER_SLOTS - 1); g_letter_slot[g_sheet][h] >= 0; h = (h + 1) & (LETTER_SLOTS - 1)) {
            const LangGlyph *g = &g_letter[g_sheet][g_letter_slot[g_sheet][h]];
            if (g->text_n == end[n] && !memcmp(g->text, p, (size_t)end[n])) { *s += end[n]; return g; }
        }
    return NULL;
}
static int hex(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }
void lang_atlas(int sheet, unsigned char *alpha) {
    memset(alpha, 0, LANG_ATLAS_W * LANG_ATLAS_H);
    if (sheet < 0 || sheet >= LANG_SHEETS) return;
    int up = sheet_texels(sheet);
    if (!g_letters_n[sheet]) read_sheet(sheet);
    for (int i = 0; i < g_letters_n[sheet]; i++) {
        const LangGlyph *g = &g_letter[sheet][i];
        int stride = (g->w + 7) / 8 * 2;
        if (g->ay + g->h * up > LANG_ATLAS_H) return;
        for (int y = 0; y < g->h * up; y++)
            for (int x = 0; x < g->w * up; x++)
                if (hex(g->rows[(y / up) * stride + x / up / 4]) & (8 >> (x / up & 3))) alpha[(g->ay + y) * LANG_ATLAS_W + g->ax + x] = 255;
    }
}

/* a sheet's letters stop getting smaller where nobody could read them. Asked for something smaller still, because nothing else goes
 * in, they do go on */
#define TINY 0.9f
float lang_pixel(float size) {
    if (g_sheet < 0) return size;
    float k = (float)sheet_pixel(g_sheet) * 0.001f * size, least = (float)sheet_least(g_sheet) * 0.001f;
    return k >= least ? k : size >= TINY ? least : least * size / TINY;
}
/* cells of a letter that is on no sheet; a controller's button is one too (apps/lobby/src/pad_menu.h: U+E000 to U+E01F), and round */
static int cells_of(unsigned c) { return c == 0x200B ? 0 : c >= 0xE000u && c <= 0xE01Fu ? 12 : 6; }
float lang_width(const char *s, float size) {
    int cells = 0, wide = 0;
    while (s && *s) {
        const LangGlyph *g = lang_glyph(&s);
        if (g) wide += g->adv; else cells += cells_of(lang_next(&s));
    }
    return (float)cells * size + (float)wide * lang_pixel(size);
}
float lang_fit(const char *s, float size, float w) {
    float is = lang_width(s, size), lo = 0.0f;
    if (is <= w || w <= 0.0f) return size;
    if (g_sheet < 0) return size * w / is;
    for (int i = 0; i < 12; i++) { float k = (lo + size) * 0.5f; if (lang_width(s, k) <= w) lo = k; else size = k; }
    return lo;
}
const char *lang_line(const char *s, float size, float w, const char **next) {
    const char *at = s, *end = NULL, *more = NULL;
    float x = 0.0f, px = lang_pixel(size);
    for (int prev = 0; ; ) {
        const char *p = at, *q = at;
        const LangGlyph *g = lang_glyph(&p);
        int c = (int)lang_next(&q);
        if (!c) { *next = at; return at; }
        if (!g) p = q;
        if (c == ' ' || c == 0x200B) { if (prev != ' ' || !end) end = at; more = p; }
        else {
            float a = g ? (float)g->adv * px : (float)cells_of((unsigned)c) * size;
            if (at > s && break_between(prev, c)) { end = at; more = at; }
            if (x + a > w + size) {                     /* the last blank of a letter may hang over */
                if (!end || end == s) end = more = at > s ? at : p;
                break;
            }
            x += a;
        }
        if (c == ' ') x += 6.0f * size;
        prev = c; at = p;
    }
    while (*more == ' ') more++;
    *next = more;
    return end;
}
static int lines_of(const char *s, float size, float w) {
    int n = 0;
    while (*s && n < 64) { lang_line(s, size, w, &s); n++; }
    return n;
}
float lang_even(const char *s, float size, float w) {
    int n = lines_of(s, size, w);
    if (g_sheet < 0 || n < 2) return w;
    for (float k = lang_width(s, size) / (float)n; k < w; k += size * 3.0f) if (lines_of(s, size, k) == n) return k;
    return w;
}
