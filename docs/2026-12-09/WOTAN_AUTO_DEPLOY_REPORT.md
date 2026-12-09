# WOTAN auto-deploy: the pipeline runs, the site just doesn't change

**Date:** 2026-12-09
**Scope:** `WOTAN/.github/workflows/deploy.yml` → wotan.okemily.com, plus the PARENA → WOTAN hop.
**Status:** diagnosis only — nothing fixed. Every claim below is backed by a command you can re-run (see §8).

---

## 1. TL;DR

The deploy is **not broken at the transport layer**. It runs on every push to `main`, it reaches the box, the
receiver swaps the tree in, and the live site's `REVISION` file matches the latest commit. What is broken is
**what the build puts in the tarball** — and a second, separate break on the trigger side:

| # | Finding | Severity | Evidence |
|---|---|---|---|
| A | The fresh SURVIVAL wasm is written to `/GFD/hamr/shankpit-survival.wasm`, but the page fetches `survival.wasm` (relative). The real file is shipped from the **committed** copy in git, so Hamr World always runs a stale build. | **This is the bug** | §4 |
| B | PARENA never tells WOTAN it has a new build. `repository_dispatch: parena-build-passed` has fired **0 times, ever**; PARENA's dispatch step is green because it takes an early-exit `exit 0` when the secret is missing. | **Why "auto" is missing** | §5 |
| C | Only **1 of 7** PARENA-built artifacts is rebuilt in CI. `nk-host.js`, `netkit.wasm`, `netkit-lite.wasm`, `nkterm.wasm`, `oui.bin` are committed copies refreshed by hand, and the repo's own README says so. | Architectural | §6 |
| D | The receiver's health probe only checks `GET / == 200`. Nothing verifies the *content* of anything, so a deploy that ships stale or wrong-named bytes is indistinguishable from a good one. | Why this hid for days | §7 |

Net effect: **`wotan.okemily.com` is currently serving SURVIVAL built from PARENA at ~2026-12-03**, while PARENA
`main` has moved on (escape/menu handling, `sv_mod.prn`, and the SVACTORS work all landed after). The fresh build
is sitting *on the live server, unused*, as a 603 KB file nobody requests.

---

## 2. The pipeline, piece by piece (the mental model)

Five moving parts. When something doesn't deploy, walk them in this order — each one has a cheap check.

```
  push to WOTAN main
        │
        ▼
  [1] GitHub Actions: WOTAN/.github/workflows/deploy.yml
        │   - checks WOTAN out
        │   - checks DEADWEIGHT + PARENA out as SIBLINGS (path: *_src)
        │   - builds DEADWEIGHT web + SURVIVAL wasm on the runner
        │   - packs a site tree, writes REVISION = git HEAD
        │   - tar | ssh  (the tarball IS stdin)
        ▼
  [2] ssh root@64.177.15.59   ← secret DEPLOY_SSH_KEY
        │   the key is a FORCED COMMAND: it cannot run anything except
        │   /usr/local/sbin/emily-static-receive wotan
        ▼
  [3] ops/deploy/static-receive.sh (installed on the box as emily-static-receive)
        │   - unpacks to a staging dir, validates it
        │   - keeps the old tree in /var/www/.prev-wotan
        │   - swaps /var/www/wotan
        │   - probes https://127.0.0.1/ with Host: wotan.okemily.com
        │   - on probe failure: restore the previous tree, exit 1
        ▼
  [4] nginx on the box serves /var/www/wotan  →  [5] Cloudflare in front
```

Three facts that matter more than they look:

1. **The site has no build step.** `wotan-deploy.sh` (the old manual path) is literally `rsync` — "edit → commit →
   deploy". Everything the browser executes is either a committed file or something step [1] overwrote. That is why
   artifact *filenames* are load-bearing: there is no bundler to resolve them.
2. **`git ls-files` is the pack list** (`deploy.yml:79`). A file that exists on your disk but is not committed
   *never ships*; a file that is committed ships **as-is** unless a step in [1] overwrites it. Half of this bug is
   exactly that.
3. **`REVISION` (`deploy.yml:88`) is the ground truth** for "is the deploy current?". `curl -s
   https://wotan.okemily.com/REVISION` returning `git rev-parse HEAD` means the whole [1]→[4] chain worked. It did.

