# A private Homestead in Hamr World: per-character plots, 12×12 hydration, and the `SVFARM` table

**Date:** 2026-12-09
**Scope:** implementation/diagnosis report and engineering specification. **No game code was changed for this report.**
**Repos read:** `PARENA` (Hamr World / `stdlib/shankpit_survival/`), `GoblinFoxDragon` (`apps2/mud/`, `server/gather/`, `server/zone/`), `SHANKPIT` (reports only).
**Question:** design a multiplayer-safe, cozy, instanced Homestead / Mog Garden: private per-character plots, 4×4 beds with Minecraft-style water hydration, crystal feeding, readable MUD commands, and a Hamr World client with 3D soil/water/crops, a context-sensitive F key, and a classic farm menu. Google supplied a plan built around one shared zone `900`, a single-line `SVFARM` snapshot at `sv-base + 122880`, and a 1 KB tile table. What fits this codebase, what breaks, and what exactly has to be built?

**Short answer:** the feature is a good fit, but the plan’s privacy and memory assumptions are wrong.

1. **One shared zone `900` is not private.** `SVACTORS` and `SVPEERS` include every hero in the same zone (`apps2/mud/actor_view.go:36-42`, `apps2/mud/svpeers.go:25-35`), and zone chat uses the same `zoneID` (`apps2/mud/main.go:1372-1384`). Two players in `900` would see each other, their names, their positions and their chat. The clean fix is **one instance zone ID per character** from a registered pool (`900..999`), not one shared ID. The client still uses one Homestead biome/template, so every plot looks the same.
2. **`sv-base + 122880` is not safe.** The proposed `SVCRAFT` table from `GFD_CRAFTING_INTERFACE_REPORT.md` occupies `114688..127040`; `122880` is inside it. The free gap immediately after `SVACTORS` is `110656..114688`, which fits a 1 KB tile table plus a 384-byte crop legend. Use `sv-base + 110656`.
3. **A 2-character-per-tile encoding cannot carry state, crop, stage and flags.** Two base36 characters hold 1,296 values; the row needs at least 10 bits before flags. Use **3 base36 characters (15 used bits, bit 15 always 0) per tile**: 12×12 = 432 chars, 16×16 = 768 chars, both comfortably inside the existing 1,023-byte line. Three base36 chars hold 46,655 values, so 15 bits is the safe budget; a full 16-bit value would overflow.
4. **“Dynamic boxes are free” is false.** They do not consume the 127 static map boxes, but every `draw-aabb!` is still software-rasterized. A 12×12 farm at full till is 144 soil pads plus up to 288 crop boxes. That is a real frame-cost risk; the report chooses **12×12**, not 16×16, for v1 and specifies culling/merging rules.
5. **The client scene is rebuilt from the MUD room title, not from `SVZONE` alone.** `SVZONE` waits for `surv-zone-sync!` to see a new `room|zone` key (`stdlib/netkit/host/nk_host_survival.prn:388-409`, `:1030-1044`). Entering the instance must produce a real “Homestead” room heading (`cmdLook`) and the host must map `homestead` to biome 14, or the client will keep drawing the Meadow.
6. **The player’s F key is not currently wired to anything**, despite the comment in `sv_terrain.prn:117`; this is new input. The wasm cannot send a string, so F must use the existing integer request ring (action + tile index), and the host turns that into `till A1` / `plant A1` / etc.

The recommended build is:

- Go owns `FarmGrid`, growth, hydration, crystal feeding, harvest, persistence, and the instance zone;
- each character gets an instance zone from `900..999`, with a registered `Homestead` name and no mobs;
- a single-line `SVFARM <zone> <seq> <w> <h> <active> <legend> <tiles>` snapshot is sent on entry, after every mutation, and every 5 s while inside;
- the host writes a **12×12 (table capacity 16×16) tile table at `sv-base + 110656`**;
- `sv_farm.prn` draws soil/water/crops dynamically with `draw-aabb!`, never touching the 127 map boxes;
- F sends action + tile through the request ring; G opens a small seed/crystal/harvest menu;
- telnet uses `homestead`, `garden`, `till`, `plant`, `water`, `feed`, `harvest`, `leave` — the same commands the GUI drives.

The rest of this report gives the evidence, the exact data model, the wire format, the client layout, the phases, and the tests.

---

## 1. What exists today, and what does not

### 1.1 There is no farming code

A search across `apps2/mud` and `server/gather` for `farm|garden|homestead|crop|seed|till|harvest|plant` finds only unrelated uses (`fishing.go` seeds an RNG, `quest` seeds a job, `still` in prose). There is:

- no `FarmGrid`, `FarmTile`, `Crop`, `Seed`, or `Homestead` type;
- no `farming.go`;
- no farm command in the command switch;
- no `SVFARM` line, parser, or table;
- no farm drawing module.

This is greenfield in Go. The good news is that the surrounding pieces — zones, inventory, item names, ledger, request ring, fixed-stride tables, and AABB drawing — all exist and are usable.

### 1.2 Zones are global; players in the same zone are visible

`server/zone/zone.go:50-55` defines a zone as `ID`, `Name`, `SpawnX/Y/Z`. `Manager` (`:82-105`) holds a registry and a `slot -> zoneID` map. `KnownZone`, `AddZone`, `Get`, `Transfer` and `ZoneOf` are the whole API (`:107-199`). There is no per-player instance inside a zone.

The visibility is explicit:

- `apps2/mud/svpeers.go:25-35` — `SVPEERS` includes every other player with `o.zoneID == p.zoneID`.
- `apps2/mud/actor_view.go:36-42` — the actor view is built from `p.zoneID`; `server/actor` includes every hero in the zone.
- `apps2/mud/main.go:1372-1384` — `broadcastZoneNoLock` sends to every player in the zone.
- `apps2/mud/main.go:3815-3818` — `look` prints every other player in the zone.
- `apps2/mud/grounddrops.go:108` — ground drops are zone-scoped too.

Therefore **a shared `zoneID = 900` is a public room**, not a private plot. A player would see every other homesteader standing on their own farm grid, and `SVPEERS` would draw them. Hiding only the draw would still leak names/chat/positions through the other paths.

### 1.3 The zone manager can create the instance IDs

`zone.Manager.AddZone` registers a new zone at runtime (`server/zone/zone.go:107-115`). All 900s are free: the known ranges are starter zones `0..4` (`:72-80`), Owl zones `10..18`, dungeons `208..215` and rooms `300..499`, plus `200+` special zones. A pool of `900..999` is safe and easy to register at startup.

`zoneName` falls back to `Zone%d` for an unregistered ID (`apps2/mud/main.go:1041-1052`), so the instance must be registered with `Name: "Homestead"` or every room heading will say `Zone900`.

### 1.4 `cmdLook` assumes a mob registry exists

`apps2/mud/main.go:3797-3798`:

```go
reg := gw.mobRegs[p.zoneID]
mobList := reg.All()
```

A newly registered instance zone has no `gw.mobRegs[900+i]`, so `cmdLook` would panic the moment the player enters. This is a **required** VS0 fix, not a nice-to-have:

```go
reg := gw.mobRegs[p.zoneID]
var mobList []*mob.Mob
if reg != nil {
    mobList = reg.All()
}
```

or create `gw.mobRegs[id] = mob.New()` for every instance at startup. The nil guard is better because it fixes any future mobless zone too. `svMobsLine` already nil-checks (`apps2/mud/svmobs.go:165`), so the survival path is safe.

`cmdLook` also does `z, _ := gw.zoneMgr.Get(p.zoneID)` and dereferences `z.Name` (`:3773-3774`); the instance must be registered. It sends `zoneDesc[p.zoneID]` (`:3775`), which will be empty for a new ID. Either add a generic description or fill `zoneDesc` for the pool.

### 1.5 The client scene is driven by the MUD room title

This is the subtle part Google missed. The host does **not** build a scene from `SVFARM` or from a bare `SVZONE`:

- `stdlib/netkit/host/nk_host_survival.prn:388-409` — `surv-zone-sync!` watches `(nk_gfd_room_addr)|(nk_gfd_zone_addr)`. When the key changes, it calls `sp_zone(seed, side, biome)` and `surv-zone-name!`.
- `:1030-1044` — `SVZONE` from the MUD either places the hero in the current zone, or stores the arrival point and sets `surv-arr-pending`; it waits for the room text to rebuild.
- `:410-411` — if no new room arrives within 2.5 s, it places the hero anyway in the **current** scene.
- `stdlib/shankpit_survival/sv_zone.prn:29-36` — `sp_zone` only sets pending state; `sv-zone-apply!` rebuilds the scene (`:62-89`).

So `homestead` must do all of the following:

