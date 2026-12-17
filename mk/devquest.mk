# DEVQUEST -- the quest log that teaches the engine (packages/devquest/, quests/, docs/DEVQUEST_API.md).
# bin/devquest is the CLI humans and agents use: list / next / show / new / check / board, all with --json.
DEVQUEST_SRC := packages/devquest/devquest.c packages/reflux/reflux_runtime.c

$(BIN_DIR)/devquest: tools/devquest/main.c $(DEVQUEST_SRC) packages/devquest/devquest.h | $(BIN_DIR)
	$(CC) -std=c99 -O2 -Wall -Wextra -D_POSIX_C_SOURCE=200809L tools/devquest/main.c $(DEVQUEST_SRC) -o $@

.PHONY: devquest test-devquest test-quest-zombie-hunger
devquest: $(BIN_DIR)/devquest

# The engine headless: parse, unlock chains, REFLUX completion, publish-by-rescan, the record, points.
test-devquest: | $(BIN_DIR)
	$(CC) -std=c99 -g -O1 -fsanitize=address,undefined -Wall -Wextra -D_POSIX_C_SOURCE=200809L \
	  packages/devquest/devquest_test.c $(DEVQUEST_SRC) -o $(BIN_DIR)/devquest_test
	./$(BIN_DIR)/devquest_test

# Quest bigo.110 (a BUG quest): fails until zombies stop losing their appetite when they see you.
test-quest-zombie-hunger: | $(BIN_DIR)
	$(CC) -std=gnu99 -O1 -Wall $(INCLUDES) packages/simulation/zombie_hunger_quest_test.c \
	  packages/simulation/zombie_values.c packages/simulation/ai_brain_rules.c -o $(BIN_DIR)/zombie_hunger_quest_test $(LIBS_M)
	./$(BIN_DIR)/zombie_hunger_quest_test

# Quest bigo.100 (Tutorial 1, a FEATURE quest): fails until zombies hear gunshots.
# Walkthrough: BIG_O/docs/tutorials/01_ZOMBIES_HEAR_GUNSHOTS.md
.PHONY: test-quest-zombies-hear
test-quest-zombies-hear: $(WAI_ASAN_OBJS) | $(BIN_DIR)
	$(CC) $(WAI_ASAN_FLAGS) packages/simulation/zombies_hear_quest_test.c $(WAI_ASAN_OBJS) \
	  -o $(BIN_DIR)/zombies_hear_quest_test $(LIBS_M)
	./$(BIN_DIR)/zombies_hear_quest_test
