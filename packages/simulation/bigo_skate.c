/* bigo_skate.c -- see bigo_skate.h. */
#include "bigo_run.h"
#include "bigo_skate.h"
#include "../world/bigo_isles.h"
#include "../world/bigo_water.h"
#include "../world/bigo_ground.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

int skate_top_mu(int); int skate_push_mu(int); int skate_push_ms(void); int skate_kick_ms(void); int skate_shove_pm(int); int skate_push_from_pct(void); int skate_along_pct(void); int skate_foot_pct(void); int skate_push_soon_ms(void); int skate_drag_pt(int); int skate_brake_pt(void); int skate_hill_mu(void); int skate_most_mu(void); int skate_turn_cdeg(int); int skate_scrub_pt(void); int skate_spin_cdeg(void); int skate_spin_up_cdeg(void); int skate_spin_rest_pct(void); int skate_skid_grip_pct(void);
int skate_pop_mu(void); int skate_pop_most_mu(void); int skate_wind_ticks(void); int skate_wind_mu(int); int skate_late_ticks(void); int skate_ramp_drop_mu(void);  int skate_drop_mu(void); int skate_lip_mu(void); int skate_flip_ticks(void); int skate_flip_safe_pct(void); int skate_askew_deg(void); int skate_sketchy_pct(void); int skate_sketchy_ticks(void); int skate_bump_mu(void);
int skate_slide_from_mu(void); int skate_slide_least_mu(void); int skate_slide_deg(void); int skate_slide_swing_cdeg(void); int skate_slide_bend_cdeg(void); int skate_slide_drag_pt(void); int skate_slide_grip_pct(void);
int skate_vert_drop_mu(void); int skate_vert_air_mu(void); int skate_vert_drag_pt(void); int skate_vert_grip_pct(void); int skate_pump_pt(void); int skate_pump_most_mu(void); int skate_vert_pop_pct(void); int skate_vert_turn_cdeg(int); int skate_coping_slide_mu(void);
int skate_edge_reach_cu(void); int skate_edge_deg(void); int skate_edge_long_cu(void); int skate_edge_drop_cu(void); int skate_grind_drag_pt(void); int skate_grind_least_mu(void); int skate_grind_again_ticks(void); int skate_hop_mu(void); char *skate_word(int);
int water_unit_mm(void);

#define RAD 0.0174533f
#define TICK_MS 16
#define STEP 0.55f                       /* what it rolls up without an ollie: a sill (physics.h PHYS_SILL_UP), and a little of a slope */
#define RAMP 0.08f                       /* going up this much a tick as it leaves the ground, that was a ramp */
#define DROPS 1.5f                       /* and what it follows down */
static BigoRun *g_run; static const BigoCity *g_city; static SkateUnderFn g_under; static SkateEdgeFn g_edge;
void bigo_skate_begin(void *run, const BigoCity *city, SkateUnderFn under, SkateEdgeFn edge) { g_run = (BigoRun *)run; g_city = city; g_under = under; g_edge = edge; }

static float mu(int v) { return (float)v * 0.001f; }
static float cu(int v) { return (float)v * 0.01f; }
static float pt(int v) { return (float)v * 0.0001f; }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float turned(float a) { while (a > 180.0f) a -= 360.0f; while (a <= -180.0f) a += 360.0f; return a; }
static float way_x(float deg) { return -sinf(deg * RAD); }
static float way_z(float deg) { return -cosf(deg * RAD); }
static float way_of(float x, float z) { return atan2f(-x, -z) / RAD; }

/* what is under (x, z): the boxes are hard; the ground is what lies on it */
static int surface(int kind, float x, float y, float z, float steep) {
    if (kind != 1 || !g_city) return SKATE_ON_HARD;
    const BigoIsle *q = bigo_isle_near(g_city, x, z);
    if (q) { const BigoIsle k = *q; static const int ON[4] = { SKATE_ON_SAND, SKATE_ON_GRASS, SKATE_ON_ROCK, SKATE_ON_PATH }; return ON[bigo_isle_skin(g_city, &k, x, z, y, steep) & 3]; }
    float at; return bigo_city_street_y(g_city, x, z, &at) ? SKATE_ON_HARD : SKATE_ON_GRASS;
}

/* ---- what you did -------------------------------------------------------------------------------------------------------------------------- */
static void line_add(BigoSkate *k, int trick, unsigned now) {
    if (k->done || !k->lines) { k->lines = 0; k->done = 0; k->line_ms = now; }
    /* an ollie is only the way into what comes next; two flips off one of them are a double */
    if (k->lines && trick != SKATE_OLLIE && k->line[k->lines - 1] == SKATE_OLLIE) k->lines--;
    else if (k->lines && trick == SKATE_KICKFLIP && k->flipped > 1 && k->line[k->lines - 1] == SKATE_KICKFLIP) { k->line[k->lines - 1] = SKATE_DOUBLE; return; }
    if (k->lines == SKATE_LINE) { memmove(k->line, k->line + 1, sizeof k->line - sizeof k->line[0]); memmove(k->line_m, k->line_m + 1, sizeof k->line_m - sizeof k->line_m[0]); k->lines--; }
    k->line_m[k->lines] = 0; k->line[k->lines++] = trick;
}
static void line_end(BigoSkate *k, int nearly, unsigned now) {
    if (!k->lines || k->done) return;
    k->done = nearly ? 2 : 1; k->done_ms = now; if (nearly) return;
    for (int i = 0; i < k->lines; i++) k->landed += k->line[i] == SKATE_DOUBLE ? 3 : k->line[i] == SKATE_OLLIE ? 0 : 1;
}
int bigo_skate_says(const BigoSkate *k, unsigned now, char *out, int size, float *fade) {
    out[0] = 0; *fade = 0; if (!k->lines || (k->done && now - k->done_ms > 2200u)) return 0;
    int n = 0; for (int i = 0; i < k->lines && n < size - 1; i++) {
        if (k->line[i] == SKATE_SPIN) n += snprintf(out + n, (size_t)(size - n), "%s%d", i ? " + " : "", (int)k->line_m[i]); else n += snprintf(out + n, (size_t)(size - n), "%s%s", i ? " + " : "", skate_word(k->line[i])); if (n >= size) break;
        if (k->line[i] == SKATE_GRIND && k->line_m[i] >= 1.0f) n += snprintf(out + n, (size_t)(size - n), " %d M", (int)k->line_m[i]);
    }
    *fade = k->done ? clampf((2200.0f - (float)(now - k->done_ms)) / 600.0f, 0, 1) : 1.0f; return k->done == 2 ? 3 : k->done ? 2 : 1;
}

