/* bigo_cozy.c -- see bigo_cozy.h. */
#include "bigo_run.h"
#include "bigo_cozy_host.h"
#include "witness_ai.h"
#include "../world/bigo_water.h"
#include "../common/shared_movement.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* PARENA: bigo_cozy_rules.c, bigo_cozy_words.c */
int snug_goods(void); char *snug_good_name(int); int snug_good_price(int); int snug_recipe(int, int); int snug_skill_top(void); char *snug_skill_name(int);
int snug_try_pct(int, int, int); int snug_fine_pct(int, int, int, int, int); int snug_gain(int, int); int snug_may_try(int, int); int snug_day_craft(int);
int snug_rock(int, int); int snug_rock_hard(int); int snug_rock_pct(int, int, int); int snug_tree_gives(int, int); int snug_node_goes(int); int snug_work_ms(int);
int snug_fish(int, int, int); int snug_fish_hard(int); int snug_bite_ms(int, int); int snug_pull_ms(int, int); int snug_lies(int, int);
int snug_crops(void); int snug_crop_good(int); int snug_crop_nights(int); int snug_bed_gives(int, int);
int snug_sell(int, int, int, int, int); int snug_sells_fall(int); int snug_favourite(int, int); int snug_buys(void); int snug_buy_good(int); int snug_buy_price(int);
int snug_order_n(int, int); int snug_order_pay(int, int, int); int snug_order_tries(void); int snug_purse(void);
char *snug_folk_name(int); int snug_folk_trade(int); int snug_want(int, int, int); int snug_want_n(int, int); int snug_thanks(int, int); int snug_thanks_n(int);
int snug_project_needs(int, int); int snug_project_friends(int); char *snug_project_name(int);
int snug_hug_snug(int); int snug_hug_gap_ms(void); int snug_kick_snug(void); int snug_sit_snug(void); int snug_snug_target(int, int); int snug_snug_step(int, int);
int snug_wake_hour(void); int snug_late_hour(void); int snug_evening_min(void); int snug_bed_from_hour(void); int snug_use(int); int snug_use_snug(int, int); int snug_craft_min(int);
char *snug_first(int); int snug_lines(void); char *snug_line(int, int); char *snug_done(int, int); char *snug_asks(int); char *snug_glad(int); char *snug_kicked(int); char *snug_hugged(int); char *snug_built(int);
int snug_lessons(void); int snug_lesson_who(int); int snug_lesson_of(int); char *snug_lesson_done(int); int snug_lesson_gift(int);
int town_good(int); int town_plot(int, int); int town_plots(void); char *town_place(int); int town_inn_price(void); int town_plot_price(void); int town_ferry_min(void);      /* bigo_town_rules.c, bigo_town_words.c */
int skate_snug(int); int skate_hints(void);      /* bigo_skate_rules.c */
int bigo_shop_at(const BigoCity *city, float x, float y, float z, int *what);      /* bigo_story.c */

#define DEG 57.29578f
unsigned bigo_cozy_fresh;      /* (bigo_run.h) */
#define EYE_REACH 9.0f
static unsigned mix(unsigned h, unsigned k) { h ^= k * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16); }
static int roll(BigoCozy *c, unsigned seed, int n) { return (int)(mix(mix(seed ^ 0x5106u, (unsigned)c->day), ++c->dice) % (unsigned)n); }
static float len(float x, float z) { return sqrtf(x * x + z * z); }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int minute(const ServerState *s) { return day_night_clock_minute_of_day(&s->story_clock); }
static int late(int m) { return m >= snug_evening_min() || m < snug_wake_hour() * 60 - 60; }      /* the evening, and the night after it */
static int dark(const ServerState *s) { return day_night_clock_phase(&s->story_clock) == DNC_NIGHT; }

/* ---- what you have ------------------------------------------------------------------------------------------------------------------------- */
int bigo_cozy_total(const BigoCozy *c, int g) { return g < 0 || g >= SNUG_GOODS ? 0 : c->have[g][0] + c->have[g][1]; }
int bigo_cozy_pick(const BigoCozy *c) { return bigo_cozy_total(c, 47) ? 2 : bigo_cozy_total(c, 46) ? 1 : 0; }
int bigo_cozy_rod(const BigoCozy *c) { return bigo_cozy_total(c, 49) ? 2 : bigo_cozy_total(c, 48) ? 1 : 0; }
int bigo_cozy_friends(const BigoCozy *c) { int n = 0; for (int i = 0; i < SNUG_FOLK; i++) n += c->hearts[i]; return n; }
void bigo_cozy_take(BigoCozy *c, int g, int n) { int p = n < c->have[g][0] ? n : c->have[g][0]; c->have[g][0] -= p; c->have[g][1] -= n - p; if (c->have[g][1] < 0) c->have[g][1] = 0; }      /* the plain ones first */
void bigo_cozy_come_by(BigoCozy *c, int g, int n, int fine, unsigned now) {
    if (g < 0 || g >= SNUG_GOODS || n <= 0) return;
    int most = 9999; c->have[g][fine != 0] = clampi(c->have[g][fine != 0] + n, 0, most);
    if (c->got == g && c->got_fine == fine && c->got_ms && now - c->got_ms < 1200u) c->got_n += n; else c->got_n = n;
    c->got = g; c->got_fine = fine; c->got_ms = now ? now : 1u;
}
static void snugger(BigoCozy *c, int n) { c->snug = clampi(c->snug + n, 0, 1000); }
static int level(const BigoCozy *c, int k) { return c->skill[k] / 10; }
static void learn(BigoRun *r, int k, int hard, int right, unsigned now) {
    BigoCozy *c = &r->cozy; int was = level(c, k); char b[80];
    c->skill[k] = clampi(c->skill[k] + snug_gain(was - hard, right), 0, snug_skill_top());
    if (level(c, k) / 5 > was / 5) { snprintf(b, sizeof b, "%s %d", snug_skill_name(k), level(c, k)); bigo_run_toast(r, now, b); c->heard = 2; }      /* every fifth level is worth saying */
}
static int fine_one(BigoRun *r, int k, int hard) {
    BigoCozy *c = &r->cozy; return roll(c, r->seed, 100) < snug_fine_pct(c->skill[k], hard, snug_day_craft(c->day) == k, c->hearts[snug_folk_trade(k)], c->snug);
}
static int used(const BigoCozy *c, unsigned id) { for (int k = 0; k < c->used_n; k++) if (c->used[k].id == id) return c->used[k].n; return 0; }
void bigo_cozy_spend(BigoCozy *c, unsigned id) {
    for (int k = 0; k < c->used_n; k++) if (c->used[k].id == id) { c->used[k].n++; return; }
    if (c->used_n < SNUG_USED_MAX) { c->used[c->used_n].id = id; c->used[c->used_n++].n = 1; }
}
void bigo_cozy_says(BigoCozy *c, int who, const char *t, unsigned now) {
    c->speaker = 1 + who; snprintf(c->words, sizeof c->words, "%s", t); c->words_ms = now ? now : 1u; c->words_until = now + 3600u + 48u * (unsigned)strlen(c->words);
}
static void note(BigoCozy *c, int good, const char *t, unsigned now) { snprintf(c->note, sizeof c->note, "%s", t); c->note_good = good; c->note_ms = now ? now : 1u; }

/* ---- where things are ------------------------------------------------------------------------------------------------------------------------ */
void bigo_cozy_spot(const BigoIsle *q, int spot, float *x, float *y, float *z) {
    static const float at[SNUG_SPOTS][3] = { { 27.0f, -15.0f, 0 }, { 12.0f, 31.0f, 0.3f }, { 2.0f, 37.0f, 0.3f }, { 0, 0, 0 }, { -14.0f, -15.0f, 0 }, { -46.6f, 18.0f, 0.3f }, { -5.0f, -4.6f, 0 } };
    if (spot == SNUG_SPOT_ORDERS) { *x = q->jx1 + 11.0f; *z = q->jz - 9.0f * (float)q->jway; *y = q->jy; return; }      /* (on the sand: whoever draws it asks the ground) */
    bigo_isle_at(q, at[spot][0], at[spot][1], x, z); *y = q->pad[0].y + at[spot][2];
}
void bigo_cozy_bed(const BigoIsle *q, int k, float *x, float *y, float *z) { bigo_isle_at(q, -7.5f + 6.0f * (float)(k & 3), k < 4 ? -30.0f : -37.5f, x, z); *y = q->pad[0].y; }
float bigo_cozy_floor(const BigoCity *city, const BigoIsle *q, float x, float z) {
    if (x > q->jx0 && x < q->jx1 + 2.0f && fabsf(z - q->jz) < q->jwide * 0.5f + 0.5f) return q->jy;
    float y; if (bigo_isle_slab_y(q, x, z, &y)) return y;
    y = bigo_isle_land(city, x, z); return bigo_isle_hall(q, x, q->pad[0].y + 1.0f, z) ? q->pad[0].y + 0.3f : y;
}

/* the island under your feet, as it lies this morning: what grows, what stands, what the tide has left */
static void settle(BigoRun *r, const BigoCity *city) {
    BigoCozy *c = &r->cozy; unsigned at = r->isles.at;
    if (!at || (c->here == at && c->here_day == c->day)) return;      /* (wading, or in a boat: it is all still there) */
    c->here = at; c->here_day = c->day; c->here_kind = r->isles.kind; c->trees = c->stones = c->lies = 0;
    const BigoIsle *p = bigo_isle(city, r->isles.a, r->isles.b); if (!p) { c->here = 0; return; }
    const BigoIsle q = *p; float x, y, z, size; unsigned h;
    for (int k = 0, n = q.kind == BIGO_ISLE_WOOD ? 169 : bigo_isle_trees(&q); k < n && c->trees < SNUG_TREES_MAX; k++) {
        if (!bigo_isle_tree_at(city, &q, k, &x, &y, &z, &h)) continue;
        SnugThing *t = &c->tree[c->trees++]; *t = (SnugThing){ x, y, z, 1.0f, mix(q.id, 0x7000u + (unsigned)k) | 1u, k, bigo_isle_tree(city, x, z), 0, 0 }; t->gone = used(c, t->id) >= snug_node_goes(0);
    }
    for (int k = 0, n = bigo_isle_stones(&q); k < n && c->stones < SNUG_STONES_MAX; k++) {
        if (!bigo_isle_stone_at(city, &q, k, &x, &y, &z, &size, &h) || y < -2.2f) continue;      /* (not the ones out in the deep) */
        SnugThing *t = &c->stone[c->stones++]; *t = (SnugThing){ x, y, z, size, mix(q.id, 0x5000u + (unsigned)k) | 1u, k, 0, 0, 0 };
        t->good = snug_rock(q.kind, (int)(mix(t->id, (unsigned)c->day) % 100u)); t->gone = used(c, t->id) >= snug_node_goes(1);
    }
    for (int k = 0; k < 7; k++) for (int i = 0, n = snug_lies(q.kind, k); i < n && c->lies < SNUG_LIES_MAX; i++) {
        unsigned id = mix(mix(q.id, 0x1E00u + (unsigned)(k * 64 + i)), (unsigned)c->day) | 1u; int tide = k >= 1 && k <= 4, ok = 0;
        for (int tries = 0; tries < 8 && !ok; tries++) {
            unsigned m = mix(id, (unsigned)tries); float e = 6.2831853f * (float)(m & 1023u) / 1024.0f, f = (float)(m >> 10 & 1023u) / 1024.0f;
            float d = tide ? bigo_isle_rim(&q, cosf(e), sinf(e)) - 1.0f - 6.0f * f : q.r * (0.12f + 0.74f * sqrtf(f)); x = q.x + cosf(e) * d; z = q.z + sinf(e) * d; y = bigo_isle_land(city, x, z);
            ok = tide ? y > -0.4f && y < 7.0f : y > 3.0f;
            if (x < q.jx1 + 14.0f && fabsf(z - q.jz) < 12.0f) ok = 0;
            for (int j = 0; j < q.pads && ok; j++) { float far_ = len(x - q.pad[j].x, z - q.pad[j].z); if (far_ < (q.kind == BIGO_ISLE_HAVEN ? 50.0f : q.pad[j].r)) ok = 0; }
            if (q.kind == BIGO_ISLE_WRECK && fabsf(x - q.sx) < 20.0f && fabsf(z - q.sz) < 70.0f) ok = 0;
            for (int j = 0; j < c->trees && ok; j++) if (len(x - c->tree[j].x, z - c->tree[j].z) < 3.0f) ok = 0;
        }
        if (!ok) continue;
        static const int WHAT[7] = { 1, 0, 2, 3, 4, 5, 6 };
        c->lie[c->lies++] = (SnugThing){ x, y, z, 1.0f, id, i, k, WHAT[k], used(c, id) > 0 };
    }
}

