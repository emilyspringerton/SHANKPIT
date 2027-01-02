/* bigo_town.h -- COZYTOWN's town, living by itself.
 *
 * Founder 2027-01-02: "can we make another island that is bigger and we can add new citizens every couple days?" / "How can we make it more emergent like
 * dwarf fortress?" / "backstory motivation personality all generated at game time so we get new unique citizens on each playthrough".
 *
 * There is no script in here and nobody by name. Five things run into each other, ten minutes of the town's day at a time (a beat):
 *   PEOPLE     come off the boat every second day, rolled out of the town's own number: where they are from, what happened to them, what that made of them, a
 *              trade, tastes, and something they are after
 *   GOODS      are there only because somebody made them out of what somebody else made. What is short is dear; who cannot work is unhappy
 *   MEMORIES   stay, and weigh: a dinner, a row, a friend who left. They add up to a mood, and the mood decides a good deal
 *   EACH OTHER friends, rivals, couples; what one hears about somebody is what one thinks of them
 *   THE BOOK   has what really happened. What people tell each other, and what they put into the best thing they ever make, comes out of it
 *
 * This file knows no city, no screen and no player but what it is told (bigo_town_you): hundreds of days of it run in the test in a second. You in it is
 * bigo_town_run.c. Numbers and words: PARENA bigo_town_rules.prn, bigo_town_words.prn. docs2/specs/COZYTOWN_TOWN.md is the whole of it. */
#ifndef SHANKPIT_BIGO_TOWN_H
#define SHANKPIT_BIGO_TOWN_H
#include "citizen_avatar.h"

#define TOWN_FOLK 32
#define TOWN_PLOTS 26
#define TOWN_GOODS 14
#define TOWN_THINKS 8
#define TOWN_BOOK 240
#define TOWN_HEARD 6
#define TOWN_ART 24
#define TOWN_SERIALS 4096
#define TOWN_BEATS 144

enum { TF_WARMTH = 0, TF_TEMPER, TF_DRIVE, TF_CURIOSITY, TF_THRIFT, TF_CHEER, TF_HONESTY, TF_NERVE, TF_FACETS };
enum { TN_HUNGRY = 0, TN_TIRED, TN_LONELY, TN_BORED, TN_RESTLESS, TN_NEEDS };
enum { TA_IDLE = 0, TA_SLEEP, TA_EAT, TA_WORK, TA_BUILD, TA_VISIT, TA_INN, TA_WALK, TA_SHOP, TA_MOPE, TA_GIFT, TA_PARTY, TA_CRAFT, TA_PLAY, TA_BOAT, TA_ACTS };
/* where: 0..TOWN_PLOTS-1 somebody's house; from TOWN_AT on, town-spot's */
#define TOWN_AT 32
enum { TS_INN = TOWN_AT, TS_MARKET, TS_SQUARE, TS_JETTY, TS_FIELD, TS_WOOD, TS_PIT, TS_BEACH, TS_LOOKOUT, TS_END };
/* what is written in the book (town-event); a does, b is done by */
enum { TE_FOUNDED = 0, TE_CAME, TE_LEFT, TE_HOUSE, TE_FRIENDS, TE_ROW, TE_MADE_UP, TE_SWEET, TE_WED, TE_SPLIT, TE_TRADE, TE_DREAM, TE_ART, TE_PARTY, TE_PINCHED, TE_OWNED_UP, TE_ROOF, TE_SHORT, TE_TAUGHT, TE_GIFT, TE_BUMPER, TE_HUNGRY, TE_LETTER, TE_YOU, TE_YOU_GAVE, TE_LEAN, TE_KINDS };
/* what stays with them (town-thought) */
enum { TT_DINNER = 0, TT_LOVED, TT_HATED, TT_HUNGRY, TT_ROOF, TT_INN, TT_GOOD_WORK, TT_NO_WORK, TT_BOUGHT, TT_ROW, TT_COMFORT, TT_TALK, TT_TOGETHER, TT_WED, TT_SPLIT, TT_MUSIC, TT_LONELY, TT_GONE, TT_TAUGHT, TT_WALK, TT_HEARD, TT_HOUSE, TT_DREAM, TT_WEATHER,
       TT_WET, TT_ART, TT_BROKE, TT_YOU_GAVE, TT_LEAK, TT_GUILT, TT_PRESENT, TT_PARTY, TT_MADE_UP, TT_YOU_TALKED, TT_TURNED_DOWN, TT_LETTER, TT_TEA, TT_UNSOLD, TT_MADE, TT_HELPED, TT_KINDS };

