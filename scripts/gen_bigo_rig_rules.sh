#!/usr/bin/env bash
# gen_bigo_rig_rules.sh -- regenerate the rules of BIG RIG, the boss of BIG_O's parking lots, from PARENA.
#
# His size of fight, his lot, his feet, gun and leap, and what he pays (packages/simulation/bigo_rig.c).
#   PARENA/stdlib/shankpit/bigo_rig_rules.prn -> packages/simulation/bigo_rig_rules.c
# Usage: scripts/gen_bigo_rig_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_rig_rules.prn" \
    -o "$root/packages/simulation/bigo_rig_rules.c"
echo "regenerated packages/simulation/bigo_rig_rules.c"
