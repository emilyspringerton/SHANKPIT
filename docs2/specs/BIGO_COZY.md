# COZYTOWN: the cozy mode of BIG_O's city (SNUGPIT until 2027-01-02)

2027-01-02. Founder: "CozyTown thats what I want to call it I want it to be cozy town where you start on a pirate iland and just live your life in the cozy town you can buy a house
or a condo or whatever, get a job, make friends, have a garden, live your life; make that the inspiration for the soundtrack first and then we will build towards it", and "after that we have to
ensure there is an economy and then we will work on adding more cozy town citizens". **The order, then: 1 the soundtrack (done), 2 an economy, 3 more citizens.** The menu says COZYTOWN and `--cozytown`
starts it. Below, and in the code, it is still SNUGPIT; saves are the same.

2026-12-28. Founder: "adding COZYPIT or whatever its called to shankpit native", then "cozy branch is the right thing its just a starting point
and needs to be taken to the next level with like gatherable trade goods and crafting etc you can copy a lot of that from GFD GoblinFoxDragon but
again make it cohesive with SHANKPIT Arcade [as much as possible]".

The name is the working title of GF's `cozy` branch (`gf/cozy/`). It is one string on the menu and one flag (`--snugpit`).

## What it is

The haven isle off STORY's city, with nobody bad on it. Five neighbours live there, you have a hut, and everything is a present or a trade.
Nobody and nothing can be hurt, nothing wilts, and no clock runs out. It is the same city, sea, boats, weather, day and controls as ARCADE and
STORY: a third mode on `BigoRun` (`BigoCozy cozy`), not another game beside it.

| From | What |
|---|---|
| GF `cozy` | the neighbours, the garden, hugging trees, how snug you are, the lanterns to the balloon, the box models |
| GoblinFoxDragon | ten trades, success by skill against difficulty, fine work, the day's trade, rocks and picks, most of the recipes |
| ARCADE | the islands and what grows on them, the X you dig, boats, shops in town, the HUD's panels, slots, map and tracker |

One thing of GFD's was left out on purpose: an attempt that does not come right gives everything back.

## A day

06:00 in your bed to whenever you go back to it (from 18:00). It stays 02:00 until you do.

- **Gather.** 33 goods are found, caught or grown. Trees give logs, resin, fibre and coconuts (E), or a hug (Q). Stones give clay and ore, better
  on other islands and with a better pick. The tide leaves things on the beach. E by the water casts a line; press E again when it says PULL.
- **Grow.** Eight beds: strawberries, sunflowers, pumpkins, in 1, 2 and 3 watered nights. A dry bed waits.
- **Make.** 51 recipes, at the bench (WOODWORK, SMITHING, CLOTHCRAFT, JEWELLERY) and Mabel's pot (COOKING, APOTHECARY). Skills go to 100, a tenth
  at a time. Each day is good for one trade. Fine work is worth double; it comes with skill, with the neighbour whose trade it is, and with being snug.
- **Trade.** Mabel buys everything, less for each one more of the same that day, and more for the day's two favourites. The order board on the
  beach has three orders that wait for ever. Shops in town buy too, at their own prices.
- **Give.** Each neighbour would like one thing a day. Hearts, and a present back.
- **Build.** Six projects from the village's pile: a string of lanterns, flower boxes (honey every morning), bunting, the windmill (flour), a pond
  (it waters the garden) and a balloon (orders pay more). Each needs three goods and enough hearts. It stands the next morning.

## The first island teaches, and a town lies behind it (2027-01-02)

The five critters give eight short lessons in a new game, and the ferry at the jetty goes to a bigger island with a town whose people are made up anew for every game: `COZYTOWN_TOWN.md`. Fidget
starts on the next project himself in the morning when the pile is full and there are hearts enough (before, a pile filled too early stayed a pile).

## The neighbours have lives of their own (2026-12-31)

Founder: "Let's make it really robust", "a lot of different interactions", "We need to have emergent behavior. So how can we have little things that
can lead to emergent behavior?", "give them each their own personalities", "you kind of wonder if they're like a real player or not", "Give them some life."
How they move comes from MISHRI, the Minecraft bots. Built first on GF's `cozy` branch, and written again in C for this game.

Nothing below is a script. Each has eleven traits (`snug-m-trait`) and the same seven small rules; what happens in the village comes of those.

1. **Needs.** Hungry, lonely, restless, tired, curious. They grow at his own speed, and he does what he feels like most: his work, a bowl from Mabel's
   pot, a rest, somebody's company, a look at something, your garden, or you.
2. **Things.** Their work makes real things, and they carry them, eat them and give them away. Mabel's soup wants ingredients, so somebody must bring them.
3. **News.** Whoever sees something tells it, and it grows with the telling. What you did comes back to you: two bass were four when they returned.
4. **Crazes.** Each is mad about some thing, and it is catching. When most of them are, it stands on the stump in the village. Then it is over, and
   for a while nobody wants to hear of it.
5. **Tunes.** Hummed, picked up from each other, forgotten. If enough know the same one by the fire, they sing it.
6. **Fondness.** For each other, and there is only so much to go round: more for one is less for the rest by morning. So best friends differ
   from game to game. They can fall out, and make it up.
7. **You.** Five levels of friendship, over days. Four chapters of his own story each, presents nobody asked for, and he may come along with you.

They hesitate, turn a little too far, stop on the way, change their minds, stare into nothing, look back at you, and give you room if you stand too close.

**Talking.** After E, up to three things you could say: **1 2 3**, on a controller **D-pad left, right and X**, or a finger. Which three depends on him,
the hour, your bag and what has happened: ask for news, tell some, give something, lend a hand, hum, dance, hug, speak well of somebody, come along.
**Overheard:** what they say to each other stands at the top left if you are near. **B, NEIGHBOURS:** how fond of you each is, what he is doing, mad about and humming.

