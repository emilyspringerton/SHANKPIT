/* bigo_run.c -- see bigo_run.h. */
#include "bigo_run.h"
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
int bigo_shot_damage_pct(int);
int bigo_shot_range(int);
int bigo_cannon_radius(void);
int bigo_rail_width(void);
int bigo_mender_heal_pct(void);
int bigo_armor_soak_pct(void);
int bigo_pack_hit_pct(void);
int bigo_offer_weight(int, int);
int bigo_ult_radius(int, int);
int bigo_ult_damage(int, int);
int bigo_ult_ms(int, int);
int bigo_score(int, int, int);
int bigo_pickup_radius(void);
int bigo_pack_noise_m(int);
int bigo_pack_hit_min_row(void);
int bigo_director_bonus(int);
int bigo_pack_noise_lock_ms(void);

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
        "HEALS YOU. 300: REBUILDS EVERY BROKEN PART",
        "THROWS THE HORDE AWAY FROM YOU AND HURTS IT",
    };
    return (u >= 0 && u < BIGO_ULT_COUNT) ? n[u] : "";
}
const char *bigo_run_item_name(int item) {
    return (item >= 0 && item < DW2_ITEM_COUNT) ? dw2_catalog[item].name : "-";
}
const char *bigo_run_item_blurb(int item) {
    switch (item) {
    case DW2_ITEM_GENERATOR: return "10 W OUT OF ITS EAST SIDE. POWERS WHAT IT TOUCHES";
    case DW2_ITEM_CONDUCTOR: return "A WIRE: CARRIES POWER WEST TO EAST";
    case DW2_ITEM_SPLITTER: return "ONE FEED IN, TWO OUT: POWER TWO GUNS";
    case DW2_ITEM_RAILGUN: return "30 W: A SLUG THROUGH A WHOLE LINE OF THEM";
    case DW2_ITEM_BULWARK: return "ARMOUR. ON YOUR BACK ROW IT SOAKS THEIR HITS";
    case DW2_ITEM_TITANIUM_BEAM: return "GUNS TOUCHING IT HIT X1.5. TURNS SLUGS";
    case DW2_ITEM_AETHER_ORE: return "A PRISM: AN AEGIS TOUCHING IT WORKS X1.5";
    case DW2_ITEM_PULSE_LASER: return "10 W: A BEAM AT THE NEAREST. NEEDS A CLEAR LANE";
    case DW2_ITEM_SIEGE_CANNON: return "30 W: A SHELL INTO THE THICKEST CROWD";
    case DW2_ITEM_AMPLIFIER: return "A WIRE THAT LIFTS THE POWER X1.5";
    case DW2_ITEM_MENDER: return "FED, IT HEALS YOU EVERY SECOND";
    case DW2_ITEM_AEGIS: return "FED, IT REPAIRS THE PART CLOSEST TO BREAKING";
    case DW2_ITEM_CAPACITOR: return "BANKS POWER, LETS IT ALL GO IN ONE BURST";
    case DW2_ITEM_BATTERY: return "A RESERVOIR: STEADY POWER, EVEN WITHOUT A GENERATOR";
    case DW2_ITEM_QUANTUM_CORE: return "40 W IN FOUR CELLS. RUNS HOT: BRING A CRYO-VENT";
    case DW2_ITEM_CRYO_VENT: return "COOLS EVERYTHING IT TOUCHES";
    case DW2_ITEM_BIOMASS: return "GROWS BACK THE PARTS IT TOUCHES. NO POWER";
    default: return "";
    }
}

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

static int is_zombie_alive(const ServerState *s, int i) {
    const PlayerState *p = &s->players[i];
    return i > 0 && p->active && p->state != STATE_DEAD && witness_ai_role_for_player(i) == WITNESS_AI_ROLE_ZOMBIE;
}

static float dist2(const PlayerState *a, float x, float z) { float dx = a->x - x, dz = a->z - z; return dx * dx + dz * dz; }

static void hurt(BigoRun *r, ServerState *s, int slot, int amount, unsigned now_ms) {
    if (amount <= 0 || !is_zombie_alive(s, slot)) return;
    if (r->damage) r->damage(s, slot, amount, now_ms);
    else {
        s->players[slot].health -= amount;
        if (s->players[slot].health <= 0) { s->players[slot].health = 0; s->players[slot].state = STATE_DEAD; }
    }
}

