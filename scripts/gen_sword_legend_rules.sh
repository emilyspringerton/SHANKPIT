#!/usr/bin/env bash
# gen_sword_legend_rules.sh -- regenerate the three legendary katanas' rules from PARENA.
#
# What MASAMUNE, MURAMASA and MIKAZUKI do that a katana does not (packages/simulation/sword.h).
#   PARENA/stdlib/shankpit/sword_legend_rules.prn -> packages/simulation/sword_legend_rules.c
# Usage: scripts/gen_sword_legend_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/sword_legend_rules.prn" \
    -o "$root/packages/simulation/sword_legend_rules.c"
echo "regenerated packages/simulation/sword_legend_rules.c"
