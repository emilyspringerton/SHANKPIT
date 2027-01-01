/* bigo_sea.c -- see bigo_sea.h. */
#include "bigo_run.h"
#include "bigo_sea.h"
#include "witness_ai.h"
#include "vessel.h"
#include "../common/shared_movement.h"
#include "../world/bigo_ground.h"

#include <math.h>
#include <string.h>

int water_unit_mm(void); int water_sea_state(int);
int water_wade_cu(void); int water_swim_cu(void); int water_stand_cu(void); int water_float_cu(void); int water_wade_pm(int); int water_swim_mu(void); int water_swim_gain_mu(void); int water_rise_mu(void); int water_dive_mu(void);
int water_look_dive_deg(void); int water_look_level_deg(void); int water_lift_all_cu(void); int water_lift_none_cu(void); int water_leap_mu(void); int water_buoy_pm(void); int water_damp_pm(void); int water_coast_pm(void);
int water_dead_cu(void); int water_drown_ms(void); int water_flood_cu(void); int water_flood_ms(void); int water_sunk_ms(void);
int water_boat_reach_u(void); int water_boat_beach_pm(void);
int fleet_drive(int, int); int fleet_float(int, int); int fleet_sail_pm(int); int fleet_heel_cdeg(int); int fleet_sink_ms(int);

#define TICK 0.016f
#define KEEL 2.0f                        /* a BuggyState's y is this far over what it stands on: for a boat, over its keel */
#define EYES 2.59f                       /* physics.h EYE_HEIGHT */
#define FULL_RUN 0.95f                   /* physics.h MAX_SPEED */

static BigoRun *g_run; static const BigoCity *g_city;
void bigo_sea_begin(void *run, const BigoCity *city) { g_run = (BigoRun *)run; g_city = city; }
const BigoCity *bigo_sea_city(const BigoCity **out) { if (out) *out = g_city; return g_city; }

static float mu(int v) { return (float)v * 0.001f; }
static const ShankpitWater *how(void) {
    static ShankpitWater w; static int ok;
    if (!ok) {
        w.wade = (float)water_wade_cu() * 0.01f; w.swim = (float)water_swim_cu() * 0.01f; w.stand = (float)water_stand_cu() * 0.01f; w.hang = (float)water_float_cu() * 0.01f;
        w.run = FULL_RUN; w.wade_least = mu(water_wade_pm(water_swim_cu())); w.speed = mu(water_swim_mu()); w.gain = mu(water_swim_gain_mu()); w.rise = mu(water_rise_mu()); w.dive = mu(water_dive_mu());
        w.leap = mu(water_leap_mu()); w.buoy = mu(water_buoy_pm()); w.damp = mu(water_damp_pm()); w.coast = mu(water_coast_pm()); w.look_dive_deg = (float)water_look_dive_deg(); w.look_level_deg = (float)water_look_level_deg(); w.lift_all = (float)water_lift_all_cu() * 0.01f; w.lift_none = (float)water_lift_none_cu() * 0.01f; ok = 1;
    }
    return &w;
}
static void splash(BigoRun *r, float x, float z, float size) {
    BigoSea *q = &r->sea; BigoSplash *p = &q->splash[q->splashes++ % BIGO_SPLASHES]; p->ms = r->now_ms; p->x = x; p->z = z; p->size = size;
}
void bigo_sea_splash(void *run, float x, float z, float size) { splash((BigoRun *)run, x, z, size); }
int bigo_sea_dry(const BigoCity *c, float x, float z) { return !c || !c->built || !(c->coast || c->canal) || !bigo_water_at(c, x, z, NULL) || bigo_city_ground_y(c, x, z) > -1.2f; }
float bigo_sea_y(const BigoSea *q, const BigoCity *c, float x, float z) { return q->on ? bigo_water_y(c, x, z, q->sec) : -1e9f; }

