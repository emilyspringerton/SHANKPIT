/* sword.h -- the katana, fought with. See stdlib/shankpit/sword_rules.prn for what it is meant to be; every number is there.
 *
 *   hold fire      wound up on the side you moved as you pressed (left, right, up = overhead, down = a thrust). Let go: cut
 *                  the SWING TIMER: click, or let go, as the bar reaches its line -- the beat of the music -- and it is quicker,
 *                  worth more, and dead on it comes back the other way for nothing
 *   right mouse    guard, on the side you move; while wound up it takes the cut back
 *   E              the dash, as it was
 *
 * Header-only on purpose, like groove_host.h: physics.h's hooks and damage are `static`, one copy a translation unit, so this is
 * compiled where update_weapons is (the lobby, the server, the bot). sword_host_install() once; g_sword's hooks let a host say
 * who may be cut, how much more it hurts, how a body is hurt, and what being cut does to it.
 * It runs on the view the shot runs on: a server works a player's side out from the yaw and pitch he already sends. */
#ifndef SHANKPIT_SWORD_H
#define SHANKPIT_SWORD_H
#include "sword_pose.h"
#include <string.h>

enum { SWORD_EV_SWING = 1, SWORD_EV_FLESH, SWORD_EV_GUARDED, SWORD_EV_PARRY, SWORD_EV_WALL, SWORD_EV_BROKEN, SWORD_EV_KEPT /* a bite */, SWORD_EV_WIND };
/* what a combo cares about; 0..5 are sword-combo-style's numbers */
enum { SWORD_NOTE_CUT = 0, SWORD_NOTE_MORE, SWORD_NOTE_FELL, SWORD_NOTE_PARRY, SWORD_NOTE_GUARDED, SWORD_NOTE_HEAD, SWORD_NOTE_BEGIN, SWORD_NOTE_HURT };
typedef struct { int kind, by, on, damage; float x, y, z, dx, dy, dz; unsigned ms; } SwordEvent;
#define SWORD_EVENTS 32
static struct {
    int (*can)(const PlayerState *by, const PlayerState *on);                       /* NULL: anybody who is not on your side */
    int (*pct)(const PlayerState *by);                                             /* NULL: 100 */
    int (*wind_pct)(const PlayerState *by);                                        /* NULL: 100. A chain's next cut is up sooner */
    /* the beat: 1 and how long one lasts and how far into which one we are, both ms; NULL or 0: no swing timer */
    int (*beat)(const PlayerState *by, unsigned now_ms, int *beat_ms, int *at_ms);
    void (*note)(PlayerState *who, int what, unsigned now_ms);                     /* SWORD_NOTE_*: for whoever keeps the combo */
    /* does the damage itself and returns 1, or 0 for the usual way */
    int (*hurt)(PlayerState *by, PlayerState *on, int damage, float dx, float dz, unsigned now_ms);
    void (*cut)(PlayerState *by, PlayerState *on, int damage, int stagger_ms, unsigned now_ms);   /* after it: still up or not */
    SwordEvent ev[SWORD_EVENTS]; unsigned ev_n;                                    /* what happened, for eyes and ears */
} g_sword __attribute__((unused));

static inline void sword_event(int kind, const PlayerState *by, const PlayerState *on, int damage, const float at[3], const float d[3], unsigned now_ms) {
    SwordEvent *e = &g_sword.ev[g_sword.ev_n++ % SWORD_EVENTS];
    e->kind = kind; e->by = by ? by->id : -1; e->on = on ? on->id : -1; e->damage = damage; e->ms = now_ms;
    e->x = at[0]; e->y = at[1]; e->z = at[2]; e->dx = d ? d[0] : 0; e->dy = d ? d[1] : 0; e->dz = d ? d[2] : 0;
}
static inline void sword_note(PlayerState *who, int what, unsigned now_ms) { if (g_sword.note) g_sword.note(who, what, now_ms); }
static inline float sword_turn(float a) { a = fmodf(a, 360.0f); return a > 180.0f ? a - 360.0f : a < -180.0f ? a + 360.0f : a; }
static inline float sword_facing(const PlayerState *p) { return p->sword.npc ? p->yaw + 180.0f : p->yaw; }
/* an AI is drawn, and swings, from its own shoulders; you swing from under your eyes */
static inline float sword_shoulder(const PlayerState *p) { return p->sword.npc ? HU(4.3f) * (p->body_scale > 0 ? p->body_scale : 1.0f) : (p->crouching ? 1.95f : EYE_HEIGHT - 0.55f); }

