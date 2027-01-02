# BIG_O -- the arcade roguelike (2026-12-21): the procedural city (packages/world/bigo_city.c) and the run with its
# backpack that fires when you do (packages/simulation/bigo_run.c). Sources are on LOBBY_SRC in the Makefile.
COVER_SRC := packages/simulation/cover.c packages/simulation/cover_rules.c
BIGO_RUN_SRC := packages/simulation/bigo_run.c packages/simulation/bigo_cozy.c packages/simulation/bigo_skate.c packages/simulation/bigo_cozy_folk.c packages/simulation/bigo_cozy_rules.c packages/simulation/bigo_cozy_words.c packages/simulation/bigo_cozy_mind.c packages/simulation/bigo_cozy_talk.c packages/simulation/bigo_town.c packages/simulation/bigo_town_run.c packages/simulation/bigo_town_words.c packages/simulation/bigo_campus_life.c packages/simulation/bigo_campus_minds.c packages/simulation/bigo_campus_mind_rules.c packages/simulation/bigo_campus_mind_words.c packages/simulation/bigo_clothes.c packages/simulation/bigo_lab.c packages/simulation/lab_rules.c packages/simulation/clothes_rules.c packages/simulation/bigo_campus_folk_rules.c packages/simulation/bigo_barista.c packages/simulation/bigo_barista_rules.c packages/goldenband/garm.c packages/goldenband/grl.c packages/simulation/bigo_squad.c packages/simulation/bigo_squad_rules.c packages/simulation/bigo_heli.c packages/simulation/bigo_heli_rules.c packages/simulation/bigo_rig.c packages/simulation/bigo_rig_rules.c packages/simulation/bigo_duck.c packages/simulation/bigo_duck_rules.c packages/simulation/bigo_taxi.c packages/simulation/bigo_office.c packages/simulation/bigo_sea.c packages/simulation/bigo_fleet.c packages/simulation/bigo_treasure.c packages/simulation/taxi_rules.c packages/simulation/bigo_story.c packages/simulation/story_rules.c packages/simulation/bigo_job.c packages/simulation/bigo_counsel.c packages/simulation/bigo_traffic.c packages/simulation/story_jobs.c packages/simulation/sword_rules.c packages/simulation/sword_legend_rules.c packages/simulation/bigo_horde.c packages/simulation/bigo_throw.c packages/simulation/bigo_rivals.c packages/simulation/bigo_rival_rules.c packages/simulation/bigo_cars.c packages/simulation/bigo_pumps.c packages/simulation/street_car_rules.c packages/simulation/bigo_run_rules.c packages/simulation/shield_packs.c
# Taking cover, shooting from behind it, climbing (cover.c, PARENA cover_rules): a yard of walls, a thousand runs of random keys, a parked car, The Men
# shooting at somebody behind one. docs2/specs/COVER_AND_CLIMBING.md. Seconds.
.PHONY: test-cover regen-cover-rules check-cover-rules
test-cover: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) packages/simulation/cover_test.c $(COVER_SRC) $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/cover_test $(LIBS_M)
	./$(BIN_DIR)/cover_test
regen-cover-rules:
	scripts/gen_cover_rules.sh
check-cover-rules:
	scripts/gen_cover_rules.sh /tmp/cover_rules.regen.c
	cmp /tmp/cover_rules.regen.c packages/simulation/cover_rules.c

# The Men's robot dogs (bigo_hound.c, PARENA bigo_hound_rules) and what they are made of: GOLDENBAND's four-legged robot (gquad.h), servos, policies and all.
HOUND_SRC := packages/simulation/bigo_hound.c packages/simulation/bigo_hound_rules.c packages/goldenband/gquad.c packages/goldenband/gquad_rules.c packages/goldenband/gpol.c packages/goldenband/grobot.c
# What hatched when THE DUCK was down (bigo_raptor.c, PARENA bigo_raptor_rules); its look is GOLDENBAND's (bigo_raptor_draw.c)
RAPTOR_SRC := packages/simulation/bigo_raptor.c packages/simulation/bigo_raptor_rules.c packages/goldenband/gbiped.c
# The scientists' tigersharks (bigo_shark.c, PARENA bigo_shark_rules); their look is GOLDENBAND's too (bigo_shark_draw.c)
SHARK_SRC := packages/simulation/bigo_shark.c packages/simulation/bigo_shark_rules.c
BIGO_RUN_SRC += $(RAPTOR_SRC) $(SHARK_SRC) $(HOUND_SRC) packages/goldenband/gband.c $(if $(findstring packages/goldenband/grb.c,$(BIGO_RUN_SRC)),,packages/goldenband/grb.c)
BIGO_TAPE_SRC := packages/simulation/run_tape.c packages/simulation/bigo_tape.c packages/simulation/bigo_diary.c packages/simulation/bigo_reel.c packages/simulation/run_tape_rules.c packages/simulation/run_player_rules.c
BIGO_CITY_SRC := packages/world/bigo_campus.c packages/world/bigo_campus_nav.c packages/simulation/bigo_campus_rules.c packages/simulation/bigo_campus_plans.c packages/world/bigo_isles.c packages/simulation/bigo_isle_rules.c packages/simulation/bigo_town_rules.c packages/simulation/bigo_skate_rules.c packages/world/bigo_city.c packages/world/bigo_props.c packages/world/bigo_lots.c packages/world/bigo_hoods.c packages/world/bigo_offices.c packages/world/bigo_water.c packages/world/bigo_ground.c packages/simulation/bigo_city_rules.c packages/simulation/bigo_water_rules.c packages/simulation/bigo_fleet_rules.c packages/simulation/ocean.c packages/world/terrain.c

