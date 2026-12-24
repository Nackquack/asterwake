# Resident Evil Requiem (`0400A58024718000`) — Session Notes 2026-12-24

Device: Lenovo Legion Y700 Gen 4 (`TB322FC`, Adreno 830, Android 16), USB ADB `<device-serial>`.
Installed APK at end: `547b22aa2598df062e5f38c47d42eac4d1385e68c63d222a462511b716e7cf61`
(previous `02ed8fc3…` rebuilt with the new per-key compute cap; staged at
`<case>/nxnative-android-requiem.apk`).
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
