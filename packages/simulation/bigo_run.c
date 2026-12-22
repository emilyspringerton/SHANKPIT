/* bigo_run.c -- see bigo_run.h. */
#include "bigo_run.h"
#include "shield_packs.h"
int bigo_shield_drop_pct(int);
int bigo_shield_reach_dm(int);
#include "witness_ai.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* PARENA, generated into bigo_run_rules.c */
int bigo_xp_to_next(int);
int bigo_xp_per_kill(int);
int bigo_xp_per_crate(void);
int bigo_flow_per_kill(int);
int bigo_flow_max(void);
int bigo_flow_per_shrine(void);
int bigo_weapon_cooldown_ms(int, int);
int bigo_weapon_damage(int, int);
int bigo_weapon_range(int);
int bigo_laser_beams(int);
int bigo_rail_width(void);
int bigo_rail_carry_pct(void);
int bigo_cannon_radius(int);
int bigo_cannon_shells(int);
int bigo_cannon_splash_pct(void);
int bigo_item_max_level(int);
int bigo_offer_weight(int, int, int);
int bigo_generator_damage_pct(int);
int bigo_amplifier_cooldown_pct(int);
int bigo_titanium_range_pct(int);
int bigo_bulwark_soak_pct(int);
int bigo_mender_hp_per_s(int);
int bigo_battery_flow_pct(int);
int bigo_aether_xp_pct(int);
int bigo_cryo_slow_pct(int);
int bigo_cryo_ms(void);
int bigo_clone_count(int);
int bigo_clone_bite(int);
int bigo_clone_bite_ms(void);
int bigo_clone_reach(void);
int bigo_clone_speed(void);
int bigo_ally_hp(void);
int bigo_ally_regrow_ms(void);
int bigo_ally_chew(void);
int bigo_crypt_rise_pct(int);
int bigo_crypt_cap(int);
int bigo_crypt_life_ms(void);
int bigo_crypt_hp(void);
int bigo_crypt_bite(int);
int bigo_bug_start_s(void);
int bigo_bug_max(int);
int bigo_bug_gap_ms(void);
int bigo_bug_spawn_m(void);
int bigo_bug_hp(int);
int bigo_bug_molt_s(int);
int bigo_bug_meal_molt_pct(void);
int bigo_bug_molt_strength_pct(void);
int bigo_bug_xp(int);
int bigo_bug_flow(int);
int bigo_bug_perception_m(void);
int bigo_bug_corpse_ms(void);
int bigo_bug_ally_bite(int);
int bigo_ult_radius(int, int);
int bigo_ult_damage(int, int);
int bigo_ult_ms(int, int);
int bigo_score(int, int, int);
int bigo_pickup_radius(void);
int bigo_pack_noise_m(int);
int bigo_pack_noise_lock_ms(void);
int bigo_director_bonus(int);
int bigo_heat_star(int);
int bigo_heat_max(void);
int bigo_heat_zombie_seen(int);
int bigo_heat_citizen(int);
int bigo_heat_man(void);
int bigo_heat_ultimate(int);
int bigo_heat_ally_seen(void);
int bigo_heat_cool_delay_ms(void);
int bigo_heat_cool_per_s(int);
int bigo_heat_xp_pct(int);
int bigo_witness_m(void);
int bigo_men_count(int);
int bigo_men_gap_ms(int);
int bigo_men_hp(void);
int bigo_men_sight_m(void);
int bigo_men_range_m(void);
int bigo_men_cooldown_ms(int);
int bigo_men_damage(int);
int bigo_men_hit_pct(void);
int bigo_men_react_ms(void);
int bigo_men_xp(void);
int bigo_men_flow(void);
int bigo_citizens(void);
int bigo_panic_m(int);
int bigo_zombie_tough_pct(int);
int bigo_car_soak_pct(void);

#define DEG2RAD 0.0174533f

static unsigned h32(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }

/* ---- names ------------------------------------------------------------------------------------------------------- */
const char *bigo_run_ult_name(int u) {
    static const char *const n[BIGO_ULT_COUNT] = { "FINAL SPARK", "GLACIAL PRISON", "UNBREAKABLE WILL", "REQUIEM", "WISH", "MONSOON" };
    return (u >= 0 && u < BIGO_ULT_COUNT) ? n[u] : "-";
}
const char *bigo_run_ult_blurb(int u) {
    static const char *const n[BIGO_ULT_COUNT] = {
        "A PLASMA BEAM DOWN YOUR AIM. 300: A WALL OF LIGHT",
        "FREEZES THE HORDE AROUND YOU. 300: THEY SHATTER",
        "NOTHING HURTS YOU. 200: HEALS. 300: WHAT HITS YOU DIES",
        "TRUE DAMAGE TO ALL NEAR. 300: THE GREAT EQUALIZER",
        "HEALS YOU. 300: ALL THE WAY",
        "THROWS THE HORDE AWAY FROM YOU AND HURTS IT",
    };
    return (u >= 0 && u < BIGO_ULT_COUNT) ? n[u] : "";
}
const char *bigo_run_item_name(int item) {
    static const char *const n[BIGO_ITEM_COUNT] = { "PULSE LASER", "RAILGUN", "SIEGE CANNON", "GENERATOR", "AMPLIFIER",
        "TITANIUM BEAM", "BULWARK PLATE", "MENDER", "BATTERY", "AETHER ORE", "CRYO-VENT", "CLONE VAT", "CRYPT" };
    return (item >= 0 && item < BIGO_ITEM_COUNT) ? n[item] : "-";
}
const char *bigo_run_item_blurb(int item) {
    switch (item) {
    case BIGO_ITEM_LASER: return "A BEAM AT THE NEAREST. LEVELS: FASTER, MORE BEAMS";
    case BIGO_ITEM_RAIL: return "A SLUG THROUGH A WHOLE LINE OF THEM";
    case BIGO_ITEM_CANNON: return "A SHELL INTO THE THICKEST CROWD";
    case BIGO_ITEM_GENERATOR: return "EVERY WEAPON HITS 12% HARDER";
    case BIGO_ITEM_AMPLIFIER: return "EVERY WEAPON FIRES 8% FASTER";
    case BIGO_ITEM_TITANIUM: return "EVERY WEAPON REACHES 10% FURTHER";
    case BIGO_ITEM_BULWARK: return "TURNS ASIDE 12% OF EVERY HIT";
    case BIGO_ITEM_MENDER: return "HEALS YOU 1 EVERY SECOND";
    case BIGO_ITEM_BATTERY: return "25% MORE FLOW FROM EVERY KILL";
    case BIGO_ITEM_AETHER: return "15% MORE XP";
    case BIGO_ITEM_CRYO: return "WHAT YOUR WEAPONS HIT SLOWS DOWN";
    case BIGO_ITEM_CLONE_VAT: return "GROW A ZOMBIE THAT FIGHTS FOR YOU";
    case BIGO_ITEM_CRYPT: return "THE ZOMBIES YOU KILL RISE AGAIN, YOURS";
    default: return "";
    }
}
int bigo_run_item_max_level(int item) { return bigo_item_max_level(item); }
int bigo_run_is_weapon(int item) { return item >= 0 && item < BIGO_WEAPONS; }

