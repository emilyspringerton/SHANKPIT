#!/usr/bin/env bash
# fetch_deps.sh -- pinned third-party sources for the native Android build (cloned, never committed: third_party/ is
# gitignored). SDL2 supplies the Android glue (its own SDLActivity -- the only Java in the APK, none of it ours),
# SDL2_ttf the text, gl4es the fixed-function-GL -> GLES2 translation the lobby's renderer needs.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p third_party
clone() { # name url ref
    if [ -d "third_party/$1/.git" ]; then return 0; fi
    git clone -q --depth 1 --branch "$3" --recurse-submodules --shallow-submodules "$2" "third_party/$1"
}
clone SDL2      https://github.com/libsdl-org/SDL.git      release-2.30.9
clone SDL2_ttf  https://github.com/libsdl-org/SDL_ttf.git  release-2.22.0
if [ ! -d third_party/gl4es/.git ]; then
    git clone -q https://github.com/ptitSeb/gl4es.git third_party/gl4es
    git -C third_party/gl4es checkout -q 8b1a3da5d2331d0f88b70be25963182d46eed857
fi
# mbedTLS: the crash reporter (launcher/) talks HTTPS to IDUNA from plain C; the NDK has no C TLS API.
clone mbedtls   https://github.com/Mbed-TLS/mbedtls.git    v3.6.2
# the lobby includes <SDL2/SDL.h> and <SDL2/SDL_ttf.h>; SDL ships its headers flat, so give them the SDL2/ prefix
mkdir -p third_party/inc/SDL2
cp -f third_party/SDL2/include/*.h third_party/inc/SDL2/
cp -f third_party/SDL2_ttf/SDL_ttf.h third_party/inc/SDL2/
echo "deps ready in $(pwd)/third_party"
