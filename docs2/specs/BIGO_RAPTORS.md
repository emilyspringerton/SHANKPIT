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

**They are machines, and look it** (2026-12-28; founder: "we need to reskin the model so it looks like a robot raptor because it moves like a robot because it was
trained to be one"). Her raptor's outline and greens as enamel on steel: a brass motor at every joint the physics drives (two side by side at hip, knee, toes and the root
of the tail, so those are the wide ones), rams, hoses, louvred ribs, a steel muzzle, ground sickle claws, blades down the back; the end of the tail has springs in the
physics, and is a steel whip. You can read one: **eyes** amber while it goes about its business, red when it is after you; **four lights on its back**, how much is left in
it; the glow in its throat is a call; sparks from half its health down; the tally on its flank is which of the pack it is. A dead one goes dark, scorched, its neck gives
way, and it sparks for seven seconds. They cry through something that is not a throat, and you hear their motors.

**How they hunt.** The pack decides, not the raptor:

1. **They come up round you**, 60 units off, low. Four seconds or so.
2. **One shows itself** in front of you and stays there. The others go round, to where you are not looking.
3. **It calls, one answers, and the ones behind you go**: two at once, three when there are five or more. They set off so that they arrive together.
   A leap from up to 27 units, a bite or two, through and out the other side.
4. **The rest circle at a run** and take their turn. They stay out of your sights, and wait up to two seconds for you to look somewhere else.
5. **Kill one and the rest break off**, for a second and a half, and begin again.
6. **The last of a pack runs for it.** If it gets 135 units away, the next pack is nine seconds behind it. Kill it and you have your forty.

**One of them.** Up to about 70 units a second when you run from it, 60 to 65 in the thick of it; you run 42, and 57 with Shift: from sixty units behind it has you in seven seconds. Barriers, cars and low walls it jumps without slowing down. If you are on a
roof it climbs the wall, and up there it minds the edge. Get your sights on it and about half the time it hops aside (not when you hold a blade). A hit of 70 or more
knocks it over: it lies there, gets its legs under it and is up again in about a second. The head counts three times, the tail less than half. A leap that lands
holds you for two thirds of a second. In the water you are safe: they run up and down the edge. Behind cover they come at the side that is open. They bite what is
in their way, your horde, the dead and The Men too, and people run from them.

**What you see of them.** A red mark at the edge of the sights for each one that is coming from where you do not look, redder the nearer. The map shows the
one in front, whoever is at you, and whoever has just called or been hit; the ones that are creeping up on you it does not.

## Nothing of its legs is played back

2026-12-28. Founder: "you know how we used Golden Band to animate the robot dogs? ... I want to do the same treatment, but for the velociraptors."

- **A body.** GOLDENBAND weighed one out of the founder's own model: seventeen links and sixteen joints where its bones are, 32 kg by the volume inside its mesh.
  Its muscles are the leg motors of a real two-legged robot, Unitree's G1, with the torque, the speed and the inertia their maker measured.
- **Physics.** Every raptor is simulated, about a hundred times a second of yours: weight, claws that grip and slip, a tail that swings against its turns. A bullet is
  a push where it hits. Speed, corners and landings are what the body can do, not what a rule says; it can stumble and fall.
- **Two networks** decide what the joints do. One goes: stand, sneak, walk, run, turn, jump and land. The other gets up, from any position. They were trained on the same
  physics, some 150 million steps on two cores, with slopes, kerbs, slippery ground, blows and leaps thrown at them. The clips of the model are the style they were
  paid to keep to.
- **What the hunt says to it** is only: so fast, that way, keep low, leap there. Everything in "How they hunt" is decided as before.
- **Still from the clips:** neck, head, jaw and arms, always; and all of it while it goes up a wall.
- Its clock runs 1.95 times as fast as yours. The model is two metres long and here it is eleven units; at your clock it would move like something heavy.

