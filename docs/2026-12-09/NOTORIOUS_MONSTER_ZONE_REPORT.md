# Notorious monsters in the starter zones: why they stand still and cannot be hit

**Date:** 2026-12-09
**Scope:** Hamr World (`wotan.okemily.com/GFD/hamr/`) fighting GoblinFoxDragon's notorious monsters in
Meadow, Swampville, Caves and Hills. Why the Swampville NMs cannot be attacked, why one of them reads as
the wrong name, and why the Bone Knight in Caves is always standing there.
**Status:** diagnosis only — **no code changed**. Every claim has a file:line, and §10 has the commands to
re-check it.

---

## 1. TL;DR

There are **three separate server bugs** in the NM spawn path, plus one client consequence:

1. **NMs are spawned with `SceneID: 0`.** `nmMobFor()` never sets a scene or a position, and
   `Registry.Spawn()` does not default it. Every NM in zones 1/2/3 therefore carries `SceneID 0`.
   `ReadyToSwing()` refuses any mob whose `SceneID` differs from the player's zone
   (`server/mob/mob.go:576-578`), and the SURVIVAL loop deliberately swallows that specific error
   (`apps2/mud/main.go:2012-2013`). **No swing ever lands, and the client is told nothing.**
   The Meadow's King Worm is the one starter NM that works — because zone 0 *is* the zero value.

2. **NMs are spawned at the origin (0,0), not next to their placeholder.** `nmMobFor()` leaves `Pos` and
   `HomePos` zero. Caves' own spawn point is `(0,4,0)` (`server/zone/zone.go:76`), so the Bone Knight
   stands on the exact spot the room puts you. In Swampville, `nm-marsh-leech` (Lady Sanguine) and the
   data-driven `nm-slime-king` (Blorp the Slime King) both stand on the same point.

3. **NMs are put in the ordinary 60-second corpse queue.** `resolveKill()` queues every non-HNM for a
   `respawnDelay = 60s` revive at `HomePos` (`apps2/mud/main.go:1461-1468`, `:2174-2196`). That shadows
   their real 75/90-minute `RespawnMinutes` timer, whose own `Spawn()` call then fails silently because
   the mob is already registered. So even if you kill one, it is back at (0,0) in a minute — hence
   "always there".

**The wrong name** is the two NMs standing on top of each other. The client picks a click target with
`svc-zombie-at` (`PARENA/stdlib/shankpit_survival/sv_camera.prn:234-245`), which keeps the first puppet
in slot order on a tie. Both project to the same pixel, so clicking the one you see can target the other
one; the server then logs `You go after <id> (<Name>)` for the mob you did *not* click
(`apps2/mud/svmobs.go:273-275`) and the target frame shows that other name
(`sv_ui.prn:480-491`). This is inferred from the code and the two-NM stack, not reproduced live (§11).

---

## 2. What was reported, and what I actually verified

Reported, in the founder's words:

> "if you go east from meadow thats swampville i was unable to attack the notorious monsters and one of
> them was reading as the wrong name in the logs ... also south of meadow in caves the bone knight is
> always there and is un attackable"

Verified against source:

| Claim | Evidence | Confidence |
|---|---|---|
| Swampville NMs cannot be hit | `nmMobFor` has no `SceneID`; `ReadyToSwing` rejects scene 0 ≠ 3; SURVIVAL ignores `ErrOutOfRange` | **high** — direct code |
| Caves Bone Knight cannot be hit | same path, scene 0 ≠ 2 | **high** — direct code |
| Bone Knight is always there | NMs spawn at (0,0); Caves spawn is (0,4,0); 60 s corpse queue revives at (0,0) | **high** — direct code |
| One NM reads as the wrong name | two NMs share (0,0); click tie-break picks the other puppet; log prints the other name | **medium** — inferred from a deterministic tie |
| Meadow's Worm King still works | zone 0 matches `SceneID 0` | **high** — direct code |

