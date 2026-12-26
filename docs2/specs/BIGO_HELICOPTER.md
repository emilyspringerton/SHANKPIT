# SP-ARCH-HELICOPTER: over your head

2026-12-25. Founder: "for 4 wrenches lets have them bring out the helicopter (give the helicopter a gatling gun like the big rig has that shows where he is
shooting and similar indicator for oncoming missiles from the helicopter".

## What there is

**When.** From four wrenches on (in ARCADE from the clock's fourth level, four and a half minutes). "THEY HAVE A HELICOPTER", one of the squad says so over the
radio, and six seconds later it is there. One at a time. Shot down, the next one comes after a minute or so if they still want you. When they have lost
interest it flies home. It does not come while BIG RIG or THE DUCK is fighting you.

**How it flies.** Round you, sixty units off, as low as the houses let it and still see you: it tries 34 units up, then 48, 66, 90, 125, 170. It feels the city with
rays (`phys_solid_ray`), goes up when there is something ahead, and never where there is something over it. Get a wall between you and it, and it looks for
another place: that takes it a second or three. Indoors it cannot do anything about you but wait.

**The gun** is BIG RIG's smaller sister. It winds up for a second while a ring shows where the fire will begin, thirty units short of you; then the ring walks after
you for three seconds, 31 units a second (36 at five wrenches). You walk 42, and 57 with Shift: keep going and it never gets there. Stand in it and it takes 50 a second.

**The missiles**: two, at five wrenches four, one after another. Each has its ring on the ground before it has left: the ring closes while it flies (1.6 seconds or
more), and when you are in it, or nearly, there is a mark at the sights: which side it is on and how long you have. The first goes where you are, the second where you are
going, the others round you. So: out of the first ring, and not in a straight line.

**The light.** When they have lost you (STORY) it goes round where you were last seen with a searchlight. It sees what is in the light and nothing else.

**What brings it down.** Anything you have: rifle, bow, backpack, rockets (which count nearly three times). The glass and the tail rotor count as a head. 1,500 of
health in STORY, 1,900 at five wrenches, 1,800 and 8 a second in ARCADE; no single hit takes more than 520. It smokes from half, burns from a quarter. Then it comes
down spinning, and that is an explosion too: do not stand under it. The wreck burns for three quarters of a minute, with two shield packs beside it, and the rocket
launcher if you have none. It pays $650 in STORY.

**Five wrenches** is all of it: eight of the hit squad, three cars, the dogs, and this with a quicker gun and four missiles.

## The parts

- `packages/simulation/bigo_heli.{h,c}`: all of it. `men_tick` calls it. A body like the others: a player slot (`WITNESS_AI_ROLE_HELI`, kind 9 in
  `bigo_run_target_kind`), `body_scale` -1, its own ray (`bigo_heli_ray`).
- `PARENA stdlib/shankpit/bigo_heli_rules.prn`: every number.
- `apps/lobby/src/bigo_heli_draw.c`: the machine, rings, light, smoke. The marks and the bar are `bigo_client.c`'s (one icon for missiles and grenades).
- `packages/audio`: `audio_play_heli` (a blade going round, louder the nearer; a missile for you; the alarm as it falls).
- The tape keeps it (tables `heli` and `bolt`).
- `make test-bigo-heli`: nine kinds of city, forty-five seconds standing and forty-five walking in each: it stays out of the walls, stays with you and sees you; nobody is
  hit who is not in a ring; whoever leaves a missile's ring is not hurt by it.

## To look at it

`SHANKPIT_BIGO_HELI=4` (or 5: it and nobody else, you do not die), `_WATCH=1` you look at it, `2` you look at the ground. `SHANKPIT_BIGO_SQUAD=5` with `_ALL=1` is
five wrenches. `bin/bigo_heli_bench say 0 1 4` prints a flight (`make bigo-heli-bench`: city, 0 standing 1 up and down 2 round, level).

## Limits

- A house that comes into the world where it flies (the city is built round you as you go) can be round it for a quarter of a second; it goes straight up and out.
- Nobody gets out of it, and you cannot fly it.
- Your horde cannot reach it. Your backpack can.

## Measured

The bot in ARCADE (16 runs, skill fair, at most 700 s each): it came 29 times, was shot down 25 times and killed the player in none of them; 885 of its 3,918 rounds hit. Half of the runs were still going at the limit (with the squads alone, 429 s; a bot shoots a helicopter better than a hand on glass does, so read it as "it does not end runs by itself", no more).
