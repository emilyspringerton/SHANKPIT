#!/usr/bin/env bash
# gen_bigo_town_rules.sh -- regenerate COZYTOWN's town from PARENA: its numbers, and what its people are called, have been through and say.
#
# (docs2/specs/COZYTOWN_TOWN.md)
#   PARENA/stdlib/shankpit/bigo_town_{rules,words}.prn -> packages/simulation/bigo_town_{rules,words}.c
# Usage: scripts/gen_bigo_town_rules.sh [into]   (needs a sibling ../PARENA checkout, or PARENA_DIR)
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
parena_dir="${PARENA_DIR:-$root/../PARENA}"; into="${1:-$root/packages/simulation}"
if [ -x "$parena_dir/.parena-bootstrap" ]; then
    parena_bin="$parena_dir/.parena-bootstrap"
elif [ -x "$parena_dir/parena" ]; then
    parena_bin="$parena_dir/parena"
else
    (cd "$parena_dir" && make .parena-bootstrap >/dev/null)
    parena_bin="$parena_dir/.parena-bootstrap"
fi
for n in rules words; do
    "$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_town_$n.prn" -o "$into/bigo_town_$n.c"
    echo "regenerated bigo_town_$n.c"
done
