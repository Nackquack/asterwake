# Shaders named by the GPU-hang crash trace

From the v1.3.3 hybrid run log (`logs/v133-hybrid-progress.log`, the hang at frame ~9659):

- last GPU-confirmed marker: compute shader `dde19e65deacdfd8`
- first unobserved marker: compute shader `ab899571eb95d3cc`
- last unobserved marker: compute shader `3e6344b81d6ff507`
- the host warns that sampling may lag and that unconfirmed work does not identify a faulting command.

Their metadata in the v1.3.4 library (`v-61b6cce413bc/index.json`):

| key | stage | source | workgroup | shared | push-constant reads | notable caps |
|---|---|---|---|---|---|---|
| `dde19e65deacdfd8` | compute | `cs_sdf.bin#4044` | 8x8x8 | 864 B | block 24 at offsets [0, 256] | ImageBuffer, ImageGatherExtended, ImageQuery, SampledBuffer, StorageImageRead/WriteWithoutFormat |
| `ab899571eb95d3cc` | compute | `cs_sdf.bin#8621` | 256x1x1 | 0 | block 24 at offsets [0, 256, 272] | ImageBuffer, ImageGatherExtended, ImageQuery, SampledBuffer |
| `3e6344b81d6ff507` | compute | `cs_sdf.bin#7582` | 1024x1x1 | 8,240 B | block 24 at offsets [256, 272] | ImageBuffer, ImageGatherExtended, ImageQuery, SampledBuffer |

Notes:

- All three are RE Engine SDF compute kernels, and all three read image handles out of push-constant block 24 (`cp_i_cb24_*` in the translator's naming).
- The observed hang fault addresses are `0x3c0` and `0x100` (reads of null-ish addresses), repeated several times, with no vendor fault codes.
- Upstream nxnative commit `d71790fa` (2026-12-18) is titled "decode NVN2 push-constant image handles (img_push / NVN_RB_IMGQ)" - the same mechanism.
- Earlier in this project, skipping four other SDF compute keys avoided these hangs but produced a black environment, so skipping is not a fix.

## Cross-check in the old library (2026-12-19, done offline)

The three entries were read from the old `v-c90a19bdcec7` library with `vk_android_delta.Library` and compared with the new `v-61b6cce413bc` one. They are identical in both (stage compute, flags 0, one module, same workgroup and shared memory, same binding records):

| key | local | shared | binding kinds (count) |
|---|---|---|---|
| `dde19e65deacdfd8` | 8x8x8 | 864 | SUPPORT, DRVCB, CBUF, SBUF_UBO x1, IMG (desc 3) |
| `ab899571eb95d3cc` | 256x1x1 | 0 | SUPPORT, DRVCB, CBUF, SBUF_UBO x2 |
| `3e6344b81d6ff507` | 1024x1x1 | 8,240 | SUPPORT, DRVCB, CBUF, SBUF_UBO x2 |

So the table above applies to the library that was loaded when the hang happened, not only to the new one. `SBUF_UBO` is the storage buffer whose address comes from a uniform slot - the push-constant block `c[24]` the metadata names.