static inline void sword_axes(float yaw_deg, float pitch_deg, float r[3], float u[3], float f[3]) {
    float a = yaw_deg * 0.0174533f, b = pitch_deg * 0.0174533f, sa = sinf(a), ca = cosf(a), sb = sinf(b), cb = cosf(b);
    r[0] = ca; r[1] = 0; r[2] = -sa;
    u[0] = sa * sb; u[1] = cb; u[2] = ca * sb;
    f[0] = -sa * cb; f[1] = sb; f[2] = -ca * cb;
}
/* where the blade is: its line runs from o along d */
static inline void sword_blade(const SwordPose *q, const float at[3], float yaw_deg, float pitch_deg, float o[3], float d[3]) {
    float r[3], u[3], f[3], v[3];
    sword_axes(yaw_deg, pitch_deg, r, u, f); sword_blade_dir(q, v);
    for (int i = 0; i < 3; i++) { d[i] = r[i] * v[0] + u[i] * v[1] + f[i] * v[2]; o[i] = at[i] + f[i] * q->in; }
}
/* the swing timer: how long one swing of it is, how far into it we are (0 = the line), both ms; 0: there is none */
static inline int sword_timer(const PlayerState *p, unsigned now_ms, int *at_ms) {
    int beat = 0, at = 0;
    if (p->sword.npc || !g_sword.beat || !g_sword.beat(p, now_ms, &beat, &at) || beat < 100) return 0;
    int period = beat * sword_timer_beats(beat);
    at %= period; *at_ms = at < 0 ? at + period : at;
    return period;
}
static inline int sword_on_time(const PlayerState *p, unsigned now_ms) {
    int at = 0, period = sword_timer(p, now_ms, &at);
    return period ? sword_timer_grade(at * 2 > period ? at - period : at) : 0;
}
static unsigned g_sword_now __attribute__((unused));        /* this tick's clock, for what only needs it now and then */
static inline void sword_go(PlayerState *p, int phase, int ms) {
    SwordState *w = &p->sword; SwordPose q;
    sword_pose(w, 0, &q);
    w->from[0] = q.yaw; w->from[1] = q.pitch; w->from[2] = q.in;
    w->phase = (unsigned char)phase; w->t = 0;
    if (phase == SWORD_WIND || phase == SWORD_CUT || phase == SWORD_RECOVER) { int at, period = sword_timer(p, g_sword_now, &at); if (period) ms = ms * sword_timer_scale_pct(period) / 100; }
    int n = (ms + SWORD_TICK_MS / 2) / SWORD_TICK_MS;
    if ((phase == SWORD_WIND || phase == SWORD_CUT || phase == SWORD_RECOVER) && g_phys_stats_rof_hook) n = g_phys_stats_rof_hook(p, n);   /* a fast job is a fast hand */
    w->len = (short)(ms <= 0 ? 0 : n < 2 ? 2 : n);
}
static inline void sword_rest(PlayerState *p) { sword_go(p, SWORD_REST, 160); }
static inline void sword_reel(PlayerState *p, int ms) { sword_go(p, SWORD_REEL, ms); p->sword.queued = 0; }
static inline void sword_tire(PlayerState *p, int by, unsigned now_ms) {
    SwordState *w = &p->sword;
    w->tired += by * 100; w->rest_ticks = 0;
    if (w->tired < 100000) return;
    w->tired = 60000;
    { float at[3] = { p->x, p->y + sword_shoulder(p), p->z }; sword_event(SWORD_EV_BROKEN, NULL, p, 0, at, NULL, now_ms); }
    sword_note(p, SWORD_NOTE_HURT, now_ms);
    sword_reel(p, sword_broken_ms());
}
/* is (x, z) on the side of them the guard faces? */
static inline int sword_before(const PlayerState *p, float x, float z) {
    float a = sword_facing(p) * 0.0174533f, dx = x - p->x, dz = z - p->z, l = sqrtf(dx * dx + dz * dz);
    return l < 0.01f || (-sinf(a) * dx - cosf(a) * dz) / l >= cosf((float)sword_guard_arc() * 0.0174533f);
}
/* teeth or claws at (x, z) come for p: 1 = the guard kept them off */
static inline int sword_keeps_off(PlayerState *p, float x, float z, int damage, unsigned now_ms) {
    if (p->current_weapon != WPN_KATANA || p->sword.phase != SWORD_GUARD || !sword_before(p, x, z)) return 0;
    float at[3] = { p->x * 0.6f + x * 0.4f, p->y + sword_shoulder(p), p->z * 0.6f + z * 0.4f };
    sword_event(SWORD_EV_KEPT, NULL, p, damage, at, NULL, now_ms);
    sword_tire(p, sword_tire_bite(damage), now_ms);
    return 1;
}

