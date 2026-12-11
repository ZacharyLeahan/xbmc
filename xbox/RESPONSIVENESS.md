# Games responsiveness benchmarks

On a physical 128 MiB original Xbox at 720p, the first All games wall after launching Kodi took **1,014 ms**. Returning to the platform chooser and opening the wall again took **370 ms** at the median. The test used the XODK build from the [movie artwork change](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/44), Estuary’s five-column wall and an existing mixed-platform library with local artwork.

| Action and visible endpoint | Median (ms) | Individual runs (ms) |
| --- | ---: | --- |
| Select All games after launching Kodi → wall covers | 1,014¹ | 1,014 |
| Reopen All games from the platform chooser → wall covers | 370 | 373, 363, 356, 370, 370 |
| D-pad right → adjacent tile highlighted | 138 | 210, 138, 110, 110, 189 |
| D-pad down at the bottom of the wall → next row scrolled into place with covers | 256 | 256, 228, 280, 231, 306 |
| Show Xbox games from the mixed wall → filtered covers | 855 | 907, 850, 856, 855, 816 |
| Add publisher (Activision) to the Xbox filter → filtered covers | 704 | 729, 712, 693, 704, 615 |
| Confirm **Show games** with Xbox and Action selected in the picker → filtered covers | 816¹ | 816 |

¹ Single observation. The first-open test includes artwork already cached on disk. The two-field publisher query produced a smaller result set than the platform query. The picker timing starts at the final confirmation and excludes the time spent choosing criteria.

## How to repeat it

Launch Kodi, select **Play**, then time **All games** from the platform chooser. Back out one level and repeat five times. On the wall, move right one tile. For scrolling, move down from the bottom visible row so a new row enters the screen. For the platform and publisher trials, issue `Xbox.Games` with `action=show_results` and `limit=1`, first with the Xbox platform, then with Xbox and Activision. Clear both filters before the next pair. For the picker trial, start on the Xbox wall, choose **Options → Filter → Genre → Action**, accept the genre and confirm **Show games**.

All intervals start when the host sends a LAN command and end at the first matching HDMI sample received through Cam Link. Navigation and picker confirmation used Kodi’s JSON-RPC directional and Select actions. The timings include network and capture delay. The capture ran at 30 fps (about 33 ms per frame), so differences of a few milliseconds are below its resolution.

For wall results, compare a 24 × 12 center patch on each of the 14 surrounding tiles in a 320 × 180 grayscale capture with the settled frame. The focused tile can play a preview. Each patch must have a mean absolute difference below 4 on a 0–255 scale for three consecutive frames. For a right press, compare the old and new highlight strips instead. Use the timestamp of the first of the three frames. One interrupted two-field capture was repeated.

## Analog scrolling and stock memory

A separate physical test at SD resolution measured two stages after releasing the right trigger. Across 14 holds the item counter settled in **120 ms** at the median, and the surrounding covers settled in **732 ms** (474–1,257 ms). The 720p benchmark suite remains open on stock 64 MiB hardware. [Trigger measurements and individual runs](tools/games-wall-timing/RESULTS.md) · [64 MiB emulator measurements](tools/gui-parity/RESULTS.md)