/* ---- helpers ----------------------------------------------------------------------------------------------------- */
static void toast(BigoRun *r, unsigned now_ms, const char *msg) {
    snprintf(r->toast, sizeof r->toast, "%s", msg);
    r->toast_until_ms = now_ms + 2600u;
}

static void fx(BigoRun *r, int kind, float x0, float y0, float z0, float x1, float y1, float z1, float radius, unsigned now_ms, unsigned ms) {
    BigoFx *f = &r->fx[r->fx_head];
    r->fx_head = (r->fx_head + 1) % BIGO_FX_MAX;
    f->kind = kind; f->x0 = x0; f->y0 = y0; f->z0 = z0; f->x1 = x1; f->y1 = y1; f->z1 = z1; f->radius = radius;
    f->start_ms = now_ms; f->end_ms = now_ms + ms;
}

/* what the pack, your zombies and the ultimates go for: the horde and the Giant Zombie Bugs. 1 zombie, 2 bug, 0 neither */
static int enemy_kind(const ServerState *s, int i) {
    if (i <= 0 || i >= MAX_CLIENTS) return 0;
    const PlayerState *p = &s->players[i];
    if (!p->active || p->state == STATE_DEAD || p->health <= 0) return 0;
    int role = witness_ai_role_for_player(i);
    return role == WITNESS_AI_ROLE_ZOMBIE ? 1 : role == WITNESS_AI_ROLE_GIANT_BUG ? 2 : 0;
}
static int is_zombie_alive(const ServerState *s, int i) { return enemy_kind(s, i) != 0; }
int bigo_run_target_kind(const ServerState *s, int i) {
    int k = enemy_kind(s, i);
    if (k || i <= 0 || i >= MAX_CLIENTS) return k;
    const PlayerState *p = &s->players[i];
    if (!p->active || p->state == STATE_DEAD || p->health <= 0) return 0;
    int role = witness_ai_role_for_player(i);
    return role == WITNESS_AI_ROLE_CITIZEN ? 3 : role == WITNESS_AI_ROLE_THE_MEN ? 4 : 0;
}
/* an Ultimate is aimed: once you are wanted it takes The Men too */
static int ult_takes(const BigoRun *r, const ServerState *s, int i) {
    int k = bigo_run_target_kind(s, i);
    return k == 1 || k == 2 || (k == 4 && r->stars > 0);
}

static float dist2(const PlayerState *a, float x, float z) { float dx = a->x - x, dz = a->z - z; return dx * dx + dz * dz; }

void bigo_run_hit(BigoRun *r, ServerState *s, int slot, int amount, unsigned now_ms) {
    if (amount <= 0 || !bigo_run_target_kind(s, slot)) return;
    if (r->have[BIGO_ITEM_CRYO]) r->chill_until_ms[slot] = now_ms + (unsigned)bigo_cryo_ms();   /* Cryo-Vent: slowed */
    if (r->damage) r->damage(s, slot, amount, now_ms);
    else {
        s->players[slot].health -= amount;
        if (s->players[slot].health <= 0) { s->players[slot].health = 0; s->players[slot].state = STATE_DEAD; }
    }
}

#define hurt bigo_run_hit
void bigo_run_toast(BigoRun *r, unsigned now_ms, const char *msg) { toast(r, now_ms, msg); }

/* nearest living zombie within range of (x,z), skipping `skip`; -1 none */
static int nearest(const ServerState *s, float x, float z, float range, int skip) {
    int best = -1;
    float bd = range * range;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (i == skip || !is_zombie_alive(s, i)) continue;
        float d = dist2(&s->players[i], x, z);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* ---- the backpack --------------------------------------------------------------------------------------------- */
static int pct(int v, int p) { return (v * p + 50) / 100; }
static int weapon_damage(const BigoRun *r, int w) {
    return pct(bigo_weapon_damage(w, r->have[w]), bigo_generator_damage_pct(r->have[BIGO_ITEM_GENERATOR]));
}
static unsigned weapon_cooldown(const BigoRun *r, int w) {
    return (unsigned)pct(bigo_weapon_cooldown_ms(w, r->have[w]), bigo_amplifier_cooldown_pct(r->have[BIGO_ITEM_AMPLIFIER]));
}
static float weapon_range(const BigoRun *r, int w) {
    return (float)pct(bigo_weapon_range(w), bigo_titanium_range_pct(r->have[BIGO_ITEM_TITANIUM]));
}

/* the thickest crowd within range of the hero, its centre not within `avoid_r` of (ax, az); -1 none */
static int thickest(const ServerState *s, const PlayerState *h, float range, float rad, float ax, float az, float avoid_r) {
    int best = -1, best_n = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (!is_zombie_alive(s, i) || dist2(h, s->players[i].x, s->players[i].z) > range * range) continue;
        if (avoid_r > 0.0f && dist2(&s->players[i], ax, az) < avoid_r * avoid_r) continue;
        int c = 0;
        for (int j = 1; j < MAX_CLIENTS; j++)
            if (is_zombie_alive(s, j) && dist2(&s->players[j], s->players[i].x, s->players[i].z) < rad * rad) c++;
        if (c > best_n) { best_n = c; best = i; }
    }
    return best;
}

/* One weapon's volley. 1 if it found a target. */
static int fire_weapon(BigoRun *r, ServerState *s, int w, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    float range = weapon_range(r, w);
    int amount = weapon_damage(r, w);
    float hy = h->y + 4.0f;
    if (w == BIGO_ITEM_LASER) {
        int beams = bigo_laser_beams(r->have[w]), hit = 0;
        int taken[8];
        for (int b = 0; b < beams && b < 8; b++) {   /* nearest first, one zombie a beam */
            int best = -1;
            float bd = range * range;
            for (int i = 1; i < MAX_CLIENTS; i++) {
                if (!is_zombie_alive(s, i)) continue;
                int dup = 0;
                for (int k = 0; k < hit; k++) dup |= taken[k] == i;
                if (dup) continue;
                float d = dist2(&s->players[i], h->x, h->z);
                if (d < bd) { bd = d; best = i; }
            }
            if (best < 0) break;
            taken[hit++] = best;
            fx(r, BIGO_FX_LASER, h->x, hy, h->z, s->players[best].x, s->players[best].y + 3.0f, s->players[best].z, 0, now_ms, 140u);
            hurt(r, s, best, amount, now_ms);
        }
        return hit > 0;
    }
    if (w == BIGO_ITEM_RAIL) {
        int t = nearest(s, h->x, h->z, range, -1);
        if (t < 0) return 0;
        float dx = s->players[t].x - h->x, dz = s->players[t].z - h->z, len = sqrtf(dx * dx + dz * dz);
        if (len < 0.01f) return 0;
        dx /= len; dz /= len;
        float ex = h->x + dx * range, ez = h->z + dz * range, wd = (float)bigo_rail_width();
        /* everything on the line, nearest first, the slug carrying on through each */
        int order[MAX_CLIENTS], n = 0;
        float along[MAX_CLIENTS];
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!bigo_run_target_kind(s, i)) continue;   /* the slug does not care who is in the line */
            float px = s->players[i].x - h->x, pz = s->players[i].z - h->z, a = px * dx + pz * dz;
            if (a < 0.0f || a > range || fabsf(px * dz - pz * dx) > wd) continue;
            int k = n++;
            while (k > 0 && along[k - 1] > a) { along[k] = along[k - 1]; order[k] = order[k - 1]; k--; }
            along[k] = a; order[k] = i;
        }
        float carry = (float)amount, keep = (float)bigo_rail_carry_pct() / 100.0f;
        for (int k = 0; k < n && carry >= 1.0f; k++) { hurt(r, s, order[k], (int)carry, now_ms); carry *= keep; }
        fx(r, BIGO_FX_RAIL, h->x, hy, h->z, ex, hy, ez, 0, now_ms, 260u);
        return 1;
    }
    /* SIEGE CANNON: one shell (two from level 3) into the thickest crowds */
    float rad = (float)bigo_cannon_radius(r->have[w]);
    int shells = bigo_cannon_shells(r->have[w]), fired = 0;
    float ax = 0.0f, az = 0.0f;
    for (int sh = 0; sh < shells; sh++) {
        int best = thickest(s, h, range, rad, ax, az, sh ? rad : 0.0f);
        if (best < 0) break;
        float cx = s->players[best].x, cz = s->players[best].z, cy = s->players[best].y;
        for (int j = 1; j < MAX_CLIENTS; j++) {
            if (!bigo_run_target_kind(s, j)) continue;   /* nor does the shell */
            float d = dist2(&s->players[j], cx, cz);
            if (d < rad * rad) hurt(r, s, j, d < rad * rad * 0.25f ? amount : pct(amount, bigo_cannon_splash_pct()), now_ms);
        }
        fx(r, BIGO_FX_SHELL, h->x, hy, h->z, cx, cy + 1.0f, cz, rad, now_ms, 450u);
        ax = cx; az = cz;
        fired++;
    }
    return fired > 0;
}

