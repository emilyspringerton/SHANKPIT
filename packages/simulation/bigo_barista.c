/* bigo_barista.c -- see bigo_barista.h. */
#include "bigo_run.h"
#include "../goldenband/garm.h"
#include "../world/bigo_campus.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* PARENA, generated into bigo_barista_rules.c */
int barista_home(int); int barista_scale_cu(void); int barista_plate_cu(void); int barista_place(int, int); int barista_near_u(void); int barista_next(int, int, int, int, int, int); int barista_greets_ms(void);
int barista_rest_ms(int); int barista_guest_ms(int); int barista_finger_mm_s(void); int barista_stop_ms(void); int barista_stop_mm(void); int barista_hit_cns(void); int barista_hit_most_cns(void); int barista_awake_s(void);
int barista_lean_deg(void); int barista_lean_dps(void);
int campus_shop_price(int); int campus_shop_heal(int); int campus_shop_shield(int);

static GArmKit g_kit; static GArm g_arm; static int g_tried;      /* there is one of it */
int bigo_barista_ready(void) {
    static const char *const MOVES[BARISTA_CLIPS] = { "idle", "wipe", "greet", "brew" };
    if (!g_tried) { const char *dir = getenv("SHANKPIT_BARISTA"); g_tried = 1; if (!dir) dir = "assets/goldenband/barista"; if (!garm_kit_load(&g_kit, dir, "barista", MOVES, BARISTA_CLIPS)) fprintf(stderr, "[barista] no robot in %s: the west end of the bar stays shut\n", dir); }
    return g_kit.ready;
}
int bigo_barista_policies(void) { return bigo_barista_ready() ? g_kit.pols : 0; }
int bigo_barista_brew_ticks(void) { static int at; if (!at && bigo_barista_ready()) { const GArmClip *c = &g_kit.clip[BARISTA_BREW]; at = (int)c->clip.duration_ticks; for (int k = 0; k < c->events; k++) if (!strcmp(c->event[k].name, "serve")) at = c->event[k].tick; } return at ? at : 1; }
static int until(unsigned ms, unsigned now) { return (int)(ms - now) > 0; }
static unsigned roll(BigoBarista *b) { unsigned r = b->rng ? b->rng : 0xC0FFEEu; r ^= r << 13; r ^= r >> 17; r ^= r << 5; return b->rng = r ? r : 1u; }

/* ---- where ---- */
static float scale(void) { return (float)barista_scale_cu() * 0.01f; }
static void home(float *u, float *v) { const CampusHouse *h = bigo_campus_house(barista_home(0)); *u = h->u0 + ((float)barista_home(2) + 0.5f) * CAMPUS_CELL; *v = h->v0 + ((float)barista_home(3) + 0.5f) * CAMPUS_CELL; }
void bigo_barista_spot(const float m[3], float *u, float *v, float *y) { float a, b; home(&a, &b); *u = a + m[1] * scale(); *v = b + m[0] * scale(); *y = CAMPUS_STOREY * (float)barista_home(1) + (float)barista_plate_cu() * 0.01f + m[2] * scale(); }
static void own(float u, float v, float y, float m[3]) { float a, b; home(&a, &b); m[0] = (v - b) / scale(); m[1] = (u - a) / scale(); m[2] = (y - CAMPUS_STOREY * (float)barista_home(1) - (float)barista_plate_cu() * 0.01f) / scale(); }
void bigo_barista_place(int k, float m[3]) { for (int e = 0; e < 3; e++) m[e] = (float)barista_place(k, e) * 0.001f; }
/* the same bars as in GOLDEN BAND robots/moves/barista_bar.txt */
const BaristaBar *bigo_barista_body(int *n) {
    static const BaristaBar B[] = { { 0, { 0, 0, -0.10f }, { 0, 0, 0 }, 0.075f }, { 1, { 0, 0, 0.138f }, { -0.425f, 0, 0.138f }, 0.060f }, { 1, { -0.425f, 0, 0.138f }, { -0.425f, 0, 0 }, 0.055f }, { 2, { 0, 0, 0.007f }, { -0.3922f, 0, 0.007f }, 0.050f },
        { 2, { -0.3922f, 0, 0.007f }, { -0.3922f, 0, 0.1333f }, 0.042f }, { 3, { 0, 0, 0 }, { 0, -0.0997f, 0 }, 0.042f }, { 4, { 0, 0, 0 }, { 0, 0.0996f, 0 }, 0.042f }, { 5, { 0, 0, 0 }, { 0, 0, 0.145f }, 0.045f } };
    *n = (int)(sizeof B / sizeof B[0]); return B;
}
static void on_link(const BaristaFrame *f, const float a[3], float p[3]) { for (int e = 0; e < 3; e++) p[e] = f->o[e] + f->x[e] * a[0] + f->y[e] * a[1] + f->z[e] * a[2]; }

