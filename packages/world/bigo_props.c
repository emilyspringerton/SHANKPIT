/* bigo_props.c -- see bigo_props.h. */
#include "bigo_props.h"
#include "bigo_ground.h"

#include <math.h>
#include <string.h>

int bigo_prop_lamp_gap(void); int bigo_prop_poles(int); int bigo_prop_poles_street(void); int bigo_prop_hydrant_pct(void); int bigo_prop_bin_pct(int);

static unsigned mix(unsigned s, int a, int b, unsigned k) {
    unsigned h = s ^ (unsigned)a * 73856093u ^ (unsigned)b * 19349663u ^ k * 83492791u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16);
}
/* side 0 is the block's -z edge, 1 +x, 2 +z, 3 -x; at: along it, from its low end; in: from the kerb */
static void on_side(const BigoCity *c, int bx, int bz, int side, float at, float in, float *x, float *z) {
    float x0 = (float)(bx * c->pitch) + (float)c->street * 0.5f, z0 = (float)(bz * c->pitch) + (float)c->street * 0.5f, B = (float)c->block;
    *x = side == 1 ? x0 + B - in : side == 3 ? x0 + in : x0 + at;
    *z = side == 0 ? z0 + in : side == 2 ? z0 + B - in : z0 + at;
}
int bigo_city_props(const BigoCity *c, int bx, int bz, BigoProp *out, int max) {
    static const float faces[4] = { 180.0f, 90.0f, 0.0f, 270.0f };        /* out over the street */
    int n = 0, d = bigo_city_district_of(c, bx, bz), poles = bigo_prop_poles(d), per = bigo_prop_poles_street(), gap = bigo_prop_lamp_gap();
    float B = (float)c->block, P = (float)c->pitch, S = (float)c->street;
    #define PUT(K, X, Z, YAW) BigoProp *p = &out[n++]; memset(p, 0, sizeof *p); p->kind = (K); p->x = (X); p->z = (Z); bigo_street_bend_to(c, &p->x, &p->z); p->y = bigo_city_ground_y(c, p->x, p->z); p->yaw = (YAW); p->h = mix(c->seed, bx * 64 + n, bz, 0x9009u)
    for (int side = 0; side < 4; side++) {
        float x, z;
        if (poles && (side == 0 || side == 3)) {     /* the wires run down one side of each street, evenly, over the crossings too */
            for (int k = 0; k < per && n < max; k++) {
                float step = P / (float)per, at = step * ((float)k + 0.5f) - S * 0.5f;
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
        float x, z; on_side(c, bx, bz, k, 11.0f, 2.4f, &x, &z);
        PUT(BIGO_PROP_HYDRANT, x, z, faces[k]);
    }
    for (int k = 0; k < 2 && n < max; k++) if ((int)(mix(c->seed, bx, bz, 0xB1Bu + (unsigned)k) % 100u) < bigo_prop_bin_pct(d)) {
        int side = (int)(mix(c->seed, bx, bz, 0xB2Bu + (unsigned)k) & 3u);
        float x, z; on_side(c, bx, bz, side, 20.0f + (float)(mix(c->seed, bx, bz, 0xB3Bu + (unsigned)k) % 140u), 4.6f, &x, &z);
        PUT(BIGO_PROP_BIN, x, z, faces[side]);
    }
    if (bigo_highway(c, bx)) for (int k = 0; k < 3 && n < max; k++) {        /* down on the highway: by its walls, left and right in turn */
        float a = 44.0f + 56.0f * (float)k, side = k & 1 ? 1.0f : -1.0f;
        if (bigo_highway_sunk(c, bx, bz, a) < 6.0f) continue;
        PUT(BIGO_PROP_LAMP, (float)bx * P + side * 11.2f, (float)bz * P + a, side > 0 ? 270.0f : 90.0f);
    }
    #undef PUT
    return n;
}
