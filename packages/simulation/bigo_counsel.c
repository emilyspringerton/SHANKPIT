/* bigo_counsel.c -- see bigo_counsel.h. What he says and every number: PARENA story_jobs.prn -> story_jobs.c */
#include "bigo_run.h"
#include "../world/bigo_ground.h"
#include "witness_ai.h"

#include <math.h>
#include <string.h>

int gunn_num(int); int shell_rite(int, int); char *shell_note(int, int); int shell_again_ms(void); int shell_crowd(void);
int job_talk_u(void); int job_here_u(void); int job_vanish_u(void); int job_count(void); int story_home_block_x(void); int story_home_block_z(void); int story_good_price(int);
int office_guard_u(void); int taxi_ring_cu(void); int taxi_stop_kmh(void); int taxi_drop_cu(void); int taxi_drop_kmh(void);
char *bigo_shop_name(int);

#define DEG 57.29578f
static float len(float x, float z) { return sqrtf(x * x + z * z); }
static float far_from(const PlayerState *h, const float p[3]) { return len(h->x - p[0], h->z - p[2]); }

/* ---- where ------------------------------------------------------------------------------------------------------------------------------------ */
static int noodles(const BigoShop *q, int open) { return open && !strcmp(bigo_shop_name(q->what), "NOODLES"); }
/* out from (u, v) of a front to where the street begins */
static int kerb(const BigoCity *c, const BigoFrame *f, float u, float v, float p[3], float ring[3]) {
    float y, x, z, v0 = v; for (; v > v0 - 60.0f; v -= 0.5f) { bigo_frame_at(f, u, v, &x, &z); if (bigo_city_street_y(c, x, z, &y)) break; }
    if (v <= v0 - 60.0f) return 0;
    if (p) { bigo_frame_at(f, u, v + 2.0f, &p[0], &p[2]); p[1] = bigo_city_ground_y(c, p[0], p[2]); }
    bigo_frame_at(f, u, v - (float)gunn_num(5) * 0.01f, &ring[0], &ring[2]);
    return bigo_city_street_y(c, ring[0], ring[2], &ring[1]);
}
/* the stool by the counter, right of the middle (bigo_lots.c puts it there) */
static void stool(const BigoShop *q, float *u, float *v) { *u = q->u + 7.4f; *v = bigo_noodle_stool_v(q); }
static void place(BigoCounsel *g, const BigoCity *c) {
    int hx = story_home_block_x(), hz = story_home_block_z(), found = 0; float best = 1e18f;
    g->placed = -1;
    for (int far_ = 0; far_ < 9 && !found; far_++) for (int j = -far_; j <= far_ && !found; j++) for (int i = -far_; i <= far_ && !found; i++)
        if (((i < 0 ? -i : i) == far_ || (j < 0 ? -j : j) == far_) && bigo_block_office(c, hx + i, hz + j, &g->at)) { g->bx = hx + i; g->bz = hz + j; found = 1; }
    if (!found) return;
    bigo_office_at(&g->at, 0, 3.0f, &g->door[0], &g->door[2]); g->door[1] = g->at.at.oy + OFFICE_FLOOR;
    if (!kerb(c, &g->at.at, g->at.cu + 14.0f, g->at.v0 - 18.0f, g->pick, g->ring)) return;
    found = 0;
    for (int j = -9; j <= 9; j++) for (int i = -9; i <= 9; i++) {
        static BigoRowUnit u[BIGO_ROWS_MAX]; static BigoStrip s; int n = bigo_block_rows(c, g->bx + i, g->bz + j, u), m = !n && bigo_block_strip(c, g->bx + i, g->bz + j, &s) && s.plan == BIGO_PLAN_PLAZA ? s.shops : 0;
        for (int k = 0; k < n + m; k++) {
            const BigoShop *q = k < n ? &u[k].s : &s.shop[k - n]; if (!noodles(q, k < n ? u[k].open : q->open)) continue;
            float x, z; bigo_frame_at(&q->at, q->u, q->v, &x, &z); float d = len(x - g->door[0], z - g->door[2]); if (d >= best) continue;
            BigoShop was = g->shop; float drop[3]; g->shop = *q;
            if (!kerb(c, &q->at, q->u, q->v - 0.5f, NULL, drop)) { g->shop = was; continue; }
            memcpy(g->drop, drop, sizeof drop); best = d; found = 1;
        }
    }
    if (!found) return;
    float u, v; stool(&g->shop, &u, &v); bigo_frame_at(&g->shop.at, u, v, &g->seat[0], &g->seat[2]); g->seat[1] = g->shop.at.oy + 0.1f;
    g->placed = 1;
}
void bigo_counsel_stage(BigoCounsel *g, const BigoCity *city) { if (!g->placed) place(g, city); }
static int in_shop(const BigoCounsel *g, float x, float z) {
    float ox, oz, ux, uz, vx, vz; const BigoFrame *f = &g->shop.at;
    bigo_frame_at(f, 0, 0, &ox, &oz); bigo_frame_at(f, 1, 0, &ux, &uz); bigo_frame_at(f, 0, 1, &vx, &vz);
    float u = (x - ox) * (ux - ox) + (z - oz) * (uz - oz), v = (x - ox) * (vx - ox) + (z - oz) * (vz - oz);
    return fabsf(u - g->shop.u) < g->shop.w * 0.5f && v > g->shop.v && v < g->shop.v + g->shop.d;
}
static float floor_at(const BigoCounsel *g, const BigoCity *c, float x, float z, float near_y) {
    float a, b, y; bigo_office_in(&g->at, x, z, &a, &b);
    if (bigo_office_inside(&g->at, a, b)) return g->at.at.oy + OFFICE_FLOOR;
    if (in_shop(g, x, z)) return g->shop.at.oy + 0.1f;
    return bigo_city_floor_y(c, x, z, near_y, &y) ? y : bigo_city_ground_y(c, x, z);
}