Not verified live: this box has no Chrome and no IDUNA SSO token for `wss://wotan.okemily.com/GFD/ws`,
so I could not log in and swing at a mob. The server diagnosis comes from the current public
`GoblinFoxDragon` source at commit `917dac5` (2026-12-03), plus the byte-for-byte bundle actually served
today (§10).

---

## 3. The path a GoblinFoxDragon mob takes to the Hamr World street

Short version, because the rest of the report leans on it:

```
server mob registry (zone 2)
   │  svMobsLine()            nearest 9 live mobs, "id,x,z,hp,hpmax,state,name"
   ▼
SVMOBS <zone> ...              plain line on the same MUD socket
   │  nk_host_survival.prn    parse into survival.wasm's mob table
   ▼
sv_srvmob.prn                  each entry becomes a green "puppet" with a nameplate
   │  click
   ▼
sv_camera.prn -> svm-attack!   writes the mob key into the attack block
   │  nk_host_survival.prn
   ▼
attack <display id>            back to the MUD
   │  cmdAttack -> svEngage
   ▼
p.combat.TargetMobID = m.ID   and SVTGT tells the client the reach
   │  every tick, main.go:2006
   ▼
ReadyToSwing -> Hit            the one place a swing is allowed to happen
```

The important part: **the client never owns combat.** It asks; the server's `ReadyToSwing` decides.
Everything below is server-side except the click tie.

---

## 4. Cause 1 — NMs are spawned without a zone, and the swing check is a zone check

`nmMobFor()` is the template factory for every hardcoded starter-zone NM:

```go
// apps2/mud/main.go:1605-1634
func nmMobFor(nmID string) mob.Mob {
    if m, ok := mob.OwlNMTemplate(nmID); ok { return m }
    switch nmID {
    case "nm-king-worm":
        return mob.Mob{
            ID: nmID, Kind: "Wyrmund the Worm King",
            HP: 800, MaxHP: 800,
            AggroRange: 15, LeashRange: 40, MeleeRange: 3,
            MoveSpeed: 4, MeleeDamage: 60, SwingDelay: 2 * time.Second,
            BurrowTravel: true,
        }
    case "nm-marsh-leech":
        return mob.Mob{
            ID: nmID, Kind: "Lady Sanguine",
            HP: 600, MaxHP: 600,
            AggroRange: 12, LeashRange: 35, MeleeRange: 3,
            MoveSpeed: 5, MeleeDamage: 50, SwingDelay: 2 * time.Second,
        }
    default:
        return mob.Mob{
            ID: nmID, Kind: nmCharacterName(nmID),
            HP: 500, MaxHP: 500,
            AggroRange: 10, LeashRange: 30, MeleeRange: 3,
            MoveSpeed: 4, MeleeDamage: 40,
        }
    }
}
```

Not one of these literals sets `SceneID`, `Pos` or `HomePos`. `Registry.Spawn()` defaults six other
fields and deliberately does **not** touch `SceneID` (`server/mob/mob.go:260-283`), so all of them keep
the Go zero value, `0` — the Meadow's id.

Compare the two paths that get it right:

- HNM: `hnmMob()` sets `SceneID: d.Zone` and a `Pos`/`HomePos` (`apps2/mud/hnm.go:89-97`).
- Owl NMs: `OwlNMTemplate()` sets `SceneID: d.ZoneID` and a real position (`server/mob/owl.go:83-90`).

The starter NMs are the only family missing it.

### Why that makes them unhittable

The swing gate is:

```go
// server/mob/mob.go:565-581
m, ok := reg.mobs[combat.TargetMobID]
...
if !m.targetable() { return "", ErrMobDead }
if m.SceneID != playerSceneID {
    return "", ErrOutOfRange          // <-- SceneID 0 vs zone 2/3/1
}
if dist(playerPos, m.Pos) > combat.MeleeRange {
    return "", ErrOutOfRange
}
```

`playerSceneID` is the player's real `p.zoneID` (`apps2/mud/main.go:2006`). For a NM with `SceneID 0`
that check fails in zones 1, 2 and 3 no matter how close the hero stands. It never even reaches the
distance check — which is why moving closer, right-clicking, or switching weapons changes nothing.

