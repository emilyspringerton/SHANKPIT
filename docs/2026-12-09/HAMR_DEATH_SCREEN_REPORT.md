# Hamr World's death screen: where it lives, and how to branch it without touching zombie mode

**Date:** 2026-12-09
**Scope:** diagnosis + implementation plan. No game code was changed for this report.
**Question:** the "YOU DIED / AGAIN" window shows zombie-run stats (wave, zombies killed, chests
broken, best wave) even when the player died in a live GoblinFoxDragon zone. Where is that window
drawn, and how do we swap its contents for Hamr World-only information while leaving zombie mode
byte-identical?

**Short answer:** one function, `mod-end!` in
`PARENA/stdlib/shankpit_survival/sv_mod.prn:503-518`. It is the survival mod's override of the
engine's end screen. Branch inside that function on `(svm-on?)` (live GFD field zone) and keep the
existing body as the `else`. The AGAIN button's *behaviour* is not in that function and does not
need to change: it is the engine's `requeue!` path, which already releases the GFD KO.

---

## 1. The render path, exactly

```
host (nk-host.js / nk_host_survival.prn) calls sp_frame(now)
  PARENA/stdlib/shankpit460/sp_main.prn:50   sp-frame
  PARENA/stdlib/shankpit460/sp_main.prn:64   (ui-render!)
  PARENA/stdlib/shankpit460/sp_ui.prn:228    ui-render!
  PARENA/stdlib/shankpit460/sp_ui.prn:233    phase 2 -> (render-end! 1.0)
  PARENA/stdlib/shankpit460/sp_ui.prn:203    (when (not (mod-end! alpha)) ...)
  PARENA/stdlib/shankpit_survival/sv_mod.prn:503  mod-end!
```

`mod-end!` returns `true`, so the engine's own arena end screen (`REQUEUE`, the scoreboard,
`MATCH OVER`) is skipped. In SURVIVAL, `mod-end!` is therefore the **entire** end screen: the
backdrop, the panel, every stat line, the button, and the hint text. There is no HTML, CSS, DOM
overlay or `nk-host.js` markup involved; it is all canvas drawing from `survival.wasm`.

### When it appears

- `sv_mod.prn:392-397`: while the hero is dead, `g-sv-dead-t` counts up; at **110 ticks** the mod
  calls `(end-match! -1 4)`, which puts the engine in phase 2.
- `sp_ui.prn:228-233`: phase 2 is the only phase that calls `render-end!`.
- `sp_ui.prn:203`: `render-end!` calls `mod-end!` first; only if it returns false does the arena
  screen draw.
- `mod-end!` always returns `true` (`sv_mod.prn:518`), which is why the arena screen never appears
  in SURVIVAL.

### The AGAIN button and Enter/Esc

These are engine paths, not survival paths:

| Action | Code | Result |
|---|---|---|
| Click the AGAIN rect | `sp_ui.prn:66-67` | `(when (and (> g-end-t 20) (in-rect? rq-*)) (requeue!))` |
| Enter / Space / pad A | `sp_ui.prn:79` | `(and go (> g-end-t 20)) (requeue!)` |
| Esc | `sp_ui.prn:80` | `(go-title!)` |
| Button geometry | `sp_ui.prn:24` | `rq-x=240 rq-y=246 rq-w=160 rq-h=30` |
| Button draw | `sv_mod.prn:516` | `(button (rq-x) ... "AGAIN" true (> g-end-t 20))` |

`requeue!` (`sp_ui.prn:45-50`) calls `mod-begin!` first. In SURVIVAL, `mod-begin!` is
`(do (sv-start!) true)` (`sv_mod.prn:344`), so it always starts a survival run and never falls
through to the arena's queue code.

`sv-start!` (`sv_mod.prn:288-339`) does the part that makes AGAIN work in Hamr World:

- resets the local zombie run and puts the hero at the city origin (`:310`);
- resets `g-sv-ticks`, `g-sv-dead-t`, guns/chests counters (`:323-329`);
- **increments `g-sv-runs`** (`:331`);
- sets `g-phase 1` (`:334`).

