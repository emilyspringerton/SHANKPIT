/* bigo_barista.h -- the robot barista of HALF-LIFE COFFEE, in the lobby of NEWELL UNIVERSITY.
 *
 * Founder 2026-12-26: "I want to add ... a robot barista", "behind Half Life Coffee at the university". A six-axis arm bolted down behind the west end of
 * the bar: it takes the portafilter out of the machine, grinds, locks it in again, fetches a cup, pulls the shot, steams the milk, pours it and slides the
 * cup across. It starts when you come in, before you have asked. GOLDEN BAND's garm.h runs it: a real arm's motors, driven by policies trained on the moves,
 * so it can be shoved, and then it stands still for a moment, as such an arm does next to people. Where it stands, what it does next, what that is worth:
 * PARENA bigo_barista_rules.prn. One of them, one machine.
 *
 * Its own space (o, axes): metres from the plate it stands on, x to the guest, y to its left, z up; bigo_barista_spot takes that to the campus' units. */
#ifndef SHANKPIT_BIGO_BARISTA_H
#define SHANKPIT_BIGO_BARISTA_H
#include "../common/protocol.h"

enum { BARISTA_IDLE = 0, BARISTA_WIPE, BARISTA_GREET, BARISTA_BREW, BARISTA_CLIPS };
enum { BARISTA_HAS_NOTHING = 0, BARISTA_HAS_FILTER, BARISTA_HAS_CUP, BARISTA_HAS_JUG, BARISTA_HAS_CLOTH };
enum { BARISTA_CUP_NONE = 0, BARISTA_CUP_HAND, BARISTA_CUP_TRAY, BARISTA_CUP_PASS, BARISTA_CUP_OUT };
#define BARISTA_LINKS 6
typedef struct { float o[3], x[3], y[3], z[3]; } BaristaFrame;
typedef struct { int link; float a[3], b[3], r; } BaristaBar;      /* its body: round bars, each in the frame of its link */

typedef struct {
    int on;                                      /* it is really there: near enough to be looked at */
    int clip, tick, busy; unsigned rest_ms, rng; float left;         /* left: of a tick */
    int at, near_, ordered, greeted; unsigned greet_ms;              /* you: before it; at its end of the bar; have asked for one; have been greeted */
    int step, have, grind, shot, steam, pour, slide; float grip;       /* grip: its fingers, mm apart */
    int cup; float cup_at[3], coffee, milk; unsigned out_ms;           /* the foot of the cup; what is in it, 0..1 */
    unsigned stop_ms, guest_ms; int waits, guest;                      /* waits: somebody is in its way, or was; guest: 1 + the one of the campus' who comes for the cup */
    float lean;                                                       /* degrees it has turned to you */
    BaristaFrame link[BARISTA_LINKS], hand; float speed, off, work;    /* hand m/s; m from where it should be; share of its motors' limit */
    unsigned hit_ms; float hit_at[3];
    int made, served, hits, stops, clinks, clunks, chirps;              /* for the record, and for whoever makes the noises */
} BigoBarista;

int  bigo_barista_ready(void);                                       /* its files are there */
int  bigo_barista_brew_ticks(void);                                  /* how many ticks of a coffee, until it is served */
int  bigo_barista_policies(void);                                    /* how many of its moves have the policy they were trained with */
/* a place of its own in the campus' units (u, v, y from the campus' ground) */
void bigo_barista_spot(const float m[3], float *u, float *v, float *y);
const BaristaBar *bigo_barista_body(int *n);
void bigo_barista_place(int k, float m[3]);                          /* PARENA barista-place, metres */
#endif