/* ---- he himself ------------------------------------------------------------------------------------------------------------------------------- */
static void to(BigoCounsel *g, int stage, unsigned now) { g->stage = stage; g->stage_ms = now ? now : 1u; }
static void leg(BigoCounsel *g, float x, float z) { if (g->n < BIGO_COUNSEL_WAY) { g->way[g->n][0] = x; g->way[g->n][1] = z; g->n++; } }
static void turn_to(BigoFolk *f, float yaw, float dt) { float d = yaw - f->yaw; while (d > 180) d -= 360; while (d < -180) d += 360; float k = dt * 9.0f; f->yaw += d * (k > 1 ? 1 : k); while (f->yaw > 180) f->yaw -= 360; while (f->yaw < -180) f->yaw += 360; }
/* along his way; 1 when he is at the end of it */
static int walks(BigoCounsel *g, const BigoCity *c, float dt) {
    BigoFolk *f = &g->him; float left = (float)gunn_num(0) * 0.01f * dt;
    while (g->w < g->n && left > 0.0f) {
        float dx = g->way[g->w][0] - f->wx, dz = g->way[g->w][1] - f->wz, d = len(dx, dz);
        if (d <= left) { f->wx = g->way[g->w][0]; f->wz = g->way[g->w][1]; left -= d; g->w++; continue; }
        f->vx = dx / d; f->vy = dz / d; f->wx += f->vx * left; f->wz += f->vy * left; left = 0;
    }
    f->wy = floor_at(g, c, f->wx, f->wz, f->wy); f->state = FOLK_WALKS;
    if (!f->foe) turn_to(f, atan2f(f->vx, f->vy) * DEG, dt);
    return g->w >= g->n;
}
/* any of the dead he can reach: as in the lobby, and from the window of a car. Who is between them he does not look (bigo_counsel.h: leave it) */
static void shoots(BigoRun *r, ServerState *s, BigoCounsel *g, unsigned now, float dt) {
    BigoFolk *f = &g->him; float reach = (float)office_guard_u(), best = reach * reach; int was = f->foe, at = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i]; float dx = p->x - f->wx, dz = p->z - f->wz, d2 = dx * dx + dz * dz;
        if (!p->active || p->state == STATE_DEAD || fabsf(p->y - f->wy) > 11.0f || witness_ai_role_for_player(i) != WITNESS_AI_ROLE_ZOMBIE) continue;
        if (i == was) d2 *= 0.6f;      /* (he finishes what he begins) */
        if (d2 < best) { best = d2; at = i; }
    }
    f->foe = at; f->shot = 0; if (!at) return;
    if (!was) f->until_ms = now + 450u;
    turn_to(f, atan2f(s->players[at].x - f->wx, s->players[at].z - f->wz) * DEG, dt);
    bigo_office_fires(r, s, f, now); if (f->shot) g->shot_ms = now;
}
/* he goes with you: out of the office's hands, from where he stands to the kerb */
static void comes_out(BigoRun *r, BigoCounsel *g, unsigned now) {
    BigoFolk *f = &r->office.folk[BIGO_COUNSEL]; int w[OFFICE_NODES], from = f->state == FOLK_DOES && f->place >= 0 ? OFFICE_PLACE[f->place].node : f->node;
    g->him = *f; g->him.with = 0; g->him.foe = 0; g->him.turn = 0; g->shown = 1; g->n = g->w = 0;
    int n = bigo_office_way(from, ON_STREET, w, OFFICE_NODES); float x, z;
    for (int k = 0; k < n; k++) { bigo_office_at(&g->at, OFFICE_NODE[w[k]][0], OFFICE_NODE[w[k]][1], &x, &z); leg(g, x, z); }
    leg(g, g->pick[0], g->pick[2]);
    to(g, BIGO_GUNN_OUT, now);
}
/* it came to nothing: he is at the office again, and it begins with him */
static void went_back(BigoRun *r, BigoCounsel *g, const char *why, unsigned now) { g->shown = 0; g->half = 0; to(g, BIGO_GUNN_WAITS, now); if (why) bigo_run_toast(r, now, why); }

