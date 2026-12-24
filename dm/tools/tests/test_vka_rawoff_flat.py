"""vka_spv_rawoff_flat (dm/gfx/vk_android/vka_spv_bcast.c): Ryujinx's 8-param LoadRawOff helper
(h0_lo, h0_hi, split, h1_lo, h1_hi, split_lo, r1, offset) flattened into one branchless block that
reads the sink at gmem_map entry 0 words 6..7 for out-of-bounds reads. Mode 1 must equal the
original helper for every case: both entries, in0/in1/both and their boundaries, OOB/sink, unaligned
addresses and 32-bit carries into the high word. Mode 2 is the documented single-entry (h0) path.
A small SPIR-V interpreter runs the original and flattened helpers over synthetic edge cases.
Built with the host's C compiler; spirv-val checks are skipped without SPIRV-Tools."""
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SRC = REPO / 'dm/gfx/vk_android/vka_spv_bcast.c'
sys.path.insert(0, str(REPO / 'dm/gfx/tools'))
import vk_android_spv as spv  # noqa: E402

MAIN = r'''
#include "vka_spvpatch.h"
#include <stdio.h>
#include <stdlib.h>
int main(int c, char **v) {
    FILE *f = fopen(v[2], "rb"); if (!f) return 2;
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    uint32_t *w = malloc(n ? (size_t)n : 1); if (!w) return 2;
    if (fread(w, 1, (size_t)n, f) != (size_t)n) return 2;
    fclose(f);
    size_t on = 0; int fns = 0; char err[256] = "";
    uint32_t *o = vka_spv_rawoff_flat(w, n / 4, atoi(v[1]), &on, &fns, err, sizeof err);
    free(w);
    if (!o) { fprintf(stderr, "%s", err); return 3; }
    f = fopen(v[3], "wb"); if (!f) return 4;
    if (fwrite(o, 4, on, f) != on) return 4;
    fclose(f); free(o);
    printf("%d\n", fns); return 0;
}
'''


def ins(op, *a): return [(len(a) + 1) << 16 | op, *a]


def lit(s):
    b = s.encode() + b'\0'
    b += b'\0' * (-len(b) % 4)
    return list(struct.unpack(f'<{len(b) // 4}I', b))


