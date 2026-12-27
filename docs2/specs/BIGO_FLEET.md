# SP-ARCH-VES-003: what floats on BIG_O's water

2026-12-26. Founder: "Add more vessels. Jet ski, schooner whatever u think oil tankers etc". There was one boat, the skiff (`BIGO_WATER_AND_COAST.md`).
Now there are nine kinds, from a jet ski to an oil tanker, and you can have the wheel of any of them.

## Which there are

Lengths are half; a unit is half a metre. Speeds are units a second (on foot you do 42), measured by the test.

| | Half length × beam | Flat out | |
|---|---|---|---|
| **Skiff** | 5 × 2 | 72 | As it was. |
| **Jet ski** | 4.7 × 1.7 | 105 | Turns 118° a second when slow. Leaves the water by up to three units on a swell. |
| **Speedboat** | 12.5 × 3.3 | 122 | The fastest, and it needs room to come round. |
| **Trawler** | 23 × 7 | 46 | Net drum, gantry, two folded arms. |
| **Tugboat** | 19.5 × 7.6 | 43 | Turns on a plate. Heavy: it shoves the others about. |
| **Schooner** | 32 × 7.2 | 27 to 79 | By the wind, below. |
| **Patrol boat** | 13.5 × 4.2 | 96 | The Men's. They come after you in it, and two lie at the jetty of their island. |
| **Oil tanker** | 165 × 27 | 35 | Thirteen seconds to get there. Turns four degrees a second. |
| **Container ship** | 145 × 25 | 43 | Eight bays, up to four boxes high, solid, to climb about on. |

A tape knows them by number (`BuggyState.boat`, 1 the skiff .. 9): never give a number to another vessel.

## Where they are

- **At a pier:** two small ones by the steps, and across the pier, where it is deep, one with a deck (or nobody). The first pier always has a jet ski, a
  speedboat and a schooner. **Canals:** a skiff or a jet ski. **Islands:** one either side of the jetty; the haven's schooner lies across the end of hers.
- **At anchor:** off every fifth block of the coast, south of the pier. Off the first one lies a tanker.
- **Passing:** in the outer lane, one to every 1,300 units, all at 26 a second. Where each is is a function of (seed, the sea's clock); in an hour each comes to where the
  one 72 places on began it, so the hour's turn cannot be seen.
- Both roads run between 280 and 362 units from the promenade. A probe over 120 cities found 165 to 390 deeper than 17 units everywhere; the test asks it of
  2,443 ships.
- Near you a ship is a `BuggyState`. Further off, and at piers you have not come to, there is only its picture, drawn where the same function says: nothing springs up.
  One you have taken or sunk is out of the timetable for the rest of the run (`BigoFleet.gone`).

## Getting on, and the wheel

- **F** beside a pier, a jetty, a ship's gangway or a low deck puts you on it, instead of in the water. **F** at the wheel (or beside a small one) takes it.
- From the trawler up you walk about. Decks, rails, houses, stairs, containers are one list per vessel (`fleet-parts` in PARENA): the simulation stands you on it and
  `fleet_mesh.c` draws from it. A deck carries whoever stands on it, through a jump too. The schooner, trawler and tug have a step in the gap of their rail, so that you
  can go over to a pier whatever the swell does.
- A big ship has a landing stage and a gangway on either side, at the waterline: come alongside, F, up, aft, four or five flights of stairs, the bridge.
- **STORY:** taking one that was sailing costs two wrenches ("THAT WAS SOMEBODY'S SHIP"). One at anchor is free. `TAKE THE WHEEL OF A SHIP` is the eighth of the things to do.
- Let go of the wheel and it goes on until its way is off it.

## The wind

`bigo_wind`: a direction for the city, swinging 28 degrees either way over the hour. The schooner makes 27 in the teeth of it (a small engine), 79 with it on the beam, 63 before
it; it lays her over ten degrees to leeward. The sheets are trimmed for you. Her pennant shows it, and a line over the speed says it, green where it is best.

## Running into things

Hulls are outlines, not discs (`bigo_fleet_off`). The heavier one hardly moves. A small one is shoved aside and turned. A jet ski flat out into a tanker loses most of its
hull, not all of it. Anything with a deck stops where there is too little water under it, and at piers and jetties.

## The end of a tanker

About nine rockets, or a long fire: below a fifth of its hull it burns away by itself. A bullet does next to nothing. It goes up sixteen times from end to end, burns, settles
on the bottom with its house and bow over the water, and stays there for two and a half minutes. The oil spreads 120 units round it and burns for a minute: it hurts whoever is
in it, not whoever dives under it. A container ship goes up six times, without the oil.

## The Men

Where they would send cars (two wrenches and up), at sea they send patrol boats, as many. They come from 210 units off, circle you at 34 and more, keep to deep water, and fire bursts from a gun in the bow:
30 in a hundred hit you lying still, 13 at speed, and nearly half of the others hit what you sit in. They cannot shoot through a ship. On land they lose you.

## The parts

- `PARENA/stdlib/shankpit/bigo_fleet_rules.prn` -> `packages/simulation/bigo_fleet_rules.c` (`make regen-bigo-fleet-rules`, `make check-bigo-fleet-rules`): every number, outline and part.
- `packages/simulation/bigo_fleet.{h,c}`: the roads, the wind, decks, boarding, collisions, wrecks. `bigo_sea.c` moves a hull (`vessel.h`'s physics by each one's own numbers; the two
  long ones feel no wave). `bigo_cars.c`: the patrol boats. `physics.h` `phys_set_vessel_hooks`: where the wheel is, where you sit, where you get out.
- `packages/world/bigo_water.c`: the berths.
- `apps/lobby/src/fleet_mesh.{h,c}` (triangles, no GL), `fleet_draw.h` (light, sails, names, foam, smoke, fire), `ink_model.c` `INK_SHEET_SEA` (plates, planks, containers, canvas, painted at
  start), `gl_keep.h` (buffers on the card, shared with the campus). `audio.c` `audio_play_ship`: two horns, a bell, plates that groan.
- `packages/simulation/bigo_fleet_test.c`, `make test-bigo-fleet` (ASan + UBSan, in CI).
- To look at them: `SHANKPIT_SEA_TOUR="x,y,z,yaw,pitch[,kind,speed];..."` (from the promenade and the first pier), `SHANKPIT_CLEAN=1` for no HUD.

## Not there

- Nobody is seen aboard the ships that sail by, and nobody defends them.
- No boat for anybody but you and The Men. The dead do not board.
- The weather still does not change the sea state, and the wind is not the rain's.
- On the server the only boats are still Poo Poo Island's skiffs (`vessel.h`).
- A ship under way does not steer round another: it shoves.
