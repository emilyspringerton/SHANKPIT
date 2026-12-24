/* packages/ui/lang.c -- see lang.h. The languages, the letters and every phrase are PARENA (lang_rules.c, words.c); here is the
 * looking up: a table by the English line, and for a line with gaps in it, trying it against each until one fits. */
#include "lang.h"
#include <string.h>

int   words_count(void);
char *words_get(int i, int l);

#define SLOTS 2048                      /* a power of two, well over the phrases */
#define GAPPED 256
#define CACHE 256
#define LINE 128                        /* what the game writes a line into */
#define GAPS 8

static int g_lang, g_gapped_n;
static short g_slot[SLOTS], g_gapped[GAPPED];
static struct { char key[LINE], out[LINE * 2]; int known; } g_cache[CACHE];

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
int lang_len(const char *s) {
    int n = 0;
    while (s && lang_next(&s)) n++;
    return n;
}
