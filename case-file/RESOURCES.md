# GitHub / community resources for this case

All checked 2026-12-19. "Relevant" means it could change what we do for Requiem on the Y700.

## Upstream engine (shaders, NVN2 HLE, profiles)

- **seedds/nxnative** - https://github.com/seedds/nxnative - the Switch 2 emulator that Asterwake forks.
  - Requiem profile and notes: `dm/games/0400A58024718000/README.md` (Mac-validated: title, cutscenes, Wrenwood gameplay). Relevant: it proves the game runs on the shared engine and documents its quirks (SDF shaders, KPKA hash table, sparse pools, alias layout).
  - Commit `d71790fa` (2026-12-18): "gfx/nvn: decode NVN2 push-constant image handles (img_push / NVN_RB_IMGQ)". **Most relevant**: our GPU-hang crash trace names `cs_sdf` compute shaders that read image handles from push-constant block c[24].
  - Commit `c73c63ee` (2026-12-18): "rewriter/engine: cap RE Engine startup GPU budget and switch Requiem and PRAGMATA to 4.375 GiB alias". Relevant to memory pressure on a 12 GB device.
  - Issues:
    - #4212 - Requiem aborts during the FBI office cutscene (`nn::diag abort`, `main+0x8f37104`) - open. The same abort call site appeared in our earlier runs.
    - #4213 - Requiem "~330 ms GPU frames from title screen on; [RED] loop cap hit on compute kernels" - closed. Same family as our 95-145 ms GPU frames.
    - #4099 - Requiem visual artifacts and 50 ms blackouts when moving fast as Leon - open (Mac).
    - #4063, #4062, #3940 - Requiem memory-pressure crashes, uneven pacing, steady memory growth on 16 GB Macs - closed. Relevant to the 12 GB Android memory wall.
- **Link-248/asterwake** - https://github.com/Link-248/asterwake - our base.
  - Release v1.3.4 (2026-12-16) - https://github.com/Link-248/asterwake/releases/tag/v1.3.4 - RAM Saver Strong temporary storage (experimental), GPU diagnostics switch, shader translation fixes, Adreno 830/831 Universal v3 driver (includes Mesa's hang workaround).
  - Issue #63 - "Rescanning and remaking shaders each install" - explains that shader re-preparation after updates is expected.
- **Mesa MR 47305** - the Adreno 830/831 GPU-hang workaround that Asterwake's Universal v3 driver includes (referenced in Asterwake v1.3.2 release notes). Relevant if we test the bundled driver.

## Sibling / other projects checked

- **Banana Native r0.4.0-preview** - https://git.eden-emu.dev/Wick3dPhant0m/BananaNative/releases/tag/r0.4.0-preview - a sibling fork. No Requiem mention; generally relevant items: a Qualcomm crash fix when the Vulkan driver runs out of memory mappings, and phone notes that on-demand shader compilation can keep the screen black for 5+ minutes and that 720p + Turnip + Strong RAM saver was what reached gameplay for a similar game.
- **Machlator** - https://github.com/K1rAQu/Machlator - runs macOS games on Android. **Not applicable** to a Switch 2 title.
- **Cherry Native** - https://github.com/emucore-works/cores - a Switch core plugin for another frontend. No integration path with Asterwake; watch only.

## Community issue search terms that yielded nothing

No Android-specific Requiem black-menu reports were found in nxnative or Asterwake trackers; our black-menu case appears to be local to this device/driver/library combination.
