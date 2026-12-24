// vka_spv_half_bcast: half-subgroup shuffles as two broadcasts (plain C, no Vulkan: unit-tested on the Mac by dm/tools/tests/test_vka_half_bcast.py).
//
// For a guest warp shuffle the translator, on a library built for 64-lane subgroups, reads lane (SubgroupLocalInvocationId & ~31) | k, k a constant under 32: lane k
// of the invocation's own 32-lane half. Turnip has no arbitrary-index shuffle (ir3 makes each OpGroupNonUniformShuffle a loop of rotates, vka_shader.c shuffle_plan), but
// a constant index is a broadcast. So each such shuffle becomes OpGroupNonUniformBroadcast of lane k and of lane 32 + k and an OpSelect on (lane & ~31) != 0: the
// same lane's value wherever the subgroup has exactly 64 lanes (on 128 lanes the upper halves would need two more broadcasts; vka_shader.c applies it only at 64). A source
// lane that is inactive gives an undefined value in both forms. Taken: the index (under OpBitcast) an OpBitwiseOr of such an AND and a constant under 32 in either order,
// or the AND alone (k 0), the AND of an OpLoad of a BuiltIn SubgroupLocalInvocationId variable and the constant 0xffffffe0 in either order, a scalar result (an OpSelect
// with a vector result needs a vector condition before SPIR-V 1.4: those sites are left). Ocarina of Time's grass task / mesh shaders: 1,344 shuffles in 42 modules,
// GPU busy about 1.7 ms (6 %) lower a frame on the Adreno 740 (2026-12-08)
#include "vka_spvpatch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { OpTypeBool = 20, OpTypeInt = 21, OpTypeFloat = 22, OpConstant = 43, OpFunction = 54, OpLoad = 61, OpDecorate = 71, OpBitcast = 124, OpINotEqual = 171,
       OpSelect = 169, OpBitwiseOr = 197, OpBitwiseAnd = 199, OpCapability = 17, OpGroupNonUniformBroadcast = 337, OpGroupNonUniformShuffle = 345 };
enum { DecBuiltIn = 11, BILane = 41, CapBallot = 64, HALF_MASK = 0xffffffe0u, MAXK = 32, MAXT = 8 };

typedef struct { const uint32_t *w; size_t nw; uint32_t bound; uint32_t *def; uint8_t *lane; } hb_mod;   // def[id]: word offset of the instruction that defines it (0 none)

static const uint32_t *hb_ins(const hb_mod *m, uint32_t id) { return id && id < m->bound && m->def[id] ? m->w + m->def[id] : NULL; }
static uint32_t hb_strip(const hb_mod *m, uint32_t id) {   // through OpBitcast
    for (int n = 0; n < 16; n++) { const uint32_t *x = hb_ins(m, id); if (!x || (x[0] & 0xffff) != OpBitcast) break; id = x[3]; }
    return id;
}
static int hb_const(const hb_mod *m, uint32_t id, uint32_t *v) {
    const uint32_t *x = hb_ins(m, hb_strip(m, id));
    if (!x || (x[0] & 0xffff) != OpConstant || (x[0] >> 16) != 4) return 0;
    *v = x[3]; return 1;
}
static uint32_t hb_lane_and(const hb_mod *m, uint32_t id) {   // the id of (lane & 0xffffffe0) under casts, 0 if id is not one
    const uint32_t *x = hb_ins(m, hb_strip(m, id));
    if (!x || (x[0] & 0xffff) != OpBitwiseAnd || (x[0] >> 16) != 5) return 0;
    for (int s = 0; s < 2; s++) {
        uint32_t c; const uint32_t *l = hb_ins(m, hb_strip(m, x[3 + s]));
        if (hb_const(m, x[4 - s], &c) && c == HALF_MASK && l && (l[0] & 0xffff) == OpLoad && l[3] < m->bound && m->lane[l[3]]) return x[2];
    }
    return 0;
}
static int hb_match(const hb_mod *m, uint32_t idx, uint32_t *and_id, uint32_t *k) {
    if ((*and_id = hb_lane_and(m, idx))) { *k = 0; return 1; }
    const uint32_t *x = hb_ins(m, hb_strip(m, idx));
    if (!x || (x[0] & 0xffff) != OpBitwiseOr || (x[0] >> 16) != 5) return 0;
    for (int s = 0; s < 2; s++) if ((*and_id = hb_lane_and(m, x[3 + s])) && hb_const(m, x[4 - s], k) && *k < MAXK) return 1;
    return 0;
}
static int hb_scalar(const hb_mod *m, uint32_t type) {
    const uint32_t *t = hb_ins(m, type); uint32_t op = t ? t[0] & 0xffff : 0;
    return op == OpTypeInt || op == OpTypeFloat || op == OpTypeBool;
}

typedef struct { uint32_t *w; size_t n, cap; } hb_vec;
static int hb_put(hb_vec *v, const uint32_t *x, size_t n) {
    if (v->n + n > v->cap) { size_t c = v->cap ? v->cap : 4096; while (c < v->n + n) c *= 2; uint32_t *p = realloc(v->w, c * 4); if (!p) return 0; v->w = p; v->cap = c; }
    memcpy(v->w + v->n, x, n * 4); v->n += n; return 1;
}

