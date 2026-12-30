# SNUGPIT: the cozy mode of BIG_O's city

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

## Keys

E does what the prompt says, Q the other thing, B your bag. In a menu: W S up and down, A D pages, E one, R all of it, ESC closes. F is a boat or a
car, as always. There are no weapons: the bar, the gun and the horde's keys are away.

## Where it lives

| | |
|---|---|
| numbers, words | PARENA `stdlib/shankpit/bigo_cozy_rules.prn`, `bigo_cozy_words.prn`; `scripts/gen_bigo_cozy_rules.sh` (never edit the C) |
| the mode | `packages/simulation/bigo_cozy.{h,c}`; `bigo_run_tick` hands over to `cozy_tick` |
| its look | `apps/lobby/src/bigo_cozy_draw.{h,c}` |
| the lobby's side | `apps/lobby/src/cozy_host.h`: start, keys, sounds, `var/bigo_cozy.txt` |
| test | `packages/simulation/bigo_cozy_test.c`, `make test-bigo-cozy`, `make check-bigo-cozy-rules` |

To look at things: `bin/shank_lobby --snugpit`, with `SHANKPIT_COZY_FRESH=1`, `SHANKPIT_COZY_RICH=0..6` (projects that stand, and some of
everything), `SHANKPIT_COZY_HOUR=hour`, `SHANKPIT_COZY_AT=0..7` (bench, pot, counter, orders, pile, bed, seat, the end of the jetty),
`SHANKPIT_COZY_FISH=1` (it fishes by itself), `SHANKPIT_START_POS`. With the first
three set, nothing is written over your saved game.

## What was checked

- The headless test: the rules, once round the island, 42 days played by a bot, a second play of five days, saves out and in, broken saves, and that
  nobody can be hurt. On Windows, **without** the sanitizers `make test-bigo-cozy` asks for: this toolchain has none.
- In the real client on Windows, by script: the village by day and night, bag, trades, pot, counter, orders, pile, a present, casting,
  mining, sleeping, the menu, and a game saved and gone on with.

## Known limits

- **Nobody has played it by hand yet.** How it feels, and how loud it is, is not judged.
- **The balance is a bot's.** A very diligent one had the whole village built on day 8. After that money has little to go on: about $65,000 on day 40.
- English only. The words are not in the language files.
- On touch the prompt, the slots and the menus answer a finger in the code; not tried on a phone. With a mouse the menus are keys only.
- One player. Its days are not recorded under RUNS.
- Sounds are plain tones, and there is no music of its own.
