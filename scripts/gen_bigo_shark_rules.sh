#!/usr/bin/env bash
# gen_bigo_shark_rules.sh -- regenerate the tigersharks in BIG_O from PARENA.
#
# Whose they are, when one comes, how it fights on its feet and in the water (docs2/specs/BIGO_TIGERSHARK.md).
#   PARENA/stdlib/shankpit/bigo_shark_rules.prn -> packages/simulation/bigo_shark_rules.c
# Usage: scripts/gen_bigo_shark_rules.sh [out.c]   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/bigo_shark_rules.prn" \
    -o "${1:-$root/packages/simulation/bigo_shark_rules.c}"
echo "regenerated ${1:-packages/simulation/bigo_shark_rules.c}"
