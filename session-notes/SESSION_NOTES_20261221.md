# Resident Evil Requiem (`0400A58024718000`) — Troubleshooting Notes & Next Steps (2026-12-21, Update 2)

**Target:** Lenovo Legion Y700 Gen 4 (`TB322FC`, Snapdragon 8 Elite / Adreno 830, 12 GB RAM, Android 16 SDK 36), Turnip Gen8 V41 (`TU_DEBUG=nolrz,sysmem`).  
**APK / Branch:** `<repo>` (`y700-switch2@a822b663+dirty`), staged APK at `<case>/nxnative-android-requiem.apk`.  
**Device status at pause:** Game force-stopped, 55% battery, **23.9 °C** (free for user).

---

## 1. Major Root-Cause Discovery (Why Lighting & G-Buffer Were Broken in `v-61b6cce413bc`)

Through live `dmctl` pass isolation + `DM_VK_BIND_LOG` + SPIR-V comparison between `v-61b6cce413bc` (v1.3.4) and `v-c90a19bdcec7` (v1.3.3), we found the **exact translator bug** causing the neon-green fog, pitch-black silhouettes, NaN cascades, and SSBO corruption:

1. **Isolated the exact neon-green shader (`be3cea3a37088f5a`):**
   - `DM_VK_TEX_STATS=f2443002787b144a` showed `serial 1329` (`96x54x32` 3D volumetric fog) had `max = (28, 289, 22)` (green 10× brighter than R/B) and `serial 1008` (`426x240`) had `max = (22, 260, 22)`.
   - Live binary search via `DM_VK_DISPATCH_SKIP_KEY` pinpointed `be3cea3a37088f5a` (`f60604e02f428806#SDF#var30`, `local=256x1x1`, 31 bindings) as the exact shader generating the green flood (`screenshots/v134-skip-be3c.png`).
2. **Found broken `GlobalToStorage` `c[24]` SSBO promotion in `v-61b6cce413bc` (affecting 262,629 SSBO bindings across all stages!):**
   - In **`v-c90a19bdcec7`** (working reference), `be3cea3a37088f5a` does **NOT** promote `c[24]` pointers into `SBUF_UBO`. Instead, it computes the exact 49-bit GPU VA from `c[24]` (`(u64(c24[17].xy) << 4) & 0x1FFFFFFFFFFFF`) and accesses it via `gmem_map` (`8192` entries, `hint_shift 21`, ABI `4c47a898ec82`).
   - In **`v-61b6cce413bc`** (broken v1.3.4 library), `GlobalToStorage` promoted 262,629 `c[24]` pointers across VS/TCS/TES/GS/FS/CS/MS into `DMSH_VK_KIND_SBUF_UBO` (`reg=21`), with **three compounding bugs**:
     1. `dmsh_vk.lib` stored block-relative offsets (`0x00..0xf0`) instead of stage-block offsets (`+0x100` for VS/CS, `+0x200` for TCS/MS, `+0x500` for FS).
     2. NVN2 packs a 24-bit size/tag into bits `40..63` of the `c[24]` 64-bit descriptor (e.g. `0x180_0481de3f40`), so unmasked `vka_addr_run()` failed and bound zero placeholders.
     3. **Fatal SPIR-V codegen bug inside `v-61b6cce413bc` itself:** `GlobalToStorage` left `OpShiftLeftLogical %lo %int_4` (`lo << 4`) intact while subtracting `lo & -64`, emitting `offset = ((lo << 4) - (lo & -64)) >> 2` — producing completely out-of-bounds SSBO indices!
   - When we masked the 40-bit VA in `vka_bind.c` (`screenshots/v134-va40-wrenwood4.png`), textured grey brickwork/pavement appeared for the first time, confirming the SSBOs were finally bound — but the broken `(lo << 4) - (lo & -64)` SPIR-V math still corrupted the reads.

---

## 2. Testing Clean `v-c90a19bdcec7` (74,344 Shaders, Zero `c[24]` Promotion Bug) on Turnip Gen8 V41

