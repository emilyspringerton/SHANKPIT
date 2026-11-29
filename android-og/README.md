# SHANKPIT_OG — the native C client on Android

The same C lobby (`apps/lobby/src/main.c` and everything in the Makefile's `LOBBY_SRC`) compiled with the NDK and run
through SDL2. A separate app from `../android/` (the WebView build, untouched): package `industrial.einhorn.shankpit.og`,
label `SHANKPIT_OG`, its own workflow (`.github/workflows/android-og.yml`) and its own release tags (`og-v<run>`).

- **No Java of ours.** The manifest launches SDL2's own `SDLActivity` as shipped (SDL's Android glue is fetched, not
  copied in); it loads `libmain.so`, the lobby.
- **Rendering.** The lobby is fixed-function OpenGL; **gl4es** translates it to GLES2. `apps/lobby/src/android_glu.c`
  supplies the four GLU calls gl4es leaves out. Shader bloom is off on Android (gl4es owns the GL state).
- **Touch = a PARENA mod.** What a finger means (control regions, stick dead zone, WASD thresholds, look sensitivity)
  is `PARENA/stdlib/shankpit/touch_rules.prn` → `packages/simulation/touch_rules.c` (`scripts/gen_touch_rules.sh`,
  `make test-touch-rules`). `apps/lobby/src/android_touch.c` is plumbing. Left 40% = move stick, right = look,
  buttons for fire/jump/crouch. Menus use SDL's tap-as-click.
- **Data.** `assets/ levels/ maps/ var/{lab,maps,zombie}` ship as APK assets and are unpacked once per build to
  internal storage (`android_platform.c`), because the lobby uses plain `fopen()` on relative paths.

## Build
```bash
android-og/scripts/fetch_deps.sh                 # SDL2, SDL2_ttf, gl4es (pinned) -> third_party/
cd android-og && gradle assembleRelease          # JDK 17, Android SDK 34, NDK 26.3.11579264, cmake 3.22.1, Gradle 8.7
```
Env knobs: `SHANKPIT_ANDROID_VERSION_CODE/NAME`, `SHANKPIT_ANDROID_KEYSTORE` (+`_PASSWORD`, `_KEY_ALIAS`, `_KEY_PASSWORD`).

## Honest status
Builds in CI. **Not yet run on a device or emulator** (none in the dev sandbox): gl4es rendering, touch feel, audio and
the asset unpack are unverified at runtime. Not in v1: NOTES editor widget and in-phone browser (stubbed, as on any box
without the sibling repos), arm64 only.
