/* bigo_treasure.c -- see bigo_treasure.h. */
#include "bigo_run.h"
#include "witness_ai.h"
#include "../world/bigo_water.h"
#include "../common/shared_movement.h"

#include <math.h>
#include <string.h>

int isle_dig_ms(void); int isle_dig_reach_cu(void); int isle_crew(int, int); int isle_crew_gap_ms(void); int isle_chest_cash(int, int); int isle_chest_gun_pct(int); int isle_chest_xp(void); int isle_bottle_pct(void); int isle_bottle_reach_cu(void);
int isle_dead(int, int, int); int isle_guards(int); int isle_wanted_stars(void);
int story_guns(void); int story_gun_order(int); int bigo_director_bonus(int);

static unsigned mix(unsigned h, unsigned k) { h ^= k * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16); }
int bigo_treasure_done(const BigoIsles *t, unsigned id) { for (int k = 0; k < t->dug_n && k < BIGO_DUG_MAX; k++) if (t->dug[k] == id) return 1; return 0; }
static int in(const unsigned *list, int n, int cap, unsigned id) { for (int k = 0; k < n && k < cap; k++) if (list[k] == id) return 1; return 0; }

/* ---- bottles ---------------------------------------------------------------------------------------------------------------------- */
/* the nearest X nobody has dug at, out from here: that is what every map shows */
static int nearest_x(const BigoIsles *t, const BigoCity *c, float x, float z, BigoIsle *out) {
    int a, b; float best = 1e18f; bigo_isle_cell(c, x, z, &a, &b); if (a < 0) a = 0;
    for (int i = a - 2; i <= a + 3; i++) for (int j = b - 3; j <= b + 3; j++) {
        const BigoIsle *q = bigo_isle(c, i, j); if (!q || q->id == t->at || bigo_treasure_done(t, q->id)) continue;
        float d = (q->tx - x) * (q->tx - x) + (q->tz - z) * (q->tz - z); if (d < best) { best = d; *out = *q; }
    }
    return best < 1e17f;
}
static void put_bottle(BigoIsles *t, unsigned id, float x, float z, float hx, float hz) {
    if (t->bottles >= BIGO_BOTTLES_MAX || (x - hx) * (x - hx) + (z - hz) * (z - hz) > 420.0f * 420.0f || in(t->drunk, t->drunk_n, 32, id)) return;
    t->bottle[t->bottles].id = id; t->bottle[t->bottles].x = x; t->bottle[t->bottles].z = z; t->bottles++;
}
void bigo_treasure_bottles(BigoIsles *t, const BigoCity *c, float hx, float hz) {
    float P = (float)c->pitch; int bz = (int)floorf(hz / P), a, b; BigoPier p; t->bottles = 0;
    for (int k = bz - 2; k <= bz + 2; k++) if (bigo_pier(c, k, &p) && (int)(mix(p.h, 0xB07u) % 100u) < isle_bottle_pct()) put_bottle(t, mix(p.h, 0xB08u) | 1u, p.x1 + 14.0f + (float)(p.h >> 5 & 31u), p.z + (float)p.way * (26.0f + (float)(p.h >> 10 & 31u)), hx, hz);
    bigo_isle_cell(c, hx, hz, &a, &b);
    for (int i = a - 1; i <= a + 1; i++) for (int j = b - 1; j <= b + 1; j++) { const BigoIsle *q = bigo_isle(c, i, j); if (q && q->by > 0) put_bottle(t, mix(q->id, 0xB09u) | 1u, q->bx, q->bz, hx, hz); }
}
static void fish(BigoRun *r, const PlayerState *h, const BigoCity *c, unsigned now) {
    BigoIsles *t = &r->isles; float reach = (float)isle_bottle_reach_cu() * 0.01f;
    for (int k = 0; k < t->bottles; k++) {
        float dx = t->bottle[k].x - h->x, dz = t->bottle[k].z - h->z; BigoIsle q; memset(&q, 0, sizeof q);
        if (dx * dx + dz * dz > reach * reach || h->y > 6.0f || h->y < -9.0f || !nearest_x(t, c, h->x, h->z, &q)) continue;
        t->drunk[t->drunk_n++ % 32] = t->bottle[k].id; t->bottled++; t->look_ms = 0;
        t->map = q.id; t->map_a = q.a; t->map_b = q.b; t->map_x = q.tx; t->map_z = q.tz; t->map_ms = now;
        bigo_run_fx(r, BIGO_FX_PICKUP, h->x, 0.5f, h->z, h->x, 26.0f, h->z, 3.0f, now, 700u); bigo_run_toast(r, now, "A MAP IN A BOTTLE: X MARKS IT");
        return;
    }
}

