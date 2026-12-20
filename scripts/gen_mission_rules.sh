#!/usr/bin/env bash
# gen_mission_rules.sh -- regenerate BIG_O's mission PARENA mods into packages/simulation/: the rules (mission_rules)
# and the levels (mission_maps). The levels are authored in PARENA tools/mission_maps_gen.py, which writes
# stdlib/shankpit/mission_maps.prn; this script runs it first so an edited level lands in one step.
# Usage: scripts/gen_mission_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
python3 "$parena_dir/tools/mission_maps_gen.py"
for mod in mission_rules mission_maps; do
    "$parena_bin" build "$parena_dir/stdlib/shankpit/$mod.prn" -o "$root/packages/simulation/$mod.c"
    echo "regenerated packages/simulation/$mod.c"
done
