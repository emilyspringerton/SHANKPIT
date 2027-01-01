# T0 -- BRAWLPIT as a WASM level (docs/T0_LEVEL_WASM_CONTRACT.md). Founder real-time 2026-11-08: "implement
# as always mods first parena first mods driven development". Sources live in the main Makefile's
# LEVEL_LOBBY_SRC (so `print-lobby-src`, CI and check-windows see them); the targets are here.
#
#   make test-wasm-host       the host API against hand-assembled modules + the real BRAWLPIT module
#                             (WH_FIXTURE=<path>, default ../WOTAN/BRAWLPIT/brawlpit.wasm; skipped if absent)
#   make test-level-abi       the level's REFLUX imports (range-checked) + exports, against hand-assembled
#                             modules and the committed assets/levels/brawlpit/brawlpit_level.wasm
#   make test-level-host      one level's whole life headless: boot, Shift+M toggle/pause, close, reload,
#                             assets, the fixed step, every load failure, traps (the committed module + fixtures)
#   make test-level-manager   the level manager's decisions (PARENA level_manager_rules.prn, generated C)
#   make regen-level-manager  PARENA/stdlib/shankpit/level_manager_rules.prn -> packages/simulation/level_manager_rules.c
#   make level-smoke          the real lobby under Xvfb, real X key events: boot minimized, Shift+M, keys reach
#                             BRAWLPIT, Shift+X closes, Shift+M reloads (needs Xvfb + python-xlib + Pillow)
#   make check-strict-t0      every new T0 host file at the doctrine bar, gcc and (if present) mingw
#   make regen-wasm-surface   PARENA/stdlib/wasm/surface.prn -> packages/wasm_host/wasm_surface_gen.c
#   make check-wasm-fixtures  the hand-assembled test modules match scripts/gen_wasm_test_fixtures.py
#   make brawlpit-level       rebuild assets/levels/brawlpit/ (the module from ../PARENA's level.manifest,
#                             the art from ../WOTAN); needs the LLVM 18 toolchain (MONOREPO BOOTSTRAP.md)
#   make check-brawlpit-level fail if the committed module or art differs from a fresh build (skips loudly
#                             without ../PARENA or the toolchain)

STRICT_CFLAGS := -std=c99 -Wall -Wextra -pedantic -Werror
T0_STRICT_FILES := $(T0_HOST_SRC) packages/wasm_host/wasm_aot_games.c packages/wasm_host/wasm_aot_test.c packages/wasm_host/wasm_host_test.c packages/wasm_host/level_abi_test.c packages/wasm_host/level_host_test.c packages/simulation/level_manager_test.c
WASM3_CFLAGS := -std=c99 -O2 -w
T0_BIN := $(BIN_DIR)/t0
WASM3_OBJS := $(patsubst third_party/wasm3/source/%.c,$(T0_BIN)/wasm3/%.o,$(WASM3_SRC))

.PHONY: level-smoke check-wasm-fixtures test-wasm-host test-level-abi test-level-host test-level-manager regen-level-manager check-strict-t0 regen-wasm-surface brawlpit-level check-brawlpit-level

$(T0_BIN)/wasm3/%.o: third_party/wasm3/source/%.c
	@mkdir -p $(dir $@)
	$(CC) $(WASM3_CFLAGS) -c $< -o $@

test-wasm-host: $(WASM3_OBJS)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world packages/wasm_host/wasm_host_test.c \
		packages/wasm_host/wasm_host.c packages/wasm_host/wasm_surface_gen.c packages/world/parena_runtime.c \
		$(WASM3_OBJS) -o $(T0_BIN)/wasm_host_test -lm
	./$(T0_BIN)/wasm_host_test

test-level-abi: $(WASM3_OBJS)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world packages/wasm_host/level_abi_test.c packages/wasm_host/level_abi.c \
		packages/wasm_host/wasm_host.c packages/wasm_host/wasm_surface_gen.c packages/world/parena_runtime.c \
		packages/reflux/reflux_runtime.c $(WASM3_OBJS) -o $(T0_BIN)/level_abi_test -lm
	./$(T0_BIN)/level_abi_test