1. register the instance zone with `Name: "Homestead"`;
2. transfer the player there;
3. send `SVZONE` (via `svArrive`);
4. send a room heading `=== Homestead ===` (via `cmdLook`/`syncChatSession`) so the host sees a new `room|zone` key;
5. have the host map `homestead` to biome 14, or the room gets the “unknown” 255 and a seed-picked biome.

The room key includes the **zone ID**, so different instance IDs produce different seeds. To keep every plot visually identical, the host must pass a **fixed seed** for biome 14 instead of `surv-hash(room|zone)`:

```text
seed = (if (= biome 14) 9001 (surv-hash key))
```

Without that, every player’s Homestead has different tree/pond placement (there are no trees at density 0, but the ground tint still varies by seed in `sv-biome-floor`). The fixed seed makes “same template, private state” true.

### 1.6 Biome 14 does not exist yet

`stdlib/shankpit_survival/sv_biome.prn:9-10` names 1..13. `sv-biome-floor` has a `case` through 12 and a default dark `(70,66,72)` (`:23-36`); `sv-biome-sky-*` have no 14 (`:42-47`); `sv-biome-density` defaults to 0 (`:50-52`); `surv-biome-of` has no `homestead` case (`:360-375`).

Biome 14 needs:

- a green, slightly warm floor (for example `(126, 156, 92)`), a soft sky top/mid/horizon, and **density 0** (no trees; the farm and cottage are the scene);
- `surv-biome-of` case `(surv-has? z "homestead") 14`;
- no city blocks: `sv-city-init!` only builds blocks when `(not (sv-meadow?))` (`sv_city.prn:96-102`), and biome 14 is `sv-meadow?` true (`sv_city.prn:25`), so it already skips the city. Add `svfr-build!` for the cottage/fence.

### 1.7 The box budget is 127 static boxes, not 127 total draws

`sv_city.prn:27-38`:

```text
sv-city-max-boxes = 127
sv-push-box! -> map-set-box! while n < 127
```

`sp_view.prn:93-95` draws every map box, then calls `mod-draw-world!`. Dynamic props are drawn after the map and never enter the map:

- `sv_mod.prn:410-446` — guns and chests are `draw-aabb!` calls, not `map-set-box!`.
- `sv_trees.prn:167-170` — trees are map boxes, and `sv-trees-grow!` reserves `sv-box-reserve` (`:60`).
- `sv_crystal.prn:185-187`, `sv_drops.prn:56-60`, `sv_spellfx.prn` — all dynamic.

So the farm’s soil pads, water channels and crops **do not** consume the 127 static boxes. The cottage, fence and well should be static boxes (collision and the box budget), and they are few (roughly 8–10). The catch is draw cost: `draw-aabb!` is a software rasterizer (`sp_3d.prn:283-291`), and every face is filled. A full 12×12 farm is 144 soil quads plus up to 288 crop boxes. That is the number to measure before choosing 16×16.

### 1.8 The request ring is integers only

`sv_ui.prn:120-125` writes `kind`, `arg`, `target key`, `extra` into an 8-slot ring. `nk_host_svui.prn:416-441` drains it into commands. There is no string payload.

The farm UI therefore cannot call `gfd-command!` directly. It must write:

- action (till/plant/water/harvest/harvest all);
- tile index;
- optional bag index for a seed or crystal.

The host maps the tile index to `A1` and the bag index to the item ID, then sends the text command. This is the same pattern the crafting report uses for `craft <recipe-id>`.

### 1.9 There are no seed or crop items

`data/items.json` has 860 items; a name search finds no Rye, Wild Berry, Sage, Popoto, Wheat, or seeds. `data/recipes.json` has no recipe using them. `npcVendorCatalog` (`apps2/mud/main.go:314-...`) stocks crystals, flour, rice, salt, water and greens, but no seeds.

VS0 can be built with placeholder crop IDs and no items, but the loop is not playable until content exists. VS2 adds:

- four seed items and four produce items (or existing-item mappings where sensible);
- seed stock at the Quartermaster/Guildmaster (the `zz_craft_content_gen.go` append pattern, `:13-41`);
- optional seed drops in `data/mob_drops.json`;
- optional cooking recipes using the produce.

### 1.10 Persistence has no farm endpoint

`server/idunaclient` has character, home, job, gold, items, materials, skills, equipment and hats endpoints (`idunaclient.go:27-...`), but no farm/grid endpoint. There is a local append-only material ledger at `var/material-ledger.jsonl` (`apps2/mud/provenance.go:29-48`) and a cache directory pattern.

For VS0, use a **local JSON store** at `var/farms/<characterID>.json`, atomic write via temp+rename, keyed by `gw.charIDBySlot[p.slot]` with a sanitized fallback to `p.name`. That matches the ledger’s “local file, loud on failure, never block the world” behavior. IDUNA persistence is a later migration, not a VS1 blocker. The file must include the overworld return point so a logout inside the Homestead does not strand the character.

---

## 2. Data model and hydration (`server/gather/farming.go`)

### 2.1 Grid size

Use **12×12 = 144 tiles** for v1.

- A 12×12 plot at 2.0 SURVIVAL units per tile is 24×24 units, small enough that the whole farm is visible and walkable, and large enough for four 4×4 beds with paths.
- 16×16 = 256 tiles fits the same 1 KB table (4 bytes per tile), but doubles the worst-case dynamic draw count. The table is sized for 16×16 so the design can grow without moving the address; the v1 renderer draws 12×12.
- Coordinates are `A1..L12`: row `A..L`, column `1..12`. A 16×16 future uses `A1..P16`.

```go
const (
    FarmW = 12
    FarmH = 12
    FarmTiles = FarmW * FarmH
    FarmMaxW = 16
    FarmMaxH = 16
)
```

### 2.2 Tile states

Stored state is only what the player has done to the ground:

```go
const (
    TileGrass  uint8 = 0
    TileSoil   uint8 = 1
    TileWater  uint8 = 3
)
```

`TileHydrated = 2` is **derived** for serialization and display; it is not stored. This avoids a wet/dry state that drifts from the water map and the manual watering timestamp.

### 2.3 Tile and grid structs

```go
type FarmTile struct {
    State      uint8   `json:"state"`       // 0 grass, 1 soil, 3 water
    CropID     uint8   `json:"crop,omitempty"`
    PlantedAt  int64   `json:"planted,omitempty"`   // Unix seconds
    WateredAt  int64   `json:"watered,omitempty"`   // Unix seconds; 0 = never
    Growth     float64 `json:"growth,omitempty"`    // accumulated growth-seconds
    LastGrowth int64   `json:"last_growth,omitempty"`
    CrystalFed uint8   `json:"fed,omitempty"`       // 0 none, 1 earth, 2 water
}

type FarmGrid struct {
    Version   int        `json:"version"`
    W, H      int        `json:"w"`
    Tiles     []FarmTile `json:"tiles"` // len W*H, row-major (A1, A2, ...)
    ActiveSeed string    `json:"active_seed,omitempty"`
    ActiveCrop uint8     `json:"active_crop,omitempty"`
    Seq       int32      `json:"seq"`
    UpdatedAt int64      `json:"updated_at"`

    ReturnZone int     `json:"return_zone"`
    ReturnX    float64 `json:"return_x"`
    ReturnY    float64 `json:"return_y"`
    ReturnZ    float64 `json:"return_z"`
}
```

`Growth` is the key design choice. Google’s “calculate from `PlantedAt`” works only if the growth rate never changes. It does change: a dry crop becomes hydrated when the player digs a channel or waters it, and the 1.5× rate should apply from that moment, not retroactively to all elapsed time. Accumulating growth-seconds solves that with no offline tick:

```go
func farmAdvance(g *FarmGrid, i int, now int64) {
    t := &g.Tiles[i]
    if t.CropID == 0 || t.State == TileWater {
        return
    }
    if t.LastGrowth == 0 {
        t.LastGrowth = t.PlantedAt
        if t.LastGrowth == 0 {
            t.LastGrowth = now // malformed saved tile: start the clock, do not grant free growth
        }
    }
    dt := now - t.LastGrowth
    if dt <= 0 {
        return
    }
    rate := 1.0
    if farmHydrated(g, i, now) {
        rate = 1.5
    }
    t.Growth += float64(dt) * rate
    t.LastGrowth = now
}
```

This is called lazily on `garden`, `harvest`, `plant`/`water`/`feed`, and each `SVFARM` serialization. There is no server tick that iterates offline farms, and no withering.

### 2.4 Growth stages

