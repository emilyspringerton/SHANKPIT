/* cover.c -- see cover.h. */
#include "cover.h"
#include "witness_ai.h"

#include <math.h>
#include <string.h>

int phys_solid_ray(const float o[3], const float d[3], float *t, float n[3]);      /* physics.h */

int cover_reach_cu(void); int cover_kind(int); int cover_gap_cu(void); int cover_snap_mu(void); int cover_walk_mu(int, int); int cover_keep_cu(void); int cover_edge_cu(void);
int cover_side(int, int, int, int, int); int cover_lean_cu(void); int cover_lean_up_cu(int); int cover_rise_cu(void); int cover_out_ms(void); int cover_in_ms(void); int cover_stand_cu(int); int cover_most_out_cu(void);
int cover_shot(int, int, int, int, int); int cover_blind_pm(void); int cover_seen_pct(void); int cover_body_cu(int); int cover_away_ms(void); int cover_away_pm(void); int cover_lost_ticks(void); int cover_hit_pct(void); int cover_pin_ms(void); int cover_pin_gap_ms(void);
int climb_kind(int, int, int, int); int climb_reach_cu(int); int climb_room_cu(void); int climb_ms(int, int); int climb_near_cu(void); int climb_deep_cu(void); int climb_far_cu(void);
int climb_catch_mu(void); int climb_hop_mu(void); int climb_again_ms(void);

#define WIDE 0.97f                       /* physics.h PLAYER_WIDTH, EYE_HEIGHT */
#define EYE 2.59f
#define KNEE 1.35f                       /* how high a wall is felt for */
#define NO_END 99.0f
#define FEEL 6.0f                        /* how far along it an end is felt for */
#define TICK_MS 16

static float cu(int v) { return (float)v * 0.01f; }
static float mu(int v) { return (float)v * 0.001f; }
static int to_cu(float v) { return (int)lrintf(v * 100.0f); }

/* a level ray, or any: 1 and how far (units) and the face, when something is there */
static int ray(float x, float y, float z, float dx, float dy, float dz, float far_, float *at, float n[3]) {
    const float o[3] = { x, y, z }, d[3] = { dx * far_, dy * far_, dz * far_ }; float t;
    if (!phys_solid_ray(o, d, &t, n)) return 0;
    if (at) *at = t * far_;
    return 1;
}
/* the same, but only a wall counts: the ground coming up at you is not something to lean on */
static int wall(float x, float y, float z, float dx, float dz, float far_, float *at, float n[3]) {
    if (!ray(x, y, z, dx, 0, dz, far_, at, n) || fabsf(n[1]) > 0.45f) return 0;
    float l = sqrtf(n[0] * n[0] + n[2] * n[2]); if (l < 0.01f) return 0;
    n[0] /= l; n[2] /= l; n[1] = 0;
    return 1;
}
/* How high what stands at (x, z) towards (dx, dz) is, over y. From the knee up, a hand's breadth at a time, till there is nothing in front; then down onto
 * it from there. up_to: no need to know more. Returns the height, up_to + 1 if it goes on */
static float height(float x, float y, float z, float dx, float dz, float to_face, float up_to) {
    float n[3], at, h = KNEE;
    for (; h <= up_to + 0.3f; h += 0.55f) if (!ray(x, y + h, z, dx, 0, dz, to_face + 0.5f, &at, n)) break;
    if (h > up_to + 0.3f) return up_to + 1.0f;
    float in = to_face + 0.4f;
    if (ray(x + dx * in, y + h, z + dz * in, 0, -1, 0, h, &at, n)) return h - at;
    return 0.0f;
}
/* how far a wall goes on from (x, z) along (tx, tz), its face at -n, gap away: to its end, or NO_END. An end that has another wall right behind it (the
 * inside of a corner) is none */
static float to_end(float x, float y, float z, float tx, float tz, float nx, float nz, float gap) {
    float n[3], at, s = 0.0f, step = 0.75f, stop = NO_END;
    if (ray(x, y + KNEE, z, tx, 0, tz, FEEL + 2.0f, &at, n) && fabsf(n[1]) < 0.45f) stop = at;
    for (; s <= FEEL; s += step) if (s > stop || !ray(x + tx * s, y + KNEE, z + tz * s, -nx, 0, -nz, gap + 1.3f, &at, n)) break;
    if (s > FEEL || s > stop) return NO_END;
    float lo = s - step, hi = s;
    for (int k = 0; k < 4; k++) { float m = 0.5f * (lo + hi); if (m > 0 && ray(x + tx * m, y + KNEE, z + tz * m, -nx, 0, -nz, gap + 1.3f, &at, n)) lo = m; else hi = m; }
    if (stop < hi + 1.6f) return NO_END;
    return hi < 0 ? 0 : hi;
}
static void ends(CoverState *c, float x, float y, float z) {
    float rx = c->nz, rz = -c->nx, gap = WIDE + cu(cover_gap_cu());          /* right, as you face it */
    c->right = to_end(x, y, z, rx, rz, c->nx, c->nz, gap); c->left = to_end(x, y, z, -rx, -rz, c->nx, c->nz, gap);
}

