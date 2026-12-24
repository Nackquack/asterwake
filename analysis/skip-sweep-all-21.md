# Single-shader skip sweep (all 21 shaders whose translation differs)

Configuration: `env-bisect1` (RAM saver On, mesh emulation, no fileback/alias/rsslog) + `DM_MOVIE_SKIP=all` + one skip switch per run:
`DM_VK_DISPATCH_SKIP_KEY` for compute shaders, `DM_VK_DRAW_SKIP_KEY` for graphics, `DM_VK_MESH_SKIP` for mesh.
Each run: launch, wait 80 s, `DM_CTL shot`, mean brightness of the captured frame, stop the game.

Result: **all 21 runs captured a black frame (mean 0.00).**

| key | stage | switch | mean |
|---|---|---|---|
| 0fbbe8162e98d9c6 | mesh | MESH_SKIP | 0.00 |
| 1dce12127022c66a | cs | DISPATCH_SKIP_KEY | 0.00 |
| 1f04c3015cadf50e | cs | DISPATCH_SKIP_KEY | 0.00 |
| 214b4079422772c2 | cs | DISPATCH_SKIP_KEY | 0.00 |
| 27ecfdba52cd8f81 | cs | DISPATCH_SKIP_KEY | 0.00 |
| 2da17d47436fbe3a | gfx | DRAW_SKIP_KEY | 0.00 |
| 4855dcc36ca4c923 | mesh | MESH_SKIP | 0.00 |
| 4ae1daffda3a97e8 | gfx | DRAW_SKIP_KEY | 0.00 |
| 7655417b32e95a1c | mesh | MESH_SKIP | 0.00 |
| 80d9e67517c9dc1f | cs | DISPATCH_SKIP_KEY | 0.00 |
| 811219d16f761591 | gfx | DRAW_SKIP_KEY | 0.00 |
| 8d6c036d0e2555c5 | mesh | MESH_SKIP | 0.00 |
| 92bc13aac9c762f9 | mesh | MESH_SKIP | 0.00 |
| 9d5de89b049f5915 | cs | DISPATCH_SKIP_KEY | 0.00 |
| a342b33d79e399d3 | gfx | DRAW_SKIP_KEY | 0.00 |
| aa3ddee290a86a54 | gfx | DRAW_SKIP_KEY | 0.00 |
| bea118b662592711 | cs | DISPATCH_SKIP_KEY | 0.00 |
| c7c7fed26befc766 | cs | DISPATCH_SKIP_KEY | 0.00 |
| cc1baed32a8ed2e1 | cs | DISPATCH_SKIP_KEY | 0.00 |
| e04819c02d6d97c6 | gfx | DRAW_SKIP_KEY | 0.00 |
| f0fccfe78c982eda | cs | DISPATCH_SKIP_KEY | 0.00 |

Interpretation: no single differing shader is a black overlay over a correct image. The black frame survives removing any one of them, so the difference is either spread over several shaders, or not in shader code at all (resource contents, pass setup, or a shared descriptor path).
