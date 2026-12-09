# Bringing the cosy verbs into GoblinFoxDragon: hug a tree, then kick a dandelion

**Date:** 2026-12-09
**Scope:** full implementation report. No code was changed for this report.
**Repos read:** `PARENA`, `SHANKPIT`, `GoblinFoxDragon` (`917dac5`), `IDUNA` (`b19b44c`),
`WOTAN`.

**Question:** SHANKPIT/PARENA already has cosy rules for hugging a tree and kicking a dandelion.
Can we bring the hug-a-tree verb into GFD so a hug counts toward a "trees hugged" stat, and a badge
can be awarded for it? What would the full implementation take?

**Short answer:** the rules exist; the **playable verb does not**. `cozy_rules.prn` is a pure
decision library with a C host wrapper and a conformance fixture, but no game wires it to an
interaction yet. GFD already has the exact precedent for a client-detected tree: the Druid's
`attune` (`druid.go:19-28`). Hamr World finds the tree (`sv_trees.prn sp_tree_near`) and the host
rewrites a bare `ja attune` into `ja attune pine|oak|birch` (`nk_host_survival.prn:1101-1110`,
`nk_host_gfd.prn:230-234`); the server checks town/kind but cannot see the tree.

So the work is:

1. emit the cosy rules to Go (or hand-port five functions) and test them against the existing
   parity fixture;
2. add a server-authoritative `hug` command with the 8 s cooldown and a persisted per-character
   `trees_hugged` counter;
3. add a host rewrite so `/hug` names the tree the hero stands at, plus the flavour line;
4. show the stat in `status` and a `cozy` command;
5. award the tree-hug badges through the badge system from `BADGE_HUNTING_ECOSYSTEM_REPORT.md`.

Kicking a dandelion is the same shape but is blocked on a different missing piece: Hamr World does
not place any dandelions yet, so there is nothing to find or kick. Do hug first.

---

## 1. What actually exists today

### The shared rules (PARENA)

`PARENA/stdlib/shankpit/cozy_rules.prn` is the source of truth. It is pure integers, no host state,
no clock. The decisions it owns:

| Rule | Value | Line |
|---|---|---|
| dandelion kick cooldown | 900 ms | `cozy_rules.prn:44` |
| kick comfort lift | 60 permille | `:47` |
| kick puffs | 3..6 from the head's seed | `:51` |
| daylight threshold | 250 permille | `:55` |
| kick allowed | is a dandelion, off cooldown, daylight | `:60` |
| tree hug cooldown | **8000 ms** | `:69` |
| hug comfort | 120 permille | `:71` |
| trunk huggable threshold | **400 permille** of the thickest trunk | `:75` |
| hug allowed | trunk ≥ 400 and off cooldown | `:77` |
| hug diminish | 1000, 700, 500, 350, 250, floor 200 | `:84` |
| comfort target by mood | 650 idle, 800 curious, 500 bored, 400 tired, 200 startled | `:96` |
| comfort drift | one permille/tick toward the target | `:104` |
| flavour lines | 6 kinds, deterministic index | `:113-118` |

The file header says why it is shared: "both worlds must agree on what 'cosy' costs and what it
gives back, or the two worlds will feel different for a reason nobody chose."

### The C host (SHANKPIT)

`SHANKPIT/packages/simulation/cozy.h` is a header-only host for the generated rules. It owns the
timestamps, the day count and the actor's comfort, and asks the rules everything else:

- `CozyActor` (`cozy.h:44-53`): `mood`, `comfort`, `seed`, `kicks`, `hugs_today`,
  `last_kick_ms`, `last_hug_ms`, `started`.
- `cozy_try_kick` (`:81-91`) and `cozy_try_hug` (`:95-104`).
- `cozy_cooldown_left` (`:73-78`), including the `started` flag that prevents the first hug from
  being refused for 8 s measured from time zero.

`packages/simulation/cozy_rules.c` is generated from the `.prn` by
`SHANKPIT/scripts/gen_cozy_rules.sh`. `packages/simulation/cozy_test.c` asserts both the shared
fixture and host behaviour; `make test-cozy` runs it (`SHANKPIT/Makefile:806-812`).

