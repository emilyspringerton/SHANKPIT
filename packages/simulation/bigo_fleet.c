/* bigo_fleet.c -- see bigo_fleet.h. */
#include "bigo_run.h"
#include "bigo_fleet.h"
#include "witness_ai.h"
#include "../world/bigo_city_emit.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_isles.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int fleet_size(int, int); char *fleet_name(int); int fleet_hull(int); char *fleet_outline(int); char *fleet_parts(int); int fleet_gate(int, int); int fleet_rail_dm(int); int fleet_stack(int, int); int fleet_stack_dm(int); int fleet_seat(int, int); int fleet_door(int, int);
int fleet_road_u(void); int fleet_road_aside_u(void); int fleet_road_blocks(void); int fleet_road_kind(int, int); int fleet_lane_u(void); int fleet_lane_bow_u(void); int fleet_lane_bow_past_u(void); int fleet_lane_bend_u(void); int fleet_road_park_u(void); int fleet_road_park_in_u(void); int fleet_lane_gap_u(void); int fleet_lane_ships(void); int fleet_lane_kind(int); int fleet_near_u(void); int fleet_ship_names(void);
int fleet_wind_from(int); int fleet_wind_swing_deg(void); int fleet_theft_stars(void); int fleet_blasts(int); int fleet_blast_gap_ms(int); int fleet_blast_u(int); int fleet_blast_damage(int); int fleet_sink_ms(int);
int fleet_slick_u(int); int fleet_slick_ms(void); int fleet_slick_damage(void); int fleet_slick_gap_ms(void);

#define RAD 0.0174533f
#define RIDE 2.0f                        /* a BuggyState's y is this far over what it stands on */
#define BODY 0.97f                       /* how wide a body is, half */
#define TALL HUMANOID_TALL
#define STEP 1.05f                       /* what you walk up without thinking */

static float dm(int v) { return (float)v * 0.1f; }
static float cu(int v) { return (float)v * 0.01f; }
static float wrap(float a) { a = fmodf(a, 360.0f); return a > 180.0f ? a - 360.0f : a <= -180.0f ? a + 360.0f : a; }

/* ---- what each is ------------------------------------------------------------------------------------------------------------------------- */
const FleetKind *bigo_fleet_kind(int boat) {
    static FleetKind all[BIGO_BOATS]; if (boat <= 0 || boat >= BIGO_BOATS) boat = BIGO_BOAT_SKIFF;
    FleetKind *k = &all[boat]; if (k->kind) return k;
    k->hl = cu(fleet_size(boat, 0)); k->hw = cu(fleet_size(boat, 1)); k->deep = cu(fleet_size(boat, 2)); k->deck = cu(fleet_size(boat, 3)); k->top = cu(fleet_size(boat, 4)); k->weight = (float)fleet_size(boat, 5); k->decked = fleet_size(boat, 6); k->big = k->hl > 100.0f;
    for (char *q = fleet_outline(boat); *q && k->knots < 16; k->knots++) { k->kz[k->knots] = (float)strtol(q, &q, 10) * 0.001f * k->hl; k->kw[k->knots] = (float)strtol(q, &q, 10) * 0.001f * k->hw; while (*q == ' ') q++; }
    for (char *q = fleet_parts(boat); *q; ) {
        while (*q == ' ') q++; if (!*q) break;
        char c = *q++; float v[6]; for (int i = 0; i < 6; i++) v[i] = dm((int)strtol(q, &q, 10)); while (*q == ' ') q++;
        int both = c >= 'A' && c <= 'Z'; if (both) c = (char)(c + 32);
        for (int m = 0; m <= both && k->parts < FLEET_PARTS; m++) {
            FleetPart *p = &k->part[k->parts++]; p->what = c; p->x0 = v[0]; p->x1 = v[1];
            if (c == 'z' || c == 'x') { p->z0 = v[2]; p->z1 = v[3]; p->y0 = v[4]; p->y1 = v[5]; } else { p->y0 = v[2]; p->y1 = v[3]; p->z0 = v[4]; p->z1 = v[5]; }
            if (m) { float t = p->x0; p->x0 = -p->x1; p->x1 = -t; }
        }
    }
    if (boat == BIGO_BOAT_BOXSHIP) for (int bay = 0; bay < 8; bay++) for (int row = 0; row < 5; row++) {
        int n = fleet_stack(bay, row); if (!n || k->parts >= FLEET_PARTS) continue;
        FleetPart *p = &k->part[k->parts++]; float w = dm(fleet_stack_dm(3)); p->what = 'b'; p->x0 = ((float)row - 2.5f) * w; p->x1 = p->x0 + w; p->y0 = k->deck; p->y1 = k->deck + (float)n * dm(fleet_stack_dm(4)); p->z0 = dm(fleet_stack_dm(0) + bay * fleet_stack_dm(2)); p->z1 = p->z0 + dm(fleet_stack_dm(1));
    }
    k->gate0 = dm(fleet_gate(boat, 0)); k->gate1 = dm(fleet_gate(boat, 1)); k->rail = dm(fleet_rail_dm(boat));
    for (int i = 0; i < 3; i++) { k->seat[i] = dm(fleet_seat(boat, i)); k->door[i] = dm(fleet_door(boat, i)); }
    k->kind = boat; return k;
}
int bigo_fleet_hull(int boat) { return fleet_hull(boat); }
float bigo_fleet_beam(const FleetKind *k, float z) {
    if (z < -k->hl || z > k->hl) return 0.0f;
    for (int i = 1; i < k->knots; i++) if (z <= k->kz[i]) { float t = (z - k->kz[i - 1]) / (k->kz[i] - k->kz[i - 1] + 1e-6f); return k->kw[i - 1] + (k->kw[i] - k->kw[i - 1]) * t; }
    return k->kw[k->knots - 1];
}
void bigo_fleet_at(const BuggyState *b, FleetAt *o) {
    float a = -b->yaw * RAD; o->x = b->x; o->y = b->y - RIDE; o->z = b->z; o->fx = sinf(a); o->fz = -cosf(a); o->rx = cosf(a); o->rz = sinf(a); o->pitch = sinf(b->pitch * RAD); o->roll = -sinf(b->roll * RAD);
}
static float tilt(const FleetAt *f, float lx, float lz) { return lz * f->pitch + lx * f->roll; }
void bigo_fleet_spot(const FleetAt *f, float lx, float ly, float lz, float out[3]) { out[0] = f->x + f->rx * lx + f->fx * lz; out[2] = f->z + f->rz * lx + f->fz * lz; out[1] = f->y + ly + tilt(f, lx, lz); }
void bigo_fleet_local(const FleetAt *f, float x, float y, float z, float out[3]) { float dx = x - f->x, dz = z - f->z; out[0] = dx * f->rx + dz * f->rz; out[2] = dx * f->fx + dz * f->fz; out[1] = y - f->y - tilt(f, out[0], out[2]); }
float bigo_fleet_off(const FleetKind *k, const FleetAt *f, float x, float z, float n[2]) {
    float dx = x - f->x, dz = z - f->z, u = dx * f->rx + dz * f->rz, v = dx * f->fx + dz * f->fz, s = u < 0 ? -1.0f : 1.0f, au = fabsf(u), zz = v < -k->hl ? -k->hl : v > k->hl ? k->hl : v, w = bigo_fleet_beam(k, zz), nu, nv, d;
    if (v < -k->hl || v > k->hl) {      /* off one of its ends */
        float eu = au > w ? au - w : 0.0f, ev = v - zz; d = sqrtf(eu * eu + ev * ev); nu = d > 1e-4f ? eu / d * s : 0.0f; nv = d > 1e-4f ? ev / d : (v < 0 ? -1.0f : 1.0f);
    } else {
        float e = k->hl * 0.02f + 0.1f, slope = (bigo_fleet_beam(k, zz + e > k->hl ? k->hl : zz + e) - bigo_fleet_beam(k, zz - e < -k->hl ? -k->hl : zz - e)) / (2.0f * e), l = 1.0f / sqrtf(1.0f + slope * slope);
        nu = s * l; nv = -slope * l; d = (au - w) * l;
        float aft = -(v + k->hl); if (d < 0 && aft > d) { d = aft; nu = 0; nv = -1.0f; }      /* (its transom is nearer) */
    }
    if (n) { n[0] = f->rx * nu + f->fx * nv; n[1] = f->rz * nu + f->fz * nv; }
    return d;
}

