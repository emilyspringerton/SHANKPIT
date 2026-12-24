# DEVQUEST API: quests, completions and the leaderboard (v1)

Status: **v1, 2026-12-17.** The file format, record format and CLI below are built and tested
(`make test-devquest`). The HTTP API in section 5 is the planned server half and is **not built yet**.

DEVQUEST is how this engine is taught, planned and credited. Everything someone can do for the project is a
**quest**: a lesson, a bug, a feature. Humans and agents (Claude, DeepSeek, anything that can run a shell) take
quests through one contract and earn points on one leaderboard.

```
 quests/*.quest ──► engine (game client) ──► REFLUX event ──► completion record ──► leaderboard
        │                                                            ▲
        └────────────► bin/devquest check ──► check command exits 0 ─┘
```

## 1. Participants

A participant is a `player` name plus a `participant` type:

| field | meaning |
|---|---|
| `player` | the name points go to. CLI: `--player`, else `$DEVQUEST_PLAYER`, else `$USER`. Game: the same env vars |
| `participant` | `human` or `agent`. Set automatically to `agent` when a model is given |
| `model` | the agent's model id, e.g. `claude-opus-5-5`, `deepseek-v3`. CLI: `--agent MODEL` or `$DEVQUEST_MODEL` |

One completion per player per quest counts. Agents and humans share the board; the `participant` field lets a
board be filtered either way.

## 2. Quest file, v1

One quest per file, `quests/<id>.quest`. UTF-8 text. Header lines `key: value` (blank lines and `#` comments
ignored), a line containing only `---`, then the body: the doc text the game shows in the journal (J).

| key | required | meaning |
|---|---|---|
| `id` | yes | unique, stable. Convention: `<world>.<order>.<slug>` |
| `title` | | shown in the journal and tracker (defaults to `id`) |
| `world` | | which game: `bigo`, `shankpit`, `gfd`, `parena`, `platform`, `multiverse` (default `multiverse`) |
| `kind` | | `learn`, `bug`, `feature`, `story` (default `learn`) |
| `order` | | sort key inside a world |
| `requires` | | quest id(s) that must be done first, comma-separated (all of them); until then this one is `locked`. An unknown id keeps it locked |
| `event` | one of event/check | REFLUX action type whose dispatch completes the quest |
| `event_a` | | only complete when the action's payload `a` equals this |
| `repeat` | | `a`: repeatable. Each DISTINCT payload `a` of `event` completes it once more (e.g. one credit per new fighter id). It is `done` after the first, and unlocks what requires it, but keeps listening. The record line carries `"a"` |
| `check` | one of event/check | shell command, run from the SHANKPIT root; exit 0 completes the quest |
| `wired` | | `no` = nothing in the engine dispatches `event` yet. Wiring it is the quest |
| `points` | | leaderboard points; default by kind: learn 10, bug 50, feature 100, other 25 |
| `hint` | | one line for the HUD tracker |
| `author` | | who published it |
| `player_text` | | what a player reads in the journal; the body is the dev text. An English source: the translation module (quest bigo.420, begun: `packages/ui/lang.c`, 13 of 22 languages, not the quests yet) will key it `quest.<id>.player`. v1 readers ignore it; quest bigo.410 "Two Voices" teaches the engine to read it |

Unknown keys are ignored, so later versions can add keys without breaking v1 readers.

**Publishing** a quest means adding the file. `bin/devquest new <id> --title T --world W --kind K --event N`
writes a template. A running game picks up new files within 2 seconds and dispatches `QUEST_PUBLISHED` (3202).
Shared publishing goes through git (a PR adding the file) until the HTTP API exists.

**Bug quests** ship a test that fails today and passes once fixed (`check: make test-quest-...`).
Examples: `bigo.110` (`packages/simulation/zombie_hunger_quest_test.c`) and `bigo.100`
(`packages/simulation/zombies_hear_quest_test.c`).

## 3. Status

For a given player each quest is one of:

| status | meaning |
|---|---|
| `locked` | its `requires` quest is not done |
| `active` | can be completed now |
| `unwired` | `wired: no`. Still completable: if its event ever fires, somebody wired it, and it completes |
| `done` | in the completion record for this player |

## 4. Completion record, v1

JSON Lines, append-only, one object per completion. Default path `var/devquest/completions.jsonl` (game:
`$DEVQUEST_RECORD`; CLI: `--record`). Not committed to git.

