/* bigo_hound.c -- see bigo_hound.h. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "../world/bigo_ground.h"
#include "../world/bigo_isles.h"
#include "../world/bigo_water.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* PARENA, generated into bigo_hound_rules.c */
int hound_scale_pct(void); int hound_clock_pct(void); int hound_most(void); int hound_squad(int, int); int hound_guards(void); int hound_gap_ms(void); int hound_come_u(void);
int hound_hp(int); int hound_xp(int); int hound_flow(void); int hound_cash(int); int hound_nose_u(int); int hound_track_ms(void); int hound_far_u(void);
int hound_act(int level, int knows, int track_ms, int circling, int wet, int guard); int hound_pace(int act, int dist); int hound_turn_pct(void);
int hound_leap_min_u(void); int hound_leap_max_u(void); int hound_leap_gap_ms(int); int hound_leap_aim_deg(void); int hound_bite_u(void); int hound_bite_gap_ms(void);
int hound_bite(int); int hound_leap_bite(int); int hound_ally_bite(void); int hound_grip_ms(void); int hound_circle_ms(int); int hound_circle_u(void); int hound_under_u(void); int hound_leap_first_ms(void); int hound_bark_gap_ms(void);
int hound_shove_pct(int); int hound_shove_most(void); int hound_part_pct(int); int hound_soft_pct(void); int hound_leg_left(int); int hound_lame_pct(void); int hound_wreck_ms(void); int hound_cold_pct(void);

#define RAD 0.0174533f
#define WEIGHT 75.0f       /* kg, near enough; the robot's own file has it to the gram */
#define WIDE 1.15f         /* u: half of it across, for walls */
#define TALL 3.0f

static GQuadKit g_kit;
static int g_kit_tried;
static int g_kept_in;
void bigo_hounds_keep_in(int on) { g_kept_in = on; }
int bigo_hounds_ready(void) {
    if (g_kept_in) return 0;
    if (!g_kit_tried) {
        const char *dir = getenv("SHANKPIT_ROBOT_DOG");      /* another set of policies to look at */
        g_kit_tried = 1;
        if (!gquad_kit_load(&g_kit, dir ? dir : "assets/goldenband/robot_dog")) fprintf(stderr, "[hound] no robot dog in %s: The Men come without\n", dir ? dir : "assets/goldenband/robot_dog");
    }
    return g_kit.ready;
}
float bigo_hound_scale(void) { return (float)hound_scale_pct() * 0.01f; }

