/* actor_scenario.c -- see actor_scenario.h. */
#include "actor_scenario.h"

#include "local_game.h"   /* the real ServerState, update_entity, local_state */
#include "net_sim.h"      /* shankpit_simulate_movement_tick, the net movement contract */
#include "physics.h"      /* phys_try_melee_strike, MELEE_RANGE_SQ, WPN_STATS */
#include "witness_ai.h"   /* witness_ai_reset/spawn_citizen, the real citizen body */
#include "witness_sim.h"  /* ZONE_PUBLIC */

#include <math.h>
#include <string.h>

/* local_game.h declares these; each binary that includes that header defines its
 * own copy. This one is the headless harness, not the dedicated server. */
int g_story_cutscene_done = 0;
int g_story_outro_requested = 0;
int g_shankpit_is_server = 1;

#define ACTOR_SCENARIO_ACTOR_ID 0
#define ACTOR_SCENARIO_START_MS 1000u
#define ACTOR_SCENARIO_FIXED_MS 16u
#define ACTOR_SCENARIO_NEARBY_RADIUS_SQ (30.0f * 30.0f)
#define ACTOR_SCENARIO_MELEE_RADIUS_SQ (MELEE_RANGE_SQ + 22.0f)

static struct {
    int reset;
    int target_id;
    int attack_started;
    int tick;
    unsigned int now_ms;
} g_scenario = { 0, -1, 0, 0, 0 };

static PlayerState *scenario_actor(void) {
    if (!g_scenario.reset) return NULL;
    return &local_state.players[ACTOR_SCENARIO_ACTOR_ID];
}

static PlayerState *scenario_target(void) {
    if (!g_scenario.reset) return NULL;
    if (g_scenario.target_id <= 0 || g_scenario.target_id >= MAX_CLIENTS) return NULL;
    return &local_state.players[g_scenario.target_id];
}

static int scenario_done(void) {
    PlayerState *actor = scenario_actor();
    PlayerState *target = scenario_target();
    if (!actor || !target) return 1;
    if (actor->state == STATE_DEAD || actor->health <= 0) return 1;
    if (target->state == STATE_DEAD || target->health <= 0) return 1;
    return 0;
}

static float distance_sq(float ax, float az, float bx, float bz) {
    float dx = ax - bx, dz = az - bz;
    return dx * dx + dz * dz;
}

void actor_scenario_reset(unsigned int seed) {
    memset(&local_state, 0, sizeof local_state);
    map_count = 1;
    local_state.game_mode = MODE_ZOMBIES;
    local_state.scene_id = SCENE_STADIUM;
    local_state.server_tick = 0;

    witness_ai_reset(seed, 0);

    PlayerState *actor = &local_state.players[ACTOR_SCENARIO_ACTOR_ID];
    actor->id = ACTOR_SCENARIO_ACTOR_ID;
    actor->active = 1;
    actor->is_bot = 1;
    actor->scene_id = local_state.scene_id;
    actor->team_id = 0;
    actor->state = STATE_ALIVE;
    actor->health = 100;
    actor->shield = 0;
    actor->x = 0.0f;
    actor->y = 0.0f;
    actor->z = 0.0f;
    actor->vx = actor->vy = actor->vz = 0.0f;
    actor->yaw = 0.0f;
    actor->pitch = 0.0f;
    actor->current_weapon = WPN_KNIFE;
    actor->on_ground = 1;

    /* One witness citizen, six metres straight ahead (-Z is yaw 0's facing in
     * the attack path). The spawn is fixed, so the seed changes the citizen's
     * persona but never the scenario's geometry. */
    int target_id = witness_ai_spawn_citizen(&local_state, ZONE_PUBLIC, 40, 30,
                                             0.0f, 0.0f, -6.0f, ACTOR_SCENARIO_START_MS);
    if (target_id > 0 && target_id < MAX_CLIENTS) {
        PlayerState *target = &local_state.players[target_id];
        target->team_id = 1;
        target->health = 100;
        target->state = STATE_ALIVE;
        target->yaw = 0.0f;
        target->pitch = 0.0f;
        target->in_fwd = target->in_strafe = 0.0f;
        target->on_ground = 1;
    }

    g_scenario.reset = 1;
    g_scenario.target_id = target_id;
    g_scenario.attack_started = 0;
    g_scenario.tick = 0;
    g_scenario.now_ms = ACTOR_SCENARIO_START_MS;
}

