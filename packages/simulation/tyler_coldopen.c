/* tyler_coldopen.c -- see tyler_coldopen.h for the full design rationale. */
#include "tyler_coldopen.h"
#include "story_ai.h"
#include "../reflux/reflux_runtime.h"
#include "tyler_voice_tables.h" /* build-time generated (TYLER/tts/render_scenes.py), silent fallback when absent */

/* From PARENA stdlib/tyler/voice_mod.prn (generated, tyler_voice_mod.c). */
int on_tyler_voice_stretched_hold_ms(int, int, int);
#define TYLER_VOICE_PAD_MS 500

/* Beat hold actually used: the authored hold_ms, stretched when the Piper-rendered line for this
 * beat (g_tyler_vh01_voice_clip_ms, tyler_voice_tables.h) would otherwise be cut off by the next beat. */
static unsigned int tyler_effective_hold(int beat_index, const TylerBeat *beat) {
    return (unsigned int)on_tyler_voice_stretched_hold_ms((int)g_tyler_vh01_voice_clip_ms[beat_index],
                                                          (int)beat->hold_ms, TYLER_VOICE_PAD_MS);
}

/* From PARENA stdlib/tyler/voice_mod.prn (playback decisions). */
int on_tyler_voice_line_state(int, int, int);
int on_tyler_voice_seek_ms(int, int);

/* Marker positions match TYLER_VALHANNA_ICELAND_1986's own authored props exactly (see
 * cmd/nock_gen_tyler_levels/main.go, IDUNA): printer box at (4, 0.5, -4), ecs_screen box at
 * (6, 1.2, -6), tyler_exit_button box at (4, 0.9, -3.3), spawn/thermoses at (0, 1, 4). Beats
 * stand actors a real half-step in front of each prop rather than inside it. */
const TylerBeat g_tyler_coldopen_beats[TYLER_COLDOPEN_MAX_BEATS] = {
    { TYLER_ACTOR_BOTH,  0.0f, 1.0f, 4.0f, 3000,  0,
      "Bon. Ca, c'est nouveau. / Ne bouge pas. Compte les sorties avant de compter quoi que ce soit d'autre. [EN: Okay. This is new. / Don't move. Count the exits before you count anything else.]" },
    { TYLER_ACTOR_HANA, -8.0f, 1.0f, -10.0f, 2500, 0,
      "On n'est pas au Michigan. [EN: We're not in Michigan.]" },
    { TYLER_ACTOR_TYLER, 4.0f, 1.0f, -4.5f, 3000, 0,
      "Le serveur est mort. Mais l'imprimante travaille encore. [EN: The server's dead. But the printer's still working.]" },
    { TYLER_ACTOR_HANA,  0.0f, 1.0f, 3.0f, 2500, 0,
      "Il y a quelqu'un ici. Ou il y avait quelqu'un ici il y a tres peu de temps. [EN: Someone's here. Or was, very recently.]" },
    { TYLER_ACTOR_TYLER, 4.0f, 1.0f, -4.5f, 3000, 0,
      "Je ne connais pas ce langage. Et pourtant je le lis. Le code source du Cube Mecanique. [EN: I don't know this language. And yet I'm reading it. The source code for the Mecha Cube.]" },
    { TYLER_ACTOR_HANA,  3.0f, 1.0f, -4.5f, 3000, 0,
      "Non. S'il te plait. Ne le lis pas. [EN: No. Please. Don't read it.]" },
    { TYLER_ACTOR_TYLER, 4.0f, 1.0f, -4.0f, 2500, 0,
      "(Tyler remet le papier dans l'imprimante, sans l'avoir lu.) [EN: (Tyler feeds the printout back into the printer, unread.)]" },
    { TYLER_ACTOR_TYLER, 4.0f, 1.0f, -2.6f, 2000, 1,
      "Je crois qu'on nous regarde. [EN: I think we're being watched.]" },
};
const int g_tyler_coldopen_beat_count = TYLER_COLDOPEN_MAX_BEATS;

/* Voiced lines, from the generated header (see tyler_coldopen.h). Beat 6 is a silent action beat. */
const TylerVoiceLine g_tyler_voice_lines[TYLER_VOICE_MAX_LINES] = TYLER_VH01_VOICE_LINES_INIT;
const int g_tyler_voice_line_count = TYLER_VH01_VOICE_LINE_COUNT;