```go
type CropDef struct {
    ID          uint8
    ItemID      string  // harvested item
    SeedID      string  // planted item
    Name        string
    GrowSeconds float64 // dry, stage 1 -> stage 3
    Yield       int
    HQItemID    string
    Color       int32
}

func farmStage(t FarmTile, crop CropDef) uint8 {
    if t.CropID == 0 {
        return 0
    }
    if crop.GrowSeconds <= 0 {
        return 3
    }
    f := t.Growth / crop.GrowSeconds
    switch {
    case f >= 1.0:
        return 3 // ready
    case f >= 2.0/3.0:
        return 2 // blooming
    case f >= 1.0/3.0:
        return 1 // sprout
    default:
        return 0 // seeded
    }
}
```

- At 1.0× dry, a 600 s crop is ready in 10 minutes.
- At 1.5× hydrated, the same crop is ready in about 6m40s.
- A weekend away is fine: `Growth` stays where it was; the next inspection advances it, and it can only reach stage 3.

### 2.5 Hydration: Minecraft’s Chebyshev radius

```go
func farmHydrated(g *FarmGrid, i int, now int64) bool {
    t := g.Tiles[i]
    if t.State == TileWater {
        return false
    }
    if t.WateredAt > 0 && now-t.WateredAt < 600 {
        return true // a watering can lasts 10 minutes
    }
    x, z := i%g.W, i/g.W
    for j, o := range g.Tiles {
        if o.State != TileWater {
            continue
        }
        ox, oz := j%g.W, j/g.W
        dx, dz := abs(x-ox), abs(z-oz)
        if max(dx, dz) <= 4 {
            return true
        }
    }
    return false
}
```

This is the `max(|dx|, |dz|) <= 4` rule, not Euclidean. It is intentional: a 4×4 bed with one water tile at a corner hydrates the other 15 tiles (max distance 3), and a 9×9 square around a center water tile is wet.

Rules:

- **Water channel** (`TileWater`) is permanent hydration. Digging one is a real layout decision.
- **Watering can** sets `WateredAt = now`; it hydrates for 10 minutes, even with no channel. This makes the `water` command useful before the player has carved a channel.
- **Dry soil grows at 1.0× and never withers.** No punishment for a weekend.
- **Hydrated soil grows at 1.5×.** Do not promise 2.0× unless crystal feeding also speeds growth; the founder asked for a cozy bonus, not a treadmill.

The `garden` ASCII and the `SVFARM` state byte both show the derived wet state (`2`), so the player and the client agree.

### 2.6 Till, water, plant, harvest state transitions

```text
grass --till--> soil (dry)
grass --dig water--> water
soil --water--> soil (WateredAt=now)
soil --plant seed--> soil + CropID, PlantedAt=now, Growth=0, LastGrowth=now
crop --feed earth/water crystal--> CrystalFed=1/2
crop stage 3 --harvest--> soil (dry), crop fields cleared
water --fill in?--> not in v1; channels are dug, not removed
```

- `till` on grass only; tilling soil/water is an error.
- `dig water` on grass only; it costs one `spring-water` (or a future bucket) to avoid free infinite water. If the founder wants free channels, remove the cost later.
- `plant` on soil with `CropID == 0`; consumes one seed.
- `water` on soil with or without a crop; sets `WateredAt`; no item cost.
- `feed` on a planted crop; consumes one Earth or Water Crystal; one feed per planting.
- `harvest` only at stage 3; returns the tile to dry soil (not grass), so the player can replant without tilling again.

### 2.7 Crystal feeding

FFXI’s gardening touch, kept simple:

| Crystal | Effect |
|---|---|
| `earth-crystal` | +1 base yield; harvest is sturdier |
| `water-crystal` | +25% HQ chance; if no HQ item exists, +1 yield |

- Earth is the “more stuff” choice; Water is the “better stuff” choice.
- One crystal per planting. Feeding a second time says “This crop has already been fed.”
- The crystal is consumed immediately; a break/failure does not exist here, so no refunds.
- The bonus is applied at harvest and then cleared.

### 2.8 Harvest

```go
func farmHarvest(p *player, g *FarmGrid, i int, now int64) (itemID string, qty int, hq bool) {
    t := &g.Tiles[i]
    crop := farmCrop(t.CropID)
    if crop.ID == 0 || farmStage(*t, crop) != 3 {
        return "", 0, false
    }
    qty = crop.Yield
    if qty < 1 { qty = 1 }
    itemID = crop.ItemID
    if t.CrystalFed == 1 {
        qty++
    }
    if t.CrystalFed == 2 && crop.HQItemID != "" && gw.rng.Float64() < 0.25 {
        itemID = crop.HQItemID
        hq = true
    }
    p.inventory[itemID] += qty
    noteGain(p, itemID, qty, lineage.Harvest, "Homestead", crop.Name)
    t.CropID = 0
    t.PlantedAt = 0
    t.WateredAt = 0
    t.Growth = 0
    t.LastGrowth = 0
    t.CrystalFed = 0
    t.State = TileSoil
    g.Seq++
    g.UpdatedAt = now
    return itemID, qty, hq
}
```

`noteGain` is the existing material-ledger hook (`apps2/mud/provenance.go:60-67`); farming must use it or the provenance view will call the harvest “untracked”.

`harvest all` loops all `W*H` tiles, calls `farmHarvest` on each stage-3 tile, aggregates `map[itemID]int`, and sends one summary. It must not print one line per tile (a full farm would spam the chat).

### 2.9 Crop content (VS2)

Minimal starter set:

| Crop ID | Seed | Produce | Grow | Yield | Notes |
|---:|---|---|---:|---:|---|
| 1 | `rye-seed` | `rye` | 600 s | 2 | cooking flour |
| 2 | `wild-berry-seed` | `wild-berry` | 900 s | 2 | cooking / alchemy |
| 3 | `sage-seed` | `sage` | 1200 s | 1 | alchemy |
| 4 | `popoto-seed` | `popoto` | 1500 s | 3 | cooking |

- Add the eight items to `data/items.json`; material stack size 99, seed stack size 99.
- Add seeds to `npcVendorCatalog["quartermaster"]` and `["guildmaster"]` using the append pattern in `apps2/mud/zz_craft_content_gen.go:13-41`.
- Add optional seed drops to `data/mob_drops.json` for Meadow worms/rats.
- Add 2–4 cooking recipes using `rye`, `wild-berry`, `popoto` if the produce is to feed the existing crafting loop. This is content, not engine work; VS2 can ship seeds/produce first and recipes second.

The client needs names and colors for the crop IDs. `SVFARM` carries a small legend (`1=Rye,2=Wild Berry,...`) and the host writes it into a 16×24 crop-name table. The wasm never needs a hard-coded crop list.

### 2.10 Persistence and the return point

`FarmGrid` is JSON, one file per character:

```text
var/farms/<characterID>.json
```

- Load on first entry; create a default 12×12 grass grid if absent.
- Save after every mutation, with a 1 s debounce to avoid writing on every `till` in a `harvest all`.
- Save on `leave` and on disconnect.
- Atomic write: temp file + `os.Rename`; a crash should leave the old file, not a half JSON.
- Sanitize the filename; prefer `gw.charIDBySlot[p.slot]` (`apps2/mud/main.go:3114`), fallback to a sanitized `p.name`.
- The grid stores `ReturnZone/X/Y/Z`. If a player logs out inside the Homestead and logs back in, they can still `leave`; if the return zone is missing or the character is KO’d, `leave` falls back to zone 0’s spawn.
- If the file cannot be read, log and start a fresh grid (like the ledger’s “in memory only” fallback); do not block login.

IDUNA migration later: add `GET/PUT /api/v1/characters/:id/farm` or a `farm_grid` JSON column. The local file is deliberately the VS0 shape so the migration is a store swap, not a model change.

---

## 3. Instanced zones: one character, one plot

### 3.1 The pool

Use `900..999` (100 concurrent Homesteads), registered at startup:

```go
const (
    homesteadBase = 900
    homesteadMax  = 100
)

for i := 0; i < homesteadMax; i++ {
    _ = gw.zoneMgr.AddZone(&zone.Zone{
        ID: homesteadBase + i,
        Name: "Homestead",
        SpawnX: 0, SpawnY: 2, SpawnZ: -1.6, // GFD units: (0, -16) SURVIVAL, inside the south fence
    })
}
```

All 100 share the same display name and the same client template. The zone ID is only an isolation handle.

Why not one shared `900`:

- `SVPEERS` and `SVACTORS` would include every homesteader.
- `broadcastZoneNoLock` would leak chat.
- `look` would list other players.
- Ground drops and combat broadcasts would be shared.
- Filtering every one of those paths by an `instanceID` is more code and easier to miss than giving each player a distinct zone ID. The existing zone comparisons then do the isolation for free.

### 3.2 Allocation