/* ---- the roads ------------------------------------------------------------------------------------------------------------------------------ */
#define ROAD 0xC0000000u
#define LANE 0xD0000000u
int bigo_ship_key(unsigned key) { return (key & 0xF0000000u) == ROAD ? 1 : (key & 0xF0000000u) == LANE ? 2 : 0; }
int bigo_ship_name(unsigned key) { key ^= key >> 15; key *= 2654435761u; key ^= key >> 13; key *= 0x85ebca6bu; key ^= key >> 16; return (int)((key >> 13) % (unsigned)fleet_ship_names()); }
int bigo_boat_paint(int kind, unsigned h) { (void)kind; return (int)((h >> 9) & 7u); }
/* how far out from the promenade they pass at z: round the skate park, if there is one. slope: how much that changes a unit */
static float lane_at(const BigoCity *c, float z, float *slope) {
    const BigoIsle *q = c->park ? bigo_isle(c, -1, 0) : NULL; *slope = 0; if (!q) return (float)fleet_lane_u();
    const float bend = (float)fleet_lane_bend_u(), dz = z - q->z, t = 1.0f - (fabsf(dz) - bigo_isle_rim(q, 0, 1) - (float)fleet_lane_bow_past_u()) / bend, bow = (float)fleet_lane_bow_u();
    if (t <= 0) return (float)fleet_lane_u(); if (t >= 1.0f) return (float)fleet_lane_u() - bow;
    *slope = bow * 6.0f * t * (1.0f - t) / bend * (dz > 0 ? 1.0f : -1.0f); return (float)fleet_lane_u() - bow * t * t * (3.0f - 2.0f * t);
}
int bigo_ships(const BigoCity *c, double sec, float z, float reach, BigoShip *out, int max) {
    int n = 0; if (c->coast <= 0) return 0;
    float P = (float)c->pitch, X = (float)c->coast * P, span = P * (float)fleet_road_blocks();
    for (int k = (int)floorf((z - reach) / span); k <= (int)floorf((z + reach) / span) + 1 && n < max; k++) {      /* at anchor, off a pier */
        BigoPier p; int bz = k * fleet_road_blocks(); if (k == 1 && c->park) continue; if (!bigo_pier(c, bz, &p) && !bigo_pier(c, bz + 1, &p)) continue;
        unsigned h = city_hash(c->seed, k, 77, 0xF1EE7u); float at = p.z + (float)(k == 0 && c->park ? fleet_road_park_u() : fleet_road_aside_u()); if (fabsf(at - z) > reach) continue;      /* (not across the way out from the pier) */
        int kind = fleet_road_kind((int)(h % 100u), k == 0); if (!kind) continue;
        BigoShip *q = &out[n++]; q->key = ROAD | ((unsigned)k & 0xFFFFu); q->h = h; q->kind = kind; q->sails = 0; q->x = X + (float)(fleet_road_u() - (k == 0 && c->park ? fleet_road_park_in_u() : 0)); q->z = at; q->yaw = k == 0 || (h & 0x4000u) ? 0.0f : 180.0f; q->name = bigo_ship_name(q->key ^ c->seed); q->paint = bigo_boat_paint(kind, h);
    }
    double gap = (double)fleet_lane_gap_u(); int ships = fleet_lane_ships(), dir = city_hash(c->seed, 5, 78, 0xF1EE8u) & 1u ? 1 : -1; double run = gap * (double)ships / 3600.0 * sec * (double)dir + (double)(city_hash(c->seed, 6, 78, 0xF1EE8u) % 1300u);
    for (int i = (int)floor(((double)z - reach - run) / gap); i <= (int)ceil(((double)z + reach - run) / gap) && n < max; i++) {      /* and those that pass */
        float at = (float)((double)i * gap + run); if (fabsf(at - z) > reach) continue;
        int id = i % ships; if (id < 0) id += ships;
        unsigned h = city_hash(c->seed, id, 79, 0xF1EE9u); BigoShip *q = &out[n++]; q->key = LANE | (unsigned)id; q->h = h; q->kind = fleet_lane_kind((int)(h % 100u)); q->sails = 1; float slope; q->x = X + lane_at(c, at, &slope); q->z = at; q->yaw = (dir > 0 ? 180.0f : 0.0f) + atanf(slope) * 57.29578f; if (q->yaw < 0) q->yaw += 360.0f; q->name = bigo_ship_name(q->key ^ c->seed); q->paint = bigo_boat_paint(q->kind, h);
    }
    return n;
}
int bigo_fleet_gone(const BigoFleet *f, unsigned key) { for (int i = 0; i < FLEET_GONE; i++) if (f->gone[i] == key) return 1; return 0; }
static void gone(BigoFleet *f, unsigned key) { if (bigo_ship_key(key) && !bigo_fleet_gone(f, key)) f->gone[f->gone_n++ % FLEET_GONE] = key; }

