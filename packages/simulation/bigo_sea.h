/* bigo_sea.h -- what the water in BIG_O's cities does: to you, to everybody else, to cars; and the boats on it.
 *
 * Founder 2026-12-25, with a prompt: "visible water rendering driven by ocean.h, and player swimming physics ... Moored Skiffs". Where the
 * water is: packages/world/bigo_water.h. How somebody swims: shared_movement.h (shankpit_water_step). A boat is one of the city's cars
 * (F gets you in and out of it, it can be shot, it is on the tape) that is moved by vessel.h's hull instead of by wheels.
 *   YOU       wade, swim, dive, and leap out on to a pier.
 *   THE DEAD  and The Men do not swim: they stop where it gets deep. Whoever is thrown in drowns.
 *   A CAR     floods, puts you out, and stays down there.
 * How the other vessels differ from the first one, the skiff, is bigo_fleet.h's.
 * Everything here uses one clock, r->now_ms, so the surface you see is the one you float on. Numbers: PARENA bigo_water_rules.prn. */
#ifndef SHANKPIT_BIGO_SEA_H
#define SHANKPIT_BIGO_SEA_H
#include "../common/protocol.h"
#include "../world/bigo_water.h"
#include "bigo_fleet.h"

#define BIGO_SPLASHES 12
typedef struct { unsigned ms; float x, z, size; } BigoSplash;      /* something met the surface: for the ears and the spray */
typedef struct {
    int on;                                    /* this city has water */
    double sec;                                /* the waves' clock */
    int swims, was, up_was, under;             /* you: SHANKPIT_*, the tick before, your jump key, your eyes are under */
    int stay, told;                            /* you dived, and stay down there; you have been told how */
    float deep;                                /* how far under your feet are; below 0: over it */
    unsigned in_ms; float swum;                /* since when; how far you have swum, units */
    float dry_x[MAX_CLIENTS], dry_z[MAX_CLIENTS]; unsigned char dry[MAX_CLIENTS]; unsigned wet_ms[MAX_CLIENTS];
    float ally_x[64], ally_z[64]; unsigned char ally[64];
    unsigned flood_ms[MAX_BUGGIES];
    VesselState hull[MAX_BUGGIES]; float was_x[MAX_BUGGIES], was_z[MAX_BUGGIES]; unsigned char afloat[MAX_BUGGIES];
    unsigned next_moor_ms;
    float duck_x, duck_z; int duck;            /* where THE DUCK last stood dry */
    int drowned, flooded, boats_put;
    BigoSplash splash[BIGO_SPLASHES]; int splashes;
    BigoFleet fleet;                           /* what sails on it (bigo_fleet.h) */
} BigoSea;

/* the hooks (physics.h phys_set_water_hook, phys_set_boat_hook), for the run that bigo_sea_begin named. NULL = nobody's */
void bigo_sea_begin(void *run, const BigoCity *city);
int  bigo_sea_body(PlayerState *p);
void bigo_sea_boat(BuggyState *b, float throttle, float steer);
const BigoCity *bigo_sea_city(const BigoCity **out);      /* that run's city */
/* something big meets it at (x, z): spray, and a noise. size about 1 */
void bigo_sea_splash(void *run, float x, float z, float size);
/* a shot: where it goes into the water, if it does, it throws some up */
void bigo_sea_shot(float ox, float oy, float oz, float dx, float dy, float dz, float reach);
/* could one of yours stand at (x, z)? (0: it would be up to its neck, or over) */
int bigo_sea_dry(const BigoCity *c, float x, float z);
/* how high the water is at (x, z) now, or far down where there is none */
float bigo_sea_y(const BigoSea *q, const BigoCity *c, float x, float z);
#endif
