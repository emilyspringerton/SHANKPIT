#!/usr/bin/env python3
"""scripts/wasm_aot.py -- a level module (.wasm) translated to C ahead of time, so it runs at the speed of the rest of the game.

    scripts/wasm_aot.py <module.wasm> <symbol> <out.inc>      make arcade-aot

Why: the cabinets in the city's arcade play whole 3D games, each drawing its own 640x360 picture. Interpreted (wasm3) a frame of them is
40-77 ms on a 2-core box; translated it is a few. The .wasm stays what it was: the asset that ships, the contract, and what a dev box
recompiles. packages/wasm_host/wasm_host.c runs the translation only when the module's bytes are the very ones it was made from (length
and FNV-1a), and anything else through the interpreter, so a translation can be stale and never wrong.

STOPGAP, like wasm3 (third_party/wasm3/VENDORED.md): core deps are PARENA-first. What this should become is PARENA's C emitter taking these
engines directly (it has no load32/store32 and no typed let yet), or the PARENA-native wasm runtime (EMILY/BACKLOG.md PARENA-WASM-INTERP).

What it takes: one memory that does not grow, no tables, globals, 32-bit and 64-bit numbers: what PARENA/scripts/build_level_wasm.sh makes.
An opcode it does not know stops it. What it keeps of wasm: every load and store is checked against the memory, and division by zero, a
float too big for an int and `unreachable` trap, as the interpreter's do.
"""
import struct, sys

T = {0x7F: 'i32', 0x7E: 'i64', 0x7D: 'f32', 0x7C: 'f64'}
CT = {'i32': 'u32', 'i64': 'u64', 'f32': 'f32', 'f64': 'f64'}

class R:
    def __init__(s, b, p=0): s.b, s.p = b, p
    def u8(s): s.p += 1; return s.b[s.p - 1]
    def leb(s):
        r = sh = 0
        while True:
            c = s.u8(); r |= (c & 127) << sh; sh += 7
            if c < 128: return r
    def sleb(s, bits):
        r = sh = 0
        while True:
            c = s.u8(); r |= (c & 127) << sh; sh += 7
            if c < 128: break
        if c & 64: r -= 1 << sh
        return r & ((1 << bits) - 1)
    def name(s): n = s.leb(); s.p += n; return s.b[s.p - n:s.p].decode()

def die(m): sys.exit('wasm_aot: ' + m)
def sig_text(t): L = {'i32': 'i', 'i64': 'I', 'f32': 'f', 'f64': 'F'}; return (L[t[1][0]] if t[1] else 'v') + '(' + ''.join(L[a] for a in t[0]) + ')'

def fconst(bits, wide):
    v = struct.unpack('<d' if wide else '<f', struct.pack('<Q' if wide else '<I', bits))[0]
    if v != v or v in (float('inf'), float('-inf')): return ('wf64(0x%xull)' if wide else 'wf32(0x%xu)') % bits
    if v == int(v) and abs(v) < 1e6 and not (v == 0 and bits): s = '%d.0' % int(v)
    else: s = float(v).hex().replace('0000000p', 'p') if not wide else float(v).hex()
    s = s if wide else s + 'f'
    return '(%s)' % s if s[0] == '-' else s

# op: (format, argument type(s), result); reads memory / can trap handled apart
B = {}
def b(op, f, a, r): B[op] = (f, a, r)
for base, t, s in ((0x46, 'i32', 's32'), (0x51, 'i64', 's64')):
    for k, (o, sg) in enumerate((('==', 0), ('!=', 0), ('<', 1), ('<', 0), ('>', 1), ('>', 0), ('<=', 1), ('<=', 0), ('>=', 1), ('>=', 0))):
        b(base + k, ('(u32)((%s)({0})%s(%s)({1}))' % (s, o, s)) if sg else '(u32)({0}%s{1})' % o, (t, t), 'i32')
b(0x45, '(u32)!{0}', ('i32',), 'i32'); b(0x50, '(u32)!{0}', ('i64',), 'i32')
for base, t in ((0x5B, 'f32'), (0x61, 'f64')):
    for k, o in enumerate(('==', '!=', '<', '>', '<=', '>=')): b(base + k, '(u32)({0}%s{1})' % o, (t, t), 'i32')