test-level-host: $(WASM3_OBJS)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world packages/wasm_host/level_host_test.c packages/wasm_host/level_host.c \
		packages/wasm_host/level_abi.c packages/wasm_host/wasm_host.c packages/wasm_host/wasm_surface_gen.c \
		packages/simulation/level_manager_rules.c packages/world/png_decode_gen.c packages/world/parena_runtime.c \
		packages/reflux/reflux_runtime.c $(WASM3_OBJS) -o $(T0_BIN)/level_host_test -lm
	./$(T0_BIN)/level_host_test

test-level-manager:
	@mkdir -p $(T0_BIN)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world packages/simulation/level_manager_test.c \
		packages/simulation/level_manager_rules.c -o $(T0_BIN)/level_manager_test
	./$(T0_BIN)/level_manager_test

regen-level-manager:
	scripts/gen_level_manager_rules.sh

# Each file is COMPILED at -O1 and -O2 (not -fsyntax-only): -Wformat-truncation, -Wmaybe-uninitialized and the
# stringop checks live in the optimiser, so a syntax-only pass never sees them (found: a message buffer in
# wasm_host.c that only an -O1 build flagged).
check-strict-t0:
	@for f in $(T0_STRICT_FILES); do \
		for o in -O1 -O2; do \
			$(CC) $(STRICT_CFLAGS) $$o $(INCLUDES) -c $$f -o /dev/null || exit 1; \
			if command -v $(MINGW_CC) >/dev/null 2>&1; then \
				$(MINGW_CC) $(STRICT_CFLAGS) $$o $(INCLUDES) $(if $(SDL2_MINGW_PREFIX),-I$(SDL2_MINGW_PREFIX)/include) -c $$f -o /dev/null || exit 1; \
			fi; \
		done; \
	done; echo "strict bar: $(words $(T0_STRICT_FILES)) T0 files clean at -O1 and -O2 (gcc$$(command -v $(MINGW_CC) >/dev/null 2>&1 && echo ' + mingw'))"

regen-wasm-surface:
	scripts/gen_wasm_surface.sh

brawlpit-level:
	scripts/build_brawlpit_level.sh

check-brawlpit-level:
	scripts/build_brawlpit_level.sh --check

check-wasm-fixtures:
	python3 -I scripts/gen_wasm_test_fixtures.py --check

level-smoke:
	scripts/level_smoke_test.sh

# BIG_O forest -- quest bigo.200 "Into the Woods" (quests/bigo.200.into-the-woods.quest). The forest is a WASM level
# from PARENA (stdlib/big_o/forest/), committed at assets/levels/forest/forest_level.wasm, hosted by the same level
# shell as BRAWLPIT and opened from the lab's FOREST GATE station.
#
#   make test-forest-level   the committed module headless: load, FOREST_ENTERED (3300), drawing, walking, Shift+M/X
#   make forest-level        rebuild the committed module from ../PARENA (needs LLVM 18: BIG_O/scripts/dev setup --mods)
#   make check-forest-level  fail if the committed module differs from a fresh build (skips loudly without them)

FOREST_WASM := assets/levels/forest/forest_level.wasm
FOREST_MANIFEST := stdlib/big_o/forest/level.manifest
PARENA_DIR ?= ../PARENA

.PHONY: test-forest-level forest-level check-forest-level

test-forest-level: $(WASM3_OBJS)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world packages/wasm_host/forest_level_test.c packages/wasm_host/level_host.c \
		packages/wasm_host/level_abi.c packages/wasm_host/wasm_host.c packages/wasm_host/wasm_surface_gen.c \
		packages/simulation/level_manager_rules.c packages/world/png_decode_gen.c packages/world/parena_runtime.c \
		packages/reflux/reflux_runtime.c $(WASM3_OBJS) -o $(T0_BIN)/forest_level_test -lm
	./$(T0_BIN)/forest_level_test

# quest bigo.210 "Something Stirs": the forest's zombies, replayed tick for tick through zombie_values.c
.PHONY: test-forest-zombies
test-forest-zombies: $(WASM3_OBJS)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world packages/wasm_host/forest_zombies_test.c packages/wasm_host/level_host.c \
		packages/wasm_host/level_abi.c packages/wasm_host/wasm_host.c packages/wasm_host/wasm_surface_gen.c \
		packages/simulation/level_manager_rules.c packages/world/png_decode_gen.c packages/world/parena_runtime.c \
		packages/simulation/zombie_values.c packages/simulation/ai_brain_rules.c \
		packages/reflux/reflux_runtime.c $(WASM3_OBJS) -o $(T0_BIN)/forest_zombies_test -lm
	./$(T0_BIN)/forest_zombies_test

