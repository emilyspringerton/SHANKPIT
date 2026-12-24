#!/usr/bin/env bash
# gen_story_jobs.sh -- regenerate the missions of STORY, the open city, from PARENA.
#
# What there is to do for whom, the numbers and every line of it (packages/simulation/bigo_job.c).
#   PARENA/stdlib/shankpit/story_jobs.prn -> packages/simulation/story_jobs.c
# Usage: scripts/gen_story_jobs.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR)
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/story_jobs.prn" \
    -o "$root/packages/simulation/story_jobs.c"
echo "regenerated packages/simulation/story_jobs.c"