void actor_scenario_observe(ActorScenarioObservation *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);

    PlayerState *actor = scenario_actor();
    PlayerState *target = scenario_target();
    if (!actor) return;

    out->tick = g_scenario.tick;
    out->now_ms = g_scenario.now_ms;
    out->actor_id = ACTOR_SCENARIO_ACTOR_ID;
    out->x = actor->x;
    out->y = actor->y;
    out->z = actor->z;
    out->health = actor->health;
    out->shield = actor->shield;
    out->ammo = actor->ammo[actor->current_weapon];
    out->current_weapon = actor->current_weapon;
    out->target_id = g_scenario.target_id;

    if (target) {
        out->target_health = target->health;
        out->target_x = target->x;
        out->target_z = target->z;
        float d2 = distance_sq(actor->x, actor->z, target->x, target->z);
        out->phase = d2 <= ACTOR_SCENARIO_MELEE_RADIUS_SQ ? ACTOR_SCENARIO_PHASE_ENGAGED
                                                          : ACTOR_SCENARIO_PHASE_IDLE;
    }

    for (int i = 1; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &local_state.players[i];
        if (!p->active || p->state == STATE_DEAD) continue;
        if (distance_sq(actor->x, actor->z, p->x, p->z) <= ACTOR_SCENARIO_NEARBY_RADIUS_SQ)
            out->nearby_entities++;
    }

    out->done = scenario_done();
    if (out->done) {
        out->phase = ACTOR_SCENARIO_PHASE_DONE;
        out->duel_phase = ACTOR_SCENARIO_DUEL_DONE;
    } else if (g_scenario.attack_started) {
        out->duel_phase = ACTOR_SCENARIO_DUEL_ACTIVE;
    } else {
        out->duel_phase = ACTOR_SCENARIO_DUEL_IDLE;
    }
}

void actor_scenario_step(const ActorScenarioAction *action, ActorScenarioStepResult *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);

    if (!g_scenario.reset) {
        out->reject_reason = "not_reset";
        return;
    }
    if (!action) {
        out->reject_reason = "missing_action";
        actor_scenario_observe(&out->observation);
        return;
    }
    if (scenario_done()) {
        out->done = 1;
        out->reject_reason = "scenario_done";
        actor_scenario_observe(&out->observation);
        return;
    }

    PlayerState *actor = scenario_actor();
    PlayerState *target = scenario_target();

    switch (action->type) {
    case ACTOR_SCENARIO_MOVE: {
        if (!isfinite(action->forward) || !isfinite(action->strafe) ||
            action->forward < -1.0f || action->forward > 1.0f ||
            action->strafe < -1.0f || action->strafe > 1.0f) {
            out->reject_reason = "invalid_move_axis";
            actor_scenario_observe(&out->observation);
            return;
        }

        float old_x = actor->x, old_z = actor->z;
        actor->in_fwd = action->forward;
        actor->in_strafe = action->strafe;
        actor->in_jump = 0;
        shankpit_simulate_movement_tick(actor, g_scenario.now_ms);
        if (target) {
            target->in_fwd = 0.0f;
            target->in_strafe = 0.0f;
            target->in_jump = 0;
            shankpit_simulate_movement_tick(target, g_scenario.now_ms);
        }
        if (distance_sq(old_x, old_z, actor->x, actor->z) > 0.000001f)
            out->events |= ACTOR_SCENARIO_EVENT_MOVED;
        break;
    }

    case ACTOR_SCENARIO_ATTACK: {
        		if (!target || (action->target_id >= 0 && action->target_id != g_scenario.target_id)) {
            out->reject_reason = "invalid_target";
            actor_scenario_observe(&out->observation);
            return;
        }
        if (target->state == STATE_DEAD || target->health <= 0) {
            out->reject_reason = "target_defeated";
            actor_scenario_observe(&out->observation);
            return;
        }

        /* The real melee path, including its reach and facing check. It is the
         * same function the live match uses, not a scenario-only damage check. */
        int hit = phys_try_melee_strike(actor, local_state.players,
                                       WPN_STATS[WPN_KNIFE].dmg, 12, 0,
                                       g_scenario.now_ms, 2000u);
        if (!hit) {
            out->reject_reason = "target_out_of_range";
            actor_scenario_observe(&out->observation);
            return;
        }

        g_scenario.attack_started = 1;
        out->events |= ACTOR_SCENARIO_EVENT_HIT;
        out->reward_or_outcome = 1.0f;
        if (target->state == STATE_DEAD || target->health <= 0) {
            out->events |= ACTOR_SCENARIO_EVENT_TARGET_DEFEATED;
            out->reward_or_outcome = 3.0f;
            out->done = 1;
        }
        break;
    }

    default:
        out->reject_reason = "unknown_action";
        actor_scenario_observe(&out->observation);
        return;
    }

    if (actor->state == STATE_DEAD || actor->health <= 0) {
        out->events |= ACTOR_SCENARIO_EVENT_ACTOR_DEFEATED;
        out->reward_or_outcome = -1.0f;
        out->done = 1;
    }

    g_scenario.tick++;
    g_scenario.now_ms += ACTOR_SCENARIO_FIXED_MS;

    out->accepted = 1;
    out->reject_reason = NULL;
    actor_scenario_observe(&out->observation);
    if (out->observation.done) out->done = 1;
}
