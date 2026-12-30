/* ink_guns.h -- every weapon as a model, in the drawn look of ink_model.h. One set for both views: your hands, and everyone else's. */
#ifndef SHANKPIT_INK_GUNS_H
#define SHANKPIT_INK_GUNS_H

typedef struct {
    float recoil;       /* 0..1: the hammer falls, a cylinder turns, a slide runs back */
    float light;        /* 0..1 */
    int hands;          /* draw the hands that hold it; 2: without their arms (ink_gun_arm draws those) */
    float spray[3];     /* the spray can's paint */
    float flash;        /* 0..1: fire at the muzzle */
    int legend;         /* the katana: which of the three, 0 = none of them (sword_legend_rules.prn) */
    float draw;         /* the bow: how far the string is back, 0..1 */
    float nock;         /* and the arrow: 0 there, 1 not on the string yet, between: it is being put there */
    float push[3];      /* the first-person view only: moved right, up, towards the eye */
    float tip, turn, roll;   /* and turned about the grip: degrees muzzle up, muzzle left, clockwise */
} InkGunPose;

#define INK_SMG 64      /* The Men's: not one of yours */
/* gun space: the grip at the origin, +z out of the muzzle, +y up. Lengths are about 3 (a rifle) to 1.8 (a revolver) */
void ink_gun_draw(int weapon_id, const InkGunPose *p);
void ink_gun_hold(int weapon_id);                              /* moves the matrix from another player's hand (+z forward) to gun space */
void ink_gun_viewmodel(int weapon_id, const InkGunPose *p);    /* in eye space, where your right hand is: matrix as it stands, -z forward */

void ink_gun_arm(const float hand[3], const float to[3], float scale, float light);   /* a forearm from a hand to where it goes off the screen */
void ink_gun_sleeve(const float rgb[3]);                        /* the colour of his sleeves from here on; NULL: his own coat */
void ink_arrow(float light);                                    /* an arrow, nock at the origin, 2.4 long along +z */

#endif
