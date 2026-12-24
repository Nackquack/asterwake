# Community post — Resident Evil Requiem on Android / Turnip (ready to paste)

Suggested target: upstream `Link-248/asterwake` issue (Question / development topic template)
or a Discussion. Title idea:

**Resident Evil Requiem (0400A58024718000) on Adreno 830 / Turnip: Y700 bring-up (Wrenwood Street + first cutscenes working, `acee` raw-load bottleneck isolated) — branch, evidence and open work handed over**

---

## Body

Hi — I have been bringing up **Resident Evil Requiem (`0400A58024718000`)** on the Android
Asterwake replay on a **Lenovo Legion Y700 Gen 4** (Snapdragon 8 Elite / Adreno 830, 12 GB,
Android 16) with **Turnip Gen8 patched V41** (Mesa 27.0.0-devel, Vulkan 1.4.370). The fixes
and everything measured are in my fork:

- **Branch (source + docs):** https://github.com/Nackquack/asterwake/tree/y700-requiem
  (based on upstream `main` `d9d6cf75`)
- **Read first — full handoff:** https://github.com/Nackquack/asterwake/blob/y700-requiem/COMMUNITY_HANDOFF.md
- **Evidence archive (logs, screenshots, envs, notes, scripts):** https://github.com/Nackquack/asterwake/tree/y700-evidence

**Handover note:** I am not a developer — this was brought up almost entirely through AI coding
agents guided by testing on my own device and dump — and I have taken it as far as I can on my
own. I am handing the work over: the branch, handoff, evidence and scripts are yours to use,
split, rewrite or adopt however is useful. I can answer questions about what was tested and
how, re-run experiments on the Y700, and open smaller source-only PRs for whichever parts a
maintainer wants to take. I am not expecting anyone to review this whole branch at once; I
mostly need someone more skilled to take it from "runs through the first area on Turnip" to
something maintainable and fast.

### Where it is now (2026-12-24)

- **Rendering:** title, Wrenwood Street (wet asphalt, storefronts, neon signs, pedestrians,
  parked cars, reflections; no black silhouettes or missing geometry), the police-line story
  cutscene, the forklift-alley cutscene, and the controllable forklift crime-scene area with
  HUD and inventory all render correctly.
- **Continue / fixed-save reliability:** 5/5 clean cold boots on the final configuration reach
  Wrenwood and render 200+ frames with no device-lost, GPU hang, SIGSEGV/SIGABRT, OOM,
  mesh-arena overflow or shader skip. Only the known non-fatal
  `ADPF graphics pipeline session … not made (16)` `[RED]` line appears.
- **New Game reliability (still intermittent):** New Game hit a GPU hang on a persistent
  compute shader (`6e9beab8951c1c7f`, `cs_sdf.bin` var37) at both 128 and 8 workgroups. Adding
  a per-shader cap `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1` gets New Game through the initial
  video, opening cutscenes and Wrenwood street cutscene into controllable gameplay (verified
  with both auto-play and `X~4` cutscene skip), but an **intermittent loading hang remains**
  (1 of 3 clean New Game attempts hung at frame 3012; two earlier `CRASH_TRACE` /
  `PSO_ASYNC=0` runs also hung at frames 2797 / 2241).
- **Long / sustained sessions:**
  - A 16-round walking session reached guest frame 13,381, and another passed the cutscenes
    into the forklift crime-scene area (30 fps / ~29 ms GPU).
  - A **21-minute sustained Wrenwood run** (118 samples, frames 4672–16747, clean config, no
    LSFG) stayed up with zero hangs/OOMs: battery warmed 26.9 → 31.3 °C, GPU thermal zones
    50–59 °C, fps drifted 10.65 → 9.66 (frame p50 95.6 → 101.2 ms, GPU p50 90.3 → 97.6 ms,
    ~9–11 % drift). RAM saver working set plateaued at ~1.07–1.23 GiB without an eviction cliff.
- **Performance & ablations:**
  - Wrenwood Street is ~**10–13 fps native** (GPU ~80–105 ms at `512×288 → 1024×576`). The
    lighter next area holds the 30 fps cap at ~29 ms GPU. LSFG 2× (`DM_LSFG=1`, optional) gives
    13.1 game / 17.8 presented fps on the street anchor (present latency p50/p90
    101.5 / 123.2 ms vs 11.5 fps / 85.5 / 129.1 ms without).
  - **`acee113d1dc7611a` ablation suite (fixed-save anchor + 900 frames, warm GPU mean / p50 / p90):**
    - Baseline repeat `W2`: **95.5 / 90.5 / 113.4 ms** (early `W0`/`W0b`: 105.0 / 100.8 mean)
    - Skip all 121 `acee` draws (`SKIPACEE`): **88.3 / 81.7 / 104.0 ms**
    - Constant-colour `acee` SPIR-V override (`CONSTACEE2`): **88.5 / 84.5 / 104.9 ms**
    - Neutralize 29 bindless texture ops (`TEX`): **93.9 / 89.0 / 119.8 ms**
    - Neutralize 2 shuffle helpers (`SHFL`, 104 calls): **92.8 / 86.0 / 117.7 ms**
    - Remove `dmsh_raw_find` search fallback, keep physical loads (`HINTONLY`): **99.7 / 88.9 / 134.1 ms**
    - Neutralize raw-load helper `%149` physical `OpLoad` (`RAW` / `RAW2`, 462 calls): **85.5 / 81.0 / 103.7 ms** and **82.5 / 80.2 / 91.5 ms**
    - **Result:** the `acee` cost is **pixel-shader physical raw global-memory loads**, not
      draw/PSO/state overhead, not bindless texture sampling, not subgroup shuffles, and not
      the `dmsh_raw_find` table lookup.
  - **Other tuning tested:** `DM_GRAPHICS_SCALE=2` is ~14 % faster (88.5 vs 102.9 ms mean) but
    visibly softer (kept as optional; scale 1 default). Raising `RAM_BUDGET_MB=6000` /
    `KEEP_FRAMES=600` cut texture remakes by 63 % but gave no frame-time improvement → reverted
    to 5000 / 120. `DM_VK_RAWOFF_FLAT=1` was **proved exact offline** (380/380 golden
    interpreter cases across all 10 matched modules, `spirv-val` clean, permanent test added in
    `dm/tools/tests/test_vka_rawoff_flat.py`) and rendered cleanly on device, but gave no
    speedup (`RAWOFF1` 102.2 / 88.7 / 136.6 ms vs `W2` 95.5 / 90.5 / 113.4 ms) → kept at `0`.