---

## 3. What actually happened, chronologically

Running `GET /repos/emilyspringerton/WOTAN/actions/workflows/deploy.yml/runs` gives 110 runs. The relevant window:

| Run | SHA | Result | What it was |
|---|---|---|---|
| 101 | `a73b6dc` | ✅ | deploy green, before the PARENA-in-CI work |
| 102–108 | `05cd568`…`90e4eac` | ❌ ×7 | the LLVM toolchain iteration ("add llvm", "fixes llvm linking", "switches llvm-18 to lld-18") |
| 109 | `220db1c` | ✅ | toolchain finally right |
| 110 | `8b7c8b8` | ✅ | the "get hamr world to auto deploy" commit |

So the founder-visible history is "it kept failing" → "it went green" → **and still nothing changed on the site**.
Runs 109/110 are genuinely green: every step succeeded, including `Ship to the box`. That is the trap — **green
means the bytes arrived, not that they are the right bytes** (§7).

Commit `8b7c8b8` is where the current wrong-landing was introduced. The diff:

```diff
-          cp "$RUNNER_TEMP/shankpit/shankpit-survival.wasm" "$site/shankpit/shankpit-survival.wasm"
+          cp -r "$RUNNER_TEMP/shankpit"/. "$site/GFD/hamr"
```

The intent is right (put SURVIVAL where Hamr World lives). The filename is not.

---

## 4. Root cause A — the wasm lands under the wrong name

**What the page asks for.** `nk-host.js` (and its source `PARENA/stdlib/netkit/host/nk_host_survival.prn:115`)
fetches a *relative* URL from `/GFD/hamr/`:

```js
// WOTAN/GFD/hamr/nk-host.js:3454
fetch("survival.wasm").then(survOnResponse).then(survOnBytes).then(...)
// and the error string at :3435 — "survival.wasm: HTTP " + r.status
```

**What CI produces.** `deploy.yml:71` builds to `$RUNNER_TEMP/shankpit/shankpit-survival.wasm`, and `deploy.yml:86`
copies that directory into `$site/GFD/hamr`, so the file lands as:

```
/GFD/hamr/shankpit-survival.wasm      ← fresh build, never requested by any page
/GFD/hamr/survival.wasm               ← what the page loads: the COMMITTED stale copy
```

**Proof from production** (headers, not guesses):

```
$ curl -sI https://wotan.okemily.com/GFD/hamr/survival.wasm
content-length: 595268      last-modified: 2026-12-09 00:10:17 GMT

$ curl -sI https://wotan.okemily.com/GFD/hamr/shankpit-survival.wasm
content-length: 602970      last-modified: 2026-12-09 00:10:53 GMT
```

`595268` is **exactly** the size of the committed `WOTAN/GFD/hamr/survival.wasm` (last committed 2026-12-03,
`ddcc79f`) — and it is the same size as `SHANKPIT/apps/netkit/survival.wasm`, which is where the README says it came
from. `602970` is the build the runner made at 00:10:53 today and put where nothing looks.

Line 85 (`rm -rf "$site/shankpit" && mkdir -p "$site/shankpit"`) is now dead code: it removes a directory nothing
writes to any more, and the copy on line 86 goes to a different place. It is the fingerprint of the edit that was
made in a hurry.

**Why nobody noticed:** the page still *works*. It loads the 12-03 wasm, the host's exports match it, and the game
runs — just without the four PARENA survival commits that landed after that copy was snapshotted (`10b65db`
SVACTORS view, `20f9caf` + `4740e3b` Escape/menu handling, `a4388f1` `sv_mod.prn`).

---

## 5. Root cause B — PARENA has never triggered a WOTAN deploy

`deploy.yml:13-14` declares the intended chain:

```yaml
  repository_dispatch:
    types: [parena-build-passed]
```

The producer side exists too, at the bottom of `PARENA/.github/workflows/ci.yml:983` (`Dispatch WOTAN Deploy`,
`needs: build_and_test`), POSTing `/repos/emilyspringerton/WOTAN/dispatches`. Two checks:

