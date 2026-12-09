# True caves in GoblinFoxDragon: real chambers, real collision, real mining

**Date:** 2026-12-09
**Scope:** implementation/diagnosis report. **No game code was changed for this report.**
**Repos read:** `PARENA` (Hamr World), `GoblinFoxDragon` (`917dac5`), `SHANKPIT` (reports only).
**Question:** the Google-generated plan proposes a 32×32 byte tile cave generator, `sp_key` grid
collision, procedural 16×16 texture atlases blitted into the 640×360 framebuffer, a shared
xorshift32 seed between the Go MUD and the wasm client, and an `sp_zone` hook. Which parts fit
this codebase, which do not, and what would it actually take to turn the biome-13 “hollow” into
true caves with real mining?

**Short answer:** the destination is right, the world model in the plan is wrong. Hamr World is not
a tile grid over the framebuffer; it is a **3D box world**: the client holds at most **127 map
boxes**, draws untextured AABBs with a procedural surface shader, and collides against those boxes
with an AABB sweep. A 1,024-cell cave cannot be 1,024 boxes. It can be **40–65 merged wall boxes**
for a 48×48 cell cave (38–95 at 64×64), which fits — but only if walls are merged, the ceiling and
veins are drawn dynamically, and the layout is authored **server-side** and sent once per zone
instead of being regenerated twice.

The MUD is also zone/room-based, not tile-based. `n/s/e/w` already means zone travel
(`apps2/mud/main.go:3973-3975`), and a cave that lives inside one zone as a 2D grid has no text-side
way to walk around it. The shape that fits the existing architecture is **one cave chamber per GFD
zone**, with the existing seamless edges cut as cave mouths. Dungeon rooms already have the right
shape — six room zones per dungeon — but their exits were never wired, so five of the six rooms
are unreachable today.

Mining is the other half, and it is mostly greenfield: `gather.MiningPoint` has no coordinates
(`server/gather/mining.go:101-111`), `cmdMine` mines the first non-depleted point regardless of
where the player stands (`apps2/mud/main.go:4146-4159`), only Meadow and Swamp have any points
(`:1309-1310`). The text client has a `mine` command, but it cannot see or choose a vein; Hamr
World has no mine input at all, and neither client draws a vein.

This report gives the exact server generator, the client box builder, the renderer fix for the
missing box bottom face, the wire format, the mining data changes, the dungeon-room fix, tests,
and a phased order.

---

## 1. Google’s plan against this codebase

| Google proposal | Verdict here | Why |
|---|---|---|
| Fixed 32×32/64×64 byte grid of tile IDs in `parena_mem` | **Useful server-side; wrong as the client world** | The grid is a good generator input. The client cannot render it as tiles; it must convert merged wall cells into map boxes, and the map holds 127. |
| `sp_key` checks `grid[next_y * 32 + next_x] == 0` for collision | **Wrong name and wrong model** | `sp_key(code, down)` is an export that feeds input; movement and collision are in `sp_input.prn` / `sp_phys.prn:121-148`, against 3D AABBs. |
| Blit 16×16 stone/dirt/crystal textures into the 640×360 framebuffer | **Not how this renderer works** | The renderer software-rasterizes 3D quads (`sp_view.prn:70-95`, `sp_3d.prn:283-291`). There is no texture atlas; surfaces are procedural in `sp_3d.prn:106-139`. |
| Bake the atlas in `sp_init` | **Unnecessary** | Box faces already get a lit rim and a faint horizontal band from the shader. Cave rock can be flat colors plus that band; no 8–32 KB atlas. |
| Same xorshift32 in Go MUD and PARENA so both see the same cave | **Unnecessary for live play, useful for tests/offline** | The server can send the finished layout once. Duplicating the generator in Go and PARENA is two sources of truth that will drift. |
| Hook into `sp_zone` | **Right entry point, wrong timing assumption** | `sp_zone(seed, side, biome)` only sets pending state (`sv_zone.prn:29-36`); the rebuild is `sv-zone-apply!` (`:62-89`). Cave data has to be accepted before *or* after that rebuild, which is why the client needs `sp_cave_*` rather than piggybacking on `sp_zone`. |
| Ore and crystal tiles (2/3) in the grid | **Right idea, wrong representation** | Veins are not tiles the player walks on. They are wall nodes with an ID, position, kind, difficulty, remaining attempts and respawn time. |
| MUD sub-room per floor tile with n/s/e/w exits | **Does not fit the MUD** | The MUD has no intra-zone movement. A tile-per-sub-room would be a second movement system. A chamber per zone keeps the existing `exits` map and text commands. |
| 640×360 framebuffer | **True for the client** | But it is a 3D rasterizer output, not a tilemap. |

The useful core of the Google plan is: deterministic integer generation, room stamping, winding
corridors, loops, dead-end alcoves, ore/crystal nodes on exposed walls. All of that is worth
building. It belongs in a **server generator** that emits a compact box list, not in a client
tilemap.

---

## 2. What actually exists

### 2.1 Biome 13 already means “cave”, but it is only a color

`sv_biome.prn:10` names biome 13:

> `13 hollow (indoors: caves / mines / halls, a stand-in until the dungeon pass)`

That parenthetical is accurate. Today biome 13 is:

- a dark floor, `(70, 66, 72)` (`sv_biome.prn:24-36`);
- a dark sky/fog, top `(44, 44, 54)`, horizon `(86, 82, 92)` (`:42-47`);
- zero trees: the density `case` has no entry for 13, so the default is `0` (`:50-52`);
- no geometry at all: `sv-zone-apply!` rebuilds the city/floor, resets trees, seeds the street and
  resets the wave (`sv_zone.prn:62-89`). There is no cave builder.

The host already selects it for the right zones. `surv-biome-of` maps any zone name containing `:`
to 13, and names containing `cave`, `deeps`, `mine`, `stacks`, `archive` or `geode` to 13
(`nk_host_survival.prn:358-375`). That means:

- zone 2, the Caves, is biome 13;
- every dungeon room zone (names like `The Sealed Archive: Hall of Sealed Boxes`) is biome 13.

So the biome is reserved and reachable. It is an empty dark field with cave mobs standing on it.

### 2.2 The client world is 3D boxes, not tiles

`draw-arena!` (`sp_view.prn:70-95`) draws:

1. one big floor plane, a single quad with the floor surface (`:73-80`);
2. every map box from index 1 to `map-count`, via `draw-aabb!` (`:82-94`);
3. the mod’s dynamic world (`mod-draw-world!`, `:95`).

`draw-aabb!` (`sp_3d.prn:283-291`) sets an axis-aligned oriented-box scratch and calls
`draw-obox!` (`:270-280`), which draws **five faces: top, +X, −X, +Z, −Z. There is no bottom face.**
That is correct for boxes that sit on the ground, and wrong for a cave ceiling. This is the first
concrete engine change the cave work needs.

The surface shader (`sp_3d.prn:106-139`) has exactly three looks:

- kind 0, the floor: 40-unit and 200-unit grid lines;
- kind 1, box faces: a one-pixel lit rim plus a faint band every 1/7 of the face;
- anything else: flat base color.

There is no texture lookup and no UV atlas. A “16×16 stone texture” would require a new per-pixel
path and a new memory region; the existing band/rim shader already gives low-poly rock enough
read without it.

Collision is an AABB sweep against every map box (`sp_phys.prn:121-148`), and hitscan/tracing is
the same list (`:151-177`). A wall box blocks movement, bullets and mobs. That part is ready.

### 2.3 The binding constraint: 127 boxes, and trees already compete for them