The error is then swallowed **only for SURVIVAL clients**:

```go
// apps2/mud/main.go:2012-2013
} else if err == mob.ErrOutOfRange && p.svSync {
    // SURVIVAL: the client is running the hero in (or the hero walked off); the swing waits, silently
}
```

So a Hamr World player gets no "out of range" message, no miss, no number, no HP movement. A telnet
player in the same spot would at least see `[Your target moved out of range ...]` (`:2014-2024`), but
even that message would be wrong here — the target is not far away, it is in another scene as far as
the check is concerned.

### Which NMs this hits

| Zone | NM id | Display name | `SceneID` | Hittable? |
|---|---|---|---|---|
| 0 Meadow | `nm-king-worm` | Wyrmund the Worm King | 0 | **yes** (0 == 0) |
| 1 Hills | `nm-great-beetle` | Brutus Ironshell | 0 | no |
| 1 Hills | `nm-ancient-wolf` | Fenrisa the Ancient | 0 | no |
| 2 Caves | `nm-bone-knight` | Sir Aldric Bonecleave | 0 | no |
| 2 Caves | `nm-venom-queen` | Queen Seraphine | 0 | no |
| 3 Swampville | `nm-marsh-leech` | Lady Sanguine | 0 | no |
| 3 Swampville | `nm-slime-king` | Blorp the Slime King | 0 | no |

The zone content is real and was wired on purpose: `nm.MeadowNMs()`, `HillsNMs()`, `CavesNMs()`,
`SwampNMs()` in `server/nm/nm.go:101-183`, assigned in `apps2/mud/main.go:1095-1107`, and the
data-driven `nm` block is appended from `data/mob_spawns.json` (`3, slime, nm-slime-king`) at
`apps2/mud/main.go:1212-1240`. The definitions are fine. Only the spawned mob is malformed.

One subtlety: the Meadow's King Worm is hittable, but it is **not** positioned correctly either. It
still spawns at `(0,0)`, on the Meadow spawn point; it only works because zone 0 happens to equal the
zero `SceneID`. The position bug and the zone bug are separate, and the worm is exposed to the first
one while escaping the second by coincidence.

### It also makes them inert

The same `SceneID` is used by the mob tick's aggro scan:

```go
// server/mob/mob.go:460-469
for _, p := range players {
    if p.SceneID != m.SceneID { continue }
    if dist(m.Pos, p.Pos) <= m.AggroRange { ... }
}
```

A `SceneID 0` NM in Caves never sees a Caves player. So it does not chase, does not swing back, and
does not reset; it is a statue with a nameplate.

---

## 5. Cause 2 — every NM spawns at (0,0), not next to its placeholder

The placeholder is only used as a **window trigger**:

```go
// server/nm/nm.go — the model
type NMSpawn struct {
    ID            string
    PlaceholderID string   // mob whose death opens the window
    ...
}
```

The data-driven registration comment says the placeholder is also the position:

```go
// apps2/mud/main.go:1212-1228 (comment)
// "First real base-kind mob encountered in this zone becomes the NM's placeholder (real, same
// 'spawn right next to the base kind' precedent the variant loop above already established)"
...
nmSpawn := &nm.NMSpawn{
    ID:            cfg.ID,
    PlaceholderID: m.ID,
    ...
}
```

but no position is ever copied, and neither is the zone. `Spawn(nmMob)` stores `Pos{0,0,0}` and
`HomePos{0,0,0}`.

That matters because zone spawn points are also the origin:

```go
// server/zone/zone.go:72-78
{ID: 0, Name: "Meadow",     SpawnX: 0, SpawnY: 2, SpawnZ: 0},
{ID: 1, Name: "Hills",      SpawnX: 0, SpawnY: 8, SpawnZ: 0},
{ID: 2, Name: "Caves",      SpawnX: 0, SpawnY: 4, SpawnZ: 0},
{ID: 3, Name: "Swampville", SpawnX: 0, SpawnY: 1, SpawnZ: 0},
```