uint32_t *vka_spv_half_bcast(const uint32_t *w, size_t nw, size_t *out_nw, int *sites, char *err, size_t errn) {
    *sites = 0; if (errn) err[0] = 0;
    if (nw < 5 || w[0] != 0x07230203) { snprintf(err, errn, "not a SPIR-V module"); return NULL; }
    hb_mod m = {w, nw, w[3], calloc(w[3] ? w[3] : 1, sizeof(uint32_t)), calloc(w[3] ? w[3] : 1, 1)};
    uint32_t *o = NULL; hb_vec v = {0};
    if (!m.def || !m.lane) { snprintf(err, errn, "out of memory"); goto done; }
    uint32_t u32 = 0, boolean = 0; int ballot = 0, lanes = 0; size_t cap_end = 0, fn_at = 0;
    for (size_t i = 5; i < nw;) {   // index: definitions, lane variables, the types it reuses, where the capabilities and the declarations end
        uint32_t op = w[i] & 0xffff, len = w[i] >> 16;
        if (!len || i + len > nw) { snprintf(err, errn, "a malformed instruction at word %zu", i); goto done; }
        uint32_t res = op == OpTypeBool || op == OpTypeInt || op == OpTypeFloat ? (len >= 2 ? w[i + 1] : 0)
                     : op == OpConstant || op == OpLoad || op == OpBitcast || op == OpBitwiseAnd || op == OpBitwiseOr ? (len >= 4 ? w[i + 2] : 0) : 0;   // (operand 3 read)
        if (res && res < m.bound) m.def[res] = (uint32_t)i;
        if (op == OpCapability && len == 2 && !fn_at) { cap_end = i + len; if (w[i + 1] == CapBallot) ballot = 1; }
        else if (op == OpDecorate && len == 4 && w[i + 2] == DecBuiltIn && w[i + 3] == BILane && w[i + 1] < m.bound) m.lane[w[i + 1]] = 1, lanes = 1;
        else if (op == OpTypeInt && len == 4 && w[i + 2] == 32 && !w[i + 3] && !u32) u32 = w[i + 1];
        else if (op == OpTypeBool && len == 2 && !boolean) boolean = w[i + 1];
        else if (op == OpFunction && !fn_at) fn_at = i;
        i += len;
    }
    if (!lanes || !fn_at || !cap_end) goto done;
    // the sites, and the constants they need: lane k and 32 + k as uint, and a zero of each AND's type
    uint32_t kid[2 * MAXK] = {0}, ztype[MAXT] = {0}, zid[MAXT] = {0}; int nz = 0, n = 0;
    uint32_t next = m.bound;
    for (size_t i = fn_at; i < nw; i += w[i] >> 16) {
        uint32_t a, k; if ((w[i] & 0xffff) != OpGroupNonUniformShuffle || (w[i] >> 16) != 6 || !hb_scalar(&m, w[i + 1]) || !hb_match(&m, w[i + 5], &a, &k)) continue;
        if (!kid[k]) kid[k] = next++;
        if (!kid[MAXK + k]) kid[MAXK + k] = next++;
        uint32_t t = hb_ins(&m, a)[1]; int z = 0; while (z < nz && ztype[z] != t) z++;
        if (z == nz) { if (nz == MAXT) continue; ztype[nz] = t; zid[nz++] = next++; }
        n++;
    }
    if (!n) goto done;
    int add_u32 = !u32, add_bool = !boolean;
    if (add_u32) u32 = next++;
    if (add_bool) boolean = next++;
    // the module again: Ballot after the capabilities, the types and constants before the first function, each site as two broadcasts and a select
    uint32_t hdr[5] = {w[0], w[1], w[2], 0, w[4]};
    if (!hb_put(&v, hdr, 5) || !hb_put(&v, w + 5, cap_end - 5)) goto oom;
    if (!ballot) { uint32_t c[2] = {2u << 16 | OpCapability, CapBallot}; if (!hb_put(&v, c, 2)) goto oom; }
    if (!hb_put(&v, w + cap_end, fn_at - cap_end)) goto oom;
    if (add_u32) { uint32_t t[4] = {4u << 16 | OpTypeInt, u32, 32, 0}; if (!hb_put(&v, t, 4)) goto oom; }
    if (add_bool) { uint32_t t[2] = {2u << 16 | OpTypeBool, boolean}; if (!hb_put(&v, t, 2)) goto oom; }
    for (uint32_t k = 0; k < 2 * MAXK; k++) if (kid[k]) { uint32_t c[4] = {4u << 16 | OpConstant, u32, kid[k], k < MAXK ? k : 32 + (k - MAXK)}; if (!hb_put(&v, c, 4)) goto oom; }
    for (int z = 0; z < nz; z++) { uint32_t c[4] = {4u << 16 | OpConstant, ztype[z], zid[z], 0}; if (!hb_put(&v, c, 4)) goto oom; }
    for (size_t i = fn_at; i < nw; i += w[i] >> 16) {
        uint32_t a, k, len = w[i] >> 16; int z = 0;
        if ((w[i] & 0xffff) != OpGroupNonUniformShuffle || len != 6 || !hb_scalar(&m, w[i + 1]) || !hb_match(&m, w[i + 5], &a, &k)) { if (!hb_put(&v, w + i, len)) goto oom; continue; }
        uint32_t t = hb_ins(&m, a)[1]; while (z < nz && ztype[z] != t) z++;
        if (z == nz) { if (!hb_put(&v, w + i, len)) goto oom; continue; }   // (more AND types than MAXT: left as a shuffle)
        uint32_t T = w[i + 1], R = w[i + 2], scope = w[i + 3], val = w[i + 4], b0 = next++, b1 = next++, c = next++;
        uint32_t s[23] = {6u << 16 | OpGroupNonUniformBroadcast, T, b0, scope, val, kid[k],
                          6u << 16 | OpGroupNonUniformBroadcast, T, b1, scope, val, kid[MAXK + k],
                          5u << 16 | OpINotEqual, boolean, c, a, zid[z],
                          6u << 16 | OpSelect, T, R, c, b1, b0};
        if (!hb_put(&v, s, 23)) goto oom;
        (*sites)++;
    }
    v.w[3] = next; o = v.w; *out_nw = v.n; v.w = NULL;
    goto done;
oom:
    snprintf(err, errn, "out of memory"); *sites = 0;
done:
    free(v.w); free(m.def); free(m.lane);
    return o;
}