`sv_city.prn:5` says the wasm engine holds 128 boxes. `sv-city-max-boxes` is 127 (`:27`), and
`sv-push-box!` silently refuses to add box 127 (`:33-38`). Slot 0 is the floor slab and is never
drawn (`:84-91`). So there are **126 usable boxes**.

Trees have their own reservation: `sv-trees-grow!` stops when `map-count` reaches
`127 - sv-box-reserve` = **111**, keeping 16 boxes free for barricades (`sv_trees.prn:17`,
`:60`). A cave zone has density 0, so it does not spend tree boxes; that leaves the full 110 for
cave walls plus 16 for barricades.

Per-tile boxes are therefore impossible: a 32×32 cave would need up to 1,024. The only viable
representation is **merged wall rectangles**. I wrote a small Python prototype of the proposed
carver (room stamping, 70/30 drunkard corridors, loops, alcoves, greedy maximal-rectangle merge)
to measure the actual counts. The prototype is analysis, not shipped code:

| Grid | Room/wall cells | Merged wall rects, 8 seeds |
|---|---|---|
| 32×32 | 7 rooms, 4–7 cells | 34–39 (avg 36) |
| 48×48 | 7 rooms, 4–7 cells | 34–65 (avg 46) |
| 64×64 | 7 rooms, 4–7 cells | 38–95 (avg 61) |
| 84×84 | 7 rooms, 4–7 cells | 64–127 (avg 86) |

The 64×64 grid is the useful ceiling: 10 SV units per cell, so it spans 640×640 SV inside an
840×840 zone. Even the worst of eight seeds (95 boxes) leaves 15 for barricades and props. An
84×84 grid can hit the hard cap, so it is not safe without coarsening.

This table is the reason the report recommends **64×64 cells, cap 72 rects, coarsen or fall back
if the merge exceeds it**. It is also why veins and the ceiling should be drawn through
`mod-draw-world!` rather than added as map boxes: they cost draw calls, not the map’s 127 slots.

### 2.4 GFD already has a seeded dungeon generator — for a different renderer

`server/worldapi/dungeon.go` is real and tested:

- 5–8 rooms, 5–9 cells square, gap 6–12, alternating X/Z placement (`:29-38`, `:69-102`);
- a **linear chain** room `i` → room `i+1`, straight X-then-Z corridors, width 3
  (`:90-93`, `:197-220`);
- a solid 3D grid from `y=64` to `y=68`, carved at floor level, emitted as
  `minecraft:stone_bricks` with a `minecraft:dirt` floor (`:170-239`);
- the file’s own header admits the limitation: “a seeded sequence of rectangular rooms connected
  by straight corridors in a linear chain … branching/loops is a genuinely separate, later
  improvement” (`:10-15`).

`DungeonInstanceRegistry` wraps that into scene IDs 208–255, in memory, 48 concurrent instances,
no release/expiry (`server/worldapi/dungeon_instance.go:23-49`). It is used by
`apps2/server-go`/REDGARDEN, **not** by the MUD or Hamr World.

Two traps here:

1. **Its scene IDs now collide with the MUD’s dungeon zones.** The registry comment says
   208–255 is free because existing scene usage stays below 208 (`dungeon_instance.go:38-39`), but
   `dungeonZoneBase = 208` and eight dungeon entrance zones live at 208–215
   (`apps2/mud/main.go:1850`, `:1288-1292`). Do not wire this registry into the MUD path or Hamr
   World; the ID range is no longer free.
2. **Hamr World does not consume `GET /chunks`.** There is no chunk streaming in
   `stdlib/netkit/host` or `stdlib/shankpit_survival` (searched; only protocol chunking of text
   lines exists). The block output is for the REDGARDEN client, not this renderer.

Borrow the *topology ideas* (seeded rooms, connectivity, entrance/boss ordering). Do not reuse the
block emitter or the registry.

### 2.5 The dungeon rooms exist but are unreachable

`scripts/gen_dungeons.py` builds each named dungeon as six room zones:

```
0 entrance (208+i) -N-> 1 hall -N-> 2 crossroads -E-> 3 side chamber
                                         \ -N-> 4 antechamber -N-> 5 boss hall
```

`apps2/mud/main.go:1288-1307` registers the entrance zone and all five room zones and spawns their
mobs. It never adds any entry to the `exits` map (`main.go:390-404`). `cmdLook` reads `exits`
(`:3788-3795`), `cmdGo` reads `exits` (`:3828`), and `svNearLine` reads `exits`
(`apps2/mud/svmobs.go:320-329`). So:

- `dungeon-enter 1` puts you in the entrance zone;
- there is no walkable exit from the entrance;
- rooms 1–5 exist, have mobs, and cannot be reached by walking;
- the SURVIVAL client is told every side is a wall.

This is the real “dungeon pass” that biome 13’s comment is waiting for. Fixing the exits is small
and immediately useful, before any cave geometry.

### 2.6 Mining exists, but it is positionless

The model in `server/gather/mining.go` is good: skill 0–110, 60% base success + 2%/level over
difficulty, floor 5%, cap 95%, HQ when skill exceeds difficulty by 10, weighted loot
(`:20-48`, `:132-178`). Points deplete after `MaxAttempts` and `Respawn()` exists
(`:145`), though nothing calls it on a timer.

What is missing is space:

- `MiningPoint` has `ID`, `Name`, `Difficulty`, `MaxAttempts`, `Loot`, `remaining`, `rng` — **no
  X/Y/Z, no zone** (`:101-111`);
- `MeadowMiningPoints` and `SwampMiningPoints` are the only sets (`:259`, `:283`);
- `cmdMine` takes the first non-depleted point in the zone, no distance check, no cooldown, and
  no target argument (`apps2/mud/main.go:4146-4159`);
- the `mine` command is not in the client at all: no key, no prompt, no vein drawing
  (searched `PARENA/stdlib/shankpit_survival` and `shankpit460`).

“Real mining” therefore means adding coordinates, proximity, depleting visuals, respawn, and a
text-side way to reach a vein without a grid walk.

---

## 3. The shape that fits: one chamber per zone, open edges

### 3.1 Why not one big cave inside a zone

The MUD has no intra-zone movement. The comment in `cmdAttack` is explicit: “none exists today —
n/s/e/w already means zone-to-zone travel” (`apps2/mud/main.go:3973-3975`). A 64×64 cave inside
zone 2 would be a visual space the Hamr client can walk but the text client cannot navigate. The
text client would have to learn a second movement system (grid steps, sub-rooms, pathfinding) just
for caves.

The existing architecture already gives a text-friendly dungeon: **each GFD room is a scene/zone**
(`sv_zone.prn:1-12`). The six dungeon room zones are already separate zones. The right cave is a
**chamber per zone**, joined by the existing `exits` and seamless edge travel. A dungeon becomes a
chain of rock chambers; the Caves zone becomes one large chamber. No new movement system.

### 3.2 Open edges, not narrow tunnels

The seamless-edge contract (`sv_zone.prn:3-21`) preserves the hero’s other coordinate across a
zone change: walk east out of one zone and you appear on the west edge of the next, at the same z.
That breaks if the next zone has a narrow 3-cell tunnel at x=0 and the player crossed at x=200.

So the cave chamber should **open the entire side** of the zone that has an exit. The rock face
starts a few cells inside; the open side is a wide cave mouth. This keeps x-preservation, keeps the
existing `svn-edge!` trigger, and needs no server-side arrival snapping.