A Caves player arriving, respawning, or being put at the room's spawn is at `(0,0)`. The Bone Knight
pops at `(0,0)`. It is literally under the arrival point.

### Why the Bone Knight and not the Venom Queen

Both Caves NMs use the same broken path; either can pop first depending on which placeholder dies.
`skeleton-caves-0` is one of four skeletons at `(10,4,-42), (-10,4,-42), (0,4,-50), (20,4,-48)`
(`server/mob/caves.go:136-141`); `spider-caves-0` is one of five spiders. The placeholder's death opens
the window; the NM then pops at the origin, not at the skeleton's position. The Bone Knight is simply
the one whose placeholder the player happened to kill, so it is the one they see.

### Why two Swampville NMs stack

Swampville has a hardcoded NM (`nm-marsh-leech`, `server/nm/nm.go:114-127`) and a data-driven one
(`nm-slime-king`, `data/mob_spawns.json` zone 3 / `slime`). Both are registered into
`gw.nmSpawns[3]` and both use `nmMobFor()`, so both spawn at `(0,0)`. `svMobsLine` sorts by distance
and then by id (`apps2/mud/svmobs.go:174-179`); with equal distance, `nm-marsh-leech` sorts before
`nm-slime-king`. The client assigns puppets slots in that order
(`sv_srvmob.prn:100-116`), so slot 1 is Lady Sanguine and slot 2 is Blorp.

---

## 6. Cause 3 — the 60-second corpse queue owns the NM, not its 75/90-minute timer

When any non-HNM dies, `resolveKill` queues it:

```go
// apps2/mud/main.go:1461-1468
if !isHNM(killedMob.ID) {
    gw.deadQueue = append(gw.deadQueue, deadMob{
        m:         *killedMob,
        respawnAt: now.Add(respawnDelay),   // respawnDelay = 60 * time.Second  (:95)
        zoneID:    p.zoneID,
    })
}
```

`isHNM` only knows `hnm-` ids (`apps2/mud/hnm.go:187`), so `nm-` NMs go into this queue. A minute later
the queue revives them at `d.m.HomePos`:

```go
// apps2/mud/main.go:2183-2189
if err := reg.Revive(d.m.ID, d.m.HomePos); err != nil { ... }
```

`HomePos` is zero for NMs (§5). So a killed starter NM returns **60 seconds later at (0,0)**, not after
its configured `RespawnMinutes` (75 for the Bone Knight, 90 for the Hills pair, none for the Meadow
worm).

The intended timer exists and is scheduled on the NM kill:

```go
// apps2/mud/main.go:1512-1519
if strings.HasPrefix(killedMob.ID, "nm-") {
    ...
    gw.nmSched.OnKill(killedMob.ID, p.zoneID, now)
}
```

and fires later at `:2405-2410`:

```go
for _, pop := range gw.nmSched.Tick(now) {
    nmMob := nmMobFor(pop.NMID)
    _ = gw.mobRegs[pop.ZoneID].Spawn(nmMob)   // <-- always an error: the id still exists
    announceNMPop(pop.ZoneID, nmMob.Kind)
}
```

`Spawn` rejects a duplicate id (`server/mob/mob.go:260-263`). The NM's id is still in the registry
because `Hit` only flips `State` to `StateDead`; `Revive` exists precisely for this
(`server/mob/mob.go:292-320`). The error is assigned to `_`, so nothing is logged and nothing spawns.
The 60-second queue has already revived the mob anyway, so the long timer is dead code in practice.

Net effect: **NMs are on a 60-second loop at the junction of the zone, not on their designed timers.**
That is why the Bone Knight is "always there" even in the hypothetical where it can be killed.

---

## 7. The wrong-name symptom

The names themselves are correct. `nmMobFor` stores the character name in `Kind` (there is no separate
`DisplayName`), `Label()` falls back to `Kind` (`server/mob/mob.go:183-188`), `svMobsLine` writes that
label as the name field (`apps2/mud/svmobs.go:186-187`), and the client copies it into the puppet's
name buffer (`sv_srvmob.prn:83-89`). `legacyNMNames` (`apps2/mud/main.go:1638-1646`) has the right
names for both Swampville NMs.