.PHONY: test-bigo-city test-bigo-rivals test-bigo-horde test-bigo-throw test-bigo-run test-bigo-men test-bigo-cars test-bigo regen-bigo-rules bake-bigo-prefabs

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

# A run on tape and back (bigo_tape.c, PARENA run_tape_rules): what comes back is what was, spoiled files are safe. Seconds.
.PHONY: test-bigo-tape regen-run-tape-rules regen-run-player-rules
test-bigo-tape: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	mkdir -p $(BIN_DIR)/tape_test
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/bigo_tape_test.c $(BIGO_TAPE_SRC) $(BIGO_RUN_SRC) \
	  $(BIGO_CITY_SRC) $(filter-out $(OBJ_DIR)/wai_asan/packages/simulation/shield_packs.o,$(WAI_ASAN_OBJS)) -o $(BIN_DIR)/bigo_tape_test $(LIBS_M)
	./$(BIN_DIR)/bigo_tape_test
regen-run-tape-rules:
	scripts/gen_run_tape_rules.sh
regen-run-player-rules:
	scripts/gen_run_player_rules.sh

# The Men: squads on the run's clock, the hunt, the shots, what one is worth, the street's population. Seconds.
test-bigo-men: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/bigo_men_test.c $(BIGO_RUN_SRC) \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_men_test $(LIBS_M)
	./$(BIN_DIR)/bigo_men_test

# The cars: the long-travel suspension, the city's ramps, the horde under the wheels (the real vehicle physics). Seconds.
test-bigo-cars: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) -Wno-unused-function packages/simulation/bigo_car_test.c $(BIGO_RUN_SRC) packages/simulation/rally_rules.c packages/simulation/shield_regen_rules.c \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_car_test $(LIBS_M)
	./$(BIN_DIR)/bigo_car_test

# A car slot used again gives a new car: through the real vehicle tick, in any mode and in BIG_O run after run.
.PHONY: test-vehicle-slots
test-vehicle-slots: | $(BIN_DIR)
	$(CC) -g -O1 -fsanitize=address,undefined -Wall -Wno-unused-function $(INCLUDES) packages/simulation/vehicle_slots_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC)) -o $(BIN_DIR)/vehicle_slots_test $(LIBS_M)
	./$(BIN_DIR)/vehicle_slots_test > $(BIN_DIR)/vehicle_slots_test.log; s=$$?; grep -v '^\[' $(BIN_DIR)/vehicle_slots_test.log; exit $$s

# The enemy scientists: the actor interface, owned hordes, the built-in brain, what killing one gives. Seconds.
test-bigo-rivals: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/bigo_rivals_test.c $(BIGO_RUN_SRC) \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_rivals_test $(LIBS_M)
	./$(BIN_DIR)/bigo_rivals_test

# Your own horde: biomatter, what E raises and refuses, whose DNA makes what and how strong, their bites. Seconds.
test-bigo-horde: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/bigo_horde_test.c $(BIGO_RUN_SRC) \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_horde_test $(LIBS_M)
	./$(BIN_DIR)/bigo_horde_test

# STORY, the open city (bigo_story.c, PARENA story_rules): home, the street by day and night, heat, money and shops, death, the save file. Seconds.
.PHONY: test-bigo-story regen-story-rules
test-bigo-story: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) -Wno-unused-function packages/simulation/bigo_story_test.c $(BIGO_RUN_SRC) packages/simulation/shield_regen_rules.c \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_story_test $(LIBS_M)
	./$(BIN_DIR)/bigo_story_test
regen-story-rules:
	scripts/gen_story_rules.sh

