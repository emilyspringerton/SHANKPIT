/* bigo_clothes.h -- what THE BIG O's clothes do (the phone's WARDROBE; how they look is apps/lobby/src/bigo_bodies.c, BIGO_WEARS_*).
 *
 * Founder 2026-12-30, to "do you want the clothes to do something? changing outfits where The Men can't see you could make them lose you, or the lab
 * smock could get you past the guards at the university": "yes".
 *   THE MEN     look for somebody in the clothes they saw. Out of sight for two seconds and into something they have not seen you in today: they have
 *               lost you (STORY's wrenches go, and the university's guards calm down). If they see you do it, or know those too, nothing comes of it.
 *   THE VAULT   in a smock or overalls you work there: what you take while no guard looks is not missed. They look round (clothes-turned).
 *   UNTIL       tomorrow (or your bed, when you die) they remember what you had on while they were after you.
 * Whether, and for how long, is PARENA, stdlib/shankpit/clothes_rules.prn. */
#ifndef SHANKPIT_BIGO_CLOTHES_H
#define SHANKPIT_BIGO_CLOTHES_H
#include "../common/protocol.h"

struct BigoRun;
typedef struct {
    int wears, on;                     /* what he has on; 1 once that is known */
    unsigned known; int day, deaths;    /* those they have seen today, a bit each; which day, and how often he had died */
    int changed, lost, taken;          /* for the record: changes while they were after him, those that shook them off, stacks nobody missed */
} BigoClothes;
enum { BIGO_CLOTHES_NOTHING = 0, BIGO_CLOTHES_LOSE, BIGO_CLOTHES_SEEN, BIGO_CLOTHES_KNOWN };      /* clothes-change */

void bigo_clothes_tick(struct BigoRun *r, int wears, unsigned now_ms);      /* once a frame, before bigo_run_tick: what he has on */
int  bigo_clothes_hunted(const struct BigoRun *r, unsigned now_ms);
int  bigo_clothes_known(const struct BigoRun *r, int wears);
int  bigo_clothes_would(const struct BigoRun *r, int wears, unsigned now_ms);      /* BIGO_CLOTHES_*: if he put that on now */
int  bigo_clothes_works_there(const struct BigoRun *r);      /* the university takes him for staff */
void bigo_clothes_remember(struct BigoRun *r);               /* they will know him in these */
#endif
