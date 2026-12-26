/* bigo_traffic.h -- people driving about in STORY's streets (founder 2026-12-24: "GTA style open world").
 *
 * They keep to the right of the street, bends and all, slow down for a corner, stop for whoever is in front of them, sound the horn and
 * after a while go round. A shot, a bang or a knock and they are off. Walk up to one that is not going too fast and F has you behind
 * the wheel and them in the road. Each is a car of the run's (bigo_cars.c) with a driver who is nobody else's: a slot in the players'
 * table for the pedals, whom the city's own people, the dead and The Men do not know about. Numbers: PARENA story_rules.prn, traffic-*. */
#ifndef SHANKPIT_BIGO_TRAFFIC_H
#define SHANKPIT_BIGO_TRAFFIC_H

typedef struct {
    int man;                                   /* the driver's slot, 0 = no driver of ours in this car */
    int i, j, hx, hz;                          /* the crossing behind them, and the way they are going along the grid */
    int turn;                                  /* at the next: 0 not made up their mind, 1 straight on, 2 right, 3 left */
    int wait_ms, round_ms, stuck_ms, back_ms, tries;
    int hull;                                  /* the last time we looked */
    unsigned scared_ms, honk_ms;               /* scared until; the last time they leaned on the horn */
} BigoDriver;
typedef struct {
    BigoDriver d[16];                          /* by the car's slot (MAX_BUGGIES) */
    unsigned next_ms, rng, last_ms; int came, taken, wrecked_was;
    int only;                                  /* tests and debug views: everybody drives this kind (+ 1) */
} BigoTraffic;
#endif
