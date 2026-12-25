#!/usr/bin/env bash
# gen_cover_rules.sh -- regenerate taking cover, shooting from behind it, and climbing from PARENA (docs2/specs/COVER_AND_CLIMBING.md).
#   PARENA/stdlib/shankpit/cover_rules.prn -> packages/simulation/cover_rules.c
# Usage: scripts/gen_cover_rules.sh [out.c]   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/cover_rules.prn" \
    -o "${1:-$root/packages/simulation/cover_rules.c}"
echo "regenerated ${1:-packages/simulation/cover_rules.c}"