`PARENA/stdlib/shankpit/cozy_parity.txt` is the fixture both hosts assert (103 rows; the C test
explains the five-integer row format). It already covers hug cooldown, comfort, allowed/refused
trunk values, and diminish.

### The missing piece

`rg cozy_try_hug` finds only `cozy.h` and `cozy_test.c`. No SHANKPIT game loop, no TRAPX host, no
NOOBTOPIA checkout, and no GFD code calls it. `SHANKPIT/site/index.html:51` lists "Cosy verbs —
`shankpit/cozy_rules.prn` — 103 rows, both sides" as a conformance claim, not as a shipped
interaction. **GFD would be the first real host for a cosy verb.**

### The GFD tree precedent: Druid Attune

This is the pattern to copy. The server comment is explicit (`apps2/mud/druid.go:19-28`):

> "The trees are Hamr World's, so its page names the one the hero stands at (PARENA
> `sv_trees.prn sp_tree_near` -> `nk_host_survival.prn surv-attune-cmd`); the server checks the
> name and that the druid is out of town, but cannot see the tree. A text-MUD druid types the kind
> itself."

The chain:

1. **Client finds the tree.** `sv_trees.prn:177-188`:
   - `sv-attune-reach` = 5.0 units (touching distance for the biggest oak);
   - `sv-tree-near` walks `g-sv-trees-n`, ignores felled trees (`talive` 0), returns the nearest
     standing kind (1 pine, 2 oak, 3 birch) within reach;
   - `sp-tree-near` is the exported wrapper.
2. **Host names it.** `nk_host_survival.prn:1101-1110` rewrites a bare `ja attune` to
   `ja attune pine|oak|birch`; `nk_host_gfd.prn:230-234` calls that rewrite from `gfd-command!`,
   which every typed command and every button goes through.
3. **Server validates what it can.** `druid.go:288-315` refuses in town (`p.zoneID ==
   townZoneID`, zone 4), refuses without a kind, and accepts the kind. It cannot verify the tree is
   there.
4. **Text MUD works too.** A telnet/SSH player types `ja attune oak` directly.

The trees themselves are drawn by the client only (`sv_trees.prn`), deterministically from the
zone seed. `sv-trees-reset!` runs on every zone build (`sv_zone.prn:70`), and `sv-meadow?`
(`sv_city.prn:25`) only changes the road exclusion, so the client can draw trees in town too.
The server's zone-4 gate, not the picture, is what makes town "no wild trees".

### What the trees are made of

`PARENA/stdlib/shankpit/tree_rules.prn`:

- trunk widths (axis 3 of part 0): pine 600, oak 900, birch **400** milli-units (`:30-44`);
- scale 800..1250 permille (`:78-79`), applied to every part.

The cosy threshold is "400 permille of the thickest a tree gets", i.e. relative to the 900 oak
trunk. So a full-scale birch is 400/900 ≈ 444 (huggable), a minimum-scale birch is 320/900 ≈ 355
(too thin). That is the intended "you cannot hug a sapling" rule, and it is computable client-side
from `tree-part(kind, 0, 3) * scale`.

---

## 2. Design decisions

### 2.1 The server owns the count; the client owns the tree

The client is the only side that knows where the trees are. The server is the only side that can
keep a durable, non-spoofable count per character. Split it that way:

- **Client:** find the nearest huggable tree, enforce the 8 s cooldown for a responsive refusal,
  send `hug <kind>`.
- **Server:** validate zone/combat/KO, enforce its **own** 8 s cooldown, increment the counter,
  persist it, choose the flavour line, award badges.
- **Trust:** the server cannot verify a tree is physically there. That is the same compromise as
  `attune`, and it is acceptable because the verb has no combat, loot or competitive effect. Do not
  pretend it is authoritative about the tree; do make it authoritative about the count.

A modified client could send `hug oak` every 8 s anywhere in a field zone. It would earn a cosmetic
badge faster. That is the whole downside. If that ever matters, the next step is a tree id
(grid cell + zone seed) in the command and a per-tree-per-day set on the server; v1 does not need
it.

### 2.2 Persist the count in GFD's `var/`, not in the player struct

The MUD already persists per-character journals to `var/mud-quests.json` keyed by IDUNA
`character_id`, with an atomic write and best-effort failure (`apps2/mud/quest_persist.go:13-80`).
A `var/mud-cozy.json` with `{ "trees_hugged": N }` per character follows the same pattern, survives
redeploys (var/ is the persistent mount), and keeps the hug working when IDUNA is down.

