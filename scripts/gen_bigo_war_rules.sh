#!/usr/bin/env bash
# gen_bigo_war_rules.sh -- regenerate the BIG_O WAR rules from PARENA.
#
# Every number that decides BIG_O WAR (your horde against mine): waves, what a kill sends, the neutral dead, the
# cores (bigo_war.c).
#   PARENA/stdlib/shankpit/bigo_war_rules.prn -> packages/simulation/bigo_war_rules.c
# Usage: scripts/gen_bigo_war_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_war_rules.prn" \
    -o "$root/packages/simulation/bigo_war_rules.c"
echo "regenerated packages/simulation/bigo_war_rules.c"
