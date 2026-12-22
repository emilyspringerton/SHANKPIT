# BIG_O WAR: your horde fights my horde

*2026-12-22. Status: the rules exist, are tested and simulated headless (`packages/simulation/bigo_war.c`). Not in the game yet:
no mode, no server, nothing on screen.*

Founder: "i mean its not pvp right now ... how do we evolve it into a multi player pvp wehere your horder fights my horde" ... "ok so there
are 3 teams nueuteral and the pvpers it can be a bit like dota and bring in the rules of REDGARDEN". With it came pasted AI
answers. They were checked against the code; "From the paste" says what was kept.

## The match

Two players (later two teams) in the BIG_O city, first person, with BIG_O's guns. A core each, 416 m apart on one avenue.

1. Every 30 s each core sends a wave of zombies down the avenue at the other. They meet in the middle.
2. The city's own dead stand between them, on nobody's side. Most carry a strain.
3. **Every second kill of yours walks in your next wave.**
4. **The DNA you harvest decides what the wave is**: FROST, ROT, JITTER, TITAN, CLIMBER at 3, 6 and 9 strands. A horde carries
   four splices; the newest pushes out the oldest. Both players see the other's next wave, so it can be answered.
5. **A core can only be shot while your horde stands at it.** Break it and you win. After ten minutes: the healthier core, then
   more kills.

## What the simulator changed

`make sim-bigo-war`: scripted players over whole matches (about a minute). It is why rules 3 to 5 read as they do.

| First version | What happened | Now |
|---|---|---|
| cores could always be shot | running past everybody won 10 of 10, in 58 s | only with your horde there |
| every colour could be maxed | all fifteen splices for everybody within the match | room for four |
| steady waves | equal or not, 0 damage to either core in 10 minutes | waves toughen by the minute, kills count for more |

Now, in 4 matches a line: better aim (150 against 100 damage a second) wins 4 of 4 from either side in about 7 minutes; doing
nothing loses in 2; farming beats only pushing, but it takes 9 minutes.

Open: equal bots over 24 matches went 8 left, 16 right. That can be chance; it is not proven fair. Hunting one colour loses to
taking whatever is near (the walking costs more than the colour gives), so **DNA is not yet a good enough reason to choose**.
The bots have perfect aim and no nerves: none of this says it is fun.

## Why the horde is not player slots

Every single-player zombie is a `PlayerState`, and there are 70. A war peaked at 128 bodies in the simulator. So a body is its own small
record, 9 bytes on the wire: 128 of them and both sides' state are 1180 bytes, one packet. The struct has no globals, so a server can
hold it and a trainer can run many.

## From the paste

- Kept: three teams, waves down the avenue, kills send reinforcements, strains mutate what you send, both clients build the same
  city from one seed, mode number 113 (it is free).
- "You don't need new infrastructure": not so. `bigo_run`, the cars and the zombie AI are written for `players[0]` (37 places, plus
  dozens of globals in `witness_ai.c`), the server has no city, and two hordes do not fit the slots.
- "Headless training is ready": `apps/training/headless.c` is three small functions around player 0. The war struct is the better thing
  to train on.
- Later, if the match needs them: REDGARDEN's shop, the Kings, synergy decay, The Men sent at the leader, a wall that drops at 4:00.
- Not planned: city blocks that change sides (REDGARDEN's card-game grid; the founder cancelled that game as boring).

## Order of work

1. ~~Rules, tests, simulator.~~ Done.
2. **Two people online.** Mode 113: the server owns the war and the city, the war packet, bodies drawn and shot at, cores, a HUD with
   both next waves. Bots take empty seats. *The first version to play; decide here whether it is fun.*
3. **Your BIG_O in it.** Cards without the pause, the pack, Ultimates, heat: lift `bigo_run` from one hero to one per player.
4. **Teams**, up to 10v10, more avenues, and what is worth taking from REDGARDEN.
5. **Trained bots.** The slow half (which colour, farm or push) first: it is a small discrete choice on this struct. Aim and movement stay
   scripted until that works. The league of past versions (PFSP) comes after there is one bot worth beating.
