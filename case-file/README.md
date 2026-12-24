# Resident Evil Requiem on Lenovo Legion Y700 Gen 4 - troubleshooting case file

Date: 2026-12-19. Prepared by an OpenCode agent for review by another AI model.
All paths below are on the developer server, not the tablet, unless marked "device".

## 1. Hardware and software

- Device: Lenovo Legion Y700 Gen 4 (`TB322FC`), Snapdragon 8 Elite, Adreno 830, 12 GB RAM, Android 16 (SDK 36), 1904x3040 120 Hz screen. Reached over ADB (`<device-serial>` over USB, or `<device-ip>` over Wi-Fi).
- App under test: an Asterwake fork (Asterwake is a Switch 2 emulator derived from `seedds/nxnative`), package `dev.nxnative.android.requiem`, a test build that runs Resident Evil Requiem. Two APKs exist:
  - v1.3.4-based fork with local Y700 patches, commit `a822b6636fe7`, shader chain `2c5a035df550`, Vulkan shader chain `61b6cce413bc`, ABI `4e5aa1485a71`.
  - v1.3.3-based fork, shader chain `32264a250a6c`, Vulkan chain `c90a19bdcec7` (ABI `4c47a898ec82`).
- Game: Resident Evil Requiem, title ID `0400A58024718000`, Switch 2, Capcom RE Engine. Dump is a 30.76 GB `.nup` (NUP container) at `<sd>/Games/Switch 2/…(dump-source).nup` on the device.
- Game "pack": rewritten Android code/tables plus translated shader library, at `<sd>/Games/Switch 2/0400A58024718000-work/android-pack` (~3.2 GB).
- Shader libraries (`dmsh_vk.lib`, mapped by the host at run time):
  - new: `v-61b6cce413bc`, 74,344 shaders / 100,375 modules, 3,173,300,257 B, SHA-256 `00d7a85b9c1ff3798abf6148d87813bf1855d511050f5994c0f86dc897f425bb`, 0 entries with undecoded bindings ("NOSLOT").
  - old: `v-c90a19bdcec7`, 3,242,548,836 B, SHA-256 `d4b2a2391b0ec210ea48bf9643db4cad4624b8a1638e0005616f49a0d39a8825`, 663 NOSLOT entries.
- GPU drivers available: system Qualcomm Adreno driver (Vulkan 1.3.284, `v891.17`), `Turnip_Gen8_patched_V41` (Mesa `da3f9ea`, Vulkan 1.4.370), `Turnip_c5ef4bd_universal_oq` (Mesa `c5ef4bdfab`, tagged `tu-oq-wfi`).

## 2. Current symptom

