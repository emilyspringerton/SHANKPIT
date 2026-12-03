/* actor_scenario_test.c -- VS0's deterministic headless scenario.
 * Build/run: make test-actor-scenario. No SDL, no window, no renderer, no input. */
#include "actor_scenario.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static int same_obs(const ActorScenarioObservation *a, const ActorScenarioObservation *b) {
    return a->tick == b->tick &&
           a->now_ms == b->now_ms &&
           a->actor_id == b->actor_id &&
           a->x == b->x && a->y == b->y && a->z == b->z &&
           a->health == b->health && a->shield == b->shield &&
           a->ammo == b->ammo && a->current_weapon == b->current_weapon &&
           a->target_id == b->target_id && a->target_health == b->target_health &&
           a->target_x == b->target_x && a->target_z == b->target_z &&
           a->nearby_entities == b->nearby_entities &&
           a->phase == b->phase && a->duel_phase == b->duel_phase &&
           a->done == b->done;
}

static int same_reason(const ActorScenarioStepResult *a, const ActorScenarioStepResult *b) {
    if (a->reject_reason == NULL || b->reject_reason == NULL)
        return a->reject_reason == b->reject_reason;
    return strcmp(a->reject_reason, b->reject_reason) == 0;
}

static int same_step(const ActorScenarioStepResult *a, const ActorScenarioStepResult *b) {
    return same_obs(&a->observation, &b->observation) &&
           a->events == b->events &&
           a->reward_or_outcome == b->reward_or_outcome &&
           a->done == b->done &&
           a->accepted == b->accepted &&
           same_reason(a, b);
}

static ActorScenarioAction move_action(float forward, float strafe) {
    ActorScenarioAction a;
    memset(&a, 0, sizeof a);
    a.type = ACTOR_SCENARIO_MOVE;
    a.forward = forward;
    a.strafe = strafe;
    a.target_id = -1;
    return a;
}

static ActorScenarioAction attack_action(int target_id) {
    ActorScenarioAction a;
    memset(&a, 0, sizeof a);
    a.type = ACTOR_SCENARIO_ATTACK;
    a.target_id = target_id;
    return a;
}

/* One complete scripted run. The caller owns the observations/results so it can
 * compare two runs field for field. */
static void scripted_run(unsigned int seed, ActorScenarioObservation obs[2],
                         ActorScenarioStepResult res[7]) {
    actor_scenario_reset(seed);
    actor_scenario_observe(&obs[0]);

    for (int i = 0; i < 5; i++) {
        ActorScenarioAction a = move_action(0.5f, 0.0f);
        actor_scenario_step(&a, &res[i]);
    }
    ActorScenarioAction attack = attack_action(-1);
    actor_scenario_step(&attack, &res[5]);
    actor_scenario_step(&attack, &res[6]); // after done: must reject
    actor_scenario_observe(&obs[1]);
}

