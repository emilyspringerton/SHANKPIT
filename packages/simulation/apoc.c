/* apoc.c -- see apoc.h. */
#include "apoc.h"
#include <math.h>
#include <string.h>

extern int apoc_heroes(void); extern int apoc_respawn_ms(void); extern int apoc_kind(int, int); extern int apoc_cooldown_ms(int, int); extern int apoc_power(int, int);
extern int apoc_range(int, int); extern int apoc_radius(int, int); extern int apoc_ms(int, int); extern int apoc_extra(int, int);
extern int apoc_power_hero_pct(void); extern int apoc_level_kills(void); extern int apoc_level_max(void); extern int apoc_level_power_pct(int);
extern int apoc_hero_kill_worth(void); extern int apoc_base_heal_units(void); extern int apoc_base_heal_ps(void);
extern int apoc_bot_aim_mdeg(void); extern int apoc_bot_think_ms(void); extern int apoc_bot_cast_gap_ms(void);
extern int apoc_bot_burst_ms(void); extern int apoc_bot_rest_ms(void);
extern int war_frost_ms(void); extern int war_rot_ms(void); extern int war_rot_tick_ms(void);

enum { X_STUN = 1, X_FINISH = 2, X_BOTH = 3, X_ROT = 4 };
#define DEG 0.0174533f
#define EYE 2.59f          /* physics.h EYE_HEIGHT */
#define FULL_HEALTH 100

static int due(unsigned now, unsigned at) { return (int)(now - at) >= 0; }
static unsigned rnd(ApocMatch *m) { unsigned r = m->rng; r ^= r << 13; r ^= r >> 17; r ^= r << 5; return m->rng = r ? r : 1u; }
static float rnd1(ApocMatch *m) { return (float)(rnd(m) % 2001u) / 1000.0f - 1.0f; }
static PlayerState *body(const ApocMatch *m, int h) { return &m->s->players[m->heroes[h].slot]; }
static int living(const PlayerState *p) { return p->active && p->state != STATE_DEAD; }
static int side_of(const ApocMatch *m, int h) { return m->war.heroes[h].side; }
static void aim_dir(const PlayerState *p, float *x, float *y, float *z) {
    float r = -p->yaw * DEG, q = p->pitch * DEG;
    *x = sinf(r) * cosf(q); *y = sinf(q); *z = -cosf(r) * cosf(q);
}
static void street(const ApocMatch *m, float x, float z, float *y) { if (!m->war.city || !bigo_city_street_y(m->war.city, x, z, y)) { if (!m->war.city) *y = 0.0f; } }

static void fx(ApocMatch *m, int kind, int side, float x, float y, float z, float x2, float y2, float z2, float radius) {
    m->fx[m->fx_head] = (ApocFx){ kind, side, x, y, z, x2, y2, z2, radius, m->war.now_ms };
    m->fx_head = (m->fx_head + 1) % APOC_FX;
}

/* the horde bit a hero */
static void on_bite(void *user, int h, int damage, int strain) {
    ApocMatch *m = user; (void)strain;
    if (m->hurt && living(body(m, h))) m->hurt(m->s, m->heroes[h].slot, -1, damage, m->war.now_ms);
}