/* ---- the pack ------------------------------------------------------------------------------------------------------ */
void bigo_run_starting_pack(Dw2Ship *pack) {
    dw2_ship_init(pack);
    dw2_ship_place(pack, DW2_ITEM_GENERATOR, 0, 1, 0);     /* bow row: generator at column 1, feeding east ... */
    dw2_ship_place(pack, DW2_ITEM_PULSE_LASER, 0, 2, 0);   /* ... into a laser at column 2, its lane clear */
    dw2_ship_start_combat(pack);
}

/* What a pack is worth: a few seconds of D2's own ticks against a dummy -- the damage it fires (weighted by what that
 * weapon does in the city), the healing it does, plus armour on the back row where the city's hits land. */
static float pack_value(const Dw2Ship *pack) {
    static Dw2Ship p, d;
    Dw2EventLog log;
    p = *pack;
    dw2_ship_start_combat(&p);
    p.hull_pct = 60.0f;                       /* a hurt hero: lets a Mender show what it heals */
    float v = 0.0f;
    for (int t = 0; t < 4; t++) {
        dw2_ship_init(&d); dw2_ship_start_combat(&d);
        log.n = 0; log.dropped = 0;
        float hull0 = p.hull_pct;
        dw2_ship_tick(&p, &d, &log);
        for (int q = 0; q < p.placement_n; q++) {
            if (p.placements[q].item_id < 0 || p.shots[q] <= 0) continue;
            Dw2WeaponStats ws = dw2_weapon_stats(p.placements[q].item_id);
            float area = ws.kind == DW2_SHOT_CANNON ? 2.5f : ws.kind == DW2_SHOT_RAIL ? 1.8f : 1.0f;
            v += (float)p.shots[q] * p.shot_dmg[q] * (float)bigo_shot_damage_pct(ws.kind) / 100.0f * area;
        }
        if (p.hull_pct > hull0) v += (p.hull_pct - hull0) * 6.0f;
        for (int e = 0; e < log.n; e++) {
            if (log.ev[e].type == DW2_EV_REPAIR) v += (float)log.ev[e].b * 2.0f;
            if (log.ev[e].type == DW2_EV_HEAT || log.ev[e].type == DW2_EV_BURN) v -= 25.0f;   /* a pack that cooks itself */
        }
    }
    /* armour on the back row; the stern rows of each lane are where hits land */
    for (int q = 0; q < p.placement_n; q++) {
        const Dw2Placement *pl = &p.placements[q];
        if (pl->item_id < 0) continue;
        const Dw2ItemDef *def = &dw2_catalog[pl->item_id];
        if (def->kind != DW2_KIND_DEFENSE) continue;
        for (int c = 0; c < pl->cell_n; c++) v += (float)pl->cells[c].row * 4.0f;
    }
    return v;
}

int bigo_run_best_spot(const Dw2Ship *pack, int item, int *row, int *col, int *rot) {
    static Dw2Ship trial;
    float best = -1e9f;
    int found = 0;
    for (int rt = 0; rt < 4; rt++)
        for (int rr = 0; rr < DW2_GRID_H; rr++)
            for (int cc = 0; cc < DW2_GRID_W; cc++) {
                trial = *pack;
                if (dw2_ship_place(&trial, item, rr, cc, rt) < 0) continue;
                float v = pack_value(&trial);
                /* ties (a Generator with nothing to feed yet): stay close to the rest of the pack, toward the bow */
                int touch = 0;
                for (int k = 0; k < 4; k++) {
                    int nr = rr + (k == 0) - (k == 1), nc = cc + (k == 2) - (k == 3);
                    if (nr >= 0 && nr < DW2_GRID_H && nc >= 0 && nc < DW2_GRID_W && (pack->grid.occupied & dw2_bit(dw2_cell(nr, nc)))) touch++;
                }
                v += (float)touch * 0.5f - (float)rr * 0.05f - (float)rt * 0.01f;
                if (v > best) { best = v; *row = rr; *col = cc; *rot = rt; found = 1; }
            }
    return found;
}

static int pack_can_take(const Dw2Ship *pack, int item) {
    static Dw2Ship trial;
    for (int rt = 0; rt < 4; rt++)
        for (int rr = 0; rr < DW2_GRID_H; rr++)
            for (int cc = 0; cc < DW2_GRID_W; cc++) {
                trial = *pack;
                if (dw2_ship_place(&trial, item, rr, cc, rt) >= 0) return 1;
            }
    return 0;
}