/* ---- turning in the air: it is he who does it ------------------------------------------------------------------------------------------------------- */
static void spin_from(BigoSkate *k, float whirl) { k->whirl = whirl; k->spun = 0; }
static float spin_tick(BigoSkate *k, float str) {
    const float up = (float)skate_spin_up_cdeg() * 0.01f; if (fabsf(str) > 0.1f) k->whirl += clampf(str * (float)skate_spin_cdeg() * 0.01f - k->whirl, -up, up); else k->whirl *= 1.0f - 0.01f * (float)skate_spin_rest_pct();
    k->spun += k->whirl; return k->whirl;
}
static void spin_says(BigoSkate *k, int nearly, unsigned now) { const int half = (int)((fabsf(k->spun) + 50.0f) / 180.0f); k->spun = 0; if (!half) return; k->did |= 64; if (nearly) return; line_add(k, SKATE_SPIN, now); k->line_m[k->lines - 1] = 180.0f * (float)half; }
/* the other way round: what was behind is in front. Nobody moves for it; he only looks over his other shoulder */
static void other_way(BigoSkate *k) { k->sw = !k->sw; }

/* ---- on and off ------------------------------------------------------------------------------------------------------------------------------- */
void bigo_skate_off(void *run, PlayerState *p) {
    BigoSkate *k = &((BigoRun *)run)->skate; if (!k->on) return;
    k->on = k->grind = k->air = k->flip = k->push = k->kick = k->sketchy = k->wind = k->slide = k->foot = k->foot_was = k->foot_on = k->foot_next = k->vert = k->vair = k->bumped = 0; k->slip = 0; k->heard |= SKATE_HEARD_OFF; line_end(k, 1, ((BigoRun *)run)->now_ms); if (k->done == 2) k->lines = 0; if (p) p->rides = 0;
}
int bigo_skate_toggle(void *run, PlayerState *p, unsigned now) {
    BigoSkate *k = &((BigoRun *)run)->skate; if (k->on) { bigo_skate_off(run, p); return 0; }
    if (p->in_vehicle || p->state != STATE_ALIVE || p->swims == 2 || !p->on_ground || p->cover.on || p->cover.climb) return -1;
    BigoSkate was = *k; memset(k, 0, sizeof *k); k->ollies = was.ollies; k->flips = was.flips; k->grinds = was.grinds; k->best_cm = was.best_cm; k->did = was.did;
    const float v = sqrtf(p->vx * p->vx + p->vz * p->vz); k->on = 1; k->on_ms = now ? now : 1u; k->head = v > 0.10f ? way_of(p->vx, p->vz) : p->yaw; k->v = clampf(v, 0, mu(skate_top_mu(SKATE_ON_HARD)));
    k->sx = p->vx; k->sz = p->vz; k->y = p->y; k->ground = SKATE_ON_HARD; k->jump_was = p->in_jump; k->heard |= SKATE_HEARD_ON; p->rides = 1; return 1;
}