# quest bigo.220 "Harvest": the forest's loot, module to phone (forest_loot_host.c relays 3304 -> lab samples + 3320)
FOREST_LOOT_SRC := packages/wasm_host/forest_loot_test.c packages/simulation/forest_loot_host.c \
		packages/simulation/lab_station_rules.c packages/wasm_host/level_host.c packages/wasm_host/level_abi.c \
		packages/wasm_host/wasm_host.c packages/wasm_host/wasm_surface_gen.c packages/simulation/level_manager_rules.c \
		packages/world/png_decode_gen.c packages/world/parena_runtime.c packages/reflux/reflux_runtime.c
.PHONY: test-forest-loot
test-forest-loot: $(WASM3_OBJS)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world $(FOREST_LOOT_SRC) $(WASM3_OBJS) -o $(T0_BIN)/forest_loot_test -lm
	./$(T0_BIN)/forest_loot_test

# quest bigo.230 "It Glints": the same program, crystals (3305 -> 3321, 3306 -> Phone.crystals)
.PHONY: test-forest-crystals
test-forest-crystals: test-forest-loot
	./$(T0_BIN)/forest_loot_test crystals

.PHONY: test-grove
test-grove: $(WASM3_OBJS)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world packages/wasm_host/grove_test.c packages/wasm_host/level_host.c \
		packages/wasm_host/level_abi.c packages/wasm_host/wasm_host.c packages/wasm_host/wasm_surface_gen.c \
		packages/simulation/level_manager_rules.c packages/world/png_decode_gen.c packages/world/parena_runtime.c \
		packages/reflux/reflux_runtime.c $(WASM3_OBJS) -o $(T0_BIN)/grove_test -lm
	./$(T0_BIN)/grove_test

forest-level:
	$(PARENA_DIR)/scripts/build_level_wasm.sh $(FOREST_MANIFEST) $(CURDIR)/$(FOREST_WASM)

check-forest-level:
	@if [ ! -x $(PARENA_DIR)/scripts/build_level_wasm.sh ] || [ ! -x $(HOME)/.local/opt/llvm-toolchain/usr/lib/llvm-18/bin/wasm-ld ]; then \
	  echo "check-forest-level: SKIPPED -- needs $(PARENA_DIR) and LLVM 18 (BIG_O/scripts/dev setup --mods)"; exit 0; fi; \
	tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	$(PARENA_DIR)/scripts/build_level_wasm.sh $(FOREST_MANIFEST) "$$tmp/forest_level.wasm" >/dev/null && \
	cmp "$$tmp/forest_level.wasm" $(FOREST_WASM) && echo "check-forest-level: the committed module matches a fresh build"

# BRAWLPIT fighters -- quest bigo.400 "Add a Fighter" (quests/bigo.400.add-a-fighter.quest).
#   make test-brawlpit-fighters   the COMMITTED BRAWLPIT module: the roster announcement (BP_CHARACTER_ADDED, 1102) and
#                                 LAMPWING's special vs the duck set's, picked through the real fighter select
#   make check-brawlpit-fighters  that, plus PARENA's behaviour test of every move slot on a fresh web build (needs
#                                 ../PARENA, node 22.18+, LLVM 18). The quest's check: it FAILS, not skips, without them.
BP_FIGHTERS_WEB := $(T0_BIN)/brawlpit_web
.PHONY: test-brawlpit-fighters check-brawlpit-fighters

test-brawlpit-fighters: $(WASM3_OBJS)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world packages/wasm_host/brawlpit_fighters_test.c packages/wasm_host/level_host.c \
		packages/wasm_host/level_abi.c packages/wasm_host/wasm_host.c packages/wasm_host/wasm_surface_gen.c \
		packages/simulation/level_manager_rules.c packages/world/png_decode_gen.c packages/world/parena_runtime.c \
		packages/reflux/reflux_runtime.c $(WASM3_OBJS) -o $(T0_BIN)/brawlpit_fighters_test -lm
	./$(T0_BIN)/brawlpit_fighters_test

