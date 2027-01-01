#!/usr/bin/env bash
# gen_bigo_campus_rules.sh -- regenerate the numbers and the floor plans of Newell University from PARENA.
#
# Usage: scripts/gen_bigo_campus_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
for m in bigo_campus_rules bigo_campus_plans bigo_campus_folk_rules bigo_campus_mind_rules bigo_campus_mind_words bigo_barista_rules; do
"$parena_bin" build "$parena_dir/stdlib/shankpit/$m.prn" \
    -o "$root/packages/simulation/$m.c"
done
echo "regenerated packages/simulation/bigo_campus_rules.c, bigo_campus_plans.c, bigo_campus_folk_rules.c, bigo_campus_mind_rules.c, bigo_campus_mind_words.c, bigo_barista_rules.c"
