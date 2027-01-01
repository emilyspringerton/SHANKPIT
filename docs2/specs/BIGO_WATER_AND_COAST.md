# SP-ARCH-VES-002: water in BIG_O's cities

2026-12-25. Founder, with a pasted prompt ("google slop prompt for the next work"): a sea level at `y = 0`, a coast in OLD PORT, canals in
inland cities, water you can see that is driven by `ocean.h`, and swimming. This is what was built, where it differs from the prompt, and why.

## What there is

| | |
|---|---|
| **The sea** | One street along z is the city's last (`BigoCity.coast`, a column of the grid): the promenade, 4 units over the sea. East of it one block of shore (lawn, beach, a shelf that goes down over 168 units) and then open water, 28 units (14 m) deep, for good. OLD PORT: street 3 or 6. STORY's city: street 12, some 2,500 units east of home. |
| **The way down to it** | No crossing is higher over the quay than 20 units for every street it is away from it, so the city slopes to the harbour and you see the water from up the hill. |
| **Piers** | One to every other block: planks on legs, steps into the water, two boats, crates that went over the side on the bottom, a hut or (every third) a lighthouse with a beam at night. |
| **Canals** | MILL TOWN, GARDEN CITY, LONG BLOCKS and CITY OF TOWERS, about half of those that would have had a highway: the same cutting, 9 units of water in it, every street over it on a bridge 14 units up, no exits, steps down, a boat at the steps. |
| **You** | Wade, swim, dive (look down and go forward, or C, or crouch), rise (Space), leap out on to a pier (Space at the top). Forward is straight ahead unless you look well up or down. Once you have dived you stay where you stop; near the top, or if you fell in, the water brings you up. |
| **Boats** | F, like a car. 72 units a second flat out (you run 42). They can be shot, crashed and blown up. |
| **Everybody else** | The dead and The Men stop where it is 2.6 deep. Whoever is thrown in deeper drowns in 2.6 s. A car floods, puts you out after 1.5 s, and lies there half a minute. Under water The Men do not see you (STORY). |

## The parts

- `PARENA/stdlib/shankpit/bigo_water_rules.prn` -> `packages/simulation/bigo_water_rules.c` (`make regen-bigo-water-rules`, `make
  check-bigo-water-rules`): every number. The waves are `ocean_rules.prn`'s, the hull's physics `vessel_rules.prn`'s; neither changed.
- `packages/world/bigo_water.{h,c}`: where the water is, the shore's height, piers, steps, moorings, the boxes. A function of (seed, kind), no GL.
- `packages/common/shared_movement.h` `shankpit_water_step`: one tick of somebody in water. Pure.
- `packages/simulation/bigo_sea.{h,c}`: the hooks (`phys_set_water_hook`, `phys_set_boat_hook`), moored boats, bodies and cars in the water.
- `apps/lobby/src/city_water.h`: the surface, foam, wakes, spray, from below, boats, lighthouses, weed and fish.
- `packages/simulation/bigo_water_test.c`, `make test-bigo-water` (ASan + UBSan, in CI).

## Invariants

1. **One wave.** `bigo_wave_y` is `ocean_height_m`, scaled, bit for bit (the test memcmps them). The hull, the swimmer, the surface and the foam ask
   it at the same clock (`BigoRun.sea.sec`, the run's `now_ms` within the hour). A run's tape keeps where that clock stood (`sea` in its head).
2. **The sea is `y = 0`** and the sea bed is under it. Physics used to stop everything at `y = 0`; `phys_floor_y()` is now the lowest point of a
   custom level's own terrain, and still 0 everywhere else.
3. **Dry land stays dry.** `bigo_city_street_y` answers 0 east of the promenade, and that is what everything that spawns, parks or walks asks.
   `bigo_city_route` takes walkers down to the beach, round piers, and to a canal's edge but not in.
4. **Old runs are what they were.** A city can be made without water (`BIGO_KIND_DRY`): tapes from before today, and APOCALYPSE.

## Where it differs from the prompt

- **Metres.** The city is laid out at half a metre a unit, so lengths are doubled: the bed at -28 units, not -14. The body's own depths (wade 0.4,
  swim 2.2) are taken as units as they stand: the eyes are 2.59 units over the feet, and at 2.2 m (4.4 units) you would walk about with them under.
- **The shelf** is 84 m, not 48: a beach that falls 1 in 10 first, or the boats lie on a wall of sand.
- **Boats go where an arcade boat goes.** `vessel.h` gives lift, pitch and roll on the waves. Its own thrust and drag top out near 9 m/s, slower
  than walking here, so the way over the water is `bigo_sea.c`'s, from the PARENA numbers. A boat is a `BuggyState` (`boat = 1`), so getting in and
  out, shooting it, crashing it and the tape came for nothing.
- **Weather does not change the sea state** yet: the open sea is always SWELL, a canal CALM.
- There is no header generated beside `bigo_water_rules.c`: none of the other rule files has one here.

## Not there

- No breath: you can stay down as long as you like.
- Nobody swims for the look of it. (Eight more vessels, ships that sail by and The Men's boats came the next day: `BIGO_FLEET.md`.)
- Boats and water are BIG_O's, on your own machine. On the server the only sea is still Poo Poo Island's.
- (Islands came the same day: `BIGO_ISLANDS.md`.)
