/* forest_loot_host.c -- see forest_loot_host.h. */
#include "forest_loot_host.h"
#include "../reflux/reflux_runtime.h"

void forest_loot_init(ForestLoot *fl) {
    fl->cursor = reflux_host_total_dispatched();
    fl->lost = 0;
    fl->refused = 0;
    fl->dna = 0;
    fl->crystals = 0;
}

static int dna_claim(ForestLoot *fl, Phone *p, int slot, int base, int amount) {
    int cap = labst_max_samples();
    if (slot < 0 || slot > 31 || base < 0 || base > 2 || amount < 1 || amount > FOREST_LOOT_MAX_DNA_PER_PICKUP) {
        fl->refused++;
        return 0;
    }
    p->samples[base] += amount;
    if (p->samples[base] > cap) p->samples[base] = cap;
    fl->dna += amount;
    reflux_host_dispatch(REFLUX_ACTION_ZOMBIE_DNA_HARVESTED, slot, base, amount);
    return 1;
}

static int crystal_ok(ForestLoot *fl, int suffix, int depth) {
    if (suffix < 0 || suffix >= BP_CRYSTAL_SUFFIXES || depth < 1 || depth > FOREST_LOOT_MAX_DEPTH) {
        fl->refused++;
        return 0;
    }
    return 1;
}

int forest_loot_pump(ForestLoot *fl, Phone *p) {
    int32_t total = reflux_host_total_dispatched(), oldest = reflux_host_oldest_abs(), abs;
    int credited = 0;
    if (fl->cursor < oldest) {
        fl->lost += (int)(oldest - fl->cursor);
        fl->cursor = oldest;
    }
    /* rows this pump dispatches land after `total` and are not ours to read: stop at the end seen on entry */
    for (abs = fl->cursor; abs < total; abs++) {
        int i = reflux_host_index_for_abs(abs), t = reflux_host_action_type_at(i);
        int a = reflux_host_action_a_at(i), b = reflux_host_action_b_at(i);
        if (t == REFLUX_ACTION_FOREST_DNA_PICKED_UP) {
            credited += dna_claim(fl, p, a, b, reflux_host_action_c_at(i));
        } else if (t == REFLUX_ACTION_FOREST_CRYSTAL_LANDED && crystal_ok(fl, a, b)) {
            reflux_host_dispatch(REFLUX_ACTION_LOOT_CRYSTAL_DROPPED, a, b, 0);
            credited++;
        } else if (t == REFLUX_ACTION_FOREST_CRYSTAL_PICKED_UP && crystal_ok(fl, a, b)) {
            p->crystals[a]++;
            fl->crystals++;
            credited++;
        }
    }
    fl->cursor = reflux_host_total_dispatched();
    return credited;
}