How well it goes, by itself, on its own scale (one metre a second of its own is 10.9 units a second): GOLDENBAND README, "A two-legged one, with a tail".

## The parts

- `PARENA/stdlib/shankpit/bigo_raptor_rules.prn` -> `packages/simulation/bigo_raptor_rules.c` (`make regen-bigo-raptor-rules`, `check-…`): how many and
  when, every distance, speed and time, who goes and from where, what a bite is.
- `packages/simulation/bigo_raptor.{h,c}`: `pack()` is the hunt, `runs()` the will of one of them, `lives()` its body: GOLDENBAND `gbiped.c`, the ground under each
  toe, walls, blows. It knows the world only through rays (`bigo_raptors_feel`, the host gives it `phys_solid_ray`): ground, roofs, walls, parked cars.
- `packages/goldenband/gbiped.{h,c}`, `gquad_rules.{h,c}`: from GOLDENBAND `src/`, unchanged; the physics, the servos, the network and the gaits are PARENA
  (`stdlib/goldenband/{tree_dyn,servo,policy,biped_gait}.prn`).
- `assets/goldenband/robot_raptor/`: the body, seven clips as joint angles, two networks (97 KB each), from GOLDENBAND `assets/robots/raptor`. Without them no raptors
  come. `SHANKPIT_ROBOT_RAPTOR=<dir>` takes another set.
- `assets/goldenband/raptor/`: the founder's model, taken in with GOLDENBAND `gbtool import --gltf velociraptor_rigged.glb --out raptor --all-clips`: 29 bones,
  368 faces, six colours, all thirteen clips. The bones and the clips are what moves; her hide is no longer drawn. `apps/lobby/src/bigo_raptor_draw.c` makes a pose of them:
  trunk, legs and tail as physics has them, neck, arms and jaw from the clip that goes with it, in step; the head follows you.
- `apps/lobby/src/raptor_shell.{h,c}`: the machine that hangs on those bones: 28 bones' worth of bars from the truck sheet, 14,832 corners, cut once at the start
  (`ink_bake_*` in `ink_model.c`) and then two arrays a bone; the pen line is the same bars, fatter, in five widths by distance. Beyond 95 units only the big pieces, beyond 300
  no line. Eight of them on screen: 2 to 4 ms in all, on a computer that draws without a graphics card.
- Eight sounds (`packages/audio/audio.c` 71 to 78), made like all the others here, by arithmetic: the old cries through `synth_machine`, and `synth_servo` under them.
- Runs on tape keep them (table `raptor`): the pose physics gave them, which clip and how far into it.
- `make test-bigo-raptors` (in CI): the numbers against the clips themselves, when they come and go, packs of three to eight on a plain, over a wall, round a
  house, up 12, 24 and 36 units of wall, somebody in cover, and packs in four kinds of city; never in a wall, under a street or in the sea.
  Debug views: `SHANKPIT_BIGO_RAPTORS=n` (a pack, and you do not die), `_WATCH=1` one goes through its clips in front of you, `=2` one runs round you, `=3` one
  goes up the wall you look at, `=4` as 2, and every three seconds it is thrown or knocked down, `=5` as 2, and it goes
  through how it can be: calm, uneasy, after you, crying, hit, half gone, nearly gone, dead. `_SPEED=` its own metres a second, `_LOOK=1` you look at it.

## Not there yet

- **On the game server.** Like the dogs and THE DUCK, they are in games on your own machine.
- **Doors.** They go where you go in the open, and over and up things; into a shop they come by its door if the street plan leads them there, not by looking for it.
- **Turning flat out.** It takes a corner at a walk or a trot as it is told to; at a full sprint it hardly turns, so it slows first.
- **Their bodies do not feel each other**, or you: they are kept apart by rule.
- **Sleeping, a nest.**
- **Raising one of your own.** Their remains are biomatter like a bug's.
- Nobody has fought them by hand yet. The tests stand in a street, or walk about in it; how hard a pack is for somebody who aims and runs is a guess.