/* ---- your zombies: the Clone Vat's clones and the Crypt's risen ------------------------------------------------ */
static BigoClone *ally_slot(BigoRun *r) {
    for (int k = 0; k < BIGO_CLONES_MAX; k++) if (!r->clones[k].active) return &r->clones[k];
    return NULL;
}
static int allies_of(const BigoRun *r, int kind) {
    int n = 0;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) n += r->clones[k].active && r->clones[k].kind == kind;
    return n;
}
static void ally_spawn(BigoRun *r, int kind, float x, float y, float z, unsigned now_ms) {
    BigoClone *c = ally_slot(r);
    if (!c) return;
    memset(c, 0, sizeof *c);
    c->active = 1; c->kind = kind;
    c->x = x; c->y = y; c->z = z;
    c->max_hp = c->hp = kind == BIGO_ALLY_VAT ? bigo_ally_hp() : bigo_crypt_hp();
    c->until_ms = kind == BIGO_ALLY_RISEN ? now_ms + (unsigned)bigo_crypt_life_ms() : 0u;
    c->born_ms = now_ms;
    c->target = -1;
}

/* the vat keeps as many clones as its level, regrowing a fallen one after a while */
static void clones_grow(BigoRun *r, const PlayerState *h, unsigned now_ms) {
    int want = bigo_clone_count(r->have[BIGO_ITEM_CLONE_VAT]);
    if (want > 3) want = 3;
    int have = allies_of(r, BIGO_ALLY_VAT);
    r->clone_n = have;
    if (have >= want) { r->vat_regrow_ms = 0; return; }
    if (r->vat_regrow_ms && now_ms < r->vat_regrow_ms) return;   /* a fallen one is regrowing */
    for (; have < want; have++) ally_spawn(r, BIGO_ALLY_VAT, h->x + 3.0f + (float)have, h->y, h->z, now_ms);
    r->clone_n = allies_of(r, BIGO_ALLY_VAT);
    r->vat_regrow_ms = 0;
}

static void ally_fall(BigoRun *r, BigoClone *c, unsigned now_ms) {
    fx(r, BIGO_FX_RISE, c->x, c->y, c->z, c->x, c->y + 6.0f, c->z, 2.0f, now_ms, 500u);
    if (c->kind == BIGO_ALLY_VAT) r->vat_regrow_ms = now_ms + (unsigned)bigo_ally_regrow_ms();
    c->active = 0;
}

/* follow the hero, go for what comes within reach of the hero, bite; once a second the horde and the bugs bite back */
static void clones_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms, float dt, int beat) {
    PlayerState *h = &s->players[0];
    float reach = (float)bigo_clone_reach(), speed = (float)bigo_clone_speed();
    int gen = bigo_generator_damage_pct(r->have[BIGO_ITEM_GENERATOR]);
    int n_ally = 0;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) {
        BigoClone *c = &r->clones[k];
        if (!c->active) continue;
        int me = n_ally++;
        if (c->until_ms && now_ms >= c->until_ms) { ally_fall(r, c, now_ms); continue; }   /* the risen crumble */
        float hx = c->x - h->x, hz = c->z - h->z;
        if (hx * hx + hz * hz > 70.0f * 70.0f) {   /* left behind (a terrace, a rebuild): back to your side */
            c->x = h->x + 4.0f; c->z = h->z; c->y = h->y; c->target = -1;
        }
        if (c->target >= 0 && (!is_zombie_alive(s, c->target) || dist2(&s->players[c->target], h->x, h->z) > reach * reach))
            c->target = -1;
        if (c->target < 0) {   /* the nearest enemy to this one within reach of the hero, spreading out over them */
            float bd = 1e9f;
            for (int i = 1; i < MAX_CLIENTS; i++) {
                if (!is_zombie_alive(s, i) || dist2(&s->players[i], h->x, h->z) > reach * reach) continue;
                float d = dist2(&s->players[i], c->x, c->z);
                for (int o = 0; o < BIGO_CLONES_MAX; o++)
                    if (o != k && r->clones[o].active && r->clones[o].target == i) d += 400.0f;   /* taken: look further */
                if (d < bd) { bd = d; c->target = i; }
            }
        }
        float tx, tz, stop;
        if (c->target >= 0) { tx = s->players[c->target].x; tz = s->players[c->target].z; stop = 2.5f; }
        else {   /* at heel: spread around the hero */
            float a = (float)me * 2.399f + 0.8f, rr = 6.0f + (float)(me / 3) * 3.0f;
            tx = h->x + sinf(a) * rr; tz = h->z + cosf(a) * rr; stop = 1.0f;
        }
        float dx = tx - c->x, dz = tz - c->z, d = sqrtf(dx * dx + dz * dz);
        if (d > stop) {
            float step = speed * dt;
            if (step > d - stop) step = d - stop;
            c->x += dx / d * step; c->z += dz / d * step;
            c->yaw = atan2f(dx, dz) * (180.0f / 3.14159f);
        }
        float sy;
        c->y = (city && bigo_city_street_y(city, c->x, c->z, &sy)) ? sy : h->y;
        if (c->target >= 0 && d <= 4.0f && now_ms >= c->next_bite_ms) {
            PlayerState *zp = &s->players[c->target];
            int bite = c->kind == BIGO_ALLY_VAT ? bigo_clone_bite(r->have[BIGO_ITEM_CLONE_VAT])
                                                : bigo_crypt_bite(r->have[BIGO_ITEM_CRYPT]);
            fx(r, BIGO_FX_BITE, c->x, c->y + 3.0f, c->z, zp->x, zp->y + 3.0f, zp->z, 0, now_ms, 220u);
            hurt(r, s, c->target, pct(bite, gen), now_ms);
            r->clone_bites++;
            c->next_bite_ms = now_ms + (unsigned)bigo_clone_bite_ms();
        }
        if (beat) {   /* bitten back */
            int took = 0;
            for (int i = 1; i < MAX_CLIENTS; i++) {
                int ek = enemy_kind(s, i);
                if (!ek) continue;
                float ed = dist2(&s->players[i], c->x, c->z);
                if (ek == 1 && ed < 3.0f * 3.0f) took += bigo_ally_chew();
                if (ek == 2 && ed < 5.0f * 5.0f) {
                    const GiantBugState *b = witness_ai_bug_state(i);
                    took += bigo_bug_ally_bite(b ? b->instar : 1);
                }
            }
            c->hp -= took;
            if (c->hp <= 0) ally_fall(r, c, now_ms);
        }
    }
}

