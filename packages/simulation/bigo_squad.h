/* bigo_squad.h -- The Men as a squad (BIG_O).
 *
 * Founder 2026-12-25: "even the 1 and 2 wrench response .... the men are pretty non dynamic characters to fight currently lets have it more like the squad
 * of commandos from half life 1 or 2 ... 3 wrenches should be like a hit squad like a swat team". docs2/specs/BIGO_SQUADS.md.
 *
 * ONE HEAD FOR ALL OF THEM. witness_ai.c walks and shoots each of The Men; this file says who does what, once a tick, from what all of them know
 * together. What one sees, they all know. Only a few may fire at a time (squad-slots); the others use that: they go round you, get behind things, change
 * magazines, come nearer while somebody else keeps your head down, and throw something when you sit still. They say what they do, over the radio, and you
 * can hear and read it: that is what makes it a fight with somebody and not with a number.
 *
 * Every number and the choice itself: PARENA stdlib/shankpit/bigo_squad_rules.prn. The tape keeps SquadMan and SquadNade as they are. */
#ifndef SHANKPIT_BIGO_SQUAD_H
#define SHANKPIT_BIGO_SQUAD_H

#include "../common/protocol.h"
#include "../world/bigo_city.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SQUAD_MAX 12
#define SQUAD_NADES 3
enum { SQUAD_NOBODY = 0, SQUAD_SUIT, SQUAD_LEAD, SQUAD_PUMP, SQUAD_RIFLE, SQUAD_RAM, SQUAD_SHIELD, SQUAD_EYE, SQUAD_KITS };      /* squad-kit's numbers */
enum { SQUAD_NEW = 0, SQUAD_FIGHT, SQUAD_FLANK, SQUAD_COVER, SQUAD_PIN, SQUAD_BOUND, SQUAD_WATCH, SQUAD_RUSH, SQUAD_SWEEP, SQUAD_AIM, SQUAD_COME, /* squad-job's numbers; and these are not its business */
       SQUAD_THROW, SQUAD_EVADE, SQUAD_BLADE, SQUAD_JOBS };
/* what they say. bigo_squad_words has the words */
enum { SAY_NOTHING = 0, SAY_CONTACT, SAY_LEFT, SAY_RIGHT, SAY_COVERED, SAY_NADE, SAY_RELOAD, SAY_DOWN, SAY_HIT, SAY_FORWARD, SAY_RUSH, SAY_LOST, SAY_PIN, SAY_RUN, SAY_SILENCED, SAY_HELI, SAY_COUNT };

typedef struct {
    int slot, kit, job, say;               /* his player slot, 0 = nobody; what he is; what he is doing; the last thing he said */
    unsigned say_ms, job_ms;
    float aim_x, aim_y, aim_z; unsigned aim_ms;      /* the red light: where it is, since when; 0 = it is off */
    /* his own business */
    float goal_x, goal_z, from_x, from_z, last_x, last_z; int side, half, mag, hp, max_hp, hurt, bursts, tries, shield;
    unsigned hurt_ms, flinch_ms, reload_ms, think_ms, rush_ms, turn_ms, moved_ms, flank_ms;
} SquadMan;
typedef struct { int on; float x, y, z, vx, vy, vz, to_x, to_y, to_z; unsigned blow_ms, thrown_ms; int rests, bounces, level; } SquadNade;      /* on: 1 in the air, 2 on the ground */

typedef struct {
    SquadMan man[SQUAD_MAX];
    SquadNade nade[SQUAD_NADES];
    unsigned char look[MAX_CLIENTS];       /* the kit of whoever is in that slot, alive or lying there */
    int here, came, level;                 /* how many of them there are; how many have come since they were last none */
    /* what they know */
    int sees; float seen_x, seen_y, seen_z; unsigned seen_ms, met_ms;      /* how many see you now; where you were when one last did, and when; since when they are at it */
    float still_x, still_z; unsigned still_ms, hidden_ms;                  /* you have not been further than a few steps from there since; behind something since */
    unsigned nade_ms, radio_ms, said_ms[SAY_COUNT];                        /* the next one may be thrown; the radio is busy until; when each was said last */
    int said, threw, blew, flanked, rushed, pinned, reloaded, evaded, aimed, hits, clangs, broke;      /* what they did (sounds, tests) */
} BigoSquad;

const char *bigo_squad_words(int say);
const char *bigo_squad_kit_name(int kit);
SquadMan *bigo_squad_man(BigoSquad *q, int slot);
/* how a thrown thing feels the world (physics.h phys_solid_ray: BigoFeelFn's shape); NULL: it falls flat */
typedef int (*SquadFeelFn)(const float o[3], const float d[3], float *t, float n[3]);
void bigo_squad_feel(SquadFeelFn fn);
/* a shot of yours along (dx, dz) at the one in `slot`: 1 = it is his shield it meets */
int  bigo_squad_shielded(const BigoSquad *q, const PlayerState *p, float dx, float dz);
/* a shot worth `damage` along (dx, dz) at the one in `slot`: what gets through to him */
int  bigo_squad_ward(BigoSquad *q, PlayerState *p, float dx, float dz, int damage);

#ifdef __cplusplus
}
#endif
#endif