The Hamr host watches `g-sv-runs` at `g-base + 614*4` (`nk_host_survival.prn:1085`). When the
counter changes while the server's vital HP is `<= 0`, it sends `home` to the MUD
(`nk_host_survival.prn:1086-1087`). The MUD's `cmdHome` / `performHomeRespawn`
(`GoblinFoxDragon/apps2/mud/main.go:5549-5608`) then moves the character to the Home Point
(8% XP penalty) or the Meadow (no penalty), and its `SVZONE` moves the new local run there.

So the whole AGAIN flow — click/key, local restart, server release, server respawn — already works
in Hamr World. **Only the text and numbers on the panel are wrong.**

One nuance worth knowing: Esc calls `go-title!` (`sp_ui.prn:52-53`), which does **not** increment
`g-sv-runs`, so the server stays KO'd until the player presses PLAY (which calls `sv-start!` and
then triggers the same `home`). That is existing behaviour and is separate from the content change.

---

## 2. Why the current fields are zombie-only

`mod-end!` was written for the offline zombie city. In a live GFD zone the wave system is not
running at all:

```
sv_mod.prn:392-393
(if (alive? 0)
    (if (svm-on?) (svm-tick!) (do (svm-leave!) (sv-waves!)))
    ...)
```

With `svm-on?` true, `sv-waves!` is never called, so `g-sv-wave` stays at the value `sv-start!`
set (`1`, `:320`). Every derived field follows:

| Line | Label | Value in Hamr World | Why it is stale/irrelevant |
|---|---|---|---|
| `sv_mod.prn:510` | `wave` | always 1 | `sv-waves!` never runs while `svm-on?` |
| `sv_mod.prn:511` | `zombies killed` | `(p-kills 0)` | engine player-kill counter, incremented only by `apply-damage!` (`sp_phys.prn:243-244`). GFD kills are server-side. The client fakes a puppet death in `svm-drop-missing!` when a mob leaves the snapshot, which also counts out-of-range despawns. Not the server's kill count. |
| `sv_mod.prn:512` | `time` | local ticks / 62 | time in this local run, reset by `sv-start!`; not server playtime |
| `sv_mod.prn:513` | `guns taken` | `g-sv-guns-taken` | incremented by `sv-take!` (`sv_mod.prn:103-113`), only for local street gun pickups; GFD gun drops were removed, so normally 0 |
| `sv_mod.prn:514` | `chests broken` | `g-sv-chests-broken` | local zombie chests only (`sv_mod.prn:163`); GFD has no chests |
| `sv_mod.prn:515` | `best wave` | `g-sv-best` | computed from `g-sv-wave` (`:396`), so it stays 1 |
| `sv_mod.prn:516` | `AGAIN` | button | label is zombie-run language |
| `sv_mod.prn:517` | `Enter to go again / Esc for the title` | hint | same |

The same "best wave" stat also appears on the title screen (`mod-title!`,
`sv_mod.prn:488-501`, line 497-499). That is the adjacent instance of the same problem, not the
death window, but it will show a meaningless "best wave 1" after a Hamr World session.

---

## 3. The switch: `svm-on?`

`svm-on?` is defined in `PARENA/stdlib/shankpit_survival/sv_srvmob.prn:60`:

```lisp
(and (!= (load32 (+ (svx-mbox) 64)) 0) (sv-meadow?))
```

`sv-meadow?` is `(!= (gi (g-sv-biome)) 0)` (a GFD field zone, not the local city). So `svm-on?` is
true exactly when the host has a live GFD connection *and* the hero is in a GFD room. That is the
right discriminator for "this death happened in Hamr World".

`svu-live?` (`sv_ui.prn:72`) is `(and (svm-on?) (> (svu-w 24) 0))`; it additionally requires an
`SVSTAT` to have arrived. It is fine too, but `svm-on?` is better for the death screen because it
is still true if the stat frame has not arrived yet and does not depend on the server writing HP.
If the GFD link drops right at death, `svm-on?` goes false and the zombie panel appears; that is an
acceptable fallback (there is no live GFD information to show anyway).

Do **not** use `mod-active?` (`sv_mod.prn:343`) — it is true for the whole survival session,
including the local city and offline play.

---

## 4. The edit, in one function

Only `mod-end!` needs the branch. The panel, backdrop, button and hint don't move, so the diff is
small and the zombie path stays the exact existing code.

