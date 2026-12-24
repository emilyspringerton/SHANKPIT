#!/usr/bin/env bash
# gen_taxi_rules.sh -- regenerate the rules of BIG_O's taxi missions from PARENA.
#
# Who flags you down, how far, how long you have and what it pays (packages/simulation/bigo_taxi.c).
#   PARENA/stdlib/shankpit/taxi_rules.prn -> packages/simulation/taxi_rules.c
# Usage: scripts/gen_taxi_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/taxi_rules.prn" \
    -o "$root/packages/simulation/taxi_rules.c"
echo "regenerated packages/simulation/taxi_rules.c"
