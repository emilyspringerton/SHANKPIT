#!/usr/bin/env bash
# scripts/level_smoke_test.sh -- `make level-smoke`: T0 end to end, in the real lobby binary, under Xvfb, driven by
# real X key events (XTEST, so SDL sees exactly what a keyboard sends). Founder real-time 2026-11-08: "Boot the
# SHANKPIT world plus BRAWLPIT as WASM ... Shift+M toggles to the world view and pauses BRAWLPIT."; 2026-12-22:
# "SHANKPIT starts with brawlpit on top can we start with brawlpit minimized". It runs --zombies (the bare binary
# opens on the menu, where no level loads). The run, and what each step must produce:
#   boot                 [level] BRAWLPIT LOADING_MIN -> BG; LEVEL_LOADED (1, 1, 1), no LEVEL_SHOWN; the world is on
#                        screen with the yellow resume/close hint
#   Shift+M              BG -> FG; LEVEL_SHOWN; the level differs from the world
#   Shift+M              FG -> BG; LEVEL_HIDDEN
#   Shift+M              BG -> FG; LEVEL_SHOWN
#   1, Enter, Enter      BP_MATCH_STARTED (1100, mode 0 VS CPU, 2 fighters) -- keys reach the level as DOM codes
#   Shift+M              FG -> BG again (BRAWLPIT pauses its match: proven headless by make test-level-host)
#   Shift+X              BG -> NONE; LEVEL_CLOSED (1, 0, 0); the cyan "play" hint
#   Shift+M              NONE -> LOADING -> FG; LEVEL_LOADED (1, 1, 2): a fresh BRAWLPIT, generation 2
#   Ctrl+Shift+J         FG -> SOURCE; LEVEL_HIDDEN; EDITOR.GAME's overlay shows bp_level.prn (dev box: ../PARENA)
#   Escape               SOURCE -> FG; LEVEL_SHOWN (closing the overlay is an entry back into the level)
#   Ctrl+Shift+J, save   (T0 step 6) a save to the level's PARENA source compiles it in the background; Escape
#                        swaps the new build in: LEVEL_SWAPPED (1, 3, 0). A save that does not compile shows the
#                        located error and BRAWLPIT keeps running the old build (no LEVEL_SWAPPED)
# The view-source and compile steps run against a scratch copy of ../PARENA ($OUT/parena, PARENA_DIR), so the real
# checkout is never edited.
# and the lobby is still running at the end. The shell's log lines (one per transition; every lifecycle and
# BRAWLPIT REFLUX row with SHANKPIT_LEVEL_TRACE=1) are the assertions; the screenshots in $OUT are the evidence.
#
# Needs: the lobby built (make lobby), Xvfb, python3 with python-xlib (pip install --user python-xlib) and Pillow.
# Missing tools skip loudly (exit 0); a missing binary fails.
set -euo pipefail
cd "$(dirname "$0")/.."
BIN="${SHANKPIT_LOBBY_BIN:-./bin/shank_lobby}"
OUT="${1:-${TMPDIR:-/tmp}/shankpit-level-smoke}"
DISPLAY_NUM="${SHANKPIT_LEVEL_SMOKE_DISPLAY:-:95}"
DRIVE="python3 -P scripts/level_smoke_drive.py"
mkdir -p "$OUT"
# the no-sudo dev prefix from MONOREPO BOOTSTRAP.md (libGLU etc.), when this box uses one
if [ -f "$HOME/.local/opt/sysdev/env.sh" ]; then . "$HOME/.local/opt/sysdev/env.sh"; fi

[ -x "$BIN" ] || { echo "level-smoke: no lobby binary at $BIN -- run make lobby first" >&2; exit 1; }
command -v Xvfb >/dev/null || { echo "SKIP level-smoke: Xvfb not installed"; exit 0; }
python3 -P -c "import Xlib.ext.xtest, PIL" 2>/dev/null || { echo "SKIP level-smoke: needs python-xlib and Pillow (pip install --user python-xlib pillow)"; exit 0; }

Xvfb "$DISPLAY_NUM" -screen 0 1280x720x24 >/dev/null 2>&1 &
XVFB_PID=$!
LOBBY_PID=""
cleanup() { [ -n "$LOBBY_PID" ] && kill "$LOBBY_PID" 2>/dev/null; kill "$XVFB_PID" 2>/dev/null; true; }
trap cleanup EXIT
sleep 1
export DISPLAY="$DISPLAY_NUM"

LOG="$OUT/lobby.log"
REAL_PARENA="${PARENA_DIR:-../PARENA}"
SCRATCH=""
if [ -f "$REAL_PARENA/stdlib/brawlpit/level.manifest" ]; then
  SCRATCH="$(cd "$OUT" && pwd)/parena"
  rm -rf "$SCRATCH" && mkdir -p "$SCRATCH"
  (cd "$REAL_PARENA" && tar --exclude=.git -cf - .) | (cd "$SCRATCH" && tar xpf -)
