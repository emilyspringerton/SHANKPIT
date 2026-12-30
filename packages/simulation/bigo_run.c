/* bigo_run.c -- see bigo_run.h. */
#include "bigo_run.h"
#include "bigo_rivals.h"
#include "shield_packs.h"
int bigo_shield_drop_pct(int);
int bigo_launcher_drop_permille(int);
int bigo_shield_reach_dm(int);
#include "day_night_clock.h"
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
int bigo_part_max_level(int);
int bigo_part_weight(int, int, int);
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
int bigo_clone_hp(void);
int bigo_clone_bite(int);
int bigo_clone_regrow_ms(void);
int bigo_crypt_rise_pct(int);
int bigo_crypt_cap(int);
int bigo_crypt_life_ms(void);
int bigo_crypt_reach_m(void);
int bigo_crypt_hp(void);
int bigo_crypt_bite(int);
int bigo_offer_powers(int, int);
int bigo_growth_pct(int);
int bigo_level_heal(void);
int bigo_card_kind(int);
int bigo_shell_damage(int);
int bigo_shell_radius(void);
int bigo_shell_splash_pct(void);
int bigo_shell_range(void);
int bigo_still_ms(void);
int bigo_slug_damage(int);
int bigo_slug_width(void);
int bigo_slug_carry_pct(void);
int bigo_slug_range(void);
int bigo_shark_cooldown_pct(void);
int bigo_shark_kmh(void);
int bigo_butcher_range(void);
int bigo_butcher_cooldown_pct(void);
int bigo_butcher_touch(void);
int bigo_butcher_heal(void);
int bigo_borrowed_ms(void);
int bigo_borrowed_kills(void);
int bigo_borrowed_cost(void);
int bigo_breaker_radius(void);
int bigo_breaker_damage(int);
int bigo_breaker_kills(void);
int bigo_blood_price(void);
int bigo_blood_gap_ms(void);
int bigo_cold_ms(void);
int bigo_ambush_beams(void);
int bigo_ambush_damage_pct(void);
int bigo_cold_noise_m(void);
int bigo_grave_every(void);
int bigo_grave_cap(void);
int bigo_ally_hp(void);
int bigo_ally_bite(int);
int bigo_ally_bite_ms(void);
int bigo_ally_reach(void);
int bigo_ally_speed(void);
int bigo_ally_chew(void);
int bigo_jet_fuel(void);
int bigo_jet_burn(void);
int bigo_jet_fill(void);
int bigo_jet_push(void);
int bigo_jet_climb(void);
int bigo_jet_fall(void);
int bigo_jet_kick(void);
int bigo_music_near_m(void);
int bigo_music_going(int seconds, int near_n, int kills, int men);
int bigo_music_chase(int near_n, int men, int kills);
int bigo_brood_hp(void);
int bigo_brood_bite(int);
int bigo_brood_rot(int);
int bigo_brood_reach_pct(int);
int bigo_brood_power_pct(int);
int bigo_getaway_bleed_ms(void);
int bigo_getaway_bleed_floor(void);
int bigo_meteor_min_fall(void);
int bigo_meteor_damage(int, int);
int bigo_meteor_radius(int);
int bigo_strain_share(int);
int bigo_strain_weight(int, int);
int bigo_strain_hp_pct(int);
int bigo_strain_speed_pct(int);
int bigo_strain_bite_pct(int);
int bigo_strain_size_pct(int);
int bigo_strain_xp(int);
int bigo_frost_ms(void);
int bigo_frost_slow_pct(void);
int bigo_rot_ms(void);
int bigo_rot_tick_ms(void);
int bigo_dna_reach_dm(int);
int bigo_dna_life_ms(void);
int bigo_dna_need(int);
int bigo_dna_max(void);
int bigo_splice_frost_pct(int);
int bigo_splice_frost_ms(void);
int bigo_splice_rot(int, int);
int bigo_splice_rot_s(void);
int bigo_splice_speed_pct(int);
int bigo_splice_health(void);
int bigo_splice_climb_ms(int);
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
int sword_foe_pct(int); int sword_foe_damage_pct(int); int sword_foe_wind_pct(int); int sword_foe_read_pct(int); int sword_foe_react_ms(int);   /* sword_rules.prn */
int sword_foe_rest_ms(int, int); int sword_foe_hold_ms(int, int); int sword_foe_side(int);
int bigo_men_level(int, int);
int bigo_men_squad(int, int);
int bigo_men_every_ms(int, int);
int bigo_men_max(int);
int bigo_men_gap_ms(void);
int bigo_men_hp(int);
int bigo_men_sight_m(void);
int bigo_men_range_m(void);
int bigo_men_cooldown_ms(int);
int bigo_men_damage(int);
int bigo_men_hit_pct(void);
int bigo_men_react_ms(void);
int bigo_men_xp(int);
int bigo_men_flow(void);
int bigo_public_beams(int);
int bigo_citizens(void);
int bigo_zombie_tough_pct(int);
int bigo_car_soak_pct(void);
int ride_again_ms(void); int bigo_men_cars(int); int story_citizens(int); int story_men_eyes(int, int); int story_men_most(int); int squad_blades(int); int story_men_squad(int); int story_men_blades(int); int story_blade_pct(void); int story_car_pct(int); int story_bugs_most(int); int story_bug_nose(void);   /* story_rules.c */
int rig_hit_cap(void);   /* bigo_rig_rules.c */
int rig_score(void); int heli_score(void); int heli_hit_cap(void);
int duck_hit_cap(void);   /* bigo_duck_rules.c */
int duck_score(void);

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
const char *bigo_run_part_name(int p) {
    static const char *const n[BIGO_PART_COUNT] = { "PULSE LASER", "RAILGUN", "SIEGE CANNON", "GENERATOR", "AMPLIFIER",
        "TITANIUM BEAM", "BULWARK PLATE", "MENDER", "BATTERY", "AETHER ORE", "CRYO-VENT", "CLONE VAT", "CRYPT" };
    return (p >= 0 && p < BIGO_PART_COUNT) ? n[p] : "-";
}
const char *bigo_run_part_blurb(int p) {
    static const char *const n[BIGO_PART_COUNT] = {
        "A BEAM AT THE NEAREST. LEVELS: FASTER, MORE BEAMS",
        "A SLUG THROUGH A WHOLE LINE OF THEM",
        "A SHELL INTO THE THICKEST CROWD",
        "EVERY WEAPON HITS 12% HARDER",
        "EVERY WEAPON FIRES 8% FASTER",
        "EVERY WEAPON REACHES 10% FURTHER",
        "TURNS ASIDE 12% OF EVERY HIT",
        "HEALS YOU 1 EVERY SECOND",
        "25% MORE FLOW FROM EVERY KILL",
        "15% MORE XP",
        "WHAT YOUR WEAPONS HIT SLOWS DOWN",
        "GROW A ZOMBIE THAT FIGHTS FOR YOU",
        "THE ZOMBIES YOU KILL RISE AGAIN, YOURS" };
    return (p >= 0 && p < BIGO_PART_COUNT) ? n[p] : "";
}
int bigo_run_part_max(int p) { return p >= 0 && p < BIGO_PART_COUNT ? bigo_part_max_level(p) : 0; }
int bigo_run_choice_part(int choice) { return choice >= BIGO_CARD_COUNT && choice < BIGO_CARD_COUNT + BIGO_PART_COUNT ? choice - BIGO_CARD_COUNT : -1; }
const char *bigo_run_card_name(int c) {
    static const char *const n[BIGO_CARD_COUNT] = { "LAST ROUND", "DEADEYE", "SHARK", "BUTCHER", "BORROWED TIME", "BREAKER",
        "BLOOD PRICE", "COLD BLOOD", "GRAVEDIGGER", "PUBLIC ENEMY", "GETAWAY", "CAR BOMB", "METEOR" };
    return (c >= 0 && c < BIGO_CARD_COUNT) ? n[c] : "-";
}
const char *bigo_run_card_rule(int c) {
    static const char *const n[BIGO_CARD_COUNT] = {
        "THE LAST BULLET IN YOUR MAGAZINE IS A SIEGE SHELL",
        "STAND STILL A MOMENT: YOUR NEXT SHOT IS A SLUG THROUGH ALL OF THEM",
        "AT A RUN THE PACK FIRES THREE TIMES AS FAST",
        "A KILL AT ARM'S REACH HEALS YOU AND FILLS YOUR GUN",
        "DEATH WAITS 6 SECONDS. KILL FOUR AND IT LETS GO",
        "WHEN YOUR SHIELD BREAKS IT TAKES EVERYTHING NEAR WITH IT",
        "Q ALWAYS WORKS",
        "HOLD FIRE 3 SECONDS. THE NEXT SHOT IS 8 BEAMS, TRIPLE DAMAGE",
        "EVERY FIFTH KILL RISES, YOURS. THEY GO FOR WHAT YOU SHOOT AT",
        "EVERY ONE OF THE MEN AFTER YOU IS ONE MORE LASER BEAM",
        "RUNNING THEM DOWN MENDS YOUR CAR. CRASHES BARELY HURT IT",
        "BAIL OUT AND THE CAR DRIVES ON UNTIL IT HITS SOMETHING",
        "YOU LAND LIKE A SHELL. THE HIGHER, THE HARDER" };
    return (c >= 0 && c < BIGO_CARD_COUNT) ? n[c] : "";
}
const char *bigo_run_card_price(int c) {
    static const char *const n[BIGO_CARD_COUNT] = {
        "THE LASER IS GONE",
        "NO LASER. MOVING, THE PACK IS SILENT",
        "SLOW DOWN AND IT STOPS",
        "THE PACK ONLY REACHES 30 M",
        "EACH TIME TAKES 20 HEALTH FOR GOOD",
        "IT DOES NOT RECHARGE. TEN KILLS BRING IT BACK",
        "WITHOUT FLOW IT COSTS 35 HEALTH",
        "EVERY SHOT WAKES THE WHOLE STREET",
        "EVERY SQUAD OF THE MEN HAS ONE MORE",
        "THE MEN COME NOW, AND TWICE AS OFTEN",
        "ON FOOT YOU BLEED",
        "EVERY CAR YOU LEAVE GOES UP",
        "THE PACK IS SILENT IN THE AIR" };
    return (c >= 0 && c < BIGO_CARD_COUNT) ? n[c] : "";
}
int bigo_run_card_kind(int c) { return bigo_card_kind(c); }
int bigo_run_fight_card(const BigoRun *r) {
    for (int c = 0; c < BIGO_CARD_COUNT; c++) if (r->have[c] && bigo_card_kind(c) == 0) return c;
    return -1;
}
int bigo_run_growth_pct(const BigoRun *r) { return bigo_growth_pct(r->level); }
void bigo_run_give(BigoRun *r, int c) {
    if (c < 0 || c >= BIGO_CARD_COUNT) return;
    int f = bigo_run_fight_card(r);
    if (bigo_card_kind(c) == 0 && f >= 0) r->have[f] = 0;
    r->have[c] = 1;
    r->last_card = c;
    r->still_ms = 0.0f; r->last_ammo = -1;
}
#define HAS(c) (r->have[BIGO_CARD_##c])
void bigo_run_give_part(BigoRun *r, int p, unsigned now_ms) {
    if (p < 0 || p >= BIGO_PART_COUNT || r->part[p] >= bigo_part_max_level(p)) return;
    if (!r->part[p]++ && p < BIGO_WEAPONS) r->next_fire_ms[p] = now_ms + 600u;   /* a new gun opens up at once */
    r->last_part = p;
}

/* ---- helpers ----------------------------------------------------------------------------------------------------- */
int folk_rise_ms(void); int isle_folk(int);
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

void bigo_run_fx(BigoRun *r, int kind, float x0, float y0, float z0, float x1, float y1, float z1, float radius, unsigned now_ms, unsigned ms) {
    fx(r, kind, x0, y0, z0, x1, y1, z1, radius, now_ms, ms);
}

