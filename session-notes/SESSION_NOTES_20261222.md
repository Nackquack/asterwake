# Resident Evil Requiem (`0400A58024718000`) — Session Notes (2026-12-22)

## Status: FULL WRENWOOD STREET RENDERING & ZERO GPU HANGS ACHIEVED!

Verified end-to-end on Lenovo Legion Y700 Gen 4 (`TB322FC`, Snapdragon 8 Elite / Adreno 830, Turnip Gen8 patched V41, Android 16 SDK 36, USB ADB `<device-serial>`):
- **Visuals:** 100% complete Wrenwood Street — rain-slicked street asphalt and sidewalks with specular neon reflections, metal subway grates, storefronts, glowing "Grill Fountain" neon sign, elevated train tracks, awnings, planters, bollards, pedestrians with umbrellas, and solid close-up parked car body shells (verified walking right up to the parked car and looking around).
- **Stability & Thermals:** Zero GPU hangs, zero `[RED]` buffer/shader/switch errors, ~3.6–3.9 GiB App RAM, 22–26 °C battery temperature.
- **Standalone Clean Deployment:** All 1,396 fixed mesh shaders are spliced directly into `<case>/android-pack/shaders/v-b5a837f4ba21/dmsh_vk.lib` (74,344 total shaders, 3.0 GiB) and pushed to the Y700; clean production APK installed (`nxnative-android-requiem.apk`, 32 MB) with Turnip defaults built in (no temporary layer files or debug overrides required).

---

## Summary of All 4 Root Causes Solved

### 1. Sparse Virtual Pool Collision & Hardware Sparse Residency `VkBuffer`s (Fixed Black Silhouettes & All Buffer Errors)
- **Root Cause:** NVN virtual memory pools collided in `vrun_set` / `phys_fd` on Android, leaving `PhysicalStorageBuffer` reads unmapped or zeroed.
- **Fix:** Disabled Android `phys_fd` / `vrun_set` placement collision, routed sparse reads through `nvn_sparse_read` / `vka_buffer_run`, placed `NVN_STORAGE_CLASS_BUFFER` (`0x100`) mappings in `nvnMemoryPoolMapVirtual`, and backed virtual buffer ranges with 1 GiB hardware sparse residency aliased `VkBuffer`s (`DM_VK_SPARSE_BUF`, default `1`).
- **Files:** `dm/gfx/nvn/hle_nvn.c`, `dm/gfx/vk_android/{vka.h,vka_dev.c,vka_mem.c,vka_sparse.c,vka_draw.c,vka_memu_draw.inc,vka_tbuf.c,vka_exec.c}`.

### 2. Automatic Persistent-Thread Compute Shader Detection & Workgroup Capping (Fixed All GPU Hangs & Restored Cityscape)
- **Root Cause:** RE Engine dispatches 128 workgroups of persistent-thread work-stealing culling compute shaders (`80d9e67517c9dc1f`, `cc1baed32a8ed2e1`, `1f04c3015cadf50e`, `f0fccfe78c982eda`, `0d9d7953d2910767`, etc.) that spin on global atomics without using `WorkgroupId`/`GlobalInvocationId`/`NumWorkgroups`. Adreno 830 has fewer than 16 resident concurrent workgroup slots for these ~57k-word shaders (16 groups immediately deadlocked; 8 groups is 100% stable across 3,300+ frames).
- **Fix:** Auto-detected persistent-thread atomic-loop compute shaders in `vka_spv_atomic_coherent` (`OpLoopMerge` + SSBO spin/queue atomics `OpAtomicExchange`/`OpAtomicCompareExchange`/`OpAtomicUMin` (opcode `237`) with no `WorkgroupId`/`GlobalInvocationId`/`NumWorkgroups`), marked their atomic SSBOs `Coherent` (`DM_VK_CS_COHERENT`, default `1` on Turnip), and capped `groupCountX` to `8` (`DM_VK_CS_CAP_GROUPS`, default `8` on Turnip).
- **Files:** `dm/gfx/vk_android/{vka_spvpatch.h,vka_spvpatch.c,vka_shader.c,vka.h,vka_draw.c,vka_switches.h}`, `docs/env_switches.tsv`.

