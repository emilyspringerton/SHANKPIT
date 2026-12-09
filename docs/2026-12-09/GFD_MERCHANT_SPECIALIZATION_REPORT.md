# Specialized town merchants and FFXI-style finite reagent stock

**Date:** 2026-12-09
**Status:** specification only — **no code written**. Every existing symbol below was read in this checkout;
things the brief assumes that do not exist are called out in §0.2 rather than quietly promised.
**Scope:** GoblinFoxDragon `apps2/mud` (the MUD's shop commands, catalogs, tick loop and persistence),
`data/items.json` / `data/recipes.json` (the two data files the auto-population rules read), and
`PARENA/stdlib/shankpit_survival/` (what Hamr World draws). No new wire packet; one existing line grows.

---

## 0. What is actually there

### 0.1 Verified

| Path | What it does today | Confirmed symbols |
|---|---|---|
| `apps2/mud/main.go:309-312` | one vendor line: an id and a price, nothing else | `VendorItem{ID string; Price int}` |
| `apps2/mud/main.go:315-380` | `npcVendorCatalog map[string][]VendorItem`, keyed by **NPC id** | `quartermaster`, `guildmaster`, `merchant`, `scout`, `corner-kid`, `pawn-shop-runner`, `warehouse-contact` |
| `apps2/mud/main.go:5424-5434` | **one shop per zone**: the first NPC in the zone that has any catalog | `zoneVendorNPC(zoneID)` |
| `apps2/mud/main.go:5448-5523` | `shop`, `shop buy <id>`, `shop sell <id>` — sell is a flat `Price/2` | `cmdShopList`, `cmdShopBuy`, `cmdShopSell` |
| `apps2/mud/main.go:5437-5446` | TRAPX district surcharge multiplies the listed price | `shopPriceMult`, `scaledPrice`, `enforceReg.DistrictPressure` |
| `apps2/mud/main.go:454-461` | NPCs are a plain Go table. No shop fields, no position — and no mob | `npcDef{ID, Name, ZoneID, Greeting, MinFameRank, FameNation}` |
| `apps2/mud/zz_craft_content_gen.go:13-40` | the generator appends the **same** crystal/lumber/flour block into three different vendors | 26 lines into `quartermaster`, 22 into `guildmaster`, 28 into `customs-clerk-obe` |
| `apps2/mud/svtown.go:8,47-58` | Hamr World's shop panel: `SVSHOP i/n =<vendor name>;id,name,price;...` | `svShopParts`, `svChunks("SVSHOP", …)` |
| `apps2/mud/actor_http.go:26-44` | the zone's actor facts are **players + `mob.Registry` only** | `zoneActorFacts` |
| `server/actor/wire.go:11` | `SVACTORS` entry: `id,kind,name,mobkind,x,y,z,hp,maxhp,state,target,actions` | `EncodeView`, `wireFields = 12` |
| `PARENA/stdlib/shankpit_survival/sv_actors.prn:31` | the client's table takes `kind` (1 hero, 2 mob) and a `mobkind` string ≤15 chars | `sva-kind`, `sva-mobkind` |
| `PARENA/stdlib/shankpit_survival/sv_town.prn:19-22,45` | 33 named town footprints; every shop is affordance kind **3**, i.e. the *one* town vendor | Blacksmith, Seed Shop, Fishing Shop, Butcher, Armor Shop, Potions Shop, Shady Dealer, Worm Hut, Archery Guild, Gem Dealer, Mining Supplies, Glove Shop, Gold Guild |
| `server/craft/craft.go:29-40` | the 8 guilds | `Alchemy, Blacksmith, Bonecraft, Clothcraft, Cooking, Goldsmithing, Leathercraft, Woodworking` |
| `server/weather/zone.go:37-78` | the clock the restock loop will hang off: 1 real hour per elemental day, 8 days | `DayLength = time.Hour`, `AllElements`, `DayElement`, `NextDayChange` |
| `apps2/mud/main.go:1916-1928`, `:94` | the 1 Hz loop a restock pass belongs in | `gameLoop`, `tickAll`, `tickRate = time.Second` |
| `apps2/mud/quest_persist.go:13-23,77-81` | the persistence pattern: one JSON file under `var/`, tmp-write then `os.Rename` | `newQuestStore("var/mud-quests.json")`, `os.WriteFile(tmp, out, 0644)` → `os.Rename(tmp, s.path)` |
| `server/gather/mining.go:50-70`, `apps2/mud/craft_mud.go:83-89` | mining yields canonical ore ids and the MUD aliases them to shop ids | `OreCopper = "ore-copper"` → `copper-ore`, `itemAliases` |
| `apps2/mud/main.go:6091,6165,8387` | the two player markets this stock must stay competitive with | `cmdAH`/`ahSell`, `cmdBazaar` (`bazaar set`) |

### 0.2 What the brief assumes that is not there (verified false, do not build on it)

1. **`data/items.json` has no `shop_tag`.** The file is a list of **860** items whose real keys are `id` (a
   number), `name`, `category`, `weapon_type`, `equip_slots`, `jobs`, `level`, `stats`, `stack_size`,
   `model_id`, `delay`, `description`, `flags`, `disguise_faction`. Categories:
   `armor 280, weapon 202, material 190, accessory 119, consumable 53, crystal 8, key_item 8`.
   `shop_tag` has to be **added**; it is the one schema change this spec needs, and §1.4 says exactly how.
2. **`data/recipes.json` has no `skill_req`.** It has **260** recipes (not 141) with keys
   `id, name, craft, difficulty, crystal, ingredients, result, yield, hq1, hq2, hq3`. The gate the brief
   calls `skill_req <= 15` is really `difficulty <= 15` (against `craft.Rank`, `server/craft/craft.go`).
3. **A vendor is not an actor, so `SVACTORS` never shows one.** `zoneActorFacts` walks `gw.players` and
   `gw.mobRegs`; `npcDef`s live in neither. So "zero wire-format changes" holds only for the *stock* half;
   putting a tanner visibly on the street is its own small change (§5.2).
4. **The `kind = 3` / `+64 mobkind role tag` convention does not exist in this checkout.** What exists is
   `kind` 1 hero / 2 mob (`sv_actors.prn`) and `mobkind` as a **string** (`"worm"`, `"skeleton"`, …).
   `[VERIFY IN REPO]` if it lives in a branch; §5.2 specifies the string-tag route that needs no new kind.
5. **Crystals are currently in the shops**, which the brief wants stopped: the generator puts all six
   elemental crystals into `quartermaster`, `guildmaster` and `customs-clerk-obe`. Removing them is part of
   the work, not a precondition.
6. **Every town shop already opens the same panel.** `sv_town.prn` names ten shops; `svShopParts` asks
   `zoneVendorNPC(p.zoneID)`, which ignores which building the hero is standing at. That is the concrete
   shape of "every vendor sells identical items".

### 0.3 Design rules this spec holds itself to

- **Stock is server state, never client state.** The client asks; the tick decides; the panel shows.
- **No new packet, no new port.** `SVSHOP` is already the vendor line; it grows two fields.
- **Nothing in the hot path allocates.** Stock lives in fixed maps built once at world init; the restock
  pass is a walk over a slice of ints once per in-game day, not per tick.
- **A soft-lock is a bug.** Anything a new character needs to leave town (a pickaxe, a vial, food, their
  level-1 gear) is unlimited stock by definition, not by tuning.

---

## 1. Per-NPC shop specialization

### 1.1 The data model

`npcDef` gains two fields and keeps everything else. The catalog stays keyed by **shop id**, not NPC id,
which is what lets one building host one shop and lets two NPCs share a price list without sharing an id.

```go
// apps2/mud/main.go, npcDef (currently :454-461)
type npcDef struct {
	ID          string
	Name        string
	ZoneID      int
	Greeting    string
	MinFameRank int
	FameNation  fame.Nation

	ShopID  string // "" = not a merchant. Keys npcVendorCatalog (which keeps its name, see §1.6).
	ShopTag string // "" or one of shopTagTanner/Smith/Apothecary/Tavern/Arcane/Dock
	ShopPos [3]float64 // where the merchant stands, so §5.2 can put them on the street
}
```

```go
// apps2/mud/shop.go (new file)
const (
	shopTagTanner     = "tanner"
	shopTagSmith      = "smith"
	shopTagApothecary = "apothecary"
	shopTagTavern     = "tavern"
	shopTagArcane     = "arcane"
	shopTagDock       = "dock"
)

// MerchantArchetype is the *policy* for one tag: which guilds its recipe results come from, which item
// categories it will shelve, and how its finite stock behaves. Tuning lives here, item lists do not.
type MerchantArchetype struct {
	Tag        string
	Name       string      // "Tanner & Outfitter"
	Guilds     []craft.CraftType
	Categories []itemdef.Category // itemdef categories this shop may shelve (CatMaterial, CatConsumable, …)
	GearJobs   []job.JobID        // job filter for starter gear (DRU/THF/MNK/RNG for the tanner)
	TierMax    int         // recipe difficulty ceiling for auto-shelving results
	RestockPer float64     // units per elemental day, before per-slot override
	StockMin, StockMax int // finite-stock band for this tag's reagents (6..24)
	Unlimited  bool        // tools/rations: never finite
}
```

The six archetypes, mapped onto the guilds that already exist:

| Tag | Shop name | Guilds it draws from | Shelves | Where it stands |
|---|---|---|---|---|
| `tanner` | Tanner & Outfitter | `Leathercraft`, `Clothcraft` | Worm Sinew/Silk, Wolf/Vole/Hare pelt, Rabbit Hide, Coarse Thread, Beeswax + leather/cloth starter gear (DRU/THF/MNK/RNG) | New Handington (z4) "Armor Shop" + "Glove Shop"; Swampville (z3) |
| `smith` | Blacksmith & Miner's Supply | `Blacksmith`, `Goldsmithing` | Copper Ore, Tin Ore, Bronze Ingot, Coal/Charcoal, Whetstone, **Pickaxe (unlimited)** + bronze/iron starter weapons and shields | New Handington "Blacksmith", "Mining Supplies", "MineCo Ops Office"; Caves approach (z2) |
| `apothecary` | Apothecary & Herbalist | `Alchemy` | Distilled Water, Sage, Marsh Mushroom, Bat Wing, **Empty Vial (unlimited)**, Antidote/Echo Drop/Potions | New Handington "Potions Shop"; Cairngorms (z203) |
| `tavern` | Tavern & Provisioner | `Cooking` | Rock Salt, Party Store Flour, Rolanberry, Spring Water, raw fish (any `gather.FishName`) + food buffs | New Handington "Butcher", "Seed Shop"; Meadow edge (z0) |
| `arcane` | Arcane & Guild Supplier | `Woodworking`, `Bonecraft`, `Goldsmithing` | Ash Lumber, Linen Cloth, Bone Chip, Brass Wire + clubs, staves, robes, basic scrolls | New Handington "Guild House"/"Gold Guild"; Hills (z1) |
| `dock` | Dockside Quartermaster | *(none — travel goods)* | Driftwood, Kelp Fiber, Sea Salt, Shells, Bait, Lv40+ travel supplies | Open Balance Quay (z20) |

Zone placement is data, one line per merchant, and does not need new zones:

```go
// zone merchants (appended onto the existing `npcs` table, not a parallel one)
var merchants = []npcDef{
	{ID: "tanner-newhandington", Name: "Tanner", ZoneID: 4, ShopID: "tanner-newhandington", ShopTag: shopTagTanner, ...},
	{ID: "smith-newhandington",  Name: "Blacksmith", ZoneID: 4, ShopID: "smith-newhandington",  ShopTag: shopTagSmith,  ...},
	// … apothecary (4), tavern (4), arcane (4), tanner (3), smith (2), arcane (1), tanner (0), dock (20), apothecary (203)
}
```

Existing NPCs keep their catalogs by giving them a `ShopID` equal to their current id (`quartermaster`,
`guildmaster`, `merchant`, `scout`, `corner-kid`, `pawn-shop-runner`, `warehouse-contact`), so nothing
that works today stops working. The TRAPX vendors (zones 200-207) are **not** re-tagged: they are a
different fiction with their own enforced district pricing, and folding them into the six archetypes would
quietly change a live economy.

### 1.2 The selection rule (replacing `zoneVendorNPC`)

```go
// zoneShopNPC returns the shop a player in zoneID should see.
//   - one merchant in the zone: that merchant.
//   - several: the nearest within shopTalkRange, else the first in table order (the old behaviour).
func zoneShopNPC(zoneID int, at [3]float64) *npcDef
func zoneVendorNPC(zoneID int) *npcDef   // kept, now a thin wrapper: zoneShopNPC(zoneID, zoneOrigin)
```

Proximity is what makes New Handington's ten named buildings behave like ten shops: `sv_town.prn` already
knows which footprint the hero is beside (`sp-town-here`), and §5.3 uses that same index to ask for the
right merchant instead of "the town shop".

### 1.3 Prices: one base, two multipliers

```go
// shopPrice applies, in order: the slot's base price, the archetype's scarcity multiplier (§2.3),
// then the zone's district pressure (the existing shopPriceMult, unchanged).
func shopPrice(sh *Shop, slot *ShopSlot, zoneID int) int
```

Keeping district pressure last means the TRAPX surcharge and the new scarcity multiply each other exactly
the way a player expects (a district under enforcement pressure is *also* a district where reagents are
dear), and it keeps the existing `scaledPrice` tests valid.

### 1.4 How data auto-populates Tier-1 stock

Two inputs, one output catalog. **No hardcoded item lists** beyond the explicit exceptions the brief names
(seed stock, starter gear).

**Input A — `data/items.json` gains `shop_tag`** (and optionally `shop_price`):

```json
{ "id": 501, "name": "Iron Ore", "category": "material", "stack_size": 12, "shop_tag": "smith", "shop_price": 40 }
```

The loader (`server/itemdef`, `ItemDef` at `itemdef.go:133`, `Category` at `:48-57`) already parses this file;
it gains two fields and one index:

```go
type ItemDef struct {
	// … the existing fields (ID int, Name, Category, EquipSlots, Jobs, Level, Stats, StackSize, …) …
	ShopTag   string `json:"shop_tag"`   // "" = never shelved
	ShopPrice int    `json:"shop_price"` // 0 = derive from category and level
}
func ShopTagged(tag string) []*ItemDef    // built once at load, in id order (deterministic)
```

Note `ItemDef.ID` is an **int**; the slug the rest of the game shops by (`copper-ore`) is resolved through
the registry's existing `ByName`, which keys on the display name normalised to lower-case-hyphens
(`itemdef.go:301-310`) — `ByName("copper-ore")` finds *Copper Ore*. Keep using slugs at the shop layer and
ints inside itemdef, exactly as `itemName` already does.

**Input B — `data/recipes.json`, `difficulty <= 15`** (the brief's `skill_req`, real name `difficulty`).
A recipe qualifies when `difficulty <= arch.TierMax` **and** `recipe.craft ∈ arch.Guilds`. Its `result` is
shelved at `difficulty`-derived price if the result is a `consumable`, or a `weapon`/`armor` whose
`level <= 15` and whose `jobs` intersect `arch.GearJobs`. Everything else is out — high-tier craftables
must come from a crafter or the Auction House, which is the whole point of the exercise.

**The exclusions, by rule and not by list:**

```go
func shopEligible(def *itemdef.ItemDef) bool {
	switch def.Category {
	case itemdef.CatCrystal, itemdef.CatKeyItem, itemdef.CatTemporary:
		return false // the brief's "no crystals in shops" line, enforced in exactly one place
	}
	return def.ShopTag != ""
}
```

The generator (`apps2/mud/zz_craft_content_gen.go`) stops writing crystal/lumber/flour blocks into three
vendors; those blocks become `shop_tag: "smith" | "arcane" | "tavern"` on the items themselves, and each
catalog is assembled from tags. That single change is what ends "every vendor sells identical items".

**Items the brief names that do not exist yet** and must be added to `data/items.json` before the shelves
can be stocked (verified by name search; nearby items exist, these exact ones do not):

| Missing | Tag | Suggested id | Category |
|---|---|---|---|
| Bronze Ingot | smith | `bronze-ingot` | material |
| Whetstone | smith | `whetstone` | material |
| Pickaxe | smith | `pickaxe` | material *(seeded unlimited, see §1.5 — a `key_item` would be excluded by `shopEligible`)* |
| Coal | smith | `coal` | material (`charcoal` exists; keep both) |
| Coarse Thread | tanner | `coarse-thread` | material |
| Beeswax | tanner | `beeswax` | material |
| Sage | apothecary | `sage` | material |
| Marsh Mushroom | apothecary | `marsh-mushroom` | material |
| Empty Vial | apothecary | `empty-vial` | consumable *(unlimited)* |
| Rock Salt | tavern | `rock-salt` | material (`brine-salt`, `sea-salt` exist) |
| Linen Cloth | arcane | `linen-cloth` | material |
| Brass Wire | arcane | `brass-wire` | material |
| Bait | dock | `bait` | consumable *(unlimited)* |

Already present and reusable: `Copper Ore`, `Tin Ore`, `Copper Ingot`, `Tin Ingot`, `Charcoal`, `Worm
Sinew`, `Worm Silk`, `Wolf/Vole/Hare Pelt`, `Rabbit Hide`, `Bat Wing`, `Ash Lumber`, `Ash Planks`, `Bone
Chip`, `Bone Meal`, `Driftwood`, `Kelp Fiber`, `Seawater`, `Sea Salt`, `Distilled Water`, `Party Store
Flour`, `Rolanberry`, `Spring Water`, `Iron Ore`, `Iron Ingot`.

### 1.5 What stays hardcoded, on purpose

- **Tools and rations** (`pickaxe`, `empty-vial`, `bait`, level-1 starter steel) are always present and
  unlimited — a shelf that can run out of the thing you mine *with* is a soft-lock generator.
- **The six elemental crystals** are never shelved, per the brief. They stay gathering, mob-drop, bazaar and
  AH goods.
- **The TRAPX vendor catalogs** and their district pricing are untouched.

### 1.6 Naming, because the diff is smaller if we keep names

Two variables, one namesake:

- `npcVendorSeed map[string][]VendorItem` — the **seed** shape that exists today, unchanged. The generator
  (`zz_craft_content_gen.go`) only has to change which variable it appends to; `VendorItem` itself keeps
  compiling exactly as-is.
- `npcVendorCatalog map[string]*Shop` — the **live** catalog, keyed by **ShopID**, built once at world init
  from the seed plus the tag-derived slots (§1.4), with each slot's `Stock`/`MaxStock` decided there. This is
  what `cmdShopBuy`/`cmdShopSell`/`svShopParts` read from then on.

---

## 2. FFXI-style finite reagent stock

### 2.1 The schema

```go
// apps2/mud/shop.go
type ShopSlot struct {
	ItemID       string // canonical shop id (itemAliases already normalises ore ids)
	BasePrice    int    // flow at full stock, before scarcity and district pressure
	Stock        int    // live count; -1 = unlimited
	MaxStock     int    // -1 = unlimited; else 6..24 for reagents
	RestockRate  int    // units restored per elemental day (1..3); 0 for unlimited
	SpecialtyTag string // the vendor tag this item is "specialty" for (buy-back + restock, §3)
}

type Shop struct {
	ID             string // == the merchant's ShopID
	Name           string // display, already on the wire
	Tag            string
	ZoneID         int
	Slots          []ShopSlot // built once at world init, stable order (sorted by ItemID)
	LastRestockDay int64      // UTC epoch-hours over weather.DayLength; persisted (§4.3)
}
```

Two invariants, both asserted in tests rather than assumed:

```go
func (s *ShopSlot) Unlimited() bool { return s.MaxStock < 0 || s.Stock < 0 }
func (s *ShopSlot) SoldOut() bool   { return !s.Unlimited() && s.Stock == 0 }
```

- **Unlimited** (`MaxStock = -1`): Pickaxe, Empty Vial, Bait, basic rations, level-1 starter gear, and any
  item a character creation path hands out. Stock is printed as `-`, never `0`.
- **Finite** (`MaxStock` 6..24): every reagent in §1.4. `Stock == 0` prints `[SOLD OUT]` and blocks the
  purchase with a specific message, not a generic failure.

### 2.2 Command state transitions

The three commands are stateless today (args in, effect out). They become a small, explicit machine so
every refusal has a name — the same discipline `shop` already has for "you need N flow".

```
shop                     → list:  for each slot: price(now), Stock or "-", [SOLD OUT]
shop buy <item-id>
    ├─ no merchant here ............................. "There is no vendor here."
    ├─ item not in THIS catalog ..................... "<Name> doesn't carry <item>."        (no fallback to
    │                                                                                        another zone's list)
    ├─ slot.SoldOut() ............................. "<Name> has sold out of <item>."  + "Try again after
    │                                                                                    <day> or ask a
    │                                                                                    gatherer to sell one."
    ├─ p.flow < price ............................... "You need N flow but only have M."
    └─ ok → p.flow -= price; inventory[item]++
             slot.Stock--  (finite only, never below 0)
             noteGain(..., lineage.Vendor, npc.Name, "shop")     (existing audit path)
             "You buy <item> for N flow." (+ "3 left." when finite and <= 3)

shop sell <item-id>
    ├─ no merchant here / not in inventory ........... existing refusals, unchanged
    ├─ item in this catalog AND slot.SpecialtyTag == shop.Tag (a genuine specialty match)
    │     ├─ stock already at the soft cap (MaxStock*2) → pay 50%, do NOT increment past the cap
    │     └─ else → pay 70% of the *scarcity-adjusted* current price
    │              slot.Stock++  (capped at MaxStock*2)
    │              noteSpend(..., "sold-specialty:"+npc.Name)
    └─ everything else → 50% of base, no restock          (the existing behaviour)
```

Three properties fall out of that order and are cheap to test: a sold-out shelf still pays 70% for the item
it is out of (that is the demand signal), the soft cap is **not** refilled by a sell (only restock does
that, and it clamps at `MaxStock` anyway), and the specialty rate is 70% **of the price that shop is
charging at that moment**, which is what keeps the loop arbitrage-free (§2.3).

### 2.3 Scarcity pricing (the bazaar/AH competitiveness lever)

The brief's 1.0×→1.5× band, in permille so the arithmetic is integer and testable:

```
full  = MaxStock
half  = full * 50 / 100                      (floor)
if Stock >= half:  mult = 1000                (1.000×)
else:              mult = 1500 - (Stock * 500 / half)
price = BasePrice * mult / 1000 * districtPressure   (integer, floor, min 1)
```

Checked at the three points that matter: `Stock == half` → 1000; `Stock == half/2` → 1250; `Stock == 0` →
1500. Monotone, no floats in the price, and `base × 1.5` is the ceiling a player can ever be charged.

That ceiling is also the invariant that protects the bazaar and the AH. Both directions scale off the same
`mult`, so at any stock level a buy→sell round trip returns exactly 70% of what was paid — a 30% loss at
every point on the curve, including at a sold-out shelf, where the *absolute* numbers are largest:

| Stock | Buy | Specialty sell (70%) | Round trip |
|---|---|---|---|
| `MaxStock` (and anything above half) | 1.00× base | 0.70× base | −30% |
| `MaxStock/4` (midpoint of the scarce half) | 1.25× base | 0.875× base | −30% |
| `0` | 1.50× base | **1.05× base** | −30% |

The last row is the one worth naming: an empty shelf pays *above* full-stock base for the reagent it lacks.
That is deliberate — it is the one price in the game that can outbid a bazaar listing, and it only exists
while the shelf is genuinely empty. A player's profit still has to come from gathering and hauling, never
from buying and reselling to the same shop.

---

## 3. Specialty buy-back and player-fed restocking

- **Non-specialty** stays `BasePrice/2` (the current `cmdShopSell` behaviour) — including for items the
  shop does not stock at all, which today are refused outright; §3 is deliberately *only* about the
  specialty path, so the refusal stays.
- **Specialty** (`slot.SpecialtyTag == merchant.ShopTag`): **70%** of the current, scarcity-adjusted price,
  and `slot.Stock++` up to `MaxStock * 2` (the brief's soft cap). This is the gatherer→crafter pipeline:
  a miner empties the smith's copper, then refills it by selling their haul at a better rate than the AH
  fee structure rewards, and the next crafter in town finds stock.
- **Unlimited slots ignore the increment.** Selling a pickaxe back to the smith must not "restock" an
  infinite shelf; it just pays out.
- **Audit**: both paths already route through `noteGain`/`noteSpend` (`lineage` ownership events). The tags
  become `shop-buy`, `sold-specialty:<npc>`, `sold:<npc>` so the Apple/lineage trail can answer "who drained
  the smith" without a new table.
- **The soft cap is not a second MaxStock.** Restock (§4) never exceeds `MaxStock`; only player supply can
  reach `MaxStock * 2`, and the next day's restock brings it back down by simply not adding anything (it
  clamps at `MaxStock`, which is where "excess stock decays by sale" comes from — no decay timer needed).

---

## 4. Server restock loop and persistence

### 4.1 The clock

The MUD already has an elemental day cycle with exactly the right granularity:

```go
day := time.Now().UTC().Unix() / int64(weather.DayLength.Seconds())  // weather/zone.go:37, :66-70
```

`weather.DayLength` is one real hour; eight days cycle. Restock hangs off `day`, not off wall-clock deltas,
so restarting the server never grants or loses a restock.

### 4.2 The pass

```go
// restockShops advances every shop to the current elemental day.
// Called from tickAll (apps2/mud/main.go:1940, 1 Hz) under gw.mu; O(shops × slots), no allocation.
func restockShops(shops map[string]*Shop, day int64) // day := now.UTC().Unix() / int64(weather.DayLength.Seconds())
```

- If `day == shop.LastRestockDay`: nothing (the common case, 3599 of every 3600 ticks).
- If `day > shop.LastRestockDay`: for each finite slot,
  `Stock = min(MaxStock, Stock + RestockRate * min(daysElapsed, restockCatchUpDays))`, then
  `shop.LastRestockDay = day`.
- `restockCatchUpDays = 8` (one full elemental cycle). A server down for a weekend should not hand every
  shelf a week of stock in one tick; a cap makes the recovery behaviour a decision instead of an accident.
  This is the only knob in the file.
- No randomness. The FFXI feel comes from scarcity and player supply, not from a dice roll, and a
  deterministic restock is testable.

### 4.3 Persistence

New file `apps2/mud/shop_persist.go`, copying `quest_persist.go`'s shape exactly (one JSON file under
`var/`, `os.MkdirAll` + tmp-write + `os.Rename` at `:76-81`, load-on-boot with a default when the file is
absent):

```go
type shopSave struct {
	Version int            `json:"version"` // 1
	Shops   map[string]shopSaveEntry `json:"shops"` // by ShopID
}
type shopSaveEntry struct {
	LastRestockDay int64           `json:"last_restock_day"`
	Stock          map[string]int  `json:"stock"` // ItemID → live count; absent = full
}
var mudShopStore = newShopStore("var/mud-shops.json")
```

- **Server-wide, not per character.** One smith, one shelf; two heroes in New Handington see the same 3
  whetstones. (Contrast `var/mud-vitals.json` and `var/mud-quests.json`, which are keyed by IDUNA
  `character_id` because they are per hero.)
- **Written** when the day rolls over and when a specialty sale changes a stock count, debounced to at most
  once per second so a busy shop is not one file write per purchase. `[VERIFY IN REPO]` whether the existing
  store pattern writes synchronously under `gw.mu` (quest_persist does its write without releasing the
  world lock) — if so, follow it and note the cost, rather than inventing a lock-free path here.
- **Loaded** at world init, after the catalogs are built, so a slot's `MaxStock` validation can reject a
  save from an older content version (`Stock > MaxStock` is clamped, not rejected).
- A missing/corrupt file is **not** fatal: full shelves and a warning, same posture as quests.

### 4.4 Content reload

`apps2/mud/hot_reload.go` already reloads `data/items.json`. When it does, the tagged catalogs must be
rebuilt and reconciled against live stock: keep counts for items that still exist, drop slots for items that
were removed, add new slots at full stock. Otherwise a reload silently empties or duplicates a shelf.

---

## 5. Client integration

### 5.1 `SVSHOP` grows two fields (the only wire change)

Today (`apps2/mud/svtown.go:8`):

```
SVSHOP i/n =<vendor name>;id,name,price;id,name,price;...
```

After:

```
SVSHOP i/n =<shop name>;<shop tag>;id,name,price,stock,maxstock;...
                                      ^^^^^^^^^^^^^^^ new
```

- `stock` is `-` for an unlimited slot, `0` for sold out, else the count.
- `maxstock` is `-` for unlimited.
- The tag rides beside the name so the client can colour the panel without a second lookup.

**Back-compat:** the PARENA side (`nk_host_svui.prn`, which splits on `;` and `,`) must accept 3-field and
5-field rows, exactly the way the SVACTORS parser tolerates its field count. Server ships first; the parser
reads the last two fields *if present*. `[VERIFY IN REPO]` the host parser's current field indexing when
implementing — it is the one place a short read would silently shift a price column.

### 5.2 Putting the merchant on the street (small, real work)

Vendors are not actors today (§0.2 item 3), so Hamr World cannot draw a tanner in an apron. The smallest
change that fits the existing pipeline:

1. Spawn one static, non-combat mob per merchant into the zone registry at world init, at `ShopPos`:
   `mob.Mob{ID: "npc-" + npc.ID, Kind: "vendor-" + npc.ShopTag, SceneID: npc.ZoneID, Pos: ..., HP: 1, …}`.
   It is in `mob.Registry`, so `zoneActorFacts` picks it up with **no change to `SVACTORS`**, and the
   existing `sv_actors.prn` draws it as an actor with `kind = 2` and `mobkind = "vendor-tanner"` (≤15 chars,
   which the table's C string already accommodates).
2. `sv_actors.prn` / `sv_srvmob.prn` map the `vendor-*` mobkind to a role colour and outfit, in the same
   `case`-cascade style the file already uses for mob kinds.
3. Vendors must be excluded from combat/AI: `actorActions()` returns only `ActionObserve` (no `ActionAttack`,
   no `ActionMove`), `targetable()` false, aggro range 0 — otherwise the town gets a new player-killable NPC
   and a dozen economy exploits.

This is deliberately **not** a new `kind = 3`: the actor wire's `kind` is a `Kind` string ("mob"/"player"),
the client's table numbers it 1/2, and adding a third value means touching the wire, the decoder, the table
and the draw path. A `vendor-<tag>` mobkind gets the same picture for one `case` arm.

### 5.3 The town's ten buildings become ten shops

`sv_town.prn` already knows which footprint the hero stands beside (`sp-town-here`, `svtn-*`). The client
sends that index (or the MUD resolves position server-side), and `zoneShopNPC(zoneID, at)` picks the nearest
merchant in reach. So "Blacksmith" and "Potions Shop" stop being the same shelf without a new command: the
existing `svshop` request just lands on a different ShopID when the hero is at a different door.

---

## 6. Tests

All headless Go, in `apps2/mud/shop_test.go`, no server socket, matching the package's existing style.

| # | Test | Asserts |
|---|---|---|
| 1 | `TestShop_SpecialtyCatalogsDiffer` | the six archetype catalogs have pairwise-different item sets; at least one item is unique to each |
| 2 | `TestShop_CrystalsNeverShelved` | no catalog contains any item whose `itemdef.Category` is `CatCrystal`, and no `*-crystal` slug reaches a shelf (the brief's line, pinned) |
| 3 | `TestShop_FiniteStockSellsOut` | buying a finite slot `MaxStock` times succeeds, the next is refused, and `Stock == 0` |
| 4 | `TestShop_UnlimitedToolNeverSellsOut` | 10 000 buys of a pickaxe still leave it purchasable and print `-` for stock |
| 5 | `TestShop_ScarcityPriceCurve` | `stock=MaxStock`→base, `stock=half`→base, `stock=half/2`→1.25×, `stock=0`→1.5×, monotone, never >1.5× |
| 6 | `TestShop_NoArbitrageLoop` | for every stock level and every slot, `buy_price > specialty_sell_price`; a buy→sell round trip strictly loses flow |
| 7 | `TestShop_SpecialtyBuyBackPaysSeventy` | selling worm sinew to the tanner pays 70% (not 50%), and it lands in the tanner's stock; selling it to the smith pays 50% |
| 8 | `TestShop_SellRestocksToSoftCapOnly` | repeated specialty selling stops adding stock at `MaxStock*2` while still paying out |
| 9 | `TestShop_RestockOneDayAndClamp` | one day rollover adds exactly `RestockRate` per finite slot and never exceeds `MaxStock`; a partial day adds nothing |
| 10 | `TestShop_RestockCatchUpIsBounded` | 40 elapsed days add `RestockRate * 8`, not 40 |
| 11 | `TestShop_StockPersistsAcrossRestart` | save → new store → load restores counts and `LastRestockDay`; a corrupt file yields full shelves, no panic |
| 12 | `TestSVSHOP_RowCarriesStockAndSoldOut` | the wire row has 5 fields per item, `-` for unlimited, `0` for sold out, and a name with a `;` still cannot break the line (the existing `svWireName` guarantee) |
| 13 | `TestSVTown_ShopRowFieldCount` *(PARENA side, if §5.1's parser change lands)* | 3-field and 5-field rows both parse; a missing stock field reads as unlimited |

---

## 7. Rollout, in the order that keeps the live economy working

1. **Data only**: add `shop_tag`/`shop_price` to the reagents in `data/items.json`, add the 13 missing items,
   add the six merchant `npcDef`s. No behaviour change yet (nothing reads the tag).
2. **Catalog assembly**: `shop.go`, `ShopSlot`/`Shop`, tag-driven builds, `zoneShopNPC`. Point the existing
   six vendor ids at their own ShopID so nothing regresses. Remove the crystal blocks from the generator.
3. **Stock semantics**: finite buy/refuse/`[SOLD OUT]`, scarcity pricing, specialty buy-back. This is the
   first player-visible change and it is server-only (the MUD text client sees it immediately).
4. **Restock + persistence**: the day pass, `var/mud-shops.json`.
5. **`SVSHOP` fields**, then the PARENA parser, then §5.2's vendor mobs and the town-door selection.
6. **Then** retire the tag-generated half of the seed (`npcVendorSeed` keeps only the TRAPX override rows,
   which are out of scope for this spec).

Steps 1-4 are testable with `go test ./apps2/mud/` and need no client rebuild — which matters because the
deployed Hamr World bundle is already older than the server (the `SVACTORS` skew noted in
`docs/2026-12-09/NOTORIOUS_MONSTER_ZONE_REPORT.md` §9). Do not add a client dependency to a step that can
ship without one.

---

## 8. Open questions

1. **Stock scope.** One shelf per shop for the whole server (this spec), or per-zone-instance? GFD's zones
   are global today, so per-shop is right; instanced Homestead zones (see `GFD_HOMESTEAD_FARMING_REPORT.md`)
   would be the first thing to break that assumption.
2. **Restock cadence.** One elemental day (1 real hour) is the natural unit and what this spec uses. A
   *20-minute weather slot* would make scarcity bite four times as often and drain 4× faster — a tuning
   decision, one constant.
3. **Guild-only reagents.** FFXI keeps some reagents behind a guild contract (the guild shop, not the town
   shop). Should the Arcane supplier's top tier be gated on `craft.Rank` or fame, or is price enough?
4. **The dock merchant's "Lv 40+ travel supplies".** Nothing in `data/items.json` is currently tagged as a
   travel good. Either the dock sells the high-tier consumables that already exist (and this becomes a
   level-gated shelf) or it needs a small new item family — that is content, not architecture, so it is
   left open rather than invented here.
