/* lang_test.c -- the phrases (nothing missing, the same gaps, letters the font has) and the looking up. `make test-lang`.
 * With --missing: lines on stdin, and out come the ones no language but English has (`make lang-missing`). */
#include "lang.h"
#include <stdio.h>
#include <string.h>

int words_count(void); char *words_get(int i, int l); int glyph_pages(int sheet); char *glyph_page(int sheet, int page);

static int g_n, g_bad;
#define CHECK(ok, ...) do { g_n++; if (!(ok)) { g_bad++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define SAYS(en, want) do { const char *got_ = tr(en); CHECK(!strcmp(got_, want), "\"%s\" -> \"%s\", not \"%s\"", en, got_, want); } while (0)

static void gaps(const char *s, char *out) { for (; *s; s++) if (*s == '%' && (s[1] == 'd' || s[1] == 's' || s[1] == '*')) *out++ = s[1]; *out = 0; }
static int in_font(unsigned cp) {
    int ink = 0, b = glyph_base((int)cp);
    if (cp < 128) return cp >= 32;
    if (b > 32) return !glyph_mark((int)cp) || glyph_mark_row(glyph_mark((int)cp), 0) || glyph_mark_row(glyph_mark((int)cp), 1);
    for (int r = 0; r < 7; r++) ink += glyph_own_row((int)cp, r);
    return b == 0 && ink > 0;
}
/* the first letter of s that nothing draws, in the letters of the language in use; 0: all of it is drawn */
static unsigned undrawn(const char *s) {
    while (*s) {
        const char *at = s;
        const LangGlyph *g = lang_glyph(&s);
        unsigned c = lang_next(&at);
        if (g) { if (sheet_marks(lang_letters_sheet()) && glyph_base((int)c) <= 32) return c; continue; }
        s = at;
        if (c >= 128 && lang_letters_sheet() >= 0 && c != 0x200B) return c;     /* a language with a sheet has all of its letters on it */
        if (c != 0x200B && !in_font(c)) return c;
    }
    return 0;
}
/* s in lines no wider than w: as "one|two|three" */
static const char *lines(const char *s, float size, float w) {
    static char out[600]; int n = 0;
    while (*s) {
        const char *next, *end = lang_line(s, size, w, &next);
        CHECK(next > s && end <= next, "a line takes something");
        CHECK(lang_width(s, size) > 0, "and is as wide as something");
        if (n) out[n++] = '|';
        memcpy(out + n, s, (size_t)(end - s)); n += (int)(end - s); s = next;
    }
    out[n] = 0;
    return out;
}
#define WRAPS(s, w, want) do { const char *got_ = lines(s, 1.0f, w); CHECK(!strcmp(got_, want), "in lines of %g: \"%s\", not \"%s\"", (double)(w), got_, want); } while (0)
static int missing(void) {
    char s[512]; int n = 0;
    while (fgets(s, sizeof s, stdin)) {
        s[strcspn(s, "\n")] = 0;
        for (int l = 1, ok = 0; l < lang_count(); l++) { lang_set(l); ok |= tr(s) != s; if (l == lang_count() - 1 && !ok && s[0]) { printf("%s\n", s); n++; } }
    }
    fprintf(stderr, "%d lines are English in every language\n", n);
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "--missing")) { lang_set(1); return missing(); }

    CHECK(lang_count() >= 2, "there is something to choose");
    for (int l = 0; l < lang_count(); l++) {
        CHECK(lang_name(l)[0] && lang_code(l)[0] && lang_from_code(lang_code(l)) == l, "language %d has a name and a code of its own", l);
        lang_letters(l);
        CHECK(!undrawn(lang_name(l)), "the font has U+%04X, in the name of %s", undrawn(lang_name(l)), lang_code(l));
        CHECK(lang_width(lang_name(l), 2.1f) <= 210.0f, "the name of %s goes on its button: %g", lang_code(l), (double)lang_width(lang_name(l), 2.1f));
    }
    CHECK(lang_from_code("xx") == -1 && lang_from_code("") == -1 && lang_from_code(NULL) == -1, "a code that is not ours");

    for (int i = 0; i < words_count(); i++) {
        char a[32], b[32];
        gaps(words_get(i, 0), a);
        CHECK(strlen(a) <= 8 && strlen(words_get(i, 0)) < 128, "%s: too long, or too many gaps", words_get(i, 0));
        for (int l = 0; l < lang_count(); l++) {
            const char *s = words_get(i, l);
            lang_letters(l);
            gaps(s, b);
            CHECK(s[0], "%s has nothing in %s", words_get(i, 0), lang_code(l));
            CHECK(!strcmp(a, b), "%s: the gaps are not the same in %s: %s", words_get(i, 0), lang_code(l), s);
            CHECK(!undrawn(s), "%s in %s: no letter for U+%04X (PARENA tools/ui_glyphs_gen.py?)", s, lang_code(l), undrawn(s));
        }
        for (int k = i + 1; k < words_count(); k++) if (!strcmp(words_get(i, 0), words_get(k, 0))) CHECK(0, "%s is there twice", words_get(i, 0));
    }
    /* the sheets: every letter has its place on the texture, and nothing shares it */
    static unsigned char alpha[LANG_ATLAS_W * LANG_ATLAS_H], taken[LANG_ATLAS_W * LANG_ATLAS_H];
    for (int l = 0; l < lang_count(); l++) {
        if (lang_sheet(l) < 0) continue;
        int sheet = lang_sheet(l), up = sheet_texels(sheet), n = 0;
        lang_letters(l);
        memset(taken, 0, sizeof taken);
        for (int k = 0; k < glyph_pages(sheet); k++) for (const char *p = glyph_page(sheet, k); *p; ) {
            const char *q = p; const LangGlyph *g = lang_glyph(&q);
            CHECK(g && g->text == p && q == p + g->text_n, "%s: a letter of its own sheet is found", lang_code(l));
            if (!g) break;
            CHECK(g->adv > 0 && g->adv < 96 && g->w > 0 && g->h > 0 && g->ax > 0 && g->ay > 0 && g->ax + g->w * up < LANG_ATLAS_W && g->ay + g->h * up < LANG_ATLAS_H,
                  "%s: %.*s is off the texture: %d %d", lang_code(l), g->text_n, g->text, g->ax, g->ay);
            int shared = 0; for (int y = -1; y <= g->h * up; y++) for (int x = -1; x <= g->w * up; x++) shared += taken[(g->ay + y) * LANG_ATLAS_W + g->ax + x]++;
            CHECK(!shared || up == 1, "%s: %.*s has another beside it", lang_code(l), g->text_n, g->text);
            for (int f = 0; f < 7; f++) { p += strcspn(p, " "); p += *p == ' '; }
            n++;
        }
        lang_atlas(sheet, alpha);
        int ink = 0, stray = 0; for (int i = 0; i < LANG_ATLAS_W * LANG_ATLAS_H; i++) { ink += alpha[i] != 0; stray += alpha[i] && !taken[i]; }
        CHECK(n > 40 && ink > n * 8 && !stray, "%s: %d letters, %d texels of them, %d astray", lang_code(l), n, ink, stray);
    }

    const char *en = "FROST DNA 2 OF 3: YOUR PACK FREEZES THEM";
    lang_set(0);
    CHECK(tr(en) == en && tr("PLAY")[0] == 'P', "English is what was written");
    lang_set(1);
    CHECK(lang_get() == 1, "set");
    SAYS("PLAY", "JUGAR");
    SAYS(en, "ADN ESCARCHA 2 DE 3: TU MOCHILA LOS CONGELA");
    SAYS("LEVEL 3", "NIVEL 3");
    SAYS("LEVEL 2 TO 3", "NIVEL 2 A 3");
    SAYS("76  BACK IN 3.7", "76  VUELVE EN 3.7");
    SAYS("BIOMATTER 5/12", "BIOMATERIA 5/12");
    SAYS("03:20   12 KILLS   LEVEL 4", "03:20   12 BAJAS   NIVEL 4");
    SAYS("EVERY WEAPON HITS 12% HARDER", "CADA ARMA GOLPEA UN 12% MÁS FUERTE");
    SAYS("DR VOSS IS IN THE CITY, WITH A ROT HORDE", "DR VOSS ESTÁ EN LA CIUDAD, CON UNA HORDA PODRE");
    SAYS("VOSS'S", "DE VOSS");
    SAYS("GLACIAL PRISON  200", "PRISIÓN GLACIAL  200");
    SAYS("RAILGUN LV 2", "CAÑÓN DE RIEL NV 2");
    SAYS("MURAMASA: IT DOES NOT GO BACK WITHOUT BLOOD", "MURAMASA: NO VUELVE A LA VAINA SIN SANGRE");
    SAYS("AMBIENT LIGHT: [####------]", "LUZ AMBIENTE: [####------]");
    SAYS("STREAM GRADE: CRISP (LIGHT)", "COLOR DE IMAGEN: NÍTIDO (LIGERO)");
    SAYS("THE DUCK  45% LEFT   3 DRAGONS HATCHED   7 EGGS BROKEN", "EL PATO  LE QUEDABA 45%   NACIERON 3 DRAGONES   7 HUEVOS ROTOS");
    lang_set(3);
    SAYS("TITAN HORDE 7", "TITAN-HORDE: 7");
    const char *own[] = { "12", "02:41", "100 / 100", "", "E", "SOMETHING NOBODY WROTE DOWN", "LEVEL", "LEVEL X", "7 KILLS AND MORE", "NOBODY DNA" };
    for (int i = 0; i < (int)(sizeof own / sizeof own[0]); i++) CHECK(tr(own[i]) == own[i], "\"%s\" stays as it is, not \"%s\"", own[i], tr(own[i]));
    char s[400]; memset(s, 'A', sizeof s - 1); s[sizeof s - 1] = 0;
    CHECK(tr(s) == s && tr(NULL) == NULL, "a line longer than any, and none");
    for (int i = 0; i < 5000; i++) { snprintf(s, sizeof s, "LEVEL %d", i); char w[40]; snprintf(w, sizeof w, "STUFE %d", i); if (strcmp(tr(s), w)) CHECK(0, "%s", s); }
    lang_set(99); CHECK(lang_get() == 0, "one it does not have is English");
    lang_set(-1); CHECK(lang_get() == 0, "nor that");

    /* the same few in the eight of Asia */
    lang_set(lang_from_code("zh-Hans")); SAYS("PLAY", "开始"); SAYS("LEVEL 3", "等级 3"); SAYS(en, "冰霜 DNA 2/3：背包会冻住它们");
    lang_set(lang_from_code("zh-Hant")); SAYS("PLAY", "開始");
    lang_set(lang_from_code("ja"));      SAYS("PLAY", "プレイ"); SAYS("12 KILLS", "キル 12");
    lang_set(lang_from_code("ko"));      SAYS("PLAY", "플레이");
    lang_set(lang_from_code("th"));      SAYS("PLAY", "เล่น");
    lang_set(lang_from_code("vi"));      SAYS("PLAY", "CHƠI");
    lang_set(lang_from_code("id"));      SAYS("PLAY", "MAIN");
    lang_set(lang_from_code("hi"));      SAYS("PLAY", "खेलें");

    /* how wide a line is, and making it fit */
    lang_set(0);
    CHECK(lang_width("\xEE\x80\x83", 1.0f) == 12.0f && lang_width("A\xEE\x80\x90", 1.0f) == 18.0f, "a controller's button is two letters wide");
    CHECK(lang_width("ABC", 2.0f) == 36.0f && lang_width("", 2.0f) == 0 && lang_width(NULL, 2.0f) == 0, "six cells a letter");
    CHECK(lang_fit("ABC", 2.0f, 36.0f) == 2.0f && lang_fit("ABC", 2.0f, 18.0f) == 1.0f, "half the room, half the size");
    lang_set(1); CHECK(lang_width("ESPAÑOL", 1.0f) == 42.0f, "in letters, not in bytes");
    for (int l = 0; l < lang_count(); l++) {
        lang_set(l);
        const char *say = tr("NOTHING YET. EVERY RUN YOU PLAY IS KEPT HERE.");
        for (float w = 900.0f; w > 20.0f; w *= 0.8f) { float k = lang_fit(say, 3.0f, w); CHECK(k > 0 && k <= 3.0f && lang_width(say, k) <= w * 1.001f, "%s in %g: %g wide", lang_code(l), (double)w, (double)lang_width(say, k)); }
        for (float a = 0.1f, was = 0; a < 6; a += 0.1f) { float is = lang_pixel(a); CHECK(is >= was, "%s: bigger is never smaller", lang_code(l)); was = is; }
    }

    /* lines */
    lang_set(0);
    WRAPS("ONE TWO THREE", 36.0f, "ONE|TWO|THREE"); WRAPS("ONE TWO THREE", 42.0f, "ONE TWO|THREE"); WRAPS("ONE  TWO", 18.0f, "ONE|TWO");
    WRAPS("", 18.0f, "");
    lang_set(lang_from_code("ja"));
    { float em = 12.0f * lang_pixel(1.0f);
      WRAPS("選一", em * 9, "選一");
      const char *say = tr("NOTHING YET. EVERY RUN YOU PLAY IS KEPT HERE.");
      for (int k = 2; k < 14; k++) {
          const char *got = lines(say, 1.0f, em * (float)k);
          for (const char *p = got; (p = strchr(p, '|')) != NULL; ) { p++; const char *q = p; unsigned c = lang_next(&q);
              CHECK(c != 0x3002 && c != 0x3001 && c != 0x30FC && c != 0x3063 && c != 0x30E3, "no line of %d starts with U+%04X: %s", k, c, got); }
      } }
    for (int l = 0; l < lang_count(); l++) {        /* evened out: as many lines, and the last of them is not one letter */
        lang_set(l);
        for (int i = 0; i < words_count(); i++) {
            const char *say = words_get(i, l), *p; float w = 28 * 6, e = lang_even(say, 1.0f, w); int a = 0, b = 0;
            for (p = lines(say, 1.0f, w); (p = strchr(p, '|')) != NULL; p++) a++;
            for (p = lines(say, 1.0f, e); (p = strchr(p, '|')) != NULL; p++) b++;
            CHECK(e <= w && a == b, "%s: %s in %d lines, evened %d", lang_code(l), say, a + 1, b + 1);
            if (l == lang_from_code("ja") && b) CHECK(lang_width(strrchr(lines(say, 1.0f, e), '|') + 1, 1.0f) > 24.0f, "%s ends in a letter alone", lines(say, 1.0f, e));
        }
    }
    lang_set(lang_from_code("ko")); CHECK(!strchr(lines(tr("LEVEL 3"), 1.0f, 900.0f), '|'), "one line is one line");
    lang_set(lang_from_code("th"));
    { int found = 0; for (int i = 0; i < words_count() && !found; i++) { const char *say = words_get(i, lang_get()), *z = strstr(say, "\xE2\x80\x8B"); if (z) { found = 1; const char *next, *end = lang_line(say, 1.0f, 60.0f, &next); CHECK(next > say && end > say, "Thai breaks at %s", say); } } CHECK(found, "Thai says where it may break"); }

    /* the arrow keys: a tile, the tiles under it, then rows of languages */
    for (int tiles = 2; tiles <= 4; tiles++) { int seen[64] = { 0 }, n = tiles + lang_count(), cols = lang_cols();
      for (int s0 = 0; s0 < n; s0++) for (int d = 0; d < 4; d++) { int to = lang_nav(s0, tiles, d == 0 ? -1 : d == 1, d == 2 ? -1 : d == 3); CHECK(to >= 0 && to < n, "from %d to %d of %d", s0, to, n); if (to != s0) seen[to] = 1; }
      for (int k = 0; k < n; k++) CHECK(seen[k], "%d can be reached", k);
      CHECK(lang_nav(0, tiles, 0, 1) == 1 && lang_nav(1, tiles, 0, -1) == 0 && lang_nav(1, tiles, 0, 1) == tiles && lang_nav(tiles, tiles, 0, -1) == 1 && lang_nav(tiles, tiles, 0, 1) == tiles + cols && lang_nav(tiles, tiles, -1, 0) == tiles + cols - 1, "down is down");
      if (tiles > 2) CHECK(lang_nav(tiles - 1, tiles, 1, 0) == 1 && lang_nav(tiles - 1, tiles, 0, 1) == tiles + cols - 1 && lang_nav(tiles + cols - 1, tiles, 0, -1) == tiles - 1, "and the last is over the last"); }

    { const char *q = "\xC3"; CHECK(lang_next(&q) == ' ' && lang_next(&q) == 0, "half a letter at the end is a blank, and the end is the end"); }
    { const char *q = "\xE2\x80Z"; lang_next(&q); CHECK(lang_next(&q) == 'Z', "a broken one does not eat the next"); }
    printf("%d languages, %d phrases: %d checks, %d failures\n", lang_count(), words_count(), g_n, g_bad);
    return g_bad != 0;
}
