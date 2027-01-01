# NEWELL UNIVERSITY

Founder, 2026-12-26: "we want a science center GF alread implemented it but you can make it even better more art, more dining facilities,
coffee shops, basically like a university campus", and of the building itself: "run wild with your imagination like john wick 3 hotel crazy
art level of facility with working elevators and offices and a gaming lounge it should basically be like a fancy hotel but its not its a
science facility". In its basement "theres like an ips light close to a hps light and some of the walls you can slide under".

It is in STORY's city, two blocks north of your house, and in nearly every city of ARCADE (478 of 480 tried), next to where you start. One
place, three blocks by three, turned four ways. Status: built and walked in the Linux client and in tests; not seen on a tablet, on Windows
or on a real graphics card by whoever wrote this.

## What is there

| House | Storeys | What is in it |
| --- | --- | --- |
| THE HELIX | 9, the vault, and four under it (`BIGO_BELOW_THE_VAULT.md`) | The big one, behind a lake with a bridge. An atrium up all of it with a DNA helix that turns, in an aquarium as high as the house; two banks of four glass lifts. LOBBY, GALLERY, LABORATORIES, LECTURES, FACULTY, GAMING LOUNGE, THE RING (an accelerator), SKY ROOM, GLASS ROOM |
| THE LIBRARY | 3 | Reading room with a globe, stacks round a well, rare books |
| THE REFECTORY | 2 | Long tables under a roof of beams, five counters, a bar on the gallery |
| THE HALL OF LIFE | 2 | A forest and a sea two storeys high with a glass tunnel through it; tea in the trees |
| THE OBSERVATORY | 2 | A pendulum, the telescope |
| THE ARTS | 2 | Pictures, and music and clay |
| THE UNION | 2 | A food court of five counters, arcade machines, a dance floor |
| THE KIOSK, THE ICE HOUSE | 1 | Coffee and ice cream by the lake |

Twenty-two counters of eight kinds: HALF-LIFE COFFEE, STRING THEORY NOODLES, BUNSEN BURGERS, ABSOLUTE ZERO, PRIMORDIAL SOUP, THE STEEP CURVE,
THE EVENT HORIZON and PI. **E** in front of one when somebody is behind it. In STORY it costs $4 to $12, in ARCADE nothing, and one
of each every 25 seconds. Food gives health, tea and strong things shield, coffee and tea make you faster for 20 to 60 seconds.

