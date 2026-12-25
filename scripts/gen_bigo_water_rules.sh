#!/usr/bin/env bash
# gen_bigo_water_rules.sh -- regenerate the sea and the canals of BIG_O's cities from PARENA.
#
# Where the water is, what it does to you and to a car, its piers and boats, what it looks like (docs2/specs/BIGO_WATER_AND_COAST.md).
#   PARENA/stdlib/shankpit/bigo_water_rules.prn -> packages/simulation/bigo_water_rules.c
# Usage: scripts/gen_bigo_water_rules.sh [out.c]   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_water_rules.prn" \
    -o "${1:-$root/packages/simulation/bigo_water_rules.c}"
echo "regenerated ${1:-packages/simulation/bigo_water_rules.c}"