void apoc_start(ApocMatch *m, const BigoCity *city, unsigned seed, unsigned now_ms, ApocHurtFn hurt, ApocClearFn clear) {
    memset(m, 0, sizeof *m);
    m->rng = seed | 1u; m->hurt = hurt; m->clear = clear;
    bigo_war_start(&m->war, city, seed, now_ms, on_bite, m);
}
int apoc_add_hero(ApocMatch *m, int slot, int side, int hero, int bot) {
    if (m->hero_count >= WAR_HEROES_MAX || slot < 0 || slot >= MAX_CLIENTS || side < 0 || side > 1) return -1;
    int h = m->hero_count++;
    memset(&m->heroes[h], 0, sizeof m->heroes[h]);
    m->heroes[h].slot = slot; m->heroes[h].bot = bot; m->heroes[h].hero = -1;
    m->heroes[h].foe_unit = m->heroes[h].foe_hero = -1;
    m->war.heroes[h].side = side;
    if (hero >= 0) apoc_choose(m, h, hero);
    return h;
}
void apoc_choose(ApocMatch *m, int h, int hero) {
    if (h < 0 || h >= m->hero_count || hero < 0 || hero >= apoc_heroes() || m->heroes[h].hero >= 0) return;
    m->heroes[h].hero = hero;
}
int apoc_level(const ApocMatch *m, int h) {
    int l = m->war.side[side_of(m, h)].kills / apoc_level_kills();
    return l > apoc_level_max() ? apoc_level_max() : l;
}
void apoc_base(const ApocMatch *m, int side, float *x, float *y, float *z, float *yaw) {
    *x = m->war.core_x[side] + (side ? -16.0f : 16.0f); *z = m->war.core_z[side]; *y = 0.0f;
    street(m, *x, *z, y);
    *y += 1.0f; *yaw = side ? 90.0f : -90.0f;      /* down the avenue, at them */
}

/* ---- what an ability does to what it lands on ---- */
static int finishing(int extra, int power, int hp, int max) {     /* double at the last of their health */
    if ((extra == X_FINISH || extra == X_BOTH) && max > 0) power += power * (max - (hp < 0 ? 0 : hp)) / max;
    return power;
}
static void hit_unit(ApocMatch *m, int h, int k, int i, int power, unsigned ms) {
    WarUnit *u = &m->war.units[i];
    int hero = m->heroes[h].hero, extra = apoc_extra(hero, k), side = side_of(m, h);
    if (!u->alive || u->side == side) return;
    float x = u->x, y = u->y, z = u->z;
    if (ms && extra == X_ROT) { u->rot_until_ms = m->war.now_ms + ms; u->rot_ms = m->war.now_ms + (unsigned)war_rot_tick_ms(); }
    if (ms && (extra == X_STUN || extra == X_BOTH)) u->stun_until_ms = m->war.now_ms + ms;
    power = finishing(extra, power, u->hp, u->max_hp) * apoc_level_power_pct(apoc_level(m, h)) / 100;
    if (power > 0 && bigo_war_hit(&m->war, i, power, side)) fx(m, 0, side, x, y, z, 0, 0, 0, 0);
}
static void hit_hero(ApocMatch *m, int h, int k, int v, int power, unsigned ms) {
    PlayerState *p = body(m, v);
    if (!living(p) || side_of(m, v) == side_of(m, h) || m->heroes[v].hero < 0) return;
    int extra = apoc_extra(m->heroes[h].hero, k);
    if (ms && (extra == X_STUN || extra == X_BOTH)) p->stunned_until_ms = m->war.now_ms + (ms > 1000u ? 1000u : ms);
    power = finishing(extra, power, p->health, FULL_HEALTH) * apoc_power_hero_pct() / 100;
    if (power > 0 && m->hurt) m->hurt(m->s, m->heroes[v].slot, m->heroes[h].slot, power, m->war.now_ms);
}
static float dist2(float ax, float ay, float az, float bx, float by, float bz) {
    float x = ax - bx, y = (ay - by) * 0.6f, z = az - bz;     /* the streets climb: height counts for less */
    return x * x + y * y + z * z;
}
static void hit_around(ApocMatch *m, int h, int k, float x, float y, float z, float r, int power, unsigned ms) {
    for (int i = 0; i < WAR_UNITS_MAX; i++) {
        const WarUnit *u = &m->war.units[i];
        if (u->alive && dist2(u->x, u->y, u->z, x, y, z) < r * r) hit_unit(m, h, k, i, power, ms);
    }
    for (int v = 0; v < m->hero_count; v++) { const PlayerState *p = body(m, v); if (dist2(p->x, p->y, p->z, x, y, z) < r * r) hit_hero(m, h, k, v, power, ms); }
}
/* the first thing of the other sides' near the line; unit in *u or hero in *v */
static float first_on_line(const ApocMatch *m, int side, const PlayerState *me, float ox, float oy, float oz, float dx, float dy, float dz, float range, float slack, int *u, int *v) {
    float best = range;
    *u = *v = -1;
    for (int pass = 0; pass < WAR_UNITS_MAX + m->hero_count; pass++) {
        float x, y, z;
        if (pass < WAR_UNITS_MAX) { const WarUnit *q = &m->war.units[pass]; if (!q->alive || q->side == side) continue; x = q->x; y = q->y; z = q->z; }
        else { int h = pass - WAR_UNITS_MAX; const PlayerState *p = body(m, h); if (p == me || !living(p) || side_of(m, h) == side || m->heroes[h].hero < 0) continue; x = p->x; y = p->y; z = p->z; }
        /* nearest approach of the ray to the upright line through the body */
        float fl2 = dx * dx + dz * dz; if (fl2 < 1e-6f) continue;
        float t = ((x - ox) * dx + (z - oz) * dz) / fl2;
        if (t < 0.0f || t > best) continue;
        float ex = ox + dx * t - x, ez = oz + dz * t - z, h = oy + dy * t - y;
        if (ex * ex + ez * ez > slack * slack || h < 0.1f - (slack - APOC_UNIT_R) || h > APOC_UNIT_H + (slack - APOC_UNIT_R)) continue;
        best = t;
        if (pass < WAR_UNITS_MAX) { *u = pass; *v = -1; } else { *v = pass - WAR_UNITS_MAX; *u = -1; }
    }
    return best;
}
/* where an ability lands: on the first body in your sights, else the point on the street you look at, no farther than range */
static void aim_point(const ApocMatch *m, int side, const PlayerState *p, float range, float *x, float *y, float *z) {
    float dx, dy, dz, d = range;
    aim_dir(p, &dx, &dy, &dz);
    if (dy < -0.01f && (EYE + 0.5f) / -dy < d) d = (EYE + 0.5f) / -dy;
    int u, v;
    float t = first_on_line(m, side, p, p->x, p->y + EYE, p->z, dx, dy, dz, d, 3.0f, &u, &v);
    if (u >= 0 || v >= 0) d = t;
    float flat = sqrtf(dx * dx + dz * dz);
    if (flat < 0.01f) d = 0.0f;
    *x = p->x + dx * d; *z = p->z + dz * d; *y = p->y;
    street(m, *x, *z, y);
}

