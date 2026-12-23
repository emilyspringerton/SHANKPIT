#!/usr/bin/env bash
# gen_bigo_duck_rules.sh -- regenerate the rules of THE DUCK, BIG_O's raid boss, from PARENA.
#
# When he comes, his eggs, the quack, the yank, the smoke, what hatches, and what he pays (packages/simulation/bigo_duck.c).
#   PARENA/stdlib/shankpit/bigo_duck_rules.prn -> packages/simulation/bigo_duck_rules.c
# Usage: scripts/gen_bigo_duck_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_duck_rules.prn" \
    -o "$root/packages/simulation/bigo_duck_rules.c"
echo "regenerated packages/simulation/bigo_duck_rules.c"