The wrong name comes from **which NM the click selected**, not from the label:

1. Both Swampville NMs stand at `(0,0)` (§5), so both project to the same screen pixel.
2. The click picker keeps the **first** puppet within 26 px, because it uses a strict `<`:

   ```prn
   ;; sv_camera.prn:234-245
   (let [best -1 (bd : F32) 26.0]
     (loop [p 1]
       (when (<= p (sv-pool))
         (when (alive? p)
           (let [(z : F32) (project-point (p-x p) (+ (p-y p) 2.0) (p-z p))]
             ...
             (when (< d bd) (set! bd d) (set! best p)))))))
   ```

   On an exact tie the first slot wins; slot assignment follows the SVMOBS order, i.e. the earlier
   spawn / lower id. The second NM can never be selected while the first is alive.
3. The client sends the **winning** puppet's key (`sv_camera.prn:251-252` -> `nk_host_survival.prn:1092-1099`),
   so `attack` names the other mob.
4. The MUD logs the mob it actually targeted:

   ```go
   // apps2/mud/svmobs.go:272-276
   p.sendf("You go after %s (%s).", displayMobID(m.ID), m.Label())
   ...
   p.sendf("You target %s (%s). Auto-attacking.", displayMobID(m.ID), m.Label())
   ```

   So clicking Blorp logs `You go after marsh-leech (Lady Sanguine).`, and the target frame
   (`sv_ui.prn:480-491`) draws Lady Sanguine's name. That is the "wrong name in the logs".

**The fix for the name is the fix for the position.** Move NMs to their own spawn points and the stack
disappears; nothing in the naming code needs to change.

To confirm the stack before changing anything: turn on the client's debug wire log (the store key
`gfd_debug=1`) and look at the `SVMOBS 3` line. Both NMs are in it with the same `x,z` (`0.0,0.0`), one line after the
other. In the normal log, click each nameplate twice — the `You go after ...` line will name the same
mob both times if both are up.

### A second, smaller naming trap (not this bug)

`svEngage` prints the display id *before* the character name. For `nm-bone-knight` that is
`bone-knight (Sir Aldric Bonecleave)`. The parenthetical is the name; the first token is the internal
slug. If a future report says "the log calls it bone-knight", this is why. It is cosmetic, not a
mismatch.

---

## 8. Ruled out

These are working and are **not** the cause:

- **The wire name field.** `SVMOBS` is `id,x,z,hp,hpmax,state,name` (`PARENA/stdlib/worldmap/wm_mobsync.prn:18-19`);
  the client parses `f[6..]` as the name (`nk_host_survival.prn:940`). Names with spaces survive.
  `svWireName` replaces `;` and `,` inside a label so a name cannot break the entry
  (`apps2/mud/svmobs.go:153-156`).
- **The id mapping.** The client stores `key -> display id` from the snapshot and sends the id it drew
  (`nk_host_survival.prn:942`, `:1095-1099`). `cmdAttack` matches the exact id or its prefix-stripped
  form first (`apps2/mud/main.go:3935-3954`), so `bone-knight` reaches `nm-bone-knight`.
- **Targeting itself.** `svEngage` sets `TargetMobID` and sends `SVTGT` even when the swing will be
  refused (`apps2/mud/svmobs.go:263-279`). This is why the selection ring and target frame appear to
  work while no damage happens.
- **The pop announcement.** `announceNMPop` uses `nmMob.Kind`, which is the character name
  (`apps2/mud/main.go:1668-1675`, `:2398-2400`).
- **The NM definitions and the level 1 placeholder wiring.** `HillsNMs`/`CavesNMs` were wired into
  `nmSpawns` on purpose (`apps2/mud/main.go:1095-1107`) and the data-driven rule is zone-scoped
  (`server/spawn/spawn.go:108-117`).

---