void bigo_sea_shot(float ox, float oy, float oz, float dx, float dy, float dz, float reach) {
    if (!g_run || !g_city || !g_run->sea.on || oy <= 0.0f || dy > -1e-4f) return;
    float t = -oy / dy, x = ox + dx * t, z = oz + dz * t, y;
    if (t < reach && bigo_water_at(g_city, x, z, NULL) && !bigo_highway_deck(g_city, x, z, &y)) splash(g_run, x, z, 0.16f);
}

/* ---- you -------------------------------------------------------------------------------------------------------------------------------- */
int bigo_sea_body(PlayerState *p) {
    if (!g_run || !g_city || !g_run->sea.on || p->id != 0) return 0;
    BigoSea *q = &g_run->sea; int was = p->swims, up_now = p->in_jump && !q->up_was; float top = bigo_water_y(g_city, p->x, p->z, q->sec);
    q->up_was = p->in_jump; q->deep = top - p->y;
    if (top < -1e8f) return SHANKPIT_DRY;
    MoveIntent in = { p->in_fwd, p->in_strafe, p->yaw, p->in_jump, 0 }; float fell = -p->vy;
    int now = shankpit_water_step(how(), q->deep, was, in, p->pitch, p->in_jump > 0, p->crouching > 0, up_now, p->on_ground, &q->stay, &p->vx, &p->vy, &p->vz);
    if (now == SHANKPIT_SWIMS) {
        if (was != SHANKPIT_SWIMS && fell > 0.25f) splash(g_run, p->x, p->z, fell > 1.2f ? 1.0f : 0.45f + fell * 0.45f);
        p->on_ground = 0;
    } else if (was == SHANKPIT_SWIMS && p->vy > 0.4f) splash(g_run, p->x, p->z, 0.4f);
    return now;
}

