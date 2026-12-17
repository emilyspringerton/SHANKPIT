# quests/

Every `.quest` file here is a quest in the game's quest log (press **J** in the game). They teach the engine,
track bugs and plan features, for every game in the multiverse (`world:`).

Write one:

```bash
bin/devquest new bigo.900.my-quest --title "My quest" --kind feature --event 105
```

Minimal file:

```
id: bigo.900.my-quest
title: My quest
world: bigo
kind: learn
event: 105
hint: One line for the HUD tracker.
---
What to do and why. Plain text. Indented lines keep their layout in the journal.
```

A quest completes when the game dispatches its `event` (a REFLUX action id) or when its `check` command exits
0 under `bin/devquest check`. Nobody ticks a quest off by hand.

The full format, the completion record, points and the leaderboard: [`docs/DEVQUEST_API.md`](../docs/DEVQUEST_API.md).