**The robot barista** (founder: "I want to add ... a robot barista", "behind Half Life Coffee at the university"). A six-axis arm called SIX, bolted down in a bar of its own at the west end of HALF-LIFE
COFFEE in the lobby (plans: `J` the arm, `B` the bar round it; the human's counter goes on beside it). Take one step into its end of the bar and it greets you and starts on a coffee; **E** orders it, a
line says what it is busy with, and some 27 seconds after you came in the cup slides across. **E** again takes it: $4 in STORY, nothing in ARCADE, awake for 90 seconds. It never closes. When nobody
is there it looks about or wipes the counter; whoever sits in the lobby gets up for a cup now and then. Its bar is low (1.9 units) because your eyes are 2.59 over your feet.

- **How it moves** is GOLDEN BAND's `garm.c` (README there, "An arm that works in a game"): a UR5e and its gripper by their makers' numbers, six servos at 64 ticks a second, four moves written as places
  in space, a policy trained for each. `assets/goldenband/barista` is a copy of GOLDEN BAND's `assets/robots/barista`; `SHANKPIT_BARISTA=<dir>` tries another.
- **What it does next, where things stand, what that is worth:** PARENA `bigo_barista_rules.prn`. The places are in the moves too; the test holds one against the other (6 mm apart at most).
- **People:** it stands still while you are within 11 cm of its body, and 1.3 seconds more; so it does after a blow. Three rounds of a magnum move its hand 7 cm; it cannot be broken.
- **Not there:** nothing it holds can be dropped or spilled; the dead leave it alone; it is not in the marble's reflection; one of them, in the Helix only.

**Art:** 25 pictures and 14 sculptures, all of them drawn by the game's own code (`campus_art.c`, `campus_front.c`): automata, attractors,
tilings, spectra, fields. None is copied from anything. 113 hang there; stand before one
and the plate says what it is called (HOW A RIVER THINKS; BLACK SQUARE, TIRED). Outside, a walk with the 118 elements set in the ground.

**Lifts:** twenty, in banks. Two rows of four face each other over the Helix' court; the library, the refectory, the hall of life, the observatory, the arts and the union
have a pair each. Walk up to a bank and the nearest free one comes. Inside, the panel: a number, or a finger on it. The gate is shut when the car is elsewhere, and now
and then one goes somewhere by itself. Where they are: `PAIRS` and `bank_of` in PARENA's `tools/campus_plans.py`, which draws the shafts and writes `campus-lift`.

**Aquariums** (founder: "can we add giant aquariums"): four. A drum of glass 32 units wide and 129 high round the helix, from the vault to the GLASS ROOM: shoals, sharks,
rays, turtles, jellyfish. In the hall of life a sea of 44 x 52 x 26 with a whale shark 19 long, two sharks, three rays, two turtles and some three hundred fish; you walk through
it under a glass arch, and look into it from the gallery. Jellyfish behind the dance floor of the lounge, a reef in the food court. They are cells `Q` on the plans and
`TANKS` in `tools/campus_plans.py` (`campus-tank`); `bigo_campus_tanks` gives them to the boxes (one to three a tank, whole, whatever storey you are on), the mesh (`aquarium` in
`campus_front.c`) and `apps/lobby/src/campus_sea.h`, which draws the water and whoever swims. Each swims along a line and its spine follows it. Android and GEOMETRY: SIMPLE have
about half of the fish, and in the drum only those within a storey and a half of you. The glass does not break, nobody can swim in there, and the fish take no notice of you.

**The vault** is under the Helix, down the stairs. One side is lit by sodium, the other by a white panel, and there are walls that stop short of the
floor: slide. Six stacks of gold, $750 each in STORY (ARCADE: 40 biomatter), each a wrench more, two at least. It is filled up again
after a week. Four guards (and two in the lobby) let you walk about. Take gold, hurt one of them or fire down there, and for forty seconds they
shoot: standing still in the middle of them costs half of what you have in twelve seconds, running and sliding less. They shoot the dead at any time.

**In a lab smock or a janitor's overalls** (the phone's WARDROBE; 2026-12-30) you work here. The guards below look round: ten seconds at their post, six
the other way, and for about six seconds in sixteen nobody looks at the gold. A stack taken then is not missed: no wrench, no shot. The words by the
gold say whether one of them looks. Seen, it is as above, and they know that outfit until tomorrow. Out of their sight, something else to wear calms them
down. `bigo_clothes.{h,c}`, PARENA `clothes_rules.prn`.

**Glass** on the storey you are on breaks when it is shot. At the top, in the GLASS ROOM, there is little else: glass walls, and 21 sheets of coloured glass
to see somebody through, or not to.

## The people

**Whoever fills a seat near you:** forty at most, dealt out over 1,602 places to sit, stand or work by the hour: a lecture every hour from nine to five, lunch from a quarter to twelve, the library
and the lounge in the evening, hardly anybody at night but the guards. They are the city's own citizens (`bigo_people`), they walk by the floor
plans, on stairs too, and two never take one chair. They run from the dead and from shots, are bitten, and get up again. The dead come after you
through the doors and up the stairs: under half a minute from the lawn to the third floor of the Helix.

**The students** (2027-01-01) are somebody, wherever you are. Founder: "can we add more students walking around the university? use MISHRI to add some
humanness to them", "they should use the elevator, play games, eat etc just like the sims". 72 are enrolled, the same ones each time in the same city, each with a name,
a subject and one of eight characters (keen, always at the machines, hungry, knows everybody, half asleep, looks at things, late, keeps to themselves).

- **Six needs** grow by the minute: FOOD, FRIENDS, FUN, REST, WORK, WONDER. What they do next is whatever scores best for who they are, the hour and how far it is:
  a lecture, studying, food, coffee, a game, a dance, a picture or a tank to look at, the shelves, a sofa, a friend, home.
- **They go all the way there.** Out of the house, over the lawn, to the lifts: they wait at the gate, let the others out first, four fit in one, and it holds its doors for
  them. One floor is mostly the stairs, and so is a lift that does not come. **You share them:** get in and it goes where you say too.
- **Food is a queue, a tray and a seat.** Whoever serves takes them one at a time, you count as one in the line, and with no seat free they look for another.
- **Friends:** who likes whom starts at a few and grows with talking, playing and eating together. Who likes you enough comes along. They say some eighty things in all.
- **What makes them people** is after MISHRI, the founder's Minecraft bot (`HumannessLayer.ts`, `BehaviorOrchestrator.ts`), with its numbers where it has one: a moment before they start,
  slower when tired; a stop for no reason; eyes that go to each other, to you, to nothing; a head that turns too far and comes back; six moods; on the phone now and
  then. They wave at who they know, step to one side for each other, and cheer at the machines.