/* ---- what the physics says ---- */
static void frame(const double p[3], const double q[4], BaristaFrame *f) {
    double x = q[0], y = q[1], z = q[2], w = q[3]; for (int e = 0; e < 3; e++) f->o[e] = (float)p[e];
    f->x[0] = (float)(1 - 2 * (y * y + z * z)); f->x[1] = (float)(2 * (x * y + z * w)); f->x[2] = (float)(2 * (x * z - y * w));
    f->y[0] = (float)(2 * (x * y - z * w)); f->y[1] = (float)(1 - 2 * (x * x + z * z)); f->y[2] = (float)(2 * (y * z + x * w));
    f->z[0] = (float)(2 * (x * z + y * w)); f->z[1] = (float)(2 * (y * z - x * w)); f->z[2] = (float)(1 - 2 * (x * x + y * y));
}
static void look(BigoBarista *b, float dt) {
    double p[GROBOT_MAX_JOINTS][3], q[GROBOT_MAX_JOINTS][4], hp[3], hq[4]; float was[3] = { b->hand.o[0], b->hand.o[1], b->hand.o[2] };
    garm_frames(&g_kit, &g_arm, p, q); for (int k = 0; k < BARISTA_LINKS; k++) frame(p[k], q[k], &b->link[k]);
    garm_hand(&g_kit, &g_arm, hp, hq); frame(hp, hq, &b->hand); b->off = (float)g_arm.off; b->work = (float)g_arm.torque;
    if (dt > 0) { float v = sqrtf((b->hand.o[0] - was[0]) * (b->hand.o[0] - was[0]) + (b->hand.o[1] - was[1]) * (b->hand.o[1] - was[1]) + (b->hand.o[2] - was[2]) * (b->hand.o[2] - was[2])) / dt; b->speed += (v - b->speed) * 0.4f; }
}