## 9. Adjacent finding — the deployed client is older than `SVACTORS` (not the cause)

While checking the log path I found a separate skew worth writing down, because it will confuse the next
person who reads the client:

- The server source at `917dac5` sends `SVACTORS` (`apps2/mud/actor_view.go`, `server/actor/wire.go`) and
  `PARENA/stdlib/netkit/host/nk_host_survival.prn:828-925` is written to reassemble it.
- The **served** `/GFD/hamr/nk-host.js` (fetched 2026-12-09, 268,839 B, identical to
  `WOTAN/GFD/hamr/nk-host.js`) contains **no `SVACTORS` string at all**. Its `surv-on-wire!` stops at
  `SVZONE/SVPEERS/SVMOBS/SVTGT/SVSWING` (`nk-host.js:4769-4781`).
- Therefore `sv_actors.prn`'s table stays empty: corpses, burrows and mobs outside the nearest nine are
  never drawn from the actor view. The puppet path still draws the nearest nine, so this does not hide
  the NMs at (0,0).
- The lines do **not** leak into the chat pane: `gfd-drain-log!` hides anything matching
  `gfd-wire-cmd?`, and that regex is `\bsv[a-z]+\b` (`nk_host_gfd.prn:31-32`), which matches
  `SVACTORS`. They are silently dropped instead of parsed.

This is a build/deploy skew between GoblinFoxDragon and the Hamr World bundle, not a cause of the three
symptoms above. It becomes relevant once NMs are fixed: a dead NM's corpse and any NM past the nearest
nine will still be invisible until the client is rebuilt from current PARENA.

---

## 10. What a fix looks like (not applied)

Smallest correct change, in order:

**A. Give every NM its zone and its own place.**

- Pass the zone into `nmMobFor(zoneID, nmID)` and set `SceneID: zoneID`.
- Set `Pos`/`HomePos` from the placeholder (or from the `NMRule` when it grows a position field). For
  the hardcoded presets, give each NM a real `Pos` near its placeholder's ring:
  - `nm-bone-knight` near `skeleton-caves-0` `(10,4,-42)`
  - `nm-venom-queen` near `spider-caves-0` `(18,4,-18)`
  - `nm-marsh-leech` near `leech-swamp-0` `(20,1,0)`
  - `nm-king-worm` keep the Meadow ring, but give it a non-zero `HomePos` so its leash/return has a home
- `nmMobFor` currently cannot see the zone at all (it only takes an id), so this is a signature change at
  both call sites (`:2398`, `:2407`).

**B. Keep NMs out of the 60-second queue.**

- In `resolveKill`, skip `nm-` as well as `hnm-`, or set the queue's `respawnAt` from
  `nmSpawn.RespawnMinutes`. The NM scheduler then has to use `Revive` (or check `Get` first and
  `Revive` when it exists), exactly as `hnmSpawn` already does (`apps2/mud/hnm.go:109-120`).
- If the intent is "NMs respawn on their window after a kill", the dead queue must not also own them.
  If the intent is "NMs repop on a fixed timer", delete the scheduler branch. Right now both exist and
  the 60-second one wins.

**C. Fix the click tie only if NMs can still share a point.**

Once A lands, the stack is gone and the click tie no longer matters. If two mobs can legitimately
overlap later, `svc-zombie-at` should prefer the nearer projected depth or the mob under the cursor's
nameplate, not the first slot. Not needed for this bug.

**D. Do not "fix" this in the client.** The client is doing exactly what it was told: target the mob it
hit-tested, send its id, draw the name it was given. The defects are all in the server's NM spawn
template and respawn bookkeeping.

---

## 11. Tests that should exist (and do not)

`apps2/mud/svmobs_test.go` covers a dead NM being left out of `SVMOBS` (the `nm-gob` fixture in
`TestSVPos_ArrivalSendsTheZoneMobsInSurvivalUnits`) and the reach/attack path for a normal worm. It never spawns a **live** NM. Add:

