/* zombie_chunks.h -- the map, cut into 32 m chunks as the player walks (BIG_O zombie sandbox director).
 *
 * Founder 2026-12-21: "we need a map auto chunking system as we evolve our bigo zombie sandbox ... start
 * chunking the map so we can add more enemies closer to the player". Nothing is authored per chunk: a chunk
 * record appears the first time the director looks at that piece of the city, its built-up density is measured
 * once against the level's boxes (zchunk_measure), and it remembers the kills made in it. The table is a fixed
 * open-addressed hash; when full, the chunk touched longest ago is reused, so a run of any length fits.
 *
 * Plain C, no SDL, no ServerState: geometry only. The numbers that decide play (capacity per density, how long
 * a kill counts) are PARENA (stdlib/shankpit/zombie_director_rules.prn); the director that uses both lives in
 * witness_ai.c (witness_ai_zombies_tick). Later systems that need "which piece of the city is this" (streaming
 * level geometry, loot per block, block ownership) can key on the same (cx, cz). */
#ifndef ZOMBIE_CHUNKS_H
#define ZOMBIE_CHUNKS_H

#define ZCHUNK_SIZE 32.0f
#define ZCHUNK_TABLE 512
#define ZCHUNK_KILLS 8       /* kill timestamps kept per chunk */
#define ZCHUNK_SAMPLES 5     /* density is measured on a 5x5 grid of points */

typedef struct {
    int used;
    int cx, cz;
    int density_pct;         /* -1 until measured: share of sample points inside a building box */
    unsigned int touch_ms;   /* last time the director looked at it (eviction order) */
    unsigned int kill_ms[ZCHUNK_KILLS];
    int kill_head;
} ZChunk;

void zchunks_reset(void);
void zchunk_coord(float x, float z, int *cx, int *cz);
/* Chebyshev distance in chunks: 0 = the player's own chunk, 1 = the 8 around it, ... */
int zchunk_ring(int cx, int cz, int hx, int hz);
/* The record for (cx, cz), created if new (evicting the stalest when the table is full). Never NULL. */
ZChunk *zchunk_get(int cx, int cz, unsigned int now_ms);
/* Measure density once: blocked(x, z) returns nonzero inside a building. */
void zchunk_measure(ZChunk *c, int (*blocked)(float x, float z));
void zchunk_note_kill(float x, float z, unsigned int now_ms);
int zchunk_recent_kills(const ZChunk *c, unsigned int now_ms, unsigned int memory_ms);
int zchunk_count(void);   /* records in use */

#endif