/* three distinct parts, weighted by the PARENA offer table, that the pack can still take */
static void roll_offer(BigoRun *r, unsigned salt) {
    int weights[DW2_ITEM_COUNT], total = 0;
    for (int i = 0; i < DW2_ITEM_COUNT; i++) {
        weights[i] = bigo_offer_weight(i, r->level);
        if (weights[i] > 0 && !pack_can_take(&r->pack, i)) weights[i] = 0;
        total += weights[i];
    }
    r->choice_count = 0;
    for (int k = 0; k < BIGO_OFFERS; k++) r->choices[k] = -1;
    for (int k = 0; k < BIGO_OFFERS && total > 0; k++) {
        int pick = (int)(h32(r->seed ^ salt ^ (unsigned)(k * 7919 + r->level * 104729)) % (unsigned)total), i;
        for (i = 0; i < DW2_ITEM_COUNT; i++) { if (pick < weights[i]) break; pick -= weights[i]; }
        if (i >= DW2_ITEM_COUNT) break;
        r->choices[r->choice_count++] = i;
        total -= weights[i]; weights[i] = 0;
    }
}

static void open_offer(BigoRun *r, int from_shrine, unsigned now_ms) {
    roll_offer(r, (unsigned)now_ms * 31u + (unsigned)from_shrine);
    if (r->choice_count == 0) {   /* the pack is full: the level is paid in Flow and health instead */
        r->flow += 60;
        if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
        toast(r, now_ms, "PACK FULL: +60 FLOW");
        return;
    }
    r->offer_from_shrine = from_shrine;
    r->phase = BIGO_PHASE_OFFER;
}

/* ---- the run ------------------------------------------------------------------------------------------------------- */
void bigo_run_start(BigoRun *r, unsigned seed, unsigned now_ms, int best_score, BigoDamageFn damage) {
    memset(r, 0, sizeof *r);
    r->seed = seed ? seed : 1u;
    r->start_ms = now_ms; r->now_ms = now_ms;
    r->best_score = best_score;
    r->damage = damage;
    r->ult = -1;
    r->last_placed = 1;
    r->hero_hp_last = -1;
    bigo_run_starting_pack(&r->pack);
    dw2_ship_init(&r->dummy); dw2_ship_start_combat(&r->dummy);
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
        r->next_pack_ms = now_ms + 1000u;
        return 1;
    }
    if (r->phase != BIGO_PHASE_OFFER) return 0;
    int item = r->choices[k], row = 0, col = 0, rot = 0;
    if (bigo_run_best_spot(&r->pack, item, &row, &col, &rot)) {
        int p = dw2_ship_place(&r->pack, item, row, col, rot);
        if (p >= 0) {
            r->last_placed = p;
            /* re-seating the pack: D2 locks a grid in with start_combat, which also mends every part */
            dw2_ship_start_combat(&r->pack);
            char msg[96];
            snprintf(msg, sizeof msg, "%s PACKED AT ROW %d COL %d", bigo_run_item_name(item), row + 1, col + 1);
            toast(r, now_ms, msg);
        }
    }
    r->phase = BIGO_PHASE_PLAY;
    if (r->pending_levels > 0) { r->pending_levels--; open_offer(r, 0, now_ms); }
    return 1;
}

static void grant_kill(BigoRun *r, int cls) {
    r->kills++;
    r->xp += bigo_xp_per_kill(cls);
    r->flow += bigo_flow_per_kill(cls);
    if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
}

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

