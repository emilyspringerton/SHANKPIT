# The arcade in the city

Founder 2026-12-31: "we have multiple games like Brawl Pit, and Bedrock Racers, and ShankPit 360 ... can we put them into the ... arcade in
ShankPit", "in the actual city", "there's already cabinets in there, but we can make it so that the games actually work", "make sure ShankPit GF
is in there too. It'll be like the same game itself as in itself."

**What you do.** Walk into any shop called ARCADE (a strip mall's, or one in a row under flats). Every machine is one of four games, with its
name over the screen. E or F before one plays it; on a controller the button that does things, on a tablet a finger on the words. Shift+M, or
BACK on a controller, steps back from it. E goes on where you were, until another machine is played: there is one slot.

| machine | what it is | module |
|---|---|---|
| BRAWLPIT | the fighter, as in the CONSTRUCT | `assets/levels/brawlpit/` |
| BEDROCK RACERS | the rocket cars with the ball and the corner goals (PARENA `stdlib/bedrockracers/`), against bots. Not the CONSTRUCT's rally races, which need a server of their own | `assets/levels/bedrockracers/` |
| SHANKPIT 460 | the arena shooter, a bot match to 13 | `assets/levels/shankpit460/` |
| SHANKPIT GF | GF's ARCADE: this city again, drawn by PARENA, as a raptor or a land shark | `assets/levels/gf_arcade/` |

**The city waits.** While a game is in front the run's clock, its sound and everybody in it stand still, as behind the in-game menu (`game_hold`).

**Where things are**
- Which game is in which machine, how near is near: PARENA `bigo_city_rules.prn` (`bigo-arcade-game`, `bigo-arcade-near`). The smallest arcade has
  four machines, and they are the four games.
- Where the machines stand: `bigo_arcade_machines()`, `bigo_arcade_at()` in `packages/world/bigo_lots.c`; how they look: `apps/lobby/src/city_lots.h`;
  E, the prompt, the waiting city: `apps/lobby/src/city_arcade.h`.
- The games are T0 levels (`docs/T0_LEVEL_WASM_CONTRACT.md`): PARENA `stdlib/arcade/cab_level.prn` is what their surfaces share, `sp_level.prn`,
  `br_level.prn` and GF's `gf/level/ar_level.prn` the rest. GF's title, cards, bars and last screen are a web page's elsewhere; here they are drawn.
- They are 3D games that draw every pixel themselves. Interpreted that is 31 to 58 ms a picture on a 2-core box. So each module is also translated to
  C (`scripts/wasm_aot.py`, `packages/wasm_host/wasm_aot.h`): 4 to 7 ms. The translation is used only for the very bytes it was made from. A STOPGAP;
  the notes at the top of the script say for what.

**After changing one of the games:** `make arcade-levels` (needs ../PARENA, ../GF and LLVM 18), then commit the modules and the translations.

**Tests:** `make test-bigo-arcade` walks in from the street to every machine of every arcade it finds, in every kind of city. `make test-arcade-aot` plays
each game interpreted and translated at once and compares all of their memory. `make check-arcade-aot`: no translation is stale.

**Not there yet:** the machines are silent (the host plays no level's sound). No online matches, and no scores kept past closing the game. BRAWLPIT does
not take a controller, only BACK. No touch controls inside the games. STORY's nearest arcade is twelve blocks from home, and no map shows it.
Seen in the Linux client with a virtual controller only: nobody has tried a real one, Windows or a tablet.
