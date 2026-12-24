# `80d9e67517c9dc1f`: control-flow comparison (old `v-c90` vs new `v-61b6`)

Counts (variant 0, from the disassemblies in this folder):

| opcode | old | new |
|---|---|---|
| OpLoopMerge | 9 | 7 |
| OpPhi | 6 | 0 |
| OpSelectionMerge | 184 | 193 |
| OpBranchConditional | 193 | 200 |
| OpGroupNonUniformShuffle | 98 | 98 |
| OpGroupNonUniformBallot | 30 | 30 |
| OpControlBarrier / OpMemoryBarrier | 0 / 0 | 0 / 0 |

Loop-by-loop (normalized IDs, matched by size):
- the big main loop (5,205 → 5,198 ops) gained `OpFunctionCall +1`, `OpBitcast +44`, `OpLoad +6` and lost `OpSelect -11`, `OpULessThan -11`, `OpIAdd -22`, `OpCompositeExtract -12`, `OpFunctionParameter -2`.
- two old loops have no counterpart in the new module: a 148-op loop containing `OpPhi` ×5, `OpConvertUToPtr`, `OpStore` ×6, nested `OpLoopMerge` ×2 (a memory-walk loop), and a 24-op loop with `OpPhi` ×2.

Interpretation:
- All `OpPhi`s are gone and the module has 334 more `OpVariable`s: consistent with a phi-to-local promotion transform in the new translation, not with lost logic.
- The new module adds function calls (`%92`, `%94`, and named `dmsh_raw_find` / `dmsh_raw_base` helpers). Part of the memory-read logic is outlined where the old version inlined it, which can account for the two loops that disappeared as loop-extraction / restructuring.
- No barrier or subgroup-count difference at all, so the "missing fence" hypothesis is not supported by this shader.
- There is no way to tell from the disassembly alone whether the loop restructuring is a regression or an optimisation. Verdict: park the `80d9…` translation theory until a per-dispatch validation can say whether the shader computes the same values.
