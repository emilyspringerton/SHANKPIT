# SP-ARCH-VES-001 — Vessel (Boat): implementation specification

**Date:** 2026-12-09
**Status:** specification only — **no code written**. This is the design that turns the archipelago's water
(`docs/ARCHIPELAGO_NORTHSTAR.md` §3 item 2, *"A boat entity. No vessel exists: no model, no seat, no input, no
`PACKET` for it"*) into a playable thing.
**Scope:** a server-authoritative Vessel entity that a player can board, helm across the existing wave field, walk
about on while it pitches, and leave without ending up inside the hull or under the water.
**Grounding:** every path and symbol below was read in this checkout unless marked **[VERIFY IN REPO]**. Where the
specification says "add", it means that nothing of that name exists today.

---

## 0. What already exists (verified, not assumed)

| Path | What it gives this spec | Symbols confirmed here |
|---|---|---|
| `PARENA/stdlib/shankpit/ocean_rules.prn` | sea state, wave height, submerged fraction, planing lift, drag — all the *decisions* | `ocean-amplitude-mm`, `ocean-wind-mps`, `ocean-wave-height-mm`, `ocean-submerged-permille`, `ocean-planing-lift-mm`, `ocean-drag-permille` |
| `packages/simulation/ocean.c` | the PARENA build output (committed; `scripts/gen_ocean_rules.sh` regenerates it) | `ocean_sea_state_count`, `ocean_amplitude_mm`, `ocean_wind_mps`, `ocean_wave_height_mm`, `ocean_submerged_permille`, `ocean_planing_lift_mm`, `ocean_drag_permille` |
| `packages/simulation/ocean.h` | host sampling + the 1-D float prototype | `ocean_height_m` (:40), `ocean_normal_m` (:49), `OceanProbe` (:67), `OceanVessel` (:74), `ocean_sample` (:87), `ocean_vessel_forces` (:96), `ocean_vessel_step` (:136), `OCEAN_MAX_PROBES 8` (:36), `OCEAN_SEA_CALM..TEMPEST` (:28-32), `OCEAN_GRAVITY_MPS2` (:37) |
| `packages/simulation/ocean_test.c` + `mk/brick.mk:145-151` | the water test harness and its exact gcc line | `test-ocean`: `gcc -std=gnu99 -Wall -Wextra -Werror -g -fsanitize=address,undefined` |
| `packages/common/protocol.h` | the wire, the pools, the vehicle precedents | `PACKET_SNAPSHOT 2` (:43), `PACKET_CHAT 27` (:236, highest id today), `MAX_CLIENTS 70` (:14), `MAX_HELICOPTERS 8` (:17), `MAX_BUGGIES 16` (:18), `NetHeader` (:365-372), `UserCmd` (:607-615), `NetHelicopter` (:798-807), `NetBuggy` (:813-821), `NetHorseInteract` (:567-573), `VEH_*` (:640-646), `HelicopterState` (:1017), `BuggyState` (:1065), `LocalState.helicopters/.buggies` (:1360-1361) |
| `apps/server/src/main.c` | the authoritative snapshot writer | `server_broadcast()` (:1924), snapshot buffer sizing (:1925-1930), player rows (:1946-2006), heli section (:2013), buggy section (:2038), `usleep(16000)` tick pacing (:3072), `update_entity(p, SHANKPIT_NET_FIXED_DT, NULL, now)` (:2904), `PACKET_HORSE_INTERACT` handling (:1764) |
| `apps/lobby/src/main.c` | the client snapshot parser | heli section (:18143), buggy section (:18174), occupant → `VEH_*` (:18167) |
| `packages/common/net_sim.h` | fixed dt and the client movement tick | `SHANKPIT_NET_FIXED_DT 0.016f` (:8), `shankpit_simulate_movement_tick` (:275) and its `in_vehicle` early-out (:277) |
| `packages/simulation/horse_interact.h` | the mount/dismount request channel this spec copies | `HORSE_INTERACT_REACH_M 5.0f`, `HORSE_INTERACT_OK`, `HORSE_INTERACT_REFUSED_*`, `horse_interact_build/send/apply` |
| `packages/simulation/local_game.h` | mount/exit precedent and vehicle ticking | `buggy_try_enter` (:632), `buggy_try_exit` (:645), rider-driven horse tick (:760-810), `simulate_buggy_state_ex` (:810) |
| `packages/simulation/airplane_flight.h`, `airplane_rules_host.h` | the rules-vtable + install pattern this spec copies | `AirplaneRules`, `airplane_set_rules`, `airplane_rules_install` |
| `packages/simulation/vehicle_salvage_test.c:355` | the precedent for asserting wire caps in a headless test | `CHECK(NET_VEHICLE_MAX_ENTRIES == MAX_BUGGIES, ...)` |

### 0.1 The decisions this spec makes

Each of these is a fork in the road; each is argued where it lands.

1. **`ocean.h` stays frozen.** The vessel integrator lives in a new `packages/simulation/vessel.h` and reuses
   `ocean.h`'s height/normal/decision functions. `OceanVessel` is a *"does it float"* prototype with one pitch axis,
   not a vehicle; growing it into a 6-DOF body would either break `test-ocean` or leave a second, unmaintained
   integrator inside the header the water test thinks it owns.
2. **Buoyancy is applied along the surface normal**, per probe, not straight up. This is the one mathematical upgrade
   over `ocean_vessel_forces`, and it is what makes a hull roll.
3. **The canonical attitude is a unit quaternion.** Yaw/pitch/roll are derived memos for the wire and the renderer,
   never the state the physics integrates.
4. **One client→server packet, not two.** `PACKET_VESSEL_INPUT` carries helm axes *and* a `kind` discriminator for
   mount/dismount/helm, with the verdict policy in `vessel_interact.h` — `horse_interact.h`'s "one datagram, one
   decision" shape, not a second request packet.
5. **Vessels are a fourth count-prefixed section inside `PACKET_SNAPSHOT`**, after helicopters and buggies, exactly
   where the existing two live (`apps/server/src/main.c:2013`, `:2038`).
6. **Deck passengers are hull-local anchors**, not world positions, and `shankpit_simulate_movement_tick` must exempt
   `VEH_VESSEL` the way it already exempts `VEH_HELICOPTER`/`VEH_BUGGY` (`net_sim.h:277`).
7. **Determinism is defined per-binary, honestly.** The wave field calls libm `cos`; two different libms can differ in
   the last ulp. Bitwise-identical across *platforms* is not claimed. Cross-platform divergence is handled by the
   server's authoritative hull state plus the correction bands in §4.5, not by pretending.
8. **No thread, ever, on this path.** Buoyancy for 24 hulls is a few thousand float ops per tick — cheaper than the
   snapshot it feeds, and the whole netcode rests on one ordered loop.

### 0.2 Out of scope (named so it is not silently dropped)

Rendering a wake or a hull mesh; sails and wind as a propulsion source (`ocean_wind_mps` is sampled by the rules but
this spec only feeds it to a cosmetic heel term); buoyancy for floating debris; per-thrusters damage; a `MODE_` for
the archipelago; island streaming (NORTHSTAR §3 item 3); RUDP. A dock/pier to moor at is *not* out of scope in the
collision sense — it is simply the existing static-world collision query, unchanged.

---

## 1. Data structures and the PARENA rule boundary

### 1.1 Where the line falls

The repository rule is "decisions in PARENA, memory and integration in C" (`ocean.h`'s own header comment states it
for water). For a vessel:

| Kind of thing | Home | Why |
|---|---|---|
| mass, hull height/beam/length, probe layout per archetype | **PARENA** (`vessel_rules.prn`) | tuning; a mod must be able to retune a hull without a compiler |
| thrust curve, top speed, planing threshold scale | **PARENA** | same |
| rudder authority as a function of flow speed, keel grip, throttle/rudder slew rates | **PARENA** | these are the handling feel, i.e. the balance decisions |
| pitch/roll clamp angles, angular damping, capsize hold | **PARENA** (values) / **C** (applying the clamp) | the number is a decision, `if (p > max) p = max` is arithmetic |
| mount reach, dismount clearance, substep threshold | **PARENA** | reach is a gameplay balance number |
| height/normal sampling at world (x, z, t) | **`ocean.h`** (existing) | already written, tested |
| probe→world transform, force/torque accumulation, quaternion integration, clamping mechanics | **C** (`vessel.h`) | vector maths and fixed-buffer loops |
| UDP I/O, pool allocation, snapshot serialization | **C host** | never in `.prn` |

Nothing in `vessel.h` calls `malloc`, `free`, or any OS function. The pool is one static array.

### 1.2 `packages/common/protocol.h` additions

Placed immediately after `BuggyState` (:1065), because `LocalState` (:1358-1364) already holds `helicopters[]` and
`buggies[]` there and a vessel is the same class of thing:

```c
#define MAX_VESSELS 24        /* pool size; NET_VESSEL_MAX_ENTRIES must equal it (asserted in vessel_test.c) */
#define VEH_VESSEL  7         /* next free VEH_* after VEH_AIRPLANE 6 (:646) */

typedef struct {
    unsigned char id;            /* pool slot */
    unsigned char scene_id;
    unsigned char active;
    unsigned char archetype;     /* VESSEL_ARCH_* -- indexes the PARENA archetype table */
    unsigned char flags;         /* VESSEL_FLAG_* */
    unsigned char sea;           /* OCEAN_SEA_*, the sea this hull is currently floating in */
    unsigned char capsized_ticks;
    unsigned char pad0;
    int   helm_player_id;        /* -1 = unmanned; the ONLY authority over the hull */
    float pos[3];                /* world metres */
    float vel[3];                /* world metres/second */
    float q[4];                  /* unit quaternion x,y,z,w -- CANONICAL attitude */
    float angvel[3];             /* body frame, radians/second */
    float throttle;              /* -1..1, a rate command, not a speed */
    float rudder;                /* -1..1 */
    float trim;                  /* -1..1, outboard tilt / sail trim */
    float flow_cm_s;             /* |forward flow| in cm/s, written by the tick, read by the wire + rules */
    float yaw_deg;               /* memo of q, written ONLY by vessel_tick (renderer/aim/passengers) */
    int   health;
} VesselState;

#define VESSEL_FLAG_ACTIVE    1   /* mirrors `active`, kept for the wire's own flag byte */
#define VESSEL_FLAG_GROUNDED  2   /* keel touching bottom: no rudder authority, no planing */
#define VESSEL_FLAG_CAPSIZED  4   /* roll clamp sustained past vessel-capsize-hold-ticks */
#define VESSEL_FLAG_HELMED    8   /* someone has the wheel (helm_player_id >= 0) */
```

`VesselState` is deliberately POD and self-contained: it is the same shape the wire mirrors, it can be `memcpy`'d out
of a snapshot, and `protocol.h` never needs to include `vessel.h` (which would be a cycle, since `vessel.h` needs
`protocol.h` for the packet types).

### 1.3 `packages/simulation/vessel.h` — the archetype table and the tick surface

```c
#include "protocol.h"
#include "ocean.h"        /* ocean_height_m, ocean_normal_m, OCEAN_MAX_PROBES */

#define VESSEL_MAX_PROBES 8        /* must equal OCEAN_MAX_PROBES; asserted in vessel_test.c */
#define VESSEL_ARCH_COUNT 4        /* skiff, sloop, barge, longboat -- all in PARENA */

typedef struct {
    float fwd, right, up;   /* hull-local metres from the centre of mass */
    float keel;             /* hull-local Y of the bottom at this probe (negative) */
    float area_m2;
} VesselProbe;

typedef struct {                       /* built ONCE at install, from PARENA */
    float mass_kg;
    float hull_h, beam_m, len_m;
    float max_speed_mps;
    float thrust_n;
    int   probe_count;
    VesselProbe probe[VESSEL_MAX_PROBES];
} VesselArchetype;

/* install/teardown (the airplane_rules_install precedent) */
void vessel_rules_install(void);
void vessel_pool_reset(void);

/* the authoritative tick: one call per simulated tick, no allocation, no clock reads */
void vessel_tick_all(float dt, double ocean_t_s, unsigned int now_ms);

/* one hull, exposed so a test can drive it without a world */
void vessel_tick_one(VesselState *v, const VesselArchetype *a, float dt, double ocean_t_s);

/* deck passengers + helm wiring (see §3) */
void vessel_deck_sync_all(unsigned int now_ms);
int  vessel_board(VesselState *v, PlayerState *p);     /* policy in vessel_interact.h */
int  vessel_leave(VesselState *v, PlayerState *p);

/* the transform everything else asks for: hull-local metres -> world metres */
void vessel_local_to_world(const VesselState *v, const float local[3], float out[3]);
```

The pool itself is `VesselState g_vessels[MAX_VESSELS];` in `vessel.c`-equivalent host code (the repo's convention is
header-and-statics, e.g. `local_game.h`), plus the same array declared in `LocalState` — one or the other, decided at
implementation time; **[VERIFY IN REPO]** whether `LocalState` is the single owner for vehicles or whether the vehicle
systems keep private pools (buggies appear in both `LocalState.buggies` and the `LocalGameState` the tests build).

### 1.4 PARENA: `PARENA/stdlib/shankpit/vessel_rules.prn`

A new module, sibling to `ocean_rules.prn`, same conventions: `(module …)`, `(export …)`, `defn` returning `I32`
for anything that is a decision, `F64` only for geometry. Units at the boundary: **centimetres/second, millimetres,
permille, centi-degrees** — integers, so a decision can be compared without float ambiguity, exactly as
`ocean_rules.prn` already does with `speed-mm-s` and `permille`.

```lisp
(module shankpit/vessel-rules)
(export vessel-archetype-count
        vessel-mass-kg vessel-hull-height-mm vessel-beam-mm vessel-length-mm vessel-probe-count
        vessel-max-speed-cm-s vessel-thrust-n
        vessel-rudder-authority-permille vessel-keel-grip-permille
        vessel-throttle-rate-permille vessel-rudder-centre-permille
        vessel-planing-scale-permille vessel-max-pitch-cdeg vessel-max-roll-cdeg
        vessel-angular-damp-permille vessel-capsize-hold-ticks vessel-substep-threshold-cm-s
        vessel-disconnect-throttle-decay-permille
        vessel-mount-reach-mm vessel-dismount-clearance-mm vessel-deck-max)

;; 0 SKIFF  1 SLOOP  2 BARGE  3 LONGBOAT
(defn vessel-archetype-count [] : I32 4)

(defn vessel-mass-kg       [(a : I32)] : I32  ...)   ;; 700 / 2400 / 6000 / 3200
(defn vessel-hull-height-mm[(a : I32)] : I32  ...)   ;; how deep the hull is, drives submerged-permille
(defn vessel-beam-mm       [(a : I32)] : I32  ...)   ;; dismount + hull-AABB test
(defn vessel-length-mm     [(a : I32)] : I32  ...)
(defn vessel-probe-count   [(a : I32)] : I32  ...)   ;; 4..8, NEVER above OCEAN_MAX_PROBES
(defn vessel-max-speed-cm-s[(a : I32)] : I32  ...)   ;; hard clamp, so no integration can run away
(defn vessel-thrust-n      [(a : I32)] : I32  ...)   ;; newtons at full throttle

;; Rudder authority is a function of FLOW, not of rudder angle: a stopped hull cannot pivot.
;; Rises to full authority around planing speed, then bleeds slightly at the top end.
(defn vessel-rudder-authority-permille [(flow-cm-s : I32)] : I32
  (if (<= flow-cm-s 20) 0
    (if (>= flow-cm-s 400) 900
      (/ (* flow-cm-s 900) 400))))

;; Sideways grip: how much of the hull's lateral velocity the water kills per second, permille.
(defn vessel-keel-grip-permille [(a : I32)] : I32 ...)

;; Command slew: these are what make a helm feel heavy instead of digital.
(defn vessel-throttle-rate-permille    [] : I32 ...)   ;; of full travel per second
(defn vessel-rudder-centre-permille    [] : I32 ...)   ;; return-to-centre rate with no input
(defn vessel-planing-scale-permille    [(a : I32)] : I32 ...)  ;; multiplier on ocean-planing-lift-mm
(defn vessel-max-pitch-cdeg            [(a : I32)] : I32 ...)  ;; 2500 = 25.00 deg
(defn vessel-max-roll-cdeg             [(a : I32)] : I32 ...)
(defn vessel-angular-damp-permille     [(a : I32)] : I32 ...)
(defn vessel-capsize-hold-ticks        [(a : I32)] : I32 ...)  ;; roll clamped this many ticks = capsized
(defn vessel-substep-threshold-cm-s    [(a : I32)] : I32 ...)  ;; see §2.4
(defn vessel-disconnect-throttle-decay-permille [] : I32 ...)  ;; see §3.5
(defn vessel-mount-reach-mm            [] : I32 ...)   ;; 500 = 5 m, matching horse_interact's reach
(defn vessel-dismount-clearance-mm     [] : I32 ...)   ;; 600 mm above the waterline
(defn vessel-deck-max                  [] : I32 ...)   ;; 4 passengers + the helm
```

Two rules on this file, both from the existing ocean module:

- `vessel-probe-count` must never exceed `OCEAN_MAX_PROBES`; `vessel_test.c` asserts the table's max against the
  constant, mirroring `vehicle_salvage_test.c:355`.
- Every `defn` here must compile warning-free under the engine's own `-Wall -Wextra -pedantic -Werror` PARENA
  bootstrap before `vessel_rules.c` is committed (same reason `ocean.c` is committed: a checkout without the sibling
  `../PARENA` must still build — `mk/brick.mk:131-143` documents that exact trap).

### 1.5 `packages/simulation/vessel_rules_host.h`

Copy `airplane_rules_host.h` exactly: a `VesselRules` struct of function pointers in `vessel.h`, a
`vessel_set_rules(const VesselRules *)`, built-in defaults equal to the PARENA values so a test that includes only
`vessel.h` still runs, and one `vessel_rules_install()` that points at the generated `vessel_rules.c` symbols. With
nothing installed, the defaults are used — which is what makes `make test-vessel` independent of the PARENA checkout.

```c
typedef struct {
    int (*archetype_count)(void);
    int (*mass_kg)(int a);
    int (*hull_height_mm)(int a);
    int (*beam_mm)(int a);
    int (*length_mm)(int a);
    int (*probe_count)(int a);
    int (*max_speed_cm_s)(int a);
    int (*thrust_n)(int a);
    int (*rudder_authority_permille)(int flow_cm_s);
    int (*keel_grip_permille)(int a);
    int (*throttle_rate_permille)(void);
    int (*rudder_centre_permille)(void);
    int (*planing_scale_permille)(int a);
    int (*max_pitch_cdeg)(int a);
    int (*max_roll_cdeg)(int a);
    int (*angular_damp_permille)(int a);
    int (*capsize_hold_ticks)(int a);
    int (*substep_threshold_cm_s)(int a);
    int (*disconnect_throttle_decay_permille)(void);
    int (*mount_reach_mm)(void);
    int (*dismount_clearance_mm)(void);
    int (*deck_max)(void);
} VesselRules;
static const VesselRules *g_vessel_rules = NULL;
void vessel_set_rules(const VesselRules *r);
```

### 1.6 Where `ocean.h` ends

`ocean.h` is **read, not edited**. The vessel tick uses exactly four existing entry points:

```c
ocean_height_m(x, z, t, sea)                 /* metres, world */
ocean_normal_m(x, z, t, sea, n)              /* unit normal, central difference */
ocean_submerged_permille(depth_mm, hull_mm)   /* PARENA decision */
ocean_planing_lift_mm(speed_mm_s)            /* PARENA decision */
```

and reproduces `ocean_vessel_forces`'s per-probe formula with one change: the force is applied **along `n`** and its
lever arm is the full 3-vector, where `ocean_vessel_forces` applies lift vertically and takes a torque about X only
(`ocean.h:96-135`). That function and `ocean_vessel_step` stay untouched, so `make test-ocean` keeps passing and keeps
meaning what it meant.

---

## 2. Per-tick simulation pipeline

### 2.1 Where it runs

Inside the existing single-threaded tick, in `update_entity`, right where the buggies are ticked
(`packages/simulation/local_game.h:810`, `simulate_buggy_state_ex(..., SHANKPIT_NET_FIXED_DT, ...)`), and before any
passenger position sync. The server's own call site is `apps/server/src/main.c:2904`; the client's predicted tick
reaches the same code through `net_sim.h`'s `shankpit_simulate_movement_tick` (:275). Tick cadence is ~62.5 Hz
(`usleep(16000)`, `:3072`) with `SHANKPIT_NET_FIXED_DT 0.016f` (`net_sim.h:8`) — **one dt, one loop, both sides**.

Ordering inside `update_entity` **[VERIFY IN REPO — the exact insertion point relative to player movement, because
passengers must be moved after their hull and before combat resolution]**:

```
per tick:
  1  vessel_ingest_inputs()      apply each helmed vessel's last VESSEL_INPUT_AXES to its VesselState
  2  vessel_tick_all(dt, ocean_t, now)
  3  vessel_deck_sync_all(now)   pin helm + passengers to their hull-local anchors
  4  (existing) player movement, weapons, mobs, snapshot
```

### 2.2 `vessel_tick_one`, in order

Each step names what it writes; nothing else may write those fields.

1. **Command slew.** Move `throttle` toward the input at `vessel-throttle-rate-permille`/second; with no rudder
   input, move `rudder` toward zero at `vessel-rudder-centre-permille`/second. Clamp both to [-1, 1]. *Writes:
   `throttle`, `rudder`.* (Slewing is the difference between a helm and a switch; without it a keyboard produces
   digitiser-like impulses.)
2. **Rebuild the basis once.** From `q`, compute the 3×3 row-major basis into a stack local (forward, right, up).
   Never recompute it per probe.
3. **Flow.** `flow_cm_s = dot(vel, forward_basis) * 100`. *Writes: `flow_cm_s`.* This one number is consumed by the
   rudder authority rule, the planing rule, and the wire.
4. **Per-probe water query.** For each of `probe_count` probes: transform the hull-local offset to world
   (`vessel_local_to_world`), sample `ocean_height_m` and `ocean_normal_m` there, compute
   `depth = surface - (world_probe_y + keel) + planing_rise`, where
   `planing_rise = ocean_planing_lift_mm(|flow|) * vessel-planing-scale-permille / 1000 / 1000` metres. If
   `depth <= 0`, contribute nothing (a probe in the air is not a force).
5. **Force per probe.** `submerged = ocean_submerged_permille(depth_mm, hull_mm)/1000`;
   `magnitude = depth * area_m2 * 1025.0f * OCEAN_GRAVITY_MPS2 * 0.408f * submerged` — the same constant
   `ocean_vessel_forces` uses (`ocean.h:107`), kept in one named helper so it is changed in one place; force vector is
   `magnitude * n`. Accumulate `F` and `τ += (probe_world - pos) × F`.
6. **Hydrodynamic drag, split two ways.** Longitudinal: `ocean_drag_permille(|flow|, submerged_avg)` as a decel on
   the forward axis. Lateral: `vessel-keel-grip-permille` as a decel on the right axis — this is what stops a boat
   sliding sideways like a car on ice, and it costs one dot product per axis. Vertical drag stays the existing
   `* 0.98f` per tick smoothing (`ocean.h:142`), reproduced in the vessel integrator.
7. **Thrust.** `F += forward * (vessel_thrust_n(archetype) * throttle)` while `FLAG_GROUNDED` is clear. With the keel
   on the bottom, thrust is halved (a beached boat can still be wiggled off) — a host rule, named here so it is not
   discovered as a bug.
8. **Rudder torque.** `τ.y += authority(flow_cm_s) * rudder * (flow_cm_s/100) * k_rudder`. Authority is
   *proportional to flow*, so a stationary hull cannot turn: that is the "zero-speed rudder" edge case in §5, made
   impossible by construction rather than clamped.
9. **Gravity.** `F.y -= mass * OCEAN_GRAVITY_MPS2`.
10. **Integrate, semi-implicit Euler.** `vel += (F/mass) * dt`; clamp `|vel|` to `max_speed`; `pos += vel * dt`.
    Angular: `angvel += (τ / I) * dt` with `I` estimated from the archetype's own dimensions
    (`mass * (len² + beam²) / 12`, floor-clamped at 1, exactly the shape `ocean.h:158` uses for the 1-D case), then
    apply `vessel-angular-damp-permille` per second, then integrate the quaternion
    (`q += 0.5 * ω ⊗ q * dt`, normalize with `__builtin_sqrtf`).
11. **Clamp attitude, bleed the excess.** Convert to pitch/roll; if either exceeds
    `vessel-max-{pitch,roll}-cdeg`, clamp the angle **and** zero the offending angular-velocity component. Clamping
    the angle alone leaves the velocity pushing, which is how a hull in a tempest ends up vibrating at the clamp for
    ever. If roll sits clamped for `vessel-capsize-hold-ticks`, set `FLAG_CAPSIZED` (deck becomes unwalkable, helm
    authority drops to 0, throttle ramps to 0) — a real fail state, not a visual.
12. **Memos.** Write `yaw_deg` from `q` (one `atan2f`), write `sea` from the scene's current sea state, and clear
    `FLAG_HELMED` when `helm_player_id < 0`.

Total: one `atan2f`, `probe_count` × (2 `cos`-based height samples × 4 for the normal) — i.e. the same cost class as
`ocean_vessel_step` per hull, times 24 in the worst case. That is affordable at 62.5 Hz and it is why no thread is
wanted.

### 2.3 Why normals, not straight-up lift

`ocean_vessel_forces` lifts each probe vertically and derives a pitch torque from the X lever (`ocean.h:107-121`).
That is correct for "does this settle at a draft" and wrong for a boat, for two reasons:

- a hull on a slope must be pushed *along* the slope normal, or it has no roll response at all and a beam-sea cannot
  capsize anything;
- the lever arm must be the full 3-vector or a wave under one gunwale produces pitch where it should produce roll.

The formula is otherwise identical, which keeps the water tuning honest: `test-ocean` still pins the vertical case,
`make test-vessel` pins the 3-D case.

### 2.4 Substepping (deterministic, state-driven)

Buoyancy is a spring. At `dt = 0.016` a light hull in a tempest can be stiff enough to ring. The rule:

```
if (sea >= OCEAN_SEA_STORM || |flow_cm_s| > vessel-substep-threshold-cm-s(archetype))
    run 2 substeps of dt/2
else
    run 1 step of dt
```

Chosen from **state**, never from wall-clock or frame time, so the client and server take the same branch. That is the
whole point: a substep count derived from `SDL_GetTicks` would desync a prediction in exactly the weather it was
meant to stabilise. `dt/2` and not `dt/3`: two is enough to keep the spring stable at these constants, and one extra
branch is one extra branch.

### 2.5 The determinism contract, stated precisely

- Compile the simulation path with `-ffp-contract=off`, no `-ffast-math`, no `-march=native`, and `__builtin_sqrtf`
  (not `sqrt`) for normalisation. `gcc -std=gnu99 -Wall -Wextra -Werror` is already the test flag
  (`mk/brick.mk:147`); the three extra flags are added to the vessel target.
- Same binary + same inputs + same tick ⇒ identical bytes. That is what `make test-vessel`'s storm test asserts, and it
  is what the netcode needs.
- Cross-platform: libm `cos` (inside the PARENA-emitted `ocean.c`) is not guaranteed bit-identical across libms. We do
  not claim it, we absorb it: the server's hull state is authoritative, and the client's job is to be *close* and then
  converge (§4.5). A client that is 2 mm off in wave phase is invisible; a client that is 2 m off is a correction.
- No float equality in tests except through `memcmp` on the whole struct after zeroing it (padding included), which is
  a deliberate trick: `vessel_pool_reset` must `memset` the pool so padding bytes are stable and `memcmp` is a real
  determinism check rather than a coin flip.

---

## 3. Mounting, helm control, and deck relativity

### 3.1 States

```
UNMANNED ──MOUNT──▶ ABOARD(passenger) ──HELM──▶ HELMED
    ▲                     │                       │
    └────DISMOUNT─────────┴──────DISMOUNT──────────┘
```

- **UNMANNED**: `helm_player_id = -1`. Throttle decays to 0 at `vessel-disconnect-throttle-decay-permille`/second,
  rudder centres. The hull drifts and settles. It is **not** deleted and not "parked": it keeps floating, which is
  what makes it findable again.
- **ABOARD**: the player is pinned to a deck anchor, cannot be moved by movement input, can be moved by the hull.
- **HELMED**: exactly one player, `helm_player_id`. Only that player's `PACKET_VESSEL_INPUT` axes are applied. Nobody
  else can wake a hull by leaning on W.

There is no separate "sail" state. Wind is cosmetic in this slice (§0.2).

### 3.2 The request channel: `packages/simulation/vessel_interact.h`

Copying `horse_interact.h`'s structure deliberately, including the negative-code refusals, because the reason that
file exists applies word for word here: a remote peer's word about a vehicle must be turned into a world change in
one auditable place.

```c
#define VESSEL_INTERACT_REACH_M 5.0f        /* = vessel-mount-reach-mm/1000 */

#define VESSEL_INTERACT_OK                    1
#define VESSEL_INTERACT_REFUSED_STATE        -1   /* no such caller / bad slot */
#define VESSEL_INTERACT_REFUSED_NOTHERE      -2   /* no such vessel, or in another scene */
#define VESSEL_INTERACT_REFUSED_OUT_OF_REACH -3
#define VESSEL_INTERACT_REFUSED_BUSY         -4   /* helm taken */
#define VESSEL_INTERACT_REFUSED_DECK_FULL    -5   /* deck_max passengers already aboard */
#define VESSEL_INTERACT_REFUSED_NOT_HELM     -6   /* tried to steer somebody else's boat */
#define VESSEL_INTERACT_REFUSED_CAPSIZED     -7   /* deck unwalkable, helm dead */
#define VESSEL_INTERACT_REFUSED_NO_ROOM      -8   /* dismount: no valid dry spot (see §3.4) */

int vessel_interact_apply(LocalState *s, PlayerState *p, int vessel_id, int kind, int8_t throttle,
                          int8_t rudder, int8_t trim, unsigned int now_ms);
```

Rules, all server-side, all returned rather than sent (the wire carries no ack; the next snapshot shows the truth,
same as `horse_sync.h`'s own design):

- caller live and welcomed (the server checks that before calling, `apps/server/src/main.c:1764` precedent);
- vessel exists, `active`, in the caller's own `scene_id`;
- `MOUNT` requires reach ≤ `vessel-mount-reach-mm`, a free deck slot, and not capsized;
- `HELM` requires already aboard; takes the wheel if nobody has it;
- `DISMOUNT` requires aboard (and is refused with `NO_ROOM` rather than teleporting anyone into water or a hull);
- `AXES` requires `helm_player_id == caller`. Anything else is `REFUSED_NOT_HELM` and changes nothing. This is the
  only place a remote peer can influence a hull.

### 3.3 Deck relativity

A player standing on a pitching deck must be a **hull-local offset**, not a world position — otherwise the passenger
lags one tick behind every wave, which reads as sliding.

```c
/* On PlayerState (server-side, not on the wire -- the vessel row already says who is aboard) */
int   vessel_id;         /* -1 = not on a deck */
float deck_local[3];     /* metres in hull frame: fwd, right, up (up = deck height above COM) */
float deck_yaw_deg;      /* look yaw RELATIVE to hull heading */
```

Per tick, `vessel_deck_sync_all` (step 3 in §2.1) does, for the helm and every passenger:

```c
vessel_local_to_world(v, p->deck_local, world);
p->x = world[0]; p->y = world[1]; p->z = world[2];
p->yaw = v->yaw_deg + p->deck_yaw_deg;      /* wrapped */
p->vx = p->vy = p->vz = v->vel[...];        /* inherit, so a shot fired aboard leads correctly */
p->on_ground = 1;
p->in_vehicle = 1; p->vehicle_type = VEH_VESSEL;
```

Client side, the *same* rule must hold in two places:

- `shankpit_simulate_movement_tick` (`net_sim.h:275`) must early-out for `VEH_VESSEL` exactly as it does for
  `VEH_HELICOPTER`/`VEH_BUGGY` (`:277`). Otherwise the on-foot integrator fights the deck transform and the player
  visibly jitters between two positions every tick.
- the client's predicted vessel tick (§4.5) computes the passenger's world position from its own predicted `q`, so a
  passenger's view of the deck is derived, never received. The server's `NetPlayer` row is then only a correction.

Small angles: at pitch/roll under ~5°, the hull-local offset is within centimetres of "player stands at
`pos + deck_y`"; above that the transform matters and is why this is specified rather than approximated.

### 3.4 Dismount safety — fail closed

Copying `buggy_try_exit`'s shape (`local_game.h:645`), which already samples candidate offsets and collision-tests
them, but with the water added:

```
candidates, in order:
  1..4  port/starboard/forward/aft at (beam/2 + 1.2 m), (len/2 + 1.2 m) in hull frame
  5..8  the same four rotated 45 degrees
for each candidate:
    world = vessel_local_to_world(candidate)
    if world.y < ocean_height_m(world.x, world.z, ocean_t, sea) + vessel_dismount_clearance_mm -> skip
    if point_in_hull_aabb(world, v) (beam/2 + 0.4 m margin)                                            -> skip
    if heli_point_collides(world.x, world.y + 1.0f, world.z)                                           -> skip
    accept: place the player, clear vessel_id, in_vehicle = 0, land on the surface
if none accepted: return VESSEL_INTERACT_REFUSED_NO_ROOM, player stays aboard
```

Three invariants, all testable as pure functions of a `VesselState + sea + terrain query`:

1. a dismounted player is never below the local water height plus clearance;
2. a dismounted player is never inside the hull's own box (the "clipping inside the hull" report this spec exists to
   prevent);
3. refusal is safe — staying aboard is always a legal outcome, so no code path can strand a player in geometry.

`terrain_sample_height` and `heli_point_collides` are already the engine's shared world queries for this
(`local_game.h` buggy exit, `airplane_flight.h` taxi collision).

### 3.5 Disconnect, death, scene change

| Event | Behaviour | Where |
|---|---|---|
| helm's client times out (`ClientMeta.last_heard_ms`, `protocol.h:360-363`; timeout constant **[VERIFY IN REPO]**) | clear `helm_player_id`, set throttle target 0 with `vessel-disconnect-throttle-decay-permille`, centre rudder. Hull keeps floating and drifting | `vessel_tick_one` step 12 + the existing disconnect sweep |
| helm dies | same as disconnect, immediately. A corpse does not steer | `vessel_interact_apply` |
| helm changes scene (portal/NOCK) | dismount attempt first; on `NO_ROOM`, the player is **pulled** to the scene-change point and the hull is released — a scene change is the one case where staying aboard is not an option, because the scene ids would disagree | scene-change handler |
| helm disconnects while capsized | hull stays capsized; the pad is its own recovery (next hull that comes alongside can board it) | `FLAG_CAPSIZED` |
| vessel destroyed (health ≤ 0) | `active = 0`, occupants dismounted through §3.4 with clearance forced to 0 (swim out), helm cleared | damage path |
| server restart | pool is zeroed; boats are **not** persisted in V0. Named as deferred, not forgotten | `vessel_pool_reset` |

---

## 4. UDP wire protocol and wave reconciliation

### 4.1 `PACKET_VESSEL_INPUT` — client → server

New id `28` (`27` is the highest today, `PACKET_CHAT`, `protocol.h:236`). Sent at the client's input rate (same beat
as `UserCmd`), fire-and-forget like `PACKET_KIT_CALL` and `PACKET_HORSE_INTERACT`: a lost datagram is a helm input
that did not happen, and the next snapshot shows the hull where it actually is.

