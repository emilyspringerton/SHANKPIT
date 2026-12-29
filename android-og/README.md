# SHANKPIT_OG — the native C client on Android

The same C lobby (`apps/lobby/src/main.c` and everything in the Makefile's `LOBBY_SRC`) compiled with the NDK. A separate
app from `../android/` (the WebView build, untouched): package `industrial.einhorn.shankpit.og`, label `SHANKPIT_OG`, built by
the reusable `.github/workflows/android-og.yml`, which `release.yml` calls, so the APKs ship in the same `vX.Y.0` release as
the other ShankPit artifacts.

Two builds of the same game, both in every release:

| APK | Activity | SDL | Java in the APK |
|---|---|---|---|
| `ShankPit_OG_build_*.apk` | SDL2's `SDLActivity` | real SDL2 | SDL's own glue (none of ours) |
| `ShankPit_OG_NoJava_build_*.apk` | the framework's `android.app.NativeActivity` | `native/og_sdl.c` | **none** (`hasCode="false"`) |

- **No-Java build (`-PogNative=true`, SUN-S1a).** Real SDL2 can't run on Android without its Java, so `native/og_sdl.c` is a
  drop-in `libSDL2.so` that implements exactly the SDL calls the lobby makes, using the platform's C APIs: EGL on
  ANativeWindow, AInputQueue touch and keys (with SDL-style tap-as-mouse for menus), AAudio, AAssetManager and pthreads. The
  lobby source is unchanged. `launcher/launcher.c` uses `android_main` (NDK `native_app_glue`) here and `SDL_main` in the
  SDL build. Limits of this build: one game controller, always shown with an Xbox's letters (`native/og_pad.h`), no clipboard, text input only from key events, and the navigation
  bar stays visible (hiding it needs a UI-thread Java call). The only dex in the APK is AGP's generated `R` resource class,
  which Android never loads because `hasCode="false"`.
- **Crash reports, automatic.** `libmain.so` (the launcher) installs signal handlers, then `dlopen`s the game
  (`libshankpit_og.so`). After an unclean run, the next start uploads the backtrace and the logcat tail to IDUNA's unified
  log (`POST /api/v1/client-logs`, source `shankpit_og`) before the game starts. Read them with
  `EMILY/scripts/clientlogs.sh shankpit_og`.
- **Rendering.** The lobby is fixed-function OpenGL; **gl4es** translates it to GLES2. `apps/lobby/src/android_glu.c`
  supplies the four GLU calls gl4es leaves out. gl4es's hardware probe unbinds the EGL context, so
  `android_platform.c` re-binds it right after `initialize_gl4es()`. Shader bloom is off on Android, because gl4es owns
  the GL state.
- **Touch = a PARENA mod.** What a finger means (where the controls are, the stick, look speed, which finger does what)
  is `PARENA/stdlib/shankpit/touch_rules.prn` → `packages/simulation/touch_rules.c` (`scripts/gen_touch_rules.sh`,
  `make test-touch-rules`). `apps/lobby/src/android_touch.c` is plumbing (`make test-android-touch`).
  - Left 40% of the screen = a floating move stick with real speed control; the rest = look. A second finger on the
    stick's side looks too. Buttons: FIRE, JUMP, CROUCH, RELOAD, USE (F), GUARD. Drag from FIRE to aim while firing.
  - Sizes are in thumb units (1/160 inch), so they are the same on a phone and a tablet. Nothing is under 48 units.
  - SETTINGS has LOOK SPEED (1 to 10) and FIRE BUTTONS: RIGHT / LEFT (left-handed layout). Both are kept.
  - Menus use tap-as-click. In a race FIRE is gas, JUMP brakes, CROUCH is the handbrake, USE resets the car.
  - On a computer: `make lobby-touch`, then `SHANKPIT_TOUCH_DPI=420 bin/shank_lobby_touch`.
  - Checked in the test harness and the desktop touch build. Not yet checked by hand on a phone.
- **Data.** `assets/ levels/ maps/ var/{lab,maps,zombie}` ship as APK assets and are unpacked once per build to
  internal storage (`android_platform.c`), because the lobby uses plain `fopen()` on relative paths.

## Build
```bash
android-og/scripts/fetch_deps.sh                 # SDL2, SDL2_ttf, gl4es, mbedTLS (pinned) -> third_party/
cd android-og && gradle assembleRelease          # SDLActivity build. JDK 17, SDK 34, NDK 26.3.11579264, cmake 3.22.1, Gradle 8.7
cd android-og && gradle -PogNative=true assembleRelease   # no-Java build (or SHANKPIT_OG_NATIVE=true)
```
Env knobs: `SHANKPIT_ANDROID_VERSION_CODE/NAME`, `SHANKPIT_ANDROID_KEYSTORE` (+`_PASSWORD`, `_KEY_ALIAS`, `_KEY_PASSWORD`).

## Honest status
Both builds compile and package in CI. On a device, the SDL build launches, unpacks its data and plays audio. It showed a
black screen and then crashed until the EGL re-bind fix (`e36fbe8`), and that fix isn't confirmed on a device yet. The
no-Java build has not been run on a device. Not in v1: the NOTES editor widget and the in-phone browser (stubbed, as on
any box without the sibling repos). arm64 only.
