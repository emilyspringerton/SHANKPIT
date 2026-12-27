/* bigo_fleet.h -- what floats on BIG_O's water, from a jet ski to an oil tanker.
 *
 * Founder 2026-12-26: "Add more vessels. Jet ski, schooner whatever u think oil tankers etc". Until then there was the skiff (bigo_sea.h). A vessel is
 * still one of the city's BuggyStates, `boat` says which (PARENA bigo_fleet_rules.prn's numbers), so F, shooting it, a crash, and a run's tape need
 * nothing new. What is new:
 *   SIZE      its hull is an outline, and other boats, piers and the bottom meet that. From the trawler up you walk about on it.
 *   DECKS     go where the vessel goes, with whoever stands on them: rails, houses, stairs, containers, a gangway down to the water.
 *   THE ROADS along the coast: ships at anchor, and ships that pass, each a function of (seed, the sea's clock). Near you they are really there; you
 *             can come alongside, climb aboard, and take the wheel.
 *   THE WIND  is the schooner's.
 *   THE END   of a tanker is a long one, and the oil burns on the water.
 * docs2/specs/BIGO_FLEET.md. No GL. */
#ifndef SHANKPIT_BIGO_FLEET_H
#define SHANKPIT_BIGO_FLEET_H
#include "../common/protocol.h"
#include "../world/bigo_water.h"

struct BigoRun;
enum { BIGO_BOAT_NONE = 0, BIGO_BOAT_SKIFF, BIGO_BOAT_JETSKI, BIGO_BOAT_SPEEDBOAT, BIGO_BOAT_TRAWLER, BIGO_BOAT_TUG, BIGO_BOAT_SCHOONER, BIGO_BOAT_PATROL, BIGO_BOAT_TANKER, BIGO_BOAT_BOXSHIP, BIGO_BOATS };

#define FLEET_PARTS 96
/* something solid on a deck. what: 'b' a box, 'h' one from side to side of the hull, 'z' / 'x' a slope along that (y0 at its low end of the axis, y1 at the other) */
typedef struct { char what; float x0, x1, y0, y1, z0, z1; } FleetPart;
typedef struct {
    int kind, decked, big;                         /* you walk on it; it is a ship, and feels no wave */
    float hl, hw, deep, deck, top, weight;         /* half its length and its beam, its draught, its deck over the water, its height; units */
    int knots; float kz[16], kw[16];               /* its outline: how far along, half as wide */
    int parts; FleetPart part[FLEET_PARTS];
    float gate0, gate1, rail;
    float seat[3], door[3];
} FleetKind;
const FleetKind *bigo_fleet_kind(int boat);        /* (a car's, 0, is the skiff's) */
float bigo_fleet_beam(const FleetKind *k, float z);                            /* half as wide there; 0 beyond its ends */
static inline int bigo_boat_decked(int boat) { return boat >= BIGO_BOAT_TRAWLER && boat != BIGO_BOAT_PATROL && boat < BIGO_BOATS; }

/* where one is, as its own directions: x right, z ahead, y up from the waterline */
typedef struct { float x, y, z, fx, fz, rx, rz, pitch, roll; } FleetAt;
void bigo_fleet_at(const BuggyState *b, FleetAt *o);
void bigo_fleet_spot(const FleetAt *f, float lx, float ly, float lz, float out[3]);
void bigo_fleet_local(const FleetAt *f, float x, float y, float z, float out[3]);

/* ---- the roads ---- */
typedef struct { unsigned key, h; int kind, name, paint, sails; float x, z, yaw; } BigoShip;
/* those within `reach` of z along the coast, now. sails: it is under way; else it lies at anchor. Returns how many */
int bigo_ships(const BigoCity *c, double sec, float z, float reach, BigoShip *out, int max);
int bigo_ship_key(unsigned key);                                               /* is it one of theirs? 1 at anchor, 2 under way */
int bigo_ship_name(unsigned key);
int bigo_boat_paint(int kind, unsigned h);

/* ---- the wind ---- */
float bigo_wind(const BigoCity *c, double sec);                                /* where it comes from: the yaw you would face it with */
float bigo_wind_off(float yaw, float wind);                                    /* how far off the bow, -180..180: + from the left */

#define FLEET_GONE 24
typedef struct { int slot; unsigned home; float x, z, yaw; int air; } FleetRide;       /* whose deck you are on (slot + 1), and where it was */
typedef struct {
    unsigned char way[MAX_BUGGIES];                /* it sails by the clock: nobody has the wheel but its own crew */
    unsigned char mine[MAX_BUGGIES];               /* you have had the wheel of it */
    unsigned gone[FLEET_GONE]; int gone_n;         /* ships of the roads that are not where the clock says any more */
    int blown[MAX_BUGGIES]; unsigned next_blow_ms[MAX_BUGGIES], next_burn_ms, next_look_ms, next_leak_ms[MAX_BUGGIES];
    FleetRide ride[MAX_CLIENTS];
    int came, taken, sunk, boarded;                /* counted: ships met, wheels taken, ships sunk by you; whether you have been on one */
    unsigned toast_aground_ms;
} BigoFleet;

/* bigo_sea.c's */
void bigo_fleet_tick(struct BigoRun *r, ServerState *s, const BigoCity *c, unsigned now);
void bigo_fleet_sail(struct BigoRun *r, const BigoCity *c, BuggyState *b);     /* one tick of a ship that keeps to its lane */
int  bigo_fleet_gone(const BigoFleet *f, unsigned key);
/* does its hull, there, stand in something: the land, too little water, a pier, a jetty? */
int  bigo_fleet_shut(const BigoCity *c, const FleetKind *k, float x, float z, float yaw);
/* how far (x, z) is from its side; below 0 inside. n: which way is out */
float bigo_fleet_off(const FleetKind *k, const FleetAt *f, float x, float z, float n[2]);

/* ---- you ---- (physics.h's hooks, by way of bigo_cars.c's) */
int  bigo_fleet_solid_ray(const float o[3], const float d[3], float *t, float n[3]);
void bigo_fleet_push(PlayerState *p, float was_y);
int  bigo_fleet_view_ray(const float o[3], const float d[3], float *t);                       /* for a camera: every hull but the one you are at the wheel of */
int  bigo_fleet_ray(const BuggyState *b, const float o[3], const float d[3], float *t);      /* the same, one of them */
int  bigo_fleet_deck_of(const struct BigoRun *r, int slot);                    /* the slot of the vessel somebody stands on, or -1 */
/* where you get in: a car's middle, a vessel's wheel */
void bigo_fleet_door(const BuggyState *b, float o[3]);
/* where you sit or stand at it */
void bigo_fleet_seat(const BuggyState *b, float o[3]);
/* F, out of it: puts them on their feet somewhere sensible (its deck, a pier, a gangway). 0: as from a car */
int  bigo_fleet_step_out(PlayerState *p, const BuggyState *b);
int  bigo_fleet_hull(int boat);

/* ---- the oil ---- how far it burns round a tanker's wreck, 0: not. sec: since it was lost */
float bigo_fleet_slick(int boat, float sec);
#endif