for base, t, s, n in ((0x67, 'i32', 's32', 31), (0x79, 'i64', 's64', 63)):
    w = t[1:]
    for k, f in enumerate(('clz', 'ctz', 'popcnt')): b(base + k, 'w%s%s({0})' % (f, w), (t,), t)
    for k, o in enumerate('+-*'): b(base + 3 + k, '({0}%s{1})' % o, (t, t), t)
    for k, f in enumerate(('divs', 'divu', 'rems', 'remu')): b(base + 6 + k, 'w%s%s(m,{0},{1})' % (f, w), (t, t), t)
    for k, o in enumerate('&|^'): b(base + 10 + k, '({0}%s{1})' % o, (t, t), t)
    b(base + 13, '({0}<<({1}&%d))' % n, (t, t), t); b(base + 14, '(%s)((%s)({0})>>({1}&%d))' % (CT[t], s, n), (t, t), t); b(base + 15, '({0}>>({1}&%d))' % n, (t, t), t)
    b(base + 16, 'wrotl%s({0},{1})' % w, (t, t), t); b(base + 17, 'wrotr%s({0},{1})' % w, (t, t), t)
for base, t, x in ((0x8B, 'f32', 'f'), (0x99, 'f64', '')):
    for k, f in enumerate(('fabs%s({0})', '(-{0})', 'ceil%s({0})', 'floor%s({0})', 'trunc%s({0})', 'rint%s({0})', 'sqrt%s({0})')): b(base + k, f % x if '%' in f else f, (t,), t)
    for k, o in enumerate('+-*/'): b(base + 7 + k, '({0}%s{1})' % o, (t, t), t)
    b(base + 11, 'wmin%s({0},{1})' % t[1:], (t, t), t); b(base + 12, 'wmax%s({0},{1})' % t[1:], (t, t), t); b(base + 13, 'copysign%s({0},{1})' % x, (t, t), t)
b(0xA7, '(u32)({0})', ('i64',), 'i32')
for op, f, a, r in ((0xA8, 'wtrs', 'f32', 'i32'), (0xA9, 'wtru', 'f32', 'i32'), (0xAA, 'wtrs', 'f64', 'i32'), (0xAB, 'wtru', 'f64', 'i32')): b(op, f + '(m,{0})', (a,), r)
b(0xAC, '(u64)(s64)(s32)({0})', ('i32',), 'i64'); b(0xAD, '(u64)({0})', ('i32',), 'i64')
b(0xB2, '(f32)(s32)({0})', ('i32',), 'f32'); b(0xB3, '(f32)({0})', ('i32',), 'f32'); b(0xB4, '(f32)(s64)({0})', ('i64',), 'f32'); b(0xB5, '(f32)({0})', ('i64',), 'f32'); b(0xB6, '(f32)({0})', ('f64',), 'f32')
b(0xB7, '(f64)(s32)({0})', ('i32',), 'f64'); b(0xB8, '(f64)({0})', ('i32',), 'f64'); b(0xB9, '(f64)(s64)({0})', ('i64',), 'f64'); b(0xBA, '(f64)({0})', ('i64',), 'f64'); b(0xBB, '(f64)({0})', ('f32',), 'f64')
b(0xBC, 'wi32({0})', ('f32',), 'i32'); b(0xBD, 'wi64({0})', ('f64',), 'i64'); b(0xBE, 'wf32({0})', ('i32',), 'f32'); b(0xBF, 'wf64({0})', ('i64',), 'f64')
b(0xC0, '(u32)(s32)(s8)({0})', ('i32',), 'i32'); b(0xC1, '(u32)(s32)(s16)({0})', ('i32',), 'i32')
b(0xC2, '(u64)(s64)(s8)({0})', ('i64',), 'i64'); b(0xC3, '(u64)(s64)(s16)({0})', ('i64',), 'i64'); b(0xC4, '(u64)(s64)(s32)({0})', ('i64',), 'i64')
LOADS = {0x28: ('L32', 'i32'), 0x29: ('L64', 'i64'), 0x2A: ('LF', 'f32'), 0x2B: ('LD', 'f64'), 0x2C: ('L8S', 'i32'), 0x2D: ('L8', 'i32'), 0x2E: ('L16S', 'i32'), 0x2F: ('L16', 'i32'),
         0x30: ('(u64)(s64)(s32)L8S', 'i64'), 0x31: ('(u64)L8', 'i64'), 0x32: ('(u64)(s64)(s32)L16S', 'i64'), 0x33: ('(u64)L16', 'i64'), 0x34: ('(u64)(s64)(s32)L32', 'i64'), 0x35: ('(u64)L32', 'i64')}