- **Drivers tried:** V41 is the reliable one; Banners A8xx r4 renders correctly at the same
  speed but hung 2/5 cold boots; ARMSX2 axfl3-012 is faster (~19–23 fps) but skips native mesh
  draws, and its mesh-emulation path skips 16 shaders on `output built-in 7` (PrimitiveId).

### What the branch fixes

`gmem_map` host/library ABI mismatch (the original black title); `GlobalToStorage` `c[24]`
SSBO promotion (with raw-load coalescing kept); Android sparse virtual-pool placement plus
hardware sparse-residency alias buffers (`DM_VK_SPARSE_BUF=1`); persistent-thread compute
deadlock detection + coherent SSBOs + `DM_VK_CS_CAP_GROUPS=8` + per-shader cap
`DM_VK_CS_CAP_KEY=<hex>:<n>` (used for `6e9beab8951c1c7f:1`) + diagnostic
`DM_VK_CS_CAP_EXEMPT`; three Ryujinx Ampere mesh-shader translator bugs (vertex-plane stores,
`mesh_plane_load` readback, `PerPrimitiveEXT PrimitiveId`); the AB-BA lock inversion in
`vka_mem.c` that deadlocked loading; Android H.264 parameter-set handling; `DM_VK_QUAD_BFLY`
rewrite instrumentation (`DM_VK_QUAD_LOG`, `DM_VK_QUAD_MAX_SITES`); and a permanent golden
regression test for `vka_spv_rawoff_flat` (`dm/tools/tests/test_vka_rawoff_flat.py`). Details
and file map are in `COMMUNITY_HANDOFF.md`.

The final tested configuration uses `DM_VK_QUAD_BFLY=0` (QuadSwap hangs the first story
cutscene 4/4), `DM_VK_RAWOFF_FLAT=0`, and `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1`.

### Help wanted (ranked)

1. **Speeding up physical raw global-memory loads in `acee113d1dc7611a` on Turnip.** Our
   ablations narrowed the ~15 ms `acee` gap (the difference between Wrenwood's ~10–13 fps and
   the Mac's 50–60 fps / next area's 30 fps) to the 462 physical `OpLoad` calls in helper
   `%149` — not draw/state, bindless textures, shuffles, or `dmsh_raw_find` search, and
   flattening `LoadRawOff` (`DM_VK_RAWOFF_FLAT=1`) didn't help. Next step is inspecting
   Turnip/ir3 codegen on `acee` (register spills, physical storage buffer lowering, address
   coalescing / promotion) and potentially filing an upstream Turnip/Mesa issue with the SPIR-V
   module if it is an ir3 codegen cliff.
2. **Root-causing the intermittent New Game loading GPU hang.** `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1`
   gets New Game past the deterministic SDF hang, and both auto-play and `X~4` cutscene skip
   can reach Wrenwood gameplay, but 1/3 clean runs still hang during loading (~frame 2241–3012,
   75–82 draws / 13 clears). `DM_VK_PSO_ASYNC=0` did not prevent it and `DM_VK_CRASH_TRACE=1`
   omitted too many markers to name the faulting command; needs targeted dispatch/draw bisection.
3. **Naming/fixing the cutscene shader that breaks with `DM_VK_QUAD_BFLY=1`.** `DM_VK_QUAD_LOG=1`
   prints every rewritten key, site count and patched module hash; the hang is a device-lost
   after the parked-queue safety valve releases repeated waits. Finding the shader would let
   the Quad rewrite be narrowed or fixed.
4. **Validating beyond the forklift crime scene** (later areas/cutscenes) and testing system
   Qualcomm separately (unusable geometry in earlier tests).

### Notes

- The branch is source-only per the repo's contribution rules: no `dmsh_xlate_bin` binaries,
  no shader library, no `dmsh_chain.lock` or generated chain headers. Rebuild/regenerate
  steps are in the handoff; the vendored `dm/third_party/ryujinx` mesh fixes are included
  (upstream vendor bump still to do).
- The evidence branch has sanitized session notes (2026-12-21 through 2026-12-24), all `env`
  files, 139 gzipped full logs, 224 WebP screenshots, sustained thermal/memory TSVs, golden
  `RAWOFF_FLAT` verification output, benchmark/New-Game scripts, and analysis notes. No game
  files, keys or dump links are included.
- If this belongs in smaller pieces: the translator fixes, the Android replay fixes, the host
  platform fixes, the `RAWOFF_FLAT` regression test and the Requiem profile/docs can be split;
  the vendored `dm/third_party/ryujinx` changes need the project's normal vendor-bump route
  rather than a direct PR.
