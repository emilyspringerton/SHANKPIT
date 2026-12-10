# A crafting interface for Hamr World: server-priced recipes, a fixed `SVCRAFT` table, and two tooltips

**Date:** 2026-12-09
**Scope:** implementation/diagnosis report and engineering specification. Written 2026-12-09; **built 2026-12-10** — §0 records what shipped and the three places where the source contradicted this plan.
**Repos read:** `PARENA` (Hamr World / `stdlib/shankpit_survival/`), `GoblinFoxDragon` (`apps2/mud/`, `server/craft/`), `SHANKPIT` (reports only).
**Question:** the founder wants a super-basic crafting window: a scrollable list of the items the hero can make from the crystals and materials actually in the bag, the number of attempts affordable, Enter to craft, and (v2) two stacked tooltips to the right — reagents above, the output item and its stats below. Google supplied a server-authoritative plan built around a fixed-stride `SVCRAFT` table in `parena_mem`. Which parts of that plan fit this codebase, what is wrong with its table, and what exactly has to be built?

**Short answer:** the split is right and the destination is right, but three concrete details in the Google plan do not survive contact with the source.

1. **`recipe_id` is not an `I32`.** Every recipe ID in this game is a string (`copper-ingot`, `smelt-iron-ingot`, `shell-steel-cutlass`), and `craft <recipe-id>` is parsed as a string (`apps2/mud/main.go:3159-3171`). A numeric ID in the table cannot be sent back to the MUD.
2. **There are 260 JSON recipes, not 141**, plus five legacy code recipes whose crystal and ingredients live in a Go map. The `141` is a stale comment at `apps2/mud/craft_mud.go:7`. The recipe schema also has no `guild_id` and no stats; the guild is a string (`craft`), and stats live in `data/items.json` / `server/itemdef`.
3. **A 128-byte entry cannot hold the real row.** Once the ID is a string, the required fields are: recipe ID (31 max), display name (31 max), reagent text (up to 68 bytes before packing), and a compact stats line. The smallest honest fixed stride is **192 bytes**. At `sv-base + 114688`, 64 entries × 192 bytes + a 64-byte header ends at `sv-base + 127040`, which is still below the UI table at `+135168`.

The recommended build is therefore:

- the Go MUD computes, per player, every recipe with a positive affordable-attempt count, plus that count, and nothing else computes recipe math;
- the MUD sends a chunked text `SVCRAFT <zone> <total> <i>/<n> <entries>` snapshot, matching the existing `SVACTORS` transport;
- the page host parses it and writes a **64-entry, 192-byte fixed-stride** table at `sv-base + 114688`, bumping the sequence number last;
- `sv_craft.prn` in the wasm reads only that table, draws the list, clamps selection when rows disappear, and sends an **index + snapshot sequence** through the existing UI request ring;
- the host maps that index through the matching snapshot’s ID array to `craft <recipe-id>`;
- v2 draws both tooltips in the wasm from strings that were already packed in v1, so v2 needs no server or wire change.

The rest of this report gives the evidence, the exact layouts, the code sketches, the edge cases, and a phased order.

---

## 0. Implementation status (2026-12-10)

**Phases 0, 1 and 2 are built. Phase 3 is not started.** The split survived; three details in this report did not.