int cover_look(const PlayerState *p, float dx, float dz, float reach, CoverSpot *out) {
    static const float turn[7] = { 0, 0.42f, -0.42f, 0.85f, -0.85f, 1.25f, -1.25f };
    float l = sqrtf(dx * dx + dz * dz), best = 1e9f, n[3], at; memset(out, 0, sizeof *out);
    if (l < 1e-4f) return 0;
    dx /= l; dz /= l;
    for (int k = 0; k < 7; k++) {            /* straight on first; what is off to a side has to be a good deal nearer */
        float c = cosf(turn[k]), s = sinf(turn[k]), x = dx * c - dz * s, z = dx * s + dz * c;
        if (!wall(p->x, p->y + KNEE, p->z, x, z, reach + WIDE, &at, n)) continue;
        float cost = at * (1.0f + 0.9f * fabsf(turn[k]));
        if (cost >= best || n[0] * x + n[2] * z > -0.2f) continue;
        float fx = p->x + x * at, fz = p->z + z * at, sx = fx + n[0] * (WIDE + cu(cover_gap_cu())), sz = fz + n[2] * (WIDE + cu(cover_gap_cu())), m[3], b;
        float h = height(sx, p->y, sz, -n[0], -n[2], WIDE + cu(cover_gap_cu()), 5.6f);
        int kind = cover_kind(to_cu(h));
        if (!kind) continue;
        float gx = sx - p->x, gz = sz - p->z, gl = sqrtf(gx * gx + gz * gz);          /* and nothing between you and the place */
        if (gl > 0.3f && ray(p->x, p->y + KNEE, p->z, gx / gl, 0, gz / gl, gl, &b, m) && fabsf(m[1]) < 0.45f) continue;
        best = cost; out->kind = kind; out->x = sx; out->z = sz; out->nx = n[0]; out->nz = n[2]; out->top = p->y + h;
    }
    if (!out->kind) return 0;
    CoverState c; memset(&c, 0, sizeof c); c.nx = out->nx; c.nz = out->nz; ends(&c, out->x, p->y, out->z);
    out->left = c.left; out->right = c.right;
    return out->kind;
}