static float len2(float x, float z) { return sqrtf(x * x + z * z); }
static float wrap(float a) { while (a > 180.0f) a -= 360.0f; while (a < -180.0f) a += 360.0f; return a; }
static int until(unsigned t, unsigned now) { return (int)(t - now); }
static unsigned h32(unsigned v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

int bigo_hounds_alive(const BigoHounds *h) { int n = 0; for (int k = 0; k < BIGO_HOUNDS_MAX; k++) n += h->dog[k].state == BIGO_HOUND_LIVE; return n; }
BigoHound *bigo_hound_of(BigoHounds *h, int slot) { for (int k = 0; k < BIGO_HOUNDS_MAX; k++) if (slot > 0 && h->dog[k].state == BIGO_HOUND_LIVE && h->dog[k].slot == slot) return &h->dog[k]; return NULL; }

/* ---- the robot's world and the city's: x ahead, y left, z up in metres; the city's z runs the other way, and its up is y ---------------- */
void bigo_hound_links(const BigoHoundPose *p, BigoHoundLink out[GQUAD_LINKS]) {
    static GQuad g;
    const float S = bigo_hound_scale();
    memset(g.s, 0, sizeof g.s);
    g.s[3] = p->qx; g.s[4] = p->qy; g.s[5] = p->qz; g.s[6] = p->qw;
    memcpy(g.s + 13, p->q, sizeof p->q);
    gquad_look(&g_kit, &g);
    for (int l = 0; l < GQUAD_LINKS; l++) {
        double o[3], a[9];
        gquad_link(&g, l, o, a);
        out[l].o[0] = p->x + (float)o[0] * S; out[l].o[1] = p->y + (float)o[2] * S; out[l].o[2] = p->z - (float)o[1] * S;
        for (int c = 0; c < 3; c++) {
            float *t = c == 0 ? out[l].x : c == 1 ? out[l].y : out[l].z;
            t[0] = (float)a[c * 3]; t[1] = (float)a[c * 3 + 2]; t[2] = -(float)a[c * 3 + 1];
        }
    }
}

/* the ground as the robot feels it. One slope for all four feet (a kerb is a step, not a hill), each foot's own height */
typedef struct { const BigoCity *c; const BigoHound *d; float S, y, n[3]; int have; } Feel;
static float floor_at(const BigoCity *c, float x, float z, float y) {
    float deck;
    if (!c || !c->built) return 0.0f;
    if (bigo_highway_deck(c, x, z, &deck) && y > deck - 6.0f) return deck;
    return bigo_city_ground_y(c, x, z);
}
static void feel(void *ctx, double rx, double ry, double *rz, double n[3]) {
    Feel *f = ctx;
    float x = f->d->ax + (float)rx * f->S, z = f->d->az - (float)ry * f->S;
    if (!f->have) {
        const float w = 1.7f; float cx = f->d->ax + f->d->body.s[0] * f->S, cz = f->d->az - f->d->body.s[1] * f->S;
        float gx = clampf((floor_at(f->c, cx + w, cz, f->y) - floor_at(f->c, cx - w, cz, f->y)) / (2 * w), -0.5f, 0.5f), gz = clampf((floor_at(f->c, cx, cz + w, f->y) - floor_at(f->c, cx, cz - w, f->y)) / (2 * w), -0.5f, 0.5f);
        if (fabsf(gx) < 0.03f) gx = 0;      /* camber and kerbs: level */
        if (fabsf(gz) < 0.03f) gz = 0;
        float l = sqrtf(1 + gx * gx + gz * gz);
        f->n[0] = -gx / l; f->n[1] = gz / l; f->n[2] = 1 / l; f->have = 1;
    }
    *rz = floor_at(f->c, x, z, f->y) / f->S;
    for (int i = 0; i < 3; i++) n[i] = f->n[i];
}

static void snap(const BigoHound *d, float out[19]) { const float *s = d->body.s; out[0] = d->ax + s[0] * bigo_hound_scale(); out[1] = s[2] * bigo_hound_scale(); out[2] = d->az - s[1] * bigo_hound_scale(); memcpy(out + 3, s + 3, 16); memcpy(out + 7, s + 13, 48); }
/* what is seen: between the last step of its clock and this one */
static void show(BigoHound *d) {
    float b[19], t = (float)d->acc, dot = 0, l = 0, q[4];
    snap(d, b);
    t = clampf(t, 0, 1);
    for (int i = 0; i < 4; i++) dot += d->was[3 + i] * b[3 + i];
    for (int i = 0; i < 4; i++) { q[i] = d->was[3 + i] * (dot < 0 ? -1.0f : 1.0f) * (1 - t) + b[3 + i] * t; l += q[i] * q[i]; }
    l = 1.0f / sqrtf(l > 1e-9f ? l : 1.0f);
    if (q[0] * d->at.qx + q[1] * d->at.qy + q[2] * d->at.qz + q[3] * d->at.qw < 0) l = -l;      /* the same turn either way round; the tape goes from one to the next */
    d->at.x = d->was[0] + (b[0] - d->was[0]) * t; d->at.y = d->was[1] + (b[1] - d->was[1]) * t; d->at.z = d->was[2] + (b[2] - d->was[2]) * t;
    d->at.qx = q[0] * l; d->at.qy = q[1] * l; d->at.qz = q[2] * l; d->at.qw = q[3] * l;
    for (int j = 0; j < 12; j++) d->at.q[j] = d->was[7 + j] + (b[7 + j] - d->was[7 + j]) * t;
}

/* ---- its shape, for a shot -------------------------------------------------------------------------------------------------------------- */
/* a ray against a bar from a to b, so thick */
static int bar(const float *a, const float *b, float r, const float *o, const float *d, float *at) {
    float u[3], w[3], uu = 0, ud = 0, uw = 0, dw = 0;
    for (int i = 0; i < 3; i++) { u[i] = b[i] - a[i]; w[i] = o[i] - a[i]; uu += u[i] * u[i]; ud += u[i] * d[i]; uw += u[i] * w[i]; dw += d[i] * w[i]; }
    float den = uu - ud * ud, s = den > 1e-6f ? (uw - ud * dw) / den : 0.5f, t, m = 0;
    s = clampf(s, 0, 1); t = s * ud - dw;
    if (t < 0) return 0;
    for (int i = 0; i < 3; i++) { float e = w[i] + d[i] * t - u[i] * s; m += e * e; }
    if (m > r * r) return 0;
    t -= sqrtf(r * r - m); if (t < 0) t = 0;
    if (t >= *at) return 0;
    *at = t; return 1;
}
static void on(const BigoHoundLink *l, float x, float y, float z, float *p) { for (int i = 0; i < 3; i++) p[i] = l->o[i] + l->x[i] * x + l->y[i] * y + l->z[i] * z; }
int bigo_hound_ray(const BigoHound *d, float ox, float oy, float oz, float dx, float dy, float dz, float most, float *dist) {
    if (d->state != BIGO_HOUND_LIVE) return 0;
    float o[3] = { ox, oy, oz }, r[3] = { dx, dy, dz }, a[3], b[3], at = most, S = bigo_hound_scale();
    float mx = d->at.x - ox, my = d->at.y - oy, mz = d->at.z - oz, along = mx * dx + my * dy + mz * dz;
    if (along < -5.0f || mx * mx + my * my + mz * mz - along * along > 36.0f) return 0;      /* nowhere near */
    BigoHoundLink l[GQUAD_LINKS]; bigo_hound_links(&d->at, l);
    int hit = 0;
    on(&l[0], -0.36f * S, 0, 0.02f * S, a); on(&l[0], 0.30f * S, 0, 0.02f * S, b); if (bar(a, b, 0.17f * S, o, r, &at)) hit = 1;
    on(&l[0], 0.42f * S, 0, 0.10f * S, a); on(&l[0], 0.66f * S, 0, 0.12f * S, b); if (bar(a, b, 0.12f * S, o, r, &at)) hit = 2;
    for (int k = 0; k < 4; k++) {
        const BigoHoundLink *t = &l[k * 3 + 2], *c = &l[k * 3 + 3];
        on(t, 0, 0, 0, a); on(c, 0, 0, 0, b); if (bar(a, b, 0.075f * S, o, r, &at)) hit = 3 + k;
        on(c, 0, 0, 0, a); on(c, 0, 0, -0.35f * S, b); if (bar(a, b, 0.05f * S, o, r, &at)) hit = 3 + k;
    }
    if (hit && dist) *dist = at;
    return hit;
}

/* ---- coming and going ------------------------------------------------------------------------------------------------------------------- */
static void put_slot(const BigoHound *d, ServerState *s) {
    PlayerState *p = &s->players[d->slot];
    p->x = d->at.x; p->z = d->at.z; p->y = d->at.y - 1.9f; if (p->y < d->ground_y - 0.5f) p->y = d->ground_y - 0.5f;
    p->yaw = d->yaw; p->pitch = 0; p->vx = p->vy = p->vz = 0; p->in_fwd = p->in_strafe = 0; p->on_ground = 1; p->body_scale = -1.0f;
}
static int put_down(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, int guard, unsigned now) {
    BigoHounds *h = &r->hounds; BigoHound *d = NULL;
    for (int pass = 0; pass < 2 && !d; pass++) for (int k = 0; k < BIGO_HOUNDS_MAX && !d; k++) if (h->dog[k].state == (pass ? BIGO_HOUND_WRECK : BIGO_HOUND_NONE)) d = &h->dog[k];
    if (!d || !bigo_hounds_ready()) return 0;
    float y = floor_at(city, x, z, s->players[0].y);
    int slot = witness_ai_spawn_hound(s, x, y, z);
    if (slot <= 0) return 0;
    memset(d, 0, sizeof *d);
    const float S = bigo_hound_scale(); int lv = r->men_level > 0 ? r->men_level : 1;
    d->state = BIGO_HOUND_LIVE; d->slot = slot; d->guard = guard; d->ax = x; d->az = z; d->ground_y = y; d->yaw = d->head = yaw;
    d->side = h32(r->seed ^ (unsigned)h->came * 77u) & 1u ? 1 : -1; d->hit_part = -1; d->came_ms = d->stuck_ms = now; d->stuck_x = x; d->stuck_z = z;
    d->knows_ms = now - 60000u; d->leap_at_ms = now + (unsigned)hound_leap_first_ms(); d->bite_at_ms = now + 800u; d->bark_at_ms = now + 600u + h32(r->seed ^ now) % 900u;
    for (int k = 0; k < 4; k++) d->leg_left[k] = 100;
    gquad_place(&g_kit, &d->body, 0, 0, y / S, (yaw - 90.0f) * RAD);
    gquad_kit_vary(&g_kit, d->model, 1, 1, 1);
    snap(d, d->was); show(d);
    PlayerState *p = &s->players[slot];
    p->health = p->health_max = d->hp = d->max_hp = d->last_hp = hound_hp(lv); p->shield = 0;
    put_slot(d, s);
    h->came++;
    return 1;
}
/* a place in the street, about so far from you and out of your sight if there is one */
static int corner(const ServerState *s, const BigoCity *city, unsigned roll, float m, float *x, float *z) {
    const PlayerState *h = &s->players[0]; float y, back = atan2f(sinf(h->yaw * RAD), cosf(h->yaw * RAD)) / RAD;
    for (int t = 0; t < 30; t++) {
        float a = (back + (float)(h32(roll + (unsigned)t * 31u) % 360u) * (t < 15 ? 0.6f : 1.0f) - (t < 15 ? 108.0f : 180.0f)) * RAD, q = m * (t < 20 ? 1.0f : 0.6f), px = h->x + sinf(a) * q, pz = h->z + cosf(a) * q;
        if (!city || !city->built) { *x = px; *z = pz; return 1; }
        if (!bigo_city_stand_y(city, px, pz, &y) || !bigo_city_stand_y(city, px + 4, pz, &y) || !bigo_city_stand_y(city, px - 4, pz, &y) || !bigo_city_stand_y(city, px, pz + 4, &y) || !bigo_city_stand_y(city, px, pz - 4, &y)) continue;
        if (fabsf(floor_at(city, px, pz, h->y) - h->y) > 30.0f || !bigo_sea_dry(city, px, pz)) continue;
        *x = px; *z = pz; return 1;
    }
    return 0;
}
static void go(BigoHound *d, ServerState *s) { if (d->slot) witness_ai_despawn_body(s, d->slot); d->slot = 0; d->state = BIGO_HOUND_NONE; }
static void scrap(BigoRun *r, ServerState *s, BigoHound *d, unsigned now) {
    PlayerState *p = &s->players[d->slot];
    int yours = !witness_ai_killed_by_ai(d->slot) && !r->cars.not_yours[d->slot];
    bigo_run_lump(r, s, 4, 0, p->x, d->ground_y, p->z, now);
    bigo_run_fx(r, BIGO_FX_SPLAT, d->at.x, d->at.y - 1.0f, d->at.z, 3.0f, 0, 0, 2.4f, now, 700u);
    if (yours) {
        r->kills++; bigo_run_pay(r, hound_xp(r->men_level), hound_flow());
        if (r->story.on) bigo_story_earn(r, hound_cash(r->story.stars), now);
    }
    r->hounds.killed++;
    witness_ai_despawn_body(s, d->slot);
    d->slot = 0; d->state = BIGO_HOUND_WRECK; d->dead_ms = now ? now : 1u; d->hp = 0; d->jaw = 0;
    gquad_limp(&d->body);
}

/* ---- what is done to it ----------------------------------------------------------------------------------------------------------------- */
static void blow(BigoHound *d, float dx, float dy, float dz, float ns, int part) {
    const float *b = d->body.s; float l = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-4f;
    double J[3] = { dx / l * ns, -dz / l * ns, dy / l * ns }, at[3] = { b[0], b[1], b[2] }, pos[3], ax[9];
    if (part == 1) { gquad_link(&d->body, 0, pos, ax); for (int i = 0; i < 3; i++) at[i] = pos[i] + ax[i] * 0.45 + ax[6 + i] * 0.08; }
    else if (part >= 2) { gquad_link(&d->body, (part - 2) * 3 + 2, pos, ax); for (int i = 0; i < 3; i++) at[i] = pos[i] - 0.4 * (pos[i] - b[i]); }
    gquad_shove(&g_kit, &d->body, J, at);
}
static void hits(BigoRun *r, ServerState *s, BigoHound *d, unsigned now) {
    PlayerState *p = &s->players[d->slot]; const PlayerState *h = &s->players[0];
    int took = d->last_hp - p->health, part = d->hit_part;
    d->hit_part = -1;
    if (p->vx * p->vx + p->vz * p->vz > 0.0004f || p->vy > 0.05f) {      /* a blast has thrown it */
        float m = clampf(len2(p->vx, p->vz) * 170.0f, 0, 330.0f);
        blow(d, p->vx, len2(p->vx, p->vz) * 0.5f, p->vz, m, 0); d->fast_ms = 1;
    }
    if (took <= 0) { d->last_hp = p->health; return; }
    d->hurt_ms = now; d->hurts++;
    int soft = d->body.skill == GQUAD_RISE || d->body.up < 0.3, real = took * hound_part_pct(part < 0 ? 0 : part) / 100 * (soft ? hound_soft_pct() : 100) / 100;
    if (real < 1) real = 1;
    if (part >= 2) {
        int leg = part - 2;
        d->leg_taken[leg] += took; d->leg_left[leg] = hound_leg_left(d->leg_taken[leg]);
        gquad_leg_left(&g_kit, d->model, leg, d->leg_left[leg] * 0.01);
    }
    p->health = d->last_hp - real;
    float vx = h->in_vehicle ? h->vx * 3.0f : 0, vz = h->in_vehicle ? h->vz * 3.0f : 0, dx = p->x - h->x, dz = p->z - h->z, l = len2(dx, dz) + 0.01f;
    blow(d, dx / l + vx, 0.12f, dz / l + vz, clampf((float)(took * hound_shove_pct(h->in_vehicle || took >= 100)) * 0.01f, 8.0f, (float)hound_shove_most()), part < 0 ? 0 : part);
    if (p->health > 0) p->state = STATE_ALIVE;
    d->hp = d->last_hp = p->health;
    if (d->guard) d->knows_ms = now;
}

/* ---- where it wants to go --------------------------------------------------------------------------------------------------------------- */
static int shut(const BigoCity *c, const BigoHound *d, float deg, float m) {      /* a wall that way, or the sea */
    static PlayerState eye; float px = d->at.x + sinf(deg * RAD) * m, pz = d->at.z + cosf(deg * RAD) * m;
    eye.x = d->at.x; eye.y = d->ground_y; eye.z = d->at.z;
    if (witness_ai_wall_ahead(&eye, deg, m)) return 1;
    return c && c->built && !bigo_sea_dry(c, px, pz) && bigo_sea_dry(c, d->at.x, d->at.z);
}
static float way(BigoHound *d, const BigoCity *c, float tx, float tz, unsigned now) {
    static const float turn[7] = { 0, 25, 48, 74, 100, 128, 160 };
    float dx = tx - d->at.x, dz = tz - d->at.z, m = len2(dx, dz), wx, wz;
    if (until(d->look_ms, now) > 0) return d->head;
    d->look_ms = now + 110u;
    if (m > 14.0f && c && c->built && bigo_city_route(c, d->at.x, d->at.y, d->at.z, tx, 1e9f, tz, &wx, &wz) && len2(wx - d->at.x, wz - d->at.z) > 3.0f) { dx = wx - d->at.x; dz = wz - d->at.z; }
    float want = atan2f(dx, dz) / RAD, probe = clampf(m, 3.0f, 9.0f);
    for (int t = 0; t < 7; t++) {
        if (!shut(c, d, want + turn[t] * (float)d->side, probe)) return want + turn[t] * (float)d->side;
        if (t && !shut(c, d, want - turn[t] * (float)d->side, probe)) return want - turn[t] * (float)d->side;
    }
    return want + 180.0f;
}

/* its teeth: whoever is in front of them. 1 if it was you */
static int teeth(BigoRun *r, ServerState *s, BigoHound *d, float reach, int amount, float shove, unsigned now) {
    PlayerState *h = &s->players[0]; float fx = sinf(d->yaw * RAD), fz = cosf(d->yaw * RAD), nx = d->at.x + fx * 1.6f, nz = d->at.z + fz * 1.6f;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) { BigoClone *c = &r->clones[k]; if (c->active && len2(c->x - nx, c->z - nz) < reach) { c->hp -= hound_ally_bite(); d->bites++; d->bite_ms = now; break; } }
    float dx = h->x - nx, dz = h->z - nz;
    if (h->state == STATE_DEAD || h->health <= 0 || len2(dx, dz) > reach || fabsf(h->y - (d->at.y - 1.9f)) > 4.5f || (dx * fx + dz * fz < -0.5f && len2(dx, dz) > 1.5f)) return 0;
    d->bites++; d->bite_ms = now;
    if (r->will_until_ms && until(r->will_until_ms, now) > 0) return 1;
    if (h->in_vehicle) amount = (amount + 1) / 2;
    witness_ai_hurt_hero(s, amount, h->x - d->at.x, h->z - d->at.z, now); r->hound_hit_ms = now;
    if (!h->in_vehicle) { float l = len2(h->x - d->at.x, h->z - d->at.z) + 0.01f; h->vx += (h->x - d->at.x) / l * shove; h->vz += (h->z - d->at.z) / l * shove; }
    return 1;
}

