# Resident Evil Requiem (`0400A58024718000`) — Session Notes 2026-12-24

Device: Lenovo Legion Y700 Gen 4 (`TB322FC`, Adreno 830, Android 16), USB ADB `<device-serial>`.
Installed APK at end: `547b22aa2598df062e5f38c47d42eac4d1385e68c63d222a462511b716e7cf61`
(previous `02ed8fc3…` rebuilt with the new per-key compute cap; staged at
`<dump>/nxnative-android-requiem.apk`).
Final env snapshot: `envs/env-final-20261224.txt`.

## 1. New Game / initial-video GPU hang (archived crashes)

Archived first:
- `logs/crash_20261224-090919.log`, `envs/env-current-20261224.txt`,
  `screenshots/crash-dialog-20261224.png`: user's crash (New Game / initial video), GPU hang
  during loading at frame ~835 (45 draws, 6 clears/copies), LSFG was on.
- `logs/crash_20261224-091547-newgame.log`: reproduced with `DM_LSFG` removed, hang at
  frame ~2744.

What the logs show:
- Immediately before each hang, the new compute shader **`6e9beab8951c1c7f`**
  (`cs_sdf.bin`, `/re_chunk_000.pak.patch_005.pak#22bbbba97e8cf9f8#SDF#var37`, local 32,1,1,
  shared 3072 B) is detected as a persistent-thread atomic loop and dispatched as
  128,1,1 (direct dispatch).
- `DM_VK_DISPATCH_LOG=1` confirmed the repeated dispatch; hang occurs after the dispatch.
- **Group cap experiments** (New Game cold start, fresh title): default cap 8 hangs; 4 hangs
  later; 2 hangs (tested to 36 s); **1 passes** the hang point. `DM_VK_CS_CAP_EXEMPT` (leave
  uncapped at 128) also hangs, so both 128 and 8 deadlock; `DM_VK_CS_COHERENT=0` and
  `DM_VK_HALF_BCAST=0` did not change the hang.
- **Skipping** the shader (`DM_VK_DISPATCH_SKIP_KEY=6e9beab8951c1c7f`) avoids the hang and
  reaches Wrenwood, but the street render is corrupted (large white/black blocky geometry,
  missing lighting), so skipping is not a fix. The shader is needed and runs in street too.
- **Workaround adopted:** per-shader workgroup cap `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1`
  (other persistent compute shaders stay at `DM_VK_CS_CAP_GROUPS=8`). With this, New Game
  plays through the opening video, the FBI-office cutscene and into the Wrenwood street
  cutscene with correct rendering (19 fps, GPU 48.5 ms, 27 °C battery).
- **Still open:** sending `X~4` to skip the long opening cutscene at frame ~5461 caused a
  second GPU hang at frame 5551 after a 240-draw/8-copy submission
  (`logs/newgame_cap1_hang_100129.log`). Without X-skip the opening cutscene auto-played
  normally for >5 minutes but had not reached controllable Wrenwood when interrupted; not
  yet validated all the way through the opening to gameplay on New Game. Skipping the
  cutscene is not required for the street benchmarks below, which use the fixed save.

New switches (in current build; docs/env_switches.tsv):
- `DM_VK_CS_CAP_KEY=<hex>:<n>[,…]` live, per-shader cap for persistent compute shaders.
- `DM_VK_CS_CAP_EXEMPT=<hex>[,…]` live, diagnostic exemption from the global cap.
- Code: `dm/gfx/vk_android/vka_draw.c` (`cs_cap_for`, `cs_cap_exempt`),
  `vka_switches.h`, `docs/env_switches.tsv`.

## 2. Wrenwood anchored benchmarks (fixed save `20261222-214451`, anchor +900)

Stable config: V41, `QUAD_BFLY=0`, `RAWOFF_FLAT=0`, `MESH=1/EMU=0`, `SPARSE_BUF=1`,
`HALF_BCAST=241`, `GRAPHICS_SCALE=1`, `RAM_BUDGET_MB=5000`, `KEEP_FRAMES=120`, LSFG off
for measurement. Each run: 4×112-frame captures, `stats`, screenshot; warm stats exclude
first 112 frames. All logs in `logs/`.