/* ---- an edge ------------------------------------------------------------------------------------------------------------------------------------ */
/* is there room for somebody at (x, y, z), on an edge? Posts and walls come up through it */
static int clear_at(float x, float y, float z) { float at, n[3]; return !g_under(x, y + 2.3f, z, 2.05f, &at, n); }
static float edge_len(const BigoSkate *k) { const float x = k->b[0] - k->a[0], y = k->b[1] - k->a[1], z = k->b[2] - k->a[2]; return sqrtf(x * x + y * y + z * z) + 1e-5f; }
static int edge_catch(BigoSkate *k, PlayerState *p, unsigned now) {
    float w = sqrtf(p->vx * p->vx + p->vz * p->vz), a[3], b[3]; if (w < mu(skate_grind_least_mu())) return 0;
    const float at[3] = { p->x, p->y, p->z }, wx = p->vx / w, wz = p->vz / w;
    if (!g_edge(at, wx, wz, cu(skate_edge_reach_cu()), -0.9f, 0.55f, cosf((float)skate_edge_deg() * RAD), cu(skate_edge_long_cu()), cu(skate_edge_drop_cu()), a, b)) return 0;
    memcpy(k->a, a, sizeof a); memcpy(k->b, b, sizeof b); const float l = edge_len(k), dx = (b[0] - a[0]) / l, dy = (b[1] - a[1]) / l, dz = (b[2] - a[2]) / l;
    k->at = (p->x - a[0]) * dx + (p->y - a[1]) * dy + (p->z - a[2]) * dz; if (k->at < 0) k->at = 0; if (k->at > l - 0.5f) return 0;
    if (!clear_at(a[0] + dx * (k->at + 0.5f), a[1] + dy * (k->at + 0.5f), a[2] + dz * (k->at + 0.5f))) return 0;
    k->side = (p->x - a[0]) * -dz + (p->z - a[2]) * dx >= 0 ? 1.0f : -1.0f; k->grind = 1; k->metres = 0; k->v = w * (0.45f + 0.55f * (wx * dx + wz * dz)); if (fabsf(turned(k->head - way_of(dx, dz))) > 90.0f) { k->head = turned(k->head + 180.0f); other_way(k); }
    k->flip = 0; k->air = 0; k->flipped = 0; k->grinds++; k->did |= 8; k->heard |= SKATE_HEARD_GRIND; spin_says(k, 0, now); line_add(k, SKATE_GRIND, now); return 1;
}
/* off it: the way it went, with so much up, and `over` to the side */
static void edge_leave(BigoSkate *k, PlayerState *p, float up, float over) {
    const float l = edge_len(k), dx = (k->b[0] - k->a[0]) / l, dy = (k->b[1] - k->a[1]) / l, dz = (k->b[2] - k->a[2]) / l;
    p->vx = dx * k->v - dz * over; p->vz = dz * k->v + dx * over; p->vy = dy * k->v + up; p->on_ground = 0; k->grind = 0; k->again = skate_grind_again_ticks(); k->air = 1; k->popped = k->ramp = 0; k->climb = 0; spin_from(k, 0); k->heard |= SKATE_HEARD_LEAVE;
    const int cm = (int)(k->metres * 100.0f); if (cm > k->best_cm) k->best_cm = cm;
}
/* how hard it goes off, wound up as it is */
static float wound(const BigoSkate *k) { return mu(skate_pop_mu() + skate_wind_mu(k->wind)); }
static void pop(BigoSkate *k, PlayerState *p, float up, unsigned now) {
    p->vy = fminf(up, mu(skate_pop_most_mu())); p->on_ground = 0; k->air = 1; k->popped = 1; k->flip = k->flipped = 0; k->climb = 0; spin_from(k, k->grind ? 0 : 0.5f * k->steer * (float)skate_turn_cdeg((int)(fabsf(k->v) * 1000.0f)) * 0.01f); k->push = k->kick = k->wind = k->slide = 0; k->slip = 0; k->ollies++; k->did |= 2; k->heard |= SKATE_HEARD_POP; line_add(k, SKATE_OLLIE, now);
}
static int grind_tick(BigoSkate *k, PlayerState *p, int let_go, unsigned now) {
    float l = edge_len(k), d[3]; for (int i = 0; i < 3; i++) d[i] = (k->b[i] - k->a[i]) / l;
    k->v -= mu(skate_hill_mu()) * d[1]; k->v *= 1.0f - pt(skate_grind_drag_pt()); k->v = clampf(k->v, -1.0f, mu(skate_most_mu()));
    k->steer += (clampf(p->in_strafe, -1, 1) - k->steer) * 0.15f;
    if (let_go) { const float up = wound(k), over = clampf(p->in_strafe, -1, 1) * 0.22f; edge_leave(k, p, 0, over); pop(k, p, up + 0.4f * fmaxf(0, d[1] * k->v), now); return 0; }
    if (k->v < mu(skate_grind_least_mu())) { k->v = fmaxf(k->v, 0.05f); edge_leave(k, p, 0.10f, k->side * 0.16f); return 0; }      /* it has run out: off, on the side you came from */
    k->at += k->v; k->metres += k->v * (float)water_unit_mm() * 0.001f; if (k->lines) k->line_m[k->lines - 1] = k->metres;
    if (k->at >= l) {      /* the end of it. Another one that goes on from there? */
        const float at[3] = { k->b[0] + d[0] * 0.9f, k->b[1], k->b[2] + d[2] * 0.9f }, w = sqrtf(d[0] * d[0] + d[2] * d[2]) + 1e-5f; float a[3], b[3];
        if (g_edge(at, d[0] / w, d[2] / w, 0.45f, -0.35f, 0.35f, 0.966f, cu(skate_edge_long_cu()), cu(skate_edge_drop_cu()), a, b)) { memcpy(k->a, a, sizeof a); memcpy(k->b, b, sizeof b); l = edge_len(k); for (int i = 0; i < 3; i++) d[i] = (b[i] - a[i]) / l; k->at = clampf((at[0] - a[0]) * d[0] + (at[1] - a[1]) * d[1] + (at[2] - a[2]) * d[2], 0, l); }
        else { edge_leave(k, p, mu(skate_hop_mu()), 0); return 0; }
    }
    k->head = turned(k->head + 0.3f * turned(way_of(d[0], d[2]) - k->head));
    const float n[3] = { k->a[0] + d[0] * k->at, k->a[1] + d[1] * k->at, k->a[2] + d[2] * k->at };
    if (!clear_at(n[0] + d[0] * 0.8f, n[1] + d[1] * 0.8f, n[2] + d[2] * 0.8f)) { k->v *= 0.3f; edge_leave(k, p, 0.25f, k->side * 0.22f); k->heard |= SKATE_HEARD_BUMP; return 0; }      /* something stands on it */
    /* on to it, and not in one jump: the last bit sideways in a few ticks */
    const float ex = n[0] - p->x, ez = n[2] - p->z, off = (ex * -d[2] + ez * d[0]), near_ = fabsf(off) > 0.02f ? 0.45f : 1.0f;
    p->vx = n[0] - p->x - (1.0f - near_) * off * -d[2]; p->vz = n[2] - p->z - (1.0f - near_) * off * d[0]; p->vy = (n[1] - p->y) * 0.6f; p->x += p->vx; p->z += p->vz; p->y += p->vy;
    p->on_ground = 1; p->vy = 0; k->tilt = d[1] / (sqrtf(d[0] * d[0] + d[2] * d[2]) + 1e-5f); k->bank = 0; k->ground = SKATE_ON_HARD; return 1;
}

