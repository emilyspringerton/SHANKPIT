# SP-ARCH-RAPTORS: a pack in the city

2026-12-25. Founder, with `velociraptor_rigged.glb`: "add velociraptor enemies that start spawning after you defeat duck / they should be coordinated high
speed pack hunters".

## What there is

**When.** THE DUCK spends his fight putting down eggs. One of them was not a dragon's: fourteen seconds after he has gone the first pack comes, three of
them. In ARCADE the next follows about forty seconds after the last of one is dead, then sooner, and each pack is bigger, up to eight; each is tougher too
(190 to 430 of health). In STORY they are out there for good once he is down (the save keeps it), three to five at a time, every three to four minutes.

**In STORY they live here from the first day** (2026-12-28; founder: "There should be velociraptors in there, but I've never seen them"). THE DUCK or no DUCK:
twenty-five seconds in, the first pack of three comes trotting along the streets across your view, and another every minute and a half or so. They are after
whoever is slow (the dead, citizens, The Men): they run him down together, and stand over him for five seconds. You they leave alone. Come within 27 units
and the nearest stops, calls and looks at you; **stand still and it goes its way**; come nearer than 15 (24 at a run, 20 in a car), or hurt one, and they are
after you, as below. Forty seconds without a bite and they lose interest. The map shows them while they are about their own business. Other people's cars
they jump over; yours they do not see coming.

**How they hunt.** The pack decides, not the raptor:

1. **They come up round you**, 60 units off, low. Four seconds or so.
2. **One shows itself** in front of you and stays there. The others go round, to where you are not looking.
3. **It calls, one answers, and the ones behind you go**: two at once, three when there are five or more. They set off so that they arrive together.
   A leap from up to 27 units, a bite or two, through and out the other side.
4. **The rest circle at a run** and take their turn. They stay out of your sights, and wait up to two seconds for you to look somewhere else.
5. **Kill one and the rest break off**, for a second and a half, and begin again.
6. **The last of a pack runs for it.** If it gets 135 units away, the next pack is nine seconds behind it. Kill it and you have your forty.

**One of them.** 67 units a second at you; you run 42, and 57 with Shift. Barriers, cars and low walls it jumps without slowing down. If you are on a roof it
climbs the wall. Get your sights on it and three times in five it hops aside (not when you hold a blade). A hit of 70 or more knocks it over. The head counts
three times, the tail less than half. A leap that lands holds you for two thirds of a second. In the water you are safe: they run up and down the edge.
Behind cover they come at the side that is open. They bite what is in their way, your horde, the dead and The Men too, and people run from them.

**What you see of them.** A red mark at the edge of the sights for each one that is coming from where you do not look, redder the nearer. The map shows the
one in front, whoever is at you, and whoever has just called or been hit; the ones that are creeping up on you it does not.

## The parts

- `PARENA/stdlib/shankpit/bigo_raptor_rules.prn` -> `packages/simulation/bigo_raptor_rules.c` (`make regen-bigo-raptor-rules`, `check-…`): how many and
  when, every distance, speed and time, who goes and from where, what a bite is.
- `packages/simulation/bigo_raptor.{h,c}`: `pack()` is the hunt, `runs()` one of them on the move. It knows the world only through rays
  (`bigo_raptors_feel`, the host gives it `phys_solid_ray`): ground, roofs, walls, parked cars.
- `assets/goldenband/raptor/`: the founder's model, taken in with GOLDENBAND `gbtool import --gltf velociraptor_rigged.glb --out raptor --all-clips`: 29 bones,
  368 faces, six colours, all thirteen clips. `apps/lobby/src/bigo_raptor_draw.c` makes a pose of them: one clip runs into the next, at speed the legs swing half
  as far again as they were made to, the head follows you, the tail swings against the turn. The pen line round it is the same skin, fatter and black.
- Eight sounds (`packages/audio/audio.c` 71 to 78), made like all the others here, by arithmetic.
- Runs on tape keep them (table `raptor`): where, which clip and how far into it.
- `make test-bigo-raptors` (in CI): the numbers against the clips themselves, when they come and go, packs of three to eight on a plain, over a wall, round a
  house, up 12, 24 and 36 units of wall, somebody in cover, and packs in four kinds of city; never in a wall, under a street or in the sea.
  Debug views: `SHANKPIT_BIGO_RAPTORS=n` (a pack, and you do not die), `_WATCH=1` one goes through its clips in front of you, `=2` one runs round you, `=3` one
  goes up the wall you look at.

## Not there yet

- **On the game server.** Like the dogs and THE DUCK, they are in games on your own machine.
- **Doors.** They go where you go in the open, and over and up things; into a shop they come by its door if the street plan leads them there, not by looking for it.
- **Sleeping, a nest.**
- **Raising one of your own.** Their remains are biomatter like a bug's.
- Nobody has fought them by hand yet. The tests stand in a street, or walk about in it; how hard a pack is for somebody who aims and runs is a guess.
