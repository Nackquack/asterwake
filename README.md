# Validation evidence archive — Resident Evil Requiem on Y700 / Turnip

This branch (`y700-evidence`) holds the raw validation material for the
[`y700-requiem`](https://github.com/Nackquack/asterwake/tree/y700-requiem) branch and
[`COMMUNITY_HANDOFF.md`](https://github.com/Nackquack/asterwake/blob/y700-requiem/COMMUNITY_HANDOFF.md).
It is an orphan branch separate from the source branch so the source branch stays clean.

## Sanitization / format

- Text logs and notes had author local paths, the device serial, LAN addresses, hostnames,
  dump-source names and Android user-data paths replaced with `<...>` placeholders.
  No game files, keys, ROMs or dump links are present.
- `logs/` holds every run log from the case folder, gzipped (`.log` → `.log.gz`, ~8.3 MB from
  ~91 MB; 139 logs). Read with `zcat logs/<name>.log.gz | less` or `zgrep`.
- `screenshots/` holds all PNGs re-encoded as WebP, longest side 1280 px, quality 78
  (~9.6 MB from 410+ MB of mostly uncompressed device captures; 224 images). Original PNGs
  remain with the fork owner if a lossless image is needed.
- `envs/` has every `env*.txt` used in the runs; `env-final-20261224.txt` is the validated
  final configuration (`DM_VK_RAWOFF_FLAT=0`).
- `session-notes/` has the day-by-day working notes (2026-12-21 through 2026-12-24).
- `case-file/` has the earlier case file summary, `HANG-SHADERS.md` and the upstream resource
  list from 2026-12-19.
- `analysis/` and `excerpts/` have the shader disassembly/diff notes and log excerpts from
  the bring-up.
- `scripts/` has sanitized, parameterised copies of the anchored benchmark, play-session,
  cold-boot and log-parsing scripts used to produce the numbers.

## Key evidence index

| File(s) | What it shows |
|---|---|
| `logs/q0-boot1..5.log.gz` | 5/5 clean cold boots on final config (`QUAD_BFLY=0`, V41): each reaches Wrenwood and renders 200+ frames, no hang/crash markers, only the ADPF `[RED]` |
| `logs/vn-boot1..5.log.gz` | V41 5/5 clean cold boots (`QUAD_BFLY=1`, before the Quad fix) |
| `logs/bn-boot1..5.log.gz` | Banners A8xx r4 cold boots: 3 clean, **2 GPU hangs during loading** (boot 4/5) |
| `logs/play.log.gz`, `play2.log.gz`, `play3.log.gz` | First story cutscene GPU hang with `QUAD_BFLY=1` (frames 6078/5985/5941); `play3` also had `DM_VK_PSO_ASYNC=0` |
| `logs/play5.log.gz`, `play7.log.gz`, `play8.log.gz` | `QUAD_BFLY=0`: cutscene passed; 16-round play session to frame 13,381; forklift crime-scene gameplay (HUD, inventory), 30 fps / ~29 ms GPU in the next area |
| `logs/play6.log.gz` | `QUAD_BFLY=1` re-test: first cutscene GPU hang again (frame 5881) |
| `logs/LS1.log.gz` | `DM_LSFG=1` 2× on the street anchor: 13.1 game / 17.8 presented fps, present latency p50/p90 101.5/123.2 ms |
| `logs/A*.log.gz`, `logs/B*.log.gz`, `C_A1.log.gz`, `C_B1.log.gz` | Anchored Quad A/B runs (`A`=QUAD 1, `B`=QUAD 0) with `GPUPROF_SPLIT=1` (A4–A12, B5–B6) and split-free captures (C_*) |
| `logs/BN1..3.log.gz`, `VN1..2.log.gz` | Banners vs V41 anchored runs (warm whole-frame p50 97.2 vs 96.6 ms; 18-draw pass 8.0 vs 8.6 ms) |
| `logs/ME1.log.gz` | ARMSX2 axfl3-012 with `DM_VK_MESH=0 DM_VK_MESH_EMU=1`: 16 mesh shaders skipped on `output built-in 7`, geometry still corrupt |
| `logs/ARMSX2_111332.log.gz` | ARMSX2 native mesh: `mesh draw ... on a device without VK_EXT_mesh_shader ... skipped` and corrupted rendering |
| `logs/bench_Banners_A8xx_20261223_r4.log.gz`, `bench_qcom_*.log.gz` | Earlier driver comparison runs |
| `logs/0400A58024718000-20261222-181611.log.gz` | Original unarchived 22-minute Wrenwood run (`QUAD_BFLY=1`, 70 `[RED]` GPU-wait lines) |
| `logs/final-clean-20261222.log.gz` | Earlier clean Wrenwood deployment log from 2026-12-22 (before the final Quad/triage runs) |

Screenshots worth opening first: `wrenwood_final_clean_20261222.webp`,
`play5-6.webp`, `play5-8.webp` (cutscene and forklift area), `play7-12.webp` / `play8-8.webp`
(gameplay HUD/inventory), `ME1.webp` (ARMSX2 mesh emulation missing PrimitiveId),
`bench_Banners_A8xx_20261223_r4.webp`.

## Reproducing the main measurements

Use `scripts/bench_anchor.sh` (anchored A/B run), `scripts/play_session.sh` (walking /
cutscene progression) and `scripts/cold_boots.sh` (5 cold boots). They require the app's
fixed save backup restored through the launcher UI; the scripts move other backups aside to
an archive folder but never delete saves.

Typical benchmark command (device serial set for your adb):

```sh
export ADB_SERIAL=<serial>
export OUT=$PWD/out
scripts/bench_anchor.sh A_next 1 900   # run label, QUAD_BFLY, frame offset
scripts/bench_anchor.sh B_next 0 900
```

Then inspect the logs with `scripts/parse_split.py` (shape comparisons),
`scripts/parse_pixel_keys.py` (per-pixel-shader time) and `scripts/summarize_log.py`.

## Known caveats

- **Thermal / clock drift is large.** The same `acee113d1dc7611a` pass ranged 0.05–0.11 ms/draw
  across runs; a single run is not a result. Compare ≥3 matched pairs, warm caches, and treat
  differences under the drift as noise.
- `DM_VK_GPUPROF_SPLIT=1` changes the frame's submission structure slightly (each draw gets its
  own pass) and can exaggerate differences; the split-free C_A/C_B check did not reproduce the
  18-draw-pass ordering. Use split for attribution only.
- The 22-minute `181611` log predates several fixes and has 70 `[RED]` CPU-event wait lines;
  later final-config runs have only the ADPF warning.

See [`COMMUNITY_POST.md`](https://github.com/Nackquack/asterwake/blob/y700-requiem/COMMUNITY_POST.md)
for a ready-to-post summary.

## 2026-12-24 update

New material covers the New Game initial-video crash investigation and the anchored
Wrenwood ablations:

- **New Game hang:** `logs/crash_20261224-090919.log.gz`,
  `logs/crash_20261224-091547-newgame.log.gz`, `logs/newgame_cap4_hang_095843.log.gz`,
  `logs/newgame_cap1_hang_100129.log.gz`; fix is `DM_VK_CS_CAP_KEY=6e9beab8951c1c7f:1`
  (per-key compute cap), other shaders stay at cap 8.
- **Benchmarks:** `logs/W0.log.gz` / `W0b.log.gz` (baseline, two runs),
  `S2.log.gz` / `S2b.log.gz` (`DM_GRAPHICS_SCALE=2`), `MEM.log.gz` / `MEM2.log.gz`
  (`RAM_BUDGET_MB=6000, KEEP_FRAMES=600`), `SKIPACEE.log.gz` (skip the 121 `acee…`
  draws), `CONSTACEE2.log.gz` (`acee` replaced by constant-colour SPIR-V via
  `DM_VK_SPV_OVERRIDE`). Screenshots: `W0.webp`, `S2.webp`, `MEM.webp`, `SKIPACEE.webp`,
  `CONSTACEE2.webp`, `crash-dialog-20261224.webp`.
- Full details: `session-notes/SESSION_NOTES_20261224.md`.

### Follow-up stability note (2026-12-24)

`newgame_autoplay_success_20261224.log.gz` shows the one successful New Game auto-play to
controllable Wrenwood with `6e9beab8951c1c7f:1`. Two later runs with the same cap hung earlier
(`newgame_crash_trace_113221.log.gz`, `newgame_pso_async0_113602.log.gz`); crash tracing was
inconclusive and `PSO_ASYNC=0` did not help. `newgame_autoplay_gameplay_20261224.webp` is the
gameplay screenshot; details in `session-notes/SESSION_NOTES_20261224.md`.

### 2026-12-24 selective acee ablations

Logs `W2.log.gz` (baseline repeat), `TEX.log.gz`, `SHFL.log.gz`, `RAW.log.gz`/`RAW2.log.gz`
(raw-load helper neutralization, two runs), with patched SPIR-V built from the library's
`acee113d1dc7611a` variants; screenshots `W2.webp`, `TEX.webp`, `RAW.webp`, `RAW2.webp`,
`SHFL.webp`. Raw loads dominate (~13 ms mean recovered vs same-window baseline); TEX and
SHFL are small/noisy. `newgame_crumbs_xskip_success_20261224.log.gz` shows a `DM_VK_CRUMBS=2`
New Game run surviving `X~4`, supporting that the earlier X-skip hang was the intermittent
loading hang. Details in `session-notes/SESSION_NOTES_20261224.md`.

### 2026-12-24 late update: sustained run, RAW split, `RAWOFF_FLAT` proof, clean New Game

- **21-minute sustained run:** `logs/sustained.log.gz` (3.5 MB uncompressed, 119 stats lines,
  frames 4672–16747), `analysis/sustained-samples_20261224.tsv` (118 samples, 10 s spacing),
  `analysis/sustained-zones_20261224.txt`. Battery 26.9→31.3 °C, GPU zones 50–59 °C, fps
  10.65→9.66, frame p50 95.6→101.2 ms, GPU p50 90.3→97.6 ms (~9–11% drift), no fence timeout
  or OOM, 1 ADPF + 105 GPU-wait-for-CPU `[RED]` lines; RAM evicted 4321 / remade 955 images
  cumulatively with working set 1067–1225 MiB.
- **Raw lookup vs load split:** `logs/HINTONLY.log.gz` + `screenshots/HINTONLY.webp` — safe
  hint fast path (search removed, physical loads kept) measured GPU 99.7/88.9/134.1 ms vs
  `W2` 95.5/90.5/113.4, while `RAW`/`RAW2` remained 85.5/82.5 mean → physical raw loads
  dominate, not lookup/search.
- **`DM_VK_RAWOFF_FLAT` proof and device check:** `analysis/rawoff_flat_golden_20261224.txt`
  records the interpreter golden comparison (380/380 cases for all 10 matched modules, mode 1
  exact, `spirv-val` clean, branchless single block reading gmem entry-0 words 6/7; mode 2
  h0-only oracle spot-check). `logs/RAWOFF1.log.gz` + `screenshots/RAWOFF1.webp` is the one
  device run: flattened 7+ shaders with zero failures and a clean image, but GPU
  102.2/88.7/136.6 vs `W2` 95.5/90.5/113.4 with 12 GPU-wait `[RED]` → kept off. Permanent
  regression test lives in `y700-requiem` (`dm/tools/tests/test_vka_rawoff_flat.py`).
- **Clean New Game attempts (no CRUMBS, `6e9beab8951c1c7f:1`):**
  `logs/newgame_clean_ng1.log.gz` (auto-play survived to frame 9121, screenshot
  `screenshots/newgame_clean_ng1.webp`), `logs/newgame_clean_ng2.log.gz` (GPU hang during
  loading, frame 3012, 77 draws/13 clears), `logs/newgame_clean_ng3.log.gz` (`X~4` at frame
  5401, survived past the earlier frame-5551 hang point to 8461, no hang marker).
  `analysis/newgame_clean_results_20261224.txt` summarizes; `scripts/newgame_clean.sh` is the
  sanitized attempt script.
- **Blocked after reboot:** the server rebooted during ng4; the Y700 disappeared from USB
  ADB and wireless ADB refused, so ng4/ng5 and fresh W0/W0b baseline are not in this archive
  yet. Details in `session-notes/SESSION_NOTES_20261224.md` section 10.

