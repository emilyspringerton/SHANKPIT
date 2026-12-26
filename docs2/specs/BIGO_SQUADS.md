# SP-ARCH-SQUADS: The Men, together

2026-12-25. Founder: "lets up the response of the men ... 3 wrenches should be like a hit squad like a swat team / even the 1 and 2 wrench response .... the
men are pretty non dynamic characters to fight currently lets have it more like the squad of commandos from half life 1 or 2".

## What there is

**Who comes** (wrenches in STORY; in ARCADE the clock stands in for them, and they come one or two fewer at a time):

| | on foot | who |
|---|---|---|
| 1 | 3 | the one who gives the orders (red tie, aerial), a suit with a submachine gun, a suit with a shotgun |
| 2 | 4 | one more suit; a dog |
| 3 | 6 | **the hit squad**: one behind a shield, two breachers with shotguns, two riflemen, one far back with a red light |
| 4 | 6 | the same, and a helicopter (`BIGO_HELICOPTER.md`) |
| 5 | 8 | the same, two more rifles, and a worse helicopter |

At most one of them (two from four on) has a katana instead.

**How they come** (founder, the same evening: "the squad like insta spawned on me they need to like drive up"). Somebody calls it in: eight seconds at one wrench,
four at five. Then their long black sedan sets off 150 to 275 units away, on a street you do not look down, and drives to you, or to where you were last
seen; at three wrenches and up the hit squad has a SWAT van, and whoever does not fit in it follows in the sedan. It stops 64 units short of you when it sees
you, 38 when it does not, and they get out of it one after the other, left and right, the driver last. The dogs jump out with them. From the first shot to the
first of them on foot is 15 to 25 seconds (`make test-bigo-ride`, nine kinds of city).

- Shoot the car to half and they get out where they are; blow it up and all of them are gone with it, and count. Shot at the wheel, the same.
- You drive: they stay behind you, and get out when you stop. When they have lost you they drive away.
- Their empty cars stay where they stopped, two at most, and are yours if you want one.
- On an island, in the sea, or where no street leads to you, they come on foot as before.
- **STORY:** one of The Men is worth 90 (three dead are two wrenches, six are three). When nobody of a squad is left, the next one is called five seconds
  later, to where it was, whether anybody sees you or not. Nothing cools while they are on the way; after that ten seconds of nobody seeing you, and then
  about half a minute to a wrench: 40 seconds for one of them killed, under three minutes from five.

**How they fight.** The idea is Half-Life's: only a few of them shoot at once, and the rest use the time.

1. **What one sees, all of them know.** Two may fire at once, three from four wrenches on. Everybody else is doing something else.
2. **Somebody comes round you**: left or right, to 60-110 degrees off, to a place that has a line to you. They share out the sides.
3. **Bursts, and never from the same spot twice**: four or five rounds, a run to the side, four or five more; after four seconds he goes round and whoever
   waited fires. If there is a wall, a car or a bin near he uses it (`docs2/specs/COVER_AND_CLIMBING.md`).
4. **An empty magazine, or a third of his health gone in one go**, and he gets behind something until it is dealt with.
5. **Shotguns come running** (one at a time, two from three on), for five seconds; a shotgun is all of it at 5 metres and nothing at 20.
6. **Lose them** and they fire for a couple of seconds at where you were, then come nearer by halves: one half moves, the other kneels and watches.
7. **Sit still for two and a half seconds, or stay behind something**, and one of them throws a grenade there. A ring on the ground shows where and how long;
   a mark at the sights shows the side when it is near you. It lies there long enough to walk away. Behind a wall it does a quarter.
8. **They do not shoot through each other**, and they run from your rockets and grenades.
9. **They say it over the radio**, one at a time: LEFT SIDE, FRAG OUT, CHANGING MAGAZINES, WE LOST ONE. The words stand over the one who says them (in all
   thirteen languages); the sound is a voice in a tin with no words in it.

**The hit squad's own.** The shield stops everything from in front (58 degrees either side) until it has taken 600 or so; he turns slowly with it, so go round
him, or use something that explodes. The red light finds you, stays on you for a second and a half, stops moving for the last 0.4, and then one heavy round goes
along it: step aside when it stops.

**How hard it is** (`make test-bigo-squad`; a bot with an assault rifle and a person's aim, which keeps moving, 100 health and 100 shield, no cards): one and
two wrenches it wins every time in 15 to 20 seconds, three it wins most times, four about one time in three, five never. Somebody who only stands in the street
lasts 30, 20, 9, 7 and 6 seconds.

## The parts

- `packages/simulation/bigo_squad.{h,c}`: their one head. Once a tick, from `men_tick`: who is here, what they know, who may fire, what each does next
  (`squad-job`), where to, the grenades, the red light, the radio. It gives each a `WitnessManOrder`.
- `witness_ai.c` `wai_man_ordered`: their feet and hands. It keeps their eyes, and does what it was told. With no order they hunt one by one as they did
  (every other mode).
- `PARENA stdlib/shankpit/bigo_squad_rules.prn`: every number, and the choice. `story_rules.prn` (`story-men-most`, `-squad`) and `bigo_run_rules.prn`
  (`bigo-men-squad`): how many.
- `bigo_cars.c` ("a squad comes by car", `bigo_rides_tick`): the call, the road, the doors. Numbers: `ride-*` in `bigo_squad_rules.prn`.
- `apps/lobby/src/bigo_squad_draw.c`: grenades, rings, the red light. `bigo_bodies.c`: their guns (`SquadMan.kit`), the armour (`BIGO_BODY_SQUAD`), the shield.
  `bigo_client.c`: the words and the marks.
- `physics.h` `g_phys_ward_hook`: what a shield lets through. `phys_solid_ray` (`bigo_squad_feel`): how a grenade finds the street.
- The tape (`packages/simulation/bigo_tape.c`) keeps who they are, what they do and say, the light and the grenades.

## To look at it

`SHANKPIT_BIGO_SQUAD=3` (that level, over and over, nobody else, you do not die), `_WATCH=1` (you face the nearest who sees you), `SHANKPIT_BIGO_PEOPLESHOW=4` (all
seven, with their guns up and down). `bin/bigo_squad_bench say 2 7 3` prints a fight, line by line; `table` the numbers above (`make bigo-squad-bench`).

## Limits

- In network games The Men are not there (BIG_O is played alone).
- They do not throw anything back, climb, or get back into their car. Its doors do not open; they stand beside it.
- GUNN, his crew and the guards of the offices are not a squad and fight as they did, on purpose.