```
$ curl -s "https://api.github.com/repos/emilyspringerton/WOTAN/actions/runs?event=repository_dispatch"
total 0                      ← not "0 recent". Zero, for the life of the repo.
```

```
PARENA run 1032 (2026-12-06, a4388f1):
  Dispatch WOTAN Deploy  success
    2 Trigger WOTAN repository_dispatch  success
```

A `success` there does **not** mean a dispatch happened. `ci.yml:993-997` is:

```bash
if [ -z "${WOTAN_DISPATCH_TOKEN:-}" ]; then
  echo "::warning::WOTAN_DISPATCH_TOKEN not set; skipping WOTAN repository_dispatch"
  exit 0
fi
```

The job succeeds precisely when it does nothing. Since WOTAN has recorded zero dispatch events and the job never
failed, the only consistent reading is: **`WOTAN_DISPATCH_TOKEN` is not set on the PARENA repo**, and every PARENA
push since 12-06 has silently skipped the WOTAN hop. (Also note this job's own `if:` skips non-`push` events, so PR
runs are unaffected — correct.)

Consequence: WOTAN's site only changes when *WOTAN* is pushed. A PARENA fix ships to the page **only** if someone
later pushes WOTAN and the deploy happens to rebuild — which, per §4, doesn't even land at the right name.

---

## 6. Root cause C — two sources of truth for the same seven files

`WOTAN/README.md` documents the refresh procedure for Hamr World in plain words:

> "Refresh: copy `nk-host.js`, `netkit.css`, `netkit.wasm`, `netkit-lite.wasm`, `nkterm.wasm`, `survival.wasm`,
> `oui.bin` from SHANKPIT `apps/netkit`."

That is the honest pre-CI state: **seven artifacts, hand-copied, from `SHANKPIT/apps/netkit`** (which is itself
PARENA build output). CI now rebuilds exactly **one** of them, and from a different place:

| Artifact | Rebuilt by CI? | Built from | Last real change |
|---|---|---|---|
| `survival.wasm` | "yes" — but lands as `shankpit-survival.wasm` | PARENA `scripts/build_shankpit_survival_wasm.sh` | 2026-12-03 (`ddcc79f`) |
| `nk-host.js` | **no** | `PARENA/stdlib/netkit/host/nk_host_survival.prn` → TS → JS | 2026-12-03 (`ddcc79f`) |
| `netkit.wasm`, `netkit-lite.wasm` | **no** | `PARENA/scripts/build_netkit_web.sh` | 2026-12-02 (`093a1a8`) |
| `nkterm.wasm` | **no** | same | 2026-12-02 (`093a1a8`) |
| `oui.bin` | **no** | same | 2026-12-02 (`093a1a8`) |

Two hazards fall out of this, and they are worth internalising:

- **Skew.** `survival.wasm` and `nk-host.js` are generated from the *same* PARENA source tree and call each other's
  exports. CI ships a fresh wasm and a stale host. It "works" today only because the fresh wasm is landing in the
  wrong file. The day someone fixes the filename, the page will pair a **12-06 wasm with a 12-03 host**, which is
  precisely the failure mode that produces "unreachable", "no export named `survX`", or a blank canvas. This is a
  bug waiting behind the bug.
- **Confusion.** `PARENA`'s own `netkit.yml` builds all the netkit artifacts and uploads them as CI artifacts — but
  with `permissions: contents: read` it cannot commit them to WOTAN, and it does not. So the tests prove the
  artifacts are good, and then nothing carries them anywhere. That is why the "manual copy" step keeps existing.

---

## 7. Why this was invisible (and how to make it visible)

`ops/deploy/static-receive.sh` does real work — staging dir, manifest of what the old release owned, `.prev-wotan`
for rollback, five probe retries — and then its entire definition of success is:

```bash
PROBE=(curl -fsS -o /dev/null -k -H 'Host: wotan.okemily.com' https://127.0.0.1/)
```

**`GET /` returns 200.** That is the whole contract. It cannot tell you:

- that `survival.wasm` is not the file CI just built,
- that the file is 8 days old,
- that `nk-host.js` and the wasm disagree,
- that the page's own `fetch("survival.wasm")` is satisfied by a stale copy.

