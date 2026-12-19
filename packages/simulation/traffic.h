#ifndef TRAFFIC_H
#define TRAFFIC_H

/* traffic.h -- city traffic: civilian cars that spawn on the streets around the player, drive them, turn at
 * junctions, keep right, brake for what is in front of them, and are removed once nobody is near.
 *
 * Founder (2026-12-19): "how can we add traffic like gta3? traffic should spawn in and drive around", then
 * "ok iterate on it it should be like gta3 ... you should be able to see a main thoroughfare to start working
 * from", "you can edit them into a new material if needed", "add streets remove streets".
 *
 * STREETS come from the level, two ways:
 *   1. AUTHORED: any box whose material is named "road" is a street, whatever its size. As soon as a level has
 *      one, ONLY "road" boxes are streets -- so a designer adds a street by painting a slab "road" and removes
 *      one by painting it anything else.
 *   2. DETECTED (a level with no "road" box): a flat slab near the ground, at least TRAFFIC_DETECT_MIN_LEN
 *      long and TRAFFIC_DETECT_MIN_ASPECT times longer than it is wide, unrotated. That is what nextown's
 *      streets already are (the 451-wide east-west metal slabs and the 514-wide north-south concrete ones).
 * A street is its centreline (along its long axis), its width and its top. Streets that cross make a
 * junction; consecutive points along one street are joined. That is the whole road graph.
 *
 * CARS are ordinary buggies (the host spawns them with buggy_spawn_defaults and simulates them with
 * simulate_buggy_state_ex): this header is steering and bookkeeping only, so it is testable without a device
 * and a traffic car is never a vehicle the collision code has not seen. Each car drives a directed edge in one
 * of two lanes on its right-hand side, looks a little ahead along the lane (pure pursuit, which is what makes
 * it take a corner as a curve), picks its next street at random when it enters an edge (never back the way
 * it came unless it is a dead end), slows for a turn, brakes for anything in its lane ahead, and at a junction
 * the car nearer the middle goes first.
 *
 * STOP SIGNS: at a junction of three or more streets the biggest street (width x length) is the major road and
 * every other approach has a stop sign; where the two biggest are within 10% of each other it is an all-way
 * stop. A car at a sign stops at the line for TRAFFIC_STOP_TICKS, then goes once nothing with the right of
 * way is in or coming into the junction (at an all-way stop, whoever stopped first). traffic_stop_sign()
 * lists the signs, for the host to draw.
 *
 * Not yet: traffic lights, pedestrians, reacting to being shot or rammed, multiplayer (the server does not run
 * it yet: this is local play, which is what the ZOMBIES sandbox is). */

#include <math.h>
#include <string.h>

#include "protocol.h"

#define TRAFFIC_MAX_ROADS   96
#define TRAFFIC_MAX_NODES   512
#define TRAFFIC_MAX_ADJ     6
#define TRAFFIC_MAX_CARS    10
#define TRAFFIC_ROAD_MATERIAL "road"

#define TRAFFIC_DETECT_MIN_LEN    900.0f   /* a street is long: nextown's shortest is 3394 */
#define TRAFFIC_DETECT_MIN_WIDTH  40.0f
#define TRAFFIC_DETECT_MIN_ASPECT 4.0f
#define TRAFFIC_DETECT_MAX_THICK  24.0f   /* some of nextown's cross streets were laid 21 thick */
#define TRAFFIC_DETECT_MAX_TOP    20.0f    /* the slab's top is near the ground, not a roof */

/* Speeds are the buggy's own units (world units per 60 Hz tick; its top speed is 6.24). */
#define TRAFFIC_CRUISE_SPEED  2.4f
#define TRAFFIC_TURN_SPEED    1.0f
#define TRAFFIC_SLOW_ZONE     160.0f       /* start slowing this far before a junction you turn at */
#define TRAFFIC_FOLLOW_GAP    14.0f        /* stop this far behind the thing in front */
#define TRAFFIC_LANE_HALF     3.2f         /* how far either side of the lane line still counts as "in my lane" */
#define TRAFFIC_PLAN_DECEL    0.012f       /* the deceleration a car plans a stop with: less than the brakes give */
#define TRAFFIC_STOP_TICKS    60           /* a full stop at a sign lasts a second */
#define TRAFFIC_ALL_WAY_RATIO 0.9f         /* the second street this close in size to the first: an all-way stop */
#define TRAFFIC_MAX_SIGNS     (TRAFFIC_MAX_NODES * 2)

#define TRAFFIC_SPAWN_MIN   300.0f         /* out of reach: a car never appears next to you */
#define TRAFFIC_SPAWN_MAX   1100.0f        /* nextown's blocks are ~2000 across: the ring has to reach a street */
#define TRAFFIC_DESPAWN     1600.0f
#define TRAFFIC_SPAWN_CLEAR 40.0f          /* no spawning on top of another car */

typedef struct { float x, y, z, w, h, d, rot_y; int road_material; } TrafficBox;
typedef struct { float x, z; float yaw; } TrafficViewer;            /* a player the traffic exists for */
typedef struct { float x, z; } TrafficObstacle;                     /* anything a car must not drive into */

typedef struct {
    int axis_z;            /* 1 = runs along z (centreline x = c), 0 = runs along x (centreline z = c) */
    float c, lo, hi;       /* centreline coordinate and extent along the axis */
    float width, top;
} TrafficRoad;

typedef struct {
    float x, z, y;
    float radius;          /* half the widest street through it: the junction's own size */
    int obstructed;        /* something stands in its middle: nobody is sent through it */
    int adj[TRAFFIC_MAX_ADJ];
    float adj_off[TRAFFIC_MAX_ADJ];    /* the inner lane's distance right of the centreline, driving to adj[i] */
    int adj_blocked[TRAFFIC_MAX_ADJ];  /* nothing clear to drive that way: something stands in the street */
    int adj_stop[TRAFFIC_MAX_ADJ];     /* coming in from adj[i] there is a stop sign */
    int adj_n;
    int all_way;           /* every approach stops */
} TrafficNode;

/* a stop sign: at the kerb on the right of its approach, facing the cars that come to it; the stop line runs
   from the centreline to the kerb, `line_half` long, through (line_x, line_z) */
