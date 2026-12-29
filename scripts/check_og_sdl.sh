#!/usr/bin/env bash
# check_og_sdl.sh -- does the tablet's own SDL (android-og/native/og_sdl.c) have every SDL call the client makes?
#
# The no-Java APK links that file instead of SDL2. A call it does not have only shows when the APK is linked in CI, after the push:
# v0.449.0 went out without its APKs because of SDL_ShowCursor. This compiles the client's sources as Android sees them, with the host's
# compiler (no NDK), and looks for every SDL call in them in that file. Exit 1 if one is missing.
# Usage: scripts/check_og_sdl.sh [-I...]     the headers of SDL2 (an SDL2 folder in it), gl4es and jni/android stubs, if not the system's
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"; cd "$root"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
n=0; skipped=""
for f in $(make -s print-lobby-src) apps/lobby/src/android_touch.c apps/lobby/src/android_platform.c; do
    [ -f "$f" ] && grep -q 'SDL' "$f" || continue
    if gcc -c -w -O0 -D__ANDROID__ -DANDROID -DSHANKPIT_TOUCH -D_GNU_SOURCE -D_REENTRANT -DHAMR_WORLD_NATIVE -DKIKORYU_MUSIC \
        -Ipackages/common -Ipackages/simulation -Ipackages/render -Ipackages/world -Ipackages/goldenband -Ipackages/reflux "$@" "$f" -o "$tmp/$n.o" 2>/dev/null; then n=$((n + 1)); else skipped="$skipped $f"; fi
done
[ "$n" -gt 0 ] || { echo "nothing compiled: where are the SDL2 headers?"; exit 2; }
nm -u "$tmp"/*.o | grep -oE '\bSDL_[A-Za-z0-9_]+' | sort -u > "$tmp/used"
grep -ohE '\bSDL_[A-Za-z0-9_]+ *\(' android-og/native/og_sdl.c android-og/native/og_pad.h | tr -d ' (' | sort -u > "$tmp/have"
missing=$(comm -23 "$tmp/used" "$tmp/have")
echo "$(wc -l < "$tmp/used") SDL calls in $n files${skipped:+ (did not compile here:$skipped)}"
[ -z "$missing" ] || { echo "not in og_sdl.c:"; echo "$missing"; exit 1; }
