#ifndef FOREST_LOOT_HOST_H
#define FOREST_LOOT_HOST_H
/* forest_loot_host.h -- the trusted half of BIG_O's forest loot (quest bigo.220 "Harvest").
 *
 * The forest is a WASM level (PARENA stdlib/big_o/forest). Its dispatch import accepts only the forest family,
 * 3300-3319, so the module can only CLAIM a pick-up: 3304 FOREST_DNA_PICKED_UP (a = zombie slot, b = DNA base 0-2,
 * c = amount). This relay reads those rows, refuses any payload out of range, credits the phone's lab samples
 * (Phone.samples[], the store the lab's stations spend, clamped like the stations clamp it) and dispatches the
 * host-only row the quests listen for: 3320 ZOMBIE_DNA_HARVESTED with the same payload. Same trust split as BRAWLPIT
 * (module family in, host family out).
 *
 * Crystals (quest bigo.230 "It Glints"): 3305 FOREST_CRYSTAL_LANDED (a = suffix 0-5, b = depth) becomes the host-only
 * 3321 LOOT_CRYSTAL_DROPPED; 3306 FOREST_CRYSTAL_PICKED_UP (same payload) adds one to Phone.crystals[suffix].
 *
 * The lobby calls forest_loot_pump once a frame; tests call it after stepping the level. */
#include "../common/phone.h"
#include <stdint.h>

typedef struct {
    int32_t cursor;  /* the next REFLUX row (absolute) to read */
    int lost;        /* rows the ring overwrote before they were read */
    int refused;     /* claims with a payload out of range */
    int dna;         /* DNA strands credited since init */
    int crystals;    /* crystals credited since init */
} ForestLoot;

/* start reading at the current end of the log: nothing already dispatched is replayed */
void forest_loot_init(ForestLoot *fl);
/* handle every new row; returns how many claims were credited */
int forest_loot_pump(ForestLoot *fl, Phone *p);

#define FOREST_LOOT_MAX_DEPTH 16          /* depth tiers a claim may name */
#define FOREST_LOOT_MAX_DNA_PER_PICKUP 3 /* depth 1 gives 1-2; quest bigo.300 Deeper may raise it */

int labst_max_samples(void); /* lab_station_rules.c (PARENA-generated, no header): the lab's sample cap */

#endif
