# The LAB terminal (packages/labterm): a shell on a PTY inside the game, drawn by PARENA's nk_term
# (apps/netkit/nkterm.wasm, wasm3). Its sources are in the main Makefile's LOBBY_SRC.
#   make test-labterm    real /bin/sh, vim and make driven through the PARENA terminal; screen + files asserted
#   make test-labbox     the sandbox CLI (tools/labbox/labbox): a worktree, a second server, status, stop
.PHONY: test-labterm test-labbox

# (WASM3_OBJS comes from mk/t0_level.mk, read after this file: built from the recipe, where it is already defined)
test-labterm:
	@mkdir -p $(T0_BIN)
	@$(MAKE) -s $(WASM3_OBJS)
	$(CC) $(STRICT_CFLAGS) -O1 -g -fsanitize=address,undefined -Ipackages/world packages/labterm/labterm_test.c \
		packages/labterm/labterm.c packages/wasm_host/wasm_host.c packages/wasm_host/wasm_surface_gen.c \
		packages/world/parena_runtime.c $(WASM3_OBJS) -o $(T0_BIN)/labterm_test -lm
	./$(T0_BIN)/labterm_test