/* The Men's: something between p and (tx, tz). It is looked for the way he looks at you: whatever stands there with its back to you has its face to him */
int men_hide_pct(void); int men_hide_reach_cu(void); int men_hide_near_cu(void); int men_hide_again_ms(void); int men_hide_run_ms(void); int men_hide_down_ms(int); int men_hide_hurt_ms(void);
int men_hide_shots(int); int men_hide_react_ms(void); int men_hide_most_out_cu(void); int men_hide_tall_pct(void); int men_hide_blind_ups(void); int men_hide_apart_cu(void);
int cover_hide(const PlayerState *p, float tx, float tz, float reach, float at[8]) {
    static const float turn[7] = { 0, 0.5f, -0.5f, 1.0f, -1.0f, 1.6f, -1.6f }; static PlayerState q; float best = 1e9f, n[3], b, fx = tx - p->x, fz = tz - p->z, fl = sqrtf(fx * fx + fz * fz); CoverSpot s;
    if (fl < 1.0f) return 0;
    fx /= fl; fz /= fl;
    for (int from = 0; from < 4; from++) {      /* from where he is; from a few steps to either side; and from further back: then it is what he has just run past */
        float side = from == 1 ? 1.0f : from == 2 ? -1.0f : 0.0f, back = from == 3 ? 1.0f : 0.0f, leg = from ? reach * 0.5f : 0.0f, vx = (-fz * side - fx * back), vz = (fx * side - fz * back); if (best < 1e8f && from == 3) break;
        q = *p;
        if (from) {
            if (ray(p->x, p->y + KNEE, p->z, vx, 0, vz, leg + WIDE, &b, n) && fabsf(n[1]) < 0.45f) { leg = b - 2.0f * WIDE; if (leg < 5.0f) continue; }
            q.x += vx * leg; q.z += vz * leg; if (!ray(q.x, p->y + 4.0f, q.z, 0, -1, 0, 8.0f, &b, n)) continue;
            q.y = p->y + 4.0f - b;
        }
        float dx = tx - q.x, dz = tz - q.z;
        for (int k = 0; k < 7; k++) {
            float c = cosf(turn[k]), w = sinf(turn[k]); if (!cover_look(&q, dx * c - dz * w, dx * w + dz * c, reach - leg, &s)) continue;
            float ux = tx - s.x, uz = tz - s.z, l = sqrtf(ux * ux + uz * uz), run = leg + sqrtf((s.x - q.x) * (s.x - q.x) + (s.z - q.z) * (s.z - q.z)), cost = run, out = 0.0f; if (l < 1.0f) continue;
            ux /= l; uz /= l; if (s.nx * ux + s.nz * uz > (s.kind == 1 ? -0.55f : -0.35f)) continue;                 /* it has to be between them */
            if (s.kind == 2) {      /* round the end of it nearer to you, if there is one near enough */
                float to_r = s.nz * ux - s.nx * uz, end = to_r > 0 ? s.right : s.left, way = to_r > 0 ? 1.0f : -1.0f, most = (float)men_hide_most_out_cu() * 0.01f;
                if (end > 90.0f) continue;
                float along = end - 1.2f > 0 ? end - 1.2f : 0, rx = s.nz * way, rz = -s.nx * way, room = most + 0.8f;      /* he stands near the end */
                s.x += rx * along; s.z += rz * along; out = most * 0.75f;
                if (ray(s.x, q.y + KNEE, s.z, rx, 0, rz, room, &b, n) || ray(s.x, q.y + 4.5f, s.z, rx, 0, rz, room, &b, n)) continue;
                out *= way; cost = (run + along) * (float)men_hide_tall_pct() * 0.01f;
            } else {
                float in = s.right < 1.4f && s.left > 2.6f ? s.right - 1.4f : s.left < 1.4f && s.right > 2.6f ? 1.4f - s.left : 0.0f; s.x += s.nz * in; s.z -= s.nx * in;      /* all of him */
                if (!ray(s.x, q.y + 2.5f, s.z, 0, -1, 0, 7.0f, &b, n) || s.top - (q.y + 2.5f - b) < 2.6f) continue;      /* he would show over it, from where he kneels */
            }
            if (cost < best) { best = cost; at[0] = s.x; at[1] = s.z; at[2] = s.top; at[3] = s.nx; at[4] = s.nz; at[5] = out; at[6] = q.x; at[7] = q.z; }
        }
    }
    return best < 1e8f;
}
const WitnessHide *cover_for_men(void) {
    static WitnessHide h; h.find = cover_hide; h.pct = men_hide_pct(); h.again_ms = men_hide_again_ms(); h.run_ms = men_hide_run_ms(); h.react_ms = men_hide_react_ms(); h.hurt_ms = men_hide_hurt_ms(); h.blind_ups = men_hide_blind_ups();
    h.reach = cu(men_hide_reach_cu()); h.near_ = cu(men_hide_near_cu()); h.apart = cu(men_hide_apart_cu()); h.down_ms = men_hide_down_ms; h.shots = men_hide_shots; return &h;
}

void cover_let_go(PlayerState *p, unsigned int now) {
    CoverState *c = &p->cover;
    if (c->on) { c->left_it++; p->crouching = 0; }
    c->on = COVER_OFF; c->climb = 0; c->hidden = 0; c->kind = c->way = c->shot = c->outward = 0; c->out = 0.0f; c->rest_ms = now; c->lost = c->shoved = 0; c->away_ms = 0;
    c->gun[0] = c->gun[1] = c->gun[2] = c->reach[0] = c->reach[1] = c->reach[2] = 0.0f;
}
static void show(PlayerState *p) {      /* what they see of you: in the open your chest; behind it what is left of you; and out of it the head and the gun */
    CoverState *c = &p->cover; c->mark[0] = c->mark[2] = 0.0f;
    c->hidden = c->on == COVER_HELD && !c->outward && c->out * 100.0f < (float)cover_seen_pct();
    if (c->hidden || c->outward || c->on == COVER_COMING) c->mark[1] = HU(cu(cover_body_cu(c->kind)));
    else { c->mark[0] = c->gun[0]; c->mark[1] = EYE + c->gun[1]; c->mark[2] = c->gun[2]; }
}

