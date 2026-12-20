# PROTECT THE VIP

Founder real-time, 2026-12-20: *"can you work on something totally new in SHANKPIT engine? protect the VIP mode? give it a
full game treatment use shankpit fps server for server authoritative have it be 6 v 6 build out special levels in the
shankpit engine using the destructable terrain thoughtfully"*; later the same morning: *"just roll with the 2 maps that
work"*.

## What it is

A round-based 6v6 objective mode on `shank_server --vip` (`MODE_VIP` = 112). The server owns everything; the client draws
`PACKET_VIP_STATE` (30).

| | |
|---|---|
| Rules | `PARENA/stdlib/shankpit/vip_rules.prn` -> `packages/simulation/vip_rules.c` |
| Maps | `PARENA/tools/vip_maps_gen.py` -> `PARENA/stdlib/shankpit/vip_maps.prn` -> `packages/simulation/vip_maps.c` |
| Regenerate | `scripts/gen_vip_rules.sh` (runs the map generator, then the PARENA compiler) |
| Map -> level | `packages/simulation/vip_maps.h` (a map becomes an ordinary `CustomLevelData`) |
| Bot paths | `packages/simulation/vip_nav.h` (walk grid over the live collision boxes, BFS distance fields) |
| The match | `packages/simulation/vip_director.h` (phases, roles, loadouts, breach charges, extraction, bots, the packet) |
| Client | `apps/lobby/src/vip_client.c` (HUD, beacons, VIP marker, charges, freeze input, cabinet, loopback host) |
| Test | `make test-vip` (`packages/simulation/vip_director_test.c`) |

## Rules (as shipped)

- 6 a side; first to 7 round wins; the sides swap after round 6; a 6-6 goes to a decider, and the team with more match
  kills escorts in it.
- Phases: WARMUP 10 s (restarts when the first human arrives) -> FREEZE 5 s -> LIVE 2:00 -> ROUND END 6 s
  (HALF TIME 8 s after round 6) -> MATCH END 15 s -> the next map.
- One life a round. A seat filled mid-round plays from the next round.
- The VIP rotates through the escort side by seat, humans and bots alike: 260 health, the standard 100 shield, magnum or
  knife, 88% speed.
- **Extraction:** stand in a zone (radius 16) for 3 s in total. Leaving bleeds the progress back at 2 s per second.
- **Round outcome** (`vip-round-outcome`):
  - the VIP extracted: escorts win;
  - the VIP dead: assassins win;
  - every assassin dead: escorts win;
  - every escort dead: assassins win;
  - the clock runs out: assassins win.
- **Loadouts** are a per-role weapon list, because reloads refill from an unlimited reserve:
  - everyone: knife, magnum, rifle, katana, hammer;
  - escorts add the shotgun; assassins add the sniper;
  - nobody gets the rocket launcher, the flashlight or the spray can.
- **Breach charge** (one each, not the VIP):
  - Hold USE (F) for 0.4 s facing a wall within 6.5 units.
  - It refuses floors, roofs and metal.
  - Fuse 2.5 s, then `explode_splash` with 150 damage over a 9-unit radius as a rocket (x5 against brick). That opens a
    walkable hole in brick or wood and craters concrete. It hurts anyone in the radius, the planter included.
- **Points:** kill 1; VIP kill 4; extraction 4 for the VIP, 1 for each escort alive at extraction; a charge that opened a
  wall 1. The MVP is the most points at MATCH END.
- Friendly fire is off.

## The material language (every map)

| Material | Breaks? | Role in the design |
|---|---|---|
| metal | never | the skeleton: map edge, containers, monument, frames. Decides where the map can never open |
| concrete | slowly (cell 120 HP, absorbs half) | strong points: where a team holds |
| brick | yes (cell 80 HP) | the breach walls, placed where a hole makes a new route |
| wood | fast (cell 60 HP) | soft cover that wears away under rifle fire over a round |
| glass | one shot | sight without cover: storefronts, the bank front |

## Maps

![EMBASSY](vip_embassy_plan.png)

**EMBASSY** (720 x 440): the VIP walks out of a besieged embassy (west) toward a helipad (north-east) or a garage
(south-east).
- **Lanes:** the AVENUE (open, the snipers' lane), the PLAZA (a metal monument and wooden stalls that do not last) and the
  CANAL ALLEY (wooden fences).
- **Buildings:** the HOTEL (brick: breach through it), the BANK (concrete with a glass front on the avenue), the CAFES
  (brick, glass storefronts) and the WAREHOUSE (wood).
- **Breaches:** the compound's only open exit is the east gate, plus two brick sections, either side's to blow. The
  helipad's back wall is brick. The garage door is wood.

![RAILYARD](vip_railyard_plan.png)

**RAILYARD** (760 x 400): the VIP leaves a brick engine depot (doors east only; north and south walls brick).
- **The yard:** containers, some stacked two high, with a second set laid across the lanes. No lane is a straight
  sniper shot; you cross the yard in short legs.
- **The middle:** a hollow brick signal box with doors east and west that everyone wants to pass, and a wooden goods
  shed on the north lane.
- **Extractions:** the locomotive (north-east), and the road gate behind a wooden fence (south-east).

**OLD TOWN** (authored, out of the rotation): a walled town of brick houses where the route is cut through houses, a
church as the one strong point. With bots the escort won 13% of rounds: the screen cannot get ahead of the VIP through the
houses, so the VIP waits out the clock. Fix that, then add `old_town()` back to `MAPS` in `vip_maps_gen.py`.

## Bots

They fill every seat no human holds (in the server process, like TDMO's) and play through the same input path a client's
UserCmd uses.
- **The VIP** goes to the zone that is nearest by path and not seen held. It walks only when an escort is 9 cells ahead
  of it on the route. With an enemy in sight it backs away, unless it is within 45 units of the zone.
- **Escorts** walk ahead of the VIP along its own path, at 20, 36 and 52 units, one either side, with a rear guard.
- **Breachers:** one per side plants its side's authored breach, steps back and waits for it.
- **Assassins:** two hold each zone; the rest hunt the VIP's last position seen by any assassin.
- **Sight and aim:** line of sight only (checked every 4th tick, staggered). Aim error is skill-sized (NORMAL 3.2
  degrees, HARD 1.8), with a reaction time and bursts.
- **Paths:** BFS fields on a 4-unit walk grid rebuilt from `map_geo` whenever brick_world's commit serial changes. A blown
  wall is a route for every bot on the next field.

## Balance and verification

`make test-vip`, two full bot matches (one per map): escorts 11 rounds, assassins 12, 30 walls opened, both outcomes on
both maps, determinism checked.

During tuning:
- Two holders per zone on the first maps: escorts won 33%.
- One holder per zone: 94%.
- The shipped setting (two holders, VIP 260 health, the container and barricade lines across the long lanes) came out
  EMBASSY 48%, RAILYARD 42%, OLD TOWN 13%.

Also verified: a scripted UDP client (warmup -> freeze as VIP -> live), and the real lobby under Xvfb (round banner, HUD,
pips, VIP bar, live play).

Not done: a spectator camera for the dead, audio cues, OLD TOWN, play by a person, IDUNA stats.

CLEAN BUILDS FIRST.