fi
PARENA_DIR="${SCRATCH:-$REAL_PARENA}" SHANKPIT_LEVEL_TRACE=1 "$BIN" --zombies > "$LOG" 2>&1 &
LOBBY_PID=$!

fail=0
pass() { echo "PASS: $1"; }
bad() { echo "FAIL: $1"; fail=1; }

# wait until PATTERN has appeared at least COUNT times in the log (fixed-string match)
wait_log() {  # $1 pattern, $2 count, $3 timeout seconds
  local i n
  for i in $(seq 1 $(( $3 * 4 ))); do
    n=$(grep -cF -- "$1" "$LOG" 2>/dev/null || true)
    [ "${n:-0}" -ge "$2" ] && return 0
    kill -0 "$LOBBY_PID" 2>/dev/null || return 1
    sleep 0.25
  done
  return 1
}
expect() {  # $1 pattern, $2 count, $3 timeout, $4 description
  if wait_log "$1" "$2" "$3"; then pass "$4"; else bad "$4 (no '$1' x$2 in $LOG)"; fi
}

expect "[level] BRAWLPIT LOADING_MIN -> BG" 1 90 "boot: BRAWLPIT loads minimized, behind the world"
if [ $fail -ne 0 ]; then $DRIVE shot "$OUT/0_no_boot.png"; echo "level-smoke: FAILED at boot, nothing further can pass (screen: $OUT/0_no_boot.png, log: $LOG)"; exit 1; fi
expect "[level] reflux 1000 (1, 1, 1)" 1 5 "LEVEL_LOADED (level 1, api 1, generation 1)"
sleep 2
if grep -qF "[level] reflux 1001" "$LOG"; then bad "BRAWLPIT came to the front by itself"; else pass "nothing brought BRAWLPIT to the front"; fi
$DRIVE move 640 700
# the world's first frame takes a few seconds under software GL, with or without a level: wait for a picture
for i in $(seq 1 15); do
  $DRIVE shot "$OUT/1_world.png"
  $DRIVE nonblack "$OUT/1_world.png" >/dev/null 2>&1 && break
  sleep 1
done

$DRIVE key shift+m
expect "[level] BRAWLPIT BG -> FG" 1 10 "Shift+M: BRAWLPIT opens"
expect "[level] reflux 1001 (1, 0, 0)" 1 5 "LEVEL_SHOWN (1)"
sleep 1.5
$DRIVE shot "$OUT/2_level.png"

$DRIVE key shift+m
expect "[level] BRAWLPIT FG -> BG" 1 10 "Shift+M again: the world comes to the front"
expect "[level] reflux 1002 (1, 0, 0)" 1 5 "LEVEL_HIDDEN (1)"
sleep 1

$DRIVE key shift+m
expect "[level] BRAWLPIT BG -> FG" 2 10 "Shift+M once more: BRAWLPIT comes back"
expect "[level] reflux 1001 (1, 0, 0)" 2 5 "LEVEL_SHOWN (1)"
sleep 1

$DRIVE key 1
sleep 1
$DRIVE key Return
sleep 1
$DRIVE key Return
expect "[level] reflux 1100 (0, " 1 15 "1, Enter, Enter: a VS CPU match starts (BP_MATCH_STARTED)"
sleep 1.5
$DRIVE shot "$OUT/3_match.png"

$DRIVE key shift+m
expect "[level] BRAWLPIT FG -> BG" 2 10 "Shift+M mid-match: the world comes to the front"
$DRIVE key shift+x
expect "[level] BRAWLPIT BG -> NONE" 1 10 "Shift+X in the world view closes BRAWLPIT"
expect "[level] reflux 1003 (1, 0, 0)" 1 5 "LEVEL_CLOSED (1, reason 0 = the player)"
sleep 1.5
$DRIVE shot "$OUT/4_closed.png"

$DRIVE key shift+m
expect "[level] BRAWLPIT LOADING -> FG" 1 60 "Shift+M with nothing loaded: a fresh BRAWLPIT"
expect "[level] reflux 1000 (1, 1, 2)" 1 5 "LEVEL_LOADED generation 2"
sleep 2
$DRIVE shot "$OUT/5_reloaded.png"