/* ---- the neighbours, standing where they always stood: tests and debug views (minds.still). Otherwise bigo_cozy_folk.c ---------------------------------------------------------------------------------------------------------------------------- */
static void folk_goes(const BigoIsle *q, int i, int m, int day, float *x, float *z) {
    int hour = m / 40; float turn = (float)((mix((unsigned)(i * 91 + day), (unsigned)hour) >> 3) % 200u) * 0.01f - 1.0f;      /* they move about a little */
    if (late(m)) { float a = 0.9f + 1.02f * (float)i; bigo_isle_at(q, 13.5f * cosf(a), 13.5f * sinf(a), x, z); return; }
    switch (i) {
    case 0: *x = q->jx0 + 30.0f; *z = q->jz - 2.4f * (float)q->jway; break;
    case 1: bigo_isle_at(q, 1.5f + 7.0f * turn, -25.0f, x, z); break;
    case 2: *x = q->jx1 + 7.0f; *z = q->jz + (21.0f + 5.0f * turn) * (float)q->jway; break;
    case 3: bigo_isle_at(q, 2.0f + 3.0f * turn, 31.0f, x, z); break;
    default: bigo_isle_at(q, 21.0f + 2.0f * turn, -11.0f, x, z); break;
    }
}
static void folk_still(BigoRun *r, const BigoCity *city, const PlayerState *h, int m, float dt) {
    static const float SPEED[SNUG_FOLK] = { 5, 10, 7, 7, 10 };
    BigoCozy *c = &r->cozy; const BigoIsle *q = &c->home; float cx, cz, ux, uz, vx, vz; bigo_isle_at(q, 0, 0, &cx, &cz); bigo_isle_at(q, 1, 0, &ux, &uz); bigo_isle_at(q, 0, 1, &vx, &vz); ux -= cx; uz -= cz; vx -= cx; vz -= cz;
    for (int i = 0; i < SNUG_FOLK; i++) {
        float tx, tz, x = c->folk[i].x, z = c->folk[i].z; folk_goes(q, i, m, c->day, &tx, &tz);
        if (!c->folk_there) { c->folk[i].x = tx; c->folk[i].z = tz; c->folk[i].y = bigo_cozy_floor(city, q, tx, tz); c->folk[i].yaw = 0; continue; }
        float near_ = len(h->x - x, h->z - z), gx = tx, gz = tz;
        /* the hall has one side open: through there. The jetty has one end on the land */
        float v = (x - cx) * vx + (z - cz) * vz, tv = (tx - cx) * vx + (tz - cz) * vz; int in = v > 24.0f && fabsf((x - cx) * ux + (z - cz) * uz) < 20.0f;
        if (in && tv < 24.0f) bigo_isle_at(q, 1.0f, 22.8f, &gx, &gz); else if (!in && tv > 24.0f && i == 3) { bigo_isle_at(q, 1.0f, 24.6f, &gx, &gz); }
        if (i == 0 && (tx < q->jx1) != (x < q->jx1 + 3.0f)) { gx = q->jx1 + (tx < q->jx1 ? 2.0f : 4.0f); gz = q->jz; }
        float dx = gx - x, dz = gz - z, d = len(dx, dz), step = 0;
        if (d > 0.6f && !(near_ < 10.0f && len(tx - x, tz - z) < 26.0f)) {      /* (they stop for you) */
            step = SPEED[i] * dt; if (step > d) step = d; dx /= d; dz /= d;
            /* round what stands about: the fire, the mast, the bench, the crates */
            static const float ROUND[6][3] = { { 0, 0, 6.0f }, { 18.0f, -18.0f, 2.6f }, { 27.0f, -15.0f, 5.0f }, { -14.0f, -15.0f, 4.0f }, { 1.5f, -34.0f, 14.0f }, { -24.0f, -41.0f, 11.0f } };
            for (int k = 0; k < 6; k++) { float ox, oz; bigo_isle_at(q, ROUND[k][0], ROUND[k][1], &ox, &oz); ox = x - ox; oz = z - oz; float l = len(ox, oz); if (l < ROUND[k][2] && l > 0.1f && dx * ox + dz * oz < 0) { ox /= l; oz /= l; float sx = -oz, sz = ox, s = dx * sx + dz * sz < 0 ? -1.0f : 1.0f; dx = sx * s + ox * 0.3f; dz = sz * s + oz * 0.3f; } }
            x += dx * step; z += dz * step; c->folk[i].yaw = atan2f(-dx, -dz) * DEG;
        } else if (near_ < 16.0f) c->folk[i].yaw = atan2f(x - h->x, z - h->z) * DEG;
        else if (late(m)) c->folk[i].yaw = atan2f(x - cx, z - cz) * DEG;
        else if (i == 0) c->folk[i].yaw = q->jway > 0 ? 0.0f : 180.0f;      /* he fishes */
        c->folk[i].v = step; c->folk[i].step += step; c->folk[i].x = x; c->folk[i].z = z;
        float y = bigo_cozy_floor(city, q, x, z); c->folk[i].y += (y - c->folk[i].y) * (dt * 14.0f > 1.0f ? 1.0f : dt * 14.0f);
    }
    c->folk_there = 1;
}
static int can_give(const BigoCozy *c, int i) { return c->met[i] && !c->want_done[i] && bigo_cozy_total(c, c->want[i]) >= c->want_n[i]; }
static void plural(char *b, int size, int n, int g) { const char *w = snug_good_name(g); if (n > 1) snprintf(b, (size_t)size, "%d %s", n, w); else snprintf(b, (size_t)size, "%s", w); }
static void talk(BigoRun *r, int i, unsigned now) {
    BigoCozy *c = &r->cozy; char b[256], w[64];
    c->heard = 1;
    if (can_give(c, i)) {
        int g = snug_thanks(i, roll(c, r->seed, 30)), n = snug_thanks_n(g); bigo_cozy_take(c, c->want[i], c->want_n[i]); c->want_done[i] = 1; c->hearts[i]++; snugger(c, 60);
        bigo_cozy_come_by(c, g, n, 0, now); plural(w, sizeof w, n, g); snprintf(b, sizeof b, "%s (%s gives you %s.)", snug_glad(i), snug_folk_name(i), w); bigo_cozy_says(c, i, b, now); bigo_cozy_minds_gave(r, i, c->want[i], c->want_n[i], now); c->heard = 2; c->keep = 1; return;
    }
    if (!c->met[i]) { c->met[i] = 1; bigo_cozy_says(c, i, snug_first(i), now); bigo_cozy_minds_met(r, i, now); c->keep = 1; return; }
    if (bigo_cozy_minds_talk(r, i, now)) return;
    if (c->want_done[i]) { bigo_cozy_says(c, i, c->minds.still && roll(c, r->seed, 3) ? snug_line(i, roll(c, r->seed, snug_lines())) : snug_done(i, roll(c, r->seed, 2)), now); return; }
    if (c->speaker == 1 + i && now - c->words_ms < 12000u && strstr(c->words, snug_asks(i))) { bigo_cozy_says(c, i, snug_line(i, roll(c, r->seed, snug_lines())), now); return; }      /* he has just said */
    plural(w, sizeof w, c->want_n[i], c->want[i]); snprintf(b, sizeof b, "%s %s.", snug_asks(i), w); bigo_cozy_says(c, i, b, now);
}

