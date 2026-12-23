# The katana as a sword (packages/simulation/sword.h, sword_pose.h). Rules: PARENA stdlib/shankpit/sword_rules.prn.
.PHONY: test-sword regen-sword-rules
test-sword: | $(BIN_DIR)
	$(CC) -std=gnu99 -g -O1 -fsanitize=address,undefined -Wall -Wno-unused-function -Ipackages/common -Ipackages/simulation -Ipackages/world \
	  packages/simulation/sword_test.c packages/simulation/sword_rules.c packages/simulation/sword_legend_rules.c packages/simulation/shield_regen_rules.c packages/world/terrain.c -o $(BIN_DIR)/sword_test $(LIBS_M)
	./$(BIN_DIR)/sword_test
regen-sword-rules:
	scripts/gen_sword_rules.sh
# ...in the game it is played in: The Men's swordsmen, zombies, the combo and the swing timer, through the real local_update
.PHONY: test-sword-world
test-sword-world: | $(BIN_DIR)
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -w $(INCLUDES) packages/simulation/sword_world_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) \
	  $(filter-out $(SERVER_SRC),$(BIGO_RUN_SRC) $(BIGO_CITY_SRC) $(GROOVE_RULES)) -o $(BIN_DIR)/sword_world_test $(LIBS_M)
	./$(BIN_DIR)/sword_world_test