```lisp
;; sv_mod.prn, replacing the body of mod-end!
(defn gfd-end-fields! [] : Unit
  (do
    ;; every value here is already client-side in a live GFD zone
    (draw-text "zone" 214 92 1 (ink-faint))
    (draw-text-at-c (svz-name) 426 90 1 (amber))
    (draw-text "level" 214 118 1 (ink-faint))
    (draw-int-r (svu-w 52) 426 116 2 (ink))
    (draw-text "job" 214 144 1 (ink-faint))
    (draw-text-at (+ (svu-tab) 56) 396 142 1 (ink))
    (draw-text "run time" 214 166 1 (ink-faint))
    (draw-clock-c (/ (gi (g-sv-ticks)) 62) 396 164 1 (ink))
    (draw-text-c "The MUD has you at 0 HP." 320 192 1 (ink-faint))
    (draw-text-c "AGAIN sends you home (8% XP if you have a Home Point)." 320 208 1 (ink-faint))))

(defn zombie-end-fields! [] : Unit
  (do
    ;; the current six lines, verbatim
    ...))

(defn mod-end! [(alpha : F32)] : Bool
  (do
    (orbit-camera!)
    (render-world! alpha)
    (fill-rect-a 0 0 640 360 (rgb 24 22 32) 150)
    (panel 190 40 260 196)
    (draw-text-c "YOU DIED" 320 50 2 (coral))
    (if (svm-on?) (gfd-end-fields!) (zombie-end-fields!))
    (button (rq-x) (rq-y) (rq-w) (rq-h) "AGAIN" true (> (gi (g-end-t)) 20))
    (draw-text-c (if (svm-on?)
                     "Enter to return   Esc for the title"
                     "Enter to go again   Esc for the title")
                 320 (+ (rq-y) 36) 1 (ink-faint))
    true))
```

Notes on the sketch:

- `svu-tab` is `(+ (sv-base) 32768)` (`sv_ui.prn:55`); the job is a C string at `+56`
  (`nk_host_svui.prn:251`). Do not write `(svu-w 56)`: that loads the first four job characters
  as an integer.
- `svz-name` is `(+ (sv-base) 67584)` (`sv_zone.prn:26`), host-written when the zone is built.
- `svu-w 52` is level, `svu-w 28` is server HP, `svu-w 256` / `svu-w 260` are XP into the level /
  XP needed (`nk_host_svui.prn:242-253`). All are available without a host change.
- `draw-text-at` takes an address; `draw-text-at-c` centers it (`sp_gfx.prn:151-171`).
- `mod-end!` already takes `alpha` but ignores it for the world; keep that.

### What to show instead

The MUD's authoritative death information is not sent as structured data. What the client *does*
have in a live GFD zone:

- **zone name** — `svz-name`, from `SVZONE`;
- **job / level** — `SVSTAT` fields 7 and 8;
- **XP into level / needed** — `SVSTAT` fields 10 and 11 (use for an XP bar or a "close to next
  level" line);
- **server HP = 0** — `SVSTAT` field 1 (`svu-w 28`), the same value that triggered the KO relay;
- **local run time** — `g-sv-ticks`;
- **the MUD's own KO text** — `main.go:1815-1821` already sends
  `** YOU HAVE BEEN KNOCKED OUT! **`, `Type 'home' to return to your Home Point (8% XP penalty).`,
  or the no-home Meadow lines. Those arrive in the chat/log pane, so the overlay does not need to
  repeat them verbatim; a one-line pointer is enough.

The server does **not** send a kill count, NM count, death count, or playtime to this client, so do
not invent those fields. If they are wanted, that is a new `SV*` line (the host already has a
parser chain at `nk_host_survival.prn:1057-1067`), not a `mod-end!` change.

### If the label alone should change

`mod-end!` draws the button, but the action is the engine's `requeue!`. For a content-only change,
keep the "AGAIN" label and only change the fields/hint; the existing action already does the right
thing. If a GFD-specific label ("RETURN") is required, pass it through the same `if` in the
`button` call; no engine change is needed. Only a **different action** (for example, sending `home`
without restarting the local run) would need an engine hook in `sp_ui.prn`, and that is a larger,
riskier change than this request.

---

## 5. What must not be edited

- **Do not edit `WOTAN/GFD/hamr/nk-host.js`** for this. It is generated from
  `PARENA/stdlib/netkit/host/*.prn` (`build_netkit_web.sh`), and it only calls `sp_frame`, forwards
  clicks/keys, and relays `SV*` lines. The death screen is not there.
- **Do not edit HTML/CSS** in `WOTAN/GFD/hamr/`. There is no DOM overlay to style; the panel is
  drawn by the wasm.
- **Do not edit `WOTAN/GFD/hamr/survival.wasm` by hand.** It is built from PARENA source.
- Do not change `sp_ui.prn`'s `requeue!`/`ui-click!`/`ui-keys!` for a content-only change. That
  file is shared by the arena build, and the current flow already releases the MUD correctly.

---

## 6. Build and deploy

`survival.wasm` is the artifact that changes.

Local:

```bash
cd PARENA
scripts/build_shankpit_survival_wasm.sh /tmp/survival.wasm
cp /tmp/survival.wasm ../WOTAN/GFD/hamr/survival.wasm          # local site
cp /tmp/survival.wasm ../SHANKPIT/apps/netkit/survival.wasm    # SHANKPIT copy, if that bundle is being updated
```

CI:

- WOTAN's deploy workflow checks out `PARENA` main and runs
  `PARENA-src/scripts/build_shankpit_survival_wasm.sh`, then copies the result to
  `$site/GFD/hamr/survival.wasm` and `cmp`s it
  (`WOTAN/.github/workflows/deploy.yml:43-90`).
- That workflow runs on a **push to WOTAN main**, `workflow_dispatch`, or the
  `parena-build-passed` repository dispatch. A PARENA-only merge does not push WOTAN, and the
  dispatch is not reliable (see `WOTAN_AUTO_DEPLOY_REPORT.md`), so after merging the PARENA change
  either push a WOTAN commit or run the workflow manually to actually ship it.
- The GFD MUD server does **not** change for this report. No `gfd-mud` restart is needed.

---

## 7. Verified vs inferred

**Verified by reading the checked-out source:**

- `mod-end!` is the sole end-screen renderer and always returns true (`sv_mod.prn:503-518`);
  `render-end!` skips the arena screen when it is true (`sp_ui.prn:203`).
- the phase-2 dispatch (`sp_ui.prn:228-233`), the click and key bindings (`sp_ui.prn:66-80`),
  `requeue!` → `mod-begin!` → `sv-start!` (`sp_ui.prn:45-50`, `sv_mod.prn:344`, `:288-339`).
- `g-sv-runs` is word 614 (`sv_mod.prn:47`), `g-base` is 135168 (`sp_mem.prn:34`), and the host
  reads `135168 + 614*4` and sends `home` (`nk_host_survival.prn:1085-1088`).
- `svm-on?` is `(and (!= mbox64 0) (sv-meadow?))` (`sv_srvmob.prn:60`); `sv-waves!` is skipped
  when it is true (`sv_mod.prn:392-393`).
- `p-kills` only increments on `apply-damage!` kills (`sp_phys.prn:243-244`).
- `SVSTAT` parsing writes level at 52, job at 56, XP at 256/260, HP at 28
  (`nk_host_svui.prn:242-253`); the client reads them via `svu-w` (`sv_ui.prn:65`).
- `svz-name` is the host-written room title (`sv_zone.prn:26`).
- the server's KO text and `home`/8% XP/Meadow behaviour (`GoblinFoxDragon/apps2/mud/main.go:1805-1822`,
  `:5549-5608`).

**Inferred, not live-tested:**

- that the 8% XP figure is what the player will see for their own character (it depends on whether
  they have a Home Point; `performHomeRespawn` chooses Home Point vs Meadow). The wording in the
  sketch is deliberately conditional.
- the exact visual fit of the proposed lines in the 260x196 panel. The line positions above mirror
  the existing 6-line layout; the final copy needs a look in a browser.
- that GFD-level badge-adjacent counters (NM kills) are not already available to the client; a
  source search found no such field, only `SVSTAT`/`SVMOBS`/`SVACTORS`. This is why the sketch does
  not show a kill count.

**Not verified:** any live Hamr World death. There is no browser/Chrome and no IDUNA token in this
environment, so this is a source-level diagnosis plus a build/deploy path, not a play-through.
