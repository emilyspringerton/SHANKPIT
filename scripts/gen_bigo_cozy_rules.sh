#!/usr/bin/env bash
# gen_bigo_cozy_rules.sh -- regenerate SNUGPIT's numbers and words from PARENA.
#
# What there is to gather, make, sell and give away, and what the neighbours say (docs2/specs/BIGO_COZY.md).
#   PARENA/stdlib/shankpit/bigo_cozy_{rules,words,mind,talk}.prn -> packages/simulation/bigo_cozy_{rules,words,mind,talk}.c
# Usage: scripts/gen_bigo_cozy_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
for n in rules words mind talk; do
    "$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_cozy_$n.prn" -o "$root/packages/simulation/bigo_cozy_$n.c"
    echo "regenerated packages/simulation/bigo_cozy_$n.c"
done