| Off | Size | Field | Notes |
|---|---|---|---|
| 0 | 10 | `NetHeader hdr` | `type = PACKET_VESSEL_INPUT`, `client_id` filled by the server side |
| 10 | 1 | `unsigned char vessel_id` | pool slot, 0..MAX_VESSELS-1 |
| 11 | 1 | `unsigned char kind` | `VESSEL_INPUT_AXES/MOUNT/DISMOUNT/HELM` |
| 12 | 1 | `signed char throttle` | -100..100 → -1.00..1.00 |
| 13 | 1 | `signed char rudder` | -100..100 |
| 14 | 1 | `signed char trim` | -100..100 (read only for `AXES`) |
| 15 | 1 | `unsigned char buttons` | bit0 dismount, bits1-7 reserved, must be ignored |
| 16 | 2 | `unsigned short client_tick` | the client's own input counter; the server uses it only to discard stale/reordered input |
| 18 | 2 | `unsigned char pad[2]` | keeps the struct 20 bytes on both toolchains |

Written out rather than reusing `UserCmd` (`protocol.h:607-615`) on purpose: `UserCmd` is a *wish vector* for on-foot
movement (`fwd/str/yaw/pitch` as floats); a helm is a *rate command* with slew. Folding one into the other would
couple the boat to the soldier's contract and to its bandwidth (20 B vs 30 B).