STORES = {0x36: 'S32', 0x37: 'S64', 0x38: 'SF', 0x39: 'SD', 0x3A: 'S8', 0x3B: 'S16', 0x3C: 'S8', 0x3D: 'S16', 0x3E: 'S32'}

class V:      # a value not worked out yet: its C, its type, the locals and the kind of state it reads
    __slots__ = ('e', 't', 'loc', 'mem', 'glob', 'n')
    def __init__(s, e, t, loc=frozenset(), mem=False, glob=False, n=1): s.e, s.t, s.loc, s.mem, s.glob, s.n = e, t, loc, mem, glob, n

class Fn:
    def __init__(s, M, idx, ty, body):
        s.M, s.idx, s.ty, s.r = M, idx, ty, R(body); s.out = []; s.st = []; s.ntmp = {k: 0 for k in CT}; s.lab = 0
        s.lt = list(ty[0]); s.ln = ['p%d' % i for i in range(len(ty[0]))]
        for _ in range(s.r.leb()):
            n, t = s.r.leb(), T[s.r.u8()]; s.ln += ['l%d' % (len(s.ln) + i) for i in range(n)]; s.lt += [t] * n
    def o(s, x): s.out.append(x)
    def tmp(s, t): s.ntmp[t] += 1; return {'i32': 'i', 'i64': 'j', 'f32': 'f', 'f64': 'd'}[t] + str(s.ntmp[t])
    def fix(s, v):
        if v.n == 0 and not v.loc and not v.glob: return
        n = s.tmp(v.t); s.o('%s=%s;' % (n, v.e)); v.e, v.loc, v.mem, v.glob, v.n = n, frozenset(), False, False, 0
    def settle(s, want):
        for v in s.st:
            if want(v): s.fix(v)
    def all_(s): s.settle(lambda v: v.n > 0 or v.loc)
    def push(s, v):
        s.st.append(v)
        if v.n > 24 or len(v.e) > 300: s.fix(v)
    def lit(s, e, t): s.st.append(V(e, t, n=0))
    def pop(s): return s.st.pop()
    def join(s, f, a, t, mem=False, trap=False):
        v = V(f.format(*[x.e for x in a]), t, frozenset().union(*[x.loc for x in a]) if a else frozenset(), mem or any(x.mem for x in a), any(x.glob for x in a), 1 + sum(x.n for x in a)); s.push(v)
    def func(s):
        M = s.M; ctl = [dict(k='func', lab=0, h=0, res=s.ty[1], rv='ret', used=False, tgt=False)]; dead = 0
        def br(d):
            c = ctl[-1 - d]; x = ''
            if c['k'] == 'func': return 'return %s;' % s.st[-1].e if c['res'] else 'return;'
            if c['k'] != 'loop' and c['res']: x = '%s=%s;' % (c['rv'], s.st[-1].e)
            c['tgt'] = True; return '%sgoto L%d;' % (x, c['lab'])
        r = s.r
        while r.p < len(r.b):
            op = r.u8()
            if dead:      # nothing gets here: read past it
                if op in (2, 3, 4): r.sleb(33); dead += 1; continue
                if op == 0x0B:
                    dead -= 1
                    if dead: continue
                elif op == 5 and dead == 1: dead = 0
                else:
                    if op in (0x0C, 0x0D, 0x10, 0x20, 0x21, 0x22, 0x23, 0x24, 0x3F, 0x40): r.leb()
                    elif op in (0x41, 0x42): r.sleb(64)
                    elif op == 0x43: r.p += 4
                    elif op == 0x44: r.p += 8
                    elif op in LOADS or op in STORES: r.leb(); r.leb()
                    elif op == 0x0E:
                        for _ in range(r.leb() + 1): r.leb()
                    elif op in (0xFC, 0x11): die('opcode %#x' % op)
                    continue
                c = ctl[-1]; was_dead = True
            else: was_dead = False
            if op in (2, 3, 4):
                bt = r.sleb(33); res = () if bt == (0x40 | (-128 & ((1 << 33) - 1))) else None
                if res is None:
                    k = bt & 127
                    if k not in T: die('a block with parameters')
                    res = (T[k],)
                cond = s.pop() if op == 4 else None
                s.all_(); s.lab += 1
                ctl.append(dict(k={2: 'block', 3: 'loop', 4: 'if'}[op], lab=s.lab, h=len(s.st), res=res, rv=s.tmp(res[0]) if res else None, tgt=False))
                if op == 3: s.o('L%d:;' % s.lab)
                if op == 4: s.o('if(%s){' % cond.e)
            elif op == 5:
                c = ctl[-1]
                if not was_dead and c['res']: s.o('%s=%s;' % (c['rv'], s.pop().e))
                del s.st[c['h']:]; s.o('}else{')
            elif op == 0x0B:
                c = ctl.pop()
                if c['k'] == 'func':
                    if not was_dead and c['res']: s.o('return %s;' % s.pop().e)
                    break
                if c['k'] == 'if': 
                    if not was_dead and c['res']: s.o('%s=%s;' % (c['rv'], s.pop().e))
                    s.all_(); s.o('}')
                elif c['k'] == 'loop':
                    if was_dead: del s.st[c['h']:]
                    if c['res'] and was_dead: s.lit('0', c['res'][0])
                    continue
                elif not was_dead:
                    if c['res']: s.o('%s=%s;' % (c['rv'], s.pop().e))
                    s.all_()
                del s.st[c['h']:]
                if c['k'] == 'if' or c['tgt']: s.o('L%d:;' % c['lab'])
                if c['res']: s.lit(c['rv'], c['res'][0])
            elif op == 0x0C: s.o(br(r.leb())); dead = 1
            elif op == 0x0D: c = s.pop(); s.all_(); s.o('if(%s){%s}' % (c.e, br(r.leb())))
            elif op == 0x0E:
                n = [r.leb() for _ in range(r.leb())]; d = r.leb(); c = s.pop(); s.all_(); by = {}
                for k, t in enumerate(n):
                    if t != d: by.setdefault(t, []).append(k)
                s.o('switch(%s){%sdefault:%s}' % (c.e, ''.join(''.join('case %d:' % k for k in ks) + br(t) for t, ks in by.items()), br(d))); dead = 1
            elif op == 0x0F: s.o('return %s;' % s.pop().e if s.ty[1] else 'return;'); dead = 1
            elif op == 0x00: s.o('wtrap(m,"unreachable");'); dead = 1
            elif op == 0x01: pass
            elif op == 0x10:
                k = r.leb(); ty = M.fty[k]; a = [s.pop() for _ in ty[0]][::-1]
                s.settle(lambda v: v.mem or v.glob or 'm,' in v.e)
                if k < M.nimp:
                    call = '{s32 a[]={%s};%sm->imp[%d].fn(m->imp[%d].user,a);}' % (','.join('(s32)(%s)' % x.e for x in a) or '0', '%s', k, k)
                    if ty[1]: n = s.tmp('i32'); s.o(call % (n + '=(u32)')); s.lit(n, 'i32')
                    else: s.o(call % '(void)')
                else:
                    call = 'F%d(%s)' % (k, ','.join(['m'] + [x.e for x in a]))
                    if ty[1]: n = s.tmp(ty[1][0]); s.o('%s=%s;' % (n, call)); s.lit(n, ty[1][0])
                    else: s.o(call + ';')
            elif op == 0x1A:
                v = s.pop()
                if 'm,' in v.e: s.o('(void)(%s);' % v.e)
            elif op == 0x1B:
                c, y, x = s.pop(), s.pop(), s.pop(); s.join('({2}?{0}:{1})' , [x, y, c], x.t)
            elif op == 0x20: k = r.leb(); s.st.append(V(s.ln[k], s.lt[k], frozenset((k,)), n=0))
            elif op in (0x21, 0x22):
                k = r.leb(); v = s.pop()
                s.settle(lambda w: k in w.loc)
                if v.e != s.ln[k]: s.o('%s=%s;' % (s.ln[k], v.e))
                if op == 0x22: s.st.append(V(s.ln[k], s.lt[k], frozenset((k,)), n=0))
            elif op == 0x23: k = r.leb(); s.st.append(V('m->g%d' % k, M.globs[k][0], glob=True))
            elif op == 0x24: k = r.leb(); v = s.pop(); s.settle(lambda w: w.glob); s.o('m->g%d=%s;' % (k, v.e))
            elif op in LOADS: r.leb(); off = r.leb(); a = s.pop(); f, t = LOADS[op]; s.join('%s({0},%d)' % (f, off), [a], t, mem=True)
            elif op in STORES:
                r.leb(); off = r.leb(); v, a = s.pop(), s.pop(); s.settle(lambda w: w.mem)
                s.o('%s(%s,%d,%s);' % (STORES[op], a.e, off, v.e))
            elif op == 0x3F: r.leb(); s.lit('(m->size>>16)', 'i32')
            elif op == 0x41: v = r.sleb(32); s.lit('%du' % v if v < 1 << 24 else '0x%xu' % v, 'i32')
            elif op == 0x42: s.lit('0x%xull' % r.sleb(64), 'i64')
            elif op == 0x43: s.lit(fconst(struct.unpack_from('<I', r.b, r.p)[0], False), 'f32'); r.p += 4
            elif op == 0x44: s.lit(fconst(struct.unpack_from('<Q', r.b, r.p)[0], True), 'f64'); r.p += 8
            elif op in B:
                f, at, t = B[op]; a = [s.pop() for _ in at][::-1]; s.join(f, a, t)
            else: die('function %d: opcode %#x is not one this knows' % (s.idx, op))
        head = '%s{u8*const M=m->mem;' % M.proto(s.idx)
        loc = {}
        for k in range(len(s.ty[0]), len(s.ln)): loc.setdefault(s.lt[k], []).append(s.ln[k] + '=0')
        for t, n in s.ntmp.items(): loc.setdefault(t, []).extend({'i32': 'i', 'i64': 'j', 'f32': 'f', 'f64': 'd'}[t] + str(i + 1) + '=0' for i in range(n))
        decl = ''.join('%s %s;' % (CT[t], ','.join(v)) for t, v in loc.items() if v)
        return head + decl + '(void)M;\n' + '\n'.join(s.out) + '\n}\n'