| Run | Change | warm mean ms | p50 | p90 | stats GPU ms | notes |
|---|---|---|---|---|---|---|
| `W0` | baseline | 105.0 | 98.2 | 146.1 | 114.4 | 10.9 fps stats; 1568 draws |
| `W0b` | baseline repeat | 100.8 | 94.7 | 130.5 | 99.4 | 8.5 fps stats; 1490 draws |
| `S2` | `DM_GRAPHICS_SCALE=2` | 88.5 | 85.9 | 115.2 | 80.3 | 12.7 fps stats; image softer |
| `S2b` | scale=2 repeat | 88.4 | 83.6 | 113.5 | 108.2 | 10.8 fps stats |
| `MEM` | `RAM_BUDGET_MB=6000`, `KEEP_FRAMES=600` | 98.3 | 88.7 | 129.8 | 83.6 | evicted 1668 (337 MiB), remade 122 (17 MiB) |
| `MEM2` | memory repeat | 104.7 | 97.5 | 139.2 | 116.6 | evicted 1696 (374 MiB), remade 123 (28 MiB) |
| `SKIPACEE` | `DM_VK_DRAW_SKIP_KEY=acee113d1dc7611a` | 88.3 | 81.7 | 104.0 | 79.2 | 121 draws skipped/frame |
| `CONSTACEE2` | `acee` constant-colour via `DM_VK_SPV_OVERRIDE` | 88.5 | 84.5 | 104.9 | 78.8 | 0 draws skipped; patched module 0 active |

Derived:
- **Resolution scale 2:** mean −14% (88.45 vs 102.9), p50 −12% (84.75 vs 96.45), p90 −17%
  (114.35 vs 138.3) across the two pairs. It is real but below the ≥15–20% threshold and the
  image is visibly softer/blurrier (see `screenshots/S2.png` at 1066×600 vs `W0.png` at
  1280×720; text/rain/foreground softer). **Decision: stay at scale 1**; keep scale 2 as an
  optional performance preset.
- **Memory 6000/600:** cache churn clearly drops (evicted 1682 vs 1916 avg; remade images
  122.5 vs 333.5 avg, −63% MiB from 89.6 to 22.9). Frame time does **not** improve within
  drift (mean 101.5 vs 102.9, p50 93.1 vs 96.45). **Decision: revert to 5000/120**; memory
  churn is not the FPS bottleneck on this configuration.
