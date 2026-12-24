/* apps/lobby/src/bigo_bodies.h -- the enemies' own character models, drawn as skins (main.c's skins switch, SKIN_THE_MEN and on).
 *
 * Founder 2026-12-22: "make sure we have separate character models for the men dont use the manechin use the shankpit skins
 * system make sure we have separate models for the different enemy types", and about the strains: "we need enemies of those
 * colors that have those abilities ... we cant tell".
 *
 * Box models like every other skin, about 7 units tall (the hitbox), feet at the origin, facing +z. Each is a different
 * SHAPE before it is a colour: you know a TITAN by its shoulders and a CLIMBER by its arms at 80 m, in the dark. What each
 * strain looks like in words is bigo_run_strain_look (bigo_run.c); keep the two the same. */
#ifndef SHANKPIT_BIGO_BODIES_H
#define SHANKPIT_BIGO_BODIES_H

enum { BIGO_BODY_MEN = 0,                 /* dark suit, white shirt, hat and glasses, a pistol */
       BIGO_BODY_SHAMBLER, BIGO_BODY_WALKER, BIGO_BODY_RUNNER, BIGO_BODY_BRUTE, BIGO_BODY_ALPHA,          /* the wild horde, by class: ash */
       BIGO_BODY_FROST, BIGO_BODY_ROT, BIGO_BODY_JITTER, BIGO_BODY_TITAN, BIGO_BODY_CLIMBER,              /* the strains */
       BIGO_BODY_SCIENTIST,               /* lab coat, goggles, a tank of their strain on the back */
       BIGO_BODY_CITIZEN,                 /* somebody who wants a taxi: ordinary clothes, a cap or hair, a bag */
       BIGO_BODY_HANA,                    /* a long dark coat, black hair cut straight; look 1: with a black case in her hand */
       BIGO_BODY_COUNT };

#define BIGO_BODY_IDS (MAX_CLIENTS + 32 + 10 + 1)   /* the players, your own horde (bigo_run.h's clones), who waits for a taxi (its fares), and who waits for you (STORY) */
typedef struct {
    int id;                    /* whose legs these are (0..BIGO_BODY_IDS-1): the walk is kept per body */
    float x, y, z;             /* where it is: the feet step with the ground it covers */
    unsigned now_ms;
    float attack;              /* 0..1: a bite, a shot */
    float lift;                /* 0..1: both arms overhead, holding somebody up */
    float tumble;              /* degrees: above 0 head over heels about its middle, below 0 on its back on the ground */
    float pitch;               /* aim, degrees */
    int airborne, dead;
    float scale;               /* 1 = the ordinary size */
    float light;               /* 0..1 */
    float mark[3];             /* the scientist's strain colour */
    float rim[4];              /* outline colour; rim[3] = 0: none */
    float wave;                /* 0..1: one arm up, waving */
    int look;                  /* the citizen's: whose clothes, any number */
    int blade;                 /* a katana in both hands (main.c draws it): the arms go to */
    float grip[3], along[3];   /* its guard, and the way the blade points, in the body's own frame (feet at the origin, +z forward) */
} BigoBodyPose;

const char *bigo_body_name(int body);
void bigo_body_draw(int body, const BigoBodyPose *p);

#endif