class Mod:
    def __init__(M, b):
        M.b = b; r = R(b, 8); types = []; M.fty = []; M.nimp = 0; M.imps = []; M.globs = []; M.exps = []; M.data = []; M.pages = 0; bodies = []; fidx = []
        if b[:8] != b'\0asm\1\0\0\0': die('not a wasm module')
        while r.p < len(b):
            i, n = r.u8(), r.leb(); end = r.p + n
            if i == 1:
                for _ in range(r.leb()): r.u8(); a = tuple(T[r.u8()] for _ in range(r.leb())); types.append((a, tuple(T[r.u8()] for _ in range(r.leb()))))
            elif i == 2:
                for _ in range(r.leb()):
                    mod, f, k = r.name(), r.name(), r.u8()
                    if k: die('imports something that is not a function')
                    t = types[r.leb()]; M.imps.append((mod, f, t)); M.fty.append(t); M.nimp += 1
                    if any(a != 'i32' for a in t[0] + t[1]): die('import %s is not all i32' % f)
            elif i == 3: M.fty += [types[r.leb()] for _ in range(r.leb())]
            elif i == 5:
                r.leb(); fl = r.u8(); M.pages = r.leb(); mx = r.leb() if fl & 1 else None
                if mx != M.pages: die('its memory grows')
            elif i == 6:
                for _ in range(r.leb()):
                    t = T[r.u8()]; r.u8(); op = r.u8()
                    if op not in (0x41, 0x42): die('a global that is not an integer constant')
                    M.globs.append((t, r.sleb(32 if op == 0x41 else 64))); r.u8()
            elif i == 7:
                for _ in range(r.leb()): M.exps.append((r.name(), r.u8(), r.leb()))
            elif i == 8: die('it has a start function')
            elif i == 9: die('it has a table')
            elif i == 10:
                for _ in range(r.leb()): n2 = r.leb(); bodies.append(b[r.p:r.p + n2]); r.p += n2
            elif i == 11:
                for _ in range(r.leb()):
                    if r.leb(): die('a data segment that is not plain')
                    if r.u8() != 0x41: die('a data segment at no constant')
                    at = r.sleb(32); r.u8(); n2 = r.leb(); M.data.append((at, r.p, n2)); r.p += n2
                    if at + n2 > M.pages << 16: die('data outside its memory')
            r.p = end
        M.bodies = bodies
    def proto(M, k): a, r = M.fty[k]; return 'static %s F%d(%s)' % (CT[r[0]] if r else 'void', k, ','.join(['W*m'] + ['%s p%d' % (CT[t], i) for i, t in enumerate(a)]))