# People driving about in it: in their lane, round the corners, stopping for you, and out of the car when you want it.
.PHONY: test-bigo-traffic
test-bigo-traffic: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) -Wno-unused-function packages/simulation/bigo_traffic_test.c $(BIGO_RUN_SRC) packages/simulation/rally_rules.c packages/simulation/shield_regen_rules.c \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_traffic_test $(LIBS_M)
	./$(BIN_DIR)/bigo_traffic_test

# The Men drive up (bigo_cars.c's rides, PARENA bigo_squad_rules ride-*): called, on the road, out of the car; in every kind of city. Half a minute.
.PHONY: test-bigo-ride
test-bigo-ride: | $(BIN_DIR)
	$(CC) -O2 -g -fsanitize=address,undefined -fno-sanitize=alignment -w $(INCLUDES) packages/simulation/bigo_ride_test.c packages/simulation/cover.c packages/simulation/cover_rules.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_ride_test $(LIBS_M)
	./$(BIN_DIR)/bigo_ride_test

# Taxi missions (bigo_taxi.c, PARENA taxi_rules): who waits, the way there, the clock and the pay, driven in every kind of car. Seconds.
.PHONY: test-bigo-taxi regen-taxi-rules
test-bigo-taxi: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) -Wno-unused-function packages/simulation/bigo_taxi_test.c $(BIGO_RUN_SRC) packages/simulation/rally_rules.c packages/simulation/shield_regen_rules.c \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_taxi_test $(LIBS_M)
	./$(BIN_DIR)/bigo_taxi_test
regen-taxi-rules:
	scripts/gen_taxi_rules.sh

# BIG RIG, the boss of the parking lots (bigo_rig.c, PARENA bigo_rig_rules): his lot, his feet, every attack and the way out of it. Seconds.
.PHONY: test-bigo-rig regen-bigo-rig-rules
test-bigo-rig: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/bigo_rig_test.c $(BIGO_RUN_SRC) \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_rig_test $(LIBS_M)
	./$(BIN_DIR)/bigo_rig_test
regen-bigo-rig-rules:
	scripts/gen_bigo_rig_rules.sh

# The throws: whom a CLIMBER of either side picks up, where it lands, what that does, and how it goes wrong. Seconds.
test-bigo-throw: | $(BIN_DIR)
	$(MAKE) --no-print-directory $(WAI_ASAN_OBJS)
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/bigo_throw_test.c $(BIGO_RUN_SRC) \
	  $(BIGO_CITY_SRC) $(WAI_ASAN_OBJS) -o $(BIN_DIR)/bigo_throw_test $(LIBS_M)
	./$(BIN_DIR)/bigo_throw_test

test-bigo: test-vehicle-slots test-bigo-story test-bigo-taxi test-bigo-rig test-bigo-throw test-bigo-horde test-bigo-city test-bigo-run test-bigo-men test-bigo-cars test-bigo-rivals

