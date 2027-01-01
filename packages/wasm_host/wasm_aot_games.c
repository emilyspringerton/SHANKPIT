/* packages/wasm_host/wasm_aot_games.c -- the translations that ship: every game with a cabinet in the city's arcade. wasm_aot.h. */
#include "wasm_aot.h"
extern const wh_aot_module wh_aot_brawlpit, wh_aot_shankpit460, wh_aot_bedrockracers, wh_aot_gf_arcade;
void wh_aot_games(void) {
    wh_aot_register(&wh_aot_brawlpit);
    wh_aot_register(&wh_aot_shankpit460);
    wh_aot_register(&wh_aot_bedrockracers);
    wh_aot_register(&wh_aot_gf_arcade);
}