### 3. Three Interlocked Bugs in the Switch 2 (Ampere) Mesh Shader Translator (Fixed Missing Street Asphalt, Sidewalks & Close-Up Car Shells)
- **Diagnosis:** RE Engine uses a Nanite-style dual Visibility Buffer rasterizer: small/distant triangles are rasterized by a 64-bit `R64ui` software compute rasterizer (`bea118b662592711`), while large close-up triangles (street asphalt, sidewalks, close-up car shells, close storefront walls) are routed to hardware mesh shaders (`a49d4efddc2ac108`, `b08c2a342afbf2ff`, `79b119d7249bf9f3`, `616efdac6d54f948`, `0fbbe8162e98d9c6`). Every hardware mesh shader was producing 0 pixels due to 3 bugs in `Ryujinx.Graphics.Shader`:
  1. **`InstEmitAmpereMesh.cs`:** `case AStageWindow.VertexPlanes:` in the first (load) `switch` had no `if (load)` guard, so every `0x927 mode 0xf800` vertex-output store across all 1,399 mesh shaders executed a dummy load into `R0` and returned early without emitting a single `mesh_plane_store`.
  2. **`CodeGenContext.cs` + `Instructions.cs` + `SpirvMeshEntry.cs`:** `a49d` and `b08c` read back their written vertex positions via `0x923 mode 0xf800` for per-triangle backface culling. Added `MeshPlaneLoad` (`mesh_plane_load`) backed by the workgroup `vertexCopy`/`primCopy` arrays instead of reading out-of-bounds from the 1-word dummy `mesh_vertex_planes` array.
  3. **`SpirvMeshEntry.cs`:** Per-primitive `BuiltIn PrimitiveId` (SPH `h2[0x35] & 1`, plane code `-3`, used by 1,346 of 1,399 mesh shaders to pass the Visibility Buffer ID to fragment shaders like `6c47597348ba33c1`) was dropped as `NoOutput`. Now emitted as `PerPrimitiveEXT BuiltIn PrimitiveId` (`int[maxPrimitives]`, `mesh_prim_id`).
- **Validation & Packaging:** Rebuilt `dmsh_xlate`, updated `dmsh_chain.lock`, `dmsh_chain.h` (`d657f1d6ebb4`), and `dmsh_chain_vk.h` (`b5a837f4ba21`), translated and `spirv-val --target-env vulkan1.3`-validated 1,396/1,399 mesh shaders (only 3 rare `0x927 mode 0xb800` shaders skipped), and spliced them into the standalone 74,344-shader `v-b5a837f4ba21/dmsh_vk.lib`.

---

## Performance Notes & Future Optimization Opportunities
- Removing `TU_DEBUG=nolrz,sysmem` and `DM_VK_CRUMBS=1` cut GPU frame time from ~166 ms (~7 fps) down to ~83–98 ms (~9–11 fps).
- `DM_VK_GPUPROF=2` breakdown (~83–114 ms total GPU time):
  - **74 ms (~66%)** is in just 3 G-buffer passes (`#103`: `2da17d47436fbe3a`/`aeb2a4963bb6bc93` 26.6 ms — 18 draws with **66 `OpGroupNonUniformShuffle`s** each; `#99`: `92826eeaf76960b7` 25.0 ms — 510 draws; `#101`: `5352eb7b47806ec7` 22.5 ms — 414 draws).
  - Mesh passes (`a49d`/`b08c`/`79b1` + `8d6c`): ~9.5 ms total.
  - Compute dispatches (all culling + Hi-Z + software rasterizer): ~11–13 ms total.
  - Note: `DM_VK_HALF_BCAST=208` (enabling half-bcast on all fragment shaders) stalled during loading; targeted fragment shuffle optimization on just `2da17d47436fbe3a`/`aeb2a4963bb6bc93` (or Turnip compiler improvements / LSFG frame generation) is the main lever to push from ~10–11 fps toward 25–30 fps.

## Archived Artifacts
- Screenshots:
  - `screenshots/wrenwood_before_meshfix_20261222.png`
  - `screenshots/wrenwood_after_meshfix_20261222.png`
  - `screenshots/wrenwood_walk_verified_20261222.png`
  - `screenshots/wrenwood_final_clean_20261222.png`
- Log: `logs/final-clean-20261222.log`
- Final APK: `<case>/nxnative-android-requiem.apk`
- Final Shader Library: `<case>/android-pack/shaders/v-b5a837f4ba21/dmsh_vk.lib`

