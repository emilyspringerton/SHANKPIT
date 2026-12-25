#!/usr/bin/env bash
# gen_bigo_isle_rules.sh -- regenerate the islands in BIG_O's sea from PARENA.
#
# Where they lie, what they are, who is on them, what is buried there (docs2/specs/BIGO_ISLANDS.md).
#   PARENA/stdlib/shankpit/bigo_isle_rules.prn -> packages/simulation/bigo_isle_rules.c
# Usage: scripts/gen_bigo_isle_rules.sh [out.c]   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_isle_rules.prn" \
    -o "${1:-$root/packages/simulation/bigo_isle_rules.c}"
echo "regenerated ${1:-packages/simulation/bigo_isle_rules.c}"