/* ---- the Giant Zombie Bugs: sent by the run, minded by witness_ai's PARENA network, molted on the run's clock -- */
static BigoBug *bug_of(BigoRun *r, int slot) {
    for (int k = 0; k < BIGO_BUGS_MAX; k++) if (r->bugs[k].slot == slot && slot > 0) return &r->bugs[k];
    return NULL;
}

int bigo_run_spawn_bug_at(BigoRun *r, ServerState *s, float x, float y, float z, int instar, unsigned now_ms) {
    BigoBug *b = NULL;
    for (int k = 0; k < BIGO_BUGS_MAX && !b; k++) if (!r->bugs[k].slot) b = &r->bugs[k];
    if (!b) return -1;
    int slot = witness_ai_spawn_giant_bug(s, x, y, z, now_ms);
    if (slot <= 0) return -1;
    memset(b, 0, sizeof *b);
    b->slot = slot; b->instar = 1;
    GiantBugState *gs = witness_ai_bug_state(slot);
    while (gs && gs->instar < instar && giant_bug_molt(gs, (float)bigo_bug_molt_strength_pct() / 100.0f)) {}
    if (gs) b->instar = gs->instar;
    b->max_hp = b->hp = bigo_bug_hp(b->instar);
    s->players[slot].health = b->max_hp;
    b->last_meals = gs ? gs->meals : 0;
    b->x = x; b->y = y; b->z = z;
    r->bugs_spawned++;
    r->alive[slot] = 1; r->kind[slot] = 2;
    return slot;
}

static void bug_spawn(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms) {
    BigoBug *b = NULL;
    for (int k = 0; k < BIGO_BUGS_MAX && !b; k++) if (!r->bugs[k].slot) b = &r->bugs[k];
    if (!b) return;
    PlayerState *h = &s->players[0];
    float dist = (float)bigo_bug_spawn_m();
    unsigned salt = h32(r->seed ^ now_ms ^ 0xB06u);
    for (int tries = 0; tries < 16; tries++) {   /* a street out at the spawn distance */
        float a = (float)((salt + (unsigned)tries * 40503u) % 6283u) / 1000.0f;
        float x = h->x + sinf(a) * dist, z = h->z + cosf(a) * dist, y = h->y;
        if (city && !bigo_city_street_y(city, x, z, &y)) continue;
        int slot = witness_ai_spawn_giant_bug(s, x, y + 0.5f, z, now_ms);
        if (slot <= 0) return;
        memset(b, 0, sizeof *b);
        b->slot = slot; b->instar = 1;
        b->max_hp = b->hp = bigo_bug_hp(1);
        s->players[slot].health = b->max_hp;
        GiantBugState *gs = witness_ai_bug_state(slot);
        b->last_meals = gs ? gs->meals : 0;
        r->bugs_spawned++;
        r->alive[slot] = 1; r->kind[slot] = 2;
        toast(r, now_ms, "A GIANT ZOMBIE BUG IS COMING");
        return;
    }
}

static void bugs_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms, float dt) {
    unsigned secs = (now_ms - r->start_ms) / 1000u;
    int live = 0;
    for (int k = 0; k < BIGO_BUGS_MAX; k++) {
        BigoBug *b = &r->bugs[k];
        if (!b->slot) continue;
        PlayerState *bp = &s->players[b->slot];
        GiantBugState *gs = witness_ai_bug_state(b->slot);
        if (!gs || !bp->active) { memset(b, 0, sizeof *b); continue; }   /* gone (a reset) */
        if (b->dead_ms) {   /* the shell lies there a while, then it is cleared away */
            if (now_ms >= b->dead_ms + (unsigned)bigo_bug_corpse_ms()) { witness_ai_despawn_giant_bug(s, b->slot); memset(b, 0, sizeof *b); }
            continue;
        }
        if (bp->state == STATE_DEAD || bp->health <= 0) { b->dead_ms = now_ms; b->hp = 0; continue; }
        live++;
        /* each zombie it ate (giant_bug_eat_zombie) fills the molt too */
        while (b->last_meals < gs->meals) {
            b->last_meals++;
            b->molt += (float)bigo_bug_meal_molt_pct() / 100.0f;
            r->bug_meals++;
            fx(r, BIGO_FX_BITE, bp->x, bp->y + 4.0f, bp->z, bp->x, bp->y + 8.0f, bp->z, 0, now_ms, 300u);
        }
        if (b->instar < GIANT_BUG_MAX_INSTAR) b->molt += dt / (float)bigo_bug_molt_s(b->instar);
        if (b->molt > 1.0f) b->molt = 1.0f;
        gs->molt_pressure = b->instar < GIANT_BUG_MAX_INSTAR ? b->molt : 1.0f;   /* the network's input runs on this clock */
        if (b->molt >= 1.0f && b->instar < GIANT_BUG_MAX_INSTAR) {
            /* THE MOLT: the old shell stays behind; out comes the next instar, whole and bigger */
            fx(r, BIGO_FX_HUSK, bp->x, bp->y, bp->z, bp->yaw, (float)b->instar, 0.0f, 0.0f, now_ms, 9000u);
            giant_bug_molt(gs, (float)bigo_bug_molt_strength_pct() / 100.0f);
            b->instar = gs->instar;
            b->molt = 0.0f;
            float frac = b->max_hp > 0 ? (float)bp->health / (float)b->max_hp : 1.0f;
            b->max_hp = bigo_bug_hp(b->instar);
            bp->health = (int)((float)b->max_hp * (0.5f + 0.5f * frac));   /* a fresh shell: half of the wear is gone */
            r->bug_molts++;
            char msg[64];
            snprintf(msg, sizeof msg, "A BUG MOLTED: INSTAR %d", b->instar);
            toast(r, now_ms, msg);
        }
        b->x = bp->x; b->y = bp->y; b->z = bp->z; b->yaw = bp->yaw; b->moving = bp->in_fwd;
        b->hp = bp->health;
    }
    if (secs >= (unsigned)bigo_bug_start_s() && live < bigo_bug_max((int)secs) && now_ms >= r->next_bug_ms) {
        bug_spawn(r, s, city, now_ms);
        r->next_bug_ms = now_ms + (unsigned)bigo_bug_gap_ms();
    }
}