Load it in `applyFetchedCharacter` (`main.go:9053-9085`), next to `mudVitalsStore.restore` and
`restoreHomePointFromCharacter`, and in `getOrCreateHeadlessPlayer` (`main.go:8686+`) for the Town
path. Guests (no `character_id`) get the verb but no persistence and no badge.

### 2.3 Total hugs, not unique trees

`trees_hugged` increments on every successful hug. The same oak hugged twice counts twice. The cosy
rules' `hugs_today`/diminish is a *flavour* curve, not a gate on the stat; GFD does not need the
per-tree day count for v1. If the founder wants "unique trees hugged", the client must send a tree
identity; that is a later phase.

State this in the badge description ("Hug trees, not the same tree once") only if the rule actually
becomes unique. Until then, "trees hugged" is honest.

### 2.4 No cosy verb in combat

Refuse while `p.combat.TargetMobID != ""`, and while KO (`p.homePoint.IsKO`). The rules say nothing
about combat; this is a GFD safety rail, not a cosy rule. It also prevents a hug from being used as
a free animation cancel.

### 2.5 Do not add comfort to GFD

The SHANKPIT/NOOBTOPIA host has a `comfort` stat and mood targets because NPCs have moods. GFD
players do not. Port only the functions the hug needs: `hug_cooldown_ms`, `hug_allowed`,
`trunk_huggable_milli`, `hug_diminish` (for the flavour text), `line_count`, `line_index`. Do not
invent a comfort bar.

---

## 3. Implementation

### 3.1 Get the rules into Go

Two options, in order of preference.

**Option A — compile the `.prn` with BURROW (recommended).**

There is already a committed generated-Go package:
`GoblinFoxDragon/apps2/mud/internal/burrowgen/` holds `wm_rules_gen.go`, `wm_mobsync_gen.go`,
`wm_terrain_gen.go`, and `nm_bonus_mod_gen.go`, each with a drift test that regenerates and
compares when a sibling PARENA and a `burrow` binary are on hand (e.g.
`wm_rules_drift_test.go:10-33`).

```bash
cd GoblinFoxDragon
burrow build ../PARENA/stdlib/shankpit/cozy_rules.prn \
  -o apps2/mud/internal/burrowgen/cozy_rules_gen.go
```

Add `cozy_rules_drift_test.go` in the same package, modelled on `wm_rules_drift_test.go`, so the
server can never quietly run rules the client no longer has.

The Go target emits the file's exported functions (`CozyHugCooldownMs`, `CozyHugAllowed`,
`CozyTrunkHuggableMilli`, `CozyHugDiminish`, `CozyLineCount`, `CozyLineIndex`). Verify the build
first; `cozy_rules.prn` uses `let`, integer division and `c-mod`, the same subset `wm_rules.prn`
already uses. If the target rejects it, fall back to B.

**Option B — hand-port to `apps2/mud/cozy.go`.**

Five small pure functions in Go, with a test that parses
`PARENA/stdlib/shankpit/cozy_parity.txt` and asserts every row (questions 4-7, 10-14). The fixture
is the contract; a hand port that passes it is acceptable, but it must fail loudly if the `.prn`
changes (a drift test that reads the `.prn` constants or regenerates is still worth having).

Do **not** copy the C `cozy.h` and call it from Go through cgo. This is a Go MUD; keep the rules
pure Go.

### 3.2 Server state and persistence

Add to `apps2/mud/cozy.go` (new file) or a small `cozy` package:

```go
type cozySave struct {
    TreesHugged int `json:"trees_hugged"`
}

type cozyStore struct {
    path string
    mu   sync.Mutex
    data map[string]cozySave // keyed by IDUNA character_id
}

var mudCozyStore = newCozyStore("var/mud-cozy.json")
```

Follow `questStore` exactly: load the JSON at construction, deep-copy on read, lock, marshal the
whole map, write `path+".tmp"`, rename. Best-effort: a write failure must never block the hug.

Add to `player` (`main.go:827+`):

```go
cozyTrees   int       // total successful hugs, persisted in var/mud-cozy.json
lastHug     time.Time
cozyStarted bool      // false until the first hug; keeps the first cooldown honest
```

