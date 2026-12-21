/* zombie_chunks.c -- see zombie_chunks.h. */
#include "zombie_chunks.h"

#include <math.h>
#include <string.h>

static ZChunk g_chunks[ZCHUNK_TABLE];

void zchunks_reset(void) { memset(g_chunks, 0, sizeof g_chunks); }

void zchunk_coord(float x, float z, int *cx, int *cz) {
    *cx = (int)floorf(x / ZCHUNK_SIZE);
    *cz = (int)floorf(z / ZCHUNK_SIZE);
}

int zchunk_ring(int cx, int cz, int hx, int hz) {
    int dx = cx > hx ? cx - hx : hx - cx, dz = cz > hz ? cz - hz : hz - cz;
    return dx > dz ? dx : dz;
}

static unsigned int zchunk_hash(int cx, int cz) {
    unsigned int h = (unsigned int)cx * 73856093u ^ (unsigned int)cz * 19349663u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}

ZChunk *zchunk_get(int cx, int cz, unsigned int now_ms) {
    unsigned int start = zchunk_hash(cx, cz) % ZCHUNK_TABLE;
    ZChunk *stalest = &g_chunks[start];
    for (int probe = 0; probe < ZCHUNK_TABLE; probe++) {
        ZChunk *c = &g_chunks[(start + (unsigned int)probe) % ZCHUNK_TABLE];
        if (c->used && c->cx == cx && c->cz == cz) { c->touch_ms = now_ms; return c; }
        if (!c->used) { stalest = c; break; }
        if ((int)(c->touch_ms - stalest->touch_ms) < 0) stalest = c;
    }
    /* New chunk: an empty slot on the probe path, or (table full) the one touched longest ago. Reusing a
       stale slot can leave it off its own probe path for a later lookup of the old key; that key just gets
       a fresh record and a fresh measurement, which is the same thing an eviction means anyway. */
    memset(stalest, 0, sizeof *stalest);
    stalest->used = 1;
    stalest->cx = cx; stalest->cz = cz;
    stalest->density_pct = -1;
    stalest->touch_ms = now_ms;
    return stalest;
}

void zchunk_measure(ZChunk *c, int (*blocked)(float x, float z)) {
    if (!c || c->density_pct >= 0) return;
    int in = 0, n = 0;
    float step = ZCHUNK_SIZE / (float)ZCHUNK_SAMPLES;
    for (int i = 0; i < ZCHUNK_SAMPLES; i++)
        for (int j = 0; j < ZCHUNK_SAMPLES; j++) {
            float x = ((float)c->cx * ZCHUNK_SIZE) + step * ((float)i + 0.5f);
            float z = ((float)c->cz * ZCHUNK_SIZE) + step * ((float)j + 0.5f);
            if (blocked && blocked(x, z)) in++;
            n++;
        }
    c->density_pct = (in * 100) / n;
}

void zchunk_note_kill(float x, float z, unsigned int now_ms) {
    int cx, cz;
    zchunk_coord(x, z, &cx, &cz);
    ZChunk *c = zchunk_get(cx, cz, now_ms);
    c->kill_ms[c->kill_head % ZCHUNK_KILLS] = now_ms ? now_ms : 1u;
    c->kill_head++;
}

int zchunk_recent_kills(const ZChunk *c, unsigned int now_ms, unsigned int memory_ms) {
    if (!c) return 0;
    int n = 0;
    for (int i = 0; i < ZCHUNK_KILLS; i++)
        if (c->kill_ms[i] && now_ms - c->kill_ms[i] < memory_ms) n++;
    return n;
}

int zchunk_count(void) {
    int n = 0;
    for (int i = 0; i < ZCHUNK_TABLE; i++) n += g_chunks[i].used;
    return n;
}