/* ---- the wind -------------------------------------------------------------------------------------------------------------------------------- */
float bigo_wind(const BigoCity *c, double sec) {
    double t = sec / 3600.0 * 6.283185307; float base = (float)fleet_wind_from((int)(city_hash(c->seed, 9, 80, 0x3171Du) % 100u)), s = (float)fleet_wind_swing_deg();
    return wrap(base + s * (float)(0.7 * sin(t * 7.0) + 0.3 * sin(t * 31.0 + 1.0)));
}
float bigo_wind_off(float yaw, float wind) { return wrap(wind - yaw); }

/* ---- what one runs into ------------------------------------------------------------------------------------------------------------------------- */
static int berth(const BigoCity *c, float x, float z) {      /* a pier, a jetty */
    float P = (float)c->pitch; BigoPier p; if (c->coast <= 0) return 0;
    if (bigo_pier(c, (int)floorf(z / P), &p) && x > p.x0 - 1.0f && x < p.x1 + 0.6f && fabsf(z - p.z) < p.wide * 0.5f + 0.4f) return 1;
    if (!c->isles) return 0;
    int a, b; bigo_isle_cell(c, x, z, &a, &b);
    for (int e = 0; e < 2; e++) { const BigoIsle *q = bigo_isle(c, a + e, a + e < 0 ? 0 : b); if (q && x > q->jx0 - 0.6f && x < q->jx1 && fabsf(z - q->jz) < q->jwide * 0.5f + 0.4f) return 1; }
    return 0;
}
int bigo_fleet_shut(const BigoCity *c, const FleetKind *k, float x, float z, float yaw) {
    float a = -yaw * RAD, fx = sinf(a), fz = -cosf(a), rx = cosf(a), rz = sinf(a);
    if (!k->decked) {
        static const float at[7][2] = { { 1.7f, 4.4f }, { -1.7f, 4.4f }, { 0, 5.2f }, { 1.9f, 0 }, { -1.9f, 0 }, { 1.8f, -4.4f }, { -1.8f, -4.4f } }; float su = k->kind == BIGO_BOAT_SKIFF ? 1.0f : k->hw / 1.95f, sv = k->kind == BIGO_BOAT_SKIFF ? 1.0f : k->hl / 5.2f;
        for (int i = 0; i < 7; i++) { float u = at[i][0] * su, v = at[i][1] * sv, px = x + rx * u + fx * v, pz = z + rz * u + fz * v; if (bigo_water_shut(c, px, pz) || (sv > 1.5f && berth(c, px, pz))) return 1; }
        return 0;
    }
    int n = (int)ceilf(2.0f * k->hl / 11.0f);
    for (int i = 0; i <= n; i++) {
        float v = -k->hl + 2.0f * k->hl * (float)i / (float)n, w = bigo_fleet_beam(k, v);
        for (int s = -1; s <= 1; s += 2) { float px = x + rx * w * (float)s + fx * v, pz = z + rz * w * (float)s + fz * v; if (bigo_city_ground_y(c, px, pz) > -k->deep * 0.92f || berth(c, px, pz)) return 1; }
    }
    return 0;
}

/* ---- decks ----------------------------------------------------------------------------------------------------------------------------------------- */
static const BigoRun *g_run; static ServerState *g_s;
void bigo_fleet_begin(BigoRun *r, ServerState *s) { g_run = r; g_s = s; }
static float slope(const FleetPart *q, float x, float z) { float t = q->what == 'z' ? (z - q->z0) / (q->z1 - q->z0) : (x - q->x0) / (q->x1 - q->x0); t = t < 0 ? 0 : t > 1 ? 1 : t; return q->y0 + (q->y1 - q->y0) * t; }

