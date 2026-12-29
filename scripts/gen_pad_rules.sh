#!/usr/bin/env bash
# gen_pad_rules.sh -- regenerate packages/simulation/pad_rules.c from PARENA.
#
# What a controller's button is on each screen, how the D-pad repeats, and where the light on the cards goes: PARENA/stdlib/shankpit/pad_rules.prn.
# apps/lobby/src/pad_menu.c and pad_host.h are plumbing.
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/pad_rules.prn" \
    -o "${1:-$root/packages/simulation/pad_rules.c}"
echo "regenerated ${1:-packages/simulation/pad_rules.c}"