/* ---- climbing ------------------------------------------------------------------------------------------------------------------------------------------ */
/* Is there something to climb in front, that way? Fills the way over it */
static int climb_look(PlayerState *p, float dx, float dz, int ground, CoverState *w) {
    float n[3], at = 0, face = 1e9f, nx = 0, nz = 0, reach = cu(climb_reach_cu(ground)), near_ = WIDE + cu(climb_near_cu());
    static const float feel[5] = { 1.35f, 0.5f, 2.6f, 4.2f, 6.0f };
    for (int k = 0; k < 5 && face > 1e8f; k++)
        if (wall(p->x, p->y + feel[k], p->z, dx, dz, near_ + 1.0f, &at, n) && at * -(n[0] * dx + n[2] * dz) <= near_ && n[0] * dx + n[2] * dz < -0.6f) { face = at; nx = n[0]; nz = n[2]; }
    if (face > 1e8f) return 0;
    float fx = p->x + dx * face, fz = p->z + dz * face, ix = -nx, iz = -nz;       /* where it is, and into it */
    float ox = fx + nx * WIDE, oz = fz + nz * WIDE;                                    /* against it */
    /* its top, and room up there. What is in the way on top (a car's cabin behind its boot) may be low enough to go up as well */
    float in = WIDE, h = 0, top = 0, room = cu(climb_room_cu()); int free_ = 0;
    for (int k = 0; k < 2 && !free_; k++) {
        h = height(ox, p->y - 0.8f, oz, ix, iz, in, reach + 0.8f) - 0.8f;
        if (h > reach || h <= 0.0f) return 0;
        top = p->y + h; free_ = 1;
        for (float y = 0.45f; y < room && free_; y += 1.0f) if (ray(ox, top + y, oz, ix, 0, iz, in + WIDE + 0.5f, &at, n)) { free_ = 0; if (at <= in + 0.05f || at > 3.4f) return 0; in = at; }
    }
    if (!free_) return 0;
    if (ray(p->x, p->y + KNEE, p->z, 0, 1, 0, h + room - KNEE, &at, n) || ray(ox, p->y + KNEE, oz, 0, 1, 0, h + room - KNEE, &at, n)) return 0;      /* and the way up */
    fx = ox + ix * in; fz = oz + iz * in;
    /* how thick it is, and how far down it is behind */
    float deep = 99.0f, down = 0.0f, most = cu(climb_deep_cu()) + 0.8f;
    for (float d = 0.8f; d <= most; d += 0.4f)
        if (!ray(fx + ix * d, top + 0.5f, fz + iz * d, 0, -1, 0, 1.4f, &at, n)) { deep = d; break; }
    if (deep < 98.0f) {
        float lx = fx + ix * (deep + WIDE + 0.25f), lz = fz + iz * (deep + WIDE + 0.25f), far_ = cu(climb_far_cu()) + 1.0f;
        down = ray(lx, top + 0.5f, lz, 0, -1, 0, far_ + 0.5f, &at, n) ? at - 0.5f : far_;
        if (ray(fx + ix * 0.4f, top + 0.7f, fz + iz * 0.4f, ix, 0, iz, deep + WIDE * 2.0f, &at, n) || ray(fx + ix * 0.4f, top + 2.6f, fz + iz * 0.4f, ix, 0, iz, deep + WIDE * 2.0f, &at, n)) deep = 99.0f;
    }
    int kind = climb_kind(to_cu(h), to_cu(deep > 98.0f ? 98.0f : deep), to_cu(down), ground);
    if (!kind) return 0;
    w->climb = kind; w->climb_ms = climb_ms(kind, to_cu(h)); w->climb_at = 0.0f; w->climb_yaw = atan2f(-ix, -iz) * 57.29578f;
    w->from[0] = p->x; w->from[1] = p->y; w->from[2] = p->z; w->nx = nx; w->nz = nz; w->top = top;
    if (kind == 1) {
        float d = deep + WIDE + 0.25f, y = top - 0.9f, floor_ = top - down;
        w->lip[0] = fx + ix * deep * 0.5f; w->lip[1] = top + 0.12f; w->lip[2] = fz + iz * deep * 0.5f;
        w->to[0] = fx + ix * d; w->to[1] = y < floor_ ? floor_ : y; w->to[2] = fz + iz * d;
    } else {
        w->lip[0] = ox; w->lip[1] = top + 0.05f; w->lip[2] = oz;
        w->to[0] = fx + ix * (WIDE + 0.25f); w->to[1] = top + 0.02f; w->to[2] = fz + iz * (WIDE + 0.25f);
    }
    return kind;
}
static void climb_begin(PlayerState *p, const CoverState *w, unsigned int now) {
    CoverState *c = &p->cover; if (c->on) cover_let_go(p, now);
    c->climb = w->climb; c->climb_ms = w->climb_ms; c->climb_at = 0.0f; c->climb_yaw = w->climb_yaw; c->nx = w->nx; c->nz = w->nz; c->top = w->top;
    memcpy(c->from, w->from, sizeof c->from); memcpy(c->lip, w->lip, sizeof c->lip); memcpy(c->to, w->to, sizeof c->to);
    if (w->climb == 1) c->overs++; else c->ups++;
    p->vx = p->vy = p->vz = 0.0f; p->on_ground = 0;
}
static float ease(float t) { return t * t * (3.0f - 2.0f * t); }
/* the trigger is taken from you, not let go: a bow that was drawn is let down and shoots nothing */
static void hands_off(PlayerState *p) { p->bow_pulled = 0; p->in_shoot = 0; }
static int climb_step(PlayerState *p, unsigned int now) {
    CoverState *c = &p->cover; float x0 = p->x, y0 = p->y, z0 = p->z;
    c->climb_at += (float)TICK_MS / (float)(c->climb_ms > 0 ? c->climb_ms : 1); if (c->climb_at > 1.0f) c->climb_at = 1.0f;
    float t = c->climb_at, at[3];
    if (c->climb == 1) {                      /* up, across the top, down: one swing */
        float u = t < 0.45f ? ease(t / 0.45f) : 1.0f, v = t < 0.45f ? 0.0f : (t - 0.45f) / 0.55f, along = t * (0.55f + 0.45f * t);
        at[0] = c->from[0] + (c->to[0] - c->from[0]) * along; at[2] = c->from[2] + (c->to[2] - c->from[2]) * along;
        at[1] = c->from[1] + (c->lip[1] - c->from[1]) * u + (c->to[1] - c->lip[1]) * v * v;
    } else {                                   /* up the face, then in over the edge */
        float u = t < 0.72f ? ease(t / 0.72f) : 1.0f, v = t < 0.62f ? 0.0f : ease((t - 0.62f) / 0.38f), side = t < 0.4f ? t / 0.4f : 1.0f;
        float ax = c->from[0] + (c->lip[0] - c->from[0]) * side, az = c->from[2] + (c->lip[2] - c->from[2]) * side;
        at[0] = ax + (c->to[0] - ax) * v; at[2] = az + (c->to[2] - az) * v; at[1] = c->from[1] + (c->lip[1] - c->from[1]) * u;
    }
    p->x = at[0]; p->y = at[1]; p->z = at[2]; p->on_ground = 0; p->crouching = 0;
    p->vx = p->vy = p->vz = 0.0f; hands_off(p); p->in_ability2 = 0; p->in_ability = 0;
    if (c->climb_at < 1.0f) return 2;
    if (c->climb == 1) { p->vx = -c->nx * mu(climb_hop_mu()); p->vz = -c->nz * mu(climb_hop_mu()); p->vy = -0.05f; }
    else { p->y = c->to[1]; p->on_ground = 1; p->vx = (p->x - x0) * 0.6f; p->vz = (p->z - z0) * 0.6f; }
    (void)y0; c->climb = 0; c->rest_ms = now; c->want = 0;
    return 0;
}

