/* packages/wasm_host/wasm_aot_ops.h -- what the lines scripts/wasm_aot.py writes are made of. Included by each generated .inc, after its W. */
#if defined(__GNUC__)
#define WA static inline __attribute__((always_inline, unused))
#define WN static __attribute__((noinline, noreturn, cold, unused))
#define WU(x) __builtin_expect(!!(x), 0)
#else
#define WA static
#define WN static
#define WU(x) (x)
#endif
WN void wtrap(W *m, const char *why) { m->trap->why = why; longjmp(m->trap->back, 1); }
WA u8 *wat(W *m, u8 *M, u32 a, u32 off, u32 n) { if (WU((u64)a + off + n > m->size)) wtrap(m, "out of its memory"); return M + a + off; }
#define WL(N, C, R) WA R N##_(W *m, u8 *M, u32 a, u32 off) { C v; memcpy(&v, wat(m, M, a, off, sizeof v), sizeof v); return (R)v; }
WL(L32, u32, u32) WL(L64, u64, u64) WL(LF, f32, f32) WL(LD, f64, f64) WL(L8, u8, u32) WL(L16, uint16_t, u32) WL(L8S, s8, s32) WL(L16S, s16, s32)
#define WS(N, C, A) WA void N##_(W *m, u8 *M, u32 a, u32 off, A x) { C v = (C)x; memcpy(wat(m, M, a, off, sizeof v), &v, sizeof v); }
WS(S32, u32, u64) WS(S64, u64, u64) WS(SF, f32, f32) WS(SD, f64, f64) WS(S8, u8, u64) WS(S16, uint16_t, u64)
#define L32(a, o) L32_(m, M, a, o)
#define L64(a, o) L64_(m, M, a, o)
#define LF(a, o) LF_(m, M, a, o)
#define LD(a, o) LD_(m, M, a, o)
#define L8(a, o) L8_(m, M, a, o)
#define L16(a, o) L16_(m, M, a, o)
#define L8S(a, o) (u32)L8S_(m, M, a, o)
#define L16S(a, o) (u32)L16S_(m, M, a, o)
#define S32(a, o, v) S32_(m, M, a, o, v)
#define S64(a, o, v) S64_(m, M, a, o, v)
#define SF(a, o, v) SF_(m, M, a, o, v)
#define SD(a, o, v) SD_(m, M, a, o, v)
#define S8(a, o, v) S8_(m, M, a, o, v)
#define S16(a, o, v) S16_(m, M, a, o, v)
WA f32 wf32(u32 v) { f32 r; memcpy(&r, &v, 4); return r; }
WA f64 wf64(u64 v) { f64 r; memcpy(&r, &v, 8); return r; }
WA u32 wi32(f32 v) { u32 r; memcpy(&r, &v, 4); return r; }
WA u64 wi64(f64 v) { u64 r; memcpy(&r, &v, 8); return r; }
#define WD(n, U, S, LO) \
WA U wdivs##n(W *m, U a, U b) { if (WU(!b)) wtrap(m, "divided by zero"); if (WU(a == LO && b == (U)-1)) wtrap(m, "a division overflowed"); return (U)((S)a / (S)b); } \
WA U wdivu##n(W *m, U a, U b) { if (WU(!b)) wtrap(m, "divided by zero"); return a / b; } \
WA U wrems##n(W *m, U a, U b) { if (WU(!b)) wtrap(m, "divided by zero"); return b == (U)-1 ? 0 : (U)((S)a % (S)b); } \
WA U wremu##n(W *m, U a, U b) { if (WU(!b)) wtrap(m, "divided by zero"); return a % b; } \
WA U wrotl##n(U a, U b) { b &= n - 1; return b ? a << b | a >> (n - b) : a; } \
WA U wrotr##n(U a, U b) { b &= n - 1; return b ? a >> b | a << (n - b) : a; } \
WA U wpopcnt##n(U a) { U k = 0; for (; a; a &= a - 1) k++; return k; } \
WA U wclz##n(U a) { U k = 0; if (!a) return n; for (; !(a >> (n - 1)); a <<= 1) k++; return k; } \
WA U wctz##n(U a) { U k = 0; if (!a) return n; for (; !(a & 1); a >>= 1) k++; return k; }
WD(32, u32, s32, 0x80000000u) WD(64, u64, s64, 0x8000000000000000ull)
WA u32 wtrs(W *m, f64 v) { if (WU(!(v > -2147483649.0 && v < 2147483648.0))) wtrap(m, "a number too big for an integer"); return (u32)(s32)v; }
WA u32 wtru(W *m, f64 v) { if (WU(!(v > -1.0 && v < 4294967296.0))) wtrap(m, "a number too big for an integer"); return (u32)v; }
WA f32 wmin32(f32 a, f32 b) { return a != a || b != b ? a + b : a == b ? (signbit(a) ? a : b) : a < b ? a : b; }
WA f32 wmax32(f32 a, f32 b) { return a != a || b != b ? a + b : a == b ? (signbit(a) ? b : a) : a > b ? a : b; }
WA f64 wmin64(f64 a, f64 b) { return a != a || b != b ? a + b : a == b ? (signbit(a) ? a : b) : a < b ? a : b; }
WA f64 wmax64(f64 a, f64 b) { return a != a || b != b ? a + b : a == b ? (signbit(a) ? b : a) : a > b ? a : b; }