/* ---- what happens when: the moves' own list ---- */
static void happens(BigoBarista *b, const GArmEvent *e, unsigned now) {
    const char *n = e->name; int v = e->value > 0.5;
    if (!strcmp(n, "open")) return;                                    /* (its fingers: grip_to) */
    if (!strcmp(n, "step")) b->step = (int)(e->value + 0.5);
    else if (!strcmp(n, "grind")) b->grind = v;
    else if (!strcmp(n, "shot")) b->shot = v;
    else if (!strcmp(n, "steam")) b->steam = v;
    else if (!strcmp(n, "pour")) b->pour = v;
    else if (!strcmp(n, "slide")) b->slide = v;
    else if (!strcmp(n, "take_filter")) { b->have = BARISTA_HAS_FILTER; b->clunks++; }
    else if (!strcmp(n, "leave_filter")) { b->have = BARISTA_HAS_NOTHING; b->clunks++; }
    else if (!strcmp(n, "take_jug")) { b->have = BARISTA_HAS_JUG; b->clinks++; }
    else if (!strcmp(n, "leave_jug")) { b->have = BARISTA_HAS_NOTHING; b->clinks++; }
    else if (!strcmp(n, "take_cloth")) b->have = BARISTA_HAS_CLOTH;
    else if (!strcmp(n, "leave_cloth")) b->have = BARISTA_HAS_NOTHING;
    else if (!strcmp(n, "take_cup")) { if (b->cup == BARISTA_CUP_NONE) b->coffee = b->milk = 0; b->cup = BARISTA_CUP_HAND; b->have = BARISTA_HAS_CUP; b->clinks++; }
    else if (!strcmp(n, "leave_cup")) { b->have = BARISTA_HAS_NOTHING; b->cup = b->coffee > 0 ? BARISTA_CUP_PASS : BARISTA_CUP_TRAY; bigo_barista_place(b->cup == BARISTA_CUP_PASS ? 6 : 1, b->cup_at); b->clinks++; }
    else if (!strcmp(n, "serve")) { b->cup = BARISTA_CUP_OUT; bigo_barista_place(7, b->cup_at); b->coffee = b->milk = 1; b->out_ms = now ? now : 1u; b->made++; b->chirps++; }
}
static float fingers(const BigoBarista *b) {      /* how far apart they are to be now */
    const GArmClip *c = &g_kit.clip[b->clip]; float to = 40.0f; if (!b->busy) return b->grip; for (int k = 0; k < c->events; k++) if (c->event[k].tick <= b->tick && !strcmp(c->event[k].name, "open")) to = (float)c->event[k].value; return to;
}
/* one tick of the move it is at. The whole of it happens whether anybody looks or not; the physics only when somebody could */
static void one_tick(BigoBarista *b, int wait, unsigned now) {
    const GArmClip *c = &g_kit.clip[b->clip]; const float dt = 1.0f / 64.0f; int was = b->tick, last = (int)c->clip.duration_ticks - 1;
    if (b->on) { g_arm.lean[0] = (double)b->lean * 0.0174533; garm_tick(&g_kit, &g_arm, wait || !b->busy); b->tick = g_arm.tick; look(b, dt); }
    else if (b->busy && b->tick < last) b->tick++;
    if (b->busy) for (int k = 0; k < c->events; k++) if (c->event[k].tick <= b->tick && (c->event[k].tick > was || (was == 0 && b->tick > 0 && c->event[k].tick == 0))) happens(b, &c->event[k], now);
    float to = fingers(b), v = (float)barista_finger_mm_s() * dt; b->grip += to - b->grip > v ? v : to - b->grip < -v ? -v : to - b->grip;
    if (!wait) { if (b->shot) { b->coffee += dt / 4.2f; if (b->coffee > 1) b->coffee = 1; } if (b->pour) { b->milk += dt / 1.45f; if (b->milk > 1) b->milk = 1; } }
    if (b->cup == BARISTA_CUP_HAND) { b->cup_at[0] = b->hand.o[0]; b->cup_at[1] = b->hand.o[1]; b->cup_at[2] = b->hand.o[2] - 0.055f; }
    if (b->slide && b->cup == BARISTA_CUP_PASS && b->on) { float x = b->hand.o[0] + 0.012f + 0.0375f; if (x > b->cup_at[0]) b->cup_at[0] = x; }      /* it pushes it, with its fist */
    if (b->busy && b->tick >= last) { b->busy = 0; b->step = 0; b->rest_ms = now + (unsigned)barista_rest_ms((int)(roll(b) % 100u)); if (b->clip == BARISTA_GREET) b->greeted = 1; }
}
static int in_its_way(const BigoBarista *b, const float you[3]) {      /* how near you are to any of it. you: your feet, in its metres */
    int n; const BaristaBar *q = bigo_barista_body(&n); float least = (float)barista_stop_mm() * 0.001f + 0.97f / scale(), tall = HUMANOID_TALL / scale(); if (hypotf(you[0], you[1]) > 1.7f) return 0;
    for (int k = 1; k < n; k++) for (int s = 0; s <= 4; s++) {
        float l[3], p[3]; for (int e = 0; e < 3; e++) l[e] = q[k].a[e] + (q[k].b[e] - q[k].a[e]) * (float)s * 0.25f; on_link(&b->link[q[k].link], l, p);
        float dz = p[2] < you[2] ? you[2] - p[2] : p[2] > you[2] + tall ? p[2] - you[2] - tall : 0, d = hypotf(hypotf(p[0] - you[0], p[1] - you[1]), dz) - q[k].r; if (d < least) return 1;
    }
    return 0;
}

