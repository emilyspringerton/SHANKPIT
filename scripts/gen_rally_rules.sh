#!/usr/bin/env bash
# gen_rally_rules.sh -- regenerate BEDROCK RACERS' PARENA mods: the rally car (rally_rules), the race loop and modes
# (race_rules), the tracks (race_tracks) and the bots (racebot_rules), into packages/simulation/<mod>.c.
#
# BEDROCK RACERS rally car: the drivetrain, gearbox, tyre grip and steering numbers are PARENA rules (PARENA/stdlib/shankpit/rally_rules.prn);
# packages/common/rally_car.h integrates them.
# Usage: scripts/gen_rally_rules.sh   (needs a sibling ../PARENA checkout with .parena-bootstrap)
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
for mod in rally_rules race_rules race_tracks racebot_rules rally_audio_rules; do
    "$parena_bin" build "$parena_dir/stdlib/shankpit/$mod.prn" -o "$root/packages/simulation/$mod.c"
    echo "regenerated packages/simulation/$mod.c"
done
