# Games wall preview memory on 64 MiB xemu

The matched runs used release-optimized XODK v0.1.11 with SD Estuary menus, 981 fixture installation records and 966 Games wall entries. Both disks came from the same snapshot. The cover-only disk had no matching movie for either selected game. The preview disk had two distinct 256 × 192 MPEG-4 Part 2 motion patterns. Both ran the same instrumented development XBE, SHA-256 `a7fd959cd8d3909ccf845859b91730b453d7e968ea4d57abd617cc8626d345c5`. The staged development build includes the gameplay browser. This test exercised ordinary delayed tile focus.

| Warm measurement | Covers | With previews |
|---|---:|---:|
| Median free RAM on either selected tile | 8,452 KiB | 7,168 KiB |
| Lowest sampled free RAM on either selected tile | 8,452 KiB | 6,144 KiB |
| Resident texture storage on either selected tile | 9,150,976 B | 9,413,120 B |
| Resident texture storage at Home | 8,249,856 B | 8,249,856 B |
| Median free RAM at Home, cycles 6–10 | 9,476 KiB | 8,832 KiB |
| Median free RAM at Home, cycles 26–30 | 9,476 KiB | 8,704 KiB |

The extra 256 KiB of texture storage disappeared on every return Home. The typical preview-run Home reading fell 128 KiB at cycle 14, then held at 8,704 KiB through cycle 30 except for a transient cycle-23 dip to 7,680 KiB. Free RAM includes the entire guest. The measurements do not identify an owner for the difference. No sustained cycle-by-cycle decline was demonstrated.

Both runs completed all 30 cycles and all 60 Home captures matched the inspected Estuary navigation panel. The cover-only run produced 60/60 static tile pairs. All 60 preview selections displayed the correct clip color. Motion was visible in 59/60 pairs. The two cycle-eight A images were identical, including the full screen; the log confirms the correct decoder and first draw. Two samples cannot distinguish a brief playback stall from the sampling of two identical displayed images. The other game in the same cycle moved normally.

The reusable audit returns status 1 for the original run so the motion exception remains visible. The [checkpoint CSV](checkpoints.csv) includes both tile checks and every Home reading. The [screen samples](comparison.png) show the first and last cycle in each arm. Timing and memory on physical hardware are unverified.

Fresh-boot eight-cycle retest: 16/16 moving previews and 8/8 matching Estuary Home captures. Tile-pair exceptions: none.
