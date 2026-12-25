#!/usr/bin/env bash
# gen_folk_rules.sh -- regenerate what people in BIG_O do from PARENA.
#
# When they run and from what, what the dead want with them, and their day at the office (packages/simulation/witness_ai.c, bigo_office.c).
#   PARENA/stdlib/shankpit/folk_rules.prn -> packages/simulation/folk_rules.c
# Usage: scripts/gen_folk_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/folk_rules.prn" \
    -o "$root/packages/simulation/folk_rules.c"
echo "regenerated packages/simulation/folk_rules.c"
