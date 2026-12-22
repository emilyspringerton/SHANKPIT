/* bigo_war.h -- BIG_O WAR: two sides, two hordes, one avenue, and the city's own dead between them.
 *
 * Founder 2026-12-22: "how do we evolve it into a multi player pvp wehere your horder fights my horde" ... "3 teams nueuteral
 * and the pvpers it can be a bit like dota".
 *
 * The horde here is NOT player slots. The single-player director puts every zombie in a PlayerState (MAX_CLIENTS is 70 and
 * it wants up to 40 of them for one hero); two hordes and the neutral dead do not fit there. A WarUnit is about 60 bytes and
 * 9 on the wire, and the whole war is one struct with no globals: a server can own it, and a trainer can run many at once.
 *
 * Plain C: no SDL, no ServerState, no sockets. The host owns the players: it says where they are, tells the war what they
 * hit, and takes the bites. Every number is PARENA (stdlib/shankpit/bigo_war_rules.prn; the strains are bigo_run_rules.prn). */
#ifndef BIGO_WAR_H
#define BIGO_WAR_H
#include "bigo_city.h"

#define WAR_UNITS_MAX 128
#define WAR_HEROES_MAX 20
#define WAR_STRAINS 6             /* BIGO_STRAINS: 0 none, FROST, ROT, JITTER, TITAN, CLIMBER */
#define WAR_NEUTRAL 2             /* sides: 0, 1, and nobody's */

typedef struct {
    int alive, side, strain, hp, max_hp;
    float x, y, z, yaw;
    unsigned bite_ms, frost_until_ms, rot_until_ms, rot_ms, stun_until_ms;
    int hurt;                     /* gathered during a tick, landed at its end: neither side strikes first */
    int hurt_frost, hurt_rot;
} WarUnit;

typedef struct { int active, side, hidden; float x, y, z; } WarHero;   /* the host fills these in before every tick */

typedef struct {
    int core_hp;
    int kills, kills_banked;      /* all of them; those not yet walking in a wave */
    int dna[WAR_STRAINS], spliced[WAR_STRAINS];
    int order[16], spliced_n;     /* the splices carried, oldest first (war-splice-room of them) */
    int sent, waves;
} WarSide;

/* a unit bit hero h (index into heroes) */
typedef void (*WarBiteFn)(void *user, int h, int damage, int strain);

typedef struct {
    unsigned seed, rng, start_ms, now_ms, next_wave_ms, next_neutral_ms;
    int flip;                     /* which end the bodies think from this tick */
    int over, winner;             /* winner: 0, 1, or -1 a draw */
    WarSide side[2];
    WarUnit units[WAR_UNITS_MAX];
    WarHero heroes[WAR_HEROES_MAX];
    float core_x[2], core_z[2];
    const BigoCity *city;
    WarBiteFn bite;
    void *user;
} BigoWar;

void bigo_war_start(BigoWar *w, const BigoCity *city, unsigned seed, unsigned now_ms, WarBiteFn bite, void *user);
void bigo_war_tick(BigoWar *w, unsigned now_ms);
/* a player of this side hit unit u; 1 if it died of it (the kill, and its strand, are theirs) */
int  bigo_war_hit(BigoWar *w, int u, int amount, int side);
/* a player shot this core. It only counts while a body of the other side's horde stands by it (1), else 0 */
int  bigo_war_shoot_core(BigoWar *w, int core_side, int amount);
int  bigo_war_sieged(const BigoWar *w, int core_side);
/* damage past that rule (the horde's own bites) */
void bigo_war_hit_core(BigoWar *w, int core_side, int amount);
int  bigo_war_count(const BigoWar *w, int side);
/* what the next wave of a side would be: out[strain] = bodies. The HUD's warning, for both sides. Returns the total */
int  bigo_war_next_wave(const BigoWar *w, int side, int out[WAR_STRAINS]);

/* The wire: a header and 9 bytes a body, all of it under one ethernet packet. */
#define WAR_WIRE_HEADER 28
#define WAR_WIRE_UNIT 9
#define WAR_WIRE_MAX (WAR_WIRE_HEADER + WAR_UNITS_MAX * WAR_WIRE_UNIT)
int  bigo_war_pack(const BigoWar *w, unsigned char *out, int cap);      /* bytes, 0 if it does not fit */
int  bigo_war_unpack(BigoWar *w, const unsigned char *in, int len);     /* 1 if well formed; else w is untouched */
#endif