// vka_spv_quad_bfly: rewrite calls to Ryujinx's 4-param SHFL.BFLY helper (val, mask, clamp_seg, &valid) with constant mask 1..3
// and quad-preserving clamp/segmask ((segmask & 3) == 0 && (clamp & 3) == 3, e.g. 0x1c03 / 0x1c1f / 0x001f) into
// OpStore(valid, -1) + OpGroupNonUniformQuadSwap{Horizontal|Vertical|Diagonal}(ScopeSubgroup, val).
// On Turnip/ir3 this replaces 64-lane OpGroupNonUniformShuffle rotate loops (up to 104 calls/pixel in RE Engine G-buffer FS)
// with a single 1-cycle hardware quad_shuffle instruction and eliminates helper inlining bloat.
enum { OpTypePointer = 32, OpFunctionParameter = 55, OpFunctionEnd = 56, OpFunctionCall = 57, OpVariable = 59, OpStore = 62,
       OpImageWrite = 99, OpBitwiseXor = 198, OpGroupNonUniformQuadSwap = 366,
       CapGroupNonUniformQuad = 68, SCFunction = 7 };

uint32_t *vka_spv_quad_bfly(const uint32_t *w, size_t nw, size_t *out_nw, int *sites, char *err, size_t errn) {
    *sites = 0; if (errn) err[0] = 0;
    if (nw < 5 || w[0] != 0x07230203) { snprintf(err, errn, "not a SPIR-V module"); return NULL; }
    uint32_t bound = w[3];
    uint32_t *def = calloc(bound ? bound : 1, sizeof(uint32_t));
    uint8_t *is_bfly = calloc(bound ? bound : 1, 1);
    uint32_t *bfly_ret = calloc(bound ? bound : 1, sizeof(uint32_t));
    uint8_t *local_var = calloc(bound ? bound : 1, 1);
    uint32_t *o = NULL; hb_vec v = {0};
    if (!def || !is_bfly || !bfly_ret || !local_var) { snprintf(err, errn, "out of memory"); goto done; }

    uint32_t u32 = 0, i32 = 0, scope3 = 0, neg1_i32 = 0, neg1_u32 = 0, dir_c[3] = {0};
    int has_quad_cap = 0; size_t cap_end = 0, fn_at = 0;
    for (size_t i = 5; i < nw;) {
        uint32_t op = w[i] & 0xffff, len = w[i] >> 16;
        if (!len || i + len > nw) { snprintf(err, errn, "a malformed instruction at word %zu", i); goto done; }
        uint32_t res = 0;
        if (op == OpTypeInt || op == OpTypePointer) res = len >= 2 ? w[i + 1] : 0;
        else if (op == OpConstant || op == OpBitcast || op == OpBitwiseXor || op == OpBitwiseOr || op == OpBitwiseAnd || op == OpLoad || op == OpVariable) res = len >= 4 ? w[i + 2] : 0;
        else if (op == OpFunctionParameter) res = len >= 3 ? w[i + 2] : 0;
        if (res && res < bound) def[res] = (uint32_t)i;
        if (op == OpCapability && len == 2 && !fn_at) { cap_end = i + len; if (w[i + 1] == CapGroupNonUniformQuad) has_quad_cap = 1; }
        else if (op == OpTypeInt && len == 4 && w[i + 2] == 32) {
            if (!w[i + 3] && !u32) u32 = w[i + 1];
            else if (w[i + 3] && !i32) i32 = w[i + 1];
        } else if (op == OpFunction && !fn_at) fn_at = i;
        i += len;
    }
    if (!fn_at || !cap_end) goto done;
    for (size_t i = 5; i < fn_at; i += w[i] >> 16) {
        uint32_t op = w[i] & 0xffff, len = w[i] >> 16;
        if (op == OpConstant && len == 4) {
            if (u32 && w[i + 1] == u32) {
                if (w[i + 3] == 3 && !scope3) scope3 = w[i + 2];
                if (w[i + 3] < 3 && !dir_c[w[i + 3]]) dir_c[w[i + 3]] = w[i + 2];
                if (w[i + 3] == 0xffffffffu && !neg1_u32) neg1_u32 = w[i + 2];
            }
            if (!neg1_i32 && i32 && w[i + 1] == i32 && w[i + 3] == 0xffffffffu) neg1_i32 = w[i + 2];
        }
    }

    // Identify Ryujinx 4-param SHFL.BFLY helper functions: int fn(int val, int mask, int clamp_seg, ptr_fn_int ok)
    int nbfly = 0;
    for (size_t i = fn_at; i < nw;) {
        uint32_t op = w[i] & 0xffff, len = w[i] >> 16;
        if (op != OpFunction) { i += len; continue; }
        size_t fa = i, fe = i;
        while (fe < nw && (w[fe] & 0xffff) != OpFunctionEnd) fe += w[fe] >> 16;
        if (fe >= nw) break;
        if (len >= 5) {
            uint32_t ret = w[fa + 1], fid = w[fa + 2];
            const uint32_t *rt = ret < bound && def[ret] ? w + def[ret] : NULL;
            if (fid < bound && rt && (rt[0] & 0xffff) == OpTypeInt && rt[2] == 32) {
                uint32_t p[4] = {0}, pt[4] = {0}; int np = 0, bad = 0;
                size_t j = fa + len;
                while (j < fe && (w[j] & 0xffff) == OpFunctionParameter) {
                    if (np < 4 && (w[j] >> 16) >= 3) { pt[np] = w[j + 1]; p[np] = w[j + 2]; }
                    np++; j += w[j] >> 16;
                }
                if (np == 4 && pt[0] == ret && pt[1] == ret && pt[2] == ret && pt[3] < bound && def[pt[3]]) {
                    const uint32_t *p3t = w + def[pt[3]];
                    if ((p3t[0] & 0xffff) == OpTypePointer && (p3t[0] >> 16) == 4 && p3t[2] == SCFunction && p3t[3] == ret) {
                        int has_xor = 0, has_shfl = 0, has_ok_store = 0;
                        for (size_t k = j; k < fe; k += w[k] >> 16)
                            if ((w[k] & 0xffff) == OpVariable && (w[k] >> 16) >= 4 && w[k + 3] == SCFunction && w[k + 2] < bound) local_var[w[k + 2]] = 1;
                        for (size_t k = j; k < fe && !bad; k += w[k] >> 16) {
                            uint32_t kop = w[k] & 0xffff, klen = w[k] >> 16;
                            if (kop == OpFunctionCall || kop == OpImageWrite || (kop >= 227 && kop <= 242)) { bad = 1; break; }
                            if (kop == OpStore && klen >= 3) {
                                if (w[k + 1] == p[3]) has_ok_store = 1;
                                else if (w[k + 1] >= bound || !local_var[w[k + 1]]) { bad = 1; break; }
                            }
                            if (kop == OpBitwiseXor && klen == 5) {
                                uint32_t a = w[k + 3], b = w[k + 4];
                                for (int s = 0; s < 8 && a < bound && def[a] && (w[def[a]] & 0xffff) == OpBitcast; s++) a = w[def[a] + 3];
                                for (int s = 0; s < 8 && b < bound && def[b] && (w[def[b]] & 0xffff) == OpBitcast; s++) b = w[def[b] + 3];
                                if (a == p[1] || b == p[1]) has_xor = 1;
                            }
                            if (kop == OpGroupNonUniformShuffle && klen == 6) {
                                uint32_t val = w[k + 4];
                                for (int s = 0; s < 8 && val < bound && def[val] && (w[def[val]] & 0xffff) == OpBitcast; s++) val = w[def[val] + 3];
                                if (val == p[0]) has_shfl = 1;
                            }
                        }
                        for (size_t k = j; k < fe; k += w[k] >> 16)
                            if ((w[k] & 0xffff) == OpVariable && (w[k] >> 16) >= 4 && w[k + 3] == SCFunction && w[k + 2] < bound) local_var[w[k + 2]] = 0;
                        if (!bad && has_xor && has_shfl && has_ok_store) { is_bfly[fid] = 1; bfly_ret[fid] = ret; nbfly++; }
                    }
                }
            }
        }
        i = fe + (w[fe] >> 16);
    }
    if (!nbfly) goto done;

    // Match OpFunctionCall to a SHFL.BFLY helper with mask 1..3 (Direction 0=Horiz, 1=Vert, 2=Diag) and quad-safe seg/clamp.
    #define QB_MATCH(idx, out_dir, out_rt) do { \
        (out_dir) = -1; (out_rt) = 0; \
        if ((w[idx] & 0xffff) == OpFunctionCall && (w[idx] >> 16) == 8 && w[(idx) + 3] < bound && is_bfly[w[(idx) + 3]]) { \
            uint32_t fm_ = w[(idx) + 5], fs_ = w[(idx) + 6]; \
            for (int s_ = 0; s_ < 8 && fm_ < bound && def[fm_] && (w[def[fm_]] & 0xffff) == OpBitcast; s_++) fm_ = w[def[fm_] + 3]; \
            for (int s_ = 0; s_ < 8 && fs_ < bound && def[fs_] && (w[def[fs_]] & 0xffff) == OpBitcast; s_++) fs_ = w[def[fs_] + 3]; \
            if (fm_ < bound && def[fm_] && (w[def[fm_]] & 0xffff) == OpConstant && (w[def[fm_]] >> 16) == 4 && \
                fs_ < bound && def[fs_] && (w[def[fs_]] & 0xffff) == OpConstant && (w[def[fs_]] >> 16) == 4) { \
                uint32_t m_ = w[def[fm_] + 3], seg_ = w[def[fs_] + 3]; \
                uint32_t clamp_ = seg_ & 0x1fu, segm_ = (seg_ >> 8) & 0x1fu; \
                if (m_ >= 1 && m_ <= 3 && (segm_ & 3u) == 0 && (clamp_ & 3u) == 3u) { \
                    (out_dir) = (int)(m_ - 1); \
                    (out_rt) = bfly_ret[w[(idx) + 3]]; \
                } \
            } \
        } \
    } while (0)

    int nmatch = 0, need_dir[3] = {0}, need_neg1_i32 = 0, need_neg1_u32 = 0;
    for (size_t i = fn_at; i < nw; i += w[i] >> 16) {
        int qdir; uint32_t qrt; QB_MATCH(i, qdir, qrt);
        if (qdir < 0) continue;
        nmatch++; need_dir[qdir] = 1;
        if (qrt == i32) need_neg1_i32 = 1;
        else if (qrt == u32) need_neg1_u32 = 1;
    }
    if (!nmatch) goto done;

    uint32_t next = bound;
    int add_u32 = !u32;
    if (add_u32) u32 = next++;
    uint32_t ctype = u32;
    int add_scope3 = !scope3;
    if (add_scope3) scope3 = next++;
    int add_dir[3] = {0};
    for (int d = 0; d < 3; d++) if (need_dir[d] && !dir_c[d]) { add_dir[d] = 1; dir_c[d] = next++; }
    int add_neg1_i32 = need_neg1_i32 && !neg1_i32;
    if (add_neg1_i32) neg1_i32 = next++;
    int add_neg1_u32 = need_neg1_u32 && !neg1_u32;
    if (add_neg1_u32) neg1_u32 = next++;

    uint32_t hdr[5] = {w[0], w[1], w[2], 0, w[4]};
    if (!hb_put(&v, hdr, 5) || !hb_put(&v, w + 5, cap_end - 5)) goto oom;
    if (!has_quad_cap) { uint32_t c[2] = {2u << 16 | OpCapability, CapGroupNonUniformQuad}; if (!hb_put(&v, c, 2)) goto oom; }
    if (!hb_put(&v, w + cap_end, fn_at - cap_end)) goto oom;
    if (add_u32) { uint32_t t[4] = {4u << 16 | OpTypeInt, u32, 32, 0}; if (!hb_put(&v, t, 4)) goto oom; }
    if (add_scope3) { uint32_t c[4] = {4u << 16 | OpConstant, ctype, scope3, 3u}; if (!hb_put(&v, c, 4)) goto oom; }
    for (int d = 0; d < 3; d++) if (add_dir[d]) { uint32_t c[4] = {4u << 16 | OpConstant, ctype, dir_c[d], (uint32_t)d}; if (!hb_put(&v, c, 4)) goto oom; }
    if (add_neg1_i32) { uint32_t c[4] = {4u << 16 | OpConstant, i32, neg1_i32, 0xffffffffu}; if (!hb_put(&v, c, 4)) goto oom; }
    if (add_neg1_u32) { uint32_t c[4] = {4u << 16 | OpConstant, u32, neg1_u32, 0xffffffffu}; if (!hb_put(&v, c, 4)) goto oom; }

    for (size_t i = fn_at; i < nw; i += w[i] >> 16) {
        uint32_t len = w[i] >> 16, qrt; int qdir;
        QB_MATCH(i, qdir, qrt);
        if (qdir < 0) { if (!hb_put(&v, w + i, len)) goto oom; continue; }
        uint32_t neg1 = qrt == i32 ? neg1_i32 : neg1_u32;
        if (!neg1) { if (!hb_put(&v, w + i, len)) goto oom; continue; }
        uint32_t out[9] = {
            3u << 16 | OpStore, w[i + 7], neg1,
            6u << 16 | OpGroupNonUniformQuadSwap, w[i + 1], w[i + 2], scope3, w[i + 4], dir_c[qdir]
        };
        if (!hb_put(&v, out, 9)) goto oom;
        (*sites)++;
    }
    #undef QB_MATCH
    v.w[3] = next; o = v.w; *out_nw = v.n; v.w = NULL;
    goto done;