/* three distinct items, weighted by the PARENA offer table */
static void roll_offer(BigoRun *r, unsigned salt) {
    int weights[BIGO_ITEM_COUNT], total = 0;
    for (int i = 0; i < BIGO_ITEM_COUNT; i++) { weights[i] = bigo_offer_weight(i, r->level, r->have[i]); total += weights[i]; }
    r->choice_count = 0;
    for (int k = 0; k < BIGO_OFFERS; k++) r->choices[k] = -1;
    for (int k = 0; k < BIGO_OFFERS && total > 0; k++) {
        int pick = (int)(h32(r->seed ^ salt ^ (unsigned)(k * 7919 + r->level * 104729)) % (unsigned)total), i;
        for (i = 0; i < BIGO_ITEM_COUNT; i++) { if (pick < weights[i]) break; pick -= weights[i]; }
        if (i >= BIGO_ITEM_COUNT) break;
        r->choices[r->choice_count++] = i;
        total -= weights[i]; weights[i] = 0;
    }
}

static void open_offer(BigoRun *r, int from_shrine, unsigned now_ms) {
    roll_offer(r, (unsigned)now_ms * 31u + (unsigned)from_shrine);
    if (r->choice_count == 0) {   /* everything is maxed: the level is paid in Flow instead */
        r->flow += 60;
        if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
        toast(r, now_ms, "ALL MAXED: +60 FLOW");
        return;
    }
    r->offer_from_shrine = from_shrine;
    r->phase = BIGO_PHASE_OFFER;
}

/* ---- the run ------------------------------------------------------------------------------------------------------- */
/* one of them fell: maybe it leaves a shield pack (kind: 1 a zombie, 2 a bug, 4 one of The Men) */
static void maybe_shield_pack(BigoRun *r, const ServerState *s, int kind, float x, float y, float z, int who, unsigned now_ms) {
    if ((int)(h32(r->seed ^ 0x5111E1Du ^ (unsigned)who * 2654435761u ^ now_ms) % 100u) >= bigo_shield_drop_pct(kind)) return;
    const PlayerState *h = &s->players[0];
    for (int k = 0; k < MAX_BUGGIES; k++) {   /* he went with his car: beside the wreck, on your side */
        const BuggyState *b = &s->buggies[k];
        float dx = h->x - x, dz = h->z - z, d = sqrtf(dx * dx + dz * dz);
        if (!b->active || (b->x - x) * (b->x - x) + (b->z - z) * (b->z - z) > 25.0f || d < 7.0f) continue;
        x += dx / d * 7.0f; z += dz / d * 7.0f;
        break;
    }
    shield_packs_drop(x, y, z, h->x, h->z);
    r->packs_dropped++;
}

/* you shoot, the pack shoots (founder: "it should fire when you do"); at the wheel your hands are full and it fires alone */
static int pack_triggered(const ServerState *s) {
    const PlayerState *h = &s->players[0];
    if (bigo_cars_driven(s) >= 0) return 1;
    return h->state != STATE_DEAD && ((h->in_shoot && h->reload_timer == 0) || h->is_shooting >= 5);
}

void bigo_run_start(BigoRun *r, unsigned seed, unsigned now_ms, int best_score, BigoDamageFn damage) {
    memset(r, 0, sizeof *r);
    shield_packs_reset();
    r->seed = seed ? seed : 1u;
    r->start_ms = now_ms; r->now_ms = now_ms;
    r->best_score = best_score;
    r->damage = damage;
    r->ult = -1;
    r->hero_hp_last = -1;
    r->have[BIGO_ITEM_LASER] = 1;            /* the starting kit: a Pulse Laser */
    r->last_item = BIGO_ITEM_LASER;
    /* the draft: three of the six ultimates */
    int pool[BIGO_ULT_COUNT];
    for (int i = 0; i < BIGO_ULT_COUNT; i++) pool[i] = i;
    for (int i = BIGO_ULT_COUNT - 1; i > 0; i--) {
        int j = (int)(h32(r->seed + (unsigned)i * 977u) % (unsigned)(i + 1)), t = pool[i];
        pool[i] = pool[j]; pool[j] = t;
    }
    for (int k = 0; k < BIGO_OFFERS; k++) r->choices[k] = pool[k];
    r->choice_count = BIGO_OFFERS;
    r->phase = BIGO_PHASE_DRAFT;
}

int bigo_run_paused(const BigoRun *r) { return r->phase != BIGO_PHASE_PLAY; }

int bigo_run_xp_needed(const BigoRun *r) { return bigo_xp_to_next(r->level); }

int bigo_run_tier(const BigoRun *r) { int t = r->flow / 100; return t > 3 ? 3 : t; }

int bigo_run_choose(BigoRun *r, int k, unsigned now_ms) {
    if (k < 0 || k >= r->choice_count || r->choices[k] < 0) return 0;
    if (r->phase == BIGO_PHASE_DRAFT) {
        r->ult = r->choices[k];
        r->phase = BIGO_PHASE_PLAY;
        r->start_ms = now_ms;            /* the clock starts when the city does */
        r->last_tick_ms = now_ms;
        r->next_beat_ms = now_ms + 1000u;
        for (int w = 0; w < BIGO_WEAPONS; w++) r->next_fire_ms[w] = now_ms + 1000u;   /* the laser's first pulse at 1 s */
        return 1;
    }
    if (r->phase != BIGO_PHASE_OFFER) return 0;
    int item = r->choices[k];
    if (item >= 0 && item < BIGO_ITEM_COUNT && r->have[item] < bigo_item_max_level(item)) {
        int was = r->have[item]++;
        r->last_item = item;
        if (bigo_run_is_weapon(item) && !was) r->next_fire_ms[item] = now_ms + 600u;   /* a new gun opens up at once */
        char msg[96];
        if (was) snprintf(msg, sizeof msg, "%s LV %d", bigo_run_item_name(item), r->have[item]);
        else snprintf(msg, sizeof msg, "%s", bigo_run_item_name(item));
        toast(r, now_ms, msg);
    }
    r->phase = BIGO_PHASE_PLAY;
    r->last_tick_ms = now_ms;
    if (r->pending_levels > 0) { r->pending_levels--; open_offer(r, 0, now_ms); }
    return 1;
}

static void grant_kill(BigoRun *r, int cls) {
    r->kills++;
    r->xp_c += pct(bigo_xp_per_kill(cls) * bigo_aether_xp_pct(r->have[BIGO_ITEM_AETHER]), bigo_heat_xp_pct(r->stars));
    r->xp += r->xp_c / 100; r->xp_c %= 100;
    r->flow_c += bigo_flow_per_kill(cls) * bigo_battery_flow_pct(r->have[BIGO_ITEM_BATTERY]);
    r->flow += r->flow_c / 100; r->flow_c %= 100;
    if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
}

/* ---- heat: what the city has seen --------------------------------------------------------------------------------- */
static void chaos(BigoRun *r, const ServerState *s, int gain, unsigned now_ms) {
    if (gain <= 0) return;
    witness_ai_report_hero(s);   /* they ring it in */
    r->heat += gain;
    if (r->heat > bigo_heat_max()) r->heat = bigo_heat_max();
    r->chaos_ms = now_ms ? now_ms : 1u;
}

