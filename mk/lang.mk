# The game in the player's language (packages/ui/lang.c): PARENA ui/lang.prn (the languages, the letters), ui/glyphs.prn (more
# letters, off fonts) and shankpit/words.prn (the phrases), looked up as a line is drawn. The buttons are on the
# main menu (apps/lobby/src/main.c).
LANG_SRC := packages/ui/lang.c packages/ui/lang_rules.c packages/ui/glyphs.c packages/ui/words.c

.PHONY: test-lang lang-missing regen-lang
test-lang: | $(BIN_DIR)
	$(CC) -std=gnu99 -g -O1 -Wall -Wextra -fsanitize=address,undefined -Ipackages/simulation packages/ui/lang_test.c $(LANG_SRC) -o $(BIN_DIR)/lang_test
	./$(BIN_DIR)/lang_test
# what BIG_O and its menus say that words.prn does not have: a list to work from, not a failure
lang-missing: | $(BIN_DIR)
	$(CC) -std=gnu99 -O1 -Ipackages/simulation packages/ui/lang_test.c $(LANG_SRC) -o $(BIN_DIR)/lang_test
	python3 scripts/lang_strings.py | ./$(BIN_DIR)/lang_test --missing
regen-lang:
	scripts/gen_lang.sh