/* ---- a boat ------------------------------------------------------------------------------------------------------------------------------- */
static float bed(int scene, float x, float z) {      /* metres. (Its walls are not something it climbs: see shut) */
    float U = 1000.0f / (float)water_unit_mm(), g = g_city ? bigo_city_ground_y(g_city, x * U, z * U) / U : -100.0f; (void)scene;
    return g > 0.45f ? 0.45f : g;
}
/* its hull on the waves: vessel.h's, by its own numbers (the skiff's are vessel_rules.prn's) */
static const VesselArchetype *hull_of(int boat) {
    static VesselArchetype all[BIGO_BOATS]; const VesselArchetype *S = vessel_archetype(VESSEL_ARCH_SKIFF); if (boat <= BIGO_BOAT_SKIFF || boat >= BIGO_BOATS || !fleet_float(boat, 0)) return S;
    VesselArchetype *A = &all[boat]; if (A->mass_kg > 0) return A;
    *A = *S; float H = mu(fleet_float(boat, 1)), D = mu(fleet_float(boat, 2)); const FleetKind *K = bigo_fleet_kind(boat); float M = (float)water_unit_mm() * 0.001f;
    A->hull_h = H; A->beam_m = K->hw * 2.0f * M; A->len_m = K->hl * 2.0f * M; A->mass_kg = (float)fleet_float(boat, 0); A->inertia = A->mass_kg * (A->len_m * A->len_m + A->beam_m * A->beam_m) / 12.0f; A->max_speed_mps = 80.0f;
    A->planing_scale = mu(fleet_float(boat, 5)); A->max_pitch_deg = (float)fleet_float(boat, 6) * 0.01f; A->max_roll_deg = (float)fleet_float(boat, 7) * 0.01f; A->probe_count = 4;
    float area = A->mass_kg * H / (VESSEL_WATER_KG_M3 * VESSEL_HULL_BUOYANCY * D * D) * 0.25f;      /* so that it floats at its marks */
    for (int i = 0; i < 4; i++) { A->probe[i].fwd = mu(fleet_float(boat, 3)) * (i < 2 ? 1.0f : -1.0f); A->probe[i].right = mu(fleet_float(boat, 4)) * (i % 2 ? -1.0f : 1.0f); A->probe[i].area_m2 = area; }
    return A;
}
static void sail_set(const BuggyState *b, double sec, float *pull, float *heel) {      /* what the wind makes of a sail, and how far it lays her over (degrees, + = to the right) */
    float off = bigo_wind_off(b->yaw, bigo_wind(g_city, sec)), a = fabsf(off); *pull = mu(fleet_sail_pm((int)a)); *heel = (float)fleet_heel_cdeg((int)a) * 0.01f * (off > 0 ? 1.0f : -1.0f);
}
void bigo_sea_boat(BuggyState *b, float throttle, float steer) {
    int k = b->id; if (!g_run || !g_city || k < 0 || k >= MAX_BUGGIES) return;
    BigoSea *q = &g_run->sea; VesselState *v = &q->hull[k]; const float M = (float)water_unit_mm() * 0.001f, S = M / TICK;      /* a unit in metres; a unit a tick in metres a second */
    const int boat = b->boat > 0 && b->boat < BIGO_BOATS ? b->boat : BIGO_BOAT_SKIFF; const FleetKind *K = bigo_fleet_kind(boat); const VesselArchetype *A = hull_of(boat); int where = 0; bigo_water_at(g_city, b->x, b->z, &where);
    const float sunk = boat == BIGO_BOAT_SKIFF ? 0.0f : mu(fleet_float(boat, 2)) / M;      /* (a skiff's y is its keel's, any other's its waterline's) */
    if (q->fleet.way[k] && b->occupant_player_id != 0 && b->health > 0) { bigo_fleet_sail(g_run, g_city, b); q->afloat[k] = 0; return; }
    vessel_set_ground(bed);
    if (!q->afloat[k]) {
        memset(v, 0, sizeof *v); v->active = 1; v->helm_player_id = -1; v->pos[0] = b->x * M; v->pos[1] = (b->y - KEEL - sunk) * M + A->hull_h * 0.5f; v->pos[2] = b->z * M;
        vessel_q_from_ypr(b->yaw + 180.0f, 0, 0, v->q); v->yaw_deg = b->yaw + 180.0f; q->afloat[k] = 1; q->was_x[k] = b->x; q->was_z[k] = b->z;
    }
    if (b->health <= 0) {
        float g = bigo_city_ground_y(g_city, b->x, b->z); b->vx *= 0.96f; b->vz *= 0.96f; b->x += b->vx; b->z += b->vz;
        if (K->decked) {      /* stern first, slowly; one of the big ones comes to rest on the bottom with its house and its bow out of the water */
            float t = g_run->cars.wreck_ms[k] ? (float)(g_run->now_ms - g_run->cars.wreck_ms[k]) / (float)fleet_sink_ms(boat) : 0.0f, low; t = t > 1 ? 1 : t; t = t * t * (3 - 2 * t); low = K->big ? g + K->deep + 3.0f : g + 1.0f;
            b->y = KEEL + (low < 0 ? low : 0) * t; b->pitch = (K->big ? 3.4f : 17.0f) * t; b->roll = (K->big ? 5.0f : 24.0f) * t * (k & 1 ? 1.0f : -1.0f); return;
        }
        b->y -= 0.035f; if (b->y < g + 1.0f) b->y = g + 1.0f; b->pitch += (24.0f - b->pitch) * 0.01f; b->roll += (18.0f - b->roll) * 0.01f; return;
    }
    /* what stopped it since (a pier: local_game.h's boxes; somebody in the way) is in b */
    v->pos[0] += (b->x - q->was_x[k]) * M; v->pos[2] += (b->z - q->was_z[k]) * M;
    /* over the water: the engine, the keel, the rudder */
    int manned = b->occupant_player_id >= 0; if (!manned) { throttle = 0; steer = 0; }
    float pull = 1.0f, heel = 0.0f; if (boat == BIGO_BOAT_SCHOONER) { sail_set(b, q->sec, &pull, &heel); int up = manned && throttle > -0.02f; b->throttle += ((up ? 1.0f : 0.0f) - b->throttle) * (up ? 0.012f : 0.02f); pull = 0.34f + (pull - 0.34f) * b->throttle; heel *= b->throttle; }
    float a = -b->yaw * 0.0174533f, fx = sinf(a), fz = -cosf(a), rx = cosf(a), rz = sinf(a), on = b->vx * fx + b->vz * fz, off = b->vx * rx + b->vz * rz, top = mu(fleet_drive(boat, 0)) * pull, gain = mu(fleet_drive(boat, 1)), at = on / top;
    throttle = shankpit_clampf(throttle, -1.0f, 1.0f); steer = shankpit_clampf(steer, -1.0f, 1.0f);
    if (throttle > 0.02f) on += gain * throttle * (at > 0 ? 1.0f - at * at : 1.6f);
    else if (throttle < -0.02f) { float back = -top * mu(fleet_drive(boat, 2)); if (on > back) on += gain * throttle * (on > 0 ? 1.8f : 0.7f); }
    else on *= (float)fleet_drive(boat, 3) * 0.0001f;
    off *= mu(fleet_drive(boat, 4));
    if ((v->flags & VESSEL_FLAG_GROUNDED) || (on > 0 && where == BIGO_WATER_SEA && bigo_city_ground_y(g_city, b->x + fx * (K->hl * 0.88f), b->z + fz * (K->hl * 0.88f)) > (K->decked ? -K->deep - 0.6f : -1.1f))) { on *= mu(water_boat_beach_pm()); off *= 0.8f; }
    b->steer_wheel += (steer - b->steer_wheel) * (K->big ? 0.03f : 0.14f);
    int way = (int)(fabsf(at) * 1000.0f), push = (int)(fabsf(throttle) * (float)fleet_drive(boat, 8)); if (way < push) way = push; if (way > 1000) way = 1000;                /* (its screw turns with the wheel: with the engine on it comes round even where a pier holds it) */
    float slow = (float)fleet_drive(boat, 5) * 0.1f, fast = (float)fleet_drive(boat, 6) * 0.1f, comes = way < 300 ? slow * (float)way / 300.0f : slow + (fast - slow) * (float)(way - 300) / 700.0f;
    float turn = b->steer_wheel * comes * (on < -0.02f || (on < 0.02f && throttle < 0) ? -1.0f : 1.0f);                        /* degrees a second, + = to the right */
    b->vx = fx * on + rx * off; b->vz = fz * on + rz * off;
    /* on the waves: vessel.h's */
    VesselState old = *v; float lean = mu(fleet_drive(boat, 7)), yaw;
    v->sea = (unsigned char)water_sea_state(where); v->helm_player_id = manned ? 0 : -1; v->throttle_cmd = v->rudder_cmd = v->throttle = v->rudder = 0;
    v->vel[0] = b->vx * S; v->vel[2] = b->vz * S; v->flags &= (unsigned char)~(VESSEL_FLAG_ANCHORED | VESSEL_FLAG_CAPSIZED); v->capsize_ticks = 0;
    if (K->big) { yaw = b->yaw - turn * TICK; v->yaw_deg = yaw + 180.0f; }
    else {
        v->angvel[1] = -turn * 0.0174533f / (1.0f - A->ang_damp * TICK); v->angvel[2] += turn * 0.0174533f * lean * TICK * 6.0f; if (throttle > 0 && !K->decked) v->angvel[0] -= throttle * (1.0f - fabsf(at) * 0.7f) * 0.022f;
        if (boat == BIGO_BOAT_SCHOONER) v->angvel[2] += (heel - b->roll) * 0.0174533f * TICK * 3.0f;
        v->helm_player_id = 0;                                                                                                               /* (or it would drop its anchor) */
        vessel_tick_one(v, A, TICK, q->sec); yaw = v->yaw_deg - 180.0f;
        if (boat != BIGO_BOAT_SKIFF) { float up = mu(fleet_float(boat, 8)), wet = bigo_wave_y(where, b->x, b->z, q->sec) * M - (v->pos[1] - A->hull_h * 0.5f); if (wet > 0) v->vel[1] *= 0.94f; if (v->vel[1] > up) v->vel[1] = up; }      /* (faster than any wave was meant for, it would be thrown out of the world) */
    }
    float nx = b->x + b->vx, nz = b->z + b->vz;
    #define SHUT(X, Z, W) bigo_fleet_shut(g_city, K, X, Z, W)
    if ((fabsf(b->vx) + fabsf(b->vz) > 0.0005f || fabsf(turn) > 0.01f || !K->decked) && SHUT(nx, nz, yaw)) {
        if (K->decked && fabsf(on) > 0.05f && g_run->now_ms - q->fleet.toast_aground_ms > 6000u && b->occupant_player_id == 0) { q->fleet.toast_aground_ms = g_run->now_ms; bigo_run_toast(g_run, g_run->now_ms, "SHE WILL NOT GO THERE"); }
        if (!SHUT(b->x, nz, yaw)) { nx = b->x; b->vx *= -0.25f; b->vz *= 0.97f; }                                                          /* along the wall */
        else if (!SHUT(nx, b->z, yaw)) { nz = b->z; b->vz *= -0.25f; b->vx *= 0.97f; }
        else { nx = b->x; nz = b->z; b->vx *= -0.3f; b->vz *= -0.3f; if (!SHUT(nx, nz, b->yaw)) { yaw = b->yaw; if (!K->big) { memcpy(v->q, old.q, sizeof v->q); v->yaw_deg = old.yaw_deg; } } }
        if (!K->big && v->pos[1] > old.pos[1] + 0.2f) { v->pos[1] = old.pos[1]; v->vel[1] = 0; }
    }
    #undef SHUT
    if (!manned && !(v->flags & VESSEL_FLAG_GROUNDED) && !K->big) { b->vx *= 0.97f; b->vz *= 0.97f; }
    v->pos[0] = nx * M; v->pos[2] = nz * M; v->vel[0] = b->vx * S; v->vel[2] = b->vz * S;
    b->x = nx; b->z = nz; b->yaw = yaw < 0 ? yaw + 360.0f : yaw >= 360.0f ? yaw - 360.0f : yaw;
    if (K->big) { b->y = KEEL; b->vy = 0; b->pitch = 0; b->roll = 0; v->pos[1] = 0; }
    else {
        float slam = v->vel[1] - old.vel[1]; if (slam > 1.1f && fabsf(on) > top * 0.35f && g_run->now_ms - q->splash[(q->splashes + BIGO_SPLASHES - 1) % BIGO_SPLASHES].ms > 260u) splash(g_run, nx + fx * K->hl * 0.6f, nz + fz * K->hl * 0.6f, 0.5f);
        b->y = (v->pos[1] - A->hull_h * 0.5f) / M + KEEL + sunk; b->vy = v->vel[1] / S; b->pitch = v->pitch_deg; b->roll = v->roll_deg;
    }
    q->was_x[k] = b->x; q->was_z[k] = b->z;
    b->grounded = 1; b->rpm += (900.0f + (fabsf(throttle) * 0.45f + fabsf(at > 1 ? 1 : at) * 0.55f) * 4600.0f - b->rpm) * (K->big ? 0.02f : 0.08f); b->gear = 1; b->braking = 0;
}
static void moor(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoSea *q = &r->sea; const PlayerState *h = &s->players[0]; int hx = bigo_city_block_of(c, h->x), hz = bigo_city_block_of(c, h->z); float reach = (float)water_boat_reach_u();
    for (int n = 0; n < 9; n++) {
        BigoMooring m[BIGO_MOORINGS_MAX]; int k = bigo_moorings(c, hx - 1 + n % 3, hz - 1 + n / 3, m, BIGO_MOORINGS_MAX);
        for (int i = 0; i < k; i++) {
            float dx = m[i].x - h->x, dz = m[i].z - h->z; int there = 0; if (dx * dx + dz * dz > reach * reach) continue;
            for (int b = 0; b < MAX_BUGGIES && !there; b++) there = s->buggies[b].active && s->buggies[b].boat && r->cars.home[b] == m[i].key;
            for (int b = 0; b < BIGO_CARS_SPENT && !there; b++) there = r->cars.spent[b] == m[i].key && now < r->cars.spent_until_ms[b];
            if (there) continue;
            int slot = bigo_cars_put(r, s, m[i].key, 0, m[i].kind == BIGO_BOAT_PATROL ? 1 : 2 + (int)(m[i].key * 2654435761u >> 24) % 7, m[i].x, 0.0f, m[i].z, m[i].yaw); if (slot < 0) return;
            BuggyState *b = &s->buggies[slot]; b->rally = 0; b->susp = 0; b->boat = m[i].kind; b->health = bigo_fleet_hull(b->boat); b->y = m[i].kind == BIGO_BOAT_SKIFF ? KEEL - 0.5f : KEEL; q->afloat[slot] = 0; q->fleet.way[slot] = q->fleet.mine[slot] = 0; q->boats_put++;
        }
    }
}