typedef struct {
    float x, z, y, yaw;
    float line_x, line_z, line_half;
    int node, from, all_way;
} TrafficStopSign;

typedef struct {
    int active;
    int slot;              /* the buggy slot this car drives */
    int from, to, next;    /* driving the edge from -> to, then to -> next */
    int lane;              /* 0 inner, 1 outer */
    int stuck;             /* ticks below walking pace while not waiting for anything */
    int edges_driven;
    int waiting;           /* held at a junction or behind something this tick */
    float x, z;            /* where it was last tick (the junction rule compares cars) */
    float node_d;          /* its distance to the middle of the junction it is heading for */
    int stop_ticks;        /* how long it has stood at the stop line of the junction it is heading for */
    int released;          /* it stopped there and it is its turn: it goes */
} TrafficCar;

static TrafficRoad g_traffic_roads[TRAFFIC_MAX_ROADS];
static int g_traffic_road_n;
static TrafficNode g_traffic_nodes[TRAFFIC_MAX_NODES];
static int g_traffic_node_n;
static TrafficCar g_traffic_cars[TRAFFIC_MAX_CARS];
static int g_traffic_authored;     /* 1 = the streets came from "road" boxes */
static int g_traffic_enabled = 1;
static unsigned int g_traffic_rng = 0x9E3779B9u;
static unsigned int g_traffic_junctions_passed, g_traffic_turns_taken;   /* running totals, for tests and logs */
static unsigned int g_traffic_stops_made;
static TrafficStopSign g_traffic_signs[TRAFFIC_MAX_SIGNS];
static int g_traffic_sign_n;

static inline unsigned int traffic_rand(void) {
    g_traffic_rng = g_traffic_rng * 1664525u + 1013904223u;
    return g_traffic_rng >> 8;
}
static inline float traffic_randf(void) { return (float)(traffic_rand() & 0xFFFF) / 65535.0f; }
static inline void traffic_seed(unsigned int s) { g_traffic_rng = s ? s : 1u; }

static inline int traffic_road_count(void) { return g_traffic_road_n; }
static inline int traffic_node_count(void) { return g_traffic_node_n; }
static inline int traffic_authored(void) { return g_traffic_authored; }
static inline const TrafficRoad *traffic_road(int i) { return (i >= 0 && i < g_traffic_road_n) ? &g_traffic_roads[i] : NULL; }
static inline const TrafficNode *traffic_node(int i) { return (i >= 0 && i < g_traffic_node_n) ? &g_traffic_nodes[i] : NULL; }
static inline void traffic_set_enabled(int on) { g_traffic_enabled = on ? 1 : 0; }
static inline int traffic_stop_sign_count(void) { return g_traffic_sign_n; }
static inline const TrafficStopSign *traffic_stop_sign(int i) { return (i >= 0 && i < g_traffic_sign_n) ? &g_traffic_signs[i] : NULL; }

static inline float traffic_lane_width(float road_width) {
    float lw = road_width / 8.0f;
    if (lw < 5.0f) lw = 5.0f;
    if (lw > 12.0f) lw = 12.0f;
    return lw;
}
/* how far right of the centreline lane `lane` runs */
static inline float traffic_lane_offset(float road_width, int lane) {
    return traffic_lane_width(road_width) * (lane ? 1.5f : 0.5f);
}

static inline int traffic_is_street(const TrafficBox *b, int any_authored) {
    if (any_authored) return b->road_material;
    if (fabsf(b->rot_y) > 0.5f) return 0;
    float lng = b->w > b->d ? b->w : b->d, sht = b->w > b->d ? b->d : b->w;
    return b->h <= TRAFFIC_DETECT_MAX_THICK && lng >= TRAFFIC_DETECT_MIN_LEN && sht >= TRAFFIC_DETECT_MIN_WIDTH &&
           lng >= TRAFFIC_DETECT_MIN_ASPECT * sht && b->y + b->h * 0.5f <= TRAFFIC_DETECT_MAX_TOP;
}

static inline int traffic_add_node(float x, float z, float y, float radius) {
    for (int i = 0; i < g_traffic_node_n; i++) {
        float dx = g_traffic_nodes[i].x - x, dz = g_traffic_nodes[i].z - z;
        if (dx * dx + dz * dz < 1.0f) {
            if (radius > g_traffic_nodes[i].radius) g_traffic_nodes[i].radius = radius;
            return i;
        }
    }
    if (g_traffic_node_n >= TRAFFIC_MAX_NODES) return -1;
    TrafficNode *n = &g_traffic_nodes[g_traffic_node_n];
    memset(n, 0, sizeof *n);
    n->x = x; n->z = z; n->y = y; n->radius = radius;
    return g_traffic_node_n++;
}

static inline void traffic_link(int a, int b) {
    if (a < 0 || b < 0 || a == b) return;
    TrafficNode *na = &g_traffic_nodes[a], *nb = &g_traffic_nodes[b];
    for (int i = 0; i < na->adj_n; i++) if (na->adj[i] == b) return;
    if (na->adj_n >= TRAFFIC_MAX_ADJ || nb->adj_n >= TRAFFIC_MAX_ADJ) return;
    na->adj[na->adj_n++] = b;
    nb->adj[nb->adj_n++] = a;
}

static inline float traffic_edge_width(int a, int b);
static inline int traffic_edge_road(int a, int b);

/* Does anything stand in the axis-aligned strip from (x0,z0) to (x1,z1), `half` either side of it, at car height
   above `top`? The street slabs themselves are flat and lie under `top`, so they never count. */
static inline int traffic_strip_blocked(const TrafficBox *boxes, int n, float x0, float z0, float x1, float z1,
                                        float half, float top) {
    float minx = (x0 < x1 ? x0 : x1) - half, maxx = (x0 > x1 ? x0 : x1) + half;
    float minz = (z0 < z1 ? z0 : z1) - half, maxz = (z0 > z1 ? z0 : z1) + half;
    for (int i = 0; i < n; i++) {
        const TrafficBox *b = &boxes[i];
        float btop = b->y + b->h * 0.5f, bbot = b->y - b->h * 0.5f;
        if (btop < top + 1.0f || bbot > top + 5.0f) continue;              /* under the street, or overhead */
        if (b->x + b->w * 0.5f < minx || b->x - b->w * 0.5f > maxx) continue;
        if (b->z + b->d * 0.5f < minz || b->z - b->d * 0.5f > maxz) continue;
        return 1;
    }
    return 0;
}

