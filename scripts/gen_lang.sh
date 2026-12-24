#!/usr/bin/env bash
# gen_lang.sh -- regenerate packages/ui/lang_rules.c, glyphs.c and words.c from PARENA.
#
# Which languages there are and how the 5x7 font writes their letters, and every phrase the game has in every one of them.
#   PARENA/stdlib/ui/lang.prn        -> packages/ui/lang_rules.c
#   PARENA/stdlib/ui/glyphs.prn      -> packages/ui/glyphs.c      (itself baked from fonts by PARENA/tools/ui_glyphs_gen.py)
#   PARENA/stdlib/shankpit/words.prn -> packages/ui/words.c
# Usage: scripts/gen_lang.sh   (needs a sibling ../PARENA checkout, or PARENA_DIR; PARENA_BIN: the compiler, if it is elsewhere)
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
parena_dir="${PARENA_DIR:-$root/../PARENA}"
parena_bin="${PARENA_BIN:-}"
if [ -n "$parena_bin" ]; then :
elif [ -x "$parena_dir/.parena-bootstrap" ]; then
    parena_bin="$parena_dir/.parena-bootstrap"
elif [ -x "$parena_dir/parena" ]; then
    parena_bin="$parena_dir/parena"
else
    (cd "$parena_dir" && make .parena-bootstrap >/dev/null)
    parena_bin="$parena_dir/.parena-bootstrap"
fi
"$parena_bin" build "$parena_dir/stdlib/ui/lang.prn" -o "$root/packages/ui/lang_rules.c"
"$parena_bin" build "$parena_dir/stdlib/ui/glyphs.prn" -o "$root/packages/ui/glyphs.c"
"$parena_bin" build "$parena_dir/stdlib/shankpit/words.prn" -o "$root/packages/ui/words.c"
echo "regenerated packages/ui/lang_rules.c packages/ui/glyphs.c packages/ui/words.c"