---

## Update 2 (2026-12-22 Evening) — Loading Deadlock Fixed & FPS / Image Clarity Optimization

### 5. Fixed AB-BA Mutex Deadlock on "Facing the Past" Loading Screen
- **Symptom:** After cleaning `env.txt` (re-enabling default `DM_VK_ENC=1`, `DM_VK_UPLOAD_BATCH=1`, `DM_VK_PSO_ASYNC=1`), loading into Wrenwood frequently froze forever on the **"Facing the Past" (`LOADING`)** screen right as virtual pool `0x401f4effc8` mapped `0x10080000..0x10200000`, with every process thread in `S<` / `0.0%` CPU (also the true cause of the earlier `170718.log` `DM_VK_HALF_BCAST=208` stall!).
- **Root Cause:** Textbook AB-BA lock inversion between `g_vp_mu` (`dm/gfx/nvn/hle_nvn.c`) and `g_vb_mu` (`dm/gfx/vk_android/vka_mem.c`):
  - `vk-enc` called `vka_mem_chunks()` → `nvn_sparse_walk_buf_pools(vbuf_ensure_cb)` (**`g_vp_mu` → `g_vb_mu`**).
  - `vk-replay`/`vk-upload` called `vks_queue_locked()` → `vka_vbuf_collect()` (**`V.qmu` → `g_ks` → `g_vb_mu` → `g_vp_mu`** via `nvn_sparse_walk_runs`).
- **Fix (`dm/gfx/vk_android/vka_mem.c`):**
  - Replaced `vbuf_ensure_cb` with a lock-free stack snapshot (`vbuf_pool_snap_cb`), so `vka_mem_chunks()` snapshots pool ranges under `g_vp_mu`, releases `g_vp_mu`, then acquires `g_vb_mu` alone.
  - Updated `vka_vbuf_collect()` to snapshot active `g_vbuf[]` descriptors under `g_vb_mu`, release `g_vb_mu`, call `nvn_sparse_walk_runs()` with zero `g_vb_mu` held, then re-lock `g_vb_mu` to diff & queue pending binds.
  - Result: `g_vp_mu` and `g_vb_mu` are never nested in either direction. Rebuilt and installed APK (`nxnative-android-requiem.apk`), verified clean load into Wrenwood on Boot 1 (`0400A58024718000-20261222-174715.log`).

### 6. Baseline Diagnosis of Grainy Image & Low FPS (~9–11 FPS)
- **Baseline (`174715.log` + `170449.log` `DM_VK_GPUPROF=2`):**
  - **FPS / GPU time:** `8.6–10.6 fps`, **`GPU 83–115 ms`** (CPU idle waiting on GPU fences `80–119 ms` — 100% GPU-bound).
  - **Why grainy:**
    1. `DM_OPMODE=0` + `DM_GRAPHICS_SCALE=2` + ~100 ms GPU time causes RE Engine dynamic resolution to drop to **`426×240`** internally → **`852×480`** DLSS output, stretched with launcher **`bilinear`** to `3040×1904`.
    2. `DM_VK_TEX_SOFT=1` + `DM_VK_TEX_SOFT_LEVELS=3` strips 3 mip levels (`1/64th` texels) despite **>2.3–3.2 GiB free RAM** (`App 3.6 GiB`).
    3. `DM_VK_DLSS=3` (GSR2) + launcher `bilinear` instead of temporal FSR 3.1 (`DM_VK_DLSS=4`) / SGSR1 display upscaler.
  - **Why slow (top GPU bottlenecks):**
    - 3 G-buffer passes at `426×240` take **`51 ms` (62% of frame)**: `#109` (`2da17d47436fbe3a`/`aeb2a4963bb6bc93` 27.6 ms, 18 draws), `#107` (`5352eb7b47806ec7` 14.0 ms, 380 draws), `#105` (`92826eeaf76960b7` 9.3 ms, 501 draws).
    - Disassembly of `2da17d47436fbe3a` (`dmsh_vk.lib`): 236 KiB SPIR-V, 14,115 lines, 750 function/private vars, `f16=0`, 66 `OpGroupNonUniformShuffle`s, 164 calls to `%143` (bounds-checked raw global memory load), 18 calls to `%139` (2-entry address cache).