int apoc_cast(ApocMatch *m, ServerState *s, int h, int k, unsigned now_ms) {
    if (h < 0 || h >= m->hero_count || k < 0 || k > 2 || m->war.over || !m->started) return 0;
    m->s = s;
    ApocHero *a = &m->heroes[h];
    PlayerState *p = body(m, h);
    if (a->hero < 0 || !living(p) || !due(now_ms, a->ready_ms[k]) || !due(now_ms, p->stunned_until_ms)) return 0;
    int hero = a->hero, side = side_of(m, h), power = apoc_power(hero, k), kind = apoc_kind(hero, k);
    float range = (float)apoc_range(hero, k), radius = (float)apoc_radius(hero, k), dx, dy, dz, x, y, z;
    unsigned ms = (unsigned)apoc_ms(hero, k);
    aim_dir(p, &dx, &dy, &dz);
    switch (kind) {
    case APOC_BOLT: {
        int u, v;
        float ey = p->y + EYE, t = first_on_line(m, side, p, p->x, ey, p->z, dx, dy, dz, range, radius < APOC_UNIT_R ? APOC_UNIT_R : radius, &u, &v);
        if ((u >= 0 || v >= 0) && m->clear && !m->clear(p->x, ey, p->z, p->x + dx * t, ey + dy * t, p->z + dz * t)) u = v = -1;
        fx(m, kind, side, p->x, ey - 0.5f, p->z, p->x + dx * t, ey + dy * t, p->z + dz * t, 0);
        if (u >= 0) hit_unit(m, h, k, u, power, ms);
        if (v >= 0) hit_hero(m, h, k, v, power, ms);
        break; }
    case APOC_DASH: {
        float n = sqrtf(dx * dx + dz * dz); if (n < 0.01f) return 0;
        a->dash_x = dx / n; a->dash_z = dz / n; a->dash_k = k; a->dash_until_ms = now_ms + ms;
        memset(a->dash_hit, 0, sizeof a->dash_hit); memset(a->dash_hit_hero, 0, sizeof a->dash_hit_hero);
        fx(m, kind, side, p->x, p->y + 1.0f, p->z, 0, 0, 0, radius);
        break; }
    case APOC_PULL: {
        aim_point(m, side, p, range, &x, &y, &z);
        for (int i = 0; i < WAR_UNITS_MAX; i++) {
            WarUnit *u = &m->war.units[i]; float ny = 0;
            if (!u->alive || u->side == side || dist2(u->x, u->y, u->z, x, y, z) > radius * radius) continue;
            float ux = u->x - p->x, uz = u->z - p->z, d = sqrtf(ux * ux + uz * uz), to = 7.0f;
            if (d > to) {                          /* to your feet, if there is street there */
                float nx = p->x + ux / d * to, nz = p->z + uz / d * to;
                if (!m->war.city || bigo_city_street_y(m->war.city, nx, nz, &ny)) { u->x = nx; u->z = nz; u->y = ny; }
            }
            u->stun_until_ms = now_ms + 700u;
            hit_unit(m, h, k, i, power, 0);
        }
        for (int v = 0; v < m->hero_count; v++) {
            PlayerState *q = body(m, v);
            if (side_of(m, v) == side || !living(q) || dist2(q->x, q->y, q->z, x, y, z) > radius * radius) continue;
            float ux = p->x - q->x, uz = p->z - q->z, d = sqrtf(ux * ux + uz * uz);
            if (d > 1.0f) { q->vx += ux / d * 2.0f; q->vz += uz / d * 2.0f; q->vy += 0.5f; }
            hit_hero(m, h, k, v, power, 0);
        }
        fx(m, kind, side, x, y + 0.3f, z, p->x, p->y + 1.0f, p->z, radius);
        break; }
    case APOC_BURST:
        aim_point(m, side, p, range, &x, &y, &z);
        hit_around(m, h, k, x, y, z, radius, power, ms);
        fx(m, kind, side, x, y + 0.3f, z, 0, 0, 0, radius);
        break;
    case APOC_ZONE: case APOC_FUSE: {
        int i = 0;
        while (i < APOC_ZONES && m->zones[i].kind) i++;
        if (i == APOC_ZONES) return 0;
        aim_point(m, side, p, range, &x, &y, &z);
        m->zones[i] = (ApocZone){ kind, side, h, k, x, y, z, radius, now_ms + ms, now_ms };
        break; }
    case APOC_HEAL: {
        for (int v = 0; v < m->hero_count; v++) {
            PlayerState *q = body(m, v);
            if (side_of(m, v) != side || !living(q) || (v != h && dist2(q->x, q->y, q->z, p->x, p->y, p->z) > radius * radius)) continue;
            q->health = q->health + power > FULL_HEALTH ? FULL_HEALTH : q->health + power;
        }
        int up = power * apoc_level_power_pct(apoc_level(m, h)) / 100;
        for (int i = 0; i < WAR_UNITS_MAX; i++) {
            WarUnit *u = &m->war.units[i];
            if (!u->alive || u->side != side || dist2(u->x, u->y, u->z, p->x, p->y, p->z) > radius * radius) continue;
            u->hp = u->hp + up > u->max_hp ? u->max_hp : u->hp + up;
        }
        fx(m, kind, side, p->x, p->y + 0.3f, p->z, 0, 0, 0, radius > 4.0f ? radius : 4.0f);
        break; }
    case APOC_SHIELD:
        p->shield = p->shield + power > 100 ? 100 : p->shield + power;
        fx(m, kind, side, p->x, p->y + 1.0f, p->z, 0, 0, 0, 4.0f);
        break;
    case APOC_BLINK: {                             /* to the body of your horde that is farthest forward */
        int best = -1; float bd = 1e18f; int foe = 1 - side;
        for (int i = 0; i < WAR_UNITS_MAX; i++) {
            const WarUnit *u = &m->war.units[i];
            float d = dist2(u->x, 0, u->z, m->war.core_x[foe], 0, m->war.core_z[foe]);
            if (u->alive && u->side == side && u->strain != 5 && d < bd) { bd = d; best = i; }   /* a CLIMBER may be on a roof's edge */
        }
        if (best < 0) return 0;
        fx(m, kind, side, p->x, p->y + 1.0f, p->z, 0, 0, 0, 5.0f);
        p->x = m->war.units[best].x; p->y = m->war.units[best].y + 1.0f; p->z = m->war.units[best].z;
        p->vx = p->vy = p->vz = 0.0f;
        fx(m, kind, side, p->x, p->y + 1.0f, p->z, 0, 0, 0, 5.0f);
        break; }
    case APOC_VEIL:
        a->veil_until_ms = now_ms + ms;
        fx(m, kind, side, p->x, p->y + 1.0f, p->z, 0, 0, 0, 9.0f);
        break;
    default: return 0;
    }
    a->ready_ms[k] = now_ms + (unsigned)apoc_cooldown_ms(hero, k);
    a->casts[k]++;
    return 1;
}