/* the ones whose fall the run counts through `alive`: 1 zombie, 2 bug, 5 enemy scientist, 6 BIG RIG, 7 THE DUCK and 8 a robot dog, a raptor or a tigershark (who count their own), 9 their helicopter (and it: nobody on foot can do anything about that one), 0 none of them */
static int enemy_kind(const ServerState *s, int i) {
    if (i <= 0 || i >= MAX_CLIENTS) return 0;
    const PlayerState *p = &s->players[i];
    if (!p->active || p->state == STATE_DEAD || p->health <= 0) return 0;
    int role = witness_ai_role_for_player(i);
    if (role == WITNESS_AI_ROLE_HELI) return 9;
    return role == WITNESS_AI_ROLE_ZOMBIE ? 1 : role == WITNESS_AI_ROLE_GIANT_BUG ? 2 : role == WITNESS_AI_ROLE_SCIENTIST ? 5 : role == WITNESS_AI_ROLE_RIG ? 6 : role == WITNESS_AI_ROLE_DUCK ? 7 : role == WITNESS_AI_ROLE_HOUND || role == WITNESS_AI_ROLE_RAPTOR || role == WITNESS_AI_ROLE_SHARK ? 8 : 0;
}
int bigo_run_target_kind(const ServerState *s, int i) {
    int k = enemy_kind(s, i);
    if (k || i <= 0 || i >= MAX_CLIENTS) return k;
    const PlayerState *p = &s->players[i];
    if (!p->active || p->state == STATE_DEAD || p->health <= 0) return 0;
    int role = witness_ai_role_for_player(i);
    return role == WITNESS_AI_ROLE_CITIZEN ? 3 : role == WITNESS_AI_ROLE_THE_MEN ? 4 : 0;
}
/* what the pack, your zombies and the ultimates go for: all of those and The Men; never a citizen */
static int is_enemy(const ServerState *s, int i) { int k = bigo_run_target_kind(s, i); return k && k != 3; }

/* where a beam or a bite meets a body: its chest, and his is a long way up */
static float chest(const BigoRun *r, const ServerState *s, int i) { return s->players[i].y + (i == r->rig.slot ? 26.0f - 9.0f * r->rig.crouch : i == r->duck.slot ? 9.0f : r->duck.whelp[i] ? 2.2f : s->players[i].body_scale == -1.0f ? 1.9f : HUMANOID_CHEST); }
static float dist2(const PlayerState *a, float x, float z) { float dx = a->x - x, dz = a->z - z; return dx * dx + dz * dz; }

void bigo_run_hit(BigoRun *r, ServerState *s, int slot, int amount, unsigned now_ms) {
    if (amount <= 0 || !bigo_run_target_kind(s, slot)) return;
    if (slot == r->rig.slot && amount > rig_hit_cap()) amount = rig_hit_cap();   /* what kills anything does not kill him */
    if (slot == r->duck.slot && amount > duck_hit_cap()) amount = duck_hit_cap();   /* nor him */
    if (slot == r->heli.slot && amount > heli_hit_cap()) amount = heli_hit_cap();
    if (r->damage) r->damage(s, slot, amount, now_ms);
    else {
        s->players[slot].health -= amount;
        if (s->players[slot].health <= 0) { s->players[slot].health = 0; s->players[slot].state = STATE_DEAD; }
    }
}

/* the pack's own hits also carry what you have spliced */
static void hurt(BigoRun *r, ServerState *s, int slot, int amount, unsigned now_ms) {
    if (r->part[BIGO_PART_CRYO]) r->z_chill_ms[slot] = now_ms + (unsigned)bigo_cryo_ms();
    if (r->spliced[BIGO_STRAIN_FROST]) r->z_frost_ms[slot] = now_ms + (unsigned)bigo_splice_frost_ms();
    if (r->spliced[BIGO_STRAIN_ROT] && now_ms >= r->z_rot_ms[slot]) r->z_rot_ms[slot] = now_ms + (unsigned)bigo_splice_rot_s() * 1000u;
    bigo_run_hit(r, s, slot, amount, now_ms);
}
void bigo_run_toast(BigoRun *r, unsigned now_ms, const char *msg) { toast(r, now_ms, msg); }

/* ---- the pack and the FIGHT cards -------------------------------------------------------------------------------- */
static int pct(int v, int p) { return (v * p + 50) / 100; }
static float speed_of(const PlayerState *p) { return sqrtf(p->vx * p->vx + p->vz * p->vz); }
static void aim_of(const PlayerState *h, float *x, float *z) { *x = -sinf(h->yaw * DEG2RAD); *z = -cosf(h->yaw * DEG2RAD); }

/* the pack's own numbers: a weapon at its level, under the power-ups */
static int powered(const BigoRun *r, int v) { return pct(v, bigo_generator_damage_pct(r->part[BIGO_PART_GENERATOR])); }
static int laser_level(const BigoRun *r) { return r->part[BIGO_PART_LASER] > 0 ? r->part[BIGO_PART_LASER] : 1; }
static int weapon_damage(const BigoRun *r, int w) { return powered(r, bigo_weapon_damage(w, w ? r->part[w] : laser_level(r))); }
static int weapon_cooldown(const BigoRun *r, int w) {
    return pct(bigo_weapon_cooldown_ms(w, w ? r->part[w] : laser_level(r)), bigo_amplifier_cooldown_pct(r->part[BIGO_PART_AMPLIFIER]));
}
static float weapon_range(const BigoRun *r, int w) { return (float)pct(bigo_weapon_range(w), bigo_titanium_range_pct(r->part[BIGO_PART_TITANIUM])); }

/* one pulse: `beams` nearest within range, one each. 1 if it found any */
static int fire_laser(BigoRun *r, ServerState *s, int beams, float range, int amount, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    int taken[MAX_CLIENTS], hit = 0;
    for (; hit < beams && hit < MAX_CLIENTS; hit++) {
        int best = -1;
        float bd = range * range;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!is_enemy(s, i)) continue;
            int dup = 0;
            for (int k = 0; k < hit; k++) dup |= taken[k] == i;
            float d = dist2(&s->players[i], h->x, h->z);
            if (!dup && d < bd) { bd = d; best = i; }
        }
        if (best < 0) break;
        taken[hit] = best;
        fx(r, BIGO_FX_LASER, h->x, h->y + HU(5.0f), h->z, s->players[best].x, chest(r, s, best), s->players[best].z, 0, now_ms, 140u);
    }
    for (int k = 0; k < hit; k++) hurt(r, s, taken[k], amount, now_ms);
    if (hit) r->shots[BIGO_SHOT_LASER]++;
    return hit > 0;
}

/* everything within rad of (x,z) takes it, half outside the inner half; never you. Throws them if push > 0 */
static int blast(BigoRun *r, ServerState *s, float x, float z, float rad, int amount, float push, unsigned now_ms) {
    int n = 0;
    for (int j = 1; j < MAX_CLIENTS; j++) {
        if (!bigo_run_target_kind(s, j)) continue;   /* it does not care who is there */
        PlayerState *p = &s->players[j];
        float d2 = dist2(p, x, z);
        if (d2 > rad * rad || p->in_vehicle) continue;
        if (push > 0.0f) {
            float d = sqrtf(d2) + 0.01f;
            p->vx = (p->x - x) / d * push; p->vz = (p->z - z) / d * push; p->vy = 0.3f;
        }
        hurt(r, s, j, d2 < rad * rad * 0.25f ? amount : pct(amount, bigo_shell_splash_pct()), now_ms);
        n++;
    }
    return n;
}

/* the enemy nearest your line of aim, within range and this many metres of the line; -1 none */
static int on_aim(const ServerState *s, float range, float wide) {
    const PlayerState *h = &s->players[0];
    float ax, az, bd = 1e9f; int best = -1;
    aim_of(h, &ax, &az);
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (!is_enemy(s, i)) continue;
        float px = s->players[i].x - h->x, pz = s->players[i].z - h->z, a = px * ax + pz * az, off = fabsf(px * az - pz * ax);
        if (a < 0.0f || a > range || off > wide + a * 0.12f) continue;
        if (a + off * 4.0f < bd) { bd = a + off * 4.0f; best = i; }
    }
    return best;
}

/* LAST ROUND: the shell, at what you aim at (or 40 m down your aim) */
static void fire_shell(BigoRun *r, ServerState *s, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    float ax, az, x, z, y = h->y;
    int t = on_aim(s, (float)bigo_shell_range(), 8.0f);
    aim_of(h, &ax, &az);
    x = h->x + ax * 40.0f; z = h->z + az * 40.0f;
    if (t >= 0) { x = s->players[t].x; z = s->players[t].z; y = s->players[t].y; }
    float rad = (float)bigo_shell_radius();
    fx(r, BIGO_FX_SHELL, h->x, h->y + HU(5.0f), h->z, x, y + 1.0f, z, rad, now_ms, 450u);
    if (blast(r, s, x, z, rad, powered(r, bigo_shell_damage(r->level)), 0.4f, now_ms)) r->shots[BIGO_SHOT_SHELL]++;
    r->card_used[BIGO_CARD_LAST_ROUND]++;
}

/* a slug from you along (ax, az), a unit heading, carrying on through each it meets. How many it met */
static int slug(BigoRun *r, ServerState *s, float ax, float az, float range, float wd, int amount, int carry_pct, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    int order[MAX_CLIENTS], n = 0;
    float along[MAX_CLIENTS];
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (!bigo_run_target_kind(s, i)) continue;   /* it does not care who is in the line */
        float px = s->players[i].x - h->x, pz = s->players[i].z - h->z, a = px * ax + pz * az;
        if (a < 0.0f || a > range || fabsf(px * az - pz * ax) > wd) continue;
        int k = n++;
        while (k > 0 && along[k - 1] > a) { along[k] = along[k - 1]; order[k] = order[k - 1]; k--; }
        along[k] = a; order[k] = i;
    }
    float carry = (float)amount, keep = (float)carry_pct / 100.0f;
    for (int k = 0; k < n && carry >= 1.0f; k++) { hurt(r, s, order[k], (int)carry, now_ms); carry *= keep; }
    fx(r, BIGO_FX_RAIL, h->x, h->y + HU(5.0f), h->z, h->x + ax * range, h->y + HU(5.0f), h->z + az * range, 0, now_ms, 260u);
    if (n) r->shots[BIGO_SHOT_SLUG]++;
    return n;
}

/* DEADEYE: the slug, down your aim */
static void fire_slug(BigoRun *r, ServerState *s, unsigned now_ms) {
    float ax, az;
    aim_of(&s->players[0], &ax, &az);
    slug(r, s, ax, az, (float)bigo_slug_range(), (float)bigo_slug_width(), powered(r, bigo_slug_damage(r->level)), bigo_slug_carry_pct(), now_ms);
    r->card_used[BIGO_CARD_DEADEYE]++;
}

/* the RAILGUN: a slug through the nearest and all behind it */
static void fire_rail(BigoRun *r, ServerState *s, float range, unsigned now_ms) {
    const PlayerState *h = &s->players[0];
    int best = -1;
    float bd = range * range;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (!is_enemy(s, i)) continue;
        float d = dist2(&s->players[i], h->x, h->z);
        if (d < bd) { bd = d; best = i; }
    }
    if (best < 0 || bd < 0.0001f) return;
    float d = sqrtf(bd);
    slug(r, s, (s->players[best].x - h->x) / d, (s->players[best].z - h->z) / d, range, (float)bigo_rail_width(),
         weapon_damage(r, BIGO_PART_RAIL), bigo_rail_carry_pct(), now_ms);
}