### 7. Systematic Tuning Benchmark Table (In Progress)
| Run | Key Changes vs Baseline | Internal / Out Res | Wrenwood FPS | GPU ms (GPUPROF) | App RAM | Visual Quality / Notes |
|---|---|---|---|---|---|---|
| **Baseline** (`174715.log`) | Clean `env.txt` (`OPMODE=0`, `SCALE=2`, `TEX_SOFT_LEVELS=3`, `DLSS=3`, `bilinear`, no `HALF_BCAST`/`FP16`/`RAWLOAD`/`ADPF_SPAN_ANY`) | `426×240` → `852×480` | `8.6–10.6 fps` | `85–115 ms` (`#109` 27.6ms) | `3.6 GiB` | Very grainy, soft textures, stable |
| **Exp 1** (`175510.log`) | **FPS Boost Stack:** `DM_VK_HALF_BCAST=208`, `TU_DEBUG=fp16`, `FD_MESA_DEBUG=fp16`, `DM_VK_RAWLOAD=1`, `DM_VK_ADPF_SPAN_ANY=1` | `426×240` → `852×480` | **`11.3–14.0 fps`** (drops to 9.8 when NPC fills screen) | **`65.7–79.2 ms`** (**`#113` 27.6ms → 6.5–8.4ms, 3.5× faster!**) | `3.7 GiB` | **ZERO regressions, ~25–35% faster!** Note: `DM_VK_RAWLOAD=1` refused (`opcode 57`) |
| **Exp 2** (`175845.log`) | **Clarity + Upscaler Stack:** `DM_VK_TEX_SOFT=0` (Full textures), `DM_GRAPHICS_SCALE=0`, `DM_VK_DLSS=4` (FSR 3.1, ~1.4 ms), `DM_VK_PRESENT_SCALE=sgsr1`, `DM_VK_HALF_BCAST=241`, `TU_DEBUG=fp16`, `FD_MESA_DEBUG=fp16`, `DM_VK_ADPF_SPAN_ANY=1` | **`640×360` → `1280×720`** (2.25× pixels + 64× texels!) | `8.0–9.9 fps` (same FPS as 240p baseline!) | `94.6–107.8 ms` (`#111` 29.7ms, `#113` 14.2ms, `#109` 13.5ms, compute 21.8ms) | **`3.4 GiB`** | **MASSIVE visual upgrade!** Signs ("DELI GROCERY", "Grill Fountain", bus sign) razor-sharp & readable, way less grain! Archived: `screenshots/exp2_clarity_fsr31_20261222.png` |
| **Exp 3** (`180321.log`) | Same as Exp 2 with `DM_GRAPHICS_SCALE=1` (middle resolution) | **`512×288` → `1024×576`** | `9.4–11.8 fps` (up to `13.0 fps` on 76.8ms frames) | `76.8–101.8 ms` (`#111` 31.5ms, `#109` 16.4ms, `#113` 10.4ms, compute 20.9ms) | `~3.5 GiB` | Very clean & sharp, ~15–20% faster than 720p. Archived: `screenshots/exp3_scale1_fsr31_20261222.png` |
| **Exp 4** (`180629.log`) | Exp 3 + `DM_VK_RC_GPU=1`, `DM_VK_REPLAY_HOT=1`, `DM_VK_PUSH_DELTA=1`, `DM_LOG=perf,sync,shader` | `512×288` → `1024×576` | `9.4–12.0 fps` (`11.1 fps` avg) | `p50/p90 80.4/99.3 ms` (`#113` 3.7ms!) | `~3.6 GiB` | Confirmed KGSL GPU clock floor = 100%, `HALF_BCAST=0xf1` active, only 1 occlusion report/frame (`RC_GPU` no win) |
| **Exp 5** (`180856.log`) | Exp 3 without `TU_DEBUG=fp16` + **`DM_LSFG=1` (`2×` Frame Gen)** | `512×288` → `1024×576` | `9.9–12.0` game / **`20.8–24.0 presented`** (menus 29→58) | `87.9 ms` (same without `fp16`) | `~3.6 GiB` | `fp16` was neutral (`HALF_BCAST` did all the work); LSFG 2× works cleanly! |
| *(Next: Exp 6 — BIG CODE FIX!)* | **New `vka_spv_quad_bfly` (`DM_VK_QUAD_BFLY=1`):** replace all 18–104/px `SHFL.BFLY` `(1/2/3, 7171/7199)` helper calls in `#109`/`#111`/`#113`/`#177` with 1-cycle `OpGroupNonUniformQuadSwapHorizontal/Vertical/Diagonal` | `512×288` → `1024×576` & `640×360` → `1280×720` | TBD | TBD | TBD | **ROOT CAUSE OF 60+ ms G-BUFFER COST!** Every top FS (12/12) had 18–104 `OpGroupNonUniformShuffle` rotate loops per pixel! |
| *(Next: Exp 3)* | **5-Boot Reliability Stress Test** on winning config | TBD | TBD | TBD | TBD | Must pass 5/5 cold boots + walk test |