/* One D2 volley in the city. */
static int fire_weapon(BigoRun *r, ServerState *s, int kind, float dmg, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    float range = (float)bigo_shot_range(kind);
    int amount = (int)(dmg * (float)bigo_shot_damage_pct(kind) / 100.0f + 0.5f);
    float hy = h->y + 4.0f;
    if (kind == DW2_SHOT_LASER) {
        int t = nearest(s, h->x, h->z, range, -1);
        if (t < 0) return 0;
        fx(r, BIGO_FX_LASER, h->x, hy, h->z, s->players[t].x, s->players[t].y + 3.0f, s->players[t].z, 0, now_ms, 140u);
        hurt(r, s, t, amount, now_ms);
        return 1;
    } else if (kind == DW2_SHOT_RAIL) {
        int t = nearest(s, h->x, h->z, range, -1);
        if (t < 0) return 0;
        float dx = s->players[t].x - h->x, dz = s->players[t].z - h->z, len = sqrtf(dx * dx + dz * dz);
        if (len < 0.01f) return 0;
        dx /= len; dz /= len;
        float ex = h->x + dx * range, ez = h->z + dz * range, w = (float)bigo_rail_width();
        /* everything on the line, nearest first, each slug carrying on at D2's own 0.8 */
        int order[MAX_CLIENTS], n = 0;
        float along[MAX_CLIENTS];
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!is_zombie_alive(s, i)) continue;
            float px = s->players[i].x - h->x, pz = s->players[i].z - h->z, a = px * dx + pz * dz;
            if (a < 0.0f || a > range) continue;
            float perp = fabsf(px * dz - pz * dx);
            if (perp > w) continue;
            int k = n++;
            while (k > 0 && along[k - 1] > a) { along[k] = along[k - 1]; order[k] = order[k - 1]; k--; }
            along[k] = a; order[k] = i;
        }
        float carry = (float)amount;
        for (int k = 0; k < n && carry >= 1.0f; k++) { hurt(r, s, order[k], (int)carry, now_ms); carry *= DW2_RAIL_CARRY; }
        fx(r, BIGO_FX_RAIL, h->x, hy, h->z, ex, hy, ez, 0, now_ms, 260u);
        return 1;
    } else if (kind == DW2_SHOT_CANNON) {
        /* the thickest crowd in range */
        float rad = (float)bigo_cannon_radius();
        int best = -1, best_n = 0;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!is_zombie_alive(s, i) || dist2(h, s->players[i].x, s->players[i].z) > range * range) continue;
            int c = 0;
            for (int j = 1; j < MAX_CLIENTS; j++)
                if (is_zombie_alive(s, j) && dist2(&s->players[j], s->players[i].x, s->players[i].z) < rad * rad) c++;
            if (c > best_n) { best_n = c; best = i; }
        }
        if (best < 0) return 0;
        float cx = s->players[best].x, cz = s->players[best].z, cy = s->players[best].y;
        for (int j = 1; j < MAX_CLIENTS; j++) {
            if (!is_zombie_alive(s, j)) continue;
            float d = dist2(&s->players[j], cx, cz);
            if (d < rad * rad) hurt(r, s, j, d < rad * rad * 0.25f ? amount : (int)((float)amount * DW2_CANNON_SPLASH), now_ms);
        }
        fx(r, BIGO_FX_SHELL, h->x, hy, h->z, cx, cy + 1.0f, cz, rad, now_ms, 450u);
        return 1;
    }
    return 0;
}

static void pack_tick(BigoRun *r, ServerState *s, unsigned now_ms) {
    Dw2EventLog log;
    PlayerState *h = &s->players[0];
    log.n = 0; log.dropped = 0;
    dw2_ship_init(&r->dummy); dw2_ship_start_combat(&r->dummy);
    float hp = (float)h->health;
    if (hp > (float)BIGO_HERO_MAX_HEALTH) hp = (float)BIGO_HERO_MAX_HEALTH;
    r->pack.hull_pct = hp;                    /* the pack's hull is your health: what a Mender mends */
    dw2_ship_tick(&r->pack, &r->dummy, &log);
    for (int p = 0; p < r->pack.placement_n; p++) {
        if (r->pack.placements[p].item_id < 0 || r->pack.shots[p] <= 0) continue;
        Dw2WeaponStats ws = dw2_weapon_stats(r->pack.placements[p].item_id);
        for (int k = 0; k < r->pack.shots[p]; k++) if (fire_weapon(r, s, ws.kind, r->pack.shot_dmg[p], now_ms)) r->shots[ws.kind]++;
    }
    /* the pack is loud: every second the horde within earshot locks on and comes for you */
    witness_ai_alert_horde(s, 0, (float)bigo_pack_noise_m((int)((now_ms - r->start_ms) / 1000u)), now_ms + (unsigned)bigo_pack_noise_lock_ms(), now_ms);
    float healed = r->pack.hull_pct - hp;
    if (healed > 0.0f && h->state != STATE_DEAD) {
        int add = (int)(healed * (float)bigo_mender_heal_pct() / 100.0f + 0.5f);
        h->health += add;
        if (h->health > BIGO_HERO_MAX_HEALTH) h->health = BIGO_HERO_MAX_HEALTH;
    }
    for (int e = 0; e < log.n; e++) if (log.ev[e].type == DW2_EV_HEAT && log.ev[e].d) r->parts_lost++;
    r->hero_hp_last = h->health;
}

/* a hit on the hero lands on the back half of the pack too (the backmost live part in a random lane, rows
   bigo-pack-hit-min-row..5); an empty lane there takes nothing */
