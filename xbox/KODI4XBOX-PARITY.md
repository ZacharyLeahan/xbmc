# Kodi4Xbox NXDK roadmap compared with the Omega fork

Nikola Antonić (antonic901) and the Kodi4Xbox contributors brought Kodi’s GUI, fonts, textures and Home screen to the original Xbox with nxdk. This review starts from those working pieces. The clearest advance in this fork is **local movie playback with stereo sound on a physical Xbox**. The largest unresolved question shared by the projects is how much memory the GUI retains across repeated window transitions.

The left side below follows the original project's published checklist, including its completed items. The original roadmap review used `56147500f5`. The Games and controller results below include later retail XODK tests through [the Sega 32X fix](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/8). An XODK result only establishes behavior on that SDK path. The December 7 launcher review also covers [PR #10](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/10). [Original port status](https://github.com/xbmc4xbox/kodi4xbox/blob/a3c61bf10581abd8134e575171d55220882ef0c4/README.md#current-status) · [Original milestones and checkboxes](https://github.com/xbmc4xbox/kodi4xbox/blob/a3c61bf10581abd8134e575171d55220882ef0c4/docs/roadmap/README.md#milestones) · [Initial Omega review](https://github.com/ZacharyLeahan/xbmc-nxdk/tree/56147500f5)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

## What this fork adds beyond the original Kodi4Xbox NXDK port

