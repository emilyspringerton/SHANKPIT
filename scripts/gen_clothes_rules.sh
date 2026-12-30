#!/usr/bin/env bash
# gen_clothes_rules.sh -- regenerate packages/simulation/clothes_rules.c from PARENA.
#
# What THE BIG O's clothes do: who takes him for whom, and for how long. PARENA/stdlib/shankpit/clothes_rules.prn; packages/simulation/bigo_clothes.c is plumbing.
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/clothes_rules.prn" \
    -o "${1:-$root/packages/simulation/clothes_rules.c}"
echo "regenerated ${1:-packages/simulation/clothes_rules.c}"
