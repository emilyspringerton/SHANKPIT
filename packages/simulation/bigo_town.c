/* bigo_town.c -- see bigo_town.h. */
#include "bigo_town.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* PARENA: bigo_town_rules.c, bigo_town_words.c; and a good's name and price, bigo_cozy_rules.c */
int town_good(int); int town_target(int, int); int town_price(int, int, int); int town_food(int); int town_trades(void); int town_makes(int, int); int town_takes(int, int); int town_takes_n(int, int); int town_yield(int, int, int, int, int);
int town_tool(int); int town_wants_trade(int, int); int town_site_of(int); int town_out_of_doors(int); int town_facet_nudge(int, int, int); int town_grow(int, int, int, int); int town_score(int, int, int, int, int, int); int town_beats(int, int);
int town_compat(int, int, int, int, int, int, int, int, int); int town_row_pct(int, int, int, int); int town_think(int); int town_think_days(int); int town_mood(int, int, int); int town_dream_of(int, int); int town_dream_at(int); int town_house(int); int town_plots(void);
int town_boat_every(void); int town_room(void); int town_beds(void); int town_founders(void); int town_before(void); int town_low_days(void); int town_low(void); int town_itch(int, int, int, int, int); int town_dues(int); int town_wall(int); int town_tie_likes(int); int town_tie_back(int); int town_event_good(int); int town_event_worth(int); int town_you(int);
int town_names(void); char *town_name(int, int); int town_surnames(void); char *town_surname(int); char *town_trade_name(int); char *town_facet_word(int, int); char *town_origin(int); char *town_child(int); char *town_turn(int); char *town_came(int); char *town_tie(int); int town_quirks(void); char *town_quirk(int);
char *town_dream(int); char *town_dream_short(int); char *town_thought(int); char *town_event(int); char *town_art_form(int); char *town_art_word(int); char *town_art_says(void);
char *snug_good_name(int); int snug_good_price(int);

