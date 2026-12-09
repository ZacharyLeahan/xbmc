# Kodi4Xbox NXDK roadmap compared with the Omega fork

Nikola Antonić (antonic901) and the Kodi4Xbox contributors brought Kodi’s GUI, fonts, textures and Home screen to the original Xbox with nxdk. This review starts from those working pieces. The clearest advance in this fork is **local movie playback with stereo sound on a physical Xbox**. The largest unresolved question shared by the projects is how much memory the GUI retains across repeated window transitions.

The left side below follows the original project's published checklist, including its completed items. The original roadmap review used `56147500f5`. The Games and controller results below include later retail XODK tests through [the Sega 32X fix](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/8). An XODK result only establishes behavior on that SDK path. The December 7 launcher review also covers [PR #10](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/10). [Original port status](https://github.com/xbmc4xbox/kodi4xbox/blob/a3c61bf10581abd8134e575171d55220882ef0c4/README.md#current-status) · [Original milestones and checkboxes](https://github.com/xbmc4xbox/kodi4xbox/blob/a3c61bf10581abd8134e575171d55220882ef0c4/docs/roadmap/README.md#milestones) · [Initial Omega review](https://github.com/ZacharyLeahan/xbmc-nxdk/tree/56147500f5)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

🔍 **Episodic video library.** Omega retains the TV scanner path. Importing a show from local metadata, navigating seasons and resuming the correct episode on a physical console remain open. [Source and acceptance criteria](OMEGA-PARITY.md#tv-shows-library)

## What this fork adds beyond the original Kodi4Xbox NXDK port

| Status | Addition | Reference and evidence |
| --- | --- | --- |
| **➕ Fork addition** | Exercise image and video decoding across an installed library | The XODK build checked 6,760 tiles on a 128 MiB physical Xbox. A separate controller test showed two repaired clips visibly playing on the wall. Performance of the same audit on a stock 64 MiB console remains 🔍 Unverified. [Hardware audit](ES-DE-PARITY.md#repair-a-gameplay-preview) |
| **➕ Fork addition** | Play a local movie with stereo sound | The reference lists video and audio playback as missing. This fork’s XODK build played a local movie with stereo HDMI audio on a physical Xbox and supports tested MPEG-4 Part 2 and MPEG-2 encodes. [Kodi4Xbox’s published status](https://github.com/xbmc4xbox/kodi4xbox/blob/a3c61bf10581abd8134e575171d55220882ef0c4/README.md#current-status) · [Encoding and playback results](BLURAY-ENCODING.md) |
| **➕ Fork addition** | Launch ROMs from an indexed Games wall | The fork adds an Emustation list importer and per-game version chooser. On a physical Xbox, a PC Engine cartridge opened through its imported core and that version stayed selected after restarting Omega. [Original port source](https://github.com/xbmc4xbox/kodi4xbox/tree/a3c61bf10581abd8134e575171d55220882ef0c4) · [Games launcher and upstream credits](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library) |
| **➕ Fork addition** | Browse the mixed library by trigger pressure and hold duration | The XODK build shows the current sort letter on the right as the wall scrolls. A tap advanced one row on the physical Xbox. A full hold traveled farther than a light hold of the same duration. All 14 physical trigger holds kept their last polled selection at release. The page still takes time to fill. [Measured travel and wall timings](OMEGA-PARITY.md#games-and-estuary) |

The newer XODK Games launcher reused an installed Emustation pairing to start a PC Engine cartridge and remembered the selected version after a restart. This extends the Games workflow on physical hardware. The NXDK roadmap statuses below retain their original scope. [Games setup and upstream credits](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library)

## Roadmap crosswalk

| Status | Original milestone and scope | Evidence and boundary |
| --- | --- | --- |
| **🟡 Partial** | **0 · C++ runtime**, including exceptions, RTTI and casts | The NXDK build requires a patched exception/RTTI runtime. XODK can build and run the application. A retail exception and unwind stress test across worker threads remains open. [NXDK build notes](port/docs/README.NXDK.md) |
| **🔍 Unverified** | **0 · Wide characters, WinAPI and floating point** | The compatibility shim narrows each wide character to its low byte and widens input one byte at a time. Exercise a non-ASCII filename on each SDK, then check `LocalFileTimeToFileTime` and `FlushFileBuffers` and decimal parsing separately. [Compatibility code](port/xbmc/unimplemented.cpp) |
| **✅ Covered for Home and library rendering** | **1 · Initialize the app and GPU, load and draw textures, render fonts, splash and Home** | The original roadmap already marks all seven items complete. Omega retains that foundation. A retail Cam Link capture adds evidence for opt-in 1280×720 Estuary, legible text and correctly proportioned posters. Later retail tests opened the 6,759-title Games library and all 28 platform collections. Artwork fixes restored mislabeled PNG covers on Atari ST and Master System. [Games artwork changes](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/5) [Original rendering work](https://github.com/xbmc4xbox/kodi4xbox/pull/17) · [Window system](port/xbmc/windowing/xbox/WinSystemXboxGL.cpp) |
| **🟡 Partial** | **2 · Controller input** | Physical controller navigation selected a genre, resumed a film, trigger-scrolled the Games collections and took a Sega 32X game through character selection into a fight. XODK Omega also recognized reinserted controllers in xemu. Retail hot-plug and the native-driver proposal remain open. [Issue #31](https://github.com/xbmc4xbox/kodi4xbox/issues/31) |
| **✅ Covered on XODK for cursor movement** | **2 · Menu sounds** | Six controller moves produced six cursor sounds in a retail HDMI recording using the upstream Omega sound pack. Window-transition sounds and the NXDK comparison build still need separate checks. [Retail sound test](OMEGA-PARITY.md#menu-navigation) |
| **🟡 Partial** | **3 · HDD partitions, free space and removable storage** | Omega ran from a dedicated F: folder on the physical Xbox. FTP supports drive listing and free-space queries. The storage provider lists readable optical media. Controller memory units and full CD/DVD metadata remain open. [Storage provider](port/xbmc/platform/xbox/storage/XboxStorageProvider.cpp) |
| **✅ Covered for local FTP** | **4 · LAN connectivity** | Physical active and passive transfers passed, including a resumed download beyond 2 GiB. Clean application exit with a client attached is tracked separately. [FTP implementation](xodk/application/ftp/ftp_server.cpp) · [Redux comparison](REDUX-PARITY.md) |
| **🟡 Partial in xemu** | **4–5 · Remote HTTP(S) VFS and libcurl** | A 64 MiB guest opened an HTTP-hosted AVI with stereo sound, sought forward and back with byte-range requests, and resumed within 23 ms of the saved bookmark. HTTPS and retail network playback remain open. [HTTP reader](port/xbmc/filesystem/XboxHttpFile.cpp) · [Movie tests](#movie-transitions-and-lan-playback) |
| **✅ Covered for fonts · 🔍 Unverified for DLL loading** | **5 · FreeType and DLL loader** | The original checklist credits both integrations. Omega links FreeType and displays Estuary text on retail hardware. Loading and unloading a representative external Xbox DLL on the XODK build still needs an end-to-end test. [Xbox build configuration](port/CMakeLists.txt) |
| **🔍 Unverified** | **5 · UnRARX/archive VFS and libcdio** | A browsable data disc establishes filesystem access. Archive browsing, CD track enumeration and disc information through the proposed libraries require separate tests. |
| **⬜ Open** | **6 · Python, binary add-ons and on-demand libraries** | The comparison build has no demonstrated workflow for running a Python add-on, loading a visualization, screensaver or PVR binary, or reclaiming memory by unloading a library. |
| **✅ Covered for tested formats** | **7 · FFmpeg and movie playback** | The Xbox player decodes MPEG-4 Part 2/MP3 AVI through FFmpeg and progressive MPEG-2/MP2 program streams through Koos’s decoder. Physical footage confirms local movie playback with stereo sound. The original roadmap proposed a DVDPlayer backport. This implementation uses a dedicated Xbox player. [Player](port/xbmc/cores/NXDKPlayer.cpp) · [Codec build and tests](BLURAY-ENCODING.md) |
| **⬜ Open** | **7 · Music playback through PAPlayer** | A movie soundtrack exercises a different path. Standalone music browsing, playback and track transitions through PAPlayer still need implementation or demonstration. |

## Open issues and the original project's stability concerns

[Physical Games wall measurements](tools/games-wall-timing/RESULTS.md) cover trigger release, visible artwork, delayed previews and the stock-memory xemu check.

| Status | Report or concern | What the evidence supports | Most useful next check |
| --- | --- | --- | --- |
| **✅ Covered for the two reported routes on patched NXDK and XODK · 🟡 Partial for Games** | [#34 · GUI memory growth](https://github.com/xbmc4xbox/kodi4xbox/issues/34) | A 64 MiB xemu guest and a 128 MiB retail Xbox each completed 50 File manager → Add source → cancel cycles and 50 Settings → Home cycles. Available memory leveled off on both routes. The full Games library behaved differently. [Measurements below](#repeated-window-transitions) | Check longer Games sessions with different artwork. [Patched NXDK cycle data](#physical-idle-refresh-and-nxdk-memory) |
| **✅ Covered for event wake/reset and the XODK Games synopsis · 🟡 Partial for other jobs** | [#33 · Event waits, slow jobs and stale UI](https://github.com/xbmc4xbox/kodi4xbox/issues/33) | The port’s NXDK and XODK event implementations each woke an already-blocked waiter and reset in 32/32 trials in xemu and on retail hardware. Three XODK synopsis lookups reached the retail screen with the controller idle. [Event and UI measurements](#event-wakes-and-idle-synopsis-refresh) | Both patched NXDK and XODK refreshed the OS summary and three Videos widgets in cold 64 MiB xemu runs. Both also passed on the physical Xbox. Other background jobs and the unmodified NXDK runtime need separate tests. [Retail results](#physical-idle-refresh-and-nxdk-memory) |
| **🟡 Partial** | [#31 · SDL footprint and controller hot-plug](https://github.com/xbmc4xbox/kodi4xbox/issues/31) | On XODK v0.1.11 in xemu, two controllers were present at startup. Removing and restoring player one, removing both pads, and reconnecting each in turn produced six verified USB transitions. Kodi answered FTP after each transition and logged all three reattachments. The build still uses SDL3. | Boot with no pad, navigate after reconnect, and verify that unplugging during a trigger hold clears the held input. Repeat on retail hardware with a host-visible USB detach. |
| **🟡 Partial** | Compressed GPU textures and renderer memory | Poster rendering works, and the XODK HD option requests two color buffers. The DXT upload branch in the port’s texture implementation excludes Xbox. Native compressed-texture residency remains open. [Texture upload](port/xbmc/guilib/TextureGL.cpp) | Load a known compressed asset and measure both display correctness and resident bytes. |
| **🟡 Partial** | Main-dashboard stability | The current retail HD build passed five movie stop/resume cycles. Exit returned to Redux with an idle FTP connection and during a download. [Movie timings](OMEGA-PARITY.md#movies) · [FTP tests](REDUX-PARITY.md) | Tests launched Omega as a separate application. Direct boot and long-running dashboard stability remain unverified. |

### Next checks against the original port

1. **🟡 Issue #33, idle refresh.** Both comparison builds refreshed the OS label and all three Videos widgets in 64 MiB xemu with no controller input. Both now pass on the physical Xbox. To isolate the runtime contribution, repeat the event probe with and without the port’s condition-variable adapter. [Idle-screen measurements](#idle-system-information-and-videos)
2. **🟡 Issue #34, Games memory.** Both 30-cycle arms returned to the same Home texture size. The preview arm had a 128 KiB step in typical free RAM. Next exercise rapid focus changes while decoding and check for stale frames, input delays and further RAM loss. [64 MiB xemu preview results](tools/preview-memory/RESULTS.md)
3. **🟡 Issue #31, controller recovery.** After removing the last pad during a trigger hold, reconnect one and use it to move exactly one row. Verify idle input, the selected row and continued rendering. A physical KVM test requires a dongle command that detaches its USB device from the Xbox.

### NXDK comparison build

**✅ Runtime probe in xemu and Estuary startup on both xemu and retail hardware.** The comparison build pins XboxDev/nxdk `848bc0e9`. Its 12 exception, RTTI and library checks passed on a 64 MiB guest. The retail player uses XODK v0.1.11. An instrumented, movie-FFmpeg-disabled Kodi application on this pin cold-booted Estuary in 64 MiB xemu. The same NXDK pin also booted the diagnostic application on a 128 MiB original Xbox. General movie playback on this pin remains unverified. [SDK revisions](../README.md#xbox-sdk-revisions) · [Runtime test results](port/tools/nxdk/VALIDATION.md)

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

Each CSV includes the active window, modal dialog and free memory at all three checkpoints. The results apply to the port’s patched NXDK build on these routes. Attribution to an individual patch requires a controlled comparison. [xemu samples](tools/gui-parity/xemu.csv) · [Physical Xbox samples](tools/gui-parity/retail.csv)

### Repeated window transitions

The XODK test sampled available physical memory after each action on the same screen. The guest ran at 720×480 with four games. The retail Xbox ran at 1280×720 with 6,760 titles. Each Games cycle opened the wall from Home, moved down and returned Home. The Games readings below were taken on the wall after the move.

| Route | 64 MiB xemu, final ten cycles | 128 MiB Xbox, final ten cycles |
| --- | ---: | ---: |
| Cancel Add source and settle on File manager | 12,072 KiB | 52,748 KiB |
| Return from Settings and settle on Home | 10,020 KiB | 49,672–49,676 KiB |
| Open Games and move down | 7,268 KiB | 37,052–41,160 KiB |

The original retail Games run ended at 25,836 KiB free. With the bounded collection cache, cycle 50 ended at 39,100 KiB. The median internal list update after the first open fell from 2,385 to 316 ms. On expanded-memory consoles, Omega can reuse one collection across Home while more than 24 MiB is available. The two-minute age limit and source checks still apply. The 64 MiB console path releases the collection on leaving Games. Available memory still varied on the retail wall. A longer run is needed to establish its steady-state range. [Games wall presentation timings](OMEGA-PARITY.md#games-and-estuary)

### Artwork across two passes

The XODK Games wall visited eight fixed positions, paused for four seconds at each, returned Home and repeated the route. The physical Xbox browsed the mixed library at 720p. The 64 MiB guest used the shipping Games skin at 720×480 and indexed 966 titles from a fixture with distinct covers. Values below are available physical memory in KiB, sampled on the same screens.

| Target | Last wall stop, pass 1 → pass 2 | Home, pass 1 → pass 2 | Lowest sampled on wall |
| --- | ---: | ---: | ---: |
| 128 MiB Xbox, 6,760 titles | 36,844 → 39,740 | 41,796 → 43,324 | 33,824 |
| 64 MiB xemu, 966 titles | 5,832 → 6,204 | 8,392 → 9,272 | 3,792 |

Both completed the second pass. Three early retail stops had less free memory on the repeat. The last stop and Home recovered on both systems. This bounds the observation to two passes. An earlier guest run paired the binary with an older movie-style wall skin and returned to the dashboard before the third sampled wall position. An experimental early cleanup of unused textures also failed with that skin. The successful run used the shipping skin and the existing production memory policy.

### Ten-pass artwork and Home control

Two stock 64 MiB xemu guests used copies of the same disk and the same 480-line diagnostic build. The browsing guest visited eight wall positions in the 966-title library and returned Home ten times. The control stayed Home for the same 90 sampling intervals. The diagnostic summed backed texture storage from the current XODK OpenGL context.

| Screen | Samples | Lowest available RAM | Peak resident GL texture bytes |
| --- | ---: | ---: | ---: |
| Games wall | 80 | 3,576 KiB | 9,806,336 |
| Home after browsing | 10 | 9,080 KiB | 8,249,856 |
| Home idle throughout | 90 | 13,572 KiB | 6,119,680 |

All ten returns Home had the same resident texture size. At each of the two lowest wall samples, texture storage reached its measured peak. The Games wall now skips offscreen cover preloading on 64 MiB machines. The 128 MiB build keeps the skin setting. At eight fixed stops over ten passes, peak resident texture storage fell from 9,806,336 to 9,150,976 bytes. In a separate trigger run, the lowest available RAM rose from 2,444 to 4,112 KiB. Across the 30 of 70 release pairs with the same final cover count (16 or 20), median time until the visible cover set settled fell from 855 to 541 ms. Trigger travel and the final page varied on the other pairs. At the same settled position in the 966-entry fixture, the two 720×480 framebuffer captures matched pixel for pixel across the covers and labels. The 447 differing pixels were confined to the top three scanlines. These are 480-line xemu measurements. [Container policy](port/xbmc/guilib/GUIBaseContainer.cpp)

### Movie transitions and LAN playback

The controller-equivalent Stop action returned to Estuary between two distinct local AVI extracts. Ten A → B → A cycles completed in each menu mode. Fullscreen framebuffer samples matched the corresponding source pictures in SD (59 samples) and 720p (60 samples). An additional stock 64 MiB guest completed the SD sequence. These runs exercise emulator teardown and startup. Physical back-to-back playback passed in SD. The same physical 720p sequence remains open.

Repeated Stop exposed an XODK runtime issue. The heap can combine adjacent mappings and later release a range crossing several kernel reservations. The affected runtime reported success after releasing only the first. In paired 30-stop diagnostic runs, free RAM went from 77,776 to 62,672 KiB with the original release behavior and from 77,968 to 79,536 KiB when the full range was released. Omega applies its workaround only to the matching XODK runtime source. The file in v0.1.13 matches v0.1.11. The emulator tests used v0.1.11. A standalone check also reproduced the failure on the unmodified SDK and passed with the workaround. Build it with `make -f xbox/xodk/Makefile CHECK=memory`, then repeat with `USE_PORT_FIX=yes`. Both use the matching `XODK_SOURCE` tree. [Regression check](xodk/check-memory-mapping.cpp). [Port workaround](port/xbmc/platform/xbox/XodkMemoryMapping.cpp) · [Koos and XODK contributors’ runtime source](https://github.com/kooscode/xodk/blob/v0.1.13/src/runtime/c/memory_mapping.cpp)

The HTTP test used a PC-hosted, 1,087,476,578-byte AVI on a 64 MiB guest. Forward seek requested 734.658 s and drew 734.692 s. Backward seek requested 428.551 s and drew 428.553 s. Stop saved 498.976 s in the video database and Resume drew 498.999 s. A separate 35-second HTTP file reached natural EOF and returned to Home. The port uses a seekable VFS reader with a known content length and HTTP byte ranges. [Player entry point](port/xbmc/cores/NXDKPlayer.cpp)

The initial HTTP-enabled build streamed the full 1:42:02 feature in 64 MiB xemu and returned to Estuary at natural EOF. It decoded 146,782 frames, matching a host FFmpeg decode, presented 146,666 and logged four audio underruns. The final branch build separately opened a 35-second AVI through a local `.strm` file, presented all 842 frames, logged zero audio underruns and returned to Home. Physical LAN playback and HDMI frame pacing remain unverified.

The full HTTP run logged about 148 minutes of player elapsed time for 102 minutes of media. Natural EOF and the decoder totals establish completion; retail real-time pacing remains open. For the memory-release regression, retain the stock and patched standalone results and run the pair on a physical console before proposing the XODK runtime change. [XODK contribution queue](XODK-UPSTREAM-CANDIDATES.md) · [Separate NXDK runtime investigations](NXDK-UPSTREAM-CANDIDATES.md)

### Event wakes and idle synopsis refresh

The [event probe](xodk/check-events.cpp) checks an initial 20 ms timeout and an event signaled before waiting. It then observes a registered waiter before signaling, checks that the thread returns, and checks auto-reset. Both runtimes passed 32/32 blocked-wait trials on each target. The initial timeout measured 20 ms on the physical Xbox for both builds. In 64 MiB xemu it measured 39 ms on NXDK and 21 ms on XODK. The longest observed wake rounded down to 0 ms on each run. The NXDK path uses Kodi’s semaphore-based condition variable. XODK uses the port’s standard-library adapter. These results do not establish the behavior of NXDK’s standard-library condition variable.

In the XODK list view, three selected entries produced nonempty descriptions. Worker completion to UI property update took 5, 21 and 21 ms. The Cam Link recording independently showed the descriptions appearing while the controller was idle (six captured frames per second). One earlier lookup finished after selection had moved and its result was discarded. These timings describe the Games synopsis path. Other background jobs and the original reference binary need separate coverage.

The tracker also contains closed reports on [event waits during startup (#21)](https://github.com/xbmc4xbox/kodi4xbox/issues/21), [pbGL texture-unit reporting (#22)](https://github.com/xbmc4xbox/kodi4xbox/issues/22) and [Home XML load time (#28)](https://github.com/xbmc4xbox/kodi4xbox/issues/28). They remain useful regression cases when comparing the two SDK builds.

For the separate question of how the console feels as a dashboard, see [Omega versus XBMC4Xbox Redux](REDUX-PARITY.md). For the desktop movie workflow, see [Omega versus Windows Kodi](OMEGA-PARITY.md).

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