/* LANES THAT ARE CLEAR. A street is a slab, and a designer may stand things in it (nextown's main road has a
   111-wide block down its middle near downtown). For each direction of each stretch between two points, take
   the innermost pair of lanes on the right that nothing stands in, between the two junctions; a direction with
   no clear pair is blocked and no car is sent that way. */
static inline void traffic_clear_lanes(const TrafficBox *boxes, int n, int any_authored) {
    static TrafficBox solid[4096];
    int sn = 0;
    for (int i = 0; i < n && sn < 4096; i++)
        if (!traffic_is_street(&boxes[i], any_authored)) solid[sn++] = boxes[i];
    for (int a = 0; a < g_traffic_node_n; a++) {
        TrafficNode *na = &g_traffic_nodes[a];
        float half = traffic_lane_width(2.0f * na->radius) * 2.0f + 4.0f;   /* the lanes' own span either side */
        na->obstructed = traffic_strip_blocked(solid, sn, na->x, na->z, na->x, na->z, half, na->y);
    }
    for (int a = 0; a < g_traffic_node_n; a++) {
        TrafficNode *na = &g_traffic_nodes[a];
        for (int k = 0; k < na->adj_n; k++) {
            const TrafficNode *nb = &g_traffic_nodes[na->adj[k]];
            float fx = nb->x - na->x, fz = nb->z - na->z, len = sqrtf(fx * fx + fz * fz);
            na->adj_off[k] = 0.0f;
            na->adj_blocked[k] = 0;
            if (len < 1.0f) continue;
            fx /= len; fz /= len;
            float w = traffic_edge_width(a, na->adj[k]), lw = traffic_lane_width(w);
            float t0 = na->radius < len * 0.45f ? na->radius : len * 0.45f;
            float t1 = len - (nb->radius < len * 0.45f ? nb->radius : len * 0.45f);
            float top = na->y > nb->y ? na->y : nb->y;
            int found = 0;
            for (float o = lw * 0.5f; o + lw * 1.5f <= w * 0.5f - 1.0f; o += 2.0f) {
                float cx = -fz * (o + lw * 0.5f), cz = fx * (o + lw * 0.5f);   /* middle of the lane pair */
                if (!traffic_strip_blocked(solid, sn, na->x + fx * t0 + cx, na->z + fz * t0 + cz,
                                           na->x + fx * t1 + cx, na->z + fz * t1 + cz, lw + 2.5f, top)) {
                    na->adj_off[k] = o;
                    found = 1;
                    break;
                }
            }
            /* a junction laid higher than this street is a kerb no car climbs (the buggy steps 0.6) */
            int rd = traffic_edge_road(a, na->adj[k]);
            float own = rd >= 0 ? g_traffic_roads[rd].top : top;
            int step = nb->y - own > 2.0f || na->y - own > 2.0f;
            if (!found || nb->obstructed || step) na->adj_blocked[k] = 1;
        }
    }
}

/* Build the road graph from the level's boxes. Returns the number of streets. Clears every car. */
static inline void traffic_mark_stops(void);
static inline int traffic_build(const TrafficBox *boxes, int n) {
    g_traffic_road_n = 0;
    g_traffic_node_n = 0;
    memset(g_traffic_cars, 0, sizeof g_traffic_cars);
    int any_authored = 0;
    for (int i = 0; i < n; i++) if (boxes[i].road_material) any_authored = 1;
    g_traffic_authored = any_authored;
    for (int i = 0; i < n && g_traffic_road_n < TRAFFIC_MAX_ROADS; i++) {
        const TrafficBox *b = &boxes[i];
        if (!traffic_is_street(b, any_authored)) continue;
        TrafficRoad r;
        r.axis_z = b->d >= b->w;
        r.c = r.axis_z ? b->x : b->z;
        float half = (r.axis_z ? b->d : b->w) * 0.5f;
        float mid = r.axis_z ? b->z : b->x;
        r.lo = mid - half; r.hi = mid + half;
        r.width = r.axis_z ? b->w : b->d;
        r.top = b->y + b->h * 0.5f;
        /* two slabs laid over each other are one street (nextown's main road is a metal slab on a concrete one) */
        int merged = 0;
        for (int k = 0; k < g_traffic_road_n; k++) {
            TrafficRoad *o = &g_traffic_roads[k];
            float narrow = o->width < r.width ? o->width : r.width;
            if (o->axis_z == r.axis_z && fabsf(o->c - r.c) < narrow * 0.5f && r.lo <= o->hi && r.hi >= o->lo) {
                if (r.lo < o->lo) o->lo = r.lo;
                if (r.hi > o->hi) o->hi = r.hi;
                if (r.width < o->width) { o->width = r.width; o->c = r.c; }   /* drive the narrower one's middle */
                if (r.top > o->top) o->top = r.top;
                merged = 1;
                break;
            }
        }
        if (!merged) g_traffic_roads[g_traffic_road_n++] = r;
    }
    /* points along each street: its junctions with every crossing street, and its two ends */
    for (int i = 0; i < g_traffic_road_n; i++) {
        const TrafficRoad *r = &g_traffic_roads[i];
        float pos[TRAFFIC_MAX_ROADS + 2];
        int ids[TRAFFIC_MAX_ROADS + 2];
        int is_junction[TRAFFIC_MAX_ROADS + 2];
        int pn = 0;
        for (int j = 0; j < g_traffic_road_n; j++) {
            const TrafficRoad *o = &g_traffic_roads[j];
            if (o->axis_z == r->axis_z) continue;
            /* o crosses r where o's centreline meets r's: inside both, allowing each its half width so a street
               that ends at the kerb of another still meets it */
            if (o->c < r->lo - o->width * 0.5f || o->c > r->hi + o->width * 0.5f) continue;
            if (r->c < o->lo - r->width * 0.5f || r->c > o->hi + r->width * 0.5f) continue;
            float x = r->axis_z ? r->c : o->c, z = r->axis_z ? o->c : r->c;
            float rad = (r->width > o->width ? r->width : o->width) * 0.5f;
            pos[pn] = o->c; ids[pn] = traffic_add_node(x, z, r->top > o->top ? r->top : o->top, rad); is_junction[pn] = 1; pn++;
        }
        float ends[2] = { r->lo, r->hi };
        for (int e = 0; e < 2; e++) {
            /* an end that falls inside a junction is that junction, not a stub of dead end */
            int inside = 0;
            for (int k = 0; k < pn; k++)
                if (is_junction[k] && fabsf(pos[k] - ends[e]) <= g_traffic_nodes[ids[k]].radius + 10.0f) inside = 1;
            if (inside) continue;
            float x = r->axis_z ? r->c : ends[e], z = r->axis_z ? ends[e] : r->c;
            pos[pn] = ends[e]; ids[pn] = traffic_add_node(x, z, r->top, r->width * 0.5f); is_junction[pn] = 0; pn++;
        }
        for (int a = 1; a < pn; a++)       /* sort along the street */
            for (int b = a; b > 0 && pos[b] < pos[b - 1]; b--) {
                float tp = pos[b]; pos[b] = pos[b - 1]; pos[b - 1] = tp;
                int ti = ids[b]; ids[b] = ids[b - 1]; ids[b - 1] = ti;
                int tj = is_junction[b]; is_junction[b] = is_junction[b - 1]; is_junction[b - 1] = tj;
            }
        for (int a = 1; a < pn; a++) traffic_link(ids[a - 1], ids[a]);
    }
    traffic_clear_lanes(boxes, n, any_authored);
    traffic_mark_stops();
    return g_traffic_road_n;
}

