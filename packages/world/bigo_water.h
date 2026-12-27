/* bigo_water.h -- the water in BIG_O's cities: a sea at the edge of some, a canal through others.
 *
 * Founder 2026-12-25, with a prompt: "introducing a deterministic sea level (y = 0), coastal terrain drop-offs in OLD PORT, flooded canals
 * in inland cities". docs2/specs/BIGO_WATER_AND_COAST.md is the whole of it.
 *
 * THE SEA. The city goes on for ever in three directions. In the fourth, +x, a street along z is the last one, the promenade; the blocks
 * from there on are the shore (one of them: lawn, beach, a shelf that goes down, a pier in every other one) and then open water, 14 m deep,
 * for good. The city comes down to it over the streets before. Its level is y = 0; the waves on it are ocean.h's.
 * A CANAL is the highway's cutting with water in it: no exits, every street goes over on a bridge, steps lead down.
 *
 * All of it is a function of (seed, kind) like the rest of the city. Numbers: PARENA bigo_water_rules.prn. No GL. */
#ifndef SHANKPIT_BIGO_WATER_H
#define SHANKPIT_BIGO_WATER_H
#include "bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BIGO_NO_COAST (1 << 20)
enum { BIGO_WATER_SEA = 0, BIGO_WATER_CANAL = 1 };

/* the promenade: the last street along z before the sea (its column), or BIGO_NO_COAST */
int bigo_coast(const BigoCity *c);
/* is block column bx the shore or beyond it? */
int bigo_sea_block(const BigoCity *c, int bx);
/* are this city's highways canals? */
int bigo_canal(const BigoCity *c);

/* Is there water over (x, z)? Its kind in *where (or NULL). The ground is under y = 0 there. (A bridge or a pier may be over the water) */
int bigo_water_at(const BigoCity *c, float x, float z, int *where);
/* how high its surface is there, sec seconds into the hour. In units, about y = 0 */
float bigo_water_y(const BigoCity *c, float x, float z, double sec);
/* the same without asking whether there is any; where: BIGO_WATER_* */
float bigo_wave_y(int where, float x, float z, double sec);
float bigo_wave_most(int where);      /* no crest is higher */

/* the shore: how high the land is at (x, z), east of the promenade */
float bigo_shore_y(const BigoCity *c, float x, float z);

/* a pier: its deck from (x0, z) out to (x1, z), wide across, y high. Steps go down into the water on side `way` (-1 or 1 along z) over
 * sx0..sx1. A light at its end, or a hut, or neither */
typedef struct { float x0, x1, z, wide, y, sx0, sx1; int way, light, hut; unsigned h; } BigoPier;
int bigo_pier(const BigoCity *c, int bz, BigoPier *out);
/* rocks at the water's edge, to look at: rock k of block row bz, 0 = there is none */
#define BIGO_ROCKS 9
int bigo_shore_rock(const BigoCity *c, int bz, int k, float *x, float *y, float *z, float *size, unsigned *h);
/* steps down to the canal in street column i, beside block row j: from the quay at (x0..x1, z0) down to the bed at z1 */
typedef struct { float x0, x1, z0, z1, top, bed; int side; } BigoSteps;
int bigo_canal_steps(const BigoCity *c, int i, int j, BigoSteps *out);

/* does something of the shore's or the canal's stand in the water at (x, z): its bank, its steps? (What a boat cannot go over) */
int bigo_water_shut(const BigoCity *c, float x, float z);

/* where boats lie. key: never 0 */
typedef struct { unsigned key; float x, z, yaw; int where, kind /* bigo_fleet_rules.prn's */; } BigoMooring;
#define BIGO_MOORINGS_MAX 6
int bigo_moorings(const BigoCity *c, int bx, int bz, BigoMooring *out, int max);

#ifdef __cplusplus
}
#endif
#endif
