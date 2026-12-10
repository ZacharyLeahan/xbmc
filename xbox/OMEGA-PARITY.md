# Original Xbox compared with Windows Kodi 21.3 Omega

The desktop reference is stock Windows Kodi 21.3 with Estuary. The Xbox uses the same upstream source tree, an Xbox-specific player and a copied movie library. The comparison follows one movie from its poster to the first picture after Resume. [Upstream release source](https://github.com/xbmc/xbmc/tree/21.3-Omega)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

**🟡 Partial · Repeated Games wall previews.** The Xbox Games wall redrew Estuary Home on all 30 returns in each arm of a 64 MiB xemu test. With a preview active, the wall used 256 KiB more texture storage. The extra storage was released on every return. [64 MiB xemu preview results](tools/preview-memory/RESULTS.md)

## TV Shows library

🔍 **Unverified on Xbox.** The Xbox scanner includes series and episode handling and the package manifest names the local metadata provider. Estuary includes widgets for in-progress shows and recent unwatched episodes, but the Xbox Home menu has no TV Shows entry. A populated widget, an existing movie bookmark or opening an episode through Files would each prove only part of the journey. [Scanner](port/xbmc/video/VideoInfoScanner.cpp) · [Add-on manifest](port/system/addon-manifest.xml) · [Xbox Home menu](port/addons/skin.estuary/xml/Home.xml)

| Next proof | Original Xbox acceptance test |
| --- | --- |
| Local library scan and navigation | In a separate test profile, configure a TV Shows source with one show, two seasons and three distinctly titled episodes. Supply local NFOs, artwork and Xbox-playable files. Scan on Windows Omega and Xbox. Open the TV Shows library on each and compare the poster, season grouping, episode numbers, titles and plots. Rescan and restart. Both libraries should still contain exactly three episodes. |
| Per-episode playback and progress | Play episode 1 with sound, seek past the resume threshold, stop and launch episode 2 immediately. Verify its own moving picture and audio and that it starts at the beginning. Return to episode 1, resume within two seconds of its saved position, then finish it and check that only episode 1 is watched after restarting Kodi. Capture the controller flow through HDMI. |

Keep the regular Home layout intact during the test. Use a temporary route to the TV Shows library in the test profile if needed. Local metadata and console-local files isolate library behavior before testing online lookup or LAN playback.

## What this fork adds beyond stock Windows Kodi 21.3

| Status | Addition | Reference and evidence |
| --- | --- | --- |
| **➕ Fork addition** | Audit local media from the Games side menu | Team Kodi supplies the Estuary menu and selection dialog conventions. The Xbox port adds original-console media-pack lookup, bulk confirmation and an export of missing media. [Xbox implementation](port/xbmc/programs/GamePreviewRepair.cpp) · [Hardware audit](ES-DE-PARITY.md#repair-a-gameplay-preview) |
| **➕ Fork addition** | Launch original Xbox games and ports from Estuary | The Games wall launches installed XBE files on the original console and can group a native port and an emulated version under one cover. Stock Windows Omega provides its own game subsystem. The original-Xbox executable launcher is part of this fork. [Windows reference](https://github.com/xbmc/xbmc/tree/21.3-Omega/xbmc/games) · [Xbox launcher](port/xbmc/programs/GUIWindowPrograms.cpp) |
| **➕ Fork addition** | Transfer files to Xbox drives while Kodi is running | The fork ships an opt-in incoming FTP server. Physical tests covered uploads, renames and resumed downloads beyond 2 GiB. [Upstream network services](https://github.com/xbmc/xbmc/tree/21.3-Omega/xbmc/network) · [Xbox FTP server](xodk/application/ftp/ftp_server.cpp) |

## Chorus2 movie control

**🟡 Partial · Physical Xbox playback verified.** The XODK 0.1.11 test application used the upstream Omega Chorus2 assets and the retail console's 13-movie library. From a phone-sized Chromium touch session on the LAN, tapping a movie title and **Play** started the movie on HDMI. The **Remote** page paused and resumed it. The Xbox reported 15.295 seconds on both paused samples, four seconds apart. After resume it reported 17.280 and 20.309 seconds. The Cam Link recording showed a stationary picture and silent audio during the pause, with picture changes and audio after resume.

The Xbox controller disabled HTTP under **Settings → Services → Control**. Port 8080 became unreachable while the FTP greeting on port 21 remained available. Re-enabling HTTP restored the Chorus2 page and JSON-RPC ping. A second LAN run used Playwright WebKit with the iPhone 13 device profile. It displayed 13 movie cards. Tapping a title, Play and the Remote page controls started, paused and resumed the movie on the physical Xbox. Two paused readings four seconds apart both showed 8.725 seconds. After resume the clock advanced to 14.250 seconds. The browser and Cam Link HDMI output were recorded together. Physical iPhone Safari acceptance remains open. The installed test XBE had SHA-256 `b6bcca8c3dba003da91f3e5f4e722ea321a21d8363aa51f4a179c68d806aaf4f`. [Xbox setup](README.md#chorus2-movie-control-over-the-lan) · [Upstream Chorus2](../addons/webinterface.default)

The Control page on the 128 MiB physical Xbox displayed **Scan to open Chorus2** when HTTP was listening. Decoding the Cam Link frame yielded the console's LAN Movies URL. The code disappeared with HTTP disabled and decoded to the same URL after re-enabling it. WebKit using the iPhone 13 profile opened the decoded URL and displayed all 13 movies after authentication. A phone camera scan remains open. The QR test XBE had SHA-256 `7cfbeffadf15d2d10ba00e9e40e8b76ef8469312083282de70550711be64ba1f`.

The XODK 0.1.11 remote and notification build ran on the 128 MiB Xbox. In WebKit with the iPhone 13 profile, the Chorus2 directional pad opened the Games title filter. The Xbox requested text, Chorus2 displayed its keyboard prompt, and entering `GoldenEye` returned four matches from 6,760 games on the TV. Controller input through the ESP-KVM then selected **GoldenEye 007 NXDK**. Starting *Blow* from Chorus2 and pausing, resuming and stopping on the console produced `Player.OnPlay`, `Player.OnPause`, `Player.OnResume` and `Player.OnStop`. The browser controls reflected controller pause and resume about 1.1 seconds after each notification and showed **Nothing playing** after stop. Disabling HTTP closed an open WebSocket. Enabling HTTP and reloading Chorus2 restored the connection. The installed XBE had SHA-256 `cc31c86741cbd12af4b71890de7fa317d5360adff8ce1483fd721e1e9f3f7c6c`. The Xbox adapter uses [Kodi's input operations](../xbmc/interfaces/json-rpc/InputOperations.cpp) and [player announcements](../xbmc/application/Application.cpp) with the upstream Chorus2 remote.

## LAN MCP dashboard access

**🟡 Partial · Dashboard status verified on a physical Xbox.** On the 128 MiB Xbox running XODK 0.1.11, the official Python MCP client initialized using revision `2025-11-25`, discovered `dashboard_status`, and read the live dashboard state. The result matched `Xbox.GetDashboardStatus` over authenticated Kodi JSON-RPC. The client observed window 10018 on the Services screen. The Xbox displayed its LAN URL there. Switching off MCP returned HTTP 404 while Kodi JSON-RPC still answered ping. Switching MCP back on restored discovery and status. A request with a foreign Origin returned HTTP 403. The XBE SHA-256 was `8225367d492b41db3425135136a55c2ba1f34e3785644cc5ece450d6791dcb39`.

On the same physical Xbox, the official Python MCP client discovered `games` and `dashboard`. With Action or Racing selected, adding publisher Activision predicted 33 results. All 33 IDs and titles from search matched the list displayed on the TV. The MCP client read details for **American Chopper 2: Full Throttle** and focused its cover at 2/33. A controller Right input through the ESP-KVM moved the highlight to **Blade II** at 3/33. The XBE SHA-256 was `ddc3b2768360d9fa22ab98a0cd1751770fff6bde4bce27b6955b668a002ada7a`. [Issue #29](https://github.com/ZacharyLeahan/xbmc-nxdk/issues/29)

On the same 128 MiB console, the LAN MCP client sorted 64 Activision games by recorded launches and all 6,760 library games by last-played time. Search and details matched independent reads of the Redux catalog and Omega launch database for the leading result of each query and for a game without recorded history. Offset pagination returned the same ranked rows. The history test XBE had SHA-256 `e2b77c862a2942762d71ac3a01cb8fb00e35c12b7cd89467b9dddddcf34c9bae`.

## Startup

**➕ Xbox build identification.** The packaged splash shows the upstream Omega version and the fork commit ID and subject. The generated image matched the copy read back from the test Xbox. Its appearance during boot still needs a Cam Link capture. [Splash generator](tools/build_splash.py)

## Menu navigation

✅ **Controller navigation sounds.** The Xbox reads the action bindings and WAV files from Team Kodi’s [default Omega sound pack](https://github.com/xbmc/xbmc/tree/21.3-Omega/addons/resource.uisounds.kodi). Six alternating Down and Up presses on a retail Xbox produced six cursor sounds in a Cam Link HDMI audio capture. Window transitions and sound settings during movie playback still need a hardware check.

**🟡 Controller reconnection.** XODK Omega recognized three controller reattachments in xemu, including recovery from an empty USB controller list. Menu navigation after reconnection and a matched Windows controller run remain unverified. [Xbox test sequence](KODI4XBOX-PARITY.md#open-issues-and-the-original-projects-stability-concerns)

## Movies

| Status | Windows Omega workflow | Original Xbox result | Confidence and next check |
| --- | --- | --- | --- |
| **✅ Covered** | Movies → Titles | Both systems displayed the same movie poster, plot and selected row. Windows was captured at 1920×1080 and the physical Xbox at 1280×720, 60 Hz. At matched display proportions the poster geometry and column edges lined up. | Physical comparison. The profiles contained 12 and 13 titles respectively. Reload Estuary after changing desktop resolution before comparing layout. |
| **✅ Covered** | Browse movies by genre | The physical Xbox's Science Fiction list showed two library titles, including the test movie. Genre browsing and the title list are accessible with a controller. | This verifies a populated genre. Exhaustive parity with desktop advanced filter combinations remains open. |
| **✅ Covered** | Play a local movie with sound | The selected movie resumed and played with stereo HDMI audio on the physical HD build. | The local library uses console-targeted encodes. Upstream desktop codec and disc support extends beyond the Xbox build. [Xbox encoding guide](BLURAY-ENCODING.md) |
| **✅ Covered for the tested AVI** | Seek, stop and resume | On the physical Xbox, five seek/stop/resume cycles landed 41, 25, 37, 31 and 1 ms after the saved library bookmark. The player logged the first drawn picture and stereo samples. | The GUI ran at 1280×720/60. The source was the 544×228, 23.976 fps Xbox AVI. The earlier Windows capture showed a 31:18 bookmark and first picture around 31:17.6, with the bookmark displayed to whole seconds. |
| **✅ Covered for the tested workflow** | Return to browsing | All five stops returned to Movies → Science Fiction with the same movie selected. Cam Link frames confirmed the title and both rows, and a continuous recording captured playback with HDMI audio. | On the two-buffer HD build, free memory at movie close was 45,356, 53,044, 52,524, 52,520 and 52,516 KiB. The original black-screen cause remains undetermined. |
| **🟡 Partial** | Play a movie from a network source and resume | In 64 MiB xemu the Xbox player streamed a 1:42:02 HTTP AVI to natural EOF and returned to Estuary. A stop/resume check drew the first picture 23 ms after the bookmark. | The full run used the initial HTTP build and presented 146,666 of 146,782 decoded frames with four audio underruns. The final build separately played all 842 frames of a short HTTP AVI via a local `.strm`. Retail LAN pacing, HTTPS and a matched Windows network run remain open. [Playthrough evidence](KODI4XBOX-PARITY.md#movie-transitions-and-lan-playback) |
| **🟡 Partial** | Choose subtitles | The Xbox port discovers adjacent SubRip files and offers track selection and timing adjustment. | Broad desktop subtitle-format parity and a matched Windows/Xbox rendering test remain open. |

HD menu resolution describes the user interface and HDMI output. The decoder still processes the encoded movie dimensions. Xbox menu preferences hide unused home entries while keeping the underlying Estuary views available. See [Xbox build and settings](README.md) and [Redux dashboard features](REDUX-PARITY.md).

## Games and Estuary

On a 128 MiB original Xbox with 6,760 games, the median wait from releasing RT to seeing the surrounding covers settle fell from 1,131 ms to 732 ms across 14 holds. See the [paired measurements, preview checks and stock-memory results](tools/games-wall-timing/RESULTS.md).

The mixed Games browser is an Xbox dashboard feature. Its retail results establish what works on the console. A matched Windows Games test using the same artwork and layout remains open.

| Status | Comparison | Evidence |
| --- | --- | --- |
| **✅ Covered on Xbox** | Cover wall and list browsing with a controller | A retail Xbox opened All Games and all 28 platform collections, including an Arcade wall with 2,175 grouped titles. The wall and detail view request different image sizes. [Games artwork guide](GAMES-ARTWORK.md) |
| **🟡 Partial** | Control scrolling speed and stop on the intended row | On the 6,760-title retail wall, 130 ms taps moved one five-game row in each direction. In one 1.9 s comparison, 30% RT moved 18 rows and full RT moved 270. In the instrumented run, every last selection step preceded Kodi’s observed release. On a production-build retest, the 30 fps HDMI capture showed the final selection by the 0.13 s sample after each KVM release. Synchronous decoding of uncached covers had delayed a previous full-release input sample by roughly 0.8 s. The wall queues cover reads during a hold and prioritizes the visible covers on release. Uncached tiles can temporarily show only the title and platform while scrolling. A matched Windows controller test remains open. [Xbox trigger implementation](port/xbmc/programs/GameTriggerScroll.h) |
| **🔍 Unverified against Windows** | Games cover sharpness, scrolling and preview responsiveness at matched proportions | On a 128 MiB Xbox at 720p, all 15 covers appeared in the first changed frame on each warm reopen. From the KVM command to the complete page, 6,760 mixed titles took 0.42–0.46 s across six warm opens (previously 1.23–1.27 s). The 973-title Xbox collection took 0.24–0.29 s across three warm opens. The first All Games open after launch took 1.19 s. The first switch into the Xbox collection took 2.21 s. Cam Link was sampled at 30 fps. A prior 12-title genre filter took 0.83 s. A matched Windows capture remains open. |

The Xbox-specific Games wall in [PR #10](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/10) imports Emustation libraries and remembers the selected emulator. The December 7 test confirmed that preference after restarting the physical Xbox. The Windows comparison above covers Estuary and the movie library; the [Redux dashboard comparison](REDUX-PARITY.md) tracks Xbox emulator launches.

Compare the original NXDK port’s [roadmap and open issues](KODI4XBOX-PARITY.md).

### System information on Xbox

🟡 The XODK Video page showed 720×480i at 60 Hz in a 64 MiB xemu guest and 1280×720p at 60 Hz in an HD-enabled 128 MiB guest. Both reported component and Conexant. The Hardware sample timestamp advanced without input on the 64 MiB guest. On a 128 MiB physical Xbox the SD retest showed a 720×480 GUI, 480p/60 output, a component pack and a Focus encoder. The Cam Link delivered 720×480 at 60 fps. CPU and board read 142°F and 122°F, fan duty read 40%, and the sample time advanced from 02:34:22 to 02:34:30 with the controller idle. A later physical test showed 1280×720p at 60 Hz in Video and 1280×720 at 60 fps at the Cam Link. All five panels displayed during a continuous one-minute controller walkthrough. The serial-derived production week, GPU/MCP revisions, HDMI-board profile, Ethernet PHY link, active UDMA mode and cluster sizes were visible. The digital board returned an all-zero firmware version. [Fields and source credits](README.md#xbox-video-and-cooling-information)
