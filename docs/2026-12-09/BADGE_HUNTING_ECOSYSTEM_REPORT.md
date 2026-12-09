# Badge hunting across the ecosystem: the simple implementation

**Date:** 2026-12-09
**Scope:** design + implementation report. No code was changed for this report.
**Repos read:** `IDUNA` (`b19b44c`, 2026-12-01), `GoblinFoxDragon` (`917dac5`, 2026-12-03),
`WOTAN`, `PARENA` (the Hamr World client), all checked out under `MONOREPO/var/` or the monorepo.
**Question:** how do we add badge hunting, where do badges live, how does a game server award one,
how does it reach the player in Hamr World, and how does WOTAN show a Badges page?

**Short answer:** put the badge **catalog**, **progress** and **awards** in IDUNA. It is already the
only backend in the stack, it already owns users, characters, agents and per-game identity, and
WOTAN is static files that call IDUNA at `/api/`. The GFD server already has an IDUNA agent
credential and an `idunaclient`; it adds one call at the one place an NM kill is known
(`resolveKill`, `apps2/mud/main.go:1390-1417`). WOTAN gets a `/badges/` page and two nav links.
The client notification is optional: the server can send a chat line on day one, and a structured
`SVBADGE` line plus a toast later.

The important correction to the framing: **do not persist the kill count in the GFD process.** GFD
restarts, has no per-character NM counter today, and the client is not authoritative. Send a
`progress +1` event per NM kill and let IDUNA own the threshold (5). That also makes the award
idempotent and gives WOTAN a progress bar for free.

---

## 1. What already exists (verified)

### IDUNA is the backend

- IDUNA is a Go service; in embedded mode it opens SQLite at `var/iduna.db` and runs every file in
  `migrations/truestore/` (`IDUNA/main.go:49-85`, `internal/store/sqlite.go:61-101`).
- It owns the IAM user (`users.id` is the SSO subject, `users.gamertag` is the WOTAN handle —
  `migrations/truestore/202602220002_iam_rbac.sql:3-16`), the game-player registry
  (`players.player_id`, `provider`, `provider_sub` — `202606200001_players.sql:4-19`), and the MMO
  characters (`characters.character_id`, `characters.player_id` — `202606230001_mmo_schema.sql:8-29`).
- SSO identities are claimed as a game player with the SSO subject as the `player_id`
  (`internal/http/handlers/game_online.go:530-546`, `claimGamePlayer`). GFD's web character is
  created under the same id (`GoblinFoxDragon/apps2/mud/ws_listener.go:563-590`), so for Hamr World
  characters `characters.player_id == users.id`. That is the join that makes a badge page trivial.
- Existing feature handlers follow a clean pattern: a migration for the tables, a handler with
  `RequireAuth`, and routes registered in `main.go`. The hat store is the closest analogue
  (`internal/http/handlers/hats.go:67-184`; routes at `main.go:1678-1690`).
- M2M agents authenticate with `POST /api/v1/auth/agent`; a `permissions` claim is re-derived from
  live `agent_permissions` rows (`internal/http/middleware/auth.go:101-110`). Routes gate with
  `RequirePermission("...")` (`auth.go:187-205`).

### WOTAN is a static site with one shared nav