- **Look at one from near by** and a card says who it is, what they are doing and with whom, how the six needs are, and what they say. A cloud over a head is what they have just thought of.
- Needs, scores and friendship are after SNUGPIT's neighbours, and those are after GF's cozy game: both had this already, and nothing in them was changed.
- A shot sends whoever is near running; they calm down. One who is killed is not seen again for hours. When you leave the block they stop, and when you come back (or have slept) everybody
  is in the middle of something that suits the hour. Nobody appears or goes before your eyes: whoever is at the edge of the campus waits, on the phone, until you look away.

## How it is made

- **Plans** are letters in `stdlib/shankpit/bigo_campus_plans.prn` (PARENA), 25 floors in cells of 4 units, one letter a cell: walls, glass, doors,
  walls to slide under, stairs, seats, shelves, counters. `tools/campus_plans.py` in PARENA drafts them; `show <house> <storey>` prints one.
  Boxes, picture, seats and the way for whoever walks all come out of the same letters, so they cannot disagree.
- **Numbers and names:** `bigo_campus_rules.prn`, `bigo_campus_folk_rules.prn`; `scripts/gen_bigo_campus_rules.sh`.
- `packages/world/bigo_campus.{h,c}`: where it lies, its boxes. An engine level has 2,048 at most, so only the storey you are on has furniture and
  breaking glass; the ones over and under it have walls, every one below you a floor, stairs and its outer walls. It is built again when you
  change storeys. `bigo_campus_nav.c`: 49,948 nodes, a field of distances to one of them, `bigo_campus_route`.
- `packages/simulation/bigo_barista.{h,c}`, `apps/lobby/src/barista_mesh.c`, `barista_draw.h`: the robot; `barista` in `BigoRun`.
- `packages/simulation/bigo_campus_life.{h,c}`: people, lifts, counters, gold; `campus` in `BigoRun`.
- `packages/simulation/bigo_campus_minds.c`: the students; `bigo_campus_host.h` is what the two share. Numbers and words in PARENA: `bigo_campus_mind_rules.prn`,
  `bigo_campus_mind_words.prn`. 0.3 ms a frame for all 72; ways are found one at a time, and only as far as they go (`bigo_campus_flow_to`).
- `apps/lobby/src/campus_{art,mesh,front}.c`, `campus_draw.h`: 130,000 to 330,000 triangles in vertex buffers where there are any
  (`SHANKPIT_CAMPUS_ARRAYS=1` does without), the storey you are on and the ones beside it. **GEOMETRY: SIMPLE** draws only yours.
  `bigo_campus_draw.c`: the lift's panel, the counters. The black marble mirrors the storey you are on, the one over it and the helix (`cd_shine`): it needs
  8 bits of stencil and `glBlendColor`, draws those meshes twice more, and is off with GEOMETRY: SIMPLE and on Android; `SHANKPIT_CAMPUS_NO_SHINE=1` turns it off.
  People and the lifts are not in it.
- **The way of the dead:** the route hook of `witness_ai.h` may answer 2: "the whole line to there is clear for a body". Then they walk it as it is
  and do not feel for walls, which is what stopped them at door posts and at the foot of stairs.
- Runs recorded before this play in their city as it was (the tape's head says `campus 1` since).

## Checks

`make test-bigo-campus` (418,451: every place to stand can be reached, level ground, room for the boxes in 480 cities, 39 ways walked with the real
physics) and `make test-bigo-campus-life` (the hours, every lift to every storey, every counter, the gold, the robot barista, and that the dead find you in six places;
a whole day of the students, seven to midnight: everybody eats, everybody rides, nobody is stuck, no two on one chair; eight lifts shared with you; a shot; one hurt; you gone and back; a night slept through).
`STUDENTS=1 bin/bigo_campus_life_test` is their day alone, `FOLLOW=3` prints one student's. `SHANKPIT_CAMPUS_WATCH="3;6;0,9"` with `SHANKPIT_BIGO_HOUR=12` stands you beside somebody who is eating, dancing, in a lift.
To look at it: `SHANKPIT_CAMPUS_TOUR="u,v,y,yaw[,pitch];..."` puts you in one place after another (`SHANKPIT_CAMPUS_TOUR_MS` each),
`SHANKPIT_CAMPUS_STATS=1` says what it drew.

## Not there

The people at the university are not on a run's tape: in a recording you see the place, and people of its own in it. The students play the
machines and dance, but not with you, and you cannot talk to them. Who likes whom is not saved with the game. They do not use the robot barista; whoever fills the other seats does.
The card and what they say are in English only. Nothing is taught that you can learn.
