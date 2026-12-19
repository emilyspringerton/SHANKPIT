/* race_track.h -- BEDROCK RACERS' track geometry, shared by the server's race director, the race bot and the client.
 *
 * A track is PARENA data (PARENA/stdlib/shankpit/race_tracks.prn -> race_tracks.c): a closed centreline driven in point
 * order, start/finish at point 0, a half-width, a scene, a lap count and a surface rule. This header turns it into
 * floats once (race_track_load) and answers the questions everything else asks: where along the lap is this car
 * (arc length s), how far off the line is it, which way does the line point, where are the grid slots, how sharp is
 * the next corner. Pure functions of the loaded track, no globals besides the surface hook, so the server, a bot
 * process and a client all measure the same track the same way.
 *
 * Yaw convention is SHANKPIT's: yaw 0 faces -Z, yaw grows to the LEFT (r = -yaw, forward = (sin r, -cos r)). */
#ifndef SHANKPIT_RACE_TRACK_H
#define SHANKPIT_RACE_TRACK_H

#include <math.h>

/* PARENA-generated (race_tracks.c) */
int race_track_count(void);
int race_track_scene(int track);
int race_track_point_count(int track);
int race_track_x(int track, int i);
int race_track_z(int track, int i);
int race_track_half_width(int track);
int race_track_laps(int track);
int race_track_surface(int track, int dist);
int race_track_offtrack_dist(int track);

#define RACE_TRACK_MAX_PTS 32

typedef struct {
    int id;
    int scene;
    int n;
    float x[RACE_TRACK_MAX_PTS], z[RACE_TRACK_MAX_PTS];
    float len[RACE_TRACK_MAX_PTS];    /* segment i: point i -> point i+1 (wrapping) */
    float cum[RACE_TRACK_MAX_PTS];    /* arc length at point i */
    float total;                      /* one lap, units */
    float half_w;
    float offtrack;
    int laps;
} RaceTrack;

static const char *const g_race_track_names[] = { "STADIUM DIRT", "TARMAC RING", "CITY CIRCUIT" };
static inline const char *race_track_name(int id) {
    return (id >= 0 && id < (int)(sizeof g_race_track_names / sizeof g_race_track_names[0])) ? g_race_track_names[id] : "TRACK";
}

static inline float race_yaw_of_dir(float dx, float dz) {
    return -atan2f(dx, -dz) * (180.0f / 3.14159265358979323846f);
}
static inline float race_wrap_deg(float d) {
    while (d > 180.0f) d -= 360.0f;
    while (d <= -180.0f) d += 360.0f;
    return d;
}

static inline int race_track_load(RaceTrack *t, int id) {
    if (!t || id < 0 || id >= race_track_count()) return 0;
    t->id = id;
    t->scene = race_track_scene(id);
    t->n = race_track_point_count(id);
    if (t->n < 3 || t->n > RACE_TRACK_MAX_PTS) return 0;
    for (int i = 0; i < t->n; i++) { t->x[i] = (float)race_track_x(id, i); t->z[i] = (float)race_track_z(id, i); }
    t->total = 0.0f;
    for (int i = 0; i < t->n; i++) {
        int j = (i + 1) % t->n;
        float dx = t->x[j] - t->x[i], dz = t->z[j] - t->z[i];
        t->cum[i] = t->total;
        t->len[i] = sqrtf(dx * dx + dz * dz);
        t->total += t->len[i];
    }
    t->half_w = (float)race_track_half_width(id);
    t->offtrack = (float)race_track_offtrack_dist(id);
    t->laps = race_track_laps(id);
    return 1;
}

/* The nearest point of segment `seg` to (x,z): returns the distance, writes the fraction along it. */
static inline float race_track_seg_dist(const RaceTrack *t, int seg, float x, float z, float *frac) {
    int j = (seg + 1) % t->n;
    float ax = t->x[seg], az = t->z[seg], vx = t->x[j] - ax, vz = t->z[j] - az;
    float vv = vx * vx + vz * vz;
    float f = vv > 1e-4f ? ((x - ax) * vx + (z - az) * vz) / vv : 0.0f;
    if (f < 0.0f) f = 0.0f;
    if (f > 1.0f) f = 1.0f;
    float cx = ax + vx * f - x, cz = az + vz * f - z;
    if (frac) *frac = f;
    return sqrtf(cx * cx + cz * cz);
}

