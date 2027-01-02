/* bigo_cozy.h -- SNUGPIT: the cozy mode, a third way to be in BIG_O's city (ARCADE, STORY, this).
 *
 * Founder 2026-12-28: "adding COZYPIT or whatever its called to shankpit native"; "cozy branch is the right thing its just a starting point and
 * needs to be taken to the next level with like gatherable trade goods and crafting etc you can copy a lot of that from GFD ... but again make
 * it cohesive with SHANKPIT Arcade". GF's cozy branch is where the island life comes from (gf/cozy/), GoblinFoxDragon where the trades do.
 *
 * It is a BigoRun like the others: STORY's city, its sea, its islands, its boats and cars. You live on the haven, the first island out. Nobody
 * there is after anybody: no zombies, no Men, and nothing you do can hurt. What is new is what there is to do:
 *   GATHER   trees, stones, the tide's leavings, fish, a garden, what somebody buried, the city's crates
 *   MAKE     at the workbench and over the pot: six trades, each with a skill, a day of the week it likes, and FINE work
 *   TRADE    Mabel's counter, any shop in the city, orders on the board by the jetty
 *   GIVE     the neighbours each want something every day; the village builds what you bring it the makings of
 * One button (E) does what there is to do here and says so; Q is the kind thing (hug a tree, kick a dandelion); B is the bag.
 * docs2/specs/BIGO_COZY.md is the whole of it. Numbers and words: PARENA bigo_cozy_rules.prn, bigo_cozy_words.prn. */
#ifndef SHANKPIT_BIGO_COZY_H
#define SHANKPIT_BIGO_COZY_H
#include "../common/protocol.h"
#include "../world/bigo_isles.h"
#include "bigo_cozy_folk.h"
#include "bigo_skate.h"
#include "bigo_town_run.h"

#define SNUG_GOODS 85
#define SNUG_MADE 33                /* the first that is made: good SNUG_MADE + r comes of recipe r */
#define SNUG_SKILLS 10
#define SNUG_FOLK 5
#define SNUG_BEDS 8
#define SNUG_PROJECTS 6
#define SNUG_ORDERS 3
#define SNUG_USED_MAX 384
#define SNUG_LIES_MAX 72
#define SNUG_TREES_MAX 170
#define SNUG_STONES_MAX 64
#define SNUG_ROWS_MAX 260

/* what E would do now */
enum { SNUG_DO_NOTHING = 0, SNUG_DO_TALK, SNUG_DO_GIVE, SNUG_DO_SLEEP, SNUG_DO_BENCH, SNUG_DO_POT, SNUG_DO_COUNTER, SNUG_DO_ORDERS, SNUG_DO_PLANS, SNUG_DO_PLANT, SNUG_DO_WATER,
       SNUG_DO_PICK, SNUG_DO_TAKE, SNUG_DO_TREE, SNUG_DO_STONE, SNUG_DO_DIG, SNUG_DO_CAST, SNUG_DO_PACK, SNUG_DO_PULL, SNUG_DO_SHOP, SNUG_DO_SIT, SNUG_DO_RISE,
       SNUG_DO_MEET, SNUG_DO_HAND, SNUG_DO_MARKET, SNUG_DO_BOOK, SNUG_DO_INN, SNUG_DO_FERRY, SNUG_DO_PLOT, SNUG_DO_OWN_BED };      /* the town's: a word with somebody, something they would like, and the places */
/* and Q */
enum { SNUG_KIND_NOTHING = 0, SNUG_KIND_HUG, SNUG_KIND_KICK, SNUG_KIND_CROP };
/* what is open (BIGO_PHASE_SNUG) */
enum { SNUG_MENU_NONE = 0, SNUG_MENU_BENCH, SNUG_MENU_POT, SNUG_MENU_COUNTER, SNUG_MENU_ORDERS, SNUG_MENU_PLANS, SNUG_MENU_BAG, SNUG_MENU_MARKET, SNUG_MENU_BOOK };
enum { SNUG_SPOT_BENCH = 0, SNUG_SPOT_POT, SNUG_SPOT_COUNTER, SNUG_SPOT_ORDERS, SNUG_SPOT_PLANS, SNUG_SPOT_BED, SNUG_SPOT_SEAT, SNUG_SPOTS };
enum { SNUG_FLOAT_NONE = 0, SNUG_FLOAT_WAITS, SNUG_FLOAT_BITES };
enum { SNUG_FORAGING = 0, SNUG_MINING, SNUG_FISHING, SNUG_GARDENING, SNUG_WOODWORK, SNUG_SMITHING, SNUG_CLOTH, SNUG_COOKING, SNUG_JEWELLERY, SNUG_APOTHECARY };

