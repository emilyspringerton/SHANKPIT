# SP-ARCH-COVER: taking cover, shooting from behind it, and climbing

2026-12-25. Founder: "can we start working on gears of war affordances? like the taking cover and climbing, shooting from behind cover etc".

## What there is

| | keyboard and mouse | gamepad | tablet |
|---|---|---|---|
| take cover, let go of it | **C** (hold it while you run: you slam into the first thing that comes) | left shoulder | the round button that comes up |
| along it | A and D | stick | stick |
| come out, aim, shoot | hold **right mouse**, then left | left trigger, right trigger | hold FIRE, or the shield button and FIRE |
| blind fire, staying down | **left mouse** | right trigger | tap FIRE |
| over it | **Space** | A | JUMP |
| off it | push away from it, or C | push away | push away, or the button |

- **Anything that stands there is cover**, if it is high enough: from about a car's bonnet to your shoulders you kneel behind it and shoot over the top or round
  an end; anything taller you stand against and can only shoot round its end. In the middle of a long wall there is no shot, and the sights say so.
- **Behind it nobody in front sees you**, and nobody's bullets reach you. Out of it you are 60% as easy to hit as in the open. From the side or behind you are
  as easy to see as ever.
- **The Men know where you went.** They keep shooting at the edge of it for two to four seconds, each for a different while, and then they come round.
- **Blind fire** goes wide, about five degrees either way: worth something at close quarters, little down a street.
- **Climbing** is the jump key and a way to go. Something up to chest height with a far side: a hand on it and over. Something taller, up to the reach of your
  arms: up onto it. In the air your hands take hold of an edge at the top of your jump, so a jump and a hand get you onto a house of about 19 units (a floor
  is about 10). It needs room on top and a free way up.
- **Parked cars are solid.** Nobody walks through them any more, you can stand on them, and they stop bullets both ways. One that drives off is not cover any more.
- **A wall stops a bullet.** It did not: every gun but the launcher shot people through walls, in every mode. It does now, in every mode.

The view goes over your shoulder while you are behind something or climbing, on the side you can lean out of, whatever view you play in, and back when you leave.
In BIG_O you are then somebody to look at: `BIGO_BODY_YOU`, THE BIG O as the portrait has him, in a hooded violet coat with his mark on the back. The bat he
used to be from outside stands to a zombie's knee. Any other skin you chose is still that skin.

## The parts

- `PARENA/stdlib/shankpit/cover_rules.prn` -> `packages/simulation/cover_rules.c` (`make regen-cover-rules`, `make check-cover-rules`): every number and choice:
  what is cover, which way out, what the trigger does, what they see of you, what can be climbed and how long it takes, where the camera is.
- `packages/simulation/cover.{h,c}`: one tick of one body. It asks the world only through `phys_solid_ray`: the map's boxes, turned ones, the ground, and what
  a host adds. `PlayerState.cover` is its state, and has what others need to know (`hidden`, `mark`, `gun`), so nobody else needs its code.
- `packages/common/physics.h`: `phys_set_cover_hook`, `phys_set_solid_hooks`, `phys_gun_at` (every shot leaves from there).
- `packages/simulation/bigo_cars.c` `bigo_cars_solid_*`: a car as two boxes, bonnet and cabin (PARENA `street-car-hood-cu`, `-cabin-cu`).
- `packages/simulation/witness_ai.c`: `wai_sees_hero`, `pin_ms`. Crouching hides you behind low things too, from The Men and from the dead.
- `apps/lobby/src/cover_view.h` (camera, sights, prompts, button, sounds 67 to 70), `apps/lobby/src/hero_you.h` (his poses).
- Runs on tape keep it (`HERO` columns `cover.*`): a replay shows the pose and the view.
- `make test-cover` (in CI): a yard of walls, a thousand runs of random keys, every kind of parked car, The Men, and random keys in every kind of city.
  `./bin/cover_test say` says where he climbs and what is wrong where. Debug view: `SHANKPIT_BIGO_CARSHOW=6,90,2` puts a taxi in front of you,
  `SHANKPIT_BIGO_GUNS=1 SHANKPIT_BIGO_CLOCK=200` leaves only The Men.

## Invariants

1. **Nothing is marked as cover.** Whatever a level is built of works, and stops working when it is blown away.
2. **A body in cover or on its way up belongs to `cover.c`**: no walking, no jump of its own; climbing, no gravity and no walls either.
3. **It ends when something else happens to you**: thrown, moved, killed, into a car, into deep water, or the thing gone for five ticks.
4. **Not for a mode.** Whoever has `cover.can` set takes cover. The lobby sets it for you in every game on your own machine.

## Not there yet

- **Games over the network.** The server does not know the key, and nothing of this is on the wire.
- **The Men, and anybody else, taking cover themselves.** They stand in the street.
- **A sprint, a roll, a slide into cover, swapping from one to the next, a timed reload.**
- **Low things to hide behind.** Counted over nine kinds of city, a street has cars and corners and very little else that is waist-high.
- Climbing is for boxes and cars: trees, fences drawn as pictures and lamp posts are not climbed.
- Nobody has played it with a gamepad or on a tablet yet; the tests hold the keys down themselves.
