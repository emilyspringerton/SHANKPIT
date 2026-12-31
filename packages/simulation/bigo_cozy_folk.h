/* bigo_cozy_folk.h -- SNUGPIT's neighbours, as somebody and not as something: what they want, what they know, whom they like, and how they go about it.
 *
 * Founder 2026-12-31: "Start with the neighbors. Let's make it really robust ... program a lot of different interactions"; "We need to have emergent
 * behavior"; "give them each their own personalities"; "you kind of wonder if they're like a real player or not"; "Give them some life."
 *
 * There is no script. Seven small rules (docs2/specs/BIGO_COZY.md, "The neighbours") and the days come out of how they run into each other. The numbers and
 * who is who: PARENA bigo_cozy_mind.prn; the words: bigo_cozy_talk.prn. How they move, hesitate, overshoot, change their minds and are miles away is after
 * MISHRI, the founder's Minecraft bot (src/humanness/HumannessLayer.ts, src/behavior/BehaviorOrchestrator.ts). First made in GF's cozy branch. */
#ifndef SHANKPIT_BIGO_COZY_FOLK_H
#define SHANKPIT_BIGO_COZY_FOLK_H
#define SNUG_KINDS 10
#define SNUG_NEWS 6
/* what he is doing */
enum { SNUG_ACT_STANDS = 0, SNUG_ACT_WORK, SNUG_ACT_SOUP, SNUG_ACT_VISIT, SNUG_ACT_REST, SNUG_ACT_SIGHT, SNUG_ACT_YOU, SNUG_ACT_KICK, SNUG_ACT_WATER, SNUG_ACT_GIFT, SNUG_ACT_ALONG, SNUG_ACT_FIRE, SNUG_ACT_MET, SNUG_ACT_TOAST, SNUG_ACT_HUG };
enum { SNUG_WAY = 0, SNUG_AT, SNUG_TALKS };      /* how far on he is with it */
enum { SNUG_G_NONE = 0, SNUG_G_WAVE, SNUG_G_JUMP, SNUG_G_NOD, SNUG_G_LOOKS, SNUG_G_SPINS, SNUG_G_NO, SNUG_G_NAPS, SNUG_G_DANCES, SNUG_G_BUSY, SNUG_G_LEANS };
enum { SNUG_O_NONE = 0, SNUG_O_DOTS, SNUG_O_NOTE, SNUG_O_HEART, SNUG_O_WOW, SNUG_O_WHAT, SNUG_O_Z, SNUG_O_GOOD = 20 };      /* over his head; SNUG_O_GOOD + a good */
/* what you could say or do */
enum { SNUG_C_NONE = 0, SNUG_C_NEWS, SNUG_C_ALONG, SNUG_C_HUG, SNUG_C_GIVE, SNUG_C_TELL, SNUG_C_WORD, SNUG_C_HUM, SNUG_C_HELP, SNUG_C_DANCE, SNUG_C_FIVE, SNUG_C_HOW, SNUG_C_STAY };
/* what somebody did (bigo_cozy_mind.prn has the list) */
enum { SNUG_V_CAUGHT = 1, SNUG_V_GAVE, SNUG_V_HUGGED = 4, SNUG_V_KICKED, SNUG_V_DUG = 7, SNUG_V_SOUP, SNUG_V_BUILT, SNUG_V_FOUND, SNUG_V_PICKED, SNUG_V_DANCED, SNUG_V_OUT, SNUG_V_DIFFERED, SNUG_V_MADE_UP, SNUG_V_TUNE, SNUG_V_ASLEEP, SNUG_V_WATERED, SNUG_V_SANG, SNUG_V_MADE, SNUG_V_ORDER };

typedef struct { unsigned id; int who, to, verb, what, n, from, hops, told, day; } SnugNews;      /* who, to: 0..4, 5 you, -1 nobody. what: a good, a tune, an island */
typedef struct {
    /* what is kept */
    int need[5];                                      /* 0 hungry 1 lonely 2 restless 3 tired 4 curious, 0..1000 */
    int bond, bond_today;                             /* how fond of you, 0..1000 */
    int craze, mad, craze_was, craze_days;            /* the good he is mad about, how much 0..100; the one before; for how long */
    int tune, tune_on, tune_was;                      /* 1 + which, 0 none */
    int likes[5], has[SNUG_KINDS], told;              /* the others 0..100; what he has on him; chapters of his story */
    int gave, helped, hugged, story, word, brought;   /* the days you or he last did */
    /* now. Times are the minds' own clock */
    int act, phase, which, was[2], trips, gest, over, with, turns, jumps, again, hailed, asked, thanked, differs, talks, side;
    unsigned until, ready, away, gest_till, since, still, over_till, look_till, look_again, round, soon, shown;
    float gx, gz, w, best;
} SnugMind;
typedef struct {
    int alive, soup, soup_of, tune, fad, sang, feast, taken; unsigned seq, rng;      /* kept. tune: yours; fad: 1 + the good the whole village is mad about */
    SnugNews news[6][SNUG_NEWS];                      /* [5]: what you know */
    SnugMind of[5];
    unsigned ms; float left;                          /* their clock, in steps of 16 */
    int along;                                        /* 1 + who comes along with you */
    int pick[3], pick_a[3], pick_of; unsigned pick_till;      /* what you could say now; to what; 1 + to whom */
    int air, rides; unsigned gone, isle, sing_till;
    char heard[256]; unsigned heard_ms, heard_until, heard_next;      /* what you overhear (the game's clock) */
    int hum; float hum_vol;                           /* for the host: 1 + a tune somebody hums, and how near */
    int still;                                        /* tests, debug views: they stand where they always stood */
} SnugMinds;

/* who a neighbour is to you, 0..4 */
int bigo_cozy_level(const SnugMinds *m, int i);
int bigo_cozy_shows(const SnugMinds *m, int i);      /* SNUG_G_*: what he is doing with himself */
int bigo_cozy_over(const SnugMinds *m, int i);       /* SNUG_O_* */
int bigo_cozy_away(const SnugMinds *m, int i);
void bigo_cozy_choice(const SnugMinds *m, int k, char *out, int size);      /* the words on choice k, "" for none */
#endif