/* ---- rolling, and in the air ------------------------------------------------------------------------------------------------------------------------ */
static void come_down(BigoSkate *k, PlayerState *p, unsigned now) {
    /* what you had that goes along what you come down on is yours: down the far side of a ramp a fall is speed, on the flat it is a thud */
    float at, n[3], x = p->vx, y = k->fall, z = p->vz; if (!g_under(p->x, p->y + 1.2f, p->z, 1.2f + DROPS, &at, n)) { n[0] = n[2] = 0; n[1] = 1; }
    { const float in = fminf(x * n[0] + y * n[1] + z * n[2], 0); x -= in * n[0]; y -= in * n[1]; z -= in * n[2]; if (n[1] > 0.999f) y = 0; }
    const float w = sqrtf(x * x + y * y + z * z); float off = sqrtf(x * x + z * z) > 0.05f ? turned(k->head - way_of(x, z)) : 0; if (fabsf(off) > 90.0f) { k->head = turned(k->head + 180.0f); off = turned(off + 180.0f); other_way(k); }
    const int nearly = (k->flip && k->flip * 100 < skate_flip_ticks() * skate_flip_safe_pct()) || fabsf(off) > (float)skate_askew_deg();
    k->v = w; k->slip = off; k->skid = !nearly; { const float fx = way_x(k->head - off), fz = way_z(k->head - off); k->tilt = -(n[0] * fx + n[2] * fz) / fmaxf(n[1], 0.2f); } spin_says(k, nearly, now); if (nearly) { k->v *= (float)skate_sketchy_pct() * 0.01f; k->sketchy = skate_sketchy_ticks(); k->heard |= SKATE_HEARD_SKETCHY; }
    k->flip = 0; k->heard |= SKATE_HEARD_LAND; if (k->lines && !k->done) line_end(k, nearly, now); k->popped = k->ramp = 0; k->flipped = 0; k->climb = 0;
}
static void roll_tick(BigoSkate *k, PlayerState *p, int let_go, unsigned now) {
    const float fwd = clampf(p->in_fwd, -1, 1), str = clampf(p->in_strafe, -1, 1); float at, n[3];
    if (k->air > 0) { if (k->air > 2) come_down(k, p, now); k->air = 0; k->whirl = 0; }
    else {      /* what we met since: along a wall it goes on, into one it stops */
        const float dx = p->vx - k->sx, dz = p->vz - k->sz, w = sqrtf(p->vx * p->vx + p->vz * p->vz);
        if (dx * dx + dz * dz > 0.0025f) {
            const float s = k->v < 0 ? -1.0f : 1.0f, off = w > 0.04f ? turned(way_of(p->vx * s, p->vz * s) - (k->head - k->slip)) : 180.0f;
            if (fabsf(off) < 52.0f) { k->head += off * 0.5f; k->v = s * w * sqrtf(1.0f + k->tilt * k->tilt) * 0.97f; }
            else { if (fabsf(k->v) > 0.16f) k->heard |= SKATE_HEARD_BUMP; k->v = -s * fminf(fabsf(k->v) * 0.2f + 0.02f, mu(skate_bump_mu())); k->bumped = 24; k->push = k->kick = k->slide = 0; k->slip = 0; }
        }
    }
    const int kind = g_under(p->x, p->y + 1.2f, p->z, 1.2f + DROPS, &at, n); const float fx0 = way_x(k->head - k->slip), fz0 = way_z(k->head - k->slip);
    if (kind) { k->ground = surface(kind, p->x, p->y, p->z, sqrtf(n[0] * n[0] + n[2] * n[2]) / fmaxf(n[1], 0.2f)); const float t = -(n[0] * fx0 + n[2] * fz0) / fmaxf(n[1], 0.2f), b = -(n[0] * -fz0 + n[2] * fx0) / fmaxf(n[1], 0.2f); k->tilt += (clampf(t, -1, 1) - k->tilt) * 0.5f; k->bank += (clampf(b, -1, 1) - k->bank) * 0.35f; }
    /* pulling back in a turn: across the way it goes, like a car on its handbrake, for as long as you hold both */
    const int across = fwd < -0.1f && fabsf(str) > 0.3f && !k->sketchy;
    if (!k->slide && across && k->v > mu(skate_slide_from_mu())) { k->slide = 1; k->skid = 0; k->did |= 16; k->heard |= SKATE_HEARD_SLIDE; }
    if (k->slide && (!across || k->v < mu(skate_slide_least_mu()))) k->slide = 0;
    /* round the corner. Leaning into it takes longer the faster you go */
    k->steer += (str - k->steer) * (0.22f - 0.09f * clampf(fabsf(k->v), 0, 1.2f) / 1.2f);
    if (k->slide) {
        const float swing = (float)skate_slide_swing_cdeg() * 0.01f, to = (str > 0 ? -1.0f : 1.0f) * (float)skate_slide_deg(), go = k->head - k->slip - str * (float)skate_slide_bend_cdeg() * 0.01f;
        k->slide++; k->slip += clampf(to - k->slip, -swing, swing); k->head = turned(go + k->slip); k->v *= 1.0f - pt(skate_slide_drag_pt()); k->push = k->kick = 0;
    } else {
        k->head = turned(k->head - k->steer * (float)skate_turn_cdeg((int)(fabsf(k->v) * 1000.0f)) * 0.01f * (k->v < -0.02f ? -1.0f : 1.0f));
        if (!k->sketchy) k->v *= 1.0f - pt(skate_scrub_pt()) * k->steer * k->steer * clampf(fabsf(k->v), 0, 1.2f) / 1.2f;
        if (k->slip != 0 && k->skid) { const float a = k->v * cosf(k->slip * RAD), b = k->v * sinf(k->slip * RAD) * (1.0f - 0.01f * (float)skate_skid_grip_pct()); k->v = sqrtf(a * a + b * b); k->slip = atan2f(b, a) / RAD; if (fabsf(k->slip) < 1.0f) k->slip = 0; }      /* wheels do not roll sideways */
        else if (k->slip != 0) { k->v *= 1.0f - 0.07f * (1.0f - cosf(k->slip * RAD)); k->slip *= 1.0f - 0.01f * (float)skate_slide_grip_pct(); if (fabsf(k->slip) < 1.0f) k->slip = 0; }      /* the wheels have it again: the way it goes comes round to its nose */
    }
    /* a foot on the ground: to push, or to stop. It is the sweep that gives you speed */
    const float top = mu(skate_top_mu(k->ground)); const int ticks = skate_push_ms() / TICK_MS, down = skate_kick_ms() / TICK_MS;
    if (k->sketchy) k->sketchy--;
    const int may = !k->sketchy && !k->slide && k->wind < 8 && fwd > -0.1f && !p->crouching && k->v < top * 0.01f * (float)skate_push_from_pct(), foot = may && (k->foot_on || k->foot_next);
    if (foot ? !k->push || (k->foot_next && k->push > skate_push_soon_ms() / TICK_MS) : may && fwd > 0.1f && !k->push && k->v < top * 0.01f * (float)skate_along_pct()) { k->push = 1; k->strong = foot; k->foot_next = 0; k->did |= foot ? 33 : 1; k->heard |= SKATE_HEARD_PUSH; }
    if (k->foot_next) k->foot_next--;
    k->kick = k->push > 0 && k->push <= down;
    if (k->kick && (k->strong || fwd > 0.1f) && k->v < top) { const int hard = k->v < 0.35f && (k->ground <= SKATE_ON_GRASS || k->tilt > 0.05f); k->v = fminf(top, k->v + mu(skate_push_mu(k->ground)) * 0.001f * (float)skate_shove_pm(1000 * k->push / down) * (k->strong ? 0.01f * (float)skate_foot_pct() : fwd) * (hard ? 1.5f : 1.0f)); }
    if (k->push && ++k->push > ticks) k->push = 0;
    if (!k->slide && (fwd < -0.1f || p->crouching)) { const float b = pt(skate_brake_pt()), less = fabsf(k->v) * b + 0.006f; k->v = fabsf(k->v) <= less ? 0 : k->v - (k->v > 0 ? less : -less); k->push = k->kick = 0; }
    if (fwd < -0.1f && fabsf(k->v) < 0.012f && fabsf(k->tilt) < 0.2f) k->v = -0.10f;      /* and out of a corner backwards */
    /* the hill, and what the ground takes */
    k->v -= mu(skate_hill_mu()) * k->tilt / sqrtf(1.0f + k->tilt * k->tilt); k->v *= 1.0f - pt(skate_drag_pt(k->ground));
    if (fabsf(k->tilt) < 0.03f && fwd < 0.1f && fwd > -0.1f) { if (fabsf(k->v) < 0.004f) k->v = 0; else k->v -= k->v > 0 ? 0.0006f : -0.0006f; }
    k->v = clampf(k->v, -mu(skate_most_mu()), mu(skate_most_mu()));
    /* nobody rides backwards: he turns round, and the other foot is in front. (Not while he holds it back; nor for a yard lost pushing up a hill) */
    if (k->bumped) k->bumped--;
    if (!k->slide && fwd > -0.1f && k->v < -(k->bumped ? 0.015f : fwd > 0.1f && k->tilt > 0.03f && k->tilt < 0.25f ? 0.14f : 0.045f)) { k->head = turned(k->head + 180.0f); k->v = -k->v; k->tilt = -k->tilt; k->bank = -k->bank; k->steer = -k->steer; other_way(k); k->push = k->kick = 0; k->slip = 0; k->bumped = 0; }
    /* v is along the slope: up a steep one you do not get on as fast as on the flat */
    const float level = k->v / sqrtf(1.0f + k->tilt * k->tilt), fx = way_x(k->head - k->slip), fz = way_z(k->head - k->slip), nx = p->x + fx * level, nz = p->z + fz * level; p->vx = fx * level; p->vz = fz * level;
    if (let_go) { const float rise = k->climb > 0 ? k->climb : 0; pop(k, p, wound(k) + 0.4f * fminf(rise, mu(skate_lip_mu())), now); k->ramp = rise > RAMP; return; }
    /* the ground ahead: it goes along it, down as well; where it falls away under something that was on its way up, you fly */
    const int ahead = g_under(nx, p->y + 1.2f, nz, 1.2f + DROPS, &at, n); const float d = ahead ? at - p->y : -99.0f;
    if (k->climb > 0.05f && d < k->climb - 0.10f - 0.25f * k->climb) { p->vy = fminf(k->climb, mu(skate_lip_mu())); p->on_ground = 0; k->air = 1; k->popped = 0; k->flipped = 0; k->ramp = k->climb > RAMP; spin_from(k, 0.5f * k->steer * (float)skate_turn_cdeg((int)(fabsf(k->v) * 1000.0f)) * 0.01f); k->slide = k->push = k->kick = 0; k->slip = 0; }
    else if (d > -DROPS && d <= 0.02f) p->vy = d - 0.02f;
    else if (d > 0 && d <= STEP) p->vy = -0.02f;      /* (held down: with nothing under his feet for a tick he would be in the air) */
    else p->vy = -mu(skate_drop_mu());
}
static void air_tick(BigoSkate *k, PlayerState *p, int jump_now, int let_go, unsigned now) {
    k->air++;
    if (let_go && !k->popped && k->air <= skate_late_ticks()) { const float rise = fmaxf(p->vy, 0), up = wound(k); const int ramp = k->ramp; pop(k, p, up + 0.4f * fminf(rise, mu(skate_lip_mu())), now); k->ramp = ramp; return; }      /* wound up, and over the end of something: just in time */
    if (!p->in_jump) k->wind = 0;
    if (k->air == 2 && !k->popped) k->flipped = 0;
    k->steer += (clampf(p->in_strafe, -1, 1) - k->steer) * 0.22f; k->head = turned(k->head - spin_tick(k, clampf(p->in_strafe, -1, 1)));
    p->vy -= mu(k->ramp ? skate_ramp_drop_mu() : skate_drop_mu()); k->fall = p->vy; k->tilt *= 0.9f; k->bank *= 0.9f; k->push = k->kick = 0;
    if ((jump_now || k->want_flip) && k->air > 2 && !k->flip) { k->flip = 1; k->flipped++; k->did |= 4; k->heard |= SKATE_HEARD_FLIP; line_add(k, SKATE_KICKFLIP, now); }
    else if (k->flip && ++k->flip > skate_flip_ticks()) { k->flip = 0; k->flips++; k->heard |= SKATE_HEARD_CATCH; }
}

