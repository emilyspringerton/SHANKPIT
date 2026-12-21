#!/usr/bin/env bash
# gen_bigo_city_rules.sh -- regenerate the BIG_O city rules from PARENA.
#
# The BIG_O city's numbers: block, street and terrace sizes, the noise behind the terraces (the route guarantee),
# the districts, lots, heights, landmarks and crates, and the prefab scale (bigo_city.c).
#   PARENA/stdlib/shankpit/bigo_city_rules.prn -> packages/simulation/bigo_city_rules.c
# Usage: scripts/gen_bigo_city_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_city_rules.prn" \
    -o "$root/packages/simulation/bigo_city_rules.c"
echo "regenerated packages/simulation/bigo_city_rules.c"