Restore in `applyFetchedCharacter`:

```go
mudCozyStore.restore(p, ch.CharacterID)
```

and in the headless constructor's restore block (`main.go:8762+`). On a save failure, log it; do not
tell the player the hug failed.

### 3.3 The `hug` command

Add a case to the main dispatch (`main.go:2757`, near `case "ja"` at `:2996`):

```go
case "hug":
    cmdHug(p, args)
```

Handler sketch:

```go
func cmdHug(p *player, args []string) {
    if p.homePoint.IsKO {
        p.send("You are in no state to hug anything. Type 'home' first.")
        return
    }
    if p.zoneID == townZoneID { // 4, New Handington
        p.send("There are no wild trees in town. Hug one out in the zones.")
        return
    }
    if p.combat.TargetMobID != "" {
        p.send("Not while you are fighting.")
        return
    }
    kind := 0
    if len(args) > 0 {
        kind = treeKindFromWord(strings.ToLower(args[0])) // pine 1, oak 2, birch 3
    }
    if kind == 0 {
        p.send("Hug which tree? Stand at one and hug pine, oak or birch.")
        return
    }
    left := cozyCooldownLeft(time.Now(), p.lastHug, p.cozyStarted)
    if burrowgen.CozyHugAllowed(1000, left) != 1 { // the client only names a huggable tree
        p.send("The tree is still settling. Give it a moment.")
        return
    }
    p.cozyTrees++
    p.lastHug = time.Now()
    p.cozyStarted = true
    mudCozyStore.save(charIDFor(p), p.cozyTrees)
    if id := charIDFor(p); id != "" {
        queueHugBadges(id, p.cozyTrees) // async, never under gw.mu
    }
    line := burrowgen.CozyLineIndex(burrowgen.CozyLineCount(), p.cozyTrees)
    p.send(cozyHugLine(kind, line))
    p.sendf("You have hugged %d trees.", p.cozyTrees)
    p.prompt()
}
```

`charIDFor(p)` is `gw.charIDBySlot[p.slot]`; for a headless session derive it from
`headless:<characterID>` (the same helper the badge worker needs). Empty for guests: the hug still
works, it just does not persist or award.

Notes:

- **Cooldown.** Use the rules' 8000 ms. `cozyCooldownLeft` is the same arithmetic as
  `cozy.h:73-78`; the `started` flag matters so the first hug is not refused for 8 s measured from
  time zero. The client also enforces it for a snappy local refusal, but the server's is the one
  that counts.
- **Trunk.** The server uses `1000` because the client only sends a tree it has already found and
  checked. If a text-MUD player types `hug birch`, accept it; the same trust as `attune`. If a
  future client sends `hug birch 320`, pass that integer to `CozyHugAllowed` instead and get the
  sapling refusal server-side.
- **Kind parsing.** Accept `pine`, `oak`, `birch`; also accept `tree` with no kind only if a nearby
  tree is known (it is not, server-side), so refuse with the "which tree" line.
- **Flavour.** Six lines, host-owned words. Keep them short and non-mechanical: a rustle, a bee,
  the bark warming, a wish, an apology, silence. The rule picks the index; do not randomise
  separately or the client and server disagree on replays.

### 3.4 The Hamr World client

The client already has everything needed to find the tree. Add a hug-specific finder so a sapling
is refused before the command goes out.

In `sv_trees.prn`, next to `sp-tree-near` (`:188`):

```lisp
;; the kind of the nearest tree that is thick enough to hug (cozy_rules.prn trunk threshold),
;; 0 = none. Uses the same reach as attune.
(defn sp-tree-hug-near [] : I32 ...
  ;; for each standing tree in reach:
  ;;   trunk_milli = tree-part(kind, 0, 3) * scale / 900 * 1000, clamped 0..1000
  ;;   if (cozy-hug-allowed trunk_milli 0) then candidate
  )
```

Implementation detail: `tree-part` returns milli-units (600/900/400); `tsc` is the tree's scale
(0.8..1.25). Compute the scaled width in milli-units, divide by 900 (the thickest trunk), multiply
by 1000, clamp. That is the same permille the rules expect. A minimum-scale birch lands at ~355
and is correctly refused; a full-scale birch is ~444 and passes.