/* ---- a new day ------------------------------------------------------------------------------------------------------------------------------------ */
static void wants(BigoRun *r) {
    BigoCozy *c = &r->cozy;
    for (int i = 0; i < SNUG_FOLK; i++) { c->want[i] = snug_want(i, c->hearts[i], roll(c, r->seed, 9000)); c->want_n[i] = snug_want_n(c->want[i], roll(c, r->seed, 9000)); c->want_done[i] = 0; }
}
/* what somebody on another island would like: something you could get, or could nearly make */
static void orders(BigoRun *r, const BigoCity *city) {
    BigoCozy *c = &r->cozy;
    for (int k = 0; k < SNUG_ORDERS; k++) {
        SnugOrder *o = &c->order[k]; if (o->n > 0) continue;
        for (int tries = 0; tries < snug_order_tries() && !o->n; tries++) {
            int g = roll(c, r->seed, SNUG_GOODS), dup = 0; if (g == 1 || g == 32 || (g >= 46 && g <= 51)) continue;
            if (g >= SNUG_MADE && !(snug_recipe(g - SNUG_MADE, 1) * 10 <= c->skill[snug_recipe(g - SNUG_MADE, 0)] + 60)) continue;
            if (g == 26 || (g < SNUG_MADE && snug_good_price(g) > 12 && c->skill[SNUG_MINING] < 150)) continue;
            for (int j = 0; j < SNUG_ORDERS; j++) dup |= j != k && c->order[j].n > 0 && c->order[j].good == g; if (dup) continue;
            o->good = g; o->n = snug_order_n(g, roll(c, r->seed, 12)); o->pay = snug_order_pay(g, o->n, c->built >= 6); o->a = o->b = 0;
            for (int j = 0; j < 12; j++) { int a = roll(c, r->seed, 4), b = roll(c, r->seed, 5) - 2; if ((a || b) && bigo_isle(city, a, b)) { o->a = a; o->b = b; break; } }
        }
    }
}
static void morning(BigoRun *r, ServerState *s, BigoCity *city, unsigned now) {
    BigoCozy *c = &r->cozy; int gone = (snug_wake_hour() * 60 - minute(s) + 1440) % 1440, wet = s->story_clock.weather >= DNC_RAIN; char b[96];
    day_night_clock_tick(&s->story_clock, gone); wet |= s->story_clock.weather >= DNC_RAIN; if (s->story_clock.weather == DNC_STORM) day_night_clock_force_weather(&s->story_clock, DNC_CLEAR);      /* (it blew over in the night) */
    c->day++; c->used_n = 0; c->hugs = 0; c->here_day = 0;
    for (int g = 0; g < SNUG_GOODS; g++) c->sold[g] = snug_sells_fall(c->sold[g]);
    if (!c->raising && c->built < SNUG_PROJECTS && bigo_cozy_friends(c) >= snug_project_friends(c->built)) { int full = 1; for (int k = 0; k < 3; k++) full &= c->put[k] >= snug_project_needs(c->built, 2 * k + 1); c->raising = full; }      /* (it was all there, and Fidget was waiting: nobody has to tell him) */
    if (c->raising) { c->raising = 0; c->built++; memset(c->put, 0, sizeof c->put); }
    for (int k = 0; k < SNUG_BEDS; k++) if (c->bed[k].crop) { if (c->bed[k].wet && c->bed[k].nights < snug_crop_nights(c->bed[k].crop - 1)) c->bed[k].nights++; c->bed[k].wet = wet || c->built >= 5; }
    r->isles.dug_n = c->dug_n = 0;           /* somebody has buried something again; and there is something in the crates */
    city->taken_count = 0; for (int k = 0; k < city->pickup_count; k++) city->pickups[k].taken = 0;
    wants(r); orders(r, city); bigo_cozy_minds_dawn(r, now);
    if (c->built >= 2) bigo_cozy_come_by(c, 30, 1, 0, now);
    if (c->built >= 4) bigo_cozy_come_by(c, 31, 2, 0, now);
    int fav = snug_day_craft(c->day); snprintf(b, sizeof b, fav >= 0 ? "MORNING. DAY %d: A GOOD DAY FOR %s" : "MORNING. DAY %d: A DAY FOR SITTING DOWN", c->day, fav >= 0 ? snug_skill_name(fav) : ""); bigo_run_toast(r, now, b);
    c->heard = 5; c->keep = 1;
}
/* in the town: 1 upstairs at the inn, 2 in the house you have there; which way you look when you sit up in it */
static int own_bed(const BigoCozy *c, int bed, float *x, float *y, float *z, float *fx, float *fz) {
    const BigoIsle *q = &c->town.q; if (!c->town.has) return 0; if (bed == 1) { *x = q->pad[0].x - 12.0f; *z = q->pad[0].z + 35.0f; *y = q->pad[0].y + 0.3f; *fx = q->pad[0].x; *fz = q->pad[0].z + 27.0f; return 1; }
    for (int k = 0; k < town_plots(); k++) if (c->town.t.plot[k].owner == -1 && c->town.t.plot[k].state == 2) { const float out = town_plot(k, 2) == 2 ? 1.0f : -1.0f; *x = q->pad[0].x + (float)town_plot(k, 0) - 4.8f; *z = q->pad[0].z + (float)town_plot(k, 1) - out * 2.4f; *y = q->pad[0].y + 0.3f; *fx = q->pad[0].x + (float)town_plot(k, 0); *fz = q->pad[0].z + (float)town_plot(k, 1) + out * 20.0f; return 1; }
    return 0;
}
static void at_home(BigoRun *r, ServerState *s) {
    PlayerState *h = &s->players[0]; float x, y, z, fx, fz; const BigoIsle *q = &r->cozy.home;
    bigo_cozy_spot(q, SNUG_SPOT_BED, &x, &y, &z); bigo_isle_at(q, -30.0f, 18.0f, &fx, &fz);
    if (r->cozy.town.bed && r->cozy.town.has && !own_bed(&r->cozy, r->cozy.town.bed, &x, &y, &z, &fx, &fz)) r->cozy.town.bed = 0;
    h->x = x; h->y = y + 0.4f; h->z = z; h->vx = h->vy = h->vz = 0; h->yaw = atan2f(x - fx, z - fz) * DEG; h->in_vehicle = 0; h->vehicle_type = VEH_NONE;
}

/* ---- starting, and what is kept ------------------------------------------------------------------------------------------------------------------ */
int bigo_cozy_home(const BigoCity *city, BigoIsle *out) { const BigoIsle *q = city ? bigo_isle(city, 0, 0) : NULL; if (!q || q->kind != BIGO_ISLE_HAVEN || !q->pads) return 0; *out = *q; return 1; }
int bigo_cozy_save(const BigoCozy *c, const BigoSkate *k_, const DayNightClock *clock, char *out, int size) {
    int n = 0;
    #define W(...) do { n += snprintf(out + n, n < size ? (size_t)(size - n) : 0, __VA_ARGS__); if (n >= size) return 0; } while (0)
    W("snugpit 1\nday %d\nmoney %d\nsnug %d\nminute %d\nweather %d\ndice %u\n", c->day, c->money, c->snug, day_night_clock_minute_of_day(clock), (int)clock->weather, c->dice);
    W("built %d %d %d %d %d\ntally %d %d %d %d %d\n", c->built, c->raising, c->put[0], c->put[1], c->put[2], c->hugs, c->seed_pick, c->made, c->earned, c->orders_done);
    for (int k = 0; k < SNUG_SKILLS; k++) W("skill %d %d\n", k, c->skill[k]);
    for (int g = 0; g < SNUG_GOODS; g++) if (c->have[g][0] || c->have[g][1] || c->sold[g]) W("good %d %d %d %d\n", g, c->have[g][0], c->have[g][1], c->sold[g]);
    for (int i = 0; i < SNUG_FOLK; i++) W("folk %d %d %d %d %d %d\n", i, c->hearts[i], c->met[i], c->want[i], c->want_n[i], c->want_done[i]);
    for (int k = 0; k < SNUG_ORDERS; k++) if (c->order[k].n > 0) W("order %d %d %d %d %d %d\n", k, c->order[k].good, c->order[k].n, c->order[k].a, c->order[k].b, c->order[k].pay);
    for (int k = 0; k < SNUG_BEDS; k++) if (c->bed[k].crop) W("bed %d %d %d %d\n", k, c->bed[k].crop, c->bed[k].nights, c->bed[k].wet);
    for (int k = 0; k < c->dug_n; k++) W("dug %u\n", c->dug[k]);
    for (int k = 0; k < c->used_n; k++) W("used %u %d\n", c->used[k].id, c->used[k].n);
    if (k_->ollies || k_->did) W("skate %d %d %d %d %d\n", k_->ollies, k_->flips, k_->grinds, k_->best_cm, k_->did);
    W("where %d %d %d\n", c->town.bed, c->town.lesson, c->town.lesson_n);
    { int m = bigo_cozy_minds_save(c, out + n, size - n); if (m < 0) return 0; n += m; }
    { int m = bigo_town_save(&c->town.t, out + n, size - n); if (m < 0) return 0; n += m; }
    #undef W
    return n;
}
static void load(BigoCozy *c, BigoSkate *k, const char *t, int *min, int *weather) {
    int at_built = SNUG_PROJECTS;
    for (const char *p = t; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL) {
        int a, b, d, e, f, g; unsigned u;
        if (bigo_cozy_minds_load(c, p) || bigo_town_load(&c->town.t, p)) continue;
        if (sscanf(p, "where %d %d %d", &a, &b, &d) == 3) { c->town.bed = clampi(a, 0, 2); c->town.lesson = clampi(b, 0, snug_lessons()); c->town.lesson_n = clampi(d, 0, 99); continue; }
        if (sscanf(p, "day %d", &a) == 1) c->day = clampi(a, 1, 1000000); else if (sscanf(p, "money %d", &a) == 1) c->money = clampi(a, 0, 99999999); else if (sscanf(p, "snug %d", &a) == 1) c->snug = clampi(a, 0, 1000);
        else if (sscanf(p, "minute %d", &a) == 1) *min = clampi(a, 0, 1439); else if (sscanf(p, "weather %d", &a) == 1) *weather = clampi(a, 0, 3); else if (sscanf(p, "dice %u", &u) == 1) c->dice = u;
        else if (sscanf(p, "built %d %d %d %d %d", &a, &b, &d, &e, &f) == 5) { c->built = clampi(a, 0, at_built); c->raising = b != 0 && c->built < at_built; c->put[0] = clampi(d, 0, 999); c->put[1] = clampi(e, 0, 999); c->put[2] = clampi(f, 0, 999); }
        else if (sscanf(p, "tally %d %d %d %d %d", &a, &b, &d, &e, &f) == 5) { c->hugs = clampi(a, 0, 999); c->seed_pick = clampi(b, 0, snug_crops() - 1); c->made = d; c->earned = e; c->orders_done = f; }
        else if (sscanf(p, "skill %d %d", &a, &b) == 2) { if (a >= 0 && a < SNUG_SKILLS) c->skill[a] = clampi(b, 0, snug_skill_top()); }
        else if (sscanf(p, "good %d %d %d %d", &a, &b, &d, &e) == 4) { if (a >= 0 && a < SNUG_GOODS) { c->have[a][0] = clampi(b, 0, 9999); c->have[a][1] = clampi(d, 0, 9999); c->sold[a] = clampi(e, 0, 9999); } }
        else if (sscanf(p, "folk %d %d %d %d %d %d", &a, &b, &d, &e, &f, &g) == 6) { if (a >= 0 && a < SNUG_FOLK) { c->hearts[a] = clampi(b, 0, 9999); c->met[a] = d != 0; c->want[a] = clampi(e, 0, SNUG_GOODS - 1); c->want_n[a] = clampi(f, 1, 99); c->want_done[a] = g != 0; } }
        else if (sscanf(p, "order %d %d %d %d %d %d", &a, &b, &d, &e, &f, &g) == 6) { if (a >= 0 && a < SNUG_ORDERS && b >= 0 && b < SNUG_GOODS) c->order[a] = (SnugOrder){ b, clampi(d, 1, 99), clampi(e, 0, 9), clampi(f, -9, 9), clampi(g, 0, 99999) }; }
        else if (sscanf(p, "bed %d %d %d %d", &a, &b, &d, &e) == 4) { if (a >= 0 && a < SNUG_BEDS) { c->bed[a].crop = clampi(b, 0, snug_crops()); c->bed[a].nights = clampi(d, 0, 99); c->bed[a].wet = e != 0; } }
        else if (sscanf(p, "skate %d %d %d %d %d", &a, &b, &d, &e, &f) == 5) { k->ollies = clampi(a, 0, 9999999); k->flips = clampi(b, 0, 9999999); k->grinds = clampi(d, 0, 9999999); k->best_cm = clampi(e, 0, 9999999); k->did = f & 127; }
        else if (sscanf(p, "dug %u", &u) == 1) { if (c->dug_n < 16) c->dug[c->dug_n++] = u; }
        else if (sscanf(p, "used %u %d", &u, &a) == 2 && c->used_n < SNUG_USED_MAX) { c->used[c->used_n].id = u; c->used[c->used_n++].n = clampi(a, 1, 99); }
    }
}
int bigo_cozy_start(BigoRun *r, ServerState *s, const BigoCity *city, const char *saved, unsigned now) {
    BigoCozy *c = &r->cozy; int min = snug_wake_hour() * 60, weather = DNC_CLEAR; const int old = saved && !strncmp(saved, "snugpit ", 8);
    memset(c, 0, sizeof *c); c->got = c->note_good = -1; c->day = 1; c->money = snug_purse(); c->snug = 300;
    c->has_home = bigo_cozy_home(city, &c->home); if (!c->has_home) return 0;
    c->on = 1;
    memset(&r->skate, 0, sizeof r->skate);
    c->town.lesson = old ? snug_lessons() : 0;      /* (whoever has been here before knows all that) */
    if (old) load(c, &r->skate, saved, &min, &weather); else { wants(r); orders(r, city); }
    if (!c->minds.alive) bigo_cozy_minds_fresh(r);
    for (int k = 0; k < c->dug_n; k++) r->isles.dug[r->isles.dug_n++] = c->dug[k];
    bigo_town_run_start(r, city, bigo_cozy_fresh);
    day_night_clock_init(&s->story_clock, r->seed ^ (unsigned)c->day, 0); s->story_clock.start_minute = min; day_night_clock_force_weather(&s->story_clock, (DncWeather)weather);
    r->phase = BIGO_PHASE_PLAY; r->start_ms = r->last_tick_ms = now; r->choice_count = 0; r->ult = 0; r->launcher = 0; memset(r->part, 0, sizeof r->part);
    at_home(r, s); s->players[0].health = r->max_hp = BIGO_HERO_MAX_HEALTH; s->players[0].shield = 0; s->players[0].state = STATE_ALIVE;
    s->players[0].current_weapon = WPN_KNIFE;
    return 1;
}