static unsigned mix(unsigned h, unsigned k) { h ^= k * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16); }
static int rnd(BigoTown *t, int n) { t->rng = t->rng * 1103515245u + 12345u; return n < 1 ? 0 : (int)((t->rng >> 8) % (unsigned)n); }
static int chance(BigoTown *t, int pct) { return rnd(t, 100) < pct; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
#define F(I) (&t->of[I])
#define EACH(I) for (int I = 0; I < TOWN_FOLK; I++) if (t->of[I].on)
static int hour(const BigoTown *t) { return t->now % TOWN_BEATS / 6; }
static int base(int g) { return snug_good_price(town_good(g)); }
int bigo_town_price(const BigoTown *t, int g) { return g < 0 || g >= TOWN_GOODS ? 0 : town_price(base(g), t->stock[g], town_target(g, t->people)); }
int bigo_town_short(const BigoTown *t, int g) { return t->stock[g] * 4 < town_target(g, t->people); }
int bigo_town_slot(const BigoTown *t, int serial) { if (serial > 0) EACH(i) if (t->of[i].serial == serial) return i; return -1; }

/* ---- who somebody is --------------------------------------------------------------------------------------------------------------------------------- */
static unsigned own(const BigoTown *t, int serial) { return mix(mix(t->seed ^ 0x70337u, (unsigned)serial), 0xC0127u); }      /* a number for life */
void bigo_town_look(const BigoTown *t, int serial, CitizenAvatar *out) {
    const unsigned h = own(t, serial); citizen_avatar_build(out, h | 1u, (int)(h >> 7 & 63u), (int)(h >> 13) % 5, (int)(h >> 3) % 101, (int)(h >> 9) % 101, (int)(h >> 15) % 101, (int)(h >> 5) % 101, (int)(h >> 11) % 101);
}
static int sex_of(const BigoTown *t, int serial) { CitizenAvatar a; bigo_town_look(t, serial, &a); return mix(own(t, serial), 77u) % 9u == 0u ? 2 : a.sex_bias < 500 ? 0 : 1; }
void bigo_town_name(const BigoTown *t, int serial, int whole, char *out, int size) {
    if (serial < 0) { snprintf(out, (size_t)size, "you"); return; } if (!serial) { out[0] = 0; return; }
    const int f = serial < TOWN_SERIALS && t->fam[serial] > 0 ? t->fam[serial] : serial; const char *first = town_name(sex_of(t, serial), (int)(mix(own(t, serial), 5u) % (unsigned)town_names()));
    /* nobody is called what the one before them was: the second of a name has it with the surname, always */
    if (whole) snprintf(out, (size_t)size, "%s %s", first, town_surname((int)(mix(own(t, f), 6u) % (unsigned)town_surnames()))); else snprintf(out, (size_t)size, "%s", first);
}
static int name_taken(const BigoTown *t, int serial) {
    char a[48], b[48]; bigo_town_name(t, serial, 0, a, sizeof a); EACH(i) { bigo_town_name(t, t->of[i].serial, 0, b, sizeof b); if (!strcmp(a, b)) return 1; } return 0;
}
/* a name out of somebody's past: nobody here has it */
static void past(const TownFolk *f, int which, char *out, int size) { const int n = which ? f->other * 7 + 1291 : f->other; snprintf(out, (size_t)size, "%s %s", town_name((n >> 8) % 3, (n & 255) % town_names()), town_surname((n >> 5) % town_surnames())); }

void bigo_town_fill(char *out, int size, const char *s, const char *a, const char *b, const char *what) {
    int n = 0, begins = 1; for (; *s && n < size - 1; s++) {
        const char *w = *s == '^' ? a : *s == '&' ? b : *s == '*' ? what : NULL; if (!w) { out[n++] = *s; begins = *s == '.' || *s == '?' || *s == '!' ? 1 : *s == ' ' ? begins : 0; continue; }
        for (const char *p = w; *p && n < size - 1; p++) { out[n++] = begins && *p >= 'a' && *p <= 'z' ? (char)(*p - 32) : *p; begins = 0; }
    } out[n] = 0;
}
/* a good in the middle of a sentence */
static void thing(int g, char *out, int size) { const char *w = g >= 0 && g < TOWN_GOODS ? snug_good_name(town_good(g)) : "something"; int n = 0; if (g == 7 || (g >= 9 && g <= 11) || g == 13) { static const char *const A[5] = { "a mug", "a good pick", "a warm hat", "a chair", "a trinket" }; snprintf(out, (size_t)size, "%s", A[g == 7 ? 0 : g == 13 ? 4 : g - 8]); return; } for (; w[n] && n < size - 1; n++) out[n] = w[n] >= 'A' && w[n] <= 'Z' ? (char)(w[n] + 32) : w[n]; out[n] = 0; }
const TownEvent *bigo_town_event(const BigoTown *t, int id) { for (int k = t->book_n - 1; k >= 0 && id > 0; k--) if (t->book[k].id == id) return &t->book[k]; return NULL; }
void bigo_town_event_says(const BigoTown *t, const TownEvent *e, char *out, int size) {
    char a[48], b[48], w[80]; bigo_town_name(t, e->a, 1, a, sizeof a); bigo_town_name(t, e->b, 1, b, sizeof b);
    switch (e->kind) {
    case TE_TRADE: { const char *q = town_trade_name(e->what); snprintf(w, sizeof w, "%s %s", strchr("aeiou", q[0]) ? "an" : "a", q); break; }
    case TE_DREAM: snprintf(w, sizeof w, "%s", town_dream_short(e->what)); break;
    case TE_ART: snprintf(w, sizeof w, "%s", e->what >= 0 ? town_art_word(e->what) : ""); break;
    case TE_LEFT: snprintf(w, sizeof w, "%s", e->n == 2 ? ", to see what else there is" : e->n == 1 ? ", and did not look round" : ""); break;
    case TE_PARTY: case TE_HUNGRY: snprintf(w, sizeof w, "%d", e->n); break;
    case TE_BUMPER: { char g[40]; thing(e->what, g, sizeof g); snprintf(w, sizeof w, "%d %s", e->n, e->what == 13 ? "trinkets" : e->what == 7 ? "mugs" : g); break; }
    default: thing(e->what, w, sizeof w); break;
    }
    bigo_town_fill(out, size, town_event(e->kind == TE_HOUSE && e->a == e->b ? 26 : e->kind), a, b, w);
}
void bigo_town_think_says(const BigoTown *t, const TownThink *k, char *out, int size) { char a[48], w[48]; bigo_town_name(t, k->who, 0, a, sizeof a); thing(k->what, w, sizeof w); bigo_town_fill(out, size, town_thought(k->kind), a, "", w); }
void bigo_town_story(const BigoTown *t, int i, int n, char *out, int size) {
    const TownFolk *f = F(i); char o[48], a[48]; past(f, n == 2, o, sizeof o); bigo_town_name(t, f->tie_to, 0, a, sizeof a);
    if (n == 4 && f->tie >= 0) { bigo_town_fill(out, size, town_tie(f->tie), a, o, ""); return; }
    bigo_town_fill(out, size, n == 0 ? town_origin(f->origin) : n == 1 ? town_child(f->child) : n == 2 ? town_turn(f->turn) : n == 3 ? town_dream(f->dream) : town_came(f->came), a, o, "");
}
void bigo_town_like_what(const BigoTown *t, int i, char *out, int size) {      /* the three that stand out the most */
    const TownFolk *f = F(i); int n = 0, had = 0; out[0] = 0;
    for (int k = 0; k < 3 && n < size; k++) {
        int at = -1, far_ = 17; for (int q = 0; q < TF_FACETS; q++) { const int d = f->facet[q] > 50 ? f->facet[q] - 50 : 50 - f->facet[q]; if (!(had >> q & 1) && d >= far_) { far_ = d + 1; at = q; } }
        if (at < 0) break; had |= 1 << at; n += snprintf(out + n, (size_t)(size - n), "%s%s", n ? ", " : "", town_facet_word(at, f->facet[at] > 50));
    }
    if (n < size) snprintf(out + n, (size_t)(size - n), "%s%s", n ? "; " : "", town_quirk(f->quirk));
    if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
}
void bigo_town_art_says(const BigoTown *t, const TownArt *a, char *out, int size) {
    char who[48], to[48] = "", ev[200]; bigo_town_name(t, a->by, 1, who, sizeof who); bigo_town_event_says(t, &a->shows, ev, sizeof ev); if (a->to) bigo_town_name(t, a->to, 1, to, sizeof to);
    snprintf(out, (size_t)size, "%s: %s, by %s. %s: %s%s%s%s", town_art_word(a->word), town_art_form(a->trade), who, town_art_says(), ev, a->to ? " It was made for " : "", to, a->to ? "." : "");
}

/* ---- the book, and what stays with people ----------------------------------------------------------------------------------------------------------- */
static void hears(BigoTown *t, int i, int id) { TownFolk *f = F(i); for (int k = 0; k < TOWN_HEARD; k++) if (f->heard[k] == id) return; memmove(f->heard + 1, f->heard, sizeof f->heard - sizeof f->heard[0]); f->heard[0] = id; }
static int writes(BigoTown *t, int kind, int a, int b, int what, int n) {
    if (t->book_n >= TOWN_BOOK) {      /* out goes what is worth the least, and of that the oldest. The last two weeks are never touched */
        int at = 0, least = 1 << 30; for (int k = 0; k < t->book_n; k++) { const int w = town_event_worth(t->book[k].kind) * 100 + (t->book[k].day > t->day - 14 ? 100000 : 0) + k / 4; if (w < least) { least = w; at = k; } }
        memmove(&t->book[at], &t->book[at + 1], (size_t)(t->book_n - at - 1) * sizeof t->book[0]); t->book_n--;
    }
    TownEvent *e = &t->book[t->book_n++]; *e = (TownEvent){ ++t->ids, t->day, kind, a, b, what, n };
    const int i = bigo_town_slot(t, a), j = bigo_town_slot(t, b); if (i >= 0) hears(t, i, e->id); if (j >= 0) hears(t, j, e->id);
    if (town_event_worth(kind) >= 50) t->news = e->id;
    return e->id;
}
int bigo_town_weigh(const BigoTown *t, const TownThink *k) { const int v = town_think(k->kind), days = town_think_days(k->kind), old = t->day - k->day; return k->kind < 0 || old >= days ? 0 : v * (days - old) / days; }
static void minds(BigoTown *t, int i, int kind, int who, int what) {
    TownFolk *f = F(i); int at = -1; for (int k = 0; k < TOWN_THINKS; k++) if (f->think[k].kind == kind && (f->think[k].who == who || town_think_days(kind) < 2)) at = k;      /* the same again: as new, and no more than that */
    if (at < 0) { int least = 1 << 30; for (int k = 0; k < TOWN_THINKS; k++) { int w = abs(bigo_town_weigh(t, &f->think[k])); if (w < least) { least = w; at = k; } } if (least > abs(town_think(kind))) return; }
    f->think[at] = (TownThink){ kind, who, what, t->day };
}
static void feels(BigoTown *t, int i) { TownFolk *f = F(i); int good = 0, bad = 0; for (int k = 0; k < TOWN_THINKS; k++) { const int w = bigo_town_weigh(t, &f->think[k]); if (w > 0) good += w; else bad -= w; } f->mood = town_mood(f->facet[TF_CHEER], good, bad); }
static int lately(const BigoTown *t, int kind, int a, int b, int days);
static void likes(BigoTown *t, int i, int j, int by) {      /* i thinks so much more of j. The fonder, the slower */
    if (i == j || i < 0 || j < 0) return; int *v = &t->like[i][j]; const int was = *v; if (by > 0 && *v > 0) by = (by * (115 - *v) + rnd(t, 100)) / 100; *v = clampi(*v + by, -100, 100);
    if (was < 62 && *v >= 62 && t->like[j][i] >= 62 && F(i)->with != F(j)->serial && !lately(t, TE_FRIENDS, F(i)->serial, F(j)->serial, 99999)) writes(t, TE_FRIENDS, F(i)->serial, F(j)->serial, 0, 0);
}
static void both(BigoTown *t, int i, int j, int by) { likes(t, i, j, by); likes(t, j, i, by); }
static int lately(const BigoTown *t, int kind, int a, int b, int days) { for (int k = t->book_n - 1; k >= 0 && t->book[k].day >= t->day - days; k--) { const TownEvent *e = &t->book[k]; if (e->kind == kind && ((e->a == a && e->b == b) || (e->a == b && e->b == a))) return e->id; } return 0; }
static void says(BigoTown *t, int a, int b, int topic, int what) { if (t->said_n >= 4) { memmove(t->said, t->said + 1, sizeof t->said - sizeof t->said[0]); t->said_n = 3; } t->said[t->said_n].a = a; t->said[t->said_n].b = b; t->said[t->said_n].topic = topic; t->said[t->said_n].what = what; t->said[t->said_n++].beat = t->now; }

/* ---- what they are after ------------------------------------------------------------------------------------------------------------------------------ */
static int friends(const BigoTown *t, int i) { int n = 0; EACH(j) n += j != i && t->like[i][j] >= 60 && t->like[j][i] >= 50; return n; }
int bigo_town_dream_pct(const BigoTown *t, int i) {
    const TownFolk *f = F(i); const int at = town_dream_at(f->dream); int v = 0;
    switch (f->dream) {
    case 0: v = f->plot >= 0 && t->plot[f->plot].state == 2 ? 3 : f->plot >= 0 ? 1 : 0; break;
    case 1: v = f->skill; break;
    case 2: v = f->with ? 1 : 0; break;
    case 3: v = f->coins; break;
    case 4: v = friends(t, i); break;
    case 5: for (int k = 0; k < t->arts; k++) v |= t->art[k].by == f->serial; break;
    case 6: v = f->walks; break;
    case 7: v = f->guests; break;
    case 8: v = t->day - (f->rows_day > f->dream_from ? f->rows_day : f->dream_from); break;
    case 9: v = f->fed; break;
    case 10: v = f->taught; break;
    default: for (int k = 0; k < TOWN_THINKS; k++) v |= f->think[k].kind == TT_MADE_UP && f->think[k].day >= f->dream_from; break;
    }
    return clampi(v * 100 / (at < 1 ? 1 : at), 0, 100);
}
static void dreams_on(BigoTown *t, int i) {
    TownFolk *f = F(i); if (t->day - f->dream_from < 2 || bigo_town_dream_pct(t, i) < 100) return;
    writes(t, TE_DREAM, f->serial, 0, f->dream, 0); minds(t, i, TT_DREAM, 0, 0); f->dreams++; const int was = f->dream;
    for (int k = 0; k < 20; k++) { f->dream = town_dream_of(f->turn, 62 + rnd(t, 38)); f->dream_from = t->day; if (f->dream != was && bigo_town_dream_pct(t, i) < 60) break; }      /* there is always something */
    if (f->dream == 9) f->fed = 0; if (f->dream == 6) f->walks = 0; if (f->dream == 10) f->taught = 0; if (f->dream == 7) f->guests = 0;
}

/* ---- the boat --------------------------------------------------------------------------------------------------------------------------------------------- */
static int short_of(const BigoTown *t, int trade) { int n = 0; EACH(i) n += t->of[i].trade == trade; const int out = town_makes(trade, 0), eat = town_food(0) && t->stock[0] + t->stock[1] + t->stock[3] < t->people && (trade < 2); return town_wants_trade(trade, t->people + 1) - 10 * n + (out >= 0 && !t->stock[out] ? 5 : 0) + (eat ? 14 : 0); }
static int comes(BigoTown *t, int trade) {
    int i = 0; while (i < TOWN_FOLK && t->of[i].on) i++; if (i >= TOWN_FOLK || t->serials + 1 >= TOWN_SERIALS) return -1;
    do { t->serials++; t->fam[t->serials < TOWN_SERIALS ? t->serials : 0] = 0; } while (t->serials < TOWN_SERIALS - 1 && name_taken(t, t->serials));
    const int s = t->serials; const unsigned h = own(t, s); TownFolk *f = F(i); memset(f, 0, sizeof *f);
    #define R(K, N) ((int)(mix(h, 100u + (unsigned)(K)) % (unsigned)(N)))
    f->on = 1; f->serial = s; f->age = 19 + R(1, 26) + R(2, 26); f->origin = R(3, 14); f->child = R(4, 12); f->turn = R(5, 14); f->came = R(6, 10); f->quirk = R(7, town_quirks()); f->other = R(8, 65536);
    for (int k = 0; k < TF_FACETS; k++) f->facet[k] = clampi((R(20 + k, 101) + R(30 + k, 101)) / 2 + town_facet_nudge(0, f->origin, k) + town_facet_nudge(1, f->child, k) + town_facet_nudge(2, f->turn, k), 0, 100);
    f->loves = R(40, 3) ? R(41, 4) : 7 + R(42, 7); if (f->loves == 2) f->loves = 3; if (f->loves == 8) f->loves = 12; f->hates = R(43, 2) ? (R(44, 2) ? 0 : 1) : 3; if (f->hates == f->loves) f->hates = f->loves == 0 ? 1 : 0; f->rain = R(45, 4) == 0;
    if (trade < 0) { int best = -999; for (int q = 0; q < town_trades(); q++) { const int v = short_of(t, q) + rnd(t, 14); if (v > best) { best = v; trade = q; } } }      /* (word gets round what is wanted) */
    f->trade = trade; f->skill = clampi(160 + 9 * (f->age - 18) + R(46, 220) + f->facet[TF_DRIVE], 120, 860); f->dream = town_dream_of(f->turn, R(47, 100)); f->dream_from = t->day; f->coins = 20 + R(48, 30) + f->facet[TF_THRIFT] / 4; f->tool = town_tool(trade) ? 60 : 0;
    #undef R
    f->plot = -1; f->tie = -1; f->site = TS_JETTY; f->act = TA_IDLE; f->until = t->now + 2; f->want = -1; f->want_from = f->here = t->day; f->guilt = 0; for (int k = 0; k < TOWN_THINKS; k++) f->think[k].kind = -1; for (int k = 0; k < TN_NEEDS; k++) f->need[k] = 150 + rnd(t, 250);
    for (int j = 0; j < TOWN_FOLK; j++) t->like[i][j] = t->like[j][i] = 0;
    t->people++; t->came++; writes(t, TE_CAME, s, 0, 0, 0);
    if (t->people > 3 && chance(t, 34)) {      /* somebody knows somebody */
        int n = rnd(t, t->people - 1), j = -1; EACH(k) if (k != i && n-- == 0) j = k;
        if (j >= 0) { f->tie = rnd(t, 5); f->tie_to = F(j)->serial; if (f->tie == 2 && F(j)->with) f->tie = 1; if (f->tie == 0) { const int of = t->fam[F(j)->serial] ? t->fam[F(j)->serial] : F(j)->serial; t->fam[s] = of; } t->like[i][j] = town_tie_likes(f->tie); t->like[j][i] = town_tie_back(f->tie); if (f->tie < 2) minds(t, j, TT_TALK, s, 0); }
    }
    feels(t, i); return i;
}
static void apart(BigoTown *t, int i) { TownFolk *f = F(i); const int j = bigo_town_slot(t, f->with); f->with = 0; if (j >= 0) F(j)->with = 0; }
static void goes(BigoTown *t, int i) {
    TownFolk *f = F(i); const int s = f->serial; writes(t, TE_LEFT, s, 0, 0, f->leaves); t->left++;
    EACH(j) if (j != i && (t->like[j][i] >= 45 || F(j)->with == s)) minds(t, j, TT_GONE, s, 0);
    if (f->with) apart(t, i);
    if (f->plot >= 0 && t->plot[f->plot].owner == s) { int heir = 0; EACH(j) if (j != i && t->of[j].plot == f->plot) heir = t->of[j].serial; t->plot[f->plot].owner = heir; }
    memset(f, 0, sizeof *f); t->people--; for (int j = 0; j < TOWN_FOLK; j++) t->like[i][j] = t->like[j][i] = 0;
}

/* ---- a roof ------------------------------------------------------------------------------------------------------------------------------------------------- */
static void housing(BigoTown *t) {
    for (int k = 0; k < TOWN_PLOTS; k++) if (t->plot[k].owner > 0) { const int o = bigo_town_slot(t, t->plot[k].owner); if (o < 0 || F(o)->plot != k) { t->plot[k].owner = 0; EACH(i) if (F(i)->plot == k) t->plot[k].owner = F(i)->serial; } }
    EACH(i) {
        TownFolk *f = F(i); if (f->plot >= 0 || f->leaves) continue; const int w = bigo_town_slot(t, f->with); int at = -1;
        if (w >= 0 && F(w)->plot >= 0 && t->plot[F(w)->plot].state == 2) { f->plot = F(w)->plot; continue; }
        for (int k = 0; k < TOWN_PLOTS && at < 0; k++) if (t->plot[k].state == 2 && !t->plot[k].owner) at = k;
        for (int k = 0; k < TOWN_PLOTS && at < 0; k++) if (t->plot[k].state == 1 && !t->plot[k].owner) at = k;      /* (somebody went away and left it half done) */
        if (at < 0) { int going = 0; for (int k = 0; k < TOWN_PLOTS; k++) going += t->plot[k].state == 1; for (int k = 0; k < TOWN_PLOTS; k++) going += t->plot[k].state ? 0 : 100; if (going % 100 < 3 && going >= 300) for (int tries = 0; tries < 60 && at < 0; tries++) { int k = tries < 30 ? rnd(t, 12) : rnd(t, TOWN_PLOTS); if (!t->plot[k].state && !t->plot[k].owner) at = k; } }
        if (at < 0) continue; TownPlot *p = &t->plot[at]; if (p->state == 2) minds(t, i, TT_HOUSE, 0, 0); else if (!p->state) { memset(p, 0, sizeof *p); p->state = 1; } p->owner = f->serial; f->plot = at;
    }
}
static void stands(BigoTown *t, int k, int by) {      /* is it one now? by: who put in the last nail */
    TownPlot *p = &t->plot[k]; if (p->state != 1 || p->work < town_house(2) || p->planks < town_house(0) || p->logs < town_house(1)) return;
    p->state = 2; p->leaks = 0; t->houses++; if (p->owner) writes(t, TE_HOUSE, p->owner, by ? by : p->owner, 0, 0); EACH(j) if (F(j)->plot == k) minds(t, j, TT_HOUSE, 0, 0);
}
static void carts(BigoTown *t) {      /* what there is goes to what is being built */
    for (int k = 0; k < TOWN_PLOTS; k++) { TownPlot *p = &t->plot[k]; if (p->state != 1) continue; while (p->planks < town_house(0) && t->stock[5] > 0) { t->stock[5]--; p->planks++; } while (p->logs < town_house(1) && t->stock[4] > 2) { t->stock[4]--; p->logs++; } stands(t, k, 0); }
}
static int ready(const BigoTown *t, int k) { const TownPlot *p = &t->plot[k]; return p->state == 1 ? p->work < town_house(2) && p->work * town_house(0) < (p->planks + 1) * town_house(2) && p->planks + p->logs >= 3 : p->state == 2 && p->leaks && p->owner && t->stock[5] >= 2; }

/* ---- what next ------------------------------------------------------------------------------------------------------------------------------------------------ */
static int awake(const BigoTown *t, int i) { return t->of[i].on && t->of[i].act != TA_SLEEP && t->of[i].act != TA_CRAFT && !t->of[i].leaves; }
static int home_of(const BigoTown *t, int i) { const TownFolk *f = F(i); return f->plot >= 0 && t->plot[f->plot].state == 2 ? f->plot : TS_INN; }
static int place(const BigoTown *t, int i) { const int s = town_site_of(t->of[i].trade); return s >= 0 ? TOWN_AT + s : home_of(t, i) == TS_INN ? TS_MARKET : home_of(t, i); }      /* (without a house: on a trestle at the market) */
static void sets(BigoTown *t, int i, int act, int site, int pal) { TownFolk *f = F(i); f->was = f->act; f->act = act; f->site = site; f->pal = pal; f->until = t->now + town_beats(act, rnd(t, 10)); }
int bigo_town_wants(const BigoTown *t, int i) { return t->of[i].want; }
static void wishes(BigoTown *t, int i) {      /* there is always something one could do with */
    TownFolk *f = F(i); if (f->want >= 0) return; if (town_tool(f->trade) && f->tool < 6) f->want = 9; else if (f->loves >= 7 && f->loves != 12 && chance(t, 30)) f->want = f->loves; else if (t->day - f->want_from >= 3 && chance(t, 40)) { static const int W[6] = { 7, 10, 11, 7, 13, 10 }; f->want = W[rnd(t, 6)]; } if (f->want >= 0) f->want_from = t->day;
}
static int fondest(BigoTown *t, int i, int up) {
    int at = -1, best = -9999; EACH(j) if (j != i && awake(t, j) && F(j)->act != TA_BOAT) { const int v = t->like[i][j] * 2 + rnd(t, 70) + (F(j)->mood < 34 && F(i)->facet[TF_WARMTH] > 55 ? 50 : 0) + (F(i)->with == F(j)->serial ? 40 : 0); if (t->like[i][j] > -25 && v > best) { best = v; at = j; } } (void)up; return at;
}
static int for_work(const BigoTown *t, int i, int *which) {      /* what there is to work with; 0 nothing */
    const TownFolk *f = F(i); *which = 0; if (f->trade == 11) return 1;
    if (town_makes(f->trade, 1) >= 0) { const int a = town_makes(f->trade, 0), b = town_makes(f->trade, 1), pa = t->stock[a] * 100 / town_target(a, t->people), pb = t->stock[b] * 100 / town_target(b, t->people); *which = pb < pa; }      /* whichever there is less of */
    for (int k = 0; k < 2; k++) { const int in = town_takes(f->trade, *which); if (in < 0 || t->stock[in] >= town_takes_n(f->trade, *which)) return !(t->wet == 2 && town_out_of_doors(f->trade)); if (town_makes(f->trade, 1) < 0) break; *which ^= 1; }
    return 0;
}
static void decide(BigoTown *t, int i) {
    TownFolk *f = F(i); const int h = hour(t); int which, best = TA_IDLE, top = -998, site = f->site, pal = 0;
    if (f->leaves && h >= 6 && h < 12) { sets(t, i, TA_BOAT, TS_JETTY, 0); f->until = t->now + 200; return; }
    if (f->inspired > 0 && h >= 6 && h < 23 && f->need[TN_TIRED] < 950) { sets(t, i, TA_CRAFT, home_of(t, i) == TS_INN ? TS_MARKET : home_of(t, i), 0); return; }
    if (t->party_until > t->now && t->party_by && f->serial != t->party_by) { const int j = bigo_town_slot(t, t->party_by); if (j >= 0 && f->act != TA_PARTY && t->like[i][j] > -12 && rnd(t, 100) < 35 + f->facet[TF_WARMTH] / 2 + t->like[i][j] / 2) { sets(t, i, TA_PARTY, t->party_site, 0); f->until = t->party_until; minds(t, i, TT_PARTY, t->party_by, 0); F(j)->guests++; return; } }
    const int buddy = fondest(t, i, 1), can = for_work(t, i, &which); int fix = -1, fixes = -999, dear = -1;
    for (int k = 0; k < TOWN_PLOTS; k++) if (ready(t, k)) { const int o = bigo_town_slot(t, t->plot[k].owner), v = (t->plot[k].owner == f->serial ? 420 : o >= 0 ? t->like[i][o] * 2 : 60) + (f->trade == 4 ? 460 : 0) + f->facet[TF_WARMTH]; if (v > fixes) { fixes = v; fix = k; } }
    if (f->want >= 0 && t->stock[f->want] > 0 && f->coins >= bigo_town_price(t, f->want) + (town_food(f->want) ? 0 : 6)) dear = f->want;
    for (int k = TA_SLEEP; k <= TA_PLAY; k++) {
        int need = 0, facet = 50, x = 0, s = f->site, p = 0;
        switch (k) {
        case TA_SLEEP: need = f->need[TN_TIRED]; s = home_of(t, i); break;
        case TA_EAT: need = f->need[TN_HUNGRY]; s = rnd(t, 3) && home_of(t, i) != TS_INN ? home_of(t, i) : TS_INN; break;
        case TA_WORK: if (!can && f->idle > 1) continue; need = f->need[TN_RESTLESS]; facet = f->facet[TF_DRIVE]; x = f->coins < 15 ? 160 : 0; s = place(t, i); if (t->wet == 2 && town_out_of_doors(f->trade)) continue; break;
        case TA_BUILD: if (fix < 0) continue; facet = f->facet[TF_DRIVE]; x = fixes; s = fix; break;
        case TA_VISIT: if (buddy < 0) continue; need = f->need[TN_LONELY]; x = t->like[i][buddy]; s = F(buddy)->site; p = 1 + buddy; break;
        case TA_INN: need = f->need[TN_LONELY] / 2 + f->need[TN_BORED] / 2; x = f->trade == 9 ? 500 : 0; s = TS_INN; break;
        case TA_WALK: if (t->wet && !f->rain) continue; need = f->need[TN_BORED]; facet = f->facet[TF_CURIOSITY]; s = TS_MARKET + 1 + rnd(t, TS_END - TS_MARKET - 1); break;
        case TA_SHOP: if (dear < 0) continue; x = 760; s = TS_MARKET; break;
        case TA_MOPE: s = home_of(t, i); break;
        case TA_GIFT: if (!f->gift || buddy < 0 || t->like[i][buddy] < 35) continue; x = 900; s = F(buddy)->site; p = 1 + buddy; break;
        case TA_PLAY: if (f->trade != 11) continue; facet = f->facet[TF_CHEER]; s = t->wet ? TS_INN : TS_SQUARE; break;
        default: continue;
        }
        int v = town_score(k, h, need, facet, f->mood, x); if (v <= -500) continue; v += rnd(t, 180) - (k != TA_SLEEP && k != TA_WORK && f->was == k ? 120 : 0); if (v > top) { top = v; best = k; site = s; pal = p; }
    }
    sets(t, i, best, site, pal);
}

/* ---- and when they are through with it ---------------------------------------------------------------------------------------------------------------------------- */
static void dines(BigoTown *t, int i) {
    TownFolk *f = F(i); int at = -1, best = -9999; for (int g = 0; g < 4; g++) { if (!town_food(g) || t->stock[g] < 1) continue; const int p = bigo_town_price(t, g), v = 6 * town_food(g) + (g == f->loves ? 14 : 0) - (g == f->hates ? 16 : 0) - p * (40 + f->facet[TF_THRIFT]) / 100 + rnd(t, 8) - (p > f->coins ? 12 : 0); if (v > best) { best = v; at = g; } }
    if (at < 0) { f->need[TN_HUNGRY] = 520; if (hour(t) >= 17) { minds(t, i, TT_HUNGRY, 0, 0); t->hungry_today++; } t->missed++; return; }
    const int p = bigo_town_price(t, at), pays = p < f->coins ? p : f->coins; f->coins -= pays; t->till += pays; t->stock[at]--; t->meals++; f->need[TN_HUNGRY] = 0; if (pays < p) minds(t, i, TT_BROKE, 0, at);      /* (nobody is turned away) */
    minds(t, i, at == f->loves ? TT_LOVED : at == f->hates ? TT_HATED : TT_DINNER, 0, at);
}
static void works(BigoTown *t, int i) {
    TownFolk *f = F(i); int which; f->need[TN_RESTLESS] = 0; f->need[TN_TIRED] = clampi(f->need[TN_TIRED] + 60, 0, 1000);
    if (f->trade == 11) { if (rnd(t, 1000) > f->skill - 100) f->skill = clampi(f->skill + 2, 0, 1000); return; }      /* practising */
    if (!for_work(t, i, &which)) { f->idle++; const int in = town_takes(f->trade, 0); if (in >= 0) minds(t, i, TT_NO_WORK, 0, in); if (in >= 0 && t->short_day[in] < t->day - 16) { t->short_day[in] = t->day; writes(t, TE_SHORT, 0, 0, in, 0); } return; }
    const int in = town_takes(f->trade, which), out = town_makes(f->trade, which); if (in >= 0) t->stock[in] -= town_takes_n(f->trade, which);
    int y = town_yield(f->trade, which, f->skill, f->mood, f->tool); if (out == t->lean && t->day < t->lean_until) y = y * 2 / 5; int n = y / 100 + (rnd(t, 100) < y % 100); if (f->tool > 0) f->tool--; f->idle = 0; f->worked++; const int best = n > 1 && f->mood > 66 && f->skill > 500 && chance(t, 2); if (best) n = n * 2 + 2;
    int pay = 0; for (int k = 0; k < n; k++) { pay += bigo_town_price(t, out) * 62 / 100; t->stock[out]++; } if (pay > t->till) pay = t->till > 0 ? t->till : 0; t->till -= pay; f->coins += pay; t->made[out] += n; if (town_food(out)) f->fed += n;
    if (rnd(t, 1000) > f->skill - 100) f->skill = clampi(f->skill + 1 + (f->facet[TF_DRIVE] > 60), 0, 1000);      /* (the better, the slower) */
    if (best) { minds(t, i, TT_GOOD_WORK, 0, out); writes(t, TE_BUMPER, f->serial, 0, out, n); } else if (n > 0 && chance(t, 20)) minds(t, i, TT_GOOD_WORK, 0, out);
    if (t->stock[out] > 2 * town_target(out, t->people)) { f->poor++; if (chance(t, 30)) minds(t, i, TT_UNSOLD, 0, out); } else f->poor = 0;
}
static void builds(BigoTown *t, int i) {
    TownFolk *f = F(i); const int k = f->site; if (k < 0 || k >= TOWN_PLOTS || !ready(t, k)) return; TownPlot *p = &t->plot[k]; const int o = bigo_town_slot(t, p->owner); f->need[TN_RESTLESS] = f->need[TN_RESTLESS] / 2;
    if (p->state == 2) { t->stock[5] -= 2; p->leaks = 0; if (o >= 0 && o != i) { likes(t, o, i, 9); minds(t, i, TT_HELPED, p->owner, 0); } return; }
    p->work += f->trade == 4 ? 2 : 1; if (o >= 0 && o != i) { likes(t, o, i, 5); likes(t, i, o, 2); minds(t, i, TT_HELPED, p->owner, 0); } const int wage = t->till > 12 ? 6 : 0; t->till -= wage; f->coins += wage;
    if (p->work > town_house(2)) p->work = town_house(2); stands(t, k, f->serial);
}
static void buys(BigoTown *t, int i) {
    TownFolk *f = F(i); const int g = f->want; if (g < 0 || t->stock[g] < 1) return; const int p = bigo_town_price(t, g); if (p > f->coins) { minds(t, i, TT_BROKE, 0, g); return; }
    f->coins -= p; t->till += p; t->stock[g]--; f->want = -1; f->want_from = t->day; if (g == 9) { f->tool = 90; return; }
    if (g >= 10 && g != f->loves && f->facet[TF_WARMTH] > 45 && chance(t, 45)) f->gift = 1 + g; else minds(t, i, TT_BOUGHT, 0, g);
}
static void finishes(BigoTown *t, int i) {
    TownFolk *f = F(i); const int a = f->act, j = f->pal - 1;
    switch (a) {
    case TA_SLEEP: f->need[TN_TIRED] = clampi(f->need[TN_TIRED] - 190, 0, 1000); break;
    case TA_EAT: dines(t, i); break;
    case TA_WORK: works(t, i); break;
    case TA_BUILD: builds(t, i); break;
    case TA_VISIT: f->need[TN_LONELY] = clampi(f->need[TN_LONELY] - 320, 0, 1000); break;
    case TA_INN: f->need[TN_BORED] = clampi(f->need[TN_BORED] - 420, 0, 1000); f->need[TN_LONELY] = clampi(f->need[TN_LONELY] - 220, 0, 1000); if (t->stock[12] > 0 && f->coins >= 2 && f->trade != 9) { const int p = clampi(bigo_town_price(t, 12) / 3, 1, 6); t->stock[12]--; f->coins -= p < f->coins ? p : f->coins; t->till += p; minds(t, i, f->loves == 12 ? TT_LOVED : TT_TEA, 0, 12); } break;
    case TA_WALK: f->need[TN_BORED] = clampi(f->need[TN_BORED] - 480, 0, 1000); f->walks++; if (chance(t, 30 + f->facet[TF_CURIOSITY] / 3)) minds(t, i, TT_WALK, 0, 0); break;
    case TA_SHOP: buys(t, i); break;
    case TA_GIFT: if (f->gift && j >= 0 && t->of[j].on) { const int g = f->gift - 1; f->gift = 0; likes(t, j, i, g == F(j)->loves ? 20 : 12); likes(t, i, j, 4); minds(t, j, TT_PRESENT, f->serial, g); if (town_event_worth(TE_GIFT) > 0 && chance(t, 60)) writes(t, TE_GIFT, f->serial, F(j)->serial, g, 0); } break;
    case TA_PLAY: f->need[TN_BORED] = 0; if (rnd(t, 1000) > f->skill - 100) f->skill = clampi(f->skill + 2, 0, 1000); EACH(k) if (k != i && F(k)->site == f->site && F(k)->act != TA_SLEEP) { F(k)->need[TN_BORED] = clampi(F(k)->need[TN_BORED] - 250, 0, 1000); if (chance(t, 25 + f->skill / 16)) { minds(t, k, TT_MUSIC, f->serial, 0); likes(t, k, i, 2); if (F(k)->coins > 20) { F(k)->coins -= 2; f->coins += 2; } } } break;
    case TA_CRAFT:
        if (f->inspired > 0 && --f->inspired == 0) {      /* it is done, and what it shows is something that happened */
            int at = -1, best = -1; for (int k = 0; k < t->book_n; k++) { const TownEvent *e = &t->book[k]; if (e->kind == TE_SHORT || e->kind == TE_CAME) continue; const int mine = e->a == f->serial || e->b == f->serial; int w = town_event_worth(e->kind) + (mine ? 60 : 0) + rnd(t, 70); for (int q = 0; q < t->arts; q++) if (t->art[q].shows.id == e->id) w -= 120; if (w > best) { best = w; at = k; } }
            if (t->arts >= TOWN_ART) { memmove(t->art, t->art + 1, sizeof t->art - sizeof t->art[0]); t->arts--; }
            TownArt *q = &t->art[t->arts]; memset(q, 0, sizeof *q); q->by = f->serial; q->trade = f->trade; q->word = rnd(t, 16); for (int k = 0; k < 16; k++) { int had = 0; for (int w = 0; w < t->arts; w++) had |= t->art[w].word == q->word; if (!had) break; q->word = (q->word + 1) % 16; } q->day = t->day; if (at >= 0) q->shows = t->book[at]; if (f->with) q->to = f->with; t->arts++;
            writes(t, TE_ART, f->serial, 0, q->word, 0); minds(t, i, TT_MADE, 0, 0); f->skill = clampi(f->skill + 60, 0, 1000); EACH(k) if (k != i) { likes(t, k, i, 4); if (chance(t, 70)) minds(t, k, TT_ART, f->serial, 0); }
        } break;
    case TA_PARTY: f->need[TN_BORED] = 0; f->need[TN_LONELY] = clampi(f->need[TN_LONELY] - 600, 0, 1000); break;
    default: break;
    }
    f->pal = 0; if (a == TA_IDLE) f->need[TN_TIRED] = clampi(f->need[TN_TIRED] - 20, 0, 1000);
}

static int suits(const TownFolk *p, const TownFolk *q) { return town_compat(p->facet[TF_WARMTH], q->facet[TF_WARMTH], p->facet[TF_TEMPER], q->facet[TF_TEMPER], p->facet[TF_CURIOSITY], q->facet[TF_CURIOSITY], p->facet[TF_DRIVE], q->facet[TF_DRIVE], (p->loves == q->loves ? 5 : 0) + (p->quirk == q->quirk ? 4 : 0)); }
/* ---- two of them ------------------------------------------------------------------------------------------------------------------------------------------------------ */
static int drawn(const BigoTown *t, int a, int b) { const unsigned s = (unsigned)F(a)->serial, u = (unsigned)F(b)->serial; const int fa = t->fam[s % TOWN_SERIALS] ? t->fam[s % TOWN_SERIALS] : (int)s, fb = t->fam[u % TOWN_SERIALS] ? t->fam[u % TOWN_SERIALS] : (int)u; return fa != fb && abs(F(a)->age - F(b)->age) < 18 && mix(mix(t->seed, s < u ? s : u), s < u ? u : s) % 100u < 46u; }
static void row(BigoTown *t, int a, int b) { both(t, a, b, -16); minds(t, a, TT_ROW, F(b)->serial, 0); minds(t, b, TT_ROW, F(a)->serial, 0); F(a)->rows_day = F(b)->rows_day = t->day; t->rows++; const int was = lately(t, TE_ROW, F(a)->serial, F(b)->serial, 5); says(t, a, b, TO_ROW, was); if (!was && (t->like[a][b] < 0 || t->like[b][a] < 0 || chance(t, 40))) writes(t, TE_ROW, F(a)->serial, F(b)->serial, 0, 0); }
static void talks(BigoTown *t, int a, int b) {
    TownFolk *p = F(a), *q = F(b); int l = t->like[a][b], m = t->like[b][a]; p->need[TN_LONELY] = clampi(p->need[TN_LONELY] - 90, 0, 1000); q->need[TN_LONELY] = clampi(q->need[TN_LONELY] - 90, 0, 1000);
    if (l < -18 || m < -18) {      /* they do not get on. Somebody has to begin */
        if (rnd(t, 1000) < 16 + (p->facet[TF_WARMTH] + p->facet[TF_HONESTY]) / 3 + (p->dream == 11 ? 90 : 0) + (p->mood > 65 ? 30 : 0)) { t->like[a][b] = l < 12 ? 12 : l; t->like[b][a] = m < 12 ? 12 : m; minds(t, a, TT_MADE_UP, q->serial, 0); minds(t, b, TT_MADE_UP, p->serial, 0); writes(t, TE_MADE_UP, p->serial, q->serial, 0, 0); says(t, a, b, TO_MADE_UP, 0); return; }
        if (rnd(t, 1000) < town_row_pct(p->facet[TF_TEMPER], q->facet[TF_TEMPER], p->mood, l)) row(t, a, b); return;
    }
    if (rnd(t, 1000) < town_row_pct(p->facet[TF_TEMPER], q->facet[TF_TEMPER], (p->mood + q->mood) / 2, l) / 8) { row(t, a, b); return; }
    if (q->mood < 36 && p->facet[TF_WARMTH] > 42 && chance(t, 60)) { minds(t, b, TT_COMFORT, p->serial, 0); likes(t, b, a, 9); likes(t, a, b, 3); says(t, a, b, TO_COMFORT, 0); return; }
    if (!p->with && !q->with && l >= 52 && m >= 44 && drawn(t, a, b) && chance(t, 7 + p->facet[TF_NERVE] / 7)) { p->with = q->serial; q->with = p->serial; p->with_from = q->with_from = t->day; both(t, a, b, 14); minds(t, a, TT_TOGETHER, q->serial, 0); minds(t, b, TT_TOGETHER, p->serial, 0); writes(t, TE_SWEET, p->serial, q->serial, 0, 0); says(t, a, b, TO_SWEET, 0); return; }
    if (!p->with && l >= 66 && (q->with || m < 44) && drawn(t, a, b) && chance(t, 2)) { minds(t, a, TT_TURNED_DOWN, q->serial, 0); likes(t, a, b, -14); says(t, b, a, TO_NO, 0); return; }
    if (p->trade == q->trade && p->skill > q->skill + 160 && chance(t, 40)) { q->skill += 12; p->taught += 12; both(t, a, b, 4); minds(t, b, TT_TAUGHT, p->serial, 0); minds(t, a, TT_TAUGHT, q->serial, 0); if (chance(t, 4)) writes(t, TE_TAUGHT, p->serial, q->serial, 0, 0); says(t, a, b, TO_TEACH, 0); return; }
    /* what one has heard, the other has not. And so somebody gets a name for something */
    if (chance(t, 55)) for (int k = 0; k < TOWN_HEARD; k++) {
        const int id = p->heard[k]; int had = !id; for (int j = 0; j < TOWN_HEARD; j++) had |= q->heard[j] == id; const TownEvent *e = had ? NULL : bigo_town_event(t, id); if (!e || e->a == q->serial || t->day - e->day > 12) continue;
        hears(t, b, id); const int c = bigo_town_slot(t, e->a); const int g = town_event_good(e->kind); if (c >= 0 && c != b && c != a) { likes(t, b, c, g + (t->like[a][c] < -25 ? -3 : 0)); if (g <= -4) minds(t, b, TT_HEARD, e->a, 0); }
        both(t, a, b, 2); says(t, a, b, TO_NEWS, id); return;
    }
    const int d = suits(p, q);
    likes(t, a, b, (d + rnd(t, 7) - 1) / 3); likes(t, b, a, (d + rnd(t, 7) - 1) / 3); if (d > 4 && chance(t, 30)) { minds(t, a, TT_TALK, q->serial, 0); minds(t, b, TT_TALK, p->serial, 0); }
    int c = -1, top = 35; EACH(k) if (k != a && k != b && abs(t->like[a][k]) > top && chance(t, 50)) { top = abs(t->like[a][k]); c = k; }      /* what he thinks of somebody else rubs off */
    if (c >= 0 && chance(t, 50)) { likes(t, b, c, t->like[a][c] > 0 ? 2 : -3); says(t, a, b, TO_OPINION, F(c)->serial); } else says(t, a, b, TO_CHAT, rnd(t, 6));
}
static void company(BigoTown *t) {      /* wherever there are two with time for it */
    int who[TOWN_FOLK], n = 0; EACH(i) if (awake(t, i)) who[n++] = i;
    for (int k = n - 1; k > 0; k--) { int j = rnd(t, k + 1), q = who[k]; who[k] = who[j]; who[j] = q; }
    unsigned did = 0; for (int x = 0; x < n; x++) for (int y = x + 1; y < n; y++) {
        const int a = who[x], b = who[y]; if ((did >> a & 1u) || (did >> b & 1u) || F(a)->site != F(b)->site) continue;
        const int busy = (F(a)->act == TA_WORK) + (F(b)->act == TA_WORK) + (F(a)->act == TA_BUILD) + (F(b)->act == TA_BUILD); if (!chance(t, busy ? 16 : 42)) continue;
        did |= 1u << a | 1u << b; if (rnd(t, 2)) talks(t, a, b); else talks(t, b, a);
    }
}

/* ---- a new day --------------------------------------------------------------------------------------------------------------------------------------------------------------- */
static void ferry(BigoTown *t) {      /* what there is too much of goes; what there is none of comes, if it can be paid for */
    for (int g = 0; g < TOWN_GOODS; g++) { const int most = 2 * town_target(g, t->people); while (t->stock[g] > most) { t->stock[g]--; t->till += base(g) * 30 / 100; } }
    for (int g = 0; g < TOWN_GOODS; g++) { const int cost = base(g) * 13 / 10 + 1, n = town_food(g) || g == 2 ? t->people / 2 : g == 4 || g == 5 || g == 8 || g == 6 ? 4 : 1; for (int k = 0; k < n && t->stock[g] * 3 < town_target(g, t->people) && t->till > 60 + cost; k++) { t->stock[g]++; t->till -= cost; } }
}
static void dawn(BigoTown *t) {
    t->day++; const int boat = t->day % town_boat_every() == 0;
    if (t->hungry_today * 3 > t->people) { int had = 0; for (int k = t->book_n - 1; k >= 0 && t->book[k].day > t->day - 8; k--) had |= t->book[k].kind == TE_HUNGRY; if (!had) writes(t, TE_HUNGRY, 0, 0, 0, t->hungry_today); } t->hungry_today = 0;
    t->till -= town_wall(t->till); if (t->till < 120) t->till += 8 + t->people;      /* (the harbour's dues) */
    EACH(i) if (t->of[i].leaves) { if (t->of[i].leaves == 1 && t->of[i].mood > 46) t->of[i].leaves = t->of[i].low = 0; else if (boat) goes(t, i); }
    if (boat) ferry(t);
    { int beds = 0, sum = 0; EACH(i) { beds += home_of(t, i) == TS_INN; sum += t->of[i].mood; } if (boat && t->people < town_room() && beds < town_beds() && (t->people < 4 || sum / t->people > 30)) comes(t, -1); }      /* (nobody sends for a cousin to a place like that) */
    housing(t); carts(t);
    if (t->day >= t->lean_until && chance(t, 7)) { static const int LEAN[5] = { 0, 1, 2, 0, 1 }; t->lean = LEAN[rnd(t, 5)]; t->lean_until = t->day + 4 + rnd(t, 5); writes(t, TE_LEAN, 0, 0, t->lean, 0); }      /* the fish go somewhere else, or there are slugs */
    if (t->wet == 2) { int n = 0; for (int tries = 0; tries < 8 && n < 2; tries++) { int k = rnd(t, TOWN_PLOTS); if (t->plot[k].state == 2 && t->plot[k].owner > 0 && !t->plot[k].leaks) { t->plot[k].leaks = 1; n++; writes(t, TE_ROOF, t->plot[k].owner, 0, 0, 0); } } }
    EACH(i) {
        TownFolk *f = F(i); const int w = bigo_town_slot(t, f->with), h = f->plot;
        if (home_of(t, i) != TS_INN) { minds(t, i, TT_ROOF, 0, 0); if (t->plot[h].leaks) minds(t, i, TT_LEAK, 0, 0); } else minds(t, i, TT_INN, 0, 0);
        if (f->need[TN_LONELY] > 760) minds(t, i, TT_LONELY, 0, 0); if (t->wet) minds(t, i, f->rain ? TT_WEATHER : TT_WET, 0, 0); else if (!f->rain && chance(t, 30)) minds(t, i, TT_WEATHER, 0, 0);
        wishes(t, i); EACH(j) if (j != i && t->like[i][j]) { const int to = suits(f, F(j)) * 4, v = t->like[i][j]; if (chance(t, f->with == F(j)->serial ? 70 : 24)) t->like[i][j] += v > to ? -1 - (v > to + 50) : v < to ? 1 : 0; }      /* day by day it comes down to how well they suit each other */
        if (w > i) {      /* two who are one */
            minds(t, i, TT_TOGETHER, f->with, 0); minds(t, w, TT_TOGETHER, f->serial, 0);
            if (t->like[i][w] < 30 || t->like[w][i] < 30) { const int s = f->with; writes(t, TE_SPLIT, f->serial, s, 0, 0); t->splits++; apart(t, i); f->with_from = F(w)->with_from = 0; for (int e = 0; e < 2; e++) { const int me = e ? w : i; for (int k = 0; k < TOWN_THINKS; k++) if (F(me)->think[k].kind == TT_TOGETHER || F(me)->think[k].kind == TT_WED) F(me)->think[k].kind = -1; minds(t, me, TT_SPLIT, e ? f->serial : s, 0); } if (f->plot >= 0 && F(w)->plot == f->plot) { const int out = t->plot[f->plot].owner == f->serial ? w : i; F(out)->plot = -1; } }
            else if (f->with_from > 0 && t->day - f->with_from >= 6 && t->like[i][w] >= 70 && t->like[w][i] >= 70 && chance(t, 30)) { f->with_from = F(w)->with_from = -1; writes(t, TE_WED, f->serial, f->with, 0, 0); t->weds++; minds(t, i, TT_WED, f->with, 0); minds(t, w, TT_WED, f->serial, 0); t->party_by = f->serial; t->party_site = TS_SQUARE; t->party_until = -1; if (F(w)->plot >= 0 && F(w)->plot != f->plot && f->plot >= 0 && t->plot[f->plot].state == 2) { const int k = F(w)->plot; if (t->plot[k].owner == F(w)->serial) t->plot[k].owner = 0; F(w)->plot = f->plot; } else if (f->plot < 0 || t->plot[f->plot].state != 2) { if (F(w)->plot >= 0 && t->plot[F(w)->plot].state == 2) { if (f->plot >= 0 && t->plot[f->plot].owner == f->serial && t->plot[f->plot].state == 1) t->plot[f->plot].owner = 0; f->plot = F(w)->plot; } } }
        }
        if (f->guilt && t->day - f->guilt > 1) { minds(t, i, TT_GUILT, 0, 0); if (rnd(t, 220) < f->facet[TF_HONESTY] + f->facet[TF_NERVE] / 3) { f->guilt = 0; const int p = f->coins < 12 ? f->coins : 12; f->coins -= p; t->till += p; writes(t, TE_OWNED_UP, f->serial, 0, 0, 0); for (int k = 0; k < TOWN_THINKS; k++) if (f->think[k].kind == TT_GUILT) f->think[k].kind = -1; } }
        /* work that comes to nothing, and something else the town is crying out for */
        int starved = 0; for (int k = 0; k < TOWN_THINKS; k++) starved |= f->think[k].kind == TT_HUNGRY && t->day - f->think[k].day < 2; if (f->trade < 3) starved = 0;
        if ((f->idle >= 7 || f->poor >= 14 || starved) && rnd(t, 200) < 30 + f->facet[TF_CURIOSITY] + f->facet[TF_DRIVE] / 2) { int at = -1, best = 4; for (int q = 0; q < town_trades(); q++) { const int v = short_of(t, q); if (q != f->trade && v > best) { best = v; at = q; } } if (at >= 0 && short_of(t, f->trade) < 6) { f->trade = at; f->skill = 120 + f->skill / 5 + f->facet[TF_CURIOSITY]; f->tool = 0; f->idle = f->poor = 0; writes(t, TE_TRADE, f->serial, 0, at, 0); } f->idle = f->poor = 0; }
        /* something they cannot put down */
        if (!f->inspired && !f->leaves && f->skill >= 480 && (f->mood >= 78 || f->mood < 24 || f->dream == 5) && rnd(t, 1000) < 9 + f->skill / 60 + (f->dream == 5 ? 22 : 0)) f->inspired = 2 + rnd(t, 2);
        if (!f->leaves && t->left && chance(t, 2)) for (int k = t->book_n - 1, n = rnd(t, 3); k >= 0; k--) { const TownEvent *e = &t->book[k]; if (e->kind != TE_LEFT || t->day - e->day < 6 || e->day < f->here + 4 || n-- > 0) continue; const int gone = e->a; minds(t, i, TT_LETTER, gone, 0); writes(t, TE_LETTER, f->serial, gone, 0, 0); break; }      /* somebody who knew them is written to */
        feels(t, i); f->low = f->mood < town_low() ? f->low + 1 : f->low > 0 ? f->low - 1 : 0; if (!f->leaves && f->low >= town_low_days() && t->people > 5) f->leaves = 1;
        if (!f->leaves && t->people > 9 && rnd(t, 1000) < town_itch(f->facet[TF_CURIOSITY], friends(t, i), t->day - f->here, f->with != 0, t->people + 2 > town_room())) { f->leaves = 2; if (w >= 0) F(w)->leaves = 2; }
        { const int p = town_dues(f->coins); f->coins -= p; t->till += p; }
        dreams_on(t, i);
    }
    if (t->party_until != -1) t->party_by = 0;
}
static void light_fingers(BigoTown *t, int i) {      /* somebody at the market with nothing in their pocket and nobody looking */
    TownFolk *f = F(i); const int g = f->want; if (g < 0 || g == 9 || t->stock[g] < 1 || f->coins >= bigo_town_price(t, g) || f->guilt || f->facet[TF_HONESTY] > 38 || f->facet[TF_NERVE] < 40 || !chance(t, 9)) return;
    t->stock[g]--; f->want = -1; f->guilt = t->day; minds(t, i, TT_BOUGHT, 0, g); int id = 0; EACH(j) if (j != i && F(j)->site == TS_MARKET && awake(t, j) && chance(t, 60)) { if (!id) id = writes(t, TE_PINCHED, f->serial, 0, g, 0); hears(t, j, id); likes(t, j, i, -14); minds(t, j, TT_HEARD, f->serial, 0); }
}
static void party(BigoTown *t) {      /* five o'clock, and somebody has had an idea */
    if (t->party_until == -1 && t->party_by) { const int i = bigo_town_slot(t, t->party_by); if (i >= 0) { t->party_until = t->now + 24; F(i)->guests = 0; sets(t, i, TA_PARTY, t->party_site, 0); F(i)->until = t->party_until; const int w = bigo_town_slot(t, F(i)->with); if (w >= 0) { sets(t, w, TA_PARTY, t->party_site, 0); F(w)->until = t->party_until; } t->parties++; return; } t->party_by = 0; t->party_until = 0; }
    if (t->party_until > t->now) return;
    EACH(i) { TownFolk *f = F(i); if (f->leaves || f->inspired || f->mood < 50 || f->coins < 24 || f->act == TA_SLEEP || rnd(t, 1000) >= (f->dream == 7 ? 130 : 4) + (f->facet[TF_CHEER] + f->facet[TF_WARMTH] - f->facet[TF_THRIFT] > 120 ? 10 : 0)) continue; f->coins -= 18; t->till += 18; t->party_by = f->serial; t->party_site = t->wet ? TS_INN : TS_SQUARE; t->party_until = t->now + 24; f->guests = 0; sets(t, i, TA_PARTY, t->party_site, 0); f->until = t->party_until; t->parties++; return; }
}
void bigo_town_beat(BigoTown *t, int wet) {
    if (!t->on) return; t->wet = wet; t->now++; const int b = t->now % TOWN_BEATS; if (b == 36) dawn(t); if (b == 102) party(t);
    if (t->party_by && t->party_until > 0 && t->now >= t->party_until) { const int i = bigo_town_slot(t, t->party_by); if (i >= 0) { const int n = F(i)->guests; if (n >= 3) { if (F(i)->with_from != -1) writes(t, TE_PARTY, t->party_by, 0, 0, n); EACH(j) if (F(j)->act == TA_PARTY && j != i) likes(t, j, i, 4); } } t->party_by = 0; t->party_until = 0; }
    EACH(i) {
        TownFolk *f = F(i); for (int k = 0; k < TN_NEEDS; k++) { if (f->act == TA_SLEEP && k != TN_HUNGRY) continue; f->need[k] = clampi(f->need[k] + town_grow(k, f->facet[TF_WARMTH], f->facet[TF_DRIVE], f->facet[TF_CURIOSITY]) * (f->act == TA_SLEEP ? 1 : 2) / 2, 0, 1000); }
        if (t->now < f->until) continue;
        finishes(t, i); if (!f->on) continue; if (b % 6 == 0 || f->act != TA_SLEEP) feels(t, i); decide(t, i); if (f->site == TS_MARKET) light_fingers(t, i);
    }
    if (b >= 36 && b < 138) company(t);
    if (b % 36 == 0) carts(t);
}
void bigo_town_begin(BigoTown *t, unsigned seed, int day) {
    memset(t, 0, sizeof *t); t->on = 1; t->seed = seed ? seed : 1u; t->rng = mix(t->seed, 0xF00Du); t->day = day - town_before(); t->now = 40; for (int g = 0; g < TOWN_GOODS; g++) { t->stock[g] = town_target(g, 6); t->short_day[g] = -99; } t->stock[4] += 8; t->stock[5] += 12; t->till = 260;
    static const int FIRST[6] = { 0, 1, 4, 3, 9, 2 }; int a = 0, b = 0; for (int k = 0; k < town_founders(); k++) { int i = comes(t, FIRST[k]); if (i < 0) break; if (k == 0) a = F(i)->serial; if (k == 1) b = F(i)->serial; }
    t->book_n = 0; writes(t, TE_FOUNDED, a, b, 0, 0);
    EACH(i) EACH(j) if (i != j) t->like[i][j] = 8 + rnd(t, 22);
    for (int k = 0; k < 3; k++) { TownPlot *p = &t->plot[k]; p->owner = F(k)->serial; p->state = 2; p->planks = town_house(0); p->logs = town_house(1); F(k)->plot = k; }
    for (int k = 0; k < town_before() * TOWN_BEATS; k++) bigo_town_beat(t, mix(t->seed, (unsigned)(k / 60)) % 7u == 0u);
    t->news = 0; t->said_n = 0;
}

/* ---- you ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ */
void bigo_town_you_came(BigoTown *t) { for (int k = 0; k < t->book_n; k++) if (t->book[k].kind == TE_YOU) return; writes(t, TE_YOU, -1, 0, 0, 0); t->news = 0; }
void bigo_town_you_talk(BigoTown *t, int i) {
    TownFolk *f = F(i); if (!f->on) return; f->need[TN_LONELY] = clampi(f->need[TN_LONELY] - 120, 0, 1000); if (f->you_day == t->day) return;
    f->you_day = t->day; f->you = clampi(f->you + town_you(0), 0, 100); minds(t, i, TT_YOU_TALKED, -1, 0); feels(t, i);
}
void bigo_town_you_give(BigoTown *t, int i, int g, int asked) {
    TownFolk *f = F(i); if (!f->on) return; const int good = asked || g == f->loves; f->you = clampi(f->you + town_you(good ? 1 : 2), 0, 100); minds(t, i, TT_YOU_GAVE, -1, g); if (asked && f->want == g) { f->want = -1; f->want_from = t->day; if (g == 9) f->tool = 90; }
    if (f->gave_day != t->day) writes(t, TE_YOU_GAVE, f->serial, -1, g, 1); f->gave_day = t->day; feels(t, i); if (f->leaves && f->mood > 30) { f->leaves = 0; f->low = 0; }
}
int bigo_town_you_trade(BigoTown *t, int g, int n) {
    if (g < 0 || g >= TOWN_GOODS) return 0; int sum = 0;
    for (; n > 0; n--) { const int p = bigo_town_price(t, g) * 85 / 100; sum += p < 1 ? 1 : p; t->stock[g]++; }      /* (you are paid, whatever is in the till: the harbour stands in) */
    for (; n < 0 && t->stock[g] > 0; n++) { sum += bigo_town_price(t, g); t->stock[g]--; t->till += bigo_town_price(t, g); }
    return sum;
}
int bigo_town_you_plot(BigoTown *t, int k) {
    if (k < 0 || k >= TOWN_PLOTS || t->plot[k].owner) return 0; for (int j = 0; j < TOWN_PLOTS; j++) if (t->plot[j].owner == -1) return 0;
    TownPlot *p = &t->plot[k]; if (p->state != 2) { memset(p, 0, sizeof *p); p->state = 1; } p->owner = -1; return 1;
}

/* ---- what is kept: numbers, a line to each thing ---------------------------------------------------------------------------------------------------------------------------------------------- */
#define FOLK_INTS ((int)(sizeof(TownFolk) / sizeof(int)))
static int put(char *out, int size, int n, const char *tag, int k, const int *v, int c) { int m = snprintf(out + n, n < size ? (size_t)(size - n) : 0, "%s %d", tag, k); for (int i = 0; i < c && n + m < size; i++) m += snprintf(out + n + m, (size_t)(size - n - m), " %d", v[i]); if (n + m < size) m += snprintf(out + n + m, (size_t)(size - n - m), "\n"); return n + m; }
int bigo_town_save(const BigoTown *t, char *out, int size) {
    int n = 0; const int head[12] = { (int)t->seed, (int)t->rng, t->now, t->day, t->serials, t->ids, t->till, t->party_by, t->party_site, t->party_until, t->lean, t->lean_until }, tally[9] = { t->came, t->left, t->weds, t->splits, t->rows, t->parties, t->houses, t->meals, t->missed };
    if (!t->on) return 0; n = put(out, size, n, "town", 1, head, 12); n = put(out, size, n, "ttally", 0, tally, 9); n = put(out, size, n, "tstock", 0, t->stock, TOWN_GOODS); n = put(out, size, n, "tmade", 0, t->made, TOWN_GOODS); n = put(out, size, n, "tshort", 0, t->short_day, TOWN_GOODS);
    for (int k = 0; k < TOWN_PLOTS; k++) if (t->plot[k].state || t->plot[k].owner) n = put(out, size, n, "tplot", k, (const int *)&t->plot[k], (int)(sizeof t->plot[k] / sizeof(int)));
    for (int i = 0; i < TOWN_FOLK; i++) if (t->of[i].on) { n = put(out, size, n, "tfolk", i, (const int *)&t->of[i], FOLK_INTS); n = put(out, size, n, "tlike", i, t->like[i], TOWN_FOLK); }
    for (int k = 0; k < t->book_n; k++) n = put(out, size, n, "tbook", k, (const int *)&t->book[k], (int)(sizeof t->book[k] / sizeof(int)));
    for (int k = 0; k < t->arts; k++) n = put(out, size, n, "tart", k, (const int *)&t->art[k], (int)(sizeof t->art[k] / sizeof(int)));
    for (int k = 1; k < TOWN_SERIALS; k++) if (t->fam[k]) n = put(out, size, n, "tfam", k, &t->fam[k], 1);
    return n < size ? n : -1;
}
static int ints(const char *p, int *v, int c) { int n = 0; while (n < c) { while (*p == ' ') p++; if (*p != '-' && (*p < '0' || *p > '9')) break; char *e; v[n++] = (int)strtol(p, &e, 10); p = e; } return n; }
int bigo_town_load(BigoTown *t, const char *line) {
    static int v[FOLK_INTS > 64 ? FOLK_INTS : 64]; char tag[12]; int k, at = 0; if (line[0] != 't' || sscanf(line, "%11[a-z] %d%n", tag, &k, &at) != 2) return 0; line += at; memset(v, 0, sizeof v);
    #define IS(S) (!strcmp(tag, S))
    if (IS("town")) { if (ints(line, v, 12) < 7) return 1; t->on = 1; t->seed = (unsigned)v[0]; t->rng = (unsigned)v[1]; t->now = v[2]; t->day = v[3]; t->serials = v[4]; t->ids = v[5]; t->till = v[6]; t->party_by = v[7]; t->party_site = v[8]; t->party_until = v[9]; t->lean = v[10]; t->lean_until = v[11]; }
    else if (IS("ttally")) { ints(line, v, 9); t->came = v[0]; t->left = v[1]; t->weds = v[2]; t->splits = v[3]; t->rows = v[4]; t->parties = v[5]; t->houses = v[6]; t->meals = v[7]; t->missed = v[8]; }
    else if (IS("tstock")) ints(line, t->stock, TOWN_GOODS); else if (IS("tmade")) ints(line, t->made, TOWN_GOODS); else if (IS("tshort")) ints(line, t->short_day, TOWN_GOODS);
    else if (IS("tplot")) { if (k >= 0 && k < TOWN_PLOTS) ints(line, (int *)&t->plot[k], (int)(sizeof t->plot[k] / sizeof(int))); }
    else if (IS("tfolk")) { if (k >= 0 && k < TOWN_FOLK) ints(line, (int *)&t->of[k], FOLK_INTS); }
    else if (IS("tlike")) { if (k >= 0 && k < TOWN_FOLK) ints(line, t->like[k], TOWN_FOLK); }
    else if (IS("tbook")) { if (k >= 0 && k < TOWN_BOOK) { ints(line, (int *)&t->book[k], (int)(sizeof t->book[k] / sizeof(int))); if (k >= t->book_n) t->book_n = k + 1; } }
    else if (IS("tart")) { if (k >= 0 && k < TOWN_ART) { ints(line, (int *)&t->art[k], (int)(sizeof t->art[k] / sizeof(int))); if (k >= t->arts) t->arts = k + 1; } }
    else if (IS("tfam")) { if (k > 0 && k < TOWN_SERIALS) ints(line, &t->fam[k], 1); }
    else return 0;
    #undef IS
    return 1;
}
static void bounds(int *v, int lo, int hi) { if (*v < lo) *v = lo; if (*v >= hi) *v = hi - 1; }
static int whose(int s) { return s < -1 || s >= TOWN_SERIALS ? 0 : s; }
static void event_ok(TownEvent *e) { bounds(&e->kind, 0, TE_KINDS); e->a = whose(e->a); e->b = whose(e->b); bounds(&e->what, 0, e->kind == TE_TRADE || e->kind == TE_DREAM ? 12 : e->kind == TE_ART ? 16 : TOWN_GOODS); bounds(&e->n, 0, 1000); }
void bigo_town_loaded(BigoTown *t) {      /* a file is anybody's */
    if (!t->on) return; if (!t->seed) t->seed = 1u; bounds(&t->now, 0, 1 << 29); bounds(&t->day, -1000, 1 << 24); bounds(&t->serials, 0, TOWN_SERIALS); bounds(&t->till, 0, 10000000); bounds(&t->party_site, 0, TS_END); bounds(&t->lean, 0, TOWN_GOODS); t->party_by = whose(t->party_by); if (t->party_until > t->now + 200) t->party_until = 0;
    for (int g = 0; g < TOWN_GOODS; g++) bounds(&t->stock[g], 0, 10000); for (int k = 0; k < TOWN_SERIALS; k++) bounds(&t->fam[k], 0, TOWN_SERIALS);
    for (int k = 0; k < TOWN_PLOTS; k++) { TownPlot *p = &t->plot[k]; p->owner = whose(p->owner); bounds(&p->state, 0, 3); bounds(&p->planks, 0, 100); bounds(&p->logs, 0, 100); bounds(&p->work, 0, 100); bounds(&p->leaks, 0, 2); }
    for (int k = 0; k < t->book_n; k++) event_ok(&t->book[k]); for (int k = 0; k < t->arts; k++) { TownArt *a = &t->art[k]; a->by = whose(a->by); a->to = whose(a->to); bounds(&a->trade, 0, 12); bounds(&a->word, 0, 16); event_ok(&a->shows); }
    t->people = 0; for (int i = 0; i < TOWN_FOLK; i++) {
        TownFolk *f = &t->of[i]; if (f->on && (f->serial <= 0 || f->serial >= TOWN_SERIALS)) f->on = 0; if (!f->on) { memset(f, 0, sizeof *f); continue; } f->on = 1; t->people++; if (f->serial > t->serials) t->serials = f->serial;
        for (int k = 0; k < TF_FACETS; k++) bounds(&f->facet[k], 0, 101); bounds(&f->age, 18, 100); bounds(&f->origin, 0, 14); bounds(&f->child, 0, 12); bounds(&f->turn, 0, 14); bounds(&f->came, 0, 10); bounds(&f->tie, -1, 5); f->tie_to = whose(f->tie_to); if (f->tie >= 0 && f->tie_to <= 0) f->tie = -1; bounds(&f->quirk, 0, 24); bounds(&f->other, 0, 65536);
        bounds(&f->trade, 0, 12); bounds(&f->skill, 0, 1001); bounds(&f->loves, 0, TOWN_GOODS); bounds(&f->hates, 0, TOWN_GOODS); bounds(&f->dream, 0, 12); bounds(&f->coins, 0, 1000000); bounds(&f->plot, -1, TOWN_PLOTS); f->with = whose(f->with); for (int k = 0; k < TN_NEEDS; k++) bounds(&f->need[k], 0, 1001); bounds(&f->mood, 0, 101);
        for (int k = 0; k < TOWN_THINKS; k++) { bounds(&f->think[k].kind, -1, TT_KINDS); f->think[k].who = whose(f->think[k].who); bounds(&f->think[k].what, -1, TOWN_GOODS); } bounds(&f->act, 0, TA_ACTS); if (f->until > t->now + 300) f->until = t->now; bounds(&f->site, 0, TS_END); if (f->site >= TOWN_PLOTS && f->site < TOWN_AT) f->site = TS_SQUARE; bounds(&f->pal, 0, TOWN_FOLK + 1);
        bounds(&f->want, -1, TOWN_GOODS); bounds(&f->gift, 0, TOWN_GOODS + 1); bounds(&f->inspired, 0, 20); bounds(&f->you, 0, 101); bounds(&f->told, 0, 100); bounds(&f->topic, 0, 1000); bounds(&f->taught, 0, 100000); bounds(&f->fed, 0, 1000000); bounds(&f->walks, 0, 100000); bounds(&f->guests, 0, 100); bounds(&f->tool, 0, 1000);
    }
    for (int i = 0; i < TOWN_FOLK; i++) for (int j = 0; j < TOWN_FOLK; j++) { if (!t->of[i].on || !t->of[j].on || i == j) t->like[i][j] = 0; bounds(&t->like[i][j], -100, 101); }
    EACH(i) { const int w = bigo_town_slot(t, F(i)->with); if (w < 0 || F(w)->with != F(i)->serial || w == i) F(i)->with = 0; if (F(i)->plot >= 0 && !t->plot[F(i)->plot].state) F(i)->plot = -1; }
}
