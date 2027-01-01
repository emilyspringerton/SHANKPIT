/* apps/lobby/src/bigo_bodies.h -- the enemies' own character models, drawn as skins (main.c's skins switch, SKIN_THE_MEN and on).
 *
 * Founder 2026-12-22: "make sure we have separate character models for the men dont use the manechin use the shankpit skins
 * system make sure we have separate models for the different enemy types", and about the strains: "we need enemies of those
 * colors that have those abilities ... we cant tell".
 *
 * Box models like every other skin, feet at the origin, facing +z. Drawn about 7 of their own units tall, and that times HUMANOID_SIZE
 * (packages/common/humanoid.h) in the world: hands, grips and drops in a pose are in their units. Each is a different
 * SHAPE before it is a colour: you know a TITAN by its shoulders and a CLIMBER by its arms at 80 m, in the dark. What each
 * strain looks like in words is bigo_run_strain_look (bigo_run.c); keep the two the same. */
#ifndef SHANKPIT_BIGO_BODIES_H
#define SHANKPIT_BIGO_BODIES_H

#include "../../../packages/simulation/citizen_avatar.h"

enum { BIGO_BODY_MEN = 0,                 /* dark suit, white shirt, hat and glasses, a pistol */
       BIGO_BODY_SHAMBLER, BIGO_BODY_WALKER, BIGO_BODY_RUNNER, BIGO_BODY_BRUTE, BIGO_BODY_ALPHA,          /* the wild horde, by class: ash */
       BIGO_BODY_FROST, BIGO_BODY_ROT, BIGO_BODY_JITTER, BIGO_BODY_TITAN, BIGO_BODY_CLIMBER,              /* the strains */
       BIGO_BODY_SCIENTIST,               /* lab coat, goggles, a tank of their strain on the back */
       BIGO_BODY_CITIZEN,                 /* anybody else: whoever `who` is (citizen_avatar.h). For now they are all pirates */
       BIGO_BODY_HANA,                    /* a long dark coat, black hair cut straight; look 1: with a black case in her hand */
       BIGO_BODY_YOU,                     /* THE BIG O: green, orange eyes, a long violet coat with the hood up and his mark on the back */
       BIGO_BODY_SQUAD,                   /* The Men when they mean it: a helmet, a plate over the shirt and the tie, knees and elbows, the glasses */
       BIGO_BODY_COUNT };

#define BIGO_BODY_FOLK (MAX_CLIENTS + 32 + 10 + 1)  /* from here on: people at work (bigo_office.h) */
#define BIGO_BODY_CAMPUS (BIGO_BODY_FOLK + 40)      /* and at the university (bigo_campus_life.h) */
#define BIGO_BODY_MIRROR (BIGO_BODY_CAMPUS + 112)    /* you, in the WARDROBE */
#define BIGO_BODY_IDS (BIGO_BODY_MIRROR + 1)         /* the players, your own horde (bigo_run.h's clones), who waits for a taxi (its fares), who waits for you (STORY), and them */
enum { BIGO_HOLDS_NOTHING = 0, BIGO_HOLDS_CUP, BIGO_HOLDS_PAPERS, BIGO_HOLDS_PISTOL, BIGO_HOLDS_CASE, BIGO_HOLDS_TRAY, BIGO_HOLDS_FOOD, BIGO_HOLDS_PHONE };      /* tray: with something on it, in both hands. food: a bowl, and it is being eaten */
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
    int look;                  /* HANA's: 1 = with the case. YOURS: BIGO_WEARS_* */
    const CitizenAvatar *who;  /* who this is, or was: a citizen's face and clothes, and what is left of them on one of the dead. NULL: nobody in particular */
    float sit;                 /* 0..1: on a chair (a seat 1.7 high under them) */
    float talk, type, cower;   /* 0..1: hands that go with the words; both on a keyboard; down with the arms over the head */
    int holds;                 /* BIGO_HOLDS_* */
    float turn;                /* the head: degrees to the left */
    int blade;                 /* a katana in both hands (main.c draws it): the arms go to */
    float grip[3], along[3];   /* its guard, and the way the blade points, in the body's own frame (feet at the origin, +z forward) */
    float drop, bend, roll;    /* the hips come down this far, over bent knees; the back bends forward and tips to its left, degrees (bend and roll: with drop, hands or fold) */
    float splay;               /* with drop: his feet that much apart, degrees a leg */
    int feet; float foot[2][2];        /* with drop: 1 the right foot is foot[0], 2 the left one foot[1]: how much lower than where he stands, how far ahead */
    float fold;                /* 0..1: the legs drawn up, swinging over something */
    int ease;                  /* one of The Men on a door: his pistol is put away, his hands are one over the other before him */
    int kit;                   /* The Men in a squad: SQUAD_* (bigo_squad.h), what he carries; 0 = the pistol */
    float aim, kick;           /* that gun: 0 held low across him .. 1 at his shoulder, along pitch; 0..1 it has just gone off */
    int hands;                 /* 1 the right one goes to hand[0], 2 the left one to hand[1], in the same frame as grip */
    float hand[2][3];
    float up;                  /* world units: this far off the ground, pulled up on something (cover) */
    int crate;                 /* that is a crate he stands on (HUMANOID_CRATE): it is drawn too */
    int framed;                /* whoever calls has scaled the matrix already (hero_you.h: he draws a gun in it too) */
} BigoBodyPose;

/* what THE BIG O has on: the phone's WARDROBE, in its order (packages/common/phone.h, BP_COSTUME_NAMES) */
enum { BIGO_WEARS_COAT = 0, BIGO_WEARS_SUIT, BIGO_WEARS_SMOCK, BIGO_WEARS_OVERALLS, BIGO_WEARS_FIELD, BIGO_WEARS_COUNT };
const float *bigo_wears_sleeve(int wears);      /* for his own eyes (ink_gun_sleeve); NULL: the coat */
const char *bigo_body_name(int body);
void bigo_body_draw(int body, const BigoBodyPose *p);
/* a debug view (SHANKPIT_BIGO_PEOPLESHOW): 1 eight people, 2 every job, doing it, 3 five people and what becomes of them. They stand along +x, looking at +z */
void bigo_bodies_show(int which, unsigned now_ms);

#endif
