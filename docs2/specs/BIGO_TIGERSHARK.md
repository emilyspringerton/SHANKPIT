# SP-ARCH-TIGERSHARK: what the scientists made

2026-12-26. The founder's models, sent without a word: `scientist_rigged.glb` (with `scientist.py`, which makes it) and `tigershark_rigged.glb`. The first is
the body of BIG_O's enemy scientists now (`docs2/specs` has no spec of its own for them; README "The enemy scientists"). The second, a shark on two legs with
wrapped hands, is something they made.

## Where you meet one

**At a scientist's heels (ARCADE).** The first scientist of a run comes alone. The second brings one, and every other one after him; two at a time at most.
It stands nine units from him, on the side you are on. Get within 84 units of either of them, or hurt it, and it comes for you; it goes back when you are 160
from him. **Kill him and nobody holds it**: it comes however far you run, rests less between attacks, and goes for his horde as well as yours.

**In the sea (OLD PORT in ARCADE, STORY's city).** After seven seconds in deep water (twelve in STORY), swimming or in a boat, a fin comes from 80 units away
and goes round you, nearer and nearer. Then it goes under; that is the warning, 1.3 seconds of it. Then it comes up at you: 24 of your health, and it pulls you
under. A boat that is flat out it does not catch; one that does less than 42 % of that it rams (56 of its 260). It comes up the beach after you, no more than 46
units from the water, and goes back in. Out of the water for 16 seconds and it has lost you.

**THE CRATER (both).** The island that is a ring with the sea in it and a rock in the middle. A scientist has settled on the rock, under the shrine; two of
them go round him. You can shoot at him from the rim (he has his ray, 70 units), go in by the gap in a boat, or swim. He stays where he is, 900 health, and has no
horde. Leave and they are there when you come back; kill him and nobody is, ever. STORY pays $1800 for him.

## One of them

8.4 units tall, three times as tall as anybody (people are 2.7: `packages/common/humanoid.h`). 61 units a second at you, a little more than you do flat out, for 3.6 seconds; then it is out of breath for 2.4.
When you are under 35 % of your health it smells it, and does 66.

| | from | what it is | costs |
|---|---|---|---|
| **the bite** | 15 units | at a run: its head goes back for a quarter of a second, then all of it at you, straight. Backing away does not help; one step aside does | 20 |
| **the claws** | 8 units | right, then left | 11 each |
| **the kick** | 19 to 56 units | down on its haunches while a ring closes on the ground where it will come down; **over a house** if one is in the way, and then the ring gives you longer | 26 in the middle, nothing 6.5 units from it |
| **up to you** | 4 to 15 units over it | a flip on to whatever you stand on; higher than that it climbs | |

After each it goes round you for about a second, side on. **Its gills count 3.2 times** and light up while it does that; its head half as much again; its back,
shark skin, half. 260 inside 1.3 seconds and it reels, once in seven seconds. Barriers, cars and low walls it goes over. A car it shoves about, and it costs the
hull. Whoever is in its way it bites. 1080 health the first, 220 more each after that, 2400 at most; 900 in the sea.

What you see: its bar and its name while it is at you, an arrow at the edge of the sights when it is where you do not look, a dot on the map (in the water only
while the fin shows). Its eyes are yellow; red when nobody holds it.

## The parts

- `PARENA/stdlib/shankpit/bigo_shark_rules.prn` -> `packages/simulation/bigo_shark_rules.c` (`make regen-bigo-shark-rules`, `check-…`): every number above.
- `packages/simulation/bigo_shark.{h,c}`: `runs()` on its feet, `swims()` in the water, `mind()` whose it is, `come()` and `crater()` when. It feels the world by rays, as
  the raptors do (`bigo_feel.h`, taken out of `bigo_raptor.c`); in water it stands on the bed, whatever a ray says.
- `bigo_rival_settle` (`bigo_rivals.h`): a scientist with a home, who stays there. The only one STORY has.
- `assets/goldenband/shark/`, `assets/goldenband/scientist/`: the founder's models, `gbtool import --gltf … --all-clips`: 25 and 22 bones, ten and twelve
  colours, seventeen clips each, thirteen and nine of them in use.
- `apps/lobby/src/rig_model.{h,c}` draws them and the raptors. `bigo_shark_draw.c`: **no clip swims**, so it is made there: the standing pose laid on its belly, the
  neck back, the tail straight out behind, and a wave through it from the chest to the feet, faster the faster it goes. The fins that come out are the model's own.
- Eight sounds (`packages/audio/audio.c` 93 to 100), by arithmetic like the others.
- Runs on tape keep them (table `shark`).
- `make test-bigo-shark` (in CI): the numbers against the clips; whose it is; that the kick comes down in its ring and when it said; gills and back; nine of them
  through the streets of four kinds of city; a house between you; backing away from a bite and stepping aside from it; six swims with the fin before every bite; the beach; a slow boat and a fast one; three craters.
  Debug views: `SHANKPIT_BIGO_SHARK=1` one at you, `2` one goes through its clips, `3` one swims in the air before you, `4` a scientist with his, `5` you are put into the sea, `6` it only kicks;
  `_LOOK=1` you look at it. `SHANKPIT_BIGO_CASTSHOW=3` a scientist by himself.

## Not there

Several in one hunt that work together (that is what the raptors are for); one that is yours; anything in a canal.