# PARENA: stdlib/shankpit/bigo_city_rules.prn, bigo_run_rules.prn and bigo_rival_rules.prn (needs ../PARENA)
regen-bigo-rules:
	./scripts/gen_bigo_city_rules.sh
	./scripts/gen_bigo_run_rules.sh
	./scripts/gen_bigo_rival_rules.sh
	./scripts/gen_bigo_rig_rules.sh
	./scripts/gen_street_car_rules.sh
	./scripts/gen_taxi_rules.sh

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
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(BIGO_TAPE_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_sim $(LIBS_M)
sim-bigo: bigo-sim-build
	./$(BIN_DIR)/bigo_sim $(SEEDS) $(SECS) $(PICK)

# BIG_O WAR: your horde against mine (packages/simulation/bigo_war.c). The rules, then scripted players over whole matches.
BIGO_WAR_SRC := packages/simulation/bigo_war.c packages/simulation/bigo_war_rules.c packages/simulation/bigo_run_rules.c
BIGO_WAR_INC := -Ipackages/common -Ipackages/simulation -Ipackages/world
MATCHES ?= 4
.PHONY: test-bigo-war sim-bigo-war regen-bigo-war-rules
test-bigo-war: | $(BIN_DIR)
	$(CC) -std=gnu99 -O1 -g -Wall -Wextra -fsanitize=address,undefined $(BIGO_WAR_INC) packages/simulation/bigo_war_test.c \
	  $(BIGO_WAR_SRC) $(BIGO_CITY_SRC) -o $(BIN_DIR)/bigo_war_test $(LIBS_M)
	./$(BIN_DIR)/bigo_war_test
sim-bigo-war: | $(BIN_DIR)
	$(CC) -std=gnu99 -O3 $(BIGO_WAR_INC) packages/simulation/bigo_war_test.c $(BIGO_WAR_SRC) $(BIGO_CITY_SRC) -o $(BIN_DIR)/bigo_war_sim $(LIBS_M)
	./$(BIN_DIR)/bigo_war_sim sim $(MATCHES) 1 > $(BIN_DIR)/bigo_war_sim.1 & ./$(BIN_DIR)/bigo_war_sim sim $(MATCHES) 2 > $(BIN_DIR)/bigo_war_sim.2; wait; cat $(BIN_DIR)/bigo_war_sim.1 $(BIN_DIR)/bigo_war_sim.2
regen-bigo-war-rules:
	./scripts/gen_bigo_war_rules.sh

# APOCALYPSE_CITY: the war with guns and REDGARDEN's heroes (packages/simulation/apoc.c). Then rival against rival, every hero.
APOC_SRC := packages/simulation/apoc.c packages/simulation/apoc_rules.c $(BIGO_WAR_SRC)
APOC_N ?= 1
.PHONY: test-apoc sim-apoc regen-apoc-rules
test-apoc: | $(BIN_DIR)
	$(CC) -std=gnu99 -O1 -g -Wall -Wextra -fsanitize=address,undefined $(BIGO_WAR_INC) packages/simulation/apoc_test.c $(APOC_SRC) $(BIGO_CITY_SRC) \
	  -o $(BIN_DIR)/apoc_test $(LIBS_M)
	./$(BIN_DIR)/apoc_test
# the heroes' models: the test REDGARDEN runs too, and that both games still carry the same file (when REDGARDEN is checked out)
test-hero-bodies: | $(BIN_DIR)
	$(CC) -std=c99 -O1 -g -Wall -Wextra -pedantic -fsanitize=address,undefined packages/render/hero_bodies_test.c packages/render/hero_bodies.c -o $(BIN_DIR)/hero_bodies_test $(LIBS_M)
	./$(BIN_DIR)/hero_bodies_test
	./scripts/sync_hero_bodies.sh check
.PHONY: test-hero-bodies
sim-apoc: | $(BIN_DIR)
	$(CC) -std=gnu99 -O3 $(BIGO_WAR_INC) packages/simulation/apoc_test.c $(APOC_SRC) $(BIGO_CITY_SRC) -o $(BIN_DIR)/apoc_sim $(LIBS_M)
	./$(BIN_DIR)/apoc_sim sim $(APOC_N) 1 > $(BIN_DIR)/apoc_sim.1 & ./$(BIN_DIR)/apoc_sim sim $(APOC_N) 2 > $(BIN_DIR)/apoc_sim.2; wait; cat $(BIN_DIR)/apoc_sim.1 $(BIN_DIR)/apoc_sim.2
regen-apoc-rules:
	./scripts/gen_apoc_rules.sh

# Somebody plays STORY's mission from the bed to the door: the real legs, cars, city, zombies and Men (founder: "theres no way for me to complete the mission").
# Every open door of the city: in from the street and out again, through the real collision (packages/world/bigo_doors_test.c). Seconds.
.PHONY: test-bigo-doors
test-bigo-doors: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) packages/world/bigo_doors_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_doors_test $(LIBS_M)
	./$(BIN_DIR)/bigo_doors_test
.PHONY: test-bigo-arcade
test-bigo-arcade: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) packages/world/bigo_arcade_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_arcade_test $(LIBS_M)
	./$(BIN_DIR)/bigo_arcade_test
.PHONY: test-bigo-story-play sim-bigo-story-play
STORY_PLAY_SRC = packages/simulation/bigo_story_play_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES))
test-bigo-story-play: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) $(STORY_PLAY_SRC) -o $(BIN_DIR)/bigo_story_play_test $(LIBS_M)
	./$(BIN_DIR)/bigo_story_play_test
sim-bigo-story-play: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) $(STORY_PLAY_SRC) -o $(BIN_DIR)/bigo_story_play_test $(LIBS_M)
	./$(BIN_DIR)/bigo_story_play_test sim $(or $(GAMES),8)

# STORY's second mission: GUNN of PLANK LEGAL, the noodle shop, black eggs, the door and your bed (bigo_counsel.h)
.PHONY: test-bigo-counsel
test-bigo-counsel: | $(BIN_DIR)
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -w $(INCLUDES) packages/simulation/bigo_counsel_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC)) -o $(BIN_DIR)/bigo_counsel_test $(LIBS_M)
	./$(BIN_DIR)/bigo_counsel_test

