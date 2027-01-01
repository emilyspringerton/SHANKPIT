# The skateboard (SNUGPIT)

2027-01-01. Founder: "can we bring skateboarding to SHANKPIT? there is an implementation in GF; we can add it to snugpit or something", "the GF
implementation is limited no ollie or grinding yet", "ollie grind kickflip is enough".

GF has a landshark on a skateboard (`gf/tools/skater.py`, `gf/web/skate.html`): the board, and a dozen animations. He walks; the board does not carry him. What
came over is the board itself, 188 triangles. The rest is new, and it is physics, not animation: the board moves you, and a grind is on a real edge.

The same day, having ridden it, the founder asked for more: a jump that winds up ("if you hold it down, it'll do a wind up. And depending on how long you hold it,
it'll jump a little bit higher"), less gravity off a ramp, a power slide ("the same physics as a handbrake"), pushes one sees and that are what speeds you up, and
"an entire skatepark island in the middle" with "a terrain based bowl to scate in that reminds me of the cove".

Three tricks and no more: **ollie, kickflip, grind**. No score, no combos to learn, no clock.

## Playing

| | Keys | Controller |
|---|---|---|
| on and off it | H | RB |
| push along | W: to 70% of what the ground lets you | stick up |
| **push** | a click on the ground: a push each, or hold it | X, or the right trigger |
| a foot on the ground | S | stick down |
| steer | A D, or look where you want to go | stick |
| **ollie** | SPACE: it goes when you let go. Hold it to wind up, and it is higher (up to 0.7 s) | A |
| **power slide** | S while you steer with A or D | stick back and to a side |
| **kickflip** | SPACE again in the air, or Q, or a click | A again, X |
| **grind** | come down along an edge | the same |
| off a grind early | SPACE | A |

There is a button for it beside the bag, and the first time it says so. Each of the three is explained at the top of the screen until you have done it once.

**The slab** is 67 by 26 m of concrete outside the village, at the end of a path, a grey dot on the map: a bank at each end, a ledge, a red rail, a funbox, two
benches and a low step. But nothing on it is special. Any straight edge long enough will do: the jetty, a bench, a wall in town if you take a boat there.

## How it works

`bigo_skate_body` is called in the player's tick (`phys_set_board_hook`, `local_game.h`). `p->rides` says what it did: 0 on foot, 1 the board moves him
(walking, friction, gravity, crouch slides and wall rides are out of it), 2 he is on an edge and nothing else touches him. NULL hook: nobody rides, and everything
is as it was: in the test 1,500 random ticks on foot end in the same spot with the hook and without.

- **Rolling.** A heading and a speed. What it stands on says how fast pushing gets you (sand, grass, rock, path, concrete) and what it costs to roll. Hills pull.
  It turns slower the faster it goes, and a wall ends it with a bump.
- **Pushing.** A push is a kick of 450 ms, every 740 ms: the foot goes down ahead, sweeps back, comes up. Only the sweep gives speed, so you go in steps: W takes
  four of them to an easy pace. The push button (as in the SKATE games: the founder brought notes on them) gives 1.8 times as much: three and you are flat out.
  Pressed again in time the next comes after 600 ms; held, every 740. It is the kickflip's button, and a press in the air is never a push, also not held down to the ground.
  Within 6% of the speed the ground allows, or over it, nobody kicks. Faster than that is for hills, banks and the bowl (up to 1.9 a tick; concrete allows 1.18).
- **The jump key** goes off when you let go. A tap is 5.7 units high, all the way wound up is 10.1. Wound up and over the end of something, you have 9 ticks to let go.
- **The air.** The slope it left from is the way it flies, so a bank at speed throws you. Popping off a ramp adds the two, up to a limit. Leaving the ground while going up
  0.08 a tick or more is leaving a ramp: gravity is 35 then and not 50, until you are down.
- **The power slide.** Pulling back while steering, from 0.34 a tick on: the board swings up to 78 degrees across the way you go, that way bends, and it costs speed.
  Let go of either and the wheels grip: you go where the nose points. Held, it ends at a stand. It is no trick and counts for nothing.
- **The flip** is 20 ticks (a third of a second). Landed three quarters round it is caught; before that it is SKETCHY. So is landing across the way you are going. That
  costs speed, and the trick does not count. Nobody is ever hurt or thrown off.
- **Edges** (`phys_edge_near`): the upper edges of the boxes the world is made of. While you come down within 1.85 units of one, going less than 40 degrees across it, and
  there is room to drop on the far side, you are on it. It slides until the edge ends, you are too slow, or you pop off.
- **SNUGPIT.** Landing makes you a little more snug: 6 for each trick since you left the ground, 30 at most. In the sea the board is gone from under you; into a boat, to bed or to
  work you step off. The save has one more line (`skate`); older saves load.

## The park island

In the strait between the city and the first island, to the left as you look at the city from there, in every city that has a sea: SNUGPIT, STORY and ARCADE
(`BIGO_ISLE_PARK`, cell (-1, 0); `BIGO_KIND_NO_PARK` is a city without, which is what tapes from before it play in). It is 110 by 165 m, and a red dot on SNUGPIT's map.

- **The bowl is ground, not boxes**: a cove. A horseshoe round a floor, open to the sea, its wall steeper and steeper to a painted lip; the far side is higher, so that
  one does not ride over it into the water.
- **The concrete**, 69 by 38 m: a big bank, a jump with a gap, a pyramid, steps with a ledge down them, a half pipe, a rail, a long ledge, a flat bar, a low box. Past its end
  the ground goes up to the bowl. Rollers beside it, a trodden way round the island, palms on the beach.
- A boat gets you there (F at the jetty), or swimming. Only SNUGPIT has the board: in STORY and ARCADE it is a place, for now.
- Ships that pass go round it on the city's side; the tanker off the first pier lies further along in these cities.

Its numbers are all in PARENA `stdlib/shankpit/bigo_skate_rules.prn`.

## Where it lives

| | |
|---|---|
| numbers, words, the slab's pieces | PARENA `bigo_skate_rules.prn`; `scripts/gen_bigo_skate_rules.sh` (never edit the C) |
| the board | `packages/simulation/bigo_skate.{h,c}` |
| ground and edges under it | `packages/common/physics.h`: `phys_under`, `phys_edge_near` |
| the slab | `packages/world/bigo_isles.c`; only in a city made with `BIGO_KIND_SLAB`: SNUGPIT's |
| the park island | `packages/world/bigo_isles.c` (`park_land`, `park`); PARENA `isle-park-at` (its ground), `park-piece` (what stands on it); the ships' way round it `lane_at`, `bigo_fleet.c` |
| camera, pose, sparks, words | `apps/lobby/src/skate_view.h`; sounds in `packages/audio/audio.c` (115 to 122) |
| the board's shape | `apps/lobby/src/skateboard_mesh.h`, from GF by `scripts/gen_skateboard_mesh.py` |
| test | `make test-bigo-skate`, `make check-bigo-skate-rules`; `./bin/bigo_skate_test say` tells it as a story |

`SHANKPIT_COZY_SLAB="x,z,yaw"` starts you on the slab, units from its middle.

## What was checked

- By the test, with the sanitizers: speeds on every ground, hills, an ollie's height and length, the flip's window, the ledge and the rail from both sides, a flip in and
  a flip out, the jetty, the bank, the funbox, a wall, the sea, the save, the wind-up, a ramp's lighter air, the slide, every ramp, edge and wall of the park, 24 cities with it, 56,000 ticks of random keys, and that somebody on foot moves as he did before.
- In the real client on Linux, by script and looked at in pictures: getting on and off, pushing, the banks, the ollie, the kickflip, the grind, the words; a push frame by frame, the wind-up, the slide, the park and its bowl, and the park in ARCADE.

## Known limits

- The founder has ridden the first version. **Nobody has ridden this one by hand**: the wind-up, the slide, the slower start and the park are guesses with numbers behind them.
- **Nobody has listened to the sounds.** Rolling, push, pop, flip, catch, landing, grind.
- Not tried with a controller in the hand, nor on a phone or tablet, nor on Windows.
- You ride; the neighbours do not. They have nothing to say about it either.
- English only, as all of SNUGPIT.