For closed sides, place rock so its face is at `edge − sv-zone-margin` = **406 SV**. The existing
edge code triggers at 406 and pushes the player back to 405.8 (`sv_zone.prn:94-101`,
`:105-115`); the rock face at 406 means the player visibly touches rock instead of an invisible
barrier. The yellow see-through wall (`svn-wall-draw!`, `:209-226`) sits at 406.6, inside the rock,
so it is hidden. **No change to `sv_zone` edge logic is needed.**

Top-down sketch (SV units, not to scale):

```
                 open north side (the previous room)
      ┌──────────────────────────────────────────────┐  +420
      │            apron: floor, no boxes             │
      │   ┌──────────── mouth (full width) ────────┐  │  +320
      │   │  ██████   room A   ██████   room B     │  │
      │   │  ██  corridor  ██   ███  corridor  ██  │  │
      │   │  ██████   room C   ██████   alcove    │  │
      │   └───────────────────────────────────────┘  │  −320
      │       rock slab to the closed edge line      │
      └──────────────────────────────────────────────┘  −420
                 closed south side: rock face @ −406
```

The cave interior is a 64×64 grid of 1-GFD-unit cells, centered at the origin: ±32 GFD = ±320 SV.
Outside it, the apron runs to the zone edge. On a closed side, a slab fills 320→406 SV so there is
no walkable ring around the rock. On an open side, the grid’s outer three rows are floor so the
mouth is full-width and the player can enter anywhere.

The ceiling is one dynamic box spanning the zone at y=10 SV, drawn from below. The floor is the
existing global plane, colored by `sv-biome-floor`.

### 3.3 What this buys

- Text players walk between chambers with `north`/`south`/`east`/`west`; the MUD already knows how.
- Hamr players walk through a full-width mouth, not a teleport.
- `SVNEAR` already previews the next room (`svmobs.go:315-331`), so the client can show the
  neighboring chamber through the opening.
- The box budget is per chamber, not per dungeon.
- Dungeon rooms become real by adding exits and generating one chamber each; no instancing.

The cost: a dungeon is a chain of chambers, not one continuous cave. That is the correct trade for
this MUD.

---

## 4. Server: a new `server/cave` package

### 4.1 Why a new package

`worldapi/dungeon.go` cannot be reused as-is for this:

- it uses `math/rand` (`:3`, `:70`), which is not the integer xorshift the client can mirror;
- it places rooms only in +X/+Z (`:73-88`), so the layout grows off-center and can exceed a zone;
- it is linear by construction (`:90-93`), with no loops or alcoves;
- it emits `WorldBlock`s at y=64..68 (`:132-239`), not 2D wall rects;
- changing it risks REDGARDEN and its tests.

A new package also keeps the cave generator testable in isolation and lets it evolve without
touching the battlegrounds path.

### 4.2 API

```go
package cave

type Kind uint8

const (
    KindOre Kind = iota
    KindCrystal
    KindWater
)

type Rect struct { // GFD units, wall footprint; walls rise from y=0 to Ceil
    CX, CZ, W, D float64
}

type Vein struct {
    ID       int
    X, Z     float64 // GFD units, at the wall face
    Kind     Kind
    Max      int
    Remaining int
    // Difficulty/Loot are derived by the caller from the level band.
}

type Layout struct {
    ZoneID   int
    Seed     uint32
    Open     uint8 // bit 0 N, 1 S, 2 E, 3 W
    SpawnX   float64
    SpawnZ   float64
    Ceil     float64 // SV units (10.0)
    Rects    []Rect
    Veins    []Vein
    Anchors  [][2]float64 // room centers for mob spawns
}

func Generate(zoneID int, seed uint32, open uint8, band [2]int) Layout
func (l Layout) Walkable(x, z float64) bool // grid floor plus the open-side apron
func (l Layout) SnapToFloor(x, z float64) (float64, float64)
func (l Layout) LineOfSight(ax, az, bx, bz float64) bool
```

Coordinates inside the generator are **cells** (1 cell = 1 GFD unit = 10 SV units). `Rects` and
`Veins` are emitted in GFD units; the protocol multiplies by 10. `Ceil` is in SV units because the
client uses it directly.

### 4.3 Determinism: xorshift32, not `math/rand`

Even though the live client will receive the finished layout, the generator should be portable and
testable. A 32-bit xorshift is enough:

```go
type rng struct{ s uint32 }

func newRNG(seed uint32) *rng {
    if seed == 0 { seed = 0x9e3779b9 }
    return &rng{s: seed}
}

func (r *rng) next() uint32 {
    x := r.s
    x ^= x << 13
    x ^= x >> 17
    x ^= x << 5
    r.s = x
    return x
}

func (r *rng) intn(n int) int { return int(r.next() % uint32(n)) }
func (r *rng) chance(pct int) bool { return r.intn(100) < pct }
```

Seed choice: `uint32(zoneID)*2654435761 + 0xCAVE` (or just `uint32(zoneID)*7919+1`). It must be
non-zero and stable for a zone. Add golden vectors for seeds 1, 2, 3 so a future PARENA port can be
checked against the same fixture.

### 4.4 Generation, step by step

Constants:

| Constant | Value | Why |
|---|---|---|
| `grid` | 64×64 cells | 640×640 SV; fits ±320 with an 80–100 SV apron. |
| `cell` | 1 GFD unit = 10 SV | Rooms 5–9 cells = 50–90 SV; player is 6.47 SV tall/0.97 wide. |
| `roomMin/Max` | 5 / 9 cells | Same feel as the block generator, but fits a zone. |
| `roomTries` | 240 | Enough to place 6–8 rooms with a 2-cell buffer. |
| `corridorW` | 2 cells | 20 SV wide; two players can pass. |
| `alcoves` | 4–6 | Short spurs for crystal nodes. |
| `loops` | 2–3 | Extra non-adjacent connections, so the cave is not a pure chain. |
| `veins` | 12–16 | Enough to mine; few enough to draw. |
| `ceilSV` | 10.0 | 3.5 SV above the player’s 6.47 head. |
| `rectCap` | 72 | Leaves 38 boxes for barricades/props under 110. |

**Step 1 — fill.** `wall[y*grid+x] = true`.

**Step 2 — stamp rooms.** Pick `w,d ∈ [5,9]`, `x,y` inside a 1-cell border, reject if it overlaps
an existing room expanded by 2 cells. Carve floor. Record center. If 240 tries fail, accept what
exists (at least 4 rooms) or fall back to a deterministic ring of four rooms.

```go
type room struct{ cx, cz, w, d int }

func stampRooms(r *rng, wall []bool) []room {
    var rooms []room
    for tries := 0; tries < 240 && len(rooms) < 8; tries++ {
        w := 5 + r.intn(5)
        d := 5 + r.intn(5)
        x := 1 + r.intn(grid-w-2)
        y := 1 + r.intn(grid-d-2)
        if overlapsAny(x, y, w, d, rooms, 2) { continue }
        carveRect(wall, x, y, w, d)
        rooms = append(rooms, room{x + w/2, y + d/2, w, d})
    }
    return rooms
}
```

**Step 3 — connect the chain.** For `i = 0..len-2`, walk from `rooms[i]` center to `rooms[i+1]`
center:

- 70%: step on the axis that reduces the larger remaining delta;
- 30%: step on the other axis (if in bounds and not at the target);
- carve the cell and a 2×2 block around it (corridor width 2);
- if a step would leave the grid, take the other axis; the loop is bounded by `2*grid` steps.

This is the drunkard walk from the Google text, with a hard guarantee of termination. It produces
jagged passages while every room remains connected.

**Step 4 — loops.** For 2–3 pairs `i, i+2` (wrapping), walk a corridor between their centers, same
carver. This creates cycles, so the player can circle a rock pillar instead of backtracking through
the same corridor.