/* the nearest two points come: of the blade o + d * [r0, r1] and a body standing at (x, z) from y0 to y1; how far apart, and where on the blade */
static inline float sword_near(const float o[3], const float d[3], float r0, float r1, float x, float z, float y0, float y1, float *at_r) {
    float h = d[0] * d[0] + d[2] * d[2], r = h > 1e-5f ? ((x - o[0]) * d[0] + (z - o[2]) * d[2]) / h : r0, best = 1e9f;
    for (int k = 0; k < 3; k++) {          /* nearest across; then as near as the head or the feet let it be */
        float q = k == 0 ? r : fabsf(d[1]) > 1e-4f ? ((k == 1 ? y1 : y0) - o[1]) / d[1] : r;
        q = q < r0 ? r0 : q > r1 ? r1 : q;
        float py = o[1] + d[1] * q, cy = py < y0 ? y0 : py > y1 ? y1 : py;
        float dx = o[0] + d[0] * q - x, dz = o[2] + d[2] * q - z, dy = py - cy, e = dx * dx + dy * dy + dz * dz;
        if (e < best) { best = e; *at_r = q; }
    }
    return sqrtf(best);
}

/* the blade meets `t` at c, moving along m at `speed`. 1: it goes no further */
static inline int sword_lands(PlayerState *p, PlayerState *t, const float c[3], const float m[3], float speed, int zone, unsigned now_ms, unsigned respawn_ms) {
    SwordState *w = &p->sword;
    int pct = (g_sword.pct ? g_sword.pct(p) : 100) * (w->pct ? w->pct : 100) / 100;
    int spd = sword_speed_pct((int)speed, sword_ref_speed(w->side));
    int dmg = sword_base(w->side) * spd / 100 * sword_zone_pct(zone) / 100 * pct / 100 * w->power / 1000 * legend_damage_pct(w->legend) / 100;
    float il = sqrtf((t->x - p->x) * (t->x - p->x) + (t->z - p->z) * (t->z - p->z)), away_x = il > 0.01f ? (t->x - p->x) / il : 0, away_z = il > 0.01f ? (t->z - p->z) / il : 1;
    int stops = 0;
    if (t->current_weapon == WPN_KATANA && t->sword.phase == SWORD_GUARD && sword_before(t, p->x, p->z)) {
        int how = t->sword.side == SWORD_MIDDLE ? 1 : t->sword.side == sword_guard_side(w->side) ? 0 : 2;
        if (how < 2) {
            int in_time = how == 0 && t->sword.t * SWORD_TICK_MS <= sword_parry_ms();
            sword_event(in_time ? SWORD_EV_PARRY : SWORD_EV_GUARDED, p, t, dmg, c, m, now_ms);
            t->sword.riposte = sword_riposte_ms() / SWORD_TICK_MS;
            sword_note(t, in_time ? SWORD_NOTE_PARRY : SWORD_NOTE_GUARDED, now_ms);
            if (!in_time) sword_tire(t, sword_tire_hit(dmg, how), now_ms);
            w->how = 3; w->stopped = 1;
            if (in_time) sword_reel(p, sword_parry_stun_ms()); else sword_go(p, SWORD_RECOVER, sword_recover_ms(3));
            stops = 1;
            dmg = dmg * sword_guard_takes_pct(how) / 100;
            if (dmg <= 0) return 1;
        }
    }
    if (dmg < 1) dmg = 1;
    sword_event(SWORD_EV_FLESH, p, t, dmg, c, m, now_ms);
    sword_note(p, w->bodies++ ? SWORD_NOTE_MORE : SWORD_NOTE_CUT, now_ms);
    if (zone == 2) sword_note(p, SWORD_NOTE_HEAD, now_ms);
    sword_note(t, SWORD_NOTE_HURT, now_ms);
    w->fed = 1;
    if (legend_steal_pct(w->legend) && p->health > 0) {        /* MASAMUNE: some of it comes back to you */
        int most = p->health_max > 0 ? p->health_max : 100, back = dmg * legend_steal_pct(w->legend) / 100;
        if (p->health < most) p->health = p->health + back > most ? most : p->health + back;
    }
    int hp = t->health;
    if (!g_sword.hurt || !g_sword.hurt(p, t, dmg, away_x, away_z, now_ms)) {
        katana_apply_damage(p, t, dmg, zone == 2 ? 20 : 12, now_ms, respawn_ms);
        combat_text_note_damage(p, dmg, now_ms);
        float push = (float)sword_shove_pct(dmg) * 0.01f;
        t->vx += (away_x + m[0]) * 0.5f * push; t->vz += (away_z + m[2]) * 0.5f * push;
    }
    int fell = t->state == STATE_DEAD || t->health <= 0;
    if (fell) sword_note(p, SWORD_NOTE_FELL, now_ms);
    if (!fell && t->current_weapon == WPN_KATANA && (t->sword.phase == SWORD_WIND || t->sword.phase == SWORD_READY) && t->health < hp) sword_reel(t, sword_stagger_ms(dmg));   /* first cut wins */
    if (g_sword.cut) g_sword.cut(p, t, dmg, sword_stagger_ms(dmg), now_ms);
    if (stops) return 1;
    w->power = sword_power_after(w->power, fell);
    if (w->power < sword_power_min()) { w->how = 1; return 1; }
    return 0;
}

