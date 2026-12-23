/* sword_combo.h -- the sword in the combo there already is: the knife's and the guns' (groove_combat.h, groove_sync.h).
 *
 * Founder 2026-12-23: "tie it into the combo system we already have". A cut that lands and a parry are the next of the chain; they
 * and what they do feed the one style meter; the chain, the beat the cut was let go on and the rank make the next cut worth more, by
 * the numbers that system has for the knife and the guns. A chain also winds up quicker, and every fifth throws them down. To be cut
 * ends it. Which side a cut came from is what the variety rule looks at: left, left, left earns little.
 * THE SWING TIMER runs on the beat that is playing (sword_combo_beat).
 * What a sword puts in is PARENA's sword-combo-* (sword_rules.prn). Where groove combat is off, a sword is only a sword. */
#ifndef SHANKPIT_SWORD_COMBO_H
#define SHANKPIT_SWORD_COMBO_H
#include "groove_host.h"
#include "sword.h"

#define SWORD_COMBO_KIND 200                /* GrooveFighter.last_kind: 200 + the side, 205 a parry, 206 a guard */
static const char *const SWORD_COMBO_NAMES[7] = { "LEFT CUT", "RIGHT CUT", "OVERHEAD", "THRUST", "", "PARRY", "GUARD" };

static inline GrooveFighter *sword_combo_of(const PlayerState *p) { int id = groove_host_enabled() ? groove_host_id(p) : -1; return id < 0 ? NULL : &g_groove.f[id]; }
/* what the chain, the beat and the rank make of this cut, in percent */
static int sword_combo_pct(const PlayerState *p) {
    const GrooveFighter *f = p->sword.npc ? NULL : sword_combo_of(p);
    int beat = p->sword.npc ? 100 : gc_grade_mult_pct(p->sword.grade);
    return f ? gc_combo_mult_pct(f->combo) * beat / 100 * gs_rank_damage_pct(f->rank) / 100 : beat;
}
static int sword_combo_wind(const PlayerState *p) {
    const GrooveFighter *f = p->sword.npc ? NULL : sword_combo_of(p);
    return f ? sword_combo_wind_pct(f->combo) * 100 / gs_rank_rof_pct(f->rank) : 100;
}
static void sword_combo_note(PlayerState *p, int what, unsigned now_ms) {
    GrooveFighter *f = p->sword.npc ? NULL : sword_combo_of(p);
    if (!f) return;
    int id = groove_host_id(p);
    if (what == SWORD_NOTE_BEGIN) { f->grade = p->sword.grade; return; }   /* how near the swing timer's line it was played */
    if (what == SWORD_NOTE_HURT) {
        f->combo = 0; f->style -= sword_combo_lost(); if (f->style < 0) f->style = 0;
        groove_rank_update(f, id);
        return;
    }
    if (what == SWORD_NOTE_PARRY) f->grade = sword_on_time(p, now_ms);
    if (sword_combo_grows(what)) {
        f->combo++; f->last_hits = 0;
        if (f->combo >= 2) reflux_dispatch(REFLUX_ACTION_COMBAT_COMBO, id, f->combo, f->style);
    }
    int variety = 100;
    if (what == SWORD_NOTE_CUT || what == SWORD_NOTE_PARRY || what == SWORD_NOTE_GUARDED) {
        int kind = SWORD_COMBO_KIND + (what == SWORD_NOTE_CUT ? p->sword.side : what == SWORD_NOTE_PARRY ? 5 : 6);
        f->repeats = kind == f->last_kind ? f->repeats + 1 : 0;
        f->last_kind = kind; variety = gs_variety_pct(f->repeats);
        reflux_dispatch(REFLUX_ACTION_COMBAT_MOVE_STARTED, id, kind, f->grade);
        groove_host_heal(p, f->rank);
    }
    if (what == SWORD_NOTE_CUT || what == SWORD_NOTE_MORE) f->last_hits++;
    f->style += sword_combo_style(what, f->grade, f->combo) * variety / 100;
    if (f->style > gc_style_max()) f->style = gc_style_max();
    f->idle = 0;
    groove_rank_update(f, id);
}
/* the beat the timer runs on: the knife's own lock (E, tapped to what you hear), else the music's, else a steady 120 */
static int (*g_sword_music)(int *beat_ms, int *at_ms) = NULL;     /* the host's: 1 while there is music with a beat */
static int g_sword_online;                                        /* the host's: a server works the cuts out, and it hears no music: no timer, and none is shown */
static int sword_combo_beat(const PlayerState *p, unsigned now_ms, int *beat_ms, int *at_ms) {
    if (g_sword_online) return 0;
    int id = groove_host_enabled() ? groove_host_id(p) : -1;
    if (id >= 0 && g_groove.s[id].locked && g_groove.s[id].interval_ms > 0) { *beat_ms = g_groove.s[id].interval_ms; *at_ms = (int)now_ms - g_groove.s[id].anchor_ms; return 1; }
    if (g_sword_music && g_sword_music(beat_ms, at_ms)) return 1;
    *beat_ms = 500; *at_ms = (int)(now_ms % 500000u);
    return 1;
}
/* the same for the knife's moves and the guns (groove_host_install's beat): 0..999 of a beat */
static int sword_combo_phase(unsigned int now_ms) {
    int beat, at;
    if (!g_sword_music || !g_sword_music(&beat, &at) || beat < 1) return groove_fallback_phase(now_ms);
    at %= beat; if (at < 0) at += beat;
    return at * 1000 / beat;
}
/* is this cut the one that throws them down? */
static inline int sword_combo_down(const PlayerState *p) { const GrooveFighter *f = p->sword.npc ? NULL : sword_combo_of(p); return f && sword_combo_floors(f->combo); }
static inline void sword_combo_install(void) { g_sword.pct = sword_combo_pct; g_sword.wind_pct = sword_combo_wind; g_sword.note = sword_combo_note; g_sword.beat = sword_combo_beat; }
#endif
