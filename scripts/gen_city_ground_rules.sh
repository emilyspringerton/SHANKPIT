#!/usr/bin/env bash
# gen_city_ground_rules.sh -- regenerate packages/world/city_ground_rules.c from PARENA.
#
# The city ground (heightfield + surface map between a custom level's buildings) is decision logic, so per this
# monorepo's rule it lives in PARENA: PARENA/stdlib/shankpit/city_ground_rules.prn. packages/world/city_ground.c only
# measures distances and noise and asks these rules what each cell is.
# Usage: scripts/gen_city_ground_rules.sh   (needs a sibling ../PARENA checkout with .parena-bootstrap)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/city_ground_rules.prn" \
    -o "$root/packages/world/city_ground_rules.c"
echo "regenerated packages/world/city_ground_rules.c"