void tyler_coldopen_start(TylerColdOpenState *st, int tyler_slot, int hana_slot, unsigned int now_ms) {
    st->active = 1;
    st->tyler_slot = tyler_slot;
    st->hana_slot = hana_slot;
    st->current_beat = 0;
    st->beat_started_ms = now_ms;
    st->beat_triggered = 0;
    st->done = 0;
    (void)now_ms;
}

/* How long a triggered actor stays in the locked AI_MODE_SCRIPTED state, counted from ARRIVAL at
 * its marker. Deliberately far longer than the whole cold open (~33 s): a beat names only the
 * actor(s) that move in it, and an actor a beat does NOT name must keep standing exactly where its
 * last beat left it -- if its scripted state lapsed it would revert to its role's ordinary behavior
 * (a story ally keeps its distance from the hero and opens fire on whatever it can see, which in
 * MODE_TYLER is the wisp the player is flying). The next beat that names the actor simply replaces
 * the state, and a level change despawns it, so the long hold never outlives the sequence. */
#define TYLER_SCRIPTED_LOCK_MS 600000U

static void tyler_coldopen_trigger_actor(const TylerColdOpenState *st, TylerActor actor,
                                         float x, float y, float z, unsigned int hold_ms,
                                         unsigned int now_ms) {
    (void)hold_ms; /* the beat's own length is the coordinator's clock (tyler_effective_hold), not the actor's lock */
    if (actor == TYLER_ACTOR_TYLER || actor == TYLER_ACTOR_BOTH) {
        story_ai_trigger_scripted(st->tyler_slot, x, y, z, TYLER_SCRIPTED_LOCK_MS, tyler_trigger_clock(now_ms));
    }
    if (actor == TYLER_ACTOR_HANA || actor == TYLER_ACTOR_BOTH) {
        story_ai_trigger_scripted(st->hana_slot, x, y, z, TYLER_SCRIPTED_LOCK_MS, tyler_trigger_clock(now_ms));
    }
}

void tyler_coldopen_tick(TylerColdOpenState *st, unsigned int now_ms, int next_level_id, TylerExitFn exit_fn) {
    if (!st->active || st->done) return;
    if (st->current_beat >= g_tyler_coldopen_beat_count) { st->done = 1; return; }

    const TylerBeat *beat = &g_tyler_coldopen_beats[st->current_beat];

    if (!st->beat_triggered) {
        tyler_coldopen_trigger_actor(st, beat->actor, beat->x, beat->y, beat->z,
                                     tyler_effective_hold(st->current_beat, beat), now_ms);
        /* REFLUX_ACTION_TYLER_BEAT -- the real "script it in with REFLUX" dispatch, once per
         * beat transition. Payload a = beat index; apps/lobby/src/main.c's subtitle renderer
         * polls this same log independently, with zero reference back to this file, matching
         * every other REFLUX dispatcher/subscriber pair's own established shape. */
        reflux_host_dispatch(REFLUX_ACTION_TYLER_BEAT, st->current_beat, 0, 0);
        if (beat->fires_button) {
            /* Tyler "presses" the button programmatically -- no player BTN_USE input involved,
             * matching story_buttons.h's own real, already-established REFLUX payload shape
             * (a = button author id [1, this level's only button], b = "presser" id, c unused).
             * Any future subscriber (a door, a bridge, this file's own exit call right below)
             * reacts to this exactly the way it would a real player press -- REFLUX doesn't
             * distinguish the two, by design. */
            reflux_host_dispatch(REFLUX_ACTION_BUTTON_PRESSED, 1, st->tyler_slot, 0);
        }
        st->beat_triggered = 1;
        st->beat_started_ms = now_ms;
    }

    if (now_ms - st->beat_started_ms < tyler_effective_hold(st->current_beat, beat)) return;

    if (beat->fires_button) {
        /* The new, scriptable "exit" primitive (S536) -- called directly the instant this final
         * beat's own hold expires, no LevelExit trigger volume involved at all. */
        if (exit_fn(next_level_id, 0, now_ms)) {
            st->done = 1;
        }
        /* A failed transition (fetch error) leaves st->done=0 and beat_triggered=1 -- the next
         * tick will keep retrying exit_fn (which has its own real internal debounce, see
         * story_force_level_transition) rather than getting stuck re-dispatching the button press
         * every tick. */
        return;
    }

    st->current_beat++;
    st->beat_triggered = 0;
}