static void think(BigoRun *r, ServerState *s, const BigoCity *city, BigoHound *d, unsigned now) {
    PlayerState *h = &s->players[0]; BigoHounds *all = &r->hounds;
    int story = r->story.on, lv = r->men_level, you = h->state != STATE_DEAD && h->health > 0, wet = r->sea.swims || (h->in_vehicle && h->vehicle_type == VEH_BUGGY && !bigo_sea_dry(city, h->x, h->z));
    float dx = h->x - d->at.x, dz = h->z - d->at.z, m = len2(dx, dz), nose = (float)hound_nose_u(wet ? 2 : h->in_vehicle ? 1 : 0);
    if (!city || !city->built) wet = 0;
    int knows = you && (story ? (lv > 0 || d->guard) && (m < nose || (lv > 0 && !r->story.blind && m < 150.0f)) : lv > 0 || m < nose);
    if (knows) {
        if (story && m < nose && !wet) {
            all->scent = 1;
            if (d->guard && r->story.stars < 2) { bigo_story_wanted(r, h->x, h->y, h->z, 2, now); bigo_run_toast(r, now, "THEIR DOGS HAVE YOUR SCENT"); }
            else if (r->story.blind && !(all->said & 2)) { all->said |= 2; bigo_run_toast(r, now, "A DOG HAS YOUR SCENT: WATER TAKES IT AWAY"); }
        }
        d->knows_ms = now; d->last_x = h->x; d->last_z = h->z;
    } else if (story && lv > 0 && now - d->knows_ms > 3000u && !r->story.blind) { d->last_x = r->story.last_x; d->last_z = r->story.last_z; }
    d->act = hound_act(lv, knows, (int)(now - d->knows_ms > 100000u ? 100000u : now - d->knows_ms), until(d->circle_ms, now) > 0, wet, d->guard);

    float tx = d->at.x, tz = d->at.z, face = d->yaw; int dist = (int)m, pace;
    if (d->act == BIGO_HOUND_HUNT) { float lead = clampf(m / 32.0f, 0, 0.8f) * 62.5f; tx = h->x + (h->in_vehicle ? 0 : h->vx * lead); tz = h->z + (h->in_vehicle ? 0 : h->vz * lead); }
    else if (d->act == BIGO_HOUND_CIRCLE) { float a = atan2f(-dx, -dz) + (float)d->side * 0.9f, q = (float)hound_circle_u(); tx = h->x + sinf(a) * q; tz = h->z + cosf(a) * q; dist = (int)len2(tx - d->at.x, tz - d->at.z); }
    else if (d->act == BIGO_HOUND_SCENT) { tx = d->last_x; tz = d->last_z; dist = (int)len2(tx - d->at.x, tz - d->at.z); if (dist < 7) { float a = (float)(now % 6000u) * 0.0021f + (float)d->slot; tx += sinf(a) * 14.0f; tz += cosf(a) * 14.0f; } }
    else if (d->act == BIGO_HOUND_SHORE) { float a = (float)((now / 2600u + (unsigned)d->slot) & 1u ? 70 : -70) * RAD, k = atan2f(dx, dz) + a; tx = d->at.x + sinf(k) * 12.0f; tz = d->at.z + cosf(k) * 12.0f; face = atan2f(dx, dz) / RAD; }
    else if (d->act == BIGO_HOUND_HOME) { tx = d->at.x - dx / (m + 0.01f) * 60.0f; tz = d->at.z - dz / (m + 0.01f) * 60.0f; }
    else if (d->guard && r->isles.at == all->guard_isle) { float a = (float)d->slot * 2.4f; tx = r->isles.round_x + sinf(a) * 7.0f; tz = r->isles.round_z + cosf(a) * 7.0f; }
    else {      /* at a Man's heel, or up and down the street */
        float best = 70.0f * 70.0f; int at = -1;
        for (int i = 1; i < MAX_CLIENTS; i++) if (bigo_run_target_kind(s, i) == 4 && !s->players[i].in_vehicle) { float ex = s->players[i].x - d->at.x, ez = s->players[i].z - d->at.z; if (ex * ex + ez * ez < best) { best = ex * ex + ez * ez; at = i; } }
        float a = at >= 0 ? (s->players[at].yaw + 90.0f * (float)d->side) * RAD : (float)((now / 9000u + (unsigned)d->slot) % 7u) * 0.9f;
        tx = (at >= 0 ? s->players[at].x : d->at.x) + sinf(a) * (at >= 0 ? 4.0f : 25.0f); tz = (at >= 0 ? s->players[at].z : d->at.z) + cosf(a) * (at >= 0 ? 4.0f : 25.0f);
    }
    pace = hound_pace(d->act, dist);
    if (d->act == BIGO_HOUND_PATROL && len2(tx - d->at.x, tz - d->at.z) < 3.0f) pace = 0;
    if (d->act == BIGO_HOUND_PATROL && len2(tx - d->at.x, tz - d->at.z) > 25.0f) pace = 260;
    int lame = 0; for (int k = 0; k < 4; k++) if (d->leg_left[k] < hound_lame_pct()) { lame++; }
    if (lame) pace = pace * (lame > 1 ? 35 : 55) / 100;

    d->head = way(d, city, tx, tz, now);
    /* stuck: the other way round, and a step back */
    if (now - d->stuck_ms > 1800u) {
        if (pace > 120 && len2(d->at.x - d->stuck_x, d->at.z - d->stuck_z) < 2.0f && m > 7.0f) { d->side = -d->side; d->look_ms = now + 700u; d->head = d->yaw + 120.0f * (float)d->side; }
        d->stuck_ms = now; d->stuck_x = d->at.x; d->stuck_z = d->at.z;
    }
    float err = wrap(d->head - d->yaw), aim = wrap(atan2f(dx, dz) / RAD - d->yaw), turn = clampf(err * RAD * (float)hound_turn_pct() * 0.01f, -2.4f, 2.4f), along = cosf(err * RAD);
    float ahead = (float)pace * 0.01f * (along > 0.25f ? along : fabsf(err) > 100.0f ? 0.0f : 0.25f);
    if (d->act == BIGO_HOUND_HUNT && m < (float)hound_under_u() && fabsf(aim) > 60.0f) { d->circle_ms = now + (unsigned)hound_circle_ms(lv); d->side = -d->side; }
    if (d->act == BIGO_HOUND_HUNT && m < 4.6f && fabsf(aim) < 40.0f) ahead = 0.3f;
    if (d->act == BIGO_HOUND_SHORE) { float f = wrap(face - d->yaw); if ((now / 1300u) % 3u == 0u) { ahead = 0; turn = clampf(f * RAD * 3.0f, -2.0f, 2.0f); } }
    gquad_want(&d->body, ahead, 0, turn);

    /* the leap, and the teeth */
    if (d->body.skill == GQUAD_LEAP) {
        float p = (float)d->body.t / 55.0f; d->jaw = p > 0.3f ? 1.0f : p * 2.0f;
        if (!d->bitten && p > 0.45f && teeth(r, s, d, 3.4f, hound_leap_bite(lv), 0.35f, now)) {
            d->bitten = 1; all->grip_ms = now + (unsigned)hound_grip_ms(); d->circle_ms = now + (unsigned)hound_circle_ms(lv); d->side = -d->side;
        }
    } else if (knows && !wet && d->body.skill == GQUAD_GO && d->body.up > 0.85) {
        if (!lame && d->act == BIGO_HOUND_HUNT && until(d->leap_at_ms, now) <= 0 && m > (float)hound_leap_min_u() && m < (float)hound_leap_max_u() && fabsf(aim) < (float)hound_leap_aim_deg() && fabsf(h->y - d->ground_y) < 5.0f && !shut(city, d, d->yaw, m - 1.5f)) {
            /* where you will be when it comes down; and only if its legs and the speed it has can put its teeth there */
            float gap = (len2(h->x + h->vx * 34.0f - d->at.x, h->z + h->vz * 34.0f - d->at.z) - 1.2f) / bigo_hound_scale(); double v = gquad_speed(&d->body);
            if (gap > gbg_leap_least(v) * 0.80 && gap < gbg_leap_most(v) && gquad_leap(&d->body, gap)) { d->leaps++; d->bitten = 0; d->leap_ms = now; d->leap_at_ms = now + (unsigned)hound_leap_gap_ms(lv); d->bite_at_ms = now + 1000u; }
        } else if (until(d->bite_at_ms, now) <= 0 && m < (float)hound_bite_u() && fabsf(aim) < 60.0f) {
            d->bite_at_ms = now + (unsigned)hound_bite_gap_ms();
            if (teeth(r, s, d, 3.6f, hound_bite(lv), 0.12f, now)) { d->circle_ms = now + (unsigned)hound_circle_ms(lv); d->side = -d->side; }
        }
    }
    if ((knows || d->act == BIGO_HOUND_SHORE) && until(d->bark_at_ms, now) <= 0) { d->bark_at_ms = now + (unsigned)hound_bark_gap_ms() + h32(now ^ (unsigned)d->slot) % 1800u; d->bark_ms = now; d->barks++; }
    /* the head: at you, or along its own nose */
    float up = -atan2f(d->at.y + 1.0f - (h->y + HUMANOID_CHEST), m > 1 ? m : 1) / RAD, look = knows ? clampf(aim, -75, 75) : d->act == BIGO_HOUND_SCENT ? sinf((float)now * 0.004f) * 35.0f : sinf((float)now * 0.0011f + (float)d->slot) * 40.0f, nod = knows ? clampf(up, -30, 45) : d->act == BIGO_HOUND_SCENT ? -28.0f : 0.0f;
    d->look += (look - d->look) * 0.16f; d->nod += (nod - d->nod) * 0.16f;
}

