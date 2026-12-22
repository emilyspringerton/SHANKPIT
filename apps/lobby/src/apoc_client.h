/* apps/lobby/src/apoc_client.h -- APOCALYPSE_CITY on screen: cores, zones, effects and side marks in the world; the hero draft,
 * the three abilities (Q E F), both cores, both next waves, your DNA and the end of a match on the HUD. The match is
 * packages/simulation/apoc.c; the host glue (keys, guns, the city) is apoc_host.h, included by main.c. */
#ifndef SHANKPIT_APOC_CLIENT_H
#define SHANKPIT_APOC_CLIENT_H
#include "../../../packages/simulation/apoc.h"
void apoc_client_draw_world(const ApocMatch *m, const ServerState *s, int me, unsigned now_ms);
void apoc_client_hud(const ApocMatch *m, const ServerState *s, int me, unsigned now_ms);
void apoc_client_side_rgb(int side, int my_side, float rgb[3]);
/* a body too far off for the skinned one */
void apoc_client_far_body(const WarUnit *u, int my_side);
#endif