/* ---- a wall that is a quarter of a circle ------------------------------------------------------------------------------------------------------------ */
static int the_vert(int k, BigoVert *v) { const BigoIsle *q = g_city && g_city->park ? bigo_isle(g_city, -1, 0) : NULL; return q && bigo_isle_vert(q, k, v); }
/* where he goes next, is that on one? Then it has him: how far round, and how fast, along it and up it */
static int vert_in(BigoSkate *k, PlayerState *p, unsigned now) {
    BigoVert v; const float x = p->x + p->vx, y = p->y + p->vy, z = p->z + p->vz;
    for (int i = 0; the_vert(i, &v); i++) {
        const float rx = x - v.x, rz = z - v.z, d = rx * v.nx + rz * v.nz, u = rx * v.ax + rz * v.az, h = y - v.foot; if (d >= v.r || d < -0.05f || fabsf(u) > v.half - 0.4f || h < -1.2f || h > v.r + 0.4f) continue;
        const float a = v.r - d, b = fmaxf(v.r - h, 0); if (a * a + b * b < (v.r - 1.1f) * (v.r - 1.1f)) continue;      /* over it, and in the air */
        const float arc = clampf(atan2f(a, b), 0, 1.5708f), vn = p->vx * v.nx + p->vz * v.nz; float vs = -vn * cosf(arc) + (k->air ? p->vy * sinf(arc) : 0); if (h > v.r - 0.6f && vn > 0) vs -= 0.6f * vn + 0.05f;      /* (over the edge of the platform: he drops in) */
        if (arc < 0.08f && vs < 0.01f) continue;      /* rolling away from it */
        const float va = p->vx * v.ax + p->vz * v.az; float off = k->air > 2 && sqrtf(p->vx * p->vx + p->vz * p->vz) > 0.05f ? turned(way_of(p->vx, p->vz) - k->head) : 0; if (fabsf(off) > 90.0f) { off = turned(off + 180.0f); other_way(k); }
        if (k->air > 2) { const int nearly = (k->flip && k->flip * 100 < skate_flip_ticks() * skate_flip_safe_pct()) || fabsf(off) > (float)skate_askew_deg(); spin_says(k, nearly, now); if (nearly) { vs *= (float)skate_sketchy_pct() * 0.01f; k->sketchy = skate_sketchy_ticks(); k->heard |= SKATE_HEARD_SKETCHY; } k->heard |= SKATE_HEARD_LAND; if (k->lines && !k->done) line_end(k, nearly, now); }
        k->vert = i + 1; k->vair = 0; k->va = va; k->whirl = 0; k->vs = vs; k->arc = arc - vs / v.r; k->along = u - k->va;      /* (that is where this tick takes him: it is taken now) */
        k->over = k->most = 0; k->nose = turned(atan2f(k->va, vs) / RAD + off); k->air = k->flip = k->flipped = k->popped = k->ramp = k->slide = k->push = k->kick = 0; k->slip = k->climb = 0; return 1;
    }
    return 0;
}
static int vert_tick(BigoSkate *k, PlayerState *p, int jump_now, int let_go, unsigned now) {
    BigoVert v; if (!the_vert(k->vert - 1, &v)) { k->vert = k->vair = 0; return 0; }
    const float str = clampf(p->in_strafe, -1, 1), fwd = clampf(p->in_fwd, -1, 1); k->steer += (str - k->steer) * 0.22f; k->ground = SKATE_ON_HARD; k->tilt = k->bank = 0; k->slip = 0; k->push = k->kick = 0; if (k->sketchy) k->sketchy--;
    if (!k->vair) {
        /* its wheels roll the way its nose points, or the other. You turn that; gravity pulls straight down; and what is across the wheels goes */
        k->nose = turned(k->nose + k->steer * (float)skate_vert_turn_cdeg((int)(1000.0f * sqrtf(k->va * k->va + k->vs * k->vs))) * 0.01f);
        k->vs -= mu(skate_vert_drop_mu()) * sinf(k->arc); float s = sinf(k->nose * RAD), c = cosf(k->nose * RAD), on = k->va * s + k->vs * c, by = (k->va * c - k->vs * s) * (1.0f - 0.01f * (float)skate_vert_grip_pct());
        if (on < -0.03f) { k->nose = turned(k->nose + 180.0f); s = -s; c = -c; on = -on; by = -by; other_way(k); }      /* rolling back down it: fakie */
        on *= 1.0f - pt(skate_vert_drag_pt()); if (k->arc > 0.15f && k->arc < 1.4f && (fwd > 0.1f || k->foot)) { const float m = on / mu(skate_pump_most_mu()); if (m < 1.0f) on *= 1.0f + pt(skate_pump_pt()) * (1.0f - m * m); } if (fwd < -0.1f || p->crouching) on *= 0.975f;
        k->va = on * s + by * c; k->vs = on * c - by * s;
        if (let_go && k->vs > 0.05f) { k->vs += wound(k) * 0.01f * (float)skate_vert_pop_pct(); k->popped = 1; k->ollies++; k->did |= 2; k->heard |= SKATE_HEARD_POP; k->flipped = 0; line_add(k, SKATE_OLLIE, now); }
        k->vs = fminf(k->vs, mu(skate_most_mu())); k->arc += k->vs / v.r; k->along += k->va;
        if (k->va * k->va + k->vs * k->vs > 0.0025f) k->nose = turned(k->nose + 0.06f * turned(atan2f(k->va, k->vs) / RAD - k->nose));      /* (sliding sideways, it comes round to where it goes) */
        if (k->arc >= 1.5708f && k->vs > 0) {      /* over the lip, and there is only up */
            k->vair = 1; k->over = (k->arc - 1.5708f) * v.r; k->most = k->over; k->arc = 1.5708f; k->air = 1; k->flip = k->flipped = 0; spin_from(k, 1.5f * k->steer); k->heard |= SKATE_HEARD_LEAVE;
        }
    } else {
        k->air++; k->vs -= mu(skate_vert_air_mu()); k->over += k->vs; k->along += k->va; if (k->over > k->most) k->most = k->over; k->nose = turned(k->nose + spin_tick(k, str));
        if ((jump_now || k->want_flip) && !k->flip) { k->flip = 1; k->flipped++; k->did |= 4; k->heard |= SKATE_HEARD_FLIP; line_add(k, SKATE_KICKFLIP, now); }
        else if (k->flip && ++k->flip > skate_flip_ticks()) { k->flip = 0; k->flips++; k->heard |= SKATE_HEARD_CATCH; }
        if (k->over <= 0) {
            float off = turned(k->nose - atan2f(k->va, k->vs) / RAD); if (fabsf(off) > 90.0f) { off = turned(off + 180.0f); k->nose = turned(k->nose + 180.0f); other_way(k); }      /* (not turned, or all the way round: he comes down backwards, and that is switch) */
            const int nearly = (k->flip && k->flip * 100 < skate_flip_ticks() * skate_flip_safe_pct()) || fabsf(off) > (float)skate_askew_deg(); k->whirl = 0; spin_says(k, nearly, now); k->vair = 0; k->arc = 1.5707f; k->air = k->popped = k->flip = 0; k->over = 0;
            if (!nearly && k->most < 1.6f && fabsf(k->va) > mu(skate_coping_slide_mu()) && fabsf(k->along) < v.half - 3.0f) {      /* hardly over it, and fast along it: it sits on the lip */
                const float s = k->va > 0 ? 1.0f : -1.0f, y = v.foot + v.r; for (int e = 0; e < 2; e++) { float *q = e ? k->b : k->a; const float u = (e ? s : -s) * (v.half - 0.5f); q[0] = v.x + v.ax * u; q[1] = y; q[2] = v.z + v.az * u; }
                k->at = k->along * s + v.half - 0.5f; k->side = s * (v.nx * -v.az + v.nz * v.ax) > 0 ? 1.0f : -1.0f; k->v = fabsf(k->va); k->head = turned(way_of(-v.nx, -v.nz) - k->nose); if (fabsf(turned(k->head - way_of(v.ax * s, v.az * s))) > 90.0f) { k->head = turned(k->head + 180.0f); other_way(k); } k->grind = 1; k->metres = 0; k->vert = 0; k->flipped = 0; k->grinds++; k->did |= 8; k->heard |= SKATE_HEARD_GRIND; line_add(k, SKATE_GRIND, now); return grind_tick(k, p, 0, now) ? 2 : 1;
            }
            if (nearly) { k->vs *= 0.7f; k->sketchy = skate_sketchy_ticks(); k->heard |= SKATE_HEARD_SKETCHY; } k->flipped = 0; k->heard |= SKATE_HEARD_LAND; if (k->lines && !k->done) line_end(k, nearly, now);
        }
    }
    /* the ends of it: low down you ride off it; higher up there is no leaving it that way */
    if (fabsf(k->along) > v.half - 0.5f) {
        if (!k->vair && k->arc < 0.55f) { const float in = k->vs * cosf(k->arc); p->vx = v.ax * k->va - v.nx * in; p->vz = v.az * k->va - v.nz * in; p->vy = k->vs * sinf(k->arc); k->head = way_of(p->vx, p->vz); k->v = sqrtf(p->vx * p->vx + p->vz * p->vz); k->vert = 0; k->air = 1; k->popped = k->ramp = 0; p->on_ground = 0; return 1; }
        k->along = k->along > 0 ? v.half - 0.5f : 0.5f - v.half; k->va *= -0.35f;
    }
    k->v = sqrtf(k->va * k->va + k->vs * k->vs); p->on_ground = 1; p->vy = 0;
    if (!k->vair && k->arc <= 0) {      /* down on the flat, and away */
        const float d = v.r + 0.35f - k->arc * v.r; p->x = v.x + v.nx * d + v.ax * k->along; p->z = v.z + v.nz * d + v.az * k->along; p->y = v.foot + 0.02f; p->vx = v.ax * k->va - v.nx * k->vs; p->vz = v.az * k->va - v.nz * k->vs; p->x -= p->vx; p->z -= p->vz; p->vy = -0.02f;      /* (the tick moves him yet) */ k->head = way_of(p->vx, p->vz); k->v = sqrtf(p->vx * p->vx + p->vz * p->vz); k->vert = 0; k->arc = 0; k->climb = 0; return 1;
    }
    const float d = k->vair ? 0.05f : v.r * (1.0f - sinf(k->arc)) + 0.05f; p->x = v.x + v.nx * d + v.ax * k->along; p->z = v.z + v.nz * d + v.az * k->along; p->y = v.foot + (k->vair ? v.r + k->over : v.r * (1.0f - cosf(k->arc)));
    p->vx = v.ax * k->va; p->vz = v.az * k->va; k->head = way_of(-v.nx, -v.nz); return 2;
}