```c
#define VESSEL_INPUT_AXES     0
#define VESSEL_INPUT_MOUNT    1
#define VESSEL_INPUT_DISMOUNT 2
#define VESSEL_INPUT_HELM     3
```

### 4.2 Vessel rows inside `PACKET_SNAPSHOT` — server → client

A **fourth** count-prefixed section, appended after buggies (`apps/server/src/main.c:2038`), same
"reserve-a-count-byte, fill-after-serializing" discipline:

```
NetHeader | count(players) NetPlayer* | count(heli) NetHelicopter* | count(buggy) NetBuggy* | count(vessel) NetVessel*
```

Older clients break on a fourth section only if they read past the third, and they do not (the parser guards with
`if (cursor < len)`), so appending is backwards-compatible in the direction that matters. Ship order: server first,
then client.

`NetVessel`, **48 bytes**, quantized (not float rows like `NetBuggy`):

| Off | Size | Field | Encoding |
|---|---|---|---|
| 0 | 1 | `u8 id` | pool slot |
| 1 | 1 | `u8 scene_id` | |
| 2 | 1 | `u8 archetype` | `VESSEL_ARCH_*` |
| 3 | 1 | `u8 flags` | `VESSEL_FLAG_*` |
| 4 | 1 | `s8 helm_player` | -1 = unmanned |
| 5 | 1 | `u8 sea` | `OCEAN_SEA_*` — a client never predicts with the wrong sea |
| 6 | 1 | `u8 throttle` | -100..100 |
| 7 | 1 | `u8 rudder` | -100..100 |
| 8 | 12 | `s32 x, y, z` | **millimetres**, ±2147 km, 1 mm resolution |
| 20 | 2 | `u16 yaw` | **centi-degrees**, 0..35999, wraps |
| 22 | 2 | `s16 pitch` | centi-degrees, ±327° |
| 24 | 2 | `s16 roll` | centi-degrees |
| 26 | 6 | `s16 vx, vy, vz` | **cm/s**, ±327 m/s |
| 32 | 6 | `s16 wx, wy, wz` | **centi-rad/s**, ±327 rad/s |
| 38 | 2 | `u16 speed` | cm/s, for audio and the HUD |
| 40 | 2 | `u16 health` | |
| 42 | 6 | `u8 pad[6]` | explicit, so `sizeof` is toolchain-independent |

