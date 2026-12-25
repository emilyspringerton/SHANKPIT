#!/usr/bin/env bash
# gen_run_player_rules.sh -- regenerate the rules of watching a run from PARENA.
#
# What the controls over a recorded run and the list of runs do: speeds, skips, taps, the bar, where a half-seen run goes on, the order
# and the scrolling of the list, how often the state is put by so that a tape can go back (run_player.h, run_shelf.h, bigo_reel.c).
#   PARENA/stdlib/shankpit/run_player_rules.prn -> packages/simulation/run_player_rules.c
# Usage: scripts/gen_run_player_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
parena_dir="${PARENA_DIR:-$root/../PARENA}"
if [ -x "$parena_dir/.parena-bootstrap" ]; then
    parena_bin="$parena_dir/.parena-bootstrap"
elif [ -x "$parena_dir/parena" ]; then
    parena_bin="$parena_dir/parena"
else
    (cd "$parena_dir" && make .parena-bootstrap >/dev/null)
    parena_bin="$parena_dir/.parena-bootstrap"
fi
"$parena_bin" build "$parena_dir/stdlib/shankpit/run_player_rules.prn" \
    -o "$root/packages/simulation/run_player_rules.c"
echo "regenerated packages/simulation/run_player_rules.c"
