#!/usr/bin/env bash
# gen_bigo_heli_rules.sh -- regenerate The Men's helicopter in BIG_O from PARENA.
#
# When it comes, how it flies, its gun, its missiles, what brings it down (docs2/specs/BIGO_HELICOPTER.md).
#   PARENA/stdlib/shankpit/bigo_heli_rules.prn -> packages/simulation/bigo_heli_rules.c
# Usage: scripts/gen_bigo_heli_rules.sh [out.c]   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_heli_rules.prn" \
    -o "${1:-$root/packages/simulation/bigo_heli_rules.c}"
echo "regenerated ${1:-packages/simulation/bigo_heli_rules.c}"