def module():
    """A compute module shaped as the translator's: dmsh_raw_find indexes the pool table at Uniform
    variable fp_s4, and an 8-param helper has the original LoadRawOff two-entry shape."""
    void, fn_void, i32, u32, u64, boolean, v2u, f32 = 1, 2, 3, 4, 5, 6, 7, 8
    arr, st, pstruct, pu32, ppu32, fn_i8, fn_ii, fn_f32 = 9, 10, 11, 12, 13, 14, 15, 16
    c_i0, c_i4, c_u0 = 17, 18, 19
    fp_s4 = 20
    main, rawf, helper = 21, 22, 23
    rf_a, rf_b, rf_l, rf_ac, rf_ld, rf_bc = 24, 25, 26, 27, 28, 29
    p_h0lo, p_h0hi, p_sp, p_h1lo, p_h1hi, p_slo, p_r1, p_off = range(30, 38)
    L0, Lthen, Lelse = 38, 39, 40
    end_i, end_u, off_u1, sp_u, in0, slo_u, ge1, r1_u, le1, in1, ok = range(41, 52)
    lo, hi, lo_u, hi_u, v2, b64, off_u2, o64, addr, ptr, val, ret = range(52, 64)
    ml = 64
    w = ins(17, 1) + ins(17, 11) + ins(17, 5347)
    w += ins(10, *lit('SPV_KHR_physical_storage_buffer'))
    w += ins(14, 5348, 1)  # PhysicalStorageBuffer64, GLSL450
    w += ins(15, 5, main, *lit('main'))
    w += ins(16, main, 17, 1, 1, 1)
    w += ins(5, rawf, *lit('dmsh_raw_find'))
    w += ins(71, arr, 6, 4) + ins(71, st, 3) + ins(72, st, 0, 35, 0)  # ArrayStride, BufferBlock, Offset
    w += ins(71, fp_s4, 34, 0) + ins(71, fp_s4, 33, 0)  # DescriptorSet, Binding
    w += ins(19, void) + ins(33, fn_void, void)
    w += ins(21, i32, 32, 1) + ins(21, u32, 32, 0) + ins(21, u64, 64, 0) + ins(20, boolean)
    w += ins(23, v2u, u32, 2) + ins(22, f32, 32)
    w += ins(29, arr, u32) + ins(30, st, arr)
    w += ins(32, pstruct, 2, st) + ins(32, pu32, 2, u32) + ins(32, ppu32, 5349, u32)
    w += ins(33, fn_i8, i32, i32, i32, i32, i32, i32, i32, i32, i32)
    w += ins(33, fn_ii, i32, i32, i32) + ins(33, fn_f32, f32, f32)
    w += ins(43, i32, c_i0, 0) + ins(43, i32, c_i4, 4) + ins(43, u32, c_u0, 0)
    w += ins(59, pstruct, fp_s4, 2)
    w += ins(54, void, main, 0, fn_void) + ins(248, ml) + ins(253) + ins(56)
    w += ins(54, i32, rawf, 0, fn_ii)
    w += ins(55, i32, rf_a) + ins(55, i32, rf_b) + ins(248, rf_l)
    w += ins(65, pu32, rf_ac, fp_s4, c_i0, rf_a)
    w += ins(61, u32, rf_ld, rf_ac)
    w += ins(124, i32, rf_bc, rf_ld)
    w += ins(254, rf_bc) + ins(56)
    w += ins(54, i32, helper, 0, fn_i8)
    for pid in (p_h0lo, p_h0hi, p_sp, p_h1lo, p_h1hi, p_slo, p_r1, p_off):
        w += ins(55, i32, pid)
    w += ins(248, L0)
    w += ins(128, i32, end_i, p_off, c_i4)
    w += ins(124, u32, end_u, end_i)
    w += ins(124, u32, off_u1, p_off)
    w += ins(124, u32, sp_u, p_sp)
    w += ins(178, boolean, in0, end_u, sp_u)
    w += ins(124, u32, slo_u, p_slo)
    w += ins(174, boolean, ge1, off_u1, slo_u)
    w += ins(124, u32, r1_u, p_r1)
    w += ins(178, boolean, le1, end_u, r1_u)
    w += ins(167, boolean, in1, ge1, le1)
    w += ins(166, boolean, ok, in0, in1)
    w += ins(247, Lelse, 0)
    w += ins(250, ok, Lthen, Lelse)
    w += ins(248, Lthen)
    w += ins(169, i32, lo, in0, p_h0lo, p_h1lo)
    w += ins(169, i32, hi, in0, p_h0hi, p_h1hi)
    w += ins(124, u32, lo_u, lo) + ins(124, u32, hi_u, hi)
    w += ins(80, v2u, v2, lo_u, hi_u)
    w += ins(124, u64, b64, v2)
    w += ins(124, u32, off_u2, p_off)
    w += ins(113, u64, o64, off_u2)
    w += ins(128, u64, addr, b64, o64)
    w += ins(120, ppu32, ptr, addr)
    w += ins(61, u32, val, ptr, 2, 4)  # Aligned 4
    w += ins(124, i32, ret, val)
    w += ins(254, ret)
    w += ins(248, Lelse) + ins(254, c_i0) + ins(56)
    return struct.pack(f'<{5 + len(w)}I', 0x07230203, 0x00010300, 0, 65, 0, *w)


M32, M64 = 0xffffffff, 0xffffffffffffffff
SINK = 0x70000000
TABLE = [0xdeadbeef] * 16
TABLE[6], TABLE[7] = SINK & M32, SINK >> 32


def byte_at(addr):
    addr &= M64
    if SINK <= addr < SINK + 8192: return 0xa5  # nonzero sink: an OOB load must be masked to 0
    x = ((addr ^ 0x9e3779b97f4a7c15) * 0xbf58476d1ce4e5b9) & M64
    x = ((x ^ (x >> 27)) * 0x94d049bb133111eb) & M64
    return (x ^ (x >> 31)) & 0xff


def load32(addr):
    addr &= M64
    return sum(byte_at(addr + i) << (8 * i) for i in range(4))