# THE DUCK, the raid boss (bigo_duck.c, PARENA bigo_duck_rules): when he comes, his eggs, the quack, the yank, what hatches, the three katanas
.PHONY: test-bigo-duck regen-bigo-duck-rules regen-sword-legend-rules
test-bigo-duck: | $(BIN_DIR)
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -w $(INCLUDES) packages/simulation/bigo_duck_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_duck_test $(LIBS_M)
	./$(BIN_DIR)/bigo_duck_test
regen-bigo-duck-rules:
	scripts/gen_bigo_duck_rules.sh
regen-sword-legend-rules:
	scripts/gen_sword_legend_rules.sh

# People and the dead (witness_ai.c, bigo_taxi.c, PARENA folk_rules): who runs, who is bitten and gets up again, fares, pairs. Seconds.
.PHONY: test-bigo-people regen-folk-rules
PEOPLE_SRC = packages/simulation/bigo_people_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC))
test-bigo-people: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) $(PEOPLE_SRC) -o $(BIN_DIR)/bigo_people_test $(LIBS_M)
	./$(BIN_DIR)/bigo_people_test > $(BIN_DIR)/bigo_people_test.out; s=$$?; grep -v '^\[' $(BIN_DIR)/bigo_people_test.out; exit $$s
regen-folk-rules:
	scripts/gen_folk_rules.sh

# An office you can walk into and the people in it (bigo_offices.c, bigo_office.c, PARENA folk_rules): the plan against the real boxes, three
# days of it, the dead at the door, you. Seconds. `./bin/bigo_office_test say` prints the first day.
.PHONY: test-bigo-office
OFFICE_SRC = packages/simulation/bigo_office_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC))
test-bigo-office: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) $(OFFICE_SRC) -o $(BIN_DIR)/bigo_office_test $(LIBS_M)
	./$(BIN_DIR)/bigo_office_test > $(BIN_DIR)/bigo_office_test.out; s=$$?; grep -v '^\[' $(BIN_DIR)/bigo_office_test.out; exit $$s

# The sea at the edge of BIG_O's cities and the canals through them (bigo_water.c, bigo_sea.c, PARENA bigo_water_rules over ocean_rules): the
# shore, the piers, the bridges against the real boxes; you, a boat, the dead and a car in it. docs2/specs/BIGO_WATER_AND_COAST.md
.PHONY: test-bigo-water regen-bigo-water-rules check-bigo-water-rules
WATER_SRC = packages/simulation/bigo_water_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC))
test-bigo-water: | $(BIN_DIR)
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -ffp-contract=off -w $(INCLUDES) $(WATER_SRC) -o $(BIN_DIR)/bigo_water_test $(LIBS_M)
	./$(BIN_DIR)/bigo_water_test > $(BIN_DIR)/bigo_water_test.out; s=$$?; grep -v '^\[' $(BIN_DIR)/bigo_water_test.out; exit $$s
regen-bigo-water-rules:
	scripts/gen_bigo_water_rules.sh
# (the committed C is what PARENA says today)
check-bigo-water-rules:
	scripts/gen_bigo_water_rules.sh /tmp/bigo_water_rules.regen.c
	cmp /tmp/bigo_water_rules.regen.c packages/simulation/bigo_water_rules.c

# What floats on it (bigo_fleet.c, PARENA bigo_fleet_rules): every vessel at its marks, driven, run into things; ships at anchor and under way, boarded,
# walked over from the gangway to the wheel, taken, sunk; The Men's boats; a tape of it. docs2/specs/BIGO_FLEET.md
.PHONY: test-bigo-fleet regen-bigo-fleet-rules check-bigo-fleet-rules
FLEET_SRC = packages/simulation/bigo_fleet_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC)) $(filter-out $(SERVER_SRC) $(BIGO_RUN_SRC),$(BIGO_TAPE_SRC))
test-bigo-fleet: | $(BIN_DIR)
	mkdir -p $(BIN_DIR)/tape_test
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -ffp-contract=off -w $(INCLUDES) $(FLEET_SRC) -o $(BIN_DIR)/bigo_fleet_test $(LIBS_M)
	./$(BIN_DIR)/bigo_fleet_test > $(BIN_DIR)/bigo_fleet_test.out; s=$$?; grep -v '^\[' $(BIN_DIR)/bigo_fleet_test.out; exit $$s
regen-bigo-fleet-rules:
	scripts/gen_bigo_fleet_rules.sh
check-bigo-fleet-rules:
	scripts/gen_bigo_fleet_rules.sh /tmp/bigo_fleet_rules.regen.c
	cmp /tmp/bigo_fleet_rules.regen.c packages/simulation/bigo_fleet_rules.c