/* one tick of a cut: the blade's way from where all of it was to where it is now, in steps short enough to miss nobody */
static inline void sword_sweep(PlayerState *p, PlayerState *all, unsigned now_ms, unsigned respawn_ms) {
    SwordState *w = &p->sword;
    enum { STEPS = 5 };
    float at0[3] = { w->ox, w->oy, w->oz }, at1[3] = { p->x, p->y + sword_shoulder(p), p->z }, yaw1 = sword_facing(p), pitch1 = p->pitch, f1 = (float)w->t / (float)w->len;
    float dyaw = yaw1 - w->oyaw, r0 = (float)sword_from_dm() * 0.1f, r1 = (float)sword_tip_dm() * 0.1f, body = (float)sword_body_dm() * 0.1f;
    float r2 = r1 * (float)legend_reach_pct(w->legend, w->grade) * 0.01f;      /* MIKAZUKI on the beat: past the tip, a crescent of light */
    dyaw = sword_turn(dyaw);
    if (fabsf(at1[0] - at0[0]) + fabsf(at1[1] - at0[1]) + fabsf(at1[2] - at0[2]) > 6.0f) for (int i = 0; i < 3; i++) at0[i] = at1[i];   /* put somewhere else, not walked */
    float po[3], pd[3], bvx = (at1[0] - at0[0]) / 0.016f, bvz = (at1[2] - at0[2]) / 0.016f;
    SwordPose q; sword_cut_pose(w->side, w->of, &q); sword_blade(&q, at0, yaw1 - dyaw, w->opitch, po, pd);
    int stop = 0;
    for (int s = 1; s <= STEPS && !stop; s++) {
        float k = (float)s / STEPS, at[3], o[3], d[3];
        for (int i = 0; i < 3; i++) at[i] = at0[i] + (at1[i] - at0[i]) * k;
        sword_cut_pose(w->side, w->of + (f1 - w->of) * k, &q);
        sword_blade(&q, at, yaw1 - dyaw * (1 - k), w->opitch + (pitch1 - w->opitch) * k, o, d);
        for (int j = 0; j < MAX_CLIENTS && !stop; j++) {
            PlayerState *t = &all[j];
            if (t == p || !t->active || t->state == STATE_DEAD || t->scene_id != p->scene_id || (w->hit[j >> 3] >> (j & 7) & 1)) continue;
            if (fabsf(t->x - at[0]) + fabsf(t->z - at[2]) > 60.0f) continue;
            if (phys_is_friendly(p, t) || t->state == STATE_SPECTATOR || (g_sword.can && !g_sword.can(p, t))) continue;
            float r = r1, c[3]; int zone = 1;
            if (t->body_scale < 0.0f) {                       /* a shape of the host's own */
                float at_r = 0; int part = g_phys_body_ray_hook ? g_phys_body_ray_hook(t, o[0], o[1], o[2], d[0], d[1], d[2], &at_r) : 0;
                if (!part || at_r > r2) continue;
                r = at_r; zone = part == 2 ? 2 : 1;
            } else {
                float big = t->body_scale > 0.0f && !t->in_vehicle ? t->body_scale : 1.0f;
                if (t->in_vehicle) continue;                  /* the bodywork takes it */
                if (sword_near(o, d, r0, r2, t->x, t->z, t->y + 0.2f, t->y + 2.85f * big, &r) > body * (0.6f + 0.4f * big)) continue;
                float h = (o[1] + d[1] * r - t->y) / big;
                zone = p->sword.npc ? 1 : h >= 2.75f ? 2 : h < HU(1.5f) ? 0 : 1;
            }
            float v[3], along = 0, toward = 0, l;
            for (int i = 0; i < 3; i++) { c[i] = o[i] + d[i] * r; v[i] = (c[i] - (po[i] + pd[i] * r)) * (float)STEPS / 0.016f; }
            v[0] -= t->vx / 0.016f; v[2] -= t->vz / 0.016f;
            for (int i = 0; i < 3; i++) along += v[i] * d[i];
            float speed;
            if (w->side == SWORD_THRUST) speed = along;
            else {
                for (int i = 0; i < 3; i++) v[i] -= d[i] * along;
                speed = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                l = sqrtf((t->x - at[0]) * (t->x - at[0]) + (t->z - at[2]) * (t->z - at[2]));
                if (l > 0.1f) toward = ((bvx - t->vx / 0.016f) * (t->x - at[0]) + (bvz - t->vz / 0.016f) * (t->z - at[2])) / l;
                speed += toward * (float)sword_closing_pct(w->side) * 0.01f;
            }
            if (speed < (float)sword_ref_speed(w->side) * 0.45f) continue;   /* it has not got going yet: it slides off, and may still bite */
            float hx, hy, hz, nx, ny, nz;
            if (trace_map_boxes(at[0], at[1], at[2], c[0], c[1], c[2], &hx, &hy, &hz, &nx, &ny, &nz) && fabsf(ny) < 0.7f) continue;   /* round a corner */
            w->hit[j >> 3] |= (unsigned char)(1u << (j & 7));
            l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            float m[3] = { l > 0 ? v[0] / l : 0, l > 0 ? v[1] / l : 0, l > 0 ? v[2] / l : 0 };
            stop = sword_lands(p, t, c, m, speed, zone, now_ms, respawn_ms);
        }
        memcpy(po, o, sizeof po); memcpy(pd, d, sizeof pd);
    }
    if (w->phase == SWORD_CUT && stop) { w->stopped = 1; sword_go(p, SWORD_RECOVER, sword_recover_ms(1)); }
    if (w->phase == SWORD_CUT && f1 > 0.28f) {                 /* a wall: against your hands it stops the blade, at the tip it strikes sparks */
        float e = r1 * (float)sword_wall_pct(0) * 0.01f, hx, hy, hz, nx, ny, nz;
        if (trace_map_boxes(at1[0], at1[1], at1[2], po[0] + pd[0] * e, po[1] + pd[1] * e, po[2] + pd[2] * e, &hx, &hy, &hz, &nx, &ny, &nz) && fabsf(ny) < 0.5f) {
            float c[3] = { hx, hy, hz }, m[3] = { nx, ny, nz };
            float in = sqrtf((hx - at1[0]) * (hx - at1[0]) + (hy - at1[1]) * (hy - at1[1]) + (hz - at1[2]) * (hz - at1[2]));
            int stops = in < r1 * (float)sword_wall_pct(1) * 0.01f;
            if (stops || !w->scraped) sword_event(SWORD_EV_WALL, p, NULL, stops, c, m, now_ms);
            w->scraped = 1;
            if (stops) { w->how = 2; w->stopped = 1; sword_go(p, SWORD_RECOVER, sword_recover_ms(2)); }
        }
    }
    w->of = f1;
}
static inline void sword_mark(PlayerState *p) {
    SwordState *w = &p->sword;
    w->ox = p->x; w->oy = p->y + sword_shoulder(p); w->oz = p->z; w->oyaw = sword_facing(p); w->opitch = p->pitch;
}
static inline void sword_wind(PlayerState *p, int side) {
    SwordState *w = &p->sword;
    int ms = sword_wind_ms(side) * (w->slow ? w->slow : 100) / 100 * (g_sword.wind_pct ? g_sword.wind_pct(p) : 100) / 100 * legend_wind_pct(w->legend) / 100;
    w->grade = w->tap; w->tap = 0; w->extra = w->fed = 0;
    if (w->grade && ms > sword_timer_snap_ms()) ms = sword_timer_snap_ms();   /* clicked on the line */
    if (w->riposte > 0) { ms = ms * sword_riposte_pct() / 100; w->riposte = 0; }
    sword_go(p, SWORD_WIND, ms);
    w->side = (unsigned char)side; w->press = 0; w->queued = 0; w->stopped = 0;
    if (w->npc) { float at[3] = { p->x, p->y + sword_shoulder(p), p->z }; sword_event(SWORD_EV_WIND, p, NULL, 0, at, NULL, 0); }
}
static inline int sword_choose(PlayerState *p, int guarding) {
    SwordState *w = &p->sword;
    if (w->want) return w->want - 1;
    float s = p->in_strafe;
    return sword_pick((int)w->mx, (int)w->my, sword_pick_min(guarding), s > 0.3f ? 1 : s < -0.3f ? -1 : 0, w->last, guarding);
}

