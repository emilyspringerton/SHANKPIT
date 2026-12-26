/* bigo_props.c -- see bigo_props.h. */
#include "bigo_props.h"
#include "bigo_ground.h"
#include "bigo_water.h"
#include "bigo_campus.h"

#include <math.h>
#include <string.h>

int bigo_prop_lamp_gap(void); int bigo_prop_poles(int); int bigo_prop_poles_street(void); int bigo_prop_hydrant_pct(void); int bigo_prop_bin_pct(int); int bigo_kind_street_trees(int, int); int bigo_prop_tree_gap(void);

static unsigned mix(unsigned s, int a, int b, unsigned k) {
    unsigned h = s ^ (unsigned)a * 73856093u ^ (unsigned)b * 19349663u ^ k * 83492791u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16);
}
/* side 0 is the block's -z edge, 1 +x, 2 +z, 3 -x; at: along it, from its low end; in: from the kerb */
static void on_side(const BigoCity *c, int bx, int bz, int side, float at, float in, float *x, float *z) {
    float r[4]; bigo_block_rect(c, bx, bz, 0, r);
    *x = side == 1 ? r[2] - in : side == 3 ? r[0] + in : r[0] + at;
    *z = side == 0 ? r[1] + in : side == 2 ? r[3] - in : r[1] + at;
}
static int tier_by(const BigoCity *c, int bx, int bz, int side) {      /* (0: nothing stands along it. The university sees to its own walks) */
    if (bigo_campus_mall(c, side & 1, side == 1 ? bx + 1 : bx, side == 2 ? bz + 1 : bz)) return 0;
    return bigo_street_tier(c, side & 1, side == 0 ? bz : side == 1 ? bx + 1 : side == 2 ? bz + 1 : bx); }