/* one body and one vessel. v: its speed, in the vessel's directions. Returns 1: it stands on it */
static int meet(const FleetKind *k, float p[3], float v[3], float was_y, int hero) {
    int on = 0; float w = bigo_fleet_beam(k, p[2]), deck = k->deck + (!k->big && p[2] > k->gate0 && p[2] < k->gate1 && fabsf(p[0]) > w - 1.6f ? 0.5f : 0.0f);      /* (a step in the gap of the rail: a pier is never higher than that) */
    /* the slopes first: a foot that is on one is over the side of whatever it leans on */
    for (int i = 0; i < k->parts; i++) {
        const FleetPart *q = &k->part[i]; if (q->what != 'z' && q->what != 'x') continue;
        if (p[0] < q->x0 - 0.3f || p[0] > q->x1 + 0.3f || p[2] < q->z0 - 0.3f || p[2] > q->z1 + 0.3f) continue;
        float s = slope(q, p[0], p[2]); if (p[1] > s + (v[1] <= 0.0f ? 0.55f : 0.0f) || p[1] < s - 1.9f) continue;
        if (v[1] < 0.0f || p[1] < s) { p[1] = s; if (v[1] < 0.0f) v[1] = 0.0f; on = 1; }
    }
    /* the hull: from outside its side, from above its deck, on it its rail */
    if (p[2] > -k->hl - BODY && p[2] < k->hl + BODY && !on) {
        int inside = fabsf(p[0]) < w && p[2] > -k->hl && p[2] < k->hl;
        if (inside && (p[1] >= deck || was_y >= deck - 0.5f || deck - p[1] < STEP)) {
            if (p[1] < deck) { p[1] = deck; if (v[1] < 0.0f) v[1] = 0.0f; on = 1; }
        } else if (k->deck - p[1] > 0.6f && was_y < k->deck - 0.5f && p[1] + TALL > -k->deep) {      /* against its side, or in under it */
            FleetAt f = { 0, 0, 0, 0, 1, 1, 0, 0, 0 }; float n[2], d = bigo_fleet_off(k, &f, p[0], p[2], n) - BODY;
            if (d < 0.0f) { p[0] -= n[0] * d; p[2] -= n[1] * d; float in = v[0] * n[0] + v[2] * n[1]; if (in < 0) { v[0] -= n[0] * in; v[2] -= n[1] * in; } }
        }
        w = bigo_fleet_beam(k, p[2]);
        if (p[1] >= k->deck - 0.6f && p[1] < k->deck + k->rail && !(p[2] > k->gate0 && p[2] < k->gate1)) {
            float in = w - BODY * 0.8f, s = p[0] < 0 ? -1.0f : 1.0f, a = fabsf(p[0]);
            if (a > in && a < w + BODY && p[2] > -k->hl && p[2] < k->hl) { p[0] = (a < w ? in : w + BODY) * s; if (v[0] * s * (a < w ? 1.0f : -1.0f) > 0) v[0] = 0; }
            if (a < w && p[2] < -k->hl + BODY * 0.8f && p[2] > -k->hl - 0.2f) { p[2] = -k->hl + BODY * 0.8f; if (v[2] < 0) v[2] = 0; }
        }
    }
    /* what stands on it */
    for (int i = 0; i < k->parts; i++) {
        const FleetPart *q = &k->part[i]; if (q->what != 'b' && q->what != 'h') continue;
        float x0 = q->x0, x1 = q->x1; if (q->what == 'h') { x1 = bigo_fleet_beam(k, p[2]); x0 = -x1; if (x1 <= 0.0f) continue; }
        if (p[1] >= q->y1 || p[1] + TALL <= q->y0 || p[0] <= x0 - BODY || p[0] >= x1 + BODY || p[2] <= q->z0 - BODY || p[2] >= q->z1 + BODY) continue;
        int over = p[0] > x0 - 0.35f && p[0] < x1 + 0.35f && p[2] > q->z0 - 0.35f && p[2] < q->z1 + 0.35f;
        if ((over && was_y >= q->y1 - 0.45f) || (over && q->y1 - p[1] < STEP && v[1] <= 0.001f)) { p[1] = q->y1; if (v[1] < 0.0f) v[1] = 0.0f; on = 1; continue; }
        if (q->y1 - p[1] < STEP && p[1] > q->y0 - 0.5f) continue;      /* (a step up: not yet on it, but nothing to run into) */
        if (v[1] > 0.0f && p[1] + TALL - q->y0 < 1.6f && p[1] < q->y0) { p[1] = q->y0 - TALL; v[1] = 0.0f; continue; }      /* its head */
        float l = p[0] - (x0 - BODY), r = x1 + BODY - p[0], a = p[2] - (q->z0 - BODY), b = q->z1 + BODY - p[2]; if (q->what == 'h') l = r = 1e9f;
        float m = l < r ? l : r, e = a < b ? a : b;
        if (m < e) { if (l < r) { p[0] = x0 - BODY; if (v[0] > 0) v[0] = 0; } else { p[0] = x1 + BODY; if (v[0] < 0) v[0] = 0; } }
        else { if (a < b) { p[2] = q->z0 - BODY; if (v[2] > 0) v[2] = 0; } else { p[2] = q->z1 + BODY; if (v[2] < 0) v[2] = 0; } }
    }
    (void)hero; return on;
}
static int there(const BuggyState *b) { return b->active && bigo_boat_decked(b->boat); }
void bigo_fleet_push(PlayerState *p, float was_y) {
    if (!g_run || !g_s || p->body_scale < 0.0f || p->id < 0 || p->id >= MAX_CLIENTS) return;
    BigoFleet *q = &((BigoRun *)g_run)->sea.fleet; FleetRide *a = &q->ride[p->id];
    if (a->slot) {      /* where the deck went, with you on it */
        const BuggyState *b = &g_s->buggies[a->slot - 1];
        if (!there(b) || g_run->cars.home[a->slot - 1] != a->home || hypotf(b->x - a->x, b->z - a->z) > 12.0f) a->slot = 0;
        else {
            float t = -(b->yaw - a->yaw) * RAD, c = cosf(t), s = sinf(t), dx = p->x - a->x, dz = p->z - a->z; p->x = b->x + dx * c - dz * s; p->z = b->z + dx * s + dz * c;
        }
    }
    int stands = 0;
    for (int i = 0; i < MAX_BUGGIES; i++) {
        const BuggyState *b = &g_s->buggies[i]; if (!there(b)) continue;
        const FleetKind *k = bigo_fleet_kind(b->boat); float dx = p->x - b->x, dz = p->z - b->z, far_ = k->hl + 9.0f; if (dx * dx + dz * dz > far_ * far_) continue;
        FleetAt f; bigo_fleet_at(b, &f); float l[3], v[3] = { p->vx * f.rx + p->vz * f.rz, p->vy, p->vx * f.fx + p->vz * f.fz }, o[3], lift; bigo_fleet_local(&f, p->x, p->y, p->z, l); lift = was_y - p->y;
        if (l[1] > k->top + 12.0f || l[1] < -k->deep - TALL) continue;
        o[0] = l[0]; o[1] = l[1]; o[2] = l[2]; float ov[3] = { v[0], v[1], v[2] };
        int on = meet(k, l, v, l[1] + (lift > 0 ? lift : 0), p->id == 0);
        if (o[0] != l[0] || o[1] != l[1] || o[2] != l[2]) { float w[3]; bigo_fleet_spot(&f, l[0], l[1], l[2], w); p->x = w[0]; p->y = w[1]; p->z = w[2]; }
        if (ov[0] != v[0] || ov[2] != v[2]) { p->vx = f.rx * v[0] + f.fx * v[2]; p->vz = f.rz * v[0] + f.fz * v[2]; } p->vy = v[1];
        float w = bigo_fleet_beam(k, l[2]);
        if (on) { p->on_ground = 1; stands = i + 1; a->air = 0; }
        else if (a->slot == i + 1 && l[1] > k->deck - 1.0f && fabsf(l[0]) < w + 1.5f && ++a->air < 220) stands = i + 1;      /* a jump: it goes on under you, and you with it */
        else if (a->slot == i + 1 && l[1] > 0.4f && l[1] < k->deck && ++a->air < 90) stands = i + 1;                                /* on the gangway, or falling off it */
    }
    a->slot = stands; if (stands) { const BuggyState *b = &g_s->buggies[stands - 1]; a->x = b->x; a->z = b->z; a->yaw = b->yaw; a->home = g_run->cars.home[stands - 1]; } else a->air = 0;
}
int bigo_fleet_deck_of(const BigoRun *r, int slot) { return slot >= 0 && slot < MAX_CLIENTS ? r->sea.fleet.ride[slot].slot - 1 : -1; }

