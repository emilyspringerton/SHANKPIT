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
| **run** | hold **Shift** with W | press the left stick | push the stick right up and hold it there |
| off it | push away from it, or C | push away | push away, or the button |

- **Anything that stands there is cover**, if it is high enough: from about a car's bonnet to your shoulders you kneel behind it and shoot over the top or round
  an end; anything taller you stand against and can only shoot round its end. In the middle of a long wall there is no shot, and the sights say so.
- **Behind it nobody in front sees you**, and nobody's bullets reach you. Out of it you are 60% as easy to hit as in the open. From the side or behind you are
  as easy to see as ever.
- **The Men know where you went.** They keep shooting at the edge of it for two to four seconds, each for a different while, and then they come round.
- **Blind fire** goes wide, about five degrees either way: worth something at close quarters, little down a street.
- **The Men take cover as well.** Three in four of those with guns, once they have you in sight and you are not close: they run to something that stands
  between you and them, kneel, come up for one to three shots, and go down again. Round a corner they step out and back. Down there your bullets do not
  reach them, only their hats show; hit one while he is up and he stays down longer. Behind cover yourself, you hear them on your wall from theirs. Come
  round theirs and they take the other side of it, or stand and fight; not finding you twice, they come looking. The ones with swords still just come.
- **There is something to get behind along the kerbs:** concrete barriers in rows of one to three, planters with a hedge, crates, bricks on a pallet, by
  what kind of place it is, clear of lamps, bus stops and crossings, and chest-high from both sides of a sloping pavement. Quiet streets of houses have none.
- **The run** is for getting from one thing to the next: head down, 38% faster than you walk (57 units a second to 42), for four seconds; the bar under the
  sights is your breath. All of it is back in five, and with a quarter back you can go again. Forwards only, and a shot, aiming or crouching ends it.
  Nobody hits you as easily while you do it (70% of a moving mark). Hold C as well and you slam into the first cover that comes; Space goes over it.
- **How tall you are.** Since 2026-12-30 a person is 2.7 units tall (`packages/common/humanoid.h`); what counts as low cover is still anything from 2 to 5. Behind something
  taller than you, you stand instead of kneeling, and to shoot over it you pull yourself up on it. The Men do the same (`witness_ai_eye_up`). Nobody sees over a
  wall that is taller than he is, so they have to have seen you go behind it.
- **Climbing** is the jump key and a way to go. Something up to chest height with a far side: a hand on it and over. Something taller, up to the reach of your
  arms: up onto it. In the air your hands take hold of an edge at the top of your jump, so a jump and a hand get you onto a house of about 19 units (a floor
  is about 10). It needs room on top and a free way up.
- **Parked cars are solid.** Nobody walks through them any more, you can stand on them, and they stop bullets both ways. One that drives off is not cover any more.
- **A wall stops a bullet.** It did not: every gun but the launcher shot people through walls, in every mode. It does now, in every mode.

The view goes over your shoulder while you are behind something or climbing, on the side you can lean out of, whatever view you play in, and back when you leave.
In BIG_O you are then somebody to look at: `BIGO_BODY_YOU`, THE BIG O as the portrait has him, in a hooded violet coat with his mark on the back (or what you put on him in the phone's WARDROBE: `BIGO_WEARS_*`, `bigo_bodies.c`). The bat he
used to be from outside stands to a zombie's knee. Any other skin you chose is still that skin.

## The parts

- `PARENA/stdlib/shankpit/cover_rules.prn` -> `packages/simulation/cover_rules.c` (`make regen-cover-rules`, `make check-cover-rules`): every number and choice:
  what is cover, which way out, what the trigger does, what they see of you, what can be climbed and how long it takes, where the camera is.
- `packages/simulation/cover.{h,c}`: one tick of one body. It asks the world only through `phys_solid_ray`: the map's boxes, turned ones, the ground, and what
  a host adds. `PlayerState.cover` is its state, and has what others need to know (`hidden`, `mark`, `gun`), so nobody else needs its code.
- `packages/common/physics.h`: `phys_set_cover_hook`, `phys_set_solid_hooks`, `phys_gun_at` (every shot leaves from there).
- `packages/simulation/bigo_cars.c` `bigo_cars_solid_*`: a car as two boxes, bonnet and cabin (PARENA `street-car-hood-cu`, `-cabin-cu`).
- `packages/simulation/witness_ai.c`: `wai_sees_hero`, `pin_ms`. Crouching hides you behind low things too, from The Men and from the dead.
- `cover_run` (`cover.c`, PARENA `run-*`) is the run, through `phys_set_run_hook`. Shift also turns the action bar's page; a page with nothing on it no longer
  comes up, so the number keys go on choosing guns.
- `cover_hide` (`cover.c`, numbers PARENA `men-hide-*`) finds a place for one of The Men, looking from where he is and from a few steps to each side and
  back; `wai_man_hide` (`witness_ai.c`) is what he does there. `witness_ai_set_hide(NULL)`: they stand in the street.
- `emit_low` (`packages/world/bigo_city.c`, PARENA `bigo-low-*`): what stands along the kerbs. A run recorded before it plays back in a city without it
  (`BIGO_KIND_BARE`).
- `apps/lobby/src/cover_view.h` (camera, sights, prompts, button, sounds 67 to 70), `apps/lobby/src/hero_you.h` (his poses).
- Runs on tape keep it (`HERO` columns `cover.*`): a replay shows the pose and the view.
- `make test-cover` (in CI): a yard of walls, a thousand runs of random keys, every kind of parked car, The Men, and random keys in every kind of city.
  `./bin/cover_test say` says where he climbs and what is wrong where. Debug view: `SHANKPIT_BIGO_CARSHOW=6,90,2` puts a taxi in front of you,
  `SHANKPIT_BIGO_GUNS=1 SHANKPIT_BIGO_CLOCK=200` leaves only The Men; `SHANKPIT_BIGO_KERBS=n[,far]` stands you before the n-th thing along the kerbs, with
  two of them behind it when there is a `far`.

## Invariants

1. **Nothing is marked as cover.** Whatever a level is built of works, and stops working when it is blown away.
2. **A body in cover or on its way up belongs to `cover.c`**: no walking, no jump of its own; climbing, no gravity and no walls either.
3. **It ends when something else happens to you**: thrown, moved, killed, into a car, into deep water, or the thing gone for five ticks.
4. **Not for a mode.** Whoever has `cover.can` set takes cover. The lobby sets it for you in every game on your own machine.

## Not there yet

- **Games over the network.** The server does not know the key, and nothing of this is on the wire.
- **Anybody but you and The Men** taking cover: citizens run, the dead do not care.
- **A roll, swapping from one cover to the next in one move, a timed reload.**
- **Low things among houses.** HILL TOWN, SUNBELT and GARDEN CITY have cars, fences and corners to hide behind and few barriers.
- Climbing is for boxes and cars: trees, fences drawn as pictures and lamp posts are not climbed.
- Nobody has played it with a gamepad or on a tablet yet; the tests hold the keys down themselves.