/* the street joining a and b (they share one by construction), or -1 */
static inline int traffic_edge_road(int a, int b) {
    const TrafficNode *na = &g_traffic_nodes[a], *nb = &g_traffic_nodes[b];
    int best = -1;
    for (int i = 0; i < g_traffic_road_n; i++) {
        const TrafficRoad *r = &g_traffic_roads[i];
        float ca = r->axis_z ? na->x : na->z, cb = r->axis_z ? nb->x : nb->z;
        float pa = r->axis_z ? na->z : na->x, pb = r->axis_z ? nb->z : nb->x;
        if (fabsf(ca - r->c) < 1.0f && fabsf(cb - r->c) < 1.0f &&
            pa >= r->lo - r->width && pa <= r->hi + r->width && pb >= r->lo - r->width && pb <= r->hi + r->width)
            if (best < 0 || r->width < g_traffic_roads[best].width) best = i;
    }
    return best;
}

/* the width of the street joining a and b */
static inline float traffic_edge_width(int a, int b) {
    const TrafficNode *na = &g_traffic_nodes[a], *nb = &g_traffic_nodes[b];
    float best = 0.0f;
    for (int i = 0; i < g_traffic_road_n; i++) {
        const TrafficRoad *r = &g_traffic_roads[i];
        float ca = r->axis_z ? na->x : na->z, cb = r->axis_z ? nb->x : nb->z;
        float pa = r->axis_z ? na->z : na->x, pb = r->axis_z ? nb->z : nb->x;
        if (fabsf(ca - r->c) < 1.0f && fabsf(cb - r->c) < 1.0f &&
            pa >= r->lo - r->width && pa <= r->hi + r->width && pb >= r->lo - r->width && pb <= r->hi + r->width)
            if (best == 0.0f || r->width < best) best = r->width;
    }
    return best > 0.0f ? best : 2.0f * TRAFFIC_DETECT_MIN_WIDTH;
}

static inline float traffic_yaw_for(float dx, float dz);
/* where the stop line of a junction is, as a distance from its middle */
static inline float traffic_hold_dist(const TrafficNode *n) { return n->radius + 18.0f; }

/* Stop signs. At a junction of three or more streets the biggest street (width x length) has the right of way
   and every other approach stops; two streets within TRAFFIC_ALL_WAY_RATIO of each other: all of them stop.
   A sign goes up only where a car can actually come in. */
static inline void traffic_mark_stops(void) {
    g_traffic_sign_n = 0;
    for (int ni = 0; ni < g_traffic_node_n; ni++) {
        TrafficNode *n = &g_traffic_nodes[ni];
        n->all_way = 0;
        for (int i = 0; i < TRAFFIC_MAX_ADJ; i++) n->adj_stop[i] = 0;
        if (n->adj_n < 3) continue;
        int road[TRAFFIC_MAX_ADJ];
        float rank[TRAFFIC_MAX_ADJ];
        int major = -1;
        float best = -1.0f, second = -1.0f;
        for (int i = 0; i < n->adj_n; i++) {
            road[i] = traffic_edge_road(n->adj[i], ni);
            const TrafficRoad *r = road[i] >= 0 ? &g_traffic_roads[road[i]] : NULL;
            rank[i] = r ? r->width * (r->hi - r->lo) : 0.0f;
            if (rank[i] > best) { best = rank[i]; major = road[i]; }
        }
        for (int i = 0; i < n->adj_n; i++)
            if (road[i] != major && rank[i] > second) second = rank[i];
        n->all_way = second >= TRAFFIC_ALL_WAY_RATIO * best;
        for (int i = 0; i < n->adj_n; i++) {
            n->adj_stop[i] = n->all_way || road[i] != major;
            if (!n->adj_stop[i] || g_traffic_sign_n >= TRAFFIC_MAX_SIGNS) continue;
            /* can a car come in this way? (the edge adj[i] -> here is drivable) */
            const TrafficNode *f = &g_traffic_nodes[n->adj[i]];
            int drivable = 0;
            for (int k = 0; k < f->adj_n; k++) if (f->adj[k] == ni && !f->adj_blocked[k]) drivable = 1;
            if (!drivable) continue;
            float fx = n->x - f->x, fz = n->z - f->z, fl = sqrtf(fx * fx + fz * fz);
            if (fl < 1.0f) continue;
            fx /= fl; fz /= fl;
            float rx = -fz, rz = fx;                      /* right of the way in */
            float half = traffic_edge_width(n->adj[i], ni) * 0.5f;
            float hold = traffic_hold_dist(n);
            TrafficStopSign *s = &g_traffic_signs[g_traffic_sign_n++];
            s->line_x = n->x - fx * hold + rx * half * 0.5f;
            s->line_z = n->z - fz * hold + rz * half * 0.5f;
            s->line_half = half * 0.5f;
            s->x = n->x - fx * hold + rx * (half - 2.0f);
            s->z = n->z - fz * hold + rz * (half - 2.0f);
            s->y = road[i] >= 0 ? g_traffic_roads[road[i]].top : n->y;
            s->yaw = traffic_yaw_for(-fx, -fz);           /* its face looks back at the cars coming */
            s->node = ni; s->from = n->adj[i]; s->all_way = n->all_way;
        }
    }
}

