#!/usr/bin/env bash
# gen_bigo_run_rules.sh -- regenerate the BIG_O run rules from PARENA.
#
# Every number that decides how a BIG_O run plays: XP and levels, Flow, the backpack's shots in the city, the
# offer weights, the Ultimates, the score, the pack's noise and the director's pressure in a run (bigo_run.c).
#   PARENA/stdlib/shankpit/bigo_run_rules.prn -> packages/simulation/bigo_run_rules.c
# Usage: scripts/gen_bigo_run_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_run_rules.prn" \
    -o "$root/packages/simulation/bigo_run_rules.c"
echo "regenerated packages/simulation/bigo_run_rules.c"
