/* zombie_chunks_test.c -- the director's 32 m chunk table (zombie_chunks.h) and its PARENA numbers
 * (zombie_director_rules.c). `make test-zombie-chunks`. */
#include "zombie_chunks.h"

#include <assert.h>
#include <stdio.h>

int zombie_director_target(int phase, int minutes_survived);
int zombie_director_spawn_gap_ms(int deficit);
int zombie_director_chunk_capacity(int density_pct, int recent_kills);
int zombie_director_kill_memory_ms(int phase);
int zombies_sense_floor_m(int phase);
int zombies_lock_memory_ms(int phase);
int zombies_pack_alert_m(int phase);

/* a "building" covering x in [0, 16), any z: half of chunk (0, *) */
static int half_built(float x, float z) { (void)z; return x >= 0.0f && x < 16.0f; }
static int all_built(float x, float z) { (void)x; (void)z; return 1; }

int main(void) {
    int cx, cz;
    zchunk_coord(0.0f, 0.0f, &cx, &cz);     assert(cx == 0 && cz == 0);
    zchunk_coord(31.9f, 32.0f, &cx, &cz);   assert(cx == 0 && cz == 1);
    zchunk_coord(-0.1f, -32.1f, &cx, &cz);  assert(cx == -1 && cz == -2);   /* floors, not truncation */
    assert(zchunk_ring(0, 0, 0, 0) == 0 && zchunk_ring(3, -1, 0, 0) == 3 && zchunk_ring(-2, 4, 1, 1) == 3);
    printf("PASS: chunk coords floor toward -inf, ring is Chebyshev\n");

    zchunks_reset();
    ZChunk *a = zchunk_get(0, 0, 100);
    assert(a->used && a->density_pct == -1 && zchunk_count() == 1);
    assert(zchunk_get(0, 0, 200) == a && zchunk_count() == 1);              /* same key, same record */
    zchunk_measure(a, half_built);
    assert(a->density_pct >= 35 && a->density_pct <= 65);
    zchunk_measure(a, all_built);                                           /* measured once, never again */
    assert(a->density_pct <= 65);
    ZChunk *b = zchunk_get(-5, 7, 300);
    zchunk_measure(b, all_built);
    assert(b != a && b->density_pct == 100);
    printf("PASS: chunks are created on first look and measured once (half built %d%%, solid %d%%)\n",
           a->density_pct, b->density_pct);

    zchunk_note_kill(5.0f, 5.0f, 1000);
    zchunk_note_kill(6.0f, 9.0f, 2000);
    unsigned int mem = (unsigned int)zombie_director_kill_memory_ms(1);
    assert(zchunk_recent_kills(a, 2500, mem) == 2);
    assert(zchunk_recent_kills(a, 1000 + mem + 1, mem) == 1);
    assert(zchunk_recent_kills(a, 2000 + mem + 1, mem) == 0);
    printf("PASS: kills are remembered per chunk for %u ms\n", mem);

    zchunks_reset();
    for (int i = 0; i < ZCHUNK_TABLE + 50; i++) zchunk_get(i, -i, (unsigned int)i + 1);
    assert(zchunk_count() == ZCHUNK_TABLE);                                 /* full, never more */
    ZChunk *n = zchunk_get(9999, 9999, 100000);
    assert(n->cx == 9999 && n->density_pct == -1);
    printf("PASS: a full table reuses the stalest chunk (%d records)\n", zchunk_count());

    /* PARENA director numbers: more zombies than the old 2-by-day / 12-by-night, rising with time survived */
    assert(zombie_director_target(1, 0) == 14 && zombie_director_target(3, 0) == 34);
    assert(zombie_director_target(1, 6) == 17 && zombie_director_target(1, 60) == 20);
    assert(zombie_director_spawn_gap_ms(12) < zombie_director_spawn_gap_ms(5) &&
           zombie_director_spawn_gap_ms(5) < zombie_director_spawn_gap_ms(1));
    assert(zombie_director_chunk_capacity(60, 0) > zombie_director_chunk_capacity(0, 0));   /* blocks hide more */
    assert(zombie_director_chunk_capacity(60, 2) == zombie_director_chunk_capacity(60, 0) - 2);
    assert(zombie_director_chunk_capacity(0, 9) == 0);
    assert(zombies_sense_floor_m(3) > zombies_sense_floor_m(1) && zombies_sense_floor_m(1) > 20);
    assert(zombies_lock_memory_ms(1) > 6000 && zombies_pack_alert_m(3) >= zombies_pack_alert_m(1));
    printf("PASS: director rules (target day %d night %d, +%d after an hour survived)\n",
           zombie_director_target(1, 0), zombie_director_target(3, 0),
           zombie_director_target(1, 60) - zombie_director_target(1, 0));
    printf("ALL PASS\n");
    return 0;
}