If adding a new export is awkward, reuse `sp_tree_near` and let the server decide with `1000`; the
only loss is that a thin birch can be hugged. The client-side check is worth the small addition.

In `nk_host_survival.prn`, next to `surv-attune-cmd` (`:1101-1110`):

```lisp
(defn surv-hug-cmd [(text : String)] : String
  (if (and surv-run (and (not (js/null? surv-x))
                         (js/call (new RegExp "^\\s*/?hug(?:\\s+tree)?\\s*$" "i") "test" text)))
      (let [k (js/call surv-x "sp_tree_hug_near")]
        (if (> k 0) (str "hug " (surv-tree-name k)) text))
      text))
```

Then chain it in `nk_host_gfd.prn:230-234`:

```lisp
(let [text (surv-hug-cmd (surv-attune-cmd raw))] ...)
```

This keeps `/hug <player>` (a future social verb) untouched: the rewrite only fires for a bare
`/hug` or `/hug tree`. If there is no huggable tree, the bare `hug` goes out and the server answers
with the "stand at one" line, exactly like `attune`.

No new keybind is required for v1: `/hug` typed in chat, a macro, or a bar slot all go through
`gfd-command!`. A dedicated key (and a prompt when a huggable tree is in reach) is a polish pass.
The wasm does not need to know the result; the server's line arrives in the chat pane.

### 3.5 The stat

Two places, both server-side, no protocol change:

1. `cmdStatus` (`main.go:4197-4259`): add one line next to Mining/Fishing skill:

   ```go
   p.sendf("  Trees hugged:  %d", p.cozyTrees)
   ```

2. A `cozy` command (optional but nice): "You have hugged N trees. The forest remembers." It is
   also the natural place to show the dandelion count later.

Do not add a field to `SVSTATS` in v1. The character sheet is a packed, client-parsed line
(`svkit.go:378-421`, `nk_host_svui.prn:303-347`, `sv_ui.prn:562-626`); adding a field means
touching the server line, the host parser, the wasm sheet layout and their tests. A `status` line
gives the same information for free. If the founder wants it on the GEAR sheet, that is a separate,
clean protocol change (append `trees_hugged` as the last integer and update both parsers).

### 3.6 The badges

Use the system in `BADGE_HUNTING_ECOSYSTEM_REPORT.md`. Add to `badge_catalog`:

```sql
INSERT OR IGNORE INTO badge_catalog (badge_id, game, name, description, icon, threshold, sort_order) VALUES
  ('gfd-tree-hug-1',   'gfd', 'Tree Hugger',   'Hug a tree. The forest notices.',        '🌳', 1,   40),
  ('gfd-tree-hug-10',  'gfd', 'Forest Friend', 'Hug ten trees.',                          '🌲', 10,  50),
  ('gfd-tree-hug-100', 'gfd', 'Old Growth',    'Hug one hundred trees.',                  '🌳', 100, 60);
```

Award path: because the GFD counter is already the durable stat, award at the thresholds rather
than sending a progress event on every hug:

```go
func queueHugBadges(characterID string, count int) {
    switch count {
    case 1:   queueBadgeAward(characterID, "gfd-tree-hug-1")
    case 10:  queueBadgeAward(characterID, "gfd-tree-hug-10")
    case 100: queueBadgeAward(characterID, "gfd-tree-hug-100")
    }
}
```

`queueBadgeAward` is the same buffered worker the NM badge uses; it must not call HTTP under
`gw.mu`, and it must not write `p.w` from a second goroutine (`p.send` has no mutex,
`main.go:1017-1020`). Send the "BADGE EARNED" line through the pending-notice flush.

**Self-healing:** on `applyFetchedCharacter`, after restoring `cozyTrees`, call
`queueHugBadges(charID, cozyTrees)`. The award endpoint is idempotent, so a missed award during an
IDUNA outage is repaired on the next login. This is the reason the local counter is worth keeping.

**Alternative:** if the founder wants WOTAN to show the raw "N trees hugged" alongside the badges,
use the badge progress endpoint on every hug instead of threshold awards. That makes
`player_badges.progress` the stat, but then the MUD's `status` line needs the value loaded from
IDUNA on connect (a new `GET /api/v1/characters/:id/badges`). The local counter is simpler and keeps
the hug working offline; recommend it for v1.