void bigo_run_chaos(BigoRun *r, const ServerState *s, int gain, unsigned now_ms) { chaos(r, s, gain, now_ms); }

int bigo_run_toggle_quiet(BigoRun *r, unsigned now_ms) {
    if (r->phase != BIGO_PHASE_PLAY) return r->quiet;
    r->quiet = !r->quiet;
    toast(r, now_ms, r->quiet ? "PACK QUIET: LIE LOW" : "PACK LIVE");
    return r->quiet;
}

/* once a frame: cool, count the stars, and hand the street its orders */
static void heat_tick(BigoRun *r, ServerState *s, unsigned now_ms, float dt) {
    const PlayerState *h = &s->players[0];
    unsigned saw = witness_ai_men_saw_hero_ms();
    int seen = r->stars > 0 && saw && now_ms - saw < 600u;
    int calm = !r->chaos_ms || now_ms - r->chaos_ms >= (unsigned)bigo_heat_cool_delay_ms();
    if (seen || !calm) r->heat_c = 0;
    else if (r->heat > 0) {
        r->heat_c += (int)((float)bigo_heat_cool_per_s(r->quiet) * dt * 100.0f + 0.5f);
        r->heat -= r->heat_c / 100; r->heat_c %= 100;
        if (r->heat < 0) r->heat = 0;
    }
    int was = r->stars, st = 0;
    while (st < 5 && r->heat >= bigo_heat_star(st + 1)) st++;
    r->stars = st;
    if (st > r->stars_peak) r->stars_peak = st;
    r->wanted = !st ? BIGO_WANTED_NO : seen ? BIGO_WANTED_SEEN : calm ? BIGO_WANTED_COOLING : BIGO_WANTED_SEARCHING;
    if (st > was) toast(r, now_ms, st == 1 ? "THE MEN ARE LOOKING FOR YOU" : st == 2 ? "THE MEN WILL SHOOT ON SIGHT" : st == 5 ? "THE WHOLE CITY WANTS YOU DEAD" : "MORE OF THE MEN ARE COMING");
    else if (was && !st) toast(r, now_ms, "THEY HAVE FORGOTTEN YOU");

    WitnessCityOrders o;
    memset(&o, 0, sizeof o);
    o.citizens = bigo_citizens();
    o.men = bigo_men_count(st) + bigo_cars_foes(r);   /* the drivers are extra to the Men on foot */
    if (o.citizens > WITNESS_AI_MAX_CITIZENS - o.men) o.citizens = WITNESS_AI_MAX_CITIZENS - o.men;   /* one pool of people: they clear the street */
    o.men_hp = bigo_men_hp();
    o.gap_ms = bigo_men_gap_ms(st);
    o.hunt = st >= 1; o.shoot = st >= 2;
    o.sight_m = (float)bigo_men_sight_m(); o.range_m = (float)bigo_men_range_m();
    o.react_ms = bigo_men_react_ms();
    o.cooldown_ms = bigo_men_cooldown_ms(st);
    o.damage = bigo_men_damage(st);
    o.hit_pct = bigo_men_hit_pct();
    o.panic_m = (float)bigo_panic_m(st);
    witness_ai_set_city_orders(&o);

    WitnessManShot sh;
    if (r->hero_hp_last > h->health) r->hp_men = 0;   /* a fresh wound: a bullet, or the horde? */
    if (r->cars.hero_hit_ms == now_ms) r->hp_men = 1;   /* ...or one of their cars */
    while (witness_ai_poll_man_shot(&sh)) {
        fx(r, BIGO_FX_SHOT, sh.x0, sh.y0, sh.z0, sh.x1, sh.y1, sh.z1, (float)sh.hit, now_ms, 160u);
        r->men_shots++;
        r->hp_men |= sh.hit;
    }

    /* people who fell since last frame, by your hand (the AI's own kills are not yours) */
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i];
        int k = bigo_run_target_kind(s, i);
        if (r->person[i] && p->active && (p->state == STATE_DEAD || p->health <= 0) && !witness_ai_killed_by_ai(i) && !r->cars.not_yours[i]) {
            if (r->person[i] == 2) {
                r->men_killed++;
                maybe_shield_pack(r, s, 4, p->x, p->y, p->z, i, now_ms);
                chaos(r, s, bigo_heat_man(), now_ms);
                r->xp += bigo_men_xp();
                r->flow += bigo_men_flow();
                if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
            } else {
                r->citizens_killed++;
                chaos(r, s, bigo_heat_citizen(witness_ai_witnesses(s, p->x, p->y, p->z, (float)bigo_witness_m()) > 0), now_ms);
            }
        }
        r->person[i] = (unsigned char)(k == 3 ? 1 : k == 4 ? 2 : 0);
    }
}

static void end_run(BigoRun *r, unsigned now_ms) {
    r->phase = BIGO_PHASE_DEAD;
    r->end_ms = now_ms;
    r->score = bigo_score((int)((now_ms - r->start_ms) / 1000u), r->kills, r->level);
    if (r->score > r->best_score) r->best_score = r->score;
}