```go
func homesteadAllocZone(p *player) (int, bool) {
    used := map[int]bool{}
    for _, o := range gw.players {
        if o != p && o.zoneID >= homesteadBase && o.zoneID < homesteadBase+homesteadMax {
            used[o.zoneID] = true
        }
    }
    for id := homesteadBase; id < homesteadBase+homesteadMax; id++ {
        if !used[id] {
            return id, true
        }
    }
    return 0, false
}
```

- The farm grid is keyed by character, not zone ID.
- A player already in a homestead zone is returned to it rather than allocated a second.
- All 100 busy: “Every Homestead is occupied right now; try again in a moment.” This is a soft cap, not a queue.
- No `RemoveZone` is needed. A zone ID is reusable after the player leaves; `gw.mobRegs` is never created for it, so there is no stale registry.

### 3.3 Entering

```text
homestead:
  if KO or in combat: refuse
  if already in a homestead zone: show garden
  load FarmGrid for character
  save ReturnZone/X/Y/Z from p.pos (only if the current zone is not a homestead)
  id, ok := homesteadAllocZone(p)
  transferZone(p, id)
  p.zoneID = id
  p.pos = {0, 2, -1.6} // GFD units; SVZONE converts to (0, -16)
  syncChatSession(p)
  svArrive(p)
  cmdLook(p)          // "=== Homestead ===" -> host rebuilds the scene
  farmSend(p, true)   // SVFARM
```

`cmdLook` must be called after `svArrive`, matching `cmdGo`’s order (`apps2/mud/main.go:3858-3862`). The room heading is what makes the host rebuild. `svArrive` sends `SVZONE`, `SVMOBS` (empty), drops (empty), peers (empty), actors (self only).

`homestead` from inside the instance is a no-op / `garden`.

### 3.4 Leaving

```text
leave:
  only in a homestead zone
  save FarmGrid
  zone := g.ReturnZone (validate against zoneMgr; else 0)
  pos  := g.ReturnX/Y/Z  (clamp to zone spawn if invalid)
  transferZone(p, zone)
  p.zoneID = zone
  p.pos = pos
  syncChatSession(p)
  svArrive(p)
  cmdLook(p)
```

- The return point is saved in the FarmGrid, not in a process-global map, so it survives a restart.
- If the player logged out in the Homestead and logs in there, the zone is already a homestead zone; `leave` uses the persisted return point.
- The fence is solid in v1, so the only exit is the `leave` command. A later convenience gate would need a fence gap and an F trigger; do not leave a gap in v1, or the player can wander the empty field outside the plot.
- `home` still works as the Home Point command and is not overloaded.

### 3.5 No mobs

- Do not create `gw.mobRegs[id]`; `svMobsLine` returns `SVMOBS <zone> ` (empty).
- `cmdLook` nil guard prevents the panic.
- `svBroadcastMobs` iterates players and sends the empty line; the HUD’s MOBS/KILLS/LEFT counters go quiet because the table is empty (`sv_srvmob.prn`).
- No NM spawns, no loot pools, no weather effects on crops. The instance is safe.
- `svNearLine` returns no exits (`exits[id]` missing), so `surv-near-from-exits!` sets all four edges to walls. The hero cannot walk out; `leave` is the exit.

### 3.6 Client template

- `surv-biome-of` maps `homestead` to 14.
- `sv_biome.prn` adds 14 floor/sky/density 0.
- `sv-zone-sync!` passes seed `9001` for biome 14.
- `sv-city-init!` calls `svfr-build!` after the floor slab when biome 14.
- `svfr-build!` pushes ~7–8 static boxes: cottage body/roof, well, and four solid fence sides.
- The farm draws dynamically; no farm tile is a map box.

The result: every player sees the same 24×24 plot, cottage and fence; the tile states and crops are theirs alone.

---

## 4. MUD text commands (`apps2/mud/farm_mud.go`)

All commands are executed on the Go server and are the source of truth. The GUI uses the same commands through the host.

### 4.1 Command table

| Command | Behavior |
|---|---|
| `homestead` / `garden enter` | Load the character’s plot, allocate an instance, transfer, send `SVFARM`. |
| `leave` | Save and return to the overworld point. |
| `garden` / `farm` | Print the 12×12 ASCII grid and a ready-harvest summary. |
| `till <coord>` | Grass -> dry soil. |
| `dig water <coord>` | Grass -> water channel; costs 1 `spring-water` in v0. |
| `plant <coord> [seed]` | Plant a seed; without `seed`, use `ActiveSeed`. |
| `water <coord>` | Set `WateredAt = now`; 10-minute wet bonus. |
| `feed <coord> <earth-crystal|water-crystal>` | One crystal per planting; yield/HQ bonus. |
| `harvest <coord>` | Harvest one ready tile. |
| `harvest` | Harvest the tile under the hero. |
| `harvest all` | Harvest every ready tile; one summary. |
| `selectseed <seed>` | Set the active seed for `plant <coord>` and F. |
| `farm help` | Short usage. |

`leave` and `garden` are new top-level words; none of these names collide with the current command switch (no `case "leave"`, `"garden"`, `"till"`, `"plant"`, `"water"`, `"harvest"`, `"feed"`, or `"homestead"` exists today).

### 4.2 Coordinate parsing

```go
func parseFarmCoord(s string, w, h int) (int, bool) {
    s = strings.ToUpper(strings.TrimSpace(s))
    if len(s) < 2 { return 0, false }
    row := int(s[0] - 'A')
    col, err := strconv.Atoi(s[1:])
    if err != nil || row < 0 || row >= h || col < 1 || col > w {
        return 0, false
    }
    return row*w + (col - 1), true
}
```

- `A1` = row A, column 1, index 0.
- `L12` = index 143.
- The same function powers `till`, `plant`, `water`, `feed`, `harvest`, and `garden`’s headers.
- A future 16×16 accepts `A1..P16` without changing the interface.

### 4.3 `garden` output

```text
=== Homestead (12 x 12) ===
    1 2 3 4 5 6 7 8 9 10 11 12
 A  . . . . . . . . . . . .
 B  . . ~ = = . . . . . . .
 C  . . ~ = = . . . . . . .
 D  . . . . . . . . . . . .
 ...
Legend: ~ water   . dry soil   = hydrated   , seeded   s growing   * ready
Ready: B4 Rye, C5 Wild Berry
```

- Row letters `A..L`; column numbers `1..12`.
- `~` water, `.` dry soil, `=` hydrated soil, `,` seeded, `s` sprout/blooming, `*` ready.
- A crystal-fed crop can be shown as `*!` or `s!`; keep it simple, but the legend should say `! = crystal-fed`.
- The ready summary lists coordinates and crop names. If none, “Nothing is ready yet.”
- `garden` calls `farmAdvance` on every planted tile first, so stages are current without a server tick.

### 4.4 `homestead` / `leave` state

- Refuse `homestead` if `p.homePoint.IsKO` or `p.combat.TargetMobID != ""`; escaping combat by entering a safe instance would be exploitable.
- Refuse `leave` outside a homestead zone: “You are not in a Homestead.”
- `homestead` while already in one: print `garden` instead of allocating another.
- `leave` when the return zone was removed: zone 0 spawn, with a message.
- `syncChatSession` and `cmdLook` must run; otherwise the client’s room/scene stays on the old zone.

### 4.5 `plant` and the active seed

- `plant A1 rye-seed`: validate the seed is a seed item and the player has it; consume 1; set `ActiveSeed`/`ActiveCrop`.
- `plant A1`: use `ActiveSeed`; if empty, “Choose a seed first: `selectseed rye-seed` or `plant A1 rye-seed`.”
- A seed item is identified by an explicit `SeedID` in the crop table, not a name suffix, so future seed names can be irregular. The client can still filter the bag by the crop legend’s seed IDs for the picker.
- Planting on a crop, water, or grass is an error with the actual state named.

### 4.6 `water` and `feed`

- `water <coord>` works on soil, planted or empty; sets `WateredAt`; no item cost; prints “You water the soil. It will stay damp for ten minutes.”
- `feed <coord> earth-crystal` / `water-crystal`: only on a planted crop; consumes one; sets `CrystalFed`; prints the bonus.
- `feed` on an already-fed crop: “This crop has already been fed.”
- `feed` with any other crystal: “Only an Earth or Water Crystal feeds a crop.”

### 4.7 `harvest` and `harvest all`

- `harvest` with no coordinate uses `farmTileAt(p.pos)`; if the hero is not standing on a planted tile, print the coordinate usage.
- `harvest all` iterates ready tiles in row-major order, harvests each, aggregates, and prints one summary:

```text
You harvest 7 crops: 3x Rye, 2x Wild Berry, 2x Popoto.
```