/* ---- every frame ------------------------------------------------------------------------------------------------------------------------ */
static void walls(BigoHound *d, const BigoCity *city) {
    const float S = bigo_hound_scale(); float fx = sinf(d->yaw * RAD), fz = cosf(d->yaw * RAD), mx = 0, mz = 0, nx = 0, nz = 0;
    float x0 = d->ax + d->body.s[0] * S, z0 = d->az - d->body.s[1] * S;
    for (int e = 0; e < 2; e++) {      /* its shoulders and its hips */
        float k = e ? -1.35f : 1.7f, x = x0 + fx * k + mx, z = z0 + fz * k + mz, wx = x, wz = z, ax = 0, az = 0;
        if (witness_ai_push_out(&x, d->ground_y, &z, WIDE, TALL, &ax, &az)) { mx += x - wx; mz += z - wz; nx = ax; nz = az; }
    }
    if (city && city->built && !bigo_sea_dry(city, x0 + mx + fx * 1.5f, z0 + mz + fz * 1.5f) && bigo_sea_dry(city, d->was[0], d->was[2])) { mx = d->was[0] - x0; mz = d->was[2] - z0; float l = len2(mx, mz) + 1e-4f; nx = mx / l; nz = mz / l; }
    if (mx == 0 && mz == 0) return;
    gquad_shift(&d->body, mx / S, -mz / S, 0);
    float vx = d->body.s[7], vy = d->body.s[8], into = vx * nx - vy * nz;      /* what it had into the wall is gone */
    if (into < 0) { d->body.s[7] -= into * nx; d->body.s[8] += into * nz; }
}
static void run_clock(BigoRun *r, const BigoCity *city, BigoHound *d, float dt, unsigned now) {
    Feel f; memset(&f, 0, sizeof f); f.c = city; f.d = d; f.S = bigo_hound_scale();
    int cold = d->slot && (until(r->z_chill_ms[d->slot], now) > 0 || until(r->z_frost_ms[d->slot], now) > 0);
    if (d->slot && r->freeze_until_ms && until(r->freeze_until_ms, now) > 0 && r->frozen[d->slot]) return;
    d->acc += (double)dt * gbg_ticks() * hound_clock_pct() * 0.01 * (cold ? hound_cold_pct() * 0.01 : 1.0);
    if (d->acc > 5) d->acc = 5;
    float watts = 0; int n = 0;
    while (d->acc >= 1.0) {
        int was = d->body.skill;
        d->acc -= 1.0;
        snap(d, d->was);
        f.y = d->at.y; f.have = 0;
        gquad_tick(&g_kit, d->model, &d->body, feel, &f);
        d->yaw = wrap((float)gquad_yaw(&d->body) / RAD + 90.0f);
        walls(d, city);
        d->ground_y = floor_at(city, d->ax + d->body.s[0] * f.S, d->az - d->body.s[1] * f.S, d->at.y);
        for (int l = 0; l < 4; l++) if (d->body.step[l]) { d->steps++; d->step_leg = l; }
        if (d->body.skill == GQUAD_RISE && was != GQUAD_RISE) d->falls++;
        if (was == GQUAD_LEAP && d->body.skill != GQUAD_LEAP) d->jaw = 0;
        watts += d->body.s[125]; n++;
        if (len2(d->body.s[0], d->body.s[1]) > 40.0f) {      /* keep its own zero near it: float32 */
            float x = d->body.s[0], y = d->body.s[1];
            gquad_shift(&d->body, -x, -y, 0); d->ax += x * f.S; d->az -= y * f.S;
        }
    }
    if (n) d->hum += (clampf(watts / (float)n / 2600.0f, 0, 1) - d->hum) * 0.3f;
    if (d->body.skill != GQUAD_LEAP && until(d->bite_ms + 260u, now) <= 0) d->jaw += ((d->bark_ms && now - d->bark_ms < 220u ? 0.8f : 0.0f) - d->jaw) * 0.35f;
    else if (d->body.skill != GQUAD_LEAP) d->jaw = 1.0f - (float)(now - d->bite_ms) / 260.0f;
    d->skill = d->body.skill;
    show(d);
}