/* the SIEGE CANNON: one shell (two from level 5) into the thickest crowds */
static void fire_cannon(BigoRun *r, ServerState *s, float range, unsigned now_ms) {
    const PlayerState *h = &s->players[0];
    float rad = (float)bigo_cannon_radius(r->part[BIGO_PART_CANNON]), ax = 0.0f, az = 0.0f;
    for (int sh = 0; sh < bigo_cannon_shells(r->part[BIGO_PART_CANNON]); sh++) {
        int best = -1, best_n = 0;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!is_enemy(s, i) || dist2(h, s->players[i].x, s->players[i].z) > range * range) continue;
            if (sh && dist2(&s->players[i], ax, az) < rad * rad) continue;
            int c = 0;
            for (int j = 1; j < MAX_CLIENTS; j++) c += is_enemy(s, j) && dist2(&s->players[j], s->players[i].x, s->players[i].z) < rad * rad;
            if (c > best_n) { best_n = c; best = i; }
        }
        if (best < 0) return;
        ax = s->players[best].x; az = s->players[best].z;
        fx(r, BIGO_FX_SHELL, h->x, h->y + HU(5.0f), h->z, ax, s->players[best].y + 1.0f, az, rad, now_ms, 450u);
        if (blast(r, s, ax, az, rad, weapon_damage(r, BIGO_PART_CANNON), 0.0f, now_ms)) r->shots[BIGO_SHOT_SHELL]++;
    }
}

/* you shoot, the pack shoots (founder: "it should fire when you do"); at the wheel your hands are full and it fires alone */
static int pack_triggered(const ServerState *s) {
    const PlayerState *h = &s->players[0];
    if (bigo_cars_driven(s) >= 0) return 1;
    return h->state != STATE_DEAD && ((h->in_shoot && h->reload_timer == 0) || h->is_shooting >= 5);
}

static void pack_tick(BigoRun *r, ServerState *s, unsigned now_ms, float dt) {
    PlayerState *h = &s->players[0];
    int driving = bigo_cars_driven(s) >= 0, trigger = pack_triggered(s), fight = driving ? -1 : bigo_run_fight_card(r);
    int w = h->current_weapon, ammo = w >= 0 && w < MAX_WEAPONS ? h->ammo[w] : 0;
    int shot = !driving && h->is_shooting >= 5 && r->was_shooting < 5;                    /* a bullet left the gun this frame */
    int last = shot && w == r->last_weapon && r->last_ammo == 1 && ammo == 0;             /* ...and it was the last one */
    r->was_shooting = h->is_shooting; r->last_weapon = w; r->last_ammo = ammo;

    /* COLD BLOOD: hold your fire and the next shot is an ambush */
    if (HAS(COLD_BLOOD)) {
        if (trigger || driving) {
            if (r->ambush && !driving) {
                fire_laser(r, s, bigo_ambush_beams(), weapon_range(r, 0), pct(weapon_damage(r, 0), bigo_ambush_damage_pct()), now_ms);
                r->card_used[BIGO_CARD_COLD_BLOOD]++;
            }
            if (!driving) witness_ai_alert_horde(s, 0, (float)bigo_cold_noise_m(), now_ms + (unsigned)bigo_pack_noise_lock_ms(), now_ms);
            r->ambush = 0; r->held_ms = now_ms;
        } else if (!r->ambush && now_ms - r->held_ms >= (unsigned)bigo_cold_ms()) { r->ambush = 1; toast(r, now_ms, "AMBUSH READY"); }
    } else r->ambush = 0;

    if (speed_of(h) < 0.08f && !driving) r->still_ms += dt * 1000.0f; else r->still_ms = 0.0f;
    if (HAS(METEOR) && r->airborne && !driving) return;   /* the price of the Meteor */

    if (fight == BIGO_CARD_LAST_ROUND && last) fire_shell(r, s, now_ms);
    if (fight == BIGO_CARD_DEADEYE && shot && r->still_ms >= (float)bigo_still_ms()) { fire_slug(r, s, now_ms); r->still_ms = 0.0f; }
    if (!trigger) return;
    if (HAS(PUBLIC_ENEMY) && r->men_on > 0 && now_ms >= r->next_public_ms) {
        if (fire_laser(r, s, bigo_public_beams(r->men_on), weapon_range(r, 0), weapon_damage(r, 0), now_ms)) r->card_used[BIGO_CARD_PUBLIC_ENEMY]++;
        r->next_public_ms = now_ms + (unsigned)weapon_cooldown(r, 0);
    }
    if (fight == BIGO_CARD_SHARK && speed_of(h) * 112.5f < (float)bigo_shark_kmh()) return;
    if (fight == BIGO_CARD_DEADEYE && speed_of(h) >= 0.08f) return;
    /* each weapon on its own clock */
    for (int wp = 0; wp < BIGO_WEAPONS; wp++) {
        if (!r->part[wp] || now_ms < r->next_fire_ms[wp]) continue;
        if (wp == BIGO_PART_LASER && (fight == BIGO_CARD_LAST_ROUND || fight == BIGO_CARD_DEADEYE)) continue;   /* the price: no laser */
        if (now_ms - r->next_fire_ms[wp] > 100u) r->next_fire_ms[wp] = now_ms;   /* it sat ready: one shot, not two */
        int cd = weapon_cooldown(r, wp);
        float range = weapon_range(r, wp);
        if (fight == BIGO_CARD_SHARK) { cd = pct(cd, bigo_shark_cooldown_pct()); r->card_used[fight]++; }
        if (fight == BIGO_CARD_BUTCHER) { cd = pct(cd, bigo_butcher_cooldown_pct()); range = (float)bigo_butcher_range(); }
        if (wp == BIGO_PART_LASER) fire_laser(r, s, bigo_laser_beams(r->part[wp]), range, weapon_damage(r, wp), now_ms);
        else if (wp == BIGO_PART_RAIL) fire_rail(r, s, range, now_ms);
        else fire_cannon(r, s, range, now_ms);
        r->next_fire_ms[wp] += (unsigned)cd;
        if (r->next_fire_ms[wp] < now_ms) r->next_fire_ms[wp] = now_ms + (unsigned)cd;
    }
}

/* ---- the SURVIVE and CITY cards that live on your body ------------------------------------------------------------- */
static void push_away(BigoRun *r, ServerState *s, float rad, int amount, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    blast(r, s, h->x, h->z, rad, amount, 1.1f, now_ms);
    fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, rad, now_ms, 500u);
}

static void body_tick(BigoRun *r, ServerState *s, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    int driving = bigo_cars_driven(s) >= 0;
    if (h->state == STATE_DEAD) return;
    if (HAS(BREAKER)) {   /* bait them, break, blast; kills bring it back */
        if (r->shield_was > 0 && h->shield <= 0) {
            push_away(r, s, (float)bigo_breaker_radius(), powered(r, bigo_breaker_damage(r->level)), now_ms);
            r->breaker_kills = 0;
            r->card_used[BIGO_CARD_BREAKER]++;
        }
        if (h->shield < 100 && r->breaker_kills >= bigo_breaker_kills()) { witness_ai_fill_hero_shield(s, now_ms); r->breaker_kills = 0; toast(r, now_ms, "SHIELD BACK"); }
        else witness_ai_hold_hero_shield(s, now_ms);   /* it does not recharge */
    }
    r->shield_was = h->shield;
    if (HAS(GETAWAY)) {
        if (h->in_vehicle || h->health <= bigo_getaway_bleed_floor()) r->bleed_ms = now_ms;
        else if (now_ms - r->bleed_ms >= (unsigned)bigo_getaway_bleed_ms()) { h->health--; r->bleed_ms = now_ms; }
    }
    /* METEOR: the highest you were since you left the ground */
    if (driving || h->in_vehicle || h->on_ground) {
        float fall = r->air_peak - h->y;
        if (r->airborne && !h->in_vehicle && HAS(METEOR) && fall >= (float)bigo_meteor_min_fall()) {
            float rad = (float)bigo_meteor_radius((int)fall);
            fx(r, BIGO_FX_SHELL, h->x, h->y + 6.0f, h->z, h->x, h->y + 1.0f, h->z, rad, now_ms, 450u);
            blast(r, s, h->x, h->z, rad, powered(r, bigo_meteor_damage((int)fall, r->level)), 0.6f, now_ms);
            r->card_used[BIGO_CARD_METEOR]++;
        }
        r->airborne = 0; r->air_peak = h->y;
    } else { if (!r->airborne || h->y > r->air_peak) r->air_peak = h->y; r->airborne = 1; }
    if (h->health > r->max_hp) h->health = r->max_hp;
}

/* ---- the strains and the harvest -------------------------------------------------------------------------------------- */
static int g_strain_secs;
static int strain_roll(unsigned seed) {
    unsigned a = h32(seed), b = h32(a ^ 0x5bd1e995u);
    if ((int)(a % 100u) >= bigo_strain_share(g_strain_secs)) return 0;
    int total = 0;
    for (int k = 1; k < BIGO_STRAINS; k++) total += bigo_strain_weight(k, g_strain_secs);
    int pick = total > 0 ? (int)(b % (unsigned)total) : -1;
    for (int k = 1; k < BIGO_STRAINS && pick >= 0; k++) if ((pick -= bigo_strain_weight(k, g_strain_secs)) < 0) return k;
    return 0;
}
static void strains_on(int secs) {
    static WitnessStrain t[BIGO_STRAINS];
    g_strain_secs = secs;
    for (int k = 0; k < BIGO_STRAINS; k++)
        t[k] = (WitnessStrain){ bigo_strain_hp_pct(k), bigo_strain_speed_pct(k), bigo_strain_bite_pct(k), bigo_strain_size_pct(k), k == BIGO_STRAIN_CLIMBER };
    witness_ai_set_strains(t, BIGO_STRAINS, strain_roll);
}
const char *bigo_run_strain_name(int k) {
    static const char *const n[BIGO_STRAINS] = { "-", "FROST", "ROT", "JITTER", "TITAN", "CLIMBER" };
    return k > 0 && k < BIGO_STRAINS ? n[k] : "-";
}
const char *bigo_run_splice_text(int k) {
    static const char *const n[BIGO_STRAINS] = { "", "YOUR PACK FREEZES THEM", "YOUR PACK ROTS THEM", "YOU RUN FASTER",
        "THERE IS MORE OF YOU", "HOLD JUMP AT A WALL: CLIMB" };
    return k > 0 && k < BIGO_STRAINS ? n[k] : "";
}
const char *bigo_run_strain_text(int k) {
    static const char *const n[BIGO_STRAINS] = { "", "ITS BITE SLOWS YOU", "ITS BITE GOES ON HURTING", "FAST, AND THIN: ONE HIT",
        "FOUR TIMES THE BODY, TWICE THE BITE", "IT CLIMBS WALLS AND NEVER LOSES YOU" };
    return k > 0 && k < BIGO_STRAINS ? n[k] : "";
}
const char *bigo_run_strain_look(int k) {
    static const char *const n[BIGO_STRAINS] = { "", "BLUE, ICE ON ITS BACK", "GREEN AND SWOLLEN", "YELLOW, LEAN, ON THE RUN",
        "ORANGE, HUGE", "RED, LONG ARMS AND CLAWS" };
    return k > 0 && k < BIGO_STRAINS ? n[k] : "";
}
int bigo_run_dna_need(const BigoRun *r, int k) {
    return k > 0 && k < BIGO_STRAINS && r->spliced[k] < bigo_dna_max() ? bigo_dna_need(r->spliced[k]) : 0;
}
void bigo_run_strand(BigoRun *r, float x, float y, float z, int strain, unsigned now_ms) {
    int best = 0;
    for (int k = 0; k < BIGO_STRANDS_MAX; k++) {
        if (!r->strands[k].strain) { best = k; break; }
        if (r->strands[k].until_ms < r->strands[best].until_ms) best = k;   /* full: the oldest goes */
    }
    r->strands[best] = (BigoStrand){ strain, x, y, z, now_ms + (unsigned)bigo_dna_life_ms() };
}
static void harvest(BigoRun *r, int k, unsigned now_ms) {
    char msg[96];
    r->harvested[k]++;
    int need = bigo_run_dna_need(r, k);
    if (!need) return;
    if (++r->dna[k] < need) {
        snprintf(msg, sizeof msg, "%s DNA %d OF %d: %s", bigo_run_strain_name(k), r->dna[k], need, bigo_run_splice_text(k));
        toast(r, now_ms, msg);
        return;
    }
    r->dna[k] = 0;
    r->spliced[k]++;
    if (k == BIGO_STRAIN_TITAN) r->max_hp += bigo_splice_health();
    snprintf(msg, sizeof msg, "%s SPLICED: %s", bigo_run_strain_name(k), bigo_run_splice_text(k));
    toast(r, now_ms, msg);
}