static inline void sword_begin(PlayerState *p, int side, int ms, int power, unsigned now_ms) {
    SwordState *w = &p->sword;
    sword_go(p, SWORD_CUT, ms);
    w->side = w->last = (unsigned char)side; w->power = power; w->how = 0; w->stopped = 0; w->cuts++; w->of = 0; w->bodies = 0; w->scraped = 0;
    memset(w->hit, 0, sizeof w->hit);
    sword_note(p, SWORD_NOTE_BEGIN, now_ms);
    p->is_shooting = 5; p->recoil_anim = 0.35f; p->attack_cooldown = w->len + 2;
    { float at[3] = { p->x, p->y + sword_shoulder(p), p->z }; sword_event(SWORD_EV_SWING, p, NULL, w->grade, at, NULL, now_ms); }
}

/* every tick for everybody. 1 = the katana's tick is done */
static int sword_step(PlayerState *p, PlayerState *all, int weapon, int shoot, int dash_press, int guard, unsigned now_ms, unsigned respawn_ms) {
    SwordState *w = &p->sword;
    g_sword_now = now_ms;
    if (weapon != WPN_KATANA || p->state == STATE_DEAD || p->in_vehicle) {
        if (w->live || w->phase) { int legend = w->legend, npc = w->npc, pct = w->pct, slow = w->slow, tired = w->tired, cuts = w->cuts; memset(w, 0, sizeof *w); w->legend = (unsigned char)legend; w->npc = (unsigned char)npc; w->pct = (short)pct; w->slow = (short)slow; w->tired = tired; w->cuts = cuts; }
        if (w->tired > 0) w->tired -= sword_rest_rate() * 100 * SWORD_TICK_MS / 1000;
        if (w->tired < 0) w->tired = 0;
        return 0;
    }
    if (!w->live) { w->live = 1; w->yaw0 = p->yaw; w->pitch0 = p->pitch; w->was_shoot = shoot != 0; sword_rest(p); w->from[0] = 0.5f; w->from[1] = -0.6f; }   /* drawn */
    /* how the view moves. + yaw is to the left */
    float dy = p->yaw - w->yaw0, dp = p->pitch - w->pitch0, keep = (float)sword_keep_pct() * 0.01f;
    dy = sword_turn(dy);
    w->yaw0 = p->yaw; w->pitch0 = p->pitch;
    if (fabsf(dy) > 60 || fabsf(dp) > 60) dy = dp = 0;         /* turned round by something else */
    w->mx = w->mx * keep - dy * 100.0f; w->my = w->my * keep + dp * 100.0f;

    int pressed = shoot && !w->was_shoot, let_go = !shoot && w->was_shoot;
    if (pressed) w->tap = (unsigned char)sword_on_time(p, now_ms);
    w->was_shoot = shoot != 0;
    if (pressed || (shoot && p->is_bot && !w->npc)) w->queued = 18;   /* a press is kept for a moment, or as long as it is held: the next cut follows the last */
    else if (w->queued > 0 && !shoot) w->queued--;
    if (let_go && (w->phase == SWORD_WIND || w->phase == SWORD_READY)) { int g = sword_on_time(p, now_ms); if (g > w->grade) w->grade = (unsigned char)g; if (g && w->phase == SWORD_WIND && w->len > w->t + sword_timer_snap_ms() / SWORD_TICK_MS) w->len = (short)(w->t + sword_timer_snap_ms() / SWORD_TICK_MS); }   /* or held, and let go on it */
    if (!shoot && (w->phase == SWORD_WIND || w->phase == SWORD_READY)) w->stopped = 1;   /* let go: it comes as soon as it is up */
    if (w->riposte > 0) w->riposte--;
    if (w->press < 30000) w->press++;
    if (w->t < 30000) w->t++;
    if (w->phase == SWORD_GUARD) w->tired += sword_tire_hold() * 100 * SWORD_TICK_MS / 1000;
    else if (w->rest_ticks * SWORD_TICK_MS >= sword_rest_after_ms()) { w->tired -= sword_rest_rate() * 100 * SWORD_TICK_MS / 1000; if (w->tired < 0) w->tired = 0; }
    if (w->rest_ticks < 30000) w->rest_ticks++;
    p->katana_slash_timer = 0;

    if (dash_press && w->phase != SWORD_REEL) { if (katana_try_start_dash(p)) { w->phase = SWORD_REST; w->len = 0; } }
    if (p->dash_timer > 0) return 1;

    int side;
    switch (w->phase) {
    case SWORD_WIND:
        if (guard) { w->how = 0; sword_go(p, SWORD_RECOVER, sword_feint_ms()); break; }
        if (!w->want && w->press * SWORD_TICK_MS <= sword_pick_ms()) {   /* pressed first, moved after */
            float ax = fabsf(w->mx), ay = fabsf(w->my);
            side = (ax > ay ? ax : ay) >= (float)sword_pick_min(1) ? sword_choose(p, 0) : -1;
            if (side >= 0 && side != w->side) { int press = w->press, len = w->len; w->tap = w->grade; sword_wind(p, side); w->press = (short)press; if (w->len > len - press / 2) w->len = (short)(len - press / 2); if (w->len < 4) w->len = 4; }
        }
        if (w->t < w->len) break;
        w->phase = SWORD_READY; w->t = 0; w->len = 0;
        /* fall through */
    case SWORD_READY:
        if (guard) { w->how = 0; sword_go(p, SWORD_RECOVER, sword_feint_ms()); break; }
        if (!w->stopped && !(p->is_bot && !w->npc)) {        /* a bot leans on the trigger: it does not get to hold one */
            if (w->t * SWORD_TICK_MS < sword_hold_ms()) break;
            w->queued = 1;
        }
        w->extra = (unsigned char)sword_extra(w->grade >= legend_extra_grade(w->legend) ? 2 : w->grade);
        sword_begin(p, w->side, sword_cut_ms(w->side), 1000, now_ms);
        sword_mark(p);
        break;
    case SWORD_CUT:
        if (w->t == w->len / 2 && !w->npc && g_phys_map_hitscan_hook) {   /* as the knife: it opens what stands in the world (chests, trees) */
            float r[3], u[3], f[3]; sword_axes(p->yaw, p->pitch, r, u, f);
            g_phys_map_hitscan_hook(p->scene_id, p->x, p->y + EYE_HEIGHT, p->z, f[0], f[1], f[2], WPN_KATANA);
        }
        sword_sweep(p, all, now_ms, respawn_ms);
        sword_mark(p);
        if (w->phase == SWORD_CUT && w->t >= w->len) {
            sword_go(p, SWORD_RECOVER, sword_recover_ms(0));
            if (legend_thirst(w->legend) && !w->fed && !w->extra && p->health > legend_thirst_floor()) {   /* MURAMASA: then yours */
                p->health -= legend_thirst(w->legend);
                if (p->health < legend_thirst_floor()) p->health = legend_thirst_floor();
            }
        }
        if (w->phase == SWORD_RECOVER && w->extra && w->how < 2) {   /* dead on the line: back the other way, for nothing */
            w->extra = 0;
            sword_begin(p, sword_extra_side(w->side), sword_extra_ms(), sword_extra_power(), now_ms);
            sword_mark(p);
        }
        break;
    case SWORD_GUARD:
        if (!guard && w->t >= 5) { sword_rest(p); break; }
        side = sword_choose(p, 1);
        if (side >= 0 && side != w->side) { sword_go(p, SWORD_GUARD, 0); w->side = (unsigned char)side; }
        if (w->tired >= 100000) sword_tire(p, 0, now_ms);
        break;
    case SWORD_REEL:
    case SWORD_RECOVER:
        if (w->t < w->len) break;
        w->phase = SWORD_REST; w->t = w->len = 0; w->from[0] = 0.20f; w->from[1] = 0.80f; w->from[2] = 0;
        /* fall through */
    default:
        if (guard) { side = sword_choose(p, 1); sword_go(p, SWORD_GUARD, 0); w->side = (unsigned char)(side < 0 ? SWORD_MIDDLE : side); w->queued = 0; break; }
        if (w->queued) { side = sword_choose(p, 0); sword_wind(p, side < 0 ? SWORD_RIGHT : side); }
        break;
    }
    return 1;
}
static int sword_tick(PlayerState *p, PlayerState *all, int weapon, int shoot, int dash_press, int guard, unsigned now_ms, unsigned respawn_ms) {
    int took = sword_step(p, all, weapon, shoot, dash_press, guard, now_ms, respawn_ms);
    p->sword.seen = took ? sword_pack(&p->sword) : 0;
    return took;
}
/* while a client plays its own commands over again to find where it stands: the feet move, the sword does not */
static inline int sword_replayed(PlayerState *p, PlayerState *all, int weapon, int shoot, int dash_press, int guard, unsigned now_ms, unsigned respawn_ms) {
    (void)all; (void)shoot; (void)guard; (void)now_ms; (void)respawn_ms;
    if (weapon != WPN_KATANA) return 0;
    if (dash_press) katana_try_start_dash(p);
    return 1;
}
static inline void sword_host_install(void) { g_phys_sword_hook = sword_tick; }

/* the cut most likely to land on p soon, for a warning on the HUD: the side p should guard, or -1. *left: 0..1 of its wind-up still to come */
static inline int sword_incoming(const PlayerState *all, const PlayerState *p, float *left, int *who) {
    float best = 9.5f; int side = -1;
    for (int j = 0; j < MAX_CLIENTS; j++) {
        const PlayerState *t = &all[j];
        if (t == p || j == p->id || !t->active || t->state == STATE_DEAD || t->current_weapon != WPN_KATANA || t->scene_id != p->scene_id || phys_is_friendly(p, t)) continue;
        if (t->sword.phase != SWORD_WIND && t->sword.phase != SWORD_READY && (t->sword.phase != SWORD_CUT || t->sword.t * 2 > t->sword.len)) continue;
        float d = sqrtf((t->x - p->x) * (t->x - p->x) + (t->z - p->z) * (t->z - p->z));
        if (d >= best || !sword_before(t, p->x, p->z)) continue;
        best = d; side = sword_guard_side(t->sword.side); if (who) *who = j;
        *left = t->sword.phase == SWORD_WIND && t->sword.len > 0 ? 1.0f - (float)t->sword.t / (float)t->sword.len : 0.0f;
    }
    return side;
}
#endif
