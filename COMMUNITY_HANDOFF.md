# Resident Evil Requiem on Android / Turnip — Y700 working state (2026-12-24)

This document is the starting point for anyone picking up the Resident Evil Requiem
(`0400A58024718000`) Android port on the Adreno 830 / Turnip path. It describes a **working
branch**, not an upstream PR: the fixes below take the game from an all-black title to
correctly rendered, controllable Wrenwood Street and past the first story cutscenes into the
next area, with repeatable cold boots and no GPU hangs on the validated configuration.

- **Upstream:** [Link-248/asterwake](https://github.com/Link-248/asterwake) (Asterwake)
- **Branch:** `y700-requiem` on this fork, based on upstream `main` `d9d6cf75`
  (the fixes were developed on the `v1.3.4` tag, `a822b663`)
- **Target:** Lenovo Legion Y700 Gen 4 (TB322FC, Snapdragon 8 Elite / Adreno 830, 12 GB RAM,
  Android 16 SDK 36)
- **GPU driver:** Turnip Gen8 patched V41 (Mesa 27.0.0-devel, Vulkan 1.4.370, driver ID 18)
- **Game profile:** `dm/games/0400A58024718000/` (game.tsv, shader maps, README included)

The full game-specific record lives in
[`dm/games/0400A58024718000/README.md`](dm/games/0400A58024718000/README.md). The rest of
this file explains what is in the branch, what was measured, and where help is needed most.

## Where help is needed most (ranked)

1. **Wrenwood Street performance — physical raw global-memory loads in `acee113d1dc7611a`.**
   The street scene runs at roughly **10–13 fps native** (GPU ~80–105 ms at
   `512×288 → 1024×576`), while the next area (forklift crime scene) holds 30 fps (~29 ms GPU).
   Controlled SPIR-V ablations on 2026-12-24 ruled out draw/PSO/state overhead, bindless
   texture ops (`TEX`), subgroup shuffles (`SHFL`), and the `dmsh_raw_find` table search
   (`HINTONLY`), isolating the cost to the **462 physical `OpLoad` calls in raw-load helper
   `%149`** (`RAW`/`RAW2` recovered ~10–13 ms mean, matching constant-colour and draw-skip).
   Flattening `LoadRawOff` (`DM_VK_RAWOFF_FLAT=1`) was proved exact offline but gave no
   speedup on device. Next step: inspect Turnip/ir3 codegen on `acee` (register spills,
   physical storage buffer lowering, load coalescing/promotion) and package an upstream
   Turnip/Mesa report if it is an ir3 codegen issue. Do not trust single-run timings: use the
   benchmark protocol below.
2. **Intermittent New Game loading GPU hang.** A new persistent compute shader
   `6e9beab8951c1c7f` (`cs_sdf.bin` var37) deadlocked New Game at 128 and 8 workgroups;
   `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1` gets New Game through the initial video and opening
   cutscenes into controllable Wrenwood (both auto-play and `X~4` skip verified), but an
   intermittent loading hang remains (**1 of 3 clean runs** hung at frame 3012; earlier
   `CRASH_TRACE` / `PSO_ASYNC=0` runs hung at frames 2797 / 2241). Needs targeted
   dispatch/draw bisection.
3. **The QuadSwap rewrite semantic bug.** `DM_VK_QUAD_BFLY=1` (the code default on Turnip)
   speeds up a small 18-draw G-buffer pass by ~25 % and slows the big material pass, and in
   the current tree it **hangs the GPU in the first story cutscene** (4/4 sessions with it
   on, 0 with it off). The final configuration runs `DM_VK_QUAD_BFLY=0`. Naming the
   cutscene shader and fixing or correcting the rewrite would let it be revisited.
4. **Validation beyond the forklift crime scene.** The next gameplay area renders and is
   playable (inventory, HUD, 30 fps), and a 21-minute sustained Wrenwood run stayed stable
   (battery 26.9→31.3 °C, ~9–11 % thermal/clock drift, no OOM/hang), but later areas and
   cutscenes have not been walked.

## Validated behaviour (final configuration)

- **Correct rendering:** title, Wrenwood Street (wet asphalt, storefronts, neon signs,
  pedestrians with umbrellas, parked cars, reflections; no black silhouettes or missing
  geometry), the police-line story cutscene, the forklift-alley cutscene, and the
  controllable forklift crime-scene area with HUD and inventory.
- **Reliability:** **5/5 cold boots** on the final configuration reach the Wrenwood anchor and
  render 200+ frames with no device-lost, GPU hang, SIGSEGV, SIGABRT, OOM, mesh-arena
  overflow or shader skip. The only recurring `[RED]` line is the known non-fatal
  `ADPF graphics pipeline session … not made (16): a plain one`.
- **Long / sustained sessions:** 16 walking rounds in one session (to frame 13,381), a second
  session through the cutscene into the forklift area (30 fps / ~29 ms GPU), and a **21-minute
  sustained Wrenwood session** (118 samples, frames 4672–16747, battery 26.9→31.3 °C, GPU
  zones 50–59 °C, ~9–11 % drift) all completed with no fence timeouts, hangs, or OOMs.
- **Loading / New Game hangs:** earlier fixes eliminated Continue load-screen hangs from the
  sparse pool/AB-BA deadlock and persistent-compute issues. On New Game,
  `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1` bypasses the deterministic `cs_sdf` hang and reaches
  controllable Wrenwood (verified with auto-play and `X~4` skip), though an intermittent
  loading hang still occurs (1/3 clean attempts; see 2026-12-24 updates below).
- **Frame generation:** LSFG 2× (`DM_LSFG=1`) works; on the street anchor it reported
  **13.1 game fps / 17.8 presented fps**, present latency p50/p90 **101.5 / 123.2 ms**
  versus **11.5 fps** native and **85.5 / 129.1 ms** without it. Title/menus go 30 → 60
  presented. Remove `DM_LSFG=1` if lower latency matters more than presented rate.

### Final tested `env` (essentials)

The device `env.txt` used for the validated runs:

```
DM_VK_TEX_SOFT=0
DM_OPMODE=0
DM_APP_POOL_MB=7168
DM_VK_RAM_SAVER=1
DM_VK_RAM_BUDGET_MB=5000
DM_VK_RAM_SAVER_KEEP_FRAMES=120
DM_VK_DLSS=4
DM_VK_PRESENT_SCALE=sgsr1
DM_PRESENT_HZ=120
DM_VSYNC_HZ=120
DM_FPS_TARGET=30
DM_FPS_LIMIT=30
DM_VK_MESH=1
DM_VK_MESH_EMU=0
DM_GRAPHICS_SCALE=1
DM_VK_GPL=0
DM_VK_HANG_S=15
DM_VK_HALF_BCAST=241
DM_VK_QUAD_BFLY=0
DM_VK_QUAD_MAX_SITES=64
DM_VK_QUAD_LOG=0
DM_VK_RAWOFF_FLAT=0
DM_VK_CS_COHERENT=1
DM_VK_CS_CAP_GROUPS=8
DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1
DM_VK_ADPF_SPAN_ANY=1
DM_VK_REPLAY_HOT=1
DM_VK_PUSH_DELTA=1
DM_VK_GPUPROF=60
DM_VK_SPARSE_BUF=1
DM_LOG=shader
# Optional: DM_LSFG=1 (2x frame generation; off for benchmark measurements)
```

`DM_VK_DRIVER` points at the custom Turnip driver directory on the device. The profile's
`fs_nan_zero` keys are passed through `DM_VK_FS_NAN_ZERO` by the launcher/profile. All other
switches are at their defaults.

## What is fixed in this branch

The source-only commits cover the host, replay and translator changes. Binaries, generated
chain headers (`dm/gfx/nvn/dmsh_chain*.h`), `dmsh_chain.lock` and the game's shader library are
**intentionally not committed** (repository contribution rules); see "Building" for
regenerating them. Changes under `dm/third_party/ryujinx/` are included as the vendored
translator fixes — upstreaming them needs the usual Ryujinx bump / shader-impact report.

1. **Original all-black title — `gmem_map` ABI mismatch.** The host and Vulkan shader library
   disagreed on the `gmem_map` size/hint shift. The branch uses the 8192-entry / hint-shift-21
   ABI (`vka_gmem.h`, `hle_nvn.c`), and `dm/gfx/vk_android/vka_abi_compat.h` accepts the
   compatible library ABI. (Also needs a matching rebuilt shader library; see Build.)
2. **Broken `GlobalToStorage` `c[24]` SSBO promotion (neon-green fog / corrupted materials).**
   In `dm/third_party/ryujinx/.../Translation/Optimizations/GlobalToStorage.cs` and
   `ResourceManager.cs`: restored the `HostAddressBanks = QueryHostStorageHandles()` guard and
   the `GmemMapLog2=13` / `GmemHintShift=21` constants while keeping `BuildRawCoalesceGroups`
   and the raw-load coalescing. This stops `c[24]` handles being promoted to broken block-
   relative `SBUF_UBO` addresses and cut Turnip compiler peak memory dramatically.
3. **Sparse virtual-pool and buffer placement (black silhouettes, zeroed buffers).**
   `dm/gfx/nvn/hle_nvn.c`, `vka_mem.c`, `vka_sparse.c`, `vka_draw.c`, `vka_memu_draw.inc`,
   `vka_tbuf.c`, `vka_exec.c`, `vka_tex.c`: Android `phys_fd`/`vrun_set` placement-collision
   handling, `nvn_sparse_read`/`vka_buffer_run` routing, `NVN_STORAGE_CLASS_BUFFER` mappings,
   and `DM_VK_SPARSE_BUF=1` hardware sparse-residency aliased `VkBuffer` backing.
   `DM_VK_UNPLACE_SPARSE=0` and `DM_VK_UNPLACE_FILE=0` are the tested settings.
4. **Persistent-thread compute deadlocks / per-shader cap.**
   `vka_spvpatch.c/.h`, `vka_shader.c`, `vka_draw.c`, `vka.h`, `vka_switches.h`: automatic
   detection of atomic-loop persistent-thread compute shaders, `DM_VK_CS_COHERENT=1` on their
   atomic SSBOs, `DM_VK_CS_CAP_GROUPS=8` (RE Engine dispatches 128 workgroups of
   work-stealing culling kernels that deadlock on Adreno 830 at 16 resident groups), and
   per-shader override `DM_VK_CS_CAP_KEY=<hex>:<n>` (`6e9beab8951c1c7f:1` for New Game's
   `cs_sdf.bin` var37) plus diagnostic `DM_VK_CS_CAP_EXEMPT=<hex>[,…]`.
5. **Three Ampere mesh-shader translator bugs (missing asphalt/sidewalks/car shells).**
   `dm/third_party/ryujinx/.../InstEmitAmpereMesh.cs`, `CodeGenContext.cs`, `Instructions.cs`,
   `SpirvMeshEntry.cs`, plus `InstEmitAmpere.cs`: (a) the vertex-plane store branch needed the
   `if (load)` guard so `0x927 mode 0xf800` stores emit `mesh_plane_store`; (b) added
   `MeshPlaneLoad` for the `0x923` backface-culling readback backed by the workgroup vertex
   copy; (c) emitted `PerPrimitiveEXT BuiltIn PrimitiveId` for plane code `-3`. Rebuilding
   `dmsh_xlate` and re-translating the affected mesh shaders restores the street geometry.
6. **AB-BA mutex inversion (`g_vp_mu` vs `g_vb_mu`) that deadlocked the "Facing the Past"
   loading screen.** `vka_mem.c`: lock-free pool snapshot in `vka_mem_chunks()` and
   `vka_vbuf_collect()` snapshots `g_vbuf[]` under `g_vb_mu`, releases it around
   `nvn_sparse_walk_runs()`, then re-locks to diff. The two locks are never nested.
7. **Quad butterfly rewrite and its instrumentation.** `vka_spv_bcast.c`, `vka_shader.c`,
   `vka_switches.h`, `docs/env_switches.tsv`, `docs/reference/shaders.md`: rewrites Ryujinx's
   4-argument `SHFL.BFLY` helper calls to `OpGroupNonUniformQuadSwap`;
   `DM_VK_QUAD_LOG=1` lifts the 16-line log cap and prints each patched key, site count and
   module hash; `DM_VK_QUAD_MAX_SITES=<n>` skips modules with more than `n` rewrite sites.
   Findings: low-site shaders (`2da…`, `5352…`, `9282…`) get ~10–30 % faster; the 104-site
   material shader `acee113d1dc7611a` gets 2–3× slower per draw; and with the rewrite on the
   first cutscene GPU-hangs. **Final setting is `DM_VK_QUAD_BFLY=0`.** Details in
   [docs/reference/shaders.md](docs/reference/shaders.md#quad-butterfly-shuffles-rewritten-as-quad-swaps-a-win-in-few-site-shaders-a-loss-in-many-site-ones).
8. **Android video/H.264 and host platform fixes** (`dm/host/hle_codec_video.c`,
   `dm/host/plat/movie_avc_android.c`, `dm/host/hle_svc.c`, `dm/host/plat/plat_android.c`,
   `dm/gfx/nvn/android_stub.c`, `android/app/.../Lsfg.java`): H.264 parameter-set /
   Annex-B / `avcC` handling so the hardware decoder plays the intro movie, other Android
   host platform hooks, and frame-generation library discovery.
9. **KPKA hash-table support in `dm/gfx/tools/shader_split.py`** for RE Engine patch PAKs
   (`patch_002`–`patch_006`, KPKA 4.2 feature bit `0x40`).
10. **Switches/docs/tests:** `docs/env_switches.tsv`, `docs/advanced_settings.tsv`,
    `docs/agents/symptoms.md`, `docs/reference/shaders.md`, and the permanent golden
    regression test `dm/tools/tests/test_vka_rawoff_flat.py` verifying branchless
    `vka_spv_rawoff_flat` semantics (modes 1 and 2).

## Drivers tested

- **Turnip Gen8 patched V41 (selected).** Correct rendering and the only driver with clean
  5/5 cold boots on the final config.
- **Banners A8xx r4** (`Turnip-v27.0.0-20261223-r4-A8xx`): renders correctly, performance
  equal to V41 within drift (whole-frame warm p50 97.2 vs 96.6 ms; 18-draw G-buffer pass
  8.0 vs 8.6 ms), but **2 of 5 cold boots hung** in loading (`GPU hang` in a clears-only
  submission, no fault details) → not selected.
- **ARMSX2 axfl3-012**: faster (~19–23 fps, GPU 44–47 ms) but native mesh is unavailable
  (mesh draws skipped, corrupted picture). With `DM_VK_MESH=0 DM_VK_MESH_EMU=1` characters
  render, but 16 mesh shaders are skipped with `output built-in 7` (PrimitiveId), leaving
  the scene corrupt → parked; this is a translator/emulation gap, not a tuning problem.
- **System Qualcomm / packaged Qualcomm v891.17**: runs (~21–26 fps) but produced unusable
  silhouettes/geometry in earlier tests; not validated on this branch.

## Open questions / evidence to escalate

- **`acee113d1dc7611a` physical raw-load cost on Turnip.** The 2026-12-24 ablation suite
  settled the attribution: skipping `acee` draws, constant-colour SPIR-V override, and
  neutralizing raw-load helper `%149` (`RAW`/`RAW2`) all recover ~10–15 ms, whereas
  neutralizing bindless texture ops (`TEX`), subgroup shuffles (`SHFL`), or the
  `dmsh_raw_find` search fallback (`HINTONLY`) do not, and `DM_VK_RAWOFF_FLAT=1` gave no
  speedup. The Mac runs the same scene at 50–60 fps, so this points to Turnip/ir3 codegen or
  physical-storage-buffer load/spill overhead inside `acee` (caveat: replacing `%149`'s return
  with a constant allows compiler DCE of dependent work, so an ir3 disassembly / spill check
  is the clean next step for an upstream Turnip/Mesa report).
- **Intermittent New Game loading hang.** Even with `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1`, 1/3
  clean New Game runs still hung during loading (frame 3012, 77 draws / 13 clears; earlier
  `CRASH_TRACE` / `PSO_ASYNC=0` runs hung at frames 2797 / 2241). `DM_VK_PSO_ASYNC=0` did not
  avoid it, and `DM_VK_CRASH_TRACE=1` omitted too many markers to identify a faulting command.
  Needs targeted compute-dispatch / draw bisection.
- **Cutscene GPU hang with QuadSwap.** With `DM_VK_QUAD_BFLY=1`, the first story cutscene
  hangs the GPU 4/4; with `0` it passes. The hang is a device-lost after the safety valve
  repeatedly releases a parked queue (`GPU wait parked queue ... its producer did not come`),
  then `completion timeline wait returned -4`. Individually rewriting the cutscene shaders
  (or logging patched keys with `DM_VK_QUAD_LOG=1`) should name the offending shader.
- **Sparse pool / GPU wait warnings.** Some long runs still log `a GPU wait for the CPU ...
  parked ...` lines on cutscene transitions; none caused a hang after the AB-BA fix.
- **Domain shaders `gl_PatchVerticesIn`** and the eight FSR3 `c[24]` image-handle shaders
  listed in the game note remain open as on Mac.

## Benchmark protocol (used for every number above)

1. Always **restore the fixed save** through the app's own Saves › Restore (never hand-edit
   or delete saves). One fixed backup is enough for A/B runs.
2. Start `Continue`, then anchor on the first 18-draw G-buffer pass at `512×288` with
   attachments `c0:64 c1:43 c2:64 c3:92 c4:37 d:124`, and only measure at **anchor guest
   frame + 900** (the intro is a time-driven scripted walk, so timestamps must be compared at
   the same guest frame). Warm caches first; compare ≥3 matched pairs; device thermal/clock
   drift can exceed small effects.
3. Instrumentation switches: `DM_VK_GPUPROF=60` (frame GPU profile), `DM_VK_GPUPROF_SPLIT=1`
   (per-shader pass split; attribution only — split-free whole-frame checks can disagree),
   `capture 112` on the control file, `stats`, and screenshots.
4. Live control on Android is via `dmctl.txt` in the app's files directory (append lines with
   `printf ... >>` and keep the file readable; do not overwrite it). Useful lines:
   `A~1.0`, `LUp~18`, `X~4`, `screenshot <path>`, `stats`, `capture 112`, `env KEY=VALUE`.
   The control file is polled every 100 ms by the host; wake the screen first.