**Step 5 — alcoves.** Pick 4–6 random floor cells that have exactly one wall neighbor and at least
three floor neighbors (a corridor wall). Dig 2–3 cells straight into that wall. Mark the end cell
as a dead end; these are the preferred crystal spots.

**Step 6 — open sides.** For each open side:

- set the outer **three rows/columns** to floor (a 30 SV apron inside the grid);
- connect that band to the nearest room with a 2-cell corridor if the band does not already touch
  a room.

Because the whole side is open, x-preservation holds and no server-side arrival snap is needed.

**Step 7 — reachability.** Flood-fill from the spawn candidate over floor cells. If any floor cell
is unreachable, either carve a connection to the nearest reachable cell or fill it as wall. Assert
in tests that every remaining floor cell is reachable.

**Step 8 — border slabs.** For each closed side, add one rect from the grid edge (±32 GFD) to
±40.6 GFD (406 SV), full side length, 1.0 GFD thick. This removes the walkable ring around the
cave and puts rock at the edge trigger line. Four boxes maximum.

**Step 9 — merge walls.** Greedy maximal rectangles over the remaining wall cells:

```go
func mergeWalls(wall []bool) []Rect {
    used := make([]bool, grid*grid)
    var out []Rect
    for y := 0; y < grid; y++ {
        for x := 0; x < grid; x++ {
            if !wall[y*grid+x] || used[y*grid+x] { continue }
            x2 := x
            for x2+1 < grid && wall[y*grid+x2+1] && !used[y*grid+x2+1] { x2++ }
            y2 := y
            for y2+1 < grid {
                ok := true
                for xx := x; xx <= x2; xx++ {
                    if !wall[(y2+1)*grid+xx] || used[(y2+1)*grid+xx] { ok = false; break }
                }
                if !ok { break }
                y2++
            }
            for yy := y; yy <= y2; yy++ {
                for xx := x; xx <= x2; xx++ { used[yy*grid+xx] = true }
            }
            out = append(out, Rect{
                CX: float64(x+x2+1)/2 - float64(grid)/2,
                CZ: float64(y+y2+1)/2 - float64(grid)/2,
                W:  float64(x2-x+1),
                D:  float64(y2-y+1),
            })
        }
    }
    return out
}
```

If `len(out) > rectCap`, coarsen: rerun the merge at 2×2 cell granularity (a wall cell is wall if
any of its four children is wall), or regenerate with `seed+1`. If it still exceeds the cap, fall
back to a conservative ring + four rooms. Never send more rects than the client can hold.

**Step 10 — veins.** Scan all floor cells. For each cell with at least one wall neighbor:

- score = 3 if it has three wall neighbors (dead end), 2 if two (corner), 1 otherwise;
- candidate position = cell center + 0.45 GFD toward the wall neighbor;
- choose 12–16 with at least 3 cells between any two, weighted toward dead ends;
- kind: dead end → 60% crystal, 40% ore; corner → 50/50; face → 85% ore, 15% crystal;
- id = 1..N in scan order; `Max` = 6 + band tier (6–10);
- `Remaining = Max`.

Crystal nodes are the reward for exploring the alcoves the Google text describes. Ore is the
bread-and-butter node on ordinary walls.

**Step 11 — spawn and anchors.** For each open side, the spawn is that side’s center **inside the
grid**, at ±31 GFD (±310 SV), on the open band; the client’s seamless arrival at ±38 GFD (±380 SV)
is on the apron just outside the grid, so `Walkable` must return true for the apron rectangle on an
open side as well as for grid floor. If there is no open side, spawn at room 0’s center. Room
centers are the mob anchors; `DungeonRoomSpawns` should use them instead of a ring at the origin.

**Step 12 — emit.** Convert cell coordinates to GFD floats, multiply by 10 for the wire, and send.
`Ceil = 10.0` SV.

### 4.5 The box-count test is mandatory

Add a test that generates 10,000 seeds and asserts:

- `len(Rects) <= 72`;
- every wall cell is covered exactly once (no overlaps, no gaps);
- no rect overlaps a floor cell;
- `Walkable` is true on every floor cell and false inside every rect;
- every floor cell is reachable from the spawn;
- every vein is adjacent to a walkable cell.

If a seed violates the cap, the generator’s fallback must engage; a test failure is better than a
client silently dropping walls.

### 4.6 Where the server calls it

Add a `caves map[int]*cave.Layout` and `caveMines map[int][]*gather.MiningPoint` to the world, or
extend the existing `minePoints` map. Build lazily:

```go
func (w *world) caveFor(zoneID int) *cave.Layout {
    if l, ok := w.caves[zoneID]; ok { return l }
    open := uint8(0)
    for dir, _ := range exits[zoneID] { open |= dirBit(dir) }
    band := caveBand(zoneID) // DungeonLevelBands, room.Level, or 0..20 for zone 2
    l := cave.Generate(zoneID, uint32(zoneID)*7919+1, open, band)
    w.caves[zoneID] = &l
    w.caveMines[zoneID] = gather.CaveMiningPoints(&l, band)
    return &l
}
```

`caveZone(zoneID)` is true for zone 2, 208–215, and any `mob.DungeonRoomFor(zoneID)` match. The
host’s name-based biome mapping already covers the same set, so the two agree without a new
registry.

Build the first zone’s cave at world init for zone 2 to avoid a hitch on first entry. Dungeon
chambers can generate on first entry; each is one 64×64 pass, microseconds, but do it before the
player is transferred if you want no frame spike.

---

## 5. Client: `sv_cave.prn`

### 5.1 Memory layout

The SV region starts at `sv-base = 524288` (`sv_mod.prn:24`). Existing allocations:

- box colors: 0..511 (128 × 4) (`sv_city.prn:30`);
- trees: +6144, 48 × 32 = 1536 bytes, ends +7680 (`sv_trees.prn:14`);
- barricades: +7680, 16 × 16 = 256 bytes, ends +7936 (`sv_trees.prn:12`);
- dungeon name: +67584 (`sv_zone.prn:26`);
- neighbour preview: +20480 (`sv_zone.prn:118`).

Use the gap between 7936 and 20480:

| Offset | Size | Contents |
|---|---|---|
| 8192 | 96 × 20 = 1920 | cave rects: `cx, cz, w, d, color` (5 × F32/I32) |
| 10240 | 24 × 24 = 576 | veins: `id, x, z, kind, remaining, tint` (6 × 4 bytes) |
| 10816 | 16 | header: `nrects, nveins, ceil, spawnx, spawnz, state` |

`svc-base` = `+8192`, `svc-vein-base` = `+10240`. Both are below `svn-base` (20480), so the
neighbour preview does not collide.

### 5.2 Building boxes

Add `sv_cave.prn`:

```lisp
;; reserve these G words for the cave header (692-694 are the zone position words)
(defn g-svc-nrects [] : I32 700)
(defn g-svc-nveins [] : I32 701)
(defn g-svc-ceil   [] : I32 702)
(defn g-svc-state  [] : I32 703)

(defn svc-rect [(i : I32) (k : I32)] : I32
  (+ (sv-base) (+ 8192 (+ (* i 20) (shl k 2)))))

(defn sv-cave-build! [] : Unit
  (when (and (sv-meadow?) (= (gi (g-sv-biome)) 13) (> (gi (g-svc-nrects)) 0))
    (let [ceil (gf (g-svc-ceil))
          n (min-i (gi (g-svc-nrects)) 96)]
      (dotimes [i n]
        (sv-push-box!
          (loadf32 (svc-rect i 0))
          (/ ceil 2.0)
          (loadf32 (svc-rect i 1))
          (loadf32 (svc-rect i 2))
          ceil
          (loadf32 (svc-rect i 3))
          (load32  (svc-rect i 4))))
      (gi! (g-rock-hi) (map-count)))))
```