## Its music (2027-01-02)

Seven pieces, written for it, one life in order. Each has the same three notes in it (mi, re, and sol below: "co-zy town"), in its own key and time.

| | Piece | You hear it | |
|---|---|---|---|
| 1 | COZY TOWN | in the town, and by day when nothing else is going on | C, 98, ukulele, felt piano, clarinet |
| 2 | WASHED ASHORE | your first day; at sea, and on other islands | D mixolydian, 6/8, whistle, concertina, frame drum |
| 3 | KEYS TO THE PLACE | at your own door | F, a waltz, music box, piano, cello |
| 4 | CLOCKING IN | at the bench, the pot, the counter, the orders, in a shop | G, 122, swung, clarinet, marimba, woodblock |
| 5 | PULL UP A CHAIR | with a neighbour who talks or two who do not, and in the evening | D, bossa, concertina, nylon guitar |
| 6 | TOMATOES BY JUNE | in the garden | A, 84, flute, kalimba |
| 7 | LAMPS ALONG THE HARBOUR | from 21:00 to 05:00 | B flat, 66: the first one again, slowly |

Nothing is cut short because you walked past something: you must have been there 10 seconds and the piece have played 70. Then it goes out softly. Between two there are 14 seconds of sea, and never the same one twice
running. No recordings: the scores, the arrangements, the thirteen instruments and the sound of each are PARENA's `stdlib/shankpit/cozy_music.prn` on `stdlib/media/acoustic.prn`; `packages/audio/cozy_music.c` plays
them (about 1% of a core), `bigo_cozy_near` says what you are about. `SHANKPIT_MUSIC=0..100` is the volume, `SHANKPIT_COZY_MUSIC=1..7` plays one over and over. `make cozy-album OUT=dir` writes all seven as WAV;
CUTFORGE, the video editor, has them under its Music button. `make test-cozy-music`: bars, harmony, tuning, loudness, clicks, and nine hours of wandering about.

## Keys


E does what the prompt says, Q the other thing, B your bag, **H your skateboard** (`BIGO_SKATE.md`). In a menu: W S up and down, A D pages, E one, R all of it, ESC closes. F is a boat or a
car, as always. There are no weapons: the bar, the gun and the horde's keys are away.

## Where it lives

| | |
|---|---|
| numbers, words | PARENA `stdlib/shankpit/bigo_cozy_rules.prn`, `bigo_cozy_words.prn`; the neighbours' in `bigo_cozy_mind.prn`, `bigo_cozy_talk.prn`; `scripts/gen_bigo_cozy_rules.sh` (never edit the C) |
| the mode | `packages/simulation/bigo_cozy.{h,c}`; `bigo_run_tick` hands over to `cozy_tick` |
| the neighbours' minds | `packages/simulation/bigo_cozy_folk.{h,c}`; `bigo_cozy_host.h` is what the two share |
| its look | `apps/lobby/src/bigo_cozy_draw.{h,c}` |
| the skateboard, and the slab behind the village | `packages/simulation/bigo_skate.{h,c}`, `docs2/specs/BIGO_SKATE.md` |
| the lobby's side | `apps/lobby/src/cozy_host.h`: start, keys, sounds, `var/bigo_cozy.txt` |
| test | `packages/simulation/bigo_cozy_test.c`, `make test-bigo-cozy`, `make check-bigo-cozy-rules` |

To look at things: `bin/shank_lobby --snugpit`, with `SHANKPIT_COZY_FRESH=1`, `SHANKPIT_COZY_RICH=0..6` (projects that stand, and some of
everything), `SHANKPIT_COZY_HOUR=hour`, `SHANKPIT_COZY_AT=0..7` (bench, pot, counter, orders, pile, bed, seat, the end of the jetty),
`SHANKPIT_COZY_FISH=1` (it fishes by itself), `SHANKPIT_COZY_FRIENDS=0..1000` (how fond of you they are), `SHANKPIT_COZY_STILL=1` (they stand where they stood before), `SHANKPIT_START_POS`, `SHANKPIT_COZY_SLAB=x,z,yaw` (on the skate slab, units from its middle). With the first
three set, nothing is written over your saved game.

## What was checked

- The headless test: the rules, once round the island, 42 days played by a bot, a second play of five days, saves out and in, broken saves, and that
  nobody can be hurt. On Windows, **without** the sanitizers `make test-bigo-cozy` asks for: this toolchain has none.
- In the real client on Windows, by script: the village by day and night, bag, trades, pot, counter, orders, pile, a present, casting,
  mining, sleeping, the menu, and a game saved and gone on with.

- The neighbours, on Linux **with** the sanitizers: ten days left alone (they eat, nobody is stuck or in the sea, crazes and friendships change), every
  choice, news that grows, a friend who comes along to another island, saves out and in, older saves, broken saves. In the real Linux client by script: talking and
  choosing by keys, a present, being followed, overheard lines, the evening fire, the NEIGHBOURS page.

## Known limits

- **The neighbours: not tried** with a controller in the hand or on a phone, a friend on another island has only been seen by the test, and nobody has listened to the tunes.

- **Nobody has played it by hand yet.** How it feels, and how loud it is, is not judged.
- **The balance is a bot's.** A very diligent one had the whole village built on day 8. After that money has little to go on: about $65,000 on day 40.
- English only. The words are not in the language files.
- On touch the prompt, the slots and the menus answer a finger in the code; not tried on a phone. With a mouse the menus are keys only.
- One player. Its days are not recorded under RUNS.
- Sounds are plain tones. The music was made and checked by measuring it (tuning, harmony, balance), **not by ear**.