int apoc_shot(ApocMatch *m, ServerState *s, int slot, float ox, float oy, float oz, float dx, float dy, float dz, float range, int damage, float *at) {
    int h = 0, u, v;
    m->s = s;
    while (h < m->hero_count && m->heroes[h].slot != slot) h++;
    if (h == m->hero_count || !m->started || m->war.over || damage < 0) return 0;
    int side = side_of(m, h), foe = 1 - side;
    float t = first_on_line(m, side, &s->players[slot], ox, oy, oz, dx, dy, dz, range, APOC_UNIT_R, &u, &v);
    if (v >= 0) return 0;                          /* the other player is in the way: the engine's own business */
    if (u < 0) {                                   /* the core: an upright cylinder */
        float cy = 0, cx = m->war.core_x[foe], cz = m->war.core_z[foe], fl2 = dx * dx + dz * dz;
        street(m, cx, cz, &cy);
        if (fl2 < 1e-6f) return 0;
        t = ((cx - ox) * dx + (cz - oz) * dz) / fl2;
        float ex = ox + dx * t - cx, ez = oz + dz * t - cz, e2 = ex * ex + ez * ez, y = oy + dy * t - cy;
        if (t < 0 || e2 > APOC_CORE_R * APOC_CORE_R || y < 0 || y > APOC_CORE_H) return 0;
        t -= sqrtf((APOC_CORE_R * APOC_CORE_R - e2) / fl2);
        if (t > range) return 0;
        if (at) *at = t < 0 ? 0 : t;
        return damage ? bigo_war_shoot_core(&m->war, foe, damage) : 1;
    }
    if (at) *at = t;
    if (!damage) return 1;
    float x = m->war.units[u].x, y = m->war.units[u].y, z = m->war.units[u].z;
    if (bigo_war_hit(&m->war, u, damage, side)) fx(m, 0, side, x, y, z, 0, 0, 0, 0);
    return 1;
}
void apoc_splash(ApocMatch *m, ServerState *s, int slot, float x, float y, float z, float radius, int damage) {
    int h = 0;
    m->s = s;
    while (h < m->hero_count && m->heroes[h].slot != slot) h++;
    if (h == m->hero_count || !m->started || radius <= 0.0f) return;
    int side = side_of(m, h), foe = 1 - side;
    for (int i = 0; i < WAR_UNITS_MAX; i++) {
        WarUnit *u = &m->war.units[i];
        float d = sqrtf(dist2(u->x, u->y + 2.0f, u->z, x, y, z)), ux = u->x, uy = u->y, uz = u->z;
        if (!u->alive || u->side == side || d > radius) continue;
        if (bigo_war_hit(&m->war, i, (int)((float)damage * (1.0f - 0.6f * d / radius)), side)) fx(m, 0, side, ux, uy, uz, 0, 0, 0, 0);
    }
    float cy = y; street(m, m->war.core_x[foe], m->war.core_z[foe], &cy);
    if (dist2(m->war.core_x[foe], cy, m->war.core_z[foe], x, y, z) < (radius + APOC_CORE_R) * (radius + APOC_CORE_R)) bigo_war_shoot_core(&m->war, foe, damage);
}

