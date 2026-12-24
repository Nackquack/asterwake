# Resident Evil Requiem (`0400A58024718000`) — Session Notes (2026-12-23)

Device: Y700 `<device-serial>`, `dev.nxnative.android.requiem`. Every run below used the fixed save
`<sd>/Games/Switch 2/save-backups/0400A58024718000/20261222-214451` through the app's own
restore, and the guest-frame anchor (first 18-draw G-buffer pass + 900 frames), as agreed.

## 1. ARMSX2 axfl3-012: parked

- Native mesh (`DM_VK_MESH=1`): 4 `mesh draw ... on a device without VK_EXT_mesh_shader ... skipped`
  lines, black rectangles and silhouettes (`logs/ARMSX2_111332.log`).
- Mesh emulation (`DM_VK_MESH=0`, `DM_VK_MESH_EMU=1`, sparse buffer kept): no mesh skips, but
  16 mesh shaders are skipped with `mesh shader <key> is not drawn through compute: output
  built-in 7; its draws are skipped` (built-in 7 = PrimitiveId), among them the G-buffer
  `a49d4efddc2ac108` and `b08c2a342afbf2ff`. The picture still has missing street geometry
  (`logs/ME1.log`, `screenshots/ME1.png`).
- **Reason to stop:** the compute emulation path has no PrimitiveId output; it is a translator
  gap, not a tuning problem. Do not spend more runs on ARMSX2.

## 2. Banners A8xx r4 against Turnip Gen8 V41: equal speed, Banners less reliable

Three matched runs each at the anchor (`logs/BN1..3`, `logs/VN1..2`):

| | whole-frame warm p50 | 18-draw G-buffer pass p50 |
|---|---|---|
| Banners_A8xx_20261223_r4 | 101.3, 93.0 | 7.99, 8.24, 7.27 |
| Turnip_Gen8_patched_V41 | 105.3, 87.8 | 9.43, 7.79 |

The medians are 97.2 against 96.6 ms whole-frame and 8.0 against 8.6 ms on the 18-draw pass:
equal within drift. **Reliability decides it:** 5 cold boots on Banners gave 3 clean and
**2 GPU hangs during loading** (`logs/bn-boot4.log`, `bn-boot5.log`: `GPU hang: submission ...
0 draws, 3 clears / copies`, no fault details, host graceful exit), while V41 gave **5/5 clean**
(`logs/vn-boot1..5.log`). Banners was parked; V41 is primary.

## 3. Longer play session on V41: reproducible GPU hang at the first cutscene

Walking forward from the Wrenwood save with scripted stick holds and A presses reaches the first
story cutscene (police line, character close-ups; rendered correctly). Then the GPU hangs:

- `play` hung at frame 6078, `play2` at frame 5985, `play3` at frame 5941: **3/3 sessions**. The
  same sequence with `DM_VK_PSO_ASYNC=0` (`play3`) hung too, so background pipeline compilation
  is not the cause.
- Signature (`logs/play.log`, `play2.log`, `play3.log`): a queue parks at a guest event with
  `wants >= (wrapping) 182..184, holds 0`; the safety valve releases it repeatedly
  (`a GPU wait parked queue 4 ... its producer did not come ... released (16 so far)`); a CPU
  thread is blocked on a GPU fence; finally the timeline wait returns -4 and the device is lost.
- It is the same family as the CPU-event waits seen all along, but here it ends in device loss
  instead of recovering.

## 4. Stopped by a device drop

The `play4` session (with `DM_VK_QUAD_BFLY=0`) was cut short when the tablet disappeared from
both adb transports (USB and <device-ip>) after round 4, frame 5641. It has not come back yet.
No conclusion is drawn from play4; the env on the tablet now has `DM_VK_QUAD_BFLY=0`,
`DM_VK_QUAD_MAX_SITES=64`, `DM_VK_PSO_ASYNC` removed, driver `Turnip_Gen8_patched_V41`.

## 5. Next when the device is back

1. Rerun the play session with `DM_VK_QUAD_BFLY=0` (and once with `=1`) to see whether the
   cutscene hang depends on the Quad rewrite.