oom:
    snprintf(err, errn, "out of memory"); *sites = 0;
done:
    free(v.w); free(def); free(is_bfly); free(bfly_ret); free(local_var);
    return o;
}

// vka_spv_rawoff_flat: flatten Ryujinx's 8-param bounds-checked LoadRawOff(h0_lo, h0_hi, split, h1_lo, h1_hi, split_lo, r1, offset)
// helper into a single branchless basic block using gmem_map[0] words 6..7 (vka_mem_sink, 8 KiB zeroed buffer) for out-of-bounds reads.
// Eliminates hundreds of OpBranchConditional CFG diamonds per fragment shader (462 in acee, 432 in 5662, 618 in e098) so NIR/ir3 can
// CSE sink/base pointers, schedule across loads, and vectorize consecutive 32-bit loads.
// mode 1: exact 2-entry straddle-safe branchless; mode 2: single-entry (h0 only) branchless (drops h1_lo/h1_hi/split_lo/r1).
enum { OpName = 5, OpAccessChain = 65, OpCompositeConstruct = 80, OpUConvert = 113, OpConvertUToPtr = 120, OpIAdd = 128,
       OpLogicalOr = 166, OpLogicalAnd = 167, OpUGreaterThanEqual = 174, OpULessThanEqual = 178,
       OpSelectionMerge = 247, OpLabel = 248, OpBranchConditional = 250, OpReturnValue = 254,
       SCUniform = 2, SCStorageBuffer = 12, SCPhysicalStorageBuffer = 5349 };