static int pack_take_hit(BigoRun *r, int hit, unsigned now_ms) {
    unsigned hsh = h32(now_ms ^ (unsigned)hit * 2654435761u);
    for (int tries = 0; tries < DW2_GRID_W; tries++) {
        int lane = (int)((hsh + (unsigned)tries) % (unsigned)DW2_GRID_W);
        for (int row = DW2_GRID_H - 1; row >= bigo_pack_hit_min_row(); row--) {
            int c = dw2_cell(row, lane);
            if (!dw2_cell_alive(&r->pack, c)) continue;
            int p = -1;
            for (int q = 0; q < r->pack.placement_n && p < 0; q++)
                if (r->pack.placements[q].item_id >= 0 && (r->pack.placements[q].mask & dw2_bit(c))) p = q;
            int armour = p >= 0 && dw2_catalog[r->pack.placements[p].item_id].kind == DW2_KIND_DEFENSE;
            r->pack.cell_hp[c] -= (float)hit * (float)bigo_pack_hit_pct() / 100.0f;
            if (r->pack.cell_hp[c] <= 0.0f) {
                r->pack.cell_hp[c] = 0.0f; r->pack.dead |= dw2_bit(c); r->parts_lost++;
                if (p >= 0) {
                    char msg[96];
                    snprintf(msg, sizeof msg, "YOUR %s WAS TORN OFF", bigo_run_item_name(r->pack.placements[p].item_id));
                    toast(r, now_ms, msg);
                }
            }
            return armour;
        }
    }
    return 0;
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

    /* the hero's hits since last frame: Unbreakable Will, the pack's back row */
    if (r->hero_hp_last < 0) r->hero_hp_last = h->health;
    if (h->health < r->hero_hp_last) {
        int hit = r->hero_hp_last - h->health;
        if (now_ms < r->will_until_ms) {
            h->health = r->hero_hp_last;
            if (h->state == STATE_DEAD) h->state = STATE_ALIVE;
            if (r->will_tier >= 3)   /* what hits you dies */
                for (int i = 1; i < MAX_CLIENTS; i++)
                    if (is_zombie_alive(s, i) && dist2(&s->players[i], h->x, h->z) < 10.0f * 10.0f) hurt(r, s, i, 9999, now_ms);
        } else if (pack_take_hit(r, hit, now_ms)) {
            int back = hit * bigo_armor_soak_pct() / 100;
            h->health += back;
            if (h->health > 0 && h->state == STATE_DEAD) h->state = STATE_ALIVE;
            r->pack_hits_soaked++;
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

    witness_ai_set_target_bonus(bigo_director_bonus((int)((now_ms - r->start_ms) / 1000u)));   /* the run's climb */
    /* the backpack fires once a second, on D2's own clock */
    if (now_ms >= r->next_pack_ms) {
        pack_tick(r, s, now_ms);
        r->next_pack_ms += 1000u;
        if (r->next_pack_ms < now_ms) r->next_pack_ms = now_ms + 1000u;
    }

    /* kills: every zombie that went down since last frame, whoever dropped it */
    for (int i = 1; i < MAX_CLIENTS; i++) {
        int alive = is_zombie_alive(s, i);
        if (r->alive[i] && !alive) {
            ZombieProfile prof;
            memset(&prof, 0, sizeof prof);
            witness_ai_zombie_profile(i, &prof);
            grant_kill(r, prof.cls);
        }
        r->alive[i] = (unsigned char)alive;
    }

    /* pickups */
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
                toast(r, now_ms, "SHRINE: CHOOSE A PART");
                open_offer(r, 1, now_ms);
                if (r->phase == BIGO_PHASE_OFFER) break;
            } else {
                r->crates++;
                r->xp += bigo_xp_per_crate();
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
    switch (u) {
    case BIGO_ULT_FINAL_SPARK: {
        float fx_ = sinf(aim_yaw * DEG2RAD), fz = cosf(aim_yaw * DEG2RAD), len = 4.0f * rad + 150.0f;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!is_zombie_alive(s, i)) continue;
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
            if (is_zombie_alive(s, i) && dist2(&s->players[i], h->x, h->z) < rad * rad) hurt(r, s, i, dmg, now_ms);
        fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, rad, now_ms, 900u);
        break;
    case BIGO_ULT_WISH:
        h->health += dmg * BIGO_HERO_MAX_HEALTH / 100;
        if (h->health > BIGO_HERO_MAX_HEALTH) h->health = BIGO_HERO_MAX_HEALTH;
        r->hero_hp_last = h->health;
        if (tier >= 3) dw2_ship_start_combat(&r->pack);   /* every broken part, rebuilt */
        fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, 14.0f, now_ms, 900u);
        break;
    default:   /* MONSOON */
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!is_zombie_alive(s, i)) continue;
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