- HQ lines can be appended: `1x Wild Berry (HQ)`.
- Each harvested item goes through `noteGain` (ledger) and `p.inventory`.
- A harvest of zero ready tiles prints “Nothing is ready yet.”
- There is no farming skill in v1. If the founder wants skill-ups, add `p.farmingSkill` and persist it with the existing skills endpoint; do not half-wire it in VS0.

### 4.8 Command registration

Add cases next to `craft`/`recipes` in `apps2/mud/main.go:3159-3173`:

```go
case "homestead", "garden":
    cmdFarm(p, args) // "garden" alone prints; "garden enter" enters
case "leave":
    cmdLeaveHomestead(p)
case "till":
    cmdTill(p, args)
case "dig":
    cmdDig(p, args) // dig water <coord>
case "plant":
    cmdPlant(p, args)
case "water":
    cmdWater(p, args)
case "feed":
    cmdFeed(p, args)
case "harvest":
    cmdHarvest(p, args)
case "selectseed":
    cmdSelectSeed(p, args)
```

A single `cmdFarm` dispatcher with a verb table is cleaner than eight independent switches, but the important part is that each command validates the instance and the coordinate before touching `FarmGrid`.

---

## 5. `SVFARM`: the wire and the table

### 5.1 One line, 3 base36 characters per tile

```text
SVFARM <zone> <seq> <w> <h> <active_crop> <legend> <tiles>
```

Example:

```text
SVFARM 900 12 12 12 1 1=Rye,2=Wild+Berry,3=Sage,4=Popoto 00a00a00a...
```

- `zone`: the instance zone ID; the client uses it to reject a snapshot after leaving.
- `seq`: a per-character snapshot counter; the host writes it into the table header.
- `w`, `h`: 12 and 12 for v1; the table supports 16.
- `active_crop`: the crop ID of `ActiveSeed` (0 if none), for the F prompt.
- `legend`: `id=Name` pairs separated by commas; names replace spaces with `+` and contain no commas. `-` means “keep the previous legend.”
- `tiles`: exactly `w*h` groups of 3 base36 characters, row-major. No separators.

Tile value (15 used bits, bit 15 always 0):

```text
bits 0..1   state: 0 grass, 1 dry soil, 2 hydrated soil, 3 water
bits 2..7   crop ID: 0..63
bits 8..9   stage: 0 seeded, 1 sprout, 2 blooming, 3 ready
bits 10..14 flags: 1 watered, 2 earth-fed, 4 water-fed, 8 reserved, 16 reserved
bit 15      reserved, must be 0
```

Why 3 base36 chars:

- 2 chars = 1,296 values; the state + crop + stage already needs 10 bits, and flags push it past that.
- 3 base36 chars = 46,655 values. With 15 used bits the maximum tile value is 32,767, so every legal value fits; a full 16-bit field would not.
- 12×12 = 432 chars; 16×16 = 768 chars. With the prefix and legend, both fit the 1,023-byte client line; no chunking, no reassembly state.
- Go: `fmt.Sprintf("%03s", strconv.FormatInt(int64(v), 36))` after zero-padding; JavaScript: `parseInt(group, 36)`.

The line is sent:

- on entry (`homestead`) — force;
- after every mutation (`till`, `dig water`, `plant`, `water`, `feed`, `harvest`, `selectseed`);
- every 5 seconds while the player is in a homestead zone, so a stage change is visible even if the player stands still;
- never to a text-only player (`p.svSync` false).

`SVFARM` is not a tick of the farm simulation. It is a serialization of the current lazy state. The 5-second heartbeat is one line of ~500 bytes; it is cheap and keeps the visuals honest.

### 5.2 Table address and layout

Use `sv-base + 110656`, immediately after `SVACTORS`:

```text
sv-base                  = 524288
SVACTORS                 = 98304 .. 110655  (64 + 128*96)
SVFARM                   = 110656
  header                 = 16 bytes
  tiles                  = 256 * 4 = 1024 bytes   (16x16 capacity)
  crop names             = 16 * 24 = 384 bytes
  end                    = 112080
SVCRAFT (planned)        = 114688 .. 127040
```

This avoids the proposed `SVCRAFT` block (`GFD_CRAFTING_INTERFACE_REPORT.md`) and leaves 2.6 KB before it. If `SVCRAFT` is never built, the gap is still free.

Header:

| Offset | Type | Meaning |
|---|---|---|
| `+0` | `I32` | `seq` from `SVFARM` |
| `+4` | `I32` | `w` (12) |
| `+8` | `I32` | `h` (12) |
| `+12` | `I32` | `active_crop` (0..63) |
| `+16 + 4*i` | 4 × `U8` | `state`, `crop`, `stage`, `flags` |
| `+1040 + 24*(id-1)` | `char[24]` | crop display name, id 1..16 |

Why this address, not `122880`:

- `122880` is inside the proposed `SVCRAFT` 64×192 table (`114688..127040`). Two features writing the same bytes is a silent corruption.
- `110656` is the first byte after `SVACTORS`, verified from `sv_actors.prn:15-26` (`64 + 128*96 = 12352`; `98304 + 12352 = 110656`).
- 1,424 bytes fit in the 4,032-byte gap before `114688`.

### 5.3 Host parser and writer

Add `svfr-on-svfarm!` next to `surv-on-svactors!` in `stdlib/netkit/host/nk_host_survival.prn`:

```text
parse: SVFARM <zone> <seq> <w> <h> <active> <legend> <tiles>
  if zone != surv-srv-zone: ignore
  clamp w/h to 16
  for i in 0..w*h-1:
     v = parseInt(tiles.slice(i*3, i*3+3), 36)
     state = v & 3
     crop  = (v >> 2) & 63
     stage = (v >> 8) & 3
     flags = (v >> 10) & 31
     e = tab + 16 + i*4
     setUint8(e, state); setUint8(e+1, crop); setUint8(e+2, stage); setUint8(e+3, flags)
  write w/h/active
  if legend != "-": parse id=Name pairs; write names at tab+1040+24*(id-1)
  write seq last
```

`svfr-reset!` when the server zone actually changes:

```text
setInt32(tab+0, 0)   // no snapshot
setInt32(tab+4, 0)
setInt32(tab+8, 0)
```

- In `surv-on-svzone!`, compare `zone` with the previous `surv-srv-zone`; reset only when it differs. A same-zone respawn must not blank the farm for the 5 s until the next heartbeat.
- In `surv-zone-sync!`, reset on a new `room|zone` key as a second guard; the `SVFARM` that follows `cmdLook` fills it again.
- `svfr-draw!` checks `biome == 14 && w > 0` before drawing, so leaving the Homestead clears the farm immediately rather than drawing the old grid in the Meadow.

### 5.4 Client accessors

```text
(defn svfr-tab [] : I32 (+ (sv-base) 110656))
(defn svfr-w [] : I32 (clamp-i (load32 (+ (svfr-tab) 4)) 0 16))
(defn svfr-h [] : I32 (clamp-i (load32 (+ (svfr-tab) 8)) 0 16))
(defn svfr-active [] : I32 (load32 (+ (svfr-tab) 12)))
(defn svfr-tile [(i : I32)] : I32 (+ (svfr-tab) 16 (* i 4)))
(defn svfr-state [(i : I32)] : I32 (load8 (svfr-tile i)))
(defn svfr-crop [(i : I32)] : I32 (load8 (+ (svfr-tile i) 1)))
(defn svfr-stage [(i : I32)] : I32 (load8 (+ (svfr-tile i) 2)))
(defn svfr-flags [(i : I32)] : I32 (load8 (+ (svfr-tile i) 3)))
(defn svfr-crop-name [(id : I32)] : I32 (+ (svfr-tab) (+ 1040 (* 24 (- id 1)))))
```

The client never parses `SVFARM`; the host does. The wasm only reads bytes.

---

## 6. Rendering (`sv_farm.prn`)

### 6.1 Module and build order

Add `stdlib/shankpit_survival/sv_farm.prn` to `stdlib/shankpit_survival/MODULES` after `sv_ui.prn`:

```text
stdlib/shankpit_survival/sv_ui.prn
stdlib/shankpit_survival/sv_farm.prn
```

It uses `sv-base`, `panel`, `fill-rect-a`, `draw-text`, `draw-text-at`, `svu-req!`, `svu-scratch`, and `svm-on?`. Forward references from `sv_city.prn` (loaded earlier) to `svfr-build!` are already the established pattern (`sv_city.prn:95` calls `svtn-build!` from `sv_town.prn`, loaded later).

Hooks:

- `mod-tick!` (`sv_mod.prn:376-397`) -> `(svfr-tick!)`;
- `mod-cmd!` (`sv_camera.prn:316-324`) -> `(svfr-cmd!)` after `svu-cmd!`;
- `mod-hud!` (`sv_mod.prn:448-457`) -> `(svfr-hud!)` after `svu-hud!`;
- `sv-draw-world!` (`sv_mod.prn:413-446`) -> `(svfr-draw!)` after `svp-draw!` and before `sva-draw!`, so soil and crops sit under the heroes and mobs.

### 6.2 World layout

The farm is a fixed local template, independent of zone ID:

```text
tile size       = 2.0 SURVIVAL units
tile center x   = -11 + 2*i   (i = 0..11)
tile center z   = -11 + 2*j   (j = 0..11)
plot edge       = -12 .. +12
hero spawn      = (0, -16) SURVIVAL = (0, -1.6) GFD
cottage         = north, around z = +15
fence           = solid at x/z = +/-18 (no gate in v1)
```

The server’s `p.pos` is in GFD units. Convert with the existing `gfdToSV` (`apps2/mud/svmobs.go:37-38`) to find a tile:

```go
func farmTileAt(p *player) (int, bool) {
    sx := gfdToSV(p.pos.X)
    sz := gfdToSV(p.pos.Z)
    col := int(math.Floor((sx + 12.0) / 2.0))
    row := int(math.Floor((sz + 12.0) / 2.0))
    if col < 0 || col >= FarmW || row < 0 || row >= FarmH {
        return 0, false
    }
    return row*FarmW + col, true
}
```

The client uses the same constants; no per-zone origin is sent.

### 6.3 Static home build

`svfr-build!` runs from `sv-city-init!` when biome 14:

```text
floor slab is already slot 0 (sv_city.prn:88)
cottage body: (0, 2.5, 15) 10 x 5 x 6
cottage roof: (0, 5.2, 15) 11 x 0.6 x 7
well:         (-7, 0.6, 13) 2 x 1.2 x 2
fence north:  (0, 0.8, 18) 36 x 1.6 x 0.4
fence east:   (18, 0.8, 0) 0.4 x 1.6 x 36
fence west:   (-18, 0.8, 0) 0.4 x 1.6 x 36
fence south:  (0, 0.8, -18) 36 x 1.6 x 0.4
```

That is 7 boxes, well under the 127 budget. There is no gate gap in v1: the hero spawns inside at `z = -16`, and `leave` is the exit command. The fence is collision, not decoration; `map-set-box!` via `sv-push-box!` gives it collision and a color. The cottage/well block movement too.

Do **not** put a static box on any farm tile. The hero must be able to walk over the plot; the soil pads are visual only.

### 6.4 The draw pass

```text
(defn svfr-draw! [] : Unit
  (when (and (= (sv-biome) 14) (> (svfr-w) 0))
    (dotimes [j (svfr-h)]
      (dotimes [i (svfr-w)]
        (let [k (+ (* j (svfr-w)) i)
              x (+ -11.0 (* 2.0 (f32 i)))
              z (+ -11.0 (* 2.0 (f32 j)))
              state (svfr-state k)]
          (cond
            (= state 0) unit                         ; grass: the floor shows
            (= state 3) (do
                          (draw-aabb! x 0.04 z 1.9 0.08 1.9 (svfr-water-color) 2)
                          (draw-aabb! x 0.09 z 1.6 0.02 1.6 (svfr-shimmer-color) 2))
            :else (do
                    (draw-aabb! x 0.03 z 1.9 0.06 1.9
                                (if (= state 2) (svfr-wet-soil) (svfr-dry-soil)) 1)
                    (svfr-draw-crop! k x z))))))))
```

The exact x/z sign convention must match `farmTileAt`; the report uses `x = -11 + 2*i`, `z = -11 + 2*j`, row-major `A1` at `(-11,-11)`. The code sketch uses the same formula. This is a real test case: stand on `A1`, the client must highlight `A1`, and `till A1` must change that tile.

### 6.5 Crop boxes

| Stage | Boxes | Dimensions | Color |
|---|---|---|---|
| 0 seeded | 1 | 0.35 × 0.18 × 0.35 | dark green |
| 1 sprout | 1 stem + 1 leaf | 0.45 × 0.8 × 0.45; 0.8 × 0.12 × 0.5 | green |
| 2 blooming | 1 stem + 1 cap | 0.55 × 1.2 × 0.55; 0.75 × 0.25 × 0.75 | crop color |
| 3 ready | 1 stem + 1 fruit | 0.65 × 1.6 × 0.65; 0.9 × 0.4 × 0.9 | crop color, bright |

- Stage 3 gets a tiny bob or shimmer: `(+ 0.08 (* 0.03 (sinf ...)))`; do not animate every tile heavily.
- Crop color comes from `svfr-crop-color(id)`, a small switch on the legend IDs; no item table needed.
- Water shimmer: one thin box with a color keyed by `(mod (+ (g-ticker) k) 32)`; subtle.
- Crystal-fed: a small colored cube at the base (earth brown / water blue), or tint the fruit; one extra box only when fed.

Worst case at 12×12: 144 pads + 144 stems + 144 caps = 432 boxes if every tile is planted and ready. That is the performance risk. Mitigations:

- only draw soil pads for non-grass tiles (a new farm has few);
- only draw one crop box for stages 0/1, two for 2/3;
- skip tiles outside a camera-distance check (the farm is only 24 units, but the camera may be zoomed);
- merge adjacent water tiles into one pad? Water is rare and layout-dependent; merge only identical adjacent soil? It complicates state colors; defer.
- If 432 is too slow, draw crops at stage 2/3 only when `sv-near?` and use a single box per crop. The table and wire do not change.

Do not claim “zero cost.” Measure with the existing frame-time test before shipping 16×16.

---

## 7. The classic UI: F prompt and G menu

### 7.1 F is free

`stdlib/shankpit460/sp_input.prn:81` defines `kc-f` (70), but no survival module uses `key-hit? (kc-f)`. The comment in `sv_terrain.prn:117` says “F stays the interact key,” but the actual fishing action is a bar slot, and the town interactions are positional. Farming can claim F.

The host suppresses keyboard input while the chat field is focused (`nk_host_survival.prn:765-773`), so typing `f` in chat will not till soil.

### 7.2 Context detection

`svfr-tick!` runs every tick in a homestead zone and computes the tile under the hero:

```text
k = svfr-tile-at(p-x 0, p-z 0)
state = svfr-state(k); crop = svfr-crop(k); stage = svfr-stage(k)
if state == 0: action = 1 (till)
elif state == 1 or 2:
   if crop == 0: action = 2 (plant) if active crop != 0 else 6 (select seed)
   elif stage == 3: action = 4 (harvest)
   elif not hydrated: action = 3 (water)
   else: action = 0 (none; growing)
elif state == 3: action = 0
```

- `g-svfr-here = k` (or -1 when outside the plot).
- `g-svfr-action = action`.
- The prompt draws only when `sv-biome == 14` and the table is live.
- “Under the hero” is simpler and more reliable than a facing ray. A later version can use the facing tile if the founder wants “face a square.”

### 7.3 The prompt

Bottom-center, above the action bars:

```text
panel 240 294 160 14
F  TILL SOIL
F  PLANT RYE
F  WATER CROP
F  HARVEST RYE
F  SELECT SEED (G)
```

The bars start at y 312 (`sv_ui.prn:348`), so a 14-px panel at 294 ends at 308. The click-to-move prompt/target frame is elsewhere. Use `ink`, `amber`, `sage` from `sp_hud.prn:3-10`.

If the table is not live: `SYNCING HOMESTEAD...`; F does nothing.

### 7.4 F dispatch

The wasm sends **integers**, not a command string:

The request ring is `(kind, arg, extra)`. Use:

| Kind | `arg` | `extra` | Meaning |
|---:|---|---|---|
| 20 | action (1..5) | tile index (0..143) | till / plant / water / harvest / harvest all |
| 21 | crystal kind (1 earth, 2 water) | tile index | feed the crop on that tile |
| 22 | bag index | 0 | select that seed as active |

Host handling in `nk_host_svui.prn:416-441`:

```text
(= kind 20)
  (let [coord (svfr-coord extra)]
    (case arg
      1 (gfd-command! (str "till " coord))
      2 (gfd-command! (str "plant " coord))
      3 (gfd-command! (str "water " coord))
      4 (gfd-command! (str "harvest " coord))
      5 (gfd-command! "harvest all")))
```

`svfr-coord(index)` uses the table width from `SVFARM` (12) and returns `A1`..`L12`. The server re-validates the coordinate and the tile state; the client prompt is a convenience, not an authority. If the F action is `6` (select seed), do not write a request; open the seed list at `g-svfr-open = 2` and let the player choose.

The request ring has 8 slots. Holding F should not queue 8 tills; the UI should rate-limit to one request per 200 ms and only when the action/tile changed, or let the host drain naturally. A single press per tile is the cozy loop.

