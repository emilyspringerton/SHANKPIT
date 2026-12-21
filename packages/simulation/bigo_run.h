/* bigo_run.h -- BIG_O's run: the action-roguelike loop over the zombie city, with D2's backpack as the upgrade system.
 *
 * Founder 2026-12-21: "this is the megabonkification of shankpit ... there needs to be powerups ... we can have a backpack
 * that has lazers cannons generators just slap deadweight 2 right into it as the roguelike upgrade element fuze the games
 * together into a fun action roguelike that is a complete product delivered as an arcade machine in the construct".
 *
 * A RUN, start to finish:
 *   DRAFT    pick one Ultimate of three (DEADWEIGHT's Flow ultimates: FINAL SPARK, GLACIAL PRISON, UNBREAKABLE WILL,
 *            REQUIEM, WISH, MONSOON). The world waits.
 *   PLAY     the zombie city. Your gun is yours to aim; the BACKPACK fights on its own: it is D2's real 6x6 ship
 *            (packages/d2, vendored from DEADWEIGHT_2, unmodified) and every second bigo_run_tick runs D2's own
 *            dw2_ship_tick on it. Each shot D2's circuit fires becomes a shot in the city -- a Pulse Laser at the nearest
 *            zombie, a Railgun slug through a line of them, a Siege Cannon shell into the thickest crowd. A Mender's heal
 *            heals you. A zombie's hit also lands on the pack's back row: armour there soaks part of it, and a part can be
 *            knocked out (a new part re-seats the pack). Kills give XP and FLOW (0..300). Q spends all your Flow on the
 *            Ultimate at its tier (100 / 200 / 300). Crates give XP; rooftop SHRINES give a part outright.
 *   OFFER    a level (or a shrine) offers three D2 parts; the one you take is packed where D2's own circuit says it does
 *            the most (every legal spot and turn is tried on a copy of the pack and scored by a few seconds of real ticks).
 *            The world waits.
 *   DEAD     the run is over: time, kills, level, score, best. A new run is a new city seed.
 *
 * The host (apps/lobby) owns the world: it pauses the simulation while bigo_run_paused(), applies damage through the
 * hook (so the physics state stays in one translation unit), draws bigo_run's effects, the HUD and the pickups. Every
 * number is PARENA: stdlib/shankpit/bigo_run_rules.prn -> bigo_run_rules.c. */
#ifndef SHANKPIT_BIGO_RUN_H
#define SHANKPIT_BIGO_RUN_H

#include "../common/protocol.h"
#include "../d2/combat.h"
#include "../world/bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { BIGO_PHASE_DRAFT = 0, BIGO_PHASE_PLAY, BIGO_PHASE_OFFER, BIGO_PHASE_DEAD };
enum { BIGO_ULT_FINAL_SPARK = 0, BIGO_ULT_GLACIAL_PRISON, BIGO_ULT_UNBREAKABLE_WILL, BIGO_ULT_REQUIEM, BIGO_ULT_WISH,
       BIGO_ULT_MONSOON, BIGO_ULT_COUNT };
enum { BIGO_FX_LASER = 1, BIGO_FX_RAIL, BIGO_FX_SHELL, BIGO_FX_BEAM, BIGO_FX_RING, BIGO_FX_FREEZE, BIGO_FX_PICKUP };

#define BIGO_OFFERS 3
#define BIGO_FX_MAX 96
#define BIGO_HERO_MAX_HEALTH 100

typedef struct {
    int kind;                  /* BIGO_FX_* */
    float x0, y0, z0, x1, y1, z1;
    float radius;
    unsigned start_ms, end_ms;
} BigoFx;

/* applies `amount` damage to player `slot` (from the hero), the way the host's weapons do (it may kill) */
typedef void (*BigoDamageFn)(ServerState *s, int slot, int amount, unsigned now_ms);

typedef struct {
    int phase;
    unsigned seed;
    unsigned start_ms, end_ms, now_ms;
    int kills, xp, level, flow, score, best_score;
    int ult;                                   /* BIGO_ULT_*, -1 until drafted */
    int choices[BIGO_OFFERS];                  /* DRAFT: ultimates; OFFER: D2 item ids; -1 = empty */
    int choice_count;
    int offer_from_shrine;
    int pending_levels;
    Dw2Ship pack, dummy;                       /* the backpack, and the target its D2 tick fires at */
    int last_placed;                           /* placement index of the newest part (the HUD lights it) */
    unsigned next_pack_ms;
    unsigned char alive[MAX_CLIENTS];
    int hero_hp_last;
    unsigned freeze_until_ms; int freeze_shatter;
    float frozen_x[MAX_CLIENTS], frozen_z[MAX_CLIENTS];
    unsigned char frozen[MAX_CLIENTS];
    unsigned will_until_ms; int will_tier; int will_hp;
    int shots[4];                              /* by D2 shot kind: what the pack has fired this run */
    int pack_hits_soaked, parts_lost, crates, shrines;
    BigoFx fx[BIGO_FX_MAX];
    int fx_head;
    char toast[96];
    unsigned toast_until_ms;
    BigoDamageFn damage;
} BigoRun;

/* A new run (draft first). seed also seeds the city; best_score is carried in by the host. */
void bigo_run_start(BigoRun *r, unsigned seed, unsigned now_ms, int best_score, BigoDamageFn damage);
/* 1 while the world should stand still (draft, offer, dead) */
int  bigo_run_paused(const BigoRun *r);
/* take choice k (0..2) of the draft or the offer; 1 if taken */
int  bigo_run_choose(BigoRun *r, int k, unsigned now_ms);
/* one frame of the run (call after the world's own tick): kills, the pack, the hero's hits, ultimates, pickups, death.
 * hero = s->players[0]. city may be NULL (no pickups). */
void bigo_run_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now_ms);
/* Q: spend all Flow on the drafted Ultimate (tier = flow / 100). aim_yaw in degrees. 1 if it fired */
int  bigo_run_fire_ultimate(BigoRun *r, ServerState *s, float aim_yaw, unsigned now_ms);

int  bigo_run_tier(const BigoRun *r);              /* 0..3: what Q would fire now */
int  bigo_run_xp_needed(const BigoRun *r);
const char *bigo_run_ult_name(int ult);
const char *bigo_run_ult_blurb(int ult);
const char *bigo_run_item_name(int item);
const char *bigo_run_item_blurb(int item);

/* The auto-packer: where item would do the most in this pack. Returns 1 and the spot, or 0 if it fits nowhere. */
int  bigo_run_best_spot(const Dw2Ship *pack, int item, int *row, int *col, int *rot);
/* Adds the starting kit: a Generator feeding a Pulse Laser in the bow row. */
void bigo_run_starting_pack(Dw2Ship *pack);

#ifdef __cplusplus
}
#endif

#endif /* SHANKPIT_BIGO_RUN_H */