Call it from `sv-zone-apply!` after `sv-city-init!` and **before** `sv-trees-reset!`
(`sv_zone.prn:68-70`). `sv-city-init!` resets `g-box-n` to 0 and pushes the floor slab at slot 0
(`sv_city.prn:84-91`); cave zones are `sv-meadow?` true, so it adds no city blocks and no edge
walls (`:84-118`). The cave rects then occupy slots 1..N. Trees see density 0 and add nothing.

If the `SVCAVE` data arrives **after** the zone was built (a slow socket, a reload), the host calls
`sp_cave_done`, which calls `sv-cave-build!` again. The safe case is the first arrival, before the
player has built a barricade: clear the cave-owned boxes and rebuild them, keeping slot 0.

```lisp
(defn sv-cave-rebuild! [] : Unit
  (do (gi! (g-sv-zpend) 0)          ; do not re-run the whole zone apply
      (gi! (g-box-n) 1)             ; keep slot 0, the floor slab
      (sv-cave-build!)))            ; also sets g-rock-hi to the new box count
```

This preserves the player, wood, wave and cooldowns. **Barricades are the caveat:** they own map
boxes after the cave rects (`sv_trees.prn:12-17`), so resetting `g-box-n` to 1 frees their boxes
and leaves their stored indices dangling. If a barricade exists, do a full `sv-zone-apply!`
instead (set `g-sv-zpend`): it frees the barricade boxes correctly, resets the wave, and keeps
wood and weapons (`sv_zone.prn:7-8`, `:62-89`). In practice the normal path should avoid this:
send `SVCAVE` immediately after `SVZONE`, and request `svcave` on zone sync before the first
`sv-zone-apply!` runs. The rebuild is the fallback for a slow socket, not the primary path.

### 5.3 Colors

`sv-push-box!` stores one color per box (`sv_city.prn:33-38`), and `mod-box-color` returns it for
map 3 (`sv_mod.prn:362`). Use a small cave palette derived from the seed:

| Element | RGB | Note |
|---|---|---|
| rock base | `(52, 56, 64)` | slate |
| rock light | `(66, 70, 78)` | every 3rd rect |
| rock warm | `(62, 56, 50)` | ore-bearing bands |
| rock mossy | `(56, 64, 54)` | near open edges |
| rock violet | `(48, 44, 62)` | crystal rooms |

Pick per rect with a hash of its index and the zone seed, so two caves do not look identical. The
shader’s rim and band (`sp_3d.prn:135-138`) gives the slabs a chiseled, stratified look without any
texture memory.

### 5.4 Ceiling, and the bottom-face fix

Add the sixth face to `draw-obox!` (`sp_3d.prn:270-280`):

```lisp
(draw-face! (- 0.0 yx) (- 0.0 yy) (- 0.0 yz) hh
            xx xy xz hw
            zx zy zz hd)
```

`draw-face!` already culls by facing (`:257-262`), so the bottom face only draws when the camera is
below the box. `face-light (0,-1,0)` evaluates to 150, the darkest shade, which is right for a
ceiling (`:246-248`).

Draw the ceiling dynamically in `sv-draw-world!`, before the props (`sv_mod.prn:413-437`):

```lisp
(when (and (= (gi (g-map-id)) 3) (= (gi (g-sv-biome)) 13))
  (draw-aabb! 0.0 (+ (gf (g-svc-ceil)) 1.0) 0.0
              840.0 2.0 840.0
              (rgb 30 28 34) 1))
```

This is one box, drawn every frame, not a map box: it costs no budget and no collision. The player
cannot jump 10 SV, so there is no need for a physical ceiling. If a future jump pad exists, add a
map box or clamp `p-y` in caves.

**Important:** do this renderer change before enabling caves. Without the bottom face the ceiling
is invisible and the cave looks like an open dark field with rocks; the “true cave” reads as a
bug.

### 5.5 Floor

The floor is one plane with `set-surface! (floor-color) 0 0.0 0.0` (`sp_view.prn:73`). Kind 0
draws 40/200-unit grid lines (`sp_3d.prn:110-128`), which look like a worked stone floor, not a
cave. Two options:

- accept it as a flagged stone floor (zero engine change);
- add `mod-floor-kind` (default 0) and use it in `sp_view.prn:73`; survival returns 2 for biome 13,
  which is the flat-color path. This is a one-line engine hook plus one-line mod override.

Recommend the hook if the grid reads wrong in play; it is cheap.

### 5.6 Veins

Do **not** add veins as map boxes. Draw them in `sv-draw-world!`:

```lisp
(dotimes [i (gi (g-svc-nveins))]
  (let [rem (load32 (svc-vein i 4))]
    (when (> rem 0)
      (let [x (loadf32 (svc-vein i 1))
            z (loadf32 (svc-vein i 2))
            k (load32  (svc-vein i 3))]
        (when (sv-near? x z)
          (draw-aabb! x 2.6 z 1.6 2.4 1.6 (svc-vein-color k rem) 2)
          (when (= (mod (gi (g-ticker)) 45) 0)
            (draw-aabb! x 3.9 z 0.35 0.35 0.35 (rgb 255 248 220) 2)))))))
```

- `kind 2` uses the flat shader path (`sp_3d.prn:139`), so the crystal keeps its bright color
  instead of the rock rim/band.
- Ore colors: copper `(176, 112, 62)`, iron `(154, 156, 166)`, silver `(206, 210, 218)`, gold
  `(226, 186, 86)`; crystal `(124, 226, 156)` earth, `(104, 188, 226)` water.
- Dim the color when `remaining <= 1`; skip drawing when 0. The server’s `SVVEIN` updates the
  remaining count, so the visual matches authority.
- The sparkle is one extra tiny box every 45 ticks, not an animation frame or a texture.

The wall behind the vein blocks movement, so the player cannot walk through the node. The vein box
itself is decorative; no collision is needed.

### 5.7 Prompt and input

Use F, which is already defined (`sp_input.prn:81`) and unused in survival (searched `kc-f`). E is
the ability key and would conflict.

Add to the HUD in `sv_ui.prn` (or the existing prompt area):

```
F  Mine copper vein (3 left)
```

shown when `sp_mine_near` returns a vein within reach. `sp_mine_near` scans the vein table, checks
distance in SV units (reach 40 SV = 4 GFD) and an optional facing dot product, and returns the
index or 0.

On key hit:

```lisp
(when (and (key-hit? (kc-f))
           (= (gi (g-svu-open)) 0)
           (> (sp_mine_near) 0))
  (gi! (g-svc-minereq) (sp_mine_near)))
```

The host polls `sp_mine_req` each frame (near the attack relay,
`nk_host_survival.prn:1091-1099`) and sends `mine <id>`; it resets the request. The server
validates distance against `p.pos` before mining. The client never decides the loot or the
remaining count.

### 5.8 Zone integration and request

`sp_zone` should clear the cave header (`g-svc-nrects=0`, `nveins=0`). After the host sends
`sp_zone` and `svnear` (`nk_host_survival.prn:398-404`), it also sends `svcave`. The server replies
with chunked `SVCAVE` lines. The host writes them into the wasm’s cave tables (via `sp_cave_*`
exports or by writing at `sp_cave_addr`) and calls `sp_cave_done` on the last chunk. If the zone
is still pending, `sp_cave_done` only stores the data; `sv-zone-apply!` builds it. If the zone is
already built, `sp_cave_done` calls `sv-cave-rebuild!`.