void bigo_run_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    r->now_ms = now_ms;
    if (r->phase != BIGO_PHASE_PLAY) return;
    float dt = r->last_tick_ms && now_ms > r->last_tick_ms ? (float)(now_ms - r->last_tick_ms) / 1000.0f : 0.0f;
    if (dt > 0.1f) dt = 0.1f;
    r->last_tick_ms = now_ms;

    /* the hero's hits since last frame: Unbreakable Will, the Bulwark */
    if (r->hero_hp_last < 0) r->hero_hp_last = h->health;
    if (h->health < r->hero_hp_last) {
        int hit = r->hero_hp_last - h->health;
        if (now_ms < r->will_until_ms) {
            h->health = r->hero_hp_last;
            if (h->state == STATE_DEAD) h->state = STATE_ALIVE;
            if (r->will_tier >= 3)   /* what hits you dies */
                for (int i = 1; i < MAX_CLIENTS; i++)
                    if (ult_takes(r, s, i) && dist2(&s->players[i], h->x, h->z) < 10.0f * 10.0f) hurt(r, s, i, 9999, now_ms);
        } else if (r->have[BIGO_ITEM_BULWARK] || bigo_cars_driven(s) >= 0) {
            int back = hit * bigo_bulwark_soak_pct(r->have[BIGO_ITEM_BULWARK]) / 100, car = bigo_cars_driven(s);
            if (car >= 0) {   /* the bodywork takes it first, and wears */
                int soak = hit * bigo_car_soak_pct() / 100;
                s->buggies[car].health -= soak;
                if (s->buggies[car].health < 0) s->buggies[car].health = 0;
                back = soak + (hit - soak) * bigo_bulwark_soak_pct(r->have[BIGO_ITEM_BULWARK]) / 100;
            }
            if (back > 0) {
                h->health += back;
                if (h->health > 0 && h->state == STATE_DEAD) h->state = STATE_ALIVE;
                r->hits_soaked++;
            }
        }
    }

    /* Cryo-Vent: a chilled zombie gives back part of the ground it covered this frame */
    if (r->have[BIGO_ITEM_CRYO]) {
        float keep = 1.0f - (float)bigo_cryo_slow_pct(r->have[BIGO_ITEM_CRYO]) / 100.0f;
        for (int i = 1; i < MAX_CLIENTS; i++)
            if (now_ms < r->chill_until_ms[i] && is_zombie_alive(s, i) && r->alive[i]) {
                PlayerState *zp = &s->players[i];
                float mx = zp->x - r->last_x[i], mz = zp->z - r->last_z[i];
                if (mx * mx + mz * mz > 8.0f * 8.0f) continue;   /* a respawn or a shove, not a stride */
                zp->x = r->last_x[i] + (zp->x - r->last_x[i]) * keep;
                zp->z = r->last_z[i] + (zp->z - r->last_z[i]) * keep;
            }
    }

    /* glacial prison: the frozen stay where they froze */
    if (r->freeze_until_ms) {
        if (now_ms < r->freeze_until_ms) {
            for (int i = 1; i < MAX_CLIENTS; i++)
                if (r->frozen[i] && is_zombie_alive(s, i)) {
                    s->players[i].x = r->frozen_x[i]; s->players[i].z = r->frozen_z[i];
                    s->players[i].vx = s->players[i].vz = 0.0f; s->players[i].in_fwd = 0.0f;
                }
        } else {
            for (int i = 1; i < MAX_CLIENTS; i++) {
                if (r->frozen[i] && r->freeze_shatter && is_zombie_alive(s, i)) {
                    fx(r, BIGO_FX_SHELL, s->players[i].x, s->players[i].y + 3.0f, s->players[i].z, s->players[i].x,
                       s->players[i].y + 3.0f, s->players[i].z, 6.0f, now_ms, 400u);
                    hurt(r, s, i, 9999, now_ms);
                }
                r->frozen[i] = 0;
            }
            r->freeze_until_ms = 0;
        }
    }

    unsigned secs = (now_ms - r->start_ms) / 1000u;
    witness_ai_set_target_bonus(bigo_director_bonus((int)secs));   /* the run's climb */
    witness_ai_set_bugs_unleashed(1);                              /* the city's bugs are feral */
    witness_ai_set_bug_perception((float)bigo_bug_perception_m());
    int beat = 0;
    /* the beat, once a second: the pack is loud (the horde within earshot locks on), the Mender heals */
    if (now_ms >= r->next_beat_ms) {
        beat = 1;
        if (!r->quiet) witness_ai_alert_horde(s, 0, (float)bigo_pack_noise_m((int)secs), now_ms + (unsigned)bigo_pack_noise_lock_ms(), now_ms);
        if (r->have[BIGO_ITEM_MENDER] && h->state != STATE_DEAD && h->health > 0) {
            h->health += bigo_mender_hp_per_s(r->have[BIGO_ITEM_MENDER]);
            if (h->health > BIGO_HERO_MAX_HEALTH) h->health = BIGO_HERO_MAX_HEALTH;
        }
        r->next_beat_ms += 1000u;
        if (r->next_beat_ms < now_ms) r->next_beat_ms = now_ms + 1000u;
    }
    /* each weapon on its own clock */
    int trigger = pack_triggered(s);
    for (int w = 0; w < BIGO_WEAPONS; w++) {
        if (!r->have[w] || now_ms < r->next_fire_ms[w] || !trigger) continue;
        if (now_ms - r->next_fire_ms[w] > 100u) r->next_fire_ms[w] = now_ms;   /* it sat ready: one shot, not two */
        if (r->quiet) { r->next_fire_ms[w] = now_ms + 300u; continue; }   /* switched off (H): a beat to spin up again */
        if (fire_weapon(r, s, w, now_ms)) r->shots[w]++;
        r->next_fire_ms[w] += weapon_cooldown(r, w);
        if (r->next_fire_ms[w] < now_ms) r->next_fire_ms[w] = now_ms + weapon_cooldown(r, w);
    }
    clones_grow(r, h, now_ms);
    clones_tick(r, s, city, now_ms, dt, beat);
    bugs_tick(r, s, city, now_ms, dt);
    bigo_cars_tick(r, s, city, now_ms);
    if (beat && (r->clone_n > 0 || allies_of(r, BIGO_ALLY_RISEN) > 0) &&
        witness_ai_witnesses(s, h->x, h->y, h->z, (float)bigo_witness_m()) > 0)
        chaos(r, s, bigo_heat_ally_seen(), now_ms);   /* you are walking a dead man down the street */

    /* kills: every enemy that went down since last frame, whoever dropped it. A zombie that vanished was
       eaten by a bug, or recycled by the director far behind you: no credit. (The recycled ones used to count; from a
       car that is a level for every street you leave behind.) A zombie killed near you may rise again, yours (the Crypt). */
    for (int i = 1; i < MAX_CLIENTS; i++) {
        int ek = enemy_kind(s, i);
        if (r->alive[i] && !ek) {
            if (r->kind[i] == 2) {
                BigoBug *b = bug_of(r, i);
                int instar = b ? b->instar : 1;
                r->kills++; r->bugs_killed++;
                r->xp_c += pct(bigo_bug_xp(instar) * bigo_aether_xp_pct(r->have[BIGO_ITEM_AETHER]), bigo_heat_xp_pct(r->stars));
                r->xp += r->xp_c / 100; r->xp_c %= 100;
                r->flow_c += bigo_bug_flow(instar) * bigo_battery_flow_pct(r->have[BIGO_ITEM_BATTERY]);
                r->flow += r->flow_c / 100; r->flow_c %= 100;
                if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
                maybe_shield_pack(r, s, 2, r->last_x[i], h->y, r->last_z[i], i, now_ms);
                toast(r, now_ms, "GIANT BUG DOWN");
            } else {
                PlayerState *zp = &s->players[i];
                if (zp->state == STATE_DEAD || zp->health <= 0) {
                    ZombieProfile prof;
                    memset(&prof, 0, sizeof prof);
                    witness_ai_zombie_profile(i, &prof);
                    if (!r->cars.not_yours[i]) grant_kill(r, prof.cls);
                    if (!witness_ai_killed_by_ai(i)) maybe_shield_pack(r, s, 1, zp->x, zp->y, zp->z, i, now_ms);
                    if (!r->cars.not_yours[i] && zp->state == STATE_DEAD && !witness_ai_killed_by_ai(i))   /* who saw you do it? */
                        chaos(r, s, bigo_heat_zombie_seen(witness_ai_witnesses(s, zp->x, zp->y, zp->z, (float)bigo_witness_m())), now_ms);
                    int lvl = r->have[BIGO_ITEM_CRYPT];
                    if (lvl && (zp->state == STATE_DEAD || zp->health <= 0) && dist2(zp, h->x, h->z) < 60.0f * 60.0f &&
                        allies_of(r, BIGO_ALLY_RISEN) < bigo_crypt_cap(lvl) &&
                        (int)(h32(r->seed ^ (unsigned)i * 2654435761u ^ now_ms) % 100u) < bigo_crypt_rise_pct(lvl)) {
                        ally_spawn(r, BIGO_ALLY_RISEN, zp->x, zp->y, zp->z, now_ms);
                        fx(r, BIGO_FX_RISE, zp->x, zp->y, zp->z, zp->x, zp->y + 14.0f, zp->z, 3.0f, now_ms, 900u);
                        r->risen++;
                    }
                }
            }
        }
        if (ek == 1 && !r->alive[i])   /* a new one: the horde hardens as the run goes on */
            s->players[i].health = pct(s->players[i].health, bigo_zombie_tough_pct((int)secs));
        r->alive[i] = (unsigned char)(ek != 0);
        if (ek) r->kind[i] = (unsigned char)ek;
        r->last_x[i] = s->players[i].x; r->last_z[i] = s->players[i].z;
    }

    heat_tick(r, s, now_ms, dt);
    memset(r->cars.not_yours, 0, sizeof r->cars.not_yours);

    /* pickups */
    if (h->state != STATE_DEAD && h->shield < 100) {
        ShieldPack was[SHIELD_PACK_MAX];
        for (int k = 0; k < SHIELD_PACK_MAX; k++) was[k] = *shield_packs_get(k);
        if (shield_packs_take_within(h->x, h->y, h->z, (float)bigo_shield_reach_dm(bigo_cars_driven(s) >= 0) / 10.0f)) {
            witness_ai_fill_hero_shield(s, now_ms);
            for (int k = 0; k < SHIELD_PACK_MAX; k++)
                if (was[k].active && !shield_packs_get(k)->active) { r->pack_x = was[k].x; r->pack_y = was[k].y; r->pack_z = was[k].z; }
            r->packs_taken++;
            toast(r, now_ms, "SHIELD FULL");
        }
    }
    if (city) {
        float pr = (float)bigo_pickup_radius();
        for (int k = 0; k < city->pickup_count; k++) {
            BigoPickup *pk = &city->pickups[k];
            if (pk->taken) continue;
            float dx = pk->x - h->x, dz = pk->z - h->z, dy = pk->y - h->y;
            if (dx * dx + dz * dz > pr * pr || fabsf(dy) > 8.0f) continue;
            bigo_city_take(city, k);
            fx(r, BIGO_FX_PICKUP, pk->x, pk->y, pk->z, pk->x, pk->y + 30.0f, pk->z, 3.0f, now_ms, 700u);
            if (pk->kind == BIGO_PICKUP_SHRINE) {
                r->shrines++;
                r->flow += bigo_flow_per_shrine();
                if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
                toast(r, now_ms, "SHRINE: CHOOSE A POWER-UP");
                open_offer(r, 1, now_ms);
                if (r->phase == BIGO_PHASE_OFFER) break;
            } else {
                r->crates++;
                r->xp_c += bigo_xp_per_crate() * bigo_aether_xp_pct(r->have[BIGO_ITEM_AETHER]);
                r->xp += r->xp_c / 100; r->xp_c %= 100;
                toast(r, now_ms, "SCRAP +XP");
            }
        }
    }

    /* levels */
    while (r->xp >= bigo_xp_to_next(r->level)) {
        r->xp -= bigo_xp_to_next(r->level);
        r->level++;
        r->pending_levels++;
    }
    if (r->phase == BIGO_PHASE_PLAY && r->pending_levels > 0) {
        r->pending_levels--;
        char msg[64];
        snprintf(msg, sizeof msg, "LEVEL %d", r->level + 1);
        toast(r, now_ms, msg);
        open_offer(r, 0, now_ms);
    }

    if (h->state == STATE_DEAD || h->health <= 0) end_run(r, now_ms);
    r->hero_hp_last = h->health;
}