### 3.7 Kicking a dandelion (phase 2)

The rules are ready; the world is not. There are no dandelion objects in Hamr World:
`rg -i 'dandelion|flower'` over `PARENA/stdlib/shankpit_survival` finds nothing. GFD's server
generates dandelion *blocks* for the map (`server/worldapi/scenes.go:252-259`), but the Hamr client
does not draw or find them.

To finish the pair:

1. Add a `sv_flowers.prn` (or extend `sv_trees.prn`) that places deterministic dandelion heads on
   the same grid rules, stores active/x/z/seed, and draws them as a tiny yellow box + stem.
2. Add `sp_dandelion_near`, the same near/scan shape as `sp_tree_near`.
3. Add a host rewrite for `/kick` that names the nearest dandelion.
4. Add a server `kick dandelion` command: daylight gate (the client knows `g-svsky-sun`; the server
   can accept a `sun` argument or use its own weather/clock), 900 ms cooldown, count, badge.
5. Add `dandelions_kicked` to `var/mud-cozy.json`, the `status` line, and the badge catalog.

Do not try to reuse the tree finder for flowers; the shapes and the daylight rule are different.
The cosy rule functions are shared, the world objects are not.

---

## 4. Tests

- **Rule parity (Go).** A `cozy_rules_test.go` that parses `PARENA/stdlib/shankpit/cozy_parity.txt`
  and asserts questions 4-7 and 10-14 (hug cooldown, comfort, allowed/refused trunk values,
  diminish, line count/index). If generated by BURROW, also add the drift test.
- **Handler behaviour.** A table test with a fake `player`:
  - town → refused, count unchanged;
  - KO → refused;
  - combat → refused;
  - bare `hug` → "which tree" and no count;
  - `hug pine` → count 1, cooldown set, save called;
  - second `hug` inside 8 s → refused;
  - second `hug` after 8 s → count 2;
  - guest (no character id) → count in memory, no save, no award.
- **Persistence.** `mudCozyStore` save/load round-trip, atomic rename, corrupt-file fallback to 0
  (the same expectations as `questStore`).
- **Award self-heal.** Load a character with `cozyTrees=10` and a fake award queue; assert
  `gfd-tree-hug-10` is queued once on connect and the duplicate is idempotent.
- **Client rewrite.** If the host has a JS/TS test harness, assert `/hug` → `hug oak` at a tree,
  `/hug` unchanged with no tree, `/hug bob` unchanged, and `ja attune` still works.

---

## 5. Deployment order

1. **PARENA:** `sp_tree_hug_near` in `sv_trees.prn`, `surv-hug-cmd` in the host, the
   `gfd-command!` chain. Rebuild `survival.wasm`; the WOTAN deploy packs it from PARENA main (but
   only runs on a WOTAN push/dispatch — see `WOTAN_AUTO_DEPLOY_REPORT.md`). The host JS
   (`nk-host.js`) is generated too; rebuild the netkit web bundle.
2. **GFD:** `cozy_rules_gen.go` + drift test, `cozy.go`, the `hug` case, `status`/`cozy`, the
   `var/mud-cozy.json` store, the restore calls, the award queue. `go test ./apps2/mud/...` then
   the existing `ops/deploy` (it restarts `gfd-server-go` + `gfd-mud` and health-checks).
3. **IDUNA:** the three catalog rows and the `badges.write` permission (from the badge report).
   Deploy before GFD or the award calls 404; the MUD treats them as best-effort.
4. **WOTAN:** the `/badges/` page already shows the new rows. No page change is needed for the
   three tree badges beyond the catalog.
5. **Smoke test:** stand at an oak in a field zone, `/hug`, see the flavour line and the count;
   `/status` shows "Trees hugged: 1"; the badge appears on `/badges/`; restart the MUD and confirm
   the counter survives; hug a minimum-scale birch and confirm the client refuses it.

Order matters for the client: an old `survival.wasm` without `sp_tree_hug_near` will throw when the
host calls it. Either ship the wasm and host together (the normal WOTAN pack does), or make the
host call `sp_tree_near` as a fallback if the export is missing. The host and wasm are built from
the same PARENA commit in the WOTAN workflow, so a single deploy is normally enough; a locally
cached old wasm is the skew risk.

---

## 6. Edge cases and honest limits