/* ---- what there is to do here ------------------------------------------------------------------------------------------------------------------------ */
static const BigoCity *g_city;      /* the city of the last tick */
typedef struct { float best; int act, k; } Near;
static void offer(Near *n, const PlayerState *h, float x, float z, float reach, float first, int act, int k) {      /* what you look at counts for more than what is behind you; `first`: by so much this goes before the rest */
    float dx = x - h->x, dz = z - h->z, d = len(dx, dz); if (d > reach) return;
    float a = h->yaw / DEG, ahead = d > 0.5f ? (dx * -sinf(a) + dz * -cosf(a)) / d : 1.0f, v = d - 3.0f * ahead - first;
    if (v < n->best) { n->best = v; n->act = act; n->k = k; }
}
/* the water before you, if you stand by it */
static int by_water(const BigoCity *city, const PlayerState *h, float *x, float *z) {
    float a = h->yaw / DEG; if (h->swims == SHANKPIT_SWIMS || h->y > 16.0f || !h->on_ground) return 0;
    for (float d = 9.0f; d < 22.0f; d += 4.0f) { *x = h->x - sinf(a) * d; *z = h->z - cosf(a) * d; if (bigo_water_at(city, *x, *z, NULL) && bigo_city_ground_y(city, *x, *z) < -1.4f && bigo_isle_land(city, *x, *z) < -1.4f) return 1; }
    return 0;
}
static void look(BigoRun *r, const ServerState *s, const BigoCity *city) {
    BigoCozy *c = &r->cozy; const PlayerState *h = &s->players[0]; Near n = { 1e9f, 0, 0 }, q = { 1e9f, 0, 0 }; float x, y, z; char w[64]; int m = minute(s);
    c->act = c->kindly = 0; c->say[0] = c->kind_say[0] = 0; c->shop = 0;
    if (h->in_vehicle || c->asleep_ms || c->work || c->town.sail) return;
    if (r->skate.on && (r->skate.air || r->skate.grind || fabsf(r->skate.v) > 0.55f)) return;      /* (rolling by, it would only flicker) */
    if (c->line) { c->act = c->line == SNUG_FLOAT_BITES ? SNUG_DO_PULL : SNUG_DO_PACK; snprintf(c->say, sizeof c->say, c->line == SNUG_FLOAT_BITES ? "PULL!" : "PACK UP THE ROD"); return; }
    if (c->sitting) { c->act = SNUG_DO_RISE; snprintf(c->say, sizeof c->say, "GET UP"); return; }
    if (h->swims != SHANKPIT_SWIMS) {
        if (c->here == c->home.id && len(h->x - c->home.x, h->z - c->home.z) < c->home.reach) {
            static const int DO[SNUG_SPOTS] = { SNUG_DO_BENCH, SNUG_DO_POT, SNUG_DO_COUNTER, SNUG_DO_ORDERS, SNUG_DO_PLANS, SNUG_DO_SLEEP, SNUG_DO_SIT };
            for (int k = 0; k < SNUG_SPOTS; k++) { bigo_cozy_spot(&c->home, k, &x, &y, &z); offer(&n, h, x, z, k == SNUG_SPOT_SEAT ? 4.0f : k == SNUG_SPOT_BED ? 6.0f : 7.0f, k == SNUG_SPOT_SEAT ? 0.0f : 3.0f, DO[k], k); }
            for (int i = 0; i < SNUG_FOLK; i++) offer(&n, h, c->folk[i].x, c->folk[i].z, 8.0f, can_give(c, i) ? 7.0f : c->want_done[i] ? -1.0f : 2.0f, can_give(c, i) ? SNUG_DO_GIVE : SNUG_DO_TALK, i);
            for (int k = 0; k < SNUG_BEDS; k++) {
                bigo_cozy_bed(&c->home, k, &x, &y, &z); int crop = c->bed[k].crop, ripe = crop && c->bed[k].nights >= snug_crop_nights(crop - 1);
                if (!crop) { offer(&n, h, x, z, 5.5f, 0.0f, SNUG_DO_PLANT, k); offer(&q, h, x, z, 5.5f, 0.0f, SNUG_KIND_CROP, k); } else if (ripe) offer(&n, h, x, z, 5.5f, 1.0f, SNUG_DO_PICK, k); else if (!c->bed[k].wet) offer(&n, h, x, z, 5.5f, 0.5f, SNUG_DO_WATER, k);
            }
        }
        if (c->town.has && c->here == c->home.id) offer(&n, h, c->home.jx1 - 9.0f, c->home.jz - 3.0f * (float)c->home.jway, 5.5f, 1.0f, SNUG_DO_FERRY, 1);
        if (c->town.has && r->isles.at == c->town.q.id) {      /* the town */
            const BigoTownRun *w = &c->town; const float X = w->q.pad[0].x, Z = w->q.pad[0].z; offer(&n, h, w->q.jx1 - 9.0f, w->q.jz - 3.0f * (float)w->q.jway, 5.5f, 1.0f, SNUG_DO_FERRY, 2);
            for (int i = 0; i < TOWN_FOLK; i++) { const TownBody *b = &w->body[i]; if (!w->there || !w->t.of[i].on || b->hid || w->t.of[i].act == TA_SLEEP || fabsf(b->y - h->y) > 6.0f) continue; const int gives = bigo_town_run_wants(c, i) >= 0; offer(&n, h, b->x, b->z, 7.5f, gives ? 4.0f : 2.0f, gives ? SNUG_DO_HAND : SNUG_DO_MEET, i); }
            for (int e = -1; e <= 1; e += 2) offer(&n, h, X + 9.0f * (float)e, Z - 25.0f, 8.0f, 1.5f, SNUG_DO_MARKET, 0); offer(&n, h, X + 24.0f, Z - 13.0f, 6.5f, 3.0f, SNUG_DO_BOOK, 0); offer(&n, h, X + 11.0f, Z + 35.0f, 7.0f, 1.5f, SNUG_DO_INN, 0);
            int mine = -1; for (int k = 0; k < town_plots(); k++) if (w->t.plot[k].owner == -1) mine = k;
            if (mine >= 0 && w->t.plot[mine].state == 2) { float fx, fz; if (own_bed(c, 2, &x, &y, &z, &fx, &fz)) offer(&n, h, x, z, 6.0f, 3.0f, SNUG_DO_OWN_BED, mine); }
            for (int k = 0; k < town_plots(); k++) if (k == mine ? w->t.plot[k].state != 2 : mine < 0 && !w->t.plot[k].owner && !w->t.plot[k].state) offer(&n, h, X + (float)town_plot(k, 0) - 6.0f, Z + (float)town_plot(k, 1) + (town_plot(k, 2) == 2 ? 6.0f : -6.0f), 5.5f, 0.0f, SNUG_DO_PLOT, k);
        }
        if (r->isles.on_x) offer(&n, h, r->isles.x, r->isles.z, 12.0f, 4.0f, SNUG_DO_DIG, 0);
        for (int k = 0; k < c->trees; k++) { const SnugThing *t = &c->tree[k]; if (!t->gone) offer(&n, h, t->x, t->z, 5.0f, 0.0f, SNUG_DO_TREE, k); offer(&q, h, t->x, t->z, 5.0f, 0.0f, SNUG_KIND_HUG, k); }
        for (int k = 0; k < c->stones; k++) if (!c->stone[k].gone) offer(&n, h, c->stone[k].x, c->stone[k].z, 4.6f + c->stone[k].size, 0.0f, SNUG_DO_STONE, k);
        for (int k = 0; k < c->lies; k++) if (!c->lie[k].gone) { offer(&n, h, c->lie[k].x, c->lie[k].z, 5.0f, 1.0f, SNUG_DO_TAKE, k); if (c->lie[k].kind == 0) offer(&q, h, c->lie[k].x, c->lie[k].z, 5.0f, 0.0f, SNUG_KIND_KICK, k); }
        if (!r->isles.at) { int what = -1; c->shop = bigo_shop_at(city, h->x, h->y, h->z, &what); if (c->shop) { n.act = SNUG_DO_SHOP; n.best = 0; } }
    }
    if (!n.act && by_water(city, h, &x, &z)) n.act = SNUG_DO_CAST;
    c->act = n.act; c->act_k = n.k; c->kindly = q.act; c->kindly_k = q.k;
    #define SAY(...) snprintf(c->say, sizeof c->say, __VA_ARGS__)
    switch (c->act) {
    case SNUG_DO_TALK: SAY("TALK TO %s", snug_folk_name(n.k)); break;
    case SNUG_DO_GIVE: plural(w, sizeof w, c->want_n[n.k], c->want[n.k]); SAY("GIVE %s %s", snug_folk_name(n.k), w); break;
    case SNUG_DO_SLEEP: SAY(m >= snug_bed_from_hour() * 60 || m < snug_wake_hour() * 60 ? "SLEEP TILL MORNING" : "YOUR BED. IT IS NOT EVENING YET"); break;
    case SNUG_DO_BENCH: SAY("THE WORKBENCH"); break;
    case SNUG_DO_POT: SAY("THE POT"); break;
    case SNUG_DO_COUNTER: SAY("MABEL'S COUNTER"); break;
    case SNUG_DO_ORDERS: SAY("THE ORDER BOARD"); break;
    case SNUG_DO_PLANS: SAY(c->raising ? "IT WILL STAND IN THE MORNING" : c->built >= SNUG_PROJECTS ? "THE VILLAGE HAS EVERYTHING" : "THE VILLAGE'S PILE"); break;
    case SNUG_DO_SIT: SAY("SIT BY THE FIRE"); break;
    case SNUG_DO_PLANT: SAY("PLANT %s", snug_good_name(snug_crop_good(c->seed_pick))); break;
    case SNUG_DO_WATER: SAY("WATER THE %s", snug_good_name(snug_crop_good(c->bed[n.k].crop - 1))); break;
    case SNUG_DO_PICK: SAY("PICK THE %s", snug_good_name(snug_crop_good(c->bed[n.k].crop - 1))); break;
    case SNUG_DO_TAKE: SAY("PICK UP THE %s", snug_good_name(c->lie[n.k].good)); break;
    case SNUG_DO_TREE: SAY(c->tree[n.k].kind == 2 ? "GATHER FROM THE PINE" : c->tree[n.k].kind == 3 ? "GATHER FROM THE PALM" : "GATHER FROM THE ASH"); break;
    case SNUG_DO_STONE: SAY("DIG OUT THE %s   %d%%", snug_good_name(c->stone[n.k].good), snug_rock_pct(c->skill[SNUG_MINING], bigo_cozy_pick(c), snug_rock_hard(c->stone[n.k].good))); break;
    case SNUG_DO_DIG: SAY("DIG HERE"); break;
    case SNUG_DO_CAST: SAY("FISH"); break;
    case SNUG_DO_SHOP: SAY("SELL WHAT YOU HAVE"); break;
    case SNUG_DO_MEET: bigo_town_name(&c->town.t, c->town.t.of[n.k].serial, 1, w, sizeof w); SAY("TALK TO %s", w); break;
    case SNUG_DO_HAND: bigo_town_name(&c->town.t, c->town.t.of[n.k].serial, 1, w, sizeof w); SAY("GIVE %s THE %s", w, snug_good_name(town_good(bigo_town_run_wants(c, n.k)))); break;
    case SNUG_DO_MARKET: SAY("%s", town_place(0)); break;
    case SNUG_DO_BOOK: SAY("%s", town_place(1)); break;
    case SNUG_DO_INN: SAY("%s", town_place(m >= snug_bed_from_hour() * 60 || m < snug_wake_hour() * 60 ? 3 : 2)); break;
    case SNUG_DO_FERRY: SAY("%s", town_place(n.k == 1 ? 4 : 5)); break;
    case SNUG_DO_PLOT: SAY("%s", town_place(c->town.t.plot[n.k].owner == -1 ? 7 : 6)); break;
    case SNUG_DO_OWN_BED: SAY("%s", town_place(m >= snug_bed_from_hour() * 60 || m < snug_wake_hour() * 60 ? 8 : 9)); break;
    default: break;
    }
    #undef SAY
    for (char *p = c->say; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
    if (c->kindly == SNUG_KIND_CROP && c->act != SNUG_DO_PLANT) c->kindly = 0;
    if (c->kindly) snprintf(c->kind_say, sizeof c->kind_say, "%s", c->kindly == SNUG_KIND_HUG ? "HUG IT" : c->kindly == SNUG_KIND_KICK ? "KICK IT" : "ANOTHER SEED");
}

static void open_menu(BigoRun *r, int menu) {
    BigoCozy *c = &r->cozy; c->menu = menu; c->page = c->sel = c->top = 0; c->note[0] = 0; c->note_good = -1; r->phase = BIGO_PHASE_SNUG; c->heard = 1;
    if (menu == SNUG_MENU_BENCH) { static const int AT[4] = { SNUG_WOODWORK, SNUG_SMITHING, SNUG_CLOTH, SNUG_JEWELLERY }; for (int k = 0; k < 4; k++) if (snug_day_craft(c->day) == AT[k]) c->page = k; }      /* today's first */
}
void bigo_cozy_close(BigoRun *r, unsigned now) { if (r->phase != BIGO_PHASE_SNUG) return; r->phase = BIGO_PHASE_PLAY; r->cozy.menu = 0; r->last_tick_ms = now; r->cozy.keep = 1; }
int bigo_cozy_near(const BigoRun *r, const BigoCity *city, const PlayerState *h, unsigned now) {
    const BigoCozy *c = &r->cozy; if (!c->on || !c->has_home) return 0;
    const BigoIsle *q = &c->home; float x, z, y;
    if (c->shop || c->work || (r->phase == BIGO_PHASE_SNUG && c->menu != SNUG_MENU_BAG)) return 3;
    if (city && city->coast && h->x < (float)city->coast * (float)city->pitch) return 6;
    if (c->town.has && c->town.there && !c->line && h->swims != 2 && r->isles.at == c->town.q.id) {      /* in the town: a friend, a house one is in, or the square */
        const BigoIsle *t = &c->town.q; if (c->speaker >= TOWN_SPEAKS && now < c->words_until) return 4; if (bigo_isle_indoors(city, t, h->x, h->z) && len(h->x - t->pad[0].x, h->z - t->pad[0].z) > 45.0f) return 2;
        int n = 0; for (int i = 0; i < TOWN_FOLK; i++) n += c->town.t.of[i].on && !c->town.body[i].hid && len(h->x - c->town.body[i].x, h->z - c->town.body[i].z) < 13.0f; return n > 2 ? 4 : 0;
    }
    if (len(h->x - q->x, h->z - q->z) > q->reach || h->swims == 2 || c->line) return 5;
    if (c->speaker && c->speaker <= SNUG_FOLK && now < c->words_until && len(h->x - c->folk[c->speaker - 1].x, h->z - c->folk[c->speaker - 1].z) < 12.0f) return 4;
    bigo_cozy_spot(q, SNUG_SPOT_BED, &x, &y, &z); if (len(h->x - x, h->z - z) < 13.0f) return 2;
    bigo_cozy_bed(q, 1, &x, &y, &z); if (len(h->x - x, h->z - z) < 16.0f) return 1;
    int some = 0; for (int i = 0; i < SNUG_FOLK; i++) some += len(h->x - c->folk[i].x, h->z - c->folk[i].z) < 12.0f;
    return some > 1 ? 4 : 0;
}
void bigo_cozy_bag(BigoRun *r, unsigned now) { if (r->phase == BIGO_PHASE_SNUG) bigo_cozy_close(r, now); else if (r->phase == BIGO_PHASE_PLAY && !r->cozy.asleep_ms) open_menu(r, SNUG_MENU_BAG); }

/* ---- the first things, and who shows you ------------------------------------------------------------------------------------------------------------------------- */
static void lesson_did(BigoCozy *c, int k) { if (c->town.lesson == k) c->town.lesson_n++; }
static void lesson_tick(BigoRun *r, unsigned now) {
    BigoCozy *c = &r->cozy; BigoTownRun *w = &c->town; const int k = w->lesson; if (k >= snug_lessons() || r->phase != BIGO_PHASE_PLAY || c->asleep_ms || w->sail) return; int ok = w->lesson_n >= snug_lesson_of(k);
    if (k == 0) for (int i = 0; i < SNUG_FOLK; i++) ok |= c->met[i]; if (k == 2) for (int b = 0; b < SNUG_BEDS; b++) ok |= c->bed[b].crop && c->bed[b].wet; if (k == 3) ok |= c->made > 0; if (k == 5) ok |= c->earned > 0; if (k == 6) ok |= c->day > 1;
    const int there = w->has && r->isles.at == w->q.id; if (k == 7) ok |= there; if (there && k < 7) { w->lesson = 7; w->lesson_n = 0; return; }      /* (you have gone to see for yourself) */
    if (!ok || (c->speaker && now < c->words_until && now - c->words_ms < 2600u)) return;
    const int i = snug_lesson_who(k), g = snug_lesson_gift(k); char b[224]; snprintf(b, sizeof b, "%s: \"%s\"", snug_folk_name(i), snug_lesson_done(k)); snprintf(c->minds.heard, sizeof c->minds.heard, "%s", b); c->minds.heard_ms = now ? now : 1u; c->minds.heard_until = now + 6500u; c->minds.heard_next = now + 6500u;
    if (g >= 0) bigo_cozy_come_by(c, g, 1, 0, now); c->heard = 2; w->lesson++; w->lesson_n = 0; c->keep = 1;
}
/* the ferry: the screen goes dark, and it is another jetty */
static void sail_tick(BigoRun *r, ServerState *s, unsigned now) {
    BigoTownRun *w = &r->cozy.town; PlayerState *h = &s->players[0]; if (!w->sail) return; const unsigned ms = now - w->sail_ms; bigo_skate_off(r, h); h->vx = h->vy = h->vz = 0;
    if (w->sail < 10 && ms >= 900u) { const int to = w->sail; w->sail = 10 + to; const int m = minute(s), late_ = snug_late_hour() * 60; if (m >= snug_wake_hour() * 60 || m + town_ferry_min() < late_) day_night_clock_tick(&s->story_clock, town_ferry_min()); r->cozy.keep = 1; }
    if (w->sail >= 10) { const BigoIsle *q = w->sail == 11 ? &w->q : &r->cozy.home; if (ms < 1500u) { h->x = q->jx1 - 16.0f; h->z = q->jz; h->y = q->jy + 0.3f; h->yaw = -90.0f; h->on_ground = 1; } if (ms >= 2300u) w->sail = 0; }
}

static void begin(BigoCozy *c, const PlayerState *h, int what, int k, int ms, unsigned now) { c->work = what; c->work_k = k; c->work_ms = now ? now : 1u; c->work_until = now + (unsigned)ms; c->work_x = h->x; c->work_z = h->z; }
/* E. 1 if it was for this */
int bigo_cozy_use(BigoRun *r, ServerState *s, unsigned now) {
    BigoCozy *c = &r->cozy; PlayerState *h = &s->players[0]; int k = c->act_k, m = minute(s);
    if (!c->on || r->phase != BIGO_PHASE_PLAY || c->asleep_ms || c->town.sail) return 0;
    if (c->act && c->act != SNUG_DO_TALK && c->act != SNUG_DO_MEET && c->act != SNUG_DO_HAND && c->act != SNUG_DO_GIVE && c->act != SNUG_DO_TAKE && c->act != SNUG_DO_PICK) bigo_skate_off(r, h);      /* for the rest you step down */
    switch (c->act) {
    case SNUG_DO_TALK: case SNUG_DO_GIVE: talk(r, k, now); return 1;
    case SNUG_DO_SLEEP: if (m >= snug_bed_from_hour() * 60 || m < snug_wake_hour() * 60) { c->asleep_ms = now ? now : 1u; c->turned = 0; c->heard = 1; c->town.bed = 0; } else bigo_run_toast(r, now, "YOU ARE NOT TIRED YET"); return 1;
    case SNUG_DO_MEET: bigo_town_run_talk(r, k, now); return 1;
    case SNUG_DO_HAND: bigo_town_run_give(r, k, now); return 1;
    case SNUG_DO_MARKET: open_menu(r, SNUG_MENU_MARKET); return 1;
    case SNUG_DO_BOOK: open_menu(r, SNUG_MENU_BOOK); return 1;
    case SNUG_DO_INN: case SNUG_DO_OWN_BED:
        if (!(m >= snug_bed_from_hour() * 60 || m < snug_wake_hour() * 60)) { bigo_run_toast(r, now, c->act == SNUG_DO_INN ? "COME BACK WHEN IT IS DARK" : "YOU ARE NOT TIRED YET"); return 1; }
        if (c->act == SNUG_DO_INN) { const int p = town_inn_price(); if (c->money >= p) c->money -= p; else bigo_run_toast(r, now, "ON THE HOUSE, THEN. GET SOME SLEEP"); }
        c->town.bed = c->act == SNUG_DO_INN ? 1 : 2; c->asleep_ms = now ? now : 1u; c->turned = 0; c->heard = 1; return 1;
    case SNUG_DO_FERRY: c->town.sail = k; c->town.sail_ms = now ? now : 1u; c->heard = 1; return 1;
    case SNUG_DO_PLOT:
        if (c->town.t.plot[k].owner == -1) { bigo_run_toast(r, now, "THEY COULD DO WITH PLANKS AND LOGS. THE MARKET TAKES THEM"); return 1; }
        if (c->money < town_plot_price()) { bigo_run_toast(r, now, "NOT YET. IT IS $300"); c->heard = 3; return 1; }
        if (bigo_town_you_plot(&c->town.t, k)) { c->money -= town_plot_price(); c->town.t.till += town_plot_price(); bigo_run_toast(r, now, "IT IS YOURS. THE TOWN WILL BUILD IT WHEN THERE ARE PLANKS"); c->heard = 2; c->keep = 1; } return 1;
    case SNUG_DO_BENCH: open_menu(r, SNUG_MENU_BENCH); return 1;
    case SNUG_DO_POT: open_menu(r, SNUG_MENU_POT); return 1;
    case SNUG_DO_COUNTER: case SNUG_DO_SHOP: open_menu(r, SNUG_MENU_COUNTER); return 1;
    case SNUG_DO_ORDERS: open_menu(r, SNUG_MENU_ORDERS); return 1;
    case SNUG_DO_PLANS: open_menu(r, SNUG_MENU_PLANS); return 1;
    case SNUG_DO_SIT: c->sitting = 1; c->work_x = h->x; c->work_z = h->z; c->heard = 1; return 1;
    case SNUG_DO_RISE: c->sitting = 0; return 1;
    case SNUG_DO_PLANT: c->bed[k].crop = 1 + c->seed_pick; c->bed[k].nights = 0; c->bed[k].wet = 0; c->heard = 1; c->keep = 1; return 1;
    case SNUG_DO_WATER: begin(c, h, SNUG_DO_WATER, k, snug_work_ms(3), now); return 1;
    case SNUG_DO_PICK: {
        int g = snug_crop_good(c->bed[k].crop - 1); bigo_cozy_come_by(c, g, snug_bed_gives(c->skill[SNUG_GARDENING], roll(c, r->seed, 100)), fine_one(r, SNUG_GARDENING, 0), now); bigo_cozy_you_did(r, h, SNUG_V_PICKED, g, 1, now);
        learn(r, SNUG_GARDENING, 6 * c->bed[k].crop, 1, now); memset(&c->bed[k], 0, sizeof c->bed[k]); c->heard = 2; c->keep = 1; return 1;
    }
    case SNUG_DO_TAKE: {
        SnugThing *t = &c->lie[k]; int more = bigo_cozy_total(c, 51) && roll(c, r->seed, 100) < 50; bigo_cozy_spend(c, t->id); t->gone = 1;
        bigo_cozy_come_by(c, t->good, 1 + more, t->kind >= 4 && fine_one(r, SNUG_FORAGING, 0), now); if (t->kind) bigo_cozy_you_did(r, h, SNUG_V_FOUND, t->good, 1 + more, now); if (t->kind == 5 || t->kind == 6 || roll(c, r->seed, 3) == 0) learn(r, SNUG_FORAGING, t->kind == 5 || t->kind == 6 ? 12 : 4, 1, now);
        c->heard = 1; lesson_did(c, 1); return 1;
    }
    case SNUG_DO_TREE: begin(c, h, SNUG_DO_TREE, k, snug_work_ms(0), now); return 1;
    case SNUG_DO_STONE: begin(c, h, SNUG_DO_STONE, k, snug_work_ms(1), now); return 1;
    case SNUG_DO_DIG: return bigo_treasure_use(r, s, now);
    case SNUG_DO_CAST: {
        const BigoCity *city = g_city; if (!city || !by_water(city, h, &c->line_x, &c->line_z)) return 1;
        c->line = SNUG_FLOAT_WAITS; c->bite_ms = now + (unsigned)snug_bite_ms(roll(c, r->seed, 100), bigo_cozy_rod(c)); c->work_x = h->x; c->work_z = h->z; c->heard = 1; return 1;
    }
    case SNUG_DO_PACK: c->line = 0; return 1;
    case SNUG_DO_PULL: {
        int g = c->line_good, hard = snug_fish_hard(g); c->line = 0;
        if (roll(c, r->seed, 100) < snug_try_pct(c->skill[SNUG_FISHING], hard, bigo_cozy_rod(c))) { bigo_cozy_come_by(c, g, 1, fine_one(r, SNUG_FISHING, hard), now); bigo_cozy_you_did(r, h, SNUG_V_CAUGHT, g, 1, now); learn(r, SNUG_FISHING, hard, 1, now); lesson_did(c, 4); c->caught_ms = now ? now : 1u; c->heard = 2; }
        else { learn(r, SNUG_FISHING, hard, 0, now); bigo_run_toast(r, now, "IT GOT AWAY. THERE'S ALWAYS ANOTHER"); c->heard = 3; }
        return 1;
    }
    default: return 0;
    }
}
/* Q: the kind thing */
int bigo_cozy_kind(BigoRun *r, ServerState *s, unsigned now) {
    BigoCozy *c = &r->cozy; const PlayerState *h = &s->players[0];
    if (!c->on || r->phase != BIGO_PHASE_PLAY || c->asleep_ms) return 0;
    if (c->kindly == SNUG_KIND_CROP) { c->seed_pick = (c->seed_pick + 1) % snug_crops(); c->heard = 1; return 1; }
    if (c->kindly == SNUG_KIND_KICK) {
        SnugThing *t = &c->lie[c->kindly_k]; bigo_cozy_spend(c, t->id); t->gone = 1; snugger(c, snug_kick_snug()); bigo_run_toast(r, now, snug_kicked(roll(c, r->seed, 6)));
        bigo_run_fx(r, BIGO_FX_PICKUP, t->x, t->y + 2.0f, t->z, t->x, t->y + 9.0f, t->z, 2.0f, now, 600u); bigo_cozy_you_did(r, h, SNUG_V_KICKED, 1, 1, now); if (roll(c, r->seed, 2)) bigo_cozy_come_by(c, 1, 1, 0, now); c->heard = 1; return 1;
    }
    if (c->kindly == SNUG_KIND_HUG) {
        const SnugThing *t = &c->tree[c->kindly_k]; if (c->hug_ms && now - c->hug_ms < (unsigned)snug_hug_gap_ms()) { bigo_run_toast(r, now, "GIVE IT A MINUTE. IT'S STILL BLUSHING"); return 1; }
        c->hug_ms = now ? now : 1u; snugger(c, snug_hug_snug(c->hugs++)); bigo_run_toast(r, now, snug_hugged(roll(c, r->seed, 6))); bigo_run_fx(r, BIGO_FX_PICKUP, t->x, t->y + 4.0f, t->z, h->x, h->y + 9.0f, h->z, 2.0f, now, 800u); bigo_cozy_you_did(r, h, SNUG_V_HUGGED, 0, 1, now); c->heard = 2; return 1;
    }
    return 0;
}
/* the X: no crew, no gun */
void bigo_cozy_dug(BigoRun *r, unsigned now) {
    BigoCozy *c = &r->cozy; if (c->dug_n < 16) c->dug[c->dug_n++] = r->isles.at; int ring = clampi(r->isles.ring, 0, 6), cash = 12 + 9 * ring + roll(c, r->seed, 10); char b[96];
    bigo_cozy_come_by(c, roll(c, r->seed, 100) < 20 + 10 * ring ? 18 : 20, 1, 0, now); bigo_cozy_come_by(c, 32, 1 + (ring > 1), 0, now + 1300u); c->money += cash; c->earned += cash; snugger(c, 40); bigo_cozy_you_did(r, NULL, SNUG_V_DUG, 0, 1, now); c->heard = 2; c->keep = 1;
    snprintf(b, sizeof b, "SOMEBODY BURIED THIS AND FORGOT: $%d AND A TRINKET", cash); bigo_run_toast(r, now, b);
}

static void work_tick(BigoRun *r, const PlayerState *h, unsigned now) {
    BigoCozy *c = &r->cozy; if (!c->work) return;
    if (len(h->x - c->work_x, h->z - c->work_z) > 5.0f || h->in_vehicle) { c->work = 0; return; }      /* you have gone off */
    if (now < c->work_until) return;
    int what = c->work, k = c->work_k; c->work = 0;
    if (what == SNUG_DO_WATER) {
        int many = bigo_cozy_total(c, 50) > 0;      /* the can does all of them */
        for (int i = 0; i < SNUG_BEDS; i++) if (c->bed[i].crop && (many || i == k)) c->bed[i].wet = 1;
        learn(r, SNUG_GARDENING, 4, 1, now); c->heard = 1; c->keep = 1; return;
    }
    if (what == SNUG_DO_TREE && k < c->trees) {
        SnugThing *t = &c->tree[k]; int g = snug_tree_gives(t->kind, roll(c, r->seed, 100)); bigo_cozy_spend(c, t->id); t->gone = used(c, t->id) >= snug_node_goes(0);
        bigo_cozy_come_by(c, g, 1 + (roll(c, r->seed, 100) < 35 + level(c, SNUG_FORAGING)), fine_one(r, SNUG_FORAGING, 0), now); learn(r, SNUG_FORAGING, 8, 1, now); c->heard = 1; return;
    }
    if (what == SNUG_DO_STONE && k < c->stones) {
        SnugThing *t = &c->stone[k]; int hard = snug_rock_hard(t->good), right = roll(c, r->seed, 100) < snug_rock_pct(c->skill[SNUG_MINING], bigo_cozy_pick(c), hard); bigo_cozy_spend(c, t->id); t->gone = used(c, t->id) >= snug_node_goes(1);
        if (right) bigo_cozy_come_by(c, t->good, 1 + (roll(c, r->seed, 100) < 20 * bigo_cozy_pick(c)), fine_one(r, SNUG_MINING, hard), now); else bigo_cozy_come_by(c, 12, 1, 0, now);      /* clay, then */
        learn(r, SNUG_MINING, hard, right, now); c->heard = right ? 2 : 1; bigo_run_fx(r, BIGO_FX_PICKUP, t->x, t->y + 1.0f, t->z, t->x, t->y + 6.0f, t->z, 1.6f, now, 450u);
    }
}
static void line_tick(BigoRun *r, const ServerState *s, unsigned now) {
    BigoCozy *c = &r->cozy; const PlayerState *h = &s->players[0]; if (!c->line) return;
    if (len(h->x - c->work_x, h->z - c->work_z) > 4.0f || h->in_vehicle) { c->line = 0; return; }
    if (c->line == SNUG_FLOAT_WAITS && now >= c->bite_ms) {
        int kind = r->isles.at ? r->isles.kind : -1; c->line = SNUG_FLOAT_BITES; c->line_good = snug_fish(kind, dark(s), roll(c, r->seed, 100)); c->bite_until = now + (unsigned)snug_pull_ms(c->skill[SNUG_FISHING], bigo_cozy_rod(c)); c->heard = 4;
    } else if (c->line == SNUG_FLOAT_BITES && now >= c->bite_until) { c->line = SNUG_FLOAT_WAITS; c->bite_ms = now + (unsigned)snug_bite_ms(roll(c, r->seed, 100), bigo_cozy_rod(c)); }      /* it lets go; the line stays in */
}

/* ---- every frame -------------------------------------------------------------------------------------------------------------------------------------------- */
void bigo_cozy_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now, float dt) {
    BigoCozy *c = &r->cozy; PlayerState *h = &s->players[0]; if (!c->on || !city || !city->built) return;
    g_city = city;
    {   int m = minute(s), h2 = snug_late_hour() * 60; if (m > h2 && m < snug_wake_hour() * 60 - 1) s->story_clock.minutes -= m - h2; }      /* it stays late until you sleep */
    settle(r, city);
    const int home = c->here == c->home.id && len(h->x - c->home.x, h->z - c->home.z) < c->home.reach;
    if (!c->minds.still) { if (c->has_home) bigo_cozy_minds_tick(r, city, h, minute(s), dt, now); }
    else if (c->has_home && len(h->x - c->home.x, h->z - c->home.z) < c->home.reach + 260.0f) folk_still(r, city, h, minute(s), dt); else c->folk_there = 0;
    if (home && !h->in_vehicle) for (int k = 0; k < SNUG_SPOTS; k++) {      /* the bench, the pot and the boards are not boxes of the level: you go round them */
        float x, y, z, d, in = k == SNUG_SPOT_BENCH ? 3.0f : k == SNUG_SPOT_POT ? 2.0f : k == SNUG_SPOT_ORDERS || k == SNUG_SPOT_PLANS ? 1.7f : 0; if (in <= 0) continue;
        bigo_cozy_spot(&c->home, k, &x, &y, &z); d = len(h->x - x, h->z - z); if (d < in && d > 0.01f && fabsf(h->y - y) < 6.0f) { h->x = x + (h->x - x) / d * in; h->z = z + (h->z - z) / d * in; }
    }
    if (home && !h->in_vehicle && !c->asleep_ms && !c->sitting) for (int i = 0; i < SNUG_FOLK; i++) {      /* nor is a neighbour, and you do not stand in each other: they give way, as they are lighter on their feet */
        float dx = c->folk[i].x - h->x, dz = c->folk[i].z - h->z, d = len(dx, dz); if (d >= 3.4f || fabsf(h->y - c->folk[i].y) > 6.0f) continue;
        if (d < 0.05f) { dx = 1.0f; dz = 0.0f; d = 1.0f; } c->folk[i].x = h->x + dx / d * 3.4f; c->folk[i].z = h->z + dz / d * 3.4f;
    }
    if (c->asleep_ms) {
        if (!c->turned && now - c->asleep_ms >= 1400u) { c->turned = 1; morning(r, s, city, now); at_home(r, s); }
        if (now - c->asleep_ms >= 2600u) c->asleep_ms = 0;
        h->vx = h->vz = 0; bigo_skate_off(r, h);
    }
    if (c->sitting && len(h->x - c->work_x, h->z - c->work_z) > 2.5f) c->sitting = 0;
    sail_tick(r, s, now); if (c->town.has) { bigo_town_run_tick(r, s, city, now, dt); for (int i = 0; i < TOWN_FOLK; i++) { TownBody *b = &c->town.body[i]; if (!c->town.there || !c->town.t.of[i].on || b->hid || h->in_vehicle || fabsf(b->y - h->y) > 6.0f) continue; const float dx = b->x - h->x, dz = b->z - h->z, d = len(dx, dz); if (d < 2.6f && d > 0.05f) { b->x = h->x + dx / d * 2.6f; b->z = h->z + dz / d * 2.6f; } } }
    lesson_tick(r, now);
    work_tick(r, h, now); line_tick(r, s, now);
    if (r->skate.landed) { snugger(c, skate_snug(r->skate.landed)); r->skate.landed = 0; }
    if (now - c->second_ms >= 1000u) {
        c->second_ms = now; if (c->sitting) snugger(c, snug_sit_snug());
        else if (now - c->minute_ms >= 4000u) { c->minute_ms = now; int t = snug_snug_target(c->built, dark(s)); for (int k = 0; k < 4; k++) c->snug = snug_snug_step(c->snug, t); }      /* slowly back to what the place is */
    }
    for (int k = 0; k < city->pickup_count; k++) {      /* the crates and what is on the roofs, as in ARCADE: here there are goods in them */
        BigoPickup *p = &city->pickups[k]; if (p->taken || p->kind == BIGO_PICKUP_LAUNCHER) continue;
        if (used(c, p->id)) { bigo_city_take(city, k); continue; }
        if (len(p->x - h->x, p->z - h->z) > 4.5f || fabsf(p->y - h->y) > 6.0f) continue;
        static const int HOLDS[8] = { 33, 42, 15, 31, 16, 13, 41, 44 }; int g = p->kind == BIGO_PICKUP_SHRINE ? 32 : p->kind == BIGO_PICKUP_SHIELD ? 20 : HOLDS[roll(c, r->seed, 8)];
        bigo_cozy_spend(c, p->id); bigo_city_take(city, k); bigo_cozy_come_by(c, g, p->kind == BIGO_PICKUP_CRATE ? 1 + roll(c, r->seed, 2) : 1, 0, now); c->heard = 2; bigo_run_fx(r, BIGO_FX_PICKUP, p->x, p->y, p->z, p->x, p->y + 9.0f, p->z, 2.0f, now, 500u);
    }
    look(r, s, city);
}