/* Nearest segment over the whole loop (hint < 0) or within `window` segments either side of `hint` (lap tracking uses
   the window so a car on a hairpin cannot jump to the other leg of it). Returns the distance off the line. */
static inline float race_track_locate(const RaceTrack *t, float x, float z, int hint, int window, int *seg_out, float *frac_out) {
    float best = 1e30f, bf = 0.0f; int bs = 0;
    int lo = 0, hi = t->n - 1;
    if (hint >= 0 && window * 2 + 1 < t->n) { lo = hint - window; hi = hint + window; }
    for (int k = lo; k <= hi; k++) {
        int s = ((k % t->n) + t->n) % t->n;
        float f, d = race_track_seg_dist(t, s, x, z, &f);
        if (d < best) { best = d; bs = s; bf = f; }
    }
    if (seg_out) *seg_out = bs;
    if (frac_out) *frac_out = bf;
    return best;
}

static inline float race_track_s(const RaceTrack *t, int seg, float frac) { return t->cum[seg] + frac * t->len[seg]; }

/* The point on the line at arc length s (wrapping), and the line's yaw there. */
static inline void race_track_point_at(const RaceTrack *t, float s, float *x, float *z, float *yaw) {
    s = fmodf(s, t->total);
    if (s < 0.0f) s += t->total;
    int seg = t->n - 1;
    for (int i = 0; i < t->n; i++) if (s < t->cum[i] + t->len[i]) { seg = i; break; }
    int j = (seg + 1) % t->n;
    float f = t->len[seg] > 1e-3f ? (s - t->cum[seg]) / t->len[seg] : 0.0f;
    if (x) *x = t->x[seg] + (t->x[j] - t->x[seg]) * f;
    if (z) *z = t->z[seg] + (t->z[j] - t->z[seg]) * f;
    if (yaw) *yaw = race_yaw_of_dir(t->x[j] - t->x[seg], t->z[j] - t->z[seg]);
}

/* The sharpest heading change (degrees, unsigned) between the line's direction at s and anywhere up to `window`
   further along: the corner a driver has to slow for. */
static inline float race_track_turn_ahead(const RaceTrack *t, float s, float window) {
    float y0;
    race_track_point_at(t, s, NULL, NULL, &y0);
    float worst = 0.0f;
    for (float d = 10.0f; d <= window; d += 10.0f) {
        float y;
        race_track_point_at(t, s + d, NULL, NULL, &y);
        float turn = fabsf(race_wrap_deg(y - y0));
        if (turn > worst) worst = turn;
    }
    return worst;
}

/* Grid slot k (0 = pole): two by two behind the start line, staggered, facing down the first segment. */
static inline void race_track_grid_slot(const RaceTrack *t, int k, float *x, float *z, float *yaw) {
    float back = 18.0f + 13.0f * (float)(k / 2) + ((k & 1) ? 6.5f : 0.0f);
    float px, pz, y;
    race_track_point_at(t, -back, &px, &pz, &y);
    float r = -y * (3.14159265358979323846f / 180.0f);
    float side = t->half_w * 0.32f * ((k & 1) ? 1.0f : -1.0f);
    if (side > 9.0f) side = 9.0f;
    if (side < -9.0f) side = -9.0f;
    *x = px + cosf(r) * side;
    *z = pz + sinf(r) * side;
    *yaw = race_yaw_of_dir(t->x[1] - t->x[0], t->z[1] - t->z[0]);
}

/* The ground under (x,z) on this track (rally_rules surface ids). */
static inline int race_track_surface_at(const RaceTrack *t, float x, float z) {
    float d = race_track_locate(t, x, z, -1, 0, NULL, NULL);
    return race_track_surface(t->id, (int)d);
}

#endif /* SHANKPIT_RACE_TRACK_H */
