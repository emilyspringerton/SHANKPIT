/* actor_scenario.h -- VS0's deterministic, headless, step-able Hamr World seam.
 *
 * One repeatable scenario: an AI actor (player slot 0) and one witness citizen
 * (a real witness_ai body) in the same scene. reset/observe/step never touch SDL,
 * the window, the renderer or hardware input; the scenario is driven entirely by
 * typed actions, and every action is validated by the same physics/combat code
 * the live server uses.
 *
 * PHASE/GAME/Duel phases:
 *   phase      -- what the scenario body can see right now (IDLE/ENGAGED/DONE)
 *   duel_phase -- what the actor has actually committed to (IDLE/ACTIVE/DONE);
 *                 joining a duel is the first ATTACK, not merely being near.
 *
 * This header deliberately exposes plain C types, so a C test, a Go cgo bridge or
 * a PARENA host can all consume the same observation without C++/SDL leakage.
 */
#ifndef ACTOR_SCENARIO_H
#define ACTOR_SCENARIO_H

#include <stdint.h>

#define ACTOR_SCENARIO_PHASE_IDLE 0
#define ACTOR_SCENARIO_PHASE_ENGAGED 1
#define ACTOR_SCENARIO_PHASE_DONE 2

#define ACTOR_SCENARIO_DUEL_IDLE 0
#define ACTOR_SCENARIO_DUEL_ACTIVE 1
#define ACTOR_SCENARIO_DUEL_DONE 2

#define ACTOR_SCENARIO_EVENT_NONE 0u
#define ACTOR_SCENARIO_EVENT_MOVED (1u << 0)
#define ACTOR_SCENARIO_EVENT_HIT (1u << 1)
#define ACTOR_SCENARIO_EVENT_TARGET_DEFEATED (1u << 2)
#define ACTOR_SCENARIO_EVENT_ACTOR_DEFEATED (1u << 3)

typedef enum {
    ACTOR_SCENARIO_MOVE = 0,
    ACTOR_SCENARIO_ATTACK = 1
} ActorScenarioActionType;

/* MOVE uses forward/strafe in [-1, 1] (the same axes a human sends).
 * ATTACK uses target_id; -1 means "the scenario's own target". */
typedef struct {
    ActorScenarioActionType type;
    float forward;
    float strafe;
    int target_id;
} ActorScenarioAction;

typedef struct {
    int tick;
    unsigned int now_ms;
    int actor_id;
    float x, y, z;
    int health;
    int shield;
    int ammo;
    int current_weapon;
    int target_id;
    int target_health;
    float target_x, target_z;
    int nearby_entities;
    int phase;
    int duel_phase;
    int done;
} ActorScenarioObservation;

typedef struct {
    ActorScenarioObservation observation;
    unsigned int events;
    float reward_or_outcome;
    int done;
    int accepted;
    const char *reject_reason;
} ActorScenarioStepResult;

/* Zeroes the scenario and seeds the owned witness simulation. The same seed
 * always produces the same citizen, the same placement and the same observation
 * sequence for the same action sequence. */
void actor_scenario_reset(unsigned int seed);

/* Pure read: never advances the clock or mutates the scenario. */
void actor_scenario_observe(ActorScenarioObservation *out);

/* Validates one typed action through authoritative movement/combat rules.
 * A rejected action is transactional: it changes no health, position or clock. */
void actor_scenario_step(const ActorScenarioAction *action, ActorScenarioStepResult *out);

#endif