/* whoever has lived here has a number of their own, from 1; -1 is you, 0 nobody */
typedef struct { int kind, who, what, day; } TownThink;
typedef struct { int id, day, kind, a, b, what, n; } TownEvent;
typedef struct { int by, trade, word, day, to; TownEvent shows; } TownArt;
/* (ints and nothing else, in this order: that is how it is saved. What is new goes at the end) */
typedef struct {
    int on, serial, age, facet[TF_FACETS];
    int origin, child, turn, came, tie, tie_to, quirk, other;      /* other: a name out of their past, a number like a seed */
    int trade, skill, loves, hates, rain;                          /* rain 1: they like it */
    int dream, dream_from, dreams;
    int coins, plot, with, with_from;                              /* plot -1: at the inn; with: the number of whoever they are with */
    int need[TN_NEEDS], mood, low;
    TownThink think[TOWN_THINKS]; int heard[TOWN_HEARD];
    int act, until, site, pal, was;                                /* until: the beat they are through with it; pal: 1 + who of of[] */
    int tool, want, want_from, idle, poor;                         /* idle: turns of work that came to nothing, one after the other; poor: days of bad pay */
    int walks, fed, taught, guests, rows_day, gift, worked;        /* gift: 1 + a good they have bought for somebody */
    int inspired, guilt, leaves;                                   /* inspired: turns still to go; guilt: the day they took something, leaves: they are packed: 1 they have had enough, 2 there is more to see */
    int you, you_day, told, topic, gave_day, here;                       /* 0..100 how well you know each other; the last day you spoke; how much of their story you have; what comes next */
} TownFolk;
typedef struct { int owner, state, planks, logs, work, leaks; } TownPlot;      /* owner 0 nobody, -1 you; state 0 grass, 1 going up, 2 a house */
typedef struct {
    int on; unsigned seed, rng; int now, day, people, serials, ids;      /* now: beats since the first midnight; day: as the calendar has it */
    TownFolk of[TOWN_FOLK]; int like[TOWN_FOLK][TOWN_FOLK];
    int stock[TOWN_GOODS], till; TownPlot plot[TOWN_PLOTS];
    TownEvent book[TOWN_BOOK]; int book_n; TownArt art[TOWN_ART]; int arts;
    int fam[TOWN_SERIALS];                                                /* whose surname: 0 their own */
    int wet, party_by, party_site, party_until, lean, lean_until, hungry_today, short_day[TOWN_GOODS];
    int came, left, weds, splits, rows, parties, houses, meals, missed, made[TOWN_GOODS];      /* for the record */
    /* what has just happened, for whoever stands by; not kept */
    int news;                                                             /* the id of the last thing worth a toast, 0 when it has been told */
    struct { int a, b, topic, what, beat; } said[4]; int said_n;          /* who said what to whom: TO_*; what: an event's id, or a number */
} BigoTown;
enum { TO_CHAT = 0, TO_NEWS, TO_OPINION, TO_ROW, TO_COMFORT, TO_MADE_UP, TO_TEACH, TO_SWEET, TO_NO };

/* a new town: founded, and a fortnight old. day: what the calendar says now */
void bigo_town_begin(BigoTown *t, unsigned seed, int day);
/* ten minutes of it. wet: 0 dry, 1 rain, 2 a storm */
void bigo_town_beat(BigoTown *t, int wet);
/* somebody (sex: 0 his, 1 hers, 2 either), by their number, whether they are still here or not */
void bigo_town_name(const BigoTown *t, int serial, int whole, char *out, int size);
void bigo_town_look(const BigoTown *t, int serial, CitizenAvatar *out);
int  bigo_town_slot(const BigoTown *t, int serial);      /* -1: gone */
/* in words. ^ & and * filled in */
void bigo_town_event_says(const BigoTown *t, const TownEvent *e, char *out, int size);
void bigo_town_think_says(const BigoTown *t, const TownThink *k, char *out, int size);
void bigo_town_story(const BigoTown *t, int i, int n, char *out, int size);      /* 0 where from 1 as a child 2 what happened 3 what they are after 4 why here */
void bigo_town_art_says(const BigoTown *t, const TownArt *a, char *out, int size);
void bigo_town_like_what(const BigoTown *t, int i, char *out, int size);         /* what somebody is like: a few words */
void bigo_town_fill(char *out, int size, const char *text, const char *a, const char *b, const char *what);
const TownEvent *bigo_town_event(const BigoTown *t, int id);
int  bigo_town_weigh(const BigoTown *t, const TownThink *k);                      /* what a memory weighs today */
int  bigo_town_dream_pct(const BigoTown *t, int i);                               /* how near they are to it */
int  bigo_town_price(const BigoTown *t, int good);
int  bigo_town_short(const BigoTown *t, int good);                                /* there is next to none of it */
int  bigo_town_wants(const BigoTown *t, int i);                                   /* what somebody would like: 0..13, -1 nothing */
/* you. A word; something given (good: the town's, or -1: some other thing); they come round */
void bigo_town_you_talk(BigoTown *t, int i);
void bigo_town_you_give(BigoTown *t, int i, int good, int asked);
int  bigo_town_you_trade(BigoTown *t, int good, int n);                            /* n > 0: you sell so many, < 0: you buy. What changes hands, dollars */
int  bigo_town_you_plot(BigoTown *t, int plot);                                    /* a house for you, there: 1 if it can be */
void bigo_town_you_came(BigoTown *t);
int  bigo_town_save(const BigoTown *t, char *out, int size);                       /* bytes, -1: did not fit */
int  bigo_town_load(BigoTown *t, const char *line);                                /* 1: that line was the town's */
void bigo_town_loaded(BigoTown *t);                                                /* after the last of them: nothing out of bounds */
#endif
