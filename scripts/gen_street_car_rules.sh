#!/usr/bin/env bash
# gen_street_car_rules.sh -- regenerate the cars in BIG_O's streets from PARENA.
#
# Which there are, how each drives, its paint and its shape (packages/simulation/bigo_cars.c, apps/lobby/src/street_car_draw.c).
#   PARENA/stdlib/shankpit/street_car_rules.prn -> packages/simulation/street_car_rules.c
# Usage: scripts/gen_street_car_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/street_car_rules.prn" \
    -o "$root/packages/simulation/street_car_rules.c"
echo "regenerated packages/simulation/street_car_rules.c"