def main():
    if len(sys.argv) != 4: die('usage: wasm_aot.py <module.wasm> <symbol> <out.inc>')
    b = open(sys.argv[1], 'rb').read(); M = Mod(b); sym = sys.argv[2]; h = 0xcbf29ce484222325
    for c in b: h = ((h ^ c) * 0x100000001b3) & 0xffffffffffffffff
    o = ['/* GENERATED by scripts/wasm_aot.py from %s. Do not edit: make arcade-aot */\n' % sys.argv[1].split('shankpit/')[-1],
         'typedef struct{u8*mem;u32 size;const wh_import*imp;wh_aot_trap*trap;%s}W;\n#include "../wasm_aot_ops.h"\n' % ''.join('%s g%d;' % (CT[t], i) for i, (t, _) in enumerate(M.globs))]
    n = M.nimp; o += [M.proto(k) + ';\n' for k in range(n, len(M.fty))]; o += [Fn(M, n + i, M.fty[n + i], x).func() for i, x in enumerate(M.bodies)]
    ex = [(nm, k) for nm, kind, k in M.exps if kind == 0 and k >= n and all(t == 'i32' for t in M.fty[k][0] + M.fty[k][1])]
    for nm, k in ex:
        call = 'F%d(%s)' % (k, ','.join(['(W*)w'] + ['(u32)a[%d]' % i for i in range(len(M.fty[k][0]))])); o.append('static s32 X%d(void*w,const s32*a){(void)a;%s}\n' % (k, 'return (s32)%s;' % call if M.fty[k][1] else call + ';return 0;'))
    o.append('static const wh_aot_export EX[]={%s{0,0,0}};\n' % ''.join('{"%s","%s",X%d},\n' % (nm, sig_text(M.fty[k]), k) for nm, k in ex))
    o.append('static const wh_aot_data DA[]={%s{0,0,0}};\n' % ''.join('{%du,%du,%du},' % d for d in M.data))
    o.append('static const wh_aot_need IM[]={%s{0,0,0}};\n' % ''.join('{"%s","%s","%s"},' % (a, f, sig_text(t)) for a, f, t in M.imps))
    o.append('static void*NEW(u8*mem,u32 size,const wh_import*imp,wh_aot_trap*trap){W*m=(W*)calloc(1,sizeof*m);if(m){m->mem=mem;m->size=size;m->imp=imp;m->trap=trap;%s}return m;}\n' % ''.join('m->g%d=%du;' % (i, v) if t == 'i32' else 'm->g%d=%dull;' % (i, v) for i, (t, v) in enumerate(M.globs)))
    o.append('const wh_aot_module %s={"%s",0x%016xull,%du,%du,EX,DA,IM,%d,NEW};\n' % (sym, sym, h, len(b), M.pages << 16, n))
    open(sys.argv[3], 'w').write(''.join(o)); print('%s: %d functions, %d bytes of wasm -> %d of C' % (sym, len(M.bodies), len(b), sum(map(len, o))))
main()