/* ---- the shell --------------------------------------------------------------------------------------------------------------------------------- */
void bigo_counsel_egg(BigoRun *r, int weapon, float x, float y, float z, unsigned now) {
    BigoCounsel *g = &r->story.counsel; if (!r->story.on || !g->open || g->stage != BIGO_GUNN_WANTS) return;
    int was = g->rite; g->rite = shell_rite(was, weapon); g->broken++;
    const char *note = shell_note(was, g->rite); if (note[0]) bigo_run_toast(r, now, note);
    if (g->rite < 2) return;
    g->rite = 0; g->shell_ms = now ? now : 1u; to(g, BIGO_GUNN_SHELL, now);
    bigo_run_fx(r, BIGO_FX_PICKUP, x, y, z, x, y + 34.0f, z, 3.0f, now, 1100u);
}
/* E at the door */
int bigo_counsel_knock(BigoRun *r, unsigned now) {
    BigoCounsel *g = &r->story.counsel;
    if (g->stage == BIGO_GUNN_SHELL) { bigo_job_says(r, 5, now); to(g, BIGO_GUNN_NO, now); return 1; }
    if (g->stage == BIGO_GUNN_NO) { if (!r->story.job.say_n) bigo_job_says(r, 6, now); return 1; }
    return 0;
}
/* you have slept, in your own bed */
void bigo_counsel_slept(BigoRun *r, ServerState *s, unsigned now) {
    BigoStory *t = &r->story; BigoCounsel *g = &t->counsel; if (!g->open || g->stage != BIGO_GUNN_NO) return;
    g->had = bigo_story_owns(r, WPN_MISSILE); g->paid_ms = now ? now : 1u; g->shell_ms = 0;
    t->owns |= 1u << WPN_MISSILE; r->launcher = 1; s->players[0].ammo[WPN_MISSILE] = WPN_STATS[WPN_MISSILE].ammo_max;
    int money = g->had ? story_good_price(BIGO_GOOD_GUN + WPN_MISSILE) : 0; bigo_story_earn(r, money, now);
    BigoJob *b = &t->job; b->end = BIGO_JOB_SLEPT; b->end_job = b->next; b->end_pay = money; b->end_ms = now ? now : 1u; b->next++; b->day = t->day + 1;
    b->state = -1; b->say_n = 0; g->open = 0; g->shown = 0; to(g, BIGO_GUNN_WAITS, now);
}
/* you woke up at home, and did not mean to. What you have you still have */
void bigo_counsel_woke(BigoRun *r, unsigned now) { BigoCounsel *g = &r->story.counsel; if (g->open && g->stage < BIGO_GUNN_WANTS && g->stage > BIGO_GUNN_WAITS) went_back(r, g, NULL, now); g->shown = 0; }
int bigo_counsel_away(const BigoRun *r) { const BigoCounsel *g = &r->story.counsel; return r->story.on && g->shown; }
int bigo_counsel_stays(const BigoRun *r) { const BigoCounsel *g = &r->story.counsel; return r->story.on && g->open && g->stage == BIGO_GUNN_WAITS && r->office.on && r->office.bx == g->bx && r->office.bz == g->bz; }
int bigo_counsel_rides(const BigoRun *r) { const BigoCounsel *g = &r->story.counsel; return r->story.on && g->open && (g->stage == BIGO_GUNN_BOARDS || g->stage == BIGO_GUNN_RIDES); }
int bigo_counsel_crowd(const BigoRun *r) { const BigoCounsel *g = &r->story.counsel; int all = bigo_run_horde_max(); return r->story.on && g->open && g->stage == BIGO_GUNN_WANTS && shell_crowd() < all ? shell_crowd() : all; }
int bigo_counsel_cargo(const BigoRun *r) { const BigoCounsel *g = &r->story.counsel; return r->story.on && g->open && (g->stage == BIGO_GUNN_SHELL || g->stage == BIGO_GUNN_NO); }
/* where it goes on; 0: nobody says */
int bigo_counsel_where(const BigoRun *r, float *x, float *y, float *z) {
    const BigoCounsel *g = &r->story.counsel; const float *p = NULL; if (!r->story.on || !g->open || g->placed < 1) return 0;
    switch (g->stage) {
    case BIGO_GUNN_WAITS: {
        const BigoFolk *f = &r->office.folk[BIGO_COUNSEL];
        if (bigo_counsel_stays(r) && f->state != FOLK_GONE && f->state != FOLK_DOWN) { *x = f->wx; *y = f->wy; *z = f->wz; return 1; }
        p = g->door; break; }
    case BIGO_GUNN_OUT: case BIGO_GUNN_KERB: case BIGO_GUNN_BOARDS: p = g->ring; break;
    case BIGO_GUNN_RIDES: p = g->drop; break;
    case BIGO_GUNN_IN: case BIGO_GUNN_EATS: p = g->seat; break;
    default: return 0;
    }
    *x = p[0]; *y = p[1]; *z = p[2];
    return 1;
}

