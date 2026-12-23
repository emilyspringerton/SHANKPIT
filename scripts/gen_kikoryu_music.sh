#!/usr/bin/env bash
# gen_kikoryu_music.sh -- rebuild packages/kikoryu_music/*.o from PARENA (stdlib/shankpit_survival/sv_music.prn), one per target.
# Needs a sibling ../PARENA (or PARENA_DIR) and LLVM 18 (BOOTSTRAP.md, "LLVM 18 wasm toolchain without sudo").
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
b="${PARENA_DIR:-$root/../PARENA}/scripts/build_kikoryu_music_native.sh"; o="$root/packages/kikoryu_music/kikoryu_music"
"$b" "$o-x86_64-linux.o"   x86_64-linux-gnu
"$b" "$o-x86_64-windows.o" x86_64-w64-windows-gnu
"$b" "$o-arm64-v8a.o"      aarch64-linux-android26
"$b" "$o-armeabi-v7a.o"    armv7a-linux-androideabi26
"$b" "$o-x86_64.o"         x86_64-linux-android26