/* ---- the rival ---- */
static void bot_look(ApocMatch *m, ApocHero *a, PlayerState *p, float x, float y, float z) {
    float dx = x - p->x, dy = y - (p->y + EYE), dz = z - p->z, flat = sqrtf(dx * dx + dz * dz);
    (void)m;
    p->yaw = atan2f(-dx, -dz) / DEG + a->err_yaw;
    p->pitch = atan2f(dy, flat) / DEG + a->err_pitch;
}
static void bot_think(ApocMatch *m, int h, unsigned now) {
    ApocHero *a = &m->heroes[h];
    PlayerState *p = body(m, h);
    int side = side_of(m, h), foe = 1 - side;
    p->in_fwd = p->in_strafe = 0.0f; p->in_jump = p->in_shoot = p->in_reload = p->in_use = p->in_ability = 0; p->crouching = 0;
    if (!living(p) || m->war.over) return;
    if (p->current_weapon != WPN_AR) p->current_weapon = WPN_AR;
    if (due(now, a->think_ms)) {
        a->think_ms = now + (unsigned)apoc_bot_think_ms();
        float e = (float)apoc_bot_aim_mdeg() * 0.001f;
        a->err_yaw = rnd1(m) * e; a->err_pitch = rnd1(m) * e * 0.5f;
        a->foe_unit = a->foe_hero = -1;
        float best = 1e18f;
        for (int i = 0; i < WAR_UNITS_MAX; i++) {
            const WarUnit *u = &m->war.units[i];
            if (!u->alive || u->side == side) continue;
            float d = dist2(u->x, u->y, u->z, p->x, p->y, p->z);
            if (d < best) { best = d; a->foe_unit = i; }
        }
        for (int v = 0; v < m->hero_count; v++) {
            const PlayerState *q = body(m, v);
            if (side_of(m, v) == side || !living(q) || m->war.heroes[v].hidden) continue;
            float d = dist2(q->x, q->y, q->z, p->x, p->y, p->z);
            if (d < 110.0f * 110.0f && d * 0.5f < best) { best = d * 0.5f; a->foe_hero = v; a->foe_unit = -1; }   /* they matter more */
        }
        /* walked into something: a step to the side */
        if (fabsf(p->x - a->px) + fabsf(p->z - a->pz) < 0.5f && !due(now, a->stuck_ms)) a->side_step = (rnd(m) & 1u) ? 1 : -1; else a->side_step = 0;
        a->px = p->x; a->pz = p->z;
    }
    if (a->foe_unit >= 0 && !m->war.units[a->foe_unit].alive) a->foe_unit = -1;
    /* hurt: home. Whole again: back out */
    int hurt = p->health < 35, sieged = bigo_war_sieged(&m->war, side);
    float tx = m->war.core_x[foe], tz = m->war.core_z[foe], ty = p->y, d;
    int have = a->foe_unit >= 0 || a->foe_hero >= 0;
    if (a->foe_hero >= 0) { const PlayerState *q = body(m, a->foe_hero); tx = q->x; ty = q->y; tz = q->z; }
    else if (a->foe_unit >= 0) { const WarUnit *u = &m->war.units[a->foe_unit]; tx = u->x; ty = u->y; tz = u->z; }
    d = sqrtf((tx - p->x) * (tx - p->x) + (tz - p->z) * (tz - p->z));
    if (!have && d < 60.0f) { street(m, tx, tz, &ty); }
    bot_look(m, a, p, tx, ty + 3.2f, tz);
    float gx = tx, gz = tz, close_m = have ? 45.0f : 40.0f;   /* not "near": windows.h defines that away */
    if (hurt || (sieged && d > 80.0f)) { gx = m->war.core_x[side]; gz = m->war.core_z[side]; close_m = 12.0f; }
    float wx, wz, gd = sqrtf((gx - p->x) * (gx - p->x) + (gz - p->z) * (gz - p->z)), mx = 0, mz = 0;
    if (gd > close_m) {
        if (m->war.city && bigo_city_route(m->war.city, p->x, p->y, p->z, gx, 1e9f, gz, &wx, &wz)) { gx = wx; gz = wz; }
        mx = gx - p->x; mz = gz - p->z;
        a->stuck_ms = now + 400u;
    } else if (have && gd < 16.0f) { mx = p->x - tx; mz = p->z - tz; }
    float n = sqrtf(mx * mx + mz * mz), fx1 = -sinf(p->yaw * DEG), fz1 = -cosf(p->yaw * DEG);
    if (n > 0.5f) {
        mx /= n; mz /= n;
        if (a->side_step) { float t = mx; mx = mz * (float)a->side_step; mz = -t * (float)a->side_step; }
        p->in_fwd = mx * fx1 + mz * fz1; p->in_strafe = mx * -fz1 + mz * fx1;
    } else if (a->foe_hero >= 0) p->in_strafe = (now / 900u) & 1u ? 1.0f : -1.0f;
    /* the trigger, in bursts */
    int see = d < 130.0f && (have || bigo_war_sieged(&m->war, foe)) && (!m->clear || m->clear(p->x, p->y + EYE, p->z, tx, ty + 3.0f, tz));
    if (due(now, a->burst_ms)) { a->shooting = !a->shooting; a->burst_ms = now + (unsigned)(a->shooting ? apoc_bot_burst_ms() : apoc_bot_rest_ms()); }
    if (p->ammo[WPN_AR] <= 0) p->in_reload = 1;
    else if (see && a->shooting) p->in_shoot = 1;
    /* and what this hero can do that others cannot */
    if (due(now, a->cast_ms)) {
        for (int k = 2; k >= 0; k--) {
            int kind = apoc_kind(a->hero, k), want = 0;
            float reach = (float)(apoc_range(a->hero, k) + apoc_radius(a->hero, k));
            if (kind == APOC_HEAL) want = p->health < 65;
            else if (kind == APOC_SHIELD) want = p->shield < 20 && have && d < 60.0f;
            else if (kind == APOC_VEIL) want = p->health < 55 && have;
            else if (kind == APOC_BLINK) want = !hurt && !have;
            else if (kind == APOC_DASH) want = have && !hurt && d < 26.0f && d > 8.0f;
            else want = have && see && d < reach * 0.9f;
            if (want && apoc_cast(m, m->s, h, k, now)) { a->cast_ms = now + (unsigned)apoc_bot_cast_gap_ms(); break; }
        }
    }
}
void apoc_think(ApocMatch *m, ServerState *s, unsigned now_ms) {
    m->s = s;
    if (!m->started) return;
    for (int h = 0; h < m->hero_count; h++) if (m->heroes[h].bot) bot_think(m, h, now_ms);
}