/* ---- every frame ----------------------------------------------------------------------------------------------------------------------------------- */
/* today it is his turn */
void bigo_counsel_tick(BigoRun *r, ServerState *s, const BigoCity *c, unsigned now) {
    BigoStory *t = &r->story; BigoJob *b = &t->job; BigoCounsel *g = &t->counsel; const PlayerState *h = &s->players[0]; BigoFolk *f = &g->him;
    float dt = g->last_ms ? (float)(now - g->last_ms) * 0.001f : 0.0f; if (dt > 0.1f || dt < 0.0f) dt = 0.1f; g->last_ms = now;
    if (!g->placed) place(g, c);
    if (g->placed < 0) { b->next = BIGO_COUNSEL_JOB + 1; g->open = 0; return; }      /* (another city, in a test: he is not in it) */
    g->open = 1;
    int alive = h->state != STATE_DEAD && h->health > 0, afoot = alive && !h->in_vehicle, car = bigo_cars_driven(s); float lost = (float)gunn_num(3);
    if (car >= 0 && (!r->cars.mine[car] || s->buggies[car].health <= 0 || s->buggies[car].boat)) car = -1;
    b->state = g->stage;
    switch (g->stage) {
    case BIGO_GUNN_WAITS: {
        const BigoFolk *q = &r->office.folk[BIGO_COUNSEL]; float near_ = (float)job_talk_u();
        if (!bigo_counsel_stays(r) || q->state == FOLK_GONE || q->state == FOLK_DOWN || !afoot || len(h->x - q->wx, h->z - q->wz) > near_ || fabsf(h->y - q->wy) > 8.0f) break;
        bigo_job_says(r, 0, now); b->end = 0; comes_out(r, g, now);      /* (with one hand: he does not stop shooting for it) */
        break; }
    case BIGO_GUNN_OUT:
        if (walks(g, c, dt)) to(g, BIGO_GUNN_KERB, now);
        if (far_from(h, g->pick) > lost) went_back(r, g, NULL, now);
        break;
    case BIGO_GUNN_KERB: {
        float ring = (float)taxi_ring_cu() * 0.01f; f->state = FOLK_HIDES;      /* (he only stands there) */
        if (!f->foe) turn_to(f, atan2f(g->ring[0] - f->wx, g->ring[2] - f->wz) * DEG, dt);
        if (far_from(h, g->pick) > lost) { went_back(r, g, NULL, now); break; }
        if (car < 0 || r->taxi.riding || bigo_cars_kmh(&s->buggies[car]) >= taxi_stop_kmh() || len(s->buggies[car].x - g->ring[0], s->buggies[car].z - g->ring[2]) > ring || fabsf(s->buggies[car].y - g->ring[1]) > 6.0f) break;
        g->car = car; to(g, BIGO_GUNN_BOARDS, now);
        break; }
    case BIGO_GUNN_BOARDS: {
        const BuggyState *q = &s->buggies[g->car]; float u = (float)(now - g->stage_ms) / (float)gunn_num(4); if (u > 1.0f) u = 1.0f;
        if (!q->active || q->health <= 0 || len(q->x - g->ring[0], q->z - g->ring[2]) > (float)taxi_ring_cu() * 0.02f) { f->wx = g->pick[0]; f->wz = g->pick[2]; f->wy = g->pick[1]; to(g, BIGO_GUNN_KERB, now); break; }      /* you drove off without him */
        f->wx = g->pick[0] + (q->x - g->pick[0]) * u; f->wz = g->pick[2] + (q->z - g->pick[2]) * u; f->wy = g->pick[1] + sinf(u * 3.14159f) * 3.0f;
        if (u < 1.0f) break;
        g->half = 0; to(g, BIGO_GUNN_RIDES, now); bigo_job_says(r, 1, now);
        break; }
    case BIGO_GUNN_RIDES: {
        const BuggyState *q = &s->buggies[g->car]; float all = len(g->drop[0] - g->ring[0], g->drop[2] - g->ring[2]), left = len(q->x - g->drop[0], q->z - g->drop[2]);
        if (!q->active || q->health <= 0 || !r->cars.mine[g->car] || len(h->x - q->x, h->z - q->z) > lost) { went_back(r, g, "HE WALKED BACK. HE WILL BILL YOU FOR IT", now); break; }
        f->wx = q->x; f->wy = q->y; f->wz = q->z;
        if (!g->half && !b->say_n && left < all * (1.0f - (float)gunn_num(2) * 0.01f)) { g->half = 1; bigo_job_says(r, 2, now); }
        if (left > (float)taxi_drop_cu() * 0.01f || fabsf(q->y - g->drop[1]) > 8.0f || bigo_cars_kmh(q) >= taxi_drop_kmh()) break;
        /* out on the side of the shop, over the pavement, in at the door, down the middle, and to his stool */
        const BigoFrame *a = &g->shop.at; float x, z, u, v, ex, ez; stool(&g->shop, &u, &v);
        /* along the kerb to before the door, and then in: from a car that stopped short he walked at a slant, through the bench */
        bigo_frame_at(a, g->shop.u, g->shop.v - 1.0f, &ex, &ez); bigo_frame_at(a, g->shop.u, g->shop.v - 11.0f, &x, &z);
        { float dx = x - q->x, dz = z - q->z, d = len(dx, dz), o = d < 4.6f ? d : 4.6f; d += 0.01f; f->wx = q->x + dx / d * o; f->wz = q->z + dz / d * o; }
        g->n = g->w = 0; leg(g, x, z);
        leg(g, ex, ez); bigo_frame_at(a, g->shop.u, v - 3.4f, &x, &z); leg(g, x, z); bigo_frame_at(a, u, v - 3.4f, &x, &z); leg(g, x, z); leg(g, g->seat[0], g->seat[2]);
        to(g, BIGO_GUNN_IN, now); bigo_job_says(r, 3, now);
        break; }
    case BIGO_GUNN_IN:
        if (walks(g, c, dt)) to(g, BIGO_GUNN_EATS, now);
        if (far_from(h, g->seat) > lost) went_back(r, g, NULL, now);
        break;
    case BIGO_GUNN_EATS:
        f->state = FOLK_DOES; if (far_from(h, g->seat) > lost) { went_back(r, g, NULL, now); break; }
        if (!afoot || !in_shop(g, h->x, h->z) || far_from(h, g->seat) > (float)gunn_num(1) || b->say_n) break;
        bigo_job_says(r, 4, now); to(g, BIGO_GUNN_WANTS, now); g->rite = 0; g->broken = 0;
        s->players[0].health = r->max_hp; r->hero_hp_last = r->max_hp;      /* he has ordered for you */
        break;
    case BIGO_GUNN_WANTS:
        /* THE DUCK has been, and you have nothing to show for it: he can be had again */
        if (r->duck.state == BIGO_DUCK_GONE && now - r->duck.state_ms > 20000u && (!r->duck.blade || len(h->x - r->duck.chair_x, h->z - r->duck.chair_z) > 300.0f)) bigo_duck_again(r, s, now + (unsigned)shell_again_ms());
        break;
    default: break;
    }
    if (g->shown && g->stage >= BIGO_GUNN_EATS) {      /* he sits, until you have left him to it */
        f->state = FOLK_DOES; f->wx = g->seat[0]; f->wy = g->seat[1]; f->wz = g->seat[2]; if (!f->foe) turn_to(f, bigo_frame_out(&g->shop.at) + 180.0f, dt);
        float d = far_from(h, g->seat), a = h->yaw / DEG; if (g->stage > BIGO_GUNN_EATS && !b->say_n && (d > 260.0f || (d > 60.0f && (-sinf(a)) * (g->seat[0] - h->x) + (-cosf(a)) * (g->seat[2] - h->z) < 0.0f))) g->shown = 0;
    }
    if (g->shown) shoots(r, s, g, now, dt);
}