/* ---- everybody else ---------------------------------------------------------------------------------------------------------------------------- */
/* how deep somebody at (x, y, z) is in it; -1 = they are not (on a pier or a bridge, or there is none) */
static float depth(const BigoCity *c, float x, float y, float z) { return y < 0.6f && bigo_water_at(c, x, z, NULL) ? -y : -1.0f; }
static void bodies(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoSea *q = &r->sea; float deep = (float)water_dead_cu() * 0.01f;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        PlayerState *p = &s->players[i]; if (!p->active) { q->dry[i] = 0; q->wet_ms[i] = 0; continue; }
        if (p->in_vehicle || witness_ai_role_for_player(i) == WITNESS_AI_ROLE_SHARK) continue;      /* (it lives there) */
        float d = depth(c, p->x, p->y, p->z);
        if (d < deep) { q->wet_ms[i] = 0; if (p->on_ground) { q->dry[i] = 1; q->dry_x[i] = p->x; q->dry_z[i] = p->z; } continue; }
        if (p->state == STATE_DEAD) continue;
        if (!q->wet_ms[i] && p->on_ground && q->dry[i] && fabsf(p->x - q->dry_x[i]) + fabsf(p->z - q->dry_z[i]) < 4.0f) {      /* it walked in: no further */
            float y = bigo_city_ground_y(c, q->dry_x[i], q->dry_z[i]); p->x = q->dry_x[i]; p->z = q->dry_z[i]; if (p->y < y) p->y = y; p->vx = p->vz = 0; continue;
        }
        if (!q->wet_ms[i]) { q->wet_ms[i] = now ? now : 1u; splash(r, p->x, p->z, 0.8f); }
        p->vx *= 0.86f; p->vz *= 0.86f; if (p->vy < -0.09f) p->vy = -0.09f;
        if (now - q->wet_ms[i] >= (unsigned)water_drown_ms()) {
            if (bigo_run_target_kind(s, i) == 3) r->cars.not_yours[i] = 1;
            p->health = 0; p->state = STATE_DEAD; q->drowned++;
        }
    }
    if (r->duck.state != BIGO_DUCK_NONE) {      /* nor, against everything you know about ducks, does he */
        BigoDuck *d = &r->duck; if (bigo_city_ground_y(c, d->x, d->z) < -5.0f && bigo_water_at(c, d->x, d->z, NULL) && d->y < 1.0f) { if (q->duck) { d->x = q->duck_x; d->z = q->duck_z; d->y = bigo_city_ground_y(c, d->x, d->z); } } else { q->duck = 1; q->duck_x = d->x; q->duck_z = d->z; }
    }
    for (int i = 0; i < BIGO_CLONES_MAX && i < 64; i++) {      /* yours do not swim either */
        BigoClone *a = &r->clones[i]; if (!a->active) { q->ally[i] = 0; continue; }
        if (c->coast && bigo_sea_block(c, (int)floorf(a->x / (float)c->pitch))) { float y; if (!bigo_city_street_y(c, a->x, a->z, &y)) a->y = bigo_city_ground_y(c, a->x, a->z); }
        if (bigo_water_at(c, a->x, a->z, NULL) && bigo_city_ground_y(c, a->x, a->z) < -deep && a->y < 0.6f) { if (q->ally[i]) { a->x = q->ally_x[i]; a->z = q->ally_z[i]; a->y = bigo_city_ground_y(c, a->x, a->z); } }
        else { q->ally[i] = 1; q->ally_x[i] = a->x; q->ally_z[i] = a->z; }
    }
}
static void cars(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoSea *q = &r->sea; float deep = (float)water_flood_cu() * 0.01f;
    for (int k = 0; k < MAX_BUGGIES; k++) {
        BuggyState *b = &s->buggies[k];
        if (!b->active) { q->afloat[k] = 0; q->flood_ms[k] = 0; continue; }
        if (b->boat) { q->flood_ms[k] = 0; continue; }
        q->afloat[k] = 0;
        float d = depth(c, b->x, b->y - KEEL, b->z); if (d < deep) { q->flood_ms[k] = 0; continue; }
        if (!q->flood_ms[k]) { q->flood_ms[k] = now ? now : 1u; q->flooded++; splash(r, b->x, b->z, 1.0f); }
        unsigned gone = now - q->flood_ms[k]; int who = b->occupant_player_id;
        b->vx *= 0.93f; b->vz *= 0.93f; if (b->vy < -0.12f) b->vy = -0.12f;
        if (gone >= (unsigned)water_flood_ms() && who >= 0) {
            PlayerState *p = &s->players[who]; b->occupant_player_id = -1; p->in_vehicle = 0; p->vehicle_type = VEH_NONE; r->cars.foe[k] = 0;
            if (who == 0) { p->x = b->x; p->z = b->z; p->y = -(float)water_float_cu() * 0.01f; p->vx = p->vz = 0; p->vy = 0; bigo_run_toast(r, now, "YOUR CAR IS IN THE WATER"); }
            else { p->health = 0; p->state = STATE_DEAD; r->cars.not_yours[who] = 1; q->drowned++; }
        }
        if (gone >= (unsigned)water_sunk_ms()) { b->active = 0; r->cars.mine[k] = 0; }
    }
}

void bigo_sea_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoSea *q = &r->sea; const PlayerState *h = &s->players[0];
    q->on = c && c->built && (c->coast || c->canal); q->sec = (double)(now % 3600000u) * 0.001;
    if (!q->on) return;
    if (now >= q->next_moor_ms) { q->next_moor_ms = now + 700u; moor(r, s, c, now); }
    bigo_fleet_tick(r, s, c, now);
    cars(r, s, c, now); bodies(r, s, c, now);
    float top = bigo_water_y(c, h->x, h->z, q->sec); q->under = h->y + EYES < top - 0.05f && !h->in_vehicle;
    if (h->swims == SHANKPIT_SWIMS) { if (q->was != SHANKPIT_SWIMS) q->in_ms = now; q->swum += sqrtf(h->vx * h->vx + h->vz * h->vz); if (r->story.on && q->swum > 40.0f) r->story.did |= BIGO_DID_SWAM; }
    q->was = q->swims = h->swims;
}
