#!/usr/bin/env bash
# gen_run_tape_rules.sh -- regenerate the run tape's rules from PARENA.
#
# How a BIG_O run is written down and played back: the tape's clock, how often and how exactly things are sampled, how a number
# becomes bytes, what is between two samples, which tapes are kept (run_tape.c, bigo_tape.c).
#   PARENA/stdlib/shankpit/run_tape_rules.prn -> packages/simulation/run_tape_rules.c
# Usage: scripts/gen_run_tape_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/run_tape_rules.prn" \
    -o "$root/packages/simulation/run_tape_rules.c"
echo "regenerated packages/simulation/run_tape_rules.c"