With the v1.3.4 APK + new shader library, the game runs at 30 fps and locates all requested shaders (no "shader not in the library" lines), the H.264 intro movie decodes and finishes (150 packets, 147 pictures), but **the menus and title screen render fully black** (a host-side capture of the presented frame is mean 0.0). Pipeline count stalls at about 225. Pressing the on-screen A (delivered deterministically through the host's `DM_CTL` control file) moves it into a loading-gradient screen, which then compiles 1,000+ pipelines and dies with a **compute-queue GPU hang**.

With the v1.3.3 APK + old library, the title screen renders correctly (see screenshots), and the game loads the Wrenwood intro cutscene, but it then dies after a few minutes in one of several ways: low-memory kill at ~6.6 GB RSS, a SIGSEGV inside Qualcomm's Vulkan driver, `vm.max_map_count` exhaustion during parallel shader compiles (SIGABRT), or a GPU hang with null-address reads.

## 3. What has been tried (all on the same device)

Black-screen issue on v1.3.4:
- Pure upstream v1.3.4 with only the local H.264 fix (no other local patches): still black, stalls at ~215 pipelines. => not caused by the local patch merge.
- `DM_VK_DLSS` 1, 2, 3 (live-switched): still black.
- `DM_VK_RAM_SAVER=0` vs On (1) vs Strong (2): still black.
- System Qualcomm driver vs Turnip: still black.
- Restamping the old library header to the new chain/ABI: the v1.3.4 process died early; inconclusive.
- v1.3.3 host + new library: the host accepts it through the ABI-compatibility path but the GPU hangs.

Baseline (v1.3.3) reaching gameplay:
- Title screen verified at 122 draws / 0 skipped / 46 render passes / GPU 3.7 ms with the system driver.
- Best run so far: hybrid env (the Dec-15 "known good" profile plus `DM_VK_PREWARM=0`, `DM_VK_PSO_ASYNC=0`, `DM_VK_PSO_SLOTS=1`, `DM_VK_PREPARE_SLOTS=1`) renders the Wrenwood cutscene at 20-25 fps, then GPU-hangs.
- Adding the four old SDF compute skip keys (`DM_VK_DISPATCH_SKIP_KEY=80d9e67517c9dc1f,e658a25cacd8e870,e4b10b21bab2ce94,1c01629d00e23da7`) did not prevent the hang.
- The Dec-15 known-good profile uses: system driver, mesh emulation (`DM_VK_MESH=0`, `DM_VK_MESH_EMU=1`), RAM saver Strong, `DM_ALIAS_FILEBACK=1`, `DM_VK_UNPLACE_FILE=1`, `DM_VK_UNPLACE_SPARSE=1`, `DM_MEM_RSSLOG=1`, and `DM_VK_DRAW_SKIP_KEY=fd3dfaa7546bf6b0,2cc94152224961d8,e098bec3043e0434,de65dd446ddc239e,4d1635d485d591b1,8f49f6305a21fea4`.

## 4. Strongest lead so far

The GPU-hang crash trace on the v1.3.3 hybrid run names compute shaders from `cs_sdf.bin` as the last GPU-confirmed (`dde19e65deacdfd8`) and the first unobserved (`ab899571eb95d3cc`, `3e6344b81d6ff507`). Their library metadata shows they read image handles from **push-constant block c[24]** (`drv_reads: {"24": ...}`), with workgroup sizes 8x8x8 / 256x1x1 / 1024x1x1 and shared memory 864 / 0 / 8240 bytes. Upstream nxnative fixed "decode NVN2 push-constant image handles (img_push / NVN_RB_IMGQ)" on 2026-12-18 (commit `d71790fa`), which is newer than Asterwake v1.3.4. The local fork has partial push-base/image-handle patches.

## 5. Files in this folder

- `PROMPT.md` - the prompt to give the reviewing model.
- `logs/` - host logs from the runs above (complete).
- `excerpts/` - one filtered excerpt per log (build/readiness/settings headers, [RED] lines, fps and pipeline counts, capture lines, crash trace, GPU hang): read these first; they are ~130 KB in total. Open a full log only when the excerpt leaves something open.
- `screenshots/` - `base-title.png` (v1.3.3 title screen, good), `kg-24.png` (v1.3.3 Wrenwood cutscene, rendering), `ctlshot.png` and `screen-v134-now2.png` (v1.3.4 black frame).
- `envs/` - the exact `env.txt` profiles used for the runs.
- `resources/` - `RESOURCES.md`: the GitHub / community links and why each matters.
- `HANG-SHADERS.md` - the compute shaders named by the GPU-hang crash trace, with their library metadata.

## 6. Known-good and known-bad hashes

- v1.3.4 APK: SHA-256 `b370bc9bcbe2e63b366afdf81c75465dc9f88e5b02f889a69d5f5ccafa7c3006`
- v1.3.4 APK rebuilt with extra diagnostics (LUT view refusal logging): SHA-256 `5e577ed020b09fc29906383fa841bbd21467e44b67a5177353520741b069a0f1`
- new library: SHA-256 `00d7a85b9c1ff3798abf6148d87813bf1855d511050f5994c0f86dc897f425bb`
- old library: SHA-256 `d4b2a2391b0ec210ea48bf9643db4cad4624b8a1638e0005616f49a0d39a8825`
- v1.3.3 APK: SHA-256 `b2b5d69d541e18133d1525c79575a55f6e39ea4d467bf784e28b1873de4fbcba`

## 7. Findings after the first review (2026-12-19 evening)

- **Old-library cross-check (done):** the three GPU-hang trace shaders have identical entry metadata in the old and new libraries (see HANG-SHADERS.md), so the table applies to the library that was loaded at the hang.
- **Refusal instrumentation (done, tested):** a rebuilt APK logs refused LUT views and refused/skipped shader keys once each. On the black v1.3.4 title (225 pipelines) nothing fired - no refused shaders, no refused LUT views in this configuration. The earlier "1,828 shaders refused" count came from a different run.
- **Movie-stall hypothesis (tested):** with `DM_MOVIE_SKIP=all` the H.264 stream ends at packet 5, and the frame is still black: `105 draws (0 skipped), 99 dispatches, 46 render passes, GPU ~8 ms`. The draws execute; the output is black. This is not a stalled movie player.
- **Backport of nxnative `d71790fa` (assessed, not applied):** it changes Metal reflection (`nvn_refl.m`) and the Python `dmsh_reflect.py` (a file this tree does not have), and it bumps `DMSH_CHAIN` - a full retranslation of all 74k shaders. Nothing in it maps cleanly onto this Android shader-library path; waiting for Asterwake to merge it is cheaper than a local port.
- **`c73c63ee` (deferred):** the alias_only rule it relies on is not in this baseline's `engine_patches.py`, and testing it needs a re-packed `main`. Deferred rather than half-applied.

New logs: `logs/v134-diagbuild-title.log`, `logs/v134-movieskip-all.log` (with excerpts).

### Mesh-emulation arena test (2026-12-19, after the reviewer's second pass)

- Hypothesis: `mesh draws through compute: submission ... asked for 128.0 MiB of arena, it had 64.0: mesh geometry was lost` is the black-screen cause, so `DM_VK_MESH_EMU_MB` 64 -> 128.
- Result (`logs/v134-memu128-movieskip.log`, same movie-skip configuration): the arena warnings are **gone** (0 occurrences), the capture is `122 draws (0 skipped), 100 dispatches, 46 render passes, GPU ~3.9 ms` - and the captured frame is **still black** (`shot` PNG 8,450 B, mean 0.0).
- Conclusion: the arena overflow was a real bug but is **not** the black-screen cause; do not keep raising the value. `DM_VK_MESH_EMU_MB` was set back to 64. Note that the black frame now has exactly the same draw / dispatch / pass counts as the good v1.3.3 baseline (122 / 100 / 46), which points further at per-shader output rather than missing work.

## 8. Shader-key tracing and the title-screen library diff (2026-12-19, later)

- **New control command:** `keys <n>` in the host's `DM_CTL` file lists every draw and dispatch with its pass index and shader keys for the next n frames (`vka_ctl.c`, `vka_draw.c`). The diagnostics APK that has it is 27,151,445 B.
- `logs/v134-keys-trace-title.log`: the black v1.3.4 title uses **118 unique shaders**.
- `analysis/library-diff-title-shaders.md`: the same 118 shaders compared between the old `v-c90` and the new `v-61b6` library by stored module bytes - **97 identical, 21 different**. Notably `80d9e67517c9dc1f` (one of the four SDF compute shaders that had to be skipped to avoid GPU hangs) grew from 110,692 to 118,800 B and its disassembly differs in ~13,000 lines (more `OpBitcast` / `OpVariable` / `OpLoad`), with unchanged subgroup shuffle/ballot counts. Variant-0 disassemblies are in `analysis/old-0.spvasm` and `analysis/new-0.spvasm`.
- Open question: which of the 21 differing shaders changes behaviour (all 118 are used on the same screen that renders correctly on v1.3.3 with the old library).

## 9. Single-shader skip sweep (2026-12-19, last step before the next review)

`analysis/skip-sweep-all-21.md`: each of the 21 shaders whose translation differs was skipped alone (correct switch per stage) in the black-title configuration. **All 21 runs stayed black (mean 0.00).** No single shader is a black overlay over a correct image, so the remaining difference is either spread across several shaders or not shader-code at all (resource contents, pass setup, shared descriptor path).

Other confirmed before this: the mesh-emulation arena warning is gone at `DM_VK_MESH_EMU_MB=128` and the frame is still black; the movie-skip frame is still black; no LUT or shader refusal fires in this configuration; the three hang-trace shaders have identical metadata in both libraries.

## 10. Where the next review's steps stand (2026-12-20)

- **Step 2, first half, already answered:** the `shot` control captures the *window texture before the present's scaling* (`vka_ctl.c`), so the black PNG is the game's own render output, not the swapchain composition. A present/display-only bug is ruled out for this symptom; a nonblack pre-present target has not been seen in any v1.3.4 run.
- **Step 1 (hybrid library):** feasible in principle, but it needs a library *writer*. The retranslation results are `DMVKRES1Z` files (`results/<key>.r`: magic, JSON header with chain/inputs/reflection, then zstd module(s)) and the current tools only read libraries (`vk_android_delta.py`), they do not write entries. The work would be: convert the 21 old entries into result files that carry the new chain/inputs, then rebuild with `vk_android_build.py` and verify with the reader. That is the next concrete project, not a quick test.

## 11. Layer-substitution test of the old shader translations (2026-12-20)

The reviewer's step 1 was attempted through the host's own "sampled keep" mechanism instead of writing a new library:
- `sampled-keep.json` placed beside the main v-61b6 library puts the host in sampled-keep mode ("the shaders played are asked of the layer to verify them, and a differing one is the layer's").
- The old `v-c90` library with its header restamped to chain `2c5a035df550` / `61b6cce413bc` / ABI `4e5aa1485a71` was placed at `<pack>/shaders/layer/lib/v-61b6cce413bc/dmsh_vk.lib` (note: the launcher overrides `DM_VK_LAYER_DIR`, so the pack's `shaders/layer` is the only usable location).
- The layer mapped (74,344 shaders) and **8 title shaders were substituted** with their old translations, then the GPU hung (`write to an invalid address 0x4195dba900`).

Per the reviewer's own rule ("crashes or refuses modules: inconclusive ABI/metadata compatibility, not evidence either way") this is inconclusive: the old library's ABI is `4c47a898ec82` and the host's is `4e5aa1485a71`, so the old modules cannot be mixed into the new host cleanly. Everything was removed afterwards; the device is back to the plain v1.3.4 setup.

## 12. Per-pass attachment readback implemented (2026-12-20)

- New host feature: `DM_CTL "passdump <n>"` now works on Android (`vka_ctl.c` `vka_pd_record` / `vka_pd_frame`, called from `vka_draw.c` at each pass end and from `vka_ctl_frame`). Each colour attachment of the next ~64 passes is copied to a host-visible buffer and, two frames later (after the present has waited for that frame), sampled-hashed and logged as `ctl: passdump pass <n> frame <f> att#<i> <w>x<h> layers <l> hash <h> nonzero <n>`.
- First capture (`logs/v134-passdump-first.log`, summary in `analysis/passdump-first-frame.txt`): at the black title (426x240 render), most attachments hash with `nonzero 0` (empty/black) and two attachments hash `fc0c9c684872dc04` with 102,240 nonzero words. The tool is verified; the v1.3.3 comparison run needs the same patch built on the v1.3.3 snapshot before a first-divergent-pass verdict can be given.

## 13. Blocked: v1.3.3 reference capture for the pass comparison (2026-12-20)

The same passdump patch was built into the v1.3.3 fork (`y700-local-snapshot-v133-20261216` worktree, APK 23,840,389 B, installed on the tablet) to have a per-pass reference of a frame that renders correctly. Every attempt hung before the passdump could run:
- system Qualcomm driver: `GPU hang: submission 5690 ... the host has not confirmed a successful return from its latest commit` at frame ~501;
- again at frame ~521 with the draw skip keys of the known-good profile;
- Turnip Gen8 V41 (launcher pref `gpu_driver` set through `run-as`, confirmed in /proc maps): `GPU hang: slot 6 (frame 522, fence 5920): part 1 of 1 started and did not finish`.

Logs: `logs/v133-fork-qualcomm-hang.log`, `logs/v133-fork-turnip-env-hang.log`, `logs/v133-fork-turnip-hang.log`.

Why: the v1.3.3 pipeline cache was wiped by the APK reinstall, so every run recompiles from scratch, and this session's runs hang in that phase (earlier runs that reached the title had a warm cache). No pass hashes could be collected from v1.3.3 yet, so the first-divergent-pass comparison is still open. The passdump tool itself is verified working on the v1.3.4 build.

## 14. Positive control attempt and the wall (2026-12-20)

- The passdump output now also logs the attachment format and, per attachment, sampled word count, per-channel min/max and the first four words. **Known limitation:** the min/max reduce only the low 32 bits of each 64-bit word (4 of 8 bytes), so a word non-zero only in its high half reports min/max 0; that must be extended to 8 channels before the min/max are trusted.
- Positive control (a frame that visibly renders) could not be produced in this session: the v1.3.4 run that previously showed the Wrenwood cutscene stayed fully black for 13+ minutes of polling this time (`shot` mean 0.0 at every sample), so the readback is still not validated against a known-positive image.
- The v1.3.3 reference capture remains blocked by GPU hangs (Section 13).
- Conclusion: the passdump plumbing works (passes, formats, hashes, word counts are recorded), but both ways of validating it are blocked by the same intermittent GPU hangs / black states. Next session should start from the reviewer's exact-environment A/B (original APK vs passdump-only build, normal movie, RAM saver 1, no alias fileback) and extend the min/max to all 8 channel bytes.

## 15. Targeted buffer probe (`bufdump <n>`, 2026-12-20)

- New host control `bufdump <n>`: for the next n x 32 draws / dispatches, every buffer binding the stage walk resolved logs pass, stage, shader key, binding, descriptor type, guest address, size, whether the guest pages are mapped, and a hash / nonzero count / first four words of up to 4 KiB read from guest memory (`vka_draw.c` `bd_probe`, `vka_ctl.c`).
- First capture at the black title (`logs/v134-bufdump-title.log`), 199 buffer bindings from 64 draws / dispatches: **150 UNMAPPED** (the guest pages are not mapped in the process), **49 mapped but all-zero**. Not one binding held nonzero content.
- Caveat: the probe reads only the guest side (the Vulkan buffer's own bytes are not read back yet), and an unplaced pool can be legitimate if nothing reads it. But for a frame that draws 122 times, the fact that no probed buffer has content on its guest side is a strong hint that the data the shaders should read was never produced or never mapped, rather than being a pure shader-arithmetic problem.
- Note on `dm_guest_read_mapped`: it returns the number of unmapped page runs it zeroed, not bytes read - the log distinguishes `UNMAPPED` from `mapped` accordingly.

## 16. Root cause found and host ABI fix built (2026-12-20)

- **`bufdump` 150 UNMAPPED / 49 zero was a probe artifact:** `bd_probe()` called `dm_guest_read_mapped()` → `process_vm_readv()`, which always fails with `EFAULT` on Android/KGSL `VM_PFNMAP` placed Vulkan memory pools (`vka_mem.c` `MAP_SHARED | MAP_FIXED` of exported dma-bufs; documented in `vka_tex.c:1467`). Every `desc 6` UBO in `0x481cc…`/`0x481dd…`/`0x494f8…`/`0x494f9…` was actually inside a placed pool. `bd_probe()` was updated to use `vka_cpu_read()` (direct `memcpy` for placed pools).
- **Root cause of the v1.3.4 black screen (`gmem_map` ABI mismatch):** The `v-61b6cce413bc` shader library was compiled by the dirty local `GlobalToStorage.cs` (`GmemMapLog2 = 14` → 16,384 entries / 512 KiB, `GmemHintShift = 22` / 14-bit index, word 7 = `span`), whereas the host (`dmsh_abi.h`, `vka_gmem.h`, `vka_draw.c`) still bound the old 8,192-entry / 256 KiB table (`DMSH_GMEM_HINT_SHIFT = 21`, word 7 = `0`). Verified in `analysis/new-0.spvasm`: `dmsh_raw_find` shifts by 22, masks by 16383, and begins binary search at `index = 8192` (past the 256 KiB buffer). Under `robustBufferAccess`, OOB reads returned `0 <= addr` (true), walking to OOB entry `16383` and failing every raw global memory lookup. The earlier "pure upstream v1.3.4" test stayed black because it loaded the same `v-61b6cce413bc` library via matching `DMSH_VK_ABI` (`4e5aa1485a71`).
- **Fix applied & built (no shader retranslation required):** Updated `dm/gfx/nvn/dmsh_abi.h` (`DMSH_GMEM_MAP_ENTRIES 16384`, `DMSH_GMEM_HINT_SHIFT 22`), `dm/gfx/vk_android/vka_gmem.h` (`VKA_GMEM_INDEX_BITS 14`), and `dm/gfx/vk_android/vka_draw.c` (`gmem_map` word-7 `span`, `gmem_reach` constants, `bd_probe` → `vka_cpu_read`). Rebuilt release APK: `<case>/nxnative-android-requiem.apk`, SHA-256 `e56b6493a880fa8adeaa0c28021f26182e6c6281b557200b6a39b83da4560463` (26 MiB, `BUILD SUCCESSFUL`).
- **On-device verification (2026-12-20, wireless ADB `<device-ip>`, system Qualcomm driver, `v-61b6cce413bc`):**
  - Run 1 (`logs/v134-gmemfix-run1.log`, default env): reached frame 674 (title transition) before a GPU hang on compute shader `cc1baed32a8ed2e1` (last confirmed `80d9e67517c9dc1f`).
  - Run 2 (`logs/v134-gmemfix-title-good.log`, with `DM_VK_DISPATCH_SKIP_KEY=cc1baed32a8ed2e1`): **title screen renders cleanly on v1.3.4** (`screenshots/v134-gmemfix-screen.png`: full Resident Evil Requiem logo + Main Story / Bonuses / Options / Nintendo eShop / amiibo menu, 30 fps, GPU 3.6 ms, App 1.7 GiB, 25°C, 76% battery).
  - Run 3 (`logs/v134-user-crash.log`): `SIGSEGV` at `addr=0x80` inside `vulkan.adreno.so` on the async command-encoder thread during `vkCmdCopyBuffer`. Fixed by `DM_VK_ENC=0` (disables the separate encoder thread).
  - Run 4 (`logs/v134-story-3d-hang.log`, with `DM_VK_ENC=0`, `DM_VK_PLACE_PART_MB=1024`, `DM_VK_DISPATCH_SKIP_KEY=cc1baed32a8ed2e1,0d9d7953d2910767`): title screen renders with full atmospheric lighting gradient (`screenshots/v134-story2-title.png`, 30 fps, GPU 3.7 ms), enters **Main Story → Continue**, renders the **Facing the Past** (Wrenwood Hotel) loading screen (`screenshots/v134-story-3d.png`, 420+ pipelines compiled, 33.7°C), and reaches frame 13,517 before a GPU hang (`write to invalid address 0x42f49a8000`, `read of invalid address 0x40` ×16; last confirmed compute `5e81525f4e888d42`, unobserved `83e508085c503370/b0e2f1e9222876ac` … `c902294c4c85b234`). Also noted `DM_VK_MESH_EMU_MB=64` hit 391.7 MiB arena demand in the 3D scene (`frame 13500`).
  - Run 5–8 (isolating the Wrenwood 3D hang on Qualcomm `system` vs Turnip Gen8 V41):
    - `logs/v134-opt1-crash.log` & `logs/v134-skip-b0e2-crash.log` (`system`, `DM_VK_PLACE_PART_MB=256`, `DM_VK_RAM_SAVER=2`, `DM_VK_RAM_BUDGET_MB=2800`): striding invalid reads (`0x4196…` / `0x41de…`) during heavy pool give-back thrashing (117–357 ms/frame).
    - `logs/v134-nopart-crash.log` & `logs/v134-mesh1-crash.log` (`system`, `DM_VK_PLACE_PART_MB=0`, `DM_VK_RAM_SAVER=1`, `DM_VK_RAM_BUDGET_MB=6000`, `DM_VK_UNPLACE_FILE=0`): eliminated the striding `0x41de…` faults, leaving the clean NULL-offset read fault (`0x40`–`0x700`) under both `DM_VK_MESH_EMU=1` and `DM_VK_MESH=1`.
    - `logs/v134-crumbs-crash.log` (`system`, `DM_VK_CRUMBS=2`): pinpointed the Qualcomm hang between consecutive `426x240` render passes (breadcrumb 80915 → 80916, submission 5942).
    - `logs/v134-turnip-wrenwood-3d.log` & `logs/v134-turnip-nodrawskip-3d.log` (**Turnip Gen8 V41**, `TU_DEBUG=nolrz`, `DM_VK_PLACE_PART_MB=0`, `DM_VK_RAM_BUDGET_MB=6000`, `DM_VK_DISPATCH_SKIP_KEY=cc1baed32a8ed2e1,0d9d7953d2910767`, zero `DM_VK_DRAW_SKIP_KEY`): **passed the `426x240` hang**, completed **Facing the Past** (`(A) Next`), and entered the 3D Wrenwood cutscene cleanly (`screenshots/v134-turnip-wrenwood-3d.png`, `screenshots/v134-turnip-nodrawskip-3d-2.png`, frame 1208+, 12 fps, App 4.0–4.2 GiB, 36.5–38.1°C, zero GPU hangs, zero OOMs). Remaining visual issue: `vka_memu` requests 1,024–1,758 MiB of arena against the 256 MiB cap (`mesh geometry was lost`), leaving only non-mesh headlights/lens flares visible.
    - `logs/v134-turnip-mesh1-3d.log` (**Turnip Gen8 V41**, `DM_VK_MESH=1`, `DM_VK_MESH_EMU=0`): zero GPU hangs and zero arena overflows, reached `(A) Next` (`screenshots/v134-turnip-mesh1-3d-3.png`, App 4.2 GiB), but GPU frame time was **769–1,296 ms (~1–2 fps)** vs 84 ms (12 fps) under `vka_memu`. Reverted `env.txt` to `DM_VK_MESH_EMU=1` with `DM_VK_MESH_EMU_BATCH=1` for next test.