int bigo_run_fire_ultimate(BigoRun *r, ServerState *s, float aim_yaw, unsigned now_ms) {
    int tier = bigo_run_tier(r);
    if (r->phase != BIGO_PHASE_PLAY || r->ult < 0 || tier < 1) return 0;
    PlayerState *h = &s->players[0];
    int u = r->ult;
    float rad = (float)bigo_ult_radius(u, tier);
    int dmg = bigo_ult_damage(u, tier);
    unsigned ms = (unsigned)bigo_ult_ms(u, tier);
    r->flow = 0;
    if (witness_ai_witnesses(s, h->x, h->y, h->z, (float)bigo_witness_m()) > 0) chaos(r, s, bigo_heat_ultimate(tier), now_ms);
    switch (u) {
    case BIGO_ULT_FINAL_SPARK: {
        float fx_ = sinf(aim_yaw * DEG2RAD), fz = cosf(aim_yaw * DEG2RAD), len = 4.0f * rad + 150.0f;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!ult_takes(r, s, i)) continue;
            float px = s->players[i].x - h->x, pz = s->players[i].z - h->z, a = px * fx_ + pz * fz;
            if (a < 0.0f || a > len || fabsf(px * fz - pz * fx_) > rad + 2.0f) continue;
            hurt(r, s, i, dmg, now_ms);
        }
        fx(r, BIGO_FX_BEAM, h->x, h->y + 4.0f, h->z, h->x + fx_ * len, h->y + 4.0f, h->z + fz * len, rad + 2.0f, now_ms, 700u);
        break;
    }
    case BIGO_ULT_GLACIAL_PRISON:
        r->freeze_until_ms = now_ms + ms;
        r->freeze_shatter = tier >= 3;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            r->frozen[i] = (unsigned char)(is_zombie_alive(s, i) && dist2(&s->players[i], h->x, h->z) < rad * rad);
            r->frozen_x[i] = s->players[i].x; r->frozen_z[i] = s->players[i].z;
        }
        fx(r, BIGO_FX_FREEZE, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, rad, now_ms, ms);
        break;
    case BIGO_ULT_UNBREAKABLE_WILL:
        r->will_until_ms = now_ms + ms;
        r->will_tier = tier;
        if (tier >= 2) { h->health += 40; if (h->health > BIGO_HERO_MAX_HEALTH) h->health = BIGO_HERO_MAX_HEALTH; }
        r->hero_hp_last = h->health;
        fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, 8.0f, now_ms, ms);
        break;
    case BIGO_ULT_REQUIEM:
        for (int i = 1; i < MAX_CLIENTS; i++)
            if (ult_takes(r, s, i) && dist2(&s->players[i], h->x, h->z) < rad * rad) hurt(r, s, i, dmg, now_ms);
        fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, rad, now_ms, 900u);
        break;
    case BIGO_ULT_WISH:
        h->health += dmg * BIGO_HERO_MAX_HEALTH / 100;
        if (h->health > BIGO_HERO_MAX_HEALTH) h->health = BIGO_HERO_MAX_HEALTH;
        r->hero_hp_last = h->health;
        fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, 14.0f, now_ms, 900u);
        break;
    default:   /* MONSOON */
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!ult_takes(r, s, i)) continue;
            float dx = s->players[i].x - h->x, dz = s->players[i].z - h->z, d = sqrtf(dx * dx + dz * dz);
            if (d > rad || d < 0.01f) continue;
            float push = (rad - d) * 0.6f + 8.0f;
            s->players[i].x += dx / d * push; s->players[i].z += dz / d * push;
            s->players[i].vx = dx / d * 1.5f; s->players[i].vz = dz / d * 1.5f;
            hurt(r, s, i, dmg, now_ms);
        }
        fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, rad, now_ms, 600u);
        break;
    }
    char msg[64];
    snprintf(msg, sizeof msg, "%s  %d", bigo_run_ult_name(u), tier * 100);
    toast(r, now_ms, msg);
    return 1;
}
