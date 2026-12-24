# Community post — Resident Evil Requiem on Android / Turnip (ready to paste)

Suggested target: upstream `Link-248/asterwake` issue (Question / development topic template)
or a Discussion. Title idea:

**Resident Evil Requiem (0400A58024718000) on Adreno 830 / Turnip: Y700 bring-up (Wrenwood Street + first cutscenes working) — branch, evidence and open work handed over**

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
agents guided by testing on my own phone and dump — and I have taken it as far as I can on my
own. I am handing the work over: the branch, handoff, evidence and scripts are yours to use,
split, rewrite or adopt however is useful. I can answer questions about what was tested and
how, re-run experiments on the Y700, and open smaller source-only PRs for whichever parts a
maintainer wants to take. I am not expecting anyone to review this whole branch at once; I
mostly need someone more skilled to take it from "runs through the first area on Turnip" to
something maintainable and fast.

### Where it is now

- **Rendering:** title, Wrenwood Street (wet asphalt, storefronts, neon signs, pedestrians,
  parked cars, reflections; no black silhouettes or missing geometry), the police-line story
  cutscene, the forklift-alley cutscene, and the controllable forklift crime-scene area with
  HUD and inventory all render correctly.
- **Reliability:** 5/5 clean cold boots on the final configuration; no device-lost, GPU hang,
  SIGSEGV/SIGABRT, OOM, mesh-arena overflow or shader skip in the validated runs. Only the
  known non-fatal `ADPF graphics pipeline session … not made (16)` `[RED]` line appears.
- **Long sessions:** a 16-round walking session reached guest frame 13,381; another session
  passed the cutscene into the next area. Both stayed up.
- **Performance:** Wrenwood Street is ~**10–13 fps native** (GPU ~80–95 ms at
  `512×288 → 1024×576`). The lighter next area holds the 30 fps cap at ~29 ms GPU. LSFG 2×
  (`DM_LSFG=1`) gives 13.1 game / 17.8 presented fps on the street anchor (present latency
  p50/p90 101.5/123.2 ms, vs 11.5 fps / 85.5/129.1 ms without).
- **Drivers tried:** V41 is the reliable one; Banners A8xx r4 renders correctly at the same
  speed but hung 2/5 cold boots; ARMSX2 axfl3-012 is faster (~19–23 fps) but skips native mesh
  draws, and its mesh-emulation path skips 16 shaders on `output built-in 7` (PrimitiveId).

### What the branch fixes

`gmem_map` host/library ABI mismatch (the original black title); `GlobalToStorage` `c[24]`
SSBO promotion (with raw-load coalescing kept); Android sparse virtual-pool placement plus
hardware sparse-residency alias buffers (`DM_VK_SPARSE_BUF=1`); persistent-thread compute
deadlock detection + coherent SSBOs + `DM_VK_CS_CAP_GROUPS=8`; three Ryujinx Ampere mesh-shader
translator bugs (vertex-plane stores, `mesh_plane_load` readback, `PerPrimitiveEXT PrimitiveId`);
the AB-BA lock inversion in `vka_mem.c` that deadlocked loading; Android H.264 parameter-set
handling; plus the `DM_VK_QUAD_BFLY` rewrite instrumentation. Details and file map are in
`COMMUNITY_HANDOFF.md`.

The final tested configuration uses `DM_VK_QUAD_BFLY=0`: with the QuadSwap rewrite on, the
first story cutscene **hangs the GPU** (4/4 sessions on, 0 with it off).

### Help wanted (ranked)

1. **The `acee113d1dc7611a` G-buffer material pass on Turnip** is the whole gap between
   Wrenwood's ~10 fps and the next area's 30 fps. It has ~1,000 draws and costs 50–95 ms per
   frame (0.05–0.11 ms/draw, with large thermal/clock drift). A controlled ablation (same
   draws/passes/state with a constant-colour pixel shader, then bindless texture vs raw-load
   variants) would show whether this is Turnip shader codegen or draw/state/bandwidth cost.
   The benchmark protocol (fixed backup restore, 18-draw G-buffer pass anchor + 900 guest
   frames, ≥3 matched pairs) is in the handoff. The Mac runs the same scene at 50–60 fps.
2. **Name/fix the cutscene shader that breaks with `DM_VK_QUAD_BFLY=1`.** `DM_VK_QUAD_LOG=1`
   prints every rewritten key, site count and patched module hash; the hang is a device-lost
   after the parked-queue safety valve releases repeated waits. Finding the shader would let
   the Quad rewrite be narrowed or fixed.
3. **Validate beyond the forklift crime scene** (later areas/cutscenes) and test system
   Qualcomm separately (currently unusable geometry in earlier tests).
4. **Upstream Turnip/Mesa:** if the `acee` cost is ir3 codegen (spills/lowering), an upstream
   report with the SPIR-V module and driver version would help.

### Notes

- The branch is source-only per the repo's contribution rules: no `dmsh_xlate_bin` binaries,
  no shader library, no `dmsh_chain.lock` or generated chain headers. Rebuild/regenerate
  steps are in the handoff; the vendored `dm/third_party/ryujinx` mesh fixes are included
  (upstream vendor bump still to do).
- The evidence branch has sanitized session notes, all `env` files, gzipped full logs, WebP
  screenshots, benchmark scripts and analysis notes. No game files, keys or dump links are
  included.
- If this belongs in smaller pieces: the translator fixes, the Android replay fixes, the host
  platform fixes and the Requiem profile/docs can be split; the vendored `dm/third_party/ryujinx`
  changes need the project's normal vendor-bump route rather than a direct PR.