We reverted `dmsh_abi.h` / `vka_gmem.h` to the upstream `8192/21` `gmem_map` ABI, whitelisted `4c47a898ec82` in `vka_abi_compat.h`, and pointed `DM_VK_SHLIB` to the existing `v-c90a19bdcec7/dmsh_vk.lib` on the Y700:
- **Zero broken `c[24]` SSBO promotions** and **zero mesh-emu arena overflows** through loading!
- **Spinlock shaders in `v-c90a19bdcec7`:** `DM_VK_CRUMBS=2` pinpointed a 3rd variant of the same persistent-thread spinlock bundle (`22bbbba97e8cf9f8`): `1f04c3015cadf50e` (`var13`, alongside `cc1baed32a8ed2e1` `var9` and `0d9d7953d2910767` `var23`). Skipping all three eliminated GPU hangs completely.
- **Compiler OOM on Turnip (`ir3`) with `v-c90a19bdcec7`:** Because `v-c90a19bdcec7` predates the `BuildRawCoalesceGroups` uncoalesced raw-load optimization (from `dm/games/0400A58024718000/README.md`), compiling huge uncoalesced G-buffer fragment shaders (e.g. `94f69aa807d1c5ee`) spiked Turnip's NIR compiler `malloc` to **3.7 GiB** (or **8.4 GiB** with `vk-psopt` running concurrently), triggering Android's LMK during first-time pipeline compilation into Wrenwood Street.
- `DM_VK_GPL=0` cut compiler `malloc` in half (from 8.4 GiB to 3.7 GiB peak, and `94f69aa807d1c5ee` actually finished compiling and cached to disk!).

---

## 3. Offline Fix Completed on Server (2026-12-21, Update 3)

### Root Cause Found in `GlobalToStorage.cs` & Fixed
- **Why `v-61b6cce413bc` broke lighting & `v-c90a19bdcec7` OOMed Turnip's compiler:**
  - Inspected `dm/third_party/ryujinx/src/Ryujinx.Graphics.Shader/Translation/Optimizations/GlobalToStorage.cs`: when upstream `BuildRawCoalesceGroups` was merged into our working tree, it accidentally dropped the `HostAddressBanks = gpuAccessor.QueryHostStorageHandles()` guard (which keeps Android Vulkan from promoting `c[24]` bindless handles into broken `SBUF_UBO` bindings with `((lo << 4) - (lo & -64)) >> 2`) and bumped `GmemMapLog2`/`GmemHintShift` from `13`/`21` (8,192 entries, matching `dmsh_abi.h`, `vka_gmem.h`, and `vk_android_spv.py`) to `14`/`22` (16,384 entries).
  - Checked all 3 existing libraries on `<storage>` (`v-58fc0098965d`, `v-c90a19bdcec7`, `v-61b6cce413bc`): none had both clean `c[24]` handling AND `BuildRawCoalesceGroups`.
- **Fix applied & verified on 3 key shaders (`be3cea3a37088f5a`, `acee113d1dc7611a`, `94f69aa807d1c5ee`):**
  - Restored `HostAddressBanks = gpuAccessor.QueryHostStorageHandles()` in `GtsContext`, `IsAddressCb`, `AddTarget`, `FindUniqueBaseAddressCb`, and `TryUnwrapHandle`, and restored `GmemMapLog2 = 13` / `GmemHintShift = 21` while keeping `BuildRawCoalesceGroups` intact.
  - Rebuilt `dmsh_xlate` (`0 warnings, 0 errors`), updated `dmsh_chain.lock`, regenerated `dmsh_chain.h` (`3e5abf49f401`) and `dmsh_chain_vk.h` (`682c0a9b9b8a`, ABI `4e5aa1485a71`).
  - Verified all 7 generated SPIR-V modules pass `spirv-val --target-env vulkan1.3`:
    - `be3cea3a37088f5a`: **0** `sbuf_ubo` bindings (neon-green volumetric fog bug gone), `dmsh_raw_base` active (3 calls, 2 `dmsh_raw_find`).
    - `94f69aa807d1c5ee` & `acee113d1dc7611a`: **432–462** raw loads coalesced down to **2** `dmsh_raw_find` binary searches (`dmsh_raw_base` active), plus valid unshifted `c[24]` `sbuf_ubo` offsets (`0x500..0x540`, `0x008`).
