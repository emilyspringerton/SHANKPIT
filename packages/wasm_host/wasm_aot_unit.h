/* packages/wasm_host/wasm_aot_unit.h -- the top of a unit that holds one translated module (wasm_aot_<game>.c). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "wasm_aot.h"
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#pragma clang diagnostic ignored "-Wunused"
#pragma clang diagnostic ignored "-Wparentheses-equality"
#elif defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-label"
#pragma GCC diagnostic ignored "-Wparentheses"
#pragma GCC optimize("fp-contract=off")
#endif
typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64; typedef float f32; typedef double f64;
