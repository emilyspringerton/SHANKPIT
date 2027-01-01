# The skateboard (SNUGPIT)

2027-01-01. Founder: "can we bring skateboarding to SHANKPIT? there is an implementation in GF; we can add it to snugpit or something", "the GF
implementation is limited no ollie or grinding yet", "ollie grind kickflip is enough".

GF has a landshark on a skateboard (`gf/tools/skater.py`, `gf/web/skate.html`): the board, and a dozen animations. He walks; the board does not carry him. What
came over is the board itself, 188 triangles. The rest is new, and it is physics, not animation: the board moves you, and a grind is on a real edge.

The same day, having ridden it, the founder asked for more: a jump that winds up ("if you hold it down, it'll do a wind up. And depending on how long you hold it,
it'll jump a little bit higher"), less gravity off a ramp, a power slide ("the same physics as a handbrake"), pushes one sees and that are what speeds you up, and
"an entire skatepark island in the middle" with "a terrain based bowl to scate in that reminds me of the cove".

And once more, having ridden that: "the skate park is too small", "like 4x as large, ramps spread a bit more apart and then more of them", "the ramps at the edge of the park need to be
real vert ramps ... a perfect pipe so you fly up into the air instead of off the island", "turning around and starting to ride switch", "the windup needs to happen faster ... about 2x".

Three tricks and no more: **ollie, kickflip, grind**. No score, no combos to learn, no clock.

## Playing

| | Keys | Controller |
|---|---|---|
| on and off it | H | RB |
| push along | W: to 70% of what the ground lets you | stick up |
| **push** | a click on the ground: a push each, or hold it | X, or the right trigger |
| a foot on the ground | S | stick down |
| steer | A D, or look where you want to go | stick |
| **ollie** | SPACE: it goes when you let go. Hold it to wind up, and it is higher (up to 0.35 s) | A |
| **power slide** | S while you steer with A or D | stick back and to a side |
| **kickflip** | SPACE again in the air, or Q, or a click | A again, X |
| **grind** | come down along an edge | the same |
| off a grind early | SPACE | A |
| **up a wall** | W or the push button in the curve pumps; A D carve, and over the top they turn him | the same |

There is a button for it beside the bag, and the first time it says so. Each of the three is explained at the top of the screen until you have done it once.

**The slab** is 67 by 26 m of concrete outside the village, at the end of a path, a grey dot on the map: a bank at each end, a ledge, a red rail, a funbox, two
benches and a low step. But nothing on it is special. Any straight edge long enough will do: the jetty, a bench, a wall in town if you take a boat there.

## How it works

`bigo_skate_body` is called in the player's tick (`phys_set_board_hook`, `local_game.h`). `p->rides` says what it did: 0 on foot, 1 the board moves him
(walking, friction, gravity, crouch slides and wall rides are out of it), 2 he is on an edge and nothing else touches him. NULL hook: nobody rides, and everything
is as it was: in the test 1,500 random ticks on foot end in the same spot with the hook and without.

- **Rolling.** A heading and a speed. What it stands on says how fast pushing gets you (sand, grass, rock, path, concrete) and what it costs to roll. Hills pull.
  It turns slower the faster it goes, and a wall ends it with a bump.
- **Switch.** Nobody rolls backwards. Off a wall, or back down a bank, he turns round and the other foot is in front: the same key that pushed him at the wall pushes him away from it. Holding S
  he does roll back. Nothing is harder switch; it is drawn as the mirror of the other stance, and the camera comes round after him.
- **The walls of the park** (`vert_tick`) are quarters of a circle of 9 units, and he rides the circle, not the boxes under it. So he leaves the top straight up, whatever his speed, and comes down on the
  same wall: the only way he can drift up there is along it. Gravity is 34 over the top and 46 on it. Up the end wall: 0.98 a tick only just clears it, flat out (1.18) is 6.8 units over the top,
  1.4 is 14.6. Pushing in the curve pumps, and in the half pipe eight or nine units over the top come round every time. An ollie let go on the way up adds to it; a flip goes round up there as anywhere. Hardly
  over and fast along it, he sits on the pipe and grinds. Rolled off the platform he drops in.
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
(`BIGO_ISLE_PARK`, cell (-1, 0); `BIGO_KIND_NO_PARK` is a city without, which is what tapes from before it play in). It is about 160 by 290 m, and a red dot on SNUGPIT's map.

- **The bowl is ground, not boxes**: a cove. A horseshoe round a floor, open to the sea, its wall steeper and steeper to a painted lip; the far side is higher, so that
  one does not ride over it into the water.
- **The concrete**, 164 by 69 m, 4.3 times what it was at first. All round it seven walls of real vert, 5 m high, two of them back to back in the far half, which makes a half pipe on either side. In the
  middle: a jump with a gap, a pyramid, a big table, a plaza with steps and a ledge down them, a 28 m round rail and a low one, two long ledges, a box to slide, a kicker, and between the far walls a hump with a
  bar and a box after it. Past its end the ground goes up to the bowl, which is a quarter wider. Rollers on both sides, a trodden way round the island, palms on the beach.
- A boat gets you there (F at the jetty), or swimming. Only SNUGPIT has the board: in STORY and ARCADE it is a place, for now.
- Ships that pass go round it on the city's side; the tanker off the first pier lies further along in these cities, and the next ship is not there.

Its numbers are all in PARENA `stdlib/shankpit/bigo_skate_rules.prn`.

## Where it lives

| | |
|---|---|
| numbers, words, the slab's pieces | PARENA `bigo_skate_rules.prn`; `scripts/gen_bigo_skate_rules.sh` (never edit the C) |
| the board | `packages/simulation/bigo_skate.{h,c}` |
| ground and edges under it | `packages/common/physics.h`: `phys_under`, `phys_edge_near` |
| the slab | `packages/world/bigo_isles.c`; only in a city made with `BIGO_KIND_SLAB`: SNUGPIT's |
| the park island | `packages/world/bigo_isles.c` (`park_land`, `park`); PARENA `isle-park-at` (its ground), `park-piece` (what stands on it), `park-vert` (its walls; `bigo_isle_vert` in C); the ships' way round it `lane_at`, `bigo_fleet.c` |
| camera, pose, sparks, words | `apps/lobby/src/skate_view.h`; sounds in `packages/audio/audio.c` (115 to 122) |
| the board's shape | `apps/lobby/src/skateboard_mesh.h`, from GF by `scripts/gen_skateboard_mesh.py` |
| test | `make test-bigo-skate`, `make check-bigo-skate-rules`; `./bin/bigo_skate_test say` tells it as a story |

`SHANKPIT_COZY_SLAB="x,z,yaw"` starts you on the slab, units from its middle.

## What was checked

- By the test, with the sanitizers: speeds on every ground, hills, an ollie's height and length, the flip's window, the ledge and the rail from both sides, a flip in and
  a flip out, the jetty, the bank, the funbox, a wall, the sea, the save, the wind-up, a ramp's lighter air, the slide, every ramp, edge and wall of the park, each vert wall at four speeds and askew at its ends (never a tick behind one), the half pipe pumped for 25 seconds, flips and an ollie over the top, dropping in, turning to switch, 24 cities with it, 94,000 ticks of random keys, and that somebody on foot moves as he did before.
- In the real client on Linux, by script and looked at in pictures: getting on and off, pushing, the banks, the ollie, the kickflip, the grind, the words; a push frame by frame, the wind-up, the slide, the park, up and over the end wall, the half pipe to and fro, and turning round off a wall.

## Known limits

- The founder has ridden the earlier ones. **Nobody has ridden this one by hand**: the walls, the pumping, switch and the quicker wind-up are guesses with numbers behind them.
- There are no stairs up to the platforms behind the walls.
- **Nobody has listened to the sounds.** Rolling, push, pop, flip, catch, landing, grind.
- Not tried with a controller in the hand, nor on a phone or tablet, nor on Windows.
- You ride; the neighbours do not. They have nothing to say about it either.
- English only, as all of SNUGPIT.