/* ---- behind something ------------------------------------------------------------------------------------------------------------------------------------ */
static void take(PlayerState *p, const CoverSpot *s, unsigned int now) {
    CoverState *c = &p->cover; p->vx = p->vz = 0.0f; c->on = COVER_COMING; c->kind = s->kind; c->nx = s->nx; c->nz = s->nz; c->top = s->top; c->left = s->left; c->right = s->right;
    c->hit_pct = cover_hit_pct(); c->pin_ms = cover_pin_ms(); c->pin_gap_ms = cover_pin_gap_ms();
    c->to[0] = s->x; c->to[1] = p->y; c->to[2] = s->z; c->out = 0; c->shot = 0; c->way = 0; c->outward = 0; c->want = 0; c->lost = 0; c->away_ms = 0; c->fire_ms = 0; c->rest_ms = now; c->edges_in = 0;
}
/* is there a shot from there, the way you look? (With a little to spare: you will look lower from higher up) */
static int sees(const PlayerState *p, const float r[3]) {
    float n[3], at, a = p->yaw * 0.0174533f, b = p->pitch * 0.0174533f, c = cosf(b); return !ray(p->x + r[0], p->y + EYE + r[1] - 0.3f, p->z + r[2], -sinf(a) * c, sinf(b), -cosf(a) * c, 8.0f, &at, n) || n[1] > 0.45f;
}
/* where the gun is when you come out this way: round an end, or over the top, standing as tall as what is behind it needs. 0: something is in the way there.
 * clear: whether there is a shot from it */