static void strains_tick(BigoRun *r, ServerState *s, unsigned now_ms, float dt, int beat) {
    PlayerState *h = &s->players[0];
    int driving = h->in_vehicle;
    /* their bites, on you */
    if (witness_ai_take_strain_bites(BIGO_STRAIN_FROST)) {
        if (now_ms >= r->frost_until_ms) toast(r, now_ms, "A FROST ZOMBIE BIT YOU: YOU ARE SLOW");
        r->frost_until_ms = now_ms + (unsigned)bigo_frost_ms();
    }
    if (witness_ai_take_strain_bites(BIGO_STRAIN_ROT)) {
        if (now_ms >= r->rot_until_ms) { r->rot_ms = now_ms; toast(r, now_ms, "A ROT ZOMBIE BIT YOU: IT GOES ON HURTING"); }
        r->rot_until_ms = now_ms + (unsigned)bigo_rot_ms();
    }
    if (h->state != STATE_DEAD && now_ms < r->rot_until_ms && now_ms - r->rot_ms >= (unsigned)bigo_rot_tick_ms()) {
        r->rot_ms = now_ms;
        if (--h->health <= 0) { h->health = 0; h->state = STATE_DEAD; }
        r->hero_hp_last = h->health;
    }
    /* you, slower or faster: this frame's stride, longer or shorter */
    if (!driving && h->state != STATE_DEAD) {
        float k = (float)(100 + bigo_splice_speed_pct(r->spliced[BIGO_STRAIN_JITTER])) / 100.0f;
        if (now_ms < r->frost_until_ms) k *= 1.0f - (float)bigo_frost_slow_pct() / 100.0f;
        k *= bigo_hound_grip(r, now_ms);      /* a dog has you by the leg */
        k *= bigo_raptor_grip(r, now_ms);     /* or something heavier is on you */
        float mx = h->x - r->hx, mz = h->z - r->hz;
        if (k != 1.0f && (mx != 0.0f || mz != 0.0f) && mx * mx + mz * mz < 4.0f) {
            float len = sqrtf(mx * mx + mz * mz), yaw = atan2f(mx, mz) * 57.29578f;
            if (k < 1.0f || !witness_ai_wall_ahead(h, yaw, 1.6f + len * (k - 1.0f))) { h->x += mx * (k - 1.0f); h->z += mz * (k - 1.0f); }
        }
        /* the CLIMBER in you */
        if (h->on_ground) r->climbed_ms = 0.0f;
        else if (r->spliced[BIGO_STRAIN_CLIMBER] && h->in_jump && r->climbed_ms < (float)bigo_splice_climb_ms(r->spliced[BIGO_STRAIN_CLIMBER]) &&
                 witness_ai_wall_ahead(h, h->yaw + 180.0f, 2.2f)) { h->vy = 0.4f; r->climbed_ms += dt * 1000.0f; }
    }
    r->hx = h->x; r->hz = h->z;
    /* yours, on them */
    float keep = 1.0f - (float)bigo_splice_frost_pct(r->spliced[BIGO_STRAIN_FROST]) / 100.0f;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        if (!is_enemy(s, i)) { r->z_frost_ms[i] = r->z_rot_ms[i] = r->z_chill_ms[i] = r->z_brood_bit_ms[i] = r->z_brood_frost_ms[i] = r->z_brood_rot_ms[i] = 0; continue; }
        PlayerState *zp = &s->players[i];
        float k = now_ms < r->z_frost_ms[i] ? keep : 1.0f;
        if (now_ms < r->z_chill_ms[i]) k *= 1.0f - (float)bigo_cryo_slow_pct(r->part[BIGO_PART_CRYO]) / 100.0f;
        if (now_ms < r->z_brood_frost_ms[i]) k *= 1.0f - (float)bigo_frost_slow_pct() / 100.0f;   /* what a FROST bite does to you, it does to them */
        if (k < 1.0f && !zp->in_vehicle && (r->alive[i] || r->person[i])) {
            float mx = zp->x - r->last_x[i], mz = zp->z - r->last_z[i];
            if (mx * mx + mz * mz < 64.0f) { zp->x = r->last_x[i] + mx * k; zp->z = r->last_z[i] + mz * k; }
        }
        int g = witness_ai_zombie_strain(i);   /* the first of its kind you meet: the HUD says what it is */
        if (g > 0 && g < BIGO_STRAINS && !r->strain_seen_ms[g] && dist2(zp, h->x, h->z) < 55.0f * 55.0f &&
            (!r->seen_strain || now_ms - r->strain_seen_ms[r->seen_strain] > 5000u) && witness_ai_clear_between(h, zp)) {
            r->strain_seen_ms[g] = now_ms; r->seen_strain = g;
        }
        if (beat && now_ms < r->z_brood_rot_ms[i]) bigo_run_hit(r, s, i, bigo_brood_rot(r->level), now_ms);
        if (beat && now_ms < r->z_rot_ms[i]) bigo_run_hit(r, s, i, bigo_splice_rot(r->spliced[BIGO_STRAIN_ROT], r->level), now_ms);
    }
    /* the harvest */
    float reach = (float)bigo_dna_reach_dm(driving) / 10.0f;
    for (int k = 0; k < BIGO_STRANDS_MAX; k++) {
        BigoStrand *t = &r->strands[k];
        if (!t->strain) continue;
        float dx = t->x - h->x, dz = t->z - h->z;
        if (now_ms >= t->until_ms) t->strain = 0;
        else if (h->state != STATE_DEAD && dx * dx + dz * dz < reach * reach && fabsf(t->y - h->y) < 8.0f) {
            fx(r, BIGO_FX_PICKUP, t->x, t->y, t->z, t->x, t->y + 12.0f, t->z, 1.0f, now_ms, 400u);
            harvest(r, t->strain, now_ms);
            t->strain = 0;
        }
    }
}

/* ---- your zombies: the Gravedigger's -------------------------------------------------------------------------------- */
static BigoClone *ally_slot(BigoRun *r) {
    for (int k = 0; k < BIGO_CLONES_MAX; k++) if (!r->clones[k].active) return &r->clones[k];
    return NULL;
}
static int allies_of(const BigoRun *r, int kind) {   /* kind -1 = all of them */
    int n = 0;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) n += r->clones[k].active && (kind < 0 || r->clones[k].kind == kind);
    return n;
}
int bigo_run_raise(BigoRun *r, int kind, int strain, float x, float y, float z, unsigned now_ms) {
    BigoClone *c = ally_slot(r);
    if (!c) return 0;
    memset(c, 0, sizeof *c);
    r->c_down_ms[c - r->clones] = 0;
    c->active = 1; c->kind = kind; c->strain = strain; c->power = kind == BIGO_ALLY_BROOD ? bigo_brood_power_pct(r->harvested[strain]) : 100;
    c->x = x; c->y = y; c->z = z;
    c->max_hp = c->hp = kind == BIGO_ALLY_VAT ? bigo_clone_hp() : kind == BIGO_ALLY_RISEN ? bigo_crypt_hp() :
        kind == BIGO_ALLY_BROOD ? pct(pct(bigo_brood_hp(), bigo_strain_hp_pct(strain)), c->power) : bigo_ally_hp();
    c->until_ms = kind == BIGO_ALLY_RISEN ? now_ms + (unsigned)bigo_crypt_life_ms() : 0u;
    c->born_ms = now_ms;
    c->target = -1;
    return 1;
}
static void ally_spawn(BigoRun *r, int kind, float x, float y, float z, unsigned now_ms) { bigo_run_raise(r, kind, 0, x, y, z, now_ms); }

static void ally_fall(BigoRun *r, BigoClone *c, unsigned now_ms) {
    fx(r, BIGO_FX_RISE, c->x, c->y, c->z, c->x, c->y + 6.0f, c->z, 2.0f, now_ms, 500u);
    if (c->kind == BIGO_ALLY_VAT) r->vat_regrow_ms = now_ms + (unsigned)bigo_clone_regrow_ms();
    c->active = 0;
}

/* the vat keeps as many clones as its level, regrowing a fallen one after a while */
static void clones_grow(BigoRun *r, const PlayerState *h, unsigned now_ms) {
    int want = bigo_clone_count(r->part[BIGO_PART_CLONE_VAT]), have = allies_of(r, BIGO_ALLY_VAT);
    if (have >= want) { r->vat_regrow_ms = 0; return; }
    if (r->vat_regrow_ms && now_ms < r->vat_regrow_ms) return;
    for (; have < want; have++) ally_spawn(r, BIGO_ALLY_VAT, h->x + 3.0f + (float)have, h->y, h->z, now_ms);
    r->vat_regrow_ms = 0;
}