### 7.5 G menu

`G` (key 71) is unused. Open a small classic panel on the right, leaving the farm visible:

```text
panel 466 48 168 120
FARM
  Select Seed
  Feed Crystal
  Harvest All
  Close
```

- `g-svfr-open` 718: 0 closed, 1 menu, 2 seed list, 3 crystal list.
- `g-svfr-sel` 719: selected row.
- Up/Down move; Enter chooses; Esc/G closes.
- If the main menu (`g-svu-open`) is open, G closes it first, then opens the farm menu; the two must not overlap.
- The right-side x=466 and y=48 match `svu-mx`/`svu-my` (`sv_ui.prn:344`); the farm panel is 168 wide like the main menu, so it does not cover the farm.

Seed list:

- Read the existing bag table at `svu-tab + 8192 + 48*i` (`sv_ui.prn:59`), filtered by the seed IDs in the crop legend.
- Rows show name + quantity.
- Enter sends `svu-req! 22 bagIndex 0`; host maps `svc-bag-ids`/`svu-bag-ids` to the item ID and sends `selectseed <id>`.
- The server sets `ActiveSeed`/`ActiveCrop`, persists, and sends `SVFARM`.

Crystal list:

- Two rows: Earth Crystal, Water Crystal; show bag quantity.
- Enter sends `svu-req! 21 crystalKind tile` for the current tile; host sends `feed A1 earth-crystal` or `water-crystal`.
- If the current tile has no crop, the menu says “Stand on a planted square.”

Harvest All:

- Enter sends `svu-req! 20 5 0`; host sends `harvest all` (`arg=5`, `extra` unused).

The menu is VS2. VS1 can ship the F prompt only, with `plant` using the last selected seed from chat.

### 7.6 Why not strings in the ring

`svu-req!` is four `I32`s (`sv_ui.prn:120-125`). Adding a string mailbox for farming would be a second command channel and a new lifetime problem (who clears the buffer?). The integer action + tile + bag index is enough for every farm command. The host already owns the bag ID array and the crop legend.

---

## 8. Server sync and lifecycle

### 8.1 `SVFARM` snapshots

- On `homestead` entry: advance all tiles, serialize, send, force.
- On every mutation: advance, serialize, send.
- Every 5 s while `p.zoneID` is a homestead zone: advance, serialize, send only if `seq`/stage changed. A simple signature is `seq + ready count + active crop`; if the stage changed, the bytes changed. Use a `farmSig` string or hash.
- On `leave`: no `SVFARM`; `svArrive` sends the overworld zone and `svfr-reset!` clears the table on the host side.
- On disconnect: save.

`svBroadcastMobs` (`apps2/mud/svmobs.go:192-214`) is the tick hook:

```go
if p.svSync && isHomesteadZone(p.zoneID) {
    svFarmHeartbeat(p, now) // 5 s
}
```

This is per-player, not a global farm tick. Offline farms cost nothing.

### 8.2 `SVFARM` after a command

The command handlers call `farmSend(p)` directly, not waiting for the heartbeat. The host bumps the table `seq` last, so the wasm never sees a half-written grid. Since `SVFARM` is one line, there is no chunk assembly and no half-snapshot state; the JS event loop still runs between host writes, so write the seq last anyway.

### 8.3 Zone change and staleness

- `svfr-on-svfarm!` rejects a line whose zone does not match `surv-srv-zone`.
- `svfr-reset!` runs when `SVZONE` arrives for a different zone (or the room key changes); this prevents an old Homestead grid drawing in the Meadow for one frame. A same-zone respawn keeps the table.
- The client also checks `sv-biome == 14` before drawing.
- The server’s `p.zoneID` is authoritative; the host must not let a late `SVFARM` re-open a closed plot.

### 8.4 Empty / uninitialized

- A new FarmGrid is all grass, `w=12`, `h=12`, `active=0`.
- `SVFARM` still sends a full grass grid; the client draws nothing but the floor, and the prompt says `F TILL SOIL` on any tile.
- `garden` prints an all-`.` grid with `Nothing is ready yet.`
- If the host has no snapshot, the wasm draws `SYNCING HOMESTEAD...` and ignores F.

### 8.5 Concurrency and the ledger

- All farm commands run under the same world lock as the rest of the command loop; `p.inventory`, `FarmGrid`, and `gw.rng` are not independently synchronized.
- `farmStore` has its own mutex for file reads/writes, but the in-memory grid is owned by the player’s session. Do not share a grid between two connections for the same character; the account system should already prevent it. If it does not, the second session must be rejected from `homestead`.
- Use `gw.rng` for HQ, not `math/rand` top-level, so tests can seed it.
- `noteGain` is called once per harvested stack, not once per tile, to keep the ledger readable.

---

## 9. Phased rollout (VS0–VS2)

### VS0 — server FarmGrid, text loop, persistence

Deliver:

- `server/gather/farming.go`: `FarmTile`, `FarmGrid`, crop table, `farmAdvance`, `farmHydrated`, `farmStage`, `farmHarvest`, `farmLine`.
- `apps2/mud/farm_mud.go`: `homestead`, `leave`, `garden`, `till`, `dig water`, `plant`, `water`, `feed`, `harvest`, `selectseed`.
- `apps2/mud/farmstore.go`: local JSON store, atomic write, load/save.
- instance pool registration and allocation; `cmdLook` nil-reg guard; `zoneDesc` generic.
- `SVFARM` emitter (even if no client reads it yet).
- tests for hydration, growth, harvest, instance isolation, and line length.

Acceptance:

1. Two telnet characters `homestead` at the same time; each gets a different zone ID and cannot see the other in `look`, `SVPEERS`, `SVACTORS`, or zone chat.
2. `till A1`, `plant A1 rye-seed`, `water A1`, `harvest all` work; the produce is in the bag and in the ledger.
3. `homestead`, disconnect, reconnect: the grid persists; `leave` returns to the saved overworld point.
4. `cmdLook` in a mobless instance does not panic; `SVMOBS` is empty.
5. A crop left dry for 30 days is still alive; `garden` shows it at the stage its `Growth` earned.

### VS1 — `SVFARM` + 3D farm in Hamr World

Deliver:

- host parser/writer at `sv-base + 110656`; `svfr-reset!` on zone change.
- `sv_farm.prn`: table accessors, `svfr-build!`, `svfr-draw!` (soil, water, crops), `svfr-tick!` (table heartbeat/clamp).
- biome 14 floor/sky/density; `surv-biome-of` `homestead`; fixed seed 9001.
- `sv-city-init!` -> `svfr-build!`; `sv-draw-world!` -> `svfr-draw!`.
- tests for table address, decode, tile count, crop stages.

Acceptance:

1. Entering `homestead` rebuilds the client scene as a green plot with cottage/fence/well, not the Meadow.
2. The 12×12 grid appears at the same coordinates the server uses: `till A1` changes the client’s `A1`, `water` darkens it, `plant` grows a box.
3. The map box count stays at the static home count; no farm tile consumes a map box.
4. The 5-second heartbeat advances a crop from sprout to ready without a command.
5. `leave` clears the farm table and returns to the overworld scene.

### VS2 — F prompt, G menu, content

Deliver:

- F context prompt and request kind 20.
- G menu (seed list, feed crystal, harvest all), request kinds 21/22.
- seed/produce items, vendor stock, optional drops/recipes.
- prompt/menu tests and a manual visual pass.

Acceptance:

1. Standing on grass shows `F TILL SOIL`; pressing F sends `till <coord>` and the client updates.
2. Standing on empty soil with an active seed shows `F PLANT RYE`; F sends `plant <coord>`; without a seed, `F SELECT SEED (G)`.
3. A ripe crop shows `F HARVEST RYE`; F sends `harvest <coord>` and the item appears in chat/bag.
4. G opens the menu; the seed list scrolls; Enter sets the active seed; Feed Crystal consumes one crystal; Harvest All gathers every ripe tile.
5. Seeds are purchasable at the vendor and the loop is playable without admin commands.

---

## 10. Tests

### 10.1 Go (`server/gather/farming_test.go`)

1. **Hydration radius**
   - water at `(0,0)`; `(4,4)` hydrated; `(5,0)` dry; `(0,4)` hydrated.
   - a 4×4 bed with a corner water tile has all 15 soil tiles wet.
2. **Manual watering**
   - `WateredAt = now` hydrates; `now + 601` dries; no channel.
3. **Growth**
   - dry 600 s crop reaches stage 1/2/3 at 200/400/600 `Growth`;
   - hydrated adds 1.5× for the elapsed interval;
   - 30 days dry does not wither, only caps at stage 3.
