# Original Xbox parity measurements

The [roadmap comparison](../../KODI4XBOX-PARITY.md) summarizes coverage and open work. These runs identify the SDK, hardware or guest, and measurement method for each result.

### Remote browser control

Cellular Safari rendered Chorus2 from the 128 MiB Xbox. A separate tailnet client verified movie playback, pause and resume. The existing GUI timings below measure local rendering. [Test conditions and open checks](../../OMEGA-PARITY.md#chorus2-over-tailscale)

### Physical idle refresh and NXDK memory

On a 128 MiB original Xbox, patched NXDK and XODK each launched SD Estuary with the same isolated video source and playlist. With the controller idle, Cam Link showed kernel version 5838.1, three category tiles, one media source and one playlist on each build. The times below are single observations from job completion to the GUI reading the result. HDMI confirmed the visible outcome independently.

| GUI result | Patched NXDK | XODK |
| --- | ---: | ---: |
| OS label | 21 ms | 88 ms |
| Categories | 2 ms | 145 ms |
| Media sources | 78 ms | 169 ms |
| Playlists | 6 ms | 302 ms |

For issue #34, the patched NXDK build completed 50 File Manager → Add source → Cancel cycles and 50 Settings → Home cycles in each environment. All ten final returns on each route reported the same available memory. Figures are medians of the first and last ten returns, in KiB.

| Return screen | 64 MiB xemu, first → last | 128 MiB Xbox, first → last |
| --- | ---: | ---: |
| File Manager | 21,916 → 22,172 | 84,228 → 84,420 |
| Home after Settings | 18,908 → 18,908 | 81,012 → 81,012 |

Each CSV includes the active window, modal dialog and free memory at all three checkpoints. The results apply to the port’s patched NXDK build on these routes. Attribution to an individual patch requires a controlled comparison. [xemu samples](xemu.csv) · [Physical Xbox samples](retail.csv)

### Repeated window transitions

The XODK test sampled available physical memory after each action on the same screen. The guest ran at 720×480 with four games. The retail Xbox ran at 1280×720 with a mixed-platform library. Each Games cycle opened the wall from Home, moved down and returned Home. The Games readings below were taken on the wall after the move.

| Route | 64 MiB xemu, final ten cycles | 128 MiB Xbox, final ten cycles |
| --- | ---: | ---: |
| Cancel Add source and settle on File manager | 12,072 KiB | 52,748 KiB |
| Return from Settings and settle on Home | 10,020 KiB | 49,672–49,676 KiB |
| Open Games and move down | 7,268 KiB | 37,052–41,160 KiB |

The original retail Games run ended at 25,836 KiB free. With the bounded collection cache, cycle 50 ended at 39,100 KiB. The median internal list update after the first open fell from 2,385 to 316 ms. On expanded-memory consoles, Omega can reuse one collection across Home while more than 24 MiB is available. The two-minute age limit and source checks still apply. The 64 MiB console path releases the collection on leaving Games. Available memory still varied on the retail wall. A longer run is needed to establish its steady-state range. [Games wall presentation timings](../../OMEGA-PARITY.md#games-and-estuary)

### Artwork across two passes

The XODK Games wall visited eight fixed positions, paused for four seconds at each, returned Home and repeated the route. The physical Xbox browsed the mixed library at 720p. The 64 MiB guest used the shipping Games skin at 720×480 and indexed 966 titles from a fixture with distinct covers. Values below are available physical memory in KiB, sampled on the same screens.

| Target | Last wall stop, pass 1 → pass 2 | Home, pass 1 → pass 2 | Lowest sampled on wall |
| --- | ---: | ---: | ---: |
| 128 MiB Xbox, mixed-platform library | 36,844 → 39,740 | 41,796 → 43,324 | 33,824 |
| 64 MiB xemu, 966 titles | 5,832 → 6,204 | 8,392 → 9,272 | 3,792 |

Both completed the second pass. Three early retail stops had less free memory on the repeat. The last stop and Home recovered on both systems. This bounds the observation to two passes. An earlier guest run paired the binary with an older movie-style wall skin and returned to the dashboard before the third sampled wall position. An experimental early cleanup of unused textures also failed with that skin. The successful run used the shipping skin and the existing production memory policy.

### Ten-pass artwork and Home control

Two stock 64 MiB xemu guests used copies of the same disk and the same 480-line diagnostic build. The browsing guest visited eight wall positions in the 966-title library and returned Home ten times. The control stayed Home for the same 90 sampling intervals. The diagnostic summed backed texture storage from the current XODK OpenGL context.

| Screen | Samples | Lowest available RAM | Peak resident GL texture bytes |
| --- | ---: | ---: | ---: |
| Games wall | 80 | 3,576 KiB | 9,806,336 |
| Home after browsing | 10 | 9,080 KiB | 8,249,856 |
| Home idle throughout | 90 | 13,572 KiB | 6,119,680 |

All ten returns Home had the same resident texture size. At each of the two lowest wall samples, texture storage reached its measured peak. The Games wall now skips offscreen cover preloading on 64 MiB machines. The 128 MiB build keeps the skin setting. At eight fixed stops over ten passes, peak resident texture storage fell from 9,806,336 to 9,150,976 bytes. In a separate trigger run, the lowest available RAM rose from 2,444 to 4,112 KiB. Across the 30 of 70 release pairs with the same final cover count (16 or 20), median time until the visible cover set settled fell from 855 to 541 ms. Trigger travel and the final page varied on the other pairs. At the same settled position in the 966-entry fixture, the two 720×480 framebuffer captures matched pixel for pixel across the covers and labels. The 447 differing pixels were confined to the top three scanlines. These are 480-line xemu measurements. [Container policy](../../port/xbmc/guilib/GUIBaseContainer.cpp)

An earlier stock-memory run measured 268 KiB less available RAM between the first and tenth returns Home. The C heap grew by 256 KiB, including 221 KiB free inside the allocator. GPU usage stayed constant at the Home checkpoints. The idle control had the same available RAM at both endpoints. [Heap and GPU counters](games-memory-attribution.csv) · [Earlier ten-pass route samples](games-memory-xemu-64m.csv)

### Movie transitions and LAN playback

The controller-equivalent Stop action returned to Estuary between two distinct local AVI extracts. Ten A → B → A cycles completed in each menu mode. Fullscreen framebuffer samples matched the corresponding source pictures in SD (59 samples) and 720p (60 samples). An additional stock 64 MiB guest completed the SD sequence. These runs exercise emulator teardown and startup. Physical back-to-back playback passed in SD. On a 128 MiB Xbox at 720p, one A → B → A cycle entered fullscreen video three times and returned to Estuary Home after each Stop. MCP returned a 1280 × 720 image during each playback and over authenticated ngrok on the Games wall. The ten-cycle 720p result above is from xemu.

Repeated Stop exposed an XODK runtime issue. The heap can combine adjacent mappings and later release a range crossing several kernel reservations. The affected runtime reported success after releasing only the first. In paired 30-stop diagnostic runs, free RAM went from 77,776 to 62,672 KiB with the original release behavior and from 77,968 to 79,536 KiB when the full range was released. Omega applies its workaround only to the matching XODK runtime source. The file in v0.1.13 matches v0.1.11. The emulator tests used v0.1.11. A standalone check also reproduced the failure on the unmodified SDK and passed with the workaround. Build it with `make -f xbox/xodk/Makefile CHECK=memory`, then repeat with `USE_PORT_FIX=yes`. Both use the matching `XODK_SOURCE` tree. [Regression check](../../xodk/check-memory-mapping.cpp). [Port workaround](../../port/xbmc/platform/xbox/XodkMemoryMapping.cpp) · [Koos and XODK contributors’ runtime source](https://github.com/kooscode/xodk/blob/v0.1.13/src/runtime/c/memory_mapping.cpp)

The HTTP test used a PC-hosted, 1,087,476,578-byte AVI on a 64 MiB guest. Forward seek requested 734.658 s and drew 734.692 s. Backward seek requested 428.551 s and drew 428.553 s. Stop saved 498.976 s in the video database and Resume drew 498.999 s. A separate 35-second HTTP file reached natural EOF and returned to Home. The port uses a seekable VFS reader with a known content length and HTTP byte ranges. [Player entry point](../../port/xbmc/cores/NXDKPlayer.cpp)

On December 11 a physical 128 MiB Xbox streamed a generated seven-minute MPEG-4 Part 2/MP3 AVI over HTTP byte ranges. A timecode burned into the source distinguished actual displayed frames from the seek bar. The HDMI recording showed 0:04.667 before seeking, 4:39.625 after seeking forward and 3:03.958 after seeking back. Stop returned to Estuary. The test profile retained a 202.866 s bookmark through an application restart. Resume drew the 202.875 s frame. A subsequent boot opened Watch, selected the same stream from the movie wall and offered **Resume from 00:03:36**. The capture showed 3:38.833 during playback. The wall entry was seeded in an isolated test library. The HDMI audio contained the fixture’s 330 Hz tone during playback.

During a separate hardware run, the source closed the connection during the synthetic movie and returned HTTP 503 for 22 seconds. The decoder logged an I/O error, playback stopped, the Watch screen remained responsive and the movie retained a play count of zero. Restoring the source made the same stream playable again with picture and 330 Hz HDMI audio.

The initial HTTP-enabled build streamed the full 1:42:02 feature in 64 MiB xemu and returned to Estuary at natural EOF. It decoded 146,782 frames, matching a host FFmpeg decode, presented 146,666 and logged four audio underruns. The final branch build separately opened a 35-second AVI through a local `.strm` file, presented all 842 frames, logged zero audio underruns and returned to Home. A separate [hardware MPEG-2 test](../xodk-hardware/RESULTS.md#mpeg-program-stream-input) covered streaming, seeking and natural EOF.

#### Physical Xbox overnight run, December 11–12, 2026

The 128 MiB Xbox streamed the 1,087,476,578-byte feature over the LAN. Kodi reported fullscreen playback through 1:42:01.386, then returned to the dashboard and opened the short synthetic movie. No Stop was scheduled during the feature. The largest interval between successful feature samples was 9.34 seconds. The first 118-second HDMI sample contained audio and 12 distinct frames sampled ten seconds apart. The recovered player log confirms natural EOF at 6,122.187 s, with 146,782 decoded frames, 146,735 presented frames, 47 late pictures, zero buffer drops and 12 audio underruns. Kodi marked the feature watched. The sparse HDMI samples do not measure frame pacing.

**Eight-hour retail stability target failed.** Each subsequent cycle played the short movie, sought to 54%, stopped, played two LAN tracks while browsing, then played local music and skipped a track. The LAN server recorded 22 short-movie seeks and 21 requests for each of the two LAN tracks at their initial audio offsets. The third hourly HDMI capture contained movie audio and both album tones. Median free RAM at Home was 57,472 KiB for the first ten samples and 57,476 KiB for the last ten.

The last successful poll arrived at 23:59:59, after 2 h 21 min 19 s of monitoring. The movie clock subsequently froze at 3:55.667, near the scheduled Stop. Six HDMI samples a second apart showed the identical timecode. Kodi HTTP and FTP timed out, and the controller reset sequence did not return the machine to Redux. The capture establishes the symptom and where it happened in the route. After restarting to Redux, the recovered log showed the final seek landing at 226.833 s. The decoder thread terminated at 00:00:02.248 and Kodi began saving file state four milliseconds later. The offline copy of the video database passed SQLite integrity_check and contained a 235.760 s bookmark for the stream. The usual movie-close and playback-stopped messages were absent. These observations narrow the investigation to Stop teardown after the decoder exits. The specific blocking operation remains unknown.

A separate 128 MiB xemu guest ran the short-movie and album sequence with the same XBE and fixtures. Its last usable application log, at 4 h 10 min elapsed, contained 136 movie seeks, 407 player closes and 270 full-length MP3 decodes. The log contained no movie decoder error or playback-clock stall. This comparison skipped the long feature and used a separate guest profile. It did not reproduce the retail freeze.

#### Stop timing on the physical Xbox

On December 12 an instrumented build ran an accelerated movie, seek, Stop and album sequence for one hour. All 142 movie seeks reached Stop and completed teardown. Between the bookmark callback returning and the source closing, audio-stream destruction took a median 54 ms and a maximum 65 ms. Renderer release took at most 1 ms on those successful stops. The diagnostic did not reproduce the original freeze or identify the operation that hung.

The subsequent candidate removes the whole-GPU wait before deleting the AVI player's planar textures. XODK v0.1.11 already retires each texture allocation after the fence for its last draw. The candidate preserves bookmark saving, audio teardown and renderer locking. Its XBE SHA-256 is `698fc9a4a7f9d0c10293ddd63522f90259e37570f1c08988eeb5fa76474827f6`.

The operator ended the candidate run on December 12. After the feature, both short movies reached the requested seek, closed and returned Home. Both cycles completed the two LAN tracks, local track skip and local Stop. At the two short-movie closes Kodi reported 66,384 KiB free each time. These two cycles leave the original cycle-22 failure unresolved. The console exited to Redux and the isolated test skin was restored.

On a separate short hardware check, the player released its RGBA staging vector on file close. The former clear operation retained the allocation until player destruction or reallocation. A synthetic 352 × 288 MPEG-1 clip used a 405,504-byte frame, decoded 195 frames and stopped. A local MP3 then opened, decoded 351,232 PCM frames and stopped. These are application buffer bytes. Whole-system RAM savings and any relationship to Games preview memory remain unmeasured.

**Bounded 720p transition test, December 12.** The retail XODK build ran the 1280 × 720, 60 Hz dashboard. The route opened a LAN AVI, a local MPEG-1 clip, then the LAN AVI again, ten times. Each start was 12 seconds apart. Every AVI sought to 226.822 seconds and displayed the frame at 226.833 seconds. All 30 starts logged player close followed by Home initialization. Available RAM at the final three closes was 66,140 KiB. The synthetic files used SD video frames. This test covers transitions on the 720p dashboard.

**Movie to music, December 12.** In a separate ten-minute run on the same 128 MiB Xbox, each of 26 cycles opened the LAN AVI, sought to 226.822 seconds, displayed the frame at 226.833 seconds, stopped and returned Home. Each then opened a two-track MP3 album, entered Games, skipped to the second track, stopped and returned Home. All eight checkpoints occurred in order in 26/26 cycles. Thirteen albums used LAN URLs and thirteen used local files. Available RAM at the last movie close was 66,140 KiB. The earlier cycle-22 freeze followed playback of the entire 102-minute feature. This short sequence did not include that lead-in.

The full HTTP run logged about 148 minutes of player elapsed time for 102 minutes of media. Natural EOF and the decoder totals establish completion; retail real-time pacing remains open. The memory-release regression now has matched stock and patched results from a physical 128 MiB Xbox. [Physical hardware measurements](../xodk-hardware/RESULTS.md) [XODK contribution queue](../../XODK-UPSTREAM-CANDIDATES.md) · [Separate NXDK runtime investigations](../../NXDK-UPSTREAM-CANDIDATES.md)

### Event wakes and idle synopsis refresh

The [event probe](../../xodk/check-events.cpp) checks an initial 20 ms timeout and an event signaled before waiting. It then observes a registered waiter before signaling, checks that the thread returns, and checks auto-reset. Both runtimes passed 32/32 blocked-wait trials on each target. The initial timeout measured 20 ms on the physical Xbox for both builds. In 64 MiB xemu it measured 39 ms on NXDK and 21 ms on XODK. The longest observed wake rounded down to 0 ms on each run. The NXDK path uses Kodi’s semaphore-based condition variable. XODK uses the port’s standard-library adapter. These results do not establish the behavior of NXDK’s standard-library condition variable.

In the XODK list view, three selected entries produced nonempty descriptions. Worker completion to UI property update took 5, 21 and 21 ms. The Cam Link recording independently showed the descriptions appearing while the controller was idle (six captured frames per second). One earlier lookup finished after selection had moved and its result was discarded. These timings describe the Games synopsis path. Other background jobs and the original reference binary need separate coverage.

The tracker also contains closed reports on [event waits during startup (#21)](https://github.com/xbmc4xbox/kodi4xbox/issues/21), [pbGL texture-unit reporting (#22)](https://github.com/xbmc4xbox/kodi4xbox/issues/22) and [Home XML load time (#28)](https://github.com/xbmc4xbox/kodi4xbox/issues/28). They remain useful regression cases when comparing the two SDK builds.

For the separate question of how the console feels as a dashboard, see [Omega versus XBMC4Xbox Redux](../../REDUX-PARITY.md). For the desktop movie workflow, see [Omega versus Windows Kodi](../../OMEGA-PARITY.md).

### Idle System Information and Videos

Two cold boots per screen used isolated 64 MiB xemu disks and 720×480 Estuary. For Videos, the fixture temporarily exposed the stock Home entry and supplied a video source and a playlist. System Information opened automatically from Home. The guest received no controller input during observation. The tested window, providers, and Xbox presentation source matched the merged fork at `2e419f97b7`.

| Job and visible result | First run, completion to GUI update | Separate capture run, completion to first observed result pixels |
| --- | ---: | ---: |
| System Information OS label changed from Busy to the kernel version | 41 ms | 357 ms |
| Videos categories showed four tiles | 286 ms | 773 ms |
| Videos media sources showed two tiles | 507 ms | 939 ms |
| Videos playlists showed one playlist | 197 ms | 454 ms (spinner gone by 558 ms) |

The first run logged publication and GUI consumption. The second sampled the displayed buffer after swaps on the same guest clock as the completion log. Its times include cold screen presentation, and capturing frames added overhead. These measurements establish idle refresh for the tested XODK screens. The later retail run below covers these specific screens. The original condition-variable implementation and other windows retain separate acceptance tests. [Original issue #33](https://github.com/xbmc4xbox/kodi4xbox/issues/33)


#### Patched NXDK comparison

An SD diagnostic build of the Omega application at `b14c34a7c1`, with the pinned NXDK and its five compatibility patches, booted Estuary on a 64 MiB xemu guest. The UI comparison used local fixtures and no optional movie FFmpeg libraries. System Information opened automatically, and the Videos test profile exposed the upstream Home entry with a known video source and playlist. No controller input followed entry.

| Idle result | Job completion to control update, separate run | First sample displaying the result after job completion |
| --- | ---: | ---: |
| OS kernel version | 9 ms | Within 132 ms |
| Four Videos categories | 245 ms | Within 1,013 ms |
| Two media sources | 426 ms | Within 1,214 ms |
| One playlist with its loading spinner cleared | 88 ms | Within 413 ms |

The right column uses timestamps from the guest kernel clock and external scanout samples. The preceding sample was about 0.45–0.62 s earlier on these transitions, so the values bound the visible delay. The OS timing used direct entry from Home. An independent delayed-entry run logged the change from Busy and showed the populated screen. A separate capture attempt stayed at Home without opening System Information; it supplied no idle-refresh measurement. Capture overhead and different sampling methods preclude ranking the two SDKs from these runs. The test exercised the port’s patched runtime and condition-variable adapter. Stock NXDK library behavior and the original Nexus binary need separate evidence.