- **Full offline shader library rebuild running in background (`requiem-vk-v682c.service`):**
  - Script: `<case>/run_rebuild_v682c.sh` (`J=4`, resumable).
  - Output: `<case>/android-pack/shaders/v-682c0a9b9b8a/dmsh_vk.lib`
  - Progress JSON: `<case>/rebuild_v682c_progress.json`
  - Check status: `systemctl --user status requiem-vk-v682c` / `cat <case>/rebuild_v682c_progress.json`
- **APK rebuilt & staged offline:**
  - Added `1f04c3015cadf50e` (3rd `22bbbba97e8cf9f8` spinlock variant) to `DM_VK_CS_CAP_GROUPS` in `vka_draw.c` alongside `cc1baed32a8ed2e1` and `0d9d7953d2910767`.
  - Built release APK (`BUILD SUCCESSFUL in 1m 21s`, chain `682c0a9b9b8a`, ABI `4e5aa1485a71`) staged at `<case>/nxnative-android-requiem.apk` (32 MB, SHA-256 `b2d19c5fed1919d0174fb352ec437104fa5be0c481e4551042ddf11f65226258`).

### Next Steps When Y700 Is Free & `requiem-vk-v682c.service` Finishes
1. Install `<case>/nxnative-android-requiem.apk`.
2. Push `<case>/android-pack/shaders/v-682c0a9b9b8a/{dmsh_vk.lib,inputs.tsv}` to the Y700 SD card shader folder and remove `DM_VK_SHLIB` override from `env.txt` (APK now expects `v-682c0a9b9b8a` natively!).
3. Clear stale Turnip pipeline cache sidecars and test Wrenwood Street with `DM_VK_CS_CAP_GROUPS=8` (zero skipped shaders, zero `c[24]` corruption, coalesced G-buffer shaders!).

---

## 5. On-Device Test Results of `v-682c0a9b9b8a` & `v-c90a19bdcec7` A/B (2026-12-22, Update 4)

