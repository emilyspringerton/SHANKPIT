#!/usr/bin/env bash
# sync_d2_core.sh -- refresh packages/d2 (D2's core: the 6x6 grid, the item catalog, the power/combat tick, the LO cannon
# decision) from a sibling DEADWEIGHT_2 checkout, unmodified, and record the commit it came from in packages/d2/VENDORED.md.
# BIG_O's backpack runs on it (packages/simulation/bigo_run.c). Usage: scripts/sync_d2_core.sh [path-to-DEADWEIGHT_2]
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
src="${1:-$root/../DEADWEIGHT_2}"
for f in grid.h items.h items.c combat.h combat.c cannon.h cannon.c; do cp "$src/core/$f" "$root/packages/d2/$f"; done
cp "$src/cannon/cannon_decision_gen.c" "$root/packages/d2/cannon_decision_gen.c"
sha="$(git -C "$src" rev-parse HEAD)"
sed -i "s/^Source commit: .*/Source commit: $sha/" "$root/packages/d2/VENDORED.md"
echo "packages/d2 <- $src @ $sha"