# SNUGPIT, the cozy mode (bigo_cozy.c, PARENA bigo_cozy_rules + bigo_cozy_words): what the numbers promise, days of it played, the save, that nobody can be hurt
COZY_SRC = packages/simulation/bigo_cozy_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC))
.PHONY: test-bigo-cozy regen-bigo-cozy-rules check-bigo-cozy-rules
test-bigo-cozy: | $(BIN_DIR)
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -ffp-contract=off -w $(INCLUDES) $(COZY_SRC) -o $(BIN_DIR)/bigo_cozy_test $(LIBS_M)
	./$(BIN_DIR)/bigo_cozy_test > $(BIN_DIR)/bigo_cozy_test.out; s=$$?; grep -v '^\[' $(BIN_DIR)/bigo_cozy_test.out; exit $$s
regen-bigo-cozy-rules:
	scripts/gen_bigo_cozy_rules.sh
check-bigo-cozy-rules:
	for n in rules words mind talk; do cp packages/simulation/bigo_cozy_$$n.c /tmp/bigo_cozy_$$n.was.c || exit 1; done
	scripts/gen_bigo_cozy_rules.sh
	for n in rules words mind talk; do cmp /tmp/bigo_cozy_$$n.was.c packages/simulation/bigo_cozy_$$n.c || exit 1; done

# SNUGPIT's skateboard (bigo_skate.c, PARENA bigo_skate_rules): rolling, hills, ramps, the ollie, the kickflip, every edge; and random keys. `./bin/bigo_skate_test say`. Two minutes.
SKATE_SRC = packages/simulation/bigo_skate_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC))
.PHONY: test-bigo-skate regen-bigo-skate-rules check-bigo-skate-rules
test-bigo-skate: | $(BIN_DIR)
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -ffp-contract=off -w $(INCLUDES) $(SKATE_SRC) -o $(BIN_DIR)/bigo_skate_test $(LIBS_M)
	./$(BIN_DIR)/bigo_skate_test > $(BIN_DIR)/bigo_skate_test.out; s=$$?; grep -v '^\[' $(BIN_DIR)/bigo_skate_test.out; exit $$s
regen-bigo-skate-rules:
	scripts/gen_bigo_skate_rules.sh
check-bigo-skate-rules:
	scripts/gen_bigo_skate_rules.sh /tmp/bigo_skate_rules.regen.c
	cmp /tmp/bigo_skate_rules.regen.c packages/simulation/bigo_skate_rules.c

# COZYTOWN's town (bigo_town.c; PARENA bigo_town_rules + bigo_town_words): forty towns, a hundred and twenty days each; nobody in them is written
TOWN_SRC = packages/simulation/bigo_town_test.c packages/simulation/bigo_town.c packages/simulation/bigo_town_rules.c packages/simulation/bigo_town_words.c packages/simulation/bigo_cozy_rules.c packages/simulation/citizen_avatar.c packages/simulation/citizen_avatar_rules.c
.PHONY: test-bigo-town regen-bigo-town-rules check-bigo-town-rules
test-bigo-town: | $(BIN_DIR)
	$(CC) -O1 -g -fsanitize=address,undefined -w $(INCLUDES) $(TOWN_SRC) -o $(BIN_DIR)/bigo_town_test $(LIBS_M)
	./$(BIN_DIR)/bigo_town_test
regen-bigo-town-rules:
	scripts/gen_bigo_town_rules.sh
check-bigo-town-rules:
	mkdir -p /tmp/bigo_town_regen && scripts/gen_bigo_town_rules.sh /tmp/bigo_town_regen
	for n in rules words; do cmp /tmp/bigo_town_regen/bigo_town_$$n.c packages/simulation/bigo_town_$$n.c || exit 1; done

# The islands in BIG_O's sea (bigo_isles.c, bigo_treasure.c, PARENA bigo_isle_rules): hundreds of them against the real ground and boxes; landing,
# digging, the crew, the smuggler, The Men's outpost. docs2/specs/BIGO_ISLANDS.md. `./bin/bigo_isle_test say` lists STORY's.
.PHONY: test-bigo-isles regen-bigo-isle-rules check-bigo-isle-rules
ISLE_SRC = packages/simulation/bigo_isle_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC))
test-bigo-isles: | $(BIN_DIR)
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -ffp-contract=off -w $(INCLUDES) $(ISLE_SRC) -o $(BIN_DIR)/bigo_isle_test $(LIBS_M)
	./$(BIN_DIR)/bigo_isle_test > $(BIN_DIR)/bigo_isle_test.out; s=$$?; grep -v '^\[' $(BIN_DIR)/bigo_isle_test.out; exit $$s
regen-bigo-isle-rules:
	scripts/gen_bigo_isle_rules.sh
