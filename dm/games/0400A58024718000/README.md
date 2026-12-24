# Resident Evil Requiem (`0400A58024718000`)

Switch 2, Capcom's RE Engine, Havok and Wwise. SDK 20.5.15 (`Ounce`, the same `sdk` build ID as Resident Evil 7 Biohazard Gold Edition), NVN2 API 231.30. The tested NUP stores its complete build as `v0` with no display version metadata and one DLC (`0400A58024719002`, `re_dlc_000.pak`).

## What it needs

| Setting | Why |
|---|---|
| `modules main sdk` | These modules and the host's hooks supply the game's imports. `subsdk0` and `subsdk1` (C / libc) are unused. |
| `mem_reserve 0xA28000000`, `mem_alias 0xA00000000`, `mem_stack 0x10000000` | Startup reservations reach 39.02 GiB into the alias region: 32.00 GiB at `main+0x38a67fc` and 6.88 GiB at `main+0x3c0eefc`. The heap check measured 0.12 GiB. |
| `app_pool 0x240000000`, `sys_resource 0x2800000` | The Switch 2 application pool is 9 GiB. The NPDM declares 40 MiB of system resource, enabling virtual address memory. |
| `romfs_marker re_chunk_000.pak`, `zip_store .pak:.metallib`, `shader_groups re_chunk=sdf` | Six RE Engine PAKs (28.32 GB) plus DLC `re_dlc_000.pak` hold [SDF and OCIO shader definitions](../../../docs/reference/shaders.md#sdf-definitions-in-re-engine-paks). Patch PAKs `patch_002`–`patch_006` use KPKA 4.2 feature `0x60` (`KPKA_BLOCKS \| KPKA_HASH_TABLE`). |
| `depth_mode zero` | The game selects near = 0 at NVN device initialization. |

The profile uses the shared host and rewriter, with no game-specific cuts or host patches. [Game profile](game.tsv)

## Mac validation

Tested on an Apple M6 (16 GB, macOS 27.2.1, Xcode 27.2) in a 1920×1080 window with MetalFX temporal scaling (`960×540` → `1920×1080`), audio enabled, and the prebuilt Metal 4 pipeline archive (`DM_PSO_PREPARE=0`).

- **Cold first start through title and opening cutscenes:** reached Initial Settings, the title screen (**60.0–61.1 fps**, frame time p50 16.64–16.67 ms, GPU p50 6.05–8.09 ms, residency set ~4.28–4.40 GB), New Game (Standard Modern), the opening dossier cutscene (**57.3 fps**), the rainy street cutscene (**55.2–60.0 fps**, GPU p50 12.6–16.3 ms), and the first controllable Wrenwood Street scene ("Move (L)").
- **Controllable Wrenwood Street gameplay (continued from autosave):** stood and walked down the rainy street with camera rotation, subtitles, and Pause menu (`Plus`), with clean 1080p rendering and zero `[RED]` lines during gameplay. On chain `d6f20c636b91`, walking across nine 300-frame windows averaged **52.1 fps** (**48.3–56.9 fps**, frame time p50 **17.33–19.89 ms**, GPU p50 **17.22–19.70 ms**, residency set 9.15–9.74 GB, guest alias mapped 5.50 GB); standing at the autosave start (`ab2.log`, 7 windows) averaged **57.3 fps** (**53.4–59.7 fps**, GPU p50 **16.71 ms** avg / **15.89–17.85 ms**, `5c+d` G-buffer **4.43 ms** avg / **8.92 ms** max). After fixing uncoalesced raw global loads (chain `2f92375343cc`, 14,004 Wrenwood Street + paired shaders rebuilt, 0 failed), the same standing autosave (`after2.log` / warm-archive `after3.log`) dropped `5c+d` G-buffer to **3.36 ms** avg / **5.44 ms** max (**2.58 ms** avg warm) and GPU p50 to **15.64 ms** avg (**14.83–16.80 ms**; **15.17 ms** warm), reaching **16.57 ms** median frame time and **59.4–59.8 fps** on warm windows with identical visuals.

## Android / Y700 validation

Tested on a Lenovo Legion Y700 Gen 4 (Snapdragon 8 Elite / Adreno 830, 12 GB RAM, Android 16)
with **Turnip Gen8 patched V41** (Mesa 27.0.0-devel, Vulkan 1.4.370). The branch `y700-requiem`
brings this game to correctly rendered, controllable Wrenwood Street, the police-line story
cutscene, the forklift-alley cutscene and the controllable forklift crime-scene area (HUD and
inventory), with **5/5 clean cold boots** on the final configuration.

- **Final settings:** `DM_VK_QUAD_BFLY=0` (the QuadSwap rewrite hangs the first cutscene 4/4;
  see [Quad entry](../../../docs/reference/shaders.md#quad-butterfly-shuffles-rewritten-as-quad-swaps-a-win-in-few-site-shaders-a-loss-in-many-site-ones)),
  `DM_VK_MESH=1`, `DM_VK_SPARSE_BUF=1`, `DM_VK_CS_COHERENT=1`, `DM_VK_CS_CAP_GROUPS=8`,
  `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1`, `DM_VK_HALF_BCAST=241`, `DM_VK_RAWOFF_FLAT=0`,
  `DM_GRAPHICS_SCALE=1`, `DM_VK_TEX_SOFT=0`, `DM_VK_DLSS=4`, `DM_VK_PRESENT_SCALE=sgsr1`.
  `DM_LSFG=1` (2×) is optional (13.1 game / 17.8 presented fps on the street anchor, p50/p90
  present latency 101.5/123.2 ms, versus 11.5 fps / 85.5/129.1 ms without).
- **Performance:** Wrenwood Street ~10–13 fps native (GPU ~80–95 ms at 512×288 → 1024×576),
  dominated by the `acee113d1dc7611a` material pass; the next area holds the 30 fps cap at
  ~29 ms GPU.
- **Other drivers:** Banners A8xx r4 renders correctly at the same speed as V41 but hung on
  2/5 cold boots; ARMSX2 axfl3-012 is faster but skips native mesh draws and its mesh-emulation
  path skips 16 shaders on `output built-in 7` (PrimitiveId).

- **2026-12-24 — New Game hang and anchored ablations:**
  - New Game (initial video path) hung on a new persistent compute shader `6e9beab8951c1c7f`
    (`cs_sdf.bin` var37) at 128 and 8 workgroups; `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1`
    gets through the initial video/opening cutscenes to the Wrenwood street cutscene. The
    other five persistent compute shaders stay at `DM_VK_CS_CAP_GROUPS=8`. Skipping the shader
    avoids the hang but corrupts street rendering.
  - Fixed-save anchored Wrenwood benchmarks (2 runs each): baseline warm mean 102.9 ms
    (p50 96.5, p90 138.3); `DM_GRAPHICS_SCALE=2` 88.45 ms (p50 84.75, p90 114.35, ~14 % faster
    but visibly softer → keep scale 1); `RAM_BUDGET_MB=6000, KEEP_FRAMES=600` reduced image
    evictions/rebuilds (made-again 122 vs 334 avg) but did not improve frame time → reverted
    to 5000/120; skipping the 121 `acee113d1dc7611a` draws per frame cuts to 88.3 ms (p50 81.7),
    and replacing `acee` with a constant-colour shader via `DM_VK_SPV_OVERRIDE` gives 88.5 ms
    (p50 84.5, p90 104.9) → the cost is `acee` pixel-shader execution, not draw/state overhead.
  - Still open: pressing X to skip the long opening cutscene hung at frame 5551 (240-draw
    submission); thermal measurements on short runs were 25.5–29.1 °C battery (41.8–45.3 °C
    sysfs zones), no sustained-session thermal test yet.

- **2026-12-24 follow-up (stability):** New Game auto-played through the opening to
  controllable Wrenwood once (`newgame_autoplay_success_20261224.log`, 1 `[RED]`), but two
  further fresh New Game runs with the same `6e9beab8951c1c7f:1` cap hung before the cutscene
  (frames 2797 and 2241). Crash trace markers were too sparse to name the faulting command
  (348k/82k omitted); `DM_VK_PSO_ASYNC=0` did not help (hung earlier). The X-skip hang at
  frame 5551 could not be reproduced because those runs died earlier. So `6e9beab8:1` is a
  partial workaround, not a complete fix; the New Game loading hang remains intermittent.
- **2026-12-24 selective `acee` ablations (fixed-save anchor, warm mean/p50/p90 ms):**
  baseline repeat `W2` 95.5/90.5/113.4; `TEX` (29 image sample/fetch results → null)
  93.9/89.0/119.8; `SHFL` (2 shuffle helpers `%152`/`%153` → input value) 92.8/86.0/117.7;
  `RAW` (raw-load helper `%149` physical load → null, repeated) 85.5/81.0/103.7 and
  82.5/80.2/91.5; constant-colour 88.5/84.5/104.9; skip-`acee`-draws 88.3/81.7/104.0.
  Raw global-memory loads dominate; texture/shuffle neutralization is small/noisy.
  New Game with `DM_VK_CRUMBS=2` also survived `X~4` (frame 8101+); the earlier X-skip
  hang is likely the intermittent loading hang.
- **2026-12-24 sustained run, lookup/load split, `RAWOFF_FLAT` proof, clean New Game:**
  - 21-minute fixed-save Wrenwood session (118 samples, frames 4672–16747): battery
    26.9→31.3 °C, GPU zones 50–59 °C, no hang/fence timeouts; fps 10.65→9.66, frame p50
    95.6→101.2 ms, GPU p50 90.3→97.6 ms (~9–11 % drift). Texture cache working set
    ~1067–1225 MiB; evicted/remade grew to 4321 (1199 MiB) / 955 (356 MiB) without an FPS
    cliff.
  - `HINTONLY` raw-lookup fast-path ablation (keeps all physical loads, removes search):
    GPU 99.7 ms mean / 88.9 p50 / 134.1 p90 vs `W2` 95.5/90.5/113.4 → the cost is the
    physical raw-memory loads, not lookup/binary search.
  - `DM_VK_RAWOFF_FLAT` proved offline: golden interpreter comparison (both entries,
    boundaries, OOB/sink masking, unaligned/32-bit carries) 380/380 cases for all 10
    matched modules from `dmsh_vk.lib` (acee/5662/e098 variants), `spirv-val` clean, new
    unit test `dm/tools/tests/test_vka_rawoff_flat.py`. Single device check `RAWOFF1`
    rendered cleanly but was not faster (GPU 102.2/88.7/136.6 vs 95.5/90.5/113.4, 12
    GPU-wait `[RED]` lines) → kept `RAWOFF_FLAT=0`.
  - Clean New Game attempts without breadcrumbs (`6e9beab8:1`): `ng1` auto-play survived
    to frame 9121 (clean Wrenwood street screenshot); `ng2` hung during loading at frame
    3012 (77 draws, 13 clears); `ng3` sent `X~4` at frame 5401 and survived past frame 5551
    to 8461. Intermittent loading hang remains (1/3 clean attempts).
- **Full handoff, fix list, and open work:** [COMMUNITY_HANDOFF.md](../../../COMMUNITY_HANDOFF.md).

## Shaders

The split extracted 74,956 shaders (35,096 pixel, 27,401 vertex, 10,942 compute, 1,411 mesh, 41 domain, 35 hull, 30 geometry) and 118,864 variation pairs, matching all 908 unique shader keys in `pso_manifest.tsv.gz`. On chain `d6f20c636b91`, 74,952 of 74,956 shaders compiled for Mac, and the pipeline prebuild compiled 116,322 of 118,864 variation pairs (0 failed) plus all 1,019 prewarm manifest lines (699 render, 242 compute, 78 mesh; 0 failed).

Four domain shaders (`206fe7b9cf850198`, `367e59da4ff9e01d`, `45d00484d7b857e6`, `faac697e6b9500e2`, all from `re_chunk_000.pak.patch_005.pak#1c1050915a04f972`) failed Metal compilation with `use of undeclared identifier '_0'` on `uint gl_PatchVerticesIn = _0.gl_in.size();` (SPIRV-Cross emits `BuiltInPatchVertices` via `patch_stage_in_var_id` even when that ID is 0). None of the four was requested in the tested runs.

## Found on this game

- [SDF definitions in RE Engine PAKs](../../../docs/reference/shaders.md#sdf-definitions-in-re-engine-paks): patch PAKs `re_chunk_000.pak.patch_002.pak` through `patch_006.pak` set KPKA 4.2 feature bit `0x40` (`KPKA_HASH_TABLE`, combined as `0x60` with `KPKA_BLOCKS`), placing `{u32 count, u32 pad}` and `count` 16-byte entries between the entry table and the `0x20` block table (verified at `main+0x46f5b84` / `0x46f6420`).
- Uncoalesced raw global loads from alignment-masked offsets, sibling guards, and trailing zero carries: 81 of 150 G-buffer pixel shaders (1,076 binds/frame, e.g. `acee113d1dc7611a` with 462 uncoalesced raw loads and a 435 KB metallib) failed `BuildRawCoalesceGroups` due to `ALdcBindless`'s `((Rb + off) & -4) + 4*k` offset form, sequential `if (cb_size >= k + 4)` sibling blocks, and trailing `x <u 0u` zero-carry terms; coalescing cut `acee113d1dc7611a` to 0 uncoalesced loads (117 KB metallib) and reduced Wrenwood Street GPU p50 by ~1.1–2.6 ms.
- Sparse virtual pool runs, eager physical pool buffers, and silent macOS residency exhaustion: RE Engine's 1 GiB `0x2a1` virtual pools backed by 4 MiB physical pools drove peak residency set to 9,587 MB, GPU allocated to 13,218 MB, and 29.0 GB/300-frame `gmem_map` residency churn on a 16 GB Mac (and OOM at 16,683 MB GPU allocated on a 16 GB M5 MacBook Air, issue #3940); 4 MiB sparse segmentation, `NVNbuffer`-bounded `MTL_LEN_UNKNOWN` / `REACH_SPAN` lookups, lazy physical-pool buffers, block-linear texture `gmem_map` filtering, and residency-budget trimming cut cold New Game through the rainy street cutscene to 6,587 MB residency set, 7,343 MB GPU allocated, and 3.2 GB peak 300-frame churn.
- Idle sparse textures, unmapped virtual-pool render targets, and `REACH_SPAN` double residency: a 33-minute session on a 16 GB M5 MacBook Air at `ed1830f` (issue #4063) still hit OOM at 11,524 MB residency set / 12,418 MB GPU allocated because `pkg_evict_idle` skipped 6,138–6,191 whole-uploaded sparse `NvPkg`s (`2,642 MB`), `nvnMemoryPoolMapVirtual` unmaps left 824–961 finalized GPU-only shared textures (`1,968–2,581 MB`) in `g_alias`, and `gmem_map` double-wired base segments under resident `REACH_SPAN` buffers (`341+ MB` in the top 7 spans). Confirmed fixed on a 77-minute M5 MacBook Air 16 GB retest (88,173 frames, clean exit 0, peak footprint `15,324 → 13,711 MiB`, peak GPU allocated `12,097 → 9,892 MB`, peak residency set `11,213 → 9,084 MB`, 0 critical pressure events).
- GPU-side indexed tessellation setup for GPU-written index buffers: the 77-minute M5 MacBook Air retest logged `tessellation GPU-indexed setup skipped: ncp=53 ni=1 itype=2 cap_slots=4294967295 budget=116508 over=0`, sending 12,619 32-bit indexed tessellation draws into `mdi_wait` (9.1–10.35 ms/frame `wall - CPU` stalls); fixed by clamping unbounded `cap_slots` to `TESS_GPU_BUDGET` (`60 MiB`) inside `geo_big_take`'s reusable private scratch block.
- Virtual-pool buffer and texture churn rebuilding `gmem_map` and sorting `vrange_tab`: the same 77-minute retest logged ≥9,669 `gmem_map` rebuilds (up to 505 per 300 frames with 0 new pools) and 99,881 stale raw-pool-table words at commit from `mtl_vbuf_*` and non-last `vtex_del` bumping `g_pool_gen` and `vrange_rebuild` re-sorting under `g_mu`; fixed by 4 MiB cell-indexed `vrange_tab`, `only_if_no_vtex` skip clearing in `vtex_del`, and decoupling `g_vbuf_gen` from `g_pool_gen`.
- Synchronous pressure-census stalls in `mem_trim`: a 33-minute M5 MacBook Air 16 GB session ([issue #4062](https://github.com/seedds/nxnative/issues/4062)) hit 19 periodic 181–223 ms no-shader submit-thread stalls from synchronous `res_top`/`mem_census` logging inside `mem_trim` (vs 4.5–14.2 ms without a census); fixed by moving pressure censuses onto a serial utility queue (with 5 min budget-trim cooldown) and logging Mac thermal state / Low Power Mode in `front_mac.m`.

- [Quad butterfly shuffles rewritten as quad swaps: a win in few-site shaders, a loss in many-site ones](../../../docs/reference/shaders.md#quad-butterfly-shuffles-rewritten-as-quad-swaps-a-win-in-few-site-shaders-a-loss-in-many-site-ones): on Turnip the rewrite makes the 18-draw G-buffer pass about 25 % faster (`2da17d47436fbe3a`, `aeb2a4963bb6bc93`) but the 104-site material shader `acee113d1dc7611a` 2-3× slower per draw; `DM_VK_QUAD_MAX_SITES=64` keeps the wins and skips the losses, and the rewrite also hangs the GPU in the first story cutscene (4/4 with it on, never with it off), so this device runs `DM_VK_QUAD_BFLY=0`.
## Open

- **Reporter retest on 16 GB M5 MacBook Air stutter fixes:** long-session OOM ([issue #4063](https://github.com/seedds/nxnative/issues/4063)) is confirmed fixed on a 77-minute M5 MacBook Air retest; retest pending for the two host stutter fixes identified in that log (clamped 32-bit `dm_tess_idx` and decoupled `g_vbuf_gen` / cell-indexed `vrange_tab`).
- **Four domain shaders (`gl_PatchVerticesIn`):** see [Shaders](#shaders); unencountered in the opening.
- **Eight FSR3 compute shaders with `c[24]` image handles:** same as Resident Evil 7; `553260b1942d12f3` logged `B binding cp_i_cb24_44_ has no resolved slot number` at startup before MetalFX took over, with no visible artifact.
- **Float blend clamp:** the game enables float blend clamp, which Metal cannot reproduce on floating-point overflow; no artifact seen in the opening.
- **Later gameplay, Mac app / iOS IPA builds, and iOS device validation:** not run; the 40 GiB alias reservation requires `com.apple.developer.kernel.extended-virtual-addressing` on iOS (as on PRAGMATA).