5. Check the run log at the end of `.../files/logs/` for `[RED]` lines, `gpu prof`, `stats`,
   `GPU hang` and `present latency`.

## Building

The branch is **source only** by design (repository rules: no `dmsh_xlate_bin` binaries, no
`.so`/`.dll`/APK/driver/shader-library binaries, no `dmsh_chain.lock` or generated chain
headers in a contribution). To produce a runnable image:

1. Build the translator from the in-tree Ryujinx changes (`dm/gfx/tools/dmsh_xlate/`,
   or `dm/gfx/tools/dmsh_xlate_android/` for the Android library form), update locks/headers
   as described in the repo docs (`tool_lock.py --update-lock`, `dmsh_chain.py --header`,
   `vk_android_build.py --header`; see `docs/agents/06-dev-loop.md` and `android/SHADERS.md`).
   The validated local translators were built with the `dm/third_party/ryujinx` changes in
   this branch (host chain `d657f1d6ebb4`, Vulkan chain `b5a837f4ba21`, ABI `4e5aa1485a71`).
2. Build the Android shader library from your own game dump with the standard Android shader
   build (`android/SHADERS.md`, `scripts/pack_android.py`). The tested library had 74,344
   shaders (including 1,396 fixed mesh shaders); it is not committed.
3. Build the host and APK:

```sh
cd android/app
export ANDROID_HOME="$HOME/Android/Sdk" ANDROID_SDK_ROOT="$HOME/Android/Sdk" \
  JAVA_HOME=/usr/lib/jvm/java-17-openjdk-amd64
./gradlew -PnxGames=0400A58024718000 -PnxApp=requiem \
  "-PnxLabel=Resident Evil Requiem" \
  -PnxLsfg=true -PnxPackEngine=fake apk --no-daemon --console=plain
```

(NDK 28.2.13676358, build-tools 36.0.0, JDK 17, .NET 10 SDK; see `android/README.md`.)

## Branch contents at a glance

| Area | Files |
|---|---|
| Android replay memory/sparse pool | `dm/gfx/nvn/{hle_nvn.c,android_stub.c}`, `dm/gfx/vk_android/{vka_mem.c,vka_sparse.c,vka_tbuf.c,vka_tex.c,vka_draw.c,vka_exec.c,vka_memu_draw.inc,vka_dev.c,vka.h}` |
| Persistent compute / shader patches | `dm/gfx/vk_android/{vka_spvpatch.c,vka_spvpatch.h,vka_spv_bcast.c,vka_shader.c,vka_switches.h,vka_ctl.c}` |
| Translator (vendored Ryujinx) | `dm/third_party/ryujinx/src/Ryujinx.Graphics.Shader/**/{GlobalToStorage.cs,ResourceManager.cs,InstEmitAmpereMesh.cs,InstEmitAmpere.cs,SpirvMeshEntry.cs,CodeGenContext.cs,Instructions.cs}` |
| Host / platform / video | `dm/host/{hle_codec_video.c,hle_svc.c,plat/movie_avc_android.c,plat/plat_android.c}`, `android/app/src/main/java/dev/nxnative/android/Lsfg.java` |
| Tools / docs / tests / profile | `dm/gfx/tools/shader_split.py`, `dm/tools/tests/test_vka_rawoff_flat.py`, `docs/{env_switches.tsv,advanced_settings.tsv,reference/shaders.md,agents/symptoms.md}`, `dm/games/0400A58024718000/**` |

