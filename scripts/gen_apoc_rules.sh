#!/usr/bin/env bash
# gen_apoc_rules.sh -- regenerate the APOCALYPSE_CITY rules from PARENA.
#
# Every number that decides APOCALYPSE_CITY's heroes: their three abilities, levels, the rival that plays when nobody
# does (apoc.c). The war underneath is bigo_war_rules.prn.
#   PARENA/stdlib/shankpit/apoc_rules.prn -> packages/simulation/apoc_rules.c
# Usage: scripts/gen_apoc_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/apoc_rules.prn" \
    -o "$root/packages/simulation/apoc_rules.c"
echo "regenerated packages/simulation/apoc_rules.c"