/* a line and one box, in the vessel's directions */
static int box_ray(const float o[3], const float d[3], const float lo[3], const float hi[3], float *t, int *ax, int *side) {
    float t0 = 0.0f, t1 = *t; int a = -1, s = 0;
    for (int i = 0; i < 3; i++) {
        if (fabsf(d[i]) < 1e-6f) { if (o[i] < lo[i] || o[i] > hi[i]) return 0; continue; }
        float u = (lo[i] - o[i]) / d[i], v = (hi[i] - o[i]) / d[i]; int e = -1; if (u > v) { float w = u; u = v; v = w; e = 1; }
        if (u > t0) { t0 = u; a = i; s = e; } if (v < t1) t1 = v; if (t0 > t1) return 0;
    }
    if (a < 0 || t0 >= *t) return 0;
    *t = t0; *ax = a; *side = s; return 1;
}
static int ray(const BuggyState *b, const float o[3], const float d[3], float *t, float n[3]) {
    const FleetKind *k = bigo_fleet_kind(b->boat); FleetAt f; bigo_fleet_at(b, &f); float mx = f.x - o[0], mz = f.z - o[2], dd = d[0] * d[0] + d[2] * d[2], u = dd > 1e-6f ? (mx * d[0] + mz * d[2]) / dd : 0; u = u < 0 ? 0 : u > *t ? *t : u;
    if ((mx - d[0] * u) * (mx - d[0] * u) + (mz - d[2] * u) * (mz - d[2] * u) > (k->hl + 6.0f) * (k->hl + 6.0f)) return 0;
    float p[3], v[3]; bigo_fleet_local(&f, o[0], o[1], o[2], p); v[0] = d[0] * f.rx + d[2] * f.rz; v[2] = d[0] * f.fx + d[2] * f.fz; v[1] = d[1] - (v[2] * f.pitch + v[0] * f.roll); int hit = 0, ax = 0, side = 0;
    for (int i = 1; i < k->knots; i++) {      /* its hull: a box between every two knots of the outline */
        float w = (k->kw[i - 1] + k->kw[i]) * 0.5f; const float lo[3] = { -w, -k->deep, k->kz[i - 1] }, hi[3] = { w, k->deck, k->kz[i] }; hit |= box_ray(p, v, lo, hi, t, &ax, &side);
    }
    for (int i = 0; i < k->parts; i++) {
        const FleetPart *q = &k->part[i]; if (q->what != 'b' && q->what != 'h') continue; float w = q->what == 'h' ? bigo_fleet_beam(k, (q->z0 + (q->z1 < k->hl ? q->z1 : k->hl)) * 0.5f) : 0;
        const float lo[3] = { w > 0 ? -w : q->x0, q->y0, q->z0 }, hi[3] = { w > 0 ? w : q->x1, q->y1, q->z1 }; hit |= box_ray(p, v, lo, hi, t, &ax, &side);
    }
    if (hit && n) { n[0] = n[1] = n[2] = 0; if (ax == 1) n[1] = (float)side; else { float r = ax == 0 ? (float)side : 0, a = ax == 2 ? (float)side : 0; n[0] = f.rx * r + f.fx * a; n[2] = f.rz * r + f.fz * a; } }
    return hit;
}
int bigo_fleet_ray(const BuggyState *b, const float o[3], const float d[3], float *t) { return ray(b, o, d, t, NULL); }
int bigo_fleet_solid_ray(const float o[3], const float d[3], float *t, float n[3]) {
    int hit = 0; if (!g_run || !g_s) return 0;
    for (int i = 0; i < MAX_BUGGIES; i++) if (there(&g_s->buggies[i])) hit |= ray(&g_s->buggies[i], o, d, t, n);
    return hit;
}
int bigo_fleet_view_ray(const float o[3], const float d[3], float *t) {
    int hit = 0; if (!g_run || !g_s) return 0; const int own = bigo_cars_driven(g_s);
    for (int i = 0; i < MAX_BUGGIES; i++) if (i != own && there(&g_s->buggies[i])) hit |= ray(&g_s->buggies[i], o, d, t, NULL);
    return hit;
}