| Half | File | What is in it |
| --- | --- | --- |
| server | `GoblinFoxDragon/apps2/mud/svcraft.go` | `craftCost`, `maxCraftable`, `craftRows` (guild, crystal element, result kind, flags, reagent text, stat text), the `SVCRAFT` chunk encoder, and the `svcraft open / off / refresh` command in `main.go`'s command switch. `cmdCraft` sets `p.svCraftForce` at the end of its loop so a craft refreshes the window |
| server wiring | `apps2/mud/main.go`, `svmobs.go` | player state `svCraftOpen / Force / Last / Sig`; `case "svcraft"` after `case "svitem"`; `svSendCraft` inside `svBroadcastMobs`; the state is cleared when the hero arrives in a zone, and the page host clears the table on `SVZONE` |
| wasm | `PARENA/stdlib/shankpit_survival/sv_craft.prn` | table readers, the list, the two tooltips, `K` (key 75) to open and close, arrows, Enter / Right / pad A to craft, Esc / Backspace to close, selection kept by recipe ID, `sp_svcr_*` exports |
| wasm entry point | `PARENA/stdlib/shankpit_survival/sv_ui.prn` | the FFXI menu's last row, **Craft** (after SYSTEM), closes the menu and opens the same window, so the hero who only knows the menu finds it. It is not a page: `svu-choose!` takes it before the page mapping (§0.1) |
| host | `PARENA/stdlib/netkit/host/nk_host_svui.prn` | chunk assembler and the 192-byte table writer, `svc-ids` / `svc-ids-prev` and their sequences, `svc-id-for`, request kinds 12 (craft) and 13 (open/off) |
| tests | `apps2/mud/svcraft_test.go`, `PARENA/tests/shankpit_survival_craft_test.mjs` | 13 Go tests (counts, packing, the whole book's name / reagent / stat / line budget); 37 wasm checks (assembly, drawing, clamp, ID-stable selection, the craft request, both tooltips) |

What the build corrected:

1. **State words are G 788–793, not 723 / 725–729.** `723` is `g-svk-col` (`sv_cast.prn:24`); the cast alone runs 720–723 plus 748, the song 730–736, the camera 742–747, the town 724. The free run starts above the sky's last word, `g-svsky-pow` 787, still inside the 1024-word G region: `g-svcr-wait` 788, `-open` 789, `-sel` 790, `-top` 791, `-flash-t` 792, `-rseq` 793 (§1.6 is corrected below).
2. **A tooltip line is 28 characters, not 32.** 220 px of box draws 28 glyphs at 7 px, while the 72-byte reagent field can hold more than the box can draw. The server packs every line to `svCraftLineChars = 28`, joins a fourth and later reagent onto the third line as `A x1, B x1`, and when 71 bytes still overflow it drops a whole line and ends the last with ` ...` rather than cutting a name (§4.4, §6.2).
3. **Enter must not also open the menu.** The sketch had Enter craft *and* fall through to `svu-cmd!`; `svu-cmd!` now returns early while the window is up, and `M` closes the window instead of opening the menu behind it. (The same rule, from the other side, is what the menu's own Craft row needed — see §0.1.)

Two layout numbers moved for the same reason: the output box is 52 px tall (48 fit one stat line, not two), and the tooltip column clamps to `96..194`, so its last box ends at 308, four pixels above the action bars at 312.

### 0.1 The menu entry point (2026-12-10, after the first build)

`K` was the only way in, and nothing in the interface said so. The FFXI menu now has a **Craft** row as its last row (the main page is 8 rows, `svu-craft-row` 7). Choosing it — Enter, Right, pad A or a tap — closes the menu (`svcr-open!` already does) and opens the window, which asks the host for a snapshot exactly as `K` does.

Two consequences had to be handled:

1. **The Enter that opens the window is not also Enter-craft.** The window reads its own open flag at the top of its key handler, so it only takes keys on the tick *after* it opened. That required `svcr-cmd!` to run **before** `svu-cmd!` in `sv_camera.prn`'s `mod-cmd!` (was: after), otherwise the menu had already opened the window by the time the craft handler read the flag — and the first recipe would have been crafted on the same press.
2. **The row is last on purpose.** The main page maps row *i* to page *i + 1*; a page row for crafting would have shifted MACROS / GEAR / SYSTEM and every `g-svu-screen` constant with them. A last row that opens its own window is one branch in `svu-choose!`.

`PARENA/tests/shankpit_survival_craft_test.mjs` now drives the menu route too (Up from Status wraps to Craft, Enter opens, no craft request on that press, the next Enter crafts), 45 checks. The test also sets the UI table's stat sequence, without which `svu-live?` is false and the menu is inert — the old 37 checks had been passing with the menu disabled.

**Not verified here:** the panel and both tooltips were laid out from the known HUD rectangles and were never seen on screen (no browser on the build host); the host assembler has no automated test because the host `.prn` files have no harness — it was compile-checked and reviewed only; the native Hamr World host (`hamr_world_host.c`) has no `SVCRAFT` assembler, so the window stays empty there. Phase 3 is untouched: no mouse wheel, no guild filter, no Shift+Enter for a count, still 64 rows.

---

## 1. What actually exists

### 1.1 The recipe book

`data/recipes.json` is loaded once at startup into `server/craft`:

- `apps2/mud/main.go:10154-10159` — `craft.LoadRecipesFile("data/recipes.json")`; a missing file leaves only the built-in recipes.
- `server/craft/recipes.go:10-23` — the on-disk row shape:

  ```go
  type jsonRecipe struct {
      ID          string         `json:"id"`
      Name        string         `json:"name"`
      Craft       string         `json:"craft"`
      Difficulty  float64        `json:"difficulty"`
      Crystal     string         `json:"crystal"`
      Ingredients map[string]int `json:"ingredients"`
      Result      string         `json:"result"`
      HQ1         string         `json:"hq1,omitempty"`
      HQ2         string         `json:"hq2,omitempty"`
      HQ3         string         `json:"hq3,omitempty"`
      Yield       int            `json:"yield,omitempty"`
  }
  ```

- `server/craft/recipes.go:28-75` — load and validation. A row needs an ID, a result, a valid craft type, a crystal, and at least one ingredient (`:49-57`); every ingredient quantity must be at least 1 (`:58-62`).
- `server/craft/craft.go:74-89` — the in-memory `Recipe` carries `ID`, `CraftType`, `Difficulty`, `ItemID` (NQ result), `HQ1ItemID`/`HQ2`/`HQ3`, `Name`, `Crystal`, `Ingredients`, `Yield`.

Counts from the real file:

```text
jq 'length' data/recipes.json                  -> 260
per craft:
  alchemy 34, blacksmith 68, bonecraft 21, clothcraft 34,
  cooking 23, goldsmithing 24, leathercraft 31, woodworking 25
crystals:
  fire 126, wind 56, water 32, thunder 20, earth 13, dark 11, light 2
```

The five **legacy code recipes** are not in the JSON:

- `server/craft/craft.go:201-267` — `iron-ingot`, `herbal-remedy`, `repaired-bike`, `faction-gear`, `atlas-page`.
- `server/craft/craft.go:269-281` — they are inserted into the registry at package init.
- `apps2/mud/main.go:192-201` — their ingredients live in the MUD’s own table:

  ```go
  var recipeIngredients = map[string]map[string]int{
      "iron-ingot":    {"earth-crystal": 2, "worm-sinew": 1},
      "herbal-remedy": {"slime-oil": 1, "water-crystal": 1},
      "repaired-bike": {"mini-bike-key": 1, "fire-crystal": 1},
      "faction-gear":  {"faction-patch": 3, "earth-crystal": 1},
      "atlas-page":    {"city-map": 1, "wind-crystal": 1},
  }
  ```

So the live registry has **265 recipes**: 260 data rows and 5 legacy rows. The legacy rows have an empty `Recipe.Crystal` and empty `Recipe.Ingredients`; their crystal is an ordinary ingredient in `recipeIngredients`. This matters for both `max_count` and the crystal badge.

The recipe ID budget is real: `jq` reports a maximum ID length of **29** (`smelt-...`, `crack-...-hq`), and the longest display name is **29** (`Shell Accountant Letter-Knife`). A 31-byte C string plus NUL is enough for both.

### 1.2 What a craft attempt actually does

- `apps2/mud/craft_mud.go:21-45` — the sky the synthesis happens under: day element plus the zone’s weather, with indoor zones getting no weather.
- `server/craft/synth.go:40-50` — the synthesis result: outcome, HQ tier, produced item, yield, lost ingredients, success/break chances, alignment, notes, skill gain.
- `server/craft/synth.go:53-84` — `Alignment` scores the day and weather against the crystal.
- `server/craft/synth.go:86-96` — `SuccessChanceIn`; `:98-111` — `BreakChanceIn`.
- `server/craft/synth.go:130-186` — one attempt. On success, HQ can replace the produced item (`:144-163`). On failure, each ingredient is lost with 50% probability; on a break, every ingredient is lost (`:165-183`). **The crystal is spent on every attempt regardless of outcome.**
- `apps2/mud/craft_mud.go:313-359` — `synthesizeOnce` removes the crystal before rolling (`:319-322`), then removes ingredients on success/break or the lost subset on failure.

This is why a crafting window cannot promise “you can make N items.” It can only promise “you can afford N attempts.” The list must use that language, or at least explain `xN` as attempts.

### 1.3 The commands and inventory

- `apps2/mud/main.go:3159-3171` — `craft <recipe-id> [count]`; count defaults to 1, and `cmdCraft` clamps it to 12 (`apps2/mud/craft_mud.go:275-280`).
- `apps2/mud/craft_mud.go:268-302` — `cmdCraft` checks KO, looks up the recipe, settles the material ledger, then loops: it calls `canSynthesize` before each attempt and stops when the materials run out.
- `apps2/mud/craft_mud.go:157-175` — `canSynthesize` checks the recipe’s separate crystal (if any) and every ingredient. It **does not compute a maximum** today.
- `apps2/mud/craft_mud.go:58-64` — `recipeIngredientsOf` returns `r.Ingredients` for data recipes, else the MUD’s `recipeIngredients[r.ID]` for legacy recipes.
- `apps2/mud/svkit.go:239-256` — `SVBAG` mirrors up to 96 bag entries with `id,name,qty,usable`; the host writes that into the UI table (`stdlib/netkit/host/nk_host_svui.prn:190-205`). The server’s `p.inventory` is still the authority and can contain more than the UI mirror shows, which is another reason the max must be server-side.
- `apps2/mud/craft_mud.go:91-155` — the existing `recipes` command already has a “ready/craftable” filter that loops `craft.AllRecipes()` and calls `canSynthesize`. That is the closest existing preview, but it is text-only and has no count.

### 1.4 The UI transport that already exists

Hamr World does not let the wasm call the page directly. The wasm writes requests into a fixed ring; the host drains the ring and sends MUD commands:

- `stdlib/shankpit_survival/sv_ui.prn:120-125` — `svu-req!` writes `kind`, `arg`, `key`, `extra` at `svu-tab + 128 + 16 * (head & 7)`, then increments the head at `+108`. The ring has 8 slots.
- `stdlib/netkit/host/nk_host_svui.prn:416-441` — `svu-requests!` drains it. Existing kinds include 1 (kit entry), 3 (use bag item), 4 (macro), 5 (refresh), 7 (bind), 8 (fish), 9 (gear), 10 (system), 11 (ground drop).
- `stdlib/netkit/host/nk_host_gfd.prn:218-234` — `gfd-send-text!` sends a raw command line, `gfd-command!` optionally strips a leading `/` and echoes it to the chat.

There is no string channel in that ring. A crafting request must therefore carry a **row index and a snapshot sequence**, not a recipe ID; the host owns the decoded ID array. This is the single most important client-side correction to Google’s “dispatch `craft <recipe-id>`” sentence.

The wasm also cannot allocate. `sv_craft.prn` must read raw `load8`/`load32` values and draw with the existing primitives, exactly like `sv_actors.prn`.

### 1.5 Fixed-stride precedent: `SVACTORS`

`SVACTORS` is the model Google half-remembered:

- `stdlib/shankpit_survival/sv_actors.prn:15-26` — table at `sv-base + 98304`, header 64 bytes, entries `+64 + 96*i` for up to 128 actors.
- `stdlib/netkit/host/nk_host_survival.prn:824-923` — the host reassembles `SVACTORS <zone> <i>/<n> <entries>` chunks in order, checks zone and total, percent-unescapes strings, writes entries with `setInt32`/`setFloat32`/`setUint8`, then **bumps the sequence number last** (`:893-896`).
- `server/actor/chunks.go:24-53` — 900 bytes of entry text per line, chunks split only between entries.
- `stdlib/netkit/host/nk_host_svui.prn:47-51` — `svu-cstr!` writes a C string into the wasm at an absolute address, capping at `cap-1` and NUL-terminating.
- `stdlib/shankpit_survival/sv_mod.prn:24` — `sv-base = 524288`.

The actual `SVACTORS` region ends at `98304 + 64 + 128*96 = 110656`. Google’s “right past the 12 KB `SVACTORS` block” is therefore directionally right, but `114688` is **4032 bytes past the end**, not immediately past it. That gap is free today and is the right place for `SVCRAFT`.

The next known table in that region is at `135168` (`stdlib/netkit/host/nk_host_survival.prn:1085` reads the run counter at `+135168 + 614*4`). A 12,352-byte `SVCRAFT` block starting at `114688` ends at `127040`, leaving 8,128 bytes before that table. It fits.

### 1.6 Free state words

The obvious `700..719` block is already the menu’s:

- `stdlib/shankpit_survival/sv_ui.prn:53` — “State words: G 700..719.”
- `stdlib/shankpit_survival/sv_ui.prn:74-91` — `g-svu-open` 700 through `g-svu-rseq` 717.
- `stdlib/shankpit_survival/sv_cast.prn:21-25` — `g-svk-t` 720 through `g-svk-fx` 748.
- `stdlib/shankpit_survival/sv_town.prn:49` — `g-svtn-here` 724.

`723` is **not** free: it is `g-svk-col` (`sv_cast.prn:24`), and 720–723 plus 748 are the cast's, 730–736 the song's, 742–747 the camera's, 724 the town's. The free run starts above the sky's last word, `g-svsky-pow` 787 (`sv_sky.prn:68`), still inside the 1024-word G region. Crafting uses 788–793 (as built, §0):

```text
g-svcr-wait     788   ticks since the window opened with no snapshot
g-svcr-open     789   1 = the crafting window is up
g-svcr-sel      790   selected absolute row
g-svcr-top      791   first visible row
g-svcr-flash-t  792   ticks of the "CRAFTING..." line
g-svcr-rseq     793   table sequence already applied
```

This deliberately uses a `svcr-` prefix. `svc-` is already the camera (`sv_camera.prn` `svc-cmd!`, `svc-tp?`, etc.); naming the craft module `svc-*` would collide.

### 1.7 Item stats are not in the recipe file

`data/recipes.json` has no stats. The output item’s definition does:

- `server/itemdef/itemdef.go:133-166` — `ItemDef` has `ID`, `Name`, `Description`, `Category`, `EquipSlots`, `Jobs`, `Level`, `Stats map[string]int`, `StackSize`, `FlagsRaw`, `ModelID`, `Delay`, `WeaponType`.
- `apps2/mud/main.go:10149-10152` — `data/items.json` is loaded into `itemdefReg`.
- `apps2/mud/svitem.go:28-92` — the existing `svItemText` already builds a long human-readable line: category, level, slots, jobs, sorted stats, delay, rare/exclusive, description. It caps at 400 bytes.
- `apps2/mud/main.go:269-281` — `itemName` resolves a slug through `itemDisplayName`, then `itemdefReg.ByName(id)`, then fish names, then the raw ID.
- `server/itemdef/itemdef.go:301-310` — `ByName` lowercases and replaces spaces with hyphens, so `copper-shortsword` resolves to `Copper Shortsword`.

The v2 output tooltip can therefore be generated from `itemdefReg.ByName(r.ItemID)` on the server. There is no need for the client to understand item stats, and no reason to duplicate `data/items.json`.

### 1.8 The existing item tooltip is host-DOM, not wasm

`stdlib/netkit/host/nk_host_svui.prn:444-479` draws the current item tooltip by positioning an HTML element (`sv-tip`) over the canvas, using `sp_menu_x` / `sp_menu_row_y` (`stdlib/shankpit_survival/sv_ui.prn:369-370`) and text fetched once with `svitem <id>`.

That precedent is useful but **not the right implementation for crafting**:

- the host does not know the craft window’s scroll position or selected row;
- the data is already packed into `SVCRAFT`, so a second `svitem` round trip per row would be slower and would reintroduce a server dependency;
- two stacked boxes have to align to a row that the wasm owns.

So v2 should draw both tooltips **inside the wasm** with `panel` / `fill-rect-a` / `draw-text-at`, while the host remains a data mover. This is also what the founder asked for on the menu: the interface is in the game, not in HTML (`stdlib/netkit/host/nk_host_svui.prn:4-6`).

---

## 2. Architecture: server owns the math, client owns the pixels

### 2.1 Responsibility split

| Layer | Owns | Must not do |
|---|---|---|
| `apps2/mud` (Go) | `data/recipes.json`; legacy ingredient map; `p.inventory`; `canSynthesize`; `max_count`; crystal element; output stats; the `SVCRAFT` snapshot | draw, scroll, or know the window layout |
| page host (`nk_host_svui.prn`, `nk_host_survival.prn`) | chunk reassembly; percent-unescape; writing the fixed table; bumping `seq`; mapping a craft request row index to the matching snapshot’s recipe ID; sending `svcraft open/off` and `craft <id>` | compute recipe costs or counts |
| `sv_craft.prn` (wasm) | table reads; scroll/cursor/clamping; list drawing; the two tooltips; writing request-ring entries | parse JSON; know item stats; know recipe ingredients beyond the packed strings |

### 2.2 Why the max count must be server-side

1. **The inventory authority is server-side.** `p.inventory` (`apps2/mud/main.go:830` area, used by `canSynthesize` at `craft_mud.go:160-172`) is the real map. `SVBAG` mirrors at most 96 entries (`svkit.go:239-256`), and it is a display mirror, not the rule.
2. **The legacy recipes are a server map.** `recipeIngredients` at `main.go:192-201` is not in `data/recipes.json`; a client that only read the JSON would silently miss five recipes.
3. **The cost is not just ingredients.** Every recipe has a crystal cost, and for legacy recipes the crystal is *inside* the ingredient map. Getting the double-count right is a server concern.
4. **The outcome is random and consumes materials.** `max_count` is an affordability count, not a guaranteed output. Only the server has the RNG, weather, day element, and skill that decide whether an attempt succeeds, fails, or breaks.
5. **The client has no allocator and no JSON parser.** Duplicating the recipe table in PARENA would be a second source of truth that drifts on every content change. The whole point of the `SVACTORS` pattern is that the client reads a table the server already resolved.

### 2.3 Why the client can still be dumb and responsive

The client does not need to recompute anything when the player gathers or crafts. While the window is open, the server re-evaluates the inventory once per tick and sends a new snapshot only when the set of `(recipe_id, max_count)` pairs changes. The client sees a sequence bump and updates the list. There is no client-side inventory arithmetic and no polling of `SVBAG`.

### 2.4 Data flow

```text
player presses K
  sv_craft.prn: g-svcr-open = 1
  sv_craft.prn -> request ring kind 13, arg 1
  host: svu-requests! -> gfd-send-text! "svcraft open"
  MUD: cmdSVCraft -> p.svCraftOpen = true, force snapshot

MUD tick (while open)
  svBroadcastMobs -> svSendCraft
    craftRows(p): all recipes -> maxCraftable -> rows with n > 0 -> cap 64
    if (id,max) signature changed or forced:
      encode "SVCRAFT <zone> <total> <i>/<n> <entries>"
      send chunks

host
  svc-on-svcraft!: reassemble by zone/total/chunk index
  svc-apply!: percent-unescape, write 64 x 192 bytes, keep svc-ids,
              bump header seq LAST

wasm (every frame while open)
  svcr-sync!: seq changed -> clamp selection by recipe ID
  svcr-hud!: draw list; v2 draws reagents + output tooltips
  Enter -> request ring kind 12, arg = row, extra = seq
  host: look up svc-ids[row] for that seq -> gfd-command! "craft <id>"
```

---

## 3. `SVCRAFT`: the fixed-stride table

### 3.1 Address and budget

```text
sv-base                          = 524288
SVACTORS                         = sv-base + 98304
SVACTORS header                  = 64
SVACTORS entries                 = 128 * 96 = 12288
SVACTORS end                     = 110656

SVCRAFT                          = sv-base + 114688
SVCRAFT header                   = 64
SVCRAFT entries                  = 64 * 192 = 12288
SVCRAFT end                      = 127040
selection scratch (32 bytes)     = 127040 .. 127072
next known table                 = 135168
```

The 4 KB gap between `SVACTORS` and `SVCRAFT` is unused today. The 8 KB between `SVCRAFT` and `135168` leaves room for a later 96-row table (96 × 192 = 18,432; end `133184`, still under `135168`) without moving the base address.

### 3.2 Header (16 bytes used, 64-byte block reserved)

| Offset | Type | Meaning |
|---|---|---|
| `+0` | `I32` | `seq`, bumped **last** by the host after a whole snapshot lands |
| `+4` | `I32` | `count`, 0..64, number of rows in the table |
| `+8` | `I32` | `zone`, the GFD zone the snapshot was built for |
| `+12` | `I32` | `total`, number of craftable recipes before the 64-row cap |
| `+16..+63` | — | reserved, zero |

`zone` is how the client can reject a snapshot that landed after a zone change. `total` is how the UI can honestly say “SHOWING 64 OF 83” instead of silently hiding rows.

### 3.3 Google’s 128-byte plan, and why it cannot be built as written

Google’s layout is:

```text
+0   recipe_id (I32)
+4   max_count (I32)
+8   guild_id (U8)
+9   crystal_elem (U8)
+12  name (C string, 31 max)
+44  reagents (C string, 47 max)
+92  result_stats (C string, 35 max)
```

The first field is the fatal one. The MUD’s command is:

```go
case "craft":
    ...
    cmdCraft(p, strings.ToLower(args[0]), count)
```

`args[0]` is a string; `craft.LookupRecipe` takes a string (`server/craft/craft.go:285-294`). There is no integer recipe ID anywhere. A table that stores an `I32` would force either a new numeric alias registry or a client-side lookup — both are new sources of truth.

If the ID becomes a 32-byte string, the budget is gone:

```text
id[32] + max[4] + meta[4] + name[32] + reagents[?] + stats[?] = 128
=> reagents + stats = 56 bytes total
```

The real maximum reagent string (IDs, before display names) is **68 bytes**:

```text
iron-ingot x2, protocol-stone x2, dark-crystal x1
```

and 35 of the 260 recipes exceed 47 bytes of reagent text even before the crystal line is added. A 47-byte reagent field would routinely truncate the very thing v2 exists to show.

There is a second mismatch: Google says `guild_id`, but the JSON says `craft` and the registry says `CraftType` (`server/craft/craft.go:28-42`). There is no `guild_id` field; the server must map the string to an index.

And a third: Google’s `result_stats` does not exist in the recipe JSON. It has to be derived from `itemdefReg.ByName(result)`.

**Verdict:** keep Google’s idea (fixed stride, header, seq-last, packed tooltip strings) but not its 128-byte size or its `I32` recipe ID.

### 3.4 The 192-byte entry

| Offset | Type | Field | Notes |
|---|---|---|---|
| `+0` | `char[32]` | `recipe_id` | ASCII, NUL-terminated; max observed 29 |
| `+32` | `I32` | `max_count` | affordable attempts right now; 0 rows are not sent |
| `+36` | `U8` | `guild_id` | index into `craft.AllCrafts`; 255 = unknown |
| `+37` | `U8` | `crystal_elem` | 0..7 element, 255 = none |
| `+38` | `U8` | `result_kind` | 0 material, 1 consumable, 2 weapon, 3 armor, 4 accessory, 5 key, 6 other |
| `+39` | `U8` | `flags` | bit 0 HQ1 exists, bit 1 HQ2, bit 2 HQ3, bit 3 rare, bit 4 exclusive |
| `+40` | `char[32]` | `name` | display name; max observed 29 |
| `+72` | `char[72]` | `reagents` | crystal + ingredients, one per line, `Name xN`; `\n` separated |
| `+144` | `char[48]` | `result_stats` | compact stats, up to two `\n`-separated lines; empty = none |

Total: `32 + 4 + 4 + 32 + 72 + 48 = 192`.

Why these sizes:

- **ID 32:** 29 chars + NUL, rounded to 32. The command must send this exact string.
- **Name 32:** 29 chars + NUL; Google’s 31 max fits.
- **Reagents 72:** the longest raw ingredient list is 68 bytes with IDs and counts. Display names are usually shorter; 72 leaves room for the ` xN` suffix and line breaks.
- **Stats 48:** enough for compact lines like `ATK+15 STR+1 DLY220` and a second line such as `Lv3 WPN`; 35 was not enough once category/level/HQ flags are included.
- **Meta 4:** guild, element, output kind, HQ/rare flags. Google used only two bytes and left two unused; filling them costs nothing and removes a second lookup.

`result_kind` and `flags` are additions to Google’s layout. They let v2 tint the output box and show “HQ AVAILABLE” without another table.

### 3.5 Why the host writes the table, not the server

The MUD does not know where `parena_mem` is, and should not. The page host is the only component that has both the network text and the wasm memory view:

- `stdlib/netkit/host/nk_host_survival.prn:862-896` — the `SVACTORS` writer pattern: `surv-view()` is a `DataView` over wasm memory, entries are written field by field, and the sequence is bumped last.
- `stdlib/netkit/host/nk_host_svui.prn:47-54` — `svu-cstr!`, `svu-i!`, `svu-bump!` for the UI table.

For crafting, the host needs an absolute-address C-string writer. `svu-cstr!` already takes an absolute address (`setUint8 (+ addr k)`), so it can be reused; the crafting table simply calls it with `(+ entry 40)` and `(+ entry 72)`.

### 3.6 Wire format

```text
SVCRAFT <zone> <total> <i>/<n> <entries>
```

Examples:

```text
SVCRAFT 111 1 0/1 copper-ingot,4,1,0,0,0,Copper+Ingot,Fire+Crystal+x1%0ACopper+Ore+x2,ATK%2B0
SVCRAFT 111 0 0/1 
```

- `zone`: current GFD zone; the host refuses a chunk whose zone doesn’t match the snapshot it is assembling.
- `total`: craftable recipes before the 64 cap. It can be larger than `n`.
- `i/n`: chunk index and total; chunk 0 starts a new snapshot.
- `entries`: `;`-joined rows. Each row has **nine** comma-separated fields:

  ```text
  recipe_id,max_count,guild_id,crystal_elem,result_kind,flags,name,reagents,result_stats
  ```

- Every string field is percent-escaped with Go’s `url.QueryEscape` (the same rule as `server/actor/wire.go:138`): space becomes `+`, `%` becomes `%25`, comma becomes `%2C`, semicolon `%3B`, newline `%0A`, plus `%2B`. This is what keeps `Copper Ore x2, ...` from changing the shape of the row.
- Chunk at 900 bytes of entry text, exactly like `server/actor/chunks.go:24-53`. `SVCRAFT` has a longer prefix than `SVACTORS` (`zone` and `total`), so the encoder should subtract the actual prefix or simply use a slightly smaller constant such as 860. The important invariant is that a chunk boundary falls **between entries**, never inside one.
- An empty list is one line with an empty body (`SVCRAFT 111 0 0/1 `), not no line. The host needs the line to clear the table.

### 3.7 Host reassembly and write

Add a small assembler next to `surv-on-svactors!`:

```text
svc-zone, svc-total, svc-next, svc-body, svc-seq

on line:
  parse zone, total, i/n, body
  if i == 0 or zone != svc-zone or total != svc-total:
      start a new snapshot
  if i == svc-next:
      append body with ';' if needed
      when i+1 == n: svc-apply! body zone total
```

`svc-apply!`:

1. split `body` on `;`;
2. clamp `n` to 64;
3. for each entry, split on `,`; require 9 fields;
4. unescape fields 6, 7, 8 with `surv-unescape` (which handles `+` and `%XX`);
5. write:
   - `setInt32(e+32, max)`
   - `setUint8(e+36..e+39, guild/elem/kind/flags)`
   - `svu-cstr!(e+0, id, 32)`
   - `svu-cstr!(e+40, name, 32)`
   - `svu-cstr!(e+72, reagents, 72)`
   - `svu-cstr!(e+144, stats, 48)`
6. write `count` at `+4`, `zone` at `+8`, `total` at `+12`;
7. keep `svc-ids` (JS array) and rotate `svc-ids-prev` / `svc-seq-prev`;
8. bump `seq` at `+0` **last**.

`svc-ids` is what makes the request ring safe: the wasm only sends a row index, the host turns it into the string `craft` needs.

### 3.8 Zone changes and staleness

- On `SVZONE` / `svArrive`, call `svc-reset!`: set `count = 0`, bump `seq`, clear `svc-ids`. The old zone’s rows must never be clickable in the new zone.
- The server resets `p.svCraftLast` and forces a fresh snapshot on arrival.
- The client sees the sequence bump with `count == 0` and draws the “waiting/syncing” state rather than a stale list.

---

## 4. Server implementation

### 4.1 Cost and max count

The existing `canSynthesize` answers “can I do one?”; the preview needs “how many can I afford?”. Both should use one cost function so they cannot disagree.

```go
// craftCost folds the recipe's separate crystal and its ingredient map into
// one cost map. Legacy code recipes have no Recipe.Crystal; their crystal is
// already an ingredient in recipeIngredients, so it is counted exactly once.
func craftCost(r craft.Recipe) map[string]int {
    cost := map[string]int{}
    if r.Crystal != "" {
        cost[r.Crystal] += 1
    }
    for id, q := range recipeIngredientsOf(r) {
        cost[id] += q
    }
    return cost
}

// maxCraftable is the number of attempts the hero can afford right now.
// It is NOT a guaranteed output: a failed attempt can lose ingredients, and
// a break loses all of them.
func maxCraftable(p *player, r craft.Recipe) int {
    cost := craftCost(r)
    if len(cost) == 0 {
        return 0
    }
    n := 1 << 30
    for id, q := range cost {
        if q < 1 {
            continue
        }
        if have := p.inventory[id]; have/q < n {
            n = have / q
        }
    }
    if n == 1<<30 || n < 0 {
        return 0
    }
    return n
}
```

Properties:

- `copper-ingot` (`fire-crystal` ×1, `copper-ore` ×2) with 5 fire crystals and 8 copper ore returns `min(5, 4) = 4`.
- `iron-ingot` (legacy; `earth-crystal` ×2, `worm-sinew` ×1) with 4 earth crystals and 1 worm sinew returns `min(2, 1) = 1`; the crystal is not also charged as `r.Crystal`.
- A recipe whose only cost is a crystal still returns a count.
- An empty cost returns 0 rather than “infinite free crafting”.

`canSynthesize` can be left as the execution check. The preview can call `maxCraftable` and include only `n > 0`; the two agree because both use `recipeIngredientsOf` and the same inventory. If a future recipe gains a cost rule, the shared `craftCost` is the place to change it.

### 4.2 Row construction

```go
type craftRow struct {
    ID       string
    Max      int
    Guild    uint8
    Elem     uint8
    Kind     uint8
    Flags    uint8
    Name     string
    Reagents string
    Stats    string
}

func craftRows(p *player) (rows []craftRow, total int) {
    for _, r := range craft.AllRecipes() { // already craft, difficulty, id
        n := maxCraftable(p, r)
        if n < 1 {
            continue
        }
        rows = append(rows, craftRow{
            ID:       r.ID,
            Max:      n,
            Guild:    craftGuildID(r.CraftType),
            Elem:     craftElement(r),
            Kind:     craftResultKind(r.ItemID),
            Flags:    craftFlags(r),
            Name:     craftName(r),
            Reagents: craftReagents(r),
            Stats:    craftStats(r.ItemID),
        })
    }
    total = len(rows)
    if len(rows) > 64 {
        rows = rows[:64]
    }
    return rows, total
}
```

`craft.AllRecipes()` is already sorted by craft, difficulty, then ID (`server/craft/recipes.go:77-95`). Iterating it and filtering gives a stable, predictable list without a second sort. The cap is applied after filtering; `total` preserves the count the player cannot see.

If the cap is hit, the first 64 in guild/difficulty order are shown. That is a known v1 limitation; see §9.

### 4.3 Guild, element, kind, flags

```go
var craftGuilds = []craft.CraftType{
    craft.Alchemy, craft.Blacksmith, craft.Bonecraft, craft.Clothcraft,
    craft.Cooking, craft.Goldsmithing, craft.Leathercraft, craft.Woodworking,
}

func craftGuildID(t craft.CraftType) uint8 {
    for i, g := range craftGuilds {
        if g == t { return uint8(i) }
    }
    return 255
}
```

Element:

- data recipe: `r.Crystal` is `fire-crystal`, `ice-crystal`, `wind-crystal`, `earth-crystal`, `thunder-crystal`, `water-crystal`, `light-crystal`, `dark-crystal`.
- legacy recipe: `r.Crystal == ""`; scan the sorted cost keys for a key ending in `-crystal`.
- map to 0..7 explicitly; do **not** assume `weather.AllElements` order. `weather.AllElements` is Fire, Earth, Water, Wind, Ice, Lightning, Light, Dark (`server/weather/zone.go:34-35`), while a UI badge table is easier to read with Fire, Ice, Wind, Earth, Lightning, Water, Light, Dark. Pick one table, document it, and use it on both sides.

Result kind:

```go
switch def.Category {
case itemdef.CatMaterial:   0
case itemdef.CatConsumable: 1
case itemdef.CatWeapon:     2
case itemdef.CatArmor:      3
case itemdef.CatAccessory:  4
case itemdef.CatKeyItem:    5
default:                    6
}
```

Flags:

```go
var f uint8
if r.HQ1ItemID != "" { f |= 1 << 0 }
if r.HQ2ItemID != "" { f |= 1 << 1 }
if r.HQ3ItemID != "" { f |= 1 << 2 }
// rare/exclusive from itemdef.FlagsRaw if the output def has them
```

### 4.4 Reagent text

The reagent field is the v2 payload, so it should be built once and packed in v1 from the beginning.

```go
func craftReagents(r craft.Recipe) string {
    cost := craftCost(r)
    ids := make([]string, 0, len(cost))
    for id := range cost { ids = append(ids, id) }
    sort.Strings(ids)

    // Put the separate recipe crystal first when there is one. Legacy recipes
    // have no separate crystal; their crystal sorts into the list naturally.
    if r.Crystal != "" {
        for i, id := range ids {
            if id == r.Crystal {
                ids[0], ids[i] = ids[i], ids[0]
                break
            }
        }
    }

    lines := make([]string, 0, len(ids))
    for _, id := range ids {
        lines = append(lines, fmt.Sprintf("%s x%d", itemName(id), cost[id]))
    }
    return strings.Join(lines, "\n")
}
```

Format decisions:

- `Name xN` is the requirement. It is shorter than `Name have/need` and answers the founder’s actual question (“what do I need?”).
- The crystal is a line, not a separate header. That keeps the client from needing a crystal-name table; `crystal_elem` is only the color.
- One line per reagent makes wrapping on the client trivial and makes truncation visible as a missing line rather than a cut word.
- The server must pack to the **box**, not to the field. 72 bytes can hold a line the 220 px tooltip cannot draw, so every line is clipped to `svCraftLineChars = 28` (`svCraftClip` appends `...`, §0). That is what makes `Copper Ingot x99` (16) or `Shell Steel Cutlass x12` (23) fit, and what makes a 29-character name plus a count not fit — the affordable count already has its own place in the tooltip header (§6.2), so a name can be a line by itself. A fourth reagent joins the third as `A x1, B x1`; if 71 bytes still overflow, drop a whole line and end the last with ` ...`; silently cutting mid-UTF-8 would be worse (the current content is ASCII).

### 4.5 Output stats

This is a compact variant of `svItemText`, not the full tooltip:

```go
var statShort = map[string]string{
    "attack": "ATK", "defense": "DEF", "accuracy": "ACC",
    "magic_attack_bonus": "M.ATK", "magic_defense_bonus": "M.DEF",
    "ranged_attack": "R.ATK", "ranged_accuracy": "R.ACC",
    "hp": "HP", "mp": "MP", "str": "STR", "dex": "DEX", "vit": "VIT",
    "agi": "AGI", "int": "INT", "mnd": "MND", "chr": "CHR",
    "hp_restored": "HP+", "hp_regen": "HP/R", "mp_regen": "MP/R",
    "haste": "HASTE", "fast_cast": "F.CAST", "store_tp": "STP",
    "crit_rate": "CRIT", "enmity": "ENM", "evasion": "EVA",
}

func craftStats(id string) string {
    def, ok := itemdefReg.ByName(id)
    if !ok {
        return ""
    }
    parts := make([]string, 0, 6)
    keys := make([]string, 0, len(def.Stats))
    for k := range def.Stats { keys = append(keys, k) }
    sort.Strings(keys)
    // Put the primary offensive/defensive stats first; alphabetical after.
    sort.SliceStable(keys, func(i, j int) bool {
        return statPriority(keys[i]) < statPriority(keys[j])
    })
    for _, k := range keys {
        v := def.Stats[k]
        if v == 0 { continue }
        name := statShort[strings.ToLower(k)]
        if name == "" { name = strings.ToUpper(k) }
        parts = append(parts, fmt.Sprintf("%s%+d", name, v))
    }
    if def.Delay > 0 {
        parts = append(parts, fmt.Sprintf("DLY%d", def.Delay))
    }
    if def.Level > 0 {
        parts = append(parts, fmt.Sprintf("Lv%d", def.Level))
    }
    if len(parts) == 0 {
        if d := strings.TrimSpace(def.Description); d != "" {
            return truncateASCII(d, 47)
        }
        return ""
    }
    return truncateASCII(strings.Join(parts, " "), 47)
}
```

The exact abbreviation table is presentation detail; the contract is:

- stats are read from `itemdef`, never from the recipe JSON;
- values are signed (`STR+1`, not `STR1`);
- the string is ASCII and capped at 47 bytes;
- an empty string means “this item has no stats,” and the UI draws `NO STATS`;
- HQ variants are not separately packed in v1. The NQ result is the tooltip’s output. The `flags` bits say HQ is possible; a later v2.1 can add one `HQ1` stats line if the founder wants it.

### 4.6 The `svcraft` command and player state

Add to the `player` struct near the existing `SVCRAFT`-like caches:

```go
svCraftOpen  bool   // a Hamr World crafting window is up
svCraftForce bool   // send the next snapshot even if the signature is unchanged
svCraftLast  string // last encoded snapshot (for diagnostics/tests)
svCraftSig   uint64 // cheap signature of (id, max_count) rows
```

Add a command case next to `craft` and `recipes` (`apps2/mud/main.go:3159-3173`):

```go
case "svcraft":
    cmdSVCraft(p, args)
```

```go
func cmdSVCraft(p *player, args []string) {
    if p == nil || !p.svSync {
        return
    }
    if len(args) == 0 {
        p.svCraftForce = true
        return
    }
    switch strings.ToLower(args[0]) {
    case "open", "on":
        p.svCraftOpen = true
        p.svCraftForce = true
    case "off", "close":
        p.svCraftOpen = false
    case "refresh":
        p.svCraftForce = true
    }
}
```

The command is intentionally **not** a chat-visible feature. A text player has `recipes` and `craft`; `svcraft` is a transport request for the GUI. It does nothing unless `p.svSync` is true.

### 4.7 Sending the snapshot

The existing `svBroadcastMobs` already runs once per tick with `gw.mu` held and sends `SVACTORS` (`apps2/mud/svmobs.go:192-214`). Add the craft snapshot there:

```go
if p.svCraftOpen {
    svSendCraft(p, now, false)
}
```

```go
func svSendCraft(p *player, now time.Time, force bool) {
    if p == nil || !p.svSync || !p.svCraftOpen {
        return
    }
    rows, total := craftRows(p)
    sig := craftSignature(rows)
    if !force && !p.svCraftForce && sig == p.svCraftSig {
        return
    }
    p.svCraftSig = sig
    p.svCraftForce = false

    lines := svCraftLines(p.zoneID, total, rows)
    joined := strings.Join(lines, "\n")
    p.svCraftLast = joined
    for _, line := range lines {
        p.send(line)
    }
}
```

Details:

- **Only while open.** A closed window does not consume tick bandwidth or encode strings.
- **Signature, not full compare.** `craftSignature` should hash the ordered `(id, max_count)` pairs. It must not include the stats/name strings; those are static per recipe and only change on a server restart/hot reload. If the content reloads, set `svCraftForce`.
- **Force on open and after a craft.** `cmdCraft` sets `p.svCraftForce = true` after its loop (`apps2/mud/craft_mud.go:300`, before `p.prompt()`). The next tick sends even if the count did not change, which gives the UI a sequence bump and a clear “snapshot refreshed” signal.
- **Gathering while open is automatic.** Mining, fishing, drops, purchases, quest rewards — anything that changes `p.inventory` changes `max_count` for at least one recipe, so the signature changes and the next tick sends. There is no need to patch every inventory mutation site.
- **Gathering while closed needs no message.** Opening forces a fresh snapshot.
- **Zone changes:** `svArrive` (`apps2/mud/svmobs.go:108-126`) and the fresh-stream path (`:90-105`) should set `p.svCraftLast = ""`, `p.svCraftSig = 0`, and `p.svCraftForce = p.svCraftOpen`.
- **Empty list:** `svCraftLines` returns one empty chunk; the host writes `count=0`, so the UI can show the empty message.

### 4.8 Encoding

```go
func svCraftLines(zone, total int, rows []craftRow) []string {
    parts := make([]string, 0, len(rows))
    for _, r := range rows {
        parts = append(parts, strings.Join([]string{
            url.QueryEscape(r.ID),
            strconv.Itoa(r.Max),
            strconv.Itoa(int(r.Guild)),
            strconv.Itoa(int(r.Elem)),
            strconv.Itoa(int(r.Kind)),
            strconv.Itoa(int(r.Flags)),
            url.QueryEscape(r.Name),
            url.QueryEscape(r.Reagents),
            url.QueryEscape(r.Stats),
        }, ","))
    }
    // Chunk at 860 bytes of entry text, leaving room for
    // "SVCRAFT <zone> <total> <i>/<n> " inside a 1023-byte client line.
    // Boundaries always fall between entries.
    ...
    return lines // fmt.Sprintf("SVCRAFT %d %d %d/%d %s", zone, total, i, len(groups), body)
}
```

The exact chunk limit should be computed from the prefix, not guessed:

```go
limit := 1023 - len(fmt.Sprintf("SVCRAFT %d %d %d/%d ", zone, total, 999, 999)) - 1
```

A 900-byte constant works too (the `SVACTORS` constant), but `SVCRAFT` has `total` in the prefix; slicing a fixed 900 is safe as long as the prefix is under ~120 bytes, which it is. Whatever constant is chosen, never split an entry.

### 4.9 Querying a single recipe?

No. The list snapshot is enough for v1 and v2. There is no `svcraft <id>` detail request. The tooltip strings are packed in the row, and the output stats are already there. Adding a detail request would reintroduce the race and the extra round trip that packing was meant to avoid.

---

## 5. v1: the list and the input loop

### 5.1 New module and build order

Create `stdlib/shankpit_survival/sv_craft.prn` and add it to `stdlib/shankpit_survival/MODULES` **after** `sv_ui.prn`:

```text
stdlib/shankpit_survival/sv_ui.prn
stdlib/shankpit_survival/sv_craft.prn
```

Why after `sv_ui.prn`:

- it calls `svu-req!` (`sv_ui.prn:120-125`);
- it uses `svu-scratch` (`sv_ui.prn:64`) for clipped line drawing;
- it uses `svu-hud!`’s palette (`ink`, `ink-dim`, `ink-faint`, `slate`, `amber`, `sage`, `coral`, `sky-blue` from `stdlib/shankpit460/sp_hud.prn:3-10`);
- it reads `svm-on?` (`sv_srvmob.prn:60`) and `sv-base` (`sv_mod.prn:24`).

The build script reads `MODULES` directly (`scripts/build_shankpit_survival_wasm.sh:1-9`), so no second list needs editing.

### 5.2 Exports

```text
sp_svcr_tab    -> sv-base + 114688
sp_svcr_max    -> 64
sp_svcr_stride -> 192
sp_svcr_open   -> g-svcr-open
sp_svcr_n      -> clamped table count
sp_svcr_sel    -> g-svcr-sel
sp_svcr_top    -> g-svcr-top
```

The host only needs `sp_svcr_tab` and `sp_svcr_max` for writing. The others are for tests and for the host’s optional diagnostics. Names must not use `sp_svc_*`; that prefix belongs to the camera.

### 5.3 Table accessors

```text
(defn svcr-tab [] : I32 (+ (sv-base) 114688))
(defn svcr-max [] : I32 64)
(defn svcr-ent [(i : I32)] : I32 (+ (svcr-tab) (+ 64 (* i 192))))
(defn svcr-n [] : I32 (clamp-i (load32 (+ (svcr-tab) 4)) 0 (svcr-max)))
(defn svcr-zone [] : I32 (load32 (+ (svcr-tab) 8)))
(defn svcr-total [] : I32 (max-i (svcr-n) (load32 (+ (svcr-tab) 12))))
(defn svcr-seq [] : I32 (load32 (svcr-tab)))

(defn svcr-id [(e : I32)] : I32 e)
(defn svcr-maxc [(e : I32)] : I32 (load32 (+ e 32)))
(defn svcr-guild [(e : I32)] : I32 (load8 (+ e 36)))
(defn svcr-elem [(e : I32)] : I32 (load8 (+ e 37)))
(defn svcr-kind [(e : I32)] : I32 (load8 (+ e 38)))
(defn svcr-flags [(e : I32)] : I32 (load8 (+ e 39)))
(defn svcr-name [(e : I32)] : I32 (+ e 40))
(defn svcr-reagents [(e : I32)] : I32 (+ e 72))
(defn svcr-stats [(e : I32)] : I32 (+ e 144))
```

`svcr-maxc` is the cached maximum. It is not recomputed on the client.

### 5.4 Open, close, and the `K` key

Use `K` (key code 75). `C` is already crouch (`stdlib/shankpit460/sp_input.prn:145`), `M` is the menu (`sv_ui.prn:320`), `B` is barricade (`sv_trees.prn:132`), `V` is camera (`sv_camera.prn:147`). `K` is unused.

```text
svcr-key = 75

svcr-open!:
  g-svcr-open = 1
  g-svcr-sel = 0
  g-svcr-top = 0
  g-svcr-wait = 0
  g-svcr-rseq = -1
  save selected ID (none yet)
  request kind 13, arg 1
  snd-ui! 15

svcr-close!:
  g-svcr-open = 0
  request kind 13, arg 0

svcr-toggle!:
  if open: close
  else:
    if svu-open: svu-close!
    open
```

Input handling:

```text
(defn svcr-cmd! [] : Unit
  (when (svm-on?)
    (do
      (when (key-hit? 75) (svcr-toggle!))
      (when (= (gi (g-svcr-open)) 1)
        (do
          ;; the menu must not open behind the craft window
          (when (= (gi (g-svu-open)) 1) (svcr-close!))
          (when (or (key-hit? (kc-up)) (any-pad-hit? (pb-up))) (svcr-move! -1))
          (when (or (key-hit? (kc-down)) (any-pad-hit? (pb-down))) (svcr-move! 1))
          (when (or (key-hit? (kc-enter)) (key-hit? (kc-right)) (any-pad-hit? (pb-a)))
            (svcr-choose!))
          (when (or (key-hit? (kc-esc)) (key-hit? 8)) (svcr-close!))
          (gi! (g-cmd-jump) 0) (gi! (g-cmd-crouch) 0) (gi! (g-cmd-fire) 0))))))
```

Call `svcr-cmd!` from `mod-cmd!` immediately after `svu-cmd!` and before the camera steering:

```text
(defn mod-cmd! [] : Unit
  (do
    (svu-cmd!)
    (svcr-cmd!)
    (svc-view-key!)
    ...))
```

`sv_camera.prn:316-324` is the current chain. Keeping craft after the menu means `K` can close the menu and open the craft window in one press, and `M` while craft is open is undone by the `svu-open` guard.

WASD continues to move the hero while the window is up, exactly as the menu does. Arrow keys are the list’s. The host suppresses keys while the chat input is focused (`stdlib/netkit/host/nk_host_survival.prn:765-773`), so typing a recipe ID in chat does not open the window.

### 5.5 Scrolling and clamping

Use a 10-row viewport:

```text
svcr-rows = 10

svcr-move! d:
  n = svcr-n
  if n == 0: return
  sel = (sel + d + n) % n
  update g-svcr-sel
  save selected ID
  svcr-clamp-top!

svcr-clamp-top!:
  n = svcr-n
  top = g-svcr-top
  top = clamp(top, 0, max(0, n - svcr-rows))
  if sel < top: top = sel
  if sel >= top + svcr-rows: top = sel - svcr-rows + 1
  g-svcr-top = top
```

This mirrors `svu-move!`’s scroll clamp (`sv_ui.prn:253-258`), but with 10 rows instead of 16.

### 5.6 Selection stability across a snapshot

A craft can remove the selected recipe from the list. A gather can add a recipe above it. Clamping only the index is not enough: the cursor would jump to a different item.

Keep a 32-byte **selected recipe ID** in the scratch area after the table:

```text
svcr-sel-buf = sv-base + 114688 + 64 + 64*192   ; 127040
```

On every move/open, copy the selected entry’s ID string into `svcr-sel-buf`. On a sequence change:

```text
svcr-sync!:
  if seq == g-svcr-rseq: return
  g-svcr-rseq = seq
  n = svcr-n
  if n == 0:
    sel = 0; top = 0; return
  found = svcr-find-id(svcr-sel-buf)   ; linear scan of 64 entries
  if found >= 0:
    sel = found
  else:
    sel = clamp(sel, 0, n - 1)
  g-svcr-sel = sel
  clamp-top!
  save selected ID   ; the item at the new index is the new selection
```

`svcr-find-id` compares bytes; no allocation. This is why the table stores the recipe ID and not just the display name.

If the selected recipe vanished, the cursor stays at the same index (which is now the next recipe), not at the last row. That is the least surprising behavior for a list that is being consumed by crafting.

### 5.7 The craft request

The wasm cannot send a string. Send the row and the snapshot sequence:

```text
svcr-choose!:
  if n == 0 or g-svcr-wait > 0: return
  e = svcr-ent(sel)
  svu-req! 12 sel (svcr-seq)
  g-svcr-flash-t = 30
```

Host handling in `svu-requests!` (`nk_host_svui.prn:416-441`):

```text
(= kind 12)
  (let [id (svc-id-for arg extra)]
    (when (!= id "")
      (gfd-command! (str "craft " id))
      (set! svu-refresh-at (+ svu-now 1200.0))))

(= kind 13)
  (gfd-send-text! (if (= arg 1) "svcraft open" "svcraft off"))
```

`svc-id-for(row, seq)`:

```text
if seq == svc-seq:      return svc-ids[row]
if seq == svc-seq-prev: return svc-ids-prev[row]
return ""
```

The previous-snapshot array closes the race between “the player pressed Enter on row 3” and “a new snapshot arrived before the host drained the ring.” Without it, row 3 could mean a different recipe by the time the host reads it.

`gfd-command!` echoes `craft copper-ingot` to the chat, which is useful feedback. The server’s existing synthesis messages then say what actually happened (`apps2/mud/craft_mud.go:324-350`).

### 5.8 Drawing the v1 window

Layout on the 640×360 framebuffer:

| Element | x | y | w | h |
|---|---:|---:|---:|---:|
| Panel | 18 | 96 | 214 | 196 |
| Title | 26 | 102 | — | — |
| Count | right at 224 | 102 | — | — |
| List rows | 26 | 118 + 14r | 198 | 14 |
| Flash line | 26 | 264 | — | — |
| Hint line | 26 | 280 | — | — |
| Tooltips (v2) | 238 | 96..306 | 220 | 110 |

Why this position:

- the player frame is at `(10,44) 152×50` (`sv_ui.prn:453-458`);
- the target frame is at `(238,44) 164×30` (`sv_ui.prn:480-484`);
- the action bars are at y 312/336 (`sv_ui.prn:348`);
- the menu is at `(466,48) 168×…` (`sv_ui.prn:344`).

The craft panel starts at y 96, below the player/target frames, and ends at 292, above the bars. The tooltip column starts at x 238 and ends at 458, leaving 8 px before the main menu at 466. It does not overlap the target frame because it starts at y 96, below the frame’s y 44..74.

Drawing:

```text
fill-rect-a 18 96 214 196 (rgb 22 32 70) 215
fill-rect-a 18 96 214 1 (rgb 200 210 255) 160
draw-text "SYNTHESIS" 26 102 1 amber
draw-int-r n 224 102 1 ink-faint

when n == 0:
  draw-text "NO CRAFTABLE RECIPES" 34 140 1 ink-dim
  draw-text "Gather crystals and materials." 34 154 1 ink-faint

dotimes r shown:
  row = top + r
  ry = 118 + 14*r
  if row == sel:
    fill-rect-a 20 (- ry 2) 210 13 (rgb 90 110 190) 120
    draw-text ">" 22 ry 1 amber
  draw guild chip: fill-rect-a 26 ry 2 10 guild-color(guild) 220
  draw crystal dot: fill-rect-a 40 ry 2 4 4 crystal-color(elem) 255
  draw name clipped to 24 chars at 48, ry, 1, ink
  draw "x" + max at right (224), ry, 1, sage

flash:
  if g-svcr-flash-t > 0:
    draw-text "CRAFTING..." 26 264 1 amber

hint:
  draw-text "UP/DN SELECT  ENTER CRAFT  K CLOSE" 26 280 1 ink-faint
  if total > n:
    draw-text-r (str "SHOWING " n " OF " total) 224 280 1 ink-faint
```

Row text sizing: glyphs are 8 wide but set 7 apart at scale 1 (`stdlib/shankpit460/sp_gfx.prn:138-141`). A 24-char name is 168 px. The panel’s inner width from x 48 to x 224 is 176 px; a 3-digit count is about 28 px, so 24 chars + count is tight. Use **22 chars** when `max_count >= 100`, else 24, or simply clip to 22 to keep the count readable. The exact clip is presentation; the table always holds the full name.

Empty and waiting:

- `n == 0` and `g-svcr-wait <= 60`: show “NO CRAFTABLE RECIPES”.
- `g-svcr-wait > 60`: show “WAITING FOR SERVER…” and “K CLOSE”. Enter does nothing.
- `svcr-sync!` increments `g-svcr-wait` each tick; any sequence change resets it to 0.
- On open, set `g-svcr-wait = 0`; if the server is not connected, `svm-on?` is false and the window should not open at all.

### 5.9 What `max_count` means in the UI

The row shows `xN`. The footer or a one-line note should say:

> `xN = attempts you can afford`

This is not pedantry. A 5% success recipe with a 60% break chance can consume all materials on the first attempt. The server’s `maxCraftable` is an upper bound. The UI must not say “CRAFT 4” or “4 READY” without that qualifier.

If the founder wants a stronger signal later, the server can pack the current success chance in a free byte or a second snapshot; that is a v2.1 feature, not v1.

---

## 6. v2: the two stacked tooltips

### 6.1 Placement

Both boxes go to the right of the list, anchored near the selected row but clamped to the safe area:

```text
tip-x = 238
tip-w = 220
tip-top-h = 58
tip-gap = 4
tip-bottom-h = 48
tip-h = 110

row-y = 118 + 14*(sel - top)
tip-y = clamp(row-y - 36, 96, 196)
top box:    (238, tip-y, 220, 58)
bottom box: (238, tip-y + 62, 220, 48)
```

At the top row (`row-y = 118`), `tip-y = 96`; at the bottom row (`row-y = 244`), `tip-y = 196`, bottom ends at 306, six pixels above the action bars at 312. The boxes never cover the main menu at x 466.

Optional polish: a 1 px amber tick at the list’s right edge (`x 230..234`) at `row-y + 6` connects the selected row to the tooltip column when clamping has moved the boxes away from the row.

### 6.2 Top box: reagents

```text
fill-rect-a 238 tip-y 220 58 (rgb 22 32 70) 225
rect-outline-a 238 tip-y 220 58 (rgb 200 210 255) 90
fill-rect-a 238 tip-y 220 12 crystal-color(elem) 90

draw-text "REAGENTS" 246 (+ tip-y 3) 1 (crystal-color(elem))
draw-text-r (str "x" maxc) 450 (+ tip-y 3) 1 ink-faint

lines = 0
p = reagents address
while p[0] != 0 and lines < 3:
    copy until '\n' or NUL into scratch
    draw-text-at scratch 246 (+ tip-y 18 (* lines 9)) 1 ink-dim
    advance p past '\n'
    lines += 1

if lines == 0:
    draw-text "NONE" 246 (+ tip-y 18) 1 ink-faint
```

The crystal line is inside `reagents`, so the client does not need a crystal-name table. `crystal_elem` only colors the header. The server packs `Name xN`; v2.1 can change that to `Name have/need` without a layout change, because the field is just text.

If `reagents` has more than three lines, the server must fold it into three lines or the client must draw a final `...`. With 72 bytes and one reagent per line, three lines cover all current recipes except a few with four ingredients. For a four-ingredient recipe, the server joins the last two as `A x1, B x1` on one line (as built, §0); if the field still overflows it drops a line and marks the last with ` ...`. The client reads each line with a 28-character cap, so nothing can spill out of the 220 px box.

The `xN` in the header is the selected row's affordable attempts (`max_count`), not the reagent quantity — the reagent quantities stay on their own lines.

### 6.3 Bottom box: output

```text
fill-rect-a 238 (+ tip-y 62) 220 48 (rgb 22 32 70) 225
rect-outline-a 238 (+ tip-y 62) 220 48 (rgb 200 210 255) 90

draw-text-at name 246 (+ tip-y 65) 1 ink
draw-text "OUTPUT" right 450 (+ tip-y 65) 1 ink-faint

;; optional kind label, from result_kind
draw-text kind-name 246 (+ tip-y 77) 1 sage

;; stats: up to two lines
p = stats address
if p[0] == 0:
    draw-text "NO STATS" 246 (+ tip-y 89) 1 ink-faint
else:
    draw two lines at 18 and 27 px below the box top
```

The bottom box is directly beneath the top box, not overlapping it. The founder’s wording was “the bottom tooltip showing the actual item … and the top tooltip directly above it showing the required ingredients.” The visual order is exactly that.

`name` is the recipe’s display name (`Copper Ingot`), not the raw ID. The raw ID is in the table but is not drawn; it is for the command.

### 6.4 Drawing helpers

`draw-text-at` has no wrapping and no clipping (`stdlib/shankpit460/sp_gfx.prn:151-156`). Do not pass it a string with a literal newline: it will try to draw a glyph for `\n`.

Write a tiny line reader:

```text
(defn svcr-line [(src : I32) (dst : I32) (max : I32)] : I32
  (loop [i 0]
    (let [c (load8 (+ src i))]
      (if (or (= c 0) (= c 10) (>= i max))
          (do (store8! (+ dst i) 0) (+ src i))
          (do (store8! (+ dst i) c) (recur (+ i 1)))))))
```

Use `svu-scratch` as `dst` (`sv_ui.prn:64`). It is shared with the menu, but drawing is sequential within a frame; craft draws after the menu and does not call back into menu code. If the scratch is too small for the longest line (it is 16640 bytes into the UI table with room to 20480), 48 bytes is trivial.

Alternatively, the server can replace `\n` with `|` and the client can split on `|`, but `|` is more likely to appear in item text than newline. Newline is the right separator because `url.QueryEscape` makes it unambiguous on the wire and `svu-cstr!` writes it as a normal byte.

### 6.5 Why v2 needs no protocol or server change

The v1 table already contains:

- `name`;
- `reagents` (crystal + ingredients, one per line);
- `result_stats`;
- `crystal_elem`, `guild_id`, `result_kind`, `flags`.

v1 simply does not read the three string fields or the extra metadata. v2 adds `svcr-tip!` and calls it from `svcr-hud!`. There is no new MUD command, no new wire tag, no new host parser, and no new table address. That is the main architectural payoff of packing the strings from day one.

The one thing v2 must not do is fetch `svitem` for every hovered row. The existing item tooltip does that (`nk_host_svui.prn:458-462`) because the menu has no packed item text. Crafting does. A round trip per row would be slower, could arrive in a different order than the cursor, and would make the “two boxes” flicker.

### 6.6 The tooltip must not lie about failure

The bottom box shows the NQ item and its stats. It does not say “you will get this.” The row’s `xN` is attempts; the chat log is the outcome. If a later version wants success probability, pack it separately; do not overload `result_stats`.

---

## 7. Tests

### 7.1 Go tests (`apps2/mud`)

Add `apps2/mud/svcraft_test.go`:

1. **`TestCraftCostFoldsLegacy`**
   - `craftCost(IronIngotRecipe())` has `earth-crystal:2`, `worm-sinew:1`.
   - It does **not** also have a separate one-crystal charge.
2. **`TestMaxCraftableCopper`**
   - inventory `fire-crystal:5`, `copper-ore:8`.
   - `copper-ingot` max is 4.
3. **`TestMaxCraftableNoCost`**
   - a recipe with no crystal and no ingredients returns 0, not a huge number.
4. **`TestCraftRowsOnlyCraftable`**
   - with only copper ingredients, the row set contains `copper-ingot` and no recipe the player cannot afford.
5. **`TestCraftRowsCapAndTotal`**
   - a synthetic set of 70 rows keeps 64 and reports `total = 70`.
6. **`TestSVCraftWireFields`**
   - one row encodes to 9 fields;
   - `url.QueryUnescape` restores the name, reagents and stats;
   - a reagent string containing a comma and a newline does not change the field count.
7. **`TestSVCraftEmpty`**
   - no rows produces `SVCRAFT <zone> 0 0/1 ` (one line, empty body).
8. **`TestCraftStats`**
   - `Copper Shortsword` stats include `ATK+15`, `STR+1` and `DLY220`;
   - a no-stat item returns `""`.
9. **`TestCraftElementLegacy`**
   - `iron-ingot` maps to Earth from its ingredient, not 255.

Run:

```bash
cd MONOREPO/var/gfd-src
go test ./apps2/mud -run 'TestCraft|TestSVCraft'
```

### 7.2 Wasm test (`tests/shankpit_survival_craft_test.mjs`)

Model it on `tests/shankpit_survival_actors_test.mjs`:

1. **Address and stride**
   - `sp_svcr_tab() === 524288 + 114688`;
   - `sp_svcr_max() === 64`;
   - `sp_svcr_stride() === 192`.
2. **Write a snapshot by hand**
   - header `count=2`, `zone=111`, `total=2`;
   - entry 0: `copper-ingot`, max 4, guild 1, elem 0, kind 0, flags 0, name `Copper Ingot`, reagents `Fire Crystal x1\nCopper Ore x2`, stats `ATK+0`;
   - entry 1: `bronze-ingot`, max 2, ...
   - bump seq last.
3. **Open**
   - `sp_key(75, 1)`, `sp_frame`, assert `sp_svcr_open() === 1`;
   - assert the request ring has kind 13, arg 1.
4. **Selection and scroll**
   - Down moves `sel` to 1;
   - with 12 rows, moving past the 10th scrolls `top`;
   - Up wraps.
5. **Enter request**
   - Enter writes kind 12, arg = selected row, extra = table seq;
   - no string is written into the ring.
6. **Snapshot shrink**
   - write a new snapshot with one row, seq + 1;
   - frame;
   - assert `sel` is clamped and still points at the same recipe ID if it survived.
7. **Selected recipe disappears**
   - remove the selected row and leave others;
   - assert `sel` clamps to a valid row and `top` stays in range.
8. **Empty**
   - `count=0`, seq + 1;
   - assert `sp_svcr_n() === 0`, `sel === 0`, `top === 0`.
9. **Zone mismatch**
   - write zone 222 while the current zone is 111; the client must not draw/accept it. (The host is responsible for rejecting, but the client can also check `svcr-zone` against the live zone.)

Run after building:

```bash
cd MONOREPO/PARENA
scripts/build_shankpit_survival_wasm.sh /tmp/survival.wasm
node tests/shankpit_survival_craft_test.mjs /tmp/survival.wasm
```

### 7.3 Host test

There is no existing standalone host test harness for `nk_host_svui.prn`, but the `svc-on-svcraft!` assembler can be exercised by a small Node test that feeds lines and checks the wasm table, similar to the actor HTTP test. At minimum, add a unit-level test for:

- out-of-order chunks are refused;
- a chunk from another zone starts a new snapshot;
- an empty body clears the table;
- `svc-ids` matches the table order;
- a kind-12 request with an old sequence uses `svc-ids-prev`.

### 7.4 Manual checks (not run for this report)

- Open in a live GFD zone; verify the list matches `recipes ready` for the same character.
- Craft one; verify chat, bag, and list count update.
- Craft until the last one; verify the row disappears and the cursor does not jump to a random item.
- Force a failure/break; verify the row count drops and the chat explains it.
- Gather a crystal with the window open; verify the list grows.
- Change zones with the window open; verify it clears and repopulates.
- Empty inventory; verify the empty message.
- v2: scroll to a four-ingredient recipe; verify both boxes and no overlap with the menu/bars.

---

## 8. Phased plan

### Phase 0 — server preview (no UI) — **done 2026-12-10**

- add `craftCost`, `maxCraftable`, `craftRows`;
- add `svcraft open/off` state and `svSendCraft`;
- add the `SVCRAFT` encoder and Go tests;
- verify against `recipes ready` for a fixture inventory.

**Done when:** a Go test can print a `SVCRAFT` line whose rows and counts match a hand-computed inventory.

### Phase 1 — v1 window — **done 2026-12-10**

- add `sv_craft.prn` to `MODULES`;
- add table accessors, G words, open/close/input, scroll/clamp, selection-by-ID, request ring;
- add the host assembler and writer;
- add the v1 list drawing and empty/waiting states;
- add the wasm test.

**Done when:** in a live zone, `K` opens a list that matches the server, Enter crafts the selected recipe, and the list updates after the craft.

### Phase 2 — v2 tooltips — **done 2026-12-10**

- add `svcr-tip!` and the two boxes;
- add the line reader and clipping;
- add guild/crystal colors and the optional connector tick;
- no server or wire changes.

**Done when:** both boxes show the selected recipe’s reagents and output stats, and the layout stays inside the safe area at the top and bottom of the list.

### Phase 3 — polish (only if wanted) — **not started**

- success-chance hint (requires a new packed byte or a second server field);
- filter by guild or “only affordable”;
- mouse wheel;
- Shift+Enter for `craft <id> <n>` (existing `cmdCraft` already supports a count up to 12);
- a 96-row table if 64 proves too small.

None of Phase 3 is required for the founder’s request.

---

## 9. Risks and open questions

1. **64-row cap.** A richly stocked character can have more than 64 affordable recipes. `total` makes the truncation honest, but the list is incomplete. The current region can hold 96 rows at 192 bytes (`96*192 = 18432`; end `133184`, still below `135168`), so the cap can be raised later without moving the base. Do not silently raise it without a UI plan for 96 rows.
2. **`max_count` is attempts, not output.** Failure and break can consume materials. The UI’s wording must not promise items. This is the most likely source of a founder bug report if it is glossed over.
3. **Stats truncation.** 47 bytes is enough for the common lines but not for a fully enumerated stat block. The tooltip is a compact summary; the existing `svitem` command remains the full description. Do not try to fit the 400-byte `svItemText` into 47 bytes.
4. **Request race.** The row index is only meaningful with its snapshot sequence. The host must keep the previous ID array and refuse a request that matches neither the current nor the previous sequence. Without this, a snapshot landing between Enter and the host drain can craft the wrong item.
5. **Selection race.** Selection is stabilized by recipe ID, not index. The 32-byte selected-ID scratch is not optional; it is what keeps the cursor on the same recipe when the row above disappears.
6. **Zone changes.** A stale snapshot must be cleared on `SVZONE`. The table’s `zone` field and the host’s chunk-zone check are both there for this.
7. **`K` is a new global key.** It is free today (`C` is crouch, `M` menu, `B` barricade, `V` camera), but it is not rebindable in v1. If the founder wants a different key, change `svcr-key` in one place.
8. **Name/ID length.** The current maximum is 29 for both, so 32-byte fields are safe. A future item name over 31 bytes will truncate; the server should log it. The command ID must never truncate, or `craft` will fail; keep the ID field at 32 and enforce the 29-byte content budget in a content test.
9. **Host/wasm load order.** `svc-ids` and the craft table writer must be defined before `svu-requests!` uses them at runtime. If the host files are concatenated in a different order, hoist the array to the file that loads first or pass it through a survival-level global. This is a build-order detail to verify when wiring, not a reason to put the ID array in the wasm.
10. **No live test was possible for this report.** There is no Chrome/browser, no IDUNA token, no `burrow`/`parena` binary, and `ssh root@64.177.15.59` fails. All runtime/visual claims are marked inferred below.

---

## 10. Verified vs inferred

### Verified by reading the source

- `data/recipes.json` has 260 unique recipes in eight crafts; per-craft counts and crystal counts are from `jq`.
- The JSON schema is `id,name,craft,difficulty,crystal,ingredients,result,hq1..3,yield`; it has no `guild_id` and no stats (`server/craft/recipes.go:10-23`).
- Five legacy recipes with ingredients in `apps2/mud/main.go:192-201` bring the registry to 265.
- Recipe IDs and result IDs are strings; the longest recipe ID is 29 bytes; the longest display name is 29 bytes.
- `canSynthesize` checks the crystal and ingredients but computes no maximum (`craft_mud.go:157-175`).
- `cmdCraft` accepts a string recipe ID and clamps the count to 12 (`main.go:3159-3171`, `craft_mud.go:275-280`).
- Every attempt consumes the crystal; failure can lose some ingredients; break loses all (`synth.go:165-183`, `craft_mud.go:319-350`).
- Item stats live in `data/items.json` / `server/itemdef`, not the recipe JSON (`itemdef.go:133-166`, `main.go:10149-10152`).
- `SVACTORS` is at `sv-base + 98304`, 64-byte header, 128 × 96-byte entries, ends at `110656` (`sv_actors.prn:15-26`).
- `sv-base = 524288` (`sv_mod.prn:24`).
- The region at `114688` is free; the next known table is at `135168` (`nk_host_survival.prn:1085`).
- G words 700–717 are the menu, 720–723 and 748 the cast, 730–736 the song, 742–747 the camera, 724 the town; the last word below the craft block is `g-svsky-pow` 787, so 788–793 are the first free words of that run.
- The wasm cannot call the host directly; `svu-req!` is the request ring, and `svu-requests!` is the drain (`sv_ui.prn:120-125`, `nk_host_svui.prn:416-441`).
- The existing item tooltip is host-DOM, positioned with `sp_menu_x` / `sp_menu_row_y` (`nk_host_svui.prn:444-479`).
- The draw primitives (`panel`, `fill-rect-a`, `draw-text-at`, `text-width-at`) exist and are used throughout `sv_ui.prn`.
- The wasm test harness pattern is `tests/shankpit_survival_actors_test.mjs` (instantiate, write table by hand, frame, assert).

### Inferred / not run

- The exact visual fit of a 214×196 panel at `(18,96)` and a 220×110 tooltip column at `(238,96..306)` was calculated from the known HUD rectangles and framebuffer size, but not seen on screen.
- The server tick rate and the cost of re-evaluating 265 recipes per open window per tick were not measured. The loop is small (265 map lookups and divisions), but the signature optimization is there if it matters.
- The host’s actual module concatenation order was not built; the `svc-ids` visibility note in §9 is a real build-time check.
- The `SVCRAFT` chunk limit of ~860 bytes is a calculation, not a throughput measurement. The existing `SVACTORS` 900-byte limit is verified.
- No live GFD session, no IDUNA token, no browser, and no `burrow`/`parena` binary were available. No crafting window was opened, no recipe was crafted, and no tooltip was rendered for this report.

### Verified after the build (2026-12-10)

- `go vet ./apps2/mud` is clean and the 13 tests in `apps2/mud/svcraft_test.go` pass; one of them walks all 265 recipes and asserts every ID fits 31 bytes, every reagent field 71, every stat field 47 and every drawn line 28 characters.
- `scripts/build_shankpit_survival_wasm.sh` produces a wasm with 0 imports on the fixed 8 MB memory, and all 19 `shankpit_survival_*` suites pass, including the new `tests/shankpit_survival_craft_test.mjs` (37 checks).
- The host bundle (`stdlib/netkit/host/MODULES` concatenated, TypeScript stripped) compiles and passes `node --check`.
- Still not seen on screen and not played by a person: the panel, the tooltip column and the flash line were measured, not viewed.
- The success/failure rates quoted as examples are from `synth.go` constants, not from a live combat/crafting log.

---

## 11. Bottom line

Build the Google split, not Google’s table.

- Keep recipe evaluation, inventory math, `max_count`, element, and output stats in `apps2/mud`.
- Send a chunked `SVCRAFT` snapshot shaped like `SVACTORS`.
- Write a **192-byte** fixed-stride table at `sv-base + 114688`, 64 rows, header `seq/count/zone/total`, seq bumped last.
- Keep the recipe ID as a 32-byte string; the command needs the string, not an integer.
- Pack the display name, reagents, and compact stats from v1, so v2 is a drawing change only.
- Let the wasm send `(row, snapshot_seq)` through the existing request ring; the host maps it to `craft <id>` using the matching snapshot’s ID array.
- Stabilize the cursor by recipe ID, not row index.
- Say `xN` means affordable attempts, not guaranteed items.

That gives the founder the requested window without a second recipe table, without client-side inventory math, and without a protocol change between v1 and v2.

---

*Report generated 2026-12-09. Built 2026-12-10: §0 lists the files, the tests and the three corrections.*