/* ---- the chest ------------------------------------------------------------------------------------------------------------------------- */
static void open_it(BigoRun *r, ServerState *s, unsigned now) {
    BigoIsles *t = &r->isles; PlayerState *h = &s->players[0]; unsigned roll = mix(t->at, 0xC4E5u); int most = BIGO_DUG_MAX;
    t->dug[t->dug_n++ % most] = t->at; if (t->dug_n >= 2 * most) t->dug_n -= most;      /* (the oldest is forgotten) */
    t->dig_ms = 0; t->on_x = 0; t->chest_ms = now; t->cash = t->gun = 0;
    if (t->map == t->at) t->map = 0;
    if (r->cozy.on) { bigo_cozy_dug(r, now); bigo_run_fx(r, BIGO_FX_PICKUP, t->cx, t->cy, t->cz, t->cx, t->cy + 20.0f, t->cz, 4.0f, now, 1000u); return; }      /* SNUGPIT: whoever buried it is glad that somebody has it */
    if (r->story.on) {
        t->cash = isle_chest_cash((int)(roll % 100u), t->ring); bigo_story_earn(r, t->cash, now); r->story.did |= BIGO_DID_DUG;
        if ((int)(roll / 100u % 100u) < isle_chest_gun_pct(t->ring)) for (int k = 0; k < story_guns(); k++) {
            int w = story_gun_order(k); if (bigo_story_owns(r, w)) continue;
            r->story.owns |= 1u << w; r->story.did |= BIGO_DID_GUN; h->ammo[w] = WPN_STATS[w].ammo_max; if (w == WPN_MISSILE) r->launcher = 1; t->gun = 1 + w; break;
        }
    } else { bigo_run_pay(r, isle_chest_xp(), 60); r->pending_scrap++; }
    witness_ai_fill_hero_shield(s, now);
    t->crew = t->crew_all = isle_crew(t->kind, (int)(roll >> 9 & 127u) % 100); t->crew_ms = now + 900u;
    bigo_run_fx(r, BIGO_FX_PICKUP, t->cx, t->cy, t->cz, t->cx, t->cy + 40.0f, t->cz, 5.0f, now, 1200u); bigo_run_toast(r, now, "TREASURE. ITS CREW WANTS IT BACK");
}
/* one of those who buried it: out of the ground, near, not in the sea */
static void rise(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoIsles *t = &r->isles; const PlayerState *h = &s->players[0]; int k = t->crew_all - t->crew;
    for (int tries = 0; tries < 12; tries++) {
        float e = 6.2831853f * ((float)k / (float)(t->crew_all ? t->crew_all : 1) + 0.083f * (float)tries) + (float)(t->at & 63u) * 0.1f, d = 11.0f + (float)(tries % 3) * 4.0f, x = t->cx + cosf(e) * d, z = t->cz + sinf(e) * d, y; CitizenAvatar who;
        if (!bigo_city_stand_y(c, x, z, &y) || fabsf(y - t->cy) > 9.0f) continue;
        witness_ai_person(mix(t->at, 0xCE3u + (unsigned)k), 0, &who);
        int id = witness_ai_spawn_turned(s, &who, x, y + 0.3f, z, atan2f(h->x - x, h->z - z) * 57.29578f, now);
        if (id > 0) { r->alive[id] = 1; bigo_run_fx(r, BIGO_FX_RISE, x, y, z, x, y + 6.0f, z, 3.0f, now, 700u); }
        break;
    }
    t->crew--; t->crew_ms = now + (unsigned)isle_crew_gap_ms();
    if (!t->crew) witness_ai_alert_horde(s, 0, 60.0f, now + 9000u, now);      /* and now they all look at you */
}