---

## Update 3 (2026-12-22 Late) — `DM_VK_QUAD_BFLY` A/B: full rewrite loses, 64-site cap wins, 5/5 boots

**Device status:** Y700 `<device-serial>`, game force-stopped at the end of the runs. The save was only ever read through the app's own backup/restore; nothing was deleted.

### Why the earlier A/B could not settle it
The Wrenwood intro is a **time-driven scripted walk**: captures taken a different number of seconds after the load show the player at a different point, so whole-frame GPU times from different runs were comparing different scenes (and `Continue` loads whatever autosave was newest, which changes during play). The first unarchived log of this session, `0400A58024718000-20261222-181611.log`, was pulled and archived as `logs/0400A58024718000-20261222-181611.log` with `envs/env-20261222-181611.txt`.

### Reproducible method
1. The launcher's **Saves › Back up saves** made a fixed snapshot at 21:44 (`<sd>/Games/Switch 2/save-backups/0400A58024718000/20261222-214451`). Restoring it twice in a row and diffing the manifests gave identical SHA-256 hashes: the restore is byte-exact.
2. Every run restores that snapshot, cold-starts the app, loads `Continue`, and then does nothing else.
3. The first G-buffer pass (`18 draws`, shape `512x288x1 c0:64 c1:43 c2:64 c3:92 c4:37 d:124`) is the anchor; the measurement waits until guest frame **anchor + 900**, so both arms profile the same animation state.
4. `DM_VK_GPUPROF_SPLIT=1` then times each pixel key individually (`capture` is limited to 112 frames by its ring; `stats` gives the last-60-frame average).

### Instrumentation added
- `DM_VK_QUAD_LOG=1` lifts the 16-line log budget of the rewrite and prints key, site count and the patched module's FNV hash.
- `DM_VK_QUAD_MAX_SITES=<n>` leaves a shader alone when more than n calls would be rewritten.
- Both are in `vka_switches.h` and `docs/env_switches.tsv`; the APK was rebuilt and installed (SHA-256 `c926702058303f13096db9544fc0c726f2d2ff116a95cdaa6e2d80aa21b05f63`; the previous one is kept as `nxnative-android-requiem-prequadlog.apk`, `cd28fd6f…`).

### What the full rewrite list showed (`logs/A5.log`)
All four shaders the handoff named are rewritten: `2da17d47436fbe3a` 3 sites, `aeb2a4963bb6bc93` 19, `5352eb7b47806ec7` 18, `92826eeaf76960b7` 58. But two dominant shaders are rewritten too: **`acee113d1dc7611a` (104 sites)** and **`566203364a3705ca` (78)**. The old capped log never showed them.

### Results (per-draw GPU ms, two runs per arm unless noted)
| shader (sites) | QUAD=1 | QUAD=0 | verdict |
|---|---|---|---|
| `2da…` (3) | 0.69, 0.79 | 1.10, 0.99 | ~30 % faster |
| `5352…` (18) | 0.0146, 0.0144 | 0.0156, 0.0166 | ~10 % faster |
| `9282…` (58) | 0.0481, 0.0500 | 0.0543, 0.0537 | ~10 % faster |
| `acee…` (104) | 0.293, 0.270 | 0.104, 0.174 | **2–3× slower** |
| `5662…` (78) | 3.17, 1.06 | 0.344, 0.344 | **much slower** |

