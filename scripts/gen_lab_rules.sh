#!/usr/bin/env bash
# gen_lab_rules.sh -- regenerate packages/simulation/lab_rules.c from PARENA.
#
# The lab under the university's vault: doors, passes, cameras, guards, how fast you are noticed. PARENA/stdlib/shankpit/lab_rules.prn; packages/simulation/bigo_lab.c is plumbing.
#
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
"$parena_bin" build "$parena_dir/stdlib/shankpit/lab_rules.prn" \
    -o "${1:-$root/packages/simulation/lab_rules.c}"
echo "regenerated ${1:-packages/simulation/lab_rules.c}"
