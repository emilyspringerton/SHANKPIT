# BIG_O -- the arcade roguelike (2026-12-21): the procedural city (packages/world/bigo_city.c) and the run with its
# backpack that fires when you do (packages/simulation/bigo_run.c). Sources are on LOBBY_SRC in the Makefile.
BIGO_RUN_SRC := packages/simulation/bigo_run.c packages/simulation/bigo_cars.c packages/simulation/bigo_run_rules.c packages/simulation/shield_packs.c
BIGO_CITY_SRC := packages/world/bigo_city.c packages/simulation/bigo_city_rules.c packages/world/terrain.c

.PHONY: test-bigo-city test-bigo-run test-bigo-heat test-bigo-cars test-bigo regen-bigo-rules bake-bigo-prefabs

# The city through the real physics: the route guarantee, determinism, recentring, ramps and every landmark roof walked.
test-bigo-city: | $(BIN_DIR)
	$(CC) -std=gnu99 -O1 -g -Wall -fsanitize=address,undefined -Ipackages/common -Ipackages/simulation -Ipackages/world \
	  packages/world/bigo_city_test.c $(BIGO_CITY_SRC) -o $(BIN_DIR)/bigo_city_test $(LIBS_M)
	./$(BIN_DIR)/bigo_city_test

# The run: draft, the backpack's weapons firing at real director zombies, power-ups, clones, kills/XP/levels/offers,
# ultimates, death.
# (mk/*.mk is included before the Makefile defines WAI_ASAN_OBJS, so the objects are built from the recipe, which
# expands after parsing -- as a prerequisite the list would be empty and a stale witness_ai.o would link)
test-bigo-run: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/bigo_run_test.c $(BIGO_RUN_SRC) packages/simulation/shield_regen_rules.c \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_run_test $(LIBS_M)
	./$(BIN_DIR)/bigo_run_test

# Heat: what the city sees, The Men hunting and shooting, lying low, the street's population. Seconds.
test-bigo-heat: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/bigo_heat_test.c $(BIGO_RUN_SRC) \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_heat_test $(LIBS_M)
	./$(BIN_DIR)/bigo_heat_test

# The cars: the long-travel suspension, the city's ramps, the horde under the wheels (the real vehicle physics). Seconds.
test-bigo-cars: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) -Wno-unused-function packages/simulation/bigo_car_test.c $(BIGO_RUN_SRC) packages/simulation/rally_rules.c packages/simulation/shield_regen_rules.c \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_car_test $(LIBS_M)
	./$(BIN_DIR)/bigo_car_test

test-bigo: test-bigo-city test-bigo-run test-bigo-heat test-bigo-cars

# PARENA: stdlib/shankpit/bigo_city_rules.prn and bigo_run_rules.prn (needs ../PARENA)
regen-bigo-rules:
	./scripts/gen_bigo_city_rules.sh
	./scripts/gen_bigo_run_rules.sh

# The founder's lofts and municipal buildings -> packages/world/bigo_prefabs_gen.h
bake-bigo-prefabs:
	python3 tools/bake_bigo_prefabs.py


# A bot plays the real game headless over many cities, to tune it (packages/simulation/bigo_sim.c). SEEDS, SECS, PICK.
SEEDS ?= 12
SECS ?= 420
PICK ?= -1
.PHONY: sim-bigo bigo-sim-build
bigo-sim-build: | $(BIN_DIR)
	$(CC) -Ofast -march=native -g -w $(INCLUDES) packages/simulation/bigo_sim.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC)) -o $(BIN_DIR)/bigo_sim $(LIBS_M)
sim-bigo: bigo-sim-build
	./$(BIN_DIR)/bigo_sim $(SEEDS) $(SECS) $(PICK)
