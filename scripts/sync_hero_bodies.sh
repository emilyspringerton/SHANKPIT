#!/usr/bin/env bash
# sync_hero_bodies.sh -- the heroes' models live in REDGARDEN; SHANKPIT carries the same three files byte for byte.
#   scripts/sync_hero_bodies.sh          copy them from ../REDGARDEN (or $REDGARDEN_DIR)
#   scripts/sync_hero_bodies.sh check    say if they differ (exit 1); with no REDGARDEN checkout there is nothing to compare: exit 0
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
from="${REDGARDEN_DIR:-$root/../REDGARDEN}"
files="packages/render/hero_bodies.h packages/render/hero_bodies.c"
if [ ! -f "$from/packages/render/hero_bodies.c" ]; then
  [ "${1:-}" = check ] && { echo "sync_hero_bodies: no REDGARDEN checkout at $from, not compared"; exit 0; }
  echo "sync_hero_bodies: no REDGARDEN checkout at $from" >&2; exit 1
fi
bad=0
for f in $files; do
  if [ "${1:-}" = check ]; then cmp "$from/$f" "$root/$f" || bad=1; else cp "$from/$f" "$root/$f"; fi
done
t="$root/packages/render/hero_bodies_test.c"
want="$(sed 's#"\.\./packages/render/hero_bodies\.h"#"hero_bodies.h"#' "$from/tests/test_hero_bodies.c")"
if [ "${1:-}" = check ]; then [ "$want" = "$(cat "$t")" ] || { echo "$t differs from REDGARDEN's tests/test_hero_bodies.c"; bad=1; }
else printf '%s\n' "$want" > "$t"; fi
[ $bad = 0 ] && echo "sync_hero_bodies: the same in both games"
exit $bad
