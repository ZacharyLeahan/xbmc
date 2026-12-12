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

The reusable audit returns status 1 for the original run so the motion exception remains visible. The [checkpoint CSV](checkpoints.csv) includes both tile checks and every Home reading. The [screen samples](comparison.png) show the first and last cycle in each arm. This matched 30-cycle comparison used xemu. The December 12 section below covers rapid scrolling on a 128 MiB physical Xbox.

Fresh-boot eight-cycle retest: 16/16 moving previews and 8/8 matching Estuary Home captures. Tile-pair exceptions: none.

## December 12 preview teardown and rapid scrolling

Two fresh 64 MiB xemu guests ran the same XODK application, 966-entry library, six-second red and blue clips and SD menu. The two diagnostic builds differed in preview teardown and decode probing. In each of ten cycles, the test sampled the first tile during playback, stayed on that tile until the clip ended, selected the other tile and returned Home. Texture bytes come from the graphics allocator. Available RAM covers the whole guest. [Paired checkpoint data](after-preview.csv)

| Warm checkpoint, cycles 6–10 | Previous texture storage | Revised texture storage |
| --- | ---: | ---: |
| First clip playing | 9,413,120 B | 9,413,120 B |
| Same tile after the clip ended | 9,413,120 B | 9,150,976 B |
| Back at Home | 8,249,856 B | 8,249,856 B |

The revised player released 256 KiB of texture storage after EOF in every cycle. It also relinquishes its 256 × 192 × 4-byte CPU frame on worker exit and skips allocating a conversion buffer when probing a file. The two savings use different allocators. The corrected build showed the expected colour and motion for 20/20 selections. The previous build passed 19/20; its first sample of the second tile still showed cover art. Both builds returned to cover art after EOF and displayed the Home navigation panel ten times.

On the 128 MiB physical Xbox, each of 16 cycles opened the 6,780-entry All games wall, alternated six half-second trigger holds and returned Home. All 96 holds and 16 returns completed. Post-scroll wall samples ranged from 28,664 to 35,664 KiB free. Median Home RAM was 36,242 KiB in the first four cycles and 35,760 KiB in the last four. The two-second Home samples varied with artwork and background activity. These retail readings do not isolate an allocation owner. Physical 64 MiB behaviour still needs a stock console.
