/* bigo_town_test.c -- `make test-bigo-town`: COZYTOWN's town by itself, no city and no screen (docs2/specs/COZYTOWN_TOWN.md).
 *
 * Forty towns, a hundred and twenty days each, and one for a thousand: that they live, that nothing is out of bounds on any morning, that no two games have the
 * same people, that somebody new does come every other day, and that everything that can happen to them does happen to somebody. `./bin/bigo_town_test say [seed
 * [days]]` tells one town's story. */
#include "bigo_town.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int town_room(void); int town_target(int, int); int town_good(int); int town_mood_level(int); int town_plots(void); int town_plot(int, int); int town_names(void); int town_surnames(void); char *town_name(int, int); char *town_surname(int); char *town_thought(int); char *town_event(int);
char *town_origin(int); char *town_child(int); char *town_turn(int); char *town_came(int); char *town_quirk(int); char *town_dream(int); char *town_dream_short(int); char *town_mood_word(int); char *town_trade_name(int); char *town_opinion(int, int); char *town_greet(int, int); int town_think(int); int town_price(int, int, int); int town_boat_every(void);
static int g_fail, g_checks; static BigoTown T, U;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { if (g_fail < 40) { printf("FAIL %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } g_fail++; } } while (0)
static int weather(unsigned seed, int beat) { unsigned h = seed * 2654435761u ^ (unsigned)(beat / 50) * 40503u; h ^= h >> 13; return h % 11u == 0 ? 2 : h % 5u == 0; }
static void clean(const char *s, const char *what) { CHECK(s[0] && !strpbrk(s, "^&*") && !strstr(s, "  ") && !strstr(s, "..\"") && strlen(s) < 260, "%s: \"%s\"", what, s); }

static void words(void) {
    for (int s = 0; s < 3; s++) for (int a = 0; a < town_names(); a++) for (int b = 0; b < a && s < 2; b++) CHECK(strcmp(town_name(s, a), town_name(s, b)), "two %s", town_name(s, a));
    for (int a = 0; a < town_surnames(); a++) for (int b = 0; b < a; b++) CHECK(strcmp(town_surname(a), town_surname(b)), "two %s", town_surname(a));
    #define ALL(F, N) for (int a = 0; a < N; a++) { CHECK(F(a)[0], #F " %d says nothing", a); for (int b = 0; b < a; b++) CHECK(strcmp(F(a), F(b)), #F " %d and %d are the same", a, b); }
    ALL(town_origin, 14) ALL(town_child, 12) ALL(town_turn, 14) ALL(town_came, 10) ALL(town_quirk, 24) ALL(town_dream, 12) ALL(town_dream_short, 12) ALL(town_thought, TT_KINDS) ALL(town_event, TE_KINDS) ALL(town_trade_name, 12)
    for (int l = 0; l < 5; l++) for (int v = 0; v < 3; v++) CHECK(town_opinion(l, v)[0] && town_greet(l, v)[0], "nothing to say at %d %d", l, v);
    for (int k = 0; k < TT_KINDS; k++) CHECK(town_think(k), "%s weighs nothing", town_thought(k));
    for (int p = 1; p < 200; p += 7) for (int t = 1; t < 40; t += 5) { int was = 1 << 30; for (int s = 0; s < 120; s++) { const int v = town_price(p, s, t); CHECK(v >= 1 && v <= was, "$%d with %d of %d", v, s, t); was = v; } }
    for (int k = 0; k < town_plots(); k++) for (int j = 0; j < k; j++) CHECK(abs(town_plot(k, 0) - town_plot(j, 0)) >= 20 || abs(town_plot(k, 1) - town_plot(j, 1)) >= 20, "plots %d and %d lie on each other", k, j);
}
static void sound(const BigoTown *t, unsigned seed) {      /* this morning nothing is what it cannot be */
    int n = 0; for (int i = 0; i < TOWN_FOLK; i++) {
        const TownFolk *f = &t->of[i]; if (!f->on) continue; n++;
        CHECK(f->mood >= 0 && f->mood <= 100 && f->skill >= 0 && f->skill <= 1000 && f->coins >= 0 && f->trade >= 0 && f->trade < 12 && f->age >= 18, "seed %u day %d: somebody is out of bounds", seed, t->day); for (int k = 0; k < TN_NEEDS; k++) CHECK(f->need[k] >= 0 && f->need[k] <= 1000, "need %d: %d", k, f->need[k]); for (int k = 0; k < TF_FACETS; k++) CHECK(f->facet[k] >= 0 && f->facet[k] <= 100, "facet");
        if (f->with) { const int w = bigo_town_slot(t, f->with); CHECK(w >= 0 && w != i && t->of[w].with == f->serial, "seed %u day %d: one of two", seed, t->day); }
        if (f->plot >= 0) CHECK(t->plot[f->plot].state > 0, "seed %u day %d: somebody lives on grass", seed, t->day); CHECK(bigo_town_slot(t, f->serial) == i, "two with one number");
        CHECK(f->until - t->now < 400, "seed %u day %d: somebody is at it for ever (%d)", seed, t->day, f->act);
        for (int j = 0; j < TOWN_FOLK; j++) { CHECK(t->like[i][j] >= -100 && t->like[i][j] <= 100 && (t->of[j].on || !t->like[i][j]), "liking"); if (j > i && t->of[j].on) { char a[48], b[48]; bigo_town_name(t, f->serial, 0, a, 48); bigo_town_name(t, t->of[j].serial, 0, b, 48); CHECK(strcmp(a, b), "seed %u: two called %s", seed, a); } }
    }
    CHECK(n == t->people && n >= 1 && n <= town_room(), "seed %u day %d: %d people, %d counted", seed, t->day, n, t->people); CHECK(t->till >= 0, "seed %u day %d: till %d", seed, t->day, t->till); for (int g = 0; g < TOWN_GOODS; g++) CHECK(t->stock[g] >= 0 && t->stock[g] < 900, "seed %u day %d: %d of %d", seed, t->day, t->stock[g], g);
    CHECK(t->book_n <= TOWN_BOOK && t->arts <= TOWN_ART, "the book");
}
static void reads(const BigoTown *t) {      /* everything there is to be read, read */
    char b[600], n[64]; for (int k = 0; k < t->book_n; k++) { bigo_town_event_says(t, &t->book[k], b, sizeof b); clean(b, "the book"); CHECK(k == 0 || t->book[k].id > t->book[k - 1].id, "the book is out of order"); }
    for (int k = 0; k < t->arts; k++) { bigo_town_art_says(t, &t->art[k], b, sizeof b); CHECK(strlen(b) > 30 && !strpbrk(b, "^&*"), "art: %s", b); }
    for (int i = 0; i < TOWN_FOLK; i++) if (t->of[i].on) { bigo_town_name(t, t->of[i].serial, 1, n, sizeof n); CHECK(strchr(n, ' ') && strlen(n) < 40, "called \"%s\"", n); bigo_town_like_what(t, i, b, sizeof b); clean(b, "what they are like"); for (int s = 0; s < 5; s++) { bigo_town_story(t, i, s, b, sizeof b); clean(b, "a story"); } for (int k = 0; k < TOWN_THINKS; k++) if (bigo_town_weigh(t, &t->of[i].think[k])) { bigo_town_think_says(t, &t->of[i].think[k], b, sizeof b); clean(b, "a thought"); } const int p = bigo_town_dream_pct(t, i); CHECK(p >= 0 && p <= 100, "a dream at %d%%", p); }
}
static void say(unsigned seed, int days) {
    bigo_town_begin(&T, seed, 1); char b[600], n[64]; for (int k = 0; k < days * TOWN_BEATS; k++) bigo_town_beat(&T, weather(seed, k));
    for (int i = 0; i < TOWN_FOLK; i++) if (T.of[i].on) { const TownFolk *f = &T.of[i]; bigo_town_name(&T, f->serial, 1, n, sizeof n); bigo_town_like_what(&T, i, b, sizeof b); printf("\n%s, %d, %s, $%d. %s. %s\n  wants %s (%d%%)\n", n, f->age, town_trade_name(f->trade), f->coins, town_mood_word(town_mood_level(f->mood)), b, town_dream_short(f->dream), bigo_town_dream_pct(&T, i)); for (int s = 0; s < 5; s++) { bigo_town_story(&T, i, s, b, sizeof b); printf("  %s\n", b); } for (int k = 0; k < TOWN_THINKS; k++) if (bigo_town_weigh(&T, &f->think[k])) { bigo_town_think_says(&T, &f->think[k], b, sizeof b); printf("   %+d %s\n", bigo_town_weigh(&T, &f->think[k]), b); } }
    printf("\n"); for (int k = 0; k < T.book_n; k++) { bigo_town_event_says(&T, &T.book[k], b, sizeof b); printf("day %3d  %s\n", T.book[k].day, b); } for (int k = 0; k < T.arts; k++) { bigo_town_art_says(&T, &T.art[k], b, sizeof b); printf("  * %s\n", b); }
}
int main(int argc, char **argv) {
    if (argc > 1) { say(argc > 2 ? (unsigned)atoi(argv[2]) : 7u, argc > 3 ? atoi(argv[3]) : 60); return 0; }
    words(); enum { N = 40, DAYS = 120 }; static int seen[TE_KINDS], thought[TT_KINDS]; static unsigned first[N]; int grew = 0, least = 99, most = 0; long mood = 0, moods = 0; int weds = 0, splits = 0, left = 0, came = 0, arts = 0, parties = 0, missed = 0, meals = 0, level[5] = { 0 };
    for (int s = 0; s < N; s++) {
        const unsigned seed = 1u + (unsigned)s * 7919u; bigo_town_begin(&T, seed, 1); sound(&T, seed); CHECK(T.people >= 8 && T.people <= 16, "seed %u: %d people on the first day", seed, T.people); CHECK(T.day == 1, "it is day %d", T.day); reads(&T);
        char who[2000] = "", n[64]; for (int i = 0; i < TOWN_FOLK; i++) if (T.of[i].on) { bigo_town_name(&T, T.of[i].serial, 1, n, sizeof n); strcat(who, n); } unsigned h = 5381u; for (char *p = who; *p; p++) h = h * 33u + (unsigned char)*p; first[s] = h; for (int j = 0; j < s; j++) CHECK(first[j] != h, "seeds %d and %d have the same people", s, j);
        int last = 1, was = T.came, gap = 0; for (int d = 0; d < DAYS; d++) {
            for (int k = 0; k < TOWN_BEATS; k++) bigo_town_beat(&T, weather(seed, d * TOWN_BEATS + k)); sound(&T, seed); if (d % 10 == 0) reads(&T); if (T.came > was) { was = T.came; last = T.day; } if (T.day - last > gap && T.people < 26 && d < 30) gap = T.day - last;
            for (int k = 0; k < T.book_n; k++) if (T.book[k].day >= T.day - 1) seen[T.book[k].kind]++; for (int i = 0; i < TOWN_FOLK; i++) if (T.of[i].on) { mood += T.of[i].mood; moods++; level[town_mood_level(T.of[i].mood)]++; for (int k = 0; k < TOWN_THINKS; k++) if (T.of[i].think[k].kind >= 0) thought[T.of[i].think[k].kind]++; } if (d == 24) grew += T.people >= 18;
        }
        CHECK(gap <= 3 * town_boat_every(), "seed %u: nobody new for %d days", seed, gap); CHECK(T.people >= 8, "seed %u: %d people after %d days", seed, T.people, DAYS); if (T.people < least) least = T.people; if (T.people > most) most = T.people; weds += T.weds; splits += T.splits; left += T.left; came += T.came; arts += T.arts; parties += T.parties; missed += T.missed; meals += T.meals;
        /* the same number is the same town; and kept and read again it goes on as it would have */
        if (s % 8) continue; static char a[262144], b[262144]; int m = bigo_town_save(&T, a, sizeof a); CHECK(m > 1000, "it does not fit (%d)", m); memset(&U, 0, sizeof U); for (const char *p = a; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL) CHECK(bigo_town_load(&U, p), "a line nobody knows: %.40s", p); bigo_town_loaded(&U); CHECK(bigo_town_save(&U, b, sizeof b) == m && !memcmp(a, b, (size_t)m), "seed %u: read again it is another town", seed); if (s == 0) printf("  a town is %d bytes\n", m); CHECK(bigo_town_save(&T, b, 500) == -1, "it does not fit, and says it does");
        for (int k = 0; k < 5 * TOWN_BEATS; k++) { bigo_town_beat(&T, 0); bigo_town_beat(&U, 0); } bigo_town_save(&T, a, sizeof a); m = bigo_town_save(&U, b, sizeof b); CHECK(!memcmp(a, b, (size_t)m), "seed %u: five days on it is another town", seed);
    }
    printf("  %d towns, %d days: %d came, %d left, %d to %d people; %d weddings, %d parted, %d parties, %d masterpieces; %d of %d dinners missed; mood %.0f (%d %d %d %d %d)\n", N, DAYS, came, left, least, most, weds, splits, parties, arts, missed, meals + missed, (double)mood / (double)moods, level[0], level[1], level[2], level[3], level[4]);
    for (int k = 0; k < TE_KINDS; k++) if (k != TE_FOUNDED && k != TE_YOU && k != TE_YOU_GAVE) CHECK(seen[k] > 0, "in %d towns it never happened: %s", N, town_event(k)); for (int k = 0; k < TT_KINDS; k++) if (k != TT_YOU_GAVE && k != TT_YOU_TALKED) CHECK(thought[k] > 0, "nobody ever thought: %s", town_thought(k));
    CHECK(grew >= N * 3 / 4, "%d of %d towns had grown by the 25th day", grew, N); CHECK(left > N && left < came / 2, "%d left of %d", left, came); CHECK(missed * 12 < meals, "%d dinners missed of %d", missed, meals); CHECK(mood / moods > 45 && mood / moods < 72, "the mood is %ld", mood / moods); CHECK(level[0] + level[1] > 0 && level[4] > 0 && (level[0] + level[1]) * 4 < moods, "everybody is the same");
    /* a thousand days of one; and you */
    bigo_town_begin(&T, 99u, 1); for (int k = 0; k < 1000 * TOWN_BEATS; k++) { bigo_town_beat(&T, weather(99u, k)); if (k % TOWN_BEATS == 0) sound(&T, 99u); } CHECK(T.people > 20 && T.came > 50, "after a thousand days: %d people, %d came", T.people, T.came); reads(&T);
    bigo_town_begin(&T, 5u, 1); int i = 0; while (!T.of[i].on) i++; const int was = T.of[i].mood; bigo_town_you_came(&T); bigo_town_you_came(&T); { int n = 0; for (int k = 0; k < T.book_n; k++) n += T.book[k].kind == TE_YOU; CHECK(n == 1, "you came %d times", n); } bigo_town_you_talk(&T, i); const int once = T.of[i].you; bigo_town_you_talk(&T, i); CHECK(once > 0 && T.of[i].you == once, "twice in a day"); T.of[i].want = 11; bigo_town_you_give(&T, i, 11, 1); CHECK(T.of[i].you > once && T.of[i].want == -1 && T.of[i].mood >= was, "a present");
    { const int p = bigo_town_price(&T, 5), s = T.stock[5], got = bigo_town_you_trade(&T, 5, 10); CHECK(got > 0 && got <= 10 * p && T.stock[5] == s + 10 && bigo_town_price(&T, 5) <= p, "ten planks: $%d at $%d", got, p); const int cost = bigo_town_you_trade(&T, 5, -10); CHECK(cost >= got && T.stock[5] == s, "money from nothing: $%d, $%d", got, cost); }
    { int k = 0; while (T.plot[k].owner || T.plot[k].state) k++; CHECK(bigo_town_you_plot(&T, k) && !bigo_town_you_plot(&T, k + 1 < TOWN_PLOTS ? k + 1 : 0), "one house"); int d = 0; for (; d < 60 && T.plot[k].state != 2; d++) for (int e = 0; e < TOWN_BEATS; e++) bigo_town_beat(&T, 0); CHECK(T.plot[k].state == 2 && T.plot[k].owner == -1, "your house is not up after %d days", d); printf("  your house was up in %d days\n", d); for (int e = 0; e < 90 * TOWN_BEATS; e++) bigo_town_beat(&T, 0); CHECK(T.plot[k].owner == -1 && T.plot[k].state == 2, "somebody has moved into your house"); reads(&T); }
    printf("%s: %d checks, %d failed\n", g_fail ? "FAIL" : "OK", g_checks, g_fail); return g_fail != 0;
}