Offline play has no `SVCAVE`; biome 13 only occurs online, so the offline Meadow (biome 1) is
unaffected. If a future offline cave is wanted, port the xorshift generator to `sv_cave.prn` and
use the golden fixtures, but that is not needed for v1.

---

## 6. Wire protocol

### 6.1 `SVCAVE`

One request per zone, chunked like `SVACTORS` (`nk_host_survival.prn:824-833`). Format:

```
SVCAVE <epoch> <zone> <seq>/<total> <nrects> <nveins> <spawnx> <spawnz> <ceil>;B,cx,cz,w,d;...;V,id,x,z,kind,rem;...
```

- All coordinates are **SV units**, one decimal. The server multiplies GFD by 10 once.
- `epoch` is the `SVZONE` epoch; a line from an older epoch is dropped.
- `seq/total` allows chunking on `;` boundaries at ~900 bytes, matching the existing text-chunk
  convention. The host joins the bodies and applies at `seq == total`.
- `B` entries are wall rects: center x, center z, full width, full depth.
- `V` entries are veins: numeric id, x, z, kind (0 ore, 1 crystal, 2 water), remaining.
- `ceil` is 10.0; the client uses it for wall height and ceiling.
- If a zone has no cave, send nothing (or `SVCAVE ... 0 0 ...`); the client leaves the field
  empty.

Example (one chunk):

```
SVCAVE 7 2 1/1 3 1 0.0 380.0 10.0;B,-260.0,-120.0,80.0,40.0;B,40.0,-40.0,120.0,60.0;B,220.0,180.0,60.0,100.0;V,1,-218.0,-98.0,0,8
```

Why not send a seed and have the client regenerate:

- the server must know vein positions and remaining counts anyway;
- a second generator in PARENA is a second source of truth and a bit-exact cross-language risk;
- the payload is ~1–2 KB once per zone, not per frame;
- future per-instance dungeon seeds do not need to be exposed to the client.

Keep the xorshift generator deterministic and tested so an offline client port remains possible,
but do not make live play depend on it.

### 6.2 `SVMINE` and `SVVEIN`

```
SVMINE <zone> <id> <remaining> <item> <qty> <hq> <skill>
SVVEIN <zone> <id> <remaining>
```

- `SVMINE` goes to the miner after a successful or failed attempt. `item` is a display name with
  spaces replaced; `qty`; `hq` 0/1; `skill` one decimal.
- `SVVEIN` updates the visual remaining count. Send it to the miner always, and to the zone when a
  node depletes or respawns (so other players see the crystal dim/return). Neither line exists
  today; both are new. The zone field lets the host drop a line that belongs to the room it just
  left, the same way `SVMOBS` carries its zone (`svmobs.go:189`).
- On depletion: `SVVEIN <zone> <id> 0`; on respawn: `SVVEIN <zone> <id> <max>`.
- Errors stay as ordinary text (`cmdMine` already sends text), so no new error frame is needed.

The host appends `SVMINE`/`SVVEIN` to `surv-on-gfd!`’s switch (`nk_host_survival.prn:1059-1066`).
`SVMINE` shows a toast/message and writes the remaining; `SVVEIN` writes the table. The zone field
lets the host drop a line for a room it just left, the same way `SVMOBS` carries its zone
(`svmobs.go:189`).

---

## 7. Mining, for real

### 7.1 Extend the model

```go
type VeinKind uint8

const (
    VeinOre VeinKind = iota
    VeinCrystal
    VeinWater
)

type MiningPoint struct {
    ID         string
    Name       string
    ZoneID     int
    X, Y, Z    float64 // GFD units
    Kind       VeinKind
    Difficulty float64
    MaxAttempts int
    Loot       []LootEntry
    remaining  int
    RespawnAt  time.Time
    rng        *rand.Rand
}
```

Keep `Mine`, `SuccessChance`, `HQChance`, `rollLoot` unchanged. Add:

```go
func (p *MiningPoint) Remaining() int
func (p *MiningPoint) Depleted() bool
func (p *MiningPoint) Respawn(now time.Time)
func (p *MiningPoint) Due(now time.Time) bool
```

`Respawn` already exists (`:145`) and just resets `remaining`; extend it to clear `RespawnAt`.

`NewVein(id, zoneID, x, z, kind, difficulty, max, loot, seed)` constructs one. Existing
`NewPoint` can call it with zero coordinates for Meadow/Swamp.

### 7.2 Cave loot

Use existing item IDs (`mining.go:45-55`). Suggested bands:

| Band | Ore table (weight) | Crystal table |
|---|---|---|
| 0–20 | copper 50, tin 30, iron 15, earth 5 | earth 80, water 20 |
| 20–45 | iron 45, copper 25, silver 20, earth 10 | earth 55, water 45 |
| 45–70 | silver 40, iron 30, gold 20, earth 10 | earth 50, water 50 |
| 70+ | gold 45, silver 35, iron 15, earth 5 | earth 40, water 60 |

HQ entries: copper→iron, iron→silver, silver→gold, earth/water→double quantity. Difficulty =
`bandLow + 2*roomIndex`, clamped to 110. `MaxAttempts` 6–10; respawn 10–15 minutes. A crystal node
gives crystals only; an ore node gives ore only. Do not add new ore IDs in v1; the inventory and
`OreName` already know these (`:57-74`).

### 7.3 `cmdMine` rewrite

The command switch starts at `apps2/mud/main.go:2757`; the `mine` case is at `:2811`. Change it to
pass the argument. New behavior:

```go
func cmdMine(p *player, arg string) {
    set := gw.mineSetFor(p.zoneID) // cave points with positions, or legacy 0/3
    if len(set) == 0 { p.send("There are no mining points in this zone."); return }

    var pt *gather.MiningPoint
    if arg != "" {
        pt = findVein(set, arg) // numeric index from prospect, or id/name prefix
        if pt == nil { p.sendf("No vein %q here. Try 'prospect'.", arg); return }
    } else {
        pt = nearestVein(set, p.pos, gather.MineReach)
        if pt == nil { p.send("No vein within reach. Try 'prospect'."); return }
    }
    if pt.Depleted() { p.sendf("%s is mined out. It will recover.", pt.Name); return }
    if now.Before(p.nextMine) { p.send("You need a moment before swinging again."); return }

    y, err := pt.Mine(p.miningSkill)
    p.nextMine = now.Add(1500 * time.Millisecond)
    // existing messages, inventory, noteGain, skill, crisis ...
    svMine(p, pt, y)
}
```

- `MineReach` = 3.5 GFD (35 SV). The player must stand at the wall; the vein is on the wall face.
- The old `cmdMine` loop over `points` (`:4153-4159`) goes away for caves; legacy zones can keep
  the old first-point behavior in v1 to avoid regressing Meadow/Swamp, which have no coordinates.
- `p.nextMine time.Time` is new; add it to `player`.
- The server is authoritative: `SVMINE` reports the actual result and remaining; the client never
  predicts a yield.

### 7.4 Text parity: `prospect` and `approach`

The MUD cannot walk a grid, so give text players an explicit abstraction:

```
prospect
  A copper vein, 14 paces north-east (8 left, difficulty 12; your skill 9).
  A crystal node, 22 paces south, in a dead-end alcove (10 left, difficulty 18).

approach 1
  You make your way to the copper vein.
```

