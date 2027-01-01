# The skateboard (SNUGPIT)

2027-01-01. Founder: "can we bring skateboarding to SHANKPIT? there is an implementation in GF; we can add it to snugpit or something", "the GF
implementation is limited no ollie or grinding yet", "ollie grind kickflip is enough".

GF has a landshark on a skateboard (`gf/tools/skater.py`, `gf/web/skate.html`): the board, and a dozen animations. He walks; the board does not carry him. What
came over is the board itself, 188 triangles. The rest is new, and it is physics, not animation: the board moves you, and a grind is on a real edge.

Three tricks and no more: **ollie, kickflip, grind**. No score, no combos to learn, no clock.

## Playing

| | Keys | Controller |
|---|---|---|
| on and off it | H | RB |
| push | W | stick up |
| a foot on the ground | S | stick down |
| steer | A D, or look where you want to go | stick |
| **ollie** | SPACE; hold it to hang longer | A |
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
- **The air.** The slope it left from is the way it flies, so a bank at speed throws you. Popping off a ramp adds the two, up to a limit.
- **The flip** is 20 ticks (a third of a second). Landed three quarters round it is caught; before that it is SKETCHY. So is landing across the way you are going. That
  costs speed, and the trick does not count. Nobody is ever hurt or thrown off.
- **Edges** (`phys_edge_near`): the upper edges of the boxes the world is made of. While you come down within 1.85 units of one, going less than 40 degrees across it, and
  there is room to drop on the far side, you are on it. It slides until the edge ends, you are too slow, or you pop off.
- **SNUGPIT.** Landing makes you a little more snug: 6 for each trick since you left the ground, 30 at most. In the sea the board is gone from under you; into a boat, to bed or to
  work you step off. The save has one more line (`skate`); older saves load.

Its numbers are all in PARENA `stdlib/shankpit/bigo_skate_rules.prn`.

## Where it lives

| | |
|---|---|
| numbers, words, the slab's pieces | PARENA `bigo_skate_rules.prn`; `scripts/gen_bigo_skate_rules.sh` (never edit the C) |
| the board | `packages/simulation/bigo_skate.{h,c}` |
| ground and edges under it | `packages/common/physics.h`: `phys_under`, `phys_edge_near` |
| the slab | `packages/world/bigo_isles.c`; only in a city made with `BIGO_KIND_SLAB`, so the cities of ARCADE and STORY are what they were |
| camera, pose, sparks, words | `apps/lobby/src/skate_view.h`; sounds in `packages/audio/audio.c` (115 to 122) |
| the board's shape | `apps/lobby/src/skateboard_mesh.h`, from GF by `scripts/gen_skateboard_mesh.py` |
| test | `make test-bigo-skate`, `make check-bigo-skate-rules`; `./bin/bigo_skate_test say` tells it as a story |

`SHANKPIT_COZY_SLAB="x,z,yaw"` starts you on the slab, units from its middle.

## What was checked

- By the test, with the sanitizers: speeds on every ground, hills, an ollie's height and length, the flip's window, the ledge and the rail from both sides, a flip in and
  a flip out, the jetty, the bank, the funbox, a wall, the sea, the save, 56,000 ticks of random keys, and that somebody on foot moves as he did before.
- In the real client on Linux, by script and looked at in pictures: getting on and off, pushing, the banks, the ollie, the kickflip, the grind, the words.

## Known limits

- **Nobody has played it by hand.** How it feels is a guess with numbers behind it.
- **Nobody has listened to the sounds.** Rolling, push, pop, flip, catch, landing, grind.
- Not tried with a controller in the hand, nor on a phone or tablet, nor on Windows.
- You ride; the neighbours do not. They have nothing to say about it either.
- English only, as all of SNUGPIT.