## Evidence archive

The sanitized validation material (session notes for 2026-12-21 through 2026-12-24, every
`env` used, 139 gzipped full logs, 224 WebP screenshots, sustained thermal/memory TSVs,
golden `RAWOFF_FLAT` output, analysis notes and the benchmark/play/New-Game scripts) lives on
the fork's evidence branch:
<https://github.com/Nackquack/asterwake/tree/y700-evidence>

Start with `README.md` there. The branch has no game files or keys; author local paths,
device serial, IP addresses and dump-source names are replaced with placeholders in the text
logs. Original PNGs and unredacted logs remain with the fork owner if anyone needs a specific
raw file.

See also [COMMUNITY_POST.md](COMMUNITY_POST.md) for a ready-to-post summary of the current
state and the help wanted (it can be posted as an issue or discussion on the upstream).

## Update 2026-12-24: New Game hang and anchored ablations

- **New Game / initial-video GPU hang:** a new compute shader `6e9beab8951c1c7f`
  (`cs_sdf.bin`, SDF var37) deadlocks on Turnip at both 128 and 8 workgroups; the cap log's
  16-line budget hid that its cap was applied. `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1` (new
  per-shader cap override) lets New Game play through the initial video and opening cutscenes
  to the Wrenwood cutscene with correct rendering; skipping it prevents the hang but corrupts
  the street. The other five persistent compute shaders remain at cap 8. New diagnostic switch
  `DM_VK_CS_CAP_EXEMPT=<hex>[,…]` leaves selected shaders uncapped.