- `prospect` lists the zone’s veins sorted by distance from `p.pos`, with a compass bearing,
  remaining, difficulty, and whether it is a dead end.
- `approach <n|id>` sets `p.pos` to a floor point 1.5 GFD from the vein and sends `SVPOS` if the
  player is a Hamr client; then the normal `mine` proximity succeeds. This mirrors the existing
  auto-approach in `cmdAttack`, which sets `p.pos = found.Pos` when out of melee range
  (`main.go:3979-3981`). It is an abstraction, not a hidden teleport: the message says what
  happened.
- `look` adds a “Mining veins here: …” line for the current zone, using the same list.
- Hamr players ignore `approach`; they walk.

This is the honest bridge between a zone/room MUD and a continuous 3D client. It is also why the
chamber-per-zone design is better than a 2D maze: the text side only needs a list of nodes in the
room, not a pathfinding grid.

### 7.5 Respawn

Add a one-second tick under `gw.mu`:

```go
func (w *world) tickVeins(now time.Time) {
    for zoneID, set := range w.caveMines {
        if !w.zoneHasPlayers(zoneID) { continue }
        for _, p := range set {
            if p.Depleted() && p.Due(now) {
                p.Respawn(now)
                w.broadcastVein(zoneID, p)
            }
        }
    }
}
```

Wire it into `tickAll` (`main.go:1852`). Existing `MiningPoint.Respawn` (`mining.go:145`) was
never called; this is the first caller. Depletion sets `RespawnAt = now + 12*time.Minute` (or per
kind). The client sees `SVVEIN` and redraws.

Persistence: these points are in memory. A server restart refills every cave. That is acceptable
for v1 and matches the existing Meadow/Swamp behavior; note it in the deploy notes. Persisting to
IDUNA is a separate change and should not block the cave pass.

### 7.6 Anti-cheat and limits

- Check distance server-side on every `mine` when `p.svSync`; tolerance 0.5 GFD for `svpos`
  rounding.
- Cooldown 1.5 s per player.
- The client sends `mine <id>`; the server resolves the id in the current zone and ignores ids from
  another zone.
- `svpos` already clamps and rate-limits movement (`svmobs.go:62-85`); do not trust a client-side
  “remaining” count.
- Do not let `approach` be used as a combat teleport: only to a vein, only when no mob is aggroed
  on the player, and with a short cooldown. Reuse the `cmdAttack` pattern but add the guard.

### 7.7 What about Meadow and Swamp

They already have mining points but no coordinates (`MeadowMiningPoints` at `:259`,
`SwampMiningPoints` at `:283`). Do **not** convert them in the same change. Keep the legacy
“first non-depleted point in the zone” path for zones 0 and 3 in v1, and apply proximity only to
cave zones. Then, once `prospect`/`approach` are proven, give Meadow/Swamp three real positions and
delete the legacy branch. This avoids breaking the only mining that currently works.

---

## 8. Dungeons: make the six rooms real

### 8.1 Wire the exits first

Add a generated table (or an `init()` merge) mapping the topology from `scripts/gen_dungeons.py`:

| From | Exit | To |
|---|---|---|
| 208+i | north | 301+i*10 (room 1) |
| 301+i*10 | south | 208+i |
| 301+i*10 | north | 302+i*10 |
| 302+i*10 | south | 301+i*10 |
| 302+i*10 | east | 303+i*10 |
| 302+i*10 | north | 304+i*10 |
| 303+i*10 | west | 302+i*10 |
| 304+i*10 | south | 302+i*10 |
| 304+i*10 | north | 305+i*10 |
| 305+i*10 | south | 304+i*10 |

That is the exact chain the generator documents. Add it to `exits` (`main.go:390-404`) at init, or
emit `DungeonRoomExits` from `gen_dungeons.py` into `dungeon_rooms_gen.go` and merge it. Then
`cmdGo`, `cmdLook`, and `svNearLine` all work with no other changes.

This is a **pre-requisite** for dungeon caves. Without it, only the entrance zone is reachable, so
five-sixths of the cave work would be invisible.

### 8.2 One chamber per room zone

For each zone in a dungeon:

- band = `room.Level`;
- open sides = the exits you just wired;
- seed = `zoneID` based;
- generate the chamber;
- spawn mobs at room anchors, not at the origin ring;
- veins by band.

Room 0 (entrance) has one open side; room 1 is a pass-through with two; room 3 (side chamber) has
one; room 5 (boss) has one. The chamber shapes follow the graph, so the dungeon feels like a chain
of caves rather than six copies of the same room.

### 8.3 Spawns

`DungeonRoomSpawns` currently places groups on a ring of radius 6 GFD and the boss/elite at
`(0, -8)` (`server/mob/dungeon_rooms.go:118-130`). In a generated chamber, those points can be
inside rock. Change it to:

- take a `cave.Layout` (or an anchor list) for the zone;
- place the group around a room anchor, not the origin;
- validate each position with `layout.Walkable`; if blocked, snap to the nearest floor cell;
- place the boss at the largest room’s center, not `(0,-8)`.

`CavesSpawns` has the same problem: its hand-placed bats/spiders/skeletons are at ±18 GFD
(`server/mob/caves.go:101-140`), which may be rock. Validate and snap them too. The mob’s Y is not
sent to Hamr (`svMobsLine` sends x,z only, `svmobs.go:186-187`), so bats are visually ground mobs;
that is an existing limitation, not a cave regression.

### 8.4 Mob pathing

`tickMob` moves in a straight line toward the target (`server/mob/mob.go:501-504`) and straight home
when returning (`:522-528`). In a cave, mobs will walk through walls. Add a blocker:

```go
type Registry struct {
    // ...
    Blocked func(x, z float64) bool
    Visible func(ax, az, bx, bz float64) bool
}
```

Pass them into `tickMob`. Replace the direct assignment with an axis-separated step:

```go
func stepBlocked(from, to Pos, blocked func(x, z float64) bool) Pos {
    if blocked == nil { return to }
    if !blocked(to.X, to.Z) { return to }
    if !blocked(to.X, from.Z) { return Pos{X: to.X, Z: from.Z, Y: to.Y} }
    if !blocked(from.X, to.Z) { return Pos{X: from.X, Z: to.Z, Y: to.Y} }
    return from
}
```

This gives wall sliding and stops the worst phasing. It is not A*; a greedy step can still get
stuck in a U-shaped alcove. That is acceptable for v1; add A* over the cave grid later if mobs
look stupid. A nil `Blocked` preserves every existing test and non-cave zone.

Add `Visible` to the idle aggro scan (`mob.go:459-468`), so a skeleton cannot aggro through 20 SV of
rock. For caves, implement it with a Bresenham walk over the cave grid; for other zones, leave it
nil.

### 8.5 Do not use the block instance registry

`DungeonInstanceRegistry` allocates scene IDs in 208–255 and serves `WorldBlock`s
(`dungeon_instance.go:46-160`). Hamr does not fetch chunks, and the ID range overlaps the MUD’s
dungeon zones. Use the MUD’s persistent zone path (`main.go:1153-1162`) and the chamber generator.
Per-party instancing stays future work.

---

## 9. Tests and verification

### Go

`server/cave`:

- determinism: same `(zoneID, seed, open, band)` → `reflect.DeepEqual`;
- 10,000 seeds: rect count ≤ 72, every wall cell covered once, no floor overlap;
- flood fill: every floor cell reachable from spawn; spawn is floor;
- veins: on a floor cell adjacent to a wall, minimum spacing, count in 12–16, ids unique;
- open/closed edges: open side has floor at the outer row; closed side has a rect at 406 SV;
- `Walkable`, `SnapToFloor`, `LineOfSight` unit tests (wall between points → false).