1. `TestNM_SpawnedInItsZoneCanBeHit`
   - build a Caves registry, `Spawn(nmMobFor(2, "nm-bone-knight"))`
   - put the player at the NM's `Pos`, call `ReadyToSwing(combat, pos, 2, now)`
   - assert no error and the NM's id; today this returns `ErrOutOfRange` because `SceneID == 0`.

2. `TestNM_SpawnedNextToItsPlaceholder`
   - assert `m.Pos != (0,0,0)` for every starter NM, and `m.SceneID == zoneID`.

3. `TestNM_NotInTheSixtySecondRespawnQueue`
   - kill an NM through `resolveKill`, assert `deadQueue` does not contain it (or that its
     `respawnAt` is the NM timer).

4. `TestNMRespawn_UsesRevive`
   - kill, advance past the timer, assert `reg.Get(id).State != StateDead`; today `Spawn` returns
     "already exists" and the assert fails.

The PARENA side already has `tests/shankpit_survival_srvmob_test.mjs` for the table; no client test is
needed for this.

---

## 12. Reproduce / re-check

The server is public; a shallow clone into the ignored `var/` area is enough:

```bash
cd MONOREPO/var
git clone --depth 1 https://github.com/emilyspringerton/GoblinFoxDragon gfd-src
cd gfd-src

git log -1 --format='%H %cd %s'                 # 917dac5 2026-12-03
rg -n 'func nmMobFor' -A 30 apps2/mud/main.go   # no SceneID / Pos / HomePos
rg -n 'm.SceneID != playerSceneID' server/mob/mob.go
rg -n 'respawnDelay|deadQueue|Revive\(' apps2/mud/main.go
```

The three one-liners that prove the chain:

```bash
# 1. the template has no zone
sed -n '1605,1634p' apps2/mud/main.go | rg -n 'SceneID|Pos|HomePos'      # -> nothing

# 2. the swing gate rejects a different scene
sed -n '576,578p' server/mob/mob.go                                     # -> ErrOutOfRange

# 3. SURVIVAL ignores that error
sed -n '2012,2013p' apps2/mud/main.go                                    # -> silent branch
```

Live check of the client bundle (no login needed):

```bash
curl -sS https://wotan.okemily.com/GFD/hamr/nk-host.js -o /tmp/nk-host.js
ls -l /tmp/nk-host.js                        # 268839 B, same as WOTAN/GFD/hamr/nk-host.js
rg -c 'SVACTORS' /tmp/nk-host.js             # 0: the deployed build predates the actor view
rg -n 'SVMOBS ' /tmp/nk-host.js | head       # the wire lines it does understand
```

What I could not do: connect to `wss://wotan.okemily.com/GFD/ws`. The first frame must be an IDUNA SSO
JWT (`apps2/mud/ws_listener.go`), and this box has no browser session or token. A live confirmation is
therefore one action for a signed-in player: stand next to the Caves Bone Knight, click it, and watch
whether the target ring appears with no HP change (expected: yes, no change) — that is exactly the
silent `ErrOutOfRange` in §4.

---

## 13. One-paragraph answer

The notorious monsters are not broken content. They are spawned by a factory that forgets to say which
zone they are in and where they stand: `nmMobFor()` returns a `mob.Mob` with `SceneID: 0`, `Pos: 0,0,0`
and `HomePos: 0,0,0`, and `Registry.Spawn()` leaves those zero values alone. The player's auto-attack
gate compares `m.SceneID` with the player's zone and returns `ErrOutOfRange` before it ever measures
distance, and the Hamr World branch deliberately ignores that error, so the client runs up, shows the
target ring and name, and never lands a hit. Because (0,0) is also each zone's spawn point, the Bone
Knight sits on the Caves arrival point, and in Swampville two NMs sit on the same pixel, where the
click picker's first-slot tie-break makes one of them target the other and print the other's name.
Finally, the ordinary 60-second corpse queue revives starter NMs at that same origin, so even a killed
one is back within a minute and the designed 75/90-minute timer never runs. Fix the template (zone +
position), keep NMs out of the generic corpse queue, and the names fix themselves.