typedef struct { int good, n, a, b, pay; } SnugOrder;                  /* n 0: nothing on this nail; (a, b): the island that asks */
typedef struct { int kind, id, fine; } SnugRow;                        /* a line of what is open: kind is the menu's page, id a recipe, a good, a nail, a makings */
typedef struct { float x, y, z, size; unsigned id; int k, kind, good, gone; } SnugThing;      /* k: which tree or stone of the island's it is */

typedef struct {
    int on;
    /* what is kept (bigo_cozy_save) */
    int day, money, snug;                       /* snug 0..1000 */
    int skill[SNUG_SKILLS];                     /* tenths of a level */
    int have[SNUG_GOODS][2], sold[SNUG_GOODS];  /* [1]: FINE ones */
    int hearts[SNUG_FOLK], want[SNUG_FOLK], want_n[SNUG_FOLK], want_done[SNUG_FOLK], met[SNUG_FOLK];
    int built, raising, put[3];                 /* how many of the village's projects stand; the next is paid for and stands tomorrow; what is on its pile */
    SnugOrder order[SNUG_ORDERS]; int orders_done;
    struct { int crop, nights, wet; } bed[SNUG_BEDS];      /* crop: 1 + which, 0 empty */
    struct { unsigned id; int n; } used[SNUG_USED_MAX]; int used_n;      /* what has given today, and how often */
    unsigned dug[16]; int dug_n;                /* the islands whose X you have dug at today */
    int hugs, seed_pick, made, earned;          /* hugs today; the crop you would plant; tallies */
    unsigned dice;                              /* how many rolls there have been */
    /* the island you are on, as it is today */
    unsigned here; int here_day, here_kind;
    BigoIsle home; int has_home;
    SnugThing tree[SNUG_TREES_MAX], stone[SNUG_STONES_MAX], lie[SNUG_LIES_MAX]; int trees, stones, lies;
    /* now */
    int act, act_k, kindly, kindly_k;           /* SNUG_DO_* and whose; SNUG_KIND_* */
    char say[96], kind_say[64];                 /* the prompts */
    int work, work_k; unsigned work_ms, work_until; float work_x, work_z;      /* you are at it: SNUG_DO_TREE, _STONE, _WATER */
    int line; unsigned line_ms, bite_ms, bite_until; float line_x, line_z; int line_good; unsigned caught_ms;      /* SNUG_FLOAT_*; what it is */
    unsigned asleep_ms; int turned;             /* you are lying down since; the morning has come */
    int sitting; unsigned hug_ms, second_ms, minute_ms;
    int shop;                                   /* you stand in a shop of the city's */
    struct { float x, y, z, yaw, step, v; } folk[SNUG_FOLK]; int folk_there;
    BigoTownRun town;                           /* bigo_town_run.h: the other island, and everybody on it */
    SnugMinds minds;                            /* bigo_cozy_folk.h: what they want, know and like, and what you could say to them */
    int speaker; char words[256]; unsigned words_ms, words_until;                 /* somebody says so. speaker: 1 + who; TOWN_SPEAKS + who of the town's */
    int got, got_n, got_fine; unsigned got_ms;                                    /* the last thing you came by */
    /* what is open */
    int menu, page, sel, top; char note[96]; int note_good; unsigned note_ms;
    int keep;                                   /* the host: write it down */
    int heard;                                  /* and a sound: 1 a small thing, 2 a good one, 3 no, 4 a fish bites, 5 morning; it sets it back to 0 */
} BigoCozy;

/* (bigo_run.h has the calls that need a BigoRun) */
void bigo_cozy_spot(const BigoIsle *home, int spot, float *x, float *y, float *z);      /* SNUG_SPOT_*: where it stands */
void bigo_cozy_bed(const BigoIsle *home, int k, float *x, float *y, float *z);          /* the garden's */
int  bigo_cozy_total(const BigoCozy *c, int good);                                       /* plain and fine */
int  bigo_cozy_pick(const BigoCozy *c);                                                  /* 0..2: the best one you have */
int  bigo_cozy_rod(const BigoCozy *c);
int  bigo_cozy_rows(const BigoCozy *c, SnugRow *out, int max);                           /* the lines of the page that is open */
int  bigo_cozy_pages(int menu);
const char *bigo_cozy_page_name(const BigoCozy *c, int menu, int page);
int  bigo_cozy_can(const BigoCozy *c, int recipe);                                       /* how many times you have what it takes */
int  bigo_cozy_friends(const BigoCozy *c);
int  bigo_cozy_save(const BigoCozy *c, const BigoSkate *k, const DayNightClock *clock, char *out, int n);    /* bytes, 0 if it did not fit */
#endif
