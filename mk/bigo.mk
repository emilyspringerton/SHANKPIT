# BIG_O -- the arcade roguelike (2026-12-21): the procedural city (packages/world/bigo_city.c), the run and its D2 backpack
# (packages/simulation/bigo_run.c, packages/d2 = DEADWEIGHT_2's core, vendored). Sources are on LOBBY_SRC in the Makefile.
BIGO_CITY_SRC := packages/world/bigo_city.c packages/simulation/bigo_city_rules.c packages/world/terrain.c
BIGO_D2_SRC   := packages/d2/items.c packages/d2/combat.c packages/d2/cannon.c packages/d2/cannon_decision_gen.c

.PHONY: test-bigo-city test-bigo-run test-bigo regen-bigo-rules bake-bigo-prefabs sync-d2

# The city through the real physics: the route guarantee, determinism, recentring, ramps and every landmark roof walked.
test-bigo-city: | $(BIN_DIR)
	$(CC) -std=gnu99 -O1 -g -Wall -fsanitize=address,undefined -Ipackages/common -Ipackages/simulation -Ipackages/world \
	  packages/world/bigo_city_test.c $(BIGO_CITY_SRC) -o $(BIN_DIR)/bigo_city_test $(LIBS_M)
	./$(BIN_DIR)/bigo_city_test

# The run: draft, the D2 backpack firing at real director zombies, kills/XP/levels/offers, the auto-packer, ultimates, death.
# (mk/*.mk is included before the Makefile defines WAI_ASAN_OBJS, so the objects are built from the recipe, which
# expands after parsing -- as a prerequisite the list would be empty and a stale witness_ai.o would link)
test-bigo-run: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/bigo_run_test.c packages/simulation/bigo_run.c packages/simulation/bigo_run_rules.c \
	  $(BIGO_CITY_SRC) $(BIGO_D2_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_run_test $(LIBS_M)
	./$(BIN_DIR)/bigo_run_test

test-bigo: test-bigo-city test-bigo-run

# PARENA: stdlib/shankpit/bigo_city_rules.prn and bigo_run_rules.prn (needs ../PARENA)
regen-bigo-rules:
	./scripts/gen_bigo_city_rules.sh
	./scripts/gen_bigo_run_rules.sh

# The founder's lofts and municipal buildings -> packages/world/bigo_prefabs_gen.h
bake-bigo-prefabs:
	python3 tools/bake_bigo_prefabs.py

# Refresh packages/d2 from a sibling ../DEADWEIGHT_2 checkout
sync-d2:
	./scripts/sync_d2_core.sh