void tyler_coldopen_get_view(const TylerColdOpenState *st, unsigned int now_ms, TylerBeatView *out) {
    out->tyler_slot = st->tyler_slot;
    out->hana_slot = st->hana_slot;
    out->done = st->done;
    out->beat = -1;
    out->beat_elapsed_ms = 0;
    if (!st->active) return;
    /* Between the advance tick (current_beat++, beat_triggered = 0) and the next tick's trigger the
     * NEW beat has not started yet: keep reporting the previous beat, whose beat_started_ms is still
     * the live one. Before the very first trigger there is no beat. */
    if (st->beat_triggered) out->beat = st->current_beat;
    else if (st->current_beat > 0) out->beat = st->current_beat - 1;
    else return;
    out->beat_elapsed_ms = (now_ms >= st->beat_started_ms) ? now_ms - st->beat_started_ms : 0;
}

void tyler_voice_driver_reset(TylerVoiceDriver *d) {
    d->last_beat = -1;
    d->started_mask = 0;
}

int tyler_voice_driver_step(TylerVoiceDriver *d, const TylerBeatView *v, TylerVoiceCmd *out, int max, int *stop_all) {
    return tyler_voice_driver_step_table(d, v, g_tyler_voice_lines, g_tyler_voice_line_count,
                                         g_tyler_coldopen_beat_count, out, max, stop_all);
}

int tyler_voice_driver_step_table(TylerVoiceDriver *d, const TylerBeatView *v,
                                  const TylerVoiceLine *lines, int line_count, int beat_count,
                                  TylerVoiceCmd *out, int max, int *stop_all) {
    int n = 0, i;
    *stop_all = 0;
    if (v->beat < 0 || v->beat >= beat_count || v->done) {
        if (d->last_beat >= 0) *stop_all = 1;        /* the cold open ended (or was reset): cut what is playing */
        d->last_beat = -1;                            /* repeated "done" views then stay quiet */
        d->started_mask = 0;
        return 0;
    }
    if (v->beat != d->last_beat) {
        /* A jump of more than one beat (lost packets / a restarted run) cuts whatever is still
         * playing; the ordinary +1 step does not (lines end >= 470 ms before the next beat). */
        if (d->last_beat >= 0 && v->beat != d->last_beat + 1) *stop_all = 1;
        d->last_beat = v->beat;
        d->started_mask = 0;
    }
    for (i = 0; i < line_count && n < max; i++) {
        const TylerVoiceLine *L = &lines[i];
        int state;
        if (L->beat != v->beat || (d->started_mask & (1u << i))) continue;
        state = on_tyler_voice_line_state((int)v->beat_elapsed_ms, (int)L->offset_ms, (int)L->dur_ms);
        if (state == 0) continue;                     /* pending */
        d->started_mask |= (1u << i);                 /* mark even when over: a late joiner must never replay it */
        if (state == 2) continue;
        out[n].line_index = i;
        out[n].seek_ms = (unsigned int)on_tyler_voice_seek_ms((int)v->beat_elapsed_ms, (int)L->offset_ms);
        out[n].speaker_slot = (L->speaker == TYLER_ACTOR_TYLER) ? v->tyler_slot : v->hana_slot;
        n++;
    }
    return n;
}

/* ---- scene clock vs real clock, and the deck's beat seek (MODE_TYLER speed slider, 2026-12-19) ---- */
static int g_tyler_trigger_set = 0;
static unsigned int g_tyler_trigger_real_ms = 0;

void tyler_set_trigger_clock(unsigned int real_ms) { g_tyler_trigger_set = 1; g_tyler_trigger_real_ms = real_ms; }
unsigned int tyler_trigger_clock(unsigned int scene_ms) { return g_tyler_trigger_set ? g_tyler_trigger_real_ms : scene_ms; }

void tyler_coldopen_seek_beat(TylerColdOpenState *st, int beat, int beat_count, unsigned int now_ms) {
    if (!st || !st->active || beat_count <= 0) return;
    if (beat < 0) beat = 0;
    if (beat > beat_count - 1) beat = beat_count - 1;
    st->current_beat = beat;
    st->beat_started_ms = now_ms;
    st->beat_triggered = 0;
    st->done = 0;
}