/* ---- the bench, the pot, the counter, the boards, the bag ---------------------------------------------------------------------------------------------------- */
static const int BENCH_AT[4] = { SNUG_WOODWORK, SNUG_SMITHING, SNUG_CLOTH, SNUG_JEWELLERY }, POT_AT[2] = { SNUG_COOKING, SNUG_APOTHECARY };
int bigo_cozy_pages(int menu) { return menu == SNUG_MENU_BENCH || menu == SNUG_MENU_BAG ? 4 : menu == SNUG_MENU_BOOK ? 3 : menu == SNUG_MENU_MARKET ? 2 : menu == SNUG_MENU_POT || menu == SNUG_MENU_COUNTER ? 2 : 1; }
const char *bigo_cozy_page_name(const BigoCozy *c, int menu, int page) {
    (void)c; return menu == SNUG_MENU_BENCH ? snug_skill_name(BENCH_AT[page & 3]) : menu == SNUG_MENU_POT ? snug_skill_name(POT_AT[page & 1]) : menu == SNUG_MENU_COUNTER || menu == SNUG_MENU_MARKET ? (page ? "BUY" : "SELL") : menu == SNUG_MENU_BOOK ? (page == 2 ? "MADE HERE" : page ? "PEOPLE" : "WHAT HAPPENED") : menu == SNUG_MENU_BAG ? (page == 3 ? "THE TOWN" : page == 2 ? "NEIGHBOURS" : page ? "TRADES" : "GOODS") : menu == SNUG_MENU_ORDERS ? "ORDERS" : "THE PILE";
}
int bigo_cozy_can(const BigoCozy *c, int q) { int n = 999; for (int k = 0; k < 3; k++) { int g = snug_recipe(q, 3 + 2 * k), need = snug_recipe(q, 4 + 2 * k); if (g < 0 || need <= 0) continue; int has = bigo_cozy_total(c, g) / need; if (has < n) n = has; } return n; }
int bigo_cozy_rows(const BigoCozy *c, SnugRow *out, int max) {
    int n = 0;
    #define ROW(K, I, F) do { if (n < max) out[n++] = (SnugRow){ K, I, F }; } while (0)
    if (c->menu == SNUG_MENU_BENCH || c->menu == SNUG_MENU_POT) {
        int trade = c->menu == SNUG_MENU_BENCH ? BENCH_AT[c->page & 3] : POT_AT[c->page & 1];
        for (int hard = 0; hard <= 100; hard++) for (int q = 0; q < SNUG_GOODS - SNUG_MADE; q++) if (snug_recipe(q, 0) == trade && snug_recipe(q, 1) == hard) ROW(0, q, !snug_may_try(c->skill[trade], hard));      /* easy ones first; fine: not yet */
    } else if (c->menu == SNUG_MENU_COUNTER && c->page == 1) { if (!c->shop) for (int k = 0; k < snug_buys(); k++) ROW(1, snug_buy_good(k), k); }
    else if (c->menu == SNUG_MENU_COUNTER || (c->menu == SNUG_MENU_BAG && !c->page)) { for (int g = SNUG_GOODS - 1; g >= 0; g--) for (int f = 1; f >= 0; f--) if (c->have[g][f] > 0) ROW(0, g, f); }      /* what is made comes first */
    else if (c->menu == SNUG_MENU_MARKET && !c->page) { for (int k = 0; k < TOWN_GOODS; k++) for (int f = 1; f >= 0; f--) if (c->have[town_good(k)][f] > 0) ROW(3, town_good(k), f); for (int g = SNUG_GOODS - 1; g >= 0; g--) for (int f = 1; f >= 0; f--) if (c->have[g][f] > 0 && bigo_town_of_good(g) < 0) ROW(3, g, f); }      /* what the town lives on first */
    else if (c->menu == SNUG_MENU_MARKET) { for (int k = 0; k < TOWN_GOODS; k++) ROW(4, k, 0); }
    else if (c->menu == SNUG_MENU_BOOK && !c->page) { for (int k = c->town.t.book_n - 1; k >= 0; k--) ROW(5, k, 0); }
    else if (c->menu == SNUG_MENU_BOOK && c->page == 2) { for (int k = c->town.t.arts - 1; k >= 0; k--) ROW(7, k, 0); }
    else if (c->menu == SNUG_MENU_BOOK || (c->menu == SNUG_MENU_BAG && c->page == 3)) { for (int i = 0; i < TOWN_FOLK; i++) if (c->town.t.of[i].on) ROW(6, i, 0); }
    else if (c->menu == SNUG_MENU_BAG && c->page == 2) { for (int i = 0; i < SNUG_FOLK; i++) ROW(2, i, !c->met[i]); }
    else if (c->menu == SNUG_MENU_BAG) { for (int k = 0; k < SNUG_SKILLS; k++) ROW(1, k, 0); }
    else if (c->menu == SNUG_MENU_ORDERS) { for (int k = 0; k < SNUG_ORDERS; k++) if (c->order[k].n > 0) ROW(0, k, 0); }
    else if (c->menu == SNUG_MENU_PLANS && c->built < SNUG_PROJECTS && !c->raising) { for (int k = 0; k < 3; k++) if (snug_project_needs(c->built, 2 * k + 1) > 0) ROW(0, k, 0); }
    #undef ROW
    return n;
}
void bigo_cozy_move(BigoRun *r, int by, int page) {
    BigoCozy *c = &r->cozy; SnugRow row[SNUG_ROWS_MAX]; if (r->phase != BIGO_PHASE_SNUG) return;
    if (page) { int n = bigo_cozy_pages(c->menu); c->page = (c->page + page + n) % n; c->sel = c->top = 0; c->note[0] = 0; c->note_good = -1; c->heard = 1; }
    int n = bigo_cozy_rows(c, row, SNUG_ROWS_MAX); if (n < 1) { c->sel = c->top = 0; return; }
    if (by == 1 || by == -1) c->sel = (c->sel + by + n) % n; else c->sel = clampi(c->sel + by, 0, n - 1);
}
int bigo_cozy_price(const BigoRun *r, int g, int fine) {      /* what the counter you are at gives for one */
    const BigoCozy *c = &r->cozy; int k = g >= SNUG_MADE, fav = snug_favourite(k, (int)(mix(r->seed ^ 0xFA7u, (unsigned)(c->day * 2 + k)) & 0xffffu)) == g;
    return snug_sell(g, c->shop != 0, c->sold[g], fav, fine);
}
int bigo_cozy_fav(const BigoRun *r, int k) { return snug_favourite(k, (int)(mix(r->seed ^ 0xFA7u, (unsigned)(r->cozy.day * 2 + k)) & 0xffffu)); }

