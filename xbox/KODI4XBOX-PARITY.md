# Kodi4Xbox NXDK roadmap compared with the Omega fork

Nikola Antonić (antonic901) and the Kodi4Xbox contributors brought Kodi’s GUI, fonts, textures and Home screen to the original Xbox with nxdk. This review starts from those working pieces. The clearest advance in this fork is **local movie playback with stereo sound on a physical Xbox**. The largest unresolved question shared by the projects is how much memory the GUI retains across repeated window transitions.

The left side below follows the original project's published checklist, including its completed items. The original roadmap review used `56147500f5`. The Games and controller results below include later retail XODK tests through [the Sega 32X fix](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/8). An XODK result only establishes behavior on that SDK path. The December 7 launcher review also covers [PR #10](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/10). [Original port status](https://github.com/xbmc4xbox/kodi4xbox/blob/a3c61bf10581abd8134e575171d55220882ef0c4/README.md#current-status) · [Original milestones and checkboxes](https://github.com/xbmc4xbox/kodi4xbox/blob/a3c61bf10581abd8134e575171d55220882ef0c4/docs/roadmap/README.md#milestones) · [Initial Omega review](https://github.com/ZacharyLeahan/xbmc-nxdk/tree/56147500f5)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

🔍 **Episodic video library.** Omega retains the TV scanner path. Importing a show from local metadata, navigating seasons and resuming the correct episode on a physical console remain open. [Source and acceptance criteria](OMEGA-PARITY.md#tv-shows-library)

The XODK development build served Chorus2 over Tailscale on a physical Xbox. Porting the virtual network interface to NXDK remains untested. [Remote browser evidence](OMEGA-PARITY.md#chorus2-over-tailscale)

## What this fork adds beyond the original Kodi4Xbox NXDK port

**LAN movies and music on XODK.** A physical 128 MiB Xbox streamed a 102-minute movie to natural EOF and marked it watched. It then played local and LAN MP3 albums between movie sessions. The first overnight run completed 21 movie Stop and album cycles before freezing during the 22nd Stop. A separate instrumented build completed 142 accelerated seeks and stops in one hour. The revised player completed two Stop and album cycles after the feature before the operator ended the repeat. Subsequent short checks passed 30/30 movie transitions and 26/26 movie-to-album cycles on the physical Xbox. Long-session stability remains open. [Retail playback and Stop results](tools/gui-parity/RESULTS.md#stop-timing-on-the-physical-xbox)

| Status | Addition | Reference and evidence |
| --- | --- | --- |
| **➕ Fork addition** | Control Kodi from a browser or agent | The XODK build played, paused and resumed a movie from Chorus2 and answered a Games query through a console-initiated SSH tunnel. Both ran on the physical Xbox. [Browser test](OMEGA-PARITY.md#chorus2-movie-control) · [Tunnel test](OMEGA-PARITY.md#public-mcp-from-the-xbox) |
| **➕ Fork addition** | Exercise image and video decoding across an installed library | The XODK build checked the full Games wall on a 128 MiB physical Xbox. A separate controller test showed two repaired clips visibly playing on the wall. Performance of the same audit on a stock 64 MiB console remains 🔍 Unverified. [Hardware audit](ES-DE-PARITY.md#repair-a-gameplay-preview) |
| **➕ Fork addition** | Play a local movie with stereo sound | The reference lists video and audio playback as missing. This fork’s XODK build played a local movie with stereo HDMI audio on a physical Xbox and supports tested MPEG-4 Part 2 and MPEG-2 encodes. [Kodi4Xbox’s published status](https://github.com/xbmc4xbox/kodi4xbox/blob/a3c61bf10581abd8134e575171d55220882ef0c4/README.md#current-status) · [Encoding and playback results](BLURAY-ENCODING.md) |
| **➕ Fork addition** | Launch ROMs from an indexed Games wall | The fork adds an Emustation list importer and per-game version chooser. On a physical Xbox, a PC Engine cartridge opened through its imported core and that version stayed selected after restarting Omega. [Original port source](https://github.com/xbmc4xbox/kodi4xbox/tree/a3c61bf10581abd8134e575171d55220882ef0c4) · [Games launcher and upstream credits](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library) |
| **➕ Fork addition** | Browse the mixed library by trigger pressure and hold duration | The XODK build shows the current sort letter on the right as the wall scrolls. A tap advanced one row on the physical Xbox. A full hold traveled farther than a light hold of the same duration. All 14 physical trigger holds kept their last polled selection at release. The page still takes time to fill. [Measured travel and wall timings](OMEGA-PARITY.md#games-and-estuary) |

The newer XODK Games launcher reused an installed Emustation pairing to start a PC Engine cartridge and remembered the selected version after a restart. This extends the Games workflow on physical hardware. The NXDK roadmap statuses below retain their original scope. [Games setup and upstream credits](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library)

## Roadmap crosswalk

| Status | Original milestone and scope | Evidence and boundary |
| --- | --- | --- |
| **🟡 Partial** | **0 · C++ runtime**, including exceptions, RTTI and casts | The NXDK build requires a patched exception/RTTI runtime. XODK can build and run the application. A retail exception and unwind stress test across worker threads remains open. [NXDK build notes](port/docs/README.NXDK.md) |
| **🔍 Unverified** | **0 · Wide characters, WinAPI and floating point** | The compatibility shim narrows each wide character to its low byte and widens input one byte at a time. Exercise a non-ASCII filename on each SDK, then check `LocalFileTimeToFileTime` and `FlushFileBuffers` and decimal parsing separately. [Compatibility code](port/xbmc/unimplemented.cpp) |
| **✅ Covered for Home and library rendering** | **1 · Initialize the app and GPU, load and draw textures, render fonts, splash and Home** | The original roadmap already marks all seven items complete. Omega retains that foundation. A retail Cam Link capture adds evidence for opt-in 1280×720 Estuary, legible text and correctly proportioned posters. Later retail tests opened the mixed Games library and the platform collections. Artwork fixes restored mislabeled PNG covers on Atari ST and Master System. [Games artwork changes](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/5) [Original rendering work](https://github.com/xbmc4xbox/kodi4xbox/pull/17) · [Window system](port/xbmc/windowing/xbox/WinSystemXboxGL.cpp) |
| **🟡 Partial** | **2 · Controller input** | Physical controller navigation selected a genre, resumed a film, trigger-scrolled the Games collections and took a Sega 32X game through character selection into a fight. XODK Omega also recognized reinserted controllers in xemu. A physical Xbox recovered from last-controller removal during a trigger hold. The native-driver proposal remains open. [Issue #31](https://github.com/xbmc4xbox/kodi4xbox/issues/31) |
| **✅ Covered on XODK for cursor movement** | **2 · Menu sounds** | Six controller moves produced six cursor sounds in a retail HDMI recording using the upstream Omega sound pack. Window-transition sounds and the NXDK comparison build still need separate checks. [Retail sound test](OMEGA-PARITY.md#menu-navigation) |
| **🟡 Partial** | **3 · HDD partitions, free space and removable storage** | Omega ran from a dedicated F: folder on the physical Xbox. FTP supports drive listing and free-space queries. The storage provider lists readable optical media. Controller memory units and full CD/DVD metadata remain open. [Storage provider](port/xbmc/platform/xbox/storage/XboxStorageProvider.cpp) |
| **✅ Covered for local FTP** | **4 · LAN connectivity** | Physical active and passive transfers passed, including a resumed download beyond 2 GiB. Clean application exit with a client attached is tracked separately. [FTP implementation](xodk/application/ftp/ftp_server.cpp) · [Redux comparison](REDUX-PARITY.md) |
| **🟡 Partial on XODK** | **4–5 · Remote HTTP(S) VFS and libcurl** | A 64 MiB guest opened an HTTP-hosted AVI with stereo sound, sought forward and back with byte-range requests, and resumed within 23 ms of the saved bookmark. A physical Xbox played a full LAN HTTP movie and streamed MP3 albums. HTTPS movie playback remains open. [HTTP reader](port/xbmc/filesystem/XboxHttpFile.cpp) · [Movie tests](#movie-transitions-and-lan-playback) |
| **✅ Covered for fonts · 🔍 Unverified for DLL loading** | **5 · FreeType and DLL loader** | The original checklist credits both integrations. Omega links FreeType and displays Estuary text on retail hardware. Loading and unloading a representative external Xbox DLL on the XODK build still needs an end-to-end test. [Xbox build configuration](port/CMakeLists.txt) |
| **🔍 Unverified** | **5 · UnRARX/archive VFS and libcdio** | A browsable data disc establishes filesystem access. Archive browsing, CD track enumeration and disc information through the proposed libraries require separate tests. |
| **⬜ Open** | **6 · Python, binary add-ons and on-demand libraries** | The comparison build has no demonstrated workflow for running a Python add-on, loading a visualization, screensaver or PVR binary, or reclaiming memory by unloading a library. |
| **✅ Covered for tested formats** | **7 · FFmpeg and movie playback** | The Xbox player decodes MPEG-4 Part 2/MP3 AVI through FFmpeg and progressive MPEG-2/MP2 program streams through Koos’s decoder. Physical footage confirms local movie playback with stereo sound. The original roadmap proposed a DVDPlayer backport. This implementation uses a dedicated Xbox player. [Player](port/xbmc/cores/NXDKPlayer.cpp) · [Codec build and tests](BLURAY-ENCODING.md) |
| **✅ Covered for local and LAN MP3 albums** | **7 · Music playback through PAPlayer** | Kodi selects its music player and the Xbox port decodes MP3 through dr_mp3. A 128 MiB Xbox played both tracks of a local album while browsing and both tracks of a LAN album with a pause and resume. HDMI audio identified each track. [Music test](OMEGA-PARITY.md#music-playback) · [Xbox player selection](port/xbmc/cores/playercorefactory/PlayerCoreConfig.cpp) |

## Open issues and the original project's stability concerns

[Physical Games wall measurements](tools/games-wall-timing/RESULTS.md) cover trigger release, visible artwork, delayed previews and the stock-memory xemu check.

| Status | Report or concern | What the evidence supports | Most useful next check |
| --- | --- | --- | --- |
| **✅ Covered for the two reported routes on patched NXDK and XODK · 🟡 Partial for Games** | [#34 · GUI memory growth](https://github.com/xbmc4xbox/kodi4xbox/issues/34) | A 64 MiB xemu guest and a 128 MiB retail Xbox each completed 50 File manager → Add source → cancel cycles and 50 Settings → Home cycles. Available memory leveled off on both routes. The full Games library behaved differently. [Measurements below](#repeated-window-transitions) | Check longer Games sessions with different artwork. [Patched NXDK cycle data](#physical-idle-refresh-and-nxdk-memory) |
| **✅ Covered for event wake/reset and the XODK Games synopsis · 🟡 Partial for other jobs** | [#33 · Event waits, slow jobs and stale UI](https://github.com/xbmc4xbox/kodi4xbox/issues/33) | The port’s NXDK and XODK event implementations each woke an already-blocked waiter and reset in 32/32 trials in xemu and on retail hardware. Three XODK synopsis lookups reached the retail screen with the controller idle. [Event and UI measurements](#event-wakes-and-idle-synopsis-refresh) | Both patched NXDK and XODK refreshed the OS summary and three Videos widgets in cold 64 MiB xemu runs. Both also passed on the physical Xbox. Other background jobs and the unmodified NXDK runtime need separate tests. [Retail results](#physical-idle-refresh-and-nxdk-memory) |
| **🟡 Partial** | [#31 · SDL footprint and controller hot-plug](https://github.com/xbmc4xbox/kodi4xbox/issues/31) | On XODK v0.1.11 in xemu, two controllers were present at startup. Removing and restoring player one, removing both pads, and reconnecting each in turn produced six verified USB transitions. Kodi answered FTP after each transition and logged all three reattachments. The build still uses SDL3. | Physical timed reattachment and fresh input passed on the already-running dashboard. Launching Omega from Redux with all four pads detached also passed. A console power-on with no pads remains untested. [Physical controller check](#controller-recovery-on-the-games-wall) |
| **🟡 Partial** | Compressed GPU textures and renderer memory | Poster rendering works, and the XODK HD option requests two color buffers. The DXT upload branch in the port’s texture implementation excludes Xbox. Native compressed-texture residency remains open. [Texture upload](port/xbmc/guilib/TextureGL.cpp) | Load a known compressed asset and measure both display correctness and resident bytes. |
| **🟡 Partial** | Main-dashboard stability | The current retail HD build passed five movie stop/resume cycles. Exit returned to Redux with an idle FTP connection and during a download. [Movie timings](OMEGA-PARITY.md#movies) · [FTP tests](REDUX-PARITY.md) | Tests launched Omega as a separate application. Direct boot and long-running dashboard stability remain unverified. |

### Next checks against the original port

1. **🟡 Issue #33, idle refresh.** Both comparison builds refreshed the OS label and all three Videos widgets in 64 MiB xemu with no controller input. Both now pass on the physical Xbox. To isolate the runtime contribution, repeat the event probe with and without the port’s condition-variable adapter. [Idle-screen measurements](#idle-system-information-and-videos)
2. **🟡 Issue #34, Games memory.** Both 30-cycle arms returned to the same Home texture size. The preview arm had a 128 KiB step in typical free RAM. The bounded physical rapid-scroll route completed 96 trigger holds. In a matched 64 MiB xemu test the revised build released 256 KiB of texture storage at preview EOF across ten cycles. Stock physical hardware and long-session artwork ownership remain open. [64 MiB xemu preview results](tools/preview-memory/RESULTS.md)
3. **🟡 Issue #31, controller recovery.** Check console power-on with every controller detached. Launch from Redux and timed unplug on the running Games wall both passed.

### Controller recovery on the Games wall

On December 12 the 128 MiB physical Xbox displayed 6,780 games in five columns. Players 4, 3 and 2 detached through IPKVM. While player 1 held the right trigger, its dongle accepted a three-second timed USB unplug. The controller API first reported acceptance with the Xbox unconfigured, then confirmed host configuration. On reconnect the selected item was 206, still 206 two seconds later. One new D-pad Down press selected 211. Kodi logged the reattached controller and rendered the new preview. Players 2, 3 and 4 each reattached with confirmed Xbox configuration. In a separate test Redux launched the installed Omega executable with all four controllers detached. Home opened on Play. Player 1 re-enumerated and one Down press selected Watch. All four ports reported Xbox configuration at the end.

### NXDK comparison build

**✅ Runtime probe in xemu and Estuary startup on both xemu and retail hardware.** The comparison build pins XboxDev/nxdk `848bc0e9`. Its 12 exception, RTTI and library checks passed on a 64 MiB guest. The retail player uses XODK v0.1.11. An instrumented, movie-FFmpeg-disabled Kodi application on this pin cold-booted Estuary in 64 MiB xemu. The same NXDK pin also booted the diagnostic application on a 128 MiB original Xbox. General movie playback on this pin remains unverified. [SDK revisions](../README.md#xbox-sdk-revisions) · [Runtime test results](port/tools/nxdk/VALIDATION.md)

### Physical idle refresh and NXDK memory

Both SDK builds refreshed the OS label and three Videos widgets on the original Xbox. On patched NXDK, all ten final returns on each of the two 50-cycle GUI routes had identical free-memory readings in both environments. [Measurements](tools/gui-parity/RESULTS.md#physical-idle-refresh-and-nxdk-memory)

### Repeated window transitions

XODK memory leveled off on File Manager and Settings. The Games wall still varied on the 128 MiB Xbox. [Measurements](tools/gui-parity/RESULTS.md#repeated-window-transitions)

### Artwork across two passes

Two passes through distinct Games wall positions tracked how much memory returned at each stop and at Home. [Measurements](tools/gui-parity/RESULTS.md#artwork-across-two-passes)

### Ten-pass artwork and Home control

Ten passes and a Home-only control separated artwork loading from changes visible on Home. [Measurements](tools/gui-parity/RESULTS.md#ten-pass-artwork-and-home-control)

### Movie transitions and LAN playback

Movie teardown and LAN playback have separate checks. The 128 MiB Xbox completed ten 720p A → B → A movie sequences with a return to Home after all 30 Stops. Every LAN seek displayed a frame within 11 ms of the requested media timestamp. [Measurements](tools/gui-parity/RESULTS.md#movie-transitions-and-lan-playback)

### Event wakes and idle synopsis refresh

Both event probes passed 32 blocked-waiter trials. Three Games synopsis updates also reached the screen on XODK with the controller idle. [Measurements](tools/gui-parity/RESULTS.md#event-wakes-and-idle-synopsis-refresh)

### Idle System Information and Videos

Cold 64 MiB xemu runs measured job completion, GUI updates and visible screen changes separately. [Measurements](tools/gui-parity/RESULTS.md#idle-system-information-and-videos)

#### Patched NXDK comparison

The NXDK tests used the port’s compatibility patches. Isolating the effect of one patch requires a separate comparison. [Measurements](tools/gui-parity/RESULTS.md#patched-nxdk-comparison)
