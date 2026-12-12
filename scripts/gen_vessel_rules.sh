#!/usr/bin/env bash
# gen_vessel_rules.sh -- regenerate packages/simulation/vessel_rules.c from PARENA.
#
# A boat is decision-shaped: the hull table, handling, attitude limits, capsize and boarding rules. So it lives in
# PARENA (stdlib/shankpit/vessel_rules.prn) and packages/simulation/vessel.h is the host that transforms and
# integrates. See docs/2026-12-09/SP-ARCH-VES-001_VESSEL_SPEC.md.
#
# Usage: scripts/gen_vessel_rules.sh   (needs a sibling ../PARENA checkout with .parena-bootstrap)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/vessel_rules.prn" \
    -o "$root/packages/simulation/vessel_rules.c"
echo "regenerated packages/simulation/vessel_rules.c"