/* does the way in from `from` to junction `at` have a stop sign? */
static inline int traffic_approach_stops(int from, int at) {
    const TrafficNode *n = &g_traffic_nodes[at];
    for (int i = 0; i < n->adj_n; i++) if (n->adj[i] == from) return n->adj_stop[i];
    return 0;
}

/* the lane line of the directed edge a -> b: start point and unit direction, `lane` to the right */
static inline void traffic_lane_line(int a, int b, int lane, float *ox, float *oz, float *dx, float *dz, float *len) {
    const TrafficNode *na = &g_traffic_nodes[a], *nb = &g_traffic_nodes[b];
    float fx = nb->x - na->x, fz = nb->z - na->z;
    float l = sqrtf(fx * fx + fz * fz);
    if (l < 0.001f) l = 0.001f;
    fx /= l; fz /= l;
    float w = traffic_edge_width(a, b), off = traffic_lane_offset(w, lane);
    for (int i = 0; i < na->adj_n; i++)
        if (na->adj[i] == b && na->adj_off[i] > 0.0f) off = na->adj_off[i] + (lane ? traffic_lane_width(w) : 0.0f);
    /* right of travel, in the buggy physics' own frame (physics.h simulate_buggy_state_ex: yaw 0 faces -Z,
       forward = (-sin yaw, -cos yaw), right = (cos yaw, -sin yaw)), which for a direction f is (-f.z, f.x) */
    *ox = na->x - fz * off;
    *oz = na->z + fx * off;
    *dx = fx; *dz = fz; *len = l;
}

static inline int traffic_pick_next(int from, int at) {
    const TrafficNode *n = &g_traffic_nodes[at];
    int choices[TRAFFIC_MAX_ADJ], cn = 0;
    for (int i = 0; i < n->adj_n; i++) if (n->adj[i] != from && !n->adj_blocked[i]) choices[cn++] = n->adj[i];
    if (cn == 0) return from;          /* dead end (or every other way is blocked): turn round */
    return choices[traffic_rand() % (unsigned)cn];
}

/* the turn at `at` coming from `from` going to `next`, in degrees (0 straight on, 180 a U-turn) */
static inline float traffic_turn_deg(int from, int at, int next) {
    const TrafficNode *a = &g_traffic_nodes[from], *b = &g_traffic_nodes[at], *c = &g_traffic_nodes[next];
    float ux = b->x - a->x, uz = b->z - a->z, vx = c->x - b->x, vz = c->z - b->z;
    float lu = sqrtf(ux * ux + uz * uz), lv = sqrtf(vx * vx + vz * vz);
    if (lu < 0.001f || lv < 0.001f) return 0.0f;
    float d = (ux * vx + uz * vz) / (lu * lv);
    if (d > 1.0f) d = 1.0f;
    if (d < -1.0f) d = -1.0f;
    return acosf(d) * 57.29577951f;
}

/* +1 a right turn, -1 a left turn, 0 straight on or round, at `at` from `from` to `next` (physics right =
   (-f.z, f.x)) */
static inline int traffic_turn_side(int from, int at, int next) {
    if (traffic_turn_deg(from, at, next) < 30.0f || traffic_turn_deg(from, at, next) > 150.0f) return 0;
    const TrafficNode *a = &g_traffic_nodes[from], *b = &g_traffic_nodes[at], *c = &g_traffic_nodes[next];
    float ux = b->x - a->x, uz = b->z - a->z, vx = c->x - b->x, vz = c->z - b->z;
    return (vx * -uz + vz * ux) > 0.0f ? 1 : -1;
}

/* the lane to be in for the coming turn: right turns from the outer lane, left turns from the inner one, so two
   lanes never turn across each other; straight on keeps whichever lane the car has */
static inline int traffic_lane_for_turn(int lane, int from, int at, int next) {
    if (next == from) return 1;   /* turning round: from the outer lane, the only circle a buggy can make */
    int side = traffic_turn_side(from, at, next);
    return side > 0 ? 1 : (side < 0 ? 0 : lane);
}

static inline TrafficCar *traffic_car_for_slot(int slot) {
    for (int i = 0; i < TRAFFIC_MAX_CARS; i++)
        if (g_traffic_cars[i].active && g_traffic_cars[i].slot == slot) return &g_traffic_cars[i];
    return NULL;
}
static inline int traffic_owns(int slot) { return traffic_car_for_slot(slot) != NULL; }
static inline int traffic_active_count(void) {
    int c = 0;
    for (int i = 0; i < TRAFFIC_MAX_CARS; i++) c += g_traffic_cars[i].active;
    return c;
}
/* a player took the wheel (or the car was destroyed): it is not traffic any more */
static inline void traffic_release(int slot) {
    TrafficCar *c = traffic_car_for_slot(slot);
    if (c) c->active = 0;
}

static inline float traffic_yaw_for(float dx, float dz) {
    float y = atan2f(-dx, -dz) * 57.29577951f;   /* the buggy's yaw: 0 faces -Z, 90 faces -X (physics.h) */
    if (y < 0.0f) y += 360.0f;
    return y;
}

/* Pick a place for a new car: on a lane, between SPAWN_MIN and SPAWN_MAX of the nearest viewer, clear of every
 * obstacle. Fills the spawn pose and the edge/lane to hand traffic_adopt. 0 = nowhere suitable this time. */