- The site is static files served by nginx (or by IDUNA's `wotan_site.go` in a release bundle);
  `/api/` is the only dynamic part and goes to IDUNA.
- Every page mounts the same topbar: `<header id="wotan-nav" data-skin="..." data-section="...">`
  and `js/wotan-nav.js`. The account dropdown is built in `render()`
  (`js/wotan-nav.js:392-463`); the account-level tabs are `TABS.acct`
  (`js/wotan-nav.js:91-94`). The `/account/` page is the template for a new account-level page
  (`account/index.html`).
- The session is `getIdunaSession()` from `js/iduna-sso.js:24-33`, with `token` and `playerID`.
- The "purple sub menu" on the home page is the `#wotan-nav[data-skin="dw"]` bar (dark purple
  `--wn-bg: #160b2c`, `css/wotan-hs.css:37-45`) containing the contextual games strip and the
  account menu. Account pages use the cream `acct` skin. A Badges page belongs with the account
  pages, so it gets the same contextual tabs in the `acct` skin, not Deadweight's game tabs.

### GFD already knows how to talk to IDUNA

- `server/idunaclient` is a real IDUNA HTTP client with agent JWT caching
  (`server/idunaclient/idunaclient.go:1-136`). It already has `GetCharacter`,
  `GetCharacterByPlayer`, `CreditGold`, `PostChatMessage`, at the same shape a badge call needs.
- The MUD service has `IDUNA_AGENT_NAME` / `IDUNA_AGENT_SECRET` via
  `~/.config/gfd-mud/env` (`ops/systemd/gfd-mud.service`), and the agent
  `DRAGONSNSHIT-MUD` exists in IDUNA (`migrations/truestore/202607310001_dragonsnshit_mud_agent.sql`;
  `config/agents.json:160-166`). Its permission list is config-as-code and is synced by
  `cmd/bootstrap`.
- The MUD is a single process holding `gw.mu`; kills are resolved in
  `resolveKill(p, killedMob, ...)` while that lock is held (`apps2/mud/main.go:1390-1417`). The NM
  test is already there:

  ```go
  isNM := int32(0)
  if strings.HasPrefix(killedMob.ID, "nm-") {
      isNM = 1
  }
  ```

  That is the exact trigger point. `gw.charIDBySlot[p.slot]` maps a live session to the IDUNA
  `character_id` (`main.go:732`).

### There is no existing achievement system

- WOTAN's `js/club-badges.js` is only club **role** badges (manager/coach/player) rendered on a
  Hearthstone profile. It is not a badge/achievement store.
- `rg -i 'badge|achievement'` over IDUNA finds only that club code, NOCK UI, and unrelated strings.
  There is no catalog, no award endpoint, no per-user badge table. This is greenfield.

---

## 2. The design in one diagram

```
GFD MUD (authoritative kill)
  resolveKill(): isNM?  ──► badge worker (off gw.mu)
                                 │  POST /api/v1/badges/progress
                                 │  Authorization: agent JWT (DRAGONSNSHIT-MUD)
                                 ▼
                            IDUNA
                              badge_catalog        (what badges exist, thresholds)
                              player_badges        (owner_id, badge_id, progress, earned_at)
                                 │
                                 ├─ POST response {newly_earned:true}
                                 │      └─► GFD sends the player a line ("BADGE: ...")
                                 │
                                 └─ GET /api/v1/badges/me   (WOTAN session JWT)
                                        └─► /badges/ page, account menu
```

Three rules keep it simple:

1. **IDUNA owns the catalog and the threshold.** A badge is data, not code in three repos.
2. **The game server reports events.** It is the only thing that knows a real NM died, but it does
   not need to remember counts across restarts.
3. **Awards are idempotent.** `(owner_id, badge_id)` is a primary key; replaying the same event
   cannot double-award or inflate beyond the event count.

This matches the user's framing ("the game server awards it") in the way that matters: GFD decides
that a qualifying event happened and initiates the award. IDUNA is the ledger.

### Why not the alternatives

- **Store badges only in WOTAN.** WOTAN has no server. It would need a new service, a database and
  auth, duplicating IDUNA. The static site can only read.
- **Store badges only in GFD.** Then WOTAN cannot show them without proxying to GFD, GFD would need
  a public API and its own user table, and every other game would reinvent it.
- **Store the NM count in GFD memory.** It resets on restart and is per-process. A player could
  reach 4, restart, and never earn the 5th-kill badge. The count must be in IDUNA (or another
  durable store).

---

## 3. Data model

New migration, e.g. `migrations/truestore/202612090001_badges.sql` (SQLite style, matching the
2026 clubs/identity migrations):

```sql
-- Badge catalog. A badge is one row; a game can ship its own rows without a code change.
CREATE TABLE IF NOT EXISTS badge_catalog (
    badge_id    TEXT PRIMARY KEY,
    game        TEXT NOT NULL,                 -- gfd, shankpit460, brawlpit, ...
    name        TEXT NOT NULL,
    description TEXT NOT NULL DEFAULT '',
    icon        TEXT NOT NULL DEFAULT '',      -- emoji or a short asset key for v1
    threshold   INTEGER NOT NULL DEFAULT 1,    -- progress needed; 1 = one-off
    hidden      INTEGER NOT NULL DEFAULT 0,    -- hidden until earned (future)
    sort_order  INTEGER NOT NULL DEFAULT 0,
    created_at  TEXT NOT NULL DEFAULT (datetime('now'))
);

-- One row per (owner, badge). owner_id is the canonical IDUNA user id (users.id).
CREATE TABLE IF NOT EXISTS player_badges (
    owner_id   TEXT NOT NULL,
    badge_id   TEXT NOT NULL,
    progress   INTEGER NOT NULL DEFAULT 0,
    earned_at  TEXT,                           -- NULL until progress >= threshold
    first_at   TEXT NOT NULL DEFAULT (datetime('now')),
    updated_at TEXT NOT NULL DEFAULT (datetime('now')),
    PRIMARY KEY (owner_id, badge_id),
    FOREIGN KEY (badge_id) REFERENCES badge_catalog(badge_id) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS idx_player_badges_owner ON player_badges(owner_id);

-- The one permission the GFD agent needs.
INSERT OR IGNORE INTO permissions (id, name, description) VALUES
  ('00000002-0000-4000-8000-000000000068', 'badges.write',
   'Record badge progress/awards for a player (game server agents only)');

-- super_admin inherits, matching every other feature permission.
INSERT OR IGNORE INTO role_permissions (role_id, permission_id) VALUES
  ('00000001-0000-4000-8000-000000000001', '00000002-0000-4000-8000-000000000068');

-- The example catalog: GFD NM kills.
INSERT OR IGNORE INTO badge_catalog (badge_id, game, name, description, icon, threshold, sort_order) VALUES
  ('gfd-nm-first', 'gfd', 'First Notorious', 'Put down your first notorious monster.', '☠️', 1, 10),
  ('gfd-nm-5',     'gfd', 'Notorious Hunter', 'Put down five notorious monsters.',      '🏹', 5, 20),
  ('gfd-nm-50',    'gfd', 'Notorious Legend', 'Put down fifty notorious monsters.',     '👑', 50, 30);
```

Then add `"badges.write"` to the `DRAGONSNSHIT-MUD` permissions array in `config/agents.json`
(`:163-165`) and re-run `cmd/bootstrap` (or the deploy's bootstrap step) so the
`agent_permissions` row appears. The migration only registers the permission; the grant is
config-as-code, the same as every other agent permission.

**Why `owner_id` and not `character_id`:** a person can have several characters, and WOTAN badges
are account-level. `users.id` is the stable account id. Resolve a character to its owner when the
award arrives:

```sql
-- sketch: character_id -> canonical user id
SELECT COALESCE(
  (SELECT u.id FROM users u WHERE u.id = c.player_id),
  (SELECT u.id FROM users u
     JOIN players p ON p.player_id = c.player_id
     LEFT JOIN users g ON g.google_subject = p.provider_sub
    WHERE p.provider = 'google' AND g.id IS NOT NULL),
  (SELECT u.id FROM users u
     JOIN players p ON p.provider = 'iduna_local' AND p.provider_sub = u.id
    WHERE p.player_id = c.player_id),
  c.player_id                    -- last resort: keep the row even if there is no IAM user yet
) AS owner_id
FROM characters c WHERE c.character_id = ?;
```

For Hamr World web characters the first branch is the whole answer (`player_id == users.id`).
The fallbacks are for legacy SSH characters and Google-linked rows. If the fallback stores a
`player_id` that is not a `users.id`, the badge still exists; it just will not appear on
`/api/v1/badges/me` until the account is linked. That is honest and recoverable.

---

## 4. API

All under `/api/v1/badges`, registered in `IDUNA/main.go` next to the other `mux.Handle` calls.
The path prefix must be added to `wotanAPIPrefixes` only if it is not already under `/api/` — it
is, so no change there.

| Method | Path | Auth | Purpose |
|---|---|---|---|
| `GET` | `/api/v1/badges` | public | catalog: `[{badge_id, game, name, description, icon, threshold, sort_order}]` |
| `GET` | `/api/v1/badges/me` | bearer SSO JWT | catalog LEFT JOIN the caller's `player_badges`: progress + earned_at |
| `GET` | `/api/v1/badges/u/{handle}` | public | same shape for a gamertag (`users.gamertag`), earned only (v1 privacy) |
| `POST` | `/api/v1/badges/progress` | agent + `badges.write` | add `delta` to one badge; award when the threshold is crossed |
| `POST` | `/api/v1/badges/award` | agent + `badges.write` | direct one-off award (no threshold), idempotent |

`progress` request:

```json
{ "character_id": "8f2c...", "badge_id": "gfd-nm-5", "delta": 1 }
```

`progress` response:

```json
{
  "badge_id": "gfd-nm-5",
  "owner_id": "…users.id…",
  "progress": 5,
  "threshold": 5,
  "earned": true,
  "newly_earned": true,
  "earned_at": "2026-12-09T18:04:11Z"
}
```

`award` request is the same minus `delta`; `newly_earned` is true only on the first insert.
Both return `404 unknown_badge` for a catalog miss and `404 character_not_found` for a bad id.

Implementation sketch (one handler file, mirroring `hats.go`):

- Parse JSON with `http.MaxBytesReader` (4 KB), validate `badge_id` and `delta` (clamp `delta` to a
  sane `1..100`; reject otherwise). Never let a caller set `progress` directly.
- Look up the catalog row first; a missing badge is a 404, not an insert.
- Resolve `owner_id` from `character_id` in the same transaction (the SQL above).
- SQLite upsert:
  ```sql
  INSERT INTO player_badges (owner_id, badge_id, progress)
  VALUES (?, ?, ?)
  ON CONFLICT(owner_id, badge_id) DO UPDATE SET
    progress = progress + excluded.progress,
    updated_at = datetime('now');
  ```
  Then read back `progress` and, if `progress >= threshold` and `earned_at IS NULL`, set
  `earned_at = datetime('now')` and report `newly_earned=true`. Wrap the read/update in a
  transaction (or use `RETURNING` where the SQLite build supports it) so two events cannot both
  claim "newly earned".
- `GET /me`: `sub` from `middleware.SubjectFromContext` (`internal/http/handlers/me.go:28-36`),
  query `player_badges WHERE owner_id = sub`.
- `GET /u/{handle}`: resolve `users.id` by `gamertag`; return earned rows only. This is the piece a
  public profile would use later.
- Rate-limit `progress`/`award` like the other agent routes. The event volume is tiny (one call per
  NM kill), but an agent token is powerful; don't make it unbounded.

`RequirePermission("badges.write")` is enough for both POSTs. Do **not** accept a user JWT for
them: a player must not be able to award themselves a badge. Check
`claims["agent_name"]` if an extra guard is wanted, but the permission already scopes it.

---

## 5. GFD: the one call site

### Trigger

`resolveKill` (`apps2/mud/main.go:1390-1417`) is the single place a mob death is credited. It
already computes `isNM` from the `nm-` prefix. Add the badge event next to that block:

```go
// after the isNM calculation, not inside the XP arithmetic
if isNM == 1 && p != nil {
    if cid := gw.charIDBySlot[p.slot]; cid != "" {
        gw.queueBadgeEvent(cid, "gfd-nm-5", 1)   // async; never call HTTP under gw.mu
    }
}
```

Do **not** use `p.name` as the key, and do not call IDUNA inline: `resolveKill` is called with
`gw.mu` held, and a 5-second HTTP timeout there would stall every player in the world.

### Concurrency

`p.send` writes to the connection with no mutex (`main.go:1017-1020`). A badge worker goroutine
must not race the command loop's writes. Two safe options:

1. **Preferred for v1:** a buffered `chan badgeEvent` and a single worker. On success, the worker
   appends a notice to a per-player pending list guarded by `gw.mu`; the existing 1 Hz game loop
   flushes pending notices to each player. No new locking on the write path.
2. Add a `writeMu sync.Mutex` to `player` and lock it in `send`/`sendf`; then the worker can call
   `p.send` directly. This is a broader change (every write path is affected) and should be its
   own, separately reviewed fix.

Whichever is chosen, copy `character_id` and the player identity **before** releasing the lock.
The player may disconnect before the HTTP call returns; a stale pointer must not be used.

### Slots and identity

- `charIDBySlot[p.slot]` is the normal web/SSH path (`main.go:732`).
- Headless players (Town, `getOrCreateHeadlessPlayer`, `main.go:8686+`) use
  `slot = "headless:" + characterID`; derive the id from the slot or add a small helper. If neither
  is available, skip the badge rather than awarding the wrong character.
- Guests have no character id; skip. A guest who later claims an account does not retroactively
  earn kills, which is acceptable for v1 and worth stating in the UI.

### Threshold ownership

The GFD server sends `delta:1` for every NM kill. It does **not** check "is this the 5th". IDUNA
increments and awards at 5. That means:

- a restart cannot lose the count;
- the same NM killed twice counts twice (correct for a lifetime badge);
- the response's `newly_earned` is the only thing the server needs to announce;
- WOTAN can show "3 / 5" without a second counter.

If the founder specifically wants the server to evaluate the threshold, the alternative is a
`GET /api/v1/characters/:id/badges` read on connect plus an in-memory map. That is more code, more
failure modes, and no benefit. Recommend the counter in IDUNA.

### Party kills

`resolveKill` credits the killing blow's `p`; party members get XP through the party loop below.
For v1, badges credit the killer only. If party credit is wanted, the same event must be queued for
each member in `gw.playerParty` / `gw.parties` (the loop already exists at `main.go:1419+`), and
the badge description should say "party" or the rule should be "killing blow". Pick one and write
it down.

### Prerequisite

The notorious-monster report from earlier today (`NOTORIOUS_MONSTER_ZONE_REPORT.md`) found that
NMs in the starter zones spawn at `SceneID: 0` / `Pos: 0` and `ReadyToSwing` rejects them, so they
cannot currently be hit. The 5-NM badge is unreachable until that is fixed. Ship the badge system
behind the fix, or the first badge hunters will report "the counter never moves".

---

## 6. Telling the player in Hamr World

### Day one (no client change)

The MUD is a text protocol. On `newly_earned`, send the player a normal line, e.g.:

```
*** BADGE EARNED: Notorious Hunter (5 notorious monsters) ***
```

It appears in the existing chat/log pane. This satisfies "the server fires off the award to the
client" with zero wasm/host work, and it is the safest first ship. Use the badge name from the
`progress` response, not a hard-coded string, so the catalog stays the source of truth.

### Optional: structured `SVBADGE` + toast

The Hamr host already has a line dispatcher at `nk_host_survival.prn:1057-1067`; unknown `SV*`
lines fall through to `svu-on-wire!`/`surv-on-svpos!`. Add:

```lisp
(if (= (js/call text "startsWith" "SVBADGE ") true) (surv-on-svbadge! text)
    ...)
```

Suggested line (space-separated, name last so it can contain spaces):

```
SVBADGE <badge_id> <progress> <threshold> <earned 0|1> <name...>
```

The host writes it into a small mailbox (the atmosphere/SVSTAT mailboxes are the existing
pattern), and `survival.wasm` draws a banner for ~3 seconds. The death screen and HUD already have
text helpers, so this is a contained `sv_badge.prn` addition. This is a nice-to-have; the chat line
is enough for the first version and does not touch `survival.wasm`.

Do not send the badge line from a goroutine that writes `p.w` concurrently; it goes through the
same pending-notice flush as the chat line.

---

## 7. WOTAN: the Badges page and the two links

### The page

Create `WOTAN/badges/index.html`, modelled on `account/index.html`:

- `<header id="wotan-nav" data-skin="acct" data-section="badges"></header>`
- the same `club-wrap narrow` main, a skeleton, `iduna-sso.js`, `wotan-nav.js`, `hs-api.js`,
  `hs-ui.js`, `cookie-consent.js`
- new `js/badges-api.js` and `js/badges-page.js`

`badges-api.js` is the only place that knows the endpoints (same house rule as `redeem-api.js`):

```js
// GET /api/v1/badges/me   Authorization: Bearer <getIdunaSession().token>
// -> { badges: [{badge_id, game, name, description, icon, threshold, progress, earned_at}] }
```

`badges-page.js` renders:

- a summary line ("7 of 24 earned");
- a grid of cards: icon, name, game, description, and either "Earned <date>" or a progress bar
  `progress / threshold`;
- earned cards first, then in-progress, then unearned;
- a signed-out state: a plain-text `data-signin` anchor to `WotanNav.signInURL()` (the nav owns
  sign-in; pages must not render their own button — `wotan-nav.js:2-4`);
- an error state that says the API is unavailable, not a blank page.

Use the existing `hs-panel` / `club-sec` classes so it matches `/account/` and the clubs pages.
No new CSS framework; reuse `wotan-hs.css` and, if needed, a small `wotan-badges.css`.

### The two links

1. **Contextual submenu (the `acct` tabs):** add a tab in `TABS.acct`
   (`js/wotan-nav.js:91-94`):

   ```js
   acct: [
     ['account', 'Account', '/account/'],
     ['badges', 'Badges', '/badges/'],
     ['redeem', 'Redeem a code', '/redeem/']
   ],
   ```

   Because the page sets `data-section="badges"`, the tab renders with `aria-current="page"`. This
   is the same contextual submenu the home page uses, in the account skin.

2. **Account dropdown:** in `render()` (`js/wotan-nav.js:407-443`), add one menu item before
   "Account & linked accounts":

   ```js
   menu.appendChild(el('a', { role: 'menuitem', href: '/badges/', text: 'Badges' }));
   ```

   This appears for every skin, right where a signed-in user clicks their name. Put it before the
   `<hr>` and the Sign out button.

If the home page should also advertise it, add a "Badges" card to the `More from WOTAN` grid in
`index.html` (the `.more` card pattern), but that is optional and not part of "show it in the
account menu".

### Profile relationship

`/badges/` is the account-level page. If the founder wants badges on the Hearthstone/GFD profile
pages later, `GET /api/v1/badges/u/{handle}` already returns the public set, and
`hearthstone/u.html` would mount a small badge row the way `club-badges.js` mounts club roles.
That is a follow-up, not needed for the page to exist.

---

## 8. The worked example: 5th NM kill in Hamr World

1. The player kills a mob whose id starts with `nm-` in a GFD room. The server is authoritative.
2. `resolveKill` sets `isNM = 1` (`main.go:1407-1409`) and queues
   `(character_id, "gfd-nm-5", +1)`.
3. The badge worker calls `POST /api/v1/badges/progress` with the DRAGONSNSHIT-MUD agent JWT.
4. IDUNA resolves `character_id → owner_id` (web character: `player_id == users.id`), upserts
   `player_badges.progress` from 4 to 5, sets `earned_at`, returns
   `{progress:5, threshold:5, newly_earned:true, name:"Notorious Hunter"}`.
5. GFD sends the player `*** BADGE EARNED: Notorious Hunter ***` (and, later, `SVBADGE ...` for a
   toast).
6. The player opens `wotan.okemily.com/badges/`, signs in with the same IDUNA account, and
   `GET /api/v1/badges/me` returns the earned row. The account dropdown now has a Badges link.
7. If the player has other characters under the same account, their NM kills aggregate into the
   same row. That is the intended account-level behaviour; state it in the badge description.

---

## 9. Deploy order

1. **IDUNA:** migration + handler + route + `config/agents.json` permission; run migrations and
   bootstrap. Verify `GET /api/v1/badges` returns the catalog and a manual agent `progress` call
   increments a test character.
2. **GFD:** `idunaclient.BadgeProgress`, the queue/worker, the `resolveKill` hook, the chat line.
   Build and deploy with `ops/deploy` (it restarts `gfd-server-go` + `gfd-mud` and health-checks;
   `ops/deploy` is the existing path, not a new one). Verify with a real NM kill on a test
   character; check the MUD log for the IDUNA status and the `player_badges` row.
3. **WOTAN:** `/badges/` page, JS, nav tab + menu item. A push to WOTAN main auto-deploys; the page
   works as soon as IDUNA is live. If the page ships first, it shows its honest "unavailable"
   state.
4. **PARENA (optional):** `SVBADGE` host parse + toast, rebuild `survival.wasm`, and let the WOTAN
   deploy pack it (the workflow builds from PARENA main; a PARENA-only merge needs a WOTAN push or
   `workflow_dispatch` to actually re-deploy — see `WOTAN_AUTO_DEPLOY_REPORT.md`).

Do not deploy GFD before IDUNA or every kill will log a 404; make the client call best-effort and
rate-limited so a missing IDUNA never blocks combat.

---

## 10. Edge cases and security

- **Idempotency / replay:** primary key + `ON CONFLICT` + a single transaction for the threshold
  flip. The same `progress` call delivered twice double-counts (that is correct for two kills) but
  cannot create two award rows. If the network retries a call whose response was lost, the count
  will be one too high; the alternative (a client-supplied event id with a dedupe table) is more
  machinery than this feature needs. Note it as a known limitation.
- **Spoofing:** only an agent with `badges.write` can call the POSTs. Do not expose them to a game
  player JWT. The GFD agent secret lives in `~/.config/gfd-mud/env`; the same trust boundary as
  `CreditGold`.
- **Awarding someone else's badge:** the endpoint accepts any `character_id` by design (the agent
  acts for the game); the permission is the guard, exactly like the existing gold sync.
- **Guest → account:** kills before the claim are not retroactive. Say so or add a later
  "backfill on first link" job; not v1.
- **Multiple characters:** aggregate by account. If the founder wants per-character badges, change
  `owner_id` to `character_id` and add a character filter to `/me`; the rest of the design holds.
- **Privacy:** badges are achievements. Public `/u/{handle}` returns earned only in v1. If a hide
  option is wanted, add `player_badges.hidden` later rather than guessing now.
- **Catalog edits:** changing a threshold after players have progress is a data migration, not a
  code change. Keep the threshold in the row and version big rebalances.
- **Rate:** one event per NM kill is trivial. Still cap `delta` and rate-limit per agent to catch a
  runaway loop.
- **NM reachability:** fix the starter-zone NM bug first, or the example badge is unobtainable.

---

## 11. Verified vs inferred

**Verified by reading the checked-out source:**

- IDUNA runs the `migrations/truestore` files in SQLite mode and has the `users`, `players` and
  `characters` tables with the stated keys (`main.go:49-85`, `internal/store/sqlite.go:61-101`,
  the three migrations cited above).
- `claimGamePlayer` uses the SSO subject as `player_id`, and GFD's web listener creates the
  character under the account's `player_id` (`game_online.go:530-546`,
  `ws_listener.go:563-590`), so web characters join to `users.id`.