- **Still open:** pressing X to skip the long opening cutscene after ~5 minutes hung the GPU at
  frame 5551 (a 240-draw, 8-clear submission). The opening cutscene otherwise auto-plays; New
  Game to controllable gameplay is not yet validated end to end.
- **Wrenwood anchored benchmarks (fixed save + anchor +900, two runs per config):**
  - Baseline: warm mean 102.9 ms, p50 96.5, p90 138.3.
  - `DM_GRAPHICS_SCALE=2`: 88.45 ms mean (p50 84.75, p90 114.35, ~14 % faster) but clearly
    softer output; kept as an optional performance preset, scale 1 remains default.
  - `RAM_BUDGET_MB=6000, KEEP_FRAMES=600`: reduced image evictions and re-creations (made-again
    avg 122 vs 334) but frame time did not improve (101.5 vs 102.9 ms mean) → reverted.
  - `acee113d1dc7611a` ablation: skipping its 121 draws per frame gives 88.3 ms mean / 81.7 p50;
    replacing the module with a constant-colour output (via patched SPIR-V and
    `DM_VK_SPV_OVERRIDE`) gives 88.5 ms mean / 84.5 p50 / 104.9 p90 and stats GPU 78.8 ms vs
    ~107 ms baseline. The 18-draw control pass is unchanged (p50 ~10.5 ms). The cost is
    pixel-shader execution, not draw/state overhead; next step is selective neutralization
    inside `acee` (bindless textures, raw loads, subgroup shuffles).