`apps2/mud`:

- dungeon exit table reaches room 5 from 208 for all 8 dungeons (BFS);
- `cmdMine` nearest/proximity/reach/cooldown/depletion/respawn; wrong-zone id rejected;
- `prospect` ordering and bearings; `approach` moves to a walkable point;
- `SVMINE`/`SVVEIN` strings contain the zone and parse;
- mob step never enters a blocked cell; nil blocker preserves old movement tests.

### PARENA

There is no `burrow`/`parena` binary in this environment, so these are code-review/manual checks,
not run here:

- `sv-cave-build!` pushes exactly N boxes and stops at 96;
- a late `sp_cave_done` rebuilds boxes without resetting the player/wood/wave;
- collision holds on every wall; the mouth is passable; the ceiling is visible;
- `F` near a vein sends `mine <id>`; the prompt disappears when out of reach;
- 60 boxes + ceiling frame time is not worse than the city’s 127 boxes (measure, do not assume).

### Protocol

- chunk reassembly at a `;` boundary; a truncated chunk is rejected;
- stale epoch is dropped;
- more than 96 rects is refused with a visible error, not a silent wall gap;
- `SVCAVE` for a non-cave zone is ignored.

### Manual play

Zone 2: walk south from Meadow, see the mouth, collide with rock, look up at the ceiling, find a
vein, mine it, watch it dim, wait for respawn. Dungeon 1: `dungeon-enter 1`, walk north through all
six chambers to the boss. Text: `prospect`, `approach 1`, `mine`.

No live browser, no IDUNA token, and no wasm build are available here; those checks remain for the
implementer.

---

## 10. Phased implementation

**Phase 0 — dungeon exits (small, independent).**
Add the exit table for 208–215 / 301–375; test reachability. This makes existing dungeons walkable
before any geometry.

**Phase 1 — `server/cave` generator (server only).**
New package, xorshift, rooms/corridors/loops/alcoves, merge, veins, tests, 10k-seed cap. Dump ASCII
maps in tests. No client or protocol change.

**Phase 2 — `SVCAVE` + client walls (zone 2 only).**
Server sends the layout after `svnear`; host parses and writes; `sv_cave.prn` builds boxes; zone 2
becomes a rock chamber with a full-width north mouth. No ceiling, no veins yet. Verify collision and
budget.

**Phase 3 — renderer bottom face + ceiling + floor kind.**
Add the sixth face, draw the ceiling dynamically, optional `mod-floor-kind`. Verify from inside.

**Phase 4 — real mining.**
Positions on `MiningPoint`, cave loot, `cmdMine` rewrite, cooldown, `prospect`/`approach`, respawn
tick, `SVMINE`/`SVVEIN`, vein draw, F prompt, host relay. Keep Meadow/Swamp on the legacy path.

**Phase 5 — dungeon chambers.**
Generate a chamber per room zone, wire spawns to anchors, add mob blocking/LOS, enable for all
eight dungeons. Roll out one dungeon first.

**Phase 6 — polish.**
Respawn persistence, vein sparkle, HUD polish, dungeon-specific palettes, optional offline
generator port.

Deploy order: server behind a flag (`CAVE_V1=1`) first, client second. The client must tolerate an
old server (no `SVCAVE` = empty field) and the server must tolerate an old client (no `svcave`
request = no cave data sent). Enable zone 2, then dungeon entrances, then room chains. Rollback is
the flag: turn it off and the field is the old dark plane.

---

## 11. Risks and what would bite

| Risk | Why | Mitigation |
|---|---|---|
| Box budget overflow | A bad seed merges into >110 rects; `sv-push-box!` silently drops walls, opening holes. | Cap at 72, coarsen/fallback, 10k-seed test, client refuses >96. |
| Invisible ceiling | `draw-obox!` has no bottom face (`sp_3d.prn:270-280`). | Add the sixth face before enabling caves. |
| Text players stranded | The MUD has no intra-zone movement (`main.go:3973-3975`). | `prospect`/`approach`; do not gate zone 2 behind a grid. |
| Mobs through rock | `tickMob` moves straight (`mob.go:501-504`). | Axis-separated blocked step; LOS aggro; nil preserves old zones. |
| Meadow/Swamp mining regression | Adding proximity to positionless points makes them unreachable. | Cave-only proximity in v1; convert Meadow/Swamp after `approach` works. |
| Dungeon exits change traversal | The exit table is the only path; a wrong direction strands players. | Generate it from the topology table; BFS test for all 8 chains. |
| `svpos` clamp vs edge | Server clamps ±40 GFD (400 SV); client edge is 420 (`sv_city.prn:26`, `svmobs.go:62-63`). | Full-side mouths; no narrow tunnels; existing edge trigger at 406. |
| Ceiling overdraw | One 840×840 quad every frame. | Profile; if needed, split into 4 quads or draw a nearer box. |
| First-entry hitch | 64×64 generation on a zone transfer under `gw.mu`. | Pre-generate zone 2 at init; generate dungeon chambers before transfer or cache. |
| ID collision | `DungeonInstanceRegistry` uses 208–255; the MUD uses 208–215 (`dungeon_instance.go:46-49`, `main.go:1850`). | Do not wire the registry into this path. |
| Restart refills veins | Points are in memory. | Document; IDUNA persistence later. |

---

## 12. Verified vs inferred

**Verified in code (file:line):**

- biome 13 is a dark color/tree treatment only (`sv_biome.prn:10`, `:42-52`);
- host maps `:` and cave/mine/deeps names to 13 (`nk_host_survival.prn:358-375`);
- the renderer draws 3D AABBs, and `draw-obox!` omits the bottom face (`sp_view.prn:70-95`,
  `sp_3d.prn:270-291`);
- the shader has no texture atlas (`sp_3d.prn:106-139`);
- the map cap is 127 and trees reserve 16 (`sv_city.prn:5`, `:27`, `sv_trees.prn:60`);
- collision/raycast use the box list (`sp_phys.prn:121-177`);
- zone edges rebuild through `sv-zone-apply!` (`sv_zone.prn:62-102`);
- dungeon rooms exist but `exits` has no entries for them (`main.go:390-404`, `:1288-1307`);
- `DungeonInstanceRegistry` uses 208–255 and emits blocks (`dungeon_instance.go:46-160`);
- `MiningPoint` has no coordinates and only zones 0/3 have points (`mining.go:101-111`,
  `main.go:1309-1310`);
- `cmdMine` picks the first non-depleted point with no distance check (`main.go:4146-4159`);
- there is no client mine input or vein draw (searched `PARENA/stdlib/shankpit_survival` and
  `shankpit460`);
- mob movement is straight-line (`mob.go:501-528`).

**Inferred / not run here:**

- the 34–95 rect counts are from a Python prototype of the proposed carver, not the Go
  implementation;
- frame cost of 60 boxes + a ceiling is assumed to be no worse than the city’s 127 boxes; it must be
  measured in the wasm build;
- no live browser, IDUNA token, `burrow`/`parena` binary, or wasm build was available, so no visual
  or play verification was done;
- the exact feel of the mouth/apron and the 10 SV ceiling needs a play pass; 10 SV is 3.5 SV above
  the player’s 6.47 height, which should read as a low cave, but it is a design number, not a
  measured one.

The shortest honest version: **the client cannot be a tilemap, but it can be a cave made of ~60
merged rock boxes with a drawn ceiling and drawn veins; the server can generate that layout once
per zone; and mining becomes real the moment a vein has an X/Z, a reach check, and a respawn timer.**
