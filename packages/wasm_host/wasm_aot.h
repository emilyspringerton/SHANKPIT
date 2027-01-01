/* packages/wasm_host/wasm_aot.h -- level modules translated to C ahead of time (scripts/wasm_aot.py), and how wasm_host.c is told of them.
 *
 * The cabinets in the city's arcade play whole 3D games; interpreted they are slide shows. A translation is used only for the very bytes it
 * was made from (length and FNV-1a), behind the same wh_* calls: a module nobody translated, or one a dev box has just recompiled, goes
 * through the interpreter as before. STOPGAP, as wasm_host.h says of the interpreter; the notes are at the top of scripts/wasm_aot.py. */
#ifndef SHANKPIT_WASM_AOT_H
#define SHANKPIT_WASM_AOT_H
#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>
#include "wasm_host.h"

typedef struct { jmp_buf back; const char *why; } wh_aot_trap;
typedef struct { const char *name, *sig; int32_t (*fn)(void *w, const int32_t *args); } wh_aot_export;
typedef struct { uint32_t at, from, n; } wh_aot_data;      /* n bytes of the module's file at `from` go to `at` in its memory */
typedef struct { const char *module, *field, *sig; } wh_aot_need;
typedef struct {
    const char *name;
    uint64_t fnv;
    uint32_t len, mem;                                     /* the module's length, and its memory's */
    const wh_aot_export *exports;                          /* to a NULL name */
    const wh_aot_data *data;                               /* to an n of 0 */
    const wh_aot_need *needs; int n_needs;                 /* its imports, in order */
    void *(*make)(uint8_t *mem, uint32_t size, const wh_import *imports, wh_aot_trap *trap);
} wh_aot_module;

void wh_aot_register(const wh_aot_module *m);              /* wasm_host.c; the same one twice is once */
int  wh_is_translated(const wh_instance *inst);            /* 1: this instance runs as C */
void wh_aot_games(void);                                   /* wasm_aot_games.c: registers the ones that ship */
#endif
