#!/usr/bin/env bash
# gen_tyler_clock_mod.sh -- regenerate packages/simulation/tyler_clock_mod.c from PARENA.
# PARENA/stdlib/tyler/clock_mod.prn owns MODE_TYLER's scene-clock speed, keep-pitch playback mode, the
# time-stretch numbers, the deck's tap zones and the subtitle height. The host owns the clock and the buffers.
# Usage: scripts/gen_tyler_clock_mod.sh   (needs a sibling ../PARENA checkout with a built ./parena)
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
parena_dir="${PARENA_DIR:-$root/../PARENA}"
[ -x "$parena_dir/parena" ] || (cd "$parena_dir" && make build >/dev/null)
"$parena_dir/parena" build "$parena_dir/stdlib/tyler/clock_mod.prn" -o "$root/packages/simulation/tyler_clock_mod.c"
echo "regenerated packages/simulation/tyler_clock_mod.c"
