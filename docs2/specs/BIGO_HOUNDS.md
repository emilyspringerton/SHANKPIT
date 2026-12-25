# SP-ARCH-BIGO: The Men's robot dogs

2026-12-25. Founder: "add robot dogs; use GOLDENBAND; use real servo data use RL powered animations".

## What there is

The Men bring dogs. Black coat, white shirt front, black tie, one red eye across the brow; hip-high to you and as long as a car's bonnet.

- **ARCADE:** one with the first squad (a minute and a half in), two from the second level, up to four. On the map: a red dot in a black ring.
- **STORY:** from two stars on (one, two, three, four), and two loose in the yard of The Men's island.
- **They run you down.** Flat out (five metres a second of its own, 42 units a second here) one is as fast as you are, running. From six to twenty-six units off, by how fast they are, they leap; a leap that lands takes 12 to 20 health and has you by the leg
  for three quarters of a second, at under half your stride. Then they let go, run out and come again from another side. Your horde is bitten too.
- **They smell you (STORY).** The Men lose you in the dark and behind a wall. A dog within 55 units (24 if you are in a car) does not, and while it has
  your scent they all know where you are. **Water takes it away**, or a wrecked dog does.
- **You can shoot them to pieces.** A hit is a blow on the part it met: the trunk, the head (three times the damage), or a leg. A leg that has
  taken 90 has a quarter of its torque left, and the dog limps on what it has: slower, and it does not leap. Big hits, blasts and cars knock them
  off their feet; on their backs they take 1.7 times as much, until they have got up. Dead they lie in a heap for sixteen seconds.
- They cannot swim. At the water's edge they go up and down and bark.

## Nothing is played back

A dog is a GOLDENBAND robot (`packages/goldenband/gquad.h`, `GOLDENBAND/README.md` "A four-legged robot that runs in a game"):

1. **Body and servos: a real robot's published data.** Unitree's B2, from its maker's own files: thirteen bodies, 74.6 kg, twelve joints. Each servo has its
   measured torque-speed curve (200 N m up to 12.6 rad/s falling to nothing at 23 in hip and thigh; 320, 7.7 and 14 at the knee), its rotor's inertia
   behind the gears, and the maker's own position gains. `GOLDENBAND/format/GROBOT_FORMAT.md` says which numbers are the maker's as they stand and
   which are worked out from them. What it looks like is ours; it is not a model of that robot.
2. **Clips: `.gband`s** for standing, walking, trotting, running and the leap, authored in GOLDENBAND (`scripts/dog_assets.sh`).
3. **Policies: reinforcement learning.** Three networks (going, leaping, getting up), 64 numbers in, twelve out, trained with PPO on this very simulation
   (`GOLDENBAND/tools/gbdog`), with servos, friction, weight, slopes, kerbs, blows and hurt legs varied. Fifty times a second of its own clock:
   `servo target = clip + reach * policy`.
4. **What you see is what the physics did.** A dog that stumbles on a kerb, staggers when you hit it, limps on three legs, skids on a corner or folds up
   when it dies does so because of its motors, its weight and the ground. The head's look, the jaw, the ears and the tail are drawn on top.

How well they do it, measured in GOLDENBAND on 200 worlds they were not trained on, every one of them hard (slopes to 15 degrees, kerbs, poor grip, wrong weight,
a leg at a quarter of its torque in one of four, a shove of up to 60 N s every few seconds): going, 0.40 m/s off the speed asked for and a fall in 10 s in one of
four, nearly all within a second of a hard shove; on a flat street none fall. Leaping, on its feet again 199 times of 200, 0.46 m from where it meant to be.
Getting up, dropped any way up on 600 of them: 598 on their feet within four seconds, 0.9 s on average, from flat on
the back too.

## The parts

- `PARENA/stdlib/goldenband/{servo,quad_dyn,policy,quad_gait}.prn` -> GOLDENBAND `src/gquad_rules.c` -> `packages/goldenband/gquad_rules.c` (vendored with
  `gquad`, `gpol`, `grobot`, as the rest of that directory is). `assets/goldenband/robot_dog/`: the body, the clips, the policies.
- `PARENA/stdlib/shankpit/bigo_hound_rules.prn` -> `packages/simulation/bigo_hound_rules.c` (`make regen-bigo-hound-rules`, `make check-bigo-hound-rules`):
  how many, what they are after, what they do to you and you to them. Not how they move.
- `packages/simulation/bigo_hound.{h,c}`: the dog's will (where to, how fast, when to leap), the city's ground under each foot, walls against its flanks,
  bullets as blows. A body in a player slot (witness_ai role HOUND, target kind 8), `body_scale -1`: shots meet its real bones (`bigo_hound_ray`).
- `apps/lobby/src/bigo_hound_draw.c`: the look, hung on the simulation's links. `packages/audio/audio.c` sounds 59 to 66.
- `packages/simulation/bigo_hound_test.c`, `make test-bigo-hounds` (ASan + UBSan, in CI). GOLDENBAND's own: `tests/test_gquad.c`; PARENA's: `make test-goldenband`.
- Debug views: `SHANKPIT_BIGO_HOUNDS=n` puts n of them round you and nobody else, `SHANKPIT_BIGO_HOUNDS_WATCH=1..6` (main.c says what each is),
  `SHANKPIT_ROBOT_DOG=dir` runs another set of policies.

## Invariants

1. **A replay shows the pose, it does not work it out.** The tape keeps the trunk's place and turn and the twelve joints (`hound` table).
2. **The dog's metre is 4.8 units and its clock runs 1.75 times ours** (`hound-scale-pct`, `hound-clock-pct`): the city's gravity is stronger than the
   world's, and at that rate its weight looks right. Its policy never notices.
3. **No policies, no dogs.** If `assets/goldenband/robot_dog` is not there The Men come without, and the log says so.
4. **At most four at once.** One costs about 25 microseconds of one core a step, 88 steps a second, on the machine this was made on.

## Not there

- Legs do not collide with each other or with the trunk, and dogs do not feel each other or you: two can stand in one place.
- The ground under a dog is a height and one slope. Benches, crates and cars are walls to it, not steps.
- They do not follow you indoors on purpose, up ladders, or over the water.
- On your own machine (ARCADE and STORY). The game server has none.
- The policies have never run on a real robot and this makes no claim that they could.