- **Thermals:** battery 25.5–29.1 °C and sysfs zones 41.8–45.3 °C over the short (~2–3 min)
  runs; no sustained-session thermal test.
- **Fork updates:** `y700-requiem` now includes the per-key compute cap commit; the 2026-12-24
  session notes and new benchmark logs/screenshots were added to `y700-evidence`.

### Stability follow-up (2026-12-24 ~10:40)

- New Game auto-play reached controllable Wrenwood once with `6e9beab8951c1c7f:1`
  (`newgame_autoplay_success_20261224.log`, 1 `[RED]`), but two later fresh runs with the same
  cap hung before the cutscene (frames 2797 and 2241). `DM_VK_CRASH_TRACE=1` produced only
  sparse confirmed markers (348,378 / 81,977 omitted; "unconfirmed work does not identify a
  faulting command"); `DM_VK_PSO_ASYNC=0` did not avoid the hang. The X-skip hang (frame 5551)
  could not be reproduced because those runs died earlier. `6e9beab8:1` is therefore a partial
  workaround, not a proven fix; the New Game loading hang is still intermittent and needs a
  fresh crash-capture/bisect run.

### Selective `acee113d1dc7611a` ablations (2026-12-24 ~13:20)

Patched all 3 library variants of `acee113d1dc7611a` with `spirv-val`-valid SPIR-V and
loaded each via `DM_VK_SPV_OVERRIDE` on the fixed-save anchor benchmark:

| Patch | warm mean ms | p50 | p90 |
|---|---:|---:|---:|
| baseline repeat `W2` | 95.5 | 90.5 | 113.4 |
| `TEX` (29 image sample/fetch → null) | 93.9 | 89.0 | 119.8 |
| `SHFL` (2 shuffle helpers → input copy) | 92.8 | 86.0 | 117.7 |
| `RAW` (raw-load helper→null, 2 runs) | 85.5 / 82.5 | 81.0 / 80.2 | 103.7 / 91.5 |
| constant-colour (all outputs → 1.0) | 88.5 | 84.5 | 104.9 |
| skip the 121 `acee` draws | 88.3 | 81.7 | 104.0 |

**Conclusion:** the raw global-memory load path is the dominant single class; texture and
shuffle neutralization is small/noisy. Next performance work should inspect/repair the
raw-load path (address lookup, coalescing, spilling, and exact-semantics tests before any
`RAWOFF_FLAT` use). Caveat: replacing a helper result with a constant lets the compiler DCE
dependent work, so the precise isolated raw-load vs address-calc split still needs a shader
dump/instruction-level measurement. A `DM_VK_CRUMBS=2` New Game run also survived `X~4` and
continued past frame 8101, supporting that the earlier X-skip hang was the intermittent
loading hang rather than X itself.

### Sustained run, lookup vs load, `RAWOFF_FLAT` proof, clean New Game (2026-12-24 ~14:00)

- **21-minute Wrenwood sustained run (fixed save, final clean config):** 118 samples
  (t=0–1251 s), 119 stats lines (frames 4672–16747). Battery 26.92→31.29 °C, gpuss zones
  50.7/52.9/56.3/54.8 → 53.7/55.7/58.7/57.4 °C, ap-therm 35.5→38.8 °C; level 51→44 %.
  FPS 10.65→9.66; frame p50 95.6→101.2 ms, p90 126.7→144.4; GPU p50 90.3→97.6,
  p90 122.8→141.9 (~9–11 % drift over 21 min). No fence timeouts or OOM; RAM saver evicted
  4321 images (1199 MiB) / remade 955 (356 MiB) cumulatively, working set 1067–1225 MiB.
  1 ADPF `[RED]`, 105 GPU-wait-for-CPU `[RED]` lines (non-fatal; also seen in other runs).
- **Raw lookup vs physical load (`HINTONLY`):** patched `dmsh_raw_find` to safe hint fast
  path (`valid hint ? entry : 0`, search removed, all 462 physical loads kept). GPU warm
  99.7 mean / 88.9 p50 / 134.1 p90 vs `W2` 95.5/90.5/113.4; `RAW`/`RAW2` remain
  85.5/81.0/103.7 and 82.5/80.2/91.5. **Conclusion:** physical raw loads dominate, not the
  table lookup/search. (An unsafe first hint patch hung; safe patch ran clean.)
- **`DM_VK_RAWOFF_FLAT` offline golden proof:** interpreter compared original `LoadRawOff`
  vs `vka_spv_rawoff_flat` over 380 cases per module (both entries, split/split_lo/r1
  boundaries, both-true, OOB/sink nonzero bytes masked to 0, unaligned bases/offsets,
  32-bit carries). All 10 matched modules from `dmsh_vk.lib` pass mode 1 380/380,
  `spirv-val --target-env vulkan1.3` valid, flattened helper has one block/zero branches
  and reads gmem entry-0 words 6/7. Mode 2 matches the documented h0-only oracle on
  spot-checked modules. Permanent test: `dm/tools/tests/test_vka_rawoff_flat.py`.
- **`RAWOFF_FLAT=1` device check:** flattened 7+ shaders with zero failures, screenshot
  visually clean, but no performance win: GPU 102.2 mean / 88.7 p50 / 136.6 p90 vs W2
  95.5/90.5/113.4 and 12 GPU-wait-for-CPU `[RED]` vs 0. Kept `DM_VK_RAWOFF_FLAT=0`.
- **Clean New Game attempts (no CRUMBS, `6e9beab8951c1c7f:1`):** `ng1` auto-play survived
  to frame 9121 (clean Wrenwood street, screenshot); `ng2` hung during loading at frame
  3012 (77 draws / 13 clears, graceful device-lost exit); `ng3` sent `X~4` at frame 5401
  and survived past the earlier frame-5551 hang point to frame 8461 (no hang marker). The
  intermittent loading hang therefore remains (1 hang / 3 clean attempts).
- **Open / blocked:** `ng4`/`ng5` and fresh W0/W0b baseline were not run because the server
  rebooted and the Y700 disappeared from USB ADB (wireless ADB endpoint refused; device
  still answers ping). Next: reconnect ADB, finish clean New Game sample and re-baseline,
  then investigate the loading hang and the physical raw-load cost.