check-brawlpit-fighters: test-brawlpit-fighters
	@test -f $(PARENA_DIR)/tests/brawlpit_fighters_test.mjs || { echo "check-brawlpit-fighters: FAILED -- needs $(PARENA_DIR)"; exit 1; }
	@command -v node >/dev/null || { echo "check-brawlpit-fighters: FAILED -- needs node 22.18+ (PARENA's behaviour test)"; exit 1; }
	@mkdir -p $(BP_FIGHTERS_WEB)
	$(PARENA_DIR)/scripts/build_brawlpit_wasm.sh $(CURDIR)/$(BP_FIGHTERS_WEB)/brawlpit.wasm >/dev/null
	node $(PARENA_DIR)/tests/brawlpit_fighters_test.mjs $(BP_FIGHTERS_WEB)/brawlpit.wasm | tail -1
	@node $(PARENA_DIR)/tests/brawlpit_fighters_test.mjs $(BP_FIGHTERS_WEB)/brawlpit.wasm >/dev/null && \
	  echo "check-brawlpit-fighters: OK -- the shipped module and every move slot agree"

# The cabinets in the city's arcade (apps/lobby/src/city_arcade.h): BRAWLPIT, BEDROCK RACERS, SHANKPIT 460 and SHANKPIT GF.
#   make arcade-levels      rebuild the three 3D games' modules from ../PARENA and ../GF (LLVM 18), and then
#   make arcade-aot         translate every cabinet's module to C again (scripts/wasm_aot.py; python3 only). After ANY change of a module:
#                           a translation of other bytes is not used, and the game goes back to being interpreted, which is too slow for 3D
#   make check-arcade-aot   fail if a committed translation is not what the committed module gives
#   make test-arcade-aot    each game interpreted and translated side by side, the same keys: the whole memory the same after every second
GF_DIR ?= ../GF
ARCADE_GAMES := brawlpit shankpit460 bedrockracers gf_arcade
.PHONY: arcade-levels arcade-aot check-arcade-aot test-arcade-aot
arcade-levels:
	$(PARENA_DIR)/scripts/build_level_wasm.sh $(PARENA_DIR)/stdlib/shankpit460/level.manifest $(CURDIR)/assets/levels/shankpit460/shankpit460_level.wasm
	$(PARENA_DIR)/scripts/build_level_wasm.sh $(PARENA_DIR)/stdlib/bedrockracers/web/level.manifest $(CURDIR)/assets/levels/bedrockracers/bedrockracers_level.wasm
	$(PARENA_DIR)/scripts/build_level_wasm.sh $(abspath $(GF_DIR))/gf/level/level.manifest $(CURDIR)/assets/levels/gf_arcade/gf_arcade_level.wasm
	$(MAKE) --no-print-directory arcade-aot
arcade-aot:
	@for g in $(ARCADE_GAMES); do python3 -I scripts/wasm_aot.py assets/levels/$$g/$${g}_level.wasm wh_aot_$$g packages/wasm_host/aot/$$g.inc || exit 1; done
check-arcade-aot:
	@for g in $(ARCADE_GAMES); do python3 -I scripts/wasm_aot.py assets/levels/$$g/$${g}_level.wasm wh_aot_$$g /tmp/arcade_aot.$$g.inc >/dev/null && \
	  cmp /tmp/arcade_aot.$$g.inc packages/wasm_host/aot/$$g.inc || { echo "check-arcade-aot: $$g is stale: make arcade-aot"; exit 1; }; done; echo "check-arcade-aot: the translations are of the modules that ship"
AOT_OBJS := $(patsubst packages/wasm_host/%.c,$(T0_BIN)/%.o,$(filter-out packages/wasm_host/wasm_aot_games.c,$(ARCADE_AOT_SRC)))
$(T0_BIN)/wasm_aot_%.o: packages/wasm_host/wasm_aot_%.c packages/wasm_host/aot/%.inc packages/wasm_host/wasm_aot_ops.h packages/wasm_host/wasm_aot_unit.h packages/wasm_host/wasm_aot.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -Wall -c $< -o $@
test-arcade-aot: $(WASM3_OBJS) $(AOT_OBJS)
	$(CC) $(STRICT_CFLAGS) -O2 -Ipackages/world packages/wasm_host/wasm_aot_test.c packages/wasm_host/wasm_aot_games.c packages/wasm_host/wasm_host.c \
		packages/wasm_host/wasm_surface_gen.c packages/world/parena_runtime.c $(AOT_OBJS) $(WASM3_OBJS) -o $(T0_BIN)/wasm_aot_test -lm
	for k in 0 1 2 3; do ./$(T0_BIN)/wasm_aot_test $$k || exit 1; done