void apoc_tick(ApocMatch *m, ServerState *s, unsigned now_ms) {
    m->s = s;
    if (!m->started) {
        int all = m->hero_count > 0;
        for (int h = 0; h < m->hero_count; h++) all &= m->heroes[h].hero >= 0;
        if (!all) return;
        m->started = 1;                            /* the clock starts when the last hero is chosen */
        WarHero keep[WAR_HEROES_MAX];
        memcpy(keep, m->war.heroes, sizeof keep);
        bigo_war_start(&m->war, m->war.city, m->war.seed, now_ms, on_bite, m);
        memcpy(m->war.heroes, keep, sizeof keep);
    }
    if (m->war.over) return;
    float dt = (float)(now_ms - m->war.now_ms) * 0.001f; if (dt > 0.1f) dt = 0.1f;
    for (int h = 0; h < m->hero_count; h++) {
        ApocHero *a = &m->heroes[h];
        PlayerState *p = body(m, h);
        WarHero *w = &m->war.heroes[h];
        int alive = living(p), side = w->side;
        if (alive && !a->was_alive) {              /* back, or here for the first time: at the base, whole */
            float yaw; apoc_base(m, side, &p->x, &p->y, &p->z, &yaw);
            p->yaw = yaw; p->pitch = 0; p->vx = p->vy = p->vz = 0; p->health = FULL_HEALTH; p->shield = 100; p->current_weapon = WPN_AR;
            a->dash_until_ms = a->veil_until_ms = 0;
        } else if (!alive && a->was_alive) {
            a->deaths++;
            p->respawn_time = now_ms + (unsigned)apoc_respawn_ms();
            int by = -1;                           /* one on one it can only be the other player, if anybody of theirs is near */
            for (int v = 0; v < m->hero_count; v++) if (side_of(m, v) != side && body(m, v)->kills > m->heroes[v].hero_kills) { by = v; m->heroes[v].hero_kills = body(m, v)->kills; }
            if (by >= 0) m->war.side[side_of(m, by)].kills_banked += apoc_hero_kill_worth();
        }
        a->was_alive = alive;
        w->active = alive; w->hidden = !due(now_ms, a->veil_until_ms); w->x = p->x; w->y = p->y; w->z = p->z;
        if (!alive) continue;
        for (int c = 0; c < 2; c++) {              /* a core is solid */
            float cx = p->x - m->war.core_x[c], cz = p->z - m->war.core_z[c], cd = sqrtf(cx * cx + cz * cz), solid = APOC_CORE_R + 1.0f;
            if (cd < solid && cd > 0.01f) { p->x = m->war.core_x[c] + cx / cd * solid; p->z = m->war.core_z[c] + cz / cd * solid; }
        }
        if (a->dash_until_ms && !due(now_ms, a->dash_until_ms)) {
            int k = a->dash_k, power = apoc_power(a->hero, k); float r = (float)apoc_radius(a->hero, k);
            p->vx = a->dash_x * 3.2f; p->vz = a->dash_z * 3.2f;
            for (int i = 0; i < WAR_UNITS_MAX; i++) {
                const WarUnit *u = &m->war.units[i];
                if (!u->alive || a->dash_hit[i] || dist2(u->x, u->y, u->z, p->x, p->y, p->z) > r * r) continue;
                a->dash_hit[i] = 1; hit_unit(m, h, k, i, power, apoc_extra(a->hero, k) ? 1200u : 0u);
            }
            for (int v = 0; v < m->hero_count; v++) {
                const PlayerState *q = body(m, v);
                if (a->dash_hit_hero[v] || v == h || dist2(q->x, q->y, q->z, p->x, p->y, p->z) > r * r) continue;
                a->dash_hit_hero[v] = 1; hit_hero(m, h, k, v, power, apoc_extra(a->hero, k) ? 700u : 0u);
            }
        } else if (a->dash_until_ms) { a->dash_until_ms = 0; p->vx *= 0.25f; p->vz *= 0.25f; }
        float bx = p->x - m->war.core_x[side], bz = p->z - m->war.core_z[side], br = (float)apoc_base_heal_units();
        if (p->health < FULL_HEALTH && bx * bx + bz * bz < br * br) {
            a->heal_acc += dt * (float)apoc_base_heal_ps();
            int n = (int)a->heal_acc; a->heal_acc -= (float)n;
            p->health = p->health + n > FULL_HEALTH ? FULL_HEALTH : p->health + n;
        }
    }
    bigo_war_tick(&m->war, now_ms);
    for (int i = 0; i < APOC_ZONES; i++) {
        ApocZone *z = &m->zones[i];
        if (!z->kind) continue;
        int power = apoc_power(m->heroes[z->by].hero, z->k);
        if (z->kind == APOC_FUSE) {
            if (!due(now_ms, z->until_ms)) continue;
            hit_around(m, z->by, z->k, z->x, z->y, z->z, z->radius, power, 0);
            fx(m, APOC_FUSE, z->side, z->x, z->y + 0.5f, z->z, 0, 0, 0, z->radius);
            z->kind = 0;
        } else {
            if (due(now_ms, z->tick_ms)) { z->tick_ms = now_ms + 500u; hit_around(m, z->by, z->k, z->x, z->y, z->z, z->radius, power / 2, 0); }
            if (due(now_ms, z->until_ms)) z->kind = 0;
        }
    }
}