- **`acee` ablation:** skipping all 121 `acee…` draws cuts ~15–17 ms off the frame
  (mean 88.3 vs 102.9; p50 81.7 vs 96.45). Replacing the shader with a constant-colour
  output (patched SPIR-V for all 3 library variants, `spirv-val` valid, active module 0
  replaced per log) gives essentially the same frame time (mean 88.5, p50 84.5, p90 104.9,
  stats GPU 78.8 vs ~106.9 baseline). The 18-draw control pass is unchanged (p50 ~10.5 ms).
  **Conclusion: the cost is pixel-shader execution (the `acee` shader's own code/loads), not
  draw/PSO/state overhead.** Next step is selective neutralization inside `acee` (bindless
  texture samples, raw global loads, subgroup shuffles) rather than more global tuning.
- `CONSTACEE2` screenshot confirms the constant-colour override is active: characters and
  materials that use `acee` render flat white (`screenshots/CONSTACEE2.png`).

## 3. Thermals observed

Battery temperature reported by `dumpsys battery`: 25.5–29.1 °C across the short (~2–3 min)
anchored runs; sysfs thermal zones 41.8–45.3 °C. Overlay CPU temp stayed 23–29 °C.
No thermal throttling during these short runs; the user reports heat on longer play, so a
longer sustained session is still the right measurement for thermals.

## 4. Files

Added/changed this loop:
- `dm/gfx/vk_android/vka_draw.c` (`DM_VK_CS_CAP_KEY`, `DM_VK_CS_CAP_EXEMPT`)
- `dm/gfx/vk_android/vka_switches.h`, `docs/env_switches.tsv`
- logs: `logs/W0.log`, `W0b.log`, `S2.log`, `S2b.log`, `MEM.log`, `MEM2.log`,
  `SKIPACEE.log`, `CONSTACEE.log` (override not readable test), `CONSTACEE2.log`,
  `crash_20261224-090919.log`, `crash_20261224-091547-newgame.log`,
  `newgame_cap1_hang_100129.log`, `newgame_cap4_hang_095843.log`,
  `0400A58024718000-20261224-095843.log` (cap4 crash), `...100129.log`
- screenshots: `W0.png`, `W0b.png`, `S2.png`, `S2b.png`, `MEM.png`, `MEM2.png`,
  `SKIPACEE.png`, `CONSTACEE2.png`, `crash-dialog-20261224.png`
- envs: `env-final-20261224.txt` and per-run `env-<label>.txt` from the benchmark script.

Final env additions vs 2026-12-23: `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1`,
`DM_VK_CS_CAP_GROUPS=8`, `DM_VK_CS_COHERENT=1`, `DM_GRAPHICS_SCALE=1`,
`DM_VK_RAM_BUDGET_MB=5000`, `DM_VK_RAM_SAVER_KEEP_FRAMES=120`, `DM_VK_QUAD_BFLY=0`,
no `DM_LSFG`.

## 5. Follow-up stability attempt (X-skip hang) — 2026-12-24 ~10:30–10:40

- **Normal New Game path (no X-skip) proved once end to end:** with `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1`,
  `DM_VK_CRASH_TRACE=1` and the rest of the final config, New Game auto-played through
  the initial video, opening cutscenes and Wrenwood street cutscene into **controllable
  Wrenwood gameplay** ("Move" prompt, 11 fps, GPU 80 ms, 27 °C, battery 15%). Log
  `logs/newgame_autoplay_success_20261224.log` (1 `[RED]`, the ADPF warning), screenshot
  `screenshots/newgame_autoplay_gameplay_20261224.png`.
- **The X-skip hang could not be reached again:** two fresh New Game attempts with the same
  cap died before the Wrenwood cutscene:
  - `DM_VK_CRASH_TRACE=1` run (`logs/newgame_crash_trace_113221.log`): GPU hang at frame
    2797 (75 draws / 13 clears), during heavy `vk-psoasync` pipeline compilation
    (frames 2648–2788). Crash trace was inconclusive: last confirmed marker frame 2281
    (compute `98ab59366959fca7`), 52 unobserved markers (frame 2282 compute
    `52b1e1910b9bc481`/`a6536de1c654d0a3`), 348,378 markers omitted across the run;
    "unconfirmed work does not identify a faulting command".
  - `DM_VK_PSO_ASYNC=0` + crash trace (`logs/newgame_pso_async0_113602.log`): GPU hang even
    earlier at frame 2241 (82 draws / 13 clears); last confirmed compute marker frame 2124
    (`536fff9824281876`), 354 unobserved, 81,977 omitted. **Async pipeline compilation is
    not the cause.**
- **Conclusion:** `6e9beab8951c1c7f:1` is a partial/intermittent workaround, not a reliable
  fix for the New Game hangs; the X-skip hang remains unreproduced and uninvestigated.
  Possible next step: bisect the loading compute shaders via `DM_VK_DISPATCH_SKIP_KEY` or
  `DM_VK_CRUMBS=2` on a fresh run once the device has charge, and test whether the hang is
  in a compute dispatch or the 75–82 draw graphics submission.
- Device left force-stopped; env cleaned (removed `DM_VK_CRASH_TRACE`, `DM_VK_PSO_ASYNC`,
  live dispatch/profiling overrides), final snapshot `envs/env-final-20261224.txt`.
  Battery 14% and charging on USB.

## 6. Follow-up: crumbs run + selective `acee` ablations (2026-12-24 ~12:30–13:20)

### Breadcrumbs run (New Game with X skip)
- `DM_VK_CRUMBS=2`, `6e9beab8951c1c7f:1`, clean final env. New Game auto-played into the
  Wrenwood cutscene; `X~4` was sent at frame ~5401 and the game **did not hang** — it
  continued past frame 8101 with 2 `[RED]` lines (ADPF warning + one recovered GPU-wait-for-
  CPU line). Log: `logs/newgame_crumbs_xskip_success_20261224.log`, screenshot:
  `screenshots/newgame_crumbs_xskip_gameplay_20261224.png`.
- This supports that the earlier "X-skip hang" at frame 5551 was likely the same
  intermittent New Game/loading hang rather than X itself, and/or that timing changes
  (crumbs barriers) avoid it. The intermittent New Game hang remains unresolved.

### Selective `acee113d1dc7611a` ablations
Patched all 3 library variants of `acee113d1dc7611a` (extracted from
`android-pack/shaders/v-b5a837f4ba21/dmsh_vk.lib`, `spirv-val --target-env vulkan1.3`
valid) and loaded them via `DM_VK_SPV_OVERRIDE` on the fixed-save anchored benchmark. Logs
confirm `a module replaced by patched file 0` in every run (override active). Warm stats
exclude the first 112 frames; baseline drift is large (see W0→W2).

| Run | Patch | warm mean ms | p50 | p90 |
|---|---|---:|---:|---:|
| `W0` / `W0b` | baseline (early) | 105.0 / 100.8 | 98.2 / 94.7 | 146.1 / 130.5 |
| `W2` | baseline (repeat, same time window as ablations) | 95.5 | 90.5 | 113.4 |
| `TEX` | 29 image sample/fetch results → null constant | 93.9 | 89.0 | 119.8 |
| `SHFL` | 2 shuffle ops in helpers `%152`/`%153` (104 calls) → copy of input value | 92.8 | 86.0 | 117.7 |
| `RAW` | raw-load helper `%149` physical `OpLoad` (462 calls) → null constant | 85.5 | 81.0 | 103.7 |
| `RAW2` | same, repeat | 82.5 | 80.2 | 91.5 |
| `CONSTACEE2` | all output stores → 1.0 | 88.5 | 84.5 | 104.9 |
| `SKIPACEE` | skip the 121 `acee…` draws | 88.3 | 81.7 | 104.0 |

Interpretation:
- **Raw global-memory loads are the dominant single class.** Against the same-window
  baseline `W2` (95.5 ms mean), neutralizing the raw-load helper drops to 82.5–85.5 ms
  (p90 91.5–103.7 vs 113.4), matching the full constant-colour ablation (~88.5) and
  draw-skip (~88.3). The texture and shuffle ablations are near the same-window baseline
  (93.9 / 92.8 mean; p90 slightly worse), i.e. small/noisy rather than the main cost.
- Caveat: the RAW patch replaces the load result with a constant; the SPIR-V still has its
  29 image ops and 2 shuffle ops, but Turnip/NIR may propagate the constant and DCE some
  dependent work, so the exact isolated raw-load cost needs a shader dump/instruction-level
  check. TEX/SHFL patches can likewise be folded by the compiler. Still, the ordering is
  clear enough to prioritize the raw-load/address path next.
- Patch sources: `<scratch>/ablate_acee.py` and `<scratch>/acee-patch/` (device
  copies under `/sdcard/ablate/`); override env was removed after the runs.

### Sustained session (in progress at time of writing)
- Started 21-minute fixed-save Wrenwood session with the clean final config, sampling
  battery/temperature/thermal zones/frame count every 10 s into `sustained-samples.tsv` and
  log `sustained.log` (see section 7 once complete).

## 7. Sustained 21-minute Wrenwood run (completed)

118 samples over t=0..1251 s (`sustained-samples.tsv`), 119 `ctl: stats` lines covering
guest frames 4672..16747 (`sustained.log`), clean final config, fixed save, no LSFG.

- **Thermals (first 3 min → last 3 min, mean):** battery 26.92 °C (26.1–27.5) → 31.29 °C
  (31.1–31.5), level 51→44%; gpuss-0 50.7 → 53.7, gpuss-1 52.9 → 55.7, gpuss-4 56.3 → 58.7,
  gpuss-7 54.8 → 57.4; cpu-0-0-0 61.2 → 61.5, cpu-0-5-1 62.8 → 64.4, cpuss-0-0 63.2 → 64.1;
  ap-therm 35.5 → 38.8; ddr 51.6 → 54.2; back_temp 28.2 → 31.8; batt-pack-therm 26.9 → 30.7;
  quiet-therm 24.9 → 29.0. Mild warm-up, no thermal cliff (GPU zones span 48–62 °C overall).
- **Frame time trend (last-60-frame stats, first 15 vs last 15 lines):** fps 10.65 → 9.66;
  frame ms p50 95.6 → 101.2, p90 126.7 → 144.4, mean 106.1 → 108.8; GPU ms p50 90.3 → 97.6,
  p90 122.8 → 141.9, mean 101.1 → 104.1. 3-min bucket fps: 10.68, 9.90, 10.32, 9.52, 9.82,
  9.56, 9.70; frame p50 97.3 → 101.2 ms; GPU p50 92.5 → 96.6 ms. ~9–11% degradation over
  21 min, consistent with mild thermal/clock drift.
- **Memory / texture cache:** no OOM or eviction cliff. RAM saver ended at total 6173.2 MiB
  (anon 307.5, swap 613.0, GPU 3976.6 via memory budget), allocated cache 2365.9 MiB,
  cap 1200.9 MiB, 141.3 MiB free in blocks; cumulative evicted 4321 images (1199.4 MiB),
  made again 955 (355.8 MiB) within 1800 frames; drain freed 0 live images. Texture cache
  working set ~1067–1225 MiB, kept ~1143–1206 MiB, MemAvailable fell from 2563 to 1878 MiB
  of 11164 but plateaued after the first quarter.
- **Stability:** 0 fence-timeout / GPU-hang lines; 1 ADPF warning (`[RED]`) and 105
  `[RED] GPU wait for the CPU` warnings (line quarters 0/34/34/37), none fatal. Note: these
  200 ms GPU-wait-for-CPU lines also appear intermittently in other runs (and are not unique
  to thermal load).
- **Interpretation:** sustained play is stable and warm but not throttling hard; the ~10%
  frame loss roughly tracks the GPU-zone/battery temperature rise. No evidence that memory
  churn caused a collapse. Zone order in `sustained-zones.txt` is shell-glob lexicographic
  (`thermal_zone0, thermal_zone1, thermal_zone10, ...`); names were mapped before citing.

## 8. Raw lookup vs raw physical load split (HINTONLY ablation)

- Offline patch replaced `dmsh_raw_find` with its safe hint fast path (`valid hint ? hint
  entry : 0`), removing the binary-search fallback while keeping all 462 physical loads in
  `%149` intact; all 3 acee variants `spirv-val` valid.
- First unsafe attempt (returning the hint word even when its tag did not match) hung the
  run (`NO ANCHOR`); the safe version ran the anchored Wrenwood benchmark cleanly:
  `HINTONLY` GPU warm mean 99.7 ms, p50 88.9, p90 134.1 vs same-window baseline `W2`
  95.5/90.5/113.4. `RAW` (physical load → null constant) remained 85.5/81.0/103.7 and
  `RAW2` 82.5/80.2/91.5.
- **Conclusion:** removing the lookup/search while keeping the loads does not recover the
  RAW gain (if anything slightly slower/noisier). The cost is in the physical raw-memory
  loads/address path, not the table lookup/search. Caveat: the patch only bypassed the
  search fallback; hint misses returning 0 could redirect some loads to the sink, so this is
  supporting evidence rather than a perfect isolation.
- `<scratch>` scripts (including `ablate_hint.py`) were on tmpfs and were cleared by
  the later server reboot; results are archived in `logs/HINTONLY.log` and this note.

## 9. `DM_VK_RAWOFF_FLAT` offline proof and single device check

### Offline golden verification
- Implemented a SPIR-V interpreter golden comparison of original `LoadRawOff` vs
  `vka_spv_rawoff_flat` output. Covered both entries (h0/h1), `split`, `split_lo`, `r1`
  boundaries, both-true (h0 wins), OOB/sink masking, unaligned bases/offsets, and 32-bit
  carries into the high address word. Sink words were given nonzero bytes (0xa5) to prove
  OOB loads are masked to 0; the gmem table was synthetic with entry 0 words 6/7 = sink.
- All 10 matched modules extracted from `dmsh_vk.lib` passed 380/380 cases in mode 1:
  `acee113d1dc7611a` v0/v1/v2 (helper id 149), `566203364a3705ca` v0/v1/v2 (id 155),
  `e098bec3043e0434` v0/v1/v2 (id 214), `e098d1c9c598ea83` v0 (id 99). Output is one label,
  zero branches/selection merges, two gmem-map accesses (entry 0 words 6 and 7), and
  `spirv-val --target-env vulkan1.3` passes for every output.
- Mode 2 (documented single-entry h0 fast path) passed `spirv-val` and the h0-only oracle
  380/380 on spot-checked acee/5662/e098 modules (in1-only cases intentionally use the sink
  and return 0). Full per-module hashes/results: `rawoff_flat_golden_20261224.txt`.
- Added permanent regression test `dm/tools/tests/test_vka_rawoff_flat.py` (synthetic
  translator-shaped module, host-built `vka_spv_bcast.c`, both modes + branchless/sink-word
  structural checks; passes locally with `python3 -m unittest`).
- Inspection confirms mode 1 selects `lo/hi = in0 ? h0 : h1` (`ok = in0 || in1`);
  mode 1 address base is `ok ? (in0 ? h0 : h1) : sink` with `off_s = ok ? offset : 0`, and
  the result is masked to 0 when `!ok`. This matches the original helper's branch semantics.

### Device check (`DM_VK_RAWOFF_FLAT=1`, anchored fixed-save)
- Run `RAWOFF1` (4×112 captures, anchor 4681 target 5581): `spirv-val` not applicable on
  device, but log showed `LoadRawOff helper(s) flattened branchless` (cap 16 lines, 7+
  shaders including `be3cea3a37088f5a`, `80d9e67517c9dc1f`, `cc1baed32a8ed2e1`,
  `214b4079422772c2`, `a49d4efddc2ac108`, `0fbbe8162e98d9c6`, `7655417b32e95a1c`), zero
  `rawoff_flat failed` lines.
- Screenshot `screenshots/RAWOFF1.png` visually clean, same scene/lighting/characters as
  `W2.png` (lower raw pixel correlation is from cutscene animation timing, not artifacts).
- Performance NOT a win: GPU warm mean 102.2 ms / p50 88.7 / p90 136.6 vs `W2`
  95.5/90.5/113.4; 12 `GPU wait for the CPU` `[RED]` lines vs 0 in `W2` (capture block
  p50s 84.5/93.8/82.1/88.5 vs W2 79.8/87.6/80.4/96.3). Single run, but no reason to keep
  it enabled. Env restored to `DM_VK_RAWOFF_FLAT=0`; stable config unchanged.

## 10. Clean New Game attempts (no CRUMBS, `6e9beab8951c1c7f:1`)

Logs `logs/newgame_clean_ng{1,2,3}.log`, results `newgame_clean_results.txt`. Sequence per
`<scratch>/newgame_start.sh`: fresh force-stop, title → New Game (Standard Modern).

| Attempt | Result | Detail |
|---|---|---|
| `ng1` | **SURVIVED (auto-play)** | Reached frame 9121, 58 street 18-draw passes, 9 `[RED]` (ADPF + 8 GPU-wait), no GPU hang; screenshot `screenshots/newgame_clean_ng1.png` clean Wrenwood street. X was sent at title before New Game, so this was auto-play, not cutscene skip. |
| `ng2` | **HANG** | GPU hang at frame 3012 (77 draws, 13 clears) during loading, last prof frame 3001; device-lost graceful exit; no X sent (before 5401). 15 `[RED]` incl. GPU hang lines. |
| `ng3` | **SURVIVED with X-skip** | `X~4` sent at frame 5401; continued past the earlier frame-5551 hang point to frame 8461 with 118 street 18-draw passes and no hang marker; hit the 660 s script timeout 39 frames short of the 8500 target. 18 `[RED]` (ADPF + 17 GPU-wait). |

- **Conclusion remains:** with the clean final config and `6e9beab8951c1c7f:1`, New Game
  loading hangs are intermittent (1 hang in 3 clean attempts, at frame 3012), while normal
  auto-play and X-skip can both survive. The earlier X-skip hang at frame 5551 was not
  reproduced in ng3.
- **Blocked:** `ng4`/`ng5` and fresh W0/W0b re-baseline were not run because the server
  rebooted during ng4 startup; after reboot the Y700 is absent from USB
  (`lsusb`/`adb devices` empty) and wireless `<device-ip>:5555` returns connection
  refused. Device is pingable on Wi-Fi (`<device-ip>`), so it is powered but ADB is
  unavailable. `<scratch>` was also cleared by the reboot.

## 11. Files added/changed this loop

- Repo: `dm/tools/tests/test_vka_rawoff_flat.py` (new); `dm/games/0400A58024718000/README.md`,
  `COMMUNITY_HANDOFF.md` (updated below); `docs/env_switches.tsv` unchanged (`RAWOFF_FLAT`
  remains default 0).
- Evidence: `sustained-samples.tsv`, `sustained-zones.txt`, `sustained.log`,
  `rawoff_flat_golden_20261224.txt`, `newgame_clean_results.txt`,
  `logs/HINTONLY.log`, `logs/RAWOFF1.log`, `logs/newgame_clean_ng1.log`,
  `logs/newgame_clean_ng2.log`, `logs/newgame_clean_ng3.log`,
  `screenshots/HINTONLY.png`, `screenshots/RAWOFF1.png`,
  `screenshots/newgame_clean_ng1.png`, envs for HINTONLY/RAWOFF1, and updated
  `SESSION_NOTES_20261224.md`.