/* ---- every frame ---- u, v, y: you, on the campus; house, storey: where that is; guest: one of the others would like one */
void bigo_barista_tick(BigoBarista *b, float u, float v, float y, int house, int storey, int alive, int guest, unsigned now, float dt) {
    if (!bigo_barista_ready()) { b->on = b->at = b->near_ = 0; return; }
    float m[3], a, c; own(u, v, y, m); home(&a, &c); int was = b->on, lobby = house == barista_home(0) && storey == barista_home(1);
    b->on = lobby || (house == barista_home(0) && abs(storey - barista_home(1)) <= 1) || (house < 0 && hypotf(u - a, v - c) < 130.0f);
    b->near_ = alive && lobby && hypotf(u - a, v - c) < (float)barista_near_u() && u < a + 33.0f && v < c + 21.0f;      /* (in the bar: not behind its walls) */
    b->at = alive && lobby && m[0] > 1.0f && m[0] < 2.7f && fabsf(m[1]) < 1.15f && fabsf(m[2] + (float)barista_plate_cu() / (float)barista_scale_cu()) < 0.6f;
    if (!b->near_ && until(b->greet_ms, now) == 0) b->greeted = 0;
    if (b->near_) b->greet_ms = now + (unsigned)barista_greets_ms();
    if (b->on && !was) { garm_start(&g_kit, &g_arm, b->clip, b->busy ? b->tick : (int)g_kit.clip[b->clip].clip.duration_ticks - 1); if (!b->busy) b->tick = g_arm.tick; b->grip = b->busy ? fingers(b) : 40.0f; look(b, 0); b->speed = 0; }
    if (b->busy && b->clip == BARISTA_IDLE && b->tick > 24 && (b->ordered || (b->near_ && (b->cup != BARISTA_CUP_OUT || !b->greeted)))) { b->busy = 0; b->rest_ms = now; }      /* somebody: it stops looking about */
    int blocked = b->on && alive && in_its_way(b, m); if (blocked && !until(b->stop_ms, now)) b->stops++;
    if (blocked) b->stop_ms = now + (unsigned)barista_stop_ms();
    b->waits = b->on && until(b->stop_ms, now);
    if (!b->busy && !until(b->rest_ms, now) && !b->waits) {      /* and what next */
        int next = barista_next(b->ordered, b->cup == BARISTA_CUP_OUT, b->near_, guest, b->greeted, (int)(roll(b) % 100u));
        if (next == BARISTA_IDLE || next == BARISTA_GREET || fabsf(b->lean) < 3.0f) { b->clip = next; b->tick = 0; b->busy = 1; if (next == BARISTA_GREET) b->chirps++; if (b->on) garm_play(&g_kit, &g_arm, next); } else b->rest_ms = now;
        if (next == BARISTA_BREW || next == BARISTA_WIPE) b->step = 0;
    }
    /* it turns to you, when it has nothing better to do */
    float to = 0; int free_ = b->clip == BARISTA_IDLE || b->clip == BARISTA_GREET; if (free_ && b->near_ && (b->busy || until(b->rest_ms, now))) { to = atan2f(m[1], m[0]) * 57.29578f; float most = (float)barista_lean_deg(); to = to > most ? most : to < -most ? -most : to; }
    float turn = (float)barista_lean_dps() * dt; b->lean += to - b->lean > turn ? turn : to - b->lean < -turn ? -turn : to - b->lean;
    b->left += dt * 64.0f; if (b->left > 12.0f) b->left = 12.0f;
    for (; b->left >= 1.0f; b->left -= 1.0f) one_tick(b, b->waits || (b->on && b->off > 0.05f), now);      /* (shoved out of place: first back, then on) */
}
/* E, before it: 1 the coffee is yours, 2 it is ordered, -1 not without money */
int bigo_barista_use(BigoRun *r, ServerState *s, unsigned now) {
    BigoBarista *b = &r->barista; PlayerState *h = &s->players[0]; int price = campus_shop_price(1); if (!b->at) return 0;
    if (r->story.on && r->story.money < price) { r->campus.no_ms = now ? now : 1u; return -1; }
    if (b->cup != BARISTA_CUP_OUT) { if (b->ordered) return 0; b->ordered = 1; b->chirps++; return 2; }
    if (r->story.on) { bigo_story_earn(r, -price, now); r->story.did |= BIGO_DID_LUNCH; }
    h->health += campus_shop_heal(1); if (h->health > r->max_hp) h->health = r->max_hp; h->shield += campus_shop_shield(1); if (h->shield > 100) h->shield = 100;
    r->campus.awake_ms = now + (unsigned)barista_awake_s() * 1000u; r->campus.bought = 1; r->campus.meals++; r->campus.no_ms = 0;
    b->cup = BARISTA_CUP_NONE; b->ordered = 0; b->served++; b->guest = 0; return 1;
}