2. If it does not, bisect the hanging submission: `DM_VK_GPUPROF=2` + `DM_VK_GPUPROF_LIST=1`, or
   skip suspicious shader keys through `DM_VK_DISPATCH_SKIP_KEY`, to name the draw that hangs.
3. Check whether the cutscene can be passed by not sending input (let it play) or by skipping it.
4. Only then return to driver/performance work.

## 6. Root cause of the cutscene hang: `DM_VK_QUAD_BFLY=1`

The tablet came back over USB; the installed APK was re-verified (`02ed8fc3…`, rebuilt 09:09 with the
current tree) and the anchored play session was re-run:

| run | config | outcome |
|---|---|---|
| play, play2, play3 | `QUAD_BFLY=1` (3 sessions) | GPU hang at the first cutscene, frames 5941-6078 |
| play5 | `QUAD_BFLY=0` | **passes the cutscene** into the next area (forklift alley), frame 7501, 30 fps, GPU 29 ms |
| play6 | `QUAD_BFLY=1` (re-test) | GPU hang again at the same cutscene, frame 5881 |
| play7 | `QUAD_BFLY=0` (16 rounds) | frame 13381, no hang, 1 `[RED]` (ADPF) |

So the cutscene GPU hang is caused by the Quad swap rewrite (`DM_VK_QUAD_BFLY=1`), not by the driver
or the loading path. `QUAD_BFLY=0` is final; `QUAD_MAX_SITES` no longer matters. The splits earlier
are consistent with this: the many-site material shaders were slower with the rewrite, and one of
the cutscene shaders evidently loses convergence on Turnip.

### Progress beyond Wrenwood
With `QUAD_BFLY=0` the game passes the first story cutscene (police line) and reaches the forklift
alley cutscene, rendering cleanly at 30 fps / ~29 ms GPU / 19-20 ms in passes. It then waits for the
player to hold `X` (Skip) or advance the dialogue. Next: script that hold and go further, and 5/5
cold boots on the final configuration.

## 7. Final configuration and validation (2026-12-23 evening)

- **Driver:** `Turnip_Gen8_patched_V41` (Banners tested equal but 2/5 boots hung; V41 10/10 clean boot attempts across both configs).
- **`DM_VK_QUAD_BFLY=0`** (the rewrite hangs the first cutscene). `DM_VK_QUAD_MAX_SITES=64` is inert with it off. `DM_VK_RAWOFF_FLAT=0`, `DM_VK_MESH=1`, `DM_VK_SPARSE_BUF=1`, `DM_VK_PSO_ASYNC` removed (default).
- **5/5 cold boots** (`logs/q0-boot1..5.log`): restore -> title -> load -> Wrenwood anchor + 200 frames, no device-lost / GPU hang / crash / OOM / arena overflow / shader skip; only the known ADPF warning.
- **Long sessions:** `play7` 16 rounds to frame 13381 and `play8` past the cutscene into the forklift crime-scene area: gameplay HUD ("Investigate the crime scene"), inventory screen, 30 fps / 33.3 ms / GPU ~29 ms in the lighter area, 1 `[RED]` (ADPF) per run, no GPU hangs.
- **Progress:** fixed save -> Wrenwood street -> police-line cutscene -> forklift alley cutscene -> controllable forklift-area gameplay (inventory). Screenshots: `play5-6.png`, `play5-8.png`, `play7-12.png`, `play8-8.png`, `play8-12.png`.
- **Frame generation (`DM_LSFG=1`, 2x, env override):** Wrenwood anchor stats `13.1 fps (17.8 presented)`, present latency p50/p90 `101.5/123.2 ms`; without it `11.5 fps (11.5 presented)`, `85.5/129.1 ms`. Title/menus 30 -> 60 presented. Left enabled in `env.txt`; remove `DM_LSFG=1` for the lower-latency native path.
- **Remaining gap to "great":** Wrenwood street is ~10-13 fps native (GPU ~80-95 ms), dominated by the `acee113d1dc7611a` material pass. That is the one open performance lead (handoff step 4: ablation of the acee pass).
- Installed APK `02ed8fc39b95da402732813ad8111cfd7df2c09fbc1a3a2ac9abf399c3cf151e` (matches the staged file).