static int craft(BigoRun *r, ServerState *s, int q, unsigned now) {
    BigoCozy *c = &r->cozy; int trade = snug_recipe(q, 0), hard = snug_recipe(q, 1), g = SNUG_MADE + q; char b[96];
    if (!snug_may_try(c->skill[trade], hard)) { snprintf(b, sizeof b, "THAT IS BEYOND YOU YET: %s %d", snug_skill_name(trade), hard - 12); note(c, -1, b, now); return -1; }
    if (bigo_cozy_can(c, q) < 1) { note(c, -1, "YOU HAVE NOT GOT WHAT IT TAKES", now); return -1; }
    int today = snug_day_craft(c->day) == trade, right = roll(c, r->seed, 100) < snug_try_pct(c->skill[trade], hard, today), m = minute(s), late_ = snug_late_hour() * 60;
    if (m >= snug_wake_hour() * 60 || m + snug_craft_min(hard) < late_) day_night_clock_tick(&s->story_clock, snug_craft_min(hard));      /* it takes a little of the day, and never the night */
    if (!right) { learn(r, trade, hard, 0, now); note(c, -1, "NOT QUITE. EVERYTHING GOES BACK IN THE BOWL", now); return 0; }
    for (int k = 0; k < 3; k++) if (snug_recipe(q, 3 + 2 * k) >= 0) bigo_cozy_take(c, snug_recipe(q, 3 + 2 * k), snug_recipe(q, 4 + 2 * k));
    int fine = fine_one(r, trade, hard), n = snug_recipe(q, 2); bigo_cozy_come_by(c, g, n, fine, now); c->made += n; learn(r, trade, hard, 1, now); bigo_cozy_you_did(r, &s->players[0], SNUG_V_MADE, g, n, now); snugger(c, 6); c->keep = 1;
    if (n > 1) snprintf(b, sizeof b, "%s%d %s", fine ? "FINE WORK: " : "", n, snug_good_name(g)); else snprintf(b, sizeof b, "%s%s", fine ? "FINE WORK: " : "", snug_good_name(g));
    note(c, g, b, now); return 1;
}
/* E on the line you are on; all: as many as there are. 1 done, 0 it did not come right, -1 it cannot be */
int bigo_cozy_do(BigoRun *r, ServerState *s, int all, unsigned now) {
    BigoCozy *c = &r->cozy; SnugRow row[SNUG_ROWS_MAX]; char b[96]; int got = -1; if (r->phase != BIGO_PHASE_SNUG) return -1;
    int n = bigo_cozy_rows(c, row, SNUG_ROWS_MAX); if (n < 1) return -1; c->sel = clampi(c->sel, 0, n - 1); const SnugRow q = row[c->sel];
    if (c->menu == SNUG_MENU_BENCH || c->menu == SNUG_MENU_POT) {
        int made = 0, most = all ? bigo_cozy_can(c, q.id) : 1; if (most < 1) most = 1; if (most > 20) most = 20;
        for (int k = 0; k < most; k++) { got = craft(r, s, q.id, now); made += got > 0; if (got < 0) break; }
        if (all && made > 1) { snprintf(b, sizeof b, "%d TIMES %s", made, snug_good_name(SNUG_MADE + q.id)); note(c, SNUG_MADE + q.id, b, now); got = 1; }
    } else if (c->menu == SNUG_MENU_MARKET && c->page == 0) {
        int pay = 0, sold = 0; const int k = bigo_town_of_good(q.id); while (c->have[q.id][q.fine] > 0) { pay += k >= 0 ? bigo_town_you_trade(&c->town.t, k, 1) * (q.fine ? 2 : 1) : bigo_cozy_price(r, q.id, q.fine); c->have[q.id][q.fine]--; if (k < 0) c->sold[q.id]++; sold++; if (!all) break; }
        c->money += pay; c->earned += pay; snprintf(b, sizeof b, "%d %s: $%d", sold, snug_good_name(q.id), pay); note(c, q.id, b, now); got = 1;
    } else if (c->menu == SNUG_MENU_MARKET) {
        int cost = 0, k = 0; for (; k < (all ? 5 : 1) && c->town.t.stock[q.id] > 0 && c->money >= bigo_town_price(&c->town.t, q.id); k++) { const int p = bigo_town_you_trade(&c->town.t, q.id, -1); c->money -= p; cost += p; bigo_cozy_come_by(c, town_good(q.id), 1, 0, now); }
        if (!k) note(c, -1, c->town.t.stock[q.id] > 0 ? "YOU CANNOT PAY FOR THAT YET" : "THERE IS NONE TO BE HAD", now); else { snprintf(b, sizeof b, "%d %s FOR $%d", k, snug_good_name(town_good(q.id)), cost); note(c, town_good(q.id), b, now); got = 1; }
    } else if (c->menu == SNUG_MENU_BOOK) { return -1;
    } else if (c->menu == SNUG_MENU_COUNTER && c->page == 0) {
        int pay = 0, sold = 0; while (c->have[q.id][q.fine] > 0) { pay += bigo_cozy_price(r, q.id, q.fine); c->have[q.id][q.fine]--; c->sold[q.id]++; sold++; if (!all) break; }
        c->money += pay; c->earned += pay; snprintf(b, sizeof b, sold > 1 ? "%d %s: $%d" : "%d %s: $%d", sold, snug_good_name(q.id), pay); note(c, q.id, b, now); got = 1;
    } else if (c->menu == SNUG_MENU_COUNTER) {
        int cost = snug_buy_price(q.fine), k = 0; for (; k < (all ? 5 : 1) && c->money >= cost; k++) { c->money -= cost; bigo_cozy_come_by(c, q.id, 1, 0, now); }
        if (!k) note(c, -1, "YOU CANNOT PAY FOR THAT YET", now); else { snprintf(b, sizeof b, "%d %s FOR $%d", k, snug_good_name(q.id), k * cost); note(c, q.id, b, now); got = 1; }
    } else if (c->menu == SNUG_MENU_ORDERS) {
        SnugOrder *o = &c->order[q.id]; if (bigo_cozy_total(c, o->good) < o->n) note(c, o->good, "NOT YET. IT WILL WAIT", now);
        else { bigo_cozy_take(c, o->good, o->n); c->money += o->pay; c->earned += o->pay; c->orders_done++; snugger(c, 30); snprintf(b, sizeof b, "OFF IT GOES ON THE NEXT BOAT: $%d", o->pay); note(c, o->good, b, now); bigo_cozy_you_did(r, &s->players[0], SNUG_V_ORDER, o->good, o->n, now); memset(o, 0, sizeof *o); got = 1; }
    } else if (c->menu == SNUG_MENU_PLANS) {
        int g = snug_project_needs(c->built, 2 * q.id), need = snug_project_needs(c->built, 2 * q.id + 1) - c->put[q.id], has = bigo_cozy_total(c, g), give = has < need ? has : need;
        if (need <= 0) note(c, g, "THERE IS ENOUGH OF THAT", now); else if (give <= 0) note(c, g, "YOU HAVE NONE TO GIVE", now); else { if (!all) give = 1; bigo_cozy_take(c, g, give); c->put[q.id] += give; snprintf(b, sizeof b, "%d %s ON THE PILE", give, snug_good_name(g)); note(c, g, b, now); snugger(c, 4 * give); got = 1; }
        int full = 1; for (int k = 0; k < 3; k++) full &= c->put[k] >= snug_project_needs(c->built, 2 * k + 1);
        if (full && bigo_cozy_friends(c) < snug_project_friends(c->built)) { note(c, -1, "IT IS ALL HERE. FIDGET WAITS UNTIL THE VILLAGE KNOWS YOU BETTER", now); }
        else if (full) { c->raising = 1; note(c, -1, "THAT IS ALL OF IT. FIDGET WILL BE UP ALL NIGHT", now); }
    } else if (c->menu == SNUG_MENU_BAG && !c->page) {
        int what = snug_use(q.id); if (!what) { note(c, q.id, "KEEP IT, SELL IT, OR GIVE IT TO SOMEBODY", now); return -1; }
        c->have[q.id][q.fine]--; snugger(c, snug_use_snug(q.id, q.fine)); got = 1; note(c, q.id, what == 1 ? "THAT WAS GOOD" : "UP IT GOES", now);
        if (what == 2) { const PlayerState *h = &s->players[0]; bigo_cozy_close(r, now); for (int k = 0; k < 8; k++) { float a = 0.785f * (float)k; bigo_run_fx(r, BIGO_FX_PICKUP, h->x + 2.0f, h->y + 34.0f, h->z, h->x + 2.0f + 14.0f * cosf(a), h->y + 34.0f + 14.0f * sinf(a), h->z + 6.0f * sinf(3.0f * a), 3.0f, now, 1600u); } bigo_run_fx(r, BIGO_FX_PICKUP, h->x + 2.0f, h->y + 4.0f, h->z, h->x + 2.0f, h->y + 36.0f, h->z, 2.0f, now, 1200u); }
    }
    c->heard = got > 0 ? 2 : 3; n = bigo_cozy_rows(c, row, SNUG_ROWS_MAX); if (c->sel >= n) c->sel = n > 0 ? n - 1 : 0;
    if (got > 0) c->keep = 1;
    return got;
}
