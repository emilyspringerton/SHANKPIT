# packages/kikoryu_music — GFD's soundtrack, for BIG_O

Founder 2026-12-23: *"can we steal some of the music from GFD it should start playing the meadow theme and then when it gets going
transition to the zombie night music it should be in PARENA shakpit survival"*.

Kikoryu's zone music (`PARENA/stdlib/shankpit_survival/sv_music.prn`: six tracks as scores, the synths that play them and a DJ that
mixes them live) without the game around it. No recordings: every sample is computed. One object per target, built by PARENA's LLVM
emitter like `packages/hamr_world/`, but also for Windows:

| file | target |
|---|---|
| `kikoryu_music-x86_64-linux.o` | `make lobby` |
| `kikoryu_music-x86_64-windows.o` | the Windows client (`release.yml`, `tests.yml`, `make ea-windows`) |
| `kikoryu_music-arm64-v8a.o`, `-armeabi-v7a.o`, `-x86_64.o` | Android |

Rebuild after any change to the music: `scripts/gen_kikoryu_music.sh` (needs LLVM 18, `BOOTSTRAP.md`). The build that links one also
passes `-DKIKORYU_MUSIC`; without it the game has no music and is otherwise the same.

- **C API:** `km_restart(track)`, `km_track(track)`, `km_soon(1)` (change at the next bar, not the phrase's end), `km_near(1)`
  (the chase stem), `km_volume(0-100)`, `km_render(frames)`; stereo F32 at `km_mem + km_addr()`, `km_rate()` Hz.
- **Who uses it:** `apps/lobby/src/bigo_music.c`. When the tracks change is `bigo-music-*` in `bigo_run_rules.prn`.
- **Test:** `PARENA/tests/kikoryu_music_native_test.sh`: sample for sample what Hamr World's own module plays.