- the agent JWT + `agent_permissions` + `RequirePermission` flow
  (`internal/http/middleware/auth.go:101-110`, `:187-205`), and the `DRAGONSNSHIT-MUD` agent and
  its config-as-code permissions (`config/agents.json:160-166`,
  `migrations/truestore/202607310001_dragonsnshit_mud_agent.sql`).
- `idunaclient` exists with agent JWT caching and the `do` helper a new badge method would use
  (`server/idunaclient/idunaclient.go:1-136`).
- `resolveKill` is the NM kill site and already knows `isNM` (`apps2/mud/main.go:1390-1417`);
  `charIDBySlot` maps sessions to characters (`:732`); `p.send` has no write mutex
  (`:1017-1020`).
- WOTAN's nav builds `TABS.acct` and the account menu in the cited lines; `/account/` is the page
  template; the session helpers are in `iduna-sso.js:24-33`.
- there is no existing achievement/badge storage: WOTAN's `club-badges.js` is club roles only.

**Inferred, not executed:**

- the exact SQLite upsert/returning syntax supported by the deployed driver (the sketch uses
  `ON CONFLICT`, which the modern SQLite driver supports; the transaction alternative is always
  safe).
- the precise owner-resolution result for a legacy SSH character with a Google-linked `players`
  row; the fallback query is a sketch and needs a test against real data.
- the visual layout of the `/badges/` page and the toast; no browser was available here.
- the GFD worker/flush design's exact integration with the 1 Hz loop; the concurrency constraint is
  verified, the chosen queue shape is a recommendation.

**Not verified:** live end-to-end. No browser/Chrome, no IDUNA token, and no running GFD/IDUNA
instance in this environment. This is a source-level implementation plan.