int main(void) {
    /* ---- the scenario starts IDLE, with one nearby witness body ---- */
    actor_scenario_reset(1234u);
    ActorScenarioObservation o;
    actor_scenario_observe(&o);
    CHECK(o.actor_id == 0, "actor id %d", o.actor_id);
    CHECK(o.target_id > 0, "target id %d", o.target_id);
    CHECK(o.target_health == 100, "target health %d", o.target_health);
    CHECK(o.health == 100, "actor health %d", o.health);
    CHECK(o.nearby_entities == 1, "nearby entities %d", o.nearby_entities);
    CHECK(o.phase == ACTOR_SCENARIO_PHASE_ENGAGED, "phase %d", o.phase);
    CHECK(o.duel_phase == ACTOR_SCENARIO_DUEL_IDLE, "duel phase %d", o.duel_phase);
    CHECK(!o.done, "fresh scenario is done");
    printf("PASS: reset(1234) -> idle duel, target in reach, one nearby entity\n");

    /* ---- movement is accepted and actually changes the body's place ---- */
    ActorScenarioObservation before = o;
    ActorScenarioAction mv = move_action(1.0f, 0.0f);
    ActorScenarioStepResult sr;
    actor_scenario_step(&mv, &sr);
    CHECK(sr.accepted, "move rejected: %s", sr.reject_reason ? sr.reject_reason : "-");
    CHECK((sr.events & ACTOR_SCENARIO_EVENT_MOVED) != 0, "move produced no MOVED event");
    CHECK(sr.observation.x != before.x || sr.observation.z != before.z, "move did not change position");
    printf("PASS: MOVE accepted and moved the actor from (%.2f,%.2f) to (%.2f,%.2f)\n",
           before.x, before.z, sr.observation.x, sr.observation.z);

    /* ---- one attack ends the duel through the real melee/combat path ---- */
    ActorScenarioAction atk = attack_action(-1);
    actor_scenario_step(&atk, &sr);
    CHECK(sr.accepted, "attack rejected: %s", sr.reject_reason ? sr.reject_reason : "-");
    CHECK((sr.events & ACTOR_SCENARIO_EVENT_HIT) != 0, "attack produced no HIT event");
    CHECK((sr.events & ACTOR_SCENARIO_EVENT_TARGET_DEFEATED) != 0, "attack did not defeat the target");
    CHECK(sr.observation.target_health <= 0, "target health %d", sr.observation.target_health);
    CHECK(sr.done && sr.observation.done, "duel did not finish");
    CHECK(sr.observation.duel_phase == ACTOR_SCENARIO_DUEL_DONE, "duel phase %d", sr.observation.duel_phase);
    CHECK(sr.reward_or_outcome >= 3.0f, "kill reward %.2f", sr.reward_or_outcome);
    printf("PASS: ATTACK hit and finished the duel (target health=%d, reward=%.2f)\n",
           sr.observation.target_health, sr.reward_or_outcome);

    /* ---- repeated attacks after done are rejected transactionally ---- */
    ActorScenarioObservation finished = sr.observation;
    actor_scenario_step(&atk, &sr);
    CHECK(!sr.accepted, "attack after done was accepted");
    CHECK(sr.reject_reason && strcmp(sr.reject_reason, "scenario_done") == 0,
          "attack after done reason %s", sr.reject_reason ? sr.reject_reason : "(null)");
    CHECK(same_obs(&finished, &sr.observation), "rejected attack mutated the observation");
    printf("PASS: action after DONE rejected as scenario_done with no mutation\n");

    /* ---- invalid typed actions are rejected and change nothing ---- */
    actor_scenario_reset(99u);
    ActorScenarioObservation clean, after;
    actor_scenario_observe(&clean);
    ActorScenarioAction bad = move_action(4.0f, 0.0f);
    actor_scenario_step(&bad, &sr);
    CHECK(!sr.accepted, "out-of-range move axis was accepted");
    CHECK(sr.reject_reason && strcmp(sr.reject_reason, "invalid_move_axis") == 0,
          "bad axis reason %s", sr.reject_reason ? sr.reject_reason : "(null)");
    actor_scenario_observe(&after);
    CHECK(same_obs(&clean, &after), "rejected move mutated the observation");
    printf("PASS: invalid move axis rejected as invalid_move_axis with no mutation\n");

    actor_scenario_reset(100u);
    ActorScenarioAction bad_target = attack_action(99);
    actor_scenario_step(&bad_target, &sr);
    CHECK(!sr.accepted, "invalid target was accepted");
    CHECK(sr.reject_reason && strcmp(sr.reject_reason, "invalid_target") == 0,
          "bad target reason %s", sr.reject_reason ? sr.reject_reason : "(null)");
    printf("PASS: invalid attack target rejected as invalid_target\n");

    /* ---- same seed + same actions == identical observations and events ---- */
    	ActorScenarioObservation run_a_obs[2], run_b_obs[2];
	ActorScenarioStepResult run_a[7], run_b[7];
	scripted_run(1234u, run_a_obs, run_a);
	scripted_run(1234u, run_b_obs, run_b);
	CHECK(same_obs(&run_a_obs[0], &run_b_obs[0]), "two runs differ at reset observation");
	CHECK(same_obs(&run_a_obs[1], &run_b_obs[1]), "two runs differ at final observation");
	for (int i = 0; i < 7; i++) {
        CHECK(same_step(&run_a[i], &run_b[i]), "two runs differ at step %d", i);
    }
    printf("PASS: seed 1234 + the same action sequence produced identical observations and events\n");

    if (fails) {
        printf("FAILED: %d check(s)\n", fails);
        return 1;
    }
    printf("ALL PASS\n");
    return 0;
}