static inline int traffic_pick_spawn(const TrafficViewer *v, int nv, const TrafficObstacle *obs, int no,
                                     float *x, float *y, float *z, float *yaw, int *from, int *to, int *lane,
                                     int *next) {
    if (g_traffic_node_n < 2 || nv <= 0) return 0;
    /* only the stretches of street that pass within reach of a viewer: a city is much bigger than the ring */
    static int cand_a[512], cand_k[512], cand_v[512];
    int cn = 0;
    for (int a = 0; a < g_traffic_node_n && cn < 512; a++) {
        const TrafficNode *na = &g_traffic_nodes[a];
        for (int k = 0; k < na->adj_n && cn < 512; k++) {
            if (na->adj_blocked[k]) continue;
            const TrafficNode *nb = &g_traffic_nodes[na->adj[k]];
            float fx = nb->x - na->x, fz = nb->z - na->z, l2 = fx * fx + fz * fz;
            if (l2 < 1.0f) continue;
            for (int i = 0; i < nv; i++) {
                float t = ((v[i].x - na->x) * fx + (v[i].z - na->z) * fz) / l2;
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
                float ex = na->x + fx * t - v[i].x, ez = na->z + fz * t - v[i].z;
                if (ex * ex + ez * ez < TRAFFIC_SPAWN_MAX * TRAFFIC_SPAWN_MAX) {
                    cand_a[cn] = a; cand_k[cn] = k; cand_v[cn] = i; cn++;
                    break;
                }
            }
        }
    }
    if (cn == 0) return 0;
    for (int tries = 0; tries < 24; tries++) {
        int pick = (int)(traffic_rand() % (unsigned)cn);
        int a = cand_a[pick];
        const TrafficNode *na = &g_traffic_nodes[a];
        int b = na->adj[cand_k[pick]];
        /* where it will turn decides which lane it starts in, so a new car never has to move over */
        int nx_ = traffic_pick_next(a, b);
        int ln = traffic_lane_for_turn((int)(traffic_rand() & 1u), a, b, nx_);
        float ox, oz, dx, dz, len;
        traffic_lane_line(a, b, ln, &ox, &oz, &dx, &dz, &len);
        float margin = na->radius + 20.0f, end = len - g_traffic_nodes[b].radius - 20.0f;
        /* sample inside the viewer's ring along this stretch */
        const TrafficViewer *vv = &v[cand_v[pick]];
        float tc = (vv->x - ox) * dx + (vv->z - oz) * dz;
        float ax = ox + dx * tc - vv->x, az = oz + dz * tc - vv->z, d2 = ax * ax + az * az;
        float hc = d2 < TRAFFIC_SPAWN_MAX * TRAFFIC_SPAWN_MAX ? sqrtf(TRAFFIC_SPAWN_MAX * TRAFFIC_SPAWN_MAX - d2) : 0.0f;
        if (tc - hc > margin) margin = tc - hc;
        if (tc + hc < end) end = tc + hc;
        if (end <= margin) continue;
        float t = margin + traffic_randf() * (end - margin);
        float px = ox + dx * t, pz = oz + dz * t;
        float nearest = 1e30f;
        for (int i = 0; i < nv; i++) {
            float ex = v[i].x - px, ez = v[i].z - pz, d = sqrtf(ex * ex + ez * ez);
            if (d < nearest) nearest = d;
        }
        if (nearest < TRAFFIC_SPAWN_MIN || nearest > TRAFFIC_SPAWN_MAX) continue;
        int clear = 1;
        for (int i = 0; i < no && clear; i++) {
            float ex = obs[i].x - px, ez = obs[i].z - pz;
            if (ex * ex + ez * ez < TRAFFIC_SPAWN_CLEAR * TRAFFIC_SPAWN_CLEAR) clear = 0;
        }
        if (!clear) continue;
        *x = px; *z = pz;
        {   /* the street's own surface, not the taller junction's: a car dropped from a height lands anywhere */
            int rd = traffic_edge_road(a, b);
            *y = rd >= 0 ? g_traffic_roads[rd].top : (na->y < g_traffic_nodes[b].y ? na->y : g_traffic_nodes[b].y);
        }
        *yaw = traffic_yaw_for(dx, dz);
        *from = a; *to = b; *lane = ln; *next = nx_;
        return 1;
    }
    return 0;
}

static inline int traffic_adopt(int slot, int from, int to, int lane, int next) {
    for (int i = 0; i < TRAFFIC_MAX_CARS; i++) {
        TrafficCar *c = &g_traffic_cars[i];
        if (c->active) continue;
        memset(c, 0, sizeof *c);
        c->active = 1; c->slot = slot; c->from = from; c->to = to; c->lane = lane;
        c->next = next;
        return 1;
    }
    return 0;
}

/* Should this car go? Far from every viewer, or stuck where nobody can see it happen. */
static inline int traffic_should_despawn(int slot, const BuggyState *b, const TrafficViewer *v, int nv) {
    TrafficCar *c = traffic_car_for_slot(slot);
    if (!c || !b) return 0;
    float nearest = 1e30f;
    for (int i = 0; i < nv; i++) {
        float ex = v[i].x - b->x, ez = v[i].z - b->z, d = sqrtf(ex * ex + ez * ez);
        if (d < nearest) nearest = d;
    }
    if (nearest > TRAFFIC_DESPAWN) return 1;
    /* at a dead end where nobody is looking: take it away instead of turning it round */
    if (c->next == c->from && c->node_d < g_traffic_nodes[c->to].radius + 120.0f && nearest > 350.0f) return 1;
    if (c->stuck > 600 && nearest > 250.0f) return 1;
    return 0;
}

/* The intent for traffic car `slot` this tick: throttle (-1 brakes, never reverses) and steer, both for
 * simulate_buggy_state_ex. `obs` is everything it must not hit (other cars, players), its own position
 * included is harmless (it is behind nothing). */
