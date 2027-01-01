#!/usr/bin/env bash
# gen_bigo_skate_rules.sh -- regenerate packages/simulation/bigo_skate_rules.c from PARENA.
#
# SNUGPIT's skateboard: how it rolls, pops, flips and grinds, and the slab. PARENA/stdlib/shankpit/bigo_skate_rules.prn; packages/simulation/bigo_skate.c is plumbing.
#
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_skate_rules.prn" \
    -o "${1:-$root/packages/simulation/bigo_skate_rules.c}"
echo "regenerated ${1:-packages/simulation/bigo_skate_rules.c}"