/* ---- shot at, or worse ---- */
static void city_to_own(const BigoCity *c, float x, float y, float z, float m[3]) { const BigoCampus *q = bigo_campus(c); float u, v; bigo_campus_uv(q, x, z, &u, &v); own(u, v, y - bigo_campus_y(c), m); }
static void shove(BigoBarista *b, int link, const float at[3], const float way[3], float ns, unsigned now) {
    double j[3], p[3]; float most = (float)barista_hit_most_cns() * 0.01f; if (ns > most) ns = most; for (int e = 0; e < 3; e++) { j[e] = (double)(way[e] * ns); p[e] = (double)at[e]; b->hit_at[e] = at[e]; }
    garm_shove(&g_arm, link, j, p); b->hits++; b->hit_ms = now ? now : 1u; b->stop_ms = now + (unsigned)barista_stop_ms();
}
/* does a shot meet it, this side of `range`? The point of the bar it meets is a joint's: 1 + its link */
static int ray(const BigoBarista *b, const float o[3], const float d[3], float range, float *t, float at[3]) {
    int n, hit = 0; const BaristaBar *q = bigo_barista_body(&n);
    for (int k = 0; k < n; k++) for (int s = 0; s <= 10; s++) {      /* balls along the bar */
        float l[3], p[3], w[3], g = 0, h = 0; for (int e = 0; e < 3; e++) l[e] = q[k].a[e] + (q[k].b[e] - q[k].a[e]) * (float)s * 0.1f; on_link(&b->link[q[k].link], l, p);
        for (int e = 0; e < 3; e++) { w[e] = p[e] - o[e]; g += w[e] * d[e]; } for (int e = 0; e < 3; e++) h += (w[e] - d[e] * g) * (w[e] - d[e] * g); if (g < 0 || h > q[k].r * q[k].r) continue; g -= sqrtf(q[k].r * q[k].r - h);
        if (g < range) { range = g; hit = 1 + q[k].link; for (int e = 0; e < 3; e++) at[e] = o[e] + d[e] * g; }
    }
    *t = range; return hit;
}
int bigo_barista_shot(BigoRun *r, const BigoCity *c, float ox, float oy, float oz, float dx, float dy, float dz, float range, int damage, float hit[3], unsigned now) {
    BigoBarista *b = &r->barista; if (!b->on || !r->campus.on || !c || !bigo_campus(c)) return 0;
    float o[3], e_[3], d[3], at[3], t, l = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-9f; city_to_own(c, ox, oy, oz, o); city_to_own(c, ox + dx / l, oy + dy / l, oz + dz / l, e_); for (int e = 0; e < 3; e++) d[e] = (e_[e] - o[e]) * scale();
    int link = ray(b, o, d, range / scale(), &t, at); if (!link) return 0;
    shove(b, link - 1, at, d, (float)damage * (float)barista_hit_cns() * 0.01f, now); if (hit) { hit[0] = ox + dx / l * t * scale(); hit[1] = oy + dy / l * t * scale(); hit[2] = oz + dz / l * t * scale(); }
    return 1;
}
void bigo_barista_blast(BigoRun *r, const BigoCity *c, float x, float y, float z, float radius, int damage, unsigned now) {
    BigoBarista *b = &r->barista; if (!b->on || !r->campus.on || !c || !bigo_campus(c)) return;
    float o[3], w[3], l = 0; city_to_own(c, x, y, z, o); const float *p = b->link[3].o; for (int e = 0; e < 3; e++) { w[e] = p[e] - o[e]; l += w[e] * w[e]; } l = sqrtf(l) + 1e-6f; if (l * scale() > radius) return;
    for (int e = 0; e < 3; e++) w[e] /= l; shove(b, 3, p, w, (float)damage * (1.0f - l * scale() / radius) * (float)barista_hit_cns() * 0.02f, now);
}
