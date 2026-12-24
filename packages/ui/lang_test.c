/* lang_test.c -- the phrases (nothing missing, the same gaps, letters the font has) and the looking up. `make test-lang`.
 * With --missing: lines on stdin, and out come the ones no language but English has (`make lang-missing`). */
#include "lang.h"
#include <stdio.h>
#include <string.h>

int words_count(void); char *words_get(int i, int l);

static int g_n, g_bad;
#define CHECK(ok, ...) do { g_n++; if (!(ok)) { g_bad++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define SAYS(en, want) do { const char *got_ = tr(en); CHECK(!strcmp(got_, want), "\"%s\" -> \"%s\", not \"%s\"", en, got_, want); } while (0)

static void gaps(const char *s, char *out) { for (; *s; s++) if (*s == '%' && (s[1] == 'd' || s[1] == 's' || s[1] == '*')) *out++ = s[1]; *out = 0; }
static int drawn(unsigned cp) {
    int ink = 0, b = glyph_base((int)cp);
    if (cp < 128) return cp >= 32;
    if (b > 32) return !glyph_mark((int)cp) || glyph_mark_row(glyph_mark((int)cp), 0) || glyph_mark_row(glyph_mark((int)cp), 1);
    for (int r = 0; r < 7; r++) ink += glyph_own_row((int)cp, r);
    return b == 0 && ink > 0;
}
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
        for (const char *s = lang_name(l); *s; ) { unsigned c = lang_next(&s); CHECK(drawn(c), "the font has U+%04X, in the name of %s", c, lang_code(l)); }
    }
    CHECK(lang_from_code("xx") == -1 && lang_from_code("") == -1 && lang_from_code(NULL) == -1, "a code that is not ours");

    for (int i = 0; i < words_count(); i++) {
        char a[32], b[32];
        gaps(words_get(i, 0), a);
        CHECK(strlen(a) <= 8 && strlen(words_get(i, 0)) < 128, "%s: too long, or too many gaps", words_get(i, 0));
        for (int l = 0; l < lang_count(); l++) {
            const char *s = words_get(i, l);
            gaps(s, b);
            CHECK(s[0], "%s has nothing in %s", words_get(i, 0), lang_code(l));
            CHECK(!strcmp(a, b), "%s: the gaps are not the same in %s: %s", words_get(i, 0), lang_code(l), s);
            for (const char *q = s; *q; ) { unsigned c = lang_next(&q); if (!drawn(c)) CHECK(0, "%s in %s: the font has no U+%04X", s, lang_code(l), c); }
        }
        for (int k = i + 1; k < words_count(); k++) if (!strcmp(words_get(i, 0), words_get(k, 0))) CHECK(0, "%s is there twice", words_get(i, 0));
    }
    for (int l = 0; l < lang_count(); l++) {        /* the two tiles are PELLEGRINO's, whose font is ASCII */
        lang_set(l);
        for (const char *s = tr("PLAY"); *s; s++) CHECK((unsigned char)*s < 128, "PLAY in %s", lang_code(l));
        for (const char *s = tr("RUNS"); *s; s++) CHECK((unsigned char)*s < 128, "RUNS in %s", lang_code(l));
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

    CHECK(lang_len("ESPAÑOL") == 7 && lang_len("ŒUFS") == 4 && lang_len("") == 0 && lang_len(NULL) == 0, "counted in letters");
    { const char *q = "\xC3"; CHECK(lang_next(&q) == ' ' && lang_next(&q) == 0, "half a letter at the end is a blank, and the end is the end"); }
    { const char *q = "\xE2\x80Z"; lang_next(&q); CHECK(lang_next(&q) == 'Z', "a broken one does not eat the next"); }
    printf("%d languages, %d phrases: %d checks, %d failures\n", lang_count(), words_count(), g_n, g_bad);
    return g_bad != 0;
}