```c
typedef struct {
    unsigned char id, scene_id, archetype, flags;
    signed char helm_player, sea, throttle, rudder;   /* sea/throttle/rudder are unsigned on the wire */
    int  x, y, z;
    unsigned short yaw;
    short pitch, roll;
    short vx, vy, vz;
    short wx, wy, wz;
    unsigned short speed, health;
    unsigned char pad[6];
} NetVessel;   /* asserted == 48 in vessel_test.c */
```

24 rows × 48 B = 1152 B worst case, added to a snapshot whose buffer already assumes every entity in one scene. A
`MAX_VESSELS` of 24 is generous for an archipelago scene; if it ever fills, the existing rule applies — send what
fits, and the next snapshot heals (`PACKET_BRICK_STATE`'s own documented stance).

**Why quantize here when `NetBuggy` uses floats.** A car's row is 1 of 16 at ~30 Hz in a town scene; boats are 24
slots on a 62.5 Hz broadcast, and hull attitude is the one quantity a client needs smooth. Millimetres and
centi-degrees are below the visual threshold at any sane camera distance and cut the row to 48 B. The deviation is
deliberate and local: one row type, one pair of pack/unpack helpers, no change to any existing row.

### 4.3 Server write path

`apps/server/src/main.c`:

1. buffer sizing at `:1925-1930` gains `+ 1 + MAX_VESSELS * sizeof(NetVessel)`. This is the one line that will
   silently overflow if forgotten — write it first, before the section itself.
2. after `buffer[buggy_count_offset] = buggy_count;` (`:2059`), reserve a vessel count byte and emit rows for vessels
   whose `active` and `scene_id == recipient_scene`.
3. `g_net_diag` gains `vessels_tx` so `NET_SUMMARY_LOG` (`:278`) can show it; not optional, because the first question
   asked of any new packet is "is it on the wire".

### 4.4 Client read path

`apps/lobby/src/main.c`: after the buggy section closes (`:18174` onwards), add the guarded vessel section —
`if (cursor < len)` before reading the count, `if (cursor + (int)sizeof(NetVessel) > len) break;` per row, and
`if (nv->id >= MAX_VESSELS) continue;` — the exact three guards the existing two sections use. Apply:
`flags`/`helm_player` set the occupant's `in_vehicle`/`vehicle_type = VEH_VESSEL` as `:18167` does for helicopters,
then unpack the quantized fields with the shared helpers. Because the client also *predicts* the hull, the received
row is stored as the correction target, not blitted over the predicted state (§4.5).

### 4.5 Prediction and reconciliation

The client can run the same `vessel_tick_one` because it has the same rules and the same fixed dt. What it does not
have is the same **wave clock**, so that is the thing the protocol pins.

**Clock anchor.** `head.timestamp` is the server's own millisecond clock (already used this way for
`shield_regen_since_ms`, `:1991`). Define the shared ocean clock as

