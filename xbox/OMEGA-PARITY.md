# Original Xbox compared with Windows Kodi 21.3 Omega

The desktop reference is stock Windows Kodi 21.3 with Estuary. The Xbox uses the same upstream source tree, an Xbox-specific player and a copied movie library. The comparison follows one movie from its poster to the first picture after Resume. [Upstream release source](https://github.com/xbmc/xbmc/tree/21.3-Omega)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

**🟡 Partial · Repeated Games wall previews.** The Xbox Games wall redrew Estuary Home on all 30 returns in each arm of a 64 MiB xemu test. With a preview active, the wall used 256 KiB more texture storage. The extra storage was released on every return. [64 MiB xemu preview results](tools/preview-memory/RESULTS.md)

## Movie artwork

✅ On a physical Xbox with an empty library and two movie files without artwork, **Watch → Find movie artwork** matched both by title and year. The wall displayed both downloaded posters. A second folder scan added no duplicates. After restarting Kodi, both 300 × 450 posters, titles, years, genres and plots were available. The XODK build uses Cinemeta for this workflow. [Setup and provider credits](README.md#movie-artwork)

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
| **➕ Fork addition** | Browse local gameplay from the idle screensaver and launch the highlighted game. | The Xbox uses the existing Interface screensaver picker, wait time and audio inhibition setting. The graphical effects have Xbox-specific renderers. [Screensaver coverage and credits](SCREENSAVERS.md) |
| **➕ Fork addition** | Audit local media from the Games side menu | Team Kodi supplies the Estuary menu and selection dialog conventions. The Xbox port adds original-console media-pack lookup, bulk confirmation and an export of missing media. [Xbox implementation](port/xbmc/programs/GamePreviewRepair.cpp) · [Hardware audit](ES-DE-PARITY.md#repair-a-gameplay-preview) |
| **➕ Fork addition** | Launch original Xbox games and ports from Estuary | The Games wall launches installed XBE files on the original console and can group a native port and an emulated version under one cover. Stock Windows Omega provides its own game subsystem. The original-Xbox executable launcher is part of this fork. [Windows reference](https://github.com/xbmc/xbmc/tree/21.3-Omega/xbmc/games) · [Xbox launcher](port/xbmc/programs/GUIWindowPrograms.cpp) |
| **➕ Fork addition** | Transfer files to Xbox drives while Kodi is running | The fork ships an opt-in incoming FTP server. Physical tests covered uploads, renames and resumed downloads beyond 2 GiB. [Upstream network services](https://github.com/xbmc/xbmc/tree/21.3-Omega/xbmc/network) · [Xbox FTP server](xodk/application/ftp/ftp_server.cpp) |

## Chorus2 movie control

**🟡 Partial.** In WebKit with an iPhone 13 profile, Chorus2 displayed the movie library on the LAN and started playback on the physical Xbox. During pause the player stayed at 8.725 seconds for four seconds. After resume it reached 14.250 seconds. HDMI capture confirmed picture and sound. The physical iPhone LAN playback and camera-scan checks remain open. [Xbox setup](README.md#chorus2-movie-control-over-the-lan)

The Settings QR code decoded to the Movies URL. Disabling HTTP removed the code and closed the browser connection. Re-enabling HTTP restored both. Chorus2’s keyboard returned matching titles on the TV, and the browser reflected pause and resume from the Xbox controller. [Upstream Chorus2](../addons/webinterface.default)

## Chorus2 over Tailscale

**Partial, physical 128 MiB Xbox, XODK development build.** An iPhone on cellular reached Kodi’s login prompt and rendered the upstream Chorus2 home screen in Safari. A separate authorized tailnet client browsed Movies and started playback on the Xbox. Two reads returned the same playback time while paused, and time advanced after resume. The session used WireGuard over a Tailscale DERP relay.

Kodi reused its approved identity after a restart. Turning access back on restored the Chorus2 URL. With HTTP authentication disabled, a fresh LAN request returned the UI without credentials. The Xbox also served its startup JavaScript and CSS in 316,328 compressed bytes, down from 1,642,370 bytes. Cellular load time remains unmeasured.

Remaining checks include movie selection, pause/resume and TV picture/audio in one cellular iPhone run, camera scanning through a fresh install, a policy-denied peer, independent reachability checks after disconnect, and matched memory/playback measurements with the tunnel off and on, including stock 64 MiB hardware. [Acceptance checklist](https://github.com/ZacharyLeahan/xbmc-nxdk/issues/31)

## LAN MCP dashboard access

On a physical 128 MiB Xbox, the Python MCP client discovered `games` and `dashboard`. Dashboard status matched Kodi JSON-RPC. Disabling MCP returned HTTP 404 while JSON-RPC stayed available. A foreign Origin returned 403. [LAN setup](README.md#lan-mcp-dashboard-status)

A combined genre and publisher search returned the predicted count. Every ID and title matched the Games wall. The client focused one result on the TV, then the controller moved to the next cover. Launch-count and last-played sorting matched the Redux catalog and Omega launch database across the tested queries, including pagination and missing history. [Games acceptance tests](https://github.com/ZacharyLeahan/xbmc-nxdk/issues/29)

## Public MCP from the Xbox

Kodi opened its own ngrok SSH tunnel. Over public HTTPS, the Python MCP client discovered both tools and returned matching games for a publisher-only search. Anonymous requests to `/mcp` returned 401 and `/jsonrpc` returned 404. Reconnect after network loss and performance on a 64 MiB console remain open. [Hardware result and merged implementation](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/32) · [Pairing instructions](tools/xssh-xodk/README.md)

## Music playback

**MP3 albums on the physical Xbox.** The December 11 test used two generated 18-second, 44.1 kHz stereo MP3 tracks in an M3U playlist. HDMI audio on a 128 MiB Xbox contained the first track’s 440 Hz tone followed by the second track’s 880 Hz tone. This passed with both local file paths and LAN HTTP URLs. During the local album, the Programs window was visible and the second tone played while browsing. During the LAN album, pause silenced the capture and resume restored the first tone before the track handoff. Before the playlist fix, the same local fixture played 18 seconds of the first tone and then went silent.

On the physical Xbox’s Visualisation screen, controller A paused and resumed the first LAN track. D-pad Up advanced to the second track early. The HDMI recording contained five seconds of 440 Hz, twelve seconds of silence, another second of 440 Hz, then 880 Hz. The LAN host received a request for the second MP3 during the skip. On a 128 MiB xemu guest, frame captures also showed the upper and lower meters responding to their respective channels and clearing during silence. With automatic visualisation enabled, Back returned to Home during playback. With it disabled, the song started in the browser. [Playback instructions](SCREENSAVERS.md#play-an-mp3-with-stereo-levels)

**Listen on Xbox and phone.** Listen appears between Watch and Photos. It opens the music library when populated and the music file browser otherwise. The master profile can browse an existing `F:\Music` when it has no configured music sources. The phone browses configured music folders and starts MP3s on the Xbox. Controller selection and phone play, pause, resume and Stop were verified with Kimiko Ishizaka’s CC0 recording of Bach’s *Aria*. The track is in the console’s Open Goldberg Variations folder. A mobile-size Chromium session opened Listen on the installed dashboard and used Show on TV to open Now playing. Both level meters rendered during the track. The same session returned to the parent folder and opened Photos, Watch and Play. [Recording and licence](https://commons.wikimedia.org/wiki/File:Goldberg_Variations_01_Aria.ogg)

**Visualisations.** The physical HDMI tests cover Stereo levels, None, pause/resume, stereo channel separation and navigation sounds while music plays. MilkDrop and MilkDrop 2 still require an Xbox implementation for this fork. [Test results](SCREENSAVERS.md#physical-music-visualisation-checks)

## Startup

**➕ Xbox build identification.** The packaged splash shows the upstream Omega version and the fork commit ID and subject. The generated image matched the copy read back from the test Xbox. Its appearance during boot still needs a Cam Link capture. [Splash generator](tools/build_splash.py)

## Menu navigation

✅ **Controller navigation sounds.** The Xbox reads the action bindings and WAV files from Team Kodi’s [default Omega sound pack](https://github.com/xbmc/xbmc/tree/21.3-Omega/addons/resource.uisounds.kodi). Six alternating Down and Up presses on a retail Xbox produced six cursor sounds in a Cam Link HDMI audio capture. Window transitions and sound settings during movie playback still need a hardware check.

**🟡 Controller reconnection.** XODK Omega recognized three controller reattachments in xemu, including recovery from an empty USB controller list. The physical Xbox recovered from last-controller removal during a trigger hold and moved one row on fresh input. Omega also started from Redux with all four pads detached. A newly attached pad moved Home focus from Play to Watch. A matched Windows controller run remains unverified. [Xbox test sequence](KODI4XBOX-PARITY.md#open-issues-and-the-original-projects-stability-concerns)

## Movies

The LAN feature reached natural EOF on a physical 128 MiB Xbox. The original long run froze on cycle 22. A later bounded 720p transition test returned Home after 30/30 Stops. A separate run completed 26/26 LAN movie seek and Stop cycles with album playback and Games navigation between movies. A separate MPEG-1 to MP3 check passed with the RGBA frame allocation released on close. [Stop and memory results](tools/gui-parity/RESULTS.md#stop-timing-on-the-physical-xbox)

| Status | Windows Omega workflow | Original Xbox result | Confidence and next check |
| --- | --- | --- | --- |
| **✅ Covered** | Movies → Titles | Both systems displayed the same movie poster, plot and selected row. Windows was captured at 1920×1080 and the physical Xbox at 1280×720, 60 Hz. At matched display proportions the poster geometry and column edges lined up. | Physical comparison. Reload Estuary after changing desktop resolution before comparing layout. |
| **✅ Covered** | Browse movies by genre | The physical Xbox's Science Fiction list showed two library titles, including the test movie. Genre browsing and the title list are accessible with a controller. | This verifies a populated genre. Exhaustive parity with desktop advanced filter combinations remains open. |
| **✅ Covered** | Play a local movie with sound | The selected movie resumed and played with stereo HDMI audio on the physical HD build. | The local library uses console-targeted encodes. Upstream desktop codec and disc support extends beyond the Xbox build. [Xbox encoding guide](BLURAY-ENCODING.md) |
| **✅ Covered for the tested AVI** | Seek, stop and resume | On the physical Xbox, five seek/stop/resume cycles landed 41, 25, 37, 31 and 1 ms after the saved library bookmark. The player logged the first drawn picture and stereo samples. | The GUI ran at 1280×720/60. The source was the 544×228, 23.976 fps Xbox AVI. The earlier Windows capture showed a 31:18 bookmark and first picture around 31:17.6, with the bookmark displayed to whole seconds. |
| **✅ Covered for the tested workflow** | Return to browsing | All five stops returned to Movies → Science Fiction with the same movie selected. Cam Link frames confirmed the title and both rows, and a continuous recording captured playback with HDMI audio. | On the two-buffer HD build, free memory at movie close was 45,356, 53,044, 52,524, 52,520 and 52,516 KiB. The original black-screen cause remains undetermined. |
| **🟡 Partial** | Play a movie from a network source and resume | In 64 MiB xemu the Xbox player streamed a 1:42:02 HTTP AVI to natural EOF and returned to Estuary. A stop/resume check drew the first picture 23 ms after the bookmark. | The full run used the initial HTTP build and presented 146,666 of 146,782 decoded frames with four audio underruns. The final build separately played all 842 frames of a short HTTP AVI via a local `.strm`. Retail LAN pacing, HTTPS and a matched Windows network run remain open. [Playthrough evidence](KODI4XBOX-PARITY.md#movie-transitions-and-lan-playback) |
| **🟡 Partial** | Choose subtitles | The Xbox port discovers adjacent SubRip files and offers track selection and timing adjustment. | Broad desktop subtitle-format parity and a matched Windows/Xbox rendering test remain open. |

HD menu resolution describes the user interface and HDMI output. The decoder still processes the encoded movie dimensions. Xbox menu preferences hide unused home entries while keeping the underlying Estuary views available. See [Xbox build and settings](README.md) and [Redux dashboard features](REDUX-PARITY.md).

## Games and Estuary

On a 128 MiB original Xbox browsing a mixed-platform library, the median wait from releasing RT to seeing the surrounding covers settle fell from 1,131 ms to 732 ms across 14 holds. See the [paired measurements, preview checks and stock-memory results](tools/games-wall-timing/RESULTS.md).

The mixed Games browser is an Xbox dashboard feature. Its retail results establish what works on the console. A matched Windows Games test using the same artwork and layout remains open.

| Status | Comparison | Evidence |
| --- | --- | --- |
| **✅ Covered on Xbox** | Cover wall and list browsing with a controller | A retail Xbox opened All Games and the platform collections, including an Arcade wall with 2,175 grouped titles. The wall and detail view request different image sizes. [Games artwork guide](GAMES-ARTWORK.md) |
| **🟡 Partial** | Control scrolling speed and stop on the intended row | On the retail Games wall, 130 ms taps moved one five-game row in each direction. In one 1.9 s comparison, 30% RT moved 18 rows and full RT moved 270. In the instrumented run, every last selection step preceded Kodi’s observed release. On a production-build retest, the 30 fps HDMI capture showed the final selection by the 0.13 s sample after each KVM release. Synchronous decoding of uncached covers had delayed a previous full-release input sample by roughly 0.8 s. The wall queues cover reads during a hold and prioritizes the visible covers on release. Uncached tiles can temporarily show only the title and platform while scrolling. A matched Windows controller test remains open. [Xbox trigger implementation](port/xbmc/programs/GameTriggerScroll.h) |
| **🔍 Unverified against Windows** | Games cover sharpness, scrolling and preview responsiveness at matched proportions | On a 128 MiB Xbox at 720p, all 15 covers appeared in the first changed frame on each warm reopen. From the KVM command to the complete page, the mixed-platform library took 0.42–0.46 s across six warm opens (previously 1.23–1.27 s). The Xbox-only collection took 0.24–0.29 s across three warm opens. The first All Games open after launch took 1.19 s. The first switch into the Xbox collection took 2.21 s. Cam Link was sampled at 30 fps. A prior narrower genre filter took 0.83 s. A matched Windows capture remains open. |

The Xbox-specific Games wall in [PR #10](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/10) imports Emustation libraries and remembers the selected emulator. The December 7 test confirmed that preference after restarting the physical Xbox. The Windows comparison above covers Estuary and the movie library; the [Redux dashboard comparison](REDUX-PARITY.md) tracks Xbox emulator launches.

Compare the original NXDK port’s [roadmap and open issues](KODI4XBOX-PARITY.md).

### System information on Xbox

🟡 The XODK Video page showed 720×480i at 60 Hz in a 64 MiB xemu guest and 1280×720p at 60 Hz in an HD-enabled 128 MiB guest. Both reported component and Conexant. The Hardware sample timestamp advanced without input on the 64 MiB guest. On a 128 MiB physical Xbox the SD retest showed a 720×480 GUI, 480p/60 output, a component pack and a Focus encoder. The Cam Link delivered 720×480 at 60 fps. CPU and board read 142°F and 122°F, fan duty read 40%, and the sample time advanced from 02:34:22 to 02:34:30 with the controller idle. A later physical test showed 1280×720p at 60 Hz in Video and 1280×720 at 60 fps at the Cam Link. All five panels displayed during a continuous one-minute controller walkthrough. The serial-derived production week, GPU/MCP revisions, HDMI-board profile, Ethernet PHY link, active UDMA mode and cluster sizes were visible. The digital board returned an all-zero firmware version. [Fields and source credits](README.md#xbox-video-and-cooling-information)
