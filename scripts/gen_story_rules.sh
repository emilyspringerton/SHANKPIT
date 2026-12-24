#!/usr/bin/env bash
# gen_story_rules.sh -- regenerate the rules of STORY, the open city from PARENA.
#
# Where home is, heat and what cools it, money, shops, who is in the street when (packages/simulation/bigo_story.c).
#   PARENA/stdlib/shankpit/story_rules.prn -> packages/simulation/story_rules.c
# Usage: scripts/gen_story_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/story_rules.prn" \
    -o "$root/packages/simulation/story_rules.c"
echo "regenerated packages/simulation/story_rules.c"