static inline void traffic_intent(int slot, const BuggyState *b, const TrafficObstacle *obs, int no,
                                  float *out_throttle, float *out_steer) {
    float throttle = 0.0f, steer = 0.0f;
    TrafficCar *c = traffic_car_for_slot(slot);
    if (!c || !b || !b->active || c->to >= g_traffic_node_n) { *out_throttle = 0; *out_steer = 0; return; }
    float ox, oz, dx, dz, len;
    traffic_lane_line(c->from, c->to, c->lane, &ox, &oz, &dx, &dz, &len);
    float t = (b->x - ox) * dx + (b->z - oz) * dz;          /* how far along this edge */
    /* advance onto the next edge once past the junction, or once the turn has put the car nearer the next
       lane than this one */
    {
        float nx, nz, ndx, ndz, nlen;
        traffic_lane_line(c->to, c->next, c->lane, &nx, &nz, &ndx, &ndz, &nlen);
        float d_cur = fabsf((b->x - ox) * dz - (b->z - oz) * dx);
        float d_next = fabsf((b->x - nx) * ndz - (b->z - nz) * ndx);
        float t_next = (b->x - nx) * ndx + (b->z - nz) * ndz;
        int straight = traffic_turn_deg(c->from, c->to, c->next) < 20.0f;
        int uturn = c->next == c->from;
        float end_at = uturn ? len - g_traffic_nodes[c->to].radius - 10.0f : len;   /* turn round short of it */
        if (t >= end_at || (!straight && t > len * 0.5f && d_next < d_cur && t_next > -g_traffic_nodes[c->to].radius)) {
            int nf = c->to, nt = c->next;
            if (traffic_turn_deg(c->from, nf, nt) > 30.0f) g_traffic_turns_taken++;
            c->from = nf; c->to = nt;
            c->next = traffic_pick_next(nf, nt);
            c->lane = traffic_lane_for_turn(c->lane, nf, nt, c->next);
            c->stop_ticks = 0; c->released = 0;
            c->edges_driven++;
            g_traffic_junctions_passed++;
            ox = nx; oz = nz; dx = ndx; dz = ndz; len = nlen;
            t = (b->x - ox) * dx + (b->z - oz) * dz;
        }
    }
    float speed = sqrtf(b->vx * b->vx + b->vz * b->vz);
    /* changing lanes (the coming turn wants the other one): hold the current line while anything is
       alongside in the lane being moved into, and ease off so the car drops in behind it */
    float lat = (b->x - ox) * (-dz) + (b->z - oz) * dx;     /* how far right of the lane line */
    int merge_held = 0, merge_slow = 0;
    if (fabsf(lat) > 1.5f) {
        for (int i = 0; i < no; i++) {
            float rx = obs[i].x - b->x, rz = obs[i].z - b->z;
            if (rx * rx + rz * rz < 0.25f) continue;          /* itself */
            float along = rx * dx + rz * dz;
            if (along < -TRAFFIC_FOLLOW_GAP || along > TRAFFIC_FOLLOW_GAP + 10.0f) continue;
            float olat = (obs[i].x - ox) * (-dz) + (obs[i].z - oz) * dx;
            if (fabsf(olat) < TRAFFIC_LANE_HALF + 1.0f) {
                merge_held = 1;
                if (along > -2.0f) merge_slow = 1;            /* alongside or ahead: drop in behind it */
            }
        }
    }
    /* pure pursuit: aim a little ahead along the lane, carrying round the corner onto the next lane */
    float look = 10.0f + speed * 6.0f;
    float aim = t + look, tx, tz;
    if (merge_held) {
        if (aim > len) aim = len;
        tx = ox + dx * aim - dz * lat; tz = oz + dz * aim + dx * lat;
    } else if (aim <= len) {
        tx = ox + dx * aim; tz = oz + dz * aim;
    } else {
        float nx, nz, ndx, ndz, nlen;
        traffic_lane_line(c->to, c->next, c->lane, &nx, &nz, &ndx, &ndz, &nlen);
        /* start the next lane where it leaves the junction, so the curve stays inside the crossing */
        float rem = aim - len;
        tx = nx + ndx * rem; tz = nz + ndz * rem;
    }
    float bearing = traffic_yaw_for(tx - b->x, tz - b->z);
    float rel = bearing - b->yaw;
    while (rel > 180.0f) rel -= 360.0f;
    while (rel < -180.0f) rel += 360.0f;
    steer = rel / 45.0f;
    if (steer > 1.0f) steer = 1.0f;
    if (steer < -1.0f) steer = -1.0f;

    /* how fast: cruise, slow for a turn, crawl while pointing the wrong way */
    float target = TRAFFIC_CRUISE_SPEED;
    float to_node = len - t;
    float turn = traffic_turn_deg(c->from, c->to, c->next);
    if (c->next == c->from) to_node -= g_traffic_nodes[c->to].radius + 10.0f;   /* a U-turn comes before the junction */
    if (turn > 30.0f && to_node < TRAFFIC_SLOW_ZONE) {
        float k = to_node / TRAFFIC_SLOW_ZONE;
        if (k < 0.0f) k = 0.0f;
        float s = TRAFFIC_TURN_SPEED + (TRAFFIC_CRUISE_SPEED - TRAFFIC_TURN_SPEED) * k;
        if (turn > 150.0f) s *= 0.6f;
        if (s < target) target = s;
    }
    if (fabsf(rel) > 60.0f && target > TRAFFIC_TURN_SPEED) target = TRAFFIC_TURN_SPEED;
    if (merge_slow && target > TRAFFIC_TURN_SPEED) target = TRAFFIC_TURN_SPEED;

    c->waiting = 0;
    /* anything in my lane ahead: stop TRAFFIC_FOLLOW_GAP behind it, matching speed on the way */
    {
        float hx = speed > 0.3f ? b->vx / speed : dx, hz = speed > 0.3f ? b->vz / speed : dz;
        float brake_dist = TRAFFIC_FOLLOW_GAP + speed * speed / (2.0f * TRAFFIC_PLAN_DECEL) + 6.0f;
        /* "ahead" along where it is going, and also along the lane while roughly lined up with it: a car
           drifting across to the other lane points a few degrees off, and at 30 away that hides the car in front */
        int dirs = (hx * dx + hz * dz) > 0.87f ? 2 : 1;
        for (int di = 0; di < dirs; di++) {
            float ux = di ? dx : hx, uz = di ? dz : hz;
            for (int i = 0; i < no; i++) {
                float rx = obs[i].x - b->x, rz = obs[i].z - b->z;
                float ahead = rx * ux + rz * uz;
                if (ahead <= 1.0f || ahead > brake_dist + 30.0f) continue;
                float side = fabsf(rx * uz - rz * ux);
                if (side > TRAFFIC_LANE_HALF + 0.5f * (ahead < 40.0f ? 1.0f : ahead / 40.0f)) continue;
                float room = ahead - TRAFFIC_FOLLOW_GAP;
                float allowed = room <= 0.0f ? 0.0f : sqrtf(2.0f * TRAFFIC_PLAN_DECEL * room);
                if (allowed < target) { target = allowed; c->waiting = 1; }
            }
        }
    }
    /* the junction: whoever is nearer its middle goes first, the rest hold at its edge. Two cars coming
       straight at each other down the same street both go: they are in different lanes. */
    {
        const TrafficNode *n = &g_traffic_nodes[c->to];
        float mx = b->x - n->x, mz = b->z - n->z, my_d = sqrtf(mx * mx + mz * mz);
        float hold = traffic_hold_dist(n);
        c->x = b->x; c->z = b->z; c->node_d = my_d;
        if (c->next == c->from) {
            /* turning round short of the junction never enters it, but it crosses the other direction's lanes:
               one car turns at a time, and not across a car coming back the other way */
            for (int i = 0; i < TRAFFIC_MAX_CARS; i++) {
                const TrafficCar *o = &g_traffic_cars[i];
                if (!o->active || o == c) continue;
                float ex = o->x - b->x, ez = o->z - b->z, dd = sqrtf(ex * ex + ez * ez);
                if (dd > 90.0f) continue;
                int oncoming = o->from == c->to && o->to == c->from && (ex * dx + ez * dz) > -10.0f;
                int turning_first = o->to == c->to && o->from == c->from && o->next == o->from && o->node_d < my_d;
                if (oncoming || turning_first) {
                    float room = dd - TRAFFIC_FOLLOW_GAP;
                    if (turning_first) room = (my_d - (n->radius + 10.0f)) - 30.0f;   /* hold short of the turn */
                    float allowed = room <= 0.0f ? 0.0f : sqrtf(2.0f * TRAFFIC_PLAN_DECEL * room);
                    if (allowed < target) { target = allowed; c->waiting = 1; }
                }
            }
        } else if (n->adj_n > 2 && my_d > n->radius * 0.7f && my_d < hold + 120.0f) {
            /* a stop sign: a full stop at the line, then wait for the junction to be clear */
            if (!c->released && traffic_approach_stops(c->from, c->to)) {
                float room = my_d - hold;
                float allowed = room <= 0.0f ? 0.0f : sqrtf(2.0f * TRAFFIC_PLAN_DECEL * room);
                if (allowed < target) { target = allowed; c->waiting = 1; }
                if (my_d < hold + 10.0f && speed < 0.1f) c->stop_ticks++;
                if (c->stop_ticks >= TRAFFIC_STOP_TICKS) {
                    int clear = 1;
                    for (int i = 0; i < TRAFFIC_MAX_CARS && clear; i++) {
                        const TrafficCar *o = &g_traffic_cars[i];
                        if (!o->active || o == c) continue;
                        if (o->from == c->from && o->to == c->to) continue;
                        float ox_ = o->x - n->x, oz_ = o->z - n->z;
                        if (o->from == c->to && ox_ * ox_ + oz_ * oz_ < n->radius * n->radius) clear = 0;   /* in it */
                        if (o->to != c->to || o->next == o->from || o->node_d >= hold + 120.0f) continue;
                        if (!traffic_approach_stops(o->from, o->to) || o->released) clear = 0;    /* has the way */
                        else if (o->stop_ticks > c->stop_ticks ||
                                 (o->stop_ticks == c->stop_ticks && o->stop_ticks > 0 && o->slot < c->slot))
                            clear = 0;                                                            /* stopped first */
                    }
                    if (clear) { c->released = 1; g_traffic_stops_made++; }
                }
            }
            for (int i = 0; i < TRAFFIC_MAX_CARS; i++) {
                const TrafficCar *o = &g_traffic_cars[i];
                if (!o->active || o == c) continue;
                if (o->from == c->from && o->to == c->to) continue;   /* same queue: following handles it */
                float ox_ = o->x - n->x, oz_ = o->z - n->z;
                int crossing = (o->from == c->to) && ox_ * ox_ + oz_ * oz_ < n->radius * n->radius;  /* in the middle now */
                int approaching = (o->to == c->to) && o->node_d < hold + 120.0f &&
                                  (o->node_d < my_d || (o->node_d == my_d && o->slot < c->slot));
                /* a car held at its stop sign does not hold anyone up */
                if (approaching && !crossing && !o->released && traffic_approach_stops(o->from, o->to)) continue;
                if (!crossing && !approaching) continue;
                if (approaching) {
                    /* head-on down the same street, both going straight on: no conflict */
                    const TrafficNode *of = &g_traffic_nodes[o->from], *cf = &g_traffic_nodes[c->from];
                    float ax = n->x - cf->x, az = n->z - cf->z, bx = n->x - of->x, bz = n->z - of->z;
                    float la = sqrtf(ax * ax + az * az), lb = sqrtf(bx * bx + bz * bz);
                    if (la > 0.0f && lb > 0.0f && (ax * bx + az * bz) / (la * lb) < -0.95f &&
                        traffic_turn_deg(c->from, c->to, c->next) < 30.0f &&
                        traffic_turn_deg(o->from, o->to, o->next) < 30.0f)
                        continue;
                }
                float room = my_d - hold;
                float allowed = room <= 0.0f ? 0.0f : sqrtf(2.0f * TRAFFIC_PLAN_DECEL * room);
                if (allowed < target) { target = allowed; c->waiting = 1; }
            }
        }
    }
    if (target < 0.05f) c->waiting = 1;

    if (speed < target - 0.05f) throttle = (target - speed) * 2.0f + 0.2f;
    else if (speed > target + 0.05f) throttle = -((speed - target) * 4.0f + 0.3f);
    else throttle = 0.0f;
    if (throttle > 1.0f) throttle = 1.0f;
    if (throttle < -1.0f) throttle = -1.0f;
    if (throttle < 0.0f && speed < 0.08f) throttle = 0.0f;   /* braking to a stop is not reversing */
    if (speed < 0.15f && !c->waiting) c->stuck++; else c->stuck = 0;
    *out_throttle = throttle;
    *out_steer = steer;
}

#endif
