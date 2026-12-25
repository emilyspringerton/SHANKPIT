/* bigo_treasure.h -- what the islands of BIG_O's sea do to a run: which one you are on, who is on it, and what is buried there.
 *
 * Founder 2026-12-25: "ok do islands". Where they are: packages/world/bigo_isles.h.
 *   A BOTTLE  floats off some of the piers and jetties. In it is a map: the X of the nearest island nobody has dug on.
 *   THE X     Stand on it and press E: you dig for 2.6 s, and may not walk off meanwhile. STORY pays in money, and often a gun you have
 *             not got; ARCADE in XP and a choice of two powers.
 *   THE CREW  that buried it gets up, one after the other, round you.
 *   THE DEAD  have the wood and the wreck, pirates the haven, The Men their outpost: they are there whether they are after you or not, and
 *             in STORY being seen there is two stars.
 * Numbers: PARENA bigo_isle_rules.prn. */
#ifndef SHANKPIT_BIGO_TREASURE_H
#define SHANKPIT_BIGO_TREASURE_H
#include "../common/protocol.h"
#include "../world/bigo_isles.h"

#define BIGO_DUG_MAX 96
#define BIGO_BOTTLES_MAX 4
typedef struct {
    unsigned at, was, at_ms;               /* the island you are on (BigoIsle.id), 0 = none; the last one; when you landed (its name is shown) */
    int a, b, kind, ring; float x, y, z;   /* its cell, BIGO_ISLE_*, how far out; its X */
    int on_x;                              /* you stand on it, and nobody has dug there */
    unsigned dig_ms;                       /* since when you dig, 0 = you do not */
    unsigned dug[BIGO_DUG_MAX]; int dug_n; /* the islands that have nothing left, the last so many; all of them */
    unsigned chest_ms; float cx, cy, cz, cyaw; int cash, gun;      /* the last one you opened (or the hole you are digging): when, where, what was in it (gun: 1 + the weapon) */
    int crew, crew_all; unsigned crew_ms;  /* still to get up */
    int guards; unsigned cleared[8]; int cleared_n;          /* The Men left on this island; the outposts that have none any more */
    float round_x, round_z;                /* where they go on their rounds, now */
    unsigned map; int map_a, map_b; float map_x, map_z; unsigned map_ms;      /* the island whose map you have */
    struct { unsigned id; float x, z; } bottle[BIGO_BOTTLES_MAX]; int bottles;      /* those near you */
    unsigned drunk[32]; int drunk_n;       /* the ones you have fished out */
    unsigned look_ms;
    int landed, bottled;                   /* tests, the log */
} BigoIsles;

int bigo_treasure_done(const BigoIsles *t, unsigned id);      /* that island has been dug */
/* which bottles float near (hx, hz): a function of the city and of what you have fished out. By the tick; and by the host while a tape plays */
void bigo_treasure_bottles(BigoIsles *t, const BigoCity *c, float hx, float hz);
/* the X of island q is the one your map shows */
static inline int bigo_treasure_mapped(const BigoIsles *t) { return t->map != 0 && !bigo_treasure_done(t, t->map); }
#endif