int bigo_skate_body(PlayerState *p, unsigned now) {
    if (!g_run || !g_under || !g_edge || p->id != 0) return 0;
    BigoSkate *k = &g_run->skate; if (!k->on) return 0;
    if (p->in_vehicle || p->state != STATE_ALIVE || p->swims == 2) { bigo_skate_off(g_run, p); return 0; }
    const int jump_now = p->in_jump && !k->jump_was; k->jump_was = p->in_jump; if (k->again) k->again--;
    /* the jump key goes off when you let go of it. Pressed on the ground, that is: in the air it is a flip, at once */
    const int firm = k->grind || (k->vert ? !k->vair : p->on_ground && !(k->air && p->vy > 0)), let_go = k->wind && !p->in_jump; if (k->wind && p->in_jump && k->wind < skate_wind_ticks()) k->wind++; else if (firm && jump_now) k->wind = 1;
    /* the push button. In the air it was a flip, and it is none of a push's until it has been let go of */
    if (!k->foot) k->foot_on = 0; else if (!k->foot_was && firm && !k->grind) { k->foot_on = 1; k->foot_next = skate_push_ms() / TICK_MS; } k->foot_was = k->foot; if (!firm || k->grind) k->foot_next = 0;
    const float moved = fabsf(p->y - k->y);
    if (moved > 40.0f) { k->grind = k->vert = k->vair = 0; k->climb = 0; }      /* somebody put us somewhere else */
    if (k->grind) { const float ex = p->x - k->a[0], ez = p->z - k->a[2], l = edge_len(k); if (ex * ex + ez * ez > (l + 9.0f) * (l + 9.0f)) k->grind = 0; }
    if (k->grind && grind_tick(k, p, let_go, now)) { k->y = p->y; k->want_flip = 0; k->sx = p->vx; k->sz = p->vz; return 2; }
    if (k->vert) { const int is = vert_tick(k, p, jump_now, let_go, now); if (is) { k->y = p->y; if (let_go) k->wind = 0; k->want_flip = 0; k->sx = p->vx; k->sz = p->vz; return is; } }
    if (!k->grind) {
        if (p->on_ground && !(k->air && p->vy > 0)) { k->climb = k->air ? 0 : 0.5f * k->climb + 0.5f * (p->y - k->y); k->y = p->y; roll_tick(k, p, let_go, now); }
        else {
            air_tick(k, p, jump_now, let_go, now); k->climb = 0; k->y = p->y;
            const int flat = !k->flip || k->flip * 100 >= skate_flip_ticks() * skate_flip_safe_pct();
            if (p->vy <= 0.04f && flat && !k->again && edge_catch(k, p, now) && grind_tick(k, p, 0, now)) { k->y = p->y; k->want_flip = 0; k->sx = p->vx; k->sz = p->vz; return 2; }
        }
    }
    if (let_go) k->wind = 0;
    if (!k->grind && vert_in(k, p, now)) { k->want_flip = 0; const int is = vert_tick(k, p, 0, 0, now); k->y = p->y; k->sx = p->vx; k->sz = p->vz; return is ? is : 1; }
    k->want_flip = 0; k->sx = p->vx; k->sz = p->vz; return 1;
}
