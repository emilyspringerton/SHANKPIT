#!/usr/bin/env bash
# gen_bigo_rival_rules.sh -- regenerate the BIG_O enemy-scientist rules from PARENA.
#
# How many enemy scientists come, what they can do, and what they decide (bigo_rivals.c).
#   PARENA/stdlib/shankpit/bigo_rival_rules.prn -> packages/simulation/bigo_rival_rules.c
# Usage: scripts/gen_bigo_rival_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_rival_rules.prn" \
    -o "$root/packages/simulation/bigo_rival_rules.c"
echo "regenerated packages/simulation/bigo_rival_rules.c"