static int hold_out(const PlayerState *p, int way, float r[3], int *clear) {
    const CoverState *c = &p->cover; float n[3], at, rx = c->nz, rz = -c->nx; r[0] = r[1] = r[2] = 0; *clear = 0;
    if (way == 2) {
        float up = c->top - p->y + cu(cover_rise_cu()), h = fminf(cu(cover_stand_cu(to_cu(c->top - p->y))), up > EYE ? up : EYE), most = cu(cover_stand_cu(9999));
        for (r[1] = h - EYE; !(*clear = sees(p, r)) && r[1] + EYE < most - 0.01f;) r[1] = fminf(r[1] + 0.5f, most - EYE);
        if (!*clear) r[1] = h - EYE;
    } else if (way) {
        float out = (way < 0 ? c->left : c->right) + cu(cover_lean_cu()); if (out > cu(cover_most_out_cu())) return 0;
        r[1] = fminf(cu(cover_lean_up_cu(c->kind)), EYE) - EYE;      /* round an end: from where his eyes are */
        if (ray(p->x, p->y + EYE + r[1], p->z, rx * (float)way, 0, rz * (float)way, out + 0.4f, &at, n)) { r[1] = 0; return 0; }
        r[0] = rx * (float)way * out; r[2] = rz * (float)way * out; *clear = sees(p, r);
    }
    return way;
}
/* the rules' way out, if it is one. Something low that is no use that way (a car's boot with its cabin behind it, an end you look away from) has others */
static int way_out(PlayerState *p, int way) {
    CoverState *c = &p->cover; int ok, was = way; way = hold_out(p, way, c->reach, &ok);
    if (ok || c->kind != 1) return way;
    int other[3] = { 2, c->left < c->right ? -1 : 1, c->left < c->right ? 1 : -1 };
    for (int k = 0; k < 3; k++) { float r[3]; if (other[k] == was) continue; if (hold_out(p, other[k], r, &ok) && ok) { memcpy(c->reach, r, sizeof r); return other[k]; } }
    return way;
}
static int behind(PlayerState *p, float wx, float wz, float push, unsigned int now) {
    CoverState *c = &p->cover; float n[3], at, gap = WIDE + cu(cover_gap_cu()), rx = c->nz, rz = -c->nx, yr = p->yaw * 0.0174533f, lx = -sinf(yr), lz = -cosf(yr);
    if (c->on == COVER_COMING) {
        float dx = c->to[0] - p->x, dz = c->to[2] - p->z, d = sqrtf(dx * dx + dz * dz), v = mu(cover_snap_mu());
        p->crouching = c->kind == 1; p->vx = p->vz = 0.0f; hands_off(p); p->in_ability2 = 0; p->in_ability = 0;
        if (d <= v + 0.02f) { p->x = c->to[0]; p->z = c->to[2]; c->on = COVER_HELD; c->took++; }
        else { p->x += dx / d * v; p->z += dz / d * v; }
        if (now - c->rest_ms > 700u) cover_let_go(p, now);                  /* something is in the way */
        show(p);
        return 1;
    }
    /* pushing off it */
    float along = (wx * rx + wz * rz) * push, away = (wx * c->nx + wz * c->nz) * push;
    if (away * 1000.0f > (float)cover_away_pm() && c->shot != 2) {
        if (!c->away_ms) c->away_ms = now ? now : 1u;
        if (now - c->away_ms >= (unsigned)cover_away_ms()) { cover_let_go(p, now); return 0; }
    } else c->away_ms = 0;
    /* the way you look, the way out, and what the trigger does */
    c->outward = lx * c->nx + lz * c->nz > (c->outward ? 0.05f : 0.2f);
    int look = (int)((lx * rx + lz * rz) * 1000.0f), was = c->way;
    int way = c->outward ? 0 : cover_side(c->kind, to_cu(c->left > 98 ? NO_END : c->left), to_cu(c->right > 98 ? NO_END : c->right), look, was);
    if (c->outward) { c->way = 0; c->reach[0] = c->reach[1] = c->reach[2] = 0; }
    else if (c->shot != 2 || !was) c->way = way_out(p, way); else { float r[3]; int ok; if (hold_out(p, was, r, &ok)) memcpy(c->reach, r, sizeof r); }      /* once out, it stays the way you went */
    if (p->in_shoot && !c->fire_ms) c->fire_ms = now ? now : 1u;
    if (!p->in_shoot) c->fire_ms = 0;
    if (c->outward) { c->shot = 0; p->in_ability2 = 0; }
    else {
        int bow = p->current_weapon == WPN_BOW;      /* nobody shoots one blind: to pull it is to come out */
        c->shot = cover_shot(c->way, p->in_ability2 > 0 || (bow && p->in_shoot > 0), p->in_shoot > 0, c->fire_ms ? (int)(now - c->fire_ms) : 0, c->thumb);
        if (p->in_shoot && (!c->shot || (c->shot == 2 && c->out < 0.8f))) hands_off(p);
        if (!bow || c->shot != 2 || c->out < 0.8f) p->in_ability2 = 0;      /* (out there it is half drawn, and held) */
    }
    c->wide = mu(cover_blind_pm());
    float step = (float)TICK_MS / (float)(c->shot == 2 ? cover_out_ms() : cover_in_ms());
    c->out += c->shot == 2 ? step : -step; c->out = c->out < 0 ? 0 : c->out > 1 ? 1 : c->out;
    float k = c->shot == 1 ? 1.0f : ease(c->out);
    for (int i = 0; i < 3; i++) c->gun[i] = c->reach[i] * k;
    /* along it, and no further than its ends */
    float v = 0.0f; if (fabsf(along) > 0.25f) v = along * mu(cover_walk_mu(c->kind, c->shot == 2 || c->out > 0.4f));
    if (v > 0 && c->right < 98 && v > c->right - cu(cover_keep_cu())) v = fmaxf(0.0f, c->right - cu(cover_keep_cu()));
    if (v < 0 && c->left < 98 && -v > c->left - cu(cover_keep_cu())) v = -fmaxf(0.0f, c->left - cu(cover_keep_cu()));
    if (v != 0.0f) { float d = v > 0 ? WIDE : -WIDE; if (!ray(p->x + rx * d, p->y + 0.8f, p->z + rz * d, 0, -1, 0, 3.4f, &at, n)) v = 0.0f; }      /* and not off a roof */
    float x = p->x + rx * v, z = p->z + rz * v;
    if (v != 0.0f && wall(p->x, p->y + KNEE, p->z, rx * (v > 0 ? 1.0f : -1.0f), rz * (v > 0 ? 1.0f : -1.0f), WIDE + fabsf(v) + 0.05f, &at, n)) { v = 0; x = p->x; z = p->z; }      /* the inside of a corner */
    /* it is still there, and you keep your back to it */
    if (wall(x, p->y + KNEE, z, -c->nx, -c->nz, gap + 1.6f, &at, n) && n[0] * c->nx + n[2] * c->nz > 0.7f) {
        c->lost = 0;
        float fx = x - c->nx * at, fz = z - c->nz * at;
        if (n[0] * c->nx + n[2] * c->nz < 0.9995f) c->edges_in = 0;
        c->nx = n[0]; c->nz = n[2]; x = fx + n[0] * gap; z = fz + n[2] * gap;
    } else if (++c->lost > cover_lost_ticks()) { cover_let_go(p, now); return 0; }
    p->x = x; p->z = z; p->vx = p->vz = 0.0f;
    if (c->left < 98) c->left += v;
    if (c->right < 98) c->right -= v;
    if (--c->edges_in <= 0 || (v != 0.0f && c->edges_in > 6)) {          /* how far it goes on, and how high it is here: seldom, or walking along it */
        c->edges_in = 24; ends(c, p->x, p->y, p->z);
        float h = height(p->x, p->y, p->z, -c->nx, -c->nz, gap, 5.6f); int kind = cover_kind(to_cu(h));
        if (kind && kind != c->kind && c->shot == 2) kind = c->kind;
        if (kind) { c->kind = kind; c->top = p->y + h; } else { cover_let_go(p, now); return 0; }
    }
    p->crouching = c->kind == 1 && !(c->shot == 2 && c->way == 2);
    show(p);
    return 1;
}

