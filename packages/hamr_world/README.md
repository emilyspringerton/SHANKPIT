# packages/hamr_world — SURVIVAL is Hamr World

Founder 2026-11-30: *"can we actually use PARENA to ship HAMR WORLD to the SHANKPIT OG APP? The main C app? it just replaces
shankpit 'survival' mode which is basically exactly what the wasm survival mode was before we started making it into the GFD GUI"*.

**Hamr World** is the game in the SHANKPHONE's SURVIVAL pane: the shankpit-460 engine plus `PARENA/stdlib/shankpit_survival/`,
written in PARENA. It ships to the browser as `survival.wasm`. This directory holds **the same game as native code** for the OG C
lobby, one object per target, built by PARENA's LLVM emitter in native mode:

| file | target |
|---|---|
| `hamr_world-x86_64-linux.o` | the desktop lobby (`make lobby` on x86-64 Linux) |
| `hamr_world-arm64-v8a.o` | SHANKPIT_OG on Android (the ABI `android-og` builds) |
| `hamr_world-armeabi-v7a.o`, `hamr_world-x86_64.o` | the other Android ABIs, ready when `abiFilters` adds them |

Rebuild them from PARENA after any change to the game (the same moment `survival.wasm` is regenerated):

```bash
cd ../PARENA
scripts/build_hamr_world_native.sh ../SHANKPIT/packages/hamr_world/hamr_world-x86_64-linux.o
scripts/build_hamr_world_native.sh ../SHANKPIT/packages/hamr_world/hamr_world-arm64-v8a.o   aarch64-linux-android26
scripts/build_hamr_world_native.sh ../SHANKPIT/packages/hamr_world/hamr_world-armeabi-v7a.o armv7a-linux-androideabi26
scripts/build_hamr_world_native.sh ../SHANKPIT/packages/hamr_world/hamr_world-x86_64.o      x86_64-linux-android26
tests/hamr_world_native_test.sh     # native renders bit-for-bit what the wasm renders
```

Each object exports the wasm module's API as C (`sp_init`, `sp_frame`, `sp_key`, `sp_pointer`, `sp_zone`, … and `parena_mem`, the
game's 8 MB memory, where the 640×360 RGBA picture is at `sp_fb_addr()`). Everything else is local, so nothing collides with the
lobby. **The host** is `apps/lobby/src/hamr_world_host.c`, the part `nk-host.js` plays in the browser. It feeds input in and
draws the picture with GL. It handles:
- the keyboard (the page's keyCodes);
- the mouse (grabbed to look in first person; drag to orbit and click to move or attack in third person; clicks on the
  title screen and the game's menu);
- touch (the left 40 % is the move stick, the right side looks, and a tap clicks);
- leaving: Esc on the title screen, Android Back, or F10.

The lobby's SURVIVAL tile (and `shank_lobby --survival`) starts it. Builds without an object (Windows, for now) keep the old wave
defence.

**Status (2026-11-30):**
- Working offline: the Meadow and local waves, which is what SURVIVAL was.
- `make test-hamr-world` (offscreen SDL + GL, 11 checks) passes: the window shows the game's picture pixel for pixel, a click
  on PLAY starts a run, W walks, F10 leaves.
- `shank_lobby --survival` was run (offscreen) and stays in Hamr World.
- **Not yet:**
  - the GFD link: the SV* wire to Goblin, i.e. server mobs, New Handington's panels, chat. In the browser that is
    `nk_host_survival.prn` / `nk_host_svui.prn`; natively it is the next piece.
  - sound (the game's sound ring, `sp_snd_*`);
  - a Windows (COFF) object;
  - a run on a real Android device: the arm64 object links into the APK through `android-og/CMakeLists.txt`, but no APK was
    built or played here.

Provenance: PARENA 9137303 (`scripts/build_hamr_world_native.sh`, LLVM 18.1.3), 2026-12-01: the Druid's Attune (`sp_tree_near`, the
hero drawn as the attuned tree in Tree Form). `make test-hamr-world` 19 pass.
Before that: PARENA 8f62b93 (`scripts/build_hamr_world_native.sh`, LLVM 18.1.3), 2026-12-01: the Druid (GoblinFoxDragon's 24th job), with its
buff icons and Nature Magic casts. `tests/hamr_world_native_test.sh` 8 pass (native == wasm); `make test-hamr-world` 19 pass.
Before that: PARENA e905c3d (`scripts/build_hamr_world_native.sh`, LLVM 18), 2026-12-01: adds Kikoryu's zone music (`sv_music.prn`,
streamed by `hamr_world_host.c` `hw_music_sync` to the lobby mixer's new stream, `audio_stream_*`, or the host's own SDL device).
