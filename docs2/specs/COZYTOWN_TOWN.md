# COZYTOWN's town: an island of people nobody wrote

2027-01-02. Founder: "can we make another island that is bigger and we can add new citizens every couple days?", "How can we make it more emergent like dwarf fortress?", "backstory motivation personality
all generated at game time so we get new unique citizens on each playthrough", "we can make the current island tutorial island those cute critters are fine and can teach you how to play".

The pirate island with Barnaby, Clover, Pebble, Mabel and Fidget is where you wash up, and they teach you. Behind it, twenty minutes by ferry, is a bigger island with a town on it. Its people are rolled when
you start a game. Nothing that happens there is a script.

## What you find

- **The ferry.** E at the jetty of either island; 20 minutes of the day, free. Or go by boat yourself.
- **The town**: an inn, a market, a square with a fountain and a stage, fields, a wood, a clay pit, a lookout, and 26 plots along the streets. A house stands where somebody built one.
- **People**: six who founded it and whoever came since. It has had ten days before you first hear of it. Every second day the boat brings somebody new, as long as there is a bed at the inn (six) and
  fewer than 32 live there. Some leave.
- **E, TALK**: what is on their mind; and, as you get to know each other, where they are from, what they were like as a child, what happened to them, what they are after, and why here. Give them what they want
  (the prompt says so) and it goes faster.
- **Standing by**: what two of them say to each other, at the top left.
- **The market**: fourteen goods at today's price. Next to none left: up to 2.2 times the usual. Too much of it: down to 0.35. You are one more seller, or buyer.
- **The town book**, by the fountain, and B, page THE TOWN: what happened, who everybody is, and the best things they ever made.
- **A bed**: $6 at the inn. **A house**: $300 for a plot, and the town's carpenters build it like anybody's; then the bed in it is yours.

## How it goes by itself

Time runs in beats of ten minutes, 144 a day. Five things run into each other:

1. **People.** Out of one number: where from (14), a childhood (12), what happened to them (14), what they are after (12), a quirk, two tastes, a trade (12), and eight facets: warmth, temper, drive, curiosity,
   thrift, cheer, honesty, nerve. What they lived through bends the facets. One in some has family here, or an old flame, or a grudge. Names, looks and words come from the same number.
2. **Goods.** Somebody makes them of what somebody else made: flour, then bread; logs, then planks, then houses and chairs; ore, then tools, without which the farmer, woodcutter, carpenter and miner do a little over half.
   A short good is dear and whoever needs it stands idle. Idle for long, and they take up the trade the town lacks.
3. **Memories.** Forty kinds, eight a head: dinner, a row, a friend who left, a roof of one's own. Each weighs something, more or less by who they are, and fades. Together they are a mood, and the mood decides how
   well they work, whom they shout at, and whether they pack.
4. **Each other.** Who likes whom comes of what they are like and of what happened between them, and it drifts. Friends, rows, making up, couples, weddings, splits. What one tells another about a third counts.
5. **The book.** What really happened is written down. They gossip out of it, and the best thing somebody ever makes has one of those events on it: "a stone ground until you can see into it, by Wilma Vetch. Look
   closely, and there it is".

**Nobody dies and nobody starves.** Unhappy people leave, and write.

## One town (seed 7, 40 days, nothing added)

> day 27: Wilma Vetch finished Salt and Honey. · day 28: Wilma Vetch got what they wanted: to make one perfect thing. · day 28: Zeke Nightingale left on the morning boat, to see what else there is. · day 29:
> Wilma Vetch and Lottie Reed were married on the square. · day 39: The whole town ran out of copper ore. · day 39: A letter came for Ravi Kestrel from Zeke Nightingale.

## The lessons

A new game starts with Mabel's. Eight, each from one of the five, in the panel at the top: say hello, pick up three things, plant and water, make something, catch a fish, sell something, sleep, take the ferry. Six have a small
present. None of them locks anything: the ferry goes from the first minute. Games saved before have no lessons, and get a town when they are loaded.

## NEW TOWN

On the front page once there is a COZYTOWN game. Press it twice. The old game is put aside as `var/bigo_cozy.old.txt` (one, the last), and a new number is drawn: other people, another history.

## Where it lives

| | |
|---|---|
| numbers, words | PARENA `stdlib/shankpit/bigo_town_rules.prn`, `bigo_town_words.prn`; `scripts/gen_bigo_town_rules.sh` (never edit the C). Lessons: `bigo_cozy_words.prn` |
| the town by itself | `packages/simulation/bigo_town.{h,c}`: no city, no screen, no player but what it is told |
| its people on the streets, and you | `packages/simulation/bigo_town_run.{h,c}` |
| the island | kind 8 (`BIGO_ISLE_TOWN`) in `packages/world/bigo_isles.c`, cell (1, 0), **only in COZYTOWN's own city**: STORY, ARCADE and recorded runs have the island they had |
| its look | `apps/lobby/src/town_view.h` |
| saved | in `var/bigo_cozy.txt`, lines `town`, `tfolk` and so on, some 20 KB. `TownFolk` is ints in order: **what is new goes at the end** |
| tests | `make test-bigo-town`, part 5 of `make test-bigo-cozy`, `make check-bigo-town-rules` |

To look: `SHANKPIT_COZY_TOWN=seed`, `SHANKPIT_COZY_TOWN_DAYS=n` (days it has gone on), `SHANKPIT_COZY_TOWN_AT="u,v,yaw"` (on the island), `SHANKPIT_COZY_TOWN_MEET=act[,n]` (beside somebody who is doing that:
`TA_*`), `SHANKPIT_COZY_FRIENDS=0..1000`, with `SHANKPIT_COZY_HOUR`. Nothing is written over your game then.

## What was checked

- **40 towns, 120 days each**, with the sanitizers: nobody in two places, no good below nothing, money only where it should be, a town saved and loaded goes on exactly as it would have, no two towns alike. 2,033 people came and
  821 left; between 17 and 32 lived there; 345 weddings, 21 splits, 518 best things ever made; the mood stayed about the middle.
- **You in it**: ferry, talk, gifts, market, inn, a plot and the house on it, the lessons, broken saves, every menu.
- **In the real client on Linux, by script**: square, streets, evening, fields, market, book, people at work, asleep, at a party and on stage, the first morning, saving, NEW TOWN.

## Known limits

- Nobody has played it by hand yet, and no controller, phone or Windows machine has been tried. Whether the prices and the pace feel right is open.
- There is no job for you yet and no condo; you can sell, buy and own a house.
- The words are English only. With this many people you will hear the same sentence from two of them sooner or later.
- Two people who stand in a doorway may clip the wall of it for a moment.