Pass totals at the fixed offset:
- 18-draw G-buffer pass (`d:124`): QUAD=1 **8.1–8.5 ms** against QUAD=0 **10.9–11.9 ms** (≈25 % faster), repeatable across 5 A and 4 B samples.
- Big material pass (`d:130`): QUAD=1 **87.3 ms** against QUAD=0 **48.7 ms** uncapped (a loss), but **51.1 against 55.1 ms** with `DM_VK_QUAD_MAX_SITES=64` (a small win).

**Why many sites are slower is open.** The suspicion is discard / helper invocations: a quad operation keeps the whole quad alive, so a material shader full of early-outs loses its early kill. A site-count limit is a proxy, not the cause.

### Final configuration on the Y700
`DM_VK_QUAD_BFLY=1`, `DM_VK_QUAD_MAX_SITES=64`, `DM_VK_QUAD_LOG=0` (everything else unchanged from the 22-minute run).

### 5-boot reliability test (`logs/rel-boot1..5.log`)
5/5 cold boots restored the save, loaded into Wrenwood, reached the G-buffer pass and rendered 200+ frames: no device-lost, GPU hang, SIGSEGV/SIGABRT, OOM, mesh-arena overflow or shader skip. One boot logged `GPU: fence 3685 not reached after 2.0 s` during loading and recovered; every boot logs the known `ADPF graphics pipeline session … not made` warning.

### Next
- Test the discard hypothesis (skip the rewrite in modules that can discard) instead of the site-count proxy.
- The dominant cost is still `acee…` (the G-buffer material shader): 12–40 ms depending on the run. Profile within its pass before more global experiments.
- Whole-game validation is still Wrenwood only.

### Archived
`logs/0400A58024718000-20261222-181611.log`, `logs/quadA1.log`, `logs/A2.log` … `logs/A8.log`, `logs/B1.log` … `logs/B6.log`, `logs/A3-split.log`, `logs/rel-boot1..5.log`, `screenshots/{A2,A3,A4,A5,A7,A8,B1,B2,B3,B4,B5,B6,quadA1}.png`, `envs/env-A*.txt`, `envs/env-B*.txt`.

---

## Update 4 (2026-12-23) — rawload DontInline on Turnip, and a split-free check of Quad

### DontInline gate: measured, then reverted
`rawload_dontinline()` (marks raw-load helpers `FunctionControlDontInline` for Qualcomm's inliner) was gated to Qualcomm only and measured with the same fixed save and frame anchor, `DM_VK_QUAD_BFLY=1`, `DM_VK_QUAD_MAX_SITES=64`:

| d:130 material pass, per draw | runs | median |
|---|---|---|
| marking kept on Turnip | A7 0.0543, A8 0.0521, B6 0.0563 | **0.0543** |
| marking removed on Turnip | A9 0.0669, A10 0.0643, A11 0.0632 | **0.0643** |

The three removed samples are tightly clustered and all worse. A control ON run afterwards (A12) came out at 0.1122, worse than everything, which shows how much the device drifts over a long session (thermal / clock), so the ~18 % difference cannot be separated from drift. Result: **inconclusive, not adopted**. The call is unconditional again (the Qualcomm rationale is unchanged), and no `DM_VK_RAWDONT` switch was added.

### Split-free whole-frame check (`logs/C_B1.log`, `logs/C_A1.log`)
Same anchor, four 112-frame captures each, `DM_VK_GPUPROF_SPLIT` off:
- `QUAD=0`: warm p50 **88.1 ms**, p90 129.8, mean 99.3; stats GPU 80.8 ms.
- `QUAD=1`, MAX_SITES=64: warm p50 **95.8 ms**, p90 143.3, mean 105.9; stats GPU 121.1 ms.

No ordering is confirmed: the difference is within the run-to-run drift (an earlier pair, A2/B2, went the other way). The 18-draw G-buffer pass consistently favours the rewrite (8.1-8.5 against 10.9-11.9 ms over 5 A and 4 B samples, split and normal pass lines), but it is a small part of the frame. Per the agreed rule, no further optimization is based on the split numbers; `MAX_SITES=64` is kept as a safety cap, not as a proven frame-level win.

### Device state
Game force-stopped, USB stay-awake off. Final env: `DM_VK_QUAD_BFLY=1`, `DM_VK_QUAD_MAX_SITES=64`, `DM_VK_QUAD_LOG=0`. Installed APK SHA-256 `91b1cc6953e98f6bf72b703a2713adb8c3a8010fb5b6a3f407e59b6c66c931d9`.