int bigo_city_props(const BigoCity *c, int bx, int bz, BigoProp *out, int max) {
    static const float faces[4] = { 180.0f, 90.0f, 0.0f, 270.0f };        /* out over the street */
    int n = 0, d = bigo_city_district_of(c, bx, bz), poles = bigo_prop_poles(d), per = bigo_prop_poles_street(), gap = bigo_prop_lamp_gap();
    float P = (float)c->pitch, r[4]; bigo_block_rect(c, bx, bz, 0, r);
    int shore = bigo_sea_block(c, bx); if (shore && bx > c->coast) return 0;
    #define PUT(K, X, Z, YAW) BigoProp *p = &out[n++]; memset(p, 0, sizeof *p); p->kind = (K); p->x = (X); p->z = (Z); bigo_street_bend_to(c, &p->x, &p->z); p->y = bigo_city_ground_y(c, p->x, p->z); p->yaw = (YAW); p->h = mix(c->seed, bx * 64 + n, bz, 0x9009u)
    for (int side = 0; side < 4; side++) {
        float x, z, B = side & 1 ? r[3] - r[1] : r[2] - r[0], from = side & 1 ? r[1] - (float)bz * P : r[0] - (float)bx * P;
        if (tier_by(c, bx, bz, side) == 0) continue;            /* nobody lights an alley */
        if (shore) {      /* the promenade: lamps, trees and a bin all along it, and nothing beyond */
            if (side == 3) for (int k = 0; k < 9 && n < max; k++) { float at = 12.0f + 23.0f * (float)k; x = r[0] + (k % 3 == 0 ? 2.6f : 5.0f); z = (float)bz * P + at; if (k % 3 == 0) { PUT(BIGO_PROP_LAMP, x, z, faces[3]); } else if (k == 5) { PUT(BIGO_PROP_BIN, x, z, faces[3]); } else { PUT(BIGO_PROP_TREE, x, z, 0.0f); } }
            if (side == 3) return n;
            continue;
        }
        if (poles && (side == 0 || side == 3)) {     /* the wires run down one side of each street, evenly, over the crossings too */
            for (int k = 0; k < per && n < max; k++) {
                float step = P / (float)per, at = step * ((float)k + 0.5f) - from;
                on_side(c, bx, bz, side, at, 3.0f, &x, &z);
                PUT(BIGO_PROP_POLE, x, z, side == 0 ? 90.0f : 0.0f);
                p->lamp = k % 2 == 0 ? (side == 0 ? -1 : 1) : 0;
                int nb = side == 0 ? bx + 1 : bx, mb = side == 0 ? bz : bz + 1, on = k + 1 < per;
                if (on || bigo_prop_poles(bigo_city_district_of(c, nb, mb))) {
                    p->wired = 1;
                    p->nx = x + (side == 0 ? step : 0.0f); p->nz = z + (side == 0 ? 0.0f : step); bigo_street_bend_to(c, &p->nx, &p->nz); p->ny = bigo_city_ground_y(c, p->nx, p->nz);
                }
            }
            continue;
        }
        for (float at = (float)gap * (side >= 2 ? 0.5f : 0.75f); at < B - 8.0f && n < max; at += (float)gap) {
            on_side(c, bx, bz, side, at, 2.6f, &x, &z);
            PUT(BIGO_PROP_LAMP, x, z, faces[side]);
        }
    }
    for (int k = 0; k < 4 && n < max; k++) if ((int)(mix(c->seed, bx, bz, 0x44Fu + (unsigned)k) % 100u) < bigo_prop_hydrant_pct() / 2) {
        float x, z; if (tier_by(c, bx, bz, k) == 0) continue;
        on_side(c, bx, bz, k, 11.0f, 2.4f, &x, &z);
        PUT(BIGO_PROP_HYDRANT, x, z, faces[k]);
    }
    for (int k = 0; k < 2 && n < max; k++) if ((int)(mix(c->seed, bx, bz, 0xB1Bu + (unsigned)k) % 100u) < bigo_prop_bin_pct(d)) {
        int side = (int)(mix(c->seed, bx, bz, 0xB2Bu + (unsigned)k) & 3u);
        float x, z; if (tier_by(c, bx, bz, side) == 0) continue;
        on_side(c, bx, bz, side, 20.0f + (float)(mix(c->seed, bx, bz, 0xB3Bu + (unsigned)k) % 140u), 4.6f, &x, &z);
        PUT(BIGO_PROP_BIN, x, z, faces[side]);
    }
    if (c->kind && d != BIGO_DISTRICT_INDUSTRIAL) for (int side = 0; side < 4; side++) {      /* trees along the kerb, between the lamps. No boxes: a car goes through them as it does through a lamp */
        int tier = tier_by(c, bx, bz, side), pct = tier ? bigo_kind_street_trees(c->kind, tier) : 0, tg = bigo_prop_tree_gap(); float B = side & 1 ? r[3] - r[1] : r[2] - r[0];
        if ((side & 1) && bigo_highway(c, side == 1 ? bx + 1 : bx)) continue;
        for (int k = 0; (float)(k * tg) + 17.0f < B - 14.0f && n < max; k++) {
            if ((int)(mix(c->seed, bx * 4 + side, bz, 0x73EEu + (unsigned)k) % 100u) >= pct) continue;
            float x, z; on_side(c, bx, bz, side, 17.0f + (float)(k * tg), 4.6f, &x, &z);
            PUT(BIGO_PROP_TREE, x, z, 0.0f);
        }
    }
    if (bigo_highway(c, bx) && !c->canal) for (int k = 0; k < 3 && n < max; k++) {        /* down on the highway: by its walls, left and right in turn */
        float a = 44.0f + 56.0f * (float)k, side = k & 1 ? 1.0f : -1.0f;
        if (bigo_highway_sunk(c, bx, bz, a) < 6.0f) continue;
        PUT(BIGO_PROP_LAMP, (float)bx * P + side * 11.2f, (float)bz * P + a, side > 0 ? 270.0f : 90.0f);
    }
    #undef PUT
    return n;
}