/* follow the hero, go for what the hero shoots at, else for what comes within reach of the hero, bite; once a second the horde and the bugs bite back */
static void clones_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms, float dt, int beat) {
    PlayerState *h = &s->players[0];
    float reach_all = (float)bigo_ally_reach(), speed_all = (float)bigo_ally_speed();
    if (HAS(GRAVEDIGGER) && pack_triggered(s) && bigo_cars_driven(s) < 0) {   /* your aim is their order */
        int t = on_aim(s, 110.0f, 5.0f);
        if (t >= 0) { r->mark = t; r->mark_until_ms = now_ms + 4000u; }
    }
    if (r->mark && (now_ms >= r->mark_until_ms || !is_enemy(s, r->mark))) r->mark = 0;
    int n_ally = 0;
    for (int k = 0; k < BIGO_CLONES_MAX; k++) {
        BigoClone *c = &r->clones[k];
        if (!c->active) continue;
        if (c->until_ms && now_ms >= c->until_ms) { ally_fall(r, c, now_ms); continue; }   /* the Crypt's crumble */
        if (c->hp <= 0) { ally_fall(r, c, now_ms); continue; }   /* a foot came down on it (bigo_rig.c) */
        if (now_ms < c->held_ms) continue;   /* in somebody's hands, in the air, or on its back (bigo_throw.c) */
        if (bigo_duck_drives(r, city, k, now_ms, dt)) continue;   /* THE DUCK has quacked */
        int me = n_ally++;
        float reach = reach_all * (float)bigo_brood_reach_pct(c->strain) / 100.0f, speed = speed_all * (float)bigo_strain_speed_pct(c->strain) / 100.0f;
        float hx = c->x - h->x, hz = c->z - h->z;
        if (hx * hx + hz * hz > 130.0f * 130.0f && bigo_sea_dry(city, h->x + 4.0f, h->z)) {   /* left behind (a terrace, a rebuild): back to your side. (Not while you are out at sea: when you land) */
            c->x = h->x + 4.0f; c->z = h->z; c->y = h->y; c->target = -1;
        }
        float d;
        if (c->kind == BIGO_ALLY_BROOD) d = bigo_horde_step(r, s, city, k, now_ms, dt);   /* your horde minds itself */
        else {
        if (r->mark) c->target = r->mark;   /* every one of yours, whoever raised it */
        else if (c->target >= 0 && (!is_enemy(s, c->target) || c->target == r->heli.slot || dist2(&s->players[c->target], h->x, h->z) > reach * reach))
            c->target = -1;
        if (c->target < 0) {   /* the nearest enemy to this one within reach of the hero, spreading out over them */
            float bd = 1e9f;
            for (int i = 1; i < MAX_CLIENTS; i++) {
                if (!is_enemy(s, i) || i == r->heli.slot || dist2(&s->players[i], h->x, h->z) > reach * reach) continue;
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
        float dx = tx - c->x, dz = tz - c->z;
        d = sqrtf(dx * dx + dz * dz);
        if (d > stop) {
            float step = speed * dt;
            if (step > d - stop) step = d - stop;
            c->x += dx / d * step; c->z += dz / d * step;
            c->yaw = atan2f(dx, dz) * (180.0f / 3.14159f);
        }
        }
        float sy;
        c->y = (city && bigo_city_floor_y(city, c->x, c->z, c->y, &sy)) ? sy : h->y;
        if (c->target >= 0 && d <= 4.0f && now_ms >= c->next_bite_ms) {
            PlayerState *zp = &s->players[c->target];
            fx(r, BIGO_FX_BITE, c->x, c->y + HUMANOID_CHEST, c->z, zp->x, zp->y + HUMANOID_CHEST, zp->z, 0, now_ms, 220u);
            hurt(r, s, c->target, powered(r, c->kind == BIGO_ALLY_VAT ? bigo_clone_bite(r->part[BIGO_PART_CLONE_VAT]) :
                 c->kind == BIGO_ALLY_RISEN ? bigo_crypt_bite(r->part[BIGO_PART_CRYPT]) :
                 c->kind == BIGO_ALLY_BROOD ? pct(pct(bigo_brood_bite(r->level), bigo_strain_bite_pct(c->strain)), c->power) : bigo_ally_bite(r->level)), now_ms);
            if (c->kind == BIGO_ALLY_BROOD) r->z_brood_bit_ms[c->target] = now_ms;
            if (c->strain == BIGO_STRAIN_FROST) r->z_brood_frost_ms[c->target] = now_ms + (unsigned)bigo_frost_ms();
            if (c->strain == BIGO_STRAIN_ROT) r->z_brood_rot_ms[c->target] = now_ms + (unsigned)bigo_rot_ms();
            r->clone_bites++;
            c->next_bite_ms = now_ms + (unsigned)bigo_ally_bite_ms();
        }
        if (beat) {   /* bitten back */
            int took = 0;
            for (int i = 1; i < MAX_CLIENTS; i++) {
                int ek = enemy_kind(s, i);
                if (!ek) continue;
                float ed = dist2(&s->players[i], c->x, c->z);
                if (ek == 1 && ed < (c->kind == BIGO_ALLY_BROOD ? 6.5f * 6.5f : 3.0f * 3.0f)) took += bigo_ally_chew();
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
    unsigned secs = (unsigned)bigo_run_secs(r, now_ms);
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
    if (r->story.on && !bigo_story_has(r, s, BIGO_HAS_BUGS)) return;
    if (secs >= (unsigned)bigo_bug_start_s() && live < (r->story.on ? story_bugs_most(r->story.day) : bigo_bug_max((int)secs)) && now_ms >= r->next_bug_ms) {
        bug_spawn(r, s, city, now_ms);
        r->next_bug_ms = now_ms + (unsigned)bigo_bug_gap_ms();
    }
}

/* one part into the offer, by the PARENA weights, not one already in it. 0 = there is none left to give */
static int offer_part(BigoRun *r, unsigned salt) {
    int weights[BIGO_PART_COUNT], total = 0;
    for (int p = 0; p < BIGO_PART_COUNT; p++) {
        weights[p] = bigo_part_weight(p, r->level, r->part[p]);
        for (int k = 0; k < r->choice_count; k++) if (r->choices[k] == BIGO_CHOICE_PART(p)) weights[p] = 0;
        total += weights[p];
    }
    if (total <= 0 || r->choice_count >= BIGO_OFFERS) return 0;
    int pick = (int)(h32(r->seed ^ salt ^ (unsigned)(r->choice_count * 7919 + r->level * 104729)) % (unsigned)total), p = 0;
    while (pick >= weights[p]) pick -= weights[p++];
    r->choices[r->choice_count++] = BIGO_CHOICE_PART(p);
    return 1;
}
/* powers you do not hold (for FIGHT: other than the one you hold), up to `most`, each of another kind while the kinds last */
static void offer_cards(BigoRun *r, int most, unsigned salt) {
    unsigned char shown[BIGO_CARD_COUNT];
    int left = 0, kinds = 0;
    memcpy(shown, r->have, sizeof shown);
    for (int c = 0; c < BIGO_CARD_COUNT; c++) left += !r->have[c] && (bigo_card_kind(c) != 0 || bigo_run_fight_card(r) < 0);
    if (!left) return;   /* nothing but swaps to offer: not worth stopping the city for */
    for (int n = 0; n < most && r->choice_count < BIGO_OFFERS; n++) {
        int pool[BIGO_CARD_COUNT], m = 0;
        for (int c = 0; c < BIGO_CARD_COUNT; c++) if (!shown[c] && !(kinds >> bigo_card_kind(c) & 1)) pool[m++] = c;
        if (!m) for (int c = 0; c < BIGO_CARD_COUNT; c++) if (!shown[c]) pool[m++] = c;
        if (!m) return;
        int c = pool[h32(r->seed ^ salt ^ (unsigned)(n * 7919 + 31337 + r->level * 104729)) % (unsigned)m];
        shown[c] = 1; kinds |= 1 << bigo_card_kind(c);
        r->choices[r->choice_count++] = c;
    }
}

/* from: 0 a level, 1 a shrine, 2 a scientist's notes, 3 BIG RIG's scrap */
static void open_offer(BigoRun *r, int from, unsigned now_ms) {
    unsigned salt = (unsigned)now_ms * 31u + (unsigned)from;
    r->choice_count = 0;
    for (int k = 0; k < BIGO_OFFERS; k++) r->choices[k] = -1;
    r->offer_powers = bigo_offer_powers(r->level + 1, from == 3 ? 2 : from);
    if (r->offer_powers) offer_cards(r, 2, salt);
    if (!r->choice_count) r->offer_powers = 0;   /* you hold them all */
    while (offer_part(r, salt ^ 0x9e3779b9u) && !r->offer_powers) {}
    if (r->choice_count == 0) {   /* everything is yours: the level is paid in Flow instead */
        r->flow += 60;
        if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
        toast(r, now_ms, "+60 FLOW");
        return;
    }
    r->offer_from = from;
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
/* ...and, far more rarely, the rocket launcher. kind: the PARENA rule's */
static void maybe_launcher(BigoRun *r, int kind, float x, float y, float z, int who, unsigned now_ms) {
    if (r->launcher || r->launcher_drop.strain) return;
    if ((int)(h32(r->seed ^ 0x90C4E7u ^ (unsigned)who * 40503u ^ now_ms) % 1000u) >= bigo_launcher_drop_permille(kind)) return;
    r->launcher_drop = (BigoStrand){ 1, x, y, z, 0 };
    toast(r, now_ms, "A ROCKET LAUNCHER DROPPED");
}
static void take_launcher(BigoRun *r, ServerState *s, unsigned now_ms) {
    r->launcher = 1;
    r->launcher_drop.strain = 0;
    s->players[0].ammo[WPN_MISSILE] = WPN_STATS[WPN_MISSILE].ammo_max;
    r->jet_fuel = (float)bigo_jet_fuel();
    toast(r, now_ms, "ROCKET LAUNCHER: PRESS 0. RIGHT CLICK: JETS");
}

/* ---- the launcher's jets: held, they lift you while the tank lasts; it fills with your feet on the ground --------------- */
float bigo_run_jet_left(const BigoRun *r) { return r->jet_fuel / (float)bigo_jet_fuel(); }
/* By the physics step (16 ms), not the clock: gravity is, and after a slow frame the steps come a millisecond apart. */
static void jets(BigoRun *r, PlayerState *h) {
    const float ms = 16.0f;
    float full = (float)bigo_jet_fuel();
    int want = r->jet_want && r->launcher && h->current_weapon == WPN_MISSILE && !h->in_vehicle && h->state != STATE_DEAD;
    r->jet_on = want && r->jet_fuel > 0.0f;
    if (r->jet_on) {
        float cap = (float)bigo_jet_climb() / 1000.0f;
        r->jet_fuel -= (float)bigo_jet_burn() * ms;
        if (r->jet_fuel < 0.0f) r->jet_fuel = 0.0f;
        if (h->on_ground && h->vy < (float)bigo_jet_kick() / 1000.0f) { h->vy = (float)bigo_jet_kick() / 1000.0f; h->y += 0.25f; }
        if (h->vy < cap) { h->vy += (float)bigo_jet_push() / 1000.0f; if (h->vy > cap) h->vy = cap; }
        h->on_ground = 0;
    } else {
        float fall = -(float)bigo_jet_fall() / 1000.0f;
        if (want && !h->on_ground && h->vy < fall) h->vy = fall;
        if (h->on_ground && r->jet_fuel < full) { r->jet_fuel += (float)bigo_jet_fill() * ms; if (r->jet_fuel > full) r->jet_fuel = full; }
    }
}

/* what the music should be doing (the host plays it, apps/lobby/src/bigo_music.c); once a second */
static void music(BigoRun *r, const ServerState *s, int secs) {
    const PlayerState *h = &s->players[0];
    float m = (float)bigo_music_near_m();
    int close_by = 0;
    for (int i = 1; i < MAX_CLIENTS; i++)
        if (is_enemy(s, i) && dist2(&s->players[i], h->x, h->z) < m * m) close_by++;
    if (!r->music_going && bigo_music_going(secs, close_by, r->kills, r->men_on)) r->music_going = 1;
    r->music_chase = bigo_music_chase(close_by, r->men_on, r->kills - r->music_kills);
    if (bigo_duck_fighting(&r->duck)) r->music_going = r->music_chase = 1;   /* he gets the drums */
    if (bigo_raptors_alive(&r->raptors) && r->raptors.phase >= RAPTORS_SET && r->raptors.phase != RAPTORS_ROAM) r->music_going = r->music_chase = 1;
    r->music_kills = r->kills;
}

void bigo_run_start(BigoRun *r, unsigned seed, unsigned now_ms, int best_score, BigoDamageFn damage) {
    memset(r, 0, sizeof *r);
    bigo_horde_forget();
    shield_packs_reset();
    r->seed = seed ? seed : 1u;
    r->start_ms = now_ms; r->now_ms = now_ms;
    r->best_score = best_score;
    r->damage = damage;
    r->ult = -1;
    r->hero_hp_last = -1;
    r->last_card = -1; r->last_ammo = -1; r->bomb_car = -1;
    r->part[BIGO_PART_LASER] = 1;            /* the starting kit: a Pulse Laser */
    r->last_part = BIGO_PART_LASER;
    r->max_hp = BIGO_HERO_MAX_HEALTH;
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
        r->held_ms = r->bleed_ms = now_ms;
        return 1;
    }
    if (r->phase != BIGO_PHASE_OFFER) return 0;
    int card = r->choices[k], part = bigo_run_choice_part(card);
    r->held_ms = r->bleed_ms = now_ms;
    if (part >= 0) {
        char msg[64];
        bigo_run_give_part(r, part, now_ms);
        if (r->part[part] > 1) snprintf(msg, sizeof msg, "%s LV %d", bigo_run_part_name(part), r->part[part]);
        else snprintf(msg, sizeof msg, "%s", bigo_run_part_name(part));
        toast(r, now_ms, msg);
    } else {
        bigo_run_give(r, card);
        toast(r, now_ms, bigo_run_card_name(card));
    }
    r->phase = BIGO_PHASE_PLAY;
    r->last_tick_ms = now_ms;
    if (r->pending_scrap > 0) { r->pending_scrap--; open_offer(r, 3, now_ms); }
    else if (r->pending_notes > 0) { r->pending_notes--; open_offer(r, 2, now_ms); }
    else if (r->pending_levels > 0) { r->pending_levels--; open_offer(r, 0, now_ms); }
    return 1;
}

/* XP and Flow for something you did, with what the Aether Ore and the Battery add (whole ones, the rest carried) */
static void pay(BigoRun *r, int xp, int flow) {
    if (r->story.on) return;                       /* there it is money (bigo_story.c) */
    r->xp_c += xp * bigo_aether_xp_pct(r->part[BIGO_PART_AETHER]);
    r->xp += r->xp_c / 100; r->xp_c %= 100;
    r->flow_c += flow * bigo_battery_flow_pct(r->part[BIGO_PART_BATTERY]);
    r->flow += r->flow_c / 100; r->flow_c %= 100;
    if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
}

void bigo_run_pay(BigoRun *r, int xp, int flow) { pay(r, xp, flow); }

/* ---- The Men: a hard enemy on the run's clock ----------------------------------------------------------------------- */
/* once a frame: send the next squad when it is time, hand the street its orders, count who fell */
static void men_tick(BigoRun *r, ServerState *s, const BigoCity *city, unsigned now_ms, float dt) {
    const PlayerState *h = &s->players[0];
    int secs = bigo_run_secs(r, now_ms), was = r->men_level;
    r->men_level = r->story.on ? r->story.stars : bigo_men_level(secs, HAS(PUBLIC_ENEMY));
    int guards = r->isles.at ? r->isles.guards : 0; if (guards && !r->story.on && r->men_level < 1) r->men_level = 1;      /* (an outpost of theirs: they shoot on sight, however early it is) */
    if (r->story.on && !r->men_level) r->men_due = r->men_squads = 0;          /* they have given up: the ones that are here go home */
    const int by_car = bigo_rides_on(r, city, now_ms);
    if (r->men_level > 0 && (!was || (now_ms >= r->next_men_ms && (!(r->story.on && r->story.blind) || r->men_silent)))) {      /* (STORY: nobody new while they have lost you, unless the last ones do not answer) */
        int squad = r->story.on ? story_men_squad(r->men_level) : bigo_men_squad(r->men_level, HAS(GRAVEDIGGER)), room = (r->story.on ? story_men_most(r->men_level) : bigo_men_max(r->men_level)) - (r->men_on - bigo_cars_hunters(r)) - r->men_due - bigo_rides_aboard(r); r->men_silent = 0;
        if (squad > room) squad = room;
        if (squad > 0) {
            r->men_due += squad;
            r->men_squads++;
            toast(r, now_ms, r->men_level >= 3 ? "A HIT SQUAD IS COMING FOR YOU" : r->men_squads == 1 ? "THE MEN HAVE COME TO SILENCE YOU" : "MORE OF THE MEN ARE COMING");
        }
        r->next_men_ms = now_ms + (unsigned)bigo_men_every_ms(r->men_level, HAS(PUBLIC_ENEMY));
    }
    if (r->men_level > 0 && HAS(PUBLIC_ENEMY)) {   /* taken between two squads: they do not wait out the old clock */
        unsigned most = now_ms + (unsigned)bigo_men_every_ms(r->men_level, 1);
        if (r->next_men_ms > most) r->next_men_ms = most;
    }

    for (int id; (id = witness_ai_poll_turned()) > 0; ) {      /* the bitten get up */
        r->z_down_ms[id] = now_ms + (unsigned)folk_rise_ms(); r->z_kx[id] = r->z_kz[id] = 0; r->turned++;
    }

    /* who fell since last frame by your hand (the AI's own kills are not yours), who is new, who was left far behind */
    r->men_on = 0; int fell = 0;
    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &s->players[i];
        int k = bigo_run_target_kind(s, i), had = r->person[i], down = p->active && (p->state == STATE_DEAD || p->health <= 0);
        if (had && down && !witness_ai_killed_by_ai(i) && !r->cars.not_yours[i]) {
            if (had >= 2) {
                fell++; r->men_killed++; r->kills++; bigo_treasure_guard_fell(r);
                pay(r, bigo_men_xp(r->men_level), bigo_men_flow());
                bigo_run_lump(r, s, 4, 0, p->x, p->y, p->z, now_ms);
                maybe_shield_pack(r, s, 4, p->x, p->y, p->z, i, now_ms);
                maybe_launcher(r, 4, p->x, p->y, p->z, i, now_ms);
            } else r->citizens_killed++;
        }
        if (k == 4) {
            r->men_on++;
            if (had < 2 && !p->in_vehicle && r->men_due > 0 && !by_car) r->men_due--;   /* one of the squad is here */
        } else if (had == 2 && !down && r->men_level > 0 && !r->story.on) r->men_due++;   /* you outran him: he comes round again */
        r->person[i] = (unsigned char)(k == 3 ? 1 : k != 4 ? 0 : p->in_vehicle ? 3 : 2);
    }

    if (by_car || bigo_rides_coming(r)) bigo_rides_tick(r, s, city, now_ms);
    if (r->story.on && fell && r->men_level > 0 && r->men_on - bigo_cars_hunters(r) <= 0 && r->men_due <= 0 && !bigo_rides_coming(r)) {      /* the last of them: nobody answers any more, and somebody is sent to see */
        r->men_silent = 1; unsigned soon = now_ms + (unsigned)ride_again_ms(); if ((int)(r->next_men_ms - soon) > 0) r->next_men_ms = soon;
    }

    WitnessCityOrders o;
    memset(&o, 0, sizeof o);
    o.citizens = r->story.on ? story_citizens((int)day_night_clock_phase(&s->story_clock)) : bigo_citizens();
    o.men = r->men_on + r->men_due + bigo_rides_aboard(r); o.by_car = by_car && r->men_level > 0 && !guards;   /* nobody replaces the fallen before the next squad */
    if (r->story.on && !r->men_level) o.men = 0;      /* nobody has called them: there are none in the street. (Until 2026-12-30 one or two stood there on "their round", story_men_idle.) Whoever has just lost you looks round, and goes: wai_man_leaves */
    if (r->isles.at) { o.citizens = isle_folk(r->isles.kind); if (r->story.on && !r->men_level) o.men = 0; if (o.men < guards) o.men = guards; }      /* out on an island: whoever is at home there */
    o.blind = r->story.on && r->story.blind; o.last_x = r->story.last_x; o.last_z = r->story.last_z;
    int seats = r->men_level > 0 && !o.blind ? bigo_men_cars(r->men_level) - bigo_cars_hunters(r) : 0; if (seats < 0) seats = 0;      /* (and a driver for each car of theirs that is still to come) */
    if (o.citizens > WITNESS_AI_MAX_CITIZENS - o.men - seats) o.citizens = WITNESS_AI_MAX_CITIZENS - o.men - seats;   /* one pool of people: they clear the street */
    if (o.citizens < 0) o.citizens = 0;
    const int lv = guards && r->men_level < 1 ? 1 : r->men_level;
    o.men_hp = bigo_men_hp(lv);
    o.gap_ms = bigo_men_gap_ms();
    o.hunt = lv > 0; if (r->story.on && guards && !r->men_level) { o.blind = 1; o.last_x = r->isles.round_x; o.last_z = r->isles.round_z; }      /* (nobody has told them anything: they are on their rounds) */
    o.sight_m = (float)bigo_men_sight_m(); o.range_m = (float)bigo_men_range_m();
    if (r->story.on) {      /* somebody you can hide from */
        int ph = (int)day_night_clock_phase(&s->story_clock);
        o.eyes_foot = (float)story_men_eyes(ph, 0); o.eyes_car = (float)story_men_eyes(ph, 1); o.eyes_low = (float)story_men_eyes(ph, 2); o.eyes_near = (float)story_men_eyes(ph, 3); o.notice_ms = story_men_eyes(ph, 4);
    }
    o.react_ms = bigo_men_react_ms();
    o.cooldown_ms = bigo_men_cooldown_ms(lv);
    o.damage = bigo_men_damage(lv);
    o.hit_pct = bigo_men_hit_pct();
    o.blade_level = lv; o.blade_pct = r->blades ? (r->blades < 0 ? 0 : r->blades) : r->story.on ? story_men_blades(lv) : sword_foe_pct(lv);
    o.blade_damage_pct = sword_foe_damage_pct(lv) * (r->story.on ? story_blade_pct() : 100) / 100; o.blade_wind_pct = sword_foe_wind_pct(lv);
    o.blade_read_pct = sword_foe_read_pct(lv); o.blade_react_ms = sword_foe_react_ms(lv);
    o.blade_rest_ms = sword_foe_rest_ms; o.blade_hold_ms = sword_foe_hold_ms; o.blade_side = sword_foe_side;
    o.together = 1; o.blade_most = r->blades > 0 ? 0 : squad_blades(lv);
    witness_ai_set_city_orders(&o);
    bigo_squad_tick(r, s, city, o.hunt, lv, o.blind, o.last_x, o.last_z, now_ms, dt);
    bigo_heli_tick(r, s, city, r->men_level > 0, r->men_level, o.blind, o.last_x, o.last_z, now_ms, dt);

    WitnessManShot sh;
    if (r->hero_hp_last > h->health) r->hp_men = 0;   /* a fresh wound: a bullet, or the horde? */
    if (r->cars.hero_hit_ms == now_ms || r->blade_hurt) r->hp_men = 1;   /* ...or one of their cars, or a blade */
    r->blade_hurt = 0;
    while (witness_ai_poll_man_shot(&sh)) {
        fx(r, BIGO_FX_SHOT, sh.x0, sh.y0, sh.z0, sh.x1, sh.y1, sh.z1, (float)sh.hit, now_ms, 160u);
        r->men_shots++;
        r->hp_men |= sh.hit;
    }
}

/* BORROWED TIME: a death that would end the run waits; four kills and it lets go, for a price. 1 while you are living on it */
static int borrowed(BigoRun *r, ServerState *s, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    int down = h->state == STATE_DEAD || h->health <= 0;
    if (!r->borrowed_until_ms) {
        if (!down || !HAS(BORROWED_TIME) || r->max_hp <= bigo_borrowed_cost()) return 0;
        r->borrowed_until_ms = now_ms + (unsigned)bigo_borrowed_ms();
        r->borrowed_from = r->kills;
        r->card_used[BIGO_CARD_BORROWED_TIME]++;
        toast(r, now_ms, "BORROWED TIME: KILL FOUR");
    } else if (r->kills - r->borrowed_from >= bigo_borrowed_kills()) {
        r->borrowed_until_ms = 0;
        r->max_hp -= bigo_borrowed_cost();
        h->state = STATE_ALIVE; h->health = r->max_hp;
        toast(r, now_ms, "IT LETS GO");
        return 0;
    } else if (now_ms >= r->borrowed_until_ms) { r->borrowed_until_ms = 0; h->health = 0; h->state = STATE_DEAD; return 0; }
    h->state = STATE_ALIVE; h->health = 1;   /* nothing more can happen to you until then */
    return 1;
}

static void end_run(BigoRun *r, unsigned now_ms) {
    r->phase = BIGO_PHASE_DEAD;
    r->end_ms = now_ms;
    r->score = bigo_score((int)((now_ms - r->start_ms) / 1000u), r->kills, r->level) + r->rig.killed * rig_score() + r->duck.killed * duck_score() + r->heli.killed * heli_score() + r->taxi.score;
    if (r->score > r->best_score) r->best_score = r->score;
}

/* SNUGPIT: the city, its sea and its cars, and nobody who is after you. What can be hurt is whole again before it knows */
static void cozy_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms, float dt) {
    PlayerState *h = &s->players[0]; WitnessCityOrders o; memset(&o, 0, sizeof o);
    h->health = r->max_hp; if (h->state == STATE_DEAD) h->state = STATE_ALIVE; r->hero_hp_last = h->health;
    for (int k = 0; k < MAX_BUGGIES; k++) if (r->cars.mine[k] && s->buggies[k].active && s->buggies[k].health > 0) s->buggies[k].health = bigo_cars_hull(&s->buggies[k]);
    for (int i = 1; i < MAX_CLIENTS; i++) if (is_enemy(s, i)) s->players[i].active = 0;      /* (what the match began with) */
    witness_ai_set_zombie_target(0); witness_ai_set_noses(NULL); witness_ai_set_target_bonus(0); witness_ai_set_bugs_unleashed(0);
    bigo_cars_tick(r, s, city, now_ms);
    bigo_sea_tick(r, s, city, now_ms);
    bigo_treasure_tick(r, s, city, now_ms);
    bigo_cozy_tick(r, s, city, now_ms, dt);
    /* people in the streets, going about it. On the haven there are your neighbours already; the others are quiet islands */
    o.citizens = r->isles.at || (city && city->isles && h->x > (float)((city->coast + 1) * city->pitch)) ? 0 : story_citizens((int)day_night_clock_phase(&s->story_clock));
    if (o.citizens > WITNESS_AI_MAX_CITIZENS) o.citizens = WITNESS_AI_MAX_CITIZENS;
    o.men_hp = 1; o.gap_ms = bigo_men_gap_ms(); witness_ai_set_city_orders(&o);
}

void bigo_run_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms) {
    PlayerState *h = &s->players[0];
    r->now_ms = now_ms;
    if (r->phase != BIGO_PHASE_PLAY) return;
    float dt = r->last_tick_ms && now_ms > r->last_tick_ms ? (float)(now_ms - r->last_tick_ms) / 1000.0f : 0.0f;
    if (dt > 0.1f) { bigo_throw_wait(r, now_ms - r->last_tick_ms - 100u); dt = 0.1f; }
    r->last_tick_ms = now_ms;
    h->health_max = r->max_hp;   /* what the spray can heals up to */
    if (r->cozy.on) { cozy_tick(r, s, city, now_ms, dt); return; }

    /* the hero's hits since last frame: Unbreakable Will, the Bulwark, the car */
    if (r->hero_hp_last < 0) r->hero_hp_last = h->health;
    if (h->health < r->hero_hp_last) {
        int hit = r->hero_hp_last - h->health;
        if (now_ms < r->will_until_ms) {
            h->health = r->hero_hp_last;
            if (h->state == STATE_DEAD) h->state = STATE_ALIVE;
            if (r->will_tier >= 3)   /* what hits you dies */
                for (int i = 1; i < MAX_CLIENTS; i++)
                    if (is_enemy(s, i) && dist2(&s->players[i], h->x, h->z) < 10.0f * 10.0f) hurt(r, s, i, 9999, now_ms);
        } else {
            int back = pct(hit, bigo_bulwark_soak_pct(r->part[BIGO_PART_BULWARK])), car = bigo_cars_driven(s);   /* the Bulwark */
            if (car >= 0) {   /* the bodywork takes it first, and wears */
                int soak = (hit - back) * bigo_car_soak_pct() / 100;
                s->buggies[car].health -= r->story.on ? (soak * story_car_pct(2) + 50) / 100 : soak;
                if (s->buggies[car].health < 0) s->buggies[car].health = 0;
                back += soak;
            }
            if (back > 0) {
                h->health += back;
                if (h->health > 0 && h->state == STATE_DEAD) h->state = STATE_ALIVE;
            }
        }
    }

    /* glacial prison: the frozen stay where they froze */
    if (r->freeze_until_ms) {
        if (now_ms < r->freeze_until_ms) {
            for (int i = 1; i < MAX_CLIENTS; i++)
                if (r->frozen[i] && is_enemy(s, i)) {
                    s->players[i].x = r->frozen_x[i]; s->players[i].z = r->frozen_z[i];
                    s->players[i].vx = s->players[i].vz = 0.0f; s->players[i].in_fwd = 0.0f;
                }
        } else {
            for (int i = 1; i < MAX_CLIENTS; i++) {
                if (r->frozen[i] && r->freeze_shatter && is_enemy(s, i)) {
                    fx(r, BIGO_FX_SHELL, s->players[i].x, s->players[i].y + HUMANOID_CHEST, s->players[i].z, s->players[i].x,
                       s->players[i].y + HUMANOID_CHEST, s->players[i].z, 6.0f, now_ms, 400u);
                    hurt(r, s, i, 9999, now_ms);
                }
                r->frozen[i] = 0;
            }
            r->freeze_until_ms = 0;
        }
    }

    unsigned secs = (unsigned)bigo_run_secs(r, now_ms);
    int story = r->story.on;
    #define GOT(WHAT) (!story || bigo_story_has(r, s, BIGO_HAS_##WHAT))
    if (!story) { witness_ai_set_zombie_target(-1); witness_ai_set_noses(NULL); }
    witness_ai_set_target_bonus(bigo_director_bonus((int)secs));   /* the run's climb */
    strains_on(GOT(STRAINS) ? (int)secs : 0);                      /* the horde's specialists */
    witness_ai_set_bugs_unleashed(1);                              /* the city's bugs are feral */
    witness_ai_set_bug_perception((float)(story ? story_bug_nose() : bigo_bug_perception_m()));
    int beat = 0;
    /* the beat, once a second: the pack is loud (the horde within earshot locks on), the Mender heals */
    if (now_ms >= r->next_beat_ms) {
        beat = 1;
        if (!story) witness_ai_alert_horde(s, 0, (float)bigo_pack_noise_m((int)secs), now_ms + (unsigned)bigo_pack_noise_lock_ms(), now_ms);
        if (r->part[BIGO_PART_MENDER] && h->state != STATE_DEAD && h->health > 0 && !r->borrowed_until_ms) {
            h->health += bigo_mender_hp_per_s(r->part[BIGO_PART_MENDER]);
            if (h->health > r->max_hp) h->health = r->max_hp;
        }
        r->next_beat_ms += 1000u;
        if (r->next_beat_ms < now_ms) r->next_beat_ms = now_ms + 1000u;
    }
    jets(r, h);
    if (GOT(PACK)) pack_tick(r, s, now_ms, dt);
    strains_tick(r, s, now_ms, dt, beat);
    clones_grow(r, h, now_ms);
    clones_tick(r, s, city, now_ms, dt, beat);
    bigo_horde_tick(r, s, now_ms);
    bigo_throw_tick(r, s, city, now_ms, dt, beat);
    if (GOT(RIVALS) || bigo_rivals_settled(r)) bigo_rivals_tick(r, s, city, now_ms);
    bugs_tick(r, s, city, now_ms, dt);
    bigo_pumps_tick(r, s, city, now_ms);
    bigo_cars_tick(r, s, city, now_ms);
    bigo_throw_cars(r, s, city, now_ms);
    bigo_taxi_tick(r, s, city, now_ms, dt);
    bigo_office_tick(r, s, city, now_ms, dt);
    bigo_campus_life_tick(r, s, city, now_ms, dt);
    bigo_sea_tick(r, s, city, now_ms);
    bigo_treasure_tick(r, s, city, now_ms);
    bigo_rig_tick(r, s, city, now_ms, dt);
    bigo_duck_tick(r, s, city, now_ms, dt);
    bigo_hounds_tick(r, s, city, now_ms, dt);
    bigo_raptors_tick(r, s, city, now_ms, dt);
    bigo_sharks_tick(r, s, city, now_ms, dt);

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
                pay(r, bigo_bug_xp(instar), bigo_bug_flow(instar));
                bigo_run_lump(r, s, 2, 0, r->last_x[i], h->y, r->last_z[i], now_ms);
                maybe_shield_pack(r, s, 2, r->last_x[i], h->y, r->last_z[i], i, now_ms);
                maybe_launcher(r, 2, r->last_x[i], h->y, r->last_z[i], i, now_ms);
                toast(r, now_ms, "GIANT BUG DOWN");
            } else if (r->kind[i] == 5) {
                if (s->players[i].state == STATE_DEAD || s->players[i].health <= 0) {
                    int yours = !witness_ai_killed_by_ai(i) && !r->cars.not_yours[i];
                    int xp = 0, flow = 0;
                    bigo_run_lump(r, s, 5, 0, s->players[i].x, s->players[i].y, s->players[i].z, now_ms);
                    bigo_rival_fell(r, s, i, yours, now_ms, &xp, &flow);
                    if (yours) {
                        r->kills++; r->rivals_killed++;
                        pay(r, xp, flow);
                        r->pending_notes++;
                        maybe_shield_pack(r, s, 4, s->players[i].x, s->players[i].y, s->players[i].z, i, now_ms);
                        maybe_launcher(r, 4, s->players[i].x, s->players[i].y, s->players[i].z, i, now_ms);
                    }
                }
            } else if (r->duck.whelp[i]) {   /* a baby dragon pays nothing: you should not have trodden on it */
                if (s->players[i].state == STATE_DEAD || s->players[i].health <= 0) r->kills++;
            } else if (r->kind[i] < 6) {
                PlayerState *zp = &s->players[i];
                if (zp->state == STATE_DEAD || zp->health <= 0) {
                    ZombieProfile prof;
                    memset(&prof, 0, sizeof prof);
                    witness_ai_zombie_profile(i, &prof);
                    if (!r->cars.not_yours[i]) { r->kills += !r->story.on || !witness_ai_killed_by_ai(i); /* (a day of STORY is told by what you did, not by what the street did) */ pay(r, bigo_xp_per_kill(prof.cls), bigo_flow_per_kill(prof.cls)); r->xp += bigo_strain_xp(r->strain_of[i]); }
                    if (!witness_ai_killed_by_ai(i)) maybe_launcher(r, r->strain_of[i] == BIGO_STRAIN_TITAN ? 5 : 1, zp->x, zp->y, zp->z, i, now_ms);
                    float zy = bigo_throw_ground(r, i, zp->y);   /* shot out of the air: what it leaves lies on the ground */
                    bigo_run_lump(r, s, 1, r->strain_of[i], zp->x, zy, zp->z, now_ms);
                    if (r->strain_of[i]) { bigo_run_strand(r, zp->x, zy, zp->z, r->strain_of[i], now_ms); r->strain_of[i] = 0; }
                    if (!witness_ai_killed_by_ai(i)) maybe_shield_pack(r, s, 1, zp->x, zp->y, zp->z, i, now_ms);
                    if (!r->cars.not_yours[i] && !witness_ai_killed_by_ai(i)) {
                        r->breaker_kills++;
                        if (bigo_run_fight_card(r) == BIGO_CARD_BUTCHER && !h->in_vehicle && dist2(zp, h->x, h->z) < (float)(bigo_butcher_touch() * bigo_butcher_touch())) {
                            if (h->state != STATE_DEAD) h->health += bigo_butcher_heal();
                            int w = h->current_weapon;
                            if (w >= 0 && w < MAX_WEAPONS && WPN_STATS[w].ammo_max > 0) { h->ammo[w] = WPN_STATS[w].ammo_max; h->reload_timer = 0; }
                            r->card_used[BIGO_CARD_BUTCHER]++;
                        }
                        if (HAS(GRAVEDIGGER) && ++r->grave_count >= bigo_grave_every() && allies_of(r, BIGO_ALLY_GRAVE) < bigo_grave_cap()) {
                            r->grave_count = 0;
                            ally_spawn(r, BIGO_ALLY_GRAVE, zp->x, zp->y, zp->z, now_ms);
                            fx(r, BIGO_FX_RISE, zp->x, zp->y, zp->z, zp->x, zp->y + 14.0f, zp->z, 3.0f, now_ms, 900u);
                            r->risen++; r->card_used[BIGO_CARD_GRAVEDIGGER]++;
                        } else if (r->part[BIGO_PART_CRYPT] && allies_of(r, BIGO_ALLY_RISEN) < bigo_crypt_cap(r->part[BIGO_PART_CRYPT]) &&
                                   dist2(zp, h->x, h->z) < (float)(bigo_crypt_reach_m() * bigo_crypt_reach_m()) &&
                                   (int)(h32(r->seed ^ 0xC4197u ^ (unsigned)i * 7919u ^ now_ms) % 100u) < bigo_crypt_rise_pct(r->part[BIGO_PART_CRYPT])) {
                            ally_spawn(r, BIGO_ALLY_RISEN, zp->x, zp->y, zp->z, now_ms);
                            fx(r, BIGO_FX_RISE, zp->x, zp->y, zp->z, zp->x, zp->y + 14.0f, zp->z, 3.0f, now_ms, 900u);
                            r->risen++;
                        }
                    }
                }
            }
        }
        if (ek == 1 && !r->alive[i])   /* a new one: the horde hardens as the run goes on */
            s->players[i].health = pct(s->players[i].health, bigo_zombie_tough_pct((int)secs));
        if (ek == 1) r->strain_of[i] = (unsigned char)witness_ai_zombie_strain(i);
        r->alive[i] = (unsigned char)(ek != 0);
        if (ek) r->kind[i] = (unsigned char)ek;
        r->last_x[i] = s->players[i].x; r->last_z[i] = s->players[i].z;
    }

    body_tick(r, s, now_ms);
    if (story) bigo_story_tick(r, s, city, now_ms, dt);
    bigo_treasure_orders(r, s, now_ms);
    men_tick(r, s, city, now_ms, dt);
    if (beat) music(r, s, (int)secs);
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
    if (!r->launcher && h->current_weapon == WPN_MISSILE) { h->current_weapon = WPN_MAGNUM; toast(r, now_ms, "FIND THE ROCKET LAUNCHER: ROOFTOPS, OR THE DEAD"); }
    if (r->launcher_drop.strain && h->state != STATE_DEAD && dist2(h, r->launcher_drop.x, r->launcher_drop.z) < 16.0f &&
        fabsf(h->y - r->launcher_drop.y) < 8.0f) take_launcher(r, s, now_ms);
    if (city) {
        float pr = (float)bigo_pickup_radius();
        for (int k = 0; k < city->pickup_count; k++) {
            BigoPickup *pk = &city->pickups[k];
            if (pk->taken) continue;
            float dx = pk->x - h->x, dz = pk->z - h->z, dy = pk->y - h->y;
            if (dx * dx + dz * dz > pr * pr || fabsf(dy) > 8.0f) continue;
            if (pk->kind == BIGO_PICKUP_SHIELD && (h->state == STATE_DEAD || h->shield >= 100)) continue;   /* it waits for you */
            if (pk->kind == BIGO_PICKUP_LAUNCHER && r->launcher) continue;
            bigo_city_take(city, k);
            fx(r, BIGO_FX_PICKUP, pk->x, pk->y, pk->z, pk->x, pk->y + 30.0f, pk->z, 3.0f, now_ms, 700u);
            if (pk->kind == BIGO_PICKUP_SHRINE) {
                r->shrines++;
                if (story) { toast(r, now_ms, "A SHRINE. SOMEBODY LEFT MONEY"); continue; }
                r->flow += bigo_flow_per_shrine();
                if (r->flow > bigo_flow_max()) r->flow = bigo_flow_max();
                toast(r, now_ms, "SHRINE: CHOOSE A POWER");
                open_offer(r, 1, now_ms);
                if (r->phase == BIGO_PHASE_OFFER) break;
            } else if (pk->kind == BIGO_PICKUP_SHIELD) {
                witness_ai_fill_hero_shield(s, now_ms);
                r->packs_taken++;
                toast(r, now_ms, "SHIELD FULL");
            } else if (pk->kind == BIGO_PICKUP_LAUNCHER) {
                take_launcher(r, s, now_ms);
            } else {
                r->crates++;
                if (story) continue;
                r->xp += bigo_xp_per_crate();
                toast(r, now_ms, "SCRAP +XP");
            }
        }
    }

    /* levels */
    if (story) { r->xp = r->flow = 0; r->pending_levels = r->pending_notes = r->pending_scrap = 0; }
    while (r->xp >= bigo_xp_to_next(r->level)) {
        r->xp -= bigo_xp_to_next(r->level);
        r->level++;
        r->pending_levels++;
        if (h->state != STATE_DEAD && !r->borrowed_until_ms) { h->health += bigo_level_heal(); if (h->health > r->max_hp) h->health = r->max_hp; }
    }
    if (r->phase == BIGO_PHASE_PLAY && r->pending_scrap > 0) { r->pending_scrap--; open_offer(r, 3, now_ms); }
    if (r->phase == BIGO_PHASE_PLAY && r->pending_notes > 0) { r->pending_notes--; open_offer(r, 2, now_ms); }
    if (r->phase == BIGO_PHASE_PLAY && r->pending_levels > 0) {
        r->pending_levels--;
        char msg[64];
        snprintf(msg, sizeof msg, "LEVEL %d", r->level + 1);
        toast(r, now_ms, msg);
        open_offer(r, 0, now_ms);
    }

    if (!borrowed(r, s, now_ms) && (h->state == STATE_DEAD || h->health <= 0)) end_run(r, now_ms);
    r->hero_hp_last = h->health;
}