check-bigo-isle-rules:
	scripts/gen_bigo_isle_rules.sh /tmp/bigo_isle_rules.regen.c
	cmp /tmp/bigo_isle_rules.regen.c packages/simulation/bigo_isle_rules.c

# The Men's robot dogs (bigo_hound.c, PARENA bigo_hound_rules; GOLDENBAND gquad.h): they come, find you, leap, bite, are shot, fall over, get up. Under a minute.
.PHONY: test-bigo-hounds regen-bigo-hound-rules check-bigo-hound-rules
test-bigo-hounds: | $(BIN_DIR)
	$(CC) -O2 -g -fsanitize=address,undefined -fno-sanitize=alignment -w $(INCLUDES) packages/simulation/bigo_hound_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_hound_test $(LIBS_M)
	./$(BIN_DIR)/bigo_hound_test
regen-bigo-hound-rules:
	scripts/gen_bigo_hound_rules.sh
check-bigo-hound-rules:
	scripts/gen_bigo_hound_rules.sh /tmp/bigo_hound_rules.regen.c
	cmp /tmp/bigo_hound_rules.regen.c packages/simulation/bigo_hound_rules.c

# What hatched when THE DUCK was down (bigo_raptor.c, PARENA bigo_raptor_rules): when they come, how a pack hunts, over walls and up houses, in four kinds of
# city. Under a minute.
.PHONY: test-bigo-raptors regen-bigo-raptor-rules check-bigo-raptor-rules
test-bigo-raptors: | $(BIN_DIR)
	$(CC) -O2 -g -fsanitize=address,undefined -fno-sanitize=alignment -w $(INCLUDES) packages/simulation/bigo_raptor_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_raptor_test $(LIBS_M)
	./$(BIN_DIR)/bigo_raptor_test
regen-bigo-raptor-rules:
	scripts/gen_bigo_raptor_rules.sh
check-bigo-raptor-rules:
	scripts/gen_bigo_raptor_rules.sh /tmp/bigo_raptor_rules.regen.c
	cmp /tmp/bigo_raptor_rules.regen.c packages/simulation/bigo_raptor_rules.c

# The tigersharks (bigo_shark.c, PARENA bigo_shark_rules): whose they are, how one fights on its feet, in the sea and up the beach.
.PHONY: test-bigo-shark regen-bigo-shark-rules check-bigo-shark-rules
test-bigo-shark: | $(BIN_DIR)
	$(CC) -O2 -g -fsanitize=address,undefined -fno-sanitize=alignment -w $(INCLUDES) packages/simulation/bigo_shark_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_shark_test $(LIBS_M)
	./$(BIN_DIR)/bigo_shark_test
regen-bigo-shark-rules:
	scripts/gen_bigo_shark_rules.sh
check-bigo-shark-rules:
	scripts/gen_bigo_shark_rules.sh /tmp/bigo_shark_rules.regen.c
	cmp /tmp/bigo_shark_rules.regen.c packages/simulation/bigo_shark_rules.c

# The Men as a squad (bigo_squad.c, PARENA bigo_squad_rules): who may fire, who goes round, what they throw, and that you can win (docs2/specs/BIGO_SQUADS.md)
.PHONY: test-bigo-squad regen-bigo-squad-rules check-bigo-squad-rules
test-bigo-squad: | $(BIN_DIR)
	$(CC) -O2 -g -fsanitize=address,undefined -fno-sanitize=alignment -w $(INCLUDES) packages/simulation/bigo_squad_test.c packages/simulation/cover.c packages/simulation/cover_rules.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_squad_test $(LIBS_M)
	./$(BIN_DIR)/bigo_squad_test
bigo-squad-bench: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) packages/simulation/bigo_squad_test.c packages/simulation/cover.c packages/simulation/cover_rules.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_squad_bench $(LIBS_M)
regen-bigo-squad-rules:
	scripts/gen_bigo_squad_rules.sh
check-bigo-squad-rules:
	scripts/gen_bigo_squad_rules.sh /tmp/bigo_squad_rules.regen.c
	cmp /tmp/bigo_squad_rules.regen.c packages/simulation/bigo_squad_rules.c

# The Men's helicopter (bigo_heli.c, PARENA bigo_heli_rules): it flies, never through a wall; the rings of its gun and its missiles; what brings it down (docs2/specs/BIGO_HELICOPTER.md)
.PHONY: test-bigo-heli regen-bigo-heli-rules check-bigo-heli-rules
test-bigo-heli: | $(BIN_DIR)
	$(CC) -O2 -g -fsanitize=address,undefined -fno-sanitize=alignment -w $(INCLUDES) packages/simulation/bigo_heli_test.c packages/simulation/cover.c packages/simulation/cover_rules.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_heli_test $(LIBS_M)
	./$(BIN_DIR)/bigo_heli_test