static void come(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now) {
    BigoHounds *h = &r->hounds; float x, z;
    int lv = r->men_level, yard = city && city->built && r->isles.at && r->isles.kind == BIGO_ISLE_POST && r->isles.guards > 0;
    if (yard && h->guard_isle != r->isles.at) {      /* their island: two in the yard, and they are there before you are */
        h->guard_isle = r->isles.at;
        for (int k = 0; k < hound_guards() && bigo_hounds_alive(h) < hound_most(); k++) {
            float a = (float)k * 2.6f + 0.6f;
            x = r->isles.round_x + sinf(a) * 9.0f; z = r->isles.round_z + cosf(a) * 9.0f;
            put_down(r, s, city, x, z, (float)(k * 140), 1, now);
        }
    }
    if (!r->isles.at) h->guard_isle = 0;
    if (r->men_squads < h->squads_seen) h->squads_seen = 0;
    if (r->men_squads > h->squads_seen && lv > 0) {      /* a squad is on its way, and brings them */
        int want = hound_squad(lv, r->story.on) - bigo_hounds_alive(h) - h->due;
        h->squads_seen = r->men_squads;
        if (want > 0 && bigo_hounds_ready()) {
            h->due += want; h->next_ms = now + 2500u;
        }
    }
    if (lv <= 0) h->due = 0;
    const int van = r->cars.landed_ms && now - r->cars.landed_ms < 12000u;      /* they jump out of the car their Men came in */
    if (h->due > 0 && bigo_rides_coming(r)) h->next_ms = now + 500u;
    if (h->due > 0 && until(h->next_ms, now) <= 0 && bigo_hounds_alive(h) < hound_most()) {
        h->next_ms = now + (unsigned)hound_gap_ms();
        if (van) { x = r->cars.landed_x + ((now >> 4) & 1u ? 5.0f : -5.0f); z = r->cars.landed_z + ((now >> 5) & 1u ? 6.0f : -6.0f); }
        if ((van || corner(s, city, r->seed ^ now, (float)hound_come_u(), &x, &z)) && put_down(r, s, city, x, z, atan2f(s->players[0].x - x, s->players[0].z - z) / RAD, 0, now)) {
            h->due--;
            if (!(h->said & 1)) { h->said |= 1; bigo_run_toast(r, now, "THE MEN HAVE LET THEIR DOGS OUT"); }
        }
    }
}