/* ---- in and out of it --------------------------------------------------------------------------------------------------------------------------------- */
void bigo_fleet_door(const BuggyState *b, float o[3]) {
    o[0] = b->x; o[1] = b->y; o[2] = b->z; if (!bigo_boat_decked(b->boat)) return;
    const FleetKind *k = bigo_fleet_kind(b->boat); FleetAt f; bigo_fleet_at(b, &f); bigo_fleet_spot(&f, k->door[0], k->door[1], k->door[2], o);
}
void bigo_fleet_seat(const BuggyState *b, float o[3]) {
    const FleetKind *k = bigo_fleet_kind(b->boat); FleetAt f; bigo_fleet_at(b, &f); bigo_fleet_spot(&f, k->seat[0], k->seat[1] + (b->boat <= BIGO_BOAT_SKIFF ? 0.78f : 0), k->seat[2], o);
}
int bigo_fleet_step_out(PlayerState *p, const BuggyState *b) {
    if (!b->boat || !g_run || !g_s || p->id != 0) return 0;
    const BigoCity *c = NULL; bigo_sea_city(&c); float at[3];
    if (bigo_boat_decked(b->boat)) { bigo_fleet_door(b, at); p->x = at[0]; p->y = at[1] + 0.05f; p->z = at[2]; p->vx = p->vy = p->vz = 0; FleetRide *a = &((BigoRun *)g_run)->sea.fleet.ride[0]; a->slot = b->id + 1; a->home = g_run->cars.home[b->id]; a->x = b->x; a->z = b->z; a->yaw = b->yaw; a->air = 0; return 1; }
    /* a small one, alongside something: on to it */
    if (c && c->coast > 0) {
        BigoPier q; float P = (float)c->pitch;
        if (bigo_pier(c, (int)floorf(b->z / P), &q) && b->x > q.x0 && b->x < q.x1 + 5.0f && fabsf(b->z - q.z) < q.wide * 0.5f + 8.5f) { p->x = b->x < q.x1 - 1.5f ? b->x : q.x1 - 1.5f; p->z = q.z + (b->z > q.z ? 1.0f : -1.0f) * (q.wide * 0.5f - 1.6f); p->y = q.y + 0.05f; p->vx = p->vy = p->vz = 0; return 1; }
        int a, e; bigo_isle_cell(c, b->x, b->z, &a, &e);
        for (int i = 0; c->isles && i < 2; i++) { const BigoIsle *j = bigo_isle(c, a + i, a + i < 0 ? 0 : e); if (j && b->x > j->jx0 - 5.0f && b->x < j->jx1 && fabsf(b->z - j->jz) < j->jwide * 0.5f + 8.5f) { p->x = b->x > j->jx0 + 1.5f ? b->x : j->jx0 + 1.5f; p->z = j->jz + (b->z > j->jz ? 1.0f : -1.0f) * (j->jwide * 0.5f - 1.6f); p->y = j->jy + 0.05f; p->vx = p->vy = p->vz = 0; return 1; } }
    }
    for (int i = 0; i < MAX_BUGGIES; i++) {
        const BuggyState *o = &g_s->buggies[i]; if (!there(o) || o == b) continue;
        const FleetKind *k = bigo_fleet_kind(o->boat); FleetAt f; bigo_fleet_at(o, &f); float l[3]; bigo_fleet_local(&f, b->x, b->y, b->z, l); float s = l[0] < 0 ? -1.0f : 1.0f, t[3];
        if (k->big) {      /* only by its gangway */
            const FleetPart *g = NULL; for (int j = 0; j < k->parts; j++) if (k->part[j].what == 'b' && k->part[j].y1 < 4.0f && k->part[j].x0 * s > 0) g = &k->part[j];
            if (!g || l[2] < g->z0 - 14.0f || l[2] > g->z1 + 14.0f || fabsf(l[0]) > k->hw + 17.0f) continue;
            t[0] = (g->x0 + g->x1) * 0.5f; t[1] = g->y1; t[2] = (g->z0 + g->z1) * 0.5f;
        } else {
            if (fabsf(l[2]) > k->hl * 0.85f || fabsf(l[0]) > k->hw + 8.0f) continue;
            t[2] = l[2]; t[0] = s * (bigo_fleet_beam(k, l[2]) - 1.7f); t[1] = k->deck;
        }
        float w[3]; bigo_fleet_spot(&f, t[0], t[1] + 0.05f, t[2], w); p->x = w[0]; p->y = w[1]; p->z = w[2]; p->vx = p->vy = p->vz = 0;
        FleetRide *a = &((BigoRun *)g_run)->sea.fleet.ride[0]; a->slot = i + 1; a->home = g_run->cars.home[i]; a->x = o->x; a->z = o->z; a->yaw = o->yaw; a->air = 0; return 1;
    }
    return 0;
}