- **The server cannot see the tree.** A modified client can hug in an empty field. The verb has no
  combat or economy effect; this is the `attune` trust model. Document it in the code comment, do
  not claim verification.
- **The count is per character, the badge is per account.** The GFD JSON is keyed by
  `character_id`; IDUNA's `player_badges` is keyed by the account's `owner_id`. A player with two
  characters has two counters but one badge row; the badge is awarded when either hits a threshold.
  If account-wide counts are wanted, key the JSON by `player_id` instead. Pick one and write it
  down; do not mix.
- **Badge awards are best-effort.** If IDUNA is down, the hug still counts locally and the award is
  retried on the next login by the self-heal. That is why the local counter is the source of truth.
- **The 8 s cooldown is wall-clock, not tick-based.** A server pause longer than 8 s lets the next
  hug through immediately; that is fine for a cosy verb.
- **Felled trees.** `sv-tree-near` checks `talive`; a chopped stump is not huggable until it grows
  back. The server cannot tell, but the client will not name a stump, so the normal path is
  correct. A text client can hug a stump; cosmetic.
- **Combat/KO gates are GFD policy**, not in `cozy_rules.prn`. Keep them in the handler, not in the
  shared rules, so the other worlds do not inherit GFD's combat model.
- **Diminish is flavour only.** `cozy_hug_diminish` makes the fifth hug of the day quieter in the
  text; it does not reduce the stat. If a daily cap is wanted, that is a new rule, not a reuse.
- **Dandelions do not exist yet.** Do not ship a `/kick` that always says "nothing here". Build the
  world object first.

---

## 7. Verified vs inferred

**Verified by reading the checked-out source:**

- `cozy_rules.prn` owns the hug cooldown (8000 ms), comfort (120), trunk threshold (400), diminish
  curve, and line index, and exports them (`:69-118`); the C host implements the timestamps and
  `started` flag (`cozy.h:44-114`); the parity fixture covers the hug rows (`cozy_parity.txt`).
- No game host calls `cozy_try_hug`; only the header and its test (`rg` over SHANKPIT).
- GFD's Attune is the client-detects-tree / host-names-it / server-validates pattern
  (`druid.go:19-28`, `:288-315`; `sv_trees.prn:177-188`; `nk_host_survival.prn:1101-1110`;
  `nk_host_gfd.prn:230-234`).
- Trees exist in the client for every zone build (`sv_trees.prn:48-86`, `sv_zone.prn:70`); the
  server refuses attune/hug in town (`druid.go:299-301`), which is the actual gate.
- Trunk widths and scale range are in `tree_rules.prn:22-49`, `:78-79`; a minimum-scale birch is
  below the 400-permille hug threshold.
- The MUD persists per-character data to `var/` JSON with an atomic write
  (`quest_persist.go:13-80`) and restores character data in `applyFetchedCharacter`
  (`main.go:9053-9085`); the command switch is at `main.go:2757`; `cmdStatus` is at `:4197-4259`.
- GFD already vendors PARENA rules as generated Go with drift tests
  (`apps2/mud/internal/burrowgen/wm_rules_drift_test.go`, `nm_bonus_mod_gen.go`).
- `SVSTATS` is a packed line with a host parser and a wasm sheet
  (`svkit.go:378-421`, `nk_host_svui.prn:303-347`, `sv_ui.prn:562-626`), which is why the stat
  starts in `status`, not on the sheet.

**Inferred, not executed:**

- that `burrow` can compile `cozy_rules.prn` for the Go target. The subset looks compatible with
  the already-generated `wm_rules`/`wm_mobsync`, but there is no `burrow` binary in this
  environment to prove it. If it fails, the hand port + parity test is the fallback.
- the exact client-side trunk formula (`tree-part(kind,0,3) * scale / 900 * 1000`) and the
  resulting birch values; the arithmetic is from the rule files, but it was not run in the wasm.
- the visual/flavour fit of the six lines in the chat pane; no browser was available.
- the badge self-heal on connect does not exist yet; it is a design recommendation built on the
  idempotent `award` endpoint from the badge report.

**Not verified:** any live hug, any live badge award, and any GFD/IDUNA deployment. No
browser/Chrome, no IDUNA token, and no running services in this environment. This is a
source-level implementation plan.