This is the general lesson: **a health probe should assert the thing you changed, not that the server is up.**
Two cheap additions would have caught this on day one —

- content: `test "$(sha256sum live/GFD/hamr/survival.wasm)" = "$(sha256sum build/shankpit-survival.wasm)"`
- freshness: `test "$(curl -s https://.../REVISION)" = "$GITHUB_SHA"` (and in CI, *after* shipping: assert the
  artifact you built is reachable at the URL that the page actually requests).

The same blindness exists on the Pages pipeline (`pages.yml`), which publishes a second copy of the site including
the stale wasm. It is unrelated to wotan.okemily.com, but it is one more place where "green" is not "correct".

---

## 8. How to reproduce every claim (do this yourself, it takes 2 minutes)

```bash
# 1. Is the deploy chain alive? (expect HEAD == live REVISION)
git -C WOTAN rev-parse HEAD
curl -s https://wotan.okemily.com/REVISION

# 2. Are the runs green? (expect the run for your SHA, conclusion: success)
curl -s "https://api.github.com/repos/emilyspringerton/WOTAN/actions/workflows/deploy.yml/runs?per_page=5" \
  | python3 -c 'import sys,json;[print(r["run_number"],r["head_sha"][:7],r["conclusion"],r["created_at"]) for r in json.load(sys.stdin)["workflow_runs"]]'

# 3. Which file does the page actually request?
grep -n 'fetch("survival.wasm")' WOTAN/GFD/hamr/nk-host.js     # -> :3454

# 4. What does the box serve under each name? (sizes should differ -- that IS the bug)
curl -sI https://wotan.okemily.com/GFD/hamr/survival.wasm           | grep -i content-length
curl -sI https://wotan.okemily.com/GFD/hamr/shankpit-survival.wasm  | grep -i content-length

# 5. Has PARENA ever dispatched to WOTAN? (expect total_count 0)
curl -s "https://api.github.com/repos/emilyspringerton/WOTAN/actions/runs?event=repository_dispatch" \
  | python3 -c 'import sys,json;d=json.load(sys.stdin);print("total",d["total_count"])'

# 6. Is the dispatch secret even there? (needs auth; anonymous gets 403)
gh secret list -R emilyspringerton/PARENA | grep WOTAN_DISPATCH_TOKEN
```

With `gh` authenticated, `gh run view 110 -R emilyspringerton/WOTAN --log` prints the raw `Pack the site` and
`Ship to the box` logs. Anonymous API access returns **403** on the logs endpoint, which is why §3–§7 are argued
from job conclusions plus live byte sizes rather than pasted log text.

---

## 9. What I would do about it (not applied — decision is yours)

Ordered by "smallest change that removes the lie", each with its cost:

1. **Make the filename honest (one line).** Build to `.../GFD/hamr/survival.wasm` directly, or `cp` it to that
   name, and drop the dead `rm -rf "$site/shankpit"`. Then *also* assert it:
   `cmp "$RUNNER_TEMP/shankpit/survival.wasm" "$site/GFD/hamr/survival.wasm"`.
   Cost: trivial. This alone unblocks Hamr World — **but see hazard 1 in §6: it silently pairs a 12-06 wasm with a
   12-03 host.** Ship the host in the same change or you trade one bug for a worse one.

   > **Applied 2026-12-09.** Hazard 1 turned out not to bite here, and it was checked rather than assumed: the fresh
   > module exports 2546 names vs the committed 2504 — a strict superset, 42 added (`sva_*`, the SVACTORS view) and
   > **none removed** — and no PARENA commit after `10b65db` touched `stdlib/netkit/host/`, so the 12-03 host still
   > matches the 12-06 wasm. Re-check this before shipping any future PARENA change that edits the host or drops an
   > export. Fixes 2–5 below are still open.
2. **Build the host too.** `PARENA/stdlib/netkit/host/nk_host_survival.prn` → TS → `nk-host.js` is the missing half.
   PARENA already does this in `build_netkit_web.sh`; the decision is whether WOTAN calls that script (gets all
   seven artifacts from one place, one source of truth) or shells out to the narrow host build. **Calling
   `build_netkit_web.sh` is the better shape**: it collapses §6's two sources of truth into one.