/* ---- one that keeps to its lane ---------------------------------------------------------------------------------------------------------------------------- */
void bigo_fleet_sail(BigoRun *r, const BigoCity *c, BuggyState *b) {
    BigoShip q[6]; int k = b->id; double sec = r->sea.sec; int n = bigo_ships(c, sec, b->z, 90.0f, q, 6); const FleetKind *K = bigo_fleet_kind(b->boat);
    for (int i = 0; i < n; i++) if (q[i].key == r->cars.home[k]) {
        float v = (float)(fleet_lane_gap_u() * fleet_lane_ships()) / 3600.0f * 0.016f; const float yw = q[i].yaw * 0.0174533f; b->vz = cosf(yw) < 0 ? v : -v; b->vx = b->vz * tanf(yw); b->x = q[i].x; b->z = q[i].z; b->yaw = q[i].yaw; b->rpm = 1800.0f; b->throttle = 1.0f; b->grounded = 1;
        float y = K->big ? 0.0f : bigo_wave_y(0, b->x, b->z, sec) * 0.55f, p = K->big ? 0.0f : (bigo_wave_y(0, b->x + K->hl * 0.6f * (float)0, b->z - K->hl * 0.6f, sec) - bigo_wave_y(0, b->x, b->z + K->hl * 0.6f, sec)) / (K->hl * 1.2f) * 57.3f * 0.6f * (q[i].yaw == 180.0f ? -1.0f : 1.0f);
        b->y = RIDE + y; b->pitch = p; b->roll = K->big ? 0.0f : bigo_wave_y(0, b->x + 4.0f, b->z, sec) * 1.6f; return;
    }
    r->sea.fleet.way[k] = 0;      /* (its clock has turned) */
}

/* ---- one vessel and another ------------------------------------------------------------------------------------------------------------------------------------ */
static int vessel_discs(const BuggyState *b, float (*out)[3]) {
    const FleetKind *k = bigo_fleet_kind(b->boat); FleetAt f; bigo_fleet_at(b, &f); int n = k->big ? 14 : k->decked ? 6 : 3;
    for (int i = 0; i < n; i++) { float v = (-0.92f + 1.84f * (float)i / (float)(n - 1)) * k->hl, R = bigo_fleet_beam(k, v); if (R > k->hl / (float)n * 1.6f) R = k->hl / (float)n * 1.6f; if (R < 0.5f) R = 0.5f; out[i][0] = f.x + f.fx * v; out[i][1] = f.z + f.fz * v; out[i][2] = R; }
    return n;
}
static void alongside(BigoRun *r, ServerState *s) {
    for (int i = 0; i < MAX_BUGGIES; i++) for (int j = i + 1; j < MAX_BUGGIES; j++) {
        BuggyState *a = &s->buggies[i], *b = &s->buggies[j]; if (!a->active || !b->active || !a->boat || !b->boat || (!bigo_boat_decked(a->boat) && !bigo_boat_decked(b->boat))) continue;
        const FleetKind *ka = bigo_fleet_kind(a->boat), *kb = bigo_fleet_kind(b->boat); if (ka->weight < kb->weight) { BuggyState *t = a; a = b; b = t; const FleetKind *u = ka; ka = kb; kb = u; }
        float dx = b->x - a->x, dz = b->z - a->z, far_ = ka->hl + kb->hl + 8.0f; if (dx * dx + dz * dz > far_ * far_) continue;
        FleetAt f; bigo_fleet_at(a, &f); float d[16][3], n[2], deep = 0, nx = 0, nz = 0, ax = 0, az = 0; int m = vessel_discs(b, d);
        for (int e = 0; e < m; e++) { float o = bigo_fleet_off(ka, &f, d[e][0], d[e][1], n) - d[e][2]; if (o < deep) { deep = o; nx = n[0]; nz = n[1]; ax = d[e][0]; az = d[e][1]; } }
        if (deep >= 0.0f) continue; deep = -deep;
        int fa = a->id, fb = b->id, held_a = r->sea.fleet.way[fa], held_b = r->sea.fleet.way[fb]; float ha = held_a ? 0.0f : kb->weight / (ka->weight + kb->weight); if (held_b && !held_a) { r->sea.fleet.way[fb] = 0; gone(&r->sea.fleet, r->cars.home[fb]); }
        a->x -= nx * deep * ha; a->z -= nz * deep * ha; b->x += nx * deep * (1.0f - ha); b->z += nz * deep * (1.0f - ha);
        float cl = (a->vx - b->vx) * nx + (a->vz - b->vz) * nz; if (cl <= 0.0f) continue;
        a->vx -= nx * cl * 1.15f * ha; a->vz -= nz * cl * 1.15f * ha; b->vx += nx * cl * 1.15f * (1.0f - ha); b->vz += nz * cl * 1.15f * (1.0f - ha);
        if (!kb->big && b->health > 0) { float t = ((ax - b->x) * nz - (az - b->z) * nx); b->yaw += (t > 0 ? -1.0f : 1.0f) * (cl > 0.6f ? 0.6f : cl) * 1.4f; }      /* it is shouldered round */
        if (cl > 0.5f) bigo_sea_splash(r, ax, az, 0.5f);
        if (a->occupant_player_id == 0) r->cars.yours[fb] = 1;
    }
}