class Helper:
    def __init__(self, mod, fn):
        self.m = mod
        a, e = mod.function_range(fn)
        self.body = mod.ins[a:e + 1]
        self.restype = {x[2]: x[1] for x in self.body if len(x) >= 3 and (x[0] & 0xffff) not in (54, 55, 56, 247, 248, 249, 250, 253, 254)}
        self.params = [x for x in self.body if (x[0] & 0xffff) == 55]
        self.labels = {x[1]: i for i, x in enumerate(self.body) if (x[0] & 0xffff) == 248}
        self.consts = {i: (v[0] if len(v) == 1 else tuple(v)) for i, (_, v) in mod.consts.items()}
        self.mapvars = {x[3] for x in mod.ins if (x[0] & 0xffff) == 65 and len(x) == 5 and
                        mod.types.get(x[1], [0, 0, 0])[2] in (2, 12)} | {x[3] for x in mod.ins if (x[0] & 0xffff) == 65 and len(x) == 6 and
                                                                          mod.types.get(x[1], [0, 0, 0])[2] in (2, 12)}

    def width(self, tid):
        t = self.m.types[tid]
        return t[2] if (t[0] & 0xffff) in (21, 22) else 1 if (t[0] & 0xffff) == 20 else 32

    def run(self, args):
        val = dict(self.consts); loads = []; uloads = []
        for p, a in zip(self.params, args): val[p[2]] = a & M32
        pc = next(i for i, x in enumerate(self.body) if (x[0] & 0xffff) == 248)
        for _ in range(10000):
            x = self.body[pc]; op = x[0] & 0xffff; pc += 1
            if op in (248, 247, 249, 56, 55): continue
            if op == 250: pc = self.labels[x[2] if val[x[1]] else x[3]]; continue
            if op == 253: return 0, loads, uloads
            if op == 254: return val[x[1]] & M32, loads, uloads
            r = x[2]
            if op == 169: val[r] = val[x[4]] if val[x[3]] else val[x[5]]
            elif op == 128:
                w = self.width(self.restype[r]); val[r] = (val[x[3]] + val[x[4]]) & ((1 << w) - 1)
            elif op == 120: val[r] = ('phys', val[x[3]])
            elif op == 124:
                v = val[x[3]]; rt = self.m.types[self.restype[r]]
                if isinstance(v, tuple): val[r] = sum(c << (32 * i) for i, c in enumerate(v)) & ((1 << self.width(self.restype[r])) - 1)
                elif (rt[0] & 0xffff) == 23: val[r] = tuple((v >> (32 * i)) & M32 for i in range(rt[3]))
                else: val[r] = v & ((1 << self.width(self.restype[r])) - 1)
            elif op == 65:
                assert x[3] in self.mapvars and len(x) == 6 and val[x[4]] == 0, x
                val[r] = ('map', val[x[5]])
            elif op == 61:
                p = val[x[3]]
                if p[0] == 'map': uloads.append(p[1]); val[r] = TABLE[p[1]]
                else: loads.append((p[1] & M64, 4)); val[r] = load32(p[1])
            elif op == 113:
                w = self.width(self.restype[r]); val[r] = val[x[3]] & ((1 << w) - 1)
            elif op == 80: val[r] = tuple(val[c] for c in x[3:])
            elif op in (178, 174):
                a, b = val[x[3]], val[x[4]]; val[r] = (a <= b) if op == 178 else (a >= b)
            elif op == 167: val[r] = bool(val[x[3]]) and bool(val[x[4]])
            elif op == 166: val[r] = bool(val[x[3]]) or bool(val[x[4]])
            else: raise AssertionError(f'interpreter: opcode {op}')
        raise AssertionError('no return')


def oracle(args, mode):
    h0lo, h0hi, split, h1lo, h1hi, split_lo, r1, off = [a & M32 for a in args]
    h0, h1 = h0lo | (h0hi << 32), h1lo | (h1hi << 32)
    end = (off + 4) & M32
    in0 = end <= split
    in1 = off >= split_lo and end <= r1
    ok = in0 if mode == 2 else in0 or in1
    if not ok: return 0, []
    base = h0 if in0 else (h1 if mode == 1 else 0)
    addr = (base + off) & M64
    return load32(addr), [(addr, 4)]


def mk(h0, h1, split, split_lo, r1, off):
    return (h0 & M32, h0 >> 32, split & M32, h1 & M32, h1 >> 32, split_lo & M32, r1 & M32, off & M32)


def cases():
    bases = [
        (0x0000000140000000, 0x0000000280000000),
        (0x00000003fffffff0, 0x00000005ffffff80),  # 32-bit carries into the high word
        (0x000000061234567d, 0x0000000789abcdef),  # unaligned bases
        (0x00000008fffffffc, 0x00000009fffffffe),
        (0x0000000a80000000, 0x0000000b7fffffff),
    ]
    bounds = [
        (0x200, 0x100, 0x500),
        (0x400, 0x100, 0x500),
        (0x0, 0x100, 0x200),
        (0x0, 0xfffffff0, 0xffffffff),
        (0xffffffff, 0xfffffff0, 0xffffffff),
        (0xfffffffb, 0xfffffff0, 0xffffffff),
        (0x10000000, 0x20000000, 0x30000000),
    ]
    offs = {
        (0x200, 0x100, 0x500): [0, 1, 2, 3, 4, 5, 7, 0xfc, 0xff, 0x100, 0x1fb, 0x1fc, 0x1fd, 0x1ff, 0x200, 0x2fc, 0x3fc, 0x3fd, 0x4fb, 0x4fc, 0x4fd, 0x500, 0x1000, 0x7ffffffc, 0x80000000, 0xfffffffc, 0xfffffff8, 0xffffffff],
        (0x400, 0x100, 0x500): [0x100, 0x200, 0x3fb, 0x3fc, 0x3fd, 0x4fb, 0x4fc, 0x4fd],
        (0x0, 0x100, 0x200): [0, 0xf8, 0xff, 0x100, 0x101, 0x103, 0x1fb, 0x1fc, 0x1fd, 0x200, 0x1000],
        (0x0, 0xfffffff0, 0xffffffff): [0xfffffff0, 0xfffffff1, 0xfffffff8, 0xfffffffb, 0xfffffffc, 0xfffffffd, 0xffffffff],
        (0xffffffff, 0xfffffff0, 0xffffffff): [0xffffffec, 0xfffffff0, 0xfffffff8, 0xfffffffb, 0xfffffffc, 0xfffffffd, 0xffffffff],
        (0xfffffffb, 0xfffffff0, 0xffffffff): [0xffffffec, 0xfffffff0, 0xfffffff8, 0xfffffffb, 0xfffffffc, 0xfffffffd, 0xffffffff],
        (0x10000000, 0x20000000, 0x30000000): [0x0ffffffc, 0x0ffffffd, 0x10000000, 0x1ffffffc, 0x20000000, 0x2ffffffc, 0x2ffffffd, 0x30000000],
    }
    return [mk(*b, *bd, off) for b in bases for bd in bounds for off in offs[bd]]