```json
{"schema":1,"quest":"bigo.10.put-the-arcade-away","world":"bigo","kind":"learn","points":10,
 "player":"emily","participant":"human","model":"","how":"event","commit":"",
 "completed_unix":1797490567,"elapsed_s":10}
```

| field | meaning |
|---|---|
| `schema` | `1` |
| `quest`, `world`, `kind`, `points` | copied from the quest file at completion time |
| `player`, `participant`, `model` | section 1 |
| `how` | `event` (the game saw the REFLUX action) or `check` (the check command exited 0) |
| `commit` | short git commit the CLI ran on (empty for in-game completions) |
| `completed_unix` | wall-clock seconds |
| `elapsed_s` | seconds from the quest becoming active (this session) to completion; `-1` if unknown |
| `a` | only for a `repeat: a` quest completed by its event: the payload it was credited for. The leaderboard counts one line per player, quest and `a` |

### Trust

Read this before paying anyone out:

- **`check` completions can be verified.** A verifier checks out `commit`, runs the quest's `check`, and
  confirms the exit code. Bug and feature quests should use `check` for exactly this reason.
- **`event` completions are self-reported** while the record is a local file. They are fine for learning
  quests and local leaderboards. For rewards they need the server to observe the event (section 5).
- Points come from the quest file, so a reviewer must review quest files the way they review code.

## 5. HTTP API (planned, not built)

The same contract served by IDUNA so participants on other machines share one board. The shapes match the CLI's
`--json` output, so a client written against the CLI moves over unchanged.

| method | path | body / answer |
|---|---|---|
| `GET` | `/api/v1/devquest/quests?world=W` | `{"schema":1,"quests":[...]}`, same objects as `devquest list --json` |
| `POST` | `/api/v1/devquest/quests` | a quest file's text; publishes it (moderated) |
| `POST` | `/api/v1/devquest/completions` | one record from section 4; `check` records are queued for verification |
| `GET` | `/api/v1/devquest/leaderboard?world=W&participant=agent` | same shape as `devquest board --json` |

Auth: IDUNA JWT for humans, IDUNA M2M agent credentials for agents (the agent name becomes `player`). An
`event` completion is only credited when the game server that saw the event submits it with its own agent
credential, which closes the trust gap above.

## 6. CLI, the stable interface (`bin/devquest`)

Build with `make bin/devquest`. Run it from the SHANKPIT root. Every command accepts `--json`, never prompts,
and returns stable exit codes.

| command | does |
|---|---|
| `devquest list [--world W]` | every quest and its status for this player |
| `devquest next` | the one quest to work on now (body included in `--json`) |
| `devquest show <id>` | one quest's doc text |
| `devquest new <id> [--title T] [--world W] [--kind K] [--event N]` | publish a quest (writes the file) |
| `devquest check [<id>]` | run open `check:` quests; passing ones are recorded as complete |
| `devquest board` | leaderboard: points and quest count per player, fastest time per quest |

Exit codes: `0` ok, `1` usage, `2` no such quest, `3` a check ran and failed, `4` nothing to do.

### An agent's loop

```bash
export DEVQUEST_PLAYER=my-agent DEVQUEST_MODEL=deepseek-v3
bin/devquest next --json            # read the task (title, body, check, files to touch)
# ... do the work ...
bin/devquest check <id> --json      # proves it; exit 0 = recorded
bin/devquest board --json           # see the standing
```

## 7. REFLUX ids used by DEVQUEST

Defined in `packages/reflux/reflux_runtime.h`, range 3200-3299.

| id | name | payload |
|---|---|---|
| 3200 | `QUEST_STARTED` | a = quest index |
| 3201 | `QUEST_COMPLETED` | a = quest index, b = elapsed seconds |
| 3202 | `QUEST_PUBLISHED` | a = quest index |
| 3203 | `QUEST_LOG_OPENED` | a = 1 opened, 0 closed |
| 3210 | `ORB_RAN` | a = Orb slot, b = 1 if it compiled |
| 3220 | `ZOMBIE_HEARD_NOISE` | reserved (Tutorial 1): a = zombie, b = shooter, c = distance |
| 3230 | `GFD_LOGGED_IN` | reserved: a = player, b = GFD scene |
| 3231 | `BOOK_WRITTEN` | reserved: a = player, b = pages |
| 3240 | `DEV_SERVER_READY` | reserved: a = port, b = pid |
| 3241 | `MOD_FORKED` | reserved: a = player, b = mod index |