/* ---- the end of one ----------------------------------------------------------------------------------------------------------------------------------------------- */
float bigo_fleet_slick(int boat, float sec) {
    float R = (float)fleet_slick_u(boat), all = (float)fleet_slick_ms() * 0.001f; if (R <= 0 || sec < 0.8f || sec > all) return 0;
    float t = sec / 17.0f, k = t < 1 ? t * (2.0f - t) : 1.0f; if (sec > all - 9.0f) k *= (all - sec) / 9.0f; return R * k;
}
static void wrecks(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoFleet *q = &r->sea.fleet; PlayerState *h = &s->players[0]; int burnt = 0;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k]; if (!b->active || !b->boat) { q->blown[k] = 0; continue; }
        const FleetKind *K = bigo_fleet_kind(b->boat); FleetAt f; bigo_fleet_at(b, &f);
        if (b->health > 0) {      /* a ship that is burning will not stop by itself */
            q->blown[k] = 0; if (K->big && b->health * 100 < bigo_fleet_hull(b->boat) * 22 && now >= q->next_leak_ms[k]) { q->next_leak_ms[k] = now + 500u; b->health -= bigo_fleet_hull(b->boat) / 90; if (b->health < 0) b->health = 0; }
            continue;
        }
        if (!r->cars.wreck_ms[k]) continue;
        if (!q->blown[k]) { q->blown[k] = 1; q->next_blow_ms[k] = now + (unsigned)fleet_blast_gap_ms(0); if (K->decked) gone(q, r->cars.home[k]); if (K->big) { q->sunk += r->cars.yours[k] != 0; bigo_run_toast(r, now, "SHE IS GOING DOWN"); } }
        else if (q->blown[k] < fleet_blasts(b->boat) && now >= q->next_blow_ms[k]) {
            int n = q->blown[k]++; float t = (float)n * 0.618034f, at[3]; t -= floorf(t); bigo_fleet_spot(&f, K->hw * (n & 1 ? 0.45f : -0.45f), K->deck + 2.0f, K->hl * (-0.62f + 1.4f * t), at); q->next_blow_ms[k] = now + (unsigned)fleet_blast_gap_ms(n);
            bigo_burst(r, s, at[0], at[1] < 1.0f ? 1.0f : at[1], at[2], (float)fleet_blast_u(b->boat), fleet_blast_damage(b->boat), r->cars.yours[k], k, -1, now); bigo_sea_splash(r, at[0], at[2], 1.4f);
        }
        float R = bigo_fleet_slick(b->boat, (float)(now - r->cars.wreck_ms[k]) * 0.001f);
        if (R > 0 && now >= q->next_burn_ms) {      /* the oil on the water: whoever is in it, or low over it */
            burnt = 1;
            for (int i = 0; i < MAX_CLIENTS; i++) {
                PlayerState *p = &s->players[i]; if (!p->active || p->state == STATE_DEAD || p->y > 2.4f || p->y < -3.4f - (i ? 90.0f : 0.0f)) continue;
                float dx = p->x - b->x, dz = p->z - b->z, on = fabsf(dx * f.fx + dz * f.fz) - K->hl * 0.8f, by = dx * f.rx + dz * f.rz; on = on > 0 ? on : 0; if (on * on + by * by > R * R || !bigo_water_at(c, p->x, p->z, NULL)) continue;
                if (i == 0) { if (now >= r->will_until_ms) witness_ai_hurt_hero(s, fleet_slick_damage(), dx, dz, now); } else if (r->cars.yours[k]) bigo_run_hit(r, s, i, fleet_slick_damage() * 3, now); else p->health -= fleet_slick_damage() * 3;
            }
        }
    }
    if (burnt) q->next_burn_ms = now + (unsigned)fleet_slick_gap_ms();
    (void)h;
}

/* ---- ships come and go ---------------------------------------------------------------------------------------------------------------------------------------------- */
static void lookout(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoFleet *q = &r->sea.fleet; const PlayerState *h = &s->players[0]; BigoShip w[12]; float near_ = (float)fleet_near_u();
    int n = h->x > (float)c->coast * (float)c->pitch - near_ ? bigo_ships(c, r->sea.sec, h->z, near_ + 170.0f, w, 12) : 0;
    for (int i = 0; i < n; i++) {
        int have = bigo_fleet_gone(q, w[i].key); for (int k = 0; k < MAX_BUGGIES && !have; k++) have = s->buggies[k].active && s->buggies[k].boat && r->cars.home[k] == w[i].key; if (have) continue;
        const FleetKind *K = bigo_fleet_kind(w[i].kind); float dz = fabsf(h->z - w[i].z) - K->hl, dx = h->x - w[i].x; dz = dz > 0 ? dz : 0; if (dx * dx + dz * dz > near_ * near_) continue;
        int slot = bigo_cars_put(r, s, w[i].key, 0, 2 + w[i].paint, w[i].x, 0.0f, w[i].z, w[i].yaw); if (slot < 0) return;
        BuggyState *b = &s->buggies[slot]; b->rally = 0; b->susp = 0; b->boat = w[i].kind; b->health = bigo_fleet_hull(b->boat); b->y = RIDE; r->sea.afloat[slot] = 0; q->way[slot] = (unsigned char)w[i].sails; q->mine[slot] = 0; q->came++; if (w[i].sails) bigo_fleet_sail(r, c, b);
    }
    for (int k = 0; k < MAX_BUGGIES; k++) {      /* and out of sight again: back to being a picture on the horizon, if it is where the clock has it */
        BuggyState *b = &s->buggies[k]; if (!b->active || !bigo_boat_decked(b->boat) || b->occupant_player_id >= 0 || q->ride[0].slot == k + 1) continue;
        const FleetKind *K = bigo_fleet_kind(b->boat); float d = hypotf(b->x - h->x, b->z - h->z) - K->hl; int away = q->mine[k] || b->health <= 0;
        if (d < (away ? 620.0f : near_ + 60.0f)) continue; if (away) gone(q, r->cars.home[k]); b->active = 0; r->cars.mine[k] = 0; q->way[k] = 0;
    }
}
void bigo_fleet_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoFleet *q = &r->sea.fleet; bigo_fleet_begin(r, s); if (!q->next_look_ms && c->coast > 0) q->next_look_ms = 1;
    for (int k = 0; k < MAX_BUGGIES; k++) {      /* you have the wheel: it is yours from here on */
        BuggyState *b = &s->buggies[k]; if (!b->active || !b->boat) { q->way[k] = q->mine[k] = 0; continue; } if (b->occupant_player_id != 0 || q->mine[k]) continue;
        q->mine[k] = 1; q->taken++; gone(q, r->cars.home[k]); bigo_run_toast(r, now, fleet_name(b->boat)); if (r->story.on && bigo_fleet_kind(b->boat)->big) r->story.did |= BIGO_DID_SHIP;
        if (q->way[k]) { q->way[k] = 0; if (r->story.on) { bigo_story_wanted(r, b->x, b->y, b->z, fleet_theft_stars(), now); bigo_run_toast(r, now, "THAT WAS SOMEBODY'S SHIP"); } }
    }
    if (c->coast > 0 && now >= q->next_look_ms) { q->next_look_ms = now + 250u; lookout(r, s, c, now); }
    alongside(r, s); wrecks(r, s, c, now);
    if (q->ride[0].slot) q->boarded = 1;
}
