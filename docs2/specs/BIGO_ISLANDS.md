# SP-ARCH-VES-003: islands in BIG_O's sea

2026-12-25. Founder: "ok do islands". The sea of `BIGO_WATER_AND_COAST.md` had boats on it and nowhere to go. This is the first piece of the
archipelago (`docs/ARCHIPELAGO_NORTHSTAR.md`) that you can land on.

## What there is

The open sea of OLD PORT and of STORY's city is cut into cells of 4 x 4 blocks (832 units, 416 m), for ever outwards. The first off the pier
always has an island, four in five of the next ring, 72 in a hundred further out. There is one more, in no cell: the skate park between the city and the first island (`BIGO_SKATE.md`). Seven kinds, and an eighth, the town, that is only in COZYTOWN's sea (`COZYTOWN_TOWN.md`):

| | on it |
|---|---|
| **SANDBANK** | palms, somebody's SOS in stones or some very big bones |
| **PIRATE HAVEN** | a hall with a counter, four huts, a fire, a black flag, nine pirates. In STORY the smuggler sells what a party store does |
| **THE DEAD WOOD** | up to 169 pines on a hill, a ring of stones with a shrine on top, and the dead, by day too |
| **SHIPWRECK** | a ship broken in two on the sand. You can go into both halves, up through the hatches and along the deck |
| **THE ROCK** | a lighthouse with its beam, the keeper's house, bare rock |
| **NO TRESPASSING** | The Men's outpost: walls with wire, a gate, a tower with the rocket launcher, containers, five guards on their rounds |
| **THE CRATER** | a black ring with the sea in it. A boat gets in by one gap, never on the side the city is on |

Each has an outline and hills of its own, a name on a board (KETTLE LANDING, HANGMAN MOUNT), a jetty on the city's side with two or three boats, and
**something buried under a red X**.

- **Bottles** float off some piers and jetties. In one is a map: the nearest X nobody has dug at is on your map then, at the rim if it is far.
- **Dig:** stand on the X, E (or tap DIG), 2.6 s without walking off. STORY pays $420 to $1,310 by luck and by how far out, and often a gun you have
  not got. ARCADE pays XP and a choice of two powers or a part.
- **The crew** that buried it gets up round you, two to seven of them.
- STORY saves what you have dug (the last 96). It is the sixth of the THINGS TO DO.
- **The outpost** in STORY: they do not look for you, but if one sees you it is two stars. Kill all five and it stays empty.
- **ARCADE** does not let up because you got off a boat: the horde comes on an island as it does in the street, fewer at the haven.

## The parts

- `PARENA/stdlib/shankpit/bigo_isle_rules.prn` -> `packages/simulation/bigo_isle_rules.c` (`make regen-bigo-isle-rules`, `make check-bigo-isle-rules`):
  every number, the kinds, the names.
- `packages/world/bigo_isles.{h,c}`: where they lie, the land, trees, stones, the boxes. A function of (seed, kind, cell); no GL. `bigo_shore_y` asks it,
  so physics, boats, water, wading and drowning know islands without a line of their own.
- `packages/simulation/bigo_treasure.{h,c}`: the island you are on, bottles, digging, the crew, who is to be there.
- `apps/lobby/src/city_isles.h`: from afar one mesh an island, made once (`city_isles_far`); up close fire, flag, sails, stones, bones, grass, the chest.
  `city_land.h` `land_isle`: the ground, sand and grass and rock fading into each other.
- `packages/simulation/bigo_isle_test.c`, `make test-bigo-isles` (ASan + UBSan, in CI): 732 islands; `./bin/bigo_isle_test say` lists STORY's.

## Invariants

1. **The city did not move.** With and without islands the streets, the shore and their boxes are the same bytes (tested). `BIGO_KIND_NO_ISLES` is
   the sea without them: runs recorded on v0.455.0 play back in it.
2. **You can always land.** Every jetty runs from ground over 2 units to water over 4 deep, and a body walks from its end to the top.
3. **What stands on an island comes with the block of its middle** into the level's window, some 600 units off; until then the far mesh stands for it.
   The two never show at once.
4. **Bodies are put down where `bigo_city_stand_y` says**: a street, or dry land on an island. Cars, taxis and traffic still ask for streets only.

## Not there

- (The Men come after you by sea since 2026-12-26: `BIGO_FLEET.md`.)
- The pirates stand and walk about, as people do in the street. They do not sit at the fire or serve at the counter.
- OLD PORT and STORY only: no other kind of city has a sea.
- Your horde comes over with you without a boat (it is put beside you, as it is when you outrun it in a car).
- On your own machine. On the server the only sea is still Poo Poo Island's.