```c
ocean_t_s = (double)server_ms / 1000.0;
```

The client, on each snapshot: `ocean_t_s = timestamp/1000.0` and then advances it by its own measured frame dt,
`slew`ing at ≤5% toward the newest server value so it never jumps. If the client's anchored `ocean_t_s` differs from
the server's by more than 50 ms, it re-anchors hard (a tab that was backgrounded is not worth a smooth blend). The
server never reads the client's clock; `client_tick` on `PACKET_VESSEL_INPUT` exists only for staleness.

**Prediction.** For each frame: replay the local input queue from the last acknowledged vessel state through
`vessel_tick_one` at `SHANKPIT_NET_FIXED_DT`. Inputs are applied on the tick boundary, never mid-tick, so the client's
tick sequence matches the server's 1:1.

**Correction bands** (on the helmed hull, and on any observed hull the client is drawing):

| Error | Response |
|---|---|
| position ≤ 5 cm and attitude ≤ 0.5° | accept, do nothing — this is quantisation, not drift |
| position 5 cm..50 cm | exponential blend over ≤ 6 snapshots, attitude slerp with factor 0.25 |
| position > 50 cm or attitude > 5° | hard snap to the server row; drop the replayed-but-unacknowledged inputs and re-base the queue |

Hard-snap threshold is 50 cm, not "any error", because a client that re-bases on every millimetre loses its
prediction and feels like it is being dragged. That is the same trade `rinterp` makes for players in the lobby
(`apps/lobby/src/main.c`'s interpolation structs), and it should reuse the same helpers rather than grow a second
interpolator.

**Why the waves cannot be "reconciled" as state.** The field is a pure function of `(x, z, t, sea)` — there is no
wave state to synchronise, only a clock and a sea value. That is exactly why `sea` rides in every `NetVessel` row: the
one input that could silently differ is the one that travels.

### 4.6 Quantization helpers, one definition

```c
static inline int  net_vessel_cdeg_to_i (float deg);      /* round, clamp, wrap for yaw */
static inline float net_vessel_i_to_cdeg (int   cdeg);
static inline int  net_vessel_m_to_mm    (float m);
static inline float net_vessel_mm_to_m    (int mm);
```

In `protocol.h` beside `NetVessel`, used by **both** the server's writer and the client's reader, so round-trip is
exactly one implementation. `vessel_test.c` asserts `unpack(pack(x))` is within half a millimetre and half a
centi-degree for a spread of `x` — not zero, because rounding is the point.

---

## 5. Failure modes and headless CI (`make test-vessel`)

### 5.1 Edge cases, and where each is asserted or enforced

| Case | Invariant | Enforced in |
|---|---|---|
| helm disconnects mid-throttle | throttle reaches 0 within 2 s, rudder centres, hull still floats and is still boardable | `vessel_tick_one` step 1 + §3.5; test 5b |
| rudder at zero speed | yaw rate is exactly 0 when `flow_cm_s <= 20` — a stopped boat cannot pivot | `vessel-rudder-authority-permille`, by construction; test 3's pre-roll assertion |
| storm capsize | pitch/roll clamped to the archetype's maximum **and** angular velocity bled at the clamp, so no ringing | step 11; test 4 |
| capsized hull | throttle authority 0, deck unwalkable, `MOUNT`/`HELM` refused with `REFUSED_CAPSIZED` | §3.2; test 5c |
| probe count over the limit | `probe_count <= OCEAN_MAX_PROBES` at install, and never read past the array | install assert; test 0 |
| NaN/inf in a helm input | rejected at ingest (clamped to [-1,1], NaN → 0), never reaches the integrator | ingest; test 0 |
| altitude abuse (hull launched by a bad wave) | `pos.y` clamped to `ocean_height_m + 50 m` — a clamp, not physics | step 10 |
| two clients mount in the same tick | exactly one wins; the loser gets `REFUSED_BUSY`; deck count never exceeds `deck_max` | §3.2; test 5a |
| dismount with no dry spot | refuse, stay aboard, never strand a player | §3.4; test 5a |
| server restart | pool zeroed, no stale `helm_player_id` pointing at a reused slot | `vessel_pool_reset`, tested |
| snapshot buffer overflow | buffer sized for all 24 rows in one scene; the writer never writes past `cursor` | §4.3 |

### 5.2 The five required assertions

All headless, no SDL2, no OpenGL, no sockets, `-Werror`, ASan+UBSan — the `test-ocean` recipe (`mk/brick.mk:145-151`)
with the vessel flags from §2.5. Each is a real invariant, not a golden number that will rot:

**1. Equilibrium draft in calm water (sea = 0).** Build a skiff, drop it from `y = +5 m` above the waterline, run 900
ticks. Assert: `|Σlift − weight| / weight < 0.02`; `|vy| < 0.02 m/s`; and `y` changed by less than 1 cm over the last
100 ticks (settled, not creeping). Then double the mass and assert the new equilibrium `y` is lower — monotonic, which
catches a sign error in the buoyancy term that a single float would not.

**2. Straight-line acceleration to steady-state planing.** Throttle 1.0 from rest, 1200 ticks, calm→slight sea.
Assert: speed strictly increases over the first 100 ticks; by tick 600 it exceeds 0.9× its final value; and
`|v(1200) − v(1100)| < 0.5%` (a steady state exists at all — the drag curve caps it). Then assert the hull's `y` at
speed is higher than at rest by more than 5 cm, i.e. `ocean_planing_lift_mm` is actually reaching the probes.

**3. Deterministic turning circle under constant rudder + throttle.** Throttle 0.8, rudder +0.5, 1800 ticks. Assert:
`|yaw_rate|` at tick 60 is 0 (no flow yet, no authority — the zero-speed case, for free); heading changes by 360° ± 2°
somewhere in the run; radius `= |v| / |ω|` stays within ±10% once turning is established; and the world path returns
to within 2 m of its own start after the full circle (a circle, not a spiral — which is what a rudder torque that is
not proportional to flow would produce).

**4. Bitwise determinism across 1,000 ticks in storm state (sea = 4).** Two vessels, identical initial state, identical
input script; `memset` the pool first so padding is stable; run 1000 ticks; `memcmp` the two whole `VesselState`
structs. Assert equal. Run it at both substep branches (sea 4 forces 2 substeps) so the branch itself is covered.
This is the property the netcode depends on and the one a well-meaning `-ffast-math` would quietly destroy.

**5. Safe mount/dismount invariants on a pitching hull.** On sea 3, with the hull under way:
   **5a** — mount from 5 m away succeeds; from 6 m it is `REFUSED_OUT_OF_REACH`; a second mount fills the deck and the
   next is `REFUSED_BUSY`/`REFUSED_DECK_FULL`.
   **5b** — at 20 sampled attitude/time points, dismount and assert every accepted position satisfies
   `y >= ocean_height_m(x, z, t, sea) + clearance` and `!point_in_hull_aabb(...)`; assert at least 1 of the 20 accepted
   (the feature is not vacuous), and that a deliberately enclosed hull (all 8 candidates inside the box) returns
   `REFUSED_NO_ROOM` with the player still aboard.
   **5c** — force a capsize (hold roll at the clamp for `capsize-hold-ticks`), then assert `FLAG_CAPSIZED` is set,
   throttle authority is 0, and `MOUNT`/`HELM` are refused with `REFUSED_CAPSIZED`.

Plus the two structural checks that are not physics: `NET_VESSEL_MAX_ENTRIES == MAX_VESSELS` and `sizeof(NetVessel) ==
48` (the `vehicle_salvage_test.c:355` precedent), and the pack/unpack round-trip bound from §4.6.

### 5.3 Makefile wiring

A `test-vessel` target in `mk/brick.mk`, placed directly after `test-ocean` (`:145-151`) and using that target's
exact recipe: same `gcc -std=gnu99 -Wall -Wextra -Werror -g -fsanitize=address,undefined`, same
`-Ipackages/simulation -Ipackages/world -Ipackages/common`, the same `/tmp/shankpit_vessel_test -lm` binary, plus
`-ffp-contract=off` from §2.5. Inputs: `packages/simulation/vessel_test.c`, the generated
`packages/simulation/vessel_rules.c`, and the committed `packages/simulation/ocean.c`. A `VESSEL_RULES_PRN` /
`VESSEL_RULES_C` pair with a `gen_vessel_rules.sh` regeneration rule mirrors the ocean pair at `:138-143`.

The `ifneq ($(wildcard …))` guard on that generator rule is not decoration: `mk/brick.mk:131-137` documents that declaring a generated
`.prn` prerequisite unconditionally broke builds on machines without the sibling PARENA checkout. `vessel_rules.c` is
committed for the same reason `ocean.c` is.

### 5.4 What these tests do not cover (say it out loud)

They do not cover rendering, network loss, a real client's prediction loop, the deck camera, or two clients racing for
the same wheel over an actual socket. Those belong to a lobby/`test_netcode`-class test once the wire exists
(`apps/tests/test_netcode.c` is the existing home for wire-level assertions).

---

## 6. Build order (each step leaves the engine working)

1. **`protocol.h`**: `MAX_VESSELS`, `VEH_VESSEL`, `VesselState`, `NetVessel` + pack helpers, `PACKET_VESSEL_INPUT` 28.
   No behaviour change. Compile everything.
2. **PARENA** `vessel_rules.prn` + `scripts/gen_vessel_rules.sh` + committed `vessel_rules.c`; `vessel.h` +
   `vessel_rules_host.h`; `make test-vessel` with tests 1, 2, 4. *This is the whole physics slice; it needs no server
   and no client.*
3. **Server**: pool init, tick insertion in `update_entity`, snapshot buffer + vessel section, diagnostics.
   `make test-vessel` gains test 3.
4. **Interact**: `vessel_interact.h`, `PACKET_VESSEL_INPUT` ingest in the server's packet dispatch (the
   `PACKET_HORSE_INTERACT` block at `:1764` is the template), deck sync, dismount safety. Test 5.
5. **Client**: parse the vessel section, predicted tick, correction bands, camera/seat hooks.
6. **Then** rendering, and only then `MODE_` content.

Steps 1–4 are server-side and headless. A player can, in principle, be on a boat and never see one before step 5 —
which is exactly the order that keeps `make test-ocean`, `make test-physics` and the existing netcode green
throughout.

---

## 7. Open questions for the founder

Answers change tuning, not structure.

1. **Archetypes.** The spec names four (skiff / sloop / barge / longboat) so the PARENA table has real shape. Which
   ones does the archipelago actually want first?
2. **Capsize.** Is a capsized hull a real, recoverable fail state (righted by another boat, or by waiting out the
   storm), or should the clamp only ever be a visual lean that never takes the helm away?
3. **Persistence.** V0 does not persist boats across a server restart. If boats are meant to be left moored for a
   session, that needs an IDUNA-backed save and a "who owns this hull" answer — a scoping pass of its own.
4. **Passengers and weapons.** May a passenger shoot from the deck? The `NetPlayer` row already carries their state, so
   yes is cheaper than no — but it is a balance decision, not a protocol one.