uint32_t *vka_spv_rawoff_flat(const uint32_t *w, size_t nw, int mode, size_t *out_nw, int *fns, char *err, size_t errn) {
    *fns = 0; if (errn) err[0] = 0;
    if (mode != 1 && mode != 2) return NULL;
    if (nw < 5 || w[0] != 0x07230203) { snprintf(err, errn, "not a SPIR-V module"); return NULL; }
    uint32_t bound = w[3];
    uint32_t *def = calloc(bound ? bound : 1, sizeof(uint32_t));
    uint32_t *o = NULL; hb_vec v = {0};
    if (!def) { snprintf(err, errn, "out of memory"); goto done; }

    uint32_t raw_find_fn = 0, u32 = 0, i32 = 0;
    size_t fn_at = 0;
    for (size_t i = 5; i < nw;) {
        uint32_t op = w[i] & 0xffff, len = w[i] >> 16;
        if (!len || i + len > nw) { snprintf(err, errn, "a malformed instruction at word %zu", i); goto done; }
        if (op == OpName && len >= 3 && !fn_at) {
            const char *nm = (const char *)(w + i + 2);
            if (!strcmp(nm, "dmsh_raw_find")) raw_find_fn = w[i + 1];
        }
        uint32_t res = 0;
        if (op == OpTypeInt || op == OpTypePointer || op == OpTypeBool) res = len >= 2 ? w[i + 1] : 0;
        else if (op == OpConstant || op == OpVariable) res = len >= 4 ? w[i + 2] : 0;
        if (res && res < bound) def[res] = (uint32_t)i;
        if (op == OpTypeInt && len == 4 && w[i + 2] == 32) {
            if (!w[i + 3] && !u32) u32 = w[i + 1];
            else if (w[i + 3] && !i32) i32 = w[i + 1];
        } else if (op == OpFunction && !fn_at) fn_at = i;
        i += len;
    }
    if (!fn_at || !raw_find_fn || !u32 || !i32) goto done;

    // Locate gmem_map variable, its uint pointer type, and its member-0 constant from dmsh_raw_find.
    uint32_t tb = 0, tb_ptr_ty = 0, tb_c0 = 0, tb_idx_ty = 0;
    for (size_t i = fn_at; i < nw;) {
        uint32_t op = w[i] & 0xffff, len = w[i] >> 16;
        if (op != OpFunction) { i += len; continue; }
        size_t fe = i;
        while (fe < nw && (w[fe] & 0xffff) != OpFunctionEnd) fe += w[fe] >> 16;
        if (fe >= nw) break;
        if (len >= 5 && w[i + 2] == raw_find_fn) {
            for (size_t k = i + len; k < fe; k += w[k] >> 16) {
                if ((w[k] & 0xffff) == OpAccessChain && (w[k] >> 16) == 6) {
                    uint32_t pty = w[k + 1], var = w[k + 3], c0 = w[k + 4];
                    if (pty < bound && def[pty] && var < bound && def[var] && c0 < bound && def[c0]) {
                        const uint32_t *pt = w + def[pty], *vd = w + def[var], *cd = w + def[c0];
                        if ((pt[0] & 0xffff) == OpTypePointer && (pt[2] == SCUniform || pt[2] == SCStorageBuffer) && pt[3] == u32 &&
                            (vd[0] & 0xffff) == OpVariable && (vd[3] == SCUniform || vd[3] == SCStorageBuffer) &&
                            (cd[0] & 0xffff) == OpConstant && (cd[0] >> 16) == 4 && cd[3] == 0) {
                            tb = var; tb_ptr_ty = pty; tb_c0 = c0; tb_idx_ty = cd[1]; break;
                        }
                    }
                }
            }
            break;
        }
        i = fe + (w[fe] >> 16);
    }
    if (!tb || !tb_ptr_ty || !tb_c0 || !tb_idx_ty) goto done;

    // Scan for 8-param LoadRawOff helper functions.
    typedef struct {
        size_t fa, body, fe;
        uint32_t ret, p[8];
        uint32_t t_bool, t_v2u32, t_u64, t_pptr, c_4;
        uint32_t ld_mem[4]; int ld_nmem;
    } ro_fn;
    ro_fn rfs[8]; int nrf = 0;

    for (size_t i = fn_at; i < nw;) {
        uint32_t op = w[i] & 0xffff, len = w[i] >> 16;
        if (op != OpFunction) { i += len; continue; }
        size_t fa = i, fe = i;
        while (fe < nw && (w[fe] & 0xffff) != OpFunctionEnd) fe += w[fe] >> 16;
        if (fe >= nw) break;
        if (len == 5 && nrf < 8) {
            uint32_t ret = w[fa + 1];
            const uint32_t *rt = ret < bound && def[ret] ? w + def[ret] : NULL;
            if (rt && (rt[0] & 0xffff) == OpTypeInt && rt[2] == 32) {
                uint32_t p[8] = {0}; int np = 0, p_ok = 1;
                size_t j = fa + len;
                while (j < fe && (w[j] & 0xffff) == OpFunctionParameter) {
                    if (np < 8 && (w[j] >> 16) == 3) { if (w[j + 1] != ret) p_ok = 0; p[np] = w[j + 2]; }
                    np++; j += w[j] >> 16;
                }
                if (np == 8 && p_ok) {
                    int bad = 0, n_br = 0, n_selm = 0, n_cutp = 0, n_pld = 0, has_ge = 0, has_le = 0;
                    uint32_t t_bool = 0, t_v2 = 0, t_u64 = 0, t_pptr = 0, pptr_id = 0, c_4 = 0;
                    uint32_t ld_mem[4] = {0}; int ld_nmem = 0;
                    for (size_t k = j; k < fe && !bad; k += w[k] >> 16) {
                        uint32_t kop = w[k] & 0xffff, klen = w[k] >> 16;
                        if (kop == OpStore || kop == OpFunctionCall || kop == OpImageWrite || kop == OpVariable || (kop >= 227 && kop <= 242)) { bad = 1; break; }
                        if (kop == OpSelectionMerge) n_selm++;
                        else if (kop == OpBranchConditional) n_br++;
                        else if (kop == OpULessThanEqual && klen == 5) { t_bool = w[k + 1]; has_le++; }
                        else if (kop == OpUGreaterThanEqual && klen == 5) { t_bool = w[k + 1]; has_ge++; }
                        else if (kop == OpCompositeConstruct && klen == 5) t_v2 = w[k + 1];
                        else if (kop == OpUConvert && klen == 4) t_u64 = w[k + 1];
                        else if (kop == OpIAdd && klen == 5 && w[k + 1] == ret && (w[k + 3] == p[7] || w[k + 4] == p[7])) {
                            uint32_t o4 = w[k + 3] == p[7] ? w[k + 4] : w[k + 3];
                            if (o4 < bound && def[o4] && (w[def[o4]] & 0xffff) == OpConstant && (w[def[o4]] >> 16) == 4 && w[def[o4] + 3] == 4) c_4 = o4;
                        } else if (kop == OpConvertUToPtr && klen == 4) {
                            uint32_t pt = w[k + 1];
                            if (pt < bound && def[pt] && (w[def[pt]] & 0xffff) == OpTypePointer && w[def[pt] + 2] == SCPhysicalStorageBuffer && w[def[pt] + 3] == u32) {
                                n_cutp++; t_pptr = pt; pptr_id = w[k + 2];
                            }
                        } else if (kop == OpLoad && klen >= 4 && pptr_id && w[k + 3] == pptr_id && w[k + 1] == u32) {
                            n_pld++;
                            ld_nmem = (int)(klen - 4); if (ld_nmem > 4) { bad = 1; break; }
                            for (int m = 0; m < ld_nmem; m++) ld_mem[m] = w[k + 4 + m];
                        }
                    }
                    if (!bad && n_br == 1 && n_selm == 1 && n_cutp == 1 && n_pld == 1 && has_ge == 1 && has_le == 2 &&
                        t_bool && t_v2 && t_u64 && t_pptr && c_4) {
                        ro_fn *r = &rfs[nrf++];
                        r->fa = fa; r->body = j; r->fe = fe; r->ret = ret;
                        memcpy(r->p, p, sizeof p);
                        r->t_bool = t_bool; r->t_v2u32 = t_v2; r->t_u64 = t_u64; r->t_pptr = t_pptr; r->c_4 = c_4;
                        memcpy(r->ld_mem, ld_mem, sizeof ld_mem); r->ld_nmem = ld_nmem;
                    }
                }
            }
        }
        i = fe + (w[fe] >> 16);
    }
    if (!nrf) goto done;

    // Find or allocate constants c_i6, c_i7 (of tb_idx_ty) and c_u0 (of u32).
    uint32_t c_i6 = 0, c_i7 = 0, c_u0 = 0;
    for (size_t i = 5; i < fn_at; i += w[i] >> 16) {
        if ((w[i] & 0xffff) == OpConstant && (w[i] >> 16) == 4) {
            if (w[i + 1] == tb_idx_ty && w[i + 3] == 6 && !c_i6) c_i6 = w[i + 2];
            if (w[i + 1] == tb_idx_ty && w[i + 3] == 7 && !c_i7) c_i7 = w[i + 2];
            if (w[i + 1] == u32 && w[i + 3] == 0 && !c_u0) c_u0 = w[i + 2];
        }
    }
    uint32_t next = bound;
    int add_i6 = !c_i6; if (add_i6) c_i6 = next++;
    int add_i7 = !c_i7; if (add_i7) c_i7 = next++;
    int add_u0 = !c_u0; if (add_u0) c_u0 = next++;

    uint32_t hdr[5] = {w[0], w[1], w[2], 0, w[4]};
    if (!hb_put(&v, hdr, 5) || !hb_put(&v, w + 5, fn_at - 5)) goto oom;
    if (add_i6) { uint32_t c[4] = {4u << 16 | OpConstant, tb_idx_ty, c_i6, 6u}; if (!hb_put(&v, c, 4)) goto oom; }
    if (add_i7) { uint32_t c[4] = {4u << 16 | OpConstant, tb_idx_ty, c_i7, 7u}; if (!hb_put(&v, c, 4)) goto oom; }
    if (add_u0) { uint32_t c[4] = {4u << 16 | OpConstant, u32, c_u0, 0u}; if (!hb_put(&v, c, 4)) goto oom; }

    #define EMIT(...) do { uint32_t x_[] = {__VA_ARGS__}; if (!hb_put(&v, x_, sizeof x_ / 4)) goto oom; } while (0)
    int ri = 0;
    for (size_t i = fn_at; i < nw;) {
        if (ri < nrf && i == rfs[ri].fa) {
            const ro_fn *r = &rfs[ri++];
            // Keep OpFunction + 8 OpFunctionParameters verbatim
            if (!hb_put(&v, w + r->fa, r->body - r->fa)) goto oom;
            uint32_t lbl = next++;
            EMIT(2u << 16 | OpLabel, lbl);
            uint32_t end_i = next++, end_u = next++, off_u = next++, sp_u = next++, in0 = next++;
            EMIT(5u << 16 | OpIAdd, r->ret, end_i, r->p[7], r->c_4);
            EMIT(4u << 16 | OpBitcast, u32, end_u, end_i);
            EMIT(4u << 16 | OpBitcast, u32, off_u, r->p[7]);
            EMIT(4u << 16 | OpBitcast, u32, sp_u, r->p[2]);
            EMIT(5u << 16 | OpULessThanEqual, r->t_bool, in0, end_u, sp_u);

            uint32_t ok_cond, lo_cand, hi_cand;
            if (mode == 1) {
                uint32_t slo_u = next++, ge1 = next++, r1_u = next++, le1 = next++, in1 = next++, ok = next++;
                uint32_t lo01 = next++, hi01 = next++, lo01u = next++, hi01u = next++;
                EMIT(4u << 16 | OpBitcast, u32, slo_u, r->p[5]);
                EMIT(5u << 16 | OpUGreaterThanEqual, r->t_bool, ge1, off_u, slo_u);
                EMIT(4u << 16 | OpBitcast, u32, r1_u, r->p[6]);
                EMIT(5u << 16 | OpULessThanEqual, r->t_bool, le1, end_u, r1_u);
                EMIT(5u << 16 | OpLogicalAnd, r->t_bool, in1, ge1, le1);
                EMIT(5u << 16 | OpLogicalOr, r->t_bool, ok, in0, in1);
                EMIT(6u << 16 | OpSelect, r->ret, lo01, in0, r->p[0], r->p[3]);
                EMIT(6u << 16 | OpSelect, r->ret, hi01, in0, r->p[1], r->p[4]);
                EMIT(4u << 16 | OpBitcast, u32, lo01u, lo01);
                EMIT(4u << 16 | OpBitcast, u32, hi01u, hi01);
                ok_cond = ok; lo_cand = lo01u; hi_cand = hi01u;
            } else {
                uint32_t h0lu = next++, h0hu = next++;
                EMIT(4u << 16 | OpBitcast, u32, h0lu, r->p[0]);
                EMIT(4u << 16 | OpBitcast, u32, h0hu, r->p[1]);
                ok_cond = in0; lo_cand = h0lu; hi_cand = h0hu;
            }
            uint32_t sk0p = next++, sk0 = next++, sk1p = next++, sk1 = next++;
            EMIT(6u << 16 | OpAccessChain, tb_ptr_ty, sk0p, tb, tb_c0, c_i6);
            EMIT(4u << 16 | OpLoad, u32, sk0, sk0p);
            EMIT(6u << 16 | OpAccessChain, tb_ptr_ty, sk1p, tb, tb_c0, c_i7);
            EMIT(4u << 16 | OpLoad, u32, sk1, sk1p);
            uint32_t lo = next++, hi = next++, off_s = next++, v2 = next++, b64 = next++, o64 = next++, addr = next++, ptr = next++, val = next++;
            EMIT(6u << 16 | OpSelect, u32, lo, ok_cond, lo_cand, sk0);
            EMIT(6u << 16 | OpSelect, u32, hi, ok_cond, hi_cand, sk1);
            EMIT(6u << 16 | OpSelect, u32, off_s, ok_cond, off_u, c_u0);
            EMIT(5u << 16 | OpCompositeConstruct, r->t_v2u32, v2, lo, hi);
            EMIT(4u << 16 | OpBitcast, r->t_u64, b64, v2);
            EMIT(4u << 16 | OpUConvert, r->t_u64, o64, off_s);
            EMIT(5u << 16 | OpIAdd, r->t_u64, addr, b64, o64);
            EMIT(4u << 16 | OpConvertUToPtr, r->t_pptr, ptr, addr);
            uint32_t ld[8] = {(uint32_t)(4 + r->ld_nmem) << 16 | OpLoad, u32, val, ptr};
            for (int m = 0; m < r->ld_nmem; m++) ld[4 + m] = r->ld_mem[m];
            if (!hb_put(&v, ld, (size_t)(4 + r->ld_nmem))) goto oom;
            uint32_t masked = next++;
            EMIT(6u << 16 | OpSelect, u32, masked, ok_cond, val, c_u0);
            uint32_t retv = masked;
            if (r->ret != u32) { retv = next++; EMIT(4u << 16 | OpBitcast, r->ret, retv, masked); }
            EMIT(2u << 16 | OpReturnValue, retv);
            EMIT(1u << 16 | OpFunctionEnd);
            (*fns)++;
            i = r->fe + (w[r->fe] >> 16);
        } else {
            uint32_t len = w[i] >> 16;
            if (!hb_put(&v, w + i, len)) goto oom;
            i += len;
        }
    }
    #undef EMIT
    v.w[3] = next; o = v.w; *out_nw = v.n; v.w = NULL;
    goto done;
oom:
    snprintf(err, errn, "out of memory"); *fns = 0;
done:
    free(v.w); free(def);
    return o;
}