# view-source (T0 step 5): needs the level's PARENA source on this machine (decision B)
if [ -n "$SCRATCH" ]; then
  $DRIVE key ctrl+shift+j
  expect "[level] BRAWLPIT FG -> SOURCE" 1 10 "Ctrl+Shift+J: the level's source opens over the world"
  expect "[level] reflux 1002 (1, 0, 0)" 3 5 "LEVEL_HIDDEN as the overlay takes the screen"
  sleep 2
  $DRIVE shot "$OUT/6_source.png"
  $DRIVE key Escape
  expect "[level] BRAWLPIT SOURCE -> FG" 1 10 "Escape closes the overlay: back into the level"
  expect "[level] reflux 1001 (1, 0, 0)" 4 5 "LEVEL_SHOWN on the way back in"
  sleep 1.5
  $DRIVE shot "$OUT/7_back_from_source.png"
  SOURCE_SHOTS=("$OUT/6_source.png" "$OUT/7_back_from_source.png")

  # save -> compile -> swap (T0 step 6), when this machine can build levels (LLVM 18, MONOREPO BOOTSTRAP.md)
  if [ -x "${LLVM_TOOLCHAIN_ROOT:-$HOME/.local/opt/llvm-toolchain}/usr/lib/llvm-18/bin/wasm-ld" ]; then
    SRC="$SCRATCH/stdlib/brawlpit/bp_level.prn"
    $DRIVE key ctrl+shift+j
    expect "[level] BRAWLPIT FG -> SOURCE" 2 10 "Ctrl+Shift+J again, to edit"
    sleep 1
    printf '\n;; level-smoke: a save that compiles\n' >> "$SRC"
    expect "compiling BRAWLPIT from its PARENA source" 1 15 "a save to the level's source starts a background build"
    expect "built: the new BRAWLPIT swaps in" 1 240 "the build succeeds (the game kept running meanwhile)"
    $DRIVE key Escape
    expect "[level] BRAWLPIT SOURCE -> FG" 2 10 "Escape: back into the level"
    expect "[level] reflux 1005 (1, 3, 0)" 1 10 "the new build swapped in on that entry: LEVEL_SWAPPED (1, generation 3)"
    expect "BRAWLPIT rebuilt from source (generation 3)" 1 5 "and the player is told so"
    $DRIVE key shift+m
    expect "[level] BRAWLPIT FG -> BG" 3 10 "Shift+M to the world"
    printf '\n)\n' >> "$SRC"
    expect "compile failed (the running BRAWLPIT is kept): compile error at stdlib/brawlpit/bp_level.prn:" 1 240 \
      "a save that does not compile: the error is located at bp_level.prn:LINE, the old build is kept"
    $DRIVE key shift+m
    expect "[level] BRAWLPIT BG -> FG" 3 10 "Shift+M back: the level is still there"
    sleep 1
    if [ "$(grep -cF "[level] reflux 1005" "$LOG")" -eq 1 ]; then pass "no swap after the failed build"; else bad "a failed build swapped something in"; fi
    $DRIVE shot "$OUT/8_after_swap.png"
    SOURCE_SHOTS+=("$OUT/8_after_swap.png")
  else
    echo "SKIP: save -> compile -> swap (no LLVM 18 toolchain on this machine)"
  fi
else
  echo "SKIP: view-source steps (no ../PARENA checkout; set PARENA_DIR)"
  SOURCE_SHOTS=()
fi

if kill -0 "$LOBBY_PID" 2>/dev/null; then pass "the lobby is still running"; else bad "the lobby exited (see $LOG)"; fi

shots=("$OUT"/1_world.png "$OUT"/2_level.png "$OUT"/3_match.png "$OUT"/4_closed.png "$OUT"/5_reloaded.png "${SOURCE_SHOTS[@]}")
if $DRIVE nonblack "${shots[@]}"; then pass "no screenshot is black"; else bad "a screenshot is black"; fi
if $DRIVE differ "$OUT/1_world.png" "$OUT/2_level.png" >/dev/null; then pass "the world view is not the level view"; else bad "Shift+M changed nothing on screen"; fi
if $DRIVE banner "$OUT/1_world.png" 1.0,0.85,0.2 >/dev/null; then pass "the resume/close hint is drawn over the world"; else bad "no resume/close hint in $OUT/1_world.png"; fi
if $DRIVE banner "$OUT/4_closed.png" 0.6,0.9,1.0 >/dev/null; then pass "the play hint is drawn once BRAWLPIT is closed"; else bad "no play hint in $OUT/4_closed.png"; fi
if $DRIVE banner "$OUT/2_level.png" 1.0,0.85,0.2 >/dev/null; then bad "a hint is drawn over BRAWLPIT in the foreground"; else pass "nothing is drawn over BRAWLPIT in the foreground"; fi
if [ ${#SOURCE_SHOTS[@]} -gt 0 ]; then
  if $DRIVE differ "$OUT/5_reloaded.png" "$OUT/6_source.png" >/dev/null; then pass "the source overlay is on screen"; else bad "Ctrl+Shift+J changed nothing on screen"; fi
  if $DRIVE editor "$OUT/6_source.png" >/dev/null; then pass "the overlay is the editor's panel (its background fills the panel)"; else bad "no editor panel in $OUT/6_source.png"; fi
fi

echo "screenshots and log: $OUT"
[ $fail -eq 0 ] && echo "level-smoke: ALL PASS" || { echo "level-smoke: FAILED"; exit 1; }