int bigo_run_fire_ultimate(BigoRun *r, ServerState *s, float aim_yaw, unsigned now_ms) {
    int tier = bigo_run_tier(r);
    if (r->phase != BIGO_PHASE_PLAY || r->ult < 0) return 0;
    PlayerState *h = &s->players[0];
    if (tier < 1) {   /* BLOOD PRICE: no Flow, so it takes it out of you */
        if (!HAS(BLOOD_PRICE) || r->borrowed_until_ms || now_ms - r->blood_ms < (unsigned)bigo_blood_gap_ms()) return 0;
        if (h->health <= bigo_blood_price()) { toast(r, now_ms, "NOT ENOUGH BLOOD"); return 0; }
        h->health -= bigo_blood_price();
        r->hero_hp_last = h->health;
        r->blood_ms = now_ms;
        r->card_used[BIGO_CARD_BLOOD_PRICE]++;
        tier = 1;
    }
    int u = r->ult;
    float rad = (float)bigo_ult_radius(u, tier);
    int dmg = bigo_ult_damage(u, tier);
    unsigned ms = (unsigned)bigo_ult_ms(u, tier);
    r->flow = 0;
    switch (u) {
    case BIGO_ULT_FINAL_SPARK: {
        float fx_ = sinf(aim_yaw * DEG2RAD), fz = cosf(aim_yaw * DEG2RAD), len = 4.0f * rad + 150.0f;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!is_enemy(s, i)) continue;
            float px = s->players[i].x - h->x, pz = s->players[i].z - h->z, a = px * fx_ + pz * fz;
            if (a < 0.0f || a > len || fabsf(px * fz - pz * fx_) > rad + 2.0f) continue;
            hurt(r, s, i, dmg, now_ms);
        }
        fx(r, BIGO_FX_BEAM, h->x, h->y + HU(5.0f), h->z, h->x + fx_ * len, h->y + HU(5.0f), h->z + fz * len, rad + 2.0f, now_ms, 700u);
        break;
    }
    case BIGO_ULT_GLACIAL_PRISON:
        r->freeze_until_ms = now_ms + ms;
        r->freeze_shatter = tier >= 3;
        for (int i = 1; i < MAX_CLIENTS; i++) {
            r->frozen[i] = (unsigned char)(is_enemy(s, i) && !s->players[i].in_vehicle && dist2(&s->players[i], h->x, h->z) < rad * rad);
            if (r->frozen[i]) witness_ai_hold_man(i, r->freeze_until_ms);
            r->frozen_x[i] = s->players[i].x; r->frozen_z[i] = s->players[i].z;
        }
        fx(r, BIGO_FX_FREEZE, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, rad, now_ms, ms);
        break;
    case BIGO_ULT_UNBREAKABLE_WILL:
        r->will_until_ms = now_ms + ms;
        r->will_tier = tier;
        if (tier >= 2) { h->health += 40; if (h->health > r->max_hp) h->health = r->max_hp; }
        r->hero_hp_last = h->health;
        fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, 8.0f, now_ms, ms);
        break;
    case BIGO_ULT_REQUIEM:
        for (int i = 1; i < MAX_CLIENTS; i++)
            if (is_enemy(s, i) && dist2(&s->players[i], h->x, h->z) < rad * rad) hurt(r, s, i, dmg, now_ms);
        fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, rad, now_ms, 900u);
        break;
    case BIGO_ULT_WISH:
        h->health += dmg * r->max_hp / 100;
        if (h->health > r->max_hp) h->health = r->max_hp;
        r->hero_hp_last = h->health;
        fx(r, BIGO_FX_RING, h->x, h->y + 1.0f, h->z, h->x, h->y + 1.0f, h->z, 14.0f, now_ms, 900u);
        break;
    default:   /* MONSOON */
        for (int i = 1; i < MAX_CLIENTS; i++) {
            if (!is_enemy(s, i)) continue;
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

/* ---- the HUD's words for a card ---------------------------------------------------------------------------------------- */
int bigo_run_card_status(const BigoRun *r, const ServerState *s, int c, unsigned now_ms, char *out, int n) {
    const PlayerState *h = &s->players[0];
    out[0] = 0;
    if (c < 0 || c >= BIGO_CARD_COUNT || !r->have[c]) return 0;
    switch (c) {
    case BIGO_CARD_LAST_ROUND: {
        int w = h->current_weapon, a = w >= 0 && w < MAX_WEAPONS && WPN_STATS[w].ammo_max > 0 ? h->ammo[w] : 0;
        if (a > 1) snprintf(out, (size_t)n, "IN %d", a); else if (a == 1) snprintf(out, (size_t)n, "NOW");
        return a == 1;
    }
    case BIGO_CARD_DEADEYE: { int ok = r->still_ms >= (float)bigo_still_ms(); snprintf(out, (size_t)n, ok ? "READY" : "STAND STILL"); return ok; }
    case BIGO_CARD_SHARK: { int ok = speed_of(h) * 112.5f >= (float)bigo_shark_kmh(); snprintf(out, (size_t)n, ok ? "FEEDING" : "RUN"); return ok; }
    case BIGO_CARD_BORROWED_TIME:
        if (r->borrowed_until_ms) { snprintf(out, (size_t)n, "KILL %d", bigo_borrowed_kills() - (r->kills - r->borrowed_from)); return 1; }
        if (r->max_hp <= bigo_borrowed_cost()) snprintf(out, (size_t)n, "SPENT");
        return 0;
    case BIGO_CARD_BREAKER:
        if (h->shield > 0) { snprintf(out, (size_t)n, "ARMED"); return 1; }
        snprintf(out, (size_t)n, "%d KILLS", bigo_breaker_kills() - r->breaker_kills > 0 ? bigo_breaker_kills() - r->breaker_kills : 0);
        return 0;
    case BIGO_CARD_BLOOD_PRICE: { int ok = r->flow < 100 && h->health > bigo_blood_price(); if (ok) snprintf(out, (size_t)n, "Q  %d HP", bigo_blood_price()); return ok; }
    case BIGO_CARD_COLD_BLOOD:
        if (r->ambush) { snprintf(out, (size_t)n, "AMBUSH"); return 1; }
        { int left = bigo_cold_ms() - (int)(now_ms - r->held_ms); snprintf(out, (size_t)n, "HOLD %d", left > 0 ? left / 1000 + 1 : 0); }
        return 0;
    case BIGO_CARD_GRAVEDIGGER: snprintf(out, (size_t)n, "%d WALK", allies_of(r, BIGO_ALLY_GRAVE)); return allies_of(r, BIGO_ALLY_GRAVE) > 0;
    case BIGO_CARD_PUBLIC_ENEMY: if (r->men_on) snprintf(out, (size_t)n, "+%d", bigo_public_beams(r->men_on)); return r->men_on > 0;
    case BIGO_CARD_GETAWAY: if (!h->in_vehicle && h->health > bigo_getaway_bleed_floor()) snprintf(out, (size_t)n, "BLEEDING"); return h->in_vehicle;
    case BIGO_CARD_CAR_BOMB: if (h->in_vehicle) snprintf(out, (size_t)n, "BAIL OUT"); return h->in_vehicle;
    default: return 0;
    }
}