3. **Set `WOTAN_DISPATCH_TOKEN` on PARENA** (a PAT with `contents: read` on WOTAN is enough for
   `repository_dispatch`; a fine-grained token scoped to WOTAN). Then verify the *first* dispatch actually appears:
   `runs?event=repository_dispatch` must go from 0 to 1. Without that check, you are trusting the same `exit 0`.
   Also consider making the missing token a **failure**, not a warning, once it is set — otherwise it will rot back
   into silence.
4. **Teach the probe one content check.** In `static-receive.sh` (or as a post-ship CI step): fetch the exact
   artifact URL the page uses and compare its sha256 to the built file. That is the check that turns "green" into
   "correct", and it is the same pattern `PARENA/.github/workflows/trapx-wasm.yml:93` already uses ("Fail if WOTAN
   serves different bytes than this build produces" — it warns today; the pattern is right, the strictness isn't).
5. **Pin the PARENA checkout** (optional, later). `PARENA-src` tracks `main` at deploy time, so a WOTAN push can
   ship PARENA code that passed no gate. Pinning to a known-good commit or to the dispatch payload's `sha` makes a
   deploy reproducible. The dispatch payload already carries `sha` — it is just ignored.

The honest summary for the "agent bundles up the wasm and manually adds it to wotan" pattern you suspected: that
**was** the workflow, the README still documents it as the refresh path, and CI has so far only half-replaced it.
The half that got replaced is the half that lands in the wrong place.

---

## 10. Teaching notes — the six questions that find this class of bug fast

Ask them in this order; each one is answerable in one command.

1. **Did it run at all?** `actions/workflows/<file>/runs` — is there a run for the SHA you care about?
   (Here: yes. This immediately rules out triggers, permissions, billing, `paths-ignore`.)
2. **Did every step pass, or just the last one?** Step-level conclusions (`/runs/<id>/jobs`), not the headline
   badge. (Here: every step passed — which is why the bug had to be in *content*, not in *flow*.)
3. **What is the artifact inventory?** For a static site: what does `git ls-files` include, what does each build step
   overwrite, and what is the *name the consumer requests*? Bugs in this space are almost always a name or a path,
   because there is no bundler to care.
4. **What is live, in bytes?** `curl -sI` for size/mtime, `sha256sum` for identity, and compare against both the
   committed file and the fresh build. Two sizes = two files = someone is looking at the wrong one.
5. **Who else should have triggered this?** Any `repository_dispatch` in your workflows must have a matching
   producer step that *fails loudly* when unconfigured, and a run count you have actually looked at.
6. **What does "success" assert?** If the answer is "HTTP 200", you have no assertion. Name the one artifact whose
   absence would mean the deploy failed, and check *that*.

Two stack-specific habits worth keeping:

- **`REVISION` is the cheapest possible deploy ledger.** Because `deploy.yml:88` writes `git HEAD` into the site,
  "is the deploy current?" is one unauthenticated curl. Any future static site in this monorepo should copy it.
- **Committed build output is fine here — deliberate, per `CLAUDE.md` ("no build step, edit → commit → deploy") —
  but it means the committed copy and the CI-built copy are the same filename competing for the same URL.** Decide,
  per artifact, which one is authoritative, and make CI assert it. Half-committed/half-built is the worst of both.

---

## 11. Open questions

- Is the intended source of Hamr World's seven artifacts **`SHANKPIT/apps/netkit`** (per `README.md`) or **PARENA
  directly** (per `deploy.yml`)? Right now the two paths produce the same files, so nothing is visibly wrong — but
  they will diverge, and this should be chosen deliberately rather than by accident.
- Does `WOTAN_DISPATCH_TOKEN` exist on PARENA at all, or was it never created? Needs an authenticated
  `gh secret list` (I could not — anonymous API returns 403 on both secrets and logs).
- Should the same "PARENA built these bytes" check be extended to the other games' committed wasms (`d2.wasm`,
  `brawlpit.wasm`, `redgarden.wasm`, `trapx.wasm`, `empire.wasm`, `shankpit460.wasm`)? They are all in the same
  boat: hand-refreshed, shipped from git, unverified by the deploy.