void bigo_hounds_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now, float dt) {
    BigoHounds *h = &r->hounds;
    h->scent = 0;
    come(r, s, city, now);
    for (int k = 0; k < BIGO_HOUNDS_MAX; k++) {
        BigoHound *d = &h->dog[k];
        if (d->state == BIGO_HOUND_LIVE) {
            PlayerState *p = &s->players[d->slot];
            if (!p->active || witness_ai_role_for_player(d->slot) != WITNESS_AI_ROLE_HOUND) { d->slot = 0; d->state = BIGO_HOUND_NONE; continue; }      /* a reset */
            hits(r, s, d, now);
            if (p->health <= 0 || p->state == STATE_DEAD) { scrap(r, s, d, now); continue; }
            float m = len2(d->at.x - s->players[0].x, d->at.z - s->players[0].z);
            if (m > (float)hound_far_u() || (d->act == BIGO_HOUND_HOME && m > 95.0f)) { if (d->act != BIGO_HOUND_HOME && !d->guard && r->men_level > 0) h->due++; go(d, s); continue; }
            if (city && city->built && d->at.y < d->ground_y - 30.0f) { go(d, s); continue; }
            if (d->drilled) gquad_want(&d->body, d->drill[0], d->drill[1], d->drill[2]); else think(r, s, city, d, now);
            run_clock(r, city, d, dt, now);
            put_slot(d, s);
        } else if (d->state == BIGO_HOUND_WRECK) {
            unsigned lain = now - d->dead_ms;
            if (lain > (unsigned)hound_wreck_ms()) { d->state = BIGO_HOUND_NONE; continue; }
            if (lain < 3500u) run_clock(r, city, d, dt, now);
        }
    }
}
/* you, with one of them hanging on: how much of your stride is left */
float bigo_hound_grip(const BigoRun *r, unsigned now) { int hound_grip_pct(void); return r->hounds.grip_ms && until(r->hounds.grip_ms, now) > 0 ? (float)hound_grip_pct() * 0.01f : 1.0f; }
/* gone from the street (STORY: you woke up; a new run) */
void bigo_hounds_home(BigoRun *r, ServerState *s) { for (int k = 0; k < BIGO_HOUNDS_MAX; k++) if (r->hounds.dog[k].state && !r->hounds.dog[k].guard) go(&r->hounds.dog[k], s); r->hounds.due = 0; r->hounds.grip_ms = 0; r->hounds.scent = 0; }
void bigo_hounds_clear(BigoRun *r, ServerState *s) { for (int k = 0; k < BIGO_HOUNDS_MAX; k++) if (r->hounds.dog[k].state) go(&r->hounds.dog[k], s); r->hounds.due = 0; r->hounds.grip_ms = 0; }
/* a debug view: one of them, here */
int bigo_hound_debug(BigoRun *r, ServerState *s, const BigoCity *city, float x, float z, float yaw, unsigned now) { return put_down(r, s, city, x, z, yaw, 0, now); }