bigo-heli-bench: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) packages/simulation/bigo_heli_test.c packages/simulation/cover.c packages/simulation/cover_rules.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/bigo_heli_bench $(LIBS_M)
regen-bigo-heli-rules:
	scripts/gen_bigo_heli_rules.sh
check-bigo-heli-rules:
	scripts/gen_bigo_heli_rules.sh /tmp/bigo_heli_rules.regen.c
	cmp /tmp/bigo_heli_rules.regen.c packages/simulation/bigo_heli_rules.c

# NEWELL UNIVERSITY (packages/world/bigo_campus.c, PARENA bigo_campus_rules + bigo_campus_plans): every floor reached on foot, level ground, the box budget. Seconds.
.PHONY: test-bigo-campus regen-bigo-campus-rules
test-bigo-campus: | $(BIN_DIR)
	$(CC) -std=gnu99 -O1 -g -Wall -Wno-misleading-indentation -Wno-unused-function -fsanitize=address,undefined -Ipackages/common -Ipackages/simulation -Ipackages/world \
	  packages/world/bigo_campus_test.c $(BIGO_CITY_SRC) -o $(BIN_DIR)/bigo_campus_test $(LIBS_M)
	./$(BIN_DIR)/bigo_campus_test
regen-bigo-campus-rules:
	scripts/gen_bigo_campus_rules.sh
# and the people in it, its lifts and its counters (packages/simulation/bigo_campus_life.c, PARENA bigo_campus_folk_rules), and the students who are somebody
# (bigo_campus_minds.c, PARENA bigo_campus_mind_rules, bigo_campus_mind_words): `STUDENTS=1` does only those, `FOLLOW=<n>` prints one student's day. Three minutes.
# the lab under it, and STORY's mission there (packages/simulation/bigo_lab.c, PARENA lab_rules). Half a minute.
.PHONY: test-bigo-lab
test-bigo-lab: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) packages/simulation/bigo_lab_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC)) -o $(BIN_DIR)/bigo_lab_test $(LIBS_M)
	./$(BIN_DIR)/bigo_lab_test > $(BIN_DIR)/bigo_lab_test.out; s=$$?; grep -v '^\[' $(BIN_DIR)/bigo_lab_test.out; exit $$s
.PHONY: test-bigo-campus-life
CAMPUS_LIFE_SRC = packages/simulation/bigo_campus_life_test.c $(filter-out packages/simulation/bigo_story_play_test.c,$(STORY_PLAY_SRC))
test-bigo-campus-life: | $(BIN_DIR)
	$(CC) -O2 -g -w $(INCLUDES) $(CAMPUS_LIFE_SRC) -o $(BIN_DIR)/bigo_campus_life_test $(LIBS_M)
	./$(BIN_DIR)/bigo_campus_life_test > $(BIN_DIR)/bigo_campus_life_test.out; s=$$?; grep -v '^\[' $(BIN_DIR)/bigo_campus_life_test.out; exit $$s

# COZYTOWN's soundtrack (packages/audio/cozy_music.c; the scores, the band and the sound are PARENA's cozy_music.prn): bars, harmony, tuning, loudness, and which is played when
COZY_MUSIC_SRC = packages/audio/cozy_music.c packages/audio/cozy_music_rules.c
.PHONY: test-cozy-music regen-cozy-music check-cozy-music-rules cozy-album
test-cozy-music: | $(BIN_DIR)
	$(CC) -O2 -g -fsanitize=address,undefined -w $(INCLUDES) packages/audio/cozy_music_test.c $(COZY_MUSIC_SRC) -o $(BIN_DIR)/cozy_music_test $(LIBS_M)
	./$(BIN_DIR)/cozy_music_test
regen-cozy-music:
	scripts/gen_cozy_music.sh
check-cozy-music-rules:
	scripts/gen_cozy_music.sh /tmp/cozy_music_rules.regen.c
	cmp /tmp/cozy_music_rules.regen.c packages/audio/cozy_music_rules.c
# the seven of them as WAV files, 48 kHz, to listen to or to put under a film: make cozy-album OUT=dir
cozy-album: | $(BIN_DIR)
	$(CC) -O2 -w $(INCLUDES) packages/audio/cozy_album.c $(COZY_MUSIC_SRC) -o $(BIN_DIR)/cozy_album $(LIBS_M)
	mkdir -p $(or $(OUT),cozy_album) && ./$(BIN_DIR)/cozy_album $(or $(OUT),cozy_album)
