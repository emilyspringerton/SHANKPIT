# Weapon 7, the bow. Numbers: PARENA/stdlib/shankpit/bow_rules.prn -> packages/common/bow_rules.h
.PHONY: test-bow regen-bow-rules
regen-bow-rules:
	scripts/gen_bow_rules.sh
test-bow: | $(BIN_DIR)
	$(CC) -g -O2 -Wall $(INCLUDES) packages/simulation/bow_test.c $(filter-out apps/server/src/main.c,$(SERVER_SRC)) -o $(BIN_DIR)/bow_test $(LIBS_M)
	./$(BIN_DIR)/bow_test