class RawoffFlat(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cc = shutil.which('cc') or shutil.which('clang')
        if not cc: raise unittest.SkipTest('no C compiler')
        cls.d = tempfile.TemporaryDirectory(); d = Path(cls.d.name)
        (d / 'm.c').write_text(MAIN)
        r = subprocess.run([cc, '-std=c11', '-O1', '-Wall', '-Werror', '-I', str(SRC.parent), str(SRC), str(d / 'm.c'), '-o', str(d / 'hf')], capture_output=True, text=True)
        if r.returncode: raise AssertionError(r.stderr)
        cls.exe = d / 'hf'
        cls.src = module()

    @classmethod
    def tearDownClass(cls): cls.d.cleanup()

    def run_pass(self, mode, data):
        d = Path(self.d.name); (d / 'in.spv').write_bytes(data)
        r = subprocess.run([str(self.exe), str(mode), str(d / 'in.spv'), str(d / 'out.spv')], capture_output=True, text=True)
        return (int(r.stdout), (d / 'out.spv').read_bytes()) if r.returncode == 0 else None

    def check_valid(self, data):
        val = shutil.which('spirv-val')
        if not val: return
        p = Path(self.d.name) / 'v.spv'; p.write_bytes(data)
        r = subprocess.run([val, '--target-env', 'vulkan1.3', str(p)], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)

    def flat(self, mode):
        self.check_valid(self.src)
        res = self.run_pass(mode, self.src)
        self.assertIsNotNone(res)
        fns, out = res
        self.assertEqual(fns, 1)
        self.check_valid(out)
        return out

    def test_mode1_matches_original(self):
        out = self.flat(1)
        om, fm = spv.Module(self.src), spv.Module(out)
        helper = next(x[2] for x in om.ins if (x[0] & 0xffff) == 54 and x[2] not in (om.entry[2], 22))
        self.assertEqual([x[0] & 0xffff for x in fm.ins if (x[0] & 0xffff) in (249, 250, 247)], [])
        a, e = fm.function_range(helper)
        self.assertEqual(sum(1 for x in fm.ins[a:e + 1] if (x[0] & 0xffff) == 248), 1, 'one branchless block')
        oh, fh = Helper(om, helper), Helper(fm, helper)
        seen = {}
        for args in cases():
            end = (args[7] + 4) & M32
            in0 = end <= args[2]; in1 = args[7] >= args[5] and end <= args[6]
            key = 'both' if in0 and in1 else 'in0' if in0 else 'in1' if in1 else 'oob'
            seen[key] = seen.get(key, 0) + 1
            want, wl = oracle(args, 1)
            ores, fres = oh.run(args), fh.run(args)
            self.assertEqual((ores[0], ores[1]), (want, wl), f'original {args}')
            self.assertEqual(fres[0], want, f'flat {args}')
            if not (in0 or in1):
                self.assertEqual(fres[1], [(SINK, 4)], f'OOB flat loads {args}')
            else:
                self.assertEqual(fres[1], wl, f'flat loads {args}')
            self.assertFalse(set(fres[2]) - {6, 7}, f'flat read other table words {args}')
        for k in ('in0', 'in1', 'both', 'oob'): self.assertGreater(seen.get(k, 0), 20, k)

    def test_mode2_is_h0_only(self):
        out = self.flat(2)
        om, fm = spv.Module(self.src), spv.Module(out)
        helper = next(x[2] for x in om.ins if (x[0] & 0xffff) == 54 and x[2] not in (om.entry[2], 22))
        oh, fh = Helper(om, helper), Helper(fm, helper)
        for args in cases():
            want, _ = oracle(args, 2)
            self.assertEqual(fh.run(args)[0], want, f'mode2 {args}')


if __name__ == '__main__':
    unittest.main()