4. **Plant/harvest**
   - `plant` consumes one seed; `harvest` at stage 3 yields the crop and clears the tile to soil;
   - Earth feed adds +1; Water feed can select the HQ item with a seeded rng.
5. **Harvest all**
   - mixed ready/not-ready grid harvests only ready tiles; aggregate counts are correct; `noteGain` is called.
6. **Coordinates**
   - `A1`, `L12`, `a1`, `M1`, `A13`, `""` behavior.
7. **Grid line**
   - 12×12 line is under 1,023 bytes; 16×16 is under 1,023; every 3-char group round-trips through base36; tile count exact.

### 10.2 Go (`apps2/mud/farm_mud_test.go`)

1. **Instance allocation**
   - two players get different 900-range IDs;
   - all 100 used returns false;
   - leaving frees the ID.
2. **Isolation**
   - two homestead players do not appear in each other’s `SVPEERS`, `SVACTORS`, `look`, or zone broadcasts.
3. **`cmdLook` mobless**
   - a zone with no `gw.mobRegs` does not panic.
4. **Persistence**
   - save a tilled/planted grid, reload, fields match; return point survives.
5. **Commands**
   - `homestead` refuses in combat/KO;
   - `leave` outside instance says so;
   - `plant` without a seed says to select one;
   - `feed` only accepts earth/water and only on a planted crop;
   - `harvest all` prints one summary.

### 10.3 Wasm (`tests/shankpit_survival_farm_test.mjs`)

Model on `tests/shankpit_survival_actors_test.mjs`:

1. `sp_svfr_tab() === 524288 + 110656`; header fields.
2. Write a 12×12 table by hand: grass, dry, wet, water, crop stage 0..3; frame; assert `sp_svfr_state/crop/stage` accessors.
3. `svfr-tick!` inside biome 14 sets the correct prompt action for grass/soil/planted/ready.
4. Press F: request ring has kind 20, action, tile index; no string.
5. Press G: menu opens; Down/Enter selects; request kind 22 for seed.
6. Empty table: no draw, `SYNCING` state.
7. 16×16 capacity: table accepts 256 tiles without writing past `112080`.

### 10.4 Host test

If the host parser is testable in isolation, feed `SVFARM` lines and assert:

- wrong-zone line ignored;
- base36 tile decode;
- legend names written;
- `svfr-reset!` clears w/h/seq;
- `svfr-coord` maps 0 -> `A1`, 143 -> `L12`.

### 10.5 Manual checks

- Two clients in Homestead at once; neither sees the other.
- `till`/`plant`/`water`/`harvest` over telnet and Hamr World produce identical results.
- Crop reaches stage 3 while standing still (5 s heartbeat).
- Leave/re-enter; grid persists.
- Full 12×12 planted farm frame time; compare with the existing city frame-time test.
- Box count: `map-count` unchanged by farm tiles.

---

## 11. Risks and open questions

1. **Draw cost.** 144 soil pads + crops can be 300–430 `draw-aabb!` calls on top of the map and trees. This is the biggest technical risk. Measure before 16×16; if needed, draw one crop box and merge/cull tiles.
2. **Privacy.** Unique zone IDs solve it with existing code, but the pool is finite (100). A busy server needs a queue or a larger pool; 900..1099 is 200, but check future zone ranges. Do not fall back to a shared 900.
3. **Scene rebuild.** If `cmdLook` does not produce a new room key, the client will keep the Meadow scene and only move the hero. Test the room heading, not just `SVZONE`.
4. **`cmdLook` nil registry.** Without the guard, entering a mobless instance crashes the room look. This is a must-fix.
5. **Memory address.** `110656` is safe today; if `SVACTORS` grows past 128 entries or another table claims the gap, the farm table must move. Document the 1,424-byte reservation.
6. **Time model.** `Growth` accumulation is correct across hydration changes, but it must be persisted; recomputing from `PlantedAt` alone would be wrong. Do not simplify it away.
7. **Water cost.** `dig water` costing `spring-water` is a v0 balance choice. If it feels punishy, make it free or require a bucket; that is a one-line change.
8. **Content.** Seeds/produce do not exist. Without VS2 content, the system is a tech demo. The item/vendor/recipe additions are small but real.
9. **Persistence.** The local JSON store is single-process. If GFD runs multiple app servers, move to IDUNA before enabling homestead on all of them.
10. **Combat escape.** Refusing `homestead` in combat is required; otherwise it is a free escape from any mob.
11. **No live test was possible for this report.** There is no browser, IDUNA token, `burrow`/`parena` binary, and `ssh root@64.177.15.59` fails. All runtime/visual claims below are marked inferred.

---

## 12. Verified vs inferred

### Verified by reading the source

- No farming code exists in `apps2/mud` or `server/gather`; no `SVFARM`, `FarmGrid`, seed, or crop type.
- The zone manager supports runtime zones (`server/zone/zone.go:107-115`); 900+ is free.
- `SVPEERS` and `SVACTORS` are zone-scoped, and zone chat/look are zone-scoped (`svpeers.go:25-35`, `actor_view.go:36-42`, `main.go:1372-1384`, `:3815-3818`).
- `cmdLook` dereferences `gw.mobRegs[p.zoneID]` without a nil check (`main.go:3797-3798`).
- The host rebuilds the scene from the room key, not from a bare `SVZONE` (`nk_host_survival.prn:388-409`, `:1030-1044`).
- Biome 14 does not exist; `surv-biome-of` has no `homestead` case (`sv_biome.prn:9-16`, `:23-52`; `nk_host_survival.prn:360-375`).
- The static map box cap is 127 (`sv_city.prn:27-38`); dynamic props use `draw-aabb!` and do not enter the map (`sv_mod.prn:410-446`).
- `draw-aabb!` is a software-rasterized oriented box (`sp_3d.prn:283-291`), not a free sprite.
- The wasm request ring carries four ints, and the host drains it (`sv_ui.prn:120-125`, `nk_host_svui.prn:416-441`).
- F is defined but unused (`sp_input.prn:81`; no `key-hit? (kc-f)` in survival).
- `sv-base = 524288`; `SVACTORS` ends at `110656`; `110656..114688` is free; `122880` falls inside the proposed `SVCRAFT` table (`sv_mod.prn:24`, `sv_actors.prn:15-26`, crafting report).
- `data/items.json` has no seeds/crops; `npcVendorCatalog` has no seeds (`main.go:314-...`; `zz_craft_content_gen.go:13-41`).
- IDUNA has no farm endpoint; the local ledger pattern is `var/material-ledger.jsonl` (`idunaclient.go`; `provenance.go:29-48`).
- The wasm test pattern is `tests/shankpit_survival_actors_test.mjs`.

### Inferred / not run

- The exact frame cost of 144 soil pads + 144–288 crop boxes was not measured. The 12×12 recommendation is a judgment; 16×16 is riskier.
- The visual layout (cottage/fence/plot) was calculated from the framebuffer and HUD rectangles, not seen.
- The client scene rebuild on a new `Homestead` room heading was not exercised live.
- The 5-second heartbeat rate and 600/900/1200/1500 s growth numbers are design choices, not balance-tested.
- The base36 line lengths are arithmetic, not captured from a live server.
- No browser, no GFD session, no IDUNA token, no `burrow`/`parena` binary. No farm was entered, no crop was planted, and no `SVFARM` line was parsed by a live host for this report.

---

## 13. Bottom line

Build the private plot, not the shared room.

- **One instance zone per character** from `900..999`, all named `Homestead`; existing zone-scoped peers/actors/chat then isolate automatically.
- **One client template**: biome 14, fixed seed, 12×12 plot, cottage/fence/well as ~7 static boxes, farm tiles and crops drawn dynamically with `draw-aabb!`.
- **One Go model**: `FarmGrid` + `FarmTile`, accumulated `Growth`, Chebyshev-4 hydration, 1.5× wet / 1.0× dry, no withering, Earth/Water crystal feeding.
- **One text command surface**: `homestead`, `garden`, `till`, `dig water`, `plant`, `water`, `feed`, `harvest`, `selectseed`, `leave`.
- **One `SVFARM` line**: 3 base36 chars per tile, 12×12 = 432 chars, sent on entry, mutation, and a 5-second heartbeat.
- **One table at `sv-base + 110656`**: header + 256×4 tiles + 16×24 crop names, 1,424 bytes, clear of `SVACTORS` and the proposed `SVCRAFT`.
- **One input bridge**: F/G write integer actions to the existing request ring; the host sends the same text commands telnet uses.

That gives the founder a cozy, private, persistent farm that is playable from telnet and Hamr World with one server rule set, without touching the 127-box budget and without a new protocol parser on the wasm side.

---

*Report generated 2026-12-09. No game code was modified.*
