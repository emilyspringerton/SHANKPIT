/* sword_world.h -- the sword among witness_ai's bodies: whom a Man's blade may cut and how it hurts them, what being cut does to a
 * zombie, and a guard against teeth. For whoever compiles physics.h with the zombies (the lobby, the bot, the server): in every
 * mode they are in. With a BIG_O run on, the run hears of it (its Generator drives the blade too, and a blow can floor them). */
#ifndef SHANKPIT_SWORD_WORLD_H
#define SHANKPIT_SWORD_WORLD_H
#include "sword.h"
#include "witness_ai.h"

static struct {
    ServerState *s;
    int *hurt;                                                          /* set when a Man's blade gets the hero (BigoRun.blade_hurt) */
    int (*generator)(void);                                             /* the backpack's Generator level; NULL: none */
    int (*down)(const PlayerState *p);                                  /* this cut throws them down (sword_combo.h); NULL: none does */
    void (*floor_)(int slot, float dx, float dz, float push, unsigned until_ms);
    int (*pct)(const PlayerState *p);                                   /* the combo's */
} g_sword_world;

static int sword_world_can(const PlayerState *by, const PlayerState *on) {
    if (!by->sword.npc) return 1;
    int id = on->id;
    return id == 0 || witness_ai_role_for_player(id) == WITNESS_AI_ROLE_ZOMBIE;   /* his friends step out of the way */
}
static int sword_world_hurt(PlayerState *by, PlayerState *on, int damage, float dx, float dz, unsigned now_ms) {
    if (!by->sword.npc || !g_sword_world.s) return 0;
    if (on->id == 0) { witness_ai_hurt_hero(g_sword_world.s, damage, dx, dz, now_ms); if (g_sword_world.hurt) *g_sword_world.hurt = 1; }
    else witness_ai_npc_hit(g_sword_world.s, on->id, damage, dx, dz, now_ms);
    return 1;
}
static void sword_world_cut(PlayerState *by, PlayerState *on, int damage, int stagger_ms, unsigned now_ms) {
    int id = on->id, role;
    (void)damage;
    if (by->sword.npc || on->state == STATE_DEAD || on->health <= 0 || id <= 0 || id >= MAX_CLIENTS) return;
    role = witness_ai_role_for_player(id);
    if (role == WITNESS_AI_ROLE_THE_MEN) witness_ai_hold_man(id, now_ms + (unsigned)stagger_ms);
    else if (role == WITNESS_AI_ROLE_ZOMBIE && !(on->body_scale > 1.4f)) {   /* a TITAN does not notice */
        if (g_sword_world.floor_ && g_sword_world.down && g_sword_world.down(by)) {
            float dx = on->x - by->x, dz = on->z - by->z, l = sqrtf(dx * dx + dz * dz);
            if (l < 0.01f) l = 1;
            g_sword_world.floor_(id, dx / l, dz / l, 14.0f, now_ms + 1100u);
        } else witness_ai_hold(id, now_ms + (unsigned)stagger_ms);
    }
}
static int sword_world_pct(const PlayerState *p) {
    int v = g_sword_world.pct ? g_sword_world.pct(p) : 100;
    return p->id == 0 && !p->sword.npc && g_sword_world.generator ? v * sword_gen_pct(g_sword_world.generator()) / 100 : v;
}
static int sword_world_guard(ServerState *s, int by, int damage, unsigned now_ms) {
    if (by <= 0 || by >= MAX_CLIENTS || !sword_keeps_off(&s->players[0], s->players[by].x, s->players[by].z, damage, now_ms)) return 0;
    witness_ai_hold(by, now_ms + 450u);                                 /* it bit on steel */
    return 1;
}
static inline void sword_world_install(ServerState *s) {
    sword_host_install();
    g_sword_world.s = s; g_sword_world.pct = g_sword.pct == sword_world_pct ? g_sword_world.pct : g_sword.pct;
    g_sword.can = sword_world_can; g_sword.hurt = sword_world_hurt; g_sword.cut = sword_world_cut; g_sword.pct = sword_world_pct;
    witness_ai_set_guard_hook(sword_world_guard);
}
#endif