int cover_tick(PlayerState *p, unsigned int now) {
    CoverState *c = &p->cover; int key = p->in_cover > 0, jump = p->in_jump > 0, key_now = key && !c->key_was, jump_now = jump && !c->jump_was; CoverState w; CoverSpot s;
    c->key_was = key; c->jump_was = jump;
    if (!c->can || (c->on && p->swims > 1) || p->state != STATE_ALIVE || p->in_vehicle) { if (c->on || c->climb) cover_let_go(p, now); c->want = 0; c->near_kind = c->near_climb = 0; return 0; }
    if (c->on || c->climb) {      /* somebody threw us, or put us somewhere else */
        float dx = p->x - c->px, dy = p->y - c->py, dz = p->z - c->pz, v = p->vx * p->vx + p->vz * p->vz;
        if (dx * dx + dy * dy + dz * dz > 9.0f || v > 0.5f || p->vy > 0.3f) cover_let_go(p, now);
        c->shoved = c->on == COVER_HELD && (dx * dx + dz * dz > 0.0016f || !p->on_ground) ? c->shoved + 1 : 0;      /* there is something else in this place, or nothing under it */
        if (c->shoved > 5) cover_let_go(p, now);
    }
    if (c->climb) { int r = climb_step(p, now); c->px = p->x; c->py = p->y; c->pz = p->z; return r; }
    float yr = p->yaw * 0.0174533f, fx = -sinf(yr), fz = -cosf(yr), rx = cosf(yr), rz = -sinf(yr);
    float wx = fx * p->in_fwd + rx * p->in_strafe, wz = fz * p->in_fwd + rz * p->in_strafe, push = sqrtf(wx * wx + wz * wz);
    if (push > 0.05f) { wx /= push; wz /= push; if (push > 1.0f) push = 1.0f; } else { wx = fx; wz = fz; push = 0.0f; }
    if (c->on) {
        if (key_now && c->on == COVER_HELD) { cover_let_go(p, now); return 0; }
        if (jump_now && c->on == COVER_HELD) {      /* over it, or up it; pushing away from it, a jump like any other */
            float in = -(wx * c->nx + wz * c->nz);
            if ((push < 0.2f || in > -0.3f) && climb_look(p, -c->nx, -c->nz, 1, &w)) { climb_begin(p, &w, now); c->px = p->x; c->py = p->y; c->pz = p->z; return 2; }
            cover_let_go(p, now); return 0;
        }
        int r = behind(p, wx, wz, push, now); c->px = p->x; c->py = p->y; c->pz = p->z;
        if (r) p->in_jump = 0;
        return r;
    }
    /* the jump key and a way to go: over it, or up it. In the air the hand waits for the top of the jump */
    int up = p->on_ground || now - c->dry_ms < 90u; if (p->on_ground) c->dry_ms = now;
    if (jump && push > 0.3f && p->dash_timer <= 0 && now - c->rest_ms > (unsigned)climb_again_ms()) {
        float catch_ = mu(climb_catch_mu()); int ready = up ? jump_now : p->vy < catch_ && p->vy > -3.0f * catch_;
        if (ready && climb_look(p, wx, wz, up, &w)) { climb_begin(p, &w, now); c->px = p->x; c->py = p->y; c->pz = p->z; return 2; }
    }
    /* the cover key: the nearest that way, else the nearest at all; held down, it takes the first that comes while you run */
    if (key_now) c->want = 1;
    if (!key) c->want = 0;
    if (c->want && p->swims < 2 && fabsf(p->vy) < 0.6f) {
        int got = cover_look(p, wx, wz, cu(cover_reach_cu()), &s);
        if (!got && key_now) for (int k = 1; k < 4 && !got; k++) { float a = (float)k * 1.5707963f, ca = cosf(a), sa = sinf(a); got = cover_look(p, wx * ca - wz * sa, wx * sa + wz * ca, cu(cover_reach_cu()) * 0.7f, &s); }
        if (got) { take(p, &s, now); c->px = p->x; c->py = p->y; c->pz = p->z; return 1; }
    }
    if (--c->look_in <= 0) {      /* what there is, for whoever draws the prompt */
        c->look_in = 7; c->near_kind = p->swims < 2 && p->on_ground ? cover_look(p, wx, wz, cu(cover_reach_cu()) * 0.7f, &s) : 0;
        c->near_climb = c->near_kind || !p->on_ground ? climb_look(p, wx, wz, p->on_ground, &w) : 0;
    }
    return 0;
}

/* ---- the run --------------------------------------------------------------------------------------------------------------------------------------------- */
int run_pm(void); int run_ms(void); int run_rest_ms(void); int run_again_pct(void); int run_fwd_pm(void); int run_hit_pct(void);
float cover_run(PlayerState *p, float fwd, int busy) {
    CoverState *c = &p->cover; int able = c->can && p->state == STATE_ALIVE && !p->in_vehicle && !p->swims && !c->on && !c->climb && p->dash_timer <= 0, want = able && p->in_boost && !busy && fwd * 1000.0f > (float)run_fwd_pm();
    if (want && !c->running && p->on_ground && c->spent * 100.0f <= (float)(100 - run_again_pct())) { c->running = 1; c->runs++; c->run_hit_pct = run_hit_pct(); }
    if (!want || c->spent >= 1.0f) c->running = 0;
    c->spent += c->running ? (float)TICK_MS / (float)run_ms() : -(float)TICK_MS / (float)run_rest_ms(); c->spent = c->spent < 0 ? 0 : c->spent > 1 ? 1 : c->spent;
    return c->running ? mu(run_pm()) : 1.0f;
}
