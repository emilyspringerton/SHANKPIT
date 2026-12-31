/* bigo_story.h -- STORY: BIG_O's city as an open world.
 *
 * Founder 2026-12-24: "ok lets name the current mode ARCADE and start working on STORY", "STORY can mostly be sandbox for now GTA style
 * open world". It is the same run (BigoRun, bigo_run_tick) in the same kind of city, with BigoStory.on set: no draft, no cards, no pack
 * that fires for you, no clock that brings The Men. Instead:
 *   HOME    a house of yours in the suburbs of one city that never changes. Your bed takes you to the evening or the morning.
 *   MONEY   taxi fares, what lies about, The Men's wallets, BIG RIG. Shops (stand in one, E) sell food, armour, repairs; the party
 *           store sells guns. You start with a knife, a hammer and a magnum.
 *   HEAT    killing people, blowing things up and shooting where people hear it: up to five stars, and that many of The Men (their
 *           level on the ARCADE clock). Out of their sight they search where they saw you last, and it cools.
 *   A JOB   somebody waits by your house (bigo_job.h).
 *   DEATH   you wake up at home at eight, a tenth poorer. Nothing is over.
 * It is saved as a few lines of text (bigo_story_save). Every number is PARENA, stdlib/shankpit/story_rules.prn. */
#ifndef SHANKPIT_BIGO_STORY_H
#define SHANKPIT_BIGO_STORY_H

#include "bigo_job.h"
#include "bigo_counsel.h"
#include "bigo_traffic.h"

#define BIGO_SHELF 3
#define BIGO_GOOD_GUN 10                               /* + the weapon */
enum { BIGO_GOOD_FOOD = 0, BIGO_GOOD_ARMOUR, BIGO_GOOD_REPAIR, BIGO_GOOD_PAINT };
enum { BIGO_AT_NOWHERE = 0, BIGO_AT_BED, BIGO_AT_SHOP, BIGO_AT_JOB };
/* what of ARCADE there is in it (story-has) */
enum { BIGO_HAS_PACK = 0, BIGO_HAS_LEVELS, BIGO_HAS_RIVALS, BIGO_HAS_BUGS, BIGO_HAS_DUCK, BIGO_HAS_RIG, BIGO_HAS_STRAINS };
enum { BIGO_DID_FARE = 1, BIGO_DID_GUN = 2, BIGO_DID_LOST = 4, BIGO_DID_SLEPT = 8, BIGO_DID_SWAM = 16, BIGO_DID_DUG = 32, BIGO_DID_LUNCH = 64, BIGO_DID_SHIP = 128 };       /* the first things there are to do */
enum { BIGO_CRIME_CITIZEN = 0, BIGO_CRIME_MAN, BIGO_CRIME_CAR, BIGO_CRIME_PUMP, BIGO_CRIME_SHOT, BIGO_CRIME_TAKE };

typedef struct {
    int on;                                            /* STORY; 0 is ARCADE, and nothing below means anything */
    int secs;                                          /* how hard it is, in seconds of an ARCADE run */
    int day;                                           /* the first is 1 */
    int money, money_plus; unsigned money_ms;          /* the last gain or price, and when (the HUD lights it) */
    unsigned owns;                                     /* weapons, a bit each */
    int heat, heat_c, stars; unsigned star_ms;         /* heat_c: hundredths; when the stars last changed */
    unsigned sent_ms;                                  /* the last moment some of them were on their way */
    unsigned seen_ms, shot_ms;                         /* when one of The Men last had you in sight; the last shot anybody heard */
    float last_x, last_y, last_z; int blind;           /* where that was; 1 = that is all they know */
    int at, sign, open;                                /* BIGO_AT_*: what E is for here; the shop's BIGO_SIGN_*; you are at its counter */
    int what;                                          /* BIGO_SIGN_ROW: which shop it is (PARENA bigo-shop-name) */
    int shelf[BIGO_SHELF];                             /* what it sells, -1 nothing */
    int no_ms_good; unsigned no_ms;                    /* you could not pay for that */
    float home_x, home_y, home_z, home_yaw;            /* where you wake up */
    float home_u0, home_u1, home_v0, home_v1;          /* the inside of the house, in its frame */
    int car;                                           /* the car you were in last, 1 + its slot */
    int own_kind, own_livery;                          /* your own: what stands before your house in the morning */
    float kerb_x, kerb_y, kerb_z, kerb_yaw; unsigned kerb_key;      /* there */
    int fares, deaths, hunted;                         /* for the record: fares paid, times you woke up, the most stars */
    int did;                                           /* BIGO_DID_*, for good */
    unsigned gold; int gold_day;                       /* the stacks you have had out of the university's vault, and the day of the last: they fill it up again (PARENA campus-gold-days) */
    BigoTraffic traffic;                               /* people driving about (bigo_traffic.h) */
    BigoJob job;                                       /* the mission there is (bigo_job.h) */
    int lab;                                           /* the third one: Hana has told you about the box (bigo_lab.h) */
    BigoCounsel counsel;                               /* the second one's man (bigo_counsel.h) */
    unsigned next_look_ms;
    int min_was;                                       /* the minute of the day at the last look: past midnight it is another day */
    int citizens_was, men_was, wrecked_was, blown_was, crates_was, shrines_was, fares_was, rig_was, duck_was;
} BigoStory;

#endif
