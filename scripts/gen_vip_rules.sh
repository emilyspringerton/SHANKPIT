#!/usr/bin/env bash
# gen_vip_rules.sh -- regenerate PROTECT THE VIP's PARENA mods into packages/simulation/: the rules (vip_rules) and the
# maps (vip_maps). The maps are authored in PARENA tools/vip_maps_gen.py, which writes stdlib/shankpit/vip_maps.prn;
# this script runs it first so an edited map lands in one step.
# Usage: scripts/gen_vip_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
python3 "$parena_dir/tools/vip_maps_gen.py"
for mod in vip_rules vip_maps; do
    "$parena_bin" build "$parena_dir/stdlib/shankpit/$mod.prn" -o "$root/packages/simulation/$mod.c"
    echo "regenerated packages/simulation/$mod.c"
done
