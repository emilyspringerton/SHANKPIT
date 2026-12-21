#!/usr/bin/env bash
# gen_zombie_director_rules.sh -- regenerate the zombie director (chunk spawning, aggression) from PARENA.
#
# The director decides how many zombies the player fights, where they come from (32 m chunks around
# the player, zombie_chunks.c) and how hard they come. Numbers: PARENA/stdlib/shankpit/zombie_director_rules.prn.
#   PARENA/stdlib/shankpit/zombie_director_rules.prn -> packages/simulation/zombie_director_rules.c
# Usage: scripts/gen_zombie_director_rules.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/zombie_director_rules.prn" \
    -o "$root/packages/simulation/zombie_director_rules.c"
echo "regenerated packages/simulation/zombie_director_rules.c"