static const BigoCity *g_ground;      /* the city of the last tick */
int bigo_treasure_use(BigoRun *r, ServerState *s, unsigned now) {
    BigoIsles *t = &r->isles; const PlayerState *h = &s->players[0];
    if (r->phase != BIGO_PHASE_PLAY || !t->on_x || h->in_vehicle || h->state == STATE_DEAD) return 0;
    if (!t->dig_ms) {      /* the hole is before your feet, not under them */
        float a = h->yaw * 0.0174533f; t->cyaw = h->yaw; t->dig_ms = now ? now : 1u; t->cx = h->x - sinf(a) * 5.4f; t->cz = h->z - cosf(a) * 5.4f; t->cy = g_ground ? bigo_city_ground_y(g_ground, t->cx, t->cz) : t->y; t->chest_ms = 0;
        if (fabsf(t->cy - h->y) > 5.0f) { t->cx = t->x; t->cy = t->y; t->cz = t->z; }
    }
    return 1;
}
void bigo_treasure_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoIsles *t = &r->isles; const PlayerState *h = &s->players[0]; g_ground = c;
    if (!c || !c->built || !c->isles) { t->at = 0; t->on_x = 0; return; }
    if (now >= t->look_ms || t->look_ms - now > 1000u) {
        t->look_ms = now + 150u; const BigoIsle *q = bigo_isle_on(c, h->x, h->z); BigoIsle k; if (q && h->y > -3.0f) { k = *q; q = &k; } else q = NULL;
        if (q && t->at != q->id) {
            t->at = q->id; t->a = q->a; t->b = q->b; t->kind = q->kind; t->ring = q->ring; t->x = q->tx; t->y = q->ty; t->z = q->tz;
            if (t->was != t->at || now - t->at_ms > 90000u) { t->at_ms = now; t->landed++; t->guards = in(t->cleared, t->cleared_n, 8, t->at) ? 0 : isle_guards(q->kind); }
            t->was = t->at;
        }
        if (q && q->kind == BIGO_ISLE_POST) {      /* the gate, the yard, the barracks, behind the containers, outside the wall */
            static const float at[5][2] = { { -46.0f, 0 }, { 10.0f, 12.0f }, { 34.0f, -12.0f }, { 2.0f, -28.0f }, { -74.0f, 10.0f } }; int k = (int)(now / 11000u) % 5; bigo_isle_at(q, at[k][0], at[k][1], &t->round_x, &t->round_z);
        }
        if (!q) t->at = 0;
        bigo_treasure_bottles(t, c, h->x, h->z);
    }
    float dx = h->x - t->x, dz = h->z - t->z, reach = (float)isle_dig_reach_cu() * 0.01f;
    t->on_x = t->at && !bigo_treasure_done(t, t->at) && dx * dx + dz * dz < reach * reach && fabsf(h->y - t->y) < 5.0f && !h->in_vehicle && h->state != STATE_DEAD;
    if (!t->on_x) t->dig_ms = 0;
    else if (t->dig_ms && now - t->dig_ms >= (unsigned)isle_dig_ms()) open_it(r, s, now);
    if (t->crew > 0 && now >= t->crew_ms) rise(r, s, c, now);
    fish(r, h, c, now);
}
/* who is there. After STORY has said what its streets want, before The Men are counted */
void bigo_treasure_orders(BigoRun *r, ServerState *s, unsigned now) {
    BigoIsles *t = &r->isles; const PlayerState *h = &s->players[0]; if (!t->at) return;
    if (r->story.on) { witness_ai_set_zombie_target(isle_dead(t->kind, 0, day_night_clock_phase(&s->story_clock) == DNC_NIGHT ? 2 : 1)); }
    else { int was = 12 + bigo_director_bonus(bigo_run_secs(r, now)); witness_ai_set_target_bonus(was - 12 + isle_dead(t->kind, was, 0) - was); }
    if (r->story.on && t->guards > 0 && r->story.stars < isle_wanted_stars() && witness_ai_men_watching(s) > 0 && !r->sea.under) {
        bigo_story_wanted(r, h->x, h->y, h->z, isle_wanted_stars(), now); bigo_run_toast(r, now, "THEY HAVE SEEN YOU ON THEIR ISLAND");
    }
}
/* one of The Men fell on the island you are on */
void bigo_treasure_guard_fell(BigoRun *r) {
    BigoIsles *t = &r->isles; if (!t->at || t->guards <= 0) return;
    if (--t->guards == 0) t->cleared[t->cleared_n++ % 8] = t->at;
}