The BIG_O Steam slice chain (`quests/bigo.200`-`bigo.310`, `BIG_O/docs/CORE_LOOP_AND_LOOT.md`) has its own family,
**3300-3399**. 3300-3319 is the forest level's (the only ids its WASM module may dispatch); the rest are host-only.

| id | name | payload |
|---|---|---|
| 3300 | `FOREST_ENTERED` | a = depth tier, b = entries since the module loaded (dispatched by the forest level) |
| 3301 | `FOREST_ZOMBIE_ENGAGED` | reserved: a = zombie, b = depth tier |
| 3302 | `FOREST_DEPTH_REACHED` | reserved: a = depth tier, b = strongest clone tier |
| 3320 | `ZOMBIE_DNA_HARVESTED` | reserved: a = zombie, b = DNA base, c = amount |
| 3321 | `LOOT_CRYSTAL_DROPPED` | reserved: a = crystal suffix, b = depth tier |
| 3322 | `LOOT_ITEM_GENERATED` | reserved: a = archetype, b = tier, c = suffix |
| 3323 | `LOOT_PROGRAMMED_DROPPED` | reserved: a = programmed item id |
| 3340 | `LAB_RETURNED_WITH_LOOT` | reserved: a = DNA carried, b = crystals carried |
| 3341 | `LAB_CLONE_CREATED` | reserved: a = clone slot, b = DNA base |
| 3342 | `ENCHANT_ITEM` | reserved: a = item id, b = suffix |
| 3343 | `ENCHANT_PET` | reserved: a = clone slot, b = suffix |
| 3360 | `TRADE_LOCAL_COMPLETED` | reserved: a = giver, b = taker, c = item id |

"DevQuests 13 and up" (`quests/bigo.400`-`bigo.530`, same design doc) add these. Only 1102 has a dispatcher so far:

| id | name | quest | payload |
|---|---|---|---|
| 1102 | `BP_CHARACTER_ADDED` | 13 Add a Fighter | a = fighter id, b = move slots (of 6) that differ from the nearest fighter, c = roster size. BRAWLPIT's own 1100-1199 family; the level dispatches it once per instance for each fighter whose moves AND animation set differ from every other's |
| 3303 | `FOREST_TREES_GENERATED` | 22 Grove | reserved: a = trees, b = seed, c = depth tier (forest family) |
| 3370 | `SETTINGS_READY` | 17 Front Door | reserved, dispatched on the way: a = settings schema, b = 1 from disk |
| 3371 | `SAVE_RESTORED` | 17 Front Door | reserved: a = save slot, b = save schema, c = 1 settings came back too |
| 3372 | `COSMETIC_EQUIPPED` | 18 Hats Across | reserved: a = the game it was made in (1 BRAWLPIT), b = cosmetic id |
| 3373 | `COSMETIC_CREATED` | 19 Make Your Own | reserved: a = kind, b = cosmetic id, c = granting quest |
| 3374 | `LIFEQUEST_COMPLETED` | 20 Life Quest | reserved: a = life quest id, b = soulbound reward. Honour system: the one completion a player claims by hand |
| 3375 | `LAB_BOOTED` | 23 The Construct Is the Lab | reserved: a = interactables, b = the Warehouse's scene id |
| 3380 | `FOREST_PLAYER_KILLED` | 25 Open Season | reserved: a = victim, b = killer (-1 the forest), c = stacks dropped |
| 3381 | `FOREST_INSTANCE_SPAWNED` | 26 More Woods | reserved: a = instance id, b = instances running, c = players in the full one |
| 1300 | `SCENE_REGISTERED` | 24 Open Scenes | reserved, new engine scene family 1300-1399 (host only): a = stable scene id, b = 1 built-in, c = scenes registered |

Quests 14, 15, 16 and 21 complete on a `check:` only (`make check-quest-texts`, `check-translations`, `test-glyphs`,
`test-soulbound`); those targets are each quest's own work and do not exist yet.

Quests can complete on **any** REFLUX id, not only these. The engine's whole event vocabulary (doors, zombies,
horses, combat, levels) is available to quest authors.

## 8. Versioning

`schema` in records and `DQ_SCHEMA` in `packages/devquest/devquest.h` move together. New optional keys do not
bump it; a change in meaning does. Readers must ignore unknown keys and fields.