**Device status at pause:** Game force-stopped, `DM_VK_SHLIB` removed (back to native `v-682c0a9b9b8a`), **47% battery, 25.9 °C** (free for user's son).

### Key Learnings Confirmed Today
1. **`v-682c0a9b9b8a` solved the Turnip NIR compiler OOM (~8× less RAM!) & neon-green fog:**
   - Full library finished cleanly: **74,344 ok shaders / 100,375 modules**, every one valid for `spirv-val --target-env vulkan1.3`, 0 undecoded bindings (`3.0 GiB`).
   - Deployed APK + `v-682c0a9b9b8a/dmsh_vk.lib` over USB and booted all the way into **Wrenwood Street ("Look Around R")** at **25–27 °C, App 3.5 GiB, ZERO OOMs, ZERO GPU hangs, ZERO skipped shaders** (`DM_VK_CS_CAP_GROUPS=8`).
   - Turnip compiler `malloc` peaked at **334–674 MiB** on `v-682c0a9b9b8a` vs **4.8–5.7 GiB** LMK crashes on uncoalesced `v-c90a19bdcec7` — proving `BuildRawCoalesceGroups` is a massive win on Turnip.
2. **Three specific remaining bugs isolated in `v-682c0a9b9b8a` (pointing straight at `BuildRawCoalesceGroups` / `vk_android_spv.py` and/or `DM_VK_POOL_FB`):**
   - **Mesh-emu arena overflows (`1,500–2,526 MiB`) on `v-682c0a9b9b8a` EVEN with all 3 spinlock shaders skipped**, whereas **`v-c90a19bdcec7` had ZERO arena overflows** through the exact same scene! Since `v-682c` and `v-c90a` have identical bindings on tested shaders, the prime suspect is how `BuildRawCoalesceGroups` (`dmsh_raw_base` / `LoadRawOff` + 2-entry `gmem_*` private cache) interacts with `vk_android_spv.py` (`promote_locals`) or Turnip `ir3`!
   - **`be3cea3a37088f5a` (`96x54x32` volumetric fog) still outputs blown-out red-orange (`max = (10808, 146, 117)`) in `v-682c0a9b9b8a`:** Live-skipping `be3cea3a37088f5a` (`screenshots/v682c-skip-be3c.png`) removed 100% of the orange wash and revealed real textured brickwork and pavement.
   - **G-buffer albedo `att#8` (`426x240`, `pass 179708`) is still all-black (`0xff000000`, `max 0/0/0/255`)** while normals/roughness/motion (`att#7, #9, #10`) are populated. `DM_VK_BIND_LOG=acee113d1dc7611a` confirmed all 6 `sbuf_ubo` pointers bound validly; `acee113d1dc7611a` fetches all material albedos from the bindless texture pool (`fp_t2d_cb0_40000000`, set 1 binding 0) using texture IDs read via `dmsh_raw_base` / `LoadRawOff` — and `logs pool` printed zero `DM_VK_POOL_FB` activity!
3. **`v-c90a19bdcec7` A/B progress:** Compiled & cached ~10 of the giant uncoalesced shaders (`94f69aa807d1c5ee`, `64e450e5c44c4dad`, `4e4fa466a1233025`, `acee113d1dc7611a`, `f172f258`, `ca02cf94`, `2428ce24`, `666823a8`, `4e214f9b`, `86af1ea4`) with **zero** mesh-emu arena overflows before Android LMK killed the next 5.7 GiB compile.

### Planned Next Steps
1. **Offline Server Audit (No Tablet Needed!):**
   - **Inspect `dmsh_raw_base` + `LoadRawOff` + `dmsh_raw_find` after `vk_android_spv.py` (`promote_locals`)** in `be3cea3a37088f5a`, `acee113d1dc7611a`, and the indirect mesh-draw producer compute shaders, diffing against `v-c90a19bdcec7` (`be3c_vc90a.asm`) — check if `promote_locals` broke `dmsh_raw_base`'s `Private` cache variables (`gmem_lo/hi/span` / `gmem_h0lo..r1`), or if `LoadRawOff` / `TryMatchBindlessHandleBase` has a wrong offset/mask on Vulkan/Turnip.
   - **Audit `DM_VK_POOL_FB` (`vka_tex.c` / `vka_shader.c` / `vka_spvpatch.c`)** and `logs/v682c-wrenwood.log` to verify why `logs pool` showed zero `pfb` activity and whether `acee113d1dc7611a`'s bindless pool textures are actually being created and populated in set 1 binding 0!
   - Register `DM_VK_CS_COHERENT` and `DM_VK_CS_CAP_GROUPS` in `docs/env_switches.tsv` to silence the `[RED]` startup warnings.
2. **Next On-Device Test (When Y700 Is Free):**
   - Test the offline fix for `dmsh_raw_base` / `DM_VK_POOL_FB` (and/or complete the final 1–2 cached shaders on `v-c90a19bdcec7` for the visual baseline screenshot).

### New Archived Files (2026-12-22)
- `screenshots/v682c-title.png`, `screenshots/v682c-wrenwood2.png`, `screenshots/v682c-skip-be3c.png`
- `logs/v682c-wrenwood.log`

---

## 4. Archived Files From This Session

- `screenshots/v134-pool-wren.png` — Wrenwood Street before `c[24]` fix (neon green fog, `DM_LOG=pool` confirmed `DM_VK_POOL_FB` active).
- `screenshots/v134-skip-be3c.png` — Skipping `be3cea3a37088f5a` live removes 100% of the neon green flood.
- `screenshots/v134-c24fix-wrenwood2.png` — With `c[24]` stage-block offset (no VA40 mask): clean night sky + headlights at 17 fps, zero neon green.
- `screenshots/v134-va40-wrenwood4.png` — With `c[24]` stage-block offset + 40-bit VA mask: first textured brickwork/pavement appears, revealing the underlying `(lo << 4) - (lo & -64)` SPIR-V bug in `v-61b6cce413bc`.
- `screenshots/v134-fullbar-wrenwood.png`, `v134-cap1-wrenwood3.png`, `v134-cap8-wrenwood.png`, `v134-mesh1-wrenwood6.png`, `logs/v134-big100-clean.log` — Earlier session captures.
