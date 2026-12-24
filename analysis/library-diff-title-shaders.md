# Library diff for the shaders used at the black v1.3.4 title screen

Old library `v-c90a19bdcec7` vs new `v-61b6cce413bc`. Each module variant compared by its stored bytes (codec, size and content).

Identical: **97** of 118; different: **21**

| shader key | old variants (size) | new variants (size) |
|---|---|---|
| `0fbbe8162e98d9c6` | [(0, 74056)] | [(0, 55680)] |
| `1dce12127022c66a` | [(0, 24016)] | [(0, 24016)] |
| `1f04c3015cadf50e` | [(0, 85756), (4, 96960)] | [(0, 93832), (4, 105036)] |
| `214b4079422772c2` | [(0, 58228), (4, 58860)] | [(0, 68436), (4, 69068)] |
| `27ecfdba52cd8f81` | [(0, 23256)] | [(0, 23256)] |
| `2da17d47436fbe3a` | [(0, 249760), (1, 250064), (2, 250000)] | [(0, 236672), (1, 236976), (2, 236912)] |
| `4855dcc36ca4c923` | [(0, 725716)] | [(0, 729052)] |
| `4ae1daffda3a97e8` | [(0, 203532), (1, 203836), (2, 203772)] | [(0, 206168), (1, 206472), (2, 206408)] |
| `7655417b32e95a1c` | [(0, 31756), (1, 31884)] | [(0, 40792), (1, 40920)] |
| `80d9e67517c9dc1f` | [(0, 110692), (4, 121896)] | [(0, 118800), (4, 130004)] |
| `811219d16f761591` | [(0, 253004), (1, 253308), (2, 253244)] | [(0, 242148), (1, 242452), (2, 242388)] |
| `8d6c036d0e2555c5` | [(0, 69408)] | [(0, 60036)] |
| `92bc13aac9c762f9` | [(0, 31756), (1, 31884)] | [(0, 40792), (1, 40920)] |
| `9d5de89b049f5915` | [(0, 28448)] | [(0, 33620)] |
| `a342b33d79e399d3` | [(0, 16612)] | [(0, 22216)] |
| `aa3ddee290a86a54` | [(0, 235980), (1, 236284), (2, 236220)] | [(0, 227412), (1, 227716), (2, 227652)] |
| `bea118b662592711` | [(0, 42140)] | [(0, 50628)] |
| `c7c7fed26befc766` | [(0, 50276), (4, 50908)] | [(0, 60348), (4, 60980)] |
| `cc1baed32a8ed2e1` | [(0, 171752), (4, 172384)] | [(0, 181536), (4, 182168)] |
| `e04819c02d6d97c6` | [(0, 35228)] | [(0, 40880)] |
| `f0fccfe78c982eda` | [(0, 220008), (4, 220640)] | [(0, 229088), (4, 229720)] |

`80d9e67517c9dc1f` is one of the four SDF compute shaders that had to be skipped in earlier builds to avoid GPU hangs. Its disassembly differs in about 13,000 lines (more OpBitcast, OpVariable and OpLoad), while its subgroup shuffle/ballot counts are unchanged (98 shuffles, 30 ballots). Full disassembly of variant 0: `old-0.spvasm` / `new-0.spvasm`.