| Status | Addition | Reference and evidence |
| --- | --- | --- |
| **➕ Fork addition** | Play a local movie with stereo sound | The reference lists video and audio playback as missing. This fork’s XODK build played a local movie with stereo HDMI audio on a physical Xbox and supports tested MPEG-4 Part 2 and MPEG-2 encodes. [Kodi4Xbox’s published status](https://github.com/xbmc4xbox/kodi4xbox/blob/a3c61bf10581abd8134e575171d55220882ef0c4/README.md#current-status) · [Encoding and playback results](BLURAY-ENCODING.md) |
| **➕ Fork addition** | Launch ROMs from an indexed Games wall | The fork adds an Emustation list importer and per-game version chooser. On a physical Xbox, a PC Engine cartridge opened through its imported core and that version stayed selected after restarting Omega. [Original port source](https://github.com/xbmc4xbox/kodi4xbox/tree/a3c61bf10581abd8134e575171d55220882ef0c4) · [Games launcher and upstream credits](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library) |
| **➕ Fork addition** | Browse the mixed library by trigger pressure and hold duration | The XODK build shows the current sort letter on the right as the wall scrolls. A tap advanced one row on the physical Xbox. A full hold traveled farther than a light hold of the same duration. Precise stopping after a fast scroll remains open. [Measured travel and wall timings](OMEGA-PARITY.md#games-and-estuary) |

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
| **⬜ Open** | **4–5 · Remote HTTP(S) VFS and libcurl** | The Xbox file client's open path is disabled. A useful acceptance test is opening, seeking and reopening a remote file through Kodi’s VFS. [CurlFile implementation](port/xbmc/filesystem/CurlFile.cpp) |
| **✅ Covered for fonts · 🔍 Unverified for DLL loading** | **5 · FreeType and DLL loader** | The original checklist credits both integrations. Omega links FreeType and displays Estuary text on retail hardware. Loading and unloading a representative external Xbox DLL on the XODK build still needs an end-to-end test. [Xbox build configuration](port/CMakeLists.txt) |
| **🔍 Unverified** | **5 · UnRARX/archive VFS and libcdio** | A browsable data disc establishes filesystem access. Archive browsing, CD track enumeration and disc information through the proposed libraries require separate tests. |
| **⬜ Open** | **6 · Python, binary add-ons and on-demand libraries** | The comparison build has no demonstrated workflow for running a Python add-on, loading a visualization, screensaver or PVR binary, or reclaiming memory by unloading a library. |
| **✅ Covered for tested formats** | **7 · FFmpeg and movie playback** | The Xbox player decodes MPEG-4 Part 2/MP3 AVI through FFmpeg and progressive MPEG-2/MP2 program streams through Koos’s decoder. Physical footage confirms local movie playback with stereo sound. The original roadmap proposed a DVDPlayer backport. This implementation uses a dedicated Xbox player. [Player](port/xbmc/cores/NXDKPlayer.cpp) · [Codec build and tests](BLURAY-ENCODING.md) |
| **⬜ Open** | **7 · Music playback through PAPlayer** | A movie soundtrack exercises a different path. Standalone music browsing, playback and track transitions through PAPlayer still need implementation or demonstration. |

## Open issues and the original project's stability concerns

| Status | Report or concern | What the evidence supports | Most useful next check |
| --- | --- | --- | --- |
| **✅ Covered for the two reported routes on XODK · 🟡 Partial for Games** | [#34 · GUI memory growth](https://github.com/xbmc4xbox/kodi4xbox/issues/34) | A 64 MiB xemu guest and a 128 MiB retail Xbox each completed 50 File manager → Add source → cancel cycles and 50 Settings → Home cycles. Available memory leveled off on both routes. The full Games library behaved differently. [Measurements below](#repeated-window-transitions) | The XODK 64 MiB guest completed ten passes over the same artwork. A matched Home-idle control showed stable endpoint memory. The comparison NXDK application run remains open. [Longer Games test](#ten-passes-on-the-64-mib-guest) |
| **✅ Covered for the tested XODK idle-refresh routes · 🟡 Partial on NXDK** | [#33 · Event waits, slow jobs and stale UI](https://github.com/xbmc4xbox/kodi4xbox/issues/33) | The port’s NXDK and XODK event implementations each woke an already-blocked waiter and reset in 32/32 trials in xemu and on retail hardware. Three XODK synopsis lookups reached the retail screen with the controller idle. [Event and UI measurements](#event-wakes-and-idle-synopsis-refresh) | The three Videos widgets and the System Information uptime label refreshed without input in 64 MiB xemu. Repeat the application tests on the comparison NXDK build. [Cold-start timings](#idle-refresh-in-videos-and-system-information) |
| **🟡 Partial** | [#31 · SDL footprint and controller hot-plug](https://github.com/xbmc4xbox/kodi4xbox/issues/31) | On XODK v0.1.11 in xemu, two controllers were present at startup. Removing and restoring player one, removing both pads, and reconnecting each in turn produced six verified USB transitions. Kodi answered FTP after each transition and logged all three reattachments. The build still uses SDL3. | Boot with no pad, navigate after reconnect, and verify that unplugging during a trigger hold clears the held input. Repeat on retail hardware with a host-visible USB detach. |
| **🟡 Partial** | Compressed GPU textures and renderer memory | Poster rendering works, and the XODK HD option requests two color buffers. The DXT upload branch in the port’s texture implementation excludes Xbox. Native compressed-texture residency remains open. [Texture upload](port/xbmc/guilib/TextureGL.cpp) | Load a known compressed asset and measure both display correctness and resident bytes. |
| **🟡 Partial** | Main-dashboard stability | The current retail HD build passed five movie stop/resume cycles. Exit returned to Redux with an idle FTP connection and during a download. [Movie timings](OMEGA-PARITY.md#movies) · [FTP tests](REDUX-PARITY.md) | Tests launched Omega as a separate application. Direct boot and long-running dashboard stability remain unverified. |

### Next checks against the original port

1. **🟡 Issue #33, compare the SDKs.** Repeat the [XODK idle-refresh tests](#idle-refresh-in-videos-and-system-information) on the comparison NXDK application. Capture both the job completion and the rendered result for the same sources and playlist fixture.
2. **🟡 Issue #34, memory attribution.** Trace allocations during wall reopening and the first scroll. The [paired control](#games-memory-compared-with-idle-home) measured two 128 KiB increases in heap footprint by the first scroll, on passes 3 and 6.
3. **🟡 Issue #31, controller recovery.** After removing the last pad during a trigger hold, reconnect one and use it to move exactly one row. Verify idle input, the selected row and continued rendering. A physical KVM test requires a dongle command that detaches its USB device from the Xbox.

### NXDK comparison build

**✅ Runtime probe in xemu · 🔍 Full application on this revision.** The comparison build pins XboxDev/nxdk `848bc0e9`. Its 12 exception, RTTI and library checks passed on a 64 MiB guest. The retail player uses XODK v0.1.11. Full Kodi startup and physical-console validation on the new NXDK pin remain open. [SDK revisions](../README.md#xbox-sdk-revisions) · [Runtime test results](port/tools/nxdk/VALIDATION.md)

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

### Ten passes on the 64 MiB guest

The XODK v0.1.11 diagnostic build used the shipping Games wall and 966 fixture entries at 720×480. Each pass visited indices 0, 40, 120, 250, 410, 570, 740 and 920, then returned Home. The route allowed four seconds per stop and recorded the active window and selected index with each memory sample. All 90 samples matched their intended locations. Units below are KiB of available physical memory. [All samples with guest timestamps](port/docs/games-memory-xemu-64m.csv)

| Pass | Lowest wall reading | Median wall reading | Wall at index 920 | Home |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 4,812 | 6,156 | 6,348 | 9,420 |
| 2 | 4,936 | 5,960 | 5,960 | 9,032 |
| 3 | 4,808 | 5,832 | 5,832 | 8,904 |
| 4 | 4,808 | 5,832 | 5,832 | 8,904 |
| 5 | 4,808 | 5,832 | 5,832 | 8,904 |
| 6 | 4,808 | 5,832 | 5,832 | 8,904 |
| 7 | 4,680 | 5,768 | 5,704 | 8,776 |
| 8 | 4,680 | 5,704 | 5,704 | 8,776 |
| 9 | 4,680 | 5,704 | 5,704 | 8,776 |
| 10 | 4,680 | 5,704 | 5,704 | 8,776 |

Home ended 644 KiB below the first pass. Passes 3–6 each ended at 8,904 KiB. The readings fell again during pass 7. This measures the guest's available memory across repeated visits to the same assets. It cannot distinguish retained allocations from changes in caches or allocator behavior. The earlier 128 MiB retail route covered two passes over a different library.

### Games memory compared with idle Home

Two 64 MiB xemu guests booted copies of the same disk, EEPROM, library and Estuary skin. Both ran the same instrumented XODK v0.1.11 application. The Games guest repeated the ten-pass route above. The control stayed on Home for the full run. Sampling started on Home in each guest. Each of the ten return-to-Home readings was paired with the nearest idle sample by guest elapsed time (maximum difference 1,580 ms). [Raw counters for both guests](port/docs/games-memory-attribution.csv)

| Home checkpoint metric (KiB) | Games pass 1 | Games pass 10 | Idle at pass 1 time | Idle at pass 10 time |
| --- | ---: | ---: | ---: | ---: |
| Available physical memory | 9,296 | 9,028 | 14,996 | 14,996 |
| Total C heap footprint | 17,480 | 17,736 | 13,832 | 13,832 |
| In-use C heap | 13,104.7 | 13,139.3 | 11,526 | 11,534.3 |
| Free space inside the C heap | 4,375.3 | 4,596.7 | 2,306 | 2,297.7 |
| GPU reserved | 10,240 | 10,240 | 8,192 | 8,192 |
| GPU in use | 10,104.5 | 10,104.5 | 8,024.2 | 8,024.2 |
| Active GUI texture manager estimate | 5,824.1 | 5,824.1 | 5,824.1 | 5,824.1 |
| Large-image texture estimate | 576 | 576 | 576 | 576 |

From the first return Home to the tenth, available memory fell by 268 KiB after Games and had zero endpoint change in the idle control. The Games heap footprint grew by 256 KiB, including 221.4 KiB of additional free space inside the allocator. Heap space in use grew by 34.6 KiB after Games and by 8.3 KiB while idle. The guest had nine large images at every return Home, with no queued images. Both texture estimates and GPU usage stayed constant across those Home checkpoints. The earlier 644 KiB drop was larger and had no allocation counters. Its exact breakdown is unknown.

The first Games pass also left 5,700 KiB less available on Home than staying idle for the same time. Of that difference, 3,648 KiB corresponded to additional C heap footprint and 2,048 KiB to additional GPU reservation. This first-visit cost is separate from growth on subsequent passes.

Heap footprint includes allocated blocks and reusable space. The GUI and large-image texture estimates describe what Kodi's two managers hold. They overlap the underlying memory counters and should not be added to the heap or GPU totals. The SDK GPU statistics call also collects completed deferred frees. Both guests sampled with that call.

### Event wakes and idle synopsis refresh

The [event probe](xodk/check-events.cpp) checks an initial 20 ms timeout and an event signaled before waiting. It then observes a registered waiter before signaling, checks that the thread returns, and checks auto-reset. Both runtimes passed 32/32 blocked-wait trials on each target. The initial timeout measured 20 ms on the physical Xbox for both builds. In 64 MiB xemu it measured 39 ms on NXDK and 21 ms on XODK. The longest observed wake rounded down to 0 ms on each run. The NXDK path uses Kodi’s semaphore-based condition variable. XODK uses the port’s standard-library adapter. These results do not establish the behavior of NXDK’s standard-library condition variable.

In the XODK list view, three selected entries produced nonempty descriptions. Worker completion to UI property update took 5, 21 and 21 ms. The Cam Link recording independently showed the descriptions appearing while the controller was idle (six captured frames per second). One earlier lookup finished after selection had moved and its result was discarded. These timings describe the Games synopsis path. Other background jobs and the original reference binary need separate coverage.

### Idle refresh in Videos and System Information

A diagnostic XODK v0.1.11 build cold-launched each screen separately in a 64 MiB xemu guest. A private Estuary profile exposed Videos as the initial Home selection and supplied a local video source and a playlist. The application received no navigation input after opening the screen. The table measures guest milliseconds from the background completion callback to the first render of the corresponding panel item or label. These timings include any intervening layout and opening animation.

| Visible content | Result | Completion to render |
| --- | --- | ---: |
| Videos categories | 4 entries | 438 ms |
| Videos media sources | 2 entries | 549 ms |
| Videos playlists | 1 entry | 489 ms |
| System Information uptime on cold open | 0 minutes, two runs | 75 and 87 ms |
| System Information uptime on the next minute | Changed from 0 to 1 minute | 8 ms |

All three Videos panels rendered within 2.12 seconds of Home initialization in the timed run. An independent framebuffer capture showed the populated panels. The System Information framebuffer also showed the updated minute value. These measurements cover local data on XODK in xemu. Retail timings and the NXDK application on its current pin remain unverified.

The tracker also contains closed reports on [event waits during startup (#21)](https://github.com/xbmc4xbox/kodi4xbox/issues/21), [pbGL texture-unit reporting (#22)](https://github.com/xbmc4xbox/kodi4xbox/issues/22) and [Home XML load time (#28)](https://github.com/xbmc4xbox/kodi4xbox/issues/28). They remain useful regression cases when comparing the two SDK builds.

For the separate question of how the console feels as a dashboard, see [Omega versus XBMC4Xbox Redux](REDUX-PARITY.md). For the desktop movie workflow, see [Omega versus Windows Kodi](OMEGA-PARITY.md).
